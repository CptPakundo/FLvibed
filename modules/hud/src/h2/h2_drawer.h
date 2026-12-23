// WHERE A PANEL'S DRAWER HAS ROOM (the maintainer, OW 1984-1986: panels never move and never overlap; OW 2609-2611: a drawer is a part of
// its panel, one outline). The weapons box's drawer comes out of the box's left side, toward the arch. Where the arch's rim is in the way (a 5:4
// screen at any size of the HUD) the drawer ends over the rim, so the outline has a step at its foot; where that is less than it holds, or
// the box itself is lower (a ship with one gun), it goes on over the box's top, beside what stands on the box: a second step. The box's own
// rows and what stands on it stay where they are.
// Pure measures over px: tests\unit\padboxes_test.cpp. Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE).
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace h2
{
// a circle nothing may stand on (the arch's rim; r 0: none)
struct DrawerRim
{
    float cx = 0, cy = 0, r = 0;
};
// the drawer against its box's outline (px): `left` of its left side, `rise` over its top, its own foot `foot` under the box's top (under 0: over it), its right end
// `over` right of the box's left side (0: it stands beside the box). What its content was laid out in: `rows` of its list, that list `under`
// its words, not beside them (h2_groupedit.h)
struct DrawerSeat
{
    float left = 0, rise = 0, foot = 0, over = 0;
    int rows = 0;
    bool under = false;
    bool Open() const { return left > 0 || rise > 0; }
};
struct DrawerBox
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0; // the panel's outline without its drawer
    DrawerRim rim;                        // (its room to keep already in r)
    float perch = 0;                      // where what stands on the panel begins (0: nothing does, the panel's right end)
};
// how low something from x0 to x1 may stand, `foot` at the lowest
inline float RimFoot(const DrawerRim& rim, float x0, float x1, float foot)
{
    const float d = rim.cx < x0 ? x0 - rim.cx : rim.cx > x1 ? rim.cx - x1 : 0;
    return !(rim.r > d) ? foot : std::min(foot, floorf(rim.cy - sqrtf(rim.r * rim.r - d * d)));
}
// ... and how low a corner's box may (the slide's own +1 px: Frame::Place, Clear)
inline float BoxFoot(const DrawerRim& rim, float x0, float x1, float foot) { return RimFoot({rim.cx, rim.cy, rim.r - 1}, x0, x1, foot); }
inline float DrawerFoot(const DrawerBox& b, float x0, float x1) { return RimFoot(b.rim, x0, x1, b.y1); }
// the seat of a drawer `w` x `h`; `joint`: the least of its side that must lie on the box's for the two to be one outline
inline DrawerSeat SeatDrawer(const DrawerBox& b, float w, float h, float joint)
{
    DrawerSeat s;
    float foot = DrawerFoot(b, b.x0 - w, b.x0);
    if (b.y1 - foot < 0.25f * joint) // (a step of a few px is no step: it stands that little further into the room round the rim)
        foot = b.y1;
    if (foot >= b.y0 + std::min(joint, b.y1 - b.y0))
    {
        s.left = w, s.foot = foot - b.y0, s.rise = std::max(0.0f, ceilf(h - s.foot));
        return s;
    }
    // (the rim is over the box's own top there: it stands on the box, its right end at what stands there too)
    // (... and the rim higher still where its left end is: that much higher, on a neck as wide as what of it is over the box)
    const float right = std::max(b.x0 + 0.5f * joint, b.perch > 0 ? b.perch : b.x1), x0 = std::min(b.x0, right - w);
    s.left = b.x0 - x0, s.over = right - b.x0, s.foot = s.left > 0 ? std::min(0.0f, DrawerFoot(b, x0, b.x0) - b.y0) : 0, s.rise = ceilf(h - s.foot);
    return s;
}

constexpr float kStepCut = 8;      // (u: the outline's new outer corners, cut as a panel's are)
constexpr float kDrawerJoint = 24; // (u: the least of a drawer's side on its panel's: SeatDrawer)
// the outline's two steps (px): nothing of it left of `x` under `foot`, nothing right of `over` over `top` (on: such a step is there)
struct DrawerStep
{
    float x = 0, foot = 0, over = 0, top = 0;
    bool low = false, high = false;
    bool Any() const { return low || high; }
};
inline DrawerStep StepOf(const DrawerSeat& s, float x0, float y0, float x1, float y1) // (the box's outline)
{
    DrawerStep t;
    t.x = x0, t.foot = y0 + s.foot, t.over = x0 + s.over, t.top = y0;
    t.low = s.left > 0 && t.foot < y1 - 0.5f, t.high = s.rise > 0 && t.over < x1 - 0.5f;
    return t;
}
// `pts` (Pt: x, y; clockwise) without its part in the quadrant beyond (qx, qy) toward (sx, sy); its two new outer corners cut by `cut`
template <class Pt> std::vector<Pt> WithoutCorner(const std::vector<Pt>& pts, float qx, float qy, float sx, float sy, float cut)
{
    std::vector<Pt> out;
    const size_t n = pts.size();
    const auto to = [](Pt a, Pt b, float by) { // (`by` px from a on the way to b, half of it at the most)
        const float l = hypotf(b.x - a.x, b.y - a.y), t = l > 0 ? std::min(0.5f, by / l) : 0;
        return Pt{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
    };
    const Pt q{qx, qy};
    for (size_t i = 0; i < n; ++i)
    {
        const Pt a = pts[i], b = pts[(i + 1) % n];
        float in = 0, off = 1; // (the part of a - b in the quadrant)
        const auto half = [&](float da, float db) {
            if (da <= 0 && db <= 0)
                off = -1;
            else if (da < 0)
                in = std::max(in, da / (da - db));
            else if (db < 0)
                off = std::min(off, da / (da - db));
        };
        half((a.x - qx) * sx, (b.x - qx) * sx), half((a.y - qy) * sy, (b.y - qy) * sy);
        const auto at = [&](float t) { return Pt{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; };
        const bool aIn = (a.x - qx) * sx > 0 && (a.y - qy) * sy > 0;
        if (!aIn)
            out.push_back(a);
        if (!(off > in))
            continue;
        if (!aIn)
        {
            const Pt e = at(in);
            out.push_back(to(e, a, cut)), out.push_back(to(e, q, cut)), out.push_back(q);
        }
        if (off < 1)
        {
            const Pt e = at(off);
            out.push_back(to(e, q, cut)), out.push_back(to(e, b, cut));
        }
    }
    std::vector<Pt> kept; // (no point twice)
    for (const Pt& p : out)
        if (kept.empty() || hypotf(p.x - kept.back().x, p.y - kept.back().y) > 0.01f)
            kept.push_back(p);
    while (kept.size() > 1 && hypotf(kept.front().x - kept.back().x, kept.front().y - kept.back().y) <= 0.01f)
        kept.pop_back();
    return kept;
}
template <class Pt> std::vector<Pt> Stepped(std::vector<Pt> pts, const DrawerStep& t, float cut)
{
    if (t.low)
        pts = WithoutCorner(pts, t.x, t.foot, -1, 1, cut);
    if (t.high)
        pts = WithoutCorner(pts, t.over, t.top, 1, -1, cut);
    return pts;
}
} // namespace h2
