// HUD 2's new renderer (h2_frame.h): placing, the blocks kept across frames, the dry plan and its cost, the presses.
#include "h2_frame.h"

#include "h2_arch12.h" // (the energy band, the player's option: Build)
#include "h2_barlook.h" // (what the bars wear: BarKeys)
#include "h2_edges.h" // a new objective's announcer (EdgesAnnounce)
#include "h2_gauge.h"
#include "h2_grow.h"
#include "h2_house.h"
#include "h2_input.h" // (PerformManeuver)
#include "h2_kinds.h"
#include "h2_modelpics.h"
#include "h2_panels_kit.h" // (RowMost: the widest a corner's panel takes)
#include "h2_pattern.h"
#include "h2_sense.h" // the calm layer: what calm hides, the pointer's reveal (CalmHides, CalmOver)
#include "h2_shipcell.h" // (the live ship in the card: its picture's key)
#include "h2_travel.h" // (the navigation line turned off: Build)
#include "h2_wire.h"
#include "ui/ease.h" // (a part under another program's window: uiease::Under)

#include "../arch_dress.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <optional>

namespace h2
{
namespace
{
const KindFns kKinds[kElKinds] = {
    {MeasureArch, KeysArch, PaintArch, true, true, &kPicShip},
    {MeasureCard, KeysCard, PaintCard, true, false, &kPicItem, nullptr, nullptr, nullptr, TallCard}, // (its goods': loot, a scan's list)
    {MeasureList, KeysList, PaintList, true, false, &kPicShape, nullptr, MostList},
    {MeasureWeapons, KeysWeapons, PaintWeapons, false, false, nullptr, nullptr, nullptr, nullptr, nullptr, WideWeapons},
    {MeasurePad, KeysPad, PaintPad, false, false, &kPicSupply, nullptr, nullptr, nullptr, TallPad, WidePad},
    {MeasureMiddle, KeysMiddle, PaintMiddle, false},
    {MeasureTravel, KeysTravel, PaintTravel, false},
    {MeasureNavLine, KeysNavLine, PaintNavLine, false},
    {MeasureLb, KeysLb, PaintLb, false}, // kElNearest (h2_lb.cpp: the five kinds of the pad's LB layer)
    {MeasureLb, KeysLb, PaintLb, false}, // kElPicker
    {MeasureLb, KeysLb, PaintLb, false}, // kElGoals
    {MeasureLb, KeysLb, PaintLb, false, false, &kPicIcon}, // kElLbHints (its actions' pictures)
    {MeasureLb, KeysLb, PaintLb, false, false, &kPicIcon}, // kElLbTop (likewise)
    {MeasureSense, KeysSense, PaintSense, false}, // kElSense (h2_sense.cpp)
    {MeasureSphere, KeysSphere, PaintSphere, false}, // kElSphere (h2_sphere.cpp)
    {MeasureEdges, KeysEdges, PaintEdges, false, false, &kPicWarning, &kPicIcon}, // kElEdges (h2_edges.cpp; the mode bar's pictures)
    {MeasureWindow, KeysWindow, PaintWindow, true, false, &kPicItem, &kPicIcon, nullptr, &kPicSaved}, // kElWindow (h2_window.cpp; its tabs' pictures)
    {MeasureSubs, KeysSubs, PaintSubs, false}, // kElSubs (h2_subs.cpp)
};

// ---- the anti-overlap rule (the maintainer, 5 Dec 18:41: "generalize it so that it'd automatically happen regardless of
// resolution or aspect ratio"; 22:5x: "Glows, blooms and other VFX that stretch beyond the panel itself are no reason to
// move panels. Only panels themselves must steer clear of each other. That includes the arch."). An element's extent is
// its outline alone - its box, or the arch's drawn rim (its circle: h2_arch.cpp, the outer rim's radius) - never its light:
// the arch's state (a low hull's or shield's glow) moves no panel. One rule for every element on every screen: two extents
// keep kExtentGap apart. No element is special: the arch, the panels, the pad, the comm head and the stand-ins' strips all
// place by it. (h2sizes round 4 measured each drawing's light and grew the extents by it; that measure is in git history,
// e81daacb6, if a report ever wants it: nothing measures light per frame.)
struct Ext
{
    bool circle = false;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0; // the box
    float cx = 0, cy = 0, r = 0;          // a circle's
    float over = 0, overW = 0;            // ... and the box its own panel takes over its crown (Size::over: the arch's plate)
};
Ext Extent(const ElementOut& e)
{
    Ext x;
    x.circle = e.circle, x.cx = e.cx, x.cy = e.cy, x.r = e.r, x.over = e.over, x.overW = e.overW;
    x.x0 = e.x0, x.y0 = e.y0, x.x1 = e.x1, x.y1 = e.y1;
    return x;
}
// ... as it is drawn this frame: on its way to that place (h2_grow.h)
Ext DrawnExtent(const ElementOut& e)
{
    Ext x = Extent(e);
    if (e.grow.has)
        x.x0 = e.grow.now[0], x.y0 = e.grow.now[1], x.x1 = e.grow.now[2], x.y1 = e.grow.now[3];
    return x;
}
// does Place keep the two apart (`els`: in its order; a drawer and the panel it hangs from it does not: ElementOut::hangsFrom)
bool KeptApart(const ElementOut& a, const ElementOut& b)
{
    if ((a.hangsFrom && a.hangsFrom == b.row->id) || (b.hangsFrom && b.hangsFrom == a.row->id))
        return false;
    return &a < &b ? GivesWayTo(*b.row, *a.row) : GivesWayTo(*a.row, *b.row);
}
// ... and no wider than its measure asks, from the side it stands on (a width it keeps: h2_grow.h GrowHolds)
Ext AskedExtent(const ElementOut& e, float W)
{
    Ext x = Extent(e);
    const float over = x.x1 - x.x0 - e.grow.asked[0];
    if (x.circle || !e.grow.holds || !(over > 0))
        return x;
    if (x.x0 + x.x1 < W)
        x.x1 -= over;
    else
        x.x0 += over;
    return x;
}
// ... and without a drawer on its way back into it (ElementOut::shuts: what stood beside the box is there again from the first frame), and as
// who speaks sees it, who lies over the drawers (ElementDef::overDrawers): its open drawer shut
Ext DrawerShut(Ext x, const ElementOut& o, const Row& by, float W)
{
    x.x0 += o.shuts[0], x.y0 += o.shuts[1];
    if (by.overDrawers && !x.circle)
        (x.x0 + x.x1 < W ? x.x1 : x.x0) += x.x0 + x.x1 < W ? -o.drawer : o.drawer;
    return x;
}
// A DRAWER (Home::Under), the placing's and its stand-in strip's one rule: its top left corner, its outer edge on its parent's and
// its look's room under it (ElementOut::gap); that room is all it keeps from its parent, so it neither meets nor slides off it
P DrawerAt(const ElementOut::Base& on, float w, float gap, float W) { return {on.x0 + on.x1 < W ? on.x0 : on.x1 - w, on.y1 + gap}; }
// an outline as what does not hang in its column keeps clear of it: with the room kept free under it (ElementOut::keeps)
Ext KeptExtent(const ElementOut& o, const Row& by, float W)
{
    Ext x = DrawerShut(Extent(o), o, by, W);
    if (by.home != Home::Under)
        x.y1 += o.keeps;
    return x;
}
// what it hangs from: its parent, or while that one is not shown and hangs itself, what that one hangs from, up the chain (the
// typing box under the side chat, under the Neural Net panel while nobody spoke); the last one may not stand (Base::up)
const ElementOut* HangsFrom(const Frame& f, const char* parent)
{
    const ElementOut* p = f.Find(parent);
    while (!p->base.up && p->row && p->row->home == Home::Under)
        p = f.Find(p->row->parent);
    return p;
}
// does outline `o` stand for an element of row `r`: one the player turned off keeps its place, empty (hud_parts), but for what hangs from
// the top edge's lowest panel (Row::drawerDown): no panel is there, so it comes out of the screen's edge (OW 2606)
bool StandsFor(const Row& r, const ElementOut& o) { return o.shown && o.row && o.row->z == r.z && !(r.drawerDown && o.off); }
// what an element of row `r` slides off: every such outline but `drawerOf`, the parent it is the drawer of (null: none)
bool SlidesOff(const Row& r, const ElementOut& o, const ElementOut* drawerOf) { return StandsFor(r, o) && &o != drawerOf; }
// the calm layer's pointer over an element's placed outline (h2_sense.h CalmOver: its circle or its box; one hidden whole, that box
// as it would stand with what it holds now - its header alone with nothing listed - and kHoverRoom u round it) - Place and Fade
constexpr float kHoverRoom = 24; // (a line of its text)
bool CalmOverOutline(const Model& m, const ElementOut& e)
{
    const float by = e.base.kept ? kHoverRoom * e.u : 0;
    return CalmOver(m, e.circle, e.cx, e.cy, e.r, e.x0 - by, e.y0 - by, e.x1 + by, e.y1 + by);
}
Ext OverOf(const Ext& c)
{
    Ext x;
    x.x0 = c.cx - c.overW, x.x1 = c.cx + c.overW, x.y0 = c.cy - c.r - c.over, x.y1 = c.cy;
    return x;
}
// two extents nearer than `gap` (px): a box against a box; a circle (the arch's, under the bottom row) against a box
bool Overlap(const Ext& a, const Ext& b, float gap)
{
    auto boxCircle = [gap](const Ext& e, const Ext& c) {
        if (c.over > 0 && Overlap(e, OverOf(c), gap))
            return true;
        const float x = std::max(e.x0, std::min(c.cx, e.x1)), y = std::max(e.y0, std::min(c.cy, e.y1)), rk = c.r + gap;
        return (x - c.cx) * (x - c.cx) + (y - c.cy) * (y - c.cy) < rk * rk;
    };
    if (a.circle && b.circle)
        return true;
    if (a.circle)
        return boxCircle(b, a);
    if (b.circle)
        return boxCircle(a, b);
    const float g = gap - 0.01f; // (one that stands off another by the gap itself is clear of it, whichever way its place was rounded)
    return a.x0 < b.x1 + g && b.x0 < a.x1 + g && a.y0 < b.y1 + g && b.y0 < a.y1 + g;
}
// an extent nearer than `gap` (px) to the clear centre of a W x H screen (h2_elements.h kCentreClear: the ellipse through
// the quarter lines, its half-axes grown by the gap): a box by its point nearest the middle in the ellipse's measure (the
// measure parts across and down: each its own clamp), a circle by its rim's points
constexpr const char* kCentreMet = "the centre"; // (what an element met there: compared by its address)
bool MeetsCentre(const Ext& x, float W, float H, float gap)
{
    const CentreBox box = CentreClear(W, H, gap);
    const float cx = W / 2, cy = H / 2, a = cx - box.x0, b = cy - box.y0;
    auto in = [&](float px, float py) { return ((px - cx) / a) * ((px - cx) / a) + ((py - cy) / b) * ((py - cy) / b) < 1; };
    if (!x.circle)
        return in(std::max(x.x0, std::min(cx, x.x1)), std::max(x.y0, std::min(cy, x.y1)));
    if (x.cx + x.r < cx - a || x.cx - x.r > cx + a || x.cy + x.r < cy - b || x.cy - x.r > cy + b) // (the boxes apart)
        return false;
    if ((cx - x.cx) * (cx - x.cx) + (cy - x.cy) * (cy - x.cy) < x.r * x.r) // (the middle inside its disc)
        return true;
    // (its rim at 64 points, each turned from the one before: no sine a point, Place runs every frame)
    const float c = 0.99518473f, s = 0.09801714f; // cos, sin of 2 pi / 64
    float dx = x.r, dy = 0;
    for (int k = 0; k < 64; ++k)
    {
        if (in(x.cx + dx, x.cy + dy))
            return true;
        const float nx = dx * c - dy * s;
        dy = dx * s + dy * c, dx = nx;
    }
    return false;
}
// how far (px) extent `p` must move up (`up`) or down to keep `gap` from extent `o` (a circle under the bottom row: a
// top home cannot move clear of it, H)
float Clear(const Ext& p, const Ext& o, bool up, float gap, float H)
{
    if (o.circle)
    {
        if (!up)
            return H;
        const float nx = std::max(p.x0, std::min(o.cx, p.x1)) - o.cx, rk = o.r + gap;
        const float off = p.y1 - (o.cy - sqrtf(std::max(0.0f, rk * rk - nx * nx)));
        const Ext top = OverOf(o);
        return o.over > 0 && p.x0 < top.x1 + gap && top.x0 < p.x1 + gap ? std::max(off, p.y1 - top.y0 + gap) : off;
    }
    return up ? p.y1 - o.y0 + gap : o.y1 - p.y0 + gap;
}
size_t Capacity(const Lists& l)
{
    size_t n = 0;
    for (const auto& v : l.v)
        n += v.capacity() * sizeof(V);
    return n;
}

double Area(const std::vector<V>& v, size_t first, size_t count)
{
    double a = 0;
    for (size_t i = first; i + 3 <= first + count && i + 3 <= v.size(); i += 3)
    {
        const V &p = v[i], &q = v[i + 1], &r = v[i + 2];
        a += fabs((q.x - p.x) * (r.y - p.y) - (r.x - p.x) * (q.y - p.y)) / 2;
    }
    return a;
}
} // namespace

// ---- hide the panel too (the maintainer, 4 Dec 20:55, over "Hide unknowns", 18:41): an element whose every fact it reads
// is unknown is not drawn at all. One rule for every element: its row's `reads` (prefixes, comma-separated; "[]" any
// index) over the model's own field lists (h2_model.h Fields), so a fact added to the model needs nothing here. One
// matcher for the walk's two questions (h2_frame.h)
bool ReadsReach(const char* reads, const char* path, bool below)
{
    for (const char* r = reads; r && *r;)
    {
        const char *p = path, *q = r;
        bool ok = true;
        while (ok && *p && *q && *q != ',') // (the path ended first: a prefix of that read, or not under it)
        {
            if (q[0] == '[' && q[1] == ']') // (any index: "[digits]")
            {
                ok = *p == '[';
                while (ok && *p && *p != ']')
                    ++p;
                ok = ok && *p == ']';
                if (ok)
                    ++p, q += 2;
            }
            else if (*p == *q)
                ++p, ++q;
            else
                ok = false;
        }
        // under it: the whole read a prefix (it ended on a field's edge, or the path's next field begins); below asked, the
        // path a prefix of the read ending on a field's edge (a fact below the path can stand under it)
        const bool whole = !*q || *q == ',';
        if (ok && whole && ((q > r && (q[-1] == '.' || q[-1] == ']')) || *p == 0 || *p == '.' || *p == '['))
            return true;
        if (ok && below && *p == 0 && (*q == '.' || *q == '['))
            return true;
        while (*q && *q != ',')
            ++q;
        r = *q ? q + 1 : q;
    }
    return false;
}
namespace
{
bool Under(const char* reads, const char* path) { return ReadsReach(reads, path, false); } // (a fact at `path` read)
bool Meets(const char* reads, const char* path) { return ReadsReach(reads, path, true); }  // (a fact below `path` may be)
// the walk: each fact's path in a buffer of its own (no allocation), each element's row told whether it reads a known one
// (a value or a none: the game said it); `names` given: the unknown facts row `only` reads, named
template <class T> struct IsFactT : std::false_type
{
};
template <class T> struct IsFactT<Fact<T>> : std::true_type
{
};
struct KnownWalk
{
    const Row* const* rows = nullptr;
    int n = 0;
    bool* known = nullptr;
    int only = -1;
    std::vector<std::string>* names = nullptr;
    char at[128] = {};
    size_t len = 0;
    size_t Push(const char* k, long index = -1)
    {
        const size_t was = len;
        if (index >= 0)
            len += static_cast<size_t>(snprintf(at + len, sizeof at - len, "[%ld]", index));
        else
            len += static_cast<size_t>(snprintf(at + len, sizeof at - len, len ? ".%s" : "%s", k));
        len = std::min(len, sizeof at - 1);
        return was;
    }
    // (the part of the model at `at` is walked only while a row not yet known reads into it: elsewhere no fact can tell a
    // row anything, and every frame walks it - a fight's hundreds of shots and bodies. Naming walks all: it lists them)
    bool Open() const
    {
        if (names)
            return true;
        for (int i = 0; i < n; ++i)
            if (rows[i] && !known[i] && Meets(rows[i]->reads, at))
                return true;
        return false;
    }
    template <class T> void operator()(const char* k, Fact<T>& x)
    {
        // (every frame walks them all: a path is spelled and held to a row only where it can still tell something)
        if (!names && x.IsUnknown())
            return;
        const size_t was = Push(k);
        for (int i = 0; i < n; ++i)
            if (rows[i] && (names || !known[i]) && Under(rows[i]->reads, at))
            {
                if (!x.IsUnknown())
                    known[i] = true;
                else if (names && i == only && std::find(names->begin(), names->end(), at) == names->end())
                    names->push_back(at);
            }
        len = was, at[len] = 0;
    }
    void operator()(const char*, std::vector<Window>&) {} // (a window is shown by its being there: its rows read no fact)
    template <class T> std::enable_if_t<!std::is_class_v<T> || std::is_same_v<T, std::string> || std::is_same_v<T, std::wstring>> operator()(const char*, T&)
    {
    }
    template <class T>
    std::enable_if_t<std::is_class_v<T> && !std::is_same_v<T, std::string> && !std::is_same_v<T, std::wstring> && !IsFactT<T>::value> operator()(const char* k, T& x)
    {
        const size_t was = Push(k);
        if (Open())
            Fields(*this, x);
        len = was, at[len] = 0;
    }
    template <class T, size_t N> void operator()(const char* k, T (&a)[N])
    {
        const size_t was = Push(k);
        for (size_t i = 0; i < N && Open(); ++i)
        {
            const size_t in = Push(nullptr, static_cast<long>(i));
            Fields(*this, a[i]);
            len = in, at[len] = 0;
        }
        len = was, at[len] = 0;
    }
    template <class T> void operator()(const char* k, std::vector<T>& a)
    {
        const size_t was = Push(k);
        for (size_t i = 0; i < a.size() && Open(); ++i)
        {
            const size_t in = Push(nullptr, static_cast<long>(i));
            Fields(*this, a[i]);
            len = in, at[len] = 0;
        }
        len = was, at[len] = 0;
    }
};
void WalkKnown(const Model& m, KnownWalk& w)
{
    Fields(w, const_cast<Model&>(m)); // (the walk only reads: Fields' lists take the model as the text reader fills it)
}
} // namespace

const KindFns& KindOf(ElementKind k) { return kKinds[k >= 0 && k < kElKinds ? k : 0]; }

// ---- the context
void Ctx::Live(float x, float y, const std::wstring& s, float px, const char* anchor, float tier, int tone)
{
    if (e.slotsUsed >= e.slots.size())
        e.slots.emplace_back();
    Slot& sl = e.slots[e.slotsUsed++];
    sl.light = 1, sl.lowBar = 0, sl.posed = sl.apart = sl.atop = false, sl.row = NAN, sl.v.sheet = e.kept.sheet;
    Hash h;
    h.S(s).F(x).F(y).F(px).Bytes(anchor, 2).F(tier).I(tone).I(p.VoiceOf());
    if (const Painter::Arc& a = p.ArcOf(); a.on)
        h.F(a.cx).F(a.cy);
    // (the look: without the situation's colours unless the word asked for one when made, Slot::sit; its key kept with
    // what it asked)
    auto key = [&](bool sit) {
        Hash k = h;
        return k.I(static_cast<int64_t>(sit || !wordKey ? lookKey : wordKey)).I(sit ? 1 : 0).h;
    };
    if (sl.key == key(sl.sit) && sl.key)
        return e.liveSit |= sl.sit, void();
    sl.Remake(0); // (its key below: the word says what it asks)
    if (sl.v.v[kLWords].capacity() < 16 * 6) // (room for a value of 16 letters once: a number that grows allocates nothing)
        sl.v.v[kLWords].reserve(16 * 6), sl.v.v[kLStroke].reserve(16 * 6);
    const bool was = p.usedSit;
    p.usedSit = false;
    p.Word(x, y, s, px, anchor, tier, tone, &sl.v, false);
    sl.sit = p.usedSit, p.usedSit = was; // (its own key holds what it asked: never its element's kept block's)
    sl.key = key(sl.sit), e.liveSit |= sl.sit;
}

Lists& Slot::Remake(uint64_t k)
{
    v.Clear(), key = k, made = stale = true, dimmedAt = 1;
    return v;
}

void Slot::Settle()
{
    if ((posed || by.On()) && stale)
    {
        GrowBy held;
        held.held = by;
        GrowMap map;
        Grown(v, posed ? &pose : nullptr, held, stood, map);
        stale = false, dimmedAt = 1;
    }
    const float at = light * fade;
    if (at >= 1 || dimmedAt == at)
        return;
    for (int L = 0; L < kLayers; ++L)
        dimmed.v[L].assign(Stood().v[L].begin(), Stood().v[L].end());
    ScaleAlpha(dimmed, Dimmed(at));
    dimmed.sheet = Stood().sheet, dimmed.lit = Stood().lit;
    dimmedAt = at;
}

Lists* Ctx::Own(uint64_t key, float light)
{
    if (e.slotsUsed >= e.slots.size())
        e.slots.emplace_back();
    Slot& sl = e.slots[e.slotsUsed++];
    sl.light = light, sl.lowBar = 0, sl.posed = sl.apart = sl.atop = false, sl.row = NAN, sl.v.sheet = e.kept.sheet, sl.sit = e.liveSit = true; // (what it asks is not seen: its caller paints it)
    const float at[4] = {e.x0, e.y0, e.x1, e.y1};
    if (sl.key == key && key && (key == 1 || std::equal(at, at + 4, sl.at))) // (1: an empty one, the same anywhere)
        return nullptr;
    std::copy(at, at + 4, sl.at);
    return &sl.Remake(key);
}
Lists* Ctx::Own(uint64_t key, float light, const Pose& pose)
{
    const size_t at = e.slotsUsed;
    for (size_t i = at; key && i < e.slots.size(); ++i)
        if (e.slots[i].key == key)
        {
            if (i != at)
                std::swap(e.slots[at], e.slots[i]), e.slots[at].moved = e.slots[i].moved = true;
            break;
        }
    Lists* const out = Own(key, light);
    Slot& sl = e.slots[at];
    sl.posed = true;
    if (!(sl.pose == pose))
        sl.pose = pose, sl.stale = sl.moved = true;
    return out;
}

// ---- the kept sub-blocks (h2_kinds.h Kept)
Sub& SubFor(Ctx& c, uint64_t key, bool& again)
{
    c.e.liveSit = true; // (painted in the look's own colours: its painter has no sheet of the light map)
    const uint64_t k = Hash().I(static_cast<int64_t>(key)).I(static_cast<int64_t>(c.lookKey)).I(c.p.AtlasOf().Height()).h | 1;
    ElementOut& e = c.e;
    Sub* free = nullptr;
    for (Sub& s : e.subs)
    {
        if (s.used)
            continue;
        if (s.key == k)
            return again = false, s.used = true, s.seen = e.subSeen, s;
        if (!free || s.seen < free->seen)
            free = &s;
    }
    if (!free || e.subs.size() < kSubsKept)
        e.subs.emplace_back(), free = &e.subs.back();
    free->form.Clear(), free->key = k, free->at = 0, free->used = free->made = true, free->seen = e.subSeen;
    return again = true, *free;
}

void SubPlace(Sub& s, float dx, float dy, const Box4& cut)
{
    dx = roundf(dx), dy = roundf(dy);
    const uint64_t at = Hash().F(dx).F(dy).F(cut.x0).F(cut.y0).F(cut.x1).F(cut.y1).h | 1;
    if (s.at == at && !s.made)
        return;
    s.v.Clear(), s.at = at, s.moved = true;
    for (int L = 0; L < kLayers; ++L)
        CutInto(s.form.v[L], dx, dy, cut, s.v.v[L]);
}

void CutInto(const std::vector<V>& from, float dx, float dy, const Box4& cut, std::vector<V>& to)
{
    for (size_t i = 0; i + 3 <= from.size(); i += 3)
    {
        V t[3] = {from[i], from[i + 1], from[i + 2]};
        for (V& v : t)
            v.x += dx, v.y += dy;
        CutTriangle(t, cut, to);
    }
}

void CutTriangle(const V (&t)[3], const Box4& cut, std::vector<V>& to) { CutShape(t, 3, cut, to); }

void CutOver(Lists& ls, const size_t (&from)[kLayers], size_t frames, float y)
{
    const Box4 cut = {-1e30f, y, 1e30f, 1e30f};
    std::vector<V> all;
    std::vector<size_t> at; // (by triangle from from[L] on: where it begins now; and the end)
    for (int L = 0; L < kLayers; ++L)
    {
        std::vector<V>& v = ls.v[L];
        all.assign(v.begin() + static_cast<ptrdiff_t>(from[L]), v.end()), v.resize(from[L]), at.clear();
        for (size_t i = 0; i + 3 <= all.size(); i += 3)
        {
            const V t[3] = {all[i], all[i + 1], all[i + 2]};
            at.push_back(v.size()), CutTriangle(t, cut, v);
        }
        at.push_back(v.size());
        auto now = [&](size_t i) { return i <= from[L] ? i : at[std::min(at.size() - 1, (i - from[L]) / 3)]; };
        for (LitSpan& s : ls.lit)
            if (s.layer == L)
            {
                const size_t end = now(s.first + s.count);
                s.first = now(s.first), s.count = end - s.first;
            }
        for (size_t f = frames; f < ls.frames.size(); ++f)
            ls.frames[f].first[L] = now(ls.frames[f].first[L]), ls.frames[f].end[L] = now(ls.frames[f].end[L]);
    }
    ls.lit.erase(std::remove_if(ls.lit.begin(), ls.lit.end(), [](const LitSpan& s) { return !s.count; }), ls.lit.end());
    for (size_t f = frames; f < ls.frames.size(); ++f)
        ls.frames[f].y0 = std::max(ls.frames[f].y0, y);
}

void CutShape(const V* t, int corners, const Box4& cut, std::vector<V>& to)
{
    auto mix = [](const V& a, const V& b, float t) {
        V o = a;
        o.x = a.x + (b.x - a.x) * t, o.y = a.y + (b.y - a.y) * t, o.u = a.u + (b.u - a.u) * t, o.v = a.v + (b.v - a.v) * t;
        o.col = 0;
        for (int s = 0; s < 32; s += 8)
        {
            const float p = static_cast<float>((a.col >> s) & 0xFF), q = static_cast<float>((b.col >> s) & 0xFF);
            o.col |= static_cast<uint32_t>(p + (q - p) * t + 0.5f) << s;
        }
        return o;
    };
    float lx = 1e30f, ly = 1e30f, hx = -1e30f, hy = -1e30f;
    int n = std::min(corners, 4);
    for (int k = 0; k < n; ++k)
        lx = std::min(lx, t[k].x), hx = std::max(hx, t[k].x), ly = std::min(ly, t[k].y), hy = std::max(hy, t[k].y);
    if (hx <= cut.x0 || lx >= cut.x1 || hy <= cut.y0 || ly >= cut.y1)
        return;
    V a[8], b[8]; // (four corners cut by four sides: eight at most)
    for (int k = 0; k < n; ++k)
        a[k] = t[k];
    for (int side = 0; side < 4 && n >= 3; ++side)
    {
        auto in = [&](const V& v) { return side == 0 ? v.x - cut.x0 : side == 1 ? cut.x1 - v.x : side == 2 ? v.y - cut.y0 : cut.y1 - v.y; };
        int m = 0;
        for (int k = 0; k < n; ++k)
        {
            const V &p = a[k], &q = a[(k + 1) % n];
            const float dp = in(p), dq = in(q);
            if (dp >= 0 && m < 8)
                b[m++] = p;
            if ((dp >= 0) != (dq >= 0) && m < 8)
                b[m++] = mix(p, q, dp / (dp - dq));
        }
        n = m;
        for (int k = 0; k < n; ++k)
            a[k] = b[k];
    }
    for (int k = 1; k + 1 < n; ++k)
        to.push_back(a[0]), to.push_back(a[k]), to.push_back(a[k + 1]);
}

void CutAway(Lists& o, const size_t* from, const Box4& box)
{
    for (int L = 0; L < kLayers; ++L)
    {
        std::vector<V>& v = o.v[L];
        std::vector<size_t> gone; // (where each taken triangle stood, in order)
        size_t to = from[L];
        for (size_t i = from[L]; i + 3 <= v.size(); i += 3)
        {
            bool inside = true;
            for (size_t k = i; k < i + 3 && inside; ++k)
                inside = v[k].x >= box.x0 && v[k].x <= box.x1 && v[k].y >= box.y0 && v[k].y <= box.y1;
            if (inside)
            {
                gone.push_back(i);
                continue;
            }
            if (to != i)
                std::copy(v.begin() + static_cast<std::ptrdiff_t>(i), v.begin() + static_cast<std::ptrdiff_t>(i + 3), v.begin() + static_cast<std::ptrdiff_t>(to));
            to += 3;
        }
        if (gone.empty())
            continue;
        v.resize(to);
        // (a vertex's new place: as many triangles before it taken)
        auto now = [&](size_t at) { return at - 3 * static_cast<size_t>(std::lower_bound(gone.begin(), gone.end(), at) - gone.begin()); };
        for (LitSpan& s : o.lit)
            if (s.layer == L)
            {
                const size_t a = now(s.first), b = now(s.first + s.count);
                s.first = a, s.count = b - a;
            }
        for (Framed& f : o.frames)
            f.first[L] = now(f.first[L]), f.end[L] = now(f.end[L]);
    }
    o.lit.erase(std::remove_if(o.lit.begin(), o.lit.end(), [](const LitSpan& s) { return s.count == 0; }), o.lit.end());
}

void Ctx::PlacedPanel(float x0, float y0, float x1, float y1)
{
    const PanelSide was = p.Side();
    p.Stand(PanelSideAt(x0, x1, W, EdgeGapPx(*in.layout, H))), p.HousePanel(x0, y0, x1, y1), p.Stand(was);
}

void Ctx::Unknown(const char* fact)
{
    // (the block being made's list: the two joined when either is made, Frame::Build; a frame making no block names it at once)
    auto add = [&](std::vector<std::string>& l) {
        for (const std::string& s : l)
            if (s == fact)
                return;
        l.push_back(fact);
    };
    add(e.unknownOf[block != 0]);
    if (!chrome)
        add(e.unknown);
}

void Ctx::UnknownAt(const char* fact, const UnknownPart& part)
{
    Unknown(fact);
    if (chrome)
        e.gapsOf[block != 0].push_back(part);
}

// ---- the data-unknown stand-in's life (h2_standin.h)
bool Frame::StandRunning(const ElementOut& e, const Model& m, const FrameIn& in) const
{
    const StandIn* s = in.dataUnknown;
    // (never under the bars: there a marked row stands for what it says alone, and a panel of nothing known says nothing)
    return s && s->style != kStandOff && !m.given.bars && e.stand.live && m.given.t - e.stand.t0 - e.stand.delay < StandLife(*s, lifeNow_);
}

void Frame::StandEdge(ElementOut& e, bool wants, const Model& m, const FrameIn& in)
{
    StandLifeState& st = e.stand;
    const StandIn* s = in.dataUnknown;
    const double t = m.given.t;
    if (!s || s->style == kStandOff)
        st.live = false;
    else if (wants && !st.wanted && (st.last < -1e29 || t - st.last >= s->rearm || t < st.last)) // (its show edge; a clock gone back: anew)
    {
        st.live = true, st.t0 = st.last = t, st.key = 0;
        st.delay = std::min(s->staggerMax, s->stagger * static_cast<float>(cascade_++));
    }
    st.wanted = wants;
}

// Each element's stand-in this frame: its light, its lists made when what they are made from changed (its start, its parts,
// the look, its place), C's moving bars while they move; nothing after the life (the frame is today's). After the
// elements' painting (the parts are their chrome's), inside the atlas's pass (a word placed may grow it).
void Frame::Stand(const Model& m, const FrameIn& in)
{
    const StandIn* s = in.dataUnknown;
    const float b = H_ / 1080;
    for (ElementOut& e : els)
    {
        StandLifeState& st = e.stand;
        auto drop = [&] {
            if (st.lists.Count() || st.sweep.Count())
                st.lists.Clear(), st.sweep.Clear(), ++st.made, ++st.sweepMade, st.fresh = st.sweepFresh = true;
            st.key = st.sweepKey = 0, st.all = st.strip = false, st.light = 0, st.word.clear(), st.parts = 0, st.tab = StandBox();
        };
        if (!e.row || !StandRunning(e, m, in))
        {
            st.live = false, st.said.clear();
            drop();
            continue;
        }
        const float u = e.u, floor = kSmallest * u; // (the element's own unit: Place)
        st.style = s->style, st.life = StandLife(*s, lifeNow_);
        st.at = static_cast<float>(m.given.t - st.t0) - st.delay;
        st.light = StandLight(*s, st.at, lifeNow_);
        st.all = e.allUnknown && e.shown && e.ok;
        st.strip = e.allUnknown && !e.shown && s->room == kRoomFixed;
        st.said.clear();
        StandBox box{e.x0, e.y0, e.x1, e.y1};
        if (st.strip) // (room fixed: its outline and word as a strip at its home, giving way to every shown panel by sliding off its edge)
        {
            const Row& r = *e.row;
            Hash hm; // (its word measured once for its look, size and type: no glyph lookups a frame)
            hm.I(r.kind).F(s->wordPx).F(u).I(static_cast<int64_t>(lookKey_)).I(atlas.Height());
            if (hm.h != st.swKey)
            {
                Lists scratch;
                Painter mp(scratch, atlas, *in.fonts, look_, u, floor, b);
                mp.SetScene(scene_);
                st.sh = StripHeight(mp, *s, u);
                RoleAs vo(mp, kRoleStatus);
                st.sw = mp.Width(PanelWord(r.kind), s->wordPx * u) + 2 * (Painter::kStatusOver + kSpacing.inset) * u;
                st.swKey = hm.h;
            }
            const float h = st.sh;
            const float w = std::max(r.w * u, st.sw);
            Home home = r.home;
            float mx = r.mx, my = r.my;
            const ElementOut::Base* on = nullptr;
            const ElementOut* drawerOf = nullptr;
            if (home == Home::Parent || home == Home::LeftOf || home == Home::RightOf) // (on its parent when it stands, else in the parent's own place)
            {
                const ElementOut* p = r.parent ? Find(r.parent) : nullptr;
                if (p && p->base.up)
                    on = &p->base;
                else if (p && p->row)
                    home = p->row->home, mx = p->row->mx, my = p->row->my;
            }
            else if (home == Home::Under)
            {
                const ElementOut* p = HangsFrom(*this, r.parent);
                if (!p->base.up)
                {
                    st.said = "what it stands under is not shown: no strip";
                    drop();
                    continue;
                }
                on = &p->base, drawerOf = p;
            }
            float x0 = 0, y0 = 0, g = 0;
            EdgeGap(*in.layout, home, H_, g); // (a corner home's room from the edges: Place's own)
            switch (home)
            {
            case Home::TopLeft: x0 = g, y0 = g; break;
            case Home::TopRight: x0 = W_ - g - w, y0 = g; break;
            case Home::BottomLeft: x0 = g, y0 = H_ - g - h; break;
            case Home::BottomRight: x0 = W_ - g - w, y0 = H_ - g - h; break;
            case Home::TopCentre: x0 = W_ / 2 + mx * b - (mx < 0 ? w : mx == 0 ? w / 2 : 0), y0 = my * b; break;
            case Home::BottomCentre: x0 = (W_ - w) / 2, y0 = H_ - h; break;
            case Home::Screen:
            case Home::Given: x0 = 0, y0 = 0; break; // (a given window has no strip of its own: its row reads no panel's facts)
            case Home::Parent:
                if (on)
                    x0 = on->x0 + on->x1 < W_ ? on->x0 : on->x1 - w, y0 = on->y0 - my * b - h; // (Place's outer edge)
                break;
            case Home::LeftOf:
                if (on)
                    x0 = on->x0 - mx * b - w, y0 = on->y1 - my * b - h;
                break;
            case Home::RightOf:
                if (on)
                    x0 = on->x1 + mx * b, y0 = on->y1 - my * b - h;
                break;
            case Home::Under:
            {
                const P at = DrawerAt(*on, w, e.gap, W_);
                x0 = at.x, y0 = at.y;
                break;
            }
            }
            const bool down = home == Home::TopLeft || home == Home::TopRight || home == Home::TopCentre || home == Home::Under;
            ElementOut probe; // (its box against the shown elements': the place's own rule, Overlap and Clear)
            probe.x0 = x0, probe.y0 = y0, probe.x1 = x0 + w, probe.y1 = y0 + h;
            const float gap = Between();
            bool clear = false;
            for (size_t pass = 0; pass <= els.size() && !clear; ++pass)
            {
                float need = 0;
                const Ext pe = Extent(probe);
                for (const ElementOut& o : els)
                {
                    if (&o == &e || !SlidesOff(r, o, drawerOf))
                        continue;
                    const Ext oe = Extent(o);
                    if (Overlap(pe, oe, gap))
                        need = std::max(need, Clear(pe, oe, !down, gap, H_) + b + e.gap); // (1 base px past it, x s)
                }
                clear = need <= 0;
                probe.y0 += down ? need : -need, probe.y1 += down ? need : -need;
                if (probe.y0 < 0 || probe.y1 > H_)
                    break;
            }
            if (!clear || probe.y0 < 0 || probe.y1 > H_)
            {
                st.said = "its strip has no room clear of the shown panels: not drawn";
                drop();
                continue;
            }
            box = {probe.x0, probe.y0, probe.x1, probe.y1};
            st.sx0 = box.x0, st.sy0 = box.y0, st.sx1 = box.x1, st.sy1 = box.y1;
        }
        else if (!st.all && !(e.shown && e.ok && !e.gaps.empty())) // (nothing it cannot draw: nothing to stand in)
        {
            drop();
            continue;
        }
        Hash h;
        h.I(s->style).I(s->partWord).I(s->panelWord).I(s->room).F(s->redMix).F(s->nameW).F(s->numDigits).F(s->cut).F(s->ghostLit).F(s->wordPx);
        h.F(s->tick).I(st.all).I(st.strip).I(e.row->kind).F(box.x0).F(box.y0).F(box.x1).F(box.y1).I(static_cast<int64_t>(lookKey_)).I(atlas.Height());
        for (const UnknownPart& g : e.gaps)
        {
            h.I(g.kind).F(g.x0).F(g.y0).F(g.x1).F(g.y1).I(g.fam).F(g.width).F(g.keepX).F(g.keepY).F(g.keepR).F(g.slotX).F(g.slotY).F(g.slotW).Bytes(g.label, strlen(g.label));
            if (!g.path.empty())
                h.Bytes(g.path.data(), g.path.size() * sizeof(P));
        }
        if (h.h != st.key)
        {
            Painter p(st.lists, atlas, *in.fonts, look_, u, floor, b);
            p.SetScene(scene_);
            p.Into({box.x0, box.y0, box.x1, box.y1}), p.Stand(PanelSideAt(box.x0, box.x1, W_, EdgeGapPx(*in.layout, H_)));
            std::wstring w;
            static const std::vector<UnknownPart> kNone;
            StandMake(p, *s, st.strip ? kNone : e.gaps, e.row->kind, st.all, st.strip, box, u, st.lists, st.parts, w, st.tab);
            st.word.clear();
            for (wchar_t c : w)
                st.word += c < 128 ? static_cast<char>(c) : '.';
            if (!p.ok) // (fails alone: the element's own lists stand)
                st.lists.Clear(), st.said = "its stand-in failed: " + p.why;
            st.key = h.h, st.fresh = true, ++st.made;
        }
        // C: the moving bars (made again each frame they move; none once the sweep has passed)
        const bool sweeping = s->style == kStandSweep && !st.strip && st.at >= 0 && st.at < s->sweepDur;
        Hash hs;
        hs.F(st.at).F(box.x0).F(box.y0).I(static_cast<int64_t>(st.key));
        const uint64_t ks = sweeping ? hs.h : 0;
        if (ks != st.sweepKey)
        {
            Painter p(st.sweep, atlas, *in.fonts, look_, u, floor, b);
            p.SetScene(scene_);
            p.Into({box.x0, box.y0, box.x1, box.y1});
            if (!sweeping || !StandSweep(p, *s, e.gaps, st.tab, st.at, u, st.sweep) || !p.ok)
                st.sweep.Clear();
            st.sweepKey = ks, st.sweepFresh = true, ++st.sweepMade;
        }
    }
}

// ---- the frame
const ElementOut* Frame::Find(const char* id) const
{
    for (const ElementOut& e : els)
        if (e.row && !strcmp(e.row->id, id))
            return &e;
    return nullptr;
}

void Frame::AskKnown(const Model& m)
{
    const int n = static_cast<int>(rows_.size());
    // which elements read a known fact (rows that read any; the others count as known: drawn as ever)
    // (one entry a row, whatever their count: the old fixed 16 left a 17th row's facts unasked)
    asked_.assign(static_cast<size_t>(n), nullptr);
    if (knownN_ < static_cast<size_t>(n))
        known_.reset(new bool[static_cast<size_t>(n)]), knownN_ = static_cast<size_t>(n);
    std::fill(known_.get(), known_.get() + n, false);
    for (int i = 0; i < n; ++i)
    {
        const Row& r = rows_[static_cast<size_t>(i)];
        if (r.reads && r.reads[0])
            asked_[static_cast<size_t>(i)] = &r;
        else
            known_[static_cast<size_t>(i)] = true;
    }
    KnownWalk walk;
    walk.rows = asked_.data(), walk.n = n, walk.known = known_.get();
    WalkKnown(m, walk);
}

void Frame::Place(const Model& m, const FrameIn& in, Painter& text, Pass pass)
{
    const int n = static_cast<int>(rows_.size());
    const float b = H_ / 1080;
    Lists none; // (the measures paint nothing)
    std::optional<Painter> other; // (the measure of an element whose unit is not the text's: ElementOut::u)
    const std::function<Painter&(float)> measureAt = [&](float u) -> Painter& {
        if (u == text.U())
            return text;
        if (!other || other->U() != u)
            other.emplace(none, atlas, *in.fonts, look_, u, kSmallest * u, b), other->SetScene(scene_);
        return *other;
    };
    const Row** asked = asked_.data();
    bool* known = known_.get();
    if (pass == Pass::Panels)
        cascade_ = 0;
    bool inWay = false; // (a size kept, no longer asked for, costs a later panel its rows or its place)
    for (int at = 0; at < 2 * n; ++at) // (those placed ahead of the rest first: Row::ahead; the order: h2_elements.h PlacedBefore)
    {
        const int i = at % n;
        ElementOut& e = els[static_cast<size_t>(i)];
        const Row& r = rows_[static_cast<size_t>(i)];
        if ((r.home == Home::Screen) != (pass == Pass::Marks) || r.ahead != (at < n))
            continue;
        e.row = &r, e.newcomers = &newcomers_, e.lows = &lows_, e.life = &lifeNow_;
        const bool was = e.wasShown, wasHidden = e.wasHidden; // (the frame's start: Build's passes place again)
        const float wasX0 = e.x0;                               // (where it stood: ElementOut::held)
        e.off = TurnedOff(m, r.id); // (whom the panels after it need not mind: StandsFor; Build says the rest)
        e.shown = e.bare = false, e.base = {}, e.gave.clear(), e.need = nullptr, e.allUnknown = false, e.noRoom = false, e.goesTo = nullptr;
        e.uN = uN_, e.u = r.sized ? uK_ : u_;
        e.held = e.onPanel = false, e.pointsAt = 0; // (its measure says them again: ElementOut::held, onPanel, pointsAt)
        if (!(r.scenes & (1u << m.given.scene)) || (m.given.bars && !r.bars)) // (under the letterbox only the subtitles: Row::bars)
        {
            e.gave = !(r.scenes & (1u << m.given.scene)) ? "not in this scene" : "under the letterbox";
            StandEdge(e, false, m, in);
            continue;
        }
        bool wants = false; // (it would stand: its scene on, something to show - whatever it is then hidden for)
        const KindFns& k = KindOf(r.kind);
        e.others.clear(), e.pointed.clear(), e.rowSays = false;
        if (r.home == Home::Screen) // (the outlines of the other bands shown before it, for its marks to keep clear of)
            for (int j = 0; j < n; ++j)
            {
                const ElementOut& o = els[static_cast<size_t>(j)];
                if (!o.row || !o.shown || !PlacedBefore(*o.row, j, r, i))
                    continue;
                if (j < i && o.row->z != r.z)
                    e.others.push_back({o.circle, o.x0, o.y0, o.x1, o.y1, o.cx, o.cy, o.r, false, o.row, o.over, o.overW, {o.reach[0], o.reach[1], o.reach[2], o.reach[3]}});
                e.others.insert(e.others.end(), o.marks.begin(), o.marks.end());
                if (o.pointsAt && !TurnedOff(m, o.row->id))
                    e.pointed.push_back(o.pointsAt);
                e.rowSays = e.rowSays || (o.row->kind == kElList && o.bare && !TurnedOff(m, o.row->id) && !Closed(m, o.row->id));
            }
        // its home: the row's own, on its parent's base (ElementOut::base); with none, the place that parent would have had (its home
        // and margins, this element's size: the pad with no weapons box stands at the box's corner, its foot where the box's
        // foot would be), up the chain while that one stands on a parent not shown too. (Every parent is an element placed
        // before it: h2_elements.cpp Resolve, held when the layout file is read). A drawer (Home::Under) has no place but under
        // its parent: it is not shown without it, but one never hidden (below)
        Home home = r.home;
        float mx = 0, my = 0;
        const ElementOut::Base* on = nullptr;
        const ElementOut* under = nullptr; // (the element of `on`, where that goes with it: Carries)
        const ElementOut* drawerOf = nullptr; // (Home::Under: its parent; DrawerAt, SlidesOff)
        const char* stood = nullptr; // (the parent whose place it took)
        ElementOut::Base place; // (beside a corner's panel: the widest place that one takes)
        auto stand = [&](const HomeAt& at) {
            home = at.home, mx = at.mx, my = at.my, on = nullptr, under = nullptr, drawerOf = nullptr, stood = nullptr;
            if (home == Home::Under)
                if (const ElementOut* p = HangsFrom(*this, at.parent); p->base.up)
                    on = &p->base, under = p->Carries() ? p : nullptr, drawerOf = p;
            if (home == Home::LeftOf || home == Home::RightOf) // (beside its parent when it stands; else on the parent's own place, as Parent stands)
            {
                const ElementOut* p = Find(at.parent);
                const Row* own = p->row;
                // ONE PLACE WHATEVER ITS PARENT DOES (the maintainer, 21 Dec 2026: "Bottom screen button prompts shouldn't jitter
                // horizontally"): beside a bottom corner's panel with a cap it stands off the widest that panel takes (RowMost), so
                // one that grows, narrows, goes or comes back never moves it sideways; one that asks more than its cap pushes it
                if (own && own->cap > 0 && own->home == (home == Home::RightOf ? Home::BottomLeft : Home::BottomRight))
                {
                    const bool right = home == Home::RightOf;
                    float g = 0;
                    EdgeGap(*in.layout, own->home, H_, g);
                    Painter& q = measureAt(p->u);
                    q.Stand(right ? kSideLeft : kSideRight);
                    const auto wide = KindOf(own->kind).wide; // (or what the player's ship asks of it past its cap, shown or not)
                    const float asks = wide ? wide(m, *own, els[static_cast<size_t>(p - els.data())], in, q, p->u) : 0;
                    const float edge = right ? g : W_ - g, most = std::max(asks, panelkit::RowMost(*own, q, p->u) + q.Reach(0) + q.Reach(2));
                    place = p->base.up ? p->base : ElementOut::Base{true, edge, H_ - g, edge, H_ - g};
                    if (right)
                        place.x1 = std::max(place.x1, place.x0 + most);
                    else
                        place.x0 = std::min(place.x0, place.x1 - most);
                    // (where the arch is in the way there it rises, up past what stands on that panel: it stands clear of the widest of the two, so how high
                    // it goes is the screen's matter, not the panel's rows')
                    if (const float x = place.x0 - mx * b; !right && RimFoot(p->rim, x, x, H_ - g) < H_ - g)
                        for (int j = 0; j < n; ++j)
                            if (const Row& on2 = rows_[static_cast<size_t>(j)]; on2.home == Home::Parent && on2.parent && !strcmp(on2.parent, own->id) && KindOf(on2.kind).wide)
                            {
                                Painter& qo = measureAt(on2.sized ? uK_ : u_);
                                qo.Stand(kSideRight);
                                place.x0 = std::min(place.x0, place.x1 - KindOf(on2.kind).wide(m, on2, els[static_cast<size_t>(j)], in, qo, on2.sized ? uK_ : u_));
                            }
                    on = &place, stood = p->base.up ? nullptr : own->id;
                }
                else if (p->base.up)
                    on = &p->base, under = p->Carries() ? p : nullptr;
                else
                    home = Home::Parent;
            }
            const char* parent = at.parent;
            while (home == Home::Parent)
            {
                const ElementOut* p = Find(parent);
                if (p->base.up) // (on the next one down the chain: it stands on an element, in nobody's place)
                {
                    on = &p->base, under = p->Carries() ? p : nullptr, stood = nullptr;
                    break;
                }
                parent = p->row->parent, stood = p->row->id, home = p->row->home, mx = p->row->mx, my = p->row->my;
            }
        };
        stand({r.home, r.parent, r.mx, r.my});
        // (one never hidden, with nothing to hang from: it begins where that would have stood, at its corner - the typing box with
        // the HUD hidden, the Neural Net panel silent)
        ElementOut::Base corner;
        if (home == Home::Under && !on && r.always)
            if (const ElementOut* p = HangsFrom(*this, r.parent); p->row && (p->row->home == Home::TopLeft || p->row->home == Home::TopRight))
            {
                float g = 0;
                EdgeGap(*in.layout, p->row->home, H_, g);
                const bool left = p->row->home == Home::TopLeft;
                const float w = r.w * e.u, top = g - in.layout->keep * b;
                corner = {true, left ? g : W_ - g - w, top, left ? g + w : W_ - g, top};
                on = &corner;
            }
        if (home == Home::Under && !on)
        {
            e.gave = std::string("no ") + r.parent + " shown to stand under";
            StandEdge(e, false, m, in);
            continue;
        }
        // THE TOP EDGE'S FREE SPAN (a home centred on the middle of the top edge): what the outlines placed before it leave
        // of the strip over the clear centre, from side to side round the middle. It is the element's width at most and the
        // strip its height (its kind folds by them: ElementOut::roomW, roomH); it stands centred on the middle, moved aside
        // into the span. Wider than the span at its least, it gives way downward as any top home
        float spanL = 0, spanR = W_, top = my * b;
        bool besideOthers = false; // (its width is cut to the room others leave beside it there, so a slide off that place loses it: the strip, a second place)
        struct Seat // (one on its way out keeps what it hangs from as it was last placed: ElementOut::hangsFrom)
        {
            ElementOut& e;
            const char* from;
            float joins, y;
            ~Seat()
            {
                if (!e.shown && e.fade > 0)
                    e.hangsFrom = from, e.joins = joins, e.hangsY = y;
            }
        } const seat{e, e.hangsFrom, e.joins, e.hangsY};
        e.roomW = e.roomH = e.hangsW = e.hangsY = e.joins = 0, e.hangsFrom = nullptr, e.atEdge = false, e.announce = announce_, e.lineHead = HeadInLine(els.data(), i);
        if (home == Home::TopCentre && mx == 0)
        {
            const float keep = Between(), foot = CentreClear(W_, H_, keep).y0 - b; // (1 base px, x s)
            for (int j = 0; j < i; ++j) // (what stands in the middle of the edge already: the strip begins under it)
                if (const ElementOut& o = els[static_cast<size_t>(j)]; StandsFor(r, o) && o.row->home == Home::TopCentre && o.row->mx == 0)
                {
                    if (!r.drawerDown)
                        top = std::max(top, o.y1 + keep + b);
                    else if (o.y1 - o.reach[3] > top) // (a drawer: at the foot of the lowest one's outline, over its ornaments - OW 2607, 2608 -, that one no obstacle to it)
                        top = o.y1 - o.reach[3], drawerOf = &o, under = o.Carries() ? &o : nullptr;
                }
            float side = my;
            EdgeGap(*in.layout, Home::TopLeft, H_, side);
            spanL = side, spanR = W_ - side;
            // (ON A PAGE, OW 2605-2611: its panels along the top edge. The one in the middle of it is what the drawer hangs from; with
            // none there it comes out of the edge between them, over neither the page's title nor its tabs; a middle too narrow for a
            // line leaves it the wider one's)
            static const std::vector<TopPanel> kNone;
            const bool asks = r.drawerDown ? !m.edges.spoken.empty() : m.fin.objectiveAge.Has() && m.given.scene != kSceneFlight;
            const std::vector<TopPanel>& heads = asks && !m.windows.empty() ? TopPanelsOf(m, in, text, u_, W_, H_, heads_) : kNone;
            if (!r.drawerDown) // (words of their own: under all of them, in the middle)
                for (const TopPanel& q : heads)
                    top = std::max(top, q.y1 + keep + b);
            const TopPanel* head = nullptr;
            for (const TopPanel& q : r.drawerDown ? heads : kNone)
                if (q.x0 < W_ / 2 && q.x1 > W_ / 2)
                    head = !head || q.y1 > head->y1 ? &q : head;
                else if (q.x0 + q.x1 < W_)
                    spanL = std::max(spanL, q.x1 + keep + 1);
                else
                    spanR = std::min(spanR, q.x0 - keep - 1);
            if (r.drawerDown && !head && !heads.empty() && spanR - spanL < r.w * e.u * 0.4f)
                head = &*std::max_element(heads.begin(), heads.end(), [](const TopPanel& a, const TopPanel& c) { return a.x1 - a.x0 < c.x1 - c.x0; });
            if (head)
                spanL = head->x0, spanR = head->x1, top = std::max(top, head->y1);
            for (int j = 0; j < i; ++j)
            {
                const ElementOut& o = els[static_cast<size_t>(j)];
                const Ext x = DrawerShut(AskedExtent(o, W_), o, r, W_); // (its own words never folded for a width another only keeps: it meets it, below)
                const float l = x.circle ? x.cx - x.r : x.x0, t = x.circle ? x.cy - x.r : x.y0, w = x.circle ? x.cx + x.r : x.x1, f = x.circle ? x.cy + x.r : x.y1;
                if (!SlidesOff(r, o, drawerOf) || t - keep >= foot || f + keep <= top)
                    continue;
                if (l + w < W_)
                    spanL = std::max(spanL, w + keep + 1);
                else
                    spanR = std::min(spanR, l - keep - 1);
            }
            // (THE SCREEN'S OWN ROOM, one rule on every shape: all that those outlines leave of this screen's width - a wide one's free
            // middle is used, a narrow one folds the strip; the box gate's top rule holds each screen's box to it)
            e.roomW = std::max(1.0f, spanR - spanL), e.roomH = std::max(1.0f, foot - top), besideOthers = true;
            e.atEdge = r.drawerDown && !drawerOf && !head, e.hangsFrom = drawerOf ? drawerOf->row->id : nullptr;
            for (const Row& q : rows_)
                if (head && q.kind == kElWindow && q.id[6] - '0' == head->window)
                    e.hangsFrom = q.id, e.hangsW = spanR - spanL;
            e.hangsY = top;
            if (drawerOf && drawerOf->x1 - drawerOf->x0 >= r.w * e.u * 0.4f) // (as wide as its panel's outline - every house's maneuver row -, no narrower than two fifths of its row's width: under it a line has no room)
                e.hangsW = drawerOf->x1 - drawerOf->reach[2] - drawerOf->x0 - drawerOf->reach[0], e.roomW = std::min(e.roomW, e.hangsW);
            if (e.hangsW > 0) // (joined to it, OW 2609: from where its sides are still straight, over its foot's corners and under its words; that outline grows round it, ElementOut::down)
                e.joins = roundf(10 * e.u), top -= e.joins, e.roomH += e.joins;
            e.goesTo = r.parent ? Find(r.parent) : nullptr;
        }
        else if (r.leaves && (home == Home::TopLeft || home == Home::TopRight))
        {
            // (what grows down from a top corner and would leave rather than stand in the clear centre: no wider than the room
            // beside that on this screen, so its height never takes it there; the box gate's side rule holds its box to it)
            float side = 0;
            EdgeGap(*in.layout, home, H_, side);
            e.roomW = std::max(1.0f, CentreClear(W_, H_, Between()).x0 - side - b);
        }
        else if (home == Home::Under)
        {
            // (its room down to the first outline placed before it in its column, the look's keep between: the side chat's, down to
            // the contact list's or the picker's top; what stands hidden in calm keeps its place, so its coming moves nothing)
            const float keep = in.layout->keep * b, w = std::max(r.w * e.u, on->x1 - on->x0), x = DrawerAt(*on, w, 0, W_).x;
            float side = 0;
            EdgeGap(*in.layout, Home::BottomLeft, H_, side);
            float foot = H_ - side;
            for (int j = 0; j < i; ++j)
            {
                const ElementOut& o = els[static_cast<size_t>(j)];
                if (!o.row || &o == drawerOf || o.circle || o.row->z != r.z || !GivesWayTo(r, *o.row) || !(o.shown || o.base.up))
                    continue;
                const Ext at = o.base.up ? Ext{false, o.base.x0, o.base.y0, o.base.x1, o.base.y1} : Extent(o);
                if (at.x0 < x + w && at.x1 > x && at.y0 > on->y1)
                    foot = std::min(foot, at.y0 - keep);
            }
            e.roomW = std::max(1.0f, on->x1 - on->x0), e.roomH = std::max(1.0f, foot - on->y1), e.underX = x, e.underY = on->y1;
        }
        // ITS SECOND PLACE (Row::second): taken when its own has no room for all it shows; it and the slide are kept while any
        // of that stands by the panel as tall (taller or lower - a house's type, a weapon's row: the room another, judged
        // anew; its width moves with each worn weapon's "96%", and the place beside it along: no reason to change places)
        const ElementOut* panel = r.panel ? Find(r.panel) : nullptr;
        const ElementOut* own = panel && panel->shown ? panel : nullptr;
        e.second = false, e.lift = 0, e.beside = own ? own->y1 - own->y0 : 0;
        auto toSecond = [&](float lift) {
            e.second = true, e.lift = lift, stand(r.second);
            if (own && on) // (in the panel's column: no wider than from its inner edge to the edge it stands on)
                e.roomW = std::max(1.0f, on->x0 + on->x1 < W_ ? own->x1 - on->x0 : on->x1 - own->x0), besideOthers = true;
        };
        auto held = [&] {
            return fabsf(e.beside - e.wasBeside) < 1 && // (as tall to the pixel)
                   std::any_of(e.shows.begin(), e.shows.end(), [&](uint64_t s) { return std::find(e.showed.begin(), e.showed.end(), s) != e.showed.end(); });
        };
        // its drawer's room (h2_drawer.h): the arch, and what stands on it
        e.rim = {}, e.perch = 0, e.high = 0;
        if (r.fixture && r.home == Home::BottomLeft) // (the contact list's, which its width alone reads: its box off the rim, so its drawn line farther, kFootClearH)
            for (int j = 0; j < i; ++j)
                if (const ElementOut& o = els[static_cast<size_t>(j)]; o.circle && StandsFor(r, o))
                    e.rim = {o.cx, o.cy, o.r + 1};
        if (r.fixture && (r.home == Home::BottomRight || home == Home::BottomRight))
        {
            float over = 0, under = 0; // (what the corner over it takes at its tallest, and what stands on it)
            for (int j = 0; j < n; ++j)
            {
                const ElementOut& o = els[static_cast<size_t>(j)];
                const Row& q = rows_[static_cast<size_t>(j)];
                if (j < i && o.circle && StandsFor(r, o))
                    e.rim = {o.cx, o.cy, o.r + Between()};
                else if (q.fixture && q.home == Home::Parent && q.parent && !strcmp(q.parent, r.id))
                    e.perch = (o.x1 > o.x0 ? o.x1 - o.x0 : std::min(q.w, 200.0f) * (q.sized ? uK_ : u_)) + Between(); // (as wide as it last stood; never yet: the D-pad's cross)
                const bool stands = q.home == Home::Parent && q.parent && !strcmp(q.parent, r.id);
                if (const auto tall = KindOf(q.kind).tall; tall && q.fixture && (stands || q.home == Home::TopRight) && (q.scenes & (1u << m.given.scene)))
                {
                    const float uq = q.sized ? uK_ : u_;
                    Painter& measure = measureAt(uq);
                    measure.Stand(kSideRight);
                    float g = q.my * b;
                    if (!stands)
                        EdgeGap(*in.layout, q.home, H_, g);
                    (stands ? under : over) += tall(m, in, measure, uq) + g + Between();
                }
            }
            float g = 0;
            EdgeGap(*in.layout, Home::BottomRight, H_, g);
            e.high = over > 0 ? std::max(1.0f, H_ - g - over - under) : 0;
        }
        // its sizes: its row's own, then its give-way steps' rows (a fixture's its own alone, at every HUD size: OW 2114-2117)
        // THE PLACE KEPT IN CALM (h2_sense.h): found first, for each of its full forms (`form`): what holds every one of them;
        // then the element itself (form -1)
        int form = k.most && CalmHides(m, r.kind) && CalmReveals(m) ? 0 : -1;
        int rowsAt = r.maxRows;
        const char* by = nullptr;
        e.noneKnown = !known[i];
        // (a size is kept by time in calm too: what stands on the list stands on its kept base there. Never across its two forms, ElementOut::bare)
        bool canHold = was && !e.wasBare && lifeNow_.moves && m.given.t > fadeT_;
        e.restsOn = nullptr, e.grow.holds = false, e.slid = 0, e.slidOff = nullptr;
        bool keeps = false, leans = false, slides = false; // (a size it had; it met one that keeps one; it slid off what it met)
        int turns = 0; // (how often its side changed under it, in this form)
        bool loose = false; // (Row::stay: none of its sizes has room at its home, so it slides as any)
        std::string inFirst; // (what kept it from its first place)
        bool anyway = false; // (Row::always: no room anywhere, so it stands over what is there)
        for (int step = -1, tries = 0; tries < 32; ++tries)
        {
            Painter& measure = measureAt(e.u);
            measure.Stand(e.side); // (the last frame's)
            Size s = form >= 0 ? k.most(m, r, e, in, measure, e.u, form, rowsAt) : k.measure(m, r, e, in, measure, e.u, b, W_, H_, rowsAt);
            if (form >= 0 && !(s.h > 0)) // (no more of them)
            {
                form = -1, by = nullptr, rowsAt = r.maxRows, step = tries = -1, turns = 0;
                continue;
            }
            const bool given = step >= 0 || rowsAt < r.maxRows; // (fewer rows than its row's own: it gave way)
            // (a size it had a moment ago kept, where nothing needs the room: h2_grow.h GrowHolds)
            if (form < 0 && s.drawer < e.drawer) // (a drawer that shuts goes back at once: no width of it is kept)
                e.grow.opened[0] = -1e300;
            e.grow.asked[0] = s.w, e.grow.asked[1] = s.h, e.gap = s.gap, e.keeps = s.keeps, e.drawer = s.drawer, std::copy(s.reach, s.reach + 4, e.reach);
            const bool holds = form < 0 && canHold && !given && s.h > 0, heldW = holds && GrowHolds(e.grow, 0, s.w, m.given.t, H_),
                       heldH = holds && GrowHolds(e.grow, 1, s.h, m.given.t, H_);
            keeps = heldW || heldH;
            const int nextStep = step + 1, next = nextStep < 3 && r.steps[nextStep] > 0 ? r.steps[nextStep] : -1; // (the next step's rows)
            if (!(s.h > 0))
            {
                e.gave = s.none ? s.none : "nothing to show", e.need = s.need;
                by = nullptr;
                break;
            }
            if (tries == 0 && form < 0)
                wants = !m.given.bars, StandEdge(e, wants, m, in); // (its show edge is the flight's, not the bars')
            if (tries == 0 && r.second.parent && held())
            {
                if (e.wasSecond)
                {
                    toSecond(e.wasLift); // (measured again for it)
                    continue;
                }
                e.lift = e.wasLift;
            }
            // (something to show, but every fact it reads unknown: hidden whole, its facts named once; a living cue's bare row is
            // known by itself, ElementOut::bare)
            if (!known[i] && form < 0 && !e.bare)
            {
                e.allUnknown = true;
                // (its data-unknown stand-in's life with the room bump: placed as a shown panel, the others giving way)
                if (!(StandRunning(e, m, in) && in.dataUnknown->room == kRoomBump))
                {
                    e.gave = "every fact it reads unknown (hidden whole)";
                    if (!wasHidden)
                    {
                        e.unknown.clear();
                        KnownWalk names;
                        names.rows = asked, names.n = n, names.known = known, names.only = i, names.names = &e.unknown;
                        WalkKnown(m, names);
                    }
                    by = nullptr;
                    break;
                }
            }
            float g = 0;
            EdgeGap(*in.layout, home, H_, g); // (a corner home's room from the screen's edges)
            switch (home)
            {
            case Home::TopLeft:
                e.x0 = g, e.y0 = g;
                break;
            case Home::TopRight:
                e.x0 = W_ - g - s.w, e.y0 = g;
                break;
            case Home::BottomLeft:
                e.x0 = g, e.y0 = H_ - g - s.h;
                break;
            case Home::BottomRight: // (its foot at the screen's edge, or on the arch's rim where the box is too wide to stand beside it: h2_drawer.h BoxFoot)
                e.x0 = W_ - g - s.w, e.y0 = (r.fixture ? BoxFoot(e.rim, W_ - g - s.w + e.seat.left, W_ - g, H_ - g) : H_ - g) - s.h;
                break;
            case Home::TopCentre:
                e.x0 = drawerOf ? (drawerOf->x0 + drawerOf->reach[0] + drawerOf->x1 - drawerOf->reach[2] - s.w) / 2 : W_ / 2 + mx * b - (mx < 0 ? s.w : mx == 0 ? s.w / 2 : 0), e.y0 = top;
                if (mx == 0 && s.w <= spanR - spanL)
                {
                    e.x0 = std::max(spanL, std::min(spanR - s.w, e.x0));
                    if (e.held && was && wasX0 >= spanL && wasX0 + s.w <= spanR) // (under the pointer: where it stood, while clear)
                        e.x0 = wasX0;
                }
                break;
            case Home::BottomCentre:
                e.x0 = (W_ - s.w) / 2, e.y0 = H_ - s.h;
                break;
            case Home::Given:
                e.x0 = s.x, e.y0 = s.y;
                break;
            case Home::Screen:
                e.x0 = 0, e.y0 = 0;
                break;
            case Home::Parent:
                // (its outer edge on the parent's: the right edge in the screen's right half, the left edge in its left)
                e.x0 = on->x0 + on->x1 < W_ ? on->x0 : on->x1 - s.w, e.y0 = on->y0 - my * b - s.h;
                break;
            case Home::LeftOf: // (its right edge mx left of the parent's left edge, their feet on one line)
                e.x0 = on->x0 - mx * b - s.w, e.y0 = on->y1 - my * b - s.h;
                break;
            case Home::RightOf: // (its left edge mx right of the parent's right edge, their feet on one line)
                e.x0 = on->x1 + mx * b, e.y0 = on->y1 - my * b - s.h;
                break;
            case Home::Under:
            {
                const P at = DrawerAt(*on, s.w, e.gap, W_);
                e.x0 = at.x, e.y0 = at.y;
                break;
            }
            }
            if (!(s.h > 0))
                break;
            e.y0 -= e.lift; // (the hold's)
            e.x1 = e.x0 + s.w, e.y1 = e.y0 + s.h, e.rows = s.rows, e.wFrom = s.wFrom;
            e.circle = s.circle, e.cx = s.cx, e.cy = s.cy, e.r = s.r, e.over = s.over, e.overW = s.overW;
            // (it stands where another version of its outline belongs: measured again in that one; at most twice a home)
            if (const PanelSide side = PanelSideAt(e.x0, e.x1, W_, EdgeGapPx(*in.layout, H_)); side != e.side && turns < 4)
            {
                e.side = side, ++turns;
                continue;
            }
            // (its extent against the extents of those placed before it: the one rule, kExtentGap apart)
            const float gap = Between();
            auto meets = [&]() -> const char* {
                const char* met = nullptr;
                if (home == Home::Given || r.fixture || anyway) // (another module's window: it stands where it stands; a fixture: Row::fixture)
                    return met;
                // (a panel's help, Row::panel: beside it or over it, never diagonally in from it - half a pixel's leeway; one beside a
                // corner's widest place keeps that place, risen off the arch, however low the panel is now)
                if (own && on != &place && e.y0 < own->y0 - 0.5f && (own->x0 + own->x1 < W_ ? e.x1 > own->x1 + 0.5f : e.x0 < own->x0 - 0.5f))
                    return r.panel;
                const Ext x = Extent(e);
                for (int j = 0; j < i; ++j)
                {
                    const ElementOut& o = els[static_cast<size_t>(j)];
                    if (SlidesOff(r, o, drawerOf) && GivesWayTo(r, *o.row) && Overlap(x, KeptExtent(o, r, W_), gap))
                        met = o.row->id, leans = leans || (form < 0 && o.grow.holds);
                }
                // (the clear centre: an outline placed before every row, h2_elements.h kCentreClear)
                if (!met && r.z == 0 && MeetsCentre(x, W_, H_, gap))
                    met = kCentreMet;
                return met;
            };
            by = meets();
            e.restsOn = under;
            // giving way, first: slide away from its edge (a bottom home up, a top home down, one standing on a parent up
            // off it, one under a parent down) until its extent is clear of what it met, its box still whole on the screen (its
            // light may run off it); each pass clears one obstacle, at most one pass an element placed before it
            float slid = 0;
            const ElementOut* slidOff = nullptr; // (off that one alone, every pass: ElementOut::slidOff)
            bool slidOne = true;
            const bool up = home == Home::BottomLeft || home == Home::BottomRight || home == Home::Parent || home == Home::LeftOf || home == Home::RightOf;
            const bool down = home == Home::TopLeft || home == Home::TopRight || home == Home::TopCentre || home == Home::Under;
            // (`stay` holds it on its parent while one of its sizes has room there: `loose`; in the parent's own place - the
            // parent not shown - it slides as the parent would: the side chat at 800 x 600 with no list met the arch there
            // and was hidden, 9 Dec launch frame)
            for (int pass = 0; by && (up || down) && !(r.stay && !stood && !loose) && pass <= i; ++pass)
            {
                float need = 0;
                const ElementOut* off = nullptr;
                const Ext x = Extent(e);
                for (int j = 0; j < i; ++j)
                {
                    const ElementOut& o = els[static_cast<size_t>(j)];
                    if (!SlidesOff(r, o, drawerOf))
                        continue;
                    const Ext ox = KeptExtent(o, r, W_);
                    if (!Overlap(x, ox, gap))
                        continue;
                    // (1 base px past it, x s as every room: one screen px was 3 at 3840x2160 against 1280x720's, the box gate)
                    if (const float clear = Clear(x, ox, up, gap, H_) + b + e.gap; clear > need)
                        need = clear, e.restsOn = o.Carries() ? &o : nullptr, off = &o;
                }
                if (!(need > 0)) // (only the clear centre met, or its panel's corner: no slide clears it - its next step)
                    break;
                slidOne = slidOne && (!slidOff || slidOff == off), slidOff = off;
                e.y0 += up ? -need : need, e.y1 += up ? -need : need, slid += need;
                by = nullptr;
                if (e.y0 < 0 || e.y1 > H_)
                {
                    by = "the screen's edge";
                    break;
                }
                by = meets();
            }
            slides = slid > 0;
            // (a size kept is not worth a place: given up unless it stands where the last frame had it)
            if (keeps && (by || (slides && fabsf(e.y0 - e.grow.to[1]) > 0.5f)))
            {
                canHold = false;
                continue;
            }
            // (the clear centre alone met at its last step - no smaller form to give: it stands there, the least it shows,
            // never hidden for the centre - every element shown; the report says so; another outline met still hides it; the
            // help and the notes go instead, Row::leaves)
            const bool last = next < 1;
            const bool inCentre = by == kCentreMet && last && !r.leaves;
            if (form >= 0 && (!by || last)) // (this form's place, or none where not even its fewest rows have room; the next form)
            {
                ElementOut::Base& all = e.base;
                if ((!by || inCentre) && all.up)
                    all = {true, std::min(all.x0, e.x0), std::min(all.y0, e.y0), std::max(all.x1, e.x1), std::max(all.y1, e.y1)};
                else if (!by || inCentre)
                    all = {true, e.x0, e.y0, e.x1, e.y1};
                all.kept = all.up;
                ++form, rowsAt = r.maxRows, step = tries = -1, turns = 0;
                continue;
            }
            if (!by || inCentre)
            {
                e.shown = true;
                by = nullptr;
                // (its rise from its home: the hold's, as high as it slid before - off what it slid off then - and this frame's)
                const float held = r.second.parent ? e.lift : 0.0f;
                e.slid = held + slid;
                e.slidOff = slid > 0 ? (slidOne && (!(held > 0) || slidOff == e.wasSlidOff) ? slidOff : nullptr) : held > 0 ? e.wasSlidOff : nullptr;
                if (r.second.parent)
                    e.lift += slid;
                char buf[96];
                if (given)
                    snprintf(buf, sizeof buf, slid > 0 ? "gave way: %d rows, slid %.0f px" : "gave way: %d rows", rowsAt, slid);
                else if (slid > 0)
                    snprintf(buf, sizeof buf, "gave way: slid %.0f px", slid);
                if (given || slid > 0)
                    e.gave = buf;
                if (r.fixture && r.kind != kElArch && MeetsCentre(Extent(e), W_, H_, gap)) // (it gives nothing up for it: said alone)
                    e.gave = "in the clear centre: a fixture";
                if (inCentre)
                    e.gave += std::string(e.gave.empty() ? "" : "; ") + "in the clear centre: no smaller form";
                if (stood)
                    e.gave = std::string("in the place of ") + stood + " (not shown)" + (e.gave.empty() ? "" : "; ") + e.gave;
                if (anyway)
                    e.gave += std::string(e.gave.empty() ? "" : "; ") + "no room: shown over what stands there";
                if (e.second)
                    e.gave = "at its second place" + (inFirst.empty() ? inFirst : " (its own: " + inFirst + ")") + std::string(e.gave.empty() ? "" : "; ") + e.gave;
                break;
            }
            if (r.second.parent && !e.second)
            {
                inFirst = std::string(by ? by : "") + (slidOff ? std::string(", off ") + slidOff->row->id : std::string());
                toSecond(0);
                continue;
            }
            if (last && r.stay && !stood && !loose)
            {
                loose = true, rowsAt = r.maxRows, step = tries = -1;
                continue;
            }
            if (last && r.always && !anyway) // (its fewest rows kept, at its own home: Row::always)
            {
                anyway = true, e.second = false, e.lift = 0, stand({r.home, r.parent, r.mx, r.my});
                continue;
            }
            if (last)
                break;
            rowsAt = next, step = nextStep;
        }
        if (by)
        {
            char buf[64];
            snprintf(buf, sizeof buf, "gave way to %s", by);
            e.gave = buf;
            e.noRoom = true;
        }
        // (a size kept gives way to a later panel: fewer rows, its second place, no room, or the top edge's strip pushed down, where one
        // it met or stands on keeps one. One that only stands further off for it keeps its place: that is what the keeping is for)
        leans = leans || (under && under->grow.holds);
        e.grow.holds = e.shown && (keeps || leans);
        inWay = inWay || (leans && (e.noRoom || (e.shown && (rowsAt < r.maxRows || (e.second && !e.wasSecond) || (slides && besideOthers)))));
        // THE CALM LAYER (h2_sense.h): an element it hides whole is placed as any, then not shown unless the pointer is over
        // its outline (the reveal; Fade brings it in). A living cue still shows the list's one row, bare: the element is that row
        // then, at the foot of the whole list's place, its outer edge on that one's
        e.hovered = e.shown && !e.bare && CalmOverOutline(m, e);
        if (e.shown && !e.bare && CalmHides(m, r.kind) && !e.hovered && !CalmWakes(m))
        {
            e.gave = "hidden in calm (h2_sense.h CalmHides; the pointer over its outline shows it)";
            e.shown = e.bare = CueLives(m);
            if (e.bare)
            {
                const Size s = k.measure(m, r, e, in, measureAt(e.u), e.u, b, W_, H_, 1);
                if (e.x0 + e.x1 < W_)
                    e.x1 = e.x0 + s.w;
                else
                    e.x0 = e.x1 - s.w;
                e.y0 = e.y1 - s.h, e.rows = s.rows;
                e.gave = "hidden in calm but for the cue's row (h2_sense.h CueRow)";
            }
        }
        e.grow.holds = e.grow.holds && e.shown && !e.bare;
        if (e.shown && !e.base.up)
            e.base = {true, e.x0 + e.seat.left, e.y0 + e.seat.rise, e.x1, e.y1}; // (without its drawer: what stands on it stays)
        if (e.shown && e.bare && !e.wasBare && e.fade > 0) // (one picture an element: the whole list fades out, then the row comes)
            e.shown = false, e.gave = "the whole list fading out before the cue's row";
        if (!wants)
            StandEdge(e, false, m, in);
        if (e.shown && e.allUnknown)
            e.gave = "every fact it reads unknown: shown for its data-unknown stand-in's life (room bump)" + (e.gave.empty() ? std::string() : "; " + e.gave);
        if (!e.shown || !was)
            e.keyKept = e.keyLive = e.keyWords = 0; // (shown again: made again)
    }
    if (!inWay || pass != Pass::Panels) // (the marks keep no size)
        return;
    for (ElementOut& e : els) // (every size kept ends here: placed again once, with none)
        e.grow.opened[0] = e.grow.opened[1] = -1e300;
    Rewind();
    Place(m, in, text, pass);
}

void Frame::Rewind() // (the frame's start, Build's: a placing of the panels undone)
{
    for (size_t i = 0; i < els.size() && i < start_.size(); ++i)
    {
        ElementOut& e = els[i];
        StandLifeState& st = e.stand;
        const StartState& s = start_[i];
        st.wanted = s.wanted, st.live = s.live, st.t0 = s.t0, st.last = s.last, st.delay = s.delay, st.key = s.standKey;
        e.keyKept = s.keyKept, e.keyLive = s.keyLive, e.keyWords = s.keyWords;
    }
}

// WHO ANNOUNCES A NEW OBJECTIVE (h2_edges_goal.cpp): its bare line at the top centre where the top edge has its room and
// nobody speaks; else the Neural Net panel, whose row then grows - known only once the line's place is, so the panels are
// placed again with that one told (ElementOut::announce). Every other frame places them once.
void Frame::Announce(const Model& m, const FrameIn& in, Painter& measure)
{
    for (const ElementOut& e : els)
        announce_ = announce_ || (e.goesTo && EdgesAnnounce(m, in, lifeNow_, e));
    if (!announce_)
        return;
    Rewind();
    Place(m, in, measure, Pass::Panels);
}

namespace
{
// the ship's own looks as handed in (KindFns::ship): the patterns drawn - their look's print and tones, the tries - and the
// cruise colour
uint64_t ShipKey(const FrameIn& in)
{
    Hash h;
    h.I(in.cruiseTone);
    bool patterned = false;
    for (int i = 0; in.patterns && i < kPatMeters; ++i)
        patterned |= in.patterns->meter[i].ok;
    if (!patterned)
        return h.h;
    h.I(2).Bytes(in.patterns->print.data(), in.patterns->print.size());
    for (int i = 0; i < kPatMeters; ++i)
    {
        const PatternIn& pi = in.patterns->meter[i];
        h.I(pi.ok ? 1 : 0).I(pi.tone).Bytes(pi.tile.key.data(), pi.tile.key.size());
    }
    for (int i = 0; i < 3; ++i)
        if (const archdress::Motif* mo = in.patternMotif[i])
        {
            const std::vector<float> mk = PatternMotifKey(*mo);
            h.I(3 + i).Bytes(mk.data(), mk.size() * sizeof(float));
        }
    return h.h;
}
// everything a frame's blocks are all made from, as the host hands it in: another answer, and Build makes (nearly) every
// block again
uint64_t SetupKey(const Given& g, const FrameIn& in)
{
    Hash h;
    h.I(g.W).I(g.H).I(g.scene).I(g.hudSize).I(g.textPick).F(g.floor).I(static_cast<int64_t>(in.layout ? in.layout->stamp : 0)).Bytes(g.house.data(), g.house.size());
    return h.I(static_cast<int64_t>(DressKey(in.dress))).h;
}
} // namespace

bool Frame::MadeFor(const Model& m, const FrameIn& in) const { return !els.empty() && setup_ == SetupKey(m.given, in); }

bool Frame::Build(const Model& m, const FrameIn& in, std::string& why)
{
    // the player's own choices beside the looks handed in (Given::energyBand, commHologram): the same looks with those switched
    const bool band = m.given.energyBand && in.archFin && !in.archFin->energy;
    const bool bust = m.given.commHologram && in.edges && !in.edges->head.Light();
    const bool noLine = in.travel && in.travel->nav.on && TurnedOff(m, "navline"); // (by its look: the waypoint's arrow comes back then, OW 1228)
    if (band || bust || noLine)
    {
        FrameIn own = in;
        ArchFinLook arch;
        EdgesLook edges;
        TravelLook travel;
        if (noLine)
            travel = *in.travel, travel.nav.on = false, own.travel = &travel;
        if (band)
            arch = *in.archFin, arch.energy = true, own.archFin = &arch;
        if (bust)
            edges = *in.edges, edges.head.form = kHeadLight, own.edges = &edges;
        return Build(m, own, why);
    }
    cost = Cost();
    setup_ = SetupKey(m.given, in);
    if (!Check(m.given, why))
    {
        els.clear(), plan.clear();
        return false;
    }
    if (!in.fonts || !in.look)
    {
        why = "no font source or look";
        return false;
    }
    if (!in.layout || in.layout->rows.empty())
    {
        why = "no layout (layout.tsv: where every element stands)";
        return false;
    }
    // the look: the host's base dressed by the house and the situation (h2_house.h); its bytes are in every block's key, the
    // situation's colours only in the blocks that asked for one (Painter::usedSit)
    opacity_ = m.given.opacity;
    light_.Begin();
    newcomers_.Step(m), hectic_.Step(m);
    uint32_t ends[kSits][2]; // (each situation's frame ends in this house)
    {
        Look k = LookFor(*in.look, in.houses, m.given.house, m.given.situation, nullptr);
        k.faceColours = in.faceColours ? 1 : 0, k.glowK = m.given.glow;
        Suit(k, m.given.dark, m.travel.colours.set, StandingRgb(m.travel.colours, kHostile));
        // the whole-HUD look's colours of the moment (h2_hudlook.h HudTint: the hits' clock carried frame to frame)
        for (int s = 0; s < kSits; ++s)
        {
            Look ks = LookFor(*in.look, in.houses, m.given.house, s, nullptr);
            Suit(ks, kDarkOff, m.travel.colours.set, StandingRgb(m.travel.colours, kHostile)); // (Dark Mode turns no colour)
            ends[s][0] = ks.fam[kFamFrame][0], ends[s][1] = ks.fam[kFamFrame][1];
        }
        if (in.hud)
        {
            const uint32_t cruise = in.cruiseTone ? in.cruiseTone : CruiseToneOf(in.patterns, 0);
            HudTint(*in.hud, m, ends, cruise, hudClock_, k, &hudNow_);
        }
        else
            hudNow_ = HudNow();
        LifeStep(m, ends, hudNow_.panelHeat, HudFlashRgb(), hectic_.now, lifeClock_, lifeNow_, in.edges, HabitFor(in.houses, m.given.house), k.edge);
        lifeNow_.before = arrives_ ? -1e300 : fadeT_;
        lows_.Step(m, lifeNow_);
        // the look's bytes go in last (below): the whole, and without the situation's colours
        Hash hl;
        if (k.form) // (the house's form is the host's, read once: its contents stand for it)
            hl.I(3).I(static_cast<int64_t>(k.form->key));
        if (in.dress)
            hl.I(1).I(static_cast<int64_t>(DressKey(in.dress)));
        if (in.buttons) // (the chips' shapes: h2_buttons.h)
            hl.I(5);
        beatLight_ = BeatLight(m, lifeNow_, in.edges);
        Look kl = k; // (the ship's own colours out: below, KindFns::ship)
        kl.cruise = kl.cruiseAlarm = 0;
        Look kw = kl; // (the situation's colours out: the frame family, the rim's, the situation)
        kw.fam[kFamFrame][0] = kw.fam[kFamFrame][1] = kw.fam[kFamCalm][0] = kw.fam[kFamCalm][1] = 0, kw.sit = 0;
        Hash hw = hl;
        hw.I(9).Bytes(&kw, sizeof kw);
        lookWordsKey_ = hw.h;
        hl.Bytes(&kl, sizeof kl);
        lookShipKey_ = Hash().I(static_cast<int64_t>(ShipKey(in))).I(k.cruise).I(k.cruiseAlarm).h;
        look_ = k;
        if (hl.h != lookKey_ || m.given.house != lookHouse_) // (said once per change: an unchanged frame makes no string)
        {
            lookKey_ = hl.h, lookSaid_.clear(), lookHouse_ = m.given.house;
            const HouseRow* hr = HouseById(in.houses, m.given.house);
            if (!hr)
                LookFor(*in.look, in.houses, m.given.house, m.given.situation, &lookSaid_);
            else if (!hr->id.empty() || m.given.situation)
                lookSaid_ = "house " + (hr->id.empty() ? std::string("base") : hr->id) + " (" + hr->name + (hr->file.empty() ? "" : ", " + hr->file) +
                            "), situation " + SitName(m.given.situation) +
                            (in.dress ? ", arch dress " + in.dress->file : std::string(!hr->dress.empty() ? ", arch dress NOT GIVEN (the base cells)" : "")) +
                            "; " + hr->drawn;
        }
    }
    static_assert(kTypeFloorPx == kTextFloorPx, "the type's floor (h2_paint.h TypeEm) is the text floor");
    const float W = static_cast<float>(m.given.W), H = static_cast<float>(m.given.H);
    // the frame's type (h2_paint.h SceneType): the one text table's floor and leasts, whatever the scene (h2_elements.h, OW 2172)
    const FlightText ft = FlightTextAt(W, H, m.given.hudSize, m.given.textPick);
    scene_ = SceneType(); // (set on every painter the frame makes: Painter::SetScene)
    scene_.floorPx = ft.floorPx, scene_.leastK = ft.leastK, scene_.flight = true, scene_.base = OneBase{ft.s};
    scene_.hudSize = m.given.hudSize;
    scene_.sign = signsize::Of(m.given.hudSize) * ft.s;
    text_ = ft;
    // the panels' unit (h2_elements.h LiftU: the table's body em / 24); the painter's floor its smallest step (a word's the
    // table's floor too: Painter::Px)
    float uN = 0; // (Normal's)
    const float u = LiftU(W, H, m.given.floor, m.given.hudSize, 1u << m.given.scene, uN, m.given.textPick), floor = kSmallest * u;
    const float uK = ft.keptU; // (what keeps its size: ElementDef::sized)
    // the layout: the element rows as its file places them (h2_elements.h Layout); another layout places every element afresh
    // (its blocks made again: their boxes are in their keys)
    if (rows_.empty() || in.layout->stamp != layout_)
    {
        rows_ = in.layout->rows, layout_ = in.layout->stamp;
        els.clear(), els.resize(rows_.size());
        if (u_ > 0) // (as below)
            light_.Clear();
    }
    const int n = static_cast<int>(rows_.size());
    if (u != u_ || uN != uN_ || uK != uK_ || W != W_ || H != H_ || els.size() != static_cast<size_t>(n))
    {
        // (the stand-ins' edges outlive it - a scene's own unit, a load: its rearm and its life still count; their shapes are
        // made again with the atlas)
        std::vector<StandLifeState> edges(static_cast<size_t>(n));
        for (size_t i = 0; i < edges.size() && els.size() == edges.size(); ++i)
        {
            const StandLifeState& o = els[i].stand;
            edges[i].wanted = o.wanted, edges[i].live = o.live, edges[i].t0 = o.t0, edges[i].last = o.last, edges[i].delay = o.delay;
            edges[i].made = o.made + 1, edges[i].sweepMade = o.sweepMade + 1; // (its blocks' stamps move on: never a stale block)
        }
        els.clear(), els.resize(static_cast<size_t>(n));
        for (size_t i = 0; i < edges.size(); ++i)
            els[i].stand = std::move(edges[i]);
        if (u_ > 0) // (a new frame: the atlas and the light map as the host handed them in, empty or made ahead: TakeAhead)
            ClearAtlas(), light_.Clear();
    }
    u_ = u, uN_ = uN, uK_ = uK, W_ = W, H_ = H;
    atlas.later = in.laterItems, atlas.ItemsBack();
    atlas.laterLetters = in.laterLetters, atlas.holdLetters = in.holdLetters;
    const auto anew = [](ElementOut& e) { // all it shows is painted anew where it stands: a drawer goes on on its way (h2_grow.h)
        e.keyKept = e.keyLive = e.keyWords = 0, e.lettersWait = false;
        for (Slot& s : e.slots)
            s.key = 0;
        for (Sub& s : e.subs)
            s.key = s.at = 0, s.form.Clear(), s.v.Clear();
    };
    if (atlas.LettersBack()) // (the letters its texts waited for)
        for (ElementOut& e : els)
            if (e.lettersWait)
                anew(e);
    models = in.models;
    if (in.models)
        in.models->Step(H);
    size_t cap0 = 0;
    for (const ElementOut& e : els)
    {
        cap0 += Capacity(e.kept) + Capacity(e.words) + e.host.capacity() * sizeof(V);
        for (const Slot& s : e.slots)
            cap0 += Capacity(s.v);
    }
    cap0 += plan.capacity() * sizeof(Draw);
    const unsigned long long look0 = atlas.lookups;
    Lists scratch; // (the measures paint nothing)
    Painter measure(scratch, atlas, *in.fonts, look_, u, floor, H / 1080);
    measure.SetScene(scene_);
    const float b = H / 1080;
    // an element's blocks made again as their keys say: its kept block (`chrome`), its words block (`words`: the kind's paint
    // given its painter), its live slots
    auto paint = [&](ElementOut& e, const Look& look, uint64_t lookKey, bool chrome, bool words, uint64_t kk, uint64_t kw, uint64_t kl) {
        if (words)
        {
            Growth::Said& were = e.grow.wordsWere;
            were.Clear();
            if (e.says) // (another's, it may be: it goes as these come, h2_grow.h)
                were.is = std::exchange(e.says, 0), std::copy(e.grow.to, e.grow.to + 4, were.at), std::swap(were.lists, e.words);
            for (size_t i = 0; were.is && i < e.slotsUsed; ++i) // (its figures with it)
            {
                const Lists& from = e.slots[i].Stood();
                Lists& to = were.lists;
                for (LitSpan s : from.lit)
                    s.first += to.v[s.layer].size(), to.lit.push_back(s);
                for (int L = 0; L < kLayers; ++L)
                    to.v[L].insert(to.v[L].end(), from.v[L].begin(), from.v[L].end());
            }
            e.words.Clear(), e.unknownOf[0].clear(), e.gapsOf[0].clear();
            e.freshWords = true;
        }
        if (chrome)
        {
            KeepDrawer(e);
            e.kept.Clear();
            e.host.clear(), e.hostTex = 0, e.hostLayer = -1, e.hostDrawn = 0, e.holds = e.whose = 0, e.turns = e.faceTurns = e.faceInPlace = false;
            e.meters.clear(), e.cells.clear(), e.regions.clear(), e.unknownOf[1].clear(), e.pending.clear(), e.drew.clear(), e.gapsOf[1].clear();
            for (Lists& l : e.parts)
                l.Clear();
            for (size_t& at : e.wordsAt) // (its words after its kept lists unless its kind says where: Ctx::Words)
                at = static_cast<size_t>(-1);
            e.beat.Clear();
            e.fresh = true;
        }
        const unsigned long long waited = atlas.waits;
        const int sheet = e.row->sheet; // (its sheet of the light map: Life)
        e.kept.sheet = e.words.sheet = e.beat.sheet = sheet;
        e.slotsUsed = 0, e.seats.clear(); // (its live ships: as this paint says)
        ++e.subSeen;
        for (Sub& s : e.subs)
            s.used = false;
        e.spans.clear(), e.hits.clear();
        Painter p(e.kept, atlas, *in.fonts, look, e.u, kSmallest * e.u, b), pw(e.words, atlas, *in.fonts, look, e.u, kSmallest * e.u, b);
        SceneType its = scene_;
        if (e.row->sized) // (what keeps its size keeps its words' size too: Normal's table at every HUD size, PenBaseEm)
            its.hudSize = 1;
        p.SetScene(its), pw.SetScene(its);
        p.sheet = sheet; // (its chrome's frame colour: the sheet's, Painter::sheet)
        p.Into({e.x0, e.y0, e.x1, e.y1}), pw.Into({e.x0, e.y0, e.x1, e.y1});
        p.Stand(e.side), pw.Stand(e.side);
        const bool inPanel = e.joins > 0 || (!chrome && e.boxesKept > 0); // (who speaks, joined to a panel: that one's outline stands round it)
        p.StandInPanel(inPanel, nullptr), pw.StandInPanel(inPanel, &p);
        // (a slot's look: the kinds that draw the ship's own looks hold them too)
        const uint64_t slotLook = KindOf(e.row->kind).ship ? Hash().I(static_cast<int64_t>(lookKey)).I(static_cast<int64_t>(lookShipKey_)).h : lookKey;
        Ctx c{m, e, p, chrome, e.u, b, W, H, in, cost, light_, slotLook, 1, words ? &pw : nullptr};
        e.liveSit = false;
        c.wordKey = lookWordsKey_;
        (e.closed ? ClosedKind() : KindOf(e.row->kind)).paint(c);
        // (the panels that close: a click on the title row, or on the bar it left, turns one into the other. The weapons box has no title row: the options close it)
        if (const int part = e.row->kind == kElWindow || e.bare ? -1 : hudparts::PartOf(e.row->id); part >= 0 && hudparts::kParts[part].closes && (e.closed || e.row->kind != kElWeapons))
            e.hits.push_back({e.x0, e.y0, e.x1, e.closed ? e.y1 : e.y0 + ClosedHeight(p, e.u) - PanelGaps(p, e.u).inset, ActionKind::Panel, static_cast<uint32_t>(part)});
        if (words) // (did its words ask for a situation's colour: its key holds them from now on, h2_hudlook.h)
            e.wordsSit = pw.usedSit, e.outlinesWords = pw.outlines, e.cutsWords = pw.cuts, e.padWordsWords = pw.padWords, e.signsWords = pw.signs;
        if (chrome)
            e.keptSit = p.usedSit, e.outlinesKept = p.outlines, e.boxesKept = p.boxes, e.cutsKept = p.cuts, e.padWordsKept = p.padWords, e.signsKept = p.signs;
        for (size_t i = e.slotsUsed; i < e.slots.size(); ++i) // (a word no longer drawn)
            if (e.slots[i].key)
                e.slots[i].Remake(0);
        for (Sub& s : e.subs) // (a sub-block no longer drawn: its form kept, its copy gone)
            if (!s.used && s.at)
                s.v.Clear(), s.at = 0;
        if (words || chrome) // (the two blocks' unknowns and gaps joined, the words block's first: the order the kind drew them in)
        {
            e.unknown = e.unknownOf[0];
            for (const std::string& f : e.unknownOf[1])
                if (std::find(e.unknown.begin(), e.unknown.end(), f) == e.unknown.end())
                    e.unknown.push_back(f);
            e.gaps = e.gapsOf[0];
            e.gaps.insert(e.gaps.end(), e.gapsOf[1].begin(), e.gapsOf[1].end());
        }
        e.lettersWait = e.lettersWait || atlas.waits != waited;
        if (!p.ok || !pw.ok)
        {
            e.ok = false, e.why = !pw.ok ? pw.why : p.why;
            e.kept.Clear(), e.words.Clear(), e.beat.Clear();
            e.host.clear(), e.hostTex = 0, e.hostLayer = -1, e.hostDrawn = 0, e.seats.clear();
            for (Slot& s : e.slots)
                s.Remake(0);
            e.subs.clear();
            e.keyKept = e.keyLive = e.keyWords = 0;
        }
        else
            e.ok = true, e.why.clear(), e.keyKept = kk, e.keyWords = kw, e.keyLive = kl;
    };
    for (ElementOut& e : els)
        e.stand.fresh = e.stand.sweepFresh = false;
    // the place (outlines only: no drawing moves it), then the drawing
    auto draw = [&] {
        int h0 = atlas.Height();
        bool grown = false, emptied = false, cleared = false; // (each once a frame, the growth once more after a clearing)
        const double dt = m.given.t - fadeT_;
        Slides(dt); // (the panel who speaks hangs from: painted round both, as far as that is out)
        // (the pictures handed in: one that came, went or changed paints the blocks of the kinds that show its slot, once)
        auto picsKey = [&](const PicSlot* slot) {
            Hash h;
            if (in.pictures && slot)
                for (const auto& a : *in.pictures)
                    if (a.first >= slot->first && a.first <= slot->last)
                        h.I(a.first).I(a.second.n).I(static_cast<int64_t>(a.second.key)).I(atlas.ItemsMade(a.first));
            return static_cast<int64_t>(h.h);
        };
        Hash rows; // (the pictures the windows' rows and cards ask for)
        for (const Window& w : m.windows)
        {
            for (const WinList& l : w.lists)
                for (const WinRow& r : l.rows)
                    rows.I(r.pic);
            for (const WinCard& k : w.cards)
                rows.I(k.pic);
        }
        const uint64_t rowPics = rows.h;
        for (;;)
        {
            for (ElementOut& e : els)
            {
                e.fresh = e.freshWords = false;
                for (Slot& s : e.slots)
                    s.made = s.moved = false;
                for (Sub& s : e.subs)
                    s.made = s.moved = false;
                if (!e.shown)
                    continue;
                bool forced = false;
                for (const std::string& f : in.fail)
                    forced = forced || f == e.row->id;
                if (forced)
                {
                    e.ok = false, e.why = "failed on purpose (--fail)";
                    e.kept.Clear(), e.words.Clear(), e.host.clear(), e.slotsUsed = 0, e.keyKept = e.keyLive = e.keyWords = 0;
                    e.beat.Clear();
                    continue;
                }
                // (the place, the rows, the atlas, the pictures and the look: in both blocks' keys)
                const KindFns& kind = e.closed ? ClosedKind() : KindOf(e.row->kind);
                Hash hk, hl;
                hk.F(e.x0).F(e.y0).F(e.x1).F(e.y1).F(e.u).I(e.side).I(e.rows).I(atlas.Height()).I(picsKey(kind.pics)).I(picsKey(kind.pics2)).I(picsKey(kind.pics3));
                Hash hw = hk;
                hk.F(e.down);
                if (kind.ship) // (the look itself: keyOf, below)
                    hk.I(static_cast<int64_t>(lookShipKey_));
                kind.keys(m, e, hk, hw, hl);
                BarKeys(m, *e.row, in, hk, hl); // (what its bars wear: a picture that comes late, h2_barlook.h)
                if (e.row->kind == kElCard) // (its wire view, h2_wire.h: another picture of it writes texels alone)
                {
                    const int64_t room = WireRoom(m, in) ? 1 : 0;
                    hw.I(room), hk.I(room).I(in.wire && in.wire->beats() ? 1 : 0);
                    hl.I(in.wire ? static_cast<int64_t>(in.wire->serial) : 0);
                    // (the live ship's picture in its stead: its quad is the kept block's, made again when the picture comes, goes or moves)
                    hk.I(in.ships && m.target.id.Has() ? static_cast<int64_t>(in.ships->Key(m.target.id.v, kCellCard)) : -1);
                }
                // (its focus mark is what it says: in its words block's key, or its kept block's when it has none)
                if (in.focus && !in.focus->element.empty() && in.focus->element == e.row->id)
                    (kind.words ? hw : hk).I(1 + static_cast<int64_t>(in.focus->subject));
                // (each block: the look without the situation's colours, unless it asked for one when made - its key kept with
                // what it asked, so the frame after it makes nothing again. A change of them crosses the screen as a wave
                // (h2_life.h): what stands outside the light layers has the colours the wave has brought to its element)
                uint32_t now[2];
                LifeEnds(lifeNow_, ends, LifeOf(e), now);
                const bool as = now[0] == look_.fam[kFamFrame][0] && now[1] == look_.fam[kFamFrame][1];
                const uint64_t lookKey = as ? lookKey_ : Hash().I(static_cast<int64_t>(lookKey_)).I(now[0]).I(now[1]).h;
                auto keyOf = [&](Hash x, bool sit) { return x.I(static_cast<int64_t>(sit ? lookKey : lookWordsKey_)).I(sit ? 1 : 0).h; };
                const uint64_t kwNow = keyOf(hw, e.wordsSit), kkNow = keyOf(hk, e.keptSit), klNow = keyOf(hl, e.liveSit);
                const bool chrome = kkNow != e.keyKept || !e.keyKept;
                const bool words = kind.words && (kwNow != e.keyWords || !e.keyWords);
                if (!chrome && !words && klNow == e.keyLive && e.keyLive)
                    continue;
                if (!as)
                    waveLook_ = look_, waveLook_.fam[kFamFrame][0] = waveLook_.fam[kFamCalm][0] = now[0], waveLook_.fam[kFamFrame][1] = waveLook_.fam[kFamCalm][1] = now[1];
                paint(e, as ? look_ : waveLook_, lookKey, chrome, words, kkNow, kind.words ? kwNow : 0, klNow);
                if (e.ok && e.keyLive)
                    e.keyLive = keyOf(hl, e.liveSit);
                if (words && e.ok && e.keyWords)
                    e.keyWords = keyOf(hw, e.wordsSit);
                if (chrome && e.ok && e.keyKept)
                    e.keyKept = keyOf(hk, e.keptSit);
            }
            Stand(m, in);
            const bool grew = atlas.Height() != h0 && !grown, full = atlas.ProfilesFull() && !emptied;
            const bool out = !cleared && ((atlas.Full() && overLook_ != lookKey_) || (!atlas.NoRoom().empty() && overPics_ != rowPics));
            if (!grew && !full && !out)
            {
                cost.atlasGrew = grown, cost.profilesEmptied = emptied, cost.profilesOver = atlas.ProfilesFull();
                cost.atlasCleared = cleared, cost.atlasOver = atlas.Full(), cost.picsOut = atlas.NoRoom().size();
                if (cleared && atlas.Full()) // (this look alone does not fit: not cleared again for it, a frame on frame's work)
                    overLook_ = lookKey_;
                if (cleared && !atlas.NoRoom().empty()) // (nor for these rows' pictures: one landing later finds the same)
                    overPics_ = rowPics;
                break;
            }
            // the atlas grew - every v made before it moved - or a profile found no room (they are kept by their shapes, and a
            // long flight's shapes never end), or a glyph, a picture or a sheet found none (the looks worn before this one
            // left theirs): emptied of them, everything made again
            if (full)
                atlas.ClearProfiles();
            grown |= grew, emptied |= full;
            if (out)
                ClearAtlas(), cleared = true, grown = false;
            h0 = atlas.Height();
            ++cost.atlasRepaint;
            for (ElementOut& e : els)
            {
                anew(e), e.stand.key = e.stand.sweepKey = 0;
                e.grow.drawer.Clear(), e.grow.face.Clear(), e.grow.spare.Clear(), e.grow.spareFace.Clear(), e.grow.wordsWere.Clear(), e.grow.wordsGone.Clear(), e.left.Clear(), e.kept.drawer = e.kept.face = e.kept.also = {}; // (what a drawer held is painted no more)
                if (!e.shown) // (nor what is on its way out: its pictures' places in the atlas may be others' now; the panel it hung from is painted without it)
                    e.leaving = false, e.fade = 0;
            }
            Slides(dt >= 0 && dt < 1 ? 0 : dt);
        }
    };
    Turn(m);
    start_.resize(els.size());
    for (size_t i = 0; i < els.size(); ++i) // (the frame's start: every pass of Announce places from it)
    {
        ElementOut& e = els[i];
        e.wasShown = e.shown || e.off, e.wasHidden = e.allUnknown && !e.shown; // (one turned off is placed as if it had stood)
        if (e.wasShown)
            e.wasSecond = e.second, e.wasLift = e.lift, e.wasBeside = e.beside, e.showed = e.shows, e.wasBare = e.bare, e.wasSlidOff = e.slidOff;
        else
            e.showed.clear(); // (hidden: nothing held - its place is judged anew when it comes back)
        const StandLifeState& st = e.stand;
        start_[i] = {st.wanted, st.live, st.t0, st.last, st.delay, st.key, e.keyKept, e.keyLive, e.keyWords};
    }
    announce_ = false;
    // (the edges look stamped once: every edge row and the sphere hold it in their keys; the whole look hashed, about 5 us,
    // was 12-15 times a frame)
    const uint64_t edgesKey = in.edges ? EdgesLookKey(*in.edges) : 0;
    for (ElementOut& e : els)
        e.edgesLookKey = edgesKey;
    AskKnown(m);
    Place(m, in, measure, Pass::Panels);
    Announce(m, in, measure);
    Place(m, in, measure, Pass::Marks);
    // WHAT THE PLAYER TURNED OFF OR CLOSED (Given::partsOff, partsClosed; the setting hud_parts): done only here, when every element stands
    // where it stands with all of them on - nothing moves into its place (the panels are fixtures, OW 1984). A closed panel is its title bar
    // in its own corner: the top panels' title stays where it is; a bottom panel's bar stands at its foot, so it stays still while the rows it
    // hides come and go (OW 2000). The sensor cue's bare row goes with the list off or closed, being the list's own (h2_sense.h CueRow): its
    // name and range stand at the object then (ElementOut::rowSays). Who fires at the player and who hits him (OW 2194) is the threat sphere's
    const uint32_t off = static_cast<uint32_t>(m.given.partsOff), closed = static_cast<uint32_t>(m.given.partsClosed);
    for (ElementOut& e : els)
    {
        const int part = (off | closed) && e.row && e.shown ? hudparts::PartOf(e.row->id) : -1;
        const bool close = part >= 0 && (closed >> part & 1) && hudparts::kParts[part].closes;
        e.off = part >= 0 && ((off >> part & 1) || (close && e.bare));
        if (e.off)
            e.shown = false, e.gave = "turned off by the player (hud_parts): its place stays empty", e.keyKept = e.keyLive = e.keyWords = 0,
            StandEdge(e, false, m, in);
        const bool was = e.closed;
        if (e.closed = close && e.shown && !e.allUnknown; e.closed)
        {
            measure.Stand(e.side);
            const float h = ClosedHeight(measure, e.u);
            (e.row->home == Home::BottomLeft || e.row->home == Home::BottomRight ? e.y0 : e.y1) = e.row->home == Home::BottomLeft || e.row->home == Home::BottomRight ? e.y1 - h : e.y0 + h;
            e.gave = "closed to its title bar by the player (hud_parts)";
        }
        if (e.closed != was) // (painted by another kind's hand: nothing of the other's blocks stays)
            e.words.Clear(), e.unknownOf[0].clear(), e.gapsOf[0].clear(), e.freshWords = true, e.keyKept = e.keyLive = e.keyWords = 0;
    }
    GrowBack();
    draw();
    for (ElementOut& e : els) // (a last page moved to another row this frame: sent once more, as that row's)
        if (std::exchange(e.sendAgain, false))
            e.fresh = e.freshWords = true, std::for_each(e.subs.begin(), e.subs.end(), [](Sub& s) { s.moved = s.used; });
    Grow(m, m.given.t - fadeT_);
    Fade(m);
    Life();
    for (ElementOut& e : els) // (the low bars' beat, whether their kind painted this frame or not)
        for (size_t i = 0; e.Drawn() && i < e.slotsUsed; ++i)
            if (Slot& s = e.slots[i]; s.lowBar)
                s.light = lows_.Light(s.lowBar);
    Plan(in);
    atlas.SendLetters();
    cost.lookups = static_cast<size_t>(atlas.lookups - look0);
    size_t cap1 = 0;
    for (const ElementOut& e : els)
    {
        cap1 += Capacity(e.kept) + Capacity(e.words) + e.host.capacity() * sizeof(V);
        for (const Slot& s : e.slots)
            cap1 += Capacity(s.v);
    }
    cap1 += plan.capacity() * sizeof(Draw);
    cost.grows = cap1 > cap0 ? cap1 - cap0 : 0;
    return true;
}

// THE COST OF A FADE, a stopgap: a panel fading in or out is drawn at a light of its own (Draw::light), and Plan merges only
// runs of equal light, so for its kFadeIn / kFadeOut every layer's run is cut round it. Replays of a flight (flbench core
// --replay, replay_pictures.tsv's column fading): 35-38 draws while the list and the nearest ship fade in as hostiles come,
// 28-32 while the own ship's panel fades as they go (up to 4 of them further coats), 14-19 before and after; CostBar::draws
// is 23. Its end, lane life's: runs merged across unequal light (the light per vertex, or one light a layer). Its row:
// docs\STOPGAPS.md "fades cut runs" (the figures live here).
constexpr float kTurnClear = 0.3f; // the share of its light a last page has left as the one that takes its place starts
bool Frame::WindowsLeft() const
{
    return std::any_of(els.begin(), els.end(), [](const ElementOut& e) { return e.row && e.row->kind == kElWindow && (e.shown || e.leaving); });
}
void Frame::Turn(const Model& m)
{
    std::vector<std::string> now;
    for (const Window& w : m.windows)
        now.push_back(w.id + "\n" + w.shows);
    if (now == pages_)
        return;
    std::vector<ElementOut*> at;
    for (ElementOut& e : els)
        if (e.row && e.row->kind == kElWindow)
            at.push_back(&e);
    const double dt = m.given.t - fadeT_;
    const bool still = lifeNow_.still || !(dt >= 0 && dt < 1);
    // (another's content in a row: its row's own facts stay, its counts move on, so no block of the old one is taken for it)
    const auto place = [](ElementOut& to, ElementOut&& from) {
        const Row* const row = to.row;
        const Newcomers* const newcomers = to.newcomers;
        const LowBars* const lows = to.lows;
        const LifeNow* const life = to.life;
        const uint32_t wash = std::max(from.washMade, to.washMade) + 1, made = std::max(from.stand.made, to.stand.made) + 1, sweep = std::max(from.stand.sweepMade, to.stand.sweepMade) + 1;
        to = std::move(from);
        to.row = row, to.newcomers = newcomers, to.lows = lows, to.life = life, to.washMade = wash, to.stand.made = made, to.stand.sweepMade = sweep;
    };
    std::vector<float> came(at.size(), 0.0f); // the light each new one starts at: one that stood elsewhere in the list has its own
    for (size_t i = 0; i < at.size() && i < pages_.size(); ++i)
        if (const size_t to = static_cast<size_t>(std::find(now.begin(), now.end(), pages_[i]) - now.begin()); to < came.size() && at[i]->shown)
            came[to] = at[i]->fade;
    bool left = false;
    for (size_t i = 0; i < at.size(); ++i)
    {
        ElementOut& e = *at[i];
        const bool was = i < pages_.size() && e.shown, taken = i < now.size();
        if (was && taken && now[i] == pages_[i])
            continue;
        const bool stands = was && std::find(now.begin(), now.end(), pages_[i]) != now.end();
        const bool goes = !was && e.leaving; // (closed a moment ago, on its way out still as another page is opened: the same, not cut off)
        if (was && !stands && !taken) // (its row is free: it goes there, Fade)
            left = e.turned = true;
        else if (((was && !stands) || (goes && taken)) && !still && e.ok && e.fade > 0)
        {
            ElementOut* to = nullptr; // (a free row, past those that stand now: the one whose last page is nearest gone)
            for (size_t k = at.size(); k-- > now.size();)
                if (!(k < pages_.size() && at[k]->shown) && (!to || at[k]->fade < to->fade))
                    to = at[k];
            if (to)
            {
                const int by = to->row->sheet - e.row->sheet; // (its light's sheet: the new row's)
                const auto wear = [&](Lists& l) {
                    l.sheet += l.sheet >= 0 ? by : 0;
                    for (LitSpan& s : l.lit)
                        s.sheet += s.sheet >= 0 ? by : 0;
                };
                wear(e.kept), wear(e.words), wear(e.beat);
                for (Slot& s : e.slots)
                    wear(s.v), wear(s.stood), wear(s.dimmed);
                for (Sub& s : e.subs)
                    wear(s.v);
                e.shown = e.wasHere = false, e.leaving = e.turned = e.sendAgain = left = true;
                e.hits.clear(), e.seats.clear(), e.keyKept = e.keyLive = e.keyWords = 0;
                place(*to, std::move(e)); // (e keeps its own row: a pointer)
            }
        }
        if (stands && !taken)
            e.fade = 0;
        if (taken)
        {
            ElementOut fresh;
            fresh.fade = came[i], fresh.wasHere = came[i] > 0, fresh.over1 = 1;
            place(e, std::move(fresh));
        }
    }
    for (size_t i = 0; i < at.size() && i < now.size(); ++i)
        at[i]->turnsIn = at[i]->turnsIn || (left && !(at[i]->fade > 0));
    pages_ = std::move(now);
}

void Frame::Fade(const Model& m)
{
    const double dt = m.given.t - fadeT_;
    const bool still = lifeNow_.still || !(dt >= 0 && dt < 1); // (the first frame, the HUD drawn again after a while: as it stands)
    fadeT_ = m.given.t;
    const bool arrives = arrives_ && !lifeNow_.still; // (a frame's first: its windows come from dark, but those that stood in the one before)
    const std::vector<std::string> stood = std::move(stood_);
    arrives_ = false, stood_.clear();
    size_t nth = 0; // (the windows' rows are in the order of pages_: Turn)
    bool goes = false; // (a last page still in the way of the one that takes its place)
    for (const ElementOut& e : els)
        goes = goes || (e.turned && e.leaving && e.fade > kTurnClear);
    // (an outline on its way out of the place of `e`, which comes: h2_grow.h)
    auto leavesItsPlace = [&](const ElementOut& e) {
        for (const ElementOut& o : els)
            if (e.grow.has && &o != &e && o.shown && o.grow.has && KeptApart(e, o) && !std::equal(o.grow.now, o.grow.now + 4, o.grow.to) &&
                Overlap(DrawnExtent(o), DrawnExtent(e), 0))
                return true;
        return false;
    };
    for (ElementOut& e : els)
    {
        const FadeRow* f = e.row ? FadeOf(e.row->id) : nullptr;
        const bool here = e.shown && e.ok, came = here && !e.wasHere;
        const size_t at = e.row && e.row->kind == kElWindow ? nth++ : pages_.size();
        const bool kept = at < pages_.size() && std::find(stood.begin(), stood.end(), pages_[at]) != stood.end();
        e.wasHere = here;
        if (!f || (here && e.stand.all)) // (an all-unknown panel comes and goes by its stand-in's own light)
        {
            // (one with an entrance of its own waits dark by the rule below too, from the frame it came until it is clear)
            e.waits = !f && here && !still && (came || e.waits) && leavesItsPlace(e);
            e.leaving = false, e.light = e.waits ? 0.0f : 1.0f, e.fade = f ? 0.0f : 1.0f;
            continue;
        }
        e.waits = false;
        // (asleep: its part not awake in calm - unless the pointer is over its outline, the calm layer's reveal: h2_sense.h)
        // (or the context prompts at rest: what they say has been read, the place stays theirs)
        // (awake: one whose drawer the held modifier opens, whichever panel that is - what it offers stands in it)
        const bool drawer = here && e.drawer > 0 && ((m.pad.on.Has() && m.pad.on.v && m.pad.shown.Has() && m.pad.shown.v) ||
                                                     (m.pad.groupEdit.open.Has() && m.pad.groupEdit.open.v)); // (or the weapon groups are edited in it)
        const bool asleep = (f->wakes && !drawer && !(m.given.wake & f->wakes) && SitPeace(m.given.situation) && !(here && CalmOverOutline(m, e))) ||
                            (f->prompts && m.edges.promptsRest.Has() && m.edges.promptsRest.v);
        if (here)
            e.leaving = false, e.stood[0] = e.x0, e.stood[1] = e.y0, e.stood[2] = e.x1, e.stood[3] = e.y1;
        else if (still || !e.ok || !(e.fade > 0) || e.lineHead) // (the head alone: its line's drawer has it now)
            e.leaving = false, e.fade = 0;
        else
        {
            e.leaving = true;
            // (its place taken: gone at once, never two panels' words over each other - its stood box against the outlines
            // Place keeps apart, a circle's its circle: the arch's box covers the corners beside it, where nothing of it stands)
            Ext was;
            was.x0 = e.stood[0], was.y0 = e.stood[1], was.x1 = e.stood[2], was.y1 = e.stood[3];
            for (const ElementOut& o : els)
                if (&o != &e && o.shown && o.ok && o.row && KeptApart(e, o) && Overlap(DrawnExtent(o), was, 0))
                    e.leaving = false, e.fade = 0;
        }
        if (here && e.bare != e.wasBare) // (another form of it than was last shown: it comes in as a new panel)
            e.fade = 0;
        // (one that comes waits, dark, until an outline on its way out of its place - h2_grow.h - is clear of it: the same rule)
        const bool window = e.row->kind == kElWindow;
        const bool waits = here && !still && !(e.fade > 0) && ((window && e.turnsIn && goes) || leavesItsPlace(e));
        e.turnsIn = e.turnsIn && waits;
        const float to = here && !asleep && !waits ? 1.0f : 0.0f;
        if (arrives && window && here && !kept)
            e.fade = 0;
        else if (still)
            e.fade = to;
        else
            e.fade = to > e.fade ? std::min(to, e.fade + static_cast<float>(dt / f->in)) : std::max(to, e.fade - static_cast<float>(dt / (e.turned ? kTurnOut : f->out)));
        e.leaving = e.leaving && e.fade > 0;
        e.turned = e.turned && e.leaving;
        e.light = FadeLight(e.fade);
        if (e.joins > 0) // (one joined to its panel: a part of it, never brighter; its own coming and going a share of that panel's light)
            if (const ElementOut* p = Find(e.hangsFrom); p && p->shown)
                e.light *= p->light;
    }
    Under(m, dt, still);
    // THE DARKENED SCENE behind the windows keeps one light over a change of pages: that of the one that stands, or of the last as it goes
    // (each at its page's own, the room flashed up between two of them). A pop-up's own dark is its own
    const auto dark = [](const ElementOut& e) { return e.row && e.row->kind == kElWindow && !e.top && e.kept.scrim > 0; };
    const bool stands = std::any_of(els.begin(), els.end(), [&](const ElementOut& e) { return e.shown && e.ok && dark(e); });
    if (still)
        scrim_ = stands && (!arrives || std::any_of(els.begin(), els.end(), [&](const ElementOut& e) { return dark(e) && e.shown && e.light >= 1; })) ? 1.0f : 0.0f;
    else
        scrim_ = stands ? std::min(1.0f, scrim_ + static_cast<float>(dt / kFadeIn)) : std::max(0.0f, scrim_ - static_cast<float>(dt / kTurnOut));
    // (borne by one of them that is DRAWN: the one that stands, or while it waits unseen the last one as it goes - by the waiting one the
    // scene stood bright for the 7 frames until it came)
    const ElementOut* bears = nullptr;
    for (const ElementOut& e : els)
        if (dark(e) && e.Drawn() && (!bears || (e.shown && !bears->shown)))
            bears = &e;
    for (ElementOut& e : els)
        e.scrimLight = !dark(e) ? -1.0f : &e == bears ? scrim_ * scrim_ * (3 - 2 * scrim_) : 0.0f;
}

namespace
{
float LightLeft(const Given& g, const Ext& part, bool counted, float now, double dt, bool still)
{
    const float W = static_cast<float>(g.W), H = static_cast<float>(g.H), all = (part.x1 - part.x0) * (part.y1 - part.y0);
    float to = 1;
    for (const OverWindow& o : g.over)
    {
        Ext x;
        x.x0 = o.x0 * W, x.y0 = o.y0 * H, x.x1 = o.x1 * W, x.y1 = o.y1 * H;
        if (!counted || !(x.x1 > x.x0 && x.y1 > x.y0) || !Overlap(part, x, 0))
            continue;
        // (a mod's window in our frame: its ground is dark, so a part wholly in it - over half its box: what shows of it past the window is a
        // sliver - is not seen at all)
        const float w = std::min(part.x1, x.x1) - std::max(part.x0, x.x0), h = std::min(part.y1, x.y1) - std::max(part.y0, x.y0);
        to = std::min(to, o.solid && all > 0 && w > 0 && h > 0 && w * h > 0.5f * all ? 0.0f : uiease::kUnderAlpha);
    }
    return still || !(dt >= 0 && dt < 1) ? to : uiease::UnderTo(now, to, static_cast<float>(dt));
}
} // namespace
float LightUnder(const Given& g, float x0, float y0, float x1, float y1, float now, double dt, bool still)
{
    Ext x;
    x.x0 = x0, x.y0 = y0, x.x1 = x1, x.y1 = y1;
    return LightLeft(g, x, true, now, dt, still);
}

// WHAT ELSE DIMS A PART: the flight HUD coming and going as a whole (Given::fade, the setting hud_transition's clock) - every element but
// those that stand with the HUD hidden and under the letterbox too (Row::bars: a subtitle runs on from a cutscene into flight) - and
// another program's window over it (Given::over: FLUF's), eased as the docked overlay's parts are (uiease::Under). Both in its light, so
// what holds for a panel fading holds for it (its slots, its runs, no wash-out guard). A part is covered where a window meets its outline
// (the arch its circle); of the marks at screen points (Home::Screen) the target's bracket alone, by LightUnder. Whose a
// press is goes by its point and by whether the window there takes it, not by what is dimmed (TakenAt)
void Frame::Under(const Model& m, double dt, bool still)
{
    over_ = m.given.over;
    for (ElementOut& e : els)
    {
        const bool counted = e.row && e.row->home != Home::Screen && e.shown && e.ok;
        if (!e.leaving) // (one that leaves goes at what it had)
            e.over1 = LightLeft(m.given, counted ? DrawnExtent(e) : Ext(), counted, e.over1, dt, still);
        e.share = e.over1 * (e.row && !e.row->bars ? m.given.fade : 1.0f);
        e.light *= e.share;
    }
}

// the box an element's light goes over (LifeBox::part): its own as it is drawn now - a panel that opens or shuts its drawer, OW 2550 -
// and what hangs from it (ElementOut::joins) in that same light, as a part of it
LifeBox Frame::LifeOf(const ElementOut& e) const
{
    auto painted = [](const ElementOut& o, float (&b)[4]) {
        b[0] = o.leaving ? o.stood[0] : o.x0, b[1] = o.leaving ? o.stood[1] : o.y0, b[2] = o.leaving ? o.stood[2] : o.x1, b[3] = (o.leaving ? o.stood[3] : o.y1) + (o.row->described ? 0 : o.down); // (a window's box is the whole screen)
    };
    const ElementOut* panel = &e;
    if (e.joins > 0 && e.hangsFrom)
        if (const ElementOut* p = Find(e.hangsFrom); p && p->shown)
            panel = p;
    float b[4], own[4];
    painted(*panel, b), painted(e, own);
    for (int k = 0; k < 4 && panel->grow.has && panel->row->home != Home::Screen; ++k)
        b[k] += panel->grow.now[k] - panel->grow.to[k];
    LifeBox box{b[0], b[1], b[2], b[3], panel->u, panel->row->sheet, panel->row->even};
    box.part = !std::equal(own, own + 4, b);
    std::copy(own, own + 4, box.own);
    return box;
}

void Frame::Life()
{
    for (ElementOut& e : els)
    {
        auto lit = [](const Lists& l) { return !l.v[kLLight].empty() || !l.v[kLCells].empty(); };
        bool any = lit(e.kept) || lit(e.words) || lit(e.beat);
        for (size_t s = 0; s < e.slotsUsed && !any; ++s)
            any = lit(e.slots[s].v);
        const int id = e.row->sheet, fringe = id + kLightFringe;
        LifeBox box = LifeOf(e);
        box.flash = e.row->kind == kElWeapons ? lifeNow_.weaponFlash : 0.0f;
        box.whole = e.row->kind == kElMiddle;
        box.wheel = e.row->kind == kElGoals ? 4.0f : 0.0f; // (its element is the whole screen, its panel about a fifth of it)
        bool fringed = false;
        for (const Lists* l : {&e.kept, &e.words, &e.beat})
            for (const LitSpan& s : l->lit)
                fringed = fringed || s.sheet == fringe;
        if (!e.Drawn() || !any || (WriteLife(light_, id, box, lifeNow_) && (!fringed || WriteFringe(light_, fringe, box, lifeNow_))))
            continue;
        e.ok = false, e.why = "the light map has no room for its sheet", e.keyKept = e.keyLive = e.keyWords = 0;
    }
    cost.lightBytes = light_.Bytes();
}

// each element's pass (DrawPass): the pop-ups over everything; with none standing, the navigation line and the waypoints' and
// target's marks under the HUD while they meet a panel (OW 1019: the panels the last things drawn); who speaks over the panels it lies on
void Frame::Passes()
{
    const bool pops = std::any_of(els.begin(), els.end(), [](const ElementOut& e) { return e.Drawn() && e.top; });
    for (ElementOut& e : els)
    {
        e.pass = kPassHud;
        if (!e.row || !e.Drawn())
            continue;
        if (e.top)
            e.pass = kPassTop;
        else if (!pops && (e.row->kind == kElNavLine || e.row->kind == kElTravel) && MeetsPanel(e))
            e.pass = kPassUnder;
        else if (e.row->overDrawers && std::any_of(els.begin(), els.end(), [&](const ElementOut& o) {
                     return &o != &e && o.row && o.row->home != Home::Screen && o.row->z == e.row->z && !o.top && o.Drawn() && !(e.joins > 0 && o.row->id == e.hangsFrom) &&
                            Overlap(DrawnExtent(e), DrawnExtent(o), 0);
                 }))
            e.pass = kPassAtop;
        else if (e.row->overDrawers && std::any_of(els.begin(), els.end(), [](const ElementOut& o) { return o.row && o.row->kind == kElWindow && !o.top && o.Drawn(); }))
            e.pass = kPassAtop; // (over a page, whose panels and dark lie under it)
    }
    for (const ElementOut& e : els) // (its outline and its glass are its panel's: that one with it, wherever that stands in the order)
        if (e.pass == kPassAtop && e.joins > 0)
            for (ElementOut& o : els)
                if (o.row && o.row->id == e.hangsFrom && o.pass != kPassTop)
                    o.pass = kPassAtop;
    // (a mark apart lies on no panel: the target's block stays over the crosshair's rows while a diamond of its element lies under one)
    for (ElementOut& e : els)
        for (size_t s = 0; s < e.slotsUsed; ++s)
            e.slots[s].pass = !e.slots[s].apart || e.pass == kPassTop ? e.pass : e.slots[s].atop ? kPassAtop : kPassHud;
}

// whether the line, or a mark's cells, inks or words (its live slots', the glow apart), lie on a panel's box or the arch
bool Frame::MeetsPanel(const ElementOut& mark) const
{
    auto on = [&](const V* q) { // (a triangle and a box: apart where one's side has the other whole beyond it)
        for (const ElementOut& e : els)
        {
            if (!e.row || e.row->home == Home::Screen || !e.Drawn())
                continue;
            if (std::max({q[0].x, q[1].x, q[2].x}) <= e.x0 || std::min({q[0].x, q[1].x, q[2].x}) >= e.x1 || std::max({q[0].y, q[1].y, q[2].y}) <= e.y0 ||
                std::min({q[0].y, q[1].y, q[2].y}) >= e.y1)
                continue;
            if (e.circle && hypotf(q[0].x - e.cx, q[0].y - e.cy) > e.r && hypotf(q[1].x - e.cx, q[1].y - e.cy) > e.r && hypotf(q[2].x - e.cx, q[2].y - e.cy) > e.r)
                continue;
            bool apart = false;
            for (int i = 0; i < 3 && !apart; ++i)
            {
                const V &a = q[i], &b = q[(i + 1) % 3], &c = q[(i + 2) % 3];
                auto side = [&](float x, float y) { return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x); };
                const float in = side(c.x, c.y) < 0 ? -1.0f : 1.0f;
                apart = in * side(e.x0, e.y0) <= 0 && in * side(e.x1, e.y0) <= 0 && in * side(e.x1, e.y1) <= 0 && in * side(e.x0, e.y1) <= 0;
            }
            if (!apart)
                return true;
        }
        return false;
    };
    if (mark.onPanel)
        return true;
    for (size_t s = 0; s < mark.slotsUsed; ++s)
        for (const int L : {kLDim, kLCells, kLInk, kLWords})
        {
            if (mark.slots[s].apart)
                continue;
            if ((L == kLDim) != (mark.row->kind == kElNavLine)) // (the line's bed is its whole width; a word's dark is wider than it)
                continue;
            const std::vector<V>& v = mark.slots[s].Shown().v[L];
            for (size_t i = 0; i + 3 <= v.size(); i += 3)
                if (on(&v[i]))
                    return true;
        }
    return false;
}

void Frame::Plan(const FrameIn& in)
{
    plan.clear();
    cost.sent = cost.blockBytes = cost.kept = cost.coats = cost.subsMade = cost.subsMoved = 0;
    cost.area = 0;
    for (ElementOut& e : els)
        e.area = 0;
    for (ElementOut& e : els)
    {
        e.owed = e.owed || e.fresh, e.owedWords = e.owedWords || e.freshWords; // (made while nothing of it was drawn: sent when it is)
        if (!e.Drawn())
            continue;
        for (size_t i = 0; i < e.slotsUsed; ++i)
            e.slots[i].fade = e.light * (e.grow.crossWords < 1 ? e.grow.lit[5] : 1.0f), e.slots[i].Settle(); // (its figures come with its words)
        const size_t own = e.kept.Count() + e.host.size() + e.beat.Count(), said = e.words.Count();
        cost.kept += own + said;
        if (e.owed)
            cost.sent += own, cost.blockBytes += own * sizeof(V);
        if (e.owedWords)
            cost.sent += said, cost.blockBytes += said * sizeof(V);
        e.owed = e.owedWords = false;
        for (const Sub& s : e.subs)
            if (s.used)
            {
                const size_t n = s.v.Count();
                cost.kept += n, cost.subsMade += s.made, cost.subsMoved += s.moved && !s.made;
                if (s.moved)
                    cost.sent += n, cost.blockBytes += n * sizeof(V);
            }
        for (size_t i = 0; i < e.slotsUsed; ++i)
        {
            cost.kept += e.slots[i].v.Count();
            cost.sent += e.slots[i].Sent();
        }
    }
    for (const ElementOut& e : els) // (the stand-ins' lists: sent when made, never for their light)
    {
        const size_t a = e.stand.lists.Count(), b = e.stand.sweep.Count();
        cost.kept += a + b;
        cost.sent += (e.stand.fresh ? a : 0) + (e.stand.sweepFresh ? b : 0);
        cost.blockBytes += (e.stand.fresh ? a : 0) * sizeof(V);
    }
    Passes();
    // (a light layer's further coats, LightMap::Coats: the same runs again, only of the elements whose sheet is that hot)
    for (int L = 0; L < kLayers; ++L)
    for (int coat = 0; coat < (LightLayer(L) ? LightMap::kCoats : 1); ++coat)
    {
        size_t base = 0;
        Draw cur;
        cur.coat = coat;
        bool open = false;
        // (a list is hot where a kind of light it wears in this layer is. What stands between two hot elements is drawn with
        // them: its sheet is empty in this coat and adds nothing, and left out it would cut the run, a draw more each)
        auto hotList = [&](const Lists& l) {
            bool is = !coat || (!l.v[L].empty() && l.sheet >= 0 && light_.Coats(l.sheet, kLightOwn) > coat);
            for (size_t q = 0; q < l.lit.size() && !is; ++q)
                is = l.lit[q].layer == L && light_.Coats(l.lit[q].sheet, l.lit[q].kind) > coat;
            return is;
        };
        auto hotElement = [&](const ElementOut& e) { return e.Drawn() && (hotList(e.kept) || hotList(e.words) || hotList(e.beat)); };
        size_t from = 0, to = els.size();
        while (coat && from < to && !hotElement(els[from]))
            ++from;
        while (coat && to > from && !hotElement(els[to - 1]))
            --to;
        auto hot = [&](size_t i) { return i >= from && i < to; };
        auto add = [&](size_t first, size_t count, int el, const std::vector<V>& v, size_t local, float light = 1) {
            if (!count || !(light > 0)) // (a light of 0: nothing to draw)
                return;
            if (in.area)
            {
                const double a = Area(v, local, count);
                cost.area += a, els[static_cast<size_t>(el)].area += a / (static_cast<double>(W_) * H_);
            }
            const int pass = els[static_cast<size_t>(el)].pass;
            // (only an equal light merges: a fading panel, a stand-in's light or the warnings' beat cuts the run round it in
            // every layer and coat it is drawn in: Fade says what that costs)
            if (open && cur.first + cur.count == first && cur.light == light && cur.pass == pass)
                cur.count += count;
            else
            {
                if (open)
                    plan.push_back(cur);
                cur.layer = L, cur.element = el, cur.first = first, cur.count = count, cur.light = light, cur.pass = pass;
                open = true;
            }
        };
        // (every element's kept and words lists in this layer)
        for (size_t i = 0; i < els.size(); ++i)
        {
            const ElementOut& e = els[i];
            if (!e.Drawn())
                continue;
            const std::vector<V>& v = e.kept.v[L];
            const float k = !hot(i) ? 0 : e.stand.all ? e.stand.light * e.share : e.light; // (an all-unknown panel standing for its stand-in's life: in its light)
            // its words block where its kind painted it (ElementPieces): a kept vertex's place in the buffer moves past it
            const std::vector<V>& w = e.words.v[L];
            Piece pc[3];
            ElementPieces(e, static_cast<int>(L), pc);
            const size_t at = pc[0].n;
            bool said = false;
            auto kb = [&](size_t q) { return base + q + (q >= at ? w.size() : 0); };
            auto plain = [&](size_t from, size_t to) { // (the kept list's [from, to) drawn whole; its words at `at` inside it)
                if (!said && at >= from && at <= to)
                {
                    add(kb(from), at - from, static_cast<int>(i), v, from, k);
                    add(base + at, w.size(), static_cast<int>(i), w, 0, k);
                    add(kb(at), to - at, static_cast<int>(i), v, at, k);
                    said = true;
                }
                else
                    add(kb(from), to - from, static_cast<int>(i), v, from, k);
            };
            size_t pos = 0;
            if (L == kLDim && e.scrimLight >= 0 && e.scrimLight != e.light && e.kept.scrim <= std::min(at, v.size())) // (the darkened scene: the frame's one light, Fade)
                pos = e.kept.scrim, add(base, pos, static_cast<int>(i), v, 0, hot(i) ? e.scrimLight : 0);
            for (const Span& r : e.regions)
            {
                if (r.layer != L)
                    continue;
                plain(pos, r.first);
                for (const Span& s : e.spans)
                    if (s.layer == L && s.first >= r.first && s.first + s.count <= r.first + r.count)
                        add(kb(s.first), s.count, static_cast<int>(i), v, s.first, k);
                pos = r.first + r.count;
            }
            plain(pos, v.size());
            if (!said) // (its words painted inside a meter's cells: never so; drawn where they stand in the buffer, after)
                add(base + at, w.size(), static_cast<int>(i), w, 0, k);
            base += v.size() + w.size();
            for (const Sub& s : e.subs) // (its kept sub-blocks, after its own lists: one run with them in a further coat too - of no
                if (s.used)             // sheet, they add nothing there, and left out they would cut the run: two draws more)
                    add(base, s.v.v[L].size(), static_cast<int>(i), s.v.v[L], 0, k), base += s.v.v[L].size();
        }
        // the stand-ins' lists after every element's (Buffers' order): each in its light, then C's moving bars (no sheet: one coat)
        for (size_t i = 0; i < els.size(); ++i)
        {
            const std::vector<V>& v = els[i].stand.lists.v[L];
            add(base, v.size(), static_cast<int>(i), v, 0, coat ? 0 : els[i].stand.light * els[i].share);
            base += v.size();
        }
        for (size_t i = 0; i < els.size(); ++i)
        {
            const std::vector<V>& v = els[i].stand.sweep.v[L];
            add(base, v.size(), static_cast<int>(i), v, 0, coat ? 0.0f : els[i].share);
            base += v.size();
        }
        for (size_t i = 0; i < els.size(); ++i) // (the new warnings' beat, ElementOut::beat: at the shared beat's light)
        {
            const ElementOut& e = els[i];
            if (!e.Drawn())
                continue;
            const std::vector<V>& v = e.beat.v[L];
            add(base, v.size(), static_cast<int>(i), v, 0, !hot(i) ? 0 : beatLight_ * (e.stand.all ? e.stand.light * e.share : e.light));
            base += v.size();
        }
        if (open)
            plan.push_back(cur);
        // the live slots, one draw (a further coat: whole when a sheet one of them wears is that hot); cut where one of another
        // pass with something in this layer follows (Slot::pass)
        size_t liveAt = 0, live = 0, fromEl = 0, fromSlot = 0;
        int livePass = kPassHud;
        bool liveHot = !coat;
        auto cut = [&](size_t toEl, size_t toSlot) { // (the slots from the last cut up to that one)
            if (live && liveHot)
            {
                Draw d;
                d.layer = L, d.element = -1, d.first = liveAt, d.count = live, d.coat = coat, d.pass = livePass;
                plan.push_back(d);
                for (size_t i = fromEl; i < els.size() && i <= toEl && in.area; ++i)
                    for (size_t s = i == fromEl ? fromSlot : 0; els[i].Drawn() && s < (i == toEl ? toSlot : els[i].slotsUsed); ++s)
                    {
                        const std::vector<V>& v = els[i].slots[s].Shown().v[L];
                        const double a = Area(v, 0, v.size());
                        cost.area += a, els[i].area += a / (static_cast<double>(W_) * H_);
                    }
            }
            liveAt += live, live = 0, liveHot = !coat, fromEl = toEl, fromSlot = toSlot;
        };
        for (size_t i = 0; i < els.size(); ++i)
            for (size_t s = 0; els[i].Drawn() && s < els[i].slotsUsed; ++s)
            {
                const Lists& l = els[i].slots[s].Shown();
                if (l.v[L].empty())
                    continue;
                if (els[i].slots[s].pass != livePass)
                    cut(i, s), livePass = els[i].slots[s].pass;
                live += l.v[L].size();
                liveHot = liveHot || hotList(l);
            }
        cut(els.size(), 0);
        if (coat)
            continue;
        // a host texture's quads: one draw each, never merged (another texture), after the layer it belongs to
        for (size_t i = 0; i < els.size(); ++i)
        {
            ElementOut& e = els[i];
            const size_t gone = e.Drawn() && L == kLInk ? std::min(e.hostGone, e.host.size()) : 0, n = std::min(e.hostDrawn, e.host.size() - gone) / 3 * 3;
            if (gone) // (the head before this one, under it as it goes)
            {
                Draw d;
                d.layer = L, d.element = static_cast<int>(i), d.first = e.host.size() - gone, d.count = gone, d.tex = e.grow.face.tex, d.light = e.light, d.pass = e.pass;
                plan.push_back(d);
            }
            if (!e.HostDrawn() || e.hostLayer != L || !n) // (in its panel's light: one that waits dark, Fade, is not seen)
                continue;
            if (in.area)
            {
                const double a = Area(e.host, 0, n);
                cost.area += a, e.area += a / (static_cast<double>(W_) * H_);
            }
            Draw d;
            d.layer = L, d.element = static_cast<int>(i), d.first = 0, d.count = n, d.tex = e.hostTex, d.light = e.light, d.pass = e.pass;
            plan.push_back(d);
        }
    }
    // (the passes one after the other, each one's layers in their order: DrawPass)
    std::stable_sort(plan.begin(), plan.end(), [](const Draw& a, const Draw& b) { return a.pass < b.pass; });
    for (const Draw& d : plan)
        cost.coats += d.coat > 0;
    // THE FRAME'S OWN ALPHA (Given::opacity, the setting hud_opacity): here alone, over every draw at once, so equal lights merged above
    // stay merged and nothing is painted or sent again. The wash-out pass (below) is not scaled: it is the ground the words are read on
    if (opacity_ < 1)
        for (Draw& d : plan)
            d.light *= opacity_;
    WashPass();
    cost.draws = plan.size();
    cost.area /= static_cast<double>(W_) * H_;
}

// The wash-out pass (h2_wash.h Wash): its own list, put first in the
// plan as one draw, on the scene itself (over a black scene each method leaves black, whatever the dim adds). Nothing is
// painted again: the list holds vertices the layers hold.
void Frame::WashPass()
{
    if (WashDrawn(look_.wash) == kWashOff)
        wash_.clear(), washSeg_.clear(), washId_.clear();
    else
    {
        // The list: every element's dim vertices and, with the outline, the triangles of its words' strokes that no body
        // of its own covers (a word inside a panel is under the panel's pass already). The kept blocks' part first (made
        // again only with its element's block), the live slots' part after it (a slot's when the slot is made): an
        // unchanged frame writes nothing, a changed number writes the live part.
        const uint32_t ref = static_cast<uint32_t>(look_.wash.ref * 255.0f + 0.5f);
        const float wu = atlas.WhiteU(), wv = atlas.WhiteV();
        const bool outline = look_.wash.outline != 0;
        std::vector<V>& cover = washCover_;
        auto covers = [&](const Lists& l) { // a body: a plain fill the alpha test passes whole
            const std::vector<V>& dim = l.v[kLDim];
            for (size_t i = l.scrim; i + 3 <= dim.size(); i += 3)
            {
                bool body = true;
                for (size_t k = i; k < i + 3; ++k)
                    body = body && (dim[k].col >> 24) >= ref && fabsf(dim[k].u - wu) < 1e-6f && fabsf(dim[k].v - wv) < 1e-6f;
                if (body)
                    cover.insert(cover.end(), dim.begin() + static_cast<ptrdiff_t>(i), dim.begin() + static_cast<ptrdiff_t>(i) + 3);
            }
        };
        auto inside = [&](const V& p) {
            for (size_t i = 0; i + 3 <= cover.size(); i += 3)
            {
                const V &a = cover[i], &b = cover[i + 1], &c = cover[i + 2];
                const float d0 = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x), d1 = (c.x - b.x) * (p.y - b.y) - (c.y - b.y) * (p.x - b.x),
                            d2 = (a.x - c.x) * (p.y - c.y) - (a.y - c.y) * (p.x - c.x);
                if ((d0 >= 0 && d1 >= 0 && d2 >= 0) || (d0 <= 0 && d1 <= 0 && d2 <= 0))
                    return true;
            }
            return false;
        };
        // (a list's dim, then its strokes outside the bodies; an element's in its pieces' order: ElementPieces)
        auto take = [&](const Piece* dim, const Piece* stroke, int n, std::vector<V>& into) {
            into.clear();
            for (int k = 0; k < n; ++k)
                into.insert(into.end(), dim[k].v, dim[k].v + dim[k].n);
            for (int k = 0; k < n && outline; ++k)
                for (size_t i = 0; i + 3 <= stroke[k].n; i += 3)
                {
                    const V* t = stroke[k].v + i;
                    if (!(inside(t[0]) && inside(t[1]) && inside(t[2])))
                        into.insert(into.end(), t, t + 3);
                }
        };
        washNew_.clear(), washLive_.clear(), washSegNew_.clear(), washSegLive_.clear(), washIdNew_.clear(), washIdLive_.clear();
        for (ElementOut& e : els)
        {
            if (!e.Guarded()) // (a panel coming, going or standing for its stand-in's life: no guard, it fades)
                continue;
            // (its part: the kept block's, then the words block's, made again with either)
            const uint64_t key = Hash().I(static_cast<int64_t>(e.keyKept)).I(static_cast<int64_t>(e.keyWords)).h;
            bool again = e.fresh || e.freshWords || e.washKey != key || !e.keyKept;
            // (a body of its own moved: its strokes may lie on other bodies now, so all of it again; an element with no stroke
            // has nothing a body covers)
            bool strokes = !e.kept.v[kLStroke].empty() || !e.words.v[kLStroke].empty();
            for (size_t i = 0; i < e.slotsUsed && !strokes; ++i)
                strokes = !e.slots[i].v.v[kLStroke].empty();
            for (size_t i = 0; i < e.slotsUsed && strokes && !again; ++i)
                again = (e.slots[i].made || e.slots[i].moved) && !e.slots[i].v.v[kLDim].empty();
            bool have = false;
            auto bodies = [&] {
                if (have)
                    return;
                cover.clear(), covers(e.kept), covers(e.words);
                for (size_t i = 0; i < e.slotsUsed; ++i)
                    covers(e.slots[i].Stood());
                have = true;
            };
            if (again)
            {
                Piece dim[3], stroke[3];
                ElementPieces(e, kLDim, dim), ElementPieces(e, kLStroke, stroke);
                const size_t scrim = std::min(e.kept.scrim, dim[0].n);
                dim[0].v += scrim, dim[0].n -= scrim;
                bodies(), take(dim, stroke, 3, e.wash), e.washKey = key, ++e.washMade;
            }
            washNew_.insert(washNew_.end(), e.wash.begin(), e.wash.end());
            const uint64_t id = static_cast<uint64_t>(&e - els.data()) << 32;
            washSegNew_.push_back(e.wash.size()), washIdNew_.push_back(id);
            for (size_t i = 0; i < e.slotsUsed; ++i)
            {
                Slot& s = e.slots[i];
                if (again || s.made || s.moved)
                {
                    const Lists& v = s.Stood();
                    const Piece dim{v.v[kLDim].data(), v.v[kLDim].size()}, stroke{v.v[kLStroke].data(), v.v[kLStroke].size()};
                    bodies(), take(&dim, &stroke, 1, s.wash);
                }
                washLive_.insert(washLive_.end(), s.wash.begin(), s.wash.end());
                washSegLive_.push_back(s.wash.size()), washIdLive_.push_back(1ull << 63 | id | i);
            }
        }
        // The list: the kept parts, then the live parts (a part: an element's kept part or a slot's). Sent, as the layers count
        // it (Plan above: a kept block made, a slot made; a part that only moved because one before it changed size is not
        // counted, as a layer's slot is not; render_blocks.h sends a layer's live list whole by one DrawPrimitiveUP): each part
        // whose vertices differ from the same part's last frame. An unchanged frame sends nothing; a moving number its own part.
        // (the same part: its element's and slot's, washId_ - by its place in the list, a panel that went made every part after it another)
        washNew_.insert(washNew_.end(), washLive_.begin(), washLive_.end());
        washSegNew_.insert(washSegNew_.end(), washSegLive_.begin(), washSegLive_.end());
        washIdNew_.insert(washIdNew_.end(), washIdLive_.begin(), washIdLive_.end());
        bool changed = washSegNew_.size() != washSeg_.size();
        for (size_t i = 0, at = 0, k = 0, was = 0; i < washSegNew_.size(); ++i)
        {
            const size_t n = washSegNew_[i];
            for (; k < washId_.size() && washId_[k] < washIdNew_[i]; ++k)
                was += washSeg_[k];
            const bool same = k < washId_.size() && washId_[k] == washIdNew_[i] && washSeg_[k] == n && was + n <= wash_.size() &&
                              (!n || !memcmp(wash_.data() + was, washNew_.data() + at, n * sizeof(V)));
            if (!same)
                cost.sent += n, changed = true;
            at += n;
        }
        if (changed) // (copied into the list's own room: no allocation once it has grown)
            wash_.assign(washNew_.begin(), washNew_.end()), washSeg_.assign(washSegNew_.begin(), washSegNew_.end()),
                washId_.assign(washIdNew_.begin(), washIdNew_.end());
        cost.kept += wash_.size();
        if (!wash_.empty())
        {
            Draw d;
            d.layer = kLDim, d.element = -1, d.first = 0, d.count = wash_.size(), d.wash = true, d.pass = kPassUnder;
            // (kPassAtop: its elements' parts of the list once more, before their layers - the parts stand in washSeg_'s order: the
            // elements' kept ones, then their slots'. Only over a copy: the fallback darkens what is there)
            std::vector<Draw> again;
            if (WashDrawn(look_.wash) == kWashNavy)
            {
                size_t at = 0, k = 0;
                auto part = [&](int pass, size_t n) {
                    if (pass == kPassAtop && n && !again.empty() && again.back().first + again.back().count == at)
                        again.back().count += n;
                    else if (pass == kPassAtop && n)
                        again.push_back(d), again.back().first = at, again.back().count = n, again.back().pass = kPassAtop;
                    at += n;
                };
                for (const ElementOut& e : els)
                    if (e.Guarded())
                        part(e.pass, washSeg_[k++]);
                for (const ElementOut& e : els)
                    for (size_t i = 0; i < e.slotsUsed && e.Guarded(); ++i)
                        part(e.slots[i].pass, washSeg_[k++]);
            }
            plan.insert(std::find_if(plan.begin(), plan.end(), [](const Draw& q) { return q.pass >= kPassAtop; }), again.begin(), again.end());
            plan.insert(plan.begin(), d);
        }
    }
}

void Frame::Buffers(int layer, std::vector<Piece>& kept, std::vector<Piece>& live) const
{
    kept.clear(), live.clear();
    auto whole = [&](const ElementOut& e, const Lists& l) { return Piece{l.v[layer].data(), l.v[layer].size(), &l, 0, static_cast<int>(&e - els.data())}; };
    for (const ElementOut& e : els)
    {
        if (!e.Drawn())
            continue;
        Piece pc[3];
        ElementPieces(e, layer, pc);
        for (Piece& p : pc)
            p.element = static_cast<int>(&e - els.data()), kept.push_back(p);
        for (const Sub& s : e.subs) // (its kept sub-blocks, after its own lists: Plan's order)
            if (s.used)
                kept.push_back(whole(e, s.v));
        for (size_t i = 0; i < e.slotsUsed; ++i)
            live.push_back(whole(e, e.slots[i].Shown()));
    }
    for (const ElementOut& e : els) // (the stand-ins' lists, then their moving bars: Plan's order)
        kept.push_back(whole(e, e.stand.lists));
    for (const ElementOut& e : els)
        kept.push_back(whole(e, e.stand.sweep));
    for (const ElementOut& e : els) // (the beat's lists: Plan's order)
        if (e.Drawn())
            kept.push_back(whole(e, e.beat));
}

bool Frame::Press(float x, float y, Action& out)
{
    if (TakenAt(x, y))
        return false;
    const ElementOut* best = nullptr;
    const HitBox* hit = nullptr;
    for (const ElementOut& e : els)
    {
        if (!e.shown || !e.Drawn())
            continue;
        for (const HitBox& h : e.hits)
            if (x >= h.x0 && x < h.x1 && y >= h.y0 && y < h.y1 && (!best || e.row->z >= best->row->z))
                best = &e, hit = &h;
    }
    if (!hit)
        return false;
    out = Action();
    out.kind = hit->kind, out.subject = hit->subject, out.seq = ++seq_, out.from = best->row->id;
    return true;
}

std::string Frame::Report() const
{
    std::string s;
    char buf[256];
    if (!lookSaid_.empty())
        s += "look: " + lookSaid_ + "\n";
    {
        // (what the player's options and another program's windows took of it: nothing said where nothing is taken)
        std::string dim;
        size_t taken = 0;
        for (const ElementOut& e : els)
        {
            if (e.share < 1 && e.shown && e.ok && e.row)
                snprintf(buf, sizeof buf, " %s %.2f", e.row->id, e.share), dim += buf;
            for (const HitBox& h : e.hits)
                taken += e.shown && e.ok && Taken(h);
        }
        if (opacity_ < 1 || !dim.empty() || taken)
            snprintf(buf, sizeof buf, "dimmed: the frame's opacity %.2f; of their own light:", opacity_), s += buf,
                s += (dim.empty() ? std::string(" none") : dim) + "; boxes whose middle a window takes " + std::to_string(taken) + "\n";
    }
    if (text_.em > 0) // (the flight table's contender: h2_elements.h FlightTextAt)
    {
        const Gaps g = GapsAt(u_, text_.leastK, text_.s);
        snprintf(buf, sizeof buf, "text: %s body em %.0f px (%.2f %% of H), floor %.1f px, u %.4f, kept u %.4f; gaps inset %.0f row %.0f between %.0f px, C %.1f\n",
                 text_.name, text_.em, 100 * text_.em / std::max(H_, 1.0f), text_.floorPx, u_, uK_, g.inset, g.row, g.between, g.C);
        s += buf;
        snprintf(buf, sizeof buf, "gaps: caption %.0f icon-word %.0f meter %.0f px\n", g.caption, g.iconWord, g.meter), s += buf;
    }
    {
        const std::vector<std::string> fb = atlas.Fallbacks();
        if (!fb.empty())
        {
            s += "type: these voices' faces could not be made, the base face's Body drew them:";
            for (const std::string& f : fb)
                s += " " + f;
            s += "\n";
        }
    }
    for (const ElementOut& e : els)
    {
        if (!e.row)
            continue;
        snprintf(buf, sizeof buf, "%-8s %s", e.row->id, e.shown ? (e.ok ? "shown" : "FAILED") : "not shown");
        s += buf;
        if (e.shown)
        {
            snprintf(buf, sizeof buf, "  box %.0f,%.0f-%.0f,%.0f  kept %zu  slots %zu  area %.3f", e.x0, e.y0, e.x1, e.y1, e.kept.Count() + e.words.Count() + e.host.size(), e.slotsUsed,
                     e.area);
            s += buf;
            if (e.circle) // (its outline for placing: the place keeps kExtentGap from it)
            {
                snprintf(buf, sizeof buf, "  outline r %.0f c %.1f,%.1f", e.r, e.cx, e.cy);
                s += buf;
            }
            if (e.wFrom > 0) // (the width its row's w gave it: an editor's side drag, Size::wFrom)
            {
                snprintf(buf, sizeof buf, "  w %.2f px", e.wFrom);
                s += buf;
            }
        }
        if (!e.gave.empty())
            s += "  (" + e.gave + ")";
        if (!e.ok)
            s += "  why: " + e.why;
        s += "\n";
        if (!e.unknown.empty())
        {
            s += "    unknown, drawn as the row's form:";
            for (const std::string& f : e.unknown)
                s += " " + f;
            s += "\n";
        }
        for (const std::string& f : e.drew)
            s += "    drew: " + f + "\n";
        if (const int cuts = e.cutsKept + e.cutsWords; e.shown && cuts > 0)
            s += "    words cut to their room: " + std::to_string(cuts) + "\n";
        if (!e.pending.empty())
        {
            s += "    pending:";
            for (const std::string& f : e.pending)
                s += " " + f;
            s += "\n";
        }
        const StandLifeState& st = e.stand;
        if ((st.live && st.lists.Count() + st.sweep.Count()) || !st.said.empty()) // (a life with nothing to stand in for: not said)
        {
            snprintf(buf, sizeof buf, "    data-unknown stand-in (%s): %.2f s of %.2f, light %.2f, %d parts drawn, %zu vertices kept%s%s", StandStyleName(st.style), st.at,
                     st.life, st.light, st.parts, st.lists.Count() + st.sweep.Count(), st.sweep.Count() ? " (with the sweep)" : "",
                     st.all ? "; the all-unknown panel shown (room bump)" : "");
            s += buf;
            if (st.strip)
            {
                snprintf(buf, sizeof buf, "; the all-unknown panel as a strip (room fixed) at %.0f,%.0f-%.0f,%.0f", st.sx0, st.sy0, st.sx1, st.sy1);
                s += buf;
            }
            if (!st.word.empty())
                s += "; word \"" + st.word + "\"";
            if (!st.said.empty())
                s += "; " + st.said;
            s += "\n";
        }
    }
    snprintf(buf, sizeof buf,
             "cost: sent %zu vertices, block bytes %zu, list growth %zu bytes, glyph lookups %zu, draws %zu (%zu further coats of light), kept %zu vertices, area %.3f "
             "screens, light texels %zu bytes%s%s%s%s%s\n",
             cost.sent, cost.blockBytes, cost.grows, cost.lookups, cost.draws, cost.coats, cost.kept, cost.area, cost.lightBytes, cost.atlasGrew ? " (atlas grew: painted again)" : "",
             cost.profilesEmptied ? " (line profiles full: emptied, painted again)" : "", cost.profilesOver ? " (STILL FULL)" : "",
             cost.atlasCleared ? " (atlas full: emptied, painted again)" : "", cost.atlasOver ? " (THE ATLAS STILL FULL)" : "");
    s += buf;
    // (how full the atlas is: a light with a profile of its own every frame fills it - the glows' reach did)
    snprintf(buf, sizeof buf, "atlas: profiles %zu of %zu, texel rows %d of %d; light map rows %d of %d\n", atlas.Profiles(), static_cast<size_t>(Atlas::kProfilesMost), atlas.Filled(),
             atlas.Height(), light_.RowsUsed(), LightMap::kH);
    s += buf;
    if (const std::string out = PicsOut(); !out.empty())
        s += out + "\n";
    if (cost.draws > CostBar::draws || cost.kept > CostBar::kept)
    {
        snprintf(buf, sizeof buf, "OVER THE BAR (h2_frame.h CostBar): draws %zu of %zu, kept %zu of %zu vertices\n", cost.draws, CostBar::draws, cost.kept, CostBar::kept);
        s += buf;
    }
    return s;
}

std::string Frame::PicsOut() const
{
    const std::vector<int>& out = atlas.NoRoom();
    if (out.empty())
        return std::string();
    std::string s = "NO ROOM in the atlas for " + std::to_string(out.size()) + " pictures, their places empty:";
    for (const int id : out)
        s += " " + std::to_string(id);
    return s;
}

std::string Frame::Made() const
{
    std::string s;
    for (const ElementOut& e : els)
    {
        if (!e.row || !e.shown || !e.ok)
            continue;
        const std::string id = e.row->id;
        if (e.fresh || e.freshWords)
            s += (s.empty() ? "" : ",") + id + (e.fresh ? "" : ".words");
        size_t n = 0;
        for (size_t i = 0; i < e.slotsUsed; ++i)
            n += e.slots[i].Sent();
        if (n)
            s += (s.empty() ? "" : ",") + id + "~" + std::to_string(n);
    }
    return s.empty() ? "-" : s;
}

Outcome Perform(Model& m, const Action& a)
{
    Outcome o;
    if (a.kind == ActionKind::Maneuver) // (the bench's game: it takes what it says is possible)
        return PerformManeuver(m, a, [](void* ctx, int op) {
            std::vector<Maneuver>& all = static_cast<Model*>(ctx)->edges.maneuvers;
            for (const Maneuver& n : all)
                if (n.op.Has() && n.op.v == op && n.possible.Has() && !n.possible.v)
                    return false;
            for (Maneuver& n : all)
                n.on.Set(n.op.Has() && n.op.v == op);
            return true;
        }, &m);
    if (a.kind == ActionKind::Filter) // (the bench's game: the tab it says is lit; its rows are the model file's)
        return PerformFilter(a, [](void* ctx, int k) { return static_cast<Model*>(ctx)->filter.Set(k), true; }, &m);
    if (a.kind != ActionKind::Target)
    {
        o.why = "not an action the bench performs";
        return o;
    }
    Contact cue;
    const Contact* c = ListRowOf(m, a.subject, cue);
    if (!c)
        return o.why = "stale: no contact " + std::to_string(a.subject), o;
    // the bench adapter knows what the row says: the rest of the target unknown (the game's adapter reads it)
    m.target = Target();
    m.target.id = c->id, m.target.name = c->name, m.target.range = c->range, m.target.closing = c->closing, m.target.attitude = c->attitude;
    o.answer = Answer::Done;
    return o;
}
} // namespace h2
