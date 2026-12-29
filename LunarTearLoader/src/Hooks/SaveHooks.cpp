#include "Common/Save.h"
#include "Hooks/Hooks.h"
#include "Game/Globals.h"
#include "Common/Logger.h"

using enum Logger::LogCategory;

/*
Slots 0-2: Nier
Slots 3-5: Kaine
Slot 6: Most recently loaded save is copied into here upon completing ending D, reloaded afterwards.

*/

namespace {

    // The aim of these hooks is to shadow the games movment of save data to allow modders to 
    //   consistenly save data without steganography


    // loads the given slot into active data
    typedef bool(__fastcall* loadPlayerData_t)(void* gamedata, uint32_t slot);
    loadPlayerData_t loadPlayerData_original = nullptr;

    // saves active data to given slot
    typedef void(__fastcall* savePlayerData_t)(void* gamedata, uint32_t slot, bool param_3, bool param_4);
    savePlayerData_t savePlayerData_original = nullptr;

    // loads slot 7 into active data
    typedef void(__fastcall* loadFrom7thSlot_t)(void* param_1, uint8_t param_2);
    loadFrom7thSlot_t loadFrom7thSlot_original = nullptr;

    // loads given slot (not active data!) into slot 7
    // Also alters the bitmask to invalidate slots 0-2
    typedef void(__fastcall* saveTo7thSlot_t)(void* gamedata, uint32_t slot);
    saveTo7thSlot_t saveTo7thSlot_original = nullptr;


    // Called for the options menus OK and a new game
    typedef void(__fastcall* copyProgressBlock_t)(void* gamedata);
    copyProgressBlock_t copyProgressBlock_original = nullptr;
    copyProgressBlock_t copyProgressBlockOnEvent_original = nullptr;

    // Not a save, but the same data so run the same callbacks so mod data stays out of it
    void copyProgressBlock_detoured(void* gamedata) {
        Save::exePreSaveCallbacks();
        copyProgressBlock_original(gamedata);
        Save::exePostSaveCallbacks();
    }

    void copyProgressBlockOnEvent_detoured(void* gamedata) {
        Save::exePreSaveCallbacks();
        copyProgressBlockOnEvent_original(gamedata);
        Save::exePostSaveCallbacks();
    }

    typedef void(__fastcall* copyToProgressBlock_t)(void* source);
    copyToProgressBlock_t copyToProgressBlock_original = nullptr;
    typedef bool(__fastcall* copyToProgressBlockOnLoad_t)(void* source);
    copyToProgressBlockOnLoad_t copyToProgressBlockOnLoad_original = nullptr;

    void copyToProgressBlock_detoured(void* source) {
        copyToProgressBlock_original(source);
        Save::exePostLoadCallbacks();
    }

    bool copyToProgressBlockOnLoad_detoured(void* source) {
        const bool res = copyToProgressBlockOnLoad_original(source);
        Save::exePostLoadCallbacks();
        return res;
    }

    bool loadPlayerData_detoured(void* gamedata, uint32_t slot) {

        bool res = loadPlayerData_original(gamedata, slot);
        if (!res) {
            return false;
        }
        
        Save::loadActiveDataFromDisk(slot);
        Save::exePostLoadCallbacks();

        return true;
    }

    void savePlayerData_detoured(void* gamedata, uint32_t slot, bool param_3, bool param_4) {
    
        Save::exePreSaveCallbacks();

        savePlayerData_original(gamedata, slot, param_3, param_4);
        Save::saveActiveDataToDisk(slot);

        Save::exePostSaveCallbacks();
    }
    void loadFrom7thSlot_detoured(void* param_1, uint8_t param_2) {
    
        loadFrom7thSlot_original(param_1,   param_2);
        Save::loadActiveDataFromDisk(6);

        Save::exePostLoadCallbacks();

    }
    void saveTo7thSlot_detoured(void* gamedata, uint32_t slot) {
    

        Save::exePreSaveCallbacks();
        saveTo7thSlot_original(gamedata, slot);
        Save::exePostSaveCallbacks();
        Save::copySlot(slot, 6);

        // The game here clears slots 1-3
        Save::clearSlot(0);
        Save::clearSlot(1);
        Save::clearSlot(2);

    }
}




bool InstallSaveHooks() {

    void* loadPlayerData_target = (void*)(g_processBaseAddress + 0x3be800);
    void* savePlayerData_target = (void*)(g_processBaseAddress + 0x3be880);
    void* loadFrom7thSlot_target = (void*)(g_processBaseAddress + 0x4b1940);
    void* saveTo7thSlot_target = (void*)(g_processBaseAddress + 0x3bf700);


    InstallHook(loadPlayerData_target, &loadPlayerData_detoured, &loadPlayerData_original, "loadPlayerData");
    InstallHook(savePlayerData_target, &savePlayerData_detoured, &savePlayerData_original, "savePlayerData");
    InstallHook(loadFrom7thSlot_target, &loadFrom7thSlot_detoured, &loadFrom7thSlot_original, "loadFrom7thSlot");
    InstallHook(saveTo7thSlot_target, &saveTo7thSlot_detoured, &saveTo7thSlot_original, "saveTo7thSlot");
    InstallHook((void*)(g_processBaseAddress + 0x3bea00), &copyProgressBlock_detoured, &copyProgressBlock_original, "copyProgressBlock");
    InstallHook((void*)(g_processBaseAddress + 0x3bf7d0), &copyProgressBlockOnEvent_detoured, &copyProgressBlockOnEvent_original, "copyProgressBlock (story event)");
    InstallHook((void*)(g_processBaseAddress + 0x3be860), &copyToProgressBlock_detoured, &copyToProgressBlock_original, "copyToProgressBlock (new game)");
    InstallHook((void*)(g_processBaseAddress + 0x3be700), &copyToProgressBlockOnLoad_detoured, &copyToProgressBlockOnLoad_original, "copyToProgressBlock (after load)");

    return true;
}