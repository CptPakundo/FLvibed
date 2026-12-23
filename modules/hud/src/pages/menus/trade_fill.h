// FLvibed - the trade between two players in space as the window kit's description (modules\hud\src\h2\h2_window.h): the player's cargo, what
// he gives, what the other one gives, the card of the thing in hand, ACCEPT TRADE and CLOSE; over them how many, in the one question box
// (h2_askfill.h). The ship flies on under it: nothing is darkened, and the HUD's parts stay where they are. What is shown and what a press does:
// h2_menus_trade.cpp. Pure: no game include.
#pragma once
#include "../../h2_askfill.h"
#include "../../h2_dockfill_shared.h"
#include "../../h2_menufill.h"

#include <algorithm>
#include <string>
#include <vector>

namespace tradefill
{
constexpr const char *kPageId = "menu.trade", *kBoxId = "menu.trade.ask";
enum Side : int // as they stand, left to right
{
    kCargo = 0,
    kMine,
    kTheirs,
    kSides
};
enum Act : int // the plates under the player's offer
{
    kActAccept = 0,
    kActClose,
    kActs,           // (the D-pad walks these two)
    kActRead = kActs // the card's words read on, after them while they run past it (Keys::read)
};
// How an offer of the other one differs from the one the player accepted
enum Change : int
{
    kSame = 0,
    kNew,   // it was not there
    kOther, // another number of it (`was`)
    kGone   // it is there no more: its row stands on, said as gone
};
struct Row
{
    std::string id;
    std::wstring name, sub;
    int pic = 0;
    bool money = false; // credits: `count` is a sum
    int count = 0;
    float health = 1;
    int change = kSame, was = 0;
};
struct Page
{
    std::wstring name, partner;
    int nameRgb = 0, partnerRgb = 0; // who they are, by colour (h2_playerink.h); 0 white
    std::vector<Row> rows[kSides];
    int focus[kSides] = {-1, -1, -1};
    float scroll[kSides] = {-1, -1, -1};
    int side = kCargo;
    int lit = -1; // a plate is in hand in place of a row (Act), -1 none
    int used = 0, cap = -1, theirUsed = 0, theirCap = -1; // the holds as they will be after the trade; under 0: not known
    bool accepted = false, theyAccepted = false, changed = false, closing = false;
    h2::WinCard card; // of the thing in hand
    int first = 0;    // ... the line at the top of its words
    std::wstring said; // why the last press did nothing; "" it did
    bool asks = false;
    h2askfill::Question question;
    bool money = false; // ... of credits
    int step = 0;       // ... what one press changes the number by, where the buttons change that too; 0: not said
};
struct Keys // what each press stands on, for the device in use; "" and none: only a click gives it
{
    h2::Binding move, accept, close;
    h2::Binding read; // the pad's, while the card's words run past it (a mouse has the wheel and the bar): none, no plate
};
struct Drawn
{
    std::vector<h2::Window> windows;
    int page = 0, box = -1;
};

// Low panels side by side over the ship, so that the ship, its arch and what is round them stay seen; at the screen's right end, for at its left
// the two talk: the chat stands there, under the Neural Net; and under the target's card, for that says how far off the other one is (the trade
// ends at 1500 m). The card has a column of its own where the screen holds it, else the room under the other one's offer: both ask for less
// height then, so that the flight is still seen round them
constexpr float kChars = 30, kCardChars = 37; // (the card: what a good offer is for it, on one line)
constexpr int kCargoRows = 5, kOfferRows = 2, kFewest = 2, kCardLines = 2, kCardLinesOwn = 5, kCardFacts = 3;
constexpr float kAcross = 1, kDown = 0.42f; // (how far down the room under the screen's top gap)

inline std::wstring CountWord(const Row& r, int n) { return r.money ? hud2notice::Money(n) : L"x" + std::to_wstring(n); }
inline h2::WinRow RowOf(const Row& r)
{
    h2::WinRow o;
    o.id = r.id, o.pic = r.pic, o.name.s = r.name, o.sub = {r.sub, h2::kToneQuiet};
    if (r.change == kGone)
        return o.sub = {L"REMOVED", h2::kToneBad}, o.cells = h2::WordCells({CountWord(r, r.was), h2::kToneBad}), o.marks = h2::kMarkLocked, o;
    if (r.change != kSame)
        o.sub = {r.change == kNew ? L"NEW" : L"WAS " + CountWord(r, r.was), h2::kToneBad};
    o.cells = h2::WordCells({CountWord(r, r.count), r.money ? h2::kToneMoney : h2::kToneWord});
    if (r.health < 1)
        o.cells.insert(o.cells.begin(), h2dock::HealthCell(r.health));
    return o;
}
inline std::wstring Hold(int used, int cap) { return std::to_wstring(std::max(0, used)) + (cap < 0 ? L"" : L" / " + std::to_wstring(cap)); }
inline h2::WinText Word(bool accepted) { return accepted ? h2::WinText{L"ACCEPTED", h2::kToneGood, h2::kToneRgb} : h2::WinText{L"NOT ACCEPTED", h2::kToneFair, h2::kToneRgb}; } // (amber: red is an offer that changed, and hostility)

inline Drawn Describe(const Page& t, const Keys& k, const h2askfill::Marks& ask, int own)
{
    Drawn d;
    h2::Window w;
    w.id = kPageId, w.frame = h2::kFramePanes, w.ax = kAcross, w.ay = kDown;
    static constexpr const wchar_t* kTitles[kSides] = {L"YOUR CARGO", L"YOUR OFFER", L"THEIR OFFER"};
    static constexpr const wchar_t* kNone[kSides] = {L"NO CARGO", L"NOTHING", L"NOTHING"};
    for (int s = 0; s < kSides; ++s)
    {
        h2::WinList l;
        l.id = std::to_string(s), l.title.s = kTitles[s], l.pics = true, l.empty = kNone[s];
        l.focus = t.lit >= 0 || t.side != s ? -1 : t.focus[s], l.scroll = t.scroll[s]; // (none of them rests: what is offered is read at any moment)
        for (const Row& r : t.rows[s])
            l.rows.push_back(RowOf(r));
        if (s != kCargo) // whose it is, his hold as the trade would leave it, and whether he has accepted: a plate of its own over what he gives
        {
            l.sumsOf = s == kMine ? t.name : t.partner, l.sumsRgb = s == kMine ? t.nameRgb : t.partnerRgb;
            h2::WinStat c, v;
            c.label = L"CARGO", c.value = {s == kMine ? Hold(t.used, t.cap) : Hold(t.theirUsed, t.theirCap), h2::kToneWord};
            v.label = L"TRADE", v.value = s == kTheirs && t.changed && !t.theyAccepted ? h2::WinText{L"OFFER CHANGED", h2::kToneBad, h2::kToneRgb} : Word(s == kMine ? t.accepted : t.theyAccepted);
            l.sums = {c, v};
        }
        if (s != kTheirs) // the press on the row in hand, on the list it is in
        {
            if (s == kMine)
                l.cart = {t.said, h2::kToneBad};
            l.cartAct = {"move", s == kCargo ? L"OFFER" : L"TAKE BACK", k.move, false};
            if (t.side != s || t.lit >= 0)
                l.cartAct.key.glyph.SetNone(), l.cartAct.key.key.SetNone();
        }
        w.lists.push_back(l);
    }
    h2::WinCard c = t.card;
    c.first = t.first, w.cards.push_back(c);
    w.acts.push_back({"accept", t.accepted ? L"ACCEPTED" : L"ACCEPT TRADE", t.accepted || t.closing ? h2::Binding() : k.accept, false});
    w.acts.push_back({"close", t.closing ? L"ENDING" : L"END TRADE", t.closing ? h2::Binding() : k.close, false}); // (the game's X: the trade is over for both, accepted or not)
    if (k.read.glyph.Has()) // (X turned the card's words with no sign until 21 Dec 2026; OW 2456: a sign wherever a press works)
        w.acts.push_back({"read", L"SCROLL", k.read, false});
    static constexpr h2::WinPane kPanes[] = {{h2::kPaneList, kCargo, 0, h2::kByRows, kChars, kCargoRows, kFewest, 2, false, {}, 0, 0, false, 1},
                                             {h2::kPaneList, kMine, 1, h2::kByRows, kChars, kOfferRows, kFewest, 2, false, {}, 0, 0, false, 1},
                                             {h2::kPaneActs, 0, 1},
                                             {h2::kPaneList, kTheirs, 2, h2::kByRows, kChars, kOfferRows, kFewest, 0, false, {}, 0, 0, false, 1},
                                             {h2::kPaneCard, 0, 2, h2::kByText, kCardChars,kCardLines, 1, 0, false, {3, 0, 0, kCardLinesOwn}, 0, kCardFacts}};
    w.panes.assign(std::begin(kPanes), std::end(kPanes));
    if (t.lit >= 0 && !t.asks)
        w.pointed = h2::WinSubject({own, h2::kPartAct, 0, t.lit});
    d.windows.push_back(std::move(w));
    if (t.asks)
    {
        h2askfill::Question q = t.question;
        h2askfill::Keys(q, ask);
        d.box = static_cast<int>(d.windows.size());
        d.windows.push_back(h2askfill::Describe(q, own + d.box));
        h2::Window& b = d.windows.back();
        b.id = kBoxId;
        if (t.money && !b.facts.empty()) // (a sum as every sum is written)
        {
            const std::wstring of = L"  " + q.ofWord + L" " + hud2notice::Money(q.most);
            b.facts[0].value.s = hud2notice::Money(q.many) + of, b.facts[0].widest = hud2notice::Money(q.most) + of;
        }
        if (t.step > 0 && !b.facts.empty())
        {
            h2::WinStat s;
            s.label = L"STEP", s.value = {t.money ? hud2notice::Money(t.step) : std::to_wstring(t.step), h2::kToneWord}, s.widest = t.money ? hud2notice::Money(q.most) : std::to_wstring(q.most);
            b.facts.push_back(s);
        }
    }
    return d;
}
} // namespace tradefill
