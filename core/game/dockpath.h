// FLvibed - the game's dock maneuver's path as read (ai::DockPath) and its judgement: which reads are a path (pure, no
// game: compiled into the unit tests, tests\unit\dockpath_test.cpp). ai.cpp reads the fields (ReadDockBehavior), this
// judges them.
#pragma once
#include "common.h"

namespace ai
{
// The path the game's dock maneuver flies (Common.dll DockBehavior, the behaviour manager's dock slot; Freelancer-Decomp
// common_dockbehavior.cpp, docs\game\combat.md "The dock maneuver's path"): its state (1 the goto toward `dest` in
// cruise, 2 the move to `intercept`, 3 / 4 the request and its wait, 6 / 8 / 9 the line, spline and move onto `dest`),
// its kind (lane: a lane ring, the ride's start; bay: a base's or gate's bay), the point it docks at (`dest`: the lane's
// start, a bay's p1), the way it docks along (`facing`) and the side point it turns in at (`intercept`, set entering 2).
// False when the manager runs no dock or the values do not read as a path (fails closed).
struct DockPathRead
{
    int state = 0;
    // flags +0x32C = the target's object type (CSimple::get_type): 0x80 a lane ring, 0x40 a jump gate (`lane` / `bay`
    // name these two: the dock point and its way come from get_lane_start / the gate's bay), 0x800 a jump hole, 0x20 a
    // planet's docking ring, 0x100 a station, ...
    u32 flags = 0;
    bool lane = false, bay = false;
    // `points`: the points the path uses are set (the game fills a station's bay's at the grant; for 0xC0 dest at the
    // start, the intercept entering 2); saved +0x3FC the mount, radius +0x408 the berth's, cap +0x46C the speed cap
    // (1000 = none). A 0xC0 path's saved is not part of it (zeroed while unset, below).
    bool points = false;
    float dest[3] = {}, facing[3] = {}, intercept[3] = {}, saved[3] = {};
    float radius = 0, cap = 0;
    // the final approach's Catmull-Rom spline P0..P3 (+0x348, built entering state 8 and rebuilt there while the ship
    // faces off it); `spline` false before state 8 or when its points do not read as one ending at the dock point
    bool spline = false;
    float sp[4][3] = {};
};

// The fields as read (state, flags, lane / bay, the points, facing, radius, cap, sp) judged as a path: fills `points`
// and `spline`, zeroes the points the game has not set yet, false when they do not read as one (ai::DockPath's answer).
bool JudgeDockPath(DockPathRead& out);
} // namespace ai
