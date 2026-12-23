// FLvibed - the steering law of aim::TurnTowards / aim::SteerTowards (core\game\aim.cpp), pure: the aim's yaw and pitch
// off the nose (rad, in the ship's frame) to the mouse-flight steering (sx, sy). The game turns the nose at a RATE from it:
// offset x 1.3 x max_rate (docs\game\flight.md "Steering response"), so the law is a turn rate per angle - a gain per second
// with no frame in it, but for the one frame each steering is held. Host-free: tests\unit\steer_rate_test.cpp steps it in a
// model of the ship's turn at several rates.
#pragma once
#include "common.h"

namespace steerlaw
{
// The frame's floor under the proportional zone (rad): twice the turn the nose makes in one frame at full steering
// (scale x 1.3 x the ship's top turn rate x dt). A hard turn (fullAngle 0, or below this) held a whole frame swung the nose
// past the aim and back - a chatter of ~3.6 deg at 30 fps, 1.2 at 60, 0.6 at 144 (the sim); proportional within two
// frames' turn it settles at every rate, and beyond it the turn is full rate as before. 0 (no floor: the law as before)
// when the turn rate or the frame is not known.
inline float FrameFloor(float scale, float turnRate, float dt)
{
    if (!(turnRate > 0) || !(dt > 0))
        return 0.0f;
    return 2.0f * scale * 1.3f * turnRate * std::min(dt, 0.1f);
}

// The floor this frame by the autopilot's `steer_floor` switch: off = 0, Rate as it was before the floor bit for bit.
inline float FloorFor(bool on, float scale, float turnRate, float dt)
{
    return on ? FrameFloor(scale, turnRate, dt) : 0.0f;
}

// Full rate (`scale`) beyond `fullAngle` (rad), proportional below it (direction kept); `fullAngle` <= 0: full rate at any
// angle (TurnTowards). The proportional zone is never narrower than `floorAngle` (FrameFloor). Within 1e-4 rad of the aim:
// no turn.
inline void Rate(float yaw, float pitch, float scale, float fullAngle, float& sx, float& sy, float floorAngle = 0)
{
    const float len = sqrtf(yaw * yaw + pitch * pitch);
    if (len < 1e-4f)
    {
        sx = sy = 0;
        return;
    }
    const float zone = std::max(fullAngle, floorAngle);
    const float rate = scale * (zone > 0 ? std::min(1.0f, len / zone) : 1.0f);
    sx = yaw / len * rate;
    sy = pitch / len * rate;
}
} // namespace steerlaw
