// The dealers' basket (the maintainer, 11 Dec 2026 02:43, docs\OWNER_WORDS.md: "Yes, build it"; leaving with picks "Ask once"):
// a press on a row PICKS it and spends nothing; one press for all of them opens the pop-up, which confirms or cancels. This
// is the basket as data: what is picked, whether it fits, what the player has after, and the order the game's calls go in.
// ONE rule says whether it fits (Weigh): the row asks it of one more, the card and the prompt of the basket as it is, the
// confirm before the one checkout (core\game\screens\fit_direct.h: the whole cart or nothing, its own checks again over the facts
// read then; h2_dockplace.h CartAsks hands it over). The game's own checks, in the order the game's window makes them for one purchase
// (core\game\dealers.cpp MayBuy, Buy): the money (Cash / price), the hold's room (whole units of the good's volume), a free
// hardpoint for a gun or an external item (mount_rules.h Pick: the game's own choice of it), and the most the dealer and the
// ship let go (the stock, the nanobots', batteries' and ammunition's limits), here counted over the whole basket: the sales
// first, so their money and room count for the purchases, then the purchases in the order picked. A gun or an external item
// with no free hardpoint is REFUSED by the game's window (reason 8, docs\game\bases.md:378-380), never put in the hold: so here,
// unless the player said where it goes (the maintainer, 17 Dec 2026, OW 2014: a hardpoint, taken ones too, or the hold;
// h2_dockplace.h): then it goes there, what stood there comes down into the hold, and the room is asked for both.
// The game's refusals of a row whatever the basket holds come in on the Item (`refused`, the game's reason) and refuse it
// before any of the above: no ship (3), the level (5) and the standing (6) (bases.md:373-380; dealers.cpp MayBuy reads the
// level and the standing from the good's market entry +0x14 / +0x18 against Level() / Standing()), no hardpoint of the ship
// takes it (7); a sale, mission cargo (1397). MayBuy names only the first reason it meets (the hold's room before the level),
// so the producer asks these on their own.
// The producer is h2_dockread.cpp ReadBasket (every class of the dealer's, not the filter in hand, and all the player holds);
// the callers the docked page's (h2_dockfill.h, h2_dockhand.h: the rows, the card, the prompts, the pop-up; h2_dockdealer.cpp: the
// confirm). The producer MUST set `hardpoint` for every kind the game mounts (filters 0 / 2: guns, external items)
// and its `hpType`; one with `hardpoint` and no hpType is refused as no hardpoint takes it (fails closed: never weighed as
// cargo). Nothing here guesses a fact the game alone knows.
// Part of HUD 2's game-free side: no game header, no mutable static (tests\unit\h2_dockbasket_test.cpp).
#pragma once
#include "game/screens/mount_rules.h"
#include "game/screens/screen_rules.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace h2dock
{
// a price the game's own function could not give (core\game\dealers.h kPriceUnknown): the page says "?" and the row is not traded
constexpr long long kPriceUnknown = -2;
// a thing the basket may hold, as the game says it now (h2_dockfacts.h Side: 0 the dealer's, 1 the player's)
struct Item
{
    std::string id;        // the basket's key of the row: KeyOf(side, Good::id) (a good's id and an item's never meet)
    int side = 0;
    std::string good;      // what it is, the same word on both sides: the trader's good held and on sale ("" none)
    long long price = -1;  // one: what it costs (the dealer's) or brings (the player's); under 0 not traded here (kPriceUnknown: not known)
    float volume = 0;      // the hold's room one takes
    int most = 0;          // how many may go before the basket counts: the stock and the ship's limits (the dealer's); held (the player's)
    bool hardpoint = false; // the dealer's: the game mounts it or refuses it (its filters 0 / 2: a gun, an external item;
                            // core\game\dealers.cpp MayBuy), never to the hold. A non-empty hpType means it too
    std::string hpType;    // the dealer's: the hardpoint type it needs (dealers.cpp Buy); "" with `hardpoint` false: to the hold
    int refused = 0;       // the game's own refusal of the row whatever the basket (dealers.cpp MayBuy's reason: 3 no ship,
                           // 5 the level, 6 the standing, 7 no hardpoint takes it, -1 the window's row not available (no
                           // launcher fires it); a sale: MaySell's ids, 1397); 0 none
    bool mountsAlone = false; // the dealer's: it goes on as the one of its type (an internal item), so takes no room after
    int kind = -1;            // ... its equipment type (dealers.h EquipType), -1 unknown: as fit_plan.h, the first of a kind in
                              // the cart goes on alone, the rest to the hold
    std::string hp;        // the player's: the hardpoint it stands on ("" in the hold: the game's own "BAY" is not one)
    // the player's: what a sale of n brings, as the game reckons it (dealers.cpp Credit: truncated after the multiplication,
    // so never n times one): the market's price a unit, or used (held when the visit began) 0.3 x that + 0.499999, and health
    float unit = 0, health = 1;
    bool used = false;
};
// the basket's key of a row: its side and its id (the dealer's good, the player's item)
inline std::string KeyOf(int side, const std::string& id) { return (side ? "y" : "t") + id; }
// what `count` of it costs (the dealer's, under 0) or brings (the player's), as the game's window reckons it
inline long long Money(const Item& i, int count)
{
    if (i.side == 0)
        return -i.price * count;
    if (i.unit <= 0)
        return i.price * count;
    return screens::SaleCredit(i.unit, i.health, i.used, count); // (dealers.cpp Credit's own arithmetic, shared)
}
// What a pick opens on (A, or the mouse's double click: h2_dockhand.h Toggle), like the game's own window: a purchase on 1
// (SelectDealerRow 0x482120) and a SALE on the whole stack held (InvSelectRow 0x47E0E0; docs\game\bases.md:146-149). The
// maintainer's word, 12 Dec 2026 04:10 (docs\OWNER_WORDS.md:1785-1786, the card "when you pick something of yours to sell, how many
// should it start at?"): "Whole stack, like the game (Recommended)". RT / LT on a row not picked still count from 0 (one
// more, one fewer: an amount, not a pick). One value:
constexpr bool kSaleOpensOnStack = true;
inline int FirstPick(const Item& i) { return i.side == 1 && kSaleOpensOnStack ? std::max(1, i.most) : 1; }
struct Ship
{
    long long credits = -1;                 // under 0: not read (weighed as none)
    float used = 0, cap = 0;                // the hold
    std::vector<equiprules::Hp> hps;        // in its hp_type order (mount_rules.h Pick)
    std::vector<std::string> mounted;       // the hardpoints with something on them
};
// a pick: the row's id and how many, in the order the player picked. A thing that goes on a hardpoint is one pick a piece, with the
// place the player chose for it (h2_dockplace.h): a purchase that goes there, or (the player's) a move, never a sale
struct Pick
{
    std::string id;
    int count = 0;
    std::string hp;      // the hardpoint chosen, "" the hold; means something only with `placed`
    bool placed = false; // a place was chosen. Without one: a purchase goes where the game's window puts it, the player's is sold
};
using Basket = std::vector<Pick>;

enum Fit : int
{
    kFits = 0,
    kNeedsMoney,    // `need`: how many credits more
    kNoHoldRoom,    // `need`: how many units of the hold more
    kNoHardpoint,   // no free hardpoint takes it when its turn comes (the game's reason 8), or it has no hpType (fails closed)
    kTooMany,       // more than the dealer has or the ship may hold (the stock, a limit), or than is held
    kBothWays,      // the same good picked to buy and to sell: one price both ways, so it is refused at the row
    kGone,          // no such row now, or not traded here
    kRefused,       // the game refuses the row whatever the basket (Item::refused): `need` = the game's reason
    kNoPrice,       // the game's price function could not be asked (kPriceUnknown): no figure of ours stands in
    kCheckout       // the one checkout refuses it, in its own words (h2_dockplace.h Refusal, Facts::cartNo); never Weigh's
};
// one call of the confirm: a sale or a purchase, and how it stands against all before it
struct Line
{
    std::string id;
    int side = 0, count = 0;
    long long money = 0; // what it brings (+) or costs (-)
    Fit fit = kFits;
    long long need = 0;
    std::string hp;      // a purchase that goes on a hardpoint: which (the game's own choice), the first
    std::vector<std::string> hps; // ... every one of them, in the order the calls take them
    int pick = -1;       // its place in the basket
    bool move = false;   // the player's thing put somewhere, not sold
    std::string about;   // kNoHoldRoom: what has no room, where it is not the line's own (a gun that gives its place up): its id
};
struct Plan
{
    std::vector<Line> lines; // in the order the calls go: the sales, then the purchases in the order picked
    long long credits = 0;   // the credits after all of it
    float used = 0;          // the hold after
    int buys = 0, sells = 0; // how many things, the prompt's words (BUY 3, SELL 1)
    int moves = 0;           // the player's things put somewhere else
    std::vector<std::string> down; // ... and those that go to the hold for another thing that takes their hardpoint
    long long net = 0;       // what it does to the credits
    bool fits = true;        // every line
    // a row's line; of several of one good the first that does not fit, else the first
    const Line* Of(const std::string& id) const
    {
        const Line* first = nullptr;
        for (const Line& l : lines)
            if (l.id == id && (!first || (first->fit == kFits && l.fit != kFits)))
                first = &l;
        return first;
    }
};

namespace basketdetail
{
inline const Item* Find(const std::vector<Item>& items, const std::string& id)
{
    for (const Item& i : items)
        if (i.id == id)
            return &i;
    return nullptr;
}
inline bool SameHp(const std::string& a, const std::string& b) { return mountrules::NameCompare(a, b) == 0; }
inline void Erase(std::vector<std::string>& hps, const std::string& hp)
{
    hps.erase(std::remove_if(hps.begin(), hps.end(), [&](const std::string& h) { return SameHp(h, hp); }), hps.end());
}
// the ship's hardpoint of that name takes the thing
inline bool Takes(const Ship& ship, const std::string& hp, const std::string& type)
{
    return !type.empty() && std::any_of(ship.hps.begin(), ship.hps.end(), [&](const equiprules::Hp& h) { return SameHp(h.name, hp) && equiprules::Accepts(h, type); });
}
} // namespace basketdetail
// a thing that goes on a hardpoint: the player says which, or the hold (h2_dockplace.h)
inline bool OnHardpoint(const Item& i) { return i.hardpoint || !i.hpType.empty(); }
// a pick that is a sale: the player's thing with no place chosen for it
inline bool IsSale(const Item& i, const Pick& k) { return i.side == 1 && !k.placed; }

// What the places chosen do to the player's own things, before a purchase is made (the order of the one checkout, core\game\screens\
// fit_plan.h): what is put on a hardpoint leaves its room, then each thing that comes down needs the hold's (the game's own check,
// mount_rules.h Room), then the player's things go up. `first`: the pick's line as it is so far
inline void WeighPlaces(const std::vector<Item>& items, const Ship& ship, const Basket& basket, Plan& p, std::vector<std::string>& mounted, std::vector<Line>& first)
{
    using namespace basketdetail;
    struct Own
    {
        const Item* i;
        int pick;
    };
    std::vector<Own> down;
    for (size_t n = 0; n < basket.size(); ++n)
    {
        const Pick& k = basket[n];
        const Item* i = k.placed && k.count > 0 ? Find(items, k.id) : nullptr;
        if (!i)
            continue;
        Line& l = first[n];
        if (!k.hp.empty() && !Takes(ship, k.hp, i->hpType))
            l.fit = kNoHardpoint;
        for (size_t m = 0; m < n && l.fit == kFits && !k.hp.empty(); ++m) // (one thing a hardpoint)
            if (basket[m].placed && basket[m].count > 0 && SameHp(basket[m].hp, k.hp))
                l.fit = kNoHardpoint;
        if (l.fit != kFits)
            continue;
        if (i->side == 1 && i->hp.empty() && !k.hp.empty())
            p.used -= i->volume * static_cast<float>(std::max(1, i->most));
        if (i->side == 1 && !i->hp.empty() && k.hp.empty())
            down.push_back({i, static_cast<int>(n)});
        bool moved = false;
        for (const Item& o : items) // (what stands there now: sold, put somewhere itself, or it comes down for this one)
            if (o.side == 1 && !k.hp.empty() && o.id != k.id && SameHp(o.hp, k.hp))
            {
                bool named = false;
                for (const Pick& q : basket)
                    named = named || (q.count > 0 && q.id == o.id);
                moved = true;
                if (!named)
                    down.push_back({&o, static_cast<int>(n)}), p.down.push_back(o.id);
            }
        // (something stands there that this dealer does not deal in: it is left alone)
        if (!k.hp.empty() && !moved && !(i->side == 1 && SameHp(i->hp, k.hp)) &&
            std::any_of(ship.mounted.begin(), ship.mounted.end(), [&](const std::string& h) { return SameHp(h, k.hp); }))
            l.fit = kNoHardpoint;
    }
    for (const Own& o : down)
    {
        const int n = std::max(1, o.i->most);
        const float need = o.i->volume * static_cast<float>(n), room = ship.cap - p.used;
        Line& l = first[static_cast<size_t>(o.pick)];
        if (need > 0 && (room < 0 || !mountrules::Room(n, o.i->volume, ship.cap, p.used)))
        {
            l.fit = kNoHoldRoom, l.need = static_cast<long long>(std::ceil(need - room)), l.about = o.i->id == l.id ? std::string() : o.i->id;
            continue;
        }
        p.used += need, Erase(mounted, o.i->hp);
    }
    for (size_t n = 0; n < basket.size(); ++n)
        if (const Item* i = basket[n].placed && first[n].fit == kFits ? Find(items, basket[n].id) : nullptr; i && i->side == 1)
        {
            if (!i->hp.empty())
                Erase(mounted, i->hp);
            if (!basket[n].hp.empty())
                mounted.push_back(basket[n].hp);
        }
}

// THE rule: the basket weighed against the ship, line by line in the order of the calls: the sales, the player's things put
// somewhere, the purchases. A line that does not fit says why and counts for nothing after it (its money and room not taken):
// what comes after it is weighed as though it were not there
inline Plan Weigh(const std::vector<Item>& items, const Ship& ship, const Basket& basket)
{
    using namespace basketdetail;
    std::vector<Line> first(basket.size()); // (each pick's own line, as the places find it)
    bool places = false;
    for (size_t n = 0; n < basket.size(); ++n)
        first[n].id = basket[n].id, first[n].pick = static_cast<int>(n), places = places || basket[n].placed;
    Plan p;
    const long long had = std::max(0LL, ship.credits);
    long long credits = had;
    float& used = p.used = ship.used; // (walked by += / -= as fit_plan.h Make walks it: the float drift noted there)
    std::vector<std::string> mounted = ship.mounted;
    std::vector<int> sofar(basket.size(), 0); // (how many of its own good the picks before it take)
    std::vector<std::string> alone;           // (the kinds the cart puts on alone so far)
    for (size_t n = 1; n < basket.size(); ++n)
        for (size_t m = 0; m < n; ++m)
            sofar[n] += basket[m].id == basket[n].id ? std::max(0, basket[m].count) : 0;
    std::vector<std::string> goods[2]; // (what is picked on each side: the trader's same good both ways)
    for (const Pick& k : basket)
        if (const Item* i = Find(items, k.id); i && k.count > 0 && !i->good.empty())
            goods[i->side].push_back(i->good);
    auto both = [&](const Item& i) { return std::find(goods[1 - i.side].begin(), goods[1 - i.side].end(), i.good) != goods[1 - i.side].end(); };
    enum Turn // (the order of the calls)
    {
        kSales,
        kMoves,
        kBuys
    };
    for (const Turn turn : {kSales, kMoves, kBuys})
    {
        if (turn == kMoves && places)
            WeighPlaces(items, ship, basket, p, mounted, first);
        for (size_t n = 0; n < basket.size(); ++n)
        {
            const Pick& k = basket[n];
            const Item* i = Find(items, k.id);
            if (k.count <= 0 || turn != (!i || IsSale(*i, k) ? kSales : i->side == 1 ? kMoves : kBuys))
                continue;
            const int side = i ? i->side : 1;
            Line l = first[n];
            l.side = side, l.count = k.count, l.move = turn == kMoves;
            if (i && i->price == kPriceUnknown && !l.move)
                l.fit = kNoPrice;
            else if (!i || (i->price < 0 && !l.move))
                l.fit = kGone;
            else if (i->refused != 0 && !l.move)
                l.fit = kRefused, l.need = i->refused;
            else if (l.fit != kFits) // (the place chosen: WeighPlaces)
                ;
            else if (!i->good.empty() && both(*i))
                l.fit = kBothWays;
            else if (sofar[n] + k.count > i->most) // (with the picks of the same good before it)
                l.fit = kTooMany, l.need = sofar[n] + k.count - i->most;
            else if (l.move)
                l.hp = k.hp;
            else if (side == 1) // a sale: its money and its room (in the hold) or its hardpoint (mounted) come free
            {
                l.money = Money(*i, k.count);
                credits += l.money;
                if (i->hp.empty())
                    used -= i->volume * static_cast<float>(k.count);
                else
                    Erase(mounted, i->hp);
            }
            else // a purchase: on the place chosen; without one each a call of its own, on the hardpoint the game would choose then
            {
                l.money = Money(*i, k.count);
                const bool hold = k.placed ? k.hp.empty() : !OnHardpoint(*i); // (the hold takes it)
                // (as fit_plan.h Make: one of a kind, the first of its kind in the cart, goes on alone and takes no room)
                const std::string kind = i->kind >= 0 ? std::to_string(i->kind) : "g" + i->id;
                const bool on = hold && i->mountsAlone && k.count == 1 && std::find(alone.begin(), alone.end(), kind) == alone.end();
                const int room = mountrules::Units(ship.cap - used, i->volume); // (the game's count, the checkout's too)
                if (credits + l.money < 0)
                    l.fit = kNeedsMoney, l.need = -(credits + l.money);
                else if (hold && !on && room < k.count)
                    l.fit = kNoHoldRoom, l.need = k.count - std::max(0, room);
                else if (k.placed && !hold)
                    l.hp = k.hp, l.hps = {k.hp}, mounted.push_back(k.hp);
                else if (k.placed)
                    ;
                else if (OnHardpoint(*i) && i->hpType.empty()) // (a producer's gap: no type no hardpoint takes, never the hold)
                    l.fit = kNoHardpoint;
                else if (OnHardpoint(*i))
                {
                    std::vector<std::string> took = mounted;
                    for (int piece = 0; piece < k.count && l.fit == kFits; ++piece)
                        if (const std::string hp = mountrules::Pick(i->hpType, ship.hps, took); hp.empty())
                            l.fit = kNoHardpoint;
                        else
                            took.push_back(hp), l.hps.push_back(hp), l.hp = l.hps.front();
                    if (l.fit == kFits)
                        mounted = took;
                }
                if (l.fit == kFits)
                {
                    credits += l.money;
                    if (on)
                        alone.push_back(kind);
                    else if (hold)
                        used += i->volume * static_cast<float>(k.count);
                }
            }
            if (l.fit != kFits)
                l.money = 0, l.hp.clear(), l.hps.clear(), p.fits = false;
            else
                (l.move ? p.moves : side ? p.sells : p.buys) += k.count;
            p.lines.push_back(l);
        }
    }
    p.credits = credits, p.net = credits - had;
    return p;
}
// how many things the cart holds: the one count of it, whatever line says it (a pick is a good, of which there may be many)
inline int InCart(const Basket& b)
{
    int n = 0;
    for (const Pick& k : b)
        n += std::max(0, k.count);
    return n;
}
// how many of a row the basket holds (a thing that goes on a hardpoint: a pick a piece)
inline int Picked(const Basket& b, const std::string& id)
{
    int n = 0;
    for (const Pick& k : b)
        n += k.id == id ? k.count : 0;
    return n;
}
// a place was chosen for something in the basket: only a checkout that takes hardpoints by name may carry it out (h2_dockdealer.cpp)
inline bool Placed(const Basket& b)
{
    return std::any_of(b.begin(), b.end(), [](const Pick& k) { return k.placed; });
}
// the basket with `id` at `count` (0: out of it; a new pick goes last, an old one keeps its place)
inline Basket With(Basket b, const std::string& id, int count)
{
    auto at = std::find_if(b.begin(), b.end(), [&](const Pick& k) { return k.id == id; });
    if (count <= 0)
    {
        if (at != b.end())
            b.erase(at);
        return b;
    }
    if (at == b.end())
        b.push_back({id, count});
    else
        at->count = count;
    return b;
}
// The row's question: may it go to `count` in the basket? Weighed with the rest (the same rule); its own line's verdict
inline Line Try(const std::vector<Item>& items, const Ship& ship, const Basket& b, const std::string& id, int count)
{
    const Plan p = Weigh(items, ship, With(b, id, count));
    if (const Line* l = p.Of(id))
        return *l;
    Line none;
    none.id = id;
    return none;
}
// the most of a row the basket may hold, the rest of it as it is (the same rule; 0: not one). A row's own verdict only worsens
// with its count, so the largest that fits is found by halves
inline int Most(const std::vector<Item>& items, const Ship& ship, const Basket& b, const std::string& id)
{
    const Item* i = basketdetail::Find(items, id);
    int lo = 0, hi = i ? std::max(0, i->most) : 0;
    while (lo < hi)
    {
        const int mid = lo + (hi - lo + 1) / 2;
        if (Try(items, ship, b, id, mid).fit == kFits)
            lo = mid;
        else
            hi = mid - 1;
    }
    return lo;
}
// how many of the basket's lines do not fit
inline int Unfit(const Plan& p)
{
    int n = 0;
    for (const Line& l : p.lines)
        n += l.fit != kFits;
    return n;
}
// The one checkout's answer (h2_dockdealer.cpp WholeStep): the game's list come to what the checkout said it would (`settled`, fit_direct.h
// Settled) ends it; no such answer within `waitMs` of the send: it may have gone (the server may yet take it), said so. Either way the
// basket it was sent from is emptied, so a cart sent is never sent twice: a later confirm holds only what is picked anew
enum class Answer : int
{
    kWaits,
    kDone,
    kMayHaveGone,
};
inline Answer CheckoutAnswer(bool settled, uint32_t now, uint32_t sentAt, uint32_t waitMs, Basket& b)
{
    if (!settled && now - sentAt <= waitMs)
        return Answer::kWaits;
    b.clear();
    return settled ? Answer::kDone : Answer::kMayHaveGone;
}
} // namespace h2dock
