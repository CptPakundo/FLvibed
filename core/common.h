// FLvibed - shared includes and small helpers for every module (at global scope in the logic, in namespace flv_host in the host).
#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
// 16-bit leftovers (minwindef.h: empty `near` / `far`): a variable named `near` broke the build twice
#undef near
#undef far

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int16_t i16;
typedef int32_t i32;

// Read/write a value at an absolute address inside Freelancer.exe's memory.
template <class T> inline T& Mem(uintptr_t addr) { return *reinterpret_cast<T*>(addr); }

inline float Clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// An environment variable of the game process, sized from its value (a fixed buffer once cut FLVIBED_INSTANCE at 15
// characters and the instance silently fell back to the main channel); "" when unset.
inline std::string EnvVar(const char* name)
{
    for (int tries = 0; tries < 3; ++tries) // the value may change between the size query and the read
    {
        const DWORD need = GetEnvironmentVariableA(name, nullptr, 0); // with the terminator
        if (need == 0)
            return {};
        std::string v(need, '\0');
        const DWORD got = GetEnvironmentVariableA(name, &v[0], need); // without the terminator
        if (got < need)
        {
            v.resize(got);
            return v;
        }
    }
    return {};
}

// Test switch: FLVIBED_SIM_WIN7=1 in the game's environment (set it in the shell before deploy.ps1 -Background) makes
// FLvibed take its Windows 7 paths on a newer Windows - XInput without xinput1_4 / xinput1_3 (no DirectX runtime),
// DwmFlush failing (Aero off), every API and DLL newer than Windows 7 unfound at run time (core\host\win7sim.cpp) - so
// the fallbacks can be tested here (tools\build\win7_check.ps1 covers the imports). Never set on a player's machine.
inline bool SimWin7()
{
    static const bool on = EnvVar("FLVIBED_SIM_WIN7") == "1";
    return on;
}

// The test switch: FLVIBED_TEST=1 in the game's environment opens the debug channels (Local\FLControllerShm and
// Local\FLSubtitlesShm: the test tools' commands, replies and test pads). tools\test\deploy.ps1 sets it for every game it starts;
// a player sets it only for a support session (tools\test\harness\README.md "The test switch"). Unset, neither channel exists, so no
// verb can be reached from outside the game.
inline bool TestSwitch()
{
    static const bool on = EnvVar("FLVIBED_TEST") == "1";
    return on;
}

// The parallel test game's instance name (deploy.ps1 -Instance, FLVIBED_INSTANCE); "" = the main install. It names
// the debug channels ("Local\FLControllerShm_<name>") and the background window title.
inline std::string InstanceName() { return EnvVar("FLVIBED_INSTANCE"); }
