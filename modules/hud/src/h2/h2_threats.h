// HUD 2's facts of a fight: who threatens the own ship, with its body (what it is, how it lies, how it moves), and every round,
// missile, torpedo, disruptor, rocket and mine that comes at the ship, none thinned out. The threat sphere draws from them
// (h2_sphere.h), and whether a missile homes on the player is asked of them alone (MissileHoming: the situation, the warning,
// the sphere); the contact list keeps its own rows (Model::contacts). The rules (what is a threat, what comes of a shot) are
// core\game\screens\threat_rules.h's; h2_threatsfill.h brings them here every frame.
// All places are in the OWN SHIP's frame: x right, y up, z ahead, metres from its middle; a velocity is against the ship's own
// (m/s: how a thing comes at it), the ship's turning not taken out. Included ONLY by h2_model.h, as h2_edges_model.h.
// [T]: for the trace alone (`hud2 core trace <n> models`: a recorded fight, replayed on the bench); nothing is drawn from it.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once

#include <cstdint>
#include <vector>

namespace h2
{
// the numbers of threat_model.h's enums of the same names (h2_threatsfill.h asserts them)
enum ShotKind : int
{
    kShotRound = 0, // a gun's
    kShotMissile,   // it seeks
    kShotRocket,    // a guided object with no seeker: it flies straight
    kShotTorpedo,
    kShotDisruptor, // it stops a cruise
    kShotMine,
    kShotKinds
};
enum ShotForecast : int
{
    kShotArrives = 0,
    kShotPassesNear,
    kShotGoesWide,
    kShotFallsShort // its life ends first
};
enum ShotEnd : int
{
    kShotFlying = 0,
    kShotHit,        // the game reported it
    kShotMissedNear, // it flew on past the ship
    kShotMissedWide,
    kShotDied,    // out of life
    kShotStopped, // gone with life left and no report: it struck something else, or was shot down
    kShotUnsaid   // gone from the game's list a moment ago: its report may still come
};
enum GoneWhy : int
{
    kGoneDestroyed = 0,
    kGoneDocked,
    kGoneFar,  // beyond the range a threat is listed in
    kGoneCalm, // no longer hostile, or what it did is over
    kGoneUnsaid
};
struct Vec3
{
    Fact<float> x, y, z;
};
// a ship or solar that is a threat now, or was one a moment ago (`gone` has a value: it stays at its last place)
struct ThreatBody
{
    Fact<uint32_t> id, arch; // the space object, its archetype (the key of its model's file)
    Fact<bool> ship;         // else a solar
    Fact<bool> hostile;      // else listed for what it does alone
    Vec3 pos, vel;           // (vel: [T])
    Vec3 nose, up;      // its turn: where its nose and its top point (unit vectors)
    Fact<float> radius; // m
    Fact<bool> target;  // [T] it is the player's target
    Fact<bool> aims;    // its own target is the player
    Fact<bool> firing;  // at the player, hitting or not
    Fact<float> reach;  // how far its guns come (m)
    Fact<int> hits;     // its hits this frame
    Fact<float> shield, hull; // the points of the player's shield and hull they took (unknown: the fall could not be read)
    Fact<int> gone;           // GoneWhy; none: it is here
    Fact<float> since;        // [T] seconds since it went
};
struct ThreatShot
{
    Fact<int> serial;         // its own number this flight, from its first frame here to its last
    Fact<uint32_t> id, owner; // its space object ([T]; none: the game numbers no round), who fired it
    Fact<uint32_t> arch;      // [T] its munition; unknown: it could not be read, and kind, hull, energy and blast are unknown too
    Fact<int> kind;           // ShotKind
    Fact<bool> homing;        // on the player now
    Vec3 pos, vel;
    Fact<float> speed;              // its own speed in the world (m/s)
    Fact<float> hull, energy;       // what a hit does (the data's numbers, its explosion's in them)
    Fact<float> blast;              // [T] its explosion's radius (m), none: no explosion
    Fact<float> first;              // how far off it was when first seen (m)
    Fact<float> age, left;          // seconds seen; [T] seconds of its life left
    Fact<float> miss;               // [T] how near its path comes to the ship's middle (m); none: it homes, or no path
    Fact<float> tti;                // seconds until it is here or at its nearest; none: it does not come
    Fact<int> forecast, end;        // ShotForecast; ShotEnd (an ended one stays a second at its last place)
    Fact<float> since;              // seconds since it ended; none: flying
};
struct Threats
{
    Fact<float> radius; // the own ship's (m): where a shot is at it
    std::vector<ThreatBody> bodies;
    std::vector<ThreatShot> shots;
};

// it is still in the air (or its end was not said); it homes on the player now
inline bool Flies(const ThreatShot& s) { return !s.end.Has() || s.end.v == kShotFlying; }
inline bool Homes(const ThreatShot& s) { return Flies(s) && s.homing.Has() && s.homing.v; }
inline bool MissileHoming(const Threats& t)
{
    for (const ThreatShot& s : t.shots)
        if (Homes(s))
            return true;
    return false;
}

template <class V> void Fields(V& v, Vec3& x) { v("x", x.x), v("y", x.y), v("z", x.z); }
template <class V> void Fields(V& v, ThreatBody& x)
{
    v("id", x.id), v("arch", x.arch), v("ship", x.ship), v("hostile", x.hostile), v("pos", x.pos), v("vel", x.vel), v("nose", x.nose),
        v("up", x.up), v("radius", x.radius), v("target", x.target), v("aims", x.aims), v("firing", x.firing), v("reach", x.reach),
        v("hits", x.hits), v("shield", x.shield), v("hull", x.hull), v("gone", x.gone), v("since", x.since);
}
template <class V> void Fields(V& v, ThreatShot& x)
{
    v("serial", x.serial), v("id", x.id), v("owner", x.owner), v("arch", x.arch), v("kind", x.kind), v("homing", x.homing), v("pos", x.pos),
        v("vel", x.vel), v("speed", x.speed), v("hull", x.hull), v("energy", x.energy), v("blast", x.blast), v("first", x.first),
        v("age", x.age), v("left", x.left), v("miss", x.miss), v("tti", x.tti), v("forecast", x.forecast), v("end", x.end),
        v("since", x.since);
}
template <class V> void Fields(V& v, Threats& x) { v("radius", x.radius), v("bodies", x.bodies), v("shots", x.shots); }
} // namespace h2
