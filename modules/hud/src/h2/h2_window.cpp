// HUD 2's windows (plan_050 unit 13): one kind, kElWindow, draws any description of h2_window.h - a docked page, a menu, a
// pop-up - in the house's own panel with the flight panels' painter. Its place, its frame, its panes and what gives way are
// the description's; its files only measure (h2_winlay.h names them). Here: what a window keeps from frame to frame, its measure,
// its keys and its paint. The chrome (panels, the darkened scene) is the element's kept block, its
// standing words (titles, column heads, tabs, prompts) its words block, every list row and card part a kept sub-block
// (h2_list.cpp, h2_card.cpp), so a step down a list makes the row in hand's mark and the card, nothing else.
#include "h2_shipcell.h"
#include "h2_winlay.h"
#include "ui/ease.h" // (Glide)

#include <cstring>
#include <memory>
#include <optional>

namespace h2
{
namespace
{
bool ShipPane(const Window& w) { return std::any_of(w.panes.begin(), w.panes.end(), [](const WinPane& q) { return q.ship; }); }
int IndexOf(const Row& r) { return r.id && !strncmp(r.id, "window", 6) ? r.id[6] - '0' : -1; }
const Window* WindowOf(const Model& m, const Row& r)
{
    const int i = IndexOf(r);
    return i >= 0 && i < static_cast<int>(m.windows.size()) ? &m.windows[static_cast<size_t>(i)] : nullptr;
}
// what the window keeps from frame to frame: where each list stands (the scroll follows the row in hand); the look it was
// measured with (its key in every block's)
struct WinState
{
    struct ListWas // what is kept of each list from frame to frame
    {
        float first = 0;   // the row at its top
        uint64_t hand = 0; // a slim list's row in hand by its id (0 none), its number, how far under the top it stood (under 0: out of sight)
        int at = -1;
        float down = -1;
        uint64_t sayOf = 0; // how its rows stand (RowsOf), and what that was measured from
        RowsSay say;
    };
    std::vector<ListWas> lists;
    std::vector<WinLines> texts; // its cards' long words, broken into lines
    uint64_t look = 0;
    uint64_t fitOf = 0, fit = 0; // how its tabs stand, as a key, and what that was measured from
    uint64_t boxOf = 0, box = 0; // the panel of a window fitted to its words (a boxed one: where its pieces stand too), the same way
    bool cut = false;            // (Lay::cut of that panel)
    bool even = false;           // the side not in hand is written as the other is (WinLook::Even)
    uint64_t coverOf = 0;        // the pop-up's panel over it (CoverOf), the same way
    Box4 cover;
    // the widths on their way to the list in hand (WinLook::handGrow): how far, 1 the left list's, 0 the right one's, under 0 a
    // page where none grows; how fast (a second); at which time, and of which window
    int glow = -1; // the live slot of what is being placed (Glow), -1 none: its light goes on without a paint
    float hand = -1, speed = 0;
    double handAt = 0;
    std::string handOf;
    // a page's card on its way to its folded height (WinCard::folded), in the same step: 1 folded, 0 whole, under 0 no card; that
    // height, and what it was measured from
    float fold = -1, foldSpeed = 0, foldHigh = 0;
    uint64_t foldOf = 0;
    // a card's picture strip (WinCard::picStrip) on its way open or shut, in the same step: how far, how fast
    float pic = -1, picSpeed = 0;
    uint64_t seenOf = 0; // (its picture's seen part, WinSeenOf, and of which picture: read once a picture)
    WinPicSeen seen;
    // a row of cards (kPaneRow): the card at its left; the one in hand growing (its row's id) and the one it left shrinking from as far as
    // it had grown, in the same step (grow 0 to 1)
    int firstCard = 0;
    float grow = 1, growSpeed = 0, leftFrom = 0;
    std::string growOf, leftOf;
    // a page's measured panes (WinPaneBy): the lines each counts, what they counted before and how far they have come from there, in the
    // same step; where they stand, as a key (its numbers' words too: one on two lines makes its panel higher), and what that was read from
    std::vector<int> lines, lineFrom;
    float open = 1, openSpeed = 0;
    uint64_t standOf = 0, stand = 0;
    uint64_t ship = 0; // the own ship's picture as the host handed it in (ShipPics::Key), 0 none
    bool OnItsWay(float to) const { return hand != to; }
};
WinState& StateOf(ElementOut& e)
{
    if (!e.kindState)
        e.kindState = std::make_shared<WinState>();
    return *static_cast<WinState*>(e.kindState.get());
}

// the light of what is being placed at this moment of its breath (Glow): never dark
constexpr float kGlowLow = 0.35f;
float GlowLight(const Model& m, const LifeNow* life) { return kGlowLow + (1 - kGlowLow) * PlacingBreath(m.given.t, life && life->moves); }

// which list of a page the widths go to (WinState::hand): 1 the left one's, 0 the right one's, 0.5 neither in hand or both; under
// 0: not a page of a list, a card and a list, or a look that grows none
float HandOf(const WinLook& k, const Window& w)
{
    if (!(k.handGrow > 0) || !FoldCard(w))
        return -1;
    // (neither dimmed: the hand is on the one with a row in hand - BEST PRICES stands for a while where the resting list stood, and opens
    // in its very place, no panel moved: OW 1984)
    const WinList *a = ListOf(w, w.panes[0]), *b = ListOf(w, w.panes[2]);
    if (a->resting != b->resting)
        return a->resting ? 0.0f : 1.0f;
    return (a->focus < 0) == (b->focus < 0) ? 0.5f : a->focus < 0 ? 0.0f : 1.0f;
}
// a frame's step of that way, `dt` s: the one spring (core\ui\ease.h Glide), over in `ms`: what is left then is half a pixel, and it stands
// a card's picture strip (WinCard::picStrip): its way open or shut this many times the hand's
constexpr float kPicSlower = 2.0f;
void HandStep(float& at, float& speed, float to, double dt, bool moves, float ms)
{
    if (!moves || !(dt > 0 && dt < 1) || !(ms > 0) || at < 0)
        return void((at = to, speed = 0));
    uiease::Glide(at, speed, to, static_cast<float>(dt), ms / 1000);
    if (fabsf(at - to) < uiease::kGlideLeft && fabsf(speed) < uiease::kGlideLeft * uiease::kGlideRate * 1000 / ms)
        at = to, speed = 0;
    at = std::min(1.0f, std::max(0.0f, at));
}
} // namespace

const std::vector<TopPanel>& TopPanelsOf(const Model& m, const FrameIn& in, Painter& p, float u, float W, float H, TopPanels& kept)
{
    const auto stands = [](const Window& w) { return !w.top && w.frame == kFrameWindow && w.panes.empty() && w.by.Empty() && w.ay < 0.25f && w.under.empty(); };
    Hash of;
    of.Bytes(&p.LookOf(), sizeof(Look)).F(u).F(W).F(H).I(p.VoiceOf()).Fact(m.input.family).I(in.windows ? static_cast<int64_t>(LookKey(*in.windows)) : 0);
    for (size_t i = 0; i < m.windows.size(); ++i)
        if (stands(m.windows[i]))
            of.I(static_cast<int64_t>(i)).I(static_cast<int64_t>(WinKeyOf(m.windows[i], false)));
    if (of.h == kept.key)
        return kept.at;
    kept.key = of.h, kept.at.clear();
    if (!in.windows)
        return kept.at;
    const ReadingAs reads(p);
    const WinSizes z(p, *in.windows, u, H, EdgeGapPx(*in.layout, H));
    for (size_t i = 0; i < m.windows.size(); ++i)
        if (stands(m.windows[i]))
            if (const Box4 b = LayOf(p, in, m, z, m.windows[i], W, H).box; b.x1 > b.x0)
                kept.at.push_back({static_cast<int>(i), b.x0, b.y0, b.x1, b.y1});
    return kept.at;
}
Size MeasureWindow(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u, float, float W, float H, int)
{
    Size s;
    const Window* const w = WindowOf(m, row);
    e.top = w ? w->top : e.top && e.fade > 0; // (one on its way out is still what it was: over the page, its dark its own)
    if (!w)
    {
        s.none = "no window";
        return s;
    }
    if (w->frame == kFrameNone && w->panes.empty() && std::any_of(w + 1, m.windows.data() + m.windows.size(), [](const Window& q) { return q.top; }))
    {
        s.none = "a pop-up's buttons stand in place of its own"; // (a prompt lane: none of them does anything now)
        return s;
    }
    if (!in.windows)
    {
        s.none = "no windows look handed in (the shipped looks\\windows.tsv; bench --windows)", s.need = "windows";
        return s;
    }
    const ReadingAs reads(p);
    WinState& st = StateOf(e);
    st.look = LookKey(*in.windows);
    st.ship = in.ships && ShipPane(*w) ? Hash().I(static_cast<int64_t>(in.ships->Key(kOwnShip, kCellOwn))).I(1).h : 0; // (not handed in is another than not there yet: a frame the worker made asks for none)
    st.even = in.windows->Even();
    if (st.glow >= 0 && st.glow < static_cast<int>(e.slotsUsed)) // (the breath: the slot drawn at another light, nothing painted)
        e.slots[static_cast<size_t>(st.glow)].light = GlowLight(m, e.life);
    // (its panes' widths: once a frame, a window's measure being asked once - h2_kinds.h KindFns::measure. At once where the motion is
    // reduced or off, where it was not drawn the frame before, and while the clock stands: the flight panels' rule, Frame::Grow)
    const double since = st.handOf == w->id ? m.given.t - st.handAt : 0;
    if (const float to = HandOf(*in.windows, *w); to < 0)
        st.hand = -1, st.speed = 0;
    else
        HandStep(st.hand, st.speed, to, since, e.life && e.life->moves, in.windows->handMs);
    if (const WinCard* k = FoldCard(*w); !k)
        st.fold = -1, st.foldSpeed = 0;
    else
    {
        HandStep(st.fold, st.foldSpeed, k->folded ? 1.0f : 0.0f, since, e.life && e.life->moves, in.windows->handMs);
        Hash of; // (of no word of the thing in hand: its foot stands)
        of.I(static_cast<int64_t>(st.look)).Bytes(&p.LookOf(), sizeof(Look)).F(u).F(W).F(H);
        if (st.fold > 0 && st.foldOf != of.h)
        {
            WinSizes z(p, *in.windows, u, H, EdgeGapPx(*in.layout, H));
            z.Facts(p, LayOf(p, in, m, z, *w, W, H).factStep);
            st.foldOf = of.h, st.foldHigh = WinFoldHigh(p, z);
        }
    }
    if (Measured(*w))
    {
        if (std::vector<int> n = LinesOf(*w); n != st.lines)
            st.open = st.lines.size() == n.size() ? 0.0f : 1.0f, st.openSpeed = 0, st.lineFrom = st.lines, st.lines = std::move(n);
        HandStep(st.open, st.openSpeed, 1, since, e.life && e.life->moves, in.windows->handMs);
        Hash of;
        of.I(static_cast<int64_t>(st.look)).Bytes(&p.LookOf(), sizeof(Look)).F(u).F(W).F(H).F(w->ax).F(w->ay);
        for (const WinPane& q : w->panes)
            of.I(static_cast<int64_t>(WinKeyOf(q)));
        for (const WinCard& k : w->cards) // (words among its facts, a name on two lines: WinCardNeeds)
            of.I(std::any_of(k.stats.begin(), k.stats.end(), [](const WinStat& q) { return q.wrap > 1; }));
        for (const WinList& l : w->lists) // (its tabs' width, and which of its fixed lines stand: ListHigh)
        {
            of.I(l.pics).I(!l.title.s.empty()).I(!l.note.s.empty()).I(!l.foot.s.empty() || !l.footNote.s.empty()).I(!l.cartAct.word.empty()).I(!l.sums.empty());
            of.I(l.slim).I(static_cast<int64_t>(WinKeyOf(l.prev))).I(static_cast<int64_t>(WinKeyOf(l.next)));
            for (const WinTab& t : l.tabs)
                of.S(t.word).S(t.over).I(t.icon.empty());
            for (const WinCol& t : l.cols)
                of.S(t.word).F(t.chars);
            of.I(l.nameLines).I(std::any_of(l.rows.begin(), l.rows.end(), [](const WinRow& r) { return FieldOf(r) != nullptr; })); // (its rows' height: ListRow)
        }
        for (const PadPic& k : w->pads) // (its columns are as wide as its widest name)
        {
            of.S(k.widest).I(k.family);
            for (const auto& side : k.side)
                for (const PadName& n : side)
                    of.S(n.word);
        }
        if (const WinList* l = CardsOf(*w)) // (its tallest card's height: PlacePanes)
            for (const WinRow& q : l->rows)
                of.I(static_cast<int64_t>(WinKeyOf(q)));
        for (const WinPane& q : w->panes)
            if (q.by == kByFacts && q.at >= 0 && q.at < static_cast<int>(w->cards.size()))
                of.S(w->cards[static_cast<size_t>(q.at)].name.s);
        if (st.standOf != of.h)
        {
            Hash stand;
            for (const WinSpot& q : LayOf(p, in, m, WinSizes(p, *in.windows, u, H, EdgeGapPx(*in.layout, H)), *w, W, H).spots)
                stand.F(q.box.x0).F(q.box.y0).F(q.box.x1).F(q.box.y1);
            st.standOf = of.h, st.stand = stand.h;
        }
    }
    // (a card's picture strip: open while the pointer is on it or it was asked open; under a calm motion at once - WinCard::picStrip)
    const WinPane* stripPane = nullptr;
    for (const WinPane& q : w->panes)
        if (!stripPane && q.kind == kPaneCard && q.pic > 0 && q.at >= 0 && q.at < static_cast<int>(w->cards.size()) && w->cards[static_cast<size_t>(q.at)].picStrip)
            stripPane = &q;
    if (!stripPane)
        st.pic = -1, st.picSpeed = 0;
    else
    {
        const bool pointed = w->pointed && w->pointed == WinSubject({IndexOf(row), kPartPic, stripPane->at, 0});
        HandStep(st.pic, st.picSpeed, pointed || w->cards[static_cast<size_t>(stripPane->at)].picOpen ? 1.0f : 0.0f, since, e.life && e.life->moves, in.windows->handMs * kPicSlower);
    }
    if (const WinList* cards = CardsOf(*w))
    {
        const std::string of = cards->focus >= 0 && cards->focus < static_cast<int>(cards->rows.size()) ? cards->rows[static_cast<size_t>(cards->focus)].id : std::string();
        if (of != st.growOf)
            st.leftOf = st.growOf, st.leftFrom = st.growOf.empty() ? 0.0f : st.grow, st.growOf = of, st.grow = 0, st.growSpeed = 0;
        HandStep(st.grow, st.growSpeed, 1, since, e.life && e.life->moves, in.windows->handMs);
    }
    if (st.handOf != w->id)
        st.handOf = w->id;
    st.handAt = m.given.t;
    // (how its tabs stand is in the key, and those of the windows it hangs under: they follow another window's words.
    // Measured when a word or the look changes: an unchanged frame looks no letter up)
    bool tabbed = !w->tabs.empty();
    EachAbove(m, *w, [&](const Window& q) { tabbed = tabbed || !q.tabs.empty(); });
    if (tabbed)
    {
        Hash of;
        of.I(static_cast<int64_t>(st.look)).Bytes(&p.LookOf(), sizeof(Look)).Fact(m.input.family);
        for (const Window& q : m.windows)
            if (q.panes.empty())
                of.I(static_cast<int64_t>(WinKeyOf(q)));
        if (st.fitOf != of.h)
        {
            Hash fit;
            const WinSizes z(p, *in.windows, u, H, EdgeGapPx(*in.layout, H));
            auto add = [&](const Window& q) {
                if (q.tabs.empty())
                    return;
                const TabFit t = TabsOf(p, in, m, z, q, W);
                fit.I(t.step).I(t.lines ? 1 : 0).I(t.first).I(t.shown);
            };
            add(*w), EachAbove(m, *w, add);
            st.fitOf = of.h, st.fit = fit.h;
        }
        st.look = Hash().I(static_cast<int64_t>(st.look)).I(static_cast<int64_t>(st.fit)).h;
    }
    // (its panel is sent again only when its words ask for another one: a price beside the credits changes with each row in hand)
    if (w->panes.empty() || Boxed(*w))
    {
        Hash of;
        of.I(static_cast<int64_t>(st.look)).Bytes(&p.LookOf(), sizeof(Look)).Fact(m.input.family).I(static_cast<int64_t>(WinKeyOf(*w, true, true, 0, false))).F(u).F(W).F(H);
        if (LettersOf(*w)) // (it stands by a field of a window before it)
            for (const Window* q = m.windows.data(); q < w; ++q)
                of.I(static_cast<int64_t>(WinKeyOf(*q)));
        if (st.boxOf != of.h)
        {
            const Lay a = LayOf(p, in, m, WinSizes(p, *in.windows, u, H, EdgeGapPx(*in.layout, H)), *w, W, H);
            Hash box;
            box.F(a.box.x0).F(a.box.y0).F(a.box.x1).F(a.box.y1);
            for (const WinSpot& q : a.spots)
                box.F(q.in.x0).F(q.in.y0).F(q.in.x1).F(q.in.y1);
            st.boxOf = of.h, st.box = w->frame == kFrameNone ? 1 : box.h, st.cut = a.cut;
        }
        if (Boxed(*w) && st.cut)
            e.gave = "some of its words cut: no room for them on this screen";
    }
    // (the pop-up over it: found again when one of those after it says another word)
    {
        Hash of;
        of.I(static_cast<int64_t>(st.look)).Bytes(&p.LookOf(), sizeof(Look)).Fact(m.input.family).F(u).F(W).F(H);
        for (const Window* q = w + 1; q < m.windows.data() + m.windows.size(); ++q)
            if (q->top)
                of.I(static_cast<int64_t>(WinKeyOf(*q)));
        if (st.coverOf != of.h)
            st.coverOf = of.h, st.cover = CoverOf(p, in, m, WinSizes(p, *in.windows, u, H, EdgeGapPx(*in.layout, H)), *w, W, H);
    }
    s.w = W, s.h = H; // (the whole screen: its description says where it stands, and no panel gives way to it)
    return s;
}

static bool RunsUnder(const Model& m, const Window& w) // (a pop-up is as live as what it stands over, whoever describes it)
{
    return w.runsOn || (w.top && std::any_of(m.windows.begin(), m.windows.end(), [](const Window& q) { return q.runsOn; }));
}
// How dark a page the game runs on behind (Window::runsOn) has made the scene under `w`, its own dim (`own`) with it: the most of its windows'
// dims, then each pop-up's up to and with `w` - of its darker dim only what is left to the one value (kRunsOnGround), so that no pop-up over
// a page, nor over another, hides more of the game than the page may
static float FrameDim(const Model& m, const WinLook& k, const Window& w, float& own)
{
    float under = 0;
    for (const Window& q : m.windows)
        if (q.runsOn && q.dim && !q.live && !q.top)
            under = std::max(under, std::min(k.dim, kRunsOnGround));
    own = w.live || w.top || !w.dim ? 0 : std::min(k.dim, kRunsOnGround);
    if (!w.top)
        return std::max(under, own);
    for (const Window& q : m.windows)
    {
        const float left = std::max(0.0f, 1 - (1 - kRunsOnGround) / (1 - under)), dim = q.top && !q.live ? std::min(k.popDim, left) : 0;
        under = 1 - (1 - under) * (1 - dim), own = dim;
        if (&q == &w)
            break;
    }
    return under;
}

void KeysWindow(const Model& m, const ElementOut& e, Hash& kept, Hash& words, Hash& live)
{
    const Window* w = e.row ? WindowOf(m, *e.row) : nullptr;
    if (!w)
        return;
    // (everything but the rows and the cards; a question's: its title and its words, what runs out is drawn with the live pieces)
    Hash asked;
    asked.I(static_cast<int64_t>(WinKeyOf(w->title))).I(w->risk).I(w->first);
    for (const WinPara& t : w->paras)
        asked.I(static_cast<int64_t>(WinKeyOf(t)));
    const int64_t said = static_cast<int64_t>(Asks(*w) ? asked.h : WinKeyOf(*w, false));
    const WinState* st = static_cast<const WinState*>(e.kindState.get()); // (MeasureWindow's, this frame)
    const int64_t look = st ? static_cast<int64_t>(st->look) : 0;
    // (which side is in hand is no word of theirs where both are written alike: a change of sides makes no heading again)
    words.I(look).I(st && st->even ? static_cast<int64_t>(WinKeyOf(*w, false, false)) : said).Fact(m.input.family);
    kept.I(look).I(st ? static_cast<int64_t>(st->ship) : 0);
    // its panels: where they stand
    kept.I(w->dim ? 1 : 0).I(w->top ? 1 : 0).I(w->frame);
    if (RunsUnder(m, *w)) // (its grounds see-through: the game runs on behind it or under it, OW 2455; nothing added otherwise, so a paused page's
                          // key is as ever. What FrameDim goes by: a page's dim, and the pop-ups before this one)
        kept.I(2455).I(w->runsOn ? 1 : 0).I(std::any_of(m.windows.begin(), m.windows.end(), [](const Window& q) { return q.runsOn && q.dim && !q.live && !q.top; }))
            .I(w->top ? std::count_if(m.windows.data(), w, [](const Window& q) { return q.top && !q.live; }) : 0);
    if (w->panes.empty() || Boxed(*w)) // (its words stand where its rows leave them, the note at its right end)
        words.I(st ? static_cast<int64_t>(st->box) : 0);
    if (w->panes.empty() || Boxed(*w))
        kept.I(st ? static_cast<int64_t>(st->box) : said);
    else
    {
        kept.F(w->ax).F(w->ay).F(w->by.x0).F(w->by.y0).F(w->by.x1).F(w->by.y1);
        EachAbove(m, *w, [&](const Window& q) { // (what those windows' feet follow: the lines they have, not their words)
            kept.F(q.ay).I(!q.title.s.empty() || !q.note.s.empty()).I(!q.facts.empty()).I(!q.tabs.empty()).I(!q.acts.empty());
        });
        for (const WinPane& q : w->panes)
            kept.I(static_cast<int64_t>(WinKeyOf(q))); // (where they stand by it: `stand`, below)
    }
    live.I(look).I(static_cast<int64_t>(WinKeyOf(*w, true))).Fact(m.input.family);
    if (st && CardsOf(*w)) // (its cards on their way up and down)
        live.F(st->grow).F(st->grow < 1 ? st->leftFrom : 0);
    if (st && Measured(*w))
        for (Hash* h : {&kept, &words, &live})
            h->I(static_cast<int64_t>(st->stand)).F(st->open);
    if (st && st->hand >= 0) // (its panes' widths on their way: panels, headings and rows all stand by them)
        for (Hash* h : {&kept, &words, &live})
            h->F(st->hand);
    if (st && st->fold > 0) // (its card's foot on its way, the dark behind the page open under it)
        for (Hash* h : {&kept, &live})
            h->F(st->fold).F(st->foldHigh);
    if (st) // (a pop-up over it: its pieces there are not drawn, its panels too, and drawn again when it goes)
        for (Hash* h : {&kept, &live})
            h->F(st->cover.x0).F(st->cover.y0).F(st->cover.x1).F(st->cover.y1);
}

namespace
{
// The letters any card's text may hold; those of another alphabet are placed as the page's own texts have them
struct Letters
{
    wchar_t first, last;
};
constexpr Letters kLetters[] = {
    {L'!', L'~'},
    {0x00A1, 0x00FF}, // the western accents and signs (an English text has them too)
    {0x2013, 0x2026}, // dashes, curled quotes, the ellipsis
};
// Everything its rows and their cards can show, put in the texture when the page opens or its rows are others (the words
// block's key: another class of goods): each picture, each letter of the rows and of a card's name, a card's text any
// Western letter (kLetters), and of another alphabet every letter once the page shows one (letters::Alphabet). So no scroll and no other
// row in hand makes the texture grow, which makes every block again (12.8 ms at 3840 x 2160, where a frame is 0.3) - but Chinese and
// Japanese signs, too many to place ahead: each new one is a letter made by use, and the texture grows with them, twice at most
void PlaceWords(Ctx& c, const WinSizes& z, const Window& w)
{
    Painter& p = c.p;
    auto words = [&](int role, const std::wstring& s, float px) {
        RoleAs vo(p, role);
        p.Ready(s, px);
    };
    if (const WinList* l = ColumnOf(w))
        return ReadyColumn(p, z, *l);
    // (each face a list and a card write in, by its figures: also where it opens with no row and no card - the next class of
    // goods has both; flbench core --decisions holds a page to it)
    if (!w.lists.empty() || !w.cards.empty())
        for (const auto& [role, px] : {std::pair<int, float>{kRoleListRow, z.name}, {kRoleListRow, z.label}, {kRoleListHeld, z.name}, {kRoleCardName, z.cardName},
                                       {kRoleCardClass, z.label}, {kRoleMeterFigure, z.label}})
            words(role, L"$0123456789,.+-%/", px);
    if (!w.lists.empty() || !w.cards.empty())
        for (const float px : z.read) // (the stat rows' steps: the next thing in hand may have more of them, WinSizes::Facts)
            for (const int role : {kRoleMeterLabel, kRoleMeterFigure, kRoleCardClass})
                words(role, L"$0123456789,.+-%/", std::max(px, z.label));
    for (const WinList& l : w.lists)
        for (const WinRow& r : l.rows)
        {
            std::wstring cells;
            for (const WinCell& k : r.cells)
                cells += k.text.s;
            words(kRoleListRow, r.name.s + cells, z.name), words(kRoleListRow, r.lead + r.sub.s, z.label);
            if (!w.cards.empty() || CardsOf(w))
                words(kRoleCardName, r.name.s, z.cardName);
        }
    if (w.cards.empty() || w.lists.empty())
        return;
    std::wstring seen, any;
    for (const WinList& l : w.lists)
        for (const WinRow& r : l.rows)
        {
            seen += r.name.s + r.lead + r.sub.s;
            for (const WinCell& q : r.cells)
                seen += q.text.s; // (a table's, a field's typed in)
        }
    for (const WinCard& k : w.cards)
    {
        seen += k.name.s;
        for (const WinPara& a : k.paras)
            seen += a.text.s;
    }
    for (const Letters& a : kLetters)
        for (wchar_t ch = a.first; ch <= a.last; ++ch)
            any += ch;
    std::wstring others; // (the words with a letter past those, whole - a word is drawn in one face -, and the rest of its alphabet)
    for (size_t a = 0, b; a < seen.size(); a = b)
    {
        for (b = a + 1; letters::InWord(seen[a]) && b < seen.size() && letters::InWord(seen[b]);)
            ++b;
        if (std::any_of(seen.begin() + static_cast<std::ptrdiff_t>(a), seen.begin() + static_cast<std::ptrdiff_t>(b), [](wchar_t ch) { return ch > 0xFF && letters::Beyond(ch); }))
            others += L" " + seen.substr(a, b - a);
    }
    std::wstring alphabets;
    for (const wchar_t ch : others)
        if (alphabets.find(ch) == std::wstring::npos)
            alphabets += letters::Alphabet(ch);
    others += alphabets;
    for (const float px : z.read) // (its steps: the next passage may stand in another)
        words(kRoleCardFaction, any + others, px);
    // (the labels are another voice, in capitals: the credits line's, a number's and the word beside it; the compared gun's mark)
    std::wstring capitals; // (of the plain letters; every accented one: where a letter lies in the texture is a last bit of how it is drawn)
    for (const wchar_t ch : any)
        if (ch > L'~' || Upper(std::wstring(1, ch))[0] == ch)
            capitals += ch;
    capitals += Upper(others);
    words(kRoleMeterLabel, capitals, z.label), words(kRoleMeterLabel, capitals, z.fact);
    for (const WinList& l : w.lists)
        words(kRoleListRow, l.versus, z.label);
}
void PlaceRows(Ctx& c, const WinSizes& z, const Window& w)
{
    PlaceWords(c, z, w); // (first: where there is not room for all, a picture is missing and no letter)
    for (const WinList& l : w.lists)
        for (const WinRow& r : l.rows)
            c.p.ReadyItem(r.pic, PictureOf(c.in, r.pic), z.pic);
    for (const WinCard& k : w.cards)
        if (k.pic != PicId(kPicSaved)) // (made as large as it is shown, so asked by its paint alone)
            c.p.ReadyItem(k.pic, PictureOf(c.in, k.pic), z.bigPic);
}
// The side not in hand receding as a whole: a dark sheet over its pane and what stands round it (its outline's light and its
// house's ornaments: `first`, `last` the page's outer sides), once over its cells and lines, once, thinner, over its words; its
// pictures stand in the words' layer: their boxes (`pics`) once more. Live lists (Ctx::Own): they stand over every kept piece whatever order those were made in, and a change of sides sends
// them alone, not the pane
// (`light`: how much of it, the hand on its way from one side to the other; `clear`: the cell it leaves as it is, what a place is being
// chosen for - an empty box: none)
// (`keep`: the rows' box whose cells keep their ground - OW 2137, the critique's 2: the cells' sheet leaves it, the rows dim their own
// words and pictures; an empty box: none)
void Veil(Ctx& c, const WinSizes& z, const Box4& b, const Box4 (&pics)[2], bool first, bool last, float light, const Box4& clear, const Box4& keep)
{
    Hash k;
    k.I(40).I(static_cast<int64_t>(LookKey(z.k))).F(b.x0).F(b.y0).F(b.x1).F(b.y1).F(z.u);
    for (const Box4& i : {pics[0], pics[1], clear, keep})
        k.F(i.x0).F(i.y0).F(i.x1).F(i.y1);
    Lists* const out = c.Own(k.h | 2, light);
    if (!out)
        return;
    const float reach = 17 * z.u, soft = 6 * z.u;
    // (whole to the first of each pair, gone at the second)
    const float xs[4] = {b.x0 - (first ? reach + soft : z.between), b.x0 - (first ? reach : 0), b.x1 + (last ? reach : 0), b.x1 + (last ? reach + soft : z.between)};
    const float ys[4] = {b.y0 - reach - soft, b.y0 - reach, b.y1 + reach, b.y1 + reach + soft};
    Painter q = c.p.With(*out);
    // (a sheet round the clear cell: over it, under it, beside it)
    const bool kept = keep.x1 > keep.x0 && keep.y1 > keep.y0;
    auto sheet = [&](const Box4& s, float share, std::vector<V>& to, const Box4& hole) {
        const auto piece = [&](float x0, float y0, float x1, float y1) {
            if (x1 > x0 && y1 > y0)
                q.Fill({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, kColBlack, 0, share, to);
        };
        const Box4 o{std::max(s.x0, hole.x0), std::max(s.y0, hole.y0), std::min(s.x1, hole.x1), std::min(s.y1, hole.y1)};
        if (!(o.x1 > o.x0 && o.y1 > o.y0))
            return piece(s.x0, s.y0, s.x1, s.y1);
        piece(s.x0, s.y0, s.x1, o.y0), piece(s.x0, o.y1, s.x1, s.y1), piece(s.x0, o.y0, o.x0, o.y1), piece(o.x1, o.y0, s.x1, o.y1);
    };
    for (const auto& [layer, share] : {std::pair<int, float>{kLInk, z.k.restVeil}, {kLWords, z.k.restWords}})
        for (int i = 0; i < 9 && share > 0; ++i)
        {
            std::vector<V>& to = out->v[layer];
            const size_t from = to.size();
            sheet({xs[i % 3], ys[i / 3], xs[i % 3 + 1], ys[i / 3 + 1]}, share, to, kept && layer == kLInk ? keep : clear);
            for (size_t v = from; v < to.size(); ++v)
                if (to[v].x < xs[1] || to[v].x > xs[2] || to[v].y < ys[1] || to[v].y > ys[2])
                    to[v].col &= 0xFFFFFF;
        }
    // (beyond the words' sheet, to two thirds of the cells': their lines behind the pictures darken with them)
    const float more = z.k.restWords < 1 ? 1 - (1 - 0.65f * z.k.restVeil) / (1 - z.k.restWords) : 0;
    for (const Box4& i : pics)
        if (more > 0 && i.x1 > i.x0 && i.y1 > i.y0 && !(kept && i.y0 >= keep.y0 && i.y1 <= keep.y1))
            sheet(i, more, out->v[kLWords], clear);
}
// What a place is being chosen for, glowing: its cell filled in the hand's yellow and a soft light of it past the cell's edge, under its
// words. Painted once, at its brightest; its light alone breathes (MeasureWindow), so a breath sends these few vertices and no row
void Glow(Ctx& c, const WinSizes& z, const Box4& b, float light)
{
    Hash k;
    k.I(41).F(b.x0).F(b.y0).F(b.x1).F(b.y1).F(z.u).F(c.p.GlowK());
    Lists* const out = c.Own(k.h | 2, light);
    if (!out)
        return;
    Painter q = c.p.With(*out);
    std::vector<V>& to = out->v[kLInk];
    const float cut = kCellCut, far = roundf(6 * z.u);
    const std::vector<P> in = q.CutBox(b.x0, b.y0, b.x1, b.y1, cut), past = q.CutBox(b.x0 - far, b.y0 - far, b.x1 + far, b.y1 + far, cut + 4);
    constexpr float most = 0.28f;
    q.Fill(in, kFamGroup, 0, most, to);
    for (size_t i = 0; i < in.size() && q.GlowK() > 0; ++i)
    {
        const size_t j = (i + 1) % in.size(), from = to.size();
        q.Fill({in[i], in[j], past[j], past[i]}, kFamGroup, 0, std::min(1.0f, most * q.GlowK()), to);
        for (size_t v = from; v < to.size(); ++v) // (gone at its outer side)
            for (const size_t o : {i, j})
                if (fabsf(to[v].x - past[o].x) < 0.6f && fabsf(to[v].y - past[o].y) < 0.6f)
                    to[v].col &= 0xFFFFFF;
    }
}
// THE WORDS BESIDE THE OWN SHIP: how wide the pane's name and class stand in its clear room `in`; the ship has all the rest, from the
// room's top to its foot. One rule for every size: the name takes more lines before it takes room from the ship, whose room is as wide
// as high, or half of the pane. More only where a word, the class or that many lines need it, up to the whole pane, so no name runs under
// the ship; but a single word takes no more than half of the ship's room, and goes on in the next line (WordLines)
float ShipWordsWide(Painter& p, const WinSizes& z, const WinCard& k, const Box4& in)
{
    const float wide = in.x1 - in.x0, high = in.y1 - in.y0;
    const float ship = std::min(high, wide / 2);
    float least = k.kind.s.empty() ? 0 : WinWidth(p, kRoleCardClass, k.kind.s, z.label);
    for (size_t at = 0; at < k.name.s.size();)
    {
        const size_t end = std::min(k.name.s.find_first_of(L" \n", at), k.name.s.size());
        least = std::max(least, std::min(WinWidth(p, kRoleCardName, k.name.s.substr(at, end - at), z.cardName), wide - ship / 2)), at = end + 1;
    }
    float room = std::min(wide, std::max(ceilf(least) + 1, wide - ship));
    const float line = WinLine(p, z.k, z.cardName), most = high - z.labelLine - (z.k.cardHead + z.k.cardRule) * z.u;
    std::vector<std::wstring> name = WinWrap(p, kRoleCardName, k.name.s, z.cardName, room);
    while (room < wide && static_cast<float>(name.size()) * line > most)
        room = std::min(wide, room + std::max(1.0f, line)), name = WinWrap(p, kRoleCardName, k.name.s, z.cardName, room);
    float words = least; // (as the lines stand: a short name leaves the ship what it does not need)
    for (const std::wstring& s : name)
        words = std::max(words, WinWidth(p, kRoleCardName, s, z.cardName));
    return std::min(room, ceilf(words) + 1);
}
// THE OWN SHIP in its pane (WinPane::ship; OW 1726: the model itself under its glowing wire): asked of the host as large as its own outline
// fills the room `b`, its light's margin round it; one quad of the host's texture in the middle once its picture is there, the empty room
// until then (a frame or two) and where none can be made (the game says why: h2::ShipsNotShown)
void OwnShip(Ctx& c, const Box4& b, float screenH)
{
    if (!c.in.ships)
        return;
    // (the picture a square as wide as the room, or nearly half the screen's height; the ship in a band across it as high as the room)
    const float wide = (b.x1 - b.x0) * 0.95f, high = (b.y1 - b.y0) * 0.92f;
    const int n = static_cast<int>(floorf(std::max(std::min(wide, high), std::min(wide, 0.45f * screenH))));
    if (n < 4 || high < 4)
        return;
    ShipSeat s;
    s.id = kOwnShip, s.use = kCellOwn, s.px = n, s.tall = std::min(1.0f, high / static_cast<float>(n));
    c.e.seats.push_back(s);
    const ShipPic* live = c.in.ships->Of(kOwnShip, kCellOwn, n);
    if (!c.chrome || !live || !live->there)
        return;
    const float x = roundf((b.x0 + b.x1 - static_cast<float>(n)) / 2), y = roundf((b.y0 + b.y1 - static_cast<float>(n)) / 2), m = live->margin;
    const float x0 = x - m, y0 = y - m, x1 = x + static_cast<float>(n) + m, y1 = y + static_cast<float>(n) + m;
    const P at[4] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    const uint32_t white[4] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
    const float uv[8] = {live->u0, live->v0, live->u1, live->v0, live->u1, live->v1, live->u0, live->v1};
    c.p.TexQuad(at, white, uv, c.e.host);
    c.e.hostTex = kHostShips, c.e.hostLayer = kLInk, c.e.hostDrawn = c.e.host.size();
}
} // namespace

void PaintWindow(Ctx& c)
{
    const Window* wp = c.e.row ? WindowOf(c.m, *c.e.row) : nullptr;
    if (!wp)
        return;
    Painter& p = c.p;
    const ReadingAs reads(p);
    std::optional<ReadingAs> readsWords;
    if (c.w)
        readsWords.emplace(*c.w);
    WinSizes z(p, *c.in.windows, c.u, c.H, EdgeGapPx(*c.in.layout, c.H));
    WinState& st = StateOf(c.e);
    const Lay a = LayOf(p, c.in, c.m, z, *wp, c.W, c.H, st.hand, st.fold, st.foldHigh, {&st.lineFrom, st.open});
    // (a list in another pane's place for a while, WinPane::over: laid out as the pane's own, drawn and pressed as the list)
    Window stood;
    const auto taken = [&](const WinPane& q) { return q.over >= 0 && q.over < static_cast<int>(wp->lists.size()); };
    if (std::any_of(wp->panes.begin(), wp->panes.end(), taken))
    {
        stood = *wp;
        for (WinPane& q : stood.panes)
            if (taken(q))
                q.kind = kPaneList, q.at = q.over;
        wp = &stood;
    }
    const Window& w = *wp;
    z.Facts(p, a.factStep);
    if (!w.by.Empty() && !(a.box.x1 > a.box.x0)) // (a window by a point with no place clear of the panels: ByPoint)
        return;
    // (what a folded card leaves free, from the one list to the other: WinCard::folded)
    Box4 view = st.fold > 0 && FoldCard(w) ? Box4{a.spots[0].box.x1, a.spots[1].box.y1, a.spots[2].box.x0, a.box.y1} : Box4();
    const auto isFree = [](const WinPane& q) { return q.kind == kPaneFree && !q.ship; }; // (a free pane, the first: what stands there is in full light too)
    const size_t open = static_cast<size_t>(std::find_if(w.panes.begin(), w.panes.end(), isFree) - w.panes.begin());
    if (open < a.spots.size() && !w.panes[open].dims)
        view = a.spots[open].box;
    // (a list's words stand as in its narrowest box until nearly all of the way is done, so none runs over a number; the few that
    // stand otherwise in the widest fade over to that in the rest of it)
    const float handTo = st.hand < 0 ? -1.0f : HandOf(z.k, w);
    constexpr float kOver = 0.2f;
    auto laid = [&](size_t i) { return WinLaid{a.least, a.most, a.least > 0 ? std::max(0.0f, 1 - (i ? st.hand : 1 - st.hand) / kOver) : 0}; };
    c.hidden[0] = st.cover.x0, c.hidden[1] = st.cover.y0, c.hidden[2] = st.cover.x1, c.hidden[3] = st.cover.y1;
    if (c.chrome)
    {
        // (a page the game runs on behind: no ground of it hides more than the one value, OW 2455 - the scene's dim and a panel's body over
        // it together: the body takes what the dim leaves of it; the dim itself no more than the value)
        const float groundWas = p.groundMost;
        float sceneDim = w.live ? 0 : w.top ? z.k.popDim : w.dim ? z.k.dim : 0;
        const float all = RunsUnder(c.m, w) ? FrameDim(c.m, z.k, w, sceneDim) : 0;
        if (w.runsOn) // (the dim under it: its own, or another window's of the frame - the page's under its place card and tabs; a pop-up's
                      // ground by its dim alone: more of it goes, and the page's words read through its own)
            p.groundMost = std::min(p.groundMost, std::max(0.0f, 1 - (1 - kRunsOnGround) / (1 - (w.top ? std::min(z.k.popDim, kRunsOnGround) : all))));
        // (the first things of the block: what is behind it darkened, a pop-up's own ground once more - no word of the page
        // reads through it)
        if (const float dim = sceneDim; dim > 0)
        {
            auto dark = [&](float x0, float y0, float x1, float y1) {
                if (x1 > x0 && y1 > y0)
                    p.Fill({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, kColBlack, 0, dim, p.Out().v[kLDim]);
            };
            if (view.x1 > view.x0 && view.y1 > view.y0) // (the view in full light: the dark stands round it)
                dark(0, 0, c.W, view.y0), dark(0, view.y0, view.x0, view.y1), dark(view.x1, view.y0, c.W, view.y1), dark(0, view.y1, c.W, c.H);
            else
                dark(0, 0, c.W, c.H);
            if (open < a.spots.size() && w.panes[open].ground) // (a free pane's panel has its look's corners: the dark goes to them)
            {
                const std::vector<P> edge = GroundOf(p.LookOf(), view, c.W, EdgeGapPx(*c.in.layout, c.H), c.u);
                for (size_t i = 0; i < edge.size(); ++i)
                {
                    const P &q0 = edge[i], &q1 = edge[(i + 1) % edge.size()];
                    const P at{q0.x + q1.x < view.x0 + view.x1 ? view.x0 : view.x1, q0.y + q1.y < view.y0 + view.y1 ? view.y0 : view.y1};
                    if (fabsf((q1.x - q0.x) * (at.y - q0.y) - (q1.y - q0.y) * (at.x - q0.x)) > 1)
                        p.Fill({q1, q0, at}, kColBlack, 0, dim, p.Out().v[kLDim]);
                }
            }
        }
        if (w.top && w.frame == kFrameWindow && z.k.popBody > 0)
        {
            const PanelSide was = p.Side();
            p.Stand(PanelSideAt(a.box.x0, a.box.x1, c.W, EdgeGapPx(*c.in.layout, c.H))), p.Body(p.Outline(a.box.x0, a.box.y0, a.box.x1, a.box.y1), z.k.popBody), p.Stand(was);
        }
        p.Out().scrim = p.Out().v[kLDim].size();
        size_t from[kLayers];
        for (int L = 0; L < kLayers; ++L)
            from[L] = p.Out().v[L].size();
        if (w.frame == kFrameWindow && w.house.empty())
            c.PlacedPanel(a.box.x0, a.box.y0, a.box.x1, a.box.y1 + c.e.down); // (round who speaks too, hanging from it: ElementOut::down)
        else if (w.frame == kFrameWindow) // (a house of its own: a person's small card in his faction's, OW 2269)
        {
            const Look worn = HouseLook(c.in, c.m, w.house, p.LookOf());
            Painter q = p.With(worn);
            q.Stand(kSideGeneric), q.HousePanel(a.box.x0, a.box.y0, a.box.x1, a.box.y1);
        }
        if (w.frame == kFramePanes)
            for (size_t i = 0; i < a.spots.size(); ++i)
                if (const WinSpot& s = a.spots[i]; s.box.x1 > s.box.x0 && w.panes[i].kind != kPaneRow && (!isFree(w.panes[i]) || w.panes[i].ground)) // (its cards each have their own ground; a bare free one none)
                    p.frameOnly = isFree(w.panes[i]), c.PlacedPanel(s.box.x0, s.box.y0, s.box.x1, s.box.y1), p.frameOnly = false;
        if (st.cover.x1 > st.cover.x0) // (its panels' pieces under a pop-up: Ctx::hidden)
            CutAway(p.Out(), from, st.cover);
        p.groundMost = groundWas;
    }
    if (c.w && !(st.hand >= 0 && st.OnItsWay(handTo))) // (on the way between two widths: the same letters, all there)
        PlaceRows(c, z, w);
    st.lists.resize(w.lists.size());
    std::vector<WinListLay> lists(a.spots.size());
    for (size_t i = 0; i < a.spots.size(); ++i)
        if (const WinPane& q = w.panes[i]; a.spots[i].box.x1 > a.spots[i].box.x0 && q.kind == kPaneList && q.at >= 0 && q.at < static_cast<int>(w.lists.size()))
        {
            const WinList& l = w.lists[static_cast<size_t>(q.at)];
            WinState::ListWas& was = st.lists[static_cast<size_t>(q.at)];
            const float wide = a.least > 0 ? a.least : a.spots[i].in.x1 - a.spots[i].in.x0; // (at its narrowest: a list in hand and out of it has one form)
            Hash of;
            of.I(static_cast<int64_t>(LookKey(z.k))).I(p.VoiceOf()).F(z.u).F(z.H).F(wide).S(l.versus);
            of.Bytes(&p.LookOf(), sizeof(Look)).I(l.valuesUp ? 1 : 0).I(l.pics ? 1 : 0).I(l.nameLines);
            for (const WinRow& r : l.rows)
                of.I(static_cast<int64_t>(WinKeyOf(r)));
            if (was.sayOf != of.h)
                was.sayOf = of.h, was.say = RowsOf(p, z, l, wide);
            const WinRow* const hand = l.slim && l.focus >= 0 && l.focus < static_cast<int>(l.rows.size()) ? &l.rows[static_cast<size_t>(l.focus)] : nullptr;
            const uint64_t key = hand && !hand->id.empty() ? Hash().I(static_cast<int64_t>(w.shows.size())).Bytes(w.shows.data(), w.shows.size()).Bytes(hand->id.data(), hand->id.size()).h : 0;
            if (key && key == was.hand && l.focus != was.at && was.down >= 0) // (rows came or went above it: it stays where it stands)
                was.first = SlimTop(p, z, l, was.down);
            lists[i] = LayList(p, z, l, a.spots[i].in, was.first, was.say);
            was.first = lists[i].first, was.hand = key, was.at = l.focus, was.down = -1;
            if (key && static_cast<size_t>(l.focus) < lists[i].at.size())
                if (const Box4& b = lists[i].at[static_cast<size_t>(l.focus)]; b.y1 > b.y0)
                    was.down = b.y0 - lists[i].rows.y0;
        }
    Ctx cw = c.Words();
    if (c.w)
    {
        Painter& q = cw.p;
        const TabsInk ink{c.in, c.e.drew};
        if (a.titleMid > 0)
        {
            WinTitle(q, z, a.in.x0, a.titleMid, w.title, HeadPx(z, w), -1);
            WinSay(q, z, kRolePanelTitle, a.in.x1, a.titleMid, w.note, z.label, 1);
        }
        if (a.titleLine > 0 || a.textLine > 0)
            AskWords(q, c.in, c.m, z, w, a);
        if (a.tabsMid > 0)
        {
            TabRound r;
            const float x = a.in.x0 + a.tabs.in, wide = TabsBlock(q, z, w, a.tabs, x, a.tabsMid, a.tabsPitch, &ink, nullptr, &r);
            if (a.tabs.round <= 0) // (at the row's ends, else round the group they step: Window::keysGroup)
                PaintTabKeys(q, c.in, c.m, z, w.prev, w.next, x, roundf(a.tabsMid + WinTabsOver(z, w.tabs) / 2), wide);
            else if (r.x1 >= r.x0)
                PaintTabKeys(q, c.in, c.m, z, w.prev, w.next, r.x0, roundf(r.mid + WinTabsOver(z, w.tabs) / 2), r.x1 - r.x0);
        }
        if (a.actsMid > 0)
            ActsRow(q, c.in, c.m, z, w, c.W, a.in.x1 - ActsRow(q, c.in, c.m, z, w, c.W, 0, 0, false), a.actsMid, true);
        for (size_t i = 0; i < a.spots.size(); ++i)
            if (lists[i].shown > 0)
            {
                const WinList& head = w.lists[static_cast<size_t>(w.panes[i].at)];
                PaintListHead(q, z, head, lists[i], a.spots[i].in, laid(i), ink);
                if (const WinListLay& l = lists[i]; l.tabsIn > 0)
                    PaintTabKeys(q, c.in, c.m, z, head.prev, head.next, a.spots[i].in.x0 + l.tabsIn, l.tabsMid,
                                 WinTabs(q, z, head.tabs, 0, 0, HeadStep(q, z, head, a.least > 0 ? a.least : a.spots[i].in.x1 - a.spots[i].in.x0), nullptr));
                if (lists[i].cartMid > 0)
                {
                    const WinList& l = w.lists[static_cast<size_t>(w.panes[i].at)];
                    CartRow(q, z, l, a.spots[i].in.x0, a.spots[i].in.x1, lists[i].cartMid, CartButton(c, z, l, a.spots[i].in.x1, lists[i].cartMid, a.spots[i].box, 0, false).x0);
                }
            }
        if (a.ruleY > 0)
            WinRule(q, a.in.x0, a.in.x1, a.ruleY);
        if (const float x = a.uprightX, t = std::max(1.0f, roundf(z.u)); x > 0)
            q.Fill({{x, a.uprightY0}, {x + t, a.uprightY0}, {x + t, a.uprightY1}, {x, a.uprightY1}}, kFamFrame, 0.2f, q.Quiet(0.45f), q.Out().v[kLLight]);
    }
    if (a.factsMid > 0) // (a boxed window's over its prompts, at the right with them)
        FactsRow(p, z, w, Boxed(w) ? a.in.x1 - FactsRow(p, z, w, 0, 0, nullptr) : a.in.x0, a.factsMid, &c);
    // what a press on it means: each piece's box over the pane's it stands in (Frame::Press takes the last under the point)
    const int own = IndexOf(*c.e.row);
    auto hit = [&](const Box4& b, int part, int at, int index) {
        if (b.x1 > b.x0 && b.y1 > b.y0)
            c.e.hits.push_back({b.x0, b.y0, b.x1, b.y1, ActionKind::Window, WinSubject({own, part, at, index})});
    };
    if (w.top || w.solid) // (first, so under its pieces: no press goes past a pop-up; over a scene that runs on, none past its panel alone)
        hit(w.live || !w.top ? a.box : Box4{0, 0, c.W, c.H}, kPartGround, 0, 0);
    if (open >= a.spots.size())
        hit(view, kPartView, 0, 0);
    for (size_t i = open; i < a.spots.size(); ++i)
        if (const WinPane& q = w.panes[i]; isFree(q))
        {
            hit(a.spots[i].box, kPartView, q.at, 0);
            if (const Box4& b = a.spots[i].box; q.ground)
                hit(ThingIn(GroundOf(p.LookOf(), b, c.W, EdgeGapPx(*c.in.layout, c.H), c.u), b, roundf(a.spots[i].in.y0 + WinHeadHigh(p, z)), 4 * z.u, z.inset), kPartView, q.at, 1);
        }
    std::vector<Box4> boxes;
    auto hits = [&](int part, int at) {
        for (size_t i = 0; i < boxes.size(); ++i)
            hit(boxes[i], part, at, static_cast<int>(i));
        boxes.clear();
    };
    // (a bar's lane beside long words in as many bands as the text has tops, the first at the lane's top: a press or a drag there puts the
    // band's line at the top - the one scroll bar of every card's words, h2_dockhand.h TextStep, and of a question's, h2_ask.cpp)
    auto bands = [&](const Box4& track, int all, int shown, int at) {
        const int tops = all - shown + 1;
        const float tall = track.y1 - track.y0;
        for (int t = 0; all > shown && t < tops; ++t)
            hit({track.x0, track.y0 + tall * static_cast<float>(t) / static_cast<float>(tops), track.x1, track.y0 + tall * static_cast<float>(t + 1) / static_cast<float>(tops)}, kPartTrack, at, t);
    };
    st.texts.resize(w.cards.size());
    auto pane = [&](size_t i) {
        const WinPane& q = w.panes[i];
        const WinSpot& s = a.spots[i];
        if (const WinListLay& l = lists[i]; l.shown > 0)
        {
            const WinList& list = w.lists[static_cast<size_t>(q.at)];
            std::vector<WinCellAt> cells;
            if (list.slim)
                PaintSlimRows(c, z, list, l, s.in, cells, PointedRow(w, q.at), w.pressing);
            else
                PaintListRows(c, z, list, l, s.in, laid(i), PointedRow(w, q.at), PointedRow(w, q.at, kPartHead));
            const int bar = kBarList + q.at, last = static_cast<int>(l.last);
            // (its bar's lane, where it has one: from the plates to the panel's edge, the rows' boxes up to it)
            const float all = static_cast<float>(list.rows.size()), shown = static_cast<float>(l.shown), rowsEnd = all > shown ? s.in.x0 + PlateEnd(z, s.in.x1 - s.in.x0) : s.in.x1;
            ListBar(c, z, list, l, PointedRow(w, bar, kPartTrack) < 0 ? 0 : w.pressing ? 2 : 1);
            hit(s.box, kPartList, q.at, static_cast<int>(l.first));
            for (size_t r = 0; r < l.at.size(); ++r) // (a slim list's rows, each in its own box, then their cells)
                if (!list.rows[r].head)
                    hit({l.at[r].x0, l.at[r].y0, std::min(l.at[r].x1, rowsEnd), l.at[r].y1}, kPartRow, q.at, SlimIndex(static_cast<int>(r), -1));
            for (const WinCellAt& k : cells)
                hit(k.box, kPartRow, q.at, SlimIndex(k.row, k.cell));
            for (size_t k = 0; k < l.cols.size(); ++k)
                hit(l.cols[k], kPartHead, q.at, static_cast<int>(k));
            if (l.cartMid > 0)
                hit(CartButton(c, z, list, s.in.x1, l.cartMid, s.box, PointedAt(w, {own, kPartCart, q.at, 0}), true), kPartCart, q.at, 0);
            for (int r = static_cast<int>(l.first); !list.slim && r < static_cast<int>(list.rows.size()); ++r)
            {
                const float y = l.Y(r);
                hit({l.rows.x0, std::max(y, l.rows.y0), std::min(l.rows.x1, rowsEnd), std::min(y + l.High(r), l.rows.y1)}, kPartRow, q.at, r);
            }
            if (all > shown)
            {
                const WinSpan at = BarHandleAt(l.lane.y0, l.lane.y1, l.first, shown, all, l.last, kBarLeastU * z.u);
                hit({rowsEnd, l.lane.y0, s.box.x1, l.lane.y1}, kPartTrack, bar, last), hit({rowsEnd, at.from, s.box.x1, at.to}, kPartTrack, bar, last | kBarHandle);
            }
            if (l.tabsMid > 0)
                WinTabs(p, z, list.tabs, s.in.x0 + l.tabsIn, l.tabsMid, HeadStep(p, z, list, a.least > 0 ? a.least : s.in.x1 - s.in.x0), nullptr, &boxes), hits(kPartFilter, q.at);
        }
        else if (s.box.x1 > s.box.x0 && q.kind == kPanePad && q.at >= 0 && q.at < static_cast<int>(w.pads.size()))
        {
            std::vector<std::pair<int, Box4>> names;
            PaintPadPane(c, z, w.pads[static_cast<size_t>(q.at)], s, names);
            for (const auto& [button, box] : names)
                hit(box, kPartView, q.at, button);
        }
        else if (s.box.x1 > s.box.x0 && q.kind == kPaneCard && q.at >= 0 && q.at < static_cast<int>(w.cards.size()))
        {
            WinCard words;
            if (HeadOver(w, q.at)) // (its name and class stand in the free pane's head)
                words = w.cards[static_cast<size_t>(q.at)], words.name = words.kind = WinText();
            const WinCard& card = HeadOver(w, q.at) ? words : w.cards[static_cast<size_t>(q.at)];
            WinPicMove move;
            if (card.picStrip)
            {
                move.open = std::max(0.0f, st.pic);
                if (const Picture* pic = card.pic ? PictureOf(c.in, card.pic) : nullptr)
                {
                    Hash of;
                    of.I(card.pic).I(static_cast<int64_t>(pic->key)).I(pic->n);
                    if (st.seenOf != of.h)
                        st.seenOf = of.h, st.seen = WinSeenOf(pic);
                    move.seen = st.seen, move.known = true;
                }
            }
            const WinCardLay k = PaintItemCard(c, z, card, s.in, st.texts[static_cast<size_t>(q.at)], PointedAt(w, {own, kPartVerb, q.at, 0}), q.pic * z.u, move);
            hit(s.box, kPartCard, q.at, 0), hit(k.verb, kPartVerb, q.at, 0), hit(k.amount, kPartAmount, q.at, 0), hit(k.text, kPartText, q.at, k.first);
            bands(k.track, k.all, k.shown, q.at);
            hit(k.pic, kPartPic, q.at, 0); // (open, over its words: the pointer on it keeps it open)
        }
        else if (s.box.x1 > s.box.x0 && q.kind == kPaneRow && q.at >= 0 && q.at < static_cast<int>(w.lists.size()))
        {
            const WinList& list = w.lists[static_cast<size_t>(q.at)];
            const WinCardsLay l = LayCards(p, c.in, z, list, s.box, st.firstCard);
            st.firstCard = l.first;
            std::vector<float> grown(list.rows.size(), 0.0f);
            for (size_t r = 0; r < grown.size(); ++r)
                grown[r] = !st.growOf.empty() && list.rows[r].id == st.growOf ? st.grow : !st.leftOf.empty() && list.rows[r].id == st.leftOf ? st.leftFrom * (1 - st.grow) : 0.0f;
            PaintCards(c, z, list, l, grown, boxes, PointedRow(w, q.at));
            for (size_t r = 0; r < boxes.size(); ++r) // (each card alone: the room between and over them stays the game's)
                hit(boxes[r], kPartRow, q.at, l.first + static_cast<int>(r));
            boxes.clear();
        }
        else if (s.box.x1 > s.box.x0 && q.kind == kPaneFree && q.ground && q.at >= 0 && q.at < static_cast<int>(w.cards.size())) // (a card's head, by the card's own code)
        {
            WinCard head;
            WinLines none;
            head.name = w.cards[static_cast<size_t>(q.at)].name, head.kind = w.cards[static_cast<size_t>(q.at)].kind;
            Box4 words = s.in;
            if (q.ship) // (the ship beside its name and class, as high as the pane's clear room)
            {
                words.x1 = words.x0 + ShipWordsWide(p, z, head, s.in);
                OwnShip(c, {std::min(s.in.x1, words.x1 + z.k.cardCol * z.u), s.in.y0, s.in.x1, s.in.y1}, z.H);
            }
            (void)PaintItemCard(c, z, head, words, none);
        }
        else if (s.box.x1 > s.box.x0 && q.kind == kPaneColumn)
        {
            boxes = PaintColumn(c, z, w.lists[static_cast<size_t>(q.at)], w.pressing ? PointedRow(w, q.at) : -1, w.frame == kFrameNone);
            hits(kPartRow, q.at);
        }
        else if (s.box.x1 > s.box.x0 && q.kind == kPaneLetters && LettersOf(w))
            PaintLetters(c, z, w, *LettersOf(w), s);
        else if (s.box.x1 > s.box.x0 && q.kind == kPaneFacts)
            AskFacts(c, z, w, s);
        else if (s.box.x1 > s.box.x0 && q.kind == kPaneText && a.textTrack.x1 > a.textTrack.x0)
            hit(s.in, kPartText, kTextShown, a.textShown), hit(s.in, kPartText, 0, a.textFirst), bands(a.textTrack, static_cast<int>(a.text.size()), a.textShown, 0);
        else if (s.box.x1 > s.box.x0 && q.kind == kPaneActs)
        {
            if (!Asks(w)) // (a pane of its own: all of it is the window's, so a press between its plates is not what lies under it)
                hit(s.box, kPartGround, 0, 0);
            const std::vector<Box4> plates = ActsPlates(c, z, w, s.in, s.box, own);
            for (size_t k = 0; k < plates.size(); ++k)
                hit(plates[k], kPartAct, 0, static_cast<int>(k));
        }
    };
    // (the lists, then the card: its pieces come and go as the hand walks, and the device writes a layer from the first piece
    // that differs: render_blocks.cpp Layout)
    for (const bool list : {true, false})
        for (size_t i = 0; i < a.spots.size(); ++i)
            if ((lists[i].shown > 0) == list)
                pane(i);
    for (size_t i = 0; i < a.spots.size() && z.k.restVeil > 0; ++i)
    {
        // (on the way between the two sides the one leaves as the other comes)
        const float rests = st.hand >= 0 && handTo != 0.5f ? (i ? st.hand : 1 - st.hand) : lists[i].shown > 0 && w.lists[static_cast<size_t>(w.panes[i].at)].resting ? 1.0f : 0.0f;
        if (const WinListLay& l = lists[i]; l.shown > 0 && rests > 0)
        {
            const Box4& in = a.spots[i].in;
            Box4 pics[2] = {}; // (its rows', before their words; its tabs')
            if (const float x = l.wordsX - 8 * z.u - z.pic; x > in.x0)
                pics[0] = {x, l.rows.y0, l.wordsX - 4 * z.u, l.rows.y1};
            if (l.tabsMid > 0 && !WordTabs(w.lists[static_cast<size_t>(w.panes[i].at)].tabs))
            {
                const IconCellBox t = IconCellMeasure(p, {}, L"H", 0, 0);
                const float top = l.tabsMid - (t.y1 - t.y0) / 2;
                pics[1] = {in.x0, top, in.x1, top + t.pic + t.gap / 2};
            }
            Box4 clear = PlacingCell(z, w.lists[static_cast<size_t>(w.panes[i].at)], l, in);
            if (clear.x1 > clear.x0) // (with the bar beside it)
                clear.x0 = roundf(in.x0);
            // (its cells and its CHECKOUT, a button the mouse can press, keep their ink: OW 2137)
            const Box4 keep{in.x0, l.rows.y0, in.x1, l.cartMid > 0 ? l.cartMid + z.nameLine / 2 : l.rows.y1};
            Veil(c, z, a.spots[i].box, pics, i == 0, i + 1 == a.spots.size(), rests, clear, keep);
        }
    }
    st.glow = -1; // (over the veil)
    for (size_t i = 0; i < a.spots.size(); ++i)
        if (lists[i].shown > 0)
            if (const Box4 cell = PlacingCell(z, w.lists[static_cast<size_t>(w.panes[i].at)], lists[i], a.spots[i].in); cell.x1 > cell.x0)
                st.glow = static_cast<int>(c.e.slotsUsed), Glow(c, z, cell, GlowLight(c.m, c.e.life));
    if (a.tabsMid > 0)
        TabsBlock(p, z, w, a.tabs, a.in.x0 + a.tabs.in, a.tabsMid, a.tabsPitch, nullptr, &boxes), hits(kPartTab, 0);
    if (a.actsMid > 0)
        ActsRow(p, c.in, c.m, z, w, c.W, a.in.x1 - ActsRow(p, c.in, c.m, z, w, c.W, 0, 0, false), a.actsMid, false, &boxes), hits(kPartAct, 0);
    if (a.plates.y1 > a.plates.y0)
        boxes = ActsPlates(c, z, w, a.plates, a.box, own), hits(kPartAct, 0);
}
} // namespace h2
