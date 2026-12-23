// core\game\dockcam.h (pure): a ship of boxes in a room - the aim puts the point where it is asked to stand with the camera level,
// the shot sees its item, every frame of every flight between every two hardpoints keeps out of the ship, a newer pick keeps place
// and speed, the hand's turn and zoom are limited and come back.
#include "test.h"

#include "game/dockcam.h"

using namespace dockcam;

namespace
{
const float kNoTurn[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
void Box(Ship& s, V3 at, V3 half, int owner)
{
    float v[24];
    for (int i = 0; i < 8; ++i)
        v[i * 3] = i & 1 ? half.x : -half.x, v[i * 3 + 1] = i & 2 ? half.y : -half.y, v[i * 3 + 2] = i & 4 ? half.z : -half.z;
    static const uint32_t t[36] = {0, 1, 3, 0, 3, 2, 4, 6, 7, 4, 7, 5, 0, 4, 5, 0, 5, 1, 2, 3, 7, 2, 7, 6, 0, 2, 6, 0, 6, 4, 1, 5, 7, 1, 7, 3};
    const float p[3] = {at.x, at.y, at.z};
    s.Add(v, 3, 8, t, 36, kNoTurn, p, owner);
}
std::vector<V3> Item(const Ship& s, int owner)
{
    std::vector<V3> o;
    for (size_t t = 0; t < s.ownerOf.size(); ++t)
        for (size_t k = 0; s.ownerOf[t] == owner && k < 3; ++k)
            o.push_back(s.points[s.tris[t * 3 + k]]);
    return o;
}
} // namespace

void Test_dockcam()
{
    const Lens wide = {1920, 1080, 1.1188f, 0.6293f}, old = {800, 600, 0.8391f, 0.6293f};
    const Window win = {643, 550, 1277, 986}, little = {266, 348, 534, 542};
    // the aim
    for (const V3 eye : {V3{-13, 14, -10.5f}, V3{6, 2, 12}, V3{0.5f, 9, -14}, V3{-9, 1.3f, 0}})
    {
        float m[9], x = 0, y = 0;
        const V3 at = {1, 3, -2};
        Aim(eye, at, wide, 960, 768, m);
        CHECK(Project(eye, m, wide, at, x, y));
        CHECK_NEAR(x, 960, 0.1);
        CHECK_NEAR(y, 768, 0.1);
        CHECK_NEAR(m[3], 0, 1e-5); // level: its right has no height
        CHECK(m[4] > 0);
        CHECK_NEAR(m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] * m[6]), 1, 1e-4);
    }
    // the ship: a hull, wings, a thing at each of six places
    Ship s;
    Box(s, {0, 4, 0}, {1.5f, 1.2f, 7}, -1), Box(s, {0, 4, 1}, {7, 0.2f, 2}, -1);
    s.Measure(kNoTurn);
    const struct
    {
        V3 at, up;
        bool rear;
    } hp[6] = {{{5, 4.2f, 0}, {0, 1, 0}, false}, {{-5, 4.2f, 0}, {0, 1, 0}, false},  {{4, 3.8f, 0}, {0, -1, 0}, false},
               {{0, 5.2f, 3}, {0, 1, 0}, false}, {{0, 2.8f, 5}, {0, -1, 0}, true}, {{0, 4, -7}, {0, 0, -1}, false}};
    for (int i = 0; i < 6; ++i)
        Box(s, hp[i].at + hp[i].up * (i == 5 ? 0.85f : 0.4f), {0.25f, 0.25f, 0.8f}, i); // (all of it out of the hull: what is sunk in it nobody sees)
    const V3 home = {-13, 14, -10.5f};
    const float top = s.mid.y + s.Support({0, 1, 0});
    const Room room = RoomOf({0, 0, 0}, home, top);
    CHECK_NEAR(room.ball, Len(home), 1e-3);
    CHECK(RoomOf({0, 0, 0}, {-20, 2, 0}, 11).ceiling >= 11 + kMargin); // (a low camera at the door, a high ship)
    for (const bool w : {true, false})
    {
        Shot shot[6];
        for (int i = 0; i < 6; ++i)
        {
            Point p;
            p.at = hp[i].at, p.up = hp[i].up, p.index = i, p.rear = hp[i].rear;
            shot[i] = ShotOf(s, room, Walls(), w ? wide : old, w ? win : little, p, Item(s, i), home);
            // (0.1 under kSeen: ShotOf trades a little of the item seen for an eye that is not turned, far or low, by the same score:
            // the check holds the trade to that tenth)
            CHECK(shot[i].ok && shot[i].seen >= kSeen - 0.1f);
            CHECK(!Outside(room, shot[i].eye));
            CHECK(Dot(shot[i].eye - s.mid, Unit(shot[i].eye - s.mid)) >= s.Support(Unit(shot[i].eye - s.mid)) + kMargin - 0.01f);
        }
        // every flight, the next pick falling in the middle of it
        float least = 1e9f;
        const Window& f = w ? win : little;
        for (int a = 0; a < 6; ++a)
            for (int b = 0; b < 6; ++b)
            {
                Mover m;
                m.Start(s.mid, home, s.mid, f.mid());
                m.Pick(s.mid, shot[a].eye, shot[a].at, f.mid());
                for (int k = 0; k < 120; ++k)
                {
                    if (k == 11)
                        m.Pick(s.mid, shot[b].eye, shot[b].at, f.mid());
                    m.Step(1 / 60.0f);
                    const V3 d = Keep(s, room, m.Eye(s.mid)) - s.mid;
                    least = std::min(least, Len(d) - s.Support(Unit(d)));
                }
                CHECK(m.Rests());
                CHECK_NEAR(Len(m.Eye(s.mid) - shot[b].eye), 0, 0.01);
            }
        CHECK(least >= kMargin - 0.01f);
    }
    // from a camera far outside the room's ball: no jump on the way in
    {
        Mover m;
        const V3 far = {-70, -3, 35};
        const Room r = RoomOf({0, 0, 0}, far, top);
        m.Start(s.mid, far, s.mid, win.mid()), m.Pick(s.mid, {8, 9, -4}, s.mid, win.mid());
        V3 was = far, rawWas = far;
        float most = 0;
        for (int k = 0; k < 60; ++k)
        {
            m.Step(1 / 60.0f);
            const V3 raw = m.Eye(s.mid), e = Keep(s, Reach(r, raw), raw);
            most = std::max(most, Len(e - was) - Len(raw - rawWas)), was = e, rawWas = raw;
        }
        CHECK(most < 0.5f); // (no frame goes farther than the flight itself; cut to the ball the first went 48 m)
        CHECK_NEAR(Len(was - V3{8, 9, -4}), 0, 0.02);
    }
    // a newer pick keeps place and speed: no step in either
    Mover m;
    m.Start(s.mid, home, s.mid, win.mid()), m.Pick(s.mid, {12, 6, 4}, s.mid, win.mid());
    for (int k = 0; k < 6; ++k)
        m.Step(1 / 60.0f);
    const float x = m.x[0], v = m.v[0];
    m.Pick(s.mid, {-6, 5, 12}, s.mid, win.mid());
    CHECK(m.x[0] == x && m.v[0] == v && std::fabs(m.g[0] - m.x[0]) <= kPi + 1e-4f);
    // a ship the room does not hold: nothing, not a camera in its wall
    Ship big;
    Box(big, {0, 14, 0}, {12, 13, 60}, -1), big.Measure(kNoTurn);
    Point p;
    p.at = {0, 27, 0}, p.up = {0, 1, 0}, p.index = 0;
    CHECK(!ShotOf(big, room, Walls(), wide, win, p, {}, home).ok);
    CHECK(!ShotOf(Ship(), room, Walls(), wide, win, p, {}, home).ok && !ShotOf(s, room, Walls(), wide, Window(), p, {}, home).ok);
    // a room with a floor and pillars: what is measured of it, and a whole round of hardpoints past the pillars
    {
        Ship pillars; // (Box's triangles, taken over)
        for (const V3 c : {V3{9, 8, 6}, V3{-9, 8, 6}, V3{10, 8, -5}, V3{-11, 8, -8}})
            Box(pillars, c, {0.6f, 8, 0.6f}, 0);
        Box(pillars, {0, -0.5f, 0}, {40, 0.5f, 40}, 0);
        Walls walls;
        CHECK(!walls.ok() && walls.Near({0, 4, 0}, 5) == 5 && walls.Ray({0, 4, 0}, {9, 4, 6}, true) == 1);
        for (size_t t = 0; t + 2 < pillars.tris.size(); t += 3)
            walls.Add(pillars.points[pillars.tris[t]], pillars.points[pillars.tris[t + 1]], pillars.points[pillars.tris[t + 2]]);
        walls.Build({0, 0, 0}, 60);
        CHECK(walls.ok() && walls.size() == 60);
        CHECK_NEAR(walls.Near({9, 6, 9}, 5), 2.4, 1e-3);
        CHECK_NEAR(walls.Near({0, 1.5f, 0}, 5), 5, 1e-3); // (the floor is no wall)
        CHECK_NEAR(walls.Ray({9, 6, 12}, {9, 6, 2}, true), 0.54, 1e-3);
        CHECK_NEAR(walls.Ray({9, 6, 12}, {9, 4, 12}, true), 1, 1e-3);
        CHECK_NEAR(walls.Ray({0, 4, 12}, {0, -4, 12}, true), 0.5, 1e-3);
        CHECK_NEAR(walls.Ray({0, 4, 12}, {0, -4, 12}, false), 1, 1e-3);
        std::vector<uint32_t> before;
        walls.Before({9, 6, 12}, {9, 6, 0}, 0.5f, before);
        CHECK(!before.empty());
        for (int k = 0; k < 400; ++k) // against every triangle, one by one
        {
            const auto r = [&](int i, float w) { return (static_cast<float>((k * (7919 + i * 104729) + i * 31) % 1000) / 500 - 1) * w; };
            const V3 a = {r(0, 18), 8 + r(1, 7.5f), r(2, 18)}, b = {r(3, 18), 8 + r(4, 7.5f), r(5, 18)};
            float ray = 1, near1 = 4;
            for (size_t t = 0; t < walls.size(); ++t)
            {
                const V3 &q = walls.at[t * 3], e1 = walls.at[t * 3 + 1] - q, e2 = walls.at[t * 3 + 2] - q, d = b - a, pv = Cross(d, e2), tv = a - q, qv = Cross(tv, e1);
                if (const float det = Dot(e1, pv); std::fabs(det) > 1e-9f)
                    if (const float u = Dot(tv, pv) / det, v1 = Dot(d, qv) / det, f = Dot(e2, qv) / det; u >= 0 && v1 >= 0 && u + v1 <= 1 && f > 1e-4f)
                        ray = std::min(ray, f);
                if (!walls.Under(static_cast<uint32_t>(t), a))
                    near1 = std::min(near1, Len(a - NearestOn(a, q, walls.at[t * 3 + 1], walls.at[t * 3 + 2])));
            }
            CHECK_NEAR(walls.Ray(a, b, true), ray, 1e-3);
            CHECK_NEAR(walls.Near(a, 4), near1, 1e-3);
        }
        Mover f;
        f.Start(s.mid, home, s.mid, win.mid());
        int ways[3] = {0, 0, 0};
        for (int round = 0; round < 2; ++round)
            for (int i = 0; i < 6; ++i)
            {
                Point q;
                q.at = hp[i].at, q.up = hp[i].up, q.index = i, q.rear = hp[i].rear;
                const Shot g = ShotOf(s, room, walls, wide, win, q, Item(s, i), f.Eye(s.mid));
                CHECK(g.ok && g.veil <= kVeil && walls.Near(g.eye, kWall) >= kWall);
                f.Pick(s.mid, g.eye, g.at, win.mid());
                if (WayOpen(walls, wide, s, room, f, f.g)) // the spring, straight
                {
                    ++ways[0];
                    for (int k = 0; k < 90; ++k)
                    {
                        f.Step(1 / 60.0f);
                        const V3 raw = f.Eye(s.mid), eye = Keep(s, Reach(room, raw), raw);
                        CHECK(walls.Near(eye, kPass) > kPass - 0.25f); // (between two steps of the flight on paper)
                    }
                    CHECK(f.Rests());
                    continue;
                }
                // else a planned way round the ship: from the eye to the goal, every picture whole, no step through a wall
                const V3 a = Keep(s, Reach(room, f.Eye(s.mid)), f.Eye(s.mid)), b = Keep(s, room, Mover::Out(s.mid, f.g));
                const Path p = PlanWay(walls, s, a, b, kMargin, [&](float u, V3 eye, float m[9], Lens& l) { l = wide, Aim(eye, f.At(), wide, win.mid().x, win.mid().y, m); });
                ++ways[p.bad ? 2 : 1];
                CHECK(p.bad == 0 && Len(p.pts.front() - a) < 1e-4f && Len(p.pts.back() - b) < 1e-4f);
                for (size_t k = 1; k < p.pts.size(); ++k)
                    CHECK(Len(p.pts[k] - p.pts[k - 1]) < 1.5f); // (no jump: a flight)
                f.Cut();
            }
        CHECK(ways[0] > 0 && ways[2] == 0 && ways[0] + ways[1] + ways[2] == 12);
        // a wall all along the side the gun is on: seen from over the ship, not through or along the wall
        {
            Ship side;
            Box(side, {hp[0].at.x > 0 ? 9.0f : -9.0f, 8, 0}, {0.5f, 12, 30}, 0);
            Walls wall;
            for (size_t t = 0; t + 2 < side.tris.size(); t += 3)
                wall.Add(side.points[side.tris[t]], side.points[side.tris[t + 1]], side.points[side.tris[t + 2]]);
            wall.Build({0, 0, 0}, 60);
            Point q;
            q.at = hp[0].at, q.up = hp[0].up, q.index = 0, q.rear = hp[0].rear;
            const Shot g = ShotOf(s, room, wall, wide, win, q, Item(s, 0), home);
            CHECK(g.ok && g.veil < 1 && wall.Ray(g.eye, g.at, true) > 0.95f && wall.Near(g.eye, kWall) >= kWall);
        }
        // straight through the ship: round it, every picture whole, both ends exact (OW 2166: a flight, never a fade or a still)
        {
            const V3 a = {0, s.mid.y, -(s.Support({0, 0, -1}) + 12)}, b = {0, s.mid.y, s.Support({0, 0, 1}) + 12};
            const auto look = [&](float, V3 eye, float m[9], Lens& l) { l = wide, l.nearZ = kNearMost, Aim(eye, s.mid, wide, wide.W / 2, wide.H / 2, m); }; // (a lens with no near plane cuts nothing)
            Path straight = Straight(a, b);
            Judge(straight, Walls(), s, kMargin, look);
            CHECK(straight.bad > 0);
            const Path p = PlanWay(Walls(), s, a, b, kMargin, look);
            CHECK(p.bad == 0 && Len(p.pts.front() - a) < 1e-4f && Len(p.pts.back() - b) < 1e-4f && p.Length() > Len(b - a));
            CHECK(Len(p.Eye(0) - a) < 1e-4f && Len(p.Eye(1) - b) < 1e-4f && Len(p.Eye(0.5f) - s.mid) > s.radius);
        }
        // the game's quaternions (w x y z) and a camera's rows, both ways
        {
            float m[9], back[9];
            Aim({3, 4, 5}, {-2, 1, 7}, wide, 900, 400, m);
            RowsOf(QuatOf(m), back);
            for (int i = 0; i < 9; ++i)
                CHECK_NEAR(back[i], m[i], 1e-4);
            CHECK_NEAR(Ease(0.5f), 0.5f, 1e-6);
        }
    }
    // the near plane, on an explicit 1 m lens (the game's usual; ours is capped at kNearMost, 0.3 m, since bcf2049f8): a floor under a
    // low eye, a wall beside it, the ship before it. The box's rays run 1.5 m (kNearPad): its lowest row drops 1.5 x 0.6293 = 0.94 m,
    // under the floor from 0.3 m up; its left column reaches 1.5 x 1.1188 = 1.68 m aside, past the wall 0.9 m away
    {
        const Lens lens = {1920, 1080, 1.1188f, 0.6293f, 1.0f};
        Ship site; // (Box's triangles, taken over)
        Box(site, {50, -0.5f, 0}, {40, 0.5f, 40}, 0); // a floor, its top at 0
        Box(site, {48.6f, 5, -1}, {0.5f, 5, 2}, 0);    // a wall at x 49.1 beside the eye, from z -3 to 1
        Walls walls;
        for (size_t t = 0; t + 2 < site.tris.size(); t += 3)
            walls.Add(site.points[site.tris[t]], site.points[site.tris[t + 1]], site.points[site.tris[t + 2]]);
        walls.Build({50, 0, 0}, 60);
        float rot[9];
        const V3 low = {55, 0.3f, 10}, lowAt = {55, 0.3f, -10};
        Aim(low, lowAt, lens, 960, 540, rot);
        CHECK_NEAR(WallCut(walls, low, rot, lens, kNearPad), 1 / 3.0, 1e-4); // (the box's lowest row of five reaches under the floor)
        CHECK(WallCut(walls, low + V3{0, 1.7f, 0}, rot, lens, kNearPad) == 0);
        Lens ours = lens; // (at our cap the same eye is whole: the lowest row drops 1.5 x 0.3 x 0.6293 = 0.28 m, to 0.02 m over the floor)
        ours.nearZ = kNearMost;
        CHECK(WallCut(walls, low, rot, ours, kNearPad) == 0);
        Lens unknown = lens;
        unknown.nearZ = 0;
        CHECK(WallCut(walls, low, rot, unknown, kNearPad) == 0); // (no near plane known: nothing is kept clear)
        // the one question asked of them all: at the depth every rule uses, a ship not read cutting nothing
        CHECK(!Whole(walls, nullptr, low, rot, lens) && Whole(walls, nullptr, low, rot, ours));
        const Ship none;
        CHECK(Whole(walls, &none, low, rot, ours));
        // beside the wall: cut on the left; pulled toward the aimed point, along the line of sight, past the wall's end
        const V3 side = {50, 3, 0}, sideAt = {50, 3, -20};
        Aim(side, sideAt, lens, 960, 540, rot);
        CHECK(WallCut(walls, side, rot, lens, kNearPad) > 0);
        V3 eye = side;
        CHECK(Uncut(walls, Ship(), lens, eye, sideAt, 960, 540));
        CHECK_NEAR(eye.x, 50, 1e-4);
        CHECK_NEAR(eye.y, 3, 1e-4);
        CHECK(eye.z <= -3 + 1e-3f && eye.z >= -4 - 1e-3f); // (the nearest of the steps that is whole: 15 % of the way)
        CHECK(walls.Ray(side, eye, true) == 1);              // (not through a wall)
        Aim(eye, sideAt, lens, 960, 540, rot);
        CHECK(WallCut(walls, eye, rot, lens, kNearPad) == 0);
        // none whole within the steps: false, the eye as it was
        eye = low;
        CHECK(!Uncut(walls, Ship(), lens, eye, lowAt, 960, 540));
        CHECK(eye.x == low.x && eye.y == low.y && eye.z == low.z);
        // the ship's triangles, one by one (the trace's shipcut): its hull 0.6 m before the eye is cut, 3 m before it is not
        const auto ship = [&](V3 e) {
            Aim(e, e + V3{0, 0, -20}, lens, 960, 540, rot);
            return NearCut(e, rot, lens, 1, [&](V3 a, V3 b) {
                for (size_t t = 0; t + 2 < s.tris.size(); t += 3)
                    if (Crosses(a, b, s.points[s.tris[t]], s.points[s.tris[t + 1]], s.points[s.tris[t + 2]]))
                        return true;
                return false;
            });
        };
        CHECK(ship({0.1f, 4.1f, 7.6f}) == 1); // (the hull's back face at z 7: every ray of the box meets it; off its diagonal)
        CHECK(ship({0.1f, 4.1f, 10}) == 0);
    }
    // Crosses: through, short of, along, and a triangle with no area
    CHECK(Crosses({0, 0, -1}, {0, 0, 1}, {-1, -1, 0}, {1, -1, 0}, {0, 1, 0}));
    CHECK(!Crosses({0, 0, -1}, {0, 0, -0.1f}, {-1, -1, 0}, {1, -1, 0}, {0, 1, 0}));
    CHECK(!Crosses({-2, 0, 0}, {2, 0, 0}, {-1, -1, 0}, {1, -1, 0}, {0, 1, 0}));
    CHECK(!Crosses({0, 0, -1}, {0, 0, 1}, {-1, 0, 0}, {0, 0, 0}, {1, 0, 0}));
    // by hand
    Hand h;
    HandIn in;
    in.stickX = 1, in.stickY = -1, in.notches = 40;
    for (int k = 0; k < 120; ++k)
        h.Step(in, 1 / 60.0f, false), in.notches = 0;
    CHECK_NEAR(std::fabs(h.turn), kTurnMost, 1e-3);
    CHECK_NEAR(std::fabs(h.tilt), kTiltMost, 1e-3);
    CHECK_NEAR(std::exp(h.zoom), kNearest, 1e-3);
    const V3 at = {0, 4, 0}, e = {8, 6, 0}, t = h.Of(e, at);
    CHECK_NEAR(Len(t - at), Len(e - at) * kNearest, 1e-2);
    in = HandIn();
    for (int k = 0; k < 90; ++k)
        h.Step(in, 1 / 60.0f, false);
    CHECK_NEAR(h.turn, 0, 1e-3);
    CHECK_NEAR(h.tilt, 0, 1e-3);
    CHECK_NEAR(std::exp(h.zoom), kNearest, 1e-3); // (the zoom stays until the next hardpoint)
    in.held = true, in.dragX = 130;
    h.Step(in, 1, false);
    CHECK_NEAR(std::fabs(h.wantTurn), kTurnMost / 2, 1e-3);
    // the triggers: a press is whose it was when it began, until it is let go
    Triggers w;
    float lt = 0, rt = 1;
    CHECK(w.Step(false, lt, rt) == 0 && rt == 1); // at rest: the page's
    CHECK(w.Step(true, lt, rt) == 0 && rt == 1);  // ... and still, the stick pushed meanwhile
    rt = 0;
    CHECK(w.Step(true, lt, rt) == 0);
    rt = 1;
    CHECK(w.Step(true, lt, rt) == 1 && rt == 0); // pressed anew while the view turns: the camera's
    rt = 1, lt = 0.5f;
    CHECK(w.Step(true, lt, rt) == 0.5f && lt == 0 && rt == 0);
    rt = 1, lt = 0;
    CHECK(w.Step(false, lt, rt) == 0 && rt == 0); // the stick let go, RT still down: nobody's
    rt = 0, lt = 0;
    w.Step(false, lt, rt), rt = 1;
    CHECK(w.Step(false, lt, rt) == 0 && rt == 1); // let go and pressed again: the page's
}
