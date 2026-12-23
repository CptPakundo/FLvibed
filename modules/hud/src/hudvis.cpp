// The native HUD switch: hides and restores the game's flight HUD panels by their root controls while HUD 2 shows.
#include "hudvis.h"

#include "game/contactlist.h"
#include "game/fl.h"
#include "game/gamemode.h"
#include "flexe.h"
#include "game/hostcalls.h"
#include "game/hudinfo.h"
#include "game/indicators.h"
#include "ui/hud2_roots.h"
#include "hudparts_off.h"
#include "log.h"
#include "pages/pagerun.h"
#include "safemem.h"
#include "ui/winplates.h"
#include "ui/ui.h"

#include <algorithm>
#include <sstream>
#include <vector>

namespace hudvis
{
constexpr u32 kParent = 0x04, kChild = 0x0C, kSibling = 0x08, kName = 0x18, kState = 0x6C;

struct Root
{
    const char* child; // the named control the root is found through
    const char* label; // for the status line
    // while this returns true the root stays shown (restored for that time): a native line HUD 2 does not show in full,
    // a window the game opens inside the root
    bool (*keep)(const struct Root&) = nullptr;
    bool self = false; // the named control itself (a child), not its top-level parent
    uintptr_t ctl = 0; // the cached root, 0 = not found
    u32 vtable = 0;
    char name[33] = {};
    bool hidden = false; // the switch cleared its bits
    u8 saved = 0;        // the visible bits the game wanted (restored on the way back)
    u32 rewrites = 0;    // frames the game had shown it again (the per-frame re-hide)
    uintptr_t aux[8] = {}; // controls under the root its keep() reads (cached with the root)
    int nAux = 0;
    uintptr_t art[8] = {}; // the art of a root kept for a window under it (the registry's KeepNoArt)
    int nArt = 0;
    bool artHidden = false;
    DWORD seenAt = 0;      // the game last showed it (an alert: AlertSeen)
};

// The cruise line "Cruise Disrupted - n" (the seconds until the cruise engine can charge again) carries what HUD 2's
// 3 s alert card does not: it stays native for as long as the engine's charge clock is negative (sampled once a tick).
static bool CruiseDisruptedNow(const Root&)
{
    static bool cache = false;
    static DWORD at = 0;
    const DWORD now = flclock::WallMs();
    if (now != at) // (once a tick, about a frame: at 10 Hz the line came and went up to 6 frames late - "frame-perfect", the maintainer, 7 Nov 2026)
        at = now, cache = hudinfo::CruiseDisrupted(1.0e6f);
    return cache;
}

// The NeuroNet windows (the nav map, inventory, mission log, player info, help) are children of the NeuroNet box's
// switch buttons (NNNavmapButton > NeuroNetNavMap ..., verified 25 Oct 2026): hiding NN_MainButton hid an opened map
// too. A window is open while its switch button (NN<name>Button, not ...ButtonRoot) is shown (bit 1): the root then
// stays shown - the NeuroNet box with the window - until it closes. Five cached reads a frame. A button no longer under
// the root is a stale pointer: a save load rebuilds the HUD, and with the new root at the old one's address the root
// passes Valid while its buttons' blocks hold anything, a set bit 1 among it - the classic NeuroNet
// box beside HUD 2 after a load (not reproduced in 44 harness loads; the line below names the button if it comes back).
// A real switch shown with no window draws its own icon (0x45CA00): one icon above the target card after a load from the
// pause menu, shown by FLvibed's bar button through an address the new switch had taken (fixed in uibtn.cpp, audit 282_).
// A closing window keeps the box too: its slides step only in the box's visible update (0x45C8C0), and its switch, whose
// icon HideClosingIcon hides, no longer shows.
constexpr u32 kOpenSwitch = 0x3A8, kClosingSwitch = 0x50C; // NN_MainButton: the open window's switch; the closing one's, until its last slide ends

// The switch button of the window that is closing, when it is one of the box's cached switches; 0 none.
static uintptr_t ClosingSwitch(const Root& r)
{
    u32 c = 0;
    if (!safemem::Read(r.ctl + kClosingSwitch, &c, 4) || !c)
        return 0;
    for (int i = 0; i < r.nAux; ++i)
        if (r.aux[i] == c)
            return c;
    return 0;
}

static bool NeuroNetWindowOpen(const Root& r)
{
    static uintptr_t logged = 0;
    for (int i = 0; i < r.nAux; ++i)
    {
        u8 st = 0;
        u32 parent = 0;
        if (safemem::Read(r.aux[i] + kParent, &parent, 4) && parent == r.ctl &&
            safemem::Read(r.aux[i] + kState, &st, 1) && (st & 2))
        {
            if (logged != r.aux[i])
            {
                char n[33] = {};
                safemem::Read(r.aux[i] + kName, n, 32);
                Log("hudvis: the NeuroNet box stays shown: %s is open (state %02X)", n, st);
                logged = r.aux[i];
            }
            return true;
        }
    }
    if (ClosingSwitch(r))
        return true;
    logged = 0;
    return false;
}

// The switch buttons under the NeuroNet root (direct children named NN...Button), and its art: the box's background and the five
// icon buttons (NN...ButtonRoot). A window hangs under its switch button, so those are never touched.
static void FindNeuroNetButtons(Root& r)
{
    r.nAux = 0;
    r.nArt = 0;
    u32 c = 0;
    safemem::Read(r.ctl + kChild, &c, 4);
    for (int guard = 0; c && guard < 32 && r.nAux < 8; ++guard)
    {
        char n[33] = {};
        if (safemem::Read(c + kName, n, 32))
        {
            if (hudroots::NNSwitchName(n))
                r.aux[r.nAux++] = c;
            else if (r.nArt < 8 && hudroots::NNArtName(n))
                r.art[r.nArt++] = c;
        }
        if (!safemem::Read(c + kSibling, &c, 4))
            break;
    }
}

// The cached buttons are still the box's: each under the root with its kind's name. A load from the pause menu builds the new box
// in the old one's blocks, the root itself at its old address too (its vtable and name pass Valid), so the cached addresses
// can hold the new box's other children: a cached switch read "NNNavmapButtonRoot is open" (instance 12, 21 Nov 2026), which
// kept the box with its real art shown. Eleven guarded reads a frame; a mismatch finds the buttons again at once.
static bool NeuroNetCacheHolds(const Root& r)
{
    char n[33] = {};
    u32 parent = 0;
    for (int i = 0; i < r.nAux; ++i)
        if (!safemem::Read(r.aux[i] + kParent, &parent, 4) || parent != r.ctl || !safemem::Read(r.aux[i] + kName, n, 32) ||
            !hudroots::NNSwitchName(n))
            return false;
    for (int i = 0; i < r.nArt; ++i)
        if (!safemem::Read(r.art[i] + kParent, &parent, 4) || parent != r.ctl || !safemem::Read(r.art[i] + kName, n, 32) ||
            !hudroots::NNArtName(n))
            return false;
    return true;
}

// The chat window (MsgWin) stays shown while the player types into it (ui::ChatInputShown), unless S2's switch says
// otherwise (hudroots::ChatKept; off by default).
static bool g_chatHideTyping = false;
void SetChatHideTyping(bool on) { g_chatHideTyping = on; }
bool ChatHideTyping() { return g_chatHideTyping; }

static bool ChatInputOpen(const Root&) { return hudroots::ChatKept(ui::ChatInputShown(), g_chatHideTyping); }

// (The game's hover help, the mouse-over label Rollover and box ToolTip, is not a root of this switch: the extras' rule hides it on both interfaces,
// modules\hud\src\extras\extras.h HoverHelp.)

// A modal menu over the flight (SetMenuOver): every flight root hidden (the menus' mouse-over label / box are not roots: the game's)
static bool g_menuOver = false;
static u32 g_menuFrames = 0;
void SetMenuOver(bool on) { g_menuOver = on; }
static Word (*g_word)(const char* label) = nullptr; // (SetWord)
void SetWord(Word (*word)(const char* label)) { g_word = word; }
// The comm window under a HUD 2 page (a NeuroNet page or a base page) goes as under a modal menu: the page's holes for the
// game's icons and text let the speaker's head through where HUD 2's slot puts it (GitHub issue 89, INVENTORY's first
// row); the subtitles' panel, drawn over the page, still names the speaker and shows the line
static bool CommKept(const Root&) { return hudroots::CommKept(pagerun::Standing()); }

static Root g_roots[] = {
    {"ManeuverButton0", "maneuvers"},
    {"NNNavmapButtonRoot", "neuronet", NeuroNetWindowOpen},
    {"TargetCloseButton", "target"},
    {"AllFilterButton", "contactlist"},
    {"HudRepairButton", "status"},
    {"HUD_Core", "gauges"},
    // the cruise engine's line under the reticle ("CRUISE ENGINE CHARGING - WEAPONS OFFLINE - n%" while it charges):
    // its own top-level control HUD_CruiseProgress, which draws its text child itself (0x4D5EB0)
    {"HUD_CruiseProgress", "cruise", CruiseDisruptedNow},
    // the chat window: HUD 2's side chat shows its lines, what is said (core\ui\talk.h) and what is written (h2_chatfeed.h: the
    // game's own chat log); the window itself returns with the game's HUD, and while the player types where HUD 2's typing box
    // does not stand (hud2.cpp kCarried)
    {"MsgWin", "chat", ChatInputOpen},
    // the game's damage arcs (~0.22 H around the reticle; the round 3 critique: they compete with the ring): HUD 2 shows a
    // hit's side itself (the amber flash at 0.13 H from the same hit, host v12 PlayerHit)
    {"HUD_DamageIndicator", "damage"},
    // the game's red missile warning (Targetable_Objects > MissileAlert, blinking at the classic target panel's corner -
    // over HUD 2's card, the known bug): HUD 2's MISSILE INCOMING card and the ring's chevrons carry it. Only this child:
    // its parent draws the brackets and arrows (kept native)
    {"MissileAlert", "missilealert", nullptr, true},
    // the other three alerts of the same parent (UI_HUD2_SKIN.md 6.8), each with its home: the nav's amber line, the ring's tail mark, the
    // nav's small word. While they are hidden the game goes on showing them, and each frame's re-hide reads that: AlertSeen
    {"RadiationAlert", "radiation", nullptr, true},
    {"TrailAlert", "tail", nullptr, true},
    {"LagAlert", "lag", nullptr, true},
    // the game's comm window (HUD_Receiver: the portrait, its outline, the caption), found by its generic icon's button, its
    // child from the HUD's making on (docs\game\hud.md; the caption comes with the first window): the old HUD 2 keeps it, only a
    // modal menu over the flight hides it - its pieces stood bare around the pause menu with no plate - and a page (CommKept);
    // the new flight HUD hides it whole (SetWord) and draws the head itself. Hidden, it ticks on: voice and head
    {"LowEndCommButton", "comm", CommKept},
};
static DWORD g_lastFind = 0, g_lastNameCheck = 0;
static u32 g_finds = 0, g_drops = 0;

// The game's lines that stand for a moment, one control per showing, deleted when done, its address in a cell of the game's:
// - the system arrival line (NN_ArrivalText): hidden only when HUD 2 says it shows the same line (SetHideArrival) - its "...,
//   Liberty Space." and its showing at a launch are not in HUD 2's place line;
// - the objective banner (MissionObjectiveWindow): hidden on the word Hide for "banner" (SetWord), by bit 1 alone: bit 0 keeps
//   its update, which times and deletes it (docs\game\ui.md "What a hidden root loses").
struct Passing
{
    hk::Sym& cell;
    u8 bits;           // the state bits cleared to hide it
    uintptr_t ctl = 0; // the instance last hidden
    u8 saved = 0;
    u32 hides = 0;
};
static Passing g_arrival{exe::ArrivalText, 3}, g_banner{exe::ObjectiveBanner, 2};
static bool g_hideArrival = false; // SetHideArrival
static bool g_holdBanner = false, g_holdArrival = false; // HoldLines
static bool g_carryBanner = false;                       // CarryBanner

static bool ReadState(uintptr_t ctl, u8& state) { return safemem::Read(ctl + kState, &state, 1); }

static bool WriteState(uintptr_t ctl, u8 state)
{
    __try
    {
        *reinterpret_cast<volatile u8*>(ctl + kState) = state;
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

// The cached root is still the control it was: its vtable (and, when `name`, its name) unchanged.
static bool Valid(const Root& r, bool name)
{
    if (!r.ctl)
        return false;
    u32 vt = 0;
    if (!safemem::Read(r.ctl, &vt, 4) || vt != r.vtable)
        return false;
    if (name)
    {
        char n[33] = {};
        if (!safemem::Read(r.ctl + kName, n, 32) || strcmp(n, r.name) != 0)
            return false;
    }
    return true;
}

static void Drop(Root& r)
{
    r.ctl = 0, r.vtable = 0, r.hidden = false, r.name[0] = 0, r.nAux = 0, r.nArt = 0, r.artHidden = false;
    ++g_drops;
}

static void Find(Root& r)
{
    uintptr_t c = ui::FindControl(r.child);
    for (int guard = 0; c && guard < 16 && !r.self; ++guard)
    {
        u32 parent = 0;
        if (!safemem::Read(c + kParent, &parent, 4))
            return;
        if (!parent)
            break;
        c = parent;
    }
    if (!c || !safemem::Read(c, &r.vtable, 4) || !safemem::Read(c + kName, r.name, 32))
        return;
    r.name[32] = 0;
    r.ctl = c;
    r.hidden = false;
    r.nAux = 0, r.nArt = 0, r.artHidden = false;
    if (r.keep == NeuroNetWindowOpen)
        FindNeuroNetButtons(r);
    ++g_finds;
}

// The cached art control is still the box's art (under the root, an art name: NeuroNetCacheHolds' rule for one).
static bool ArtHolds(const Root& r, uintptr_t c)
{
    u32 parent = 0;
    char n[33] = {};
    return safemem::Read(c + kParent, &parent, 4) && parent == r.ctl && safemem::Read(c + kName, n, 32) && hudroots::NNArtName(n);
}

// A kept root's art, hidden by bit 1 alone, every frame: the game shows it again by itself, and bit 0 carries the box's update.
static void HideKeptArt(Root& r)
{
    for (int i = 0; i < r.nArt; ++i)
    {
        u8 st = 0;
        if (ArtHolds(r, r.art[i]) && ReadState(r.art[i], st) && (st & 2))
            WriteState(r.art[i], static_cast<u8>(st & ~2));
    }
    r.artHidden = r.nArt > 0;
}

// A window's close runs two slides: its background shrinks (+0x350), then its switch button flies back to the box (the box's draw
// 0x45CA00 skips the closing switch only during the first, so in the second it draws by its own icon). With the box's art hidden that
// icon stood alone above the target card after every close (audit 282_). Hidden by bit 1 alone, as the art, every frame while the box
// is kept for it; never the open window's switch. The last slide's end clears its bits anyway (0x45D5A0), so nothing is given back.
static void HideClosingIcon(const Root& r)
{
    const uintptr_t c = ClosingSwitch(r);
    u32 open = 0;
    u8 st = 0;
    if (c && safemem::Read(r.ctl + kOpenSwitch, &open, 4) && open != c && ReadState(c, st) && (st & 2))
        WriteState(c, static_cast<u8>(st & ~2));
}

// The first slide's art: each slide builds a child "ScaledBackground" of the box from the window's own .cmp at +0x508 (0x45D770) and
// scales it between the window's place and the box; the slide's end frees it (0x45D5A0, 0x45CEF0). On a close it shrank toward the
// centre for the slide time after HUD 2's page had gone (audit 301_; on an open HUD 2's page covers it). Hidden by bit 1 alone while
// the box is kept, only when it hangs under the box with that name; freed by the game, so nothing is given back.
constexpr u32 kSlideBackground = 0x508;
static void HideSlideBackground(uintptr_t box)
{
    u32 c = 0, parent = 0;
    char n[33] = {};
    u8 st = 0;
    if (safemem::Read(box + kSlideBackground, &c, 4) && c && safemem::Read(c + kParent, &parent, 4) && parent == box &&
        safemem::Read(c + kName, n, 32) && strcmp(n, "ScaledBackground") == 0 && ReadState(c, st) && (st & 2))
        WriteState(c, static_cast<u8>(st & ~2));
}

// Docked the box is the game's (shown under HUD 2's skin, which hides its art: UI_HUD2_SKIN.md row 27) and no root of this switch is
// looked up, but its slides are the same: a window's close drew the shrinking background there too (audit 304_). The box from the
// manager's own pointer (exe::NNManager, the box itself), refused unless its vtable is the box's; only that background is touched.
// The close's second slide docked: the closing switch flew back from the centre to the box by its own icon over the room (audit 308_ A2,
// the maintainer's case), the docked twin of HideClosingIcon. With no cached switches docked, the switch must hang under the box with a
// switch's name and not be the open window's; bit 1 alone, every frame of the slide, nothing given back (the slide's end clears its bits).
static void HideDockedClosingIcon(uintptr_t box)
{
    u32 c = 0, open = 0, parent = 0;
    char n[33] = {};
    u8 st = 0;
    if (safemem::Read(box + kClosingSwitch, &c, 4) && c && safemem::Read(box + kOpenSwitch, &open, 4) && open != c &&
        safemem::Read(c + kParent, &parent, 4) && parent == box && safemem::Read(c + kName, n, 32) && hudroots::NNSwitchName(n) &&
        ReadState(c, st) && (st & 2))
        WriteState(c, static_cast<u8>(st & ~2));
}

static void HideDockedSlideBackground()
{
    if (!exe::NNManager.ok() || !exe::VtNNMainButton.ok() || gamemode::Detect(nullptr, nullptr) != gamemode::Mode::Docked)
        return;
    u32 box = 0, vt = 0;
    if (safemem::Read(exe::NNManager.get(), &box, 4) && box && safemem::Read(box, &vt, 4) && exe::VtNNMainButton.is(vt))
        HideSlideBackground(box), HideDockedClosingIcon(box);
}

static void RestoreKeptArt(Root& r)
{
    if (!r.artHidden)
        return;
    r.artHidden = false;
    for (int i = 0; i < r.nArt; ++i)
    {
        u8 st = 0;
        if (ArtHolds(r, r.art[i]) && ReadState(r.art[i], st) && (st & 1) && !(st & 2))
            WriteState(r.art[i], static_cast<u8>(st | 2));
    }
}

// The contact list lays out its filter buttons and the formation list's title ("FORMATION", its child FormationTitle) only when
// the target panel's mode changes: its render 0x4D0170 keeps the last mode at window + 0x40C (0x4D01B0), and the game's own hide
// writes -1 there (0x4D018A) so that the next showing lays them out again. Hidden by this switch, the list's inactive update
// 0x4D3DD0 shows the root with every child (0x5A0C30(0) at 0x4D3E08), the title among them, and the render, its mode unchanged,
// never hid it again: after a live switch to the classic HUD the title stood over the buttons (audit 239_formlabel). Given back the way
// the game's hide leaves it. Refused unless the root is that window (its vt[0x34] the list's draw, as core\game\contactlist.cpp Window).
// (Guarded reads and writes through safemem, as the screens' writes: core\game\screens\inventory_screen.cpp.)
static void ForgetContactListMode(uintptr_t window)
{
    u32 vt = 0, draw = 0;
    if (!exe::ContactListDraw.ok() || !safemem::Read(window, &vt, 4) || !safemem::Read(vt + 0x34, &draw, 4) ||
        !exe::ContactListDraw.is(draw))
        return;
    for (u32 i = 0; i < 4; ++i) // -1, byte by byte
        safemem::Write(window + 0x40C + i, 0xFF);
}

static void Restore(Root& r)
{
    RestoreKeptArt(r);
    if (!r.hidden)
        return;
    u8 st = 0;
    // (not an alert: it blinks, so the game's next tick shows it anyway, and a scene that stops the tick - the death -
    // kept the restored icons standing over it)
    if (!r.self && Valid(r, true) && ReadState(r.ctl, st))
    {
        WriteState(r.ctl, static_cast<u8>(st | r.saved));
        if (strcmp(r.label, "contactlist") == 0)
            ForgetContactListMode(r.ctl);
    }
    r.hidden = false;
}

// ---- the passing lines (the arrival line, the objective banner)
static uintptr_t Standing(const Passing& l)
{
    u32 p = 0;
    if (l.cell.ok())
        safemem::Read(l.cell.get(), &p, 4);
    return p;
}

static void RestoreLine(Passing& l)
{
    if (!l.ctl)
        return;
    u8 st = 0;
    if (Standing(l) == l.ctl && ReadState(l.ctl, st)) // still the one hidden (it is deleted when done)
        WriteState(l.ctl, static_cast<u8>(st | l.saved));
    l.ctl = 0;
}

static void ApplyLine(Passing& l, bool hide)
{
    if (!hide)
    {
        RestoreLine(l);
        return;
    }
    const uintptr_t a = Standing(l); // one guarded read a frame; 0 almost always
    if (a != l.ctl)
        l.ctl = 0; // the one hidden is gone (deleted with its line)
    u8 st = 0;
    if (!a || !ReadState(a, st) || !(st & l.bits))
        return;
    l.saved = st & l.bits;
    if (WriteState(a, static_cast<u8>(st & ~l.bits)))
        l.ctl = a, ++l.hides;
}

// The banner cut short under a page (HoldLines): its window told so, as its own update (0x4BB390) does under a window of the game's, so the objective
// stays queued and is shown again after the page (core\host\input.cpp holds the next one back meanwhile)
// (the byte "cut short" of the objective banner's window: its update 0x4BB390 compares it at 0x4BB3D3 and 0x4BB5CA and sets it to 1 at
// 0x4BB4EB; those instructions read the same, at the same addresses, in HD Edition's exe, the official 1.1's and Frontier Space's)
constexpr u32 kBannerCutShort = 0x338;
static void KeepQueued()
{
    const uintptr_t w = Standing(g_banner);
    if (!w)
        return;
    __try
    {
        *reinterpret_cast<volatile u8*>(w + kBannerCutShort) = 1;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
}

static void ApplyLines(bool hide)
{
    if (g_holdBanner)
        KeepQueued();
    ApplyLine(g_arrival, g_holdArrival || (hide && (g_hideArrival || g_menuOver || hudinfo::DebugProbe().mode == 4))); // research: `hudinfo probe 4`
    ApplyLine(g_banner, g_holdBanner || g_carryBanner || (hide && g_word && g_word("banner") == Word::Hide));
}

static void RestoreLines() { RestoreLine(g_arrival), RestoreLine(g_banner); }

void SetHideArrival(bool hide) { g_hideArrival = hide; }

void CarryBanner(bool on) { g_carryBanner = on; }
void HoldLines(bool banner, bool arrival) { g_holdBanner = banner, g_holdArrival = arrival; }

static Root* RootByLabel(const char* label)
{
    for (Root& r : g_roots)
        if (strcmp(r.label, label) == 0)
            return &r;
    return nullptr;
}

// ---- the game's 3D view of the player's ship without its panel (docs\game "UI", "HUD 2: the 3D views")
// owner = the status panel's root - 0x38; its watch holder; its rectangle in UI camera space (centre x, y, z = -1, the half extents)
constexpr u32 kOwner = 0x38, kHolder = 0x398, kViewRect = 0x4B4;
struct View
{
    float px[4] = {};     // the rectangle last asked: centre x, y, half w, half h (pixels)
    u16 part = 0;         // the equipment the view pulses
    u32 draws = 0, refused = 0, faults = 0;
    const char* why = ""; // the last refusal
};
static View g_shipView;

static bool UiCam(float& cx, float& cy, float& kx, float& ky)
{
    if (!exe::UiCamera.ok())
        return false;
    const uintptr_t c = exe::UiCamera.get();
    return safemem::Read(c + 0x68, &cx, 4) && safemem::Read(c + 0x6C, &cy, 4) && safemem::Read(c + 0x78, &kx, 4) &&
           safemem::Read(c + 0x7C, &ky, 4) && kx != 0 && ky != 0;
}

static bool WriteFloats(uintptr_t a, const float* v, int n)
{
    __try
    {
        for (int i = 0; i < n; ++i)
            reinterpret_cast<volatile float*>(a)[i] = v[i];
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

// The ship view: the status panel's own view (its watch holder +0x398 = the player's ship, its scene +0x3A0 and camera
// +0x3B8, kept by the game on every build) drawn by the panel base's routines in the order HDE's HudStatus.dll calls
// them (its vt[0x38] replacement, read from its code): save the viewport, the viewport from the rectangle, the scene with
// the parts coloured by health, the object, then the UI camera and the viewport back. Vanilla's status slot is the empty
// stub 0x401E90 - the same calls draw the view there. The rectangle is written for the draw and put back after it.
static bool ShipViewSymbols()
{
    return exe::ViewSetViewport.ok() && exe::ViewPrepare.ok() && exe::ViewDrawObject.ok() && exe::RenderGetInt.ok() &&
           exe::RenderSetCamera.ok() && exe::RenderSetViewport.ok() && exe::UiCamera.ok();
}

static void DrawShipView(View& v, uintptr_t owner, float cx, float cy, float kx, float ky)
{
    u32 holder = 0;
    float saveRect[5] = {};
    if (!safemem::Read(owner + kHolder, &holder, 4) || !holder)
    {
        ++v.refused, v.why = "no object in the status panel";
        return;
    }
    if (!safemem::Read(owner + kViewRect, saveRect, sizeof(saveRect)) || saveRect[2] > -0.01f)
    {
        ++v.refused, v.why = "not the layout measured";
        return;
    }
    // pixels -> UI camera space at the view's depth (pixel = centre + k * xy / -z). The viewport the game builds from the
    // rectangle (0x4E70E0) sits 0.0125 x the screen width left of it (its argument -0.0125 x the width, measured 48 px at
    // 3840): the centre is moved right by as much so the view lands where asked.
    const float z = saveRect[2], shift = 0.0125f * 2.0f * cx;
    const float want[5] = {(v.px[0] + shift - cx) / kx * -z, (v.px[1] - cy) / ky * -z, z, fabsf(v.px[2] / kx * -z),
                           fabsf(v.px[3] / ky * -z)};
    int vp[4] = {};
    bool ok = false, vpSaved = false;
    __try
    {
        hk::Call<void(__cdecl*)(int, int*)>(exe::RenderGetInt, 0xBA2, vp);
        vpSaved = vp[2] > 0 && vp[3] > 0;
        if (vpSaved)
        {
            WriteFloats(owner + kViewRect, want, 5);
            reinterpret_cast<void(__thiscall*)(uintptr_t, int, float)>(exe::ViewSetViewport.get())(owner, 1, -0.0125f);
            // the part the game pulses in this view (0x4E6EC0: the equipment whose id is the short at +0x3B4, its own subsystem highlight)
            *reinterpret_cast<u16*>(owner + 0x3B4) = v.part;
            reinterpret_cast<void(__thiscall*)(uintptr_t)>(exe::ViewPrepare.get())(owner);
            const uintptr_t w = holder - 8;
            const u32 vt = *reinterpret_cast<const u32*>(w);
            void* obj = reinterpret_cast<void*(__thiscall*)(uintptr_t)>(*reinterpret_cast<const u32*>(vt + 0x10))(w);
            if (obj)
                reinterpret_cast<void(__thiscall*)(uintptr_t, uintptr_t, void*)>(exe::ViewDrawObject.get())(
                    owner + 0x3A0, owner + 0x3B8, obj);
            ok = obj != nullptr;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        ++v.faults;
    }
    __try
    {
        if (vpSaved)
        {
            hk::Call<void(__cdecl*)(uintptr_t)>(exe::RenderSetCamera, exe::UiCamera.get());
            hk::Call<void(__cdecl*)(int, int, int, int, const char*, int)>(exe::RenderSetViewport, vp[0], vp[1], vp[2], vp[3],
                                                                                 "hudvis", 0);
            WriteFloats(owner + kViewRect, saveRect, 5);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    if (ok)
        ++v.draws, v.why = "";
    else if (!v.faults)
        ++v.refused, v.why = vpSaved ? "no engine object" : "viewport unreadable";
}

// The ship's own view at any size, right now, over what is drawn (a NeuroNet page: the pass under the UI lies beneath its ground). False: no panel to draw from.
bool DrawShipAt(float cx, float cy, float halfW, float halfH, u16 part)
{
    View& v = g_shipView;
    const Root* r = RootByLabel("status");
    float ucx, ucy, kx, ky;
    if (!r || !r->ctl || !ShipViewSymbols() || !UiCam(ucx, ucy, kx, ky))
        return false;
    v.px[0] = cx, v.px[1] = cy, v.px[2] = halfW, v.px[3] = halfH, v.part = part;
    DrawShipView(v, r->ctl - kOwner, ucx, ucy, kx, ky);
    return true;
}

// The roots still the controls they were (revalidated, rediscovered at 2 Hz while one is missing).
static void Revalidate(DWORD now)
{
    const bool nameCheck = now - g_lastNameCheck > 2000;
    if (nameCheck)
        g_lastNameCheck = now;
    bool missing = false;
    for (Root& r : g_roots)
    {
        if (r.ctl && !Valid(r, nameCheck))
            Drop(r);
        if (!r.ctl)
            missing = true;
        else if (r.keep == NeuroNetWindowOpen && (nameCheck || !NeuroNetCacheHolds(r))) // (a root that outlived a rebuild: its buttons found again)
            FindNeuroNetButtons(r);
    }
    if (missing && now - g_lastFind > 500) // the HUD is being built: look again twice a second
    {
        g_lastFind = now;
        for (Root& r : g_roots)
            if (!r.ctl)
                Find(r);
    }
}

// The game steps its Neural Net queue and its objective banner from the NeuroNet box's update (0x45C8C0, the one caller of exe::NNPump and
// exe::ObjectiveBannerPump), which stops with the box: with the box hidden the first line played and stayed at the head, so every later one
// waited, voice and subtitle, until the box opened (GitHub issue 8), and no banner was ever made in flight: neither the redisplay key nor the
// mission's repeat showed the objective. Both stepped here instead while the box is hidden. Not in a cutscene, under a modal menu or in a pause: a
// line asked to play in a cutscene plays nothing and would be dropped; the queues wait for them.
static void StepNeuralNet()
{
    __try
    {
        if (!exe::IsPlayerInCutscene.ok() || hk::Call<int(__cdecl*)()>(exe::IsPlayerInCutscene))
            return;
        if (exe::ObjectiveBannerPump.ok())
            hk::Call<void(__cdecl*)()>(exe::ObjectiveBannerPump);
        if (exe::NNPump.ok())
            hk::Call<void(__cdecl*)(float)>(exe::NNPump, 0.0f);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
}

// The throttle keys only set a rate (HUD_Maneuvers part + 0x3E8, per second); the game adds it to the throttle in the maneuver bar's own
// update (0x4D85C0), which stops with the bar: with the bar hidden the keys did nothing, and the ship kept the throttle it had. Applied
// here instead while the bar is hidden, under the same rules as the Neural Net above. docs\game\flight.md "Flight".
static void StepThrottleKeys()
{
    __try
    {
        const uintptr_t part = exe::PlayerManeuvers.ok() ? Mem<uintptr_t>(exe::PlayerManeuvers) : 0;
        if (!part || !exe::FrameDt.ok() || !exe::IsPlayerInCutscene.ok() || hk::Call<int(__cdecl*)()>(exe::IsPlayerInCutscene))
            return;
        const float rate = *reinterpret_cast<const float*>(part + 0x3E8);
        if (rate != 0)
            fl::SetThrottle(Clampf(fl::GetThrottle() + rate * static_cast<float>(Mem<double>(exe::FrameDt)), 0.0f, 1.0f));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
}

// THE CONTACT LIST GOES ON (core\game\contactlist.h): its rows are built in its draw, and a hidden root does not draw: under HUD 2 the list
// stayed empty, so the native target keys found nothing. Stepped here while the list does not draw.
// (Does not draw, not "hidden by this switch": the game shows the list only once the target panel's own update has opened that panel - its
// mode 0x4E5470 says 3 until the byte +0x4D0 - and a target panel hidden from the flight's first frame never opens, so the game left the
// list unshown for the whole flight, nothing was there to hide, and the keys stayed on one object.)
static int g_listFilter = 0;
void SetListFilter(int filter) { g_listFilter = filter; }

bool AlertSeen(int which)
{
    static const char* const kLabels[] = {"radiation", "tail", "lag"};
    if (which < 0 || which >= 3)
        return false;
    if (which == kRadiation && exe::RadiationZone.ok()) // the game's own flag: the control says only its blink's tick
        return Mem<u8>(exe::RadiationZone) != 0;
    const Root* r = RootByLabel(kLabels[which]);
    return r && r->ctl && r->seenAt && flclock::WallMs() - r->seenAt < kAlertHoldMs;
}

// The game's top-level controls against the registry: a shown root with no row stays shown and gets one line, once per name. On the hide's start and
// on a new UI generation only: never a walk per frame.
static void AuditRoots()
{
    static std::vector<std::string> logged;
    if (!exe::UiControls.ok())
        return;
    u32 node = 0;
    safemem::Read(exe::UiControls.get(), &node, 4);
    for (int guard = 0; node && guard < 4000; ++guard)
    {
        u32 c = 0, next = 0, parent = 1, vt = 0;
        u8 st = 0;
        char n[33] = {};
        safemem::Read(node + 8, &c, 4), safemem::Read(node + 4, &next, 4);
        if (c && safemem::Read(c + kParent, &parent, 4) && parent == 0 && ReadState(c, st) && (st & 2) && safemem::Read(c + kName, n, 32) && n[0] &&
            !hudroots::Find(n) && std::none_of(winplates::g_wins.begin(), winplates::g_wins.end(), [&](const winplates::Win& w) { return w.root == c; }) && std::find(logged.begin(), logged.end(), n) == logged.end() && logged.size() < 64)
        {
            safemem::Read(c, &vt, 4);
            logged.push_back(n);
            Log("hudvis: unknown root %s vt 0x%08X stays shown", n, vt);
        }
        node = next;
    }
}

// ---- the game's bracket under HUD 2's targeting display (UI_HUD2_SKIN.md 6.10): the corners and the waypoint diamond by nulling the indicators' art, which the draw
// tests before use; label and bars by the host's mute. All or nothing: the form draws only while this stands.
struct BracketOff
{
    uintptr_t obj = 0;
    u32 corners = 0, diamond = 0;
    bool on = false;
} g_bracket;
bool g_formWanted = false;
static bool g_sceneMarks = false;

void HoldMarks(bool on) { g_sceneMarks = on; }
void SetTargetForm(bool want) { g_formWanted = want; }
bool TargetFormOn() { return g_bracket.on; }

static void WriteField(uintptr_t a, u32 v)
{
    __try
    {
        *reinterpret_cast<volatile u32*>(a) = v;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
}

static void BracketBack()
{
    if (hostcalls::g.SetTargetMute)
        hostcalls::g.SetTargetMute(false);
    if (g_bracket.on && indicators::Object() == g_bracket.obj)
    {
        u32 v = 1;
        if (safemem::Read(g_bracket.obj + indicators::kCorners, &v, 4) && !v)
            WriteField(g_bracket.obj + indicators::kCorners, g_bracket.corners);
        v = 1;
        if (safemem::Read(g_bracket.obj + indicators::kDiamond, &v, 4) && !v)
            WriteField(g_bracket.obj + indicators::kDiamond, g_bracket.diamond);
    }
    g_bracket = BracketOff();
}

static void BracketStep(bool hide)
{
    const bool can = hide && g_formWanted && hostcalls::g.TargetMuteReady && hostcalls::g.TargetMuteReady() && hostcalls::g.SetTargetMute;
    if (!can)
    {
        if (g_bracket.on)
            BracketBack();
        return;
    }
    const uintptr_t obj = indicators::Object();
    if (g_bracket.on && obj != g_bracket.obj) // a rebuilt HUD: the old object is gone, the new one starts whole
        g_bracket = BracketOff();
    if (!obj)
        return;
    if (!g_bracket.on)
    {
        u32 corners = 0, diamond = 0;
        if (!safemem::Read(obj + indicators::kCorners, &corners, 4) || !safemem::Read(obj + indicators::kDiamond, &diamond, 4) || !corners)
            return;
        WriteField(obj + indicators::kCorners, 0);
        WriteField(obj + indicators::kDiamond, 0);
        g_bracket.obj = obj, g_bracket.corners = corners, g_bracket.diamond = diamond, g_bracket.on = true;
        hostcalls::g.SetTargetMute(true);
    }
}

// ---- the part switches (hudparts_off.h): the hats and the off-screen arrows with their bars by nulling their records, while HUD 2's own marks draw
// (hud2.cpp; the TEST ONLY verb `hudoff`). Applied only while the switch hides the panels.
struct PartsMem
{
    bool Read(uintptr_t a, u32& v) { return safemem::Read(a, &v, 4); }
    void Write(uintptr_t a, u32 v) { WriteField(a, v); }
};
static partsoff::State g_parts;
static u32 g_partsWant = partsoff::kDefaultGroups;
void SetPartsOff(u32 groups) { g_partsWant = groups & (partsoff::kHats | partsoff::kArrows); }
u32 PartsOff() { return g_partsWant; }

static void PartsBack()
{
    PartsMem mem;
    partsoff::Back(g_parts, indicators::Object(), mem);
}

static void PartsStep(bool hide)
{
    if (!hide || !g_partsWant)
    {
        if (g_parts.held)
            PartsBack();
        return;
    }
    PartsMem mem;
    partsoff::Step(g_parts, indicators::Object(), g_partsWant, mem);
}

// ---- the game's lead crosses (SetLeadCrossesOff): their draw is a function of its own, hooked at the first ask, a pass-through while not asked
typedef void(__fastcall* CrossDrawFn)(void* self, void* edx);
static CrossDrawFn g_crossDraw = nullptr; // the game's
static bool g_crossTried = false, g_crossesOff = false;
static void __fastcall CrossDrawHook(void* self, void* edx)
{
    if (!g_crossesOff)
        g_crossDraw(self, edx);
}
void SetLeadCrossesOff(bool off)
{
    if (off && !g_crossTried) // (once: a refusal is logged by Detour and the game's crosses stay)
    {
        g_crossTried = true;
        // SUB ESP,3C; PUSH EBX; PUSH EBP (5 bytes, no relative addressing)
        g_crossDraw = reinterpret_cast<CrossDrawFn>(hk::Detour(exe::LeadCrossDraw, reinterpret_cast<void*>(&CrossDrawHook), 5, "the game's lead crosses hidden (HUD 2)"));
    }
    g_crossesOff = off && g_crossDraw;
}
bool LeadCrossesOff() { return g_crossesOff; }

// ---- the game's small boxes on the contacts in view (SetMarksOff): the same way
typedef void(__stdcall* BoxDrawFn)(const void* rec, const u32* colour, int hostile, int watched);
static BoxDrawFn g_boxDraw = nullptr; // the game's
static bool g_boxTried = false, g_marksOff = false;
static void __stdcall BoxDrawHook(const void* rec, const u32* colour, int hostile, int watched)
{
    if (!g_marksOff)
        g_boxDraw(rec, colour, hostile, watched);
}
void SetMarksOff(bool off)
{
    if (off && !g_boxTried)
    {
        g_boxTried = true;
        // SUB ESP,A8 (6 bytes, no relative addressing)
        g_boxDraw = reinterpret_cast<BoxDrawFn>(hk::Detour(exe::ContactBoxDraw, reinterpret_cast<void*>(&BoxDrawHook), 6, "the game's small boxes hidden (HUD 2)"));
    }
    g_marksOff = off && g_boxDraw;
}
bool MarksOff() { return g_marksOff; }

void StopHooks()
{
    SetLeadCrossesOff(false), SetMarksOff(false);
    for (void* f : {reinterpret_cast<void*>(g_crossDraw), reinterpret_cast<void*>(g_boxDraw)})
        if (f)
            hk::PassThrough(f);
    g_crossDraw = nullptr, g_boxDraw = nullptr, g_crossTried = g_boxTried = false;
}

static bool g_holdChat = false; // HoldChat
static void HideChat();

void GiveBack()
{
    g_sceneMarks = false;
    BracketBack();
    PartsBack();
    contactlist::Release();
    for (Root& r : g_roots)
        Restore(r);
    RestoreLines();
}

void Apply(bool hide)
{
    const DWORD now = flclock::WallMs();
    const bool menu = g_menuOver;
    hide = hide || menu;
    if (menu)
        ++g_menuFrames;
    // the first hide of a flight: the roots are looked up on this very pass, not at the next 2 Hz try, or the native HUD draws once
    static bool wasHide = false;
    static u32 auditGen = 0;
    const bool started = hide && !wasHide;
    if (started)
        g_lastFind = 0;
    wasHide = hide;
    ApplyLines(hide);
    BracketStep(hide || g_sceneMarks);
    PartsStep(hide || g_sceneMarks);
    if (!hide)
    {
        contactlist::Release();
        for (Root& r : g_roots)
            if (!g_holdChat || strcmp(r.label, "chat") != 0)
                Restore(r);
        if (g_holdChat)
            HideChat();
        HideDockedSlideBackground();
        return;
    }
    Revalidate(now);
    {
        const u32 gen = hostcalls::g.UiGeneration ? hostcalls::g.UiGeneration() : 0;
        if (started || gen != auditGen)
            auditGen = gen, AuditRoots();
    }
    for (Root& r : g_roots)
    {
        // under a modal menu no keep rule of the flight holds (an open NeuroNet window, the disrupted cruise line, the chat
        // input go under the scrim with the rest)
        const Word word = g_word && !menu ? g_word(r.label) : Word::Rule;
        if (r.ctl && word == Word::Show)
        {
            Restore(r); // (with its art: the game's piece whole)
            continue;
        }
        if (r.ctl && !menu && word == Word::Rule && r.keep && r.keep(r))
        {
            Restore(r);
            if (r.nArt && !menu) // (a kept root loses its art all the same: 3.1's rule)
                HideKeptArt(r);
            if (r.keep == NeuroNetWindowOpen)
                HideClosingIcon(r), HideSlideBackground(r.ctl);
            continue;
        }
        RestoreKeptArt(r); // (only a kept root hides art: a hidden root takes it with it)
        u8 st = 0;
        if (!r.ctl || !ReadState(r.ctl, st))
            continue;
        if (!(st & 3))
            continue;
        r.seenAt = now;
        if (r.hidden)
            ++r.rewrites;
        r.saved = st & 3; // what the game wants it to be (it showed it)
        if (WriteState(r.ctl, static_cast<u8>(st & ~3)))
            r.hidden = true;
    }
    const Root* nn = RootByLabel("neuronet");
    if (!menu && nn && nn->hidden && !fl::GamePaused())
        StepNeuralNet(), ApplyLines(hide); // (a banner made this moment: hidden from its first frame)
    const Root* bar = RootByLabel("maneuvers");
    if (!menu && bar && bar->hidden && !fl::GamePaused())
        StepThrottleKeys();
    const Root* list = RootByLabel("contactlist");
    u8 listState = 0;
    if (list && list->ctl && ReadState(list->ctl, listState))
    {
        if (listState & 2) // (the game draws it: through the player's own filter)
            contactlist::Release();
        else if (!menu && !fl::GamePaused())
            contactlist::Step(g_listFilter);
    }
}

void HoldChat(bool on)
{
    if (g_holdChat && !on) // (HideChat re-found the roots in the cutscene: they go with it, as at the flight's end)
        Invalidate();
    g_holdChat = on;
}

static void HideChat()
{
    Revalidate(flclock::WallMs());
    Root* r = RootByLabel("chat");
    if (!r || !r->ctl)
        return;
    if (r->keep && r->keep(*r)) // (the player typing: the window stays theirs)
    {
        Restore(*r);
        return;
    }
    u8 st = 0;
    if (!ReadState(r->ctl, st) || !(st & 3))
        return;
    if (r->hidden)
        ++r->rewrites;
    r->saved = st & 3;
    if (WriteState(r->ctl, static_cast<u8>(st & ~3)))
        r->hidden = true;
}

void Invalidate()
{
    BracketBack();
    for (Root& r : g_roots)
    {
        Restore(r);
        if (r.ctl)
            Drop(r);
    }
    RestoreLines();
    g_lastFind = 0;
}

int Hidden()
{
    int n = 0;
    for (const Root& r : g_roots)
        n += r.hidden ? 1 : 0;
    return n;
}

std::string Status()
{
    std::ostringstream o;
    o << "hudvis hidden=" << Hidden() << " finds=" << g_finds << " drops=" << g_drops << " menuOver=" << g_menuOver
      << " menuFrames=" << g_menuFrames << "\n";
    for (const Root& r : g_roots)
    {
        u8 st = 0;
        const bool have = r.ctl && ReadState(r.ctl, st);
        char line[160];
        sprintf_s(line, "  %-12s %-18s ctl=%08X state=%s%02X hidden=%d saved=%d rewrites=%u%s\n", r.label,
                  r.ctl ? r.name : "(not found)", static_cast<u32>(r.ctl), have ? "" : "?", st, r.hidden, r.saved,
                  r.rewrites, r.ctl && r.keep && r.keep(r) ? " kept" : "");
        o << line;
    }
    char line[160];
    for (const Passing* l : {&g_arrival, &g_banner})
    {
        sprintf_s(line, "  %-12s want=%d now=%08X hidden=%08X hides=%u%s\n", l == &g_arrival ? "arrival" : "banner",
                  (l == &g_arrival ? g_hideArrival : g_word && g_word("banner") == Word::Hide) ? 1 : 0, static_cast<u32>(Standing(*l)),
                  static_cast<u32>(l->ctl), l->hides, l->cell.ok() ? "" : " (symbol unresolved)");
        o << line;
    }
    const View& v = g_shipView;
    sprintf_s(line, "  view status draws=%u refused=%u%s%s faults=%u rect=(%.0f %.0f %.0f %.0f)\n", v.draws, v.refused, *v.why ? " last: " : "", v.why,
              v.faults, v.px[0], v.px[1], v.px[2], v.px[3]);
    o << line;
    return o.str();
}
static void Walk(uintptr_t c, int depth, std::ostringstream& o, int& budget)
{
    for (int guard = 0; c && guard < 64 && budget-- > 0; ++guard)
    {
        u32 vt = 0, child = 0, sib = 0;
        u8 st = 0;
        char n[33] = {};
        float pos[3] = {};
        if (!safemem::Read(c, &vt, 4) || !safemem::Read(c + kChild, &child, 4) || !safemem::Read(c + kSibling, &sib, 4))
            return;
        safemem::Read(c + kName, n, 32);
        safemem::Read(c + kState, &st, 1);
        safemem::Read(c + 0xA8, pos, 12);
        char line[200];
        sprintf_s(line, "%*s%-28s ctl=%08X vt=%08X state=%02X pos=(%.3f %.3f %.3f)\n", depth * 2, "", n,
                  static_cast<u32>(c), vt, st, pos[0], pos[1], pos[2]);
        o << line;
        if (child && depth < 6)
            Walk(child, depth + 1, o, budget);
        c = sib;
    }
}

std::string Tree(const std::string& label)
{
    if (label == "roots") // research: every top-level control (parent 0) in the game's control list (exe::UiControls)
    {
        std::ostringstream o;
        if (!exe::UiControls.ok())
            return "UiControls unsigned";
        u32 node = 0;
        safemem::Read(exe::UiControls.get(), &node, 4);
        for (int guard = 0; node && guard < 4000; ++guard)
        {
            u32 c = 0, next = 0, parent = 1;
            safemem::Read(node + 8, &c, 4), safemem::Read(node + 4, &next, 4);
            if (c && safemem::Read(c + kParent, &parent, 4) && parent == 0)
            {
                char n[33] = {};
                u8 st = 0;
                u32 vt = 0;
                safemem::Read(c + kName, n, 32), safemem::Read(c + kState, &st, 1), safemem::Read(c, &vt, 4);
                char b[128];
                sprintf_s(b, "%08X vt=%08X state=%02X %-28s %s\n", c, vt, st, n, hudroots::ActionName(hudroots::Find(n)));
                o << b;
            }
            node = next;
        }
        return o.str();
    }
    for (const Root& r : g_roots)
        if (label == r.label && r.ctl)
        {
            std::ostringstream o;
            int budget = 300;
            u32 child = 0, vt = 0, slot = 0, parent = 0;
            safemem::Read(r.ctl + kChild, &child, 4);
            safemem::Read(r.ctl, &vt, 4), safemem::Read(vt + 0x14, &slot, 4), safemem::Read(r.ctl + kParent, &parent, 4);
            float a[3] = {}, b[3] = {};
            safemem::Read(r.ctl + 0x60, a, sizeof(a)), safemem::Read(r.ctl + 0xA8, b, sizeof(b));
            char line[160];
            sprintf_s(line, " vt=%08X set=%08X parent=%08X +60=(%g %g %g) +A8=(%g %g %g)", vt, slot, parent, a[0], a[1], a[2], b[0], b[1], b[2]);
            o << r.name << line << "\n";
            Walk(child, 1, o, budget);
            return o.str();
        }
    if (const uintptr_t c = ui::FindControl(label.c_str())) // research: any named control's tree
    {
        std::ostringstream o;
        int budget = 300;
        u32 child = 0;
        safemem::Read(c + kChild, &child, 4);
        o << label << "\n";
        Walk(child, 1, o, budget);
        return o.str();
    }
    return "no such root (or not found yet): " + label;
}
} // namespace hudvis
