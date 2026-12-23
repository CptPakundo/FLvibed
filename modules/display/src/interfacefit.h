// The game's interface fitted to the screen's height on a screen wider than 4:3, where no other plugin does it (vanilla 1.1):
// the menus, the docked screens and the flight HUD whole on screen, the HUD's side panels and the main menu's buttons at the
// screen's edges - what HD Edition's JFLP and HUD Shift do (interfacefit_rules.h has how, interfacefit_sites.h where).
// HD Edition (JFLP and HUD Shift loaded), FLUF and any exe whose sites differ: nothing is touched, one log line says why.
#pragma once
#include "common.h"

namespace interfacefit
{
// At the host's start (exe::ResolveAll done, the DACOM libraries loaded, before the game's first display setup).
void Install();
// One line for the `winmode` verb: who fits the interface and the values in use.
void Status(char* out, size_t len);
} // namespace interfacefit
