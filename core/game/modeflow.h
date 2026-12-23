// The mode's flow, pure: which mode a frame's facts make (DetectFrom), when a new mode is taken (ModeDebounce), and what a mode change
// does (ModeChange). The host reads the game (core\game\gamemode.cpp Detect) and carries the effects out (core\game\coreframe.cpp OnFrame);
// tests\unit\modeflow_test.cpp holds each rule against the code the frame ran before.
#pragma once
#include "gamemode.h"

namespace modeflow
{
// One frame's facts as bools, for tests and models. The host passes its own type with the same six methods, which read the game
// only when asked: DetectFrom asks them in the order below and stops at the first that decides.
struct Facts
{
    bool docked = false;         // the player is on a base (fl::PlayerBase)
    bool inFlight = false;       // the player's ship exists (fl::PlayerIObj)
    bool cutsceneCamera = false; // the camera is the cutscene's or the docking's
    bool arrow = false;          // the game's cursor is the arrow: a window took the mouse, or it rests on the HUD, or a box stands over the flight
    bool flightViewOnly = false; // only the flight view is open (the HUD, the boxes over the flight such as the cargo demand)
    bool windowOpen = false;     // a NeuroNet window is open by its root control (gamemode::SpaceWindowOpen)
    bool Docked() const { return docked; }
    bool InFlight() const { return inFlight; }
    bool CutsceneCamera() const { return cutsceneCamera; }
    bool ArrowCursor() const { return arrow; }
    bool FlightViewOnly() const { return flightViewOnly; }
    bool WindowOpen() const { return windowOpen; }
};

// This frame's mode from its facts. Flight's facts are asked only with a ship; FlightViewOnly only under the arrow; WindowOpen only when
// the arrow did not decide.
template <class F> gamemode::Mode DetectFrom(const F& f)
{
    using gamemode::Mode;
    if (f.Docked())
        return Mode::Docked;
    if (!f.InFlight())
        return Mode::Menu;
    if (f.CutsceneCamera())
        return Mode::Cutscene;
    // the arrow over the HUD or under a box over the flight is still flight
    if (f.ArrowCursor() && !f.FlightViewOnly())
        return Mode::SpaceUi;
    // the NeuroNet windows hang under the HUD's own NeuroNet root: known by their root controls
    if (f.WindowOpen())
        return Mode::SpaceUi;
    return Mode::Space;
}

// The debounce: the cursor's name flickers for a frame while windows open and close, and every mode change releases held inputs, so a
// detected mode is taken once it has held for 3 frames. Starts with Menu as the candidate.
struct ModeDebounce
{
    gamemode::Mode candidate = gamemode::Mode::Menu;
    int frames = 0; // the frames the candidate has held
    // The mode to use this frame: `detected` once it held 3 frames, else `current`.
    gamemode::Mode Step(gamemode::Mode detected, gamemode::Mode current)
    {
        frames = detected == candidate ? frames + 1 : 1;
        candidate = detected;
        return frames >= 3 ? detected : current;
    }
};

// What a mode change does, in the order the host does it.
struct ModeChangeEffects
{
    bool notifyMenu = false;        // the autopilot hears the menus came (views::ApNoteMenu)
    bool rereadObjective = false;   // out of the menus: a game loaded, started or launched into, its objective read once from the game
    bool releaseHeld = true;        // every held input released (flightio::ReleaseAll)
    bool padModeChange = true;      // the pad hears the change (it reads the HUD roots: before they are cleared)
    bool closeGoalPanel = true;     // the goal panel closes, whoever plays: it takes Esc, Enter and the arrows from whatever comes next
    bool clearHudRoots = false;     // out of flight: the HUD roots forgotten
    const char* stopAutopilot = nullptr; // the autopilot stops, for this reason; nullptr: it keeps running
};

// The effects of the change `from` -> `to` (two different modes).
inline ModeChangeEffects ModeChange(gamemode::Mode from, gamemode::Mode to)
{
    using gamemode::Mode;
    ModeChangeEffects e;
    e.notifyMenu = to == Mode::Menu;
    // only here: inside a session the hooked events are newer than the client copy
    e.rereadObjective = from == Mode::Menu;
    e.clearHudRoots = to != Mode::Space && to != Mode::SpaceUi;
    e.stopAutopilot = to == Mode::Docked ? "docked" : to == Mode::Menu ? "left space" : nullptr;
    return e;
}
} // namespace modeflow
