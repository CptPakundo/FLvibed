// The autopilot's aim and steering stepped at 30, 60, 144 and 240 frames a second (the maintainer, 18 Nov 2026: "as
// independent of frame rates as possible"; unit apaim): core\game\framerate.h (the per-second ease and rounds), the warm
// elastic band of core\game\avoid.cpp over time, and core\game\steer_law.h in a model of the ship's turn. Each must give the
// same result in seconds at every rate, and at the anchor's 1/144 s what the per-frame code gave (framerate::kAnchorFps).
#include "test.h"

#include "game/avoid.h"
#include "game/framerate.h"
#include "game/steer_law.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace
{
const float kRates[] = {30, 60, 144, 240};

// The ease's remainder after `sec` seconds at `fps` (a target held at 1 from 0): new = per second, old = 0.2 a frame.
float EaseLeft(float fps, float sec, bool old)
{
    const float dt = 1 / fps;
    const int n = static_cast<int>(std::lround(sec * fps));
    float x = 0;
    for (int i = 0; i < n; ++i)
        x += (1 - x) * (old ? 0.2f : framerate::EaseShare(0.2f, dt));
    return 1 - x;
}

// The path centring as GeoPathAim runs it, toward a target that moves (a slow sweep plus a step every 0.7 s, ~100 m
// scale) for `sec` s at `fps`: the largest |new - old| between the per-second ease and 0.2 a frame (`diff`), and the
// probe's gap measures - the mean |want - centre| BEFORE the frame's update (what `ap steerstats` printed) and the
// time-averaged one (before + after the update over 2: the centre is held through the frame).
struct Centring
{
    float diff = 0, gapBefore = 0, gapMean = 0;
};
Centring Centre(float fps, float sec)
{
    const float dt = 1 / fps;
    const int n = static_cast<int>(std::lround(sec * fps));
    float x = 0, xo = 0;
    double before = 0, after = 0;
    Centring c;
    for (int i = 1; i <= n; ++i)
    {
        const float t = static_cast<float>(i) * dt;
        const float want = 40.0f * std::sin(1.3f * t) + (static_cast<int>(t / 0.7f) % 2 ? 60.0f : 0.0f);
        before += std::fabs(want - x);
        x += (want - x) * framerate::EaseShare(0.2f, dt);
        xo += (want - xo) * 0.2f;
        after += std::fabs(want - x);
        c.diff = std::max(c.diff, std::fabs(x - xo));
    }
    c.gapBefore = static_cast<float>(before / n);
    c.gapMean = static_cast<float>((before + after) / 2 / n);
    return c;
}

space::Obstacle Rock(float x, float y, float z, float radius, u32 id)
{
    space::Obstacle o;
    o.pos[0] = x, o.pos[1] = y, o.pos[2] = z;
    o.radius = radius;
    o.id = id;
    return o;
}

// The warm band flown for `sec` seconds at `fps`: the ship at 200 m/s straight down -z past a 150 m solar 30 m off the
// line, 900 m ahead; the steer point at the end. `oldRounds`: every frame the full 30 rounds (the code before apaim: the
// anchor's own dt runs exactly `iterations` every frame, checked below).
void BandAfter(float fps, float sec, bool oldRounds, float out[3], bool& blocked)
{
    avoid::Input in;
    in.vel[2] = -200;
    in.aim[2] = -3000;
    in.shipRadius = 10;
    in.turnRate = 1.6f;
    in.dt = oldRounds ? 1.0f / framerate::kAnchorFps : 1 / fps;
    avoid::Memory mem;
    const std::vector<space::Obstacle> rocks = {Rock(30, 0, -900, 150, 7)};
    const int n = static_cast<int>(std::lround(sec * fps));
    avoid::Result r;
    for (int i = 0; i <= n; ++i) // (a frame at 0 and one at `sec` exactly, at every rate)
    {
        in.pos[2] = in.vel[2] * static_cast<float>(i) / fps;
        r = avoid::Steer(in, rocks, mem);
    }
    blocked = r.blocked;
    out[0] = r.steer[0], out[1] = r.steer[1], out[2] = r.steer[2];
}

// The CPU a warm band costs per call (microseconds, the mean of 400 calls after a warm-up) at a frame's `dt`, the ship at
// 200 m/s with the solar of BandAfter and `extra` more 60 m rocks round the line; `rounds`: what each call ran (0: the
// line came clear, nothing timed worth the name).
double SteerMicros(float dt, int extra, int& rounds)
{
    avoid::Input in;
    in.vel[2] = -200;
    in.aim[2] = -3000;
    in.dt = dt;
    avoid::Memory mem;
    std::vector<space::Obstacle> rocks = {Rock(30, 0, -900, 150, 7)};
    for (int i = 0; i < extra; ++i)
        rocks.push_back(Rock(350.0f * std::cos(i * 0.9f), 350.0f * std::sin(i * 0.9f), -400.0f - 30.0f * i, 60, 100 + i));
    for (int i = 0; i < 20; ++i)
        avoid::Steer(in, rocks, mem);
    float carry = 0;
    rounds = mem.active ? framerate::Rounds(30, dt, carry) : 0;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 400; ++i)
        avoid::Steer(in, rocks, mem);
    const auto t1 = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::micro>(t1 - t0).count() / 400;
}

// The ship's turn (one axis): the steering law each frame from the angle left, the game's turn rate = steer x 1.3 x
// max_rate (docs\game\flight.md "Steering response"), reached with the ship's own lag tau = rotation_inertia /
// angular_drag (torque - drag x w = I w'), integrated exactly over the frame. From `start` rad off the aim for `sec` s.
struct Turn
{
    float arrive = -1; // s until the nose first comes within 2 deg
    float settle = -1; // s until the angle stays under 2 deg (sensitive: the swing's return through 2 deg)
    float over = 0;   // the largest swing past the aim (deg)
    float wobble = 0;  // the largest angle off the aim over the last second (deg)
};
Turn Fly(float fps, float fullAngle, float maxRate, float tau, bool floor, float start = 1.0472f, float sec = 6)
{
    const float dt = 1 / fps, k = std::exp(-dt / tau);
    const int n = static_cast<int>(std::lround(sec * fps));
    float e = start, w = 0; // the angle left (rad), the nose's rate toward the aim (rad/s)
    Turn t;
    float lastBig = 0;
    for (int i = 1; i <= n; ++i)
    {
        float sx = 0, sy = 0;
        steerlaw::Rate(e, 0, 0.77f, fullAngle, sx, sy, floor ? steerlaw::FrameFloor(0.77f, maxRate, dt) : 0.0f);
        const float cmd = sx * 1.3f * maxRate;
        e -= cmd * dt + (w - cmd) * tau * (1 - k);
        w = cmd + (w - cmd) * k;
        const float time = i * dt;
        if (std::fabs(e) >= 2 / 57.29578f)
            lastBig = time;
        else if (t.arrive < 0)
            t.arrive = time;
        if (e < 0)
            t.over = std::max(t.over, -e * 57.29578f);
        if (time > sec - 1)
            t.wobble = std::max(t.wobble, std::fabs(e) * 57.29578f);
    }
    t.settle = lastBig;
    return t;
}
} // namespace

void Test_steer_rate()
{
    // ---- framerate::EaseShare, anchored at 144 fps (the maintainer, 30 Nov 2026: "Tight, like fast PCs"): 0.2 a frame at
    // 144 fps as before (1 - 0.8f is 1.5e-8 under 0.2f: within 1e-7, not bit for bit); the same seconds at every rate
    CHECK(std::fabs(framerate::EaseShare(0.2f, 1.0f / 144) - 0.2f) <= 1e-7f);
    CHECK(framerate::EaseShare(0.2f, 0) == 0 && framerate::EaseShare(1.0f, 0.01f) == 1.0f);
    CHECK(framerate::EaseShare(0.2f, 0.25f) <= 1.0f && framerate::EaseShare(0.2f, 1.0f / 30) < 0.7f); // (stable: never past)
    const float want = std::pow(0.8f, 24.0f); // 1/6 s = 24 frames at 144 (and 5 / 10 / 40 whole frames at 30 / 60 / 240)
    for (const float fps : kRates)
    {
        const float left = EaseLeft(fps, 1.0f / 6, false);
        CHECK(std::fabs(left - want) < 0.01f * want);
        if (g_test.verbose)
            std::printf("  ease 1/6 s at %3.0f fps: left %.5f (per second), %.5f (0.2 a frame, before)\n", fps, left,
                        EaseLeft(fps, 1.0f / 6, true));
    }
    // (before: the ease 1/6 s after a step left 33 % at 30 fps and 0.5 % at 144 - a rate in it)
    CHECK(EaseLeft(30, 1.0f / 6, true) > 10 * EaseLeft(144, 1.0f / 6, true));
    // the centring toward a moving target: at 144 fps the old one within 1e-4 m over 10 s; at every rate the time-averaged
    // gap within 10 % of 144's; the gap read before the frame's update (the probe's) grows as the frame gets longer even
    // with the same time constant (dt / share of a held target: x1.46 at 30 fps, x1.16 at 60) - printed for the game mark
    {
        const Centring c144 = Centre(144, 10);
        CHECK(c144.diff <= 1e-4f);
        for (const float fps : kRates)
        {
            const Centring c = Centre(fps, 10);
            CHECK(std::fabs(c.gapMean - c144.gapMean) <= 0.1f * c144.gapMean);
            if (g_test.verbose)
                std::printf("  centring at %3.0f fps: time-averaged gap %.3f m, before the update %.3f m (x%.3f of 144's); "
                            "new vs 0.2 a frame %.2e m\n",
                            fps, c.gapMean, c.gapBefore, c.gapBefore / c144.gapBefore, c.diff);
        }
    }

    // ---- framerate::Rounds: 30 per anchor frame - every frame 30 at 144 fps (an hour of frames), 4320 a second at any
    // rate, 144 every frame at 30 fps (under the cap), a long frame capped at RoundsCap (216: full rounds down to 20 fps)
    {
        float carry = 0;
        bool all30 = true;
        for (int i = 0; i < 144 * 3600; ++i)
            all30 = all30 && framerate::Rounds(30, 1.0f / 144, carry) == 30;
        CHECK(all30);
        for (const float fps : kRates)
        {
            carry = 0;
            int sum = 0;
            for (int i = 0; i < static_cast<int>(fps); ++i)
                sum += framerate::Rounds(30, 1 / fps, carry);
            CHECK(std::abs(sum - 4320) <= 1);
        }
        carry = 0;
        bool all144 = true;
        for (int i = 0; i < 30 * 600; ++i)
            all144 = all144 && framerate::Rounds(30, 1.0f / 30, carry) == 144;
        CHECK(all144);
        CHECK(framerate::RoundsCap(30) == 216);
        carry = 0;
        CHECK(framerate::Rounds(30, 1.0f / 20, carry) == 216);
        carry = 0.5f;
        CHECK(framerate::Rounds(30, 0.25f, carry) == 216 && carry == 0);
        CHECK(framerate::Rounds(30, 0, carry) == 0);
    }

    // ---- the warm band over 1 s: the steer point the same at every rate (it was not: the rounds ran per frame)
    {
        float ref[3];
        bool refBlocked = false;
        BandAfter(240, 1.0f, false, ref, refBlocked);
        CHECK(refBlocked);
        float spreadNew = 0, spreadOld = 0, oldRef[3];
        bool b = false;
        BandAfter(240, 1.0f, true, oldRef, b);
        for (const float fps : kRates)
        {
            float s[3], o[3];
            bool blocked = false, ob = false;
            BandAfter(fps, 1.0f, false, s, blocked);
            BandAfter(fps, 1.0f, true, o, ob);
            CHECK(blocked);
            const float dn = std::sqrt((s[0] - ref[0]) * (s[0] - ref[0]) + (s[1] - ref[1]) * (s[1] - ref[1]) +
                                       (s[2] - ref[2]) * (s[2] - ref[2]));
            const float dold = std::sqrt((o[0] - oldRef[0]) * (o[0] - oldRef[0]) + (o[1] - oldRef[1]) * (o[1] - oldRef[1]) +
                                         (o[2] - oldRef[2]) * (o[2] - oldRef[2]));
            spreadNew = std::max(spreadNew, dn), spreadOld = std::max(spreadOld, dold);
            if (g_test.verbose)
                std::printf("  band 1 s at %3.0f fps: steer (%.1f, %.1f, %.1f) %.2f m off 240's; before %.2f m off\n", fps,
                            s[0], s[1], s[2], dn, dold);
        }
        CHECK(spreadNew < 5.0f);
        // at 144 fps the band is the old one exactly
        float n144[3], o144[3];
        bool x = false;
        BandAfter(144, 1.0f, false, n144, x);
        BandAfter(144, 1.0f, true, o144, x);
        CHECK(n144[0] == o144[0] && n144[1] == o144[1] && n144[2] == o144[2]);
        if (g_test.verbose)
        {
            std::printf("  band spread across rates: %.2f m (per second) vs %.2f m (before)\n", spreadNew, spreadOld);
            // the CPU (not asserted: the machine's): a warm call at 144 fps (30 rounds), 30 fps (144) and a capped frame
            for (const int extra : {0, 40})
                for (const float dt : {1.0f / 144, 1.0f / 30, 0.25f})
                {
                    int rounds = 0;
                    const double us = SteerMicros(dt, extra, rounds);
                    std::printf("  band CPU: %2d more rocks, dt %.4f s: %3d rounds, %.1f us a call, %.2f ms a second at that "
                                "rate\n",
                                extra, dt, rounds, us, us / dt / 1000);
                }
        }
    }

    // ---- the steering law in the ship's turn (ships from instance 19's shiparch.ini: ge_fighter 25000 / 15000 rad/s, tau 3800 / 15000; li_elite 50000 / 40000,
    // 8400 / 40000)
    const struct
    {
        const char* name;
        float maxRate, tau;
    } kShips[] = {{"ge_fighter", 25000.0f / 15000, 3800.0f / 15000}, {"li_elite", 50000.0f / 40000, 8400.0f / 40000}};
    // Every law (the navigation's 0.8 / 0.35, the avoidance's 0.15 / 0.02, the hard turn's 0) with the frame's floor:
    // - no chatter at any rate: the wobble over the last second < 0.3 deg. Without the floor the hard laws chattered round
    //   the aim (fullAngle 0: 3.6 / 1.2 / 0.6 deg at 30 / 60 / 144 fps, ge_fighter; 0.02: 1.9 deg at 30) - asserted below
    //   at those rates, so the check is the floor's and fails with it off;
    // - at the aim within a frame of 240 fps's;
    // - past the aim within HALF A FRAME'S FULL TURN of 240 fps's swing (scale x 1.3 x turn rate / fps / 2: 1.6 deg at 30
    //   fps, 0.8 at 60, 0.33 at 144 for ge_fighter). Why not a flat 0.5 deg: the swing past the aim of a 60 deg turn is the
    //   ship's own lag (tau 0.21-0.25 s), and a steering held a whole frame adds about half a frame's turn to it - with
    //   any law, the navigation's 0.35 too, which the floor never touches (8.16 deg at 30 fps vs 7.30 at 240); measured:
    //   1.42 deg at 30 fps for the hard laws, 0.59 at 60;
    // - the hard laws settle (stay under 2 deg) no later than without the floor plus 3.5 frames; at 30 fps, where fullAngle
    //   0 never settled without it, they do. Not asserted against 240 fps: the floor's zone is two frames' turn, so at 30
    //   fps (6.4 deg) the last approach is gentler and settles ~0.5 s later than at 240 (0.8 deg) - the price of a floor
    //   proportional to the frame, printed with -v.
    for (const auto& ship : kShips)
        for (const float fa : {0.8f, 0.35f, 0.15f, 0.02f, 0.0f})
        {
            const Turn ref = Fly(240, fa, ship.maxRate, ship.tau, true);
            for (const float fps : kRates)
            {
                const Turn t = Fly(fps, fa, ship.maxRate, ship.tau, true), was = Fly(fps, fa, ship.maxRate, ship.tau, false);
                if (g_test.verbose)
                    std::printf("  turn %s fullAngle %.2f at %3.0f fps: at %.3f s, settled %.3f s, past the aim %.2f deg, wobble "
                                "%.2f deg (without the floor: %.3f s, %.3f s, %.2f, %.2f)\n",
                                ship.name, fa, fps, t.arrive, t.settle, t.over, t.wobble, was.arrive, was.settle, was.over,
                                was.wobble);
                const float halfFrameTurn = 0.77f * 1.3f * ship.maxRate / fps * 0.5f * 57.29578f; // deg
                CHECK(t.arrive > 0 && std::fabs(t.arrive - ref.arrive) <= 1 / 30.0f + 0.02f);
                CHECK(std::fabs(t.over - ref.over) <= halfFrameTurn);
                CHECK(t.wobble < 0.3f);
                if ((fa == 0 && fps <= 144) || (fa == 0.02f && fps == 30)) // (the rates the floor's claim is made at)
                    CHECK(was.wobble >= 0.3f);
                if (fa < 0.15f)
                    CHECK(t.settle < 5 && t.settle <= was.settle + 3.5f / fps); // (6 s flown: < 5 = settled)
                if (fa >= 0.35f && fps >= 30) // (the navigation laws: the floor never reaches them at 30 fps and up)
                    CHECK(t.settle == was.settle && t.over == was.over);
            }
        }
    // ---- `steer_floor` 0: the law before the floor bit for bit (OldRate = e7d921dc's steerlaw::Rate, copied), over a grid
    // of angles, laws (negative, 0, the hard 0.02, the navigation's), scales, ships and frame rates
    {
        const auto oldRate = [](float yaw, float pitch, float scale, float fullAngle, float& sx, float& sy) {
            const float len = sqrtf(yaw * yaw + pitch * pitch);
            if (len < 1e-4f)
            {
                sx = sy = 0;
                return;
            }
            const float rate = scale * (fullAngle > 0 ? std::min(1.0f, len / fullAngle) : 1.0f);
            sx = yaw / len * rate;
            sy = pitch / len * rate;
        };
        int same = 0, cases = 0, floorBites = 0;
        for (const float fa : {-0.1f, 0.0f, 0.02f, 0.15f, 0.35f, 0.8f})
            for (const float scale : {0.77f, 1.0f})
                for (const float turnRate : {0.0f, 1.25f, 25000.0f / 15000})
                    for (const float fps : kRates)
                        for (int iy = -12; iy <= 12; ++iy)
                            for (int ip = -12; ip <= 12; ip += 3)
                            {
                                const float yaw = iy * 0.0173f + 0.00003f * ip, pitch = ip * 0.0091f;
                                float ox = 0, oy = 0, nx = 0, ny = 0, fx = 0, fy = 0;
                                oldRate(yaw, pitch, scale, fa, ox, oy);
                                steerlaw::Rate(yaw, pitch, scale, fa, nx, ny, steerlaw::FloorFor(false, scale, turnRate, 1 / fps));
                                steerlaw::Rate(yaw, pitch, scale, fa, fx, fy, steerlaw::FloorFor(true, scale, turnRate, 1 / fps));
                                ++cases;
                                same += std::memcmp(&ox, &nx, sizeof ox) == 0 && std::memcmp(&oy, &ny, sizeof oy) == 0;
                                floorBites += fx != ox || fy != oy;
                            }
        CHECK(same == cases);
        CHECK(floorBites > 0); // (the grid reaches the floor: on differs from the old law somewhere)
        if (g_test.verbose)
            std::printf("  steer_floor 0: %d of %d cases bit for bit the old law; on: %d differ\n", same, cases, floorBites);
    }
    CHECK(steerlaw::FrameFloor(0.77f, 0, 0.016f) == 0 && steerlaw::FrameFloor(0.77f, 1.6f, 0) == 0);
    {
        float sx = 0, sy = 0; // beyond the floor: full rate, the direction kept
        steerlaw::Rate(0.3f, 0.4f, 0.77f, 0, sx, sy, 0.1f);
        CHECK(std::fabs(sx - 0.77f * 0.6f) < 1e-6f && std::fabs(sy - 0.77f * 0.8f) < 1e-6f);
    }
}
