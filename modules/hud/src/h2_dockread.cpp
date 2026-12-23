// What HUD 2's docked pages show, read from the game: h2_dockread.h.
#include "h2_dockread.h"

#include "archlook.h"
#include "clock.h"
#include "flexe.h"
#include "h2_game.h"
#include "h2_pics.h"
#include "h2_playerink.h"
#include "nnstrip.h"
#include "str.h"
#include "text.h"
#include "game/baseinfo.h"
#include "game/dealers.h"
#include "game/flhash.h"
#include "game/gamedata.h"
#include "game/hudinfo.h"
#include "game/mpgroup.h"
#include "game/nntabs.h"
#include "game/nnwin.h"
#include "game/shipshape.h"
#include "game/screens/compare_screen.h"
#include "game/screens/fit_direct.h"
#include "game/screens/market_model.h"
#include "game/screens/nnhelp_screen.h"
#include "game/screens/slot_order.h"
#include "ui/gamecard.h"
#include "ui/hud2_kit.h"

#include <algorithm>
#include <memory>

namespace h2dock
{
static_assert(kPriceUnknown == dealers::kPriceUnknown, "the page's unknown price is the dealers' own");
namespace
{
std::shared_ptr<const Words> g_words;
const std::shared_ptr<const Words>& SharedWords()
{
    if (!g_words)
    {
        auto w = std::make_shared<Words>();
        w->Read([](u32 ids) { return text::Ids(ids); }, [](const std::wstring& s) { return str::Upper(s); });
        g_words = w;
    }
    return g_words;
}
const Words& W() { return *SharedWords(); }

h2::WinText VerdictOf(u32 arch, bool selling)
{
    const int d = static_cast<int>(baseinfo::DealFor(arch, selling));
    return {marketscreen::DealWord(d, selling),
            d == marketscreen::kDealGood ? h2::kToneGood : d == marketscreen::kDealFair ? h2::kToneFair : d == marketscreen::kDealUnknown ? h2::kToneQuiet : h2::kToneBad};
}
int ToneOf(u32 rgb) { return rgb == hud2kit::kFriend ? h2::kToneGood : rgb == hud2kit::kAmber ? h2::kToneFair : rgb == hud2kit::kHostile ? h2::kToneBad : h2::kToneQuiet; }
equiprules::Slot SlotOf(u32 arch)
{
    const equiprules::Spec* s = gamedata::Equip(arch);
    return s ? equiprules::SlotOf(s->type) : equiprules::Slot();
}
// a row's class: its number where it has one ("CLASS 1"; the picture and the name say what it is), else its kind's word
std::wstring ClassWord(u32 arch)
{
    const equiprules::Slot s = SlotOf(arch);
    return s.cls > 0 ? W()[kWClass] + L" " + std::to_wstring(s.cls) : equiprules::SlotWord(s);
}

// ---- the lists
Good SaleOf(const dealers::Row& r)
{
    Good s;
    s.id = std::to_string(r.good), s.pic = h2pics::Item(r.arch), s.name = r.name, s.price = r.price;
    return s;
}
void ReadMarket(Facts& f, u32 market)
{
    for (const dealers::Row& r : dealers::Rows(true, dealers::kCommodity, dealers::Standing(), dealers::Level()))
    {
        Good g2 = SaleOf(r);
        g2.verdict = VerdictOf(r.arch, false);
        f.goods[kTheirs].push_back(g2);
    }
    for (const dealers::Desc& d : dealers::Held())
    {
        if (d.mounted || dealers::ClassOf(d.arch) != dealers::kCommodity)
            continue;
        Good g2;
        g2.id = std::to_string(d.id), g2.pic = h2pics::Item(d.arch), g2.name = hudinfo::EquipName(d.arch), g2.count = d.count;
        if (dealers::MaySell(d, true) == 0 && dealers::Mgi(market, dealers::C().arch2good(d.arch))) // (no entry in the market: the dealer names no price for it)
            g2.price = dealers::Credit(market, d, 1, dealers::InSnap(d.id)), g2.verdict = VerdictOf(d.arch, true);
        else
            g2.verdict = {W()[d.mission ? kWMissionCargo : kWNotTraded], h2::kToneQuiet};
        f.goods[kYours].push_back(g2);
    }
    std::stable_sort(f.goods[kYours].begin(), f.goods[kYours].end(), [](const Good& a, const Good& b) { return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0; });
}
void ReadFilters(Facts& f, int filter, int past)
{
    for (int i = dealers::kWeapons; i < past; ++i)
    {
        h2::WinTab t;
        t.id = std::to_string(i), t.word = marketscreen::FilterWord(i), t.icon = marketscreen::FilterPicture(i), t.on = i == filter;
        f.filters.push_back(t);
    }
}
// What the player has of one class: the ship's hardpoints in their own order, what is on each or EMPTY, then what lies in the hold
// (slot_order.h); `more(desc, row)` adds what the page says of it
template <class More> void ReadYours(Facts& f, int filter, More more)
{
    std::vector<dealers::Desc> own;
    for (const dealers::Desc& d : dealers::Held())
        if (dealers::ClassOf(d.arch) == filter)
            own.push_back(d);
    std::vector<equiprules::Hp> empty;
    if (filter == dealers::kWeapons || filter == dealers::kExternal)
        own = screens::InSlotOrder(own, filter, empty, [](const dealers::Desc& d) { return d.mounted ? equiprules::Lower(d.hp) : std::string(); },
                                   [](int i) {
                                       dealers::Desc d;
                                       d.count = -1 - i;
                                       return d;
                                   });
    for (const dealers::Desc& d : own)
    {
        Good g2;
        if (!d.arch)
        {
            const equiprules::Hp& hp = empty[static_cast<size_t>(-1 - d.count)];
            g2.cls = equiprules::SlotWord(equiprules::BestOf(hp)), g2.hp = hp.name, g2.filter = filter;
            f.goods[kYours].push_back(g2);
            continue;
        }
        g2.id = std::to_string(d.id), g2.pic = h2pics::Item(d.arch), g2.name = hudinfo::EquipName(d.arch), g2.count = d.count, g2.mounted = d.mounted;
        g2.cls = ClassWord(d.arch), g2.filter = filter, g2.hp = d.mounted ? d.hp : std::string(), g2.health = d.health;
        more(d, g2);
        f.goods[kYours].push_back(g2);
    }
}
void ReadEquipment(Facts& f, u32 market, int filter)
{
    ReadFilters(f, filter, dealers::kCommodity);
    for (const dealers::Row& r : dealers::Rows(false, filter, dealers::Standing(), dealers::Level()))
    {
        Good g2 = SaleOf(r);
        g2.cls = ClassWord(r.arch), g2.filter = filter;
        if (!r.avail)
        {
            g2.why = dealers::NeedWord(r.arch, exe::DealerLevelGateShow);
            if (g2.why.empty())
                g2.why = W()[filter == dealers::kAmmunition ? kWNoLauncher : kWNoHardpoint];
        }
        f.goods[kTheirs].push_back(g2);
    }
    ReadYours(f, filter, [&](const dealers::Desc& d, Good& g2) {
        if (dealers::MaySell(d, false) == 0 && dealers::Mgi(market, dealers::C().arch2good(d.arch)))
            g2.price = dealers::Credit(market, d, 1, dealers::InSnap(d.id));
    });
    const dealers::Fire fire = dealers::MountedFire();
    if (fire.guns)
    {
        auto rate = [&](Word w, float v) { f.fire.push_back({W()[w], {std::to_wstring(lroundf(v)) + L" /S", h2::kToneWord}, {}}); };
        rate(kWHull, fire.hull), rate(kWShield, fire.shield), rate(kWEnergy, fire.energy); // (what it takes to fire them all)
    }
}

// ---- the card: the row in hand, what it would change, what it is
std::vector<h2::WinPara> WordsOf(u32 arch, const std::wstring& name) { return CardText(gamedata::EquipInfo(arch), name); }
// a commodity's numbers
void TradeStats(Facts& f, u32 arch, bool buying)
{
    h2::WinCard& k = f.card;
    auto stat = [&](const std::wstring& label, const std::wstring& v) { k.stats.push_back({label, {v, h2::kToneWord}, {}}); };
    stat(W()[kWInHold], std::to_wstring(dealers::HeldCargo(arch)));
    const float each = baseinfo::VolumeOf(arch);
    // (what the verdict is measured against, in its own words: the game's bounds for this good. Not its base price: it does not ask that)
    baseinfo::DealBounds b;
    if (baseinfo::DealBoundsOf(arch, !buying, b) && b.low > 0 && b.high >= b.low)
    {
        stat(marketscreen::DealWord(buying ? marketscreen::kDealGood : marketscreen::kDealLow, !buying), hud2notice::Money(static_cast<long long>(b.low)) + L" " + W()[kWOrLess]);
        stat(marketscreen::DealWord(buying ? marketscreen::kDealHigh : marketscreen::kDealGood, !buying), hud2notice::Money(static_cast<long long>(ceilf(b.high))) + L" " + W()[kWOrMore]);
    }
    if (const std::wstring left = dockdetail::RoomLeft(f); !left.empty())
        stat(W()[kWRoomLeft], left);
    if (each >= 0)
    {
        wchar_t t[32];
        swprintf_s(t, L"%.4g", each);
        stat(W()[kWSpaceEach], t);
    }
}
// an item's of equipment, against what is mounted
void CompareStats(Facts& f, const Good& in, u32 arch, bool buying)
{
    h2::WinCard& k = f.card;
    // (a hardpoint chosen in the mode: against what stands there, the cart's or the player's)
    const std::string on = Replaces(f);
    u32 with = 0, withId = 0;
    if (on.size() > 1)
    {
        const u32 id = static_cast<u32>(strtoul(on.c_str() + 1, nullptr, 10));
        if (on[0] == 't')
            with = dealers::C().good2arch(id);
        else
            for (const dealers::Desc& d : dealers::Held())
                if (d.id == id)
                    with = d.arch, withId = id;
    }
    if (f.choose.on && !with) // (a free hardpoint, the hold, its own place, one whose gun is sold: against nothing, never another gun)
        with = screens::kAgainstNothing;
    const screens::CompareBlock c = screens::ReadCompare(arch, in.mounted, with);
    k.kind = {c.slot.empty() ? in.cls : c.slot, h2::kToneQuiet};
    if (c.versus || c.headRgb != hud2kit::kChrome || (in.mounted && !with)) // (else it is the title over bare numbers: the card needs none)
        k.said = {c.head, ToneOf(c.headRgb)};
    if (c.versus) // (the item the changes are against, where the block's heading does not say its name)
    {
        const u32 theirs = with ? with : gamedata::Against(arch).arch;
        if (const std::wstring other = str::Upper(hudinfo::EquipName(theirs)); c.head.find(other) == std::wstring::npos)
            k.against = W()[kWVersus] + L" " + other;
        if (withId) // (the one on the hardpoint in hand)
            f.against.push_back(std::to_string(withId));
        else if (!with)
            for (const dealers::Desc& d : dealers::Held()) // (the compare names a kind, not a hardpoint: each mounted one of it)
                if (d.mounted && d.arch == theirs)
                    f.against.push_back(std::to_string(d.id));
    }
    for (const screens::CompareRow& r : c.rows)
    {
        h2::WinStat s{r.label, {r.value, h2::kToneWord}, r.delta.empty() ? h2::WinText{} : h2::WinText{r.delta, ToneOf(r.deltaRgb)}, L"", L""};
        // (its sign and the game's verdict part: less of this one is better)
        if (!r.delta.empty() && s.change.tone == (r.delta[0] == L'-' ? h2::kToneGood : r.delta[0] == L'+' ? h2::kToneBad : -1))
            s.aside = W()[kWLowerBetter];
        k.stats.push_back(s);
    }
    const int type = buying ? dealers::EquipType(dealers::C().getEquip(arch)) : -1;
    if (buying && (c.rows.empty() || dealers::ClassOf(arch) == dealers::kAmmunition || type == 0x1A || type == 0x1B)) // (what lies in a stack: ammunition, nanobots, batteries)
        k.stats.push_back({W()[kWInHold], {std::to_wstring(dealers::HeldCargo(arch)), h2::kToneWord}, {}});
}
// the trader's BEST PRICES for the good in hand, the highest first: the game's trade route window's own rule (baseinfo.h KnownMarkets)
void ReadPrices(Facts& f, u32 arch)
{
    f.priced = baseinfo::KnowsMarkets(); // (a good is in hand: with none there is nothing to price, and no list)
    if (!f.priced || !f.prices)
        return;
    const flclock::CostTimer spent;
    const u32 good = dealers::C().arch2good(arch);
    std::vector<baseinfo::KnownMarket> known;
    f.quotesRead = baseinfo::KnownMarkets(arch, good, known), f.quoteVolume = baseinfo::VolumeOf(arch);
    for (const baseinfo::KnownMarket& m : known)
    {
        const bool here = m.base == dealers::Base();
        const int dealer = here ? dealers::UnitPrice(dealers::Market(), good) : 0; // (the dealer's own number, as his row says it; 0: he does not trade it)
        f.quotes.push_back({dealer > 0 ? dealer : m.price, m.sells, L"", m.name, m.system});
        if (here)
            f.quoteHere = {m.name, m.system};
    }
    screens::SortQuotes(f.quotes);
    f.quotesMs = static_cast<float>(spent.Ms()), ++f.quoteReads;
}
} // namespace

const Words& PageWords() { return W(); }

constexpr int kMissionLine = 1397; // dealers::MaySell's line for an item a mission needs
std::wstring WhyNot(int reason, int ids, u32 arch)
{
    // (the page's own words for the game's reason; a reason without one, the game's line. A level or a standing: the game's lines
    // leave a gap for the number, so as the row says it, with the player's own beside it)
    static const std::pair<int, Word> own[] = {{dealers::kNoRoom, kWNoRoom}, {dealers::kNoCredits, kWNoCredits}, {dealers::kNoHardpoint, kWNoHardpoint}, {dealers::kNoFreeHardpoint, kWNoPlace},
                                               {dealers::kNanobotsFull, kWNoMore}, {dealers::kBatteriesFull, kWNoMore}, {dealers::kAmmunitionFull, kWNoMore},
                                               {dealers::kNoPrice, kWNoPrice}};
    for (const auto& o : own)
        if (reason == o.first)
            return W()[o.second];
    if (!reason && ids == kMissionLine)
        return W()[kWMissionCargo];
    std::wstring no, yours;
    if (arch && (reason == dealers::kNoLevel || reason == dealers::kNoStanding))
        no = dealers::NeedWord(arch, exe::DealerLevelGateBuy, &yours);
    else if (reason || ids)
        no = text::Ids(static_cast<u32>(reason ? dealers::IdsOf(reason) : ids));
    return no.empty() || yours.empty() ? no : no + L", " + yours;
}

std::vector<h2::WinPara> CardText(u32 ids, const std::wstring& name)
{
    std::wstring s = text::InfoCard(ids);
    const size_t end = s.find(L'\n'), last = end == std::wstring::npos ? end : s.find_last_not_of(L" \t\r\n", end);
    if (!name.empty() && last != std::wstring::npos && str::Upper(s.substr(0, last + 1)) == str::Upper(name))
    {
        const size_t from = s.find_first_not_of(L" \t\r\n", end);
        s = from == std::wstring::npos ? L"" : s.substr(from);
    }
    return s.empty() ? std::vector<h2::WinPara>() : Whole(s, infobody::OneCard(ids));
}
void ReadWords(Facts& f) { f.words = SharedWords(); }
void ReadPlace(Facts& f, int page)
{
    f.words = SharedWords(), f.page = page;
    f.place = str::Upper(baseinfo::BaseName()), f.room = baseinfo::RoomName();
    if (const std::wstring system = str::Upper(baseinfo::SystemName()); !system.empty()) // (beside the base; in flight alone)
        f.place += (f.place.empty() ? L"" : dockdetail::kDot) + system;
}
void ReadLists(Facts& f, int page, int filter)
{
    ReadPlace(f, page);
    if (!baseinfo::Cargo(f.used, f.cap))
        f.used = f.cap = -1;
    f.goods[kTheirs].clear(), f.goods[kYours].clear(), f.filters.clear(), f.fire.clear();
    const u32 market = dealers::Market();
    if (market && page == kMarket)
        ReadMarket(f, market);
    else if (market)
        ReadEquipment(f, market, filter);
    f.own = f.goods[kYours]; // (the game's own; what the page shows, as the cart leaves it: CartRows)
}

// ---- where the ship's hardpoints stand: its model read once by the looks worker (archlook.h Read), never waited for
namespace
{
SRWLOCK g_pointsLock = SRWLOCK_INIT;
u32 g_pointsOf = 0;            // the ship they are of (under the lock), 0 none yet
std::vector<Point> g_points;   // ... (under the lock)
u32 g_pointsAsked = 0;         // the game's thread's
void ReadPoints(const reticlelook::Files& files, u32 ship, const std::vector<std::string>& hps)
{
    shipshape::Tables tables;
    const shipshape::Model m = shipshape::ModelOf(tables, files, shipshape::Kind::Ship, ship, shipshape::Lines::Too);
    std::vector<Point> out;
    if (m.ok() && !m.points.empty())
    {
        float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
        for (const shipshape::P3& p : m.points)
            for (const int i : {0, 1})
                lo[i] = std::min(lo[i], p.v[i * 2]), hi[i] = std::max(hi[i], p.v[i * 2]);
        for (const std::string& h : hps)
            for (const shipshape::Mount& q : m.mounts)
                if (q.name == flhash::CreateId(h) && hi[0] > lo[0] && hi[1] > lo[1])
                {
                    out.push_back({h, (q.at.v[0] * 2 - lo[0] - hi[0]) / (hi[0] - lo[0]), (q.at.v[2] * 2 - lo[1] - hi[1]) / (hi[1] - lo[1])});
                    break;
                }
    }
    AcquireSRWLockExclusive(&g_pointsLock);
    g_pointsOf = ship, g_points = std::move(out);
    ReleaseSRWLockExclusive(&g_pointsLock);
}
} // namespace
bool ReadNames(Facts& f)
{
    const u32 ship = dealers::ShipArch();
    std::vector<Point> pts;
    AcquireSRWLockShared(&g_pointsLock);
    if (ship && g_pointsOf == ship)
        pts = g_points;
    ReleaseSRWLockShared(&g_pointsLock);
    if (ship && g_pointsAsked != ship)
    {
        std::vector<std::string> hps;
        for (const equiprules::Hp& h : gamedata::ShipHardpoints(ship))
            hps.push_back(h.name);
        g_pointsAsked = ship;
        archlook::Read("where the ship's hardpoints stand", [ship, hps](const reticlelook::Files& files) { ReadPoints(files, ship, hps); });
    }
    for (Point& p : pts)
        for (const equiprules::Hp& h : f.ship.hps)
            if (basketdetail::SameHp(h.name, p.hp))
                p.kind = equiprules::BestOf(h).rank;
    const Words& w = W();
    auto names = PlaceNames(pts, {w[kWLeft], w[kWRight], w[kWWing], w[kWNose], w[kWRear], w[kWSide], w[kWMiddle]});
    const bool other = names != f.names;
    f.names = std::move(names);
    return other;
}

void ReadPeople(Facts& f, const void* hovered, int sw, int sh)
{
    ReadPlace(f, kBar);
    f.people.clear();
    for (void* o : gamecard::Characters())
    {
        baseinfo::Card c;
        float x = 0, y = 0, w = 0, h = 0;
        if (!baseinfo::CharacterCard(o, c) || !baseinfo::CharacterScreenRect(o, x, y, w, h) || !(w > 0 && h > 0))
            continue;
        if (x + w <= 0 || y + h <= 0 || x >= static_cast<float>(sw) || y >= static_cast<float>(sh))
            continue; // (off the screen: the player can neither see nor point at it)
        Person p;
        char id[24];
        sprintf_s(id, "%p", o);
        p.id = id, p.name = c.name, p.faction = c.faction, p.role = c.role, p.attitude = c.attitude;
        p.box = {x, y, x + w, y + h}, p.hovered = o == hovered, p.player = baseinfo::CharacterIsPlayer(o);
        p.house = h2game::HouseOf(dealers::ShipArch(), p.player ? nullptr : &c.group); // (the page's own ship, as its look is asked: one job at the worker)
        f.people.push_back(p);
    }
    std::stable_sort(f.people.begin(), f.people.end(), [](const Person& a, const Person& b) { return a.box.x0 + a.box.x1 < b.box.x0 + b.box.x1; });
}

std::wstring OfferWord(const char* cursor)
{
    // the offer dialog's title ids by its mode, as OfferDialogSet 0x4A6630 sets them (its table at 0x4A674B..0x4A676E: mode 0
    // MISSION 0x546, 1 BRIBE 0x650, 2 RUMOR 0x547, 3 / 4 INFO 0x651; the texts read in the bench world, 18 Dec 2026, ids 1350,
    // 1616, 1351, 1617); the cursor that leads to each mode: docs\game\bases.md 66 (the offer key's 1 bribe, 2 rumor, 3 mission,
    // 4 info)
    static const struct
    {
        const char* cursor;
        u32 ids;
    } kTitles[] = {{"talk_mission", 0x546}, {"talk_bribe", 0x650}, {"talk_rumor", 0x547}, {"talk_info", 0x651}};
    for (const auto& t : kTitles)
        if (cursor && !_stricmp(cursor, t.cursor))
            return text::Ids(t.ids);
    return L"";
}

// TEST ONLY: in a made scene of a server's the box has no button for CHAT and GROUP and INFO's stands for them (nnwin::testServer): the pictures the
// game gives theirs (nn_main_button.cpp:230-247), GROUP's as it swaps them while a request waits (0x45DA50)
std::string TestPicture(int tab, uint32_t ctl, const std::string& own)
{
    const int cmd = nnwin::testServer && tab >= 0 && tab < nntabs::kAllTabs && ctl == nnwin::BoxButton(nntabs::kCmdInfo) ? nntabs::kTabs[tab].cmd : 0;
    const std::vector<mpgroup::Request> waits = cmd == nntabs::kCmdGroup ? mpgroup::Open(16) : std::vector<mpgroup::Request>();
    return cmd == nntabs::kCmdChat ? "DATA\\INTERFACE\\NeuroNet\\icons\\NN_Chat.3db"
           : cmd != nntabs::kCmdGroup ? own
           : waits.empty() ? "DATA\\INTERFACE\\NeuroNet\\icons\\NN_request.3db"
                           : std::string("DATA\\") + h2::RequestPicture(waits.back().Trade());
}

bool ReadRooms(Facts& f)
{
    std::vector<nnstrip::Word> words;
    nnstrip::Words(words);
    std::vector<h2::WinTab> rooms;
    std::vector<uint32_t> does;
    static_assert(kDoesLaunch == room::kLaunch && kDoesRepair == room::kRepair);
    for (const nnstrip::Word& w : words)
    {
        if (w.group == 2 && !Spec(f.page).roomActs) // (the page's row says whether its tabs carry the room's actions: h2_dockfacts.h PageSpec)
            continue;
        h2::WinTab t;
        // (a Neural Net tab is lit as the room is while its window stands: the game's, or the page standing in its place - OW 2242)
        const bool page = w.group == 1 && w.tab >= 0 && w.tab < nntabs::kAllTabs && WindowOf(f.page) && nntabs::kTabs[w.tab].cmd == WindowOf(f.page);
        t.id = w.label, t.word = w.word, t.group = w.group, t.on = w.here || page, t.icon = TestPicture(w.group == 1 ? w.tab : -1, w.ctl, baseinfo::ButtonPicture(w.ctl));
        t.waits = w.group == 1 && w.tab >= 0 && w.tab < nntabs::kAllTabs && nntabs::kTabs[w.tab].cmd == nntabs::kCmdGroup && mpgroup::Waiting();
        // (whether it turns under the pointer: the game's own button says it - a room's button does not, an action's and a Neural Net
        // button's do: read and seen in the bench world with HUD 2 off, 21 Dec 2026, `hud2 core dock pointerbit`)
        t.turns = baseinfo::ButtonTurns(w.ctl);
        rooms.push_back(t), does.push_back(w.group == 2 ? w.type : 0);
    }
    const bool same = does == f.does && rooms.size() == f.rooms.size() && std::equal(rooms.begin(), rooms.end(), f.rooms.begin(), [](const h2::WinTab& a, const h2::WinTab& b) {
                          return a.id == b.id && a.word == b.word && a.group == b.group && a.on == b.on && a.icon == b.icon && a.waits == b.waits && a.turns == b.turns;
                      });
    f.rooms = std::move(rooms), f.does = std::move(does);
    return !same;
}

void ReadCard(Facts& f)
{
    f.card = {}, f.against.clear(), f.most = 0, f.pending = 0;
    f.quotes.clear(), f.quoteHere = {}, f.priced = false, f.quotesRead = true;
    const u32 market = dealers::Market();
    const std::vector<Good>& l = f.goods[f.side];
    if (!market || f.row < 0 || f.row >= static_cast<int>(l.size()))
        return;
    const Good& in = l[static_cast<size_t>(f.row)];
    h2::WinCard& k = f.card;
    k.pic = in.pic, k.name.s = in.name.empty() ? W()[kWEmptyPoint] : in.name;
    if (in.name.empty())
    {
        k.kind = {in.cls, h2::kToneQuiet};
        return;
    }
    const bool buying = f.side == kTheirs || !in.key.empty(), trade = f.page == kMarket; // (a purchase's row of YOUR SHIP: the dealer's good)
    const u32 id = static_cast<u32>(strtoul(in.key.empty() ? in.id.c_str() : in.key.c_str() + 1, nullptr, 10));
    u32 arch = buying ? dealers::C().good2arch(id) : 0;
    dealers::Desc own;
    if (!buying)
        for (const dealers::Desc& d : dealers::Held())
            if (d.id == id)
                own = d, arch = d.arch;
    if (!arch)
        return;
    // (whether it may go, how many, what A and X do and its sum: the basket's one rule, h2_dockfill_dealer.h BasketCard, after this)
    if (in.price >= 0 || in.price == kPriceUnknown)
        k.price = dockdetail::Cash(in.price);
    if (trade)
        k.kind = {W()[kWCommodity], h2::kToneQuiet}, k.said = in.verdict, TradeStats(f, arch, buying), ReadPrices(f, arch);
    else
        CompareStats(f, in, arch, buying);
    k.paras = WordsOf(arch, in.name);
}

// ---- INVENTORY
void ReadHold(Facts& f, int filter)
{
    f.goods[kYours].clear(), f.filters.clear(), f.side = kYours;
    ReadFilters(f, filter, dealers::kCommodity + 1);
    static std::unordered_map<u32, std::wstring> lines; // (a gun's figures: the install's, read once)
    ReadYours(f, filter, [](const dealers::Desc& d, Good& g2) {
        if (d.mission)
            g2.why = W()[kWMissionCargo];
        const auto known = lines.find(d.arch);
        if (known != lines.end())
            return void(g2.figures = known->second);
        baseinfo::Gun gun;
        if (baseinfo::GunOf(d.arch, gun) && gun.hullDps >= 0)
        {
            wchar_t t[96];
            swprintf_s(t, L"%s %.0f/S  %s %.0f/S  %.0f M", W()[kWHull].c_str(), gun.hullDps, W()[kWShield].c_str(), gun.shieldDps, gun.range);
            g2.figures = t;
        }
        lines[d.arch] = g2.figures;
    });
    if (filter == dealers::kCommodity)
        std::stable_sort(f.goods[kYours].begin(), f.goods[kYours].end(), [](const Good& a, const Good& b) { return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0; });
    HoldPage& h = f.hold;
    h.docked = fl::PlayerBase() != 0, h.ship = baseinfo::ShipName(), h.figures.clear();
    const gamedata::ShipFacts s = gamedata::Ship(baseinfo::ShipArch());
    h.kind = s.ok ? str::Upper(text::Ids(s.classIds)) : std::wstring();
    auto line = [&](Word w, const std::wstring& v) { h.figures.push_back({W()[w], {v, h2::kToneWord}, {}}); };
    const dealers::Fire fire = dealers::MountedFire();
    line(kWFirepower, L""), h.figures.back().head = true;
    for (const auto& [w, v] : {std::pair<Word, float>{kWHullDamage, fire.hull}, {kWShieldDamage, fire.shield}, {kWEnergyDraw, fire.energy}})
        line(w, std::to_wstring(lroundf(v)) + L" /S");
    if (s.ok)
        for (const auto& [w, v] : {std::pair<Word, float>{kWArmor, s.hull}, {kWCargoSpace, s.hold}, {kWGunMounts, static_cast<float>(s.guns)}, {kWTurretMounts, static_cast<float>(s.turrets)}, {kWBestGunClass, static_cast<float>(s.gunClass)},
                                   {kWBestShieldClass, static_cast<float>(s.shieldClass)}, {kWNanobots, s.nanobots}, {kWBatteries, s.batteries}})
            line(w, equiprules::ValueWord(v));
}
// (the row in hand: what may be done with it, its card; `tag` the mounted thing COMPARE was pressed on)
void ReadHoldCard(Facts& f, int tag)
{
    HoldPage& h = f.hold;
    const std::vector<Good>& l = f.goods[kYours];
    h2::WinCard& k = f.card;
    k = {}, f.against.clear(), f.quotes.clear(), f.quoteHere = {}, f.priced = false, f.quotesRead = true;
    h.mounts = h.off = h.throws = h.tags = h.tagged = false, h.id = 0;
    int filter = 0;
    for (size_t i = 0; i < f.filters.size(); ++i)
        filter = f.filters[i].on ? static_cast<int>(i) : filter;
    if (f.row < 0 || f.row >= static_cast<int>(l.size())) // (nothing held of the class: the own ship's card, as the game's window has it)
    {
        const gamedata::ShipFacts s = gamedata::Ship(baseinfo::ShipArch());
        k.name = {h.ship, h2::kToneWord}, k.kind = {h.kind, h2::kToneQuiet}, k.paras = CardText(s.ok ? s.infoIds[1] : 0);
        return;
    }
    const Good& in = l[static_cast<size_t>(f.row)];
    const bool may = h.docked && (filter == dealers::kWeapons || filter == dealers::kExternal || filter == dealers::kInternal); // (inventory_model.h Mountable)
    const std::vector<dealers::Desc> held = dealers::Held();
    if (in.name.empty())
    {
        k.name.s = W()[kWEmptyPoint], k.kind = {in.cls, h2::kToneQuiet};
        std::vector<u32> fits;
        for (const equiprules::Hp& hp : gamedata::ShipHardpoints(baseinfo::ShipArch()))
            if (hp.name == in.hp)
                fits = gamedata::HoldItemsFor(hp);
        for (const dealers::Desc& d : held)
            if (!d.mounted && !h.id && std::find(fits.begin(), fits.end(), d.arch) != fits.end())
                h.id = d.id, k.stats.push_back({W()[kWInHold], {hudinfo::EquipName(d.arch), h2::kToneWord}, {}}), k.stats.back().wrap = 2;
        if (!h.id)
            k.said = {W()[kWNothingFits], h2::kToneQuiet};
        h.mounts = may && h.id;
        return;
    }
    const int id = atoi(in.id.c_str());
    const auto own = std::find_if(held.begin(), held.end(), [id](const dealers::Desc& d) { return d.id == id; });
    if (own == held.end())
        return;
    k.pic = in.pic, k.name.s = in.name, h.id = id;
    const int type = dealers::EquipType(dealers::C().getEquip(own->arch));
    h.mounts = may && type != 0x1A && type != 0x1B, h.off = in.mounted, h.throws = !h.docked && dealers::MayThrow(*own);
    if (filter == dealers::kCommodity)
    {
        k.kind = {W()[kWCommodity], h2::kToneQuiet};
        TradeStats(f, own->arch, false), ReadPrices(f, own->arch);
    }
    else
    {
        CompareStats(f, in, own->arch, false);
        if (k.kind.s.empty())
            k.kind = {f.filters[static_cast<size_t>(filter)].word, h2::kToneQuiet};
        // (one is marked: the one COMPARE was pressed on, else the first of its kind)
        const std::string one = std::to_string(tag);
        if (f.against.size() > 1)
            f.against = {std::find(f.against.begin(), f.against.end(), one) != f.against.end() ? one : f.against[0]};
        if (in.mounted) // (that it is mounted, and what it is set against beside it)
            k.said = {W()[kWMounted], h2::kToneGood};
        for (const Good& q : l)
            if (in.mounted && k.against.empty() && !f.against.empty() && q.id == f.against[0])
                k.against = W()[kWVersus] + L" " + str::Upper(q.name);
        const equiprules::Spec* const s = gamedata::Equip(own->arch);
        h.tags = in.mounted && s && !s->stats.empty(), h.tagged = h.tags && own->arch == gamedata::TaggedCompare();
    }
    k.paras = WordsOf(own->arch, in.name);
}

void ReadMendCard(Facts& f, const MendRow* in)
{
    f.card = {};
    h2::WinCard& k = f.card;
    const gamedata::ShipFacts ship = gamedata::Ship(baseinfo::ShipArch());
    const bool item = in && in->arch, hull = !in || in->hull;
    if (item)
    {
        Good g2;
        g2.name = in->name, g2.cls = ClassWord(in->arch), g2.mounted = in->mounted;
        k.pic = in->pic, k.name.s = in->name;
        CompareStats(f, g2, in->arch, false);
        k.paras = WordsOf(in->arch, in->name);
        f.against.clear();
    }
    else
    {
        k.name.s = hull ? baseinfo::ShipName() : in->name;
        k.kind = {hull ? in ? str::Upper(in->name) : W()[kWShip] : str::Upper(baseinfo::ShipName()), h2::kToneQuiet};
        const float whole = in ? in->whole : ship.ok ? ship.hull : 0;
        if (whole > 0)
            k.stats.push_back({W()[kWArmorWhole], {equiprules::ValueWord(whole), h2::kToneWord}, {}});
        if (hull && ship.ok)
            k.paras = CardText(ship.infoIds[1]);
    }
    if (in)
        k.stats.insert(k.stats.begin(), {W()[kWHealth], HealthText(in->health), {}});
}

// ---- one thing by itself, for a page that is none of the docked ones (the trade in space)
std::wstring ThingKind(u32 arch) { return dealers::ClassOf(arch) == dealers::kCommodity ? W()[kWCommodity] : ClassWord(arch); }
h2::WinCard ThingCard(u32 arch, const std::wstring& name, float health)
{
    Facts f;
    Good g2;
    g2.name = name, g2.cls = ClassWord(arch);
    if (dealers::ClassOf(arch) == dealers::kCommodity)
    {
        f.card.kind = {W()[kWCommodity], h2::kToneQuiet};
        TradeStats(f, arch, false);
    }
    else
        CompareStats(f, g2, arch, false);
    f.card.pic = h2pics::Item(arch), f.card.name.s = name, f.card.paras = WordsOf(arch, name);
    if (health < 1)
        f.card.stats.insert(f.card.stats.begin(), {W()[kWHealth], HealthText(health), {}});
    return f.card;
}

void ReadBasket(Facts& f, int page)
{
    f.items.clear(), f.named.clear(), f.ship = Ship(), f.direct = fitdirect::Ready();
    // (the one reader the other pages use: the server's in single player, the client's copy on a server; -1 unknown. Not the
    // ship's test for a character: a new character has none before its first ship, M01's Manhattan, and the window says $500)
    f.ship.credits = baseinfo::Credits();
    const u32 market = dealers::Market();
    if (!market)
        return;
    const bool trade = page == kMarket;
    f.ship.used = dealers::HoldUsed(), f.ship.cap = dealers::HoldCap();
    if (const u32 ship = dealers::ShipArch())
        f.ship.hps = gamedata::ShipHardpoints(ship);
    const std::vector<dealers::Desc> held = dealers::Held();
    for (const dealers::Desc& d : held) // (as HardpointFor counts them: the game's "BAY" of an item in the hold is no hardpoint)
        if (d.mounted && !d.hp.empty())
            f.ship.mounted.push_back(d.hp);
    const float standing = dealers::Standing();
    const int level = dealers::Level();
    // the dealer's, every class: a pick a filter hides is weighed too
    for (int cls = trade ? dealers::kCommodity : dealers::kWeapons; cls <= (trade ? dealers::kCommodity : dealers::kInternal); ++cls)
        for (const dealers::Row& r : dealers::Rows(trade, cls, standing, level))
        {
            Item i;
            i.side = kTheirs, i.id = KeyOf(kTheirs, std::to_string(r.good)), i.good = trade ? std::to_string(r.good) : std::string();
            i.price = r.price, i.volume = dealers::Volume(r.arch);
            const dealers::Limit lim = dealers::LimitOf(market, r.good, cls, standing, level);
            i.most = lim.most, i.refused = lim.reason ? lim.reason : r.avail ? 0 : -1;
            i.hardpoint = cls == dealers::kWeapons || cls == dealers::kExternal;
            if (const equiprules::Spec* s = i.hardpoint ? gamedata::Equip(r.arch) : nullptr)
                i.hpType = s->type;
            i.mountsAlone = !trade && dealers::GoesOnAlone(r.arch);
            i.kind = i.mountsAlone ? dealers::EquipType(dealers::C().getEquip(r.arch)) : -1;
            Good g2 = SaleOf(r);
            g2.cls = trade ? std::wstring() : ClassWord(r.arch), g2.filter = trade ? -1 : cls;
            if (i.refused > 0)
                g2.why = WhyNot(i.refused, 0, r.arch);
            if (i.refused && g2.why.empty())
                g2.why = dealers::NeedWord(r.arch, exe::DealerLevelGateShow);
            if (i.refused && g2.why.empty())
                g2.why = W()[cls == dealers::kAmmunition ? kWNoLauncher : kWNoHardpoint];
            f.items.push_back(i), f.named.push_back(g2);
        }
    // the player's: what this dealer takes (the trader's goods in the hold; every class of the equipment dealer's)
    for (const dealers::Desc& d : held)
    {
        const int cls = dealers::ClassOf(d.arch);
        if (trade ? cls != dealers::kCommodity || d.mounted : cls < dealers::kWeapons || cls > dealers::kInternal)
            continue;
        const int no = dealers::MaySell(d, trade);
        if (no < 0)
            continue;
        const u32 good = dealers::C().arch2good(d.arch);
        Item i;
        i.side = kYours, i.id = KeyOf(kYours, std::to_string(d.id)), i.good = trade ? std::to_string(good) : std::string();
        i.volume = dealers::Volume(d.arch), i.most = d.count, i.hp = d.mounted ? d.hp : std::string(), i.refused = no;
        if (const equiprules::Spec* s = cls == dealers::kWeapons || cls == dealers::kExternal ? gamedata::Equip(d.arch) : nullptr) // (it may be moved)
            i.hpType = s->type;
        if (dealers::Mgi(market, good))
        {
            const bool used = dealers::InSnap(d.id);
            const dealers::Rate rate = dealers::RateOf(market, d, used);
            i.price = dealers::Credit(market, d, 1, used), i.unit = rate.unit, i.health = rate.health, i.used = rate.used;
        }
        Good g2;
        g2.id = std::to_string(d.id), g2.pic = h2pics::Item(d.arch), g2.name = hudinfo::EquipName(d.arch), g2.count = d.count, g2.mounted = d.mounted;
        g2.cls = trade ? std::wstring() : ClassWord(d.arch), g2.filter = trade ? -1 : cls, g2.hp = i.hp, g2.price = i.price, g2.health = trade ? 1.0f : d.health;
        if (no)
            g2.why = WhyNot(0, no, 0);
        f.items.push_back(i), f.named.push_back(g2);
    }
    // (the most rows either list may show: the equipment's largest class on a side; the trader's goods and, under them, those held that
    // are not his - a hold after buying one of each)
    size_t of[2][dealers::kCommodity + 1] = {}, most = f.own.size();
    for (size_t i = 0; i < f.items.size(); ++i)
    {
        const Item& q = f.items[i];
        const bool twice = trade && q.side == kYours && std::any_of(f.items.begin(), f.items.end(), [&](const Item& o) { return o.side == kTheirs && o.good == q.good; });
        size_t& n = of[trade ? kTheirs : q.side][std::min(static_cast<int>(dealers::kCommodity), std::max(0, f.named[i].filter))];
        n += twice ? 0 : 1, most = std::max(most, n);
    }
    Listed(f, most);
}
} // namespace h2dock
