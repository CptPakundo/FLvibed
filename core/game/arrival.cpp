// FLvibed - the time left of a goto or a dock as a pure function of one refresh's reads (arrival.h). Moved out of
// hudinfo.cpp unchanged in its arithmetic (GitHub 96, audit 157_ E): the game's reads became In's fields.
#include "game/arrival.h"
#include "game/geom.h"

#include <cmath>
#include <cstdlib>
#include <sstream>

namespace arrival
{
using geom::Dist;
namespace
{
// The dock countdown is the sum of the game's remaining dock states (Common.dll DockBehavior, Freelancer-Decomp
// common_dockbehavior.cpp EnterState / UpdateApproachTail; docs\FREELANCER_RE.md "The dock maneuver's path", "Every dock
// kind"; GitHub 96, audit 153_ RETHINK), the state read live (ai::DockPath), each state's time from its own end rule:
// state 1 a goto with range kDockGotoRange (to the dock point for a lane ring / gate, else to the object's box); state 2
// a move to the intercept point (range kDockMoveRange; a lane ring / gate skips it from the approach side); 3 / 4 the
// request and its grant; a berth's 6 / 7 / 9 at the speed cap kBayCap through intercept -> dest -> saved (the mount);
// a lane ring's / gate's 6 the face at 10 m/s, 8 the spline. Game values: EnterState 1 (range 1000), 2 (range 64, the
// intercept 200 - 64 back), 6 / 7 / 9 (cap 18 = .data 0x063EBDB8, face angle pi/8).
static constexpr float kDockGotoRange = 1000, kDockMoveRange = 64, kBayCap = kBerthCap, kFaceAngle = 0.3927f;
// a lane ring's / gate's state 6 caps the speed at 10 m/s while it faces the dock point (EnterState 6 for 0xC0:
// MaxApproachSpeed46c = 10.0f, 062c4213)
static constexpr float kLaneFaceCap = 10;
// The goto reports its end one AI tick late: measured 17 Nov 2026 (audit 153_ RETHINK, 4 gate and 4 lane ring legs) its
// last state-1 read 955-1009 m from the dock point at 72-300 m/s, ~25 m inside the range on average.
static constexpr float kGotoLate = 25;
// The request and its grant (states 3 / 4) take 0.19-0.26 s (audit 153_ RETHINK, every dock kind); the ship flies on.
// A jump hole's jump starts there and its sequence (HUD 2's jump countdown, the jump read) 0.62-0.67 s after the goto's
// end (2 legs).
static constexpr float kGrant = 0.2f, kHoleJumpStart = 0.65f;
// A planet's docking ring (0x20) is a berth whose sequence ends early: 1 -> 3 / 4 -> 2 -> 6 -> 9, never 7 (UpdateApproach-
// Tail case 6: CombatFlag344 set; EnterState 9 then returns before the cap, Mode 0 to the mount), and the landing scene
// starts entering 9 (cine within 0.06 s). State 6 (to the intercept, range 10, cap 18) takes kArriveSlow more than
// (d - 10) / 18 (the arrive's slowing: 2.83 / 2.72 s against 2.50 / 2.44); docked kRingLand after 9's entry (the landing
// scene and the room's load: 4.60 / 4.47 s). Measured 17 Nov 2026, Pittsburgh from 5 / 8 km, audit 153_ (run impl1p).
static constexpr float kStateSixRange = 10, kArriveSlow = 0.3f, kRingLand = 4.5f;
// A berth's dock ends where the ship reaches the bay's docking sphere, not the mount: the last position in space lay
// 9.8 m from Fort Bush's mount (radius 10), 5.0 from Baltimore's (4.5), 4.5-6.4 from Newark's (5) - the radius read in
// `ai dock` (DockBehavior) from state 2 on, before it from get_dock_hardpoints (Bay::radius). And the path at the cap
// takes longer than its length / 18: on the game clock (dock_sites runs n96b / n96c, the tuning legs Fort Bush 1.8 / 5 km,
// Baltimore 5 km, Newark 5 km, 8 recordings) state 7's entry to the end = (path - radius) / 18 + 0.57-0.72 s (mean 0.63),
// state 9's entry to the end = (way to the mount - radius) / 18 + 0.32-0.41 s (mean 0.37): the speed under the cap
// (17.6-18.1 m/s in 7, 16.9-17.6 in 9) and the turn at p1. The earlier per-base spread (13.2-14.7 s, read on the wall
// clock under fixeddt) was the clock: on the game clock each base's tail repeats within 0.05 s. (A constant end alone,
// without the radius, was tried on 28 Nov 2026 and taken back: Fort Bush, radius 10, read 0.3 s longer than Baltimore.)
static constexpr float kBayEnd = 0.63f, kBayEndLast = 0.37f;
// The dock maneuver engages cruise at its start (measured 17 Nov 2026, tests\game\dock_cruise_probe.ps1: within 0.05 s of the
// op) when its goto (state 1) has farther than this to fly: New York -> Colorado gate from 2,100 m from the centre no /
// 2,400 m yes (goto ~500 / ~800 m), Fort Bush 2,200 no / 2,600 yes (goto ~620 / ~1,020 m), Li01 lane rings at 1.8 km
// yes (goto ~900 m) (docs\FREELANCER_RE.md "Docking"); not found in the game's data. The ETA's first frames can come
// before the engine reads engaged: within kDockCruiseLead of the dock's first read it assumes the game's choice.
// Pittsburgh's docking ring from 1.8 km (a goto of ~713 m to its box) never engaged it (recorded leg
// tests\unit\fixtures\eta\basePittsburgh_1800: engaged 0 throughout; audit 153_ "STATE tune offline"): the threshold lies
// between ~713 and ~800 m, taken at their middle.
static constexpr float kDockCruiseGoto = 750;
static constexpr double kDockCruiseLead = 0.5;
// The game's goto (USER_MANEUVER_GOTO, Freelancer.exe 0x4D9049-0x4D913C) stops at a range: a waypoint (type 0x200) 100 m,
// a docking ring (0x80) 750 m, else the target's radius x 5 (0x30000), x 2 (0x140000), x 0.5 (0xF: moons, planets,
// suns, black holes) or x 1, at least 100 m. Measured for a waypoint: the ship ends ~140 m short (docs "Goto"), so
// ~40 m before its range.
static constexpr float kGotoOvershoot = 40;
// A ship whose way points off the target turns it at its speed (measured 17 Nov 2026, audit 153_ run 3, the dock to a
// Li01 ring from 1.4 km begun at 78 m/s flying away from it: the way swung ~154 deg in ~3.1 s, speed held, ~0.87 rad/s
// = 0.52 of the Starflier's full-input turn rate 1.667; docs\FREELANCER_RE.md "Docking"). A measured share, not game data.
static constexpr float kManeuverTurnShare = 0.52f;

// The goto's stop range for its target (the exe's rule above)
static float GotoRange(const In& in)
{
    const u32 type = in.type;
    if (!in.typeOk)
        return 100;
    if (type == 0x200)
        return 100;
    if (type == 0x80)
        return 750;
    const float factor = type & 0x30000 ? 5.0f : type & 0x140000 ? 2.0f : type & 0x680000 ? 1.0f : type & 0xF ? 0.5f : 1.0f;
    return std::max(100.0f, factor * in.targetRadius);
}

// The metres the dock's goto to an object (state 1 for every kind but a lane ring / gate) still flies along the line to
// its centre: it ends when the box clearance - from the ship's sphere along that line to where the line enters the
// object's box (common_aiintercept.cpp EstimateLeadInterceptDistance: a ray from the ship + its radius toward the
// object's position, the box in the object's axes) - is within kDockGotoRange. Without the box, the physical radius.
// -1 when the object is unknown.
static float GotoObjectLeft(const In& in, const float me[3])
{
    const float *c = in.c, *rot = in.rot, *mn = in.mn, *mx = in.mx;
    if (!in.poseOk)
        return -1;
    const float d = Dist(me, c);
    if (d < 1)
        return 0;
    float hit = -1; // from the ship to the box along the line
    if (in.extOk)
    {
        // the line in the box's axes (rot's rows: world = rot x local, so local = rot^T x world)
        float o[3] = {}, w[3] = {};
        for (int col = 0; col < 3; ++col)
            for (int r = 0; r < 3; ++r)
                o[col] += rot[r * 3 + col] * (me[r] - c[r]), w[col] += rot[r * 3 + col] * (c[r] - me[r]) / d;
        float t0 = 0, t1 = 2 * d;
        bool inside = true;
        for (int k = 0; k < 3 && inside; ++k)
        {
            if (std::fabs(w[k]) < 1e-6f)
            {
                inside = o[k] >= mn[k] && o[k] <= mx[k];
                continue;
            }
            float a = (mn[k] - o[k]) / w[k], b = (mx[k] - o[k]) / w[k];
            if (a > b)
                std::swap(a, b);
            t0 = std::max(t0, a), t1 = std::min(t1, b), inside = t0 <= t1;
        }
        if (inside)
            hit = t0;
    }
    if (hit < 0)
        hit = std::max(0.0f, d - in.targetRadius);
    return std::max(0.0f, hit - in.shipRadius - (kDockGotoRange - kGotoLate));
}

// The dock maneuver's path to a lane ring (Common.dll DockBehavior; Freelancer-Decomp common_dockbehavior.cpp EnterState
// 1 / 2, BuildFinalApproachSpline; docs\FREELANCER_RE.md "The dock maneuver's path"): (1) a goto toward the lane's start
// in cruise, which ends ~950 m before it (op range 1000 m; measured 17 Nov 2026, audit 153_ run 4: the drop from 300 m/s
// begins 950 m out) and leaves cruise; (2) a move to the intercept point, 136 m back from the start along the lane's way
// (64 - 200 m) with a side offset and a random +-128 m along the ring's up axis (read once the game has set it); (3..9) the
// request, then (8) a Catmull-Rom spline from the ship onto the lane's way into its start (flight::DockSpline), where
// the lane takes the ship (no stop). The spline is the game's own once built (read, state 8); before, the one it builds
// from the ship as it flies now (from the goto's end, flying at the start, while the goto runs). GitHub 96 (verify run of
// 17 Nov 2026, 2.7 km): straight from the request on read ~1.1 s short, the old dog-leg via the intercept's base ~0.7 s
// long in cruise. `aim` is the next point flown at; `left` the path's length from the ship; `cruiseFrom` the path left
// where cruise ends; `back` the ship's back axis (null: unknown). True when the path starts along the ship's nose (the
// turn is in it).
// Gates too (0x40: the same states; the jump starts as the spline ends). The far side (the goto's end, or the ship in
// state 2, ahead of the dock point along its way: UpdateApproachTail case 2, `Along < 0` skips the move): the move to the
// intercept (read in state 2; before, predicted from EnterState 2's rule with `side` = 2/3 of the target's size along
// its x axis to the ship's side, the spread's mean 0) ends kDockMoveRange short of it, the face there (`faceAngle`: the
// turn left past pi/8), then the line into the dock point. States 3 to 6 nose off by more than pi/8: the face, then the
// line. `via`: the path has a face (no arc turn, no cruise dip); `after` the path after the face (0: no face).
static constexpr float kDockGotoEnd = kDockGotoRange - kGotoLate, kLaneInterceptBack = 200 - kDockMoveRange;
// metres ahead of the dock point along the lane's way (the game's `Along`, UpdateApproachTail case 2)
static float Along(const Dock& p, const float q[3])
{
    return (q[0] - p.dest[0]) * p.facing[0] + (q[1] - p.dest[1]) * p.facing[1] + (q[2] - p.dest[2]) * p.facing[2];
}
static bool LanePathLeft(const Dock& p, const float me[3], const float* back, const float side[3], float aim[3],
                         float& left, float& cruiseFrom, float& faceAngle, bool& via, float& after)
{
    faceAngle = 0, via = false, after = 0;
    memcpy(aim, p.dest, sizeof(float) * 3);
    const float dsd = Dist(me, p.dest);
    const auto ahead = [&](const float q[3]) { return Along(p, q) >= 0; };
    const auto angle = [](const float a[3], const float b[3], const float c[3]) { // between a -> b and b -> c
        float u[3], v[3], nu = 0, nv = 0, dot = 0;
        for (int k = 0; k < 3; ++k)
            u[k] = b[k] - a[k], v[k] = c[k] - b[k], nu += u[k] * u[k], nv += v[k] * v[k], dot += u[k] * v[k];
        return nu > 1 && nv > 1 ? std::acos(std::clamp(dot / std::sqrt(nu * nv), -1.0f, 1.0f)) : 0.0f;
    };
    const bool inGoto = p.state <= 1 && dsd > kDockGotoEnd;
    float g[3];
    for (int k = 0; k < 3; ++k)
        g[k] = inGoto ? p.dest[k] + (me[k] - p.dest[k]) * (kDockGotoEnd / dsd) : me[k];
    if (p.state <= 2 && ahead(g))
    {
        float i0[3], im[3];
        for (int k = 0; k < 3; ++k)
            i0[k] = p.dest[k] - kLaneInterceptBack * p.facing[k] + side[k];
        // (the read one in state 2, set entering it: farther than its spread from the rule's, not read as one)
        const float* ip = p.state == 2 && Dist(p.intercept, i0) < 400 ? p.intercept : i0;
        // (The game's move ends earlier, where the ship passes the dock point's plane: UpdateApproachTail case 2's
        // `Along < 0` leaves it each tick, ~70 m before kDockMoveRange short of the intercept at ringmid_1800 / _5000.
        // Tried in the replay on 28 Nov 2026: that end read those legs short, the worst error 1.01 -> 2.01 / 0.75 ->
        // 1.25 s; with the spline after the face in place of the line 1.66 / 0.85 s; the spline alone 0.74 / 1.14 s.
        // The line from kDockMoveRange short stands for the plane's end plus the spline's longer way.)
        const float gi = Dist(g, ip), cut = gi > kDockMoveRange ? (gi - kDockMoveRange) / gi : 0;
        for (int k = 0; k < 3; ++k)
            im[k] = g[k] + (ip[k] - g[k]) * cut;
        if (!inGoto)
            memcpy(aim, ip, sizeof(float) * 3);
        faceAngle = std::max(0.0f, angle(g, im, p.dest) - kFaceAngle);
        after = faceAngle > 0 ? Dist(im, p.dest) : 0;
        cruiseFrom = Dist(g, im) + Dist(im, p.dest);
        left = (inGoto ? dsd - kDockGotoEnd : 0) + cruiseFrom;
        via = true;
        return false;
    }
    // the request (3 / 4, the ship flying on) and state 6: the face toward the dock point, done within pi/8 (EnterState 6
    // for 0xC0: SetAngleWeight8c(pi/8), the cap 10 m/s; UpdateApproachTail case 6: FaceIdea's 1 enters 8). The nose's
    // angle from the back axis itself: a point 1 m ahead fell under angle()'s 1 m floor and read 0, so the face never
    // counted (ringmid_1800 / _5000, 17 Nov 2026: state 6 held 2.09 / 1.65 s from a nose 109 / 111 deg off).
    if (p.state >= 3 && p.state <= 6 && back && dsd > 1)
    {
        const float nose = -(back[0] * (p.dest[0] - me[0]) + back[1] * (p.dest[1] - me[1]) + back[2] * (p.dest[2] - me[2])) / dsd;
        const float off = std::acos(std::clamp(nose, -1.0f, 1.0f)) - kFaceAngle;
        if (off > 0)
        {
            faceAngle = off, via = true;
            left = cruiseFrom = after = dsd;
            return false;
        }
    }
    float sp[4][3];
    if (inGoto)
    {
        // the goto flies at the start: at its end the nose points there
        float gb[3];
        for (int k = 0; k < 3; ++k)
            gb[k] = (me[k] - p.dest[k]) / dsd;
        flight::DockSpline(g, gb, p.dest, p.facing, sp);
        cruiseFrom = flight::SplineLeft(sp, g);
        left = dsd - kDockGotoEnd + cruiseFrom;
        return false;
    }
    if (p.state == 8 && p.spline)
    {
        left = cruiseFrom = flight::SplineLeft(p.sp, me);
        return true;
    }
    if (p.state <= 8 && back)
    {
        flight::DockSpline(me, back, p.dest, p.facing, sp);
        left = cruiseFrom = flight::SplineLeft(sp, me);
        return true;
    }
    left = cruiseFrom = dsd;
    return false;
}

// The flight toward `to` as the ship flies now: a way off the point turns first, an arc at the speed held (GitHub 96: a
// dock begun flying away read ~3 s short), the cruise charge running on; `rest` the straight from the arc's end (or the
// ship), `closing` the speed toward the point (a ship turning toward it, or drifting away, closes slower). Nearly at rest
// the velocity's way is noise: the nose's, the arc at the engine's speed (verify run of 17 Nov 2026: a base dock's first
// read at rest read 1.1 s short without it). Inside two arc radii the way swings anyway: no turn (run 4 at a gate's p2
// re-planned 0:01 up to 0:07). Seconds of turn.
static float TurnToward(flight::Model& m, const In& in, const float me[3], const float to[3], float& rest, float& closing)
{
    const float* back = in.back;
    const float d = Dist(me, to);
    closing = d > 1 ? (in.vel[0] * (to[0] - me[0]) + in.vel[1] * (to[1] - me[1]) + in.vel[2] * (to[2] - me[2])) / d : 0;
    rest = d;
    const float speed = std::sqrt(in.vel[0] * in.vel[0] + in.vel[1] * in.vel[1] + in.vel[2] * in.vel[2]);
    const bool still = speed <= 20;
    const float w = kManeuverTurnShare * m.turnRate, r = w > 0 ? (still ? std::max(speed, m.engine.top()) : speed) / w : 0;
    if (!(w > 0 && r > 0 && d > 2 * r))
        return 0;
    const float nose = -(back[0] * (to[0] - me[0]) + back[1] * (to[1] - me[1]) + back[2] * (to[2] - me[2])) / d;
    const float c = std::clamp(still ? nose : closing / std::max(1.0f, speed), -1.0f, 1.0f), angle = std::acos(c);
    const float along = d - r * std::sin(angle), across = r * (1 - c);
    rest = std::sqrt(along * along + across * across);
    closing = speed;
    const float turn = angle / w;
    m.cruiseChargeElapsed += turn;
    return turn;
}

} // namespace

// (A self-correction from the ship's progress - the sum's fall per wall second over 1 s windows inside one dock state,
// kept as a slow mean rate, the answer sum / rate - was tried offline on rec2, 17 Nov 2026, and rejected: tuning 8 -> 5 of
// 25 with windows within 15 % of the clock, 7 of 25 within 7 %: the errors are offsets present from a leg's first 2 s.)
float Eta(const In& in, Memo& memo, Parts& parts)
{
    const u32 target = in.target;
    const bool dock = in.dock;
    float me[3], to[3];
    if (!target || !in.meOk)
        return -1;
    memcpy(me, in.me, sizeof(me));
    // the dock's first read (a new target, or none read for a second, starts afresh)
    const double now = in.now;
    if (target != memo.firstOf || now - memo.lastAt > 1.0)
        memo.firstOf = target, memo.firstAt = now, memo.readOf = 0;
    memo.lastAt = now;
    if (in.read && in.dp.state >= 1)
        memo.readOf = target, memo.readAt = now, memo.readDp = in.dp;
    if (!in.modelOk)
        return -1;
    flight::Model m = in.m;
    const float* back = in.back; // the ship's back axis (rot's column 2; aim.cpp's -forward)
    const float speed = std::sqrt(in.vel[0] * in.vel[0] + in.vel[1] * in.vel[1] + in.vel[2] * in.vel[2]);
    // the player's dock: the game's dock states (ai::DockPath), each state's clock from its entry. A dock to a lane ring
    // or a gate whose state does not read yet (a fresh dock's goto, state 1: 4 of 6 recorded lane-ring legs read nothing
    // until state 2 or 6, audit 153_ "STATE tune offline") is that goto all the same (the target's type, CSimple 0x80 /
    // 0x40, is the dock's kind: common_dockbehavior.cpp branches on it): its dock point taken at the target's centre
    // (the hardpoint lies within the target's radius), approached from the ship's side.
    // A read that fails after the dock's state was read (the state machine lives on: GitHub 96, the guess of a fresh goto
    // then counted a dock in state 6 or 8 as a goto to the target's centre): the last read state for kReadHold, then
    // nothing; the guess only while nothing past the goto was read in this dock.
    constexpr double kReadHold = 1.0;
    const bool readBefore = !in.read && dock && memo.readOf == target;
    const bool held = readBefore && now - memo.readAt <= kReadHold;
    if (readBefore && !held && memo.readDp.state > 1)
        return -1;
    Dock unread;
    const bool guess = !in.read && !held && dock && in.typeOk && (in.type & 0xC0) && in.poseOk && Dist(me, in.c) > 1;
    if (guess)
    {
        unread.state = 1, unread.flags = in.type, unread.lane = (in.type & 0x80) != 0, unread.bay = !unread.lane;
        const float d = Dist(me, in.c);
        for (int k = 0; k < 3; ++k)
            unread.dest[k] = in.c[k], unread.facing[k] = (in.c[k] - me[k]) / d;
    }
    const Dock& dp = held ? memo.readDp : guess ? unread : in.dp;
    const bool read = in.read || held || guess;
    if (!read)
        memo.stateWas = -1;
    else if (dp.state != memo.stateWas)
    {
        if (memo.stateWas == 1 || (memo.stateWas < 0 && dp.state > 1))
            memo.gotoEndAt = now;
        memo.stateWas = dp.state, memo.stateAt = now;
    }
    // the dock's goto engages cruise at its start when it has far to go (measured 17 Nov 2026, tests\game\dock_cruise_probe.ps1
    // and audit 153_ RETHINK: a goto of 500-620 m none, 800-1,020 m cruise, at a gate, a station and lane rings; not
    // found in the game's data); the engine can read engaged a moment after the dock's first read
    const auto cruiseAtStart = [&](float gotoLeft) {
        if (dock && !m.cruiseEngaged && now - memo.firstAt < kDockCruiseLead && gotoLeft > kDockCruiseGoto)
            m.cruiseEngaged = true, m.cruiseChargeElapsed = 0;
    };
    if (read)
    {
        float turn = 0, run = 0, seq = 0, rest = 0, closing = speed, pathLeft = 0, cruiseFrom = 0, faceAngle = 0;
        char kind = 'g';
        int index = -1;
        const float *c = in.c, *rot = in.rot;
        const bool pose = in.poseOk;
        if (dp.lane || dp.bay)
        {
            // a lane ring / gate: the goto to the dock point, the far side's move, the face, the spline
            kind = dp.lane ? 'r' : 'g';
            float side[3] = {};
            if (pose) // EnterState(2): 2/3 of the target's size along its x axis, to the ship's side
            {
                const float x[3] = {rot[0], rot[3], rot[6]}, size = in.targetRadius * 2.0f / 3.0f;
                const float s = (me[0] - dp.dest[0]) * x[0] + (me[1] - dp.dest[1]) * x[1] + (me[2] - dp.dest[2]) * x[2] > 0
                                    ? size : -size;
                for (int i = 0; i < 3; ++i)
                    side[i] = x[i] * s;
            }
            bool via = false;
            float after = 0;
            const bool along = LanePathLeft(dp, me, back, side, to, pathLeft, cruiseFrom, faceAngle, via, after);
            cruiseAtStart(std::max(0.0f, Dist(me, dp.dest) - kDockGotoEnd));
            const float d = Dist(me, to);
            rest = along ? pathLeft : d;
            if (!along && !(via && dp.state >= 3))
                turn = TurnToward(m, in, me, to, rest, closing);
            if (!along)
                rest += std::max(0.0f, pathLeft - d); // the path beyond the point flown at now
            // the face turns at the maneuver's share of the turn rate (kManeuverTurnShare: ringmid_1800 / _5000's state
            // 6 held 2.09 / 1.65 s for 1.51 / 1.55 rad past pi/8, 0.43 / 0.56 of the full rate) under state 6's cap
            // (EnterState 6 for 0xC0: 10 m/s), and the line after it starts from that cap
            const float faceRate = kManeuverTurnShare * m.turnRate;
            // (the face starts after the request and its grant, kGrant, the ship flying on past the point)
            const float face = faceRate > 0 && faceAngle > 0 ? faceAngle / faceRate + (dp.state <= 4 ? kGrant : 0) : 0;
            // the lane takes the ship at the engine's speed, the gate's jump starts on the spline's end: no stop
            if (face > 0 && after > 0 && after <= rest)
            {
                flight::Model line = m;
                line.cruiseEngaged = false;
                const float before = rest - after;
                run = face + (before > 1 ? flight::TimeToReach(m, closing, before, false, std::max(1.0f, cruiseFrom - after), false) : 0) +
                      flight::TimeToReach(line, std::min(std::max(closing, 0.0f), kLaneFaceCap), after, false, 0, false);
            }
            else
                run = face + flight::TimeToReach(m, closing, rest, false, std::max(1.0f, cruiseFrom), !via);
        }
        else if (dp.flags & 0x800)
        {
            // a jump hole: its jump starts at the grant. The goto to the object's box, then the request
            kind = 'h';
            const float after = kHoleJumpStart;
            const float* oc = in.pos;
            const float g = dp.state <= 1 ? GotoObjectLeft(in, me) : 0;
            if (g > 0 && in.posOk)
            {
                cruiseAtStart(g);
                const float dc = Dist(me, oc);
                for (int i = 0; i < 3; ++i)
                    to[i] = me[i] + (oc[i] - me[i]) * (g / std::max(1.0f, dc));
                turn = TurnToward(m, in, me, to, rest, closing);
                run = flight::TimeToReach(m, closing, rest, false, 0, false);
                seq = after;
            }
            else
                seq = std::max(0.05f, after - static_cast<float>(now - (dp.state <= 1 ? now : memo.gotoEndAt)));
        }
        else
        {
            // a berth (a station, ...): the goto to the object's box (state 1, then the request 3 / 4 while it flies
            // on), the move to the intercept (2, range 64), then at the cap: to the intercept (6), the dest (7), the
            // saved point (9: the mount). The points read from the grant on; before, the bay's p2 / p1 / mount
            // (get_dock_hardpoints; FB: intercept - dest 192 m, dest - saved 73 m = p2 -> p1 -> mount) of the bay the
            // game assigned, else the nearest p2 to the goto's end. A planet's docking ring (0x20) the same to the end of
            // 6, then the landing (kRingLand).
            const bool ring = (dp.flags & 0x20) != 0;
            kind = ring ? 'p' : 'b';
            float I[3], D[3], S[3], E[3];
            memcpy(E, me, sizeof(E));
            float g = 0;
            if ((dp.state <= 1 || !dp.points) && pose && (g = GotoObjectLeft(in, me)) > 0)
            {
                const float dc = Dist(me, c);
                for (int i = 0; i < 3; ++i)
                    E[i] = me[i] + (c[i] - me[i]) * (g / std::max(1.0f, dc));
            }
            // (the grant sets them, entering 2: states 3 / 4 come before it - 1 -> 3 / 4 -> 2 - and hold the last
            // dock's or nothing, which JudgeDockPath's 1 m from the origin let pass: Newark 1.8 km read 548 s in state 3,
            // run n96fix, 28 Nov 2026)
            bool have = dp.points && (dp.state == 2 || dp.state >= 6);
            float sphere = 0; // the bay's docking sphere: the dock ends on it (kBayEnd)
            if (have)
                memcpy(I, dp.intercept, sizeof(I)), memcpy(D, dp.dest, sizeof(D)), memcpy(S, dp.saved, sizeof(S)),
                    sphere = std::max(0.0f, dp.radius);
            else
            {
                index = in.portIndex; // (ai::DockPort leaves its index whatever the port)
                const bool assigned = in.portOk && in.port == target && index >= 0;
                float best = -1;
                for (int pass = 0; pass < 2 && best < 0; ++pass)
                    for (const Bay& b : in.bays)
                        if (assigned ? b.index == index : pass == 1 || b.type == 1)
                        {
                            const float dd = Dist(E, b.p2);
                            if (best < 0 || dd < best)
                                best = dd, index = b.index, memcpy(I, b.p2, sizeof(I)), memcpy(D, b.p1, sizeof(D)),
                                memcpy(S, b.mount, sizeof(S)), sphere = std::max(0.0f, b.radius);
                        }
                have = best >= 0;
            }
            if (!have)
                return -1;
            const float tail = Dist(I, D) + Dist(D, S);
            // a ring: state 6 from `d` metres off the intercept, then the landing
            const auto ringEnd = [&](float d) {
                return std::max(0.0f, d - kStateSixRange) / kBayCap + kArriveSlow + kRingLand;
            };
            // a station's bay: `path` metres to the mount at the cap, ending on the docking sphere (kBayEnd)
            const auto bayEnd = [&](float path, bool last) {
                return std::max(0.0f, path - sphere) / kBayCap + (last ? kBayEndLast : kBayEnd);
            };
            if (dp.state <= 4)
            {
                // the goto (if any) to E, then the move to kDockMoveRange short of the intercept. Leaving the goto
                // (state 1) the game drops cruise (audit 153_ RETHINK), though the engine can still read engaged at the
                // first read after it: the speed falls from 300 to ~40 m/s in ~0.4 s and climbs back on the engine's
                // law (Fort Bush / Baltimore from 5 km, run impl1: the drag law's coast from 300 m/s read 1.8-2.6 s
                // short at the goto's end, and the countdown, never rising, kept it) - the exit dip, as at a gate
                if (dp.state >= 2)
                    m.cruiseEngaged = false;
                cruiseAtStart(g);
                const float move = std::max(0.0f, Dist(E, I) - kDockMoveRange);
                memcpy(to, g > 0 ? E : I, sizeof(to));
                turn = TurnToward(m, in, me, to, rest, closing);
                if (g <= 0)
                    rest = std::max(0.0f, rest - kDockMoveRange);
                const float runLen = rest + (g > 0 ? move : 0);
                run = flight::TimeToReach(m, closing, runLen, false, std::max(1.0f, g > 0 ? move : runLen), true);
                const float near = std::min(kDockMoveRange, Dist(me, I));
                seq = ring ? ringEnd(near) : near / kBayCap + bayEnd(tail, false);
            }
            else if (dp.state == 6 && ring)
                seq = ringEnd(Dist(me, I));
            else if (dp.state == 9 && ring)
                seq = std::max(0.05f, kRingLand - static_cast<float>(now - memo.stateAt));
            else if (dp.state == 6) // the arrive at the intercept: its time as from the move's end
                seq = std::max(0.0f, kDockMoveRange / kBayCap - static_cast<float>(now - memo.stateAt)) + bayEnd(tail, false);
            else if (dp.state == 7)
                seq = bayEnd(Dist(me, D) + Dist(D, S), false);
            else if (dp.state == 9)
                seq = bayEnd(Dist(me, S), true);
        }
        const float total = turn + run + seq;
        parts = Parts{kind, turn, run, seq, rest, faceAngle, cruiseFrom, closing, Dist(me, to), total, dp.state,
                             index, m.cruiseEngaged ? 1 : 0};
        return total;
    }
    // a goto (or a dock the game's state does not read): straight to the object, the goto's range short of it
    if (!in.posOk)
        return -1;
    memcpy(to, in.pos, sizeof(to));
    const float short_ = dock ? 0 : GotoRange(in) + kGotoOvershoot;
    float rest = 0, closing = 0;
    const float turn = TurnToward(m, in, me, to, rest, closing);
    const float run = flight::TimeToReach(m, closing, std::max(0.0f, rest - short_), true, 0);
    parts = Parts{dock ? 'd' : 'o', turn, run, 0, rest, short_, 0, closing, Dist(me, to), turn + run, 0, -1,
                  m.cruiseEngaged ? 1 : 0};
    return turn + run;
}

// ---- the recorded row: one cell per field, in this order (a new field goes at the end: old files read on)
namespace
{
// Visits every field of `in` but the bays (their own cell, last); `v` takes float&, double&, int&, u32&, bool&.
template <class V> void Fields(In& in, V& v)
{
    v(in.now), v(in.target), v(in.dock), v(in.meOk);
    for (float& f : in.me)
        v(f);
    flight::Model& m = in.m;
    v(in.modelOk), v(m.ok), v(m.mass);
    for (flight::Thrust* t : {&m.engine, &m.reverse, &m.burner, &m.cruise})
        v(t->force), v(t->drag), v(t->mass);
    v(m.cruiseChargeTime), v(m.cruiseChargeElapsed), v(m.cruiseEngaged), v(m.hasBurner), v(m.cruiseSpeed), v(m.cruiseAccel),
        v(m.turnRate);
    for (float& f : in.vel)
        v(f);
    for (float& f : in.back)
        v(f);
    Dock& d = in.dp;
    v(in.read), v(d.state), v(d.flags), v(d.lane), v(d.bay), v(d.points), v(d.spline), v(d.radius), v(d.cap);
    for (float* a : {d.dest, d.facing, d.intercept, d.saved})
        v(a[0]), v(a[1]), v(a[2]);
    for (auto& p : d.sp)
        v(p[0]), v(p[1]), v(p[2]);
    v(in.poseOk);
    for (float& f : in.c)
        v(f);
    for (float& f : in.rot)
        v(f);
    v(in.posOk);
    for (float& f : in.pos)
        v(f);
    v(in.targetRadius), v(in.shipRadius), v(in.extOk);
    for (float& f : in.mn)
        v(f);
    for (float& f : in.mx)
        v(f);
    v(in.typeOk), v(in.type), v(in.portOk), v(in.port), v(in.portIndex);
}
struct Writer
{
    std::vector<std::string> cells;
    char b[48] = {};
    void operator()(float& f) { sprintf_s(b, "%.9g", f), cells.push_back(b); }
    void operator()(double& f) { sprintf_s(b, "%.6f", f), cells.push_back(b); }
    void operator()(int& i) { sprintf_s(b, "%d", i), cells.push_back(b); }
    void operator()(u32& i) { sprintf_s(b, "%u", i), cells.push_back(b); }
    void operator()(bool& x) { cells.push_back(x ? "1" : "0"); }
};
std::vector<std::string> Cells(const In& in)
{
    Writer w;
    Fields(const_cast<In&>(in), w); // (the writer only reads)
    std::string bays;
    char b[64];
    for (const Bay& y : in.bays)
    {
        sprintf_s(b, "%d,%d", y.index, y.type), bays += (bays.empty() ? "" : ";") + std::string(b);
        for (const float* a : {y.mount, y.p1, y.p2})
            for (int k = 0; k < 3; ++k)
                sprintf_s(b, ",%.9g", a[k]), bays += b;
        sprintf_s(b, ",%.9g", y.radius), bays += b; // (the 12th number, 28 Nov 2026: rows before it have 11)
    }
    w.cells.push_back(bays.empty() ? "-" : bays);
    return w.cells;
}
struct Reader
{
    const std::vector<std::string>& cells;
    size_t i = 0;
    const std::string* Next()
    {
        const std::string* s = i < cells.size() && !cells[i].empty() ? &cells[i] : nullptr;
        ++i;
        return s;
    }
    void operator()(float& f)
    {
        if (const std::string* s = Next())
            f = strtof(s->c_str(), nullptr);
    }
    void operator()(double& f)
    {
        if (const std::string* s = Next())
            f = strtod(s->c_str(), nullptr);
    }
    void operator()(int& x)
    {
        if (const std::string* s = Next())
            x = atoi(s->c_str());
    }
    void operator()(u32& x)
    {
        if (const std::string* s = Next())
            x = static_cast<u32>(strtoul(s->c_str(), nullptr, 10));
    }
    void operator()(bool& x)
    {
        if (const std::string* s = Next())
            x = *s == "1";
    }
};
std::vector<std::string> Split(const std::string& s, char sep)
{
    std::vector<std::string> out(1);
    for (char ch : s)
        if (ch == sep)
            out.emplace_back();
        else if (ch != '\r' && ch != '\n')
            out.back() += ch;
    return out;
}
} // namespace

std::string Row(const In& in, const In* prev, float raw)
{
    const std::vector<std::string> now = Cells(in);
    std::vector<std::string> was;
    if (prev)
        was = Cells(*prev);
    std::string out = "F";
    for (size_t i = 0; i < now.size(); ++i)
        out += '\t' + (i < was.size() && was[i] == now[i] ? std::string() : now[i]);
    char b[32];
    sprintf_s(b, "\t%.9g\n", raw);
    return out + b;
}

// The jump (New York -> Colorado, two runs): the system changes 1.4-1.7 s before the effect times end and the jump-in
// (is_jumping, ~1 s) ends 3.8-3.9 s after it - 14.65-14.9 s from the sequence's start against 12.5 s of effect times. The
// countdown runs to the system change, then re-anchors there; 0:00 never shows before the jump-in has ended.
static constexpr float kJumpChangeEarly = 1.55f;
static constexpr float kJumpInAfterChange = 3.85f;
static constexpr float kJumpHold = 0.5f; // shown as 0:01 (the clock rounds up)
// A jump hole's sequence starts at the grant, ~900 m out (EnterState 9 for 0x800; docs\game\combat.md "Every dock kind"):
// the ship flies on at the engine's top speed until ~kHoleIn m from the hole's centre, where the dock state ends and the
// tunnel begins, and the system changes kHoleTunnel after that. Measured 28 Nov 2026 on runs rethink1, impl1, fix1, rec1,
// rec2, n96, n96fix (scratch\docksites_*.csv): the time to the hole = (d - 150) / 79.5 within 0.2 s over 870-950 m (fitted
// on all 14 hole legs, the held-out hole_1800 among them: not refitted on the 7 hole_5000 alone), the change 7.21-7.47 s
// after on the 7 hole_5000 legs (median 7.25; hole_1800's 7.24-8.24); the jump-in's end 3.8-4.05 s
// after the change, as at a gate. The gates' rule read the holes' jump 6 s short (14.8 shown, 20.3-21.8 real). Not found
// in the game's data (jump_effect_hole's jump_out_tunnel_time is 7, the gates' Li01 effects too).
static constexpr float kHoleIn = 150, kHoleTunnel = 7.25f;
float JumpLeft(float total, float since, float arrivedAgo, float holeFlight)
{
    const float change = holeFlight >= 0 ? holeFlight + kHoleTunnel : total - kJumpChangeEarly;
    const float left = arrivedAgo >= 0 ? kJumpInAfterChange - arrivedAgo : std::max(change - since, 0.0f) + kJumpInAfterChange;
    return std::max(kJumpHold, left);
}
float HoleFlight(const In& last)
{
    const float top = last.modelOk ? last.m.engine.top() : 0;
    if (!last.read || !(last.dp.flags & 0x800) || !last.meOk || !last.posOk || !(top > 1) || !std::isfinite(top))
        return -1;
    return std::max(0.0f, Dist(last.me, last.pos) - kHoleIn) / top;
}

void HoldQueued(Memo& memo, double now)
{
    if (memo.stateWas > 1) // (past the goto: Eta counts the hole's start from gotoEndAt; before, from now)
        memo.gotoEndAt = now;
}

std::string MemoLine(const Memo& m)
{
    char b[160];
    sprintf_s(b, "M\t%u\t%.6f\t%.6f\t%d\t%.6f\t%.6f\n", m.firstOf, m.firstAt, m.lastAt, m.stateWas, m.stateAt, m.gotoEndAt);
    return b;
}

bool ParseMemo(const std::string& line, Memo& m)
{
    const std::vector<std::string> c = Split(line, '\t');
    if (c.size() < 7 || c[0] != "M")
        return false;
    m.firstOf = static_cast<u32>(strtoul(c[1].c_str(), nullptr, 10)), m.firstAt = strtod(c[2].c_str(), nullptr);
    m.lastAt = strtod(c[3].c_str(), nullptr), m.stateWas = atoi(c[4].c_str()), m.stateAt = strtod(c[5].c_str(), nullptr);
    m.gotoEndAt = strtod(c[6].c_str(), nullptr);
    return true;
}

bool ParseRow(const std::string& line, In& in, float& raw)
{
    std::vector<std::string> c = Split(line, '\t');
    if (c.size() < 3 || c[0] != "F")
        return false;
    raw = strtof(c.back().c_str(), nullptr);
    c.pop_back();
    c.erase(c.begin());
    Reader r{c};
    Fields(in, r);
    if (r.i < c.size() && !c[r.i].empty()) // the bays ("-" none)
    {
        in.bays.clear();
        if (c[r.i] != "-")
            for (const std::string& one : Split(c[r.i], ';'))
            {
                const std::vector<std::string> v = Split(one, ',');
                if (v.size() < 11)
                    continue;
                Bay y;
                y.index = atoi(v[0].c_str()), y.type = atoi(v[1].c_str());
                float* dst[3] = {y.mount, y.p1, y.p2};
                for (int a = 0; a < 3; ++a)
                    for (int k = 0; k < 3; ++k)
                        dst[a][k] = strtof(v[2 + a * 3 + k].c_str(), nullptr);
                if (v.size() >= 12)
                    y.radius = strtof(v[11].c_str(), nullptr);
                in.bays.push_back(y);
            }
    }
    return true;
}
} // namespace arrival
