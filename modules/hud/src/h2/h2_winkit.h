// The windows' shared measures and words (plan_050 unit 13): what h2_window.cpp and its files (h2_winlay.h: the frame, the panes, the small pieces),
// h2_list.cpp and h2_card.cpp all draw with, so a size or an ink is said once. The measures are the windows' look's
// (h2_winlook.h) in the panels' unit; how large that unit is on a screen is h2_elements.h SizesFor's alone.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_house.h"
#include "h2_iconcell.h"
#include "h2_kinds.h"
#include "h2_plate.h" // (the one plate's kinds and states)
#include "h2_winlook.h"
#include "ui/hud2_kit.h" // (kFriend, kAmber, kHostile: the one place of better, fair and worse)

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace h2
{
// how large a word asked at `px` stands on this screen: the text table's own em (h2_paint.h PenBaseEm), one for every house
inline float WinEm(const Painter& p, float px)
{
    const OneBase& o = p.Base();
    return o.Px(static_cast<float>(PenBaseEm(p.Scene(), TypeEm(o.Of(p.Px(px)), 1, o.Of(p.TypeFloorPx())))));
}
// a line's room for words of a size
inline float WinLine(const Painter& p, const WinLook& k, float px) { return roundf(k.line * WinEm(p, px)); }
// the look on this screen (px)
// how wide a plate's edge is on a screen `H` high (px), the one in hand's (`hand`) or any other's
inline float PlateEdgePx(const WinLook& k, float H, bool hand, bool dark = false)
{
    const float s = H / 1080;
    return std::max(1.0f, roundf(k.cellEdge * s)) + (!hand ? 0.0f : dark ? roundf(0.7f * s) : std::max(1.0f, roundf(kHandWide * s)));
}
struct WinSizes
{
    const WinLook& k;
    float u, H;
    float name, label, title, cardName; // text
    float act = 0; // the word beside a button's sign (Painter::LabelPx)
    float nameLine, labelLine;          // a line of a list's name; of its small words
    // an entry's plate (WinLook::cellGap and on), whole px: the gap between two, half of it over each and the rest under; its edge; the edge (a
    // small screen's no wider than any other's: its letters stand close) and the bar of the one in hand, at the row's left, and where the plate starts beside it; its words in from its side; the middle of its first
    // line and its second's from the row's top, by the letters' own height; the row of two lines, gap and all
    float plateGap, plateEdge, plateBar, plateX, plateSide, mid1, mid2, row;
    float pic, bigPic;                  // a row's picture, the card's
    float inset, gap;                   // a panel's clear room inside its outline; between rows of words
    float edge, between;                // the screen's edge (the layout's one gap, h2_elements.h EdgeGapPx); between two panes
    // a card's long words, every card's: the largest of these steps that stands whole in their room, none does: the first, and they scroll
    // (the maintainer, 19 Dec 2026, OW 2245: "could stand to be bigger, for reading comfort"; OW 2270: "dynamically adjust text size to be
    // bigger, depending on how much room the text's window has"; h2_card.cpp)
    float read[3];
    // A STAT ROW, its label and its numbers alike, as large as the description text beside it (the maintainer, 20 Dec 2026 08:45: "the stats
    // text ... is just too small"): one of those steps for the whole window, the largest whose rows its panes hold (h2_winsize.cpp FactStep);
    // no card's words stand in a larger one
    int factStep = 2;
    float fact = 0, factLine = 0;
    void Facts(const Painter& p, int step) { factStep = step, fact = std::max(read[step], label), factLine = WinLine(p, k, fact); }
    WinSizes(Painter& p, const WinLook& look, float unit, float height, float edgeGap)
        : k(look), u(unit), H(height), name(k.name * u), label(std::max(k.label * u, p.TypeFloorPx())), title(k.title * u), cardName(k.cardName * u), nameLine(WinLine(p, k, name)),
          labelLine(WinLine(p, k, label)), bigPic(roundf(k.bigPic * u)),
          inset(k.inset * u), gap(kSpacing.gap * u), edge(roundf(edgeGap)), between(roundf(k.between * u)), read{name, (name + k.readMost * u) / 2, k.readMost * u}
    {
        act = p.LabelPx();
        const float s = H / 1080;
        const auto px = [s](float at, float least) { return std::max(least, roundf(at * s)); };
        plateGap = px(k.cellGap, 2), plateEdge = PlateEdgePx(k, H, false), plateBar = px(k.cellBar, 3), plateX = plateBar + std::max(2.0f, roundf(2 * s));
        plateSide = plateEdge + px(k.cellSide, 6);
        // (the letters' own height and how far some hang under their line, in the larger of the two sizes: Small's floor lifts the small words
        // over the name)
            const float pad = px(k.cellPad, 5); // (5: at 800 x 600 a letter under its line stays clear of the edge's light over anything bright)
        const VoiceAs vo(p, p.LookOf().role[kRoleListRow]);
        float over = 0, under = 0;
        for (const float size : {name, label})
        {
            float t = 0, f = 0, t1 = 0, f1 = 0;
            const float cap = p.InkRows(L"H", size, t, f) ? f - t : 0.72f * size, drop = p.InkRows(L"gp$,", size, t1, f1) ? std::max(0.0f, f1 - f) : 0.2f * size;
            over = size == name ? cap / 2 + pad : over, under = std::max(under, cap / 2 + std::max(pad, drop + 1 + pad / 2)); // (1: a letter's soft last row)
        }
        foot = ceilf(under) + plateEdge + plateGap - floorf(plateGap / 2);
        mid1 = roundf(floorf(plateGap / 2) + plateEdge + over), mid2 = mid1 + roundf((nameLine + labelLine) / 2);
        row = mid2 + foot;
        pic = std::min(nameLine + labelLine, row - plateGap - 2 * plateEdge - 2);
        Facts(p, 2);
    }
    // a list's sums (WinList::sums): their plate, gap and all - its word, then each sum's label over its number
    float SumsHigh() const { return roundf(mid1 + nameLine / 2 + 2 * factLine) + plateEdge + plateGap; }
    // an entry of `lines` lines of its name's size, gap and all
    float RowOf(int lines) const { return mid1 + static_cast<float>(std::max(1, lines) - 1) * nameLine + foot; }

  private:
    float foot; // from the last line's middle to the row's end (what hangs under its letters half as clear of the edge as they are)
};
// an entry's colours in its house (h2_winparts.cpp): the gap round it, its ground, its edge - each lighter in the house's own hue until it stands
// clear of what is beside it, mixed with white only where the hue alone cannot
enum WinPlateIs : int
{
    kPlatePlain = 0,
    kPlateRest, // the side not in hand: the least that stands apart
    kPlateHand, // the one in hand: a plain one's ground, the hand's yellow for its edge (InHand)
};
struct WinPlate
{
    uint32_t gap = 0, ground = 0, edge = 0;
    bool bare = false; // no edge and no light of its own: the ground alone (Dark Mode's plain and resting ones)
};
WinPlate WinPlateOf(Painter& p, const WinLook& k, int is, float x);
// (the same from a look and its two colours there alone, for a drawer that has no painter: a mod's window's, h2_game.cpp ModPlateLook)
WinPlate WinPlateFor(const Look& look, const WinLook& k, uint32_t house, uint32_t hand, int is);
float WinContrast(uint32_t a, uint32_t b); // of two colours' light, 1 to 21 (WCAG 2)
float WinApart(uint32_t a, uint32_t b);    // how far two colours are apart, a share of black to white
// a shape, a cut box's outline in a colour of their own
void FillIn(Painter& q, const std::vector<P>& pts, uint32_t rgb, float a, int layer);
void CutRimIn(Painter& q, const Box4& b, float cut, float t, uint32_t rgb, int layer);
// the ink of a word by what it means (h2_window.h WinTone): the family Painter::Word takes as its tone, its strength. Never
// the colour alone: the sign, the word or the place says it too
struct WinInk
{
    int tone = 0;
    float tier = 1;
    uint32_t rgb = 0; // not 0: this colour, lifted as a standing's is (Painter::WordIn)
    bool lift = true; // ... or as it is
    bool own = false; // ... as it is (WinText::rgb), mixed only as far as it needs to be read (h2_model.h OwnFloor); never lifted
    int style = 0; // WinStyle: slanted (the type's own slanted voice, whatever its role's), bolder, underlined
};
inline WinInk OwnInk(int rgb) { return {0, 1, static_cast<uint32_t>(rgb), false, true}; }
inline WinInk InkOf(const WinLook& k, int tone)
{
    switch (tone)
    {
    case kToneQuiet: return {0, k.quiet};
    case kToneGood: return {0, 1, hud2kit::kFriend};
    case kToneFair: return {0, 1, hud2kit::kAmber};
    case kToneBad: return {0, 1, hud2kit::kHostile};
    case kToneFocus: return {10 + kFamGroup, 1};
    default: return {0, 1};
    }
}
// ... in a look's: its own better and worse, a colour-blind preset's
inline WinInk InkOf(const WinLook& k, const Look& look, int tone)
{
    WinInk ink = InkOf(k, tone);
    if (const uint32_t own = tone == kToneGood ? look.good : tone == kToneBad ? look.bad : 0)
        ink.rgb = own;
    return ink;
}
// a word set by its flat capital's own ink on the row's middle `mid` (a face's line stands unevenly round its letters):
// `end` -1 from x rightward, 1 up to x, 0 round it; its width
float WinSay(Painter& p, int role, float x, float mid, const std::wstring& s, float px, int end, WinInk ink);
inline float WinSay(Painter& p, const WinSizes& z, int role, float x, float mid, const WinText& t, float px, int end, float tier = 1)
{
    WinInk k = InkOf(z.k, p.LookOf(), t.tone);
    if (t.rgb == kToneRgb)
        k.own = true;
    else if (t.rgb)
        k = OwnInk(t.rgb);
    k.tier *= tier;
    return WinSay(p, role, x, mid, t.s, px, end, k);
}
// THE ONE IN HAND, one rule for every list, menu, card and key (the maintainer, 23 Dec 2026, "gold around blue": "The row keeps the HUD's own
// color. Gold edge, gold light and gold name show it's selected. HOSTILE and FRIENDLY look the same as in every other row, so nothing needs help to
// be read"): the ground stays its neighbours'; round it, between the outlines `out` and `in` (the same corners, so far inside), the hand's yellow, its
// light outward alone (`share` of a line's, kGlow), so no yellow lies on the house's colour; its name in the yellow (HandWord). A bar at its left
// where it is an entry of a list, so it never hangs on the colour. Dark Mode: a thin edge, half the light.
// (a mod's window and what is left of the game's have no painter: the same edge, light and bar from the same colour, h2_plate.h HandDraw)
// its gold light inward from an outline whose own line is `edge` px wide, `much` of it (a low row whose words stand near its edge: less); none in Dark Mode
void HandLight(Painter& q, const std::vector<P>& out, float edge, float much = 1);
void InHand(Painter& q, const WinSizes& z, const std::vector<P>& out, const std::vector<P>& in, float share);
void InHand(Painter& q, const WinSizes& z, const Box4& b, float cut, float t, float share); // (a cut box's, `t` px wide)
// what is written on it: a word without a colour of its own in the hand's yellow; one that has one (a price's, a standing's, a group's) keeps it
inline WinText HandWord(WinText t, bool hand)
{
    if (hand && !t.rgb && t.tone == kToneWord)
        t.tone = kToneFocus;
    return t;
}
// a panel's title: in Dark Mode in the look's own colour (Look::titleRgb), else as any word
inline float WinTitle(Painter& p, const WinSizes& z, float x, float mid, const WinText& t, float px, int end, float tier = 1)
{
    const uint32_t own = p.LookOf().titleRgb;
    return own ? WinSay(p, kRolePanelTitle, x, mid, t.s, px, end, WinInk{0, tier, own, false}) : WinSay(p, z, kRolePanelTitle, x, mid, t, px, end, tier);
}
float WinWidth(Painter& p, int role, const std::wstring& s, float px, int style = 0); // (`style`: WinInk's)
// cut to `room` px at a word's end with "..." (at a letter when its first word alone is too long); whole when it fits
std::wstring WinFit(Painter& p, int role, const std::wstring& s, float px, float room);
// the lines of a text in `room` px by the flight HUD's one wrap rule (h2_kinds.h WordLines), `most` at most: the last then cut with "...",
// `end` px of it kept free at its right
std::vector<std::wstring> WinWrap(Painter& p, int role, const std::wstring& s, float px, float room, int most = 0, float end = 0);
// the width of `n` characters of running words in a role's face at a size: the mean of a plain sentence's, so a panel measured in
// characters is as wide as its own face asks (h2_window.h WinPaneBy)
float WinChars(Painter& p, int role, float px, float n);
// a thin quiet line across (a head's foot)
void WinRule(Painter& p, float x0, float x1, float y, float v = 0.45f);
// a cut box's outline, `t` px wide, inside it (a cell, a plate, a button); `lit`: the one under the pointer (Dark Mode keeps more of it)
void CutRim(Painter& q, const Box4& b, float cut, float t, int fam, float a, int layer, bool lit = false);
// a plain bar that says where one is (a tab's, the chosen row's, a list's place), with a line's glow in the layer `light`
// (kLCells: over an opaque plate)
void LitBar(Painter& q, const Box4& b, int fam, float white, float a, int light = kLLight);
// a button the mouse can press, its glyph and word in it (the card's verb, a list's CHECKOUT; the maintainer chose it, 18 Dec 2026,
// OW 2137: "1 Add-to-cart button"): a cut plate, lit more under the pointer (`lit` 1), more again pressed (2: drawn a pixel down)
void ButtonPlate(Painter& q, const Box4& b, float u, int lit);
// THE ONE PLATE'S ACCENTS over the plate of everything that is pressed (h2_plate.h: the description's kind and state, PlateKind and
// PlateState), where the windows' look names them (WinLook::plate): called after the caller has drawn today's plate of the same box;
// `b` where the painter draws it, (atX, atY) where the painter's own (0, 0) stands on the screen (a kept block's place). False, nothing
// drawn: the look names none (0, or Dark Mode)
bool Plate(Painter& q, const WinSizes& z, const Box4& b, int kind, int state, float atX = 0, float atY = 0);
// THE ONE VERB BUTTON (FACTORY F2): a button that acts, `w` x `h` px from the painter's (0, 0) - today's plate (ButtonPlate) a pixel in at
// its top and foot, its accents as a verb (kPlateVerb) - pressed (`lit` 2) all of it a unit's pixel down. Its key and its word are the
// caller's, drawn at the height it gives back: the middle of the plate as it stands (h / 2 and the press). The card's verb, CHECKOUT and a
// window's acts are this one part; (atX, atY) as Plate's
float VerbPlate(Painter& q, const WinSizes& z, float w, float h, int lit, float atX, float atY);
// how a window's pointer lights a piece of it (Window::pointed): 0 not on it, 1 on it, 2 pressed there
inline int PointedAt(const Window& w, const WinHit& at) { return w.pointed && w.pointed == WinSubject(at) ? (w.pressing ? 2 : 1) : 0; }
// what is painted while it stands is in a row, `h` px high: its light (the words', a frame's) fades out at the row's plate's edge, so the
// dark between two plates stays dark at any glow
struct InPlate
{
    InPlate(Painter& q, const WinSizes& z, float h) : q_(q), y0_(floorf(z.plateGap / 2)), y1_(h - (z.plateGap - y0_)), from_{q.Out().v[kLGlow].size(), q.Out().v[kLCells].size()} {}
    ~InPlate()
    {
        for (const int k : {0, 1})
            for (std::vector<V>& l = q_.Out().v[k ? kLCells : kLGlow]; from_[k] < l.size(); ++from_[k])
                l[from_[k]].y = std::min(std::max(l[from_[k]].y, y0_), y1_);
    }
    InPlate(const InPlate&) = delete;
    InPlate& operator=(const InPlate&) = delete;

private:
    Painter& q_;
    float y0_, y1_;
    size_t from_[2];
};
// what is painted while it stands is dimmed by `tier`: every vertex put into the painter's lists from there on
struct Dimmed
{
    Dimmed(Painter& q, float tier) : q_(q), tier_(tier)
    {
        for (int L = 0; L < kLayers; ++L)
            from_[L] = q.Out().v[L].size();
    }
    ~Dimmed()
    {
        for (int L = 0; L < kLayers && tier_ < 1; ++L)
            for (size_t i = from_[L]; i < q_.Out().v[L].size(); ++i)
                if (V& v = q_.Out().v[L][i]; true)
                    v.col = (v.col & 0xFFFFFF) | static_cast<uint32_t>(static_cast<float>(v.col >> 24) * tier_ + 0.5f) << 24;
    }
    Dimmed(const Dimmed&) = delete;
    Dimmed& operator=(const Dimmed&) = delete;

  private:
    Painter& q_;
    float tier_;
    size_t from_[kLayers];
};
// the mark of what is not as it came (kMarkChanged): a filled diamond, `r` px from its middle to its points
void Diamond(Painter& q, float x, float mid, float r, int fam);
// the row of its list `at` the pointer is on, -1 none
inline int PointedRow(const Window& w, int at, int part = kPartRow) // (or its table's head: kPartHead)
{
    const WinHit h = WinHitOf(w.pointed);
    return w.pointed && h.part == part && h.at == at ? h.index : -1;
}
// a row of tabs from x, each its button's picture over its name (h2_iconcell.h); its width. `step` how it gives way: 0 as
// drawn, 1 and 2 closer. `draw`: null measures alone. `boxes`: where each stands is appended (a press on it)
struct TabsInk
{
    const FrameIn& in;              // (its pictures)
    std::vector<std::string>& drew; // a tab drawn with its name alone is said there (ElementOut::drew)
};
// (one group of a row of tabs with its two buttons round it, not the row's ends (Window::keysGroup): `room` free before its first tab and after
// its last; WinTabs says where its tabs stand, x0 .. x1 on the line of `mid`; x1 < x0: the group is not in that row)
struct TabRound
{
    int group = -1;
    float room = 0;
    float x0 = 0, x1 = -1, mid = 0;
};
float WinTabs(Painter& p, const WinSizes& z, const std::vector<WinTab>& tabs, float x, float mid, int step, const TabsInk* draw, std::vector<Box4>* boxes = nullptr,
              TabRound* round = nullptr);
// the room at each end of a list's tabs for the button that goes to the one before and the one after (WinList::prev, next): the same whatever
// button it is, 0 where none is said
float TabKeyRoom(Painter& p, const WinSizes& z, const std::vector<WinTab>& tabs, const Binding& prev, const Binding& next);
void PaintTabKeys(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Binding& prev, const Binding& next, float x, float mid, float wide);
float WinTabsOver(const WinSizes& z, const std::vector<WinTab>& tabs); // the line of the groups' names over them; 0 none
// its height, the same whether its pictures have come or not; tabs of words alone (none names a picture): one line of small text
float WinTabsH(Painter& p, const WinSizes& z, const std::vector<WinTab>& tabs);
bool WordTabs(const std::vector<WinTab>& tabs); // (none of them has a picture)
inline bool WinNamed(const std::vector<WinTab>& tabs) { return !tabs.empty() && !tabs.front().over.empty(); } // (groups with their names over them)
// the first step that fits `room` px (the last, 2, where none does)
int WinTabsStep(Painter& p, const WinSizes& z, const std::vector<WinTab>& tabs, float room, int most = 2);
// a list's own tabs in a clear room `wide` px: how close they stand between the buttons at their ends, closest of all before one of these would leave
// the panel (`wide` its narrowest, so the row stands still as it grows); the least room the row takes so, 0 no tabs
int HeadStep(Painter& p, const WinSizes& z, const WinList& l, float wide);
float HeadNeed(Painter& p, const WinSizes& z, const WinList& l);
// where a list or a text stands in what it scrolls through, at a panel's right side up to `x` (none when all of it shows): a lane from end
// to end and in it its handle (BarHandleAt, kBarLeastU long at least), `lit` under the pointer (1) and held (2)
constexpr float kBarU = 10, kBarLeastU = 34;
// where a list's plates end and its bar's lane begins, in rows `w` wide (whole px): what is drawn (h2_list.cpp) and what a press means (h2_window.cpp)
inline float PlateEnd(const WinSizes& z, float w) { return roundf(w - (z.k.barLane - 3) * z.u); }
void WinBar(Painter& p, float x, float y0, float y1, float first, float shown, float all, float last, int lit = 0);
// a key chip of a binding in its button's shape (the flight panels' own: h2_panels.cpp ButtonChip, else Painter::Chip), its
// middle at `mid`; its width (0: no button known); `draw` false: measured only
float WinKey(Painter& p, const FrameIn& in, const Model& m, const Binding& b, float x, float mid, bool draw);

// ---- the pieces (each in its own box, px)
struct WinSpot
{
    Box4 box; // its panel's outline
    Box4 in;  // the room inside it
};
// what a picture holds (0: not there) and how often the worker made its tile, for the key of a block that shows it: one that
// came after the page opened paints it once
inline int64_t PicHeld(Ctx& c, int id)
{
    const Picture* p = PictureOf(c.in, id);
    return p ? static_cast<int64_t>(p->key + static_cast<uint64_t>(c.p.AtlasOf().ItemsMade(id))) : 0;
}
// HOW A LIST'S ROWS OF TWO LINES STAND in a width: one with more lines where its name or what is under it would else be cut with "...", or a carted one
// not say where it goes (names are never cut: OW 2226); their `lead` where every one of them has room for it
struct RowsSay
{
    std::vector<int> lines; // each row's; none: two each
    bool lead = true;
    int Of(int i) const { return i < static_cast<int>(lines.size()) ? lines[static_cast<size_t>(i)] : 2; }
};
// h2_list.cpp: the list's head and foot (its words block), then its rows (kept sub-blocks), the row in hand and the bar
struct WinListLay
{
    Box4 rows;             // where its rows stand: cut there
    Box4 lane;             // its position bar's, beside the whole of its rows' room, so no row's height moves it
    float last = 0;        // the last row that can stand at its top
    float row = 0;         // ... and how high each is
    std::vector<Box4> cols; // a table's columns (WinList::cols): x0 to x1 of each, its head's line from y0 to y1
    float headMid = 0, tabsMid = 0, ruleY = 0, footMid = 0;
    float cartMid = 0; // the cart line's middle (WinList::cartAct; 0 none)
    float wordsX = 0, right = 0; // its rows' words run between
    float sumsY = -1;      // its sums' plate from there (WinList::sums), under 0 none
    bool foot = false;
    RowsSay say;          // ... its rows' lines, and whether they say their `lead`
    std::vector<float> top; // where each row starts under the first one, and the last one's end, where they are not all `row` high; none: they are
    int shown = 0;        // how many rows the room holds
    float first = 0;       // the row at its top
    float tabsIn = 0;      // how far in its tabs start, the same kept free after them (TabKeyRoom)
    float High(int i) const { return top.empty() ? row : top[static_cast<size_t>(i) + 1] - top[static_cast<size_t>(i)]; }
    float Top(float i) const // (between two rows: a scroll on its way)
    {
        if (top.empty())
            return i * row;
        const int n = static_cast<int>(top.size()) - 1, k = std::min(std::max(0, static_cast<int>(floorf(i))), n);
        return k >= n ? top.back() : top[static_cast<size_t>(k)] + (i - static_cast<float>(k)) * High(k);
    }
    float Y(int i) const { return rows.y0 + Top(static_cast<float>(i)) - Top(first); } // where row `i` stands
    std::vector<Box4> at;  // (a slim list's) where each row stands, empty out of sight: its rows are of two heights
};
// ---- h2_keylist.cpp: a list of one-line rows (WinList::slim)
struct WinCellAt // a cell of a row where a press on it means something of its own
{
    int row = 0, cell = 0;
    Box4 box;
};
float SlimRow(Painter& p, const WinSizes& z);
float SlimNeed(Painter& p, const WinSizes& z, const WinList& l);
void LaySlim(Painter& p, const WinSizes& z, const WinList& l, const Box4& in, float y, float y1, float held, WinListLay& a);
// the row at its top that leaves the row in hand `down` px under it, where it stood before rows came or went above it
float SlimTop(Painter& p, const WinSizes& z, const WinList& l, float down);
// (`pointed`: the SlimIndex under the pointer, `pressing` its button held there; -1 none)
void PaintSlimRows(Ctx& c, const WinSizes& z, const WinList& l, const WinListLay& a, const Box4& in, std::vector<WinCellAt>& cells, int pointed, bool pressing);
// ... with h2_list.cpp's own: a row's plate (`dim`: it answers nothing now), the list's position bar
void PaintRowCell(Ctx& c, const WinSizes& z, const WinList& l, int i, float x, float y, float w, float h, const Box4& cut, bool dim = false);
float BindKey(Painter& q, const FrameIn& in, const Model& m, const Binding& b, float x, float mid); // (WinKey drawn, a stick's click a full disc)
void ListBar(Ctx& c, const WinSizes& z, const WinList& l, const WinListLay& a, int lit); // (`lit`: under the pointer 1, held 2)
// ---- h2_padpic.cpp: a pad with what its buttons do (kPanePad): how wide and how high its pane asks to be, inside its inset; `hits`: each name's
// button and box
float PadNeed(Painter& p, const WinSizes& z, const PadPic& k);
float PadHigh(Painter& p, const WinSizes& z, const PadPic& k);
void PaintPadPane(Ctx& c, const WinSizes& z, const PadPic& k, const WinSpot& s, std::vector<std::pair<int, Box4>>& hits);
WinListLay LayList(Painter& p, const WinSizes& z, const WinList& l, const Box4& in, float held, const RowsSay& say = RowsSay());
// the cell of the row something is being placed from (kMarkPlacing), whole pixels, cut at the rows' box: where its glow stands. Empty:
// no such row, out of sight, or the row in hand of the side in hand (its own yellow is the stronger word)
Box4 PlacingCell(const WinSizes& z, const WinList& l, const WinListLay& a, const Box4& in);
constexpr float kCellCut = 7; // a cell's cut corners (u)
// the width at which no word of it is cut, whichever rows show; the height it takes with `rows` of them shown, its `feet` fixed lines
// kept whether it has them or not (a list pane's: h2_window.h WinPane)
float ListNeed(Painter& p, const WinSizes& z, const WinList& l);
float ListHigh(Painter& p, const WinSizes& z, const WinList& l, int rows, int feet = 0);
// a row's height: two lines; a table's one, its longest name whole on as many as it needs in `nameRoom` px (0: one); a form's fields (kCellField)
// a little more than two
float ListRow(Painter& p, const WinSizes& z, const WinList& l, float nameRoom = 0);
// what a list's rows need in a box `w` wide, every row of it measured (so one answer for the list, kept by who draws it)
RowsSay RowsOf(Painter& p, const WinSizes& z, const WinList& l, float w);
// what row `i` says as it is drawn in `in` (`least`: Lay's, 0 none), its broken lines put together again: a page is held to it (h2_docklayout_test.cpp)
struct RowShown
{
    std::wstring name, sub;
};
RowShown RowOf(Painter& p, const WinSizes& z, const WinList& l, const WinListLay& a, const Box4& in, int i, float least);
int CardStatsShown(Painter& p, const WinSizes& z, const WinCard& k, const Box4& in); // ... and how many of a card of numbers' stand in it
// the least width a table's columns ask, the bar's and the hand's lanes with them (0: no table)
float TableNeed(Painter& p, const WinSizes& z, const WinList& l);
inline const WinCell* FieldOf(const WinRow& r) { return !r.cells.empty() && r.cells.front().kind == kCellField ? &r.cells.front() : nullptr; }
// the widths its words are laid out for where the box it stands in changes (h2_winlook.h handGrow), so that no word of it breaks or
// is cut on the way: `least` its narrowest, its head's and its tabs' whatever width it has; `most` its widest, and how far its rows'
// words are over to that (`open`, 0 to 1: a row whose words stand otherwise there fades from the one to the other, every other row's
// stay). 0: the box's own, and no box changes
struct WinLaid
{
    float least = 0, most = 0, open = 0;
};
void PaintListHead(Painter& p, const WinSizes& z, const WinList& l, const WinListLay& a, const Box4& in, const WinLaid& laid, const TabsInk& ink);
// (`pointed`: the row the pointer is on, marked, `head` the table's head; -1 none: PointedRow)
void PaintListRows(Ctx& c, const WinSizes& z, const WinList& l, const WinListLay& a, const Box4& in, const WinLaid& laid, int pointed, int head = -1);
// a list's rows as cards side by side (kPaneRow): where they stand in the pane's box - `first` the first card shown, `shown` how many
struct WinCardsLay
{
    Box4 box;
    float x0 = 0, wide = 0, gap = 0, least = 0; // the first card's left, a card's width, between two, a small card's height
    float lane = 0; // the marks' room at each side (0: every card shows)
    float round = 0; // the room round each for what its look draws outside its outline (HouseForm's reach, the most of any of them)
    int first = 0, shown = 0;
};
// the look a part of a window wears that is of a house of its own (WinRow::house, Window::house): that house's over the host's base, by the
// frame's one function (h2_house.h LookFor), its words' letters the page's - so a word is as wide on every one and no letter is made for it
inline Look HouseLook(const FrameIn& in, const Model& m, const std::string& house, const Look& page)
{
    if (house.empty() || !in.look)
        return page;
    Look k = LookFor(*in.look, in.houses, house == kHouseBase ? std::string() : house, m.given.situation, nullptr);
    std::copy(std::begin(page.type), std::end(page.type), std::begin(k.type)), k.faceColours = page.faceColours, k.glowK = m.given.glow;
    Suit(k, m.given.dark, m.travel.colours.set, StandingRgb(m.travel.colours, kHostile));
    return k;
}
WinCardsLay LayCards(Painter& p, const FrameIn& in, const WinSizes& z, const WinList& l, const Box4& box, int held);
// a row's card grown whole: its height, at most the pane's
float WinCardHigh(Painter& p, const WinSizes& z, const WinRow& r, const WinCardsLay& a);
// `grown` (a row) how far each card has grown, 0 small to 1 whole; `boxes`: where each shown card stands is appended, from `first` on
template <class F> void EachCard(const WinCardsLay& a, F f) // f(row, x0)
{
    for (int i = a.first; i < a.first + a.shown; ++i)
        f(i, roundf(a.x0 + static_cast<float>(i - a.first) * (a.wide + a.gap)));
}
void PaintCards(Ctx& c, const WinSizes& z, const WinList& l, const WinCardsLay& a, const std::vector<float>& grown, std::vector<Box4>& boxes, int pointed);
// h2_card.cpp: the card in its parts, each a kept sub-block: the name and its class, the verb and its price, the amount, the
// hold, the line that says whether it fits, the numbers' labels, the numbers, the text a piece at a time
struct WinLines // a text's lines, broken again when it, its size or its room is another
{
    uint64_t of = 0;
    float size = 0; // what they are written in, px (a passage for reading: the step its room took)
    std::vector<std::wstring> rows;
    std::vector<int> looks; // each row's paragraph's (WinPara): its tone, kLookHead added for a heading
    std::vector<std::vector<WinPiece>> pieces; // ... its own colours, counted from the row's first letter; none: its look's
    static constexpr int kLookHead = 256;
};
struct WinCardLay // where a press means something
{
    Box4 verb, amount, text;
    int first = 0; // the text's line at its top
    int all = 0, shown = 0; // the text's lines, and how many of them stand
    Box4 track;    // its position bar's lane (all > shown): kPartTrack's bands
    Box4 pic;      // its picture as a strip, as far as it stands open (WinCard::picStrip): kPartPic
};
// the part of a picture's square that is seen (fractions of its lit side, Picture::lit: the side Painter::Item's `size` is): its texels
// neither clear nor near black - the game's news and job pictures stand 4:3 in a square with black over and under, h2_picread.h centres
// any other shape in a clear square. All of it where none is seen
struct WinPicSeen
{
    float x0 = 0, y0 = 0, x1 = 1, y1 = 1;
};
WinPicSeen WinSeenOf(const Picture* p);
// a picture's strip, the one part of every card that shows one so (WinCard::picStrip): how far it stands open, 0 the strip (the
// picture's middle) to 1 the whole picture
struct WinPicMove
{
    float open = 0;
    WinPicSeen seen; // (its seen part, when `known`: the window's kept answer; else read here)
    bool known = false;
};
// the strip of a picture `w` px wide: its height shut (`strip`), as far as it stands open (`high`), the square's size and middle in
// the strip's box; `shut`: its name stands over its foot. `most`: the open picture's most height
constexpr float kWinStripShare = 0.26f; // the strip's height, a share of its width (the drawing of option B: 845 x 220 px)
constexpr float kWinStripMost = 0.62f;  // the open picture's most height, a share of the card's
constexpr float kWinStripDark = 0.12f;  // the picture under the name over its foot, times this (the name's contrast over any picture)
constexpr float kWinStripBack = 0.22f;  // the picture again beside an open one narrower than the card, times this
struct WinStripLay
{
    float strip = 0, high = 0, size = 0, cx = 0, cy = 0, wide = 0; // (`wide`: the picture's width as it stands)
    bool shut = true;
};
WinStripLay WinStrip(const WinPicSeen& s, float w, float most, WinPicMove m);
// (verbLit: PointedAt; picTop > 0: its picture across its top in a 4:3 box at most this wide, px - WinPane::pic - its name under it;
// a strip (WinCard::picStrip) as `move` says)
WinCardLay PaintItemCard(Ctx& c, const WinSizes& z, const WinCard& k, const Box4& in, WinLines& text, int verbLit = 0, float picTop = 0, WinPicMove move = {});
// what a card measured by its content (WinPane::by, kByText or kByFacts) asks, clear room alone: its width, its height without its lines
// and a line's, for the card that stands in it (null: none yet); never by what its words say now
struct WinCardNeed
{
    float wide = 0, chrome = 0, line = 0;
    float spare = 0; // (of `chrome`) the line kept for a name's second
};
// (`w`: its clear width, 0 not known yet; no card: the most a card of facts asks, whatever it says)
float WinHeadHigh(Painter& p, const WinSizes& z); // (... its head alone: a name of one line, its class, the room to what is under them)
WinCardNeed WinCardNeeds(Painter& p, const WinSizes& z, const WinPane& q, const WinCard* k, float w = 0);
// a stat's value that is words, on its own count of lines at most (WinStat::wrap) in a card `w` wide
std::vector<std::wstring> WinStatWords(Painter& p, const WinSizes& z, const WinStat& s, float w);
// a card's facts as they stand in a room `w` wide and `high`: each line the stat it is of and what it says; what takes more lines has
// `second` ones - of a value of words with no label, of a name with no value. Only whole names, and what counts them says how many stand
struct WinFact
{
    const WinStat* s = nullptr;
    std::wstring label;
    WinText value;
    float from = -1; // (under 0: the value ends at its column; else its words start here)
    bool second = false;
};
struct WinFacts
{
    std::vector<WinFact> lines;
    float changeX = 0, valueX = 0; // where the changes and the values end
    bool arrows = false;           // an arrow after each change
};
WinFacts WinFactsOf(Painter& p, const WinSizes& z, const WinCard& k, float w, float high);
// how high a folded card's clear room is (WinCard::folded), whatever the card says
float WinFoldHigh(Painter& p, const WinSizes& z);

// what a description says, hashed by its own field list (a field added to it is in the key with it). Left out: the rows,
// cards and facts (their own blocks' keys), where a list is scrolled to and its row in hand
struct WinHash
{
    Hash h;
    bool rows = false; // the rows, the cards and the facts too
    bool sides = true; // which list is in hand too
    int unmarked = 0;  // a row's marks left out (kMark...)
    bool shares = true; // how full its meters stand too (no piece stands elsewhere for it: left out of what a layout is kept by)
    template <class T> std::enable_if_t<std::is_arithmetic_v<T>> operator()(const char* k, T& x)
    {
        if (!shares && !strcmp(k, "share"))
            return;
        if constexpr (std::is_same_v<T, int>)
            if (unmarked && !strcmp(k, "marks"))
                return void(h.I(x & ~unmarked));
        // (the pointer is the lit piece's own block's key: the card's verb, a list's CHECKOUT)
        if ((rows || (strcmp(k, "focus") && strcmp(k, "scroll") && strcmp(k, "pointed") && strcmp(k, "pressing"))) && (sides || strcmp(k, "resting")))
            h.Bytes(&x, sizeof x);
    }
    void operator()(const char*, std::string& x) { h.I(static_cast<int64_t>(x.size())).Bytes(x.data(), x.size()); }
    void operator()(const char*, std::wstring& x) { h.S(x); }
    template <class T> void operator()(const char*, Fact<T>& x) { h.Fact(x); }
    template <class T> std::enable_if_t<std::is_class_v<T>> operator()(const char*, T& x) { Fields(*this, x); }
    template <class T> void operator()(const char*, std::vector<T>& a)
    {
        h.I(static_cast<int64_t>(a.size()));
        if (!rows && (std::is_same_v<T, WinPoint> || std::is_same_v<T, WinRow> || std::is_same_v<T, WinCard> || std::is_same_v<T, WinStat>))
            return;
        for (T& x : a)
            Fields(*this, x);
    }
};
// EVERY TAB ROW UNDER THE POINTER, the one pass for every screen's windows (the docked pages, the menus, the bindings screen, a
// question, a mod's frames: h2_game.cpp PointTabs runs it once a frame over the model's windows), as the game's bars and filters treat
// their icon buttons (NnButtonControl::Draw 0x55AF90, docs\game\hud.md "The icon button"): a window's own tab (kPartTab) or a list's own
// filter (kPartFilter) under the pointer is lit (WinTab::hand) and its picture pulses the game's colours (WinTab::pulse: TabPulsePhase
// of the clock `t`); the open one keeps its own colour (the game's selected colour comes first). One the game turns (WinTab::turns, the
// button's own flag: NavBar::AddButton 0x43F8E0 sets it only for a hotspot that leads to no room - Launch, Repair; a room's button and a
// list's filters stand still: docs\game\hud.md) turns about its upright axis at the button's speed (kTabTurn, the constructor's 0x55A560),
// and once the pointer has left it turns back to its face at twice that, the shorter way round. A table's column heads stay unlit: the
// game's table lights no head (UIFastTable 0x58E5A0). `resting`: no pointer (a pad's hidden cursor, h2_game.h PointerRests): none lit;
// nor any behind a pop-up. The pulse and the turn
// run under every motion setting, as the game's own buttons do.
inline constexpr float kTabTurn = 180; // degrees a second (NnButtonControl's SpinSpeed)
// a tab's state, the one map its plate (h2_plate.h PlateOfTab) and its cell (IconOfTab) are drawn by: 2 the open one, 1 under the hand
// or waiting for its page, 0 at rest
inline int TabLit(const WinTab& t) { return t.on ? 2 : t.waits || t.hand || t.held ? 1 : 0; }
inline IconState IconOfTab(const WinTab& t) { return TabLit(t) == 2 ? kIconCurrent : TabLit(t) == 1 ? kIconHover : t.empty ? kIconEmpty : kIconRest; }
struct TabMotion
{
    std::vector<std::pair<std::string, float>> turns; // each turned tab's angle by its id and picture, from frame to frame
    double t = -1;                                    // the clock of the last pass (s)
};
inline void PointTabs(std::vector<Window>& windows, const WinHit& at, bool resting, TabMotion& k, double t)
{
    const float dt = k.t >= 0 && t >= k.t ? std::min(0.1f, static_cast<float>(t - k.t)) : 0.0f, phase = TabPulsePhase(t);
    k.t = t;
    // (a pop-up stands over every window before it and no press reaches them, Window::top - a question, as the dock's pages hold their
    // presses while one is up: a tab behind it neither lights nor turns)
    int over = -1;
    for (size_t i = 0; i < windows.size(); ++i)
        over = windows[i].top ? static_cast<int>(i) : over;
    resting = resting || at.window < over;
    std::vector<std::pair<std::string, float>> next;
    for (size_t i = 0; i < windows.size(); ++i)
    {
        for (size_t j = 0; j < windows[i].tabs.size(); ++j)
        {
            WinTab& b = windows[i].tabs[j];
            b.hand = !resting && at.part == kPartTab && at.window == static_cast<int>(i) && at.index == static_cast<int>(j);
            b.pulse = TabPulses(b.hand, b.on, !b.icon.empty()) ? phase : -1;
            if (b.icon.empty() || !b.turns)
                continue;
            // (kept by its id and its picture: the Neural Net's tabs share one id, and with the id alone all of them turned with the one
            // under the pointer - seen in the film of 21 Dec 2026)
            const std::string key = b.id + "|" + b.icon;
            const auto was = std::find_if(k.turns.begin(), k.turns.end(), [&](const std::pair<std::string, float>& e) { return e.first == key; });
            float a = was != k.turns.end() ? was->second : 0;
            if (b.hand)
                a += dt * kTabTurn, a = a >= 360 ? a - 360 : a;
            else if (a > 0 && a <= 180)
                a -= 2 * dt * kTabTurn, a = a < 1 ? 0 : a;
            else if (a > 180)
                a += 2 * dt * kTabTurn, a = a > 359 ? 0 : a;
            if ((b.turn = a) != 0 || b.hand)
                next.emplace_back(key, a);
        }
        // (a list's own filters: icon buttons with no colour change and no turn - HUD_ContactList's five at 0x4CF96C .. 0x4CFB20, the
        // inventory's Filter_* at 0x478BA2 .. 0x478D5D - so lit and pulsing, never turning)
        for (size_t l = 0; l < windows[i].lists.size(); ++l)
            for (size_t j = 0; j < windows[i].lists[l].tabs.size(); ++j)
            {
                WinTab& b = windows[i].lists[l].tabs[j];
                b.hand = !resting && at.part == kPartFilter && at.window == static_cast<int>(i) && at.at == static_cast<int>(l) && at.index == static_cast<int>(j);
                b.pulse = TabPulses(b.hand, b.on, !b.icon.empty()) ? phase : -1;
            }
    }
    k.turns.swap(next);
}
template <class T> uint64_t WinKeyOf(const T& x, bool rows = true, bool sides = true, int unmarked = 0, bool shares = true)
{
    WinHash v;
    v.rows = rows, v.sides = sides, v.unmarked = unmarked, v.shares = shares;
    Fields(v, const_cast<T&>(x)); // (the walk only reads)
    return v.h.h;
}
} // namespace h2
