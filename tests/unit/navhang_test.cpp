// WHERE THE NAVIGATION LINE BEGINS (core\game\navway.h Hang), flown by the running game's own ship and lively camera: eleven flights of 23 Dec 2026
// (tests\unit\fixtures\navline: calm, a boost, a climb, a dive, a hard turn away and back twice, rolls, a climbing turn, turned round at rest, reverse). No picture
// has its beginning, and the wedge over the eye never turns on its edge: whoever moves the beginning off the camera (the maintainer would like it with the
// ship) is measured here. A change of view and uneven frames in a trade lane move it in no jump.
#include "../../core/game/navway.h"
#include "../../core/game/space.h"
#include "navline_write.h"
#include "test.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace
{
struct V3
{
    float x = 0, y = 0, z = 0;
};
V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
constexpr float kSize = 12, kMore = 0.6f * kSize; // (a light fighter; NavLook::above, behind)

struct Ship
{
    float pos[3] = {}, right[3] = {}, nose[3] = {}, vel[3] = {};
};
struct Frame
{
    Ship ship;
    navway::Cam cam;
};
std::vector<Frame> Recorded(const char* name, float (&goal)[3])
{
    std::vector<Frame> out;
    std::ifstream f(g_test.fixtures + "\\navline\\" + name + ".tsv");
    std::string l;
    bool first = true;
    while (std::getline(f, l))
    {
        if (l.empty() || l[0] == '#')
            continue;
        std::istringstream in(l);
        if (std::exchange(first, false))
        {
            in >> goal[0] >> goal[1] >> goal[2];
            continue;
        }
        float v[19] = {};
        for (float& x : v)
            in >> x;
        CHECK(!in.fail());
        Frame a;
        for (int i = 0; i < 3; ++i)
            a.ship.pos[i] = v[i] / 100, a.ship.right[i] = v[3 + i] / 1e4f, a.ship.nose[i] = v[6 + i] / 1e4f, a.cam.pos[i] = v[9 + i] / 100;
        const V3 r{v[12] / 1e4f, v[13] / 1e4f, v[14] / 1e4f}, u{v[15] / 1e4f, v[16] / 1e4f, v[17] / 1e4f}, b = Cross(r, u);
        const float rot[9] = {r.x, u.x, b.x, r.y, u.y, b.y, r.z, u.z, b.z};
        memcpy(a.cam.rot, rot, sizeof rot);
        a.cam.cx = 960, a.cam.cy = 540, a.cam.W = 1920, a.cam.H = 1080, a.cam.sx = v[18] / 10, a.cam.sy = -v[18] / 10;
        out.push_back(a);
    }
    for (size_t i = 0; i < out.size(); ++i) // (its velocity: from its places)
        for (int k = 0; k < 3; ++k)
            out[i].ship.vel[k] = (out[i ? i : 1].ship.pos[k] - out[i ? i - 1 : 0].ship.pos[k]) * 22.5f;
    return out;
}
// the ribbon as the picture has it so far ahead of the eye: its middle, how broad it is across its own way (px)
struct Band
{
    bool in = false;
    float x = 0, y = 0, broad = 0;
};
Band At(const navway::Seen& seen, const navway::Cam& cam, float ahead)
{
    Band out;
    for (size_t i = 1; i < seen.at.size(); ++i)
    {
        const navway::Seen::P &a = seen.at[i - 1], &b = seen.at[i];
        if (b.s <= seen.now || a.at[2] > ahead || b.at[2] < ahead)
            continue;
        const float f = (ahead - a.at[2]) / std::max(1e-3f, b.at[2] - a.at[2]);
        float q[3], r[3], next[3];
        for (int k = 0; k < 3; ++k)
        {
            q[k] = a.at[k] + (b.at[k] - a.at[k]) * f, r[k] = (a.right[k] + (b.right[k] - a.right[k]) * f) * 1.8f;
            next[k] = q[k] + (b.at[k] - a.at[k]) * (2 / std::max(1.0f, b.s - a.s));
        }
        const auto px = [&](const float* c, float side, float& x, float& y) {
            x = cam.cx + cam.sx * (c[0] + r[0] * side) / (c[2] + r[2] * side), y = cam.cy + cam.sy * (c[1] + r[1] * side) / (c[2] + r[2] * side);
        };
        float x0, y0, x1, y1, x2, y2;
        px(q, 0, out.x, out.y), px(q, -1, x0, y0), px(q, 1, x1, y1), px(next, 0, x2, y2);
        const float dx = x2 - out.x, dy = y2 - out.y, l = std::max(1e-3f, hypotf(dx, dy));
        out.broad = fabsf((x1 - x0) * dy - (y1 - y0) * dx) / l;
        out.in = out.x > 0 && out.x < 1920 && out.y > 0 && out.y < 1080;
        return out;
    }
    return out;
}
void Replay(const char* name, float least)
{
    float goal[3] = {};
    const std::vector<Frame> frames = Recorded(name, goal);
    CHECK(frames.size() > 90);
    navway::Hang hang;
    navway::Track track;
    navway::Laid laid;
    const navway::Bank bank{0.6f, 300 / 0.9f, 300 * 0.03f};
    int before = 0, seen = 0, n = 0;
    float broad = 1e9f;
    for (size_t i = 0; i < frames.size(); ++i)
    {
        const Frame& a = frames[i];
        const float axis[3] = {a.cam.rot[2], a.cam.rot[5], a.cam.rot[8]};
        navway::Ask ask;
        ask.ship.speed = 300, ask.ship.turnRate = 0.9f, ask.ship.radius = kSize, ask.ship.now = 80;
        memcpy(ask.ship.pos, a.ship.pos, sizeof ask.ship.pos), memcpy(ask.goal, goal, sizeof goal);
        navway::Begin b;
        b.above = 11.2f + kMore;
        hang.Step(a.ship.pos, a.ship.nose, a.cam.pos, axis, 48, 11.2f, kMore, kMore, i ? 2 / 45.0f : 0);
        memcpy(b.from, hang.from, sizeof b.from);
        track.Step(ask, b, {}, 1, i * 2 / 45.0, laid), laid = navway::Laid();
        if (track.order.id)
            navway::Lay(track.order, laid);
        float from[3];
        navway::ToCam(a.cam, hang.from, from);
        before += from[2] > 0;
        navway::Seen line;
        navway::See(track.shown, a.cam, bank, line);
        if (i == frames.size() / 2)
            Write(name, line);
        // the wedge 25 m ahead of the eye: 3.6 m of ribbon, a share of what they are there seen flat on
        if (const Band w = At(line, a.cam, 25); w.in && i > 3)
            ++n, broad = std::min(broad, w.broad / (3.6f * a.cam.sx / 25));
        seen += navway::AsDrawn(line, a.cam, 3, track.nearL).start && !track.shown.now;
    }
    printf("  %-10s %3zu frames: beginning before the eye's plane %d, seen %d; the wedge in the picture in %3d, at least %.2f of its breadth\n", name, frames.size(), before, seen, n,
           n ? broad : 0);
    CHECK(before == 0 && seen == 0);
    CHECK(n > 0 && broad >= least);
}
} // namespace

void Test_navhang()
{
    // (the wedge's least breadth in each as the approved place has it, a little under what was measured)
    const std::pair<const char*, float> flights[] = {{"calm", 0.9f},   {"burner", 0.97f},   {"climb", 0.97f},    {"dive", 0.97f},  {"turn", 0.66f},    {"turn_1", 0.7f},
                                                     {"roll90", 0.97f}, {"rollfull", 0.97f}, {"climbturn", 0.2f}, {"round", 0.52f}, {"reverse", 0.97f}};
    for (const auto& [name, least] : flights)
        Replay(name, least);
    // ---- another view and back: it goes over in no jump
    {
        navway::Hang x;
        const float nose[3] = {0, 0, -1}, axis[3] = {0, 0, 1};
        float was[3] = {}, most = 0;
        for (int i = 0; i < 360; ++i)
        {
            const float ship[3] = {0, 0, -80 * i / 60.0f}, eye[3] = {9, 16, ship[2] + 60};
            x.Step(ship, nose, i / 120 == 1 ? nullptr : eye, axis, 42, 13, kMore, kMore, 1 / 60.0f);
            const float now[3] = {x.from[0], x.from[1], x.from[2] - ship[2]};
            most = i ? std::max(most, hypotf(hypotf(now[0] - was[0], now[1] - was[1]), now[2] - was[2])) : 0;
            memcpy(was, now, sizeof was);
        }
        CHECK(most < 1.5f);
    }
    // ---- a trade lane, 2500 m/s, frames of 12, 12, 24 and 12 ms: ship, camera and beginning of one moment, it stands still beside the ship
    {
        navway::Hang x;
        const float nose[3] = {0, 0, -1}, axis[3] = {0, 0, 1}, frames[4] = {0.012f, 0.012f, 0.024f, 0.012f};
        float z = 0;
        for (int i = 0; i < 400; ++i)
        {
            z -= 2500 * frames[i & 3];
            const float ship[3] = {0, 0, z}, eye[3] = {12, 20, z + 100};
            x.Step(ship, nose, eye, axis, 42, 13, kMore, kMore, frames[i & 3]);
            CHECK(fabsf(x.from[0] - 12) < 0.01f && fabsf(x.from[1] - 20 - kMore) < 0.01f && fabsf(x.from[2] - z - 100 - kMore) < 0.1f);
        }
    }
}
