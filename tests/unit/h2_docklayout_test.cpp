// The LOG page as it is laid out (h2_dockfill.h DescribeLog; the sizing rule, h2\h2_window.h; the facts of a card, h2\h2_card.cpp
// WinFactsOf), at box sizes that take its second arrangement and that do not: one form for a screen and a size, whatever the page holds;
// its panes whole and apart; of the places only whole names, none without its heading and no heading without one, the count the places
// shown, their kinds on all of them or on none. Then every other page (ThePanels): nothing it shows moves a panel.
#include "../../modules/hud/src/h2/h2_edges.h"
#include "../../modules/hud/src/h2/h2_frame.h"
#include "../../modules/hud/src/h2/h2_kinds.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/h2/h2_window.h"
#include "../../modules/hud/src/h2/h2_winkit.h"
#include "../../modules/hud/src/h2/h2_winlay.h"
#include "../../modules/hud/src/h2/h2_winlook.h"
#include "../../modules/hud/src/h2_dockfill.h"
#include "../../modules/hud/src/reticle_view.h"

#include "h2_layout_fixture.h"
#include "test.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

namespace h2test
{
bool BoxFace(void*, int px, render::Raster& r);
}

namespace
{
bool ArchSolve(float W, float H, reticleview::Geometry& g)
{
    reticleview::Size s;
    s.W = W, s.H = H, s.fit = 1;
    return reticleview::Solve(s, false, g);
}
std::string TextOf(const std::string& path)
{
    std::ifstream f(path, std::ios::binary);
    std::ostringstream text;
    text << f.rdbuf();
    return text.str();
}
const wchar_t* const kTwoLines = L"Kensington Shipping Platform And Its Docking Rings"; // (50 letters: wider than the narrow card beside its range)
const wchar_t* const kObjective = L"Meet Juni and Sinclair in Space outside Baxter Research Station"; // (the missions' longest step)

h2dock::Facts LogOf(int entries, int places, bool objective, const wchar_t* zone)
{
    h2dock::Facts f;
    auto w = std::make_shared<h2dock::Words>();
    w->Read([](uint32_t) { return std::wstring(); }, [](const std::wstring& s) { return s; });
    f.words = w, f.page = h2dock::kLog;
    f.log.assign(static_cast<size_t>(entries), {L"", L"Go there.", false, false}), f.listed = entries;
    f.hereSystem = L"New York", f.herePlace = zone, f.hereDocked = places == 0, f.shipName = L"Starflier";
    if (objective)
        f.objective = kObjective;
    f.places = std::min(places, h2dock::kNearMost), f.nearCount = places;
    for (int i = 0; i < f.places; ++i)
        f.nearby.push_back({i ? L"Fort Bush" : kTwoLines, L"STATION: BAR", L"12.3 km"});
    return f;
}

// what stands of a card of facts: its lines in a room `w` wide and `high`
void Facts(h2::Painter& p, const h2::WinSizes& z, const h2::WinCard& k, float w, float high, int places)
{
    const h2::WinFacts a = h2::WinFactsOf(p, z, k, w, high);
    int shown = 0, kinds = 0;
    std::wstring name, count;
    bool under = false;
    for (const h2::WinFact& q : a.lines)
    {
        CHECK(q.label.find(L"...") == std::wstring::npos);
        const bool place = under && !q.s->apart; // (the ship's line after the places is none of them: WinStat::apart)
        if (!q.s->shownOf.empty())
            under = true, count = q.value.s;
        else if (place && !q.second)
            ++shown, kinds += q.label.size() > q.s->label.size(), name = q.label;
        else if (place)
            name += L" " + q.label;
        if (place && q.s->shownOf.empty() && (&q == &a.lines.back() || !(&q)[1].second)) // (the name's last line: all of it stands)
            CHECK(name == q.s->label || name == q.s->label + q.s->after);
    }
    if (!a.lines.empty() && a.lines.back().s->wrap > 1) // (words of more lines cut short are left out whole: no half sentence, no sign for more)
    {
        const h2::WinFacts whole = h2::WinFactsOf(p, z, k, w, 1e6f);
        const h2::WinStat* s = a.lines.back().s;
        const auto of = [&](const h2::WinFacts& x) { return std::count_if(x.lines.begin(), x.lines.end(), [&](const h2::WinFact& q) { return q.s == s; }); };
        CHECK(of(a) == of(whole));
    }
    CHECK(!places || shown || !under);
    CHECK(!under || count == std::to_wstring(shown) + L" OF " + std::to_wstring(places));
    CHECK(!kinds || kinds == shown);
}

// Every other page by the one sizing rule (h2_window.h WinPaneBy): whatever its rows, its filter or its tab show and whatever the card in
// hand says, its panels stand where they stood; whole on the screen, apart, a list never shorter than what stands beside it
std::vector<h2dock::Facts> VariantsOf(int page, int side)
{
    using namespace h2dock;
    h2dock::Facts f;
    auto w = std::make_shared<Words>();
    w->Read([](uint32_t) { return std::wstring(); }, [](const std::wstring& s) { return s; });
    f.words = w, f.page = page, f.side = side, f.listed = 8, f.ship.credits = 500000, f.place = L"PLANET MANHATTAN", f.room = L"TRADER";
    const std::wstring lots(600, L'a'), few = L"Short.";
    h2::WinCard full;
    full.name.s = L"Adv. Brigandine H. F. Shield", full.kind.s = L"CLASS 4", full.pic = 1, full.said.s = L"NOT ENOUGH ROOM", full.paras = h2::PlainParas(lots);
    for (int i = 0; i < 8; ++i)
    {
        full.stats.emplace_back();
        full.stats.back().label = L"HULL DAMAGE", full.stats.back().value.s = L"136 /S";
    }
    full.verb.s = L"SELL", full.price.s = L"$45", full.amount.s = L"1 OF 20";
    std::vector<h2dock::Facts> out;
    if (page == kMarket || page == kEquipment || page == kRepair)
        for (const int rows : {0, 1, 8})
            for (const bool bare : {false, true})
            {
                h2dock::Facts q = f;
                for (int i = 0; i < rows; ++i)
                {
                    Good g;
                    g.id = std::to_string(i), g.pic = i, g.name = L"Good", g.price = 100;
                    q.goods[kTheirs].push_back(g), q.mends.push_back({g.id, L"Hull", 0.5f, 100, true});
                    if (i < 2)
                        q.goods[kYours].push_back(g);
                }
                if (page == kEquipment)
                    q.filters = {{"0", L"WEAPONS", rows == 8, 0, "a"}, {"1", L"AMMO", rows < 8, 0, "b"}};
                q.sending = bare && page == kRepair;
                if (rows && !bare)
                    q.card = full;
                else if (rows)
                    q.card.name.s = L"Good";
                out.push_back(q);
                for (const int quotes : {0, 1, 40}) // (BEST PRICES opens in the resting list's place, either side's: no panel moves)
                    if (page == kMarket && rows)
                    {
                        h2dock::Facts o = q;
                        o.prices = o.priced = o.quotesRead = true, o.cap = 20, o.quoteVolume = 1;
                        for (int i = 0; i < quotes; ++i)
                        {
                            screens::Quote b;
                            b.base = L"Battleship Missouri, Long Name", b.system = L"Omicron Alpha", b.price = 50 + i;
                            o.quotes.push_back(b);
                        }
                        out.push_back(o);
                    }
            }
    else if (page == kStatus)
        for (const int rows : {0, 1, 8})
        {
            h2dock::Facts q = f;
            q.answered = true, q.filters = {{"0", L"ALL", rows == 8}, {"1", L"ENEMIES", rows == 1}, {"2", L"INDIFFERENT"}, {"3", L"FRIENDS", rows == 0}};
            for (int i = 0; i < rows; ++i)
                q.standings.push_back({std::to_string(i), L"Liberty Security Force, Inc.", 0.2f * static_cast<float>(i) - 0.8f, 0});
            q.card.name.s = L"Navy", q.card.paras = h2::PlainParas(rows == 1 ? lots : few), q.pilot = {{L"LEVEL", {L"4"}}, {L"WORTH", {L"$5"}}};
            out.push_back(q);
        }
    else if (page == kShips)
        for (const int kase : {0, 1, 2, 3}) // (a ship he may buy; one refused, few words; none chosen yet; one on sale and no number read)
        {
            h2dock::Facts q = f;
            q.sale.read = true, q.sale.own = L"Starflier", q.sale.credits = 500000, q.sale.hull = 4800, q.sale.budget = 506750, q.row = kase == 2 ? -1 : 0;
            for (int i = 0; i < (kase == 3 ? 1 : kShipOffers); ++i)
                q.sale.offers.push_back({L"Anubis", L"Very Heavy Fighter", 7600 + i, 0, kase == 1 ? L"NEEDS LEVEL 12" : L""});
            q.sale.may = kase == 0, q.sale.words = h2::PlainParas(kase == 1 ? few : lots), q.sale.need = kase == 3 ? L"NOT ENOUGH CREDITS" : L"";
            for (int i = 0; i < (kase == 3 ? 0 : kShipNumbers); ++i)
            {
                q.sale.against.emplace_back();
                q.sale.against.back().label = L"SHIELD BATTERIES", q.sale.against.back().value.s = L"19", q.sale.against.back().change.s = L"+5";
            }
            out.push_back(q);
        }
    else // (the JOB BOARD and the NEWS: the one the other's tab)
        for (const int rows : {0, 1, 8})
            for (const int kase : {0, 1, 2}) // (an offer; that one refused; a story)
            {
                h2dock::Facts q = f;
                q.page = kase == 2 ? kNewsPage : kJobBoard, q.refused = kase == 1, q.refusal = L"You may not accept a mission while on another mission.";
                q.filters = {{"jobs", L"JOB BOARD 8", kase < 2}, {"news", L"NEWS 3", kase == 2}}, q.noticeEmpty = L"No jobs.";
                q.ticker = kase == 2 ? L"Fifty words of news go by. " : L"";
                for (int i = 0; i < rows; ++i)
                {
                    Notice n;
                    n.id = std::to_string(i), n.icon = n.pic = 1, n.title = L"Liberty Navy", n.text = rows == 1 ? few : lots, n.dest = L"New York", n.reward = L"$2,050";
                    q.notices.push_back(n);
                }
                q.row = rows ? 0 : -1, out.push_back(q);
            }
    return out;
}
// WHO SPEAKS ON A PAGE stands in the flight's own drawer (OW 2605-2611): of the rooms' tabs where those cross the middle of the top edge, one
// outline with them, else out of the edge between the page's title and its tabs, over neither; over the page's panels, taking no press from
// them; it opens and shuts, the tabs' outline going down round it and back
void TheSaid(h2::Model& m, const h2::FrameIn& base)
{
    const h2::EdgesLook edges;
    h2::FrameIn in = base;
    in.edges = &edges;
    std::string why;
    int seen[2] = {}, apart = 0; // (out of the edge; from the tabs)
    for (const auto& sz : {std::pair<int, int>{800, 600}, {1024, 768}, {1280, 800}, {1280, 1024}, {1920, 1080}, {3840, 2160}, {3440, 1440}})
        for (int size = 0; size < h2::kSizeSteps; ++size)
            for (const int tabs : {5, 11})
                for (const int page : {h2dock::kBar, h2dock::kMarket, h2dock::kStatus})
                {
                    const float W = static_cast<float>(sz.first), H = static_cast<float>(sz.second);
                    m.given.W = sz.first, m.given.H = sz.second, m.given.hudSize = size;
                    h2dock::Facts f = page == h2dock::kBar ? LogOf(0, 0, false, L"New York") : VariantsOf(page, h2dock::kTheirs).back();
                    f.page = page, f.place = L"PLANET MANHATTAN", f.room = L"COMMODITY TRADER", f.rooms.clear();
                    for (int i = 0; i < tabs; ++i)
                        f.rooms.push_back({std::to_string(i), i % 2 ? L"INVENTORY" : L"BAR", i == 0});
                    m.windows.clear();
                    h2dock::Describe(f, m.windows);
                    h2::Frame fr;
                    const h2::ElementOut* e = nullptr;
                    h2::ChatLine line;
                    line.who.Set(L"Dr. Jane Peterson"), line.text.Set(L"Oh, sorry. I'd love to work with you, but I don't run a charity. Come back later.");
                    line.cls.Set(1), line.rel.Set(0), line.rgb.Set(0xF2E3B3), line.live.Set(3);
                    m.edges.spoken.clear();
                    const auto run = [&](float from, float seconds) {
                        for (int i = 0; i < static_cast<int>(seconds * 30 + 0.5f); ++i)
                        {
                            m.given.t += 1 / 30.0;
                            if (from >= 0)
                                line.age.Set(from + static_cast<float>(i) / 30), m.edges.spoken.assign(1, line);
                            if (!fr.Build(m, in, why))
                                return false;
                        }
                        e = fr.Find("spoken");
                        return e != nullptr;
                    };
                    CHECK(run(-1, 0.2f) && !e->shown);
                    CHECK(run(0, 0.1f) && e->shown && e->grow.now[3] < e->grow.to[3] - 1); // (it opens)
                    CHECK(run(0.1f, 1.5f) && e->shown && e->grow.now[3] == e->grow.to[3]);
                    if (page == h2dock::kBar && tabs == 5) // (standing, it measures its own words as in flight, and none of the page's)
                    {
                        CHECK(fr.Build(m, in, why));
                        h2::Model flown = m;
                        flown.windows.clear(), flown.given.scene = h2::kSceneFlight;
                        h2::Frame of;
                        for (int i = 0; i < 40; ++i)
                            {
                            flown.given.t += 1 / 30.0;
                            CHECK(of.Build(flown, in, why));
                        }
                        const h2::ElementOut* f2 = of.Find("spoken");
                        CHECK(f2 && f2->shown && of.cost.lookups > 0 && fr.cost.lookups <= of.cost.lookups);
                        if (fr.cost.lookups > of.cost.lookups)
                            printf("  SAID %dx%d size %d: %zu letters looked up on the page, %zu in flight\n", sz.first, sz.second, size, fr.cost.lookups, of.cost.lookups);
                    }
                    if (!e->shown)
                    {
                        printf("  SAID %dx%d size %d tabs %d page %d: %s\n", sz.first, sz.second, size, tabs, page, e->gave.c_str());
                        continue;
                    }
                    h2::Lists out;
                    h2::Atlas atlas;
                    h2::Painter p(out, atlas, *in.fonts, h2::BaseLook(), fr.U(), h2::kSmallest * fr.U(), H / 1080.0f);
                    p.SetScene(fr.SceneNow()); // (the words as wide as the frame has them)
                    h2::TopPanels kept;
                    const std::vector<h2::TopPanel>& heads = h2::TopPanelsOf(m, in, p, fr.U(), W, H, kept);
                    CHECK(heads.size() == 2);
                    const unsigned long long asked = atlas.lookups;
                    CHECK(asked > 0 && &h2::TopPanelsOf(m, in, p, fr.U(), W, H, kept) == &heads && atlas.lookups == asked); // (unchanged: not laid out again)
                    if (heads.size() != 2 || heads[0].x1 >= heads[1].x0) // (the test's wide letters on the smallest screens: the page's own two over one another)
                        continue;
                    ++apart;
                    const h2::ElementOut* from = e->hangsFrom ? fr.Find(e->hangsFrom) : nullptr;
                    ++seen[from != nullptr];
                    CHECK(from ? from->down > 0 && e->joins > 0 && e->pass == from->pass : e->y0 == 0 && e->atEdge);
                    for (const h2::TopPanel& q : heads)
                    {
                        const bool its = from && from->row->id[6] - '0' == q.window;
                        CHECK(!(q.x0 < W / 2 && q.x1 > W / 2) || its);
                        CHECK(its ? e->x0 == q.x0 && e->x1 == q.x1 && fabsf(e->y0 + e->joins - q.y1) < 0.6f && fabsf(from->down - (e->y1 - q.y1)) < 0.6f
                                  : e->x1 <= q.x0 || e->x0 >= q.x1 || e->y0 >= q.y1);
                    }
                    CHECK(e->x0 >= 0 && e->x1 <= W && e->y1 < 0.45f * H && e->pass == h2::kPassAtop && e->hits.empty());
                    CHECK(run(3, 1.5f) && !e->Drawn());
                    for (const h2::ElementOut& o : fr.els)
                        CHECK(o.grow.hung == 0 && o.down == 0);
                }
    CHECK(seen[0] > 0 && seen[1] > 0 && apart > 60);
    m.edges.spoken.clear();
}
void ThePanels(h2::Model& m, const h2::FrameIn& in)
{
    std::string why;
    for (const auto& sz : {std::pair<int, int>{1024, 768}, {1280, 800}, {1280, 1024}, {1920, 1080}, {3440, 1440}})
        for (int size = 0; size < h2::kSizeSteps; ++size)
            for (const auto& [page, side] : {std::pair<int, int>{h2dock::kMarket, h2dock::kTheirs}, {h2dock::kMarket, h2dock::kYours}, {h2dock::kEquipment, h2dock::kTheirs},
                                             {h2dock::kEquipment, h2dock::kYours}, {h2dock::kRepair, h2dock::kTheirs}, {h2dock::kStatus, h2dock::kTheirs}, {h2dock::kJobBoard, h2dock::kTheirs},
                                             {h2dock::kShips, h2dock::kTheirs}})
            {
                m.given.W = sz.first, m.given.H = sz.second, m.given.hudSize = size;
                std::vector<h2::HitBox> first;
                for (const h2dock::Facts& f : VariantsOf(page, side))
                {
                    m.windows.clear();
                    h2dock::Describe(f, m.windows);
                    h2::Frame fr;
                    CHECK(fr.Build(m, in, why));
                    std::vector<h2::HitBox> now;
                    float lists = 0, cards = 0;
                    const bool ships = page == h2dock::kShips; // (its list stands over a card; the ship's own room is a panel like the others)
                    for (const h2::ElementOut& e : fr.els)
                        for (const h2::HitBox& b : e.hits)
                            if (const int part = h2::WinHitOf(b.subject).part; e.shown && (part == h2::kPartList || part == h2::kPartCard || (ships && part == h2::kPartView && h2::WinHitOf(b.subject).index == 0)))
                            {
                                now.push_back(b);
                                float& foot = part == h2::kPartList ? lists : cards;
                                foot = std::max(foot, b.y1);
                                CHECK(b.x0 >= 0 && b.y0 >= 0 && b.x1 <= static_cast<float>(sz.first) && b.y1 <= static_cast<float>(sz.second));
                            }
                    CHECK(now.size() >= 2 && (ships || lists >= cards - 1));
                    for (size_t i = 0; i < now.size(); ++i)
                        for (size_t j = i + 1; j < now.size(); ++j)
                            CHECK(now[i].x1 + 1 <= now[j].x0 || now[j].x1 + 1 <= now[i].x0 || now[i].y1 + 1 <= now[j].y0 || now[j].y1 + 1 <= now[i].y0);
                    // (the side in hand is the same in every variant: the list in hand alone may be wider than the other, OW 17 Dec)
                    CHECK(first.empty() || first.size() == now.size());
                    for (size_t i = 0; i < first.size() && i < now.size(); ++i)
                        CHECK(now[i].x0 == first[i].x0 && now[i].y0 == first[i].y0 && now[i].x1 == first[i].x1 && now[i].y1 == first[i].y1);
                    first = first.empty() ? now : first;
                }
            }
}
// (the test's square letters as wide as the base look's face, the widest of all, its narrow letters narrower: "Liberty Security Force, New York" is
// 327 px there at 1280x1024 Large, measured on the bench)
bool RealFace(void* v, int px, render::Raster& r)
{
    const bool ok = h2test::BoxFace(v, px, r);
    for (render::RasterGlyph& g : r.glyphs)
        g.g.advance = g.g.advance * 7 / 10 - (wcschr(L" fijlrt", g.c) ? 1 : 0), g.g.w = std::min(g.g.w * 7 / 10, g.g.advance);
    return ok;
}
// A PAGE HIDES NOTHING WITHOUT A WORD (flight 7, 23 Dec 2026: two of a ship's nine numbers and no description at three sizes, "Liberty Security Force,
// New York..." at every one, a carted gun without its place), at every size: each card that says something stands; its numbers all stand; its long
// words stand, whole or with their bar; a list's rows say their names whole and a carted one its place, and the rows past its foot have their bar
std::vector<h2dock::Facts> RealPages(int page)
{
    using namespace h2dock;
    h2dock::Facts f = VariantsOf(page, kTheirs).front();
    f.row = 0;
    if (page == kJobBoard)
    {
        f.notices.clear(), f.filters.clear();
        for (const auto& [who, where, kind, level, reward] : {std::tuple{L"Liberty Police, Inc.", L"New York System", L"Kill Ships", L"1", L"$2,050"},
                                                              {L"Liberty Security Force", L"New York System", L"Capture Prisoner", L"2", L"$2,550"},
                                                              {L"Orbital Spa and Cruise Lines", L"Edinburgh System", L"Destroy Installation", L"19", L"$100,000"}})
        {
            Notice n;
            n.id = std::to_string(f.notices.size()), n.icon = 1, n.title = who, n.dest = where, n.word = kind, n.reward = reward, n.text = L"Go there.";
            n.terms = {{L"DIFFICULTY", level}, {L"REWARD", std::wstring(reward).substr(1)}};
            f.notices.push_back(n);
        }
        return {f};
    }
    if (page == kEquipment) // (a gun put in the cart for a place: YOUR SHIP not in hand, so at its narrowest)
    {
        f.goods[kTheirs].clear(), f.own.clear();
        const auto thing = [&](int side, const char* id, const wchar_t* name, const char* hp) {
            Good g;
            g.id = id, g.pic = 1, g.name = name, g.cls = L"CLASS 1", g.price = 500, g.hp = hp, g.mounted = side == kYours && *hp;
            Item i;
            i.id = KeyOf(side, id), i.side = side, i.price = 500, i.most = 1, i.hpType = "hp_gun_special_1", i.hardpoint = side == kTheirs, i.hp = hp;
            f.items.push_back(i), f.named.push_back(g);
            (side == kTheirs ? f.goods[kTheirs] : f.own).push_back(g);
        };
        thing(kTheirs, "1", L"Lavablade Mk I", ""), thing(kYours, "9", L"Justice Mk I", "hpweapon01");
        for (const char* hp : {"hpweapon01", "hpweapon02", "hpweapon03"})
            f.ship.hps.push_back({hp, {"hp_gun_special_1"}});
        for (const char* hp : {"hpweapon02", "hpweapon03"})
        {
            Good empty;
            empty.hp = hp, empty.cls = L"GUN/MISSILE CLASS 4", f.own.push_back(empty);
        }
        thing(kYours, "8", L"Experimental Troop Enhancement Research", "");
        f.names = {{"hpweapon02", L"RIGHT WING"}}, f.ship.mounted = {"hpweapon01"};
        f.basket = {{KeyOf(kTheirs, "1"), 1, "hpweapon02", true}};
        // (its classes with LB and RB at their ends, the hand on either side)
        f.filters = {{"0", L"WEAPONS", true, 0, "a"}, {"1", L"AMMO", false, 0, "b"}, {"2", L"EXTERNAL", false, 0, "c"}, {"3", L"INTERNAL", false, 0, "d"}};
        f.keys[kInFilterBack].glyph.Set(4), f.keys[kInFilter].glyph.Set(5), f.keys[kInClose].glyph.Set(1);
        CartRows(f), BasketCard(f);
        h2dock::Facts mine = f;
        mine.side = kYours, CartRows(mine), BasketCard(mine);
        return {f, mine};
    }
    const wchar_t* const longest = L"07A 'Anubis' The Order Very Heavy Fighter\n\nBuilt from the ground up by a corps of engineers, it is a one-of-a-kind class of ship. It has been "
                                   L"completely outfitted for optimal performance in combat, with the best possible balance of power, armor, and weapon extensibility. It is used to "
                                   L"infiltrate, secure, and, if need be, destroy whatever stands in the way, by pilots who have trained for nothing else for years.";
    f = VariantsOf(page, kTheirs)[0];
    std::vector<h2dock::Facts> out;
    for (const bool may : {false, true})
    {
        const wchar_t* const no = may ? L"" : L"NEEDS LEVEL 4"; // (what he may not buy says why, and has no BUY)
        f.sale.offers = {{L"Patriot", L"Light Fighter", 7600, 0, no}, {L"Startracker", L"Light Fighter", 17020, 0, no}, {L"Rhino", L"Freighter", 9170, 0, no}};
        f.sale.may = may, f.sale.need = may ? L"" : L"NEEDS LEVEL 4, YOU: LEVEL 0", f.sale.words = h2::PlainParas(may ? L"A light fighter." : longest);
        out.push_back(f);
    }
    return out;
}
// (`before`: with none of the rules that cured it - no pane names a least, no row takes a third line -, when each of the three pages must be caught)
void HidesNothing(h2::Model& m, h2::FrameIn in, bool before)
{
    h2::FontSource face;
    face.raster = RealFace, in.fonts = &face;
    std::string why;
    int judged = 0, three = 0, heads = 0, leads[2] = {};
    std::map<int, int> hidden; // by page
    for (const auto& sz : {std::pair<int, int>{800, 600}, {1024, 768}, {1280, 800}, {1280, 1024}, {1920, 1080}, {3440, 1440}})
        for (int size = 0; size < h2::kSizeSteps; ++size)
            for (const int page : {h2dock::kJobBoard, h2dock::kShips, h2dock::kEquipment})
                for (const h2dock::Facts& f : RealPages(page))
                {
                    const float W = static_cast<float>(sz.first), H = static_cast<float>(sz.second);
                    m.given.W = sz.first, m.given.H = sz.second, m.given.hudSize = size, m.windows.clear();
                    h2dock::Describe(f, m.windows);
                    for (h2::WinPane& q : m.windows[0].panes)
                        if (before)
                            q.least = q.leastW = q.ofLeast = 0, q.last = q.heading = false;
                    const auto held = [&](bool ok) {
                        hidden[page] += ok ? 0 : 1;
                        if (!before)
                            CHECK(ok);
                    };
                    h2::Frame fr;
                    CHECK(fr.Build(m, in, why));
                    const h2::Window& w = m.windows[0];
                    const h2::ElementOut* e = fr.Find("window0");
                    CHECK(e != nullptr);
                    if (!e)
                        return;
                    const auto stands = [&](int part, int at) {
                        return std::any_of(e->hits.begin(), e->hits.end(), [&](const h2::HitBox& b) { const h2::WinHit h = h2::WinHitOf(b.subject); return h.part == part && h.at == at; });
                    };
                    const auto lost = [&](const std::string& what, const std::wstring& of) { before ? 0 : printf("  HIDDEN %dx%d size %d page %d: %s \"%ls\"\n", sz.first, sz.second, size, page, what.c_str(), of.c_str()); };
                    h2::Lists out;
                    h2::Atlas atlas;
                    h2::Painter p(out, atlas, face, h2::BaseLook(), fr.U(), h2::kSmallest * fr.U(), H / 1080.0f);
                    p.SetScene(fr.SceneNow());
                    const h2::ReadingAs reads(p);
                    h2::WinSizes z(p, *in.windows, fr.U(), H, h2::EdgeGapPx(*in.layout, H));
                    const h2::Lay lay = h2::LayOf(p, in, m, z, w, W, H, h2::FoldCard(w) ? (f.side == h2dock::kYours ? 1.0f : 0.0f) : -1.0f);
                    z.Facts(p, lay.factStep);
                    for (size_t i = 0; i < w.panes.size(); ++i)
                    {
                        const h2::WinPane& q = w.panes[i];
                        const h2::Box4 at = lay.spots[i].in;
                        if (q.kind == h2::kPaneCard)
                        {
                            const h2::WinCard& k = w.cards[static_cast<size_t>(q.at)];
                            if (k.paras.empty() && k.stats.empty())
                                continue;
                            ++judged;
                            const bool panel = stands(h2::kPartCard, q.at), words = k.paras.empty() || k.folded || stands(h2::kPartText, q.at);
                            held(panel && words);
                            if (!panel || !words)
                                lost(panel ? "no line of the words of" : "the panel of", k.name.s);
                            if (!panel || k.stats.empty() || q.by != h2::kByFacts)
                                continue;
                            const int all = static_cast<int>(k.stats.size()), said = h2::CardStatsShown(p, z, k, at);
                            held(said == all);
                            if (said != all)
                                lost(std::to_string(all - said) + " of " + std::to_string(all) + " numbers of", k.name.s);
                        }
                        else if (q.kind == h2::kPaneList)
                        {
                            const h2::WinList& l = w.lists[static_cast<size_t>(q.at)];
                            const float wide = lay.least > 0 ? lay.least : at.x1 - at.x0;
                            const h2::RowsSay say = before ? h2::RowsSay() : h2::RowsOf(p, z, l, wide);
                            const h2::WinListLay a = h2::LayList(p, z, l, at, 0, say);
                            leads[say.lead] += page == h2dock::kShips;
                            // (its tabs, and the signs at their ends, inside its panel's clear room)
                            float x0 = 1e9f, x1 = 0;
                            for (const h2::HitBox& b : e->hits)
                                if (const h2::WinHit h = h2::WinHitOf(b.subject); h.part == h2::kPartFilter && h.at == q.at)
                                    x0 = std::min(x0, b.x0), x1 = std::max(x1, b.x1);
                            if (x1 > 0)
                            {
                                // (a tab's box reaches as far past its picture at its right as at its left, where the row starts after LB)
                                const float past = std::max(0.0f, at.x0 + a.tabsIn - x0), over = x1 - past + h2::TabKeyRoom(p, z, l.tabs, l.prev, l.next) - at.x1;
                                ++heads, held(over <= 1);
                                if (over > 1)
                                    lost(std::to_string(static_cast<int>(over)) + " px of its tabs' row past the panel of", l.title.s);
                            }
                            for (int r = 0; r < static_cast<int>(l.rows.size()); ++r)
                            {
                                const h2::WinRow& row = l.rows[static_cast<size_t>(r)];
                                const h2::RowShown s = h2::RowOf(p, z, l, a, at, r, lay.least);
                                ++judged, three += say.Of(r) > 2;
                                const std::wstring sub = !say.lead || row.lead.empty() ? row.sub.s : row.sub.s.empty() ? row.lead : row.lead + L" \x00B7 " + row.sub.s;
                                // (a name on two lines may leave the card to say what is under it, OW 2226: not a carted row's place, nor an offer's giver)
                                const bool may = s.sub.empty() && !(row.marks & h2::kMarkPicked) && page == h2dock::kEquipment;
                                const bool whole = s.name == row.name.s && (s.sub == sub || may);
                                held(whole);
                                if (!whole)
                                    lost("a row reads", s.name + L" / " + s.sub);
                            }
                            held(a.shown >= static_cast<int>(l.rows.size()) || stands(h2::kPartTrack, h2::kBarList + q.at));
                        }
                    }
                }
    for (const int page : {h2dock::kShips, h2dock::kJobBoard, h2dock::kEquipment})
        CHECK((hidden[page] > 0) == before);
    if (before)
        return;
    CHECK(judged > 300 && three > 0 && heads > 0 && leads[0] > 0 && leads[1] > 0); // (rows of three lines, a class on every row and on none: all were seen)
}
} // namespace

// a game text's runs, by the letters of the paragraph its lines make (h2_dockfill_info.h Add): a ship's name slanted, across the blanks
// taken off a line's start and a second line; a warning's bold, underline and colour, each on its own letters alone
static void StyledWords()
{
    const auto para = [](std::initializer_list<inforules::Run> runs) {
        inforules::Para p;
        p.runs = runs;
        return p;
    };
    std::vector<h2::WinPara> out;
    bool gap = false;
    h2dock::Add(out, para({{L"  The Battleship ", 0}, {L"Missouri", inforules::kItalic}, {L" is", 0}}), gap);
    h2dock::Add(out, para({{L"Norfolk", inforules::kItalic}}), gap);
    // (0x0000FF00: #FF0000 as the game's records have it, 0xBBGGRR00)
    constexpr u32 kRed = 0x0000FF00;
    h2dock::Add(out, para({{L"RED", kRed | inforules::kBold}, {L" or ", 0}, {L"both", inforules::kUnderline | inforules::kItalic}}), gap);
    CHECK(out.size() == 1 && out[0].text.s == L"The Battleship Missouri is\nNorfolk\nRED or both" && out[0].text.tone == h2::kToneWord);
    // the letters of the first paragraph that `is` holds for, the others dots
    const auto shown = [](const h2::WinPara& a, auto is) {
        std::wstring s;
        for (size_t i = 0; i < a.text.s.size(); ++i)
        {
            h2::WinPiece as;
            for (const h2::WinPiece& q : a.pieces)
                as = q.at <= static_cast<int>(i) ? q : as;
            s += is(as) ? a.text.s[i] : L'.';
        }
        return s;
    };
    CHECK(shown(out[0], [](const h2::WinPiece& q) { return (q.style & h2::kStyleItalic) != 0; }) == L"...............Missouri....Norfolk........both");
    CHECK(shown(out[0], [](const h2::WinPiece& q) { return (q.style & h2::kStyleBold) != 0; }) == L"...................................RED........");
    CHECK(shown(out[0], [](const h2::WinPiece& q) { return (q.style & h2::kStyleUnder) != 0; }) == L"..........................................both");
    CHECK(shown(out[0], [](const h2::WinPiece& q) { return q.rgb != 0; }) == L"...................................RED........");
    // (the card's red as light as a name on the glass, red still)
    for (const h2::WinPiece& q : out[0].pieces)
        CHECK(!q.rgb || (h2::SrgbLum(static_cast<uint32_t>(q.rgb)) >= h2::kNameFloorL && (q.rgb >> 16) == 0xFF && (q.rgb >> 8 & 0xFF) < 0xC0));
    // a card whole, its plain words the rule: its name's line cut off them, a blank line kept
    const std::vector<inforules::Para> card = {para({{L"Missouri", inforules::kBold}}), para({}), para({{L"A ", 0}, {L"ship", inforules::kItalic}}), para({}), para({{L"CLASSIFIED ", kRed}})};
    const std::vector<h2::WinPara> whole = h2dock::Whole(L"A ship\n\nCLASSIFIED", card);
    CHECK(whole.size() == 1 && whole[0].text.s == L"A ship\n\nCLASSIFIED");
    CHECK(shown(whole[0], [](const h2::WinPiece& q) { return (q.style & h2::kStyleItalic) != 0; }) == L"..ship............");
    CHECK(shown(whole[0], [](const h2::WinPiece& q) { return q.rgb != 0; }) == L"........CLASSIFIED");
    CHECK(h2dock::Whole(L"Another text", card)[0].pieces.empty() && h2dock::Whole(L"", card).empty() && h2dock::Whole(L"A ship", {})[0].pieces.empty());
    h2dock::Add(out, para({}), gap), h2dock::Add(out, para({{L"all upright", 0}}), gap);
    CHECK(out.size() == 2 && out[1].pieces.empty()); // (no piece where nothing slants: drawn as ever)
}

void Test_h2_docklayout()
{
    StyledWords();
    const std::string data = g_test.fixtures + "\\..\\..\\..\\modules\\hud\\data\\looks\\windows.tsv";
    h2::WinLook look;
    std::string why;
    CHECK(h2::ReadLook(TextOf(data), "", look, why));
    h2::FontSource src;
    src.raster = h2test::BoxFace;
    h2::FrameIn in;
    in.fonts = &src, in.look = &h2::BaseLook(), in.area = true, in.archSolve = ArchSolve, in.layout = &ShippedLayout(), in.windows = &look;
    h2::Model m;
    CHECK(h2text::Read(TextOf(g_test.fixtures + "\\hud2core\\dock_live_market.txt"), m, why));

    int forms[2] = {};
    for (const auto& sz : {std::pair<int, int>{800, 600}, {1280, 1024}, {1920, 1080}, {3440, 1440}})
        for (int size = 0; size < h2::kSizeSteps; ++size)
        {
            m.given.W = sz.first, m.given.H = sz.second, m.given.hudSize = size;
            int form = -1; // (0 the place card under the entry, 1 beside it)
            for (const int places : {0, 1, 2, 8, 100})
                for (const int kase : {0, 1, 2}) // (one entry and no objective; many and the longest one; that, where the place's name is long)
                {
                    const h2dock::Facts f = LogOf(kase ? 40 : 1, places, kase > 0, kase == 2 ? L"The Badlands Of The Outer Jersey Debris Field" : L"Debris");
                    m.windows.clear();
                    h2dock::Describe(f, m.windows);
                    const auto at = std::find_if(m.windows.begin(), m.windows.end(), [](const h2::Window& q) { return q.id == "log"; });
                    CHECK(at != m.windows.end() && at->cards.size() == 2);
                    if (at == m.windows.end() || at->cards.size() != 2)
                        return;
                    const int window = static_cast<int>(at - m.windows.begin());
                    h2::Frame fr;
                    CHECK(fr.Build(m, in, why));
                    const h2::ElementOut* e = fr.Find(("window" + std::to_string(window)).c_str());
                    CHECK(e && e->shown && e->ok);
                    if (!e)
                        return;
                    h2::HitBox list, entry, where;
                    for (const h2::HitBox& b : e->hits)
                    {
                        const h2::WinHit h = h2::WinHitOf(b.subject);
                        if (h.part == h2::kPartList)
                            list = b;
                        else if (h.part == h2::kPartCard)
                            (h.at ? where : entry) = b;
                    }
                    const bool beside = where.x0 >= entry.x1;
                    CHECK(form < 0 || form == static_cast<int>(beside));
                    form = beside;
                    // (whole on the screen, none over another)
                    for (const h2::HitBox* b : {&list, &entry, &where})
                        CHECK(b->x1 > b->x0 && b->y1 > b->y0 && b->x0 >= 0 && b->y0 >= 0 && b->x1 <= static_cast<float>(sz.first) && b->y1 <= static_cast<float>(sz.second));
                    CHECK(list.x1 <= entry.x0 && (beside || where.y0 >= entry.y1));

                    h2::Lists out;
                    h2::Atlas atlas;
                    h2::Painter p(out, atlas, src, h2::BaseLook(), fr.U(), h2::kSmallest * fr.U(), static_cast<float>(sz.second) / 1080.0f);
                    const h2::WinSizes z(p, look, fr.U(), static_cast<float>(sz.second), h2::EdgeGapPx(*in.layout, static_cast<float>(sz.second)));
                    const h2::WinCard& k = at->cards[1];
                    const float w = where.x1 - where.x0 - 2 * z.inset;
                    h2::WinPane head; // (the card without its lines)
                    head.kind = h2::kPaneCard, head.at = 1, head.by = h2::kByFacts;
                    const float room = where.y1 - where.y0 - 2 * z.inset - h2::WinCardNeeds(p, z, head, &k, w).chrome;
                    Facts(p, z, k, w, room, places);
                    const h2::WinFacts all = h2::WinFactsOf(p, z, k, w, room);
                    if (places && sz.second > 600 && std::none_of(all.lines.begin(), all.lines.end(), [](const h2::WinFact& q) { return !q.s->shownOf.empty(); }))
                        fprintf(stderr, "  LOG %dx%d size %d, %d places, case %d: no place near you stands (%zu lines, room %.0f px)\n", sz.first, sz.second, size, places,
                                kase, all.lines.size(), room);
                    if (places && sz.second > 600) // (a place at least, whole; a screen too low for both cards' fewest lines cuts them at the prompts)
                        CHECK(std::any_of(all.lines.begin(), all.lines.end(), [](const h2::WinFact& q) { return !q.s->shownOf.empty(); }));
                    // (and at every height, in a narrow room and a wide one)
                    for (const float wide : {w, 0.6f * w, 1.5f * w})
                        for (int line = 0; line <= 24; ++line)
                            Facts(p, z, k, wide, static_cast<float>(line) * (z.labelLine + z.k.cardStat * z.u) + 1, places);
                }
            ++forms[form > 0];
            CHECK(form == 0 || sz.first > 1280);
        }
    CHECK(forms[0] > 0 && forms[1] > 0); // (both forms were seen)
    ThePanels(m, in);
    TheSaid(m, in);
    HidesNothing(m, in, true);
    HidesNothing(m, in, false);
}
