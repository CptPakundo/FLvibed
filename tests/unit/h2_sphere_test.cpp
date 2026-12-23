// modules\hud\src\h2\h2_sphere.*, h2_spherefire.*, h2_threatmark.* (pure): the threat sphere in the flight HUD, on the bench's
// fight model with made-up threats and shots. Calm: nothing. Every threat has its mark where it truly is as the camera sees the
// ship (OW 1023 "shows all threats": no cap, none lost), two on one spot both drawn, apart, one of them in its place; a station is
// marked once it fires and for a while after, so no shot starts from nothing; what a mark says changes its drawing; a round is a
// bolt that ends on the ship's line, a miss dimmer (OW 10 Dec 20:39 "real shots"); a missile's arrowhead 3.4 % of the height
// (OW 1162), white while it homes, an outline when lost; nothing of it over a panel (OW 1659); the cockpit's globe; the still
// motion level beats and flashes nothing; a frame that says nothing new sends nothing.
#include "../../modules/hud/src/h2/h2_edges.h"
#include "../../modules/hud/src/h2/h2_frame.h"
#include "../../modules/hud/src/h2/h2_sphere.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/reticle_view.h"

#include "h2_layout_fixture.h"
#include "test.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace h2test
{
bool BoxFace(void*, int px, render::Raster& r);
}

namespace
{
constexpr float kRad = 3.14159265f / 180;
bool ArchSolve(float W, float H, reticleview::Geometry& g)
{
    reticleview::Size s;
    s.W = W, s.H = H, s.fit = 1;
    return reticleview::Solve(s, false, g);
}
void Put(h2::Vec3& v, float x, float y, float z) { v.x.Set(x), v.y.Set(y), v.z.Set(z); }
// `far` metres off its surface, at the ship's level, its nose ahead as ours
h2::ThreatBody Body(uint32_t id, float yaw, float far, bool ship = true)
{
    h2::ThreatBody b;
    b.id.Set(id), b.ship.Set(ship), b.hostile.Set(true), b.radius.Set(12.0f), b.reach.Set(500.0f);
    b.aims.Set(false), b.firing.Set(false), b.hits.Set(0);
    Put(b.pos, (far + 12) * std::sin(yaw * kRad), 0, (far + 12) * std::cos(yaw * kRad));
    Put(b.nose, 0, 0, 1), Put(b.up, 0, 1, 0);
    return b;
}
// from `yaw`, `off` metres away, coming at the ship's middle
h2::ThreatShot Shot(int serial, uint32_t owner, int kind, float yaw, float off)
{
    h2::ThreatShot s;
    s.serial.Set(serial), s.owner.Set(owner), s.kind.Set(kind), s.homing.Set(kind != h2::kShotRound);
    const float x = std::sin(yaw * kRad), z = std::cos(yaw * kRad), v = kind == h2::kShotRound ? 600.0f : 200.0f;
    Put(s.pos, off * x, 0, off * z), Put(s.vel, -v * x, 0, -v * z);
    s.speed.Set(v), s.hull.Set(40.0f), s.energy.Set(20.0f), s.first.Set(900.0f), s.age.Set(0.2f), s.left.Set(5.0f);
    s.tti.Set(off / v), s.forecast.Set(h2::kShotArrives);
    return s;
}
// a fight with `n` ships round the own ship, evenly, all at its level, seen from behind and well above; nothing else said
h2::Model Fight(int n, int W, int H)
{
    h2::Model m;
    FILE* f = nullptr;
    std::string text, err;
    if (!fopen_s(&f, (g_test.fixtures + "\\hud2core\\fight.txt").c_str(), "rb") && f)
    {
        char buf[4096];
        for (size_t k; (k = fread(buf, 1, sizeof buf, f)) > 0;)
            text.append(buf, k);
        fclose(f);
    }
    CHECK(h2text::Read(text, m, err));
    m.given.W = W, m.given.H = H;
    m.threats = h2::Threats();
    m.threats.radius.Set(14.0f);
    for (int i = 0; i < n; ++i)
        m.threats.bodies.push_back(Body(500u + i, 360.0f * i / std::max(1, n) - 170, 900));
    m.target.id.SetNone();
    m.aim.sx0.Set(0.40f), m.aim.sx1.Set(0.60f), m.aim.sy0.Set(0.36f), m.aim.sy1.Set(0.54f);
    m.aim.eyeYaw.Set(180.0f), m.aim.eyePitch.Set(60.0f), m.aim.eyeRoll.Set(0.0f);
    return m;
}
struct Place
{
    float x, y;
};
// a frame of its own with the sphere's look, and what it drew of it
struct Run
{
    h2::SphereLook look;
    h2::EdgesLook edges;
    h2::FontSource src;
    h2::FrameIn in;
    h2::Frame fr;
    const h2::ElementOut* e = nullptr;
    Run()
    {
        src.raster = h2test::BoxFace;
        in.fonts = &src, in.look = &h2::BaseLook(), in.archSolve = ArchSolve, in.edges = &edges, in.sphere = &look, in.layout = &ShippedLayout();
    }
    bool Go(const h2::Model& m)
    {
        std::string why;
        const bool ok = fr.Build(m, in, why);
        e = fr.Find("sphere");
        return ok && e && e->ok;
    }
    std::set<uint64_t> Keys() const
    {
        std::set<uint64_t> k;
        for (size_t i = 0; i < e->slotsUsed; ++i)
            k.insert(e->slots[i].key);
        return k;
    }
    // the threats' marks of `len` px or more: where the picture of each stands. (No pictures handed in: the stand-in, a shape of
    // inks alone, as large as a mark both ways - a line is long one way only - while nobody is in reach, a target or new; its
    // line lies over a dark one, which its ring on the ship's level, OW 1756 "a small ring on your own level", has not.)
    std::vector<Place> Marks(float len) const
    {
        const uint32_t dark = h2::BaseLook().dark & 0xFFFFFF;
        std::vector<Place> r;
        for (size_t i = 0; i < e->slotsUsed; ++i)
        {
            const h2::Slot& s = e->slots[i];
            const std::vector<h2::V>& ink = s.v.v[h2::kLInk];
            if (!s.posed || !(s.light > 0) || ink.empty() || s.v.Count() != ink.size() ||
                std::none_of(ink.begin(), ink.end(), [&](const h2::V& v) { return (v.col & 0xFFFFFF) == dark; }))
                continue;
            float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
            for (const h2::V& v : ink)
                x0 = std::min(x0, v.x), x1 = std::max(x1, v.x), y0 = std::min(y0, v.y), y1 = std::max(y1, v.y);
            if ((x1 - x0) * std::hypot(s.pose.xx, s.pose.yx) >= len && (y1 - y0) * std::hypot(s.pose.xy, s.pose.yy) >= 0.5f * len)
                r.push_back({s.pose.x0, s.pose.y0});
        }
        return r;
    }
    // the light of a round's bolts, each
    std::vector<float> Bolts() const
    {
        std::vector<float> r;
        for (size_t i = 0; i < e->slotsUsed; ++i)
            if (e->slots[i].posed && !e->slots[i].v.v[h2::kLLight].empty() && e->slots[i].v.v[h2::kLWords].empty()) // (a spark lies in the words')
                r.push_back(e->slots[i].light);
        return r;
    }
};
constexpr float kHeadOfH = 0.034f; // a missile's arrowhead, of the screen's height: the maintainer's number (OW 1162, 1171)
// where Fight's threats must be, worked out by hand from the picture, nothing asked of the code under test: the own ship's box
// is a fifth of the screen wide round (0.5, 0.45), the shell half its half width and 0.02 of the height round it, never under
// 0.1 of the height (SphereLook's own numbers, h2_sphere.h: Run draws with no row of sphere.tsv); the eye is straight behind and
// 60 degrees above, lifted by a third of the look's 35 (a third of the way from upright), so the ship's right is the screen's
// right and what lies ahead stands higher by the sine of 71.7; the near side a little larger (depth 0.15). A mark's middle lies
// on the line from the shell's middle through that point, beyond it by half its length
Place On(const h2::ThreatBody& b, float W, float H)
{
    const float r = std::max(0.1f * H, 0.05f * W + 0.02f * H), d = std::hypot(b.pos.x.v, b.pos.z.v), right = b.pos.x.v / d, ahead = b.pos.z.v / d;
    const float tall = std::sin(71.6667f * kRad), near = 1 / (1 + 0.15f * ahead * std::cos(71.6667f * kRad));
    return {0.5f * W + r * right * near, 0.45f * H - r * ahead * tall * near};
}
bool Marked(const std::vector<Place>& marks, const Place& p, float W, float H)
{
    const float cx = 0.5f * W, cy = 0.45f * H, n = std::hypot(p.x - cx, p.y - cy), x = (p.x - cx) / n, y = (p.y - cy) / n;
    for (const Place& m : marks)
    {
        const float out = (m.x - p.x) * x + (m.y - p.y) * y, off = std::fabs((m.x - p.x) * y - (m.y - p.y) * x);
        if (off < 1.5f && out > 0 && out < 0.05f * H)
            return true;
    }
    return false;
}
} // namespace

void Test_h2_sphere()
{
    const struct
    {
        int w, h;
    } kSizes[] = {{800, 600}, {1920, 1080}, {3840, 2160}};
    for (const auto& z : kSizes)
    {
        const float W = static_cast<float>(z.w), H = static_cast<float>(z.h);
        {
            Run calm;
            CHECK(calm.Go(Fight(0, z.w, z.h)) && !calm.e->shown);
        }
        // every threat's mark, in its place, never under its least length
        for (int n : {1, 4, 6})
        {
            const h2::Model m = Fight(n, z.w, z.h);
            Run r;
            CHECK(r.Go(m) && r.e->shown);
            const std::vector<Place> marks = r.Marks(0.5f * r.look.modelLeast * H);
            CHECK(static_cast<int>(marks.size()) == n);
            for (const h2::ThreatBody& b : m.threats.bodies)
            {
                const Place p = On(b, W, H);
                const bool there = Marked(marks, p, W, H);
                CHECK(there);
                if (!there)
                    fprintf(stderr, "h2_sphere: %d threats at %dx%d: no mark for id %u (%.1f, %.1f)\n", n, z.w, z.h, b.id.v, p.x, p.y);
            }
        }
        // a missile's arrowhead: white, over the marks, as long as the decision says; one that has lost us: its outline alone
        for (const bool homes : {true, false})
        {
            h2::Model m = Fight(1, z.w, z.h);
            Run without, with;
            CHECK(without.Go(m));
            h2::ThreatShot x = Shot(1, 500, h2::kShotMissile, 60, 800);
            x.homing.Set(homes);
            if (!homes)
                x.forecast.Set(h2::kShotGoesWide), x.tti.SetNone();
            m.threats.shots.push_back(x);
            CHECK(with.Go(m));
            const std::set<uint64_t> had = without.Keys();
            bool head = false;
            for (size_t i = 0; i < with.e->slotsUsed; ++i)
            {
                const h2::Slot& s = with.e->slots[i];
                const std::vector<h2::V>& v = s.v.v[h2::kLWords];
                if (had.count(s.key) || v.size() != 6) // (a filled arrowhead: two triangles)
                    continue;
                float lo = 1e9f, hi = -1e9f;
                for (const h2::V& c : v)
                    lo = std::min(lo, c.x), hi = std::max(hi, c.x);
                head = head || std::fabs((hi - lo) * std::hypot(s.pose.xx, s.pose.yx) - kHeadOfH * H) < 0.5f;
            }
            CHECK(head == homes);
        }
        // nothing of it over a panel: no bright corner inside an outline it was told of
        {
            h2::Model m = Fight(6, z.w, z.h);
            for (int i = 0; i < 6; ++i)
                m.threats.shots.push_back(Shot(i + 1, 500u + i, i % 2 ? h2::kShotMissile : h2::kShotRound, 60.0f * i - 170, 500));
            Run r;
            CHECK(r.Go(m));
            int over = 0;
            for (size_t i = 0; i < r.e->slotsUsed; ++i)
                for (int l : {h2::kLInk, h2::kLWords})
                    for (const h2::V& v : r.e->slots[i].Stood().v[l])
                        for (const h2::ElementOut::Other& o : r.e->others)
                            over += (v.col >> 24) && !o.circle && !o.mark && v.x > o.x0 && v.x < o.x1 && v.y > o.y0 && v.y < o.y1;
            CHECK(over == 0);
        }
    }
    // THE GLOBE IN THE TARGET LIST'S PANEL is a sphere (the lead, 22 Dec 2026: an oval read as squashed): twelve bearings and heights, each
    // worked out by hand on a true circle, nothing asked of the code but the circle it drew: the eye behind the ship and 25 degrees
    // over it, so on the screen a direction stands its x to the right and y cos 25 + z sin 25 up, 1 / (1 - 0.15 n) further out by n,
    // how far it leans to the eye. The mark lies on that line from the middle: outside the point by half its length, or, where the
    // ring comes near the panel's outline or its header, nearer the middle - never off the line, never out of the panel's upper part
    for (const auto& z : {std::pair<int, int>{3840, 2160}, {1920, 1080}, {1280, 1024}, {800, 600}})
    {
        const float H = static_cast<float>(z.second);
        const int ways[12][2] = {{0, 0}, {35, 20}, {80, -15}, {120, 45}, {165, 5}, {180, -40}, {-150, 0}, {-95, 30}, {-60, -50}, {-20, 70}, {10, -85}, {90, 88}};
        for (const auto& w : ways)
        {
            h2::Model m = Fight(1, z.first, z.second);
            m.given.situation = h2::kSitCombat;
            const float yaw = w[0] * kRad, pitch = w[1] * kRad, x = std::cos(pitch) * std::sin(yaw), y = std::sin(pitch), ahead = std::cos(pitch) * std::cos(yaw);
            Put(m.threats.bodies[0].pos, 900 * x, 900 * y, 900 * ahead);
            Run r;
            CHECK(r.Go(m) && r.e->shown && r.e->slotsUsed > 1 && h2::ScopeStands(*r.e));
            if (!r.e->shown || !h2::ScopeStands(*r.e))
                continue;
            const h2::Slot& ring = r.e->slots[0];
            float gx = 0, gy = 0;
            for (const h2::V& v : ring.v.v[h2::kLInk])
                gx = std::max(gx, std::fabs(v.x)), gy = std::max(gy, std::fabs(v.y));
            CHECK(std::fabs(gx - gy) < 0.01f * gx);
            const float up = y * std::cos(25 * kRad) + ahead * std::sin(25 * kRad), lean = y * std::sin(25 * kRad) - ahead * std::cos(25 * kRad), by = gx / (1 - 0.15f * lean);
            const float px = by * x, py = -by * up, n = std::max(1.0f, std::hypot(px, py));
            const std::vector<Place> marks = r.Marks(0.5f * r.look.modelPxG);
            CHECK(marks.size() == 1);
            if (marks.size() != 1)
                continue;
            const float mx = marks[0].x - ring.pose.x0, my = marks[0].y - ring.pose.y0, out = (mx * px + my * py) / n - n, off = std::fabs(mx * py - my * px) / n;
            const float len = std::max(18.0f, 0.030f / 0.120f * 0.07f * H) * 1.25f * 1.1f; // (its longest)
            const bool near = std::fabs(py) > 0.8f * gx || (z.second == 600 && std::fabs(px) > 0.8f * gx); // (the ring near an edge there; at 800x600 a mark is its least px, the sides near too)
            const bool there = (n > 2 ? off < 1.5f : true) && out < 0.6f * len && out > (near ? -1.2f * len : 0.0f);
            const h2::ElementOut* list = r.fr.Find("list");
            CHECK(there);
            CHECK(marks[0].x - 0.5f * len > list->x0 && marks[0].x + 0.5f * len < list->x1 && marks[0].y - 0.4f * len > list->y0);
            if (!there || w == ways[0])
                printf("  the globe at %dx%d: %d %d degrees: by hand %.1f %.1f, drawn %.1f %.1f (%.1f out, %.1f off the line), its ring %.1f\n", z.first, z.second, w[0], w[1], px, py, mx, my, out, off, gx);
        }
    }
    // ... A MARK WITH NO CLOSING READ LEAVES NO ROOM FOR ONE: straight over the ship at 1920x1080 it stands no nearer the middle than its own
    // size asks; one that starts closing makes the room by a glide, and has it back when it stops
    {
        h2::Model m = Fight(1, 1920, 1080);
        m.given.situation = h2::kSitCombat;
        Put(m.threats.bodies[0].pos, 0, 900, 10);
        h2::Contact c;
        c.id.Set(m.threats.bodies[0].id.v), c.closing.Set(0.0f);
        m.contacts.push_back(c);
        Run r;
        auto far = [&] {
            CHECK(r.Go(m) && r.e->shown && h2::ScopeStands(*r.e));
            const std::vector<Place> marks = r.Marks(0.5f * r.look.modelPxG);
            CHECK(marks.size() == 1);
            return marks.empty() ? 0.0f : r.e->slots[0].pose.y0 - marks[0].y;
        };
        const float alone = far();
        float last = alone, step = 0, closing = 0;
        for (int i = 0; i < 120; ++i)
        {
            m.contacts.back().closing.Set(i < 60 ? 200.0f : 0.0f), m.given.t += 1 / 60.0;
            const float now = far();
            step = std::max(step, std::fabs(now - last)), last = now;
            if (i == 59)
                closing = now;
        }
        const float len = 0.030f / 0.120f * 0.07f * 1080 * 1.25f; // (its length at most, by hand: the globe's own number, h2_sphere.h)
        printf("  a mark over the ship: %.1f px from the middle, %.1f while it closes, %.1f after; %.1f px a frame at most\n", alone, closing, last, step);
        CHECK(alone > closing + 5 && std::fabs(last - alone) < 1 && step < 0.25f * (alone - closing) + 0.5f);
        const h2::ElementOut* list = r.fr.Find("list");
        CHECK(r.e->slots[0].pose.y0 - alone - len < list->y0 + 0.5f * len + 10); // (its own room under the panel's top, no more)
    }
    // ... A MISSILE COMES NEARER FROM ITS FIRST MOMENT, from over and under the ship as from ahead and the side
    for (const auto& way : {std::pair<float, float>{0, 1}, {0, -1}, {1, 0}, {-0.7f, 0.7f}})
    {
        h2::Model m = Fight(1, 1920, 1080);
        m.given.situation = h2::kSitCombat;
        m.threats.shots.push_back(Shot(1, 500, h2::kShotMissile, 0, 900));
        Run r;
        float last = 1e9f;
        int still = 0;
        for (int i = 0; i < 40; ++i)
        {
            h2::ThreatShot& x = m.threats.shots[0];
            const float off = 900.0f - 20 * i;
            Put(x.pos, off * way.first, off * way.second, 0.01f * off), Put(x.vel, -200 * way.first, -200 * way.second, -2), x.tti.Set(off / 200);
            m.given.t += 0.1;
            CHECK(r.Go(m) && h2::ScopeStands(*r.e));
            float n = -1;
            for (size_t s = 0; s < r.e->slotsUsed; ++s) // (its head: two triangles in the words' layer)
                if (r.e->slots[s].v.v[h2::kLWords].size() == 6 && r.e->slots[s].posed)
                    n = std::hypot(r.e->slots[s].pose.x0 - r.e->slots[0].pose.x0, r.e->slots[s].pose.y0 - r.e->slots[0].pose.y0);
            CHECK(n >= 0);
            still += n > last - 0.2f, last = n;
        }
        if (still)
            printf("  a missile from %.1f, %.1f: %d of 40 frames no nearer\n", way.first, way.second, still);
        CHECK(still == 0);
    }
    const float W = 1920, H = 1080;
    const h2::Model plain = Fight(1, 1920, 1080);
    Run quiet;
    CHECK(quiet.Go(plain));
    const float least = 0.5f * quiet.look.modelLeast * H;
    // two on one spot: both drawn, one in its place, the other aside
    {
        h2::Model m = Fight(2, 1920, 1080);
        m.threats.bodies[1].pos = m.threats.bodies[0].pos;
        Run two;
        CHECK(two.Go(m));
        const std::vector<Place> marks = two.Marks(least);
        CHECK(marks.size() == 2 && Marked(marks, On(m.threats.bodies[0], W, H), W, H));
        CHECK(marks.size() == 2 && std::hypot(marks[0].x - marks[1].x, marks[0].y - marks[1].y) > least);
    }
    // a station: no mark while it does nothing; marked once a round of its own comes, and for a while after; then gone
    {
        h2::Model m = Fight(1, 1920, 1080);
        m.threats.bodies.push_back(Body(700, 60, 900, false));
        Run r;
        CHECK(r.Go(m) && r.Marks(least).size() == 1);
        auto until = [&](double secs) {
            const double to = m.given.t + secs;
            while (m.given.t < to)
            {
                m.given.t += 0.1;
                CHECK(r.Go(m));
            }
            return r.Marks(least).size();
        };
        m.threats.shots.push_back(Shot(1, 700, h2::kShotRound, 60, 800));
        CHECK(until(h2::kNewcomerS + 0.5) == 2); // (a new hostile's flash is over)
        m.threats.shots.clear();
        CHECK(until(r.look.quiet - 0.5) == 2);
        CHECK(until(1) == 1);
    }
    // a round is a bolt; one that will miss is dimmer; one whose end is told leaves no bolt
    {
        h2::Model hit = plain, miss = plain;
        hit.threats.shots.push_back(Shot(1, 500, h2::kShotRound, -170, 500));
        miss.threats.shots = hit.threats.shots;
        miss.threats.shots[0].forecast.Set(h2::kShotGoesWide);
        Run a, b;
        CHECK(a.Go(hit) && b.Go(miss));
        CHECK(a.Bolts().size() == 1 && b.Bolts().size() == 1 && b.Bolts()[0] < 0.5f * a.Bolts()[0]);
        hit.given.t += 1 / 60.0, hit.threats.shots[0].end.Set(h2::kShotHit), hit.threats.shots[0].since.Set(0.0f);
        Put(hit.threats.shots[0].pos, 0, 0, -14);
        CHECK(a.Go(hit) && a.Bolts().empty());
    }
    // each thing a mark says changes what is drawn (in its gun reach, the target, it aims its nose at us, it hits, it fires)
    {
        h2::Model says[5] = {plain, plain, plain, plain, plain};
        says[0].threats.bodies[0] = Body(500, -170, 400), says[1].target.id = plain.threats.bodies[0].id;
        Put(says[2].threats.bodies[0].nose, std::sin(10 * kRad), 0, std::cos(10 * kRad));
        says[3].threats.bodies[0].hits.Set(1);
        says[4].threats.shots.push_back(Shot(1, 500, h2::kShotRound, -170, 500));
        std::set<std::set<uint64_t>> all{quiet.Keys()};
        for (const h2::Model& m : says)
        {
            Run r;
            CHECK(r.Go(m));
            all.insert(r.Keys());
        }
        CHECK(all.size() == 6);
    }
    // a frame that says nothing new sends nothing of it
    {
        Run r;
        CHECK(r.Go(plain) && r.Go(plain));
        size_t sent = 0;
        for (size_t i = 0; i < r.e->slotsUsed; ++i)
            sent += r.e->slots[i].Sent();
        CHECK(sent == 0);
    }
    // the clock back (a load): nothing of before is left - what is drawn then is what a fresh sphere draws, each light in its range
    {
        h2::Model m = Fight(2, 1920, 1080);
        m.given.t = 100;
        m.threats.bodies[0].hits.Set(1);
        m.threats.shots.push_back(Shot(1, 501, h2::kShotMissile, 60, 400));
        Run r, fresh;
        CHECK(r.Go(m));
        m.given.t += 1 / 60.0;
        CHECK(r.Go(m));
        m.given.t = 20, m.threats.bodies[0].hits.Set(0);
        CHECK(r.Go(m) && fresh.Go(m));
        bool same = fresh.e->slotsUsed > 0 && r.e->slotsUsed == fresh.e->slotsUsed;
        for (size_t i = 0; same && i < r.e->slotsUsed; ++i)
            same = r.e->slots[i].key == fresh.e->slots[i].key && r.e->slots[i].light == fresh.e->slots[i].light && r.e->slots[i].light >= 0;
        CHECK(same);
    }
    // motion still: a hit and a missile stand, their lights do not move
    {
        h2::Model m = plain;
        m.given.motion = 2;
        m.threats.bodies[0].hits.Set(1);
        m.threats.shots.push_back(Shot(1, 500, h2::kShotMissile, 60, 200));
        Run r;
        CHECK(r.Go(m));
        std::vector<float> lights;
        for (size_t i = 0; i < r.e->slotsUsed; ++i)
            lights.push_back(r.e->slots[i].light);
        bool still = true;
        for (int f = 0; f < 12; ++f)
        {
            m.given.t += 1 / 60.0;
            CHECK(r.Go(m));
            for (size_t i = 0; i < lights.size() && i < r.e->slotsUsed; ++i)
                still = still && r.e->slots[i].light == lights[i];
        }
        CHECK(still);
    }
    // the cockpit (no ship on the screen): the globe over the arch's crown, its marks on it
    {
        h2::Model m = plain;
        m.given.view = h2::kViewCockpit;
        m.aim.sx0.SetNone(), m.aim.sy0.SetNone(), m.aim.sx1.SetNone(), m.aim.sy1.SetNone();
        Run r;
        CHECK(r.Go(m) && r.e->shown && r.Marks(0.5f * r.look.modelPxG).size() == 1);
        float lo = 1e9f, hi = -1e9f;
        for (size_t i = 0; i < r.e->slotsUsed; ++i)
            for (const h2::V& v : r.e->slots[i].Stood().v[h2::kLDim])
                lo = std::min(lo, v.x), hi = std::max(hi, v.x);
        CHECK(hi - lo >= 2 * r.look.globeR * H); // (its disc)
    }
    // the hoops in the world (h2_game.cpp WorldPass): a frame paints them, the next frame's world pass poses them
    // with each point's depth round the ship's middle - the near half nearer, the far half farther (OW 1894 "Yes, hull hides
    // it"); nothing for a frame that does not follow one with hoops, nor for a camera inside the shell
    {
        const h2::Model m = Fight(4, 1920, 1080);
        Run r;
        r.look.levelA = 0.3f, r.look.levelInA = 0.2f;
        r.in.frameNo = 5;
        CHECK(r.Go(m) && r.e->shown);
        h2::ElementOut* e = nullptr;
        for (h2::ElementOut& x : r.fr.els)
            if (&x == r.e)
                e = &x;
        CHECK(e != nullptr);
        if (e)
        {
            h2::WorldView v;
            v.depth = 100, v.sx = 1700, v.view = {0, -0.866f, 0.5f}, v.p10 = 1.0006f, v.p14 = -3.0018f; // (near 3 m, far 5 km)
            std::vector<h2::V> out;
            const char* why = "";
            CHECK(!h2::SphereWorld(*e, r.look, m.aim, v, 7, out, why) && out.empty()); // (frame 6 painted none)
            CHECK(h2::SphereWorld(*e, r.look, m.aim, v, 6, out, why) && !out.empty() && out.size() % 3 == 0);
            const float mid = v.p10 + v.p14 / v.depth;
            float lo = 2, hi = -1;
            for (const h2::V& q : out)
                lo = std::min(lo, q.z), hi = std::max(hi, q.z);
            CHECK(lo > 0 && lo < mid && hi > mid && hi < 1);
            h2::WorldView inside = v;
            inside.sx = 1; // (the shell's radius beyond the camera's depth)
            CHECK(!h2::SphereWorld(*e, r.look, m.aim, inside, 6, out, why) && out.empty());
        }
    }
}
