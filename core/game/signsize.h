// THE ONE SIZE OF A BUTTON'S SIGN, a key's and a pad button's alike, everywhere FLvibed draws one: HUD 2 in flight, docked and in menus, its older kit's
// pages, the classic HUD's pad prompts (the maintainer, 23 Dec 2026, 06:52: "For each HUD size preset, can every single instance of a button
// prompt/glyph have identical size across the entire game?"; 08:01: "C"). How high at Small, Normal and Large, px on a screen 1080 high, as much of any
// other's height. Pure: HUD 2's core reads the table (h2_paint.h SceneType::sign), the rest hudsize::SignH, the size in force
#pragma once

namespace signsize
{
constexpr float kPx[3] = {26, 30, 39};
constexpr float Of(int step) { return kPx[step < 0 ? 0 : step > 2 ? 2 : step]; } // (0 small, 1 normal, 2 large)
} // namespace signsize
