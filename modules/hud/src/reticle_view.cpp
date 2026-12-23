// The holographic reticle's arch built from what it is given (reticle_view.h), at round 19m without the break's strikes,
// with round 19p's battery supercharge. Every number of its geometry (reticle_geometry.h) and of its look (below) is a
// tunable constant at the tag's default
// (proto-arch-19l; the break's bursts proto-arch-19m; the battery's supercharge proto-arch-19p; modules\hud\src\proto86.cpp
// there: the row named after each);
// lengths are fractions of the screen height H unless they say pixels. The shapes come from holo_kit.h, the rules (the crown
// solve, the row's places, the flash language, the break's shapes) from holo_fx.h.
#include "reticle_view.h"

#include "hud2_bars.h"
#include "reticle_geometry.h"
#include "ui/tune.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace reticleview
{
namespace
{
FLV_TUNE_F(kPanelKeep, 0.012f); // the free space between the arch and a bottom panel (FitPanels)
// ---- the glass and its rim
FLV_TUNE_F(kGlassAlpha, 0.39f);
FLV_TUNE_F(kRimAlpha, 0.72f);
FLV_TUNE_F(kRimHit, 1.0f);  // arch_hit: the rim's run onto the edge is placed for a hit's widening
constexpr int kPlateSteps = 48;
// ---- the bands
FLV_TUNE_F(kBandGlow, 0.55f);
FLV_TUNE_F(kBandReach, 0.45f);
FLV_TUNE_F(kLeanMark, 0.35f);
FLV_TUNE_F(kToneRimWhite, 0.15f);
FLV_TUNE_F(kToneBody, 0.55f);
// a toned rim's light is added onto what lies under it (the band's blue slab and glow: a red tone read pink, measured);
// under a look's rims that much of it is taken away first, so the rim reads its effect's tone
FLV_TUNE_F(kToneRimClear, 1.0f);
FLV_TUNE_F(kToneRimGlow, 0.24f);  // the shield's tone inside each rim, laid over the fill: this much at the rim ...
FLV_TUNE_F(kToneRimGlowW, 0.25f); // ... to none this share of the band's width inward
// the same for a look's pattern pictures (List::Pictured::clear); a picture whose mask lights more than this share of
// its square (TileShare) is dimmed to it, so a picture that fills its whole square does not paint the cell over
FLV_TUNE_F(kToneGrainClear, 1.0f);
FLV_TUNE_F(kToneGrainShare, 0.5f);
// the still grain leans this far to white: laid over, a tone near the shield's blue (A, B) would not show on the fill
FLV_TUNE_F(kToneGrainWhite, 0.15f);
// the still grain's mask times this, capped at 1 (List::Pictured::gain): a soft picture reads as a shape in its tone
FLV_TUNE_F(kToneGrainGain, 2.0f);
// a thin picture (lightning: a few lines) gets more, kToneGrainThin over its share, at most kToneGrainGainMax
FLV_TUNE_F(kToneGrainThin, 0.12f);
FLV_TUNE_F(kToneGrainGainMax, 6.0f);
// OPEN (the maintainer's card, P5): whether a look's calm FILL takes the tone beyond its pattern. 0: the fill stays the
// shield's blue. Above: that share of the lit cells' fill light is the tone's (kToneFillLight of the fill's own strength)
FLV_TUNE_F(kToneFill, 0.0f);
FLV_TUNE_F(kToneFillLight, 1.2f);
// under fire the equipment's tone is kept and the lit shield cells read blue by an EDGE BAND (r3 card, 29 Nov: the Houses'
// wide band): the cell's outline to the shield blue x 0.70 + 0.30 white and a band kToneBandW of the height (3 px at
// 1080) inside it in the shield blue, at kToneBand x the families' gate hk (how far the tone has left blue: 0 for a blue
// tone), from a shield hit for kToneBandHoldS, gone kToneBandFadeS later; calm: nothing drawn
FLV_TUNE_F(kToneBand, 0.85f);
FLV_TUNE_F(kToneBandW, 0.00278f);
FLV_TUNE_F(kToneBandHoldS, 0.8f);
FLV_TUNE_F(kToneBandFadeS, 0.4f);
// the rim hot under fire (RimHeatAt): held after the last hit, then back to calm, easing out; both times from the
// weak end to the strong end by the hits' strength (RimStrength: OW 4 Dec 19:37, a cue of the hits' severity)
FLV_TUNE_F(kRimHotWeakS, 0.5f);
FLV_TUNE_F(kRimHotStrongS, 1.5f);
FLV_TUNE_F(kRimCoolWeakS, 1.5f);
FLV_TUNE_F(kRimCoolStrongS, 4.0f);
FLV_TUNE_F(kRimLossS, 2.0f); // the share the rim's strength counts leaks away over this (e-folding), so it reads recent hits
FLV_TUNE_F(kSlabDeep, 0.005f); // (at least 2 px)
FLV_TUNE_F(kSlabAlpha, 0.85f);
FLV_TUNE_F(kSlabDark, 0.50f);
FLV_TUNE_F(kTickLen, 0.008f);
FLV_TUNE_F(kTickAlpha, 0.95f);
FLV_TUNE_F(kHullSwell, 1.2f);  // pat_glow: a hull hit swells the hull band's glow by this much of its strength
FLV_TUNE_F(kMeterGlow, 1.3f); // the inner meter's
FLV_TUNE_F(kWordIn, 0.15f);   // the row's words
// ---- the plate (plate18 / plate19): its text, its half height, the gap to the divider
FLV_TUNE_F(kPlateText, 0.024f);
FLV_TUNE_F(kPlateHalf, 0.0145f);
FLV_TUNE_F(kPlateMid, 0.011f);
FLV_TUNE_F(kPlateGlass, 0.78f);
// ---- the numbers' light (hud_numbers' rule: when low or just hit, hud2bars::kHitHold)
FLV_TUNE_F(kNumIn, 0.15f);
FLV_TUNE_F(kNumOut, 0.40f);
FLV_TUNE_F(kLossStep, 0.002f);
FLV_TUNE_F(kAppearIn, 0.25f);
FLV_TUNE_F(kAppearOut, 0.25f);
// ---- the flash language (fl_lang 1, fl_c2 1, fl_wide 3, fl_bloom 2, fl_two 1)
FLV_TUNE_F(kFlWide, 3.0f);
FLV_TUNE_F(kFlBloomR, 0.028f);
FLV_TUNE_F(kHitSwellS, 0.30f);
// ---- the bursts (pat_*: a hit's lost cells; fl_burst_cap 0.25)
FLV_TUNE_F(kPatBurstS, 0.6f);
FLV_TUNE_F(kPatLeast, 0.3f);
FLV_TUNE_F(kPatMost, 2.2f);
FLV_TUNE_F(kPatCurve, 0.5f);
FLV_TUNE_F(kPatTop, 1.2f);
FLV_TUNE_F(kPatReach, 1.6f);
FLV_TUNE_F(kPatTurn, 1.4f);
FLV_TUNE_F(kPatOut, 1.5f);
FLV_TUNE_F(kPatOutA, 1.0f);
FLV_TUNE_F(kBurstCap, 0.25f);
FLV_TUNE_F(kCellAlpha, 0.85f); // sh_grain: the cells' light (their picture's, here plain)
// The effect's picture lights at most this share of its square (sh_even 0.22: a texture lighting more is turned down to it);
// drawn plain until the pictures land (the texture kind, U-E), a burst's quads carry that share of the light, not all of it
FLV_TUNE_F(kPictureLight, 0.22f);
// The pattern pictures (Settings::pictures, the bench's; lane halo's proto86 sh_*): one tile of the grain this many band
// widths long (sh_tile); a hit lights the whole grain up by kGrainLift, falling to none in kGrainLiftS (sh_lift, sh_lift_s)
FLV_TUNE_F(kGrainTile, 1.0f);
FLV_TUNE_F(kGrainLift, 2.2f);
FLV_TUNE_F(kGrainLiftS, 0.5f);
// ---- the break (brk19i..brk19m): the two waves' strength, sweep and second wave's delay; the flash (6 a second); the one
// fade (1 s, held a quarter, a straight fall); the fall's arc. No strikes: the maintainer on 19n (28 Nov), "Remove them
// from shields down" (they move to a shield battery's effect, still in design).
FLV_TUNE_F(kWaveAmp, 2.0f);
FLV_TUNE_F(kWaveSweep, 0.08f);
FLV_TUNE_F(kWaveLate, 0.07f);
// the break's bursts on the shield band laid round the arch's own centre (proto-arch-19m `brk19m`, the maintainer on 19l:
// "explode with the same radial curve as the arch itself"; on 19m: "looks good"): on (0 = 19l's flat pictures), the
// picture's length along the arch and depth across it (of 19l's picture), its throw out along the radius (of 19l's
// flight), each echo's further step out (of its own depth), its light
FLV_TUNE_F(kArcOn, 1.0f);
FLV_TUNE_F(kArcWide, 1.5f);
FLV_TUNE_F(kArcDeep, 0.6f);
FLV_TUNE_F(kArcThrow, 5.0f);
FLV_TUNE_F(kArcStep, 1.0f);
FLV_TUNE_F(kArcLight, 0.8f);
FLV_TUNE_F(kFlashHz, 6.0f);
FLV_TUNE_F(kBrkLen, 1.0f);
FLV_TUNE_F(kBrkHold, 0.25f);
FLV_TUNE_F(kBrkPow, 1.0f);
FLV_TUNE_F(kDropReach, 0.15f);
FLV_TUNE_F(kDropAlpha, 0.60f);

constexpr int kSeedShield = 3, kSeedHull = 4, kSeedEnergy = 5, kSeedMeter = 37;
constexpr float kPi = 3.14159265f;
constexpr uint32_t kRimRgb = 0x82C9F3;

float Most(float a, float b) { return a > b ? a : b; }
float Least(float a, float b) { return a < b ? a : b; }
float Ease(float cur, float want, float dt, float upS, float downS)
{
    const float r = dt / (want > cur ? upS : downS);
    return want > cur ? std::min(want, cur + r) : std::max(want, cur - r);
}
float NumberWant(int numbers, bool low, bool justHit) { return numbers == 2 ? 0.0f : numbers == 1 ? 1.0f : low || justHit ? 1.0f : 0.0f; }
std::wstring Percent(float v) { return std::to_wstring(static_cast<int>(holo::Clamp01(v) * 100 + 0.5f)); }

// ---- the path
struct Path
{
    float cx = 0, yc = 0, R = 1, thEdge = 1, len = 1;
};
Path MakePath(float W, float H, float fit, float add)
{
    const float fitH = fit < 1 ? powf(fit, std::max(0.0f, std::min(1.0f, kFitH))) : fit;
    const float a = std::max(1.0f, kArchA * H * fit), b = std::min(a, std::max(1.0f, kArchB * H * fitH) + add);
    Path p;
    p.R = (a * a + b * b) / (2 * b), p.cx = W / 2, p.yc = H + p.R - b;
    p.thEdge = asinf(std::min(1.0f, a / p.R)), p.len = p.R * p.thEdge;
    return p;
}
float MeetAt(const Path& p, float y, float off) { return acosf(std::max(-1.0f, std::min(1.0f, (p.yc - y) / std::max(1.0f, p.R + off)))); }
float HalfAt(const Path& p, float y, float off)
{
    const float d = p.yc - y, r = p.R + off;
    return sqrtf(std::max(0.0f, r * r - d * d));
}
holo::Station PathSt(const Path& p, int side, float u, float d = 0)
{
    const float t = std::max(0.0f, u) * p.thEdge;
    holo::Station st;
    st.x = p.cx + side * p.R * sinf(t), st.y = p.yc - p.R * cosf(t), st.nx = side * sinf(t), st.ny = -cosf(t), st.d = d;
    return st;
}
// the widths across at arch size `fit` (narrowed with it)
struct Across
{
    float wS0 = 0, wH0 = 0, wP = 0, gap = 0, pad = 0, wMeter = 0;
};
Across AcrossAt(const holo::Look& k, float H, float fit, bool band3)
{
    Across a;
    a.wS0 = holo::Wide(k, kShieldW * H * fit), a.wH0 = holo::Wide(k, kHullW * H * fit);
    a.wP = band3 ? holo::Wide(k, kEnergyW * H * fit) : 0.0f;
    a.gap = Most(3.0f, kGap * H * fit), a.pad = Most(4.0f, kPad * H * fit);
    a.wMeter = holo::Wide(k, kMeterW * H) * kMeterWide;
    return a;
}
float OuterOf(const Across& a, bool band3) // the glass's outer edge off the path
{
    const float oS = a.gap / 2 + a.wS0;
    return (band3 ? oS + a.gap + a.wP : oS) + a.pad;
}
// One band's own cells on the path (proto86.cpp BandEdge18): from where both its edges leave the ship circle's keep, its
// first cell hugging the circle's shield ring (every cell the same area), its last one skewed onto the row; fewer cells
// while the last one is more a wedge than a cell. False: no count from `want` down to 3 fits.
bool BandEdge(holo::EdgeBand& e, const Path& ap, float H, float edgeY, float off, float w, int want, float gapK, float hubY, float keep)
{
    e = holo::EdgeBand();
    e.cx = ap.cx, e.cy = ap.yc, e.rowY = edgeY, e.R = ap.R, e.rIn = ap.R + off - w / 2, e.rOut = ap.R + off + w / 2, e.gap = gapK;
    e.upright = true, e.start = 0;
    if (keep > 0)
    {
        e.start = std::max(holofx::HubStart(ap.yc, e.rIn, hubY, keep), holofx::HubStart(ap.yc, e.rOut, hubY, keep));
        const float d = ap.yc - hubY, rt = d > keep ? sqrtf(d * d - keep * keep) : 0.0f;
        if (rt > e.rIn && rt < e.rOut)
            e.start = std::max(e.start, asinf(keep / d));
    }
    float mean = -1;
    if (keep > 0)
    {
        const float k19 = kHugR * H;
        const float hi = holofx::HubStart(ap.yc, e.rIn, hubY, k19), ho = holofx::HubStart(ap.yc, e.rOut, hubY, k19);
        if (hi > 0 && ho > 0)
        {
            const float ring = (e.rOut * e.rOut - e.rIn * e.rIn) / 2, dr = e.rOut - e.rIn;
            const float m2 = (e.rOut * e.rOut * e.rOut - e.rIn * e.rIn * e.rIn) / 3 - e.rIn * ring;
            mean = (hi * ring + (ho - hi) / dr * m2) / ring;
            e.hug = true, e.hubCx = ap.cx, e.hubCy = hubY, e.hubR = k19, e.hsIn = hi, e.hsOut = ho, e.start = mean;
        }
    }
    for (int n = std::max(kCellsLeast, std::min(kCellsMost, want)); n >= kCellsLeast; --n)
    {
        e.segs = n;
        if (e.hug)
        {
            e.start = mean;
            if (holo::EdgeSolve(e, kPer))
                e.start = std::max(0.0f, mean - e.gap / 2 * e.step);
        }
        if (holo::EdgeSolve(e, kPer) && e.lastIn >= kEdgeLeast)
            return true;
    }
    e.hug = false;
    return false;
}
// The inner meter's span (proto86.cpp Under, own18): its angles from where both its edges leave the keep to meter_span
// of the hull band's half.
void MeterSpan(const holo::EdgeBand& eH, const Path& ap, float rM0, float rM1, float hubY, float keep, int nMdef, float& a0, float& a1)
{
    a0 = eH.start;
    if (keep > 0)
        a0 = std::max(a0, std::max(holofx::HubStart(ap.yc, rM0, hubY, keep), holofx::HubStart(ap.yc, rM1, hubY, keep)));
    a1 = eH.start + (nMdef - eH.gap / 2) * eH.step * kMeterSpan;
}
// The meter's station at share f of its span on half `sg` (its across leaning by the chevron about its middle line).
holo::Station MeterAt(const Path& ap, int sg, float a0, float a1, float f, float mOff)
{
    const float a = a0 + f * (a1 - a0);
    holo::Station m;
    m.nx = sg * sinf(a), m.ny = -cosf(a), m.x = ap.cx + ap.R * m.nx, m.y = ap.yc + ap.R * m.ny;
    const float tx = -sg * m.ny, ty = sg * m.nx;
    m.x -= kChevron * tx * mOff, m.y -= kChevron * ty * mOff, m.nx += kChevron * tx, m.ny += kChevron * ty;
    return m;
}
// The inner meter's outer end at rest (proto86.cpp MeterEnd18): its inner-edge point, x from the middle and y.
bool MeterEnd(const Path& ap, float H, const Across& a, float T, float hubY, float keep, bool band3, float& xEnd, float& yEnd)
{
    xEnd = yEnd = 0;
    if (band3)
        return false;
    const float wS = a.wS0 * T, wH = a.wH0 * T, outS = a.gap / 2 + a.wS0, offS = outS - wS / 2, offH = outS - wS - a.gap - wH / 2;
    const float inn = wS + a.gap + wH - outS, edgeY = H - 0.5f;
    holo::EdgeBand eS, eH;
    if (!BandEdge(eS, ap, H, edgeY, offS, wS, kCellsShield, kCellGap, hubY, keep) || !BandEdge(eH, ap, H, edgeY, offH, wH, kCellsHull, kCellGap, hubY, keep))
        return false;
    const int nM = eH.segs / 2;
    if (!(eH.start > 0) || nM < 1)
        return false;
    const float rM1 = ap.R - inn - kMeterIn * H, rM0 = rM1 - a.wMeter;
    float mA0, mA1;
    MeterSpan(eH, ap, rM0, rM1, hubY, keep, nM, mA0, mA1);
    const float f = (nM - eH.gap / 2) / nM, an = mA0 + f * (mA1 - mA0);
    const float mOff = -(inn + kMeterIn * H + a.wMeter / 2), mo = -(inn + kMeterIn * H + a.wMeter);
    float nx = sinf(an), ny = -cosf(an), x = ap.R * nx, y = ap.yc + ap.R * ny;
    const float tx = -ny, ty = nx;
    x -= kChevron * tx * mOff, y -= kChevron * ty * mOff, nx += kChevron * tx, ny += kChevron * ty;
    xEnd = x + nx * mo, yEnd = y + ny * mo;
    return xEnd > 0;
}
float TextW(const Metrics* m, const std::wstring& s, float size, float track = 0)
{
    return m && m->width ? m->width(s, size, track) : 0.56f * size * static_cast<float>(s.size()) * (1 + track);
}
bool Ink(const Metrics* m, const std::wstring& s, float size, float& t, float& b)
{
    if (m && m->ink && m->ink(s, size, t, b))
        return true;
    t = -0.33f * size, b = 0.33f * size;
    return false;
}

// ---- drawing helpers for the `over` list (ordinary blending, plain texel)
holo::Vtx V(float x, float y, uint32_t argb)
{
    holo::Vtx v;
    v.x = x, v.y = y, v.z = 0, v.rhw = 1, v.col = argb, v.u = 0.75f, v.v = 0;
    return v;
}
void Tri(std::vector<holo::Vtx>& o, const holo::Vtx& a, const holo::Vtx& b, const holo::Vtx& c) { o.push_back(a), o.push_back(b), o.push_back(c); }
void QuadXY(std::vector<holo::Vtx>& o, const float q[8], uint32_t argb)
{
    if (!(argb >> 24))
        return;
    const holo::Vtx a = V(q[0], q[1], argb), b = V(q[2], q[3], argb), c = V(q[4], q[5], argb), d = V(q[6], q[7], argb);
    Tri(o, a, b, c), Tri(o, a, c, d);
}
// an arc of the kit's (degrees, 0 at 3 o'clock, clockwise on the screen) `width` wide about radius r
void ArcDeg(std::vector<holo::Vtx>& o, float cx, float cy, float r, float d0, float d1, float width, uint32_t argb)
{
    const int n = std::max(2, static_cast<int>(fabsf(d1 - d0) / 6) + 1);
    for (int i = 0; i < n; ++i)
    {
        const float a0 = (d0 + (d1 - d0) * i / n) * kPi / 180, a1 = (d0 + (d1 - d0) * (i + 1) / n) * kPi / 180;
        const float ri = r - width / 2, ro = r + width / 2;
        const float q[8] = {cx + ri * cosf(a0), cy + ri * sinf(a0), cx + ro * cosf(a0), cy + ro * sinf(a0),
                            cx + ro * cosf(a1), cy + ro * sinf(a1), cx + ri * cosf(a1), cy + ri * sinf(a1)};
        QuadXY(o, q, argb);
    }
}
float DegOf(int sg, float a) { return -90.0f + sg * a * 180.0f / kPi; } // (an angle from the crown on half sg, as the kit's)
void Line(std::vector<holo::Vtx>& o, float x0, float y0, float x1, float y1, float w, uint32_t argb)
{
    const float dx = x1 - x0, dy = y1 - y0, l = hypotf(dx, dy);
    if (l < 1e-3f)
        return;
    const float nx = -dy / l * w / 2, ny = dx / l * w / 2;
    const float q[8] = {x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny};
    QuadXY(o, q, argb);
}
void AddText(std::vector<reticleview::Text>& t, const std::wstring& s, float x, float y, float size, uint32_t argb, hud2kit::Align al, const char* tag,
          float track = 0, float r = 0, float angle = 0)
{
    if (s.empty() || !(argb >> 24))
        return;
    reticleview::Text q;
    q.s = s, q.x = x, q.y = y, q.size = size, q.argb = argb, q.align = al, q.track = track, q.r = r, q.angle = angle, q.tag = tag;
    t.push_back(q);
}
// where a part's drawing begins (List::cuts)
void PartFrom(reticleview::List& l, const char* part) { l.cuts.push_back({part, l.dark.size(), l.light.size(), l.over.size()}); }
// a filled disc in the kit's steps (hud2kit::Disc: 8 .. 48 by the radius)
void Disc(std::vector<holo::Vtx>& o, float x, float y, float r, uint32_t argb)
{
    if (!(argb >> 24) || !(r > 0))
        return;
    const int n = std::max(8, std::min(48, static_cast<int>(r * 0.8f)));
    for (int i = 0; i < n; ++i)
    {
        const float a0 = 2 * kPi * i / n, a1 = 2 * kPi * (i + 1) / n;
        Tri(o, V(x, y, argb), V(x + r * cosf(a0), y + r * sinf(a0), argb), V(x + r * cosf(a1), y + r * sinf(a1), argb));
    }
}

// ---- a shield battery's supercharge (proto86.cpp at tag proto-arch-19p = lane halo's tip 74ff0872: Front19o, Env19o, Env19p, Charge19o, Surge19p,
// the band's swell and its cells' wash; rounds 19o + 19p, brk19o 1 / brk19p 1). The discharges' path and ribbon (Jag19,
// Ribbon19i, Layers19n) are U-B's Jag / Ribbon of the break's strikes (c9898067), taken back.
FLV_TUNE_F(kChargeLen, 0.5f);     // brk19o_len: the front's run for half a meter of charge (s)
FLV_TUNE_F(kChargeLight, 1.0f);   // brk19o_light
FLV_TUNE_F(kChargeDensity, 1.0f); // brk19o_density: discharges a cell
FLV_TUNE_F(kSurgeK, 1.35f);       // brk19p 1's strength (K19p, 8440204e)
FLV_TUNE_F(kSurgeSettle, 1.2f);   // brk19p_settle (s)
constexpr float kChargePair = 0.6f; // reticle_rules.h kUseWindow: a use's rise is at most this old
constexpr float kChargeRise = 0.01f; // reticle_rules.h kBatteryRise: a rise of 1 % or more in one frame
float SurgeSettle() { return std::max(0.2f, std::min(4.0f, kSurgeSettle)); }
float SurgeK() { return std::max(0.0f, std::min(2.0f, kSurgeK)); }
float EnvCrackle(float t, float run) // (Env19o) up in 0.04 s, held while the front runs, out over 0.75 x the run
{
    const float out = 0.75f * run;
    if (!(t >= 0) || t >= run + out)
        return 0;
    const float up = holofx::Smoothstep(0.0f, 0.04f, t);
    if (t <= run)
        return up;
    const float u = (t - run) / out;
    return up * (1 - u) * (1 - u * 0.5f);
}
float EnvSurge(float t, float run) // (Env19p) a strike 1.3 falling to 1 by 0.25 s, held while the front runs, three damped pulses out
{
    const float settle = SurgeSettle();
    if (!(t >= 0) || t >= run + settle)
        return 0;
    const float up = holofx::Smoothstep(0.0f, 0.05f, t), strike = 0.3f * (1 - holofx::Smoothstep(0.06f, 0.25f, t));
    if (t <= run)
        return up * (1 + strike);
    const float u = (t - run) / settle;
    return (1 + strike) * (1 - u) * (1 - u) * (0.7f + 0.3f * cosf(2 * kPi * 2.5f * u));
}
// the recharge blue (round 16's rule at rise_tail 3: proto86.cpp g_r16.glow, RechargeGlow18 against the band as drawn -
// the glass, the lit body, its rims). The prototype kept the last one its recharge tail computed; the builder has no tail
// and computes it from the same inputs.
uint32_t RechargeBlue(bool shLook, uint32_t shTone, float rimWhite)
{
    const uint32_t fill = holo::Mix(0x000000, hud2kit::kShield, shLook ? kToneBody : 1.0f);
    const uint32_t rims = holo::Mix(shLook ? shTone : hud2kit::kShield, 0xFFFFFF, rimWhite);
    return holofx::RechargeGlow18(holofx::DrawnBand16(holo::Mix(0x000000, 0x060614, holo::Clamp01(kGlassAlpha)), fill, rims)).rgb;
}
// a jagged line from (x0, y0) to (x1, y1) by midpoint displacement (`depth` halvings, `rough` of the length across),
// appended to pts (x, y pairs); deterministic by `seed` (unsigned: the seed arithmetic wraps, the same bits Hash19g reads)
int Jag(float x0, float y0, float x1, float y1, int depth, float rough, uint32_t seed, float* pts, int at, int cap)
{
    float buf[2 * 65];
    int n = 2;
    buf[0] = x0, buf[1] = y0, buf[2] = x1, buf[3] = y1;
    for (int lv = 0; lv < depth && 2 * n - 1 <= 65; ++lv)
    {
        float nb[2 * 65];
        int m = 0;
        for (int k = 0; k + 1 < n; ++k)
        {
            const float ax = buf[2 * k], ay = buf[2 * k + 1], bx = buf[2 * k + 2], by = buf[2 * k + 3];
            const float len = hypotf(bx - ax, by - ay), off = rough * len * (2 * holofx::Hash19g(static_cast<int>(seed * 977u + static_cast<uint32_t>(lv * 131 + k)), 31) - 1);
            const float nx = len > 1e-3f ? -(by - ay) / len : 0, ny = len > 1e-3f ? (bx - ax) / len : 0;
            nb[2 * m] = ax, nb[2 * m + 1] = ay, ++m;
            nb[2 * m] = (ax + bx) / 2 + nx * off, nb[2 * m + 1] = (ay + by) / 2 + ny * off, ++m;
        }
        nb[2 * m] = buf[2 * (n - 1)], nb[2 * m + 1] = buf[2 * (n - 1) + 1], ++m;
        for (int i = 0; i < 2 * m; ++i)
            buf[i] = nb[i];
        n = m;
    }
    for (int k = (at > 0 ? 1 : 0); k < n && at < cap; ++k)
        pts[2 * at] = buf[2 * k], pts[2 * at + 1] = buf[2 * k + 1], ++at;
    return at;
}
// a ribbon along pts up to `head` px of its length, its width and colour by the share along it (mitred joints)
template <class WidthF, class ColF>
void Ribbon(std::vector<holo::Vtx>& o, const float* pts, const float* seg, int n, float total, float head, WidthF&& wd, ColF&& col)
{
    if (n < 2 || total <= 0)
        return;
    float lx = 0, ly = 0, lw = 0, lnx = 0, lny = 0;
    for (int i = 0; i + 1 < n && seg[i] < head; ++i)
    {
        float x0 = pts[2 * i], y0 = pts[2 * i + 1], x1 = pts[2 * i + 2], y1 = pts[2 * i + 3];
        const bool cut = seg[i + 1] > head;
        if (cut)
        {
            const float f = (head - seg[i]) / std::max(1e-3f, seg[i + 1] - seg[i]);
            x1 = x0 + (x1 - x0) * f, y1 = y0 + (y1 - y0) * f;
        }
        const float dx = x1 - x0, dy = y1 - y0, len = hypotf(dx, dy);
        if (len < 0.05f)
            continue;
        const float nx = -dy / len, ny = dx / len;
        float jx = nx, jy = ny, jk = 1;
        if (!cut && i + 2 < n)
        {
            const float ex = pts[2 * i + 4] - x1, ey = pts[2 * i + 5] - y1, el = hypotf(ex, ey);
            if (el > 0.05f)
            {
                const float mx = nx - ey / el, my = ny + ex / el, ml = hypotf(mx, my);
                if (ml > 1e-3f)
                    jx = mx / ml, jy = my / ml, jk = 1 / std::max(0.5f, jx * nx + jy * ny);
            }
        }
        const float f0 = seg[i] / total, f1 = std::min(head, seg[i + 1]) / total, w0 = wd(f0), w1 = wd(f1);
        if (i == 0 || lw <= 0)
            lx = x0, ly = y0, lw = w0, lnx = nx, lny = ny;
        const float h0 = lw / 2, h1 = w1 * jk / 2;
        const float q[8] = {lx + lnx * h0, ly + lny * h0, x1 + jx * h1, y1 + jy * h1, x1 - jx * h1, y1 - jy * h1, lx - lnx * h0, ly - lny * h0};
        QuadXY(o, q, col((f0 + f1) / 2));
        lx = x1, ly = y1, lw = w1 * jk, lnx = jx, lny = jy;
    }
}
// one discharge in five layers (Layers19n: the dark under-rim, the glow in five nested steps, the body, the hot core, the
// head while it reaches), `w` its root's width, `glow` the glow's reach a side
void Layers(std::vector<holo::Vtx>& o, const holo::Look& L, float H, const float* pts, const float* seg, int n, float total, float head, float w,
            float glow, float lvl, float flash, bool reaching, uint32_t tone, uint32_t warm, uint32_t hot, uint32_t deep)
{
    if (n < 2 || total <= 0 || head <= 0)
        return;
    const float under = L.underGrow * H;
    auto taper = [](float f) { return 1 - 0.6f * f; };
    auto fade = [&](float f) { return lvl * (1 - 0.55f * f * f) * (0.35f + 0.65f * holofx::Smoothstep(0.0f, 0.05f, f)); };
    auto body = [&](float f) { return holo::Mix(holo::Mix(tone, warm, 0.35f * (1 - f)), deep, 0.6f * f * f); };
    Ribbon(o, pts, seg, n, total, head, [&](float f) { return w * taper(f) + 2 * under; },
           [&](float f) { return holo::Argb(L.underRgb, L.underAlpha * 0.8f * fade(f)); });
    for (int g = 5; g >= 1; --g)
    {
        const float reach = glow * g / 5 * (g / 5.0f), lean = 0.3f * flash * (1 - g / 5.0f);
        Ribbon(o, pts, seg, n, total, head, [&](float f) { return w * taper(f) + 2 * reach; },
               [&](float f) { return holo::Argb(holo::Mix(body(f), hot, lean), 0.36f * L.glowAlpha * fade(f)); });
    }
    Ribbon(o, pts, seg, n, total, head, [&](float f) { return w * taper(f); },
           [&](float f) { return holo::Argb(holo::Mix(body(f), hot, 0.6f * flash), 0.95f * fade(f)); });
    Ribbon(o, pts, seg, n, total, head, [&](float f) { return std::max(1.0f, 0.36f * w * taper(f)); },
           [&](float f) { return holo::Argb(holo::Mix(hot, 0xFFFFFF, 0.5f * flash), fade(f) * (1 - holofx::Smoothstep(0.55f, 1.0f, f))); });
    if (reaching)
        for (int i = 0; i + 1 < n; ++i)
            if (seg[i + 1] >= head)
            {
                const float f = (head - seg[i]) / std::max(1e-3f, seg[i + 1] - seg[i]);
                const float hx = pts[2 * i] + (pts[2 * i + 2] - pts[2 * i]) * f, hy = pts[2 * i + 1] + (pts[2 * i + 3] - pts[2 * i + 1]) * f;
                Disc(o, hx, hy, w * 2.2f, holo::Argb(tone, 0.35f * lvl));
                Disc(o, hx, hy, w * 0.9f, holo::Argb(0xFFFFFF, 0.95f * lvl));
                break;
            }
}
// a path q[0..n) in the arch's coordinates (u along the rim, h over it) brought inside u in [uMin, uMax] and h in
// [hLo, hTop] by scaling it toward its first point (Fit19n: the bound is never drawn as a line)
void Fit(float* q, int n, float uMin, float uMax, float hLo, float hTop)
{
    if (n < 2)
        return;
    const float us = q[0], hs = q[1];
    float k = 1;
    for (int i = 1; i < n; ++i)
    {
        const float u = q[2 * i], h = q[2 * i + 1];
        if (u > uMax && u > us)
            k = std::min(k, std::max(0.0f, uMax - us) / (u - us));
        if (u < uMin && u < us)
            k = std::min(k, std::max(0.0f, us - uMin) / (us - u));
        if (h > hTop && h > hs)
            k = std::min(k, std::max(0.0f, hTop - hs) / (h - hs));
        if (h < hLo && h < hs)
            k = std::min(k, std::max(0.0f, hs - hLo) / (hs - h));
    }
    if (k < 1)
        for (int i = 1; i < n; ++i)
            q[2 * i] = us + (q[2 * i] - us) * k, q[2 * i + 1] = hs + (q[2 * i + 1] - hs) * k;
}
// the shield band's circle as the supercharge draws on it (the prototype's Fate19gDraw: the band's radii, the rim's, its
// cells' angles from the crown)
struct ChargeGeo
{
    float cx = 0, cy = 0, rim0 = 0, sIn = 0, sOut = 0, start = 0, step = 0, H = 0, vis = 0;
    int segs = 0;
};
// (Surge19p) the whole shield meter's surge at `e` (the surge x its strength, at most 1.6): a halo of the recharge blue
// round the whole band (the lit part full, the empty part a third, leaning outward), both its rims flaring ice-white along
// the whole meter, and two waves leaving the band's outer edge along the radius (one as the battery strikes, one as the
// front lands; out to 0.095 H at most)
void Surge(std::vector<holo::Vtx>& o, const holo::Look& L, const ChargeGeo& F, float e, float K, float age, float run, float dLit, uint32_t blue)
{
    e = std::min(1.6f, e) * F.vis;
    if (e <= 0.01f || F.rim0 <= 1 || F.segs <= 0 || F.step <= 0)
        return;
    const float px = F.H / 1080;
    const uint32_t ice = holo::Mix(blue, 0xFFFFFF, 0.55f), hot = holo::Mix(blue, 0xFFFFFF, 0.85f);
    const float aEnd = F.start + F.segs * F.step, aLit = F.start + holo::Clamp01(dLit) * F.segs * F.step, reach = L.glowReach * F.H;
    for (int sg : {-1, 1})
    {
        for (int part = 0; part < 2; ++part)
        {
            const float a0 = part ? aLit : F.start, a1 = part ? aEnd : aLit, k = part ? 0.33f : 1.0f;
            if (a1 - a0 < 1e-4f)
                continue;
            static const float kHalo[2][3] = {{0.3f, 4.5f, 0.16f}, {0.2f, 1.8f, 0.20f}}; // (in, out x the glow's reach; light)
            for (int hl = 0; hl < 2; ++hl)
            {
                const float r0 = F.sIn - kHalo[hl][0] * reach, r1 = F.sOut + kHalo[hl][1] * reach;
                ArcDeg(o, F.cx, F.cy, (r0 + r1) / 2, DegOf(sg, a0), DegOf(sg, a1), r1 - r0, holo::Argb(hl ? ice : blue, std::min(1.0f, kHalo[hl][2] * e * k)));
            }
            for (const float r : {F.sOut, F.sIn})
            {
                const float kr = r == F.sOut ? 1.0f : 0.65f;
                ArcDeg(o, F.cx, F.cy, r, DegOf(sg, a0), DegOf(sg, a1), (6.0f + 4.0f * K) * px, holo::Argb(blue, std::min(1.0f, 0.30f * e * k * kr)));
                ArcDeg(o, F.cx, F.cy, r, DegOf(sg, a0), DegOf(sg, a1), (1.6f + 1.0f * K) * px, holo::Argb(hot, std::min(1.0f, 0.85f * e * k * kr)));
            }
        }
        for (const float t0 : {0.0f, run})
        {
            const float x = (age - t0) / 0.55f;
            if (x < 0 || x >= 1)
                continue;
            const float r = F.sOut + std::min(0.095f, 0.02f + 0.075f * K) * F.H * (1 - (1 - x) * (1 - x));
            const float a = (1 - x) * (1 - x) * (t0 > 0 ? 0.7f : 1.0f) * F.vis;
            ArcDeg(o, F.cx, F.cy, r, DegOf(sg, F.start), DegOf(sg, aEnd), (10.0f + 6.0f * (1 - x)) * px, holo::Argb(blue, std::min(1.0f, 0.25f * a * K)));
            ArcDeg(o, F.cx, F.cy, r, DegOf(sg, F.start), DegOf(sg, aEnd), std::max(1.0f, (3.5f * (1 - x) + 1.0f) * px), holo::Argb(hot, std::min(1.0f, 0.8f * a)));
        }
    }
}
// (Charge19o under brk19p 1) the supercharge's front and discharges over the shield band's lit part from the crown (d 0 ..
// `dTo`, the band's own share), both halves, in the arch's coordinates (u along the rim by angle, h out from it): the
// front white-hot across the band with a gradient trail of the recharge blue, a new spread of discharges every 0.05 s
// (each 0.8 .. 2.2 cells, the lead ending at the front) kept inside the lit part and the band (Fit), crackling on through
// the settle. Returns the discharges drawn.
int Charge(std::vector<holo::Vtx>& o, const holo::Look& L, const ChargeGeo& F, float t, float run, float dTo, float dFront, int seed, float K, uint32_t blue)
{
    if (F.rim0 <= 1 || F.segs <= 0 || F.step <= 0 || !(t >= 0) || !(t < run + SurgeSettle()))
        return 0;
    const float env = std::max(EnvCrackle(t, run), 0.85f * std::min(1.0f, EnvSurge(t, run))) * (0.85f + 0.25f * K);
    const float lvl = std::max(0.0f, std::min(2.0f, kChargeLight)) * env * F.vis;
    const float d0 = 0, d1 = holo::Clamp01(dTo);
    if (lvl <= 0.01f || d1 - d0 < 0.004f)
        return 0;
    const float px = F.H / 1080, fr = std::max(d0, std::min(d1, dFront));
    const uint32_t warm = holo::Mix(blue, 0xFFFFFF, 0.30f), hot = holo::Mix(blue, 0xFFFFFF, 0.80f), deep = holo::Mix(hud2kit::kShield, 0x0B2A8C, 0.45f);
    const float bw = F.sOut - F.sIn, hIn = F.sIn - F.rim0, hOut = F.sOut - F.rim0, hMid = (hIn + hOut) / 2;
    const float cellU = F.step * F.rim0, aStart = F.start, aSpan = F.segs * F.step;
    const float flash = std::max(0.0f, 1 - t / std::max(0.05f, 0.5f * run));
    const float hz = 20, life = 0.07f;
    const int setLast = static_cast<int>(floorf(t * hz)), setFirst = std::max(0, static_cast<int>(floorf((t - life) * hz)) + 1);
    auto at = [&](int sg, float a, float r, float& x, float& y) { x = F.cx + sg * r * sinf(a), y = F.cy - r * cosf(a); };
    int drawn = 0;
    for (int sg : {-1, 1})
    {
        const float aFrom = aStart + d0 * aSpan, aFront = aStart + fr * aSpan;
        const float uA = sg * aFrom * F.rim0, uB = sg * aFront * F.rim0, uLo = std::min(uA, uB), uHi = std::max(uA, uB);
        const float span = (uHi - uLo) / std::max(1.0f, cellU);
        // the white-hot front across the band and its trail (1.5 cells behind it, in steps from blue to white)
        const float fs = (t < run ? 1.0f : std::max(0.0f, 1 - (t - run) / 0.15f)) * lvl;
        if (fs > 0.01f)
        {
            const float aT = std::max(aFrom, aFront - 1.5f * F.step), rm = (F.sIn + F.sOut) / 2;
            for (int k = 0; k < 8; ++k)
            {
                const float f0 = k / 8.0f, f1 = (k + 1) / 8.0f, x = (f0 + f1) / 2;
                const float b0 = aT + (aFront - aT) * f0, b1 = aT + (aFront - aT) * f1;
                if (b1 - b0 < 1e-5f)
                    continue;
                ArcDeg(o, F.cx, F.cy, rm, DegOf(sg, b0), DegOf(sg, b1), bw + 2 * L.glowReach * F.H * 0.8f, holo::Argb(blue, std::min(1.0f, 0.30f * fs * x)));
                ArcDeg(o, F.cx, F.cy, rm, DegOf(sg, b0), DegOf(sg, b1), bw, holo::Argb(holo::Mix(blue, 0xFFFFFF, 0.2f + 0.75f * x * x), std::min(1.0f, 0.70f * fs * x)));
            }
            const float hw = std::max(0.004f, 0.22f * F.step);
            ArcDeg(o, F.cx, F.cy, rm, DegOf(sg, aFront - 3 * hw), DegOf(sg, aFront + 1.5f * hw), bw + 2 * L.glowReach * F.H * 1.5f, holo::Argb(hot, std::min(1.0f, 0.40f * fs)));
            ArcDeg(o, F.cx, F.cy, rm, DegOf(sg, aFront - hw), DegOf(sg, aFront + 0.6f * hw), bw + 6 * px, holo::Argb(0xFFFFFF, std::min(1.0f, fs)));
            float fx, fy;
            at(sg, aFront, rm, fx, fy);
            Disc(o, fx, fy, 1.4f * bw, holo::Argb(blue, std::min(1.0f, 0.30f * fs)));
            Disc(o, fx, fy, 0.75f * bw, holo::Argb(hot, std::min(1.0f, 0.55f * fs)));
            Disc(o, fx, fy, 0.35f * bw, holo::Argb(0xFFFFFF, std::min(1.0f, 0.95f * fs)));
        }
        if (span < 0.05f)
            continue;
        const int N = std::max(1, std::min(72, static_cast<int>(span * std::max(0.0f, std::min(4.0f, kChargeDensity)) * 1.2f * K + 0.5f)));
        for (int set = setFirst; set <= setLast; ++set)
        {
            const uint32_t hs = static_cast<uint32_t>(seed) * 7u + 9157u + 7919u * static_cast<uint32_t>(set) + (sg > 0 ? 3301u : 0u);
            for (int i = 0; i <= N; ++i) // (i == N: the lead, always ending at the front)
            {
                auto R = [&](int k) { return holofx::Hash19g(i * 131 + k, static_cast<int>(hs)); };
                const bool lead = i == N, main = lead || i % 3 == 0;
                if (!main && R(1) < 0.25f)
                    continue;
                const float lenU = (lead ? 1.4f + 0.8f * R(2) : 0.8f + 1.4f * R(2)) * cellU;
                float ua, ub;
                if (lead)
                    ub = uB, ua = uB - sg * lenU;
                else
                {
                    ua = uA + (uB - uA) * sqrtf(R(3)); // (more of them near the front, where the charge arrives)
                    ub = ua + (R(4) < 0.8f ? sg : -sg) * lenU;
                }
                const float ha = hIn + bw * (0.2f + 0.6f * R(5)), hb = hIn + bw * (0.15f + 0.7f * R(6));
                float q[2 * 64];
                q[0] = std::max(uLo, std::min(uHi, ua)), q[1] = ha;
                const int n = Jag(q[0], q[1], ub, hb, main ? 4 : 3, 0.20f, hs * 31u + static_cast<uint32_t>(i), q, 1, 64);
                const float hTop = hOut + 0.25f * bw, hLo = hIn - 0.15f * bw;
                Fit(q, n, uLo, uHi, hLo, hTop);
                float bq[2 * 32];
                int bn = 0, bk = 0;
                if (R(7) < 0.5f && n > 4) // (one fork off its middle, out over the band or in under it)
                {
                    bk = 1 + static_cast<int>((n - 2) * (0.3f + 0.4f * R(8)));
                    const float du = (ub - ua) * (0.25f + 0.35f * R(9)), th = R(10) < 0.5f ? hTop * 0.9f + hMid * 0.1f : hLo;
                    bq[0] = q[2 * bk], bq[1] = q[2 * bk + 1];
                    bn = Jag(bq[0], bq[1], bq[0] + du, th, 3, 0.24f, hs * 37u + static_cast<uint32_t>(i), bq, 1, 32);
                    Fit(bq, bn, uLo, uHi, hLo, hTop);
                }
                auto map = [&](const float* p, int m, float* xy, float* sg2, float& tot) {
                    tot = 0, sg2[0] = 0;
                    for (int j = 0; j < m; ++j)
                    {
                        const float ang = p[2 * j] / F.rim0, r = F.rim0 + p[2 * j + 1];
                        xy[2 * j] = F.cx + r * sinf(ang), xy[2 * j + 1] = F.cy - r * cosf(ang);
                        if (j)
                            tot += hypotf(xy[2 * j] - xy[2 * j - 2], xy[2 * j + 1] - xy[2 * j - 1]), sg2[j] = tot;
                    }
                };
                float xy[2 * 64], seg[64], total = 0;
                map(q, n, xy, seg, total);
                const float since = t - set / hz, dur = 0.03f, reach = since < dur ? 1 - (1 - since / dur) * (1 - since / dur) : 1.0f;
                const float w = (main ? 4.4f : 2.6f) * px, glow = L.glowReach * F.H * (main ? 1.0f : 0.6f);
                const float l2 = lvl * (lead ? 1.0f : 0.9f);
                Layers(o, L, F.H, xy, seg, n, total, total * reach, w, glow, l2, std::max(flash, lead ? 0.7f : 0.35f), since < dur, blue, warm, hot, deep);
                ++drawn;
                if (bn > 1)
                {
                    float bxy[2 * 32], bseg[32], btot = 0;
                    map(bq, bn, bxy, bseg, btot);
                    Layers(o, L, F.H, bxy, bseg, bn, btot, btot * reach, 0.6f * w, 0.7f * glow, l2, flash, false, blue, warm, hot, deep);
                }
            }
        }
    }
    return drawn;
}

// ---- the bursts (proto86.cpp PatMove / PatternCells: a hit's lost cells, the break's two waves)
float BurstAmp(float share)
{
    const float most = std::max(kPatLeast, std::min(3.0f, kPatMost)), s = holo::Clamp01(share);
    return kPatLeast + (most - kPatLeast) * powf(s, std::max(0.2f, std::min(2.0f, kPatCurve))) + std::max(0.0f, std::min(2.0f, kPatTop)) * s * s * s * s;
}
float BurstEnv(float age, float secs)
{
    if (age < 0 || age >= secs)
        return 0;
    const float up = 0.05f, t = (age - up) / std::max(0.05f, secs - up);
    return age < up ? age / up : (1 - t) * (1 - t);
}
// the slot of one that is over, else the one with the least of its time left
Burst& BurstSlot(Burst* b, double now)
{
    int k = 0;
    float least = 1e9f;
    for (int i = 0; i < kBursts; ++i)
    {
        const float left = b[i].Live(now) ? b[i].secs - static_cast<float>(now - b[i].at) : -1.0f;
        if (left < least)
            least = left, k = i;
    }
    return b[k];
}
Burst& Fire(Burst* b, double now, int seed, float amp, float from)
{
    Burst& o = BurstSlot(b, now);
    o = Burst();
    o.at = now, o.amp = amp, o.from = from, o.seed = seed;
    o.secs = std::max(1.0f / 3, std::min(1.2f, kPatBurstS * (0.6f + 0.4f * amp)));
    return o;
}
// ---- the pattern pictures (Settings::pictures): where they go, a quad of them, how a tile is evened out
void PicQuad(std::vector<holo::Vtx>& o, const holo::Vtx& a, const holo::Vtx& b, const holo::Vtx& c, const holo::Vtx& d)
{
    o.push_back(a), o.push_back(b), o.push_back(c), o.push_back(a), o.push_back(c), o.push_back(d);
}
// A tile drawn as its mask (brightest channel x alpha over the tile's brightest) lights this share of its square: a burst's
// picture keeps the plain stand-in's light where the mask lights more than kPictureLight (proto86 sh_even), its own below
float TileShare(const reticlelook::Tile& t)
{
    float top = 0;
    double sum = 0;
    for (const uint32_t p : t.argb)
    {
        const float v = static_cast<float>(std::max((p >> 16) & 0xFF, std::max((p >> 8) & 0xFF, p & 0xFF)) * (p >> 24)) / (255.0f * 255.0f);
        top = std::max(top, v), sum += v;
    }
    return top > 0.004f && !t.argb.empty() ? static_cast<float>(sum / t.argb.size()) / top : 0.0f;
}
// Where the band's pictures go and how they light (null `to`: none, the plain stand-in): the tile, the grain's tiles to a
// cell, a burst's light against its stand-in's
struct PicOut
{
    std::vector<holo::Vtx>* to = nullptr;    // the bursts'
    std::vector<holo::Vtx>* grain = nullptr; // the still grain's own entry (its mask gain)
    float n = 1, burstK = 1, grainK = 1;
};
// A cell's grain from station p to q (fp, fq: their places 0..1 along cell i) across o0..o1: u = n (i + f), v 1 at o0, 0 at o1
void GrainStep(holo::Sink& s, std::vector<holo::Vtx>& o, const holo::Station& p, const holo::Station& q, float fp, float fq, int i, float n, float o0,
               float o1, uint32_t rgb, float a)
{
    auto at = [&](const holo::Station& st, float off, float f, float v) {
        holo::Vtx x = holo::At(s, st, off, rgb, a, 0);
        x.u = n * (i + f), x.v = v;
        return x;
    };
    PicQuad(o, at(p, o0, fp, 1), at(q, o0, fq, 1), at(q, o1, fq, 0), at(p, o1, fp, 0));
}

// The lost cells of one band bursting away (each its strongest live burst): the cell's own light in its tone, then its
// thrown picture and its echoes (plain light, soft-edged: the effect's picture is the texture kind's, U-E). `arc` (the
// shield band, its free edge at o1): a break's burst is laid round the arch's centre (cx, cy) instead (BurstArc).
void DrawBursts(holo::Sink& s, const Burst* bursts, double now, const holo::Station* st, int segs, float lit, float o0, float o1, uint32_t tone,
                float alpha, float fade19l, float floorY, bool arc = false, float cx = 0, float cy = 0, const PicOut& po = PicOut())
{
    // (with pictures, po.to: the cells and the thrown pictures are the tile's, their light po.burstK x the stand-in's)
    auto quad = [&](const holo::Vtx& a, const holo::Vtx& b, const holo::Vtx& c, const holo::Vtx& d) {
        if (!po.to)
            return holo::Quad(s, true, a, b, c, d);
        holo::Vtx q[4] = {a, b, c, d};
        for (holo::Vtx& x : q)
            x.col = holo::Argb(x.col & 0xFFFFFFu, std::min(1.0f, (x.col >> 24) / 255.0f * po.burstK));
        PicQuad(*po.to, q[0], q[1], q[2], q[3]);
    };
    float from = lit;
    bool any = false;
    for (int k = 0; k < kBursts; ++k)
        if (bursts[k].Live(now))
            from = std::max(from, std::min(1.0f, bursts[k].from)), any = true;
    if (!any)
        return;
    for (int i = 0; i < segs; ++i)
    {
        const bool whole = holo::SegLit(i, segs, lit, true), part = !whole && lit > st[i * kPer].d + 1e-4f, lost = !whole && !part;
        if (lost && (i + 0.5f) / segs > from)
            break;
        float amp = 0, pick = 0, fadeC = 1, ageC = 99, secsC = 1, over = 0;
        int seedC = 0;
        bool brkC = false; // (the chosen burst is the break's)
        for (int k = 0; k < kBursts; ++k)
        {
            const Burst& b = bursts[k];
            if (!b.Live(now) || (lost && (i + 0.5f) / segs > std::max(lit, std::min(1.0f, b.from))))
                continue;
            const float age = static_cast<float>(now - b.at), reach = kPatReach * powf(std::max(0.0f, b.amp), 1.5f);
            const float back = lost ? 0.0f : std::max(0.0f, lit - (i + 0.5f) / segs), fromEnd = lit > 0.01f ? back / lit : 0.0f;
            const float inReach = lost ? 1.0f : 1 - holo::Smooth(holo::Clamp01((back - 0.5f * reach) / std::max(1e-3f, 0.5f * reach)));
            const float late = 0.18f * fromEnd + 0.06f * holo::Hash(i, b.seed + 3) + (lost ? b.sweep * (i + 0.5f) / segs : 0.0f);
            const float at = age - late, sh = 0.3f + 0.7f * holo::Hash(i, b.seed);
            const float a = b.brk ? (at < 0 ? 0.0f : std::min(1.0f, at / 0.05f)) * b.amp * sh * inReach : BurstEnv(at, b.secs) * b.amp * sh * inReach;
            const float fk = b.brk ? holo::Clamp01(fade19l) : 1.0f;
            if (a * fk > pick)
                amp = a, fadeC = fk, brkC = b.brk, pick = a * fk, seedC = b.seed, ageC = b.sweep > 0 ? at : age, secsC = b.secs, over = std::max(0.0f, b.amp - 1);
        }
        if (amp <= 0)
            continue;
        const float turn = kPatTurn * amp * (2 * holo::Hash(i, seedC + 7) - 1);
        if (lost) // the cell itself, in the burst alone
        {
            const float a = alpha * std::min(1.0f, 2 * amp) * fadeC;
            if (a <= 0.01f)
                continue;
            for (int j = 0; j + 1 < kPer; ++j)
                if (po.to)
                    GrainStep(s, *po.to, st[i * kPer + j], st[i * kPer + j + 1], float(j) / (kPer - 1), float(j + 1) / (kPer - 1), i, po.n, o0, o1, tone,
                              std::min(1.0f, a * po.burstK));
                else
                    holo::Piece(s, true, st[i * kPer + j], st[i * kPer + j + 1], o0, o1, tone, a, a, 1, 1, 0);
        }
        if (amp * fadeC <= 0.03f || kPatOut <= 0.01f)
            continue;
        const float across = fabsf(o1 - o0), grow = 1 + kPatOut * amp * (0.4f + 0.6f * holo::Hash(i, seedC + 17));
        const float age01 = holo::Clamp01(ageC / std::max(0.05f, secsC)), flyK = (over + (lost ? 0.5f : 0.0f)) * (1 - (1 - age01) * (1 - age01));
        const float dv = 0.3f * amp * (2 * holo::Hash(i, seedC + 13) - 1), hw = 1.45f * grow * across / 2;
        const float flyN = flyK * 2.5f * across * holo::Hash(i, seedC + 19) + dv * hw, flyT = flyK * 2.0f * across * (2 * holo::Hash(i, seedC + 23) - 1);
        const int passes = over > 0.2f ? 3 : 2;
        if (arc && brkC && kArcOn > 0.5f) // (19m: round the arch's centre, never turned; its flight without the cell's own lean dv)
        {
            const float flyR = flyK * 2.5f * across * holo::Hash(i, seedC + 19);
            const CellArc c = BurstArc(st, kPer, i, o0, o1, cx, cy, grow, flyR, flyT, floorY, passes == 3 ? 1.9f : 1.4f);
            if (!c.ok)
                continue;
            constexpr int kAlong = 16; // (the arc's steps along: its curve kept at any size)
            constexpr float kW[4] = {-1, -0.5f, 0.5f, 1};
            auto soft = [](float t) { t = fabsf(t); return t <= 0.5f ? 1.0f : std::max(0.0f, (1 - t) / 0.5f); };
            for (int pass = 0; pass < passes; ++pass)
            {
                const float g = pass == 2 ? 1.9f : pass ? 1.4f : 1.0f;
                const float aF = std::min(1.0f, alpha * kPatOutA * amp * (pass == 2 ? 0.3f : pass ? 0.5f : 1.0f)) * fadeC *
                                 std::max(0.0f, std::min(1.0f, kArcLight));
                auto corner = [&](int ia, int iw) {
                    const float a = -1 + 2.0f * ia / kAlong;
                    holo::Vtx q;
                    c.At(g, a, kW[iw], q.x, q.y);
                    q.z = 0, q.rhw = 1, q.u = 0.75f, q.v = 0;
                    if (po.to) // (the tile over the whole picture, as proto86's 19m pictures)
                        q.u = 0.5f + 0.5f * a, q.v = 0.5f - 0.5f * kW[iw];
                    q.col = holo::Argb(tone, aF * soft(a) * soft(kW[iw]));
                    return q;
                };
                for (int ia = 0; ia < kAlong; ++ia)
                    for (int iw = 0; iw < 3; ++iw)
                        quad(corner(ia, iw), corner(ia + 1, iw), corner(ia + 1, iw + 1), corner(ia, iw + 1));
            }
            continue;
        }
        const CellQuad f = BurstCell(st, kPer, i, o0, o1, grow, turn, flyN, flyT, floorY, passes == 3 ? 1.9f : 1.4f);
        if (!f.ok)
            continue;
        for (int pass = 0; pass < passes; ++pass)
        {
            const float g = pass == 2 ? 1.9f : pass ? 1.4f : 1.0f;
            const uint32_t col = holo::Argb(tone, std::min(1.0f, alpha * kPatOutA * amp * (pass == 2 ? 0.3f : pass ? 0.5f : 1.0f)) * fadeC);
            constexpr float kG[4] = {-1, -0.5f, 0.5f, 1};
            auto corner = [&](int ia, int iw) {
                holo::Vtx q;
                q.x = f.cx + (f.ax * f.ha * kG[ia] + f.bx * f.hw * kG[iw]) * g, q.y = f.cy + (f.ay * f.ha * kG[ia] + f.by * f.hw * kG[iw]) * g;
                q.z = 0, q.rhw = 1, q.u = 0.75f, q.v = 0;
                if (po.to)
                    q.u = 0.5f + 0.5f * kG[ia], q.v = 0.5f - 0.5f * kG[iw];
                q.col = (ia == 0 || ia == 3 || iw == 0 || iw == 3) ? (col & 0x00FFFFFFu) : col;
                return q;
            };
            for (int ia = 0; ia < 3; ++ia)
                for (int iw = 0; iw < 3; ++iw)
                    quad(corner(ia, iw), corner(ia + 1, iw), corner(ia + 1, iw + 1), corner(ia, iw + 1));
        }
    }
}

// ---- the arch's dress (arch_dress.h): a row of cells drawn anew from its outlines. Each cell's outline lives in its own
// frame (U: x along the arch in pixels at the band's middle radius, y across from the band's middle, + outward), is cut at
// the value's front there, sheared by the row's lean (Q), cut where the ship circle crosses the band, and laid round the
// arch's centre: x as arc length at the middle radius, y as the radius. The fill, the rings inside the outline (the rim,
// the tone's inner glow, the hold's band), the equipment's motif pictures (UVs in the cell's frame, so a picture leans
// with its cell and stays inside it) all come from that one outline.
struct P2
{
    float x, y;
};
using Poly = std::vector<P2>;
float PolyArea(const Poly& p)
{
    float a = 0;
    for (size_t i = 0, n = p.size(); i < n; ++i)
        a += p[i].x * p[(i + 1) % n].y - p[(i + 1) % n].x * p[i].y;
    return a / 2;
}
// keeps the part where nx x + ny y <= c (Sutherland-Hodgman, one plane)
Poly ClipHalf(const Poly& in, float nx, float ny, float c)
{
    Poly o;
    const size_t n = in.size();
    for (size_t i = 0; i < n; ++i)
    {
        const P2& p = in[i];
        const P2& q = in[(i + 1) % n];
        const float dp = nx * p.x + ny * p.y - c, dq = nx * q.x + ny * q.y - c;
        if (dp <= 0)
            o.push_back(p);
        if ((dp < 0 && dq > 0) || (dp > 0 && dq < 0))
        {
            const float t = dp / (dp - dq);
            o.push_back({p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t});
        }
    }
    return o.size() >= 3 ? o : Poly();
}
Poly Subdivide(const Poly& in, float most)
{
    Poly o;
    for (size_t i = 0, n = in.size(); i < n; ++i)
    {
        const P2& p = in[i];
        const P2& q = in[(i + 1) % n];
        const int k = std::max(1, std::min(32, static_cast<int>(ceilf(hypotf(q.x - p.x, q.y - p.y) / most))));
        for (int j = 0; j < k; ++j)
            o.push_back({p.x + (q.x - p.x) * j / k, p.y + (q.y - p.y) * j / k});
    }
    return o;
}
// the outline moved `d` pixels inward (counter-clockwise outline): each corner along its bisector, its mitre held to 3 d
Poly Inset(const Poly& p, float d)
{
    const size_t n = p.size();
    Poly o(n);
    for (size_t i = 0; i < n; ++i)
    {
        const P2& a = p[(i + n - 1) % n];
        const P2& b = p[i];
        const P2& c = p[(i + 1) % n];
        float e0x = b.x - a.x, e0y = b.y - a.y, e1x = c.x - b.x, e1y = c.y - b.y;
        const float l0 = Most(1e-4f, hypotf(e0x, e0y)), l1 = Most(1e-4f, hypotf(e1x, e1y));
        e0x /= l0, e0y /= l0, e1x /= l1, e1y /= l1;
        const float n0x = -e0y, n0y = e0x, n1x = -e1y, n1y = e1x; // (left of each edge: inside)
        float mx = n0x + n1x, my = n0y + n1y;
        const float ml = hypotf(mx, my);
        if (ml < 1e-3f)
            mx = n1x, my = n1y;
        else
            mx /= ml, my /= ml;
        const float cosH = Most(1.0f / 3, mx * n1x + my * n1y);
        o[i] = {b.x + mx * d / cosH, b.y + my * d / cosH};
    }
    return o;
}
// ear clipping (a simple outline, either turn): index triples
void Triangulate(const Poly& p, std::vector<int>& tri)
{
    tri.clear();
    const int n = static_cast<int>(p.size());
    if (n < 3)
        return;
    std::vector<int> idx(n);
    const bool ccw = PolyArea(p) > 0;
    for (int i = 0; i < n; ++i)
        idx[i] = ccw ? i : n - 1 - i;
    auto cross = [&](const P2& a, const P2& b, const P2& c) { return (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y); };
    int guard = 0;
    while (idx.size() > 3 && guard++ < 4 * n)
    {
        bool cut = false;
        const int m = static_cast<int>(idx.size());
        for (int i = 0; i < m && !cut; ++i)
        {
            const int ia = idx[(i + m - 1) % m], ib = idx[i], ic = idx[(i + 1) % m];
            if (cross(p[ia], p[ib], p[ic]) <= 1e-6f)
                continue;
            bool inside = false;
            for (int j = 0; j < m && !inside; ++j)
            {
                const int q = idx[j];
                if (q == ia || q == ib || q == ic)
                    continue;
                inside = cross(p[ia], p[ib], p[q]) > 0 && cross(p[ib], p[ic], p[q]) > 0 && cross(p[ic], p[ia], p[q]) > 0;
            }
            if (inside)
                continue;
            tri.push_back(ia), tri.push_back(ib), tri.push_back(ic);
            idx.erase(idx.begin() + i);
            cut = true;
        }
        if (!cut) // (a degenerate rest: a fan)
            break;
    }
    for (size_t i = 1; i + 1 < idx.size(); ++i)
        tri.push_back(idx[0]), tri.push_back(idx[i]), tri.push_back(idx[i + 1]);
}
uint32_t Scale(uint32_t rgb, float k)
{
    auto c = [&](int sh) { return static_cast<uint32_t>(std::min(255.0f, Most(0.0f, ((rgb >> sh) & 255) * k + 0.5f))) << sh; };
    return c(16) | c(8) | c(0);
}
// relative luminance (sRGB, WCAG) and the contrast ratio of two colours
float Lum(uint32_t rgb)
{
    auto ch = [&](int sh) {
        const float c = ((rgb >> sh) & 255) / 255.0f;
        return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f);
    };
    return 0.2126f * ch(16) + 0.7152f * ch(8) + 0.0722f * ch(0);
}
bool InsidePoly(const Poly& p, const P2& q)
{
    bool in = false;
    for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++)
        if ((p[i].y > q.y) != (p[j].y > q.y) && q.x < (p[j].x - p[i].x) * (q.y - p[i].y) / (p[j].y - p[i].y) + p[i].x)
            in = !in;
    return in;
}
float Contrast(uint32_t a, uint32_t b)
{
    const float la = Lum(a), lb = Lum(b);
    return (Most(la, lb) + 0.05f) / (Least(la, lb) + 0.05f);
}
// What one dressed row is drawn with (one half of the arch)
struct DressIn
{
    const archdress::Row* row = nullptr;
    const holo::EdgeBand* e = nullptr;        // the meter's band (its radii, where the ship circle crosses it)
    const holo::EdgeBand* f = nullptr;        // the band whose angles place the cells (Row::align: the shield's)
    const holo::Sink* s = nullptr;            // the shimmer's frame (its scanlines)
    std::vector<holo::Vtx>* dark = nullptr;   // the fills
    std::vector<holo::Vtx>* light = nullptr;  // the lit cells' light, the unlit outlines
    std::vector<holo::Vtx>* over = nullptr;   // the rims, the inner glow, the hold's band
    std::vector<holo::Vtx>* pic = nullptr;    // the motif's triangles (a List::Pictured entry; null: none)
    const archdress::Motif* motif = nullptr;
    const motiftrace::Trace* trace = nullptr; // (a traced motif: its shapes; null: none, or the pictures above)
    const holo::Look* k = nullptr;
    const holo::Appear* appear = nullptr;
    int side = 1, cells = 0, seed = 0, motion = 0;
    float lit = 0, ghost = 0;                 // the band's places (0..1 of its cells)
    float H = 1080, A = 1, edgeY = 1e9f;
    uint32_t meter = 0, tone = 0;             // the meter's colour; the rims' and motif's tone (no look: the meter's)
    float hold = 0;                           // the hold's strength now (0 none)
    float fire = 0;                           // how far the hold's time is in (0 calm .. 1 under fire)
    const archdress::Hold* hd = nullptr;
    float rMid = 0, hw = 0, bandOff = 0;      // the meter's band: its middle radius, half width, middle off the path
    int* motifCells = nullptr;                // (a traced motif) counts the cells it is drawn in, and of them those
    int* motifDrawn = nullptr;                // with a shape drawn (Out::motifCells / motifDrawn)
    reticleview::MotifSaid* motifLay = nullptr; // ... and what the last of them drew (Out::motifSaid)
};
// A traced motif in cell i (DressRow's frame: x along, y across + outward, before the lean; `u` the cell's outline), kept
// clear of the rim, its inner glow and the hold's band (the larger of half the glow and the band; 1 px at least). A
// material: its puffs (motiftrace::Grain) over the cell's inside in a faint haze, leaning with the cell, a grain cell a
// seventh of the inside's height (2 px at least: the same character at every size), every other cell mirrored. Else what
// motiftrace::Lay makes of the picture in a cell of this size (`layFor`: the row's, one per cell size), by the rules for a
// picture nobody has seen (motif_trace.h Trace::form, Layout): a shapeless blob, or shapes that do not read at this size,
// the soft glowing oval over the cell; a long shape once along the cell, stretched to its length, leaning with it, every
// other cell's turned end for end; a compact one as one to three upright copies of its square (the lean moves their
// centres only). Each shape drawn as a strip (strokes: at least minStrokePx - scaled with the screen above 1080 lines -
// and 6 % of the square, an open one wider where the picture is brighter, its faint ends narrowing to points; a
// cornered loop's - a hexagon's - straight between its corners, mitred, thin enough to keep them open), a fan (filled
// outlines) or a fading fan (a glow's halo). Its colour: the tone leaning `white` to white, whiter until
// its contrast reaches contrastMin against the lit body and 1.4 against the rim (it never fuses with it); still short at
// white: a dark keyline under it. A cell the value's front crosses shows its motif whole, never cut, at `unlit` (lit only
// once the cell is full). Returns the shapes drawn (the glow: 1; 0: nothing to draw in this cell).
template <class V, class S, class L>
int TracedMotif(const DressIn& in, const Poly& u, int i, float thc, float seg, uint32_t body, uint32_t rimRgb, const V& vtx, const S& shear, const L& layFor)
{
    const archdress::Row& r = *in.row;
    const archdress::Motif& mo = *in.motif;
    const motiftrace::Trace& tr = *in.trace;
    if (u.size() < 3)
        return 0;
    const float s1080 = in.H / 1080, rimPx = r.rimPx > 0 ? Most(1.0f, r.rimPx * s1080) : 0.0f;
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (const P2& q : u)
        x0 = Least(x0, q.x), x1 = Most(x1, q.x), y0 = Least(y0, q.y), y1 = Most(y1, q.y);
    const float glowIn = r.glowAlpha > 0 ? 0.5f * r.glowPx * s1080 : 0.0f;
    const float bandIn = in.hd && !r.meter && !r.extra ? in.hd->bandPx * s1080 : 0.0f;
    const float inset = rimPx + Most(Most(1.0f, s1080), Most(glowIn, bandIn)), lc = x1 - x0 - 2 * inset, hc = y1 - y0 - 2 * inset;
    if (lc < 3 || hc < 3)
        return 0;
    const float yc = (y0 + y1) / 2, xm = (x0 + x1) / 2;
    auto offAt = [&](float y) { return shear(Poly{{0.0f, y}})[0].x; }; // the lean's shift along at y
    // the colour and its contrast floor against the lit body at its lightest (its outer shade and added light), with a 5 %
    // margin for the strokes' soft edges
    const uint32_t fill = Scale(body, Most(r.shadeIn, r.shadeOut) * (1 + Most(0.0f, r.bodyLight)));
    const float need = mo.contrastMin * 1.05f;
    float wsh = holo::Clamp01(mo.white);
    uint32_t mc = holo::Mix(in.tone, 0xFFFFFF, wsh);
    constexpr float kApartFromRim = 1.4f;
    // (lines and outlines stay apart from the rim's colour; a material's puffs fill the cell and keep their tone)
    const bool apart = rimPx > 0 && tr.kind != "material";
    auto short_ = [&] { return Contrast(mc, fill) < need || (apart && Contrast(mc, rimRgb) < kApartFromRim); };
    while (short_() && wsh < 1)
        wsh = Least(1.0f, wsh + 0.05f), mc = holo::Mix(in.tone, 0xFFFFFF, wsh);
    const bool keyline = short_();
    // the ship circle's cut (DressRow's hubCut, as a test of a point after the lean)
    const holo::EdgeBand& e = *in.e;
    const holo::EdgeBand& f = in.f ? *in.f : e;
    bool hub = r.hub && e.hug && i <= 1;
    float hnx = 0, hny = 0, hd = 0;
    if (hub)
    {
        const float tc = f.start + (i + 0.5f) * f.step;
        const float ax = (e.hsIn - tc) * in.rMid, ay = e.rIn - in.rMid, bx = (e.hsOut - tc) * in.rMid, by = e.rOut - in.rMid;
        hnx = by - ay, hny = -(bx - ax);
        if (hnx > 0)
            hnx = -hnx, hny = -hny;
        const float l = Most(1e-4f, hypotf(hnx, hny));
        hnx /= l, hny /= l, hd = hnx * ax + hny * ay;
    }
    // (the value's front in the cell: the motif whole, never cut - lit once the cell is full, `unlit` while the front is in
    // it, crossing over as the front runs its last tenth; never lit over the cell's dark unlit part)
    const float litShare = holo::Clamp01(in.lit * in.cells - i);
    const float aCell = mo.alpha * seg * (mo.unlit + (1 - mo.unlit) * holo::Smooth(holo::Clamp01((litShare - 0.9f) / 0.1f)));
    auto alphaAt = [&](const P2& leant) {
        if (hub && hnx * leant.x + hny * leant.y > hd) // (ClipHalf keeps n.p <= d)
            return 0.0f;
        return aCell;
    };
    // (the floors in pixels at 1080 lines and under, scaled with the screen above: the stroke keeps its share of the cell
    // at 3840 as at 1920)
    const float up = Most(1.0f, s1080), feather = 0.6f, minW = Most(0.5f, mo.minStrokePx) * up;
    std::vector<int> tri;
    int drawn = 0;
    // a filled outline (leant, anticlockwise or not) and its soft outer edge
    auto fillSoft = [&](Poly q, float k) {
        if (q.size() < 3)
            return;
        if (PolyArea(q) < 0)
            std::reverse(q.begin(), q.end());
        std::vector<float> aq(q.size());
        for (size_t j = 0; j < q.size(); ++j)
            aq[j] = alphaAt(q[j]) * k;
        Triangulate(q, tri);
        for (int t : tri)
            in.over->push_back(vtx(q[t], thc, mc, aq[t], 0));
        for (size_t j = 0, nq = q.size(); j < nq; ++j) // (the edge: outward of an anticlockwise outline is its right)
        {
            const P2& a = q[j];
            const P2& b = q[(j + 1) % nq];
            const float l = Most(1e-4f, hypotf(b.x - a.x, b.y - a.y)), ox = (b.y - a.y) / l * feather, oy = -(b.x - a.x) / l * feather;
            const holo::Vtx A = vtx(a, thc, mc, aq[j], 0), B = vtx(b, thc, mc, aq[(j + 1) % nq], 0);
            const holo::Vtx C = vtx({b.x + ox, b.y + oy}, thc, mc, 0, 0), D = vtx({a.x + ox, a.y + oy}, thc, mc, 0, 0);
            in.over->push_back(A), in.over->push_back(B), in.over->push_back(C), in.over->push_back(A), in.over->push_back(C), in.over->push_back(D);
        }
    };
    if (tr.kind == "material") // (its puffs over the cell's inside, leaning with it)
    {
        const float gp = Most(2.0f, hc / 7);
        const int cols = std::max(2, static_cast<int>(lroundf(lc / gp))), rows = std::max(2, static_cast<int>(lroundf(hc / gp)));
        // (two levels: a faint haze round the puffs - its strength under the measure's edge band - then the puffs)
        constexpr float kHaze = 0.27f;
        for (int lv = 0; lv < 2; ++lv)
            for (const motiftrace::Element& el : motiftrace::Grain(tr, cols, rows, lv ? 0.5f : 0.25f, (i & 1) != 0))
            {
                Poly plain;
                for (size_t j = 0; j + 1 < el.pts.size(); j += 2)
                {
                    const P2 q{x0 + inset + el.pts[j] * lc, y1 - inset - el.pts[j + 1] * hc};
                    if (plain.empty() || hypotf(q.x - plain.back().x, q.y - plain.back().y) >= 0.4f)
                        plain.push_back(q);
                }
                if (plain.size() >= 3)
                    fillSoft(shear(plain), lv ? 1.0f : kHaze), drawn += lv;
            }
        return drawn;
    }
    // the motif laid into this cell (motiftrace::Lay: pure, the same the bench's `flbench motifs` reports): what its form
    // and its legibility at this size make of it
    const motiftrace::Layout& lay = layFor(lc, hc, minW);
    if (lay.drawn == "glow")
    {
        // the soft glow (a shapeless picture, or shapes that do not read at this size): an oval over the cell's inside,
        // leaning with it, its middle third whole, fading to nothing at its edge
        constexpr int kSeg = 24;
        constexpr float kCore = 0.45f, kGlow = 0.95f;
        const float rx = 0.5f * lc, ry = 0.5f * hc;
        Poly ring, inner;
        for (int k = 0; k < kSeg; ++k)
        {
            const float a = 2 * kPi * k / kSeg;
            ring.push_back({xm + rx * cosf(a), yc + ry * sinf(a)}), inner.push_back({xm + kCore * rx * cosf(a), yc + kCore * ry * sinf(a)});
        }
        ring = shear(ring), inner = shear(inner);
        const P2 mid = shear(Poly{{xm, yc}})[0];
        const holo::Vtx M = vtx(mid, thc, mc, alphaAt(mid) * kGlow, 0);
        for (int k = 0; k < kSeg; ++k)
        {
            const int k2 = (k + 1) % kSeg;
            const holo::Vtx PI = vtx(inner[k], thc, mc, alphaAt(inner[k]) * kGlow, 0), QI = vtx(inner[k2], thc, mc, alphaAt(inner[k2]) * kGlow, 0);
            const holo::Vtx P = vtx(ring[k], thc, mc, 0, 0), Q = vtx(ring[k2], thc, mc, 0, 0);
            in.over->push_back(M), in.over->push_back(PI), in.over->push_back(QI);
            in.over->push_back(PI), in.over->push_back(P), in.over->push_back(Q), in.over->push_back(PI), in.over->push_back(Q), in.over->push_back(QI);
        }
        return 1;
    }
    const bool along = lay.drawn == "along";
    for (int c = 0; c < lay.copies; ++c)
    {
        // (a square copy stands upright - the lean moves its centre, never shears it; a long shape lies over the cell's
        // whole inside and leans with it, every other cell's turned end for end)
        const float xc = along ? xm : x0 + inset + lay.pitch * (c + 0.5f) + offAt(yc), turn = along && (i & 1) ? -1.0f : 1.0f;
        for (const motiftrace::Placed& el : lay.els)
        {
            Poly sub;
            for (size_t j = 0; j + 1 < el.pts.size(); j += 2)
                sub.push_back({xc + turn * el.pts[j], yc - el.pts[j + 1]});
            if (along)
                sub = shear(sub);
            if (sub.size() < 2)
                continue;
            const bool filled = el.filled, closed = el.closed;
            const std::vector<float>& hw = el.half;
            if (el.soft) // a glow's halo: light fading from its core's edge out to it (never a ring)
            {
                // (its strength at the core's edge: a halo, a third of the core's and under the measure's edge band)
                constexpr float kHalo = 0.27f;
                const Poly& plain = sub;
                P2 mid{0, 0};
                for (const P2& p : plain)
                    mid.x += p.x / plain.size(), mid.y += p.y / plain.size();
                const float fc = el.core;
                const float a = alphaAt(mid) * kHalo;
                for (size_t j = 0, nq = plain.size(); j < nq; ++j)
                {
                    const P2& p = plain[j];
                    const P2& q = plain[(j + 1) % nq];
                    const P2 pi{mid.x + (p.x - mid.x) * fc, mid.y + (p.y - mid.y) * fc}, qi{mid.x + (q.x - mid.x) * fc, mid.y + (q.y - mid.y) * fc};
                    const holo::Vtx M = vtx(mid, thc, mc, a, 0), PI = vtx(pi, thc, mc, a, 0), QI = vtx(qi, thc, mc, a, 0);
                    const holo::Vtx P = vtx(p, thc, mc, 0, 0), Q = vtx(q, thc, mc, 0, 0);
                    if (fc > 0.05f)
                        in.over->push_back(M), in.over->push_back(PI), in.over->push_back(QI);
                    in.over->push_back(PI), in.over->push_back(P), in.over->push_back(Q), in.over->push_back(PI), in.over->push_back(Q), in.over->push_back(QI);
                }
                ++drawn;
                continue;
            }
            if (!filled && hw.size() != sub.size())
                continue;
            ++drawn;
            if (filled && PolyArea(sub) < 0)
                std::reverse(sub.begin(), sub.end());
            const Poly& leant = sub; // (placed leant already: upright, its centre on the leaning cell's)
            std::vector<float> al(sub.size());
            for (size_t j = 0; j < sub.size(); ++j)
                al[j] = alphaAt(leant[j]);
            if (filled) // (the fill; its edge softened below by a strip of no core along it)
            {
                Poly q = leant;
                std::vector<float> aq = al;
                if (PolyArea(q) < 0)
                    std::reverse(q.begin(), q.end()), std::reverse(aq.begin(), aq.end());
                Triangulate(q, tri);
                for (int t : tri)
                    in.over->push_back(vtx(q[t], thc, mc, aq[t], 0));
            }
            // a strip: per point the normal of its two segments (mitred, at most twice the width)
            const size_t ns = leant.size();
            std::vector<P2> nrm(ns);
            for (size_t j = 0; j < ns; ++j)
            {
                const bool hasPrev = closed || j > 0, hasNext = closed || j + 1 < ns;
                const P2& p = leant[j];
                const P2& pa = leant[hasPrev ? (j + ns - 1) % ns : j];
                const P2& pb = leant[hasNext ? (j + 1) % ns : j];
                float t0x = p.x - pa.x, t0y = p.y - pa.y, t1x = pb.x - p.x, t1y = pb.y - p.y;
                const float l0 = hypotf(t0x, t0y), l1 = hypotf(t1x, t1y);
                if (l0 > 1e-4f)
                    t0x /= l0, t0y /= l0;
                if (l1 > 1e-4f)
                    t1x /= l1, t1y /= l1;
                float tx = (l0 > 1e-4f ? t0x : 0) + (l1 > 1e-4f ? t1x : 0), ty = (l0 > 1e-4f ? t0y : 0) + (l1 > 1e-4f ? t1y : 0);
                const float tl = hypotf(tx, ty);
                if (tl < 1e-4f)
                    tx = l1 > 1e-4f ? t1x : 1, ty = l1 > 1e-4f ? t1y : 0;
                else
                    tx /= tl, ty /= tl;
                const float cosH = l0 > 1e-4f && l1 > 1e-4f ? Most(0.5f, tx * t1x + ty * t1y) : 1.0f;
                nrm[j] = {-ty / cosH, tx / cosH};
            }
            auto strip = [&](uint32_t rgb, float add, float aK) {
                const size_t segs = closed ? ns : ns - 1;
                for (size_t j = 0; j < segs; ++j)
                {
                    const size_t j2 = (j + 1) % ns;
                    // three bands across: the soft edge, the core, the soft edge (a filled outline, turned
                    // anticlockwise: only its outer soft edge, the right of its way - over the fill it would double up);
                    // the half width at each end its point's
                    const float h1 = hw[j] + add, h2 = hw[j2] + add;
                    const float offA[4] = {-h1 - feather, -h1, h1, h1 + feather}, offB[4] = {-h2 - feather, -h2, h2, h2 + feather};
                    for (int b = 0; b < (filled ? 1 : 3); ++b)
                    {
                        const float kA = b == 0 ? 0.0f : 1.0f, kB = b == 2 ? 0.0f : 1.0f;
                        const P2 p0{leant[j].x + nrm[j].x * offA[b], leant[j].y + nrm[j].y * offA[b]}, p1{leant[j2].x + nrm[j2].x * offB[b], leant[j2].y + nrm[j2].y * offB[b]};
                        const P2 p2{leant[j2].x + nrm[j2].x * offB[b + 1], leant[j2].y + nrm[j2].y * offB[b + 1]}, p3{leant[j].x + nrm[j].x * offA[b + 1], leant[j].y + nrm[j].y * offA[b + 1]};
                        const holo::Vtx A = vtx(p0, thc, rgb, al[j] * aK * kA, 0), B = vtx(p1, thc, rgb, al[j2] * aK * kA, 0);
                        const holo::Vtx C = vtx(p2, thc, rgb, al[j2] * aK * kB, 0), D = vtx(p3, thc, rgb, al[j] * aK * kB, 0);
                        in.over->push_back(A), in.over->push_back(B), in.over->push_back(C), in.over->push_back(A), in.over->push_back(C), in.over->push_back(D);
                    }
                }
            };
            if (keyline && !filled)
                strip(0x000000, Most(1.0f, s1080), 0.6f);
            strip(mc, 0.0f, 1.0f);
        }
    }
    return drawn;
}
void DressRow(const DressIn& in)
{
    const archdress::Row& r = *in.row;
    const holo::EdgeBand& e = *in.e;
    const holo::EdgeBand& f = in.f ? *in.f : e;
    if (r.shapes.empty() || in.cells <= 0 || in.hw <= 0.5f || f.step <= 0)
        return;
    const float s1080 = in.H / 1080, pitch = f.step * in.rMid;
    const float gs = r.gapPx >= 0 ? holo::Clamp01(1 - r.gapPx * s1080 / Most(1.0f, pitch)) : 1 - f.gap;
    // (the pivot, across from the path: the gap's middle, or the row's band's middle + pivotV half-widths)
    const float pivot = r.pivotPx * s1080 + (r.pivotBand ? in.bandOff + r.pivotV * in.hw : 0.0f);
    const float rimPx = r.rimPx > 0 ? Most(1.0f, r.rimPx * s1080) : 0.0f, glowPx = r.glowPx * s1080;
    const holo::Sink& s = *in.s;
    auto vtx = [&](const P2& q, float th0, uint32_t rgb, float a, float scan) {
        const float rr = in.rMid + q.y, th = th0 + q.x / Most(1.0f, in.rMid);
        holo::Vtx v;
        v.x = e.cx + in.side * rr * sinf(th), v.y = e.cy - rr * cosf(th), v.z = 0, v.rhw = 1;
        v.col = holo::Argb(rgb, holo::Clamp01(a));
        v.u = 0.75f - 0.5f * scan * s.scanDepth, v.v = (v.y + s.scanScroll) / Most(1.0f, s.scanPx);
        return v;
    };
    auto shear = [&](Poly p) {
        if (r.lean != 0)
            for (P2& q : p)
            {
                const float d = q.y + in.bandOff - pivot;
                q.x += r.lean * (r.leanAbs ? fabsf(d) : d);
            }
        return p;
    };
    // the ship circle: the first cells cut along the line through where it crosses the band's two edges (Q, cell i)
    auto hubCut = [&](Poly p, int i) {
        if (!r.hub || !e.hug || i > 1 || p.empty())
            return p;
        const float thc = f.start + (i + 0.5f) * f.step;
        const float ax = (e.hsIn - thc) * in.rMid, ay = e.rIn - in.rMid, bx = (e.hsOut - thc) * in.rMid, by = e.rOut - in.rMid;
        // keep the side away from the crown: the line's normal pointing toward smaller x
        float nx = by - ay, ny = -(bx - ax);
        if (nx > 0)
            nx = -nx, ny = -ny;
        const float l = Most(1e-4f, hypotf(nx, ny));
        nx /= l, ny /= l;
        return ClipHalf(p, nx, ny, nx * ax + ny * ay);
    };
    std::vector<int> tri;
    auto fill = [&](std::vector<holo::Vtx>& o, const Poly& q, float th0, uint32_t rgb, float a, float scan, bool shade) {
        Triangulate(q, tri);
        for (int t : tri)
        {
            const float sh = shade ? r.shadeIn + (r.shadeOut - r.shadeIn) * holo::Clamp01((q[t].y / in.hw + 1) / 2) : 1.0f;
            o.push_back(vtx(q[t], th0, shade ? Scale(rgb, sh) : rgb, a, scan));
        }
    };
    // the band between the outline moved d0 and d1 inward, its alpha a0 at d0 and a1 at d1
    auto ring = [&](std::vector<holo::Vtx>& o, const Poly& q, float th0, float d0, float d1, uint32_t rgb, float a0, float a1, float scan) {
        if (d1 <= d0 || (a0 <= 0.004f && a1 <= 0.004f) || q.size() < 3)
            return;
        const Poly p0 = d0 > 0 ? Inset(q, d0) : q, p1 = Inset(q, d1);
        for (size_t j = 0, n = q.size(); j < n; ++j)
        {
            const size_t k2 = (j + 1) % n;
            const holo::Vtx a = vtx(p0[j], th0, rgb, a0, scan), b = vtx(p0[k2], th0, rgb, a0, scan);
            const holo::Vtx c = vtx(p1[k2], th0, rgb, a1, scan), d = vtx(p1[j], th0, rgb, a1, scan);
            o.push_back(a), o.push_back(b), o.push_back(c), o.push_back(a), o.push_back(c), o.push_back(d);
        }
    };
    auto ccw = [](Poly p) {
        if (PolyArea(p) < 0)
            std::reverse(p.begin(), p.end());
        return p;
    };
    const archdress::Motif* mo = in.motif;
    // (a traced motif's layout: one per cell size in this row - the cells of a row are one size but where they grow)
    struct Laid
    {
        float len, height;
        motiftrace::Layout lay;
    };
    std::vector<Laid> lays;
    auto layFor = [&](float len, float height, float minW) -> const motiftrace::Layout& {
        for (const Laid& l : lays)
            if (fabsf(l.len - len) < 0.05f && fabsf(l.height - height) < 0.05f)
                return l.lay;
        lays.push_back({len, height, motiftrace::Lay(*in.trace, len, height, r.lean * (r.leanAbs ? 2.0f : 1.0f), minW)});
        return lays.back().lay;
    };
    const uint32_t tw = holo::Mix(in.tone, 0xFFFFFF, holo::Clamp01(r.rimWhite));
    uint32_t body = r.bodyRgb ? r.bodyRgb : in.meter;
    if (in.hd && in.hd->body && in.hd->bodyShare > 0 && in.fire > 0) // (under fire: the lit body's own state colour)
        body = holo::Mix(body, in.hd->body, holo::Clamp01(in.hd->bodyShare * in.fire));
    const uint32_t outline = r.outlineRgb ? r.outlineRgb : in.meter;
    const size_t d0 = in.dark->size(), l0 = in.light->size(), o0 = in.over->size(), p0 = in.pic ? in.pic->size() : 0;
    const float litX = in.lit * in.cells, ghostX = in.ghost * in.cells;
    for (int i = std::max(0, r.from); i < in.cells; ++i)
    {
        const float seg = in.A * (in.appear ? in.appear->Segment(*in.k, (i + 0.5f) / in.cells, holo::Hash(i, in.seed), in.motion) : 1.0f);
        if (seg <= 0.004f)
            continue;
        const size_t si = static_cast<size_t>(i) % r.shapes.size();
        const bool flip = si < r.mirror.size() && r.mirror[si] && (i & 1);
        const std::vector<float>& sh = r.shapes[si];
        const float thc = f.start + (i + 0.5f) * f.step;
        const float deg = thc * 180 / kPi, grow = r.growPx > 0 ? holo::Smooth(holo::Clamp01((deg - r.growFromDeg) / Most(0.1f, r.growDeg))) : 0.0f;
        Poly u;
        // (v scaled by the cell's index, held in the envelope; where cells may grow its top rises by growPx: a cell reaching
        // past it - as the mock-ups' min(top, cap + grow) - follows)
        const float vk = Most(0.05f, r.vScale0 + r.vScaleStep * i), vTop = r.vMax + r.growPx * s1080 * grow / in.hw;
        for (size_t j = 0; j + 1 < sh.size(); j += 2)
            u.push_back({(flip ? -sh[j] : sh[j]) * pitch * gs, std::min(vTop, std::max(r.vMin, sh[j + 1] * vk)) * in.hw});
        u = Subdivide(ccw(u), Most(2.0f, 3 * s1080));
        // the value's front in the cell (a line along the cell's own lean); the part just lost: the ghost's
        const float xF = (litX - i - 0.5f) * pitch;
        const Poly litU = litX >= i + 1 ? u : litX <= i ? Poly() : ClipHalf(u, 1, 0, xF);
        const Poly offU = litX >= i + 1 ? Poly() : litX <= i ? u : ClipHalf(u, -1, 0, -xF);
        const bool gone = !offU.empty() && ghostX > litX + 0.25f && i < ghostX;
        // the unlit part: a dark body, its outline (the part just lost paler and stronger), a trace of the motif
        if (!offU.empty())
        {
            const Poly q = hubCut(shear(offU), i);
            if (!q.empty())
            {
                const uint32_t oc = gone ? holo::Mix(outline, 0xFFFFFF, in.k->ghostWhite) : outline;
                const float oa = r.outlineAlpha * seg * (gone ? in.k->ghostGain : 1.0f);
                fill(*in.dark, q, thc, r.unlitRgb, r.unlitAlpha * seg, 0, false);
                ring(*in.light, q, thc, 0, Most(1.0f, rimPx * 0.8f), oc, oa, oa, 0.4f);
            }
        }
        // a TRACED motif (Motif::trace): the picture's shapes in the cell, crisp at any size - strokes at least minStrokePx
        // wide with a 0.6 px soft edge, filled outlines; laid over the body (List::over, before the cell's glow and rim);
        // lit where the cell is, `unlit` of it beyond the value's front; nothing past the ship circle's cut
        if (mo && in.trace)
        {
            const int drew = TracedMotif(in, u, i, thc, seg, body, tw, vtx, shear, layFor);
            if (in.motifCells)
                ++*in.motifCells, *in.motifDrawn += drew > 0;
            if (in.motifLay && lays.size() == 1 && !in.motifLay->drawn[0])
            {
                const Laid& l = lays[0];
                reticleview::MotifSaid& ms = *in.motifLay;
                strncpy_s(ms.drawn, l.lay.drawn.c_str(), _TRUNCATE), strncpy_s(ms.why, l.lay.why.c_str(), _TRUNCATE), strncpy_s(ms.fail, l.lay.fail.c_str(), _TRUNCATE);
                ms.lenPx = l.len, ms.heightPx = l.height, ms.side = l.lay.side, ms.stroke = l.lay.stroke, ms.kept = l.lay.kept;
                ms.merged = l.lay.merged, ms.opening = l.lay.opening, ms.copies = l.lay.copies;
            }
        }
        // the lit part: the body laid over the glass, its light, the motif, the tone's inner glow, the hold's band, the rim
        if (!litU.empty())
        {
            const Poly q = hubCut(shear(litU), i);
            if (q.empty())
                continue;
            fill(*in.dark, q, thc, body, r.bodyAlpha * seg, 0, true);
            if (r.bodyLight > 0)
                fill(*in.light, q, thc, body, r.bodyLight * seg, 1, false);
            if (glowPx > 0.5f && r.glowAlpha > 0)
                ring(*in.over, q, thc, rimPx, rimPx + glowPx, tw, r.glowAlpha * seg, 0, 0);
            uint32_t rimRgb = tw;
            if (in.hold > 0.004f && in.hd)
            {
                const float bw = Most(1.5f, in.hd->bandPx * s1080), soft = Most(1.0f, bw / 3);
                const float lum = Most(in.hd->lumMin, holo::Clamp01(r.shadeOut));
                const uint32_t blue = Scale(in.hd->rgb, lum);
                const float ba = holo::Clamp01(in.hd->alpha * in.hold) * seg;
                ring(*in.over, q, thc, rimPx, rimPx + bw, blue, ba, ba, 0);
                ring(*in.over, q, thc, rimPx + bw, rimPx + bw + soft, blue, ba, 0, 0);
                rimRgb = holo::Mix(tw, holo::Mix(in.hd->rgb, 0xFFFFFF, in.hd->edgeWhite), holo::Clamp01(in.hold));
            }
            if (rimPx > 0)
                ring(*in.over, q, thc, 0, rimPx, rimRgb, r.rimAlpha * seg, r.rimAlpha * seg, 0.4f);
        }
        // the material marks (archdress::Mark) on every cell, lit or not: their colour x unlit .. 1 by the cell's lit share
        for (const archdress::Mark& mk : r.marks)
        {
            const Poly m = hubCut(shear(Subdivide(ccw(archdress::MarkAt<P2>(mk, flip, pitch, gs, vk, in.hw)), Most(2.0f, 3 * s1080))), i);
            const float ls = holo::Clamp01(litX - i);
            if (!m.empty() && mk.alpha > 0)
                fill(*in.over, m, thc, Scale(mk.rgb, mk.unlit + (1 - mk.unlit) * ls), mk.alpha * seg, 0, false);
        }
        // the motif: per copy, the cell's part inside the copy's square (U, before the lean), UVs over that square
        if (mo && in.pic)
        {
            const uint32_t mc = holo::Mix(in.tone, 0xFFFFFF, holo::Clamp01(mo->white));
            for (int part = 0; part < 2; ++part)
            {
                const Poly& pu = part ? offU : litU;
                const float a = mo->alpha * seg * (part ? mo->unlit : 1.0f);
                if (pu.empty() || a <= 0.004f)
                    continue;
                const int n = mo->count;
                for (int c = 0; c < std::max(1, n); ++c)
                {
                    Poly cp = pu;
                    float x0 = 0, y0 = 0, side = 0;
                    if (n > 0)
                    {
                        side = Most(1.0f, mo->size * in.hw);
                        const float ax = (mo->a + (n > 1 ? mo->spread * (2.0f * c / (n - 1) - 1) : 0.0f)) * pitch;
                        x0 = ax - side / 2, y0 = mo->v * in.hw + side / 2;
                        cp = ClipHalf(cp, -1, 0, -x0);
                        cp = cp.empty() ? cp : ClipHalf(cp, 1, 0, x0 + side);
                        cp = cp.empty() ? cp : ClipHalf(cp, 0, 1, y0);
                        cp = cp.empty() ? cp : ClipHalf(cp, 0, -1, -(y0 - side));
                    }
                    else // (continuous along the row: one tile every pitchPx, from the row's start)
                        side = Most(2.0f, mo->pitchPx * s1080), x0 = -(i + 0.5f) * pitch, y0 = in.hw;
                    if (cp.empty())
                        continue;
                    // the lean and the circle's cut, then each point's UV from its place before the lean (the lean moves
                    // x by a function of y only, so it is undone exactly)
                    const Poly q = hubCut(shear(cp), i);
                    if (q.empty())
                        continue;
                    Poly uv(q.size());
                    for (size_t j = 0; j < q.size(); ++j)
                    {
                        const float d = q[j].y + in.bandOff - pivot, ux = q[j].x - r.lean * (r.leanAbs ? fabsf(d) : d);
                        uv[j] = {(ux - x0) / side, (y0 - q[j].y) / side};
                    }
                    Triangulate(q, tri);
                    for (int t : tri)
                    {
                        holo::Vtx v = vtx(q[t], thc, mc, a, 0);
                        v.u = uv[t].x, v.v = uv[t].y;
                        in.pic->push_back(v);
                    }
                }
            }
        }
    }
    // nothing under the screen's bottom row
    std::vector<holo::Vtx> tmp;
    holo::CutBelow(*in.dark, d0, in.edgeY, tmp), holo::CutBelow(*in.light, l0, in.edgeY, tmp), holo::CutBelow(*in.over, o0, in.edgeY, tmp);
    if (in.pic)
        holo::CutBelow(*in.pic, p0, in.edgeY, tmp);
}
// The motif entry a row takes for a tile (by its texture's name, case blind, a part of it; else the row's default; a
// row with none: one picture a cell, at half strength - a mod's picture still shows, never paints a cell over)
const archdress::Motif* MotifFor(const archdress::Row& r, const std::string& tex)
{
    static const archdress::Motif kNone = [] {
        archdress::Motif m;
        m.alpha = 0.5f;
        return m;
    }();
    std::string t = tex;
    for (char& c : t)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    const archdress::Motif* def = nullptr;
    for (const archdress::Motif& m : r.motifs)
    {
        if (m.tex.empty())
        {
            def = def ? def : &m;
            continue;
        }
        std::string k = m.tex;
        for (char& c : k)
            c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        if (t.find(k) != std::string::npos)
            return &m;
    }
    return def ? def : &kNone;
}
} // namespace

CellQuad BurstCell(const holo::Station* st, int per, int i, float o0, float o1, float grow, float turn, float flyOut, float flyAlong,
                   float floorY, float reachK)
{
    CellQuad f;
    if (!st || per < 2)
        return f;
    const holo::Station& a = st[i * per];
    const holo::Station& b = st[i * per + per - 1];
    const holo::Station& m = st[i * per + per / 2];
    const float oc = (o0 + o1) / 2, tx = (b.x + b.nx * oc) - (a.x + a.nx * oc), ty = (b.y + b.ny * oc) - (a.y + a.ny * oc);
    const float len = sqrtf(tx * tx + ty * ty);
    if (len <= 0.5f)
        return f;
    f.ha = 1.45f * grow * len / 2, f.hw = 1.45f * grow * fabsf(o1 - o0) / 2;
    const float ux = tx / len, uy = ty / len, sgn = -uy * m.nx + ux * m.ny >= 0 ? 1.0f : -1.0f, mnx = -uy * sgn, mny = ux * sgn;
    const float c2 = cosf(2 * turn), s2 = sinf(2 * turn);
    f.ax = ux * c2 + mnx * s2, f.ay = uy * c2 + mny * s2, f.bx = -ux * s2 + mnx * c2, f.by = -uy * s2 + mny * c2;
    f.cx = m.x + m.nx * oc + mnx * flyOut + ux * flyAlong, f.cy = m.y + m.ny * oc + mny * flyOut + uy * flyAlong;
    const float reachY = (f.ha + f.hw) * reachK;
    if (f.cy + reachY > floorY)
        f.cy = floorY - reachY;
    f.ok = true;
    return f;
}

float CellArc::Mid(float g) const { return re + so * (hw * g + out + step * (g - 1) * 2 * hw); }
void CellArc::At(float g, float a, float w, float& x, float& y) const
{
    const float r0 = std::max(1.0f, Mid(g)), th1 = th + a * ha * g / r0, rr = r0 + so * w * hw * g;
    x = cx + rr * sinf(th1), y = cy - rr * cosf(th1);
}
float BurstArcStep() { return std::max(0.0f, std::min(4.0f, kArcStep)); }
CellArc BurstArc(const holo::Station* st, int per, int i, float o0, float o1, float cx, float cy, float grow, float flyOut, float flyAlong,
                 float floorY, float gTop)
{
    CellArc c;
    if (!st || per < 2)
        return c;
    const holo::Station& a = st[i * per];
    const holo::Station& b = st[i * per + per - 1];
    const holo::Station& m = st[i * per + per / 2];
    const float oc = (o0 + o1) / 2, tx = (b.x + b.nx * oc) - (a.x + a.nx * oc), ty = (b.y + b.ny * oc) - (a.y + a.ny * oc);
    const float len = sqrtf(tx * tx + ty * ty);
    if (len <= 0.5f)
        return c;
    const float mx = m.x + m.nx * oc, my = m.y + m.ny * oc, rM = std::max(1.0f, hypotf(mx - cx, my - cy));
    c.cx = cx, c.cy = cy;
    c.re = hypotf(m.x + m.nx * o1 - cx, m.y + m.ny * o1 - cy), c.so = c.re >= rM ? 1.0f : -1.0f;
    const float wideK = std::max(0.5f, std::min(6.0f, kArcWide)), deepK = std::max(0.2f, std::min(2.0f, kArcDeep));
    c.ha = 1.45f * grow * len / 2 * wideK, c.hw = 1.45f * grow * fabsf(o1 - o0) / 2 * deepK;
    c.out = std::max(0.0f, std::min(8.0f, kArcThrow)) * fabsf(flyOut), c.step = BurstArcStep();
    c.th = atan2f(mx - cx, cy - my) + flyAlong / rM;
    // (the floor in the arc's own terms: moved round the circle toward the crown, 0.02 rad a step, until the largest
    // pass's lowest corner or middle is over the floor; one that cannot be is not drawn)
    auto lowY = [&](float thc) {
        const float r0 = std::max(1.0f, c.Mid(gTop)), A = c.ha * gTop / r0;
        float y = -1e9f;
        for (float u : {-1.0f, 0.0f, 1.0f})
            for (float w : {-1.0f, 1.0f})
                y = std::max(y, cy - (r0 + c.so * w * c.hw * gTop) * cosf(thc + u * A));
        return y;
    };
    for (int it = 0; it < 64 && lowY(c.th) > floorY; ++it)
    {
        if (fabsf(c.th) < 1e-4f || it == 63)
            return c;
        c.th = c.th > 0 ? std::max(0.0f, c.th - 0.02f) : std::min(0.0f, c.th + 0.02f);
    }
    c.ok = true;
    return c;
}

BreakTime BreakAt(float age, int motion)
{
    BreakTime t;
    const float len = std::max(0.2f, std::min(2.0f, kBrkLen));
    t.env = holofx::Env19l(age, len, kBrkHold, kBrkPow);
    t.flash = holofx::Flash19k(age, kFlashHz, motion);
    return t;
}

float ChargeRun(float from, float to)
{
    const float gain = to - from;
    return std::max(0.05f, std::min(2.0f, kChargeLen)) * std::max(0.4f, std::min(1.5f, (gain == gain ? gain : 0.0f) / 0.5f));
}
ChargeTime ChargeAt(float age, float run, float from, float to)
{
    ChargeTime c;
    const float x = std::max(0.0f, std::min(1.0f, age / std::max(0.05f, run)));
    c.front = from + (to - from) * (1 - (1 - x) * (1 - x));
    c.crackle = EnvCrackle(age, run), c.surge = EnvSurge(age, run), c.k = SurgeK(), c.settle = SurgeSettle();
    return c;
}
uint32_t ChargeBlue(const reticlelook::Look* look)
{
    const bool shLook = look && look->shield.ok;
    const holo::Look k;
    return RechargeBlue(shLook, shLook ? look->shield.tone : hud2kit::kShield, shLook ? Least(k.rimWhite, kToneRimWhite) : k.rimWhite);
}

float RimLine(float w) { return Most(1.5f, w); }
float RimLineSolved(float H) { return RimLine(kRimW * H); }

bool Solve(const Size& size, bool energyBand, Geometry& g, float movePrefer)
{
    g = Geometry();
    const holo::Look k;
    const float H = size.H, W = size.W, fit = size.fit;
    const Metrics* mt = size.text;
    g.W = W, g.H = H, g.fit = fit, g.energyBand = energyBand;
    if (!(H >= 100) || !(W >= 100) || !(fit > 0.05f) || fit > kFitMost) // (over 1: the arch finish making room, h2_arch12.h)
        return g.why = "screen or arch size out of range", false;
    const Across ac = AcrossAt(k, H, fit, energyBand);
    const float T18 = std::max(1.0f, std::min(2.0f, kThick)), hubR = kHubR * H;
    // the row's measures (the kit's; none: the solve's defaults)
    Crown& c = g.crown;
    c.base = H - kRowBase * H, c.labPx = std::max(kLabel * H, 14.0f), c.labCap = 0.66f * c.labPx, c.wordW = 5.5f * c.labPx;
    const bool measured = mt && mt->width && mt->ink;
    const float lp = c.labPx;
    float t = 0, b = 0;
    if (measured)
    {
        if (mt->ink(L"0123456789", 100, t, b))
            c.cap = (b - t) / 100;
        float slot = 0;
        for (wchar_t d = L'0'; d <= L'9'; ++d)
            slot = std::max(slot, mt->width(std::wstring(1, d), 100, 0));
        if (slot > 0)
            c.slotK = slot / 100;
        if (mt->ink(L"BOOST", lp, t, b))
            c.labCap = b - t;
        c.wordW = mt->width(L"BOOST", lp, 0.06f) + 0.22f * lp + mt->width(L"100%", lp, 0);
        if (H <= 800.5f) // (19c: room for "CRUISE 100%" beside the throttle number at 800 px high and under)
            c.wordW = std::max(c.wordW, mt->width(L"100%", lp, 0) + 0.22f * lp + mt->width(L"CRUISE", lp, 0.06f));
    }
    // round 16's speed size (the floor of the solve's)
    {
        const Path p0 = MakePath(W, H, fit, 0);
        const float low = p0.yc - p0.R + (ac.wS0 + ac.gap / 2 + ac.wH0) + kMeterIn * H + ac.wMeter, room = H - low;
        c.szOld = room > 0 ? std::min(0.025f * H, 0.8f * room) : 0.025f * H;
    }
    holofx::Crown18Row row;
    row.base = c.base, row.cap = c.cap, row.slotK = c.slotK, row.labCap = c.labCap, row.wordW = c.wordW, row.szOld = c.szOld;
    bool wantEnd = false;
    auto geo = [&](float T, float add) {
        const Path p = MakePath(W, H, fit, add);
        const float innT = ac.wS0 * T + ac.gap + ac.wH0 * T - (ac.gap / 2 + ac.wS0);
        holofx::Crown18Geo q;
        q.ycen = p.yc, q.crownY = p.yc - p.R - (ac.gap / 2 + ac.wS0) - ac.pad, q.rHullIn = p.R - innT;
        q.meterLowY = p.yc - p.R + innT + kMeterIn * H + ac.wMeter;
        if (wantEnd)
        {
            const float keep = hubR + std::max(3.0f, kHubKeep * H), hubY = std::min(q.crownY + hubR, c.base - c.cap * 0.030f * H - 0.006f * H - hubR);
            MeterEnd(p, H, ac, T, hubY, keep, energyBand, q.meterEndX, q.meterEndY);
        }
        return q;
    };
    holofx::Crown18 cr = holofx::SolveCrown(H, T18, -1.0f, true, hubR, row, geo);
    // (room19f under room19e 2, at 800 px high and under) the row moved right so "BOOST 100% | 100%" stands left of the speed:
    // the crown solve asked again with the moved row's test (the meter's end as built, at the cells' asked thickness)
    if (measured && H <= 800.5f && !energyBand)
    {
        c.moveAsked = true;
        holofx::Crown18Row mrow = row;
        const float w100 = mt->width(L"100%", lp, 0);
        mrow.moveRun = std::max(w100 + 0.22f * lp + 0.30f * lp + w100 + 0.22f * lp + mt->width(L"BOOST", lp, 0), w100 + 0.22f * lp + mt->width(L"CRUISE", lp, 0.06f));
        for (const wchar_t* s : {L"BOOST", L"CRUISE", L"100%", L"REV", L"KILL"})
            if (mt->ink(s, lp, t, b))
                mrow.runCap = std::max(mrow.runCap, b - t);
        const std::wstring unit = mt->unit.empty() ? std::wstring(L"m/s") : mt->unit;
        if (mt->ink(unit, lp, t, b))
            mrow.unitCap = b - t;
        mrow.unitW = mt->width(unit, lp, 0), mrow.keep = kMoveKeep * H + std::max(0.0f, kMoveInk), mrow.minT = T18, mrow.movePrefer = movePrefer;
        wantEnd = true;
        const holofx::Crown18 c2 = holofx::SolveCrown(H, T18, -1.0f, true, hubR, mrow, geo);
        wantEnd = false;
        if (c2.ok)
            cr = c2, c.rowShift = c2.mv.s;
        c.moveOk = c2.ok, c.need = c2.mv.need, c.roomR = c2.mv.roomR, c.clrD = c2.mv.clrD, c.clrU = c2.mv.clrU, c.clrW = c2.mv.clrW;
    }
    c.ok = cr.ok, c.T = cr.T, c.add = cr.add, c.sz = cr.sz, c.tries = cr.tries, c.gapHub = cr.gapHub, c.gapMeter = cr.gapMeter, c.spare = cr.spare;

    // the arch as solved
    const Path ap = MakePath(W, H, fit, c.add);
    g.cx = ap.cx, g.cy = ap.yc, g.R = ap.R, g.thEdge = ap.thEdge, g.len = ap.len, g.edgeY = H - 0.5f;
    const float Tn = c.T > 0.99f ? c.T : 1.0f, wS = ac.wS0 * Tn, wH = ac.wH0 * Tn, outS = ac.gap / 2 + ac.wS0;
    const float offS = outS - wS / 2, offH = outS - wS - ac.gap - wH / 2, offP = outS + ac.gap + ac.wP / 2;
    g.gap = ac.gap, g.pad = ac.pad, g.rimW = RimLineSolved(H);
    g.out = energyBand ? outS + ac.gap + ac.wP : outS, g.inn = wS + ac.gap + wH - outS;
    g.crownY = ap.yc - ap.R - g.out - g.pad;
    g.hubR = hubR, g.keep = hubR + std::max(3.0f, kHubKeep * H), g.hubX = W / 2;
    g.hubY = std::min(g.crownY + hubR, c.base - c.cap * c.sz - 0.006f * H - hubR);
    auto fill = [&](Band& bd, const holo::EdgeBand& e, float off, float w, int want) {
        bd.edge = e, bd.cells = e.segs, bd.want = want, bd.off = off, bd.width = w;
        const float D = e.cy - e.rowY;
        bd.cellPx = (1 - e.gap) * e.step * (e.rIn + e.rOut) / 2;
        bd.xIn = e.cx + sqrtf(std::max(0.0f, e.rIn * e.rIn - D * D)), bd.xOut = e.cx + sqrtf(std::max(0.0f, e.rOut * e.rOut - D * D));
        for (int side = 0; side < 2; ++side)
        {
            bd.st[side].resize(static_cast<size_t>(e.segs) * kPer);
            for (int i = 0; i < e.segs; ++i)
                for (int j = 0; j < kPer; ++j)
                    holo::EdgeAt(e, side ? 1 : -1, (i + e.gap / 2 + (1 - e.gap) * j / (kPer - 1)) / e.segs, bd.st[side][i * kPer + j]);
        }
    };
    holo::EdgeBand eS, eH, eP;
    if (!BandEdge(eS, ap, H, g.edgeY, offS, wS, kCellsShield, kCellGap, g.hubY, g.keep) ||
        !BandEdge(eH, ap, H, g.edgeY, offH, wH, kCellsHull, kCellGap, g.hubY, g.keep))
        return g.why = "a band fits no cell count from 3 up at this size", false;
    fill(g.shield, eS, offS, wS, kCellsShield), fill(g.hull, eH, offH, wH, kCellsHull);
    if (energyBand)
    {
        if (!BandEdge(eP, ap, H, g.edgeY, offP, ac.wP, eS.segs, 0.0f, g.hubY, g.keep))
            return g.why = "the energy band fits no cell count from 3 up at this size", false;
        fill(g.energy, eP, offP, ac.wP, eS.segs);
        const float body = 1 - 1.0f / eP.segs;
        for (int side = 0; side < 2; ++side)
        {
            g.run[side].resize(kRun);
            for (int j = 0; j < kRun; ++j)
            {
                const float d = j < kRun - 2 ? body * j / (kRun - 3) : j == kRun - 2 ? 1 - 0.5f / eP.segs : 1.0f;
                holo::EdgeAt(eP, side ? 1 : -1, d, g.run[side][j]);
            }
        }
    }
    g.fewer = g.shield.cells != g.shield.want || g.hull.cells != g.hull.want;
    // the inner meter: its own cells from the keep, half the hull band's, over meter_span of its span
    {
        const int nMdef = eH.segs / 2;
        g.meterN = nMdef, g.meterW = ac.wMeter, g.meterOff = -(g.inn + kMeterIn * H + ac.wMeter / 2);
        const float rM1 = ap.R - g.inn - kMeterIn * H, rM0 = rM1 - ac.wMeter;
        MeterSpan(eH, ap, rM0, rM1, g.hubY, g.keep, nMdef, g.meterA0, g.meterA1);
        for (int side = 0; side < 2; ++side)
        {
            g.meter[side].resize(static_cast<size_t>(nMdef) * kPer);
            for (int idx = 0; idx < nMdef * kPer; ++idx)
            {
                const int i = idx / kPer, j = idx % kPer;
                const float f = (i + eH.gap / 2 + (1 - eH.gap) * j / (kPer - 1)) / nMdef;
                holo::Station m2 = MeterAt(ap, side ? 1 : -1, g.meterA0, g.meterA1, f, g.meterOff);
                m2.d = f * nMdef / eH.segs;
                g.meter[side][idx] = m2;
            }
        }
        for (int j = 0; nMdef > 0 && j + 1 < kPer; ++j)
        {
            const holo::Station& p = g.meter[1][j];
            const holo::Station& q = g.meter[1][j + 1];
            g.meterPx += hypotf(q.x + q.nx * g.meterOff - p.x - p.nx * g.meterOff, q.y + q.ny * g.meterOff - p.y - p.ny * g.meterOff);
        }
        MeterEnd(ap, H, ac, Tn, g.hubY, g.keep, energyBand, g.meterEndX, g.meterEndY);
    }
    g.rimX = g.cx + HalfAt(ap, g.edgeY, g.out + g.pad);
    g.meterLow = ap.yc - ap.R + g.inn + kMeterIn * H + ac.wMeter;
    g.halfAtEdge = g.rimX - g.cx, g.rOuter = ap.R + g.out + g.pad;
    g.ok = true;
    return true;
}

float FitPanels(float W, float H, const float* rects, int nPanel, bool energyBand)
{
    if (!(H >= 100) || !rects || nPanel <= 0)
        return 1.0f;
    const holo::Look k;
    auto clearOf = [&](float f) {
        const Path p = MakePath(W, H, f, 0);
        const float o = OuterOf(AcrossAt(k, H, f, energyBand), energyBand), r0 = p.R + o, half = HalfAt(p, H, o);
        float least = 1e9f;
        for (int i = 0; i < nPanel && i < 2; ++i)
        {
            const float* q = rects + 4 * i;
            const float qx = std::max(q[0], std::min(p.cx, q[2])), qy = std::max(q[1], std::min(p.yc, q[3]));
            const float dc = hypotf(qx - p.cx, qy - p.yc);
            float d = 1e9f;
            if (dc > 1e-3f && p.yc - r0 * (p.yc - qy) / dc <= H)
                d = std::max(0.0f, dc - r0);
            for (const float ex : {p.cx - half, p.cx + half})
            {
                const float dx = std::max(std::max(q[0] - ex, ex - q[2]), 0.0f), dy = std::max(std::max(q[1] - H, H - q[3]), 0.0f);
                d = std::min(d, hypotf(dx, dy));
            }
            least = std::min(least, d);
        }
        return least;
    };
    const float keep = kPanelKeep * H;
    if (clearOf(1.0f) >= keep)
        return 1.0f;
    float lo = kFitLeast, hi = 1;
    for (int it = 0; it < 14; ++it)
    {
        const float mid = (lo + hi) / 2;
        (clearOf(mid) >= keep ? lo : hi) = mid;
    }
    return lo;
}

float FitBetweenPanels(float W, float H, float freeHalf, bool energyBand)
{
    if (!(H >= 100) || !(freeHalf > 0))
        return 1.0f;
    const holo::Look k;
    float fit = 1;
    for (int pass = 0; pass < 3; ++pass)
    {
        const Path p = MakePath(W, H, fit, 0);
        const float room = freeHalf - kPanelKeep * H, half = HalfAt(p, H, OuterOf(AcrossAt(k, H, fit, energyBand), energyBand));
        fit = std::max(kFitLeast, std::min(1.0f, fit * room / std::max(1.0f, half)));
    }
    return fit;
}

namespace
{
// ---- one frame's drawing as a function of what it reads: Build's step (the values, their events, the state's clocks)
// ends in an EmitIn, and Emit draws from it alone - it cannot read the model, the state, the settings or the clock - so two
// frames whose EmitIn match draw the same lists (lane archmesh: Out::reuse keeps the last frame's then, KeyOf below).
struct OutlineView // (holofx::Outline17's reads this frame)
{
    int light;
    float width, alarmA, bloomP, rS, restore;
    int Light() const { return light; }
    float Width() const { return width; }
    float AlarmA() const { return alarmA; }
    float BloomP() const { return bloomP; }
    float Restore() const { return restore; }
};
struct ModelView // (the model's members the drawing reads)
{
    bool kill, burner, reverse;
    int cruise;
    float boost, charge, speed;
};
struct BlinkView
{
    float backAge, level, on;
    bool beat;
};
struct StateView // (the state's members the drawing reads, after the step)
{
    BlinkView blink;
    float flashH;
    holo::Appear appear;
    Burst burstS[kBursts], burstH[kBursts];
    float chargeTo, chargeRun;
    int chargeSeed;
    float downA, numS, numH, wordA;
    uint32_t wordRgb;
};
// Plain bytes, zeroed before they are filled (EmitIn's constructor; each member set one by one, never a whole struct copied
// in with its padding): KeyOf compares them as bytes.
struct EmitPod
{
    double now;
    int motion, numbers;
    bool pictures, hasShield, down, cruising, blinkRim, charging;
    float A, vis, shF, huF, pwF, ghS, ghH, ghP, thr;
    uint32_t shTone, huTone;
    float brkAge, dropAge, chAge, surgeE, frontV, liftS, toneFire, dressFire, breathD, rimHeat;
    BreakTime bt;
    ChargeTime ct;
    OutlineView O;
    ModelView m;
    StateView st;
    // what the pointers below stand for (Emit never reads these): the look's key (a look is resolved from it), the
    // geometry's solve (Solve is a function of its size, energy band and move), the text measures' identity and one measure
    reticlemodel::Key key;
    float geoW, geoH, geoFit, geoMove;
    bool geoEnergy, geoOk;
    const void* look;
    const void* text;
    float textProbe;
};
struct EmitIn
{
    EmitPod p;
    const Geometry* g = nullptr;
    const reticlelook::Look* look = nullptr;
    const archdress::Dress* dress = nullptr;
    const Metrics* text = nullptr;
    std::wstring wordLabel, wordValue;
    EmitIn() { memset(&p, 0, sizeof p); }
};
void CopyAppear(holo::Appear& d, const holo::Appear& s) { d.vis = s.vis, d.rising = s.rising, d.want = s.want, d.age = s.age, d.keepLo = s.keepLo, d.keepHi = s.keepHi; }
void CopyBurst(Burst& d, const Burst& s) { d.at = s.at, d.amp = s.amp, d.secs = s.secs, d.from = s.from, d.sweep = s.sweep, d.seed = s.seed, d.brk = s.brk; }
// The kept list's key (Out::reuse): EmitIn's bytes with what this frame's drawing cannot read set to one value, so a frame
// that differs only there keeps the last list. Each rule is what Emit reads, by its own conditions (any change it does not
// cover makes the list anew, never a wrong one; tests\unit\reticle_reuse_test.cpp
// holds kept lists to fresh ones byte for byte):
//   the speed: the texts alone (made again each frame); the clock: only a live burst reads it (DrawBursts) - the scanlines'
//   drift and sweep and the bands' flow are off (holo::Look sweepGain / flowGain 0, scanScroll 0), the tear's hit age
//   fixed; the bursts: none live, none drawn; the appear's age: past its one flicker (holo::Appear::Segment) it reads as
//   any later one; the blink: its back age and level only while the rim blinks, its beat only with the shield down; the
//   outline: its widths and alphas only for the light drawn (none under motion 2); the down edge's light, the charge's
//   clock and values, the break's and the fall's ages only inside their windows; the fuel and the cruise charge only
//   while the meter shows them; the weapon energy only with its band; the state word only while it shows.
// False: never kept (a dress: its breath and its file are not in the bytes).
bool KeyOf(const EmitIn& in, std::vector<unsigned char>& key)
{
    key.clear();
    if (in.dress)
        return false;
    EmitPod q;
    memcpy(&q, &in.p, sizeof q);
    q.m.speed = 0;
    bool live = false;
    for (int i = 0; i < kBursts; ++i)
        live = live || q.st.burstS[i].Live(q.now) || q.st.burstH[i].Live(q.now);
    if (!live)
        memset(q.st.burstS, 0, sizeof q.st.burstS), memset(q.st.burstH, 0, sizeof q.st.burstH), q.now = 0;
    if (q.st.appear.age >= 2 * holo::kFlickerHalf)
        q.st.appear.age = 99;
    if (!q.blinkRim || q.down)
        q.st.blink.backAge = 0;
    if (!q.blinkRim)
        q.st.blink.level = 0;
    if (!(q.hasShield && q.down))
        q.st.blink.beat = false, q.st.blink.on = 0, q.st.downA = 0;
    if (q.motion == 2)
        q.O.light = 0;
    if (q.O.light != 1)
        q.O.width = q.O.alarmA = q.O.bloomP = 0;
    if (q.O.light != 2)
        q.O.rS = q.O.restore = 0;
    if (!q.charging)
        q.chAge = 0, q.st.chargeTo = q.st.chargeRun = 0, q.st.chargeSeed = 0;
    if (!(q.brkAge >= 0 && q.brkAge < 2.0f / 60))
        q.brkAge = 99;
    if (!(q.dropAge >= 0 && q.dropAge < std::max(0.2f, std::min(2.0f, kBrkLen))))
        q.dropAge = 99;
    if (!q.m.burner)
        q.m.boost = 0;
    if (q.m.burner || q.m.cruise != 1)
        q.m.charge = 0;
    if (!q.geoEnergy)
        q.pwF = q.ghP = 0;
    const bool word = q.st.wordA > 0.004f;
    if (!word)
        q.st.wordA = 0, q.st.wordRgb = 0;
    // the meter's cells, not the values they come from (Emit reads the fuel and the cruise charge only as its top cells, the
    // throttle as its cells and, with the state word's value shown, as the throttle number's width: the hairline's place)
    if (in.g && in.g->meterN > 0)
    {
        const int nM = in.g->meterN;
        const float topFill = q.m.burner ? (q.m.boost >= 0 ? holo::Clamp01(q.m.boost) : 1.0f) : q.m.cruise == 1 ? holo::Clamp01(q.m.charge) : q.cruising ? 1.0f : 0.0f;
        int nTop = 0;
        while (topFill > 0 && nTop < nM && (nTop + 0.5f) / nM <= topFill) // (Emit's own count)
            ++nTop;
        q.m.boost = static_cast<float>(nTop), q.m.charge = 0;
        if (!(word && !in.wordValue.empty()))
        {
            int nThr = 0;
            while (!q.cruising && nThr < nM && (nThr + 0.5f) / nM <= q.thr)
                ++nThr;
            q.thr = static_cast<float>(nThr);
        }
    }
    q.textProbe = in.text && in.text->width ? in.text->width(L"0123456789%", 100, 0) : 0.0f;
    const unsigned char* b = reinterpret_cast<const unsigned char*>(&q);
    key.assign(b, b + sizeof q);
    auto add = [&](const std::wstring& s) {
        const unsigned char* c = reinterpret_cast<const unsigned char*>(s.c_str());
        key.insert(key.end(), c, c + (s.size() + 1) * sizeof(wchar_t));
    };
    if (word) // (the value's words are text alone, made again each frame: whether it has one moves the drawing)
        add(in.wordLabel), add(std::wstring(in.wordValue.empty() ? L"" : L"value"));
    if (in.text)
        add(in.text->unit);
    return true;
}
void Emit(const EmitIn& in, Out& out);
void Plate(const EmitIn& in, Out& out, bool geo);
void Row(const EmitIn& in, Out& out, bool geo);
float RimHoldS(float k) { return Most(0.0f, kRimHotWeakS + (kRimHotStrongS - kRimHotWeakS) * holo::Clamp01(k)); }
float RimCoolS(float k) { return Most(0.05f, kRimCoolWeakS + (kRimCoolStrongS - kRimCoolWeakS) * holo::Clamp01(k)); }
} // namespace

float RimStrength(float share)
{
    return holo::Clamp01((holofx::HitStrength(share) - 0.45f) / 0.55f); // (HitStrength's own range, 0.45 .. 1)
}
float RimHeatAt(float since, float strength)
{
    if (!(since >= 0))
        return since < 0 ? 1.0f : 0.0f; // (a NaN: calm)
    const float age = since - RimHoldS(strength);
    const float x = age <= 0 ? 0.0f : holo::Clamp01(age / RimCoolS(strength));
    return (1 - x) * (1 - x);
}
void RimHit(State& st, double now, float share)
{
    if (!(share > 0))
        return;
    const float since = static_cast<float>(now - std::max(st.hitS, st.hitH));
    const bool warm = since >= 0 && since < RimHoldS(st.rimK) + RimCoolS(st.rimK);
    st.rimLoss = (warm ? st.rimLoss * expf(-since / Most(0.05f, kRimLossS)) : 0.0f) + share;
    st.rimK = RimStrength(st.rimLoss); // (the recent loss only: a long fight's chip damage cools as chip damage)
}

void Settle(State& st, const reticlemodel::Model& m, const Settings& set, const Clock& clock)
{
    Geometry keep = std::move(st.geo);
    const bool kept = st.geoSet;
    const float move = st.movePrefer, solvedWith = st.geoMove;
    st = State();
    st.geo = std::move(keep), st.geoSet = kept, st.movePrefer = move, st.geoMove = solvedWith;
    st.flying = m.flying, st.last = clock.now;
    st.appear.vis = m.flying ? 1.0f : 0.0f, st.appear.want = m.flying, st.appear.rising = false, st.appear.age = 99;
    const bool hasShield = m.shield >= 0, down = hasShield && (!m.shieldUp || m.shield <= 0.001f);
    const float shF = hasShield && !down ? holo::Clamp01(m.shield) : 0.0f, huF = holo::Clamp01(m.hull);
    st.ghostS.v = shF, st.ghostH.v = huF, st.ghostP.v = m.power >= 0 ? holo::Clamp01(m.power) : 0.0f;
    st.numS = NumberWant(set.numbers, down || (hasShield && m.shield < hud2bars::kOnAt), false);
    st.numH = NumberWant(set.numbers, m.hull >= 0 && m.hull < hud2bars::kOnAt, false);
    st.prevShield = m.shield, st.prevHull = m.hull, st.prevDown = down;
    st.blink.down = down, st.blink.level = down ? 0.6f : 1.0f;
    const bool state = m.kill || m.reverse || m.burner || m.cruise == 2;
    st.wordA = state ? 1.0f : 0.0f;
}

void Build(const reticlemodel::Model& m, const reticlelook::Look* look, const Size& size, const Settings& set, const Clock& clock,
           float fade, State& st, Out& out)
{
    const bool reuse = out.reuse;
    const uint32_t version = out.version; // (carried through every frame, reuse or not: this Out never gives a number twice)
    Out prev;                             // (Out::reuse: the last frame's, its key and lists)
    if (reuse)
        prev = std::move(out);
    out = Out();
    out.reuse = reuse, out.version = version;
    if (!m.flying)
    {
        if (st.flying || st.last >= 0)
        {
            Geometry keep = std::move(st.geo);
            const bool kept = st.geoSet;
            const float move = st.movePrefer, solvedWith = st.geoMove;
            st = State();
            st.geo = std::move(keep), st.geoSet = kept, st.movePrefer = move, st.geoMove = solvedWith;
        }
        return;
    }
    if (m.hull < 0 || !(size.H >= 100))
        return;
    const double now = clock.now;
    const float dt = st.last >= 0 ? static_cast<float>(std::max(0.0, std::min(0.1, now - st.last))) : 0.0f;
    st.last = now, st.flying = true;
    if (Owed(st)) // (a geometry read from a record: solved again at its own key with its own move, then held as below)
    {
        Size again = size;
        again.W = st.geo.W, again.H = st.geo.H, again.fit = st.geo.fit;
        Solve(again, st.geo.energyBand, st.geo, st.geoMove);
    }
    if (!st.geoSet || st.geo.W != size.W || st.geo.H != size.H || st.geo.fit != size.fit || st.geo.energyBand != set.energyBand)
    {
        if (st.geoSet && (st.geo.W != size.W || st.geo.H != size.H))
            st.movePrefer = 0; // (the move is held per screen)
        st.geoMove = st.movePrefer;
        Solve(size, set.energyBand, st.geo, st.movePrefer), st.geoSet = true;
        if (st.geo.crown.rowShift > 0)
            st.movePrefer = st.geo.crown.rowShift;
    }
    const Geometry& g = st.geo;
    const int motion = set.motion;
    holo::Look k;
    k.sweepGain = 0, k.flowGain = 0; // (at rest: no sweep and no flow along the bands)

    // ---- the values and their events
    const bool hasShield = m.shield >= 0, down = hasShield && (!m.shieldUp || m.shield <= 0.001f);
    const float shF = hasShield && !down ? holo::Clamp01(m.shield) : 0.0f, huF = holo::Clamp01(m.hull);
    const float pwF = m.power >= 0 ? holo::Clamp01(m.power) : 0.0f;
    const float dS = hasShield && st.prevShield >= 0 ? st.prevShield - m.shield : 0.0f, dH = st.prevHull >= 0 ? st.prevHull - m.hull : 0.0f;
    const bool known = st.prevShield >= 0 && hasShield, fell = known && down && !st.prevDown;
    const float on = hud2bars::kOnAt;
    const uint32_t shTone = look && look->shield.ok ? look->shield.tone : hud2kit::kShield;
    const uint32_t huTone = look && look->hull.ok ? look->hull.tone : hud2kit::kHull;
    // the one hit curve (hit19h 1): the shield's share plus the hull's
    const float hit19 = holofx::HitStrength(holofx::HitShare(dS > 0.002f ? dS : 0.0f, dH > 0.002f ? dH : 0.0f));
    st.flashS = std::max(0.0f, st.flashS - dt / kHitSwellS), st.flashH = std::max(0.0f, st.flashH - dt / kHitSwellS);
    // the rim's strength, from this frame's loss under the same step as the hit clocks (read before they move)
    RimHit(st, now, holofx::HitShare(dS > kLossStep ? dS : 0.0f, dH > kLossStep ? dH : 0.0f));
    if (dS > kLossStep)
        st.hitS = now, ++st.seed, st.flashS = std::max(st.flashS, hit19);
    if (dH > kLossStep)
        st.hitH = now, st.flashH = std::max(st.flashH, hit19);
    // the bursts: each loss its own (its strength by the share lost, at most fl_burst_cap); none under HUD motion
    if (motion == 0 && dS > 0.002f)
        Fire(st.burstS, now, st.seed * 31 + 101, BurstAmp(std::min(dS, kBurstCap)), std::min(1.0f, (down ? 0.0f : m.shield) + dS));
    if (motion == 0 && dH > 0.002f)
        Fire(st.burstH, now, st.seed * 31 + 103, BurstAmp(std::min(dH, kBurstCap)), std::min(1.0f, m.hull + dH));
    // the break (the shield's own fall): its frame, its seed, the row's two waves; every burst live on the band then takes
    // the shared fade, its time stretched to outlive the break's length
    if (fell)
    {
        st.brkAt = st.dropAt = now;
        if (motion == 0)
        {
            const float len = std::max(0.2f, std::min(2.0f, kBrkLen)), amp = std::max(0.3f, std::min(4.0f, kWaveAmp)), sweep = std::max(0.0f, std::min(0.5f, kWaveSweep));
            for (int w = 0; w < 2; ++w)
            {
                Burst& b = Fire(st.burstS, now, st.seed * 31 + (w ? 983 : 977), w ? 0.75f * amp : amp, 1.0f);
                b.secs = len + 0.1f, b.at = now + (w ? kWaveLate : 0.0f), b.sweep = sweep;
            }
            st.marked = st.finalOwn = 0;
            for (Burst& b : st.burstS)
                if (b.Live(now) || b.at > now)
                {
                    b.brk = true, b.secs = std::max(b.secs, static_cast<float>(now - b.at) + len + 0.1f), ++st.marked;
                    if (b.at == now && b.seed == st.seed * 31 + 101)
                        ++st.finalOwn;
                }
        }
    }
    if (dH > kLossStep)
        ++st.seed;
    // the flash language (fl_lang 1): BREAK and hits fire the outline's alarm, restores its ice
    holofx::Outline17& O = st.outline;
    O.fade = motion == 1, O.c2 = true;
    O.Step(dt), st.hullHeat.Step(dt);
    if (st.prevShield >= 0 || st.prevHull >= 0)
    {
        float S = -1;
        bool brk = false;
        if (fell)
            S = 1, brk = true;
        else if (dS > 0.002f && !down)
            S = st.prevShield >= on && m.shield < on ? 1.0f : hit19;
        if (dH > 0.002f)
        {
            const bool under = st.prevHull >= on && m.hull < on;
            S = std::max(S, under ? 1.0f : hit19);
            st.hullAt = now, st.hullHeat.Alarm();
        }
        if (S > 0)
            O.Alarm(S, brk);
        float R = -1;
        if (known && st.prevDown && !down)
            R = 1;
        else if (known && !down && dS <= -0.01f)
            R = 0.6f;
        else if (known && !down && m.shield >= 0.999f && st.prevShield < 0.999f)
            R = 0.6f;
        if (dH < -0.002f)
            R = std::max(R, st.prevHull < on ? 1.0f : 0.6f);
        if (R > 0)
            O.RestoreEvent(R);
    }
    const bool hullQuiet = st.hullHeat.heat < 0.15f && now - st.hullAt > 0.375;
    if (dH > 0.002f)
        st.downEdge.beatSec = 0;
    st.downA = st.downEdge.Step(dt, down, hullQuiet, 1, motion != 0);
    st.blink.Step(dt, hasShield && down, dH > 0.002f, hullQuiet, motion != 0);
    const bool blinkRim = hasShield && (down || st.blink.backAge < holofx::kBackSpread19h + holofx::kBackEdge19h);
    // a shield battery's supercharge (19o / 19p): fired by the frame's use (reticle_rules.h pairs the shield's rise with the
    // fall in the batteries aboard; none, or a count unknown: nothing - fails closed). Its rise's frame is latched here
    // (the shield down before it: the band showed none of the offline points, so it fills from 0); a further rise of 1 %
    // or more within 0.6 s moves its end (the prototype's charge over more than one frame); on a down shield its clock
    // waits for the shield up, 2 s at most. None under HUD motion.
    {
        const bool rose = known && m.shield - st.prevShield >= kChargeRise - 1e-5f;
        if (rose && (now - st.riseAt > kChargePair + 1e-6 || st.chargeAt >= st.riseAt))
            st.riseAt = now, st.riseDown = st.prevDown;
        const reticlemodel::Use* use = nullptr;
        for (int i = 0; i < m.nUses && i < 2 && !use; ++i)
            if (m.uses[i].kind == 0 && m.uses[i].from == m.uses[i].from && m.uses[i].to == m.uses[i].to)
                use = &m.uses[i];
        const bool young = now - st.chargeAt < kChargePair && st.chargeTo > st.chargeFrom;
        if (use && hasShield && motion == 0 && young) // (a second use in a running one's first 0.6 s: the same supercharge, its end moved)
            st.chargeTo = std::max(st.chargeTo, holo::Clamp01(use->to));
        else if (use && hasShield && motion == 0 && holo::Clamp01(use->to) > holo::Clamp01(use->from))
        {
            const bool wasDown = st.riseDown && now - st.riseAt <= kChargePair + 1e-6;
            st.chargeDown = wasDown, st.chargeWait = 0, st.chargeAt = now, ++st.chargeSeed;
            st.chargeFrom = wasDown ? 0.0f : holo::Clamp01(use->from), st.chargeTo = holo::Clamp01(use->to);
            st.chargeRun = ChargeRun(st.chargeFrom, st.chargeTo);
        }
        else if (rose && young)
            st.chargeTo = std::max(st.chargeTo, holo::Clamp01(m.shield));
        if (st.chargeDown && down && now - st.chargeAt < 0.25 && st.chargeWait < 2.0f)
            st.chargeWait += dt, st.chargeAt = now;
    }
    st.prevShield = m.shield, st.prevHull = m.hull, st.prevDown = down;
    const float ghS = st.ghostS.Step(k, dt, shF, motion), ghH = st.ghostH.Step(k, dt, huF, motion), ghP = st.ghostP.Step(k, dt, pwF, motion);
    st.appear.Step(dt, true, kAppearIn, kAppearOut, motion);
    const float wantS = hasShield ? NumberWant(set.numbers, down || m.shield < on, now - st.hitS < hud2bars::kHitHold) : 0.0f;
    const float wantH = NumberWant(set.numbers, m.hull < on, now - st.hitH < hud2bars::kHitHold);
    st.numS = motion == 2 ? wantS : Ease(st.numS, wantS, dt, kNumIn, kNumOut);
    st.numH = motion == 2 ? wantH : Ease(st.numH, wantH, dt, kNumIn, kNumOut);
    // the row's state word (in and out over 0.15 s, its last words kept while it fades)
    const bool cruising = m.cruise == 2, stateWord = m.kill || m.reverse || m.burner || cruising;
    if (stateWord)
    {
        st.wordLabel = m.kill ? L"KILL" : m.burner ? L"BOOST" : cruising ? L"CRUISE" : L"REV";
        st.wordValue = m.burner && m.boost >= 0 ? Percent(m.boost) + L"%" : L"";
        st.wordRgb = m.burner ? 0xE1C838u : cruising ? holo::Mix(hud2kit::kCyan, 0xFFFFFF, 0.22f) : hud2kit::kAmber;
    }
    st.wordA = motion == 2 ? (stateWord ? 1.0f : 0.0f) : Ease(st.wordA, stateWord ? 1.0f : 0.0f, dt, kWordIn, kWordIn);
    const float brkAge = static_cast<float>(now - st.brkAt), dropAge = static_cast<float>(now - st.dropAt);
    const BreakTime bt = BreakAt(brkAge, motion);
    out.brkAge = std::min(99.0f, brkAge), out.env = bt.env, out.flash = bt.flash;
    // the supercharge now: its front holds the band's fill back while it runs, the surge takes the whole meter (the shield
    // up, no HUD motion)
    const float chAge = static_cast<float>(now - st.chargeAt);
    const bool charging = motion == 0 && hasShield && !down && st.chargeTo > st.chargeFrom && chAge >= 0 && chAge < st.chargeRun + SurgeSettle();
    const ChargeTime ct = charging ? ChargeAt(chAge, st.chargeRun, st.chargeFrom, st.chargeTo) : ChargeTime();
    const float surgeE = charging ? ct.surge * ct.k : 0.0f, frontV = charging && chAge < st.chargeRun ? ct.front : 2.0f;
    out.chargeAge = std::min(99.0f, chAge), out.chargeRun = st.chargeRun, out.chargeFrom = st.chargeFrom, out.chargeTo = st.chargeTo;
    out.chargeDown = st.chargeDown, out.chargeFront = charging && chAge < st.chargeRun ? ct.front : -1.0f, out.surge = surgeE;
    const float A = holo::Clamp01(fade), vis = st.appear.vis;
    if (!g.ok || A * vis <= 0.004f)
        return;
    out.drawn = true;
    // ---- what the drawing reads (EmitIn above): the values, the state after the step, the clock's effects
    EmitIn in;
    EmitPod& p = in.p;
    p.now = now, p.motion = motion, p.numbers = set.numbers, p.pictures = set.pictures;
    p.hasShield = hasShield, p.down = down, p.cruising = cruising, p.blinkRim = blinkRim, p.charging = charging;
    p.A = A, p.vis = vis, p.shF = shF, p.huF = huF, p.pwF = pwF, p.ghS = ghS, p.ghH = ghH, p.ghP = ghP;
    p.thr = m.kill ? 0.0f : m.burner ? 1.0f : holo::Clamp01(fabsf(m.throttle));
    p.shTone = shTone, p.huTone = huTone;
    p.brkAge = brkAge, p.dropAge = dropAge, p.chAge = chAge, p.surgeE = surgeE, p.frontV = frontV;
    p.liftS = Most(0.0f, 1 - static_cast<float>(now - st.hitS) / Most(0.05f, kGrainLiftS));
    p.toneFire = holo::Clamp01((kToneBandHoldS + kToneBandFadeS - static_cast<float>(now - st.hitS)) / Most(0.05f, kToneBandFadeS));
    // the rim under fire (the maintainer, OW 4 Dec 19:16: "A slow transition from hot to calm once we stopped taking hits"):
    // hot from a hit on either band for a hold, then back to calm over a cool, easing out (quick at first, slow at the
    // end); a hit during it is hot again at once. The hit flash over it is arch.hit's, unchanged.
    // Both times scale with the hits' strength (OW 4 Dec 19:37: faster after weak hits, slower after strong): RimHeatAt.
    p.rimHeat = RimHeatAt(static_cast<float>(now - std::max(st.hitS, st.hitH)), st.rimK);
    if (const archdress::Dress* dz = set.dress)
    {
        p.dressFire = holo::Clamp01((dz->hold.holdS + dz->hold.fadeS - static_cast<float>(now - st.hitS)) / Most(0.05f, dz->hold.fadeS));
        p.breathD = dz->breathAmp > 0 && motion == 0 ? 1 + dz->breathAmp * sinf(static_cast<float>(fmod(now / Most(0.2f, dz->breathS), 1.0)) * 2 * kPi) : 1.0f;
    }
    else
        p.breathD = 1;
    p.bt.env = bt.env, p.bt.flash = bt.flash;
    p.ct.front = ct.front, p.ct.crackle = ct.crackle, p.ct.surge = ct.surge, p.ct.k = ct.k, p.ct.settle = ct.settle;
    p.O.light = O.Light(), p.O.width = O.Width(), p.O.alarmA = O.AlarmA(), p.O.bloomP = O.BloomP(), p.O.rS = O.rS, p.O.restore = O.Restore();
    p.m.kill = m.kill, p.m.burner = m.burner, p.m.reverse = m.reverse, p.m.cruise = m.cruise, p.m.boost = m.boost, p.m.charge = m.charge, p.m.speed = m.speed;
    p.st.blink.backAge = st.blink.backAge, p.st.blink.level = st.blink.level, p.st.blink.on = st.blink.on, p.st.blink.beat = st.blink.beat;
    p.st.flashH = st.flashH;
    CopyAppear(p.st.appear, st.appear);
    for (int i = 0; i < kBursts; ++i)
        CopyBurst(p.st.burstS[i], st.burstS[i]), CopyBurst(p.st.burstH[i], st.burstH[i]);
    p.st.chargeTo = st.chargeTo, p.st.chargeRun = st.chargeRun, p.st.chargeSeed = st.chargeSeed;
    p.st.downA = st.downA, p.st.numS = st.numS, p.st.numH = st.numH, p.st.wordA = st.wordA, p.st.wordRgb = st.wordRgb;
    p.key = m.key, p.geoW = g.W, p.geoH = g.H, p.geoFit = g.fit, p.geoMove = st.geoMove, p.geoEnergy = g.energyBand, p.geoOk = g.ok;
    p.look = look, p.text = size.text;
    in.g = &g, in.look = look, in.dress = set.dress, in.text = size.text, in.wordLabel = st.wordLabel, in.wordValue = st.wordValue;
    std::vector<unsigned char> key;
    if (reuse && KeyOf(in, key) && prev.drawn && prev.key == key)
    {
        // the last frame's lists, cuts and drawing readbacks; this frame's step readbacks; the texts made again
        Out keep = std::move(prev);
        keep.brkAge = out.brkAge, keep.env = out.env, keep.flash = out.flash, keep.chargeAge = out.chargeAge, keep.chargeRun = out.chargeRun;
        keep.chargeFrom = out.chargeFrom, keep.chargeTo = out.chargeTo, keep.chargeDown = out.chargeDown, keep.chargeFront = out.chargeFront;
        keep.surge = out.surge, keep.drawn = true, keep.reuse = true, keep.kept = true;
        keep.list.texts.clear();
        keep.speedY = keep.speedSize = keep.wordX = keep.wordSize = keep.markX0 = keep.markX1 = 0;
        for (float& v : keep.plate)
            v = 0;
        out = std::move(keep);
        Plate(in, out, false), Row(in, out, false);
        return;
    }
    if (reuse) // (the last frame's lists' room taken for this frame's: made anew without growing from nothing)
    {
        std::vector<holo::Vtx>* mine[3] = {&out.list.dark, &out.list.light, &out.list.over};
        std::vector<holo::Vtx>* last[3] = {&prev.list.dark, &prev.list.light, &prev.list.over};
        for (int i = 0; i < 3; ++i)
            if (mine[i]->empty())
                last[i]->clear(), mine[i]->swap(*last[i]);
    }
    Emit(in, out);
    if (reuse)
        out.key = std::move(key), ++out.version;
}

namespace
{
void Emit(const EmitIn& fin, Out& out)
{
    const EmitPod& P = fin.p;
    const double now = P.now;
    const int motion = P.motion;
    const Geometry& g = *fin.g;
    const reticlelook::Look* look = fin.look;
    const struct
    {
        int numbers;
        bool pictures;
        const archdress::Dress* dress;
    } set{P.numbers, P.pictures, fin.dress};
    const bool hasShield = P.hasShield, down = P.down, cruising = P.cruising, blinkRim = P.blinkRim, charging = P.charging;
    const float A = P.A, vis = P.vis, shF = P.shF, huF = P.huF, pwF = P.pwF, ghS = P.ghS, ghH = P.ghH, ghP = P.ghP;
    const uint32_t shTone = P.shTone, huTone = P.huTone;
    const float brkAge = P.brkAge, dropAge = P.dropAge, chAge = P.chAge, surgeE = P.surgeE, frontV = P.frontV;
    const BreakTime& bt = P.bt;
    const ChargeTime& ct = P.ct;
    const OutlineView& O = P.O;
    const ModelView& m = P.m;
    const StateView& st = P.st;
    holo::Look k;
    k.sweepGain = 0, k.flowGain = 0; // (at rest: no sweep and no flow along the bands)
    const float H = g.H;
    Path ap;
    ap.cx = g.cx, ap.yc = g.cy, ap.R = g.R, ap.thEdge = g.thEdge, ap.len = g.len;
    const Band& eS = g.shield;
    const Band& eH = g.hull;

    holo::Sink s;
    s.dark = &out.list.dark, s.light = &out.list.light, s.floorY = g.edgeY;
    holo::Shimmer(s, k, H, g.cy - g.R - g.out, H, now, 99.0f, kSeedShield + 2, motion);
    s.scanScroll = 0;
    holo::Sink sOver = s;
    sOver.dark = sOver.light = &out.list.over;
    std::vector<holo::Vtx> bloom; // (the outline's bloom: added light, after the bands)
    holo::Sink sBloom = s;
    sBloom.dark = sBloom.light = &bloom;

    // ---- the glass and its rim, with the flash language's stroke over the rim line
    PartFrom(out.list, "glass");
    {
        const float o = g.out + g.pad, lw0 = g.rimW, glassA = kGlassAlpha * vis * A;
        const bool failedRim = blinkRim && down;
        const uint32_t rimCalm = set.dress && set.dress->glassRim ? set.dress->glassRim : kRimRgb;
        const uint32_t rimRgb = failedRim ? holofx::kAlarm17 : P.rimHeat > 0 ? holo::Mix(rimCalm, holofx::kAlarm17, P.rimHeat) : rimCalm;
        const float back19 = blinkRim && !down ? st.blink.backAge : -1.0f, lv = st.blink.level;
        const float rimB = failedRim ? lv : 1.0f;
        auto blue = [&](float u) { return back19 >= 0 ? holofx::BackBlue19h(back19, u, motion) : 1.0f; };
        auto rimGain = [&](float u) { return (back19 >= 0 ? lv + (1 - lv) * blue(u) : rimB) * vis * A; };
        auto rimCol = [&](float u) {
            if (back19 < 0)
                return rimRgb;
            return holo::Mix(holo::Mix(holofx::kAlarm17, rimRgb, blue(u)), holofx::kIce17, 0.9f * holofx::BackFront19h(back19, u, motion));
        };
        // the stroke (C2: solid while drawn; the keyline as solid as it, 2 px / 0.0025 H outside, 1 px / 0.00125 H inside)
        const float kw = Most(1.0f, 0.00125f * H), kwo = Most(2.0f, 0.0025f * H), cLine = o - lw0 / 2, inMost = g.out + 1 + kw;
        int sk = 0;
        float ei = 0, eo = 0, fA = 0, fB = 0, fR = 0;
        uint32_t srgb = 0, bloomRgb = 0;
        if (motion != 2)
        {
            const int light = O.Light();
            if (light == 1)
            {
                const float ws = Most(lw0 * (1 + kFlWide * O.Width()), lw0 + 1);
                sk = 1, srgb = holofx::kAlarm17, ei = Most(cLine - ws / 2, inMost), eo = cLine + ws / 2;
                fA = O.AlarmA(), fB = O.BloomP(), fR = kFlBloomR * H;
                if (failedRim && st.blink.beat)
                    fA *= lv, fB *= lv;
            }
            else if (light == 2)
            {
                const float Rs = Most(0.01f, O.rS), lvR = O.Restore() / Rs, ws = lw0 * (1 + (0.3f + 0.7f * Rs) * lvR);
                srgb = holofx::RestoreIce(shTone, look && look->shield.ok);
                sk = 2, eo = o, ei = Most(o - ws, inMost), fA = Least(1.0f, lvR / 0.5f), fB = 0.6f * Rs * lvR, fR = 0.012f * H, bloomRgb = 0x2A5CFF;
            }
        }
        auto stroke = [&](const holo::Station& p, const holo::Station& q, float u0, float u1) {
            if (!sk)
                return;
            const float gw0 = sk == 2 ? blue(u0) : 1.0f, gw1 = sk == 2 ? blue(u1) : 1.0f, ka0 = fA * gw0 * A, ka1 = fA * gw1 * A;
            const uint32_t keyRgb = sk == 2 ? 0x142E8Cu : hud2kit::kGlass;
            holo::Piece(sOver, false, p, q, Most(ei - kw, g.out + 1), ei + 0.5f, keyRgb, ka0, ka1, 1, 1, 0);
            holo::Piece(sOver, false, p, q, eo - 0.5f, eo + kwo, keyRgb, ka0, ka1, 1, 1, 0);
            if (fB > 0.004f)
                for (int i = 0; i < 4; ++i)
                {
                    const float x0 = i / 4.0f, x1 = (i + 1) / 4.0f, a0 = fB * A * (1 - x0) * (1 - x0), a1 = fB * A * (1 - x1) * (1 - x1);
                    holo::Piece(sBloom, true, p, q, eo + fR * x0, eo + fR * x1, bloomRgb ? bloomRgb : srgb, a0 * gw0, a1 * gw1, 1, 1, 0);
                }
            holo::Piece(sOver, false, p, q, ei, eo, srgb, ka0, ka1, 1, 1, 0);
        };
        auto step = [&](holo::Station a, holo::Station b, float u0, float u1) {
            holo::Station sa = a, sb = b;
            sa.x = a.x + a.nx * o, sb.x = b.x + b.nx * o, sa.y = sb.y = g.edgeY, sa.nx = sa.ny = sb.nx = sb.ny = 0;
            holo::Quad(s, false, holo::At(s, a, o, k.underRgb, glassA, 0), holo::At(s, b, o, k.underRgb, glassA, 0),
                       holo::At(s, sb, 0, k.underRgb, glassA, 0), holo::At(s, sa, 0, k.underRgb, glassA, 0));
            const float g0 = kRimAlpha * rimGain(u0), g1 = kRimAlpha * rimGain(u1);
            const uint32_t c0 = rimCol(u0), c1 = rimCol(u1);
            holo::Quad(s, true, holo::At(s, a, o - lw0, c0, g0, 0), holo::At(s, b, o - lw0, c1, g1, 0), holo::At(s, b, o, c1, g1, 0), holo::At(s, a, o, c0, g0, 0));
            stroke(a, b, u0, u1);
        };
        const float pastRim = MeetAt(ap, g.edgeY, o - lw0 * (1 + 1.5f * kRimHit)) / g.thEdge;
        for (int i = 0; i < kPlateSteps; ++i)
        {
            const float u0 = pastRim * (-1 + 2.0f * i / kPlateSteps), u1 = pastRim * (-1 + 2.0f * (i + 1) / kPlateSteps);
            holo::Station a = PathSt(ap, u0 < 0 ? -1 : 1, fabsf(u0)), b = PathSt(ap, u1 < 0 ? -1 : 1, fabsf(u1));
            if (i == kPlateSteps / 2 - 1)
                b.nx = 0, b.ny = -1;
            if (i == kPlateSteps / 2)
                a.nx = 0, a.ny = -1;
            step(a, b, u0, u1);
        }
        const float pastOut = MeetAt(ap, g.edgeY, o) / g.thEdge;
        for (int side = 0; pastOut > pastRim && side < 2; ++side)
        {
            const int sg = side ? 1 : -1;
            step(PathSt(ap, sg, pastRim), PathSt(ap, sg, pastOut), sg * pastRim, sg * pastRim);
        }
    }

    // ---- the bands: each lit to where its own drawn area reaches its value, in its effect's tone where it has a look
    PartFrom(out.list, "bands");
    holo::BandIn bS, bH;
    for (holo::BandIn* b : {&bS, &bH})
    {
        b->per = kPer, b->H = H, b->time = now, b->motion = motion, b->appear = &st.appear, b->alpha = A;
        b->glow = kBandGlow, b->reach = kBandReach, b->partial = true, b->leaning = true, b->leanMark = kLeanMark, b->markEven = true;
    }
    bH.glow += kBandGlow * kHullSwell * st.flashH;
    bS.segs = eS.cells, bS.rgb = hud2kit::kShield, bS.seed = kSeedShield, bS.off = eS.off, bS.width = eS.width;
    bH.segs = eH.cells, bH.rgb = hud2kit::kHull, bH.seed = kSeedHull, bH.off = eH.off, bH.width = eH.width;
    auto place = [&](const Band& b, float v) { return holo::BandPlace(b.st[1].data(), b.cells, kPer, b.off, v, b.width); };
    // (a battery's charge fills in: while its front runs the shield band is lit only up to it)
    bS.lit = place(eS, Least(shF, frontV)), bS.ghost = place(eS, ghS), bH.lit = place(eH, huF), bH.ghost = place(eH, ghH);
    holo::Look kS = k, kH = k;
    uint32_t toneS = 0, toneH = 0;
    if (look && look->shield.ok)
        toneS = shTone, bS.rimTone = &toneS, kS.rimWhite = Least(k.rimWhite, kToneRimWhite), bS.bodyGain = kToneBody * (1 - holo::Clamp01(kToneFill));
    if (look && look->hull.ok && look->hull.pattern >= 0)
        toneH = huTone, bH.rimTone = &toneH, kH.rimWhite = Least(k.rimWhite, kToneRimWhite), bH.bodyGain = kToneBody;
    if (surgeE > 0.004f) // (a battery's surge: the shield band's own glow and fill swell with it - its glass, its colour)
    {
        const float e = Least(2.0f, surgeE);
        bS.glow *= 1 + 1.8f * e, bS.bodyGain *= 1 + 0.5f * e;
    }
    const float deep = Most(2.0f, kSlabDeep * H * g.fit), slabA = kSlabAlpha * vis * A;
    const float tickHalf = std::max(0.004f, k.minMark / 2 / std::max(1.0f, g.len)), tickOff = g.out + g.pad, tickLen = kTickLen * H;
    auto slabDrop = [&](holo::Station& q, float off, float w) {
        const float low = std::max(q.y + q.ny * (off - w / 2), q.y + q.ny * (off + w / 2));
        q.y += std::max(0.0f, std::min(deep, g.edgeY - low));
    };
    auto litStep = [&](const std::vector<holo::Station>& stv, int n, int i, int j, float lit, holo::Station& p, holo::Station& q) {
        p = stv[i * kPer + j], q = stv[i * kPer + j + 1];
        if (holo::SegLit(i, n, lit, true))
            return true;
        if (p.d >= lit)
            return false;
        if (q.d > lit)
            q = holo::Mid(p, q, (lit - p.d) / std::max(1e-6f, q.d - p.d));
        return true;
    };
    // the meter: the afterburner's fuel / the cruise charge on top, the throttle's cells past them (thr19 2)
    const float thr = P.thr;
    const float topFill = m.burner ? (m.boost >= 0 ? holo::Clamp01(m.boost) : 1.0f) : m.cruise == 1 ? holo::Clamp01(m.charge) : cruising ? 1.0f : 0.0f;
    const uint32_t topRgb = m.burner ? hud2kit::kActive : hud2kit::kCyan;
    // the shield's pattern pictures (Settings::pictures and a look whose shield pattern has a picture that lights; else
    // none): whole tiles to a cell, as many as lie nearly square in it (proto86 PatternTiles, sh_tile), between the rims
    // (the pictures' entries are pointed at while the list grows: room for the still grain's, the bursts' and a dress's)
    out.list.pictures.reserve(out.list.pictures.size() + 4 + 8);
    PicOut picS;
    const int tileS = set.pictures && look && look->shield.ok ? look->shield.tile : -1;
    const float rimPx = Most(1.0f, k.rimW * H), gO0 = eS.off - eS.width / 2 + rimPx, gO1 = eS.off + eS.width / 2 - rimPx;
    if (tileS >= 0 && tileS < static_cast<int>(look->tiles.size()) && eS.cells > 0 && gO1 > gO0)
        if (const float share = TileShare(look->tiles[tileS]); share > 0)
        {
            const holo::Station& a = eS.st[1][0];
            const holo::Station& b = eS.st[1][kPer - 1];
            const float len = hypotf((b.x + b.nx * eS.off) - (a.x + a.nx * eS.off), (b.y + b.ny * eS.off) - (a.y + a.ny * eS.off));
            // (two entries of the tile, laid over alike: the still grain's with its mask gain first, then the bursts')
            out.list.pictures.reserve(out.list.pictures.size() + 2);
            for (int e = 0; e < 2; ++e)
            {
                List::Pictured p;
                p.tile = tileS, p.clear = holo::Clamp01(kToneGrainClear), p.gain = e ? 1.0f : Most(1.0f, Least(Most(kToneGrainGain, kToneGrainThin / share), Most(kToneGrainGain, kToneGrainGainMax)));
                out.list.pictures.push_back(std::move(p));
                (e ? picS.to : picS.grain) = &out.list.pictures.back().tris;
            }
            picS.n = Most(1.0f, floorf(len / (Most(3.0f, gO1 - gO0) * Most(0.25f, kGrainTile)) + 0.5f));
            picS.burstK = Least(1.0f, kPictureLight / share) / kPictureLight;
            picS.grainK = Least(1.0f, Most(0.0f, kToneGrainShare) / share);
        }
    const float liftS = P.liftS;
    const float grainA = Least(1.0f, kCellAlpha * picS.grainK * (1 + kGrainLift * liftS)) * vis * A;
    // ---- the dress (arch_dress.h): its rows draw the shield / hull bands anew (HUD 2's band, still grain, slabs and toned
    // rims left out for a dressed meter), its extra rows beside them; its motifs are the look's own tiles (with pictures)
    const archdress::Dress* dz = set.dress;
    const archdress::Row* rowS = dz ? dz->RowOf(0) : nullptr;
    const archdress::Row* rowH = dz ? dz->RowOf(1) : nullptr;
    constexpr int kDressRows = 8;
    std::vector<holo::Vtx>* picD[kDressRows] = {};
    const archdress::Motif* motD[kDressRows] = {};
    const motiftrace::Trace* trD[kDressRows] = {};
    float holdD = 0, fireD = 0;
    if (dz)
    {
        for (size_t ri = 0; ri < dz->rows.size() && ri < kDressRows; ++ri)
        {
            const archdress::Row& row = dz->rows[ri];
            const int tile = !look ? -1 : row.meter ? (look->hull.ok ? look->hull.tile : -1) : (look->shield.ok ? look->shield.tile : -1);
            if (tile < 0 || tile >= static_cast<int>(look->tiles.size()) || TileShare(look->tiles[tile]) <= 0)
                continue;
            motD[ri] = MotifFor(row, look->tiles[tile].tex);
            if (motD[ri]->alpha <= 0)
            {
                motD[ri] = nullptr;
                continue;
            }
            // (traced: shapes in the arch's own lists, drawn by the game as by the bench - no picture; a material, unless the
            // bench asks for its puffs (Motif::material), drawn as its picture below, as an untraced entry)
            const int drawT = motD[ri]->drawTile;
            const reticlelook::Tile& tt = look->tiles[drawT >= 0 && drawT < static_cast<int>(look->tiles.size()) ? drawT : tile];
            if (motD[ri]->trace && (motD[ri]->material || tt.trace.kind != "material"))
            {
                // (a picture with light and no shape - "noise", "flat" - draws the glow, as a blob does; a blank one nothing)
                trD[ri] = tt.trace.done && tt.trace.fallback != "blank" && (!tt.trace.fallback.empty() || !tt.trace.elems.empty() || !tt.trace.field.empty()) ? &tt.trace : nullptr;
                continue;
            }
            if (!set.pictures)
            {
                motD[ri] = nullptr;
                continue;
            }
            List::Pictured p;
            p.tile = tile, p.clear = holo::Clamp01(motD[ri]->clear), p.gain = Most(0.1f, motD[ri]->gain), p.floor = Least(0.95f, Most(0.0f, motD[ri]->floor));
            out.list.pictures.push_back(std::move(p));
            picD[ri] = &out.list.pictures.back().tris;
        }
        // under fire a look's lit shield cells hold blue by the dress's edge band (its gate: the tone's, or every look)
        if (look && look->shield.ok && hasShield && !down)
        {
            const archdress::Hold& hd = dz->hold;
            const float fire = P.dressFire;
            const float tr = static_cast<float>(shTone >> 16 & 255), tg = static_cast<float>(shTone >> 8 & 255), tb = static_cast<float>(shTone & 255);
            const float hk = hd.gate == 1 ? 1.0f : holo::Clamp01(((tr - tb) / Most(1.0f, Most(tr, Most(tg, tb))) + 0.25f) / 0.35f);
            holdD = fire * hk, fireD = fire;
        }
    }
    const float breathD = P.breathD;
    for (int side = 0; side < 2; ++side)
    {
        const int sg = side ? 1 : -1;
        PartFrom(out.list, "bands");
        bS.st = eS.st[side].data(), bH.st = eH.st[side].data();
        if (hasShield && !rowS)
            holo::Band(s, kS, bS);
        if (!rowS && picS.to && hasShield && !down && grainA > 0.004f) // (calm: the still grain in every lit cell, to the value)
            for (int i = 0; i < eS.cells; ++i)
                for (int j = 0; j + 1 < kPer; ++j)
                {
                    holo::Station p, q;
                    if (!litStep(eS.st[side], eS.cells, i, j, bS.lit, p, q))
                        continue;
                    const holo::Station& whole = eS.st[side][i * kPer + j + 1];
                    const float fp = float(j) / (kPer - 1), fw = float(j + 1) / (kPer - 1);
                    const float fq = whole.d > p.d ? fp + (fw - fp) * holo::Clamp01((q.d - p.d) / (whole.d - p.d)) : fw;
                    GrainStep(s, *picS.grain, p, q, fp, fq, i, picS.n, gO0, gO1, holo::Mix(shTone, 0xFFFFFF, holo::Clamp01(kToneGrainWhite)), grainA);
                }
        if (!rowH)
            holo::Band(s, kH, bH);
        if (g.energyBand)
        {
            const Band& eP = g.energy;
            holo::RunIn bP;
            bP.st = g.run[side].data(), bP.n = kRun, bP.off = eP.off, bP.width = eP.width;
            bP.lit = holo::BandPlace(bP.st, 1, kRun, eP.off, pwF, eP.width), bP.ghost = holo::BandPlace(bP.st, 1, kRun, eP.off, ghP, eP.width);
            bP.rgb = hud2kit::kPower, bP.H = H, bP.motion = motion, bP.appear = &st.appear, bP.seed = kSeedEnergy, bP.reach = kBandReach;
            bP.glow = kBandGlow, bP.alpha = A;
            holo::Run(s, k, bP);
        }
        for (int i = 0; i < std::max(eS.cells, eH.cells); ++i)
            for (int j = 0; j + 1 < kPer; ++j)
            {
                holo::Station a, c;
                if (!rowS && hasShield && i < eS.cells && litStep(eS.st[side], eS.cells, i, j, bS.lit, a, c))
                {
                    slabDrop(a, eS.off, eS.width), slabDrop(c, eS.off, eS.width);
                    // (kToneFill: the cell's dark base takes the same share of the tone as its light)
                    const uint32_t slabS = bS.rimTone && kToneFill > 0 ? holo::Mix(hud2kit::kShield, shTone, holo::Clamp01(kToneFill)) : hud2kit::kShield;
                    holo::Piece(s, false, a, c, eS.off - eS.width / 2, eS.off + eS.width / 2, holo::Mix(slabS, 0, kSlabDark), slabA, slabA, 1, 1, 0);
                }
                if (!rowH && i < eH.cells && litStep(eH.st[side], eH.cells, i, j, bH.lit, a, c))
                {
                    slabDrop(a, eH.off, eH.width), slabDrop(c, eH.off, eH.width);
                    holo::Piece(s, false, a, c, eH.off - eH.width / 2, eH.off + eH.width / 2, holo::Mix(hud2kit::kHull, 0, kSlabDark), slabA, slabA, 1, 1, 0);
                }
            }
        // (a look's toned rims: what lies under them cleared, over the slabs - holo::Lit's own two rim lines, not a slim rail's)
        for (int b = 0; b < 2; ++b)
        {
            const Band& e = b ? eH : eS;
            const holo::BandIn& in = b ? bH : bS;
            const float rim = Most(1.0f, (b ? kH : kS).rimW * H), clearA = Least(1.0f, kToneRimClear) * vis * A;
            if (!in.rimTone || (!b && !hasShield) || clearA <= 0.004f || e.width < 3.2f * rim || (b ? rowH : rowS))
                continue;
            for (int i = 0; i < e.cells; ++i)
                for (int j = 0; j + 1 < kPer; ++j)
                {
                    holo::Station a, c;
                    if (!litStep(e.st[side], e.cells, i, j, in.lit, a, c))
                        continue;
                    holo::Piece(s, false, a, c, e.off - e.width / 2, e.off - e.width / 2 + rim, 0x000000, clearA, clearA, 1, 1, 0);
                    holo::Piece(s, false, a, c, e.off + e.width / 2 - rim, e.off + e.width / 2, 0x000000, clearA, clearA, 1, 1, 0);
                    // (the shield's tone glows inward from each rim, laid over the fill - the mock-ups' inner glow; the hull's
                    // fill stays the hull's colour: a tone over it reads as another state)
                    // (kToneFill: that share of the fill's light is the tone's, the body's own dimmed by it above)
                    if (const float fa = holo::Clamp01(kToneFill) * kS.bodyAlpha * kToneBody * Most(0.0f, kToneFillLight) * vis * A; !b && fa > 0.004f)
                        holo::Piece(s, true, a, c, e.off - e.width / 2 + rim, e.off + e.width / 2 - rim, *in.rimTone, fa, fa, 1, 1, 1);
                    const float gw = Least(e.width / 2 - rim, Most(0.0f, kToneRimGlowW) * e.width), ga = holo::Clamp01(kToneRimGlow) * vis * A;
                    if (b || gw < 1 || ga <= 0.004f)
                        continue;
                    const uint32_t glow = holo::Mix(*in.rimTone, 0xFFFFFF, kS.rimWhite);
                    const float lo = e.off - e.width / 2 + rim, hi = e.off + e.width / 2 - rim;
                    holo::Piece(s, false, a, c, lo, lo + gw, 0x000000, ga, 0, 1, 1, 0), holo::Piece(s, true, a, c, lo, lo + gw, glow, ga, 0, 1, 1, 1);
                    holo::Piece(s, false, a, c, hi - gw, hi, 0x000000, 0, ga, 1, 1, 0), holo::Piece(s, true, a, c, hi - gw, hi, glow, 0, ga, 1, 1, 1);
                }
        }
        for (size_t ri = 0; dz && ri < dz->rows.size() && ri < kDressRows; ++ri)
        {
            const archdress::Row& row = dz->rows[ri];
            if (!row.meter && !hasShield)
                continue;
            const holo::EdgeBand& e = row.meter ? eH.edge : eS.edge;
            DressIn d;
            d.row = &row, d.e = &e, d.f = row.align ? &eS.edge : &e, d.s = &s, d.dark = &out.list.dark, d.light = &out.list.light, d.over = &out.list.over;
            d.pic = picD[ri], d.motif = motD[ri], d.trace = trD[ri], d.k = &k, d.appear = &st.appear, d.side = sg;
            d.cells = row.meter ? eH.cells : eS.cells, d.seed = row.meter ? kSeedHull : kSeedShield, d.motion = motion;
            d.lit = row.meter ? bH.lit : bS.lit, d.ghost = row.meter ? bH.ghost : bS.ghost;
            d.H = H, d.A = A * breathD, d.edgeY = g.edgeY;
            d.meter = row.meter ? hud2kit::kHull : hud2kit::kShield;
            d.tone = row.meter ? (look && look->hull.ok ? huTone : hud2kit::kHull) : (look && look->shield.ok ? shTone : hud2kit::kShield);
            d.hold = !row.meter && !row.extra ? holdD : 0.0f, d.fire = !row.meter && !row.extra ? fireD : 0.0f, d.hd = &dz->hold;
            d.rMid = (e.rIn + e.rOut) / 2, d.hw = (e.rOut - e.rIn) / 2, d.bandOff = d.rMid - e.R;
            if (!row.extra)
                d.motifCells = &out.motifCells[row.meter ? 1 : 0], d.motifDrawn = &out.motifDrawn[row.meter ? 1 : 0], d.motifLay = &out.motifSaid[row.meter ? 1 : 0];
            DressRow(d);
        }
        for (int q = 0; q < 3; ++q)
        {
            const float pl = place(eS, 0.25f * (q + 1));
            holo::Station t0, t1;
            holo::EdgeAt(eS.edge, sg, pl - tickHalf, t0), holo::EdgeAt(eS.edge, sg, pl + tickHalf, t1);
            holo::UnderRim(s, k, H, t0, t1, tickOff + tickLen / 2, tickLen, vis * A);
            holo::Piece(s, true, t0, t1, tickOff, tickOff + tickLen, hud2kit::kInk, kTickAlpha * vis * A, kTickAlpha * vis * A, 1, 1, 0);
        }
        PartFrom(out.list, "meter");
        const int nM = g.meterN;
        if (nM > 0)
        {
            int nTop = 0, nThr = 0;
            while (topFill > 0 && nTop < nM && (nTop + 0.5f) / nM <= topFill)
                ++nTop;
            while (!cruising && nThr < nM && (nThr + 0.5f) / nM <= thr)
                ++nThr;
            holo::BandIn b;
            b.per = kPer, b.off = g.meterOff, b.width = g.meterW, b.glow = kMeterGlow, b.time = now, b.appear = &st.appear, b.motion = motion, b.H = H;
            b.reach = kBandReach, b.alpha = A, b.endMark = false, b.seed = kSeedMeter;
            if (nTop > 0)
            {
                b.st = g.meter[side].data(), b.segs = nTop, b.lit = 1, b.rgb = topRgb;
                holo::Band(s, k, b);
            }
            if (nTop < nM && !cruising)
            {
                b.st = g.meter[side].data() + nTop * kPer, b.segs = nM - nTop, b.lit = nThr > nTop ? float(nThr - nTop) / (nM - nTop) : 0.0f;
                b.rgb = m.reverse ? hud2kit::kAmber : holofx::kUnit18;
                holo::Band(s, k, b);
            }
        }
    }
    // each band's lit share of its drawn area (the `stat` readback)
    {
        auto areaShare = [&](const Band& b, float lit) {
            float all = 0, onA = 0;
            const std::vector<holo::Station>& stv = b.st[1];
            for (int i = 0; i < b.cells; ++i)
                for (int j = 0; j + 1 < kPer; ++j)
                {
                    const holo::Station& a = stv[i * kPer + j];
                    const holo::Station& c = stv[i * kPer + j + 1];
                    auto quad = [&](const holo::Station& p, const holo::Station& q) {
                        return holo::QuadArea(p.x + p.nx * (b.off - b.width / 2), p.y + p.ny * (b.off - b.width / 2), q.x + q.nx * (b.off - b.width / 2),
                                              q.y + q.ny * (b.off - b.width / 2), q.x + q.nx * (b.off + b.width / 2), q.y + q.ny * (b.off + b.width / 2),
                                              p.x + p.nx * (b.off + b.width / 2), p.y + p.ny * (b.off + b.width / 2));
                    };
                    const float whole = quad(a, c);
                    all += whole;
                    if (c.d <= lit)
                        onA += whole;
                    else if (a.d < lit)
                        onA += quad(a, holo::Mid(a, c, (lit - a.d) / std::max(1e-6f, c.d - a.d)));
                }
            return all > 0 ? onA / all : 0.0f;
        };
        out.areaS = areaShare(eS, down ? 0.0f : bS.lit), out.areaH = areaShare(eH, bH.lit);
    }
    // ---- the bursts on each band (the hits' lost cells; at the break the whole row, in the shared fade, flashing)
    PartFrom(out.list, "bursts");
    {
        const uint32_t tone19k = bt.flash < 0 ? shTone : holo::Mix(holofx::kAlarm17, shTone, 1 - bt.flash);
        for (int side = 0; side < 2; ++side)
        {
            if (hasShield)
                DrawBursts(s, st.burstS, now, eS.st[side].data(), eS.cells, down ? 0.0f : bS.lit, eS.off - eS.width / 2, eS.off + eS.width / 2,
                           tone19k, kCellAlpha * kPictureLight * vis * A, bt.env, g.edgeY, true, g.cx, g.cy, picS);
            DrawBursts(s, st.burstH, now, eH.st[side].data(), eH.cells, bH.lit, eH.off - eH.width / 2, eH.off + eH.width / 2, huTone, kCellAlpha * kPictureLight * vis * A, 1,
                       g.edgeY);
        }
    }
    // ---- under fire, a look's lit shield cells read blue by an edge band (kToneBand; over the grain and the bursts, under
    // the battery's wash): each cell's two long edges - the outline and the band inside it - and its two ends
    if (!rowS && look && look->shield.ok && hasShield && !down && bS.lit > 0.0005f)
    {
        const float fire = P.toneFire;
        const float tr = static_cast<float>(shTone >> 16 & 255), tg = static_cast<float>(shTone >> 8 & 255), tb = static_cast<float>(shTone & 255);
        const float hk = holo::Clamp01(((tr - tb) / Most(1.0f, Most(tr, Most(tg, tb))) + 0.25f) / 0.35f);
        const float ba = holo::Clamp01(kToneBand) * hk * fire * vis * A;
        const float rim = Most(1.0f, kS.rimW * H), bw = Most(1.5f, kToneBandW * H), soft = Most(1.0f, bw / 3);
        const float lo = eS.off - eS.width / 2, hi = eS.off + eS.width / 2;
        const uint32_t blue = 0x5E8CEA, edge = holo::Mix(blue, 0xFFFFFF, 0.30f);
        for (int side = 0; ba > 0.004f && eS.width > 2 * (rim + bw + soft) && side < 2; ++side)
            for (int i = 0; i < eS.cells; ++i)
                for (int j = 0; j + 1 < kPer; ++j)
                {
                    holo::Station a, c;
                    if (!litStep(eS.st[side], eS.cells, i, j, bS.lit, a, c))
                        continue;
                    for (int w = 0; w < 2; ++w)
                    {
                        const float sg = w ? -1.0f : 1.0f, o = w ? hi : lo;
                        holo::Piece(sOver, false, a, c, o, o + sg * rim, edge, ba, ba, 1, 1, 0);
                        holo::Piece(sOver, false, a, c, o + sg * rim, o + sg * (rim + bw), blue, ba, ba, 1, 1, 0);
                        holo::Piece(sOver, false, a, c, o + sg * (rim + bw), o + sg * (rim + bw + soft), blue, ba, 0, 1, 1, 0);
                    }
                    const float len = hypotf(c.x - a.x, c.y - a.y), t = Least(0.5f, (rim + bw) / Most(1.0f, len));
                    if (j == 0)
                        holo::Piece(sOver, false, a, holo::Mid(a, c, t), lo + rim + bw, hi - rim - bw, blue, ba, ba, 1, 1, 0);
                    if (j == kPer - 2 && holo::SegLit(i, eS.cells, bS.lit, true))
                        holo::Piece(sOver, false, holo::Mid(a, c, 1 - t), c, lo + rim + bw, hi - rim - bw, blue, ba, ba, 1, 1, 0);
                }
    }
    // ---- a battery's surge over the whole lit shield band (19p): an ice-white wash mixed over the cells and the bursts, a
    // crest from the crown to the ends as it strikes and another as the front lands (the prototype's litRun into its mixed
    // list, here `over`)
    const uint32_t chargeBlue = charging ? ChargeBlue(look) : 0u;
    PartFrom(out.list, "surge");
    if (surgeE > 0.004f && bS.lit > 0.0005f)
    {
        const float strength = Least(1.0f, 0.60f * surgeE) * vis * A, p1 = chAge / 0.35f, p2 = (chAge - st.chargeRun) / 0.45f;
        const uint32_t col = holo::Mix(holofx::RestoreIce(shTone, look && look->shield.ok), 0xFFFFFF, 0.25f + 0.2f * (ct.k - 1));
        auto crest = [](float pos, float d) {
            const float back = pos - d;
            return back < -0.06f || back > 0.30f ? 0.0f : back < 0 ? 1 + back / 0.06f : 1 - back / 0.30f;
        };
        auto gain = [&](float d) { return std::min(1.6f, 0.45f + 0.9f * crest(p1, d) + 0.9f * crest(p2, d)); };
        for (int side = 0; strength > 0.004f && side < 2; ++side)
            for (int i = 0; i < eS.cells; ++i)
                for (int j = 0; j + 1 < kPer; ++j)
                {
                    holo::Station a, c;
                    if (!litStep(eS.st[side], eS.cells, i, j, bS.lit, a, c))
                        continue;
                    for (int q = 0; q < 3; ++q)
                    {
                        const holo::Station p0 = holo::Mid(a, c, q / 3.0f), p1s = holo::Mid(a, c, (q + 1) / 3.0f);
                        const float g0 = gain(p0.d), g1 = gain(p1s.d);
                        if (g0 + g1 > 0.004f)
                            holo::Piece(sOver, true, p0, p1s, eS.off - eS.width / 2, eS.off + eS.width / 2, col, strength, strength, g0, g1, 0);
                    }
                }
    }
    // ---- the shield's fall (round 6's sheet and front on the arch's circle, 19j): the white-hot catch on the cells, the
    // radial arc from the rim on to under the bottom edge, all in the break's flash and its one fade
    PartFrom(out.list, "fall");
    if (hasShield && dropAge >= 0 && dropAge < std::max(0.2f, std::min(2.0f, kBrkLen)) && motion != 2)
    {
        const float len = std::max(0.2f, std::min(2.0f, kBrkLen)), t = dropAge / len, ease = 1 - (1 - t) * (1 - t) * (1 - t);
        const float env = holofx::Env19l(dropAge, len, kBrkHold, kBrkPow), fl = holofx::Flash19k(dropAge, kFlashHz, motion);
        const uint32_t own = holofx::Flash19kRgb(holo::Mix(hud2kit::kShield, shTone, 0.5f), holofx::kAlarm17, fl < 0 ? -1.0f : 1 - fl);
        const uint32_t hot = holo::Mix(own, 0xFFFFFF, 0.6f * (1 - t));
        const float reach = kDropReach * H * (motion ? 0.6f : ease), a = kDropAlpha * env * vis * A;
        const float catchA = motion ? 0.0f : env * vis * A, lineW = Most(1.5f, 0.0028f * H), lineA = motion ? 0.0f : env * vis * A;
        for (int side = 0; side < 2 && catchA > 0.004f; ++side)
            for (int idx = 0; idx + 1 < eS.cells * kPer; ++idx)
                if ((idx + 1) % kPer)
                    holo::Lit(s, k, H, eS.st[side][idx], eS.st[side][idx + 1], eS.off, eS.width, hot, catchA, 1, 1);
        holo::Sink sArc = s;
        sArc.floorY = 1e9f;
        const float o0 = g.out + g.pad, o1 = o0 + reach, th = MeetAt(ap, H + 2, o1), uEnd = th / std::max(1e-4f, g.thEdge);
        const int n = 160;
        for (int i = 0; i < n; ++i)
        {
            const float u0 = uEnd * (-1 + 2.0f * i / n), u1 = uEnd * (-1 + 2.0f * (i + 1) / n);
            const holo::Station p = PathSt(ap, u0 < 0 ? -1 : 1, fabsf(u0)), q = PathSt(ap, u1 < 0 ? -1 : 1, fabsf(u1));
            if (reach > 0.5f)
                holo::Piece(sArc, true, p, q, o0, o1, own, a, 0, 1, 1, 0);
            if (lineA > 0.004f)
                holo::Piece(sArc, true, p, q, Most(o0, o1 - lineW), o1, hot, lineA, lineA, 1, 1, 0);
        }
    }
    PartFrom(out.list, "rim"); // (the outline's bloom)
    out.list.light.insert(out.list.light.end(), bloom.begin(), bloom.end());

    // ---- the break's whole arch hot for two pictures (over the arch; no strikes since 19n's word)
    PartFrom(out.list, "hot");
    if (hasShield && down && brkAge >= 0 && brkAge < 2.0f / 60 && motion == 0)
    {
        const float half = eS.edge.start + eS.cells * eS.edge.step, rim0 = g.R + g.out + g.pad, px = H / 1080;
        for (int sg : {-1, 1})
            ArcDeg(out.list.over, g.cx, g.cy, (eS.edge.rIn + rim0) / 2, DegOf(sg, 0), DegOf(sg, half), rim0 - eS.edge.rIn + 8 * px,
                   holo::Argb(0xFFD7C8, brkAge < 1.0f / 60 ? 0.85f : 0.45f));
    }

    // ---- a battery's supercharge over the arch, under the circle and the plate (the prototype's late pass: Surge19p under
    // Charge19o): the whole meter's halo, rims and waves, then the front and the discharges
    PartFrom(out.list, "charge");
    if (charging)
    {
        ChargeGeo F;
        F.cx = g.cx, F.cy = g.cy, F.rim0 = g.R + g.out + g.pad, F.sIn = eS.edge.rIn, F.sOut = eS.edge.rOut, F.start = eS.edge.start;
        F.step = eS.edge.step, F.segs = eS.cells, F.H = H, F.vis = vis * A;
        const float dTo = place(eS, st.chargeTo), dFront = chAge < st.chargeRun ? place(eS, ct.front) : dTo;
        Surge(out.list.over, k, F, surgeE, ct.k, chAge, st.chargeRun, dFront, chargeBlue);
        out.chargeDrawn = Charge(out.list.over, k, F, chAge, st.chargeRun, dTo, dFront, st.chargeSeed, ct.k, chargeBlue);
    }

    // ---- the ship circle's shield ring (hub_fill 1: the lit arc from the lowest point by the shield's level, in its run
    // toward red from half; the hairline round it; shield down, the empty band's red at its strength)
    PartFrom(out.list, "hub");
    if (hasShield)
    {
        const float rc = 0.021f * H, r0 = rc + 0.003f * H, r1 = rc + 0.0075f * H, rm = (r0 + r1) / 2, hair = Most(1.0f, 0.0012f * H), a = vis * A;
        const float tR = holofx::RunT(shF, 0.5f);
        const uint32_t body = holofx::RunHue(hud2kit::kShield, tR), rim = holofx::RunHue(look && look->shield.ok ? shTone : hud2kit::kShield, tR);
        if (down)
            ArcDeg(out.list.over, g.hubX, g.hubY, rm, 0, 360, hair, holo::Argb(holofx::kAlarm17, holo::Clamp01(st.downA) * a));
        else
            ArcDeg(out.list.over, g.hubX, g.hubY, rm, 0, 360, hair, holo::Argb(body, 0.85f * a));
        if (!down && shF > 0.004f)
        {
            const float halfA = holofx::RingHalf(shF), d0 = 90 - halfA * 180 / kPi, d1 = 90 + halfA * 180 / kPi;
            ArcDeg(out.list.over, g.hubX, g.hubY, rm, d0, d1, r1 - r0, holo::Argb(body, 0.94f * a));
            const uint32_t rimL = holo::Mix(rim, 0xFFFFFF, 0.45f);
            ArcDeg(out.list.over, g.hubX, g.hubY, r1 - 0.5f, d0, d1, 1, holo::Argb(rimL, 0.55f * a));
            ArcDeg(out.list.over, g.hubX, g.hubY, r0 + 0.5f, d0, d1, 1, holo::Argb(rimL, 0.55f * a));
        }
    }

    Plate(fin, out, true);
    Row(fin, out, true);
    out.list.tris = s.tris + static_cast<unsigned>(out.list.over.size() / 3);
}

// ---- the plate over the crown, curved round the arch's centre (plate19): SHIELD 23% | 61% HULL, a quiet value at half
// light; failed: SHIELDS DOWN in the alarm red blinking to hot white with the rim's beat. `geo` false: its texts and their
// readbacks alone (the lists kept: Out::reuse)
void Plate(const EmitIn& in, Out& out, bool geo)
{
    const EmitPod& P = in.p;
    const Geometry& g = *in.g;
    const float H = g.H, A = P.A, vis = P.vis, shF = P.shF, huF = P.huF;
    const bool hasShield = P.hasShield, down = P.down;
    const StateView& st = P.st;
    const int numbersSet = P.numbers;
    const struct
    {
        int numbers;
    } set{numbersSet};
    const Metrics* mt = in.text;
    if (geo)
        PartFrom(out.list, "plate");
    {
        const float a = vis * A, nsz = kPlateText * H, tr = 0.06f, gapw = 0.30f * nsz, mid = kPlateMid * H;
        const bool failed = hasShield && down;
        const float showS = failed ? 1.0f : holo::Clamp01(st.numS), showH = holo::Clamp01(st.numH);
        const float plateA = set.numbers == 2 && !failed ? 0.0f : failed ? a : a * std::max(showS, showH);
        const float plateBase = std::min(g.crownY, g.hubY - g.hubR) - 0.004f * H, yM = plateBase - kPlateHalf * H, hh = kPlateHalf * H;
        const float rM = g.cy - yM;
        if (plateA > 0.01f && rM > 4 * hh)
        {
            const std::wstring sv = Percent(shF) + L"%", hv = Percent(huF) + L"%", lab = failed ? L"SHIELDS DOWN" : L"";
            const float wsl = TextW(mt, L"SHIELD", nsz, tr), wsv = TextW(mt, sv, nsz), whl = TextW(mt, L"HULL", nsz, tr), whv = TextW(mt, hv, nsz);
            const float wlab = lab.empty() ? 0.0f : TextW(mt, lab, nsz, tr);
            const float xa = lab.empty() ? g.cx - mid - wsv - gapw - wsl - 0.007f * H : g.cx - mid - wlab - 0.012f * H, xb = g.cx + mid + whv + gapw + whl + 0.007f * H;
            const float rO = rM + hh, rI = rM - hh, ch = 0.006f * H, ta = (xa - g.cx) / rM, tb = (xb - g.cx) / rM;
            auto pt = [&](float rr, float t, float& x, float& y) { x = g.cx + rr * sinf(t), y = g.cy - rr * cosf(t); };
            constexpr int kN = 24;
            float ol[(2 * kN + 8) * 2];
            int n = 0;
            auto add = [&](float rr, float t) { pt(rr, t, ol[2 * n], ol[2 * n + 1]), ++n; };
            const float ca = ch / rO, ci = ch / rI;
            for (int i = 0; i <= kN; ++i)
                add(rO, ta + ca + (tb - ca - ta - ca) * i / kN);
            add(rO - ch, tb), add(rI + ch, tb);
            for (int i = 0; i <= kN; ++i)
                add(rI, tb - ci - (tb - ci - ta - ci) * i / kN);
            add(rI + ch, ta), add(rO - ch, ta);
            const uint32_t glass = holo::Argb(hud2kit::kGlass, kPlateGlass * plateA);
            for (int i = 0; geo && i < kN; ++i)
            {
                const float qd[8] = {ol[2 * i], ol[2 * i + 1], ol[2 * (i + 1)], ol[2 * (i + 1) + 1], ol[2 * (2 * kN + 3 - i - 1)], ol[2 * (2 * kN + 3 - i - 1) + 1],
                                     ol[2 * (2 * kN + 3 - i)], ol[2 * (2 * kN + 3 - i) + 1]};
                QuadXY(out.list.over, qd, glass);
            }
            for (int e = 0; geo && e < 2; ++e)
            {
                const float t = e ? tb : ta, sg = e ? -1.0f : 1.0f;
                float p[8];
                pt(rO, t + sg * ca, p[0], p[1]), pt(rO - ch, t, p[2], p[3]), pt(rI + ch, t, p[4], p[5]), pt(rI, t + sg * ci, p[6], p[7]);
                QuadXY(out.list.over, p, glass);
            }
            const float olw = Most(1.5f, H * 0.0009f);
            for (int i = 0; geo && i < n; ++i)
                Line(out.list.over, ol[2 * i], ol[2 * i + 1], ol[2 * ((i + 1) % n)], ol[2 * ((i + 1) % n) + 1], olw, holo::Argb(hud2kit::kChrome, 0.55f * plateA));
            if (geo)
            {
                float lx0, ly0, lx1, ly1;
                pt(rO - 0.0048f * H, 0, lx0, ly0), pt(rI + 0.0048f * H, 0, lx1, ly1);
                Line(out.list.over, lx0, ly0, lx1, ly1, 1, holo::Argb(hud2kit::kChrome, 0.45f * plateA));
            }
            const float aS = plateA * holofx::PlateQuiet(showS), aH = plateA * holofx::PlateQuiet(showH);
            const uint32_t numS = holo::Mix(hud2kit::kShield, 0xFFFFFF, 0.35f), numH = holo::Mix(hud2kit::kHull, 0xFFFFFF, 0.30f);
            auto& tx = out.list.texts;
            if (!lab.empty())
            {
                const uint32_t labRgb = holofx::Words19h(st.blink.beat ? st.blink.on : 0.0f);
                AddText(tx, lab, g.cx, g.cy, nsz, holo::Argb(labRgb, plateA), hud2kit::Right, "reticle.shield", tr, rM, -(mid + 0.004f * H) / rM);
            }
            else if (hasShield)
            {
                AddText(tx, sv, g.cx, g.cy, nsz, holo::Argb(holo::Mix(numS, 0xFFFFFF, 0.55f), aS), hud2kit::Right, "reticle.shield", 0, rM, -mid / rM);
                AddText(tx, L"SHIELD", g.cx, g.cy, nsz, holo::Argb(numS, aS), hud2kit::Right, "reticle.shield", tr, rM, -(mid + wsv + gapw) / rM);
            }
            AddText(tx, hv, g.cx, g.cy, nsz, holo::Argb(holo::Mix(numH, 0xFFFFFF, 0.55f), aH), hud2kit::Left, "reticle.hull", 0, rM, mid / rM);
            AddText(tx, L"HULL", g.cx, g.cy, nsz, holo::Argb(numH, aH), hud2kit::Left, "reticle.hull", tr, rM, (mid + whv + gapw) / rM);
            float bx0, by0, bx1, by1, ex0, ey0;
            pt(rO, ta, bx0, by0), pt(rO, tb, bx1, by1), pt(rI, ta, ex0, ey0);
            out.plate[0] = std::min(bx0, ex0), out.plate[1] = g.cy - rO, out.plate[2] = std::max(bx1, 2 * g.cx - ex0), out.plate[3] = std::max(ey0, g.cy - rI);
        }
    }
}

// ---- the speed row (row18, thr19 2): the speed on four fixed places, the unit after them, the throttle number where
// the gauge stood, the state word left of it (its value past a hairline), all on one baseline; at 800 px high and under
// the whole row moved right by the solve's amount. `geo` false: its texts and their readbacks alone
void Row(const EmitIn& in, Out& out, bool geo)
{
    const EmitPod& P = in.p;
    const Geometry& g = *in.g;
    const float H = g.H, A = P.A, vis = P.vis, thr = P.thr;
    const ModelView& m = P.m;
    const struct
    {
        float wordA;
        const std::wstring& wordLabel;
        const std::wstring& wordValue;
        uint32_t wordRgb;
    } st{P.st.wordA, in.wordLabel, in.wordValue, P.st.wordRgb};
    const Metrics* mt = in.text;
    {
        const Crown& c = g.crown;
        const float sz = c.sz, lab = c.labPx, a = vis * A, cx = g.cx;
        if (sz > 1)
        {
            float t = 0, b = 0;
            Ink(mt, L"0123456789", sz, t, b);
            const float yD = c.base - b, slot = c.slotK * sz, shift = H <= 800.5f ? std::max(0.0f, c.rowShift) : 0.0f;
            const holofx::Row18 r = holofx::RowPlaces(cx + shift, slot, sz);
            out.speedY = yD, out.speedSize = sz;
            auto& tx = out.list.texts;
            if (m.speed >= 0)
            {
                const std::wstring sp = std::to_wstring(static_cast<int>(m.speed + 0.5f));
                const int n = static_cast<int>(sp.size());
                for (int i = 0; i < n; ++i)
                    AddText(tx, std::wstring(1, sp[n - 1 - i]), holofx::DigitAt(r, i, slot), yD, sz, holo::Argb(hud2kit::kInk, a), hud2kit::Center, "reticle.speed");
            }
            const std::wstring unit = mt && !mt->unit.empty() ? mt->unit : std::wstring(L"m/s");
            Ink(mt, unit, lab, t, b);
            AddText(tx, unit, r.unitX, c.base - b, lab, holo::Argb(holofx::kUnit18, a), hud2kit::Left, "reticle.unit");
            // the throttle number, its right end on the words' place; amber under REV / KILL
            float numLeft = -1;
            {
                const std::wstring tp = Percent(thr) + L"%";
                Ink(mt, tp, lab, t, b);
                const float tw = TextW(mt, tp, lab), yL = c.base - b;
                AddText(tx, tp, r.wordRight, yL, lab, holo::Argb(m.kill || m.reverse ? hud2kit::kAmber : hud2kit::kInk, a), hud2kit::Right, "reticle.throttle");
                numLeft = r.wordRight - tw;
                out.markX0 = numLeft, out.markX1 = r.wordRight;
            }
            if (st.wordA > 0.004f && !st.wordLabel.empty())
            {
                const float wa = a * st.wordA;
                float lt = 0, lb = 0;
                Ink(mt, st.wordLabel, lab, lt, lb);
                const float yL = c.base - lb;
                float xr = numLeft - 0.22f * lab, trk = st.wordValue.empty() ? 0.06f : 0.0f;
                bool showLabel = true, showValue = !st.wordValue.empty();
                uint32_t valueRgb = 0xFFF9D8;
                // the form that fits inside the hull band's inner rim with 4 px: 0 the whole run, 1 the value alone in the
                // word's colour, 2 the throttle number alone
                const float rHullIn = g.R - g.inn, dy = g.cy - (yL + lt), half = rHullIn > dy ? sqrtf(rHullIn * rHullIn - dy * dy) : 0.0f;
                const float room = xr - (cx - half + 4), w100 = TextW(mt, L"100%", lab), lw0 = TextW(mt, st.wordLabel, lab, trk);
                const float full = showValue ? 0.30f * lab + w100 + 0.22f * lab + lw0 : lw0, part = 0.30f * lab + w100;
                const int form = half <= 0 ? 2 : full <= room ? 0 : showValue && part <= room ? 1 : 2;
                showLabel = form == 0, showValue = showValue && form <= 1;
                if (form == 1)
                    valueRgb = st.wordRgb;
                if (showValue)
                {
                    const float gx = xr - 0.10f * lab, hx = floorf(gx), hy0 = yL + lt + 0.08f * lab, hy1 = yL + lb - 0.08f * lab;
                    if (geo)
                        Line(out.list.over, hx, hy0, hx, hy1, Most(1.0f, 0.0012f * H), holo::Argb(holofx::kUnit18, 0.8f * wa));
                    xr -= 0.30f * lab;
                    AddText(tx, st.wordValue, xr, yL, lab, holo::Argb(valueRgb, wa), hud2kit::Right, "reticle.drive");
                    xr -= TextW(mt, st.wordValue, lab) + 0.22f * lab;
                }
                if (showLabel)
                    AddText(tx, st.wordLabel, xr, yL, lab, holo::Argb(st.wordRgb, wa), hud2kit::Right, "reticle.drive", trk);
                out.wordX = r.wordRight, out.wordSize = lab;
            }
        }
    }
}
} // namespace
} // namespace reticleview
