// THE ARCH'S RULE BOOK: what each part of it says, and which news wins when several come at once (OW 2346, 623-624, 649, 893, 903).
// ONE MEANING A PART: the ship in the circle is the hull, the circle round it the shield (both drain from the top down and turn
// from their own colour to the alarm red from half on: OW 640-643, 668, 2346), the rows their meters, the rim the worst news.
// - The hull's warning is never hidden: nothing dims or recolours the hull's row or the ship's level but the hull itself.
// - Every event shows at its own moment, as often as it comes: no hit is thinned out or put off (OW 602, 2357). Where two want the same
//   place the worse has it: the order of ArchNews on the ship's outline.
// - LOW METERS ("flash red at an increasing frequency the closer it is to depletion"): from hud2bars::kOnAt down, at hud2bars::Rate
//   of what is left. ONE BEAT for the whole arch, so that its rows do not jitter: hull and shield lead it (kRowWarn), the rate that of
//   the one nearest to empty; a row far less low flashes with every second beat. A hit starts the beat anew, so it and the warning are
//   one flash: steady red under steady fire, a blink in a lull (his rule for SHIELDS DOWN, OW 649), whose blink is this beat too.
// - How a low row beats, goes quiet and is woken by a loss, and that one that fills does not warn: the rule of every low bar
//   (hud2_bars.h LowBar, LowBeat, LowLight).
// - FULL AGAIN is the warning's opposite (OW 623-624): a meter that was under kFullFrom and is whole again flashes ice over dark blue.
// - Without the motion or the flashes: the level, its colour and a steady red row.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "../holo_fx.h"
#include "../hud2_bars.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace h2
{
enum ArchMeter : int // the arch's rows
{
    kRowShield = 0,
    kRowHull,
    kRowEngine, // (the inner meter, while it shows the afterburner's fuel)
    kRowPower,  // (the weapon energy, where its band is on)
    kArchRows
};
// how each row warns and says it is full: its light's share, how far its warning's colour stands from the row's own to the alarm red,
// whether it leads the beat. Energy and fuel empty and fill all the time with no harm in it: "Energy and fuel may flash, but weaker,
// and I'd like their flashes to be somewhere between their color and red" (OW 2356)
struct RowWarn
{
    float strength, red;
    bool leads;
};
constexpr RowWarn kRowWarn[kArchRows] = {{1, 1, true}, {1, 1, true}, {0.5f, 0.5f, false}, {0.5f, 0.5f, false}};
constexpr float kFullFrom = 0.75f, kFullHold = 0.10f, kFullBack = 0.60f; // full again: it was under this; its flash, held and out

// what the beat is stepped with
struct BeatIn
{
    double t = 0;
    float dt = 0;
    float share[kArchRows] = {-1, -1, -1, -1}; // each row's value, 0 .. 1; < 0: it does not count now (not known, not drawn, its shield down)
    bool hit = false;       // the ship lost hull or shield in this frame
    bool down = false;      // the shield is down: SHIELDS DOWN blinks for a while (holo_fx.h kBlinkMax19h), and again after the hull's last hit
    float breakS = 0;       // ... once the break's own light is out (s: h2_archrim.h brkLen)
    bool hullHit = false;
    float plateHz = 0;      // the plate's outline beats (a new warning) at this rate: this beat goes with it; 0: it does not
    bool held = false;      // the generator's first seconds: the flashes are the rim's, the low rows stand red
    bool still = false;     // less motion, or no flashes: every row at kBeatHeld
    float fx = 1;           // the flashes' share (LifeNow::fx)
    bool atOnce = false;    // no motion at all: a row that warns quietly does so from one frame to the next
};
struct ArchBeat : hud2bars::LowBeat
{
    float rate = 0;
    bool was = false, primed = false; // (the first step: a shield already down is no news)
    double downAt = -1e300;
    struct Row : hud2bars::LowBar
    {
        double fullAt = -1e300;
        bool under = false; // (it was under kFullFrom: its next whole is news)
    } row[kArchRows];
    float low[kArchRows] = {}, full[kArchRows] = {}; // what each row shows: its warning's light, its full-again's
    bool warns[kArchRows] = {}; // ... whether it warns at all (its light 0 between two beats)
    bool blinks = false; // SHIELDS DOWN's blink runs on this beat
    bool leads = false;  // a hull or shield warning (SHIELDS DOWN) has the beat; not: energy or fuel alone

    void Step(const BeatIn& in)
    {
        float least = 2, other = 2; // the nearest to empty of those that lead, of the others
        for (int i = 0; i < kArchRows; ++i)
        {
            Row& r = row[i];
            const float v = in.share[i] >= 0 ? std::min(1.0f, in.share[i]) : -1.0f;
            r.LowBar::Step(v, in.t, in.dt);
            if (v < 0)
            {
                r.under = false; // (its last flash runs out)
                continue;
            }
            if (r.under && v >= 0.999f)
                r.fullAt = in.t, r.under = false;
            r.under = r.under || v < kFullFrom;
            if (r.Warns(in.t))
                (kRowWarn[i].leads ? least : other) = std::min(kRowWarn[i].leads ? least : other, v);
        }
        if (!std::exchange(primed, true))
            was = in.down;
        if (in.hullHit || (in.down && !was))
            downAt = in.t;
        blinks = in.down && in.t - downAt < holofx::kBlinkMax19h;
        if (in.down && !was) // (the words stand lit while the break's own light flashes, then they blink)
            phase = 0, holdTo = in.t + in.breakS;
        was = in.down;
        const bool led = leads;
        leads = blinks || least <= 1;
        if (leads && !led) // (a hull or shield warning begins at once, whatever beat energy or fuel were on)
            phase = 0;
        rate = blinks ? holofx::kBlinkHz19h : leads ? hud2bars::Rate(least) : other <= 1 ? hud2bars::Rate(other) : 0.0f;
        const bool plate = in.plateHz > 0 && leads && !blinks && rate > 0;
        if (plate) // (with the plate's outline: as many whole flashes in each beat of it as the rate holds, so never faster than after it)
            phase = static_cast<float>(std::fmod(in.t * std::max(1.0f, floorf(rate / in.plateHz + 0.01f)) * in.plateHz + 0.25, 1.0));
        LowBeat::Step(rate, in.t, in.dt, in.hit && leads, !plate && led == leads);
        for (int i = 0; i < kArchRows; ++i)
        {
            const int every = row[i].Warns(in.t) ? hud2bars::EveryBeat(rate, row[i].last) : 0;
            warns[i] = every > 0;
            const float beat = in.held ? hud2bars::kBeatHeld : every && count % every == 0 ? light : 0.0f;
            low[i] = every ? hud2bars::LowLight(beat, kRowWarn[i].strength * row[i].Depth(in.atOnce), in.still, in.fx) : 0.0f;
            const float age = static_cast<float>(std::min(1e6, in.t - row[i].fullAt));
            full[i] = in.still || age < 0 || age >= kFullHold + kFullBack ? 0.0f : kRowWarn[i].strength * in.fx * (1 - std::max(0.0f, age - kFullHold) / kFullBack);
        }
    }
};

// ---- the ship in the circle: the news its outline tells, the worst last
enum ArchNews : int
{
    kNewsNone = 0,
    kNewsShieldHit,
    kNewsWeapon,     // a weapon lost
    kNewsShieldGone,
    kNewsCruiseCut,  // cruise disrupted
    kNewsGenerator,  // the shield generator destroyed
    kNewsHullHit,
    kNewsKinds
};
struct NewsForm
{
    uint32_t rgb;     // the outline's light (0xRRGGBB); 0: the shield's own colour
    float hold, back; // held, then out
};
constexpr NewsForm kNewsForms[kNewsKinds] = {{0, 0, 0},
                                             {0, 0.06f, 0.30f},
                                             {0xFFFFFF, 0.06f, 0.35f},
                                             {0xFF4628, 0.12f, 0.45f},
                                             {0xFF4628, 0.12f, 0.45f},
                                             {0xFFC478, 0.20f, 0.90f},
                                             {0xFFD2C0, 0.06f, 0.28f}};
constexpr float kDrainFrom = 0.5f, kDrainRed = 0.25f; // a level turns red from here, all red there ("red from half")
constexpr float kMendS = 0.8f;                        // the slice just mended: ice over dark blue, this long
constexpr float kShipLeast = 0.35f;                   // the fill's light between two beats of the hull's warning
constexpr float kStutterS = 0.45f, kStutterPic = 0.075f; // cruise disrupted: the ship's picture torn this long, a new one each

inline float DrainRed(float v) { return std::max(0.0f, std::min(1.0f, (kDrainFrom - v) / (kDrainFrom - kDrainRed))); }

struct ShipIn
{
    double t = 0;
    float hull = -1, shield = -1;           // 0 .. 1; < 0 not known (a shield: none)
    bool down = false, dead = false;        // the shield is broken: its circle empty; its generator is gone
    float hullGhost = 0, shieldGhost = 0;   // the value just lost (RimNow::ghost)
    double at[kNewsKinds] = {-1e300, -1e300, -1e300, -1e300, -1e300, -1e300, -1e300}; // when each news last came
    float low[2] = {0, 0};                  // the warnings' light: the shield's, the hull's (ArchBeat::low); their rows warn: > 0 or `warns`
    bool warns[2] = {false, false};
    int motion = 0;                         // RimMotion's
    float fx = 1;
};
struct ShipNow
{
    bool ship = false, ring = false;  // the hull, the shield known
    float level = 0, red = 0, lost = 0; // the fill: its height, how red it is, the height just lost over it (0 none)
    float mend = 0, mendA = 0;        // the slice just mended: from here to the level, its light
    float fill = 1;                   // the fill's light
    int news = kNewsNone;             // the outline's news and its light
    float newsA = 0;
    int stutter = -1;                 // the ship's picture torn by itself: which one (< 0 none)
    float arc = 0, arcRed = 0, arcLost = 0, arcLight = 1; // the circle: the same of the shield
    bool dead = false;                // its generator is gone
};
struct ShipWake
{
    double t = 0, mendAt = -1e300, newsAt = -1e300, seen[kNewsKinds] = {};
    float hull = -1, mendFrom = 0;
    int news = kNewsNone; // (the one shown last)
    bool primed = false;
    ShipNow now;
    void Step(const ShipIn& in)
    {
        if (primed && in.t == t)
            return;
        if (!primed || in.t < t || in.t - t > 1) // (a launch, a load: nothing of before is news)
        {
            *this = ShipWake();
            for (int k = 0; k < kNewsKinds; ++k)
                seen[k] = in.at[k];
        }
        if (hull >= 0 && in.hull > hull + 0.002f)
        {
            if (in.t - mendAt > kMendS)
                mendFrom = hull;
            mendAt = in.t;
        }
        if (in.hull < hull - 0.002f)
            mendAt = -1e300;
        for (int k = 1; k < kNewsKinds; ++k) // (each at once and every time; one less bad than the one running leaves the outline to it)
            if (in.at[k] != seen[k])
            {
                seen[k] = in.at[k];
                if (k >= news || in.t - newsAt >= kNewsForms[news].hold + kNewsForms[news].back)
                    news = k, newsAt = in.t;
            }
        hull = in.hull, t = in.t, primed = true;
        const bool moves = in.motion == 0;
        ShipNow n;
        n.ship = in.hull >= 0, n.ring = in.shield >= 0 || in.dead, n.dead = in.dead;
        n.level = std::max(0.0f, std::min(1.0f, in.hull)), n.red = DrainRed(n.level);
        n.lost = in.hullGhost > n.level + 0.004f ? std::min(1.0f, in.hullGhost) : 0.0f;
        const float since = static_cast<float>(std::min(1e6, in.t - mendAt));
        if (since >= 0 && since < kMendS && in.motion < 2 && mendFrom < n.level)
            n.mend = mendFrom, n.mendA = 1 - since / kMendS;
        n.fill = !in.warns[1] ? 1.0f : moves && in.fx > 0 ? kShipLeast + (1 - kShipLeast) * in.low[1] : 1.0f;
        const NewsForm& f = kNewsForms[news];
        const float age = static_cast<float>(std::min(1e6, in.t - newsAt));
        if (news && moves && in.fx > 0 && age >= 0 && age < f.hold + f.back)
        {
            const float x = age > f.hold ? (age - f.hold) / f.back : 0.0f;
            n.news = news, n.newsA = (1 - x * x * (3 - 2 * x)) * in.fx;
        }
        const float cut = static_cast<float>(std::min(1e6, in.t - in.at[kNewsCruiseCut]));
        if (moves && in.fx > 0 && cut >= 0 && cut < kStutterS && (static_cast<int>(cut / kStutterPic) & 1) == 0)
            n.stutter = static_cast<int>(cut / kStutterPic);
        n.arc = in.down ? 0.0f : std::max(0.0f, std::min(1.0f, in.shield)), n.arcRed = DrainRed(n.arc);
        n.arcLost = !in.down && in.shieldGhost > n.arc + 0.004f ? std::min(1.0f, in.shieldGhost) : 0.0f;
        n.arcLight = !in.warns[0] ? 1.0f : moves && in.fx > 0 ? kShipLeast + (1 - kShipLeast) * in.low[0] : 1.0f;
        now = n;
    }
};

// ---- the shield generator destroyed (OW 893, 903; the approved clips' figures: arch_break_chaos\r3, proto86 19g), by its age:
// the shield's row burns out from the crown, the rim comes in onto the hull's row, three alarm waves climb the screen; then, for as
// long as it is gone, the torn row's stumps spark and the row tries to return
constexpr float kRowBurnS = 0.7f, kRimInS = 0.4f; // the row's burning; the rim's way in after it
constexpr int kWaves = 3, kStumps = 3, kSparks = 9;
constexpr float kWaveEvery = 1.0f / 3, kWaveS = 0.95f, kWaveUp = 205.0f / 1080; // (with the rim's red and amber turns; x H)
constexpr float kStumpS = 0.9f;
inline float NewsHash(int a, int b)
{
    uint32_t x = static_cast<uint32_t>(a) * 0x9E3779B1u ^ static_cast<uint32_t>(b) * 0x85EBCA77u;
    x ^= x >> 15, x *= 0x2C1B3C6Du, x ^= x >> 12, x *= 0x297A2D39u, x ^= x >> 15;
    return static_cast<float>(x >> 8) / 16777216.0f;
}
// how far the rim has come in (0 out .. 1 on the hull's row)
inline float RimIn(float gen, int motion)
{
    if (gen < 0)
        return 0;
    if (motion != 0)
        return 1;
    const float x = std::max(0.0f, std::min(1.0f, (gen - kRowBurnS) / kRimInS));
    return 1 - (1 - x) * (1 - x) * (1 - x);
}
// the row is gone: its cells no longer drawn (once, so the arch's kept block is made again once)
inline bool RowGone(float gen, int motion) { return gen >= (motion != 0 ? 0.0f : kRowBurnS); }
// a wave's way up, 0 .. 1 (< 0 none)
inline float WaveAt(float gen, int k)
{
    const float a = (gen - k * kWaveEvery) / kWaveS;
    return gen >= 0 && a >= 0 && a < 1 ? a : -1.0f;
}
// the stumps' sparking, one at a time, 0.35 to 1.1 s apart, on the frame's own clock `t` (not the loss's age: that may not be known):
// the burst running then, how old it is (< 0 none) and which stump; the pattern comes again every kLap bursts. `gen`: the loss's age,
// no burst begun before kSparksFrom of it
constexpr float kSparksFrom = kRowBurnS + 0.15f;
constexpr float kSparkPics = 30; // the sparks' own pictures a second: they fly for as long as it is gone, and each is work for the whole arch
struct Stump
{
    float age = -1;
    int site = 0, seed = 0;
};
inline Stump StumpAt(double t, float gen, int back = 0) // (`back` 1: the one before it, its sparks still falling)
{
    constexpr int kLap = 16;
    Stump s;
    float lap = 0;
    if (!(gen >= kSparksFrom) || !(t >= 0))
        return s;
    for (int k = 0; k < kLap; ++k)
        lap += 0.35f + 0.75f * NewsHash(k, 22);
    float left = static_cast<float>(std::fmod(t, static_cast<double>(lap))), last = 0, was = 1e6f;
    int n = 0, before = kLap - 1;
    for (; n < kLap; ++n)
    {
        const float next = last + 0.35f + 0.75f * NewsHash(n, 22);
        if (next > left)
            break;
        was = last, before = n, last = next;
    }
    n = std::min(n, kLap - 1);
    const int k = back ? before : n;
    s.age = back ? (n > 0 ? left - was : 1e6f) : left - last;
    s.site = (k + static_cast<int>(2 * NewsHash(k, 23))) % kStumps, s.seed = k;
    if (s.age >= kStumpS || s.age > gen - kSparksFrom + 1 / kSparkPics)
        s.age = -1;
    return s;
}
inline double SparkTime(double t) { return std::floor(t * kSparkPics + 0.001) / kSparkPics; }
// the row's try to return, by the frame's clock: how far from the crown it stands (a share of it), and how far aside (u)
inline void TryAt(double t, float& reach, float& aside)
{
    const int n = static_cast<int>(std::fmod(t * 6, 4096.0));
    reach = 0.3f + 0.6f * NewsHash(n, 31), aside = 2 * floorf(4 * NewsHash(n, 32)) - 4;
    if (aside >= 0)
        aside += 2;
}
} // namespace h2
