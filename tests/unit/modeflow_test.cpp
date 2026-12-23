// core\game\modeflow.h (pure): the mode's detection, its 3-frame debounce and the mode change's effects, each against the code the frame
// ran before the seam (core\game\gamemode.cpp Detect, core\game\coreframe.cpp OnFrame), written out here as Old*. A difference is a change
// of behaviour. The host's side (the game's reads, the effects' calls) is not seen from here: the classic and hud_modules nets cover it.
#include "test.h"

#include <string>

#include "../../core/game/modeflow.h"

using gamemode::Mode;
using namespace modeflow;

namespace
{
// The facts as Detect asked them, each call logged so the order and the laziness are checked too.
struct Probe
{
    bool docked = false, inFlight = false, cutsceneCamera = false, arrow = false, flightViewOnly = false, windowOpen = false;
    mutable std::string asked;
    bool Docked() const { return asked += 'b', docked; }
    bool InFlight() const { return asked += 's', inFlight; }
    bool CutsceneCamera() const { return asked += 'c', cutsceneCamera; }
    bool ArrowCursor() const { return asked += 'a', arrow; }
    bool FlightViewOnly() const { return asked += 'f', flightViewOnly; }
    bool WindowOpen() const { return asked += 'w', windowOpen; }
};

// gamemode::Detect before the seam, over the same facts (fl::PlayerBase, fl::PlayerIObj, the camera, the cursor's name, the two questions).
Mode OldDetect(const Probe& p)
{
    if (p.Docked())
        return Mode::Docked;
    if (p.InFlight())
    {
        if (p.CutsceneCamera())
            return Mode::Cutscene;
        if (p.ArrowCursor() && !p.FlightViewOnly())
            return Mode::SpaceUi;
        if (p.WindowOpen())
            return Mode::SpaceUi;
        return Mode::Space;
    }
    return Mode::Menu;
}

// OnFrame's debounce before the seam.
struct OldDebounce
{
    Mode candidate = Mode::Menu;
    int candidateFrames = 0;
    Mode Step(Mode detected, Mode current)
    {
        candidateFrames = detected == candidate ? candidateFrames + 1 : 1;
        candidate = detected;
        return candidateFrames >= 3 ? detected : current;
    }
};

const Mode kModes[] = {Mode::Menu, Mode::Docked, Mode::Space, Mode::SpaceUi, Mode::Cutscene};

unsigned g_seed = 12345u;
unsigned Next()
{
    g_seed ^= g_seed << 13, g_seed ^= g_seed >> 17, g_seed ^= g_seed << 5;
    return g_seed;
}
} // namespace

void Test_modeflow()
{
    // Detect: every combination of the six facts, the result and the facts asked (which, in which order) the same
    for (int bits = 0; bits < 64; ++bits)
    {
        Probe a, b;
        a.docked = b.docked = (bits & 1) != 0;
        a.inFlight = b.inFlight = (bits & 2) != 0;
        a.cutsceneCamera = b.cutsceneCamera = (bits & 4) != 0;
        a.arrow = b.arrow = (bits & 8) != 0;
        a.flightViewOnly = b.flightViewOnly = (bits & 16) != 0;
        a.windowOpen = b.windowOpen = (bits & 32) != 0;
        CHECK(DetectFrom(a) == OldDetect(b));
        CHECK(a.asked == b.asked);
    }
    // named rows of today's behaviour
    {
        Facts f;
        CHECK(DetectFrom(f) == Mode::Menu);
        f.inFlight = true;
        CHECK(DetectFrom(f) == Mode::Space);
        f.arrow = true;
        CHECK(DetectFrom(f) == Mode::SpaceUi); // the arrow: a window took the mouse
        f.flightViewOnly = true;
        CHECK(DetectFrom(f) == Mode::Space); // the arrow over the HUD or a box over the flight (the cargo demand): still flight
        f.windowOpen = true;
        CHECK(DetectFrom(f) == Mode::SpaceUi); // a NeuroNet window by its root control
        f.cutsceneCamera = true;
        CHECK(DetectFrom(f) == Mode::Cutscene);
        f.docked = true;
        CHECK(DetectFrom(f) == Mode::Docked); // the base wins over everything
        Facts g;
        g.cutsceneCamera = g.arrow = g.windowOpen = true; // no ship: the facts of flight are not asked
        CHECK(DetectFrom(g) == Mode::Menu);
    }

    // Debounce: a mode is taken once it held 3 frames; a one- or two-frame flicker never is
    {
        ModeDebounce d;
        Mode cur = Mode::Menu;
        cur = d.Step(Mode::Space, cur);
        CHECK(cur == Mode::Menu);
        cur = d.Step(Mode::Space, cur);
        CHECK(cur == Mode::Menu);
        cur = d.Step(Mode::Space, cur);
        CHECK(cur == Mode::Space);
        cur = d.Step(Mode::SpaceUi, cur); // the cursor's one-frame flicker
        cur = d.Step(Mode::Space, cur);
        CHECK(cur == Mode::Space);
        cur = d.Step(Mode::SpaceUi, cur);
        cur = d.Step(Mode::SpaceUi, cur);
        CHECK(cur == Mode::Space);
        cur = d.Step(Mode::SpaceUi, cur);
        CHECK(cur == Mode::SpaceUi);
        // the first frames: Menu is the start candidate, so Menu counts from 1 too
        ModeDebounce e;
        CHECK(e.Step(Mode::Docked, Mode::Space) == Mode::Space);
        CHECK(e.Step(Mode::Docked, Mode::Space) == Mode::Space);
        CHECK(e.Step(Mode::Docked, Mode::Space) == Mode::Docked);
    }
    // ... and against the old code over random sequences of short and long runs
    for (int walk = 0; walk < 200; ++walk)
    {
        ModeDebounce d;
        OldDebounce o;
        Mode curNew = Mode::Menu, curOld = Mode::Menu;
        for (int i = 0; i < 300; ++i)
        {
            const Mode m = kModes[Next() % 5];
            for (unsigned run = 1 + Next() % 4; run; --run)
            {
                curNew = d.Step(m, curNew);
                curOld = o.Step(m, curOld);
                CHECK(curNew == curOld);
            }
        }
    }

    // ModeChange: every pair, the effects OnFrame ran
    for (Mode from : kModes)
        for (Mode to : kModes)
        {
            if (from == to)
                continue;
            const ModeChangeEffects e = ModeChange(from, to);
            CHECK(e.notifyMenu == (to == Mode::Menu));                  // views::ApNoteMenu
            CHECK(e.rereadObjective == (from == Mode::Menu));           // hostcalls ObjectiveReread
            CHECK(e.releaseHeld);                                       // flightio::ReleaseAll, every change
            CHECK(e.padModeChange);                                     // pad.ModeChange(from, to)
            CHECK(e.closeGoalPanel);                                    // views::PanelClose
            CHECK(e.clearHudRoots == (to != Mode::Space && to != Mode::SpaceUi));
            const char* stop = to == Mode::Docked ? "docked" : to == Mode::Menu ? "left space" : nullptr;
            CHECK((e.stopAutopilot == nullptr) == (stop == nullptr));
            CHECK(!stop || std::string(e.stopAutopilot) == stop);
        }
}
