// core\game\screens\fit_plan.h (pure): a checkout with named hardpoints - its calls in their order and its refusals. In the game:
// tests\game\fit_checkout.py.
#include "test.h"

#include "game/screens/fit_plan.h"

using namespace fitplan;

namespace
{
constexpr uint32_t kGun = 0x100, kBetter = 0x200, kMissile = 0x300, kRound = 0x301, kBattery = 0x400;
equiprules::Hp H(const char* name, const char* type)
{
    equiprules::Hp h;
    h.name = name, h.types = {type};
    return h;
}
Held Item(uint16_t id, const char* hp, float volume = 0)
{
    Held h;
    h.id = id, h.arch = kGun, h.hp = hp, h.type = "hp_gun_special_1", h.mounted = *hp != 0, h.weapon = h.fires = true, h.volume = volume, h.unit = 150;
    return h;
}
Offer Good(uint32_t good, int price, float volume = 0)
{
    Offer o;
    o.good = o.arch = good, o.type = "hp_gun_special_1", o.hardpoint = o.fires = true, o.price = price, o.most = 100, o.volume = volume;
    return o;
}
// three guns' hardpoints, 01 (group 0) and 02 (group 1) taken, a gun in the hold; 1000 credits, 20 of hold
Facts Ship()
{
    Facts f;
    f.ok = true, f.credits = 1000, f.cap = 20;
    f.hps = {H("hpweapon01", "hp_gun_special_1"), H("hpweapon02", "hp_gun_special_1"), H("hpweapon03", "hp_gun_special_1"), H("hpthruster01", "hp_thruster")};
    f.held = {Item(1, "HpWeapon01"), Item(2, "HpWeapon02"), Item(3, "")};
    f.held[0].groups = {0}, f.held[1].groups = {1};
    f.offers = {Good(kGun, 500), Good(kBetter, 800)};
    return f;
}
Ask Buy(uint32_t good, const char* hp = "", int n = 1) { return {Do::kBuy, good, n, hp}; }
Ask Put(uint16_t id, const char* hp = "") { return {Do::kPut, id, 1, hp}; }
Ask Sell(uint16_t id) { return {Do::kSell, id, 1, ""}; }
std::string Calls(const Plan& p)
{
    static const char* const k[] = {"sell", "off", "on", "buyon", "buyalone", "buyhold"};
    std::string s;
    for (const Step& t : p.steps)
        s += std::string(s.empty() ? "" : " ") + k[static_cast<int>(t.call)] + (t.id ? std::to_string(t.id) : "") + (t.hp.empty() ? "" : "@" + t.hp);
    return s;
}
bool Refuses(const Facts& f, const std::vector<Ask>& a, No no, int ask)
{
    const Plan p = Make(f, a);
    return p.no == no && p.ask == ask && p.steps.empty();
}
} // namespace

void Test_fit_plan()
{
    const Facts f = Ship();
    // the six cases
    Plan p = Make(f, {Buy(kGun, "hpweapon03")});
    CHECK(!p.no && Calls(p) == "buyon@hpweapon03" && p.credits == 500 && p.steps[0].groups.empty() && !p.steps[0].keepGroups);
    p = Make(f, {Buy(kBetter, "hpweapon02")}); // the old gun to the hold, its group to the new one
    CHECK(!p.no && Calls(p) == "off2 buyon@hpweapon02" && p.steps[1].groups == std::vector<int>{1} && p.credits == 200);
    p = Make(f, {Buy(kGun)}); // into the hold with a hardpoint free
    CHECK(!p.no && Calls(p) == "buyhold" && p.after.back().arch == kGun);
    CHECK(Calls(Make(f, {Put(3, "hpweapon03")})) == "on3@hpweapon03");
    p = Make(f, {Put(2, "hpweapon03")}); // moved: its groups go along
    CHECK(Calls(p) == "on2@hpweapon03" && p.steps[0].keepGroups && p.steps[0].groups == std::vector<int>{1} && p.steps[0].from == "HpWeapon02");
    CHECK(Calls(Make(f, {Put(1)})) == "off1");
    // where it stands already: nothing to do; two that change places; a chain goes from its free end
    CHECK(Calls(Make(f, {Put(1, "hpweapon01")})).empty());
    CHECK(Calls(Make(f, {Put(1, "hpweapon02"), Put(2, "hpweapon01")})) == "off1 on2@hpweapon01 on1@hpweapon02");
    CHECK(Calls(Make(f, {Put(1, "hpweapon02"), Put(2, "hpweapon03")})) == "on2@hpweapon03 on1@hpweapon02");
    // a sale first, and its money and hardpoint serve the purchase
    Facts poor = f;
    poor.credits = 400;
    p = Make(poor, {Buy(kGun, "hpweapon01"), Sell(1)});
    CHECK(!p.no && Calls(p) == "sell1 buyon@hpweapon01" && p.credits == 50);
    // what the list must come to
    CHECK(SameRows(Make(f, {Put(1, "hpweapon03")}).after, {{kGun, "hpweapon03", true, 1}, {kGun, "hpweapon02", true, 1}, {kGun, "", false, 1}}));

    // the refusals, each with nothing to send
    CHECK(Refuses(poor, {Buy(kGun)}, kNoMoney, 0) && Make(poor, {Buy(kGun)}).need == 100);
    CHECK(Refuses(f, {Buy(kGun), Buy(kBetter)}, kNoMoney, 1));
    CHECK(Refuses(f, {Buy(kGun, "hpthruster01")}, kWrongType, 0) && Refuses(f, {Put(1, "hpthruster01")}, kWrongType, 0));
    CHECK(Refuses(f, {Buy(kGun, "hpweapon09")}, kNoSuchPlace, 0));
    CHECK(Refuses(f, {Buy(kGun, "hpweapon03"), Put(3, "HpWeapon03")}, kPlaceAsked, 1));
    CHECK(Refuses(f, {Put(1), Sell(1)}, kTwice, 1) && Refuses(f, {Put(9)}, kGone, 0) && Refuses(f, {Buy(7)}, kGone, 0));
    CHECK(Refuses(f, {Buy(kGun, "hpweapon03", 2)}, kTooMany, 0) && Refuses(Facts(), {Buy(kGun)}, kNotReady, -1));
    Facts low = f;
    low.offers[1].refused = 5;
    CHECK(Refuses(low, {Buy(kBetter)}, kRefused, 0) && Make(low, {Buy(kBetter)}).need == 5);
    // a cart that fitted when it was put together and no longer does at its checkout (the credits went meanwhile): the one checkout
    // weighs the game's facts of that frame (fit_direct.cpp Checkout: Weigh, Read), so the whole of it is refused there and nothing of
    // it is sent - not the sale before the purchase that no longer fits either (the call-a-step route's "stopped before its call")
    const std::vector<Ask> cart = {Sell(1), Buy(kGun, "hpweapon03")};
    CHECK(!Make(f, cart).no);
    Facts spent = f;
    spent.credits = 0;
    CHECK(Refuses(spent, cart, kNoMoney, 1));
    // ... and the hold: a gun to the hold that had room when it was picked and has none at the checkout
    Facts roomy = f;
    roomy.offers[0].volume = 5, roomy.used = 10;
    CHECK(!Make(roomy, {Buy(kGun)}).no);
    Facts fuller = roomy;
    fuller.used = 18;
    CHECK(Refuses(fuller, {Buy(kGun)}, kNoRoom, 0) && Make(fuller, {Buy(kGun)}).need == 3);
    fuller.credits = 400; // (neither: the money is said first, as the game and the page's own rule say it)
    CHECK(Refuses(fuller, {Buy(kGun)}, kNoMoney, 0) && Make(fuller, {Buy(kGun)}).need == 100);

    // the hold: a gun that comes off needs its room (equal passes), and the one that goes up leaves its own first
    Facts full = f;
    full.held = {Item(1, "HpWeapon01", 10), Item(2, "HpWeapon02", 10), Item(3, "", 15)};
    full.used = 15;
    p = Make(full, {Buy(kGun, "hpweapon01")});
    CHECK(p.no == kNoRoom && p.item == 1 && p.need == 5);
    CHECK(Calls(Make(full, {Put(3, "hpweapon01")})) == "off1 on3@hpweapon01" && Make(full, {Put(3, "hpweapon01")}).used == 10);
    full.used = 10;
    CHECK(!Make(full, {Put(1)}).no && Refuses(full, {Put(1), Put(2)}, kNoRoom, 1));

    // a launcher's rounds: paid and delivered, two launchers of one round together no more than a ship may carry
    Facts m = f;
    Offer o = Good(kMissile, 500);
    o.fires = false, o.rounds.arch = kRound, o.rounds.free = 10, o.rounds.price = 20, o.rounds.stock = 1000, o.rounds.most = 50, o.rounds.held = 35;
    m.offers = {o}, m.credits = 5000;
    p = Make(m, {Buy(kMissile, "hpweapon03"), Buy(kMissile)});
    CHECK(!p.no && p.steps[0].roundsGiven == 10 && p.steps[1].roundsGiven == 5 && p.credits == 5000 - 700 - 600);
    // ... with volumes, as the game prices and delivers them (dealers.cpp BuyPrice = DealerPrice 0x47F040, docs\game\bases.md:354:
    // the price counts the rounds the hold has room for after the launcher, mounted or not; FreeRounds 0x47ED0A-0x47EE48: GFGoodBuy
    // takes all the base has, the hold and MAX_PLAYER_AMMO trim the delivery). A hold of 20 with 15 used, the launcher 2, a round 0.5:
    // priced (20 - 15 - 2) / 0.5 = 6 rounds either way, BuyPrice 500 + 6 x 20 = 620
    Facts v = f;
    Offer lv = Good(kMissile, 500, 2);
    lv.fires = false, lv.rounds = o.rounds, lv.rounds.volume = 0.5f;
    v.offers = {lv}, v.credits = 5000, v.used = 15;
    p = Make(v, {Buy(kMissile, "hpweapon03")}); // mounted: the launcher takes no room, the delivery 5 / 0.5 = 10
    CHECK(!p.no && p.steps.size() == 1 && p.steps[0].roundsBought == 10 && p.steps[0].roundsGiven == 10 && p.credits == 5000 - 620);
    CHECK_NEAR(p.used, 20.0f, 1e-4f);
    p = Make(v, {Buy(kMissile)}); // to the hold: the launcher's 2 first, the delivery 3 / 0.5 = 6
    CHECK(!p.no && p.steps.size() == 1 && p.steps[0].roundsBought == 10 && p.steps[0].roundsGiven == 6 && p.credits == 5000 - 620);
    CHECK_NEAR(p.used, 20.0f, 1e-4f);
    // one alone now, as the checkout holds it against the game's DealerPrice (fit_direct.cpp Read): the same 620; 35 held of 50
    // with an empty hold: the 10 free rounds capped at 15 more, none at the hold (no volume): 500 + 10 x 20
    CHECK(OnePrice(lv, 20, 15) == 620 && OnePrice(o, 20, 0) == 700 && RoundsPriced(lv, 20, 19, 0, 0) == 0);
    // the edge seen on the bench (lane dealerprice, 18 Dec 2026): hold 15 of 20, a launcher 2, a round 0.3: the game priced 725 (9 of
    // its 10 rounds at 25: its divide 3 / 0.3 truncated to 9), a float quotient here may give 10. The game's count stands: charged 725,
    // 9 delivered into the hold, 10 bought from the base (GFGoodBuy: all the base has)
    Facts edge = f;
    Offer jv = Good(kMissile, 500, 2);
    jv.fires = false, jv.rounds.arch = kRound, jv.rounds.free = 10, jv.rounds.price = 25, jv.rounds.stock = 1000, jv.rounds.most = 50, jv.rounds.held = 0;
    jv.rounds.volume = 0.3f, jv.game = 725;
    edge.offers = {jv}, edge.credits = 5000, edge.used = 15;
    CHECK(GameRounds(jv) == 9 && PricedAsGame(jv, 20, 15));
    p = Make(edge, {Buy(kMissile)});
    CHECK(!p.no && p.steps.size() == 1 && p.credits == 5000 - 725 && p.steps[0].roundsGiven == 9 && p.steps[0].roundsBought == 10);
    Offer odd = jv;
    odd.game = 730; // (no whole count of rounds: a price by another rule, which the cart cannot follow)
    CHECK(GameRounds(odd) < 0 && !PricedAsGame(odd, 20, 15) && !PricedAsGame(Good(kGun, 500), 20, 15));
    // ammunition bought by itself and a launcher's free rounds of it in one cart, MAX_PLAYER_AMMO 50 with 35 held: 15 more at most
    Facts a = f;
    Offer ammo = Good(kRound, 20);
    ammo.type.clear(), ammo.hardpoint = ammo.fires = false, ammo.most = 15; // (dealers.cpp Carry: 50 - 35)
    a.offers = {o, ammo}, a.credits = 5000;
    p = Make(a, {Buy(kMissile, "hpweapon03"), Buy(kRound, "", 5)}); // the launcher's 10, then 5: 15
    CHECK(!p.no && p.steps[0].roundsGiven == 10 && p.steps[1].count == 5);
    CHECK(Refuses(a, {Buy(kMissile, "hpweapon03"), Buy(kRound, "", 6)}, kTooMany, 1)); // 16: past it, as the window refuses it
    p = Make(a, {Buy(kRound, "", 10), Buy(kMissile, "hpweapon03")}); // the stack first: the rounds trimmed to the 5 left, 5 paid
    CHECK(!p.no && p.steps[1].roundsGiven == 5 && p.credits == 5000 - 200 - 500 - 5 * 20);
    // an internal item alone of its type goes on by itself
    Offer b = Good(kBattery, 10);
    b.type.clear(), b.hardpoint = b.fires = false, b.alone = true;
    m.offers = {b};
    CHECK(Calls(Make(m, {Buy(kBattery)})) == "buyalone" && Calls(Make(m, {Buy(kBattery, "", 3)})) == "buyhold");
    // ... once a list: the second of its kind (the same good asked twice, or another good of that type) goes to the hold
    Offer c = b;
    c.good = c.arch = kBattery + 1;
    b.kind = c.kind = 7;
    m.offers = {b, c};
    CHECK(Calls(Make(m, {Buy(kBattery), Buy(kBattery + 1)})) == "buyalone buyhold" && Calls(Make(m, {Buy(kBattery), Buy(kBattery)})) == "buyalone buyhold");
    c.kind = 8;
    m.offers = {b, c};
    CHECK(Calls(Make(m, {Buy(kBattery), Buy(kBattery + 1)})) == "buyalone buyalone");
}
