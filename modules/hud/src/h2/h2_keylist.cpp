// A list of one-line rows (h2_window.h WinList::slim; the bindings screen, OW 2347 "Names below"): a name, what is to be said of it after it,
// and at its right end the buttons it stands on (kCellKeys) or a value between its two arrows (kCellPick); the sections' words between
// them, a line high and never in hand. Its rows are of two heights, so a row's place is its own box (WinListLay::at), and only whole rows
// stand. Its head, its foot and its bar are every list's (h2_list.cpp).
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#include "h2_buttons.h"
#include "h2_winkit.h"
#include "ui/options_rules.h" // (TopFor: the classic options page's list stands by it too)

#include <cmath>

namespace h2
{
namespace
{
// (u)
constexpr float kRowAir = 16, kHeadAir = 12;                  // a row's room over its highest chip, a section's over its word
constexpr float kPlatePad = 6, kKeyGap = 10, kHowGap = 6;     // round a chip, between two, between HOLD and its chip
constexpr float kEndGap = 5, kNameGap = 14, kMarkR = 5.5f;    // the last plate to the row's end; the name to what is said of it; its mark
constexpr float kNameIn = 5;                                  // the name's room over every list's words, its cell's cut counted
constexpr float kArrow = 8,kArrowRoom = 26;                  // a value's arrow, and the room a press on it has
constexpr int kSlimHead = 70, kSlimRow = 72; // (kept pieces' numbers, beside h2_list.cpp's)

constexpr float kResetR = 8, kResetRoom = 16; // the sign that puts a row back (WinMark kMarkResets), and the room a press on it has either side of its middle

const WinCell* CellOf(const WinRow& r, int kind)
{
    for (const WinCell& c : r.cells)
        if (c.kind == kind)
            return &c;
    return nullptr;
}
} // namespace
// a button's chip, where a stick and its click stand in one list: the click is a full disc, its letter dark (OW 2347's picture; every
// other place draws both as the one outline, h2_buttons.h, and has no need to tell them apart)
float BindKey(Painter& q, const FrameIn& in, const Model& m, const Binding& b, float x, float mid)
{
    const float w = WinKey(q, in, m, b, 0, 0, false);
    if (!b.glyph.Has() || (b.glyph.v != buttons::kL3 && b.glyph.v != buttons::kR3))
        return WinKey(q, in, m, b, x, mid, true);
    const float r = w / 2 - std::max(1.0f, roundf(q.SignH() / 24));
    std::vector<P> disc;
    constexpr int n = 32;
    for (int i = 0; i < n; ++i)
        disc.push_back({x + w / 2 + r * cosf(6.2831853f * static_cast<float>(i) / n), mid + r * sinf(6.2831853f * static_cast<float>(i) / n)});
    q.Fill(disc, kColWhite, 0, 0.95f, q.Out().v[kLInk]);
    const wchar_t* const word = b.glyph.v == buttons::kL3 ? L"L" : L"R";
    float top = 0, foot = 0;
    RoleAs vo(q, kRoleListRow);
    const float px = q.LabelPx(), y = q.InkRows(L"H", px, top, foot) ? mid - (top + foot) / 2 : mid - q.LineHeight(px) / 2;
    q.WordIn(0x060A14, false, x + w / 2, y, word, px, "ma");
    return w;
}
namespace
{
float HeadHigh(const WinSizes& z) { return roundf(z.labelLine + kHeadAir * z.u); }
float HighOf(Painter& p, const WinSizes& z, const WinRow& r) { return r.head ? HeadHigh(z) : SlimRow(p, z); }

// where a row's buttons stand, from its right end: each chip's plate, HOLD or DOUBLE TAP before it, and on the row in hand the "+" last.
// More of them than have room: those round the one in hand, `more` said before them
struct KeysAt
{
    struct One
    {
        Box4 plate;
        float how = 0; // where its word starts
        int of = 0;
    };
    std::vector<One> keys;
    Box4 plus;
    float x0 = 0; // where they begin
    int more = 0;
};
KeysAt PlaceKeys(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const WinCell& c, bool hand, float left, float right, float h)
{
    KeysAt o;
    const float u = z.u, half = roundf(p.SignH() / 2 + 4 * u), y0 = roundf(h / 2) - half, y1 = y0 + 2 * half;
    const int n = static_cast<int>(c.keys.size());
    std::vector<float> plate, how;
    for (const WinKeyMark& k : c.keys)
    {
        plate.push_back(ceilf(WinKey(p, in, m, k.key, 0, 0, false) + 2 * kPlatePad * u));
        how.push_back(k.how.empty() ? 0 : ceilf(WinWidth(p, kRoleListRow, k.how, z.label) + kHowGap * u));
    }
    float x = right - kEndGap * u;
    const bool adds = hand && (c.most <= 0 || n < static_cast<int>(c.most)); // (it can have one more)
    if (adds)
        o.plus = {roundf(x) - 2 * half, y0, roundf(x), y1}, x = o.plus.x0 - kKeyGap * u;
    const float room = x - left;
    int a = std::clamp(c.lit, 0, std::max(0, n - 1)), b = a; // (the run that stands: from the one in hand, its neighbours while they have room)
    const auto wide = [&](int i) { return plate[static_cast<size_t>(i)] + how[static_cast<size_t>(i)]; };
    float sum = n ? wide(a) : 0;
    const auto take = [&](int i) {
        if (i < 0 || i >= n || sum + kKeyGap * u + wide(i) > room)
            return false;
        return sum += kKeyGap * u + wide(i), true;
    };
    while (n && (take(a - 1) ? (--a, true) : take(b + 1) ? (++b, true) : false))
        ;
    o.more = n ? n - (b - a + 1) : 0;
    for (int i = b; n && i >= a; --i)
    {
        KeysAt::One k;
        k.plate = {roundf(x - plate[static_cast<size_t>(i)]), y0, roundf(x), y1}, k.how = k.plate.x0 - how[static_cast<size_t>(i)], k.of = i;
        x = k.how - kKeyGap * u, o.keys.insert(o.keys.begin(), k);
    }
    o.x0 = n ? o.keys.front().how : adds ? o.plus.x0 : x;
    return o;
}
// a value between its arrows: as wide as the most letters it may have (WinCell::most), so no value moves them
struct PickAt
{
    Box4 arrow[2];
    float mid = 0, x0 = 0;
};
float PickWide(Painter& p, const WinSizes& z, const WinCell& c) { return ceilf(std::max(WinWidth(p, kRoleListRow, c.text.s, z.name), WinChars(p, kRoleListRow, z.name, c.most)) + 2 * kArrowRoom * z.u); }
PickAt PlacePick(Painter& p, const WinSizes& z, const WinCell& c, float right, float h)
{
    PickAt o;
    const float w = PickWide(p, z, c), room = roundf(kArrowRoom * z.u);
    o.x0 = roundf(right - w), o.mid = roundf(right - w / 2);
    o.arrow[0] = {o.x0, 0, o.x0 + room, h}, o.arrow[1] = {roundf(right) - room, 0, roundf(right), h};
    return o;
}
void Arrow(Painter& q, const Box4& t, bool to, float mid, float u, int fam, float a)
{
    const float cx = roundf((t.x0 + t.x1) / 2), s = (to ? 1.0f : -1.0f) * kArrow * u / 2;
    q.Fill({{cx - s, mid - kArrow * 0.7f * u}, {cx + s, mid}, {cx - s, mid + kArrow * 0.7f * u}}, fam, 0, a, q.Out().v[kLInk]);
}
float ResetRoom(float u) { return std::max(8.0f, kResetRoom * u); }
// The sign that puts a row back as it came: an arrow round, against the clock. `lit`: the pointer on it
void ResetSign(Painter& q, float x, float mid, float u, bool lit)
{
    constexpr int kParts = 24;
    constexpr float kFrom = 3.6652f, kRound = 4.8869f; // (from the lower left round to the upper left: 210 degrees on by 280)
    std::vector<V>& ink = q.Out().v[kLInk];
    const float r = kResetR * u, t = std::max(0.8f, 1.1f * u), room = ResetRoom(u);
    if (lit)
        CutRim(q, {x - room, mid - room, x + room, mid + room}, 5 * u, std::max(1.0f, roundf(u)), kFamGroup, 1, kLInk);
    const auto on = [&](float a, float far) { return P{x + far * cosf(a), mid - far * sinf(a)}; };
    for (int i = 0; i < kParts; ++i)
    {
        const float a = kFrom + kRound * static_cast<float>(i) / kParts, b = kFrom + kRound * static_cast<float>(i + 1) / kParts;
        q.Fill({on(a, r - t), on(a, r + t), on(b, r + t), on(b, r - t)}, lit ? static_cast<int>(kColWhite) : static_cast<int>(kFamGroup), 0, 0.95f, ink);
    }
    const float e = kFrom + kRound, head = 7 * u;
    const P at = on(e, r);
    q.Fill({on(e, r - 0.7f * head), {at.x - head * sinf(e), at.y - head * cosf(e)}, on(e, r + 0.7f * head)}, lit ? static_cast<int>(kColWhite) : static_cast<int>(kFamGroup), 0, 0.95f, ink);
}
// what a setting stands on (kCellSet): its word ends where every row's does; past it the room of the arrow on, which a box or the mark of an
// action has too; the arrow back before the word, or before the bar
struct SetAt
{
    Box4 arrow[2], bar, box;
    float word = 0, x0 = 0; // where its word ends; where all of it begins
};
bool Steps(const WinCell& c) { return c.caret == kSetWords || c.caret == kSetMeter; }
SetAt PlaceSet(Painter& p, const WinSizes& z, const WinCell& c, float right, float h)
{
    constexpr float kBoxSide = 15;
    SetAt o;
    const float u = z.u, room = roundf(kArrowRoom * u), mid = roundf(h / 2), wide = ceilf(WinWidth(p, kRoleListRow, c.text.s, z.name));
    const float edge = roundf(right);
    o.word = edge - room;
    o.arrow[1] = {edge - room, 0, edge, h};
    const float side = roundf(kBoxSide * u), bx = edge - roundf((room + side) / 2);
    o.box = {bx, mid - roundf(side / 2), bx + side, mid - roundf(side / 2) + side};
    if (c.caret == kSetMeter)
    {
        const float half = std::max(6.0f, roundf(13 * u)); // (its handle's)
        o.bar = {o.word - roundf(kSetBarU * u), mid - half, o.word, mid + half};
        o.arrow[0] = {o.bar.x0 - room, 0, o.bar.x0, h}, o.word = o.arrow[0].x0;
        o.x0 = o.word - wide;
    }
    else
        o.arrow[0] = {o.word - wide - room, 0, o.word - wide, h}, o.x0 = o.word - wide - (Steps(c) ? room : 0);
    return o;
}
// A BAR TO DRAG (the maintainer, 21 Dec 2026: "[X=====......X]"): its track dark from end to end between its two end posts, what is filled of it bright,
// and at the value a handle that stands over it. `lit`: the pointer on it (1), held (2)
void PaintSetBar(Painter& q, const WinSizes& z, const Box4& b, float share, bool hand, bool off, int lit)
{
    const float u = z.u, t = std::max(1.0f, roundf(u)), mid = (b.y0 + b.y1) / 2, a = off ? 0.4f : 1.0f;
    const float low = std::max(2.0f, roundf(4 * u)), post = std::max(3.0f, roundf(8 * u)), half = roundf(kSetHandleU * u / 2), x = roundf(SetHandleMid(b.x0, b.x1, share));
    const int fam = hand ? static_cast<int>(kFamGroup) : static_cast<int>(kFamFrame), ink = kLInk;
    std::vector<V>& to = q.Out().v[ink];
    const auto box = [&](float x0, float y0, float x1, float y1, int of, float white, float v) { q.Fill({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, of, white, v, to); };
    box(b.x0, mid - low, b.x1, mid + low, kColBlack, 0, 0.7f * a);
    for (const float y : {mid - low, mid + low - t}) // (its two sides, all of its way)
        box(b.x0, y, b.x1, y + t, fam, 0.35f, 0.75f * a);
    if (x - half > b.x0)
        box(b.x0 + t, mid - low + t, x - half, mid + low - t, fam, hand ? 0.0f : 0.45f, 0.95f * a);
    for (const float px : {b.x0, b.x1 - 2 * t})
        box(px, mid - post, px + 2 * t, mid + post, fam, 0.5f, a);
    if (off)
        return;
    // (dark round it, so it stands off the track; two dark lines down it: a thing to take hold of)
    const Box4 k{x - half, b.y0, x + half, b.y1};
    q.Fill(q.CutBox(k.x0 - t, k.y0 - t, k.x1 + t, k.y1 + t, 3 * u + t), kColBlack, 0, 0.8f, to);
    q.Fill(q.CutBox(k.x0, k.y0, k.x1, k.y1, 3 * u), lit ? static_cast<int>(kColWhite) : hand ? static_cast<int>(kFamGroup) : static_cast<int>(kFamFrame), lit || hand ? 0.0f : 0.7f, 1, to);
    for (const float dx : {-roundf(2 * u), roundf(2 * u)})
        box(x + dx - t / 2, k.y0 + roundf(6 * u), x + dx + t / 2, k.y1 - roundf(6 * u), kColBlack, 0, 0.75f);
    if (lit == 2) // (held: its rim in the hand's yellow)
        CutRim(q, k, 3 * u, std::max(t, roundf(2 * u)), kFamGroup, 1, ink);
}
void PaintSet(Painter& q, const WinSizes& z, const WinCell& c, const SetAt& at, float mid, bool hand, bool off, int lit)
{
    const float u = z.u, t = std::max(1.0f, roundf(u)), a = off ? 0.4f : 0.95f;
    const int fam = hand ? static_cast<int>(kFamGroup) : static_cast<int>(kColWhite);
    if (hand && !off && Steps(c))
        Arrow(q, at.arrow[0], false, mid, u, fam, a), Arrow(q, at.arrow[1], true, mid, u, fam, a);
    if (c.caret == kSetGoes)
        Arrow(q, at.arrow[1], true, mid, u, fam, a);
    if (c.caret == kSetOff || c.caret == kSetOn)
    {
        const Box4& b = at.box;
        CutRim(q, b, 3 * u, t, fam, a, kLInk);
        if (c.caret == kSetOn) // (the tick: two strokes)
        {
            const float w = b.x1 - b.x0, s = std::max(1.5f, 1.3f * u), x0 = b.x0 + 0.22f * w, y0 = b.y0 + 0.52f * w, x1 = b.x0 + 0.43f * w, y1 = b.y0 + 0.74f * w, x2 = b.x0 + 0.8f * w, y2 = b.y0 + 0.27f * w;
            q.Fill({{x0, y0 - s}, {x1, y1 - s}, {x1, y1 + s}, {x0, y0 + s}}, fam, 0, a, q.Out().v[kLInk]);
            q.Fill({{x1, y1 - s}, {x2, y2 - s}, {x2, y2 + s}, {x1, y1 + s}}, fam, 0, a, q.Out().v[kLInk]);
        }
    }
    if (c.caret == kSetMeter)
        PaintSetBar(q, z, at.bar, c.share, hand, off, lit);
    WinSay(q, z, kRoleListRow, at.word, mid, WinText{c.text.s, off ? static_cast<int>(kToneQuiet) : hand ? static_cast<int>(kToneFocus) : c.text.tone}, z.name, 1);
}
} // namespace

float SlimRow(Painter& p, const WinSizes& z) { return roundf(std::max(z.nameLine, p.SignH()) + kRowAir * z.u); }
// (its words alone: how wide its buttons are is the page's to ask for, WinPane::chars)
float SlimNeed(Painter& p, const WinSizes& z, const WinList& l)
{
    float most = 0;
    for (const WinRow& r : l.rows)
    {
        const WinCell *pick = CellOf(r, kCellPick), *set = CellOf(r, kCellSet);
        const float sub = WinWidth(p, kRoleListRow, r.sub.s, z.label);
        most = std::max(most, WinWidth(p, kRoleListRow, r.name.s, z.name) + (sub > 0 ? sub + 2 * kNameGap * z.u : 0) + (pick ? kNameGap * z.u + PickWide(p, z, *pick) : 0) +
                                  (set ? kNameGap * z.u - PlaceSet(p, z, *set, 0, 0).x0 : 0));
    }
    return most;
}

float SlimTop(Painter& p, const WinSizes& z, const WinList& l, float down)
{
    return static_cast<float>(optrules::TopFor(l.focus, down, [&](int i) { return HighOf(p, z, l.rows[static_cast<size_t>(i)]); }));
}

// which rows stand from y to y1, each with its box: whole ones alone. It follows the row in hand (WinList::scroll under 0) with a row of lead
// at either side, a section's word counted with the row under it; under -1, the mouse's, with none: what is pointed at stands already
void LaySlim(Painter& p, const WinSizes& z, const WinList& l, const Box4& in, float y, float y1, float held, WinListLay& a)
{
    const int n = static_cast<int>(l.rows.size());
    a.row = SlimRow(p, z), a.at.assign(l.rows.size(), Box4());
    const float room = y1 - y;
    // (how many stand from `from` on)
    const auto fits = [&](int from) {
        float h = 0;
        int i = from;
        for (; i < n; ++i)
            if (h += HighOf(p, z, l.rows[static_cast<size_t>(i)]); h > room + 0.5f)
                break;
        return i - from;
    };
    int last = n ? n - 1 : 0; // (the first of those the end of the list stands with)
    for (float h = n ? HighOf(p, z, l.rows.back()) : 0; last > 0 && (h += HighOf(p, z, l.rows[static_cast<size_t>(last - 1)])) <= room + 0.5f;)
        --last;
    int first = static_cast<int>(roundf(l.scroll < 0 ? held : l.scroll));
    if (l.scroll < 0 && l.focus >= 0 && l.focus < n)
    {
        const int lead = l.scroll < -1 ? 0 : 1;
        int lo = std::max(0, l.focus - lead), hi = std::min(n - 1, l.focus + lead);
        while (lead && lo > 0 && l.rows[static_cast<size_t>(lo)].head && l.focus - lo < 2) // (the row before a section's word, as long as both have room)
            --lo;
        while (lead && hi < n - 1 && l.rows[static_cast<size_t>(hi)].head)
            ++hi;
        first = std::min(first, lo);
        while (first < l.focus && first + fits(first) <= hi)
            ++first;
    }
    first = std::clamp(first, 0, last);
    a.last = static_cast<float>(last), a.first = static_cast<float>(first), a.shown = std::max(1, fits(first)); // (a section's word may stand last, its rows to come: it says that the list goes on)
    const float top = y;
    for (int i = first; i < std::min(n, first + a.shown); ++i)
    {
        const float h = HighOf(p, z, l.rows[static_cast<size_t>(i)]);
        a.at[static_cast<size_t>(i)] = {in.x0, y, in.x1, y + h}, y += h;
    }
    a.rows = {in.x0, top, in.x1, y};
}

void PaintSlimRows(Ctx& c, const WinSizes& z, const WinList& l, const WinListLay& a, const Box4& in, std::vector<WinCellAt>& cells, int pointed, bool pressing)
{
    const float u = z.u, w = in.x1 - in.x0, right = a.right - in.x0;
    const int family = c.m.input.family.Has() ? c.m.input.family.v : 0;
    for (size_t i = 0; i < l.rows.size() && i < a.at.size(); ++i)
    {
        const WinRow& r = l.rows[i];
        const Box4& b = a.at[i];
        const float h = b.y1 - b.y0, mid = roundf(h / 2);
        if (!(h > 0))
            continue;
        const float tier = l.resting || (l.alone && static_cast<int>(i) != l.focus) ? z.k.restDim : 1;
        Hash of;
        of.I(static_cast<int64_t>(LookKey(z.k))).F(u).F(w).F(h).F(tier);
        if (r.head)
        {
            of.I(kSlimHead).S(r.name.s).S(r.sub.s);
            Kept(c, of.h, w, h, b.x0, b.y0, a.rows, [&](Painter& q) {
                const Dimmed dim(q, tier);
                const float y = h - z.labelLine / 2 - 3 * u, x = 10 * u, end = x + WinSay(q, z, kRoleMeterLabel, x, y, WinText{r.name.s, kToneQuiet}, z.label, -1);
                const float side = right + kCellCut * u, sub = r.sub.s.empty() ? 0 : WinSay(q, z, kRoleMeterLabel, side, y, WinText{r.sub.s, kToneQuiet}, z.label, 1) + 12 * u;
                WinRule(q, end + 12 * u, side - sub, y);
            });
            continue;
        }
        const bool hand = static_cast<int>(i) == l.focus && !l.resting;
        PaintRowCell(c, z, l, static_cast<int>(i), b.x0, b.y0, w, h, a.rows, tier < 1);
        const WinCell* const keys = CellOf(r, kCellKeys);
        const WinCell* const pick = CellOf(r, kCellPick);
        const WinCell* const set = CellOf(r, kCellSet);
        const float x0 = a.wordsX - in.x0 + kNameIn * u, name = WinWidth(c.p, kRoleListRow, r.name.s, z.name);
        const bool mark = (r.marks & kMarkChanged) != 0, resets = mark && hand && (r.marks & kMarkResets);
        const float markX = x0 + name + (kNameGap + kMarkR) * u;
        KeysAt at;
        PickAt value;
        if (keys)
            at = PlaceKeys(c.p, c.in, c.m, z, *keys, hand, x0 + name + (mark ? (kNameGap + 2 * kMarkR) * u : 0) + kNameGap * u, right, h);
        if (pick)
            value = PlacePick(c.p, z, *pick, right, h);
        const SetAt stands = set ? PlaceSet(c.p, z, *set, right, h) : SetAt();
        const float free = (keys ? at.x0 : pick ? value.x0 : set ? stands.x0 : right) - kNameGap * u - (at.more ? 34 * u : 0);
        Hash k = of;
        const int lit = set && set->caret == kSetMeter && pointed == SlimIndex(static_cast<int>(i), 2) ? (pressing ? 2 : 1) : 0;
        const bool resetLit = resets && pointed == SlimIndex(static_cast<int>(i), kSlimReset);
        k.I(kSlimRow).I(static_cast<int64_t>(WinKeyOf(r))).I(hand).I(family).F(x0).F(right).I(lit).I(resetLit);
        Kept(c, k.h, w, h, b.x0, b.y0, a.rows, [&](Painter& q) {
            const Dimmed dim(q, tier);
            const InPlate plate(q, z, h);
            const bool off =(r.marks & kMarkLocked) != 0;
            float x = x0 + WinSay(q, z, kRoleListRow, x0, mid, WinText{r.name.s, hand ? static_cast<int>(kToneFocus) : off ? static_cast<int>(kToneQuiet) : r.name.tone}, z.name, -1);
            if (mark)
            {
                resets ? ResetSign(q, markX, mid, u, resetLit) : Diamond(q, markX, mid, kMarkR * u, kColWhite);
                x = markX + kMarkR * u - 5 * u;
            }
            if (!r.sub.s.empty() && x + kNameGap * u + WinWidth(q, kRoleListRow, r.sub.s, z.label) <= free) // (whole, or its mark alone)
                WinSay(q, z, kRoleListRow, x + kNameGap * u, mid, r.sub, z.label, -1);
            if (pick)
            {
                for (const bool to : {false, true}) // (the two ways it goes)
                    Arrow(q, value.arrow[to], to, mid, u, hand ? static_cast<int>(kFamGroup) : static_cast<int>(kColWhite), off ? 0.4f : 0.95f);
                WinSay(q, z, kRoleListRow, value.mid, mid, WinText{pick->text.s, off ? static_cast<int>(kToneQuiet) : pick->text.tone}, z.name, 0);
            }
            if (set)
                PaintSet(q, z, *set, stands, mid, hand, off, lit);
            if (!keys)
                return;
            const float line = std::max(1.0f, roundf(1.4f * u));
            const auto waits = [&](const Box4& t) { // (the cell that waits for a button: filled)
                q.Fill(q.CutBox(t.x0, t.y0, t.x1, t.y1, 6 * u), kFamGroup, 0, 1, q.Out().v[kLInk]);
                const float s = std::max(2.0f, roundf(3.2f * u)), cx = roundf((t.x0 + t.x1) / 2);
                for (const float dx : {-7 * u, 0.0f, 7 * u})
                    q.Fill({{cx + dx - s / 2, mid - s / 2}, {cx + dx + s / 2, mid - s / 2}, {cx + dx + s / 2, mid + s / 2}, {cx + dx - s / 2, mid + s / 2}}, kColBlack, 0, 1, q.Out().v[kLWords]);
            };
            if (at.more)
                WinSay(q, z, kRoleMeterFigure, at.x0 - 6 * u, mid, WinText{L"+" + std::to_wstring(at.more), kToneQuiet}, z.label, 1);
            for (const KeysAt::One& o : at.keys)
            {
                const WinKeyMark& key = keys->keys[static_cast<size_t>(o.of)];
                const bool lit = hand && keys->lit == o.of;
                if (!key.how.empty())
                    WinSay(q, z, kRoleListRow, o.how, mid, WinText{key.how, hand ? static_cast<int>(kToneWord) : static_cast<int>(kToneQuiet)}, z.label, -1);
                if (lit && keys->asks)
                {
                    waits(o.plate);
                    continue;
                }
                if (lit) // (on the row's own ground, as the row on its neighbours': h2_winkit.h InHand)
                    CutRim(q, o.plate, 6 * u, line, kFamGroup, 1, kLInk);
                // (its shape's light over the row's plate, which lies over the light of the panel behind it)
                std::vector<V>&under = q.Out().v[kLLight], &over = q.Out().v[kLCells];
                const auto from = static_cast<std::ptrdiff_t>(under.size());
                BindKey(q, c.in, c.m, key.key, o.plate.x0 + kPlatePad * u, mid);
                over.insert(over.end(), under.begin() + from, under.end()), under.erase(under.begin() + from, under.end());
            }
            if (at.plus.x1 <= at.plus.x0)
                return;
            const bool lit = keys->lit == static_cast<int>(keys->keys.size());
            if (lit && keys->asks)
                return waits(at.plus);
            CutRim(q, at.plus, 6 * u, lit ? line : std::max(1.0f, roundf(u)), kFamGroup, lit ? 1.0f : 0.5f, kLInk);
            const float cx = roundf((at.plus.x0 + at.plus.x1) / 2), s = 6 * u, t = std::max(1.0f, roundf(u));
            q.Fill({{cx - s, mid - t}, {cx + s, mid - t}, {cx + s, mid + t}, {cx - s, mid + t}}, kColWhite, 0, lit ? 1.0f : 0.8f, q.Out().v[kLInk]);
            q.Fill({{cx - t, mid - s}, {cx + t, mid - s}, {cx + t, mid + s}, {cx - t, mid + s}}, kColWhite, 0, lit ? 1.0f : 0.8f, q.Out().v[kLInk]);
        });
        // what a press on a piece of it means
        const auto spot = [&](const Box4& t, int cell) { cells.push_back({static_cast<int>(i), cell, {b.x0 + t.x0, b.y0 + t.y0, b.x0 + t.x1, b.y0 + t.y1}}); };
        for (const KeysAt::One& o : at.keys)
            spot({o.how, 0, o.plate.x1, h}, o.of);
        if (keys && at.plus.x1 > at.plus.x0)
            spot({at.plus.x0, 0, at.plus.x1, h}, static_cast<int>(keys->keys.size()));
        if (pick)
            spot(value.arrow[0], 0), spot(value.arrow[1], 1);
        if (set && hand && Steps(*set))
            spot(stands.arrow[0], 0), spot(stands.arrow[1], 1);
        if (set && set->caret == kSetMeter)
            spot({stands.bar.x0, 0, stands.bar.x1, h}, 2);
        if (resets)
            spot({markX - ResetRoom(u), 0, markX + ResetRoom(u), h}, kSlimReset);
    }
}
} // namespace h2
