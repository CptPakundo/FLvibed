// Content.dll's dock queues: the game side (dockqueue.h) - the layout resolved per Content.dll load, the live read, the
// target's terminals, the debug verb and its per-frame watch (the timing check of GitHub 96).
#include "game/dockqueue.h"
#include "fldll.h"
#include "game/ai.h"
#include "game/dockpath.h"
#include "game/fl.h"
#include "game/flight.h"
#include "game/space.h"
#include "hook.h"
#include "log.h"
#include "safemem.h"

namespace dockq
{
namespace
{
template <class T> void Get(T& p, HMODULE m, const char* name) { p = reinterpret_cast<T>(GetProcAddress(m, name)); }

bool GameRead(uintptr_t addr, void* out, size_t len, void*) { return addr >= 0x10000 && safemem::Read(addr, out, len); }

bool PeInfo(HMODULE m, u32& ts, u32& soi)
{
    const uintptr_t b = reinterpret_cast<uintptr_t>(m);
    u32 lfanew = 0, sig = 0;
    return safemem::Read(b + 0x3C, &lfanew, 4) && lfanew < 0x1000 && safemem::Read(b + lfanew, &sig, 4) &&
           sig == IMAGE_NT_SIGNATURE && safemem::Read(b + lfanew + 8, &ts, 4) &&
           safemem::Read(b + lfanew + 24 + 56, &soi, 4); // FileHeader.TimeDateStamp, OptionalHeader.SizeOfImage
}

struct Resolved
{
    HMODULE content = nullptr;
    u32 ts = 0, soi = 0;
    bool done = false;
    const char* fail = nullptr; // cached until Content.dll is another load
    raw::Layout l;
};
Resolved g_res;

// once per Content.dll load (each save load is a fresh one): nullptr = usable, else why not
const char* Resolve()
{
    HMODULE c = GetModuleHandleA("content.dll");
    if (!c)
        return "no Content.dll (no single-player game: a multiplayer client's queues are on the server)";
    u32 ts = 0, soi = 0;
    if (!PeInfo(c, ts, soi))
        return "Content.dll's header is unreadable";
    Resolved& r = g_res;
    if (r.done && r.content == c && r.ts == ts && r.soi == soi)
        return r.fail;
    r = Resolved{};
    r.done = true, r.content = c, r.ts = ts, r.soi = soi;
    r.l.image = reinterpret_cast<uintptr_t>(c), r.l.imageEnd = r.l.image + soi;
    const uintptr_t tick = hk::FindInModule("content.dll", raw::kTickSig, 0);
    const uintptr_t cancel = hk::FindInModule("content.dll", raw::kCancelSig, 0);
    const uintptr_t finish = hk::FindInModule("content.dll", raw::kFinishSig, 0);
    r.fail = raw::ParseLayout(GameRead, nullptr, tick, cancel, finish, r.l);
    if (r.fail)
        Log("dockq: %s - the dock queues are not read for this load", r.fail);
    else
        Log("dockq: Content.dll %08X (stamp %08X) waiting head RVA 0x%X, docking head RVA 0x%X, clock RVA 0x%X, "
            "time-out %.1f s, node ship +0x%X inside +0x%X time +0x%X never +0x%X",
            static_cast<u32>(r.l.image), ts, static_cast<u32>(r.l.waitHeadAt - r.l.image),
            static_cast<u32>(r.l.dockHeadAt - r.l.image), static_cast<u32>(r.l.clockAt - r.l.image), r.l.kick,
            r.l.shipOff, r.l.insideOff, r.l.timeOff, r.l.neverOff);
    return r.fail;
}

// Server.dll's object lookup by id (FUN_06d00670, RVA 0x20670 in 1.1 / HD Edition 0.7.1: the IObjRW* every
// pub::SpaceObj / pub::AI export starts from; null for no object or one being removed). Unique in both builds.
const char* const kServerFindSig = "83 EC 08 56 8D 44 24 08 50 8D 4C 24 08 51 8D 54 24 18 52 E8 ?? ?? ?? ?? 83 C4 0C 84 C0 75 "
                                   "08 33 F6 89 74 24 04 EB 04 8B 74 24 04 85 F6 74 15 8B 06 8B CE FF 90 60 01 00 00 84 C0 "
                                   "74 07 33 C0 5E 83 C4 08 C3";

struct Fns
{
    HMODULE server = nullptr, common = nullptr;
    int(__cdecl* terminalInfo)(const u32&, int, void*) = nullptr; // pub::SpaceObj::GetTerminalInfo
    int(__cdecl* behaviorId)(u32) = nullptr;                      // pub::AI::get_behavior_id (server side)
    void*(__cdecl* serverFind)(u32) = nullptr;                    // kServerFindSig
    void*(__cdecl* behaviorOf)(void*) = nullptr;                  // GetBehaviorManager(IObjRW*) (Common.dll)
    void*(__cdecl* findObj)(const u32&, u32) = nullptr;           // CObject::Find (adds a reference)
    u32(__fastcall* releaseObj)(void*, void*) = nullptr;          // CObject::Release
    void*(__fastcall* eqBehavior)(void*, void*) = nullptr;        // CEqObj::get_behavior_interface
    bool(__fastcall* isJumping)(void*, void*) = nullptr;          // CShip::is_jumping
    int(__fastcall* followerCount)(void*, void*) = nullptr;       // CShip::get_formation_follower_count
};
const Fns& F()
{
    static Fns f;
    HMODULE s = GetModuleHandleA("server.dll"), c = GetModuleHandleA("common.dll");
    if (s && c && (f.server != s || f.common != c))
    {
        f = Fns{};
        f.server = s, f.common = c;
        Get(f.terminalInfo, s, "?GetTerminalInfo@SpaceObj@pub@@YAHABIHAAUTerminalInfo@12@@Z");
        Get(f.behaviorId, s, "?get_behavior_id@AI@pub@@YAHI@Z");
        Get(f.behaviorOf, c, "?GetBehaviorManager@@YAPAVIBehaviorManager@@PAUIObjRW@@@Z");
        Get(f.findObj, c, "?Find@CObject@@SAPAU1@ABIW4Class@1@@Z");
        Get(f.releaseObj, c, "?Release@CObject@@QAEIXZ");
        Get(f.eqBehavior, c, "?get_behavior_interface@CEqObj@@QAEPAVIBehaviorManager@@XZ");
        Get(f.isJumping, c, "?is_jumping@CShip@@QBE_NXZ");
        Get(f.followerCount, c, "?get_formation_follower_count@CShip@@QAEHXZ");
        f.serverFind = reinterpret_cast<void*(__cdecl*)(u32)>(hk::FindInModule("server.dll", kServerFindSig, 0));
        if (!f.serverFind)
            Log("dockq: Server.dll's object lookup not found: the server-side dock state is not read");
    }
    return f;
}

struct TermInfo
{
    char name[0x20];
    u32 value;
};
int CallTerminal(int(__cdecl* fn)(const u32&, int, void*), u32 target, int i, TermInfo* t)
{
    __try
    {
        return fn(target, i, t);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -999;
    }
}

// the ship's behaviour managers: the server's (Server.dll lookup -> GetBehaviorManager) and the client's copy
// (CObject::Find -> CEqObj::get_behavior_interface); null when not found
void* ServerManager(const Fns& f, u32 id)
{
    if (!f.serverFind || !f.behaviorOf || !id)
        return nullptr;
    __try
    {
        void* o = f.serverFind(id);
        return o ? f.behaviorOf(o) : nullptr;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return nullptr;
    }
}
void* ServerObject(const Fns& f, u32 id)
{
    if (!f.serverFind || !id)
        return nullptr;
    __try
    {
        return f.serverFind(id);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return nullptr;
    }
}
int ServerBehaviorId(const Fns& f, u32 id)
{
    if (!f.behaviorId || !id)
        return -2;
    __try
    {
        return f.behaviorId(id);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -3;
    }
}
// client copy: its manager (or null) and is_jumping (-1 unknown), the reference released
void ClientShip(const Fns& f, u32 id, ai::DockPathRead& dp, bool& dockRead, int& jumping, void** objOut = nullptr,
                void** mgrOut = nullptr)
{
    dockRead = false, jumping = -1;
    if (objOut)
        *objOut = nullptr;
    if (mgrOut)
        *mgrOut = nullptr;
    if (!f.findObj || !f.releaseObj || !id)
        return;
    void* o = nullptr;
    void* m = nullptr;
    __try
    {
        o = f.findObj(id, 0x503);
        if (o && f.eqBehavior)
            m = f.eqBehavior(o, nullptr);
        if (o && f.isJumping)
            jumping = f.isJumping(o, nullptr) ? 1 : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        m = nullptr;
    }
    dockRead = m && ai::DockPathRawAt(m, dp);
    if (objOut)
        *objOut = o;
    if (mgrOut)
        *mgrOut = m;
    if (o)
    {
        __try
        {
            f.releaseObj(o, nullptr);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
        }
    }
}

// The holder's server object (IObjRW, IObjInspectImpl's class checked): its formation leader's id (0 none) and its
// "hpmount" hardpoint in the world (the point EqObj::process_dock_queue tests). SEH-guarded, trivially destructible
// locals only (CONTRIBUTING "Code pitfalls").
struct ObjReads
{
    bool formationOk = false, hpOk = false;
    u32 leader = 0;
    float hp[3] = {};
};
void CallObjReads(void* o, dll::ObjGetObjFn getLeader, dll::ObjHardpointFn hardpoint, ObjReads& r)
{
    __try
    {
        void* leader = nullptr;
        if (getLeader)
        {
            getLeader(o, &leader);
            const auto getId = leader ? dll::ObjGetId.get<dll::ObjGetIdFn>(leader) : nullptr;
            r.leader = getId ? getId(leader) : 0;
            r.formationOk = !leader || getId;
        }
        float rot[16] = {};
        r.hpOk = hardpoint && hardpoint(o, "hpmount", r.hp, rot) == 0; // (the name process_dock_queue looks up)
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        r.formationOk = r.hpOk = false;
    }
}
// The server's object by id as an IObjInspect: Server.dll's GameObject derives from IObjInspectImpl with its own vtable
// in Server.dll (Freelancer-Decomp include\server_gameobject.h 255: the IObjInspect slots first, in their order), so the
// object is taken when its vtable lies in Server.dll's image (the exported class test refused every one: run q1, 29 Nov
// 2026, "obj-unread" for each holder); null otherwise.
void* ServerIObj(const Fns& f, u32 id)
{
    void* o = ServerObject(f, id);
    u32 ts = 0, soi = 0, vt = 0;
    const uintptr_t base = reinterpret_cast<uintptr_t>(f.server);
    if (!o || !f.server || !PeInfo(f.server, ts, soi) || !safemem::Read(reinterpret_cast<uintptr_t>(o), &vt, 4))
        return nullptr;
    return vt >= base && vt < base + soi ? o : nullptr;
}
bool ReadObj(const Fns& f, u32 id, ObjReads& r)
{
    r = ObjReads{};
    void* o = ServerIObj(f, id);
    if (!o)
        return false;
    CallObjReads(o, dll::ObjGetFormationLeader.get<dll::ObjGetObjFn>(o), dll::ObjGetHardpoint.get<dll::ObjHardpointFn>(o), r);
    return true;
}
int CallFollowers(int(__fastcall* fn)(void*, void*), void* ship)
{
    __try
    {
        return fn(ship, nullptr);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
}
// its CShip's flight model and its formation's follower count (-1 unread) (CObject::Find, the reference released)
bool ModelOf(const Fns& f, u32 id, flight::Model& m, int& followers)
{
    m = flight::Model{};
    followers = -1;
    if (!f.findObj || !f.releaseObj || !id)
        return false;
    void* o = nullptr;
    __try
    {
        o = f.findObj(id, 0x503);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        o = nullptr;
    }
    const bool ok = o && flight::ReadModelOf(o, m); // (its CShip class checked there)
    if (ok && f.followerCount)
        followers = CallFollowers(f.followerCount, o);
    if (o)
    {
        __try
        {
            f.releaseObj(o, nullptr);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
        }
    }
    return ok;
}

// ---- the formation memory (dockqueue.h FormationMemory): one per process, reset by its own load test ----
FormationMemory g_mem;
u32 g_loads = 0;

// a new docking entry's ship: 1 a follower (its leader read and another ship) or a leader with followers, 0 neither,
// -1 unread (its server object, its formation leader's read, its CShip's follower count)
int FormationRead(u32 ship, void*)
{
    const Fns& f = F();
    ObjReads o;
    if (!ReadObj(f, ship, o) || !o.formationOk)
        return -1;
    if (o.leader && o.leader != ship)
        return 1;
    flight::Model m;
    int followers = -1;
    ModelOf(f, ship, m, followers);
    return followers < 0 ? -1 : followers > 0 ? 1 : 0;
}

std::string EntryText(const Entry& e, double clock)
{
    char b[160];
    sprintf_s(b, "ship=%u target=%u system=%u index=%d age=%.2f%s%s", e.ship, e.target, e.system, e.index,
              clock - e.time, e.inside ? " inside" : "", e.never ? " never" : "");
    return b;
}

std::string DockText(const ai::DockPathRead& d)
{
    char b[160];
    sprintf_s(b, "state=%d flags=0x%X dest=%.0f,%.0f,%.0f radius=%.1f", d.state, d.flags, d.dest[0], d.dest[1],
              d.dest[2], d.radius);
    return b;
}

std::string ShipLine(u32 id)
{
    const Fns& f = F();
    std::ostringstream o;
    o << "ship " << id << ": server ";
    void* sm = ServerManager(f, id);
    ai::DockPathRead d;
    ai::DockMode md; // (the Flee's fields; the dock object unchecked here: printed beside the entry's target)
    o << "obj=" << std::hex << reinterpret_cast<uintptr_t>(ServerObject(f, id)) << std::dec << " ";
    if (!f.serverFind)
        o << "lookup-missing";
    else if (!sm)
        o << "no-object-or-manager";
    else if (ai::DockPathRawAt(sm, d, md, 0))
        o << "mgr=" << std::hex << reinterpret_cast<uintptr_t>(sm) << std::dec << " dock " << DockText(d);
    else
        o << "mgr=" << std::hex << reinterpret_cast<uintptr_t>(sm) << std::dec << " no-dock";
    o << " behavior_id=" << ServerBehaviorId(f, id) << " mode=" << md.index << " flee run=" << md.fleeRunning
      << " type=" << md.fleeType << " form=" << md.fleeFormation << " bound=" << (md.fleeBound ? 1 : 0)
      << " dockobj=" << md.dockObject << " via=" << (md.viaFlee ? 1 : 0) << " | client ";
    ai::DockPathRead c;
    bool cr = false;
    int jump = -1;
    void *co = nullptr, *cm = nullptr;
    ClientShip(f, id, c, cr, jump, &co, &cm);
    // (the addresses only to compare the two sides: the same manager = one object; the reference is released)
    o << "obj=" << std::hex << reinterpret_cast<uintptr_t>(co) << " mgr=" << reinterpret_cast<uintptr_t>(cm) << std::dec
      << " " << (cr ? "dock " + DockText(c) : std::string("no-dock")) << " jumping=" << jump;
    float p[3] = {};
    const bool posOk = space::ObjectPos(id, p);
    if (posOk)
    {
        char b[64];
        sprintf_s(b, " pos=%.0f,%.0f,%.0f", p[0], p[1], p[2]);
        o << b;
    }
    else
        o << " pos=?";
    ObjReads r;
    if (!ReadObj(f, id, r))
        o << " | obj-unread";
    else
    {
        char b[160];
        sprintf_s(b, " | leader=%s%u hpmount=%s%.1f,%.1f,%.1f (%.1f m from the centre)", r.formationOk ? "" : "?", r.leader,
                  r.hpOk ? "" : "?", r.hp[0], r.hp[1], r.hp[2],
                  posOk && r.hpOk ? std::sqrt((r.hp[0] - p[0]) * (r.hp[0] - p[0]) + (r.hp[1] - p[1]) * (r.hp[1] - p[1]) +
                                              (r.hp[2] - p[2]) * (r.hp[2] - p[2]))
                                  : -1.0f);
        o << b;
    }
    return o.str();
}

// the classes the player's ship is taken to have (open: the player's mission_property set is not read; every
// player-flyable ship of the 1.1 shiparch.ini has can_use_berths, and gates / holes take any ship)
const u32 kPlayerClasses = kBerths;

// ---- the watch ----
bool g_watch = false;
u32 g_watchLines = 0;
const u32 kWatchCap = 30000;
struct Snap
{
    char list; // 'w' / 'd'
    Entry e;
};
std::vector<Snap> g_last;
bool g_lastOk = true;
std::string g_lastWhy;
struct Held
{
    u32 ship = 0;
    int serverState = -99, clientJump = -1;
    bool gone = false;
    int mode = -99;     // its behaviour's index last logged
    double shipAt = -1; // its ship line last logged (each second)
    double goneAt = -1; // its entry seen gone (the prints at +0, +0.5, +2 s: `after` of them made)
    int after = 0;
};
std::vector<Held> g_held;

bool Same(const Entry& a, const Entry& b)
{
    return a.ship == b.ship && a.target == b.target && a.system == b.system && a.index == b.index &&
           a.inside == b.inside && a.never == b.never && a.time == b.time;
}

void WLog(const char* fmt, ...)
{
    if (g_watchLines >= kWatchCap)
        return;
    if (++g_watchLines == kWatchCap)
    {
        Log("dockq watch: the line cap (%u) reached: off", kWatchCap);
        g_watch = false;
        return;
    }
    char b[600];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    Log("%s", b);
}
} // namespace

Lists Read()
{
    Lists l;
    const char* why = Resolve();
    if (!why)
        why = raw::Walk(g_res.l, GameRead, nullptr, l);
    l.ok = !why;
    if (why)
        l.reason = why;
    return l;
}

void ReadHolder(const Entry& e, Holder& h)
{
    h = Holder{};
    h.e = e;
    const Fns& f = F();
    arrival::In& in = h.in;
    in.now = perf::Now(), in.target = e.target, in.dock = true;
    space::ShipMotion mo;
    in.meOk = space::ShipMotionOf(e.ship, mo) && mo.ok;
    if (in.meOk)
        for (int k = 0; k < 3; ++k)
            in.me[k] = mo.pos[k], in.vel[k] = mo.vel[k], in.back[k] = -mo.fwd[k];
    in.modelOk = in.meOk && ModelOf(f, e.ship, in.m, h.followers);
    // its dock state: its DockBehavior's, under Dock or a dock-type Flee bound to its entry's target (ai::DockMode)
    ai::DockPathRead dp;
    ai::DockMode mode;
    void* sm = ServerManager(f, e.ship);
    in.read = sm && ai::DockPathRawAt(sm, dp, mode, e.target) && ai::JudgeDockPath(dp);
    // its behaviour on every refresh (a quit: Released): the index, the read through a Flee, its object gone
    h.behavior = sm ? mode.index : -1, h.viaFlee = in.read && mode.viaFlee;
    h.gone = f.serverFind && !ServerObject(f, e.ship);
    if (in.read)
    {
        arrival::Dock& d = in.dp;
        d.state = dp.state, d.flags = dp.flags, d.lane = dp.lane, d.bay = dp.bay, d.points = dp.points, d.spline = dp.spline;
        d.radius = dp.radius, d.cap = dp.cap;
        memcpy(d.dest, dp.dest, sizeof(d.dest)), memcpy(d.facing, dp.facing, sizeof(d.facing));
        memcpy(d.intercept, dp.intercept, sizeof(d.intercept)), memcpy(d.saved, dp.saved, sizeof(d.saved));
        memcpy(d.sp, dp.sp, sizeof(d.sp));
    }
    // the bay it was granted (its entry's index: the port and the bays the calculator reads for a berth)
    in.portOk = true, in.port = e.target, in.portIndex = e.index;
    for (const space::DockBay& b : space::DockBaysOf(ServerIObj(f, e.target)))
    {
        arrival::Bay y;
        y.index = b.index, y.type = b.type, y.radius = b.radius;
        memcpy(y.mount, b.mount, sizeof(y.mount)), memcpy(y.p1, b.p1, sizeof(y.p1)), memcpy(y.p2, b.p2, sizeof(y.p2));
        in.bays.push_back(y);
    }
    ObjReads o;
    if (ReadObj(f, e.ship, o))
    {
        h.formationOk = o.formationOk, h.follower = o.leader && o.leader != e.ship;
        h.hpOk = o.hpOk;
        memcpy(h.hp, o.hp, sizeof(h.hp));
    }
}

void ReadAvoidance(u32 ship, int& active, u32& contact)
{
    active = -1, contact = 0;
    const uintptr_t m = reinterpret_cast<uintptr_t>(ServerManager(F(), ship));
    u32 pf = 0, owner = 0, id = 0;
    u8 on = 0;
    if (!m || !safemem::Read(m + 0xC, &pf, 4) || pf < 0x10000)
        return;
    const uintptr_t oa = static_cast<uintptr_t>(pf) + 0x268;
    if (!safemem::Read(oa, &owner, 4) || owner != m || !safemem::Read(oa + 0x2D4, &on, 1) ||
        !safemem::Read(oa + 0x2F0, &id, 4))
        return;
    active = on, contact = id;
}

void Observe(u32 loads)
{
    g_loads = loads;
    if (!GetModuleHandleA("content.dll")) // (a multiplayer client, the menus before a game: nothing to watch)
    {
        g_mem.Reset();
        return;
    }
    g_mem.Look(Read(), perf::Now(), loads, FormationRead, nullptr);
}

void Observe() { Observe(g_loads); }

char Remembered(const Entry& e) { return g_mem.Of(e); }

void RememberFormation(const Entry& e) { g_mem.Mark(e); }

std::vector<Terminal> Terminals(u32 target)
{
    std::vector<Terminal> out;
    const Fns& f = F();
    if (!f.terminalInfo || !target)
        return out;
    for (int i = 0; i < 64; ++i)
    {
        TermInfo t = {};
        if (CallTerminal(f.terminalInfo, target, i, &t) != 0)
            break;
        out.push_back(Terminal{i, t.value});
    }
    return out;
}

void Watch()
{
    if (!g_watch)
        return;
    static u32 frame = 0;
    ++frame;
    const Lists l = Read();
    const double now = perf::Now();
    if (!l.ok)
    {
        if (g_lastOk || l.reason != g_lastWhy)
            WLog("dockq watch f=%u t=%.3f: unread - %s", frame, now, l.reason.c_str());
        g_lastOk = false, g_lastWhy = l.reason;
        g_last.clear();
        return;
    }
    g_lastOk = true;
    std::vector<Snap> cur;
    for (const Entry& e : l.waiting)
        cur.push_back(Snap{'w', e});
    for (const Entry& e : l.docking)
        cur.push_back(Snap{'d', e});
    const auto has = [](const std::vector<Snap>& v, const Snap& s) {
        for (const Snap& x : v)
            if (x.list == s.list && Same(x.e, s.e))
                return true;
        return false;
    };
    const u32 me = space::PlayerShipId();
    for (const Snap& s : g_last)
        if (!has(cur, s))
            WLog("dockq watch f=%u t=%.3f clock=%.3f: - %s %s%s", frame, now, l.clock, s.list == 'w' ? "waiting" : "docking",
                 EntryText(s.e, l.clock).c_str(), s.e.ship == me ? " (us)" : "");
    for (const Snap& s : cur)
        if (!has(g_last, s))
            WLog("dockq watch f=%u t=%.3f clock=%.3f: + %s %s%s", frame, now, l.clock, s.list == 'w' ? "waiting" : "docking",
                 EntryText(s.e, l.clock).c_str(), s.e.ship == me ? " (us)" : "");
    g_last = cur;
    // the holders of our target while we wait or fly in: their distance to their bay, server dock state, jump flag
    u32 target = 0;
    for (const Snap& s : cur)
        if (s.e.ship == me)
            target = s.e.target;
    if (!target)
    {
        g_held.clear();
        return;
    }
    const bool targeted = fl::TargetId() == target;
    const std::vector<space::DockBay> bays = targeted ? space::TargetDockBays() : std::vector<space::DockBay>{};
    const Fns& f = F();
    for (const Entry& e : l.docking)
    {
        if (e.target != target || e.ship == me)
            continue;
        Held* h = nullptr;
        for (Held& x : g_held)
            if (x.ship == e.ship)
                h = &x;
        if (!h)
        {
            g_held.push_back(Held{e.ship});
            h = &g_held.back();
            WLog("dockq watch f=%u t=%.3f clock=%.3f: holder %s", frame, now, l.clock, ShipLine(e.ship).c_str());
        }
        float p[3] = {};
        const bool posOk = space::ObjectPos(e.ship, p);
        float dm = -1, rad = 0, hm = -1; // the centre's and the hpmount's distance from the mount
        ObjReads ob;
        const bool hpOk = ReadObj(f, e.ship, ob) && ob.hpOk;
        for (const space::DockBay& b : bays)
            if (b.index == e.index)
            {
                dm = std::sqrt((p[0] - b.mount[0]) * (p[0] - b.mount[0]) + (p[1] - b.mount[1]) * (p[1] - b.mount[1]) +
                               (p[2] - b.mount[2]) * (p[2] - b.mount[2]));
                if (hpOk)
                    hm = std::sqrt((ob.hp[0] - b.mount[0]) * (ob.hp[0] - b.mount[0]) +
                                   (ob.hp[1] - b.mount[1]) * (ob.hp[1] - b.mount[1]) +
                                   (ob.hp[2] - b.mount[2]) * (ob.hp[2] - b.mount[2]));
                rad = b.radius;
            }
        ai::DockPathRead d;
        ai::DockMode md;
        void* sm = ServerManager(f, e.ship);
        const int st = sm && ai::DockPathRawAt(sm, d, md, e.target) ? d.state : -1;
        ai::DockPathRead c;
        bool cr = false;
        int jump = -1;
        ClientShip(f, e.ship, c, cr, jump);
        if (!posOk && !h->gone)
            WLog("dockq watch f=%u t=%.3f clock=%.3f: holder %u position unread (gone?)", frame, now, l.clock, e.ship);
        h->gone = !posOk;
        // its behaviour on every frame (a quit: dockq.h Released), the whole ship line each second (the Flee's fields)
        if (md.index != h->mode)
            WLog("dockq watch f=%u t=%.3f clock=%.3f: holder %u behaviour %d -> %d (flee run %d type %d form %d bound %d "
                 "dockobj %u target %u via %d)",
                 frame, now, l.clock, e.ship, h->mode, md.index, md.fleeRunning, md.fleeType, md.fleeFormation,
                 md.fleeBound ? 1 : 0, md.dockObject, e.target, md.viaFlee ? 1 : 0);
        h->mode = md.index;
        if (h->shipAt < 0 || now - h->shipAt >= 1.0)
        {
            h->shipAt = now;
            WLog("dockq watch f=%u t=%.3f clock=%.3f: holder each 1 s (entry target %u) %s", frame, now, l.clock, e.target,
                 ShipLine(e.ship).c_str());
        }
        if (st != h->serverState || jump != h->clientJump)
            WLog("dockq watch f=%u t=%.3f clock=%.3f: holder %u server state %d -> %d, client jumping %d -> %d", frame, now,
                 l.clock, e.ship, h->serverState, st, h->clientJump, jump);
        h->serverState = st, h->clientJump = jump;
        WLog("dockq watch f=%u t=%.3f clock=%.3f: holder %u index %d mount %.1f m (sphere %.1f) pos %.0f,%.0f,%.0f "
             "hpmount %.1f m",
             frame, now, l.clock, e.ship, e.index, dm, rad, p[0], p[1], p[2], hm);
    }
    // a holder whose entry has gone: its jump flag and position for a while (the jump start against the release)
    for (Held& h : g_held)
    {
        bool still = false;
        for (const Entry& e : l.docking)
            still = still || e.ship == h.ship;
        if (still)
            continue;
        // the ship at the frame its entry went (a release, a quit: switch, restart, destroyed), then +0.5 s and +2 s
        if (h.goneAt < 0)
            h.goneAt = now, h.after = 0;
        static const double kAfter[3] = {0, 0.5, 2.0};
        if (h.after < 3 && now - h.goneAt >= kAfter[h.after])
        {
            WLog("dockq watch f=%u t=%.3f clock=%.3f: entry gone +%.1f s: %s", frame, now, l.clock, kAfter[h.after],
                 ShipLine(h.ship).c_str());
            ++h.after;
        }
        float p[3] = {};
        const bool posOk = space::ObjectPos(h.ship, p);
        ai::DockPathRead c;
        bool cr = false;
        int jump = -1;
        ClientShip(f, h.ship, c, cr, jump);
        if (jump != h.clientJump || posOk == h.gone)
            WLog("dockq watch f=%u t=%.3f clock=%.3f: released %u client jumping %d -> %d, position %s", frame, now, l.clock,
                 h.ship, h.clientJump, jump, posOk ? "read" : "unread");
        h.clientJump = jump, h.gone = !posOk;
    }
}

bool Command(const std::string& cmd, const std::string& rest, std::string* reply)
{
    if (cmd != "dockq")
        return false;
    std::istringstream in(rest);
    std::string sub, arg;
    in >> sub >> arg;
    if (sub == "watch")
    {
        g_watch = arg != "off";
        g_watchLines = 0;
        g_last.clear(), g_held.clear();
        *reply = g_watch ? "dockq watch on (the module log)" : "dockq watch off";
        return true;
    }
    if (sub == "ship")
    {
        *reply = ShipLine(static_cast<u32>(strtoul(arg.c_str(), nullptr, 0)));
        return true;
    }
    if (!sub.empty() && sub != "raw")
    {
        *reply = "usage: dockq [raw] | dockq ship <id> | dockq watch on|off";
        return true;
    }
    const Lists l = Read();
    std::ostringstream o;
    if (!l.ok)
    {
        *reply = "dockq: none - " + l.reason;
        return true;
    }
    char b[200];
    sprintf_s(b, "dockq: clock=%.3f kick=%.1f waiting=%u docking=%u", l.clock, l.kick,
              static_cast<u32>(l.waiting.size()), static_cast<u32>(l.docking.size()));
    o << b;
    if (sub == "raw")
    {
        const raw::Layout& y = g_res.l;
        sprintf_s(b, " | content=%08X stamp=%08X wait=0x%X dock=0x%X clock=0x%X ship+0x%X inside+0x%X time+0x%X never+0x%X",
                  static_cast<u32>(y.image), g_res.ts, static_cast<u32>(y.waitHeadAt - y.image),
                  static_cast<u32>(y.dockHeadAt - y.image), static_cast<u32>(y.clockAt - y.image), y.shipOff, y.insideOff,
                  y.timeOff, y.neverOff);
        o << b;
    }
    const u32 me = space::PlayerShipId();
    for (const Entry& e : l.waiting)
        o << "\n  waiting " << EntryText(e, l.clock) << (e.ship == me ? " (us)" : "");
    for (const Entry& e : l.docking) // (seen: the formation memory's verdict, FormationMemory; arch: its shiparch id)
    {
        space::ShipMotion mo;
        const u32 arch = e.ship != me && space::ShipMotionOf(e.ship, mo) ? mo.arch : 0;
        char a[24];
        sprintf_s(a, " arch=0x%08X", arch);
        o << "\n  docking " << EntryText(e, l.clock) << " seen=" << g_mem.Of(e) << (e.ship == me ? " (us)" : a);
    }
    Queue q;
    u32 target = 0;
    for (const Entry& e : l.waiting)
        if (e.ship == me)
            target = e.target;
    const std::vector<Terminal> terms = Terminals(target);
    const char* why = Holders(l, me, terms, kPlayerClasses, q);
    o << "\n  us: ";
    if (why)
        o << why;
    else
    {
        o << "queued ahead=" << q.ahead << " target=" << q.mine.target << " terminals=";
        for (const Terminal& t : terms)
            o << t.index << ":" << t.type << " ";
        o << "fit=";
        for (int i : q.fit)
            o << i << " ";
        o << "(classes: berths, assumed) holders=" << q.holders.size() << " others=" << q.others.size();
        for (const Entry& e : q.holders)
            o << "\n  holder " << EntryText(e, l.clock) << " | " << ShipLine(e.ship);
    }
    *reply = o.str();
    return true;
}
} // namespace dockq
