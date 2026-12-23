// HUD 2's list (plan_050 unit 13; h2_window.h WinList): its head, its rows of two lines - each a kept sub-block of its own
// (h2_kinds.h Kept): keyed by what it says, moved by the scroll and cut at the list's box - the row in hand, the bar that
// says where it stands, and the line said when it has none.
#include "h2_winkit.h"

#include <cstring>

namespace h2
{
namespace
{
constexpr float kWordGap = 10; // between two words of a line (u)

// AN ENTRY'S PLATE inside its row, `w` x `h`, whole px: the one place it is said where it stands (WinSizes::plateGap: the gap to the next is the
// row's own, half of it over the plate and the rest under it). Left of it the lane of the bar of the one in hand, right of it the position bar's
// (PlateEnd)
Box4 CellBox(const WinSizes& z, float w, float h)
{
    const float over = floorf(z.plateGap / 2);
    return {z.plateX, over, PlateEnd(z, w), h - (z.plateGap - over)};
}
// where its words start and end in a row `w` wide
float WordsFrom(const WinSizes& z) { return z.plateX + z.plateSide; }
float WordsEnd(const WinSizes& z, float w) { return PlateEnd(z, w) - std::max(z.plateSide, kCellCut * z.u); }
// ---- a table's columns (WinList::cols)
constexpr float kColGap = 18, kSortRoom = 18; // between two; a head's arrow with its room, kept in each whether it stands there or not (u)
float HeadWide(Painter& p, const WinSizes& z, const WinCol& c) { return WinWidth(p, kRoleMeterLabel, c.word, z.label) + kSortRoom * z.u; }
std::vector<float> ColsLeast(Painter& p, const WinSizes& z, const WinList& l)
{
    std::vector<float> w;
    const float digit = WinWidth(p, kRoleListRow, L"0000000000", z.name) / 10; // (the cells are addresses, counts, versions: digits, wider than letters)
    for (const WinCol& c : l.cols)
        w.push_back(ceilf(std::max({HeadWide(p, z, c), WinChars(p, kRoleListRow, z.name, c.chars), w.empty() ? 0.0f : c.chars * digit})) + 1);
    return w;
}
// (a head's own box in its column `b`: what the hand and the pointer mark)
Box4 HeadBox(Painter& p, const WinSizes& z, const WinCol& c, const Box4& b)
{
    return {roundf(b.x0 - 6 * z.u), b.y0 + 1, roundf(std::min(b.x1, b.x0 + HeadWide(p, z, c)) + 2 * z.u), b.y1 - 1};
}
// (between `x0` and `x1`, their heads' line from `y0` to `y1`: the first takes what is free; no room for all, each narrower by its own share)
std::vector<Box4> TableCols(Painter& p, const WinSizes& z, const WinList& l, float x0, float x1, float y0, float y1)
{
    std::vector<float> w = ColsLeast(p, z, l);
    const float gap = roundf(kColGap * z.u), room = x1 - x0 - gap * static_cast<float>(w.size() - 1);
    float sum = 0;
    for (const float x : w)
        sum += x;
    if (room > 0 && sum > room)
        for (float& x : w)
            x = floorf(x * room / sum);
    else if (room > sum)
        w[0] += floorf(room - sum);
    std::vector<Box4> at;
    for (const float x : w)
        at.push_back({roundf(x0), y0, roundf(x0) + x, y1}), x0 += x + gap;
    return at;
}
constexpr float kMeterW = 40; // a meter cell's bar (u)
// a row's cell (h2_window.h WinCell), as wide as it stands; and all of them, a word's gap between two
float CellW(Painter& p, const WinSizes& z, const WinCell& c)
{
    const float w = WinWidth(p, kRoleListRow, c.text.s, z.name);
    return c.kind == kCellMeter ? (w > 0 ? w + kWordGap * z.u / 2 : 0) + kMeterW * z.u : w;
}
float CellsW(Painter& p, const WinSizes& z, const WinRow& r)
{
    float all = 0;
    for (const WinCell& c : r.cells)
        if (const float w = CellW(p, z, c); w > 0)
            all += (all > 0 ? kWordGap * z.u : 0) + w;
    return all;
}
// an empty place (one a pick will go on is that pick's already); one that says what it takes: drawn as a socket
bool Hollow(const WinRow& r) { return (r.marks & (kMarkEmpty | kMarkPicked)) == kMarkEmpty; }
bool Socket(const WinRow& r) { return Hollow(r) && !r.sub.s.empty(); }

// a row's words: its name on the first line; what is left of a name longer than that on the second, at the name's size,
// then `sub`; the number at the second line's right end. The number comes before the name's rest, the name's rest before `sub`
// where it then stands whole; a sentence too long for both lines is cut, its `sub` beside it. `less`: how much of the first line's right end is another thing's
struct RowSaid // ... broken and cut for their room
{
    WinText name, sub;
    std::wstring rest;
    std::vector<std::wstring> more; // (WinList::nameLines, RowsSay::lines: its lines after the first, the last of them the one `m2` says)
    std::vector<std::wstring> over; // (RowsSay::lines) the lines of `sub` before its last, over `m2`
    bool under = false;             // (... its `sub` on a line of its own under them)
    bool bare = false;              // its cells are not said: why it cannot be had has their place
    float nameTier = 1, tier = 1;
    float m1 = 0, m2 = 0; // the two lines' middles
    float marks = 0;      // (RowsSay::lines) the middle of the line its marks stand on, where that is not the first
    bool operator==(const RowSaid& o) const { return name.s == o.name.s && rest == o.rest && more == o.more && over == o.over && sub.s == o.sub.s; } // (of one row)
    Hash& Into(Hash& k) const
    {
        k.S(name.s).S(rest).S(sub.s).I(under ? 1 : 0).I(bare ? 1 : 0);
        for (const std::vector<std::wstring>* of : {&more, &over})
            for (const std::wstring& s : *of)
                k.S(s);
        return k;
    }
};
// where each sentence of `s` ends (past its mark): a '.', '!', '?' or an ellipsis with a space or nothing after it, the marks and quotes after it its own;
// never after a title ("Mr.", "Dr."): a capital and at most two letters before the point
std::vector<size_t> Sentences(const std::wstring& s)
{
    std::vector<size_t> ends;
    for (size_t i = 0; i < s.size(); ++i)
    {
        if (!wcschr(L".!?\x2026", s[i]))
            continue;
        size_t from = i, to = i + 1;
        while (from > 0 && s[from - 1] != L' ')
            --from;
        while (to < s.size() && wcschr(L".!?\x2026\"'\x201D\x2019)", s[to]))
            ++to;
        const bool titled = s[i] == L'.' && to == i + 1 && i - from >= 1 && i - from <= 3 && s[from] >= L'A' && s[from] <= L'Z' && to < s.size();
        if ((to == s.size() || s[to] == L' ') && !titled)
            ends.push_back(to);
        i = to - 1;
    }
    return ends;
}
// a row of a list of sentences (WinList::nameLines), `lines` lines of the name's size: as many whole sentences as stand on them, cut with "..."
// only where the first alone is longer; `sub` after them or on the line under them, where it stands whole
RowSaid SaySentences(Painter& p, const WinSizes& z, const WinRow& r, int lines, float h, float x, float right, float tier)
{
    RowSaid o;
    o.name = WordsAs(L"", r.name), o.tier = o.nameTier = tier;
    const float room = right - x;
    std::vector<std::wstring> ls = WinWrap(p, kRoleListRow, r.name.s, z.name, room);
    if (static_cast<int>(ls.size()) > lines)
    {
        ls.clear();
        for (const size_t end : Sentences(r.name.s))
        {
            std::vector<std::wstring> with = WinWrap(p, kRoleListRow, r.name.s.substr(0, end), z.name, room);
            if (static_cast<int>(with.size()) > lines)
                break;
            ls = std::move(with);
        }
        if (ls.empty())
            ls = WinWrap(p, kRoleListRow, r.name.s, z.name, room, lines);
    }
    const int n = std::max(1, static_cast<int>(ls.size()));
    const float subW = WinWidth(p, kRoleListRow, r.sub.s, z.label), gap = kWordGap * z.u;
    o.under = subW > 0 && n < lines && subW <= room;
    if (o.under || (subW > 0 && !ls.empty() && WinWidth(p, kRoleListRow, ls.back(), z.name) + gap + subW <= room))
        o.sub = r.sub;
    const float span = static_cast<float>(n - 1) * z.nameLine + (o.under ? (z.nameLine + z.labelLine) / 2 : 0);
    // (in the plate's middle, the last line never nearer the foot than an entry's is: some letters hang under it - WinSizes::RowOf)
    o.m1 = std::max(z.mid1, std::min(roundf((h - span) / 2), floorf(h - (z.row - z.mid2) - span))), o.m2 = o.m1 + span;
    if (!ls.empty())
        o.name.s = ls[0];
    for (size_t i = 1; i < ls.size(); ++i)
        o.more.push_back(ls[i]);
    return o;
}
constexpr const wchar_t* kDot = L" \x00B7 "; // (between the parts of a line)
// what a row's second line says, with its `lead` or without
std::wstring SubOf(const WinRow& r, bool lead) { return !lead || r.lead.empty() ? r.sub.s : r.sub.s.empty() ? r.lead : r.lead + kDot + r.sub.s; }
// (`x`, `right`: where they start and end in its block)
// `up`: its value stands on the name's line (WinList::valuesUp), so the name ends before it and `sub` has its own line whole
RowSaid SayRow(Painter& p, const WinSizes& z, const WinRow& r, float x, float right, float tier, bool nameOnly, float less, bool up, bool lead)
{
    // (a socket: what it takes first, as a mounted item's name stands; that it is empty under it)
    const bool socket = Socket(r);
    const std::wstring& name = socket ? r.sub.s : r.name.s;
    const std::wstring sub = socket ? r.name.s : SubOf(r, lead);
    if (socket && !nameOnly) // (in hand its name is at full ink as any other)
        tier *= 0.85f;
    const float gap = kWordGap * z.u;
    RowSaid o;
    o.m1 = z.mid1, o.m2 = z.mid2;
    o.name = WordsAs(name, r.name);
    if ((r.marks & kMarkEmpty) && o.name.tone == kToneWord && !socket)
        o.name.tone = kToneQuiet;
    o.tier = tier, o.nameTier = (r.marks & kMarkLocked) && !nameOnly ? tier * 0.7f : tier;
    const float cellsW = CellsW(p, z, r);
    float valueW = up ? 0 : cellsW;
    less += up && cellsW > 0 ? cellsW + gap : 0;
    float subW = WinWidth(p, kRoleListRow, sub, z.label);
    const bool over = WinWidth(p, kRoleListRow, o.name.s, z.name) > right - x - less;
    const std::vector<std::wstring> whole = over ? WinWrap(p, kRoleListRow, o.name.s, z.name, right - x - less) : std::vector<std::wstring>();
    // (why it cannot be had is no remark: said whole beside the name, its number given up for it)
    if (const float rest = whole.size() == 2 ? WinWidth(p, kRoleListRow, whole[1], z.name) + gap : 0; (r.marks & kMarkLocked) && valueW > 0 && whole.size() <= 2)
        if (subW + gap + valueW > right - x - rest)
            o.bare = true, valueW = 0;
    if (over)
    {
        // (a name that stands whole on two lines without its `sub` comes before it: a name is never cut, OW 2226; the card says the `sub`)
        const float left = whole.size() == 2 ? right - x - (valueW > 0 ? valueW + gap : 0) - WinWidth(p, kRoleListRow, whole[1], z.name) : 0;
        const bool alone = subW > 0 && whole.size() == 2 && left >= 0 && left < subW + gap;
        if (alone)
            subW = 0;
        // (its second line ends before its value and its `sub`)
        const std::vector<std::wstring> ls =WinWrap(p, kRoleListRow, o.name.s, z.name, right - x - less, 2, (valueW > 0 ? valueW + gap : 0) + (subW > 0 ? subW + gap : 0) - less);
        if (ls.size() > 1)
            o.name.s = ls[0], o.rest = ls[1];
    }
    const float at = o.rest.empty() ? x : x + WinWidth(p, kRoleListRow, o.rest, z.name) + gap;
    o.sub = WordsAs(subW > 0 ? WinFit(p, kRoleListRow, sub, z.label, right - at - (valueW > 0 ? valueW + gap : 0)) : std::wstring(), r.sub);
    if (o.rest.empty() && sub.empty() && !(cellsW > 0)) // (a lone line, nothing at its row's second: in the row's middle)
        o.m1 = roundf(z.row / 2);
    return o;
}
// ... on as many lines as it needs (RowsSay::lines): its name whole, under it `sub`, broken between its parts first, its cells at the last line's end
RowSaid SayLines(Painter& p, const WinSizes& z, const WinRow& r, float h, float x, float right, float tier, bool nameOnly, float less, bool up, bool lead, int* lines = nullptr)
{
    const bool socket = Socket(r);
    const std::wstring sub = socket ? r.name.s : SubOf(r, lead);
    const float gap = kWordGap * z.u, room = right - x, cellsW = CellsW(p, z, r), end = !up && cellsW > 0 ? cellsW + gap : 0;
    RowSaid o = SayRow(p, z, r, x, right, tier, nameOnly, less, up, lead); // (its inks)
    const std::wstring& name = socket ? r.sub.s : r.name.s;
    const float first = room - (up && cellsW > 0 ? cellsW + gap : 0);
    std::vector<std::wstring> names, subs;
    const auto wide = [&](const std::wstring& s) { return WinWidth(p, kRoleListRow, s, z.label); };
    for (size_t at = 0; !sub.empty() && at <= sub.size();)
    {
        const size_t dot = std::min(sub.find(kDot, at), sub.size());
        const std::wstring part = sub.substr(at, dot - at);
        at = dot + 3;
        if (!subs.empty() && wide(subs.back() + kDot + part) <= room)
            subs.back() += kDot + part;
        else
            for (const std::wstring& s : WinWrap(p, kRoleListRow, part, z.label, room))
                subs.push_back(s);
    }
    if (end > 0 && (subs.empty() || wide(subs.back()) + end > room)) // (the cells: beside the last part, or on a line of their own)
    {
        const size_t dot = subs.empty() ? std::wstring::npos : subs.back().rfind(kDot);
        const std::wstring last = dot == std::wstring::npos ? std::wstring() : subs.back().substr(dot + 3);
        const bool fits = !last.empty() && wide(last) + end <= room;
        if (fits)
            subs.back().resize(dot);
        subs.push_back(fits ? last : std::wstring());
    }
    // (its marks beside the name, or - where they alone would break it - beside what is under it)
    const bool under = less > 0 && subs.size() > 1 && WinWidth(p, kRoleListRow, name, z.name) <= first && wide(subs[0]) + gap + less <= room;
    names = WordLines(p, {kRoleListRow}, name, z.name, first - (under ? 0 : less), room);
    const int n = std::max(1, static_cast<int>(names.size())), k = static_cast<int>(subs.size());
    if (lines)
        *lines = n + k;
    const float span = static_cast<float>(n - 1) * z.nameLine + (k ? (z.nameLine + z.labelLine) / 2 + static_cast<float>(k - 1) * z.labelLine : 0);
    o.m1 = std::max(z.mid1, std::min(roundf((h - span) / 2), floorf(h - (z.row - z.mid2) - span))), o.m2 = o.m1 + span;
    o.marks = under ? o.m2 - static_cast<float>(k - 1) * z.labelLine : 0;
    o.name.s = names.empty() ? std::wstring() : names[0], o.rest.clear(), o.bare = false, o.under = true;
    o.more.assign(names.begin() + (names.empty() ? 0 : 1), names.end());
    o.sub = WordsAs(k ? subs.back() : std::wstring(), r.sub);
    o.over.assign(subs.begin(), subs.end() - (k ? 1 : 0));
    return o;
}
// what stands at its left side; what stands at its right
void RowLeft(Painter& p, const WinSizes& z, const RowSaid& o, float x, bool nameOnly)
{
    float at = x; // (where `sub` starts)
    WinSay(p, z, kRoleListRow, x, o.m1, o.name, z.name, -1, o.nameTier);
    if (!o.rest.empty())
        at += WinSay(p, z, kRoleListRow, x, o.m2, WordsAs(o.rest, o.name), z.name, -1, o.nameTier) + kWordGap * z.u;
    float wide = o.more.empty() ? WinWidth(p, kRoleListRow, o.name.s, z.name) : 0;
    for (size_t i = 0; i < o.more.size(); ++i)
        wide = WinSay(p, z, kRoleListRow, x, o.m1 + static_cast<float>(i + 1) * z.nameLine, WordsAs(o.more[i], o.name), z.name, -1, o.nameTier);
    if (o.m2 == o.m1 + static_cast<float>(o.more.size()) * z.nameLine && !o.under && o.rest.empty()) // (a list of sentences: after their last line)
        at += wide + kWordGap * z.u;
    for (size_t i = 0; !nameOnly && i < o.over.size(); ++i)
        WinSay(p, z, kRoleListRow, x, o.m2 - static_cast<float>(o.over.size() - i) * z.labelLine, WordsAs(o.over[i], o.sub), z.label, -1, o.tier);
    if (!nameOnly)
        WinSay(p, z, kRoleListRow, at, o.m2, o.sub, z.label, -1, o.tier);
}
void RowRight(Painter& p, const WinSizes& z, const RowSaid& o, const WinRow& r, float right, bool up)
{
    if (o.bare)
        return;
    if (up) // (on the name's line, at its size)
    {
        float x = right;
        for (auto c = r.cells.rbegin(); c != r.cells.rend(); ++c)
            if (const float w = CellW(p, z, *c); w > 0)
                WinSay(p, z, kRoleListRow, x, o.m1, c->text, z.name, 1, o.tier), x -= w + kWordGap * z.u;
        return;
    }
    // (the number larger than `sub` and on one line with it: both stand on that line's foot, as far from the cell's edge)
    const RoleAs vo(p, kRoleListRow);
    float t0 = 0, f0 = 0, t1 = 0, f1 = 0;
    const bool feet = p.InkRows(L"H", z.label, t0, f0) && p.InkRows(L"H", z.name, t1, f1);
    const float y = feet ? o.m2 + ((f0 - t0) - (f1 - t1)) / 2 : o.m2, gap = kWordGap * z.u;
    float x = right; // (the last cell at the edge, each before it to its left)
    for (auto c = r.cells.rbegin(); c != r.cells.rend(); ++c)
    {
        const float w = CellW(p, z, *c);
        if (w <= 0)
            continue;
        if (c->kind == kCellMeter) // (its bar: an outline and its share filled; its word before it)
        {
            const float bx0 = roundf(x - kMeterW * z.u), half = roundf(0.22f * z.labelLine), t = std::max(1.0f, roundf(z.u));
            const float share = std::min(std::max(c->share, 0.0f), 1.0f);
            CutRim(p, {bx0, o.m2 - half, x, o.m2 + half}, 2, t, kFamFrame, 0.8f * o.tier, kLInk);
            if (share > 0)
            {
                std::vector<V>& to = p.Out().v[kLInk];
                const size_t from = to.size();
                p.Fill(p.CutBox(bx0 + 2 * t, o.m2 - half + 2 * t, std::max(bx0 + 2 * t + 1, roundf(bx0 + 2 * t + share * (x - bx0 - 4 * t))), o.m2 + half - 2 * t, 0), kFamFrame, 0,
                       0.9f * o.tier, to);
                for (size_t i = from; c->rgb && i < to.size(); ++i) // (its own colour, the fill's strength kept: a standing's, StandingMeterRgb)
                    to[i].col = (to[i].col & 0xFF000000u) | (static_cast<uint32_t>(c->rgb) & 0xFFFFFFu);
            }
            for (const float v : {-c->band, 0.0f, c->band}) // (its ticks: through the bar and past it at both ends, so one reads over the fill too)
                if (c->band > 0)
                {
                    const float tx = roundf(bx0 + (v + 1) / 2 * (x - bx0) - t / 2), past = roundf(3 * z.u);
                    p.Fill({{tx, o.m2 - half - past}, {tx + t, o.m2 - half - past}, {tx + t, o.m2 + half + past}, {tx, o.m2 + half + past}}, kFamFrame, 0.35f, 0.9f * o.tier, p.Out().v[kLInk]);
                }
            WinSay(p, z, kRoleListRow, bx0 - gap / 2, y, c->text, z.name, 1, o.tier);
        }
        else
            WinSay(p, z, kRoleListRow, x, y, c->text, z.name, 1, o.tier);
        x -= w + gap;
    }
}

// the marks at a row's first line's right end: VS, what the card's changes are against - no plate where it would leave the name no room -, and a
// carted row's count, OW 2137, the AAA critique's 4: a chip before that plate, clear of the corner; yellow is the hand's alone
struct RowMarks
{
    std::wstring count;
    float plateW = 0, chipW = 0, u = 1;
    bool against = false;
    // (in a box whose words end at `end`: where the chip ends, where the marks start)
    float ChipEnd(float end) const { return roundf(against ? end - 8 * u - plateW - 6 * u : end - 10 * u); }
    float From(float end) const { return chipW > 0 ? ChipEnd(end) - chipW : against ? end - 8 * u - plateW : end; }
    // (what they take of the line of the name, `name` wide from `x`: nothing while it ends clear of them)
    float Less(float x, float name, float end) const { return From(end) < end && x + name + kWordGap * u > From(end) ? end - From(end) + kWordGap * u : 0; }
};
RowMarks MarksOf(Painter& p, const WinSizes& z, const WinList& l, const WinRow& r, float wordsX, float right)
{
    RowMarks m;
    m.u = z.u;
    const bool marked = (r.marks & kMarkAgainst) && z.k.compareMark >= 0.5f && !l.versus.empty();
    m.plateW = marked ? WinWidth(p, kRoleListRow, l.versus, z.label) + 12 * z.u : 0;
    m.against = marked && right - 8 * z.u - m.plateW - kWordGap * z.u - wordsX >= 3 * z.nameLine;
    m.count = (r.marks & kMarkPicked) && r.count > 0 ? L"x" + std::to_wstring(r.count) : std::wstring();
    m.chipW = m.count.empty() ? 0 : WinWidth(p, kRoleListRow, m.count, z.label) + 12 * z.u;
    return m;
}
// whether the lines `a` and `b` say all of `s` (a break drops the blank it stands at)
bool Whole(const std::wstring& a, const std::wstring& b, const std::wstring& s)
{
    const auto bare = [](std::wstring t) { return t.erase(std::remove(t.begin(), t.end(), L' '), t.end()), t; };
    return bare(a + b) == bare(s);
}

// is it written darker as the side not in hand (both alike where a veil or a lit heading says which is: WinLook::Even)
bool Darker(const WinSizes& z, const WinList& l) { return l.resting && !z.k.Even(); }
constexpr float kPlateDark = 0.92f; // (of what is behind a plate covered)
} // namespace
// the plate of row `i` (y: where its row stands), a block of its own: a step down the list makes one plate, not them all. Under it and in the gaps
// round it the panel's dark, whatever room stands behind the page and without the panel's scan rows; the one in hand by its edge, its light and a
// bar at its left (h2_winkit.h InHand). The one plate of every list, one-line rows too
// (h2_keylist.cpp); `dim`: the row answers nothing now, written as the side not in hand
void PaintRowCell(Ctx& c, const WinSizes& z, const WinList& l, int i, float x, float y, float w, float h, const Box4& cut, bool dim)
{
    const bool empty = Hollow(l.rows[static_cast<size_t>(i)]), focus = i == l.focus;
    const int is = focus && !l.resting ? kPlateHand : l.resting || dim ? kPlateRest : kPlatePlain;
    Hash k;
    k.I(5).I(static_cast<int64_t>(LookKey(z.k))).F(z.H).F(z.u).F(x).F(w).F(h).I(is).I(focus ? 1 : 0).I(empty ? 1 : 0);
    if (is != kPlateHand) // (the hand's goes down the list as it is)
        k.I(i);
    Kept(c, k.h, w, h, x, y, cut, [&](Painter& q) {
        const Box4 b = CellBox(z, w, h);
        const WinPlate of = WinPlateOf(q, z.k, is, w / 2);
        const std::vector<P> shape = q.CutBox(b.x0, b.y0, b.x1, b.y1, kCellCut);
        const bool dark = q.LookOf().edge > 0, hand = is == kPlateHand;
        FillIn(q, {{0, 0}, {b.x1 + z.plateGap, 0}, {b.x1 + z.plateGap, h}, {0, h}}, of.gap, kPlateDark, kLBed);
        if (!empty || hand) // (an empty place: its outline alone)
            FillIn(q, shape, dark ? of.ground : Mix(of.ground, WinPlateOf(q, z.k, hand ? kPlatePlain : is, w / 2).edge, std::min(1.0f, kGlow.groundLift * q.GlowK())), 1, kLBed);
        // (its glow, kGlow's line: over the plates' opaque grounds, under the words; into the plate, a share of it into the gap to the next)
        // (the same light in the gap whatever the row's own is: kGlow.cross, More's step is in the line's own already; a gap of 2 px, a
        // small screen's, has both its rows' lights whole: less of each; the edge is whole px - 1 at 1920x1080 and
        // below, 2 at 2560x1440, 3 at 4K - and gives light by the root of it (Painter::LineGlows): the larger screens' gaps have 1920x1080's light)
        const float narrow = std::min({1.0f, (z.plateGap + 2) / 6, sqrtf(std::max(1.0f, z.H / 1080) / z.plateEdge)}), v = is == kPlateRest ? 0.35f : 0.65f;
        // (a pale house's deeper light is so much stronger, kGlow.deep: the gap has no more of it than it had)
        constexpr float kGapLight = 0.75f;
        // (Dark Mode: no light on a row, and its gap stays black but beside the one in hand)
        if (!dark)
            q.LineGlow(shape, true, -z.plateEdge, 0, kFamFrame, hand ? kHandHouse * v : v, q.Out().v[kLCells], 1, false, false, hand ? 0.0f : kGapLight * kGlow.cross * narrow / v);
        // (the edge, the brighter for its glow: its light in the gap would else take it under its 3 : 1 against it, OW 2234)
        if (hand) // (yellow is far lighter than a house's colour: less of its light in the gap, and no more of it at More, so its edge and the grounds
                  // beside it stay as far from the gap as any other's)
            InHand(q, z, b, kCellCut, PlateEdgePx(z.k, z.H, true, dark), 0.65f * kGlow.cross * narrow / std::max(1.0f, q.GlowK()));
        else if (!dark)
            CutRimIn(q, b, kCellCut, z.plateEdge, Mix(of.edge, q.LookOf().white, std::min(1.0f, kGlow.edgeLift * q.GlowK())), kLInk);
        else if (empty) // (Dark Mode: an outline is all it has)
            CutRim(q, b, kCellCut, z.plateEdge, kFamFrame, 1, kLInk);
        // (the one plate's accents over it, h2_plate.h, where the look names them: an entry is an item, a trace of them)
        Plate(q, z, b, kPlateRow, is == kPlateRest || (empty && !hand) ? kPlateOff : kPlateAtRest, x, y);
        if (focus) // (a resting side's: its place kept, not lit: the hand is on the other side)
            LitBar(q, {0, b.y0, hand ? roundf(HandBar(dark) * z.plateBar) : z.plateBar, b.y1}, hand ? kFamGroup : kFamKeyGrey, 0, hand ? 1.0f : 0.55f, kLCells);
    });
}
void ListBar(Ctx& c, const WinSizes& z, const WinList& l, const WinListLay& a, int lit)
{
    const int n = static_cast<int>(l.rows.size());
    if (n <= a.shown)
        return;
    const float w = a.lane.x1 - a.lane.x0, h = a.lane.y1 - a.lane.y0;
    Hash k;
    k.I(4).F(w).F(z.u).F(h).F(a.first).F(a.last).I(a.shown).I(n).I(Darker(z, l) ? 1 : 0).I(lit);
    const float soft = 4 * z.u; // (its edge's light)
    Kept(c, k.h, w, h, a.lane.x0, a.lane.y0, {a.lane.x0 - soft, a.lane.y0 - soft, a.lane.x1 + soft, a.lane.y1 + soft}, [&](Painter& q) { WinBar(q, w, 0, h, a.first, static_cast<float>(a.shown), static_cast<float>(n), a.last, lit); });
}
namespace
{
// a table's row: its name in the first column, on as many lines as the table's longest needs, its cells in the others, all on the row's middle
void PaintTableRow(Ctx& c, const WinSizes& z, const WinRow& r, const WinListLay& a, float x, float y, float w, float tier, const Box4& cut, bool hand)
{
    const float h = a.row, ink = (r.marks & kMarkLocked) ? tier * 0.6f : tier;
    Hash k;
    k.I(12).I(hand ? 1 : 0).I(static_cast<int64_t>(LookKey(z.k))).I(static_cast<int64_t>(WinKeyOf(r))).F(z.u).F(w).F(h).F(ink);
    for (const Box4& b : a.cols)
        k.F(b.x0 - x).F(b.x1 - x);
    Kept(c, k.h, w, h, x, y, cut, [&](Painter& q) {
        const InPlate plate(q, z, h);
        const std::vector<std::wstring> name = WinWrap(q, kRoleListRow, r.name.s, z.name, a.cols[0].x1 - a.cols[0].x0, std::max(1, static_cast<int>(h / z.nameLine)));
        float mid = h / 2 - z.nameLine * static_cast<float>(name.size() - 1) / 2;
        for (const std::wstring& s : name)
            WinSay(q, z, kRoleListRow, a.cols[0].x0 - x, mid, WordsAs(s, HandWord(r.name, hand)), z.name, -1, ink), mid += z.nameLine;
        for (size_t i = 0; i < r.cells.size() && i + 1 < a.cols.size(); ++i)
        {
            const Box4& b = a.cols[i + 1];
            WinSay(q, z, kRoleListRow, b.x0 - x, h / 2, WordsAs(WinFit(q, kRoleListRow, r.cells[i].text.s, z.name, b.x1 - b.x0), r.cells[i].text), z.name, -1, ink);
        }
    });
}
// a field (kCellField) on its row's plate: its name, what it takes and its count on a line, under them the box with what stands in it. While it is typed in the
// caret's end of a longer text shows, else its start. `words`, `right`: where the row's words run between
float FieldTop(const WinSizes& z) { return roundf(z.mid1 + z.labelLine / 2); } // (its box in its row, from the row's top; from its foot)
float FieldFoot(const WinSizes& z) { return z.plateGap - floorf(z.plateGap / 2) + z.plateEdge + roundf(4 * z.u); }
void PaintField(Ctx& c, const WinSizes& z, const WinRow& r, const WinCell& f, float x, float y, float w, float h, float words, float right, bool hand, bool resting, const Box4& cut)
{
    const float u = z.u, gap = kWordGap * u, pad = roundf(8 * u);
    Hash k;
    k.I(11).I(static_cast<int64_t>(LookKey(z.k))).I(static_cast<int64_t>(WinKeyOf(r))).F(u).F(w).F(h).F(words).F(right).I(hand ? 1 : 0).I(resting ? 1 : 0);
    Kept(c, k.h, w, h, x, y, cut, [&](Painter& q) {
        const InPlate plate(q, z, h);
        const bool lit = hand && !resting;
        const std::wstring& s = f.text.s;
        const size_t most = f.most > 0 ? static_cast<size_t>(f.most) : 0;
        const float m1 = z.mid1;
        const std::wstring count = most ? std::to_wstring(s.size()) + L" / " + std::to_wstring(most) : std::wstring();
        const float ends = right - (most ? WinWidth(q, kRoleMeterFigure, count, z.label) + gap : 0);
        WinSay(q, z, kRoleMeterFigure, right, m1, WinText{count, s.size() >= most ? kToneFair : kToneQuiet}, z.label, 1);
        const float at = words + WinSay(q, z, kRoleListRow, words, m1, WinText{WinFit(q, kRoleListRow, r.name.s, z.label, ends - words), lit ? kToneFocus : r.name.tone}, z.label, -1) + 1.5f * gap;
        if (ends > at)
            WinSay(q, z, kRoleListRow, at, m1, WordsAs(WinFit(q, kRoleListRow, r.sub.s, z.label, ends - at), r.sub), z.label, -1);
        const Box4 b{roundf(words), FieldTop(z), roundf(right), h - FieldFoot(z)}; // (as wide as its pane lets it: letters have no one width)
        q.Fill(q.CutBox(b.x0, b.y0, b.x1, b.y1, kCellCut), kColBlack, 0, 0.4f, q.Out().v[kLBed]);
        CutRim(q, b, kCellCut, std::max(1.0f, roundf((lit ? 1.5f : 1.0f) * u)), lit ? kFamGroup : kFamFrame, lit ? 0.95f : 0.7f, kLInk);
        const float room = b.x1 - b.x0 - 2 * pad, mid = (b.y0 + b.y1) / 2;
        const size_t caret = f.caret < 0 ? 0 : std::min(s.size(), static_cast<size_t>(f.caret));
        size_t from = 0, past = s.size();
        while (from < caret && WinWidth(q, kRoleListRow, s.substr(from, caret - from), z.name) > room)
            ++from;
        while (past > caret && past > from && WinWidth(q, kRoleListRow, s.substr(from, past - from), z.name) > room)
            --past;
        WinSay(q, z, kRoleListRow, b.x0 + pad, mid, WinText{f.caret < 0 ? WinFit(q, kRoleListRow, s, z.name, room) : s.substr(from, past - from), f.text.tone}, z.name, -1);
        if (f.caret >= 0)
        {
            const float cx = roundf(b.x0 + pad + WinWidth(q, kRoleListRow, s.substr(from, caret - from), z.name) + u), half = roundf(0.36f * z.nameLine), t = std::max(1.0f, roundf(2 * u));
            q.Fill({{cx, mid - half}, {cx + t, mid - half}, {cx + t, mid + half}, {cx, mid + half}}, kFamGroup, 0, 1, q.Out().v[kLInk]);
        }
    });
}
} // namespace

float ListRow(Painter& p, const WinSizes& z, const WinList& l, float nameRoom)
{
    if (l.slim)
        return SlimRow(p, z);
    if (l.cols.empty())
        return std::any_of(l.rows.begin(), l.rows.end(), [](const WinRow& r) { return FieldOf(r) != nullptr; }) ? std::max(z.row, ceilf(FieldTop(z) + z.nameLine + FieldFoot(z)))
               : l.nameLines > 0                                                                                ? z.RowOf(l.nameLines)
                                                                                                                : z.row;
    size_t lines = 1;
    for (const WinRow& r : l.rows)
        lines = nameRoom > 0 ? std::max(lines, WinWrap(p, kRoleListRow, r.name.s, z.name, nameRoom).size()) : lines;
    const float airy = std::max(roundf(12 * z.u), z.plateGap + 2 * (z.plateEdge + ceilf(3 * z.u))); // (read across; on a small screen its plate's gap and edges whole px, its letters clear of them)
    return std::max(z.RowOf(static_cast<int>(lines)), static_cast<float>(lines) * z.nameLine + airy);
}
float TableNeed(Painter& p, const WinSizes& z, const WinList& l)
{
    if (l.cols.empty())
        return 0;
    float sum = WordsFrom(z) - WordsEnd(z, 0) + roundf(kColGap * z.u) * static_cast<float>(l.cols.size() - 1);
    for (const float x : ColsLeast(p, z, l))
        sum += x;
    return ceilf(sum);
}

RowsSay RowsOf(Painter& p, const WinSizes& z, const WinList& l, float w)
{
    RowsSay say;
    if (l.slim || !l.cols.empty() || l.nameLines > 0 || w <= 0 || std::any_of(l.rows.begin(), l.rows.end(), [](const WinRow& r) { return FieldOf(r) != nullptr; }))
        return say;
    const WinListLay a = LayList(p, z, l, {0, 0, w, 0}, 0);
    struct Said
    {
        bool all = true, lead = true;
        float less = 0;
    };
    const auto said = [&](const WinRow& r, bool lead) {
        Said s;
        s.less = MarksOf(p, z, l, r, a.wordsX, a.right).Less(a.wordsX, WinWidth(p, kRoleListRow, r.name.s, z.name), a.right);
        const RowSaid o = SayRow(p, z, r, a.wordsX, a.right, 1, false, s.less, l.valuesUp, lead);
        const std::wstring sub = Socket(r) ? r.name.s : SubOf(r, lead);
        s.all = Whole(o.name.s, o.rest, Socket(r) ? r.sub.s : r.name.s) && (o.sub.s == sub || (o.sub.s.empty() && !(r.marks & kMarkPicked)));
        s.lead = !o.bare && o.sub.s == sub;
        return s;
    };
    say.lead = std::all_of(l.rows.begin(), l.rows.end(), [&](const WinRow& r) { return r.lead.empty() || said(r, true).lead; });
    for (const WinRow& r : l.rows)
        if (const Said s = said(r, say.lead); !s.all)
        {
            say.lines.resize(l.rows.size(), 2);
            int& n = say.lines[static_cast<size_t>(&r - l.rows.data())];
            SayLines(p, z, r, z.row, a.wordsX, a.right, 1, false, s.less, l.valuesUp, say.lead, &n), n = std::max(2, n);
        }
    return say;
}

RowShown RowOf(Painter& p, const WinSizes& z, const WinList& l, const WinListLay& a, const Box4& in, int i, float least)
{
    const WinRow& r = l.rows[static_cast<size_t>(i)];
    const float x = a.wordsX - in.x0, end = (least > 0 ? least : in.x1 - in.x0) - (in.x1 - a.right);
    const float less = MarksOf(p, z, l, r, x, end).Less(x, WinWidth(p, kRoleListRow, r.name.s, z.name), end);
    const RowSaid o = a.say.Of(i) > 2 ? SayLines(p, z, r, a.High(i), x, end, 1, false, less, l.valuesUp, a.say.lead) : SayRow(p, z, r, x, end, 1, false, less, l.valuesUp, a.say.lead);
    RowShown s{o.name.s, L""};
    for (const std::wstring& t : o.more)
        s.name += L" " + t;
    s.name += (o.rest.empty() ? L"" : L" ") + o.rest;
    for (const std::wstring& t : o.over)
        s.sub += (s.sub.empty() ? L"" : kDot) + t;
    s.sub += (s.sub.empty() || o.sub.s.empty() ? L"" : kDot) + o.sub.s;
    return Socket(r) ? RowShown{s.sub, s.name} : s;
}

// `held`: the row at its top last frame (a list that follows its row in hand moves as little as it must)
WinListLay LayList(Painter& p, const WinSizes& z, const WinList& l, const Box4& in, float held, const RowsSay& say)
{
    WinListLay a;
    const float u = z.u, tl = WinLine(p, z.k, z.title);
    const int n = static_cast<int>(l.rows.size());
    float y = in.y0;
    if (!l.tabs.empty() && l.title.s.empty() && WordTabs(l.tabs)) // (they are its head, its note on their line)
        a.headMid = a.tabsMid = y + WinTabsH(p, z, l.tabs) / 2, y += WinTabsH(p, z, l.tabs) + 3 * u;
    else if (!l.title.s.empty() || !l.note.s.empty())
        a.headMid = y + tl / 2, y += tl + 3 * u;
    if (!l.tabs.empty() && !(a.tabsMid > 0))
    {
        const float th = WinTabsH(p, z, l.tabs);
        a.tabsMid = y + 3 * u + th / 2, y += th + 6 * u;
    }
    a.tabsIn = TabKeyRoom(p, z, l.tabs, l.prev, l.next);
    if (!l.sums.empty())
        a.sumsY = roundf(y), y = a.sumsY + z.SumsHigh();
    const float headY = y; // (a table's heads, their line the rule's)
    if (!l.cols.empty())
        y += roundf(z.labelLine + 8 * u);
    a.ruleY = y, y += 5 * u;
    a.foot = !l.foot.s.empty() || !l.footNote.s.empty();
    float y1 = in.y1;
    if (a.foot)
        a.footMid = y1 - z.labelLine / 2, y1 -= z.labelLine + 8 * u;
    if (!l.cartAct.word.empty()) // (a fixed line over the foot, whatever the cart holds)
        a.cartMid = roundf(y1 - z.nameLine / 2), y1 -= z.nameLine + 8 * u;
    bool pics = l.pics;
    for (const WinRow& r : l.rows)
        pics = pics || r.pic || Socket(r);
    a.wordsX = in.x0 + WordsFrom(z) + (pics ? z.pic + 8 * u : 0), a.right = in.x0 + WordsEnd(z, in.x1 - in.x0);
    if (!l.cols.empty())
        a.cols = TableCols(p, z, l, a.wordsX, a.right, headY, a.ruleY);
    a.lane = {in.x1 - std::max(6.0f, roundf(kBarU * u)), roundf(y), in.x1, std::max(roundf(y), floorf(y1))};
    if (l.slim && y1 > y)
        return LaySlim(p, z, l, in, y, y1, held, a), a;
    a.row = ListRow(p, z, l, !a.cols.empty() && in.x1 > in.x0 ? a.cols[0].x1 - a.cols[0].x0 : 0);
    a.say = say;
    y = roundf(y); // (a plate's edge on the screen's own pixels)
    a.shown = std::max(1, static_cast<int>((y1 - y + 1) / a.row)); // (1: what a pane measured for these rows loses to whole pixels)
    a.rows = {in.x0, y, in.x1, y + static_cast<float>(std::max(1, std::min(n, a.shown))) * a.row};
    if (!say.lines.empty()) // (rows of more lines among them: as many as stand whole from the one at the top)
    {
        a.top.assign(1, 0.0f);
        for (int i = 0; i < n; ++i)
            a.top.push_back(a.top.back() + a.row + static_cast<float>(say.Of(i) - 2) * z.nameLine);
        const float room = y1 - y + 1;
        const auto from = [&](int end) { // (the first row at the top with which row `end` - 1 still stands whole)
            int f = std::max(0, end - 1);
            while (f > 0 && a.top[static_cast<size_t>(end)] - a.top[static_cast<size_t>(f) - 1] <= room)
                --f;
            return static_cast<float>(f);
        };
        a.last = from(n);
        a.first = l.scroll >= 0 ? l.scroll : l.focus < 0 ? held : std::min(std::max(held, from(std::min(n, l.focus + 2))), static_cast<float>(std::max(0, l.focus - 1)));
        a.first = std::min(std::max(a.first, 0.0f), a.last);
        const int top = static_cast<int>(floorf(a.first));
        for (a.shown = 1; top + a.shown < n && a.top[static_cast<size_t>(top + a.shown) + 1] - a.top[static_cast<size_t>(top)] <= room;)
            ++a.shown;
        a.rows.y1 = y + std::min(std::max(room, a.High(top)), a.Top(a.first + static_cast<float>(a.shown)) - a.Top(a.first));
        return a;
    }
    // where it stands: the description's own place, or (under 0) following the row in hand with a row of lead either side
    const float last = static_cast<float>(std::max(0, n - a.shown));
    float first = l.scroll;
    if (first < 0)
    {
        first = held;
        if (l.focus >= 0)
        {
            const float at = static_cast<float>(l.focus);
            first = std::min(std::max(first, at + 2 - static_cast<float>(a.shown)), at - 1);
        }
    }
    a.first = std::min(std::max(first, 0.0f), last), a.last = last;
    return a;
}

Box4 PlacingCell(const WinSizes& z, const WinList& l, const WinListLay& a, const Box4& in)
{
    for (size_t i = 0; i < l.rows.size(); ++i)
        if ((l.rows[i].marks & kMarkPlacing) && (l.resting || static_cast<int>(i) != l.focus))
        {
            const float y = a.Y(static_cast<int>(i));
            const Box4 c = CellBox(z, in.x1 - in.x0, a.High(static_cast<int>(i)));
            const Box4 b{roundf(in.x0 + c.x0), std::max(roundf(y + c.y0), a.rows.y0), roundf(in.x0 + c.x1), std::min(roundf(y + c.y1), a.rows.y1)};
            return b.y1 - b.y0 > 1 ? b : Box4();
        }
    return {};
}

float ListNeed(Painter& p, const WinSizes& z, const WinList& l)
{
    const WinListLay a = LayList(p, z, l, {0, 0, 0, 0}, 0);
    const float gap = kWordGap * z.u, sides = a.wordsX - a.right; // (the picture before the words, the bar after)
    auto pair = [&](float left, float right) { return left + (left > 0 && right > 0 ? gap : 0) + right; };
    float most = std::max(pair(WinWidth(p, kRolePanelTitle, l.title.s, z.title), WinWidth(p, kRolePanelTitle, l.note.s, z.label)),
                          pair(WinWidth(p, kRolePanelTitle, l.foot.s, z.label), WinWidth(p, kRolePanelTitle, l.footNote.s, z.label)));
    for (const WinStat& s : l.sums) // (each as wide as the widest of them)
        most = std::max(most, WordsFrom(z) - WordsEnd(z, 0) + static_cast<float>(l.sums.size()) * (std::max(WinWidth(p, kRoleMeterLabel, s.label, z.fact), WinWidth(p, kRoleMeterFigure, s.value.s, z.fact)) + gap));
    most = std::max({most, WinTabs(p, z, l.tabs, 0, 0, 2, nullptr) + 2 * TabKeyRoom(p, z, l.tabs, l.prev, l.next), TableNeed(p, z, l)});
    if (l.slim)
        return ceilf(std::max(most, sides + SlimNeed(p, z, l))) + 1;
    for (const WinRow& r : l.rows)
        if (const WinCell* f = FieldOf(r)) // (its name, what it takes and its count on a line; its box as wide as its letters)
        {
            const std::wstring n = std::to_wstring(static_cast<int>(f->most));
            most = std::max(most, sides + std::max(WinChars(p, kRoleListRow, z.name, f->most + 1) + 16 * z.u,
                                                   pair(pair(WinWidth(p, kRoleListRow, r.name.s, z.label), WinWidth(p, kRoleListRow, r.sub.s, z.label)) + gap, WinWidth(p, kRoleMeterFigure, n + L" / " + n, z.label))));
        }
        else if (l.cols.empty() && !(l.nameLines > 0)) // (sentences break anywhere: as wide as its pane's letters)
        {
            const float name = WinWidth(p, kRoleListRow, r.name.s, z.name), sub = WinWidth(p, kRoleListRow, SubOf(r, true), z.label), cells = CellsW(p, z, r);
            most = std::max(most, sides + (l.valuesUp ? std::max(pair(name, cells), sub) : std::max(name, pair(sub, cells))));
        }
    return ceilf(most) + 1;
}
float ListHigh(Painter& p, const WinSizes& z, const WinList& l, int rows, int feet)
{
    const WinListLay a = LayList(p, z, l, {0, 0, 0, 0}, 0);
    const bool foot = a.foot || feet > 0, cart = !l.cartAct.word.empty() || feet > 1;
    return ceilf(a.rows.y0 + static_cast<float>(rows) * a.row + (foot ? z.labelLine + 8 * z.u : 0) + (cart ? z.nameLine + 8 * z.u : 0)) + 1;
}

void PaintListHead(Painter& p, const WinSizes& z, const WinList& l, const WinListLay& a, const Box4& in, const WinLaid& laid, const TabsInk& ink)
{
    const bool darker = Darker(z, l);
    const float wide = laid.least > 0 ? laid.least : in.x1 - in.x0, room = wide - 2 * a.tabsIn;
    const int step = HeadStep(p, z, l, wide);
    const float tier = darker ? z.k.restHead : 1.0f;
    if (a.headMid > 0)
    {
        WinTitle(p, z, in.x0, a.headMid, l.title, z.title, -1, tier);
        const float head = a.tabsMid == a.headMid ? WinTabs(p, z, l.tabs, 0, 0, step, nullptr) : WinWidth(p, kRolePanelTitle, l.title.s, z.title);
        WinText r = l.note;
        const float left = room - head - kWordGap * z.u;
        // (its number, then two spaces and the order's word: the word whole beside it, or not said)
        if (const size_t word = r.s.find(L"  "); word != std::wstring::npos && WinWidth(p, kRolePanelTitle, r.s, z.label) > left)
            r.s.resize(word);
        const std::wstring fits = WinFit(p, kRolePanelTitle, r.s, z.label, left);
        r.s = a.tabsMid == a.headMid && fits != r.s ? std::wstring() : fits; // (beside tabs it is a number: whole or not said)
        WinSay(p, z, kRolePanelTitle, in.x1, a.headMid, r, z.label, 1, tier);
    }
    if (a.tabsMid > 0)
        WinTabs(p, z, l.tabs, in.x0 + a.tabsIn, a.tabsMid, step, &ink);
    for (size_t i = 0; i < a.cols.size(); ++i) // (a table's heads: the one the rows stand by lit, an arrow up its least first, down its most)
    {
        const WinCol& col = l.cols[i];
        const Box4& b = a.cols[i];
        const bool hand = static_cast<int>(i) == l.head && !l.resting;
        const float mid = roundf((b.y0 + b.y1) / 2);
        ButtonPlate(p, HeadBox(p, z, col, b), z.u, col.sort ? 1 : 0); // (a head is pressed to sort by it: on a button's plate, OW 2454)
        Plate(p, z, HeadBox(p, z, col, b), kPlateHead, col.sort ? kPlateLit : hand ? kPlateHover : kPlateAtRest);
        if (hand)
            CutRim(p, HeadBox(p, z, col, b), 5 * z.u, std::max(1.0f, roundf(1.5f * z.u)), kFamGroup, 0.95f, kLInk);
        const WinText word{WinFit(p, kRoleMeterLabel, col.word, z.label, b.x1 - b.x0), col.sort || hand ? kToneFocus : kToneQuiet};
        const float x = b.x0 + WinSay(p, z, kRoleMeterLabel, b.x0, mid, word, z.label, -1, tier) + 6 * z.u, up = col.sort > 0 ? -4 * z.u : 4 * z.u;
        if (col.sort)
            p.Fill({{x, mid - up}, {x + 10 * z.u, mid - up}, {x + 5 * z.u, mid + up}}, kFamGroup, 0, 0.95f * tier, p.Out().v[kLInk]);
    }
    if (a.sumsY < 0) // (a plate stands there by itself)
        WinRule(p, in.x0, in.x1, a.ruleY, darker ? 0.25f : 0.45f);
    else
    {
        const float w = in.x1 - in.x0, side = WordsFrom(z) - z.plateX, pw = PlateEnd(z, w) - 2 * side, n = static_cast<float>(l.sums.size());
        const Box4 b{in.x0, a.sumsY, in.x0 + PlateEnd(z, w), a.sumsY + z.SumsHigh() - z.plateGap};
        const WinPlate of = WinPlateOf(p, z.k, darker ? kPlateRest : kPlatePlain, (b.x0 + b.x1) / 2);
        FillIn(p, p.CutBox(b.x0, b.y0, b.x1, b.y1, kCellCut), of.ground, 1, kLBed);
        if (!of.bare)
            CutRimIn(p, b, kCellCut, z.plateEdge, of.edge, kLInk);
        WinSay(p, z, kRoleListRow, b.x0 + side, b.y0 + z.mid1, WinText{l.sumsOf, kToneWord, l.sumsRgb}, z.name, -1, tier);
        for (size_t i = 0; i < l.sums.size(); ++i) // (each at its own share of the plate, its label over its number)
        {
            const float x = b.x0 + side + roundf(pw * static_cast<float>(i) / n), y = b.y0 + z.mid1 + z.nameLine / 2;
            WinSay(p, z, kRoleMeterLabel, x, y + z.factLine / 2, WinText{l.sums[i].label, kToneWord}, z.fact, -1, tier * z.k.row);
            WinSay(p, z, kRoleMeterFigure, x, y + 1.5f * z.factLine, l.sums[i].value, z.fact, -1, tier);
        }
    }
    if (a.foot)
    {
        WinRule(p, in.x0, in.x1, a.footMid - z.labelLine / 2 - 4 * z.u, 0.3f);
        // (the number first: its word whole beside it, or not said)
        const float note = WinWidth(p, kRolePanelTitle, l.footNote.s, z.label), word = WinWidth(p, kRolePanelTitle, l.foot.s, z.label);
        if (note <= 0 || word + kWordGap * z.u + note <= room)
            WinSay(p, z, kRolePanelTitle, in.x0, a.footMid, l.foot, z.label, -1, tier);
        WinSay(p, z, kRolePanelTitle, in.x1, a.footMid, l.footNote, z.label, 1, tier);
    }
    if (l.rows.empty() && !l.empty.empty()) // (a sentence of the game's as often as a word: on as many lines as the list is narrow for)
    {
        // (from where its first row would say its name, as many lines as its rows' room holds: never past its foot)
        const float top = roundf((z.row - z.labelLine) / 2);
        const int most = std::max(1, static_cast<int>((static_cast<float>(a.shown) * z.row - top) / z.labelLine));
        float y = a.rows.y0 + top + z.labelLine / 2;
        for (const std::wstring& s : WinWrap(p, kRoleListRow, l.empty, z.label, room, most))
            WinSay(p, z, kRoleListRow, (in.x0 + in.x1) / 2, y, WinText{s, kToneQuiet}, z.label, 0, 1), y += z.labelLine;
    }
}

// The row the pointer is on, the one mark of every page's, mouse and pad cursor: a white frame just inside its cell with its four corners
// filled - a shape no other row has, beside the hand's yellow fill and bar, which it stands with where both are on one row
namespace
{
void PointedRim(Painter& q, const Box4& cell, float u)
{
    const float by = roundf(2 * u), tick = roundf(7 * u);
    const Box4 b{cell.x0 + by, cell.y0 + by, cell.x1 - by, cell.y1 - by};
    CutRim(q, b, 0, std::max(1.0f, roundf(1.5f * u)), kColWhite, 0.85f, kLInk);
    for (const bool right : {false, true})
        for (const bool foot : {false, true})
        {
            const float x = right ? b.x1 : b.x0, y = foot ? b.y1 : b.y0, dx = right ? -tick : tick, dy = foot ? -tick : tick;
            q.Fill({{x, y}, {x + dx, y}, {x, y + dy}}, kColWhite, 0, 0.95f, q.Out().v[kLInk]);
        }
}
} // namespace
void PaintListRows(Ctx& c, const WinSizes& z, const WinList& l, const WinListLay& a, const Box4& in, const WinLaid& laid, int pointed, int head)
{
    const bool darker = Darker(z, l);
    const bool dimWords = l.resting && z.k.restVeil > 0; // (the side not in hand: its words and pictures dim, never its cells' ground)
    const float u = z.u, w = in.x1 - in.x0, tier = (darker ? z.k.rest : z.k.row) * (dimWords ? z.k.restDim : 1.0f);
    const int n = static_cast<int>(l.rows.size());
    const int marks = z.k.restVeil > 0 ? kLWords : kLInk; // (a picked row's marks and the compared gun's under the words' thin veil alone)
    // (a box that changes its width - WinLaid -: what stands at a row's left side and what stands at its right are a block each,
    // the right one painted in the narrowest box and moved with the box's edge; the cells, the mark of the row in hand and the bar
    // hold no word and are made for the width there is)
    const bool parted = laid.least > 0;
    const float wordsX = a.wordsX - in.x0, tight = parted ? laid.least : w, tightX = in.x0 + (w - tight);
    auto rightOf = [&](float wide) { return parted ? wide - (in.x1 - a.right) : a.right - in.x0; }; // (where the words end in a box so wide)
    const float right = rightOf(tight), open = parted ? laid.open : 0, stand = open >= 1 ? laid.most : tight;
    // (a row's key: what it says and where its words stand; its place and the cut are its copy's)
    Hash alike;
    alike.I(static_cast<int64_t>(LookKey(z.k))).F(parted ? 0 : w).F(z.u).F(wordsX).F(right).I(darker ? 1 : 0).I(dimWords ? 1 : 0).I(l.valuesUp ? 1 : 0);
    const Box4 cut = a.rows;
    // (the left part ends where its words' room does, whatever the box does: where it stands still it is not sent again)
    const Box4 leftCut{cut.x0, cut.y0, parted ? in.x0 + stand : cut.x1, cut.y1};
    const int from = std::max(0, static_cast<int>(floorf(a.first)));
    const int to = std::min(n, static_cast<int>(ceilf(a.first + static_cast<float>(a.shown))));
    auto point = [&](float y, float h) { // (a block of its own over the row: no word of it is made again as the pointer goes)
        Hash kp;
        kp.I(5).F(w).F(h).F(u);
        Kept(c, kp.h, w, h, in.x0, y, cut, [&](Painter& q) { PointedRim(q, CellBox(z, w, h), u); });
    };
    if (head >= 0 && head < static_cast<int>(a.cols.size())) // (a table's head under the pointer)
    {
        const Box4 b = HeadBox(c.p, z, l.cols[static_cast<size_t>(head)], a.cols[static_cast<size_t>(head)]);
        Hash kh;
        kh.I(13).F(b.x1 - b.x0).F(b.y1 - b.y0).F(u);
        Kept(c, kh.h, b.x1 - b.x0, b.y1 - b.y0, b.x0, b.y0, b, [&](Painter& q) { PointedRim(q, {0, 0, b.x1 - b.x0, b.y1 - b.y0}, u); });
    }
    for (int i = from; i < to; ++i)
    {
        const float y = a.Y(i), h = a.High(i);
        Hash form = alike;
        form.F(h);
        // (... and is shaded across the narrowest box in every width: a block made on the way is the one made at rest)
        const Element shade{0, 0, tight, h};
        if (const WinRow& r = l.rows[static_cast<size_t>(i)]; const WinCell* f = FieldOf(r))
        {
            PaintRowCell(c, z, l, i, in.x0, y, w, h, cut);
            PaintField(c, z, r, *f, in.x0, y, w, h, wordsX, a.right - in.x0, i == l.focus, l.resting, cut);
            if (i == pointed)
                point(y, h);
            continue;
        }
        // (the mark of what the card's changes are against is a block of its own: no row is made again for it. Its plate stands at
        // the first line's right end, clear of a picked cell's corner; a name that would reach it runs on sooner)
        const WinRow& r = l.rows[static_cast<size_t>(i)];
        const RowMarks m = MarksOf(c.p, z, l, r, wordsX, right);
        const float plateW = m.plateW, plateX = right - 8 * u - plateW, chipW = m.chipW;
        const bool against = m.against;
        auto sayIn = [&](float wide, float ink, bool nameOnly) { // (the row's words in a box so wide)
            // (a row of more lines: as in its narrowest box, so its words stand still while the box grows)
            const float end = rightOf(a.say.Of(i) > 2 ? tight : wide), less = m.Less(wordsX, WinWidth(c.p, kRoleListRow, r.name.s, z.name), end);
            return l.nameLines > 0    ? SaySentences(c.p, z, r, l.nameLines, h, wordsX, end, ink)
                   : a.say.Of(i) > 2   ? SayLines(c.p, z, r, h, wordsX, end, ink, nameOnly, less, l.valuesUp, a.say.lead)
                                     : SayRow(c.p, z, r, wordsX, end, ink, nameOnly, less, l.valuesUp, a.say.lead);
        };
        const bool hand = i == l.focus;
        PaintRowCell(c, z, l, i, in.x0, y, w, h, cut);
        if (!a.cols.empty())
        {
            PaintTableRow(c, z, r, a, in.x0, y, w, hand && !l.resting ? 1 : tier, cut, hand && !l.resting);
            if (i == pointed)
                point(y, h);
            continue;
        }
        const int64_t says = static_cast<int64_t>(WinKeyOf(r, true, true, kMarkAgainst | kMarkPlacing));
        // (how its words break and are cut: in the key, so the same words in another width's room are the same block)
        const RowSaid said = sayIn(stand, tier, false);
        const bool between = open > 0 && open < 1, fades = between && !(said == sayIn(laid.most, tier, false));
        auto fade = [&](int block, float ink, bool nameOnly) { // (its words on their way from the one box's to the other's)
            for (const bool to : {false, true})
            {
                RowSaid o = sayIn(to ? laid.most : tight, ink, nameOnly);
                o.name = HandWord(o.name, nameOnly); // (its name alone: the one in hand's)
                const float light = to ? open : 1 - open;
                o.tier *= light, o.nameTier *= light;
                Hash kf = form;
                kf.I(block).I(says).F(light), o.Into(kf);
                Kept(c, kf.h, w, h, in.x0, y, cut, [&](Painter& q) { const InPlate plate(q, z, h); q.Into(shade), RowLeft(q, z, o, wordsX, nameOnly); });
            }
        };
        Hash k = form;
        k.I(says).I(PicHeld(c, r.pic)).I(fades ? 1 : 0), said.Into(k);
        const bool picked = (r.marks & kMarkPicked) != 0;
        const int pickFam = darker ? kFamKeyGrey : kColWhite;
        auto atRight = [&](Painter& q) {
            const InPlate plate(q, z, h);
            const Box4 e = CellBox(z, tight, h);
            if (picked)
                q.Fill({{e.x1 - 15 * u, e.y0}, {e.x1, e.y0}, {e.x1, e.y0 + 15 * u}}, pickFam, 0, 0.95f, q.Out().v[marks]);
            if (chipW > 0)
            {
                const float x1 = m.ChipEnd(right), x0 = x1 - chipW;
                const float mid = said.marks > 0 ? said.marks : said.m1, half = roundf(0.42f * z.labelLine);
                q.Fill(q.CutBox(x0, mid - half, x1, mid + half, 4), kFamFrame, 0.3f, 0.35f, q.Out().v[kLBed]);
                CutRim(q, {x0, mid - half, x1, mid + half}, 4, std::max(1.0f, roundf(1.2f * u)), kFamFrame, 0.9f, marks);
                WinSay(q, z, kRoleListRow, (x0 + x1) / 2, mid, WinText{m.count, kToneWord}, z.label, 0);
            }
            RowRight(q, z, said, r, right, l.valuesUp);
        };
        Kept(c, k.h, stand, h, in.x0, y, leftCut, [&](Painter& q) {
            const InPlate plate(q, z, h);
            q.Into(shade);
            if (picked) // (in the basket: a bar inside its plate's left edge, so it stands with the hand's beside it too, and its
                        // plate's corner filled: a shape the row in hand never has)
            {
                const float b0 = z.plateX + z.plateEdge, b1 = b0 + std::max(2.0f, roundf(1.5f * u)), y0 = roundf(0.22f * h), y1 = roundf(0.78f * h);
                q.Fill({{b0, y0}, {b1, y0}, {b1, y1}, {b0, y1}}, pickFam, 0, 0.95f, q.Out().v[marks]);
            }
            if (Socket(r)) // (a frame where the picture would stand)
            {
                const float s = roundf(0.36f * z.pic), x = WordsFrom(z) + z.pic / 2;
                CutRim(q, {x - s, h / 2 - s, x + s, h / 2 + s}, kCellCut, std::max(1.0f, roundf(1.2f * u)), kFamFrame, 0.75f * tier, kLInk);
            }
            if (r.pic)
                q.Item(r.pic, PictureOf(c.in, r.pic), WordsFrom(z) + z.pic / 2, h / 2, z.pic, darker || dimWords ? kFamKeyGrey : kFamFrame);
            if (!fades)
                RowLeft(q, z, said, wordsX, false);
            if (!parted)
                atRight(q);
        });
        if (fades)
            fade(9, tier, false);
        if (parted && (picked || !r.cells.empty()))
        {
            Hash kr = form;
            kr.I(8).I(says).F(said.m1).F(said.m2).F(said.marks);
            Kept(c, kr.h, tight, h, tightX, y, cut, atRight);
        }
        if (against)
        {
            Hash kv = form;
            kv.I(6).S(l.versus).F(said.m1).F(said.marks);
            Kept(c, kv.h, tight, h, tightX, y, cut, [&](Painter& q) {
                const float mid = said.marks > 0 ? said.marks : said.m1, half = roundf(0.42f * z.labelLine);
                CutRim(q, {plateX, mid - half, plateX + plateW, mid + half}, 4, std::max(1.0f, roundf(1.2f * u)), kFamFrame, 0.9f, marks);
                WinSay(q, z, kRoleListRow, plateX + plateW / 2, mid, WinText{l.versus, kToneWord}, z.label, 0);
            });
        }
        if (hand && !l.resting && fades)
            fade(10, 1, true);
        else if (hand && !l.resting) // (its name again, at full ink and in the hand's yellow, over its own: the row's block is not made for it)
        {
            RowSaid bright = sayIn(stand, 1, true);
            bright.name = HandWord(bright.name, true);
            Hash kl = form;
            kl.I(3).I(says), bright.Into(kl);
            Kept(c, kl.h, stand, h, in.x0, y, leftCut, [&](Painter& q) { const InPlate plate(q, z, h); q.Into(shade), RowLeft(q, z, bright, wordsX, true); });
        }
        if (i == pointed)
            point(y, h);
    }
}

// ---- a list's rows as cards side by side (kPaneRow)
namespace
{
constexpr float kCardLeast = 168, kCardTight = 140, kCardMost = 300, kCardGap = 8, kCardPad = 11, kCardAir = 8, kCardLane = 22; // (u)
constexpr float kCardEnds = 13; // (u: a grown card's air over its first line and under its last: clear of the hand's rim where an outline cuts its corners)
constexpr float kCardBed = 0.74f; // how dark a card's ground (no panel stands under it: its words on the room itself)
const WinText* CardEnd(const WinRow& r) { return r.cells.empty() || r.cells.back().text.s.empty() ? nullptr : &r.cells.back().text; }
const WinText& CardStart(const WinRow& r) { return r.cells.size() > 1 && !r.cells.front().text.s.empty() ? r.cells.front().text : r.sub; }
// what a small card's second line says first: what the person offers with its picture, else (nothing on offer) its `sub`
float CardPic(const WinSizes& z, const WinRow& r) { return r.pic ? roundf(1.35f * z.labelLine) + 4 * z.u : 0; }
bool CardOffers(const WinRow& r) { return &CardStart(r) != &r.sub; }
// the room a small card's words need whatever its width: the widest single word of its name, and its offer with its picture (a word is
// never cut; names break between words)
float CardWords(Painter& p, const WinSizes& z, const WinRow& r)
{
    float w = CardPic(z, r) + (CardOffers(r) ? WinWidth(p, kRoleListRow, CardStart(r).s, z.label) : 0);
    for (size_t at = 0; at < r.name.s.size();)
    {
        const size_t sp = std::min(r.name.s.find(L' ', at), r.name.s.size());
        const std::wstring word = r.name.s.substr(at, sp - at);
        w = std::max({w, WinWidth(p, kRoleListRow, word, z.name), WinWidth(p, kRoleCardName, word, z.cardName)}), at = sp + 1;
    }
    return w;
}
// a card's words grown whole: its name and `sub` each on as many lines as they need (a name is never cut: the maintainer, OW 2226), a
// rule, its first cell and its last (one under the other where a line does not hold both)
struct CardSaid
{
    std::vector<std::wstring> name, sub;
    float pic = 0, high = 0;
    bool offers = false, two = false;
};
CardSaid SayCard(Painter& p, const WinSizes& z, const WinRow& r, float wide)
{
    CardSaid o;
    const float u = z.u, room = wide - 2 * kCardPad * u;
    o.name = WinWrap(p, kRoleCardName, r.name.s, z.cardName, room);
    if (!r.sub.s.empty())
        o.sub = WinWrap(p, kRoleListRow, r.sub.s, z.label, room);
    o.offers = r.cells.size() > 1 && !r.cells.front().text.s.empty();
    o.pic = r.pic ? roundf(1.5f * z.nameLine) : 0;
    const float left = (o.pic > 0 ? o.pic + 6 * u : 0) + (o.offers ? WinWidth(p, kRoleListRow, r.cells.front().text.s, z.name) : 0);
    const WinText* const end = CardEnd(r);
    o.two = end && left > 0 && left + kWordGap * u + WinWidth(p, kRoleListRow, end->s, z.label) > room;
    const float foot = (left > 0 || end ? std::max(o.pic, z.nameLine) : 0) + (o.two ? z.labelLine : 0);
    o.high = kCardEnds * u + static_cast<float>(o.name.size()) * WinLine(p, z.k, z.cardName) + static_cast<float>(o.sub.size()) * z.labelLine + (foot > 0 ? 2 * kCardAir * u + foot : 0) +
             kCardEnds * u;
    return o;
}
} // namespace

// (one width for every card: the room shared, at least what the longest single word of any of them needs; one height for every small card:
// the most lines a name takes at that width - so the row stands still as the hand walks it, however long a name a mod gives)
WinCardsLay LayCards(Painter& p, const FrameIn& in, const WinSizes& z, const WinList& l, const Box4& box, int held)
{
    WinCardsLay a;
    const int n = static_cast<int>(l.rows.size());
    float sides = 0; // (what the looks draw past a card's sides; the cards' ornaments never over each other)
    for (const WinRow& r : l.rows)
    {
        const HouseRow* const h = r.house.empty() || r.house == kHouseBase ? nullptr : HouseById(in.houses, r.house);
        const HouseForm* const form = r.house.empty() ? p.LookOf().form : h && h->formSet ? &h->form : nullptr; // (the base's: nothing outside)
        const float* const reach = form ? form->generic.reach : nullptr;
        for (int i = 0; reach && i < 4; ++i)
            a.round = std::max(a.round, ceilf(reach[i] * z.u)), sides = std::max(sides, i % 2 ? 0.0f : reach[i]);
    }
    a.box = box, a.gap = roundf(std::max(kCardGap, 2 * sides + 4) * z.u), a.least = roundf(z.nameLine + z.labelLine + 2 * kCardAir * z.u);
    if (!n)
        return a;
    const float all = box.x1 - box.x0, pad = 2 * kCardPad * z.u;
    const float lane = roundf((kCardLane + sides) * z.u); // (its mark past what the last card's look draws at its side)
    float words = 0;
    for (const WinRow& r : l.rows)
        words = std::max(words, ceilf(CardWords(p, z, r) + pad) + 1);
    float least = std::min(std::max(kCardLeast * z.u, words), all - 2 * lane);
    const auto fits = [&](float w) { return static_cast<float>(n) * (w + a.gap) - a.gap <= all; };
    if (const float tight = std::max(words, roundf(kCardTight * z.u)); !fits(least) && fits(tight)) // (narrower before anyone is left out)
        least = tight;
    a.shown = n;
    if (!fits(least)) // (not all of them: whole cards between the marks, the hand with one beside it)
    {
        a.lane = lane;
        a.shown = std::min(n, std::max(1, static_cast<int>((all - 2 * a.lane + a.gap) / (least + a.gap))));
        const int lead = a.shown >= 3 ? 1 : 0;
        a.first = l.focus < 0 ? held : std::min(std::max(held, l.focus + 1 + lead - a.shown), l.focus - lead);
        a.first = std::min(std::max(a.first, 0), n - a.shown);
    }
    const float room = all - 2 * a.lane, m = static_cast<float>(a.shown);
    a.wide = floorf(std::min(std::max(kCardMost * z.u, least), (room - (m - 1) * a.gap) / m));
    a.x0 = box.x0 + a.lane + (room - m * a.wide - (m - 1) * a.gap) / 2;
    size_t lines = 1;
    for (const WinRow& r : l.rows)
        lines = std::max(lines, WinWrap(p, kRoleListRow, r.name.s, z.name, a.wide - pad).size());
    a.least = roundf(static_cast<float>(lines) * z.nameLine + z.labelLine + 2 * kCardAir * z.u);
    return a;
}
float WinCardHigh(Painter& p, const WinSizes& z, const WinRow& r, const WinCardsLay& a)
{
    return std::max(a.least, std::min(a.box.y1 - z.edge, roundf(SayCard(p, z, r, a.wide).high))); // (as high as its words, over the pane where a name is that long)
}

void PaintCards(Ctx& c, const WinSizes& z, const WinList& l, const WinCardsLay& a, const std::vector<float>& grown, std::vector<Box4>& boxes, int pointed)
{
    const float u = z.u, w = a.wide, pad = kCardPad * u, air = kCardAir * u;
    const int64_t look = static_cast<int64_t>(LookKey(z.k));
    if (l.rows.empty() && !l.empty.empty())
    {
        Hash k;
        k.I(50).I(look).S(l.empty).F(u);
        const float all = a.box.x1 - a.box.x0;
        Kept(c, k.h, all, a.least, a.box.x0, a.box.y1 - a.least, a.box, [&](Painter& q) { WinSay(q, z, kRoleListRow, all / 2, a.least / 2, WinText{l.empty, kToneQuiet}, z.label, 0); });
    }
    EachCard(a, [&](int i, float x) {
        const WinRow& r = l.rows[static_cast<size_t>(i)];
        const bool hand = i == l.focus;
        const float grow = static_cast<size_t>(i) < grown.size() ? std::min(1.0f, std::max(0.0f, grown[static_cast<size_t>(i)])) : 0;
        const bool open = grow > 0;
        const float h = open ? roundf(a.least + (WinCardHigh(c.p, z, r, a) - a.least) * grow) : a.least;
        const Box4 box{x, a.box.y1 - h, x + w, a.box.y1};
        boxes.push_back(box);
        // its ground and its edge: every card's as a list's cell, on a ground dark enough for its words; the one in hand by its outline and
        // that one's light in the hand's yellow, round its own look's ground, and a bar at its left (h2_winkit.h InHand's rule)
        // (the card is a panel in small, in the look its row says - the bar: the person's faction's, OW 2269 -, with what that look draws
        // round its panels: the gap between two cards holds it, LayCards; its words in the page's own letters and inks, alike on every one)
        const float side = a.round, high = h + 2 * side;
        Hash kb;
        kb.I(51).I(look).S(std::wstring(r.house.begin(), r.house.end())).I(c.m.given.situation).F(w).F(h).F(u).F(side).I(hand ? 1 : 0);
        const Box4 ground{x - side, box.y0 - side, x + w + side, box.y1 + side};
        Kept(c, kb.h, w + 2 * side, high, ground.x0, ground.y0, ground, [&](Painter& page) {
            const Look worn = HouseLook(c.in, c.m, r.house, page.LookOf());
            Painter q = page.With(worn);
            q.Stand(kSideGeneric);
            const float x0 = side, y0 = side, x1 = side + w, y1 = side + h;
            const std::vector<P> in = q.Outline(x0, y0, x1, y1);
            q.Fill(in, kColBlack, 0, kCardBed, q.Out().v[kLDim]);
            if (!(q.LookOf().edge > 0)) // (Dark Mode: a panel as any other, black)
                q.Fill(in, kFamFrame, 0.2f, z.k.cellBed, q.Out().v[kLLight]);
            const bool dark = q.LookOf().edge > 0;
            Look bare = worn; // (its ground and its ornaments, its outline and that one's light left out)
            if (hand && !dark)
                bare.frameK = bare.second = bare.cornerHot = bare.emitter = 0;
            Painter panel = page.With(bare);
            panel.Stand(kSideGeneric), panel.HousePanel(x0, y0, x1, y1);
            if (!hand)
                return;
            // (its look's light inside the outline, the hand's yellow on it and out of it)
            const float t = dark ? 1.0f : std::max(2.0f, roundf(2.8f * u)), in3 = t + roundf(u), bar = std::max(2.0f, roundf(3 * HandBar(dark) * u));
            if (!dark)
                q.LineGlow(in, true, -t, 0, kFamFrame, kHandHouse * worn.frameK, q.Out().v[kLLight], 1, true, true, 0);
            InHand(q, z, in, q.Outline(x0 + t, y0 + t, x1 - t, y1 - t), 1);
            // (a bar inside its left side, clear of its words: kCardPad)
            const std::vector<P> a = q.Outline(x0 + in3, y0 + in3, x1 - in3, y1 - in3);
            float top = y0 + in3, foot = y1 - in3;
            for (const P& p : a) // (as long as the outline is straight there)
                if (p.x > x0 + in3 + 1)
                    continue;
                else
                    (p.y < (y0 + y1) / 2 ? top : foot) = p.y;
            q.Fill({{x0 + in3, top}, {x0 + in3 + bar, top}, {x0 + in3 + bar, foot}, {x0 + in3, foot}}, kFamGroup, 0, 0.95f, q.Out().v[kLInk]);
        });
        if (i == pointed) // (inside the hand's rim: kCardPad keeps the words clear of both)
        {
            Hash kp;
            kp.I(55).F(w).F(h).F(u);
            Kept(c, kp.h, w, h, x, box.y0, box, [&](Painter& q) { PointedRim(q, {5 * u, 5 * u, w - 5 * u, h - 5 * u}, u); });
        }
        Hash k;
        k.I(open ? 53 : 52).I(look).I(static_cast<int64_t>(WinKeyOf(r))).I(PicHeld(c, r.pic)).I(hand ? 1 : 0).F(w).F(u).F(z.name).F(z.label);
        const WinText* const end = CardEnd(r);
        if (!open) // (small: the name whole, in the middle of the lines the longest needs; under them, only what stands whole: what it offers,
                   // its last cell at the right, else - nothing on offer - its `sub`)
            return Kept(c, k.F(a.least).h, w, a.least, x, box.y0, box, [&](Painter& q) {
                const std::vector<std::wstring> name = WinWrap(q, kRoleListRow, r.name.s, z.name, w - 2 * pad);
                const float m2 = a.least - air - z.labelLine / 2;
                float m1 = air + (a.least - 2 * air - z.labelLine - static_cast<float>(name.size()) * z.nameLine) / 2 + z.nameLine / 2;
                for (const std::wstring& s : name)
                    WinSay(q, z, kRoleListRow, pad, m1, WordsAs(s, HandWord(r.name, hand)), z.name, -1), m1 += z.nameLine;
                float at = pad;
                if (r.pic)
                {
                    const float s = roundf(1.35f * z.labelLine);
                    q.ItemFoot(r.pic, PictureOf(c.in, r.pic), at + s / 2, m2, s, 1e9f, 1e9f, 1), at += s + 4 * u;
                }
                const WinText& start = CardStart(r);
                const float whole = WinWidth(q, kRoleListRow, start.s, z.label), ends = end ? WinWidth(q, kRoleListRow, end->s, z.label) : 0;
                const bool both = at + (whole > 0 ? whole + kWordGap * u : 0) + ends <= w - pad, first = CardOffers(r) || !(ends > 0);
                if (ends > 0 && (both || !first)) // (a person with nothing to offer: how he stands before his faction, said whole on his grown card)
                    WinSay(q, z, kRoleListRow, both ? w - pad : at, m2, *end, z.label, both ? 1 : -1);
                std::wstring says = start.s; // ("his faction - his work" too long for it: the faction alone, not half a word; all of it on his grown card)
                if (const size_t dot = says.rfind(L" \x00B7 "); whole > w - pad - at && dot != std::wstring::npos)
                    says.resize(dot);
                if (both || first)
                    WinSay(q, z, kRoleListRow, at, m2, WinText{WinFit(q, kRoleListRow, says, z.label, w - pad - at), start.tone}, z.label, -1);
            });
        const CardSaid said = SayCard(c.p, z, r, w);
        Kept(c, k.h, w, said.high, x, box.y0, box, [&](Painter& q) {
            const float nl = WinLine(q, z.k, z.cardName);
            float y = kCardEnds * u;
            for (const std::wstring& s : said.name)
                WinSay(q, z, kRoleCardName, pad, y + nl / 2, WordsAs(s, HandWord(r.name, hand)), z.cardName, -1), y += nl;
            for (const std::wstring& s : said.sub)
                WinSay(q, z, kRoleListRow, pad, y + z.labelLine / 2, WinText{s, r.sub.tone}, z.label, -1), y += z.labelLine;
            if (!(said.pic > 0 || said.offers || end))
                return;
            WinRule(q, pad, w - pad, y + air, 0.45f), y += 2 * air;
            const float line = std::max(said.pic, z.nameLine);
            float at = pad;
            if (said.pic > 0)
                q.ItemFoot(r.pic, PictureOf(c.in, r.pic), at + said.pic / 2, y + line / 2, said.pic, 1e9f, 1e9f, 1), at += said.pic + 6 * u;
            if (said.offers)
                WinSay(q, z, kRoleListRow, at, y + line / 2, r.cells.front().text, z.name, -1);
            if (end && said.two)
                WinSay(q, z, kRoleListRow, pad, y + line + z.labelLine / 2, *end, z.label, -1);
            else if (end) // (at the right, as on its small card)
                WinSay(q, z, kRoleListRow, w - pad, y + line / 2, *end, z.label, 1);
        });
    });
    // (a mark at each side that has more cards)
    for (const bool right : {false, true})
        if (a.lane > 0 && (right ? a.first + a.shown < static_cast<int>(l.rows.size()) : a.first > 0))
        {
            Hash k;
            k.I(54).I(look).F(a.lane).F(a.least).F(u).I(right ? 1 : 0);
            Kept(c, k.h, a.lane, a.least, right ? a.box.x1 - a.lane : a.box.x0, a.box.y1 - a.least, a.box, [&](Painter& q) {
                const float at = right ? a.lane - kCardLane / 2 * u : kCardLane / 2 * u; // (at the screen's side of its lane)
                const float m = a.least / 2, x0 = at + (right ? -4 : 4) * u, x1 = at + (right ? 5 : -5) * u, t = 3 * u, r = 10 * u;
                const float d = right ? t : -t;
                for (const float s : {-1.0f, 1.0f})
                    q.Fill({{x0, m + s * r}, {x0 + d, m + s * r}, {x1 + d, m}, {x1, m}}, kFamFrame, 0.3f, 0.95f, q.Out().v[kLInk]);
            });
        }
}
} // namespace h2
