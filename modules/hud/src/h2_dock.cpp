// HUD 2's docked pages in the game: h2_dock.h. Their frame and their draw, the pages' rows (OpsOf), the state (h2_dockstate.h names
// the other files). What they show: h2_dockread.h, read when it may have changed; what a press does: h2_dockhand.h.
#include "h2_dock.h"

#include "binds_screen.h"
#include "h2_ask.h"
#include "h2_dockstate.h"
#include "hud2.h"
#include "nnpage.h"
#include "nnstrip.h"
#include "h2/h2_buttonnames.h" // the tabs' names
#include "h2/h2_elements.h"    // kFadeIn, kTurnOut
#include "skin_rules.h"
#include "skinchip.h"
#include "game/gameclock.h"
#include "game/gamemode.h"
#include "game/nnwin.h"
#include "game/render.h"
#include "game/room.h"
#include "game/uisound.h"
#include "game/screens/mlog_screen.h"
#include "ui/hud_door.h" // FlightHud: the pages stand with the new flight HUD
#include "ui/views.h"
#include "ui/winplates.h"
#include "hudhost.h"

#include <cmath>

namespace h2dock
{
State g;
namespace
{
constexpr u32 kFirstMs = 4000;  // the longest a page may take to its first frame: then its fault line stands, and has as long
// How long the head stands alone over a window's slide (Slides): 2 s of the wall's time, AND 2 s of the game's (the frames' dt, which the
// window's slide runs on), whichever is later; never past 10 s of the wall's. The wall's 2 s alone let go mid-slide when frames are slow (a
// bench's film, a stall); a count of frames would let go mid-slide when they are fast (120 at 200 a second: 0.6 s); the game's seconds are
// the slide's own at any rate (the bench at a game clock of 240 a second, slower than the wall: its 0.9 s slide outlasted both the wall's
// 2 s and 120 frames, 21 Dec 2026). The 10 s end it whatever (a slide never ending, a paused clock). It only bounds the head now: with
// HUD 2's pages on no older look stands after it (Owns), nothing of ours does
constexpr u32 kSlideMs = 2000, kSlideMostMs = 10000;
constexpr float kSlideGameS = 2.0f;
u32 g_slideAt = 0;                // since when one slides, 0 none (Update)
float g_slideGame = 0;            // ... and for how long of the game's time
skinrules::MapCome g_mapCome;     // the full-screen map's ground (MapGround, MapVeil)
struct
{
    skinrules::LastPicture of;
    int cmd = kShipsClose; // what goes on once it is taken (PictureFirst)
    int at[4] = {};        // its place on the screen: x, y, w, h
    render::Image image;
} g_last;
void PictureLost() { render::FreeImage(g_last.image); }
bool LastStands() { return (g_last.cmd == kShipsClose ? ShipsWindow() : MapWindow()) != 0; }
// the Neural Net's window on its way, by its command; 0 none
int Coming() { return nnwin::Held() ? nnwin::Held() : nnwin::OpenCommand() ? nnwin::OpenCommand() : WindowOf(g.page); }
u32 g_noneSince = 0;             // since when no page nor head of ours stands docked, 0 one does (Update; GaveUp)
// The old strip would stand and no page does: the frames between (the page that went may still have its windows listed for a frame, the one
// coming none yet). A page open whose first words are not described yet is the same: the window was taken at its door, so the strip says none
bool Between()
{
    // (a page that may stand but has nothing described yet is still between: the slide ends after our update and before our draw, so the room's
    // page may stand in a frame it was not read in, and the strip and the place went out for that one frame at every close of the map)
    if (!g.on || !CanDraw() || (g.mapUndrawn && g.mapUndrawn == MapWindow()) || (hud2::DockStands() && !g.windows.empty()))
        return false;
    // (... and the room's page waiting for a Neural Net window's slide out to end - every close of a page in a room: the room's older look stood
    // there whole for that slide, about 0.6 s, remnant 3, OW 2428 - Hidden's own reason for it)
    // (and the frame between a page's close and the room's page coming back, which stands in every room: one frame of the older look stood
    // there as the map closed, remnant 3)
    return nnstrip::Wanted() || (!Hidden() && (StepsWindows(g.page) || g.page == kBar) && g.windows.empty()) ||
           (baseinfo::Docked() && !room::InScene() &&
            ((g.page == kNoPage && g.barClosed.empty()) || (g.page == kMap && Hidden() != nullptr) ||
             (g.page == kBar && Hidden() != nullptr && (nnwin::OpenCommand() != 0 || room::NNWindowBusy() || MapWindow() != 0))));
}
} // namespace
std::string TitleSaid(int page) { return " title=[" + (g.facts.words ? text::Utf8(TitleOf(*g.facts.words, page, g.facts.room)) : std::string("?")) + "]"; }
// (one row a page, in Page's order; the dealers' two: none, their visit is Open's and Update's own path)
const PageOps* OpsOf(int page)
{
    static const PageOps ops[] = {
        {},                                                                                   // kNoPage
        {},                                                                                   // kMarket
        {},                                                                                   // kEquipment
        {nullptr, OpenBar, BarStepOf, BarRead, BarSaid, nullptr, nullptr, BarHot},                         // kBar
        {RepairMissing, OpenRepair, RepairStep, RepairRead, RepairSaid, nullptr, nullptr, nullptr},        // kRepair
        {StatusMissing, OpenStatus, StatusStepOf, StatusRead, StatusSaid, StatusWaits, nullptr, nullptr},  // kStatus
        {LogMissing, OpenLog, LogStepOf, LogRead, LogSaid, nullptr, LogKeeps, nullptr},                    // kLog
        {JobsMissing, OpenNotices, NoticeStepOf, NoticesRead, NoticesSaid, nullptr, nullptr, nullptr},     // kJobBoard
        {NewsMissing, OpenNotices, NoticeStepOf, NoticesRead, NoticesSaid, nullptr, nullptr, nullptr},     // kNewsPage
        {nullptr, OpenShips, ShipsStep, ShipsRead, ShipsSaid, nullptr, nullptr, ShipsHot},                 // kShips
        {nullptr, OpenInfo, InfoStepOf, InfoRead, InfoSaid, nullptr, nullptr, nullptr},                    // kInfo
        {HoldMissing, OpenHold, HoldStepOf, HoldRead, HoldSaid, HoldWaits, nullptr, nullptr},              // kInventory
        {nullptr, OpenMap, MapStepOf, MapRead, MapSaid, nullptr, nullptr, MapHot},                         // kMap
        // ---- CHAT and GROUP
        {GroupMissing, OpenGroup, GroupStepOf, GroupRead, GroupSaid, nullptr, nullptr, nullptr},           // kGroup
        {GroupMissing, OpenChat, ChatStepOf, ChatRead, ChatSaid, nullptr, nullptr, nullptr},               // kChat
        // ---- (CHAT and GROUP end)
    };
    static_assert(sizeof ops / sizeof ops[0] == kPages, "h2dock::OpsOf: one row a page");
    return page > kNoPage && page < kPages && ops[page].open ? &ops[page] : nullptr;
}
namespace
{
// the pad's cursor is shown on something a click does (h2_dockfill.h ClickDoes), a person of the bar's under the game's own hover too
bool PointerDoes()
{
    return h2game::g_padCursor && (ClickDoes(g.facts, g.windows, g.pointed) ||
                        (g.page == kBar && !g.pointed.part && std::any_of(g.facts.people.begin(), g.facts.people.end(), [](const Person& p) { return p.hovered && !p.player; })));
}
// the rows of BEST PRICES the last frame showed (what is past them is walked with the stick and the wheel); all of them before it is drawn
int PriceRowsShown()
{
    const int all = static_cast<int>(g.facts.quotes.size()), at = g.facts.side == kTheirs ? 0 : 1, top = static_cast<int>(g.facts.priceTop);
    int n = 0;
    for (h2game::Box b; dockdetail::PricesUp(g.facts) && top + n < all && h2game::WindowBox(h2::kPartRow, at, top + n, b);)
        ++n;
    return n ? n : all;
}
// The one frame path of the pages with no dealer: the presses, the hand's step (its row's), CLOSE, a room's tab (under the pause
// the game takes the command on a frame with no time in it), the row's own reads, the place's figures, the windows
void PageFrame(const PageOps& ops, float dt, bool pad)
{
    ReadKeys(g.facts, pad);
    const Ins in = ReadIns(pad);
    // (a quick second key never waits for the flight HUD's way out before the page's first frame)
    const MendAsk a = g.drawn || (!g.windows.empty() && hud2::HudGoes()) ? ops.step(in, dt) : MendAsk();
    if (a.close)
        return uisound::Play(uisound::kSwish), Close("its CLOSE"); // (as the game's window sounds as it goes, 0x45CF60)
    if (a.room.ask == kAskRoom && g.paused)
        hostcalls::WorldCommand();
    if (a.room.ask == kAskRoom && !Do(a.room, flclock::WallMs()))
        return;
    g.facts.paused = g.paused, g.facts.live = g.live;
    if (g.testFault == kTestFaultRead) // (TEST ONLY `hud2 core dock fault read`: the open page's reads fault their kReadTries times)
    {
        g.testFault = 0, g.readFaults = kReadTries, ReadFaulted("the page (TEST ONLY)");
        return;
    }
    if (!ops.read(a))
        return;
    ReadRooms(g.facts), SectorInto(g.facts);
    g.facts.ship.credits = baseinfo::Credits();
    if (!baseinfo::Cargo(g.facts.used, g.facts.cap))
        g.facts.used = g.facts.cap = -1;
    g.facts.textMore = TextMore();
    g.facts.clickDoes = PointerDoes();
    Describe(g.facts, g.windows);
}
// What the pad's cursor slows over and is pulled to (views.h pageSpots), while it is shown: every piece of the page a click on does
// something, as just drawn - a pop-up's alone while one is up - and on the bar the room's people too
void Spots()
{
    views::pageSpots.clear();
    if (!h2game::g_padCursor)
        return;
    static h2game::Box at[512];
    const int n = h2game::Boxes(h2::ActionKind::Window, at, static_cast<int>(sizeof at / sizeof at[0]));
    for (int i = 0; i < n; ++i)
        if (ClickDoes(g.facts, g.windows, h2::WinHitOf(at[i].subject)))
            views::pageSpots.push_back({at[i].x0, at[i].y0, at[i].x1, at[i].y1});
    for (const Person& p : g.facts.people)
        if (g.page == kBar && !p.player && !p.box.Empty())
            views::pageSpots.push_back({p.box.x0, p.box.y0, p.box.x1, p.box.y1});
}
} // namespace

bool Wanted() { return !Hidden(); }
bool Shown() { return g.stands; }
bool OnPanel() { return g.stands && g.pointed.part != 0; }
bool Owns() { return g.on; }
bool GaveUp()
{
    return g.on && (!CanDraw() || (g.page == kNoPage && !g.barClosed.empty() && g.barClosed == baseinfo::RoomKey()) ||
                    (g_noneSince && static_cast<int32_t>(flclock::WallMs() - g_noneSince) > static_cast<int32_t>(kSlideMostMs)));
}
bool Slides()
{
    if (!Between())
        return false;
    const int32_t ms = g_slideAt ? static_cast<int32_t>(flclock::WallMs() - g_slideAt) : 0;
    return ms < static_cast<int32_t>(kSlideMostMs) && (ms < static_cast<int32_t>(kSlideMs) || g_slideGame < kSlideGameS);
}
// (signed: `| 1` puts the slide's start a millisecond after `now` in its first frame, read unsigned as 49 days - the older look stood on
// that one frame of every slide, remnants 2 and 3, as Update's own note on openedAt says)
float MapGround() { return g.on ? skinrules::MapCome::Eased(g_mapCome.ground) : 0.0f; }
float MapVeil() { return g.on ? skinrules::MapCome::Eased(g_mapCome.veil) : 0.0f; }
bool HasMap() { return g.on && CanDraw() && !(g.mapUndrawn && g.mapUndrawn == MapWindow()); }
bool MapUnseen() { return HasMap() && !OverMap() && (Slides() || (g.page == kMap && !g.facts.fault)); }
bool PictureFirst(int cmd)
{
    if (g_last.of.stage != skinrules::LastPicture::Taken)
        g_last.cmd = cmd;
    return g_last.of.Holds(hudrows::g.skinMotion);
}
void Picture(void* device)
{
    int sw = 0, sh = 0;
    if (g_last.of.stage != skinrules::LastPicture::Asked || !device || !g.stands)
        return;
    render::SetDevice(device), render::AtDeviceLost(PictureLost);
    h2game::Box b = {};
    bool ok = render::ScreenSize(sw, sh);
    if (g_last.cmd != kShipsClose)
        b = {0, 0, static_cast<float>(sw), static_cast<float>(sh)};
    else
        ok = ok && h2game::WindowBox(h2::kPartView, 0, 1, b); // (its pane: the ship on its ground)
    const int x = std::max(0, static_cast<int>(floorf(b.x0))), y = std::max(0, static_cast<int>(floorf(b.y0)));
    const int w = std::min(sw, static_cast<int>(ceilf(b.x1))) - x, h = std::min(sh, static_cast<int>(ceilf(b.y1))) - y;
    g_last.at[0] = x, g_last.at[1] = y, g_last.at[2] = w, g_last.at[3] = h;
    g_last.of.Drawn(ok && w > 0 && h > 0 && render::CopyRegion(g_last.image, x, y, w, h));
}
const render::Image* PictureNow(float (&at)[4], float& light)
{
    if (!g.on || !g_last.image.texture || !g_last.of.Shows())
        return nullptr;
    for (int i = 0; i < 4; ++i)
        at[i] = static_cast<float>(g_last.at[i]);
    return light = skinrules::MapCome::Eased(g_last.of.light), &g_last.image;
}
bool OverScene() { return g.page != kNoPage && g.page != kBar; }

static void UpdateOnce(float dt, bool pad);
void Update(float dt, bool pad)
{
    const int was = g.page;
    UpdateOnce(dt, pad);
    // (a page closed by its own press, docked: what stands after it - the room's page, the one it stood over - in the same frame. Left to the next,
    // one frame had no page at all: the strip, the place and every panel went out and came back, a flash at each close)
    if (g.on && was != kNoPage && g.page == kNoPage && baseinfo::Docked())
        UpdateOnce(0, pad);
}
static void UpdateOnce(float dt, bool pad)
{
    // The pages stand with the new flight HUD (the maintainer, 18 Dec 2026: on during development; h2_dock.h). The door asked
    // for every frame they may (a pointer kept by the host, which clears it at the logic's stop or fault); HUD 2 left, or the
    // setting off: given back
    const bool wanted = huddoor::FlightHud() && !g.testOff;
    if (wanted && hostcalls::g.SetDoor)
    {
        g.on = true;
        hostcalls::g.SetDoor(Door);
    }
    else if (g.on && !wanted)
        GiveBack();
    g.paused = false;
    if (!g.on)
        return;
    // (a close that waited for its picture goes on, and the page with its window below)
    if (g_last.of.Step(LastStands(), std::max(0.0f, dt), h2::kTurnOut))
    {
        // (not taken - a pause came, a slide runs -: the live window stands again at once, and the player's next press closes it)
        const bool ships = g_last.cmd == kShipsClose, went = ships ? CloseShips() : (nnwin::Press(g_last.cmd), nnwin::OpenCommand() != nntabs::kCmdMap);
        if (!went)
            Log("hud2 dock: the game did not take the close of %s", ships ? "its ship dealer window" : "its map"), g_last.of.Refused();
    }
    if (g_last.of.stage == skinrules::LastPicture::None && g_last.image.texture)
        PictureLost();
    dealers::Visit();
    g.deathGiven = g.deathGiven && mlogscreen::ForcedLog();
    // (the visit's end: another base or none, another room, a scene)
    if (const bool left = dealers::Base() != g.base || baseinfo::RoomKey() != g.room; g.page != kNoPage && (left || (g.drawn && room::InScene())))
    {
        Close("the room was left");
        if (left) // (the game changes rooms behind its black)
            h2game::WindowsGone();
    }
    // (a kept basket whose room was left with no page of its own standing to ask - the game's own strip, a launch: said, then dropped)
    if (g.keptPage != kNoPage && !KeptHere())
    {
        if (Holds(g.keptPage) && !Holds(g.page) && !g.hand.basket.empty())
            Log("hud2 dock: a kept basket of %u pick(s) is dropped, unasked (its room was left with no page to ask)", static_cast<unsigned>(g.hand.basket.size())), g.hand.basket.clear();
        ForgetKept();
    }
    // (a Neural Net page opened in flight: the flight's end - a death, a cutscene, a load - closes it as the game's window goes,
    // so it never stands again over the next flight on its own)
    if (g.page != kNoPage && !g.base && StepsWindows(g.page) && !Flying())
        Close("the flight ended");
    // (the map's page stands with the game's map, however that opened: the same; a room's page under it is kept, as under every window of the
    // Neural Net's)
    if (g.page == kMap && !MapWindow())
        Close("the game's map closed");
    if (g.mapUndrawn != MapWindow())
        g.mapUndrawn = 0;
    if (g.page != kMap && MapWindow() && MapWindow() != g.mapUndrawn && !room::InScene())
    {
        if (g.page != kNoPage)
            Close("the game's map over it", OfRoom(g.page));
        Open(kMap);
    }
    // (the ship dealer's page stands with the game's window, which no door of ours opens: it comes and goes with it, before the room's people)
    if (g.page == kShips && !ShipsWindow())
        Close("the game's ship dealer window closed");
    if (g.shipsUndrawn != ShipsWindow())
        g.shipsUndrawn = 0;
    if (g.barClosed != baseinfo::RoomKey())
        g.barClosed.clear();
    if ((g.page == kNoPage || g.page == kBar) && TakesShips())
    {
        if (g.page == kBar)
            Close("the ship dealer's window over the room");
        Open(kShips);
    }
    // (what a page of the Neural Net's stood over stands again once nothing of the Neural Net's does, the game's windows and their slide too)
    if (g.page == kNoPage && KeptHere())
    {
        if (!winplates::WindowOpen() && nnwin::OpenCommand() == 0 && !room::NNWindowBusy() && !room::InScene())
            Open(g.keptPage, true);
    }
    // (the room's page stands with every room: no window of the game's opens it. With no one to talk to - the cityscape, a launch pad -
    // its place, its tabs (the room's actions, LAUNCH INTO SPACE among them) and its prompts, no people: else the older look stood
    // there whole, the maintainer, 20 Dec 2026, OW 2428: "remnants of the old HUD 2 ... These need to go")
    else if (g.page == kNoPage && g.barClosed.empty() && (PeopleHere() || (baseinfo::Docked() && !room::InScene())))
        Open(kBar);
    g.stands = hud2::DockStands();
    g_slideAt = !Between() ? 0 : g_slideAt ? g_slideAt : flclock::WallMs() | 1;
    g_slideGame = g_slideAt ? g_slideGame + std::max(0.0f, dt) : 0;
    g_mapCome.Step(!g.stands && Slides() && Coming() == nntabs::kCmdMap, OverMap(), std::max(0.0f, dt), hudrows::g.skinMotion, h2::kFadeIn, h2::kTurnOut);
    g_noneSince = g.stands || Slides() || !baseinfo::Docked() || room::InScene() ? 0 : g_noneSince ? g_noneSince : flclock::WallMs() | 1;
    if (g.page != kNoPage && !g.stands && !g.drawn)
        g.openedAt = flclock::WallMs() | 1;
    HoldWheel(g.stands);
    if (g.stands && g.page != kShips)
        ShipsAway();
    if (!g.stands)
    {
        g.padHeld = g.padPressed = g.keyPressed = g.keyHeld = 0, g.padHold = PadHold(), g.mouse = 3;
        if (g.whole) // (the checkout's wait counts only while the page stands to read its answer: hidden, its clock waits too)
            g.wholeAt = flclock::WallMs() | 1;
        return; // (no feed: the camera goes home, and comes back when the page stands again)
    }
    const u32 now = flclock::WallMs();
    // (signed: `| 1` can put the open a millisecond after `now` in the same frame - an open and this look in one Update, the bar's -
    // and the unsigned difference then read as 49 days: refused at once, the page gone for the visit)
    if (g.testFault == kTestFaultFirst) // (TEST ONLY `hud2 core dock fault first`: the open page never comes to its first frame)
        g.testFault = 0, g.drawn = false, g.openedAt = now - kFirstMs - 1;
    if (!g.drawn && static_cast<int32_t>(now - g.openedAt) > static_cast<int32_t>(kFirstMs))
    {
        // (its fault line, drawn by next to nothing, OW 2148; not even that drawn: HUD 2 draws nothing now, and no page is left standing unseen)
        if (!g.facts.fault)
            return Log("hud2 dock: no first frame in %u ms: the page stands with its fault line", kFirstMs), Faulted(kWFaultOpen);
        if (g.page == kShips)
            g.shipsUndrawn = ShipsWindow();
        if (g.page == kMap)
            g.mapUndrawn = MapWindow();
        return Close("its fault line was not drawn either");
    }
    // (in flight a Neural Net page stops the world as the Neural Net's pages do (nnpage::WorldPauseRule), but for its row's wait and
    // the page that keeps the door (the game's window in its force mode leaves the world running); a room's tab or a press asks the
    // game on a frame with no time in it. And the player's keys and mouse fly nothing under it, held or not (the full-screen windows'
    // own lock, as nnpage.cpp's and navnew.cpp's pages set it each frame)
    const PageOps* const ops = OpsOf(g.page);
    g.paused = false;
    if (Flying() && hostcalls::g.SetFlightLock)
        hostcalls::g.SetFlightLock();
    if (Flying() && !Keeps() && nnpage::WorldPauseRule(ops && ops->waits && ops->waits()))
    {
        hostcalls::g.SetWorldPause();
        gameclock::NoteWorldPause(now);
        g.paused = true;
    }
    // (LIVE where the world runs on under the page for good - a server's, the autopilot's, nn_pause off - not while a held one waits for its row)
    g.live = Flying() && !Keeps() && !g.paused && !nnpage::WorldPauseRule(false);
    if (g.facts.fault)
        return FaultFrame(dt, pad);
    if (ops)
        return PageFrame(*ops, dt, pad);
    bool changed = ReadKeys(g.facts, pad);
    changed = Refresh(now) || changed;
    const Ins in = ReadIns(pad); // (read, so nothing waits, also before the page's first frame)
    if (g.drawn)
    {
        g.hand.text = TextKept(g.hand.text);
        const Hand was = g.hand;
        const Asked asked = Step(g.hand, g.facts, g.windows, in, dt, g.whole);
        h2game::Box list;
        if (!g.hand.pop && !was.place.on && in.wheel && !(in.at.window < static_cast<int>(g.windows.size()) && OfPrices(&g.windows[static_cast<size_t>(in.at.window)], in.at)) && (in.at.part == h2::kPartList || in.at.part == h2::kPartRow) && h2game::WindowBox(h2::kPartList, in.at.at, -1, list))
            Wheel(g.hand, g.facts, in.at.at == 0 ? kYours : kTheirs, h2::WinHitOf(list.subject).index, in.wheel);
        const bool row = was.side != g.hand.side || was.row[g.hand.side] != g.hand.row[g.hand.side];
        const bool picks = !Same(was.basket, g.hand.basket);
        const bool pop = was.pop != g.hand.pop || was.popScroll != g.hand.popScroll;
        const bool place = was.place.on != g.hand.place.on || was.place.at != g.hand.place.at || was.whole != g.hand.whole || was.prices != g.hand.prices;
        if (row || picks || place || was.filter != g.hand.filter)
            g.said.clear();
        if (row || was.filter != g.hand.filter)
            g.parts = 1;
        HandToFacts();
        if (was.filter != g.hand.filter)
            g.stamp = StampNow(), ReadAll();
        else if (row || picks)
            (picks ? Rows() : void()), ReadCard(g.facts), BasketCard(g.facts), Say();
        else if (place) // (the compare is against what stands on the hardpoint in hand: CompareStats)
            ReadCard(g.facts), BasketCard(g.facts), Say();
        else if (pop)
            BasketCard(g.facts), Say();
        changed = changed || row || picks || pop || place || was.priceTop != g.hand.priceTop || was.filter != g.hand.filter || was.scroll[0] != g.hand.scroll[0] || was.scroll[1] != g.hand.scroll[1];
        if (!Do(asked, now))
            return;
        if (asked.ask == kAskConfirm)
            Say(), changed = true;
        const Basket left = g.hand.basket;
        const bool ran = g.whole;
        const int at[2] = {g.hand.side, g.hand.row[g.hand.side]};
        if (!WholeStep(now))
            return;
        if (ran != g.whole || !Same(left, g.hand.basket) || at[0] != g.hand.side || at[1] != g.hand.row[g.hand.side])
            Rows(), ReadCard(g.facts), BasketCard(g.facts), Say(), changed = true;
    }
    if (const bool more = TextMore(); more != g.facts.textMore)
        g.facts.textMore = more, changed = true;
    if (const int rows = PriceRowsShown(); rows != g.facts.priceRows)
        g.facts.priceRows = rows, changed = true;
    if (const bool does = PointerDoes(); does != g.facts.clickDoes)
        g.facts.clickDoes = does, changed = true;
    if (changed || g.windows.empty())
        Describe(g.facts, g.windows);
    if (!g.windows.empty() && !g.windows[0].cards.empty())
    {
        h2::WinCard& k = g.windows[0].cards[0];
        k.first = g.hand.text, k.parts = g.parts;
    }
    if (g.drawn)
        FeedCamera();
}

// The head alone (Slides): the place and the tabs as the page coming has them
static void Head(std::vector<h2::Window>& out)
{
    static Facts f;
    static u32 at = 0;
    static int of = 0;
    out.clear();
    const int cmd = Coming();
    int page = kNoPage;
    for (int p = kNoPage + 1; p < kPages && page == kNoPage; ++p)
        page = cmd && WindowOf(p) == cmd ? p : kNoPage;
    if (page == kNoPage && g.page == kBar) // (a window gone, the room's page coming back: its head, no window lit)
        page = kBar;
    if (page == kNoPage)
        return;
    if (const u32 now = flclock::WallMs(); of != cmd || now - at > 250)
    {
        at = now, of = cmd;
        ReadPlace(f, page), ReadRooms(f), SectorInto(f);
        const wchar_t* const coming = cmd ? h2::NnTabWord(nntabs::IndexOf(cmd, true)) : nullptr;
        for (h2::WinTab& t : f.rooms) // (one window lit, the one coming: not the one that goes; none when the room's page comes back)
            if (t.group == 1)
                t.on = coming && t.word == coming;
        f.ship.credits = baseinfo::Credits();
        if (!baseinfo::Cargo(f.used, f.cap))
            f.used = f.cap = -1;
        f.paused = !baseinfo::Docked() && nnpage::WorldPauseRule(false), f.live = !baseinfo::Docked() && !f.paused;
    }
    NNPlace(f, out, TitleOf(*f.words, page, f.room));
    if (!out.empty()) // (the older scrim stands while the window slides, the page's own once it is open)
        out[0].dim = !nnstrip::Wanted() && page != kBar && page != kMap; // (the room's page has none, the map its own ground: MapGround)
    for (h2::Window& w : out) // (the game runs on behind it: its grounds see-through, as the page's, OW 2455)
        w.runsOn = f.live;
}
// (the page's own LIVE while it stands; else - a window's slide, the frames between two, the map before its page - the rule the page will
// read: in space, undocked, the Neural Net's pause not taken, Head's own)
bool RunsOn()
{
    if (g.stands)
        return g.live;
    if (!g.on || !Slides()) // (the old skin's own pages - HUD 2's pages off, or one never drawn - stand as they were)
        return false;
    const gamemode::Mode mode = gamemode::Detect(nullptr, nullptr);
    return (mode == gamemode::Mode::Space || mode == gamemode::Mode::SpaceUi) && !baseinfo::Docked() && !nnpage::WorldPauseRule(false);
}
// ... and a frame's own facts where no page is described: the device, the ship and the house of the place, as every page has them
static void Bare(h2::Model& m, bool pad, int family)
{
    m.input.device.Set(pad ? h2::kDevicePad : h2::kDeviceKeys), m.input.family.Set(family);
    if (const u32 ship = dealers::ShipArch())
        m.own.shipKey.Set(ship);
    static std::string owner;
    static u32 base = 0;
    if (const u32 now = dealers::Base(); now != base)
        base = now, owner = now ? gamedata::Base(now).owner : std::string();
    h2game::HouseFill(m, base ? &owner : nullptr);
}
bool Fill(h2::Model& m, bool pad, int family)
{
    if (Slides())
        return Head(m.windows), Bare(m, pad, family), !m.windows.empty();
    // (the last page goes in the frame it stood in, with no window left in it: in flight before the flight HUD's comes, docked under a window of
    // the game's until ours stands over it. Without them the frame was another ship's and house's: made anew, everything gone for two frames)
    if (g.on && !Wanted() && h2game::WindowsLeave())
        return Bare(m, pad, family), true;
    if (!Wanted() || g.windows.empty())
        return false;
    m.input.device.Set(pad ? h2::kDevicePad : h2::kDeviceKeys), m.input.family.Set(family);
    if (const u32 ship = dealers::ShipArch())
        m.own.shipKey.Set(ship); // (the looks worker is asked by it: h2_game.h HouseFill)
    m.windows = g.windows;
    for (h2::Window& w : m.windows) // (a page in flight the game runs on behind - a server's, nn_pause off, the autopilot's: its grounds
        w.runsOn = g.live;          // see-through, the player sees danger through them; paused, as ever: OW 2455)
    LightPointed(m.windows, g.pointed, g.pressing, h2game::PointerRests(pad)); // (a pad player's hidden cursor lights nothing)
    h2game::HouseFill(m, g.base ? &g.owner : nullptr); // (a page in flight, no base under it: the flown ship's, as the flight HUD)
    return true;
}

bool Pass(void* device, void (*fill)(), h2::Model& m, std::string& why)
{
    if (!device)
        return false;
    perf::Scope ps("hud2.core.dock");
    int sw = 0, sh = 0;
    render::SetDevice(device);
    if (!render::ScreenSize(sw, sh) || sh < 100)
        return false;
    fill();
    if (m.windows.empty()) // (none: no page to draw, but one on its way out in flight)
        return hud2::PageLeaves() && h2game::Draw(device, sw, sh, m, why);
    // (measured 10 Dec 2026, a held world at 1920x1080, the middle frame's and nine of ten's: standing 0.15 ms, 0.22, nothing
    // sent; the frames of another row in hand 0.32, 0.45, 1,380 points at most; a list one row on 0.65, one frame, 9,081)
    const bool drawn = h2game::Draw(device, sw, sh, m, why);
    if (Slides()) // (the head alone: no page's first frame, and no press of the mouse's goes through it)
    {
        if (drawn)
            skinchip::HotBegin(), (void)skinchip::Hot({0, 0, static_cast<float>(sw), static_cast<float>(sh)}, Nothing, 0);
        return drawn;
    }
    g.drawn = g.drawn || drawn;
    if (drawn && g.parts >= 0)
        g.parts = g.parts + 1 < h2::kCardParts ? g.parts + 1 : -1;
    // (the room gets no click while the page stands: one box over the whole screen, but for a row's own boxes; what is under the
    // mouse the page asks itself)
    const PageOps* const ops = OpsOf(g.page);
    if (drawn)
        skinchip::HotBegin();
    if (drawn && ops && ops->hot && !g.facts.fault && !h2ask::Stands() && !h2binds::IsOpen())
        ops->hot(sw, sh);
    else if (drawn)
        skinchip::Hot({0, 0, static_cast<float>(sw), static_cast<float>(sh)}, Nothing, 0);
    if (drawn)
        Spots();
    return drawn;
}

void GiveBack()
{
    if (g.on && hostcalls::g.SetDoor)
        hostcalls::g.SetDoor(nullptr);
    HoldWheel(false);
    Close("HUD 2 gives back");
    ForgetKept();
    PictureLost(), g_last.of = skinrules::LastPicture();
    g.on = false;
}
} // namespace h2dock
