// What flies at the own ship, on HUD 2's threat sphere (h2_sphere.h): the rounds, the missiles with their flash, what becomes of them.
// From the model's facts of every shot (h2_threats.h Threats::shots), each frame a list of parts - a shape, how bright, where it
// stands - which the sphere draws as its own live slots: a shape is painted once and then only moved, turned and dimmed.
// ONE PLACE RULE (OW 1656 "a far more accurate, dynamic and contextual representation of the actual projectiles"): a shot stands on
// its own true bearing; its way out is the hull's line when it is at the ship and its shooter's mark where it was first seen, by its
// distance between the two. So one that hits ends on the hull, one that misses passes beside it and leaves on the other side.
// A round is a bolt (OW 10 Dec 20:39 "A: real shots"): bright if it will land, dim if it will miss.
// THE FLASH (OW 1656 "akin to how old action movies displayed torpedoes incoming via sonar"): one beat for the whole sphere, the
// quicker the sooner the first missile is here, up to six a second; what it left at its last three beats stays as fading
// ghosts; in the last second it stands white and a ring closes on it. One that has lost us: its outline alone.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_frame.h"
#include "h2_sphere.h"

#include <algorithm>
#include <functional>
#include <vector>

namespace h2
{
struct Threats;
struct ThreatShot;
// where the sphere stands and how it is seen: its middle, its shell's half width (px) and height
struct SphereAt
{
    float cx = 0, cy = 0, r = 0, flat = 1;
    float ringK = 1; // the ring's height, of its width (2 r)
    float depth = 0; // how strongly the near side is drawn larger and further from the middle: 1 / the eye's distance (of r); 0 not
    Eye eye;
    V3 Seen(const V3& v) const { return SeenBy(eye, {v.x, v.y * flat, v.z}); }
    float Near(const V3& v, float out = 1) const { return 1 / std::max(0.3f, 1 - depth * out * Seen(v).z); } // the size of things there
    P At(const V3& v, float out = 1) const // a direction on the shell
    {
        const V3 s = Seen(v);
        const float by = r * out / std::max(0.3f, 1 - depth * out * s.z);
        return {cx + by * s.x, cy + by * s.y};
    }
    // the eye that sees a thing at `v` on the shell along its own line of sight from where this eye stands, 1 / depth shell radii
    // off the middle (the stage of 11 Dec: place3.py's Vb); its roll kept; no depth: this eye (h2_sphere.cpp)
    Eye EyeOn(const V3& v) const;
};
enum FireKind : int
{
    kFireBolt = 0, // a: its length, b: its width (px)
    kFireHollow,   // ... a shield breaker's
    kFireSpark,    // a: its reach
    kFireHead,     // a missile's white: a its length, b its ShotKind
    kFireHeadRim,
    kFireGhost, // where it was at a beat
    kFireEcho,  // a: its radius
    kFireKinds
};
struct FirePart
{
    int kind = 0;
    float a = 0, b = 0;
    float light = 1;
    Pose pose;
};
void PaintFire(Painter& q, const FirePart& p, float u, Lists& o); // round 0, 0

// a threat's mark, as its shots need it: how far off its true place on the shell it is drawn (px)
struct FireMark
{
    uint32_t id = 0;
    P off;
};
struct FireIn
{
    const SphereLook& k;
    const SphereAt& at;
    const std::vector<FireMark>& marks;
    bool globe = false, first = false; // (first: nothing before this frame)
    float H = 0, u = 1;
    double t = 0;
    const LifeNow& life; // the light's moment (h2_life.h): whether a ping may beat
    // a missile's middle moved clear of the panels (its place, the way it points, its length)
    std::function<P(P, P, float)> clear;
};
class SphereFire
{
  public:
    void Step(const Threats& f, const FireIn& in);
    void Clear(); // nothing flies, or nothing was before: what is followed is forgotten (a flight numbers its shots from 1 again)
    std::vector<FirePart> under, over; // under the threats' marks; over them

  private:
    struct Kept // a shot followed from its first frame here
    {
        int serial = 0;
        uint32_t owner = 0;
        double born = 0;
        bool live = false, round = true, shown = false, flying = true;
        float far = 0, out = 1; // where its way begins: metres off; of the shell
        P off;
        // a missile's: where it stood at its last beats (a direction on the shell x its way out), the newest first
        V3 was[3];
        P wasWay[3];
        int beats = 0;
        double beat = -1e9;
        float every = 0; // the beat's length then (s)
    };
    struct Spark // where rounds landed (several beside each other: one)
    {
        P at;
        float size = 0, light = 0;
        int n = 1;
    };
    struct Missile // one of this frame's
    {
        Kept* s = nullptr;
        const ThreatShot* x = nullptr;
        V3 p, v;
        float T = 99;
        bool comes = false, known = false, alone = true; // (alone: no sooner one beside it, whose ring and ghosts stand for both)
    };
    struct Shooter // one's rounds in the air: how many are shown, when the last of them was first seen
    {
        uint32_t id = 0;
        int shown = 0;
        double born = -1e9;
    };
    std::vector<Kept>::iterator Of(int serial); // its place: itself, or where it belongs
    std::vector<Kept> kept_; // by serial (a fight can have two thousand rounds in the air)
    std::vector<Shooter> shooters_; // (these three a frame's alone, kept for their room)
    std::vector<Spark> sparks_;
    std::vector<Missile> missiles_;
    double ping_ = -1e9; // the last beat
    int count_ = 0;
};
} // namespace h2
