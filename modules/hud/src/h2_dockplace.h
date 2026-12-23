// WHERE A THING GOES, chosen by the player on the dealers' page (the maintainer, 17 Dec 2026, docs\OWNER_WORDS.md OW 2014: "one button ...
// puts you in the 'choose destined hardpoint' selection mode ... either choose a hardpoint or instead choose to have it sent to
// your hold", for something bought, held or mounted). The mode as data: the places a thing may go (every hardpoint of the ship
// that takes it, by name, then the hold), what stands on each once the cart is carried out, whether it may go there now, which
// one the game itself would take, and the cart with a place chosen. One rule says what may go: Weigh (h2_dockbasket.h), asked of
// the cart as it would be. What the player sees of it: h2_dockfill.h; what a press does: h2_dockhand.h.
// A hardpoint has no name in the game: PlaceNames calls it by where it stands in the ship's own box.
// The one checkout that takes a place by name is core\game\screens\fit_plan.h's; CartAsks is the cart in its terms.
// Part of HUD 2's game-free side: no game header, no mutable static (tests\unit\h2_dockplace_test.cpp).
#pragma once
#include "h2_dockbasket.h"

#include <cmath>
#include <string>
#include <vector>

namespace h2dock
{
// the mode: what a place is being chosen for, and the place in hand
struct Choosing
{
    bool on = false;
    std::string key; // the thing (the basket's key: KeyOf)
    int pick = -1;   // the pick it is in the cart, whose place is chosen again; -1 a new one
    int at = 0;      // the place in hand (SpotsFor's order)
};
// a place a thing may go
struct Spot
{
    std::string hp;    // the hardpoint; "" the hold
    std::string holds; // what stands on it once the cart is out (its basket key), "" nothing
    bool carted = false;    // ... put there by the cart: bought, or moved
    bool here = false;      // the thing's own place already, the cart out: choosing it changes nothing
    bool suggested = false; // the one the game would take by itself (mount_rules.h Pick)
    Fit fit = kFits;        // whether it may go there now
    long long need = 0;
    std::string about;      // kNoHoldRoom: whose room is missing (its basket key), "" the thing's own
};

namespace placedetail
{
using basketdetail::Find;
using basketdetail::SameHp;
// what stands on a hardpoint once the cart is out; `pick`: the cart's own that stands there, -1 none
struct Stand
{
    std::string key;
    int pick = -1;
};
inline Stand On(const std::vector<Item>& items, const Basket& b, const std::string& hp)
{
    for (size_t n = 0; n < b.size(); ++n)
        if (b[n].placed && b[n].count > 0 && !b[n].hp.empty() && SameHp(b[n].hp, hp))
            return {b[n].id, static_cast<int>(n)};
    for (const Item& i : items)
        if (i.side == 1 && !i.hp.empty() && SameHp(i.hp, hp) && !Picked(b, i.id)) // (sold, or put somewhere: no longer)
            return {i.id, -1};
    return {};
}
// where the player's own thing, or the cart's pick of one, stands once the cart is out ("" the hold)
inline std::string Where(const std::vector<Item>& items, const Basket& b, const Item& i, int pick)
{
    if (pick >= 0 && pick < static_cast<int>(b.size()) && b[static_cast<size_t>(pick)].placed)
        return b[static_cast<size_t>(pick)].hp;
    return i.side == 1 && !i.hp.empty() && On(items, b, i.hp).key == i.id ? i.hp : std::string();
}
} // namespace placedetail

// The cart with the thing at that place (`hp` "": the hold). What the cart had put there goes to the hold (the player's own thing
// that lies in the hold anyway: out of the cart again); the player's own thing back where it stands: out of the cart
inline Basket PutOn(const std::vector<Item>& items, Basket b, const std::string& key, int pick, const std::string& hp)
{
    using namespace placedetail;
    const Item* i = Find(items, key);
    if (!i)
        return b;
    const bool known = pick >= 0 && pick < static_cast<int>(b.size());
    Pick own = known ? b[static_cast<size_t>(pick)] : Pick{key, 1};
    own.count = 1, own.placed = true, own.hp = hp;
    const bool stays = i->side == 1 && SameHp(i->hp, hp);
    Basket out;
    for (size_t n = 0; n < b.size(); ++n)
    {
        Pick k = b[n];
        if (known && static_cast<int>(n) == pick)
        {
            if (!stays)
                out.push_back(own);
            continue;
        }
        if (!hp.empty() && k.placed && SameHp(k.hp, hp))
        {
            k.hp.clear();
            if (const Item* o = Find(items, k.id); o && o->side == 1 && o->hp.empty())
                continue;
        }
        out.push_back(k);
    }
    if (!known && !stays)
        out.push_back(own);
    return out;
}

// the hardpoints of the ship that take a thing, by name
inline std::vector<std::string> TakesIt(const Ship& ship, const Item& i)
{
    std::vector<std::string> out;
    for (const equiprules::Hp& h : ship.hps)
        if (!i.hpType.empty() && equiprules::Accepts(h, i.hpType))
            out.push_back(h.name);
    std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) { return mountrules::NameCompare(a, b) < 0; });
    return out;
}

// The places of a thing, in the order the hand walks them: the hardpoints by name, then the hold. `pick`: the pick of it in the
// cart whose place is asked again, -1 a new one
inline std::vector<Spot> SpotsFor(const std::vector<Item>& items, const Ship& ship, const Basket& b, const std::string& key, int pick)
{
    using namespace placedetail;
    std::vector<Spot> out;
    const Item* i = Find(items, key);
    if (!i || !OnHardpoint(*i))
        return out;
    const bool stands = i->side == 1 || pick >= 0; // (it has a place already)
    const std::string at = Where(items, b, *i, pick);
    const int was = Unfit(Weigh(items, ship, b));
    std::vector<std::string> taken;
    std::vector<std::string> hps = TakesIt(ship, *i);
    for (const std::string& h : hps)
        if (!On(items, b, h).key.empty() || (std::any_of(ship.mounted.begin(), ship.mounted.end(), [&](const std::string& m) { return SameHp(m, h); }) &&
                                              std::none_of(items.begin(), items.end(), [&](const Item& o) { return o.side == 1 && SameHp(o.hp, h); })))
            taken.push_back(h);
    const std::string best = mountrules::Pick(i->hpType, ship.hps, taken);
    hps.push_back("");
    for (const std::string& h : hps)
    {
        Spot s;
        s.hp = h, s.here = stands && SameHp(at, h);
        if (!h.empty())
        {
            const Stand on = On(items, b, h);
            s.holds = s.here ? std::string() : on.key, s.carted = !s.here && on.pick >= 0;
            s.suggested = !s.here && !best.empty() && SameHp(best, h);
        }
        if (!s.here)
        {
            const Plan p = Weigh(items, ship, PutOn(items, b, key, pick, h));
            if (Unfit(p) > was)
            {
                const Line* bad = nullptr; // (its own line where that is the one, else whoever's room went)
                for (const Line& l : p.lines)
                    if (l.fit != kFits && (!bad || l.id == key))
                        bad = &l;
                s.fit = bad->fit, s.need = bad->need;
                if (bad->fit == kNoHoldRoom)
                    s.about = !bad->about.empty() ? bad->about : bad->id == key && h.empty() ? std::string() : bad->id;
            }
        }
        out.push_back(s);
    }
    return out;
}

// Where the hand starts: a thing on the ship at the hold, one in the cart at its place, any other at the place the game would
// take; that one refused, or none free: the suggested one, else the first that may be chosen (none: the first)
inline int StartAt(const std::vector<Spot>& spots, bool carted, bool mounted)
{
    int at = -1;
    for (int n = 0; n < static_cast<int>(spots.size()); ++n)
        if (const Spot& s = spots[static_cast<size_t>(n)]; carted ? s.here : mounted ? s.hp.empty() : s.suggested)
            at = n;
    if (at >= 0 && spots[static_cast<size_t>(at)].fit == kFits)
        return at;
    for (int n = 0; n < static_cast<int>(spots.size()); ++n)
        if (const Spot& s = spots[static_cast<size_t>(n)]; s.suggested && s.fit == kFits)
            return n;
    for (int n = 0; n < static_cast<int>(spots.size()); ++n)
        if (const Spot& s = spots[static_cast<size_t>(n)]; s.fit == kFits && !s.here)
            return n;
    return std::max(at, 0);
}

// One more of a dealer's thing that goes on a hardpoint: may it go in the cart at all? (`p`: the cart weighed.) Its money, the
// stock, a hardpoint that takes it; with none free, a place it may still be given (a taken one, the hold)
inline Line OneMore(const std::vector<Item>& items, const Ship& ship, const Basket& b, const Plan& p, const Item& i)
{
    Line l;
    l.id = i.id, l.side = i.side, l.count = 1;
    if (i.price < 0)
        return l.fit = i.price == kPriceUnknown ? kNoPrice : kGone, l;
    if (i.refused)
        return l.fit = kRefused, l.need = i.refused, l;
    if (Picked(b, i.id) >= i.most)
        return l.fit = kTooMany, l.need = 1, l;
    if (p.credits < i.price)
        return l.fit = kNeedsMoney, l.need = i.price - p.credits, l;
    const std::vector<std::string> hps = TakesIt(ship, i);
    if (hps.empty())
        return l.fit = kNoHardpoint, l;
    std::vector<std::string> on = ship.mounted;
    for (const Pick& k : b)
        if (k.placed && !k.hp.empty())
            on.push_back(k.hp);
    for (const std::string& h : hps) // (a free one asks for no room: no need to weigh each place)
        if (std::none_of(on.begin(), on.end(), [&](const std::string& m) { return basketdetail::SameHp(m, h); }))
            return l;
    for (const Spot& s : SpotsFor(items, ship, b, i.id, -1))
        if (s.fit == kFits)
            return l;
    return l.fit = kNoHoldRoom, l.need = 1, l;
}

// ---- a hardpoint's name
// where a hardpoint stands in its ship's box: across (right positive) and along (the back positive), each a share of the half
struct Point
{
    std::string hp;
    float x = 0, z = 0;
    int kind = 0; // what it takes (equip_rules.h Slot::rank): a gun's and a torpedo's are never in one list of places
};
// the words of PlaceNames, in this order: the page's own (h2_dockwords.h)
struct PlaceWords
{
    std::wstring left, right, wing, nose, rear, side, middle;
};
// Each hardpoint's name by where it stands: RIGHT WING, NOSE, LEFT, MIDDLE ... Two of one kind that stand alike: a number each, by
// hardpoint name (a freighter's turrets)
inline std::vector<std::pair<std::string, std::wstring>> PlaceNames(std::vector<Point> pts, const PlaceWords& w)
{
    std::sort(pts.begin(), pts.end(), [](const Point& a, const Point& b) { return mountrules::NameCompare(a.hp, b.hp) < 0; });
    std::vector<std::pair<std::string, std::wstring>> out;
    for (const Point& p : pts)
    {
        const std::wstring side = std::fabs(p.x) < 0.12f ? std::wstring() : p.x > 0 ? w.right : w.left;
        const std::wstring end = p.z < -0.3f ? w.nose : p.z > 0.3f ? w.rear : std::wstring();
        out.emplace_back(p.hp, std::fabs(p.x) > 0.45f ? side + L" " + w.wing
                               : !end.empty()         ? (side.empty() ? end : end + L", " + side)
                               : side.empty()         ? w.middle
                                                      : side + L" " + w.side);
    }
    std::vector<std::pair<int, std::wstring>> whole;
    for (size_t n = 0; n < out.size(); ++n)
        whole.emplace_back(pts[n].kind, out[n].second);
    for (size_t n = 0; n < out.size(); ++n)
        if (std::count(whole.begin(), whole.end(), whole[n]) > 1)
            out[n].second += L" " + std::to_wstring(1 + std::count(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(n), whole[n]));
    return out;
}

// ---- the cart for the one checkout (core\game\screens\fit_plan.h Ask, field for field)
enum AskDo : int
{
    kAskBuy = 0,
    kAskSell,
    kAskPut
};
struct CartAsk
{
    int what = kAskBuy;
    uint32_t thing = 0; // the dealer's good, the player's item
    int count = 1;
    std::string hp;     // "" the hold
    int pick = -1;      // the pick of the basket it is
};
// What the one checkout says of a cart the basket's own rule lets go (the checkout weighs what is sent: a launcher's rounds across the
// cart, the game's price, every read). ITS refusal is the cart's verdict: the pick it is about turns red and says why, and the press
// that would be refused is never offered
struct Refusal
{
    bool on = false;
    int pick = -1;     // the pick it is about; -1 the cart as a whole: said on its first line
    Fit fit = kCheckout; // kNeedsMoney, kNoHoldRoom with `need`; else kCheckout: `words` says it
    long long need = 0;
    std::string about; // kNoHoldRoom: the thing that has no room (its basket key), "" the line's own
    std::wstring words;
};
inline Plan Judged(Plan p, const Refusal& r)
{
    if (!r.on || !p.fits || p.lines.empty())
        return p;
    size_t at = 0;
    for (size_t i = 0; i < p.lines.size(); ++i)
        if (p.lines[i].pick == r.pick)
            at = i;
    Line& l = p.lines[at];
    (l.move ? p.moves : l.side ? p.sells : p.buys) -= l.count;
    p.credits -= l.money, p.net -= l.money, p.fits = false; // (it counts for nothing, as Weigh has every line that does not fit)
    l.money = 0, l.hp.clear(), l.hps.clear();
    l.fit = r.fit, l.need = r.need, l.about = r.about == l.id ? std::string() : r.about;
    return p;
}
// A purchase with no place chosen that goes on a hardpoint goes where the game's window would put it, one a hardpoint: on those the
// basket's rule chose for it (`p`, Weigh of the same basket: Line::hps), never into the hold. One whose line has fewer of them than
// its count (it does not fit) leaves the whole cart empty: nothing of it may go
inline std::vector<CartAsk> CartAsks(const std::vector<Item>& items, const Basket& b, const Plan& p)
{
    std::vector<CartAsk> out;
    for (size_t n = 0; n < b.size(); ++n)
    {
        const Pick& k = b[n];
        const Item* i = basketdetail::Find(items, k.id);
        if (!i || k.count <= 0 || k.id.size() <= 1)
            continue;
        const uint32_t thing = static_cast<uint32_t>(strtoul(k.id.c_str() + 1, nullptr, 10));
        if (i->side == 0 && !k.placed && OnHardpoint(*i))
        {
            const Line* l = nullptr;
            for (const Line& x : p.lines)
                l = x.pick == static_cast<int>(n) ? &x : l;
            if (!l || l->fit != kFits || static_cast<int>(l->hps.size()) != k.count)
                return {};
            for (const std::string& hp : l->hps)
                out.push_back({kAskBuy, thing, 1, hp, static_cast<int>(n)});
            continue;
        }
        out.push_back({i->side == 0 ? kAskBuy : k.placed ? kAskPut : kAskSell, thing, k.count, k.placed ? k.hp : std::string(), static_cast<int>(n)});
    }
    return out;
}
} // namespace h2dock
