// The player's keys: the game's live key map (exe::KeyCommands), a command's key as its keycap says it (ui\keycap_name.h, one ladder)
// and as a virtual key: for HUD 2's keycaps and keys and the story's boxes (screens\tutorial_screen.h). (Who asks the map something else - whether a
// key is taken, what the Options screen holds - reads it itself: barbutton.cpp, fl.cpp, prefs_screen.cpp.) Read again when
// asked and 5 s old (the player may bind another in the Options screen), sooner for who says so (Fresh).
#pragma once
#include "common.h"

#include <string>

namespace gamekeys
{
// The keycap's word for a command's first key; Of: "" on no key, Word: then `vk`'s
std::wstring Of(int cmd);
std::wstring Word(int cmd, int vk);
int Vk(int cmd, int vk);  // ... that key itself (the mouse's buttons, under 0, are none)
// The key that starts and ends FLvibed's autopilot ([Controller] autopilot_key), as its keycap says it: HUD 2's row and the line under the game's bar
std::wstring Autopilot();
bool Used(int vk);        // some command stands on that key
u32 Changed();            // how often the map changed: a word kept holds until it moves
void Fresh(unsigned ms);  // read again if what is held is older than that: who shows a key while the player may bind it
// Any of the map's fire keys / buttons went down this frame (core\game\hudwake.h FireInput); once a frame, only while the game's window is in front
bool FirePressed();
} // namespace gamekeys
