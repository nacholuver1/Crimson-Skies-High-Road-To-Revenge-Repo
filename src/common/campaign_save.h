#pragma once
// How the upgraded Mini-Gyro is kept in a save, so that every version of the game can read it.
//
// The game has no upgraded Mini-Gyro. Kept as the game keeps its own upgrades, g_PF_Minigyro=2 and
// g_Player0Plane=PF_Minigyro_Upgrade, the save would name a plane that the game, an older version of the port, or this one
// with the campaign planes off does not have. So the save says that the Mini-Gyro is owned, with a letter after the number:
//     g_PF_Minigyro=1u
//     g_Player0Plane=PF_Minigyro
// The game writes each variable to the save as text, sets it to the same text when it loads, and its atoi stops at the
// letter: 1, owned. Only where the upgrade is in use are the two read as "2" and "PF_Minigyro_Upgrade".
//
// Plain C++ without the game: tools/test_campaign_save.cpp runs it with the game's own code for loading and saving.
#include <cstdint>

namespace campaign_save {

constexpr uint32_t kManager = 0x3219C8;  // a pointer to the object with the game's variables

// texts for the game's memory; each index is a place in kTexts
enum Text : int { kNone = -1, kOwnedUpgraded, kUpgraded, kOwned, kPlane, kUpgradedPlane, kTexts_ };
extern const char* const kTexts[kTexts_];

// a variable as it is kept, or null; base: the game's memory
const uint8_t* Find(const uint8_t* base, const char* name);

// At setVar: what to keep in place of the value, for every variable and with the option on or off. caller: where setVar
// returns to
Text Keep(const uint8_t* base, const uint8_t* name, const uint8_t* value, uint32_t caller);

// At getVar, with the upgrade in use: what to answer in place of the kept value
Text Answer(const uint8_t* base, const uint8_t* name, const uint8_t* kept);

}  // namespace campaign_save
