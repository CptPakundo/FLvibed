// THE SIZING RULE of a page's panes measured by what they hold (h2_window.h WinPaneBy, WinBroad): how wide and how high each asks to be,
// which of its two arrangements the screen holds, what gives way where it does not, and the way from one count of lines to the next.
#include "h2_winlay.h"

namespace h2
{
bool Measured(const Window& w) { return w.frame == kFramePanes && !w.panes.empty(); }
std::vector<int> LinesOf(const Window& w)
{
    std::vector<int> n;
    for (const WinPane& q : w.panes)
        n.push_back(q.lines);
    return n;
}
namespace
{
// The panes of `w` as they stand in its first arrangement or its second (WinBroad), `lines` of each (the page's own count, or the one it
// had before: WinState::lineFrom)
std::vector<WinPane> Arranged(const Window& w, bool broad, const std::vector<int>& lines)
{
    std::vector<WinPane> out = w.panes;
    for (size_t i = 0; i < out.size(); ++i)
    {
        WinPane& q = out[i];
        q.lines = lines[i];
        if (!broad)
            continue;
        const WinBroad& b = q.broad;
        q.col = b.col >= 0 ? b.col : q.col, q.chars = b.chars > 0 ? b.chars : q.chars, q.upTo = b.upTo > 0 ? b.upTo : q.upTo;
        q.ofW = b.ofW > 0 ? b.ofW : q.ofW, q.ofH = b.ofH > 0 ? b.ofH : q.ofH;
        q.lines = b.lines > 0 ? b.lines : q.lines, q.fewest = b.fewest > 0 && q.fewest > 0 ? b.fewest : q.fewest;
    }
    return out;
}
size_t ColumnsOf(const std::vector<WinPane>& panes)
{
    size_t n = 0;
    for (const WinPane& q : panes)
        n = std::max(n, static_cast<size_t>(std::max(0, q.col)) + 1);
    return n;
}
const WinCard* CardIn(const Window& w, const WinPane& q) { return q.kind == kPaneCard && q.at >= 0 && q.at < static_cast<int>(w.cards.size()) ? &w.cards[static_cast<size_t>(q.at)] : nullptr; }
const PadPic* PadOf(const Window& w, const WinPane& q) { return q.kind == kPanePad && q.at >= 0 && q.at < static_cast<int>(w.pads.size()) ? &w.pads[static_cast<size_t>(q.at)] : nullptr; }
// (how wide a pane asks to be, in its own face; a list never narrower than its tabs, a page's acts as wide as the column they stand in)
// (what a pane is asked in: the frame and the model its buttons' glyphs are of, the screen's width)
struct In
{
    const FrameIn& in;
    const Model& m;
    float W = 0;
};
// (`tight`: at the least it names)
float AskedWide(Painter& p, const In& n, const WinSizes& z, const Window& w, const WinPane& asked, bool tight = false)
{
    WinPane q = asked;
    if (tight && q.least > 0)
        q.chars = std::min(q.chars, q.least);
    if (tight && q.leastW > 0)
        q.ofW = std::min(q.ofW, q.leastW);
    if (const WinList* l = ListOf(w, q))
    {
        WinListLay k = LayList(p, z, *l, {0, 0, 0, 0}, 0);
        if (q.pic > 0) // (the pane's rows have pictures: their column counted whatever list stands in it now)
        {
            WinList pics;
            pics.pics = true, k.wordsX = std::max(k.wordsX, LayList(p, z, pics, {0, 0, 0, 0}, 0).wordsX);
        }
        // (a row's second line holds as many more letters as it is smaller; where the table's floor holds it up, Small, it is what asks)
        const float words = std::max(WinChars(p, kRoleListRow, z.name, q.chars), WinChars(p, kRoleListRow, z.label, q.chars * z.k.name / z.k.label));
        return ceilf(std::max({words + k.wordsX - k.right, WinTabs(p, z, l->tabs, 0, 0, 2, nullptr) + 2 * TabKeyRoom(p, z, l->tabs, l->prev, l->next), TableNeed(p, z, *l)}) + 2 * z.inset);
    }
    if (const PadPic* k = PadOf(w, q))
        return PadNeed(p, z, *k) + 2 * z.inset;
    if (q.kind == kPaneFree)
        return ceilf((q.ofW > 0 ? q.ofW * n.W : WinChars(p, kRoleListRow, z.name, q.chars)) + 2 * z.inset);
    return CardIn(w, q) ? ceilf(WinCardNeeds(p, z, q, CardIn(w, q)).wide + 2 * z.inset) : 0;
}
// (its height without its lines, and a line's: px, its inset counted)
WinCardNeed AskedHigh(Painter& p, const In& n, const WinSizes& z, const Window& w, const WinPane& q, const WinCard* k, float wide)
{
    WinCardNeed d;
    if (const WinList* l = ListOf(w, q))
        d.chrome = ListHigh(p, z, *l, 0, q.feet), d.line = ListRow(p, z, *l);
    else if (const PadPic* b = PadOf(w, q))
        d.chrome = PadHigh(p, z, *b);
    else if (q.kind == kPaneFree) // (by its share of the screen it has no lines to lose: it never gives way)
        d.chrome = (q.ground ? WinHeadHigh(p, z) : 0) + (q.ofH > 0 ? roundf(q.ofH * z.H) : 0), d.line = q.ofH > 0 ? 0 : z.row;
    else if (q.kind == kPaneCard)
        d = WinCardNeeds(p, z, q, k, wide - 2 * z.inset), d.chrome -= HeadOver(w, q.at) ? WinHeadHigh(p, z) : 0;
    else if (q.kind == kPaneActs)
        d.chrome = ActsHigh(p, n.in, n.m, z, w, wide - 2 * z.inset);
    d.chrome += 2 * z.inset;
    return d;
}
// (two measured panes one after the other: the look's ornaments on the first's side `out` and the second's side `in` each in their own
// room, a line clear; never closer than `between`)
float PaneGap(Painter& p, const WinSizes& z, float between, int out, int in)
{
    const PanelSide was = p.Side();
    float most = 0;
    for (const PanelSide s : {kSideLeft, kSideGeneric, kSideRight})
        p.Stand(s), most = std::max(most, p.Reach(out) + p.Reach(in));
    p.Stand(was);
    return std::max(between, most > 0 ? ceilf(most + std::max(1.0f, z.u)) : 0.0f);
}
constexpr float kReadingMost = 90; // the longest line of a reading text, in characters
// The sizing rule's 8: `w` has a second arrangement, in more columns than its first, and `room` holds it. Of the panes' own numbers alone:
// no line count the page has made, no word of what a card of facts says
bool Holds(Painter& p, const In& of, const WinSizes& z, const Window& w, const std::vector<WinPane>& panes, bool broad, float least, const Box4& room, bool tight);
bool Broad(Painter& p, const In& of, const WinSizes& z, const Window& w, float least, const Box4& room)
{
    std::vector<WinPane> panes = Arranged(w, true, LinesOf(w));
    for (WinPane& q : panes) // (a free pane's room at its least: it gives way before the arrangement does)
        q.ofH = q.ofLeast > 0 ? std::min(q.ofH, q.ofLeast) : q.ofH;
    return ColumnsOf(panes) > ColumnsOf(w.panes) && Holds(p, of, z, w, panes, true, least, room, true);
}
// The size of the window's stat rows (WinSizes::Facts): the largest step at which it stands in the same arrangement as at the smallest and
// every column holds the fewest lines of each pane; the smallest where none does. Of the panes' own numbers, so that it is one size
// whatever is in hand. A window with no such rows: the largest (its words take what stands)
int FactStep(Painter& p, const In& of, const WinSizes& z, const Window& w, float least, const Box4& room)
{
    if (std::none_of(w.panes.begin(), w.panes.end(), [](const WinPane& q) { return q.by == kByFacts || q.facts > 0; }))
        return 2;
    WinSizes t = z;
    t.Facts(p, 0);
    const bool broad = Broad(p, of, t, w, least, room);
    for (int step = 2; step > 0; --step)
        if (t.Facts(p, step); Broad(p, of, t, w, least, room) == broad && Holds(p, of, t, w, Arranged(w, broad, LinesOf(w)), broad, least, room, false))
            return step;
    return 0;
}
// `panes` (the second arrangement's: `broad`) stand in `room`, each as wide as it asks (`tight`: as it must be) and with the fewest lines it may have
bool Holds(Painter& p, const In& of, const WinSizes& z, const Window& w, const std::vector<WinPane>& panes, bool broad, float least, const Box4& room, bool tight)
{
    const size_t cols = ColumnsOf(panes);
    const float under = PaneGap(p, z, least, 3, 1);
    std::vector<float> wide(cols, 0.0f), high(cols, -under);
    for (const WinPane& q : panes)
    {
        const size_t c = static_cast<size_t>(std::max(0, q.col));
        const WinCardNeed d = AskedHigh(p, of, z, w, q, q.by == kByFacts ? nullptr : CardIn(w, q), 0);
        const int fewest = broad && q.broad.fewest > 0 ? q.broad.fewest : q.fewest > 0 || broad ? q.fewest : q.lines;
        wide[c] = std::max(wide[c], AskedWide(p, of, z, w, q, tight)), high[c] += d.chrome - (tight && q.heading ? d.spare : 0) + static_cast<float>(fewest) * d.line + under;
    }
    float sum = PaneGap(p, z, least, 2, 0) * static_cast<float>(cols - 1);
    for (const float x : wide)
        sum += x;
    return sum <= room.x1 - room.x0 && *std::max_element(high.begin(), high.end()) <= room.y1 - room.y0 + 0.5f;
}
// The panes of `panes`, an arrangement of `w`'s
void PlaceMeasured(Painter& p, const In& of, const WinSizes& z, const Window& w, const std::vector<WinPane>& panes, float least, Lay& a)
{
    const float between = PaneGap(p, z, least, 2, 0), under = PaneGap(p, z, least, 3, 1);
    struct Need
    {
        float chrome = 0, line = 0; // its height without its lines, and a line's (px, its inset counted)
        float spare = 0;            // (of `chrome`: a line a heading's name never takes)
        int lines = 0, fewest = 0;
        float High() const { return chrome + static_cast<float>(lines) * line; }
    };
    const size_t n = panes.size();
    const float tall = a.box.y1 - a.box.y0, room = a.box.x1 - a.box.x0, sides = 2 * z.inset;
    const size_t cols = ColumnsOf(panes);
    auto col = [&](size_t i) { return static_cast<size_t>(std::max(0, panes[i].col)); };
    auto card = [&](const WinPane& q) { return CardIn(w, q); };
    // the widths: what each asks in its own face; too little width, each column narrower by its own share, down to the least it names, but a list's
    // never than its tabs on one line, a gap between two (WinTabs' second step): the others give way for it
    std::vector<float> wide(cols, 0.0f), tight(cols, 0.0f);
    std::vector<bool> stays(cols, false); // (a free pane's by its share of the screen, which gives way only to a least it names)
    for (size_t i = 0; i < n; ++i)
    {
        const WinPane& q = panes[i];
        wide[col(i)] = std::max(wide[col(i)], AskedWide(p, of, z, w, q)), stays[col(i)] = stays[col(i)] || (q.kind == kPaneFree && q.ofW > 0 && !(q.leastW > 0));
        if (q.least > 0 || q.leastW > 0)
            tight[col(i)] = std::max(tight[col(i)], AskedWide(p, of, z, w, q, true));
    }
    const float gaps = between * static_cast<float>(cols - 1);
    float sum = 0, held = 0;
    for (size_t c = 0; c < cols; ++c)
        sum += wide[c], held += stays[c] ? wide[c] : 0;
    if (sum + gaps > room && sum > held)
    {
        std::vector<float> least(cols, 0.0f);
        for (size_t i = 0; i < n; ++i)
            if (const WinPane& q = panes[i]; q.kind == kPaneList && q.at >= 0 && q.at < static_cast<int>(w.lists.size()))
                if (const WinList& l = w.lists[static_cast<size_t>(q.at)]; !l.tabs.empty())
                    least[col(i)] = std::max(least[col(i)], ceilf(WinTabs(p, z, l.tabs, 0, 0, 1, nullptr) + 2 * TabKeyRoom(p, z, l.tabs, l.prev, l.next)) + sides);
        if (FoldCard(w)) // (its two lists change widths with the hand: each has room for the wider head of the two)
        {
            const float head = std::max(HeadNeed(p, z, *ListOf(w, w.panes[0])), HeadNeed(p, z, *ListOf(w, w.panes[2])));
            for (const size_t i : {size_t{0}, size_t{2}})
                least[col(i)] = std::max(least[col(i)], head > 0 ? head + sides : 0);
        }
        // (the same share of the way from what it asks to its least for each; not even the leasts have room: each its share of that)
        const auto narrowed = [&](size_t c) {
            float must = 0;
            for (size_t i = 0; i < cols; ++i)
                must += stays[i] ? 0 : tight[i];
            const float have = std::max(0.0f, room - gaps - held);
            return have < must ? tight[c] * have / must : tight[c] + (wide[c] - tight[c]) * (have - must) / std::max(1.0f, sum - held - must);
        };
        for (size_t c = 0; c < cols;) // (one that stays leaves the others less: asked again from the first)
            if (!stays[c] && least[c] > 0 && narrowed(c) < least[c] && held + least[c] < room - gaps)
                sum += least[c] - wide[c], held += least[c], wide[c] = least[c], stays[c] = true, c = 0;
            else
                ++c;
        std::vector<float> to = wide;
        for (size_t c = 0; c < cols; ++c)
            to[c] = stays[c] ? wide[c] : floorf(narrowed(c));
        wide = to;
        sum = room - gaps;
    }
    auto wider = [&](size_t c, float to) { // (into the width still free)
        to = std::min(to, floorf(wide[c] + room - gaps - sum));
        sum += std::max(0.0f, to - wide[c]), wide[c] = std::max(wide[c], to);
    };
    // (the sizing rule's 9: a card of numbers as wide as its name on one line, first of all)
    for (size_t i = 0; i < n; ++i)
        if (const WinCard* k = card(panes[i]); k && panes[i].by == kByFacts && !(panes[i].upTo > 0) && sum + gaps < room)
            wider(col(i), ceilf(WinWidth(p, kRoleCardName, k->name.s, z.cardName)) + 1 + sides);
    for (const int by : {static_cast<int>(kByFacts), static_cast<int>(kByText)})
        for (size_t i = 0; i < n; ++i)
            if (WinPane q = panes[i]; q.by == by && q.upTo > 0 && sum + gaps < room)
            {
                q.chars = q.upTo;
                wider(col(i), floorf(WinCardNeeds(p, z, q, card(q)).wide) + sides);
            }
    // the heights: its lines, a page's acts as high as they are said
    std::vector<Need> need(n);
    for (size_t i = 0; i < n; ++i)
    {
        const WinPane& q = panes[i];
        Need& d = need[i];
        d.lines = std::max(1, q.lines), d.fewest = q.fewest > 0 ? std::min(q.fewest, d.lines) : d.lines;
        const WinCardNeed k = AskedHigh(p, of, z, w, q, card(q), wide[col(i)]);
        d.chrome = k.chrome, d.line = k.line, d.spare = q.heading ? k.spare : 0;
        if (!(k.line > 0))
            d.lines = d.fewest = 0;
    }
    std::vector<bool> gone(n, false); // (a card of words with no room left at its fewest: it stands nowhere)
    auto column = [&](size_t c) {
        float h = -under;
        for (size_t i = 0; i < n; ++i)
            h += col(i) == c && !gone[i] ? need[i].High() + under : 0;
        return std::max(0.0f, h);
    };
    // (too little height: a heading's spare line, then a free pane's room, as far as it names a least; then the facts' last lines, then a text's, then a
    // list's rows, then the room of a free pane that gives it last)
    const auto past = [&](size_t i) { return std::max(0.0f, ceilf(column(col(i)) - tall)); };
    const auto picture = [&](bool last) {
        for (size_t i = 0; i < n; ++i)
            if (const WinPane& q = panes[i]; q.kind == kPaneFree && q.last == last && q.ofLeast > 0 && q.ofH > q.ofLeast)
                need[i].chrome -= std::min(past(i), roundf((q.ofH - q.ofLeast) * z.H));
    };
    for (size_t i = 0; i < n; ++i)
        need[i].chrome -= std::min(past(i), need[i].spare);
    picture(false);
    std::vector<bool> lost(cols, false);
    std::vector<float> most(cols, 0.0f);
    for (size_t c = 0; c < cols; ++c)
        for (const int by : {static_cast<int>(kByFacts), static_cast<int>(kByText), static_cast<int>(kByRows)})
            for (size_t i = 0; i < n; ++i)
                while (panes[i].by == by && col(i) == c && need[i].lines > need[i].fewest && column(c) > tall + 0.5f)
                    --need[i].lines, lost[c] = lost[c] || by != kByRows;
    picture(true);
    // (and where a column does not hold the fewest of each: no pane of it is cut to a strip, its words that may give way leave it whole)
    for (size_t i = n; i-- > 0;)
        if (const size_t c = col(i); panes[i].kind == kPaneCard && panes[i].by == kByText && panes[i].fewest > 0 && !panes[i].verb && column(c) > tall + 0.5f)
            for (size_t j = 0; j < n && !gone[i]; ++j)
                gone[i] = j != i && col(j) == c && !gone[j];
    for (size_t i = 0; i < n; ++i) // (the lines a column gave up for them come back into that room)
        while (std::find(gone.begin(), gone.end(), true) != gone.end() && !gone[i] && need[i].line > 0 && need[i].lines < panes[i].lines && column(col(i)) + need[i].line <= tall + 0.5f)
            ++need[i].lines;
    // (a column whose words or facts lost lines to the height takes the width still free, to kReadingMost characters of a line: more of a
    // long text stands. By the lines asked alone, so never by the row or the tab)
    const size_t takers = static_cast<size_t>(std::count(lost.begin(), lost.end(), true));
    float open = room - gaps;
    for (const float x : wide)
        open -= x;
    for (size_t i = 0; i < n && takers && open >= 1; ++i)
        if (WinPane q = panes[i]; lost[col(i)] && (q.by == kByText || q.by == kByFacts))
        {
            q.chars = std::max(q.chars, kReadingMost);
            most[col(i)] = std::max(most[col(i)], floorf(WinCardNeeds(p, z, q, card(q)).wide) + sides);
        }
    for (size_t c = 0; c < cols; ++c)
        if (lost[c])
            wide[c] = std::max(wide[c], std::min(most[c], floorf(wide[c] + open / static_cast<float>(takers))));
    float beside = 0, high = 0; // (the columns with no list in them)
    for (size_t c = 0; c < cols; ++c)
        if (std::none_of(panes.begin(), panes.end(), [&](const WinPane& q) { return (q.kind == kPaneList || q.kind == kPaneFree) && q.col == static_cast<int>(c); }))
            beside = std::max(beside, column(c));
    // (a column of one card that ends less than three of its lines over the longest column of cards, then over the longest of all, ends
    // level with it: a near miss reads as a fault; STATUS's two cards, as they were drawn)
    // (the near miss by the widest line of them: two that end level go on together)
    float longest = 0, line = 0;
    for (size_t c = 0; c < cols; ++c)
        longest = std::max(longest, column(c));
    for (size_t i = 0; i < n; ++i)
        line = panes[i].by == kByText || panes[i].by == kByFacts ? std::max(line, need[i].line) : line;
    for (const float to : {std::min(beside, tall), std::min(longest, tall)})
        for (size_t i = 0; i < n; ++i)
            if (const float less = to - column(col(i)); (panes[i].by == kByText || panes[i].by == kByFacts) && less > 0 && less < 3 * line &&
                                                        std::abs(need[i].High() - column(col(i))) < 0.5f)
                need[i].chrome += less;
    // (a list never shorter than the columns beside it, another list's too: their feet stand level while it is short)
    for (size_t c = 0; c < cols; ++c)
        high = std::max(high, std::min(tall, column(c)));
    // (where a pane is left free, that alone takes what is over: a list then ends with its rows)
    const bool free = std::any_of(panes.begin(), panes.end(), [](const WinPane& q) { return q.kind == kPaneFree; });
    for (size_t i = 0; i < n; ++i)
        if (panes[i].kind == (free ? kPaneFree : kPaneList) || panes[i].kind == kPanePad) // (a pad's drawing grows into it)
            if (const float less = high - column(col(i)); less > 0)
                need[i].chrome += less;
    float group = gaps;
    for (const float x : wide)
        group += x;
    const float x0 = roundf(a.box.x0 + (room - group) * w.ax), y0 = roundf(a.box.y0 + (tall - high) * w.ay);
    std::vector<float> left(cols, x0), down(cols, y0);
    for (size_t c = 1; c < cols; ++c)
        left[c] = left[c - 1] + wide[c - 1] + between;
    for (size_t i = 0; i < n; ++i)
    {
        const size_t c = col(i);
        WinSpot s;
        if (gone[i] || !(down[c] + sides < y0 + tall)) // (none of it would stand over the prompts: an empty box, not one upside down)
        {
            a.spots.push_back(s);
            continue;
        }
        s.box = {roundf(left[c]), roundf(down[c]), roundf(left[c] + wide[c]), roundf(std::min(y0 + tall, down[c] + need[i].High()))}; // (never past the prompts)
        s.in = {s.box.x0 + z.inset, s.box.y0 + z.inset, s.box.x1 - z.inset, s.box.y1 - z.inset};
        a.spots.push_back(s), down[c] += need[i].High() + under;
    }
    a.box = {x0, y0, roundf(x0 + group), roundf(y0 + high)};
}
} // namespace
const WinPane* HeadOver(const Window& w, int at)
{
    for (const WinPane& q : w.panes)
        if (q.kind == kPaneFree && q.ground && q.at == at)
            return &q;
    return nullptr;
}
void PlacePanes(Painter& p, const FrameIn& in, const Model& m, const WinSizes& sizes, const Window& w, float between, const Grown& g, Lay& a)
{
    WinSizes z = sizes;
    if (!CardsOf(w))
        z.Facts(p, a.factStep = FactStep(p, {in, m, a.box.x1 - a.box.x0 + 2 * z.edge}, z, w, between, a.box));
    // (cards side by side: as wide as the room, as high as the tallest of them stands grown, along the room's foot - so none of them moves it)
    if (const WinList* l = CardsOf(w))
    {
        const WinCardsLay k = LayCards(p, in, z, *l, a.box, 0);
        float high = k.least;
        for (const WinRow& r : l->rows)
            high = std::max(high, WinCardHigh(p, z, r, k));
        a.box.y0 = roundf(std::max(a.box.y0, a.box.y1 - high));
        for (size_t i = 0; i < w.panes.size(); ++i)
            a.spots.push_back(w.panes[i].kind == kPaneRow ? WinSpot{a.box, a.box} : WinSpot{});
        return;
    }
    Lay was;
    was.box = a.box;
    // (which of its two arrangements: the sizing rule's 8. The same panes in the same order, so a spot is a pane's in either)
    const In of{in, m, a.box.x1 - a.box.x0 + 2 * z.edge}; // (the room is the screen between its edges: LayOf)
    const bool broad = Broad(p, of, z, w, between, a.box);
    PlaceMeasured(p, of, z, w, Arranged(w, broad, LinesOf(w)), between, a);
    if (!(g.open < 1) || !g.from || g.from->size() != w.panes.size())
        return;
    PlaceMeasured(p, of, z, w, Arranged(w, broad, *g.from), between, was);
    for (size_t i = 0; i < a.spots.size(); ++i)
        for (Box4 WinSpot::*b : {&WinSpot::box, &WinSpot::in})
            (a.spots[i].*b).y0 = roundf((was.spots[i].*b).y0 + ((a.spots[i].*b).y0 - (was.spots[i].*b).y0) * g.open),
            (a.spots[i].*b).y1 = roundf((was.spots[i].*b).y1 + ((a.spots[i].*b).y1 - (was.spots[i].*b).y1) * g.open);
}
} // namespace h2
