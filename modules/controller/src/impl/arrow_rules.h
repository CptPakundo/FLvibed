// The game's arrow cursor in the cursor pass (padbases.cpp Overlay), pure: whether the pad layer still runs, and whether it
// hides the arrow. Its facts are callables, asked only where padbases.cpp asked them (each reads the game or the device).
// tests\unit\arrow_rules_test.cpp holds them against the code before the seam (mode tests U2, seam S6).
#pragma once

namespace arrowrule
{
constexpr int kIdleCap = 99; // overlay passes since the last pad frame, counted up to this (padbases.cpp g_overlaysIdle)

// One more overlay pass since the last pad frame (NoteFrame sets 0).
inline int Tick(int idle) { return idle < kIdleCap ? idle + 1 : idle; }

// The pad layer runs: a pad frame within the last two overlay passes and the pad has the player's hands (`pad`:
// device::Pad, asked only then). Not running = keyboard and mouse, the controller off, the autopilot flying, the options
// page: the host gives the arrow back and releases the room's hover.
template <class Pad>
bool Running(int idle, Pad pad)
{
    return idle <= 2 && pad();
}

// While it runs, the arrow hides by the frame's rule (`wantHidden`: NoteFrame / Update) or for a NeuroNet window over the
// flight that no Update decided yet (issue 62: the mode's 3-frame debounce): `baseFrame` this pad frame ran Update;
// `inFlight` the player has a ship and no base; `window` a NeuroNet window is open or on its way (nnwin::OpenTab, Held).
template <class InFlight, class Window>
bool Hidden(bool wantHidden, bool baseFrame, InFlight inFlight, Window window)
{
    const bool flightWindow = !baseFrame && inFlight() && window();
    return wantHidden || flightWindow;
}
} // namespace arrowrule
