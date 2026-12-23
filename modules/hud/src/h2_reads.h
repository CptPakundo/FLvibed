// The new flight HUD's reads of the game and the one fill of its model from them (h2\h2_model.h): what the frame is drawn from
// (hud2.cpp CorePass, DockPass) is what the TEST ONLY `hud2 model` hands out. Game thread only.
#pragma once
#include "h2/h2_model.h"
#include "h2/h2_sphere.h" // (h2::V3)

#include <istream>
#include <string>

namespace hud2
{
extern h2::Model g_coreModel; // the model of the frame
void FrameBegins();           // HUD 2's frame begins (its Update)
uint32_t FrameNo();           // ... its number (never 0)
// The own ship as the current camera sees it (third person; read once a HUD frame: the world pass's return asks first in the
// chase camera, the same camera the world was drawn with, and the fill takes that read): its box (px), the camera's place round
// it (h2::Eye: yaw, pitch, roll), its middle's depth along the view (m), the camera's x scale (px a m at 1 m) and its view's
// axis in the ship's frame (its sign the camera's own: h2_sphere.cpp SphereWorld)
struct ShipSeen
{
    bool ship = false, eyeRead = false;
    float box[4] = {}, eye[3] = {}, depth = 0, sx = 0;
    h2::V3 view;
};
const ShipSeen& ShipSeenNow();
ShipSeen ShipSeenRead(); // (read again now: h2_game.cpp's check that the overlay's camera is the world pass's)
void CoreFrame();             // the model filled, once, for the frame about to be drawn from it
bool SpotsRead();             // the objects the game marks itself were read for it (h2\h2_marks.h draws them; hudvis.h SetMarksOff)
void Acted();                 // the player did something this frame (hud2_frame.h StepFacts::action): the next fill says so
// The game's hover help in flight, for the tooltip (edges.tip). HelpUnder, before the game's UI pass and after the extras' rule
// (extras.h HoverHelp): with `take` (the tooltip stands, free flight, nothing over it) what the game shows is read and not drawn in
// that pass; HelpBack, after it: shown again as the game had it, so its rest, its hold and a click's dismissal run on as its own
void HelpUnder(bool take);
void HelpBack();
uint32_t SubsServed();        // the subtitles' board the last fill handed in (core\ui\subsbox.h serial; 0: none)
// all that is kept from frame to frame forgotten: the flight is over; `load`: another game (an objective given in a base
// still arrives at the launch, a load's does not)
void CoreForget(bool load);
std::string ModelText(); // TEST ONLY `hud2 model`
std::string FootSay();   // TEST ONLY `hud2 foot`: who fights on the player's side, what is in his weapons' range, the last crossing

double HudSec();                        // the new flight HUD's clock (the given's t)
std::string ClockPin(std::istream& in); // TEST ONLY `hud2 core clockpin on|off|step <s>`: it held, or moved on by s a frame
} // namespace hud2
