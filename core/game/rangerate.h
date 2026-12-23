// A ship's range rate to the player: its closing speed (m/s; positive = closing, as aim::Target::closing and space::Missile::closing), two
// ways - from the relative velocity projected on the line of sight (the physics' velocities: space::ShipMotionOf), and from the distance
// across two samples. Both fail closed: a zero distance, a sample gap outside (kMinDt, kMaxDt], or a non-finite input reads as no value.
// Pure (no game): tests\unit\rangerate_test.cpp; the debug verb `rangerate` (core\game\space_debug.cpp) prints both.
#pragma once

#include <cmath>

namespace rangerate
{
constexpr double kMinDt = 0.005, kMaxDt = 1.0; // s: the window two distance samples must fall in

inline bool Finite3(const float v[3]) { return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]); }

// `rel` = its position - the player's, `relVel` = its velocity - the player's (world, m and m/s).
inline bool FromVelocity(const float rel[3], const float relVel[3], float& closing)
{
    if (!Finite3(rel) || !Finite3(relVel))
        return false;
    const float d = std::sqrt(rel[0] * rel[0] + rel[1] * rel[1] + rel[2] * rel[2]);
    if (!(d > 1e-3f))
        return false;
    closing = -(relVel[0] * rel[0] + relVel[1] * rel[1] + relVel[2] * rel[2]) / d;
    return std::isfinite(closing);
}

// Distances `d0` at time `t0` and `d1` at `t1` (any clock, seconds).
inline bool FromDistances(float d0, double t0, float d1, double t1, float& closing)
{
    const double dt = t1 - t0;
    if (!std::isfinite(d0) || !std::isfinite(d1) || d0 < 0 || d1 < 0 || !std::isfinite(dt) || dt <= kMinDt || dt > kMaxDt)
        return false;
    closing = static_cast<float>((d0 - d1) / dt);
    return std::isfinite(closing);
}

// A body's velocity from its own positions on the game clock, for a motion its physics velocity does not carry: a trade lane
// ride moves the ship by position (Common.dll's lane update 0x062C19D0 adds speed x dt to the position and only stores the speed;
// get_velocity reads ~2 m/s on a ride: docs\game\flight.md "Lane ride timing"); on a lane only its Step's direction is used
// (LaneVelocity: the game clock is not world time below 10 fps). Fed once per frame (a second sample at the same
// time is ignored); the velocity is the step from the newest sample at least kWindow older than the last (a few frames at 60
// fps, one at the game's capped 0.1 s frame), or from the oldest one kept when no sample is that old. A gap over kMaxDt, a
// clock that went back or a non-finite input starts again: no value until a later sample (fails closed).
class PositionVelocity
{
public:
    static constexpr double kWindow = 0.08; // s of game time the step is measured over (at least, when the samples reach it)
    static constexpr int kN = 32;           // samples kept (kWindow at up to ~400 frames a second)

    void Add(double t, const float p[3])
    {
        if (!std::isfinite(t) || !Finite3(p))
        {
            n_ = 0;
            return;
        }
        if (n_)
        {
            const double last = t_[Index(n_ - 1)];
            if (t == last)
                return;
            if (t < last || t - last > kMaxDt)
                n_ = 0;
        }
        if (n_ == kN)
            head_ = (head_ + 1) % kN, --n_;
        const int i = Index(n_++);
        t_[i] = t;
        p_[i][0] = p[0], p_[i][1] = p[1], p_[i][2] = p[2];
    }
    // The velocity (m/s) at the last sample; false with fewer than two samples or a step under kMinDt.
    bool Velocity(float out[3]) const
    {
        int ref = 0, last = 0;
        if (!Span(ref, last))
            return false;
        const double dt = t_[last] - t_[ref];
        for (int i = 0; i < 3; ++i)
            out[i] = static_cast<float>((p_[last][i] - p_[ref][i]) / dt);
        return Finite3(out);
    }
    // The same step's displacement (m), not divided by its time (a direction that no clock reaches); false as Velocity.
    bool Step(float out[3]) const
    {
        int ref = 0, last = 0;
        if (!Span(ref, last))
            return false;
        for (int i = 0; i < 3; ++i)
            out[i] = p_[last][i] - p_[ref][i];
        return Finite3(out);
    }
    // The time of the last sample (0: none).
    double LastT() const { return n_ ? t_[Index(n_ - 1)] : 0.0; }

private:
    int Index(int k) const { return (head_ + k) % kN; }
    // The step's two samples (ring indexes): the last and the newest at least kWindow older (else the oldest kept); false with
    // fewer than two samples or a time between them outside (kMinDt, kMaxDt].
    bool Span(int& ref, int& last) const
    {
        if (n_ < 2)
            return false;
        last = Index(n_ - 1);
        ref = Index(0);
        for (int k = n_ - 2; k >= 0; --k)
            if (t_[last] - t_[Index(k)] >= kWindow)
            {
                ref = Index(k);
                break;
            }
        const double dt = t_[last] - t_[ref];
        return dt > kMinDt && dt <= kMaxDt;
    }
    double t_[kN] = {};
    float p_[kN][3] = {};
    int n_ = 0, head_ = 0;
};

constexpr float kMinStepM = 0.05f;  // m: a step shorter than this gives no direction
constexpr float kStillSpeed = 1.0f; // m/s: a lane speed under this with no step is at rest

// A trade lane ride's velocity (m/s): the game's own lane speed (CShip::get_tradelane_speed: the rate the lane update moves the
// position at, per world second) along the ship's step (PositionVelocity::Step: the direction only), plus the physics velocity
// `phys` (get_velocity), which the game still integrates on a ride: measured with fixeddt 30 (lane range1 w4, run
// research\experience\runs\range1_20261202\probe5_w4): the range changed 2514.5..2518.5 m/s at lane speed 2500 with a
// leftover physics speed of 16.0 along the line of sight (step / lane speed 1.006 on all 183 full-speed reads); w3's ride kept
// 47.95. That ride's physics velocity lay along the lane, so a vector sum and a sum of speeds were not told apart there: the
// vector sum is the model (two position updates, each by its own velocity). Not the step's own rate: it is measured on the
// game clock, which below 10 fps runs ahead of world time (the game steps the world at most 0.1 s a frame while the clock adds
// the frame's wall time: ~2.9x at 3 fps, w3). False (no value) when the speed is unread (negative, as -1, or non-finite), the
// step or `phys` non-finite, or the step under kMinStepM while the speed is kStillSpeed or more (no direction yet); a speed under
// kStillSpeed with no step adds nothing to `phys`.
inline bool LaneVelocity(const float step[3], float speed, const float phys[3], float out[3])
{
    if (!std::isfinite(speed) || speed < 0 || !Finite3(step) || !Finite3(phys))
        return false;
    const double len = std::sqrt(double(step[0]) * step[0] + double(step[1]) * step[1] + double(step[2]) * step[2]);
    if (!(len >= kMinStepM))
    {
        if (speed >= kStillSpeed)
            return false;
        out[0] = phys[0], out[1] = phys[1], out[2] = phys[2];
        return true;
    }
    for (int i = 0; i < 3; ++i)
        out[i] = static_cast<float>(step[i] / len * speed + phys[i]);
    return Finite3(out);
}
} // namespace rangerate
