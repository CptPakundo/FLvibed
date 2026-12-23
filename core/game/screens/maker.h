// FLvibed - who made a control: another mod's button in a game window (a page button in the Options screen) keeps its maker's name when
// our page stands in that window's place, and a window of a mod's own is told from the game's (modwindows.h). A watch on the game's
// control maker (CreateControl 0x59DB20) from the HUD module's start to its stop: each control a module other than the game's
// executable asked for is kept with that module. The game's own controls are not kept, so a control the window does not know and the
// watch did not see is simply "added", its maker unknown (made before the watch, or through a factory whose caller cannot be told:
// docs\game\menus.md "The menus parked").
#pragma once
#include "common.h"

#include <string>

namespace maker
{
// Off: the hook retired, nothing kept. On again after a refused install: not tried again before an off.
void Watch(bool on);
bool Watching();
// The module that made `ctl`: its version record's product name, else its file's name; "" the game's own or not seen.
std::wstring Of(u32 ctl);
// A module made it that is neither the game's executable nor FLvibed's; false too when not seen.
bool ByMod(u32 ctl);
} // namespace maker
