// The player's field of view (setting `fov`, core\game\fov_rules.h) in the views they fly in: cockpit, chase, turret, rear.
// One way in on every install: the camera's own "fovx" setter, then the angle read back. One writer per camera: FLvibed's view
// fit where it fits the views (the original 1.1, viewfit.cpp), this file elsewhere (HD Edition, whose JFLP fits them). Where
// another mod answers the game's read of the angle the read-back differs: logged, and nothing more is written this session.
#pragma once
#include "game/fov_rules.h"

namespace fov
{
// After interfacefit::Install, which decides whether the view fit writes the cameras.
void Install();
// The setting as it acts on this screen, `chase` the chase camera's own half-angle; the game's own (70) while nothing may be
// written or no row is on the settings bus.
float Acting(float chase);
// "fovx" = the half-angle, through the camera's own setter; true when the camera holds it.
bool SetHalf(unsigned cam, float half, float* found);
// The camera refused: logged once, the setting acts no more this session. The writer that asked takes back what it already wrote.
void Refuse(const char* camera, float asked, float found);
// The one test of the flown cameras, for the logic (hostcalls::Table::FlightCameras); `own`: the chase camera's own half-angle
// (0 while cameras.ini is unread).
fovrules::Cams Cameras(float* own);
// One line for the `winmode fov` verb.
void Status(char* out, size_t len);
} // namespace fov
