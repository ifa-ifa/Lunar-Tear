#include "Costumes.h"
#include "Common/Logger.h"
#include "Common/Save.h"
#include "Game/Globals.h"
#include "ModLoader.h"
#include <nlohmann/json.hpp>

using json = nlohmann::json;
using enum Logger::LogCategory;

namespace costume {

namespace {

    struct Outfit {
        std::string assetName;
        std::string csAssetName;
        std::string displayName;
        int character;
        int costumeId;
    };

    std::vector<Outfit> s_outfits;

    constexpr int kVanillaMaxCostume[numCharacters] = { 3, 3, 4, 2 };

    int s_nextId[numCharacters];

    int ParseCharacter(const std::string& str) {
        if (str == "boy")   return Act1Nier;
        if (str == "adult") return Act2Nier;
        if (str == "kaine") return Kaine;
        if (str == "emil")  return Emil;
        return -1;
    }

    const Outfit* FindOutfit(int character, int costumeId) {
        for (const auto& o : s_outfits)
            if (o.character == character && o.costumeId == costumeId)
                return &o;
        return nullptr;
    }

    constexpr const char* kSidecarKey = "_costumes";

    // The game keeps one costume number per character in its progress block
    constexpr uint64_t kCostumeGlobalsOffset = 0x11fdfb0;

    int* CostumeGlobal(int character) {
        return reinterpret_cast<int*>(g_processBaseAddress + kCostumeGlobalsOffset + 4 * character);
    }

    // If a custom outfit is stored in gamedata and LT is unintstalled, the character will be invisible until the user goes and touches
    // the wardrobe settings. We need to ensure that a custom outfit is never written to gamedata.
    int  s_strippedCostume[numCharacters] = {};
    bool s_costumeWasStripped[numCharacters] = {};
    json s_lastStored = json::value_t::null;


    void HideModCostumes() {
        for (int c = 0; c < numCharacters; ++c) {
            s_strippedCostume[c] = *CostumeGlobal(c);
            s_costumeWasStripped[c] = false;
            if (GetOutfitAssetName(c, s_strippedCostume[c])) {
                *CostumeGlobal(c) = 0;
                s_costumeWasStripped[c] = true;
            } else if (!costume::IsCostumeValueValid(c, s_strippedCostume[c])) {
                *CostumeGlobal(c) = 0;
            }
        }
    }


    void UnhideModCostumes() {
        for (int c = 0; c < numCharacters; ++c)
            if (s_costumeWasStripped[c]) *CostumeGlobal(c) = s_strippedCostume[c];
    }

    void StoreModCostumes() {
        HideModCostumes();
        json stored = json::object();
        for (int c = 0; c < numCharacters; ++c)
            if (s_costumeWasStripped[c])
                stored[std::to_string(c)] = GetOutfitAssetName(c, s_strippedCostume[c]);
        if (stored != s_lastStored) {
            Logger::Log(Info) << "Outfits kept in the LTGAMEDATA: " << (stored.empty() ? "none (standard)" : stored.dump());
            s_lastStored = stored;
        }
        Save::setStringInEverySlot(kSidecarKey, stored.dump());
    }

    void LoadModCostumes() {
        std::optional<std::string> stored = Save::getString(kSidecarKey);
        if (!stored) stored = Save::getStringFromDisk(kSidecarKey);
        if (!stored) return;
        try {
            const json j = json::parse(*stored);
            for (int c = 0; c < numCharacters; ++c) {
                if (!j.contains(std::to_string(c))) continue;
                const std::string asset = j.at(std::to_string(c)).get<std::string>();
                for (const auto& o : s_outfits) {
                    if (o.character == c && o.assetName == asset) {
                        *CostumeGlobal(c) = o.costumeId;
                        break;
                    }
                }
            }
        }
        catch (const std::exception& e) {
            Logger::Log(Error) << "Error reading stored outfits: " << e.what();
        }
    }

}

void InitCostumeSystem() {
    s_outfits.clear();
    for (int i = 0; i < numCharacters; ++i) s_nextId[i] = kVanillaMaxCostume[i] + 1;

    Save::RegisterPreSavePlayerDataCallback(StoreModCostumes);
    Save::RegisterPostSavePlayerDataCallback(UnhideModCostumes);
    Save::RegisterLoadPlayerDataCallback(LoadModCostumes);

    std::vector<json> outfits = GetCustomOutfits();
    if (outfits.empty()) {
        Logger::Log(Info) << "No outfit mods found";
        return;
    }

    for (auto& j : outfits) {
        try {
            std::string assetName     = j.at("asset_name").get<std::string>();
            std::string displayName   = j.at("display_name").get<std::string>();
            std::string characterName = j.at("character").get<std::string>();

            int character = ParseCharacter(characterName);
            if (character < 0) {
                Logger::Log(Error) << "Unknown character '" << characterName
                                   << "' (expected boy, adult, kaine or emil)";
                continue;
            }
            if (assetName.empty()) {
                Logger::Log(Error) << "Empty asset_name for '" << displayName << "'.";
                continue;
            }

            int id = s_nextId[character]++;
            s_outfits.push_back({ assetName, assetName + "_cs", displayName, character, id });
            Logger::Log(Info) << "Registered '" << displayName << "' (asset '" << assetName
                              << "') as costume #" << id << " for character " << character;
        }
        catch (const std::exception& e) {
            Logger::Log(Error) << "Error parsing outfit json: " << e.what();
        }
    }
}

const char* GetOutfitAssetName(int character, int costumeId) {
    const Outfit* o = FindOutfit(character, costumeId);
    return o ? o->assetName.c_str() : nullptr;
}

const char* GetOutfitCsAssetName(int character, int costumeId) {
    const Outfit* o = FindOutfit(character, costumeId);
    return o ? o->csAssetName.c_str() : nullptr;
}

const char* GetStoryAssetBaseModel(const char* assetName) {
    if (!assetName) return nullptr;
    for (const auto& o : s_outfits) {
        if (o.csAssetName != assetName) continue;
        switch (o.character) {
            case Kaine: return "kaine010"; // her companion and story model
            default:    return nullptr;
        }
    }
    return nullptr;
}

const char* GetOutfitDisplayName(int character, int costumeId) {
    const Outfit* o = FindOutfit(character, costumeId);
    return o ? o->displayName.c_str() : nullptr;
}

int GetMaxCustomCostumeId(int character) {
    int best = -1;
    for (auto& o : s_outfits)
        if (o.character == character && o.costumeId > best)
            best = o.costumeId;
    return best;
}

}
