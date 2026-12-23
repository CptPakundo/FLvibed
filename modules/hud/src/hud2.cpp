// HUD 2: the game's side of its frame - what it reads for it, the native HUD switch, the HUD bus, the hotspots, the model's
// refresh, the answers to the other modules (hud2.h, modules\hud\docs\UI_HUD2.md). What carries from frame to frame (the
// state machine, the transition, the wakes) is hud2_frame.cpp, a function of what this file gives it; what is drawn is
// h2_game.h's. The debug verb (`hud2 ...`, Command) is hud2_command.cpp.
#include "hud2.h"

#include "dimouse.h"
#include "extras/extras.h"
#include "game/gamekeys.h"
#include "game/fl.h"
#include "game/gamemode.h"
#include "game/deckmode.h"
#include "game/nnwin.h"
#include "game/room.h"
#include "pages/mp/chatline_page.h"
#include "pages/pagerun.h"
#include "ui/winplates.h"
#include "game/modslots.h"
#include "game/aim.h"
#include "game/apmode.h"
#include "ui/views.h"
#include "ui/hud_door.h" // (FlightHud: the one rule)
#include "flexe.h"
#include "game/ai.h"
#include "game/flicons.h"
#include "game/flight.h"
#include "game/hudinfo.h"
#include "game/coreframe.h"
#include "game/prof.h"
#include "game/render.h"
#include "game/shipname.h"
#include "game/space.h"
#include "game/promptshow.h"
#include "game/hudwake.h"
#include "game/indicators.h"
#include "game/hostcalls.h"
#include "game/screens/modwindows.h"
#include "game/screens/mpchat_screen.h"
#include "hudhost.h"
#include "hud2_click.h"
#include "hud2_comm.h"
#include "hud2_frame.h"
#include "hud2_impl.h"
#include "hud2_command.h"
#include "hud2_measure.h"
#include "ui/hud2_roots.h"
#include "hudparts_off.h"
#include "hud2_record.h"
#include "hud2_state_io.h" // (WriteLine: the threat facts' trace)
#include "hud2_sim.h"
#include "hud2_data.h"
#include "ui/runclock.h"
#include "ui/subsbox.h"
#include "ui/talk.h"
#include "binds_screen.h"
#include "h2_ask.h"
#include "h2_chatfeed.h"
#include "h2_dock.h"
#include "h2_game.h"
#include "h2_gamefill.h" // (SizeSameAs: its HudSizeOf)
#include "h2_livecells.h"
#include "h2_menus.h"
#include "h2_reads.h"
#include "h2_navread.h"
#include "h2/h2_elements.h"
#include "h2/h2_input.h" // (PerformFilter: the list's filter, one action)
#include "h2/h2_sense.h" // (CalmWakes)
#include "h2/h2_text.h"
#include "hud_bus.h"
#include "hudvis.h"
#include "log.h"
#include "safemem.h"
#include "settings_bus.h"
#include "skin_rules.h" // (OverFlight)
#include "str.h"
#include "text.h"
#include "ui/ease.h" // (GlideAnchor)
#include "ui/hud_rows.h"
#include "h2_subsfill.h" // (Crosses; h2\h2_comm.h below: how long a line takes to go)
#include "h2/h2_comm.h"
#include "ui/lbmod.h" // (the pad's picker: open or not)
#include "ui/ui.h"
#include "ui/uiopt.h"
#include "h2_letters.h"
#include "ui/typeblock.h"
#include "uiskin.h"
#include "chatline.h"

#include <sstream>
#include <utility>

// (ASCII only: the build reads the sources as cp1252, non-ASCII text goes in as \u escapes)
namespace hud2
{
using namespace hud2kit;

const char* StateName(State s)
{
    switch (s)
    {
    case State::Calm: return "calm";
    case State::Combat: return "combat";
    case State::CruiseCharge: return "cruise";
    case State::Maneuver: return "maneuver";
    case State::Autopilot: return "autopilot";
    case State::Turret: return "turret";
    }
    return "?";
}

// The game's frame state (hud2_frame.h): HUD 2's for the DLL's life. The model's refresh (hud2_data.cpp) reaches its
// context, model and debug state by these names (hud2_data.h).
FrameState g_fs;
Context& g_ctx = g_fs.ctx;
unsigned& g_wakeShown = g_fs.wakeShown; // (h2_reads.cpp: the parts awake, the model's wake)
Model& g_m = g_fs.m;
std::string& g_sim = g_fs.sim;
// The game's side only:
int g_force = -1;         // debug: -1 auto (hud_style), 0 off, 1 on
// The flight HUD is the new renderer's whole: CorePass draws every approved part (h2_game.h), and its failed parts give their
// game pieces back (kCarried)
bool FlightHud() { return huddoor::FlightHud(); } // (the one rule, core\ui\hud_door.h; HUD 2's frame runs only while it is selected)
static void CoreOff(); // (its frame and all it took given back: below)
static bool RawFlight(); // (below)
static bool g_gameHudOff = false, g_modal = false; // at the last under pass: the game's own HUD option off; a modal menu up (SetMenuOver)
static decltype(coreframe::g_frame) g_dockAt = 0;  // the frame DockPass last drew, 0 none
// a page stands, or its head alone while its window slides (h2_dock.h Slides)
static bool PageThere() { return DockStands() || (FlightHud() && h2dock::Slides()); }
bool HudGoes() { return g_fs.visible && !g_modal && PageThere() && RawFlight(); }
// the last window over the flight is on its way out, nothing stands in its place, and the flight HUD is not back yet
static bool LastLeaves()
{
    // (nor with a question: its box is a window too, so the page would leave for as long as it stands, the flight HUD hidden)
    return FlightHud() && h2game::WindowsLeave() && !g_modal && !PageThere() && !h2menus::Due() && !h2ask::Due() && !h2binds::IsOpen() && RawFlight();
}
bool PageLeaves() { return g_dockAt && coreframe::g_frame - g_dockAt <= 2 && LastLeaves(); }
// DockPass has the frame
bool DockDraws() { return PageThere() ? !HudGoes() : PageLeaves(); }
// who is talking is its own, lines and head, while every element of it stands (kCarried's rows of the comm window, hidden for
// it: core\ui\talk.h); else the subtitles draw their lines and the game its window, together
static hudvis::Word RootWord(const char* piece);
bool TalkOn() { return !h2game::StoodDown() && RootWord("comm") == hudvis::Word::Hide; }
// the HUD is hidden by the game's option (hud_hidden, HUDless), or was when this frame's facts were read (Update: shown again, the
// flight's facts are in a frame later, and HUD 2 comes back with them)
static bool g_readHidden = false;
bool HudHidden() { return g_gameHudOff || g_readHidden; }
// The game's letterbox is up (exe::LetterboxAmount > 0): a lane's or a gate's entry, a launch's tail, a scene in flight - the
// game's mode stays Space under its bars. The one read: the frame's (Update's in.letterbox) and the flight HUD's,
// which stands aside under the bars, but for the subtitles and the Neural Net's line (hud2_presets.md 1.4; h2_reads.cpp
// H2Reads: the flight's scene with its bars, h2::Given::bars; Publish: the spoken lines and the clock their own modules' again)
bool Letterboxed() { return exe::LetterboxAmount.ok() && Mem<float>(exe::LetterboxAmount) > 0.0f; }
// of the flight HUD only the marked rows stand (h2\h2_elements.h Row::bars; OW 2266): who speaks, the Neural Net's line, the typing box
bool RowsOnly() { return Letterboxed() || HudHidden(); }
// the Neural Net panel stands: the speedrun clock is its own (core\ui\runclock.h; else the Speedrun module draws its timer), and
// so are the Neural Net's lines (core\ui\talk.h Box::nnCore; else the subtitles draw them in their column)
// (a part the player turned off - the setting hud_parts - stands for the game's piece, which stays away; but it says nothing, so what it
// would have said is said elsewhere: its line by the subtitles, the clock by the Speedrun module)
static bool ToldBy(int part, const char* row, bool whole = false)
{
    const hudparts::Mask m = hudrows::Parts();
    return h2game::Stands(part, row) && !hudparts::Has(whole ? m.off | m.closed : m.off, row);
}
static bool NnPanelOn() { return !h2game::StoodDown() && ToldBy(h2game::kPartEdges, "nn", true); }
static bool ClockOn() { return NnPanelOn(); }
// what the flight HUD shows itself of the Neural Net's events (core\ui\talk.h Shows), not by hud_alerts: the gauges'
// warnings by their element standing (h2_gauge.h); the Neural Net panel's RADIATION and info rows and SHIELDS DOWN as the
// last Draw drew them; the tractor's reason as a short notice (an alert card's: hud_alerts on). `drawn`: it draws
static uint32_t ShowsNow(bool active, bool drawn)
{
    if (!drawn)
        return active && uiopt::Get().hudAlerts
                   ? talk::kShowsShield | talk::kShowsHull | talk::kShowsMissile | talk::kShowsDisrupted | talk::kShowsTractor
                   : 0;
    // (a state the last frame could not read - its fact unknown, GaugeFill - shows nowhere: its line is said)
    auto read = [](int k) { return !g_coreModel.edges.gauge[k].since.IsUnknown(); };
    uint32_t s = 0;
    if (ToldBy(h2game::kPartEdges, "arch"))
        s |= (read(h2::kGaugeShield) ? talk::kShowsShield : 0u) | (read(h2::kGaugeHull) ? talk::kShowsHull : 0u);
    if (ToldBy(h2game::kPartArch, "arch") && read(h2::kGaugeDisrupted))
        s |= talk::kShowsDisrupted;
    if (ToldBy(h2game::kPartSphere, "sphere") && read(h2::kGaugeMissile))
        s |= talk::kShowsMissile;
    if (uiopt::Get().hudAlerts && ToldBy(h2game::kPartEdges, "notice"))
        s |= talk::kShowsTractor;
    if (h2game::NnRadiationDrew())
        s |= talk::kShowsRadiation;
    if (h2game::TractorActiveDrew())
        s |= talk::kShowsTractorActive;
    if (h2game::ShieldsDownDrew())
        s |= talk::kShowsShieldDown;
    return s;
}
static bool g_typed = false; // this frame drew the box the player types into (TakeTyped; Render)
float g_slow = 1;    // seconds since the 10 Hz refresh
u32 g_slowRuns = 0;          // how many of them there were (h2_reads.cpp: the list's rows read again with the card)
PerfStat g_perf;
bool g_cursorHiddenNote = false; // the idle cursor's state as its caller decided (NoteCursorHidden)

void NoteAction(unsigned wake, int action, int cmd)
{
    g_fs.wakeTrig |= wake;
    if (wake || PromptNames(action, cmd))
        g_fs.promptAction = true;
}
bool CursorIdleEligible() { return g_fs.cursorEligible; }
void NoteCursorHidden(bool hidden) { g_cursorHiddenNote = hidden; }
bool WindowsStand() { return FlightHud() && g_fs.active && g_fs.visible && !h2game::StoodDown() && h2game::Stands(h2game::kPartWindows, "window0"); }
bool ModalUp() { return g_modal; }

bool SetListFilter(int filter)
{
    if (!g_fs.active || filter < 0 || filter > h2::kFilterNone)
        return false;
    g_m.list = filter < h2::kFilterNone;
    if (g_m.list)
        g_m.listFilter = filter;
    g_m.listFirst = 0;
    g_slow = 1; // refill the list at once
    return true;
}
// the pad's step: the next filter, after ALL none, as the one filter action (h2::PerformFilter, the tabs' too)
bool CycleListFilter(std::wstring& now)
{
    h2::Action a;
    a.kind = h2::ActionKind::Filter, a.from = "pad LB filter";
    a.subject = static_cast<uint32_t>(!g_m.list ? h2::kFilterImportant : g_m.listFilter < h2::kFilterAll ? g_m.listFilter + 1 : h2::kFilterNone);
    if (h2::PerformFilter(a, [](void*, int k) { return SetListFilter(k); }, nullptr).answer != h2::Answer::Done)
        return false;
    now = g_m.list ? kListFilters[g_m.listFilter] : L"OFF";
    return true;
}

// How many of the picked filter's rows the list drawn shows: what the wheel goes by, and what no scroll leaves empty
static int g_coreListRows = 0; // (the new flight HUD's, as its last frame drew them: CorePass; 0: none drawn)
int ListPage(const Model& m) { return g_coreListRows > 0 ? g_coreListRows : m.listMax; }

// Where an element of the new flight HUD is drawn: its box as drawn last (h2_game.h). False: it is not, or the new HUD is down
// (RowShare answers from the last good frame then) and the game's own stand there
static bool CoreRow(const char* row, h2game::Box& b) { return !h2game::StoodDown() && h2game::RowShare(row, b); }
// ... else the place it keeps while it is hidden
static bool CoreBox(const char* row, h2game::Box& b) { return CoreRow(row, b) || (!h2game::StoodDown() && h2game::BaseShare(row, b)); }

bool BottomPanelsTop(float& y)
{
    if (!g_fs.visible)
        return false;
    float top = 1; // (the weapons box and the pad's slots on it)
    h2game::Box b;
    for (const char* row : {"weapons", "pad"})
        if (CoreBox(row, b))
            top = std::min(top, b.y0);
    return top > 0 && top < 1 ? y = top * fl::ScreenHeight(), true : false;
}

static bool g_cutsceneChat = false; // the chat window held hidden for a cutscene and the letterbox's tail after it (Update)

// Docked the chat window stays hidden as in flight (audit 308_ A5, the maintainer 21 Nov 2026: "HUD 2 is supposed to completely
// replace classic HUD"): the player on a base (fl::PlayerBase, the mode's own Docked test), its bar talks and mission scenes
// with it (issues 12 and 92). Its lines go to the comm feed at its flight spot (PublishDockedFeed, audit 310_). The room's scene (room::InScene: the game's letterbox, or every room button hidden) is
// asked without the base too: a launch clears the base a few frames before the mode reads Cutscene, under the letterbox all
// along, and the window stood for those frames (lane chatfix, `scratch\chat_after\record.txt` launch34)
static bool RoomScene() { return fl::PlayerBase() != 0 || room::InScene(); }

static bool GameTyping();
// While the player types (HUD 2's chat line up, the game's chat rows kept: hudvis ChatInputOpen) the feed's band (y0, y1 of H) keeps
// off both ("rows and cards never overlap"): it begins 0.01 H under the rows' foot, measured at 0.675 H
// on both sizes (310_ "What blocks what" 1), and ends 0.0075 H over the line's plate (chatline_page.h PlaceOf, outside the lane as
// chatline.cpp places it here: no page or map stands while the feed publishes). A band left too short is empty: the cards wait.
// The game's chat rows' foot while they show (of H), read once a tick from the chat window itself (MsgWin, kept while typing: hudvis
// ChatInputOpen): a rich text box whose rows stand on its foot (align mode 3, 0x46B580), its top-left the projected anchor (ui::ControlRect:
// no extents, the anchor alone) and its height its own (+0x334, written by its resize exe::RichSetSize 0x579CC0: 0.39 as the game makes it,
// 0.56 x 0.39 for a trade). Its units to H: 1.2935 H a unit, measured at 1280x800 and 3840x2160 (the last row's lowest lit pixel 544 /
// 1470 px, the anchor 140.7 / 380 px: lane msgwin `scratch\fix4\run2` f_typing_pad). 0.68 H where the window cannot be read.
static float RowsFoot()
{
    constexpr float kFallback = 0.68f, kUnitH = 1.2935f;
    static float foot = kFallback;
    static unsigned long long at = 0;
    const unsigned long long now = flclock::WallMs64();
    if (now != at)
    {
        at = now;
        ui::Item it = {};
        float h = 0;
        const uintptr_t win = ui::FindControl("MsgWin");
        const float H = static_cast<float>(fl::ScreenHeight());
        const bool read = win && H > 100 && ui::ControlRect(win, it) && safemem::Read(win + 0x334, &h, 4) && h > 0.05f && h < 1.5f;
        const float f = read ? (it.y + h * kUnitH * H) / H : kFallback;
        const float was = foot;
        foot = f > 0.3f && f < 0.95f ? f : kFallback;
        static bool logged = false;
        if (foot != was || !logged)
            logged = true, Log("hud2: chat rows foot %.4f H (MsgWin %s: anchor %.0f,%.0f height %.3f)", foot, read ? "read" : "unread", it.x, it.y, h);
    }
    return foot;
}

// The bus's rectangles are the flight HUD's elements as the last frame drew them (h2game::ElementShare): the subtitles keep off
// what is drawn. The bus's names stand for them: target = the card (else ENEMIES NEARBY), ship = the list (the
// bottom-left panel), loadout = the weapons box with the pad's slots, context = the arch, ring = the clear centre
// (h2_elements.h kCentreClear: W/4..3W/4, H/4..3H/4); nav: none (the core draws no objective panel). The chat band: the
// list's column above the list - its place kept in calm, shown or not (h2game::BaseShare) - from 0.30 H (the top panel's band,
// display.cpp's fallback bottom; the Neural Net panel's own bottom is not on the bus) to its top, no wider than the clear centre's left edge; the top band between the
// list's column and the card. A band with no room is published empty. Shares of the screen; gaps 0.01 H.
static HudRect g_coreChat = {0, 0, 0, 0}; // (the published chat band, for ChatLinePlace: the line under it)
static void CoreBusRects(HudLayout& l)
{
    const HudRect none = {0, 0, 0, 0};
    const float H = static_cast<float>(std::max(1, fl::ScreenHeight())), W = static_cast<float>(std::max(1, fl::ScreenWidth()));
    const float gy = 0.01f, gx = 0.01f * H / W, top = 0.30f;
    h2game::Box b;
    const bool shown = !RowsOnly(); // (else none of these panels is drawn this frame, whatever the last one drew)
    auto el = [&](int kind) { return shown && h2game::ElementShare(kind, b); };
    auto rect = [](const h2game::Box& x) { return HudRect{x.x0, x.y0, x.x1, x.y1}; };
    auto join = [](HudRect a, const HudRect& x) {
        if (!(a.x1 > a.x0))
            return x;
        return HudRect{std::min(a.x0, x.x0), std::min(a.y0, x.y0), std::max(a.x1, x.x1), std::max(a.y1, x.y1)};
    };
    l.nav = none;
    l.target = el(h2::kElCard) || el(h2::kElNearest) ? rect(b) : none;
    l.ship = el(h2::kElList) ? rect(b) : none;
    const bool list = shown && h2game::BaseShare("list", b); // (the bands' column: where the new chat and typing box stand on it)
    const HudRect listR = list ? rect(b) : none;
    HudRect lo = none;
    if (el(h2::kElWeapons))
        lo = rect(b);
    if (el(h2::kElPad))
        lo = join(lo, rect(b));
    l.loadout = lo;
    l.context = el(h2::kElArch) ? rect(b) : none;
    l.alert = shown && CoreRow("warnings", b) ? rect(b) : none; // (one element holds them all: `held` stays empty)
    constexpr h2::CentreBox cc = h2::CentreClear(1, 1, 0); // (in shares of the screen)
    l.ring = HudRect{cc.x0, cc.y0, cc.x1, cc.y1};
    // the chat band: the left column above the list (no list: down to the arch's top, else 0.72 H, display.cpp's default)
    HudRect chat = none;
    {
        const float x0 = list ? listR.x0 : 0.03f, x1 = std::min(list ? listR.x1 : 0.32f, cc.x0 - gx);
        const float y1 = (list ? listR.y0 : 0.72f) - gy, y0 = top;
        if (x1 > x0 && y1 > y0)
            chat = HudRect{x0, y0, x1, y1};
    }
    l.chatFree = chat;
    g_coreChat = chat;
    // the top band: right of the list's column, left of the card (none: to the right margin less the Neural Net column)
    {
        const float x0 = (list ? listR.x1 : 0.30f) + gx, x1 = (l.target.x1 > l.target.x0 ? l.target.x0 : 0.70f) - gx;
        l.topFree = x1 > x0 ? HudRect{x0, 0.0f, x1, top} : none;
    }
}

bool TakeTyped() { return std::exchange(g_typed, false); }

void ChatLinePlace(float W, float H, bool pad, float& x0, float& y0, float& x1, float& y1)
{
    if (pad)
    {
        const typeblock::Block b = typeblock::Pad(W, H, uiopt::Get().textSize / 100.0f, deckmode::SideW(), deckmode::LaneBottomH());
        x0 = b.line.x0, y0 = b.line.y0, x1 = b.line.x1, y1 = b.line.y1;
        return;
    }
    if (g_coreChat.x1 > g_coreChat.x0 && g_coreChat.y1 > g_coreChat.y0) // (the flight's band, CoreBusRects)
    {
        x0 = g_coreChat.x0 * W, x1 = g_coreChat.x1 * W, y1 = g_coreChat.y1 * H, y0 = y1 - 0.1075f * H;
        return;
    }
    if (g_fs.active) // (no room in flight: the caller's own place; a base: the feed's band, as PublishDockedFeed lays it on this screen)
        return;
    const float sw = static_cast<float>(fl::ScreenWidth()), sh = static_cast<float>(fl::ScreenHeight());
    const hud2measure::Band c = hud2measure::FeedBand(sw, sh);
    if (c.Ok())
        x0 = c.x0 / sw * W, x1 = c.x1 / sw * W, y1 = c.y1 / sh * H, y0 = y1 - 0.1075f * H;
}

static void TypingBand(HudLayout& l)
{
    if (!GameTyping())
        return;
    // (and a card that does not fit the band waits, the newest too: a two-row card rose from the band's foot over the rows' last
    // row - 310_ VERIFIER 4 T1, `scratch\verify\r4\crop_1280_kbm.png`)
    l.fitOnly = 1;
    float& y0 = l.chatFree.y0;
    float& y1 = l.chatFree.y1;
    // (the line: on the pad in the typing block at the right, off the band; on the keyboard the band's last row - chatline.cpp Draw's place)
    float lx0 = 0, ly0 = 1, lx1 = 0, ly1 = 1;
    const bool pad = uiskin::PadOwns();
    ChatLinePlace(1.0f, 1.0f, pad, lx0, ly0, lx1, ly1);
    y0 = std::max(y0, RowsFoot() + 0.01f);
    if (!pad)
        y1 = std::min(y1, ly0 - 0.0075f);
    if (y1 <= y0)
        y0 = y1 = 0;
}

// The comm window's place while nothing of HUD 2 draws who is talking (its talk failed: kCarried): under the Neural Net panel,
// where that was drawn last; the game's own place with none
static void CommWindow(bool up)
{
    static h2game::Box nn = {};
    const float W = static_cast<float>(fl::ScreenWidth()), H = static_cast<float>(fl::ScreenHeight());
    h2game::RowShare("nn", nn); // (false: the last one stands)
    hud2comm::Frame(up && !h2game::StoodDown() && nn.x1 > nn.x0, nn.x0 * W, nn.y1 * H, H);
}

// a page of HUD 2's is on the screen, the drawer of who speaks its own (core\ui\talk.h Box::page): not before its first frame is, nor where
// a scene of the game's or its bars take the screen
static bool PageTalks()
{
    return DockDraws() && g_dockAt && coreframe::g_frame - g_dockAt <= 2 && !Letterboxed() && !h2game::StoodDown() && h2game::Stands(h2game::kPartEdges, "spoken");
}
static void Publish(bool active)
{
    talk::box.page = PageTalks();
    // (the subtitles post their flight lines instead of drawing them: core\ui\talk.h; under the letterbox they draw them, as
    // in a cutscene: the new flight HUD stands aside there, Letterboxed)
    talk::box.core = active && TalkOn() && !Letterboxed();
    // (the Neural Net's line is its panel's even where only the marked rows stand; hidden, no event is shown, so each is said; the
    // timer is the Speedrun module's there)
    talk::box.nnCore = active && NnPanelOn() && !talk::box.page; // (no Neural Net panel on a page)
    const bool shown = active && !HudHidden();
    talk::box.shows = ShowsNow(shown, shown && !h2game::StoodDown() && !Letterboxed());
    runclock::box.core = shown && ClockOn() && !Letterboxed();
    CommWindow(active && !TalkOn());
    const HudBus* bus = g_host->GetHudBus ? g_host->GetHudBus() : nullptr;
    if (!bus || !bus->PublishLayout)
        return;
    HudLayout l = {};
    l.active = active ? 1 : 0;
    // (l.feed stays 0: a cutscene shows only the subtitles, issue 92 - hud_bus.h)
    l.kbm = g_m.kbm ? 1 : 0;
    l.alpha = g_fs.t * uiopt::Get().hudOpacity / 100.0f;
    l.scale = 1;
    if (active)
    {
        CoreBusRects(l);
        TypingBand(l);
    }
    bus->PublishLayout(&l);
}

// Docked, HUD 2 wanted (the maintainer's choice for audit 310_, 21 Nov 2026: "Feed's flight spot"): the comm feed's band on
// this screen (hud2_measure.h FeedBand), published with active 0 and `feed` 1 (hud_bus.h) - the subtitles draw the feed there, nothing
// else of HUD 2. Not while a page stands (its content keeps the screen, as the comm window goes under a page in flight: issue 89).
static void PublishDockedFeed()
{
    const HudBus* bus = g_host->GetHudBus ? g_host->GetHudBus() : nullptr;
    // (a NeuroNet window by the game's own word too: the nav map is not a page, and the feed stood over its grid - lane msgwin
    // `scratch\a5feed\1280x800\p_USER_INVENTORY-*.png`, 21 Nov 2026)
    // (and from the game's window showing, before any page claims it: the boards' HUD 2 plate stood under the cards for ~0.4 s
    // while each opened, page=- then: 310_ VERIFIER 2 D1)
    if (!bus || !bus->PublishLayout)
        return;
    // A gate publishes an empty layout (active 0, feed 0), so the feed goes on this very frame: the reader holds a layout two of its
    // frames before it counts as stale (display.cpp Hud2Update)
    const HudLayout none = {};
    if (pagerun::Standing() || nnwin::OpenCommand() != 0 || winplates::WindowOpen())
        return bus->PublishLayout(&none);
    // a window the skin knows exists, shown or not yet: a board's window grows from the room's middle before the game counts it
    // shown, and its plate stood over the cards (1280x800 news at 0.49 s, lane msgwin `scratch\a5r3_run3`)
    for (const winplates::Win& w : winplates::g_wins)
        if (w.alive && w.root && w.fam != winplates::kFamNavBar && w.fam != winplates::kFamNNBox && w.fam != winplates::kFamMainMenu &&
            (w.fam != winplates::kFamCaught || winplates::Shown(w.root))) // (a mod's may be there all the time, unseen)
            return bus->PublishLayout(&none);
    const int sw = fl::ScreenWidth(), sh = fl::ScreenHeight();
    if (sw < 100 || sh < 100)
        return bus->PublishLayout(&none);
    const hud2measure::Band c = hud2measure::FeedBand(static_cast<float>(sw), static_cast<float>(sh));
    if (!c.Ok())
        return bus->PublishLayout(&none);
    // nor while any of HUD 2's docked plates reaches into the band (the skin's keep-outs of the last geometry pass, px): a window's
    // plate growing over it at its opening, before the window shows or its page stands (310_ VERIFIER 2 D1)
    for (const winplates::KeepOut& k : winplates::g_keep)
        if (k.x0 < c.x1 && k.x1 > c.x0 && k.y0 < c.y1 && k.y1 > c.y0)
            return bus->PublishLayout(&none);
    // From the click on: a room button's action runs the NavBar's transitions from the click's own frame (its handler 0x43EE80 ->
    // 0x441700); a board's window exists only ~0.6 s later, its HUD 2 plate grown over the band before (310_ VERIFIER 3 D1, the trace
    // `scratch\fix4\trace`: the transitions the only signal from the click to the window). The band is held (`feed` 2): the cards wait
    // unseen, a room switch gives them back, a board's window then withholds the band as above.
    u32 nav = 0;
    for (const winplates::Win& w : winplates::g_wins)
        if (w.alive && w.fam == winplates::kFamNavBar)
            nav = w.root;
    HudLayout l = {};
    l.feed = room::NavBarMoving(nav) ? 2 : 1;
    l.kbm = g_m.kbm ? 1 : 0;
    l.alpha = uiopt::Get().hudOpacity / 100.0f;
    l.scale = 1;
    l.chatFree = HudRect{c.x0 / sw, c.y0 / sh, c.x1 / sw, c.y1 / sh};
    TypingBand(l);
    bus->PublishLayout(&l);
}

// ---------------------------------------------------------------- what the frame reads of the game
// The player types: the game's chat input `CTID` is open (it exists only then; its state bit 1 = drawn - hudvis reads
// it the same way) or FLvibed's on-screen keyboard is up. CTID looked up at 4 Hz.
static bool GameTyping()
{
    if (views::OskOpen())
        return true;
    static bool cache = false;
    static DWORD at = 0;
    const DWORD now = flclock::WallMs();
    if (now - at >= 250)
    {
        at = now;
        u8 st = 0;
        const uintptr_t c = ui::FindControl("CTID");
        cache = c && safemem::Read(c + 0x6C, &st, 1) && (st & 2);
    }
    return cache;
}
// The settings' copies the frame goes by (hud2_frame.h PartsIn): taken at the start of Update; core's frame writes
// uiopt, hud_size's results and (the controller's frame) the pad family before it.
static void GameParts(PartsIn& p)
{
    p.opt = uiopt::Get(), p.rows = hudrows::g;
    p.family = glyphs::Current();
    p.size.deck = deckmode::g_on, p.size.baseK = hudsize::g_baseK, p.size.floorH = textfit::g_floorH;
}
static FrameIn g_frameIn;
// What the screen and the size settings say (hud2_measure.h): the aim ring
static hud2measure::In MeasureIn()
{
    const PartsIn& p = g_frameIn.parts;
    hud2measure::In i;
    i.W = static_cast<float>(fl::ScreenWidth()), i.H = static_cast<float>(fl::ScreenHeight());
    i.textSize = p.opt.textSize, i.baseK = p.size.baseK, i.kbm = g_m.kbm;
    return i;
}

// ---- the holographic reticle's facts (core\game\screens\reticle_model.h), once a frame while HUD 2 runs: HUD 2's own
// reads handed over (ReticleIn), what it lacks read by reticle_screen.cpp, the events made by reticle_rules.h; they are the
// frame's input FrameIn::reticle, and the flight HUD's model takes them from there (h2_reads.cpp).
reticlemodel::Model& g_reticle =g_frameIn.reticle;
reticlerules::Carry g_reticleCarry;
static reticlerules::Mounts g_reticleMounts; // (this frame's raw reads: the trace prints their timers)
ReticleStat g_reticleStat;

static void ReticleTraceLine()
{
    const reticlemodel::Model& m = g_reticle;
    std::ostream& o = g_reticleStat.file;
    char head[256];
    snprintf(head, sizeof head, "%.4f\t%d\t%.4f\t%.4f\t%d\t%.0f\t%.0f\t%.3f\t%.1f\t%.3f\t%d%d%d\t%.3f\t%d\t%.3f\t%d\t%d\t%d", flclock::WallSec(),
             m.flying, m.hull, m.shield, m.shieldUp, m.hullMax, m.shieldMax, m.power, m.speed, m.throttle, m.kill, m.reverse,
             m.burner, m.boost, m.cruise, m.charge, m.missiles, m.tail, m.reports);
    o << head << "\t" << m.key.ship << "," << m.key.shield << "," << m.key.engine << "," << m.key.thruster << "/";
    for (int i = 0; i < m.key.nWeapons; ++i)
        o << (i ? "," : "") << m.key.weapons[i];
    o << "\t";
    for (int i = 0; i < m.nGuns; ++i)
        o << (i ? " " : "") << m.guns[i].sub << ":" << m.guns[i].firing << m.guns[i].shot;
    o << "\t";
    for (int i = 0; i < m.nLaunchers; ++i)
        o << (i ? " " : "") << m.launchers[i].sub << ":" << static_cast<int>(m.launchers[i].kind) << ":" << m.launchers[i].ammo
          << ":" << m.launchers[i].launched;
    o << "\t";
    for (int i = 0; i < m.nHits; ++i)
    {
        char h[96];
        snprintf(h, sizeof h, "%s%s:%.5f:%.1f:%d:%.2f", i ? " " : "", m.hits[i].band ? "hull" : "shield", m.hits[i].loss,
                 m.hits[i].points, m.hits[i].reported, m.hits[i].side);
        o << h;
    }
    o << "\t";
    const reticlerules::Mounts& r = g_reticleMounts;
    for (int i = 0; i < r.n; ++i)
    {
        char h[64];
        snprintf(h, sizeof h, "%s%d:%.4f:%d", i ? " " : "", r.items[i].sub, r.items[i].elapsed, r.items[i].ammo);
        o << h;
    }
    o << "\n";
    if (--g_reticleStat.left <= 0)
        g_reticleStat.file.close();
}

static void ReticleFrame(bool flying, unsigned loads)
{
    const double t0 = flclock::WallSec();
    reticlerules::HudIn in;
    reticlerules::Mounts& mounts = g_reticleMounts;
    mounts = reticlerules::Mounts();
    if (flying)
    {
        ReticleIn(in);
        reticlescreen::Read(mounts);
    }
    in.flying = flying, in.loads = loads, in.now = t0;
    reticlerules::Step(g_reticleCarry, in, mounts, g_reticle);
    if (flying)
    {
        const double ms = (flclock::WallSec() - t0) * 1000.0;
        g_reticleStat.sum += ms, g_reticleStat.max = std::max(g_reticleStat.max, ms), ++g_reticleStat.frames;
    }
    if (g_reticleStat.left > 0 && g_reticleStat.file.is_open())
        ReticleTraceLine();
}

// ---- the threat sphere's facts (core\game\screens\threat_model.h), once a frame while HUD 2 runs, beside the reticle's:
// HUD 2's pose and ship handed over (ThreatIn) with its target, the rest read by threat_screen.cpp, the events made by
// threat_rules.h (every hit report lit on its own attacker, a launch on a missile's first sight). They are
// the frame's input FrameIn::threat, recorded with it (U-D); the flight HUD's model takes its ships from them (h2_gamefill.h).
threatmodel::Model& g_threat =g_frameIn.threat;
threatrules::Carry g_threatCarry;
ThreatStat g_threatStat;

// `tick`: HUD 2's model read the game this frame (Slow: its contacts scan is the frame's memo, the facts' full read of the
// objects is free then)
static void ThreatFrame(bool flying, unsigned loads, float dt, bool tick)
{
    ULONG64 c0 = 0;
    if (g_threatStat.cycles)
        QueryThreadCycleTime(GetCurrentThread(), &c0);
    const double t0 = flclock::WallSec(); // (a held world's steps have their own clock: the cost is read off the counter)
    const long long c = flclock::CostTicks();
    threatrules::In in;
    if (flying)
    {
        ThreatIn(in);
        in.targetId = g_frameIn.targetId;
        // the reticle's falls of this frame that were hits (ReticleFrame ran first): the threats' shares of them
        const reticlemodel::Model& r = g_reticle;
        in.fallShield = r.flying && r.shield >= 0 ? 0.0f : -1.0f, in.fallHull = r.flying && r.hull >= 0 ? 0.0f : -1.0f;
        for (int i = 0; i < r.nHits && i < 2; ++i)
        {
            float& fall = r.hits[i].band ? in.fallHull : in.fallShield;
            if (r.hits[i].reported && fall >= 0 && r.hits[i].points > 0)
                fall += r.hits[i].points;
        }
        flying = threatscreen::Read(in, g_threatCarry.reportSeq, tick, loads, g_threatCarry.untaken);
    }
    in.flying = flying, in.loads = loads, in.now = t0;
    threatrules::Step(g_threatCarry, in, g_threat);
    if (flying)
    {
        const double ms = flclock::CostUs(c, flclock::CostTicks()) / 1000.0;
        g_threatStat.sum += ms, g_threatStat.max = std::max(g_threatStat.max, ms), ++g_threatStat.frames;
        ULONG64 c1 = 0;
        if (g_threatStat.cycles && c0 && QueryThreadCycleTime(GetCurrentThread(), &c1))
        {
            const double cyc = static_cast<double>(c1 - c0);
            g_threatStat.cycSum += cyc, g_threatStat.cycMax = std::max(g_threatStat.cycMax, cyc), g_threatStat.cycWall += ms;
        }
        if (!g_threatStat.loggedScanner && in.scanRange <= 0)
            g_threatStat.loggedScanner = true, Log("threat facts: the scanner's range unread (no scanner, or CEScanner not read): near = %.0f m (the stock scanner's, h2_sense.h "
                                                    "SenseRule::scanFull: the threat sphere's urgency and its size's far end)", h2::SenseRule().scanFull);
        if (!g_threatStat.loggedClosing && g_threatCarry.speedClosing)
            g_threatStat.loggedClosing = true, Log("threat facts: a missile's velocity unread: its time to impact from its closing speed");
        if (!g_threatStat.loggedGuess && g_threatCarry.speedGuess)
            g_threatStat.loggedGuess = true, Log("threat facts: a missile with no speed read: its time to impact from 150 m/s (284_ finding 14)");
    }
    if (g_threatStat.left > 0 && g_threatStat.file.is_open())
    {
        threatmodel::Frame f;
        f.t = t0, f.dt = dt, f.model = g_threat;
        g_threatStat.file << hud2state::WriteLine(f) << "\n";
        if (--g_threatStat.left <= 0)
            g_threatStat.file.close();
    }
}

void Update(float dt, const Context& c)
{
    modslots::FaultPoint(modslots::kHud, 1);
    perf::Scope ps("hud2.Update");
    const double t0 = perf::Now();
    FrameBegins();
    g_readHidden = g_gameHudOff; // (HudHidden)
    FrameIn& in = g_frameIn;
    in.dt = dt, in.ctx = c;
    GameParts(in.parts);
    in.want = g_force >= 0 ? g_force == 1 : in.parts.opt.hudStyle != 0;
    in.gameLoads = g_host->GameLoads ? g_host->GameLoads() : 0;
    // the navigation line's way: gathered and planned here, off the draw pass (h2_navread.h)
    h2nav::Step(c.space && FlightHud() && h2game::Stands(h2game::kPartTravel, "navline") ? &h2game::TravelLookOn() : nullptr, HudSec());
    FrameHost host;
    host.seconds = flclock::WallSec;
    StartOut so;
    const float stood = g_fs.t;
    const Phase phase = StepStart(host, in, g_fs, so);
    // (the flight HUD goes from a page's first frame - the frame's mode counts the window some frames later - and waits until one has gone)
    if (phase == Phase::Live && FlightHud() && RawFlight() && (PageThere() || PageLeaves()))
    {
        const int ms = in.parts.opt.hudTransition;
        g_fs.t = PageThere() && ms > 0 ? std::max(0.0f, stood - dt * 1000.0f / static_cast<float>(ms)) : 0.0f;
        g_fs.visible = g_fs.t > 0;
    }
    static FlightWatch flight; // (a base's frames too: they end one)
    if (flight.Step(so))
        g_flightSince = flclock::WallSec();
    if (so.gameLoad)
        NoticeGameLoad(), CoreForget(true), h2nav::Drop(); // (a load into the same place too: the line's way flown is another ship's)
    if (so.gameLoad || so.leftSpace) // (the flight's chat band)
        g_coreChat = HudRect{0, 0, 0, 0};
    if (phase != Phase::Live)
        h2chatfeed::Step(false); // (what others write meanwhile waits for the chat)
    if (phase == Phase::Away)
    {
        if (so.leftSpace)
            hudvis::Invalidate(); // the HUD goes with the flight (a load, a dock, the menu): drop the roots
        if (so.forget)
            NoticeForget(), CoreForget(false);
        // A cutscene shows only the subtitles: no feed is published, the chat window stays hidden. The hold lasts while the
        // cutscene's camera does after it: a docking enters the base (Mode::Docked) ~2 s before its docking camera ends, and
        // the chat window stood over those last shots (issue 12; measured 14 Nov 2026, lane cutsub, `scratch\cut_dockend*`:
        // the camera is the docking one, then 0 in the base; the letterbox amount stays 1 in the base, so it cannot say it)
        const u32 cam = fl::CurrentCamera();
        g_cutsceneChat = ChatHold(so.feed, in.want, RoomScene, g_cutsceneChat, exe::CamDocking.is(cam) || exe::CamCutscene.is(cam));
        // (a death's log page and its load page, the main menu after a quit: the flight is over, the chat window's last words showed
        // through them for seconds)
        hudvis::HoldChat(g_cutsceneChat || DockStands() || h2menus::Due());
        talk::box.core = talk::box.nnCore = false, talk::box.page = PageTalks();
        if (in.want && fl::PlayerBase())
            PublishDockedFeed();
        HotUpdate(g_m, false);
        ReticleFrame(false, in.gameLoads);
        ThreatFrame(false, in.gameLoads, dt, false);
        return;
    }
    g_cutsceneChat = false;
    hudvis::HoldChat(false);
    if (so.enteredSpace)
        g_spaceSince = flclock::WallSec(); // (the alerts arm 1.5 s later: Slow)
    if (phase == Phase::Hidden)
    {
        HotUpdate(g_m, false);
        Publish(false);
        ReticleFrame(false, in.gameLoads);
        ThreatFrame(false, in.gameLoads, dt, false);
        return;
    }
    // the keyboard form's clicks (queued by OnUiButton) and its hotspots for the host (placed there only on a change)
    HotUpdate(g_m, so.hotOn);
    Fast(dt);
    g_slow += dt;
    if (HotRefreshWanted())
        g_slow = 1;
    // what replaces a muted native element refreshes in its frame, not at the next 10 Hz tick: the target (the game's bracket and
    // label are muted while the target display is wanted) and the missiles homing on the player (MissileAlert hidden) - the maintainer:
    // "frame-perfect", 7 Nov 2026
    {
        static u32 s_target = 0; // (on a change of the game's target: the model clears its id for a target not among the contacts)
        const u32 tid = fl::TargetId();
        if (tid != s_target)
            g_slow = 1, s_target = tid;
    }
    {
        static int s_homing = 0; // (on a change of the count itself: the model may read none without the ship's kinematics)
        int homing = 0;
        if (c.space)
            for (const space::Missile& mi : space::Missiles())
                homing += mi.targetsPlayer && homing < 3;
        if (homing != s_homing)
            g_slow = 1, s_homing = homing;
    }
    {
        static bool s_bars = false; // (a scene's bars gone: the flight's panels come with what is true now, not up to a tenth of a second later)
        if (const bool bars = Letterboxed(); bars != std::exchange(s_bars, bars))
            g_slow = 1;
    }
    bool built = !g_sim.empty(); // (the debug states build the model every frame)
    bool slowRan = false;        // (Slow read the contacts: the threat facts read their objects in full on the same scan)
    if (g_slow >= 0.1f)
    {
        g_slow = 0, ++g_slowRuns;
        Slow();
        built = slowRan = true;
    }
    Simulate(g_m);
    g_fs.wakeTrig |= hud2sim::Wake(g_sim); // (a debug state's real cause wakes what it would: hud2_sim.h Wake)
    // what the live frame reads of the game
    in.built = built, in.combat = g_combat;
    in.targetId = fl::TargetId();
    in.boxUp = c.space && h2ask::Plate(in.box); // (a question of the game's over the flight, as drawn last: h2_ask.h)
    in.letterbox = Letterboxed();
    in.mouseX = fl::MouseX(), in.mouseY = fl::MouseY();
    in.screenW = fl::ScreenWidth(), in.screenH = fl::ScreenHeight();
    in.mouseFlight = fl::MouseSteers() > 0; // (the game steering by the mouse: core\game\fl.h, beside MouseFlightOn)
    in.fireKey = c.space && !c.pad && gamekeys::FirePressed(); // (its edges: read once a frame, in space with no pad, as before)
    in.flightHud = true;
    // the frame's facts for the ship, its weapons, the target and the ships round it (in.reticle, in.threat): under a window of the
    // pad's or the goal panel too (c.modal), the world runs on there and the HUD stands
    ReticleFrame(c.space && !g_fs.menuOver && !in.letterbox, in.gameLoads);
    ThreatFrame(c.space && !g_fs.menuOver && !in.letterbox, in.gameLoads, dt, slowRan);
    // The notice waits where the last frame of the flight HUD found it no room (hidden for any other reason, off, the HUD down
    // or under the bars: its time runs)
    if (StepShared(in, g_fs, g_m.notice.Up() && !in.letterbox && h2game::Stands(h2game::kPartEdges, "notice") && h2game::NoRoom("notice")).action)
        Acted(); // (the context prompts show again: h2\h2_rules.h PromptsRest)
    Publish(g_fs.active);
    h2chatfeed::Step(talk::box.core);
    g_perf.update =g_perf.update * 0.95f + static_cast<float>((perf::Now() - t0) * 1000.0) * 0.05f;
}

// In space by the raw signal, HUD 2 wanted: the frame's mode counts a change only after 3 frames and its Update runs after the UI pass, so on a load the game's
// first UI pass of space would draw its whole HUD before any hide (UI_HUD2_SKIN.md 3.1). The hide runs on that very pass.
static bool RawFlight()
{
    const uiopt::UiOptions& o = uiopt::Get();
    const bool want = g_force >= 0 ? g_force == 1 : o.hudStyle != 0;
    if (!want)
        return false;
    const gamemode::Mode m = gamemode::Detect(nullptr, nullptr);
    return m == gamemode::Mode::Space || m == gamemode::Mode::SpaceUi;
}

static hudroots::FlightGap g_gap; // (a flight's first frames, before HUD 2's own: stepped by RenderUnderHud, closed by CorePass)

static void TravelPartsOff(bool want);                 // (below)
static void MiddleNative(bool cursor, bool crosses); // (below)
// Something of ours or the game's stands over the flight that the pointer is for
static bool WindowOver() { return g_modal || h2menus::Due() || h2ask::Due() || DockDraws() || h2binds::IsOpen(); }

// Which game piece each element of the new flight HUD stands for, the ONE table of it (the pieces by hudvis's labels): while
// that element stands the piece is hidden as hudvis's own rule says, and when it does not (its look not read, or off after
// failing: h2game::Stands) the piece is the game's again, whole; the rest goes on drawing. Not in the table:
// - by the frame, not a label: the cursor and lead crosses (MiddleNative), the bracket, hats, off-screen arrows, small
//   boxes and words of the targets (TravelDrew, below), the arrival line (below), the comm feed's and the top panel's lines (TalkOn), the old picker and goal panel
//   (lbmod::drawn), the action wheel (lbmod::ChordSetNow);
// - FLvibed's own, not the game's: the speedrun timer (ClockOn), the chat line's own view (TakeTyped);
// - the game's own whatever stands: the Neural Net lines' panel, the story's and scenes' subtitles, an open NeuroNet window.
struct CarriedRow
{
    const char* piece;
    int part;        // h2game::Part whose look the element needs (-1 none)
    const char* row; // the element (h2_elements.cpp's id); null: nothing of the new HUD draws it yet - always the game's
    hudvis::Word stands = hudvis::Word::Rule, gone = hudvis::Word::Show; // the piece's word while the element stands / does not
};
static const CarriedRow kCarried[] = {
    {"gauges", -1, "arch"},
    {"cruise", h2game::kPartArch, "arch", hudvis::Word::Hide}, // (the cruise line whole, its disrupted seconds too: the arch's state slot)
    // the chat window while the player types (its rule keeps it then); gone, by that rule again: its lines are not its to show,
    // the side chat's (h2_chatfeed.h) or the subtitles'
    {"chat", h2game::kPartEdges, "typing", hudvis::Word::Hide, hudvis::Word::Rule},
    {"banner", h2game::kPartEdges, "objective", hudvis::Word::Hide},
    // the comm window whole, its head drawn by the spoken line or alone (h2game::kHeadDraw: the game's draw of it failed);
    // the lines go with it (TalkOn): drawn by the subtitles again, they hold the game's window in their panel
    {"comm", h2game::kPartEdges, "chat", hudvis::Word::Hide, hudvis::Word::Rule},
    {"comm", h2game::kPartEdges, "spoken", hudvis::Word::Hide, hudvis::Word::Rule},
    {"comm", h2game::kPartEdges, "comm", hudvis::Word::Hide, hudvis::Word::Rule},
    {"comm", h2game::kPartEdges, h2game::kHeadDraw, hudvis::Word::Hide, hudvis::Word::Rule},
    {"target", -1, "card"},
    {"contactlist", -1, "list"},
    {"status", -1, "weapons"},
    {"status", -1, "pad"},
    {"neuronet", h2game::kPartEdges, "nn"},
    // the maneuver row (keyboard and mouse; a controller's player has no row, as before): its element, and the bar's read
    {"maneuvers", h2game::kPartEdges, "maneuvers"},
    {"maneuvers", -1, h2game::kManRead},
    {"radiation", h2game::kPartEdges, "nn"},
    {"lag", h2game::kPartEdges, "nn"},
    {"missilealert", h2game::kPartEdges, "warnings"},
    {"missilealert", h2game::kPartSphere, "sphere"}, // (the warning itself; `warnings` its answer)
    {"damage", h2game::kPartSphere, "sphere"}, // (the side a hit came from: the ring's arc)
    {"tail", h2game::kPartSphere, "sphere"},   // (the ring's arc behind)
    {"hoverhelp", h2game::kPartEdges, "tooltip", hudvis::Word::Hide}, // (no root of hudvis: h2_reads.h HelpUnder, asked below)
};
static hudvis::Word RootWord(const char* piece)
{
    hudvis::Word word = hudvis::Word::Rule;
    for (const CarriedRow& c : kCarried)
    {
        if (strcmp(c.piece, piece) != 0)
            continue;
        if (!c.row || !h2game::Stands(c.part, c.row))
            return c.gone;
        word = c.stands;
    }
    return word;
}

void RenderUnderHud(void* device)
{
    const bool flight = FlightHud(), flightDown = flight && h2game::StoodDown(); // (down: no frame of it for half a second)
    hudvis::SetWord(flight ? &RootWord : nullptr);
    // the Neural Net panel's place line says what the game's arrival line says
    hudvis::SetHideArrival(!flight || h2game::Stands(h2game::kPartEdges, "nn"));
    // the game's hover help only for an intentional hover: the extras' rule, the same on the classic HUD (extras.h HoverHelp)
    extras::HoverHelp(g_ctx.space, g_fs.menuOver);
    HelpUnder(flight && !flightDown && g_ctx.space && !g_ctx.modal && !g_fs.menuOver && !pagerun::Standing() && nnwin::OpenCommand() == 0 &&
              RootWord("hoverhelp") == hudvis::Word::Hide);
    // ONE RULE for every mark of the game's: its bracket and all its words, the hats and off-screen arrows, the small boxes are off while
    // the flight HUD's own (h2_travel.h, h2_marks.h) were drawn last, every object the game marks read for them. Their element stands
    // with nothing to mark too: no frame of the game's as a target is taken. Under a menu nothing is drawn anew: what was drawn last still says it
    // (off in the gap before HUD 2's first frame of a flight too, with the crosshair and the subtitles' own look: hud2_roots.h FlightGap)
    const double now = flclock::WallSec();
    const bool raw = RawFlight(), up = flight && !flightDown;
    const bool gap = g_gap.Step(up && raw, up && gamemode::Detect(nullptr, nullptr) == gamemode::Mode::Cutscene, now);
    const bool marked = g_gap.MarksOff(now) || (flight && !flightDown && h2game::TravelDrew() && SpotsRead() && (g_fs.menuOver || (g_fs.active && g_ctx.space)));
    hudvis::HoldMarks(g_gap.scene);
    hudvis::SetTargetForm(marked);
    TravelPartsOff(marked);
    hudvis::SetMarksOff(marked);
    // (the crosshair is drawn in this very pass, the pointer from the flight's first frame on; Render says the frame's own word after it, but
    // not before the frame's mode has counted: a flight over by then gives both back here)
    static bool s_gapPointer = false;
    if (gap)
        s_gapPointer = true, MiddleNative(!WindowOver(), true);
    else if (s_gapPointer && !raw)
        s_gapPointer = false, MiddleNative(false, false);
    subsbox::board.held = gap, subsbox::board.out = hudrows::g.skinMotion == 0 ? h2::kTalkOutS : 0.0f;
    // (a flight's end by a death counts as the menu's mode, before its log stands and under it: no flight's hide has the arrival line there, and it was
    // typed anew over the wreck and beside the log)
    hudvis::HoldLines(DockStands() && h2dock::OverScene(), flight && !fl::PlayerBase() && gamemode::Detect(nullptr, nullptr) == gamemode::Mode::Menu);
    hudvis::CarryBanner(DockStands() && fl::PlayerBase() && RootWord("banner") == hudvis::Word::Hide);
    // (the filter of the list as it is seen, so the keys step through it: awake in calm, or with the pad's picker open, it shows all there is
    // for that long; else the player's own; none picked: the game's first, its hostiles and the target)
    lbmod::PickerView pick;
    const bool all = h2::CalmWakes(g_coreModel) || (lbmod::view.picker && lbmod::view.picker(pick));
    hudvis::SetListFilter(all ? h2::kFilterAll : g_m.list ? g_m.listFilter : h2::kFilterImportant);
    hudvis::Apply(!flightDown && (g_fs.active || raw));
}

bool Active() { return g_fs.active; }

void SetMenuOver(bool on, bool gameHudOff)
{
    if (on != g_fs.menuOver && !gameHudOff && !g_gameHudOff)
        Log("hud2: %s", on ? "a modal menu over the flight: the flight HUD hidden under its scrim" : "the modal menu closed: the flight HUD back");
    if (gameHudOff != g_gameHudOff)
        Log("hud2: %s", gameHudOff ? "the game's HUD option is off (option 10 = 0: HUDless): HUD 2 hidden" : "the game's HUD option is on again: HUD 2 back");
    g_gameHudOff = gameHudOff, g_modal = on;
    g_fs.menuOver = on || gameHudOff;
    hudvis::SetMenuOver(on); // (the game's roots: as before; with its HUD option off the game draws none of them itself)
}

bool MenuOver() { return g_fs.menuOver; }

// The place under the new HUD's top right column, gone to as its panels go to theirs (h2\h2_grow.h Frame::Grow: the one glide; at once
// with the motion reduced or off, and the first time or after a while): a drawer or a notice that comes or goes there makes nothing jump
static void GlideAnchor(float& right, float& bottom)
{
    static float at[2] = {};
    static double last = -1e300;
    const double now = HudSec(), dt = now - last;
    const bool moves = hudrows::g.skinMotion == 0 && dt > 0 && dt < 1;
    const float share = uiease::GlideShare(static_cast<float>(dt)), to[2] = {right, bottom};
    for (int k = 0; k < 2; ++k)
    {
        at[k] += (to[k] - at[k]) * share;
        if (!moves || fabsf(to[k] - at[k]) < 0.5f)
            at[k] = to[k];
    }
    last = now, right = roundf(at[0]), bottom = roundf(at[1]);
}

bool TargetCardAnchor(float& right, float& bottom)
{
    if (!g_fs.visible || g_fs.t < 0.5f || g_fs.menuOver)
        return false;
    // (under what it drew in the top right column, else in its corner: the gap its panels keep from the screen's edges)
    const float W = static_cast<float>(fl::ScreenWidth()), H = static_cast<float>(fl::ScreenHeight());
    float gap = 0;
    if (!h2game::EdgeGap(H, gap))
        return false;
    right = W - gap, bottom = gap;
    bool any = false;
    for (const char* row : {"card", "nearest", "ownship", "notice"})
    {
        h2game::Box b;
        if (!CoreRow(row, b))
            continue;
        right = any ? std::max(right, b.x1 * W) : b.x1 * W;
        bottom = any ? std::max(bottom, b.y1 * H) : b.y1 * H;
        any = true;
    }
    bottom += 0.012f * H;
    GlideAnchor(right, bottom);
    return true;
}

float RingRadius() { return hud2measure::RingOf(MeasureIn()); } // (no ring drawn: the size the aim is picked by)

std::vector<surfacerange::Range> g_ranges; // this frame's surface ranges (Render: hud2_data.cpp Ranges), by id

// The game's bracket hats and off-screen arrows (hudvis.h SetPartsOff) off while the flight HUD's travel marks draw, put
// back as they were (the TEST ONLY `hudoff` verb's choice) when they do not; called only on a change.
static void TravelPartsOff(bool want)
{
    static bool s_on = false;
    static u32 s_before = 0;
    if (want == s_on)
        return;
    s_on = want;
    if (want)
        s_before = hudvis::PartsOff(), hudvis::SetPartsOff(s_before | partsoff::kHats | partsoff::kArrows);
    else
        hudvis::SetPartsOff(s_before);
}

static void CorePass(void* device, int sw, int sh); // (below)

// HUD 2's middle (h2_middle: its own cursor and lead marks) draws in the game's place: the game's cursor arrow (with the skin's
// reticle, which draws only while no other source hides it: skinover.cpp) and its lead crosses (hudvis::SetLeadCrossesOff:
// its aim snap stays the game's) hidden while it draws its cursor (h2game::MiddleDrew), given back the
// frame it does not (a menu over, out of space, the core or the middle off, the frame refused, the aim's place unknown) and
// in the one give-back list (hud2_entry.cpp GiveBack). Asked each frame against the states themselves, so a give-back made
// elsewhere is asked again the next frame it draws.
static void MiddleNative(bool cursor, bool crosses)
{
    if (cursor != ((hostcalls::g_cursorHide & hostcalls::kCursorHideMiddle) != 0))
        hostcalls::CursorHide(hostcalls::kCursorHideMiddle, cursor);
    hudvis::SetLeadCrossesOff(crosses); // (refused: logged once there, never tried again)
}
// The frame's word for MiddleNative, kept at every return of Render
struct MiddleGate
{
    bool cursor = false, crosses = false;
    ~MiddleGate() { MiddleNative(cursor, crosses); }
};

void Render(void* device)
{
    perf::Scope ps("hud2.Render");
    MiddleGate middleGate; // (set below where the core draws in flight with a middle look)
    static bool s_flew = false; // the flight HUD had the last frame
    const bool flew = std::exchange(s_flew, false);
    // (nor does the game's cursor stand in for ours between a page that goes and the flight HUD)
    if ((g_gap.Open(flclock::WallSec()) && !WindowOver()) || LastLeaves())
        middleGate.cursor = middleGate.crosses = true;
    // (a menu comes on a pad: no pointer in its first frame, the pad's own word on it comes with the next: padbases.cpp ApplyCursorHidden)
    else if (flew && (g_modal || h2menus::Due()) && !g_m.kbm)
        middleGate.cursor = true;
    g_typed = false; // (likewise)
    g_perf.drawn = 0;
    if (!g_fs.visible || !device || g_modal || h2menus::Due()) // (a menu's frame is SubsPass's, after a death too: none counts as over a flight then; hidden, its marked rows stand: RowsOnly)
        return;
    // out of flight by the raw signal: the frame's mode counts a change only after 3 frames, and the flight HUD drew 3 frames over a base, a menu or a
    // dock's scene (the maintainer: "frame-perfect", 7 Nov 2026). Drawing only: the state follows the frame's mode as before, the game's HUD stays hidden.
    {
        const gamemode::Mode raw = gamemode::Detect(nullptr, nullptr);
        if (raw != gamemode::Mode::Space && raw != gamemode::Mode::SpaceUi)
            return;
    }
    const double t0 = perf::Now();
    render::SetDevice(device);
    int sw = 0, sh = 0;
    if (!render::ScreenSize(sw, sh) || sh < 100)
        return;
    // the frame's surface ranges, the one reader (hud2_data.cpp Ranges): the card's and the rows' texts of this frame;
    // the target and the waypoints on the screen at this moment (the caret trailed the ship by a frame from the frame's start: motion p2l)
    if (g_sim.empty())
        Ranges(g_m, g_threat, g_ranges), ProjectTarget(g_m), ProjectWaypoints(g_m);
    else
        g_ranges.clear();
    if (DockDraws() || h2binds::IsOpen()) // (a Neural Net window's page stands in flight in the window's place: its frame is DockPass's, one draw a frame; the bindings screen's: SubsPass's)
        return;
    CorePass(device, sw, sh);
    s_flew = true;
    modslots::FaultPoint(modslots::kHud, 2); // (a fault in the flight HUD's drawing, with the frame drawn)
    // (its cursor drawn this frame: h2_game.h; the mouse on a question's box or a window over the flight: the game's, over it, and no cross of its own)
    const float mx = static_cast<float>(fl::MouseX()), my = static_cast<float>(fl::MouseY());
    const bool onWindow = h2menus::Over(mx, my);
    middleGate.crosses = g_gap.Open(flclock::WallSec()) || (g_reticle.flying && (h2game::MiddleDrew() || h2game::Waits() || onWindow)); // (its frame on its way from the worker: ours comes with it)
    middleGate.cursor = middleGate.crosses && !(g_m.kbm && (onWindow || h2ask::Over(mx, my)));
    g_typed = h2game::TypingDrew();
    g_perf.drawn = 1;
    g_perf.render = g_perf.render * 0.95f + static_cast<float>((perf::Now() - t0) * 1000.0) * 0.05f;
}

// ---- the flight HUD (plan_050 unit 5): every flight frame its model filled from the game (h2_reads.h) and
// drawn by HUD 2's new renderer through the game's device (h2_game.h); the list's rows are the keyboard form's row hotspots
// (hud2_click.cpp), whose clicks leave through the action boundary (CoreClick). What it hides of the
// game's HUD, what it gives back and what stays the game's: kCarried (RenderUnderHud).
std::string g_coreWhy;

// the mouse's spots the new renderer's boxes fill: which of their kind, the first slot (hud2_impl.h), how many
struct CoreSlots
{
    h2::ActionKind kind;
    int first, n;
};
static constexpr CoreSlots kCoreSlots[] = {{h2::ActionKind::Target, kHotRow, 10}, {h2::ActionKind::Maneuver, kHotMan, 5}, {h2::ActionKind::Filter, kHotFilter, 5},
                                           {h2::ActionKind::NnWindow, kHotNn, kHotNnCount}, {h2::ActionKind::Arrow, kHotArrow, kHotArrowCount},
                                           {h2::ActionKind::Panel, kHotPanel, kHotPanelCount}};

// A frame of HUD 2 drawn (`drawn`: h2game::Draw's answer): the subtitles' board it was filled from told when its element drew
// them (core\ui\subsbox.h: a line HUD 2 drew on the board it came on is HUD 2's to its end; fails closed on any refusal)
static void SubsDrawn(bool drawn)
{
    if (const uint32_t served = SubsServed(); served && drawn && h2game::SubsDrew())
        subsbox::Drew(subsbox::board, served);
}
// The frame the subtitles' alone, as under a scene's bars: a flight's first frames, before its HUD
static void LinesAlone()
{
    h2::Given given = g_coreModel.given;
    given.bars = true, given.fade = 1;
    h2::Model only;
    only.subs = std::move(g_coreModel.subs), only.own.shipKey = g_coreModel.own.shipKey;
    g_coreModel = std::move(only), g_coreModel.given = given;
}
static void CorePass(void* device, int sw, int sh)
{
    perf::Scope ps("hud2.core");
    bool crosses = false; // (a scene's line on its way out: the flight's HUD comes after it)
    {
        perf::Scope pf("hud2.core.fill"); // (the game's reads and the model; h2_game.cpp Draw times its build, make and device)
        CoreFrame();
        if (crosses = g_gap.Open(flclock::WallSec()) && h2subsfill::Crosses(subsbox::board, g_coreModel); crosses) // (in a flight's first frames alone)
            LinesAlone();
        h2menus::Frame(g_coreModel, g_frameIn.ctx.pad); // (the one that stands over the flight; any other never comes here: Render)
        h2ask::Frame(g_coreModel, g_frameIn.ctx.pad);
        h2letters::Frame(g_coreModel, g_frameIn.ctx.pad); // (the pad's keyboard: over what it types into)
        h2game::ModFrames(g_coreModel);
    }
    const bool drawn = h2game::Draw(device, sw, sh, g_coreModel, g_coreWhy);
    SubsDrawn(drawn);
    if (drawn && !crosses)
        g_gap.Drew(g_coreModel.given.bars, Letterboxed(), h2game::TravelDrew() && SpotsRead());
    const Context& c = g_frameIn.ctx;
    HostHotStart(g_m.kbm && c.space && !c.modal && g_fs.t > 0.5f);
    h2menus::Drawn();
    for (size_t i = 0; i < h2menus::Panels().size() && i < static_cast<size_t>(kHotWindowCount); ++i)
    {
        const h2game::Box& b = h2menus::Panels()[i];
        HostHotRect(kHotWindow + static_cast<int>(i), b.x0, b.y0, b.x1, b.y1);
    }
    h2ask::Drawn(true), h2letters::Drawn();
    g_coreListRows = 0;
    for (const CoreSlots& s : kCoreSlots)
    {
        h2game::Box b[10];
        for (int i = 0, n = h2game::Boxes(s.kind, b, s.n); i < n; ++i)
        {
            if (const float cx = (b[i].x0 + b[i].x1) / 2, cy = (b[i].y0 + b[i].y1) / 2; // (one under a window over the flight is none; nor one
                !h2menus::Over(cx, cy) && std::none_of(modwindows::Panels().begin(), modwindows::Panels().end(), [&](const modwindows::Panel& p) { // in a mod's panel we frame: not seen there
                    return p.takes && p.shows && cx >= p.x0 && cx < p.x1 && cy >= p.y0 && cy < p.y1;
                }))
                HostHotRect(s.first + i, b[i].x0, b[i].y0, b[i].x1, b[i].y1);
            if (s.kind == h2::ActionKind::Target && g_m.list) // (the filter's own rows: the list holds the enemies too)
                g_coreListRows += std::any_of(g_m.threats, g_m.threats + g_m.nThreats, [&](const Model::Threat& t) { return t.id && t.id == b[i].subject; });
        }
    }
}

// The in-world list (h2_game.cpp WorldPass), before this frame's CorePass, in flight with the new flight HUD standing; under a
// modal menu core does not call it
void WorldDone(void* device)
{
    if (device && FlightHud() && !h2game::StoodDown() && !g_fs.menuOver && !DockDraws() && !h2binds::IsOpen())
    {
        perf::Scope ps("hud2.core.world");
        h2game::WorldPass(device);
    }
}

// The docked pages: h2_dock.h
bool DockStands() { return FlightHud() && h2dock::Wanted(); }
static void DockFrame()
{
    CoreFrame();
    if (fl::PlayerBase() && !h2menus::Due()) // (a caught window over the room's page: a pop-up in its frame; over the flight it is CorePass's)
        h2menus::Frame(g_coreModel, views::DevicePad());
    h2binds::Frame(g_coreModel, views::DevicePad()), h2ask::Frame(g_coreModel, views::DevicePad());
    if (!g_coreModel.windows.empty()) // (none: no page to draw, h2dock::Pass)
        h2letters::Frame(g_coreModel, views::DevicePad()), h2game::ModFrames(g_coreModel);
}
bool DockPass(void* device)
{
    if (!DockDraws())
        return SubsDrawn(false), false;
    h2binds::Ground(device);
    const bool drawn = h2dock::Pass(device, DockFrame, g_coreModel, g_coreWhy);
    if (drawn)
        g_dockAt = coreframe::g_frame, talk::box.page = PageTalks(); // (told in its first frame already: the subtitles, drawn after it, put no line of theirs over it)
    SubsDrawn(drawn); // (the page's frame carries the subtitles too)
    if (drawn && fl::PlayerBase())
        h2menus::Drawn();
    h2binds::Drawn(), h2ask::Drawn(false), h2letters::Drawn();
    return drawn;
}

// (the owner, 12 Dec 19:00 "With the new HUD": the new subtitles only with the new flight HUD; the docked overlay's place in
// the frame, every mode: coreframe.cpp OnRenderOverlay -> hud2_entry.cpp Strip)
void SubsPass(void* device)
{
    // (with no line: HUD 2's frame for this place made once, ahead of its first line - a line takes the look that is ready as
    // it comes, core\ui\subsbox.h; the frame stands for the place, its screen and its house: Frame::MadeFor. Made again after
    // a page's frame or HUD 2 given back: h2game::Standing false)
    static uint64_t readyFor = 0; // (the place it was made for: mode, width, height packed - any of them changed, made again)
    const subsbox::Board& b = subsbox::board;
    if (DockDraws())
        readyFor = 0;
    const bool ask = h2ask::Due() || h2menus::Due() || h2binds::IsOpen() || h2letters::Due() || h2game::WindowsLeave(); // (or the last of them goes) (a question or a menu of the game's, or the bindings screen, stands where no other pass draws it: the menus, a room, the pause menu's)
    if (!device || !FlightHud() || (b.drew == b.serial && !ask) || DockDraws())
        return; // (a pass drew this board already: CorePass in flight; or a page stands: DockPass's frame, the subtitles with it)
    const gamemode::Mode raw = gamemode::Detect(nullptr, nullptr);
    const bool flight = raw == gamemode::Mode::Space || raw == gamemode::Mode::SpaceUi;
    // (`first`: the flight's first frames, before the frame's mode has counted: no CorePass runs yet, and a scene's line runs on, beside a window that goes too)
    const bool under = (ask && (g_modal || h2menus::Due())) || h2binds::IsOpen(); // (a menu or the bindings screen stands over it)
    const bool first = flight && !under && !g_ctx.space && !g_ctx.spaceUi && g_gap.Open(flclock::WallSec());
    if (flight && !first && !h2binds::IsOpen() && !skinrules::OverFlight({ask, g_modal, h2menus::Due(), g_fs.visible, h2game::WindowsLeave()}))
        return; // (flight is CorePass's: one that did not draw them leaves the module's own look; paused under a menu it draws nothing, nor under the bindings screen, nor until it is back)
    perf::Scope ps("hud2.core.subs");
    int sw = 0, sh = 0;
    render::SetDevice(device);
    if (!render::ScreenSize(sw, sh) || sh < 100)
        return;
    const uint64_t place = static_cast<uint64_t>(raw) << 48 ^ static_cast<uint64_t>(sw) << 24 ^ static_cast<uint64_t>(sh);
    if (b.lines.empty() && !ask && readyFor == place && h2game::Standing())
        return; // (none to draw, the frame ready)
    CoreFrame();
    if (flight) // (the paused flight's question alone, in the flight's own frame: as under its bars, so nothing is made again when it closes)
    {
        if (!first)
            g_coreModel.subs = h2::Subs(), g_coreModel.own.shipKey = {};
        LinesAlone();
    }
    g_coreModel.windows.clear(); // (a docked page stands only by DockPass; what stands here: the next line)
    h2menus::Frame(g_coreModel, views::DevicePad()), h2binds::Frame(g_coreModel, views::DevicePad()), h2ask::Frame(g_coreModel, views::DevicePad()); // (a question stands over its menu)
    h2letters::Frame(g_coreModel, views::DevicePad());
    h2game::ModFrames(g_coreModel); // (last: the others keep their places by their number)
    h2binds::Ground(device);
    const bool drawn = h2game::Draw(device, sw, sh, g_coreModel, g_coreWhy);
    SubsDrawn(drawn);
    h2menus::Drawn(), h2binds::Drawn(), h2ask::Drawn(false), h2letters::Drawn();
    readyFor = drawn || h2game::Standing() ? place : 0;
}

bool CoreClick(int slot)
{
    for (const CoreSlots& s : kCoreSlots)
        if (slot >= s.first && slot < s.first + s.n)
            return h2game::Click(g_coreModel, s.kind, slot - s.first), true; // (its answer logged there and kept for `hud2 core status`)
    return false;
}

static void CoreOff()
{
    talk::box.core = talk::box.nnCore = talk::box.page = runclock::box.core = g_typed = false;
    talk::box.shows = 0;
    MiddleNative(false, false);
    h2game::GiveBack(render::Device());
    g_coreModel = h2::Model(), g_coreWhy.clear(), CoreForget(true); // (what others write while it is off: h2_chatfeed.h Step, by its own time)
    g_coreChat = HudRect{0, 0, 0, 0}, g_coreListRows = 0;
}

// The size steps the HoloHUD lays out in flight (h2::SizesFor, the rule's floor: the game hands no given.floor, h2_gamefill.h): a step on
// another's unit is that step on this screen (800x600: Small and Large on Normal's; 1024x768: Small on Normal's; round 6's measure).
int SizeSameAs(int preset, float W, float H)
{
    if (!(W > 0 && H > 0) || preset < hudsize::Small || preset > hudsize::Large)
        return 0;
    h2::SizeChoice c[h2::kSizeSteps];
    h2::SizesFor(W, H, 0, h2::kInFlight, c);
    const int same = c[h2gamefill::HudSizeOf(preset)].same;
    return same >= 0 && same < h2::kSizeSteps ? hudsize::Small + same : 0;
}

// (The draw kit and the icons are core's: coreframe's OnDeviceLost and Stop, whichever interface.) The bus gets the layout at once: the subtitles and the
// prompt bar place for the game's HUD now, not when HUD 2's last layout ages out.
void GiveBack()
{
    hud2rec::Stop("stopped: HUD 2 gave its things back");
    SetMenuOver(false, false);
    hudvis::SetTargetForm(false);
    hudvis::SetWord(nullptr);
    g_gap = {}, subsbox::board.held = false, hudvis::HoldMarks(false);
    hudvis::HoldChat(false), hudvis::HoldLines(false, false), hudvis::CarryBanner(false);
    hudvis::Invalidate();
    HotGiveBack();
    Publish(false);
    ClearAlerts(g_m);
    g_m.notice.Clear(), NoticeForget();
    g_fs.active = g_fs.visible = g_fs.wasInSpace = g_fs.entrySeen = false;
    g_fs.t = 0;
    g_fs.cursorEligible = g_fs.promptAction = false;
    g_fs.wakeTrig = 0;
    CoreOff(); // (the flight HUD's frame and its device resources)
}
} // namespace hud2
