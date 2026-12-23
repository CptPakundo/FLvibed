// FLvibed - HUD 2's own lead points: where to aim so a shot meets a moving object, worked out from the ships' places and speeds and the
// mounted guns, with nothing read from the classic HUD (docs\game\hud.md "The lead points"). The rules are pure (this file); aimlead.cpp reads
// the game's world objects (Common.dll) for them.
//
// The point is the game's own (Common.dll CShip::get_tgt_lead_fire_pos, decompiled 9 Dec 2026), because the game aims the guns there: with the
// cursor near the mark its aim snap takes ITS point, so a mark anywhere else would show a place the shots do not go to. The shot inherits the
// shooter's speed, flies at the working guns' mean muzzle speed and must meet the aim point (the target's centre of mass, or the selected
// part's); in range when the point lies inside the longest gun range. Speeds and ranges come from the loaded equipment, so modded guns count as
// they are.
#pragma once
#include "common.h"

#include <cmath>

namespace aimlead
{
constexpr u32 kShipTypes = 0x7F0000, kMissileType = 0x1000000, kMineType = 0x4000000; // (get_type bits, as 0x4EBF70 tests them)
constexpr u32 kAsteroidType = 0x20000000;   // a dynamic asteroid: lights fire-now, never a mark
constexpr u32 kMarkTypes = 0x55F0000;       // 0x4F2133: what gets a mark beside the player's target
constexpr u32 kTargetBarred = 0xFDFF;       // 0x4F0451: a target of these types (bases, planets, rings, gates ...) has no lead point
constexpr u32 kStopTypes = 0x107FFDFF;      // 0x4F2220: what under the cursor stops the aim snap behind it, when slower than kStopSpeed
constexpr float kStopSpeed = 5.0f;          // m/s
constexpr float kSnapTarget = 0.003f, kSnapOther = 0.002f; // 0x4F2220: the snap's reach, squared, in shares of the screen
constexpr int kMax = 48;

enum Cls : u8
{
    kOther = 0, // no mark of its own unless the target
    kShip,      // kMarkTypes
    kAsteroid,
};
inline Cls Classify(u32 type) { return (type & kMarkTypes) ? kShip : (type & kAsteroidType) ? kAsteroid : kOther; }

// Does an object on the screen get a lead point (the three places that fill the game's list: 0x4EBF70 the contacts, 0x4EF030 the target,
// 0x4F1DD0 the dynamic asteroids)? A ship only when hostile, a missile only when it flies at the player, a mine always.
inline bool Wanted(bool target, u32 type, bool hostile, bool atPlayer)
{
    if (target)
        return (type & kTargetBarred) == 0;
    if (type & kShipTypes)
        return hostile;
    if (type & kMissileType)
        return atPlayer;
    return (type & (kMineType | kAsteroidType)) != 0;
}

// Does the player's scanner see an object (CEScanner::add_obj 0x629F7C0)? `range` its range in the player's own zone; the thicker fog of the
// two counts, the player's `myFog` or the object's `fog` (0 clear .. 1 blind).
inline bool Scanned(const float me[3], const float at[3], float range, float myFog, float fog)
{
    double d2 = 0;
    for (int i = 0; i < 3; ++i)
        d2 += (static_cast<double>(at[i]) - me[i]) * (static_cast<double>(at[i]) - me[i]);
    if (fog > myFog && myFog < 1)
        range *= (1 - fog) / (1 - myFog);
    return range > 0 && d2 < static_cast<double>(range) * range;
}

// The player's guns as the point needs them (CShip::get_gun_stats 0x62B14F0: the working guns whose round does not seek; the seeking
// launchers count only for a ship with no such gun).
struct Guns
{
    int n = 0;
    float speed = 0; // their mean muzzle speed, m/s
    float range = 0; // the longest one's range, m
    int launchers = 0;
    float launcherRange = 0;
};
inline void Add(Guns& g, float muzzle, float range, bool seeks) // (speed holds the sum until Close)
{
    if (seeks)
        ++g.launchers, g.launcherRange = range > g.launcherRange ? range : g.launcherRange;
    else
        ++g.n, g.speed += muzzle, g.range = range > g.range ? range : g.range;
}
inline void Close(Guns& g) { g.speed = g.n ? g.speed / static_cast<float>(g.n) : 0.0f; }

// When a shot of `speed` meets a point `rel` away moving at `vel` (both seen from the shooter): |rel + vel t| = speed t, the earlier time
// after now. False: never (CEGun::ComputeTimeToTgt 0x6298F40; its division by zero, a target exactly as fast as the shot, solved here as the
// line it then is).
inline bool MeetTime(const float rel[3], const float vel[3], float speed, float& t)
{
    const double dot = static_cast<double>(rel[0]) * vel[0] + static_cast<double>(rel[1]) * vel[1] + static_cast<double>(rel[2]) * vel[2];
    const double a = static_cast<double>(vel[0]) * vel[0] + static_cast<double>(vel[1]) * vel[1] + static_cast<double>(vel[2]) * vel[2] -
                     static_cast<double>(speed) * speed;
    const double c = static_cast<double>(rel[0]) * rel[0] + static_cast<double>(rel[1]) * rel[1] + static_cast<double>(rel[2]) * rel[2];
    double best = 0;
    if (std::fabs(a) < 1e-6)
        best = dot < 0 ? -c / (2 * dot) : 0;
    else
    {
        const double disc = dot * dot - c * a;
        if (!(disc >= 0))
            return false;
        const double root = std::sqrt(disc), t1 = (root - dot) / a, t2 = (-dot - root) / a;
        best = t1 > 0 && (!(t2 > 0) || t1 < t2) ? t1 : t2;
    }
    if (!(best > 0) || !std::isfinite(best))
        return false;
    t = static_cast<float>(best);
    return true;
}

// The lead point of an object: `aim` its aim point, `place` its position (the point when no shot can meet it or no gun works), `vel` its
// speed; `me` / `myVel` the player's ship. True when it lies inside the guns' range.
inline bool Point(const Guns& g, const float me[3], const float myVel[3], const float aim[3], const float place[3], const float vel[3], float out[3])
{
    float t = 0;
    const float rel[3] = {aim[0] - me[0], aim[1] - me[1], aim[2] - me[2]}, rv[3] = {vel[0] - myVel[0], vel[1] - myVel[1], vel[2] - myVel[2]};
    const bool met = g.n > 0 && MeetTime(rel, rv, g.speed, t);
    double d2 = 0;
    for (int i = 0; i < 3; ++i)
    {
        out[i] = met ? aim[i] + rv[i] * t : place[i];
        d2 += (static_cast<double>(out[i]) - me[i]) * (static_cast<double>(out[i]) - me[i]);
    }
    const double r = g.n > 0 ? g.range : g.launcherRange;
    return d2 < r * r; // (a point that is not a number: false)
}

struct Lead
{
    u32 id = 0, type = 0; // the space id (0 a dynamic asteroid), get_type
    bool target = false;  // the player's target
    Cls cls = kOther;
    int band = 0;         // its attitude to the player: -1 hostile, 0 neutral or unknown, 1 friendly
    float world[3] = {};
    float sx = 0, sy = 0; // its projection, pixels (off-screen values kept)
};

// The aim snap (0x4F2220): the lead point nearest the camera (`eye`) whose mark lies within the snap's reach of the cursor; -1 none. `stop`: no
// point this far from the camera or further (squared, m2), what stands in the way; a first call without it tells whether to look.
inline int Snap(const Lead* l, int n, float cx, float cy, float W, float H, const float eye[3], double stop = 1e30)
{
    int best = -1;
    for (int i = 0; i < n && W > 0 && H > 0; ++i)
    {
        const float dx = (cx - l[i].sx) / W, dy = (cy - l[i].sy) / H;
        if (!(dx * dx + dy * dy < (l[i].target ? kSnapTarget : kSnapOther)))
            continue;
        double d2 = 0;
        for (int k = 0; k < 3; ++k)
            d2 += (static_cast<double>(l[i].world[k]) - eye[k]) * (static_cast<double>(l[i].world[k]) - eye[k]);
        if (d2 < stop)
            stop = d2, best = i;
    }
    return best;
}

// The lead points of a frame, worked out once when first asked (in the frame's draw, after the game has moved its objects).
struct Frame
{
    u32 frame = 0;       // coreframe::g_frame it is of
    bool read = false;   // the ship flies by hand: not docked, in cruise or on a lane (no marks there, as in the game)
    Guns guns;
    float me[3] = {}, myVel[3] = {};
    int n = 0;
    Lead lead[kMax];
    int snap = -1;       // the lead the aim snaps to (fire now), -1 none
};
const Frame& Now();
// The world point the guns aim at by the game's own rule (the rest of 0x4F2220), which the game works out only while it draws its HUD:
// the lead under the cursor, else the cursor's ray to what stands in the guns' range, else as far as they reach. False: no camera.
// Not a call of 0x4F2220 itself: it reads the camera's pick and the lead list that the same draw (0x4EC450) fills just before it, the list by
// the functions that draw the marks (0x4EBF70, 0x4EF030, 0x4F1DD0); left as they were, a node whose object is gone is a call through null.
bool CursorPoint(float out[3]);
} // namespace aimlead
