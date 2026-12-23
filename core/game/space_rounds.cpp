// Munitions in flight: a munition's damage, guided missiles, gun rounds (CBeam), the incoming-rounds prediction with
// the shield damage model, and the round outcome learning (TrackRounds). Split from space.cpp on 24 Oct 2026 (a file
// move: the functions are unchanged).
#include "game/space_internal.h"
#include "clock.h"

#include "fldll.h"
#include "flexe.h"
#include "game/ai.h"
#include "game/events.h"
#include "game/flhash.h"
#include "game/gameclock.h"
#include "game/hostcalls.h"
#include "game/ini.h"
#include "game/round_tables.h"
#include "log.h"
#include "workerguard.h"

#include <atomic>
#include <sstream>
#include <unordered_map>

namespace space
{
static bool ReadMissile(const Api& a, void* o, void*(__fastcall* guidedTarget)(void*, void*), Missile& m)
{
    const Accessors& acc = Acc();
    if (!acc.getArchetype || !acc.projOwner)
        return false;
    __try
    {
        m.id = *a.getId(o, nullptr);
        const u32* owner = acc.projOwner(o);
        m.owner = owner ? *owner : 0;
        m.what = MunitionOf(acc.getArchetype(o));
        if (guidedTarget)
        {
            void* t = guidedTarget(o, nullptr); // IObjRW (its get_id)
            const auto getId = dll::ObjGetId.get<dll::ObjGetIdFn>(t);
            m.targetId = getId ? getId(t) : 0;
        }
        return m.id != 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

// A guided object's own velocity: CObject::get_velocity by its slot in the CGuided's vtable (CGuided does not override it;
// the Vector comes back by value, a hidden pointer), as a round's is read (ReadBeam). False when unread or not finite.
static hk::Virtual g_guidedVelocity{"common.dll", "??_7CGuided@@6B@", "?get_velocity@CObject@@UBE?AVVector@@XZ"};
static bool ReadGuidedVelocity(const void* o, float v[3])
{
    typedef float*(__fastcall * Fn)(const void*, void*, float*);
    const Fn fn = g_guidedVelocity.get<Fn>(o);
    if (!fn || !IsClass(o, "??_7CGuided@@6B@"))
        return false;
    __try
    {
        fn(o, nullptr, v);
        return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

std::vector<Missile> Missiles()
{
    std::vector<Missile> out;
    const Api& a = GetApi();
    const u32 player = InSpace() ? Mem<u32>(exe::PlayerShipId) : 0;
    float me[3];
    if (!a.ok || !player || !Location(a, player, me))
        return out;
    static void*(__fastcall * guidedTarget)(void*, void*) = reinterpret_cast<void*(__fastcall*)(void*, void*)>(
        GetProcAddress(GetModuleHandleA("common.dll"), "?get_target@CGuided@@QBEPAUIObjRW@@XZ"));
    // Closing speed from an earlier sample at least 30 ms old (callers in quick succession share it safely); between
    // two such samples the last closing speed stands. Was: GetTickCount (~16 ms steps) and 0 whenever the sample was
    // too fresh - at high frame rates several frames in every 50 ms read 0, dropping the missile dodge.
    // Timed by the game clock (was QueryPerformanceCounter: at k x game speed a wall-timed difference
    // read k times too fast): 30 ms of game time, m per game second.
    struct Sample
    {
        float distance;
        double time;
        float closing;
    };
    static std::unordered_map<u32, Sample> lastDist;
    const double now = gameclock::NowSec();
    std::vector<void*> objs;
    Collect(a, kClassGuided, Mem<u32>(exe::PlayerSystem), objs);
    std::unordered_map<u32, Sample> seen;
    for (void* o : objs)
    {
        Missile m;
        if (!ReadMissile(a, o, guidedTarget, m) || !Location(a, m.id, m.pos))
            continue;
        const float dx = m.pos[0] - me[0], dy = m.pos[1] - me[1], dz = m.pos[2] - me[2];
        m.distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        m.targetsPlayer = m.targetId == player;
        m.velOk = ReadGuidedVelocity(o, m.vel);
        m.left = IsClass(o, "??_7CGuided@@6B@") ? LifeLeft(o) : -1;
        const auto it = lastDist.find(m.id);
        if (it == lastDist.end())
            seen[m.id] = {m.distance, now, 0.0f};
        else if (now - it->second.time >= 0.03)
        {
            m.closing = static_cast<float>((it->second.distance - m.distance) / (now - it->second.time));
            seen[m.id] = {m.distance, now, m.closing};
        }
        else
        {
            m.closing = it->second.closing;
            seen[m.id] = it->second;
        }
        out.push_back(m);
    }
    lastDist.swap(seen);
    std::sort(out.begin(), out.end(), [](const Missile& x, const Missile& y) { return x.distance < y.distance; });
    return out;
}

// Gun rounds: CBeam objects (class 0x67) through Common.dll's exported accessors, behind the CBeam class check.
typedef const float*(__fastcall* LastPosFn)(const void*, void*);
typedef float*(__fastcall* VelocityFn)(const void*, void*, float*); // returns the Vector by value (hidden ptr)
typedef const u32*(__fastcall* OwnerFn)(const void*, void*);
typedef const void*(__fastcall* MunitionFn)(const void*, void*);

static bool ReadBeam(const void* o, LastPosFn lastPos, VelocityFn velocity, OwnerFn owner, MunitionFn munition,
                     float p[3], float v[3], u32& own, const void*& arch)
{
    __try
    {
        const u32* ow = owner(o, nullptr);
        own = ow ? *ow : 0;
        const float* lp = lastPos(o, nullptr);
        if (!lp)
            return false;
        memcpy(p, lp, 12);
        velocity(o, nullptr, v);
        arch = munition(o, nullptr);
        return std::isfinite(p[0]) && std::isfinite(v[0]);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

// The ship's bounding box in its own axes (CObject::get_surface_extents, virtual: the CShip's own override by slot).
static hk::Virtual g_surfaceExtents{"common.dll", "??_7CShip@@6BCEqObj@@@",
                                    "?get_surface_extents@CObject@@UBE_NAAVVector@@0@Z"};
bool ShipExtents(void* ship, float mn[3], float mx[3])
{
    typedef bool(__fastcall * Fn)(void*, void*, float*, float*);
    const Fn fn = g_surfaceExtents.get<Fn>(ship);
    if (!fn || !IsClass(ship, "??_7CShip@@6BCEqObj@@@"))
        return false;
    __try
    {
        return fn(ship, nullptr, mn, mx) && std::isfinite(mn[0]) && mx[0] > mn[0] && mx[1] > mn[1] && mx[2] > mn[2];
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

// The shield damage tables (round_tables.h), built once at launch on a worker thread: the game's thread never reads them
// from disk (until 21 Nov 2026 the first round that needed them did, a 13-20 ms frame at the first enemy fire of each
// session: audit 299_ VERIFIER). The worker reads four DATA files and hashes nicknames in-tree (flhash: no game call);
// the game's thread takes the tables once published. Until then (the logic started in flight, a hot reload: some ms) and
// if the load failed, a round's factor is 1, its energy damage 0 and the hull factor 0.5, the tables' own "unknown",
// said once in the log.
static std::atomic<const roundtables::Tables*> g_tables{nullptr};
static std::atomic<long> g_tablesState{0}; // 0 not started, 1 loading, 2 ready, 3 failed (no worker), 4 the load faulted
static HANDLE g_tablesThread = nullptr;
static double g_tablesMs = 0;   // the worker's load (ms), written before the publish
static size_t g_tablesSections = 0;
static workerguard::Fault g_tablesFault; // (written before state 4)

static void LoadTables()
{
    const double t0 = perf::Now();
    const roundtables::Files f = roundtables::ReadFiles(ini::DataPath(""));
    auto* t = new roundtables::Tables(roundtables::Build(f, flhash::CreateId));
    g_tablesSections = f.Sections(), g_tablesMs = (perf::Now() - t0) * 1000.0;
    g_tables.store(t, std::memory_order_release);
    g_tablesState.store(2, std::memory_order_release);
}

// A fault in the readers ends the load only: the rounds keep the tables' "unknown" for the session (said once, below).
static DWORD WINAPI TablesWorker(void*)
{
    if (!workerguard::Run("rounds", [](void*) { LoadTables(); }, nullptr, g_tablesFault))
        g_tablesState.store(4, std::memory_order_release);
    return 0;
}

static bool g_tablesSaid = false; // (the load's line, once per load)
void LoadRoundTables()
{
    const long state = g_tablesState.load(std::memory_order_acquire);
    if (state == 2 && !g_tablesSaid)
    {
        g_tablesSaid = true;
        if (const roundtables::Tables* t = g_tables.load(std::memory_order_acquire))
            Log("round tables: %u munitions, %u shield generators, %u shield factors, hull factor %g (%u sections, read on a worker in %.1f ms)",
                static_cast<unsigned>(t->weaponType.size()), static_cast<unsigned>(t->shieldType.size()),
                static_cast<unsigned>(t->mods.size()), t->hullDamageFactor, static_cast<unsigned>(g_tablesSections), g_tablesMs);
    }
    if (state == 4 && !g_tablesSaid)
    {
        g_tablesSaid = true;
        Log("round tables: the worker's load faulted (%s): a round's shield damage from the defaults (factor 1, energy 0, hull factor 0.5)",
            workerguard::Text(g_tablesFault).c_str());
    }
    long expected = 0;
    if (state != 0 || !g_tablesState.compare_exchange_strong(expected, 1))
        return;
    g_tablesSaid = false;
    g_tablesThread = CreateThread(nullptr, 0, TablesWorker, nullptr, 0, nullptr);
    if (!g_tablesThread)
    {
        g_tablesState.store(3);
        Log("round tables: no worker thread (error %lu): a round's shield damage from the defaults (factor 1, energy 0)", GetLastError());
    }
}

void StopRoundTables()
{
    if (g_tablesThread)
    {
        // the worker reads four files and builds maps (no game call, no lock): it ends on its own, in ms
        WaitForSingleObject(g_tablesThread, INFINITE);
        CloseHandle(g_tablesThread);
        g_tablesThread = nullptr;
    }
    delete g_tables.exchange(nullptr);
    g_tablesState.store(0);
}

// The published tables, or null (not loaded yet, or failed: said once).
static const roundtables::Tables* RoundTables()
{
    if (const roundtables::Tables* t = g_tables.load(std::memory_order_acquire))
        return t;
    static bool said = false;
    if (!said)
        said = true, Log("round tables: not ready when a round needed them (state %ld): its shield damage from the defaults (factor 1, "
                         "energy 0, hull factor 0.5) until they are",
                         g_tablesState.load());
    return nullptr;
}

std::string RoundTablesCheck()
{
    std::ostringstream o;
    const roundtables::Tables* t = g_tables.load(std::memory_order_acquire);
    o << "round tables state=" << g_tablesState.load();
    if (!t)
        return o.str() + " (not published)";
    o << " munitions=" << t->weaponType.size() << " energy=" << t->energyDamage.size() << " shields=" << t->shieldType.size()
      << " factors=" << t->mods.size() << " hull_factor=" << t->hullDamageFactor << " sections=" << g_tablesSections
      << " worker_ms=" << g_tablesMs;
    // the former load on this thread, with the game's own CreateID: the same tables?
    const Api& a = GetApi();
    if (!a.createId)
        return o.str() + " | check: no CreateID export";
    const double t0 = perf::Now();
    const roundtables::Tables ref = roundtables::Build(roundtables::ReadFiles(ini::DataPath("")), a.createId);
    o << " | check with the game's CreateID (" << (perf::Now() - t0) * 1000.0 << " ms here): equal=" << roundtables::Equal(*t, ref);
    return o.str();
}

std::vector<Round> IncomingRounds(float horizon, float radius, u32 shieldArch)
{
    std::vector<Round> out;
    const Api& a = GetApi();
    const u32 player = InSpace() ? Mem<u32>(exe::PlayerShipId) : 0;
    float me[3];
    if (!a.ok || !player || !Location(a, player, me))
        return out;
    static const HMODULE common = GetModuleHandleA("common.dll");
    static const LastPosFn lastPos =
        reinterpret_cast<LastPosFn>(GetProcAddress(common, "?get_last_pos@CBeam@@QBEABVVector@@XZ"));
    static const VelocityFn velocity =
        reinterpret_cast<VelocityFn>(GetProcAddress(common, "?get_velocity@CBeam@@UBE?AVVector@@XZ"));
    static const OwnerFn owner = reinterpret_cast<OwnerFn>(GetProcAddress(common, "?get_owner@CProjectile@@QBEABIXZ"));
    static const MunitionFn munition =
        reinterpret_cast<MunitionFn>(GetProcAddress(common, "?munitionarch@CBeam@@QBEPBUMunition@Archetype@@XZ"));
    if (!lastPos || !velocity || !owner || !munition)
        return out;
    // the player's velocity from positions >= 30 ms apart (the last estimate stands in between); game time (the game
    // clock,; was QueryPerformanceCounter): 30 ms and 1 s of game time, m per game second
    static float lastMe[3] = {}, vMe[3] = {};
    static double lastT = 0;
    const double now = gameclock::NowSec();
    if (lastT > 0 && now - lastT >= 0.03 && now - lastT < 1.0)
        for (int i = 0; i < 3; ++i)
            vMe[i] = static_cast<float>((me[i] - lastMe[i]) / (now - lastT));
    else if (now - lastT >= 1.0)
        vMe[0] = vMe[1] = vMe[2] = 0;
    if (now - lastT >= 0.03)
        memcpy(lastMe, me, sizeof(me)), lastT = now;
    const float r = radius > 0 ? radius : std::max(5.0f, PlayerRadius());
    // the hull's box in ship axes (rows of the pose: right = column 0, up = column 1, back = column 2)
    float mn[3] = {}, mx[3] = {}, pose[9] = {}, posePos[3];
    const bool box = radius <= 0 && ShipExtents(PlayerCShip(), mn, mx) && ObjectPose(player, posePos, pose);
    std::vector<void*> objs;
    Collect(a, kClassBeam, 0, objs);
    for (void* o : objs)
    {
        if (!IsClass(o, "??_7CBeam@@6B@"))
            continue;
        Round rd;
        float p[3], v[3];
        const void* arch = nullptr;
        if (!ReadBeam(o, lastPos, velocity, owner, munition, p, v, rd.owner, arch) || rd.owner == player)
            continue;
        if (const MunitionRead what = MunitionOf(arch); what.arch)
        {
            rd.hullDamage = what.hull;
            rd.munition = what.arch; // (the nickname hash the tables are keyed by)
            static const roundtables::Tables kUnknown; // (the tables not published: their own "unknown")
            const roundtables::Tables* tables = RoundTables();
            const roundtables::Tables& tb = tables ? *tables : kUnknown;
            rd.shieldMod = roundtables::ShieldMod(tb, rd.munition, shieldArch); // (1 without a shield)
            rd.shieldDamage = roundtables::ShieldDamage(tb, rd.munition, rd.hullDamage, rd.shieldMod);
        }
        // closest approach of the relative straight path
        const float d[3] = {p[0] - me[0], p[1] - me[1], p[2] - me[2]};
        const float w[3] = {v[0] - vMe[0], v[1] - vMe[1], v[2] - vMe[2]};
        const float ww = w[0] * w[0] + w[1] * w[1] + w[2] * w[2];
        if (!std::isfinite(ww) || ww < 1)
            continue;
        const float t = -(d[0] * w[0] + d[1] * w[1] + d[2] * w[2]) / ww;
        if (t < 0 || t > horizon)
            continue;
        const float c[3] = {d[0] + w[0] * t, d[1] + w[1] * t, d[2] + w[2] * t};
        rd.miss = std::sqrt(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
        rd.tHit = t;
        bool hit = rd.miss <= r;
        if (box) // the closest point in ship axes inside the hull's box + 1 m (a round's own size, aim spread)
        {
            hit = true;
            for (int k = 0; k < 3 && hit; ++k)
            {
                const float local = c[0] * pose[k] + c[1] * pose[3 + k] + c[2] * pose[6 + k];
                hit = local >= mn[k] - 1.0f && local <= mx[k] + 1.0f;
            }
        }
        if (hit)
            out.push_back(rd);
    }
    std::sort(out.begin(), out.end(), [](const Round& x, const Round& y) { return x.tHit < y.tHit; });
    return out;
}

// The round's own space id: CSimple::get_id, the export the host's hit report reads its HitReport::object by
// (core\host\uihooks.cpp ReadSource), so a round here and a report there name the same id.
static u32 ReadRoundId(const Api& a, void* o)
{
    __try
    {
        const u32* id = a.getId(o, nullptr);
        return id ? *id : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}

std::vector<RoundRead> RoundsNear(const float me[3], float within, int* walked, bool own)
{
    std::vector<RoundRead> out;
    if (walked)
        *walked = 0;
    const Api& a = GetApi();
    const u32 player = InSpace() ? Mem<u32>(exe::PlayerShipId) : 0;
    if (!a.ok || !player || !me)
        return out;
    static const HMODULE common = GetModuleHandleA("common.dll");
    static const LastPosFn lastPos =
        reinterpret_cast<LastPosFn>(GetProcAddress(common, "?get_last_pos@CBeam@@QBEABVVector@@XZ"));
    static const VelocityFn velocity =
        reinterpret_cast<VelocityFn>(GetProcAddress(common, "?get_velocity@CBeam@@UBE?AVVector@@XZ"));
    static const OwnerFn owner = reinterpret_cast<OwnerFn>(GetProcAddress(common, "?get_owner@CProjectile@@QBEABIXZ"));
    static const MunitionFn munition =
        reinterpret_cast<MunitionFn>(GetProcAddress(common, "?munitionarch@CBeam@@QBEPBUMunition@Archetype@@XZ"));
    if (!lastPos || !velocity || !owner || !munition)
        return out;
    std::vector<void*> objs;
    Collect(a, kClassBeam, 0, objs);
    if (walked)
        *walked = static_cast<int>(objs.size());
    const float within2 = within * within;
    for (void* o : objs)
    {
        if (!IsClass(o, "??_7CBeam@@6B@"))
            continue;
        RoundRead r;
        const void* arch = nullptr;
        if (!ReadBeam(o, lastPos, velocity, owner, munition, r.pos, r.vel, r.owner, arch) || (r.owner == player) != own ||
            !std::isfinite(r.pos[1]) || !std::isfinite(r.pos[2]) || !std::isfinite(r.vel[1]) || !std::isfinite(r.vel[2]))
            continue;
        const float dx = r.pos[0] - me[0], dy = r.pos[1] - me[1], dz = r.pos[2] - me[2];
        if (dx * dx + dy * dy + dz * dz > within2)
            continue;
        r.id = ReadRoundId(a, o), r.key = reinterpret_cast<uintptr_t>(o);
        r.left = LifeLeft(o), r.what = MunitionOf(arch);
        out.push_back(r);
    }
    return out;
}

// Round outcome learning: bands of the closest approach (m): 0-1, 1-2, 2-3, 3-4, 4-6, 6+.
static const float kBandEdge[] = {1, 2, 3, 4, 6, 1e9f};
static int g_bandHit[6] = {}, g_bandMiss[6] = {};
static int Band(float miss)
{
    int b = 0;
    while (b < 5 && miss >= kBandEdge[b])
        ++b;
    return b;
}

float RoundHitChance(float miss)
{
    const int b = Band(miss), n = g_bandHit[b] + g_bandMiss[b];
    return n < 10 ? 0.5f : static_cast<float>(g_bandHit[b]) / n;
}

std::string RoundStats()
{
    std::ostringstream o;
    static const char* kName[] = {"0-1", "1-2", "2-3", "3-4", "4-6", "6+"};
    o << "round outcomes by closest approach (m): ";
    for (int b = 0; b < 6; ++b)
        o << kName[b] << " " << g_bandHit[b] << "/" << g_bandHit[b] + g_bandMiss[b] << "  ";
    return o.str();
}

static struct
{
    bool any = false;
    u32 munition = 0, owner = 0;
    float dir[3] = {};
    double when = 0;
} g_lastHit;

bool LastRoundHit(u32& munition, u32& owner, float dir[3], double& when)
{
    if (!g_lastHit.any)
        return false;
    munition = g_lastHit.munition, owner = g_lastHit.owner, when = g_lastHit.when;
    memcpy(dir, g_lastHit.dir, sizeof(g_lastHit.dir));
    return true;
}

// TEST ONLY `rounds hits on|off|dump`: each round TrackRounds counts as a hit, with the ship that fired it and the damage its munition
// does (hull, and the shield's while it is up: the same model as IncomingRounds), beside the player's measured shield and hull loss each
// frame and the game's own hit reports (hostcalls::PlayerHitsSince: the damage indicator's input, with the owner). Off: nothing runs.
namespace hits
{
struct Event
{
    double t;
    u32 kind; // 1 a tracked round's hit (predicted damage), 2 a frame's measured loss, 3 a game hit report
    u32 owner, munition;
    float shield, hull; // kind 1: predicted damage; kind 2: measured loss (points)
    bool shieldUp;
    double wall = 0; // flclock::WallSec at the push: the clock of `hud2 threat / reticle trace`, to join them per frame
};
constexpr size_t kMax = 4096;
static bool g_on = false;
static std::vector<Event> g_ev;
static float g_lastShield = -1, g_lastHull = -1;
static u32 g_reportSeq = 0;
static bool g_reportSeqKnown = false;
static u32 g_shieldArch = 0;
static bool g_shieldUp = false;

static void Push(const Event& e)
{
    if (g_ev.size() < kMax)
    {
        g_ev.push_back(e);
        g_ev.back().wall = flclock::WallSec();
    }
}

// once a frame while on: the measured loss and the game's reports
static void Frame(double now)
{
    ai::Self s;
    if (!ai::ReadSelf(s))
    {
        g_lastShield = g_lastHull = -1;
        return;
    }
    g_shieldArch = s.shieldArch;
    const float shield = s.shield >= 0 ? s.shield * s.shieldMax : 0, hull = s.hull >= 0 ? s.hull * s.hullMax : -1;
    g_shieldUp = s.shield > 0;
    if (g_lastHull >= 0 && hull >= 0)
    {
        const float ds = g_lastShield - shield, dh = g_lastHull - hull;
        if (ds > 0.01f || dh > 0.01f)
            Push({now, 2, 0, 0, std::max(0.0f, ds), std::max(0.0f, dh), g_shieldUp});
    }
    g_lastShield = shield, g_lastHull = hull;
    HitReport buf[32];
    int n = 0;
    u32 seq = 0;
    if (hostcalls::PlayerHitsSince(g_reportSeqKnown ? g_reportSeq : 0, buf, 32, &n, &seq))
    {
        if (g_reportSeqKnown)
            for (int i = 0; i < n; ++i)
                Push({now, 3, buf[i].owner, buf[i].cls, 0, 0, g_shieldUp});
        g_reportSeq = seq, g_reportSeqKnown = true;
    }
}

static void Hit(double now, u32 owner, u32 munition, const void* arch)
{
    const float hull = MunitionOf(arch).hull;
    static const roundtables::Tables kUnknown;
    const roundtables::Tables* tables = RoundTables();
    const roundtables::Tables& tb = tables ? *tables : kUnknown;
    const float mod = roundtables::ShieldMod(tb, munition, g_shieldArch);
    Push({now, 1, owner, munition, roundtables::ShieldDamage(tb, munition, hull, mod), hull, g_shieldUp});
}
} // namespace hits

std::string RoundHits(const std::string& what)
{
    using namespace hits;
    if (what == "on" || what == "off")
    {
        if (!TestSwitch())
            return "rounds hits: the test switch is off";
        g_on = what == "on";
        g_ev.clear(), g_lastShield = g_lastHull = -1, g_reportSeqKnown = false;
        return std::string("rounds hits ") + what;
    }
    // dump: the events since the last dump, then per owner: hits, predicted shield / hull, the game's reports
    std::ostringstream o;
    o.setf(std::ios::fixed);
    o.precision(2);
    struct Sum
    {
        int hits = 0, reports = 0;
        float shield = 0, hull = 0;
    };
    std::unordered_map<u32, Sum> by;
    float lossShield = 0, lossHull = 0;
    o << "rounds hits on=" << (g_on ? 1 : 0) << " events=" << g_ev.size() << " shield_arch=" << g_shieldArch;
    for (const Event& e : g_ev)
    {
        o << "\n" << e.t << " " << (e.kind == 1 ? "hit" : e.kind == 2 ? "loss" : "report") << " owner=" << e.owner << " mun=" << e.munition
          << " shield=" << e.shield << " hull=" << e.hull << " up=" << (e.shieldUp ? 1 : 0);
        o.precision(4);
        o << " wall=" << e.wall;
        o.precision(2);
        if (e.kind == 1)
            ++by[e.owner].hits, by[e.owner].shield += e.shield, by[e.owner].hull += e.hull;
        else if (e.kind == 3)
            ++by[e.owner].reports;
        else
            lossShield += e.shield, lossHull += e.hull;
    }
    for (const auto& [owner, s] : by)
        o << "\nsum owner=" << owner << " hits=" << s.hits << " reports=" << s.reports << " pred_shield=" << s.shield << " pred_hull=" << s.hull;
    o << "\nsum measured shield=" << lossShield << " hull=" << lossHull;
    g_ev.clear();
    return o.str();
}

void TrackRounds()
{
    struct Track
    {
        float miss;
        double tHit; // absolute time of the predicted closest approach
        double seen; // last time it was in the list
        u32 munition, owner;
        float dir[3];     // flight direction (unit)
        const void* arch; // its munition archetype (TEST ONLY `rounds hits`: its damage)
    };
    static std::unordered_map<uintptr_t, Track> live; // by CBeam pointer
    // game time (the game clock,; was QueryPerformanceCounter): the rounds' predicted times are game
    // seconds, and a pause no longer ages every tracked round into a miss
    const double now = gameclock::NowSec();
    const Api& a = GetApi();
    const u32 player = InSpace() ? Mem<u32>(exe::PlayerShipId) : 0;
    if (!a.ok || !player)
    {
        live.clear();
        return;
    }
    if (hits::g_on)
        hits::Frame(now);
    // which tracked rounds still exist
    std::vector<void*> objs;
    Collect(a, kClassBeam, 0, objs);
    std::unordered_map<uintptr_t, bool> present;
    for (void* o : objs)
        present[reinterpret_cast<uintptr_t>(o)] = true;
    for (auto it = live.begin(); it != live.end();)
    {
        const Track& t = it->second;
        const bool there = present.count(it->first) != 0;
        if (!there) // vanished: at its predicted time = a hit (else it ended otherwise: not counted)
        {
            if (std::fabs(now - t.tHit) < 0.08 || (t.seen <= t.tHit && now >= t.tHit - 0.02))
            {
                ++g_bandHit[Band(t.miss)];
                g_lastHit.any = true;
                g_lastHit.munition = t.munition, g_lastHit.owner = t.owner, g_lastHit.when = now;
                memcpy(g_lastHit.dir, t.dir, sizeof(t.dir));
                if (hits::g_on)
                    hits::Hit(now, t.owner, t.munition, t.arch);
            }
            it = live.erase(it);
        }
        else if (now > t.tHit + 0.15) // still flying well after its closest approach: a miss
        {
            ++g_bandMiss[Band(t.miss)];
            it = live.erase(it);
        }
        else
        {
            it->second.seen = now;
            ++it;
        }
    }
    // new rounds predicted to reach the hull's box within 1 s (the same test as IncomingRounds)
    float me[3];
    if (!Location(a, player, me))
        return;
    // pointers of the rounds IncomingRounds reports: match by re-reading each beam here
    static const HMODULE common = GetModuleHandleA("common.dll");
    static const LastPosFn lastPos =
        reinterpret_cast<LastPosFn>(GetProcAddress(common, "?get_last_pos@CBeam@@QBEABVVector@@XZ"));
    static const VelocityFn velocity =
        reinterpret_cast<VelocityFn>(GetProcAddress(common, "?get_velocity@CBeam@@UBE?AVVector@@XZ"));
    static const OwnerFn owner = reinterpret_cast<OwnerFn>(GetProcAddress(common, "?get_owner@CProjectile@@QBEABIXZ"));
    static const MunitionFn munition =
        reinterpret_cast<MunitionFn>(GetProcAddress(common, "?munitionarch@CBeam@@QBEPBUMunition@Archetype@@XZ"));
    if (!lastPos || !velocity || !owner || !munition)
        return;
    float mn[3] = {}, mx[3] = {}, pose[9] = {}, posePos[3];
    if (!ShipExtents(PlayerCShip(), mn, mx) || !ObjectPose(player, posePos, pose))
        return;
    for (void* o : objs)
    {
        const uintptr_t key = reinterpret_cast<uintptr_t>(o);
        if (live.count(key) || !IsClass(o, "??_7CBeam@@6B@"))
            continue;
        float p[3], v[3];
        u32 own = 0;
        const void* arch = nullptr;
        if (!ReadBeam(o, lastPos, velocity, owner, munition, p, v, own, arch) || own == player)
            continue;
        // the player's own motion is small against a round's (~600-900 m/s) over < 1 s: ignored here
        const float d[3] = {p[0] - me[0], p[1] - me[1], p[2] - me[2]};
        const float ww = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
        if (ww < 1)
            continue;
        const float t = -(d[0] * v[0] + d[1] * v[1] + d[2] * v[2]) / ww;
        if (t < 0.05f || t > 1.0f)
            continue;
        const float c[3] = {d[0] + v[0] * t, d[1] + v[1] * t, d[2] + v[2] * t};
        bool in = true;
        for (int k = 0; k < 3 && in; ++k)
        {
            const float local = c[0] * pose[k] + c[1] * pose[3 + k] + c[2] * pose[6 + k];
            in = local >= mn[k] - 1.0f && local <= mx[k] + 1.0f;
        }
        if (in)
        {
            const float vl = std::sqrt(ww);
            const u32 mun = arch && IsMunitionArch(arch) && a.archId ? a.archId(arch, nullptr) : 0; // Root::get_id
            live[key] = {std::sqrt(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]),
                         now + t,
                         now,
                         mun,
                         own,
                         {v[0] / vl, v[1] / vl, v[2] / vl},
                         arch};
        }
    }
}
} // namespace space
