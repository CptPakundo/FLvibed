// What HUD 2's menus say of a save (h2_menus_saves.cpp's lists and cards, the main menu's CONTINUE): the game's own list
// (core\game\screens\savelist.h) kept between its changes, and its facts as words. Game thread only.
#pragma once
#include "common.h"
#include "game/screens/savelist.h"

#include <string>
#include <vector>

namespace savetext
{
// The rows the game's windows show, in their order: read again when the list changed, and once a second (a save's mode is written after it)
const std::vector<savelist::Row>& Rows();
// Its ship is one of this install's: a save of a mod that is gone ends the game as it is loaded (1.1 and HD Edition 0.8, seen 20 Dec 2026), so LOAD and CONTINUE do not offer it
bool Loads(const savelist::Row& r);
// The one saved last that Loads, the autosave too; null: none
const savelist::Row* Latest(const std::vector<savelist::Row>& rows);
// SPEEDRUN, ASSISTED; "" a normal game's, or not known
std::wstring ModeOf(const std::string& file);
// "Planet Manhattan, New York"; in space the system alone
std::wstring PlaceOf(u32 base, u32 system);
// Two words with the HUD's dot between them; either may be empty
std::wstring Join(const std::wstring& a, const std::wstring& b);
} // namespace savetext
