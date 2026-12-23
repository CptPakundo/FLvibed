// A column of plates (h2_window.h kPaneColumn): a menu's choices one under the other, each a large word on a plate of its own. Where each
// plate stands is handed in with its row (WinList::places, px: the game's own buttons, so the spacing, the screen's shape and a menu's
// slide-in are the game's); how wide they are and how they look is here, once, for every menu that is one: the pause menu, the main menu,
// the window after a death. In a kFrameWindow one panel stands round them, its title over them; in a kFrameNone they stand free.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#include "h2_winlay.h"

namespace h2
{
namespace
{
constexpr float kColumnWord = 40; // u: the one size of a plate's word (its capitals about 26 u high, a third of the game's plate)
constexpr float kPlateAir = 6;    // u: over and under a plate's two lines, and the least between two plates
constexpr float kPlateWide = 560; // u: the least a plate is wide (the pause menu's own button; the main menu's is narrower)
constexpr float kBarLane = 12;  // u: the hand's bar and its air, left of the plate inside its own box
constexpr int kColumnPlate = 47;  // (a kept piece's number, beside h2_winask.cpp's)

float WordPx(const WinSizes& z) { return kColumnWord * z.u; }
// a capital's own height in a role's voice
float CapHigh(Painter& p, int role, float size)
{
    const RoleAs vo(p, role);
    float top = 0, foot = 0;
    return p.InkRows(L"H", size, top, foot) ? foot - top : 0.72f * size;
}
} // namespace

const WinList* ColumnOf(const Window& w)
{
    for (const WinPane& q : w.panes)
        if (q.kind == kPaneColumn && q.at >= 0 && q.at < static_cast<int>(w.lists.size()))
            return &w.lists[static_cast<size_t>(q.at)];
    return nullptr;
}

// Each row's plate (an empty box: a row with no place, not drawn). All as wide as the widest asks - its word whole, never smaller letters -
// round the middle of their places; moved onto the screen only where the place itself is on it (a menu sliding in comes from outside)
std::vector<Box4> ColumnPlates(Painter& p, const WinSizes& z, const WinList& l, float W)
{
    const size_t n = l.rows.size();
    std::vector<Box4> out(n);
    float wide = std::min(kPlateWide * z.u, W - 2 * z.edge);
    for (size_t i = 0; i < n && i < l.places.size(); ++i)
        if (const WinPoint& at = l.places[i]; !at.Empty())
        {
            const WinRow& r = l.rows[i];
            const float words = std::max(WinWidth(p, kRolePanelTitle, r.name.s, WordPx(z)), r.sub.s.empty() ? 0.0f : WinWidth(p, kRoleMeterLabel, r.sub.s, z.label));
            wide = std::max({wide, at.x1 - at.x0, words + 2 * (z.inset + kBarLane * z.u)});
        }
    wide = roundf(wide);
    // (all as high as a word and its line under it ask, one there or not, so a menu looks the same with either; round the middles of
    // their places, a clear line between two)
    float high = WinLine(p, z.k, WordPx(z)) + z.labelLine + 2 * kPlateAir * z.u, pitch = 0;
    const float middle = !n || l.places.empty() ? 0 : (l.places[0].y0 + l.places[0].y1) / 2;
    for (size_t i = 0; i < n && i < l.places.size(); ++i)
        if (const WinPoint& at = l.places[i]; !at.Empty())
        {
            high = std::max(high, at.y1 - at.y0);
            if (i)
                pitch = pitch > 0 ? std::min(pitch, ((at.y0 + at.y1) / 2 - middle) / static_cast<float>(i)) : ((at.y0 + at.y1) / 2 - middle) / static_cast<float>(i);
        }
    if (pitch > 0)
        high = std::min(high, pitch - kPlateAir * z.u);
    high = roundf(high);
    for (size_t i = 0; i < n && i < l.places.size(); ++i)
        if (const WinPoint& at = l.places[i]; !at.Empty())
        {
            float x = roundf((at.x0 + at.x1) / 2 - wide / 2);
            if (at.x0 >= 0 && at.x1 <= W)
                x = roundf(std::max(z.edge, std::min(x, W - z.edge - wide)));
            const float y = roundf((at.y0 + at.y1) / 2 - high / 2);
            out[i] = {x, y, x + wide, y + high};
        }
    return out;
}

Lay ColumnLay(Painter& p, const WinSizes& z, const Window& w, float W, float H)
{
    Lay a;
    a.spots.resize(w.panes.size());
    const WinList& l = *ColumnOf(w);
    Box4 all;
    for (const Box4& b : ColumnPlates(p, z, l, W))
        if (b.x1 > b.x0)
            all = all.x1 > all.x0 ? Box4{std::min(all.x0, b.x0), std::min(all.y0, b.y0), std::max(all.x1, b.x1), std::max(all.y1, b.y1)} : b;
    if (!(all.x1 > all.x0)) // (none of them has a place)
        return a;
    a.box = a.in = all;
    if (w.frame == kFrameWindow)
    {
        const BoxRoom r = BoxRoomOf(p, z, W, H);
        if (!w.title.s.empty())
        {
            a.title = WinWrap(p, kRolePanelTitle, w.title.s, HeadPx(z, w), std::max(all.x1 - all.x0, r.w));
            a.titleLine = roundf(WinLine(p, z.k, HeadPx(z, w)));
            for (const std::wstring& s : a.title) // (a title wider than its plates widens the panel round them)
                if (const float more = ceilf((WinWidth(p, kRolePanelTitle, s, HeadPx(z, w)) - (a.in.x1 - a.in.x0)) / 2); more > 0)
                    a.in.x0 -= more, a.in.x1 += more;
            a.in.y0 -= static_cast<float>(a.title.size()) * a.titleLine + r.pad;
        }
        a.box = {a.in.x0 - r.pad, a.in.y0 - r.pad, a.in.x1 + r.pad, a.in.y1 + r.pad};
    }
    for (size_t i = 0; i < w.panes.size(); ++i)
        if (w.panes[i].kind == kPaneColumn)
            a.spots[i].in = a.spots[i].box = all;
    return a;
}

// Its words' letters, put in the texture as the menu opens
void ReadyColumn(Painter& p, const WinSizes& z, const WinList& l)
{
    for (const WinRow& r : l.rows)
    {
        {
            RoleAs vo(p, kRolePanelTitle);
            p.Ready(r.name.s, WordPx(z));
        }
        RoleAs vo(p, kRoleMeterLabel);
        p.Ready(r.sub.s, z.label);
    }
}

// The plates, each a kept piece: a step down makes two of them again, nothing else. The one in hand (WinList::focus) by its thick edge, its
// light and its bar (h2_winkit.h InHand), so never by its colour alone; `pressed` (a row, -1 none) a pixel down. `free`: no panel under them, so each has its
// own dark ground. Where each stands: the presses' boxes
std::vector<Box4> PaintColumn(Ctx& c, const WinSizes& z, const WinList& l, int pressed, bool free)
{
    const std::vector<Box4> plates = ColumnPlates(c.p, z, l, c.W);
    const Box4 screen{0, 0, c.W, c.H};
    for (size_t i = 0; i < plates.size(); ++i)
    {
        const Box4& b = plates[i];
        const float w = b.x1 - b.x0, h = b.y1 - b.y0;
        if (!(w > 0 && h > 0))
            continue;
        const WinRow& r = l.rows[i];
        const bool hand = static_cast<int>(i) == l.focus && !l.resting, down = static_cast<int>(i) == pressed;
        Hash k;
        k.I(kColumnPlate).I(static_cast<int64_t>(LookKey(z.k))).I(static_cast<int64_t>(WinKeyOf(r))).F(z.u).F(w).F(h).I(hand ? 1 : 0).I(down ? 1 : 0).I(free ? 1 : 0);
        Kept(c, k.h, w, h, b.x0, b.y0 + (down ? 1.0f : 0.0f), screen, [&](Painter& q) {
            const float u = z.u, cut = kCellCut, t = std::max(1.0f, roundf((!hand ? 1.0f : q.LookOf().edge > 0 ? 2.0f : 3.0f) * u));
            const std::vector<P> plate = q.CutBox(0, 0, w, h, cut);
            if (q.LookOf().edge > 0) // (Dark Mode: a list's row)
                FillIn(q, plate, WinPlateOf(q, z.k, kPlatePlain, w / 2).ground, 1, kLBed);
            else
            {
                if (free)
                    q.Fill(plate, kColBlack, 0, 0.6f, q.Out().v[kLBed]);
                q.Fill(plate, kFamFrame, 0.2f, z.k.cellBed * (down ? 2.0f : 1.0f), q.Out().v[kLLight]);
            }
            if (hand)
                InHand(q, z, Box4{0, 0, w, h}, cut, t, 1);
            else if (!(q.LookOf().edge > 0))
                CutRim(q, {0, 0, w, h}, cut, t, kFamFrame, std::max(0.5f, z.k.cellLine), kLInk);
            // (the one plate's accents over it, h2_plate.h, where the look names them: a switch is an item)
            Plate(q, z, {0, 0, w, h}, kPlateToggle, down ? kPlatePressed : hand ? kPlateHover : kPlateAtRest, b.x0, b.y0 + (down ? 1.0f : 0.0f));
            if (hand)
            {
                const float x = roundf(5 * u), in = roundf(h * 0.2f), bar = roundf(5 * HandBar(q.LookOf().edge > 0) * u);
                q.Fill({{x, in}, {x + bar, in}, {x + bar, h - in}, {x, h - in}}, kFamGroup, 0, 0.95f, q.Out().v[kLInk]);
            }
            const bool two = !r.sub.s.empty();
            const float line = WinLine(q, z.k, WordPx(z)), both = line + (two ? z.labelLine : 0), top = (h - both) / 2;
            float wordAt = top + line / 2, subAt = top + line + z.labelLine / 2;
            if (two && both + 2 * kPlateAir * u > h) // (a plate its neighbours keep lower than its lines ask: the letters themselves as clear of its edges as of one another)
            {
                const float word = CapHigh(q, kRolePanelTitle, WordPx(z)), sub = CapHigh(q, kRoleMeterLabel, z.label), air = (h - word - sub) / 3;
                wordAt = air + word / 2, subAt = h - air - sub / 2;
            }
            const WinText word{r.name.s, hand ? kToneFocus : (r.marks & kMarkLocked) ? kToneQuiet : r.name.tone};
            WinSay(q, z, kRolePanelTitle, roundf(w / 2), roundf(wordAt), word, WordPx(z), 0);
            if (two)
                WinSay(q, z, kRoleMeterLabel, roundf(w / 2), roundf(subAt), WinText{r.sub.s, hand ? kToneWord : kToneQuiet}, z.label, 0);
        });
    }
    return plates;
}
} // namespace h2
