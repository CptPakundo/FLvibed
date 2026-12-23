// FLvibed - the debug and automation verbs of the game itself, for the harness's shared-memory channel (tools\test\harness\README.md). A module's verbs reach it through its slot
// (core\game\modslots.h) or views::PadFrameView; an unknown verb answers `unknown op`.
#pragma once
#include "common.h"

namespace debug
{
// Execute one debug command line and return the reply text.
std::string Execute(const std::string& line);
// Write a textual dump of all UI controls to a file; returns the path.
std::string DumpUi();
bool SafeRead(uintptr_t addr, void* out, size_t len);
// Clears a `watch` (debug registers and the exception handler): before the logic unloads (hot reload).
void StopWatch();
// Retires `nnprobe`'s hooks (neuronet_probe.cpp: the offer setter's detour, the server table's MissionResponse / PopUpDialog
// slots, the acceptance receive entry): before the logic unloads (they are code of this DLL).
void StopNnProbe();
// Retires `depthprobe`'s drawing and its device Clear tap (depthprobe.cpp): before the logic unloads (the world pass's detour is the core's and stays).
void StopDepthProbe();
// Per-frame work of debug commands that span frames (`shot`).
void Frame();
} // namespace debug
