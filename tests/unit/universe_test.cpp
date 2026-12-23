// core\game\universe_data.cpp (the universe tables the autopilot steers by, on ini::Read since 29 Oct 2026):
// 1. the proof that HD Edition is unchanged: on every [system] of the install's universe.ini the new reader gives
//    exactly the tables of the text parsers it replaced (tests\unit\universe_legacy.cpp, frozen) - system file, encounter
//    levels, strict zones (why + exclusions), lethal spheres (same floats, same order), planet dock rings - under the
//    default zone rules and a second set that moves both thresholds;
// 2. vanilla 1.1 (BINI inis; research\game\Vanilla when present): the old parsers saw nothing there, the new one sees the
//    systems' lethal spheres, strict fields and dock rings (SWEEP_2026-10-29 #5).
#include "test.h"

#include "game/flhash.h"
#include "game/ini.h"
#include "game/universe_data.h"

#include <windows.h>

#include <algorithm>

namespace legacy
{
std::string SystemFile(const std::string& data, u32 system, unidata::IdFn createId);
unidata::System ParseSystem(const std::string& data, const std::string& file, unidata::IdFn createId,
                            float lethalDamage, float strictDamage);
} // namespace legacy

static u32 Id(const char* nickname) { return flhash::CreateId(nickname); }

static bool Same(const unidata::System& a, const unidata::System& b)
{
    if (a.levels != b.levels || a.dockRings != b.dockRings || a.strict.size() != b.strict.size() ||
        a.lethal.size() != b.lethal.size())
        return false;
    for (const auto& z : a.strict)
    {
        const auto o = b.strict.find(z.first);
        if (o == b.strict.end() || o->second.why != z.second.why || o->second.exclusions != z.second.exclusions)
            return false;
    }
    for (size_t i = 0; i < a.lethal.size(); ++i)
        if (memcmp(&a.lethal[i], &b.lethal[i], sizeof(unidata::LethalSphere)) != 0)
            return false;
    return true;
}

struct Totals
{
    int systems = 0, levels = 0, strict = 0, lethal = 0, rings = 0;
    void Add(const unidata::System& s)
    {
        ++systems, levels += static_cast<int>(s.levels.size()), strict += static_cast<int>(s.strict.size());
        lethal += static_cast<int>(s.lethal.size()), rings += static_cast<int>(s.dockRings.size());
    }
};

static std::vector<std::string> SystemNicks(const std::string& data)
{
    std::vector<std::string> out;
    for (const ini::Section& s : ini::Read(data + "UNIVERSE\\universe.ini"))
        if (s.type == "system")
            if (const std::string* n = s.Get("nickname"))
                out.push_back(*n);
    return out;
}

// 3. the worker's part (audit 317_): a system's neighbours from its `goto` lines, BuildSystems' order and skips, Equal.
static void WriteFile(const std::string& path, const char* text)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "wb") == 0 && f)
        fputs(text, f), fclose(f);
}

static void Test_universe_worker_parts()
{
    char tmp[MAX_PATH] = {};
    GetTempPathA(MAX_PATH, tmp);
    const std::string data = std::string(tmp) + "flvibed_universe_test_" + std::to_string(GetCurrentProcessId()) + "\\";
    CreateDirectoryA(data.c_str(), nullptr);
    CreateDirectoryA((data + "UNIVERSE").c_str(), nullptr);
    WriteFile(data + "UNIVERSE\\universe.ini", "[system]\nnickname = Aa01\nfile = aa01.ini\n"
                                               "[system]\nnickname = Bb01\nfile = bb01.ini\n"
                                               "[system]\nnickname = Cc01\n"); // (no file)
    WriteFile(data + "UNIVERSE\\aa01.ini",
              "[Object]\nnickname = Aa01_to_Bb01\ngoto =  Bb01 , Bb01_to_Aa01, gate_tunnel_bretonia\n"
              "[Object]\nnickname = Aa01_hole\ngoto = Aa01, Aa01_b, gate_tunnel_bretonia\n"
              "[Object]\nnickname = Aa01_to_Bb01_2\ngoto = bb01, Bb01_hole, gate_tunnel_bretonia\n"
              "[Zone]\nnickname = Zone_Aa01_goto\ngoto = Cc01\n" // (a zone's goto is no route)
              "[Object]\nnickname = Aa01_to_Cc01\ngoto = Cc01, Cc01_to_Aa01, gate_tunnel_bretonia\n"
              "[Zone]\nnickname = Zone_Aa01_core\nshape = SPHERE\npos = 1, 2, 3\nsize = 500\ndamage = 2000000\n");
    WriteFile(data + "UNIVERSE\\bb01.ini", "[Object]\nnickname = Bb01_to_Aa01\ngoto = Aa01, Aa01_to_Bb01, x\n");
    const std::vector<ini::Section> universe = ini::Read(data + "UNIVERSE\\universe.ini");
    const u32 a = Id("Aa01"), b = Id("Bb01"), c = Id("Cc01");
    const unidata::System aa = unidata::ParseSystem(data, "aa01.ini", Id, 1000, 0);
    // once each, in file order, case-insensitive (CreateID), its own holes included (the worker skips what it has)
    CHECK(aa.neighbours.size() == 3 && aa.neighbours[0] == b && aa.neighbours[1] == a && aa.neighbours[2] == c);
    CHECK(aa.lethal.size() == 1);
    CHECK(unidata::Equal(aa, aa));
    unidata::System other = aa;
    other.lethal[0].radius = 501;
    CHECK(!unidata::Equal(aa, other));
    other = aa, other.neighbours.pop_back();
    CHECK(!unidata::Equal(aa, other));
    other = aa, other.fieldKinds[1] = 2;
    CHECK(!unidata::Equal(aa, other));
    // order kept; 0, duplicates, the systems had and a system with no file left out
    const auto built = unidata::BuildSystems(data, universe, {a, 0, b, a, c}, {}, Id, 1000, 0);
    CHECK(built.size() == 2 && built[0].first == a && built[1].first == b);
    CHECK(built.size() == 2 && unidata::Equal(built[0].second, aa));
    CHECK(built.size() == 2 && built[1].second.neighbours.size() == 1 && built[1].second.neighbours[0] == a);
    CHECK(unidata::BuildSystems(data, universe, {a, b}, {a}, Id, 1000, 0).size() == 1);
    CHECK(unidata::BuildSystems(data, universe, {}, {}, Id, 1000, 0).empty());
    DeleteFileA((data + "UNIVERSE\\universe.ini").c_str());
    DeleteFileA((data + "UNIVERSE\\aa01.ini").c_str());
    DeleteFileA((data + "UNIVERSE\\bb01.ini").c_str());
    RemoveDirectoryA((data + "UNIVERSE").c_str());
    RemoveDirectoryA(data.c_str());
}

void Test_universe()
{
    Test_universe_worker_parts();
    if (!NeedInstall("the universe tables (HDE data)"))
        return;
    const std::string data = g_test.install + "\\DATA\\";
    const std::vector<ini::Section> universe = ini::Read(data + "UNIVERSE\\universe.ini");
    const std::vector<std::string> nicks = SystemNicks(data);
    CHECK(nicks.size() > 40);
    const float rules[2][2] = {{1000, 0}, {100, 50}}; // {lethalDamage, strictDamage}: the defaults, then both moved
    Totals t;
    int differ = 0;
    for (const std::string& n : nicks)
    {
        const u32 id = Id(n.c_str());
        const std::string file = unidata::SystemFile(universe, id, Id);
        CHECK(file == legacy::SystemFile(data, id, Id));
        if (file.empty())
            continue;
        for (const auto& r : rules)
        {
            const unidata::System now = unidata::ParseSystem(data, file, Id, r[0], r[1]);
            const bool same = Same(now, legacy::ParseSystem(data, file, Id, r[0], r[1]));
            CHECK(same);
            if (!same)
                ++differ, fprintf(stderr, "  universe: %s (%s) differs from the text parsers (rules %g / %g)\n",
                                  n.c_str(), file.c_str(), r[0], r[1]);
            if (r == rules[0])
                t.Add(now);
        }
    }
    // the tables are not empty by accident: HDE's Li01 has Planet Manhattan's core, its dock ring and minefields
    CHECK(t.lethal > 50 && t.strict > 50 && t.rings > 20 && t.levels > 100);
    // the fields by kind (the haptics' grit and static): Li01's own rows
    {
        const unidata::System li01 = unidata::ParseSystem(data, unidata::SystemFile(universe, Id("Li01"), Id), Id, 1000, 0);
        const auto kind = [&li01](const char* zone) {
            const auto f = li01.fieldKinds.find(Id(zone));
            return f == li01.fieldKinds.end() ? 0 : f->second;
        };
        CHECK(kind("Zone_Li01_Pittsburgh_debris_001") == 1);
        CHECK(kind("Zone_Li01_Pittsburgh_Pirate_Base_Nebula") == 2);
        CHECK(kind("no_such_zone") == 0);
        // the systems its gates and holes lead to (li01.ini's goto lines: Li02-Li05, Iw03), what the worker builds next
        const auto leads = [&li01](const char* sys) {
            return std::find(li01.neighbours.begin(), li01.neighbours.end(), Id(sys)) != li01.neighbours.end();
        };
        CHECK(leads("Li02") && leads("Li03") && leads("Li04") && leads("Li05") && leads("Iw03") && !leads("Rh01"));
    }
    // the worker's batch: every system in one call, each the same tables as its own parse (the game's thread's former one)
    {
        std::vector<u32> ids;
        for (const std::string& n : nicks)
            ids.push_back(Id(n.c_str()));
        const auto all = unidata::BuildSystems(data, universe, ids, {}, Id, 1000, 0);
        CHECK(static_cast<int>(all.size()) == t.systems && all.size() > 40); // (the systems with a file)
        int same = 0;
        for (const auto& s : all)
            same += unidata::Equal(s.second, unidata::ParseSystem(data, unidata::SystemFile(universe, s.first, Id), Id, 1000, 0));
        CHECK(same == static_cast<int>(all.size()));
    }
    if (g_test.verbose || differ)
        printf("  universe HDE: %d systems, identical to the text parsers; %d zone levels, %d strict zones, %d lethal "
               "spheres, %d dock rings\n",
               t.systems, t.levels, t.strict, t.lethal, t.rings);

    // vanilla 1.1: BINI. The old parsers read nothing there; the new reader reads the same kinds of tables.
    const std::string vanilla = g_test.install + "\\..\\..\\research\\game\\Vanilla\\Freelancer\\DATA\\";
    if (GetFileAttributesA((vanilla + "UNIVERSE\\universe.ini").c_str()) == INVALID_FILE_ATTRIBUTES)
        return;
    const std::vector<ini::Section> vu = ini::Read(vanilla + "UNIVERSE\\universe.ini");
    Totals v, old;
    for (const std::string& n : SystemNicks(vanilla))
    {
        const u32 id = Id(n.c_str());
        const std::string file = unidata::SystemFile(vu, id, Id);
        if (file.empty())
            continue;
        v.Add(unidata::ParseSystem(vanilla, file, Id, 1000, 0));
        const std::string oldFile = legacy::SystemFile(vanilla, id, Id);
        if (!oldFile.empty())
            old.Add(legacy::ParseSystem(vanilla, oldFile, Id, 1000, 0));
    }
    CHECK(v.systems > 40 && v.lethal > 50 && v.strict > 50 && v.rings > 20);
    CHECK(old.lethal == 0 && old.strict == 0 && old.rings == 0); // what the autopilot had on vanilla until now
    if (g_test.verbose)
        printf("  universe vanilla: %d systems; %d zone levels, %d strict zones, %d lethal spheres, %d dock rings (the "
               "text parsers: %d systems found)\n",
               v.systems, v.levels, v.strict, v.lethal, v.rings, old.systems);
}
