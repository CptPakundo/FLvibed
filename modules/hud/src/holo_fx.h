// The holographic reticle's arch (GitHub 86): its drawing rules as numbers - the recharge glow's blue, the flash
// language on the arch's outline (the alarm, the restore, the news; the heat under fire; the hull's tint; the empty
// shield band's beat), the fill's colour run to the state red, the ship circle's level, the row under the arch and the
// crown's solve. Taken from round 19f of the arch's design (tag proto-arch-19f, its proto86_fx.h after the effect
// reader, which is core\game\alefx.h); the round headings below name the audits each rule was judged in.
// Pure: numbers in, numbers out - no game, no device, no file, no clock, no state of its own (each state machine is the
// caller's member, stepped by the caller's dt), so the arch's builder (reticle_view), the design bench and the unit
// tests (tests\unit\holo_fx_test.cpp) get the same values; `tools\test\module_lint.py` holds it to that (BENCH_CORE).
// Nothing in the game calls it yet.
#pragma once
#include "game/alefx.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace holofx
{
// (the colour maths the rules below build on: core\game\alefx.h's)
using alefx::DeltaE;
using alefx::Lab;
using alefx::Luma;
using alefx::Pack;
using alefx::Unpack;

// ---------------------------------------------------------------- round 16: the recharge glow's blue (audit 307_ 4.2)
// Hue (degrees) and saturation of a colour (HSV).
inline void HueSat(uint32_t rgb, float& hue, float& sat)
{
    float c[3];
    Unpack(rgb, c);
    const float mx = c[0] > c[1] ? (c[0] > c[2] ? c[0] : c[2]) : (c[1] > c[2] ? c[1] : c[2]);
    const float mn = c[0] < c[1] ? (c[0] < c[2] ? c[0] : c[2]) : (c[1] < c[2] ? c[1] : c[2]);
    const float d = mx - mn;
    sat = mx > 0 ? d / mx : 0;
    hue = 0;
    if (d <= 0)
        return;
    if (mx == c[0])
        hue = 60 * fmodf((c[1] - c[2]) / d, 6.0f);
    else if (mx == c[1])
        hue = 60 * ((c[2] - c[0]) / d + 2);
    else
        hue = 60 * ((c[0] - c[1]) / d + 4);
    if (hue < 0)
        hue += 360;
}
// A colour at `hue` degrees, saturation `sat`, full brightness.
inline uint32_t FromHue(float hue, float sat)
{
    const float h = fmodf(hue, 360.0f) / 60, x = 1 - fabsf(fmodf(h, 2.0f) - 1);
    float c[3] = {0, 0, 0};
    const int i = static_cast<int>(h);
    const float a = 1, b = x;
    switch (i)
    {
    case 0: c[0] = a, c[1] = b; break;
    case 1: c[0] = b, c[1] = a; break;
    case 2: c[1] = a, c[2] = b; break;
    case 3: c[1] = b, c[2] = a; break;
    case 4: c[0] = b, c[2] = a; break;
    default: c[0] = a, c[2] = b; break;
    }
    for (float& v : c)
        v = 1 - sat * (1 - v); // (full brightness: each channel between white and the pure hue)
    return Pack(c);
}
inline uint32_t MixRgb(uint32_t a, uint32_t b, float t)
{
    float p[3], q[3];
    Unpack(a, p), Unpack(b, q);
    for (int i = 0; i < 3; ++i)
        p[i] += (q[i] - p[i]) * t;
    return Pack(p);
}
inline float Apart(uint32_t a, uint32_t b)
{
    float p[3], q[3];
    Unpack(a, p), Unpack(b, q);
    return DeltaE(p, q);
}
// The glow: in the lit body's colour as drawn (fill), the shield effect's colour (tone; hasTone 0: none read) and the
// body's mix toward the glow (0.75); out the glow, its hue, its lift toward white and the mix to draw with (raised to
// 0.90 when 0.35 of lift is not enough). Fails closed: no tone, or anything not finite, is the plain 218 degrees.
struct Glow16
{
    uint32_t rgb = 0xACCBFF;
    float hue = 218, lift = 0, mix = 0.75f, apartFill = 0, apartWhite = 0;
    int side = 0; // -1 stepped to 206 (the rims on the violet side), +1 to 230 (the cyan side), 0 none
};
// (`raise` 0: a test's fixed mix, the ladder 0.60 / 0.75 / 0.90, never raised)
inline Glow16 RechargeGlow(uint32_t fill, uint32_t tone, bool hasTone, float mix = 0.75f, bool sidestep = true, bool raise = true)
{
    Glow16 g;
    g.mix = mix;
    float th = 0, ts = 0;
    if (hasTone)
        HueSat(tone, th, ts);
    if (hasTone && sidestep && ts > 0.15f && th == th)
    {
        float d = th - 218;
        if (d > 180)
            d -= 360;
        if (d < -180)
            d += 360;
        if (fabsf(d) <= 45)
            g.hue = d >= 0 ? 206.0f : 230.0f, g.side = d >= 0 ? -1 : 1;
    }
    g.hue = g.hue < 205 ? 205 : g.hue > 235 ? 235 : g.hue;
    const uint32_t base = FromHue(g.hue, 0.5f);
    for (int step = 0; step <= 7; ++step)
    {
        g.lift = 0.05f * step, g.rgb = MixRgb(base, 0xFFFFFF, g.lift);
        if (Apart(MixRgb(fill, g.rgb, g.mix), fill) >= 40)
            break;
    }
    if (raise && Apart(MixRgb(fill, g.rgb, g.mix), fill) < 40 && g.mix < 0.90f)
        g.mix = 0.90f;
    g.apartFill = Apart(MixRgb(fill, g.rgb, g.mix), fill), g.apartWhite = Apart(g.rgb, 0xFFFFFF);
    return g;
}

// ---------------------------------------------------------------- round 17: the flash language (audit 309_ J2-J6)
// Three lights on the arch's outline, one at a time by rank: ALARM (red, a loss), RESTORE (ice blue, something came
// back), NEWS (white, something new: as built). Strength changes width, reach and time, never colour. Under fire the
// alarm's level is bounded by a heat (J4, simulated in 309_scripts\heat17.py at 60 frames a second). Pure: seconds and
// shares in, levels out; the drawing is the arch builder's.
constexpr uint32_t kAlarm17 = 0xFF4024, kIce17 = 0x38F4F8, kIceGuard17 = 0x38F8DF;
inline float Clamp01f(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
inline float Smoothstep(float lo, float hi, float x)
{
    const float t = Clamp01f((x - lo) / (hi - lo));
    return t * t * (3 - 2 * t);
}
// "ease out" = (1 - x) squared (J3)
inline float EaseOut2(float x)
{
    x = Clamp01f(x);
    return (1 - x) * (1 - x);
}
// The alarm's shape from the frame the value changed: full at once, held 1/8 s, back over 1/4 s; BREAK (the shield
// down): held 1/2 s, back over 1/2 s. `fade` (skin_motion 1): it eases in over 100 ms instead of the snap.
inline float AlarmShape(float age, bool brk, bool fade = false)
{
    if (!(age >= 0))
        return 0;
    const float hold = brk ? 0.5f : 0.125f, off = brk ? 0.5f : 0.25f;
    const float in = fade ? Smoothstep(0, 0.1f, age) : 1.0f;
    return age < hold ? in : in * EaseOut2((age - hold) / off);
}
// A hit's spark in the bloom: on in the hit's frame, out over 1/8 s.
inline float SparkShape(float age) { return age >= 0 && age < 0.125f ? EaseOut2(age / 0.125f) : 0.0f; }
// The restore's swell: in over 1/8 s, held 1/8 s, out over 1/2 s.
inline float RestoreShape(float age)
{
    if (!(age >= 0))
        return 0;
    if (age < 0.125f)
        return Smoothstep(0, 1, age / 0.125f);
    if (age < 0.25f)
        return 1;
    return EaseOut2((age - 0.25f) / 0.5f);
}
// Strengths (J3): a shield hit by the share lost (the smallest 0.375, 6 % and more 0.75); a hull hit (at least 0.6;
// a hit that takes a meter under 25 %: 1).
inline float ShieldHitS(float share) { return 0.75f * std::min(1.0f, std::max(0.5f, 0.5f + 2 * sqrtf(std::max(0.0f, share)))); }
inline float HullHitS(float share, bool under25)
{
    return under25 ? 1.0f : std::min(1.0f, std::max(0.6f, 0.35f + 2 * sqrtf(std::max(0.0f, share))));
}
// The heat (J4): + 1/4 an alarm, never over 1, decaying with a 1 s time constant; g = smoothstep(0.55, 0.85, heat);
// the release 1 until 1/3 s after the last alarm, then (1 - x)^2 over the next 1/3 s; the floor 0.6 x g x release.
struct Heat17
{
    float heat = 0, since = 99;
    void Step(float dt)
    {
        heat *= expf(-dt / 1.0f);
        since = std::min(99.0f, since + dt);
    }
    void Alarm() { heat = std::min(1.0f, heat + 0.25f), since = 0; }
    float G() const { return Smoothstep(0.55f, 0.85f, heat); }
    float Release() const { return since <= 1.0f / 3 ? 1.0f : EaseOut2((since - 1.0f / 3) / (1.0f / 3)); }
    float Floor() const { return 0.6f * G() * Release(); }
};
// One alarm envelope: the same light again restarts at the larger of what is left and the new one (never adds,
// never darkens); BREAK outranks a hit (it keeps its longer shape while it is the stronger).
struct Alarm17
{
    float s = 0, age = 99, sparkAge = 99, sparkS = 0;
    bool brk = false;
    float Env(bool fade = false) const { return s * AlarmShape(age, brk, fade); }
    void Step(float dt) { age = std::min(99.0f, age + dt), sparkAge = std::min(99.0f, sparkAge + dt); }
    void Fire(float S, bool isBreak)
    {
        const float left = Env();
        brk = isBreak || (brk && left >= S);
        s = std::max(left, S), age = 0, sparkAge = 0, sparkS = S;
    }
};
// The outline's state: the alarm with its heat, the restore and its wait for a gap (J5 rule 1: a lower light that
// comes while the alarm's body is 0.1 or more waits up to 250 ms for it to fall under 0.1, else its outline part is
// not shown), and what the outline draws this frame.
struct Outline17
{
    Alarm17 alarm;
    Heat17 heat;
    float rS = 0, rAge = 99;      // the restore shown: its strength, its age
    float rPend = 0, rWait = -1;  // a restore waiting for the gap (-1: none)
    int rDropped = 0, rShown = 0; // counts, a test's read
    bool fade = false;            // skin_motion 1: every alarm eases in, no width snap, no spark
    // (round 17 capture judged, audit 309_ C2 rules 4-6; `c2` on: the rules as judged, off: as captured) the alarm's
    // stroke is solid in every frame it is drawn and ends when the body falls under 0.05 (no cross-fade); a restore waits
    // for that end up to 0.75 s, then plays from its start; news pushed off the outline is over for that arrival
    bool c2 = false, newsOff = false;
    float EndAt() const { return c2 ? 0.05f : 0.1f; }
    float WaitMax() const { return c2 ? 0.75f : 0.25f; }
    bool StrokeUp() const { return Body() >= EndAt(); }
    float Body() const { return std::max(alarm.Env(fade), heat.Floor()); }
    // the width level: an isolated hit snaps the width; as the floor rises the width stops popping
    float Width() const
    {
        if (fade)
            return heat.Floor();
        return std::max(alarm.Env() * (1 - heat.G() * heat.Release()), heat.Floor());
    }
    float Spark() const { return fade ? 0.0f : alarm.sparkS * SparkShape(alarm.sparkAge); }
    float BloomP() const { return 0.4f * Body() + 0.6f * Spark(); }
    float Restore() const { return rS * RestoreShape(rAge); }
    void Step(float dt)
    {
        heat.Step(dt), alarm.Step(dt);
        rAge = std::min(99.0f, rAge + dt);
        if (rWait >= 0)
        {
            rWait += dt;
            if (!StrokeUp())
                StartRestore(rPend), rWait = -1, rPend = 0;
            else if (rWait > WaitMax())
                rWait = -1, rPend = 0, ++rDropped;
        }
    }
    void Alarm(float S, bool isBreak)
    {
        alarm.Fire(S, isBreak), heat.Alarm();
        rAge = 99; // (the higher light takes the outline in its frame)
    }
    void StartRestore(float R)
    {
        const float left = Restore();
        rS = std::max(left, R), rAge = left > 0.001f && rAge < 0.25f ? std::min(rAge, 0.125f) : 0.0f, ++rShown;
    }
    void RestoreEvent(float R)
    {
        if (StrokeUp())
            rPend = std::max(rPend, R), rWait = rWait < 0 ? 0.0f : rWait;
        else
            StartRestore(R);
    }
    bool NewsAllowed() const { return !StrokeUp(); }
    // The arrival's light on the outline this frame (`arriving`: its draw-on runs). As captured: whenever the alarm is
    // under 0.1 (it resumed after a hit); c2: never again in this arrival once an alarm held the outline.
    bool News(bool arriving)
    {
        if (!arriving)
        {
            newsOff = false;
            return false;
        }
        if (!c2)
            return NewsAllowed();
        if (!NewsAllowed())
            newsOff = true;
        return !newsOff;
    }
    // Which light the outline draws this frame: 0 none, 1 the alarm, 2 the restore; and the stroke's alpha.
    int Light() const
    {
        const float B = Body(), R = Restore();
        if (c2 && !fade)
            return B >= EndAt() ? 1 : R > 0.002f ? 2 : 0;
        return B > 0.002f && (B >= 0.1f || R <= 0.002f) ? 1 : R > 0.002f ? 2 : 0;
    }
    // (Fades, skin_motion 1, keeps its soft fade as built: 309_ C1 F9)
    float AlarmA() const
    {
        const float B = Body();
        return c2 && !fade ? (B >= EndAt() ? 1.0f : 0.0f) : B >= 0.1f ? 1.0f : B / 0.1f;
    }
};
// The hull's tint (J5 rule 8): the larger of 0.8 x the hull hit's envelope x (1 - gH) and 0.3 x gH, gH = the hull's own
// heat's g x release (fed by hull hits only).
inline float HullTint(float hullEnv, const Heat17& hullHeat)
{
    const float gH = hullHeat.G() * hullHeat.Release();
    return std::max(0.8f * hullEnv * (1 - gH), 0.3f * gH);
}
// The down shield's steady level: the band's edge (DownEdge17) and the blink's level (Blink19h) hold it, and the flashes' share
// (h2_life.h FlashShare, Hit effects Off) steps their beats to it
constexpr float kDownLevel17 = 0.6f;
// The empty shield band's edge while the shield is down (J5 rule 6): `mode` 1 judged - it beats 3 a second between 0.6
// and solid only while the hull is quiet and for 3 s in all, else it is a steady 0.6; 2 - it beats throughout.
struct DownEdge17
{
    float beatSec = 0, phase = 0;
    float Step(float dt, bool down, bool hullQuiet, int mode, bool still)
    {
        if (!down)
        {
            beatSec = 0, phase = 0;
            return 1;
        }
        const bool beat = !still && (mode == 2 || (hullQuiet && beatSec < 3.0f));
        if (beat)
        {
            beatSec += dt, phase += 3 * dt;
            phase -= floorf(phase);
            return kDownLevel17 + (1 - kDownLevel17) * (0.5f - 0.5f * cosf(6.2831853f * phase));
        }
        phase = 0;
        return kDownLevel17;
    }
};
// The restore's ice (J2.6): a shield effect whose hue lies within 20 degrees of 181 steps it toward green, to 38F8DF;
// never toward blue. No look, or a value not finite: 38F4F8.
inline uint32_t RestoreIce(uint32_t tone, bool hasTone)
{
    if (!hasTone)
        return kIce17;
    float h = 0, s = 0;
    HueSat(tone, h, s);
    if (!(h == h) || !(s == s) || s < 0.15f)
        return kIce17;
    float d = h - 181;
    if (d > 180)
        d -= 360;
    if (d < -180)
        d += 360;
    return fabsf(d) <= 20 ? kIceGuard17 : kIce17;
}

// ---------------------------------------------------------------- round 18 (audit 314_ "R18 JUDGED", J2 and J6)
// The ship circle, the thicker cells, the row under the arch, the one plate; and round 16's recharge blue as judged
// (307_ J2). Pure: numbers in, numbers out; the drawing is the arch builder's.
constexpr uint32_t kRun18Red = 0xE2263C, kShipInk18 = 0xE8EEFF, kUnit18 = 0x8FB2DA, kDown18 = 0x9F2E25;
constexpr float kPi18 = 3.14159265f;

// CIEDE2000 (Sharma, Wu, Dalal 2005), the measure round 17 moved its colour gates to.
inline float DeltaE00(const float a[3], const float b[3])
{
    float p[3], q[3];
    Lab(a, p), Lab(b, q);
    const float rad = kPi18 / 180;
    const float C1 = sqrtf(p[1] * p[1] + p[2] * p[2]), C2 = sqrtf(q[1] * q[1] + q[2] * q[2]), Cm = (C1 + C2) / 2;
    const float Cm7 = powf(Cm, 7), G = 0.5f * (1 - sqrtf(Cm7 / (Cm7 + 6103515625.0f)));
    const float a1 = (1 + G) * p[1], a2 = (1 + G) * q[1];
    const float c1 = sqrtf(a1 * a1 + p[2] * p[2]), c2 = sqrtf(a2 * a2 + q[2] * q[2]);
    auto hue = [&](float x, float y) {
        if (x == 0 && y == 0)
            return 0.0f;
        float h = atan2f(y, x) / rad;
        return h < 0 ? h + 360 : h;
    };
    const float h1 = hue(a1, p[2]), h2 = hue(a2, q[2]);
    const float dL = q[0] - p[0], dC = c2 - c1;
    float dh = 0;
    if (c1 * c2 != 0)
    {
        dh = h2 - h1;
        if (dh > 180)
            dh -= 360;
        else if (dh < -180)
            dh += 360;
    }
    const float dH = 2 * sqrtf(c1 * c2) * sinf(dh / 2 * rad);
    const float Lm = (p[0] + q[0]) / 2, cm = (c1 + c2) / 2;
    float hm = h1 + h2;
    if (c1 * c2 != 0)
    {
        if (fabsf(h1 - h2) <= 180)
            hm = (h1 + h2) / 2;
        else
            hm = (h1 + h2 < 360) ? (h1 + h2 + 360) / 2 : (h1 + h2 - 360) / 2;
    }
    const float T = 1 - 0.17f * cosf((hm - 30) * rad) + 0.24f * cosf(2 * hm * rad) + 0.32f * cosf((3 * hm + 6) * rad) - 0.20f * cosf((4 * hm - 63) * rad);
    const float dTh = 30 * expf(-((hm - 275) / 25) * ((hm - 275) / 25));
    const float cm7 = powf(cm, 7), Rc = 2 * sqrtf(cm7 / (cm7 + 6103515625.0f));
    const float Sl = 1 + 0.015f * (Lm - 50) * (Lm - 50) / sqrtf(20 + (Lm - 50) * (Lm - 50)), Sc = 1 + 0.045f * cm, Sh = 1 + 0.015f * cm * T;
    const float Rt = -sinf(2 * dTh * rad) * Rc;
    const float l = dL / Sl, c = dC / Sc, h = dH / Sh;
    return sqrtf(l * l + c * c + h * h + Rt * c * h);
}
inline float Apart00(uint32_t a, uint32_t b)
{
    float p[3], q[3];
    Unpack(a, p), Unpack(b, q);
    return DeltaE00(p, q);
}
inline float LumaRgb(uint32_t rgb)
{
    float c[3];
    Unpack(rgb, c);
    return Luma(c);
}

// The fill's colour run (J2.2, the owner's words of 22 Nov ~01:55 to ~02:00): how far a fill at level v has run from its
// own colour to the state red - 0 at `from` and over, 1 at 25 % and under (the arch's own "low" line). `from` 0.5 is
// card A (the judged), 1 card B (the run over the whole range). Not finite: 0 (its own colour).
inline float RunT(float v, float from)
{
    if (!(v == v) || !(from == from))
        return 0;
    if (from <= 0.25f + 1e-4f)
        return v <= 0.25f ? 1.0f : 0.0f;
    const float t = (from - v) / (from - 0.25f);
    return t < 0 ? 0 : t > 1 ? 1 : t;
}
// From a colour to the state red the short way round the hue circle (a blue goes through violet, never through green or
// yellow), saturation and brightness in a straight line (draw18j.py run_hue).
inline uint32_t RunHue(uint32_t rgb, float t, uint32_t red = kRun18Red)
{
    auto hsv = [](uint32_t c, float& h, float& s, float& v) {
        float x[3];
        Unpack(c, x);
        HueSat(c, h, s);
        v = std::max(x[0], std::max(x[1], x[2]));
    };
    float h0, s0, v0, h1, s1, v1;
    hsv(rgb, h0, s0, v0), hsv(red, h1, s1, v1);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    float dh = fmodf(h1 - h0 + 540.0f, 360.0f) - 180.0f;
    float h = fmodf(h0 + dh * t + 360.0f, 360.0f), s = s0 + (s1 - s0) * t, v = v0 + (v1 - v0) * t;
    const float hh = h / 60, f = hh - floorf(hh), p = v * (1 - s), q = v * (1 - s * f), r = v * (1 - s * (1 - f));
    float c[3];
    switch (static_cast<int>(hh) % 6)
    {
    case 0: c[0] = v, c[1] = r, c[2] = p; break;
    case 1: c[0] = q, c[1] = v, c[2] = p; break;
    case 2: c[0] = p, c[1] = v, c[2] = r; break;
    case 3: c[0] = p, c[1] = q, c[2] = v; break;
    case 4: c[0] = r, c[1] = p, c[2] = v; break;
    default: c[0] = v, c[1] = p, c[2] = q; break;
    }
    return Pack(c);
}
// The ship's colour and strength at hull level v (J2.2): white E8EEFF at 0.62 at rest, in a straight line to E2263C at
// full strength, as far as the run has gone.
inline void ShipRun(float v, float from, uint32_t& rgb, float& strength, float rest = 0.62f)
{
    const float t = RunT(v, from);
    rgb = MixRgb(kShipInk18, kRun18Red, t), strength = rest + (1 - rest) * t;
}
// The ring's lit arc (J2.2): centred on the ring's lowest point, its half angle (radians) the level's share of a half
// turn, so its length is level x circumference; nothing at 0 (under 0.4 %).
inline float RingHalf(float level)
{
    if (!(level == level) || level <= 0.004f)
        return 0;
    return kPi18 * (level > 1 ? 1.0f : level);
}
// The ship's level (J2.2): the screen row the lit part starts at, inside the outline's rows top..bottom (y down): lit under
// the row, never under `least` px while anything is left; at 0 nothing lit (the row at the bottom).
inline float ShipCut(float top, float bottom, float level, float least = 2)
{
    if (!(level == level) || bottom <= top)
        return bottom;
    level = level < 0 ? 0 : level > 1 ? 1 : level;
    const float lit = level > 0 ? std::max(level * (bottom - top), least) : 0.0f, y = bottom - lit;
    return y < top ? top : y;
}
// Where the band of radius r round the arch's centre (y yc, under the screen) leaves the circle `keep` round the hub's
// centre (straight over the arch's, at y hubCy): the angle from the crown (0: it never meets it).
inline float HubStart(float yc, float r, float hubCy, float keep)
{
    const float d = yc - hubCy;
    if (r <= 0 || d <= 0)
        return 0;
    const float c = (r * r + d * d - keep * keep) / (2 * r * d);
    return c >= 1 ? 0.0f : acosf(c < -1 ? -1.0f : c);
}

// The row's places (J2.5; sz the speed's size, slot the widest digit's advance at sz, cx the screen's middle): four fixed
// digit places centred on the middle, the number right-aligned in them (the ones digit never moves); the unit 0.22 sz
// after them; the throttle gauge 0.20 sz left of them, 0.34 sz wide (7 px least); a state word's right end 0.25 sz left
// of them; option B's bar over the four places.
struct Row18
{
    float place[4] = {};       // each place's centre, the thousands first
    float unitX = 0;           // the unit's left edge
    float gaugeX0 = 0, gaugeX1 = 0;
    float wordRight = 0;
    float barX0 = 0, barX1 = 0;
};
inline Row18 RowPlaces(float cx, float slot, float sz)
{
    Row18 r;
    for (int k = 0; k < 4; ++k)
        r.place[k] = cx + (k - 1.5f) * slot;
    r.unitX = cx + 2 * slot + 0.22f * sz;
    r.gaugeX1 = cx - 2 * slot - 0.20f * sz, r.gaugeX0 = r.gaugeX1 - std::max(7.0f, 0.34f * sz);
    r.wordRight = cx - 2 * slot - 0.25f * sz;
    r.barX0 = cx - 2 * slot, r.barX1 = cx + 2 * slot;
    return r;
}
// The place a digit stands in: i counted from the right (0 the ones); a fifth digit and on go on leftward.
inline float DigitAt(const Row18& r, int i, float slot) { return i < 4 ? r.place[3 - i] : r.place[0] - (i - 3) * slot; }
// The gauge's fill (J2.5): its top for throttle t inside a frame from top to bottom, a 2 px inset each way.
inline float GaugeFillTop(float top, float bottom, float t)
{
    t = !(t == t) ? 0 : t < 0 ? -t : t;
    t = t > 1 ? 1 : t;
    const float in = (bottom - 2) - (top + 2);
    return (bottom - 2) - t * (in > 0 ? in : 0);
}
// The plate (J2.6): a value round 16's show rule would not show is drawn at 0.5, shown at 1, between them as it fades.
inline float PlateQuiet(float showA)
{
    showA = !(showA == showA) ? 0 : showA < 0 ? 0 : showA > 1 ? 1 : showA;
    return 0.5f + 0.5f * showA;
}

// The thickness and the crown (J2.4): x T on the cells, "inward, then up". The test, measured by ink: the speed (0.030 H)
// keeps 0.006 H under the circle (flush under the glass's top) and 0.004 H under the inner meter's lower edge at the
// middle, and the widest row keeps 4 px to the hull band's inner rim at the height of the word's top; the crown rises
// in steps of 0.0025 H until that holds, never past 0.115 H over the bottom edge; then the thickness steps down by 0.25.
// `geo(T, add)` gives the arch at thickness T and crown raise add (px).
struct Crown18Geo
{
    float crownY = 0;   // the outline's top (screen y)
    float ycen = 0;     // the arch's circle centre (y, under the screen)
    float rHullIn = 0;  // the hull band's inner radius
    float meterLowY = 0; // the inner meter's lower edge at the middle (y)
    // (round 19f, only when the row moves: Crown18Row::moveRun) the inner meter's outer end, its inner-edge point: x from the
    // middle (px; 0 = not known: the move fails closed) and y. The meter's inner edge is the circle through meterLowY round
    // (cx, ycen) out to that end.
    float meterEndX = 0, meterEndY = 0;
};
struct Crown18Row
{
    float base = 0;   // the row's baseline (y)
    float cap = 0.66f; // a digit's ink height, of its size
    float slotK = 0.469f; // the widest digit's advance, of its size
    float labCap = 0;  // the label's ink height (px, at the floor size)
    float wordW = 0;   // the widest row's word, px (`BOOST 100%` tracked)
    float szOld = 0;   // the speed's size by round 16's rule (the floor of the result)
    float limitK = 0.115f; // the crown's highest altitude, of H (round 19d: higher at small sizes)
    // (round 19f) the row moved right by one whole-px amount so a run `moveRun` px wide (the widest: "BOOST 100% | 100%")
    // stands left of the speed with the 4 px to the hull band's inner rim; the test then also asks the unit's 4 px on the
    // right and the inner meter's `keep` px over the moved digits, the unit and the run (their ink tops `runCap` /
    // `unitCap` px over the baseline, the unit `unitW` px wide). 0 = no move (round 19c's test).
    float moveRun = 0, runCap = 0, unitCap = 0, unitW = 0, keep = 0;
    float minT = 1; // the thinnest the cells may go (round 19f's move: never thinner than asked)
    float movePrefer = 0; // (round 19f) the move decided before at this screen: kept while it still passes (the arch's size
                          // wobbles by 0.001 with the panel's corner rule; the row does not follow it by a pixel)
};
// (round 19f) the inner meter's lowest inner-edge point over the columns xa..xb (from the middle, px): the circle of radius
// ycen - meterLowY out to its end (xEnd, yEnd); 0 = no meter over them
inline float MeterYOver18(float xa, float xb, const Crown18Geo& g)
{
    const float xe = g.meterEndX;
    if (xe <= 0 || xb < -xe || xa > xe)
        return 0;
    const float r = g.ycen - g.meterLowY, dx = std::min(xe, std::max(xa < 0 ? -xa : xa, xb < 0 ? -xb : xb));
    if (dx >= xe - 1e-3f)
        return std::max(g.meterEndY, g.ycen - sqrtf(std::max(0.0f, r * r - xe * xe)));
    return g.ycen - sqrtf(std::max(0.0f, r * r - dx * dx));
}
struct Move18
{
    float s = 0, need = 0, roomR = 0;         // the move (whole px), what it had to be, the room right of the unit
    float yD = 0, yU = 0, yW = 0;             // the meter's lowest point over the moved digits, unit, run (0 none)
    float clrD = 999, clrU = 999, clrW = 999; // the text's ink top under each (px)
    bool ok = false;
};
struct Crown18
{
    float T = 1, add = 0, sz = 0, hubCy = 0;
    bool ok = false; // the test held
    int tries = 0;
    float gapHub = 0, gapMeter = 0, spare = 0; // the test's three measures at the result (px)
    Move18 mv;                                 // (round 19f) the row's move at the result
};
// (round 19f) The row's move at an arch `g`, the speed at `sz`: places as RowPlaces(0, ...), so x from the middle.
inline Move18 RowMove18At(const Crown18Row& row, const Crown18Geo& g, float sz, float prefer);
inline Move18 RowMove18(const Crown18Row& row, const Crown18Geo& g, float sz)
{
    if (row.movePrefer > 0) // (the move before, while it is still enough and still passes)
    {
        const Move18 k = RowMove18At(row, g, sz, row.movePrefer);
        if (k.ok)
            return k;
    }
    return RowMove18At(row, g, sz, 0);
}
inline Move18 RowMove18At(const Crown18Row& row, const Crown18Geo& g, float sz, float prefer)
{
    Move18 m;
    const float slot = row.slotK * sz;
    const Row18 r0 = RowPlaces(0, slot, sz);
    auto half = [&](float y) { const float dy = g.ycen - y; return g.rHullIn > dy ? sqrtf(g.rHullIn * g.rHullIn - dy * dy) : 0.0f; };
    const float wordTop = row.base - row.runCap, unitTop = row.base - row.unitCap, digitTop = row.base - row.cap * sz;
    m.need = row.moveRun - (r0.wordRight - (-half(wordTop) + 4));
    m.s = m.need > 0 ? ceilf(m.need - 1e-3f) : 0.0f;
    if (prefer > 0 && prefer >= m.need - 1e-3f)
        m.s = prefer;
    m.roomR = (half(unitTop) - 4) - (r0.unitX + row.unitW);
    m.yD = MeterYOver18(r0.place[0] - slot / 2 + m.s, r0.place[3] + slot / 2 + m.s, g);
    m.yU = MeterYOver18(r0.unitX + m.s, r0.unitX + row.unitW + m.s, g);
    m.yW = MeterYOver18(r0.wordRight + m.s - row.moveRun, r0.wordRight + m.s, g);
    m.clrD = m.yD > 0 ? digitTop - m.yD : 999.0f, m.clrU = m.yU > 0 ? unitTop - m.yU : 999.0f, m.clrW = m.yW > 0 ? wordTop - m.yW : 999.0f;
    m.ok = g.meterEndX > 0 && m.s <= m.roomR && m.clrD >= row.keep - 1e-3f && m.clrU >= row.keep - 1e-3f && m.clrW >= row.keep - 1e-3f;
    return m;
}
template <class Geo> Crown18 SolveCrown(float H, float Twant, float addFixed, bool hub, float hubR, const Crown18Row& row, Geo geo)
{
    Crown18 out;
    const float want = 0.030f * H, limit = row.limitK * H;
    auto measure = [&](float T, float add, float sz, Crown18& c) {
        const Crown18Geo g = geo(T, add);
        const float top = row.base - row.cap * sz;
        c.T = T, c.add = add, c.sz = sz, c.hubCy = g.crownY + hubR;
        c.gapHub = hub ? top - (g.crownY + 2 * hubR) : 999.0f;
        c.gapMeter = top - g.meterLowY;
        const float wordTop = row.base - row.labCap, dy = g.ycen - wordTop;
        const float half = g.rHullIn > dy ? sqrtf(g.rHullIn * g.rHullIn - dy * dy) : 0.0f;
        c.spare = half - (2 * row.slotK * sz + 0.25f * sz + row.wordW);
        c.ok = c.gapHub >= 0.006f * H - 1e-3f && c.gapMeter >= 0.004f * H - 1e-3f && c.spare >= 4 - 1e-3f;
        if (row.moveRun > 0) // (round 19f: the moved row's test too)
            c.mv = RowMove18(row, g, sz), c.ok = c.ok && c.mv.ok;
        return g;
    };
    // the largest speed the two gaps allow at this arch, never over 0.030 H nor under round 16's
    auto fitSz = [&](float T, float add) {
        const Crown18Geo g = geo(T, add);
        float lo = g.meterLowY + 0.004f * H;
        if (hub)
            lo = std::max(lo, g.crownY + 2 * hubR + 0.006f * H);
        return std::max(row.szOld, std::min(want, (row.base - lo) / std::max(0.1f, row.cap)));
    };
    if (addFixed >= 0)
    {
        measure(Twant, addFixed, fitSz(Twant, addFixed), out);
        return out;
    }
    float lastAdd = 0;
    for (float T = Twant; T >= std::max(1.0f, row.minT) - 1e-3f; T -= 0.25f)
    {
        const float alt0 = H - geo(T, 0).crownY;
        for (int k = 0; k < 200; ++k)
        {
            float add = 0.0025f * H * k;
            if (alt0 + add > limit + 1e-3f)
            {
                add = std::max(0.0f, limit - alt0);
                if (k > 0 && add <= lastAdd + 1e-3f)
                    break;
            }
            lastAdd = add, ++out.tries;
            Crown18 c;
            measure(T, add, want, c);
            if (c.ok)
            {
                c.tries = out.tries;
                return c;
            }
            if (alt0 + add >= limit - 1e-3f)
                break;
        }
        if (T - 0.25f < 1 - 1e-3f)
            break;
    }
    // nothing held: x1 at its highest crown, the speed as large as the gaps allow
    const int tries = out.tries;
    measure(1, lastAdd, fitSz(1, lastAdd), out);
    out.ok = false, out.tries = tries;
    return out;
}

// Round 16's recharge blue as judged (307_ J2, the rule final): against the band as drawn - the glass + 0.67 x the fill +
// 0.22 x the rims - of 25 blues (hue 206 .. 230 by 6, saturation 0.35 .. 0.55 by 0.05, full brightness) those 30 or more
// (CIE76) from white whose end cell (the band mixed 0.75 toward the blue) is not darker than the band; the one whose end
// cell is farthest from the band in CIEDE2000; a tie to the hue nearest 218. Nothing kept, or a number not finite: 99D3FF.
inline uint32_t DrawnBand16(uint32_t glass, uint32_t fill, uint32_t rims)
{
    float g[3], f[3], r[3];
    Unpack(glass, g), Unpack(fill, f), Unpack(rims, r);
    for (int i = 0; i < 3; ++i)
        g[i] += 0.67f * f[i] + 0.22f * r[i];
    return Pack(g);
}
struct Glow18
{
    uint32_t rgb = 0x99D3FF;
    float hue = 206, sat = 0.40f, endApart = 0; // the end cell from the band (CIEDE2000)
    int kept = 0;                                 // blues that passed the two guards
};
inline Glow18 RechargeGlow18(uint32_t band)
{
    Glow18 g;
    const float lb = LumaRgb(band);
    float best = -1;
    for (int hi = 0; hi < 5; ++hi)
        for (int si = 0; si < 5; ++si)
        {
            const float hue = 206.0f + 6 * hi, sat = 0.35f + 0.05f * si;
            const uint32_t c = FromHue(hue, sat);
            if (Apart(c, 0xFFFFFF) < 30)
                continue;
            const uint32_t end = MixRgb(band, c, 0.75f);
            if (LumaRgb(end) < lb)
                continue;
            ++g.kept;
            const float e = Apart00(end, band);
            if (!(e == e))
                continue;
            if (e > best + 1e-4f || (fabsf(e - best) <= 1e-4f && fabsf(hue - 218) < fabsf(g.hue - 218)))
                best = e, g.rgb = c, g.hue = hue, g.sat = sat, g.endApart = e;
        }
    if (best < 0)
        g = Glow18();
    return g;
}

// ---------------------------------------------------------------- rounds 19g-19l (tag proto-arch-19l, proto86_fx.h and
// hit_share.h there): the hit's one curve, the chance hash, the failed shield's blink and recharge, the break's flash and
// its shared fade. Pure shapes of a value or an age; the callers keep the ages from their own clock.
constexpr uint32_t kAmber19g = 0xFFC478;
constexpr uint32_t kWordsHot19h = 0xFFD7C8; // the break's own hot white
// One hit's flash strength, one curve for the shield and the hull (lane holohud's holo_look.h HitK; hud2.md "Hit
// flashes"): the share = each meter's own share lost, added; clamp(0.35 + 2 sqrt(share), 0.45, 1), full from 10.5625 %.
inline float HitShare(float shieldLost, float hullLost)
{
    return (shieldLost > 0 ? shieldLost : 0.0f) + (hullLost > 0 ? hullLost : 0.0f); // (NaN and negatives: 0)
}
inline float HitStrength(float share)
{
    const float s = 0.35f + 2 * sqrtf(share > 0 ? share : 0.0f);
    return s < 0.45f ? 0.45f : s > 1 ? 1.0f : s;
}
// A recorded chance: 0..1 from an index and a seed (the same pair, the same number on every machine).
inline float Hash19g(int i, int seed)
{
    uint32_t h = static_cast<uint32_t>(i) * 374761393u + static_cast<uint32_t>(seed) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xFFFFFF) / 16777216.0f;
}
// (19h) The failed shield's beat: 3 a second from the failure's own frame, each lull up to 3 s, a hull hit holding it steady
// and starting the count again; steady 0.6 otherwise; skin_motion 1 / 2 steady. The recharge's blue grows from the crown
// out over 0.55 s.
constexpr float kBlinkHz19h = 3.0f, kBlinkMax19h = 3.0f, kBackSpread19h = 0.55f, kBackEdge19h = 0.05f;
inline float BlinkOn19h(float phase) { return 1 - (Smoothstep(0, 0.15f, phase) - Smoothstep(0.5f, 0.65f, phase)); }
struct Blink19h
{
    float sec = 0, phase = 0, on = 0, level = 1, backAge = 99;
    bool beat = false, down = false, first = false;
    void Step(float dt, bool isDown, bool hullHit, bool hullQuiet, bool still)
    {
        backAge = std::min(99.0f, backAge + dt);
        if (hullHit)
            sec = 0, first = false;
        if (isDown && !down)
            sec = 0, phase = 0, first = true;
        if (!isDown && down)
            backAge = 0;
        down = isDown;
        if (isDown)
            beat = !still && (first || hullQuiet) && sec < kBlinkMax19h;
        else
            beat = beat && !still && backAge < kBackSpread19h + kBackEdge19h;
        if (beat)
        {
            if (sec > 0 || !isDown)
                phase += kBlinkHz19h * dt, phase -= floorf(phase);
            sec += dt;
            on = BlinkOn19h(phase), level = 0.15f + 0.85f * on;
        }
        else
            phase = 0, on = 0, level = isDown || backAge < kBackSpread19h + kBackEdge19h ? kDownLevel17 : 1.0f;
    }
};
inline uint32_t Words19h(float on) { return MixRgb(kAlarm17, kWordsHot19h, Clamp01f(on)); }
inline float BackBlue19h(float age, float u, int motion)
{
    if (!(age >= 0) || age >= 9 || motion == 2)
        return 1;
    if (motion == 1)
        return Smoothstep(0, 0.30f, age);
    const float d = std::min(1.0f, fabsf(u)) * kBackSpread19h;
    return Clamp01f((age - d) / kBackEdge19h);
}
inline float BackFront19h(float age, float u, int motion)
{
    if (motion != 0 || !(age >= 0) || age > kBackSpread19h + 0.2f)
        return 0;
    const float x = (age - std::min(1.0f, fabsf(u)) * kBackSpread19h) / 0.022f;
    return expf(-x * x);
}
// (19k) The break's flash at `age` s from its frame: 1 the alarm red, 0 the shield's blue (the SHIELDS DOWN beat's shape at
// `hz`, red first); < 0 none (HUD motion, or past the break's first 1.5 s).
inline float Flash19k(float age, float hz, int motion)
{
    if (motion != 0 || !(age >= 0) || !(age < 1.5f))
        return -1;
    const float ph = age * std::max(0.5f, std::min(30.0f, hz));
    return BlinkOn19h(ph - floorf(ph));
}
inline uint32_t Flash19kRgb(uint32_t red, uint32_t blue, float w) { return w < 0 ? red : MixRgb(blue, red, w); }
// (19l) The break's one fade at `age` s: 1 to `hold` of the length, then (1 - u) ^ pow to 0 at `len`; 0 before the frame
// and from the length on.
inline float Env19l(float age, float len, float hold, float pow)
{
    len = std::max(0.2f, std::min(2.0f, len));
    const float h = std::max(0.0f, std::min(0.95f, hold)) * len;
    if (!(age >= 0) || age >= len)
        return 0;
    if (age <= h)
        return 1;
    return powf(1 - (age - h) / (len - h), std::max(0.25f, std::min(4.0f, pow)));
}
} // namespace holofx
