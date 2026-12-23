// HUD 2's holographic look as reusable parts: the kit the reticle's arch, the threat sphere and the flight HUD's
// holographic panels draw with (GitHub 86). Every part is a function of what it is given: a path as stations (a centre
// line with a unit across it, in pixels), the look's named numbers (Look) and the caller's own state; it emits
// triangles into a Sink and reads no game, no device and no clock (the time is handed in), so the design bench, the
// unit tests (tests\unit\holo_kit_test.cpp) and the game build the same triangles. `tools\test\module_lint.py` holds it to that
// (BENCH_CORE). Nothing draws it yet.
//   the parts that draw:  UnderRim (the dark rim under a rail), Lit (a lit segment: fill between two bright rims),
//                         Hollow / HollowCap (an empty segment as an outline), Glow (the soft light round a rail),
//                         Curtain (light falling from a rail), Band (a whole segmented gauge from the parts above),
//                         Run (a whole unbroken gauge), EdgeBand (a curved band whose last cell ends on a screen row)
//   the parts that move:  Appear (the draw-on sweep and one flicker, the dissolve), FlowAt (energy along the lit part),
//                         Ghost (the trailing outline of a lost value), Pulse (a hit's flash), Shimmer (scanlines from
//                         one small texture by screen position, a slow bright sweep, a short tear on a hit)
//   on the screen only:   CutBelow (triangles cut at a screen row, nothing sent under it)
// A low value's breath is HUD 2's own (hud2_bars.h Breath): its glow comes in as BandIn::glow.
// `motion` is skin_motion's meaning (0 full, 1 fades only, 2 none).
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

namespace holo
{
// A pre-transformed vertex (x, y in pixels, z and rhw as the device takes them).
struct Vtx
{
    float x, y, z, rhw;
    uint32_t col;
    float u, v; // the scanline texture: u 0.25 = scanlines .. 0.75 = plain, v = the screen row over the period
};

// A point of a path: its centre on screen, the unit across it in pixels (the band's own "outward"), its depth, its place
// along the path (0..1) and an alpha of its own (a path that fades along its length).
struct Station
{
    float x = 0, y = 0, nx = 0, ny = 1, z = 0, rhw = 1, d = 0, a = 1;
};

// Every number of the look, named (fractions of the screen height H where a length).
struct Look
{
    // the rails
    float rimW = 0.0016f;      // each bright rim line of a lit segment
    float rimAlpha = 1.0f;
    float rimWhite = 0.60f;    // the rims lean this far to white
    float bodyAlpha = 0.46f;   // the fill between the rims
    // the dark rim under every rail (holds on a bright sky)
    float underGrow = 0.0028f; // past the rail on each side
    float underAlpha = 0.58f;
    uint32_t underRgb = 0x060614;
    // empty segments: hollow outlines
    float hollowAlpha = 0.55f;
    float hollowFill = 0.07f;
    // glow / bloom
    float glowReach = 0.012f;  // past the rail on each side
    float glowAlpha = 0.34f;
    // shimmer
    float scanPeriod = 0.0050f; // one scanline
    float scanSpeed = 0.010f;   // the lines drift down, H a second
    float scanDepth = 0.75f;    // 0 no lines .. 1 the texture's full lines
    float sweepEvery = 4.0f;    // a bright band climbs the element this often (s; HUD 2's rates are whole or simple
                                // fractions of a second)
    float sweepBand = 0.022f;
    float sweepGain = 0.55f;
    float tearSec = 0.09f, tearShift = 0.006f, tearBand = 0.018f; // a hit: a slice jumps sideways for a moment
    // energy along the lit part
    float flowSpeed = 0.45f;   // path lengths a second
    float flowEvery = 0.50f;   // a packet every so much of the path
    float flowLen = 0.16f;
    float flowGain = 0.60f;
    // appearing and leaving
    float inSec = 0.30f;       // the draw-on sweep
    float outSec = 0.40f;      // the dissolve (HUD 2's calm fade out)
    float headGain = 0.9f;     // the sweep's bright head
    // a hit. The player must read at a glance how much of a bar is left, through every flash: the lit part stays a solid
    // fill of its own colour, the part just lost is an outline only (never a fill) and gone in half a second, the empty
    // part is never brightened, and the fill's end carries a mark.
    float flashSec = 0.30f;    // HUD 2's hit flash
    float flashWhite = 0.50f;  // the lit part leans this far to white at the flash's start (more hides the colour)
    float flashGlow = 1.6f;    // added to the glow at the flash's start
    float ghostHold = 0.25f;   // the lost part stays this long, then falls
    float ghostTau = 0.15f;
    float ghostWhite = 0.80f;
    float ghostGain = 1.7f;    // the lost part's outline, of an empty segment's
    float endMark = 1.0f;      // the mark across the lit part's end: its alpha (0 none)
    float endGrow = 0.0020f;   // it stands this far past the band on each side
    // light falling from a rail
    float curtainAlpha = 0.20f;
    // the least a part may be and still read, in screen pixels whatever the screen's height (slim parts stay readable),
    // and what a slim band gets to hold its contrast
    float minBand = 5.0f;      // a band's width: two rim lines and a fill of the value's own colour between them
    float minMark = 2.0f;      // a tick's width
    float minUnder = 2.0f;     // the dark rim past a rail on each side
    float slimBelow = 0.010f;  // a band under this width (of H) counts as slim, fully so at 0.65 of it
    float slimUnder = 1.45f;   // a slim band's dark rim: its alpha's gain
    float slimBody = 1.60f;    // a slim band's fill
    float slimHollow = 1.45f;  // a slim empty band's outline
};
// A band's width with the look's floor, and how slim it is (0 not .. 1 fully: the gains above apply by this much).
inline float Wide(const Look& k, float w) { return w < k.minBand ? k.minBand : w; }
inline float Slimness(const Look& k, float H, float w)
{
    const float top = k.slimBelow * H, t = top > 0 ? (top - w) / (0.35f * top) : 0;
    return t < 0 ? 0 : t > 1 ? 1 : t;
}

inline float Clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
inline float Smooth(float t)
{
    t = Clamp01(t);
    return t * t * (3 - 2 * t);
}
inline uint32_t Argb(uint32_t rgb, float a)
{
    const int al = a <= 0 ? 0 : a >= 1 ? 255 : static_cast<int>(a * 255 + 0.5f);
    return (static_cast<uint32_t>(al) << 24) | (rgb & 0xFFFFFF);
}
inline uint32_t Mix(uint32_t a, uint32_t b, float t)
{
    t = Clamp01(t);
    uint32_t o = 0;
    for (int s = 0; s <= 16; s += 8)
    {
        const float ca = static_cast<float>((a >> s) & 0xFF), cb = static_cast<float>((b >> s) & 0xFF);
        o |= static_cast<uint32_t>(ca + (cb - ca) * t + 0.5f) << s;
    }
    return o;
}
// A fixed 0..1 for item i (which segment leaves first in a dissolve): the same every frame.
inline float Hash(int i, int seed)
{
    uint32_t h = static_cast<uint32_t>(i) * 0x9E3779B1u ^ static_cast<uint32_t>(seed) * 0x85EBCA77u;
    h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 12, h *= 0x297A2D39u, h ^= h >> 15;
    return static_cast<float>(h & 0xFFFF) / 65535.0f;
}

// ---------------------------------------------------------------- where the triangles go
// Two lists: `dark` is drawn first with ordinary blending (the under-rims), `light` after it added to the picture.
struct Sink
{
    std::vector<Vtx>* dark = nullptr;
    std::vector<Vtx>* light = nullptr;
    unsigned tris = 0;
    // the shimmer's frame (set once per element per frame: Shimmer below)
    float scanPx = 4, scanScroll = 0, scanDepth = 0;
    float sweepY = -1e9f, sweepBand = 1, sweepGain = 0;
    float tearY = -1e9f, tearBand = 0, tearDx = 0;
    // nothing is emitted under this screen row: a vertex that would lie under it stands on it (a glow or a dark rim past
    // a band's edge, where the band ends on the screen's own edge, thins out to the row instead of being cut)
    float floorY = 1e9f;
};

// The shimmer for an element between screen rows y0 and y1 at `time`; `tear` 0..1 is a hit's flash (its first tearSec
// tears a slice). motion 1 and 2: the lines stand still, no sweep, no tear.
inline void Shimmer(Sink& s, const Look& k, float H, float y0, float y1, double time, float hitAge, int seed, int motion)
{
    s.scanPx = k.scanPeriod * H < 3 ? 3 : k.scanPeriod * H;
    s.scanDepth = k.scanDepth;
    s.scanScroll = motion ? 0 : static_cast<float>(fmod(time * k.scanSpeed * H, s.scanPx));
    s.sweepGain = 0, s.tearBand = 0;
    if (motion)
        return;
    const float ph = static_cast<float>(fmod(time / k.sweepEvery, 1.0));
    s.sweepY = y1 + (y0 - y1) * ph * 1.3f; // bottom to top, then a pause above the element
    s.sweepBand = k.sweepBand * H, s.sweepGain = k.sweepGain;
    if (hitAge >= 0 && hitAge < k.tearSec)
    {
        s.tearY = y0 + (y1 - y0) * Hash(seed, 77), s.tearBand = k.tearBand * H;
        s.tearDx = k.tearShift * H * (Hash(seed, 78) < 0.5f ? -1.0f : 1.0f);
    }
}

// One vertex of a station at `off` pixels across, coloured; `scan` 0..1 how much of the scanlines it takes.
inline Vtx At(const Sink& s, const Station& st, float off, uint32_t rgb, float alpha, float scan)
{
    Vtx v;
    v.x = st.x + st.nx * off, v.y = st.y + st.ny * off, v.z = st.z, v.rhw = st.rhw;
    if (v.y > s.floorY)
        v.y = s.floorY;
    float a = alpha * st.a;
    if (s.sweepGain > 0)
    {
        const float q = (v.y - s.sweepY) / s.sweepBand;
        if (q > -1 && q < 1)
            a *= 1 + s.sweepGain * (1 - q * q);
    }
    if (s.tearBand > 0 && fabsf(v.y - s.tearY) < s.tearBand)
        v.x += s.tearDx;
    v.col = Argb(rgb, a);
    v.u = 0.75f - 0.5f * scan * s.scanDepth, v.v = (v.y + s.scanScroll) / s.scanPx;
    return v;
}
inline void Quad(Sink& s, bool light, const Vtx& a, const Vtx& b, const Vtx& c, const Vtx& d)
{
    std::vector<Vtx>& o = light ? *s.light : *s.dark;
    o.push_back(a), o.push_back(b), o.push_back(c);
    o.push_back(a), o.push_back(c), o.push_back(d);
    s.tris += 2;
}
// A strip piece between two stations from `o0` to `o1` across, the colour's alpha a0 at o0 and a1 at o1, times each
// station's gain (g0, g1).
inline void Piece(Sink& s, bool light, const Station& p, const Station& q, float o0, float o1, uint32_t rgb, float a0, float a1,
                  float g0, float g1, float scan)
{
    Quad(s, light, At(s, p, o0, rgb, a0 * g0, scan), At(s, q, o0, rgb, a0 * g1, scan), At(s, q, o1, rgb, a1 * g1, scan),
         At(s, p, o1, rgb, a1 * g0, scan));
}

// ---------------------------------------------------------------- the parts that draw (one step between two stations)
// The dark rim under a rail of `width` centred at `off`.
inline void UnderRim(Sink& s, const Look& k, float H, const Station& p, const Station& q, float off, float width, float alpha)
{
    const float grow = k.underGrow * H < k.minUnder ? k.minUnder : k.underGrow * H, h = width / 2 + grow;
    Piece(s, false, p, q, off - h, off + h, k.underRgb, alpha * k.underAlpha, alpha * k.underAlpha, 1, 1, 0);
}
// The glow round a rail: nothing at its reach, full at the rail's middle. `gain` 1 = the look's.
inline void Glow(Sink& s, const Look& k, float H, const Station& p, const Station& q, float off, float width, uint32_t rgb,
                 float alpha, float gain, float g0, float g1, float reach = 1)
{
    const float h = width / 2 + k.glowReach * H * reach, a = alpha * k.glowAlpha * gain;
    if (a <= 0.004f)
        return;
    Piece(s, true, p, q, off - h, off, rgb, 0, a, g0, g1, 0.3f);
    Piece(s, true, p, q, off, off + h, rgb, a, 0, g0, g1, 0.3f);
}
// A lit step: the fill between two bright rims (a rail too slim for rims is one bright line).
// (`rimTone`: the rims' own colour before their lean to white; null: the fill's)
inline void Lit(Sink& s, const Look& k, float H, const Station& p, const Station& q, float off, float width, uint32_t rgb,
                float alpha, float g0, float g1, float body = 1, const uint32_t* rimTone = nullptr)
{
    float rim = k.rimW * H < 1 ? 1 : k.rimW * H;
    const uint32_t rimRgb = Mix(rimTone ? *rimTone : rgb, 0xFFFFFF, k.rimWhite);
    const float h = width / 2;
    if (width < 3.2f * rim)
    {
        Piece(s, true, p, q, off - h, off + h, rimRgb, alpha * k.rimAlpha, alpha * k.rimAlpha, g0, g1, 0.5f);
        return;
    }
    Piece(s, true, p, q, off - h, off - h + rim, rimRgb, alpha * k.rimAlpha, alpha * k.rimAlpha, g0, g1, 0.4f);
    Piece(s, true, p, q, off - h + rim, off + h - rim, rgb, alpha * k.bodyAlpha * body, alpha * k.bodyAlpha * body, g0, g1, 1);
    Piece(s, true, p, q, off + h - rim, off + h, rimRgb, alpha * k.rimAlpha, alpha * k.rimAlpha, g0, g1, 0.4f);
}
// An empty step: the outline's two long edges and a faint fill (the caps: HollowCap at the segment's ends).
inline void Hollow(Sink& s, const Look& k, float H, const Station& p, const Station& q, float off, float width, uint32_t rgb,
                   float alpha, float gain = 1)
{
    const float rim = k.rimW * H * 0.8f < 1 ? 1 : k.rimW * H * 0.8f, h = width / 2, a = alpha * k.hollowAlpha * gain;
    if (width < 3.2f * rim)
    {
        Piece(s, true, p, q, off - h, off + h, rgb, a * 0.7f, a * 0.7f, 1, 1, 0.5f);
        return;
    }
    Piece(s, true, p, q, off - h, off - h + rim, rgb, a, a, 1, 1, 0.4f);
    Piece(s, true, p, q, off + h - rim, off + h, rgb, a, a, 1, 1, 0.4f);
    if (k.hollowFill > 0)
        Piece(s, true, p, q, off - h + rim, off + h - rim, rgb, alpha * k.hollowFill, alpha * k.hollowFill, 1, 1, 1);
}
// How far station q stands from the line across station p: the distance along the path while the across is the path's
// perpendicular, less where it leans (a band's cells meeting the screen's bottom edge).
inline float AcrossDist(const Station& p, const Station& q)
{
    const float n = sqrtf(p.nx * p.nx + p.ny * p.ny);
    return n > 1e-6f ? fabsf((q.x - p.x) * p.ny - (q.y - p.y) * p.nx) / n : 0.0f;
}
// The outline's cap at station p, toward q (the segment's first or last station and its neighbour). `leaning`: its
// thickness measured across its own line (the stations' across leans from the path's perpendicular).
inline void HollowCap(Sink& s, const Look& k, float H, const Station& p, const Station& q, float off, float width, uint32_t rgb,
                      float alpha, float gain = 1, bool leaning = false)
{
    const float rim = k.rimW * H * 0.8f < 1 ? 1 : k.rimW * H * 0.8f;
    if (width < 3.2f * rim)
        return;
    alpha *= gain;
    const float len = leaning ? AcrossDist(p, q) : sqrtf((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y));
    if (len < 0.5f)
        return;
    const float t = rim / len > 1 ? 1 : rim / len;
    Station m = p;
    m.x = p.x + (q.x - p.x) * t, m.y = p.y + (q.y - p.y) * t;
    const float h = width / 2 - rim, a = alpha * k.hollowAlpha;
    Piece(s, true, p, m, off - h, off + h, rgb, a, a, 1, 1, 0.4f);
}
// Light falling from a rail: full at the rail (station p, q), nothing at its far end (pf, qf: the same places moved
// away from the rail, with their own depth).
inline void Curtain(Sink& s, const Look& k, const Station& p, const Station& q, const Station& pf, const Station& qf, float off,
                    uint32_t rgb, float alpha)
{
    const float a = alpha * k.curtainAlpha;
    if (a <= 0.004f)
        return;
    Quad(s, true, At(s, p, off, rgb, a, 1), At(s, q, off, rgb, a, 1), At(s, qf, off, rgb, 0, 1), At(s, pf, off, rgb, 0, 1));
}

// ---------------------------------------------------------------- the parts that move
// Energy along the lit part: packets running from the path's start. Returns the gain to add to 1 at place d.
inline float FlowAt(const Look& k, float d, double time, int motion)
{
    if (motion || k.flowEvery <= 0)
        return 0;
    float x = static_cast<float>(fmod(d / k.flowEvery - time * k.flowSpeed / k.flowEvery, 1.0));
    if (x < 0)
        x += 1;
    const float w = k.flowLen / k.flowEvery; // the packet's share of its period
    if (x >= w)
        return 0;
    const float q = x / w; // 0 the tail .. 1 the head
    return k.flowGain * q * q * (3 - 2 * q) * (q > 0.9f ? (1 - q) / 0.1f : 1.0f);
}

// An element's coming and going. Coming: a draw-on sweep along the path with a bright head, then ONE flicker of one whole
// cycle at 3 a second: lit for its first kFlickerHalf seconds, dimmed for the next, then
// standing. Going: its segments wink out one by one. motion 1: plain fades; 2: cuts.
constexpr float kFlickerHalf = 1.0f / 6.0f; // half a cycle of 3 a second
constexpr float kFlickerDip = 0.3f;         // the dimmed half's light
struct Appear
{
    float vis = 0;       // 0 gone .. 1 standing
    bool rising = false; // the last change was a coming
    bool want = false;
    float age = 99;      // seconds since the last coming began (its one flicker runs on this clock, not on vis)
    // (round 15, audit 285_ 2.2: a coming must not delay the read) places from keepLo to keepHi stand at full light from
    // the coming's first frame, outside its sweep and flicker (the cell a value ends in, the part just lost); none by default
    float keepLo = 2, keepHi = -1;

    void Step(float dt, bool wantNow, float inSec, float outSec, int motion)
    {
        if (wantNow != want)
            want = wantNow, rising = wantNow, age = wantNow ? 0.0f : age;
        age = age < 99 ? age + dt : age;
        if (motion == 2)
        {
            vis = want ? 1.0f : 0.0f;
            return;
        }
        const float r = dt / (want ? (inSec > 0.01f ? inSec : 0.01f) : (outSec > 0.01f ? outSec : 0.01f));
        vis = want ? (vis + r > 1 ? 1 : vis + r) : (vis - r < 0 ? 0 : vis - r);
    }
    bool Shown() const { return vis > 0.004f; }
    // The alpha of the segment at place p (0..1 along the path) with its fixed hash h.
    float Segment(const Look& k, float p, float h, int motion) const
    {
        // the one flicker: its dimmed half, on the clock (an element that has come in faster than the cycle waits for it)
        const float fl = !motion && rising && want && age >= kFlickerHalf && age < 2 * kFlickerHalf ? kFlickerDip : 1.0f;
        if (rising && want && vis > 0 && p >= keepLo && p <= keepHi)
            return 1.0f;
        if (vis >= 1)
            return fl;
        if (vis <= 0)
            return 0;
        if (motion)
            return vis;
        if (rising)
        {
            // the sweep reaches the path's end at vis 0.7
            const float front = vis / 0.7f, lead = front - p;
            if (lead < 0)
                return 0;
            return fl * (1 + k.headGain * (lead < 0.12f ? 1 - lead / 0.12f : 0));
        }
        return Smooth((vis - 0.72f * h) / 0.28f);
    }
};

// A one-shot that decays to nothing in `sec`: a hit's flash.
struct Pulse
{
    float v = 0, age = 99;
    void Fire() { v = 1, age = 0; }
    void Step(float dt, float sec)
    {
        age += dt;
        v = sec > 0 ? (v - dt / sec < 0 ? 0 : v - dt / sec) : 0;
    }
};

// The trailing ghost of a lost value: it stays where the value was for ghostHold, then falls after it.
struct Ghost
{
    float v = -1, hold = 0;
    float Step(const Look& k, float dt, float value, int motion)
    {
        if (v < 0 || value >= v || motion == 2)
        {
            v = value, hold = 0;
            return v;
        }
        hold += dt;
        if (hold > k.ghostHold)
            v += (value - v) * (1 - expf(-dt / k.ghostTau));
        if (v - value < 0.004f)
            v = value, hold = 0;
        return v;
    }
    void Hit() { hold = 0; } // a new loss: the ghost holds again
};

// ---------------------------------------------------------------- a whole segmented gauge
struct BandIn
{
    const Station* st = nullptr; // segs * per stations: segment i's are st[i * per .. i * per + per - 1]
    int segs = 0, per = 0;
    float off = 0;       // the band's middle, pixels across from the path
    float width = 0;     // pixels
    float lit = 0;       // 0..1 of the path lit, from its start
    float ghost = 0;     // the value just lost (>= lit), still shown fading; under lit: none
    uint32_t rgb = 0;
    float alpha = 1;
    float glow = 1;      // the glow's gain (the low state's breath and a flash raise it)
    float flash = 0;     // a hit's flash, 0..1: the lit part leans to white
    float flow = 1;      // 0 no energy flow .. 1 the look's
    float reach = 1;     // the glow's reach, of the look's (rails packed close: less)
    double time = 0;
    const Appear* appear = nullptr;
    int seed = 0, motion = 0;
    float H = 0;
    bool rising = false; // the value climbs: the last lit segment is a bright front
    bool endMark = true; // the mark across the lit part's end (the look's endMark)
    // a meter in its effect's own colours: the lit part's colours from its end (ramp[0], the head) back to the path's
    // start (ramp[nRamp - 1]); none: rgb throughout. The empty part's outline keeps rgb.
    const uint32_t* ramp = nullptr;
    int nRamp = 0;
    float litGain = 1;   // the lit part's light times this (a flame's flicker); the fill's extent is never touched
    bool flowIn = false; // the energy runs toward the path's start (gathering) instead of away from it
    // the fill's light times this (a dark hue holds its contrast by more light, never by a paler colour); the rims in a
    // colour of their own (null: the fill's)
    float bodyGain = 1;
    const uint32_t* rimTone = nullptr;
    // the segment the value ends in is lit up to the value itself, its rest an outline (off: a segment is lit whole once
    // the value passes its middle, so 95 % lights ten of ten); the stations' `d` is the value's place
    bool partial = false;
    // the stations' across may lean from the path's perpendicular (cells meeting the screen's bottom edge): the caps and
    // the end mark keep their thickness measured across their own line, not along the path
    bool leaning = false;
    // the end mark's light on a cut leaning 60 degrees or more from square (a last cut along the bottom edge, where a
    // full mark lies along the edge and reads as a stray line), by the lean between; 1 as on a square cut. Its overhang
    // past the band shrinks with the lean the same way, so it spans the band's own end.
    float leanMark = 1;
    // the mark inside a cell whose stations fan out (a last cell whose inner edge is shorter than its outer) as a strip of
    // one thickness along the cut's own line; off: a share of the way back to the cell's start at every offset, which is
    // a wedge there (three times the mark's thickness at the outer edge)
    bool markEven = false;
    // (round 17, audit 309_ J2.5) the part just lost as a flat block of this colour at `lostFill` with an edge of it
    // (0: the pale outline as before); the end mark's colour and its length along the band (x minMark)
    uint32_t lostRgb = 0;
    float lostFill = 0;
    uint32_t lostFillRgb = 0; // (309_ C2 rule 3) the block's own colour when its edge differs (0: lostRgb)
    uint32_t FillRgb() const { return lostFillRgb ? lostFillRgb : lostRgb; }
    uint32_t markRgb = 0xFFFFFF;
    float markGrow = 1;
};
// How far a mark on the cut at station p leans from square, toward q (its neighbour along the band): 0 a square cut, 1
// a cut leaning 60 degrees or more (its across distance half the distance along).
inline float MarkLean(const Station& p, const Station& q)
{
    const float along = sqrtf((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y));
    if (along < 1e-4f)
        return 0;
    const float c = AcrossDist(p, q) / along, t = (1 - c) / 0.5f;
    return t < 0 ? 0 : t > 1 ? 1 : t;
}
// The area of the quad (x0, y0) .. (x3, y3), its corners in order. Measured from its first corner: with screen
// coordinates in the thousands the shoelace's products would lose a tenth of a per cent of a small quad's area in float.
inline float QuadArea(float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3)
{
    x1 -= x0, y1 -= y0, x2 -= x0, y2 -= y0, x3 -= x0, y3 -= y0;
    const float s = x1 * y2 - x2 * y1 + x2 * y3 - x3 * y2;
    return s < 0 ? -s / 2 : s / 2;
}
// Where along a segmented band's stations (their place `d`) the band's own drawn length reaches `value` of its whole
// drawn length. Where the cuts are shared by bands of different lengths (an outer band runs further than an inner one
// before both meet the bottom edge), a value at the same `d` lights a different share of each band (50 % lit 45 % of
// one, 53 % of the other); lit to this place instead, each band shows the value as its own share. `width` > 0: by the
// band's drawn AREA (off +- width / 2, the quads between the stations: what the eye weighs, the cuts leaning differently
// at a step's two ends), else by the length of its middle line. A value on a segment's end gives that segment's end in
// `d` terms ((i + 1) / segs: lit whole); 0 and 1 and anything outside are kept.
inline float BandPlace(const Station* st, int segs, int per, float off, float value, float width = 0)
{
    if (!st || segs <= 0 || per < 2 || !(value > 0) || value >= 1)
        return value;
    auto len = [&](const Station& a, const Station& c) {
        if (width > 0)
        {
            const float lo = off - width / 2, hi = off + width / 2;
            // (measured from the quad's first corner: screen coordinates in the thousands lose a tenth of a per cent of
            // a small quad's area in float otherwise)
            return QuadArea(a.x + a.nx * lo, a.y + a.ny * lo, c.x + c.nx * lo, c.y + c.ny * lo, c.x + c.nx * hi, c.y + c.ny * hi,
                            a.x + a.nx * hi, a.y + a.ny * hi);
        }
        const float dx = c.x + c.nx * off - a.x - a.nx * off, dy = c.y + c.ny * off - a.y - a.ny * off;
        return sqrtf(dx * dx + dy * dy);
    };
    float all = 0;
    for (int i = 0; i < segs; ++i)
        for (int j = 0; j + 1 < per; ++j)
            all += len(st[i * per + j], st[i * per + j + 1]);
    if (all <= 0)
        return value;
    const float want = value * all;
    float sum = 0;
    for (int i = 0; i < segs; ++i)
        for (int j = 0; j + 1 < per; ++j)
        {
            const Station& a = st[i * per + j];
            const Station& c = st[i * per + j + 1];
            const float l = len(a, c);
            if (sum + l >= want)
            {
                float t = l > 1e-6f ? (want - sum) / l : 1.0f;
                if (width > 0 && l > 1e-6f)
                {
                    // (by area, the part up to t of a piece is alpha t + beta t^2 where its two stations differ in
                    // length, as where a cell narrows to the row; told from the piece's first half)
                    Station mid = a;
                    mid.x = (a.x + c.x) / 2, mid.y = (a.y + c.y) / 2, mid.nx = (a.nx + c.nx) / 2, mid.ny = (a.ny + c.ny) / 2;
                    const float h = len(a, mid), beta = 2 * l - 4 * h, alpha = 4 * h - l, w = want - sum;
                    const float disc = alpha * alpha + 4 * beta * w;
                    if (fabsf(beta) > 1e-5f * l && disc >= 0 && alpha > 0)
                    {
                        // (the root in the form without the difference of two near numbers: with beta small against
                        // alpha, (-alpha + sqrt(disc)) / (2 beta) loses its digits in float)
                        const float q = 2 * w / (alpha + sqrtf(disc));
                        t = q < 0 ? 0 : q > 1 ? 1 : q;
                    }
                }
                if (j + 2 == per && t > 1 - 1e-4f)
                    return (i + 1.0f) / segs;
                return a.d + (c.d - a.d) * t;
            }
            sum += l;
        }
    return value;
}

// The colour at share u (0 the head .. 1 the path's start) of a ramp of n colours.
inline uint32_t RampAt(const uint32_t* ramp, int n, float u)
{
    if (n <= 1)
        return n == 1 ? ramp[0] : 0;
    const float x = Clamp01(u) * (n - 1);
    const int i = x >= n - 1 ? n - 2 : static_cast<int>(x);
    return Mix(ramp[i], ramp[i + 1], x - i);
}

// The point a share t of the way from a to b (every value carried).
inline Station Mid(const Station& a, const Station& b, float t)
{
    Station o;
    o.x = a.x + (b.x - a.x) * t, o.y = a.y + (b.y - a.y) * t, o.nx = a.nx + (b.nx - a.nx) * t, o.ny = a.ny + (b.ny - a.ny) * t;
    o.z = a.z + (b.z - a.z) * t, o.rhw = a.rhw + (b.rhw - a.rhw) * t, o.d = a.d + (b.d - a.d) * t, o.a = a.a + (b.a - a.a) * t;
    return o;
}
// Whether segment i of n is lit whole: its middle passed, or with `partial` its end reached.
inline bool SegLit(int i, int n, float lit, bool partial)
{
    return partial ? (i + 1.0f) / n <= lit + 1e-4f : (i + 0.5f) / n <= lit;
}

inline void Band(Sink& s, const Look& k, const BandIn& b)
{
    if (!b.st || b.segs <= 0 || b.per < 2 || b.alpha <= 0.004f)
        return;
    const uint32_t litRgb = Mix(b.rgb, 0xFFFFFF, b.flash * k.flashWhite);
    const float glowGain = b.glow + k.flashGlow * b.flash;
    // readable however slim: the width's floor, and a slim band's darker rim, fuller fill and stronger outline
    const float width = Wide(k, b.width), slim = Slimness(k, b.H, width);
    const float under = 1 + (k.slimUnder - 1) * slim, body = 1 + (k.slimBody - 1) * slim, outline = 1 + (k.slimHollow - 1) * slim;
    bool markDone = false;
    for (int i = 0; i < b.segs; ++i)
    {
        const float p = (i + 0.5f) / b.segs;
        const float seg = b.alpha * (b.appear ? b.appear->Segment(k, p, Hash(i, b.seed), b.motion) : 1.0f);
        if (seg <= 0.004f)
            continue;
        const Station* st = b.st + i * b.per;
        // (`partial`: the segment the value ends in - lit from its start to the value, an outline beyond)
        const bool part = b.partial && !SegLit(i, b.segs, b.lit, true) && b.lit > st[0].d + 1e-4f;
        const bool lit = SegLit(i, b.segs, b.lit, b.partial), gone = !lit && !part && p <= b.ghost;
        const bool front = (lit || part) && b.rising && (i + 1.5f) / b.segs > b.lit;
        if (part)
        {
            const float one = seg > 1 ? 1 : seg;
            const bool pale = b.ghost > b.lit + 0.25f / b.segs; // (the part just lost: the outline's pale colour)
            const bool block = pale && b.lostRgb != 0;          // (round 17: ... or the flat block with its edge)
            const uint32_t hollowRgb = block ? b.lostRgb : pale ? Mix(b.rgb, 0xFFFFFF, k.ghostWhite) : b.rgb;
            const float hollowGain = block ? outline : pale ? outline * k.ghostGain : outline;
            const float mm = k.minMark * b.markGrow;
            Station cut = st[0];
            for (int j = 0; j + 1 < b.per; ++j)
            {
                const Station& a = st[j];
                const Station& c = st[j + 1];
                UnderRim(s, k, b.H, a, c, b.off, width, one * under);
                const float t = c.d - a.d > 1e-6f ? (b.lit - a.d) / (c.d - a.d) : 1.0f;
                auto gainAt = [&](float d) {
                    return (1 + b.flow * FlowAt(k, (b.flowIn ? -1.0f : 1.0f) * d, b.time, b.motion) + (front ? 0.6f : 0)) * b.litGain;
                };
                if (t <= 0)
                {
                    if (block)
                        Piece(s, false, a, c, b.off - width / 2, b.off + width / 2, b.FillRgb(), one * b.lostFill, one * b.lostFill, 1, 1, 0);
                    Hollow(s, k, b.H, a, c, b.off, width, hollowRgb, one, hollowGain);
                    continue;
                }
                const Station m = t >= 1 ? c : Mid(a, c, t); // (the lit part of this step: to the value or whole)
                Glow(s, k, b.H, a, m, b.off, width, litRgb, seg, glowGain, gainAt(a.d), gainAt(m.d), b.reach);
                Lit(s, k, b.H, a, m, b.off, width, litRgb, seg, gainAt(a.d), gainAt(m.d), body * b.bodyGain, b.rimTone);
                if (t < 1 && block)
                    Piece(s, false, m, c, b.off - width / 2, b.off + width / 2, b.FillRgb(), one * b.lostFill, one * b.lostFill, 1, 1, 0);
                if (t < 1)
                    Hollow(s, k, b.H, m, c, b.off, width, hollowRgb, one, hollowGain);
                cut = m; // (the lit part's end so far)
            }
            if (b.lit < st[b.per - 1].d)
                HollowCap(s, k, b.H, st[b.per - 1], st[b.per - 2], b.off, width, hollowRgb, one, hollowGain, b.leaning);
            // the mark at the value itself, back from it into the lit part
            if (b.endMark && k.endMark > 0)
            {
                const float len = b.leaning ? AcrossDist(cut, st[0]) : sqrtf((st[0].x - cut.x) * (st[0].x - cut.x) + (st[0].y - cut.y) * (st[0].y - cut.y));
                if (len > 0.5f)
                {
                    Station m = Mid(cut, st[0], mm / len > 1 ? 1 : mm / len);
                    const float nl = sqrtf(cut.nx * cut.nx + cut.ny * cut.ny);
                    if (b.markEven && nl > 1e-6f)
                    {
                        // the cut's own line moved minMark toward the cell's start (told at the band's middle line)
                        float px = -cut.ny / nl, py = cut.nx / nl;
                        if ((st[0].x + st[0].nx * b.off - cut.x - cut.nx * b.off) * px + (st[0].y + st[0].ny * b.off - cut.y - cut.ny * b.off) * py < 0)
                            px = -px, py = -py;
                        m = cut, m.x += px * mm, m.y += py * mm;
                    }
                    // (calmer on a turned cut; with markEven, every other cell's mark: its brightness, and its reach
                    // past the band in pixels - the fanned cut's across line is longer than the band is wide, so the
                    // reach is told on that line's own scale)
                    const float lean = b.leaning && !b.markEven ? MarkLean(cut, st[0]) : 0.0f;
                    const float grow = (k.endGrow * b.H < 1.5f ? 1.5f : k.endGrow * b.H) / (b.markEven ? (nl > 0.05f ? nl : 0.05f) : 1);
                    const float h = width / 2 + (1 - lean) * grow, al = one * k.endMark * (1 - lean * (1 - b.leanMark));
                    Piece(s, true, m, cut, b.off - h, b.off + h, b.markRgb, al, al, 1, 1, 0);
                }
            }
            markDone = true;
            continue;
        }
        for (int j = 0; j + 1 < b.per; ++j)
        {
            const Station& a = st[j];
            const Station& c = st[j + 1];
            UnderRim(s, k, b.H, a, c, b.off, width, (seg > 1 ? 1 : seg) * under);
            if (lit)
            {
                const float dir = b.flowIn ? -1.0f : 1.0f;
                const float g0 = (1 + b.flow * FlowAt(k, dir * a.d, b.time, b.motion) + (front ? 0.6f : 0)) * b.litGain,
                            g1 = (1 + b.flow * FlowAt(k, dir * c.d, b.time, b.motion) + (front ? 0.6f : 0)) * b.litGain;
                // (a ramp: this piece's colour is the ramp's at its middle, by its place between the head and the start)
                const uint32_t rgb = b.ramp && b.nRamp > 0 && b.lit > 0.001f
                                         ? Mix(RampAt(b.ramp, b.nRamp, 1 - (a.d + c.d) / 2 / b.lit), 0xFFFFFF, b.flash * k.flashWhite)
                                         : litRgb;
                Glow(s, k, b.H, a, c, b.off, width, rgb, seg, glowGain, g0, g1, b.reach);
                Lit(s, k, b.H, a, c, b.off, width, rgb, seg, g0, g1, body * b.bodyGain, b.rimTone);
            }
            else if (gone && b.lostRgb) // (round 17) the part just lost: a flat dark block of the alarm's red, its edge red
            {
                const float one = seg > 1 ? 1 : seg;
                Piece(s, false, a, c, b.off - width / 2, b.off + width / 2, b.FillRgb(), one * b.lostFill, one * b.lostFill, 1, 1, 0);
                Hollow(s, k, b.H, a, c, b.off, width, b.lostRgb, one, outline);
            }
            else if (gone) // the part just lost: a pale outline, never a fill (it must not read as value), falling fast
                Hollow(s, k, b.H, a, c, b.off, width, Mix(b.rgb, 0xFFFFFF, k.ghostWhite), seg > 1 ? 1 : seg, outline * k.ghostGain);
            else
                Hollow(s, k, b.H, a, c, b.off, width, b.rgb, seg > 1 ? 1 : seg, outline);
        }
        if (!lit)
        {
            const uint32_t rgb = gone ? (b.lostRgb ? b.lostRgb : Mix(b.rgb, 0xFFFFFF, k.ghostWhite)) : b.rgb;
            const float gain = gone ? (b.lostRgb ? outline : outline * k.ghostGain) : outline;
            HollowCap(s, k, b.H, st[0], st[1], b.off, width, rgb, seg > 1 ? 1 : seg, gain, b.leaning);
            HollowCap(s, k, b.H, st[b.per - 1], st[b.per - 2], b.off, width, rgb, seg > 1 ? 1 : seg, gain, b.leaning);
        }
    }
    // the lit part's end: one mark across the band, a little taller than it, over every effect (a segment lit in part
    // carries its own, above)
    int n = 0;
    while (n < b.segs && SegLit(n, b.segs, b.lit, b.partial))
        ++n;
    if (b.endMark && k.endMark > 0 && n > 0 && n < b.segs && !markDone)
    {
        const Station* st = b.st + (n - 1) * b.per;
        const Station& p = st[b.per - 1];
        const Station& q = st[b.per - 2];
        const float seg = b.alpha * (b.appear ? b.appear->Segment(k, (n - 0.5f) / b.segs, Hash(n - 1, b.seed), b.motion) : 1.0f);
        const float len = b.leaning ? AcrossDist(p, q) : sqrtf((q.x - p.x) * (q.x - p.x) + (q.y - p.y) * (q.y - p.y));
        if (len > 0.5f && seg > 0.004f)
        {
            const float t = k.minMark * b.markGrow / len > 1 ? 1 : k.minMark * b.markGrow / len;
            Station m = p;
            m.x = p.x + (q.x - p.x) * t, m.y = p.y + (q.y - p.y) * t;
            const float lean = b.leaning ? MarkLean(p, q) : 0.0f; // (calmer on a turned cut)
            const float h = width / 2 + (1 - lean) * (k.endGrow * b.H < 1.5f ? 1.5f : k.endGrow * b.H),
                        al = (seg > 1 ? 1 : seg) * k.endMark * (1 - lean * (1 - b.leanMark));
            Piece(s, true, m, p, b.off - h, b.off + h, b.markRgb, al, al, 1, 1, 0);
        }
    }
}

// ---------------------------------------------------------------- a whole continuous gauge
// One unbroken band along n stations whose places `d` rise from 0 to 1 (for a value that moves fast and evenly, as the
// weapon energy): the same parts as Band - the dark rim under it, the fill between two bright rims, the glow, the empty
// part and the part just lost as outlines, the mark at the fill's end - but the fill ends EXACTLY at `lit` (the step the
// value ends in is cut there), so the value reads without steps.
struct RunIn
{
    const Station* st = nullptr;
    int n = 0;
    float off = 0, width = 0;
    float lit = 0;   // 0..1 of the path lit, from its start
    float ghost = 0; // the value just lost (>= lit), an outline; under lit: none
    uint32_t rgb = 0;
    float alpha = 1, glow = 1, reach = 1, bodyGain = 1;
    const uint32_t* rimTone = nullptr;
    // the path as rimCount places, each with its own colour for the rims and the glow of its lit part and its own glow
    // (1 = the band's): the fill between them stays `rgb`, one, to the value
    const uint32_t* rimTones = nullptr;
    const float* rimGlows = nullptr;
    int rimCount = 0;
    // the places' ends, rimCount + 1 rising shares of the path from 0 to 1 (null: equal places) - a place may then
    // stand anywhere and move from frame to frame (a pulse travelling along the band)
    const float* rimEdges = nullptr;
    // ... and each place's share of the fill's light (null: all of it) - a place that carries its own colour over the
    // fill (drawn by the caller) takes the fill's back, so that colour shows; the rims stay
    const float* rimBodies = nullptr;
    const Appear* appear = nullptr;
    int seed = 0, motion = 0;
    float H = 0;
    bool rising = false; // the value climbs: the fill's last part is a bright front
    bool endMark = true;
};
inline void Run(Sink& s, const Look& k, const RunIn& b)
{
    if (!b.st || b.n < 2 || b.alpha <= 0.004f)
        return;
    const float width = Wide(k, b.width), slim = Slimness(k, b.H, width);
    const float under = 1 + (k.slimUnder - 1) * slim, body = 1 + (k.slimBody - 1) * slim, outline = 1 + (k.slimHollow - 1) * slim;
    const float lit = Clamp01(b.lit), ghost = b.ghost > lit ? Clamp01(b.ghost) : lit;
    const uint32_t pale = Mix(b.rgb, 0xFFFFFF, k.ghostWhite);
    auto vis = [&](float d, int j) { return b.alpha * (b.appear ? b.appear->Segment(k, d, Hash(j, b.seed), b.motion) : 1.0f); };
    auto front = [&](float d) { return 1 + (b.rising ? 0.6f * Smooth(1 - (lit - d) / 0.10f) : 0.0f); };
    for (int j = 0; j + 1 < b.n; ++j)
    {
        const Station& a = b.st[j];
        const Station& c = b.st[j + 1];
        const float span = c.d - a.d, seg = vis((a.d + c.d) / 2, j);
        if (seg <= 0.004f || span <= 1e-6f)
            continue;
        const float one = seg > 1 ? 1 : seg;
        UnderRim(s, k, b.H, a, c, b.off, width, one * under);
        // the step's three parts: lit up to `lit`, the part just lost up to `ghost`, empty beyond
        const float cut[4] = {a.d, lit < a.d ? a.d : lit > c.d ? c.d : lit, ghost < a.d ? a.d : ghost > c.d ? c.d : ghost, c.d};
        for (int part = 0; part < 3; ++part)
        {
            if (cut[part + 1] - cut[part] <= 1e-5f)
                continue;
            const Station p = Mid(a, c, (cut[part] - a.d) / span), q = Mid(a, c, (cut[part + 1] - a.d) / span);
            if (part == 0 && b.rimTones && b.rimCount > 0)
            {
                // the lit part place by place, cut at the places' ends
                for (int place = 0; place < b.rimCount; ++place)
                {
                    const float e0 = b.rimEdges ? b.rimEdges[place] : float(place) / b.rimCount;
                    const float e1 = b.rimEdges ? b.rimEdges[place + 1] : float(place + 1) / b.rimCount;
                    const float d0 = cut[0] > e0 ? cut[0] : e0, d1 = cut[1] < e1 ? cut[1] : e1;
                    if (d1 - d0 <= 1e-5f)
                        continue;
                    const Station u = Mid(a, c, (d0 - a.d) / span), v = Mid(a, c, (d1 - a.d) / span);
                    // (a place's glow also lifts its fill and rims a little: a third of the glow's change, never under 0.8)
                    const float glow = b.rimGlows ? b.rimGlows[place] : 1.0f, lift = 1 + 0.35f * (glow - 1) < 0.8f ? 0.8f : 1 + 0.35f * (glow - 1);
                    Glow(s, k, b.H, u, v, b.off, width, b.rimTones[place], seg, b.glow * glow, front(u.d), front(v.d), b.reach);
                    Lit(s, k, b.H, u, v, b.off, width, b.rgb, seg, front(u.d) * lift, front(v.d) * lift,
                        body * b.bodyGain * (b.rimBodies ? b.rimBodies[place] : 1.0f), &b.rimTones[place]);
                }
            }
            else if (part == 0)
            {
                Glow(s, k, b.H, p, q, b.off, width, b.rgb, seg, b.glow, front(p.d), front(q.d), b.reach);
                Lit(s, k, b.H, p, q, b.off, width, b.rgb, seg, front(p.d), front(q.d), body * b.bodyGain, b.rimTone);
            }
            else // (the part just lost: a pale outline, never a fill - Band's rule)
                Hollow(s, k, b.H, p, q, b.off, width, part == 1 ? pale : b.rgb, one, part == 1 ? outline * k.ghostGain : outline);
        }
    }
    // the outline's caps: at the path's far end while anything is empty, at its start while nothing is lit
    if (lit < 0.999f)
    {
        const float seg = vis(1, b.n - 2);
        if (seg > 0.004f)
            HollowCap(s, k, b.H, b.st[b.n - 1], b.st[b.n - 2], b.off, width, ghost >= 0.999f ? pale : b.rgb, seg > 1 ? 1 : seg,
                      ghost >= 0.999f ? outline * k.ghostGain : outline);
    }
    if (lit <= 0.001f)
    {
        const float seg = vis(0, 0);
        if (seg > 0.004f)
            HollowCap(s, k, b.H, b.st[0], b.st[1], b.off, width, ghost > 0.001f ? pale : b.rgb, seg > 1 ? 1 : seg,
                      ghost > 0.001f ? outline * k.ghostGain : outline);
    }
    // the fill's end: one mark across the band at the value itself, a little taller than the band, over every effect
    if (b.endMark && k.endMark > 0 && lit > 0.004f && lit < 0.996f)
        for (int j = 0; j + 1 < b.n; ++j)
        {
            const Station& a = b.st[j];
            const Station& c = b.st[j + 1];
            if (lit < a.d || lit > c.d || c.d - a.d <= 1e-6f)
                continue;
            const float seg = vis(lit, j), len = sqrtf((c.x - a.x) * (c.x - a.x) + (c.y - a.y) * (c.y - a.y));
            if (len > 0.01f && seg > 0.004f)
            {
                const float t = (lit - a.d) / (c.d - a.d), back = t - k.minMark / len;
                const Station m = Mid(a, c, t), p = Mid(a, c, back);
                const float h = width / 2 + (k.endGrow * b.H < 1.5f ? 1.5f : k.endGrow * b.H), al = (seg > 1 ? 1 : seg) * k.endMark;
                Piece(s, true, p, m, b.off - h, b.off + h, 0xFFFFFF, al, al, 1, 1, 0);
            }
            break;
        }
}

// ---------------------------------------------------------------- a curved band that ends on a straight edge
// A band between two circles round one centre (rIn, rOut), cut by a screen row over that centre: `segs` cells from the
// crown (straight over the centre) down one side to the row. The last cell is skewed so that it meets the row exactly,
// with nothing between it and the row, and still reads as every other cell of its meter. Every cut between two cells
// stands along the radius; only the last cell's far end is the row itself - each of its two long edges runs on along its
// own circle to where that circle meets the row, so the cell is whole on the screen. `step`, one cell's angle, is solved
// (EdgeSolve) so that the last cell's drawn area is every other cell's: each cell holds the same share of the value and
// the band's cells fit its own length exactly. Two bands of one arch get different steps (the outer one runs further
// before it meets the row), so their cuts do not line up: each meter has its own cell size.
struct EdgeBand
{
    float cx = 0, cy = 0;    // the circles' centre (under the row)
    float rowY = 0;          // the row the band ends on
    float R = 1;             // the path's radius: a station's offsets are measured from it
    float rIn = 1, rOut = 2; // the band's own two edges
    int segs = 10;
    float gap = 0;           // the cut between two cells, of a cell
    bool upright = false;    // the last cell's inner lines along the radius too, cut off by the row (EdgeAt)
    float start = 0;         // (round 18) the angle from the crown where the first cell begins (0: at the crown; the ship
                             // circle that splits the arch leaves the middle to itself)
    // (round 19, `hug19`; the owner, 22 Nov: "leave no gap between the ship circle and the first cells, so the first cells
    // ... need to curve right around the ship circle, similar to how the edge cells hug the bottom of the screen with 0
    // gap") the first cell's near end is the circle itself: each long edge runs to its own meeting point with the circle
    // (hsIn, hsOut: angles from the crown), and the end between them follows the circle through its middle point (two
    // chords). `start` then is only the place the cell's area is counted from (the caller solves it: every cell the
    // same area, as the last one).
    bool hug = false;
    float hubCx = 0, hubCy = 0, hubR = 0, hsIn = 0, hsOut = 0;
    // as solved:
    float step = 0;          // one cell's angle
    float lastIn = 0, lastOut = 0; // the last cell's inner and outer edge, of a square-cut cell's drawn length
    float lastArea = 0;      // ... and its drawn area, of a square-cut cell's (1: reads the same)
};
// The angle from the crown at which the circle of radius r meets the band's row (0: it never comes down to it).
inline float EdgeMeet(const EdgeBand& b, float r)
{
    const float c = (b.cy - b.rowY) / (r > 1 ? r : 1);
    return acosf(c < -1 ? -1 : c > 1 ? 1 : c);
}
// The station at place d (0 the crown .. 1 the band's end; cell i's drawn part runs from (i + gap / 2) / segs to
// (i + 1 - gap / 2) / segs) on the left (side -1) or right (+1) half. Up to the last cell: along the radius. In the last
// cell: a straight line through the two edges' own points, turning from the radius (its start) to the row (its end).
// (`upright`: the last cell's shape is the same, its inner lines are not - each stands along the radius like every other
// cell's, from the outer edge in to the inner edge or, past where that edge has met the row, to the row. So a value that
// ends inside the cell ends on an upright line, as in every other cell; the line shortens toward the cell's far corner
// instead of lying down onto the row. The first half of the cell's places runs to where the inner edge meets the row, the
// second half on to where the outer edge does: with an odd count of stations to a cell one stands on that corner and the
// cell's outline is exact.)
inline void EdgeAt(const EdgeBand& b, int side, float d, Station& st)
{
    const float x = Clamp01(d) * b.segs;
    int i = static_cast<int>(x);
    i = i > b.segs - 1 ? b.segs - 1 : i;
    const float f = x - i, th0 = b.start + (b.segs - 1 + b.gap / 2) * b.step;
    st = Station();
    st.d = d;
    // (round 19, `hug`) the first cell: from the circle to its own far cut along the radius. Its first station runs from
    // the circle's middle point between the two edges' meeting points (inner side) to the outer edge's (B); the second
    // from the inner edge's (A) to the outer edge a third of the way on; then both edges on to the far cut. The quads'
    // diagonal starts at the middle point (Quad: a-c), which is the end's one inward corner, so nothing is drawn inside
    // the circle but the two chords' slivers.
    if (b.hug && i == 0 && b.segs > 1 && f > b.gap / 2 - 1e-4f)
    {
        const float a1 = b.start + (1 - b.gap / 2) * b.step;
        if (a1 > b.hsIn + 1e-4f && a1 > b.hsOut + 1e-4f)
        {
            const float s = Clamp01((f - b.gap / 2) / (1 - b.gap > 1e-3f ? 1 - b.gap : 1e-3f));
            const float span = b.rOut - b.rIn > 1e-3f ? b.rOut - b.rIn : 1e-3f;
            auto on = [&](float r, float a, float& x, float& y) { x = b.cx + side * r * sinf(a), y = b.cy - r * cosf(a); };
            float x1, y1, x2, y2;
            const float k0 = 1.0f / 4; // (the second station's place: per 5, j = 1)
            if (s < k0 * 0.5f) // the first station: the circle's middle point -> B
            {
                float ax, ay, bx, by;
                on(b.rIn, b.hsIn, ax, ay), on(b.rOut, b.hsOut, bx, by);
                const float ta = atan2f(ay - b.hubCy, ax - b.hubCx), tb = atan2f(by - b.hubCy, bx - b.hubCx);
                float dt = tb - ta;
                while (dt > 3.14159265f)
                    dt -= 6.2831853f;
                while (dt < -3.14159265f)
                    dt += 6.2831853f;
                const float tm = ta + dt / 2;
                x1 = b.hubCx + b.hubR * cosf(tm), y1 = b.hubCy + b.hubR * sinf(tm), x2 = bx, y2 = by;
            }
            else
            {
                const float u = Clamp01((s - k0) / (1 - k0)), q0 = b.hsOut + (a1 - b.hsOut) / 3;
                on(b.rIn, b.hsIn + u * (a1 - b.hsIn), x1, y1), on(b.rOut, q0 + u * (a1 - q0), x2, y2);
            }
            st.nx = (x2 - x1) / span, st.ny = (y2 - y1) / span;
            st.x = x1 - st.nx * (b.rIn - b.R), st.y = y1 - st.ny * (b.rIn - b.R);
            return;
        }
    }
    if (i < b.segs - 1 || f <= b.gap / 2)
    {
        const float a = b.start + x * b.step;
        st.nx = side * sinf(a), st.ny = -cosf(a), st.x = b.cx + b.R * st.nx, st.y = b.cy + b.R * st.ny;
        return;
    }
    float s = Clamp01((f - b.gap / 2) / (1 - b.gap > 1e-3f ? 1 - b.gap : 1e-3f));
    const bool onRow = s >= 1 - 1e-4f; // (the end: on the row itself, exactly - no rounding leaves a point a hair under it)
    s = onRow ? 1.0f : s;
    if (b.upright)
    {
        const float thI = EdgeMeet(b, b.rIn), thO = EdgeMeet(b, b.rOut), D = b.cy - b.rowY;
        const float a = s <= 0.5f ? th0 + (thI - th0) * 2 * s : thI + (thO - thI) * (2 * s - 1);
        const float sa = sinf(a), ca = cosf(a);
        float x2 = b.cx + side * b.rOut * sa, y2 = onRow ? b.rowY : b.cy - b.rOut * ca;
        float x1 = b.cx + side * b.rIn * sa, y1 = b.cy - b.rIn * ca;
        if (s >= 0.5f) // (past the inner edge's own end: from the row)
            x1 = b.cx + side * D * (ca > 1e-4f ? sa / ca : 0.0f), y1 = b.rowY;
        y2 = y2 > b.rowY ? b.rowY : y2;
        // (the far corner keeps a line three quarters of a pixel long, lying on the row: no station without a direction)
        if ((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1) < 0.75f * 0.75f)
            x1 = x2 - side * 0.75f, y1 = b.rowY;
        const float span = b.rOut - b.rIn > 1e-3f ? b.rOut - b.rIn : 1e-3f;
        st.nx = (x2 - x1) / span, st.ny = (y2 - y1) / span;
        st.x = x1 - st.nx * (b.rIn - b.R), st.y = y1 - st.ny * (b.rIn - b.R);
        return;
    }
    const float aIn = th0 + s * (EdgeMeet(b, b.rIn) - th0), aOut = th0 + s * (EdgeMeet(b, b.rOut) - th0);
    const float x1 = b.cx + side * b.rIn * sinf(aIn), x2 = b.cx + side * b.rOut * sinf(aOut);
    const float y1 = onRow ? b.rowY : b.cy - b.rIn * cosf(aIn), y2 = onRow ? b.rowY : b.cy - b.rOut * cosf(aOut);
    const float span = b.rOut - b.rIn > 1e-3f ? b.rOut - b.rIn : 1e-3f;
    st.nx = (x2 - x1) / span, st.ny = (y2 - y1) / span;
    st.x = x1 - st.nx * (b.rIn - b.R), st.y = y1 - st.ny * (b.rIn - b.R);
}
// Solves `step` for the band's segs, gap and geometry, with `per` stations to a cell (as it will be drawn): false when
// the band never comes down to its row or its cells do not fit (the caller draws another end). The measures of the
// last cell are left in the band; the caller decides whether so short an inner edge still reads as a cell.
inline bool EdgeSolve(EdgeBand& b, int per)
{
    b.step = b.lastIn = b.lastOut = b.lastArea = 0;
    const float D = b.cy - b.rowY;
    if (b.segs < 2 || per < 2 || !(b.rOut > b.rIn) || !(b.rIn > D) || D <= 0 || b.gap < 0 || b.gap > 0.9f)
        return false;
    // the band's mean angle at the row, weighed by the radius (its area's): the integral of r acos(D / r)
    auto F = [&](float r) { return r * r / 2 * acosf(D / r) - D / 2 * sqrtf(r * r - D * D); };
    const float ring = (b.rOut * b.rOut - b.rIn * b.rIn) / 2, mean = (F(b.rOut) - F(b.rIn)) / ring;
    if (!(mean - b.start > 0.02f) || b.start < 0)
        return false;
    b.step = (mean - b.start) / (b.segs - b.gap / 2);
    const float o0 = b.rIn - b.R, o1 = b.rOut - b.R;
    float norm = 1, last = 0;
    for (int it = 0; it < 4; ++it)
    {
        // a square-cut cell as drawn: per - 1 quads between radial stations; the last cell: its quads' own area
        norm = (per - 1) * 0.5f * sinf((1 - b.gap) * b.step / (per - 1)) * 2 * ring;
        last = 0;
        Station p, q;
        EdgeAt(b, 1, (b.segs - 1 + b.gap / 2) / b.segs, p);
        for (int j = 1; j < per; ++j, p = q)
        {
            EdgeAt(b, 1, (b.segs - 1 + b.gap / 2 + (1 - b.gap) * j / (per - 1)) / b.segs, q);
            last += QuadArea(p.x + p.nx * o0, p.y + p.ny * o0, q.x + q.nx * o0, q.y + q.ny * o0, q.x + q.nx * o1, q.y + q.ny * o1,
                             p.x + p.nx * o1, p.y + p.ny * o1);
        }
        if (it == 3 || fabsf(last - norm) < 2e-5f * norm)
            break;
        // (a longer step: the square-cut cell grows by (1 - gap) of it, the last one shrinks by segs - 1 + gap / 2)
        b.step += (last - norm) / ((b.segs - b.gap / 2) * ring);
    }
    const float th0 = b.start + (b.segs - 1 + b.gap / 2) * b.step, drawn = (1 - b.gap) * b.step;
    b.lastIn = (EdgeMeet(b, b.rIn) - th0) / drawn, b.lastOut = (EdgeMeet(b, b.rOut) - th0) / drawn, b.lastArea = last / norm;
    return b.step > 0 && b.lastIn > 0;
}

// ---------------------------------------------------------------- only what is on the screen
// Cuts the triangles v[from..] at the screen row yMax, so that only the visible part is sent: a triangle wholly under the
// row is left out, one crossing it is cut along the row (its part above kept as one or two triangles, every vertex value
// carried along the cut edge, as the rasteriser would), so nothing is sent under the row and the picture above it is the
// same. `tmp` is the caller's scratch list.
struct CutStat
{
    unsigned in = 0, dropped = 0, cut = 0, out = 0; // triangles: given, left out whole, cut, kept
    float under = 0;                                // the area that lay under the row, square pixels
};
inline Vtx CutMix(const Vtx& a, const Vtx& b, float t)
{
    Vtx o;
    o.x = a.x + (b.x - a.x) * t, o.y = a.y + (b.y - a.y) * t, o.z = a.z + (b.z - a.z) * t, o.rhw = a.rhw + (b.rhw - a.rhw) * t;
    o.u = a.u + (b.u - a.u) * t, o.v = a.v + (b.v - a.v) * t;
    o.col = 0;
    for (int s = 0; s <= 24; s += 8)
    {
        const float ca = static_cast<float>((a.col >> s) & 0xFF), cb = static_cast<float>((b.col >> s) & 0xFF);
        o.col |= static_cast<uint32_t>(ca + (cb - ca) * t + 0.5f) << s;
    }
    return o;
}
inline float TriArea(const Vtx& a, const Vtx& b, const Vtx& c)
{
    return fabsf((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y)) / 2;
}
inline void CutBelow(std::vector<Vtx>& v, size_t from, float yMax, std::vector<Vtx>& tmp, CutStat* st = nullptr)
{
    if (from >= v.size())
        return;
    tmp.clear();
    for (size_t i = from; i + 2 < v.size(); i += 3)
    {
        const Vtx* t = &v[i];
        const bool in[3] = {t[0].y <= yMax, t[1].y <= yMax, t[2].y <= yMax};
        const int n = in[0] + in[1] + in[2];
        const float whole = st ? TriArea(t[0], t[1], t[2]) : 0;
        if (st)
            ++st->in;
        if (n == 3)
        {
            tmp.push_back(t[0]), tmp.push_back(t[1]), tmp.push_back(t[2]);
            if (st)
                ++st->out;
            continue;
        }
        if (n == 0)
        {
            if (st)
                ++st->dropped, st->under += whole;
            continue;
        }
        // (one edge at a time, Sutherland-Hodgman against the one row: the part above is a triangle or a quad)
        Vtx poly[4];
        int m = 0;
        for (int j = 0; j < 3; ++j)
        {
            const Vtx& p = t[j];
            const Vtx& q = t[(j + 1) % 3];
            if (in[j])
                poly[m++] = p;
            if (in[j] != in[(j + 1) % 3])
            {
                poly[m] = CutMix(p, q, (yMax - p.y) / (q.y - p.y));
                poly[m++].y = yMax;
            }
        }
        float kept = 0;
        for (int j = 1; j + 1 < m; ++j)
        {
            tmp.push_back(poly[0]), tmp.push_back(poly[j]), tmp.push_back(poly[j + 1]);
            if (st)
                ++st->out, kept += TriArea(poly[0], poly[j], poly[j + 1]);
        }
        if (st)
            ++st->cut, st->under += whole - kept > 0 ? whole - kept : 0;
    }
    v.resize(from);
    v.insert(v.end(), tmp.begin(), tmp.end());
}

// The scanline texture's pixels (2 wide: column 0 the lines, column 1 plain; 4 high: one period), 0xAARRGGBB.
inline std::vector<uint32_t> ScanTexture()
{
    const uint32_t line[4] = {0xFFFFFFFF, 0xFFFFFFFF, 0xB0FFFFFF, 0x58FFFFFF};
    std::vector<uint32_t> px;
    for (int y = 0; y < 4; ++y)
        px.push_back(line[y]), px.push_back(0xFFFFFFFF);
    return px;
}
} // namespace holo
