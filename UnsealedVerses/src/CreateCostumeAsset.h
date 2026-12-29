#pragma once
#include "Common.h"
#include <filesystem>
#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
#include <cctype>
#include "replicant/core/io.h"
#include "replicant/pack.h"
#include "replicant/bxon.h"

class CreateCostumeAsset : public Command {
public:

	CreateCostumeAsset(std::vector<std::string> args) : Command(std::move(args)) {}

	int execute() override {
		if (m_args.size() != 8 && m_args.size() != 9) {

			std::cerr << "Error: create-costume-asset requires <model_name> <msh_vfs_path> <motion_vfs_path> <output_dir> <mdvl_vfs_path> <timl_source_file> <cs_motion_vfs_path> <cs_msh_vfs_path> [expression_param_vfs_path]\n";
			std::cerr << "  msh_vfs_path: the gameplay mesh\n";
			std::cerr << "    (e.g. chara/player/nier/nierexample/msh_nierexample).\n";
			std::cerr << "  mdvl_vfs_path: a MDVL file such as old_resource/chara/nier020_mdvl.\n";
			std::cerr << "  timl_source_file: filesystem path to a vanilla cutscene-model parts file\n";
			std::cerr << "    (e.g. <assets>/snow/chara/parts/parts_nier020_model).\n";
			std::cerr << "  story_motion_vfs_path: the cutscene motion matching the mdvl/timl\n";
			std::cerr << "    (e.g. motion/player/nier/mot_nier020).\n";
			std::cerr << "  cs_msh_vfs_path: the cutscene mesh.\n";
			std::cerr << "  expression_param_vfs_path: only for Kaine, whose playable models all import\n";
			std::cerr << "    param/enemy/snow_data_expression_param/snow_data_expression_kaine015_param.\n";
			return 1;
		}

		const std::string model_name = m_args[0];
		const std::string msh_path = m_args[1];
		const std::string motion_path = m_args[2];
		const std::filesystem::path output_dir(m_args[3]);
		const std::string mdvl_path = m_args[4];
		const std::string timl_source = m_args[5];
		const std::string story_motion_path = m_args[6];
		const std::string cs_msh_path = m_args[7];
		if (cs_msh_path == msh_path)
			std::cerr << "Warning: cs_msh == msh\n";

		std::string model_under = std::filesystem::path(msh_path).filename().string();
		const std::string msh_prefix = "msh_";
		if (model_under.rfind(msh_prefix, 0) == 0) {
			model_under = model_under.substr(msh_prefix.size());
		}

		struct PartsVariant {
			std::string chara_path;                 // snow/chara/<model>[_cs]
			std::string parts_name;
			std::vector<std::string> pack_imports;  // plain paths, vanilla order: mesh, mdvl, motion
			std::vector<std::string> xon_imports;   // same paths with the .asset suffix
			std::string expression_param;          // extra import of the descriptor, empty for none
			bool cutscene = false;                     // cutscene variant: also carries the timl file
		};

		const std::string expression_param = m_args.size() == 9 ? m_args[8] : "";

		const std::vector<PartsVariant> variants = {
			{
				"snow/chara/" + model_name,
				"parts_" + model_under + "_model",
				{ msh_path, motion_path },
				{ msh_path + ".asset", motion_path + ".asset" },
				expression_param,
				false
			},
			{
				"snow/chara/" + model_name + "_cs",
				"parts_" + model_under + "_cs_model",
				{ cs_msh_path, mdvl_path, story_motion_path },
				{ cs_msh_path + ".asset", mdvl_path + ".asset", story_motion_path + ".asset" },
				"",
				true
			}
		};

		// The cutscene variant carries the timing data of the vanilla story model it is built from
		const replicant::PackFileEntry timl = ReadTimlFile(timl_source,
			std::filesystem::path(variants[1].chara_path).filename().string());

		for (const auto& v : variants) {
			const std::string parts_path = "snow/chara/parts/" + v.parts_name;

			std::vector<std::string> descriptor_imports;
			if (!v.expression_param.empty()) descriptor_imports.push_back(v.expression_param);
			descriptor_imports.push_back(parts_path);

			unwrap(replicant::WriteFile(output_dir / v.chara_path,
				BuildPack(descriptor_imports, std::filesystem::path(v.chara_path).filename().string() + ".xap",
					BuildDescriptorPayload(parts_path, v.expression_param), nullptr)),
				"Failed to write chara asset");
			std::cout << "Wrote " << v.chara_path << "\n";

			unwrap(replicant::WriteFile(output_dir / parts_path,
				BuildPack(v.pack_imports, v.parts_name + ".xap",
					BuildPartsPayload(v.xon_imports), v.cutscene ? &timl : nullptr)),
				"Failed to write parts asset");
			std::cout << "Wrote " << parts_path << "\n";
		}

		return 0;
	}

private:

	// The descriptors payload is a tpActorAssetParam entry naming the parts file,
	// and for Kaine also an import of her expression parameters
	static std::vector<std::byte> BuildDescriptorPayload(const std::string& parts_path,
		const std::string& expression_param) {
		replicant::ActorAssetEntry entry;
		entry.u32_00 = 0x476A51F7;
		entry.assetPath = parts_path;

		replicant::XonAssetEntry asset;
		asset.assetTypeHash = 0x659FBAD7;
		asset.assetData = unwrap(
			replicant::buildActorAssetParam(std::span<const replicant::ActorAssetEntry>{ &entry, 1 }),
			"Failed to build actor asset param");

		std::vector<replicant::ImportEntry> imports;
		if (!expression_param.empty())
			imports.push_back(replicant::ImportEntry{ .pathHash = replicant::fnv1_32(expression_param), .path = expression_param });

		return unwrap(
			replicant::buildXonAssetHeader(std::span<const replicant::XonAssetEntry>{ &asset, 1 }, imports),
			"Failed to build xon asset header");
	}

	// The parts file payload is its import list (mesh, motion and, for the
	// cutscene variant, mdvl)
	static std::vector<std::byte> BuildPartsPayload(const std::vector<std::string>& xon_imports) {
		std::vector<replicant::ImportEntry> imports;
		for (const auto& path : xon_imports)
			imports.push_back(replicant::ImportEntry{ .pathHash = replicant::fnv1_32(path), .path = path });

		return unwrap(
			replicant::buildXonAssetHeader({}, imports), "Failed to build xon asset header");
	}

	static replicant::PackFileEntry ReadTimlFile(const std::string& source_path, const std::string& model) {
		const std::vector<std::byte> data = unwrap(replicant::ReadFile(source_path), "Failed to read timl source");
		const replicant::Pack pack = unwrap(replicant::Pack::Deserialize(data), "Failed to parse timl source");

		if (pack.files.size() != 1)
			throw std::runtime_error("expected one file in timl source: " + source_path);

		replicant::PackFileEntry file = pack.files[0];
		file.name = model + "_timl.bxon";
		std::transform(file.name.begin(), file.name.end(), file.name.begin(),
			[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		file.nameHash = replicant::fnv1_32(file.name);
		return file;
	}

	// Wraps a tpXonAssetHeader payload in a BXON inside a PACK with the given
	// plain-path imports, followed by `timl` when given
	static std::vector<std::byte> BuildPack(const std::vector<std::string>& pack_imports,
		const std::string& package_name, std::vector<std::byte> payload,
		const replicant::PackFileEntry* timl) {
		replicant::Pack pack;
		pack.info.version = 4;
		for (const auto& imp : pack_imports)
			pack.imports.push_back(replicant::ImportEntry{ .pathHash = replicant::fnv1_32(imp), .path = imp });

		std::vector<std::byte> bxon_data = unwrap(
			replicant::BuildBxon("tpXonAssetHeader", 3, 0x38FB29F0, payload), "Failed to build bxon");

		replicant::AssetPackageEntry asset_package;
		asset_package.name = package_name;
		asset_package.nameHash = replicant::fnv1_32(package_name);
		asset_package.content = std::move(bxon_data);
		pack.assetPackages.push_back(std::move(asset_package));

		if (timl != nullptr) pack.files.push_back(*timl);

		return unwrap(pack.Serialize(), "Failed to serialize pack");
	}
};