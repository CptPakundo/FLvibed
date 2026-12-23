// THE ONE PLATE'S ACCENTS (PLATELOOK, 21 Dec 2026). The plate everything pressed stands on is TODAY'S, whole (h2_winparts.cpp ButtonPlate,
// h2_list.cpp PaintRowCell, uiskin.cpp DrawModPlates: the maintainer, 21 Dec 2026, OW 2526: the three contenders "lost some of the lit
// holographic look that we already have today, so they're all rejected. Maybe have what we have today get a small percentage of the unique
// properties of the various contenders integrated into it"). This file is that small share, drawn OVER today's plate and inside its box:
//   the leaning sheet's FOOT LIGHT: light rising from the plate's foot and fading upward,
//   the key's TOP LIGHT AND SIDE SHADE: a lit line under its upper edge, a soft shade along its two sides,
//   the frame's CORNER LINES: a short line running in from each corner.
// It is drawn from a DESCRIPTION and nothing else (the maintainer, OW 2466, 2473-2476: "a UI factory for ANYTHING else moving forward"):
// the box on the screen (px), its kind (what the control is), its state, a colour of its own where it has one; the look's values
// (PlateInk) are the frame's. Plain triangles in three coats, each vertex with its own colour: HUD 2's painter (h2_plate.cpp Plate) and
// the older kit under the game's interface (uiskin.cpp DrawModPlates: a caught game or mod window's buttons) call this one function.
// ITEM OR BUTTON, the one rule (PlateActs; the maintainer, 21 Dec 2026, OW 2484-2490): a press that does something beyond choosing or
// showing - buys, sells, launches, commits, ends a mission, jettisons - is a BUTTON; choosing, showing, sorting, switching a view is an
// ITEM. An item at rest lies flat: a trace of the foot light and nothing more; under the hand or as the chosen one it takes a share of
// all three. A button carries all three always, more under the hand; pressed, its top light turns to shade. A dangerous action is a
// button in its own colour (PlateAsk::rgb), no third kind. A control HUD 2 has never seen: its kind from the game's own control where
// that says it (uiskin.cpp), else PlateKindGuess from its box, the fallback kPlateCaught.
// EVERYTHING INSIDE THE BOX, and light only added to today's: no ground of today's plate is covered, the gap between two entries stays
// as it is (the lists' rule, tools\bench\flight\plates.h), the box, its words and what a click presses never move.
// Pure: no painter, no game, no clock, no mutable static (tools\test\module_lint.py BENCH_CORE).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace h2
{
enum PlateKind : int
{
    kPlateTab = 0, // a tab of a head or of a list: shows a page (an item)
    kPlateHead,    // a table's column head, pressed to sort (an item)
    kPlateRow,     // a list's entry: chosen (an item)
    kPlateVerb,    // a button with a verb on it: it acts (a card's, CHECKOUT, a question's answer, a game's own button)
    kPlateToggle,  // a switch in a column of them: switches a view (an item)
    kPlateCaught,  // a caught window's control that says nothing of itself: the fallback (an item)
    kPlateKinds
};
enum PlateState : int
{
    kPlateAtRest = 0,
    kPlateHover,   // the hand on it (the pad's, or the mouse's pointer)
    kPlateLit,     // it is the one open, on or sorting
    kPlatePressed,
    kPlateOff,     // it answers nothing now
    kPlateStates
};
// a button's state by how lit it stands (2 pressed, 1 under the hand, 0 at rest: the verbs' and the cards' `lit`), the one map
inline int PlateOfLit(int lit) { return lit == 2 ? kPlatePressed : lit == 1 ? kPlateHover : kPlateAtRest; }
// a tab's (2 the open one, 1 under the hand or waiting, 0 at rest: h2_winkit.h TabLit)
inline int PlateOfTab(int lit) { return lit == 2 ? kPlateLit : lit == 1 ? kPlateHover : kPlateAtRest; }
struct PlateAsk
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0; // on the screen, px
    int kind = kPlateCaught;
    int state = kPlateAtRest;
    uint32_t rgb = 0; // a colour of its own, 0xRRGGBB (a dangerous action's); 0: the frame's
};
struct PlateInk
{
    int look = 0;             // 1: the accents are drawn (0: none, today's plate alone)
    float u = 1;    // the panels' unit, px
    float H = 1080; // the screen's height
    uint32_t frame = 0x1E78FF, white = 0xE8F4FF, dark = 0x0A0C1A; // 0xRRGGBB
};
enum PlateCoat : int
{
    kCoatDark = 0, // shade, laid over today's plate
    kCoatLight,    // light, added to it where the drawer can add
    kCoatInk,      // the sharp lines, over both
    kCoats
};
struct PlateV
{
    float x, y;
    uint32_t argb;
};
struct PlateOut
{
    std::vector<PlateV> v[kCoats]; // triangle lists
    size_t Count() const { return v[0].size() + v[1].size() + v[2].size(); }
};
constexpr int kPlateLooks = 1;
// THE LIGHT OF THE ONE IN HAND, one owner for every window (C2, the maintainer, 23 Dec 2026, OW 2858: "about halfway" between the row's own colour
// with a gold edge and the older row filled gold): gold light from the edge inward - a line's glow, this much of it, kHandGold -, the house's own
// light in it down to kHandHouse, its edge kHandWide px of 1080 wider than its neighbours' and its bar kHandBar as wide. Added light, no ground:
// under its words' middle the house's colour stays. Dark Mode: a thin edge and a plain bar, no light inward, half of it outward
constexpr float kHandGold = 1.3f, kHandHouse = 0.2f, kHandWide = 1.7f, kHandBar = 1.7f, kHandHeld = 0.75f, kHandDarkOut = 0.5f;
inline float HandBar(bool dark) { return dark ? 1.0f : kHandBar; }
// ... inward at the player's glow (Look::glowK): held back above the balance, as its words stand on it
inline float HandGold(bool dark, float glow) { return dark ? 0.0f : kHandGold * powf(std::max(1.0f, glow), -kHandHeld); }
// THE ONE IN HAND where no painter of HUD 2's draws (a mod's window, what is left of the game's own windows; h2_winkit.h InHand is the rule and draws
// HUD 2's): its edge `edge` px wide in the hand's yellow just inside the box, `cut` px off its corners top left and bottom right (0: square), its
// light fading out over `reach` px round it and inward from it, by the same numbers, and with `bar` > 0 a bar so wide inside its left side: an entry of a list
struct HandAsk
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0, cut = 0, edge = 1, reach = 0, bar = 0;
    float glow = 1; // the player's (Look::glowK)
    bool dark = false;
    uint32_t rgb = 0xFFE240;
    float alpha = 1;
};
inline bool PlateInHand(int kind, int state) { return state == kPlateHover && (kind == kPlateRow || kind == kPlateToggle); } // (an entry the hand walks)

// TODAY'S PLATE ITSELF, the one description under the accents (FACTORY F1, the maintainer, OW 2476-2478: one set of parts drawn alike for
// our pages and every caught window): its outline cut at the top left and the bottom right `cut` (u), a fill of the frame's colour mixed
// to white by `white` at `a`, a rim `rim` (u, a pixel at the least) at `rimA`. By how lit it stands (PlateOfLit's numbers: 2 pressed, 1
// under the hand, 0 at rest) and whether the look is Dark Mode's (a thin edge, Look::edge > 0: no white in the fill, the rim a line no
// brighter than the edge, or the hand's kHandRim). HUD 2's painter draws it (h2_winparts.cpp ButtonPlate), and the older kit under the
// game's interface draws the same numbers for a caught window's button (uiskin.cpp DrawModPlates)
struct PlateBody
{
    float cut = 6, white = 0, a = 0, rim = 1.2f, rimA = 0;
    bool lit = false;
};
constexpr float kPlateHandRim = 0.55f; // (Dark Mode: the rim of the one in hand, of its colour's light: h2_winparts.cpp CutRim's kHandRim)
inline PlateBody PlateBodyOf(int lit, bool dark)
{
    PlateBody b;
    b.white = dark ? 0 : lit == 2 ? 0.7f : lit == 1 ? 0.45f : 0.2f;
    b.a = dark ? (lit == 2 ? 0.4f : lit == 1 ? 0.3f : 0.16f) : (lit == 2 ? 0.6f : lit == 1 ? 0.42f : 0.16f);
    b.rimA = lit ? 1.0f : 0.6f, b.lit = lit > 0;
    return b;
}
// its rim's width in px at the unit `u`
inline float PlateRimPx(const PlateBody& b, float u) { return std::max(1.0f, roundf(b.rim * u)); }
// its rim's light in Dark Mode (`edge`: the look's thin edge, 0 none): as CutRim quiets an edge
inline float PlateRimA(const PlateBody& b, float edge) { return edge > 0 ? std::min(b.rimA, b.lit ? kPlateHandRim : edge) : b.rimA; }

// the one rule: does a press of it do something beyond choosing or showing? (a button; else an item)
inline bool PlateActs(int kind) { return kind == kPlateVerb; }
// a control never seen that says nothing of itself, from its box alone (H: the screen's height): wide and low is a verb, small and
// square a toggle, else the fallback
inline int PlateKindGuess(float w, float h, float H)
{
    if (!(w > 0 && h > 0))
        return kPlateCaught;
    if (w >= 2.2f * h && h <= 0.08f * H)
        return kPlateVerb;
    if (w <= 1.3f * h && h <= 1.3f * w && h <= 0.05f * H)
        return kPlateToggle;
    return kPlateCaught;
}

namespace plate
{
struct Pt
{
    float x, y;
};
inline uint32_t Argb(uint32_t rgb, float a)
{
    const float c = a < 0 ? 0 : a > 1 ? 1 : a == a ? a : 0;
    return static_cast<uint32_t>(c * 255.0f + 0.5f) << 24 | (rgb & 0xFFFFFF);
}
inline uint32_t Mix(uint32_t a, uint32_t b, float t)
{
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    const auto ch = [&](int s) { return static_cast<uint32_t>(static_cast<float>((a >> s) & 0xFF) * (1 - t) + static_cast<float>((b >> s) & 0xFF) * t + 0.5f) << s; };
    return ch(16) | ch(8) | ch(0);
}
// its corners' cut as today's plate cuts them (u; under 0: that share of its shorter side)
inline float CutOf(int kind)
{
    static constexpr float k[kPlateKinds] = {6, 6, 7, 6, 7, -0.28f};
    return k[kind >= 0 && kind < kPlateKinds ? kind : kPlateCaught];
}
struct Maker
{
    const PlateAsk& a;
    const PlateInk& k;
    PlateOut& o;
    int st;
    bool acts;
    float cut, line;
    uint32_t base;
    Maker(const PlateAsk& ask, const PlateInk& ink, PlateOut& out) : a(ask), k(ink), o(out)
    {
        st = a.state >= 0 && a.state < kPlateStates ? a.state : kPlateAtRest;
        acts = PlateActs(a.kind);
        const float w = a.x1 - a.x0, h = a.y1 - a.y0;
        cut = CutOf(a.kind), cut = std::min(cut < 0 ? -cut * std::min(w, h) : cut * k.u, std::min(w, h) / 2);
        line = std::max(1.0f, roundf(k.u));
        base = a.rgb ? a.rgb & 0xFFFFFF : k.frame;
    }
    float By(float rest, float hover, float lit, float pressed, float off) const
    {
        const float v[kPlateStates] = {rest, hover, lit, pressed, off};
        return v[st];
    }
    void Tri(int coat, Pt p0, uint32_t c0, Pt p1, uint32_t c1, Pt p2, uint32_t c2)
    {
        if (!((c0 | c1 | c2) >> 24))
            return;
        o.v[coat].push_back({p0.x, p0.y, c0}), o.v[coat].push_back({p1.x, p1.y, c1}), o.v[coat].push_back({p2.x, p2.y, c2});
    }
    void Quad(int coat, Pt p0, uint32_t c0, Pt p1, uint32_t c1, Pt p2, uint32_t c2, Pt p3, uint32_t c3) { Tri(coat, p0, c0, p1, c1, p2, c2), Tri(coat, p0, c0, p2, c2, p3, c3); }
    void Segment(int coat, Pt p0, Pt p1, float w, uint32_t c0, uint32_t c1) // a line `w` px wide between two points
    {
        const float ex = p1.x - p0.x, ey = p1.y - p0.y, len = sqrtf(ex * ex + ey * ey);
        if (!(len > 0))
            return;
        const float nx = -ey / len * w / 2, ny = ex / len * w / 2;
        Quad(coat, {p0.x + nx, p0.y + ny}, c0, {p1.x + nx, p1.y + ny}, c1, {p1.x - nx, p1.y - ny}, c1, {p0.x - nx, p0.y - ny}, c0);
    }
    void Draw()
    {
        // (today's plate has its edge on its outline, a line wide, and its corners cut top left and bottom right: all of this stands
        // inside that edge)
        const float e = line, x0 = a.x0 + e, y0 = a.y0 + e, x1 = a.x1 - e, y1 = a.y1 - e, w = x1 - x0, h = y1 - y0, c = std::max(0.0f, cut - e);
        if (!(w > 4 * e && h > 4 * e))
            return;
        // how much of the key's and the frame's share: a button all of it, an item none at rest
        const float m = acts ? By(1, 1.25f, 1.1f, 1, 0.3f) : By(0, 0.7f, 0.6f, 0.7f, 0);
        const bool sunk = acts && st == kPlatePressed;
        // 1. THE FOOT LIGHT: from the foot up, fading; a trace of it on an item at rest
        if (const float foot = acts ? By(0.2f, 0.32f, 0.26f, 0.4f, 0.05f) : By(0.07f, 0.2f, 0.16f, 0.22f, 0); foot > 0)
        {
            const float rise = std::max(c + e, roundf(h * (acts ? 0.6f : 0.45f))), top = y1 - rise;
            const auto at = [&](float y) { return Argb(base, foot * (1 - (y1 - y) / rise)); };
            const Pt p[5] = {{x0, y1}, {x1 - c, y1}, {x1, y1 - c}, {x1, top}, {x0, top}};
            const uint32_t col[5] = {at(y1), at(y1), at(y1 - c), at(top), at(top)};
            for (int i = 1; i + 1 < 5; ++i)
                Tri(kCoatLight, p[0], col[0], p[i], col[i], p[i + 1], col[i + 1]);
        }
        if (!(m > 0))
            return;
        // 2. THE TOP LIGHT AND THE SIDE SHADE: a lit band under the upper edge (pressed: a shade there, the key is down), a soft shade
        // along the two sides
        {
            const float band = roundf((acts ? 3 : 2) * k.u), side = std::min(roundf((acts ? 8 : 5) * k.u), floorf(w / 4));
            const uint32_t lit = sunk ? Argb(k.dark, 0.45f) : Argb(Mix(base, k.white, 0.6f), std::min(1.0f, 0.5f * m)), none = lit & 0xFFFFFF;
            Quad(sunk ? kCoatDark : kCoatLight, {x0 + c, y0}, lit, {x1, y0}, lit, {x1, y0 + band}, none, {x0 + c, y0 + band}, none);
            const uint32_t shade = Argb(k.dark, std::min(1.0f, 0.3f * m)), clear = shade & 0xFFFFFF;
            Quad(kCoatDark, {x0, y0 + c}, shade, {x0 + side, y0 + c}, clear, {x0 + side, y1}, clear, {x0, y1}, shade);
            Quad(kCoatDark, {x1, y0}, shade, {x1, y1 - c}, shade, {x1 - side, y1 - c}, clear, {x1 - side, y0}, clear);
        }
        // 3. THE CORNER LINES: from each square corner a short line in toward the middle; at each cut corner a short line beside the cut,
        // parallel to it and inside it (a line across the cut would read as a cross on the edge)
        {
            const float len = std::min(roundf((acts ? 8 : 5) * k.u * std::min(1.0f, m)), floorf(std::min(w, h) / 3));
            const uint32_t from = Argb(Mix(base, k.white, 0.7f), std::min(1.0f, 0.75f * m)), to = Argb(Mix(base, k.white, 0.7f), 0.12f * m);
            Segment(kCoatInk, {x1, y0}, {x1 - len, y0 + len}, line, from, to);
            Segment(kCoatInk, {x0, y1}, {x0 + len, y1 - len}, line, from, to);
            // (beside the cut: `g` inside it, its ends short of the cut's own ends by the same)
            if (const float g = 3 * line; c > 3 * g)
            {
                const uint32_t mid = Argb(Mix(base, k.white, 0.7f), std::min(1.0f, 0.55f * m));
                Segment(kCoatInk, {x0 + c - g / 2, y0 + g * 1.5f}, {x0 + g * 1.5f, y0 + c - g / 2}, line, mid, mid);
                Segment(kCoatInk, {x1 - c + g / 2, y1 - g * 1.5f}, {x1 - g * 1.5f, y1 - c + g / 2}, line, mid, mid);
            }
        }
    }
};
} // namespace plate

// the accents of `ask`'s plate in the look `ink` as triangles, added to `out`, to be drawn over today's plate of the same box; false
// (nothing added): the look names none, or a box with no room
inline bool PlateDraw(const PlateAsk& ask, const PlateInk& ink, PlateOut& out)
{
    if (ink.look < 1 || ink.look > kPlateLooks || !(ask.x1 - ask.x0 >= 8 && ask.y1 - ask.y0 >= 8) || !(ink.u > 0)) // (no unit, a NaN too: nothing, fails closed; the drawing is the box's and the unit's alone)
        return false;
    plate::Maker(ask, ink, out).Draw();
    return true;
}
constexpr int kHandCorners = 6; // (a cut box's)
inline void HandDraw(const HandAsk& a, PlateOut& out)
{
    const float side = std::min(a.x1 - a.x0, a.y1 - a.y0);
    if (!(side > 2 * a.edge) || !(a.edge > 0))
        return;
    const auto ring = [&](float in, plate::Pt* p) {
        const float x0 = a.x0 + in, y0 = a.y0 + in, x1 = a.x1 - in, y1 = a.y1 - in, c = std::max(0.0f, std::min(a.cut, side / 2 - in));
        const plate::Pt q[kHandCorners] = {{x0 + c, y0}, {x1, y0}, {x1, y1 - c}, {x1 - c, y1}, {x0, y1}, {x0, y0 + c}};
        std::copy(q, q + kHandCorners, p);
    };
    const auto band = [&](int coat, float from, float to, uint32_t c0, uint32_t c1) {
        plate::Pt p[kHandCorners], q[kHandCorners];
        ring(from, p), ring(to, q);
        for (int i = 0; i < kHandCorners; ++i)
        {
            const int j = (i + 1) % kHandCorners;
            const PlateV quad[6] = {{p[i].x, p[i].y, c0}, {p[j].x, p[j].y, c0}, {q[j].x, q[j].y, c1}, {p[i].x, p[i].y, c0}, {q[j].x, q[j].y, c1}, {q[i].x, q[i].y, c1}};
            out.v[coat].insert(out.v[coat].end(), quad, quad + 6);
        }
    };
    const uint32_t whole = plate::Argb(a.rgb, a.alpha);
    // (laid over, not added: these shares of a line's glow at the edge, and the bends below, give what HUD 2's row shows - read off its picture)
    constexpr float kOverOut = 0.35f, kOverIn = 0.615f;
    if (a.reach > 0) // (two straight pieces for the glow's bend)
    {
        const float light = kOverOut * (a.dark ? kHandDarkOut : 1);
        const uint32_t lit = plate::Argb(a.rgb, a.alpha * light), mid = plate::Argb(a.rgb, a.alpha * light * 0.3f);
        band(kCoatLight, 0, -0.4f * a.reach, lit, mid), band(kCoatLight, -0.4f * a.reach, -a.reach, mid, a.rgb & 0xFFFFFFu);
    }
    if (const float in = std::min(1.0f, kOverIn * HandGold(a.dark, a.glow) * a.glow); in > 0)
    {
        constexpr float kHandDeep = 0.36f; // (of its height: gone before its words' middle)
        const float deep = std::max(a.edge, kHandDeep * side);
        const uint32_t lit = plate::Argb(a.rgb, a.alpha * in), mid = plate::Argb(a.rgb, a.alpha * in * 0.28f);
        band(kCoatLight, 0, 0.58f * deep, lit, mid), band(kCoatLight, 0.58f * deep, deep, mid, a.rgb & 0xFFFFFFu);
    }
    band(kCoatInk, 0, a.edge, whole, whole);
    if (a.bar > 0)
    {
        const float x = a.x0 + a.edge, y0 = a.y0 + std::max(a.cut, a.edge), y1 = a.y1 - a.edge;
        const PlateV quad[6] = {{x, y0, whole}, {x + a.bar, y0, whole}, {x + a.bar, y1, whole}, {x, y0, whole}, {x + a.bar, y1, whole}, {x, y1, whole}};
        out.v[kCoatInk].insert(out.v[kCoatInk].end(), quad, quad + 6);
    }
}
inline const char* PlateLookName(int look) { return look == 1 ? "today's with the accents" : "today"; }
} // namespace h2
