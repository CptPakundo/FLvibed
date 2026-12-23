// The borderless window the install has not itself (winmode_rules.h has the decisions, docs\game\engine.md "Window mode path" the game's
// code). Asked for by the choice display_mode (core\game\choices\rows.h: the player's pick, or the original game's default); every other
// display mode is the game's own code.
// While FLvibed provides it (the DPI awareness stays the exe's: the game window exists before FLvibed loads; winmode.cpp
// LogDpi): every display setup the game asks for (exe::SetupScreen: its start, the Options screen, FLUF's
// Alt+Enter) is windowed at the monitor's size - never exclusive fullscreen - and after the game's own window style
// call (exe::WindowStyle) the window loses its frame and covers its monitor. FLUF's Alt+Enter toggles between that and
// the game's bordered window. Anything unverified (a symbol, a detour) = the game's mode as today + one log line.
#pragma once
#include "common.h"

namespace winmode
{
// At the host's start (exe::ResolveAll done, the choices' bytes set; before the first display setup). `asked`: the display mode in force is
// FLvibed's borderless. `first`: the player has just picked this display mode. `testStart`: a background test start (the test-only `winmode altenter` command is allowed).
void Install(bool asked, bool first, bool testStart);
// Another display mode came into force in the running game (the last one came back): the game's own setup run again for it, between two
// frames.
void Again(bool asked);
// Debug `winmode` (status) / `winmode altenter` (background test starts only: a display setup as FLUF's Alt+Enter makes
// it - a copy of the applied settings with the fullscreen byte flipped - refused unless FLvibed's rewrite applies, so
// it can never reach exclusive fullscreen).
void Command(const char* args, char* reply, size_t len);
} // namespace winmode
