// HUD 2's docked pages (plan_050 unit 13) from plain facts, described with h2\h2_window.h's pieces: which page is described by what
// (DescribePage), a page's fault line, the rules every page's prompts and clicks follow. The facts come from the game (h2_dockstate.h) or a
// test (h2_dockfacts.h). A fact not read is said as "?"; nothing here guesses one. How large it all is: the windows' look
// (h2\h2_winlook.h). The dealers' two pages: h2_dockfill_dealer.h; the bar, REPAIR, the JOB BOARD and the NEWS: h2_dockfill_base.h;
// STATUS and LOG: h2_dockfill_nn.h; INFO: h2_dockfill_info.h; INVENTORY: h2_dockfill_inv.h; the ship dealer: h2_dockfill_ships.h; GROUP: h2_dockfill_group.h; CHAT: h2_dockfill_chat.h; what they share: h2_dockfill_shared.h.
//
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "h2_dockfill_base.h"
#include "h2_dockfill_chat.h"
#include "h2_dockfill_dealer.h"
#include "h2_dockfill_group.h"
#include "h2_dockfill_info.h"
#include "h2_dockfill_inv.h"
#include "h2_dockfill_map.h"
#include "h2_dockfill_nn.h"
#include "h2_dockfill_ships.h"

namespace h2dock
{
// The kit's one line for a page that met a fault (every page's, OW 2148: it stands and says so, never the game's window in its
// place): what failed in plain words, a word that says it stopped (no cue on colour alone), CLOSE
inline void DescribeFault(const Facts& f, std::vector<h2::Window>& out)
{
    const Words& w = *f.words;
    h2::Window page;
    page.id = "fault", page.frame = h2::kFramePanes, page.dim = true, page.ax = page.ay = 0.5f;
    h2::WinCard card;
    card.name = {w[kWFault], h2::kToneBad};
    card.paras = {h2::WinPara{h2::WinText{w[f.logDeath ? kWFaultDeath : static_cast<Word>(f.fault)], h2::kToneWord}}};
    page.cards = {card};
    if (f.logDeath) // (a death's log that stopped keeps the only ways out of the death: they need nothing the fault was in)
        DeathActs(f, page);
    else
        page.acts.push_back({"close", w[kWClose], f.keys[kInClose], false}); // (its CLOSE a plate under the line: h2_dockdoor.cpp FaultFrame)
    PanesFrom(kFaultPanes, sizeof kFaultPanes / sizeof kFaultPanes[0], page);
    out.push_back(page);
}
// Whether a click on this piece of the page as described does something now, one rule of every page: what the pad's cursor is pulled to
// (h2_dock.cpp Spots) and where SELECT is said. The row in hand of a page whose click only takes a row in hand, the tab or the filter that
// stands, the room the player is in, a prompt with no press of its own, a piece under a pop-up: nothing
inline bool ClickDoes(const Facts& f, const std::vector<h2::Window>& windows, const h2::WinHit& at)
{
    if (!at.part || at.window < 0 || at.window >= static_cast<int>(windows.size()))
        return false;
    for (size_t i = static_cast<size_t>(at.window) + 1; i < windows.size(); ++i)
        if (windows[i].top)
            return false;
    const h2::Window& w = windows[static_cast<size_t>(at.window)];
    const auto in = [](int i, size_t n) { return i >= 0 && static_cast<size_t>(i) < n; };
    switch (at.part)
    {
    case h2::kPartHead:
        return f.page == kMap || (OfLists(f.page) && f.page != kInfo); // (a column's head: the order by it)
    case h2::kPartRow:
        if (f.page == kMap) // (a row of its lists always does something: the map goes there, a layer comes on)
            return true;
        return !(in(at.at, w.lists.size()) && w.lists[static_cast<size_t>(at.at)].id == dockdetail::kPriceListId) && // (a base's price: read, never pressed)
               !((StepsWindows(f.page) || f.page == kJobBoard || f.page == kNewsPage || f.page == kShips) && at.index == f.row && (!OfLists(f.page) || at.at == f.info.hand));
    case h2::kPartFilter:
        return !f.sending && in(at.at, w.lists.size()) && in(at.index, w.lists[static_cast<size_t>(at.at)].tabs.size()) && !w.lists[static_cast<size_t>(at.at)].tabs[static_cast<size_t>(at.index)].on;
    case h2::kPartTab:
        return in(at.index, w.tabs.size()) && !(w.tabs[static_cast<size_t>(at.index)].on && w.tabs[static_cast<size_t>(at.index)].group == 0);
    case h2::kPartAct:
        return in(at.index, w.acts.size()) && w.acts[static_cast<size_t>(at.index)].id != "cursor" && w.acts[static_cast<size_t>(at.index)].id != "scroll" &&
               w.acts[static_cast<size_t>(at.index)].id != "turn" && w.acts[static_cast<size_t>(at.index)].id != "zoom" && w.acts[static_cast<size_t>(at.index)].id != "select";
    case h2::kPartVerb:
        return !f.sending; // (an ACCEPT waiting for its answer)
    case h2::kPartAmount:
    case h2::kPartCart:
    case h2::kPartPic:
        return true;
    default:
        return false;
    }
}
// A stick's press says CLICK, one rule of every page's prompts and plates: the same glyph beside SCROLL is its tilt (the map's "CLICK FIND ME")
inline void ClickActs(const Facts& f, std::vector<h2::Window>& out)
{
    const h2::Binding& stick = f.keys[kInWhole];
    if (!f.words || !stick.glyph.Has())
        return;
    for (h2::Window& q : out)
        for (h2::WinAct& k : q.acts)
            if (k.key.glyph.Has() && k.key.glyph.v == stick.glyph.v)
                k.word = (*f.words)[kWClick] + L" " + k.word;
}
// The prompts while the pad's cursor may be had, one rule of every page: the stick that moves it (it gives way where the prompts have no
// room: WinAct::spare); and while it is shown A is its click, so what A did to the row in hand is SELECT - said only where a click does
// something (Facts::clickDoes) - and no plate or line says A
inline void CursorActs(const Facts& f, std::vector<h2::Window>& out)
{
    if (!f.words || f.cursor == kCursorNone || f.page == kMap) // (the map's A is the map's own, said by its prompts: h2_dockfill_map.h)
        return;
    const h2::Binding& a = f.keys[kInTrade];
    auto isA = [&](const h2::Binding& b) { return a.glyph.Has() && b.glyph.Has() && b.glyph.v == a.glyph.v; };
    auto none = [](h2::Binding& b) { b.glyph.SetNone(), b.key.SetNone(); };
    for (h2::Window& q : out)
    {
        const bool lane = q.id == "prompts", shown = f.cursor == kCursorShown;
        bool said = false;
        for (h2::WinAct& k : q.acts)
            if (shown && isA(k.key))
            {
                if (lane)
                    k.id = "select", k.word = (*f.words)[kWTick], k.hold = false, said = true;
                else
                    none(k.key);
            }
        if (lane && said && !f.clickDoes)
            q.acts.erase(std::remove_if(q.acts.begin(), q.acts.end(), [](const h2::WinAct& k) { return k.id == "select"; }), q.acts.end());
        if (shown)
        {
            for (h2::WinCard& k : q.cards)
                if (isA(k.verbKey))
                    none(k.verbKey);
            for (h2::WinList& l : q.lists)
                if (isA(l.cartAct.key))
                    none(l.cartAct.key);
        }
        if (!lane)
            continue;
        if (shown && !said && f.clickDoes) // (before the page's CLOSE, the last)
            q.acts.insert(q.acts.empty() ? q.acts.end() : q.acts.end() - 1, {"select", (*f.words)[kWTick], a, false});
        q.acts.insert(q.acts.begin(), {"cursor", (*f.words)[kWCursor], f.cursorKey, false, true});
    }
}
inline void DescribePage(const Facts& f, std::vector<h2::Window>& out)
{
    using namespace dockdetail;
    out.clear();
    if (f.fault && f.words)
        return DescribeFault(f, out);
    // (one row a page, in Page's order: the pages with no dealer describe themselves; the dealers' two share the rest below)
    using DescribeFn = void (*)(const Facts&, std::vector<h2::Window>&);
    static constexpr DescribeFn kDescribe[] = {nullptr, nullptr, nullptr, DescribeBar, DescribeRepair, DescribeStatus, DescribeLog, DescribeNotices, DescribeNotices, DescribeShips, DescribeInfo, DescribeInventory, DescribeMap,
                                               DescribeGroup, DescribeChat};
    static_assert(sizeof kDescribe / sizeof kDescribe[0] == kPages, "h2dock::Describe: one row a page");
    if (f.words && f.page > kNoPage && f.page < kPages && kDescribe[f.page])
        return kDescribe[f.page](f, out);
    if ((f.page != kMarket && f.page != kEquipment) || !f.words)
        return;
    const Words& w = *f.words;
    const bool market = f.page == kMarket;
    h2::Window page;
    page.id = "page", page.shows = f.page == kMarket ? "trader" : "equipment", page.frame = h2::kFramePanes, page.dim = true, page.ay = 0, page.under = "place";
    page.lists = {f.choose.on ? PlaceList(f) : ListOf(f, kYours), ListOf(f, kTheirs)}, page.cards = {f.card};
    if (PricesUp(f) && !f.choose.on) // (over the side the hand is not on)
        page.lists[f.side == kTheirs ? 0 : 1] = PriceList(f);
    page.cards[0].verbKey = f.keys[f.verb == kVerbRemove || f.verb == kVerbSell ? kInTake : kInTrade]; // (A adds, moves, confirms; X sells, removes)
    PanesOf(f, f.page, page);
    out.push_back(page);
    PlaceAndTabs(f, out);
    h2::Window lane;
    lane.id = "prompts", lane.frame = h2::kFrameNone, lane.ax = kLaneAx, lane.ay = kLaneAy;
    auto act = [&](const char* id, const std::wstring& word, Input in) { lane.acts.push_back({id, word, f.keys[in], false}); };
    if (f.choose.on)
    {
        act("walk", w[kWNavigate], kInDown);
        TurnAct(f, lane);
        if (f.verb == kVerbConfirm)
            act("confirm", w[kWConfirm], kInTrade);
        act("close", w[kWClose], kInClose);
        return out.push_back(lane);
    }
    if (f.side == kTheirs && !f.goods[kYours].empty()) // (a row to go to on the other side)
        act("side", w[market ? kWYourHold : kWYourShip], kInYours);
    if (f.side == kYours && !f.goods[kTheirs].empty())
        act("side", w[kWDealer], kInTheirs);
    if (!f.filters.empty())
        lane.acts.push_back(ShouldersAct(f, "filter", w[kWFilter]));
    if (f.most > 1) // (held: on to the most)
        act("amount", w[kWAmount], kInMore);
    if (const Word a = AWord(f); a != kWords) // (a tap, no hold: the pop-up is the safety, his words of 11 Dec)
        act("pick", w[a], kInTrade);
    if (const Word x = XWord(f); x != kWords)
        act("take", w[x], kInTake);
    if (const std::wstring go = GoWords(f); !go.empty())
        act("go", go, kInGo);
    if (f.priced && InHand(f))
        act("prices", w[f.prices ? kWClosePrices : kWBestPrices], kInWhole);
    if (OnShip(f)) // (the folded card opens and folds by this; a click on it does the same)
    {
        if (!f.whole)
            TurnAct(f, lane);
        act("details", w[f.whole ? kWCloseDetails : kWDetails], kInWhole);
    }
    ScrollAct(f, lane, PricesMore(f));
    ViewAct(f, lane);
    act("close", w[kWClose], kInClose);
    out.push_back(lane);
    if (f.pop != kPopNone && f.plan.fits && !f.plan.lines.empty())
        out.push_back(PopOf(f));
}
inline void Describe(const Facts& f, std::vector<h2::Window>& out) { DescribePage(f, out), ClickActs(f, out), CursorActs(f, out), SignedActs(f, out); }
} // namespace h2dock
