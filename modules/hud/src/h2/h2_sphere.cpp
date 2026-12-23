// HUD 2's threat sphere (h2_sphere.h). Cost (the 3 Dec rule): every part of it is a live slot painted once round 0, 0 and
// drawn standing at its pose (h2_frame.h Slot::pose), so a mark that moves, turns or grows sends its six numbers; it is
// painted again only when what it says changes. What fades or beats is its slot's light. Nothing of it is in the kept block.
#include "h2_sphere.h"

#include "../holo_fx.h"
#include "h2_gauge.h"
#include "h2_house.h"
#include "h2_kinds.h"
#include "h2_lookfile.h"
#include "h2_sense.h"
#include "h2_spherefire.h"
#include "h2_threatmark.h"
#include "ui/ease.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace h2
{
namespace lf = lookfile;
namespace
{
constexpr float kPi = 3.14159265f, kRad = kPi / 180;

// its own families' ends (the others: h2_lookfile.h): a place or size in the screen's height, half of it; a share of another of
// its sizes, four times that; metres, past any ship's guns and missiles; the marks' loudness together, as many marks in full as
// a fight has
constexpr float kPlace = 0.5f, kTimes = 4, kFar = 50000, kShips = 50;
constexpr lf::Field<SphereLook> kSets[] = {
    // the place
    lf::Number<&SphereLook::shellGap>("shell_gap", "x H", 0, kPlace),
    lf::Number<&SphereLook::stageGap>("stage_gap", "x H", 0, kPlace),
    lf::Number<&SphereLook::globeR>("globe_r", "x H", 0.04f, kPlace),
    lf::Number<&SphereLook::hullK>("hull_k", "", 0.1f, kTimes),
    lf::Number<&SphereLook::shellLeast>("shell_least", "x H", 0.02f, kPlace),
    lf::Number<&SphereLook::flat>("flat", "", 0.1f, 1),
    lf::Number<&SphereLook::bigR>("big_r", "x H", 0.05f, kPlace),
    lf::Number<&SphereLook::bigHold>("big_hold", "x H", 0, kPlace),
    lf::Number<&SphereLook::lift>("lift", "deg", 0, 89),
    lf::Number<&SphereLook::depth>("depth", "", 0, 0.7f),
    lf::Number<&SphereLook::depthG>("depth_globe", "", 0, 0.7f),
    lf::Flag<&SphereLook::eyeEach>("eye_each"),
    lf::Number<&SphereLook::bedA>("bed_a", "", 0, 1),
    lf::Number<&SphereLook::bedR>("bed_r", "", 0.5f, kTimes),
    lf::Number<&SphereLook::ringA>("ring_a", "", 0, 1),
    lf::Number<&SphereLook::equatorA>("equator_a", "", 0, 1),
    lf::Number<&SphereLook::ringW>("ring_w", "u", 0, lf::kThick),
    lf::Number<&SphereLook::equatorW>("equator_w", "u", 0, lf::kThick),
    lf::Number<&SphereLook::rimPx>("rim_px", "px", 1, lf::kFloorPx),
    lf::Number<&SphereLook::markU>("mark_u", "", 0.3f, kTimes),
    lf::Number<&SphereLook::globeMarkU>("globe_mark_u", "", 0.3f, kTimes),
    // how urgent, how loud
    lf::Number<&SphereLook::nearUrg>("near_urg", "", 0, 1),
    lf::Number<&SphereLook::aims>("aims", "", 0, 1),
    lf::Number<&SphereLook::aimsNear>("aims_near", "", 0, 1),
    lf::Number<&SphereLook::fires>("fires", "", 0, 1),
    lf::Number<&SphereLook::firesNear>("fires_near", "", 0, 1),
    lf::Number<&SphereLook::launched>("launched", "", 0, 1),
    lf::Number<&SphereLook::nearLeast>("near_least", "m", 0, kFar),
    lf::Number<&SphereLook::seen>("seen", "", 0, 1),
    lf::Number<&SphereLook::seenYaw>("seen_yaw", "deg", 0, 180),
    lf::Number<&SphereLook::seenPitch>("seen_pitch", "deg", 0, 90),
    lf::Number<&SphereLook::budget>("budget", "", 1, kShips),
    lf::Number<&SphereLook::least>("least", "", 0, 1),
    lf::Number<&SphereLook::floorU>("floor_u", "", 0.01f, 1),
    lf::Above<&SphereLook::rise>("rise", "s", 0, lf::kEaseS),
    lf::Above<&SphereLook::fall>("fall", "s", 0, lf::kEaseS),
    // a threat's mark and its cues
    lf::Number<&SphereLook::modelBase>("model_base", "x H", 0.01f, kPlace),
    lf::Number<&SphereLook::modelLeast>("model_least", "x H", 0.01f, kPlace),
    lf::Number<&SphereLook::modelMost>("model_most", "x H", 0.01f, kPlace),
    lf::Number<&SphereLook::modelPx>("model_px", "px", 1, lf::kFloorPx),
    lf::Number<&SphereLook::modelBaseG>("model_base_globe", "x H", 0.01f, kPlace),
    lf::Number<&SphereLook::modelMostG>("model_most_globe", "x H", 0.01f, kPlace),
    lf::Number<&SphereLook::modelPxG>("model_px_globe", "px", 1, lf::kFloorPx),
    lf::Number<&SphereLook::sizeL0>("size_l0", "", 0.1f, kTimes),
    lf::Number<&SphereLook::sizeL1>("size_l1", "", 0, kTimes),
    lf::Number<&SphereLook::modelA>("model_a", "", 0, 1),
    lf::Number<&SphereLook::nearPow>("near_pow", "", 0, 2),
    lf::Number<&SphereLook::nearMost>("near_most", "", 1, 4),
    lf::Number<&SphereLook::sizeNear>("size_near", "m", 10, kFar),
    lf::Number<&SphereLook::sizeEdge>("size_edge", "px", 0, lf::kFloorPx),
    lf::Number<&SphereLook::sizeBend>("size_bend", "", 0.25f, kTimes),
    lf::Number<&SphereLook::liveFill>("live_fill", "", 1, 3),
    lf::Number<&SphereLook::back>("back", "", 0, 1),
    lf::Number<&SphereLook::quiet>("quiet", "s", 0, lf::kEaseS),
    lf::Number<&SphereLook::aimDeg>("aim_deg", "deg", 0, 90),
    lf::Number<&SphereLook::tick>("tick", "", 0, kTimes),
    lf::Number<&SphereLook::reachA>("reach_a", "", 0, 1),
    lf::Number<&SphereLook::stalkA0>("stalk_a0", "", 0, 1),
    lf::Number<&SphereLook::stalkA1>("stalk_a1", "", 0, 1),
    lf::Number<&SphereLook::foot>("foot", "u", 0, lf::kSize),
    lf::Number<&SphereLook::footPx>("foot_px", "px", 1, lf::kFloorPx),
    lf::Number<&SphereLook::levelA>("level_a", "", 0, 1),
    lf::Number<&SphereLook::levelIn>("level_in", "", 0.1f, 1),
    lf::Number<&SphereLook::levelInA>("level_in_a", "", 0, 1),
    lf::Number<&SphereLook::levelW>("level_w", "u", 0, lf::kThick),
    lf::Number<&SphereLook::levelStep>("level_step", "deg", 1, 10),
    lf::Number<&SphereLook::footRing>("foot_ring", "", 0, 1),
    lf::Number<&SphereLook::footW>("foot_w", "u", 0, lf::kThick),
    lf::Number<&SphereLook::footDash>("foot_dash", "", 0, 18),
    lf::Above<&SphereLook::hitHold>("hit_hold", "s", 0, lf::kEaseS),
    lf::Above<&SphereLook::flashS>("flash_s", "s", 0, lf::kEaseS),
    lf::Above<&SphereLook::launchS>("launch_s", "s", 0, lf::kEaseS),
    lf::Above<&SphereLook::moveS>("move_s", "s", 0, lf::kEaseS),
    // the ring
    lf::Number<&SphereLook::arcSpan>("arc_span", "deg", 5, lf::kTurn),
    lf::Number<&SphereLook::arcW>("arc_w", "u", 0.5f, lf::kThick),
    lf::Number<&SphereLook::arcCore>("arc_core", "", 0, kTimes),
    lf::Number<&SphereLook::arcHold>("arc_hold", "deg", 1, 180),
    lf::Number<&SphereLook::hitW>("hit_w", "u", 0.5f, lf::kThick),
    lf::Number<&SphereLook::hitWPx>("hit_w_px", "px", 1, lf::kFloorPx),
    lf::Number<&SphereLook::tailSpan>("tail_span", "deg", 5, lf::kTurn),
    lf::Number<&SphereLook::tailW>("tail_w", "u", 0.5f, lf::kThick),
    lf::Above<&SphereLook::hitS>("hit_s", "s", 0, lf::kEaseS),
    lf::Number<&SphereLook::hitFull>("hit_full", "s", 0, lf::kEaseS),
    lf::Number<&SphereLook::hitSame>("hit_same", "deg", 0, 180),
    // the shots
    lf::Number<&SphereLook::shotCap>("shot_cap", "", 0, 200),
    lf::Number<&SphereLook::shotCapGlobe>("shot_cap_globe", "", 0, 200),
    lf::Number<&SphereLook::shotOwner>("shot_owner", "", 1, 200),
    lf::Number<&SphereLook::hullLine>("hull_line", "", 0, 1),
    lf::Number<&SphereLook::hullLineGlobe>("hull_line_globe", "", 0, 1),
    lf::Number<&SphereLook::nearA>("near_a", "", 0, 1),
    lf::Number<&SphereLook::wideA>("wide_a", "", 0, 1),
    lf::Above<&SphereLook::pastOut>("past_out", "", 0, kTimes),
    lf::Number<&SphereLook::boltL0>("bolt_l0", "x H", 0, kPlace),
    lf::Number<&SphereLook::boltL1>("bolt_l1", "x H", 0, kPlace),
    lf::Number<&SphereLook::boltPx>("bolt_px", "px", 1, lf::kFloorPx),
    lf::Number<&SphereLook::boltW0>("bolt_w0", "x H", 0, kPlace),
    lf::Number<&SphereLook::boltW1>("bolt_w1", "x H", 0, kPlace),
    lf::Number<&SphereLook::boltWPx>("bolt_w_px", "px", 1, lf::kFloorPx),
    lf::Above<&SphereLook::heavy>("heavy", "", 0, 1000),
    lf::Number<&SphereLook::sparkH>("spark_h", "x H", 0, kPlace),
    lf::Above<&SphereLook::sparkS>("spark_s", "s", 0, lf::kEaseS),
    lf::Number<&SphereLook::headH>("head_h", "x H", 0.005f, kPlace),
    lf::Number<&SphereLook::headGlobe>("head_globe", "", 0.1f, kTimes),
    lf::Number<&SphereLook::headOut>("head_out", "", 0.5f, kTimes),
    lf::Above<&SphereLook::pingK>("ping_k", "", 0, 1),
    lf::Number<&SphereLook::pingLeast>("ping_least", "s", 1 / lf::kBeatHz, lf::kEaseS),
    lf::Number<&SphereLook::pingMost>("ping_most", "s", 1 / lf::kBeatHz, lf::kEaseS),
    lf::Number<&SphereLook::pingLow>("ping_low", "", 0, 1),
    lf::Above<&SphereLook::pingDecay>("ping_decay", "", 0, kTimes),
    lf::Number<&SphereLook::pingRing>("ping_ring", "", 1, kTimes),
    lf::Above<&SphereLook::pingRingS>("ping_ring_s", "", 0, 1),
    lf::Number<&SphereLook::pingNow>("ping_now", "s", 0, lf::kEaseS),
    // the scope in the contact list's panel
    lf::Number<&SphereLook::scopeR>("scope_r", "x H", 0.03f, kPlace),
    // closing and leaving
    lf::Number<&SphereLook::rate>("rate", "", 0, 1),
    lf::Number<&SphereLook::rateLeast>("rate_least", "m/s", 0, 1000),
    lf::Number<&SphereLook::rateOff>("rate_off", "m/s", 0, 1000),
    lf::Number<&SphereLook::rateFast>("rate_fast", "m/s", 0, 5000),
    lf::Number<&SphereLook::rateH>("rate_h", "", 0.02f, 1),
    lf::Number<&SphereLook::ratePx>("rate_px", "px", 1, lf::kFloorPx),
    lf::Number<&SphereLook::rateIn>("rate_in", "", 0, 1),
    lf::Number<&SphereLook::rateOut>("rate_out", "", 0, 1),
    lf::Above<&SphereLook::rateS>("rate_s", "s", 0, lf::kEaseS),
    lf::Number<&SphereLook::rateTickUnder>("rate_tick_under", "px", 0, 200),
    lf::Number<&SphereLook::rateTick>("rate_tick", "px", 2, 40),
    lf::Number<&SphereLook::rateHot>("rate_hot", "", 0, 1),
    lf::Number<&SphereLook::rateStalk>("rate_stalk", "", 0, 1),
};
bool ReadSet(SphereLook& k, const lf::Cells& c, std::string& why) { return lf::Set(kSets, k, c, 2, why); }
constexpr lf::Row<SphereLook> kLookRows[] = {{"set", "set key name value", 4, 4, 3, ReadSet}};

// (the scope's marks at the HUD size's scale, as its globe: SphereLook::scopeK)
float MarkU(const SphereLook& k, float hudU, bool globe) { return hudU * k.markU * (globe ? k.globeMarkU : 1.0f) * (k.scope ? k.scopeK : 1.0f); }
float Clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v == v ? v : 0; }
float Step(float v, float q) { return roundf(v / q) * q + 0.0f; } // (+ 0: never a minus zero, which a key reads as a change)
// a length its shape is painted at: one of ten to the double, its pose making up the rest (3 % at most)
float Grid(float v) { return exp2f(roundf(log2f(std::max(1.0f, v)) * 10) / 10); }
// a line `w` px wide shrunk by `share`: at its width whole, else in quarter pixels (few painted widths), never under one; under one
// pixel the light makes up the rest (a thin line's ink is its width times its light)
struct Thin
{
    float w = 1, light = 1;
};
Thin Shrunk(float w, float share)
{
    const float n = w * Clamp01(share);
    if (!(n < w))
        return {w, 1};
    const float q = std::min(w, std::max(1.0f, Step(n, 0.25f)));
    return {q, std::min(1.0f, n / q)};
}
float Ease(float dt, float s) { return 1 - expf(-dt / s); }
bool Is(const Fact<bool>& f) { return f.Has() && f.v; }
bool Placed(const Fact<float>& yaw, const Fact<float>& pitch) { return yaw.Has() && pitch.Has() && std::isfinite(yaw.v) && std::isfinite(pitch.v); }
float Dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float YawOf(const V3& v) { return atan2f(v.x, v.z) / kRad; }
float PitchOf(const V3& v) { return asinf(std::max(-1.0f, std::min(1.0f, v.y))) / kRad; }
// a place or a way of the facts as a direction one long, and how long it was; 0: not read, or no way at all
float WayOf(const Vec3& v, V3& out)
{
    if (!v.x.Has() || !v.y.Has() || !v.z.Has())
        return 0;
    const float n = sqrtf(v.x.v * v.x.v + v.y.v * v.y.v + v.z.v * v.z.v);
    if (!(n > 1e-3f) || !std::isfinite(n))
        return 0;
    return out = {v.x.v / n, v.y.v / n, v.z.v / n}, n;
}

// a threat this frame: its body, where it is and how far off its surface (m), its missiles homing on us, whether it hits us now
struct Foe
{
    const ThreatBody* b = nullptr;
    V3 dir;
    float far = 0, d = 0; // (m: off its surface; its centre's)
    int missiles = 0;
    bool hits = false;
};
struct Shooter // who has a shot in the air
{
    uint32_t id = 0;
    int missiles = 0;
};
// what a threat's mark carries from frame to frame
struct Mark
{
    uint32_t id = 0;
    bool live = false;
    float L = 0;    // its loudness, eased
    float side = 0; // how far it stands aside, in a crowd or off the crosshair's block (px), eased
    double hit = -1e9, launch = -1e9, deed = -1e9;
    float big = 0; // its last hit's strength
    int missiles = 0;
    bool own = false; // it stood in its own place last frame, not aside
    int face = -1;    // the face its picture showed last (ThreatMark::Face)
    // closing or leaving (SphereLook::rate): +1 it closes, +2 fast, -1 it leaves, -2 fast, 0 it holds or is unread; its range rate
    // (m/s, positive closing) and whether that was read
    int way = 0;
    float rate = 0;
    bool rateRead = false;
    float cue = 0; // how much of that read's room the mark leaves (0 .. 1), eased
};
// A threat's range rate to the own ship (m/s, positive: closing): the game's own read of it where the contact list has one for
// its id (Contact::closing: rangerate::FromVelocity of both ships' physics velocities, threat_model.h), else how it moves against
// us along the way to it (ThreatBody::vel, against the ship's own; `dir` the way to it, one long). False: neither read
bool RangeRate(const Model& m, const ThreatBody& b, const V3& dir, float& rate)
{
    for (const Contact& c : m.contacts)
        if (c.id.Has() && b.id.Has() && c.id.v == b.id.v && c.closing.Has() && std::isfinite(c.closing.v))
            return rate = c.closing.v, true;
    if (!b.vel.x.Has() || !b.vel.y.Has() || !b.vel.z.Has())
        return false;
    rate = -(b.vel.x.v * dir.x + b.vel.y.v * dir.y + b.vel.z.v * dir.z);
    return std::isfinite(rate);
}
// a small circle on the ship's level as the eye sees it there: an ellipse, its long half axis (px for one unit of the level), its
// short one of that and the long one's turn on the screen (radians, clockwise from right)
struct Ring
{
    float rx = 0, k = 1, turn = 0;
};
// ... from the level's two ways seen there (px for one unit along the ship's right, along its ahead): the long and short axes of
// the circle they carry (the eigen axes of a a' + b b')
Ring RingOf(const P& a, const P& b)
{
    const float xx = a.x * a.x + b.x * b.x, xy = a.x * a.y + b.x * b.y, yy = a.y * a.y + b.y * b.y;
    const float mid = (xx + yy) / 2, half = sqrtf((xx - yy) * (xx - yy) / 4 + xy * xy);
    Ring r;
    r.rx = sqrtf(std::max(0.0f, mid + half));
    r.k = r.rx > 1e-4f ? sqrtf(std::max(0.0f, mid - half)) / r.rx : 1;
    r.turn = 0.5f * atan2f(2 * xy, xx - yy);
    return r;
}

// a threat's mark this frame, as it is drawn (px)
struct Spot
{
    ThreatMark m;
    V3 dir;          // its way from us
    P tip, in, foot; // its shell's point, the way from there to the ship (one long), its foot on the ship's level
    float L = 0, back = 1;
    bool reach = false, target = false, aimed = false;
    int way = 0;         // closing or leaving (Mark::way)
    bool hostile = true; // (its side unread: hostile, as its live picture's colour, SeatAsk)
    Ring ground;         // its own ring on the ship's level, round its foot (px, before footRing's size: one unit of the level)
    // what the size by distance left of its length (FarLength's share; 1 in the globe): its stalk and its ring on the level
    // shrink by it too (OW 1915 "Shrink with it")
    float shrink = 1;
    float side = 0;     // stood aside by this
    bool first = false; // others stood aside for it
    // all it may draw lies this far round its middle: its bracket's corners, the reach's ring - whether lit or not, so a cue never
    // moves it
    float Round(float u) const { return 0.88f * m.len + 5 * u; }
    // where its picture is (it stands outside its point), `aside` across its way in
    P Middle(float aside) const { return {tip.x - in.x * m.len / 2 - in.y * aside, tip.y - in.y * m.len / 2 + in.x * aside}; }
};
// a mark's closing / leaving read (SphereLook::rate): its chevrons' size and where they lie outside a mark `len` long - the one
// answer of what measures which reads would mix and of what paints them
struct RateRead
{
    bool tick = false;                    // a far ship's: one thin pointed tick, never larger than the ship
    int count = 1;                        // two when fast
    float h = 0, pitch = 0, run = 0, from = 0; // half height, a step, the march's length, its start out from the mark's middle
    P Middle(const Spot& s) const { return {s.m.at.x - s.in.x * (from + run / 2), s.m.at.y - s.in.y * (from + run / 2)}; }
    float Round() const { return run / 2 + h; }
};
RateRead RateOf(const SphereLook& k, float len, float u, int way)
{
    RateRead g;
    g.tick = len < k.rateTickUnder * u;
    g.count = !g.tick && (way > 1 || way < -1) ? 2 : 1;
    g.h = g.tick ? std::max(2.0f, 0.5f * k.rateTick * u) : std::max(k.ratePx, k.rateH * len);
    g.pitch = (g.tick ? 2.0f : 1.25f) * g.h, g.run = g.pitch * static_cast<float>(g.count);
    g.from = 0.56f * len + 0.6f * g.h + 2 * u; // (clear of the mark, of its reach's ring and its bracket's corner)
    return g;
}
// where an arc stands on the ring (degrees from up, clockwise): painted at `at`, its pose turning it `by` from there
struct Side
{
    float at = 0, by = 0;
};
// ... for a bearing: a ring seen as a circle turns any arc by the pose alone, so every one is painted at its top; on one seen
// aslant a stroke turned far would bend, so it is painted at the nearest of steps `hold` degrees either way
Side SideAt(float deg, float ringK, float hold)
{
    const float at = ringK < 1 ? Step(deg, 2 * hold) : 0;
    return {at, remainderf(deg - at, 360)};
}
// a panel's outline with the gap round it
struct Box
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool Meets(const P& p, float by) const { return p.x > x0 - by && p.x < x1 + by && p.y > y0 - by && p.y < y1 + by; }
    // how far `p`, going along `way`, has to go until it stands `by` clear
    float Past(const P& p, const P& way, float by) const
    {
        auto out = [&](float at, float go, float lo, float hi) { return go > 0 ? (hi + by - at) / go : go < 0 ? (lo - by - at) / go : 1e9f; };
        return std::min(out(p.x, way.x, x0, x1), out(p.y, way.y, y0, y1));
    }
    bool Crossed(const P& a, const P& b) const // the line from a to b enters it
    {
        float from = 0, to = 1;
        auto cut = [&](float at, float go, float lo, float hi) {
            if (go == 0)
                return at > lo && at < hi;
            const float s = (lo - at) / go, e = (hi - at) / go;
            from = std::max(from, std::min(s, e)), to = std::min(to, std::max(s, e));
            return from < to;
        };
        return cut(a.x, b.x - a.x, x0, x1) && cut(a.y, b.y - a.y, y0, y1);
    }
    // a circle's middle moved until it stands clear: straight away from the box's nearest point; its middle inside: out by
    // the nearer of the two sides that face the screen's middle
    bool PushOff(P& c, float r, float W, float H) const
    {
        const P n{std::min(std::max(c.x, x0), x1), std::min(std::max(c.y, y0), y1)};
        const float dx = c.x - n.x, dy = c.y - n.y, d = hypotf(dx, dy);
        if (d >= r - 0.01f)
            return false;
        if (d > 0)
            return c = {n.x + dx / d * r, n.y + dy / d * r}, true;
        const float x = x0 + x1 > W ? x0 - r : x1 + r, y = y0 + y1 > H ? y0 - r : y1 + r;
        if (fabsf(x - c.x) < fabsf(y - c.y))
            c.x = x;
        else
            c.y = y;
        return true;
    }
};
struct HitArc
{
    double at = 0;
    float yaw = 0, pitch = 0;
    Side side;
    float big = 0; // its strength, by what its frame's falls took together (holo_fx.h HitStrength: the arch's)
};
// the light of a side's hit at the clock `t`: full, then gone; nothing moving (the light's moment, h2_life.h): still
float HitLight(const SphereLook& k, const HitArc& a, double t, const LifeNow& life)
{
    const float age = static_cast<float>(t - a.at);
    return !life.moves ? 0.7f : Clamp01(1 - (age - k.hitFull) / std::max(0.01f, k.hitS - k.hitFull));
}
HitArc* SideOf(std::vector<HitArc>& hits, float yaw, float same)
{
    for (HitArc& x : hits)
        if (fabsf(remainderf(x.yaw - yaw, 360)) < same)
            return &x;
    return nullptr;
}
struct Drawn // a spot while its place is sought
{
    Spot s;
    Mark* k = nullptr;
    float rank = 0;
};
struct Run // a stretch of the ring: one missile's arc, or several that meet
{
    float from = 0, to = 0; // (degrees, as they truly stand)
};
struct Arc // ... as it is drawn
{
    Side side; // its middle's
    float span = 0;
};
struct SphereState : SphereAt
{
    bool globe = false;
    // in the contact list's panel (SphereLook::scope, as MeasureSphere placed it: with no room there it stands round the ship)
    bool scope = false;
    float room[4] = {};        // ... its room there (px: left, top, right, foot; ScopeStands)
    double scopeFrom = -1e300; // since when the scope has its room in the list's panel (none: not now)
    double asked = -1e300;     // when it was last measured: the HUD's first frame, or its first after a while, has no glide to wait for
    double t = -1;
    std::vector<Shooter> shooters; // (these five this frame's alone, kept for their room: nothing is allocated in a fight that stands)
    std::vector<Foe> foes;
    std::vector<float> urgent, loud;
    std::vector<Drawn> drawn;
    std::vector<Mark> marks;
    std::vector<Spot> spots; // the most urgent first
    std::vector<HitArc> hits;
    std::vector<Run> runs;   // the missiles'
    std::vector<Arc> arcs;
    Box inside; // the scope's: what every mark of it stays in - the panel's outline, down to the list's first ink (SolvePlace)
    std::vector<Box> panels; // what nothing of it crosses
    std::vector<Box> moving; // what moves with the cursor (the crosshair's weapon block): marks stand aside off it, the circle stays
    bool whole = false, fresh = false; // a missile with no place: the whole ring (never a guessed side); it is new
    bool tail = false;
    Side tailSide;
    float beat = 1; // the new warnings' beat (h2_gauge.h BeatLight)
    uint64_t lookKey = 0;
    SphereFire fire;
    std::vector<FireMark> fireMarks;
    // the world pass's (SphereWorld; HUD frame numbers, FrameIn::frameNo): the place it solved for its frame, the hoops' slots as a
    // frame painted them (each one's key, its Grid radius, the pitch and share it was painted at), the measure's unit and screen
    uint32_t placedFor = 0, hoopsAt = 0;
    struct Hoop
    {
        uint64_t key = 0;
        float r0 = 0, p0 = 0, share = 0;
    } hoops[2];
    int nHoops = 0;
    float hudU = 0, W = 0, H = 0;

    float Deg(const V3& v) const // ... its bearing on the ring (along the line of sight: the ring's foot)
    {
        const V3 s = Seen(v);
        return hypotf(s.x, s.y) > 0.05f ? atan2f(s.x * ringK, -s.y) / kRad : 180.0f;
    }
};

float Urgency(const SphereLook& k, const Foe& f, const Mark& m, double t, float nearM)
{
    const float close = Clamp01((nearM - f.far) / std::max(1.0f, nearM - k.nearLeast));
    float v = k.nearUrg * close;
    if (Is(f.b->aims))
        v = std::max(v, k.aims + k.aimsNear * close);
    if (Is(f.b->firing))
        v = std::max(v, k.fires + k.firesNear * close);
    if (f.missiles > 0)
        v = std::max(v, k.launched);
    if (t - m.hit < k.hitHold)
        v = 1;
    return fabsf(YawOf(f.dir)) < k.seenYaw && fabsf(PitchOf(f.dir)) < k.seenPitch ? v * k.seen : v;
}

// each mark's loudness: its urgency over the greatest (never under the floor), the contrast raised until the sum is in the budget
void Loudness(const SphereLook& k, const std::vector<float>& u, std::vector<float>& L)
{
    float most = k.floorU;
    for (float v : u)
        most = std::max(most, v);
    L.resize(u.size());
    for (float p = 1; p < 9; p += 0.5f)
    {
        float sum = 0;
        for (size_t i = 0; i < u.size(); ++i)
            L[i] = std::max(k.least, powf(u[i] / most, p)), sum += L[i];
        if (sum <= k.budget)
            break;
    }
}

// the threat itself as its mark shows it: what it is, how it lies, how long it is at rest
ThreatMark MarkOf(const SphereLook& k, const ThreatBody& b, const Eye& eye, bool globe, float H)
{
    ThreatMark m;
    m.id = b.id.v, m.arch = b.arch.Has() ? b.arch.v : 0, m.ship = !b.ship.Has() || b.ship.v, m.eye = eye;
    m.posed = WayOf(b.nose, m.nose) > 0.5f && WayOf(b.up, m.up) > 0.5f;
    const float radius = b.radius.Has() && b.radius.v > 0 ? b.radius.v : 12;
    const float panel = globe && k.scope ? k.scopeR * k.scopeK / k.globeR : 1.0f; // (the scope's globe: its marks as much smaller as it is)
    const float law = (globe ? k.modelBaseG : k.modelBase) * powf(radius / 12, 0.30f);
    m.rest = std::max(std::min(std::max(law, globe ? 0.0f : k.modelLeast), globe ? k.modelMostG : k.modelMost) * H * panel, globe ? k.modelPxG : k.modelPx);
    m.rgb = SitEnds(kSitDanger)[0] & 0xFFFFFF;
    return m;
}

// a mark's length `len` (px) as far off as its threat is (m off its surface) against the game's contact range for it (`edge`, m
// off its surface): SphereLook::sizeNear .. sizeBend's rule
float FarLength(const SphereLook& k, float len, float far, float edge)
{
    if (!(k.sizeEdge > 0) || !(far > k.sizeNear) || !(len > k.sizeEdge))
        return len;
    const float span = logf(std::max(edge, k.sizeNear) / k.sizeNear); // (an edge at the near end or inside it: the edge's size at once)
    const float s = span > 0 ? std::min(1.0f, logf(far / k.sizeNear) / span) : 1.0f;
    return len * powf(k.sizeEdge / len, powf(s, k.sizeBend));
}

Look OneColour(const Painter& p, uint32_t a, uint32_t b)
{
    Look lk = p.LookOf();
    lk.fam[kFamFrame][0] = a, lk.fam[kFamFrame][1] = b;
    return lk;
}
// a ring's points, its first one again at its end
std::vector<P> Circle(P c, float rx, float ry, int n)
{
    std::vector<P> r;
    for (int i = 0; i <= n; ++i)
        r.push_back({c.x + rx * sinf(2 * kPi * i / n), c.y - ry * cosf(2 * kPi * i / n)});
    return r;
}
P Toward(const P& a, const P& b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }
// the cues round a mark `len` long: we are in its gun reach (a ring), the player's target (a white bracket behind it)
void PaintCues(Painter& q, float reach, bool target, float len, float u, Lists& o)
{
    if (reach > 0)
        q.SoftLine(Circle({}, 0.66f * len, 0.66f * len, 14), 0, std::max(1.5f, 1.2f * u), kFamFrame, 0.25f, reach, o.v[kLInk]);
    if (!target)
        return;
    const float b = 0.62f * len + 3 * u, arm = 0.40f * len, lw = std::max(2.0f, 2.2f * u);
    for (const float side : {-1.0f, 1.0f})
    {
        const std::vector<P> pts{{side * (b - arm), -b}, {side * b, -b}, {side * b, b}, {side * (b - arm), b}};
        q.SoftLine(pts, 0, lw + std::max(1.5f, 1.5f * u), kColDark, 0, 0.54f, o.v[kLDim]); // (its dark line: OW 1171 "+ fix cues")
        q.SoftLine(pts, 0, lw, kColWhite, 0, 0.90f, o.v[kLInk]);
    }
}
// the eye's right and up in the ship's frame, the ship's up upright (Eye::roll 0); straight above or below: ahead is up
void EyeAxes(float yaw, float pitch, V3& z, V3& right, V3& up)
{
    z = ShipDir(yaw, pitch);
    const float n = hypotf(z.x, z.z);
    right = n > 1e-4f ? V3{-z.z / n, 0, z.x / n} : V3{1, 0, 0};
    up = n > 1e-4f ? V3{-z.y * z.x / n, n, -z.y * z.z / n} : V3{0, 0, z.y > 0 ? 1.0f : -1.0f};
}
} // namespace

Eye SphereAt::EyeOn(const V3& v) const
{
    if (!(depth > 0))
        return eye;
    V3 z, right, up;
    EyeAxes(eye.yaw, eye.pitch, z, right, up);
    const V3 q = Seen(v);
    const float c = cosf(eye.roll * kRad), s = sinf(eye.roll * kRad);
    const float x = c * q.x + s * q.y, y = s * q.x - c * q.y, d = 1 / depth - q.z; // (SeenBy's roll undone: right, up)
    const V3 w{d * z.x - x * right.x - y * up.x, d * z.y - x * right.y - y * up.y, d * z.z - x * right.z - y * up.z};
    const float n = sqrtf(w.x * w.x + w.y * w.y + w.z * w.z);
    if (!(n > 1e-4f))
        return eye;
    Eye e = eye;
    e.pitch = asinf(std::max(-1.0f, std::min(1.0f, w.y / n))) / kRad, e.yaw = atan2f(w.x, w.z) / kRad;
    return e;
}

bool ReadLook(const std::string& text, const std::string& key, SphereLook& out, std::string& why, Drafts drafts)
{
    return lf::Read(text, key, kLookRows, out, why, drafts);
}
uint64_t SphereLookKey(const SphereLook& k)
{
    Hash h;
    lf::Stamp(h, kSets, k);
    return h.h;
}

V3 ShipDir(float yaw, float pitch)
{
    const float y = yaw * kRad, p = pitch * kRad;
    return {cosf(p) * sinf(y), sinf(p), cosf(p) * cosf(y)};
}
V3 SeenBy(const Eye& e, const V3& v)
{
    V3 z, right, up;
    EyeAxes(e.yaw, e.pitch, z, right, up);
    const float x = Dot(v, right), y = Dot(v, up), s = sinf(e.roll * kRad), c = cosf(e.roll * kRad);
    return {x * c + y * s, x * s - y * c, Dot(v, z)};
}
float EyeRoll(float yaw, float pitch, const V3& right, const V3& up)
{
    V3 z, r, w;
    EyeAxes(yaw, pitch, z, r, w);
    return atan2f(Dot(w, right), Dot(w, up)) / kRad;
}

namespace
{
// the hoops (PaintSphere, SphereWorld): kHoopN + 1 points a ring, the i-th's direction on the ship's level at `share` of the shell,
// painted as LevelAt sees them (round 0, 0, the radius on the Grid, at the pitch's whole step, unrolled, from yaw 180) and posed
// by HoopPose (the place's radius, pitch and roll)
constexpr int kHoopN = 72;
V3 HoopDir(float share, int i)
{
    const float t = 2 * kPi * i / kHoopN;
    return {share * cosf(t), 0, share * sinf(t)};
}
SphereAt LevelAt(float r0, float p0, float depth)
{
    SphereAt l;
    l.r = r0, l.depth = depth, l.eye.yaw = 180, l.eye.pitch = p0, l.eye.roll = 0;
    return l;
}
Pose HoopPose(const SphereAt& at, float r0, float p0)
{
    const float sx = at.r / r0, sy = fabsf(p0) >= 1 ? sx * sinf(at.eye.pitch * kRad) / sinf(p0 * kRad) : sx;
    const float co = cosf(at.eye.roll * kRad), si = sinf(at.eye.roll * kRad);
    return {co * sx, -si * sy, si * sx, co * sy, at.cx, at.cy};
}
// the scope's room (SphereLook::scope): half its height - the approved globe's radius, 0.6 of its largest mark's length and the
// panel's inset (OW 2544) - and what the globe drawn makes of it: THE GLOBE FILLS ITS ROOM (the maintainer, 21 Dec 2026: "Target
// sphere is too small, it has unused free space around it"): a true circle in the middle between the panel's outline and the first
// ink under it (`foot`: the room and the list's own inset), a fighter's mark's whole length (`out`) free between its ring and either
// - what a mark has beyond that (its bracket, its closing arrow, a larger ship) slides it in on its own line to the middle where the
// ring is nearest the edge (MeasureSphere, `inRoom`: the rule of every mark with no room). The room itself, and by it the list's
// rows and the HUD's share of the screen, is as it was; the marks keep their sizes. Of the worn look alone (its scale and the panels'
// unit, SphereWorn), so the list's measure and the sphere's find the one height whatever unit each is measured in
struct ScopeRoom
{
    float r = 0, foot = 0, out = 0, high = 0;
    float High() const { return high; }
};
ScopeRoom ScopeRoomOf(const SphereLook& k, float H)
{
    ScopeRoom s;
    const float u = H / 1080 * k.scopeK, scale = k.scopeR * k.scopeK, least = scale * H;
    const float inset = GapsAt(u, 1, H / 1080).inset; // (the list's own, never less: h2_panels_list.cpp ListLayout)
    const float mark = std::max(k.modelPxG, k.modelBaseG * H * scale / k.globeR); // (a mark's length)
    s.r = std::max(least, least + std::max(k.modelPxG, 0.6f * k.modelMostG * H * scale / k.globeR) + kSpacing.inset * u + inset / 2 - mark);
    s.out = 0.95f * mark; // (no empty band over it and under it: a mark that stands outside it there leans in by the rest)
    s.foot = 2 * (s.r + s.out), s.high = s.foot - inset;
    return s;
}
const ElementOut::Other* ArchOf(const std::vector<ElementOut::Other>& others)
{
    for (const ElementOut::Other& o : others)
        if (o.circle && o.r > 0)
            return &o;
    return nullptr;
}
// what goes with the cursor, or comes with a held button (a panel that a mark of the whole screen draws), moves no circle: its marks stand aside off it
bool MovesNone(const ElementOut::Other& o) { return o.mark || (o.row && o.row->home == Home::Screen); }
// ---- its place: round the own ship in third person (its box and how the camera sees it: Model::aim), else the globe over the
// arch's crown; null, or why none (nothing of `st` moved then)
const char* SolvePlace(const SphereLook& k, const Aim& a, const std::vector<ElementOut::Other>& others, float hudU, float W, float H, SphereState& st)
{
    const bool box = a.sx0.Has() && a.sy0.Has() && a.sx1.Has() && a.sy1.Has() && a.sx1.v > a.sx0.v && a.sy1.v > a.sy0.v;
    const float shell = box ? std::max(k.shellLeast * H, k.hullK * (a.sx1.v - a.sx0.v) / 2 * W + k.shellGap * H) : 0;
    const bool round = box && Placed(a.eyeYaw, a.eyePitch) && shell < (st.globe ? k.bigR - k.bigHold : k.bigR) * H;
    const ElementOut::Other* arch = ArchOf(others);
    // THE SCOPE (SphereLook::scope): the globe in the contact list's own panel, its upper part - the list's box as it stands (it
    // keeps ScopeHigh over its rows), whatever the view and whoever else stands, so it never moves; nothing pushes it off
    st.scope = k.scope;
    if (k.scope)
    {
        const ScopeRoom room = ScopeRoomOf(k, H);
        const ElementOut::Other* list = nullptr;
        for (const ElementOut::Other& o : others)
            if (!o.circle && !o.mark && o.row && o.row->kind == kElList)
                list = &o;
        if (!list || list->y1 - list->y0 < room.High())
            return "no contact list's panel for the scope to stand in";
        // (inside the panel's outline, its ornaments' reach not counted; no wider than that leaves a mark's room beside it)
        const float left = list->x0 + list->reach[0], right = list->x1 - list->reach[2], top = list->y0 + list->reach[1];
        st.globe = true, st.depth = k.depthG, st.r = std::min(room.r, (right - left) / 2 - room.out), st.flat = st.ringK = 1, st.eye = Eye();
        st.inside = {left, top, right, top + room.foot};
        st.panels.clear(), st.moving.clear();
        for (const ElementOut::Other& o : others)
            if (!o.circle)
                (MovesNone(o) ? st.moving : st.panels).push_back({o.x0 - k.stageGap * H, o.y0 - k.stageGap * H, o.x1 + k.stageGap * H, o.y1 + k.stageGap * H});
        st.panels.erase(std::remove_if(st.panels.begin(), st.panels.end(), [&](const Box& b) { return b.Meets({(list->x0 + list->x1) / 2, (list->y0 + list->y1) / 2}, 0); }), st.panels.end());
        st.cx = (left + right) / 2, st.cy = top + room.foot / 2;
        st.room[0] = list->x0, st.room[1] = list->y0, st.room[2] = list->x1, st.room[3] = list->y0 + room.High();
        return nullptr;
    }
    st.globe = !round, st.depth = round ? k.depth : k.depthG;
    // the circle nothing of it enters: the arch's, its plate's room - the plate comes with any hit and goes again, so its room
    // is kept whether it shows or not: nothing ever covers it and nothing moves for it - and the gap; its foot's lowest place
    const float clear = arch ? arch->r + arch->over + k.stageGap * H : 0;
    const float stage = arch ? arch->cy - clear : H;
    const float u = MarkU(k, hudU, st.globe);
    P mid;
    if (round)
    {
        const float over = std::max(-90.0f, std::min(90.0f, a.eyePitch.v));
        st.eye.yaw = a.eyeYaw.v, st.eye.pitch = over + k.lift * (1 - fabsf(over) / 90);
        st.eye.roll = a.eyeRoll.Has() && std::isfinite(a.eyeRoll.v) ? a.eyeRoll.v : 0;
        st.r = shell, st.flat = k.flat, st.ringK = hypotf(k.flat * cosf(st.eye.pitch * kRad), sinf(st.eye.pitch * kRad));
        mid = {(a.sx0.v + a.sx1.v) / 2 * W, (a.sy0.v + a.sy1.v) / 2 * H};
    }
    else
    {
        st.r = k.globeR * H, st.flat = st.ringK = 1, st.eye = Eye();
        mid = {arch->cx, stage - st.r};
    }
    // its whole circle stands clear of the arch's crown and of every panel, the ship itself behind one too: the ring's arcs,
    // every stalk and every shot lie in it
    // (what moves with the cursor moves no circle: the ring stays round the ship as the cursor sweeps over it)
    st.panels.clear(), st.moving.clear();
    for (const ElementOut::Other& o : others)
        if (!o.circle)
            (MovesNone(o) ? st.moving : st.panels).push_back({o.x0 - k.stageGap * H, o.y0 - k.stageGap * H, o.x1 + k.stageGap * H, o.y1 + k.stageGap * H});
    bool moved = true;
    for (int n = 0; n < 4 && moved; ++n) // (off one it may meet the next)
    {
        if (arch && mid.x > arch->cx - arch->r && mid.x < arch->cx + arch->r) // (an arc behind, on the red outline, is lost)
            mid.y = std::min(mid.y, stage - st.r * st.ringK);
        moved = false;
        for (const Box& b : st.panels)
            moved = b.PushOff(mid, st.r + 0.5f * (std::max(k.hitWPx, k.hitW * u) + 3 * u), W, H) || moved; // (with a hit's stroke, the widest)
    }
    st.cx = mid.x, st.cy = mid.y;
    return nullptr;
}
} // namespace

constexpr double kScopeWaitS = 0.25; // (the panels' glide's visible length, core\ui\ease.h GlideShare: measured on the bench film, 21 Dec)
float ScopeK(const Model& m)
{
    if (!m.given.W || !m.given.H) // (the screen not given: as at the Normal size)
        return 1.0f;
    const float W = static_cast<float>(m.given.W), H = static_cast<float>(m.given.H);
    const uint32_t scene = 1u << m.given.scene;
    float normal = 0; // (the panels' unit at the Normal size: the scope there is the approved one, OW 2544)
    const float u = LiftU(W, H, m.given.floor, m.given.hudSize, scene, normal, m.given.textPick);
    return u > 0 && normal > 0 && std::isfinite(u / normal) ? std::min(1.0f, u / normal) : 1.0f;
}
SphereLook SphereWorn(const SphereLook& k, const Model& m)
{
    SphereLook worn = k;
    worn.scope = !SecondForm(m, "sphere");
    if (worn.scope)
        worn.scopeK = ScopeK(m);
    return worn;
}
bool ThreatsInRange(const Model& m)
{
    if (!m.threats.shots.empty() || Is(m.situation.tail))
        return true;
    for (const ThreatBody& b : m.threats.bodies)
    {
        V3 dir;
        const bool deed = (b.hits.Has() && b.hits.v > 0) || Is(b.firing);
        if (b.id.Has() && !b.gone.Has() && WayOf(b.pos, dir) > 0 && (deed || !b.ship.Has() || b.ship.v))
            return true;
    }
    return false;
}
float ScopeHigh(const SphereLook* k, const Model& m, float H, bool whenever)
{
    if (!k || TurnedOff(m, "sphere")) // (the sphere off: the list as ever)
        return 0;
    const SphereLook worn = SphereWorn(*k, m);
    const float h = m.given.H ? static_cast<float>(m.given.H) : H; // (the screen's, as the sphere's measure has it)
    return worn.scope && (whenever || ThreatsInRange(m)) ? ScopeRoomOf(worn, h).High() : 0.0f;
}

Size MeasureSphere(const Model& m, const Row&, ElementOut& e, const FrameIn& in, Painter&, float hudU, float, float W, float H, int)
{
    Size sz;
    if (!in.sphere || !in.edges)
    {
        sz.none = !in.sphere ? "no sphere look handed in (the shipped looks\\sphere.tsv; bench --sphere)"
                             : "no edges look handed in (the ring's warnings beat by its settings)";
        sz.need = !in.sphere ? "sphere" : "edges";
        return sz;
    }
    SphereLook worn = SphereWorn(*in.sphere, m); // (with the player's choice of its place)
    if (!e.kindState)
        e.kindState = std::make_shared<SphereState>();
    SphereState& st = *static_cast<SphereState*>(e.kindState.get());
    // (Frame::Grow stands a panel at once on the HUD's first frame, its first after a while and while its clock stands back: h2_grow.cpp
    // Grow's `moves`; then the scope's room is there at once too, nothing to wait for)
    const double askedNow = m.given.t, askedWas = std::exchange(st.asked, askedNow);
    const bool glides = askedWas > -1e299 && askedNow > askedWas && askedNow - askedWas < 1;
    if (worn.scope)
    {
        // THE SCOPE IN THE CONTACT LIST'S PANEL stands where that panel keeps its room, while a threat is in range. No threat: none
        // (the list has retracted it). A threat but no such room - the list off, closed to its title, hidden or empty: round the
        // ship, the other form, so a threat is never unseen
        const ElementOut::Other* list = nullptr;
        for (const ElementOut::Other& o : e.others)
            if (!o.circle && !o.mark && o.row && o.row->kind == kElList)
                list = &o;
        if (!ThreatsInRange(m))
        {
            st.fire.Clear(), st.scopeFrom = -1e300;
            sz.none = "no threat in range (the scope in the list's panel)";
            return sz;
        }
        if (!list || list->y1 - list->y0 < ScopeRoomOf(worn, H).High())
            worn.scope = false, st.scopeFrom = -1e300;
        else
        {
            // (the list's panel extends for it by the panels' glide, h2_grow.h: the globe waits, dark, until its room is there -
            // as a panel that comes waits for one on its way out; at once with the motion reduced or off)
            const double now = m.given.t;
            if (st.scopeFrom < -1e299 || st.scopeFrom > now) // (not until now, or a clock gone back; no glide: its room is there)
                st.scopeFrom = glides ? now : now - kScopeWaitS;
            if (e.life->moves && now - st.scopeFrom < kScopeWaitS)
            {
                sz.none = "the list's panel is extending for the scope";
                return sz;
            }
        }
    }
    else
        st.scopeFrom = -1e300;
    const SphereLook& k = worn;
    const double t = m.given.t;
    const bool first = st.t < 0 || t < st.t || t - st.t > 1.0; // (the first frame, the clock back, a gap: nothing arrives, nothing eases)
    const float dt = first ? 0 : static_cast<float>(t - st.t);
    const bool step = first || dt > 0; // (the clock standing: what it shows stands)
    st.t = t;
    if (first) // (no hit, launch or deed from before it: their times would stand ahead of the clock)
        st.marks.clear(), st.hits.clear();
    // a hit lands from a threat: its side's light on the ring and its own mark's are the one strength, by what this frame's
    // falls took from that side (ThreatBody::hits says who hit, Situation::hits only how much; no fall read: the least)
    auto hitFrom = [&](const V3& dir) {
        const float yaw = YawOf(dir);
        float share = 0;
        for (const Hit& h : m.situation.hits)
            if (h.share.Has() && Placed(h.yaw, h.pitch) && fabsf(remainderf(h.yaw.v - yaw, 360)) < k.hitSame)
                share = holofx::HitShare(share, h.share.v);
        HitArc* a = SideOf(st.hits, yaw, k.hitSame);
        if (!a)
            st.hits.push_back(HitArc()), a = &st.hits.back();
        const bool now = a->at == t; // (another's, from this side, this frame's too)
        a->big = std::max(now ? a->big : a->big * HitLight(k, *a, t, *e.life), holofx::HitStrength(share)); // (a small hit never cuts a big one short)
        a->at = t, a->yaw = yaw, a->pitch = PitchOf(dir);
        return a->big;
    };
    // ---- the threats: who is marked, each mark carried on (its hits and launches as they happen)
    auto known = [&](uint32_t id) -> Mark* {
        for (Mark& q : st.marks)
            if (q.id == id)
                return &q;
        return nullptr;
    };
    for (Mark& q : st.marks)
        q.live = false;
    // who has a shot in the air, and how many of them home on us
    st.shooters.clear();
    auto shooter = [&](uint32_t id) -> Shooter* {
        for (size_t i = st.shooters.size(); i > 0; --i) // (the last first: one's rounds come together)
            if (st.shooters[i - 1].id == id)
                return &st.shooters[i - 1];
        return nullptr;
    };
    for (const ThreatShot& x : m.threats.shots)
        if (x.owner.Has())
        {
            Shooter* o = shooter(x.owner.v);
            if (!o)
                st.shooters.push_back({x.owner.v}), o = &st.shooters.back();
            o->missiles += Homes(x);
        }
    std::vector<Foe>& foes = st.foes;
    foes.clear();
    for (const ThreatBody& b : m.threats.bodies)
    {
        Foe f;
        f.b = &b;
        const float d = WayOf(b.pos, f.dir);
        if (!b.id.Has() || b.gone.Has() || !(d > 0))
            continue;
        f.d = d, f.far = std::max(0.0f, d - (b.radius.Has() ? b.radius.v : 0.0f));
        f.hits = (b.hits.Has() && b.hits.v > 0) || (b.shield.Has() && b.shield.v > 0) || (b.hull.Has() && b.hull.v > 0);
        const Shooter* o = shooter(b.id.v);
        f.missiles = o ? o->missiles : 0;
        const bool deed = f.hits || Is(b.firing) || o;
        Mark* q = known(b.id.v);
        if (!(deed || !b.ship.Has() || b.ship.v || (q && t - q->deed < k.quiet)))
            continue;
        if (!q)
        {
            st.marks.push_back(Mark()), q = &st.marks.back(), q->id = b.id.v;
        }
        q->live = true;
        if (step)
        {
            if (deed)
                q->deed = t;
            if (f.hits)
                q->hit = t, q->big = hitFrom(f.dir);
            if (f.missiles > q->missiles && !first)
                q->launch = t;
            q->missiles = f.missiles;
        }
        foes.push_back(f);
    }
    st.marks.erase(std::remove_if(st.marks.begin(), st.marks.end(), [](const Mark& q) { return !q.live; }), st.marks.end());
    st.hits.erase(std::remove_if(st.hits.begin(), st.hits.end(), [&](const HitArc& x) { return t - x.at > k.hitS || x.at > t; }), st.hits.end());
    const GaugeNow g = GaugeNowOf(m, in.edges);
    st.tail = Is(m.situation.tail);
    if (foes.empty() && m.threats.shots.empty() && st.hits.empty() && !g.held[kGaugeMissile] && !st.tail)
    {
        st.fire.Clear();
        sz.none = "no threat";
        return sz;
    }
    // ---- its place (SolvePlace; this frame's world pass's when it solved it - SphereWorld, with the last frame's unit and screen:
    // solved again here when either changed)
    const bool placed = in.frameNo && st.placedFor == in.frameNo && st.hudU == hudU && st.W == W && st.H == H && st.scope == k.scope;
    st.hudU = hudU, st.W = W, st.H = H, st.placedFor = 0;
    if (const char* no = placed ? nullptr : SolvePlace(k, m.aim, e.others, hudU, W, H, st))
    {
        sz.none = no;
        return sz;
    }
    const ElementOut::Other* arch = ArchOf(e.others);
    const float clear = arch ? arch->r + arch->over + k.stageGap * H : 0; // (SolvePlace's)
    const float u = MarkU(k, hudU, st.globe);
    // ---- the marks: their loudness, then each one's place and what it says
    // the scanner's range as read; unread: the stock scanner's (the threat facts' log says so once: hud2.cpp, "the scanner's range unread")
    const SenseRule contact; // (the game's contact range by kind: h2_sense.h)
    const Fact<float>& nr = m.situation.nearRange;
    const float nearM = nr.Has() && nr.v > k.nearLeast ? nr.v : contact.scanFull;
    st.urgent.clear();
    for (const Foe& f : foes)
        st.urgent.push_back(Urgency(k, f, *known(f.b->id.v), t, nearM));
    Loudness(k, st.urgent, st.loud);
    const std::vector<float>& loud = st.loud;
    std::vector<Drawn>& ds = st.drawn;
    ds.clear();
    // the box of `l` that what is drawn `by` round `p` would meet; none
    auto boxAt = [&](const std::vector<Box>& l, const P& p, float by) -> const Box* {
        for (const Box& b : l)
            if (b.Meets(p, by))
                return &b;
        return nullptr;
    };
    auto panelAt = [&](const P& p, float by) { return boxAt(st.panels, p, by); };
    // a mark with no room - anything it may draw (`all` round its middle) over the arch, its plate or a panel - slides in over
    // the ship, as far as clears them all (hud2_reticle.md rows 86, 115): how far its middle goes along its own way in
    auto roomed = [&](const P& middle, const P& way, float all) {
        float by = 0;
        if (arch)
        {
            const float x = middle.x - arch->cx, y = middle.y - arch->cy, b = x * way.x + y * way.y;
            if (const float under = (clear + all) * (clear + all) - (x * x + y * y); under > 0) // (inside the arch's circle)
                by = sqrtf(b * b + under) - b;
        }
        for (size_t n = 0; n <= st.panels.size(); ++n)
        {
            const P p{middle.x + way.x * by, middle.y + way.y * by};
            const Box* b = panelAt(p, all);
            if (!b)
                break;
            by += b->Past(p, way, all) + 0.1f;
        }
        return std::min(by, hypotf(st.cx - middle.x, st.cy - middle.y));
    };
    // ... and in the list's panel how far toward the globe's middle what is `all` round `p` goes until it lies whole in the scope's
    // room (SphereState::inside; what is larger than that: to the middle); elsewhere 0
    auto inRoom = [&](const P& p, float all) {
        const float x = st.cx - p.x, y = st.cy - p.y, n = hypotf(x, y);
        if (!st.scope || !(n > 0))
            return 0.0f;
        auto need = [&](float at, float go, float lo, float hi) { // (the share of that way)
            const float past = std::max(lo + all - at, at - (hi - all));
            return past > 0 ? std::min(1.0f, past / std::max(1e-3f, fabsf(go))) : 0.0f;
        };
        return n * std::max(need(p.x, x, st.inside.x0, st.inside.x1), need(p.y, y, st.inside.y0, st.inside.y1));
    };
    // how far one stands aside across its way in: its own place, then a step further to each side in turn until `free(side)`;
    // no room aside: its own place
    auto aside = [](float by, auto free) {
        for (int n = 0; n <= 24; ++n)
            if (const float side = (n % 2 ? 1.0f : -1.0f) * static_cast<float>((n + 1) / 2) * by; free(side))
                return side;
        return 0.0f;
    };
    for (size_t i = 0; i < foes.size(); ++i)
    {
        const Foe& f = foes[i];
        Mark& q = *known(f.b->id.v);
        if (step)
            q.L = first || q.L <= 0 ? loud[i] : q.L + (loud[i] - q.L) * Ease(dt, loud[i] > q.L ? k.rise : k.fall);
        Drawn d;
        Spot& s = d.s;
        s.m = MarkOf(k, *f.b, k.eyeEach && !st.globe ? st.EyeOn(f.dir) : st.eye, st.globe, H), s.dir = f.dir, s.L = q.L;
        const float near = st.globe ? sqrtf(st.Near(f.dir)) : std::min(k.nearMost, powf(st.Near(f.dir), k.nearPow));
        s.m.len = s.m.rest * (k.sizeL0 + k.sizeL1 * s.L) * near;
        if (!st.globe) // (the globe keeps its approved size law; the range is the centre's, the law's distance the surface's)
        {
            const float whole = s.m.len;
            s.m.len = FarLength(k, whole, f.far, SenseRange(f.b->ship.Has() && !f.b->ship.v, nearM, contact) - (f.d - f.far));
            s.shrink = whole > 0 && s.m.len > 0 ? std::min(1.0f, s.m.len / whole) : 1;
        }
        s.back = SeenBy(st.eye, f.dir).z < 0 ? k.back : 1;
        s.tip = st.At(f.dir), s.foot = st.At({f.dir.x, 0, f.dir.z});
        if (!st.globe) // (its ring on the level: third person's)
        {
            const float by = 0.01f; // (the level's two ways at the foot, as the eye sees them there)
            const P x1 = st.At({f.dir.x + by, 0, f.dir.z}), z1 = st.At({f.dir.x, 0, f.dir.z + by});
            s.ground = RingOf({(x1.x - s.foot.x) / by, (x1.y - s.foot.y) / by}, {(z1.x - s.foot.x) / by, (z1.y - s.foot.y) / by});
        }
        s.hostile = !f.b->hostile.Has() || f.b->hostile.v;
        const float ox = st.cx - s.tip.x, oy = st.cy - s.tip.y, on = hypotf(ox, oy);
        s.in = on > 1 ? P{ox / on, oy / on} : P{0, -1};
        // closing or leaving (SphereLook::rate): its range rate, held between rateOff and rateLeast so it does not flicker
        if (k.rate > 0 && step)
        {
            float rate = 0;
            const bool read = RangeRate(m, *f.b, f.dir, rate);
            const float mag = fabsf(rate), sign = rate > 0 ? 1.0f : -1.0f;
            const bool same = q.way != 0 && (q.way > 0) == (rate > 0);
            q.way = !read || !(mag > (same ? k.rateOff : k.rateLeast)) ? 0 : static_cast<int>(sign) * (mag > k.rateFast ? 2 : 1);
            q.rate = read ? rate : 0, q.rateRead = read;
        }
        s.way = k.rate > 0 ? q.way : 0;
        // (the read's room - its whole march, at its fastest - counts while it has one, coming and going by the marks' own ease: a mark
        // with none stands where it is)
        if (step)
            q.cue = first ? (s.way ? 1.0f : 0.0f) : q.cue + ((s.way ? 1.0f : 0.0f) - q.cue) * Ease(dt, k.moveS);
        const RateRead widest = RateOf(k, s.m.len, u, 2);
        const float round = s.Round(u), all = round + q.cue * std::max(0.0f, widest.from + widest.run - round);
        const float by = std::max(roomed(s.Middle(0), s.in, round), inRoom(s.Middle(0), all));
        s.tip = {s.tip.x + s.in.x * by, s.tip.y + s.in.y * by};
        // (on a window over the flight, whose words are read there: as faint as a panel under one; the marks beside it stay as they are)
        const P mid = s.Middle(0);
        const float r = s.Round(u);
        if (std::any_of(m.given.over.begin(), m.given.over.end(),
                        [&](const OverWindow& o) { return mid.x + r > o.x0 * W && mid.x - r < o.x1 * W && mid.y + r > o.y0 * H && mid.y - r < o.y1 * H; }))
            s.back *= uiease::kUnderAlpha;
        s.reach = f.b->reach.Has() && f.far <= f.b->reach.v;
        s.target = m.target.id.Has() && m.target.id.v == f.b->id.v;
        s.aimed = s.m.ship && s.m.posed && k.aimDeg > 0 && -Dot(s.m.nose, f.dir) > cosf(k.aimDeg * kRad);
        s.m.light = (k.modelA + (1 - k.modelA) * s.L) * s.back;
        if (!e.life->still) // (what flashes)
        {
            auto left = [&](double at, float secs) { return Clamp01(1 - static_cast<float>(t - at) / secs); };
            s.m.red = left(q.hit, k.flashS) * q.big * e.life->fx, s.m.white = left(q.launch, k.launchS) * e.life->fx; // (at the flashes' share)
        }
        s.m.fresh = e.life->Flash(e.newcomers->Age(f.b->id.v, t), kNewcomerFlash);
        // a crowd's order (OW 1024): damage done, then what it can do to us, then nearness
        d.rank = (t - q.hit < k.hitHold ? 16.0f : 0) + (q.missiles > 0 ? 8.0f : 0) + (Is(f.b->firing) ? 2.0f : 0) + (s.reach ? 1.0f : 0) + Clamp01((nearM - f.far) / nearM);
        d.k = &q;
        ds.push_back(d);
    }
    // ---- a crowd: the first keeps its place, the others stand aside across their way in
    // (one in its own place gives it up only to a hit or a missile: fire comes and goes by the burst, two neighbours would
    // change places with it)
    auto order = [&] {
        std::sort(ds.begin(), ds.end(), [](const Drawn& x, const Drawn& y) {
            const float a = x.rank + (x.k->own ? 4.0f : 0), b = y.rank + (y.k->own ? 4.0f : 0);
            return a != b ? a > b : x.k->id < y.k->id;
        });
    };
    order();
    auto size = [](const Spot& s) { return 0.55f * s.m.len; };
    for (size_t i = 0; i < ds.size(); ++i)
        ds[i].s.side = aside(0.8f * size(ds[i].s), [&](float side) {
            const P p = ds[i].s.Middle(side);
            size_t met = i;
            for (size_t j = 0; j < i && met == i; ++j)
            {
                const P o = ds[j].s.Middle(ds[j].s.side);
                if (hypotf(p.x - o.x, p.y - o.y) < 0.85f * (size(ds[i].s) + size(ds[j].s)))
                    met = j;
            }
            if (side == 0 && met != i && ds[met].s.side == 0)
                ds[met].s.first = true;
            return met == i && (side == 0 || (!panelAt(p, ds[i].s.Round(u)) && !(inRoom(p, ds[i].s.Round(u)) > 0))) && !boxAt(st.moving, p, ds[i].s.Round(u)); // (never into a panel)
        });
    st.spots.clear(), st.fireMarks.clear();
    for (Drawn& d : ds)
    {
        if (step)
            d.k->own = d.s.side == 0, d.k->side = first ? d.s.side : d.k->side + (d.s.side - d.k->side) * Ease(dt, k.moveS);
        d.s.side = d.k->side, d.s.m.at = d.s.Middle(d.s.side);
    }
    order(); // (drawn in the order this frame's places give, so the next frame finds it the same)
    for (Drawn& d : ds)
    {
        d.s.m.fill = k.liveFill;
        d.s.m.Settle(in.models, in.ships, t, d.k->face), d.k->face = d.s.m.Face();
        const P truly = st.At(d.s.dir);
        st.fireMarks.push_back({d.s.m.id, {d.s.m.at.x - truly.x, d.s.m.at.y - truly.y}});
        st.spots.push_back(d.s);
    }
    // of two marks that touch, or whose reads would lie in each other, only the more urgent shows its read (the spots stand
    // in their order of urgency)
    for (size_t i = 1; i < st.spots.size(); ++i)
    {
        Spot& a = st.spots[i];
        if (a.way == 0)
            continue;
        const RateRead ga = RateOf(k, a.m.len, u, a.way);
        const P za = ga.Middle(a);
        auto near = [](const P& p, const P& o, float r) { return hypotf(p.x - o.x, p.y - o.y) < r; };
        for (size_t j = 0; j < i && a.way != 0; ++j)
        {
            const Spot& b = st.spots[j];
            bool met = near(a.m.at, b.m.at, 0.56f * (a.m.len + b.m.len)) || near(za, b.m.at, ga.Round() + 0.56f * b.m.len);
            if (!met && b.way != 0)
            {
                const RateRead gb = RateOf(k, b.m.len, u, b.way);
                met = near(za, gb.Middle(b), ga.Round() + gb.Round());
            }
            if (met)
                a.way = 0;
        }
    }
    // ---- what flies: the rounds and the missiles
    if (step)
    {
        auto clearOf = [&](const P& middle, const P& way, float len) {
            const float by = roomed(middle, way, 0.8f * len);
            const P p{middle.x + way.x * by, middle.y + way.y * by};
            // (in the list's panel its whole way in, from where one starts to the ship's line, is drawn in the room there is along it, so it
            // comes nearer from its first moment, from over and under the ship too, where the panel is lower than it is wide)
            const float x = p.x - st.cx, y = p.y - st.cy, n = hypotf(x, y), wide = 0.8f * len;
            if (!st.scope || !(n > 0))
                return p;
            const float room = std::max(0.0f, std::min(x > 0 ? (st.inside.x1 - wide - st.cx) * n / x : x < 0 ? (st.inside.x0 + wide - st.cx) * n / x : 1e9f,
                                                       y > 0 ? (st.inside.y1 - wide - st.cy) * n / y : y < 0 ? (st.inside.y0 + wide - st.cy) * n / y : 1e9f));
            const float from = k.headOut * st.r / std::max(0.3f, 1 - st.depth * k.headOut), line = std::min(room, k.hullLineGlobe * st.r);
            const float at = std::min(room, n > line && from > room ? line + (n - line) * (room - line) / (from - line) : n);
            return P{st.cx + x / n * at, st.cy + y / n * at};
        };
        st.fire.Step(m.threats, {k, st, st.fireMarks, st.globe, first, H, u, t, *e.life, clearOf});
    }
    // ---- the ring's lasting warnings: each missile's side (the warning's own list, h2_threats.h Homes), the tail's (the game
    // named no ship: straight behind)
    st.runs.clear(), st.arcs.clear();
    V3 dir;
    for (const ThreatShot& x : m.threats.shots)
        if (Homes(x) && WayOf(x.pos, dir) > 0)
        {
            const float deg = st.Deg(dir), d = deg < 0 ? deg + 360 : deg;
            st.runs.push_back({d - k.arcSpan / 2, d + k.arcSpan / 2});
        }
    st.whole = g.held[kGaugeMissile] && st.runs.empty(), st.fresh = g.fresh[kGaugeMissile];
    st.beat = st.fresh ? BeatLight(m, *e.life, in.edges) : 1.0f;
    // ... those that meet are drawn as one
    std::sort(st.runs.begin(), st.runs.end(), [](const Run& a, const Run& b) { return a.from < b.from; });
    for (size_t i = 0; i < st.runs.size(); ++i)
    {
        Run r = st.runs[i];
        while (i + 1 < st.runs.size() && st.runs[i + 1].from <= r.to)
            r.to = std::max(r.to, st.runs[++i].to);
        st.arcs.push_back({SideAt((r.from + r.to) / 2, st.ringK, k.arcHold), std::min(360.0f, Step(r.to - r.from, 2))});
    }
    if (st.whole)
        st.arcs.push_back({Side(), 360});
    if (st.tail)
    {
        float deg = st.Deg(ShipDir(180, 0));
        for (const Foe& f : foes)
            if (m.situation.tailId.Has() && f.b->id.v == m.situation.tailId.v)
                deg = st.Deg(f.dir);
        st.tailSide = SideAt(deg, st.ringK, k.arcHold);
    }
    for (HitArc& x : st.hits)
        x.side = SideAt(st.Deg(ShipDir(x.yaw, x.pitch)), st.ringK, k.arcHold);
    st.lookKey = Hash().I(static_cast<int64_t>(SphereLookKey(k))).I(static_cast<int64_t>(e.edgesLookKey)).h; // (the frame's stamp of in.edges)
    sz.w = W, sz.h = H, sz.rows = 0;
    return sz;
}

void KeysSphere(const Model& m, const ElementOut& e, Hash& k, Hash&, Hash& l)
{
    const SphereState* st = static_cast<const SphereState*>(e.kindState.get());
    if (!st)
        return;
    k.I(static_cast<int64_t>(st->lookKey)); // (the kept block: empty but for the live pictures' quads, the host's)
    for (const Spot& s : st->spots)
        s.m.StampHost(k);
    // the live slots: whatever moves one (each one's own key says whether it is painted again)
    l.I(st->globe).F(st->cx).F(st->cy).F(st->r).F(st->ringK).I(static_cast<int64_t>(st->spots.size()));
    if (!st->globe)
        l.F(st->eye.pitch).F(st->eye.roll).F(st->depth); // (the hoops: a level ring is the same at any yaw)
    for (const Spot& s : st->spots)
    {
        for (const P& p : {s.tip, s.in, s.foot})
            l.F(p.x).F(p.y);
        l.F(s.L).F(s.back).F(s.side).I(s.reach).I(s.target).I(s.aimed).I(s.first).I(s.way);
        if (s.way != 0 && e.life->moves) // (its chevrons march: posed anew every frame)
            l.F(static_cast<float>(m.given.t));
        if (!st->globe)
            l.I(s.hostile).F(s.shrink); // (its ring on the level and its stalk, third person's: of the foot and the eye, both stamped)
        s.m.Stamp(l);
    }
    for (const HitArc& a : st->hits)
        l.F(a.side.at).F(a.side.by).F(a.big).F(static_cast<float>(m.given.t - a.at));
    l.I(st->whole).I(st->fresh).F(st->beat).I(static_cast<int64_t>(st->arcs.size()));
    for (const Arc& a : st->arcs)
        l.F(a.side.at).F(a.side.by).F(a.span);
    l.I(st->tail).F(st->tail ? st->tailSide.at : 0.0f).F(st->tail ? st->tailSide.by : 0.0f);
    for (const Box& b : st->panels)
        l.F(b.x0).F(b.y0).F(b.x1).F(b.y1);
    for (const std::vector<FirePart>* parts : {&st->fire.under, &st->fire.over})
        for (const FirePart& p : *parts)
            l.I(p.kind).F(p.a).F(p.b).F(p.light).F(p.pose.xx).F(p.pose.xy).F(p.pose.yx).F(p.pose.yy).F(p.pose.x0).F(p.pose.y0);
}

void PaintSphere(Ctx& c)
{
    const SphereState& st = *static_cast<const SphereState*>(c.e.kindState.get());
    SphereLook worn = SphereWorn(*c.in.sphere, c.m); // (both looks are there: MeasureSphere shows nothing without them)
    worn.scope = st.scope; // (as MeasureSphere placed it: the scope with no room in the list's panel stands round the ship)
    const SphereLook& k = worn;
    const EdgesLook& edges = *c.in.edges;
    const float u = MarkU(k, c.u, st.globe);
    const uint32_t* ends = SitEnds(kSitDanger);
    const Look red = OneColour(c.p, kAlarmRed, kAlarmRed), orange = OneColour(c.p, ends[0], ends[1]);
    if (c.chrome)
    {
        c.e.pending.clear();
        c.e.pending.push_back("the shell fitted to the ship's own hull (its size is used); a mark behind the hull dimmed, not hidden");
    }
    // ---- the live slots, each shape painted round 0, 0 as if it stood over the arch's crown (what its colours run across)
    const Element box{-c.W / 2, -0.75f * c.H, c.W / 2, 0.25f * c.H};
    enum Kind : int { kGlobe, kArcs, kArcsBeat, kHit, kBar, kMark, kRing, kSpot, kLevel, kGround, kRate, kFire }; // (kFire last: + its FireKind)
    auto slot = [&](Kind kind, Hash what, const Look& lk, float light, const Pose& pose, const auto& draw) {
        what.I(0x5350 + kind).I(static_cast<int64_t>(c.lookKey)).I(static_cast<int64_t>(st.lookKey)).F(u);
        Lists* o = c.Own(what.h, light, pose);
        if (!o)
            return what.h;
        Painter q = c.p.With(*o, lk);
        q.Into(box);
        draw(q, *o);
        if (!q.ok)
            c.p.ok = false, c.p.why = q.why;
        return what.h;
    };
    // a straight line from a to b (one shape a width and colour: one long, its pose stretching it); none over a panel
    auto bar = [&](const P& a, const P& b, float w, int fam, float al, float light) {
        const float n = hypotf(b.x - a.x, b.y - a.y);
        if (n > 1 && light > 0 && std::none_of(st.panels.begin(), st.panels.end(), [&](const Box& x) { return x.Crossed(a, b); }))
            slot(kBar, Hash().F(w).I(fam).F(al), orange, light, Pose::Turn(a, {(b.x - a.x) / n, (b.y - a.y) / n}, n),
                 [&](Painter& q, Lists& o) { q.SoftLine({{0, 0}, {1, 0}}, 0, w, fam, 0, al, o.v[kLInk]); });
    };
    // ---- the globe, under all: its dark disc, the equator (the ship's own level), the outline, the ship's mark, the nose's notch
    if (st.globe)
        slot(kGlobe, Hash().F(st.r).I(st.scope), c.p.LookOf(), 1, Pose::At({st.cx, st.cy}), [&](Painter& q, Lists& o) {
            const float r = st.r, sn = sinf(st.eye.pitch * kRad);
            if (!st.scope) // (in the list's panel its body is the bed)
                q.Fill(Circle({}, r * k.bedR, r * k.bedR, 36), kColDark, 0, k.bedA, o.v[kLDim]);
            q.SoftLine(Circle({}, r, r * sn, 36), 0, std::max(1.0f, k.equatorW * c.u), kFamIce, 0, k.equatorA, o.v[kLInk]);
            q.SoftLine(Circle({}, r, r, 44), 0, std::max(k.rimPx, k.ringW * c.u), kFamIce, 0, k.ringA, o.v[kLInk]);
            auto level = [&](float x, float z) { return P{x * r, -z * r * sn}; }; // (a point of the ship's level, z ahead)
            q.Fill({level(0, 0.34f), level(0.17f, -0.20f), level(0, -0.09f)}, kFamIce, 0.5f, 0.85f, o.v[kLInk]);
            q.Fill({level(0, 0.34f), level(0, -0.09f), level(-0.17f, -0.20f)}, kFamIce, 0.5f, 0.85f, o.v[kLInk]);
            const P nose = level(0, 1);
            q.Line({nose, {nose.x, nose.y - std::max(3.0f, 0.006f * c.H)}}, 1.4f, kFamIce, k.ringA);
        });
    // ---- the hoops in third person (OW 1756, 1850): the ship's level at the shell and inside it, as the eye sees them (its depth
    // too). A level ring is the same at any yaw: painted at the pitch's whole degree, the radius on the Grid and no roll, round
    // 0, 0; the pose turns it by the roll and makes up the rest. Each kept as painted for the next frame's world pass
    // (SphereWorld), which posed and drew them this frame already when `hoopsInWorld`: here then at no light
    SphereState& kept = *static_cast<SphereState*>(c.e.kindState.get());
    kept.nHoops = 0, kept.hoopsAt = c.in.frameNo;
    if (!st.globe)
    {
        const float p0 = Step(st.eye.pitch, k.levelStep), r0 = Grid(st.r);
        const Pose pose = HoopPose(st, r0, p0);
        const SphereAt level = LevelAt(r0, p0, st.depth);
        const float w = std::max(1.0f, k.levelW * c.u);
        for (const auto& [share, al] : {std::pair<float, float>{1.0f, k.levelA}, {k.levelIn, k.levelInA}})
            if (al > 0 && kept.nHoops < 2)
                kept.hoops[kept.nHoops++] = {slot(kLevel, Hash().F(r0).F(p0).F(st.depth).F(share).F(al).F(w), c.p.LookOf(), c.in.hoopsInWorld ? 0.0f : 1.0f, pose,
                                                  [&](Painter& q, Lists& o) {
                                                      std::vector<P> pts;
                                                      for (int i = 0; i <= kHoopN; ++i)
                                                          pts.push_back(level.At(HoopDir(share, i)));
                                                      q.SoftLine(pts, 0, w, kFamIce, 0, al, o.v[kLInk], &o.of);
                                                  }),
                                             r0, p0, share};
    }
    // ---- the ring: its arcs (degrees from up, clockwise), painted on the Grid and at a height of its eighths
    const float rx = Grid(st.r), flat = Step(st.ringK, 1 / 8.0f), ry = rx * flat;
    // ... and slid along it by its pose: `by` degrees on from where it is painted, at the ring's true height
    auto ring = [&](float by) {
        const float scale = st.r / rx, co = scale * cosf(by * kRad), si = scale * sinf(by * kRad);
        return Pose{co, -si / flat, si * st.ringK, co * st.ringK / flat, st.cx, st.cy};
    };
    auto arc = [&](const Side& s, float span) {
        const float from = s.at - span / 2, to = s.at + span / 2;
        std::vector<P> pts;
        const int n = std::max(4, static_cast<int>((to - from) / 7)); // (7 degrees a step: under half a pixel off the curve)
        for (int i = 0; i <= n; ++i)
        {
            const float d = (from + (to - from) * i / n) * kRad;
            pts.push_back({rx * sinf(d), -ry * cosf(d)});
        }
        return pts;
    };
    // its lasting warnings in the alarm red: each missile's side (new: on the beat; arcs that meet are one), the tail's: the
    // warnings' line and, over the globe's white outline, its own red
    auto warn = [&](const Side& s, float span, float w, bool beats) {
        Hash h;
        h.F(s.at).F(span).F(w).I(beats).F(rx).F(ry);
        slot(kArcs, h, red, 1, ring(s.by), [&](Painter& q, Lists& o) {
            BeatPart(c, o, box, red, arc(s, span), false, w, 1, beats, false, edges);
            q.SoftLine(arc(s, span), 0, std::max(k.rimPx, k.arcCore * w * c.u), kFamFrame, 0.10f, beats ? 0.6f : 1.0f, o.v[kLInk]);
        });
        if (beats)
            slot(kArcsBeat, h, red, st.beat, ring(s.by), [&](Painter&, Lists& o) { BeatPart(c, o, box, red, arc(s, span), false, w, 1, beats, true, edges); });
    };
    for (const Arc& a : st.arcs)
        warn(a.side, a.span, k.arcW, st.fresh);
    if (st.tail)
        warn(st.tailSide, k.tailSpan, k.tailW, false);
    // the hits' sides (OW 1478: a flash in the alarm red)
    for (const HitArc& a : st.hits)
    {
        if (!(c.e.life->fx > 0)) // (the flashes off: no hit's side at all, not even its dark underlay)
        {
            c.Own(1);
            continue;
        }
        const float big = Step(a.big, 1 / 8.0f);
        // (its light at the flashes' share, LifeNow::fx)
        slot(kHit, Hash().F(a.side.at).F(big).F(rx).F(ry), red, HitLight(k, a, c.m.given.t, *c.e.life) * c.e.life->fx, ring(a.side.by), [&](Painter& q, Lists& o) {
            const float w = std::max(k.hitWPx, k.hitW * u * big);
            const std::vector<P> pts = arc(a.side, k.arcSpan);
            q.SoftLine(pts, 0, w + 3 * u, kColDark, 0, 0.5f, o.v[kLDim]);
            q.SoftLine(pts, 0, w, kFamFrame, 0, 1, o.v[kLInk]);
            q.SoftLine(pts, 0, std::max(1.0f, 0.35f * w), kColWhite, 0, big, o.v[kLInk]);
        });
    }
    // ---- what flies at us, under every mark; the missiles and what lands over them (below)
    auto fire = [&](const std::vector<FirePart>& parts) {
        for (const FirePart& p : parts) // (none over a panel)
            if (std::none_of(st.panels.begin(), st.panels.end(), [&](const Box& x) { return x.Meets({p.pose.x0, p.pose.y0}, 0); }))
                slot(static_cast<Kind>(kFire + p.kind), Hash().F(p.a).F(p.b), orange, p.light, p.pose, [&](Painter& q, Lists& o) { PaintFire(q, p, u, o); });
    };
    fire(st.fire.under);
    // ---- the threats' marks (the last drawn lies on top: the most urgent)
    const P mid{st.cx, st.cy};
    const MarkSlot markSlot = [&](const Hash& key, float light, const Pose& pose, const std::function<void(Painter&, Lists&)>& paint) {
        slot(kMark, key, orange, light, pose, paint);
    };
    // a live picture's quad, into the kept block's host list (made again only when its key, StampHost, changed), drawn where the
    // baked picture it stands for is: after the models' layer, so over the cues and bolts (kLInk), under the missiles and words as that one
    const MarkHost markHost = [&](const P (&q)[4], uint32_t argb, const float (&uv)[8]) {
        const uint32_t col[4] = {argb, argb, argb, argb};
        c.p.TexQuad(q, col, uv, c.e.host);
        c.e.hostTex = kHostShips, c.e.hostLayer = kLModel, c.e.hostDrawn = c.e.host.size();
    };
    const float sw = std::max(1.0f, u), fh = std::max(k.footPx, k.foot * u), fw = std::max(1.0f, k.footW * u);
    for (size_t n = st.spots.size(); n > 0; --n)
    {
        const Spot& d = st.spots[n - 1];
        const P at = d.m.at;
        const float len = d.m.len;
        // its stalk and foot; stood aside: a dashed tie to its true place, ringed (OW 1163 "Ringed"); the one it stood aside
        // for: a white diamond there
        // (what stands beside it shrinks with it: Spot::shrink, 1 in the globe; a line that would be under a pixel wide stays one,
        // its light the rest)
        // (the tie's length too: the step aside is of the shrunk mark's size)
        const Thin stalk = Shrunk(sw, d.shrink), rim = Shrunk(fw, d.shrink);
        const float footA = (0.5f + 0.4f * d.L) * d.back * rim.light;
        const bool apart = fabsf(d.side) > 1, tall = !apart && hypotf(d.foot.x - d.tip.x, d.foot.y - d.tip.y) > 2 * fh;
        if (apart)
        {
            const P aside{d.tip.x - d.in.y * d.side, d.tip.y + d.in.x * d.side};
            for (int i = 0; i < 2; ++i)
                bar(Toward(d.tip, aside, (i + 0.25f) / 2), Toward(d.tip, aside, (i + 0.75f) / 2), stalk.w, kFamFrame, 1, 0.8f * d.back * stalk.light);
            slot(kRing, Hash().F(fh), orange, d.back, Pose::At(d.tip, d.shrink), [&](Painter& q, Lists& o) { q.SoftLine(Circle({}, fh, fh, 6), 0, sw, kFamFrame, 0, 1, o.v[kLInk]); });
        }
        const float readDim = d.way != 0 ? k.rateStalk : 1.0f; // (a read shows: its stalk and foot step back from it)
        if (tall)
            bar(at, d.foot, stalk.w, kFamFrame, 1, (k.stalkA0 + k.stalkA1 * d.L) * d.back * stalk.light * readDim);
        if (tall && st.globe) // (the globe: the foot's tick, as approved)
            bar({d.foot.x - fh, d.foot.y}, {d.foot.x + fh, d.foot.y}, rim.w, kFamFrame, 1, footA * readDim);
        if (!apart && !st.globe)
        {
            // its own ring on the level round the foot (OW 1756: "a broken ring is hostile"), painted level on the Grid at its
            // eighths of height, the pose turning it as the level lies there and making up the rest; its whole size (never under
            // the foot's half width) as its mark's before the size by distance
            const float R = std::max(fh, k.footRing * len / d.shrink) * d.shrink, R0 = Grid(R), k0 = std::max(0.125f, Step(d.ground.k, 1 / 8.0f));
            // (its pose's height and turn in steps a still mark keeps: a 64th, a whole degree)
            const float kq = std::max(1 / 64.0f, Step(d.ground.k, 1 / 64.0f)), tq = roundf(d.ground.turn / kRad) * kRad;
            const float gx = R / R0, gy = gx * kq / k0, gc = cosf(tq), gs = sinf(tq);
            const float gw = rim.w;
            const bool dashed = d.hostile && k.footDash > 0;
            slot(kGround, Hash().F(R0).F(k0).F(gw).I(dashed).I(k.footDash), orange, footA, Pose{gc * gx, -gs * gy, gs * gx, gc * gy, d.foot.x, d.foot.y},
                 [&](Painter& q, Lists& o) {
                     const int n = dashed ? 2 * k.footDash : 1, m = dashed ? std::max(2, 16 / k.footDash) : 36; // (broken: dashes and gaps alike)
                     for (int i = 0; i < n; i += dashed ? 2 : 1)
                     {
                         std::vector<P> pts;
                         for (int j = 0; j <= m; ++j)
                         {
                             const float t = 2 * kPi * (i + static_cast<float>(j) / m) / n;
                             pts.push_back({R0 * cosf(t), R0 * k0 * sinf(t)});
                         }
                         q.SoftLine(pts, 0, gw, kFamFrame, 0, 1, o.v[kLInk]);
                     }
                 });
        }
        if (d.first)
            slot(kSpot, Hash().F(fh), orange, 1, Pose::At(d.tip, d.shrink), [&](Painter& q, Lists& o) { q.Fill({{0, -fh}, {fh, 0}, {0, fh}, {-fh, 0}}, kColWhite, 0, 1, o.v[kLInk]); });
        if (d.reach || d.target)
            slot(kRing, Hash().F(d.m.rest).I(d.reach).I(d.target).I(2), orange, d.back, Pose::At(at, len / d.m.rest), [&](Painter& q, Lists& o) { PaintCues(q, d.reach ? k.reachA : 0.0f, d.target, d.m.rest, u, o); });
        if (d.aimed && k.tick > 0) // its nose is on us: a white line ahead of it
        {
            const float far = std::max(1.0f, hypotf(mid.x - at.x, mid.y - at.y)), from = 0.45f * len / far, to = from + k.tick * len / far;
            bar(Toward(at, mid, from), Toward(at, mid, to), std::max(2.0f, 1.6f * u) + std::max(3.0f, 3 * u), kColDark, 0.6f, d.m.light);
            bar(Toward(at, mid, from), Toward(at, mid, to), std::max(2.0f, 1.6f * u), kColWhite, 1, d.m.light);
        }
        // closing or leaving (SphereLook::rate): chevrons outside its mark on its line to the own ship - pointing in and marching
        // in while it closes, thin, dim and marching out while it leaves; two when fast. One shape a size (its half height on the
        // Grid), posed and lit: nothing is painted again while they march. None over a panel
        if (d.way != 0)
        {
            const bool closes = d.way > 0;
            const RateRead g = RateOf(k, len, u, d.way);
            const int count = g.count;
            const bool tick = g.tick;
            const float h = g.h, h0 = tick ? h : Grid(h), run = g.run, from = g.from, hot = k.rateHot;
            const P out{-d.in.x, -d.in.y}, point = closes ? d.in : out;
            const float phase = c.e.life->moves ? static_cast<float>(fmod(c.m.given.t / (count > 1 ? 0.6f * k.rateS : k.rateS), 1.0)) : 0.5f;
            for (int i = 0; i < count; ++i)
            {
                const float s = (static_cast<float>(i) + phase) / static_cast<float>(count); // (0 .. 1 along its march, the way it points)
                const float far = from + (closes ? 1 - s : s) * run;
                const P p{at.x + out.x * far, at.y + out.y * far};
                const float light = (c.e.life->moves ? 0.5f + 0.5f * sinf(kPi * s) : 1.0f) * (closes ? k.rateIn : k.rateOut) * d.back;
                if (std::any_of(st.panels.begin(), st.panels.end(), [&](const Box& x) { return x.Meets(p, h); }))
                    continue;
                slot(kRate, Hash().F(h0).I(closes).I(tick).F(hot), orange, light, Pose::Turn(p, point, h / h0, h / h0), [&](Painter& q, Lists& o) {
                    // (by shape and colour as well as way: closing a filled arrowhead, white-hot; leaving an open chevron in the
                    // house's ice white; a far ship's: one thin pointed tick in the same two colours)
                    const std::vector<P> pts{{tick ? -0.7f * h0 : -h0, -h0}, {0, 0}, {tick ? -0.7f * h0 : -h0, h0}};
                    const float w = tick ? std::max(1.5f, 1.5f * u) : std::max(1.5f, 0.28f * h0);
                    q.SoftLine({pts[0], pts[1], pts[2], closes && !tick ? pts[0] : pts[2]}, 0, w + std::max(1.5f, 1.5f * u), kColDark, 0, 0.6f, o.v[kLDim]);
                    if (closes && !tick)
                        q.Fill(pts, kFamFrame, hot, 1, o.v[kLInk]);
                    else
                        q.SoftLine(pts, 0, w, closes ? kFamFrame : kFamIce, closes ? hot : 0.0f, 1, o.v[kLInk]);
                });
            }
        }
        if (d.m.asks)
            c.e.seats.push_back(d.m.Seat());
        DrawThreatMark(d.m, markSlot, c.chrome ? markHost : MarkHost());
    }
    // ---- the missiles and what lands, over every mark (hud2_reticle.md row 72)
    fire(st.fire.over);
}

bool HoopsPainted(const ElementOut& e)
{
    const SphereState* st = static_cast<const SphereState*>(e.kindState.get());
    return st && st->nHoops > 0;
}
bool ScopeStands(const ElementOut& e, float* room)
{
    const SphereState* st = e.row && e.row->kind == kElSphere ? static_cast<const SphereState*>(e.kindState.get()) : nullptr;
    if (!st || !e.shown || !e.ok || !st->scope)
        return false;
    if (room)
        std::copy(st->room, st->room + 4, room);
    return true;
}

bool SphereWorld(ElementOut& e, const SphereLook& k, const Aim& a, WorldView& v, uint32_t frameNo, std::vector<V>& out, const char*& why)
{
    out.clear();
    SphereState* st = static_cast<SphereState*>(e.kindState.get());
    if (!st || !frameNo || st->hoopsAt + 1 != frameNo || !st->nHoops)
        return why = "no hoops in the last frame (the globe, no threat, or no sphere drawn)", false;
    if (!(v.depth > 0) || !(v.sx > 0) || !(v.p10 > 0) || !(v.p14 < 0) || !Placed(a.eyeYaw, a.eyePitch))
        return why = "the camera or the world's projection unread", false;
    if (st->scope) // (the player's choice put it in the list's panel, SphereWorn: never solved round the ship here)
        return why = "the sphere stands in the list's panel", false;
    // the place, for this frame (the frame's measure takes it: placedFor) - from the frame before: the panels and the arch it keeps
    // clear of, its unit and its screen
    if (const char* no = SolvePlace(k, a, e.others, st->hudU, st->W, st->H, *st))
        return why = no, false;
    st->placedFor = frameNo;
    if (st->globe)
        return why = "the globe", false;
    const float metres = st->r * v.depth / v.sx; // (the shell's radius at the ship's depth, m)
    if (!(metres < v.depth))
        return why = "the camera inside the shell", false;
    // a sphere moved clear of the arch or a panel (13 Dec, SaveG004 at 1920x1080: 108 px up in the chase view, 79 px in the
    // turret's) is a shell round a point at the ship's depth moved so on the screen: its points' depths stand for it as drawn,
    // so what hides it lies in front of it there - kept so, no refusal by the shift (the lead, 13 Dec). Any nearer world object
    // hides it, not only the own hull (decided with it)
    v.shift = hypotf(st->cx - (a.sx0.v + a.sx1.v) / 2 * st->W, st->cy - (a.sy0.v + a.sy1.v) / 2 * st->H);
    // a hoop's point seen from this eye is the painted one (from yaw 180) turned by the eye's yaw; its depth: the ship's middle's
    // and the shell's radius along the camera's view (its axis turned away from the camera's place, whatever the game's sign)
    V3 ax = v.view;
    if (Dot(ax, ShipDir(a.eyeYaw.v, a.eyePitch.v)) > 0)
        ax = {-ax.x, -ax.y, -ax.z};
    const float turn = (st->eye.yaw - 180) * kRad, ct = cosf(turn), sn = sinf(turn);
    for (int h = 0; h < st->nHoops; ++h)
    {
        const SphereState::Hoop& o = st->hoops[h];
        const Slot* sl = nullptr;
        for (size_t i = 0; i < e.slotsUsed && i < e.slots.size() && !sl; ++i)
            if (e.slots[i].key == o.key)
                sl = &e.slots[i];
        if (!sl || sl->v.v[kLInk].empty() || sl->v.of.size() != sl->v.v[kLInk].size())
            return out.clear(), why = "a hoop's painted slot not kept", false;
        float z[kHoopN + 1]; // (each point's depth: its vertices', Lists::of)
        for (int i = 0; i <= kHoopN; ++i)
        {
            const V3 d = HoopDir(o.share, i), w{d.x * ct + d.z * sn, 0, d.z * ct - d.x * sn};
            const float zv = v.depth + metres * Dot(w, ax);
            z[i] = std::min(1.0f, std::max(0.0f, v.p10 + v.p14 / zv));
        }
        const Pose pose = HoopPose(*st, o.r0, o.p0);
        const float fade = Slot::Dimmed(sl->fade * v.opacity);
        for (size_t i = 0; i < sl->v.of.size(); ++i)
        {
            V p = sl->v.v[kLInk][i];
            const P s = pose.Of(p.x, p.y);
            p.x = s.x, p.y = s.y, p.z = z[std::min<int>(sl->v.of[i], kHoopN)];
            p.col = ScaleAlpha(p.col, fade);
            out.push_back(p);
        }
    }
    return !out.empty() || (why = "no hoop painted", false);
}
} // namespace h2
