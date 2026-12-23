// The live ships' pictures in the game (h2\h2_shipcell.h: what is asked, who has a place, when each is made again, the look). Here how
// one is made: the engine draws the ship's own instance once more - its textures, guns, damage, lost parts, all as it is now - with
// a camera and lamps of ours into a surface of ours; its wire is drawn over the same depth from the model's own lines, each part where
// the game has it; both are laid into the ship's place in one texture by the look's passes (core\game\render_picture.h). Between two
// of its pictures a ship costs the one quad its element draws.
// The way and what it was measured at: the trial of 10 Dec 2026 (SaveC706, dxwrapper, dgVoodoo, Microsoft's own Direct3D 8).
// Only with HUD 2's flight HUD (h2_game.cpp Draw); game thread only, inside the game's scene. A ship that faults (a pointer the game's
// objects no longer hold) has no picture from then on for a second, is said in the log once, and its element draws its stand-in.
#pragma once
#include "h2/h2_shipcell.h"

#include <string>

namespace h2live
{
// The cells an element asks in (ShipCells::Want), for a screen `H` high; before the frame is built
h2::ShipCells& Cells(float H);
// What is due made now; the texture all of them stand in (ShipPic's box), null: none. `t`: the frame's clock, the one Want was asked with
void* Draw(void* device, const h2::ShipLook& look, double t);
// Its textures and the cells given back (HUD 2 leaving); and the lamps taken out of the engine's list (the module's stop)
void GiveBack();
void Shutdown();
// One line for `hud2 core status`
std::string Status();
// why the last Draw that gave no texture gave none (as Status' "the last"); "" none said
std::string Why();
} // namespace h2live
