// HUD 2's life (h2_life.h): the panels' light from the clock.
#include "h2_life.h"

#include "h2_archrim.h"  // (kRimWake)
#include "h2_edges.h"    // (EdgesLook)
#include "h2_elements.h" // (Hash)
#include "h2_model.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <emmintrin.h>
#include <type_traits>

namespace h2
{
namespace
{
constexpr int kCols = 24, kRows = 24;
constexpr float kReach = 64; // how far past its box an element's light reaches (u: its outline's glow, 30 u at two sigmas)

// ---- how strong it all is, along the scale of how hectic the flight is (LifeForce; h2_hectic.h): the ship at rest, a little
// under the life he approved on 10 Dec; a calm cruise as he saw it on 11 Dec; a ship thrown about, a full fight and the worst
// moments with more movement than he saw then ("Stronger in fights", 11 Dec 03:36: the same scale, more movement in the middle
// and at the top). Only what moves was raised there (tempo, pace, breath, swell, shine, dim, body, band, glint, sway, windUp, the
// waves' edge and trail): what stands with the motion off (light, slide, bodyMost, goodK, hit, flash) is as he saw it, so reduced
// motion is unchanged. Between two places every number is mixed
struct Place
{
    float at;
    LifeForce force;
};
constexpr Place kForces[] = {
    //       light tempo  pace   breath swell w   shine  dim    body  band   w   glint  w   slide  edge             trail                bodyMost sway windUp goodK hit    flash
    {0.00f, {0.93f, 0.80f, 0.85f, 0.18f, 0.28f, 36, 0.10f, 0.92f, 0.4f, 0.12f, 30, 0.65f, 70, 0.55f, 0.07f, 0.6f, 1.4f, 0.40f, 0.5f, 1.1f, 1.8f, 0.8f, 0.8f, 0.85f, 0.3f, 0.5f, 1.00f}},
    // (0.2: the 11 Dec curve's own numbers there, so a calm cruise is as he saw it)
    {0.20f, {0.9611f, 1.00f, 0.9167f, 0.26f, 0.5111f, 40.444f, 0.2111f, 0.8667f, 0.6667f, 0.2222f, 33.556f, 0.8056f, 74.444f, 0.6611f, 0.0789f, 0.8667f, 1.8889f,
             0.4889f, 0.7222f, 1.5889f, 1.8889f, 1.1111f, 1.0222f, 0.8811f, 0.3889f, 0.6333f, 1.1111f}},
    {0.45f, {1.00f, 1.80f, 1.15f, 0.52f, 1.25f, 54, 0.50f, 0.68f, 1.6f, 0.60f, 46, 1.40f, 90, 0.80f, 0.11f, 1.6f, 3.2f, 0.80f, 1.4f, 3.0f, 2.0f, 2.1f, 1.8f, 0.92f, 0.5f, 0.8f, 1.25f}},
    {0.90f, {1.10f, 2.90f, 1.30f, 0.66f, 1.95f, 64, 0.65f, 0.52f, 3.0f, 1.00f, 54, 1.70f, 100, 1.00f, 0.14f, 2.3f, 4.2f, 1.10f, 2.1f, 4.4f, 2.6f, 2.9f, 2.4f, 1.00f, 1.0f, 1.6f, 1.60f}},
    {1.00f, {1.16f, 3.30f, 1.40f, 0.72f, 2.20f, 66, 0.72f, 0.48f, 3.4f, 1.15f, 56, 1.85f, 105, 1.00f, 0.15f, 2.5f, 4.5f, 1.15f, 2.3f, 4.8f, 2.6f, 3.1f, 2.6f, 1.00f, 1.2f, 1.9f, 1.75f}},
};
constexpr float kStill = 0.45f; // the scale's place with the motion off

// ---- the numbers that are not its strength (the approved clips' generators, holo10.py's frame() and colour.py's Show); the
// periods in seconds of the life's clock
constexpr float kBreathS = 5.5f, kBreathApart = 2.1f, kSwellS = 7.0f, kSwellApart = 0.37f, kBandS = 4.4f, kFringeS = 5.0f;
constexpr float kOwnLife = 0.5f; // the meters' cells and the white cores: half of it (a whole swing washes a meter out)
constexpr float kGlintU = 560, kGlintS = 10.0f, kGlintWhite = 0.55f; // (how far apart two glints are, u; how long one takes)
constexpr float kSlideS = 8.0f;
// a look's own calm motion (LifeHabit): whole up to here on the scale (a calm cruise, as kForces' second place), gone from there on
// (a ship thrown about, its third); a loose contact's two dips (s)
constexpr float kOwnFull = 0.20f, kOwnGone = 0.45f, kOwnShine = 0.35f;
constexpr float kBlinkDip = 0.07f, kBlinkUp = 0.06f;
struct Show
{
    int level;                // how intense it is: the sweep rule's order (OW's colour model: combat over danger over watched over
                              // travel; 0 calm). Our autopilot is half a step over what it flies in
    float sway, swayS;        // the colours' travel: how far (of the gradient's loop), its period
    float lines, glass;       // the lights' strength
    float secs, edge, windUp; // coming up to it: its wave's time, its edge's white, the extra travel behind it (out over 1 s)
};
constexpr Show kShows[kSits] = {
    {0, 0, 1, 1, 1, 1.3f, 0.60f, 0},                  // calm (its travel: the slide); its wave: the wheel's
    {0, 0, 1, 1, 1, 1.3f, 0.60f, 0},                  // autopilot: no situation of its own (LifeWear::ap)
    {1, 0.10f, 3.0f, 1, 1, 1.3f, 0.60f, 0.30f},       // travel
    {2, 0.06f, 6.0f, 1, 1, 1.3f, 0.50f, 0.10f},       // scanned
    {3, 0.10f, 6.0f, 1, 1, 1.2f, 0.85f, 0.25f},       // danger
    {4, 0.12f, 5.0f, 1, 0.9f, 1.0f, 1.00f, 0.50f},    // combat
    {0, 0, 1, 1, 1, 1.3f, 0.60f, 0},                  // damage: the hit's flash
    {0, 0, 1, 1, 1, 1.3f, 0.60f, 0},                  // good: its own clock below
    {0, 0, 1, 1, 1, 1.3f, 0.60f, 0},                  // news
};
constexpr float kDownS = 1.4f, kDownEdge = 0.5f; // a step down's wave: calmer, whatever it goes to
constexpr float kEdgeHit = 0.75f;                // Dark Mode's line whole under a hit, of its colour's light (the alarm red: 3.7 : 1 on black)
constexpr float kEdgeDeep = 0.7f;                // ... its least breathing in a look whose glass breathes
constexpr float kFlipS = 1.0f, kPlainS = 0.35f;  // a change back this soon is a plain fade; a plain fade's time
// (the generator's travel is along a smooth loop, the base look's gradient a line: the same farthest step of colour)
constexpr float kLoopToLine = 3.0f;
constexpr float kWheelTurnS = 12.0f, kWheelSat = 0.62f, kWheelHot = 0.95f, kWheelHotS = 1.2f, kWheelUnderGlass = 0.22f, kWheelUnderLines = 0.40f;
constexpr float kGoodS = 0.8f, kGoodRise = 0.18f, kGoodHold = 1.4f, kGoodFall = 1.2f, kGoodNear = 0.34f, kGoodSway = 0.15f;
constexpr float kRedS = 0.25f; // a hit's red over the screen, when none was there
// the glitching: what was lost (shares of the shield, the hull's twice) leaks away over kLossS; none of it under kLossFrom, all at
// kLossFull. A hit (kHitLoss lost since the one before, whatever the frame rate) tears for kHitPics pictures of kHitPicS each, the
// next no sooner than kHitApart after it - the words stand whole longer than torn; a blow's pictures are kBlowPicS each. The light
// drops out in every second picture, so each hit drops it once
constexpr float kLossFrom = 0.06f, kLossFull = 0.20f, kHitLoss = 0.01f;
constexpr float kHitPicS = 0.04f, kHitApart = 0.19f, kBlowPicS = 0.075f;
constexpr int kHitPics = 2;
constexpr float kSoft = 0.12f; // a front's soft width (of the way)
constexpr float kPi = 3.14159265f;

int Level(const LifeWear& w) { return 2 * kShows[w.sit].level + w.ap; }
float Ease(float x) { return x = std::max(0.0f, std::min(1.0f, x)), x * x * (3 - 2 * x); }
float Mixed(float a, float b, float t) { return a + (b - a) * t; }
float Wave(double t, double period, double phase = 0) { return static_cast<float>(sin(2 * 3.14159265358979 * fmod(t / period + phase, 1.0))); }

// ---- four points at a time (SSE2)
struct F4
{
    __m128 v;
    F4() : v(_mm_setzero_ps()) {}
    F4(__m128 x) : v(x) {}
    F4(float x) : v(_mm_set1_ps(x)) {}
};
F4 operator+(F4 a, F4 b) { return _mm_add_ps(a.v, b.v); }
F4 operator-(F4 a, F4 b) { return _mm_sub_ps(a.v, b.v); }
F4 operator*(F4 a, F4 b) { return _mm_mul_ps(a.v, b.v); }
F4 Min(F4 a, F4 b) { return _mm_min_ps(a.v, b.v); }
F4 Max(F4 a, F4 b) { return _mm_max_ps(a.v, b.v); }
F4 Abs(F4 a) { return _mm_and_ps(a.v, _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF))); }
F4 Sqrt(F4 a) { return _mm_sqrt_ps(a.v); }
F4 Floor(F4 a)
{
    const __m128 t = _mm_cvtepi32_ps(_mm_cvttps_epi32(a.v));
    return _mm_sub_ps(t, _mm_and_ps(_mm_cmpgt_ps(t, a.v), _mm_set1_ps(1)));
}
F4 Held(F4 a) { return Min(Max(a, 0.0f), 1.0f); }
F4 Ease(F4 a) { return a = Held(a), a * a * (F4(3) - F4(2) * a); }
F4 Bell(F4 a) // exp(-a^2), as (1 - a^2 / 16)^16
{
    F4 x = Max(F4(1) - a * a * F4(1 / 16.0f), 0.0f);
    x = x * x, x = x * x, x = x * x;
    return x * x;
}
struct L4
{
    F4 c[3];
};
L4 Set(const Light& l) { return {{F4(l.r), F4(l.g), F4(l.b)}}; }
L4 Mix(const L4& a, const L4& b, F4 k) { return {{a.c[0] + (b.c[0] - a.c[0]) * k, a.c[1] + (b.c[1] - a.c[1]) * k, a.c[2] + (b.c[2] - a.c[2]) * k}}; }
L4 White(const L4& a, F4 k) { return {{a.c[0] + (F4(1) - a.c[0]) * k, a.c[1] + (F4(1) - a.c[1]) * k, a.c[2] + (F4(1) - a.c[2]) * k}}; }

// how far a point lies from the screen's middle: 0 there, 1 in its corners, its four edges the same all along their middles
// (0.84) at every shape of screen - so a wave from the edges comes from all four
F4 Away(const LifeNow& n, F4 x, F4 y)
{
    F4 a = (x - F4(n.W / 2)) * F4(2 / n.W), b = (y - F4(n.H / 2)) * F4(2 / n.H);
    a = a * a, b = b * b;
    return Min(Sqrt(Sqrt(a * a + b * b)) * F4(0.8409f), 1.0f);
}
// a wave at points `away`: the share of them it has passed, its white edge, the glow after it (none of the two at its end)
void Front(const LifeForce& F, const LifeFront& f, F4 away, F4& in, F4& edge, F4& glow)
{
    if (f.plain || f.at >= 1)
        return in = F4(f.plain ? Ease(f.at) : 1.0f), edge = glow = F4(0.0f), void();
    // (out: quick through the empty middle, slower where the panels are; in: they come first, at one speed. It ends when the
    // last of the glow has left the screen)
    const float t = f.out ? 1 - (1 - f.at) * (1 - f.at) : f.at, p = -kSoft + t * (1 + kSoft + F.trail + F.edgeW);
    const F4 behind = F4(p) - (f.out ? away : F4(1) - away);
    in = Ease(behind * F4(1 / kSoft) + F4(0.5f));
    edge = F4(f.edge) * Bell(behind * F4(1 / F.edgeW));
    const F4 left = Held(F4(1) - behind * F4(1 / F.trail));
    glow = F4(0.5f + 0.5f * f.edge) * in * left * left;
}
struct Field4
{
    L4 line, glass;
    F4 lines, bodies; // their lights
};
Field4 FieldAt(const LifeField& f, F4 mix, const L4& wheel)
{
    F4 m = mix;
    if (f.sway != 0) // (along the gradient and back: no jump at its ends)
    {
        m = m + F4(f.sway);
        m = F4(1) - Abs(F4(1) - (m - F4(2) * Floor(m * F4(0.5f))));
    }
    if (f.slide > 0)
        m = m + F4(f.slide) * (F4(1) - F4(2) * m);
    Field4 o;
    o.line = o.glass = Mix(Set(f.from), Set(f.to), m);
    if (f.ap)
        o.line = Mix(o.line, wheel, F4(f.calm ? 1.0f : kWheelUnderLines)), o.glass = Mix(o.glass, wheel, F4(f.calm ? 1.0f : kWheelUnderGlass));
    o.lines = F4(f.lines), o.bodies = F4(f.glass);
    return o;
}
// the share of each thing worn that shows at a point, the waves laid one over the other
void Shares(const LifeNow& n, float x, float y, float (&share)[kLifeWorn])
{
    const F4 away = Away(n, F4(x), F4(y));
    share[0] = 1;
    for (int i = 1; i < n.n; ++i)
    {
        F4 in, edge, glow;
        Front(n.force, n.worn[i].front, away, in, edge, glow);
        const float k = _mm_cvtss_f32(in.v);
        for (int j = 0; j < i; ++j)
            share[j] *= 1 - k;
        share[i] = k;
    }
}
LifeForce ForceAt(float hectic)
{
    constexpr int n = sizeof(LifeForce) / sizeof(float), last = sizeof kForces / sizeof kForces[0] - 1;
    static_assert(sizeof(LifeForce) == n * sizeof(float) && std::is_trivially_copyable_v<LifeForce>);
    int i = 0;
    while (i < last - 1 && hectic > kForces[i + 1].at)
        ++i;
    const float k = std::max(0.0f, std::min(1.0f, (hectic - kForces[i].at) / (kForces[i + 1].at - kForces[i].at)));
    float a[n], b[n];
    memcpy(a, &kForces[i].force, sizeof a), memcpy(b, &kForces[i + 1].force, sizeof b);
    for (int q = 0; q < n; ++q)
        a[q] = Mixed(a[q], b[q], k);
    LifeForce f;
    return memcpy(&f, a, sizeof f), f;
}
// the arch's rows as they count now, each 0 .. 1, < 0: it does not (not known; a broken shield; the engine's meter while it shows
// something else than the afterburner's fuel; the weapon energy with its band off). The one place that says so
void RowShares(const Model& m, float (&share)[kArchRows])
{
    const Own& o = m.own;
    auto known = [](const Fact<float>& f, bool counts) { return counts && f.Has() && std::isfinite(f.v) ? f.v : -1.0f; };
    share[kRowShield] = known(o.shield, !ShieldBroken(o)), share[kRowHull] = known(o.hull, true);
    share[kRowEngine] = known(o.boost, o.engine.Has() && o.engine.v == kEngBurner), share[kRowPower] = known(o.power, m.given.energyBand);
}
} // namespace

void LifeStep(const Model& m, const uint32_t (&ends)[kSits][2], float heat, uint32_t alarm, float hectic, LifeCarry& c, LifeNow& now, const EdgesLook* edges, const LifeHabit& own,
              float edge)
{
    const double t = m.given.t;
    if (!(t >= c.t)) // (a clock gone back, or not a number: nothing remembered)
        c = LifeCarry();
    const int motion = m.given.motion;
    const bool full = motion == 0;
    // ---- the scale: whole; its light alone, over half of it (in steps no eye sees, so a ship at rest writes nothing); still
    const float scale = full ? hectic : motion == 1 ? roundf(hectic * 64) / 128 : kStill;
    const LifeForce F = ForceAt(scale);
    const bool gap = !(t - c.t <= 1); // (the first frame, or none for a second)
    const float dt = c.t > -1e300 ? static_cast<float>(std::min(1.0, t - c.t)) : 0.0f;
    c.life = c.t > -1e300 ? c.life + dt * F.tempo : t; // (the first frame: from the model's clock, so its still is the moment asked)
    LifeWear w;
    w.sit = m.given.situation >= 0 && m.given.situation < kSits ? m.given.situation : kSitCalm;
    w.ap = m.situation.autopilot.Has() && m.situation.autopilot.v;
    // ---- what is worn: each wave on its way moves on, a change lays a step over the one before
    for (int i = 1; i < c.n; ++i)
    {
        LifeCarry::Step& s = c.worn[i];
        const float secs = s.plain || !full ? kPlainS : (s.out ? kShows[s.wear.sit].secs : kDownS) / F.pace;
        s.way = motion >= 2 ? 1.0f : std::min(1.0f, s.way + dt / secs);
    }
    c.goodWay = std::min(1.0f, c.goodWay + dt * F.pace / kGoodS);
    if (!c.n)
        c.n = 1, c.worn[0] = LifeCarry::Step(), c.worn[0].wear = c.before = w;
    else if (const LifeCarry::Step top = c.worn[c.n - 1]; !(w == top.wear))
    {
        if (c.n == kLifeWorn)
            std::copy(c.worn + 1, c.worn + kLifeWorn, c.worn), --c.n;
        LifeCarry::Step& s = c.worn[c.n++];
        s.wear = w, s.at = t, s.way = motion >= 2 ? 1.0f : 0.0f;
        s.out = Level(w) > Level(top.wear), s.plain = !full || (w == c.before && t - top.at < kFlipS);
        if (w.ap && !top.wear.ap)
            c.apAt = t;
        c.before = top.wear;
    }
    for (int i = c.n - 1; i > 0; --i) // (one that has come whole hides all before it)
        if (c.worn[i].way >= 1)
        {
            std::copy(c.worn + i, c.worn + c.n, c.worn), c.n -= i;
            break;
        }
    if (m.situation.good.Has() && m.situation.good.v > 0)
        c.goodAt = t, c.goodWay = 0;
    if (heat > 0 && !c.red)
        c.redAt = t;
    c.red = heat > 0, c.t = t;

    now = LifeNow();
    now.W = static_cast<float>(std::max(1, m.given.W)), now.H = static_cast<float>(std::max(1, m.given.H));
    now.life = c.life, now.scale = scale, now.force = F, now.moves = full, now.still = motion >= 2;
    if (const float k = full ? 1 - Ease((scale - kOwnFull) / (kOwnGone - kOwnFull)) : 0.0f; k > 0) // (the rest of it stands for every strength)
    {
        LifeHabit& h = now.own = own;
        if (edge > 0 && h.deep > 0) // (Dark Mode: a breathing of the glass is seen on one thin line alone)
            h.deep = std::max(h.deep, kEdgeDeep);
        for (float* v : {&h.breath, &h.swell, &h.band, &h.glint, &h.slide})
            *v = Mixed(1, *v, k);
        for (float* v : {&h.line, &h.glass, &h.deep, &h.blink})
            *v *= k;
    }
    if (now.edge = edge; edge > 0) // (Dark Mode: what crossed the glass crosses the line)
        now.own.line = std::max(now.own.line, now.own.glass), now.own.glass = 0;
    // (Hit effects, the one read of the setting: LifeNow::fx)
    now.fx = m.given.flashes >= 0 && m.given.flashes <= 1 ? m.given.flashes : 1.0f;
    auto ago = [&](double at) { return static_cast<float>(std::min(1e6, t - at)); };
    now.n = c.n;
    for (int i = 0; i < c.n; ++i)
    {
        const LifeCarry::Step& s = c.worn[i];
        const Show& k = kShows[s.wear.sit];
        LifeField& f = now.worn[i].field;
        now.worn[i].wear = s.wear;
        f.from = LightOfRgb(ends[s.wear.sit][0]), f.to = LightOfRgb(ends[s.wear.sit][1]), f.lines = k.lines, f.glass = k.glass, f.ap = s.wear.ap;
        f.calm = k.level == 0;
        if (full && f.calm)
            f.slide = F.slide * now.own.slide * (0.5f - 0.5f * Wave(c.life, kSlideS, 0.25));
        else if (full)
        {
            const float left = s.out && !s.plain ? 1 - std::min(1.0f, ago(s.at)) : 0.0f;
            f.sway = kLoopToLine * (F.sway * k.sway * Wave(c.life, k.swayS) + F.windUp * k.windUp * left * left * left);
        }
        if (i)
            now.worn[i].front = {s.way, s.out ? k.edge : kDownEdge, s.plain, s.out};
    }
    now.wheelTurn = full ? static_cast<float>(fmod(c.life / kWheelTurnS, 1.0)) : 0.0f;
    now.wheelSat = kWheelSat + (full && w.ap ? (kWheelHot - kWheelSat) * std::max(0.0f, 1 - ago(c.apAt) / kWheelHotS) * now.fx : 0.0f); // (its hot at the flashes' share)
    if (const float g = ago(c.goodAt); g >= 0 && g < kGoodHold + kGoodFall)
    {
        now.good = F.goodK * (motion >= 2 ? (g < kGoodHold ? 1.0f : 0.0f) : g < kGoodHold ? (full ? 1.0f : Ease(g / kGoodRise)) : 1 - Ease((g - kGoodHold) / kGoodFall)) * now.fx; // (at the flashes' share)
        now.goodFront = {full ? c.goodWay : 1.0f, kDownEdge, false, false};
        now.goodNear = full ? Ease(heat / 0.3f) : 0.0f; // (under fire round the ship alone)
        now.goodField.from = LightOfRgb(ends[kSitGood][0]), now.goodField.to = LightOfRgb(ends[kSitGood][1]);
        now.goodField.sway = full ? kLoopToLine * kGoodSway * g : 0.0f;
    }
    // (a hit's red over the panels at the flashes' share)
    now.heat = std::max(0.0f, std::min(1.0f, heat)) * now.fx, now.alarm = LightOfRgb(alarm);
    now.heatFront = {full ? std::min(1.0f, ago(c.redAt) / kRedS) : 1.0f, 1, false, true};
    // ---- the glitching (LifeNow::glitch)
    const Own& o = m.own;
    const float shield = o.shield.Has() && std::isfinite(o.shield.v) ? o.shield.v : -1, hull = o.hull.Has() && std::isfinite(o.hull.v) ? o.hull.v : -1;
    if (gap) // (a load, a launch: the ship as it is now, nothing of it lost under fire; as PatternFlow's)
        c.shield = c.hull = -1, c.gone = -1, c.loss = c.lost = 0, c.hullHits = c.shieldHits = hud2bars::BandHits();
    const float fell = (c.shield >= 0 && shield >= 0 ? std::max(0.0f, c.shield - shield) : 0.0f) + (c.hull >= 0 && hull >= 0 ? 2 * std::max(0.0f, c.hull - hull) : 0.0f);
    auto blow = [&](float strong, float secs) { c.blow = strong, c.blowS = secs, c.blowAt = t, ++c.tears; };
    const float leak = expf(-dt / hud2bars::kLossS);
    const bool hullHit = c.hullHits.Step(c.hull, hull, dt), shieldHit = c.shieldHits.Step(c.shield, shield, dt);
    c.loss = c.loss * leak + fell, c.lost += fell;
    if (c.lost >= kHitLoss && t - c.hitAt >= kHitApart)
        c.hit = Ease((c.loss - kLossFrom) / (kLossFull - kLossFrom)), c.hitAt = t, c.lost = 0, ++c.tears;
    const bool down = ShieldBroken(o); // (a broken shield's value climbs as it is rebuilt)
    if (down && !c.down && c.shield >= 0) // (it breaks)
        blow(1.5f, 0.45f);
    c.down = down;
    // (the weapons off the ship, and one still listed in its last frame, at health 0: docs\game\ships_equipment.md)
    int gone = static_cast<int>(m.weapons.gone.size());
    for (const Gun& g : m.weapons.guns)
        gone += g.health.Has() && g.health.v <= 0;
    for (const Launcher& l : m.weapons.launchers)
        gone += l.health.Has() && l.health.v <= 0;
    if (c.gone >= 0 && gone > c.gone)
        blow(1.3f, 0.35f), c.goneAt = t;
    const bool generator = GeneratorGone(m) >= 0;
    if (generator && !c.generator && GeneratorGone(m) < 1 && !gap)
        blow(1.5f, 1.2f);
    c.shield = shield, c.hull = hull, c.gone = gone, c.generator = generator;
    // ---- the arch's one beat (h2_archnews.h): what is low, in which rows, and what goes with it
    if (gap)
        c.arch = ArchBeat();
    {
        BeatIn b;
        b.t = t, b.dt = dt, b.down = ShieldDown(o), b.hit = hullHit || shieldHit, b.hullHit = hullHit, b.breakS = kRimWake.brkLen;
        RowShares(m, b.share);
        auto young = [&](int kind) { const Fact<float>& s = m.edges.gauge[kind].since; return s.Has() && s.v < edges->callS; };
        b.plateHz = edges && (young(kGaugeShield) || young(kGaugeHull)) ? edges->beatHz : 0.0f;
        b.held = generator && GeneratorGone(m) < kRowBurnS + kRimInS + 2;
        b.still = !full || !(now.fx > 0), b.fx = now.fx, b.atOnce = now.still;
        c.arch.Step(b);
        now.arch = &c.arch, now.weaponAt = c.goneAt;
    }
    if (full)
    {
        const float b = ago(c.blowAt), h = ago(c.hitAt);
        now.blow = b < c.blowS;
        now.picture = static_cast<int>((now.blow ? b / kBlowPicS : h / kHitPicS) + 0.01f);
        if (now.blow)
            now.glitch = c.blow * (1 - 0.35f * now.picture * kBlowPicS / c.blowS) * now.fx; // (by the picture: one is made once)
        else if (now.picture < kHitPics)
            now.glitch = c.hit * (1 - 0.4f * now.picture) * now.fx;
        if (!(now.glitch > 0.02f))
            now.glitch = 0, now.blow = false;
        now.tick = (c.tears & 0xFFFF) * 32 + std::min(31, now.picture);
        now.drops = now.glitch > 0 && now.picture % 2 == 0;
    }
    now.weaponFlash = now.Flash(ago(c.goneAt), {0.05f, 0.35f});
}

// ---- every other ship's low bars
const LowBars::One* LowBars::Of(uint64_t bar) const
{
    for (const One& o : who)
        if (bar && o.ship == (bar & ~uint64_t{1}))
            return flies && o.at[bar & 1].low && o.at[bar & 1].last > 0 ? &o : nullptr;
    return nullptr;
}
void LowBars::Ship(uint64_t shield, float shieldShare, float hullShare, float dt)
{
    if (!shield)
        return;
    One *own = nullptr, *room = &who[0]; // (`room`: a free place, else the one longest unseen)
    for (One& o : who)
        if (o.ship == shield)
            own = &o;
        else if (o.seen < room->seen)
            room = &o;
    const float share[2] = {std::min(1.0f, shieldShare), std::min(1.0f, hullShare)};
    if (shieldShare < 0 && hullShare < 0) // (neither read now)
        return;
    const bool low = std::any_of(share, share + 2, [](float v) { return v >= 0 && hud2bars::Low(false, v); });
    if (!own && !low)
        return;
    if (!own)
        own = room, *own = One(), own->ship = shield;
    if (own->seen == t) // (one ship, one step a frame)
        return;
    own->seen = t;
    bool hit = false;
    float least = 2;
    for (int k = 0; k < 2; ++k)
    {
        hud2bars::LowBar& b = own->at[k];
        const bool was = b.low;
        hit = own->hits[k].Step(b.last, share[k], dt) || hit;
        b.Step(share[k], t, dt);
        hit = hit || (b.low && !was); // (it is low from this frame: lit at once, as a hit's beat)
        if (b.Warns(t) && share[k] > 0)
            least = std::min(least, share[k]);
    }
    if (!own->at[0].low && !own->at[1].low)
        return void(*own = One());
    own->rate = least <= 1 ? hud2bars::Rate(least) : 0.0f;
    own->beat.Step(own->rate, t, dt, hit);
}
void LowBars::Step(const Model& m, const LifeNow& life)
{
    if (!(m.given.t >= t)) // (a clock gone back, or not a number)
        *this = LowBars();
    const float dt = t > -1e300 ? static_cast<float>(std::min(0.25, m.given.t - t)) : 0.0f;
    if (flies && m.given.t == t)
        return; // (the same frame again)
    t = m.given.t, flies = m.given.scene == kSceneFlight, still = !life.moves || !(life.fx > 0), atOnce = life.still, fx = life.fx;
    if (!flies)
        return;
    const auto of = [](const Fact<float>& f) { return f.Has() && std::isfinite(f.v) ? std::max(0.0f, f.v) : -1.0f; };
    const uint32_t target = m.target.id.Has() ? m.target.id.v : 0;
    Ship(LowKey(target, false, kLowTarget), of(m.target.shield), of(m.target.hull), dt);
    for (const std::vector<Contact>* list : {&m.contacts, &m.allies})
        for (const Contact& c : *list)
            if (c.id.Has() && c.id.v != target) // (the target's own read is the newer: the list's comes less often)
                Ship(LowKey(c.id.v, false), of(c.shield), of(c.hull), dt);
    Ship(kLowProtected & ~uint64_t{1}, -1, of(m.edges.nn.protect), dt);
}
float LowBars::Light(uint64_t bar) const
{
    const One* const o = Of(bar);
    if (!o || !o->at[bar & 1].Warns(t))
        return 0;
    const hud2bars::LowBar& b = o->at[bar & 1];
    const float beat = o->beat.count % hud2bars::EveryBeat(o->rate, b.last) == 0 ? o->beat.light : 0.0f;
    return hud2bars::LowLight(beat, b.Depth(atOnce), still, fx);
}

float LifeNow::Chance(int id, int k) const
{
    uint32_t x = static_cast<uint32_t>(tick) * 0x9E3779B1u ^ static_cast<uint32_t>(id) * 0x85EBCA77u ^ static_cast<uint32_t>(k) * 0xC2B2AE3Du;
    x ^= x >> 15, x *= 0x2C1B3C6Du, x ^= x >> 12, x *= 0x297A2D39u, x ^= x >> 15;
    return static_cast<float>(x >> 8) / 16777216.0f;
}

void LifeLight(const LifeNow& n, const LifeBox& b, const float* px, const float* py, int count, const LifeOut& out)
{
    // ---- the element's own calm life this moment
    const float h = b.y1 - b.y0, u = b.u;
    const LifeForce& F = n.force;
    const LifeHabit& own = n.own;
    float all = 1, dip = 1, breath = 0, swellY = 0, bandY = 0, glintAt = 0, deepNow = 1;
    float wx = 0, wy = 0, ownAt = 0, ownLine = 0, ownGlass = 0; // (the look's own light)
    if (n.moves)
    {
        all = 1 + 0.02f * Wave(n.life, 1) + 0.012f * Wave(n.life, 1 / 1.5);
        breath = 1 + F.breath * own.breath * Wave(n.life, kBreathS, kBreathApart * b.phase / (2 * kPi));
        if (own.line > 0 || own.glass > 0) // (its light: where it stands on its way across the box, from outside it to outside it)
        {
            const float way = own.way * kPi / 180, far = 1.5f * own.wide * u;
            wx = cosf(way), wy = sinf(way);
            const float lo = std::min(wx * b.x0, wx * b.x1) + std::min(wy * b.y0, wy * b.y1), hi = std::max(wx * b.x0, wx * b.x1) + std::max(wy * b.y0, wy * b.y1);
            float at = static_cast<float>(fmod(n.life / own.every + own.apart * b.phase, 1.0)) / (1 - own.rest);
            if (at < 1)
            {
                // (in steps: it stands at the middle of each, all of them on the box)
                ownAt = own.steps >= 1 ? lo + (floorf(at * own.steps) + 0.5f) / own.steps * (hi - lo) : lo - far + at * (hi - lo + 2 * far);
                ownLine = own.line, ownGlass = own.glass;
            }
        }
        deepNow = 1 + own.deep * Wave(n.life, own.deepS, 0.09 * b.phase);
        if (own.blink > 0) // (a loose contact: two short dips, at a moment of its own each time)
        {
            const double turn = n.life / own.blinkS + kSwellApart * b.phase;
            const uint32_t nth = static_cast<uint32_t>(static_cast<int64_t>(floor(turn))) * 0x9E3779B1u ^ static_cast<uint32_t>(b.phase) * 0x85EBCA77u;
            const float from = static_cast<float>((nth ^ nth >> 15) % 1000) / 1000 * (own.blinkS - 3 * (kBlinkDip + kBlinkUp));
            const float s = static_cast<float>(turn - floor(turn)) * own.blinkS - from;
            if ((s >= 0 && s < kBlinkDip) || (s >= kBlinkDip + kBlinkUp && s < 2 * kBlinkDip + kBlinkUp))
                (n.edge > 0 ? dip : all) *= 1 - own.blink;
        }
        const float far = 2 * F.swellW; // (it starts and ends this far out of the element, at the bell's foot)
        swellY = b.y1 + far * u - static_cast<float>(fmod(n.life / kSwellS + kSwellApart * b.phase, 1.0)) * (h + 2 * far * u);
        bandY = static_cast<float>(fmod(n.life / kBandS, 1.0)) * (n.H + 200 * u) - 100 * u;
        glintAt = static_cast<float>(fmod(n.life / kGlintS, 1.0));
    }
    const float w = std::max(1.0f, b.x1 - b.x0);
    const L4 alarm = Set(n.alarm);
    bool wheels = b.wheel > 0;
    for (int i = 0; i < n.n; ++i)
        wheels = wheels || n.worn[i].wear.ap;
    // (a light that clamps the screen's white anyway stays in one coat, h2_light.h kOneCoat: each channel held there, so the
    // glint still turns the line white; only what a show adds goes past it)
    const F4 rest(LightMap::kOneCoat), most(LightMap::kMost);
    const float pale = b.even > 0 ? 0.0f : 1.0f; // (the waves whiten a line: white-hot on a panel's, only grey on a faint one)
    for (int i = 0; i < count; i += 4)
    {
        const F4 x = _mm_loadu_ps(px + i), y = _mm_loadu_ps(py + i);
        const F4 mix = Held((x - F4(b.x0)) * F4(1 / w)), away = Away(n, x, y);
        // ---- the colour
        L4 wheel;
        if (wheels)
        {
            F4 hue = (x - F4(b.x0)) * F4((b.wheel > 0 ? b.wheel : 1.0f) / w) + F4(n.wheelTurn + 4); // (the whole wheel across the element, the same on each)
            hue = (hue - Floor(hue)) * F4(6);
            for (int c = 0; c < 3; ++c)
            {
                F4 k = hue + F4(static_cast<float>(5 - 2 * c));
                k = k - F4(6) * Floor(k * F4(1 / 6.0f));
                wheel.c[c] = F4(1) - F4(n.wheelSat) * (F4(1) - Held(Min(k, F4(4) - k)));
            }
        }
        Field4 f = FieldAt(n.worn[0].field, mix, wheel);
        F4 hot(0.0f), trail(0.0f); // the waves' edges and glows over this point
        auto lay = [&](const LifeFront& front, F4& in) {
            F4 edge, glow;
            Front(F, front, away, in, edge, glow);
            hot = Max(hot, edge), trail = Max(trail, glow);
        };
        for (int s = 1; s < n.n; ++s)
        {
            const Field4 o = FieldAt(n.worn[s].field, mix, wheel);
            F4 in;
            lay(n.worn[s].front, in);
            f.line = Mix(f.line, o.line, in), f.glass = Mix(f.glass, o.glass, in);
            f.lines = f.lines + (o.lines - f.lines) * in, f.bodies = f.bodies + (o.bodies - f.bodies) * in;
        }
        if (b.wheel > 0)
            f.line = wheel, f.glass = Mix(f.glass, wheel, F4(kWheelUnderGlass));
        if (n.good > 0)
        {
            const Field4 g = FieldAt(n.goodField, mix, wheel);
            F4 in, edge, glow;
            Front(F, n.goodFront, away, in, edge, glow);
            const F4 dx = x - F4(n.W / 2), dy = (y - F4(n.H)) * F4(1.4f); // (round the ship: the middle of the lower edge)
            const F4 ship = Sqrt(dx * dx + dy * dy) * F4(1 / sqrtf(n.W * n.W / 4 + 1.96f * n.H * n.H));
            const F4 here = F4(1) - F4(n.goodNear) * (F4(1) - Ease((F4(kGoodNear) - ship) * F4(1 / kSoft) + F4(0.5f)));
            in = in * here * F4(n.good), hot = Max(hot, edge * here), trail = Max(trail, glow * here);
            f.line = Mix(f.line, g.line, in), f.glass = Mix(f.glass, g.line, in);
        }
        F4 red(0.0f);
        if (n.heat > 0)
        {
            lay(n.heatFront, red), red = red * F4(n.heat);
            f.line = Mix(f.line, alarm, red), f.glass = Mix(f.glass, alarm, red);
        }
        f.line = White(f.line, F4(0.8f * pale) * hot);
        // ---- the light
        F4 life(F.light), deep(1.0f), glint(0.0f), moreOwn(1.0f); // (`moreOwn`: the look's own light on the lines)
        if (n.moves)
        {
            const F4 swell = Bell((y - F4(swellY)) * F4(1 / (F.swellW * u))), band = Bell((y - F4(bandY)) * F4(1 / (F.bandW * u)));
            life = F4(F.light * all) * (F4(breath) + F4(F.swell * own.swell) * swell) * (F4(1) + F4(F.band * own.band) * band);
            deep = F4(F.dim * deepNow) * (F4(1) + F4(F.body * own.swell) * swell);
            F4 shine = F4(F.shine) * Max(swell * F4(own.swell), band * F4(F.band / F.swell * own.band));
            if (ownLine > 0 || ownGlass > 0)
            {
                const F4 mine = Bell((x * F4(wx) + y * F4(wy) - F4(ownAt)) * F4(1 / (own.wide * u)));
                deep = deep * (F4(1) + F4(ownGlass) * mine), shine = Max(shine, F4(kOwnShine * ownLine) * mine);
                moreOwn = F4(1) + F4(ownLine) * mine;
            }
            f.line = White(f.line, F4(pale) * shine);
            const F4 d = (x * F4(0.8f) + y * F4(0.6f)) * F4(1 / (kGlintU * u)) + F4(1 - glintAt);
            glint = F4(F.glint * own.glint) * Bell((d - Floor(d) - F4(0.5f)) * F4(kGlintU / F.glintW));
        }
        const F4 glass = f.bodies * life * deep;
        life = life * moreOwn;
        // (Dark Mode: its black glass shows no breathing, so its line does - from its own strength up: under it a barely visible line is gone,
        // the Corsairs' for half of every breath; a loose contact's short dips go under it)
        const F4 line = n.edge > 0 ? f.lines * Max(life * F4(deepNow), F4(1)) * F4(dip) : f.lines * life;
        // (Dark Mode's line is a hit's one light: from its share to kEdgeHit of the whole)
        const F4 moreLine = F4(1) + F4(F.edgeLines) * hot + F4(F.trailLines) * trail + F4(n.edge > 0 ? std::max(F.hitLines, kEdgeHit / n.edge - 1) : F.hitLines) * red;
        const F4 moreGlass = F4(1) + F4(F.edgeGlass) * hot + F4(F.trailGlass) * trail + F4(F.hitGlass) * red;
        // (a body keeps its hue however bright: held by its strongest channel; under the words never past bodyMost)
        const F4 full = Max(F4(0.01f), Max(f.glass.c[0], Max(f.glass.c[1], f.glass.c[2])));
        const F4 body = Min(Min(full * glass, rest) * moreGlass, F.bodyMost) * F4(_mm_div_ps(_mm_set1_ps(1), full.v));
        for (int c = 0; c < 3; ++c)
        {
            const F4 spot = glint * (f.line.c[c] * F4(1 - kGlintWhite * pale) + F4(kGlintWhite * pale));
            _mm_storeu_ps(out.line[c] + i, Min(Min(f.line.c[c] * line + spot, rest) * moreLine, most).v);
            _mm_storeu_ps(out.glass[c] + i, (f.glass.c[c] * body).v);
        }
        if (b.even > 0) // (its strongest channel toward 1, the others with it: LifeBox::even)
        {
            const F4 l[3] = {_mm_loadu_ps(out.line[0] + i), _mm_loadu_ps(out.line[1] + i), _mm_loadu_ps(out.line[2] + i)};
            const F4 top = Max(F4(0.01f), Max(l[0], Max(l[1], l[2])));
            const F4 k = (top + (F4(1) - top) * F4(b.even)) * F4(_mm_div_ps(_mm_set1_ps(1), top.v));
            for (int c = 0; c < 3; ++c)
                _mm_storeu_ps(out.line[c] + i, (l[c] * k).v);
        }
        // (never past one coat: a meter's cells stay readable, and their runs are not drawn again)
        _mm_storeu_ps(out.own + i, Min(f.lines * (F4(1) + (life - F4(1)) * F4(kOwnLife)) * (F4(1) + F4(0.5f) * Max(hot, trail)), rest).v);
    }
}

void LifeEnds(const LifeNow& n, const uint32_t (&ends)[kSits][2], const LifeBox& b, uint32_t (&out)[2])
{
    float share[kLifeWorn];
    Shares(n, (b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2, share);
    for (int e = 0; e < 2; ++e)
        out[e] = ends[n.worn[0].wear.sit][e];
    float held = share[0];
    for (int i = 1; i < n.n; ++i) // (the shares as one mix after the other; in quarters)
    {
        held += share[i];
        const float k = held > 0 ? roundf(4 * share[i] / held) / 4 : 0.0f;
        for (int e = 0; e < 2; ++e)
            out[e] = k >= 1 ? ends[n.worn[i].wear.sit][e] : k <= 0 ? out[e] : Mix(out[e], ends[n.worn[i].wear.sit][e], k);
    }
}

// all that LifeLight reads (h2_light.h Write's key): with nothing moving, reduced motion's, the same from frame to frame
static uint64_t KeyOf(const LifeNow& n, const LifeBox& b)
{
    Hash h;
    auto light = [&](const Light& l) { h.F(l.r).F(l.g).F(l.b); };
    auto field = [&](const LifeField& f) { light(f.from), light(f.to), h.F(f.slide).F(f.sway).F(f.lines).F(f.glass).I(f.ap).I(f.calm); };
    auto front = [&](const LifeFront& f) { h.F(f.at).F(f.edge).I(f.plain).I(f.out); };
    h.F(b.x0).F(b.y0).F(b.x1).F(b.y1).F(b.u).I(b.phase).F(b.even).F(n.W).F(n.H).F(n.scale).I(n.moves).Bytes(n.moves ? &n.life : nullptr, n.moves ? sizeof n.life : 0).Bytes(&n.own, sizeof n.own).I(n.n);
    for (int i = 0; i < n.n; ++i)
        field(n.worn[i].field), front(n.worn[i].front);
    h.F(n.wheelTurn).F(n.wheelSat).F(n.good).F(n.heat);
    if (n.good > 0)
        field(n.goodField), front(n.goodFront), h.F(n.goodNear);
    if (n.heat > 0)
        light(n.alarm), front(n.heatFront);
    if (n.glitch > 0 && !b.whole)
        h.F(n.glitch).I(n.tick).I(n.drops);
    for (int k = 0; k < 4 && b.part; ++k)
        h.F(b.own[k]);
    return h.F(b.flash).F(b.wheel).F(n.edge).h;
}

// a row of an element's sheet (`at` 0..1 down it) as the glitching leaves it: this picture's drop of the whole, a dark line and a
// bright one across; its white flash over that
static void Broken(const LifeNow& n, const LifeBox& b, float at, float* (&p)[kLightKinds][3])
{
    float all = 1, hot = 1;
    if (n.glitch > 0 && !b.whole)
    {
        const float g = std::min(1.0f, n.glitch);
        if (n.drops && n.Chance(b.phase, 1) < 0.7f * g)
            all = 1 - 0.45f * g; // (darker, never dark)
        if (fabsf(at - n.Chance(b.phase, 2)) < 0.07f)
            all *= 1 - 0.8f * g;
        if (fabsf(at - n.Chance(b.phase, 3)) < 0.05f)
            hot = 1 + 0.9f * g;
    }
    if (all == 1 && hot == 1 && !(b.flash > 0))
        return;
    for (int i = 0; i < kCols; ++i)
        for (int c = 0; c < 3; ++c)
        {
            float &line = p[kLightLine][c][i], &glass = p[kLightGlass][c][i];
            // (the bright line in one coat: a second costs draws; the white flash, a third of a second, may)
            line = std::min(LightMap::kMost, std::min(line * all * hot, std::max(line, LightMap::kOneCoat)) + b.flash * 1.2f), glass = std::min(LightMap::kOneCoat, glass * all * hot + b.flash * 0.4f);
            p[kLightOwn][c][i] *= all;
        }
}

// where the element's sheet lies: its box, `pad` round it
static LightPlace PlaceOf(const LifeBox& b, float pad)
{
    return b.part ? LightPlace::Box(b.own[0] - pad, b.own[1] - pad, b.own[2] + pad, b.own[3] + pad) : LightPlace::Box(b.x0 - pad, b.y0 - pad, b.x1 + pad, b.y1 + pad);
}

bool WriteLife(LightMap& map, int id, const LifeBox& box, const LifeNow& now)
{
    const float pad = kReach * box.u;
    const LightPlace at = PlaceOf(box, pad);
    if (!map.Open(id, kCols, kRows, kLightAll, at))
        return false;
    float x[kCols], y[kCols];
    for (int i = 0; i < kCols; ++i)
        x[i] = at.x0 + (at.x1 - at.x0) * i / (kCols - 1);
    map.WriteRows(id, [&](int row, float* (&p)[kLightKinds][3]) {
        const float at1 = at.y0 + (at.y1 - at.y0) * row / (kRows - 1);
        std::fill(y, y + kCols, at1);
        LifeLight(now, box, x, y, kCols,
                  {{p[kLightLine][0], p[kLightLine][1], p[kLightLine][2]}, {p[kLightGlass][0], p[kLightGlass][1], p[kLightGlass][2]}, p[kLightOwn][0]});
        std::copy(p[kLightOwn][0], p[kLightOwn][0] + kCols, p[kLightOwn][1]);
        std::copy(p[kLightOwn][0], p[kLightOwn][0] + kCols, p[kLightOwn][2]);
        Broken(now, box, box.part ? (at1 - box.y0 + pad) / std::max(1.0f, box.y1 - box.y0 + 2 * pad) : static_cast<float>(row) / (kRows - 1), p);
    }, KeyOf(now, box));
    return true;
}

bool WriteFringe(LightMap& map, int id, const LifeBox& box, const LifeNow& now)
{
    constexpr int C = 12, R = 12;
    const LightPlace at = PlaceOf(box, 0);
    if (!map.Open(id, C, R, LightBit(kLightLine) | LightBit(kLightGlass), at))
        return false;
    LifeNow still = now; // (its own light: the fringe's, not the breath's)
    still.moves = false;
    const float k = now.moves ? (0.75f + 0.25f * Wave(now.life, kFringeS)) : 0.75f;
    float share[kLifeWorn], prism = 0; // (how much of the autopilot's shows at the element's middle)
    Shares(now, (box.x0 + box.x1) / 2, (box.y0 + box.y1) / 2, share);
    for (int i = 0; i < now.n; ++i)
        prism += now.worn[i].wear.ap ? share[i] : 0.0f;
    constexpr float kPale = 0.45f, kPrism[2][3] = {{1.0f, 0.06f, 0.22f}, {0.05f, 0.42f, 1.0f}};
    float x[C], y[C], own[C], glass[3][C];
    for (int i = 0; i < C; ++i)
        x[i] = at.x0 + (at.x1 - at.x0) * i / (C - 1);
    map.WriteRows(id, [&](int row, float* (&p)[kLightKinds][3]) {
        std::fill(y, y + C, at.y0 + (at.y1 - at.y0) * row / (R - 1));
        LifeLight(still, box, x, y, C, {{p[kLightGlass][0], p[kLightGlass][1], p[kLightGlass][2]}, {glass[0], glass[1], glass[2]}, own});
        for (int c = 0; c < 3; ++c)
            for (int i = 0; i < C; ++i)
            {
                const float line = p[kLightGlass][c][i];
                p[kLightLine][c][i] = std::min(LightMap::kOneCoat, k * Mixed(line * (1 - kPale) + own[i] * kPale, kPrism[0][c] * own[i], prism));
                p[kLightGlass][c][i] = std::min(LightMap::kOneCoat, k * Mixed(line, kPrism[1][c] * own[i], prism));
            }
    }, KeyOf(now, box));
    return true;
}
} // namespace h2
