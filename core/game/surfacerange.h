// FLvibed - a target's range to its nearest surface and its closing speed, as the game's own target label measures it: the
// one rule every range on the flight HUD reads (HUD 2's card and lists, PX4's K1, list rows, bracket and edge arrow).
//
// The game's rule (Freelancer.exe, decompiled 2 Dec 2026, lane range1; verified in game 2 Dec 2026, HDE 0.7.1, instance 10,
// `hud2 range`, research\experience\runs\range1_20261202\probe2: the game's own record distance equals this centre-of-mass
// distance to 0.01 m for fighters, a transport, the Manhattan docking ring, Planet Manhattan, a station part and a lane ring;
// the three radius sources (this virtual, CSimple's export, the target's IObjInspect) agree for every kind; the centre of
// mass sits 0.4 m (fighters) to 42 m (a jump gate) off the object's origin):
//  - the distance: 0x4ED180 hands each target record's object to 0x4ECFD0, which stores |player position - its centre of mass|
//    in the record (+0x28, indicators.h Mark::distance): the player's IObjInspect get_position (vt slot 0) and the object's
//    IObjInspect vt+0x14, Common.dll IObjInspectImpl::get_center_of_mass (its CObject's virtual get_center_of_mass);
//  - the radius: 0x4EF030 (the label's draw) reads the object's cobject() (IObjInspect vt+0x150) and its virtual
//    get_physical_radius_r (CObject vt+0x64; CSimple's for ships, solars and loot) and hands both to 0x4EEF50;
//  - the label: 0x4EEF50 prints (int)distance - radius, never under 0 ("%d M", "%d.%d K" above 2000). A record with type bit
//    0x200 (FLHookSDK ObjectType WAYPOINT) is drawn with radius 0: its centre distance. A radius not over 0 reads as none.
// So "the nearest surface" is the object's physical sphere (planets, stations, docking rings, gates, lane rings, ships, loot
// alike), not its hull: what the game shows. The value here is not truncated (the K1 line and the trend want metres, the
// views round it): it reads up to 1 m above the vanilla label's whole metres (in game: 467.39 here, "466 M" there). The closing speed is the rate of that distance (rangerate::FromVelocity on the
// two objects' velocities: the physics' own, or for a ship riding a trade lane its positions' step on the game clock, since the
// lane moves it by position: rangerate::PositionVelocity, read in hudinfo); the trend is where the range stands in kTrendSec at
// that speed.
//
// Pure (no game): the reader is hudinfo::SurfaceRange (core\game\hudinfo.cpp); tests\unit\surfacerange_test.cpp. Part of
// HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): PX4's filler reads these values.
#pragma once

#include "game/rangerate.h"

#include <cmath>
#include <cstdint>
#include <vector>

namespace surfacerange
{
// The look ahead of the range's trend (hud2_presets.md 3.3: "a bar to where it will be in 3 s")
constexpr float kTrendSec = 3.0f;

// One object's range this frame.
struct Range
{
    uint32_t id = 0;
    bool ok = false;        // read this frame (the object and the player's ship found, the values finite)
    float surface = 0;      // m to its physical sphere, never under 0 (the game's label)
    float centre = 0;       // m to its centre of mass
    float radius = 0;       // its physical radius (m; 0 none)
    bool closingOk = false; // `closing` was read (both velocities)
    float closing = 0;      // m/s, + closing
};

// The game's label from a centre distance and a radius: the distance less the radius, never under 0; a radius that is not a
// positive number counts as none (the centre distance). False for a distance that is not a finite number of metres.
inline bool Surface(float centre, float radius, float& out)
{
    if (!std::isfinite(centre) || centre < 0)
        return false;
    const float r = std::isfinite(radius) && radius > 0 ? radius : 0.0f;
    out = centre > r ? centre - r : 0.0f;
    return true;
}

// One object's range from the two positions (the player's ship, the object's centre of mass), its radius and, when both
// were read (`velOk`), the two velocities (world m, m/s). Fails closed: `out.ok` false on a non-finite position.
inline Range From(uint32_t id, const float me[3], const float com[3], float radius, bool velOk, const float meVel[3],
                  const float vel[3])
{
    Range r;
    r.id = id;
    if (!rangerate::Finite3(me) || !rangerate::Finite3(com))
        return r;
    const float rel[3] = {com[0] - me[0], com[1] - me[1], com[2] - me[2]};
    r.centre = std::sqrt(rel[0] * rel[0] + rel[1] * rel[1] + rel[2] * rel[2]);
    r.radius = std::isfinite(radius) && radius > 0 ? radius : 0.0f;
    if (!Surface(r.centre, r.radius, r.surface))
        return r;
    r.ok = true;
    if (velOk)
    {
        const float rv[3] = {vel[0] - meVel[0], vel[1] - meVel[1], vel[2] - meVel[2]};
        r.closingOk = rangerate::FromVelocity(rel, rv, r.closing);
        if (!r.closingOk)
            r.closing = 0;
    }
    return r;
}

// Where the range stands in kTrendSec at its closing speed (unclamped: a view clamps it to its own line); the range itself
// when the closing speed was not read.
inline float Trend(const Range& r) { return r.surface - kTrendSec * (r.closingOk ? r.closing : 0.0f); }

// The frame's range of `id` in `all`, null when it was not read (no entry, or `ok` false).
inline const Range* Find(const std::vector<Range>& all, uint32_t id)
{
    if (!id)
        return nullptr;
    for (const Range& r : all)
        if (r.id == id)
            return r.ok ? &r : nullptr;
    return nullptr;
}

// The frame's table handed to `n` places that print a range (a list's rows, the marks at the objects): place i stands on the
// object `idOf(i)` (0: none) and gets `text` of its range in `all` (null: not read) as its `dist`, so every place of one object
// prints the frame's one number, whatever frame the place itself was made in.
template <class Row, class IdOf, class Text> void Retext(const std::vector<Range>& all, Row* rows, int n, IdOf idOf, Text text)
{
    for (int i = 0; i < n; ++i)
        rows[i].dist = text(Find(all, idOf(i)));
}

template <class V> void Fields(V& v, Range& x)
{
    v("id", x.id), v("ok", x.ok), v("surface", x.surface), v("centre", x.centre), v("radius", x.radius),
        v("closing_ok", x.closingOk), v("closing", x.closing);
}
} // namespace surfacerange
