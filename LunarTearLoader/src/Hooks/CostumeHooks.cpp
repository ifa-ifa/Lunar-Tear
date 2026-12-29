#include "Hooks/Hooks.h"
#include <Windows.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include "Common/Logger.h"
#include "Game/Globals.h"
#include "Game/Costumes.h"
#include "Common/Save.h"


// Ahaha, il be completely honest. Im not entirely sure whats happening in this file. Theres no way in hell
// I could have possibly reverse engineered and implemented this without at least a sprinkle of vibe coding. I mean
// the original game code for this stuff is just absurd, i think its fair for me to do a little nonsense too.

namespace {

    constexpr uint64_t kCharaAssetLookupOffset    = 0x3f83c0; // (table, name) -> entry*        get-only
    constexpr uint64_t kCharaAssetGetOrLoadOffset = 0x3f8060; // (table, name, type, flags) -> entry*
    constexpr uint64_t kGetCostumeModelNameOffset = 0x392b60; // (name) -> char*  cutscene/script model resolver
    constexpr uint64_t kModelNameOffset           = 0x392c10; // (name) -> char*  sibling resolver, rows 4-7 copy
    constexpr uint64_t kNierModelExistsOffset     = 0x394e90; // (name) -> bool   true when name is a Nier model

    constexpr uint64_t kWriteCostumesOffset       = 0x4914d0; // (widget, dir)  cursor dispatcher
    constexpr uint64_t kCostumeSelectorOffset     = 0x496170; // (widget)       label dispatcher
    constexpr uint64_t kRowValidatorOffset        = 0x4944a0; // (widget, row, dir) -> char
    constexpr uint64_t kRowBaseOffset             = 0x48c940; // (rowArray*) -> int
    constexpr uint64_t kSetRowLabelOffset         = 0x4a3070; // (optionList, row, char*)
    constexpr uint64_t kCostumeAvailableOffset    = 0x3b3c60; // (endingsData*, id) -> char

    constexpr uint64_t kApplySettingsOffset     = 0x495180; // (widget)         options OK, per screen

    constexpr uint32_t kSnowAssetTypeChara = 0; // SnowAssetType::CHARA

    constexpr uint64_t kBoyCostumeOffset   = 0x11fdfb0;
    constexpr uint64_t kAdultCostumeOffset = 0x11fdfb4;
    constexpr uint64_t kKaineCostumeOffset = 0x11fdfb8;
    // 0x11fdfbc is the Emil costume number; kept as a wardrobe slot only (no outfit remap yet)

    constexpr uint32_t kPlayerModelIdOffset = 0x28; // 4 = Kaine, 1 = forced-standard, else Nier
    constexpr uint32_t kAdultFlagAOffset    = 0x540; // bit 0x2c
    constexpr uint32_t kAdultFlagBOffset    = 0x570; // bit 0x16

    constexpr uint32_t kWidgetStateField         = 0x81c4; // int, 10 = costume screen
    constexpr uint32_t kWidgetOptionListField    = 0x8228; // OptionSettingListWidget*
    constexpr uint32_t kWidgetRowArrayField      = 0x83f8; // row base array
    constexpr uint32_t kWidgetSelectedRowField   = 0x8424; // uint
    constexpr uint32_t kWidgetCostumesField      = 0x70;   // int[4] boy/adult/kaine/emil
    constexpr uint32_t kWidgetSelectedOrbField = 0x193;  // byte (Emil orb toggle)
    constexpr uint32_t kOptionListRowCountField  = 0x80;   // int (rows + 1)
    constexpr int      kWidgetStateCostumes      = 10;

    typedef void* (__fastcall* CharaAssetLookup_t)(void* table, const char* name);
    CharaAssetLookup_t CharaAssetLookup_original = nullptr;

    typedef void* (__fastcall* CharaAssetGetOrLoad_t)(void* table, const char* name, uint32_t type, uint32_t flags);
    CharaAssetGetOrLoad_t CharaAssetGetOrLoad = nullptr;

    typedef char  (__fastcall* CostumeAvailable_t)(void* endingsData, int id);
    CostumeAvailable_t CostumeAvailable_original = nullptr;

    using costume::IsCostumeValueValid;

    void SanitizeCostumeGlobal(int charId) {
        int* g = reinterpret_cast<int*>(g_processBaseAddress + kBoyCostumeOffset + 4 * charId);
        if (!IsCostumeValueValid(charId, *g)) {
            Logger::Log(Info) << "Costume #" << *g << " for character " << charId
                              << " no longer exists (outfit mod uninstalled?); resetting to standard";
            *g = 0;
        }
    }

    // The base model name the game resolves for each character.
    const char* BaseModelName(int character) {
        switch (character) {
            case costume::Act1Nier: return "nier013";
            case costume::Act2Nier: return "nier025";
            case costume::Kaine:    return "kaine015";
            default:                return nullptr; // Emil outfits are not hooked yet
        }
    }

    bool EqualsIgnoreCase(const char* a, const char* b) {
        while (*a && *b) {
            if (std::tolower((unsigned char)*a) != std::tolower((unsigned char)*b)) return false;
            ++a; ++b;
        }
        return *a == *b;
    }

    bool GetCurrentPlayerCostume(int& outCharacter, int& outCostumeId) {
        if (!playerSaveData) return false;
        char* psd = reinterpret_cast<char*>(playerSaveData);

        const int modelId = *reinterpret_cast<int*>(psd + kPlayerModelIdOffset);
        if (modelId == 4) {
            outCharacter = costume::Kaine;
            outCostumeId = *reinterpret_cast<int*>(g_processBaseAddress + kKaineCostumeOffset);
            return true;
        }
        if (modelId == 1) return false;

        const bool adult = (((*reinterpret_cast<uint64_t*>(psd + kAdultFlagAOffset) >> 0x2c) & 1) != 0) ||
                           (((*reinterpret_cast<uint64_t*>(psd + kAdultFlagBOffset) >> 0x16) & 1) != 0);
        if (adult) {
            outCharacter = costume::Act2Nier;
            outCostumeId = *reinterpret_cast<int*>(g_processBaseAddress + kAdultCostumeOffset);
        } else {
            outCharacter = costume::Act1Nier;
            outCostumeId = *reinterpret_cast<int*>(g_processBaseAddress + kBoyCostumeOffset);
        }
        return true;
    }

    // Companion Kaine (and any cutscene actor using her story model): the game builds
    // her model name itself from her costume number, "kaine-cosa" for 1 up to
    // "kaine-cosd" for 4. A mod outfit has no such name (5 asks for "kaine-cose"),
    // so the load fails and she is left without a model, which crashes on her first
    // update. Vanilla uses the same model for her companion and cutscene roles, so
    // answer with the outfit's cutscene model. Null for a vanilla costume number.
    const char* CompanionKaineModAsset(const char* name) {
        SanitizeCostumeGlobal(costume::Kaine);
        const int kaineId = *reinterpret_cast<int*>(g_processBaseAddress + kKaineCostumeOffset);
        const char* asset = costume::GetOutfitCsAssetName(costume::Kaine, kaineId);
        if (!asset) return nullptr;
        char expected[16];
        snprintf(expected, sizeof(expected), "kaine-cos%c", kaineId + 96);
        return EqualsIgnoreCase(name, expected) ? asset : nullptr;
    }

    void* CharaAssetLookup_detour(void* table, const char* name) {
        if (name) {
            if (Logger::IsActive(Verbose)) {
                Logger::Log(Verbose) << "Chara lookup: '" << name << "'";
            }
            if (const char* csAsset = CompanionKaineModAsset(name)) {
                void* entry = CharaAssetGetOrLoad(table, csAsset, kSnowAssetTypeChara, 2);
                if (entry) {
                    // State of the pack as her model is about to be built
                    const unsigned char* bytes = static_cast<unsigned char*>(entry);
                    if (Logger::IsActive(Verbose)) {
                        Logger::Log(Verbose) << "Companion Kaine outfit '" << csAsset << "': ready "
                                             << (bytes[0x10] != 0) << ", pack data "
                                             << *reinterpret_cast<void* const*>(bytes + 8) << ", timl "
                                             << *reinterpret_cast<const int*>(bytes + 0x32a8);
                    }
                    return entry;
                }
                Logger::Log(Warning) << "Failed to load '" << csAsset
                                   << "' for companion Kaine; falling back to '" << name << "'";
            }
            int character = 0, cosId = 0;
            if (GetCurrentPlayerCostume(character, cosId)) {
                if (!IsCostumeValueValid(character, cosId)) {
                    SanitizeCostumeGlobal(character);
                }
                const char* asset = costume::GetOutfitAssetName(character, cosId);
                if (asset) {
                    // For a mod costume number the game resolves the character's base
                    // model name (the seed has no entry for it), so remap lookups of
                    // that name. Exact-name matching keeps the remap scoped: this is
                    // the generic chara lookup, which also serves other loads.
                    const char* base = BaseModelName(character);
                    if (base && EqualsIgnoreCase(name, base)) {
                        void* entry = CharaAssetGetOrLoad(table, asset, kSnowAssetTypeChara, 1);
                        if (entry) {
                            Logger::Log(Info) << "Loading costume #" << cosId
                                              << " for character " << character << " -> '" << asset
                                              << "' (entry " << entry << ")";
                            return entry;
                        }
                        Logger::Log(Warning) << "Failed to load '" << asset
                                             << "' for costume #" << cosId
                                             << "; falling back to '" << name << "'";
                    }
                }
            }
        }
        return CharaAssetLookup_original(table, name);
    }

    constexpr uint64_t kActorMotionListOffset = 0x147bf0;  // (out, model name) -> out = { count, names }
    constexpr uint64_t kMotionListSetOffset    = 0x3fac20;  // (entry, entry)   builds the entry's motion table

    template <typename T>
    T ReadAt(const void* base, size_t offset) {
        return *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
    }

    // The game holds a motion list per model name
    // Every vanilla name ("KAINE010", "KAINE-COSA" etc) is in it
    typedef void* (__fastcall* ActorMotionList_t)(void* out, const char* modelName);
    ActorMotionList_t ActorMotionList = nullptr;

    typedef void (__fastcall* MotionListSet_t)(void* entry, void* owner);
    MotionListSet_t MotionListSet_original = nullptr;

    // entry layout: name at +0x11 (inline), table pointer +0x3308, table count +0x3310
    constexpr size_t kEntryName      = 0x11;
    constexpr size_t kEntryMotions  = 0x3308;
    constexpr size_t kEntryMotionCount = 0x3310;

    void MotionListSet_detour(void* entry, void* owner) {
        MotionListSet_original(entry, owner);
        char* bytes = static_cast<char*>(entry);
        // Go by the pointer, not the count: reloading a model clears the pointer
        // and leaves the old count in place
        if (*reinterpret_cast<void* const*>(bytes + kEntryMotions)) return; // the game knows this model
        const char* base = costume::GetStoryAssetBaseModel(bytes + kEntryName);
        if (!base) return;

        struct { int count; int pad; const char* names; } list = {};
        ActorMotionList(&list, base);
        if (list.count <= 0 || !list.names) return;

        // Same call the game makes for a model it knows: (entry, owner, names, count)
        typedef void (*Build_t)(void*, void*, const void*, int);
        Build_t build = (*reinterpret_cast<Build_t**>(entry))[0x70 / sizeof(void*)];
        build(entry, owner, list.names, list.count);

        const int* motions = *reinterpret_cast<int**>(bytes + kEntryMotions);
        if (!motions) return;
        int found = 0;
        for (int i = 0; i < list.count; ++i) {
            if (motions[i] >= 0) ++found;
        }
        Logger::Log(Info) << "Model '" << (bytes + kEntryName) << "': motion list of '" << base << "', "
                          << found << " of " << list.count << " motions found";
        if (found == 0) {
            // None of the names are motions of this model: the table would only
            // hold "not found", so leave the model as the game left it
            *reinterpret_cast<int*>(bytes + kEntryMotionCount) = 0;
        }
    }

    typedef bool (__fastcall* NierModelExists_t)(const char* name);
    NierModelExists_t NierModelExists = nullptr;

    typedef char* (__fastcall* GetCostumeModelName_t)(char* name);
    GetCostumeModelName_t GetCostumeModelName_original = nullptr;

    typedef char* (__fastcall* ModelName_t)(char* name);
    ModelName_t ModelName_original = nullptr;

    const char* ResolveModCostumeModel(const char* name) {
        if (NierModelExists(name)) {
            int character = 0, cosId = 0;
            if (GetCurrentPlayerCostume(character, cosId)) {
                const char* asset = costume::GetOutfitCsAssetName(character, cosId);
                if (asset) {
                    if (Logger::IsActive(Verbose)) {
                        Logger::Log(Verbose) << "Cutscene model: costume #" << cosId
                                             << " for character " << character << " -> '" << asset << "'";
                    }
                    return asset;
                }
            }
        } else if (EqualsIgnoreCase(name, "kaine010") || EqualsIgnoreCase(name, "kaine015")) {
            const int kaineId = *reinterpret_cast<int*>(g_processBaseAddress + kKaineCostumeOffset);
            const char* asset = costume::GetOutfitCsAssetName(costume::Kaine, kaineId);
            if (asset) {
                if (Logger::IsActive(Verbose)) {
                    Logger::Log(Verbose) << "Cutscene model: kaine costume #" << kaineId
                                         << " -> '" << asset << "'";
                }
                return asset;
            }
        }
        return nullptr;
    }

    // Both cutscene resolvers share this logic. Each must fall back to its own
    // original: modelName's rows 4-7 copy differs from getCostumeModelName's
    // rows 0-3 (kaine slot 4 aliases cosc), so sharing one original would skew
    // vanilla results.
    char* ResolveCutsceneName(char* name, ModelName_t original) {
        if (name && name[0]) {
            if (const char* asset = ResolveModCostumeModel(name)) {
                return const_cast<char*>(asset);
            }
        }
        return original(name);
    }

    char* GetCostumeModelName_detour(char* name) {
        return ResolveCutsceneName(name, GetCostumeModelName_original);
    }

    char* ModelName_detour(char* name) {
        return ResolveCutsceneName(name, ModelName_original);
    }

    typedef void  (__fastcall* WriteCostumes_t)(void* widget, uint8_t dir);
    WriteCostumes_t WriteCostumes_original = nullptr;

    typedef void  (__fastcall* CostumeSelector_t)(void* widget);
    CostumeSelector_t CostumeSelector_original = nullptr;

    typedef char  (__fastcall* RowValidator_t)(void* widget, uint32_t row, char dir);
    RowValidator_t RowValidator_original = nullptr;

    typedef int   (__fastcall* RowBase_t)(void** rowArray);
    RowBase_t RowBase_original = nullptr;

    typedef void  (__fastcall* SetRowLabel_t)(void* optionList, int row, const char* label);
    SetRowLabel_t SetRowLabel_original = nullptr;

    // Reimplementation of writeCostumes case 10: vanilla cycling plus mod
    // outfits, selectable under the shared IsCostumeValueValid rule
    void WriteCostumes_state10(void* widget, uint8_t dir) {
        char* wp = reinterpret_cast<char*>(widget);
        const uint32_t row = *reinterpret_cast<uint32_t*>(wp + kWidgetSelectedRowField);
        if (!RowValidator_original(widget, row, (char)dir)) return;

        int charId = -1;
        if (row <= 3) {
            charId = (int)row;
        } else if (row == 5) {
            // Emil orb toggle, only once an ending (1 or 2) has been seen.
            if (CostumeAvailable_original(endingsData, 1) ||
                CostumeAvailable_original(endingsData, 2)) {
                uint8_t* orb = reinterpret_cast<uint8_t*>(wp + kWidgetSelectedOrbField);
                *orb = (*orb == 0);
            }
            return;
        } else {
            return; // row 4 is a gap
        }

        int* slot = reinterpret_cast<int*>(wp + kWidgetCostumesField + 4 * charId);
        int id = *slot;
        // The cycle wraps at the highest number registered for this character (6 if none).
        const int maxMod = costume::GetMaxCustomCostumeId(charId);
        const int wrap = (maxMod > 6) ? maxMod : 6;
        for (;;) {
            if (dir == 0) { if (++id > wrap) id = 0; }
            else          { if (--id < 0) id = wrap; }

            if (!IsCostumeValueValid(charId, id)) continue;

            *slot = id;
            Logger::Log(Info) << "Wardrobe: character " << charId << " set to costume #" << id
                              << (costume::GetOutfitAssetName(charId, id) ? " (mod)" : "");
            return;
        }
    }

    void WriteCostumes_detour(void* widget, uint8_t dir) {
        if (*reinterpret_cast<int*>(reinterpret_cast<char*>(widget) + kWidgetStateField) ==
            kWidgetStateCostumes) {
            WriteCostumes_state10(widget, dir);
        } else {
            WriteCostumes_original(widget, dir);
        }
    }


    void CostumeSelector_state10(void* widget) {
        char* wp = reinterpret_cast<char*>(widget);

        for (int row = 0; row < 4; ++row) {
            SanitizeCostumeGlobal(row);
            int* slot = reinterpret_cast<int*>(wp + kWidgetCostumesField + 4 * row);
            if (!IsCostumeValueValid(row, *slot)) *slot = 0;
        }

        CostumeSelector_original(widget);

        void* optionList = *reinterpret_cast<void**>(wp + kWidgetOptionListField);
        const int rowBase = RowBase_original(reinterpret_cast<void**>(wp + kWidgetRowArrayField));
        const int count = *reinterpret_cast<int*>(
            reinterpret_cast<char*>(optionList) + kOptionListRowCountField) - 1;
        for (int i = 0; i < count; ++i) {
            const int row = rowBase + i;
            if (row < 0 || row > 3) continue;
            const int cosId = *reinterpret_cast<int*>(wp + kWidgetCostumesField + 4 * row);
            const char* displayName = costume::GetOutfitDisplayName(row, cosId);
            if (displayName) {
                SetRowLabel_original(optionList, i, displayName);
            }
        }
    }

    void CostumeSelector_detour(void* widget) {
        if (*reinterpret_cast<int*>(reinterpret_cast<char*>(widget) + kWidgetStateField) ==
            kWidgetStateCostumes) {
            CostumeSelector_state10(widget);
        } else {
            CostumeSelector_original(widget);
        }
    }

    // The options menu's OK: writes the screen's settings, the wardrobe's costume
    // numbers included. Unlike the title screen's OK this never copies them into
    // the game's save data, so nothing would put the worn outfits in the sidecar
    // until the next save at a save point. Run the save callbacks here as well:
    // strip and store (pre), then dress the characters again (post).
    typedef void(__fastcall* ApplySettings_t)(void* widget);
    ApplySettings_t ApplySettings_original = nullptr;

    void ApplySettings_detour(void* widget) {
        const bool costumes = *reinterpret_cast<int*>(reinterpret_cast<char*>(widget) + kWidgetStateField) ==
            kWidgetStateCostumes;
        ApplySettings_original(widget);
        if (costumes) {
            Save::exePreSaveCallbacks();
            Save::exePostSaveCallbacks();
        }
    }

}

// True for a number the game itself knows: a vanilla costume, or a registered mod outfit.
// Set up by InstallCostumeHooks, so only call once the hooks are in.
namespace costume {
bool IsCostumeValueValid(int charId, int id) {
    if (id < 0) return false;
    if (GetOutfitAssetName(charId, id)) return true;
    if (id > 6) return false; // vanilla numbers top out at 6
    if (!CostumeAvailable_original(endingsData, id)) return false;
    if (id == 4 && charId != Kaine) return false;
    if (id == 3 && charId == Emil) return false;
    return true;
}
}

bool InstallCostumeHooks() {
    Logger::Log(Info) << "Installing costume hooks...";

    CharaAssetGetOrLoad = reinterpret_cast<CharaAssetGetOrLoad_t>(
        g_processBaseAddress + kCharaAssetGetOrLoadOffset);
    NierModelExists = reinterpret_cast<NierModelExists_t>(
        g_processBaseAddress + kNierModelExistsOffset);
    RowValidator_original = reinterpret_cast<RowValidator_t>(g_processBaseAddress + kRowValidatorOffset);
    RowBase_original = reinterpret_cast<RowBase_t>(g_processBaseAddress + kRowBaseOffset);
    SetRowLabel_original = reinterpret_cast<SetRowLabel_t>(g_processBaseAddress + kSetRowLabelOffset);
    CostumeAvailable_original = reinterpret_cast<CostumeAvailable_t>(
        g_processBaseAddress + kCostumeAvailableOffset);

    bool ok = true;
    ok = InstallHook(
        reinterpret_cast<void*>(g_processBaseAddress + kCharaAssetLookupOffset), // CharaAssetLookup
        &CharaAssetLookup_detour, &CharaAssetLookup_original,
        "CharaAssetLookup (outfit remap)") && ok;

    ActorMotionList = reinterpret_cast<ActorMotionList_t>(
        g_processBaseAddress + kActorMotionListOffset);
    ok = InstallHook(
        reinterpret_cast<void*>(g_processBaseAddress + kMotionListSetOffset),
        &MotionListSet_detour, &MotionListSet_original, "motion list (mod model motions)") && ok;

    ok = InstallHook(
        reinterpret_cast<void*>(g_processBaseAddress + kGetCostumeModelNameOffset), // getCostumeModelName
        &GetCostumeModelName_detour, &GetCostumeModelName_original,
        "getCostumeModelName (cutscene outfit remap)") && ok;

    ok = InstallHook(
        reinterpret_cast<void*>(g_processBaseAddress + kModelNameOffset), // modelName
        &ModelName_detour, &ModelName_original,
        "modelName (cutscene setup outfit remap)") && ok;

    ok = InstallHook(
        reinterpret_cast<void*>(g_processBaseAddress + kWriteCostumesOffset), // writeCostumes
        &WriteCostumes_detour, &WriteCostumes_original,
        "writeCostumes (wardrobe cursor)") && ok;

    ok = InstallHook(
        reinterpret_cast<void*>(g_processBaseAddress + kCostumeSelectorOffset), // costume_selector_outfit_
        &CostumeSelector_detour, &CostumeSelector_original,
        "costume_selector_outfit_ (wardrobe labels)") && ok;

    ok = InstallHook(
        reinterpret_cast<void*>(g_processBaseAddress + kApplySettingsOffset), // options OK
        &ApplySettings_detour, &ApplySettings_original,
        "options apply (wardrobe outfits to the sidecar)") && ok;

    return ok;
}
