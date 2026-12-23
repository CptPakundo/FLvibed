// The equipment dealer's hardpoint camera (OW 1747 and 17 Dec 2026 17:54): where the room's camera stands for the hardpoint in
// hand, and how it gets there - round the ship, never through it. What is measured here: the flown ship's own points and the
// hardpoint's place, the freed window, the room's own camera. The game's side: core\game\roomship.h; who feeds it and draws the
// wire and the considered item: modules\hud\src\h2_dockcam.h.
//   Ship    the ship's triangles with everything on it, in the room (metres); Support: how far it reaches along a direction
//   Room    the free space: the ball round the ship's mark through the place the game itself shows the ship from, a floor, a ceiling
//   ShotOf  the rest pose for a hardpoint: the item fills kShare of the window's short half side and nothing of the ship hides it
//   Mover   the flight: one critically damped spring in ball coordinates round the ship's middle; a newer pick replaces the goal
//           and keeps place and speed. Keep is the last word of every frame: floor, ceiling, ball, then the ship (the hull wins)
//   PlanWay where the spring's straight way is not open, and for every move of the game's own: a way round the ship judged picture by
//           picture (nothing cut open, no step through a wall), flown whole: never a still, a fade or a cut
//   Hand    the player's own turn and zoom on top of it: limited, gone again on release
// Pure: no game, no device, no clock.
#pragma once
#include "dockroom.h" // (V3, the room's walls)

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

namespace dockcam
{
constexpr float kPi = 3.14159265f;

constexpr float kWall = 3.0f;     // m the eye keeps from the room's walls and pillars where it rests
constexpr float kPass = 2.5f;     // ... and on its way
constexpr float kVeil = 0.12f;    // the share of the picture a wall before the item may fill in a flight
constexpr float kMargin = 3.5f;   // m the eye keeps from the ship's support plane (the room camera's near plane is 2 m: at a wide picture's corner 3.3 m)
constexpr float kFloor = 1.2f;    // ... above the ship's mark
constexpr float kLow = 1.4f;      // ... and over that floor a rest pose is better by so much
constexpr float kOver = 3.0f;    // the ceiling: so far over the room's own camera
constexpr float kLeastBall = 12, kMostBall = 30; // m: what the room's own camera's distance from the mark is held to
constexpr float kShare = 0.60f;   // the item's ball in the window's short half side
constexpr float kOmega = 12;      // 1/s: half way after 0.14 s, 98 % after half a second
constexpr float kCap = 0.7f;      // s after the newest pick: there
constexpr float kSeen = 0.9f;     // the share of the item a direction is scored against: a direction seeing less loses the shortfall (ShotOf; a turned,
                                  // far or low eye loses up to 0.15, 0.05, 0.10 more), so the best one may see a little less
constexpr float kLeastSeen = 0.25f; // ... under it the best one shows nothing: no shot

// ---- the ship
struct Ship
{
    std::vector<V3> points;
    std::vector<uint32_t> tris;  // three points a triangle
    std::vector<int> ownerOf;    // a triangle's: the hardpoint its item hangs on, -1 the hull
    V3 mid;                      // the middle of the hull's box
    V3 right, back;              // its axes
    float radius = 0;            // the hull's round mid
    float halfX = 1, halfZ = 1;  // ... along its axes
    bool ok() const { return radius > 0 && !tris.empty(); }
    // `mesh`'s points placed by rows r and place p
    void Add(const float* xyz, size_t stride, size_t n, const uint32_t* t, size_t nt, const float r[9], const float p[3], int owner)
    {
        const uint32_t at = static_cast<uint32_t>(points.size());
        for (size_t i = 0; i < n; ++i)
        {
            const float* v = xyz + i * stride;
            points.push_back({r[0] * v[0] + r[1] * v[1] + r[2] * v[2] + p[0], r[3] * v[0] + r[4] * v[1] + r[5] * v[2] + p[1], r[6] * v[0] + r[7] * v[1] + r[8] * v[2] + p[2]});
        }
        for (size_t i = 0; i + 2 < nt; i += 3)
        {
            if (t[i] >= n || t[i + 1] >= n || t[i + 2] >= n)
                continue;
            tris.insert(tris.end(), {at + t[i], at + t[i + 1], at + t[i + 2]});
            ownerOf.push_back(owner);
        }
    }
    // the hull's points alone are in: its middle and size
    void Measure(const float r[9])
    {
        right = {r[0], r[3], r[6]}, back = {r[2], r[5], r[8]};
        if (points.empty())
            return;
        V3 lo = points[0], hi = lo;
        for (const V3& v : points)
            lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)}, hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
        mid = (lo + hi) * 0.5f;
        radius = 0, halfX = halfZ = 0.01f;
        for (const V3& v : points)
        {
            const V3 d = v - mid;
            radius = std::max(radius, Len(d)), halfX = std::max(halfX, std::fabs(Dot(d, right))), halfZ = std::max(halfZ, std::fabs(Dot(d, back)));
        }
    }
    float Support(V3 n) const
    {
        float most = 0;
        for (const V3& v : points)
            most = std::max(most, (v.x - mid.x) * n.x + (v.y - mid.y) * n.y + (v.z - mid.z) * n.z);
        return most;
    }
};

// ---- the room
struct Room
{
    V3 mark;
    float ball = 0, ceiling = 0, floor = 0; // (heights in the room)
};
// `eye`: where the game's own camera stood before the first move: at the room's door often, low; so the eye may also stand as high as
// it takes to look down on the ship's `top`
inline Room RoomOf(V3 mark, V3 eye, float top)
{
    Room r;
    r.mark = mark, r.ball = Clamp(Len(eye - mark), kLeastBall, kMostBall);
    r.floor = mark.y + kFloor, r.ceiling = mark.y + Clamp(std::max(eye.y + kOver, top + kMargin + 1) - mark.y, 8, kMostBall);
    return r;
}
// Every eye goes through this last. The ship's rule wins over the room's: the eye is never inside its support plane
inline V3 Clear(const Ship& s, V3 e) // out of the ship alone: pushed straight out to where its margin ends
{
    const V3 d = e - s.mid;
    const V3 n = Unit(d);
    const float need = s.Support(n) + kMargin;
    return Len(d) < need ? s.mid + n * need : e;
}
inline V3 Keep(const Ship& s, const Room& r, V3 e)
{
    const auto ball = [&] {
        const V3 d = e - r.mark;
        if (const float l = Len(d); l > r.ball)
            e = r.mark + d * (r.ball / l);
    };
    e.y = Clamp(e.y, r.floor, r.ceiling), ball();
    return Clear(s, e);
}
// the ship and the room leave no place there: the eye the ship's rule asked for is out of the room
// The room for an eye in flight: the game's camera may stand far outside it (New Berlin's 79 m from the ship), and a flight from
// there or back goes its own way (`raw`, the mover's), never cut to the ball in one frame. Every rest pose is inside, so is every way
// between two
inline Room Reach(Room r, V3 raw)
{
    r.ball = std::max(r.ball, Len(raw - r.mark)), r.floor = std::min(r.floor, raw.y), r.ceiling = std::max(r.ceiling, raw.y);
    return r;
}
inline bool Outside(const Room& r, V3 e) { return Len(e - r.mark) > r.ball + 1.5f || e.y > r.ceiling + 1.5f || e.y < r.floor - 0.7f; }

// ---- the camera
struct Lens
{
    float W = 0, H = 0, tanX = 0, tanY = 0; // the screen; the tangents of its half angles as the room's camera has them
    float nearZ = 0;                        // m ahead of the eye where its picture begins (0: not known, no near plane is kept clear)
};
struct Window
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0; // px
    bool ok() const { return x1 - x0 >= 8 && y1 - y0 >= 8; }
    V3 mid() const { return {(x0 + x1) / 2, (y0 + y1) / 2, 0}; }
};
// The level camera at `eye` that has `at` on the picture's point (wx, wy): nine floats by rows, the columns right, up, back
inline void Aim(V3 eye, V3 at, const Lens& l, float wx, float wy, float m[9])
{
    V3 d = {(wx - l.W / 2) / (l.W / 2) * l.tanX, -(wy - l.H / 2) / (l.H / 2) * l.tanY, -1};
    d = Unit(d);
    const V3 w = Unit(at - eye);
    const float R = std::sqrt(d.y * d.y + d.z * d.z);
    const float pitch = Clamp(std::asin(Clamp(w.y / R, -1, 1)) - std::atan2(d.y, -d.z), -1.5f, 1.5f);
    const float c = std::cos(pitch), s = std::sin(pitch);
    const float yaw = std::atan2(w.x, w.z) - std::atan2(d.x, d.y * s + d.z * c);
    const float cy = std::cos(yaw), sy = std::sin(yaw);
    const float o[9] = {cy, sy * s, sy * c, 0, c, -s, -sy, cy * s, cy * c};
    std::copy(o, o + 9, m);
}
// where a point stands on the picture; false: behind the eye
inline bool Project(V3 eye, const float m[9], const Lens& l, V3 p, float& x, float& y)
{
    const V3 d = p - eye;
    const float r = m[0] * d.x + m[3] * d.y + m[6] * d.z, u = m[1] * d.x + m[4] * d.y + m[7] * d.z, b = m[2] * d.x + m[5] * d.y + m[8] * d.z;
    if (b > -0.01f)
        return false;
    x = l.W / 2 * (1 + r / -b / l.tanX), y = l.H / 2 * (1 - u / -b / l.tanY);
    return true;
}

// The near plane: what stands between the eye and it is cut away from the picture (a wall's or the ship's inside shows, or what lies
// behind them). Its box, the pyramid from the eye to the near plane's rectangle, is tested by rays from the eye to that rectangle's
// corners, the middles of its edges and its middle, each `pad` times as far: the share of them a triangle stands on (floors too)
template <class Hit>
inline float NearCut(V3 eye, const float m[9], const Lens& l, float pad, Hit hit)
{
    constexpr int kX = 5, kY = 3;
    if (!(l.nearZ > 0))
        return 0;
    int cut = 0;
    for (int j = 0; j < kY; ++j)
        for (int i = 0; i < kX; ++i)
        {
            const float x = static_cast<float>(i) / (kX - 1) * 2 - 1, y = static_cast<float>(j) / (kY - 1) * 2 - 1;
            const V3 d = V3{m[0], m[3], m[6]} * (x * l.tanX) + V3{m[1], m[4], m[7]} * (y * l.tanY) - V3{m[2], m[5], m[8]};
            cut += hit(eye, eye + d * (l.nearZ * pad)) ? 1 : 0;
        }
    return static_cast<float>(cut) / (kX * kY);
}
inline float WallCut(const Walls& w, V3 eye, const float m[9], const Lens& l, float pad = 1)
{
    return w.ok() ? NearCut(eye, m, l, pad, [&](V3 a, V3 b) { return w.Ray(a, b, true) < 1; }) : 0;
}
// How deep the near plane's box is tested where a pose is chosen or kept (WallCut's `pad`): half again as deep as the picture's own
constexpr float kNearPad = 1.5f;
inline float ShipCut(const Ship& s, V3 eye, const float m[9], const Lens& l, float pad = 1); // (the ship's share of the box: below)
// THE question of every pose chosen, kept or planned: is its picture whole, no wall or floor cut open by it and (`s`, where it counts) no
// ship. One depth for all of them, the glide's too (it judged with the bare near plane until 19 Dec 2026, so it could keep an eye no
// other rule would have)
inline bool Whole(const Walls& w, const Ship* s, V3 eye, const float m[9], const Lens& l, float pad = kNearPad)
{
    return !(WallCut(w, eye, m, l, pad) > 0) && !(s && ShipCut(*s, eye, m, l, pad) > 0);
}
// The camera's own near plane while it is ours: the game's, but never deeper than this (a pad's track view begins 10 m out: a
// hardpoint 5 m off would be cut away whole; the pad's own wide view keeps 1 m). The game's is given back with the camera, and in
// every other way our hold ends (h2_dockcam.cpp GiveNear). 0.3 m: ku_battleship_deck's own first view has it with a 4000 m far plane;
// 1 m, taken after a CHANGE VIEW, left a hardpoint's place low by the floor cut open (ku02_02_base's thruster, 32 frames)
constexpr float kNearMost = 0.3f;
// The last word on a pose of ours, after Keep: its picture cuts no wall open (the near plane's box, kNearPad deep, floors too).
// Uncut: as it is; else the nearest place toward `at` along the line of sight, still out of the ship, whose picture is whole; none:
// false, and the caller keeps the picture it has
inline bool Uncut(const Walls& w, const Ship& s, const Lens& l, V3& eye, V3 at, float wx, float wy)
{
    float m[9];
    for (const float k : {0.0f, 0.03f, 0.06f, 0.1f, 0.15f, 0.2f, 0.27f, 0.35f, 0.45f})
    {
        const V3 e = Clear(s, eye + (at - eye) * k);
        Aim(e, at, l, wx, wy, m);
        if (Whole(w, nullptr, e, m, l))
            return eye = e, true;
    }
    return false;
}
// a triangle on the segment a..b (its ends left out). A triangle with no area, or a segment along its plane, meets nothing: their
// quotients below are noise (a ship's model has such slivers)
inline bool Crosses(V3 a, V3 b, V3 p, V3 q, V3 r)
{
    const V3 d = b - a, e1 = q - p, e2 = r - p, pv = Cross(d, e2);
    const float area = Len(Cross(e1, e2)), det = Dot(e1, pv);
    if (!(area > 1e-6f) || !(std::fabs(det) > 1e-5f * area * Len(d)))
        return false;
    const V3 tv = a - p, qv = Cross(tv, e1);
    const float u = Dot(tv, pv) / det, v = Dot(d, qv) / det, k = Dot(e2, qv) / det;
    return u >= 0 && v >= 0 && u + v <= 1 && k > 1e-4f && k < 1;
}

// The share of the picture that shows a wall standing nearer than most of the way to `at` (a floor under the eye is none); `most`:
// more than this is as good as all of it
inline float Veil(const Walls& w, V3 eye, const float m[9], const Lens& l, V3 at, float most = 1)
{
    constexpr int kX = 7, kY = 5;
    const float reach = Len(at - eye) * 0.85f;
    int hit = 0;
    for (int j = 0; w.ok() && j < kY; ++j)
        for (int i = 0; i < kX; ++i)
        {
            const float x = (static_cast<float>(i) + 0.5f) / kX * 2 - 1, y = (static_cast<float>(j) + 0.5f) / kY * 2 - 1;
            const V3 d = Unit(V3{m[0], m[3], m[6]} * (x * l.tanX) + V3{m[1], m[4], m[7]} * (y * l.tanY) - V3{m[2], m[5], m[8]});
            hit += w.Ray(eye, eye + d * reach, false) < 1;
            if (static_cast<float>(hit) > most * (kX * kY))
                return 1;
        }
    return static_cast<float>(hit) / (kX * kY);
}

// ---- the shot
struct Point // a hardpoint in hand
{
    V3 at, up;                // its place, and the side of the hull it stands on
    int index = -1;           // Ship::ownerOf's
    bool rear = false;        // seen from behind: a dropper, a thruster
    bool inside = false;      // a shield generator, an engine ...: nothing to show at it
};
struct Shot
{
    bool ok = false;
    V3 eye, at;
    float seen = 0, size = 0; // the item's share not hidden by the ship; its radius
    float veil = 0;           // the share of the picture a wall before it fills; 1: one stands too near, or over the item
    int tried = 0;
};
// The share of the item's points the eye sees past the ship's triangles (the item's own left out)
inline float Seen(const Ship& s, V3 eye, V3 at, float ri, const std::vector<V3>& pts, int own, std::vector<uint32_t>& between)
{
    between.clear(); // (the triangles that can stand in the way)
    const V3 axis = at - eye;
    const float len2 = std::max(Dot(axis, axis), 1e-4f);
    for (size_t t = 0; t < s.ownerOf.size(); ++t)
    {
        if (s.ownerOf[t] == own && own >= 0)
            continue;
        const V3 &a = s.points[s.tris[t * 3]], &b = s.points[s.tris[t * 3 + 1]], &c = s.points[s.tris[t * 3 + 2]];
        const V3 m = (a + b + c) * (1 / 3.0f);
        const float k = Clamp(Dot(m - eye, axis) / len2, 0, 1), r = ri * k + std::max(Len(a - m), std::max(Len(b - m), Len(c - m)));
        const V3 off = m - (eye + axis * k);
        if (Dot(off, off) <= r * r)
            between.push_back(static_cast<uint32_t>(t));
    }
    if (pts.empty())
        return 1;
    const size_t n = std::min<size_t>(pts.size(), 48);
    int seen = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const V3 d = pts[n > 1 ? i * (pts.size() - 1) / (n - 1) : 0] - eye;
        bool hit = false;
        for (size_t j = 0; j < between.size() && !hit; ++j)
        {
            const uint32_t t = between[j];
            const V3 a = s.points[s.tris[t * 3]], e1 = s.points[s.tris[t * 3 + 1]] - a, e2 = s.points[s.tris[t * 3 + 2]] - a;
            const V3 pv = Cross(d, e2);
            const float det = Dot(e1, pv);
            if (std::fabs(det) < 1e-9f)
                continue;
            const V3 tv = eye - a, qv = Cross(tv, e1);
            const float u = Dot(tv, pv) / det, v = Dot(d, qv) / det, k = Dot(e2, qv) / det;
            hit = u >= 0 && v >= 0 && u + v <= 1 && k > 1e-3f && k < 0.97f;
        }
        seen += !hit;
    }
    return static_cast<float>(seen) / static_cast<float>(n);
}
// `item`: the points of what is mounted or considered there, in the room (none: a place alone); `from`: where the eye is now
inline Shot ShotOf(const Ship& s, const Room& room, const Walls& walls, const Lens& lens, const Window& win, const Point& p, std::vector<V3> item, V3 from)
{
    const V3 on = win.mid();
    // what the room's walls take from a place: 1 a wall too near or the aimed point behind one, else the share of the picture they veil
    const auto walled = [&](V3 eye, V3 at) {
        if (!walls.ok())
            return 0.0f;
        if (walls.Near(eye, kWall) < kWall || walls.Ray(eye, at, true) < 0.95f)
            return 1.0f;
        float m[9];
        Aim(eye, at, lens, on.x, on.y, m);
        return !Whole(walls, nullptr, eye, m, lens) ? 1.0f : Veil(walls, eye, m, lens, at);
    };
    std::vector<uint32_t> between; // (Seen's, one for all of them)
    Shot out;
    if (!s.ok() || !win.ok() || !(lens.tanX > 0) || !(lens.tanY > 0))
        return out;
    const V3 up = {0, 1, 0};
    const float here = Dot(from - s.mid, s.right) >= 0 ? 1.0f : -1.0f;
    if (p.inside) // back to the widest the room allows, the front quarter on the side the eye is on
    {
        // ... or the nearest place to that one no wall stands before
        const V3 v0 = Unit(s.right * (0.75f * here) - s.back * 0.65f + up * 0.55f);
        const float yaw0 = std::atan2(v0.x, v0.z), lift0 = std::asin(v0.y);
        out.at = s.mid, out.size = s.radius, out.seen = 1;
        float best = 1e9f;
        for (const float near1 : {1.0f, 0.8f, 0.65f})
            for (const float el : {0.0f, 0.3f, -0.25f})
                for (const float az : {0.0f, 0.35f, -0.35f, 0.7f, -0.7f, 1.1f, -1.1f, 1.6f, -1.6f, 2.3f, -2.3f, kPi})
                {
                    const float plain = (1 - near1) + 0.3f * std::fabs(el) + 0.15f * std::fabs(az);
                    if (plain >= best)
                        continue;
                    const float lift = lift0 + el, yaw = yaw0 + az;
                    const V3 eye = Keep(s, room, s.mid + V3{std::cos(lift) * std::sin(yaw), std::sin(lift), std::cos(lift) * std::cos(yaw)} * (room.ball * near1));
                    ++out.tried;
                    if (Outside(room, eye))
                        continue;
                    const float veil = walled(eye, s.mid), score = 4 * veil + plain;
                    if (score < best)
                        best = score, out.ok = true, out.eye = eye, out.veil = veil;
                }
        return out;
    }
    float ri = s.radius * 0.1f;
    V3 at = p.at + p.up * (0.05f * s.radius);
    if (item.empty())
        for (const V3 v : {V3{1, 0, 0}, V3{0, 1, 0}, V3{0, 0, 1}, V3{-1, 0, 0}, V3{0, -1, 0}, V3{0, 0, -1}})
            item.push_back(at + v * (ri * 0.5f));
    else
    {
        V3 lo = item[0], hi = lo;
        for (const V3& v : item)
            lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)}, hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
        at = (lo + hi) * 0.5f, ri = 0;
        for (const V3& v : item)
            ri = std::max(ri, Len(v - at));
    }
    const float lx = Dot(at - s.mid, s.right) / s.halfX, lz = Dot(at - s.mid, s.back) / s.halfZ;
    const float side = std::fabs(lx) > 0.15f ? (lx > 0 ? 1.0f : -1.0f) : here, fore = p.rear || lz > 0.35f ? 1.0f : -1.0f;
    const auto toward = [&](float across) { return Unit(p.up * 0.55f + s.right * (0.60f * across) + s.back * (0.65f * fore) + up * 0.30f); };
    const V3 v0 = toward(side);
    const float tanW = std::min((win.x1 - win.x0) / lens.W * lens.tanX, (win.y1 - win.y0) / lens.H * lens.tanY);
    const float d0 = std::max(1.2f * ri, 0.06f * s.radius) / (kShare * tanW);
    constexpr float kDeg = kPi / 180;
    float best = -1e9f;
    for (const float across : {side, -side}) // (over the ship as well, where this side has nothing but a pillar to show)
    {
        if (out.ok && out.veil <= kVeil)
            break;
        const V3 way = toward(across);
        const float yaw0 = std::atan2(way.x, way.z), lift0 = std::atan2(way.y, std::sqrt(way.x * way.x + way.z * way.z));
        for (const float el : {0.0f, 15.0f, 30.0f, -15.0f, -35.0f})
            for (const float az : {0.0f, 25.0f, -25.0f, 50.0f, -50.0f, 80.0f, -80.0f})
            {
                const float lift = Clamp(lift0 + el * kDeg, -20 * kDeg, 70 * kDeg), yaw = yaw0 + az * kDeg;
                const V3 v = {std::cos(lift) * std::sin(yaw), std::sin(lift), std::cos(lift) * std::cos(yaw)};
                const V3 eye = Keep(s, room, at + v * d0);
                ++out.tried;
                // (never under both the floor and the thing seen: a freighter's belly turret over a pit, br_05_deck, was had from under
                // the deck's plate, its way there through it)
                if (Outside(room, eye) || eye.y < std::min(room.floor, at.y) - 0.05f)
                    continue;
                const float d = Len(eye - at);
                const float turned = std::acos(Clamp(Dot(Unit(eye - at), v0), -1, 1)) / (kPi / 2);
                const float low = Clamp((room.floor + kLow - eye.y) / kLow, 0, 1); // (the floor's carts and crates stand before an eye down there)
                // (what it can be worth at the most, then less the walls', and the ship's own hiding - the dear part - only where that still wins)
                const float most = kSeen - 0.15f * turned - 0.05f * std::fabs(d - d0) / d0 - 0.10f * low;
                if (most <= best)
                    continue;
                // (and a place the ship's middle is not seen from past the room's walls is in another space - under the deck's plate
                // where a freighter's belly turret hangs into a pit, br_05_deck - and reached through a wall: last of all)
                const float veil = walled(eye, at) + (walls.ok() && walls.Ray(eye, s.mid, true) < 1 ? 2.0f : 0.0f);
                if (most - veil <= best)
                    continue;
                const float seen = Seen(s, eye, at, ri, item, p.index, between), score = most - veil - std::max(0.0f, kSeen - seen);
                if (score > best)
                    best = score, out.ok = seen >= kLeastSeen, out.eye = eye, out.at = at, out.seen = seen, out.size = ri, out.veil = veil;
                if (out.ok && out.seen >= kSeen && veil == 0 && low == 0 && az == 0 && el == 0)
                    return out;
            }
    }
    return out;
}

// ---- the flight
struct Mover
{
    static constexpr int kN = 8; // turn, lift, distance round the ship's middle; the aimed point; its place on the picture
    float x[kN] = {}, v[kN] = {}, g[kN] = {};
    float since = 9;
    static void In(V3 mid, V3 eye, float q[3])
    {
        const V3 d = eye - mid;
        q[2] = std::max(Len(d), 0.01f), q[0] = std::atan2(d.z, d.x), q[1] = std::asin(Clamp(d.y / q[2], -1, 1));
    }
    static V3 Out(V3 mid, const float q[3])
    {
        return mid + V3{std::cos(q[1]) * std::cos(q[0]), std::sin(q[1]), std::cos(q[1]) * std::sin(q[0])} * q[2];
    }
    static void Set(V3 mid, V3 eye, V3 at, V3 win, float q[kN]) { In(mid, eye, q), q[3] = at.x, q[4] = at.y, q[5] = at.z, q[6] = win.x, q[7] = win.y; }
    void Start(V3 mid, V3 eye, V3 at, V3 win)
    {
        Set(mid, eye, at, win, x), std::copy(x, x + kN, g), std::fill(v, v + kN, 0.0f), since = 9;
    }
    void Pick(V3 mid, V3 eye, V3 at, V3 win)
    {
        Set(mid, eye, at, win, g), since = 0;
        g[0] = x[0] + std::remainder(g[0] - x[0], 2 * kPi); // the short way round
    }
    void Cut() { std::copy(g, g + kN, x), std::fill(v, v + kN, 0.0f), since = 9; }
    void Step(float dt)
    {
        since += dt;
        if (since >= kCap)
            return Cut();
        const float k = std::exp(-kOmega * dt);
        for (int i = 0; i < kN; ++i)
        {
            const float e = x[i] - g[i], t = (v[i] + kOmega * e) * dt;
            x[i] = g[i] + (e + t) * k, v[i] = (v[i] - kOmega * t) * k;
        }
    }
    bool Rests() const { return since >= kCap; }
    V3 Eye(V3 mid) const { return Out(mid, x); }
    V3 At() const { return {x[3], x[4], x[5]}; }
};
// An eye no wall is too near to, none stands over the aimed point, and none fills much of the picture
inline bool Open(const Walls& w, const Lens& l, V3 eye, V3 at, float wx, float wy)
{
    if (!w.ok())
        return true;
    if (w.Near(eye, kPass) < kPass || w.Ray(eye, at, true) < 0.95f)
        return false;
    float m[9];
    Aim(eye, at, l, wx, wy, m);
    return Whole(w, nullptr, eye, m, l) && Veil(w, eye, m, l, at, kVeil) <= kVeil;
}
// The spring's whole way to the goal `g` flown on paper: open all along?
inline bool WayOpen(const Walls& w, const Lens& l, const Ship& s, const Room& room, Mover m, const float g[Mover::kN])
{
    constexpr float kDt = 1 / 45.0f;
    std::copy(g, g + Mover::kN, m.g), m.since = 0;
    for (int i = 0; i < 64; ++i)
    {
        m.Step(kDt);
        const V3 raw = m.Eye(s.mid), eye = Keep(s, Reach(room, raw), raw);
        if (!Open(w, l, eye, m.At(), m.x[6], m.x[7]))
            return false;
        if (m.Rests())
            return true;
    }
    return false;
}

// ---- a planned way (the maintainer, OW 2166, 18 Dec 2026: "The camera will take the path it needs to avoid geometry clipping, but you
// won't keep it still"): every view change, ours and the game's own (opening, CHANGE VIEW, closing), is one continuous flight; where the
// straight way would cut the ship or the room open, the eye goes round the ship (its middle, any room, any ship: no room's numbers),
// higher, farther or the other way round, each candidate judged frame by frame on paper before it is flown
// The share of the near plane's box the ship stands in (Say's and the sweep's measure; an eye beyond the ship's reach toward it by
// more than the box reaches meets none of its triangles: no rays)
inline float ShipCut(const Ship& s, V3 eye, const float m[9], const Lens& l, float pad)
{
    if (!s.ok() || !(l.nearZ > 0))
        return 0;
    const float reach = l.nearZ * pad * std::sqrt(1 + l.tanX * l.tanX + l.tanY * l.tanY);
    if (Len(eye - s.mid) > s.Support(Unit(eye - s.mid)) + reach + 0.01f)
        return 0;
    return NearCut(eye, m, l, pad, [&](V3 a, V3 b) {
        for (size_t k = 0; k < s.ownerOf.size(); ++k)
            if (Crosses(a, b, s.points[s.tris[k * 3]], s.points[s.tris[k * 3 + 1]], s.points[s.tris[k * 3 + 2]]))
                return true;
        return false;
    });
}
// the game's quaternion order (w, x, y, z; docs\game\bases.md "The room camera's move") and a camera's rows
struct Quat
{
    float w = 1, x = 0, y = 0, z = 0;
};
inline Quat QuatOf(const float m[9])
{
    Quat q;
    const float t = m[0] + m[4] + m[8];
    if (t > 0)
    {
        const float k = std::sqrt(t + 1) * 2;
        q = {k / 4, (m[7] - m[5]) / k, (m[2] - m[6]) / k, (m[3] - m[1]) / k};
    }
    else if (m[0] > m[4] && m[0] > m[8])
    {
        const float k = std::sqrt(1 + m[0] - m[4] - m[8]) * 2;
        q = {(m[7] - m[5]) / k, k / 4, (m[1] + m[3]) / k, (m[2] + m[6]) / k};
    }
    else if (m[4] > m[8])
    {
        const float k = std::sqrt(1 + m[4] - m[0] - m[8]) * 2;
        q = {(m[2] - m[6]) / k, (m[1] + m[3]) / k, k / 4, (m[5] + m[7]) / k};
    }
    else
    {
        const float k = std::sqrt(1 + m[8] - m[0] - m[4]) * 2;
        q = {(m[3] - m[1]) / k, (m[2] + m[6]) / k, (m[5] + m[7]) / k, k / 4};
    }
    const float n = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    return n > 0 ? Quat{q.w / n, q.x / n, q.y / n, q.z / n} : Quat{};
}
inline void RowsOf(const Quat& q, float m[9])
{
    const float w = q.w, x = q.x, y = q.y, z = q.z;
    const float o[9] = {1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), 2 * (x * y + z * w), 1 - 2 * (x * x + z * z),
                        2 * (y * z - x * w), 2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)};
    std::copy(o, o + 9, m);
}
inline Quat Slerp(Quat a, Quat b, float u)
{
    float c = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
    if (c < 0)
        b = {-b.w, -b.x, -b.y, -b.z}, c = -c;
    float ka = 1 - u, kb = u;
    if (c < 0.9995f)
    {
        const float th = std::acos(Clamp(c, -1, 1)), s = std::sin(th);
        ka = std::sin((1 - u) * th) / s, kb = std::sin(u * th) / s;
    }
    Quat q = {a.w * ka + b.w * kb, a.x * ka + b.x * kb, a.y * ka + b.y * kb, a.z * ka + b.z * kb};
    const float n = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    return n > 0 ? Quat{q.w / n, q.x / n, q.y / n, q.z / n} : a;
}
inline void Times(const float a[9], const float b[9], float o[9]) // a b, by rows
{
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
            o[r * 3 + c] = a[r * 3] * b[c] + a[r * 3 + 1] * b[3 + c] + a[r * 3 + 2] * b[6 + c];
}
inline void Turned(const float a[9], float o[9]) // its transpose
{
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
            o[r * 3 + c] = a[c * 3 + r];
}
// the game's ease, its own move's (docs\game\bases.md): from rest to rest
inline float Ease(float t) { return t <= 0 ? 0 : t >= 1 ? 1 : (1 - std::cos(t * kPi)) / 2; }

struct Path
{
    std::vector<V3> pts;   // the eye's way, dense, from its start to its end exactly
    std::vector<float> at; // the length flown at each
    int bad = 0;           // its pictures that cut the ship or the room open (judged half again as deep), or a step through a wall
    float worse = 0;       // ... softer, a share of its pictures: nearer a wall than kPass, inside the ship's margin
    float Length() const { return at.empty() ? 0 : at.back(); }
    void Measure()
    {
        at.assign(pts.size(), 0.0f);
        for (size_t i = 1; i < pts.size(); ++i)
            at[i] = at[i - 1] + Len(pts[i] - pts[i - 1]);
    }
    V3 Eye(float u) const // by the share of its length
    {
        if (pts.empty())
            return {};
        const float want = Clamp(u, 0, 1) * Length();
        const size_t i = static_cast<size_t>(std::upper_bound(at.begin(), at.end(), want) - at.begin());
        if (i == 0)
            return pts.front();
        if (i >= pts.size())
            return pts.back();
        const float span = at[i] - at[i - 1];
        return span > 1e-6f ? pts[i - 1] + (pts[i] - pts[i - 1]) * ((want - at[i - 1]) / span) : pts[i];
    }
};
constexpr int kLeastSteps = 40, kMostSteps = 200; // the samples a way is judged by: one each 30 cm, so many at the least, the most
inline int StepsOf(float len) { return static_cast<int>(Clamp(len / 0.3f, kLeastSteps, kMostSteps)); }
inline Path Straight(V3 a, V3 b)
{
    Path p;
    const int n = StepsOf(Len(b - a));
    for (int i = 0; i <= n; ++i)
        p.pts.push_back(a + (b - a) * (static_cast<float>(i) / n));
    p.pts.back() = b, p.Measure();
    return p;
}
// Round the ship's middle `c`: the turn about it (`longWay`: the other way round), the height and the distance each from the start's to
// the goal's, over the way raised by `lift` (radians) and drawn out by `out` (a share of the distance) at its middle
inline Path Orbit(V3 c, V3 a, V3 b, bool longWay, float lift, float out)
{
    float qa[3], qb[3];
    Mover::In(c, a, qa), Mover::In(c, b, qb);
    float turn = std::remainder(qb[0] - qa[0], 2 * kPi);
    if (longWay)
        turn -= turn >= 0 ? 2 * kPi : -2 * kPi;
    const float arc = std::fabs(turn) * std::max(qa[2], qb[2]) + Len(b - a);
    const int n = StepsOf(arc);
    Path p;
    for (int i = 0; i <= n; ++i)
    {
        const float u = static_cast<float>(i) / n, bump = std::sin(u * kPi);
        const float q[3] = {qa[0] + turn * u, Clamp(qa[1] + (qb[1] - qa[1]) * u + lift * bump, -1.4f, 1.4f), (qa[2] + (qb[2] - qa[2]) * u) * (1 + out * bump)};
        p.pts.push_back(Mover::Out(c, q));
    }
    p.pts.front() = a, p.pts.back() = b, p.Measure();
    return p;
}
// By one point `v`: a curve through it (Catmull-Rom), from the start to the goal
inline Path Via(V3 a, V3 v, V3 b)
{
    const V3 k[5] = {a, a, v, b, b};
    const int n = StepsOf(Len(v - a) + Len(b - v)) / 2;
    Path p;
    for (int s = 0; s < 2; ++s)
        for (int i = 0; i < n + (s == 1); ++i)
        {
            const float t = static_cast<float>(i) / n, t2 = t * t, t3 = t2 * t;
            const V3 &p0 = k[s], &p1 = k[s + 1], &p2 = k[s + 2], &p3 = k[s + 3];
            p.pts.push_back((p1 * 2 + (p2 - p0) * t + (p0 * 2 - p1 * 5 + p2 * 4 - p3) * t2 + (p1 * 3 - p0 - p2 * 3 + p3) * t3) * 0.5f);
        }
    p.pts.front() = a, p.pts.back() = b, p.Measure();
    return p;
}
// By the points `v` in turn (its first and last the ends): the same curve through each
inline Path Through(const std::vector<V3>& v)
{
    std::vector<V3> k;
    k.push_back(v.front()), k.insert(k.end(), v.begin(), v.end()), k.push_back(v.back());
    float len = 0;
    for (size_t i = 0; i + 1 < v.size(); ++i)
        len += Len(v[i + 1] - v[i]);
    const int segs = static_cast<int>(v.size()) - 1, n = std::max(2, StepsOf(len) / std::max(segs, 1));
    Path p;
    for (int s = 0; s < segs; ++s)
        for (int i = 0; i < n + (s == segs - 1); ++i)
        {
            const float t = static_cast<float>(i) / n, t2 = t * t, t3 = t2 * t;
            const V3 &p0 = k[s], &p1 = k[s + 1], &p2 = k[s + 2], &p3 = k[s + 3];
            p.pts.push_back((p1 * 2 + (p2 - p0) * t + (p0 * 2 - p1 * 5 + p2 * 4 - p3) * t2 + (p1 * 3 - p0 - p2 * 3 + p3) * t3) * 0.5f);
        }
    p.pts.front() = v.front(), p.pts.back() = v.back(), p.Measure();
    return p;
}
// Each picture of the way as it would be drawn: `pose(u, eye, rows, lens)` says how the camera looks there (u: the share of the way)
// (`stop`: judged no further once it has more bad pictures than that, a way that cannot be the best; the pictures judged are returned)
template <class PoseOf>
inline int Judge(Path& p, const Walls& w, const Ship& s, float margin, PoseOf pose, int stop = 1 << 30)
{
    p.bad = 0, p.worse = 0;
    const size_t n = p.pts.size();
    for (size_t i = 0; i < n; ++i)
    {
        if (p.bad > stop)
            return static_cast<int>(i);
        const V3 eye = p.pts[i];
        float m[9];
        Lens l;
        pose(p.Length() > 0 ? p.at[i] / p.Length() : 1.0f, eye, m, l);
        // (half again as deep as drawn: a frame flown falls between two judged here)
        const bool through = i > 0 && w.Ray(p.pts[i - 1], eye, true) < 1;
        if (through || !Whole(w, &s, eye, m, l))
        {
            ++p.bad;
            continue;
        }
        float soft = w.ok() && w.Near(eye, kPass) < kPass ? 0.5f : 0;
        soft += s.ok() && Len(eye - s.mid) < s.Support(Unit(eye - s.mid)) + margin ? 0.5f : 0;
        p.worse += soft;
    }
    p.worse /= static_cast<float>(std::max<size_t>(n, 1));
    return static_cast<int>(n);
}
constexpr int kPlanPictures = 3000; // a plan's pictures judged at the most once a clear way is had (6 to 30 us each by the room; 25000,
                                    // 147 ms, were judged for a freighter's belly turret in br_barbican_station_deck) ...
constexpr int kPlanHard = 4;        // ... and this many times that while every way judged still cuts (co_curacao_Equip's belly turret: its
                                    // best of 3000 cut 2 pictures)
// The way from `a` to `b`: straight where nothing is cut on it, else the best of the ways round the ship's middle (fewest pictures cut
// first, then the softer faults, then the shortest), else by one point of a ring of points round it. Never none: the least bad is flown
// (its `bad` says so; the sweep fails it)
// `fa`, `fb` (not 0): the ends' lines of sight, which look into the room: also ways out along the start's and in along the goal's (an
// end's eye that stands near a wall, as the game's own views do, has its way clear there)
// `lo`: no way goes lower (a curve round the ship would dip under a freighter's belly through the floor; its ends are never moved).
// `fix`: where the flyer moves each place of the way (the room's and the ship's bounds it keeps): judged there, as it will be drawn.
// `budget`: the pictures judged at the most
template <class PoseOf>
inline Path PlanWay(const Walls& w, const Ship& s, V3 a, V3 b, float margin, PoseOf pose, V3 fa = V3{}, V3 fb = V3{}, float lo = -1e9f,
                    const std::function<V3(V3)>& fix = {}, int budget = kPlanPictures)
{
    lo = std::min({lo, a.y, b.y});
    const auto floored = [&](Path&& p) {
        bool moved = false;
        for (size_t i = 1; i + 1 < p.pts.size(); ++i)
        {
            V3& v = p.pts[i];
            if (v.y < lo)
                v.y = lo, moved = true;
            if (fix)
            {
                const V3 f = fix(v);
                moved = moved || Len(f - v) > 1e-4f, v = f;
            }
        }
        (void)moved;
        {
            // (a bound's push can part two places by metres: the way is flown straight between them, so judged there too)
            std::vector<V3> v;
            for (size_t i = 0; i < p.pts.size(); ++i)
            {
                if (i > 0)
                    for (int k = 1, n = static_cast<int>(Len(p.pts[i] - p.pts[i - 1]) / 0.3f); k < n; ++k)
                        v.push_back(p.pts[i - 1] + (p.pts[i] - p.pts[i - 1]) * (static_cast<float>(k) / n));
                v.push_back(p.pts[i]);
            }
            // (and every corner rounded - a bound's, or a way out along a sight line and back, which turned at speed in a frame, a
            // jump in co_curacao_Equip: averaged over about a metre, its ends kept, and judged as rounded)
            for (int pass = 0; pass < 8; ++pass)
            {
                std::vector<V3> w = v;
                for (size_t i = 1; i + 1 < v.size(); ++i)
                    w[i] = (v[i - 1] + v[i] * 2 + v[i + 1]) * 0.25f;
                v = std::move(w);
            }
            p.pts = std::move(v), p.Measure();
        }
        return std::move(p);
    };
    Path best = floored(Straight(a, b));
    Judge(best, w, s, margin, pose);
    if (best.bad == 0 && best.worse == 0)
        return best;
    const float direct = std::max(Len(b - a), 1.0f);
    // (a sharp bend left after the rounding costs as a softer fault: over 20 degrees between two steps, the more the worse)
    const auto bend = [](const Path& p) {
        float most = 0;
        for (size_t i = 1; i + 1 < p.pts.size(); ++i)
        {
            const V3 d0 = p.pts[i] - p.pts[i - 1], d1 = p.pts[i + 1] - p.pts[i];
            if (Len(d0) > 1e-4f && Len(d1) > 1e-4f)
                most = std::max(most, std::acos(Clamp(Dot(Unit(d0), Unit(d1)), -1, 1)));
        }
        return std::max(0.0f, most - 20 * kPi / 180);
    };
    const auto cost = [&](const Path& p) { return static_cast<float>(p.bad) * 1000 + p.worse * 4 + bend(p) * 3 + p.Length() / direct; };
    float most = cost(best);
    int spent = static_cast<int>(best.pts.size());
    const auto take = [&](Path&& p0) {
        if (spent >= (best.bad > 0 ? kPlanHard * budget : budget)) // (a way still cut: judged on, at a cost, rather than flown cut)
            return;
        Path p = floored(std::move(p0));
        spent += Judge(p, w, s, margin, pose, best.bad);
        if (const float c = cost(p); c < most)
            most = c, best = std::move(p);
    };
    if (best.bad > 0 && (Len(fa) > 0 || Len(fb) > 0))
        for (const float da : {0.0f, 1.5f, 3.0f, 5.0f})
            for (const float db : {0.0f, 1.5f, 3.0f, 5.0f})
            {
                std::vector<V3> v = {a};
                if (da > 0 && Len(fa) > 0)
                    v.push_back(a + Unit(fa) * da);
                if (db > 0 && Len(fb) > 0)
                    v.push_back(b + Unit(fb) * db);
                v.push_back(b);
                if (v.size() > 2)
                    take(Through(v));
            }
    if (s.ok())
    {
        for (const bool longWay : {false, true})
            for (const float lift : {0.0f, 0.3f, 0.6f, 0.9f, -0.2f})
                for (const float out : {0.0f, 0.25f, 0.5f, -0.15f})
                    take(Orbit(s.mid, a, b, longWay, lift, out));
    }
    if (best.bad > 0 && s.ok())
    {
        const float r0 = std::max(Len(a - s.mid), Len(b - s.mid));
        for (const float r : {r0, r0 * 0.75f, r0 * 1.3f})
            for (const float el : {0.15f, 0.5f, 0.9f})
                for (int k = 0; k < 12; ++k)
                {
                    const float az = static_cast<float>(k) / 12 * 2 * kPi;
                    take(Via(a, s.mid + V3{std::cos(el) * std::cos(az), std::sin(el), std::cos(el) * std::sin(az)} * r, b));
                }
    }
    return best;
}
// how long a planned way of ours takes: the game's own move is 2 s whatever its length
inline float TimeOf(float len) { return Clamp(0.45f + len / 30, 0.7f, 2.2f); }

// ---- by hand
constexpr float kTurnMost = 35 * kPi / 180, kTiltMost = 20 * kPi / 180; // either way
constexpr float kNearest = 0.55f, kFarthest = 1.7f;                     // the distance, over the shot's
constexpr float kNotch = 0.88f, kPull = 1.2f;                           // a wheel's notch; the controller's zoom held: e-folds a second
constexpr float kDrag = kTurnMost / 260;                                // radians a px (at 1080 lines)
// Whose a trigger's press is: the camera's when it begins while the stick turns the view, the page's when it begins at rest; let
// go before it can change hands. The camera's pulls only while the stick still turns
struct Triggers
{
    int whose[2] = {0, 0}; // LT, RT: 0 not pressed, 1 the page's, 2 the camera's
    // what is pressed now; the page's share comes back in lt and rt, the camera's pull is returned (1 nearer, RT .. -1 farther, LT)
    float Step(bool turns, float& lt, float& rt)
    {
        float* const t[2] = {&lt, &rt};
        float own[2] = {0, 0};
        for (int i = 0; i < 2; ++i)
        {
            if (!(*t[i] > 0))
                whose[i] = 0;
            else if (!whose[i])
                whose[i] = turns ? 2 : 1;
            if (whose[i] == 2)
                own[i] = turns ? *t[i] : 0, *t[i] = 0;
        }
        return Clamp(own[1] - own[0], -1, 1);
    }
};
struct HandIn
{
    float stickX = 0, stickY = 0;   // the right stick, -1 .. 1, its dead zone taken
    float dragX = 0, dragY = 0;     // the mouse's way since the last frame with the right button held, px at 1080 lines
    bool held = false;              // that button
    float nearer = 0;               // the controller's zoom: 1 nearer .. -1 farther
    int notches = 0;                // the wheel's, up (nearer) positive
};
struct Hand
{
    float turn = 0, tilt = 0, zoom = 0;             // as drawn (zoom: ln of the distance's factor)
    float wantTurn = 0, wantTilt = 0, wantZoom = 0; // where the player has them
    float vTurn = 0, vTilt = 0, vZoom = 0;          // their speeds a second: each follows as a critically damped spring, so it
                                                    // starts and stops without a jolt (a stick pushed at once moves no eye at once)
    void Forget() { wantZoom = 0; }
    static void Spring(float& x, float& v, float goal, float omega, float dt)
    {
        const float k = std::exp(-omega * dt), e = x - goal, t = (v + omega * e) * dt;
        x = goal + (e + t) * k, v = (v - omega * t) * k;
    }
    void Step(const HandIn& in, float dt, bool cuts)
    {
        if (in.held)
            wantTurn = Clamp(wantTurn - in.dragX * kDrag, -kTurnMost, kTurnMost), wantTilt = Clamp(wantTilt + in.dragY * kDrag, -kTiltMost, kTiltMost);
        else
            wantTurn = -Clamp(in.stickX, -1, 1) * kTurnMost, wantTilt = Clamp(in.stickY, -1, 1) * kTiltMost;
        wantZoom = Clamp(wantZoom + static_cast<float>(in.notches) * std::log(kNotch) - Clamp(in.nearer, -1, 1) * kPull * dt, std::log(kNearest), std::log(kFarthest));
        const bool back = !in.held && in.stickX == 0 && in.stickY == 0;
        if (cuts)
            return void(turn = wantTurn), void(tilt = wantTilt), void(zoom = wantZoom), void(vTurn = vTilt = vZoom = 0);
        const float omega = back ? 9.0f : in.held ? 30.0f : 12.0f;
        Spring(turn, vTurn, wantTurn, omega, dt), Spring(tilt, vTilt, wantTilt, omega, dt), Spring(zoom, vZoom, wantZoom, 12, dt);
    }
    // the eye turned round the aimed point and drawn nearer or farther (then Keep has the last word)
    V3 Of(V3 eye, V3 at) const
    {
        // (no hand: the eye as it is. Its tilt's bound bent a way that passes over the aimed point, and swung it round at the top: a jump
        // of 1.8 m, co_curacao_Equip's freighter turret)
        if (turn == 0 && tilt == 0 && zoom == 0)
            return eye;
        const V3 d = eye - at;
        const float r = Len(d) * std::exp(zoom), flat = std::sqrt(d.x * d.x + d.z * d.z);
        const float yaw = std::atan2(d.x, d.z) + turn, lift = Clamp(std::atan2(d.y, flat) + tilt, -1.3f, 1.3f);
        return at + V3{std::cos(lift) * std::sin(yaw), std::sin(lift), std::cos(lift) * std::cos(yaw)} * r;
    }
};
} // namespace dockcam
