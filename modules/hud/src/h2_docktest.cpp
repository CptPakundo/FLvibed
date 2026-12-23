// `hud2 core dock ...`: the docked pages' TEST ONLY verbs and their status line (h2_dock.h Command; h2_dockstate.h). Nothing here is
// asked by the game's own play; the faults and fixtures it sets are read where they strike (State::testFault, testPicName, ...).
#include "h2_dockstate.h"
#include "h2_playerink.h"
#include "h2_dock.h"
#include "hud2.h"
#include "nnstrip.h"
#include "h2/h2_plate.h" // (PlateLookName: the `plate` verb)

#include "game/nntabs.h"
#include "game/nnwin.h"
#include "game/room.h"
#include "game/screens/board_screen.h"
#include "game/screens/prices_screen.h"

namespace h2dock
{
// TEST ONLY (`pointerbit`): the game's own icon button told the pointer is on it or off it - its ButtonBits' bit 0 (+0x330: docs\game\hud.md
// "The icon button", the draw 0x55AF90 turns the button while it is set) - in a held world, whose game window has no mouse. The byte's
// value after; under 0: not an icon button, or the write faulted. `spin`: its turn as the game holds it - whether it turns at all
// (+0x332), its angle (+0x33C, degrees) and its speed (+0x340, degrees a second)
struct SpinRead
{
    int on = -1;
    float angle = 0, speed = 0;
};
static int PointerBit(u32 ctl, int on, SpinRead& spin)
{
    __try
    {
        if (!ctl || !exe::VtIconButton.is(Mem<u32>(ctl)))
            return -1;
        u8& bits = Mem<u8>(ctl + 0x330);
        if (on >= 0)
            bits = on ? static_cast<u8>(bits | 1) : static_cast<u8>(bits & ~1);
        spin.on = Mem<u8>(ctl + 0x332), spin.angle = Mem<float>(ctl + 0x33C), spin.speed = Mem<float>(ctl + 0x340);
        return bits;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return -1;
    }
}
std::string Command(std::istream& in)
{
    std::string v, t;
    in >> v >> t;
    auto said = [&] {
        const Facts& f = g.facts;
        std::string s = std::string("hud2 core dock ") + (g.on ? "on" : "off") + " owner=" + g.owner;
        s += " pointer=" + std::to_string(lroundf(g.ptrX)) + "," + std::to_string(lroundf(g.ptrY)) + (g.dragging ? ",dragging" : "") + ",at=" + std::to_string(g.pointed.part) + "." + std::to_string(g.pointed.index) + (g.pressing ? ",down" : "") + " cursor=" + std::to_string(f.cursor) + " clickDoes=" + std::to_string(f.clickDoes ? 1 : 0) + " live=" + std::to_string(f.live ? 1 : 0) + (f.textMore ? " textMore=1" : "");
        s += " page=" + std::to_string(g.page) + " drawn=" + std::to_string(g.drawn) + " theirs=" + std::to_string(f.goods[kTheirs].size()) + " yours=" + std::to_string(f.goods[kYours].size());
        s += " filter=" + std::to_string(g.hand.filter) + " side=" + std::to_string(f.side) + " row=" + std::to_string(f.row) + " most=" + std::to_string(f.most);
        s += " credits=" + std::to_string(f.ship.credits) + " waits=" + std::to_string(g.whole) + " fault=" + std::to_string(f.fault); // (waits, run: the checkout is out)
        s += " basket=";
        for (const Pick& k : g.hand.basket)
            s += k.id + (k.placed ? "@" + (k.hp.empty() ? std::string("hold") : k.hp) : std::string()) + "x" + std::to_string(k.count) + ",";
        s += " net=" + std::to_string(f.plan.net) + " fits=" + std::to_string(f.plan.fits) + " pop=" + std::to_string(g.hand.pop) + " run=" + std::to_string(g.whole) +
             " place=" + std::to_string(g.hand.place.on ? g.hand.place.at : -1) + " items=" + std::to_string(f.items.size());
        if (f.row >= 0 && f.row < static_cast<int>(f.goods[f.side].size()))
            s += " hand=" + f.goods[f.side][static_cast<size_t>(f.row)].id;
        if (dockdetail::PricesUp(f)) // (BEST PRICES: the rows it has, shown, its top; each base, system, price, whether it sells it)
        {
            s += " prices=" + std::to_string(f.quotes.size()) + " shown=" + std::to_string(f.priceRows) + " top=" + std::to_string(static_cast<int>(f.priceTop)) + " readMs=" + std::to_string(f.quotesMs) + " reads=" + std::to_string(f.quoteReads) + (f.quotesRead ? "" : " notRead=1");
            for (const screens::Quote& q : f.quotes)
                s += " [" + text::Utf8(q.base) + "|" + text::Utf8(q.system) + "|" + std::to_string(q.price) + (q.buyHere ? "|sold]" : "|]");
        }
        if (const PageOps* const ops = OpsOf(g.page); ops && ops->said)
            ops->said(s);
        s += " listed=" + std::to_string(f.listed) + " panes="; // (where its panels stand as last drawn, px: no row, filter or tab moves one, the sizing rule's 3)
        for (const int part : {static_cast<int>(h2::kPartList), static_cast<int>(h2::kPartCard)})
            for (int at = 0; at < kInfoLists; ++at)
                if (h2game::Box b; h2game::WindowBox(part, at, -1, b))
                    s += (part == h2::kPartList ? "[list" : "[card") + std::to_string(at) + " " + std::to_string(lroundf(b.x0)) + " " + std::to_string(lroundf(b.y0)) + " " + std::to_string(lroundf(b.x1)) + " " + std::to_string(lroundf(b.y1)) + "]";
        if (const char* const why = Hidden())
            s += std::string(" hidden: ") + why;
        if (g.on) // (asked again: the host installs them at HUD 2's first selection; a door not standing: the game's own window)
        {
            const int stand = hostcalls::g.SetDoor(Door);
            s += " doors=" + std::to_string(stand) + " lastDoor=[" + g.doorSaid + "]" + " flying=" + (Flying() ? "1" : "0") + " paused=" + (g.paused ? "1" : "0") +
                 " slides=" + (Slides() ? "1" : "0") + " strip=" + (nnstrip::Wanted() ? "1" : "0") + " candraw=" + (CanDraw() ? "1" : "0") + " stands=" + (hud2::DockStands() ? "1" : "0");
            if (!stand)
                s += " no door: no hook is installed, the game's own windows open";
        }
        return s + " said=" + std::string(f.card.said.s.begin(), f.card.said.s.end());
    };
    if (v.empty() || v == "status")
        return said();
    if (v == "off")
        return g.testOff = true, GiveBack(), said();
    // `fault open|before|press|read`: the next page's open (the page begun, or not yet), or its next CHECKOUT, meets a bad read (an access
    // violation raised where a real one would be), or the reads of the page with no dealer that stands have faulted to their last try;
    // `fault missing`: the next page opens as on an exe without its symbols; `fault first`: the page that stands never came to its first
    // frame. Each: the page stands with its fault line (TEST ONLY)
    static const struct
    {
        const char* word;
        int fault;
    } faults[] = {{"open", kTestFaultOpen}, {"before", kTestFaultBefore}, {"missing", kTestFaultMissing}, {"press", kTestFaultPress}, {"read", kTestFaultRead}, {"first", kTestFaultFirst}};
    for (const auto& f : faults)
        if (v == "fault" && t == f.word)
            return g.testFault = f.fault, "the next " + t + " faults; " + said();
    if (v == "fault" && t == "prices") // (the next walk over the known bases: BEST PRICES says it, the page stands)
        return baseinfo::TestKnownFault(), "the next read of the known bases faults; " + said();
    // `picname <name>|clear`: the JOB BOARD's and the NEWS's rows ask the picture library for <name> in place of each row's own
    // (a modded or misspelt entry: the missing-name area drawn as the game draws one), until cleared (TEST ONLY)
    if (v == "picname" && !t.empty())
        return g.testPicName = t == "clear" ? std::string() : t, g.noticesOf.clear(), "the rows' picture name: " + (g.testPicName.empty() ? std::string("their own") : g.testPicName) + "; " + said();
    if (v == "piclib" && !t.empty()) // (TEST ONLY, with picname: a fixture library's entry, e.g. an animated one)
        return g.testPicLib = t == "clear" ? std::string() : t, g.noticesOf.clear(), "the rows' picture library: " + (g.testPicLib.empty() ? std::string("the exe's") : g.testPicLib) + "; " + said();
    // `opens 0|1|game`: the game's gate before the board / news (0x438C00) answered 0 or 1 in its place, or asked again (TEST ONLY)
    if (v == "opens" && !t.empty())
        return boardscreen::TestOpensHere(t == "0" ? 0 : t == "1" ? 1 : -1), "the board's opening gate: " + t + "; " + said();
    // `empty <why>|clear`: the JOB BOARD's page reads no offers and the server's reason <why> (the game unwritten)
    if (v == "empty" && !t.empty())
    {
        boardscreen::TestEmpty(t == "clear" ? -1 : atoi(t.c_str()));
        const u32 ids = boardscreen::EmptyIds();
        return g.noticesOf.assign(1, 0), "the board's empty reason: " + t + " -> ids 0x" + [ids] { char b[12]; sprintf_s(b, "%X", ids); return std::string(b); }() + " [" +
               (ids ? text::Utf8(text::Ids(ids)) : std::string()) + "]; " + said();
    }
    if (v == "window" && t == "news") // (the game's own news window's ticker against the page's copy)
        return boardscreen::TickerCheck();
    if (v == "window" && t == "prices") // (the game's own trade route window's rows against the rule the trader's BEST PRICES asks)
        return pricesscreen::RowsCheck();
    if (v == "window" && t == "status") // (the game's own STATUS window's words, the bench's OLD beside the page's)
        return statusscreen::WindowWords();
    if (v == "on")
    {
        if (!hostcalls::g.SetDoor)
            return "hud2 core dock: this DLL's host has no doors";
        g.testOff = false, g.on = true, hostcalls::g.SetDoor(Door);
        return said();
    }
    const auto put = [&](int filter, int side, int row) {
        if (filter != g.hand.filter)
            Filter(g.hand, filter);
        Go(g.hand, side, row), HandToFacts(), g.readAt = 0, g.parts = -1;
        return said();
    };
    if (v == "filter" && t.size() == 1 && t[0] >= '0' && t[0] <= '3')
        return put(t[0] - '0', kTheirs, 0);
    int n = 0;
    if (v == "row" && (t == "theirs" || t == "yours") && in >> n)
        return put(g.hand.filter, t == "yours" ? kYours : kTheirs, std::max(0, n));
    // A check's mouse in a held world, whose game window is behind and has no mouse: `where` a piece of the page stands, so the
    // pointer can be put on it; the row to `find` a thing in, to scroll to it; the `wheel`, which only a device can turn
    int at = 0, index = -1;
    if (v == "where" && in >> at >> index)
    {
        h2game::Box b;
        return h2game::WindowBox(atoi(t.c_str()), at, index, b) ? "at " + std::to_string(lroundf((b.x0 + b.x1) / 2)) + " " + std::to_string(lroundf((b.y0 + b.y1) / 2)) : std::string("not drawn");
    }
    if (std::string id; v == "find" && in >> id)
    {
        const std::vector<Good>& l = g.facts.goods[t == "1" ? kYours : kTheirs];
        for (size_t i = 0; i < l.size(); ++i)
            if (l[i].id == id)
                return "row " + std::to_string(i);
        return "not listed";
    }
    if (v == "wheel")
        return g.testWheel += atoi(t.c_str()), said();
    if (v == "button")
        return g.testButton = atoi(t.c_str()) != 0, said();
    // `hover <x> <y>`: the game's own hover tracker at that point, as the mouse's move there (any room, any page or none: the classic
    // window's own name card in a held world, which has no mouse)
    if (int y = 0; v == "hover" && !t.empty() && in >> y)
        return std::string(HoverCall(atoi(t.c_str()), y, false) ? "hovered " : "nothing hovered or refused ") + said();
    // `pointerbit <room button's label> <1|0|-1>`: the game's own room button of that label (room::Hotspots: "Bar", "Equipment", ...) told
    // the pointer is on it or off it (-1: only read), so the game turns it as under a mouse (PointerBit): how the game itself turns a
    // button, for a film; the answer says its bits and its turn as the game holds it. `pointerbit nn<k> ...`: the Neural Net box's button of
    // the k-th tab (nntabs::kTabs) instead
    if (int on = 0; v == "pointerbit" && !t.empty() && in >> on)
    {
        if (const int k = atoi(t.c_str() + 2); !_strnicmp(t.c_str(), "nn", 2) && t.size() > 2 && k >= 0 && k < nntabs::kAllTabs)
        {
            SpinRead s;
            const int bits = PointerBit(nnwin::BoxButton(nntabs::kTabs[k].cmd), on, s);
            return bits < 0 ? "pointerbit: no Neural Net button of that tab, or no icon button"
                            : "pointerbit nn" + std::to_string(k) + " bits " + std::to_string(bits) + " turns " + std::to_string(s.on) + " angle " + std::to_string(s.angle) + " speed " +
                                  std::to_string(s.speed);
        }
        for (const room::Hotspot& h : room::Hotspots())
            if (h.ctl && !_stricmp(h.label.c_str(), t.c_str()))
            {
                SpinRead s;
                const int bits = PointerBit(h.ctl, on, s);
                return bits < 0 ? "pointerbit: " + h.control + " is no icon button, or its byte did not write"
                                : "pointerbit " + h.control + " (" + h.label + ") bits " + std::to_string(bits) + " turns " + std::to_string(s.on) + " angle " + std::to_string(s.angle) + " speed " +
                                      std::to_string(s.speed);
            }
        return "pointerbit: no room button of that label";
    }
    // `players <n>`: so many made players of a server in the game's own stores, a group and requests among them (mpgroup.h TestScene; 0: gone);
    // `mp chat|group`: the Neural Net's command for that window, as its button sends it: alone the game has no button (TEST ONLY)
    if (v == "players" && !t.empty())
        return mpgroup::TestScene(atoi(t.c_str()));
    if (u32 player = 0; v == "groupsay" && !t.empty() && in >> player) // (`groupsay <what> <player>`: the server's word of a group, mpgroup.h TestSay)
        return mpgroup::TestSay(static_cast<u32>(atoi(t.c_str())), player);
    if (v == "serverline" && !t.empty()) // (`serverline <words>`: a line as a server relays it, mpgroup.h TestLine)
    {
        std::string rest;
        std::getline(in, rest);
        return mpgroup::TestLine(str::Widen(t + rest));
    }
    // `plate <n> [kind <k>]`: the one plate's accents (h2\h2_plate.h; 1 on, 0 today's plates alone, -1 the look file's again), or the kind
    // a caught window's controls are drawn as whatever they say (h2::PlateKind; the fallback's picture), for a picture: TEST ONLY
    // (h2_game.h g_testPlate)
    if (v == "plate" && !t.empty())
    {
        h2game::g_testPlate = std::clamp(atoi(t.c_str()), -1, h2::kPlateLooks);
        std::string how;
        h2game::g_testPlateKind = -1;
        if (int kind = -1; in >> how && how == "kind" && in >> kind)
            h2game::g_testPlateKind = std::clamp(kind, 0, h2::kPlateKinds - 1);
        // (what one plate costs, in triangles: an item - a list's entry, 440 x 48 px - at rest and under the hand, a button - a verb's,
        // 200 x 40 px - at rest and under the hand)
        std::string cost;
        for (const int kind : {h2::kPlateRow, h2::kPlateVerb})
            for (const int st : {h2::kPlateAtRest, h2::kPlateHover})
            {
                h2::PlateInk ink;
                ink.look = std::max(0, h2game::g_testPlate);
                h2::PlateOut o;
                h2::PlateDraw({300, 500, kind == h2::kPlateRow ? 740.0f : 500.0f, kind == h2::kPlateRow ? 548.0f : 540.0f, kind, st}, ink, o);
                cost += " " + std::to_string(o.Count() / 3);
            }
        return "plate " + std::to_string(h2game::g_testPlate) + " (" + h2::PlateLookName(std::max(0, h2game::g_testPlate)) + ") kind " + std::to_string(h2game::g_testPlateKind) +
               " triangles item rest, hover, button rest, hover:" + cost + ": " + said();
    }
    if (v == "groupink" && !t.empty()) // (`groupink <rrggbb>|0`: the group's colour for a picture, h2_playerink.h)
        return h2::g_testGroupRgb = static_cast<uint32_t>(strtoul(t.c_str(), nullptr, 16)), g.mpDue = 0, said();
    if (v == "mp" && (t == "chat" || t == "group"))
        return Door(kAtNNPanel, t == "chat" ? nntabs::kCmdChat : nntabs::kCmdGroup), said();
    // `tab <n>`: the page's tab n pressed, as its click (Do's room ask: a room, an action, a Neural Net window)
    if (v == "tab" && g.page != kNoPage && !t.empty())
    {
        Asked a;
        a.ask = kAskRoom, a.index = atoi(t.c_str());
        const std::string word = a.index >= 0 && a.index < static_cast<int>(g.facts.rooms.size()) ? text::Utf8(g.facts.rooms[static_cast<size_t>(a.index)].word) : "?";
        return "tab " + t + " (" + word + "): " + (Do(a, flclock::WallMs()) ? "the page stands " : "the page went ") + said();
    }
    // `bar <n>`: the bar's hand to row n as the list's walk puts it there (the game's hover asked at its person, h2_dockhand.h BarStep)
    if (v == "bar" && g.page == kBar && !t.empty())
    {
        const int row = atoi(t.c_str());
        if (row < 0 || row >= static_cast<int>(g.facts.people.size()))
            return "no such row: " + said();
        g.bar.row = row;
        const bool ok = HoverAt(g.facts.people[static_cast<size_t>(row)].box, false);
        return std::string(ok ? "hovered " : "hover refused ") + said();
    }
    return "usage: hud2 core dock [status | on | off | filter <0..3> | row <theirs|yours> <n> | where <part> <at> <index> | find <side> <id> | wheel <notches> | bar <row> | hover <x> <y> | tab <n> | button 1|0 | window status|news|prices | fault open|press|read|first|prices | picname <name>|clear | piclib <path>|clear | opens 0|1|game | empty <why>|clear]";
}
} // namespace h2dock
