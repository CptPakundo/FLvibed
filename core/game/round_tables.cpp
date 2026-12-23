// A gun round's shield damage tables: round_tables.h. The reading is the one space_rounds.cpp ShieldMod did on the game's
// thread until 21 Nov 2026, kept line for line so the tables come out the same (tests\unit\round_tables_test.cpp).
#include "round_tables.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace roundtables
{
static std::string Lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });
    return s;
}

Files ReadFiles(const std::string& dataDir)
{
    Files f;
    f.weapons = ini::Read(dataDir + "EQUIPMENT\\weapon_equip.ini");
    f.constants = ini::Read(dataDir + "constants.ini");
    f.shields = ini::Read(dataDir + "EQUIPMENT\\st_equip.ini");
    f.weaponMods = ini::Read(dataDir + "EQUIPMENT\\weaponmoddb.ini");
    return f;
}

Tables Build(const Files& f, HashFn hash)
{
    Tables t;
    if (!hash)
        return t;
    for (const auto& s : f.weapons)
        if (s.type == "munition")
            if (const auto* n = s.Get("nickname"))
            {
                const u32 id = hash(n->c_str());
                if (const auto* w = s.Get("weapon_type"))
                    t.weaponType[id] = Lower(*w);
                if (const auto* e = s.Get("energy_damage"))
                    t.energyDamage[id] = static_cast<float>(atof(e->c_str()));
            }
    for (const auto& s : f.constants)
        if (s.type == "shieldequipconsts")
            if (const auto* v = s.Get("hull_damage_factor"))
                t.hullDamageFactor = static_cast<float>(atof(v->c_str()));
    for (const auto& s : f.shields)
        if (s.type == "shieldgenerator")
            if (const auto* n = s.Get("nickname"))
                if (const auto* ty = s.Get("shield_type"))
                    t.shieldType[hash(n->c_str())] = Lower(*ty);
    for (const auto& s : f.weaponMods)
        if (s.type == "weapontype")
            if (const auto* n = s.Get("nickname"))
                for (const auto& m : s.All("shield_mod"))
                {
                    const auto fields = ini::Fields(m);
                    if (fields.size() >= 2)
                        t.mods[Lower(*n) + "|" + Lower(fields[0])] = static_cast<float>(atof(fields[1].c_str()));
                }
    return t;
}

float ShieldMod(const Tables& t, u32 munition, u32 shield)
{
    const auto w = t.weaponType.find(munition);
    const auto s = t.shieldType.find(shield);
    if (w == t.weaponType.end() || s == t.shieldType.end())
        return 1;
    const auto m = t.mods.find(w->second + "|" + s->second);
    return m == t.mods.end() ? 1.0f : m->second;
}

float ShieldDamage(const Tables& t, u32 munition, float hullDamage, float shieldMod)
{
    const auto e = t.energyDamage.find(munition);
    return (hullDamage * t.hullDamageFactor + (e == t.energyDamage.end() ? 0.0f : e->second)) * shieldMod;
}

bool Equal(const Tables& a, const Tables& b)
{
    return a.weaponType == b.weaponType && a.energyDamage == b.energyDamage && a.shieldType == b.shieldType && a.mods == b.mods &&
           a.hullDamageFactor == b.hullDamageFactor;
}
} // namespace roundtables
