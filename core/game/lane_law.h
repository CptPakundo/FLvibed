// FLvibed - the trade lane ride law, read from the game. Header only: the logic plans with it (route.h), the host's chase camera takes the top speed (ride_read.h).
#pragma once
#include "hook.h"

namespace lanelaw
{
// Common.dll's LaneAction constants (found by signature in its code; the measured values when not found) and the measured overheads.
struct Law
{
    float speed = 2500;      // ride speed (m/s)
    float accel = 312.5f;    // entry ramp (m/s^2): 0.125 of the speed per second
    float endSpeed = 400;    // the last segment slows linearly with distance to this (m/s)
    float exitRate = 2500;   // leaving by free flight: linear slowdown (m/s^2; 2500 -> 0 in 1.0 s, ~1.25 km)
    float endDwell = 0.87f;  // after the last ring until free flight (s) ...
    float endCarry = 213;    // ... and how far past the ring (m)
    float entryDelay = 0.8f; // fast entry: request -> ride (s)
    bool fromGame = false;   // speed / ramp / end speed read from Common.dll
    bool viaFluf = false;    // ... from its original code, FLUF's adjustable lane speed standing in the running one
};

// Read on the game's thread alone, so no reader can meet it half filled: the planner, the autopilot and the HUD in the logic's frame (route::Law), the chase
// camera in the game's own update (ride_read.h TopsOf). FLvibed's worker threads call neither (20 Dec 2026).
inline const Law& Read()
{
    static Law law;
    static bool read = false;
    if (read || !GetModuleHandleA("common.dll"))
        return law;
    // Common.dll's LaneAction update (RVA 0x619D0): the end phase computes 1 - (1 - END / SPEED) x progress -
    // `fld [SPEED]; fdivr [END]; fsubr [1.0]; fmul [esp+40]; fsubr [1.0]`; the entry ramp adds dt x RAMP to the speed
    // fraction - `fmul [RAMP]; fadd [ebp+EC]; fst [ebp+EC]`. HDE 0.7.1: 2500 (float), 400 and 0.125 (doubles).
    static const char kEndSig[] = "D9 05 ?? ?? ?? ?? DC 3D ?? ?? ?? ?? D8 2D ?? ?? ?? ?? D8 4C 24 40 D8 2D";
    uintptr_t end = hk::FindModuleData("common.dll", kEndSig, 2);
    uintptr_t endConst = hk::FindModuleData("common.dll", kEndSig, 8);
    if (!end)
    {
        // FLUF's AllowAdjustableTradelaneSpeed (always on; FLUF Source\Common\Fixes\AllowAdjustableTradelaneSpeed.cpp
        // 98-108) replaces `fld [SPEED]` with a jump into FLUF that loads the speed from its equipment manipulator -
        // AbstractEquipmentManipulator::GetTradelaneSpeed returns 2500, the game's constant, unless a FLUF module
        // overrides it (none shipped with the nightly does). The law is read from the original code (the module's
        // file) only when the patched instruction is that jump into restore-style code (FLUF); anything else = the
        // defaults (fails closed).
        const uintptr_t at = hk::FindInModuleOriginal("common.dll", kEndSig, 0);
        uintptr_t to = 0;
        __try
        {
            if (at && Mem<u8>(at) == 0xE9)
                to = at + 5 + Mem<i32>(at + 1);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            to = 0;
        }
        uintptr_t speedAt = 0, endAt = 0;
        if (to && hk::IsRestoreStyle(to) && hk::OriginalPointer(at + 2, &speedAt) && hk::OriginalPointer(at + 8, &endAt))
        {
            end = speedAt;
            endConst = endAt;
            law.viaFluf = true;
        }
    }
    const uintptr_t ramp = hk::FindModuleData("common.dll", "DC 0D ?? ?? ?? ?? D8 85 EC 00 00 00 D9 95 EC 00 00 00", 2);
    if (end && endConst && ramp)
    {
        __try
        {
            const float speed = Mem<float>(end);
            const double endSpeed = Mem<double>(endConst), rate = Mem<double>(ramp);
            if (speed > 100 && speed < 100000 && endSpeed > 0 && endSpeed < speed && rate > 0 && rate < 10)
            {
                law.speed = speed;
                law.endSpeed = static_cast<float>(endSpeed);
                law.accel = static_cast<float>(rate) * speed;
                law.exitRate = speed; // measured: from full speed to rest in 1.0 s
                law.fromGame = true;
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
        }
    }
    read = true;
    return law;
}
} // namespace lanelaw
