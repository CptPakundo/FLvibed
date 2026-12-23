// The INVENTORY page described from the facts (h2_dockfill.h), in the Neural Net window's place: what the player has of one class (its
// tabs), the hardpoints in their own order with the empty ones said; the own ship itself in its pane, its name and class beside it, its
// firepower and its figures under it; the card of the one in hand with what may be done with it. Docked A mounts it or takes it off, in
// space Y lets go of it (the question box asks, and how many); COMPARE sets the hold against a mounted one; a good's BEST PRICES stand in
// the place of the figures while they are up.
//
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "h2_dockfill_dealer.h"
#include "h2_dockfill_nn.h"

namespace h2dock
{
inline h2::WinRow HoldRow(const Facts& f, const Good& g)
{
    const Words& w = *f.words;
    h2::WinRow r;
    r.id = g.id.empty() ? "hp " + g.hp : g.id, r.pic = g.pic;
    if (g.name.empty())
    {
        r.name.s = w[kWEmpty], r.sub = {g.cls, h2::kToneQuiet}, r.marks = h2::kMarkEmpty;
        return r;
    }
    r.name.s = g.name, r.sub = {!g.why.empty() ? g.why : g.figures.empty() ? g.cls : g.figures, h2::kToneQuiet};
    r.cells = h2::WordCells(g.mounted ? h2::WinText{w[kWMounted], h2::kToneGood} : h2::WinText{g.count > 1 || g.filter != 0 ? L"x" + std::to_wstring(g.count) : w[kWInHold], h2::kToneWord});
    if (g.health < 1) // (damaged: how sound it is)
        r.cells.insert(r.cells.begin(), HealthCell(g.health));
    if (std::find(f.against.begin(), f.against.end(), g.id) != f.against.end())
        r.marks |= h2::kMarkAgainst;
    return r;
}
inline void DescribeInventory(const Facts& f, std::vector<h2::Window>& out)
{
    const Words& w = *f.words;
    const HoldPage& hold = f.hold;
    const std::vector<Good>& goods = f.goods[kYours];
    h2::Window page;
    page.id = "inventory", page.frame = h2::kFramePanes, page.dim = true, page.ay = 0, page.under = "place";
    h2::WinList l;
    l.id = "items", l.pics = true, l.tabs = f.filters, l.versus = w[kWVersus], l.focus = goods.empty() ? -1 : f.row, l.scroll = f.scroll[kYours];
    int held = 0;
    for (const Good& g : goods)
        l.rows.push_back(HoldRow(f, g)), held += g.name.empty() ? 0 : 1;
    l.note = {std::to_wstring(held), h2::kToneQuiet};
    static constexpr Word kNone[] = {kWNoWeapons, kWNoAmmo, kWNoExternal, kWNoInternal, kWNoCommodities};
    for (size_t i = 0; i < f.filters.size() && i < sizeof kNone / sizeof kNone[0]; ++i)
        l.empty = f.filters[i].on ? w[kNone[i]] : l.empty;
    page.lists = {l};
    h2::WinCard item = f.card, ship;
    item.first = f.textFirst;
    if (hold.docked ? hold.mounts : hold.throws)
        item.verb = {w[!hold.docked ? kWJettison : hold.off ? kWUnmount : kWMount], h2::kToneWord}, item.verbKey = f.keys[hold.docked ? kInTrade : kInTake];
    ship.name = {hold.ship, h2::kToneWord}, ship.kind = {hold.kind, h2::kToneQuiet}, ship.stats = hold.figures;
    page.cards = {item, ship};
    PanesFrom(kHoldPanes, sizeof kHoldPanes / sizeof kHoldPanes[0], page);
    if (dockdetail::PricesUp(f))
    {
        page.lists.push_back(dockdetail::PriceList(f));
        for (h2::WinPane& q : page.panes)
            q.over = q.by == h2::kByFacts ? 1 : -1;
    }
    out.push_back(page);
    NNPlace(f, out, TitleOf(w, kInventory, f.room));
    h2::Window lane;
    lane.id = "prompts", lane.frame = h2::kFrameNone, lane.ax = kLaneAx, lane.ay = kLaneAy;
    auto act = [&](const char* id, const std::wstring& word, Input in) { lane.acts.push_back({id, word, f.keys[in], false}); };
    if (f.filters.size() > 1)
        act("tab", w[kWTab], kInTheirs);
    if (goods.size() > 1)
        act("walk", w[kWNavigate], kInDown);
    if (hold.mounts)
        act("mount", w[hold.off ? kWUnmount : kWMount], kInTrade);
    if (hold.throws) // (X: it takes away, as SELL and REMOVE do; the one standard, OW 2439)
        act("jettison", w[kWJettison], kInTake);
    if (f.priced) // (the right stick's click: the closer look, as at the trader; never beside COMPARE: prices are a good's, COMPARE a mounted item's, h2_dockread.cpp:565-585)
        act("prices", w[f.prices ? kWClosePrices : kWBestPrices], kInWhole);
    if (hold.tags)
        act("compare", w[hold.tagged ? kWStopCompare : kWCompare], kInWhole);
    ScrollAct(f, lane, dockdetail::PricesMore(f));
    WindowAct(f, lane);
    act("close", w[kWClose], kInClose);
    out.push_back(lane);
}
} // namespace h2dock
