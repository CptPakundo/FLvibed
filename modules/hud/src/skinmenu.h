// The main menu's CONTINUE (its plate: h2_menus_columns.cpp): the latest save loaded by one press, through the game's own load screen (the quick
// load 0x5B2C70 brings rooms up without characters), so it costs that screen's slide; a load that has not started after six seconds gives up
// and leaves the load screen open.
#pragma once
#include "common.h"

#include <string>

namespace skinmenu
{
// The load of `file` begun: the main menu's own LOAD GAME, then that save's row as soon as the load screen stands. False: one is under way, or
// the main menu did not take it
bool Go(const std::string& file);
bool Waiting(); // ... the load screen is only passed through
void Frame(float dt);
// HUD 2 left (hud2_entry.cpp GiveBack): a CONTINUE still waiting for the game's load screen goes (the player has the game's own Load Game screen; a
// load already under way is the game's and goes on).
void Drop();
std::string Status();
} // namespace skinmenu
