// FLvibed - the depth probe (TEST ONLY; depthprobe.cpp): is the world's depth buffer usable for a depth-tested HUD draw, and at which point.
// Off unless the debug verb `depthprobe on` armed it (the debug channel exists only with the test switch, core\common.h TestSwitch).
#pragma once
#include "common.h"

namespace depthprobe
{
// The under-HUD point (exe::UiRender's entry, coreframe::OnRenderUnderHud): one compare while unarmed.
void UnderHud(void* device);
// The world pass's return (coreframe::OnWorldDone, core's detour of exe::WorldPass; `third`: the chase / turret / rear cameras'): one
// compare while unarmed.
void WorldDone(void* camera, bool third);
// Restores the device's Clear tap: before the logic unloads (its code is this DLL's).
void Stop();
} // namespace depthprobe
