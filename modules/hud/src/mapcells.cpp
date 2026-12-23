// HUD 2 map's influence cells (mapcells.h). Inputs come only from what the game loaded: the shown system's id from the map (+0x7E0), the player's
// reputation vibe from the zone build (core\host\uihooks.cpp), the faction feelings from Common.dll's Reputation::Vibe::GetGroupFeelingsTowards, and the
// system's zones, encounters, formations, factions and ships from the files EXE\freelancer.ini names, read from the install the game runs from
// (spawnsim_ini.*): the zone objects in memory give no density, encounter chance or formation (docs\game\spawning.md 1, the issue's dump of 15 Nov 2026), so
// the loader reads the files the game read. The work runs on one worker thread (the simulations on a few more, below normal priority: GitHub 95); the
// game's thread only starts jobs, reads the feelings and draws.
#include "mapcells.h"
#include "mapcells_keep.h"
#include "navmap_scene.h"

#include "clock.h"
#include "flexe.h"
#include "game/hostcalls.h"
#include "game/influence.h"
#include "game/ini.h"
#include "game/navview.h"
#include "game/spawnsim_ini.h"
#include "log.h"
#include "safemem.h"
#include "ui/hud2_kit.h"
#include "workerguard.h"

#include <atomic>
#include <cmath>
#include <memory>
#include <sstream>

namespace mapcells
{
using namespace hud2kit;
using Rc = navlayout::Rect;
namespace
{
constexpr int kZoneCells = 1;           // uihooks::kZoneCells (core\host\uihooks.h)
constexpr DWORD kRelationCheckMs = 1000; // the feelings are read again this often while the map shows
constexpr int kMaxIds = 1024;

// ---- the worker (no game call: files and arithmetic)
struct Job
{
    int kind = 0; // 1 load the system, 2 compute the cells
    u32 seq = 0, system = 0;
    std::shared_ptr<const spawnsim::World> world; // kind 2: the loaded system (shared, read only; the worker copies it)
    std::vector<double> standing;                 // kind 2: the player's standing towards each of its factions, read on the game's thread
};
struct Loaded
{
    u32 seq = 0;
    std::shared_ptr<spawnsim::World> world; // null: failed
    std::string error;
    double ms = 0;
};
struct Computed
{
    u32 seq = 0;
    std::shared_ptr<influence::Field> field;
    std::vector<int> relations;
    double ms = 0;
    int threads = 1;
};
SRWLOCK g_lock = SRWLOCK_INIT;
Job g_job;                 // under g_lock: the next job (the latest replaces an unstarted one)
bool g_hasJob = false;     // under g_lock
Loaded g_loadedOut;        // under g_lock: the worker's results
bool g_hasLoaded = false;
Computed g_computedOut;
bool g_hasComputed = false;
HANDLE g_thread = nullptr, g_wake = nullptr;
volatile LONG g_stop = 0;
std::atomic<bool> g_cancel{false};

double Ms(LARGE_INTEGER a, LARGE_INTEGER b)
{
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return 1000.0 * (b.QuadPart - a.QuadPart) / f.QuadPart;
}

// The simulations' threads (GitHub 95): half the processors the game may run on (the game's own threads and SMT siblings keep the rest), 1 to 8,
// all below normal priority so the game's frame comes first (a Steam Deck: 8 -> 4; a game held to one core: 1).
void LowerPriority() { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); }
int ComputeThreads()
{
    DWORD_PTR process = 0, system = 0;
    int n = 0;
    if (GetProcessAffinityMask(GetCurrentProcess(), &process, &system))
        for (; process; process &= process - 1)
            ++n;
    return n / 2 < 1 ? 1 : n / 2 > 8 ? 8 : n / 2;
}

// A fault in a job (the files' readers, the simulations: influence.cpp guards its own threads) ends the worker: no cells for
// the rest of the session, said once by the game's thread (Step); Post refuses from then on.
workerguard::Fault g_fault;  // (written before g_faulted)
volatile LONG g_faulted = 0;

// One job, its result handed over under g_lock; false when the field's simulations faulted (`fault` says how).
bool RunJob(const Job& job, const influence::Options& opt, workerguard::Fault& fault)
{
    LARGE_INTEGER t0, t1;
    QueryPerformanceCounter(&t0);
    if (job.kind == 1)
    {
        Loaded out;
        out.seq = job.seq;
        std::string data = ini::DataPath("");
        const std::string nick = spawnsim::SystemNickname(data, job.system);
        auto w = std::make_shared<spawnsim::World>();
        if (nick.empty())
            out.error = "the system is not in the universe file";
        else if (spawnsim::LoadSystem(data, nick, {}, *w, out.error))
            out.world = w;
        QueryPerformanceCounter(&t1);
        out.ms = Ms(t0, t1);
        if (out.world)
            out.error = nick;
        AcquireSRWLockExclusive(&g_lock);
        g_loadedOut = out, g_hasLoaded = true;
        ReleaseSRWLockExclusive(&g_lock);
    }
    else if (job.kind == 2 && job.world && job.standing.size() == job.world->factions.size())
    {
        Computed out;
        out.seq = job.seq;
        spawnsim::World w = *job.world; // (the copy here, not on the game's thread)
        for (size_t i = 0; i < job.standing.size(); ++i)
            w.factions[i].standing = job.standing[i];
        out.relations = influence::StandingClasses(w);
        auto f = std::make_shared<influence::Field>(influence::Compute(w, opt, &g_cancel));
        if (f->faulted)
        {
            fault.code = f->faultCode, fault.at = f->faultAt;
            return false;
        }
        QueryPerformanceCounter(&t1);
        out.ms = Ms(t0, t1), out.threads = opt.threads;
        if (!f->cancelled)
            out.field = f;
        AcquireSRWLockExclusive(&g_lock);
        g_computedOut = out, g_hasComputed = true;
        ReleaseSRWLockExclusive(&g_lock);
    }
    return true;
}

DWORD WINAPI Worker(void*)
{
    LowerPriority();
    influence::Options opt;
    opt.threads = ComputeThreads(), opt.onThread = LowerPriority;
    while (!g_stop)
    {
        WaitForSingleObject(g_wake, INFINITE);
        while (!g_stop)
        {
            Job job;
            AcquireSRWLockExclusive(&g_lock);
            const bool has = g_hasJob;
            if (has)
                job = g_job, g_hasJob = false, g_cancel = false;
            ReleaseSRWLockExclusive(&g_lock);
            if (!has)
                break;
            workerguard::Fault fault;
            bool ran = false;
            if (!workerguard::Call("mapcells", [&] { ran = RunJob(job, opt, fault); }, fault) || !ran)
            {
                g_fault = fault;
                InterlockedExchange(&g_faulted, 1);
                return 0;
            }
        }
    }
    return 0;
}

bool Post(const Job& job)
{
    if (g_faulted)
        return false; // (the worker ended at its fault: Step said so)
    if (!g_thread)
    {
        g_stop = 0;
        g_wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        g_thread = g_wake ? CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr) : nullptr;
        if (!g_thread)
        {
            if (g_wake)
                CloseHandle(g_wake), g_wake = nullptr;
            return false;
        }
    }
    AcquireSRWLockExclusive(&g_lock);
    g_job = job, g_hasJob = true;
    ReleaseSRWLockExclusive(&g_lock);
    SetEvent(g_wake);
    return true;
}

// ---- the game's thread
u32 g_system = 0, g_seq = 0;                // the system the work is for: the map's shown one while it is open, else the player's (Background)
std::shared_ptr<spawnsim::World> g_world;   // its data, standings 0
// The background start (GitHub 95 option B): the player's system's cells computed from the moment the player is in it, so the map shows them on open.
constexpr DWORD kMapAskMs = 250;            // the map drove the work this recently: the background leaves it alone
DWORD g_mapAsked = 0;                       // GetTickCount of the map's last Frame
u32 g_playerSystem = 0;                     // the player's system at the background's last frame
bool g_bgChecked = false;                   // the background read the standings once for g_system (the map re-reads every second)
bool g_bgWork = false;                      // g_system's work was started by the background (the frame times are logged for it)
LARGE_INTEGER g_targetT0 = {};              // when g_system became the work's system
// the frame intervals (ms) around a background job: a ring of the last ones, the count at the job's start and end
constexpr int kRing = 1024, kAround = 120;
float g_frameMs[kRing];
u32 g_frames = 0, g_jobFrom = 0, g_jobTo = 0, g_timedFrom = 0; // (g_timedFrom: the finished job's start, kept from the next system change)
LARGE_INTEGER g_lastFrame = {};
bool g_jobTimed = false;                    // a finished background job whose frame times wait for kAround frames after it
std::vector<u32> g_groups;                  // per faction of g_world: its reputation group id (0 unknown)
std::shared_ptr<influence::Field> g_field;  // the cells for g_system
std::vector<int> g_fieldRelations, g_pendingRelations;
bool g_computing = false, g_loading = false, g_failed = false;
DWORD g_lastCheck = 0;
std::string g_status = "idle";
// the draw's per-cell visibility (a cell shows where the map shows one of its zones) and its cost
std::vector<char> g_visible;
u32 g_idsHash = 0;
const influence::Field* g_visibleFor = nullptr;
double g_drawMs = 0;
int g_drawFrames = 0, g_drawn = 0;
bool g_drawLogged = false;
// Every system's cells computed this session (GitHub 95: a system shown again showed its cells only after a new computation, 3-9 s here, more on a
// Steam Deck). They depend only on the system's files and the player's standing classes (influence::StandingClass: the relation and the scan
// ceiling, not the relation alone: a field kept across a crossing of 0.2 with an unlawful faction was stale), so a kept field shows at once and the
// check below computes it again when one changed since. About 56 bytes a cell (New York 5382 cells = 0.3 MB); the cap is far above all of Sirius.
struct Kept
{
    std::shared_ptr<influence::Field> field;
    std::vector<int> relations;
    std::string line; // its "computed in" status line
};
constexpr size_t kKeepBytes = 32u << 20;
Keep<Kept> g_keep(kKeepBytes);

struct RepCalls
{
    int(__cdecl* group)(u32&, const char*) = nullptr;               // pub::Reputation::GetReputationGroup (Server.dll)
    int(__cdecl* feelings)(const int&, const u32&, float&) = nullptr; // Reputation::Vibe::GetGroupFeelingsTowards (Common.dll)
    int(__cdecl* playerRep)(const u32&, int&) = nullptr;              // pub::Player::GetRep (Server.dll; core\game\baseinfo.cpp)
};
const RepCalls& Rep()
{
    static RepCalls r;
    static bool done = false;
    if (!done)
    {
        done = true;
        if (HMODULE s = GetModuleHandleA("server.dll"))
            r.group = reinterpret_cast<decltype(r.group)>(GetProcAddress(s, "?GetReputationGroup@Reputation@pub@@YAHAAIPBD@Z")),
            r.playerRep = reinterpret_cast<decltype(r.playerRep)>(GetProcAddress(s, "?GetRep@Player@pub@@YAHABIAAH@Z"));
        if (HMODULE c = GetModuleHandleA("common.dll"))
            r.feelings = reinterpret_cast<decltype(r.feelings)>(GetProcAddress(c, "?GetGroupFeelingsTowards@Vibe@Reputation@@YAHABHABIAAM@Z"));
    }
    return r;
}

// The player's feelings towards the world's factions (the same call the zone build makes); false when the vibe or the calls are not there yet. The
// vibe: the player's own (pub::Player::GetRep, single player's client 1; read with the map closed too), else the one the map's zone build read (a
// multiplayer client's server.dll holds no player: docs\MULTIPLAYER.md); when both are there and differ the log says so once.
bool Standings(std::vector<double>& out)
{
    const RepCalls& r = Rep();
    if (!r.feelings)
        return false;
    int vibe = 0, mapVibe = 0;
    const u32 client = 1;
    if (r.playerRep && r.playerRep(client, vibe) != 0)
        vibe = 0;
    if (hostcalls::g.MapZoneIds)
        hostcalls::g.MapZoneIds(nullptr, 0, &mapVibe, nullptr);
    static bool told = false;
    if (vibe && mapVibe && vibe != mapVibe && !told) // (the map's can be an earlier game's until the map is opened again)
        told = true, Log("map cells: the player's vibe %d differs from the one the map's zone build read (%d): the player's is used", vibe, mapVibe);
    if (!vibe)
        vibe = mapVibe;
    if (!vibe)
        return false;
    if (g_groups.size() != g_world->factions.size())
    {
        g_groups.assign(g_world->factions.size(), 0);
        for (size_t i = 0; i < g_groups.size() && r.group; ++i)
            r.group(g_groups[i], g_world->factions[i].nick.c_str());
    }
    out.assign(g_world->factions.size(), 0);
    for (size_t i = 0; i < out.size(); ++i)
    {
        float f = 0;
        if (g_groups[i] && r.feelings(vibe, g_groups[i], f) == 0)
            out[i] = f;
    }
    return true;
}

bool PoliticalAll()
{
    int layer = 0, filter = -1;
    return exe::NavMapMode.ok() && exe::NavMapZoneFilter.ok() && safemem::Read(static_cast<u32>(exe::NavMapMode.get()), &layer, 4) &&
           safemem::Read(static_cast<u32>(exe::NavMapZoneFilter.get()), &filter, 4) && layer == 1 && filter == 0;
}
// The work's system becomes `sys` (`why` names who asked: the map's shown system or the player's): the work for the earlier one cancelled (its result
// ignored by its seq), the files loaded (the relation check needs them), a kept field shown at once. (GitHub 95: the line names every change, a
// transient one too.)
void Target(u32 sys, const char* why)
{
    Log("map cells: %s %08X -> %08X (seq %u%s)", why, g_system, sys, g_seq + 1, g_computing ? ", a computation cancelled" : "");
    g_system = sys, ++g_seq;
    g_world.reset(), g_field.reset(), g_groups.clear(), g_fieldRelations.clear();
    g_computing = false, g_failed = false, g_visibleFor = nullptr, g_drawLogged = false, g_drawFrames = 0, g_drawMs = 0;
    g_bgChecked = false, g_bgWork = false, g_lastCheck = 0;
    QueryPerformanceCounter(&g_targetT0);
    g_cancel = true;
    Job j;
    j.kind = 1, j.seq = g_seq, j.system = sys;
    g_loading = Post(j);
    g_status = g_loading ? "loading" : g_faulted ? "the worker faulted: no cells" : "no worker";
    if (const Kept* k = g_keep.Find(sys)) // (the files are loaded still: the relation check needs them)
    {
        g_field = k->field, g_fieldRelations = k->relations;
        g_status = k->line + " (kept)";
        Log("map cells: system %08X shown from the session's keep (%zu cells)", sys, g_field->cells.size());
    }
}

// The worker's results picked up, and the player's standing classes read: the first computation, and again when one changed. `map`: the map shows
// (read every kRelationCheckMs); else the background's (once for the system: what changes later the map's next open finds).
void Step(bool map)
{
    if (g_faulted)
    {
        static bool said = false;
        if (!said)
            said = true, Log("map cells: the worker faulted (%s): no cells this session", workerguard::Text(g_fault).c_str());
        g_loading = g_computing = false, g_failed = true, g_status = "the worker faulted: no cells";
        return;
    }
    Loaded loaded;
    Computed computed;
    bool hasLoaded = false, hasComputed = false;
    AcquireSRWLockExclusive(&g_lock);
    if (g_hasLoaded)
        loaded = g_loadedOut, hasLoaded = true, g_hasLoaded = false;
    if (g_hasComputed)
        computed = g_computedOut, hasComputed = true, g_hasComputed = false;
    ReleaseSRWLockExclusive(&g_lock);
    if (hasLoaded && loaded.seq == g_seq)
    {
        g_loading = false;
        g_world = loaded.world;
        g_failed = !g_world;
        char b[256];
        sprintf_s(b, "system %08X %s: %s in %.0f ms (%zu zones, %zu encounters, %zu factions)", g_system, g_world ? "loaded" : "not loaded", loaded.error.c_str(), loaded.ms,
                  g_world ? g_world->zones.size() : 0, g_world ? g_world->encounters.size() : 0, g_world ? g_world->factions.size() : 0);
        if (!g_field) // (a kept field's line stays the status)
            g_status = b;
        Log("map cells: %s", b);
    }
    if (hasComputed && computed.seq == g_seq)
    {
        g_computing = false;
        if (computed.field && computed.relations == g_pendingRelations)
        {
            g_field = computed.field, g_fieldRelations = computed.relations, g_visibleFor = nullptr;
            char b[256];
            sprintf_s(b, "system %08X: %zu cells (spacing %.0f m, %d simulations) computed in %.0f ms off the game's thread (%d threads)", g_system,
                      g_field->cells.size(), g_field->spacing, g_field->signatures, computed.ms, computed.threads);
            g_status = b;
            g_keep.Put(g_system, Kept{g_field, g_fieldRelations, b}, sizeof(influence::Field) + g_field->cells.size() * sizeof(influence::Cell));
            LARGE_INTEGER t;
            QueryPerformanceCounter(&t);
            Log("map cells: %s; ready %.0f ms after the system change (%s); kept: %zu systems, %.1f MB", b, Ms(g_targetT0, t), g_bgWork ? "background" : "map",
                g_keep.Count(), g_keep.Bytes() / 1048576.0);
            if (g_bgWork)
                g_timedFrom = g_jobFrom, g_jobTo = g_frames, g_jobTimed = true;
        }
        else
            g_lastCheck = 0; // a relation flipped meanwhile: again at once
    }
    // the player's relations: the first computation, and again when one flips. (The game thread's wall reads here and below
    // are flclock's, never the raw GetTickCount: HD Edition's dxwrapper hooks that one with a yield,
    // docs\compatibility\hde_upstream_research.md, dxwrapper section.)
    const DWORD now = flclock::WallMs();
    if (g_world && !g_computing && (map || !g_bgChecked) && now - g_lastCheck >= kRelationCheckMs)
    {
        g_lastCheck = now;
        std::vector<double> standing;
        if (Standings(standing))
        {
            g_bgChecked = true;
            std::vector<int> rel(standing.size());
            for (size_t i = 0; i < rel.size(); ++i)
                rel[i] = influence::StandingClass(g_world->factions[i], standing[i]); // (the relation and the scan ceiling: GitHub 95)
            if (!g_field || rel != g_fieldRelations)
            {
                Job j; // (the world copied with these standings on the worker: the game's thread only reads them)
                j.kind = 2, j.seq = g_seq, j.world = g_world, j.standing = standing;
                g_pendingRelations = rel;
                g_computing = Post(j);
                g_bgWork = !map;
                if (g_field)
                {
                    std::string which;
                    for (size_t i = 0; i < rel.size() && i < g_fieldRelations.size(); ++i)
                        if (rel[i] != g_fieldRelations[i])
                            which += " " + g_world->factions[i].nick + " " + std::to_string(g_fieldRelations[i]) + "->" + std::to_string(rel[i]) + " (" +
                                     std::to_string(standing[i]) + ")";
                    Log("map cells: a standing class changed (relation, +3 scan candidate):%s; computing again", which.c_str());
                }
                else
                    Log("map cells: system %08X: computing (no cells yet; %s)", g_system, map ? "the map asked" : "the background, the player's system");
            }
        }
    }
}

// Background's log: the frame intervals in the kAround frames before the background's work began, while it ran, and after it ended.
void LogFrameTimes()
{
    static float buf[kRing];
    auto stats = [](u32 from, u32 to) {
        const u32 have = g_frames > kRing ? g_frames - kRing : 0;
        if (from < have)
            from = have;
        int n = 0;
        for (u32 i = from; i < to && n < kRing; ++i)
            buf[n++] = g_frameMs[i % kRing];
        return StatsOf(buf, n);
    };
    const u32 from = g_timedFrom;
    const FrameStats b = stats(from > kAround ? from - kAround : 0, from), d = stats(from, g_jobTo), a = stats(g_jobTo, g_jobTo + kAround);
    Log("map cells: frame times around the background work (ms, mean / longest over n frames): before %.2f / %.2f (%d), during %.2f / %.2f (%d), after %.2f / %.2f (%d)",
        b.mean, b.max, b.n, d.mean, d.max, d.n, a.mean, a.max, a.n);
}
} // namespace

int Frame(u32 root)
{
    g_mapAsked = flclock::WallMs();
    const u32 sys = navview::ShownSystemId(root);
    if (!sys)
        return 0;
    if (sys != g_system)
    {
        char why[96];
        sprintf_s(why, "shown system (map %08X, view %d)", root, navview::ViewOf(root));
        Target(sys, why);
    }
    Step(true);
    return g_field && PoliticalAll() ? kZoneCells : 0;
}

void Background(bool docked)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    if (g_lastFrame.QuadPart)
        g_frameMs[g_frames++ % kRing] = static_cast<float>(Ms(g_lastFrame, t));
    g_lastFrame = t;
    if (g_jobTimed && g_frames - g_jobTo >= static_cast<u32>(kAround))
        g_jobTimed = false, LogFrameTimes();
    u32 sys = 0, ship = 0;
    const bool read = exe::PlayerSystem.ok() && exe::PlayerShipId.ok() && safemem::Read(static_cast<u32>(exe::PlayerSystem.get()), &sys, 4) &&
                      safemem::Read(static_cast<u32>(exe::PlayerShipId.get()), &ship, 4);
    BackgroundIn in;
    in.mapAsked = flclock::WallMs() - g_mapAsked < kMapAskMs;
    in.inGame = read && (docked || ship);
    in.playerSystem = sys, in.lastPlayerSystem = g_playerSystem, in.workSystem = g_system, in.busy = g_loading || g_computing;
    if (in.inGame)
        g_playerSystem = sys;
    if (const u32 to = BackgroundTarget(in))
    {
        Target(to, docked ? "the player's system (docked)" : "the player's system");
        g_bgWork = true, g_jobFrom = g_frames;
    }
    if (!in.mapAsked && in.inGame && g_system == sys)
        Step(false);
}

void Draw(u32 root, const Rc& port, float H, const Rc& legend, float edge, const Rc* keep, int nKeep)
{
    if (!g_field || !PoliticalAll())
        return;
    LARGE_INTEGER t0, t1;
    QueryPerformanceCounter(&t0);
    const influence::Field& f = *g_field;
    // the zones the map shows (the game's own discovery rule: a cell shows where one of its zones is drawn)
    static u32 ids[kMaxIds];
    u32 colour[3] = {0xFF00FF00u, 0xFFFFFFFFu, 0xFFFF0000u};
    int vibe = 0;
    const int n = hostcalls::g.MapZoneIds ? hostcalls::g.MapZoneIds(ids, kMaxIds, &vibe, colour) : 0;
    u32 hash = 2166136261u;
    for (int i = 0; i < n; ++i)
        hash = (hash ^ ids[i]) * 16777619u;
    if (g_visibleFor != &f || hash != g_idsHash)
    {
        g_visibleFor = &f, g_idsHash = hash;
        g_visible.assign(f.cells.size(), 0);
        for (size_t c = 0; c < f.cells.size(); ++c)
            for (int k = 0; k < f.cells[c].nZones && !g_visible[c]; ++k)
                for (int i = 0; i < n; ++i)
                    if (ids[i] == f.cells[c].zones[k])
                    {
                        g_visible[c] = 1;
                        break;
                    }
    }
    // the map's projection is linear in the plane (a top-down camera): three points give it, a fourth checks it; else every cell is projected
    const float D = 20000;
    float ox = 0, oy = 0, axx = 0, axy = 0, azx = 0, azy = 0, cx = 0, cy = 0;
    if (!navview::ProjectWorld(root, 0, 0, ox, oy) || !navview::ProjectWorld(root, D, 0, axx, axy) || !navview::ProjectWorld(root, 0, D, azx, azy))
        return;
    axx = (axx - ox) / D, axy = (axy - oy) / D, azx = (azx - ox) / D, azy = (azy - oy) / D;
    const bool linear = navview::ProjectWorld(root, -3 * D, 4 * D, cx, cy) && std::fabs(ox - 3 * D * axx + 4 * D * azx - cx) < 1 && std::fabs(oy - 3 * D * axy + 4 * D * azy - cy) < 1;
    const float spacingPx = static_cast<float>(f.spacing) * std::sqrt(axx * axx + axy * axy);
    const float hexR = spacingPx / std::sqrt(3.0f) * 0.94f; // (a hair's gap between neighbours)
    int drawn = 0;
    if (hexR >= 0.75f)
        for (size_t c = 0; c < f.cells.size(); ++c)
        {
            if (!g_visible[c])
                continue;
            const influence::Cell& cell = f.cells[c];
            float sx = 0, sy = 0;
            if (linear)
                sx = ox + cell.x * axx + cell.z * azx, sy = oy + cell.x * axy + cell.z * azy;
            else if (!navview::ProjectWorld(root, cell.x, cell.z, sx, sy))
                continue;
            if (!port.Holds(sx, sy))
                continue;
            const float t = influence::StrengthT(influence::CellShips(cell));
            const float r = hexR * influence::CellScale(t);
            float xy[12];
            for (int k = 0; k < 6; ++k) // pointy-top: corners at 30 + 60 k degrees
            {
                const float a = (30.0f + 60.0f * k) * 0.0174532925f;
                xy[k * 2] = sx + r * std::cos(a), xy[k * 2 + 1] = sy + r * std::sin(a);
            }
            Poly(xy, 6, Argb(colour[influence::CellRelation(cell)] & 0xFFFFFFu, influence::CellAlpha(t)));
            ++drawn;
        }
    // the legend: navmap_scene.cpp Legend
    if (!(legend.y1 > legend.y0)) // (none asked: HUD 2's page over the map has its own)
        return;
    navscene::LegendIn legendIn;
    legendIn.column = legend, legendIn.edge = edge, legendIn.H = H, legendIn.keep = keep, legendIn.nKeep = nKeep;
    std::copy(colour, colour + 3, legendIn.colour);
    navscene::Legend(legendIn);
    QueryPerformanceCounter(&t1);
    g_drawMs += Ms(t0, t1), ++g_drawFrames, g_drawn = drawn;
    if (g_drawFrames == 300 && !g_drawLogged)
    {
        g_drawLogged = true;
        Log("map cells: draw %.3f ms a frame (mean of 300 frames, %d of %zu cells drawn, hex %.1f px, %s projection)", g_drawMs / g_drawFrames, drawn, f.cells.size(), hexR,
            linear ? "linear" : "per-cell");
    }
}

// No join here (audit 312_): the worker runs below normal priority, and on a busy machine a job in its hands (a system's files read, which no
// cancel reaches) waited seconds for a processor while the game's thread waited on it - 7 to 9 s with no frame at a hud_style switch right after a
// docked load, the harness's no-answer timeout. The seq step makes whatever it still hands in another work's (Step takes only g_seq's).
void Drop()
{
    if (g_system || g_keep.Count())
        Log("map cells: shut down (HUD 2 gave back): system %08X dropped, %zu kept systems dropped", g_system, g_keep.Count());
    g_cancel = true; // (a computation stops at its next row or simulation)
    ++g_seq;
    AcquireSRWLockExclusive(&g_lock);
    g_hasJob = g_hasLoaded = g_hasComputed = false;
    g_loadedOut = Loaded(), g_computedOut = Computed();
    ReleaseSRWLockExclusive(&g_lock);
    g_system = 0, g_world.reset(), g_field.reset(), g_groups.clear(), g_fieldRelations.clear(), g_pendingRelations.clear(), g_keep.Clear();
    g_computing = g_loading = g_failed = false, g_visibleFor = nullptr, g_visible.clear();
    g_playerSystem = 0, g_mapAsked = 0, g_bgChecked = g_bgWork = g_jobTimed = false, g_frames = g_jobFrom = g_jobTo = g_timedFrom = 0, g_lastFrame.QuadPart = 0;
    g_status = "idle";
}

void Shutdown()
{
    Drop();
    if (g_thread)
    {
        InterlockedExchange(&g_stop, 1);
        SetEvent(g_wake);
        // (raised to the caller's priority for its last job: a busy machine's normal threads cannot hold the stop on it for seconds)
        SetThreadPriority(g_thread, THREAD_PRIORITY_NORMAL);
        WaitForSingleObject(g_thread, INFINITE);
        CloseHandle(g_thread);
        g_thread = nullptr;
    }
    if (g_wake)
        CloseHandle(g_wake), g_wake = nullptr;
}

std::string Status()
{
    std::ostringstream o;
    o << "cells: " << g_status << (g_loading ? " [loading]" : "") << (g_computing ? " [computing]" : "") << (g_failed ? " [failed]" : "")
      << (g_bgWork ? " [background]" : "");
    if (g_drawFrames)
        o << "; draw " << g_drawMs / g_drawFrames << " ms mean over " << g_drawFrames << " frames, " << g_drawn << " drawn";
    return o.str();
}
} // namespace mapcells
