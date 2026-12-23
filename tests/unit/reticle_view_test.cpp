// modules\hud\src\reticle_view.* (pure): the holographic reticle's arch builder at round 19l (tag proto-arch-19l). Its solve
// against the game's readbacks of that look (lane halo, scratch\arch_v18\raw: r18.txt / edge.txt / row.txt / r19f.txt of the
// round-19h grabs r1080_g19hf_t_fwd60, r1024_g19h_boost_full312 and r1280_g19h_boost_full312 - the geometry did not change
// from 19h to 19l, only the break; 19l's own grabs r*_g19lc_m_19l_10 read the same crown and move in f19g.txt / r19f.txt):
// the crown's raise and the cells' thickness, the ship circle, each band's cells, where they meet the bottom edge, the inner
// meter, the rim, the row's move at 1024x768 and 1280x800; the text measures are the game's at each screen (the readbacks'
// cap / slot / label / word and the drawn boxes), handed in as the game's kit would. Then the break's timing (f19g's
// brk19k / brk19l: the flash red first at 6 a second, the fade held 0.25 s and gone at 1.0 s, the bursts put in the fade
// at the break), no strikes at the break (the maintainer on 19n), the break's bursts laid round the arch (proto-arch-19m
// brk19m: their arcs concentric with it), a shield battery's supercharge (proto-arch-19p: the front's run, the surge's
// envelope and its 1.2 s settle, the band held back to the front, a down shield filling from 0 after the shield is up,
// no use / no gain / HUD motion drawing nothing) and the frame rules: nothing under the bottom edge but the
// break's arc, the same inputs give the same list, a settled state equals a long run, the calm fade leaves nothing, no
// shield still draws the arch, the hull unknown draws nothing.
#include "../../modules/hud/src/reticle_view.h"
#include "../../modules/hud/src/hud2_state_io.h"

#include "test.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
// the game's text measures at one screen (at the label size; scaled by size)
struct Screen
{
    float lab, cap, slotK, labCapK, w100, boost0, boostT, cruiseT, unitW;
};
const Screen* g_screen = nullptr;
float StubWidth(const std::wstring& s, float size, float track)
{
    const Screen& c = *g_screen;
    const float k = size / c.lab;
    if (s.size() == 1 && s[0] >= L'0' && s[0] <= L'9')
        return c.slotK * size;
    if (s == L"100%")
        return c.w100 * k;
    if (s == L"BOOST")
        return (track > 0 ? c.boostT : c.boost0) * k;
    if (s == L"CRUISE")
        return c.cruiseT * k;
    if (s == L"m/s")
        return c.unitW * k;
    return 0.56f * size * static_cast<float>(s.size()) * (1 + track);
}
bool StubInk(const std::wstring& s, float size, float& t, float& b)
{
    const float h = (s == L"0123456789" ? g_screen->cap : g_screen->labCapK) * size;
    t = -h / 2, b = h / 2;
    return true;
}
reticlemodel::Model Flying(float shield, float hull)
{
    reticlemodel::Model m;
    m.flying = true, m.shield = shield, m.hull = hull, m.shieldUp = true, m.power = 0.8f, m.speed = 80, m.throttle = 0.6f;
    return m;
}
bool SameList(const reticleview::List& a, const reticleview::List& b)
{
    auto same = [](const std::vector<holo::Vtx>& x, const std::vector<holo::Vtx>& y) {
        return x.size() == y.size() && (x.empty() || memcmp(x.data(), y.data(), x.size() * sizeof(holo::Vtx)) == 0);
    };
    if (!same(a.dark, b.dark) || !same(a.light, b.light) || !same(a.over, b.over) || a.texts.size() != b.texts.size())
        return false;
    for (size_t i = 0; i < a.texts.size(); ++i)
        if (a.texts[i].s != b.texts[i].s || a.texts[i].x != b.texts[i].x || a.texts[i].y != b.texts[i].y || a.texts[i].argb != b.texts[i].argb)
            return false;
    return true;
}
// what the prototype read in the game at one screen
struct Read
{
    float W, H, fit;
    Screen text;
    float add, crownY, sz, szOld, hubY, keep, startS, startH, startM, wS, wH, cellS, cellH;
    int nS, nH, nM;
    float meterPx, ycen, rHullIn, rimX, sXIn, sXOut, sIn, sOut, hXIn, hXOut, hIn, hOut, meterLow, rOuter, endInX, endInY;
    float shift, need, clrD, clrU, clrW;
};
} // namespace

void Test_reticle_view()
{
    reticleview::Metrics mt;
    mt.width = StubWidth, mt.ink = StubInk, mt.unit = L"m/s";
    // the readbacks (r18 / edge / row / r19f); the measures: cap, slot, label from r18; the widths so the label run (r18's
    // word_w), the moved run (the BOOST 100% | 100% box) and the unit (its box) are the drawn ones
    const Read reads[] = {
        {1920, 1080, 1.0f, {25.92f, 0.771f, 0.457f, 0.75f, 42.2f, 58.0f, 61.22f, 60.0f, 37.0f},
         4.37f, 955.80f, 32.40f, 27.00f, 989.82f, 38.34f, 0.0339f, 0.0312f, 0.0312f, 24.30f, 21.06f, 31.27f, 28.62f, 10, 9, 4,
         20.33f, 1655.80f, 638.98f, 1357.3f, 1293.8f, 1340.0f, 0.354f, 1.609f, 1236.0f, 1281.8f, 0.268f, 1.688f, 1039.7f, 700.0f, 1064.0f, 1048.5f,
         0, 0, 999, 999, 999},
        {1024, 768, 0.717999f, {18.43f, 0.750f, 0.458f, 14.55f / 18.43f, 30.0f, 41.86f, 44.4f, 47.32f, 25.2f},
         15.36f, 683.10f, 23.04f, 17.25f, 707.29f, 27.26f, 0.0576f, 0.0824f, 0.1027f, 12.41f, 10.75f, 16.37f, 13.53f, 10, 10, 5,
         8.56f, 953.73f, 239.48f, 708.4f, 683.6f, 701.5f, 0.597f, 1.380f, 662.6f, 679.1f, 0.520f, 1.453f, 730.5f, 270.6f, 577.6f, 740.4f,
         28, 27.63f, 7.04f, 5.39f, 5.39f},
        {1280, 800, 0.726514f, {19.20f, 0.750f, 0.464f, 14.84f / 19.20f, 31.26f, 50.944f, 52.4f, 53.92f, 26.1f},
         16.00f, 711.04f, 24.00f, 18.07f, 736.24f, 28.40f, 0.0569f, 0.0807f, 0.1001f, 13.08f, 11.33f, 17.24f, 14.26f, 10, 10, 5,
         9.06f, 997.70f, 253.83f, 847.1f, 820.9f, 839.8f, 0.593f, 1.383f, 798.6f, 816.1f, 0.515f, 1.457f, 760.8f, 286.7f, 709.0f, 771.1f,
         36, 34.29f, 5.88f, 6.06f, 6.06f},
    };
    for (const Read& r : reads)
    {
        g_screen = &r.text;
        reticleview::Size size{r.W, r.H, r.fit, &mt};
        reticleview::Geometry g;
        // (at 1280x800 the game drew the move it held at that screen from an earlier solve, 36 px - room19g_hold: the move
        // kept while it still passes; a fresh solve there moves 35, the least whole move over its need 34.29)
        if (r.H == 800)
        {
            reticleview::Geometry fresh;
            CHECK(reticleview::Solve(size, false, fresh));
            CHECK(fresh.crown.moveOk && fresh.crown.rowShift == 35);
            CHECK_NEAR(fresh.crown.need, r.need, 0.02f);
        }
        CHECK(reticleview::Solve(size, false, g, r.H == 800 ? 36.0f : 0.0f));
        const reticleview::Crown& c = g.crown;
        CHECK(c.ok);
        CHECK_NEAR(c.T, 1.5f, 1e-4f);
        CHECK_NEAR(c.add, r.add, 0.01f);
        CHECK_NEAR(c.szOld, r.szOld, 0.01f);
        CHECK_NEAR(c.sz, r.sz, 0.01f);
        CHECK_NEAR(g.crownY, r.crownY, 0.02f);
        CHECK_NEAR(g.cy, r.ycen, 0.02f);
        CHECK_NEAR(g.R - g.inn, r.rHullIn, 0.02f);
        CHECK_NEAR(g.rOuter, r.rOuter, 0.06f);
        CHECK_NEAR(g.hubY, r.hubY, 0.02f);
        CHECK_NEAR(g.keep, r.keep, 0.01f);
        CHECK_NEAR(g.hubR, 0.0315f * r.H, 1e-3f);
        CHECK_NEAR(g.shield.width, r.wS, 0.01f);
        CHECK_NEAR(g.hull.width, r.wH, 0.01f);
        CHECK(g.shield.cells == r.nS);
        CHECK(g.hull.cells == r.nH);
        CHECK(g.meterN == r.nM);
        CHECK_NEAR(g.shield.edge.start, r.startS, 1e-4f);
        CHECK_NEAR(g.hull.edge.start, r.startH, 1e-4f);
        CHECK_NEAR(g.meterA0, r.startM, 1e-4f);
        CHECK_NEAR(g.shield.cellPx, r.cellS, 0.01f);
        CHECK_NEAR(g.hull.cellPx, r.cellH, 0.01f);
        CHECK_NEAR(g.meterPx, r.meterPx, 0.01f);
        CHECK_NEAR(g.rimX, r.rimX, 0.06f);
        CHECK_NEAR(g.shield.xIn, r.sXIn, 0.06f);
        CHECK_NEAR(g.shield.xOut, r.sXOut, 0.06f);
        CHECK_NEAR(g.hull.xIn, r.hXIn, 0.06f);
        CHECK_NEAR(g.hull.xOut, r.hXOut, 0.06f);
        CHECK_NEAR(g.shield.edge.lastIn, r.sIn, 1e-3f);
        CHECK_NEAR(g.shield.edge.lastOut, r.sOut, 1e-3f);
        CHECK_NEAR(g.hull.edge.lastIn, r.hIn, 1e-3f);
        CHECK_NEAR(g.hull.edge.lastOut, r.hOut, 1e-3f);
        CHECK_NEAR(g.meterLow, r.meterLow, 0.06f);
        CHECK_NEAR(g.cx + g.meterEndX, r.endInX, 0.06f);
        CHECK_NEAR(g.meterEndY, r.endInY, 0.06f);
        CHECK_NEAR(c.rowShift, r.shift, 1e-3f);
        if (r.shift > 0)
        {
            CHECK(c.moveOk);
            CHECK_NEAR(c.need, r.need, 0.02f);
            CHECK_NEAR(c.clrD, r.clrD, 0.02f);
            CHECK_NEAR(c.clrU, r.clrU, 0.02f);
            CHECK_NEAR(c.clrW, r.clrW, 0.02f);
        }
        if (g_test.verbose)
            printf("  reticle_view %gx%g: add %.2f crown %.2f sz %.2f hub %.2f n %d/%d/%d shift %.0f need %.2f clr %.2f %.2f %.2f\n", r.W, r.H, c.add,
                   g.crownY, c.sz, g.hubY, g.shield.cells, g.hull.cells, g.meterN, c.rowShift, c.need, c.clrD, c.clrU, c.clrW);
        // a frame at rest (the stat readback: each band's lit area equal to its value; nothing under the bottom edge)
        reticleview::State st;
        reticleview::Out out;
        const reticlemodel::Model m = Flying(1.0f, 1.0f);
        reticleview::Settle(st, m, {1, false, 0}, {5});
        reticleview::Build(m, nullptr, size, {1, false, 0}, {5}, 1, st, out);
        CHECK(out.drawn && !out.list.dark.empty() && !out.list.light.empty());
        CHECK_NEAR(out.areaS, 1.0f, 1e-4f);
        CHECK_NEAR(out.areaH, 1.0f, 1e-4f);
        float lowest = 0;
        for (const std::vector<holo::Vtx>* v : {&out.list.dark, &out.list.light})
            for (const holo::Vtx& q : *v)
                lowest = std::max(lowest, q.y);
        CHECK(lowest <= g.edgeY + 1e-3f);
        int digits = 0;
        for (const reticleview::Text& t : out.list.texts)
            digits += strcmp(t.tag, "reticle.speed") == 0 ? 1 : 0;
        CHECK(digits == 2); // (80: two digits on the four fixed places)
    }
    g_screen = &reads[0].text;
    // ---- each band's lit area at a value: the value (proto86 stat area_s / area_h)
    {
        reticleview::State st;
        reticleview::Out out;
        const reticlemodel::Model m = Flying(0.37f, 0.62f);
        const reticleview::Size size{1920, 1080, 1, &mt};
        reticleview::Settle(st, m, {}, {5});
        reticleview::Build(m, nullptr, size, {}, {5}, 1, st, out);
        CHECK_NEAR(out.areaS, 0.37f, 2e-3f);
        CHECK_NEAR(out.areaH, 0.62f, 2e-3f);
    }

    // ---- the break's timing (f19g at the tag: k_hz 6; l_len 1.0, l_hold 0.25, l_pow 1)
    {
        using reticleview::BreakAt;
        CHECK_NEAR(BreakAt(0.0f, 0).env, 1.0f, 1e-6f);
        CHECK_NEAR(BreakAt(0.25f, 0).env, 1.0f, 1e-6f);
        CHECK_NEAR(BreakAt(0.625f, 0).env, 0.5f, 1e-4f);
        CHECK_NEAR(BreakAt(0.95f, 0).env, 0.0667f, 1e-3f);
        CHECK(BreakAt(1.0f, 0).env == 0 && BreakAt(-0.01f, 0).env == 0);
        CHECK_NEAR(BreakAt(0.0f, 0).flash, 1.0f, 1e-6f); // (red first)
        CHECK(BreakAt(0.05f, 0).flash < 0.01f);           // (blue in the beat's lull)
        CHECK(BreakAt(1.0f / 6 + 0.001f, 0).flash > 0.99f); // (red again a sixth of a second on)
        CHECK(BreakAt(0.2f, 1).flash < 0); // (skin_motion: no flash)
        // the one hit curve (hit_share.h at the tag = holo_look.h HitK): the least 0.45, full from 10.5625 %
        CHECK_NEAR(holofx::HitStrength(0), 0.45f, 1e-6f);
        CHECK_NEAR(holofx::HitStrength(holofx::HitShare(0.02f, 0)), 0.35f + 2 * sqrtf(0.02f), 1e-5f);
        CHECK_NEAR(holofx::HitStrength(0.105625f), 1.0f, 1e-5f);
        CHECK_NEAR(holofx::HitStrength(holofx::HitShare(0.30f, 0)), holofx::HitStrength(holofx::HitShare(0, 0.30f)), 1e-6f);
        CHECK(holofx::HitShare(-1, NAN) == 0);
    }
    // ---- the break in frames: three 6 % hits from 16 % 0.2 s apart, the last one takes the shield down
    {
        const reticleview::Size size{1920, 1080, 1, &mt};
        reticleview::State st;
        reticleview::Out out;
        reticlemodel::Model m = Flying(0.16f, 1.0f);
        reticleview::Settle(st, m, {}, {10});
        double brk = -1;
        size_t overAtRest = 0;
        float farAtRest = 0, farInBreak = 0;
        bool hotSeen = false, hotGone = true, burstSeen = false;
        size_t lightAtRest = 0;
        // (the farthest point of the `over` list from the arch's centre: the strikes ran from the rim to the screen's edges)
        auto farthest = [](const std::vector<holo::Vtx>& v, const reticleview::Geometry& g) {
            float d = 0;
            for (const holo::Vtx& q : v)
                d = std::max(d, hypotf(q.x - g.cx, q.y - g.cy));
            return d;
        };
        for (int i = 1; i <= 120; ++i)
        {
            const double now = 10 + i / 60.0;
            if (i == 12)
                m.shield = 0.10f;
            if (i == 24)
                m.shield = 0.04f;
            if (i == 36)
                m.shield = 0.0f, m.shieldUp = false, brk = now;
            reticleview::Build(m, nullptr, size, {}, {now}, 1, st, out);
            if (i == 35)
                overAtRest = out.list.over.size(), farAtRest = farthest(out.list.over, st.geo), lightAtRest = out.list.light.size();
            if (brk >= 0)
            {
                const float age = static_cast<float>(now - brk);
                CHECK_NEAR(out.brkAge, age, 1e-4f);
                // the hot arch for two pictures, then nothing more over the arch than at rest: no strikes
                if (age < 1.5f / 60 && out.list.over.size() > overAtRest)
                    hotSeen = true;
                if (age >= 2.5f / 60)
                {
                    farInBreak = std::max(farInBreak, farthest(out.list.over, st.geo));
                    hotGone = hotGone && out.list.over.size() <= overAtRest;
                }
                if (age > 0.2f && age < 0.5f && out.list.light.size() > lightAtRest + 1000)
                    burstSeen = true; // (the bursts' arcs: 16 x 3 quads a picture)
            }
        }
        CHECK(hotSeen && hotGone && burstSeen);
        CHECK(farAtRest > 0 && farInBreak <= farAtRest + 1e-3f);
        CHECK(st.marked == 5 && st.finalOwn == 1); // (the waves, the two hits still fizzling, the final hit's own)
        CHECK_NEAR(out.areaS, 0.0f, 1e-6f);        // (shield down: the stat readback's area_s 0)
        CHECK_NEAR(out.areaH, 1.0f, 1e-4f);
    }
    // ---- the burst cell's frame (the next round's piece): on the cell, its axes unit length
    {
        reticleview::Geometry g;
        CHECK(reticleview::Solve({1920, 1080, 1, &mt}, false, g));
        const reticleview::CellQuad f = reticleview::BurstCell(g.shield.st[1].data(), reticleview::kPer, 3, g.shield.off - g.shield.width / 2,
                                                               g.shield.off + g.shield.width / 2, 1, 0, 0, 0, 1e9f, 1);
        CHECK(f.ok);
        CHECK_NEAR(f.ax * f.ax + f.ay * f.ay, 1.0f, 1e-4f);
        CHECK_NEAR(f.hw, 1.45f * g.shield.width / 2, 1e-3f);
    }
    // ---- the break's burst laid round the arch (19m): every arc of every echo concentric with the arch - its points at one
    // depth at one distance from the arch's centre, the circle through its ends and middle centred there (the curvature's
    // centre: 19l's straight axes have none) - its inner side on the band's free edge, the echoes running outward, nothing
    // under the floor, and a picture the floor would cut moved round toward the crown or not drawn
    for (const float W : {1920.0f, 1024.0f})
    {
        const float H = W == 1920 ? 1080.0f : 768.0f;
        reticleview::Geometry g;
        CHECK(reticleview::Solve({W, H, W == 1920 ? 1.0f : 0.717999f, &mt}, false, g));
        const holo::Station* s1 = g.shield.st[1].data();
        const float o0 = g.shield.off - g.shield.width / 2, o1 = g.shield.off + g.shield.width / 2;
        int drawn = 0, moved = 0;
        for (int i = 0; i < g.shield.cells; ++i)
            for (const float fly : {0.0f, 6.0f})
            {
                const reticleview::CellArc c = reticleview::BurstArc(s1, reticleview::kPer, i, o0, o1, g.cx, g.cy, 1.8f, fly, 0, g.edgeY, 1.9f);
                const holo::Station& m = s1[i * reticleview::kPer + reticleview::kPer / 2];
                const float mx = m.x + m.nx * g.shield.off, my = m.y + m.ny * g.shield.off, th0 = atan2f(mx - g.cx, g.cy - my);
                CHECK(fabsf(c.th) <= fabsf(th0) + 1e-5f && c.th * th0 >= 0); // (only ever toward the crown)
                if (!c.ok)
                    continue;
                ++drawn, moved += fabsf(c.th - th0) > 1e-4f ? 1 : 0;
                const float rEdge = hypotf(m.x + m.nx * o1 - g.cx, m.y + m.ny * o1 - g.cy);
                CHECK(c.so == 1.0f);                                     // (the shield band's free side is outward)
                CHECK_NEAR(c.Mid(1) - c.hw, rEdge + c.out, 1e-2f);       // (its inner side on the free edge, thrown out)
                CHECK_NEAR(c.out, 5 * fly, 1e-4f);
                float lastIn = -1;
                for (const float gr : {1.0f, 1.4f, 1.9f})
                {
                    const float in = c.Mid(gr) - c.hw * gr;
                    CHECK(in > lastIn); // (each echo further out: rings running outward, not nested)
                    lastIn = in;
                    for (const float w : {-1.0f, -0.5f, 0.5f, 1.0f})
                    {
                        const float want = c.Mid(gr) + w * c.hw * gr;
                        for (int k = 0; k <= 16; ++k)
                        {
                            float x, y;
                            c.At(gr, -1 + k / 8.0f, w, x, y);
                            CHECK_NEAR(hypotf(x - g.cx, y - g.cy), want, 1e-2f);
                            CHECK(y <= g.edgeY + 1e-3f);
                        }
                        // the circle through its two ends and its middle: centred on the arch's centre (radius = want)
                        float fx[3], fy[3];
                        c.At(gr, -1, w, fx[0], fy[0]), c.At(gr, 0, w, fx[1], fy[1]), c.At(gr, 1, w, fx[2], fy[2]);
                        // (relative to the middle point, in double: the circumcentre of a short arc is a soft number)
                        const double ax = fx[0] - fx[1], ay = fy[0] - fy[1], bx = fx[2] - fx[1], by = fy[2] - fy[1];
                        const double d = 2 * (ax * by - ay * bx);
                        CHECK(fabs(d) > 1e-3);
                        const double a2 = ax * ax + ay * ay, b2 = bx * bx + by * by;
                        const double ux = fx[1] + (by * a2 - ay * b2) / d, uy = fy[1] + (ax * b2 - bx * a2) / d;
                        CHECK(hypot(ux - g.cx, uy - g.cy) < 0.03 * want);
                    }
                }
            }
        CHECK(drawn >= g.shield.cells); // (the crown's cells always fit)
        CHECK(moved >= 1);              // (the end cells moved toward the crown by the floor)
    }

    // ---- a shield battery's supercharge (19o + 19p, tag proto-arch-19p: brk19o_len 0.5, brk19p 1 = K 1.35, brk19p_settle
    // 1.2): its timing as numbers
    {
        using reticleview::ChargeAt;
        using reticleview::ChargeRun;
        CHECK_NEAR(ChargeRun(0.30f, 0.80f), 0.5f, 1e-6f);  // (half a meter: 0.5 s)
        CHECK_NEAR(ChargeRun(0.50f, 0.55f), 0.2f, 1e-6f);  // (0.4 x at least)
        CHECK_NEAR(ChargeRun(0.0f, 1.0f), 0.75f, 1e-6f);   // (1.5 x at most)
        CHECK_NEAR(ChargeRun(NAN, 0.5f), 0.2f, 1e-6f);     // (not a number: the least)
        const float run = 0.5f;
        CHECK_NEAR(ChargeAt(0, run, 0.3f, 0.8f).front, 0.3f, 1e-6f);
        CHECK_NEAR(ChargeAt(0.25f, run, 0.3f, 0.8f).front, 0.3f + 0.5f * 0.75f, 1e-5f); // (eased out: 1 - (1 - x)^2)
        CHECK_NEAR(ChargeAt(run, run, 0.3f, 0.8f).front, 0.8f, 1e-6f);
        CHECK_NEAR(ChargeAt(0.9f, run, 0.3f, 0.8f).front, 0.8f, 1e-6f);
        const reticleview::ChargeTime c0 = ChargeAt(0, run, 0.3f, 0.8f);
        CHECK_NEAR(c0.k, 1.35f, 1e-6f);
        CHECK_NEAR(c0.settle, 1.2f, 1e-6f);
        // the surge: up from 0, a strike 1.3 at 0.05 .. 0.06 s, 1 by 0.25 s and held while the front runs, then three damped
        // pulses out over the settle (u = 0.2 a trough, 0.4 a crest), none from run + 1.2 s
        CHECK(c0.surge == 0);
        CHECK_NEAR(ChargeAt(0.055f, run, 0.3f, 0.8f).surge, 1.3f, 1e-5f);
        CHECK_NEAR(ChargeAt(0.25f, run, 0.3f, 0.8f).surge, 1.0f, 1e-5f);
        CHECK_NEAR(ChargeAt(0.45f, run, 0.3f, 0.8f).surge, 1.0f, 1e-5f);
        CHECK_NEAR(ChargeAt(run + 0.2f * 1.2f, run, 0.3f, 0.8f).surge, 0.64f * 0.4f, 1e-4f);
        CHECK_NEAR(ChargeAt(run + 0.4f * 1.2f, run, 0.3f, 0.8f).surge, 0.36f, 1e-4f);
        CHECK(ChargeAt(run + 1.19f, run, 0.3f, 0.8f).surge > 0);
        CHECK(ChargeAt(run + 1.2f, run, 0.3f, 0.8f).surge == 0 && ChargeAt(-0.01f, run, 0.3f, 0.8f).surge == 0);
        // the discharges' light: half up at 0.02 s, held, out over 0.75 x the run
        CHECK_NEAR(ChargeAt(0.02f, run, 0.3f, 0.8f).crackle, 0.5f, 1e-5f);
        CHECK_NEAR(ChargeAt(run, run, 0.3f, 0.8f).crackle, 1.0f, 1e-6f);
        CHECK_NEAR(ChargeAt(run + 0.5f * 0.375f, run, 0.3f, 0.8f).crackle, 0.5f * 0.75f, 1e-5f); // ((1 - u) (1 - u / 2) at u 0.5)
        CHECK(ChargeAt(run + 0.375f, run, 0.3f, 0.8f).crackle == 0);
        // the recharge blue of the plain band (no look): round 16's rule at rise_tail 3 against the band as drawn
        // (a blue the rule kept, hue 206 .. 230, not its fail-closed default - which is the same colour here, so `kept` says it)
        const uint32_t blue = reticleview::ChargeBlue(nullptr);
        const holofx::Glow18 g18 = holofx::RechargeGlow18(holofx::DrawnBand16(holo::Mix(0x000000, 0x060614, 0.39f), hud2kit::kShield,
                                                                              holo::Mix(hud2kit::kShield, 0xFFFFFF, holo::Look().rimWhite)));
        if (g_test.verbose)
            printf("  reticle_view supercharge blue (no look) %06X: kept %d, hue %.0f sat %.2f\n", blue, g18.kept, g18.hue, g18.sat);
        CHECK(blue == g18.rgb && g18.kept > 0);
        CHECK(blue == 0x99D3FFu);
    }
    // ---- the supercharge in frames: a battery from 30 % to 80 % (its use on the rise's frame, as reticle_rules.h pairs it)
    {
        const reticleview::Size size{1920, 1080, 1, &mt};
        // (each frame's readbacks and its lists' hash, not the lists: 150 frames of them would be hundreds of MB)
        struct Frame
        {
            float chargeAge, chargeFront, surge, areaS, chargeFrom, chargeTo, far;
            int chargeDrawn;
            bool chargeDown;
            size_t over;
            uint64_t hash;
        };
        auto hashList = [](const reticleview::List& l) {
            uint64_t h = 1469598103934665603ull;
            auto eat = [&](const void* p, size_t n) {
                for (size_t i = 0; i < n; ++i)
                    h = (h ^ static_cast<const unsigned char*>(p)[i]) * 1099511628211ull;
            };
            for (const std::vector<holo::Vtx>* v : {&l.dark, &l.light, &l.over})
            {
                const size_t n = v->size();
                eat(&n, sizeof n);
                if (n)
                    eat(v->data(), n * sizeof(holo::Vtx));
            }
            for (const reticleview::Text& t : l.texts)
                eat(t.s.data(), t.s.size() * sizeof(wchar_t)), eat(&t.x, sizeof t.x), eat(&t.y, sizeof t.y), eat(&t.argb, sizeof t.argb);
            return h;
        };
        auto run = [&](reticlemodel::Model base, int motion, int useKind, float useFrom, float useTo, bool pair) {
            std::vector<Frame> fr;
            reticleview::State st;
            reticleview::Out out;
            reticleview::Settle(st, base, {0, false, motion}, {20});
            reticlemodel::Model m = base;
            for (int i = 1; i <= 150; ++i)
            {
                m.nUses = 0;
                if (i == 10)
                {
                    m.shield = useTo;
                    if (pair)
                        m.uses[0].kind = useKind, m.uses[0].from = useFrom, m.uses[0].to = useTo, m.nUses = 1;
                }
                reticleview::Build(m, nullptr, size, {0, false, motion}, {20 + i / 60.0}, 1, st, out);
                float far = 0;
                for (const holo::Vtx& q : out.list.over)
                    far = std::max(far, hypotf(q.x - st.geo.cx, q.y - st.geo.cy));
                fr.push_back({out.chargeAge, out.chargeFront, out.surge, out.areaS, out.chargeFrom, out.chargeTo, far, out.chargeDrawn, out.chargeDown,
                              out.list.over.size(), hashList(out.list)});
            }
            return fr;
        };
        const std::vector<Frame> o = run(Flying(0.30f, 1.0f), 0, 0, 0.30f, 0.80f, true);
        const std::vector<Frame> bare = run(Flying(0.30f, 1.0f), 0, 0, 0.30f, 0.80f, false); // (the same rise, no use)
        // o[k] is frame k + 1; the use on frame 10 (o[9]), age (k - 9) / 60
        bool frontOk = true, surgeOk = true, areaOk = true, drawnOk = true, overOk = true;
        float lastFront = 0, peak = 0;
        int lastRunFrame = -1, firstAfter = -1, lastSurge = -1;
        for (size_t k = 9; k < o.size(); ++k)
        {
            const float age = (k - 9) / 60.0f;
            const reticleview::ChargeTime c = reticleview::ChargeAt(age, 0.5f, 0.30f, 0.80f);
            CHECK_NEAR(o[k].chargeAge, age, 1e-4f);
            if (o[k].chargeFront >= 0)
            {
                frontOk = frontOk && o[k].chargeFront >= lastFront && fabsf(o[k].chargeFront - c.front) < 1e-4f;
                areaOk = areaOk && fabsf(o[k].areaS - c.front) < 2e-3f; // (the band lit only up to the front)
                lastFront = o[k].chargeFront, lastRunFrame = static_cast<int>(k);
            }
            else if (firstAfter < 0)
                firstAfter = static_cast<int>(k);
            if (o[k].chargeFront < 0)
                areaOk = areaOk && fabsf(o[k].areaS - 0.80f) < 2e-3f;
            surgeOk = surgeOk && fabsf(o[k].surge - c.surge * 1.35f) < 1e-4f;
            peak = std::max(peak, o[k].surge);
            if (o[k].surge > 0)
            {
                lastSurge = static_cast<int>(k);
                if (o[k].surge > 0.01f) // (drawn over the arch: more than the same rise without it; its last whisper drops out)
                    overOk = overOk && o[k].over > bare[k].over;
            }
            if (age > 0.02f && age < 0.5f)
                drawnOk = drawnOk && o[k].chargeDrawn > 0;
        }
        CHECK(frontOk);
        CHECK(areaOk);
        CHECK(surgeOk);
        CHECK(drawnOk);
        CHECK(overOk);
        // (the front runs 0.5 s: its last frame 29 or 30 frames after the use - the clock's float at the boundary - the next
        // one past it; the surge's last 0.5 + 1.2 s after, within a frame)
        CHECK(lastRunFrame - 9 >= 29 && lastRunFrame - 9 <= 30 && firstAfter == lastRunFrame + 1);
        CHECK(lastSurge - 9 >= 101 && lastSurge - 9 <= 102);
        CHECK_NEAR(peak, 1.3f * 1.35f, 0.02f);
        CHECK(!o[9].chargeDown && o[9].chargeFrom == 0.30f && o[9].chargeTo == 0.80f);
        // before the use and after it is gone: the arch exactly as the same rise drew without a use (the restore's ice on the
        // rim is round 17's, in both)
        CHECK(o[8].hash == bare[8].hash);
        CHECK(o.back().surge == 0 && o.back().chargeDrawn == 0 && o.back().hash == bare.back().hash);
        // the supercharge's light stays near the shield band: the halo, the rims, the discharges and the waves (out to
        // 0.095 H, their glow 8 px) within the band's outer edge + 0.095 H + 9 px of the arch's centre
        {
            reticleview::Geometry g;
            CHECK(reticleview::Solve(size, false, g));
            float far = 0, farBare = 0;
            for (size_t k = 9; k < o.size(); ++k)
                far = std::max(far, o[k].far), farBare = std::max(farBare, bare[k].far);
            CHECK(far <= std::max(farBare, g.shield.edge.rOut + 0.095f * 1080 + 9) + 1e-2f);
            if (g_test.verbose)
                printf("  reticle_view supercharge: farthest %.1f px from the centre (bare %.1f, band's outer edge %.1f)\n", far, farBare, g.shield.edge.rOut);
        }
        // the same inputs give the same list through the supercharge
        {
            const std::vector<Frame> o2 = run(Flying(0.30f, 1.0f), 0, 0, 0.30f, 0.80f, true);
            bool same = o2.size() == o.size();
            for (size_t k = 0; same && k < o.size(); ++k)
                same = o[k].hash == o2[k].hash;
            CHECK(same);
        }
        // fails closed: the rise alone (no use paired: a press that used nothing, a count unknown), a nanobot's use, a use
        // that gains nothing or loses, and HUD motion 1 / 2 draw no supercharge - every frame the list of the same values
        // with no use (the band at the new value at once)
        struct Case
        {
            int motion, kind;
            float from, to;
            bool pair;
        };
        for (const Case& cs : {Case{0, 0, 0.30f, 0.80f, false}, Case{0, 1, 0.30f, 0.80f, true}, Case{0, 0, 0.80f, 0.80f, true}, Case{0, 0, 0.80f, 0.30f, true},
                               Case{1, 0, 0.30f, 0.80f, true}, Case{2, 0, 0.30f, 0.80f, true}})
        {
            const std::vector<Frame> q = run(Flying(0.30f, 1.0f), cs.motion, cs.kind, cs.from, cs.to, cs.pair);
            const std::vector<Frame> ref = run(Flying(0.30f, 1.0f), cs.motion, 0, cs.from, cs.to, false);
            bool none = q.size() == ref.size();
            for (size_t k = 0; none && k < q.size(); ++k)
                none = q[k].surge == 0 && q[k].chargeFront < 0 && q[k].chargeDrawn == 0 && q[k].chargeAge > 90 && q[k].hash == ref[k].hash;
            CHECK(none);
            CHECK_NEAR(q[9].areaS, cs.to > 0.5f ? 0.80f : 0.30f, 2e-3f);
        }
    }
    // ---- a battery on a DOWN shield: its offline points (18 %) not shown, so it fills from 0; its clock waits for the shield
    // up (4 frames later here, as one take of g19p1), 2 s at most
    {
        const reticleview::Size size{1920, 1080, 1, &mt};
        for (const int upAt : {14, 10 + 180})
        {
            reticleview::State st;
            reticleview::Out out;
            reticlemodel::Model m = Flying(0.18f, 1.0f);
            m.shieldUp = false;
            reticleview::Settle(st, m, {}, {30});
            bool waitOk = true, upOk = false;
            for (int i = 1; i <= upAt + 30; ++i)
            {
                m.nUses = 0;
                if (i == 10)
                    m.shield = 1.0f, m.uses[0].kind = 0, m.uses[0].from = 0.18f, m.uses[0].to = 1.0f, m.nUses = 1;
                m.shieldUp = i >= upAt;
                reticleview::Build(m, nullptr, size, {}, {30 + i / 60.0}, 1, st, out);
                if (i >= 10 && i < upAt) // (waiting: nothing of it drawn, its clock held, the band empty)
                    waitOk = waitOk && out.surge == 0 && out.chargeDrawn == 0 && out.areaS == 0 && (st.chargeWait >= 2.0f || out.chargeAge == 0);
                if (i == 10)
                    CHECK(out.chargeDown && out.chargeFrom == 0 && out.chargeTo == 1.0f);
                if (i == upAt + 1)
                {
                    if (upAt == 14) // (up: the front from 0, two frames into its 0.75 s run - 1 x the share gained / 0.5, at most 1.5 x)
                    {
                        CHECK_NEAR(out.chargeRun, 0.75f, 1e-6f);
                        CHECK_NEAR(out.chargeAge, 2 / 60.0f, 1e-4f);
                        CHECK_NEAR(out.areaS, reticleview::ChargeAt(2 / 60.0f, 0.75f, 0, 1).front, 2e-3f);
                        upOk = out.surge > 0 && out.chargeDrawn > 0;
                    }
                    else // (3 s down: the wait ended at 2 s, the run went on unseen - the band full at once)
                    {
                        CHECK(st.chargeWait >= 2.0f && st.chargeWait < 2.0f + 1.5f / 60);
                        CHECK_NEAR(out.chargeAge, 1.0f + 2 / 60.0f, 2 / 60.0f);
                        CHECK(out.chargeFront < 0);
                        CHECK_NEAR(out.areaS, 1.0f, 2e-3f);
                        upOk = true;
                    }
                }
            }
            CHECK(waitOk && upOk);
        }
    }

    // ---- the same inputs give the same list; time is an input
    {
        reticleview::State a, b;
        reticleview::Out oa, ob;
        const reticlemodel::Model m = Flying(0.63f, 0.41f);
        for (int i = 0; i < 30; ++i)
        {
            reticleview::Build(m, nullptr, {1920, 1080, 1, &mt}, {}, {i / 60.0}, 1, a, oa);
            reticleview::Build(m, nullptr, {1920, 1080, 1, &mt}, {}, {i / 60.0}, 1, b, ob);
        }
        CHECK(oa.drawn && SameList(oa.list, ob.list));
    }
    // ---- a settled state draws what a long run of frames reaches
    {
        g_screen = &reads[2].text;
        const reticlemodel::Model m = Flying(0.55f, 0.18f);
        const reticleview::Size size{1280, 800, 0.726514f, &mt};
        reticleview::State run, settled;
        reticleview::Out o1, o2;
        for (int i = 0; i <= 600; ++i)
            reticleview::Build(m, nullptr, size, {}, {i / 60.0}, 1, run, o1);
        reticleview::Settle(settled, m, {}, {599 / 60.0});
        reticleview::Build(m, nullptr, size, {}, {600 / 60.0}, 1, settled, o2);
        CHECK(o1.drawn && SameList(o1.list, o2.list));
        g_screen = &reads[0].text;
    }
    // ---- fails closed: calm fade, hull unknown, a screen too small; no shield still draws the arch (no shield band)
    {
        reticleview::State st;
        reticleview::Out out;
        reticlemodel::Model m = Flying(0.5f, 0.5f);
        reticleview::Settle(st, m, {}, {1});
        reticleview::Build(m, nullptr, {1920, 1080, 1, &mt}, {}, {1}, 0, st, out);
        CHECK(!out.drawn && out.list.dark.empty() && out.list.texts.empty());
        m.hull = -1;
        reticleview::Build(m, nullptr, {1920, 1080, 1, &mt}, {}, {1.1}, 1, st, out);
        CHECK(!out.drawn);
        m = Flying(-1, 0.7f);
        reticleview::State s2;
        reticleview::Settle(s2, m, {}, {1});
        reticleview::Build(m, nullptr, {1920, 1080, 1, &mt}, {}, {1}, 1, s2, out);
        CHECK(out.drawn && !out.list.light.empty());
        bool shieldText = false;
        for (const reticleview::Text& t : out.list.texts)
            shieldText |= strcmp(t.tag, "reticle.shield") == 0;
        CHECK(!shieldText);
        reticleview::Build(m, nullptr, {80, 60, 1, &mt}, {}, {1.1}, 1, s2, out);
        CHECK(!out.drawn);
        // no text measures: the solve's defaults, no move (fails closed)
        reticleview::Geometry g;
        CHECK(reticleview::Solve({1024, 768, 0.717999f, nullptr}, false, g));
        CHECK(g.crown.rowShift == 0 && !g.crown.moveAsked);
    }
    // ---- the state as a record holds it (hud2_state_io.h, U-D): the geometry by its key and the move it was solved with,
    // solved again at the next Build, which then draws what the state never written draws, byte for byte. At 1280x800 the
    // held move (36) is not what a fresh solve takes (35): the read state is solved with its own geo_move even after
    // move_prefer moved on (here set to 0), so a solve with move_prefer would show
    {
        g_screen = &reads[2].text;
        const reticleview::Size size{1280, 800, 0.726514f, &mt};
        reticlemodel::Model m = Flying(0.55f, 0.82f);
        reticleview::State st;
        reticleview::Out out;
        st.movePrefer = 36;
        for (int i = 0; i < 20; ++i)
            reticleview::Build(m, nullptr, size, {}, {100 + i / 60.0}, 1, st, out);
        CHECK(out.drawn && st.geoSet && st.geoMove == 36 && st.geo.crown.rowShift == 36 && !reticleview::Owed(st));
        st.movePrefer = 0;
        const std::string text = hud2state::WriteAs(st);
        CHECK(text.find("\"geo_move\": 36") != std::string::npos && text.find("\"geo_w\": 1280") != std::string::npos &&
              text.find("\"geo\"") == std::string::npos);
        auto back = std::make_unique<reticleview::State>();
        std::string why;
        CHECK(hud2state::ReadAs(text, *back, &why) && hud2state::WriteAs(*back) == text);
        CHECK(reticleview::Owed(*back) && back->geo.W == 1280 && back->geo.fit == 0.726514f && back->geo.shield.st[0].empty());
        m = Flying(0.31f, 0.82f); // (a hit on the next frame: the read state must step as the kept one does)
        reticleview::Out o1, o2;
        reticleview::Build(m, nullptr, size, {}, {100 + 20 / 60.0}, 1, st, o1);
        reticleview::Build(m, nullptr, size, {}, {100 + 20 / 60.0}, 1, *back, o2);
        CHECK(o1.drawn && o2.drawn && SameList(o1.list, o2.list) && !reticleview::Owed(*back));
        CHECK(back->geo.crown.rowShift == 36 && back->geoMove == 36 && hud2state::WriteAs(*back) == hud2state::WriteAs(st));
        // a state no record touched is never owed, nor one whose solve failed (its `why`)
        reticleview::State none;
        reticleview::Build(m, nullptr, {1280, 800, 0.01f, &mt}, {}, {1}, 1, none, o1);
        CHECK(!reticleview::Owed(reticleview::State()) && none.geoSet && !none.geo.ok && !none.geo.why.empty() && !reticleview::Owed(none));
        g_screen = &reads[0].text;
    }
    // ---- the pattern pictures (Settings::pictures, the bench's): off, none and the three lists as without; on with a look
    // whose shield has a tile that lights, the still grain (that tile) and the three lists unchanged at rest; a hit's bursts
    // carry the tile in place of their plain stand-in; no look, no tile or a tile that lights nothing: none (fails closed)
    {
        reticlelook::Look look;
        look.shield.ok = true, look.shield.tone = 0x40A0FF, look.shield.pattern = 0, look.shield.tile = 0;
        reticlelook::Tile tile;
        tile.w = tile.h = 8, tile.argb.assign(64, 0);
        for (size_t i = 0; i < tile.argb.size(); i += 3)
            tile.argb[i] = 0xFFFFFFFFu;
        look.tiles.push_back(tile);
        const reticleview::Size size{1920, 1080, 1, &mt};
        auto run = [&](const reticlelook::Look* lk, bool pics, bool hit, reticleview::Out& out) {
            reticleview::State st;
            reticlemodel::Model m = Flying(0.8f, 1.0f);
            reticleview::Settings set;
            set.pictures = pics;
            reticleview::Settle(st, m, set, {5});
            for (int i = 1; i <= 20; ++i)
            {
                if (hit && i == 10)
                    m.shield = 0.6f;
                reticleview::Build(m, lk, size, set, {5 + i / 60.0}, 1, st, out);
            }
        };
        reticleview::Out off, on, none, hitOff, hitOn;
        run(&look, false, false, off), run(&look, true, false, on);
        CHECK(off.drawn && off.list.pictures.empty());
        // (two entries of the tile: [0] the still grain's with its mask gain, [1] the bursts', empty at rest)
        CHECK(on.list.pictures.size() == 2 && on.list.pictures[0].tile == 0 && on.list.pictures[0].tris.size() >= 6 &&
              on.list.pictures[0].tris.size() % 3 == 0 && on.list.pictures[0].gain >= 1 && on.list.pictures[1].tile == 0 &&
              on.list.pictures[1].tris.empty() && on.list.pictures[1].gain == 1);
        CHECK(SameList(off.list, on.list));
        run(nullptr, true, false, none);
        CHECK(none.drawn && none.list.pictures.empty());
        look.shield.tile = -1, run(&look, true, false, none);
        CHECK(none.list.pictures.empty());
        look.shield.tile = 0, look.tiles[0].argb.assign(64, 0), run(&look, true, false, none);
        CHECK(none.list.pictures.empty());
        look.tiles[0] = tile;
        run(&look, false, true, hitOff), run(&look, true, true, hitOn);
        CHECK(hitOn.list.light.size() < hitOff.list.light.size()); // (the bursts' stand-in left out of `light`)
        CHECK(hitOn.list.dark.size() == hitOff.list.dark.size() && hitOn.list.over.size() == hitOff.list.over.size());
        CHECK(hitOn.list.pictures.size() == 2 && !hitOn.list.pictures[1].tris.empty() && hitOn.list.pictures[1].tris.size() % 3 == 0);
        // a look's toned shield rims clear what lies under them and glow inward, laid over the fill (a lit step: four dark
        // pieces - two rim lines, two glows - and the glows' two of light); no look: none; a look's picture is laid over
        // (its clear), a full mask dimmed
        reticleview::Out plain;
        run(nullptr, false, false, plain);
        const size_t moreDark = off.list.dark.size() - plain.list.dark.size(), moreLight = off.list.light.size() - plain.list.light.size();
        CHECK(off.list.dark.size() > plain.list.dark.size() && moreDark % 24 == 0 && moreLight * 2 == moreDark);
        CHECK(off.list.over.size() == plain.list.over.size());
        CHECK(on.list.pictures[0].clear > 0 && on.list.pictures[0].clear <= 1);
        look.tiles[0].argb.assign(64, 0xFFFFFFFFu), run(&look, true, false, none); // (a mask that lights its whole square)
        CHECK(none.list.pictures.size() == 2 && !none.list.pictures[0].tris.empty() && !on.list.pictures[0].tris.empty() &&
              (none.list.pictures[0].tris[0].col >> 24) < (on.list.pictures[0].tris[0].col >> 24));
        look.tiles[0] = tile;
    }
    {
        // the rim under fire by the hits' strength (OW 4 Dec 19:37): weak hits cool faster, strong ones slower; a weak hit
        // in a strong hit's fade never shortens it; a hit after the rim is calm again starts from its own strength
        using reticleview::RimHeatAt;
        using reticleview::RimStrength;
        CHECK(RimStrength(0.001f) == 0 && RimStrength(0.2f) == 1 && RimStrength(0.01f) < RimStrength(0.05f));
        CHECK(RimHeatAt(0.4f, 0) == 1 && RimHeatAt(2.0f, 0) == 0 && RimHeatAt(1.4f, 1) == 1 &&RimHeatAt(5.5f, 1) == 0);
        CHECK(RimHeatAt(1.2f, 0) < RimHeatAt(1.2f, 0.5f) && RimHeatAt(3.0f, 0.5f) < RimHeatAt(3.0f, 1) && RimHeatAt(-1, 0) == 1);
        reticleview::State rs;
        reticleview::RimHit(rs, 10, 0.003f), rs.hitS = 10;
        const float weak = rs.rimK;
        reticleview::RimHit(rs, 10.5, 0.15f), rs.hitS = 10.5;
        const float strong = rs.rimK;
        reticleview::RimHit(rs, 11, 0.003f), rs.hitS = 11;
        CHECK(weak < 0.1f && strong == 1 && rs.rimK == 1);
        reticleview::RimHit(rs, 30, 0.003f), rs.hitS = 30; // (calm long since: its own strength again)
        CHECK(fabsf(rs.rimK - weak) < 1e-6f);
        reticleview::RimHit(rs, 31, 0), reticleview::RimHit(rs, 31, NAN);
        CHECK(fabsf(rs.rimK - weak) < 1e-6f && rs.hitS == 30);
        // the recent loss, not the fight's peak: a strong hit, then chip damage every 1.5 s for 20 s, cools as chip damage
        reticleview::State chip;
        reticleview::RimHit(chip, 100, 0.15f), chip.hitS = 100;
        for (int i = 1; i <= 13; ++i)
            reticleview::RimHit(chip, 100 + 1.5 * i, 0.003f), chip.hitS = 100 + 1.5 * i;
        CHECK(chip.rimK < 0.3f);
        // ... and a weak hit in a strong hit's fade never makes the rim cooler at any later moment than it would have been
        int cooler = 0;
        for (float s : {0.05f, 0.15f, 0.4f})
            for (float w : {0.0025f, 0.003f, 0.01f})
                for (int ti = 1; ti < 60; ++ti)
                {
                    const float t = 0.1f * ti;
                    reticleview::State a;
                    reticleview::RimHit(a, 0, s), a.hitS = 0;
                    const float kStrong = a.rimK;
                    reticleview::RimHit(a, t, w), a.hitS = t;
                    for (int ui = 0; ui < 120; ++ui)
                    {
                        const float u = t + 0.05f * ui;
                        cooler += RimHeatAt(u - t, a.rimK) + 1e-4f < RimHeatAt(u, kStrong);
                    }
                }
        CHECK(cooler == 0);
    }
}
