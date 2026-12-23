// The universe data of the player's system: the game's zone test, the system file, encounter levels, strict zones
// and lethal spheres, planet dock rings, the area readout and the zones along a segment. Split from space.cpp on
// 24 Oct 2026 (a file move: the functions are unchanged). Since 29 Oct 2026 the tables come from
// core\game\universe_data (ini::Read: HD Edition's text inis and vanilla 1.1's BINI alike; identical tables on HDE,
// tests\unit\universe_test.cpp); this file caches them per system and answers the game-side questions.
#include "game/space_internal.h"

#include "flexe.h"
#include "game/flhash.h"
#include "game/ini.h"
#include "game/universe_data.h"
#include "log.h"

#include <algorithm>
#include <atomic>
#include <map>
#include <sstream>
#include <unordered_map>

#pragma comment(lib, "advapi32.lib") // (RegGetValueA: the CPU's clock for the `zones tables` verb's cycles)

namespace space
{
// ---- the danger of where the player is: the encounter levels of the zones at the ship (the system file's
// `encounter = <name>, <level>, <chance>` lines; the zones by the game's own zone test) against the player's rank.
static int ZonesAt(u32 system, const float pos[3], u32* ids, u32 max)
{
    static auto inZones = reinterpret_cast<int(__cdecl*)(u32, const float*, float, u32*, u32, u32&)>(
        GetProcAddress(GetModuleHandleA("server.dll"), "?InZones@System@pub@@YAHIABVVector@@MQAIIAAI@Z"));
    if (!inZones)
        return -1;
    u32 count = 0;
    __try
    {
        inZones(system, pos, 0.0f, ids, max, count);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
    return static_cast<int>(count < max ? count : max);
}

// The system's file (DATA\UNIVERSE\...), from universe.ini [system] nickname + file; empty if unknown.
std::string SystemFile(u32 system)
{
    const Api& a = GetApi();
    if (!a.createId)
        return std::string();
    static const std::vector<ini::Section> universe = ini::Read(DataPath("UNIVERSE\\universe.ini")); // read once
    return unidata::SystemFile(universe, system, a.createId);
}

// A system's tables (core\game\universe_data.h: encounter levels, strict zones - minefields, explosive gas, extremely
// dense or damaging fields, damage zones -, lethal spheres - planet / sun cores: 2000000 and 10000 per second in Li01,
// the M01b death of 19 Oct 2026 was a straight leg through Pittsburgh's -, planet dock rings), parsed once per system
// and zone rules (the defaults: one entry, as before the rules were parameters). References stay valid (node maps).
static std::map<std::pair<float, float>, std::unordered_map<u32, unidata::System>> g_parsed; // (the game's thread only)
static std::unordered_map<u32, unidata::System>& ParsedFor(const ZoneRules& rules)
{
    return g_parsed[{rules.lethalDamage, rules.strictDamage}];
}

// ---- the default rules' tables built on a worker at a system entry (audit 317_). Until 22 Nov 2026 the first use in
// each system parsed its file on the game's thread (Li01 252 KB, Li02 145 KB: 3.4-16 ms, a frame's hitch at the first
// flight or entry: audit 299_). PrepareSystemZones (core's frame) starts a worker when the player's system changes: it
// parses that system, publishes it (an event), then the systems its gates and holes lead to, published together; the game's
// thread adopts them into g_parsed (it alone touches that map). The worker reads files and hashes in-tree (flhash: bit
// identical to the game's CreateID, tests\unit\flhash_test.cpp) - no game call, no lock. A use before the tables are there
// waits for the system's own (bounded), then parses on the game's thread as before (said once a system); a worker that
// faulted leaves every later system to that same parse (said once).
struct ZoneJob
{
    u32 first = 0;
    std::vector<u32> ring, have; // the systems after `first` (known when `first` was had), the systems not to parse
    std::string dataDir;
    HANDLE firstReady = nullptr; // set when `firstTables` is published (or the worker ends without it)
    std::atomic<bool> firstDone{false};
    bool firstTaken = false; // (the game's thread: adopted)
    std::vector<std::pair<u32, unidata::System>> firstTables, ringTables;
    double firstMs = 0, ms = 0; // the worker's time (ms) to `first`'s publish, to the end
    DWORD fault = 0;            // the exception code when the worker faulted
};
enum : long
{
    kZonesIdle = 0,
    kZonesBuilding = 1,
    kZonesBuilt = 2,
    kZonesFailed = 3, // the worker faulted or did not start: the game's thread parses every system as before
};
static std::atomic<long> g_zState{kZonesIdle};
static ZoneJob* g_zJob = nullptr;
static HANDLE g_zThread = nullptr;
static u32 g_zPrepared = 0;  // the system the last job was for (the next starts when the player's system differs)
static bool g_zOff = false;  // `zones tables off`: no worker (the former first-use parse; the A/B of audit 317_)
static bool g_zSaidFail = false;
static std::vector<ini::Section> g_zUniverse; // universe.ini, the worker's own (read on its first job; one job at a time)

// The game's thread's own work on a system's tables at a first use that found them missing (the measure of audit 317_):
// `how` 0 parsed here (the former path), 1 waited for the worker's then took them, 2 waited but parsed here.
struct ZoneMiss
{
    u32 system;
    int how;
    double wallMs;
    ULONG64 cycles;
};
static std::vector<ZoneMiss> g_zMisses;
struct ZoneBatch
{
    u32 first;
    unsigned systems;
    double firstMs, ms;
};
static std::vector<ZoneBatch> g_zBatches;

static void BuildZoneJob(ZoneJob& j)
{
    const double t0 = perf::Now();
    if (g_zUniverse.empty())
        g_zUniverse = ini::Read(j.dataDir + "UNIVERSE\\universe.ini");
    const ZoneRules rules;
    j.firstTables = unidata::BuildSystems(j.dataDir, g_zUniverse, {j.first}, j.have, flhash::CreateId, rules.lethalDamage,
                                          rules.strictDamage);
    j.firstMs = (perf::Now() - t0) * 1000.0;
    std::vector<u32> ring = j.ring;
    if (!j.firstTables.empty())
        ring = j.firstTables.front().second.neighbours;
    std::vector<u32> have = j.have;
    have.push_back(j.first);
    j.firstDone.store(true, std::memory_order_release);
    SetEvent(j.firstReady);
    j.ringTables = unidata::BuildSystems(j.dataDir, g_zUniverse, ring, have, flhash::CreateId, rules.lethalDamage,
                                         rules.strictDamage);
    j.ms = (perf::Now() - t0) * 1000.0;
}

static int ZoneFault(DWORD code, DWORD* out)
{
    *out = code;
    return EXCEPTION_EXECUTE_HANDLER;
}

static DWORD WINAPI ZonesWorker(void* p)
{
    ZoneJob* j = static_cast<ZoneJob*>(p);
    __try
    {
        BuildZoneJob(*j);
    }
    __except (ZoneFault(GetExceptionCode(), &j->fault))
    {
        SetEvent(j->firstReady); // (a waiter sees firstDone false and parses as before)
        g_zState.store(kZonesFailed, std::memory_order_release);
        return 1;
    }
    g_zState.store(kZonesBuilt, std::memory_order_release);
    return 0;
}

// The game's thread: the job's first system into the tables once published (and, built, the rest; the job freed).
static void AdoptZones()
{
    ZoneJob* j = g_zJob;
    if (!j)
        return;
    const long state = g_zState.load(std::memory_order_acquire);
    if (state == kZonesFailed)
    {
        if (!g_zSaidFail)
            g_zSaidFail = true, Log("zones: the tables' worker failed (exception 0x%08lX): each system's tables parsed on the game's thread at its first use, as before",
                                    j->fault);
        if (g_zThread)
            WaitForSingleObject(g_zThread, INFINITE), CloseHandle(g_zThread), g_zThread = nullptr;
        if (j->firstReady)
            CloseHandle(j->firstReady);
        g_zJob = nullptr; // (the job's half-built tables are not trusted: left, not freed)
        return;
    }
    std::unordered_map<u32, unidata::System>& cache = ParsedFor(ZoneRules{});
    if (!j->firstTaken && j->firstDone.load(std::memory_order_acquire))
    {
        j->firstTaken = true;
        for (auto& t : j->firstTables)
            cache.emplace(t.first, std::move(t.second)); // (a system parsed here meanwhile keeps its own: the same tables)
    }
    if (state != kZonesBuilt)
        return;
    WaitForSingleObject(g_zThread, INFINITE); // (it has returned or is returning)
    CloseHandle(g_zThread), g_zThread = nullptr;
    for (auto& t : j->ringTables)
        cache.emplace(t.first, std::move(t.second));
    g_zBatches.push_back({j->first, static_cast<unsigned>(j->firstTables.size() + j->ringTables.size()), j->firstMs, j->ms});
    Log("zones: system %u and %u it leads to: %u tables built on a worker (%.1f ms to the system's own, %.1f ms in all)",
        j->first, static_cast<unsigned>(j->ringTables.size()), static_cast<unsigned>(j->firstTables.size() + j->ringTables.size()),
        j->firstMs, j->ms);
    CloseHandle(j->firstReady);
    delete j;
    g_zJob = nullptr;
    g_zState.store(kZonesIdle, std::memory_order_release);
}

void PrepareSystemZones()
{
    AdoptZones();
    if (g_zOff || g_zState.load(std::memory_order_acquire) != kZonesIdle)
        return;
    const u32 sys = Mem<u32>(exe::PlayerSystem); // (in a base too: the base's system, docs\game 0x673354)
    if (!sys || sys == g_zPrepared)
        return;
    g_zPrepared = sys;
    const std::unordered_map<u32, unidata::System>& cache = ParsedFor(ZoneRules{});
    auto* j = new ZoneJob;
    j->first = sys;
    if (const auto had = cache.find(sys); had != cache.end())
        j->ring = had->second.neighbours;
    bool missing = !cache.count(sys);
    for (u32 n : j->ring)
        missing = missing || !cache.count(n);
    if (!missing)
    {
        delete j;
        return;
    }
    for (const auto& c : cache)
        j->have.push_back(c.first);
    j->dataDir = DataPath("");
    j->firstReady = CreateEventA(nullptr, TRUE, FALSE, nullptr);
    g_zState.store(kZonesBuilding, std::memory_order_release);
    g_zJob = j;
    g_zThread = j->firstReady ? CreateThread(nullptr, 0, ZonesWorker, j, 0, nullptr) : nullptr;
    if (!g_zThread)
    {
        Log("zones: no worker thread (error %lu): each system's tables parsed on the game's thread at its first use, as before",
            GetLastError());
        if (j->firstReady)
            CloseHandle(j->firstReady);
        delete j;
        g_zJob = nullptr;
        g_zState.store(kZonesFailed, std::memory_order_release);
        g_zSaidFail = true;
    }
}

bool SystemZonesReady()
{
    return g_zOff || g_zState.load(std::memory_order_acquire) == kZonesFailed || ParsedFor(ZoneRules{}).count(Mem<u32>(exe::PlayerSystem)) != 0;
}

void StopSystemZones()
{
    if (g_zThread)
    {
        // the worker reads a few files and builds maps (no game call, no lock): it ends on its own, in ms
        WaitForSingleObject(g_zThread, INFINITE);
        CloseHandle(g_zThread);
        g_zThread = nullptr;
    }
    if (g_zJob && g_zState.load() != kZonesFailed)
    {
        if (g_zJob->firstReady)
            CloseHandle(g_zJob->firstReady);
        delete g_zJob;
    }
    g_zJob = nullptr;
    g_zPrepared = 0;
    g_zSaidFail = false;
    g_zState.store(kZonesIdle);
}

static const unidata::System& Parsed(u32 system, const ZoneRules& rules)
{
    std::unordered_map<u32, unidata::System>& bySystem = ParsedFor(rules);
    auto found = bySystem.find(system);
    if (found != bySystem.end())
        return found->second;
    const ZoneRules defaults;
    const bool isDefault = rules.lethalDamage == defaults.lethalDamage && rules.strictDamage == defaults.strictDamage;
    ULONG64 c0 = 0, c1 = 0;
    QueryThreadCycleTime(GetCurrentThread(), &c0);
    const double t0 = perf::Now();
    int how = 0;
    if (isDefault && g_zJob && g_zJob->first == system && g_zState.load(std::memory_order_acquire) == kZonesBuilding)
    {
        // the worker is on this very system: its own tables come in a few ms (the whole parse's time at most)
        WaitForSingleObject(g_zJob->firstReady, 250);
        AdoptZones();
        found = bySystem.find(system);
        how = found != bySystem.end() ? 1 : 2;
    }
    if (found == bySystem.end())
    {
        unidata::System& s = bySystem[system];
        const Api& a = GetApi();
        const std::string file = SystemFile(system);
        if (!file.empty() && a.createId)
            s = unidata::ParseSystem(DataPath(""), file, a.createId, rules.lethalDamage, rules.strictDamage);
        found = bySystem.find(system);
    }
    QueryThreadCycleTime(GetCurrentThread(), &c1);
    if (isDefault)
    {
        const double ms = (perf::Now() - t0) * 1000.0;
        g_zMisses.push_back({system, how, ms, c1 - c0});
        if (how != 1)
            Log("zones: system %u's tables parsed on the game's thread at their first use (%.2f ms; the worker's: %s)", system, ms,
                g_zOff ? "off" : g_zState.load() == kZonesFailed ? "failed" : how == 2 ? "not ready in 250 ms" : "not started for it");
    }
    return found->second;
}

std::string SystemZonesCheck(const std::string& arg)
{
    std::ostringstream o;
    if (arg == "off" || arg == "on")
    {
        g_zOff = arg == "off";
        return std::string("zones tables worker ") + (g_zOff ? "off (the first use parses, as before 22 Nov 2026)" : "on");
    }
    if (arg == "reset")
    {
        g_zMisses.clear(), g_zBatches.clear();
        return "zones tables counters reset";
    }
    // the CPU's nominal clock (MHz) for the cycles (QueryThreadCycleTime counts at it on this PC's invariant TSC)
    static DWORD mhz = 0;
    if (!mhz)
    {
        DWORD size = sizeof(mhz);
        RegGetValueA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "~MHz", RRF_RT_REG_DWORD, nullptr,
                     &mhz, &size);
    }
    const std::unordered_map<u32, unidata::System>& cache = ParsedFor(ZoneRules{});
    o << "zones tables state=" << g_zState.load() << " off=" << (g_zOff ? 1 : 0) << " systems=" << cache.size()
      << " prepared=" << g_zPrepared << " mhz=" << mhz;
    for (const ZoneBatch& b : g_zBatches)
        o << " | batch " << b.first << ": " << b.systems << " systems, first " << b.firstMs << " ms, all " << b.ms << " ms";
    double maxMs = 0, maxCpu = 0;
    for (const ZoneMiss& m : g_zMisses)
    {
        const double cpu = mhz ? static_cast<double>(m.cycles) / (mhz * 1000.0) : 0;
        maxMs = std::max(maxMs, m.wallMs), maxCpu = std::max(maxCpu, cpu);
        o << " | miss " << m.system << " how=" << m.how << " wall_ms=" << m.wallMs << " cpu_ms=" << cpu;
    }
    o << " | misses=" << g_zMisses.size() << " max_wall_ms=" << maxMs << " max_cpu_ms=" << maxCpu;
    if (arg == "check") // every table had against a parse here with the game's own CreateID
    {
        const Api& a = GetApi();
        if (!a.createId)
            return o.str() + " | check: no CreateID export";
        int equal = 0, differ = 0, nofile = 0;
        for (const auto& c : cache)
        {
            const std::string file = SystemFile(c.first);
            if (file.empty())
            {
                ++nofile;
                continue;
            }
            const ZoneRules r;
            const unidata::System ref = unidata::ParseSystem(DataPath(""), file, a.createId, r.lethalDamage, r.strictDamage);
            if (unidata::Equal(c.second, ref))
                ++equal;
            else
                ++differ, o << " | DIFFERS " << c.first << " (" << file << ")";
        }
        o << " | check with the game's CreateID: equal=" << equal << " differ=" << differ << " no_file=" << nofile;
    }
    return o.str();
}

// Zone id -> highest encounter level of that zone, for one system.
static const std::unordered_map<u32, int>& ZoneLevels(u32 system) { return Parsed(system, ZoneRules{}).levels; }

// Strict zones of a system (a field's [Exclusion Zones] - gate and lane corridors through it - are not part of it).
static const std::unordered_map<u32, unidata::StrictZone>& StrictZones(u32 system, const ZoneRules& rules)
{
    return Parsed(system, rules).strict;
}

// A planet's docking ring, from the system file: the object whose `dock_with` names the planet's `base` (Li02:
// Li02_02 base = Li02_02_base, Li02_02_dock_ring dock_with = Li02_02_base). 0 if none.
u32 PlanetDockRing(u32 planet)
{
    if (!InSpace() || !planet)
        return 0;
    const std::unordered_map<u32, u32>& rings = Parsed(Mem<u32>(exe::PlayerSystem), ZoneRules{}).dockRings;
    const auto r = rings.find(planet);
    return r != rings.end() ? r->second : 0;
}

bool IsDockRing(u32 object)
{
    if (!InSpace() || !object)
        return false;
    for (const auto& r : Parsed(Mem<u32>(exe::PlayerSystem), ZoneRules{}).dockRings)
        if (r.second == object)
            return true;
    return false;
}

// The system's lethal spheres (zones of shape SPHERE whose damage kills in moments, ZoneRules::lethalDamage: planet and
// sun cores; radiation fields deal 40-50 and stay crossable strict zones) within `range` of `center`: obstacles.
void AppendLethalZones(u32 system, const float center[3], float range, std::vector<Obstacle>& out,
                       const ZoneRules& rules)
{
    for (const unidata::LethalSphere& z : Parsed(system, rules).lethal)
    {
        const float d[3] = {z.pos[0] - center[0], z.pos[1] - center[1], z.pos[2] - center[2]};
        if (std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) - z.radius > range)
            continue;
        Obstacle ob;
        memcpy(ob.pos, z.pos, sizeof(ob.pos));
        ob.radius = z.radius;
        ob.zone = true;
        out.push_back(ob);
    }
}

std::vector<Obstacle> LethalZones(const float center[3], float range, const ZoneRules& rules)
{
    std::vector<Obstacle> out;
    if (InSpace())
        AppendLethalZones(Mem<u32>(exe::PlayerSystem), center, range, out, rules);
    return out;
}

std::vector<Obstacle> LethalZones(const float center[3], float range)
{
    return LethalZones(center, range, ZoneRules{});
}

std::string StrictAt(const float pos[3]) { return StrictAt(pos, ZoneRules{}); }

int FieldAt(const float pos[3])
{
    if (!InSpace())
        return 0;
    const u32 system = Mem<u32>(exe::PlayerSystem);
    const auto& fields = Parsed(system, ZoneRules{}).fieldKinds;
    if (fields.empty())
        return 0;
    u32 ids[32];
    const int n = ZonesAt(system, pos, ids, 32);
    for (int i = 0; i < n; ++i)
        if (const auto f = fields.find(ids[i]); f != fields.end())
            return f->second;
    return 0;
}

std::string StrictAt(const float pos[3], const ZoneRules& rules)
{
    if (!InSpace())
        return "";
    const u32 system = Mem<u32>(exe::PlayerSystem);
    const auto& strict = StrictZones(system, rules);
    if (strict.empty())
        return "";
    u32 ids[32];
    const int n = ZonesAt(system, pos, ids, 32);
    for (int i = 0; i < n; ++i)
    {
        const auto z = strict.find(ids[i]);
        if (z == strict.end())
            continue;
        bool excluded = false;
        for (u32 e : z->second.exclusions)
            for (int j = 0; j < n && !excluded; ++j)
                excluded = ids[j] == e;
        if (!excluded)
            return z->second.why;
    }
    return "";
}

bool ReadArea(Area& out)
{
    out = Area();
    const Api& a = GetApi();
    const u32 player = InSpace() ? Mem<u32>(exe::PlayerShipId) : 0;
    float me[3];
    if (!a.ok || !player || !Location(a, player, me))
        return false;
    static auto getRank = reinterpret_cast<int(__cdecl*)(const u32&, int&)>(
        GetProcAddress(GetModuleHandleA("server.dll"), "?GetRank@Player@pub@@YAHABIAAH@Z"));
    if (getRank)
    {
        const u32 client = 1; // single player
        int rank = -1;
        __try
        {
            if (getRank(client, rank) == 0)
                out.rank = rank;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
        }
    }
    const u32 system = Mem<u32>(exe::PlayerSystem);
    const std::unordered_map<u32, int>& levels = ZoneLevels(system);
    u32 ids[64];
    const int n = ZonesAt(system, me, ids, 64);
    for (int i = 0; i < n; ++i)
    {
        const auto it = levels.find(ids[i]);
        if (it != levels.end() && it->second > out.level)
        {
            out.level = it->second;
            out.zone = ids[i];
        }
    }
    return true;
}

bool ZonesAlong(const float a[3], const float b[3], float step, int& samples, std::vector<ZoneSpan>& out)
{
    const u32 system = Mem<u32>(exe::PlayerSystem);
    const float d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const float len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    samples = static_cast<int>(len / step) + 1;
    if (samples > 4000)
        samples = 4000;
    for (int i = 0; i <= samples; ++i)
    {
        const float t = samples ? static_cast<float>(i) / samples : 0;
        const float p[3] = {a[0] + d[0] * t, a[1] + d[1] * t, a[2] + d[2] * t};
        u32 ids[64];
        const int n = ZonesAt(system, p, ids, 64);
        if (n < 0)
            return false;
        for (int k = 0; k < n; ++k)
        {
            auto it = std::find_if(out.begin(), out.end(), [&](const ZoneSpan& z) { return z.zone == ids[k]; });
            if (it == out.end())
            {
                out.push_back({ids[k], {}});
                it = out.end() - 1;
            }
            if (!it->ranges.empty() && it->ranges.back().second == i - 1)
                it->ranges.back().second = i;
            else
                it->ranges.push_back({i, i});
        }
    }
    return true;
}
} // namespace space
