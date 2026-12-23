// FLvibed - the setting `fov` (core\game\fov_rules.h) on the logic's side: a change reaches the cameras at once, and the options
// page says what this screen and this install make of it. The Display module's host part writes the cameras
// (modules\display\src\fov.cpp) right after the game's own read of cameras.ini, so a change here asks for that read again
// (exe::CamerasRead), as JFLP does at a change of resolution: one way in, at every moment.
#pragma once
#include "common.h"
#include "game/fov_rules.h"

namespace fov
{
void Frame(); // each frame: nothing but a compare while the setting stands
struct View
{
    fovrules::Cams state = fovrules::Cams::Off; // the Display module's word; another mod is found at the first read with a setting
    float own = 0;                              // the chase camera's half-angle without the setting, on this screen
    float highest = 0;                          // the setting's highest step on this screen
};
View Now();
// The slider's words: the angle across the player's screen, "(GAME'S OWN)" at the default.
std::string Caption(float setting);
} // namespace fov
