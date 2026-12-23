// The pad in bases and NeuroNet windows: room rings, characters, dealers and window buttons through the game's own logic.
#include "padbases.h"

#include "arrow_rules.h"
#include "dealer_rules.h"
#include "room_ring.h"

#include "dimouse.h"
#include "game/events.h"
#include "game/fl.h"
#include "device.h"
#include "game/baseinfo.h"
#include "game/gamefont.h"
#include "ui/hud2_kit.h"
#include "ui/gamecard.h"
#include "game/render.h"
#include "game/room.h"
#include "game/uidraw.h"
#include "gamepad.h"
#include "ui/glyphs.h"
#include "host.h" // HostSetCursorHidden (v20)
#include "log.h"
#include "ui/options_page.h"
#include "osk.h"
#include "padmap.h"
#include "promptbar.h"
#include "game/menu.h"
#include "game/nnwin.h"
#include "text.h"
#include "ui/ui.h"
#include "ui/uikit.h"
#include "ui/uiopt.h"
#include "ui/views.h"
#include "game/nntabs.h"
#include "game/screens/board_screen.h"
#include "game/screens/market_screen.h"
#include "game/screens/offer_model.h"
#include "game/screens/shiptrade_screen.h"
#include "ui/winplates.h"

#include <algorithm>
#include <sstream>

// (ASCII only: the build reads the sources as cp1252, so non-ASCII text goes in as \u escapes)
namespace padbases
{
using glyphs::Id;

// ---------------------------------------------------------------- the screens (by the game's visible windows)
// Control names verified in game 25 Oct 2026 (HDE 0.7.1, Manhattan; docs\game\windows.md "Base windows").
enum class Screen
{
    None,
    Room,       // a base room: the NavBar's buttons (and the bar's characters)
    Offer,      // ScriptSequence_OfferDialog: OfferDialogAcceptButton / DeclineButton
    Jobs,       // NN_MissionVendor: MissionVendorSummaryBox0..4 (+ IconFrame), ...SummaryScroll, ...AcceptButton, ...CloseButton
    News,       // NN_News: NewsHeadlineBox0..3 (+ IconFrame), NewsCloseButton
    Commodity,  // NN_Dealer without filters: ItemButton1..5 / ItemView01..05 (#2 = the cargo list NN_Inventory),
                // Inventory_Scroll, QuantitySlider, BuySellTradeButton, Inventory_Close
    Equipment,  // NN_Dealer with Filter_Weapons / _Ammo / _Equipment / _CargoBay; the player's rows carry EquipToggleN
                // (the ship dealer's final stage is this window too: ShipFinal)
    ShipDealer, // NN_ShipTrader: ShipTraderShipNameFrame0..2 (+ IconFrame), ShipTraderBuyButton, ShipTraderCancelButton
    NnLog,      // NeuroNetStoryStar: MissionButton / LogButton, ScrollV_1, StoryStarCloseButton
    NnPlayer,   // NN_PlayerInfo: PlayerInfoFactionFrame0..5, PlayerInfoScroll, PlayerInfoCloseButton
    NnHelp,     // NN_Help: ScrollV_2, PlayerInfoCloseButton (the same name as the status window's)
    NnInventory, // NN_Inventory alone (in space): Inventory_Close
    Repair,      // NN_Repair (IDS_NN_REPAIR_YOUR_SHIP): RepairCheckBox0..8, RepairToggleChecks, RepairOkButton (only
                 // with something damaged), RepairCancelButton (research\evidence\controller_ui\hud2x_inventory.md 1.13)
    BestPrices,  // NN_CommodityByBase: the inventory's TradeRouteButton; a page, CommodityByBaseCloseButton alone answers
    NavMap       // NeuroNetNavMap while docked: padmap owns it as in space (the room's NavBar stays visible under it)
};
static const char* ScreenName(Screen s)
{
    switch (s)
    {
    case Screen::Room: return "room";
    case Screen::Offer: return "offer";
    case Screen::Jobs: return "jobboard";
    case Screen::News: return "news";
    case Screen::Commodity: return "commodity";
    case Screen::Equipment: return "equipment";
    case Screen::ShipDealer: return "shipdealer";
    case Screen::NnLog: return "missionlog";
    case Screen::NnPlayer: return "playerinfo";
    case Screen::NnHelp: return "help";
    case Screen::NnInventory: return "inventory";
    case Screen::Repair: return "repair";
    case Screen::BestPrices: return "bestprices";
    case Screen::NavMap: return "navmap";
    default: return "none";
    }
}

struct Ring
{
    std::string label, control; // "Bar", "ButtonControl2"
    u32 ctl = 0;
    int number = 0;
};

static Where g_where = Where::Menu;
static Screen g_screen = Screen::None;
static float g_screenRefresh = 0;
static u32 g_owned = 0;          // XINPUT masks consumed this frame
static bool g_pageStick = false; // a HUD 2 page took the right stick this frame (PageOwnsStick)
static bool g_cursorShown = false; // the stick showed the cursor last (a D-pad / bumper press hides it)
static bool g_cursorBefore = false; // ... as it was before this frame's buttons
static bool g_pageStands = false, g_pageCursor = false; // a HUD 2 page stood in the last pad frame (not the offer's); the cursor is at home on it (UpdatePage)
static float g_dt = 0;
static float g_release = 0; // a cursor snap in flight: release the drive after this
static u32 g_lastHovered = 0;
static float g_lastScrollPos = -1; // the dealers' list bar: a scroll under the focus re-selects the row
static bool g_padCursorNoted = false;
static bool g_arrowHidden = false; // the game's cursor arrow hidden through the host (HostApi v20 SetCursorHidden)
static bool g_modal = false;       // a modal window is over the base: this code stands down (ModalOpen)
// The frame's arrow decision (NoteFrame / Update) and Overlay's stand-down: overlay passes since the last pad frame.
static bool g_wantHidden = false;
static bool g_menuScreen = false; // padmenus has one of its screens up this frame
static bool g_baseFrame = false;  // this pad frame ran Update (a base screen, a window over the flight: its rule decided the arrow)
static int g_overlaysIdle = arrowrule::kIdleCap;

static void ApplyCursorHidden(bool hidden)
{
    if (hidden == g_arrowHidden)
        return;
    g_arrowHidden = hidden;
    HostSetCursorHidden(hidden);
}
// The pad cursor rule (controller.md 6.2): the arrow hides while the pad cursor is hidden - a direct button hid it, or
// pad_cursor 0 allows no free cursor at all; the stick shows it again.
static bool ArrowRule();

// rooms
static std::vector<Ring> g_ring;
static int g_current = -1; // index into g_ring
static std::string g_lastGoto;
static room::Hotspot g_launch, g_news, g_jobs, g_repair, g_view; // ctl 0 = absent
// Y in a room: its own action - the launch, else the job board, else the equipment room's CHANGE VIEW (IDS_EQUIPMENT_ROOM_RIGHT, the room's camera button;
// Shockwave, 7 Nov 2026)
static const room::Hotspot& YSpot() { return g_launch.ctl ? g_launch : g_jobs.ctl ? g_jobs : g_view; }
static const wchar_t* YWord() { return g_launch.ctl ? L"LAUNCH" : g_jobs.ctl ? L"JOB BOARD" : L"CHANGE VIEW"; }
static const char* YName() { return g_launch.ctl ? "launch" : g_jobs.ctl ? "job board" : "change view"; }
// X in a room: the news where the room has it (a bar), else the repair (the equipment room, a station's Deck and dealers: Shockwave, 7 Nov 2026 - the left
// stick's cursor was the only way in, and Y launches on the Deck)
static const room::Hotspot& XSpot() { return g_news.ctl ? g_news : g_repair; }
static const wchar_t* XWord() { return g_news.ctl ? L"NEWS" : L"REPAIR"; }
static std::string g_busy;
static float g_roomRefresh = 0;
static std::string g_pendingRoom; // a ring step while the NavBar is busy
static float g_pendingFor = 0;
static float g_pendingSettle = 0; // the bumpers' pick waits this long for the next step (nntabs::kSettleSeconds)

// the room's characters, in screen order (left to right by the game's own pick box, baseinfo::CharacterScreenRect)
struct Char
{
    void* obj;
    std::string offer; // talk_story ...
    int rank;          // the offer's rank (0 = the story star)
    float sx;          // the box's centre x on screen (pixels), -1 unknown
    bool player;       // the player's own room character (Trent): baseinfo::CharacterIsPlayer
};
static std::vector<Char> g_chars;
static std::vector<void*> g_charObjs; // the host's live list as last read (a change = another room / cast: re-read)
static int g_charFocus = -1;
static void* g_hovered = nullptr; // the character room::Hover is on
static float g_charRefresh = 0;
static float g_rehover = 0;
static bool g_conversation = false; // a character talks to the player / the room scene runs (InConversation)

// dealers / jobs / ships
static float g_aHeld = 0; // seconds A has been down (0 = up)
static bool g_aFired = false;
// After a trade the game clears the row's selection and the transfer panel stays gone (measured 5 Nov 2026), so a second
// hold would find no button: the focused row is selected again. A few tries, as the clear comes a moment after the trade.
static int g_tradeTries = 0;
static float g_tradeWait = 0;
static bool g_tradeBack = false; // the trade was a tap on the button itself: the focus returns to the row
static float g_trigRepeat[2] = {}; // LT, RT repeat timers
static float g_trigHeld[2] = {};
static bool JettisonOpen();
static int g_filter = -1;
static int g_nnTab = -1;
static int g_qtyPos = -1, g_qtyMax = -1; // the quantity slider as last read (the quantity line)
static int g_side = 1;                   // 1 dealer, 2 the player's side (as last seen under the focus)
static float g_enterSnap = 0;            // a dealer just opened: put the focus on its first row (retried this long)
static float g_closeHeld = 0;            // B came during the window's open / close slide: clicked when it ends (s left)
static u32 g_lastRow = 0;                // the dealers: the list row the focus was last on (B from the transfer panel)
constexpr float kCloseHoldSec = 2.0f;    // the slides take ~0.5 s each (measured at 190 fps and in vanilla 1.1)

// (the inventory has Filter_Commodity too; the dealer does not show it, and CycleFilter passes over what is not shown)
static const char* kFilters[5] = {"Filter_Weapons", "Filter_Ammo", "Filter_Equipment", "Filter_CargoBay", "Filter_Commodity"};

// ---------------------------------------------------------------- helpers over the game's controls
static u32 Vis(const char* name) { return uiclick::FindVisible(name); }
static bool ClickName(const char* name, const char* why)
{
    const u32 ctl = Vis(name);
    const bool ok = ctl && uiclick::Click(ctl);
    events::Push("pad %s: %s %s", why, ok ? "clicked" : "no click on", name);
    return ok;
}
static bool Starts(const char* s, const char* prefix) { return strncmp(s, prefix, strlen(prefix)) == 0; }
static int TrailingNumber(const std::string& s)
{
    size_t i = s.size();
    while (i > 0 && isdigit(static_cast<u8>(s[i - 1])))
        --i;
    return i < s.size() ? atoi(s.c_str() + i) : 0;
}
// The window a dealer row belongs to, by the names up its parent chain: 1 the dealer's list (under the control named
// NN_Dealer), 2 the player's (the other list: its window is named NN_Inventory in the commodity trader and carries no
// visible name in the equipment dealer). 0 when `ctl` is no row control (`isRow` false) and not under the
// dealer's window.
static int SideOf(u32 ctl, bool isRow)
{
    __try
    {
        u32 c = ctl;
        for (int guard = 0; c && guard < 12; ++guard)
        {
            const char* n = ui::ControlName(c);
            if (strcmp(n, "NN_Dealer") == 0)
                return 1;
            if (strcmp(n, "NN_Inventory") == 0)
                return 2;
            c = Mem<u32>(c + 4);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return ctl && isRow ? 2 : 0;
}
// The control under the game's cursor by the game's own hit test (ui::HitTest), not the game's hovered pointer: out of
// focus (background tests) the game does not recompute its hover for the virtual cursor's moves, the
// hit test answers for any position. This is "the focus": the generic D-pad navigation parks the cursor on a control.
static u32 Focused()
{
    return static_cast<u32>(ui::HitTest(static_cast<float>(fl::MouseX()), static_cast<float>(fl::MouseY())));
}
// A room character's hovered flag (+0x2F8: set by its hover-enter, docs\game\bases.md "Base rooms / characters").
static int HoverFlag(void* obj)
{
    __try
    {
        return Mem<u8>(reinterpret_cast<uintptr_t>(obj) + 0x2F8);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
}
// Puts the focus (the game's cursor) on a control, as UpdateUiNav's SnapTo does.
static bool Snap(u32 ctl)
{
    if (!ctl)
        return false;
    // the control tree's rectangle, when the game's hit test agrees (the dealer window's player-side rows project
    // elsewhere in the tree walk: ItemView01#2 read (2476, 1541) while drawn at ~(1060, 650) at 4K);
    // else the hit-test probe's rectangle (the game's own answer for every screen cell)
    for (const ui::Item& it : ui::Collect())
        if (it.ctl == ctl && ui::HitTest(it.x, it.y) == ctl)
        {
            dimouse::MoveTo(it.x, it.y);
            g_release = 0.12f;
            return true;
        }
    // (PERF 25 Oct 2026: the shared probe result, ui::CollectAllCached - a fresh ui::Probe here cost up to 5.6 ms a call
    // and the dealer's entry snap retried it every frame for a second)
    for (const ui::Item& it : ui::CollectAllCached())
        if (it.ctl == ctl)
        {
            dimouse::MoveTo(it.x, it.y);
            g_release = 0.12f;
            return true;
        }
    return false;
}
// A row of a list window (walking rows selects them: the game's transfer panel / description follows the focus).
static bool IsRow(const char* n)
{
    return Starts(n, "ItemButton") || Starts(n, "ItemView") || Starts(n, "MissionVendorSummaryBox") ||
           Starts(n, "MissionVendorIconFrame") || Starts(n, "NewsHeadlineBox") || Starts(n, "NewsHeadlineIconFrame") ||
           Starts(n, "ShipTraderShipNameFrame") || Starts(n, "ShipTraderShipNameIconFrame") ||
           Starts(n, "PlayerInfoFactionFrame");
}

// Where a dealer's hold trades: a row, the game's BUY or SELL, its quantity slider. On a filter a row may stand selected behind the focus: the hold leaves it alone.
static bool OnTrade(const char* n) { return IsRow(n) || Starts(n, "BuySell") || Starts(n, "QuantitySlider"); }

// A modal window over the base or the NeuroNet window, the game's or FLvibed's: the pause menu (NN_Pause), its
// confirm (NN_Confirm), the in-game load / save screens, the death dialog, the story popup (MMOkButton), the options
// page, the OSK and the New Game prompt. While one is up this code stands down: it owns no button, draws nothing and
// hides no cursor (release acceptance 25 Oct 2026: with the pause menu open in a bar the character strip drew under
// the menu and A talked to the focused character while the game was paused). The offer dialog is this code's own
// screen (Screen::Offer), not a modal. The game's windows by their verified control names (docs\game\menus.md "Main menu,
// load screens, pause menu"; padmenus.cpp Detect uses the same), looked up with the screen refresh (10 Hz).
static bool ModalOpen()
{
    if (menu::PauseMenu())
        return true;
    // (the game's Options screen from the pause menu: the pause menu is hidden behind it - fix track 25 Oct 2026, the
    // character strip drew over the Options page in both ui_style values; its page buttons and close by name)
    for (const char* n : {"Confirm_delBtnYes", "LoadSave_LoadGame", "LoadSave_SaveGame", "LoadAutosaveButton", "MMOkButton", "MMYesButton", "MMNoButton", "MMLaterButton",
                          "PreferencesCloseButton", "VideoButton", "keymapButton"})
        if (Vis(n))
            return true;
    return false;
}
// FLvibed's own modals, per frame (cheap flags).
static bool OwnModalOpen() { return options_page::WantsInput() || osk::IsOpen(); }

static Screen Detect(Where where)
{
    // (the rumour / info window is the same dialog with OfferDialogClose2Button alone - CLOSE; verified 25 Oct 2026, a
    // Manhattan bar rumour: A on the generic focus did not close it out of focus, the game's hover is not recomputed)
    if (Vis("OfferDialogAcceptButton") || Vis("OfferDialogClose2Button"))
        return Screen::Offer;
    // (the repair window and the docked nav map lie over the room with its NavBar still visible: before the room)
    if (Vis("NN_Repair"))
        return Screen::Repair;
    if (Vis("NN_CommodityByBase"))
        return Screen::BestPrices;
    if (Vis("NN_MissionVendor"))
        return Screen::Jobs;
    if (Vis("NN_News"))
        return Screen::News;
    if (Vis("NN_ShipTrader"))
        return Screen::ShipDealer;
    if (Vis("NN_Dealer"))
        return Vis("Filter_Weapons") ? Screen::Equipment : Screen::Commodity;
    if (Vis("NeuroNetStoryStar"))
        return Screen::NnLog;
    if (Vis("NN_PlayerInfo"))
        return Screen::NnPlayer;
    if (Vis("NN_Help"))
        return Screen::NnHelp;
    if (Vis("NN_Inventory"))
        return Screen::NnInventory;
    if (where == Where::Docked && Vis("NeuroNetNavMap"))
        return Screen::NavMap;
    if (where == Where::Docked && Vis("NavBar"))
        return Screen::Room;
    return Screen::None;
}

// ---------------------------------------------------------------- rooms
static int RankOf(const std::string& offer)
{
    static const char* order[] = {"talk_story", "talk_mission", "talk_rumor", "talk_bribe", "talk_info", "talk_blowoff"};
    for (int i = 0; i < 6; ++i)
        if (offer == order[i])
            return i;
    return offer.find("dealer") != std::string::npos ? 6 : 7;
}
// The offer word the name card carries: only what the character offers (the story character is the yellow star, a
// blowoff and the dealers offer nothing to name).
static const wchar_t* OfferWord(int rank)
{
    switch (rank)
    {
    case 1: return L"JOB";
    case 2: return L"RUMOR";
    case 3: return L"BRIBE";
    case 4: return L"INFO";
    default: return nullptr;
    }
}

static int RingIndex(const std::string& label);

static void RefreshRoom()
{
    const std::vector<room::Hotspot> hs = room::Hotspots();
    g_busy = room::NavBusy();
    g_ring.clear();
    g_launch = g_news = g_jobs = g_repair = g_view = room::Hotspot();
    std::string derived;
    for (const room::Hotspot& h : hs)
    {
        if (roomring::IsRoomButton(h.behaviour) && h.ctl)
            g_ring.push_back({h.label, h.control, h.ctl, TrailingNumber(h.control)});
        else if (h.type == room::kLaunch && h.ctl)
            g_launch = h;
        else if (h.behaviour == 2 && h.ctl)
            g_news = h, derived = "Bar";
        else if (h.behaviour == 3 && h.ctl)
            g_jobs = h, derived = "Bar";
        else if (h.type == room::kRepair && h.ctl) // IDS_NN_REPAIR_YOUR_SHIP (it names no room: the Deck and the equipment room both have it)
            g_repair = h;
        else if (h.behaviour == 9 && h.ctl) // IDS_EQUIPMENT_ROOM_RIGHT: the equipment room's CHANGE VIEW
            g_view = h;
        else if (h.behaviour == 5)
            derived = "Trader";
        else if (h.behaviour == 8)
            derived = "Equipment";
        else if (h.behaviour == 7)
            derived = "ShipDealer";
    }
    std::sort(g_ring.begin(), g_ring.end(), [](const Ring& a, const Ring& b) { return a.number < b.number; });
    // the current room: the one the room's own action hotspots name; else the launch area (Cityscape / Planetscape /
    // Deck: the room with the ship) when a launch button is here; else the last room we went to
    auto find = [&](const std::string& label) { return RingIndex(label); };
    int area = -1;
    for (const char* name : {"Cityscape", "Planetscape", "Deck"})
        if (area < 0)
            area = find(name);
    const int last = g_lastGoto.empty() ? -1 : find(g_lastGoto);
    const int own = derived.empty() ? -1 : find(derived);
    g_current = roomring::Current(own, g_launch.ctl != 0, area, last, static_cast<int>(g_ring.size()));
    // arrived in a room that names itself: the name must not outlive the trip (the next base has rooms of that name too).
    // A room with nothing to name it (the Bars of Ku07_02 and Bw01_01: no news, no jobs) keeps it: it is all that says so
    if (g_busy.empty() && last >= 0 && g_current == last && (own >= 0 || g_launch.ctl))
        g_lastGoto.clear();
}

static int RingIndex(const std::string& label)
{
    for (size_t i = 0; i < g_ring.size(); ++i)
        if (_stricmp(g_ring[i].label.c_str(), label.c_str()) == 0)
            return static_cast<int>(i);
    return -1;
}

static void StepRoom(int dir)
{
    if (g_ring.size() < 2)
        return;
    // from the room we are going to when a step is queued or a transition runs (a second press during the entry
    // transition stepped from the room left behind), else from the room we are in
    int from = -1;
    if (!g_pendingRoom.empty())
        from = RingIndex(g_pendingRoom);
    if (from < 0 && !g_busy.empty() && !g_lastGoto.empty())
        from = RingIndex(g_lastGoto);
    if (from < 0)
        from = g_current;
    if (from < 0)
        return;
    const Ring& to = g_ring[(from + dir + static_cast<int>(g_ring.size())) % g_ring.size()];
    // the bumpers pick, the pause goes (the maintainer, 7 Nov 2026: spam to highlight, open when the presses stop): the step is queued, its underline shown at
    // once (winplates::PickRoom), and sent once no step came for nntabs::kSettleSeconds and the NavBar is ready (it swallows clicks while busy)
    if (g_busy.empty() && g_current >= 0 && _stricmp(g_ring[g_current].label.c_str(), to.label.c_str()) == 0)
    {
        g_pendingRoom.clear(), winplates::PickRoom(""); // (stepped back to the room it is in: nothing to open)
        return;
    }
    g_pendingRoom = to.label;
    g_pendingFor = 0, g_pendingSettle = nntabs::kSettleSeconds;
    winplates::PickRoom(to.label);
    events::Push("pad room: %s picked%s%s", to.label.c_str(), g_busy.empty() ? "" : " (busy: ", g_busy.empty() ? "" : (g_busy + ")").c_str());
}

// The host's live room characters (the ctor / dtor detours; HostApi v5) - the cheap read, no hover.
static std::vector<void*> HostChars()
{
    std::vector<void*> out;
    if (!g_host || !g_host->GetRoomCharacters)
        return out;
    void* objs[128];
    const int n = g_host->GetRoomCharacters(objs, 128);
    out.assign(objs, objs + std::max(0, std::min(n, 128)));
    return out;
}

// A character's place on screen: its pick box's centre x (pixels); -1 unknown; -2 the whole box off the screen.
static float ScreenX(void* obj)
{
    float x, y, w, h;
    if (!baseinfo::CharacterScreenRect(obj, x, y, w, h))
        return -1;
    const float W = static_cast<float>(fl::ScreenWidth());
    if (W > 0 && (x + w < 0 || x > W))
        return -2;
    return x + w * 0.5f;
}

static void* FocusObj()
{
    return g_charFocus >= 0 && g_charFocus < static_cast<int>(g_chars.size()) ? g_chars[g_charFocus].obj : nullptr;
}

// Screen order, left to right (unknown places last, by offer); the focus stays on its character.
static void SortChars()
{
    void* focusObj = FocusObj();
    std::stable_sort(g_chars.begin(), g_chars.end(),
                     [](const Char& a, const Char& b)
                     {
                         const bool ka = a.sx >= 0, kb = b.sx >= 0;
                         if (ka != kb)
                             return ka;
                         return ka ? a.sx < b.sx : a.rank < b.rank;
                     });
    g_charFocus = -1;
    for (size_t i = 0; i < g_chars.size(); ++i)
        if (g_chars[i].obj == focusObj)
            g_charFocus = static_cast<int>(i);
}

// Reads the cast with its offers (room::List hover-enters and leaves each: our hover is redone by HoverFocus) - on a new
// room / cast and after a conversation (an offer can change: a job taken). The focus stays on its character; on a new
// cast it starts on the player's own character (Trent: the maintainer, 25 Oct 2026 - he stays in the walk and is the default
// focus), else on the story character (the star) if there is one, else on the leftmost.
static void RefreshChars()
{
    const std::vector<room::Character> list = room::List();
    void* focusObj = FocusObj();
    g_chars.clear();
    for (const room::Character& c : list)
    {
        const float sx = ScreenX(c.obj);
        if (sx == -2)
            continue; // off the screen: the player cannot see (or point at) it either
        g_chars.push_back({c.obj, c.offer, RankOf(c.offer), sx, baseinfo::CharacterIsPlayer(c.obj)});
    }
    g_charFocus = -1; // (SortChars keeps a focus only when it is set)
    SortChars();
    for (size_t i = 0; i < g_chars.size(); ++i)
        if (g_chars[i].obj == focusObj)
            g_charFocus = static_cast<int>(i);
    for (size_t i = 0; i < g_chars.size() && g_charFocus < 0; ++i)
        if (g_chars[i].player)
            g_charFocus = static_cast<int>(i);
    if (g_charFocus < 0)
        for (size_t i = 0; i < g_chars.size(); ++i)
            if (g_chars[i].rank == 0)
            {
                g_charFocus = static_cast<int>(i);
                break;
            }
    if (g_charFocus < 0 && !g_chars.empty())
        g_charFocus = 0;
    g_hovered = nullptr; // List() left every character unhovered
    std::string order;
    for (const Char& c : g_chars)
        order += (order.empty() ? "" : ",") + std::to_string(static_cast<int>(c.sx)) + ":" +
                 c.offer.substr(c.offer.find('_') + 1) + (c.player ? "(player)" : "");
    Log("pad room: %d characters in screen order [%s], focus %d", static_cast<int>(g_chars.size()), order.c_str(), g_charFocus);
}

// The camera moved (a room's camera track, another view): re-sort when two neighbours have clearly swapped places
// (more than 3 % of the screen height: idle animations never flip the order back and forth).
static void ResortIfMoved()
{
    const float tol = static_cast<float>(fl::ScreenHeight()) * 0.03f;
    bool swapped = false;
    for (Char& c : g_chars)
        c.sx = ScreenX(c.obj);
    for (size_t i = 0; i + 1 < g_chars.size(); ++i)
        if (g_chars[i].sx >= 0 && g_chars[i + 1].sx >= 0 && g_chars[i].sx > g_chars[i + 1].sx + tol)
            swapped = true;
    if (swapped)
    {
        SortChars();
        Log("pad room: characters re-sorted (camera), focus %d", g_charFocus);
    }
}

static bool Talking()
{
    if (g_busy == "scene")
        return true;
    for (void* o : g_charObjs) // (the whole cast: the partner may stand off the screen)
        if (baseinfo::CharacterTalking(o))
            return true;
    return false;
}

static void HoverFocus()
{
    void* want = g_charFocus >= 0 && g_charFocus < static_cast<int>(g_chars.size()) && !g_cursorShown
                     ? g_chars[g_charFocus].obj
                     : nullptr;
    // (a hover the game still holds is left alone: entering it again restarted the game's name card, which then fought HUD 2's - Shockwave, 7 Nov 2026)
    if (want == g_hovered && (g_rehover > 0 || (want && baseinfo::CharacterHovered(want))))
        return;
    if (g_hovered && g_hovered != want)
        room::Unhover(g_hovered);
    g_hovered = want;
    if (want)
        room::Hover(want);
    g_rehover = 0.5f; // the game's own picking may clear it: re-assert twice a second
}

// The pad's focus and the game's own picking agree: the game hovers whatever the cursor stands on every frame, so a hidden cursor resting on a hotspot or
// another character (the stick's cursor, the mouse, a window) took the highlight from the D-pad's character (the maintainer, 7 Nov 2026: "always be able to snap
// to the room's participants"). While the pad leads, the hidden cursor stands on the focused character's pick box; the stick's cursor or the mouse take it back.
static bool g_parked = false, g_roomFrame = false, g_wasRoomFrame = false;
static float g_parkX = -1, g_parkY = -1;
static void* g_parkObj = nullptr;
static void Unpark()
{
    if (g_parked)
        dimouse::ReleaseTarget(), g_parked = false;
    g_parkObj = nullptr;
}
// (the cursor stays put while it is still inside the focused character's box: following the idle animation's box moved it every frame)
static void ParkOnFocus()
{
    void* o = FocusObj();
    float x, y, w, h;
    if (!device::Pad() || g_cursorShown || !o || !baseinfo::CharacterScreenRect(o, x, y, w, h))
        return Unpark();
    const bool inside = g_parkX >= x + w * 0.2f && g_parkX <= x + w * 0.8f && g_parkY >= y + h * 0.2f && g_parkY <= y + h * 0.7f;
    if (g_parked && o == g_parkObj && inside)
        return;
    g_parkX = x + w * 0.5f, g_parkY = y + h * 0.45f, g_parkObj = o;
    dimouse::MoveTo(g_parkX, g_parkY);
    g_parked = true;
}

// The cast on screen changed (a camera track brought one in, took one out): read again - the list once kept everyone off the screen at the room's start out
static void RefreshIfShown()
{
    size_t shown = 0;
    bool missing = false;
    for (void* o : g_charObjs)
        if (ScreenX(o) != -2)
        {
            ++shown;
            bool in = false;
            for (const Char& c : g_chars)
                in |= c.obj == o;
            missing |= !in;
        }
    if (missing || shown != g_chars.size())
        RefreshChars();
}

static void LeaveChars()
{
    if (g_hovered)
        room::Unhover(g_hovered);
    g_hovered = nullptr;
    Unpark();
}

// ---------------------------------------------------------------- the frame
// The screen's prompts (UI_SPEC.json `prompts`, confirm first, at most five) into the shared prompt bar (promptbar.*,
// D-MENUS's component: a window keeps its prompts; only a room's can fade under CONTEXTUAL).
// The mount box of the equipment dealer's row `rowName`, when it is one of the player's rows and has one (cargo has none).
static u32 MountToggle(const char* rowName)
{
    if (g_screen != Screen::Equipment || g_side != 2 || !IsRow(rowName))
        return 0;
    char tname[24];
    sprintf_s(tname, "EquipToggle%d", TrailingNumber(rowName));
    return Vis(tname);
}

// The ship dealer's final stage: NN_Dealer in its ship mode (docs\game\windows.md "The ship dealer's final stage"). BackToShipDealer stands there; BUY SHIP (ContinueButton) goes
// while the player cannot pay, and is alone when the player has no ship to go back from.
static bool ShipFinal()
{
    return (g_screen == Screen::Commodity || g_screen == Screen::Equipment) && (Vis("BackToShipDealer") || Vis("ContinueButton"));
}
static bool IsBuyShip(const char* n) { return Starts(n, "Continue"); } // (the button, or its caption over it)

// A dealer's focus on its transfer panel (the buy / sell button, the quantity slider) with a row to go back to: B = BACK
static bool PanelFocus(const char* focusName)
{
    return (g_screen == Screen::Commodity || g_screen == Screen::Equipment) && g_lastRow && Vis("BuySellTradeButton") &&
           (Starts(focusName, "BuySell") || Starts(focusName, "QuantitySlider"));
}

// ---------------------------------------------------------------- the hand-off to a HUD 2 page
// While HUD 2 draws a page over the window (modules\hud\src\nnpage.*, basepage.*: LOG, INVENTORY, STATUS, INFO, the dealers,
// the ship dealer, the job board, the news), the presses, the prompts and the stick are the page's (views::HudPagePad,
// HudPagePrompts); the pad keeps only what the page leaves it, PageBinds below: the stick's walk through the game's text bar
// under the page, the triggers on a dealer's quantity, and B on the window's close when the page did not take it (UpdatePage).
// What each window's page leaves is one table, by the pad's own screen, not asked of the page: the page knows its stand every
// frame, the pad its screen at 10 Hz, and as one window gives way to the next the two disagree for a few frames (audit 97_,
// F5). When the pages move onto the page runtime (audit 70b F3, F4), they declare these in their descriptions and the
// table goes.

// A page stands this frame (the one place the pad asks HUD 2).
bool PageOn() { return views::HudPageOn(); }
bool PageHasLane()
{
    views::PagePrompt none[1];
    return views::HudPagePrompts(none, 1) < 0;
}
// ... and the pad gives it the frame: not while the jettison panel stands over INVENTORY (the pad works the panel: UpdateWindow).
static bool PageStands() { return PageOn() && !(g_screen == Screen::NnInventory && JettisonOpen()); }

// What the standing page leaves the pad, by the window under it (today's values).
struct PageBinds
{
    bool stickScrolls;    // the right stick scrolls the game's text bar under the page (not the job board's or the news' page: it
                          // steps its list or scrolls its text by the stick itself, by side: issue 45)
    const char* triggers; // the slider the triggers set (a dealer's quantity), null none
    // the page has no rows (the bar's offer dialog: its buttons and text are the game's): the D-pad, the cursor and the room's
    // characters stay as on the dialog without a page (the game's own focus walk, the cursor as it was, the characters let go)
    bool gameNav;
    bool decision; // the prompt bar marks a decision (the offer while ACCEPT stands: offer_model.h Decision)
};
static PageBinds PageBindsNow()
{
    PageBinds b = {};
    b.stickScrolls = g_screen != Screen::Jobs && g_screen != Screen::News && g_screen != Screen::Room && g_screen != Screen::None; // (Room, None: a page with no window of the game's under it - None: in flight, FlightPage)
    b.triggers = g_screen == Screen::Commodity || g_screen == Screen::Equipment ? "QuantitySlider" : nullptr;
    b.gameNav = g_screen == Screen::Offer;
    b.decision = g_screen == Screen::Offer && offerscreen::Decision(Vis(offerscreen::kAcceptButton) != 0);
    return b;
}
// The D-pad's walk through the game's text bar under a page: a step a press, and on while held, 0.3 s, then a step each
// 0.07 s (about 14 a second; modules\hud\src\pages\pageinput.h kTextBarRepeat holds the same numbers for the pages); a
// step is 0.11 of the screen's height.
constexpr float kTextBarDelay = 0.3f, kTextBarStep = 0.07f, kTextBarScroll = 0.11f;

static void Prompts(const Gamepad& pad)
{
    using promptbar::Prompt;
    Prompt p[8];
    int n = 0;
    auto add = [&](Id b, const wchar_t* label, bool hold = false, Id b2 = Id::COUNT, float progress = 0)
    {
        if (n < 8)
            p[n++] = {b, label, hold, b2, progress};
    };
    bool decision = false;
    const float aProgress = dealerrules::Progress(g_aHeld, g_aFired);
    if (PageStands() && g_screen == Screen::Room) // (a dealer's page with no window under it draws its own lane)
        return;
    if (PageStands()) // (the page says what a press does now)
    {
        views::PagePrompt page[8];
        const int m = views::HudPagePrompts(page, 7); // (7: B CLOSE keeps the eighth place when the page has none)
        if (m < 0) // (the page draws its own lane: hud2_entry.cpp PagePrompts)
            return;
        bool back = false;
        for (int i = 0; i < m; ++i)
            back |= page[i].id == Id::B;
        for (int i = 0; i < m; ++i)
            add(static_cast<Id>(page[i].id), page[i].word, page[i].hold, page[i].id2 < 0 ? Id::COUNT : static_cast<Id>(page[i].id2), page[i].progress);
        if (!back)
            add(Id::B, L"CLOSE");
        promptbar::Set(ScreenName(g_screen), p, n, PageBindsNow().decision);
        return;
    }
    switch (g_screen)
    {
    case Screen::Room:
        if (g_conversation)
            break; // a conversation: no room prompts (they come back when it ends)
        if (!g_chars.empty())
        {
            add(Id::DL, L"NAVIGATE", false, Id::DR); // (the D-pad's word on every docked page, OW 2232)
            // (the player's own character, Trent: the game's click on him starts nothing - no conversation, no line;
            // verified 25 Oct 2026, critique 4 - so no A pill while he holds the focus)
            const bool onPlayer = !g_cursorShown && g_charFocus >= 0 && g_charFocus < static_cast<int>(g_chars.size()) &&
                                  g_chars[g_charFocus].player;
            if (!onPlayer)
                add(Id::A, g_cursorShown ? L"SELECT" : L"TALK");
            // Y as the press below acts: the room's launch hotspot first (Trent on the launch pad is a character, so
            // the launch area has a strip too - Y LAUNCH was missing there), else the job board
            if (YSpot().ctl)
                add(Id::Y, YWord());
            if (XSpot().ctl)
                add(Id::X, XWord());
            add(Id::LB, L"CHANGE ROOM", false, Id::RB); // (his words, 18 Dec 2026: "Room" to "Change room", everywhere)
        }
        else
        {
            add(Id::LB, L"CHANGE ROOM", false, Id::RB);
            if (YSpot().ctl)
                add(Id::Y, YWord());
            if (XSpot().ctl)
                add(Id::X, XWord());
            add(Id::A, L"SELECT");
            if (CursorAllowed())
                add(Id::LS, L"CURSOR");
        }
        add(Id::VIEW, L"MAP"); // (View opens the map from the room: DockedView; the maintainer, OW 2456)
        break;
    case Screen::Offer:
    {
        // ACCEPT shown: A accepts, B declines; a rumour / an info's answer: nothing to decide - A and B both close it (every menu
        // shows A and B: docs\design\hud2_skin.md 5 rule 7). The rule: core\game\screens\offer_model.h
        const bool accept = Vis(offerscreen::kAcceptButton) != 0;
        add(Id::A, offerscreen::PressA(accept).word);
        add(Id::B, offerscreen::PressB(accept).word);
        decision = offerscreen::Decision(accept);
        break;
    }
    case Screen::Jobs:
        add(Id::DU, L"NAVIGATE", false, Id::DD); // (the D-pad's one word on every docked window, the maintainer 18 Dec 2026)
        add(Id::A, L"ACCEPT", true, Id::COUNT, aProgress);
        add(Id::RS, L"SCROLL");
        add(Id::B, L"CLOSE");
        break;
    case Screen::News:
        add(Id::DU, L"NAVIGATE", false, Id::DD);
        add(Id::A, L"SELECT"); // (the generic A: the game's click on the focused control)
        add(Id::RS, L"SCROLL");
        add(Id::B, L"CLOSE");
        break;
    case Screen::Commodity:
    case Screen::Equipment:
    {
        const bool eq = g_screen == Screen::Equipment;
        const bool buy = Vis("BuySellTradeButton") != 0;
        const bool qty = Vis("QuantitySlider") != 0;
        const wchar_t* const mountWord = MountToggle(ui::ControlName(Focused())) ? marketscreen::MountWord() : nullptr;
        const bool mount = mountWord != nullptr;
        const bool shipFinal = ShipFinal();
        const bool buyShip = shipFinal && Vis("ContinueButton");
        const bool onBuyShip = buyShip && IsBuyShip(ui::ControlName(Focused()));
        // The bar takes five (the D-pad's NAVIGATE, the obvious one, is left out), so the middle follows the selected item:
        // QUANTITY and MAX with a slider (GitHub issue 17: the equipment dealer never named the triggers), MOUNT on an
        // item of the player's with a box, FILTER when nothing needs its place.
        // (the list side: short, so HUD 2's pills fit the column right of the description at 16:9 - promptbar rule 4; off the final stage's BUY SHIP it says the way back)
        add(Id::DL, buyShip && !onBuyShip ? L"SIDE / BUY SHIP" : L"SWITCH LIST", false, Id::DR); // (the D-pad: left = your list, right = the dealer's; LB / RB too)
        if (qty)
            add(Id::LT, L"QUANTITY", false, Id::RT);
        else if (eq)
            add(Id::X, L"FILTER");
        // (on a row the hold; on the game's BUY or SELL itself a tap, and the lane says which: R16, UI_HUD2_SKIN.md 6.9. BUY SHIP is hold only: the focus opens there)
        const bool onButton = Starts(ui::ControlName(Focused()), "BuySell");
        const char* focusName = ui::ControlName(Focused());
        if (onBuyShip)
            add(Id::A, L"BUY SHIP", true, Id::COUNT, aProgress);
        else if (focusName[0] && !OnTrade(focusName)) // (a filter: A is its tap, and a hold does nothing here)
            add(Id::A, L"SELECT");
        else
        {
            add(Id::A, shipFinal ? L"TRANSFER" : g_side == 2 ? L"SELL" : L"BUY", !onButton, Id::COUNT, onButton ? 0 : aProgress);
            if (n > 0)
                p[n - 1].enabled = buy; // (greyed, not gone: the panel's button leaves for a few frames on a purchase)
        }
        if (mount)
            add(Id::L3, mountWord);
        else if (qty)
            add(Id::Y, L"MAX");
        if (n < 4) // (it takes the fifth place only: the rest name the choices)
            add(Id::RS, L"SCROLL");
        add(Id::B, PanelFocus(ui::ControlName(Focused())) ? L"BACK" : L"CLOSE");
        decision = buy || buyShip;
        break;
    }
    case Screen::ShipDealer:
        add(Id::DU, L"NAVIGATE", false, Id::DD);
        add(Id::RS, L"STATS");
        add(Id::A, L"BUY", true, Id::COUNT, aProgress);
        decision = p[n - 1].enabled = shiptradescreen::CanBuyNow(); // (else greyed: the window's middle says why)
        add(Id::B, L"CLOSE");
        break;
    case Screen::NnLog:
        if (views::HudNNStrip()) // (the bumpers are the strip's)
            add(Id::DL, L"SWITCH TAB", false, Id::DR);
        else
            add(Id::LB, L"SWITCH TAB", false, Id::RB);
        add(Id::A, L"SELECT");
        add(Id::RS, L"SCROLL");
        add(Id::B, L"CLOSE");
        break;
    case Screen::NnPlayer:
        add(Id::DU, L"NAVIGATE", false, Id::DD);
        add(Id::A, L"SELECT");
        add(Id::RS, L"SCROLL");
        add(Id::B, L"CLOSE");
        break;
    case Screen::NnHelp:
        add(Id::A, L"SELECT");
        add(Id::RS, L"SCROLL");
        add(Id::B, L"CLOSE");
        break;
    case Screen::NnInventory:
        if (JettisonOpen())
        {
            add(Id::LT, L"QUANTITY", false, Id::RT); // (his words: "Amount" to "Quantity", everywhere)
            add(Id::Y, L"ALL");
            add(Id::A, L"JETTISON");
            add(Id::B, L"CANCEL");
            break;
        }
        add(Id::DU, L"NAVIGATE", false, Id::DD);
        if (Vis("JettisonButton"))
            add(Id::Y, L"JETTISON");
        if (Vis("Filter_Weapons"))
            add(Id::X, L"FILTER");
        add(Id::A, L"USE / MOUNT");
        add(Id::RS, L"INFO");
        add(Id::B, L"CLOSE");
        break;
    case Screen::Repair:
    {
        // A = the game's click on the focused control (the generic focus): its label follows the focus
        const char* f = ui::ControlName(Focused());
        const bool ok = Vis("RepairOkButton") != 0;
        add(Id::A, strcmp(f, "RepairOkButton") == 0       ? L"REPAIR"
                   : strcmp(f, "RepairCancelButton") == 0 ? L"CANCEL"
                                                          : L"SELECT"); // (a check box too: the standard word, OW 18 Dec 2026)
        if (ok)
            add(Id::Y, L"REPAIR");
        add(Id::X, L"SELECT ALL");
        add(Id::DU, L"NAVIGATE", false, Id::DD);
        add(Id::B, L"CANCEL");
        decision = ok;
        break;
    }
    default: break;
    }
    (void)pad;
    if (n)
    {
        if (g_screen == Screen::Room)
            promptbar::SetAmbient(ScreenName(g_screen), p, n, decision);
        else
            promptbar::Set(ScreenName(g_screen), p, n, decision);
    }
}

// The close button of the open window (B): verified names; empty = none (B falls through to the game's Escape).
static const char* CloseName()
{
    switch (g_screen)
    {
    case Screen::Jobs: return "MissionVendorCloseButton";
    case Screen::News: return "NewsCloseButton";
    case Screen::Commodity:
    case Screen::Equipment:
        if (ShipFinal() && Vis("BackToShipDealer") && PageOn()) // (the page's B steps back to the offers; a second B there closes)
            return "BackToShipDealer";
        return "Inventory_Close";
    case Screen::NnInventory: return "Inventory_Close";
    case Screen::BestPrices: return "CommodityByBaseCloseButton";
    case Screen::ShipDealer: return "ShipTraderCancelButton";
    case Screen::NnLog: return "StoryStarCloseButton";
    case Screen::NnPlayer:
    case Screen::NnHelp: return "PlayerInfoCloseButton";
    case Screen::Repair: return "RepairCancelButton";
    default: return "";
    }
}

static void ReadQuantity()
{
    g_qtyPos = g_qtyMax = -1;
    const u32 slider = Vis("QuantitySlider");
    if (!slider)
        return;
    float lo = 0, hi = 0;
    const float pos = uiclick::Scroll(slider, 0, false, &lo, &hi);
    if (pos < 0)
        return;
    g_qtyPos = static_cast<int>(pos + 0.5f);
    g_qtyMax = static_cast<int>(hi - 1 + 0.5f); // the range's top = n + 1 page (1); its top position = what fits
}

static void Quantity(int delta, const char* why, const char* name = "QuantitySlider")
{
    const u32 slider = Vis(name);
    if (!slider)
        return;
    const float pos = uiclick::Scroll(slider, static_cast<float>(delta), false, nullptr, nullptr);
    if (why)
        events::Push("pad %s: %s quantity -> %.0f", name, why, pos);
}

// The triggers on a quantity slider: one step per press, repeating while held (faster after 1.5 s)
static void TriggerQuantity(const Gamepad& pad, const char* name)
{
    const u32 trig[2] = {PAD_LT, PAD_RT};
    for (int i = 0; i < 2; ++i)
    {
        if (!pad.Down(trig[i]))
        {
            g_trigHeld[i] = 0;
            continue;
        }
        const bool first = g_trigHeld[i] == 0;
        g_trigHeld[i] += g_dt;
        g_trigRepeat[i] -= g_dt;
        if (first || g_trigRepeat[i] <= 0)
        {
            Quantity(i == 0 ? -1 : 1, first ? (i == 0 ? "LT" : "RT") : nullptr, name);
            g_trigRepeat[i] = first ? 0.4f : (g_trigHeld[i] > 1.5f ? 0.04f : 0.1f);
        }
    }
}

// The NeuroNet inventory's jettison (in space; Shockwave via the maintainer, 7 Nov 2026: "no way to jettison cargo ... with a controller, nor ... the triggers to set
// a quantity"): the game's own JettisonButton (the bin by the credits, shown while the selected item can go) opens its "Jettison How Many?" panel:
// JettisonQuantitySlider (a scroll bar, as the dealers' QuantitySlider), JettisonAcceptButton / JettisonCancelButton
static bool JettisonOpen() { return g_screen == Screen::NnInventory && Vis("JettisonAcceptButton") != 0; }

// The visible control of that name on a side of a dealer: both windows use the same names, so a name alone finds whichever comes first.
static u32 OnSide(const char* name, int side)
{
    u32 ctls[2] = {};
    int sides[2] = {};
    int count = 0;
    for (int n = 1; n <= 2; ++n)
    {
        char tagged[48];
        sprintf_s(tagged, "%s#%d", name, n);
        if (const u32 ctl = Vis(tagged))
            ctls[count] = ctl, sides[count++] = SideOf(ctl, true);
    }
    const int at = dealerrules::OnSide(sides, count, side);
    return at < 0 ? 0 : ctls[at];
}

// The row a side's list opens on, 0 when that list has no rows.
static u32 EntryRow(int side) { return marketscreen::EntryCtl(side == 2 ? marketscreen::kYours : marketscreen::kTheirs); }

// A dealer's list bar for the control under the focus, by the same side the rows use; 0 while that list fits (each window has its own Inventory_Scroll, hidden then).
static u32 ListBar(u32 focus)
{
    const char* name = ui::ControlName(focus);
    const bool onList = IsRow(name) || Starts(name, "Inventory_Scroll");
    return OnSide("Inventory_Scroll", dealerrules::ListSide(onList ? SideOf(focus, true) : 0, g_side));
}

// The side keys: the two lists, and at the ship dealer's final stage BUY SHIP while the game shows it.
static void SwitchSide(int dir)
{
    using dealerrules::Stop;
    const u32 buyShip = ShipFinal() ? Vis("ContinueButton") : 0;
    const Stop from = buyShip && IsBuyShip(ui::ControlName(Focused())) ? Stop::BuyShip : g_side == 2 ? Stop::Yours : Stop::Dealers;
    const bool onRow = IsRow(ui::ControlName(Focused()));
    const u32 yours = EntryRow(2), dealers = EntryRow(1);
    const Stop to = dealerrules::NextStop(from, dir, yours != 0, dealers != 0, buyShip != 0);
    if (to != from && Snap(to == Stop::BuyShip ? buyShip : to == Stop::Yours ? yours : dealers))
    {
        if (to != Stop::BuyShip)
            g_side = to == Stop::Yours ? 2 : 1;
        events::Push("pad dealer: side -> %s", to == Stop::BuyShip ? "buy ship" : to == Stop::Dealers ? "dealer" : "yours");
        return;
    }
    // no other stop, and the focus off the rows (on a filter): the side keys still bring it back to this side's list
    if (to == from && from != Stop::BuyShip && !onRow && Snap(from == Stop::Yours ? yours : dealers))
    {
        events::Push("pad dealer: side -> %s", from == Stop::Dealers ? "dealer" : "yours");
        return;
    }
    // what stopped the move, as it was (was "no rows on the your side": it named a side that was never looked at - a key toward no
    // list, the sides not wrapping, read as an empty list, 13 Nov 2026)
    auto name = [](Stop s) { return s == Stop::BuyShip ? "buy ship" : s == Stop::Dealers ? "dealer" : "yours"; };
    if (to != from)
        events::Push("pad dealer: side key %s from %s: the %s stop did not take the focus", dir < 0 ? "left" : "right", name(from), name(to));
    else
        events::Push("pad dealer: side key %s from %s: no stop that way (rows: yours %d, dealer %d)", dir < 0 ? "left" : "right", name(from),
                     yours != 0 ? 1 : 0, dealers != 0 ? 1 : 0);
}

// Where the focus opens at the final stage: on BUY SHIP, whose hold needs a fresh press; while the player cannot pay on the rows that can pay for it.
static u32 ShipFinalEntry()
{
    if (const u32 buyShip = Vis("ContinueButton"))
        return buyShip;
    if (const u32 yours = EntryRow(2))
        return yours;
    if (const u32 dealers = EntryRow(1))
        return dealers;
    return Vis("Filter_Weapons");
}

// The equipment dealer's mount boxes stand above their rows' centres, so the D-pad's Up from a row lands on one, and A on it unmounts: on the pad LS click is the mount
// (the row's own), so the focus passes over them. They stay on screen and the mouse's. A dealer's D-pad also passes over the room's bar and the NeuroNet's box behind the
// window: A does nothing there (IsWindowControl), and at 16:9 Up from the dealer's rows stopped on the bar, short of the way back to the ship dealer.
// The screen's own entry focus stands or is coming: the new window's auto-focus (the control nearest the centre) leaves it alone. It took the list's bar off the row at the
// final stage with too few credits, where no affirmative button stands: the probe's list can lag the row the cursor just reached.
constexpr float kEntryHoldSec = 0.6f;
static float g_entryHold = 0;
bool EntryFocus() { return g_enterSnap > 0 || g_entryHold > 0; }

bool SkipsFocus(const char* name)
{
    // HUD 2's click boxes (FLvibedHud2Hot*: the room strip's words, the pages' chips) are the mouse's: while a window or a page owns the pad the D-pad walk
    // stays out of them. Under the skin over the game's windows (base_pages 0) Up from the ship dealer's final stage went to the strip's TRADER, with no focus
    // mark and A there leaving the room, and BackToShipDealer beside the X could not be reached (audit 109_ 2f).
    if (Starts(name, "FLvibedHud2Hot") && g_screen != Screen::None && g_screen != Screen::Room && g_screen != Screen::NavMap)
        return true;
    if (g_screen != Screen::Equipment && g_screen != Screen::Commodity)
        return false;
    if (Starts(name, "ButtonControl") || Starts(name, "RoomControl") || (Starts(name, "NN") && strstr(name, "Button")))
        return true;
    if (Starts(name, "ScrollV_")) // (the description's bar is the right stick's: at 1280x800 Down from the last row stopped on it, short of the filters)
        return true;
    return g_screen == Screen::Equipment && Starts(name, "EquipToggle");
}

// A control of the open window the pad may click by A (never a room button behind it: the focus can rest on the NavBar
// when a window opens without a root of its own - the dealers' lists hang under the NeuroNet's root). Not a mount box: the pad's cursor can still rest on one.
static bool IsWindowControl(const char* n)
{
    return IsRow(n) || Starts(n, "Filter_") || Starts(n, "Inventory_") || Starts(n, "BuySell") || Starts(n, "BackToShipDealer") ||
           Starts(n, "ShipTrader") || Starts(n, "MissionVendor") || Starts(n, "News") || Starts(n, "StoryStar") ||
           Starts(n, "PlayerInfo") || Starts(n, "MissionButton") || Starts(n, "LogButton") || Starts(n, "ShipView_");
}

// The repair window's focus ring, top to bottom: the damaged items' check boxes, the tick-all box, OK (only with
// something damaged), Cancel - the clickable ones as the control tree has them now (the generic D-pad navigation
// left the window for the room's NavBar: Up from the tick-all box went to ButtonControl1).
static std::vector<u32> RepairRing()
{
    std::vector<std::pair<int, u32>> order;
    for (const ui::Item& it : ui::Collect())
    {
        const char* n = it.name;
        int rank = -1;
        if (Starts(n, "RepairCheckBox") && !Starts(n, "RepairCheckBoxFrame"))
            rank = TrailingNumber(n);
        else if (strcmp(n, "RepairToggleChecks") == 0)
            rank = 100;
        else if (strcmp(n, "RepairOkButton") == 0)
            rank = 101;
        else if (strcmp(n, "RepairCancelButton") == 0)
            rank = 102;
        if (rank >= 0)
            order.push_back({rank, static_cast<u32>(it.ctl)});
    }
    std::sort(order.begin(), order.end());
    std::vector<u32> ring;
    for (const auto& o : order)
        ring.push_back(o.second);
    return ring;
}
static void StepRepair(int dir)
{
    const std::vector<u32> ring = RepairRing();
    if (ring.empty())
        return;
    const u32 cur = Focused();
    int i = -1;
    for (size_t k = 0; k < ring.size(); ++k)
        if (ring[k] == cur)
            i = static_cast<int>(k);
    const int n = static_cast<int>(ring.size());
    const int to = i < 0 ? (dir > 0 ? 0 : n - 1) : (i + dir + n) % n;
    if (Snap(ring[to]))
        events::Push("pad repair: focus %s", ui::ControlName(ring[to]));
}

// The filter the game shows: the list window's +0x32C, kFilters' order (0x47F240 stores it). -1 when it cannot be read. The game keeps it across
// openings and the mouse changes it, so a count of the pad's own would go stale.
static int GameFilter()
{
    const u32 w = Vis("NN_Inventory");
    if (!w || !exe::VtInventory.is(Mem<u32>(w)))
        return -1;
    const int f = Mem<int>(w + 0x32C);
    return f >= 0 && f < static_cast<int>(sizeof(kFilters) / sizeof(kFilters[0])) ? f : -1;
}

static void CycleFilter()
{
    if (const int now = GameFilter(); now >= 0)
        g_filter = now;
    constexpr int n = static_cast<int>(sizeof(kFilters) / sizeof(kFilters[0]));
    for (int i = 1; i <= n; ++i)
    {
        const int f = (g_filter + i) % n;
        if (Vis(kFilters[f]))
        {
            if (ClickName(kFilters[f], "filter"))
            {
                g_filter = f;
                g_lastHovered = 0; // the game cleared the selection: the row under the focus is chosen again, or its description stays empty
            }
            return;
        }
    }
}

static void UpdateRoom(const Gamepad& pad)
{
    g_roomFrame = true;
    // back in the room from a window the pad closed (the map shows its own cursor): the room's highlight comes back at once, not at the next D-pad press
    if (!g_wasRoomFrame && device::Pad() && !(pad.Cur().lx != 0 || pad.Cur().ly != 0))
        g_cursorShown = false;
    g_roomRefresh -= g_dt;
    if (g_roomRefresh <= 0)
    {
        RefreshRoom();
        g_roomRefresh = 0.25f;
    }
    g_charRefresh -= g_dt;
    g_rehover -= g_dt;
    if (g_charRefresh <= 0)
    {
        // the cast by the host's list (cheap); a new cast -> its offers and screen order, a camera move -> re-sorted,
        // a conversation's end -> the offers again (one may have changed)
        g_charRefresh = 0.25f;
        std::vector<void*> objs = HostChars();
        std::sort(objs.begin(), objs.end());
        const bool newCast = objs != g_charObjs;
        g_charObjs = objs;
        const bool was = g_conversation;
        g_conversation = Talking();
        if (was != g_conversation)
            Log("pad room: conversation %s", g_conversation ? "begins: the room layer stands down" : "ends");
        static bool stale = false; // a new cast seen during a conversation: read once it ends
        stale |= newCast;
        if (!g_conversation && (stale || was))
            RefreshChars(), stale = false;
        else if (!g_conversation)
            RefreshIfShown(), ResortIfMoved();
    }
    // a queued ring step once the NavBar is ready
    if (!g_pendingRoom.empty())
    {
        g_pendingFor += g_dt;
        g_pendingSettle -= g_dt;
        if (g_pendingSettle > 0)
        {
            // (the bumpers may still be stepping)
        }
        else if (g_busy.empty())
        {
            std::string what;
            if (room::Goto(g_pendingRoom, &what))
                g_lastGoto = g_pendingRoom, g_current = -1;
            events::Push("pad room: queued %s -> %s", g_pendingRoom.c_str(), what.c_str());
            g_pendingRoom.clear(), winplates::PickRoom("");
        }
        else if (g_pendingFor > 15)
            g_pendingRoom.clear(), winplates::PickRoom("");
    }
    const bool strip = !g_chars.empty();
    g_owned |= XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER;
    if (YSpot().ctl)
        g_owned |= XINPUT_GAMEPAD_Y;
    if (XSpot().ctl)
        g_owned |= XINPUT_GAMEPAD_X;
    if (strip && !g_conversation) // (in a conversation the game's own windows - the rumour's CLOSE - take the pad's focus)
    {
        g_owned |= XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT;
        if (!g_cursorShown)
            g_owned |= XINPUT_GAMEPAD_A;
    }
    if (pad.Pressed(XINPUT_GAMEPAD_LEFT_SHOULDER))
        StepRoom(-1);
    if (pad.Pressed(XINPUT_GAMEPAD_RIGHT_SHOULDER))
        StepRoom(+1);
    if (pad.Pressed(XINPUT_GAMEPAD_Y))
    {
        const room::Hotspot& h = YSpot();
        if (h.ctl)
        {
            if (!g_busy.empty())
                events::Push("pad room: %s refused (busy: %s)", YName(), g_busy.c_str());
            else
            {
                const bool ok = uiclick::Click(h.ctl);
                events::Push("pad room: %s %s (%s)", YName(), ok ? "clicked" : "no click", h.control.c_str());
            }
        }
    }
    if (pad.Pressed(XINPUT_GAMEPAD_X) && XSpot().ctl)
    {
        const room::Hotspot& h = XSpot();
        const char* what = g_news.ctl ? "news" : "repair";
        if (!g_busy.empty())
            events::Push("pad room: %s refused (busy: %s)", what, g_busy.c_str());
        else
            events::Push("pad room: %s %s (%s)", what, uiclick::Click(h.ctl) ? "clicked" : "no click", h.control.c_str());
    }
    if (strip && g_conversation)
        LeaveChars(); // (no talk, no focus walk mid-conversation: the buttons are left to the game's windows)
    else if (strip)
    {
        const bool left = pad.Pressed(XINPUT_GAMEPAD_DPAD_LEFT), right = pad.Pressed(XINPUT_GAMEPAD_DPAD_RIGHT);
        if (left || right)
        {
            RefreshIfShown();
            for (Char& c : g_chars)
                c.sx = ScreenX(c.obj);
            const int n = static_cast<int>(g_chars.size());
            // snap: when something else moved the cursor since the pad last led (the stick's cursor, the mouse, a window), or the focus is gone from the
            // screen, the nearest participant that way from where the cursor stands; else the next one in screen order
            const float mx = static_cast<float>(fl::MouseX()), my = static_cast<float>(fl::MouseY());
            void* f = FocusObj();
            const bool snap = g_cursorBefore || !g_parked || fabsf(mx - g_parkX) > 12 || fabsf(my - g_parkY) > 12 || !f || ScreenX(f) < 0;
            if (n > 0 && snap)
            {
                int best = -1;
                float bd = 1e30f;
                for (int i = 0; i < n; ++i)
                {
                    const float sx = g_chars[i].sx;
                    if (sx < 0 || (right ? sx <= mx : sx >= mx))
                        continue;
                    if (fabsf(sx - mx) < bd)
                        bd = fabsf(sx - mx), best = i;
                }
                if (best < 0) // none that way: the far end on the other side (the walk wraps)
                    for (int i = 0; i < n; ++i)
                        if (g_chars[i].sx >= 0 && (best < 0 || (right ? g_chars[i].sx < g_chars[best].sx : g_chars[i].sx > g_chars[best].sx)))
                            best = i;
                g_charFocus = best >= 0 ? best : 0;
            }
            else if (n > 0)
                g_charFocus = g_charFocus < 0 ? 0 : (g_charFocus + (right ? 1 : -1) + n) % n;
            if (n > 0)
                events::Push("pad room: character %d/%d %s%s", g_charFocus + 1, n, g_chars[g_charFocus].offer.c_str(), snap ? " (snapped)" : "");
            g_rehover = 0;
        }
        HoverFocus();
        ParkOnFocus();
        if (pad.Pressed(XINPUT_GAMEPAD_A) && !g_cursorShown && g_charFocus >= 0 && !g_chars[g_charFocus].player)
        {
            const Char& c = g_chars[g_charFocus];
            const bool ok = room::Talk(c.obj);
            events::Push("pad bar: talk %d %s -> %s", g_charFocus, c.offer.c_str(), ok ? "ok" : "failed");
        }
    }
    else
        LeaveChars();
}

// The right stick moves the screen's text, else its list. The wheel the stick sends elsewhere reaches nothing here: the game hands it to the control under the
// cursor and stops, and rows, rich text and scroll bars all ignore it (0x53F330, read in game on the dealer's list). So the bar itself moves, natively. A rich
// text has a bar (kRichBar) only while it overflows; a name in `lists` is a bar. The two dealers have one per list: the list under the focus (ListBar).
static u32 StickBar(bool listOnly = false, bool* byFocus = nullptr)
{
    constexpr u32 kRichBar = 0x3F0;
    static const struct
    {
        Screen screen;
        const char* texts[2];
        const char* lists[1];
    } kScreens[] = {{Screen::Commodity, {"InfoCard_Info", "InfoCard_Facts"}, {"Inventory_Scroll"}},
                    {Screen::Equipment, {"InfoCard_Info", "InfoCard_Facts"}, {"Inventory_Scroll"}},
                    {Screen::NnInventory, {"InfoCard_Info", nullptr}, {"Inventory_Scroll"}},
                    {Screen::ShipDealer, {"ShipInfoCard_Facts", "ShipInfoCard_Stats"}, {nullptr}},
                    {Screen::Jobs, {"MissionVendorMissionFullText", nullptr}, {"MissionVendorSummaryScroll"}},
                    {Screen::News, {"NewsStoryText", nullptr}, {nullptr}},
                    {Screen::NnLog, {"StoryStarHistoryText", nullptr}, {"ScrollV_1"}},
                    {Screen::NnHelp, {"PlayerInfoText", nullptr}, {"ScrollV_2"}},
                    {Screen::NnPlayer, {nullptr, nullptr}, {"PlayerInfoScroll"}},
                    {Screen::Offer, {"OfferDialogOfferText", nullptr}, {nullptr}}};
    for (const auto& s : kScreens)
    {
        if (s.screen != g_screen)
            continue;
        // the focus decides first (Shockwave via the maintainer, 7 Nov 2026: "the right-stick winds up scrolling all of them, instead of whatever the left-stick
        // cursor and/or D-Pad are focused on"): the list whose row the D-pad or the cursor is on, or the text it is on; the order below only with neither
        if (!listOnly)
            if (const u32 f = Focused())
            {
                u32 bar = 0;
                if (IsRow(ui::ControlName(f)))
                    bar = s.screen == Screen::Commodity || s.screen == Screen::Equipment ? ListBar(f) : s.lists[0] ? Vis(s.lists[0]) : 0;
                for (const char* name : s.texts)
                    if (!bar && name && Vis(name) == f)
                        bar = Mem<u32>(f + kRichBar);
                if (bar)
                {
                    if (byFocus)
                        *byFocus = true;
                    return bar;
                }
            }
        for (const char* name : s.texts)
            if (const u32 ctl = name && !listOnly ? Vis(name) : 0)
                if (const u32 bar = Mem<u32>(ctl + kRichBar))
                {
                    float lo = 0, hi = 0; // (a bar stays behind a text that fits again: a page that covers the range leaves nothing to move)
                    if (uiclick::Scroll(bar, 0, false, &lo, &hi) >= 0 && hi - Mem<float>(bar + 0x3CC) > lo)
                        return bar;
                }
        if (s.screen == Screen::Commodity || s.screen == Screen::Equipment)
            return ListBar(Focused());
        return s.lists[0] ? Vis(s.lists[0]) : 0;
    }
    return 0;
}

// (debug `bases`: where the stick's bar stands and how far it goes)
static std::string StickBarText()
{
    const u32 bar = StickBar();
    float lo = 0, hi = 0;
    const float pos = bar ? uiclick::Scroll(bar, 0, false, &lo, &hi) : -1;
    char b[96];
    sprintf_s(b, "%.1f(%.1f..%.1f,page=%.1f,%s)", pos, lo, hi, bar ? Mem<float>(bar + 0x3CC) : 0.0f, bar ? ui::ControlName(bar) : "-");
    return b;
}

// The focused list row's neighbour by name (ItemView03 -> ItemView04, the same digits, the same side of a dealer), focused: false at the list's first / last row
static bool StickStepRow(int dir)
{
    const u32 f = Focused();
    const std::string n = ui::ControlName(f);
    if (!f || !IsRow(n.c_str()))
        return false;
    size_t d = n.size();
    while (d > 0 && isdigit(static_cast<u8>(n[d - 1])))
        --d;
    if (d == n.size())
        return false;
    const int next = atoi(n.c_str() + d) + dir;
    if (next < 0)
        return false;
    char name[48];
    sprintf_s(name, "%s%0*d", n.substr(0, d).c_str(), static_cast<int>(n.size() - d), next);
    const int side = SideOf(f, true);
    const u32 to = side ? OnSide(name, side) : Vis(name);
    return to && Snap(to);
}

static void StickScroll(const PadState& s)
{
    constexpr float kRowsPerSec = 15.0f; // (10: "could be a little faster", Shockwave, issue 68)
    static float accum = 0;
    if (s.ry == 0)
    {
        accum = 0;
        return;
    }
    accum += s.ry * kRowsPerSec * g_dt;
    const int rows = static_cast<int>(accum);
    if (!rows)
        return;
    accum -= static_cast<float>(rows);
    bool byFocus = false;
    if (const u32 bar = StickBar(false, &byFocus))
    {
        // (a list's bar counts rows, a text's pixels: a step of about a line there)
        float lo = 0, hi = 0;
        const float before = uiclick::Scroll(bar, 0, false, &lo, &hi);
        // (a rich text's bar counts pixels: a step of a whole line, so the stick never leaves a line cut at the box's edge; 16 px did. Its pitch: 0.03625 H in these windows, 0.0325 H on an infocard)
    const float lineH = static_cast<float>(fl::ScreenHeight()) * (g_screen == Screen::NnLog || g_screen == Screen::NnHelp || g_screen == Screen::Jobs ? 0.03625f : 0.0325f);
    const float step = hi - lo > 100.0f ? lineH : 1.0f;
        // (the stick up: back towards the top; a text at its end, or one whose bar does not move, leaves the stick to the list)
        // (... but never past what the focus is on: that is the one the stick moves)
        const bool moved = uiclick::Scroll(bar, static_cast<float>(-rows) * step, false, nullptr, nullptr) != before;
        if (!moved && !byFocus)
            if (const u32 list = StickBar(true); list && list != bar)
                uiclick::Scroll(list, static_cast<float>(-rows), false, nullptr, nullptr);
        // the list at its end with a row in focus: the stick goes on through the items, one row at a time, as the D-pad does (the maintainer, 7 Nov 2026: "scrolling
        // through the ITEMS" - the view stopped at the end with the focus on its 2nd row, so the last items were never reached)
        if (!moved && byFocus)
            StickStepRow(rows > 0 ? -1 : +1);
    }
}

// A page HUD 2 draws (the hand-off above; docs\NEURONET_PLAN.md): the presses are the page's, the stick and the D-pad scroll the game's text in it, B closes what the page left open.
static void UpdatePage(const Gamepad& pad)
{
    // (the people's page stands over the room in UpdateRoom's place: whether someone talks, and what keeps the room's buttons busy, is read here
    // then, or the walk in's scene held for the whole visit and VIEW opened nothing - 20 Dec 2026)
    if (g_screen == Screen::Room && (g_charRefresh -= g_dt) <= 0)
    {
        g_charRefresh = 0.25f, g_busy = room::NavBusy();
        const bool was = g_conversation;
        g_conversation = Talking();
        if (was && !g_conversation)
            Log("pad room: conversation ends"), g_charObjs.clear(); // (UpdateRoom reads the cast and its offers anew)
    }
    const PageBinds binds = PageBindsNow();
    if (binds.stickScrolls)
        StickScroll(pad.Cur());
    u32 pressed = 0, held = 0;
    for (const u32 b : {XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y, XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_RIGHT})
    {
        pressed |= pad.Pressed(b) ? b : 0;
        held |= pad.Cur().buttons & b;
    }
    if (binds.gameNav)
        LeaveChars(); // (the dialog's buttons are the game's: the cursor and the D-pad's focus walk stay as without a page)
    g_lastHovered = Focused(); // (the jettison panel hands the frame back to UpdateWindow: a row "newly focused" there would be clicked, and a row's click closes the panel)
    for (const u32 b : {XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER, XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB}) // (RS's click: the dealer's compare tag)
    {
        pressed |= pad.Pressed(b) ? b : 0;
        held |= pad.Cur().buttons & b;
    }
    // View closes a page standing in a Neural Net window's place, docked as in flight, as it closes the window: the page's own B (none in a death's log,
    // which has no CLOSE); the press is the page's either way
    if (nnwin::pageWindow && nnwin::pageWindow())
    {
        pressed |= pad.Pressed(XINPUT_GAMEPAD_BACK) ? XINPUT_GAMEPAD_B : 0u;
        g_owned |= XINPUT_GAMEPAD_BACK;
    }
    if (pad.Cur().ry > 0.3f)
        held |= views::kPagePadRsUp;
    else if (pad.Cur().ry < -0.3f)
        held |= views::kPagePadRsDown;
    if (binds.triggers)
        TriggerQuantity(pad, binds.triggers);
    held |= (pad.Down(PAD_LT) ? views::kPagePadLt : 0u) | (pad.Down(PAD_RT) ? views::kPagePadRt : 0u);
    const u32 says = views::HudPagePad(pressed, held | (g_cursorShown ? views::kPagePadCursor : 0u), g_dt);
    const u32 took = says & ~(views::kPagePadCursor | views::kPagePadStick | views::kPagePadRoom);
    // the cursor on a page: where the page has things for it and the setting gives it one, as on the game's own windows; else hidden (a page that goes
    // by its rows alone, the left stick the page's own, pad_cursor 0, or 1 on a page that covers the room)
    const int setting = uiopt::Get().padCursor;
    g_pageCursor = (says & views::kPagePadCursor) && !(says & views::kPagePadStick) && (setting >= 2 || (setting == 1 && (says & views::kPagePadRoom)));
    views::pageCursor = g_pageCursor, g_pageStands = !binds.gameNav;
    if (g_pageStands && !g_pageCursor && device::Pad())
        g_cursorShown = false;
    g_wantHidden = ArrowRule();
    // the stick is the page's (its card, the game's bars above): the wheel it would also send reached the ship dealer's 3D view, which zoomed as the
    // description scrolled (Shockwave, issue 41); the page turns and zooms it itself (basepage ShipTurn / ShipZoom). (A flag of its own: the page's stick bits are PAD_LT / PAD_RT's)
    g_pageStick = !binds.gameNav; // (the offer's text: the stick's wheel stays as it was there)
    g_owned |= took | (binds.gameNav ? 0u : XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN);
    // the digital way through a text: a few lines a press, and on while held (kTextBarDelay / kTextBarStep: a held D-pad gave one step, LOG and INFO sluggish, issue 68)
    if (!binds.gameNav)
    {
        static float textHeld = 0;
        const u32 walk = XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN;
        u32 step = pressed & walk;
        if ((held & walk) && !(took & XINPUT_GAMEPAD_DPAD_UP))
        {
            textHeld += g_dt;
            if (textHeld > kTextBarDelay)
                step |= held & walk, textHeld -= kTextBarStep;
        }
        else
            textHeld = 0;
        if (!(took & XINPUT_GAMEPAD_DPAD_UP) && step)
            if (const u32 bar = StickBar())
                uiclick::Scroll(bar, static_cast<float>(fl::ScreenHeight()) * ((step & XINPUT_GAMEPAD_DPAD_UP) ? -kTextBarScroll : kTextBarScroll), false, nullptr, nullptr);
    }
    if (took & XINPUT_GAMEPAD_B)
        return;
    const char* close = CloseName();
    const bool haveClose = *close && Vis(close);
    if (haveClose)
        g_owned |= XINPUT_GAMEPAD_B;
    if (pad.Pressed(XINPUT_GAMEPAD_B) && haveClose)
    {
        if (room::NNWindowBusy())
            g_closeHeld = kCloseHoldSec;
        else
            ClickName(close, "close");
    }
    else if (g_closeHeld > 0)
    {
        g_closeHeld -= g_dt;
        if (!haveClose)
            g_closeHeld = 0;
        else if (!room::NNWindowBusy())
            g_closeHeld = 0, ClickName(close, "close (held)");
    }
}

static void UpdateWindow(const Gamepad& pad)
{
    if (PageStands())
    {
        UpdatePage(pad);
        return;
    }
    StickScroll(pad.Cur());
    LeaveChars();
    const u32 hovered = Focused();
    char hname[33];
    strcpy_s(hname, ui::ControlName(hovered));
    const bool dealer = g_screen == Screen::Commodity || g_screen == Screen::Equipment;
    // walking rows selects them (the game's own click on the row): the description / transfer panel follows the focus
    bool reselect = false;
    if (hovered != g_lastHovered)
    {
        g_lastHovered = hovered;
        reselect = !g_cursorShown && IsRow(hname) && g_enterSnap <= 0; // (the entry's row is on its way: what the pointer happens to lie on is no choice)
    }
    // The list windows whose scroll bar the generic navigation does not see (MissionVendorSummaryScroll is not in its
    // item set; the dealers' Inventory_Scroll is, and UpdateUiNav scrolls it itself): up / down on the list's edge row
    // scrolls the bar one row natively and the row is re-selected (it shows the next item now); when the bar does not
    // move, the press is left to the generic navigation.
    {
        const char* bar = g_screen == Screen::Jobs ? "MissionVendorSummaryScroll" : g_screen == Screen::NnPlayer ? "PlayerInfoScroll" : "";
        const int rows = g_screen == Screen::Jobs ? 5 : 6; // the visible rows (0-based names)
        if (*bar && IsRow(hname) && !g_cursorShown)
        {
            const int row = TrailingNumber(hname);
            const bool down = pad.Pressed(XINPUT_GAMEPAD_DPAD_DOWN), up = pad.Pressed(XINPUT_GAMEPAD_DPAD_UP);
            if ((down && row == rows - 1) || (up && row == 0))
            {
                if (const u32 b = Vis(bar))
                {
                    float lo, hi;
                    const float before = uiclick::Scroll(b, 0, false, &lo, &hi);
                    if (uiclick::Scroll(b, down ? 1.0f : -1.0f, false, nullptr, nullptr) != before)
                    {
                        g_owned |= down ? XINPUT_GAMEPAD_DPAD_DOWN : XINPUT_GAMEPAD_DPAD_UP;
                        reselect = true;
                        events::Push("pad %s: list scrolled %s", ScreenName(g_screen), down ? "down" : "up");
                    }
                }
            }
        }
    }
    if (dealer)
    {
        // the side = the list whose row the focus is on (the transfer panel and the slider belong to the dealer's
        // window: a focus there must not flip the side)
        const int side = IsRow(hname) ? SideOf(hovered, true) : 0;
        if (side)
            g_side = side;
        if (IsRow(hname))
            g_lastRow = hovered;
        if (const u32 bar = ListBar(hovered))
        {
            float lo, hi;
            const float pos = uiclick::Scroll(bar, 0, false, &lo, &hi);
            if (pos != g_lastScrollPos && g_lastScrollPos >= 0 && !g_cursorShown && IsRow(hname))
                reselect = true; // the list scrolled under the focused row: the row shows another item now
            g_lastScrollPos = pos;
        }
        if (g_tradeTries > 0 && (g_tradeWait -= g_dt) <= 0)
        {
            --g_tradeTries, g_tradeWait = 0.3f;
            // (a tap on the button: the button leaves with the panel, so the focus goes back to its row, which the next try selects)
            if (g_tradeBack && g_lastRow && !Vis("BuySellTradeButton"))
            {
                g_tradeBack = false;
                Snap(g_lastRow);
            }
            else if (!g_cursorShown && IsRow(hname) && !Vis("BuySellTradeButton"))
                reselect = true;
        }
        ReadQuantity();
    }
    else
        g_lastRow = 0;
    if (reselect && g_closeHeld <= 0 && uiclick::Click(hovered))
        events::Push("pad %s: selected %s", ScreenName(g_screen), hname);

    // B = back (controller.md 6.4: "B back"): in a dealer with the focus on the transfer panel (its buy / sell button, the quantity
    // slider: the selected row's panel, which has no close of its own), back to that row - the window stays; anywhere
    // else the window's close button, natively (the panel is up whenever a row is selected, so a B on a row closes)
    const char* close = CloseName();
    const bool haveClose = *close && Vis(close);
    const bool panelBack = hovered && PanelFocus(hname);
    const bool jettison = JettisonOpen(); // (B cancels the jettison panel, the window stays)
    if (haveClose || panelBack || jettison)
        g_owned |= XINPUT_GAMEPAD_B;
    if (g_screen == Screen::Offer)
        g_owned |= XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B;
    if (pad.Pressed(XINPUT_GAMEPAD_B))
    {
        if (jettison)
            ClickName("JettisonCancelButton", "jettison cancel");
        else if (panelBack && Snap(g_lastRow))
            events::Push("pad %s: back from the transfer panel to %s", ScreenName(g_screen), ui::ControlName(g_lastRow));
        else if (g_screen == Screen::Offer)
            ClickName(offerscreen::PressB(Vis(offerscreen::kAcceptButton) != 0).button, "offer");
        else if (haveClose && room::NNWindowBusy())
        {
            // the window is still sliding in (or out): the game's close would do nothing now - B is held and clicked the
            // first frame the slide is over (dealer close bug: a B in the first ~0.5 s was lost)
            if (g_closeHeld <= 0)
                events::Push("pad close: held (the window slides)");
            g_closeHeld = kCloseHoldSec;
        }
        else if (haveClose)
            ClickName(close, "close");
    }
    else if (g_closeHeld > 0)
    {
        g_closeHeld -= g_dt;
        if (!haveClose)
            g_closeHeld = 0; // closed or gone meanwhile
        else if (!room::NNWindowBusy())
            g_closeHeld = 0, ClickName(close, "close (held)");
        else if (g_closeHeld <= 0)
            events::Push("pad close: dropped (the slide outlasted %.1f s)", kCloseHoldSec); // fails closed: never late
    }

    // A: accept the offer; a job / ship by a short hold; buy / sell / mount in the dealers
    const bool aDown = pad.Down(XINPUT_GAMEPAD_A);
    const bool aTap = dealerrules::Tick(g_aHeld, g_aFired, aDown, g_dt);
    const bool aFires = dealerrules::Fires(aDown, g_aFired, g_aHeld);
    switch (g_screen)
    {
    case Screen::Offer:
        if (pad.Pressed(XINPUT_GAMEPAD_A))
            ClickName(offerscreen::PressA(Vis(offerscreen::kAcceptButton) != 0).button, "offer");
        break;
    case Screen::Jobs:
    case Screen::ShipDealer:
    {
        g_owned |= XINPUT_GAMEPAD_A;
        const char* accept = g_screen == Screen::Jobs ? "MissionVendorAcceptButton" : "ShipTraderBuyButton";
        if (aFires)
        {
            g_aFired = true;
            ClickName(accept, g_screen == Screen::Jobs ? "job accept" : "ship buy");
        }
        else if (aTap && IsRow(hname))
            events::Push("pad %s: row %s %s", ScreenName(g_screen), hname, uiclick::Click(hovered) ? "clicked" : "no click");
        break;
    }
    case Screen::Commodity:
    case Screen::Equipment:
    {
        g_owned |= XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER |
                   XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT;
        if (g_screen == Screen::Equipment)
            g_owned |= XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_LEFT_THUMB;
        // A held on a row buys or sells, as a job or a ship is taken (GitHub issue 20, which also found that nothing could be sold here: A was the mount box on
        // every row of the player's). The hold needs its alternative on a purchase (R16): a tap on the game's own BUY or SELL does the trade, the focus having been
        // moved there on purpose, so a tap on a row can never spend. A tap acts on the focused control, a filter or a row; the quantity slider waits for the hold.
        // At the ship dealer's final stage the same hold buys the ship with the focus on BUY SHIP. It has no tap: the focus opens there by itself, and letting go early
        // must cancel. Not during the window's slide: the hold waits for its end, as a press may come while the window still moves in.
        const bool shipFinal = ShipFinal();
        const char* trade = shipFinal ? "transfer" : g_side == 2 ? "sell" : "buy";
        const dealerrules::Act act = dealerrules::HoldAct(IsBuyShip(hname), OnTrade(hname), shipFinal && Vis("ContinueButton"), Vis("BuySellTradeButton") != 0);
        if (aFires && act == dealerrules::Act::BuyShip)
        {
            if (!room::NNWindowBusy())
            {
                g_aFired = true;
                ClickName("ContinueButton", "ship trade");
            }
        }
        else if (aFires && act == dealerrules::Act::Transfer)
        {
            g_aFired = true;
            g_tradeBack = Starts(hname, "BuySell");
            ClickName("BuySellTradeButton", trade);
            g_tradeTries = 3, g_tradeWait = 0.3f;
        }
        else if (aTap && hovered && Starts(hname, "BuySell") && Vis("BuySellTradeButton"))
        {
            g_tradeBack = true;
            ClickName("BuySellTradeButton", trade);
            g_tradeTries = 3, g_tradeWait = 0.3f;
        }
        else if (aTap && hovered && IsWindowControl(hname) && !Starts(hname, "BuySell") && !Starts(hname, "QuantitySlider") && uiclick::Click(hovered))
            events::Push("pad dealer: %s clicked", hname);
        // LS click: the mount box (EquipToggleN) of one of the player's rows - the toggle class's own action through
        // uiclick::Click (exe::ToggleButtonActivate: the dealer mounts / unmounts the item, the box flips)
        if (g_screen == Screen::Equipment && pad.Pressed(XINPUT_GAMEPAD_LEFT_THUMB))
        {
            const u32 t = MountToggle(hname);
            events::Push("pad equipment: %s mount box %s", hname,
                         t ? (uiclick::Click(t) ? "toggled" : "no click (class not signed)") : "absent");
        }
        if (pad.Pressed(XINPUT_GAMEPAD_Y))
            Quantity(1000, "max");
        if (pad.Pressed(XINPUT_GAMEPAD_LEFT_SHOULDER) || pad.Pressed(XINPUT_GAMEPAD_DPAD_LEFT))
            SwitchSide(-1);
        else if (pad.Pressed(XINPUT_GAMEPAD_RIGHT_SHOULDER) || pad.Pressed(XINPUT_GAMEPAD_DPAD_RIGHT))
            SwitchSide(+1);
        if (g_screen == Screen::Equipment && pad.Pressed(XINPUT_GAMEPAD_X))
            CycleFilter();
        TriggerQuantity(pad, "QuantitySlider");
        break;
    }
    case Screen::Repair:
        // A = the game's own click on the focused control of the window (a check box toggles, OK repairs, Cancel
        // closes): natively, as the dealers' rows (the free cursor's button press needs the game's hover, which out of
        // focus is not recomputed - 25 Oct 2026: A on the focused Cancel did nothing in a background test)
        g_owned |= XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN |
                   XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT;
        if (pad.Pressed(XINPUT_GAMEPAD_A))
        {
            if (Starts(hname, "Repair") && strcmp(hname, "RepairList") != 0)
                events::Push("pad repair: %s %s", hname, uiclick::Click(hovered) ? "clicked" : "no click");
            else
                events::Push("pad repair: no focused control (%s)", hname);
        }
        if (pad.Pressed(XINPUT_GAMEPAD_DPAD_UP) || pad.Pressed(XINPUT_GAMEPAD_DPAD_LEFT))
            StepRepair(-1);
        if (pad.Pressed(XINPUT_GAMEPAD_DPAD_DOWN) || pad.Pressed(XINPUT_GAMEPAD_DPAD_RIGHT))
            StepRepair(+1);
        if (pad.Pressed(XINPUT_GAMEPAD_X))
            ClickName("RepairToggleChecks", "repair");
        if (Vis("RepairOkButton"))
        {
            g_owned |= XINPUT_GAMEPAD_Y;
            if (pad.Pressed(XINPUT_GAMEPAD_Y))
                ClickName("RepairOkButton", "repair");
        }
        break;
    case Screen::NnInventory: // the dealer's filters, the dealer's way
        if (JettisonOpen()) // the panel: the triggers / D-pad set how many, Y all of them, A jettisons (B cancels: above)
        {
            g_owned |= XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN | XINPUT_GAMEPAD_DPAD_LEFT |
                       XINPUT_GAMEPAD_DPAD_RIGHT;
            TriggerQuantity(pad, "JettisonQuantitySlider");
            if (pad.Pressed(XINPUT_GAMEPAD_DPAD_LEFT) || pad.Pressed(XINPUT_GAMEPAD_DPAD_RIGHT))
                Quantity(pad.Pressed(XINPUT_GAMEPAD_DPAD_LEFT) ? -1 : 1, "d-pad", "JettisonQuantitySlider");
            if (pad.Pressed(XINPUT_GAMEPAD_Y))
                Quantity(100000, "all", "JettisonQuantitySlider");
            if (pad.Pressed(XINPUT_GAMEPAD_A))
                ClickName("JettisonAcceptButton", "jettison");
            break;
        }
        if (Vis("JettisonButton"))
        {
            g_owned |= XINPUT_GAMEPAD_Y;
            if (pad.Pressed(XINPUT_GAMEPAD_Y))
                ClickName("JettisonButton", "jettison");
        }
        if (Vis("Filter_Weapons"))
        {
            g_owned |= XINPUT_GAMEPAD_X;
            if (pad.Pressed(XINPUT_GAMEPAD_X))
                CycleFilter();
        }
        break;
    case Screen::NnLog:
    {
        const bool strip = views::HudNNStrip(); // (the bumpers are the strip's: the log's own two tabs move to the D-pad)
        const u32 mission = strip ? XINPUT_GAMEPAD_DPAD_LEFT : XINPUT_GAMEPAD_LEFT_SHOULDER;
        const u32 log = strip ? XINPUT_GAMEPAD_DPAD_RIGHT : XINPUT_GAMEPAD_RIGHT_SHOULDER;
        g_owned |= mission | log;
        if (pad.Pressed(mission))
            ClickName("MissionButton", "log tab"), g_nnTab = 0;
        if (pad.Pressed(log))
            ClickName("LogButton", "log tab"), g_nnTab = 1;
        break;
    }
    default: break;
    }
}

// The strip of words stands: LB / RB step its tabs from any NeuroNet window, wrapping. Without it nothing here runs and each screen keeps its bumpers.
static bool StepTabs(const Gamepad& pad)
{
    if (!views::HudNNStrip())
        return false;
    g_owned |= XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER;
    if (pad.Pressed(XINPUT_GAMEPAD_LEFT_SHOULDER))
        nnwin::Step(-1);
    if (pad.Pressed(XINPUT_GAMEPAD_RIGHT_SHOULDER))
        nnwin::Step(+1);
    return true;
}

// Between two NeuroNet pages (the old window's close, the new one's open: about a second docked) HUD 2 stands the chosen page's ground and title over the room
// (nnpage Draw) while no page answers yet, and over the windows' slides into the map. Nothing under the cover may take a press: the room's A, the generic focus's D-pad, the stick's wheel. What acts
// is what acts on the page itself before its window is up: the bumpers (StepTabs), B and View close the NeuroNet. The window that will stand, by its command.
static const char* PageGapScreen()
{
    if (!views::HudNNStrip() || PageOn())
        return nullptr;
    switch (nnwin::OpenCommand())
    {
    case nntabs::kCmdLog: return ScreenName(Screen::NnLog);
    case nntabs::kCmdInventory: return ScreenName(Screen::NnInventory);
    case nntabs::kCmdStatus: return ScreenName(Screen::NnPlayer);
    case nntabs::kCmdInfo: return ScreenName(Screen::NnHelp);
    // (the map has no page: its gap is the slides, and the room's screen until the screen's next read names the map, when padmap takes it)
    case nntabs::kCmdMap: return room::NNWindowBusy() || g_screen == Screen::Room ? ScreenName(Screen::NavMap) : nullptr;
    default: return nullptr;
    }
}
static void UpdatePageGap(const Gamepad& pad, const char* screen)
{
    LeaveChars();
    if (device::Pad())
        g_cursorShown = false; // (no row to point at yet)
    g_pageStick = true;        // (the right stick's wheel would scroll what stands under the cover)
    g_owned |= XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN | XINPUT_GAMEPAD_DPAD_LEFT |
                XINPUT_GAMEPAD_DPAD_RIGHT | XINPUT_GAMEPAD_LEFT_THUMB | XINPUT_GAMEPAD_RIGHT_THUMB | XINPUT_GAMEPAD_BACK;
    if (pad.Pressed(XINPUT_GAMEPAD_B) || pad.Pressed(XINPUT_GAMEPAD_BACK))
        events::Push("pad page gap: close the NeuroNet %s", nnwin::Close() ? "ok" : "refused");
    const promptbar::Prompt close[1] = {{Id::B, L"CLOSE"}};
    promptbar::Set(screen, close, 1, false);
}

// The cursor, one rule everywhere: the stick shows it where it may (CursorAllowed), a direct button hides it. Then this frame's page is asked afresh (UpdatePage)
static void CursorRule(const Gamepad& pad)
{
    const PadState& s = pad.Cur();
    g_cursorBefore = g_cursorShown;
    if ((s.lx != 0 || s.ly != 0) && CursorAllowed())
        g_cursorShown = true;
    if (pad.Pressed(XINPUT_GAMEPAD_DPAD_UP) || pad.Pressed(XINPUT_GAMEPAD_DPAD_DOWN) ||
        pad.Pressed(XINPUT_GAMEPAD_DPAD_LEFT) || pad.Pressed(XINPUT_GAMEPAD_DPAD_RIGHT) ||
        pad.Pressed(XINPUT_GAMEPAD_LEFT_SHOULDER) || pad.Pressed(XINPUT_GAMEPAD_RIGHT_SHOULDER))
        g_cursorShown = false;
    g_pageStands = g_pageCursor = false;
}

void Update(float dt, const Gamepad& pad, Where where)
{
    g_owned = 0;
    g_pageStick = false;
    g_baseFrame = true;
    if (!g_roomFrame) // (the last frame was no room's: the parked cursor goes back to the player - a window, a dealer, flight)
        Unpark();
    g_wasRoomFrame = g_roomFrame;
    g_roomFrame = false;
    g_dt = dt;
    const bool wasActive = g_where != Where::Menu;
    g_where = where;
    if (g_release > 0)
    {
        g_release -= dt;
        if (g_release <= 0)
            dimouse::ReleaseTarget();
    }
    g_overlaysIdle = 0; // a pad frame ran (Overlay applies the decision below)
    // the cursor: the stick shows it, a direct button hides it (the menus' screens too)
    CursorRule(pad);
    if (padmap::IsOpen() && !padmap::HandInPanel()) // (the map's cursor is the map's own, and the D-pad's walk moves it: hidden, the walk looked dead on the maintainer's pad, 7 Nov 2026)
        g_cursorShown = true;
    if (where == Where::Menu || !device::Pad())
    {
        if (wasActive)
            LeaveChars();
        g_screen = Screen::None;
        // the main menu / load screens: the arrow follows the pad cursor rule while padmenus has its screen up
        g_wantHidden = g_menuScreen && device::Pad() && ArrowRule();
        padmap::Update(dt, pad, false);
        return;
    }
    // the arrow itself (controller.md 6.2: hidden in pad mode while the pad cursor is hidden - a direct button hid it, or
    // pad_cursor 0): the host skips the game's cursor draw (HostApi v20, applied by Overlay); the hit test and the
    // focus work on
    g_wantHidden = ArrowRule();

    g_screenRefresh -= dt;
    const bool refresh = g_screenRefresh <= 0; // (one timer for the modal check and the screen detection, 10 Hz)
    if (refresh)
        g_modal = ModalOpen();
    if (g_modal || OwnModalOpen())
    {
        // a modal window is up: nothing here acts, draws or hides the arrow until it is gone (the screen is detected
        // afresh then: a dealer re-enters with its first-row snap as on its opening)
        if (g_screen != Screen::None)
        {
            Log("pad screen %s -> none (modal window)", ScreenName(g_screen));
            LeaveChars();
            g_screen = Screen::None;
            dealerrules::NewScreen(g_aHeld, g_aFired, pad.Down(XINPUT_GAMEPAD_A));
            g_tradeTries = 0, g_lastScrollPos = -1, g_lastHovered = 0, g_closeHeld = 0;
        }
        // the pause menu, its confirm, the save / load screens, the death dialog: padmenus' screens follow the pad
        // cursor rule; any other modal (a story popup) keeps the arrow
        g_wantHidden = g_menuScreen && ArrowRule();
        if (refresh)
            g_screenRefresh = 0.1f; // (re-armed only when it fired: an every-frame re-arm never let it fire again)
        padmap::Update(dt, pad, false);
        return;
    }
    if (refresh)
    {
        const Screen s2 = Detect(where);
        if (s2 != g_screen)
        {
            Log("pad screen %s -> %s", ScreenName(g_screen), ScreenName(s2));
            dealerrules::NewScreen(g_aHeld, g_aFired, pad.Down(XINPUT_GAMEPAD_A));
            g_tradeTries = 0, g_lastScrollPos = -1, g_lastHovered = 0, g_closeHeld = 0;
            g_qtyPos = g_qtyMax = -1;
            if (g_screen == Screen::Room)
                LeaveChars();
            if (s2 == Screen::Room)
                g_charObjs.clear(), g_charRefresh = g_roomRefresh = 0; // (the cast, its order and the conversation state read at once)
            g_screen = s2;
            // a dealer window hangs under the NeuroNet's root (no root of its own): the generic auto-focus does not
            // enter it - put the focus on the dealer's first row (the equipment dealer opens with no list: its first
            // filter button), as a window with its own root gets it
            if (s2 == Screen::Commodity || s2 == Screen::Equipment)
                g_side = 1, g_enterSnap = 1.0f;
            // (the first damaged item's box, else the tick-all box; a list, the row EntryRow names: the generic auto-focus took the one nearest the screen's middle)
            if (s2 == Screen::Repair || s2 == Screen::Jobs || s2 == Screen::News || s2 == Screen::ShipDealer)
                g_enterSnap = 1.0f;
        }
        g_screenRefresh = 0.1f;
    }
    // (no entry focus while a held B waits to close the window: the snap's row select would open the transfer panel's
    // BUY under a close the player already asked for)
    if (g_enterSnap > 0 && g_closeHeld <= 0 &&
        (g_screen == Screen::Commodity || g_screen == Screen::Equipment || g_screen == Screen::Repair || g_screen == Screen::Jobs || g_screen == Screen::News ||
         g_screen == Screen::ShipDealer))
    {
        // (retried for a second: right as the window appears its controls have no hit-testable place yet)
        // (tried at most every 0.1 s: the cached probe refreshes at its own pace)
        // (and never during the window's slide: the row hit-tests where it is now, and the cursor stayed there while the row moved on: at the final stage it came to rest on
        // the list's bar, no row selected and A dead)
        static float tryIn = 0;
        const bool sliding = room::NNWindowBusy();
        if (!sliding)
            g_enterSnap -= dt;
        tryIn -= dt;
        if (tryIn <= 0 && !sliding)
        {
            tryIn = 0.1f;
            u32 first = 0;
            if (g_screen == Screen::Repair)
            {
                const std::vector<u32> ring = RepairRing();
                first = ring.empty() ? 0 : ring.front();
            }
            else if (g_screen == Screen::Jobs || g_screen == Screen::News)
                first = boardscreen::EntryCtl(g_screen == Screen::Jobs ? boardscreen::kJobs : boardscreen::kNews);
            else if (g_screen == Screen::ShipDealer)
                first = shiptradescreen::EntryCtl();
            else if (ShipFinal())
                first = ShipFinalEntry();
            else if (!(first = EntryRow(1)))
                first = Vis("Filter_Weapons");
            if (first && Snap(first))
                g_enterSnap = 0, g_lastHovered = 0, tryIn = 0, g_entryHold = kEntryHoldSec;
        }
    }
    else
        g_enterSnap = 0;
    g_entryHold = g_entryHold > dt ? g_entryHold - dt : 0;
    // the nav map (padmap) owns the frame while it is open, in space and docked
    const bool mapOpen =
        padmap::Update(dt, pad, (where == Where::SpaceUi && g_screen == Screen::None) || g_screen == Screen::NavMap);
    if (mapOpen)
        return;
    const bool tabs = StepTabs(pad);
    if (const char* gap = tabs ? PageGapScreen() : nullptr)
    {
        UpdatePageGap(pad, gap);
        return;
    }
    if (g_screen == Screen::Room && !tabs && PageStands()) // (a dealer's page stands over the room: nobody is talked to under it)
        LeaveChars(), UpdatePage(pad);
    else if (g_screen == Screen::Room && !tabs) // (multiplayer's chat over a room: the bumpers are the strip's)
        UpdateRoom(pad);
    else if (g_screen != Screen::None && g_screen != Screen::NavMap) // (the map's first 100 ms: padmap opens it)
        UpdateWindow(pad);
    if (g_screen != Screen::None)
        Prompts(pad);
}

bool FlightPage(float dt, const Gamepad& pad)
{
    if (!PageOn())
        return false;
    if (g_screen != Screen::None) // (no window of the game's stands: the last one's screen is left, as on a modal)
        Log("pad screen %s -> none (a page in flight)", ScreenName(g_screen)), LeaveChars(), g_screen = Screen::None;
    g_owned = 0, g_pageStick = false, g_dt = dt, g_closeHeld = 0;
    CursorRule(pad);
    UpdatePage(pad);
    return true;
}

bool Owns(u32 mask) { return ((g_owned | padmap::Owned()) & mask) != 0; }

void DockedView()
{
    if (g_modal || OwnModalOpen() || g_screen == Screen::Offer || g_conversation)
        return;
    switch (g_screen)
    {
    case Screen::NnInventory:
    case Screen::NnLog:
    case Screen::NnPlayer:
    case Screen::NnHelp:
    case Screen::BestPrices:
        events::Push("pad view: close the NeuroNet %s", nnwin::Close() ? "ok" : "refused");
        break;
    default: // the room, a dealer, a board: the map, the NeuroNet's first window (the box's button, as a click on MAP)
        // while the map slides open the screen still reads the room, and the game drops a second MAP press then: the close is held to the slide's
        // end instead (by the map's own command only: a dealer reports the inventory's)
        if (nnwin::OpenCommand() == nntabs::kCmdMap)
        {
            events::Push("pad view: close the NeuroNet map %s", nnwin::Close() ? "ok" : "refused");
            break;
        }
        nnwin::Press(nntabs::kCmdMap);
        events::Push("pad view: the NeuroNet's map");
        break;
    }
}
bool PageOwnsStick() { return g_pageStick; }

bool CursorAllowed() { return uiopt::Get().padCursor != 0 && (!g_pageStands || g_pageCursor); }
bool PageCursor() { return g_pageStands && g_pageCursor; }

static bool ArrowRule() { return !g_cursorShown || !CursorAllowed(); }
bool NoHoverHelp() { return device::Pad() && (padmap::HandInPanel() || (g_arrowHidden && g_screen != Screen::None && g_screen != Screen::Room)); }

void NoteFrame(bool menuScreen)
{
    g_overlaysIdle = 0;
    g_menuScreen = menuScreen;
    g_baseFrame = false;
    // (Update, when it runs this frame, decides again for the base screens; in flight nothing hides the arrow)
    g_wantHidden = menuScreen && ArrowRule();
}

void NoteHideArrow() { g_overlaysIdle = 0, g_wantHidden = true; }

void Overlay()
{
    // two overlay passes without a pad frame (frames and overlay passes need not alternate strictly): the pad layer
    // is not running - keyboard and mouse, the controller off, the autopilot flying, the options page - so nothing of
    // it may stay: the arrow back, the character the pad hovered released (inventory 3.5: the name card
    // stayed after the switch to the mouse)
    g_overlaysIdle = arrowrule::Tick(g_overlaysIdle);
    const bool running = arrowrule::Running(g_overlaysIdle, [] { return device::Pad(); });
    if (!running)
    {
        if (g_hovered)
        {
            Log("pad stands down (%s): room hover released", device::Pad() ? "no pad frame" : "keyboard and mouse");
            LeaveChars();
        }
        ApplyCursorHidden(false);
        return;
    }
    // A NeuroNet window over the flight, open or on its way: the game switches to its arrow as the window takes the mouse, while the frame's mode still reads
    // flight for its 3-frame debounce, so no Update decides yet - the arrow stood at the screen's centre for those frames of every page's opening and tab
    // switch. Decided here, in the cursor pass right before the game draws it, from the window itself: hidden from its first frame; Update's rule from then on.
    // (the map's too: its cursor is the arrow, which Update shows once padmap has the map - before, it blinked in its first frame, then hid until then)
    // (arrow_rules.h Hidden)
    ApplyCursorHidden(arrowrule::Hidden(
        g_wantHidden, g_baseFrame, [] { return fl::PlayerIObj() && !fl::PlayerBase(); },
        [] { return nnwin::OpenTab() >= 0 || nnwin::Held() != 0; }));
}

// ---------------------------------------------------------------- the pad cursor's magnetism
static std::vector<ui::Item> g_magnetItems;
static float g_magnetRefresh = 0;

void ShapeCursor(float& dx, float& dy)
{
    const float m = uiopt::Get().cursorMagnet / 100.0f;
    // (a page covers what is under it: its own boxes as it drew them last - HUD 2's lane on no tree of the game's)
    const bool page = g_pageStands && g_pageCursor;
    if (m <= 0 || (!page && g_where == Where::Menu) || (dx == 0 && dy == 0))
        return;
    g_magnetRefresh -= g_dt;
    if (page)
    {
        g_magnetItems.clear(), g_magnetRefresh = 0;
        const float mx = static_cast<float>(fl::MouseX()), my = static_cast<float>(fl::MouseY());
        for (const views::HudRect& r : views::pageSpots)
        {
            ui::Item it = {};
            it.hw = (r.x1 - r.x0) / 2, it.hh = (r.y1 - r.y0) / 2;
            // (a row is as wide as its list: pulled to the part of it nearest the cursor, never along it to its middle)
            const float in = std::min(it.hw, it.hh);
            it.x = Clampf(mx, r.x0 + in, r.x1 - in), it.y = Clampf(my, r.y0 + in, r.y1 - in);
            it.hw = it.hh = in;
            g_magnetItems.push_back(it);
        }
    }
    else if (g_magnetRefresh <= 0)
    {
        g_magnetItems = ui::CollectAllCached(); // (the shared probe result: a fresh CollectAll cost ~7 ms on a dealer)
        g_magnetRefresh = 0.1f;
    }
    const float mx = static_cast<float>(fl::MouseX()), my = static_cast<float>(fl::MouseY());
    const float H = static_cast<float>(fl::ScreenHeight());
    const float reach = H * 0.08f;
    int inside = -1, nearest = -1;
    float best = 1e30f;
    for (size_t i = 0; i < g_magnetItems.size(); ++i)
    {
        const ui::Item& it = g_magnetItems[i];
        if (it.hw * 2 > H * 0.5f || it.hh * 2 > H * 0.5f)
            continue; // panels and lists: no pull toward a whole window
        const float ox = fabsf(mx - it.x) - it.hw, oy = fabsf(my - it.y) - it.hh;
        if (ox <= 0 && oy <= 0)
        {
            inside = static_cast<int>(i);
            break;
        }
        const float d = sqrtf(std::max(ox, 0.0f) * std::max(ox, 0.0f) + std::max(oy, 0.0f) * std::max(oy, 0.0f));
        if (d < best)
            best = d, nearest = static_cast<int>(i);
    }
    if (inside >= 0)
    {
        // slows over the element (never below a third of the stick's speed: it can always leave)
        const float k = 1.0f - 0.65f * m;
        dx *= k, dy *= k;
        return;
    }
    if (nearest < 0 || best > reach)
        return;
    // pulls toward the nearest element's centre, strongest close by, never faster than the stick's own motion
    const ui::Item& it = g_magnetItems[nearest];
    const float vx = it.x - mx, vy = it.y - my, len = sqrtf(vx * vx + vy * vy);
    if (len < 1)
        return;
    const float stick = sqrtf(dx * dx + dy * dy);
    const float pull = std::min(stick, len) * m * (1.0f - best / reach) * 0.6f;
    dx += vx / len * pull;
    dy += vy / len * pull;
}

// ---------------------------------------------------------------- drawing
constexpr u32 kHud = 0x82C9F3;
constexpr u32 kBack = 0x0D0B1A;
static u32 Argb(u32 rgb, float a) { return (static_cast<u32>(Clampf(a, 0, 1) * 255 + 0.5f) << 24) | (rgb & 0xFFFFFF); }
static struct
{
    bool label = false;
    bool qty = false;
} g_drawn;
static float g_qtyRect[4] = {}; // the QUANTITY line as drawn (pixels): the prompt lane's keep-out (QuantityRect)

// The room layer shows: pad mode with a pad frame this pass, a room, no conversation, no modal.
static bool RoomLayer()
{
    return g_overlaysIdle <= 2 && device::Pad() && g_where == Where::Docked && g_screen == Screen::Room && !g_conversation &&
           !g_modal && !OwnModalOpen();
}
static const Char* HoveredChar()
{
    if (!RoomLayer())
        return nullptr;
    for (const Char& c : g_chars)
        if (HoverFlag(c.obj) == 1)
            return &c;
    return nullptr;
}
const wchar_t* HoveredOffer()
{
    const Char* c = HoveredChar();
    return c ? OfferWord(c->rank) : nullptr;
}
bool HoveredIsStory()
{
    const Char* c = HoveredChar();
    return c && c->rank == 0;
}
bool InConversation() { return g_screen == Screen::Room && g_conversation; }

// The story star (five points, filled) centred on cx, cy with outer radius r.
static void Star(float cx, float cy, float r, u32 argb)
{
    float px[10], py[10];
    for (int i = 0; i < 10; ++i)
    {
        const float a = -1.5707963f + i * 0.62831853f, rr = (i & 1) ? r * 0.42f : r;
        px[i] = cx + cosf(a) * rr, py[i] = cy + sinf(a) * rr;
    }
    for (int i = 0; i < 10; i += 2) // the points
        hud2kit::Tri(px[(i + 9) % 10], py[(i + 9) % 10], px[i], py[i], px[i + 1], py[i + 1], argb);
    float inner[10];
    for (int i = 0; i < 5; ++i)
        inner[2 * i] = px[2 * i + 1], inner[2 * i + 1] = py[2 * i + 1];
    hud2kit::Poly(inner, 5, argb);
}

// ui_style 0: the game's own grey name card stays; a small HUD 2 label with the offer word sits on its top edge,
// left-aligned with it (nothing when the character offers nothing). Under ui_style 1 uistrip's card carries the word.
static void DrawOfferLabel(void* device, int sw, int sh)
{
    if (views::HudStripOn())
        return;
    const wchar_t* word = HoveredOffer();
    const bool story = HoveredIsStory();
    float cx = 0, cy = 0;
    if ((!word && !story) || !gamecard::GameCardCorner(cx, cy))
        return;
    const float H = static_cast<float>(sh);
    const float k = std::min(1.3f, std::max(0.8f, uiopt::Get().textSize / 100.0f));
    const float size = H * 0.020f * k, padX = H * 0.008f, h = H * 0.030f * k;
    const float starW = story ? h * 0.8f : 0;
    const float x0 = std::max(H * 0.01f, cx), y1 = cy - H * 0.004f, y0 = y1 - h;
    if (y0 < 0 || !hud2kit::Begin(device, sw, sh, std::max(8, static_cast<int>(size + 0.5f))))
        return;
    // measured inside its own pass: TextWidth uses the kit's current font set, which only Begin selects (before it, the
    // last pass's - HUD 2's, the options page's - or none at all on the first frame)
    const float tw = word ? hud2kit::TextWidth(word, size, 0.08f) : 0;
    const float w = padX * 2 + starW + (word && story ? padX * 0.6f : 0) + tw;
    hud2kit::SetAlpha(1), hud2kit::SetOffset(0, 0);
    hud2kit::Plate(x0, y0, x0 + w, y1, H * 0.006f, hud2kit::kTL | hud2kit::kBR, 0.85f);
    float x = x0 + padX;
    if (story)
        Star(x + starW * 0.5f, (y0 + y1) * 0.5f, starW * 0.5f, hud2kit::Argb(hud2kit::kActive, 1)), x += starW + padX * 0.6f;
    if (word)
        hud2kit::Text(x, (y0 + y1) * 0.5f, word, size, hud2kit::Argb(hud2kit::kInk, 1), hud2kit::Left, 0.08f);
    hud2kit::End();
    g_drawn.label = true;
}

bool QuantityRect(float& x0, float& y0, float& x1, float& y1)
{
    if (!g_drawn.qty)
        return false;
    x0 = g_qtyRect[0], y0 = g_qtyRect[1], x1 = g_qtyRect[2], y1 = g_qtyRect[3];
    return true;
}

void Draw(void* device)
{
    g_drawn = decltype(g_drawn)();
    if (!device || g_where == Where::Menu || !device::Pad() || g_modal || OwnModalOpen())
        return; // (the options page owns the frame before Update runs: its flag is read here as well)
    int sw0 = 0, sh0 = 0;
    render::SetDevice(device);
    if (g_screen == Screen::Room && render::ScreenSize(sw0, sh0) && sh0 >= 100)
        DrawOfferLabel(device, sw0, sh0);
    const bool qty = (g_screen == Screen::Commodity || g_screen == Screen::Equipment) && g_qtyPos >= 0;
    if (!qty)
        return;
    render::SetDevice(device);
    glyphs::SetDevice(device);
    int sw = 0, sh = 0;
    if (!render::ScreenSize(sw, sh) || sh < 100)
        return;
    const float H = static_cast<float>(sh), W = static_cast<float>(sw);
    const uikit::Fonts& f = uikit::FontsFor(sh, uiopt::Get().textSize);
    if (!f.ok)
        return;
    const render::Font& font = f.label;
    if (!render::Begin(font))
        return;
    {
        // the running quantity in the middle panel, from the game's own slider (its top = what fits / what you have);
        // the price and total are the game's own lines above it (not duplicated: their text is not readable)
        wchar_t line[64];
        if (g_qtyMax >= 0)
            swprintf_s(line, L"QUANTITY %d / %d", g_qtyPos, g_qtyMax);
        else
            swprintf_s(line, L"QUANTITY %d", g_qtyPos);
        // Centred on its widest form, not on this value: each new digit moved the whole line sideways, a shimmer at every step and buy.
        wchar_t widest[64];
        wchar_t digits[12];
        const int n = swprintf_s(digits, L"%d", std::max(g_qtyPos, g_qtyMax));
        for (int i = 0; i < n; ++i)
            digits[i] = L'0';
        if (g_qtyMax >= 0)
            swprintf_s(widest, L"QUANTITY %s / %s", digits, digits);
        else
            swprintf_s(widest, L"QUANTITY %s", digits);
        const float tw = static_cast<float>(render::TextWidth(font, widest));
        float y = H * 0.630f;
        ui::Item total; // (under the block's last line, wherever it stands; the plate holds it: winplates)
        if (ui::ControlRect(baseinfo::Find("QuantityTotal"), total) && total.y > 0)
            y = total.y + H * 0.048f;
        const float x = W * 0.5f - tw * 0.5f;
        render::Gradient(x - H * 0.01f, y - H * 0.003f, tw + H * 0.02f, font.lineHeight + H * 0.006f, Argb(kBack, 0.0f),
                         Argb(kBack, 0.5f), Argb(kBack, 0.5f), Argb(kBack, 0.0f));
        render::Text(x, y, line, Argb(kHud, 0.95f));
        g_drawn.qty = true;
        g_qtyRect[0] = x - H * 0.01f, g_qtyRect[1] = y - H * 0.003f, g_qtyRect[2] = x + tw + H * 0.01f,
        g_qtyRect[3] = y + font.lineHeight + H * 0.003f;
    }
    render::End(false);
}

std::string Command(std::istream& in)
{
    std::string what;
    in >> what;
    std::ostringstream o;
    if (what == "rooms")
    {
        for (size_t i = 0; i < g_ring.size(); ++i)
            o << (static_cast<int>(i) == g_current ? "* " : "  ") << g_ring[i].label << " " << g_ring[i].control << "\n";
        o << "launch=" << (g_launch.ctl ? g_launch.control : "-") << " news=" << (g_news.ctl ? g_news.control : "-")
          << " jobs=" << (g_jobs.ctl ? g_jobs.control : "-") << " repair=" << (g_repair.ctl ? g_repair.control : "-") << " busy='" << g_busy << "' pending='" << g_pendingRoom
          << "' lastGoto='" << g_lastGoto << "'";
        return o.str();
    }
    if (what == "chars")
    {
        for (size_t i = 0; i < g_chars.size(); ++i)
            o << (static_cast<int>(i) == g_charFocus ? "* " : "  ") << i << " " << g_chars[i].obj << " "
              << g_chars[i].offer << " x=" << static_cast<int>(g_chars[i].sx) << " hovered=" << HoverFlag(g_chars[i].obj)
              << " talking=" << baseinfo::CharacterTalking(g_chars[i].obj) << (g_chars[i].player ? " player" : "") << "\n";
        o << "focus=" << g_charFocus << " hoveredObj=" << g_hovered << " cursorShown=" << g_cursorShown
          << " gameCursor=" << fl::CursorName();
        return o.str();
    }
    o << "bases where=" << (g_where == Where::Menu ? "menu" : g_where == Where::Docked ? "docked" : "space-ui")
      << " screen=" << ScreenName(g_screen) << " modal=" << (g_modal || OwnModalOpen()) << " pad=" << device::Pad()
      << " owned=0x" << std::hex << g_owned << std::dec
      << " cursorShown=" << g_cursorShown << " arrowHidden=" << g_arrowHidden << " menuScreen=" << g_menuScreen
      << " idle=" << g_overlaysIdle << " hoveredObj=" << g_hovered << " side=" << g_side << " qty=" << g_qtyPos << "/" << g_qtyMax
      << " filter=" << g_filter << " gameFilter=" << GameFilter() << " stickBar=" << StickBarText() << " aHeld=" << g_aHeld << " closeHeld=" << g_closeHeld << " focused=" << ui::ControlName(Focused())
      << " gameHover=" << ui::ControlName(ui::Hovered()) << "\n";
    o << "drawn label=" << g_drawn.label << " conversation=" << g_conversation << " offer="
      << (HoveredOffer() ? text::Utf8(HoveredOffer()) : std::string("-")) << " story=" << HoveredIsStory() << " qty=" << g_drawn.qty << " | " << promptbar::Status() << "\n";
    o << padmap::Status();
    return o.str();
}

void Shutdown()
{
    LeaveChars();
    ApplyCursorHidden(false);
    padmap::Shutdown();
    promptbar::Shutdown();
}
} // namespace padbases
