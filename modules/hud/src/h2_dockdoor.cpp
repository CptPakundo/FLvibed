// The docked pages opened and closed: the doors a game window opens through (core\host\uihooks.h SetDoor), what may stand now, the
// page kept under a Neural Net one, a page's fault (h2_dockstate.h; each page's row: h2_dock.cpp OpsOf, h2_dockfacts.h Spec).
#include "h2_dockstate.h"

#include "archlook.h"
#include "h2_ask.h"
#include "hud2.h"
#include "pages/dealers/shiptrade_page.h"
#include "pages/pagerun.h"
#include "ui/winplates.h"
#include "game/gamedata.h"
#include "game/gamemode.h"
#include "game/nnwin.h"
#include "game/room.h"
#include "game/uisound.h"
#include "game/screens/board_screen.h"
#include "game/screens/mlog_screen.h"
#include "game/screens/trade_screen.h"

namespace h2dock
{
namespace
{
constexpr const char* kScene = "a scene plays"; // (the walk up to the dealer too: the page opens before it has ended, and stands after)
// The look of a base's house (archlook.h FactionHouse: the factions, read off the game's thread) asked as the player docks, so
// the first page he opens wears it at once; and what a load that ended before the worker was done left to take in (AheadStep)
void Ahead()
{
    h2game::AheadStep();
    const u32 base = dealers::Base();
    if (!base || base == g.askedBase)
        return;
    reticlelook::Key k;
    k.ship = dealers::ShipArch();
    h2::ShipHousePick pick;
    if (k.ship && archlook::FactionHouse(k, gamedata::Base(base).owner, pick))
        g.askedBase = base;
}
} // namespace

// ---- open and closed
// HUD 2 can draw a page, its fault line at least: the windows' look read, the frame not refused again and again
bool CanDraw() { return h2game::Stands(h2game::kPartWindows, nullptr) && !h2game::StoodDown(); }
bool Keeps()
{
    const PageOps* const o = OpsOf(g.page);
    return o && o->keeps && o->keeps();
}
// A Neural Net window's page stands in flight too (OW 2148: never the game's window): its door is the same in space; one that
// keeps the door (the death's log) stands as long as the game's window would, until its buttons
bool Flying()
{
    const gamemode::Mode mode = gamemode::Detect(nullptr, nullptr);
    return g.page != kNoPage && StepsWindows(g.page) && (mode == gamemode::Mode::Space || mode == gamemode::Mode::SpaceUi || Keeps()) && !baseinfo::Docked();
}
// (a page has a place: the pages on, and docked, or a Neural Net window's in flight)
static bool Placed()
{
    return g.on && (Flying() || (gamemode::Detect(nullptr, nullptr) == gamemode::Mode::Docked && baseinfo::Docked()));
}
// why no page stands now; null: the one open does
const char* Hidden()
{
    if (!Placed())
        return "off, or not docked";
    Ahead();
    return g.page == kNoPage                                ? "no page is open"
           : !h2game::Stands(h2game::kPartWindows, nullptr) ? "the windows' look is not read"
           // (but the ship dealer's, which stands out of sight under its page and under one of the Neural Net's over it: h2_dockships.cpp, and
           // under the room's page for the one frame it came in, before Update opens its own: that page's head stood off and on again; and
           // the nav map, whose page stands over it: h2_dockmap.cpp)
           : winplates::WindowOpen(g.page == kMap ? MapWindow() : TakesShips() ? ShipsWindow() : 0) ? "a window of the game's is open"
           // (between two of the Neural Net's windows none shows: the room's own page came up for that slide and took the shoulders' next
           // press as a room's, which the game refuses there. Only its page: a dealer's stands in for a window of the same manager)
           : g.page == kBar && (nnwin::OpenCommand() != 0 || room::NNWindowBusy()) ? "the Neural Net's windows slide"
           : room::InScene()                               ? kScene
                                                            : nullptr;
}
// `keep`: a page of the Neural Net's opens over this one, which stands again after it (Update), its basket with
// it. Any other close drops a basket, said in the log: leaving by CLOSE or a room's tab asked first (h2_dockhand.h Leave); the room
// left otherwise, a scene, a bad read cannot ask
// the pages that hold a basket (the dealers'); another page standing over one leaves it kept for that page (Close below)
bool Holds(int page) { return page == kMarket || page == kEquipment; }
// the pages that stand in for a window the room opened - a dealer's, the repair's, the boards' -: a Neural Net page over one leaves it
// kept. The people's page is the room's own and stands whenever nothing else does
bool OfRoom(int page) { return Spec(page).door == kAtDealer || Spec(page).door == kAtNavService; }
bool KeptHere() { return OfRoom(g.keptPage) && g.keptBase == dealers::Base() && g.keptRoom == baseinfo::RoomKey(); }
void ForgetKept() { g.keptBase = 0, g.keptPage = kNoPage, g.keptRoom.clear(); }
void Close(const char* why, bool keep)
{
    const bool death = g.page == kLog && g.logDeath && mlogscreen::ForcedLog(); // (a button of its own pressed: logDeath is off by now)
    if (g.page != kNoPage)
        Log("hud2 dock: the page is closed (%s)", why);
    if (g.page == kBar && g.facts.fault) // (no door opens the people's page: closed after a fault, it stays closed until the room is left)
        g.barClosed = g.room;
    g.facts.fault = 0;
    h2ask::Withdraw(kJobAsk), g.jobAgreed.clear();
    h2ask::Withdraw(kThrowAsk), g.holdThrow = 0;
    h2ask::Withdraw(kLeaveAsk), g.mpLeave = false, mpgroup::ForgetTrade();
    if (OfRoom(g.page)) // (only the page itself decides it: one opened over it - STATUS, LOG, by a tab or a key - leaves it kept)
    {
        if (g.whole && keep) // (a checkout sent and not yet answered: its cart is never kept, so never sent twice; the page returns without it)
            g.hand.basket.clear(), Log("hud2 dock: the cart was sent as one checkout, not kept for the page's return");
        if (!keep && !g.hand.basket.empty())
            Log("hud2 dock: a basket of %u pick(s) is dropped, unasked (%s)", static_cast<unsigned>(g.hand.basket.size()), why);
        if (!keep)
            g.hand.basket.clear();
        g.keptBase = keep ? g.base : 0, g.keptPage = keep ? g.page : kNoPage, g.keptRoom = keep ? g.room : std::string();
    }
    g.page = kNoPage, g.stands = g.drawn = false, g.windows.clear();
    g.padPressed = g.keyPressed = g.keyHeld = 0, g.said.clear();
    g.whole = false, g.then = Asked();
    g.hand.place = {};
    g.view = {};
    g.chargedRead = 0, g.facts.charged = -1; // (the checkout's sum is the page's: none until it is weighed again)
    // (a death's log closed before one of its buttons was pressed, whatever closed it: the game asked for it once and it holds the only ways
    // out of the death, so the game's own window opens now - the door lets it by as long as the force mode lasts, Take)
    if (death)
    {
        g.logDeath = false, g.deathGiven = true;
        Log("hud2 dock: the death's log goes back to the game: its own window %s", mlogscreen::OpenForced() ? "open" : "did NOT open");
    }
}
namespace
{
// (a PageOps row's open, its common part: the visit's place, the clocks, the facts, the presses - the opening one is not the page's)
void Begin(int page)
{
    nnwin::pageWindow = [] { return Spec(g.page).over ? 0 : WindowOf(g.page); }; // (one over the game's window: that is open itself)
    g.page = page, g.base = dealers::Base(), g.room = baseinfo::RoomKey(), g.owner = gamedata::Base(g.base).owner;
    g.stands = g.drawn = false, g.openedAt = flclock::WallMs() | 1, g.readAt = 0;
    g.facts = Facts(), g.facts.page = page, g.parts = -1, g.said.clear(), g.windows.clear();
    g.padPressed = g.keyPressed = g.keyHeld = 0, g.padHold = PadHold(), g.mouse = 3, g.readFaults = 0;
}
} // namespace
// A page that met a fault - a part of the game it needs not found, as it opened, no first frame, at a press, its reads again and again -
// stands with the kit's one line until its CLOSE (h2_dockfill.h DescribeFault; OW 2148: never the game's window in its place); the next
// open is a new one. The log said it already
// (a death's log that met one keeps its three ways out of the death - their calls need nothing the page read - and has no CLOSE, as before)
void Faulted(int word)
{
    g.drawn = false, g.openedAt = flclock::WallMs() | 1; // (the line's own first frame: what the page had drawn is gone)
    g.logDeath = g.page == kLog && mlogscreen::ForcedLog();
    g.facts.logDeath = g.logDeath, g.facts.server = space::Multiplayer();
    g.facts.fault = word, g.windows.clear(), g.said.clear(), g.paused = false;
    ReadWords(g.facts);
}
// (its frame: CLOSE by its key, drawn or not, or by its plate's click, or the death's buttons; the line drawn again)
void FaultFrame(float dt, bool pad)
{
    ReadKeys(g.facts, pad);
    const Ins in = ReadIns(pad);
    const uint32_t pressed = in.pressed | (in.held & ~g.logHand.m.was);
    g.logHand.m.was = in.held;
    if (g.facts.logDeath)
    {
        if (!DeathStep(g.drawn ? DeathPressed(g.logHand, g.facts, g.windows, in, pressed, dt) : -1))
            return;
    }
    else if (const h2::Window* const on = in.at.part && in.at.window < static_cast<int>(g.windows.size()) ? &g.windows[static_cast<size_t>(in.at.window)] : nullptr;
             (in.pressed & Bit(kInClose)) || (g.drawn && in.click && ActAt(on, in.at) == "close"))
    {
        // (the ship dealer's and the map's stand over the game's window: CLOSE is that window's, and the page goes with it, Update)
        if (g.page == kMap)
            nnwin::Close();
        else if (g.page != kShips || !CloseShips())
            return uisound::Play(uisound::kSwish), Close("its CLOSE, after its fault");
    }
    g.facts.clickDoes = h2game::g_padCursor && ClickDoes(g.facts, g.windows, g.pointed);
    Describe(g.facts, g.windows);
}
// A page's read that faulted (said in the log): read again, so a passing fault never hands the window over (OW 2148); the kReadTries-th
// in this open: the page stands with its fault line until its CLOSE (Faulted), said
bool ReadFaulted(const char* what)
{
    if (++g.readFaults < kReadTries)
        return Log("hud2 dock: %s did not read (a fault, try %d of %d): read again", what, g.readFaults, kReadTries), true;
    Log("hud2 dock: %s did not read %d times (faults, in the log): the page stands with its fault line", what, kReadTries);
    return Faulted(kWFaultRead), false;
}
// (said once on a server: each page untried there, by the owner's word that says so)
void Untried(bool& said, const char* what, const char* ow)
{
    if (!said && space::Multiplayer())
        said = true, Log("hud2 dock: %s on a server: untried there (%s)", what, ow);
}
// (`back`: the page a Neural Net page stood over, standing again (Update): the visit goes on - its hand, its basket, what was held as it
// began, which sells used, as the game's window left open under the other would have them)
void Open(int page, bool back)
{
    g.back = back;
    const Basket kept = KeptHere() && g.keptPage == page ? g.hand.basket : Basket();
    if (OfRoom(page))
        ForgetKept();
    if (const PageOps* const ops = OpsOf(page))
    {
        Begin(page);
        return ops->open();
    }
    const int filter = g.hand.filter, side = g.hand.side, row[2] = {g.hand.row[0], g.hand.row[1]};
    g.page = page, g.base = dealers::Base(), g.room = baseinfo::RoomKey(), g.owner = gamedata::Base(g.base).owner;
    g.stands = g.drawn = false, g.openedAt = flclock::WallMs() | 1, g.readAt = 0;
    g.hand = Hand(), g.facts = Facts(), g.stamp = Stamp(), g.parts = -1, g.said.clear(), g.chargedRead = 0;
    g.hand.basket = kept;
    if (back)
        g.hand.filter = filter, g.hand.side = side, g.hand.row[0] = row[0], g.hand.row[1] = row[1];
    g.whole = false, g.wholeAt = 0, g.then = Asked(), g.view = {};
    g.padPressed = g.keyPressed = g.keyHeld = 0, g.padHold = PadHold(), g.mouse = 3; // (the press that opened it is none of the page's)
    g.hand.was = ~0u;
    if (!back)
    {
        g.before.clear();
        for (const dealers::Desc& d : dealers::Held())
            g.before.push_back(d.id);
        dealers::TakeSnap(); // (the visit's snapshot, as the window takes it: what was held before it sells used)
    }
    Log("hud2 dock: the %s page is open%s%s", page == kMarket ? "trader's" : "equipment dealer's", back ? " again" : "", kept.empty() ? "" : ", its basket kept");
}
// A game window about to open at its door (core\host\uihooks.h SetDoor; the pages' rows, h2_dockfacts.h Spec): the page in its
// place where one may stand, else the game's own
static_assert(kAtDealer == hostcalls::kDoorDealer && kAtNavService == hostcalls::kDoorNavService && kAtNNPanel == hostcalls::kDoorNNPanel,
              "h2dock: the doors as the host numbers them");
namespace
{
// (the door's answer said in the status and the log; `taken` returned)
// (`again`: the game asks this door anew each frame: the same answer is said once)
bool Taken(int door, int kind, bool taken, const char* why, bool again = false)
{
    char s[160];
    sprintf_s(s, "door %d kind %d: %s", door, kind, why);
    if (!again || g.doorSaid != s)
        Log("hud2 dock: %s", s);
    g.doorSaid = s;
    return taken;
}
} // namespace
// Why a page has nothing to show here now, null: it has. ONE question for the door (Take: the page stands with its fault line) and for
// what offers the page (the boards' tab beside, ReadBeside: never a tab to such a page). `nothing`: the game opens nothing there either
const char* WhyNotHere(int page, bool& nothing)
{
    nothing = false;
    if (Holds(page) && !dealers::Ready())
        return "a symbol of the dealers' market is missing";
    if (const PageOps* const ops = OpsOf(page); ops && ops->missing)
        if (const char* const why = ops->missing())
            return why;
    if ((page == kJobBoard || page == kNewsPage) && boardscreen::OpensHere() == 0) // (where the game opens nothing, nothing opens)
        return nothing = true, "the game opens no board here (its location gate 0x438C00 is 0): no page either";
    return nullptr;
}
namespace
{
bool Take(int door, int kind)
{
    const int page = PageAtDoor(door, kind);
    // (a dealer's window of the game's opens its own list, NN_Inventory, at the same door: exe::OpenDealer makes both before it asks. Taken
    // here, the ship dealer's final stage stood off the screen for good and no ship could be bought. Our TRADER and EQUIPMENT pages have no
    // NN_Dealer under them, and none is left when INVENTORY asks during the final stage's close slide: this page opens there)
    if (u32 dealer = 0, state = 0; page == kInventory && (dealer = uiclick::Find("NN_Dealer")) != 0 && winplates::R32(dealer + 0x6C, state) && !(state & 4)) // (4: the control is deleted, docs\game\windows.md)
        return Taken(door, kind, false, "the list of the game's dealer window: the game's own");
    if (Keeps()) // (the death's log: asked again, or any other window of the Neural Net asked over it - it stays, its buttons with it)
        return Taken(door, kind, true, "the death's log keeps the door", true); // (NN_MainButton::Update sends 0x67 each frame of the force mode)
    if (g.deathGiven && mlogscreen::ForcedLog())
        return Taken(door, kind, false, "the death's log was given back: the game's own windows", true);
    // (the Neural Net's next window - the shoulders, a tab, its key - takes a Neural Net page's place, as one window of the game's takes
    // another's: left under it, the page came back as that window closed, and the step back to it read as its door asked again, which
    // closes it. In a slide the game drops the press (0x45CCF0): the page stays then)
    // (the one over the game's nav map goes with that window, not here: the game closes it first)
    if (page == kNoPage && door == kAtNNPanel && StepsWindows(g.page) && !Spec(g.page).over && !room::NNWindowBusy())
        Close("the Neural Net's next window");
    if (page == kNoPage) // (a window no page stands in for: said only in the status)
        return g.doorSaid = "door " + std::to_string(door) + " kind " + std::to_string(kind) + ": no page", false;
    // (the game's own window only where no page, not even its fault line, can stand: OW 2148)
    if (const char* const cannot = !g.on ? "off: the game's window" : !CanDraw() ? "HUD 2 does not draw (its files not read or refused, or frame after frame): the game's window" : nullptr)
        return Taken(door, kind, false, cannot);
    if (door == kAtNNPanel && OverMap() && nnwin::ClosesFirst() && PictureFirst(kind)) // (whichever window is asked: the map goes for it)
        return Taken(door, kind, true, "the map's last picture first, then the press goes on");
    if (door == kAtNNPanel && nnwin::ClosesFirst()) // (another window of the Neural Net's still stands: the map's, a page's not yet ours)
        return Taken(door, kind, false, "the game closes its open window first, then this door asks again");
    if (page == kLog && mlogscreen::ForcedLog() && !mlogscreen::DeathReady()) // (the only ways out of the death)
        return Taken(door, kind, false, "a symbol of the death log's buttons is missing: the game's window", true);
    if ((page == kGroup || page == kChat) && !mpgroup::Online()) // (alone there is nobody: the game has no button for them then, and what it does with the command stays its own)
        return Taken(door, kind, false, "no server: the game's own window");
    bool nothing = false;
    const char* const missing = WhyNotHere(page, nothing);
    if (nothing)
        return Taken(door, kind, true, missing);
    if (page == g.page && Spec(page).againCloses) // (its button pressed again: the game's window would close)
        return Close("its door asked again"), uisound::Play(uisound::kSwish), Taken(door, kind, true, "page closed: asked again");
    if (OfRoom(g.page) && g.page != page) // (the room's page under a Neural Net window's, by its key or a tab: it stands again after it)
        Close(StepsWindows(page) ? "a page of the Neural Net's over it" : "another of the room's windows", StepsWindows(page));
    if (g.testFault == kTestFaultBefore) // (TEST ONLY `hud2 core dock fault before`: ... before a page began)
        g.testFault = 0, RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
    if (missing || g.testFault == kTestFaultMissing) // (TEST ONLY `hud2 core dock fault missing`: as on an exe without its symbols)
    {
        g.testFault = 0, Begin(page);
        if (!Placed())
            return Close("no place for it: not docked, nor in flight"), Taken(door, kind, false, "off, or not docked");
        return Faulted(kWFaultOpen), Taken(door, kind, true, (std::string(missing ? missing : "TEST ONLY") + ": the page stands with its fault line").c_str());
    }
    Open(page);
    if (g.testFault == kTestFaultOpen) // (TEST ONLY `hud2 core dock fault open`: a bad read in the open, as a real one)
        g.testFault = 0, RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, nullptr);
    if (!Placed())
        return Close("no place for it: not docked, nor in flight"), Taken(door, kind, false, "off, or not docked");
    // (the opener this door stands before sounds the window's motion: taken here, the page's - once a change: where the game closed a window of
    // its own first, that close sounded for both, nnwin::Switching)
    if (!(door == kAtNNPanel && nnwin::Switching()))
        uisound::Play(uisound::kSwish);
    const char* const why = Hidden(); // (a scene, a window of the game's still there, one sliding: the page stands once it is gone)
    return Taken(door, kind, true, why ? (std::string("page open in its place, not seen yet: ") + why).c_str() : "page open in its place");
}
// (where the bad read was: its module and offset, said in the FATAL line)
int DoorFault(EXCEPTION_POINTERS* p, uintptr_t& at)
{
    if (p->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION)
        return EXCEPTION_CONTINUE_SEARCH;
    at = reinterpret_cast<uintptr_t>(p->ExceptionRecord->ExceptionAddress);
    return EXCEPTION_EXECUTE_HANDLER;
}
// (a C++ exception in the page's opening - an allocation - is caught here, its own frames unwound; -1: one was, answered in Door)
int TakeCaught(int door, int kind)
{
    try
    {
        return Take(door, kind) ? 1 : 0;
    }
    catch (const std::exception& e)
    {
        Log("FATAL: hud2 dock: an exception as the page of door %d, kind %d opened (%s)", door, kind, e.what());
    }
    catch (...)
    {
        Log("FATAL: hud2 dock: an exception as the page of door %d, kind %d opened", door, kind);
    }
    return -1;
}
// The opening met a fault: the page asked for stands and says so, begun or not (OW 2148: the game's window does not open in its place).
// The game's only where no page stands in for that window, or none can stand. (Another fault here is the host's: uihooks.cpp DoorTaken)
bool AfterFault(int door, int kind)
{
    const int page = PageAtDoor(door, kind);
    if (page == kNoPage || !g.on || !CanDraw())
        return Close("a fault as its window opened"), Taken(door, kind, false, "a fault, and no page can stand: the game's window");
    if (g.page != page)
    {
        if (g.page != kNoPage)
            Close("another page's opening met a fault", OfRoom(g.page) && StepsWindows(page));
        Begin(page);
    }
    if (!Placed())
        return Close("no place for it: not docked, nor in flight"), Taken(door, kind, false, "off, or not docked");
    return Faulted(kWFaultOpen), Taken(door, kind, true, "a fault as it opened: the page stands with its fault line");
}
} // namespace
bool Door(int door, int kind)
{
    if (door == hostcalls::kDoorBanner) // (asked each frame: no page opens, nothing said)
        return OverScene() && hud2::DockStands();
    uintptr_t at = 0;
    __try
    {
        const int taken = TakeCaught(door, kind);
        if (taken > 0 && door == hostcalls::kDoorNNPanel && tradescreen::Open()) // (the opener this page stands in for ends an open trade: 0x45CCF0)
            (void)tradescreen::Close();
        if (taken >= 0)
            return taken != 0;
    }
    __except (DoorFault(GetExceptionInformation(), at))
    {
        HMODULE mod = nullptr;
        char name[MAX_PATH] = "?";
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(at), &mod))
            GetModuleFileNameA(mod, name, MAX_PATH);
        const char* const base = strrchr(name, '\\');
        Log("FATAL: hud2 dock: a bad read as the page of door %d, kind %d opened (at %s+0x%X)", door, kind, base ? base + 1 : name,
            static_cast<unsigned>(at - reinterpret_cast<uintptr_t>(mod)));
    }
    return AfterFault(door, kind);
}
} // namespace h2dock
