// The game data a gun round's shield damage is weighed by (space::IncomingRounds: Round::shieldMod, shieldDamage), as
// pure functions: weapon_equip.ini [Munition] weapon_type and energy_damage, constants.ini [ShieldEquipConsts]
// HULL_DAMAGE_FACTOR, st_equip.ini [ShieldGenerator] shield_type, weaponmoddb.ini [WeaponType] shield_mod = <shield_type>,
// <factor>. The tables were loaded on the game's thread by the first round that needed them (a 13-20 ms frame at the first
// enemy fire of a session: audit 299_ VERIFIER); space_rounds.cpp now builds them once at launch on a worker thread with
// these functions, which read files and hash nicknames (flhash, the export's own hash) and call nothing of the game, so the
// unit tests run them (tests\unit\round_tables_test.cpp: the same tables and numbers as the former load).
#pragma once
#include "common.h"
#include "ini.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace roundtables
{
struct Tables
{
    std::unordered_map<u32, std::string> weaponType; // munition id -> weapon_type (lower case)
    std::unordered_map<u32, float> energyDamage;     // munition id -> energy_damage
    std::unordered_map<u32, std::string> shieldType; // shield generator id -> shield_type (lower case)
    std::unordered_map<std::string, float> mods;     // "weapon|shield" (lower case) -> factor
    float hullDamageFactor = 0.5f;                   // constants.ini's, 0.5 when it says none
};

// The four files' sections.
struct Files
{
    std::vector<ini::Section> weapons, constants, shields, weaponMods;
    size_t Sections() const { return weapons.size() + constants.size() + shields.size() + weaponMods.size(); }
};
// `dataDir`: the DATA folder with its trailing backslash (the game: ini::DataPath("")). A missing file reads as none.
Files ReadFiles(const std::string& dataDir);

typedef u32 (*HashFn)(const char* nickname); // the nickname's id (flhash::CreateId; the game's CreateID for the check)
Tables Build(const Files& f, HashFn hash);

// A munition's factor against a shield generator: 1 when either is unknown (no shield: 0).
float ShieldMod(const Tables& t, u32 munition, u32 shield);
// The damage a round does to a shield that is up: (hull damage x the factor of constants.ini + energy_damage) x shieldMod
// (verified 19 Oct 2026: predicted / measured ~0.94 vs 2 police fighters).
float ShieldDamage(const Tables& t, u32 munition, float hullDamage, float shieldMod);

bool Equal(const Tables& a, const Tables& b);
} // namespace roundtables
