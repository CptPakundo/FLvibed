#pragma once
// hud_hidden's hold (the rule, pure: hudhide.h): decided once a frame by core's frame, on both HUDs, with the HUD module on or off. Whoever
// draws over the flight asks Held: the cues (modules\hud\src\extras\extras.cpp), the pad's layer (controller.cpp PadDrawFlight); HUD 2
// follows the game's option 10 (hud2_entry.cpp UnderBegin). The game's chat and comm windows and the target's picture draw whatever option 10 says, so they are kept
// from drawing here, for the UI pass alone.
#include "common.h"

#include <string>

namespace hudhold
{
// Once a frame, in core's frame after every window's press is sent. `free`: free flight, no pause, box or text window over it.
void Frame(bool free);
// This frame's answer (last frame's before Frame).
bool Held();
// Right before the game's UI pass (after HUD 2's own hides), and right after it: their shown bits taken, then given back, so no
// other owner of those bits (HUD 2's hudvis) ever reads them taken.
void BeforeUi();
void AfterUi();
// Everything back as found (a stop, a fault).
void GiveBack();
// The verb `hudhidden`: the hold, what the last UI pass hid, the comm window's state and the four options (-1: unresolved).
std::string Status();
} // namespace hudhold
