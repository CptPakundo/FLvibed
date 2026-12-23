// The system under test of the mode model (mode tests U3, audit 157B): the chain of FLvibed's REAL pure rules, called in the
// order the host calls them, over the facts of tests\unit\modes\world.h, with the invariants I1-I7 checked after every frame.
// The rules: modeflow.h (DetectFrom, ModeDebounce, ModeChange), hud_door_rules.h (Want, Decide, Loading, Choose), HUD 2's
// StepStart (hud2_frame.cpp) and ChatHold, hud2_notice.h CashWatch / LoadWatch, hud2_roots.h CommKept, inventory_model.h
// Mountable, arrow_rules.h, device_rules.h, input_rules.h (PageHolds, FliesUnderWindow, WhoHasTheFrame), nntabs.h Press with
// nnwin.cpp's Step glue, options_rules.h Rebuild. The glue between them (who calls what, with which fact) is the host's,
// copied here from coreframe.cpp OnFrame, hud_door.cpp Frame / LoadDraw, hud2.cpp Update, padbases.cpp Overlay and
// nnwin.cpp; where the host's state is not pure (flightio's held commands, the autopilot) it is a small stand-in, named so.
#pragma once
#include <cmath>
#include <new>
#include <string>

#include "../../../core/game/input_rules.h"
#include "../../../core/game/modeflow.h"
#include "../../../core/game/nntabs.h"
#include "../../../core/game/screens/inventory_model.h"
#include "../../../core/ui/hud_door_rules.h"
#include "../../../core/ui/options_rules.h"
#include "../../../modules/controller/src/impl/arrow_rules.h"
#include "../../../modules/controller/src/impl/device_rules.h"
#include "../../../modules/hud/src/hud2_frame.h"
#include "../../../modules/hud/src/hud2_notice.h"
#include "../../../core/ui/hud2_roots.h"
#include "world.h"

namespace modes
{
inline const char* ModeName(gamemode::Mode m)
{
    static const char* const n[] = {"Menu", "Docked", "Space", "SpaceUi", "Cutscene"};
    const int i = static_cast<int>(m);
    return i >= 0 && i < 5 ? n[i] : "?";
}

// HUD 2's clocks for StepStart: the world's (set before each frame).
inline uint64_t& HostTick()
{
    static uint64_t t = 0;
    return t;
}
inline u32 HostMs() { return static_cast<u32>(HostTick()); }
inline unsigned long long HostMs64() { return HostTick(); }
inline double HostSeconds() { return static_cast<double>(HostTick()) / 1000.0; }

// HUD 2's frame state and frame input live for the program, as in the game (hud2.cpp g_fs, g_frameIn): BindParts keeps pointers to
// both until the next frame binds again, and the unit tests after this one run HUD 2 too. One chain at a time uses them; a new chain
// starts the state fresh in place.
inline hud2::FrameState& SharedFrameState(bool fresh)
{
    static hud2::FrameState* s = new hud2::FrameState(); // (never freed: the parts may still point into it at exit)
    if (fresh)
    {
        s->~FrameState();
        new (s) hud2::FrameState();
    }
    return *s;
}
inline hud2::FrameIn& SharedFrameIn()
{
    static hud2::FrameIn* in = new hud2::FrameIn();
    return *in;
}

struct Chain
{
    // ---- core's frame (coreframe.cpp OnFrame)
    modeflow::ModeDebounce debounce;
    gamemode::Mode mode = gamemode::Mode::Menu;
    gamemode::Mode detected = gamemode::Mode::Menu;
    gamemode::Mode hist[3] = {gamemode::Mode::Menu, gamemode::Mode::Menu, gamemode::Mode::Menu}; // the last detections, newest first
    int stable = 0;          // frames the detection has held
    bool modeChanged = false;
    // stand-ins for the host's non-pure state: flightio's held commands (a pad press in flight holds one until its button
    // goes up or ReleaseAll), the goal panel, the HUD roots, the autopilot
    unsigned held = 0, padWas = 0;
    bool goalPanel = false, hudRoots = false, autopilot = false;
    // ---- the device (device.cpp over devicerule::Rule)
    devicerule::Rule device;
    bool padActive = false;
    // ---- the door (hud_door.cpp)
    bool entered = false;
    unsigned long loadAt = 0;
    doorrules::LoadState load;
    int loadSeenId = -1;      // the reference: the world's load whose frames are being drawn
    bool loadGameSeen = false; // the game's screen showed in that load
    // ---- HUD 2 (hud2.cpp Update)
    hud2::FrameState* fs = &SharedFrameState(true);
    hud2::Phase phase = hud2::Phase::Away;
    bool chatHeld = false, moduleWas = true;
    hud2notice::CashWatch cash;
    long long rewardAtRead = 0; // the world's rewardTotal at the watch's last read
    long long payout = 0;
    int transitionMs = 200;
    long long wantOffMs = 0; // ms since HUD 2 was last wanted
    // ---- the pad's arrow (padbases.cpp Overlay)
    int idle = arrowrule::kIdleCap;
    bool arrowHidden = false;
    // ---- who owns the input (input_rules.h)
    bool latch = false, pageHolds = false, underWindow = false;
    inputrules::Frame who = inputrules::Frame::Device;
    // ---- the NeuroNet tabs (nnwin.cpp over nntabs::Press)
    nntabs::Press press;
    int sent = 0;
    // ---- the options page (options_page.cpp Update), the comm window, INVENTORY's mount
    bool built = false, builtAdv = false;
    unsigned builtGen = 0;
    bool commKept = true, canMount = false;
    // ---- the first broken invariant ("" none) and the frame it broke at
    std::string bad, badWhat; // the full text; the invariant alone (the shrink keeps it)
    int frame = 0;

    void Fail(const char* what, const std::string& detail = "")
    {
        if (!bad.empty())
            return;
        badWhat = what;
        bad = std::string(what) + (detail.empty() ? "" : ": " + detail) + " (frame " + std::to_string(frame) + ")";
    }

    // hud_door.cpp LoadDraw: one load frame (the game draws its loading screen; no game frame runs).
    void LoadDraw(const World& w)
    {
        loadAt = static_cast<unsigned long>(w.tick);
        if (!loadAt)
            loadAt = 1;
        const bool module = w.hudModule;
        const doorrules::LoadFrame f = doorrules::Choose(load, entered, w.hudStyle, module);
        if (w.loadId != loadSeenId)
            loadSeenId = w.loadId, loadGameSeen = false;
        // I2: no HUD 2 load frame on the classic HUD, and none after a game frame in the same load
        if (f.draw && (!entered || w.hudStyle == 0 || !module))
            Fail("I2 HUD 2 drew a load frame while classic");
        if (f.draw && loadGameSeen)
            Fail("I2 HUD 2 load frame after a game frame in the same load");
        if (!f.draw)
            loadGameSeen = true;
    }

    // One game frame.
    void Frame(const World& w)
    {
        ++frame;
        HostTick() = w.tick;
        const float raw = static_cast<float>(w.dtMs) / 1000.0f;
        const float dt = raw < 0 ? 0.0f : raw > 0.25f ? 0.25f : raw; // (coreframe.cpp: the frame time clamped to 0..0.25 s)
        const unsigned long now = static_cast<unsigned long>(w.tick);

        // ---- the device: only a new input takes it (I5)
        devicerule::Input in;
        in.pad = w.padConnected ? w.padHeld : 0;
        in.key = w.keyEdge;
        in.mouse = w.mouseHeld;
        in.mouseMotion = w.mouseMove;
        in.graceOver = true;
        const bool padPress = (in.pad & ~padWas) != 0;
        const bool wasPad = padActive;
        const devicerule::Take take = device.Step(padActive, in);
        if (take != devicerule::Take::None)
            padActive = devicerule::TakesPad(take);
        if (padActive != wasPad && !(padPress || w.keyEdge || w.mouseMove))
            Fail("I5 the device changed hands without a new input");

        // ---- the mode (I6: taken only after 3 matching frames)
        modeflow::Facts facts;
        facts.docked = w.docked;
        facts.inFlight = w.ship;
        facts.cutsceneCamera = w.cam == Cam::Cutscene || w.cam == Cam::Docking;
        facts.arrow = w.nnOpen || w.cargoDemand;
        facts.flightViewOnly = !w.nnOpen;
        facts.windowOpen = w.nnOpen;
        detected = modeflow::DetectFrom(facts);
        stable = detected == hist[0] ? stable + 1 : 1;
        hist[2] = hist[1], hist[1] = hist[0], hist[0] = detected;
        const gamemode::Mode next = debounce.Step(detected, mode);
        modeChanged = next != mode;
        if (modeChanged)
        {
            if (stable < 3)
                Fail("I6 the mode changed before 3 matching frames", std::string(ModeName(mode)) + " -> " + ModeName(next));
            const modeflow::ModeChangeEffects fx = modeflow::ModeChange(mode, next);
            if (fx.releaseHeld)
                held = 0; // flightio::ReleaseAll
            if (fx.closeGoalPanel)
                goalPanel = false;
            if (fx.clearHudRoots)
                hudRoots = false;
            if (fx.stopAutopilot)
                autopilot = false;
            mode = next;
            if (held)
                Fail("I5 a held command outlived a mode change", ModeName(mode));
        }
        const bool inSpace = mode == gamemode::Mode::Space || mode == gamemode::Mode::SpaceUi;
        if (mode == gamemode::Mode::Space)
            hudRoots = true;
        // the stand-in for flightio: a new pad press in flight holds a command; a button up releases its own
        const unsigned pad = w.padConnected ? w.padHeld : 0;
        if (padActive && mode == gamemode::Mode::Space)
            held |= pad & ~padWas;
        held &= pad;
        padWas = pad;
        if (!w.padConnected && held)
            Fail("I5 a command stays held with the pad gone");
        if (w.apPress && mode == gamemode::Mode::Space)
            autopilot = !autopilot;

        // ---- who owns the input (input_rules.h)
        const bool anyButton = pad || w.keyHeld || w.mouseHeld;
        const bool latchWas = latch;
        pageHolds = inputrules::PageHolds(w.optionsPage, anyButton, latch);
        if (latchWas && !latch && anyButton)
            Fail("I5 the page's hold ended with a button down");
        underWindow = inputrules::FliesUnderWindow(autopilot, mode == gamemode::Mode::SpaceUi, pageHolds, inSpace, w.paused);
        if (w.paused && underWindow)
            Fail("I5 the autopilot flies under a window while paused");
        who = inputrules::WhoHasTheFrame(autopilot, inSpace, padActive, underWindow);

        // ---- the door (hud_door.cpp Frame)
        const bool loading = doorrules::Loading(loadAt, now);
        if (!loading)
            load = doorrules::LoadState{};
        if (loading && w.tick - lastLoadTick() >= 1000)
            Fail("I2 a load still runs a second after its last frame");
        const bool want = doorrules::Want(w.hudModule, true, w.hudStyle);
        const doorrules::Step step = doorrules::Decide(want, entered, loading);
        if (step == doorrules::Step::Enter)
        {
            if (loading)
                Fail("I2 HUD 2 entered inside a load");
            entered = true;
        }
        else if (step == doorrules::Step::Leave)
            entered = false;
        if (!want && entered)
            Fail("I2 HUD 2 stays entered with hud_style 0 or no module");

        // ---- HUD 2's frame (hud2.cpp Update): runs while the module does
        const bool hudWant = w.hudStyle != 0;
        wantOffMs = hudWant ? 0 : wantOffMs + static_cast<long long>(dt * 1000.0f);
        payout = 0;
        const bool chatWas = chatHeld;
        if (w.hudModule && !moduleWas)
        {
            // the module loaded again after it was given back: its statics start fresh (hud2.cpp g_fs, the notice's watch). A model
            // choice: a reload is a new copy of the module's state
            fs = &SharedFrameState(true);
            cash = hud2notice::CashWatch();
        }
        moduleWas = w.hudModule;
        if (w.hudModule)
        {
            hud2::FrameHost host;
            host.tickMs = HostMs, host.tickMs64 = HostMs64, host.seconds = HostSeconds;
            hud2::FrameIn& fin = SharedFrameIn();
            fin = hud2::FrameIn();
            fin.dt = dt;
            fin.ctx.space = mode == gamemode::Mode::Space;
            fin.ctx.spaceUi = mode == gamemode::Mode::SpaceUi;
            fin.ctx.cutscene = mode == gamemode::Mode::Cutscene;
            fin.ctx.pad = padActive;
            fin.ctx.autopilot = autopilot;
            fin.ctx.modal = padActive && detected == gamemode::Mode::Space && w.cargoDemand;
            fin.parts.opt.hudTransition = transitionMs;
            fin.parts.opt.hudStyle = w.hudStyle;
            fin.want = hudWant;
            fin.gameLoads = w.loads;
            fin.screenW = w.screenW, fin.screenH = w.screenH;
            hud2::StartOut so;
            phase = hud2::StepStart(host, fin, *fs, so);
            if (so.gameLoad)
                cash.Forget(); // NoticeGameLoad
            if (phase == hud2::Phase::Away)
            {
                if (so.forget)
                    cash.Forget(); // NoticeForget
                const bool cutCam = w.cam == Cam::Docking || w.cam == Cam::Cutscene;
                chatHeld = hud2::ChatHold(so.feed, fin.want, [&] { return w.docked || w.roomScene; }, chatHeld, cutCam);
            }
            else
                chatHeld = false;
            if (phase == hud2::Phase::Live)
            {
                // the notice's credits watch at its read (hud2_data.cpp; armed: the 1.5 s after entering space are not modelled)
                payout = cash.Step(w.balance, true);
                // I7: a payout is never more than the game truly paid since the last read (a load's balance is no payout)
                if (payout > w.rewardTotal - rewardAtRead)
                    Fail("I7 the notice showed a balance as a payout", std::to_string(payout) + " shown, " +
                                                                          std::to_string(w.rewardTotal - rewardAtRead) + " paid");
                rewardAtRead = w.rewardTotal;
            }
        }
        else
            chatHeld = false, phase = hud2::Phase::Away; // (the module given back holds nothing)
        const bool visible = w.hudModule && fs->visible;
        // I1: an in-flight cutscene or a room's scene that has held 3 frames: Away, nothing shown, the chat held (HUD 2 wanted)
        if (stable >= 3 && w.hudModule)
        {
            if (mode == gamemode::Mode::Cutscene && (phase != hud2::Phase::Away || visible))
                Fail("I1 HUD 2 shows in a cutscene");
            if (mode == gamemode::Mode::Cutscene && hudWant && !chatHeld)
                Fail("I1 the chat window shows in a cutscene");
            if (mode == gamemode::Mode::Docked && w.roomScene && hudWant && !chatHeld)
                Fail("I1 the chat window shows in a room's scene");
            if (mode == gamemode::Mode::Docked && hudWant && !chatHeld) // (audit 308_ A5: docked as in flight)
                Fail("I1 the chat window shows docked under HUD 2");
            if (mode == gamemode::Mode::Docked && chatWas && w.cam == Cam::Docking && !chatHeld)
                Fail("I1 the chat window shows under the docking's last shots (issue 12)");
        }
        // I3: HUD 2 off for longer than its transition: nothing visible
        if (wantOffMs > transitionMs + 250 && visible)
            Fail("I3 HUD 2 visible after it was switched off");

        // ---- the pad's arrow (padbases.cpp: NoteFrame on a pad frame, then the cursor pass)
        if (padActive)
            idle = 0;
        idle = arrowrule::Tick(idle);
        const bool baseFrame = padActive && (mode == gamemode::Mode::Docked || mode == gamemode::Mode::SpaceUi);
        const bool running = arrowrule::Running(idle, [&] { return padActive; });
        arrowHidden = running && arrowrule::Hidden(baseFrame, baseFrame, [&] { return w.ship && !w.docked; },
                                                   [&] { return w.nnOpen || press.Held(); });
        if (padActive && w.InSpace() && w.nnOpen && !arrowHidden)
            Fail("I5 the game's arrow shows over a NeuroNet window in flight with the pad (issue 62)");

        // ---- the NeuroNet tabs (nnwin.cpp Step, Frame)
        const int open = w.nnOpen ? w.nnCmd : 0;
        if (w.bumper && open)
        {
            const int at = nntabs::IndexOf(press.Target(open), w.mp);
            if (at >= 0)
            {
                const int to = nntabs::Step(at, w.bumper, nntabs::Count(w.mp));
                if (to < 0 || to >= nntabs::Count(w.mp))
                    Fail("I4 the tab focus left its range");
                else
                    press.Pick(nntabs::kTabs[to].cmd, open);
            }
        }
        sent = press.Tick(dt, open, false, w.mp);
        if (sent && nntabs::IndexOf(sent, w.mp) < 0)
            Fail("I4 a held tab not valid for this game was sent", std::to_string(sent));
        if (sent && !open)
            Fail("I4 a tab picked in a window was sent after the window closed", std::to_string(sent));

        // ---- the options page, the comm window, INVENTORY's mount
        if (w.optionsPage)
        {
            if (!built || optrules::Rebuild(w.settingsGen, builtGen, [&] { return w.showAdvanced; }, builtAdv))
                built = true, builtGen = w.settingsGen, builtAdv = w.showAdvanced;
            if (builtAdv != w.showAdvanced || builtGen != w.settingsGen)
                Fail("I4 the options page shows stale settings");
        }
        else
            built = false;
        commKept = hudroots::CommKept(w.optionsPage);
        if (w.optionsPage && commKept)
            Fail("I3 the comm window stays over the options page (issue 89)");
        canMount = open == nntabs::kCmdInventory && inventoryscreen::Mountable(w.docked, w.invFilter);
        if (canMount && !w.docked)
            Fail("I4 INVENTORY mounts in flight (issue 79)");
    }

    // the world's tick of the last load frame (the reference for "a load runs": a second of no load frames ends it)
    uint64_t& lastLoadTick()
    {
        return lastLoad_;
    }
    uint64_t lastLoad_ = 0;
};

// The walker's step: an event, its frames, and the game's answers to what the chain sent.
inline void Run(World& w, Chain& c, const Event& v)
{
    Apply(w, v);
    if (v.e == Ev::LoadGame || (v.e == Ev::Mp && (v.a & 1)))
    {
        // a load: the game's menu state, its load frames 30 ms apart (the door's LoadDraw), then the save's place
        w.ToMenu();
        ++w.loads, ++w.loadId;
        const int frames = v.e == Ev::Mp ? 9 : 7 + (v.a % 5 + 5) % 5;
        for (int i = 0; i < frames; ++i)
        {
            w.tick += 30;
            if (v.e == Ev::LoadGame && (v.a & 2) && i == 2)
                w.hudStyle = w.hudStyle ? 0 : 2; // (the door's `huddoor loadstyle` aid: hud_style written at the 3rd load frame)
            c.LoadDraw(w);
            c.lastLoad_ = w.tick;
        }
        if (v.e == Ev::Mp)
            w.mp = true, w.docked = true;
        else if (v.a & 1)
            w.docked = true;
        else
            w.ship = true;
        w.balance = static_cast<long long>((v.a % 97 + 97) % 97) * 10000; // the save's balance: no payout
        w.dtMs = 30;
    }
    else if (v.e == Ev::Mp)
        w.ToMenu(), w.mp = false;
    w.tick += static_cast<uint64_t>(w.dtMs);
    c.Frame(w);
    if (c.sent)
        w.Command(c.sent);
    w.keyEdge = w.mouseMove = w.apPress = false, w.bumper = 0;
}
} // namespace modes
