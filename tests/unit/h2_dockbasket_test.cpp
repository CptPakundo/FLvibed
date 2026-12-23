// The dealers' basket (modules\hud\src\h2_dockbasket.h): one rule says whether it fits, the sales first; a purchase that needs a
// hardpoint takes the one the game would; the confirm goes a call at a time and stops where the game says no.
#include "../../modules/hud/src/h2_dockbasket.h"
#include "game/screens/fit_plan.h"

#include "test.h"

namespace
{
using namespace h2dock;

Item Theirs(const char* id, long long price, float volume, int most, const char* hpType = "", const char* good = "")
{
    Item i;
    i.id = id, i.side = 0, i.price = price, i.volume = volume, i.most = most, i.hpType = hpType, i.good = good;
    return i;
}
Item Yours(const char* id, long long price, float volume, int held, const char* hp = "", const char* good = "")
{
    Item i;
    i.id = id, i.side = 1, i.price = price, i.volume = volume, i.most = held, i.hp = hp, i.good = good;
    return i;
}
Ship Freighter(long long credits)
{
    Ship s;
    s.credits = credits, s.used = 10, s.cap = 20;
    s.hps = {{"HpWeapon01", {"hp_gun_special_1", "hp_gun_special_2"}}, {"HpWeapon02", {"hp_gun_special_1", "hp_gun_special_2"}}};
    s.mounted = {"HpWeapon01"};
    return s;
}

void SalesFirst()
{
    const std::vector<Item> items = {Theirs("t1", 1500, 1, 50), Yours("y1", 1000, 1, 3)};
    const Ship s = Freighter(1000);
    // alone the purchase needs 500 more; with the sale picked too it fits, whatever was picked first
    const Line alone = Try(items, s, {}, "t1", 1);
    CHECK(alone.fit == kNeedsMoney);
    CHECK(alone.need == 500);
    const Plan p = Weigh(items, s, {{"t1", 1}, {"y1", 1}});
    CHECK(p.fits);
    CHECK(p.lines.size() == 2);
    CHECK(p.lines[0].id == "y1"); // the sale goes first
    CHECK(p.credits == 500);
    CHECK(p.net == -500);
    CHECK(p.buys == 1 && p.sells == 1);
    CHECK_NEAR(p.used, 10.0f, 1e-4f);
}
void HoldRoom()
{
    const std::vector<Item> items = {Theirs("ore", 10, 2, 99), Yours("junk", 1, 1, 4)};
    const Ship s = Freighter(100000);
    CHECK(Try(items, s, {}, "ore", 5).fit == kFits);   // 10 of 20 used: room for 5 of volume 2
    const Line six = Try(items, s, {}, "ore", 6);
    CHECK(six.fit == kNoHoldRoom);
    CHECK(six.need == 1);
    CHECK(Try(items, s, {{"junk", 2}}, "ore", 6).fit == kFits); // the sale's room counts for it
    CHECK(Try(items, s, {}, "ore", 100).fit == kTooMany);       // more than the dealer has
}
void Hardpoints()
{
    const std::vector<Item> items = {Theirs("gun", 100, 0, 5, "hp_gun_special_2"), Yours("old", 50, 0, 1, "HpWeapon01")};
    const Ship s = Freighter(10000);
    const Line one = Try(items, s, {}, "gun", 1);
    CHECK(one.fit == kFits);
    CHECK(one.hp == "HpWeapon02"); // the free one, the game's choice
    CHECK(Try(items, s, {}, "gun", 2).fit == kNoHardpoint);
    const Plan swap = Weigh(items, s, {{"gun", 2}, {"old", 1}}); // the sale frees its hardpoint: two fit
    CHECK(swap.fits);
    // the order of the one checkout's calls: the sale first, then the two guns, each on a hardpoint of its own
    CHECK(swap.lines.size() == 2);
    if (swap.lines.size() == 2)
        CHECK(swap.lines[0].id == "old" && swap.lines[1].id == "gun" && swap.lines[1].hps.size() == 2);
}
void BothWaysAndStops()
{
    const std::vector<Item> items = {Theirs("t_ore", 10, 1, 99, "", "ore"), Yours("y_ore", 10, 1, 5, "", "ore"), Theirs("t2", 10, 1, 99)};
    const Ship s = Freighter(1000);
    CHECK(Try(items, s, {{"y_ore", 2}}, "t_ore", 1).fit == kBothWays);
    CHECK(!Weigh(items, s, {{"y_ore", 2}, {"t_ore", 1}}).fits); // a basket that does not fit is never checked out (h2_dockdealer.cpp Do)
    Ship poor = s;
    poor.credits = 5;
    const Plan p = Weigh(items, poor, {{"t2", 3}});
    CHECK(!p.fits && p.lines.size() == 1 && p.lines[0].fit == kNeedsMoney);
}
// the one checkout's answer: it waits up to its limit; the game's list come to it ends it; none within the limit may have gone.
// Either end empties the basket it was sent from, so a cart sent is never sent twice (what the call-a-step route's "no answer" was)
void NoAnswerMayHaveGone()
{
    Basket b = {{"t2", 3}, {"y_ore", 2}};
    CHECK(CheckoutAnswer(false, 1000 + 5000, 1000, 5000, b) == Answer::kWaits && b.size() == 2); // (the limit itself still waits)
    CHECK(CheckoutAnswer(false, 1000 + 5001, 1000, 5000, b) == Answer::kMayHaveGone && b.empty());
    b = {{"t2", 3}};
    CHECK(CheckoutAnswer(true, 1001, 1000, 5000, b) == Answer::kDone && b.empty());
    b = {{"t2", 3}};
    CHECK(CheckoutAnswer(false, 999, 0xFFFFFF00u, 5000, b) == Answer::kWaits && b.size() == 1); // (the clock wrapped meanwhile)
}
// a gun is mounted or refused, never sent to the hold (docs\game\bases.md:378-380, reason 8); one the producer gave no
// hpType fails closed; the game's own refusals of a row (the level, the standing) refuse it whatever the basket
void NeverToTheHold()
{
    Item bare = Theirs("gun_bare", 100, 1, 5); // (hardpoint, but its type never set: a producer's gap)
    bare.hardpoint = true;
    const std::vector<Item> items = {bare, Theirs("gun", 100, 1, 5, "hp_gun_special_2"), Theirs("t2", 10, 1, 99)};
    Ship s = Freighter(100000); // 10 of 20 used: room in the hold for any of them
    const Plan gap = Weigh(items, s, {{"gun_bare", 1}});
    CHECK(!gap.fits);
    CHECK(gap.lines.size() == 1 && gap.lines[0].fit == kNoHardpoint && gap.lines[0].hp.empty());
    CHECK_NEAR(gap.used, 10.0f, 1e-4f);
    CHECK(gap.credits == 100000 && gap.buys == 0);
    s.mounted = {"HpWeapon01", "HpWeapon02"}; // both taken: the typed gun is refused too, the hold not asked
    const Plan full = Weigh(items, s, {{"gun", 1}});
    CHECK(!full.fits && full.lines[0].fit == kNoHardpoint);
    CHECK_NEAR(full.used, 10.0f, 1e-4f);
    std::vector<Item> ranked = items;
    ranked[2].refused = 5; // the level (bases.md:378): refused with the money and the room there
    const Line level = Try(ranked, s, {}, "t2", 1);
    CHECK(level.fit == kRefused && level.need == 5 && level.money == 0);
    std::vector<Item> unknown = items;
    unknown[2].price = kPriceUnknown; // the game's price function not asked (dealers.cpp BuyPrice): its own reason, nothing spent
    const Line noPrice = Try(unknown, s, {}, "t2", 1);
    CHECK(noPrice.fit == kNoPrice && noPrice.money == 0 && Weigh(unknown, s, {{"t2", 1}}).credits == 100000);
}
// a used item's sale is reckoned as the game does, truncated after the multiplication (dealers.cpp Credit, by the one
// screens::SaleCredit both use); the most of a row is the largest count the one rule lets go with the rest of the basket; a pick
// opens like the game's window (the maintainer, 12 Dec 2026 04:10): a purchase on one, a sale on the whole stack held
void MoneyAndMost()
{
    Item used = Yours("y_used", 0, 1, 3);
    used.unit = 1000 * 0.3f + 0.499999f, used.health = 0.6f, used.used = true;
    CHECK(Money(used, 1) == static_cast<int>(used.unit * 0.6f));
    CHECK(Money(used, 3) == static_cast<int>(used.unit * (0.6f * 3.0f)));
    CHECK(Money(used, 3) == 540); // 300.499999 x 1.8 = 540.9: truncated; three times one (180) would be 540 too, so:
    CHECK(screens::SaleCredit(300.499999f, 0.6f, true, 7) == 1262); // 300.5 x 4.2 = 1262.1; 7 x int(180.3) = 1260
    Item fresh = Yours("y_new", 0, 1, 7);
    fresh.unit = 33.3f; // not used: unit x count, truncated once
    CHECK(Money(fresh, 7) == 233 && Money(fresh, 7) != 7 * Money(fresh, 1));
    const std::vector<Item> items = {Theirs("ore", 10, 2, 99), used};
    const Ship s = Freighter(100000); // 10 of 20 used: five of volume 2
    CHECK(Most(items, s, {}, "ore") == 5);
    CHECK(Most(items, s, {{"y_used", 3}}, "ore") == 6); // the sale's room counts
    CHECK(FirstPick(items[0]) == 1); // a purchase: one, whatever the stock (99)
    CHECK(FirstPick(used) == 3);     // a sale: the whole stack held
    Item none = Yours("y_none", 10, 1, 0);
    CHECK(FirstPick(none) == 1);     // (a stack the game counts as none: one, as InvSelectRow's "1 with none")
    CHECK(KeyOf(0, "5") != KeyOf(1, "5")); // a good's id and an item's never meet
}
// an internal item goes on alone once a cart, the first of its kind; the second of that kind needs the hold: the page's rule and
// the one checkout's (core\game\screens\fit_plan.h Make) say the same of a full hold
void AloneOnce()
{
    Item b = Theirs("t_bat", 10, 1, 9), c = Theirs("t_bat2", 10, 1, 9);
    b.mountsAlone = c.mountsAlone = true, b.kind = c.kind = 7;
    Ship s = Freighter(1000);
    s.used = s.cap; // (no room left)
    fitplan::Facts m;
    m.ok = true, m.credits = 1000, m.used = 20, m.cap = 20;
    fitplan::Offer o;
    o.good = o.arch = 0x400, o.alone = true, o.kind = 7, o.price = 10, o.most = 9, o.volume = 1;
    fitplan::Offer o2 = o;
    o2.good = o2.arch = 0x401;
    m.offers = {o, o2};
    const std::vector<fitplan::Ask> asks = {{fitplan::Do::kBuy, 0x400, 1, ""}, {fitplan::Do::kBuy, 0x401, 1, ""}};
    const Plan same = Weigh({b, c}, s, {{"t_bat", 1}, {"t_bat2", 1}});
    const fitplan::Plan made = fitplan::Make(m, asks);
    CHECK(same.lines.size() == 2 && same.lines[0].fit == kFits && same.lines[1].fit == kNoHoldRoom);
    CHECK(made.no == fitplan::kNoRoom && made.ask == 1);
    c.kind = 8, m.offers[1].kind = 8; // another kind: both go on alone, on both sides
    CHECK(Weigh({b, c}, s, {{"t_bat", 1}, {"t_bat2", 1}}).fits && fitplan::Make(m, asks).no == fitplan::kGo);
}
// the hold exactly full and one past it: the page and the checkout count the units one way (mountrules::Units, the window's
// ftol(room / volume)), so a cart the page says fits is the cart the checkout takes, and a sliver short is a unit fewer on both
void ExactlyFull()
{
    Item ore = Theirs("t_ore", 10, 2, 99);
    Ship s = Freighter(1000); // (10 of 20 used: 5 of volume 2)
    fitplan::Facts m;
    m.ok = true, m.credits = 1000, m.used = 10, m.cap = 20;
    fitplan::Offer o;
    o.good = o.arch = 0x500, o.price = 10, o.most = 99, o.volume = 2;
    m.offers = {o};
    const auto make = [&m](int n) { return fitplan::Make(m, {{fitplan::Do::kBuy, 0x500, n, ""}}).no; };
    CHECK(Weigh({ore}, s, {{"t_ore", 5}}).fits && make(5) == fitplan::kGo);
    CHECK(!Weigh({ore}, s, {{"t_ore", 6}}).fits && make(6) == fitplan::kNoRoom);
    CHECK(Most({ore}, s, {}, "t_ore") == 5);
    s.used = m.used = 10.001f; // (a sliver short of 5: the game's count is 4, on both sides)
    CHECK(!Weigh({ore}, s, {{"t_ore", 5}}).fits && make(5) == fitplan::kNoRoom);
    CHECK(Weigh({ore}, s, {{"t_ore", 4}}).fits && make(4) == fitplan::kGo);
    CHECK(Most({ore}, s, {}, "t_ore") == 4);
}
} // namespace

void Test_h2_dockbasket()
{
    ExactlyFull();
    AloneOnce();
    MoneyAndMost();
    SalesFirst();
    HoldRoom();
    Hardpoints();
    BothWaysAndStops();
    NoAnswerMayHaveGone();
    NeverToTheHold();
}
