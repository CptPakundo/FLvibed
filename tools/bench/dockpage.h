// flbench core --dock-page <shop.tsv>+<presses.tsv>: the dealers' page (plan_050 unit 13) without the game: the page's own rules (modules\hud\src\
// h2_dockhand.h Step, h2_dockfill.h CartRows / BasketCard / Describe, h2_dockplace.h) over a shop written in a file, pressed as
// the file says, each frame pictured by the replay (flight\clips.cpp ReplayPictures). What the game reads (h2_dockread.cpp, h2_dock.cpp) is
// NOT run: the shop's rows are the file's, the card's numbers the base model's own (--model: a dealers' page, whose place, rooms,
// filters, look facts and card are kept), a click names its piece (no hit boxes), a checkout's answer is not made.
// Both files: tab-separated, # a comment. The shop:
//   ship <credits> <used> <cap> | hp <name> <types, comma> <x> <z> (the place in the ship's box, -1..1)
//   theirs <good> <pic> <name> <class words> <price> <volume> <stock> <hardpoint type|-> <filter> <refusal words|->
//   own <item> <pic> <name> <class words> <price> <volume> <count> <hardpoint type|-> <filter> <hardpoint|->
// The presses, in order:
//   keys <pad|keys> | fps <n> (0, the default: stills, the time jumps) | press <input>, rows <n> (down, up) | click|rclick <row|verb|card|view|act|cart|out> <list> <index>
//   wheel <n> (over the list) | wait <s> | shot <name> (pictured; none: every frame) | point <verb|cart|none> [<list>] [down] (the mouse's
//   pointer on the card's verb or a list's CHECKOUT from then on, its button held: no hit box is asked, the piece is given; lit as
//   the game lights it, h2_dockhand.h LightPointed: not while the pad is in use)
//   expect <what> ...: the page as described now must say it, else the run fails naming the line (the dealer page's fixes the maintainer
//   chose, OW 2137-2138, cannot go unnoticed): cart <list> <words> (its cart line says them, its CHECKOUT presses "go") | count <list>
//   <row> <n> (the row's cart chip) | focus-tone <n> (rows of the page written in the hand's yellow: the row in hand is lit by being in
//   hand, a carted one keeps its white name) | was <words> (the pop-up's credits read "was > after", the was saying them) | pop <0|1>
//   (the pop-up open) | lit <0|1|2> (the last frame's pointer light on the page)
// The bar on the same check: the shop file's `page bar` and its `person` rows (columns in
// tests\unit\fixtures\dockpage_bar_room.tsv) and what is said there (`said <name> <words>`: the drawer of who speaks,
// Model::edges.spoken), pressed with the same presses (`click tab <list> <index>`, `press filter|filterback`
// too) and judged by ExpectBar's lines.
// <out>\dock_page.tsv names each shot's frame. Included by h2core.cpp alone.
#pragma once
#include "../../modules/hud/src/h2_dockhand.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace dockpage
{
using namespace h2dock;
struct Shot
{
    std::string name;
    int frame = 0;
};
struct Shop
{
    Facts f;                     // the page's
    std::vector<Good> theirs, own; // every filter's, in the file's order
    h2::WinCard card;            // the base model's
    h2::ChatLine said;           // (no text: nothing is said)
    std::vector<h2::WinTab> filters;
};
inline std::vector<std::string> Cells(const std::string& line)
{
    std::vector<std::string> out;
    std::stringstream ss(line);
    for (std::string c; std::getline(ss, c, '\t');)
        out.push_back(c);
    return out;
}
inline std::wstring Wide(const std::string& s) { return std::wstring(s.begin(), s.end()); }
// what each input stands on (h2_dockinput.cpp kInputRows, copied: that file is the game's)
inline void Keys(Facts& f, bool pad)
{
    static const struct
    {
        Input in;
        int glyph;
        const wchar_t* key;
    } kRows[] = {{kInYours, 14, L"LEFT"}, {kInTheirs, 15, L"RIGHT"}, {kInFilter, 5, L"E"}, {kInFilterBack, 4, L"Q"}, {kInTrade, 0, L"ENTER"},
                 {kInClose, 1, L"ESC"}, {kInTake, 2, L"R"}, {kInGo, 3, L"SPACE"}, {kInMore, 7, L"+"}, {kInLess, 6, L"-"}, {kInUp, 12, L"UP"},
                 {kInDown, 13, L"DOWN"}, {kInWhole, 11, L"I"}, {kInMainMenu, 11, L"M"}, {kInTextUp, 9, L"PAGE UP"}, {kInTextDown, 9, L"PAGE DOWN"}};
    // (every one: until 21 Dec 2026 LB, the right stick and its press had no row, so a picture showed prompts the game never has -
    // RB CHANGE ROOM alone, ROTATE by RMB on a pad, DETAILS with no sign - and no bookends on the strip)
    static_assert(sizeof kRows / sizeof kRows[0] == kInputs, "a row for every input, as the game's table");
    f.viewKey.key.SetNone(), pad ? f.viewKey.glyph.Set(16) : f.viewKey.glyph.SetNone(); // (h2_dockinput.cpp ReadKeys)
    for (const auto& r : kRows)
    {
        h2::Binding& b = f.keys[r.in];
        b = {};
        if (pad)
            b.glyph.Set(r.glyph), b.key.SetNone();
        else
            b.glyph.SetNone(), b.key.Set(r.key);
    }
}
inline bool ReadShop(const std::string& file, const h2::Model& base, Shop& s, std::string& why)
{
    std::ifstream in(file);
    if (!in)
        return why = "--dock-page " + file + " does not read", false;
    if (base.windows.size() < 3 || base.windows[0].lists.size() != 2 || base.windows[0].cards.empty())
        return why = "--dock-page: the model is no dealers' page", false;
    Facts& f = s.f;
    auto words = std::make_shared<Words>();
    words->Read([](uint32_t) { return std::wstring(); }, [](const std::wstring& w) { return w; });
    f.page = kEquipment, f.words = words;
    f.place = base.windows[1].title.s, f.room = base.windows[1].note.s, f.rooms = base.windows[2].tabs;
    s.filters = base.windows[0].lists[1].tabs, s.card = base.windows[0].cards[0];
    f.fire = base.windows[0].lists[0].sums;
    std::vector<Point> pts;
    for (std::string line; std::getline(in, line);)
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const std::vector<std::string> c = Cells(line);
        if (c.empty() || c[0].empty() || c[0][0] == '#')
            continue;
        if (c[0] == "page" && c.size() == 2 && c[1] == "bar")
            f.page = kBar;
        else if (c[0] == "person" && (c.size() == 11 || c.size() == 12)) // (the bar: a room's person as h2_dockread.cpp ReadPeople reads it; its
        {                                                                // offer the cursor's word; last, where given, its faction's house)
            Person p;
            p.id = c[1], p.name = Wide(c[2]), p.faction = c[3] == "-" ? L"" : Wide(c[3]), p.role = c[4] == "-" ? L"" : Wide(c[4]);
            p.attitude = atoi(c[5].c_str()), p.box = {static_cast<float>(atof(c[6].c_str())), static_cast<float>(atof(c[7].c_str())), static_cast<float>(atof(c[8].c_str())),
                                                      static_cast<float>(atof(c[9].c_str()))};
            p.player = p.faction.empty() && !p.name.empty(), p.offer = c[10] == "-" ? L"" : Wide(c[10]);
            p.house = c.size() > 11 ? c[11] : std::string();
            f.people.push_back(p);
        }
        else if (c[0] == "said" && c.size() == 3)
        {
            h2::ChatLine l;
            l.who.Set(Wide(c[1])), l.text.Set(Wide(c[2])), l.cls.Set(1), l.rel.Set(0), l.rgb.Set(0xF2E3B3), l.age.Set(1), l.live.Set(60);
            s.said = l;
        }
        else if (c[0] == "ship" && c.size() == 4)
            f.ship.credits = atoll(c[1].c_str()), f.ship.used = static_cast<float>(atof(c[2].c_str())), f.ship.cap = static_cast<float>(atof(c[3].c_str()));
        else if (c[0] == "hp" && c.size() == 5)
        {
            equiprules::Hp h;
            h.name = equiprules::Lower(c[1]);
            std::stringstream ss(c[2]);
            for (std::string t; std::getline(ss, t, ',');)
                h.types.push_back(t);
            f.ship.hps.push_back(h);
            pts.push_back({h.name, static_cast<float>(atof(c[3].c_str())), static_cast<float>(atof(c[4].c_str())), equiprules::BestOf(h).rank});
        }
        else if ((c[0] == "theirs" || c[0] == "own") && c.size() == 11)
        {
            const bool own = c[0] == "own";
            const int side = own ? kYours : kTheirs;
            Good g;
            g.id = c[1], g.pic = atoi(c[2].c_str()), g.name = Wide(c[3]), g.cls = Wide(c[4]), g.price = atoll(c[5].c_str()), g.filter = atoi(c[9].c_str());
            Item i;
            i.id = KeyOf(side, g.id), i.side = side, i.price = g.price, i.volume = static_cast<float>(atof(c[6].c_str())), i.most = atoi(c[7].c_str());
            i.hpType = c[8] == "-" ? "" : c[8], i.hardpoint = !own && !i.hpType.empty();
            if (own)
                g.count = i.most, g.hp = i.hp = c[10] == "-" ? "" : equiprules::Lower(c[10]), g.mounted = !g.hp.empty();
            else if (c[10] != "-")
                g.why = Wide(c[10]), i.refused = -1;
            if (own && !g.hp.empty())
                f.ship.mounted.push_back(g.hp);
            f.items.push_back(i), f.named.push_back(g), (own ? s.own : s.theirs).push_back(g);
        }
        else
            return why = "--dock-page " + file + ": no such row: " + line, false;
    }
    const Words& w = *words;
    f.names = PlaceNames(pts, {w[kWLeft], w[kWRight], w[kWWing], w[kWNose], w[kWRear], w[kWSide], w[kWMiddle]});
    f.used = std::lround(f.ship.used), f.cap = std::lround(f.ship.cap);
    return true;
}
// the page's lists as h2_dockread.cpp ReadLists lays them: the dealer's class, the ship's hardpoints of it, then the hold's
inline void Lists(Shop& s, const Hand& h)
{
    Facts& f = s.f;
    f.filters = s.filters;
    for (size_t i = 0; i < f.filters.size(); ++i)
        f.filters[i].id = std::to_string(i), f.filters[i].on = static_cast<int>(i) == h.filter;
    f.goods[kTheirs].clear(), f.own.clear();
    for (const Good& g : s.theirs)
        if (g.filter == h.filter)
            f.goods[kTheirs].push_back(g);
    std::vector<equiprules::Hp> rows = f.ship.hps; // (guns first, as the game's page has them: equip_rules.h Slot::rank)
    std::stable_sort(rows.begin(), rows.end(), [](const equiprules::Hp& a, const equiprules::Hp& b) { return equiprules::BestOf(a).rank < equiprules::BestOf(b).rank; });
    for (const equiprules::Hp& p : rows)
    {
        const equiprules::Slot slot = equiprules::BestOf(p);
        if (!slot.word || slot.filter != h.filter)
            continue;
        Good e;
        e.cls = equiprules::SlotWord(slot), e.hp = p.name, e.filter = h.filter;
        for (const Good& g : s.own)
            if (g.hp == p.name)
                e = g;
        f.own.push_back(e);
    }
    for (const Good& g : s.own)
        if (g.filter == h.filter && g.hp.empty())
            f.own.push_back(g);
    size_t most = f.own.size(); // (h2_dockread.cpp ReadBasket: the largest class)
    for (const Good& g : s.theirs)
        most = std::max(most, static_cast<size_t>(std::count_if(s.theirs.begin(), s.theirs.end(), [&](const Good& o) { return o.filter == g.filter; })));
    Listed(f, most);
}
inline void HandTo(Facts& f, const Hand& h)
{
    f.side = h.side, f.row = h.row[h.side], f.rest = h.row[1 - h.side], f.scroll[0] = h.scroll[0], f.scroll[1] = h.scroll[1];
    f.basket = h.basket, f.pop = h.pop, f.popScroll = h.popScroll, f.choose = h.place, f.whole = h.whole;
}
// as h2_dock.cpp Update after a press: the rows, the card, the windows
inline void Again(Shop& s, Hand& h)
{
    Facts& f = s.f;
    const std::vector<Good>& l = f.goods[h.side];
    const std::string was = h.row[h.side] < static_cast<int>(l.size()) ? l[static_cast<size_t>(h.row[h.side])].id : "";
    Lists(s, h), HandTo(f, h), CartRows(f), Settle(h, f, was), HandTo(f, h);
    f.card = {}, f.against.clear();
    if (const Good* g = dockdetail::InHand(f))
    {
        f.card.pic = g->pic, f.card.name.s = g->name.empty() ? (*f.words)[kWEmptyPoint] : g->name, f.card.kind = {g->cls, h2::kToneQuiet};
        if (!g->name.empty() && g->filter == 0)
            f.card.stats = s.card.stats, f.card.paras = s.card.paras, f.card.against = s.card.against, f.card.said = s.card.said;
        // (the page's choice of what the card is against while a place is chosen, h2_dockread.cpp CompareStats: the thing on that
        // hardpoint by name, nothing there: no VS and no changes. The numbers stay the model's)
        if (f.choose.on && !f.card.stats.empty())
        {
            const std::string on = Replaces(f);
            f.card.against = on.empty() ? std::wstring() : (*f.words)[kWVersus] + L" " + dockdetail::NameOf(f, on);
            if (on.empty())
                for (h2::WinStat& st : f.card.stats)
                    st.change = {}, st.aside.clear();
        }
    }
    BasketCard(f);
}
inline int InputOf(const std::string& n)
{
    static const std::pair<const char*, Input> kNames[] = {{"yours", kInYours}, {"theirs", kInTheirs}, {"filter", kInFilter}, {"filterback", kInFilterBack}, {"A", kInTrade}, {"B", kInClose}, {"X", kInTake},
                                                           {"Y", kInGo}, {"more", kInMore}, {"less", kInLess}, {"up", kInUp}, {"down", kInDown}, {"whole", kInWhole}, {"read", kInTextDown}};
    for (const auto& k : kNames)
        if (n == k.first)
            return k.second;
    return -1;
}
// The frames. `shots`: those to picture (none: all). False: `why`
// an `expect` line (the head's list) on the page as described now and the last frame made; false: `said` says what it found
inline bool Expect(const std::vector<std::string>& c, const std::vector<h2::Window>& windows, const std::vector<h2::Model>& frames, std::string& said)
{
    auto narrow = [](const std::wstring& s) { return std::string(s.begin(), s.end()); };
    const h2::Window* page = nullptr;
    const h2::Window* pop = nullptr;
    for (const h2::Window& w : windows)
    {
        if (w.id == "page")
            page = &w;
        if (w.id == "pop")
            pop = &w;
    }
    if (!page)
        return said = "no page", false;
    auto list = [&](const std::string& n) -> const h2::WinList* {
        const int i = atoi(n.c_str());
        return i >= 0 && i < static_cast<int>(page->lists.size()) ? &page->lists[static_cast<size_t>(i)] : nullptr;
    };
    if (c[1] == "cart" && c.size() == 4)
    {
        const h2::WinList* l = list(c[2]);
        if (!l)
            return said = "no such list", false;
        said = "the cart line says \"" + narrow(l->cart.s) + "\", its CHECKOUT's act \"" + l->cartAct.id + "\"";
        return narrow(l->cart.s).find(c[3]) != std::string::npos && l->cartAct.id == "go";
    }
    if (c[1] == "count" && c.size() == 5)
    {
        const h2::WinList* l = list(c[2]);
        const int r = atoi(c[3].c_str());
        if (!l || r < 0 || r >= static_cast<int>(l->rows.size()))
            return said = "no such row", false;
        said = "row " + c[3] + " (" + narrow(l->rows[static_cast<size_t>(r)].name.s) + ") counts " + std::to_string(l->rows[static_cast<size_t>(r)].count);
        return l->rows[static_cast<size_t>(r)].count == atoi(c[4].c_str());
    }
    if (c[1] == "focus-tone" && c.size() == 3)
    {
        int n = 0;
        for (const h2::WinList& l : page->lists)
            for (const h2::WinRow& r : l.rows)
            {
                bool cell = false;
                for (const h2::WinCell& k : r.cells)
                    cell = cell || k.text.tone == h2::kToneFocus;
                n += r.name.tone == h2::kToneFocus || r.sub.tone == h2::kToneFocus || cell;
            }
        said = std::to_string(n) + " rows in the hand's yellow";
        return n == atoi(c[2].c_str());
    }
    if (c[1] == "was" && c.size() == 3)
    {
        if (!pop)
            return said = "no pop-up", false;
        for (const h2::WinStat& s : pop->facts)
            if (!s.was.empty())
                return said = "\"" + narrow(s.was) + " > " + narrow(s.value.s) + "\"", narrow(s.was).find(c[2]) != std::string::npos && !s.value.s.empty() && s.was != s.value.s;
        return said = "no fact of the pop-up has a was", false;
    }
    if (c[1] == "pop" && c.size() == 3)
        return said = pop ? "the pop-up open" : "no pop-up", (pop != nullptr) == (c[2] == "1");
    if (c[1] == "lit" && c.size() == 3)
    {
        const h2::Window* w = frames.empty() || frames.back().windows.empty() ? nullptr : &frames.back().windows[0];
        const int lit = w && w->pointed ? (w->pressing ? 2 : 1) : 0;
        said = "lit " + std::to_string(lit);
        return lit == atoi(c[2].c_str());
    }
    return said = "no such expectation", false;
}
// the bar's `expect` lines: hovered <name> (the list's row in hand and the card both name it; "-": no row lit, no card) | card <words> (the
// card's lines say them) | row <n> <words> (the row's name, its second line and its cells say them) | asked <talk n|room n|-> (the last
// thing the page asked of the game) | prompt <word> (the lane offers it). False: `said` says what it found
inline bool ExpectBar(const std::vector<std::string>& c, const std::vector<h2::Window>& windows, const std::string& asked, std::string& said)
{
    auto narrow = [](const std::wstring& s) { return std::string(s.begin(), s.end()); };
    const h2::Window *people = nullptr, *card = nullptr, *lane = nullptr;
    for (const h2::Window& w : windows)
    {
        if (w.id == "people")
            people = &w;
        else if (w.id == "card")
            card = &w;
        else if (w.id == "prompts")
            lane = &w;
    }
    if (!people || people->lists.empty())
        return said = "no people", false;
    const h2::WinList& l = people->lists[0];
    auto rowText = [&](int r) {
        const h2::WinRow& w = l.rows[static_cast<size_t>(r)];
        std::string s = narrow(w.name.s) + " | " + narrow(w.sub.s);
        for (const h2::WinCell& k : w.cells)
            s += " | " + narrow(k.text.s);
        return s;
    };
    std::string cardText;
    if (card)
    {
        cardText = narrow(card->title.s) + " | " + narrow(card->note.s);
        for (const h2::WinStat& st : card->facts)
            cardText += " | " + narrow(st.value.s) + " " + narrow(st.change.s);
    }
    if (c[1] == "hovered" && c.size() == 3)
    {
        const bool lit = l.focus >= 0 && l.focus < static_cast<int>(l.rows.size());
        said = "lit: " + (lit ? rowText(l.focus) : std::string("none")) + "; card: " + (card ? cardText : std::string("none"));
        return c[2] == "-" ? !lit && !card : lit && card && narrow(l.rows[static_cast<size_t>(l.focus)].name.s) == c[2] && narrow(card->title.s) == c[2];
    }
    if (c[1] == "card" && c.size() == 3)
        return said = card ? "the card: " + cardText : "no card", card && cardText.find(c[2]) != std::string::npos;
    if (c[1] == "row" && c.size() == 4)
    {
        const int r = atoi(c[2].c_str());
        if (r < 0 || r >= static_cast<int>(l.rows.size()))
            return said = "no such row", false;
        return said = "row " + c[2] + ": " + rowText(r), rowText(r).find(c[3]) != std::string::npos;
    }
    if (c[1] == "asked" && c.size() == 3)
        return said = "asked \"" + asked + "\"", c[2] == "-" ? asked.empty() : asked == c[2];
    if (c[1] == "prompt" && c.size() == 3)
    {
        said = "the prompts:";
        bool found = false;
        for (const h2::WinAct& a : lane ? lane->acts : std::vector<h2::WinAct>())
            said += " " + narrow(a.word), found = found || narrow(a.word) == c[2];
        return found;
    }
    return said = "no such expectation", false;
}
inline bool Frames(const std::string& files, const h2::Model& base, std::vector<h2::Model>& frames, std::vector<Shot>& shots, std::string& why)
{
    const size_t plus = files.find('+');
    if (plus == std::string::npos)
        return why = "--dock-page <shop.tsv>+<presses.tsv>", false;
    Shop s;
    if (!ReadShop(files.substr(0, plus), base, s, why))
        return false;
    std::ifstream in(files.substr(plus + 1));
    if (!in)
        return why = "--dock-page " + files.substr(plus + 1) + " does not read", false;
    Hand h;
    Keys(s.f, true);
    bool pad = true;
    int fps = 0;
    h2::WinHit pointed; // (`point`: the mouse's pointer, as the game's would put it: h2_dock.cpp Fill)
    bool pressing = false;
    double t = std::ceil(base.given.t / h2::kPlacingS) * h2::kPlacingS; // (a breath's start: at its least)
    std::vector<h2::Window> windows;
    // the bar (h2_dockbar.cpp BarStepOf): its hand asks the game's hover at a person; the game's one hover follows (here: at once), and the
    // row in hand, the card and its offer follow the hover. What it asked of the game is kept for `expect asked`
    const bool bar = s.f.page == kBar;
    const std::vector<Person> people = s.f.people;
    BarHand bh;
    int hovered = -1;
    std::string asked;
    auto barAgain = [&](bool askedNow) {
        s.f.people = people;
        for (size_t p = 0; p < s.f.people.size(); ++p)
        {
            s.f.people[p].hovered = static_cast<int>(p) == hovered; // (everyone's offer is read as the page opens: h2_dockbar.cpp ReadOffers)
        }
        s.f.row = BarFollow(bh, hovered, askedNow, static_cast<int>(people.size()));
    };
    if (bar)
        barAgain(false), Describe(s.f, windows);
    else
        Again(s, h), Describe(s.f, windows);
    auto frame = [&](const Ins& i, float dt) {
        if (bar)
        {
            const BarAsk a = BarStep(bh, s.f, windows, i, dt);
            // (the game's tracker at the person: here it takes a person, not the player's own - as seen in the bench world: the hover stays)
            if ((a.hover || a.talk) && bh.row < static_cast<int>(people.size()) && !people[static_cast<size_t>(bh.row)].player)
                hovered = bh.row;
            if (a.talk && bh.row < static_cast<int>(people.size()) && !people[static_cast<size_t>(bh.row)].player)
                asked = "talk " + std::to_string(bh.row);
            if (a.room.ask == kAskRoom)
                asked = "room " + std::to_string(a.room.index);
            barAgain(a.hover || a.talk);
        }
        else
        {
            (void)Step(h, s.f, windows, i, dt, false); // (what is asked of the game is not done here)
            Again(s, h);
        }
        Describe(s.f, windows);
        h2::Model m = base;
        m.windows = windows, m.given.t = t, m.input.device.Set(pad ? h2::kDevicePad : h2::kDeviceKeys);
        if (!m.windows.empty() && !m.windows[0].cards.empty())
            m.windows[0].cards[0].first = h.text;
        LightPointed(m.windows, pointed, pressing, pad);
        if (s.said.text.Has())
            m.edges.spoken.assign(1, s.said);
        frames.push_back(m);
        t += dt;
    };
    // a press: down for a frame, then let go; what follows is seen when the motion has ended (a still: at the breath's brightest)
    const auto after = [&](float secs) {
        if (fps)
            for (int n = static_cast<int>(secs * static_cast<float>(fps) + 0.5f); n > 0; --n)
                frame({}, 1.0f / static_cast<float>(fps));
        else
        {
            for (int n = 0; n < 40; ++n) // (every frame of a real second: the panels' and the pop-up's motion is the frames')
                frame({}, 1 / 30.0f);
            t = (std::floor(t / h2::kPlacingS) + 1.5) * h2::kPlacingS, frame({}, 1 / 30.0f);
        }
    };
    const float tick = 1 / 30.0f;
    for (std::string line; std::getline(in, line);)
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const std::vector<std::string> c = Cells(line);
        if (c.empty() || c[0].empty() || c[0][0] == '#')
            continue;
        Ins i;
        if (c[0] == "keys" && c.size() == 2)
            pad = c[1] == "pad", Keys(s.f, pad);
        else if (c[0] == "fps" && c.size() == 2)
            fps = atoi(c[1].c_str());
        else if (c[0] == "point" && c.size() >= 2 && (c[1] == "verb" || c[1] == "cart" || c[1] == "none"))
        {
            const int list = c.size() > 2 && c[2] != "down" ? atoi(c[2].c_str()) : 0;
            pointed = c[1] == "none" ? h2::WinHit() : h2::WinHit{0, c[1] == "verb" ? h2::kPartVerb : h2::kPartCart, list, 0};
            pressing = c.back() == "down";
        }
        else if (c[0] == "expect" && c.size() >= 3)
        {
            std::string said;
            if (bar ? !ExpectBar(c, windows, asked, said) : !Expect(c, windows, frames, said))
                return why = "--dock-page: expected \"" + line + "\": " + said, false;
        }
        else if (c[0] == "wait" && c.size() == 2)
            after(static_cast<float>(atof(c[1].c_str())));
        else if (c[0] == "press" && c.size() >= 2 && InputOf(c[1]) >= 0)
        {
            const int times = c.size() > 2 ? atoi(c[2].c_str()) : 1;
            i.held = Bit(static_cast<Input>(InputOf(c[1])));
            for (int n = 0; n < times; ++n)
                frame(i, tick), frame({}, tick);
        }
        else if ((c[0] == "click" || c[0] == "rclick") && c.size() == 4)
        {
            const int part = c[1] == "row" ? h2::kPartRow : c[1] == "verb" ? h2::kPartVerb : c[1] == "card" ? h2::kPartCard : c[1] == "view" ? h2::kPartView : c[1] == "act" ? h2::kPartAct
                             : c[1] == "cart" ? h2::kPartCart : c[1] == "tab" ? h2::kPartTab : 0;
            i.at = part ? h2::WinHit{part == h2::kPartAct ? static_cast<int>(windows.size()) - 1 : 0, part, atoi(c[2].c_str()), atoi(c[3].c_str())} : h2::WinHit();
            (c[0] == "click" ? i.click : i.rightClick) = true;
            frame(i, tick), frame({}, tick);
        }
        else if (c[0] == "wheel" && c.size() == 2)
            i.at = {0, h2::kPartRow, 0, h.place.at}, i.wheel = atoi(c[1].c_str()), frame(i, tick);
        else if (c[0] == "shot" && c.size() == 2)
            after(0), shots.push_back({c[1], static_cast<int>(frames.size()) - 1});
        else
            return why = "--dock-page: no such press: " + line, false;
    }
    return frames.size() > 1 || (why = "--dock-page: no frame", false);
}
} // namespace dockpage
