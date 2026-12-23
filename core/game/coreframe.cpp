// The logic's frame and draw passes (coreframe.h). The order is the one docs\module_map.tsv's frame rows record: nothing here may move without the
// fingerprint's frame order saying so. A module's place is a view (core\ui\views.h); with the pad off, the frame is the module split plan's
// "P7's priority table" (private; input_rules.h holds its rules) with no pad rows: the page's gate, then the flight or the device's row.
#include "coreframe.h"
#include "memstat.h"

#include "ai.h"
#include "aim.h"
#include "debugverbs.h"
#include "deckmode.h"
#include "depthprobe.h"
#include "dockqueue.h"
#include "handheld.h"
#include "hitlook.h"
#include "hudsize.h"
#include "dimouse.h"
#include "enabled_gate.h"
#include "envblock.h"
#include "events.h"
#include "fl.h"
#include "flexe.h"
#include "flicons.h"
#include "fontsource.h"
#include "fov.h"
#include "flight.h"
#include "flightio.h"
#include "gameclock.h"
#include "clock.h"
#include "hostcalls.h"
#include "hudhold.h"
#include "subtarget.h"
#include "hudwake.h"
#include "input_rules.h"
#include "letterworker.h"
#include "log.h"
#include "maneuver_watchdog.h"
#include "mission.h"
#include "modeflow.h"
#include "modslots.h"
#include "mprules.h"
#include "nnwin.h"
#include "patrolscan.h"
#include "prof.h"
#include "render.h"
#include "session.h"
#include "room.h"
#include "space.h"
#include "spawn.h"
#include "uitrace.h"
#include "screens/missionbox_screen.h"
#include "screens/tutorial_screen.h"
#include "screens/trade_screen.h"
#include "ui/flufaware.h"
#include "ui/hud2_kit.h"
#include "ui/hud_door.h"
#include "ui/hud_rows.h"
#include "ui/options_page.h"
#include "ui/ui.h"
#include "ui/uiopt.h"
#include "ui/views.h"
#include "ui/winplates.h"
#include "ui_buttons.h"

namespace coreframe
{
using gamemode::Mode;

static const char* ModeName(Mode m) { return gamemode::Name(m); }

// The maneuver lock's answer (a mission's Act_LockManeuvers made B / free flight do nothing, which looked like a malfunction): while the game's
// maneuvers are locked (IBehaviorManager +0xBC: space::Pilot::locked) a requested maneuver is logged and HUD 2's alert card says LOCKED BY THE
// MISSION. The request still goes to the game, which refuses it itself. The log line at most once a second per action (a held key repeats).
bool LockAnswer(const char* what)
{
    space::Pilot p;
    if (!space::ReadPilot(p) || !p.locked)
        return false;
    static const char* lastWhat = nullptr;
    static DWORD lastAt = 0;
    const DWORD now = GetTickCount();
    if (what != lastWhat || now - lastAt > 1000)
        events::Push("maneuvers locked: %s refused%s", what, huddoor::LockNotice() ? "" : " (HUD 2 not shown)");
    else
        huddoor::LockNotice();
    lastWhat = what, lastAt = now;
    return true;
}

void OnKeyCmd(int cmd, bool down)
{
    subtarget::OnKey(cmd, down); // (every command, a pad's tap too: the part keys the hidden target panel had no word of)
    if (flightio::InTap() || !down || g_mode != Mode::Space)
        return;
    const char* what = cmd == fl::USER_MANEUVER_FREE_FLIGHT ? "free flight"
                       : cmd == fl::USER_MANEUVER_FORMATION ? "formation"
                       : cmd == fl::USER_MANEUVER_DOCK      ? "dock"
                       : cmd == fl::USER_MANEUVER_GOTO      ? "goto"
                                                            : nullptr;
    if (what)
        LockAnswer(what);
    // (hud_prompts: the lanes show after the player acts; hud_fade CONTEXTUAL: what the action touches wakes)
    const bool target = cmd == fl::USER_CLEAR_TARGET || cmd == fl::USER_NEXT_ENEMY || cmd == fl::USER_CLOSEST_ENEMY;
    huddoor::NoteAction(what ? hudwake::Maneuver
                        : cmd == fl::USER_CRUISE || cmd == fl::USER_MANEUVER_ENGINEKILL ? hudwake::Cruise
                        : target ? hudwake::TargetChg
                                 : 0u,
                        cmd);
}

// The log's ENVIRONMENT display line (core\envblock.h), at the first frame and at every size change: the screen size, the
// window mode from the game window's own style, and which Direct3D DLLs run, from the game folder (a wrapper) or the system.
static void LogDisplayEnvironment(int w, int h)
{
    envblock::DisplayFacts f;
    f.width = w, f.height = h;
    if (const HWND win = fl::MainWindow())
    {
        f.window = true;
        f.caption = (GetWindowLongA(win, GWL_STYLE) & WS_CAPTION) == WS_CAPTION;
        RECT r = {};
        MONITORINFO mi = {sizeof(mi)};
        if (GetWindowRect(win, &r) && GetMonitorInfoA(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &mi))
            f.coversMonitor = r.left <= mi.rcMonitor.left && r.top <= mi.rcMonitor.top && r.right >= mi.rcMonitor.right &&
                              r.bottom >= mi.rcMonitor.bottom;
    }
    for (const char* name : {"d3d8.dll", "d3d9.dll", "dxwrapper.dll", "ddraw.dll", "dxgi.dll", "d3d11.dll"})
        if (const HMODULE m = GetModuleHandleA(name))
        {
            char path[MAX_PATH] = {};
            GetModuleFileNameA(m, path, MAX_PATH);
            f.d3d.push_back(std::string(name ? name : "") + (envblock::InFolder(path, DllDir()) ? " (game folder)" : " (system)"));
        }
    Log("%s", envblock::DisplayLine(f).c_str());
}

// The player ship's state once a second, as an event when it changed (hull to 0.1 %, shield to 1 %, consumables): the run's own track, comparable
// with the footage's HUD scans, per section of a mission.
int ApplySize()
{
    static handheld::Facts facts;
    static handheld::Verdict verdict;
    static bool read = false;
    const float W = static_cast<float>(fl::ScreenWidth()), H = static_cast<float>(fl::ScreenHeight());
    if (!read)
        facts = handheld::Read(), read = true, facts.W = -1;
    if (W != facts.W || H != facts.H)
    {
        facts.W = W, facts.H = H;
        verdict = handheld::Decide(facts);
        Log("hud_size: automatic reads %s at %.0fx%.0f (%s; model '%s', board '%s')", verdict.preset == hudsize::Large ? "large" : "normal",
            W, H, verdict.why, facts.systemProduct.c_str(), facts.boardProduct.c_str());
        LogDisplayEnvironment(static_cast<int>(W), static_cast<int>(H));
    }
    // (a preset HUD 2 lays out as another on this screen draws as that one: hudsize OnScreen; the classic HUD keeps the preset)
    const int preset = hudsize::Resolve(opts.hudSize, verdict.preset);
    return hudsize::Apply(hudsize::OnScreen(preset, huddoor::SizeSameAs(preset, W, H)), H, opts.textSize);
}

static void TrackSelf()
{
    static DWORD next = 0;
    static char last[96] = {};
    const DWORD now = GetTickCount();
    if (now < next)
        return;
    next = now + 1000;
    ai::Self s;
    if (!ai::ReadSelf(s) || s.hull <= 0) // (docking / docked reads hull 0; a death has its own event)
        return;
    char line[96];
    sprintf_s(line, "self hull=%.3f shield=%.2f nano=%d batt=%d cm=%d", s.hull, s.shield, s.nanobots, s.batteries,
              space::PlayerCountermeasures());
    if (strcmp(line, last) == 0)
        return;
    strcpy_s(last, line);
    events::Push("%s", line);
}

// Only flight HUD windows open (the arrow cursor then comes from the cursor resting on the HUD or an object, not from a NeuroNet window taking the
// mouse). Unknown HUD = false.
static bool OnlyHudOpen()
{
    if (g_hudRoots.empty())
        return false;
    const std::vector<uintptr_t> roots = ui::VisibleRoots();
    return std::all_of(roots.begin(), roots.end(), [](uintptr_t r)
                       { return std::find(g_hudRoots.begin(), g_hudRoots.end(), r) != g_hudRoots.end(); });
}

// The flight view for the mode: only the flight HUD's windows and boxes over the flight are open. The cargo demand is one: the game switches to the
// arrow for it, but neither pauses nor hides its own HUD, and the box closes by itself 20 s on while the player may be under fire - so it is flight,
// not a NeuroNet window (the flight HUD, the pad's flight). OnlyHudOpen stays the cursor's test: the box keeps the cursor shown.
static bool FlightViewOnly()
{
    if (g_hudRoots.empty())
        return false;
    // (... and so is a window HUD 2 draws over the flight: the trade, the cargo scan. The game's own is none: without HUD 2 it stays a window over the flight)
    const uintptr_t trade = tradescreen::OverFlight(), caught = winplates::Caught();
    const std::vector<uintptr_t> roots = ui::VisibleRoots();
    return std::all_of(roots.begin(), roots.end(), [trade, caught](uintptr_t r) {
        return std::find(g_hudRoots.begin(), g_hudRoots.end(), r) != g_hudRoots.end() || missionboxscreen::IsDropForm(static_cast<u32>(r)) || (trade && r == trade) || (caught && r == caught);
    });
}

// HUD hit-test suppression (HostApi::SetHudHitSuppression).
static bool g_hudSuppressed = false;
static bool g_hudRootsChanged = false;

static void SetHudSuppression(bool on)
{
    if (!hostcalls::g.SetHudHitSuppression)
        return;
    if (on == g_hudSuppressed && !(on && g_hudRootsChanged))
        return;
    g_hudSuppressed = on;
    g_hudRootsChanged = false;
    // FLvibed's own click box (HUD 2's hotspots, the goal panel's rows: a top-level root of the host's) stays clickable while the autopilot flies: the
    // keyboard and mouse player's clicks on it are meant, the autopilot being identical on both devices
    std::vector<uintptr_t> roots;
    for (uintptr_t r : g_hudRoots)
        if (_stricmp(ui::ControlName(r), "FLvibedHud2Hotspots") != 0)
            roots.push_back(r);
    hostcalls::LeaveOutOfHitTest(hostcalls::kHitFlight, roots.data(), on ? static_cast<int>(roots.size()) : 0);
    aim::SetHudTransparent(on && !g_hudRoots.empty());
}

// The shared draw kit's fonts and icon sheets go with core's frame: the kit draws for the pad and the options page with the HUD
// module off too (audit 65e F2). Their one caller (both are idempotent).
void Stop()
{
    {
        char cost[1024]; // the session's cost, for a player's report (log.h CostLine: ten scopes)
        perf::CostLine(cost, sizeof(cost));
        Log("%s", cost);
    }
    SetHudSuppression(false);
    hudhold::GiveBack();
    uitrace::Stop();
    hud2kit::Shutdown();
    flicons::Shutdown();
    fontsrc::Stop(); // (its fetch worker, started only with hud_font_source 2 or 3)
    letterworker::Stop(); // (started with the first letter a face lacks)
    hitlook::Stop(); // (its worker, started by the shield cue's Prepare, joined; the looks freed)
    space::StopRoundTables();
    space::StopSystemZones();
}

// The frame of the last under-HUD pass: the shield cue draws there (screen-edge effects under the HUD, as Destiny and Apex Legends layer theirs);
// without that pass (hook refused) it falls back to the overlay.
static u32 g_underHudFrame = 0;
static bool g_menuOver = false; // a modal menu over the flight under ui_style 1 (this frame's under-HUD pass)
static bool g_padOwns = false;  // the pad is the device, as this frame's OnFrame found it

static void* Device() { return hostcalls::g.GetD3DDevice ? hostcalls::g.GetD3DDevice() : nullptr; }
static bool InFlight() { return g_mode == Mode::Space || g_mode == Mode::SpaceUi; }

void OnRenderUnderHud()
{
    perf::Scope perfPass("OnRenderUnderHud");
    space::EndFrame(); // (normally done: a fault inside OnFrame skips its destructors) - the passes scan fresh
    g_underHudFrame = g_frame;
    // With the pad's cursor hidden the game's hover sits on one control and FLvibed's hit test on another, and each rewrites the one ToolTip: on a still job
    // board "Kill Ships" and "Accept Job." swapped on screen, read frame by frame. Before the UI draws, so neither reaches the screen.
    if (views::padframe.NoHoverHelp && views::padframe.NoHoverHelp())
        ui::HideHoverHelp();
    void* device = Device();
    depthprobe::UnderHud(device); // (TEST ONLY: one compare unless `depthprobe on` armed it)
    // Extended HUD 2's modal menus in space (ui_style 1: pause, save / load, Options, confirm): the whole flight HUD - the game's, HUD 2, the pad HUD
    // layer, the cues - goes under the scrim, back the frame the menu closes. False under ui_style 0 and without the HUD
    // (each call a root of the HUD 2 profile, prof.h: TEST ONLY, one test each while it is off)
    {
        prof::Scope pf("under.hud", prof::kRoot);
        g_menuOver = huddoor::UnderBegin(device, opts.enabled && InFlight(), g_mode == Mode::Space, g_padOwns);
    }
    // the hosted FLVIBED options page's opaque base under the Options window (before its glass / art)
    {
        prof::Scope pf("under.options", prof::kRoot);
        options_page::RenderUnder(device);
    }
    // Extended HUD 2: the windows' art hidden / restored and their glass under the UI pass (any mode: restores); on the classic HUD the prompt lane's geometry
    {
        prof::Scope pf("under.end", prof::kRoot);
        huddoor::UnderEnd(device, opts.enabled && InFlight() && !g_menuOver, opts.enabled, g_padOwns);
    }
    hudhold::BeforeUi(); // (hud_hidden: the game's chat and comm windows, after HUD 2's own hides)
    // the per-frame UI trace (a test aid, off unless armed): last, so it records what the UI pass is about to draw, every hide of this frame applied
    uitrace::Frame();
}

static void FaultNow(int where);

void OnWorldDone(void* camera, bool third)
{
    perf::Scope perfPass("OnWorldDone");
    depthprobe::WorldDone(camera, third); // (TEST ONLY: one compare unless `depthprobe on` armed it)
    // HUD 2's in-world list, in the chase / turret / rear cameras' pass alone. `third` is the router's test of the return address
    // (router.cpp WorldPassHook): under a hook that sits over the pass and calls it from its own code - FLUF's way - the address is
    // that hook's, `third` reads false and the list stands down (the frame draws its hoops over everything, as ever). Not under a
    // modal menu (the last under-HUD pass's)
    if (third && opts.enabled && InFlight() && !(g_menuOver && g_frame - g_underHudFrame <= 2))
        huddoor::WorldDone(Device());
}

void OnRenderOverlay()
{
    FaultNow(2);
    hudhold::AfterUi();
    perf::Scope perfPass("OnRenderOverlay");
    uitrace::OverlayBegin(); // (the UI trace's record of HUD 2's texts in this pass: nothing unless armed)
    space::EndFrame(); // as OnRenderUnderHud
    const views::PadFrameView& pad = views::padframe;
    if (!pad.Read)
        render::SetDevice(Device());
    if (opts.enabled && InFlight())
    {
        void* device = Device();
        // (under an Extended HUD 2 modal menu: the cues, HUD 2 (its own gate) and the pad HUD layer stay under the scrim)
        const bool menuOver = g_menuOver && g_frame - g_underHudFrame <= 2;
        {
            prof::Scope pf("over.hud", prof::kRoot); // (each call a root of the HUD 2 profile, prof.h)
            huddoor::Overlay(device, menuOver, g_frame - g_underHudFrame > 2);
        }
        if (!menuOver) // the autopilot button's picture on the game's bar, under the pad's signs and every panel of ours
        {
            prof::Scope pf("over.bar", prof::kRoot);
            views::BarDraw();
        }
        if (pad.DrawFlight)
        {
            prof::Scope pf("over.pad.flight", prof::kRoot);
            pad.DrawFlight(device, menuOver); // the pad HUD layer over the HUD, then the flight modals (one open at a time by their buttons)
        }
        {
            prof::Scope pf("over.goalpanel", prof::kRoot);
            views::PanelRender(device);
        }
        if (pad.DrawGroups)
        {
            prof::Scope pf("over.pad.groups", prof::kRoot);
            pad.DrawGroups(device);
        }
    }
    if (opts.enabled && (g_mode == Mode::Docked || g_mode == Mode::SpaceUi) && pad.DrawBases) // the bases' strip and the dealers' line, the nav map's list
    {
        prof::Scope pf("over.pad.bases", prof::kRoot);
        pad.DrawBases(Device());
    }
    if (pad.DrawMenus)
    {
        prof::Scope pf("over.pad.menus", prof::kRoot);
        pad.DrawMenus(); // the New Game prompt, the load screens' tags, the OSK over the game's menu screens
    }
    {
        prof::Scope pf("over.speedrun", prof::kRoot);
        if (!hudhold::Held()) // (its timer goes with the HUD; its start prompt stands over menus alone)
            modslots::Draw(modslots::kSpeedrun); // speedrun mode's HUD timer (pad and keyboard alike)
    }
    {
        prof::Scope pf("over.strip", prof::kRoot);
        huddoor::Strip(Device()); // Extended HUD 2's docked overlay
    }
    if (pad.DrawPrompts)
    {
        prof::Scope pf("over.pad.prompts", prof::kRoot);
        pad.DrawPrompts(); // the shared prompt bar (every pad screen sets it per frame)
    }
    {
        prof::Scope pf("over.options", prof::kRoot);
        options_page::Draw(); // the FLVIBED OPTIONS page over everything while it is open
    }
    {
        prof::Scope pf("over.top", prof::kRoot);
        huddoor::Top(Device()); // HUD 2's cursor and tooltips, over all of it
    }
    uitrace::OverlayEnd();
}

// Before every device Reset (the host's Reset hook): every DEFAULT pool object this logic holds goes. Textures are MANAGED (they survive); the renderer's resolve target (render::ResolveBackBuffer)
// and whatever was handed to render::AtDeviceLost go in render::OnDeviceLost. No pass holds anything of the device's states after it (render_state.h).
void OnDeviceLost() { render::OnDeviceLost(); }

// A frame-rate cap for test games: debug command `fpscap <fps>` (0 = off, the default; never a player setting). Waits at the start of the frame until
// 1 / fps has passed since the last one - a high-resolution waitable timer where Windows has one (Windows 10 1803+), else Sleep(0) spins on the
// performance counter. 1..1000 fps (from 1: the world step's probe flies at 3, tests\game\worldstep_probe.ps1).
static int g_fpsCap = 0;
int FpsCap(int fps)
{
    if (fps >= 0)
        g_fpsCap = fps > 0 ? std::max(1, std::min(fps, 1000)) : 0;
    return g_fpsCap;
}
static void CapFrame()
{
    static LARGE_INTEGER freq = {}, last = {};
    if (!freq.QuadPart)
        QueryPerformanceFrequency(&freq);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (g_fpsCap > 0 && last.QuadPart)
    {
        const LONGLONG period = freq.QuadPart / g_fpsCap;
        const LONGLONG due = last.QuadPart + period;
        static HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 0x00000002 /* HIGH_RESOLUTION */, TIMER_ALL_ACCESS);
        const LONGLONG left = due - now.QuadPart;
        if (left > 0 && timer)
        {
            // (the timer in 100 ns units, negative = relative; 0.5 ms short, the rest spun)
            LARGE_INTEGER rel;
            rel.QuadPart = -std::max<LONGLONG>(0, left * 10000000 / freq.QuadPart - 5000);
            if (rel.QuadPart < 0 && SetWaitableTimer(timer, &rel, 0, nullptr, nullptr, FALSE))
                WaitForSingleObject(timer, 1100); // (a period is at most 1 s: 1 fps)
        }
        for (QueryPerformanceCounter(&now); now.QuadPart < due; QueryPerformanceCounter(&now))
            Sleep(0);
        // (a frame that ran long resets the schedule: no catching up with short frames)
        last.QuadPart = now.QuadPart - due > period ? now.QuadPart : due;
        return;
    }
    last = now;
}

// The world's step clamp in single player, read from the game: Common.dll's physics step (HDE 0.7.1 0x0628CA80, called by
// its Update 0x062899C0) steps the world by min(dt, 0.0999 s) once a frame; multiplayer sub-steps the whole dt in 0.0999 s
// pieces (docs\game\engine.md "Frame / game state", verified in game 3 Dec 2026). The single-player branch's
// `fcomp qword [C]; fnstsw ax; test ah,41h; jnz +0A; fld qword [C]; fstp dword [esp+0Ch]` holds C twice: both operands must
// be one address and the double a plausible step, else 0 (no clamp: WorldSec runs with the game clock), logged once.
// Unique in the HDE 0.7.1, HDE repository, vanilla v1.0 and FrontierSpace 1.75.6 Common.dll (vanilla 0x1000 higher).
static double WorldStepMax()
{
    static double v = -1;
    if (v >= 0)
        return v;
    if (!GetModuleHandleA("common.dll"))
        return 0; // (not loaded yet: asked again next frame)
    static const char kSig[] = "DC 1D ?? ?? ?? ?? DF E0 F6 C4 41 75 0A DD 05 ?? ?? ?? ?? D9 5C 24 0C 8B 54 24 0C 8B 4E 18 52 E8";
    const uintptr_t a = hk::FindModuleData("common.dll", kSig, 2), b = hk::FindModuleData("common.dll", kSig, 15);
    double c = 0;
    v = a && a == b && debug::SafeRead(a, &c, sizeof(c)) && c >= 0.001 && c <= 1.0 ? c : 0;
    if (v > 0)
        Log("world step: single player's physics step at most %.4f s a frame (common.dll)", v);
    else
        Log("world step: the physics step's clamp not found in common.dll: the world clock runs unclamped");
    return v;
}

// TEST ONLY: the world step's recorder (debug `steprec <frames>`; tests\game\worldstep_probe.ps1): one row a frame into
// FLStepRec.tsv beside the log - the wall clock, the dt this frame got and the game's FrameDt / raw dt, both clocks,
// the clamp read above, the player's position and speed at full float precision - then a DONE line.
static FILE* g_stepRec = nullptr;
static int g_stepRecLeft = 0;
int StepRec(int frames)
{
    if (frames < 0)
        return g_stepRecLeft;
    if (g_stepRec)
        fclose(g_stepRec), g_stepRec = nullptr;
    g_stepRecLeft = 0;
    if (frames == 0)
        return 0;
    g_stepRec = _fsopen((DllDir() + "FLStepRec.tsv").c_str(), "w", _SH_DENYNO);
    if (!g_stepRec)
        return -1;
    fputs("frame\tqpc_s\tdt\tframe_dt\traw_dt\tgame_s\tworld_s\tclamp\tmp\tpaused\tx\ty\tz\tspeed\n", g_stepRec);
    g_stepRecLeft = std::min(frames, 100000);
    return g_stepRecLeft;
}
static void StepRecFrame(double dtd)
{
    if (!g_stepRec || g_stepRecLeft <= 0)
        return;
    fl::Kinematics k = {};
    const bool in = fl::PlayerKinematics(k);
    fprintf(g_stepRec, "%u\t%.6f\t%.6f\t%.6f\t%.6f\t%.6f\t%.6f\t%.6f\t%d\t%d\t%.4f\t%.4f\t%.4f\t%.4f\n", g_frame,
            static_cast<double>(flclock::CostTicks()) / static_cast<double>(flclock::CostTicksPerSec()), // (real time)
            dtd, Mem<double>(exe::FrameDt), Mem<double>(exe::FrameDtRaw), gameclock::NowSec(), gameclock::WorldSec(), WorldStepMax(),
            space::Multiplayer() ? 1 : 0, fl::GamePaused() ? 1 : 0, in ? k.pos[0] : 0.0f, in ? k.pos[1] : 0.0f,
            in ? k.pos[2] : 0.0f, in ? sqrtf(k.vel[0] * k.vel[0] + k.vel[1] * k.vel[1] + k.vel[2] * k.vel[2]) : -1.0f);
    if (--g_stepRecLeft == 0)
    {
        fputs("DONE\n", g_stepRec);
        fclose(g_stepRec);
        g_stepRec = nullptr;
    }
}

static int g_testFault = 0;
void TestFault(int where) { g_testFault = where; }
std::string FaultCommand(std::istream& in)
{
    std::string what, where;
    in >> what >> where;
    std::string reply;
    if (modslots::FaultVerb(what, where, reply))
        return reply;
    TestFault(what == "draw" ? 2 : 1);
    return "fault armed";
}
static void FaultNow(int where)
{
    if (g_testFault != where)
        return;
    g_testFault = 0;
    *static_cast<volatile int*>(nullptr) = 0;
}

static void ReleaseHeld(int) { flightio::ReleaseAll(); }
static void ShowHud(int) { hudhold::GiveBack(); }

void OnFault()
{
    modslots::GiveBack(); // a module stopped in the frame the entry faulted: no next frame would do it
    for (int phase = 0; phase < 2; ++phase)
    {
        if (const modslots::Module* hud = modslots::g[modslots::kHud]; hud && hud->Fault)
            modslots::Try(hud->Fault, phase);
        if (views::padframe.Fault)
            modslots::Try(views::padframe.Fault, phase);
        for (int s = 0; s < modslots::kSlots; ++s)
            if (s != modslots::kHud && modslots::g[s] && modslots::g[s]->Fault)
                modslots::Try(modslots::g[s]->Fault, phase);
    }
    modslots::Try(ReleaseHeld, 0);
    modslots::Try(ShowHud, 0);
}

// OnFrame's input rows, each timed under its own name (log.h perf::Scope: the cost line names what the frame spends)
static void ApFly(float dt)
{
    perf::Scope ps("ApFly");
    views::ApFly(dt);
}
static void PadRest(const views::PadFrameView& pad, float dt)
{
    perf::Scope ps("pad.Rest");
    pad.Rest(dt);
}

// What stands over the game's maneuver bar this frame, told to the autopilot's button on it (ui_buttons.h BarOver)
static void BarSays(bool flight)
{
    BarOver o;
    o.flight = flight, o.paused = !exe::GamePaused.ok() || fl::GamePaused(), o.window = !nnwin::NoWindow(), o.options = options_page::IsOpen();
    o.hidden = hudhold::Held(), o.hud2 = huddoor::FlightHud();
    o.scene = !exe::IsPlayerInCutscene.ok() || hk::Call<int(__cdecl*)()>(exe::IsPlayerInCutscene) != 0;
    views::BarSays(o);
}

void OnFrame(double dtd)
{
    FaultNow(1);
    modslots::GiveBack(); // a module stopped by a fault: what it changed goes back, outside the scene, no module on the stack
    // first, before this function's own clamp: every reader this frame sees this frame's time. The game passes its dt on through a pause (read in game: 1.5 s in
    // 1.5 s), and game time stands still there. The NeuroNet pause stops the world only (GamePaused says no here): game time runs on, world time stands
    // still (gameclock.h WorldHeld)
    gameclock::HoldSpeech(fl::VoicesCanStand() && (fl::GamePaused() || gameclock::WorldHeld(flclock::WallMs())), flclock::WallSec()); // (both pauses stop the voices: input.cpp SoundFrame)
    if (!fl::GamePaused())
    {
        gameclock::Advance(dtd);
        gameclock::AdvanceWorld(dtd, space::Multiplayer() ? 0.0 : WorldStepMax(), gameclock::WorldHeld(flclock::WallMs())); // (multiplayer steps the whole dt)
    }
    StepRecFrame(dtd);
    CapFrame();
    perf::NewFrame();
    prof::NewFrame(); // (the HUD 2 profile's frame, TEST ONLY: one test while it is off)
    perf::Scope perfFrame("OnFrame");
    const views::PadFrameView& pad = views::padframe;
    views::BarUpdate(); // the bar's autopilot button state to the host
    // The frame's memo of the space scans (space.h BeginFrame): on for this function's run only - the game does not simulate inside it; render passes
    // and debug commands outside it scan fresh.
    space::BeginFrame();
    struct EndMemo
    {
        ~EndMemo() { space::EndFrame(); }
    } endMemo;
    ++g_frame;
    render::TakeLetters(); // (before anything is laid out)
    // the rounds' shield damage tables on a worker from the first frame (launch): no flight frame reads a file for them. Once
    // started this is one compare; after Stop the next frame starts them again
    space::LoadRoundTables();
    // the player's system's zone tables (and the systems it leads to) on a worker when the system changes: no first use
    // in a system parses its file on this thread (audit 317_)
    space::PrepareSystemZones();
    huddoor::Frame(); // the door's counter of HUD 2's calls under the classic HUD
    tradescreen::Step(); // which trade it is: before the page asks (modules\hud\src\h2_menus_trade.cpp)
    // A new game (a save load, New Game, the load after a death - each loads a fresh Content.dll): mission.cpp's memory of the last script / objective
    // and the shown objectives was the game before's. Before anything this frame asks it. A logic (re)start forgets nothing: its memory starts empty.
    {
        static bool seen = false;
        static u32 lastLoads = 0;
        const u32 loads = hostcalls::g.GameLoads ? hostcalls::g.GameLoads() : 0;
        if (seen && loads != lastLoads)
        {
            mission::ForgetGame();
            views::ApForgetGame(); // (the goal queue's story memory is the game's too)
            events::Push("game-load %u: mission memory forgotten", loads);
        }
        seen = true;
        lastLoads = loads;
    }
    const float dt = Clampf(static_cast<float>(dtd), 0.0f, 0.25f);
    flightio::SetFrameDt(dt);
    if (pad.Read)
    {
        perf::Scope ps("pad.Read");
        pad.Read(dt); // the flight options, the pad's read, the press gates
    }
    flightio::TickSteerRelease();
    mprules::Update(); // multiplayer: the server's word on the autopilot (new chat lines only)
    ai::Update();
    dockq::Watch(); // `dockq watch on`: the dock queues per frame into the log (one test when off)
    // the formation memory: each docking entry's formation at its first appearance (the queue countdown's QUEUED for a
    // follower whose leader has gone; a load resets it)
    dockq::Observe(hostcalls::g.GameLoads ? hostcalls::g.GameLoads() : 0);
    patrolscan::Frame(hostcalls::g.GameLoads ? hostcalls::g.GameLoads() : 0);
    spawn::CheckClearAt(ai::PlayerHealth()); // `spawn clearat`: test spawns go at a hull threshold (no harness lag)
    space::InvalidateFrame();                // that may have despawned ships (spawn.cpp knows nothing of the memo)
    TrackSelf();
    if (InFlight())
        mwatch::Frame(); // a stalled formation / goto / dock is issued again (setting maneuver_watchdog)
    modslots::Frame(modslots::kNpc, static_cast<float>(dtd), ModeName(g_mode), fl::GamePaused());
    flight::RecordFrame();
    debug::Frame();
    {
        prof::Scope pf("upd.options", prof::kRoot); // (a root of the HUD 2 profile, prof.h, as the other upd.* below)
        options_page::Update(dt); // the options page's input and hosting state, before the pad flight / menu code
    }
    flufaware::Update(dt, opts.flufWindows); // FLUF's windows from the HUD bus (no FLUF: nothing), before every reader
    {
        prof::Scope pf("upd.cues", prof::kRoot);
        huddoor::Cues(dt, InFlight(), views::ApActive());
    }
    if (pad.Feel)
        pad.Feel(); // the pad's vibration: before the enabled check below, so turning the module off silences it
    if (InFlight())
        space::TrackRounds(); // learns which incoming rounds hit (the damage model's hit chance)
    if (hostcalls::g.SetRawMouse)
        hostcalls::g.SetRawMouse(opts.mouseRaw);
    fov::Frame();
    if (!enabled_gate::AnyRuns(enabled_gate::Read(opts.enabled)))
    {
        hostcalls::CursorHide(hostcalls::kCursorHideIdle, false); // (the idle cursor's fail-safe: a disabled logic never leaves it hidden)
        hudhold::Frame(false);
    BarSays(false);
        return;
    }

    const u32 now = GetTickCount();
    // The UI's settings as its modules read them (uiopt.h): the registry's values, copied each frame.
    {
        if (pad.Options)
            pad.Options();
        uiopt::UiOptions& u = uiopt::Get();
        u.textSize = ApplySize(); // (hud_size; the player's own text_size stays theirs)
        {
            prof::Scope pf("upd.gametext", prof::kRoot);
            huddoor::GameText(g_mode == Mode::Menu);
        }
        const hudrows::Values& h = hudrows::g;
        u.hudStyle = huddoor::Style(), u.hudFade = h.hudFade, u.hudOpacity = h.hudOpacity;
        const hudparts::Mask& parts = hudrows::Parts(); // (a part that is off: its setting reads as off, whatever it says; hudparts.h "NO ELEMENT")
        u.hudNumbers = hudparts::Off(parts, "nums") ? 2 : h.hudNumbers, u.hudThreats = !hudparts::Off(parts, "list");
        u.hudContext = hudparts::Off(parts, "keys") ? 1 : h.hudContext, u.hudPrompts = h.hudPrompts, u.hudAlerts = !hudparts::Off(parts, "alerts");
        u.hudInfo = h.hudInfo;
        u.hudWireframes = h.hudWireframes, u.hudTransition = h.hudTransition;
    }
    if (pad.Device)
        pad.Device(dt, g_mode == Mode::Space);
    // A new flight - the player ship appeared or changed: a launch, or a save load, also one started from inside a flight that never passes the main
    // menu: the objective is re-read from the game's own copy (the hooked one was the previous save's). (The game clears the target itself on a load.)
    {
        static u32 lastShip = 0;
        const u32 ship = space::PlayerShipId();
        if (ship != lastShip)
        {
            if (ship && hostcalls::g.ObjectiveReread)
                hostcalls::g.ObjectiveReread();
            lastShip = ship;
        }
    }
    if (pad.Watch)
        pad.Watch(now);
    const bool padOwns = pad.Owns && pad.Owns();
    g_padOwns = padOwns;

    // the mode's debounce (core\game\modeflow.h)
    static modeflow::ModeDebounce debounce;
    // Player death (Freelancer switches to its death camera).
    {
        static bool dead = false;
        const bool nowDead = fl::CamDeath() && fl::CurrentCamera() == fl::CamDeath();
        if (nowDead && !dead)
        {
            events::Push("player-death");
            if (pad.Died)
                pad.Died();
            // the autopilot's own hull-0 stop normally came a frame earlier; this one ends the objective mode on a death whatever the hull read
            views::ApStop("player died");
        }
        dead = nowDead;
    }
    // The game's sequences (dock, launch, jump, lane) lock the player out by the ship's control exclusion; a sequence cut short leaves it set. Every
    // change is an event, with the camera.
    {
        static int lastExclusion = -2;
        const int exclusion = space::PlayerControlExclusion();
        if (exclusion != lastExclusion)
        {
            const u32 cam = fl::CurrentCamera();
            events::Push("control-exclusion %d -> %d camera=%s", lastExclusion, exclusion,
                         exe::CamDocking.is(cam)    ? "docking"
                         : exe::CamCutscene.is(cam) ? "cutscene"
                                                    : "other");
            lastExclusion = exclusion;
        }
    }
    const Mode detected = gamemode::Detect(FlightViewOnly, gamemode::SpaceWindowOpen);
    const Mode mode = debounce.Step(detected, g_mode);
    if (mode != g_mode)
    {
        Log("mode %s -> %s", ModeName(g_mode), ModeName(mode));
        events::Push("mode %s -> %s", ModeName(g_mode), ModeName(mode));
        // what the mod costs here, for a player's report (log.h CostLine): the mode its slow-frame line names, and the cost at
        // most every ten minutes, on a mode change (no per-frame work)
        perf::SetTag(ModeName(mode));
        if (perf::CostLineDue())
        {
            char cost[1024];
            perf::CostLine(cost, sizeof(cost));
            Log("%s", cost);
        }
        // the memory once per system the player enters, read at a mode change (core\memstat.h; a jump passes one)
        static u32 memSystem = 0;
        if (const u32 sys = fl::PlayerSystem())
            if (sys != memSystem)
            {
                memSystem = sys;
                char mem[192];
                if (memstat::Line(mem, sizeof(mem), "a new system"))
                    Log("%s", mem);
            }
        // what the change does is modeflow::ModeChange's; the order below is the effects' order
        const modeflow::ModeChangeEffects fx = modeflow::ModeChange(g_mode, mode);
        if (fx.notifyMenu)
            views::ApNoteMenu();
        if (fx.rereadObjective && hostcalls::g.ObjectiveReread)
            hostcalls::g.ObjectiveReread();
        if (fx.releaseHeld)
            flightio::ReleaseAll();
        if (fx.padModeChange && pad.ModeChange)
            pad.ModeChange(g_mode, mode); // reads g_hudRoots: before they go below
        if (fx.closeGoalPanel)
            views::PanelClose();
        if (fx.clearHudRoots)
            g_hudRoots.clear();
        if (fx.stopAutopilot)
            views::ApStop(fx.stopAutopilot);
        g_mode = mode;
    }
    views::ApDockSkip(dt, g_mode == Mode::Cutscene);

    // the session's mode per save, speedrun mode's clock / split detector / LiveSplit client and the HUD timer's bests: every frame, whatever the device
    {
        perf::Scope ps("session");
        session::Update(dt, ModeName(g_mode));
    }
    {
        perf::Scope ps("speedrun");
        modslots::Frame(modslots::kSpeedrun, dt, ModeName(g_mode), fl::GamePaused());
    }
    // HUD 2 (modules\hud\docs\UI_HUD2.md): its state and data, the native HUD switch's decision, the HUD bus - every frame
    bool flyingFree = false; // free flight with nothing over it: no pause, no box of the pad's, the goal panel's or the game's
    {
        views::HudContext hc;
        hc.space = g_mode == Mode::Space;
        hc.spaceUi = g_mode == Mode::SpaceUi;
        hc.cutscene = g_mode == Mode::Cutscene;
        hc.pad = padOwns;
        hc.autopilot = views::ApActive();
        hc.apKnown = views::ApPresent() && (uiopt::Get().apHints || session::Current() == session::ASSISTED);
        // a box over the flight with the pad (the cargo demand: the game's arrow up, flight by FlightViewOnly): its prompt bar takes A and B, so the context
        // line steps aside as for the picker - its B / X holds were not true while the box stood
        // (the trade window over the flight has them too)
        const bool flightBox = padOwns && detected == Mode::Space && (missionboxscreen::DropFormUp() || tradescreen::OverFlight() || winplates::Caught());
        hc.modal = views::PanelOpen();
        if (pad.FillHud)
            pad.FillHud(hc); // (sets modal from the pad's own windows)
        hc.modal |= flightBox;
        {
            prof::Scope pf("upd.flight", prof::kRoot);
            huddoor::Flight(dt, hc);
        }
        prof::Scope pf("upd.cursor", prof::kRoot);
        flyingFree = opts.enabled && g_mode == Mode::Space && detected == Mode::Space && !fl::GamePaused() && !hc.modal;
        huddoor::Cursor(dt, padOwns, flyingFree, OnlyHudOpen);
    }
    tutorialscreen::Frame(padOwns); // (the story's box in the game's own window: nothing while none stands)
    // The goal panel, every device (its keyboard + mouse form's keys, clicks and click box; after HUD 2, which stood its own click box down while the
    // panel is open)
    {
        prof::Scope pf("upd.goalpanel", prof::kRoot);
        views::PanelTick(dt);
    }
    // The NeuroNet press held through a slide (the pad's bumpers, HUD 2's strip) is sent here, once a frame whatever the modules: with only HUD 2's strip ticking
    // it, a bumper in a slide with the HUD module off held a press nothing sent, and the pad's flight stood down for good (audit 65e F1). Before the pad reads it.
    nnwin::Frame(dt);
    // hud_hidden's one answer for this frame's passes (hudhold.h): after the press above, so a window it opens stands over the HUD shown
    hudhold::Frame(flyingFree && !flufaware::InputWindowOpen());
    BarSays(opts.enabled && g_mode == Mode::Space && detected == Mode::Space);
    // HUD 2 over the menus and rooms: the skin's switch and the docked overlay's - every frame. Classic (hud_style 0) is classic everywhere.
    {
        perf::Scope ps("huddoor::Skin");
        prof::Scope pf("upd.skin", prof::kRoot);
        huddoor::Skin(dt, padOwns, opts.enabled, g_mode == Mode::Docked || detected == Mode::Docked); // (the raw signal too: the docked strip came 3 frames late)
    }
    // The open options page owns the pad and the keys: no flight / menu pad dispatch. Its ownership outlasts its close until every button is up: the
    // press that closed it reached the menu and base code in the same frame and again as a fresh edge of padmenus' own pad reader.
    static bool pageLatch = false;
    const bool pageHolds = inputrules::PageHolds(options_page::WantsInput(), pad.MenuButtonDown && pad.MenuButtonDown(), pageLatch);
    // The autopilot keeps working if the game isn't paused: under a NeuroNet window or the page it flies, and they keep the pad and the cursor.
    // FLUF's windows are the same case, though the game's cursor and mode do not show them.
    const bool windowUp = g_mode == Mode::SpaceUi || (g_mode == Mode::Space && flufaware::OwnsPad());
    const bool apSteers = views::ApSteers(); // (on, and the ship is its: a gunner flies nothing)
    const bool underWindow = inputrules::FliesUnderWindow(apSteers, windowUp, pageHolds, g_mode == Mode::Space, fl::GamePaused());
    // A stop under a window (the key, the bar): no row below calls the flight again, and its hand-back is what lets go of the holds. A pause over the window
    // ends `underWindow` for its length, so a stop during it counts too.
    static bool flewUnder = false;
    if (underWindow)
        flewUnder = true;
    if (flewUnder && !apSteers)
    {
        ApFly(dt);
        flewUnder = false;
    }
    else if (!windowUp && !pageHolds)
        flewUnder = false;
    flightio::SetUnderWindow(underWindow);
    if (hostcalls::g.SetSteerLift)
        hostcalls::g.SetSteerLift(underWindow, apSteers);
    // It works the guns while the player flies: once a frame in flight, whatever window, page or device the rows below give the frame to.
    if (InFlight() && !fl::GamePaused())
        views::ApGuns(dt);
    if (pageHolds)
    {
        if (underWindow)
            ApFly(dt);
        return;
    }
    if (pad.Prompts)
        pad.Prompts(dt, padOwns); // Start, and the pad HUD layer's view of the frame

    // While the pad or the test bot drives the cursor, the HUD is transparent to it: aiming can cross it in every direction. The physical mouse keeps normal
    // HUD access, the autopilot flying or not (it moves no cursor).
    const bool botFlies = pad.BotOn && pad.BotOn(), autoFlies = botFlies || views::ApSteers();
    // ... but an open NeuroNet window is the cursor's, whoever flies: the windows and the NeuroNet box's buttons hang under the HUD's root NN_MainButton, so
    // the suppression also took the map's selection and the buttons to the inventory, log and player info from the cursor. By the window, not by
    // Mode::SpaceUi: that mode also means an arrow cursor over the HUD, which the suppression keeps from latching
    SetHudSuppression(InFlight() && (padOwns || botFlies) && !gamemode::SpaceWindowOpen());

    // The flight HUD's windows, scanned while flying (whoever flies) and only while no window has the mouse (a window opening switches the cursor to the
    // arrow at once): the mode detection tells the HUD from NeuroNet windows by them.
    static float hudScan = 0;
    hudScan -= dt;
    if (g_mode == Mode::Space && hudScan <= 0 && _stricmp(fl::CursorName(), "arrow") != 0)
    {
        g_hudRoots = ui::VisibleRoots();
        g_hudRootsChanged = true;
        hudScan = 0.25f;
    }

    // The test bot and the autopilot fly whoever touched the mouse or pad last.
    const inputrules::Frame owner = inputrules::WhoHasTheFrame(autoFlies, g_mode == Mode::Space, padOwns, underWindow);
    if (owner == inputrules::Frame::Window)
    {
        ApFly(dt);
        if (padOwns && pad.Rest)
            PadRest(pad, dt); // the window's own pad screen
        return;
    }
    if (owner == inputrules::Frame::Flight)
    {
        if (pad.Fly)
        {
            perf::Scope ps("pad.Fly");
            pad.Fly(dt);
        }
        else
            ApFly(dt);
        return;
    }
    if (owner == inputrules::Frame::Device)
    {
        // The physical mouse / keyboard is in use: stay out of its way (the motion trace still records the flight).
        if (g_mode == Mode::Space)
        {
            flightio::ReleaseAll();
            if (pad.DeviceRow)
                pad.DeviceRow();
            views::ApTracePlayer(dt);
        }
        return;
    }
    if (pad.Rest)
        PadRest(pad, dt); // FLUF's windows, the menus and the mode's own pad screen
}

bool OnRawKey(int vk, bool down, bool textField)
{
    for (const inputrules::KeyStep step : inputrules::kKeyChain)
        switch (step)
        {
        case inputrules::KeyStep::Fluf:
            // FLUF's text box has the keyboard or its command palette is open, focused or not, as a chat box: every key is FLUF's (FLvibed's hook sees keys
            // before FLUF's; FLUF withholds them from the game itself), and every FLvibed key stands down
            if (flufaware::HoldsKeys())
                return false;
            break;
        case inputrules::KeyStep::Page:
            if (options_page::OnRawKey(vk, down, textField))
                return true;
            break;
        case inputrules::KeyStep::GoalPanel: // the open goal panel's keys (its keyboard + mouse form)
            if (views::PanelKey(vk, down, textField))
                return true;
            break;
        case inputrules::KeyStep::Modules: // a module's own screen over the game's (the New Game list by keyboard)
            if (modslots::Key(vk, down, textField))
                return true;
            break;
        case inputrules::KeyStep::BarButton:
            return views::BarKey(vk, down, textField);
        }
    return false;
}

bool OnUiButton(int id)
{
    if (id == kUiBtnBar)
    {
        views::BarClick();
        return true;
    }
    if (id >= kUiBtnHud2 && id < kUiBtnHud2 + kUiBtnHud2Count) // HUD 2's keyboard-and-mouse hotspots
    {
        if (views::PanelOwnsHotspots()) // the open goal panel's keyboard + mouse form holds the click box (HUD 2's set is off)
            views::PanelHotspot(id - kUiBtnHud2);
        else
            huddoor::Hotspot(id - kUiBtnHud2);
        return true;
    }
    return false;
}
} // namespace coreframe
