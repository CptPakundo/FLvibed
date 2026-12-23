// THE NAVIGATION LINE, FAR (core\game\navway.*, modules\hud\src\h2\h2_thin.h, h2_navline.*): a way of 100 km costs what its points cost, no more. The
// thinning keeps the line as every place tested against every end would (the rule until 23 Dec 2026, kept here as the measure of it) and looks at each place
// a time or two; a straight way gets no points for a bank nobody sees, near the system's middle or 100 km off it, and a bend keeps its own.
#include "../../core/clock.h"
#include "../../core/game/navway.h"
#include "../../core/game/space.h"
#include "../../modules/hud/src/h2/h2_frame.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/h2/h2_thin.h"
#include "../../modules/hud/src/h2/h2_travel.h"
#include "../../modules/hud/src/reticle_view.h"

#include "h2_layout_fixture.h"
#include "navline_write.h"
#include "test.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace h2test
{
bool BoxFace(void*, int px, render::Raster& r);
}

namespace
{
using h2::P;
using h2::ThinPlace;
float Apart(P a, P b) { return hypotf(a.x - b.x, a.y - b.y); }
float OffStretch(P a, P c, P q)
{
    const P d{c.x - a.x, c.y - a.y}, o{q.x - a.x, q.y - a.y};
    const float l2 = d.x * d.x + d.y * d.y, f = l2 > 0 ? std::max(0.0f, std::min(1.0f, (d.x * o.x + d.y * o.y) / l2)) : 0.0f;
    return hypotf(o.x - d.x * f, o.y - d.y * f);
}
// every place between tested again for every end
std::vector<size_t> ByTrying(const std::vector<ThinPlace>& v, float off, float ratio)
{
    std::vector<size_t> out{0};
    for (size_t i = 0; i + 1 < v.size();)
    {
        size_t j = i + 1;
        for (; j + 1 < v.size(); ++j)
        {
            const ThinPlace &a = v[i], &c = v[j + 1];
            if (Apart(a.mid, c.mid) > std::min(a.step, c.step) || (a.deep && std::max(a.depth, c.depth) / std::min(a.depth, c.depth) > ratio))
                break;
            bool near = true;
            for (size_t q = i + 1; q <= j && near; ++q)
                for (int z = 0; z < 2 && near; ++z)
                    near = OffStretch(a.edge[z], c.edge[z], v[q].edge[z]) <= off;
            if (!near)
                break;
        }
        out.push_back(j), i = j;
    }
    return out;
}
// the farthest a place lies off the line kept
float Farthest(const std::vector<ThinPlace>& v, const std::vector<size_t>& kept)
{
    float most = 0;
    for (size_t k = 0; k + 1 < kept.size(); ++k)
        for (size_t q = kept[k] + 1; q < kept[k + 1]; ++q)
            for (int z = 0; z < 2; ++z)
                most = std::max(most, OffStretch(v[kept[k]].edge[z], v[kept[k + 1]].edge[z], v[q].edge[z]));
    return most;
}
// a way as the camera at the middle of the picture has it, `n` pieces of `piece` m: straight on from a little under the eye, or swinging by `swing` rad
std::vector<ThinPlace> Seen(int n, float piece, float swing, float shake)
{
    std::vector<ThinPlace> v;
    float x = 0, y = -12, z = 20, yaw = 0.002f;
    unsigned seed = 7;
    for (int i = 0; i <= n; ++i)
    {
        const auto some = [&] { return shake * (static_cast<float>((seed = seed * 1103515245 + 12345) >> 16 & 1023) / 511.5f - 1); };
        const float k = 900 / z, cx = 960 + k * (x + some()), cy = 540 - k * (y + some());
        const float step = hypotf(cx - 960, cy - 540) < 200 ? 22.0f : 72.0f;
        v.push_back({{cx, cy}, {{cx - 4 * k, cy}, {cx + 4 * k, cy}}, step, z, static_cast<float>(i) * piece < 700});
        yaw = swing * sinf(static_cast<float>(i) * 0.05f);
        x += piece * sinf(yaw), z += piece * cosf(yaw);
    }
    return v;
}
// a route laid as the game lays it, and the line of a ship at its beginning, seen from behind it
navway::Way LineOf(const float (&from)[3], const float (&way)[3], const std::vector<space::Obstacle>& bodies, navway::Track& track, double t, bool cruise)
{
    navway::Ask ask;
    for (int i = 0; i < 3; ++i)
        ask.ship.pos[i] = from[i], ask.goal[i] = from[i] + way[i];
    ask.ship.speed = 300, ask.ship.turnRate = 0.7f, ask.ship.radius = 10, ask.ship.now = cruise ? 300.0f : 0.0f;
    navway::Begin b;
    b.from[0] = from[0], b.from[1] = from[1] + 13, b.from[2] = from[2] + 42;
    navway::Laid laid;
    track.Step(ask, b, bodies, 1, t, laid);
    if (track.order.id)
        navway::Lay(track.order, laid), track.Step(ask, b, bodies, 1, t + 0.016, laid);
    return track.shown;
}
navway::Cam Behind(const float (&from)[3])
{
    navway::Cam c;
    c.rot[0] = c.rot[4] = c.rot[8] = 1; // (looking down -z, as the way runs)
    c.pos[0] = from[0], c.pos[1] = from[1] + 10, c.pos[2] = from[2] + 30;
    c.cx = 960, c.cy = 540, c.sx = 900, c.sy = 900, c.W = 1920, c.H = 1080;
    return c;
}
const navway::Bank kBank{0.6f, 300 / 0.7f, 300 * 0.03f};
// what the line costs by its length, a line each (this PC's now: a hint, no limit): the track's step, See and Hide of a frame, and the frame built with the
// line's block made anew, as while the ship flies, over the frame with none
void Costs()
{
    using namespace h2;
    std::string why;
    TravelLook travel;
    CHECK(ReadLook(ShippedLookText("travel"), "", travel, why));
    std::ifstream f(g_test.fixtures + "\\hud2core\\fight.txt", std::ios::binary);
    std::ostringstream text;
    text << f.rdbuf();
    Model m;
    CHECK(h2text::Read(text.str(), m, why));
    FrameIn in;
    FontSource fonts;
    fonts.raster = h2test::BoxFace;
    in.fonts = &fonts, in.look = &BaseLook(), in.layout = &ShippedLayout(), in.travel = &travel;
    in.archSolve = [](float W, float H, reticleview::Geometry& g) {
        reticleview::Size s;
        s.W = W, s.H = H, s.fit = 1;
        return reticleview::Solve(s, false, g);
    };
    m.given.W = 1920, m.given.H = 1080, m.travel.lineKind.Set(0);
    m.travel.view.fx.Set(900 / 1920.0f), m.travel.view.fy.Set(900 / 1080.0f), m.travel.view.cy.Set(0.5f);
    const auto build = [&](std::string& said) { // (the least of some frames, the camera a little on in each)
        Frame fr;
        double least = 1e12;
        for (int i = 0; i < 8; ++i)
        {
            m.travel.view.cx.Set(0.5f + 0.0001f * static_cast<float>(i)), m.given.t = 1 + i / 60.0;
            const long long from = flclock::CostTicks();
            CHECK(fr.Build(m, in, why));
            if (i > 1)
                least = std::min(least, static_cast<double>(flclock::CostUs(from, flclock::CostTicks())));
        }
        const ElementOut* e = fr.Find("navline");
        said = e && !e->drew.empty() ? e->drew[0] : "no line";
        return least;
    };
    std::string said;
    m.travel.line = NavLine();
    const double none = build(said);
    for (const bool cruise : {false, true})
        for (const float km : {3.0f, 10.0f, 30.0f, 60.0f, 100.0f})
        {
            float ship[3] = {60000, 0, 60000};
            const float goal[3] = {ship[0] + km * 15, km * 3, ship[2] - km * 1000};
            std::vector<space::Obstacle> bodies; // (beside the way, in the picture)
            for (int i = 0; i < 24; ++i)
            {
                space::Obstacle o;
                o.pos[0] = ship[0] + 3000 + 100.0f * static_cast<float>(i), o.pos[2] = ship[2] - km * 1000 * static_cast<float>(i + 1) / 25;
                o.radius = 300, o.id = 10u + static_cast<unsigned>(i), bodies.push_back(o);
            }
            navway::Track track;
            navway::Laid laid;
            navway::Seen seen;
            double t = 10, step = 0, see = 0, hide = 0;
            const int frames = 120;
            for (int i = -60; i < frames; ++i, t += 1 / 60.0)
            {
                navway::Ask ask;
                ask.ship.speed = 300, ask.ship.turnRate = 0.7f, ask.ship.radius = 10, ask.ship.now = cruise ? 300.0f : 0.0f;
                if (cruise) // (on its way, straying to one side: the path drifts back to it)
                    ship[2] -= 5, ship[0] += 0.5f;
                memcpy(ask.ship.pos, ship, sizeof ship), memcpy(ask.goal, goal, sizeof goal);
                navway::Begin b;
                b.from[0] = ship[0], b.from[1] = ship[1] + 13, b.from[2] = ship[2] + 42;
                const long long c0 = flclock::CostTicks();
                track.Step(ask, b, bodies, 1, t, laid);
                const long long c1 = flclock::CostTicks();
                laid = navway::Laid();
                if (track.order.id)
                    navway::Lay(track.order, laid);
                const navway::Cam cam = Behind(ship);
                std::vector<navway::Body> before;
                for (const space::Obstacle& o : bodies)
                {
                    float q[3];
                    navway::ToCam(cam, o.pos, q), before.push_back({q[0], q[1], q[2], o.radius, false});
                }
                const long long c2 = flclock::CostTicks();
                navway::See(track.shown, cam, kBank, seen);
                const long long c3 = flclock::CostTicks();
                int asks = 24;
                navway::Hide(seen, cam, before, [](const float*) { return false; }, asks);
                const long long c4 = flclock::CostTicks();
                if (i >= 0)
                    step += flclock::CostUs(c0, c1), see += flclock::CostUs(c2, c3), hide += flclock::CostUs(c3, c4);
            }
            m.travel.line = NavLine();
            for (const navway::Seen::P& p : seen.at)
            {
                NavPoint q;
                q.x.Set(p.at[0]), q.y.Set(p.at[1]), q.z.Set(p.at[2]), q.rx.Set(p.right[0]), q.ry.Set(p.right[1]), q.rz.Set(p.right[2]), q.bend.Set(p.bend);
                m.travel.line.points.push_back(q);
            }
            // (no point more than the way has, however the floats shake it that far off; the join by the ship bends: its own few)
            CHECK(seen.at.size() <= track.shown.size() + 60);
            Write(((cruise ? "cruise_" : "rest_") + std::to_string(static_cast<int>(km))).c_str(), seen);
            const double with = build(said);
            printf("  a line of %3.0f km, %s: route %zu points, line %zu, seen %zu; step %.0f us, see %.0f, hide %.0f; its block %.0f us (%s)\n", km, cruise ? "cruise" : "at rest", track.route.size(),
                   track.shown.size(), seen.at.size(), step / frames, see / frames, hide / frames, with - none, said.c_str());
        }
}
} // namespace

void Test_navway()
{
    // ---- the thinning: straight on, swinging, shaken by the floats, small enough to try every place
    struct
    {
        int n;
        float piece, swing, shake;
    } const ways[] = {{500, 133, 0, 0}, {500, 133, 0, 0.01f}, {300, 22, 0.3f, 0}, {500, 60, 0.05f, 0.01f}, {200, 8, 1.2f, 0}, {400, 20, 2.5f, 0.05f}, {2, 100, 0, 0}, {1, 100, 0, 0}};
    for (const auto& w : ways)
    {
        const std::vector<ThinPlace> v = Seen(w.n, w.piece, w.swing, w.shake);
        const std::vector<size_t> now = h2::Thinned(v, 0.25f, 1.6f), was = ByTrying(v, 0.25f, 1.6f);
        const float off = Farthest(v, now);
        if (now.size() > was.size() + was.size() / 20 + 1 || off > 0.2501f)
            printf("  %d pieces of %.0f m, swing %.2f: %zu places kept, %zu by trying; the farthest left out %.4f px off\n", w.n, w.piece, w.swing, now.size(), was.size(), off);
        CHECK(off <= 0.2501f);                                       // (the same line to the eye ...)
        CHECK(now.size() <= was.size() + was.size() / 20 + 1);       // (... and no heavier)
        CHECK(now.front() == 0 && now.back() == v.size() - 1);
        for (size_t k = 0; k + 1 < now.size(); ++k)
            CHECK(now[k] < now[k + 1]);
    }
    CHECK(h2::Thinned({}, 0.25f, 1.6f).empty() && h2::Thinned(Seen(0, 1, 0, 0), 0.25f, 1.6f).size() == 1);
    // ---- its work: each place looked at a time or two, however far the way runs (counted: no clock)
    for (const float swing : {0.0f, 0.05f})
    {
        size_t few = 0, many = 0;
        (void)h2::Thinned(Seen(1000, 100, swing, 0.004f), 0.25f, 1.6f, &few), (void)h2::Thinned(Seen(8000, 100, swing, 0.004f), 0.25f, 1.6f, &many);
        CHECK(few <= 2 * 1001 && many <= 2 * 8001);
    }
    // ---- 100 km straight, at the system's middle and 100 km off it, at rest and in cruise: no point more than the way has
    for (const float out : {0.0f, 100000.0f})
        for (const bool cruise : {false, true})
        {
            const float from[3] = {out, 0, out}, way[3] = {1500, 300, -100000};
            navway::Track track;
            const navway::Way line = LineOf(from, way, {}, track, 10, cruise);
            navway::Seen seen;
            navway::See(line, Behind(from), kBank, seen);
            if (seen.at.size() > line.size() + 60)
                printf("  %.0f km off, %s: %zu points seen of %zu\n", out / 1000, cruise ? "cruise" : "at rest", seen.at.size(), line.size());
            CHECK(line.size() > 100 && seen.at.size() <= line.size() + 60); // (the join by the ship bends: its own few)
        }
    // ---- ... and one round a planet, there too: its bend banks, and has the points its bank eases out on
    for (const float out : {0.0f, 100000.0f})
    {
        const float from[3] = {out, 0, out}, way[3] = {0, 0, -30000};
        space::Obstacle planet;
        planet.pos[0] = out + 300, planet.pos[1] = 0, planet.pos[2] = out - 15000, planet.radius = 2500, planet.id = 5;
        navway::Track track;
        const navway::Way line = LineOf(from, way, {planet}, track, 10, false);
        navway::Seen seen;
        navway::See(line, Behind(from), kBank, seen);
        float bend = 0, turn = 0;
        for (const navway::Seen::P& p : seen.at)
            bend = std::max(bend, p.bend), turn = std::max(turn, fabsf(p.at[0]));
        CHECK(turn > 2000 && bend > 0.1f);
        Write(out > 0 ? "planet_far" : "planet", seen);
    }
    // ---- on through a second waypoint: the way there sets out from the first one's end (a lane's last ring), never from elsewhere: the planet
    // off both legs stands on the straight way from the ship to the second
    {
        space::Obstacle planet;
        planet.pos[0] = 10000, planet.pos[1] = 0, planet.pos[2] = -10000, planet.radius = 2500, planet.id = 5;
        for (const bool lane : {true, false})
        {
            navway::Order o;
            o.id = 1, o.above = 11, o.bodies = std::make_shared<const std::vector<space::Obstacle>>(1, planet);
            o.ask.ship.speed = 300, o.ask.ship.turnRate = 0.9f, o.ask.ship.radius = 10;
            o.ask.goal[2] = -20000, o.ask.more = {20000, 0, -20500};
            if (lane)
                o.ask.rail = {0, 0, -20500};
            navway::Laid laid;
            navway::Lay(o, laid);
            const navway::Way& w = laid.route;
            float near2 = 1e30f;
            for (size_t i = 0; i < w.size(); ++i)
                near2 = std::min(near2, (w.at[3 * i] - 10000) * (w.at[3 * i] - 10000) + (w.at[3 * i + 2] + 10000) * (w.at[3 * i + 2] + 10000));
            CHECK(w.size() > 3 && sqrtf(near2) > 9900); // (it goes round nothing)
            CHECK(fabsf(w.at[w.at.size() - 3] - 20000) < 1 && fabsf(w.at[w.at.size() - 1] + 20500) < 1);
        }
    }
    Costs();
}
