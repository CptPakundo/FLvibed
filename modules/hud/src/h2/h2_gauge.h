// HUD 2's warnings at each gauge (his card of 9 Dec 11:29, "At each gauge"; lane_scratch\gaugewarn\design.md): a warning
// is shown where its state lives, not in a list - the shield failing or down on the arch plate's left half, the hull
// critical on its right half, the cruise disrupted in the arch's word slot (h2_arch12.h; in the alarm red here: "The warning
// is alarm red as usual", OW 9 Dec 11:23), a missile at the threat sphere's place (the element `sphere` below), the zone's
// radiation and a mod's own warning in the Neural Net panel's state rows; only the ANSWER opens a box, on the D-pad cluster,
// and when its call seconds end it closes into the item counts: the arm (or the key row's cell) that answers stays lit while
// the warning holds, amber when that supply is out.
// The beat: every new part's outline beats in the alarm red, brighter and thicker ("Alarm red, beats brighter", OW 9 Dec
// 11:14), on ONE clock (EdgesLook::beatHz, beatLow, beatW), so four warnings beat as one alarm. Nothing is sent for it: the
// outline is kept twice - steady at beatLow in its element's kept block, its brighter copy in ElementOut::beat - and the
// frame draws the copy at the clock's light (h2_frame.cpp Plan; the panels' hit flash's way).
// Several at once: every gauge speaks for itself, nothing over the crown ("A: gauges only", his card of 9 Dec 21:09). Part of
// every edges look; none handed in, nothing here draws and no frame changes.
// The facts: Edges::gauge (h2_edges_model.h), each state's time held, made by GaugeFill from the facts the arch and the
// situation read.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_edges.h"
#include "h2_model.h"
#include "h2_paint.h"
#include "../hud2_bars.h"

#include <cmath>

namespace h2
{
// a share (the shield, the hull) low, with hysteresis (hud2bars' breathing's: on under kOnAt, off only above kOffAt), so a
// value recharging round 25 % does not show and hide the arch's plate - and make its whole block again - frame after frame;
// `was`: last frame's answer. The one threshold of the arch's plate and of the warnings
inline bool ShareLow(const Fact<float>& f, bool was) { return f.Has() && std::isfinite(f.v) && hud2bars::Low(was, f.v); }

// ---- the facts: each lasting state's time held, from the own ship's and the situation's facts (HUD 2's rules after the
// fill: h2_rules.h RulesFill); `c` carries each state's start and the lows' hysteresis from frame to frame
struct GaugeCarry
{
    double at[kGaugeKinds] = {-1, -1, -1, -1, -1};
    bool was[kGaugeKinds] = {};
};
inline void GaugeFill(Model& m, GaugeCarry& c)
{
    const Own& o = m.own;
    const double t = m.given.t;
    // -1 unknown, 0 no, 1 holds
    int now[kGaugeKinds];
    now[kGaugeShield] = ShieldDown(o) || ShareLow(o.shield, c.was[kGaugeShield]) ? 1 : o.shield.IsUnknown() && o.shieldState.IsUnknown() ? -1 : 0;
    now[kGaugeHull] = o.hull.IsUnknown() ? -1 : ShareLow(o.hull, c.was[kGaugeHull]) ? 1 : 0;
    now[kGaugeMissile] = MissileHoming(m.threats) ? 1 : 0; // (the list the sphere's missiles are drawn from: never one without the other)
    now[kGaugeDisrupted] = o.engine.IsUnknown() ? -1 : o.engine.Has() && o.engine.v == kEngDisrupted ? 1 : 0;
    const Fact<bool>& rad = m.edges.nn.radiation;
    now[kGaugeRadiation] = rad.IsUnknown() ? -1 : rad.Has() && rad.v ? 1 : 0;
    for (int i = 0; i < kGaugeKinds; ++i)
    {
        Fact<float>& f = m.edges.gauge[i].since;
        if (now[i] < 0)
        {
            f.Clear(), c.was[i] = false;
            continue;
        }
        if (now[i] == 0)
        {
            f.SetNone(), c.was[i] = false;
            continue;
        }
        if (!c.was[i] || c.at[i] > t)
            c.at[i] = t;
        c.was[i] = true;
        f.Set(static_cast<float>(t - c.at[i]));
    }
}

// the states this frame as the look reads them: each held, new (held under the call seconds); no look: none
struct GaugeNow
{
    bool held[kGaugeKinds] = {}, fresh[kGaugeKinds] = {};
    bool down = false; // the shield is down (not only failing): SHIELDS DOWN, the arch's own beating word
};
GaugeNow GaugeNowOf(const Model& m, const EdgesLook* k);
// what the parts drawn from it depend on (in their kept blocks' keys)
void GaugeKeys(const GaugeNow& g, Hash& k);
// the supply that answers a warning (0 nanobots, 1 batteries, 2 countermeasures; -1 none)
inline int GaugeSupplyOf(int kind) { return kind == kGaugeHull ? 0 : kind == kGaugeShield ? 1 : kind == kGaugeMissile ? 2 : -1; }

// ---- the warnings' pictures: the game's own artwork (the install's alert images, EdgesLook::alert's art ids), drawn by the
// painter in HoloHUD's form (Painter::Pic: its light as ink in the warning's colour, its glow), as the radiation's sign
enum AlertArt : int
{
    kArtMissile = 21, // DATA\INTERFACE\HUD\hud_missilealert.3db (the game's missile alert)
    kArtRadiation,    // hud_radiationalert.3db (its radiation alert)
    kArtShield = 24,  // hud_shieldgaugeicon.3db (its shield gauge's ship in two rings)
    kArtHull          // hud_repairactivate.3db (its repair button's wrench: the install has no hull warning of its own)
};
// the host's reading (archlook.cpp): an image of the install's (top-down 0xAARRGGBB) as the painter's picture: its lit part
// alone, centred in a dark border (the painter fades a picture's outer eighth: an alert's ring reaches its edge;
// Picture::lit says how much of the side it covers). False: no light in it
bool AlertPicture(const std::vector<uint32_t>& argb, int w, int h, Picture& out);
// a warning's mark round (x, y), `s` px across, in `fam`: the install's picture `id` (FrameIn::pictures), its lit part `s`
// across; none handed in: the base look's warning triangle in lines. `tint` (0xRRGGBB): the colour the game's draw adds to it (a mod's
// alert: ModWarning::tint), worn by a picture of one colour whose material takes it (Picture::tinted), our line round it as ever
struct FrameIn;
void AlertMark(Painter& q, const FrameIn& in, int id, float x, float y, float s, int fam, const uint32_t* tint = nullptr);

// ---- the beat
// its light now (1 at its peak .. 0), smooth on the frame's clock; still (the look's beat off, or nothing may move: the
// light's moment, h2_life.h LifeNow::moves): 1
float BeatLight(const Model& m, const LifeNow& life, const EdgesLook* k, double ago = 0); // (`ago` s before now)
// an outline of a warning, in its element's chrome pass: `lk`'s frame colour, `w` u wide at light `a`; `beats` (a new one):
// steady at the beat's low light, and its brighter, thicker copy into ElementOut::beat; `held` (0 .. 1): the beat stopped at that light,
// the copy with the steady line in the element's own list
void BeatLine(Ctx& c, const Look& lk, const std::vector<P>& pts, bool closed, float w, float a, bool beats, const EdgesLook& k, float held = -1);
// ... one part of it into a list of the caller's, its colours running across `box` (a warning that moves: each part a slot,
// the copy's light BeatLight): the steady line, or the `copy`
void BeatPart(Ctx& c, Lists& into, const Element& box, const Look& lk, const std::vector<P>& pts, bool closed, float w, float a, bool beats, bool copy,
              const EdgesLook& k);
// the look with its frame colour the one alarm red (kAlarmRed), or the used-up amber
Look GaugeAlarm(const Painter& p);
Look GaugeAmber(const Painter& p);

// ---- the arch (h2_arch.cpp)
// the plate's places (h2_arch.cpp PlateOf: its circle, half height, text size, the values' gap from the middle, the
// "100%" width and the names' gap, its ends' angles, the chamfer); shown: drawn this frame (PlateShown and big enough)
struct GaugePlateAt
{
    bool shown = false;
    float cx = 0, cy = 0, rM = 0, hh = 0, nsz = 0, mid = 0, wv = 0, gapw = 0, ta = 0, tb = 0, ch = 0;
    P At(float s) const { return {cx + rM * sinf(s / rM), cy - rM * cosf(s / rM)}; } // (h2_arch.cpp PlateGeo's)
};
// a half the warning lights (0 the shield's, left; 1 the hull's, right)
inline bool GaugeHalfLit(const GaugeNow& g, int half) { return g.held[half ? kGaugeHull : kGaugeShield]; }
// the plate's outline while a warning lights a half (its chrome): the half not lit its own closed outline, the hairline its
// shared cut; a lit half none (its two arcs are the alarm's, GaugePaintArch). In place of the one closed outline
void GaugePlateOutline(Ctx& c, const GaugeNow& g, const GaugePlateAt& q);
// the lit halves' two arcs with their name (the chrome; new: on the beat) and value (a live slot) in the alarm red
void GaugePaintArch(Ctx& c, const GaugeNow& g, const EdgesLook& k, const GaugePlateAt& q);

// ---- the item counts (h2_panels_pad.cpp PaintPad calls it per arm, or per cell of the keys' row): 0 its supply answers no
// held warning; 1 held (steady); 2 new (on the beat); `out` the supply used up (0) or not fitted (-1): amber
int GaugeArm(const Model& m, const EdgesLook* k, int supply, bool& out);
// its lasting-state form round the mark and count (`x0`..`y1`, px): two short lit lines, over and under, in the alarm red
// (amber when out); in the pad's chrome pass
void PaintGaugeArm(Ctx& c, float x0, float y0, float x1, float y1, int state, bool out);
// the pad's kept key for these (each arm's state, its supply out)
void GaugePadKeys(const Model& m, const EdgesLook* look, Hash& k);
} // namespace h2
