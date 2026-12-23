// FLvibed - frame-rate independent stepping for code that runs once a frame (the maintainer, 18 Nov 2026: the autopilot "as
// independent of frame rates as possible"). Each helper restates a per-frame number as a per-second one anchored at
// kAnchorFps, so at dt = 1 / kAnchorFps the result equals the old per-frame number and at any other rate the same happens in
// seconds. The anchor is 144 fps (the maintainer, 30 Nov 2026: "Tight, like fast PCs (Rec.)" - every PC gets the steering
// the per-frame numbers gave at 144 fps).
// Pure, header-only (tests\unit\steer_rate_test.cpp); the sites that still count frames: tools\test\framerate_marks.tsv.
#pragma once
#include "common.h"

#include <cmath>

namespace framerate
{
// The frame rate whose per-frame numbers are kept: the sites pass their number per one frame at this rate.
constexpr float kAnchorFps = 144.0f;
// The slowest steady frame rate whose frames still get all their rounds (Rounds' cap per frame: kAnchorFps / kFullRoundsFps
// anchor frames' worth; a slower frame - a hitch, the game's 0.25 s dt clamp - runs the cap and drops the rest).
constexpr float kFullRoundsFps = 20.0f;

// The share of the way to a target an ease takes this frame: `perAnchorFrame` of it per 1 / kAnchorFps s, so the remainder
// decays as (1 - perAnchorFrame)^(kAnchorFps t) in seconds whatever the rate - an exact exponential in time, never above 1
// at a long frame (was: x += (want - x) * k each frame - k per frame at any rate).
inline float EaseShare(float perAnchorFrame, float dt)
{
    if (!(dt > 0))
        return 0.0f;
    if (perAnchorFrame >= 1.0f)
        return 1.0f;
    return 1.0f - std::pow(1.0f - perAnchorFrame, dt * kAnchorFps);
}

// The most rounds Rounds runs in one frame for `perAnchorFrame` rounds per anchor frame (rounded up).
inline int RoundsCap(int perAnchorFrame)
{
    return static_cast<int>(std::ceil(static_cast<float>(perAnchorFrame) * kAnchorFps / kFullRoundsFps - 1e-3f));
}

// The whole rounds of an iterated relaxation to run this frame for `perAnchorFrame` rounds per 1 / kAnchorFps s (a
// warm-started solver stepped once a frame: rounds per SECOND kept), the fraction carried to the next frame in `carry`; at
// most RoundsCap in one frame (a long frame does not cost a burst; what it could not run is dropped, not carried). A
// fraction under 1e-3 of a round is dropped too, so at the anchor's own dt every frame runs exactly `perAnchorFrame`
// (float 1/144 x 144 x 30 lands a hair off 30: carried, it would add a round about once an hour).
inline int Rounds(int perAnchorFrame, float dt, float& carry)
{
    if (!(dt > 0))
        return 0;
    const float want = static_cast<float>(perAnchorFrame) * kAnchorFps * dt + carry;
    int n = static_cast<int>(want + 1e-3f); // (1e-3: a hair under a whole number is that number)
    carry = want - static_cast<float>(n);
    if (carry < 1e-3f)
        carry = 0;
    const int cap = RoundsCap(perAnchorFrame);
    if (n > cap)
        n = cap, carry = 0;
    return n;
}
} // namespace framerate
