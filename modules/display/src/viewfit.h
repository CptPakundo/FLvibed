// The 3D views' field of view kept at 4:3's height on a screen wider than 4:3 (the picture widens, "Hor+"), where no
// other plugin does it (vanilla 1.1): the flight cameras, the rooms' and the scripts' cameras, the letterbox - what HD
// Edition's JFLP does (viewfit_rules.h has how). It rides on the interface fit (interfacefit.h): installed only when that
// is (no JFLP / HUD Shift / FLUF), applied at its moments. HD Edition: nothing is installed, one log line says why.
#pragma once
#include "common.h"

namespace viewfit
{
// From interfacefit::Install once the interface fit is installed (no other plugin fits the game).
void Install();
// The display mode just set (interfacefit's ModeSet, after its own fit): every value for w x h (the game's own at 4:3).
void Apply(int w, int h);
// Right after cameras.ini's read (0x549830, at every entry to space): the flight cameras it set, fitted again.
void AfterCamerasRead();
// The interface fit yielded to a plugin that came later: the room hook passes through, nothing more is written.
void Withdraw(); // (not "Yield": windows.h defines that name)
// The cinematic aspect handed back (router::CinemaRefit: the Subtitles' cutscene bars switched on again): written for the
// current display mode whatever it holds now. False, nothing written, when the view fit is not active (JFLP's or the game's).
bool RefitCinema();
// The view fit writes the flight cameras (the player's `fov` with them: fov.h); the chase camera's fitted half-angle without that
// setting, and the one FLvibed left in it (0 = none).
bool Active();
float ChaseOwn();
float ChaseLeft();
// Another mod holds a flown camera: the player's `fov` taken out of the others and of the LOD tangent.
void DropFov();
// One line for the `winmode view` verb.
void Status(char* out, size_t len);
} // namespace viewfit
