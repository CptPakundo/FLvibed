// The pad's logic: options, UI navigation, free cursor, pad aim, test bot, auto targeting, flight presets, frame places.
#include "controller.h"

#include "dimouse.h"
#include "game/events.h"
#include "game/aim.h"
#include "game/flightio.h"
#include "game/pursuit.h"
#include "settings.h"
#include "game/fl.h"
#include "game/ai.h"
#include "game/deckmode.h"
#include "game/flight.h"
#include "game/gameclock.h"
#include "game/geom.h"
#include "game/mission.h" // ForgetGame at a game load (host v34)
#include "game/render.h" // OnDeviceLost: the shared renderer's state block before a Reset
#include "game/room.h"
#include "game/nnwin.h"
#include "game/nntabs.h"
#include "inputtrace.h"
#include "game/space.h"
#include "game/spawn.h"
#include "log.h"
#include "../shm.h"
#include "device.h"
#include "gamepad.h"
#include "ui/glyphs.h"
#include "haptics.h" // the pad's vibration: events -> effect table -> mixer -> the two motors (docs\design\controller_haptics.md)
// phase D flight modals (the D-FLIGHT track): the goal panel is the Autopilot module's (core\ui\views.h),
#include "picker.h" // the target picker,
#include "wheel.h"  // the action wheel
#include "lbpad.h"  // the LB modifier (default off)
#include "host.h"
#include "padhud.h"
#include "enabled_gate.h"
#include "game/coreframe.h"
#include "game/gamemode.h"
#include "game/mprules.h"
#include "ui/flufaware.h" // FLUF's windows: keep-outs, the pad on them, the keys' yield (docs\MOD_COMPATIBILITY.md FLUF)
// D-MENUS: the menu screens on the pad, the New Game prompt, speedrun mode (clock, splits, LiveSplit)
// and the HUD timer (padmenus.h / newgame.h; the clock and the timer: modules\speedrun)
#include "game/target_cycle.h"   // the targeting press's enemy rule
#include "game/hudhold.h"        // hud_hidden's hold: the pad's layer goes with the HUD
#include "game/session.h"
#include "newgame.h"
#include "padmenus.h"
#include "padbases.h" // phase D bases / dealers / NeuroNet windows (the D-BASES track),
#include "padmap.h"   // the nav map,
#include "osk.h"      // the on-screen keyboard (its view: core\ui\padboxes.h)
#include "wgroups.h"  // the weapon group editor,
#include "game/hudinfo.h"
#include "game/modslots.h" // the cut modules' slots
#include "promptbar.h" // the shared prompt bar (D-MENUS)
#include "ui/bindings.h"
#include "wholefile.h" // Wide: the folder of the slot files
#include "press_gate.h" // press ownership between the pad's consumers (the attended run's B leak)
#include "ui/options_page.h"
#include "ui/ui.h"
#include "ui/uiopt.h"
#include "ui/hud_rows.h"
#include "ui/hud_door.h"
#include "ui/views.h"

#include <deque>
#include <map>
#include <sstream>

#include "controller_internal.h"

namespace ctl
{

// ---------------------------------------------------------------- options
Options g_opt;

Gamepad g_pad;
// The menus' view of the pad: g_pad, with A and B exchanged when confirm_button is 1 (the right button accepts). Every
// menu-grammar consumer reads it (the free cursor, FLUF's windows, padbases / padmap, the flight modals' copy); the
// flight bindings read g_pad, positional (the UI build record 5, private, 29 Oct 2026). Refreshed right after g_pad.Update.
Gamepad g_menuPad;
static u32 g_lastPadTick = 0;

// The pad's flight bindings (presets.*: the spec's FREELANCER / ACE tables and the flight_ap situation,
// tap / hold / double-tap) and the state the bindings keep.
presets::Dispatcher g_dispatch;
presets::Table g_table;    // the effective table of the current situation (this frame)
int g_weaponGroup = 1;     // the active weapon group as the pad last set it (1..3; weapon_groups 1 cycles it)
bool g_turret = false;     // turret view toggled on by the pad (USER_AUTO_TURRET, the game's H)
bool g_apUsed = false;     // the player has used the autopilot this session (its prompts may show)



// Freelancer's ship behaviour keeps the last steering direction it was given, and its own mouse-flight
// code only sends a new one while mouse flight is engaged. So before handing steering back, the
// override sends "no turn" for a few frames; otherwise the ship keeps spinning.
// ---------------------------------------------------------------- press ownership (core\press_gate.h)
// A press belongs to the consumer that had the pad when it went down (the B that
// closed FLUF's window / palette was also `pad B free_flight tap`; likewise the A that closed a game popup, and an A held
// in flight that became a mouse button on the window that opened under it). One gate per consumer: the flight dispatch,
// the pad on FLUF's windows, the menu / window cursor. Inputs = the buttons in glyph order plus the sticks (LS / RS
// deflected past their dead zone).
PressGate<glyphs::kAllCount> g_gateFlight, g_gateFluf, g_gateUi;



// ---------------------------------------------------------------- frame
void Init()
{
    g_pad.primary = true;
    g_pad.Init();
    LoadConfig(), LoadSlots();
    padmenus::Init(), session::Init(), modslots::Init(); // (D-MENUS)
}

void Shutdown()
{
    coreframe::Stop();
    CloseModals();
    ReleaseAll();
    haptics::Stop(g_pad); // the motors off (a hot reload mid-effect)
    // render.cpp is compiled into this logic: its D3D textures go with it (every hot reload leaked the previous logic's objects until 24 Oct 2026)
    padhud::Shutdown();
    padbases::Shutdown(); // (the bar's hovered character released, the prompt bar's state)
    modslots::Shutdown(), session::Shutdown(), padmenus::Shutdown();
}

// ---------------------------------------------------------------- the pad's places in the frame (core\game\coreframe.cpp, views::PadFrameView)
static void PadRead(float dt)
{
    flightio::Get() = {g_opt.steerScale, g_opt.autopilotCancel, g_opt.maneuverWatchdog};
    // focus_only: the physical pad acts only while the game is in front (the user may be using it in another program) - the one gate the menus' reader
    // asks too (focus_gate.h); everything else (modes, the bot, the autopilot, the virtual pad) goes on out of focus.
    g_pad.ignoreReal = Gamepad::IgnoreRealNow(g_opt.focusOnly);
    g_pad.Update(dt);
    g_menuPad = uiopt::Get().confirmButton == 1 ? g_pad.SwappedAB() : g_pad;
    // each gate in its consumer's view (the menu gates see A / B as accept / back)
    bool in[glyphs::kAllCount], menu[glyphs::kAllCount];
    PadInputs(in);
    PadInputs(menu, g_menuPad);
    g_gateFlight.Observe(in), g_gateFluf.Observe(menu), g_gateUi.Observe(menu);
}

// the pad's vibration (haptics.h)
static void PadFeel()
{
    haptics::Frame hf;
    hf.where = g_mode == Mode::Space || g_mode == Mode::SpaceUi ? haptics::Where::Flight
               : g_mode == Mode::Cutscene                       ? haptics::Where::Cutscene
               : g_mode == Mode::Docked                         ? haptics::Where::Docked
                                                                : haptics::Where::Menu;
    hf.enabled = coreframe::opts.enabled;
    hf.paused = fl::GamePaused();
    const inputrules::Duties ap = views::ApOwns();
    hf.autopilot = ap.steers, hf.itsGuns = ap.guns;
    hf.window = g_mode == Mode::SpaceUi;
    // the triggers' roles and the fire and launcher buttons, from the live table: a trigger follows its bind, not its side
    const auto roleOf = [](presets::Action a) {
        return a == presets::Action::Fire || a == presets::Action::FireGroup1 || a == presets::Action::FireGroup2 ? haptics::Role::Fire
               : a == presets::Action::Afterburner                                                                ? haptics::Role::Afterburner
               : a == presets::Action::Throttle                                                                   ? haptics::Role::Throttle
                                                                                                                  : haptics::Role::None;
    };
    hf.role[0] = roleOf(g_table.b[glyphs::LT].tap), hf.role[1] = roleOf(g_table.b[glyphs::RT].tap);
    hf.held[0] = g_pad.Down(PAD_LT), hf.held[1] = g_pad.Down(PAD_RT);
    bool down[glyphs::kAllCount];
    PadInputs(down);
    static bool fireWas = false, launcherWas = false;
    bool fire = false, launcher = false;
    for (int i = 0; i < glyphs::kAllCount; ++i)
    {
        const presets::Action tap = g_table.b[i].tap, hold = g_table.b[i].hold;
        fire = fire || (down[i] && roleOf(tap) == haptics::Role::Fire);
        launcher = launcher || (down[i] && (tap == presets::Action::Missile || tap == presets::Action::Torpedo || tap == presets::Action::CruiseDisruptor ||
                                            hold == presets::Action::Torpedo || hold == presets::Action::CruiseDisruptor));
    }
    hf.fireHeld = fire, hf.firePressed = fire && !fireWas, hf.launcherPressed = launcher && !launcherWas;
    fireWas = fire, launcherWas = launcher;
    haptics::Update(hf, g_pad);
}

const bindings::Layout& PadLayout() { return bindings::Flying(g_opt.padPreset, g_opt.weaponGroups, g_opt.swapY, g_opt.holdsAsToggles); }

void LoadSlots() { bindings::LoadSlots(wholefile::Wide(g_host && g_host->dllDir ? g_host->dllDir : "")); }

// The controller UI's settings as its modules read them (uiopt.h): the registry's values, copied each frame.
static void PadOptions()
{
    // Whoever was used last (pad, or the physical mouse / keyboard) owns the cursor, the steering and the UI: the input-device service (device.cpp).
    if (g_pad.AnyInput())
        g_lastPadTick = flclock::WallMs();
    uiopt::UiOptions& u = uiopt::Get();
    u.inputMode = g_opt.inputMode, u.glyphStyle = g_opt.glyphStyle, u.confirmButton = g_opt.confirmButton;
    u.pauseOnDisconnect = g_opt.pauseOnDisconnect; // a number that is no layout (2, written by hand) is FREELANCER, for every reader
    u.padPreset = g_opt.padPreset == presets::ACE || bindings::SlotOf(g_opt.padPreset) >= 0 ? g_opt.padPreset : presets::FREELANCER;
    u.weaponGroups = g_opt.weaponGroups, u.swapY = g_opt.swapY, u.holdsAsToggles = g_opt.holdsAsToggles;
    if (bindings::SlotOf(u.padPreset) >= 0) // the player's own layout answers for itself, and the HUD's words are those of the preset it is like
    {
        const bindings::Layout& l = PadLayout();
        const presets::Table& t = l.binds[bindings::Flight].table;
        u.padPreset = presets::Lever(t) ? presets::ACE : presets::FREELANCER;
        u.weaponGroups = bindings::WeaponGroups(t);
        u.holdsAsToggles = l.toggle[static_cast<int>(presets::Action::Afterburner)] || l.toggle[static_cast<int>(presets::Action::Reverse)] ||
                           l.toggle[static_cast<int>(presets::Action::Rear)];
    }
    u.rumble = g_opt.rumble, u.padCursor = g_opt.padCursor;
    u.triggerEffects = g_opt.triggerEffects, u.triggerStrength = g_opt.triggerStrength, u.hapticsMode = g_opt.hapticsMode, u.hapticsDevice = g_opt.hapticsDevice;
    memcpy(u.hapticsClass, g_opt.hapticsClass, sizeof(u.hapticsClass));
    const haptics::Caps caps = haptics::CapsFor(g_pad.Facts());
    u.padTriggers = caps.adaptive || caps.triggerMotors;
    u.cursorMagnet = g_opt.cursorMagnet, u.mapTouchpad = g_opt.mapTouchpad;
    // (the part BUTTON HINTS: the flight's hints, on both HUDs - the world prompts, the legend and the badges here, the flight modals' bar in
    // promptbar.cpp Wanted. The prompt bar of rooms, windows, the map and menus stays the player's prompt_bar: OW 2458-2462)
    const bool hints = !hudparts::Off(hudrows::Parts(), "keys");
    u.promptBar = g_opt.promptBar, u.worldPrompts = hints ? g_opt.worldPrompts : 1;
    u.buttonLegend = hints ? g_opt.buttonLegend : 1, u.hudGlyphs = hints && g_opt.hudGlyphs;
    u.apHints = g_opt.apHints, u.apStatusLine = g_opt.apStatusLine;
}

static void PadDevice(float dt, bool space) { device::Update(dt, g_pad, space); }

static void PadWatch(u32 now)
{
    // Turret view as the game has it: its current camera is the turret camera (exe::CamTurret). A window, a save load, a death or the player's own H key
    // change it without FLvibed. Without the symbol FLvibed's own flag stands.
    if (exe::CamTurret.ok())
    {
        const bool on = exe::CamTurret.is(fl::CurrentCamera());
        if (on != g_turret)
        {
            g_turret = on;
            events::Push("turret view %s (the game's camera)", on ? "on" : "off");
        }
    }
    if (fl::GamePaused())
        EndToggles("pause");
    // ... and where the pad's own input stops, the game left in the background or the pad gone: no hand is there to press again
    static bool lostWas = false;
    const bool lost = g_pad.ReadLost();
    if (lost && !lostWas)
        EndToggles("no pad in hand");
    lostWas = lost;
    glyphs::Update(g_pad.HasRealController(), g_pad.Vendor());
    if (device::TakeDisconnectPause() && !fl::GamePaused())
        Tap(fl::USER_PAUSE); // pause_on_disconnect: the game's own pause menu

    // In windowed modes Freelancer hands the mouse back to Windows when the cursor leaves the window; using the pad takes it back (like clicking into
    // the window would). Only while Freelancer is the foreground window (capturing fails otherwise), and rate limited so a failing capture cannot run
    // every frame.
    static u32 lastCaptureTry = 0;
    const bool focused = GetForegroundWindow() == fl::MainWindow(); // the main window itself (not an owned popup)
    if (g_pad.AnyInput() && !dimouse::IsCaptured() && focused && now - lastCaptureTry > 500)
    {
        lastCaptureTry = now;
        dimouse::Capture();
    }
}

static void PadDied() { StopBot("player-death"), EndToggles("death"); }

static void PadModeChange(Mode from, Mode mode)
{
    g_dispatch.Reset(); // the pad's holds and latches end with the mode
    // Turret view is the game's toggle: a window over the flight (space <-> space-ui) leaves it on, so FLvibed's flag stays with it; leaving space ends it
    if (mode != Mode::Space && mode != Mode::SpaceUi)
        g_turret = false;
    // ...and the turret camera's look input: a key-up sent while a window had the cursor can be lost (the game drops flight commands there), which left
    // the camera turning for good. Back in flight, every look command's key-up again (the handler 0x51AC20 zeroes its input on a key-up).
    if (mode == Mode::Space)
        for (int c : {fl::USER_LOOK_ROTATE_CAMERA_LEFT, fl::USER_LOOK_ROTATE_CAMERA_RIGHT, fl::USER_LOOK_ROTATE_CAMERA_UP,
                      fl::USER_LOOK_ROTATE_CAMERA_DOWN})
            fl::FireCommand(c, false);
    CloseModals(); // the phase D modals end with the flight mode
    // Windows are reused (e.g. one tutorial popup object for every message): whatever is open when we enter a cursor mode counts as newly opened, so it
    // gets auto-focus - except the flight HUD, which was already there.
    if (from == Mode::Space && mode == Mode::SpaceUi)
        g_prevRoots = g_hudRoots;
    else
        g_prevRoots.clear();
}


// What HUD 2 asks of the pad this frame.
static const bindings::Layout* PadLayoutView() { return &PadLayout(); }
static void PadFillHud(views::HudContext& hc)
{
    const bool padOwns = hc.pad;
    hc.bot = g_bot.on;
    hc.table = g_table;
    hc.turret = g_turret;
    hc.weaponGroup = g_weaponGroup;
    hc.apKnown = views::ApPresent() && (g_apUsed || uiopt::Get().apHints || session::Current() == session::ASSISTED);
    hc.modal = picker::IsOpen() || wheel::IsOpen() || views::PanelOpen() || wgroups::IsOpen();
    hc.steer = sqrtf(g_lastSteerX * g_lastSteerX + g_lastSteerY * g_lastSteerY); // (CONTEXTUAL's triggers)
    hc.firing = padOwns && (g_dispatch.Held(presets::Action::Fire) || g_dispatch.Held(presets::Action::Missile));
    // any fire input's PRESS wakes the whole HUD under hud_fade 1 (the press itself, even with the weapons locked / nothing able to fire;
    // core\game\hudwake.h FireInput) - the pad's here, the keyboard and mouse's in hud2.cpp (the game's keymap)
    using A = presets::Action;
    static bool fireWas = false;
    const bool fireNow = padOwns && (g_dispatch.Held(A::Fire) || g_dispatch.Held(A::Missile) || g_dispatch.Held(A::Torpedo) || g_dispatch.Held(A::Cm) ||
                                     g_dispatch.Held(A::Mine) || g_dispatch.Held(A::FireGroup1) || g_dispatch.Held(A::FireGroup2) ||
                                     g_dispatch.Held(A::CruiseDisruptor));
    if (fireNow && !fireWas)
        views::HudNoteAction(hudwake::FireInput);
    fireWas = fireNow;
}

static bool PadMenuButtonDown()
{
    return g_pad.Down(XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_LEFT_SHOULDER |
                      XINPUT_GAMEPAD_RIGHT_SHOULDER | XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_BACK);
}

static void PadPrompts(float dt, bool padOwns)
{
    // Start opens / closes the game menu (Freelancer's pause menu, F1 by default); in flight the preset's MENU binding does it (a tap), but for a page
    // standing there, which has the pad in the flight's place (PadDispatch). Not while a menu screen owns the pad (the OSK's Menu = done, the New Game prompt).
    if (padOwns && (g_mode != Mode::Space || padbases::PageOn()) && g_pad.Pressed(XINPUT_GAMEPAD_START) && !padmenus::OwnsInput())
        Tap(fl::USER_PAUSE);
    // The pad HUD layer's view of the frame (padhud.cpp draws it in the overlay pass)
    padhud::Context pc;
    pc.active = padOwns && (g_mode == Mode::Space || g_mode == Mode::SpaceUi) && !g_bot.on;
    pc.line = !padOwns && g_mode == Mode::Space && views::ApActive() && !huddoor::FlightHud(); // (HUD 2 says it itself)
    pc.flying = g_mode == Mode::Space;
    pc.table = g_table;
    pc.preset = uiopt::Get().padPreset;
    pc.autopilot = views::ApActive();
    pc.turret = g_turret;
    pc.weaponGroup = g_weaponGroup;
    pc.apKnown = views::ApPresent() && (g_apUsed || uiopt::Get().apHints || session::Current() == session::ASSISTED);
    padhud::Update(dt, pc);
    // a modal's own prompt bar: the legend steps aside (FLUF's windows on the pad too)
    padhud::SetModal(picker::IsOpen() || wheel::IsOpen() || views::PanelOpen() || wgroups::IsOpen() || flufaware::OwnsPad());
}

static bool PadBotOn() { return g_bot.on; }

// The physical mouse / keyboard took the device in flight: the pad's modals and holds end with the pad (the goal panel has its keyboard + mouse form).
static void PadDeviceRow()
{
    g_dispatch.Reset();
    picker::Close(true);
    wheel::Cancel();
    wgroups::Close();
    if (g_turret && device::Switched()) // the pad's turret view ends with the pad (the player's H key is theirs: g_turret follows the game's camera, so only
    {                                   // at the switch)
        g_turret = false;
        Tap(fl::USER_AUTO_TURRET);
    }
}

// The rest of the pad's frame: FLUF's windows, the menus, the mode's own screen. Returns the owner it gave the frame to (inputtrace.h).
static int PadDispatch(float dt)
{
    // FLUF (flufaware.h, fluf_windows 1 / 2): one of its input windows is open - the pad drives it this frame (the palette by its keys, the others by the
    // cursor); FLvibed's own dispatch steps aside until it closes
    if (flufaware::OwnsPad())
    {
        if (!flightio::UnderWindow())
            ReleaseSteer();
        UpdateFlufPad(dt);
        padmenus::Idle(dt);
        return inputtrace::kFluf;
    }
    EndFlufPad();
    // the game's menu screens on the pad (main menu + New Game prompt, load, save + OSK, pause, death, the chat's field in space); while one of them owns
    // the pad this frame the dispatch below stays out
    padmenus::Update(dt, ModeName(g_mode));
    if (padmenus::OwnsInput())
        return inputtrace::kMenus;
    int owner = inputtrace::kNone;
    // the free cursor ran this frame; a frame after it that has none lets its buttons go (A on a page's CLOSE in flight, still down as the ship
    // has the pad again: the game would take it for a held mouse button)
    static bool cursorRan = false;
    bool cursor = false;
    switch (g_mode)
    {
    case Mode::Menu:
    case Mode::Docked:
    case Mode::SpaceUi:
        // a death in space reads as the menu (the game's log window in its force mode, a bench world's `state` after a self-
        // destruct): HUD 2's page standing in that window's place takes the presses as in flight (FlightPage: only while it stands).
        // Not while a Neural Net window of the game's is open: then the older death page stands over it and padbases::Update has it.
        // (The same page in flight reads as space-ui while the pointer rests on it: the game's arrow is up over it, modeflow.h. Its presses went nowhere)
        if (g_mode != Mode::Docked && nnwin::OpenCommand() == 0 && padbases::FlightPage(dt, g_menuPad))
        {
            ReleaseSteer();
            if (cursor = padbases::PageCursor(); cursor) // (the cursor on the page, as docked)
                UpdateFreeCursor(dt);
            owner = inputtrace::kScreens;
            break;
        }
        if (!flightio::UnderWindow()) // (the autopilot flying on under the window steers)
            ReleaseSteer();
        // the pad screens of bases, dealers, NeuroNet windows and the nav map: they take their buttons first (padbases::Owns gates the generic focus /
        // cursor code below)
        padbases::Update(dt, g_menuPad,
                         g_mode == Mode::Docked    ? padbases::Where::Docked
                         : g_mode == Mode::SpaceUi ? padbases::Where::SpaceUi
                                                   : padbases::Where::Menu);
        UpdateUiNav(dt);
        UpdateFreeCursor(dt);
        cursor = true;
        if (g_mode == Mode::SpaceUi && g_pad.Pressed(XINPUT_GAMEPAD_BACK) && !padbases::Owns(XINPUT_GAMEPAD_BACK))
            fl::TapKey(VK_ESCAPE); // close the window
        else if (g_mode == Mode::Docked && g_pad.Pressed(XINPUT_GAMEPAD_BACK) && !padbases::Owns(XINPUT_GAMEPAD_BACK))
            padbases::DockedView(); // the NeuroNet, as in flight
        owner = inputtrace::kScreens;
        break;
    case Mode::Space:
        // a NeuroNet window the game has open while the mode still reads flight (gamemode's window test is cached 100 ms, then the 3-frame debounce): View
        // closes it as in space-ui. The flight dispatch is not called this frame, so the press gate keeps this View from it until the release (no map).
        if (g_pad.Pressed(XINPUT_GAMEPAD_BACK) && nnwin::OpenCommand() != 0)
        {
            ReleaseSteer();
            events::Push("pad view: close the NeuroNet window before the mode read it %s", nnwin::Close() ? "ok" : "refused");
            owner = inputtrace::kView;
            break;
        }
        // between two NeuroNet windows (a bumper's tab waits to open, or a window still slides): no ship control - the maintainer, 7 Nov 2026: RB fired
        // missiles as the next tab loaded. The same on a first open from flight until the window's root stands and the mode reads it
        // (nntabs::TakesPadFromFlight; docs\game\ui.md "The NeuroNet's window manager"). The bumpers go on stepping the tabs
        if (nnwin::Held() || room::NNWindowBusy() || nntabs::TakesPadFromFlight(nnwin::OpenCommand()))
        {
            ReleaseSteer();
            if (g_pad.Pressed(XINPUT_GAMEPAD_LEFT_SHOULDER))
                nnwin::Step(-1);
            if (g_pad.Pressed(XINPUT_GAMEPAD_RIGHT_SHOULDER))
                nnwin::Step(+1);
            owner = inputtrace::kFlightHeld;
            break;
        }
        // a Neural Net window's page standing in the window's place in flight (h2_dock.h; the world held under it in single
        // player): the presses are the page's, the ship gets none
        if (padbases::FlightPage(dt, g_menuPad))
        {
            ReleaseSteer();
            if (cursor = padbases::PageCursor(); cursor) // (the cursor on the page, as docked)
                UpdateFreeCursor(dt);
            owner = inputtrace::kScreens;
            break;
        }
        UpdateSpace(dt);
        owner = inputtrace::kFlight;
        break;
    case Mode::Cutscene:
        ReleaseSteer();
        if (g_pad.Pressed(XINPUT_GAMEPAD_A) || g_pad.Pressed(XINPUT_GAMEPAD_B))
            fl::TapKey(VK_ESCAPE);
        owner = inputtrace::kCutscene;
        break;
    }
    if (cursorRan && !cursor)
        dimouse::SetButton(0, false), dimouse::SetButton(1, false);
    cursorRan = cursor;
    return owner;
}

static void PadRest(float dt)
{
    const int owner = PadDispatch(dt);
    if (!inputtrace::Armed()) // (TEST ONLY: the bench's trace of who got each press, armed by its verb)
        return;
    u32 pressed = 0;
    for (int b = 0; b < 32; ++b)
        if (g_pad.Pressed(1u << b))
            pressed |= 1u << b;
    inputtrace::Record(owner, pressed, nnwin::OpenCommand(), room::NNWindowBusy(), ModeName(g_mode));
}

static void PadDrawFlight(void* device, bool menuOver)
{
    if (!menuOver && !hudhold::Held()) // (hud_hidden: the pad's layer goes with the HUD)
        padhud::Render(device); // the pad HUD layer (badges, legend, status line, world prompts) over the HUD
    picker::Render(device);
    wheel::Render(device);
}

static void* g_basesDevice = nullptr;
static void PadDrawBases(void* device)
{
    padbases::Draw(device);
    g_basesDevice = device;
}

// (the map's list stands over HUD 2's map and panels, which draw after the bases' pass, and under the prompts)
static void PadDrawPrompts()
{
    if (g_basesDevice)
        padmap::Draw(g_basesDevice);
    g_basesDevice = nullptr;
    promptbar::Draw();
}

static void PadFault(int phase)
{
    if (phase == 0)
        haptics::Stop(g_pad); // XInput's motors stay at their last value: the timer that ends them was the logic's
}

void PublishFrame()
{
    views::padframe = {PadRead, PadFeel, PadOptions, PadDevice, PadWatch, device::Pad, PadDied, PadModeChange, PadFillHud, PadMenuButtonDown, PadPrompts,
                       PadBotOn, UpdateSpace, PadDeviceRow, PadRest, Verb, PadDrawFlight, wgroups::Render, PadDrawBases, padmenus::Draw,
                       PadDrawPrompts, PadFault, padbases::NoHoverHelp, PadLayoutView};
    lbmod::view.offer = lbpad::Publish, lbmod::view.picker = picker::Snapshot; // (the LB layer's views: HUD 2 reads them)
    padboxes::view = {osk::Snapshot, wgroups::Snapshot}; // (the keyboard's and the groups' editor's: the same)
}
void WithdrawFrame()
{
    views::padframe = {};
    lbmod::view.offer = nullptr, lbmod::view.picker = nullptr;
    padboxes::view = {};
}

// Started by deploy.ps1 -Background (FLVIBED_BACKGROUND=1 in the game's environment): runs out of focus, muted.
static bool BackgroundTestStart()
{
    char v[8] = {};
    return GetEnvironmentVariableA("FLVIBED_BACKGROUND", v, sizeof(v)) && v[0] == '1';
}

// Debug `owners`: who holds each command down.
std::string DescribeOwners() { return "owners:" + flightio::HeldOwners(); }

std::string DescribeState()
{
    std::ostringstream o;
    const PadState& p = g_pad.Cur();
    o << "mode=" << ModeName(g_mode) << " frame=" << g_frame << "\n";
    o << "screen=" << fl::ScreenWidth() << "x" << fl::ScreenHeight() << " mouse=(" << fl::MouseX() << ","
      << fl::MouseY() << ") buttons=0x" << std::hex << fl::MouseButtons() << std::dec << " cursor='" << fl::CursorName()
      << "'\n";
    o << "base=0x" << std::hex << fl::PlayerBase() << " system=0x" << fl::PlayerSystem() << " iobj=0x"
      << reinterpret_cast<uintptr_t>(fl::PlayerIObj()) << " camera=0x" << fl::CurrentCamera() << std::dec
      << " paused=" << fl::GamePaused() << " throttle=" << fl::GetThrottle() << "\n";
    o << "pad connected=" << p.connected << " real=" << g_pad.HasRealController() << " buttons=0x" << std::hex
      << p.buttons << std::dec << " L=(" << p.lx << "," << p.ly << ") R=(" << p.rx << "," << p.ry << ") LT=" << p.lt
      << " RT=" << p.rt << " slot=" << g_pad.ActiveIndex() << " dev=" << Gamepad::DevActive() << " vendor=0x"
      << std::hex << g_pad.Vendor() << std::dec << " ignore_real=" << g_pad.ignoreReal << "\n";
    if (const std::string b = g_pad.BackendStatus(); !b.empty()) // (pad_backend 0 with SDL never started: no line)
        o << b << "\n";
    o << "dimouse: " << dimouse::Stats() << "\n";
    o << "foreground=" << (GetForegroundWindow() == fl::MainWindow())
      << " background_run=" << BackgroundTestStart()
      << " lastPad=" << g_lastPadTick << " lastMouse=" << dimouse::LastRealTick() << "\n";
    o << device::Status() << "\n";
    o << "preset=" << presets::PresetName(g_opt.padPreset) << " group=" << g_weaponGroup
      << " turret=" << g_turret << " " << g_dispatch.Status() << "\n";
    o << "held:" << flightio::HeldNames() << "\n";
    return o.str();
}

} // namespace ctl
