// FLvibed - one checkout at the equipment dealer, as data: what the player asks for (buy, sell, put on a named hardpoint, put in
// the hold), whether all of it may go, and the game's own calls it ends in, in their order. fit_direct.cpp reads the facts and
// makes the calls; the page asks (docs\game\bases.md "A checkout with named hardpoints").
// The game's server takes any item, hardpoint and amount unasked (Server.dll 0x6D4EFC0 an added item, 0x6D4F170 a changed one:
// no type, no free place, no room), so every refusal is made here, over the WHOLE list before the first call: either all of it
// goes or nothing does. The checks are the game's own (the dealer's window: bases.md "The refusals"; InvMount 0x47F720): the
// level and the standing, the hardpoint's types, the credits, the hold's room. Counted over the list: the sales first, so their
// money, room and hardpoints serve the rest; the hold as it is once every step is done (a gun that goes up leaves its room to
// the one that comes down).
// Pure: no game include, no mutable static (tests\unit\fit_plan_test.cpp).
#pragma once
#include "game/screens/mount_rules.h"
#include "game/screens/screen_rules.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace fitplan
{
// an item of the player's now
struct Held
{
    uint16_t id = 0;
    uint32_t arch = 0;
    std::string hp;       // the hardpoint it stands on; "" in the hold (or an internal item, which has none)
    std::string type;     // the hardpoint type it needs (equip_rules.h Spec); "" it goes on none
    bool mounted = false;
    bool weapon = false;  // the dealer's class 0: it leaves the weapon groups when it comes off
    bool fires = false;   // a gun the game puts in a weapon group by itself (type 0x11, its munition +0x78 == 0)
    int count = 1;
    float volume = 0;
    float unit = 0, health = 1; // a sale's credit (screen_rules.h SaleCredit)
    bool used = false;
    int keep = 0;         // the game's refusal to sell it (its text id); 0 it sells; -1 not this dealer's, or not traded here
    std::vector<int> groups; // the weapon groups its hardpoint is in
};
// a launcher's free rounds
struct Rounds
{
    uint32_t arch = 0;
    int free = 0;   // how many come with one
    int price = 0;  // one round's
    int stock = 0, held = 0, most = 0; // the dealer's, the player's, the most a ship may carry
    float volume = 0;
};
// a good of the dealer's
struct Offer
{
    uint32_t good = 0, arch = 0;
    std::string type;     // the hardpoint type it needs; "" none
    bool hardpoint = false; // the game mounts it (the dealer's filters 0 and 2)
    bool fires = false;
    bool alone = false;   // one of it goes on by itself, the only one of its type (an internal item)
    int kind = -1;        // its equipment type (dealers.h EquipType), -1 unknown: two of one kind never both go on alone
    int price = 0;        // one, without its free rounds
    int most = 0;         // the stock and the ship's own limits
    int refused = 0;      // the game's refusal whatever the list holds (dealers.h Refusal: 3 no ship, 5 the level, 6 the standing, 7)
    float volume = 0;
    Rounds rounds;
    long long game = -1;  // what the game's own DealerPrice asks for one alone now, its rounds with it (dealers.cpp BuyPrice); -1 not asked
};
struct Facts
{
    bool ok = false; // everything below was read; false: nothing may go
    long long credits = 0;
    float used = 0, cap = 0;         // the hold
    std::vector<equiprules::Hp> hps; // the ship's hardpoints
    std::vector<Held> held;
    std::vector<Offer> offers;       // the goods the list asks for
};

enum class Do : int
{
    kBuy,  // `thing` a good
    kSell, // `thing` an item
    kPut   // `thing` an item
};
struct Ask
{
    Do what = Do::kBuy;
    uint32_t thing = 0;
    int count = 1;
    std::string hp; // kBuy, kPut: the hardpoint it goes on; "" the hold (a good without hardpoints: where the game puts it)
};

enum No : int
{
    kGo = 0,
    kNotReady,    // a read or a symbol is missing, not docked
    kGone,        // no such item or good now
    kTwice,       // the same item asked for twice
    kRefused,     // the game refuses it: `need` its number (a good: dealers.h Refusal; a sale: its text id)
    kTooMany,     // more than there is, or than one on one hardpoint
    kNoSuchPlace, // the ship has no such hardpoint
    kWrongType,   // the hardpoint does not take it
    kPlaceAsked,  // another thing of the list goes there
    kNoMoney,     // `need` credits short
    kNoRoom,      // the hold: `need` units short, `item` the thing that has no room (a gun that comes off: its id)
};
enum class Call : int
{
    kSell,    // ReqRemoveItem, GFGoodSell, ReqChangeCash
    kOff,     // ReqModifyItem(id, BAY, not mounted)
    kOn,      // ReqModifyItem(id, hp, mounted): from the hold, or straight from another hardpoint
    kBuyOn,   // GFGoodBuy, ReqAddItem(arch, hp, mounted), ReqChangeCash
    kBuyAlone, // the same, mounted in the bay
    kBuyHold  // the same, not mounted
};
struct Step
{
    Call call = Call::kSell;
    int ask = -1;         // the ask it serves
    uint16_t id = 0;      // the item (sales, places)
    uint32_t good = 0, arch = 0;
    int count = 1;
    std::string from, hp; // the hardpoint left, the one taken
    long long money = 0;  // what it brings (+) or costs (-), a launcher's rounds with it
    int roundsBought = 0, roundsGiven = 0;
    std::vector<int> groups; // kOn, kBuyOn: the weapon groups the hardpoint joins; empty: the game's own rule (its first group)
    bool keepGroups = false; // `groups` stands, empty too: a gun moved from one hardpoint to another keeps what it had
};
// the list as it must read once the server has answered: (arch, hardpoint lower case or "", mounted) and how many
struct Row
{
    uint32_t arch = 0;
    std::string hp;
    bool mounted = false;
    int count = 0;
};
struct Plan
{
    No no = kGo;
    int ask = -1;       // the ask refused
    long long need = 0;
    uint32_t item = 0;  // what the refusal is about, where it is not the ask's own thing
    std::vector<Step> steps;
    long long credits = 0;
    float used = 0;
    std::vector<Row> after;
};

inline bool Same(const std::string& a, const std::string& b) { return mountrules::NameCompare(a, b) == 0; }
inline void Count(std::vector<Row>& rows, uint32_t arch, const std::string& hp, bool mounted, int n)
{
    const std::string h = equiprules::Lower(hp);
    for (Row& r : rows)
        if (r.arch == arch && r.hp == h && r.mounted == mounted)
            return void(r.count += n);
    rows.push_back({arch, h, mounted, n});
}
inline bool SameRows(std::vector<Row> a, std::vector<Row> b)
{
    const auto order = [](std::vector<Row>& v)
    {
        v.erase(std::remove_if(v.begin(), v.end(), [](const Row& r) { return r.count == 0; }), v.end());
        std::sort(v.begin(), v.end(), [](const Row& x, const Row& y)
                  { return x.arch != y.arch ? x.arch < y.arch : x.hp != y.hp ? x.hp < y.hp : x.mounted < y.mounted; });
    };
    order(a), order(b);
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const Row& x, const Row& y)
                      { return x.arch == y.arch && x.hp == y.hp && x.mounted == y.mounted && x.count == y.count; });
}
inline std::vector<Row> RowsOf(const std::vector<Held>& held)
{
    std::vector<Row> rows;
    for (const Held& h : held)
        Count(rows, h.arch, h.hp, h.mounted, h.count);
    return rows;
}
// 0 it takes it; kNoSuchPlace, kWrongType
inline No Takes(const std::vector<equiprules::Hp>& hps, const std::string& hp, const std::string& type)
{
    for (const equiprules::Hp& h : hps)
        if (Same(h.name, hp))
            return !type.empty() && equiprules::Accepts(h, type) ? kGo : kWrongType;
    return kNoSuchPlace;
}

// How many of a launcher's free rounds its price counts, the cart's earlier steps with it: the dealer's stock less what the cart
// bought of them (`bought`), the hold with the earlier steps (`before`) less the launcher's own volume where both have one, the
// most a ship may carry less what is held and what the cart gave (`given`). DealerPrice 0x47F040's caps over a hold that is not the
// client's yet: the game's function prices only the hold as it is (dealers.cpp BuyPrice), so a cart's walk needs this one
inline int RoundsPriced(const Offer& o, float cap, float before, int bought, int given)
{
    const Rounds& r = o.rounds;
    const int there = std::max(0, std::min(r.free, r.stock - bought)), most = r.most - r.held - given;
    const int priced = o.volume > 0 && r.volume > 0 ? std::max(0, mountrules::Units(cap - before - o.volume, r.volume)) : there;
    return std::max(0, std::min({there, priced, most}));
}
// One of it bought alone now, as Make would price it by itself (its rounds by RoundsPriced)
inline long long OnePrice(const Offer& o, float cap, float used)
{
    return o.price + (o.rounds.arch && o.rounds.free > 0 ? static_cast<long long>(o.rounds.price) * RoundsPriced(o, cap, used, 0, 0) : 0);
}
// The rounds the game's own price counted for one alone now ((DealerPrice - the launcher's) / a round's): -1 where its price says
// none (not asked, no free rounds, rounds for nothing, or a sum that is no whole count of them). Where it and RoundsPriced part, the
// game's division is the one that stands (seen: hold 15 of 20, a launcher 2, a round 0.3: its x87 3 / 0.3 = 9.9999996 truncated to
// 9, a float quotient rounded to 10.0: lane dealerprice, 18 Dec 2026)
inline int GameRounds(const Offer& o)
{
    const Rounds& r = o.rounds;
    if (o.game < 0 || !r.arch || r.free <= 0 || r.price <= 0 || o.game < o.price || (o.game - o.price) % r.price)
        return -1;
    const long long n = (o.game - o.price) / r.price;
    return n <= r.free ? static_cast<int>(n) : -1;
}
// Whether the plan can take the game's own price of it: with no rounds the same figure, with rounds a whole count of them
inline bool PricedAsGame(const Offer& o, float cap, float used)
{
    return o.game >= 0 && (o.game == OnePrice(o, cap, used) || GameRounds(o) >= 0);
}

inline Plan Make(const Facts& f, const std::vector<Ask>& asks)
{
    Plan p;
    // (p.used is the hold walked step by step, += and -= in float, where the game sums its list again after each call: with a
    // fractional volume the two may part by a float's last bits, a unit at exactly full. h2_dockbasket.h Weigh walks it the same way)
    p.credits = f.credits, p.used = f.used;
    const auto refuse = [&p](No no, int ask, long long need = 0, uint32_t item = 0)
    {
        p.no = no, p.ask = ask, p.need = need, p.item = item, p.steps.clear(), p.after.clear();
        return p;
    };
    if (!f.ok)
        return refuse(kNotReady, -1);
    // a thing of the list as the steps find it
    struct Now
    {
        const Held* h;
        int ask = -1;   // the ask it is named in
        std::string at; // where it stands while the steps go
        bool in = true; // still the player's
        bool put = false;
        std::string to; // ... and where its ask puts it
    };
    std::vector<Now> now;
    for (const Held& h : f.held)
        now.push_back({&h, -1, h.hp, true, false, ""});
    const auto offer = [&f](uint32_t good) -> const Offer*
    {
        for (const Offer& o : f.offers)
            if (o.good == good)
                return &o;
        return nullptr;
    };

    // ---- each ask by itself, and the hardpoints the list takes
    std::vector<std::pair<std::string, int>> places; // the hardpoint, its ask
    std::vector<std::pair<uint32_t, int>> wanted;    // the good, how many over the list
    const int n = static_cast<int>(asks.size());
    for (int i = 0; i < n; ++i)
    {
        const Ask& a = asks[i];
        std::string type;
        if (a.count < 1)
            return refuse(kTooMany, i);
        if (a.what == Do::kBuy)
        {
            const Offer* o = offer(a.thing);
            if (!o)
                return refuse(kGone, i);
            if (o->refused)
                return refuse(kRefused, i, o->refused);
            auto w = std::find_if(wanted.begin(), wanted.end(), [&a](const auto& x) { return x.first == a.thing; });
            if (w == wanted.end())
                w = wanted.insert(wanted.end(), {a.thing, 0});
            w->second += a.count;
            if (w->second > o->most || (!a.hp.empty() && a.count > 1))
                return refuse(kTooMany, i, a.hp.empty() ? w->second - o->most : a.count - 1);
            type = o->type;
        }
        else
        {
            const auto it = std::find_if(now.begin(), now.end(), [&a](const Now& x) { return x.h->id == a.thing; });
            if (it == now.end())
                return refuse(kGone, i);
            if (it->ask >= 0)
                return refuse(kTwice, i);
            it->ask = i;
            if (a.what == Do::kSell)
            {
                if (it->h->keep)
                    return refuse(it->h->keep < 0 ? kGone : kRefused, i, std::max(0, it->h->keep));
                if (a.count > it->h->count)
                    return refuse(kTooMany, i, a.count - it->h->count);
                continue;
            }
            if (it->h->type.empty()) // (nothing without a hardpoint is moved here: an internal item comes off only for another)
                return refuse(kWrongType, i);
            type = it->h->type, it->put = true, it->to = a.hp;
        }
        if (a.hp.empty())
            continue;
        if (const No no = Takes(f.hps, a.hp, type))
            return refuse(no, i);
        for (const auto& q : places)
            if (Same(q.first, a.hp))
                return refuse(kPlaceAsked, i, q.second);
        places.emplace_back(a.hp, i);
    }

    // ---- the sales
    for (int i = 0; i < n; ++i)
        for (Now& x : now)
            if (x.ask == i && asks[i].what == Do::kSell)
            {
                Step s;
                s.call = Call::kSell, s.ask = i, s.id = x.h->id, s.arch = x.h->arch, s.count = asks[i].count, s.from = x.h->weapon ? x.h->hp : "";
                s.money = screens::SaleCredit(x.h->unit, x.h->health, x.h->used, s.count);
                p.credits += s.money;
                if (!x.h->mounted)
                    p.used -= x.h->volume * static_cast<float>(s.count);
                if (s.count == x.h->count)
                    x.in = false, x.at.clear();
                p.steps.push_back(s);
            }

    // ---- what comes off into the hold: what the list puts there, and what stands where the list puts another thing
    std::vector<std::pair<Now*, int>> off;
    for (Now& x : now)
    {
        if (!x.in || !x.h->mounted || x.h->hp.empty())
            continue;
        if (x.put && x.to.empty())
            off.emplace_back(&x, x.ask);
        else if (!x.put)
            for (const auto& q : places)
                if (Same(q.first, x.h->hp))
                    off.emplace_back(&x, q.second);
    }
    // the room: what the list takes out of the hold first (it all goes in one go), then each thing that comes down, the game's
    // check for each (InvMount 0x47F8B3: whole units), refused where the hold is over its size already
    for (const Now& x : now)
        if (x.in && x.put && !x.to.empty() && !x.h->mounted)
            p.used -= x.h->volume * static_cast<float>(x.h->count);
    const auto takeOff = [&p](Now& x, int ask)
    {
        Step s;
        s.call = Call::kOff, s.ask = ask, s.id = x.h->id, s.arch = x.h->arch, s.count = x.h->count, s.from = x.at;
        x.at.clear();
        p.steps.push_back(s);
    };
    for (const auto& o : off)
    {
        const float room = f.cap - p.used, vol = o.first->h->volume * static_cast<float>(o.first->h->count);
        if (vol > 0 && (room < 0 || !mountrules::Room(o.first->h->count, o.first->h->volume, f.cap, p.used)))
            return refuse(kNoRoom, o.second, static_cast<long long>(vol - room + 0.999f), o.first->h->id);
        p.used += vol;
        takeOff(*o.first, o.second);
    }

    // ---- the places of the player's own things: each once its hardpoint is free; a ring of them (two that change places) is
    // opened by one that waits in the hold within the same list
    const auto taken = [&now](const std::string& hp)
    {
        return std::any_of(now.begin(), now.end(), [&hp](const Now& x) { return x.in && !x.at.empty() && Same(x.at, hp); });
    };
    std::vector<Now*> go;
    for (int i = 0; i < n; ++i)
        for (Now& x : now)
            if (x.ask == i && x.put && !x.to.empty() && !Same(x.to, x.h->hp))
                go.push_back(&x);
    while (!go.empty())
    {
        auto at = std::find_if(go.begin(), go.end(), [&taken](const Now* x) { return !taken(x->to); });
        if (at == go.end())
        {
            takeOff(*go.front(), go.front()->ask);
            continue;
        }
        Now& x = **at;
        Step s;
        s.call = Call::kOn, s.ask = x.ask, s.id = x.h->id, s.arch = x.h->arch, s.count = x.h->count, s.from = x.at, s.hp = x.to;
        if (x.h->mounted) // (moved: it fires with the groups it fired with)
            s.keepGroups = true, s.groups = x.h->groups;
        x.at = x.to;
        p.steps.push_back(s);
        go.erase(at);
    }

    // ---- the purchases, in the order asked
    std::vector<std::pair<uint32_t, int>> given, bought; // rounds delivered and bought so far, by their archetype
    std::vector<long long> alone;                        // the kinds the list puts on alone so far (an unknown kind: its good)
    const auto sum = [](std::vector<std::pair<uint32_t, int>>& v, uint32_t arch) -> int&
    {
        for (auto& q : v)
            if (q.first == arch)
                return q.second;
        return v.emplace_back(arch, 0).second;
    };
    for (int i = 0; i < n; ++i)
    {
        const Ask& a = asks[i];
        if (a.what != Do::kBuy)
            continue;
        const Offer& o = *offer(a.thing);
        for (int left = a.count; left > 0;)
        {
            Step s;
            s.ask = i, s.good = o.good, s.arch = o.arch, s.hp = a.hp;
            s.count = o.hardpoint ? 1 : left; // (a hardpoint item one a call, as the window buys it)
            const long long kind = o.kind >= 0 ? o.kind : 0x100000000LL + o.good;
            const bool first = std::find(alone.begin(), alone.end(), kind) == alone.end();
            s.call = !a.hp.empty() ? Call::kBuyOn : o.alone && a.count == 1 && first ? Call::kBuyAlone : Call::kBuyHold;
            if (s.call == Call::kBuyAlone)
                alone.push_back(kind);
            const bool hold = s.call == Call::kBuyHold;
            // (the room, said only after the money: the game's window asks in that order, 0x4837A0, and so does h2_dockbasket.h Weigh)
            long long noRoom = 0;
            if (hold && o.volume > 0 && std::max(0, mountrules::Units(f.cap - p.used, o.volume)) < s.count)
                noRoom = std::max(1LL, static_cast<long long>(o.volume * static_cast<float>(s.count) - (f.cap - p.used) + 0.999f));
            s.money = -static_cast<long long>(o.price) * s.count;
            if (hold)
                p.used += o.volume * static_cast<float>(s.count);
            // ammunition bought by itself and come as a launcher's free rounds meet in one cart: whichever comes second gets what the
            // first left. A stack is held to the dealer's and the ship's most (Offer::most: dealers.cpp Carry, MAX_PLAYER_AMMO less
            // what is held, the amount the game's window lets be asked) less what this cart took of it before: past that it is
            // refused (kTooMany), as the window refuses it; a launcher's rounds after it are trimmed to what is left, as the game
            // trims them (dealers.cpp FreeRounds, 0x47ED0A-0x47EE48). (The server checks nothing: docs\game\bases.md:469)
            {
                int& sb = sum(bought, o.arch);
                int& sg = sum(given, o.arch);
                if (const int room = o.most - std::max(sb, sg); s.count > room)
                    return refuse(kTooMany, i, s.count - std::max(0, room));
                sb += s.count, sg += s.count;
            }
            if (o.rounds.arch && o.rounds.free > 0) // (0x47F040 the price: RoundsPriced; 0x47ED0A-0x47EE48 the delivery: dealers.cpp FreeRounds)
            {
                const Rounds& r = o.rounds;
                int& b = sum(bought, r.arch);
                int& g = sum(given, r.arch);
                const int there = std::max(0, std::min(r.free, r.stock - b)), most = r.most - r.held - g;
                // the delivery: the hold as it is with the launcher in it (a mounted one takes none)
                const int fits = r.volume > 0 ? std::max(0, mountrules::Units(f.cap - p.used, r.volume)) : there;
                // the price: the hold before the launcher went in (mounted or not)
                const float before = hold ? p.used - o.volume * static_cast<float>(s.count) : p.used;
                s.roundsBought = there; // (GFGoodBuy: as many as the base has, whatever is delivered)
                s.roundsGiven = std::max(0, std::min({there, fits, most}));
                int priced = RoundsPriced(o, f.cap, before, b, g);
                // the cart's first step, so the hold and the stock are those the game priced it with: the game's own count stands, and
                // in the hold its delivery divides the same room (the launcher in it), so it delivers that many too
                if (p.steps.empty() && b == 0 && g == 0)
                    if (const int gr = GameRounds(o); gr >= 0 && gr != priced)
                    {
                        if (hold)
                            s.roundsGiven = gr;
                        priced = gr;
                    }
                s.money -= static_cast<long long>(r.price) * priced;
                b += s.roundsBought, g += s.roundsGiven;
                p.used += r.volume * static_cast<float>(s.roundsGiven);
            }
            p.credits += s.money;
            if (p.credits < 0)
                return refuse(kNoMoney, i, -p.credits);
            if (noRoom)
                return refuse(kNoRoom, i, noRoom);
            if (s.call == Call::kBuyOn) // (what stood there fired with a group, and this one fires the same way: it takes its place)
                for (const Held& h : f.held)
                    if (h.mounted && h.fires && o.fires && Same(h.hp, a.hp))
                        s.groups = h.groups;
            left -= s.count;
            p.steps.push_back(s);
        }
    }

    // ---- the list the game must come to
    for (const Now& x : now)
        if (const bool sold = x.ask >= 0 && asks[x.ask].what == Do::kSell; !sold || x.in)
        {
            const bool off2 = x.h->mounted && !x.h->hp.empty() && x.at.empty();
            Count(p.after, x.h->arch, x.at, x.put && !x.to.empty() ? true : x.h->mounted && !off2, x.h->count - (sold ? asks[x.ask].count : 0));
        }
    for (const Step& s : p.steps)
    {
        if (s.call == Call::kBuyOn || s.call == Call::kBuyAlone || s.call == Call::kBuyHold)
            Count(p.after, s.arch, s.hp, s.call != Call::kBuyHold, s.count);
        if (s.roundsGiven > 0)
            for (const Offer& o : f.offers)
                if (o.good == s.good)
                    Count(p.after, o.rounds.arch, "", false, s.roundsGiven);
    }
    return p;
}
} // namespace fitplan
