// core\game\rangerate.h: the closing speed is positive toward the player, the two ways agree on a straight approach, and every bad input
// (zero distance, a gap outside the window, NaN) reads as no value.
#include "test.h"

#include "game/rangerate.h"

#include <limits>

void Test_rangerate()
{
    float c = 0;
    // head-on: 1000 m ahead on +x, coming at -200 m/s: closing 200
    const float rel[3] = {1000, 0, 0}, vel[3] = {-200, 0, 0};
    CHECK(rangerate::FromVelocity(rel, vel, c));
    CHECK_NEAR(c, 200, 1e-3);
    // moving away: negative
    const float away[3] = {150, 0, 0};
    CHECK(rangerate::FromVelocity(rel, away, c));
    CHECK_NEAR(c, -150, 1e-3);
    // crossing at right angles: zero
    const float cross[3] = {0, 300, 0};
    CHECK(rangerate::FromVelocity(rel, cross, c));
    CHECK_NEAR(c, 0, 1e-3);
    // oblique: only the line-of-sight part (3-4-5)
    const float relO[3] = {300, 400, 0}, velO[3] = {-100, 0, 0};
    CHECK(rangerate::FromVelocity(relO, velO, c));
    CHECK_NEAR(c, 60, 1e-3);
    // the two ways agree on a straight approach sampled 0.1 s apart
    const float d0 = 1000, d1 = 1000 - 200 * 0.1f;
    CHECK(rangerate::FromDistances(d0, 5.0, d1, 5.1, c));
    CHECK_NEAR(c, 200, 0.01);
    // fails closed
    const float zero[3] = {0, 0, 0}, nan3[3] = {std::numeric_limits<float>::quiet_NaN(), 0, 0};
    c = 7;
    CHECK(!rangerate::FromVelocity(zero, vel, c));
    CHECK(!rangerate::FromVelocity(nan3, vel, c));
    CHECK(!rangerate::FromVelocity(rel, nan3, c));
    CHECK(!rangerate::FromDistances(d0, 5.0, d1, 5.0, c));   // no gap
    CHECK(!rangerate::FromDistances(d0, 5.0, d1, 4.9, c));   // backwards
    CHECK(!rangerate::FromDistances(d0, 5.0, d1, 6.5, c));   // over the window
    CHECK(!rangerate::FromDistances(-1, 5.0, d1, 5.1, c));   // a negative distance
    CHECK(!rangerate::FromDistances(std::numeric_limits<float>::infinity(), 5.0, d1, 5.1, c));
    CHECK_NEAR(c, 7, 0); // untouched by a refusal

    // PositionVelocity: a lane ride's velocity from the positions on the game clock
    {
        rangerate::PositionVelocity pv;
        float v[3] = {};
        CHECK(!pv.Velocity(v)); // nothing yet
        const float p0[3] = {0, 0, 0};
        pv.Add(10.0, p0);
        CHECK(!pv.Velocity(v)); // one sample
        // the game's capped 0.1 s frames at 2500 m/s along -z: one frame's step
        const float p1[3] = {0, 0, -250};
        pv.Add(10.1, p1);
        CHECK(pv.Velocity(v));
        CHECK_NEAR(v[2], -2500, 0.1);
        CHECK_NEAR(v[0], 0, 1e-3);
        // a second read in the same frame changes nothing (several readers a frame)
        const float other[3] = {0, 0, -9999};
        pv.Add(10.1, other);
        CHECK(pv.Velocity(v));
        CHECK_NEAR(v[2], -2500, 0.1);
        CHECK(pv.LastT() == 10.1);
    }
    {
        // 60 fps on a ramp (312.5 m/s^2 from 0): the step over the newest sample >= kWindow back, the speed at the window's middle
        rangerate::PositionVelocity pv;
        const double dt = 1.0 / 60, a = 312.5;
        float v[3] = {};
        for (int f = 0; f <= 300; ++f)
        {
            const double t = f * dt;
            const float p[3] = {static_cast<float>(0.5 * a * t * t), 0, 0};
            pv.Add(100.0 + t, p);
        }
        CHECK(pv.Velocity(v));
        // the window: 5 frames (0.0833 s), its middle 0.0417 s before the last frame (5 s): 312.5 * (5 - 0.0417)
        CHECK_NEAR(v[0], a * (5.0 - 2.5 * dt), 0.5);
        CHECK(v[0] > a * 5.0 - 20); // the lag on the ramp under 20 m/s (the proof's floor)
    }
    {
        // fewer samples than the window (a fresh start): the oldest one kept
        rangerate::PositionVelocity pv;
        float v[3] = {};
        const float a0[3] = {0, 0, 0}, a1[3] = {10, 0, 0};
        pv.Add(1.0, a0);
        pv.Add(1.02, a1);
        CHECK(pv.Velocity(v));
        CHECK_NEAR(v[0], 500, 0.5);
        // fails closed: a gap over kMaxDt starts again, a clock going back starts again, NaN clears
        const float a2[3] = {20, 0, 0};
        pv.Add(3.0, a2);
        CHECK(!pv.Velocity(v));
        pv.Add(3.05, a1);
        CHECK(pv.Velocity(v));
        pv.Add(2.0, a0); // backwards
        CHECK(!pv.Velocity(v));
        pv.Add(2.05, nan3);
        CHECK(!pv.Velocity(v));
        CHECK(pv.LastT() == 0);
        pv.Add(2.1, a0);
        pv.Add(2.1 + 0.001, a1); // a step under kMinDt: no value
        CHECK(!pv.Velocity(v));
    }
    {
        // more frames than kept (400+ fps): the ring drops the oldest, the step stays right
        rangerate::PositionVelocity pv;
        float v[3] = {};
        for (int f = 0; f < 200; ++f)
        {
            const float p[3] = {0, static_cast<float>(f * 0.002 * 80), 0};
            pv.Add(50.0 + f * 0.002, p);
        }
        CHECK(pv.Velocity(v));
        CHECK_NEAR(v[1], 80, 0.05);
    }
    {
        // a lane ride below 10 fps: the world moves 0.1 s a frame (2500 m/s: 250 m) while the game clock adds 0.3 s; the step's own
        // rate reads ~833 m/s, the lane velocity the game's lane speed along the step, whatever the clock (lane range1 w3)
        rangerate::PositionVelocity pv;
        float v[3] = {}, step[3] = {}, lv[3] = {};
        const float dir[3] = {0.6f, 0, -0.8f}; // off-axis: the direction kept
        for (int f = 0; f < 4; ++f)
        {
            const float p[3] = {100 + dir[0] * 250 * f, 7, -50 + dir[2] * 250 * f};
            pv.Add(10.0 + 0.3 * f, p);
        }
        CHECK(pv.Velocity(v));
        CHECK_NEAR(v[2], -0.8 * 250 / 0.3, 0.1);
        CHECK(pv.Step(step));
        CHECK_NEAR(step[0], 0.6 * 250, 1e-3);
        CHECK_NEAR(step[2], -0.8 * 250, 1e-3);
        CHECK(rangerate::LaneVelocity(step, 2500, zero, lv)); // no physics velocity
        CHECK_NEAR(lv[0], 1500, 0.05);
        CHECK_NEAR(lv[1], 0, 1e-3);
        CHECK_NEAR(lv[2], -2000, 0.05);
        // the closing to a body ahead on the lane is the lane speed
        const float ahead[3] = {0.6f * 10000, 0, -0.8f * 10000}, stillRel[3] = {-lv[0], -lv[1], -lv[2]};
        CHECK(rangerate::FromVelocity(ahead, lv, c));
        CHECK_NEAR(c, -2500, 0.1); // the body itself riding away from the player: opening
        CHECK(rangerate::FromVelocity(ahead, stillRel, c)); // the player riding toward a still body: closing
        CHECK_NEAR(c, 2500, 0.1);
        // the physics velocity the game still integrates on a ride adds: along the lane 2500 + 16 = 2516 (range1 w4 probe5_w4)
        const float along[3] = {0.6f * 16, 0, -0.8f * 16};
        CHECK(rangerate::LaneVelocity(step, 2500, along, lv));
        CHECK_NEAR(std::sqrt(lv[0] * lv[0] + lv[1] * lv[1] + lv[2] * lv[2]), 2516, 0.1);
        // off the lane it adds as a vector: 16 m/s up (+y) leaves the lane's components and adds its own
        const float up[3] = {0, 16, 0};
        CHECK(rangerate::LaneVelocity(step, 2500, up, lv));
        CHECK_NEAR(lv[0], 1500, 0.05);
        CHECK_NEAR(lv[1], 16, 1e-3);
        CHECK_NEAR(lv[2], -2000, 0.05);
    }
    {
        // the lane velocity fails closed: an unread speed (-1), NaN, a non-finite step or physics velocity, a step with no
        // length at speed
        float lv[3] = {9, 9, 9};
        const float step[3] = {0, 0, -250}, none[3] = {0, 0, 0}, tiny[3] = {0.01f, 0, 0};
        const float nan = std::numeric_limits<float>::quiet_NaN(), nanStep[3] = {0, nan, 0};
        CHECK(!rangerate::LaneVelocity(step, -1, none, lv));
        CHECK(!rangerate::LaneVelocity(step, nan, none, lv));
        CHECK(!rangerate::LaneVelocity(step, std::numeric_limits<float>::infinity(), none, lv));
        CHECK(!rangerate::LaneVelocity(nanStep, 2500, none, lv));
        CHECK(!rangerate::LaneVelocity(step, 2500, nanStep, lv));
        CHECK(!rangerate::LaneVelocity(none, 2500, none, lv));
        CHECK(!rangerate::LaneVelocity(tiny, 2500, none, lv));
        // at rest on the lane (the entry ring, speed 0, no step): the physics velocity alone
        CHECK(rangerate::LaneVelocity(none, 0, none, lv));
        CHECK(lv[0] == 0 && lv[1] == 0 && lv[2] == 0);
        const float drift[3] = {0, 2, 0};
        CHECK(rangerate::LaneVelocity(none, 0, drift, lv));
        CHECK(lv[0] == 0 && lv[1] == 2 && lv[2] == 0);
        // a speed of 0 with a step: nothing along it
        CHECK(rangerate::LaneVelocity(step, 0, none, lv));
        CHECK_NEAR(lv[2], 0, 1e-6);
        // a single sample: no step
        rangerate::PositionVelocity pv;
        float s[3];
        pv.Add(1.0, step);
        CHECK(!pv.Step(s));
    }
}
