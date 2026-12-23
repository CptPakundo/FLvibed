// What the files of HUD 2's docked pages in the game share (h2_dock.h their one outside face): their state, a page's row of calls, and
// what each file gives the others. h2_dock.cpp: the frame, the draw, the rows; h2_dockdoor.cpp: the doors, the pages open and closed;
// h2_dockinput.cpp: the pad, the keys, the mouse; h2_dockdealer.cpp: the dealers' two; h2_dockbar.cpp, h2_dockrepair.cpp,
// h2_dockstatus.cpp, h2_docklog.cpp, h2_dockinfo.cpp, h2_dockinv.cpp, h2_dockboards.cpp, h2_dockships.cpp, h2_dockgroup.cpp, h2_dockchat.cpp: a page (or two alike) each; h2_docktest.cpp: the TEST ONLY verbs.
#pragma once
#include "h2_dock.h"

#include "clock.h"
#include "flexe.h"
#include "h2_ask.h"
#include "h2_dockcam.h"
#include "h2_dockhand.h"
#include "h2_dockread.h"
#include "h2_game.h"
#include "log.h"
#include "text.h"
#include "game/baseinfo.h"
#include "game/dealers.h"
#include "game/fl.h"
#include "game/hostcalls.h"
#include "game/mpgroup.h"
#include "game/screens/nnhelp_screen.h"
#include "game/screens/status_rules.h"
#include "game/screens/status_screen.h"
#include "game/space.h"
#include "game/uisound.h"

#include <algorithm>

namespace h2dock
{
constexpr int kReadTries = 3;     // a page's read that faults is tried so often in one open before the page says it stopped
constexpr int kTestFaultOpen = 1, kTestFaultPress = 2, kTestFaultRead = 3, kTestFaultFirst = 4, kTestFaultMissing = 5, kTestFaultBefore = 6;

// what the lists were read from: another one, they are read again
struct Stamp
{
    u32 base = 0, ship = 0, cash = 0;
    int level = 0, filter = 0;
    float standing = 0;
    uint64_t held = 0;
    bool operator==(const Stamp& o) const
    {
        return base == o.base && ship == o.ship && cash == o.cash && level == o.level && filter == o.filter && standing == o.standing && held == o.held;
    }
};
struct State
{
    bool on = false;      // the dealers' door is ours: the new flight HUD stands (Update), or the TEST verb's `on`
    bool testOff = false; // TEST ONLY `hud2 core dock off`: no page this session (`on` clears it)
    int testFault = 0;    // TEST ONLY `hud2 core dock fault open|before|missing|press|read|first`: the next open (its page begun, not yet begun, without its symbols) or press, or the open page's reads or first frame, meet a fault (once)
    std::string testPicName; // TEST ONLY `hud2 core dock picname <name>`: the boards' rows ask for this picture name
    std::string testPicLib;  // TEST ONLY `hud2 core dock piclib <path under DATA>`: ... in this library (a fixture's)
    int page = kNoPage;  // the page open; where it was opened
    u32 base = 0;
    std::string room, owner;
    bool stands = false; // it stands this frame, seen by the update; `drawn`: it has been drawn, so a press means something
    bool drawn = false;
    int readFaults = 0;   // this open's reads that faulted (ReadFaulted)
    std::string barClosed; // the room whose people's page was closed after a fault: not opened again until the room is left
    u32 openedAt = 0, readAt = 0;
    u32 askedBase = 0; // the base the looks worker has answered for (Ahead)
    Hand hand;
    Facts facts;
    Stamp stamp;
    u32 reads = 1;       // the facts read (ReadAll counts them; never 0): the checkout's sum is weighed again on each new read
    u32 chargedRead = 0; // ... the read Facts::charged was weighed on (0 none: Open and Close clear it)
    std::vector<h2::Window> windows; // what the facts describe
    int parts = -1;                  // the card's parts sent so far
    std::wstring said;               // what the dealer said to the last press
    bool whole = false;  // the cart's checkout is out, all of it at once: waiting for its answers (WholeStep); since when
    u32 wholeAt = 0;
    Asked then;          // the leave the confirm was asked on, done when the checkout is
    // the ship's view the folded card leaves free, as last drawn, and the screen it was drawn on: the camera keeps it while the card
    // stands whole (no view is drawn then); a new screen size forgets it
    dockcam::Window view;
    int viewW = 0, viewH = 0;
    std::vector<u16> before; // what was held when the page opened: anything else is NEW
    u32 keptBase = 0;    // the page a Neural Net window's page stands over, at this base: it stands again after it, its hand and its basket as
    int keptPage = kNoPage; // they were (KeptHere, Update)
    std::string keptRoom; // (and in this room: another room's page never brings it back with its question)
    bool back = false;    // the page opening now is that one, coming back: its hand is kept (Open)
    // the input since the last update
    u32 padPressed = 0, padHeld = 0, keyPressed = 0, keyHeld = 0, mouse = 0;
    PadA padA;
    PadHold padHold;
    bool wheelHeld = false;
    int notches = 0;   // this frame's over the ship (h2_dock.h Shown3d::notches)
    h2::WinHit pointed; // what of the page the mouse is on, its button held there (h2_window.h Window::pointed)
    bool pressing = false;
    h2ask::Under ask; // a question over the page: the presses are its own
    int testWheel = 0; // TEST ONLY (Command `wheel`): notches as the player's own wheel gives them
    bool testButton = false; // TEST ONLY (Command `button 1|0`): the left button held as a player holds it (the debug verb `mbtn`'s
                             // is rewritten each frame by the pad's A, controller_menus.cpp: no drag can be held with it)
    h2::WinHit drag;      // the card's words' bar the button was pressed on (ReadIns: held till it is let go)
    bool dragging = false;
    float ptrX = 0, ptrY = 0; // the pointer as this frame read it (the status: a check's mouse in a held world)
    std::vector<int> keysTaken; // keys whose press was the page's: their release is too
    BarHand bar;                // the bar's hand (h2_dockhand.h BarStep)
    struct Offer
    {
        std::string person; // (Person::id)
        std::wstring word;  // the game's word for it; "" none
        int icon = 0;       // its cursor's picture
    };
    std::vector<Offer> offers; // what each person's talk brings, by the cursor the game's hover-enter sets: all as the page opens, one again at each hover
    bool barUntried = false;    // the bar's page said once on a server: untried there (OW 2147)
    std::string doorSaid;       // the last door's question and its answer (the status)
    MendHand mend;              // the repair page's hand (h2_dockhand.h MendStep)
    std::string mendCard;       // ... whose card the page's card holds (a row's id and health), "" none read
    bool mendUntried = false;  // the repair page said once on a server: untried there (OW 2030)
    u32 mendSentAt = 0;         // REPAIR sent and not yet answered (its credits not moved): no second REPAIR is sent meanwhile
    long long mendCredits = -1; // the credits when it was sent
    MendHand look;              // the STATUS page's hand (h2_dockhand.h FactionStep: the repair page's walk, no ticks)
    FactionView factions;       // ... its list's filter and order: the player's until he changes them, over every open
    bool byName = false;        // ... the order its rows stand in now
    int firstRow = 0;           // ... the row at its list's top, as last drawn
    int lookText = 0;           // ... its faction card's line at the top (h2_dockhand.h TextStep)
    pageinput::RepeatState lookRead;
    statusscreen::Pilot pilot;  // the STATUS page's last answer read (status_screen.h PilotNow)
    u32 pilotFrom = 0;          // the answer count at its open: only a later answer is shown (an earlier visit's is stale)
    std::string cardOf;         // whose card the page's card holds (a faction's id)
    bool pilotUntried = false;  // the STATUS page said once on a server
    bool logUntried = false;    // the LOG page said once on a server
    LogHand logHand;            // the LOG page's hand (h2_dockhand.h LogStep)
    int logTab = 1;             // its tab (mlogscreen kTabLog 0, kTabMission 1), the window's opening rule's at its open
    bool logDeath = false;      // opened in the window's force mode (a death, a failed mission): its buttons, no CLOSE
    bool deathGiven = false;    // ... given back to the game (Close): its own window has the door until the force mode ends
    uint64_t logStamp = 0;      // the journal as last read (mlogscreen::JournalStamp) and for which tab
    int logReadTab = -1;
    u32 whereDue = 0;           // when its card of where the player is is read again (WallMs; 0 at once)
    InfoHand info;              // the INFO page's hand (h2_dockhand.h InfoStep); its words as the game composes them, their target,
    infobody::Model infoWords;  // when its lists are read again (WallMs; 0: the open's first read), whether it was said on a server
    u32 infoOf = 0, infoDue = 0;
    std::wstring sector;        // the sector the ship is in, as the plate at the top left says it on every page in space (SectorInto); when
    u32 sectorDue = 0;          // it is read again
    bool infoUntried = false;
    HoldHand holdHand;          // the INVENTORY page's hand (h2_dockhand.h HoldStep); what the player had as last read, when it is read
    uint64_t holdStamp = 0;     // again, and the row its card was read for ("" none)
    u32 holdDue = 0;
    std::string holdCard, holdSaidOf; // (... and the row what a press came to stands on, `said`)
    int holdTag = 0;            // ... the thing COMPARE was pressed on (its id), 0 none
    int holdThrow = 0, holdThrowN = 0; // JETTISON agreed in the question box: which, how many; sent at the next read
    u32 holdSentAt = 0;         // ... or MOUNT, sent and not yet seen in the list: no second is sent, the world runs so long (HoldWaits)
    bool holdUntried = false;
    // ---- CHAT and GROUP (their lists' hand: `info`)
    mpgroup::Model mp;          // the players and the group as last read, what they stood at then, when they are read again
    u32 mpGeneration = 0, mpDue = 0;
    MpSort mpSort, mpSorted;    // the order the player set, over every open; the one the rows stand in
    std::string mpRow[kInfoLists]; // the row in hand of each list (its id), wherever it stands now
    bool mpLeave = false;       // LEAVE GROUP agreed in the question box: done at the next read
    std::wstring mpSaid, mpLast; // what came of the last press (a refusal of ours, or the game's own line in the chat since); the chat's last line then
    std::string mpSaidOf;       // ... the row it was on
    u32 mpAskedAt = 0, mpHeardAt = 0; // ... when it was, 0 none waits; when the chat is looked at again
    bool mpUntried = false;
    uint64_t chatStamp = 0;     // (CHAT's) the log as last read, when it is looked at again, the game's recipient of the line as last seen
    u32 chatDue = 0, chatTo = 0;
    // ---- (CHAT and GROUP end)
    bool paused = false;        // a Neural Net page in flight stopped the world this frame (nnpage::WorldPauseRule)
    bool live = false;          // ... or the world runs on under it
    std::string peopleRoom;     // the room the people probe last read (PeopleHere), its characters' count then and its answer
    size_t peopleSeen = 0;
    bool people = false;
    u32 hoverFails = 0;         // the game's hover tracker refused or faulted (logged at the first)
    // the JOB BOARD's and the NEWS's (one hand, their reads: boardscreen's store)
    LogHand noticeHand;
    uintptr_t picked = 0;       // the row in hand last frame (a new one ends the refusal shown)
    uintptr_t revealed = 0;     // the row last revealed (the window reveals at its opening and at each selection)
    u32 answerFrom = 0;         // the acceptance answers' count at the send: a later one is this page's
    std::string jobAgreed;      // the offer (Notice::id) whose ACCEPT the question box was just answered CONFIRM; "" none
    bool noticeUntried = false;
    std::vector<uintptr_t> noticesOf; // the store's rows as last read (read again when they change)
    ShipHand ships;             // the ship dealer's hand (h2_dockhand.h ShipStep)
    u32 shipsUndrawn = 0;       // ... the game's window over which not even the page's fault line was drawn (Update): left alone until it closes
    u32 mapUndrawn = 0;         // ... the game's map likewise
    MapHand map;                // the MAP page's hand (h2_dockhand.h MapStep)
    int mapWheel = 0;           // ... the wheel turned off its panels, the map's (MapNotches)
};
extern State g;

// The pages with no dealer, one row each (h2_dock.cpp OpsOf; the dealers' two have none: their visit is Open's and Update's
// own path). Each member null where the page has none
struct PageOps
{
    const char* (*missing)(); // the symbol without which the page has nothing to show (it stands with its fault line, Take); null: it has all
    void (*open)();
    MendAsk (*step)(const Ins& in, float dt); // the hand's step over the page drawn (PageFrame: the one frame path)
    bool (*read)(const MendAsk& a);           // its own reads and actions after the step; false: it closed
    void (*said)(std::string& s); // its part of `hud2 core dock status` (the bench compares it with the game's window's)
    bool (*waits)();              // in flight the world's hold waits (STATUS: for the server's answer, which the hold would stop)
    bool (*keeps)();              // it keeps the Neural Net's door against every other page, stands with no flight and holds nothing (the death's log)
    void (*hot)(int sw, int sh);  // its boxes in the game's hit test; null: the whole screen
};

// ---- h2_dock.cpp
const PageOps* OpsOf(int page);
std::string TitleSaid(int page);
inline void Nothing(int) {}
// a close of the game's window under a page (the Neural Net's command that asks it; kShipsClose: the ship dealer's) waits for its last picture
constexpr int kShipsClose = 0;
bool PictureFirst(int cmd);
// a standing's colour, as STATUS has it
inline int ToneOfBand(statusrules::Band b) { return StandingTone(b <= statusrules::Unfriendly ? -1 : b >= statusrules::Warm ? 1 : 0, b == statusrules::Unfriendly); }

// ---- h2_dockdoor.cpp: the doors, the pages open and closed, a page's fault
bool Keeps();
bool Flying();
const char* Hidden();
bool CanDraw();
bool Holds(int page);
bool OfRoom(int page);
bool KeptHere();
void ForgetKept();
void Close(const char* why, bool keep = false);
void Open(int page, bool back = false);
void Faulted(int word);
void FaultFrame(float dt, bool pad);
bool ReadFaulted(const char* what);
void Untried(bool& said, const char* what, const char* ow = "OW 2147");
bool Door(int door, int kind);
const char* WhyNotHere(int page, bool& nothing); // why the page would have nothing to show here now, null: it has

// ---- h2_dockinput.cpp: the pad, the keys, the mouse
bool ReadKeys(Facts& f, bool pad);
bool TextMore();
int TextKept(int text);
Ins ReadIns(bool pad);
void HoldWheel(bool on);

// ---- h2_dockdealer.cpp: the dealers' reads, their presses, the one checkout, their camera
Stamp StampNow();
bool Same(const Basket& a, const Basket& b);
void HandToFacts();
void Rows();
void Say();
void ReadAll();
bool Refresh(u32 now);
bool Do(const Asked& a, u32 now);
bool WholeStep(u32 now);
void FeedCamera();

// ---- h2_dockbar.cpp: the bar's people
bool PeopleHere();
bool HoverCall(int x, int y, bool talk);
bool HoverAt(const h2::WinPoint& b, bool talk);
void OpenBar();
MendAsk BarStepOf(const Ins& in, float dt);
bool BarRead(const MendAsk&);
void BarSaid(std::string& s);
void BarHot(int, int);

// ---- h2_dockrepair.cpp: REPAIR
const char* RepairMissing();
void OpenRepair();
MendAsk RepairStep(const Ins& in, float dt);
bool RepairRead(const MendAsk& asked);
void RepairSaid(std::string& s);

// ---- h2_dockstatus.cpp: STATUS
const char* StatusMissing();
void OpenStatus();
MendAsk StatusStepOf(const Ins& in, float dt);
bool StatusRead(const MendAsk&);
void StatusSaid(std::string& s);
bool StatusWaits();

// ---- h2_docklog.cpp: the LOG, a death's too
const char* LogMissing();
void OpenLog();
bool DeathStep(int button);
MendAsk LogStepOf(const Ins& in, float dt);
bool LogRead(const MendAsk& a);
void LogSaid(std::string& s);
bool LogKeeps();
int MapTab(); // (the MAP among the page's tabs, -1 none: SHOW ON MAP presses it)

// ---- h2_dockinfo.cpp: INFO
void OpenInfo();
MendAsk InfoStepOf(const Ins& in, float dt);
bool InfoRead(const MendAsk& a);
void InfoSaid(std::string& s);
void SectorInto(Facts& f); // in space: the sector behind the system's name in Facts::place
std::vector<h2::WinPara> CardWords(const std::vector<inforules::Para>& paras); // a card of the game's as a page's words
void ListsRead();          // any page of several lists: where they stand as drawn, which has the hand

// ---- CHAT and GROUP
constexpr const char* kLeaveAsk = "leave"; // the question LEAVE GROUP asks (h2_ask.h Own)
// ---- h2_dockgroup.cpp: GROUP, and what CHAT shares with it: the players read, what may be done with one and what came of it
const char* GroupMissing();
void OpenGroup();
MendAsk GroupStepOf(const Ins& in, float dt);
bool GroupRead(const MendAsk& a);
void GroupSaid(std::string& s);
void OpenPlayers(int hand);              // (a page with players opens; which list has the hand)
void MpRows(const InfoPage& p);          // the row in hand of each list, by its id, into g.mpRow
bool PlayersRead(u32 now);               // the stores and the sensors into g.mp, ordered; false: nothing changed
void PlayersInto(InfoList& l, bool all); // ... as the table's rows; `all`: the player himself and his group too
const mpgroup::Player* PlayerOf(const std::string& row);
void PlayerActs(const mpgroup::Player& p, Input invite, Input trade, bool verb); // what he may be asked, into Facts::mp
void PlayerCard(const mpgroup::Player& p, h2::WinCard& k);
int RgbOf(const mpgroup::Player& p);     // who he is, by colour (h2_playerink.h), 0 white
int GroupInk();                          // ... the group's
void MpPress(int what, const std::string& row);                                  // a press on that row done (MpDo)
std::wstring MpAnswer();                                                        // what came of the last one, "" nothing (yet)
// ---- h2_dockchat.cpp: CHAT
void OpenChat();
MendAsk ChatStepOf(const Ins& in, float dt);
bool ChatRead(const MendAsk& a);
void ChatSaid(std::string& s);
// ---- (CHAT and GROUP end)

constexpr const char* kThrowAsk = "jettison"; // the question JETTISON asks (h2_ask.h Own)
// ---- h2_dockinv.cpp: INVENTORY
const char* HoldMissing();
void OpenHold();
MendAsk HoldStepOf(const Ins& in, float dt);
bool HoldRead(const MendAsk& a);
void HoldSaid(std::string& s);
bool HoldWaits();

// ---- h2_dockmap.cpp: the MAP, over the game's own map window (OverMap, OnMapCard, MapNotches, MapPanels: h2_dock.h)
u32 MapWindow(); // the game's nav map that stands full-screen, 0 none
void OpenMap();
MendAsk MapStepOf(const Ins& in, float dt);
bool MapRead(const MendAsk& a);
void MapSaid(std::string& s);
void MapHot(int sw, int sh);
unsigned MapPad(unsigned pressed, unsigned held); // (PagePad's answer on this page)
bool MapPictured(); // (a press that closes the map waits for its last picture)

constexpr const char* kJobAsk = "job"; // the question ACCEPT asks (h2_ask.h Own)

// ---- h2_dockboards.cpp: the JOB BOARD and the NEWS
const char* JobsMissing();
const char* NewsMissing();
void OpenNotices();
MendAsk NoticeStepOf(const Ins& in, float dt);
bool NoticesRead(const MendAsk& a);
// An offer's terms (difficulty, reward) out of `text`, its FmtStr at `fs` formatted; false: none of them apart in it, `text` whole
bool TermsApart(uintptr_t fs, std::wstring& text, std::vector<std::pair<std::wstring, std::wstring>>& terms);
void NoticesSaid(std::string& s);

// ---- h2_dockships.cpp: the ship dealer, over the game's own window (TakesShips: h2_dock.h)
u32 ShipsWindow(); // the game's ship dealer window that stands, 0 none
bool CloseShips(); // its close button pressed, with the window sound; false: no such window took it
void ShipsAway(); // another page stands over it: the game's 3D ship off the screen
void OpenShips();
MendAsk ShipsStep(const Ins& in, float dt);
bool ShipsRead(const MendAsk& a);
void ShipsSaid(std::string& s);
void ShipsHot(int sw, int sh);
} // namespace h2dock
