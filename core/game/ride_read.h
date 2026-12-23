// FLvibed - how a ship travels, by the game's own state: riding a trade lane (which moves the ship by position: its velocity reads about 1 m/s
// from 0 to 2500, docs\game\flight.md) and the cruise engine's charge. Header only, so the host (the chase camera) reads it without the logic's
// hudinfo.cpp, whose Lane and CruiseDisrupted serve HUD 2 with more than this.
#pragma once
#include "game/lane_law.h"
#include "hook.h"
#include "world_objects.h"

namespace rideread
{
struct Ride
{
    bool ok = false; // false: not read (an export missing, a fault): nothing below is known, so a caller takes nothing from the ship's speed either
    bool lane = false;
    float laneSpeed = 0; // m/s, 0 outside a lane
    u32 ring = 0;        // the ring last passed
    float charge = 0;    // 0..1 while the cruise engine charges; 0 once it runs, is let go or cut off
    bool cruise = false; // it runs: engaged and charged
    float chargeTime = 0; // s its charge takes, the engine's own (CEEngine::GetCruiseChargeTime); 0: not read
    bool cut = false;    // a disruption has its hand on it: the charge's clock counts up from minus the disruption's time (docs\game\flight.md)
    bool off = false;    // the engine is switched off (engine kill)
    bool burner = false; // the thruster runs
};
// A jump, from the ship object itself (Freelancer.exe's; its stages: docs\game\flight.md "A jump's stages").
struct Jump
{
    int state = 0;       // 0 none, 1 gathered before the gate (a hole has none), 2 the tunnel, 3 the same in the new system, 4 coming out, 5 out
    float part = 0;      // 0..1 of that state's time where it has one; in the tunnel (2) -1 when its time was not read
    bool hole = false;
    float rim = 0, behind = 0; // in the tunnel: the radius of its open back and how far that stands behind the ship (m); rim 0: not known
};
// The tunnel (Freelancer.exe's FGateTunnel, by its draw 0x4FFAB0 and 0x4FFE50): drawn along its path from .01 of it behind the ship, from its start
// at first, so the back opens right behind a ship that has just gone in. The narrower of its two layers is the one seen through.
inline void TunnelOf(const u8* t, Jump& j)
{
    constexpr int kLayers = 0x08, kFactor = 0x0C + 0x1C, kLayerSize = 0x34, kPoints = 0x78, kLength = 0x84, kFar = 0x90, kRadius = 0x140, kPhase = 0x270;
    const auto real = [t](int at) { return *reinterpret_cast<const float*>(t + at); };
    const auto whole = [t](int at) { return *reinterpret_cast<const int*>(t + at); };
    const float at = real(kPhase), back = std::max(at - 0.01f, 0.0f), front = std::min(at + 0.1f, 1.0f);
    const int points = whole(kPoints), layers = whole(kLayers);
    const float* const curve = *reinterpret_cast<const float* const*>(t + kRadius + 0x14); // a spline's cubics, four numbers each (0x501810)
    const int parts = (whole(kRadius + 0x18) - whole(kRadius + 0x14)) / 16;
    if (!(at >= 0 && at <= 1 && front > back) || points < 2 || layers < 1 || layers > 2 || !curve || parts < 1 || parts > 1024)
        return;
    const int part = std::min(static_cast<int>(back * parts), parts - 1);
    const float u = back * parts - part, *c = curve + 4 * part;
    float factor = real(kFactor);
    if (layers == 2)
        factor = std::min(factor, real(kFactor + kLayerSize));
    const float radius = (((u * c[3] + c[2]) * u + c[1]) * u + c[0]) * factor * (1 + (real(kFar) - 1) * (at - back) / (front - back));
    const float behind = (at - back) * real(kLength) * (points - 1) / points;
    if (radius > 0 && std::isfinite(radius) && behind >= 0 && std::isfinite(behind))
        j.rim = radius, j.behind = behind;
}
constexpr int kJumpEffect = 0x188; // the ship object's FJumpShipEffect
inline Jump JumpOf(const u8* object)
{
    constexpr int kTunnel = 0x24; // the effect's tunnel; none: its name is not in the data
    // the object's; its effect's jump_out_time (0 for a hole), jump_out_tunnel_time, jump_in_time (0x545050) and clock
    constexpr int kState = 0x158, kGather = 0x04, kTunnelTime = 0x08, kOut = 0x10, kClock = 0x70;
    Jump j;
    __try
    {
        const int state = *reinterpret_cast<const int*>(object + kState);
        const u8* effect = *reinterpret_cast<const u8* const*>(object + kJumpEffect);
        if (state < 1 || state > 5 || !effect)
            return j;
        const float gather = *reinterpret_cast<const float*>(effect + kGather), clock = *reinterpret_cast<const float*>(effect + kClock);
        j.state = state, j.hole = !(gather > 0);
        const float whole = state == 1 ? gather : state == 2 ? *reinterpret_cast<const float*>(effect + kTunnelTime) : state == 4 ? *reinterpret_cast<const float*>(effect + kOut) : 0.0f;
        j.part = whole > 0 && clock >= 0 && std::isfinite(whole) ? std::min(clock / whole, 1.0f) : state == 2 ? -1.0f : 0.0f;
        const u8* tunnel = *reinterpret_cast<const u8* const*>(effect + kTunnel);
        if (tunnel && (state == 2 || state == 3))
            TunnelOf(tunnel, j);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return Jump();
    }
    return j;
}
struct Calls
{
    bool(__thiscall* usingLane)(const void*);
    float(__thiscall* laneSpeed)(void*);
    u32(__thiscall* exitRing)(void*);
    void*(__thiscall* firstEquip)(void*, u32);
    bool(__thiscall* engaged)(const void*);
    float(__thiscall* elapsed)(const void*);
    float(__thiscall* whole)(const void*);
    // (missing, only what it tells is)
    bool(__thiscall* active)(const void*);
    bool(__thiscall* thrusting)(const void*);
    u8*(__thiscall* manager)(void*);
    float(__thiscall* health)(const void*);
    bool ok() const { return usingLane && laneSpeed && exitRing && firstEquip && engaged && elapsed && whole; }
};
inline const Calls& Common()
{
    static const Calls calls = [] {
        Calls c = {};
        const HMODULE m = GetModuleHandleA("common.dll");
        const auto get = [m](auto& fn, const char* name) { fn = m ? reinterpret_cast<std::decay_t<decltype(fn)>>(GetProcAddress(m, name)) : nullptr; };
        get(c.usingLane, "?is_using_tradelane@CShip@@QBE_NXZ");
        get(c.laneSpeed, "?get_tradelane_speed@CShip@@QAEMXZ");
        get(c.exitRing, "?get_tradelane_exit_ring@CShip@@QAEIXZ");
        get(c.firstEquip, "?FindFirst@CEquipManager@@QAEPAVCEquip@@I@Z");
        get(c.engaged, "?IsCruiseEngaged@CEEngine@@QBE_NXZ");
        get(c.elapsed, "?GetCruiseChargeTimeElapsed@CEEngine@@QBEMXZ");
        get(c.whole, "?GetCruiseChargeTime@CEEngine@@QBEMXZ");
        get(c.active, "?IsActive@CEquip@@UBE_NXZ");
        get(c.thrusting, "?any_thrusters_on@CShip@@QBE_NXZ");
        get(c.manager, "?get_behavior_interface@CEqObj@@QAEPAVIBehaviorManager@@XZ");
        get(c.health, "?get_relative_health@CSimple@@QBEMXZ");
        return c;
    }();
    return calls;
}

inline void Read(const Calls& c, void* ship, Ride& r)
{
    constexpr u32 kEngine = 1u << 17; // EquipmentClass (FLSDK)
    __try
    {
        if (c.usingLane(ship))
        {
            const float v = c.laneSpeed(ship);
            r.lane = true, r.laneSpeed = std::isfinite(v) && v > 0 ? v : 0.0f, r.ring = c.exitRing(ship);
        }
        r.ok = true, r.burner = c.thrusting && c.thrusting(ship);
        void* e = c.firstEquip(static_cast<u8*>(ship) + space::kEqObjEquipManager, kEngine);
        if (!e || (!hk::IsExportedClass(e, "common.dll", "??_7CEEngine@@6BCInternalEquip@@@") &&
                   !hk::IsExportedClass(e, "common.dll", "??_7CEEngine@@6BCPhysControllerEquip@@@")))
            return;
        const float at = c.engaged(e) ? c.elapsed(e) : 0.0f, all = c.whole(e);
        r.charge = at > 0 && at < all ? at / all : 0.0f, r.cruise = at > 0 && at >= all, r.chargeTime = std::isfinite(all) && all > 0 ? all : 0.0f;
        r.cut = c.elapsed(e) < 0, r.off = c.active && !c.active(e);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        r = Ride();
    }
}
inline Ride Of(void* ship) // a CShip, its class checked by the caller
{
    Ride r;
    const Calls& c = Common();
    if (ship && c.ok())
        Read(c, ship, r);
    return r;
}

// The way into a jump: the docking behaviour's own (its fields: game\ai.cpp, the dock maneuver's path). It flies the ship at the mount of the gate or hole, and
// the jump takes the ship at the dock's radius from there: a gate's 225 m (the gathering begins), a hole's 150 (the tunnel), traced in a world, 20 Dec 2026.
struct Way
{
    bool gate = false;
    float left = -1; // m until it is taken; under 0: no such way
};
inline Way WayOf(void* ship, const float pos[3]) // a CShip, its class checked by the caller
{
    constexpr int kIndex = 0xC0, kDock = 0x190, kRunsDock = 7, kState = 0x320, kKind = 0x32C, kMount = 0x3FC, kRadius = 0x408;
    constexpr int kOnTheWay = 6, kAtIt = 9;         // 6 to its line, 8 along it, 9 in (before that the mount is an older one's)
    constexpr u32 kGateKind = 0x40, kHoleKind = 0x800; // the target's type bits; a trade lane's ring 0x80
    Way w;
    const Calls& c = Common();
    if (!ship || !c.manager)
        return w;
    __try
    {
        const u8* m = c.manager(ship);
        const u8* d = m && *reinterpret_cast<const int*>(m + kIndex) == kRunsDock ? *reinterpret_cast<const u8* const*>(m + kDock) : nullptr;
        if (!d)
            return w;
        const int state = *reinterpret_cast<const int*>(d + kState);
        const u32 kind = *reinterpret_cast<const u32*>(d + kKind);
        const float* mount = reinterpret_cast<const float*>(d + kMount);
        const float radius = *reinterpret_cast<const float*>(d + kRadius);
        if (state < kOnTheWay || state > kAtIt || (kind != kGateKind && kind != kHoleKind) || !(radius > 0 && radius < 5000))
            return w;
        const float away = std::hypot(mount[0] - pos[0], mount[1] - pos[1], mount[2] - pos[2]);
        if (std::isfinite(away))
            w.gate = kind == kGateKind, w.left = std::max(away - radius, 0.0f);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return Way();
    }
    return w;
}

// The ship's own top speeds (m/s) as its engine, its thruster and the game have them now: force over drag at full throttle (core\game\flight.h), the
// cruise constant, the lane's law. 0 = it has none, or it was not read.
struct Tops
{
    float reverse = 0, full = 0, burner = 0, cruise = 0, lane = 0;
};
typedef void(__thiscall* ForcesFn)(const void* ship, float throttle, int type, float* force, float* drag);
inline float TopOf(ForcesFn forces, const void* ship, float throttle, int type)
{
    float force = 0, drag = 0;
    forces(ship, throttle, type, &force, &drag);
    const float v = drag > 0 ? std::fabs(force) / drag : 0.0f;
    return std::isfinite(v) ? v : 0.0f;
}
inline void ReadTops(const Calls& c, ForcesFn forces, const float* cruise, void* ship, Tops& t)
{
    constexpr int kNormal = 1, kThruster = 2; // ThrustEquipType
    constexpr u32 kThrusterClass = 1u << 10;  // EquipmentClass
    __try
    {
        t.full = TopOf(forces, ship, 1, kNormal), t.reverse = TopOf(forces, ship, -1, kNormal);
        if (c.firstEquip(static_cast<u8*>(ship) + space::kEqObjEquipManager, kThrusterClass))
            t.burner = TopOf(forces, ship, 1, kThruster);
        if (cruise && std::isfinite(*cruise) && *cruise > 0)
            t.cruise = *cruise;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        t = Tops();
    }
}
inline Tops TopsOf(void* ship) // a CShip, its class checked by the caller
{
    static const HMODULE m = GetModuleHandleA("common.dll");
    static const ForcesFn forces =
        m ? reinterpret_cast<ForcesFn>(GetProcAddress(m, "?collect_force_components@CShip@@ABEXMW4ThrustEquipType@IObject@@AAM1@Z")) : nullptr;
    static const float* const cruise = m ? reinterpret_cast<const float*>(GetProcAddress(m, "?CRUISING_SPEED@EngineEquipConsts@@3MA")) : nullptr;
    Tops t;
    const Calls& c = Common();
    if (ship && forces && c.ok())
        ReadTops(c, forces, cruise, ship, t), t.lane = lanelaw::Read().speed;
    return t;
}
} // namespace rideread
