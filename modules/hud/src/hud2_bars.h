// Failing bars (modules\hud\docs\UI_HUD2_SKIN.md 6.11; docs\research\bar-critical-feedback.md): the breath of a bar running low and the bloom of a bar that
// breaks, for the ring's arcs, the target's bars and the escorts' pips. A bar never changes colour: both effects stay in its own. Pure, no game call: the
// parts feed it each frame's value and read a glow, tests\unit\hud2_bars_test.cpp holds the rate's steps. `skin_motion` (0 full, 1 fades, 2 none)
// takes the motion out; pips, numbers and the alert card carry the state in all three.
#pragma once
#include <cmath>

namespace hud2bars
{
constexpr float kOnAt = 0.25f, kOffAt = 0.30f;       // breathing starts at, and stops above: a recharging bar does not flicker
constexpr float kHitHold = 3.0f;                     // hud_numbers "when low": a value's number also stands this long (s) after a hit took of it
constexpr float kRateTop = 1.5f;                     // Hz from 25 % down: the first step of Rate
constexpr float kRateTau = 0.2f;                     // the rate's low-pass: a change must not jump the glow
constexpr float kQuietAfter = 6.0f, kQuietFall = 1.0f, kQuietDepth = 0.4f; // no further loss: depth falls, the rate stays
constexpr float kEscortDepth = 0.5f;
constexpr float kRollOff = 0.10f;                    // the glow's short roll-off at both ends of what is left, of the bar's length
constexpr float kBloomSec = 0.6f;
constexpr float kBloomCatch = 0.05f, kBloomBurst = 0.13f, kBloomSpread = 0.45f; // its stages end here (seconds)
// (larger and brighter than first drawn: Shockwave saw no bloom on a Steam Deck's 1280x800, the maintainer asked for more scale, 7 Nov 2026)
constexpr float kBloomReachH = 0.08f, kBloomInwardH = 0.03f, kBloomCreep = 0.20f;
constexpr float kBloomHaloA = 0.10f;                 // each of the halo's four layers: 0.40 at the bar (0.22 before)
constexpr float kGlowLayerA = 0.40f;                 // the breath's two wide layers under the arc (0.28 before)
constexpr float kTargetDelay = 0.06f;                // a target's bloom waits behind the player's
constexpr int kMaxBlooms = 2;
constexpr float kBloomEvery = 1.0f;                  // the same bar at most once a second
constexpr float kPi = 3.14159265f;

// Flashes a second at value v (0..1), for every low bar: the maintainer's pick "Faster" (OW 2361: 1.5 at 24 %, 2 at 17 %, 3 at 10 %,
// 4 at 5 %, 6 at 2 %), in steps whose rates are simple fractions of each other.
inline float Rate(float v) { return v > 0.20f ? kRateTop : v > 0.13f ? 2.0f : v > 0.07f ? 3.0f : v > 0.03f ? 4.0f : 6.0f; }

// A LOW BAR: one rule for every shield and hull bar of HUD 2, the own ship's rows (h2\h2_archnews.h) as another ship's, wherever it is
// shown (h2\h2_life.h LowBars). The maintainer, 23 Dec 2026: "Let's get consistent here, and keep it as our low bar behaves now".
// - It beats at Rate of what is left, all its light for kQuietAfter s after its last loss, then goes on at kQuietDepth of it; every new
//   loss starts the full beat again. A hit starts the beat anew, lit at once: steady red under steady fire, a beat in a lull.
// - One that fills does not warn. With less motion, or Hit effects off: a steady light; Hit effects Soft: halfway.
inline bool Low(bool was, float v) { return was ? v <= kOffAt : v < kOnAt; } // (`was`: its last answer)
constexpr float kBeatHeld = 0.6f;                        // a low bar's steady light (less motion, no flashes, the generator's first seconds)
constexpr float kBeatUp = 0.035f, kBeatOut = 0.09f;      // a beat comes up, goes out (s); lit half its time, and this long by a hit
constexpr float kHitLit = 0.2f;
constexpr float kFillingS = 1.0f;                        // a bar that rose this short ago and lost nothing for as long is filling
constexpr float kBandHit = 0.002f, kLossS = 0.9f;        // a hit: this much of a bar lost, in however many frames; what is lost leaks away over kLossS

struct BandHits // a bar's hits, told from its value
{
    float part = 0;
    bool Step(float was, float is, float dt) // (under 0: not known)
    {
        part = part * expf(-dt / kLossS) + (was >= 0 && is >= 0 && was > is ? was - is : 0.0f);
        return part > kBandHit && (part = 0, true);
    }
};
struct LowBar // whether a bar is low, warns, and how loudly
{
    bool low = false;
    float last = -1, quiet = 0; // (quiet: s since its last loss)
    double roseAt = -1e300, lostAt = -1e300;
    // `v` 0 .. 1; under 0: it does not count now
    void Step(float v, double t, float dt)
    {
        if (v < 0)
        {
            *this = LowBar();
            return;
        }
        if (last >= 0 && v > last + 1e-4f)
            roseAt = t;
        const bool lost = last >= 0 && v < last - 1e-4f;
        if (lost)
            lostAt = t;
        quiet = lost || last < 0 ? 0.0f : quiet + dt; // (seen for the first time: as a loss)
        low = Low(low, v), last = v;
    }
    // (under fire a shield fills a little between two hits: that is no filling)
    bool Warns(double t) const { return low && (t - roseAt >= kFillingS || t - lostAt < kFillingS); }
    float Depth(bool atOnce) const // (`atOnce`: no motion at all, from one frame to the next)
    {
        const float q = quiet - kQuietAfter;
        return q <= 0 ? 1.0f : 1 - (1 - kQuietDepth) * (atOnce || q >= kQuietFall ? 1.0f : q / kQuietFall);
    }
};
struct LowBeat // the beat itself
{
    float phase = 0, light = 0;
    bool on = false;
    double holdTo = -1e300; // (lit until then)
    int count = 0;          // the beats so far
    // `rate` a second, 0: none; `runs`: its phase goes on (not: the caller set it)
    void Step(float rate, double t, float dt, bool hit, bool runs = true)
    {
        if (!(rate > 0))
        {
            on = false, light = 0, phase = 0;
            return;
        }
        if (runs)
            phase += rate * dt, phase -= floorf(phase);
        if (hit)
            phase = 0, holdTo = holdTo > t + kHitLit ? holdTo : t + kHitLit;
        const bool want = t < holdTo || phase < 0.5f;
        count += want && !on;
        on = want;
        const float to = on ? light + dt / kBeatUp : light - dt / kBeatOut;
        light = to < 0 ? 0.0f : to > 1 ? 1.0f : to;
    }
};
// (several bars of one ship on ONE BEAT, so that they do not jitter: at the rate of the nearest to empty; a bar far less low flashes with
// every so many of its beats)
inline int EveryBeat(float rate, float v)
{
    const int n = static_cast<int>(rate / Rate(v) + 0.4f);
    return n > 1 ? n : 1;
}
// a low bar's light: its beat now at `whole` (its own strength, its Depth), its steady form with `still`, `fx` the flashes' share
inline float LowLight(float beat, float whole, bool still, float fx)
{
    return whole * (still ? kBeatHeld : fx >= 1 ? beat : kBeatHeld + fx * (beat - kBeatHeld));
}

// The steady glow of FADES and NONE: rising as the value falls, 0.10 at 25 % to 0.28 at nothing.
inline float SteadyGlow(float v)
{
    const float c = v < 0 ? 0 : v > kOnAt ? kOnAt : v;
    return 0.10f + (0.28f - 0.10f) * (1 - c / kOnAt);
}

// One bar's breath. The phase is integrated, never sin(2 pi f t): a rate change must not jump the glow.
struct Breath
{
    bool on = false;
    float phase = 0, rate = kRateTop, depth = 1, quiet = 0, last = -1;

    // `v` 0..1 (under 0: unknown); `offline`: a failed shield climbs while it is down, so it does not breathe. Returns the glow, 0..1.
    float Step(float dt, float v, bool offline, int motion)
    {
        if (dt < 0)
            dt = 0;
        if (v < 0 || offline)
        {
            on = false, last = v;
            return 0;
        }
        on = on ? v <= kOffAt : v <= kOnAt;
        if (last >= 0 && v < last - 1e-4f)
            quiet = 0, depth = 1;
        else
            quiet += dt;
        last = v;
        if (!on)
            return 0;
        if (motion != 0)
            return SteadyGlow(v);
        rate += (Rate(v) - rate) * (dt >= kRateTau ? 1.0f : dt / kRateTau);
        phase += rate * dt;
        phase -= floorf(phase);
        if (quiet > kQuietAfter)
        {
            const float f = (quiet - kQuietAfter) / kQuietFall;
            depth = f >= 1 ? kQuietDepth : 1 - (1 - kQuietDepth) * f;
        }
        return depth * (0.5f - 0.5f * cosf(2 * kPi * phase));
    }
};

// What a bloom draws this frame.
struct BloomOut
{
    bool on = false;
    float light = 0;  // the whole bar lit in its own colour, 0..1
    float reach = 0;  // the halo's reach, 0..1 of kBloomReachH away from the reticle (inward 0.4 of it)
    float pips = 1;   // the empty pips coming up under it at the end, 0..1
};

// The curve of one bloom, by its age: catch, burst, spread, settle. `motion` 1 fades in place, 100 ms up and 300 ms down; 2 cuts.
inline BloomOut BloomAt(float t, int motion)
{
    BloomOut o;
    if (t < 0)
        return o;
    if (motion == 2)
        return o;
    if (motion == 1)
    {
        if (t >= 0.4f)
            return o;
        o.on = true;
        o.light = t < 0.1f ? t / 0.1f : 1 - (t - 0.1f) / 0.3f;
        o.pips = 0;
        return o;
    }
    if (t >= kBloomSec)
        return o;
    o.on = true;
    o.pips = 0;
    if (t < kBloomCatch)
        o.light = t / kBloomCatch;
    else if (t < kBloomBurst)
        o.light = 1, o.reach = (t - kBloomCatch) / (kBloomBurst - kBloomCatch);
    else if (t < kBloomSpread)
    {
        const float f = (t - kBloomBurst) / (kBloomSpread - kBloomBurst);
        o.light = 1 - f, o.reach = 1 + kBloomCreep * f;
    }
    else
    {
        o.reach = 1 + kBloomCreep;
        o.pips = (t - kBloomSpread) / (kBloomSec - kBloomSpread);
    }
    return o;
}

// One bar's bloom: started from the break's edge, limited to once a second.
struct Bloom
{
    float age = -1e9f, since = 1e9f, wait = 0; // (age -1 read as a bloom waiting: every bar "bloomed" in the first 1.6 s and blocked the real ones)

    // A break: `delay` holds a target's behind the player's. False: refused by the once-a-second limit.
    bool Start(float delay = 0)
    {
        if (since < kBloomEvery)
            return false;
        age = -delay, since = 0;
        return true;
    }
    void Step(float dt)
    {
        since += dt;
        if (age > -1e8f && (age < kBloomSec || age < 0))
            age += dt;
        if (age >= kBloomSec)
            age = -1e9f;
    }
    bool Active() const { return age > -1e8f; }
    BloomOut Now(int motion) const { return Active() ? BloomAt(age, motion) : BloomOut(); }
};

// At most kMaxBlooms full blooms at once: true while another may start.
inline bool BloomFree(const Bloom* const* all, int n)
{
    int active = 0;
    for (int i = 0; i < n; ++i)
        active += all[i] && all[i]->Active();
    return active < kMaxBlooms;
}

// The glow's strength along a bar at position p (0..1 of its length) with the lit part ending at `lit`: full over the lit pips, the same short roll-off at both
// ends, so the real value stays plain.
inline float GlowAt(float p, float lit)
{
    if (lit <= 0)
        return 0;
    const float r = kRollOff;
    if (p < 0 || p > lit + r)
        return 0;
    if (p <= lit - r || lit < r)
        return p <= lit ? 1.0f : 1 - (p - lit) / r;
    return p <= lit ? 1.0f : 1 - (p - lit) / r;
}
} // namespace hud2bars
