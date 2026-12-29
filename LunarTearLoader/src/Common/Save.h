#pragma once
#include <string>
#include <optional>
#include <vector>
#include <span>
#include <functional>


namespace Save {


	void saveActiveDataToDisk(uint32_t slot);
	void loadActiveDataFromDisk(uint32_t slot);
	void copySlot(uint32_t srcSlot, uint32_t dstSlot);
	void clearSlot(uint32_t slot);

	// Save to and fetch from the active Lunar Tear save data
	// Keys must be unique, you should prefix with your author name or mod name to avoid collisions


	void setString(const std::string& key, const std::string& val);
	std::optional<std::string> getString(const std::string& key);

	// For data that is not tied to one slot: stored so that every slot holds it
	void setStringInEverySlot(const std::string& key, const std::string& val);
	// Reads a key written by setStringInEverySlot straight from the file, so it can
	// be used before any slot is loaded
	std::optional<std::string> getStringFromDisk(const std::string& key);

	// Will be automatically encoded and decoded in base16
	void setBinary(const std::string& key, std::span<const std::byte> data);
	std::optional<std::vector<std::byte>> getBinary(const std::string& key);


	// The below functions are to help make sure that all saves are vanilla compatible. 
	//  Any modded state should be removed from the main playerData and saved using the above functions, 
	//  then restored on save load.
	// The save callbacks also run whenever the game writes its progress block (the options
	//  menu's OK, the volatile backup); the load callbacks also run when loading from the backup.
	

	// Called just before active save data (or the game's shared progress block) is saved into GAMEDATA
	void RegisterPreSavePlayerDataCallback(std::function<void()>func);
	// Called just after active save data (or the game's shared progress block) is saved into GAMEDATA
	void RegisterPostSavePlayerDataCallback(std::function<void()>func);

	// Called just after an data slot from GAMEDATA is loaded into active data
	void RegisterLoadPlayerDataCallback(std::function<void()>func);


	void exePreSaveCallbacks();
	void exePostSaveCallbacks();
	void exePostLoadCallbacks();

	

}