// FLvibed - the host services core's own logic calls (fl, events, mprules). A module's HostApi is that module's; these few are
// handed over here at its Init, so core\game names no module. Null until then: every caller fails closed.
#pragma once
#include "common.h"
#include "game/events.h"
#include "game/fov_rules.h"
#include "game/gunpoints.h"
#include "hud_bus.h"
#include "settings_bus.h"
#include "ui_buttons.h"

namespace hostcalls
{
struct Table
{
    void (*SetHeld)(int cmd, bool held);
    void (*ClearAllHeld)();
    void (*PushEvent)(const char* text);
    u32 (*ChatLineAt)(u32 n, u32* sender, wchar_t* text, int max);
    u32 (*ServerTag)(u32* sender, wchar_t* text, int max);
    // the options page's
    const SettingsBus* (*GetSettingsBus)();
    const HudBus* (*GetHudBus)();
    void* (*GetD3DDevice)();
    int (*OptionsPageState)();
    bool (*ShowOptionsPage)(bool on);
    bool (*UiButtonRect)(int id, float* cx, float* cy, float* hw, float* hh);
    void (*SetUiButton)(int id, bool shown, bool lit, bool enabled, bool drawn);
    int (*RealMouseWheel)();
    void (*SetHudHitSuppression)(bool on, const uintptr_t* roots, int count);
    fovrules::Cams (*FlightCameras)(float* own); // who holds the flown cameras, by the Display module (Off without it); `own`: the chase camera's own half-angle, 0 unread
    // the cut modules'
    bool (*ModuleOn)(int row); // a [Modules] row (core\modules_rules.h)
    u32 (*ObjectiveText)(wchar_t* out, int max);
    u32 (*ObjectiveNow)(ObjectiveStep* out);
    int (*MissionMarks)(u32* out, int max);
    u32 (*MissionResult)(u32* type);
    u32 (*MissionSave)(u32* ids);
    void (*LogWrite)(const char* line); // the running entry's log, for LogJoin
    // what flies the ship
    void (*SetSteer)(bool active, float x, float y);
    void (*MouseMoveBy)(float dx, float dy);
    void (*MouseMoveTo)(float x, float y);
    void (*MouseReleaseTarget)();
    void (*MouseWheel)(int notches);
    void (*MouseButton)(int index, bool down);
    bool (*MouseButtonDown)(int index);
    void (*MouseReset)();
    void (*MouseStats)(char* out, int outLen);
    bool (*MouseIsCaptured)();
    void (*MouseCapture)();
    u32 (*LastRealMouseTick)();
    // the records and hooks the autopilot reads
    u32 (*ObjectiveTitle)();
    int (*ObjectiveRefs)(u32* out, int max);
    int (*ObjectiveSteps)(ObjectiveStep* out, int max);
    int (*MissionObjects)(u32* out, int max);
    u32 (*DockReply)(u32* ship, u32* kind, u32* response);
    int (*JumpInCount)();
    u32 (*PlayerHit)(float pos[3], u32* kind, u32* tick);
    unsigned long long (*CommHeardAt)(u32 line);
    int (*SpawnedShips)(SpawnRec* out, int max);
    bool (*GuardEvade)(void** vtable);
    bool (*SetGunPoints)(const GunPoints* points); // false: the guns do not stand at them
    int (*SetHudHotspots)(const HudHotspot* spots, int count);
    int (*HudHotspotHovered)();
    u32 (*GameLoads)();
    u32 (*ObjectiveReread)();
    u32 (*UiGeneration)();
    int (*GetRoomCharacters)(void** out, int max);
    void (*SetCursorHidden)(bool on);
    int (*FixedDt)(int fps);
    void* (*CommPlayer)();
    void (*SetKeyTrace)(bool on);
    void (*DeferToFrameEnd)(void (*fn)(void* ctx), void* ctx); // core's page host only: the controller's entry sets it by uiclick::SetDeferral
    void (*SetSteerLift)(bool underWindow, bool autopilot);
    // HUD 2's targeting display: the game's label and bars muted; Ready false = the native bracket stays
    void (*SetTargetMute)(bool on);
    bool (*TargetMuteReady)();
    void (*SetLoadDraw)(void (*draw)(), void (*before)(), bool (*over)()); // the load's frame (core\host\router.h)
    void (*SetWorldPause)(); // each frame a NeuroNet window stops the world (input.h)
    void (*SetFlightLock)(); // each frame a full-screen window stands: the player's keys and mouse fly nothing (input.h)
    int (*OfferDifficulties)(u32 base, u32* rewards, int* difficulties, int max); // the job board's offers (events.h)
    void (*WorldCommand)(); // a command under the NeuroNet pause: the server answers on frames with no time (input.h)
    void (*HoldRealWheel)(bool on); // the physical wheel kept from the game, still counted (dimouse.h)
    void (*InstallHud2Hooks)();     // HUD 2's own hooks, at its first selection (the door's Enter; core\host\router.h)
    void (*SetRawMouse)(bool on);   // `mouse_raw` every frame: the host's raw mouse on or off (dimouse.h SetRaw)
    void (*SetQuietZones)(int flags); // each frame HUD 2's map shows: the filter ALL shows every zone (core\host\uihooks.h; issue 61); flags uihooks::kZoneCells
    int (*MapZoneEdges)(float* xz, int maxSegments); // those edges, 7 floats a segment (uihooks.h)
    int (*MapZoneIds)(u32* ids, int maxIds, int* vibe, u32* colours); // the political zones the map draws, the player's vibe, the palette (uihooks.h)
    u32 (*ManeuverResult)(int* code, u32* disrupted); // the game's own end of the player's last maneuver: 1 = trade lane disrupted; the count of 1s (events.h)
    u32 (*ObjectiveSince)(u32 after, u32* textIds, int max, int* count); // every objective step since a sequence, the ones replaced within a frame too (events.h)
    u32 (*PlayerHitsSince)(u32 after, HitReport* out, int max, int* count); // every hit report since a sequence with its source (events.h HitReport)
    int (*SetDoor)(bool (*taken)(int door, int kind)); // HUD 2's page in a game window's place, asked at its door (kDoor*); the doors standing, a bit each (core\host\uihooks.h)
    bool (*InstallWorldPass)(); // the world pass's return, by its first user (the new flight HUD's threat sphere, `depthprobe on`); false: no hook stands (core\host\router.h)
    u32 (*PlayerStats)(u8* out, int max, int* size); // the server's last stats answer, copied whole; its sequence, 0xFFFFFFFF no hook (events.h)
    u32 (*CommLinesSince)(u32 after, CommLine* out, int max, int* count); // every radio line the client received since a sequence, oldest first; the newest one's (events.h CommLine)
};
inline Table g = {};

// The game's window doors Table::SetDoor asks at (core\host\uihooks.cpp kDoorRows; docs\game\windows.md "Where each window is made"),
// each with its opener's own kind: the dealer's (exe::OpenDealer: 1 trader, 3 equipment, 2 ship dealer's last stage), the NavBar's
// services (exe::NavBarOpenService: the button's type, 2 news, 3 job board, 7 ship dealer, 0xC repair), the Neural Net's windows
// (exe::NNOpenPanel: its command, 0x63 nav map, 0x65 status, 0x66 inventory, 0x67 log, 0x68 chat, 0x69 group, 0x6A help)
enum : int
{
    kDoorDealer = 0,
    kDoorNavService,
    kDoorNNPanel,
    kDoors,
    // not an opener's door: the objective banner about to be made (exe::ObjectiveBannerPump, core\host\input.cpp; kind 0), asked each frame. Taken: it
    // waits, its objective queued, as the game makes it wait under a window of its own
    kDoorBanner = kDoors
};
// The game's cursor arrow hidden while any source asks: the pad screens, the flight's idle cursor (hud_fade 1, core\game\hudwake.h CursorStep), HUD 2's own
// cursor drawn in its place, HUD 2's middle (h2_middle: its own cursor and lead marks drawn in the game's place). The host hears only the OR. A reloaded logic does not know what the host still holds, so its first call always sends.
enum : unsigned
{
    kCursorHidePad = 1u,
    kCursorHideIdle = 2u,
    kCursorHideSkin = 4u,
    kCursorHideMiddle = 8u
};
inline unsigned g_cursorHide = 0;
// Another source hides the arrow: the skin draws nothing of its own then.
inline bool CursorHiddenBesides(unsigned source) { return (g_cursorHide & ~source) != 0; }
inline void CursorHide(unsigned source, bool on)
{
    static int sent = -1;
    unsigned& mask = g_cursorHide;
    mask = on ? (mask | source) : (mask & ~source);
    const int want = mask != 0 ? 1 : 0;
    if (want == sent)
        return;
    sent = want;
    if (g.SetCursorHidden)
        g.SetCursorHidden(want != 0);
}

// The last frame (coreframe::g_frame) in which a box of a module's took the physical wheel for its words: the closed options page, which empties the
// wheel for nobody, leaves it alone then
inline u32 g_wheelReadAt = 0;

// The game's controls left out of its hit test: the host holds one list, so each owner's is kept here and it hears them all together: one's release
// leaves another's standing. An owner that calls each frame while it holds also has its list back after the host dropped it (a module's stop).
enum HitOwner
{
    kHitOptions = 0, // FLvibed's options page: the window under it
    kHitStart,       // the start prompt: the main menu's NEW GAME
    kHitFlight,      // the flight HUD's roots while the pad or the autopilot flies (last: the one that may be long)
    kHitOwners
};
constexpr int kHitMost = 64; // the host's own cap (core\host\input.cpp g_hudRoots)
inline void LeaveOutOfHitTest(HitOwner who, const uintptr_t* roots, int count)
{
    static uintptr_t held[kHitOwners][kHitMost];
    static int n[kHitOwners] = {};
    if (!g.SetHudHitSuppression)
        return;
    const int want = !roots || count < 0 ? 0 : count < kHitMost ? count : kHitMost;
    if (!want && !n[who])
        return;
    for (int i = 0; i < want; ++i)
        held[who][i] = roots[i];
    n[who] = want;
    uintptr_t all[kHitMost] = {};
    int total = 0;
    for (int o = 0; o < kHitOwners; ++o)
        for (int i = 0; i < n[o] && total < kHitMost; ++i)
            all[total++] = held[o][i];
    g.SetHudHitSuppression(total > 0, all, total);
}

inline u32 ObjectiveNow(ObjectiveStep* out) { return g.ObjectiveNow ? g.ObjectiveNow(out) : 0; }
inline int MissionMarks(u32* out, int max) { return g.MissionMarks ? g.MissionMarks(out, max) : -1; }
inline u32 MissionResult(u32* type) { return g.MissionResult ? g.MissionResult(type) : 0; }
inline u32 MissionSave(u32* ids) { return g.MissionSave ? g.MissionSave(ids) : 0; }
// Every hit report on the player after `after` with what it came from; false with nothing written when the host lacks the call.
inline bool PlayerHitsSince(u32 after, HitReport* out, int max, int* count, u32* seq)
{
    *count = 0;
    if (!g.PlayerHitsSince)
        return false;
    *seq = g.PlayerHitsSince(after, out, max, count);
    return true;
}
inline bool HasObjectiveSince() { return g.ObjectiveSince != nullptr; }
inline u32 ObjectiveSince(u32 after, u32* textIds, int max, int* count)
{
    if (g.ObjectiveSince)
        return g.ObjectiveSince(after, textIds, max, count);
    if (count)
        *count = 0;
    return 0;
}
inline int OfferDifficulties(u32 base, u32* rewards, int* difficulties, int max) { return g.OfferDifficulties ? g.OfferDifficulties(base, rewards, difficulties, max) : 0; }
inline void WorldCommand()
{
    if (g.WorldCommand)
        g.WorldCommand();
}
} // namespace hostcalls
