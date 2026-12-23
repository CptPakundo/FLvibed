// The dealers' two pages from the facts (h2_dockfill.h): the commodity market and the equipment dealer, side by side as the maintainer
// chose on 9 Dec 2026 (docs\OWNER_WORDS.md 23:16): your side left, the item in the middle, the dealer right, over the room dimmed.
// Their rows, the places a thing may go, the pop-up, the row in hand's card, what A and X do for it.
//
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "h2_dockfill_shared.h"

namespace h2dock
{
namespace dockdetail
{
// a row: its name (how many of it), under it what decides whether to take it - why it may not be had, else the price's
// verdict (the market) or its class (the equipment dealer; yours not mounted: in the hold) - and its price
inline h2::WinRow RowOf(const Words& w, const Good& g, bool market, bool yours)
{
    h2::WinRow r;
    r.id = g.id, r.pic = g.pic;
    r.name.s = g.name.empty() ? w[kWEmpty] : g.count > 1 ? g.name + L" x" + std::to_wstring(g.count) : g.name;
    r.marks = (g.name.empty() ? h2::kMarkEmpty : 0) | (g.why.empty() ? 0 : h2::kMarkLocked);
    const bool inHold = yours && !market && !g.mounted && !g.name.empty();
    r.sub = !g.why.empty() ? WinText{g.why, h2::kToneFair} : market ? g.verdict : WinText{g.cls + (inHold && !g.cls.empty() ? L", " : L"") + (inHold ? w[kWInHold] : L""), h2::kToneQuiet};
    r.cells = h2::WordCells(Cash(g.price));
    if (yours && !g.name.empty() && g.health < 1) // (damaged: how sound it is, before what it brings so)
        r.cells.insert(r.cells.begin(), HealthCell(g.health));
    return r;
}

// ---- the basket on the page (h2_dockbasket.h: the one rule, Weigh, for the rows, the card, the prompt and the pop-up)
// a row's key in the basket, "" none (an empty hardpoint)
inline std::string KeyOfRow(int side, const Good& g) { return !g.key.empty() ? g.key : g.id.empty() ? std::string() : KeyOf(side, g.id); }
inline const Item* ItemOf(const Facts& f, const std::string& key) { return key.empty() ? nullptr : basketdetail::Find(f.items, key); }
// a pick's row as its list says it, whatever the filter shows
inline const Good* Named(const Facts& f, const std::string& key)
{
    for (size_t i = 0; i < f.items.size() && i < f.named.size(); ++i)
        if (f.items[i].id == key)
            return &f.named[i];
    return nullptr;
}
// its count said beside it: more than one, or a thing that stacks
inline bool Many(const Item& i, int n) { return n > 1 || (!OnHardpoint(i) && i.most > 1); }
// a hardpoint's name: by where it stands on the ship; not read: its number among the ship's
inline std::wstring PlaceName(const Facts& f, const std::string& hp)
{
    for (const auto& n : f.names)
        if (mountrules::NameCompare(n.first, hp) == 0)
            return n.second;
    for (size_t i = 0; i < f.ship.hps.size(); ++i)
        if (mountrules::NameCompare(f.ship.hps[i].name, hp) == 0)
            return (*f.words)[kWHardpoint] + L" " + std::to_wstring(i + 1);
    return (*f.words)[kWHardpoint];
}
// a thing's name as a label says it
inline std::wstring NameOf(const Facts& f, const std::string& key)
{
    const Good* g = Named(f, key);
    return g ? str::Upper(g->name) : L"?";
}
// where a pick goes: "MOUNTS ON LEFT WING", "TO HOLD"
inline std::wstring GoesTo(const Facts& f, const std::string& hp) { return hp.empty() ? (*f.words)[kWToHold] : (*f.words)[kWMountsOn] + L" " + PlaceName(f, hp); }
// a line's verdict in words, counted after the basket (the row's, the card's)
inline std::wstring WhyOf(const Facts& f, const Line& l)
{
    const Words& w = *f.words;
    switch (l.fit)
    {
    case kNeedsMoney:
        return w[kWNeeds] + L" " + hud2notice::Money(l.need) + L" " + w[kWMore];
    case kNoHoldRoom:
        return l.about.empty() ? w[kWNoRoom] : w[kWNoRoomFor] + L" " + NameOf(f, l.about);
    case kNoHardpoint:
        if (const Item* i = basketdetail::Find(f.items, l.id); i && TakesIt(f.ship, *i).empty())
            return w[kWNoHardpoint]; // (the ship has none for it, free or not)
        return w[kWNoPlace];
    case kTooMany:
        return w[kWNoMore];
    case kBothWays:
        return w[l.side == kYours ? kWInBasketBuy : kWInBasketSell];
    case kRefused:
        if (const Good* g = Named(f, l.id); g && !g->why.empty())
            return g->why;
        return w[kWGone];
    case kGone:
        return w[kWGone];
    case kNoPrice:
        return w[kWNoPrice];
    case kCheckout:
        return f.cartNo.words;
    default:
        return L"";
    }
}
// the line of a row's pick: the one whose place was chosen, else its key's
inline const Line* LineOf(const Facts& f, const Good& g, const std::string& key)
{
    for (const Line& l : f.plan.lines)
        if (g.pick >= 0 && l.pick == g.pick)
            return &l;
    return g.pick >= 0 ? nullptr : f.plan.Of(key);
}
// one more of it in the cart, as a press would put it there: its own verdict
inline Line More(const Facts& f, const Item& i)
{
    return i.side == kTheirs && OnHardpoint(i) ? OneMore(f.items, f.ship, f.basket, f.plan, i) : Try(f.items, f.ship, f.basket, i.id, Picked(f.basket, i.id) + FirstPick(i));
}
// a row with the cart: in it (its count or its place, its sum, a mark at its rail; red with the reason when it stopped fitting), the
// player's thing that comes down for another, a row that may not go in after the cart (dimmed, why), NEW
inline h2::WinRow BasketRow(const Facts& f, const Good& g, int side)
{
    const Words& w = *f.words;
    const bool market = f.page == kMarket, yours = side == kYours;
    h2::WinRow r = RowOf(w, g, market, yours);
    if (g.name.empty())
        return r;
    const std::string key = KeyOfRow(side, g);
    const Item* it = ItemOf(f, key);
    if (!it)
        return r;
    if (const int n = g.pick >= 0 ? 1 : Picked(f.basket, key))
    {
        const Line* l = LineOf(f, g, key);
        const bool ok = l && l->fit == kFits, placed = g.pick >= 0;
        std::wstring sub = placed ? w[kWInCart] : yours ? w[kWSelling] + (Many(*it, n) ? L" " + std::to_wstring(n) : L"") : (n > 1 ? std::to_wstring(n) + L" " : L"") + w[kWInCart];
        if (!ok)
            sub += l ? kDot + WhyOf(f, *l) : L"";
        else if (placed)
            sub += kDot + (g.hp.empty() ? w[kWYourHold] : PlaceName(f, g.hp)); // (no more: the list is narrow, the card says it in full)
        else if (!market && g.why.empty() && !r.sub.s.empty())
            sub += kDot + r.sub.s;
        // (yellow is the row in hand's alone, OW 2137: a carted row is white, its corner, rail and count chip say it, h2_list.cpp)
        r.name.tone = ok ? h2::kToneWord : h2::kToneBad;
        r.sub = {sub, ok ? h2::kToneWord : h2::kToneBad};
        const bool moved = placed && it->side == kYours; // (nothing is paid for it)
        r.cells = moved ? std::vector<h2::WinCell>{} : h2::WordCells(Signed(placed || OnHardpoint(*it) ? Money(*it, n) : ok ? l->money : Money(*it, n)));
        r.marks = (r.marks & ~h2::kMarkLocked) | h2::kMarkPicked, r.count = n;
        return r;
    }
    if (g.down)
        return r.sub = {w[kWToHold], h2::kToneFair}, r;
    if (yours && std::find(f.fresh.begin(), f.fresh.end(), g.id) != f.fresh.end())
        r.sub = {w[kWNew] + (r.sub.s.empty() ? L"" : kDot + r.sub.s), h2::kToneGood};
    if (it->price >= 0 && g.why.empty())
        if (const Line t = More(f, *it); t.fit != kFits)
            r.sub = {WhyOf(f, t), h2::kToneFair}, r.marks |= h2::kMarkLocked;
    return r;
}
// YOUR SHIP's fixed lines, with whichever list stands on its side (the ship's, the places'), so nothing there moves: its firepower over
// the list (the equipment dealer's) and at its foot the cart line (OW 2137, the AAA critique's 3: what the cart holds and its sum, CHECKOUT on its button,
// whatever the cart holds)
inline void ShipFoot(const Facts& f, h2::WinList& l)
{
    const Words& w = *f.words;
    if (f.page != kMarket) // (a plate of its own over the list whatever is mounted: no gun, none of each)
    {
        l.sumsOf = w[kWFirepower], l.sums = f.fire;
        if (l.sums.empty())
            for (const Word k : {kWHull, kWShield, kWEnergy})
                l.sums.push_back({w[k], {L"0", h2::kToneWord}, {}});
    }
    l.cart = {std::to_wstring(InCart(f.basket)) + L" " + w[kWInCart] + (f.basket.empty() ? L"" : kDot + Signed(f.plan.net).s), f.basket.empty() ? h2::kToneQuiet : h2::kToneWord};
    l.cartAct = {"go", w[kWCheckout], f.keys[kInGo], false};
}
// the places a thing may go, in the list of YOUR SHIP's place (the maintainer, 17 Dec 2026, OW 2014): each hardpoint by name with
// what choosing it does, then the hold with the room left. What may not be chosen now is greyed with the reason
inline h2::WinList PlaceList(const Facts& f)
{
    const Words& w = *f.words;
    h2::WinList l;
    l.id = "places", l.pics = true, l.title.s = w[kWChoosePlace], l.note = {NameOf(f, f.choose.key), h2::kToneFocus};
    const Good* thing = Named(f, f.choose.key);
    const auto& theirs = f.goods[kTheirs];
    const bool sold = std::any_of(theirs.begin(), theirs.end(), [&](const Good& g) { return KeyOfRow(kTheirs, g) == f.choose.key; });
    for (const Spot& s : f.spots)
    {
        h2::WinRow r;
        const bool hold = s.hp.empty();
        r.id = hold ? "hold" : s.hp, r.name.s = hold ? w[kWYourHold] : PlaceName(f, s.hp);
        const Good* on = s.here ? thing : s.holds.empty() ? nullptr : Named(f, s.holds);
        r.pic = on && !hold ? on->pic : 0;
        if (s.fit != kFits)
        {
            Line why;
            why.fit = s.fit, why.need = s.need, why.about = s.about, why.id = f.choose.key;
            // (whose room is missing, short: the card says the whole of it)
            r.sub = {s.fit == kNoHoldRoom && !s.about.empty() ? w[kWNoRoomFor] + L" " + NameOf(f, s.about) : WhyOf(f, why), h2::kToneFair}, r.marks |= h2::kMarkLocked;
        }
        else if (s.here)
            r.sub = {w[kWStaysHere], h2::kToneWord};
        else if (hold)
            r.sub = {w[kWNotMounted] + kDot + w[kWRoom] + L" " + std::to_wstring(std::max(0, mountrules::HoldLeft(f.ship.cap, f.plan.used))), h2::kToneQuiet};
        else if (s.holds.empty())
            r.sub = {w[kWFree] + (s.suggested ? kDot + w[kWSuggested] : L""), h2::kToneGood};
        else
            r.sub = {w[s.carted ? kWReplacesCarted : kWReplaces] + L" " + NameOf(f, s.holds), s.carted ? h2::kToneFair : h2::kToneQuiet};
        if (s.here && !sold) // (what is being placed glows where it stands; a dealer's thing in the dealer's list)
            r.marks |= h2::kMarkPlacing;
        for (const std::string& a : f.against)
            if (!s.holds.empty() && s.holds == KeyOf(kYours, a))
                r.marks |= h2::kMarkAgainst, l.versus = w[kWVersus];
        l.rows.push_back(r);
    }
    l.focus = f.choose.at, l.scroll = -1;
    ShipFoot(f, l); // (the ship's foot stands in place mode too: nothing moves)
    return l;
}
// BEST PRICES of the good in hand, in the place of the list the hand is not on, so the walk goes on and the list follows it (a list's place
// taken for a while, as PlaceList takes YOUR SHIP's: nothing moves): the two answers first - who pays most, where it is cheapest to buy - then
// every other base the player knows, the highest first; under them what the two bring, each and for a full hold
inline constexpr const char* kPriceListId = "prices";
inline bool PricesUp(const Facts& f) { return (f.page == kMarket || f.page == kInventory) && f.prices && f.priced; } // (INVENTORY's stand over the ship's figures: h2_dockfill_inv.h)
inline bool PricesMore(const Facts& f) { return PricesUp(f) && f.priceRows < static_cast<int>(f.quotes.size()); }
inline h2::WinList PriceList(const Facts& f)
{
    const Words& w = *f.words;
    h2::WinList l;
    l.id = kPriceListId, l.title.s = w[kWBestPrices], l.note = {str::Upper(f.card.name.s), h2::kToneFocus}, l.empty = w[f.quotesRead ? kWNoBaseKnown : kWPricesNotRead], l.focus = -1, l.scroll = f.priceTop;
    const screens::Picks best = screens::Pick(f.quotes);
    auto row = [&](int i) {
        const screens::Quote& q = f.quotes[static_cast<size_t>(i)];
        h2::WinRow r;
        r.id = std::to_string(i), r.name.s = q.base;
        const bool here = q.base == f.quoteHere.first && q.system == f.quoteHere.second;
        const std::wstring what = i == best.sell ? w[kWPaysMost] : i == best.buy ? w[kWSellsCheapest] : here ? w[kWYouAreHere] : q.buyHere ? w[kWSoldThere] : std::wstring();
        r.sub = {what + (what.empty() || q.system.empty() ? L"" : kDot) + q.system, i == best.sell || i == best.buy ? h2::kToneGood : h2::kToneQuiet};
        r.cells = h2::WordCells(Cash(q.price));
        l.rows.push_back(r);
    };
    for (const int i : {best.sell, best.buy != best.sell ? best.buy : -1})
        if (i >= 0)
            row(i);
    for (int i = 0; i < static_cast<int>(f.quotes.size()); ++i)
        if (i != best.sell && i != best.buy)
            row(i);
    if (f.side == kTheirs) // (in YOUR HOLD's place: its cart line stays)
        ShipFoot(f, l);
    if (best.sell >= 0 && best.buy >= 0)
        if (const long long each = f.quotes[static_cast<size_t>(best.sell)].price - f.quotes[static_cast<size_t>(best.buy)].price; each > 0)
        {
            l.foot = {w[kWProfitEach], h2::kToneQuiet}, l.footNote = {hud2notice::Money(each), h2::kToneMoney};
            // (a full hold is as many as go in, the game's count; one that takes no room, or whose volume did not read, fills none)
            if (const int full = f.cap > 0 && f.quoteVolume > 0 ? mountrules::Units(static_cast<float>(f.cap), f.quoteVolume) : 0; full > 0)
                l.footNote.s += kDot + w[kWFullHold] + L" " + hud2notice::Money(each * full);
        }
    return l;
}
// the dealer's list, or yours
inline h2::WinList ListOf(const Facts& f, int side)
{
    const Words& w = *f.words;
    h2::WinList l;
    const bool market = f.page == kMarket, yours = side == kYours;
    l.id = yours ? "yours" : "theirs", l.pics = true;
    l.title.s = w[!yours ? kWDealer : market ? kWYourHold : kWYourShip];
    l.note = {yours ? (market ? L"" : w[kWCargo] + L" ") + Room(f) : std::to_wstring(f.goods[kTheirs].size()) + L" " + w[kWOnSale], h2::kToneQuiet};
    for (const Good& g : f.goods[side])
    {
        l.rows.push_back(BasketRow(f, g, side));
        // (two equal guns mounted are both marked: the game's compare names a kind, not a hardpoint)
        if (yours && g.mounted && std::find(f.against.begin(), f.against.end(), g.id) != f.against.end())
            l.rows.back().marks |= h2::kMarkAgainst, l.versus = w[kWVersus];
    }
    l.empty = w[yours ? kWHoldEmpty : kWNoSale];
    l.focus = f.side == side ? f.row : l.rows.empty() ? -1 : f.rest;
    l.resting = f.side != side || f.choose.on;
    for (size_t i = 0; f.choose.on && i < l.rows.size(); ++i)
        if (KeyOfRow(side, f.goods[side][i]) == f.choose.key)
            l.rows[i].marks |= h2::kMarkPlacing;
    l.scroll = f.scroll[side];
    if (yours)
        ShipFoot(f, l);
    if (!yours)
    {
        l.tabs = f.filters;
        for (h2::WinTab& t : l.tabs) // (picks a filter hides: counted on its word)
        {
            int n = 0;
            for (const Pick& k : f.basket)
                if (const Good* g = Named(f, k.id); g && !t.on && std::to_string(g->filter) == t.id)
                    n += std::max(0, k.count);
            if (n)
                t.word += L" (" + std::to_wstring(n) + L")";
        }
        if (l.tabs.size() > 1) // (LB and RB step its classes, h2_dockhand.h DealerStep: they stand at its tabs' ends, OW 2456)
            l.prev = f.keys[kInFilterBack], l.next = f.keys[kInFilter];
    }
    return l;
}
// the pop-up: what leaves the ship on the left, what comes from the dealer on the right, what the player has after, its verbs
inline h2::Window PopOf(const Facts& f)
{
    const Words& w = *f.words;
    const bool market = f.page == kMarket;
    h2::Window p;
    p.id = "pop", p.top = true, p.frame = h2::kFrameWindow, p.ax = p.ay = 0.5f;
    const int moves = f.plan.moves + static_cast<int>(f.plan.down.size());
    std::vector<std::wstring> does;
    for (const auto& [n, word] : {std::pair<int, Word>{f.plan.buys, kWBuy}, {f.plan.sells, kWSell}, {moves, kWMove}})
        if (n)
            does.push_back(w[word] + L" " + std::to_wstring(n));
    std::wstring what;
    for (size_t i = 0; i < does.size(); ++i)
        what += (!i ? L"" : i + 1 == does.size() ? L" " + w[kWAnd] + L" " : L", ") + does[i];
    p.title.s = what + (f.pop == kPopLeave ? L" " + w[kWBeforeLeave] : L"") + L"?";
    enum Part
    {
        kSells,
        kMoved,
        kBought
    };
    for (const Part part : {kSells, kMoved, kBought})
    {
        h2::WinList l;
        l.id = part == kSells ? "sell" : part == kMoved ? "move" : "buy", l.title.s = w[part == kSells ? kWSelling : part == kMoved ? kWYouMove : kWYouBuy];
        long long sum = 0;
        for (const Line& line : f.plan.lines)
        {
            const Item* it = line.fit == kFits && part == (line.side == kTheirs ? kBought : line.move ? kMoved : kSells) ? ItemOf(f, line.id) : nullptr;
            const Good* g = it ? Named(f, line.id) : nullptr;
            if (!g)
                continue;
            h2::WinRow r;
            r.id = line.id, r.pic = g->pic;
            r.name.s = g->name + (Many(*it, line.count) ? L" x" + std::to_wstring(line.count) : L"");
            const bool placed = line.pick >= 0 && line.pick < static_cast<int>(f.basket.size()) && f.basket[static_cast<size_t>(line.pick)].placed;
            const std::wstring to = line.hp.empty() ? w[kWToHold] : w[kWOn] + L" " + PlaceName(f, line.hp); // (the place chosen)
            std::wstring sub = std::to_wstring(line.count) + L" x " + hud2notice::Money(std::llabs(Money(*it, 1)));
            if (line.move)
                sub = to;
            else if (!market && line.side == kYours)
                sub += kDot + w[it->hp.empty() ? kWFromHold : kWMounted];
            else if (!market)
                sub += kDot + (placed ? to : w[OnHardpoint(*it) || (it->mountsAlone && line.count == 1) ? kWWillMount : kWToHold]);
            r.sub = {sub, h2::kToneQuiet}, r.cells = h2::WordCells(Signed(line.money)), sum += line.money;
            l.rows.push_back(r);
        }
        for (const std::string& id : f.plan.down) // (what gives its hardpoint up)
            if (const Good* g = part == kMoved ? Named(f, id) : nullptr)
            {
                h2::WinRow r;
                r.id = id, r.pic = g->pic, r.name.s = g->name, r.sub = {w[kWToHold], h2::kToneQuiet};
                l.rows.push_back(r);
            }
        if (l.rows.empty())
            continue;
        l.note = Signed(sum), l.focus = -1, l.scroll = f.popScroll;
        p.panes.push_back({h2::kPaneList, static_cast<int>(p.lists.size())});
        p.lists.push_back(l);
    }
    const int room = CartRoom(f, f.plan);
    PopCredits(p, f, f.plan.credits, f.plan.net);
    p.facts.push_back({w[kWCargo], {N(f.used < 0 ? -1 : f.used + room) + L" / " + N(f.cap), h2::kToneWord},
                       room ? WinText{(room > 0 ? L"+" : L"") + std::to_wstring(room), h2::kToneMoney} : WinText{}, L""});
    PopVerbs(p, f, f.pop == kPopLeave);
    return p;
}
// the row in hand ("" key: an empty hardpoint, or no row); its thing, its pick in the cart (-1 none: a dealer's row: the last of it)
inline const Good* InHand(const Facts& f)
{
    const std::vector<Good>& l = f.goods[f.side];
    return f.row >= 0 && f.row < static_cast<int>(l.size()) ? &l[static_cast<size_t>(f.row)] : nullptr;
}
inline int PickOf(const Facts& f, const Good& g, int side)
{
    if (g.pick >= 0)
        return g.pick;
    const std::string key = KeyOfRow(side, g);
    int at = -1;
    for (size_t i = 0; i < f.basket.size(); ++i)
        if (!key.empty() && f.basket[i].id == key)
            at = static_cast<int>(i);
    return at;
}
// whether what the hand is on has a place on the ship - a thing some hardpoint of it takes, one that stands on one, an empty
// hardpoint: there the ship is shown (h2_dock.h HandOnShip) and the card folds to make room, on both sides
inline bool OnShip(const Facts& f)
{
    const Good* g = f.page == kEquipment ? InHand(f) : nullptr;
    const Item* it = g ? ItemOf(f, KeyOfRow(f.side, *g)) : nullptr;
    return g && (it ? OnHardpoint(*it) && (!it->hp.empty() || !TakesIt(f.ship, *it).empty()) : !g->hp.empty());
}
// the prompt of the one press: CHECKOUT, or how many picks stopped fitting; "" no basket
inline std::wstring GoWords(const Facts& f)
{
    const Words& w = *f.words;
    if (f.basket.empty())
        return {};
    if (const int n = Unfit(f.plan))
        return std::to_wstring(n) + L" " + w[n == 1 ? kWDoesNotFit : kWDoNotFit];
    return w[kWCheckout];
}
} // namespace dockdetail

// YOUR SHIP as the cart leaves it (`f.own` as the game has it now, `f.basket`): each hardpoint with what stands on it then - a
// purchase, the player's thing moved there, nothing - and under them the hold's, with what comes down and what is bought for it.
// Before the hand is put on a row (h2_dockhand.h Settle)
inline void CartRows(Facts& f)
{
    using namespace dockdetail;
    std::vector<Good>& out = f.goods[kYours];
    out = f.own;
    if (!Placed(f.basket) || f.page == kMarket)
        return;
    out.clear();
    int filter = -1;
    for (const h2::WinTab& t : f.filters)
        filter = t.on ? atoi(t.id.c_str()) : filter;
    auto picked = [&](int n, const std::string& hp) { // (the thing of a pick whose place was chosen, at that place)
        const std::string& id = f.basket[static_cast<size_t>(n)].id;
        const Good* g = Named(f, id);
        Good r = g ? *g : Good();
        if (id[0] == 't')
            r.id = "c" + std::to_string(n), r.key = id;
        return r.count = 1, r.pick = n, r.hp = hp, r.mounted = !hp.empty(), r;
    };
    std::vector<Good> hold;
    for (const Good& g : f.own)
    {
        const Item* it = g.id.empty() ? nullptr : ItemOf(f, KeyOf(kYours, g.id));
        const int pick = it ? PickOf(f, g, kYours) : -1;
        const bool moved = pick >= 0 && f.basket[static_cast<size_t>(pick)].placed, sold = pick >= 0 && !moved;
        if (g.hp.empty())
        {
            if (!moved) // (one that goes up stands at its hardpoint)
                hold.push_back(g);
            continue;
        }
        const placedetail::Stand on = placedetail::On(f.items, f.basket, g.hp);
        if (on.pick >= 0)
            out.push_back(picked(on.pick, g.hp));
        else if (it && !moved)
            out.push_back(g);
        else
        {
            Good e;
            for (const equiprules::Hp& h : f.ship.hps)
                if (basketdetail::SameHp(h.name, g.hp))
                    e.cls = equiprules::SlotWord(equiprules::BestOf(h));
            e.hp = g.hp, e.filter = g.filter;
            out.push_back(g.id.empty() ? g : e);
        }
        if (moved && f.basket[static_cast<size_t>(pick)].hp.empty())
            hold.push_back(picked(pick, ""));
        else if (it && !moved && on.pick >= 0) // (sold from under it, or it comes down)
            hold.push_back(g), hold.back().down = !sold, hold.back().mounted = sold;
    }
    for (size_t n = 0; n < f.basket.size(); ++n)
        if (const Good* g = f.basket[n].placed && f.basket[n].hp.empty() && f.basket[n].id[0] == 't' ? Named(f, f.basket[n].id) : nullptr; g && (filter < 0 || g->filter == filter))
            hold.push_back(picked(static_cast<int>(n), ""));
    out.insert(out.end(), hold.begin(), hold.end());
}

// The basket weighed (the one rule) and the row in hand's card told what it means: how many may go with the rest of the
// basket as it is, ADD TO CART, SELL or REMOVE, its sum, why it may not be picked (counted after the basket); choosing a place: the
// place in hand, CONFIRM. The card's other words are the reader's (h2_dockread.h ReadCard)
// what the thing in hand would take the place of on the hardpoint in hand while one is chosen (its basket key), "" nothing there, the
// hold or no choosing: the card compares with that one, not with the game's own pick (h2_dockread.cpp CompareStats)
inline std::string Replaces(const Facts& f)
{
    if (!f.choose.on)
        return {};
    const std::vector<Spot> s = SpotsFor(f.items, f.ship, f.basket, f.choose.key, f.choose.pick);
    if (f.choose.at < 0 || f.choose.at >= static_cast<int>(s.size()))
        return {};
    const Spot& p = s[static_cast<size_t>(f.choose.at)];
    return p.hp.empty() || p.holds == f.choose.key ? std::string() : p.holds;
}
inline void BasketCard(Facts& f)
{
    using namespace dockdetail;
    f.plan = Judged(Weigh(f.items, f.ship, f.basket), f.cartNo);
    // the basket prices each purchase as the game's own DealerPrice does alone (a launcher with its rounds: dealers.cpp BuyPrice); the
    // checkout knows what the cart's launchers of one round leave each other (fit_plan.h RoundsPriced, held against the game's price
    // before it goes: fit_direct.cpp Read), and its number is what is paid (docs\STOPGAPS.md: the cart rule's copies)
    if (f.charged >= 0 && f.plan.fits && !f.basket.empty() && f.charged != f.plan.credits)
        f.plan.net += f.charged - f.plan.credits, f.plan.credits = f.charged;
    f.pending = f.plan.net, f.most = 0, f.verb = kVerbNone, f.spots.clear();
    const Good* const g = InHand(f);
    if (!f.words || !g)
        return;
    const Words& w = *f.words;
    const std::string key = KeyOfRow(f.side, *g);
    const Item* it = ItemOf(f, key);
    h2::WinCard& k = f.card;
    k.verb = {}, k.amount = {}, k.share = 0, k.purse.clear(), k.folded = OnShip(f) && !f.whole;
    if (!it)
        return;
    const int n = g->pick >= 0 ? 1 : Picked(f.basket, key);
    // what the player has, and has left after the whole basket, this one in it: as it is picked, or as a press would pick it
    // (`lacks`: the credits it is short of). One purse for this line, the basket and the place card (Ship::credits), so what is left
    // is always what there is less the price. Credits not read: nothing is said
    const long long have = f.ship.credits;
    auto purse = [&](long long after, long long lacks) {
        if (have < 0)
            return;
        k.purse.push_back({w[kWYouHave], {hud2notice::Money(have), h2::kToneWord}, {}, L"", L""});
        if (lacks > 0)
            k.purse.push_back({w[kWShort], {hud2notice::Money(lacks), h2::kToneBad}, {}, L"", L""});
        else if (after != have)
            k.purse.push_back({w[f.basket.size() > (n > 0 && !(f.verb == kVerbAdd && OnHardpoint(*it)) ? 1u : 0u) ? kWAfterAll : kWAfter], {hud2notice::Money(after), h2::kToneWord}, {}, L"", L""});
    };
    if (f.choose.on) // (the place in hand: what choosing it does, or why it may not be)
    {
        f.spots = SpotsFor(f.items, f.ship, f.basket, f.choose.key, f.choose.pick);
        const Spot* s = f.choose.at >= 0 && f.choose.at < static_cast<int>(f.spots.size()) ? &f.spots[static_cast<size_t>(f.choose.at)] : nullptr;
        if (!s)
            return;
        const bool bought = it->side == kTheirs;
        if (bought)
            k.price = Cash(it->price);
        else
            k.price = {};
        if (s->fit != kFits)
        {
            Line why;
            why.fit = s->fit, why.need = s->need, why.about = s->about, why.id = key;
            k.said = {WhyOf(f, why), h2::kToneBad};
            return purse(f.plan.credits, s->fit == kNeedsMoney ? s->need : 0);
        }
        f.verb = kVerbConfirm, k.verb = {w[kWConfirm], h2::kToneWord};
        k.said = s->here         ? WinText{w[kWStaysHere], h2::kToneQuiet}
                 : s->hp.empty() ? WinText{w[kWGoesToHold] + kDot + w[kWNotMounted], h2::kToneWord}
                 : s->holds.empty()
                     ? WinText{w[kWMountsOn] + L" " + PlaceName(f, s->hp), h2::kToneGood}
                     : WinText{w[s->carted ? kWReplacesCarted : kWReplaces] + L" " + NameOf(f, s->holds) + L" " + w[kWOn] + L" " + PlaceName(f, s->hp), h2::kToneFair};
        return purse(Weigh(f.items, f.ship, s->here ? f.basket : PutOn(f.items, f.basket, key, f.choose.pick, s->hp)).credits, 0);
    }
    const bool hard = OnHardpoint(*it), adds = it->side == kTheirs && g->pick < 0; // (a dealer's row: one more goes in the cart)
    const Line more = adds || !n ? More(f, *it) : Line();
    f.most = adds && hard ? more.fit == kFits : hard ? 1 : Most(f.items, f.ship, f.basket, key);
    const bool may = (adds || !n) && more.fit == kFits && it->price >= 0;
    const Line* line = n ? LineOf(f, *g, key) : nullptr;
    if (may && adds)
        f.verb = kVerbAdd, k.verb = {w[kWAddToCart], h2::kToneWord}, k.price = Cash(it->price);
    else if (n)
        f.verb = kVerbRemove, k.verb = {w[kWRemove], h2::kToneWord};
    else if (may)
        f.verb = kVerbSell, k.verb = {w[kWSell], h2::kToneWord}, k.price = Cash(it->price);
    else
        k.price = Cash(it->price);
    if (n && f.verb == kVerbRemove)
        k.price = line && line->move ? WinText{} : Signed(line && line->fit == kFits ? line->money : Money(*it, n));
    if (line && line->fit != kFits)
        k.said = {WhyOf(f, *line), h2::kToneBad};
    else if (g->pick >= 0) // (the place chosen for it)
        k.said = {g->hp.empty() ? w[kWGoesToHold] + kDot + w[kWNotMounted] : GoesTo(f, g->hp), h2::kToneGood};
    else if (!may && !n && it->price >= 0)
    {
        std::wstring why = WhyOf(f, more);
        const bool alone = hard && adds ? OneMore(f.items, f.ship, {}, Weigh(f.items, f.ship, {}), *it).fit == kFits : Try(f.items, f.ship, {}, key, FirstPick(*it)).fit == kFits;
        if (more.fit != kBothWays && !f.basket.empty() && alone) // (its own words say the basket)
            why += L" " + w[kWAfterAll];
        k.said = {why, h2::kToneBad};
    }
    // what the cart leaves: with this one in it as a press would put it there, or as it is
    if (n || it->price >= 0)
        purse(may && adds && hard ? f.plan.credits - it->price : n || !may ? f.plan.credits : Weigh(f.items, f.ship, With(f.basket, key, FirstPick(*it))).credits,
              line && line->fit == kNeedsMoney ? line->need : !n && more.fit == kNeedsMoney ? more.need : 0);
    if (!hard && (f.most > 1 || n > 1))
        k.amount = {N(n) + L" " + w[kWOf] + L" " + N(std::max(n, f.most)), h2::kToneWord}, k.share = static_cast<float>(n) / static_cast<float>(std::max(1, std::max(n, f.most)));
}
// what the two buttons do for the row in hand (the maintainer, 17 Dec 2026, OW 2025: "A moves, X sells"): A, ADD TO CART or MOVE; X,
// SELL or REMOVE; kWords: nothing
inline Word AWord(const Facts& f)
{
    const Good* g = dockdetail::InHand(f);
    const Item* it = g ? dockdetail::ItemOf(f, dockdetail::KeyOfRow(f.side, *g)) : nullptr;
    if (!it)
        return kWords;
    if (f.side == kTheirs)
        return f.verb == kVerbAdd ? kWAddToCart : kWords;
    if (const int p = dockdetail::PickOf(f, *g, f.side); p >= 0 && !f.basket[static_cast<size_t>(p)].placed) // (being sold)
        return kWords;
    return OnHardpoint(*it) && (!it->hp.empty() || !TakesIt(f.ship, *it).empty()) ? kWMove : kWords; // (somewhere else to go)
}
inline Word XWord(const Facts& f)
{
    const Good* g = dockdetail::InHand(f);
    if (!g || g->name.empty())
        return kWords;
    return dockdetail::PickOf(f, *g, f.side) >= 0 ? kWRemove : f.verb == kVerbSell ? kWSell : kWords;
}
} // namespace h2dock
