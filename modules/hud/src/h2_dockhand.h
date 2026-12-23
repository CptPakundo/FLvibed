// What a press does on HUD 2's docked pages (plan_050 unit 13 step 2; design.md 2, the one button table; the basket, his
// "Yes, build it" of 11 Dec 2026 02:43): the pad, the keys and the mouse come in as one frame's facts (Ins) and move the
// player's hand (the side, the row, the filter, where the text stands), put a thing in the basket or take it out, change its
// count (h2_dockbasket.h: the one rule says how many may go), or ask for one thing to be done (Asked), which h2_dockdealer.cpp does
// by the game's own functions. Nothing a tap does spends: the basket's one press opens the pop-up, which confirms it.
// A asks where a thing goes (the maintainer, 17 Dec 2026, OW 2014, 2025): one that goes on a hardpoint opens the mode that chooses the place
// (PlaceStep; the places: h2_dockplace.h), which the same buttons walk that walk a list; X sells, or takes out of the basket.
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "game/screens/screen_rules.h"
#include "h2_dockfill.h"
#include "pages/pageinput.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace h2dock
{
enum Ask : int
{
    kAskNone = 0,
    kAskConfirm, // the cart's one checkout (h2_dockdealer.cpp Whole); `then`, `index`: what was asked before the pop-up (leaving)
    kAskClose,
    kAskRoom // the word `index` of the page's tabs: a room, or a window of the Neural Net
};
struct Asked
{
    int ask = kAskNone, count = 1, index = 0;
    int then = kAskNone; // (kAskConfirm: the leave it was asked on, done when the calls are)
};
constexpr uint32_t Bit(Input i) { return 1u << i; }
constexpr float kPopDeaf = screens::kDeafMs * 0.001f; // the pop-up hears nothing so long after it opens
constexpr float kDoubleClick = 0.4f; // a second click on the same row within it picks the row
// one frame's input
struct Ins
{
    uint32_t pressed = 0, held = 0; // Bit(Input), of the pad and the keys together
    // the mouse: what it points at (part 0: nothing of the page), its buttons, its wheel's notches (down the list positive)
    h2::WinHit at;
    bool click = false, rightClick = false, down = false;
    int wheel = 0;
};
// ---- THE SHARED HAND of a list: what every page's list does with a press, one rule each; the dealers'
// hand below and the bar's walk with it
// the rows the walking buttons move this frame (D-pad, arrows, W / S: held, repeated as a list repeats)
inline int WalkBy(pageinput::RepeatState& walk, bool downTap, bool upTap, bool downHeld, bool upHeld, float dt)
{
    return pageinput::ScrollLines(pageinput::kListRepeat, walk, downTap, upTap, downHeld, upHeld, dt);
}
// a row within a list of `n` (none: 0)
inline int RowIn(int row, int n) { return n > 0 ? std::min(std::max(0, row), n - 1) : 0; }
// The tab `dir` steps (+1 / -1) from the lit one, among the tabs of its group (0 the rooms, 1 the Neural Net's windows), round the
// ends: its index; -1 none (no step asked, none of them lit, or one only)
inline int TabStep(const std::vector<h2::WinTab>& tabs, int group, int dir)
{
    std::vector<int> all;
    int here = -1;
    for (size_t i = 0; i < tabs.size(); ++i)
        if (tabs[i].group == group)
            here = tabs[i].on ? static_cast<int>(all.size()) : here, all.push_back(static_cast<int>(i));
    const int n = static_cast<int>(all.size());
    return !dir || here < 0 || n < 2 ? -1 : all[static_cast<size_t>(((here + dir) % n + n) % n)];
}
// What the shoulders step on the open page, by its row's door: a Neural Net window (StepsWindows) the next window, docked as in space;
// a page that is the room's own (the bar: its tabs carry the room's actions) the next room; a room's submenu - repair, the job board, the
// news, the ship dealer - nothing, B
// closes it first (the maintainer, 19 Dec 2026, OW 2251: "LB/RB should switch between docked rooms only when you're not in one of that
// room's submenus", 2255-2256). The dealers' are their classes'
inline int BarStepTo(const Facts& f, bool next, bool back)
{
    const int group = StepGroup(f.page);
    return group < 0 ? -1 : TabStep(f.rooms, group, next ? 1 : back ? -1 : 0);
}
// A on a page, with the pad's cursor (OW 2268): while it is shown A is the click on what it points at (the controller's, the game's left
// button), else the page's own press on the row in hand. Decided as A goes down, kept till it is let go: no press is both
struct PadA
{
    bool down = false, clicks = false;
};
inline bool CursorHasA(PadA& a, bool held, bool cursor)
{
    if (!held || !a.down)
        a.clicks = cursor;
    a.down = held;
    return a.clicks;
}
// What of the pad's held buttons is the page's. The pad says them once a frame, and not on the frame where one page takes another's place:
// the button that turned to it was read as let go and pressed again there, and turned one window further. After a frame unsaid a button
// held since before it is none of the page's till it is let go; on a page just open (`last` all of them) every one held
struct PadHold
{
    bool said = false, silent = true;
    unsigned last = ~0u, old = 0;
    unsigned Say(unsigned pressed, unsigned held, unsigned buttons)
    {
        if (silent)
            old |= last & held & ~pressed & buttons;
        old &= held, last = held, said = true, silent = false;
        return held & ~old;
    }
    void Read() { silent = !said, said = false; }
};
// the last click on a row: a second on the same row of the same list within kDoubleClick is the row's press
struct Clicks
{
    float at = -10;
    int list = -1, row = -1;
};
inline bool SecondClick(Clicks& c, int list, int row, float clock)
{
    const bool two = c.list == list && c.row == row && clock - c.at < kDoubleClick;
    c.at = two ? -10 : clock, c.list = list, c.row = row;
    return two;
}
// the wheel over a list of `n`: the row at its top goes by the notches from `top`, the one that stands there
inline float WheelTop(int top, int notches, int n) { return static_cast<float>(std::min(std::max(0, top + notches * 2), std::max(0, n - 1))); }
// a settable cell (h2_window.h WinCell) at `now` stepped `by` of its steps: its range's one clamp
inline float CellStep(const h2::WinCell& c, float now, int by) { return c.step > 0 ? std::min(std::max(now + c.step * static_cast<float>(by), c.least), c.most) : now; }

struct Hand
{
    int side = kTheirs, filter = 0;
    int row[2] = {0, 0};          // by Side: each side keeps its place
    int text = 0;                 // the card's text: the line at its top
    float scroll[2] = {-1, -1};   // a list moved by the wheel: the row at its top; under 0 it follows the hand
    pageinput::RepeatState walk, pick, read;
    uint32_t was = 0;             // the buttons held last frame
    Basket basket;                // the visit's picks, whatever the filter (h2_dockbasket.h)
    int pop = kPopNone;           // the pop-up up
    float popAge = 0, popScroll = 0;
    Asked after;                  // the leave the pop-up was opened by (kPopLeave)
    Choosing place;               // a place is being chosen: the hand is on the places, `side` and `row` stay on the thing
    // (a purchase's row of YOUR SHIP is told by its place in the basket, which a press may change: Settle follows it there. -1
    // nothing to follow: the row's own thing; -2 it is out of the basket: the hand stays at the place it was on)
    int landed = -1;
    bool whole = false;           // the folded card opened, until the hand moves on
    bool prices = false;          // the trader's BEST PRICES up, until the same press (h2_dockfill_dealer.h PriceList), and the row at its top
    float priceTop = 0;
    float clock = 0;
    Clicks clicks;                // (the last click on a row, for a double one; its list: the side)
};
// the hand on another row: what belonged to the one before goes
inline void Go(Hand& h, int side, int row)
{
    if (side != h.side || row != h.row[side])
        h.text = 0, h.whole = false, h.priceTop = 0;
    h.side = side, h.row[side] = row, h.scroll[side] = -1;
}
// the dealer's class of goods: his first row (the basket stays: it is the visit's, not the list's)
inline void Filter(Hand& h, int filter)
{
    if (filter == h.filter)
        return;
    Hand n;
    n.filter = filter, n.was = h.was, n.basket = h.basket, n.clock = h.clock; // (a button still down is no new press)
    h = n;
}
// the input a prompt stands for (h2_dockfill.h Describe's acts and h2_dockfill_dealer.h PopOf's, by their ids)
inline uint32_t IdBit(const std::string& id, int side)
{
    return id == "side" ? Bit(side == kTheirs ? kInYours : kInTheirs)
           : id == "filter"                    ? Bit(kInFilter)
           : id == "pick" || id == "confirm"   ? Bit(kInTrade)
           : id == "take"                      ? Bit(kInTake)
           : id == "amount"                    ? Bit(kInMore)
           : id == "leave"                     ? Bit(kInTake)
           : id == "go"                        ? Bit(kInGo)
           : id == "prices" || id == "details" ? Bit(kInWhole)
           : id == "close" || id == "cancel"   ? Bit(kInClose)
                                               : 0;
}
// what a press on a piece of `lane` stands for: a prompt's (kPartAct, its index), a list's CHECKOUT's (kPartCart, the list:
// WinList::cartAct), else 0
inline uint32_t ActBit(const h2::Window& lane, const h2::WinHit& at, int side)
{
    if (at.part == h2::kPartAct && at.index >= 0 && at.index < static_cast<int>(lane.acts.size()))
        return IdBit(lane.acts[static_cast<size_t>(at.index)].id, side);
    if (at.part == h2::kPartCart && at.at >= 0 && at.at < static_cast<int>(lane.lists.size()))
        return IdBit(lane.lists[static_cast<size_t>(at.at)].cartAct.id, side);
    return 0;
}
// a hit on the trader's BEST PRICES (its list, a row of it)
inline bool OfPrices(const h2::Window* on, const h2::WinHit& at)
{
    return on && (at.part == h2::kPartRow || at.part == h2::kPartList) && at.at >= 0 && at.at < static_cast<int>(on->lists.size()) &&
           on->lists[static_cast<size_t>(at.at)].id == dockdetail::kPriceListId;
}
// what of the page the mouse's pointer lights (h2_window.h Window::pointed): a button (the card's verb, a list's CHECKOUT) or a list's row,
// the same on every page, and only while a pointer is in use, the mouse or the pad's cursor shown (`resting`: a pad player's hidden one
// lights nothing). The game's (h2_dock.cpp Fill) and the bench's
inline void LightPointed(std::vector<h2::Window>& windows, const h2::WinHit& at, bool down, bool resting)
{
    const bool prices = at.part == h2::kPartRow && at.window < static_cast<int>(windows.size()) && OfPrices(&windows[static_cast<size_t>(at.window)], at); // (its rows are read, not pressed)
    const bool button = !resting && !prices && (at.part == h2::kPartVerb || at.part == h2::kPartCart || at.part == h2::kPartRow || at.part == h2::kPartPic); // (a picture strip opens under it)
    for (size_t i = 0; i < windows.size(); ++i)
    {
        const bool bar = !resting && h2::IsListBar(at) && windows[i].id == "page"; // (a list's position bar: the dealers' hold theirs, Step)
        const bool on = (button || bar) && at.window == static_cast<int>(i);
        windows[i].pointed = on ? h2::WinSubject(at) : 0, windows[i].pressing = on && down;
    }
}
// (the tabs under the pointer - lit, pulsing, turning - are every screen's one pass: h2\h2_winkit.h PointTabs, run by h2_game.cpp)
// the id of the prompt or plate of `on` at a hit, "" none there
inline std::string ActAt(const h2::Window* on, const h2::WinHit& at)
{
    return on && at.part == h2::kPartAct && at.index >= 0 && at.index < static_cast<int>(on->acts.size()) ? on->acts[static_cast<size_t>(at.index)].id : std::string();
}
// the row in hand's key in the basket ("" none)
inline std::string HandKey(const Hand& h, const Facts& f)
{
    const std::vector<Good>& l = f.goods[h.side];
    const int r = h.row[h.side];
    return r >= 0 && r < static_cast<int>(l.size()) ? dockdetail::KeyOfRow(h.side, l[static_cast<size_t>(r)]) : std::string();
}
// the row in hand itself
inline const Good* HandRow(const Hand& h, const Facts& f)
{
    const std::vector<Good>& l = f.goods[h.side];
    const int r = h.row[h.side];
    return r >= 0 && r < static_cast<int>(l.size()) ? &l[static_cast<size_t>(r)] : nullptr;
}
// its pick in the basket as it stands now, -1 none (a dealer's row: the last of it)
inline int HandPick(const Hand& h, const Facts& f)
{
    const Good* g = HandRow(h, f);
    if (g && g->pick >= 0)
        return g->pick < static_cast<int>(h.basket.size()) ? g->pick : -1;
    const std::string key = HandKey(h, f);
    for (size_t i = h.basket.size(); !key.empty() && i > 0; --i)
        if (h.basket[i - 1].id == key)
            return static_cast<int>(i - 1);
    return -1;
}
// A: where does it go? A dealer's thing that stacks: one more in the basket. One that goes on a hardpoint, the dealer's or your own:
// its places, the hand on the one it would be put on unasked, also where there is only one (and the hold)
inline void Where(Hand& h, const Facts& f)
{
    const std::string key = HandKey(h, f);
    const Item* it = dockdetail::ItemOf(f, key);
    const Good* g = HandRow(h, f);
    if (!it || !g)
        return;
    const Plan now = Weigh(f.items, f.ship, h.basket);
    // (no checkout with named hardpoints in this exe, fit_direct.h Ready: the route before it, one more of a dealer's row bought
    // where the game's window puts it; your own sold by X. Never a page that cannot buy a gun)
    if (!OnHardpoint(*it) || !f.direct)
    {
        if (it->side == kTheirs && Try(f.items, f.ship, h.basket, key, Picked(h.basket, key) + 1).fit == kFits)
            h.basket = With(h.basket, key, Picked(h.basket, key) + 1);
        return;
    }
    const bool more = h.side == kTheirs; // (a dealer's row: one more of it)
    if (more ? OneMore(f.items, f.ship, h.basket, now, *it).fit != kFits : it->hp.empty() && TakesIt(f.ship, *it).empty())
        return;
    const int pick = more ? -1 : HandPick(h, f);
    const bool carted = pick >= 0;
    if (carted && !h.basket[static_cast<size_t>(pick)].placed) // (being sold: it goes nowhere else until X takes it back)
        return;
    const std::vector<Spot> spots = SpotsFor(f.items, f.ship, h.basket, key, pick);
    if (spots.empty())
        return;
    // (always the mode, one free hardpoint too: "you can either choose a hardpoint or instead choose to have it sent to your hold", OW 2014)
    h.place.on = true, h.place.key = key, h.place.pick = pick, h.whole = false, h.text = 0;
    h.place.at = StartAt(spots, carted, !more && !it->hp.empty() && placedetail::Where(f.items, h.basket, *it, pick) == it->hp);
    h.walk = {};
}
// X: out of the basket (a thing that goes on a hardpoint one at a time, the last first; a stack whole); your own not in it: sold
inline void Take(Hand& h, const Facts& f)
{
    const std::string key = HandKey(h, f);
    const Item* it = dockdetail::ItemOf(f, key);
    if (!it)
        return;
    if (const int pick = HandPick(h, f); pick >= 0)
        h.basket.erase(h.basket.begin() + pick), h.landed = h.side == kYours && it->side == kTheirs ? -2 : -1;
    else if (h.side == kYours && it->side == kYours && Try(f.items, f.ship, h.basket, key, FirstPick(*it)).fit == kFits)
        h.basket = With(h.basket, key, FirstPick(*it));
}
// The card: where the thing in hand has a place on the ship it stands folded (h2_dockfill_dealer.h OnShip) until the press that opens it or a
// click on it (not on its verb), and folds again by the same; its words are walked only where they stand: folded, the stick that
// walks them is the view's (OW 2003)
// A card's words scrolled, the one rule of every page's (the maintainer, 18 Dec 2026: "a scroll bar for K&M, and the ability to use the
// right stick when the relevant field is highlighted"): the right stick or Page Up / Down by lines (held: repeating) - each page has one
// card of words, so the stick is always its; the wheel over that card (from the line at its top where it is over the words); its bar's
// lane pressed or dragged: the line its band names at the top (kPartTrack). `text` the line at the top; window `id`'s card `card`.
// `wheel` false: the page's own wheel rule stands (the dealers')
// `least`: -1 a card whose picture strip opens above the words' top (h2_window.h WinCard::picStrip): one line up from the first opens it,
// one down shuts it
inline int TextStep(int text, pageinput::RepeatState& read, const Ins& in, const h2::Window* on, const char* id, int card, uint32_t pressed, float dt, bool wheel = true, int least = 0)
{
    const bool over = on && on->id == id && in.at.at == card;
    if (over && in.down && in.at.part == h2::kPartTrack)
        return std::max(0, in.at.index);
    int t = text + pageinput::ScrollLines(pageinput::kInfoTextRepeat, read, (pressed & Bit(kInTextDown)) != 0, (pressed & Bit(kInTextUp)) != 0,
                                          (in.held & Bit(kInTextDown)) != 0, (in.held & Bit(kInTextUp)) != 0, dt);
    if (wheel && over && in.wheel && in.at.part == h2::kPartText)
        t = in.at.index + in.wheel;
    else if (wheel && over && in.wheel && (in.at.part == h2::kPartCard || in.at.part == h2::kPartTrack || in.at.part == h2::kPartPic))
        t += in.wheel;
    return std::max(least, t);
}
inline void Card(Hand& h, const Facts& f, const h2::Window* on, const Ins& in, uint32_t pressed, float dt)
{
    auto tap = [&](Input i) { return (pressed & Bit(i)) != 0; };
    const bool folds = dockdetail::OnShip(f);
    if (folds && (tap(kInWhole) || (in.click && on && on->id == "page" && in.at.part == h2::kPartCard)))
        h.whole = !h.whole, h.text = 0;
    const int to = TextStep(h.text, h.read, in, on, "page", 0, pressed, dt, false);
    if (!folds || h.whole)
        h.text = to;
}
// leaving (CLOSE, a room's tab, the right button on nothing): with picks the pop-up asks once (his words, 11 Dec 02:43)
inline Asked Leave(Hand& h, const Asked& a)
{
    if (h.basket.empty())
        return a;
    h.pop = kPopLeave, h.popAge = 0, h.popScroll = 0, h.after = a;
    return {};
}

// the pop-up's frame: its three verbs, its lists' scroll; nothing else reaches the page
inline Asked PopStep(Hand& h, const h2::Window* on, Ins in, float dt)
{
    h.popAge += dt;
    const uint32_t act = on && on->id == "pop" && in.at.part == h2::kPartAct ? ActBit(*on, in.at, h.side) : 0;
    const uint32_t pressed = in.pressed | (in.held & ~h.was) | (in.click ? act : 0);
    h.was = in.held;
    auto tap = [&](Input i) { return (pressed & Bit(i)) != 0; };
    h.popScroll = std::max(0.0f, h.popScroll + static_cast<float>(tap(kInDown) - tap(kInUp) + (on && on->id == "pop" ? in.wheel : 0)));
    if (h.popAge < kPopDeaf)
        return {};
    if (tap(kInClose) || (in.rightClick && !in.at.part))
        return h.pop = kPopNone, Asked();
    if (tap(kInTake) && h.pop == kPopLeave) // LEAVE WITHOUT: the basket goes, the leave is done
    {
        const Asked a = h.after;
        h.basket.clear(), h.pop = kPopNone;
        return a;
    }
    if (tap(kInTrade))
    {
        Asked a;
        a.ask = kAskConfirm, a.then = h.pop == kPopLeave ? h.after.ask : kAskNone, a.index = h.after.index;
        h.pop = kPopNone;
        return a;
    }
    return {};
}

// Choosing a place: the list's own buttons walk the places (the D-pad, the left stick - here alone, OW 2014 - the arrows, W / S, the wheel, a click), A
// puts the thing on the one in hand (a place that may not be chosen hears nothing), B or a click beside the list and the card leaves
// with nothing changed. Nothing else of the page hears a press meanwhile but the card's text
inline void PlaceStep(Hand& h, const Facts& f, const h2::Window* on, Ins in, float dt)
{
    const bool page = on && on->id == "page";
    const bool mine = page && in.at.part == h2::kPartRow && in.at.at == 0, list = page && in.at.at == 0 && (in.at.part == h2::kPartRow || in.at.part == h2::kPartList);
    const bool card = page && (in.at.part == h2::kPartCard || in.at.part == h2::kPartVerb || in.at.part == h2::kPartText || in.at.part == h2::kPartAmount ||
                               in.at.part == h2::kPartTrack); // (its words' bar is the card's: a press there scrolls, never closes)
    const uint32_t act = on ? ActBit(*on, in.at, h.side) : 0; // (a prompt's, the CHECKOUT's: as their keys are)
    bool put = false;
    if (in.click && mine)
        put = h.place.at == in.at.index, h.place.at = in.at.index;
    else if (in.click && act)
        in.pressed |= act;
    else if (in.click && page && in.at.part == h2::kPartVerb)
        put = true;
    else if ((in.rightClick && in.at.part != h2::kPartView) || (in.click && !list && !card && !(on && on->id == "prompts")))
        in.pressed |= Bit(kInClose); // (the right button on the ship turns the view: OW 2003)
    const uint32_t pressed = in.pressed | (in.held & ~h.was);
    h.was = in.held;
    auto tap = [&](Input i) { return (pressed & Bit(i)) != 0; };
    auto down = [&](Input i) { return (in.held & Bit(i)) != 0; };
    const std::vector<Spot> spots = SpotsFor(f.items, f.ship, h.basket, h.place.key, h.place.pick);
    if (tap(kInClose) || spots.empty()) // (the thing is gone: sold elsewhere, another ship)
        return h.place = {}, h.walk = {}, void();
    const int most = static_cast<int>(spots.size()) - 1;
    const int by = WalkBy(h.walk, tap(kInDown), tap(kInUp), down(kInDown), down(kInUp), dt) + (list || !in.at.part ? in.wheel : 0);
    h.place.at = std::min(std::max(0, h.place.at + by), most);
    if (page && in.at.part == h2::kPartText && in.wheel)
        h.text = std::max(0, in.at.index + in.wheel);
    Card(h, f, on, in, pressed, dt);
    const Spot& s = spots[static_cast<size_t>(h.place.at)];
    if ((!put && !tap(kInTrade)) || s.fit != kFits)
        return;
    if (!s.here)
        h.basket = PutOn(f.items, h.basket, h.place.key, h.place.pick, s.hp);
    if (const Item* it = !s.here && h.side == kYours ? dockdetail::ItemOf(f, h.place.key) : nullptr; it && it->side == kTheirs)
        for (size_t i = 0; i < h.basket.size(); ++i)
            if (const Pick& k = h.basket[i]; k.id == h.place.key && k.placed && basketdetail::SameHp(k.hp, s.hp))
                h.landed = static_cast<int>(i);
    h.place = {}, h.walk = {};
}

// One frame. `busy`: the last thing asked has not been answered yet (the checkout): nothing more is asked
inline Asked Step(Hand& h, const Facts& f, const std::vector<h2::Window>& windows, Ins in, float dt, bool busy)
{
    h.clock += dt;
    const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(windows.size()) ? &windows[static_cast<size_t>(in.at.window)] : nullptr;
    if (h.pop != kPopNone)
        return PopStep(h, on, in, dt);
    if (h.place.on && !(in.click && on && in.at.part == h2::kPartTab))
        return PlaceStep(h, f, on, in, dt), Asked();
    if (h.place.on) // (a room's tab: the mode left, the tab does what it does at once)
        h.place = {}, h.walk = {};
    const bool page = on && on->id == "page";
    const int side = in.at.at == 0 ? kYours : kTheirs; // (Describe's lists: the player's, the dealer's)
    const uint32_t act = on ? ActBit(*on, in.at, h.side) : 0; // (a prompt's, a list's CHECKOUT's)
    const bool prices = OfPrices(on, in.at); // (BEST PRICES: the wheel walks it, no press means anything on it)
    if (prices && in.at.part == h2::kPartRow)
        in.click = in.rightClick = false;
    const int rows[2] = {static_cast<int>(f.goods[kTheirs].size()), static_cast<int>(f.goods[kYours].size())};

    // the mouse: a click on a row takes it in hand, a second on it is A (your own that goes nowhere: X, sold); on a word does what
    // the word says; the other button takes a row in hand and no more (OW 2003: held, it turns the view)
    bool pickNow = false;
    if (in.click && page && in.at.part == h2::kPartRow)
    {
        pickNow = SecondClick(h.clicks, side, in.at.index, h.clock);
        Go(h, side, in.at.index);
    }
    if (in.click && page && in.at.part == h2::kPartFilter)
        Filter(h, in.at.index);
    if (const size_t l = static_cast<size_t>(in.at.at - h2::kBarList); in.down && page && h2::IsListBar(in.at) && l < on->lists.size()) // (its list goes there, the hand stays)
        (on->lists[l].id == dockdetail::kPriceListId ? h.priceTop : h.scroll[l == 0 ? kYours : kTheirs]) = static_cast<float>(in.at.index);
    if (in.click && on && in.at.part == h2::kPartTab && !busy)
    {
        const bool room = in.at.index >= 0 && in.at.index < static_cast<int>(f.rooms.size()) && f.rooms[static_cast<size_t>(in.at.index)].group == 0 &&
                          !f.rooms[static_cast<size_t>(in.at.index)].on; // (another room asks; a Neural Net window keeps the basket)
        Asked a;
        a.ask = kAskRoom, a.index = in.at.index;
        return room ? Leave(h, a) : a;
    }
    if (in.click)
        in.pressed |= act;
    if (in.click && page && in.at.part == h2::kPartVerb)
        in.pressed |= f.verb == kVerbSell || f.verb == kVerbRemove ? Bit(kInTake) : f.verb == kVerbAdd ? Bit(kInTrade) : 0;
    if (in.rightClick && page && in.at.part == h2::kPartRow)
        Go(h, side, in.at.index);
    if (in.rightClick && !in.at.part)
        in.pressed |= Bit(kInClose);
    int wheelBy = 0;
    if (in.wheel && page && (in.at.part == h2::kPartVerb || in.at.part == h2::kPartAmount))
        wheelBy = -in.wheel;
    else if (in.wheel && page && in.at.part == h2::kPartText)
        h.text = std::max(0, in.at.index + in.wheel);

    const uint32_t pressed = in.pressed | (in.held & ~h.was);
    h.was = in.held;
    auto tap = [&](Input i) { return (pressed & Bit(i)) != 0; };
    auto down = [&](Input i) { return (in.held & Bit(i)) != 0; };
    if (tap(kInClose) && !busy)
    {
        Asked a;
        a.ask = kAskClose;
        return Leave(h, a);
    }

    // the filter, the side, the row, the text
    const int classes = static_cast<int>(f.filters.size());
    if (const int turn = classes ? tap(kInFilter) - tap(kInFilterBack) : 0)
        Filter(h, (h.filter + turn + classes) % classes);
    if (tap(kInYours) && h.side != kYours && rows[kYours])
        Go(h, kYours, h.row[kYours]);
    if (tap(kInTheirs) && h.side != kTheirs && rows[kTheirs])
        Go(h, kTheirs, h.row[kTheirs]);
    if (const int by = WalkBy(h.walk, tap(kInDown), tap(kInUp), down(kInDown), down(kInUp), dt); by && rows[h.side])
        Go(h, h.side, RowIn(h.row[h.side] + by, rows[h.side]));
    // (BEST PRICES up and gone by one press, over every good walked to; while it runs past its place the stick that walks a card's words walks it)
    if (f.priced && tap(kInWhole) && HandRow(h, f))
        h.prices = !h.prices, h.priceTop = 0;
    if (dockdetail::PricesMore(f) && h.prices)
    {
        const int all = static_cast<int>(f.quotes.size());
        const int by = pageinput::ScrollLines(pageinput::kInfoTextRepeat, h.read, tap(kInTextDown), tap(kInTextUp), down(kInTextDown), down(kInTextUp), dt) + (prices ? in.wheel * 2 : 0);
        h.priceTop = static_cast<float>(std::min(std::max(0, static_cast<int>(h.priceTop) + by), std::max(0, all - f.priceRows)));
    }
    else
        Card(h, f, on, in, pressed, dt);
    if (busy)
        return {};

    // the basket: A, X; RT / LT one more or fewer of a row that stacks (held: faster, on to the most; 0 = out). `f.most`: the most
    // the rule lets this row go to, the rest as it is
    const std::string key = HandKey(h, f);
    const Item* const thing = dockdetail::ItemOf(f, key);
    if (pickNow && thing && h.side == kYours && !OnHardpoint(*thing))
    {
        if (HandPick(h, f) < 0)
            Take(h, f);
    }
    else if (tap(kInTrade) || pickNow)
        Where(h, f);
    else if (tap(kInTake))
        Take(h, f);
    else if (thing && !OnHardpoint(*thing))
    {
        const int now = Picked(h.basket, key), most = std::max(0, f.most), jump = std::max(1, most / 100);
        const int repeats = pageinput::Step(pageinput::kListRepeat, h.pick, down(kInMore) != down(kInLess), dt) * jump;
        int n = now + tap(kInMore) - tap(kInLess) + (down(kInMore) ? repeats : -repeats) + wheelBy;
        n = std::min(std::max(0, n), std::max(now, most));
        if (n != now && (n < now || Try(f.items, f.ship, h.basket, key, n).fit == kFits))
            h.basket = With(h.basket, key, n);
    }
    // the one press: the pop-up when the basket fits; else the hand to the first pick that does not, where a list shows it
    if (tap(kInGo) && !h.basket.empty())
    {
        const Plan p = Judged(Weigh(f.items, f.ship, h.basket), f.cartNo); // (the checkout's own no too: the pop-up never offers what it refuses)
        if (p.fits)
            h.pop = kPopAsk, h.popAge = 0, h.popScroll = 0, h.after = {};
        else
            for (const Line& l : p.lines)
                for (int s = 0; l.fit != kFits && s < 2; ++s)
                    for (size_t i = 0; i < f.goods[s].size(); ++i)
                        if (dockdetail::KeyOfRow(s, f.goods[s][i]) == l.id)
                            return Go(h, s, static_cast<int>(i)), Asked();
    }
    return {};
}
// the wheel over a list: the row at its top goes by the notches from the one that stands there (`top`: its pane's box says it)
inline void Wheel(Hand& h, const Facts& f, int side, int top, int notches)
{
    h.scroll[side] = WheelTop(top, notches, static_cast<int>(f.goods[side].size()));
}

// ---- the bar's hand (one picker, the game's): the list's walk moves the hand and asks the game's own hover onto that
// person (h2_dockbar.cpp: exe::TrackHotspotMouseMove at its pick box's middle); A, Enter or a second click on the row talks to the one
// hovered (exe::TrackHotspotMouseButton there). The mouse in the room is the game's: where its hover goes, the hand follows (the host)
struct BarHand
{
    int row = 0;
    pageinput::RepeatState walk;
    Clicks clicks;
    float clock = 0;
    uint32_t was = 0;
    bool lit = false;     // the hand has a row: walked, clicked, or the game's hover came onto a person
    int hovered = -1;     // the game's hovered person last frame (its row)
    int act = -1;         // the hand is on the room's actions that have no button of their own: which of them (RoomMore); -1 on the people
    float talk = -1;      // the clock as a talk was asked, -1 none: Talks
    // A TALK BEGINS: the game's camera goes to the two of them some frames before its scene says so, and the people in view and their order are that
    // camera's. The cards stay as they were until the page goes with the scene; a talk that brings none has the list back after this
    static constexpr float kTalkS = 0.5f;
    bool Talks() const { return talk >= 0 && clock - talk < kTalkS; }
};
// The hand after the game's hover was read (`hovered`: its person's row, -1 none) and the hand's own ask this frame (`asked`): the
// hand follows the hover when the hover moved by itself (the mouse in the room), else it stays where it was walked - on the
// player's own row too, where the game's hover may name no one (seen in the bench world, 18 Dec 2026: the tracker at the middle of
// the player's pick box hovered nothing, every visit). The row lit: the hand's once it has one
inline int BarFollow(BarHand& h, int hovered, bool asked, int n)
{
    if (hovered >= 0 && hovered != h.hovered && !asked)
        h.row = hovered, h.lit = true;
    h.lit = h.lit || asked;
    h.hovered = hovered, h.row = RowIn(h.row, n);
    return h.lit && n ? h.row : -1;
}
struct BarAsk
{
    bool hover = false; // the game's hover to the row in hand
    bool talk = false;  // ... and a talk to it
    Asked room;         // a room's tab or a Neural Net window's pressed (kAskRoom), as on every docked page
};
inline BarAsk BarStep(BarHand& h, const Facts& f, const std::vector<h2::Window>& windows, Ins in, float dt)
{
    h.clock += dt;
    const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(windows.size()) ? &windows[static_cast<size_t>(in.at.window)] : nullptr;
    const int n = static_cast<int>(f.people.size());
    BarAsk a;
    if (in.click && on && on->id == "people" && in.at.part == h2::kPartRow && n)
        a.talk = SecondClick(h.clicks, 0, in.at.index, h.clock), h.row = RowIn(in.at.index, n), a.hover = true;
    if (in.click && on && in.at.part == h2::kPartTab)
        a.room.ask = kAskRoom, a.room.index = in.at.index;
    if (in.click && on && on->id == "prompts" && in.at.part == h2::kPartAct && in.at.index >= 0 && in.at.index < static_cast<int>(on->acts.size()))
    {
        const std::string& id = on->acts[static_cast<size_t>(in.at.index)].id;
        in.pressed |= id == "talk" || id == "act" ? Bit(kInTrade) : id == "more" ? Bit(kInUp) : id == "room" ? Bit(kInFilter) : id == "walk" ? Bit(kInTheirs) : 0u;
        for (const RoomAct& act : RoomActs(f))
            in.pressed |= act.in != kInputs && f.rooms[static_cast<size_t>(act.tab)].id == id ? Bit(act.in) : 0u;
    }
    const uint32_t pressed = in.pressed | (in.held & ~h.was);
    h.was = in.held;
    auto tap = [&](Input i) { return (pressed & Bit(i)) != 0; };
    auto down = [&](Input i) { return (in.held & Bit(i)) != 0; };
    // the room's actions without a button of their own: up to them, right and left along them, A gives the one in hand, down back to the people
    const std::vector<int> more = RoomMore(f);
    if (const int most = static_cast<int>(more.size()) - 1; most < 0 || (h.act >= 0 && tap(kInDown)))
        h.act = -1;
    else if (h.act < 0 ? tap(kInUp) : true)
        h.act = std::clamp(h.act < 0 ? 0 : h.act + tap(kInTheirs) - tap(kInYours), 0, most);
    if (h.act >= 0)
    {
        if (tap(kInTrade))
            a.room.ask = kAskRoom, a.room.index = more[static_cast<size_t>(h.act)];
        h.walk = {};
    }
    const bool up = h.act >= 0, ups = !more.empty(); // (then up and down are not the people's)
    // (the cards stand side by side: right and left walk them; down and up too, as every list's)
    const int by = up ? 0 : WalkBy(h.walk, (tap(kInDown) && !ups) || tap(kInTheirs), (tap(kInUp) && !ups) || tap(kInYours), (down(kInDown) && !ups) || down(kInTheirs), (down(kInUp) && !ups) || down(kInYours), dt) +
                   (on && on->id == "people" ? in.wheel : 0);
    if (by && n) // (no one hovered yet: the first press hovers the row the hand kept)
        h.row = RowIn(f.row < 0 ? h.row : h.row + by, n), a.hover = true;
    if (tap(kInTrade) && n && !up) // (A talks to the one lit - TALK is prompted only then; with no one lit it lights the row the hand kept)
        a.talk = f.row >= 0, a.hover = true;
    if (const int to = BarStepTo(f, tap(kInFilter), tap(kInFilterBack)); to >= 0) // (the shoulders: the next room, as on the room's own bar)
        a.room.ask = kAskRoom, a.room.index = to;
    for (const RoomAct& act : RoomActs(f)) // (one of the room's actions, as its tab's press)
        if (act.in != kInputs && tap(act.in))
            a.room.ask = kAskRoom, a.room.index = act.tab;
    h.row = RowIn(h.row, n);
    return a;
}
// The repair page's hand: the row in hand, which rows are left (by id: every row is ticked as the game's window ticks them), the
// pop-up. A ticks the row (a click on it too); X all or none; Y asks once (the pop-up: A confirms, B cancels); B closes the page
struct MendHand
{
    int row = 0;
    std::vector<std::string> left;
    int pop = kPopNone;
    pageinput::RepeatState walk;
    float clock = 0;
    uint32_t was = 0;
    int text = 0; // (its card's words, the line at their top: TextStep)
    pageinput::RepeatState read;
};
struct MendAsk
{
    bool repair = false; // the pop-up confirmed: DoRepair's sends for the ticked rows
    bool close = false;  // the page closed (B), as the game's window's CLOSE
    Asked room;          // a room's tab or a Neural Net window's pressed (kAskRoom), as on every docked page
    int death = -1;      // the log's force mode: the window's button pressed (kDeathActs' button), -1 none
    bool accept = false; // the JOB BOARD's ACCEPT on the row in hand: asked, then sent
    bool beside = false; // the tab beside it: the NEWS from the JOB BOARD, and back
    bool map = false;    // the LOG's SHOW ON MAP on the live objective
    int ship = -1;       // the ship dealer's: this one chosen, -1 none
    bool buy = false;    // ... BUY SHIP on the chosen one
    float zoom = 0;      // ... the ship in view nearer (over 0) or farther, held
    bool mount = false, jettison = false, compare = false; // the INVENTORY's on the row in hand
    int look = -1, go = -1; // the MAP's: the map's middle on this row of the left list; its press (a route to it, the base's system opened), -1 none
    int mark = -1;          // ... a waypoint set on this row's place, or taken away where one stands, -1 none
    int layer = -1;         // ... this row of the layers pressed
    std::string act;        // ... what may be done with the selection, or the briefing's answer: its id (Facts::map), "" none
    int mp = kMpNothing; // CHAT's and GROUP's on the row in hand (MpDo)
};
inline bool Left(const MendHand& h, const std::string& id) { return std::find(h.left.begin(), h.left.end(), id) != h.left.end(); }
inline MendAsk MendStep(MendHand& h, const Facts& f, const std::vector<h2::Window>& windows, Ins in, float dt)
{
    h.clock += dt;
    const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(windows.size()) ? &windows[static_cast<size_t>(in.at.window)] : nullptr;
    const int n = static_cast<int>(f.mends.size());
    MendAsk a;
    if (in.click && on && in.at.part == h2::kPartTab && h.pop == kPopNone)
        a.room.ask = kAskRoom, a.room.index = in.at.index;
    if (in.click && on && on->id == "repair" && in.at.part == h2::kPartRow && n && h.pop == kPopNone)
        h.row = RowIn(in.at.index, n), in.pressed |= Bit(kInTrade);
    if (in.click && on && on->id == "repair" && in.at.part == h2::kPartCart && h.pop == kPopNone) // (its cart line's REPAIR: Y's)
        in.pressed |= Bit(kInGo);
    if (in.click && on && (on->id == "prompts" || on->id == "pop") && in.at.part == h2::kPartAct && in.at.index >= 0 && in.at.index < static_cast<int>(on->acts.size()))
    {
        const std::string& id = on->acts[static_cast<size_t>(in.at.index)].id;
        in.pressed |= id == "tick" || id == "confirm" ? Bit(kInTrade) : id == "all" ? Bit(kInTake) : id == "repair" ? Bit(kInGo) : id == "walk" ? Bit(kInDown) : id == "close" || id == "cancel" ? Bit(kInClose) : 0u;
    }
    const uint32_t pressed = in.pressed | (in.held & ~h.was);
    h.was = in.held;
    auto tap = [&](Input i) { return (pressed & Bit(i)) != 0; };
    auto down = [&](Input i) { return (in.held & Bit(i)) != 0; };
    if (h.pop != kPopNone)
    {
        if (tap(kInTrade))
            a.repair = true, h.pop = kPopNone;
        else if (tap(kInClose))
            h.pop = kPopNone;
        return a;
    }
    const int by = WalkBy(h.walk, tap(kInDown), tap(kInUp), down(kInDown), down(kInUp), dt) +
                   (on && on->id == "repair" && (in.at.part == h2::kPartList || in.at.part == h2::kPartRow) ? in.wheel : 0); // (over its card the wheel is the words')
    if (by && n)
        h.row = RowIn(h.row + by, n);
    h.row = RowIn(h.row, n);
    h.text = h.row != f.row && f.row >= 0 ? 0 : TextStep(h.text, h.read, in, on, "repair", 0, pressed, dt);
    if (tap(kInTrade) && n)
    {
        const std::string& id = f.mends[static_cast<size_t>(h.row)].id;
        if (Left(h, id))
            h.left.erase(std::find(h.left.begin(), h.left.end(), id));
        else
            h.left.push_back(id);
    }
    if (tap(kInTake) && n) // (all when any is left, else none)
    {
        bool anyLeft = false;
        for (const MendRow& m : f.mends)
            anyLeft = anyLeft || Left(h, m.id);
        h.left.clear();
        if (!anyLeft)
            for (const MendRow& m : f.mends)
                h.left.push_back(m.id);
    }
    if (tap(kInGo) && MayRepair(f))
        h.pop = kPopAsk;
    if (tap(kInClose))
        a.close = true;
    if (const int to = BarStepTo(f, tap(kInFilter), tap(kInFilterBack)); to >= 0)
        a.room.ask = kAskRoom, a.room.index = to;
    return a;
}
// The ship dealer's hand: up and down choose a ship (the game's window's own choice, so the row in hand is always the one its 3D view
// shows), a click on a row too; A or a click on the verb opens the game's next stage, whose BUY SHIP asks; left and right scroll its
// words, the wheel and their bar too - the right stick turns the ship (h2_dockships.cpp) -; + and - zoom; B closes; the tabs as on every page
struct ShipHand
{
    pageinput::RepeatState walk, read;
    uint32_t was = 0;
    int text = 0; // (its words' line at their top: TextStep)
    int of = -1;  // ... of this ship
    float zoom = 1; // how far it is seen from, times where it stands framed by its size: another ship starts there
};
constexpr float kShipNearest = 0.35f, kShipFarthest = 2.5f;
constexpr int kShipTextBy = 3; // (a press of left or right goes on by so many lines, as the page before)
inline MendAsk ShipStep(ShipHand& h, const Facts& f, const std::vector<h2::Window>& windows, Ins in, float dt)
{
    const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(windows.size()) ? &windows[static_cast<size_t>(in.at.window)] : nullptr;
    const int n = static_cast<int>(f.sale.offers.size());
    MendAsk a;
    if (in.click && on && in.at.part == h2::kPartTab)
        a.room.ask = kAskRoom, a.room.index = in.at.index;
    if (in.click && on && on->id == "ships" && in.at.part == h2::kPartRow && in.at.index >= 0 && in.at.index < n && in.at.index != f.row)
        a.ship = in.at.index;
    if (in.click && on && on->id == "ships" && in.at.part == h2::kPartVerb)
        in.pressed |= Bit(kInTrade);
    if (in.click && on && on->id == "prompts" && in.at.part == h2::kPartAct && in.at.index >= 0 && in.at.index < static_cast<int>(on->acts.size()))
    {
        const std::string& id = on->acts[static_cast<size_t>(in.at.index)].id;
        in.pressed |= id == "buy" ? Bit(kInTrade) : id == "walk" ? Bit(kInDown) : id == "close" ? Bit(kInClose) : 0u;
    }
    const uint32_t pressed = in.pressed | (in.held & ~h.was);
    h.was = in.held;
    auto tap = [&](Input i) { return (pressed & Bit(i)) != 0; };
    auto down = [&](Input i) { return (in.held & Bit(i)) != 0; };
    const int by = WalkBy(h.walk, tap(kInDown), tap(kInUp), down(kInDown), down(kInUp), dt) +
                   (on && on->id == "ships" && (in.at.part == h2::kPartList || in.at.part == h2::kPartRow) ? in.wheel : 0);
    if (by && n)
        if (const int to = f.row < 0 ? 0 : RowIn(f.row + by, n); to != f.row)
            a.ship = to;
    // (its words from their top for another ship; a pad's right stick is the ship's: f.keys says which device)
    const uint32_t stick = f.keys[kInTextDown].glyph.Has() ? Bit(kInTextUp) | Bit(kInTextDown) : 0u;
    Ins read = in;
    read.held &= ~stick;
    const int side = (tap(kInTheirs) ? kShipTextBy : 0) - (tap(kInYours) ? kShipTextBy : 0);
    h.text = h.of != f.row ? 0 : std::max(0, TextStep(h.text, h.read, read, on, "ships", 0, pressed & ~stick, dt) + side);
    h.zoom = h.of != f.row ? 1 : h.zoom;
    h.of = f.row;
    a.zoom = static_cast<float>(down(kInMore)) - static_cast<float>(down(kInLess));
    a.buy = tap(kInTrade) && f.sale.may && a.ship < 0;
    a.close = tap(kInClose);
    return a;
}
// The STATUS page's hand (the repair page's hand without ticks or a pop-up: it reads, it does nothing to the game): the walk over the
// factions (the card follows the row in hand), a row clicked, the wheel; B closes; the tabs as on every page, the shoulders BarStepTo
// (`list`: the page window's id whose rows it walks, `rows` their count; under 0: STATUS's factions)
inline MendAsk StatusStep(MendHand& h, const Facts& f, const std::vector<h2::Window>& windows, Ins in, float dt, const char* list = "status", int rows = -1)
{
    h.clock += dt;
    const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(windows.size()) ? &windows[static_cast<size_t>(in.at.window)] : nullptr;
    const int n = rows >= 0 ? rows : static_cast<int>(f.standings.size());
    MendAsk a;
    if (in.click && on && in.at.part == h2::kPartTab)
        a.room.ask = kAskRoom, a.room.index = in.at.index;
    if (in.click && on && on->id == list && in.at.part == h2::kPartRow && n)
        h.row = RowIn(in.at.index, n);
    if (in.click && on && on->id == "prompts" && in.at.part == h2::kPartAct && in.at.index >= 0 && in.at.index < static_cast<int>(on->acts.size()))
    {
        const std::string& id = on->acts[static_cast<size_t>(in.at.index)].id;
        in.pressed |= id == "walk" ? Bit(kInDown) : id == "window" ? Bit(kInFilter) : id == "close" ? Bit(kInClose) : 0u;
    }
    const uint32_t pressed = in.pressed | (in.held & ~h.was);
    h.was = in.held;
    auto tap = [&](Input i) { return (pressed & Bit(i)) != 0; };
    auto down = [&](Input i) { return (in.held & Bit(i)) != 0; };
    const int by = WalkBy(h.walk, tap(kInDown), tap(kInUp), down(kInDown), down(kInUp), dt) + (on && on->id == list && (in.at.part == h2::kPartList || in.at.part == h2::kPartRow) ? in.wheel : 0); // (over its card the wheel is the words', TextStep)
    h.row = RowIn(h.row + by, n);
    if (tap(kInClose))
        a.close = true;
    if (const int to = BarStepTo(f, tap(kInFilter), tap(kInFilterBack)); to >= 0)
        a.room.ask = kAskRoom, a.room.index = to;
    return a;
}
// The STATUS page's hand: StatusStep's walk, and its list's filter (X the next one, a click on its tab) and order (Y), as the Neural Net's
// page had them; the D-pad's sides go on by as many rows as the list shows. They stand until the player changes them, over every open
struct FactionView
{
    int filter = 0; // (which of Facts::filters)
    bool byName = false;
};
inline MendAsk FactionStep(MendHand& h, FactionView& v, const Facts& f, const std::vector<h2::Window>& windows, const Ins& in, float dt)
{
    const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(windows.size()) ? &windows[static_cast<size_t>(in.at.window)] : nullptr;
    const uint32_t pressed = in.pressed | (in.held & ~h.was);
    const std::string act = in.click ? ActAt(on, in.at) : std::string();
    MendAsk a = StatusStep(h, f, windows, in, dt);
    const int n = static_cast<int>(f.standings.size()), filters = static_cast<int>(f.filters.size()), was = v.filter;
    if (const int by = ((pressed & Bit(kInTheirs)) ? 1 : 0) - ((pressed & Bit(kInYours)) ? 1 : 0))
        h.row = RowIn(h.row + by * std::max(1, f.listRows), n);
    if (f.answered && filters && in.click && on && on->id == "status" && in.at.part == h2::kPartFilter)
        v.filter = RowIn(in.at.index, filters);
    else if (f.answered && filters && ((pressed & Bit(kInTake)) || act == "filter"))
        v.filter = (v.filter + 1) % filters;
    if (v.filter != was)
        h.row = 0;
    if (f.answered && ((pressed & Bit(kInGo)) || act == "sort"))
        v.byName = !v.byName;
    return a;
}
// The INFO page's hand: one of its lists in hand, the D-pad's sides go to the next that has rows (round the ends), a click or the wheel on a
// list takes it; STATUS's step walks its rows; each list keeps its row. SHOW ON MAP (Y), the card's words scrolled, CLOSE, the shoulders
struct InfoHand
{
    MendHand m; // (its row: the one of the list in hand)
    int list = kInfoFactions;
    int row[kInfoLists] = {};
};
// (`id`: the page window's, of any page of several lists)
inline MendAsk InfoStep(InfoHand& h, const Facts& f, const std::vector<h2::Window>& windows, const Ins& in, float dt, const char* id = "info")
{
    const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(windows.size()) ? &windows[static_cast<size_t>(in.at.window)] : nullptr;
    const InfoPage& p = f.info;
    const uint32_t pressed = in.pressed | (in.held & ~h.m.was);
    const std::string act = in.click ? ActAt(on, in.at) : std::string();
    auto take = [&](int list) {
        if (list < 0 || list >= kInfoLists || list == h.list || !p.lists[list].stands || p.lists[list].rows.empty())
            return;
        h.row[h.list] = h.m.row, h.list = list, h.m.row = h.row[list];
    };
    const bool onList = on && on->id == id &&(in.at.part == h2::kPartRow || in.at.part == h2::kPartList);
    if (onList && (in.click || in.wheel))
        take(in.at.at);
    if (const int by = ((pressed & Bit(kInTheirs)) || act == "side" ? 1 : 0) - ((pressed & Bit(kInYours)) ? 1 : 0); by && !p.order.empty())
    {
        const int n = static_cast<int>(p.order.size()), here = static_cast<int>(std::find(p.order.begin(), p.order.end(), h.list) - p.order.begin()) % n;
        for (int i = 1; i < n; ++i)
            if (const int to = p.order[static_cast<size_t>(((here + by * i) % n + n) % n)]; !p.lists[to].rows.empty())
            {
                take(to);
                break;
            }
    }
    MendAsk a = StatusStep(h.m, f, windows, in, dt, id, static_cast<int>(p.lists[h.list].rows.size()));
    h.row[h.list] = h.m.row;
    h.m.text = TextStep(h.m.text, h.m.read, in, on, id, 0, pressed, dt);
    a.map = f.goalMap && ((pressed & Bit(kInGo)) || act == "map");
    return a;
}
// ---- CHAT and GROUP
// The order the players stand in (mpgroup.h Order), as the game's window has it: it starts by GROUP, the highest number first; a press on
// the head they stand by turns it, one on another head takes that column as it last stood. A pad steps from column to column, each one way
// and then the other
struct MpSort
{
    int by = 1;
    bool up[kMpColumns] = {};
    void Head(int col)
    {
        if (col == by)
            up[col] = !up[col];
        else if (col >= 0 && col < kMpColumns)
            by = col;
    }
    void Next()
    {
        if (!up[by])
            up[by] = true;
        else
            up[by] = false, by = (by + 1) % kMpColumns;
    }
};
// Their hand: INFO's over the page's lists, the sort, and what the row in hand offers (MpPage::acts) by its key, its prompt or the card's verb -
// never on the press that brought another row into the hand. `players`: which list is the table that sorts
inline MendAsk MpStep(InfoHand& h, MpSort& sort, const Facts& f, const std::vector<h2::Window>& windows, const Ins& in, float dt, const char* id, int players)
{
    const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(windows.size()) ? &windows[static_cast<size_t>(in.at.window)] : nullptr;
    const uint32_t pressed = in.pressed | (in.held & ~h.m.was);
    const std::string act = in.click ? ActAt(on, in.at) : std::string();
    const int list = h.list, row = h.m.row;
    MendAsk a = InfoStep(h, f, windows, in, dt, id);
    if (in.click && on && on->id == id && in.at.part == h2::kPartHead && in.at.at == players)
        sort.Head(in.at.index);
    else if ((pressed & Bit(kInMore)) || act == "sort")
        sort.Next();
    else if (h.list == list && h.m.row == row && !a.close && a.room.ask == Asked().ask)
        for (const MpAct& k : f.mp.acts)
            if ((pressed & Bit(k.in)) || act == k.id || (k.verb && in.click && on && on->id == id && in.at.part == h2::kPartVerb))
            {
                a.mp = k.what;
                break;
            }
    return a;
}
// CHAT's: the same over its one table; a click on the line typed in opens it (it is no list to take in hand), one on a row chooses whom the line
// goes to: the wheel and the walk only look
inline MendAsk ChatStep(InfoHand& h, MpSort& sort, const Facts& f, const std::vector<h2::Window>& windows, Ins in, float dt)
{
    const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(windows.size()) ? &windows[static_cast<size_t>(in.at.window)] : nullptr;
    const bool line = on && on->id == "chat" && in.at.at == kChatLine && (in.at.part == h2::kPartRow || in.at.part == h2::kPartList), open = line && in.click;
    const bool pick = in.click && on && on->id == "chat" && in.at.at == kChatPlayers && in.at.part == h2::kPartRow;
    const std::string act = in.click ? ActAt(on, in.at) : std::string();
    if (line || (f.mp.typing && !act.empty()))
        in.click = false, in.wheel = 0;
    if (f.mp.typing) // (the keys and the pad's buttons are the line's, the mouse stays the page's)
        in.pressed = in.held = 0;
    MendAsk a = MpStep(h, sort, f, windows, in, dt, "chat", kChatPlayers);
    if (f.mp.typing)
        h.m.was = ~0u, a.mp = act == "send" ? kMpSend : act == "cancel" ? kMpDrop : act == "to" ? kMpNext : a.mp; // (a button still down as the line closes is no press of the page's)
    else if (open)
        a.mp = kMpType;
    if (pick && a.mp == kMpNothing)
        a.mp = kMpPick;
    return a;
}
// ---- (CHAT and GROUP end)
// The INVENTORY page's hand: the D-pad's sides and a click on a tab change the class, STATUS's step walks its rows; A, a second click on a row
// or a click on the card's verb mounts it or takes it off (docked), X lets go of it (in space), R3 sets COMPARE on a mounted item and puts
// BEST PRICES up and away on a good (never both: h2_dockread.cpp:565-585); while those run past their place the stick that walks the card's
// words walks them
struct HoldHand
{
    MendHand m;
    int filter = 0; // (which of Facts::filters)
    bool prices = false;
    float priceTop = 0;
    Clicks clicks;
};
inline MendAsk HoldStep(HoldHand& h, const Facts& f, const std::vector<h2::Window>& windows, Ins in, float dt)
{
    const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(windows.size()) ? &windows[static_cast<size_t>(in.at.window)] : nullptr;
    const uint32_t pressed = in.pressed | (in.held & ~h.m.was);
    auto tap = [&](Input i) { return (pressed & Bit(i)) != 0; };
    const std::string act = in.click ? ActAt(on, in.at) : std::string();
    const bool mine = on && on->id == "inventory", prices = OfPrices(on, in.at);
    const int n = static_cast<int>(f.goods[kYours].size()), classes = static_cast<int>(f.filters.size()), filter = h.filter, row = h.m.row;
    const bool twice = in.click && mine && !prices && in.at.part == h2::kPartRow && SecondClick(h.clicks, 0, in.at.index, h.m.clock);
    if (in.click && mine && in.at.part == h2::kPartFilter && in.at.index >= 0 && in.at.index < classes)
        h.filter = in.at.index;
    else if (const int by = (tap(kInTheirs) || act == "tab" ? 1 : 0) - (tap(kInYours) ? 1 : 0); by && classes)
        h.filter = ((h.filter + by) % classes + classes) % classes;
    Ins list = in;
    if (prices) // (a base's price is read, never pressed; the wheel there is its own)
        list.click = false, list.wheel = 0;
    MendAsk a = StatusStep(h.m, f, windows, list, dt, "inventory", n);
    if (h.filter != filter)
        h.m.row = 0;
    const bool same = h.filter == filter && h.m.row == row;
    if (!same)
        h.m.text = 0, h.priceTop = 0;
    if (f.priced && (tap(kInWhole) || act == "prices"))
        h.prices = !h.prices, h.priceTop = 0;
    auto down = [&](Input i) { return (in.held & Bit(i)) != 0; };
    if (dockdetail::PricesMore(f) && h.prices)
    {
        const int by = pageinput::ScrollLines(pageinput::kInfoTextRepeat, h.m.read, tap(kInTextDown), tap(kInTextUp), down(kInTextDown), down(kInTextUp), dt) + (prices ? in.wheel * 2 : 0);
        h.priceTop = static_cast<float>(std::min(std::max(0, static_cast<int>(h.priceTop) + by), std::max(0, static_cast<int>(f.quotes.size()) - f.priceRows)));
    }
    else if (same)
        h.m.text = TextStep(h.m.text, h.m.read, in, on, "inventory", 0, pressed, dt);
    const bool verb = in.click && mine && in.at.part == h2::kPartVerb;
    a.mount = same && f.hold.mounts && (tap(kInTrade) || act == "mount" || verb || twice);
    a.jettison = same && f.hold.throws && (tap(kInTake) || act == "jettison" || verb);
    a.compare = same && f.hold.tags && (tap(kInWhole) || act == "compare");
    return a;
}
// The MAP page's hand: on the map itself (the pad's cursor and the mouse are the game's there), in the left list or in the layers. D-pad left
// goes into the list and D-pad right into the layers, B and the stick (h2_dockinput.cpp) back onto the map; on the keys up and down go
// straight into the list. In the list the sides change its tab, Y the order of the known bases, A presses the row in hand, X sets a waypoint there or takes it away; a row walked to is
// shown on the map. The wheel over a list scrolls it, the hand stays; a click on a row shows it, a second one is that row's press
struct MapHand
{
    MendHand m; // (its row: the left list's tab's that stands)
    int tab = kMapBases, sort = kMapByName, side = kMapCanvas, layer = 0;
    int row[kMapTabs] = {};
    float top = -1; // (the list's top row where the wheel moved it; under 0 it follows the hand)
    Clicks clicks;
    // (the legend, a window beside the map's layers, the map stays in sight: 1 asked for, -1 closed, 0 as the layer has it - the political one,
    // `colours`, brings its own)
    int legend = 0;
    bool colours = false;
    bool info = false;
    int text = 0;
};
// THE LEGEND'S ONE ANSWER, its box's tick and its window alike; a press says the other. What closed it goes with the layer it was closed on, so
// the political layer brings its legend each time it is taken
inline bool LegendStands(const MapHand& h) { return h.legend > 0 || (h.colours && h.legend == 0); }
inline void LegendPress(MapHand& h) { h.legend = LegendStands(h) ? -1 : 1; }
inline void LegendLayer(MapHand& h, bool colours)
{
    if (colours != h.colours)
        h.colours = colours, h.legend = std::max(0, h.legend);
}
inline int LayerStep(const std::vector<h2::WinRow>& rows, int at, int dir)
{
    const int n = static_cast<int>(rows.size());
    for (int i = at + dir; i >= 0 && i < n; i += dir)
        if (!rows[static_cast<size_t>(i)].head && !(rows[static_cast<size_t>(i)].marks & h2::kMarkLocked))
            return i;
    return at >= 0 && at < n && !rows[static_cast<size_t>(at)].head ? at : dir > 0 || !n ? at : LayerStep(rows, -1, 1);
}
inline MendAsk MapStep(MapHand& h, const Facts& f, const std::vector<h2::Window>& windows, Ins in, float dt)
{
    const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(windows.size()) ? &windows[static_cast<size_t>(in.at.window)] : nullptr;
    const MapPage& p = f.map;
    const bool list = on && on->id == "map", layers = on && on->id == "layers";
    std::string act = in.click ? ActAt(on, in.at) : std::string();
    in.pressed |= act == "walk" || act == "list" ? Bit(kInDown) : act == "layers" || act == "tab" ? Bit(kInTheirs) : act == "sort" ? Bit(kInGo) : act == "mark" ? Bit(kInTake) : act == "go" || act == "tick" ? Bit(kInTrade) : 0u;
    const uint32_t pressed = in.pressed | (in.held & ~h.m.was);
    auto tap = [&](Input i) { return (pressed & Bit(i)) != 0; };
    auto down = [&](Input i) { return (in.held & Bit(i)) != 0; };
    MendAsk a;
    h.m.clock += dt, h.m.was = in.held;
    if (in.click && on && in.at.part == h2::kPartTab)
        a.room.ask = kAskRoom, a.room.index = in.at.index;
    if (act == "window")
        in.pressed |= Bit(kInFilter);
    if (const int to = BarStepTo(f, tap(kInFilter) || act == "window", tap(kInFilterBack)); to >= 0)
        a.room.ask = kAskRoom, a.room.index = to;
    auto go = [&](int tab) {
        if (tab < 0 || tab >= kMapTabs || tab == h.tab || !p.stands[tab])
            return;
        h.row[h.tab] = h.m.row, h.tab = tab, h.m.row = h.row[tab], h.top = -1;
    };
    if (!p.stands[h.tab])
        go(p.stands[kMapPlaces] ? kMapPlaces : p.stands[kMapBases] ? kMapBases : kMapRoute);
    const bool same = h.tab == p.tab; // (the rows in the facts are this tab's)
    const int n = same ? static_cast<int>(p.rows.size()) : 0;
    h.m.row = RowIn(h.m.row, same ? n : h.m.row + 1);
    if (h.info)
    {
        h.text = TextStep(h.text, h.m.read, in, on, "info", 0, pressed, dt);
        h.info = p.picked && !tap(kInClose) && act != "close";
        if (!h.info)
            h.text = 0;
        return a;
    }
    // the mouse: a click on a row or a tab, a layer, what the selection offers
    if (in.click && list && in.at.part == h2::kPartFilter && in.at.index >= 0 && in.at.at < static_cast<int>(on->lists.size()) && in.at.index < static_cast<int>(on->lists[0].tabs.size()))
        go(std::stoi(on->lists[0].tabs[static_cast<size_t>(in.at.index)].id));
    else if (in.click && list && same && in.at.part == h2::kPartRow && in.at.index < n)
        h.m.row = in.at.index, h.side = kMapList, (h.tab == kMapBases || SecondClick(h.clicks, h.tab, h.m.row, h.m.clock) ? a.go : a.look) = h.m.row; // (a place is shown first: its press plots a route)
    else if (in.click && list && in.at.part == h2::kPartHead)
        h.sort = in.at.index == 3 ? kMapBySystem : in.at.index == 0 ? kMapByName : kMapByFaction, h.top = -1;
    else if (in.click && layers && in.at.part == h2::kPartRow)
        a.layer = h2::SlimHitOf(in.at.index).row;
    else if (in.click && on && (on->id == "picked" || list) && !act.empty())
        a.act = act;
    else if (act == "close")
        a.close = true;
    if (in.wheel && list && (in.at.part == h2::kPartRow || in.at.part == h2::kPartList || in.at.part == h2::kPartHead) && n)
        h.top = std::min(std::max(0.0f, (h.top < 0 ? 0.0f : h.top) + static_cast<float>(in.wheel * 2)), static_cast<float>(n - 1));
    // the pad and the keys
    const int by = WalkBy(h.m.walk, tap(kInDown), tap(kInUp), down(kInDown), down(kInUp), dt);
    if (h.side == kMapCanvas)
    {
        if (tap(kInYours) || ((tap(kInDown) || tap(kInUp)) && !in.click) || act == "list" || act == "walk")
        {
            h.side = kMapList, h.top = -1;
            if (n && h.tab != kMapBases)
                a.look = h.m.row;
        }
        else if (tap(kInTheirs))
        {
            h.side = kMapLayers;
            h.layer = LayerStep(p.layers, h.layer - 1, 1);
        }
        return a;
    }
    if (tap(kInClose))
        return h.side = kMapCanvas, a;
    if (h.side == kMapLayers)
    {
        if (tap(kInYours))
            h.side = kMapCanvas;
        else if (by)
            h.layer = LayerStep(p.layers, h.layer, by > 0 ? 1 : -1);
        else if (tap(kInTrade) && act.empty())
            a.layer = h.layer;
        return a;
    }
    if (const int step = (tap(kInTheirs) ? 1 : 0) - (tap(kInYours) ? 1 : 0))
    {
        int tab = h.tab;
        do
            tab = (tab + step + kMapTabs) % kMapTabs;
        while (!p.stands[tab]);
        return go(tab), a;
    }
    if (by && n)
    {
        h.m.row = RowIn(h.m.row + by, n), h.top = -1;
        a.look = h.m.row;
    }
    if (h.tab == kMapBases && tap(kInGo)) // (Y sorts: the page's step where none other is, OW 2439)
        h.sort = (h.sort + 1) % kMapSorts, h.m.row = 0, h.top = -1;
    else if (n && tap(kInTrade))
        a.go = h.m.row;
    else if (n && p.mark && tap(kInTake))
        a.mark = h.m.row;
    return a;
}
// The LOG page's hand: the entries walked (the row in hand), its tabs (a click, or the D-pad's sides: the window's two buttons),
// the entry's words scrolled, SHOW ON MAP on the live objective's entry (Y, or a click on its plate), CLOSE, the rooms' shoulders as every
// docked page's. `tab` toggled in place (1 MISSION, 0 LOG); the text's first line in `text`
struct LogHand
{
    MendHand m;
    pageinput::RepeatState read;
    int text = 0;
    float deathAge = 0; // (s since the death's log stood: its buttons take no press before kDeathGraceS)
};
// a death's buttons are one press each, out of the game: none is taken in the first moment the page stands, so a press meant for the
// flight (fire, a turn) cannot leave to the main menu or load
constexpr float kDeathGraceS = 0.75f;
// The force mode's button pressed this frame, by its key or a click on its plate (kDeathActs' button), -1 none: the LOG page's, and its
// fault line's, which keeps them (h2_dockdoor.cpp FaultFrame). `pressed`: the inputs that went down
inline int DeathPressed(LogHand& h, const Facts& f, const std::vector<h2::Window>& windows, const Ins& in, uint32_t pressed, float dt)
{
    h.deathAge = f.logDeath ? h.deathAge + dt : 0.0f;
    if (!f.logDeath || h.deathAge < kDeathGraceS)
        return -1;
    const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(windows.size()) ? &windows[static_cast<size_t>(in.at.window)] : nullptr;
    const std::string clicked = in.click ? ActAt(on, in.at) : std::string();
    for (const DeathAct& d : kDeathActs)
        if (d.server == f.server && (clicked == d.id || (pressed & Bit(d.in))))
            return d.button;
    return -1;
}
inline MendAsk LogStep(LogHand& h, int& tab, const Facts& f, const std::vector<h2::Window>& windows, Ins in, float dt)
{
    const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(windows.size()) ? &windows[static_cast<size_t>(in.at.window)] : nullptr;
    const int row = h.m.row;
    if (in.click && on && on->id == "log" && in.at.part == h2::kPartFilter && (in.at.index == 0 || in.at.index == 1))
    {
        const int to = in.at.index == 0 ? 1 : 0; // (the list's tabs: MISSION first, LOG second)
        if (to != tab)
            tab = to, h.m.row = 0, h.text = 0;
    }
    if (in.click && on && on->id == "prompts" && in.at.part == h2::kPartAct && in.at.index >= 0 && in.at.index < static_cast<int>(on->acts.size()) &&
        on->acts[static_cast<size_t>(in.at.index)].id == "tab")
        in.pressed |= Bit(kInTheirs);
    const bool flip = ((in.pressed | (in.held & ~h.m.was)) & (Bit(kInTheirs) | Bit(kInYours))) != 0;
    const bool map = f.goalMap && GoalHere(f) && (((in.pressed | (in.held & ~h.m.was)) & Bit(kInGo)) != 0 || (in.click && on && on->id == "log" && in.at.part == h2::kPartVerb));
    // (the force mode: its buttons by their keys or a click on their plate; no CLOSE and no room - the window has neither)
    const int death = DeathPressed(h, f, windows, in, in.pressed | (in.held & ~h.m.was), dt);
    if (f.logDeath)
    {
        in.pressed &= ~(Bit(kInClose) | Bit(kInFilter) | Bit(kInFilterBack)), in.held &= ~(Bit(kInClose) | Bit(kInFilter) | Bit(kInFilterBack));
        if (in.at.part == h2::kPartTab)
            in.click = false;
    }
    // (the walk, the rows' clicks, CLOSE and the rooms: STATUS's own step, over the entries)
    MendAsk a = StatusStep(h.m, f, windows, in, dt, "log", static_cast<int>(f.log.size()));
    a.death = death, a.map = map;
    if (flip)
        tab = tab == 1 ? 0 : 1, h.m.row = 0, h.text = 0;
    if (h.m.row != row)
        h.text = 0;
    h.text = TextStep(h.text, h.read, in, on, "log", 0, in.pressed, dt);
    return a;
}
// The JOB BOARD's and the NEWS's hand (one, the page's mode in `f.page`): the rows walked (the selection: the page reveals the
// row in hand as the window does at each selection), the card's words scrolled, ACCEPT (the board's A, or a click on its plate: the question
// box asks before anything is sent, h2_dockboards.cpp AskJob), the other of the two where the room has both (the shoulders, a click on its tab: they lie side by
// side, OW 2251-2256), CLOSE and the rooms, as STATUS's step over the notices
inline MendAsk NoticeStep(LogHand& h, const Facts& f, const std::vector<h2::Window>& windows, Ins in, float dt)
{
    const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(windows.size()) ? &windows[static_cast<size_t>(in.at.window)] : nullptr;
    const int row = h.m.row;
    const bool onAccept = on && on->id == "notices" && in.at.part == h2::kPartVerb; // (the card's ACCEPT plate)
    const uint32_t pressed = in.pressed | (in.held & ~h.m.was);
    const std::string act = in.click ? ActAt(on, in.at) : std::string();
    const bool clickedImage = act == "image";
    const bool tab = in.click && on && on->id == "notices" && in.at.part == h2::kPartFilter && in.at.index >= 0 && in.at.index < static_cast<int>(f.filters.size()) &&
                     !f.filters[static_cast<size_t>(in.at.index)].on;
    MendAsk a = StatusStep(h.m, f, windows, in, dt, "notices", static_cast<int>(f.notices.size()));
    a.beside = f.filters.size() > 1 && !f.sending && (tab || act == "beside" || (pressed & (Bit(kInFilter) | Bit(kInFilterBack))) != 0);
    // (nothing while the last one is sent; a refused offer may be asked again)
    a.accept = f.page == kJobBoard && !f.notices.empty() && !f.sending && !a.beside && !a.close && h.m.row == row && ((pressed & Bit(kInTrade)) != 0 || (in.click && onAccept));
    if (h.m.row != row)
        h.text = 0;
    // (the story's picture, whole and back: its own press from wherever the words stand - the right stick's click, I; the stick, Page Up
    // and the wheel up past the words' first line open it too)
    else if (f.picOpens && (clickedImage || (pressed & Bit(kInWhole))))
        h.text = h.text < 0 ? 0 : -1;
    h.text = TextStep(h.text, h.read, in, on, "notices", 0, in.pressed, dt, true, f.picOpens ? -1 : 0);
    return a;
}
// The facts read again: the hand back on a row that is there (a list that has none: the other side). `was`: the thing it
// was on, whose row may have moved (a thing sold stands in the dealer's list too, a thing mounted stands at its hardpoint)
inline void Settle(Hand& h, const Facts& f, const std::string& was)
{
    const std::vector<Good>& l = f.goods[h.side];
    for (size_t i = 0; i < l.size() && h.landed != -2; ++i)
        if (h.landed >= 0 ? l[i].pick == h.landed : !was.empty() && l[i].id == was)
            h.row[h.side] = static_cast<int>(i);
    h.landed = -1;
    if (h.place.on && !dockdetail::ItemOf(f, h.place.key)) // (what a place was being chosen for is gone)
        h.place = {};
    for (int s = 0; s < 2; ++s)
        h.row[s] = std::max(0, std::min(h.row[s], static_cast<int>(f.goods[s].size()) - 1));
    if (f.goods[h.side].empty() && !f.goods[1 - h.side].empty())
        Go(h, 1 - h.side, h.row[1 - h.side]);
}
} // namespace h2dock
