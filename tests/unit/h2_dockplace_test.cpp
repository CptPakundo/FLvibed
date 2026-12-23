// Where a thing goes, chosen by the player (modules\hud\src\h2_dockplace.h, h2_dockhand.h Where, PlaceStep, Take; the maintainer,
// 17 Dec 2026, OW 2014, 2015, 2025): the places and what each does, the one the hand starts on, the presses of the design's table
// for a purchase, a thing of the hold, a mounted one and one in the cart, what is refused, and the page's rows as the cart leaves them.
// The ship is the Defender's guns (li_elite, shiparch.ini hp_type: 01 and 02 up to class 4, 03-05 up to class 3), its names those of
// its model's own points; the freighter's turrets ku_freighter's.
#include "../../modules/hud/src/h2_dockhand.h"

#include "test.h"

namespace
{
using namespace h2dock;
constexpr float kFrame = 1 / 60.0f;

std::vector<std::string> Classes(const char* family, int most)
{
    std::vector<std::string> out;
    for (int c = most; c > 0; --c)
        out.push_back(std::string(family) + std::to_string(c));
    return out;
}
std::shared_ptr<Words> TheWords()
{
    auto w = std::make_shared<Words>();
    w->Read([](uint32_t) { return std::wstring(); }, [](const std::wstring& s) { return s; });
    return w;
}
PlaceWords Where3(const Words& w) { return {w[kWLeft], w[kWRight], w[kWWing], w[kWNose], w[kWRear], w[kWSide], w[kWMiddle]}; }
// A shop at that ship: guns on 01, 03 and 05, one in the hold; the dealer: a gun, a mine launcher (one hardpoint), ammunition, a turret
// nothing takes. `volume`: each gun's; `used` of 30
struct Shop
{
    Facts f;
    Hand h;
    void Add(int side, const char* id, long long price, float volume, int most, const std::string& type, const std::string& hp = "")
    {
        Good g;
        g.id = id, g.name = std::wstring(id, id + strlen(id)), g.price = price, g.count = side == kYours ? most : 0, g.hp = hp, g.mounted = !hp.empty();
        Item i;
        i.id = KeyOf(side, id), i.side = side, i.price = price, i.volume = volume, i.most = most, i.hpType = type, i.hp = hp, i.hardpoint = !type.empty();
        f.items.push_back(i), f.named.push_back(g);
        if (!hp.empty())
            f.ship.mounted.push_back(hp);
        if (side == kTheirs)
            f.goods[kTheirs].push_back(g);
        else if (hp.empty())
            f.own.push_back(g);
        else
            for (Good& e : f.own)
                if (e.hp == hp)
                    e = g;
    }
    explicit Shop(float volume = 0, float used = 0)
    {
        f.page = kEquipment, f.words = TheWords();
        f.ship.credits = 10000, f.ship.cap = 30, f.ship.used = used, f.cap = 30, f.used = static_cast<int>(used);
        for (int n = 1; n <= 5; ++n)
            f.ship.hps.push_back({"hpweapon0" + std::to_string(n), Classes("hp_gun_special_", n < 3 ? 4 : 3)});
        f.ship.hps.push_back({"hpmine01", {"hp_mine_dropper"}});
        for (const equiprules::Hp& p : f.ship.hps)
        {
            Good e;
            e.hp = p.name, f.own.push_back(e);
        }
        f.names = PlaceNames({{"hpweapon01", 0.128f, -0.585f}, {"hpweapon02", -0.139f, -0.585f}, {"hpweapon03", 0.72f, 0.52f}, {"hpweapon04", -0.725f, 0.523f},
                              {"hpweapon05", -0.006f, -0.588f}, {"hpmine01", -0.404f, 0.835f, 7}},
                             Where3(*f.words));
        const std::string gun = "hp_gun_special_1";
        Add(kTheirs, "1", 500, volume, 5, gun), Add(kTheirs, "2", 300, 0, 5, "hp_mine_dropper"), Add(kTheirs, "3", 10, 0, 50, "");
        Add(kTheirs, "4", 700, volume, 5, "hp_turret_special_1");
        Add(kYours, "11", 150, volume, 1, gun, "hpweapon01"), Add(kYours, "13", 150, volume, 1, gun, "hpweapon03"), Add(kYours, "15", 150, volume, 1, gun, "hpweapon05");
        Add(kYours, "20", 150, volume, 1, gun);
        Again();
    }
    void Again() // (h2_dock.cpp Update after a press)
    {
        const std::vector<Good>& l = f.goods[h.side];
        const std::string was = h.row[h.side] < static_cast<int>(l.size()) ? l[static_cast<size_t>(h.row[h.side])].id : "";
        auto hand = [&] { f.side = h.side, f.row = h.row[h.side], f.basket = h.basket, f.choose = h.place, f.whole = h.whole; };
        hand(), CartRows(f), Settle(h, f, was), hand(), BasketCard(f);
    }
    std::vector<h2::Window> Windows() const
    {
        std::vector<h2::Window> w;
        Describe(f, w);
        return w;
    }
    void Do(const Ins& in) { Step(h, f, Windows(), in, kFrame, false), Again(), Step(h, f, Windows(), Ins(), kFrame, false), Again(); }
    void Press(Input i, int times = 1)
    {
        for (; times > 0; --times)
        {
            Ins in;
            in.held = Bit(i), Do(in);
        }
    }
    void Click(int part, int at, int index, bool right = false)
    {
        Ins in;
        in.at = {0, part, at, index}, (right ? in.rightClick : in.click) = true, Do(in);
    }
    std::string At() const { return h.place.on && h.place.at < static_cast<int>(f.spots.size()) ? f.spots[static_cast<size_t>(h.place.at)].hp : "?"; }
    std::wstring Act(const char* id) const // a prompt's word, "" not there
    {
        for (const h2::Window& w : Windows())
            for (const h2::WinAct& a : w.id == "prompts" ? w.acts : std::vector<h2::WinAct>())
                if (a.id == id)
                    return a.word;
        return {};
    }
    const h2::WinRow Row(int list, int n) const { return Windows()[0].lists[static_cast<size_t>(list)].rows[static_cast<size_t>(n)]; }
};

// each place: what it would do, the game's own choice (mount_rules.h Pick: the last of the lowest class still free), the hold last
void ThePlaces()
{
    Shop s;
    const std::vector<Spot> p = SpotsFor(s.f.items, s.f.ship, {}, "t1", -1);
    CHECK(p.size() == 6 && p.back().hp.empty());
    CHECK(p[0].holds == "y11" && p[1].holds.empty() && p[2].holds == "y13" && p[3].holds.empty() && p[4].holds == "y15");
    int suggested = 0;
    for (const Spot& q : p)
    {
        CHECK(q.fit == kFits && !q.here && !q.carted);
        suggested += q.suggested;
    }
    const std::string own = mountrules::Pick("hp_gun_special_1", s.f.ship.hps, s.f.ship.mounted);
    CHECK(suggested == 1 && p[static_cast<size_t>(StartAt(p, false, false))].hp == own);
    CHECK(SpotsFor(s.f.items, s.f.ship, {}, "t4", -1).size() == 1 && TakesIt(s.f.ship, s.f.items[3]).empty()); // (nothing takes it)
    CHECK(SpotsFor(s.f.items, s.f.ship, {}, "t3", -1).empty());                                                  // (ammunition: no place)
}
// the design's table, a purchase: onto the suggested, another, a taken hardpoint, into the hold; a second one
void Bought()
{
    Shop s;
    CHECK(s.Act("pick") == L"ADD TO CART" && s.Act("take").empty());
    s.Press(kInTrade);
    CHECK(s.h.place.on && s.h.basket.empty() && s.Act("confirm") == L"CONFIRM" && s.Act("close") == L"CLOSE" && s.Act("pick").empty());
    CHECK(s.Windows()[0].lists[0].title.s == L"SELECT HARDPOINT" && s.Row(1, 0).marks & h2::kMarkPlacing);
    const std::string first = s.At();
    s.Press(kInTrade);
    CHECK(!s.h.place.on && s.h.basket.size() == 1 && s.h.basket[0].placed && s.h.basket[0].hp == first);
    CHECK(s.Act("take") == L"REMOVE" && s.Act("go") == L"CHECKOUT");
    s.Press(kInTrade), s.Press(kInUp, 9); // the next: onto 01, which a gun stands on
    CHECK(s.At() == "hpweapon01" && s.Row(0, 0).sub.s == L"REPLACES 11" && s.Row(0, 0).name.s == L"NOSE, RIGHT");
    s.Press(kInTrade);
    CHECK(Picked(s.h.basket, "t1") == 2 && s.f.plan.down.size() == 1 && s.f.plan.down[0] == "y11");
    s.Press(kInTrade), s.Press(kInDown, 9); // and one into the hold, the last of the list: not mounted
    CHECK(s.At().empty() && s.Row(0, 5).sub.s == L"NOT MOUNTED \xB7 ROOM 30");
    s.Press(kInTrade);
    CHECK(s.h.basket.size() == 3 && s.h.basket[2].placed && s.h.basket[2].hp.empty() && s.f.plan.buys == 3 && s.f.plan.credits == 8500);
    s.Press(kInTrade), s.Press(kInUp, 9); // what the cart put there is said
    CHECK(s.Row(0, 0).sub.s == L"REPLACES IN CART 1");
    s.Press(kInClose); // B: nothing changed
    CHECK(!s.h.place.on && s.h.basket.size() == 3);
    s.Press(kInTake, 3); // X: the last one first, until none is left
    CHECK(s.h.basket.empty());
}
// the player's own: from the hold onto a hardpoint, a mounted one to the hold (the hand starts there) or to another hardpoint, sold, taken back
void Own()
{
    Shop s;
    s.Press(kInYours);
    CHECK(s.h.side == kYours && s.Act("pick") == L"MOVE" && s.Act("take") == L"SELL");
    s.Press(kInTrade);
    CHECK(s.h.place.on && s.At().empty() && s.Row(0, 0).sub.s == L"STAYS HERE" && s.Row(0, 0).marks & h2::kMarkPlacing);
    s.Press(kInTrade);
    CHECK(s.h.basket.size() == 1 && s.f.plan.moves == 1 && s.f.plan.net == 0 && s.Act("take") == L"REMOVE"); // (a planned move: undone, not sold)
    CHECK(s.f.goods[kYours][static_cast<size_t>(s.h.row[kYours])].id == "11"); // (the hand stays on it, in the hold's rows)
    s.Press(kInTake);
    CHECK(s.h.basket.empty() && s.h.row[kYours] == 0);
    s.Press(kInTrade), s.Press(kInUp, 9), s.Press(kInTrade); // where it stands: nothing changed
    CHECK(s.h.basket.empty() && !s.h.place.on);
    s.Press(kInTrade), s.Press(kInUp, 9), s.Press(kInDown), s.Press(kInTrade); // to 02
    CHECK(s.h.basket.size() == 1 && s.h.basket[0].hp == "hpweapon02" && s.f.plan.down.empty() && s.h.row[kYours] == 1);
    s.Press(kInTake), s.Press(kInTake);
    CHECK(s.h.basket.size() == 1 && !s.h.basket[0].placed && s.f.plan.sells == 1 && s.Act("pick").empty()); // sold: no MOVE until it is taken back
    s.Press(kInTrade);
    CHECK(!s.h.place.on);
    s.Press(kInTake);
    CHECK(s.h.basket.empty());
    s.Press(kInDown, 9); // the one in the hold
    s.Press(kInTrade);
    CHECK(s.h.place.on && s.At() == mountrules::Pick("hp_gun_special_1", s.f.ship.hps, s.f.ship.mounted));
    s.Press(kInTrade);
    CHECK(s.f.plan.moves == 1 && s.f.plan.fits);
}
// a thing in the cart: its place asked again from its row of YOUR SHIP, the hand on the place it has; what it pushes out; out again
void Carted()
{
    Shop s;
    s.Press(kInTrade), s.Press(kInUp, 9), s.Press(kInTrade); // a purchase onto 01
    s.Press(kInYours);
    CHECK(s.h.row[kYours] == 0 && s.f.goods[kYours][0].key == "t1" && s.Act("pick") == L"MOVE" && s.Act("take") == L"REMOVE");
    s.Press(kInTrade);
    CHECK(s.h.place.on && s.At() == "hpweapon01" && s.h.place.pick == 0);
    s.Press(kInDown, 2), s.Press(kInTrade); // to 03
    CHECK(s.h.basket.size() == 1 && s.h.basket[0].hp == "hpweapon03" && s.h.row[kYours] == 2 && s.f.goods[kYours][0].id == "11");
    s.Press(kInTake); // out: the gun that stood there stands there again, the hand on it
    CHECK(s.h.basket.empty() && s.h.row[kYours] == 2 && s.f.goods[kYours][2].id == "13");
    // a thing of the hold the cart had put where another goes now lies in the hold anyway: it leaves the cart
    Basket b = PutOn(s.f.items, {}, "y20", -1, "hpweapon02");
    b = PutOn(s.f.items, b, "t1", -1, "hpweapon02");
    CHECK(b.size() == 1 && b[0].id == "t1");
    // ... and a purchase goes to the hold
    b = PutOn(s.f.items, b, "y20", -1, "hpweapon02");
    CHECK(b.size() == 2 && b[0].id == "t1" && b[0].hp.empty() && b[1].hp == "hpweapon02");
}
// a part with one hardpoint, free: the mode all the same (that hardpoint or the hold, OW 2014); ammunition opens none (the amount);
// nothing takes it: refused at the row
void NoMode()
{
    Shop s;
    s.Press(kInDown), s.Press(kInTrade);
    CHECK(s.h.place.on && s.f.spots.size() == 2 && s.At() == "hpmine01" && s.h.basket.empty());
    s.Press(kInTrade);
    CHECK(!s.h.place.on && s.h.basket.size() == 1 && s.h.basket[0].hp == "hpmine01");
    s.Press(kInTrade); // a second one: its hardpoint is the cart's now
    CHECK(s.h.place.on && s.f.spots.size() == 2 && s.f.spots[0].carted);
    s.Press(kInClose);
    s.Press(kInDown), s.Press(kInTrade);
    CHECK(!s.h.place.on && Picked(s.h.basket, "t3") == 1 && !s.h.basket.back().placed);
    s.Press(kInDown), s.Press(kInTrade);
    CHECK(!s.h.place.on && Picked(s.h.basket, "t4") == 0 && s.Act("pick").empty() && s.f.card.said.s.find(L"NO HARDPOINT") == 0);
}
// a hold with no room for a gun: the hold and each taken hardpoint greyed with the reason, deaf to A; the free ones stand
void Full()
{
    Shop s(5, 28);
    s.Press(kInTrade), s.Press(kInDown, 9);
    CHECK(s.At().empty() && s.f.spots.back().fit == kNoHoldRoom && s.Act("confirm").empty());
    CHECK(s.Row(0, 5).marks & h2::kMarkLocked && s.Row(0, 5).sub.s == L"NO ROOM IN HOLD");
    CHECK(s.f.spots[0].fit == kNoHoldRoom && s.f.spots[0].about == "y11" && s.Row(0, 0).sub.s == L"NO ROOM FOR 11" && s.f.spots[1].fit == kFits);
    s.Press(kInTrade);
    CHECK(s.h.place.on && s.h.basket.empty());
    s.Press(kInUp, 9), s.Press(kInTrade);
    CHECK(s.h.place.on && s.h.basket.empty());
    s.Press(kInDown), s.Press(kInTrade);
    CHECK(!s.h.place.on && s.h.basket.size() == 1 && s.h.basket[0].hp == "hpweapon02");
    Shop t(5, 28);
    t.Press(kInYours), t.Press(kInTake); // a gun sold from its hardpoint: what goes there then needs no room
    t.Press(kInTheirs), t.Press(kInTrade);
    CHECK(t.f.spots[0].fit == kFits && t.f.spots[0].holds.empty());
}
void TheMouse()
{
    Shop s;
    s.Click(h2::kPartVerb, 0, 0); // the card's ADD TO CART
    CHECK(s.h.place.on);
    s.Click(h2::kPartRow, 0, 0); // a place: in hand
    CHECK(s.h.place.on && s.At() == "hpweapon01");
    Ins wheel;
    wheel.at = {0, h2::kPartRow, 0, 0}, wheel.wheel = 2, s.Do(wheel);
    CHECK(s.At() == "hpweapon03");
    wheel.at = {0, h2::kPartView, 0, 0}, s.Do(wheel); // (over the ship: the view's)
    CHECK(s.At() == "hpweapon03");
    s.Click(h2::kPartView, 0, 0, true); // (and the other button there turns it)
    CHECK(s.h.place.on);
    s.Click(h2::kPartRow, 0, 2); // the one in hand: confirmed
    CHECK(!s.h.place.on && s.h.basket.size() == 1 && s.h.basket[0].hp == "hpweapon03");
    s.Click(h2::kPartVerb, 0, 0), s.Click(0, 0, 0); // beside it all: left
    CHECK(!s.h.place.on && s.h.basket.size() == 1);
    s.Click(h2::kPartVerb, 0, 0); // a room's tab in the mode: one click leaves it and asks for the room
    CHECK(s.h.place.on);
    Ins tab;
    tab.at = {0, h2::kPartTab, 0, 0}, tab.click = true;
    const Asked a = Step(s.h, s.f, s.Windows(), tab, kFrame, false);
    CHECK(!s.h.place.on && a.ask == kAskRoom && a.index == 0);
    s.Again();
    s.Click(h2::kPartVerb, 0, 0), s.Click(h2::kPartRow, 0, 1, true); // the other button: left
    CHECK(!s.h.place.on && s.h.basket.size() == 1);
}
// the card folds for what has a place on the ship, on both sides, and opens until the hand moves on
void TheFold()
{
    Shop s;
    CHECK(s.f.card.folded);
    s.Press(kInWhole);
    CHECK(!s.f.card.folded);
    s.Press(kInDown);
    CHECK(s.f.card.folded);
    s.Click(h2::kPartCard, 0, 0);
    CHECK(!s.f.card.folded);
    s.Press(kInDown); // ammunition: whole, always
    CHECK(!s.f.card.folded);
    s.Press(kInWhole);
    CHECK(!s.f.card.folded && !s.h.whole);
    s.Press(kInYours);
    CHECK(s.f.card.folded);
    s.Press(kInDown); // an empty hardpoint: the ship shows where it is
    CHECK(s.f.card.folded);
}
// each hardpoint by where it stands; two of one kind that stand alike a number each, another kind none
void TheNames()
{
    const auto w = TheWords();
    const auto n = PlaceNames({{"hpturret01", 0, 0.93f}, {"hpturret02", -0.48f, -0.07f}, {"hpturret03", 0.48f, -0.07f}, {"hpturret04", -0.1f, -0.11f}, {"hpturret05", 0.1f, -0.11f},
                               {"hpturret06", 0, -0.7f}, {"hpweapon01", 0, -0.69f, 3}, {"hpweapon02", 0.2f, 0, 3}},
                              Where3(*w));
    const wchar_t* want[] = {L"REAR", L"LEFT WING", L"RIGHT WING", L"MIDDLE 1", L"MIDDLE 2", L"NOSE", L"NOSE", L"RIGHT SIDE"};
    CHECK(n.size() == 8);
    for (size_t i = 0; i < n.size() && i < 8; ++i)
        CHECK(n[i].second == want[i]);
}
// the cart in the one checkout's terms
void TheAsks()
{
    Shop s;
    const Basket b = {{"t1", 1, "hpweapon02", true}, {"y11", 1, "", true}, {"y13", 1}, {"t3", 7}, {"gone", 1}};
    const std::vector<CartAsk> a = CartAsks(s.f.items, b, Weigh(s.f.items, s.f.ship, b));
    CHECK(a.size() == 4);
    if (a.size() != 4)
        return;
    CHECK(a[0].what == kAskBuy && a[0].thing == 1 && a[0].hp == "hpweapon02");
    CHECK(a[1].what == kAskPut && a[1].thing == 11 && a[1].hp.empty());
    CHECK(a[2].what == kAskSell && a[2].thing == 13);
    CHECK(a[3].what == kAskBuy && a[3].count == 7 && a[3].hp.empty());
    CHECK(a[0].pick == 0 && a[1].pick == 1 && a[2].pick == 2 && a[3].pick == 3); // (a refusal of the checkout's finds its pick)
    // the checkout's refusal is the cart's verdict: the pick it is about says why, counts for nothing, and nothing is offered
    {
        const Basket c = {{"y13", 1}, {"t3", 2}};
        const Plan free = Weigh(s.f.items, s.f.ship, c);
        CHECK(free.fits && free.lines.size() == 2);
        Refusal r;
        CHECK(Judged(free, r).fits); // (none: the basket's own rule stands)
        r.on = true, r.pick = 1, r.words = L"WHY";
        const Plan no = Judged(free, r);
        CHECK(!no.fits && no.lines.size() == 2);
        for (const Line& l : no.lines)
            CHECK(l.pick == 1 ? l.fit == kCheckout && l.money == 0 : l.fit == kFits && l.money != 0);
        CHECK(no.buys == free.buys - 2 && no.sells == free.sells && no.net > free.net);
        r.fit = kNeedsMoney, r.need = 40, r.pick = -1; // (of the whole cart: its first line)
        CHECK(Judged(free, r).lines[0].fit == kNeedsMoney && Judged(free, r).lines[0].need == 40);
    }
    // guns with no place chosen: one a hardpoint, where the game's window would put them (the basket's rule), never the hold
    const Basket u = {{"t1", 2}};
    const Plan pu = Weigh(s.f.items, s.f.ship, u);
    const std::vector<CartAsk> au = CartAsks(s.f.items, u, pu);
    CHECK(pu.fits && pu.lines.size() == 1 && au.size() == 2);
    if (au.size() == 2 && pu.lines.size() == 1 && pu.lines[0].hps.size() == 2)
        CHECK(au[0].count == 1 && au[1].count == 1 && au[0].hp == pu.lines[0].hps[0] && au[1].hp == pu.lines[0].hps[1] && !au[0].hp.empty() && au[0].hp != au[1].hp);
    // ... and where they do not fit, nothing of the cart goes
    const Basket over = {{"t1", 3}};
    CHECK(CartAsks(s.f.items, over, Weigh(s.f.items, s.f.ship, over)).empty());
}
// the breath: never out, the same a breath later, still where nothing may move
void TheBreath()
{
    float least = 1, most = 0;
    for (int i = 0; i < 240; ++i)
    {
        const double t = i * h2::kPlacingS / 240.0;
        const float v = h2::PlacingBreath(t, true);
        least = std::min(least, v), most = std::max(most, v);
        CHECK_NEAR(h2::PlacingBreath(t + h2::kPlacingS, true), v, 1e-3f);
        CHECK(h2::PlacingBreath(t, false) == 0.5f);
    }
    CHECK(least >= 0 && least < 0.05f && most <= 1 && most > 0.95f);
}
} // namespace

void Test_h2_dockplace()
{
    ThePlaces();
    Bought();
    Own();
    Carted();
    NoMode();
    Full();
    TheMouse();
    TheFold();
    TheNames();
    TheAsks();
    TheBreath();
}
