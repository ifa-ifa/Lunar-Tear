#pragma once

namespace costume {

    enum Character : int {
        Act1Nier = 0,
        Act2Nier = 1,
        Kaine    = 2,
        Emil     = 3,
    };

    constexpr int numCharacters = 4;

    void InitCostumeSystem();

    const char* GetOutfitAssetName(int character, int costumeId);

    // The cutscene key: asset name + "_cs" (the story-structure descriptor
    // create-costume-asset emits). It misses the gameplay cache, so cutscene
    // loads still fresh-load and register the actor. nullptr if no mod outfit
    const char* GetOutfitCsAssetName(int character, int costumeId);

    // The vanilla model a mod outfit's story asset (asset name + "_cs") stands
    // in for, nullptr for any other name. The game keys some model data by model
    // name, and a mod asset's name is not one it knows
    const char* GetStoryAssetBaseModel(const char* assetName);

    // Display name for (character, costumeId) if it's a mod outfit, else nullptr
    const char* GetOutfitDisplayName(int character, int costumeId);

    // Highest mod costume number for a character, -1 if none; the cursor wraps at max(6, this)
    int GetMaxCustomCostumeId(int character);

    // True for a number the game itself knows: a vanilla costume, or a registered mod outfit
    bool IsCostumeValueValid(int character, int costumeId);

}
