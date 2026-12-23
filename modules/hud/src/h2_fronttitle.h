// The main menu's pages: where their title box stands (the maintainer, 20 Dec 2026, OW 2416: "Move the title box, then? Top center,
// perhaps?"). ONE rule for every page: in the middle of the screen's top edge, and past the end of the game's FREELANCER logo where that
// reaches into the middle (h2\h2_window.h Window::past). In a game - docked, in space, the pause menu's pages - no title box changes.
// The logo is one picture over the whole screen (Image::Draw 0x565A10 stretches it to ScreenW x ScreenH), so how far it reaches is a share
// of the screen that the picture itself says: 0.44 in HD Edition's 16:9 one, 0.58 in the original's 4:3 one (read 20 Dec 2026).
#pragma once
#include "h2/h2_model.h" // (a window's description: h2_window.h)

#include <iosfwd>
#include <vector>

namespace h2front
{
// Of a page's windows the one of this id, its title box: where the rule says, at the main menu alone
void PlaceTitle(std::vector<h2::Window>& windows, const char* id);
// Where what is seen of the logo ends, a share of the picture's width: 0 nothing is. False: this reader does not know the file's form
bool LogoEnd(std::istream& tga, float& end);
} // namespace h2front
