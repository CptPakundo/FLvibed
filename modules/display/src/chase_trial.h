// The chase camera's trial parts (chasecam.cpp): `winmode camera turns <today> <new>`, the game's own camera for so many frames and FLvibed's for so
// many, in turn, so one flight shows and measures both. Built only with FLV_BENCH_CAMERA, for the clips the maintainer judges by (the shell:
// CL=/DFLV_BENCH_CAMERA, then tools\build\buildlock.ps1 release, flown in a bench world), as core\ui\tune.h keeps its slots to FLV_BENCH_TUNE.
// In every other build kOn is false and each call here is the plain thing it stands for.
#pragma once
#include "game/chase_rules.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <share.h>

namespace chasetrial
{
#ifdef FLV_BENCH_CAMERA
constexpr bool kOn = true;
inline int g_today = 0, g_new = 0, g_frame = 0;
inline bool g_reset = false; // the camera was attached anew in a frame that showed the other one
inline bool Turns() { return g_today > 0; }
inline bool ResetOwed()
{
    const bool owed = g_reset;
    g_reset = false;
    return owed;
}
// `winmode camera keep <file>` (`keep off`): what the law is given, each picture, so a changed law runs over a flight again with no game and no build
// with nothing but a compiler; `mark <n>` numbers the pictures that follow.
inline FILE* g_kept = nullptr;
inline int g_mark = -1, g_per = 0, g_since = 0; // `mark <n> <per>`: the next one every `per` steps
inline void Keep(const chaserules::In& in, const chaserules::Ship& now, const chaserules::Ship& rest, const chaserules::View& v, float dt, bool snap)
{
    if (!g_kept)
        return;
    const chaserules::Given g = {in, now, rest, v, dt, snap};
    const int mark = g_per > 0 && g_mark >= 0 ? g_mark + g_since++ / g_per : g_mark;
    fwrite(&g, sizeof(g), 1, g_kept), fwrite(&mark, sizeof(mark), 1, g_kept);
}
inline bool Command(const char* args)
{
    if (!strncmp(args, " mark ", 6))
    {
        char* end = nullptr;
        g_mark = static_cast<int>(strtol(args + 6, &end, 10)), g_per = atoi(end), g_since = 0;
        return true;
    }
    if (!strncmp(args, " keep ", 6))
    {
        if (g_kept)
            fclose(g_kept), g_kept = nullptr;
        if (strcmp(args + 6, "off") != 0)
            g_kept = _fsopen(args + 6, "wb", _SH_DENYNO);
        return true;
    }
    if (strncmp(args, " turns", 6) != 0)
        return false;
    char* end = nullptr;
    g_today = std::clamp(static_cast<int>(strtol(args + 6, &end, 10)), 0, 8), g_new = std::clamp(atoi(end), g_today, 8), g_frame = 0;
    return true;
}
// The settings of this frame.
inline void Turn(int& fit, int& motion)
{
    if (Turns())
        fit = g_frame++ % (g_today + g_new) >= g_today, motion = 2 * fit;
}
// The layers' state of this frame's camera; `dt` becomes the time since that one was last stepped.
inline chaserules::State& StateOf(int motion, chaserules::State& own, float& dt)
{
    static chaserules::State state[2];
    static float owed[2];
    if (!Turns())
    {
        state[1] = chaserules::State(), owed[1] = 0;
        return own;
    }
    for (float& o : owed)
        o += dt;
    const int which = motion != 0;
    dt = owed[which], owed[which] = 0;
    return state[which];
}
// `solve(share)` runs the game's solver with that much of our pace. In turn both are solved each frame, each with its own past (the
// camera's +0x158 and +0x1EC, the shake's amount), the one this frame shows last; the hits taken from the byte `at` are given back to today's.
template <class F> bool Solve(unsigned char* cam, bool reset, bool ours, float share, unsigned char* at, unsigned char hit, F solve)
{
    static struct Swing
    {
        unsigned char turned[0x58], slack[0x24];
        float shake;
        bool set;
    } swing[2];
    if (!Turns())
    {
        swing[0].set = swing[1].set = false;
        return solve(share);
    }
    bool ok = false;
    g_reset = g_reset || reset;
    float* shake = exe::CameraShake.ok() ? &Mem<float>(exe::CameraShake) : nullptr;
    for (int i : {1 - ours, 0 + ours})
    {
        Swing& s = swing[i];
        if (s.set && !reset)
            memcpy(cam + 0x158, s.turned, sizeof(s.turned)), memcpy(cam + 0x1EC, s.slack, sizeof(s.slack));
        if (s.set && shake)
            *shake = s.shake;
        if (at && i == 0)
            *at |= hit;
        ok = solve(static_cast<float>(i));
        if (at && i == 0)
            *at &= ~hit;
        memcpy(s.turned, cam + 0x158, sizeof(s.turned)), memcpy(s.slack, cam + 0x1EC, sizeof(s.slack)), s.set = true, s.shake = shake ? *shake : 0;
    }
    return ok;
}
#else
constexpr bool kOn = false;
constexpr bool Turns() { return false; }
constexpr bool ResetOwed() { return false; }
inline void Keep(const chaserules::In&, const chaserules::Ship&, const chaserules::Ship&, const chaserules::View&, float, bool) {}
inline bool Command(const char*) { return false; }
inline void Turn(int&, int&) {}
inline chaserules::State& StateOf(int, chaserules::State& own, float&) { return own; }
template <class F> bool Solve(unsigned char*, bool, bool, float share, unsigned char*, unsigned char, F solve) { return solve(share); }
#endif
} // namespace chasetrial
