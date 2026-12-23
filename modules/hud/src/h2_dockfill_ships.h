// The ship dealer's page described from the facts (h2_dockfill.h): the ships on sale and the deal under them | the game's 3D ship in a free
// pane, the chosen one's words under it | its numbers against the player's ship. Everything the page before said
// (pages\dealers\shiptrade_view.cpp) is said here; the final stage behind its BUY is the game's and stays that page's family.
//
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "h2_dockfill_shared.h"

namespace h2dock
{
inline void DescribeShips(const Facts& f, std::vector<h2::Window>& out)
{
    using namespace dockdetail;
    const Words& w = *f.words;
    const ShipSale& s = f.sale;
    const ShipOffer* const in = f.row >= 0 && f.row < static_cast<int>(s.offers.size()) ? &s.offers[static_cast<size_t>(f.row)] : nullptr;
    h2::Window page;
    page.id = "ships", page.frame = h2::kFramePanes, page.dim = true, page.ay = 0, page.under = "place";

    h2::WinList l;
    l.id = "offers", l.title.s = w[kWShips], l.note = {std::to_wstring(s.offers.size()), h2::kToneQuiet};
    l.empty = s.read ? w[kWNoSale] : std::wstring(), l.focus = in ? f.row : -1;
    for (const ShipOffer& o : s.offers)
    {
        h2::WinRow r;
        r.id = "ship" + std::to_string(l.rows.size()), r.name.s = o.name, r.pic = o.pic; // (its place in the game's window)
        // (its class before why it may not be had, on every row or on none: WinRow::lead)
        r.lead = o.kind, r.sub = {o.no, o.no.empty() ? h2::kToneQuiet : h2::kToneFair};
        r.cells = h2::WordCells(Cash(o.price)), r.marks = o.no.empty() ? 0 : h2::kMarkLocked;
        l.pics = l.pics || o.pic != 0, l.rows.push_back(r);
    }
    page.lists = {l};

    // the chosen one's words, under it
    h2::WinCard words;
    if (in)
        words.name = {in->name, h2::kToneWord}, words.kind = {in->kind, h2::kToneQuiet}, words.paras = s.words;
    else if (!s.offers.empty())
        words.name = {w[kWChooseShip], h2::kToneQuiet};
    words.first = std::max(0, f.textFirst);

    // what it comes to, as the game charges it: the new ship's price less the player's hull; his equipment goes over to it, or is sold in the
    // next step, which the game counts as money he could pay with: so a sum short of it is no refusal
    h2::WinCard deal;
    deal.name = {w[kWPurchase], h2::kToneWord};
    auto line = [&](Word label, const std::wstring& value, int tone) {
        h2::WinStat t;
        t.label = w[label], t.value = {value, tone}, deal.stats.push_back(t);
    };
    const finalrules::Quote q = finalrules::QuoteOf(in ? in->price : 0, s.credits, s.budget, s.hull);
    const auto sum = [&](long long v) { return q.known ? hud2notice::Money(v) : std::wstring(L"?"); };
    if (in)
        line(kWPrice, hud2notice::Money(in->price), h2::kToneMoney);
    line(kWTradeIn, sum(-q.hull), h2::kToneMoney); // (what it takes off the price)
    if (in)
    {
        deal.kind = {in->name, h2::kToneQuiet};
        line(kWTotal, sum(q.net), h2::kToneMoney);
        line(kWBalance, sum(q.after), q.after >= 0 ? h2::kToneWord : q.reach ? h2::kToneFair : h2::kToneBad);
        line(kWEquipmentValue, sum(q.equipment), h2::kToneQuiet);
        deal.said = {!s.need.empty() ? s.need : in->no, h2::kToneBad};
        if (s.may)
            deal.verb = {w[kWBuy], h2::kToneWord}, deal.verbKey = f.keys[kInTrade];
    }

    // (against whose numbers: his ship's own name in the heading; a name too long for it, a mod's, stands under COMPARE)
    constexpr size_t kOwnMost = 14;
    const bool named = !s.own.empty() && s.own.size() <= kOwnMost;
    h2::WinCard against;
    against.name = {named ? w[kWVersusShip] + L" " + str::Upper(s.own) : w[kWCompare], h2::kToneWord};
    if (!named)
        against.kind = {s.own, h2::kToneQuiet};
    if (in)
        against.stats = s.against;
    page.cards = {words, deal, against};
    PanesOf(f, kShips, page);
    out.push_back(page);
    PlaceAndTabs(f, out);

    h2::Window lane;
    lane.id = "prompts", lane.frame = h2::kFrameNone, lane.ax = kLaneAx, lane.ay = kLaneAy;
    if (s.offers.size() > 1)
        lane.acts.push_back({"walk", w[kWNavigate], f.keys[kInDown], false});
    if (in && s.may)
        lane.acts.push_back({"buy", w[kWBuy], f.keys[kInTrade], false});
    if (in)
    {
        lane.acts.push_back({"turn", w[kWRotate], PadOr(f, kInTextDown, w[kWLeftMouse]), false, true});
        if (s.zooms)
            lane.acts.push_back({"zoom", w[kWZoom], f.keys[kInMore], false, true});
        if (f.textMore) // (the right stick is the ship's here: the words go on by the D-pad's side; on keys by the wheel, as on every page)
            lane.acts.push_back({"scroll", w[kWScroll], PadOr(f, kInTheirs, w[kWWheel]), false});
    }
    ViewAct(f, lane);
    lane.acts.push_back({"close", w[kWClose], f.keys[kInClose], false});
    out.push_back(lane);
}
} // namespace h2dock
