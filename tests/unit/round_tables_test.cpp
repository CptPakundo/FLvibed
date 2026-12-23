// core\game\round_tables.cpp: the shield damage tables space::IncomingRounds weighs a round by, built at launch on a worker
// since the fix after S3's verifier (audit 299_). The former load (space_rounds.cpp ShieldMod before 21 Nov 2026, kept
// below line for line as the reference) and the new one must give the same tables, the same factor and the same shield
// damage, bit for bit, for every munition and shield: on made-up files, and on the test install's own four files.
#include "game/flhash.h"
#include "game/ini.h"
#include "game/round_tables.h"

#include "test.h"

#include <algorithm>
#include <cstring>
#include <unordered_map>

namespace
{
// The former load and lookups, as space_rounds.cpp had them (a.createId = the hash given).
struct Former
{
    std::unordered_map<u32, float> energyDamage;
    float hullDamageFactor = 0.5f;
    std::unordered_map<u32, std::string> weaponType, shieldType;
    std::unordered_map<std::string, float> mods;

    void Load(const roundtables::Files& files, u32 (*createId)(const char*))
    {
        auto lower = [](std::string s)
        {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(tolower(c)); });
            return s;
        };
        for (const auto& s : files.weapons)
            if (s.type == "munition")
                if (const auto* n = s.Get("nickname"))
                {
                    const u32 id = createId(n->c_str());
                    if (const auto* w = s.Get("weapon_type"))
                        weaponType[id] = lower(*w);
                    if (const auto* e = s.Get("energy_damage"))
                        energyDamage[id] = static_cast<float>(atof(e->c_str()));
                }
        for (const auto& s : files.constants)
            if (s.type == "shieldequipconsts")
                if (const auto* f = s.Get("hull_damage_factor"))
                    hullDamageFactor = static_cast<float>(atof(f->c_str()));
        for (const auto& s : files.shields)
            if (s.type == "shieldgenerator")
                if (const auto* n = s.Get("nickname"))
                    if (const auto* t = s.Get("shield_type"))
                        shieldType[createId(n->c_str())] = lower(*t);
        for (const auto& s : files.weaponMods)
            if (s.type == "weapontype")
                if (const auto* n = s.Get("nickname"))
                    for (const auto& m : s.All("shield_mod"))
                    {
                        const auto f = ini::Fields(m);
                        if (f.size() >= 2)
                            mods[lower(*n) + "|" + lower(f[0])] = static_cast<float>(atof(f[1].c_str()));
                    }
    }
    float ShieldMod(u32 munitionArch, u32 shieldArch) const
    {
        const auto w = weaponType.find(munitionArch);
        const auto s = shieldType.find(shieldArch);
        if (w == weaponType.end() || s == shieldType.end())
            return 1;
        const auto m = mods.find(w->second + "|" + s->second);
        return m == mods.end() ? 1.0f : m->second;
    }
    float ShieldDamage(u32 munition, float hullDamage, float shieldMod) const // IncomingRounds' expression
    {
        const auto e = energyDamage.find(munition);
        return (hullDamage * hullDamageFactor + (e == energyDamage.end() ? 0.0f : e->second)) * shieldMod;
    }
};

bool SameBits(float a, float b) { return std::memcmp(&a, &b, sizeof a) == 0; }

std::vector<ini::Section> Sections(const char* text) { return ini::Parse(std::vector<char>(text, text + strlen(text))); }

// The former and the new agree on the tables and, for every munition x shield (and none, and an unknown of each), on the
// factor and the shield damage at several hull damages, bit for bit. Returns the pairs compared.
int Compare(const roundtables::Files& files)
{
    Former f;
    f.Load(files, flhash::CreateId);
    const roundtables::Tables t = roundtables::Build(files, flhash::CreateId);
    CHECK(t.weaponType == f.weaponType && t.energyDamage == f.energyDamage && t.shieldType == f.shieldType && t.mods == f.mods);
    CHECK(SameBits(t.hullDamageFactor, f.hullDamageFactor));
    std::vector<u32> munitions = {0, 0x12345678u}, shields = {0, 0x87654321u};
    for (const auto& w : f.weaponType)
        munitions.push_back(w.first);
    for (const auto& e : f.energyDamage)
        munitions.push_back(e.first);
    for (const auto& s : f.shieldType)
        shields.push_back(s.first);
    int pairs = 0, wrong = 0;
    for (u32 mu : munitions)
        for (u32 sh : shields)
        {
            const float a = roundtables::ShieldMod(t, mu, sh), b = f.ShieldMod(mu, sh);
            bool same = SameBits(a, b);
            for (float hull : {0.0f, 1.0f, 97.0f, 133.33f, 1200.0f})
                same = same && SameBits(roundtables::ShieldDamage(t, mu, hull, a), f.ShieldDamage(mu, hull, b));
            wrong += !same, ++pairs;
        }
    CHECK(wrong == 0);
    return pairs;
}
} // namespace

void Test_round_tables()
{
    // made-up files: case, a munition with no weapon type, a shield_mod line short of a factor, two constants sections
    roundtables::Files files;
    files.weapons = Sections("[Munition]\nnickname = li_gun01_ammo\nweapon_type = W_Laser01\nenergy_damage = 12.5\n"
                             "[Munition]\nnickname = no_type_ammo\nenergy_damage = 3\n"
                             "[Gun]\nnickname = li_gun01\n");
    files.constants = Sections("[ShieldEquipConsts]\nHULL_DAMAGE_FACTOR = 0.25\n[Other]\nhull_damage_factor = 9\n");
    files.shields = Sections("[ShieldGenerator]\nnickname = shield01\nshield_type = S_Graviton\n");
    files.weaponMods = Sections("[WeaponType]\nnickname = W_Laser01\nshield_mod = S_graviton, 1.5\nshield_mod = S_bad\n");
    CHECK(files.Sections() == 7);
    CHECK(Compare(files) > 0);
    const roundtables::Tables t = roundtables::Build(files, flhash::CreateId);
    const u32 gun = flhash::CreateId("li_gun01_ammo"), sh = flhash::CreateId("shield01");
    CHECK(t.weaponType.size() == 1 && t.energyDamage.size() == 2 && t.shieldType.size() == 1 && t.mods.size() == 1);
    CHECK(t.hullDamageFactor == 0.25f && t.weaponType.at(gun) == "w_laser01" && t.mods.count("w_laser01|s_graviton") == 1);
    CHECK(roundtables::ShieldMod(t, gun, sh) == 1.5f && roundtables::ShieldMod(t, gun, 0) == 1 && roundtables::ShieldMod(t, 0, sh) == 1);
    CHECK(roundtables::ShieldDamage(t, gun, 100, 1.5f) == (100 * 0.25f + 12.5f) * 1.5f);
    CHECK(roundtables::Equal(t, roundtables::Build(files, flhash::CreateId)) && !roundtables::Equal(t, roundtables::Tables()));
    // no hash, or no files: the tables' "unknown", which is the former load's with its files missing (factor 1, energy 0,
    // hull factor 0.5): what a round gets while the tables are not published
    const roundtables::Tables none = roundtables::Build(files, nullptr);
    CHECK(none.weaponType.empty() && none.mods.empty() && none.hullDamageFactor == 0.5f);
    CHECK(roundtables::ShieldMod(none, gun, sh) == 1 && roundtables::ShieldDamage(none, gun, 100, 1) == 50.0f);
    CHECK(Compare(roundtables::Files()) == 4);
    const roundtables::Files missing = roundtables::ReadFiles(TempPath("nothing_here\\"));
    CHECK(missing.Sections() == 0 && roundtables::Equal(roundtables::Build(missing, flhash::CreateId), roundtables::Tables()));

    // the test install's own files: the same tables and numbers for its every munition and shield
    if (!NeedInstall("the round tables from the install's DATA"))
        return;
    const roundtables::Files real = roundtables::ReadFiles(g_test.install + "\\DATA\\");
    CHECK(real.weapons.size() > 100 && real.shields.size() > 10 && real.weaponMods.size() > 5 && !real.constants.empty());
    const int pairs = Compare(real);
    const roundtables::Tables rt = roundtables::Build(real, flhash::CreateId);
    CHECK(rt.weaponType.size() > 50 && rt.shieldType.size() > 10 && rt.mods.size() > 10);
    if (g_test.verbose)
        printf("  round tables: %zu sections, %zu munitions, %zu shields, %zu factors, hull factor %g, %d pairs compared\n", real.Sections(),
               rt.weaponType.size(), rt.shieldType.size(), rt.mods.size(), rt.hullDamageFactor, pairs);
}
