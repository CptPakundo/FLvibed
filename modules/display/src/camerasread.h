// The game's read of cameras.ini (exe::CamerasRead, at every entry to space; JFLP calls it at a resolution change, the options
// page at a change of `fov`: core\game\fov.cpp), one detour for the parts of the Display module that act right after it: the
// interface fit (interfacefit.h) and the player's field of view (fov.h). In the order they were added.
#pragma once

namespace camerasread
{
// Installs the detour at its first use. False, nothing added: it could not be hooked.
bool Add(void (*after)());
} // namespace camerasread
