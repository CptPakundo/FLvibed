// core\game\dockpath.cpp: the game's dock path judged as read (ai::DockPath). A lane ring's / gate's path is judged on
// the points it uses: a stale `saved` (set by the game only entering state 3) no longer refuses states 2 and 3
// (GitHub 96, 28 Nov 2026: the countdown then guessed a fresh goto and read 6.7 s short at a far-side lane ring).
#include "test.h"

#include "game/dockpath.h"

#include <cmath>
#include <limits>

namespace
{
ai::DockPathRead Lane(int state)
{
    // lr_a_approach (recorded 28 Nov 2026, tests\game\lane_rings.ps1 -Record): its `R` row at 11.578 s, state 2
    ai::DockPathRead r;
    r.state = state, r.flags = 0x80, r.lane = true, r.radius = -1, r.cap = 1000;
    const float facing[3] = {0.597180367f, 0, 0.802106977f}, dest[3] = {5929.99854f, -254.508514f, -49086.1016f};
    const float intercept[3] = {6112.50439f, -279.774139f, -49393.918f}, saved[3] = {480025728, 1.92010291e+09f, 7.5793536e+09f};
    for (int i = 0; i < 3; ++i)
        r.facing[i] = facing[i], r.dest[i] = dest[i], r.intercept[i] = intercept[i], r.saved[i] = saved[i];
    return r;
}
} // namespace

void Test_dockpath()
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    // state 2 with the stale saved as recorded: a path, its intercept kept, saved zeroed
    {
        ai::DockPathRead r = Lane(2);
        CHECK(ai::JudgeDockPath(r));
        CHECK(r.points && !r.spline);
        CHECK(r.intercept[0] == 6112.50439f && r.saved[0] == 0 && r.saved[2] == 0);
    }
    // ringmid's NaN saved (dock_sites 28 Nov 2026) in states 2 and 3
    for (int state : {2, 3})
    {
        ai::DockPathRead r = Lane(state);
        r.saved[0] = r.saved[1] = r.saved[2] = nan;
        CHECK(ai::JudgeDockPath(r) && r.points);
    }
    // state 1: a stale intercept (ringnear_5000 read 1.8e28) zeroed, the path read
    {
        ai::DockPathRead r = Lane(1);
        r.intercept[2] = 1.8e28f;
        CHECK(ai::JudgeDockPath(r) && r.intercept[2] == 0);
    }
    // what the path uses still judged: no dock point, an unset intercept from state 2 on, a way that is not one
    {
        ai::DockPathRead r = Lane(2);
        r.dest[0] = r.dest[1] = r.dest[2] = 0;
        CHECK(!ai::JudgeDockPath(r));
        r = Lane(2), r.intercept[1] = nan;
        CHECK(!ai::JudgeDockPath(r));
        r = Lane(6), r.facing[0] = 0.2f;
        CHECK(!ai::JudgeDockPath(r));
        r = Lane(0);
        CHECK(!ai::JudgeDockPath(r));
        r = Lane(2), r.bay = true;
        CHECK(!ai::JudgeDockPath(r));
    }
    // the spline from state 8: finite, ending within 5 m of the dock point
    {
        ai::DockPathRead r = Lane(8);
        for (int p = 0; p < 4; ++p)
            for (int i = 0; i < 3; ++i)
                r.sp[p][i] = r.dest[i] + (p - 2) * 50.0f;
        CHECK(ai::JudgeDockPath(r) && r.spline);
        r.sp[2][0] += 10;
        CHECK(ai::JudgeDockPath(r) && !r.spline);
    }
    // a station: read whatever its points (unset until the grant: points false), its saved still judged
    {
        ai::DockPathRead r;
        r.state = 1, r.flags = 0x100, r.radius = 30, r.cap = 1000;
        CHECK(ai::JudgeDockPath(r) && !r.points);
        r.state = 6, r.dest[0] = 5000, r.intercept[0] = 5200, r.saved[0] = 4900;
        CHECK(ai::JudgeDockPath(r) && r.points);
        r.saved[1] = nan;
        CHECK(ai::JudgeDockPath(r) && !r.points);
    }
}
