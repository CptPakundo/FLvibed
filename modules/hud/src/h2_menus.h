// The game's menus drawn by HUD 2 (docs\design\hud2_skin.md 4): the pause menu, the main menu, the load and save pages. The game's window
// stands, answers and leads on as ever, out of sight (pages\page.h Park::Sight), and the window kit's column or list stands for it. One
// driver for all of them: which menu stands, its rows, the one in hand, and the pad, the mouse and the keys on it; every choice taken is
// the game's own control. What each menu is: a Kind (h2_menukinds.h). A question of the game's over a menu has the presses (h2_ask.h).
// Fails closed: while HUD 2 cannot draw a menu - the HUD hidden, its frame down, its rows not read, or asked for and not drawn (kMissS) -
// the game's own window is seen again and answers by itself, until HUD 2 could draw it again.
#pragma once
#include "common.h"
#include "h2/h2_model.h"
#include "h2_game.h"

#include <string>
#include <vector>

namespace h2menus
{
// A menu stands out of sight that this frame has to draw
bool Due();
// ... over a flight that the game runs on behind: in space and not paused (fl::GamePaused: single player and the pause count above 0, so never
// in multiplayer, docs\game\engine.md 0x42D740): its windows' grounds no darker than h2::kRunsOnGround (OW 2455). Single player's pause menu,
// Options and save page pause the game: as ever
bool RunsOn();
// The frame about to be drawn: the menu that stands now put into `m` after its other windows (before a question's: h2_ask.h), or taken out
void Frame(h2::Model& m, bool pad);
// Before the game draws its own windows: the dark ground of a panel one of their things stands in (the new character's body)
void Under(void* device);
// ... and drawn: what of it stands on the screen
void Drawn();
// Each frame: the pad and the mouse on it
void Update(float dt, bool pad);
// HUD 2 goes (its own switch is a row of the options): the menu that stands is the game's at once
void Drop();
// It stands on the screen, so every press is its own (or a question's over it) and nothing under it hears one; on its first frames too
bool Stands();
// ... and no question of the game's over it: the pad is this menu's alone (core\ui\views.h MenuHeld)
bool HoldsPad();
// ---- a window over a flight that goes on (h2_menukinds.h Page::Panels: the trade): neither Due nor Stands nor HoldsPad, which take everything
// The point (px) is on one of its panels, as drawn last
bool Over(float x, float y);
// ... docked: every press is its own, the room's page under it hears none
bool HoldsRoom();
// A caught window (core\ui\winplates.h) that HUD 2 stands for, or will: Ops::Takes
bool TakesCaught(u32 root);
// Its panels as drawn last: the flight's parts under them make room (h2_reads.cpp), the mouse's spots (hud2_click.h kHotWindow)
const std::vector<h2game::Box>& Panels();
// A raw key. True: it was the menu's, the game never sees it. (A column leaves Esc to the game, whose way out of each is its own; a name
// being typed keeps every key that writes or moves in it)
bool Key(int vk, bool down);
// The page claims (pages\menus\): HUD 2 stands for the window `root` now; else it stays the game's
bool Takes(u32 root);
// What stands, for the test surface (`uiskin menus`); `test` (TEST ONLY): undrawn = none of it counts as drawn, draw = as it is
std::string Status(const std::string& test = "");
// Its row `i` in hand and the act `act` on it, as its button gives it ("" A's; "wheel": `i` notches of the mouse wheel); false: none such, or the game did not take it
bool Act(int i, const std::string& act);
} // namespace h2menus
