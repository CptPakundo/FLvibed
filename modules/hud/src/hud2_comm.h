// The game's comm window under HUD 2 whenever the subtitles' panel does not hold it (they are off, the module is, no line stands for it): at its own place it lay under the nav block, its
// caption over the nav's lines (Shockwave, 7 Nov 2026). It stands below the nav and follows it. The mover: core\game\commwin.*.
#pragma once
#include "common.h"

namespace hud2comm
{
// Each frame of the flight: `up`, HUD 2 shows; `x`, `below`: the nav's text column and bottom edge, px.
void Frame(bool up, float x, float below, float H);
// Read only (`hud2 marks`): the open comm window's caption as the game holds it (its caption control's text, hidden
// or not) and the window's rectangle on the screen (commwin::WindowRect); "" and all 0 while none is open or it does not read.
void ReadIn(std::wstring& caption, float rect[4]);
} // namespace hud2comm
