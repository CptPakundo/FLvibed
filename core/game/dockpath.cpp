// FLvibed - the dock path's judgement (dockpath.h): moved out of ai.cpp's DockPath (GitHub 96) so the unit tests reach it.
#include "game/dockpath.h"

#include <cmath>
#include <cstring>

namespace ai
{
namespace
{
// a point as the game stores one: finite, inside the universe's 1e7 m
bool Point(const float p[3])
{
    for (int i = 0; i < 3; ++i)
        if (!std::isfinite(p[i]) || std::fabs(p[i]) >= 1e7f)
            return false;
    return true;
}
// set: away from the origin (a station's points read 0,0,0 until the grant; a real point sits away from the origin by
// the dest's distance to it, which a 0xC0 point and a bay's after the grant always do)
bool Set(const float p[3]) { return Point(p) && p[0] * p[0] + p[1] * p[1] + p[2] * p[2] > 1; }
} // namespace

bool JudgeDockPath(DockPathRead& out)
{
    out.points = out.spline = false;
    if (out.state < 1 || out.state > 13 || !out.flags || (out.lane && out.bay))
        return false;
    const bool scalars = std::isfinite(out.cap) && std::isfinite(out.radius);
    if (!(out.lane || out.bay))
    {
        // a station, a docking ring, a jump hole: no way, no spline; its points from the grant on
        out.points = scalars && Set(out.dest) && Point(out.intercept) && Point(out.saved);
        return true;
    }
    // 0xC0 (a lane ring, a gate): RecomputeApproach sets dest and facing at the start (get_lane_start; Freelancer-Decomp
    // common_dockbehavior.cpp 489-500), the intercept is set entering 2 (EnterState 2), saved entering 3 for a lane ring
    // (UpdateApproachTail case 3: SavedPosition3fc = DestPoint3cc) and never read by the path. Until the game sets them
    // they hold whatever the behaviour held: a fresh lane dock's goto read nothing (GitHub 96), and saved read NaN /
    // 7.6e9 in states 2 and 3 (28 Nov 2026: tests\game\dock_sites.ps1 ringmid_1800 / _5000 and the lane_rings record of
    // lr_a_approach), when the old judgement refused the whole path and the countdown fell back to its guess of a
    // fresh goto (6.7 s short at ringmid). Those zeroed, the path judged on what it uses.
    if (!Point(out.saved))
        memset(out.saved, 0, sizeof(out.saved));
    if (out.state == 1 && !Point(out.intercept))
        memset(out.intercept, 0, sizeof(out.intercept));
    out.points = scalars && Set(out.dest) && Point(out.intercept);
    if (!out.points)
        return false;
    // the spline (BuildFinalApproachSpline: P2 = the dock point + Field444, zero but in a formation): from state 8 on,
    // finite, ending within 5 m of the dock point
    out.spline = out.state >= 8;
    for (int p = 0; p < 4 && out.spline; ++p)
        out.spline = Point(out.sp[p]);
    if (out.spline)
    {
        const float dx = out.sp[2][0] - out.dest[0], dy = out.sp[2][1] - out.dest[1], dz = out.sp[2][2] - out.dest[2];
        out.spline = dx * dx + dy * dy + dz * dz < 25;
    }
    // a unit way
    const float f2 = out.facing[0] * out.facing[0] + out.facing[1] * out.facing[1] + out.facing[2] * out.facing[2];
    return f2 > 0.98f && f2 < 1.02f;
}
} // namespace ai
