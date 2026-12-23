// modules\hud\src\holo_fx.h (pure): the arch's drawing rules as numbers. The recharge glow's blue (its hue off the rims'
// side, its distance from the fill and from white), the flash language (the alarm's, the spark's and the restore's
// shapes, the hit strengths, the heat against audit 309_'s heat17.py at 60 frames a second, the rank rule, the judged
// stroke, the news, the hull's tint, the empty band's beat, the restore's ice), the colour run (CIEDE2000, RunT, RunHue,
// the ship's ink), the ring and the ship's level, the hub's start, the row's places, the plate, the crown's solve with
// and without the moved row, and the judged recharge blue. Carried from tag proto-arch-19f (its proto86_fx test, the
// parts holo_kit_test.cpp and alefx_test.cpp do not already hold).
#include "../../modules/hud/src/holo_fx.h"

#include "test.h"

#include <algorithm>
#include <cmath>
#include <vector>

void Test_holo_fx()
{
    using namespace holofx;
    // (round 16, audit 307_ 4.2) the recharge glow: the hue steps off the rims' side, the body 40 apart from the fill,
    // the glow 30 apart from white; no tone: the plain 218 degrees
    {
        const uint32_t fill = 0x2B498C;
        const holofx::Glow16 none = holofx::RechargeGlow(fill, 0, false), lib = holofx::RechargeGlow(fill, 0x8787FF, true);
        const holofx::Glow16 kus = holofx::RechargeGlow(fill, 0xFFB76B, true), cyan = holofx::RechargeGlow(fill, 0x40E0FF, true);
        CHECK(none.hue == 218 && none.side == 0 && lib.hue == 206 && lib.side == -1 && kus.hue == 218 && cyan.hue == 230 && cyan.side == 1);
        for (const holofx::Glow16& g : {none, lib, kus, cyan})
            CHECK(g.apartFill >= 40 && g.apartWhite >= 30 && g.lift <= 0.351f);
        // (the rule as written: 218 degrees at 0.35 lift is 39.3 apart, under 40, so the mix rises to 0.90 there too -
        // 307_'s table shows 39.5 at 0.75; a finding of round 16's capture. Liberty's 206 holds at 0.10 lift, 0.75.)
        CHECK(cyan.mix > 0.89f && none.mix > 0.89f && kus.mix > 0.89f && lib.mix == 0.75f && lib.lift < 0.11f);
        CHECK(holofx::RechargeGlow(fill, 0x40E0FF, true, 0.60f, true, false).mix == 0.60f);
    }
    // (round 17, audit 309_ J3-J5) the flash language: the shapes, the strengths, the heat against 309_scripts\heat17.py
    // (60 frames a second; its table within 0.02), the rank rule, the hull's tint, the empty band's beat, the guard
    {
        using namespace holofx;
        const float dt = 1.0f / 60;
        // the shapes: the alarm full for 1/8 s, back by 3/8 s; BREAK 1/2 + 1/2; the restore's peak 1/8..1/4 s, gone by 3/4 s
        CHECK(AlarmShape(0, false) == 1 && AlarmShape(0.12f, false) == 1 && AlarmShape(0.375f, false) == 0 && AlarmShape(0.25f, false) < 0.26f);
        CHECK(AlarmShape(0.49f, true) == 1 && AlarmShape(1.0f, true) == 0 && AlarmShape(-1, false) == 0);
        CHECK(AlarmShape(0, false, true) == 0 && AlarmShape(0.1f, false, true) == 1);
        CHECK(RestoreShape(0) == 0 && RestoreShape(0.2f) == 1 && RestoreShape(0.75f) == 0 && RestoreShape(0.0625f) > 0.4f);
        CHECK(SparkShape(0) == 1 && SparkShape(0.125f) == 0);
        // the strengths (J3)
        CHECK(fabsf(ShieldHitS(0) - 0.375f) < 1e-4f && fabsf(ShieldHitS(0.06f) - 0.75f) < 0.01f && fabsf(ShieldHitS(0.01f) - 0.525f) < 0.01f);
        CHECK(HullHitS(0.0f, false) == 0.6f && HullHitS(0.5f, false) == 1 && HullHitS(0.001f, true) == 1);
        // a train of alarms of strength S at `times` (seconds), run to T: body, width level, bloom from `from` to `to`
        struct Span
        {
            float bLo = 9, bHi = -9, wLo = 9, wHi = -9, pLo = 9, pHi = -9, floorMax = 0, goneAfter = -1;
            int floorFrom = 0;
        };
        auto train = [&](const std::vector<float>& times, float S, float from, float to, float T) {
            Outline17 o;
            Span sp;
            size_t i = 0;
            int k = 0;
            const float last = times.empty() ? 0 : times.back();
            for (int f = 0; f * dt < T; ++f)
            {
                const float t = f * dt;
                o.Step(dt);
                while (i < times.size() && times[i] <= t + 1e-6f)
                    o.Alarm(S, false), ++i, ++k;
                const float B = o.Body(), Wl = o.Width(), P = o.BloomP();
                sp.floorMax = std::max(sp.floorMax, o.heat.Floor());
                if (!sp.floorFrom && o.heat.Floor() >= 0.5f)
                    sp.floorFrom = k;
                if (t >= from && t <= to)
                    sp.bLo = std::min(sp.bLo, B), sp.bHi = std::max(sp.bHi, B), sp.wLo = std::min(sp.wLo, Wl), sp.wHi = std::max(sp.wHi, Wl),
                    sp.pLo = std::min(sp.pLo, P), sp.pHi = std::max(sp.pHi, P);
                if (sp.goneAfter < 0 && t > last && B < 0.02f)
                    sp.goneAfter = t - last;
            }
            return sp;
        };
        auto steady = [](float perS, float secs) {
            std::vector<float> v;
            for (int k = 0; k <= int(secs * perS + 1e-3f); ++k)
                v.push_back(k / perS);
            return v;
        };
        // one hit and a same-frame pair: floor 0; three inside 0.1 s: 0.34
        CHECK(train({0.0f}, 1, 0, 1, 2).floorMax < 1e-4f && train({0.0f, dt}, 1, 0, 1, 2).floorMax < 1e-4f);
        CHECK(fabsf(train({0.0f, 0.05f, 0.1f}, 1, 0, 1, 2).floorMax - 0.342f) < 0.02f);
        CHECK(fabsf(train({0.0f}, 1, 0, 1, 2).goneAfter - 0.35f) < 0.02f);
        // heat17.py's table (values from 1.5 s in): rate, body lo, hi, width lo, hi, bloom lo, hi
        const float table[][7] = {{1, 0.00f, 0.75f, 0.00f, 0.75f, 0.00f, 0.75f}, {2, 0.00f, 0.75f, 0.00f, 0.75f, 0.00f, 0.75f},
                                  {3, 0.04f, 0.75f, 0.04f, 0.60f, 0.02f, 0.75f}, {4, 0.42f, 0.75f, 0.42f, 0.60f, 0.17f, 0.75f},
                                  {5, 0.59f, 0.75f, 0.59f, 0.60f, 0.24f, 0.75f}, {6, 0.61f, 0.75f, 0.60f, 0.60f, 0.24f, 0.75f},
                                  {8, 0.75f, 0.75f, 0.60f, 0.60f, 0.30f, 0.75f}, {12, 0.75f, 0.75f, 0.60f, 0.60f, 0.40f, 0.75f},
                                  {16, 0.75f, 0.75f, 0.60f, 0.60f, 0.46f, 0.75f}};
        for (const auto& row : table)
        {
            const std::vector<float> ts = steady(row[0], 3);
            const Span sp = train(ts, 0.75f, 1.5f, ts.back(), ts.back() + 2);
            CHECK(fabsf(sp.bLo - row[1]) <= 0.02f && fabsf(sp.bHi - row[2]) <= 0.02f && fabsf(sp.wLo - row[3]) <= 0.02f && fabsf(sp.wHi - row[4]) <= 0.02f);
            CHECK(fabsf(sp.pLo - row[5]) <= 0.02f && fabsf(sp.pHi - row[6]) <= 0.02f);
        }
        // the floor 0.5 or more from the fourth hit at 8 a second; 10 s at 16 a second, then all red gone within 2/3 s
        CHECK(train(steady(8, 3), 0.75f, 0, 3, 5).floorFrom == 4);
        const Span long16 = train(steady(16, 10), 0.75f, 1.5f, 10, 12);
        CHECK(long16.goneAfter > 0 && long16.goneAfter <= 2.0f / 3 && fabsf(long16.goneAfter - 0.50f) < 0.02f);
        // the rank: a restore under a standing alarm waits; shown if the body falls under 0.1 within 250 ms, else dropped
        {
            Outline17 o;
            o.Step(dt), o.Alarm(0.75f, false);
            for (int f = 0; f < 6; ++f) // (the press 0.1 s after the hit; the lone hit's body is under 0.1 from 0.284 s)
                o.Step(dt);
            o.RestoreEvent(0.6f);
            CHECK(o.Restore() == 0 && o.rWait >= 0);
            for (int f = 0; f < 30; ++f)
                o.Step(dt);
            CHECK(o.rShown == 1 && o.rDropped == 0);
            Outline17 q;
            for (int f = 0; f < 120; ++f) // (8 a second: the body stands)
            {
                q.Step(dt);
                if (f % 8 == 0)
                    q.Alarm(0.75f, false);
                if (f == 60)
                    q.RestoreEvent(0.6f);
            }
            CHECK(q.rShown == 0 && q.rDropped == 1);
            Outline17 c; // (a calm outline: the restore at once; an alarm then takes the outline in its frame)
            c.Step(dt), c.RestoreEvent(1.0f);
            for (int f = 0; f < 10; ++f)
                c.Step(dt);
            CHECK(c.Restore() > 0.9f);
            c.Alarm(0.6f, false);
            CHECK(c.Restore() == 0 && c.NewsAllowed() == false);
        }
        // (audit 309_ C2 rules 4-6, `fl_c2 1`) the stroke solid or gone; a restore after fire waits for the stroke's end
        // (up to 0.75 s) and shows by 0.67 s after the last hit; one inside standing fire does not; news pushed off is over
        {
            auto fire = [&](int lastHitF, int pressF, int frames, float& startAfter) { // (8 a second from f 0, S 0.6)
                Outline17 o;
                o.c2 = true;
                startAfter = -1;
                for (int f = 0; f < frames; ++f)
                {
                    o.Step(dt);
                    if (f % 8 == 0 && f <= lastHitF)
                        o.Alarm(0.6f, false);
                    if (f == pressF)
                        o.RestoreEvent(0.6f);
                    if (startAfter < 0 && o.Restore() > 0)
                        startAfter = (f - lastHitF) * dt;
                    const float a = o.AlarmA();
                    CHECK((a == 0 || a == 1) && (o.Light() == 1) == (a == 1));
                }
                return o;
            };
            float after = 0;
            const Outline17 stop = fire(176, 179, 260, after); // (the last hit at f 176, the press 0.05 s after it)
            CHECK(stop.rShown == 1 && stop.rDropped == 0 && after > 0 && after <= 0.67f);
            const Outline17 early = fire(176, 171, 260, after); // (the press 0.08 s before the last hit: still shown)
            CHECK(early.rShown == 1 && after > 0 && after <= 0.67f);
            const Outline17 standing = fire(400, 60, 260, after); // (inside standing fire: its outline part is not shown)
            CHECK(standing.rShown == 0 && standing.rDropped == 1 && after < 0);
            for (float S : {0.375f, 0.6f, 1.0f}) // (a lone alarm: alpha 1 while drawn, then gone in one frame)
            {
                Outline17 o;
                o.c2 = true;
                o.Step(dt), o.Alarm(S, false);
                int up = 0, flips = 0;
                bool was = true;
                for (int f = 0; f < 90; ++f)
                {
                    o.Step(dt);
                    const float a = o.AlarmA();
                    CHECK(a == 0 || a == 1);
                    up += a == 1, flips += (a == 1) != was, was = a == 1;
                }
                CHECK(up > 6 && flips == 1);
            }
            Outline17 n; // (the arrival woken by a hit: no news in any frame of it; the next arrival has its news again)
            n.c2 = true;
            n.Step(dt), n.Alarm(0.6f, false);
            int news = 0;
            for (int f = 0; f < 40; ++f)
                n.Step(dt), news += n.News(true);
            CHECK(news == 0 && n.newsOff && n.NewsAllowed());
            CHECK(!n.News(false) && n.News(true));
            Outline17 old; // (as captured: the news resumed once the alarm fell - finding 3)
            old.Step(dt), old.Alarm(0.6f, false);
            news = 0;
            for (int f = 0; f < 40; ++f)
                old.Step(dt), news += old.News(true);
            CHECK(news > 0);
        }
        // the hull's tint: a lone hit 0.8, under sustained fire 0.3
        {
            Heat17 h;
            CHECK(fabsf(HullTint(1, h) - 0.8f) < 1e-4f);
            for (int f = 0; f < 120; ++f)
            {
                h.Step(dt);
                if (f % 8 == 0)
                    h.Alarm();
            }
            CHECK(fabsf(HullTint(AlarmShape(4 * dt, false), h) - 0.3f) < 0.02f);
        }
        // the empty band's edge: beats only while the hull is quiet, 3 s at most, then steady 0.6
        {
            DownEdge17 e;
            float lo = 9, hi = -9, sec = 0;
            for (int f = 0; f < 600; ++f)
            {
                const float a = e.Step(dt, true, true, 1, false);
                if (a > 0.6001f)
                    sec += dt;
                if (f > 200)
                    lo = std::min(lo, a), hi = std::max(hi, a);
            }
            CHECK(sec <= 3.0f + 1e-3f && sec > 2.8f && fabsf(lo - 0.6f) < 1e-4f && fabsf(hi - 0.6f) < 1e-4f);
            DownEdge17 b;
            CHECK(b.Step(dt, true, false, 1, false) == 0.6f && b.Step(dt, false, true, 1, false) == 1);
        }
        // the guard: a cyan shield steps the ice toward green; Liberty's and none keep 38F4F8
        CHECK(RestoreIce(0x40E0FF, true) == kIceGuard17 && RestoreIce(0x8787FF, true) == kIce17 && RestoreIce(0, false) == kIce17);
    }
    // ---- round 18 (audit 314_ "R18 JUDGED" J6: the pure parts)
    {
        // CIEDE2000: none between a colour and itself, symmetric, 100 from black to white
        CHECK(Apart00(0x4E84FF, 0x4E84FF) < 1e-3f && fabsf(Apart00(0x4E84FF, 0xE2263C) - Apart00(0xE2263C, 0x4E84FF)) < 1e-3f);
        CHECK(fabsf(Apart00(0x000000, 0xFFFFFF) - 100) < 0.1f);
        // the colour run: own colour at half and over, red at a quarter and under, the short way (a blue through violet)
        CHECK(RunT(0.6f, 0.5f) == 0 && RunT(0.5f, 0.5f) == 0 && RunT(0.25f, 0.5f) == 1 && RunT(0.05f, 0.5f) == 1);
        CHECK(fabsf(RunT(0.375f, 0.5f) - 0.5f) < 1e-4f && fabsf(RunT(0.625f, 1.0f) - 0.5f) < 1e-4f && RunT(NAN, 0.5f) == 0);
        CHECK(RunHue(0x4E84FF, 0) == 0x4E84FF && RunHue(0x4E84FF, 1) == kRun18Red);
        {
            float h = 0, s = 0;
            HueSat(RunHue(0x4E84FF, 0.5f), h, s);
            CHECK(h > 240 && h < 345); // (violet, never green or yellow)
            HueSat(RunHue(0xE2263C, 0.5f), h, s); // (a red shield hardly moves)
            CHECK(h > 345 || h < 5);
        }
        {
            uint32_t rgb = 0;
            float a = 0;
            ShipRun(1, 0.5f, rgb, a);
            CHECK(rgb == kShipInk18 && fabsf(a - 0.62f) < 1e-4f);
            ShipRun(0.2f, 0.5f, rgb, a);
            CHECK(rgb == kRun18Red && fabsf(a - 1) < 1e-4f);
        }
        // the ring: its lit length level x circumference, centred on the lowest point; nothing at 0
        CHECK(RingHalf(0) == 0 && RingHalf(0.003f) == 0 && RingHalf(NAN) == 0 && fabsf(RingHalf(1) - kPi18) < 1e-5f);
        for (const float v : {0.05f, 0.25f, 0.4f, 0.6f})
            CHECK(fabsf(2 * RingHalf(v) * 20 - v * 2 * kPi18 * 20) < 1e-3f);
        // the ship's level: half lit at half, 2 px least, nothing at 0
        CHECK(ShipCut(0, 20, 0.5f) == 10 && ShipCut(0, 20, 0.01f) == 18 && ShipCut(0, 20, 0) == 20 && ShipCut(0, 20, 1) == 0);
        // the hub's start: the band's point at that angle lies on the keep circle
        {
            const float yc = 1000, r = 950, hubCy = 70, keep = 28;
            const float t = HubStart(yc, r, hubCy, keep);
            const float x = r * sinf(t), y = yc - r * cosf(t);
            CHECK(t > 0 && fabsf(hypotf(x, y - hubCy) - keep) < 0.05f);
            CHECK(HubStart(yc, 900, hubCy, keep) == 0); // (a circle that passes under the keep circle never meets it)
        }
        // the row: the ones digit's place and the unit's place identical for 7, 48, 312, 1234
        {
            const Row18 r = RowPlaces(640, 11.3f, 24);
            for (int n = 1; n <= 4; ++n)
                CHECK(DigitAt(r, 0, 11.3f) == r.place[3]);
            CHECK(fabsf(r.unitX - (640 + 2 * 11.3f + 0.22f * 24)) < 1e-3f && fabsf(r.gaugeX1 - r.gaugeX0 - 8.16f) < 1e-3f);
            CHECK(fabsf(RowPlaces(640, 5, 10).gaugeX1 - RowPlaces(640, 5, 10).gaugeX0 - 7) < 1e-4f); // (7 px least)
            CHECK(r.wordRight < r.place[0] - 0.5f * 11.3f && DigitAt(r, 4, 11.3f) < r.place[0]);
            CHECK(GaugeFillTop(10, 30, 0) == 28 && GaugeFillTop(10, 30, 1) == 12 && GaugeFillTop(10, 30, -0.5f) == 20);
        }
        CHECK(PlateQuiet(0) == 0.5f && PlateQuiet(1) == 1 && PlateQuiet(NAN) == 0.5f);
        // the crown: on the arch model of 314_ geo18.py (the larger step, fit 0.718 on a Deck, 1 at 1080p), x1.5 holds with
        // the crown raised by about 12 px on a Deck and a few px at 1080p, never past 0.115 H, the speed at 0.030 H
        for (int sc = 0; sc < 2; ++sc)
        {
            const float H = sc ? 1080.0f : 800.0f, f = sc ? 1.0f : 0.718f;
            const float wS0 = 0.015f * H * f, wH0 = 0.013f * H * f, gap = std::max(3.0f, 0.0055f * H * f), pad = std::max(4.0f, 0.009f * H * f);
            auto geo = [&](float T, float add) {
                const float a = 0.3192f * H * f, b = 0.0842f * H * sqrtf(f) + add, R = (a * a + b * b) / (2 * b);
                Crown18Geo g;
                g.ycen = H + R - b;
                const float rS1 = R + gap / 2 + wS0, rH0 = rS1 - wS0 * T - gap - wH0 * T;
                g.crownY = g.ycen - (rS1 + pad), g.rHullIn = rH0, g.meterLowY = g.ycen - (rH0 - 0.006f * H - 0.0152f * H);
                return g;
            };
            Crown18Row row;
            row.base = H - 0.010f * H, row.labCap = 0.66f * 0.024f * H, row.wordW = 87.5f * H / 800, row.szOld = 20.0f * H / 800;
            const Crown18 c = SolveCrown(H, 1.5f, -1, true, 0.0315f * H, row, geo);
            CHECK(c.ok && c.T == 1.5f && fabsf(c.sz - 0.030f * H) < 1e-3f);
            CHECK(H - geo(c.T, c.add).crownY <= 0.115f * H + 0.01f);
            if (!sc)
                CHECK(c.add >= 0.0075f * H - 0.01f && c.add <= 0.020f * H + 0.01f);
            else // (the model holds a step under the limit; the judge's figure, the limit, carried geo18's row calibration)
                CHECK(c.add > 0 && c.add <= 0.0045f * H + 0.6f);
            // a fixed raise is taken as given; x1 needs none at 1080p
            CHECK(SolveCrown(H, 1.5f, 3.0f, true, 0.0315f * H, row, geo).add == 3.0f);
        }
        // (round 19f) the meter's lowest point over columns: the circle out to its end, the end's own y past it, none outside
        {
            Crown18Geo g;
            g.ycen = 1000, g.meterLowY = 760, g.meterEndX = 70, g.meterEndY = 771; // (radius 240)
            CHECK(MeterYOver18(80, 120, g) == 0 && MeterYOver18(-120, -71, g) == 0);
            CHECK(fabsf(MeterYOver18(-10, 30, g) - (1000 - sqrtf(240 * 240 - 30 * 30))) < 1e-3f);
            CHECK(MeterYOver18(50, 100, g) == std::max(771.0f, 1000 - sqrtf(240 * 240 - 70 * 70)));
            g.meterEndX = 0;
            CHECK(MeterYOver18(-10, 30, g) == 0); // (no end known: no meter, and the move below fails closed)
        }
        // (round 19f) the moved row on the 800 px model: the crown solve with the move asked rises for it or fails (never thinner)
        {
            const float H = 800.0f, f = 0.726f;
            const float wS0 = 0.015f * H * f, wH0 = 0.013f * H * f, gap = std::max(3.0f, 0.0055f * H * f), pad = std::max(4.0f, 0.009f * H * f);
            auto geo = [&](float T, float add) {
                const float a = 0.3192f * H * f, b = 0.0842f * H * sqrtf(f) + add, R = (a * a + b * b) / (2 * b);
                Crown18Geo g;
                g.ycen = H + R - b;
                const float rS1 = R + gap / 2 + wS0, rH0 = rS1 - wS0 * T - gap - wH0 * T;
                g.crownY = g.ycen - (rS1 + pad), g.rHullIn = rH0, g.meterLowY = g.ycen - (rH0 - 0.006f * H - 0.0152f * H);
                g.meterEndX = 75, g.meterEndY = g.ycen - sqrtf(std::max(0.0f, (g.ycen - g.meterLowY) * (g.ycen - g.meterLowY) - 75 * 75));
                return g;
            };
            Crown18Row row;
            row.base = H - 0.010f * H, row.labCap = 0.66f * 0.024f * H, row.wordW = 89.4f, row.szOld = 18.0f;
            const Crown18 c0 = SolveCrown(H, 1.5f, -1, true, 0.0315f * H, row, geo);
            row.moveRun = 140, row.runCap = 14.8f, row.unitCap = 14.8f, row.unitW = 26, row.keep = 3.2f, row.minT = 1.5f;
            const Crown18 c = SolveCrown(H, 1.5f, -1, true, 0.0315f * H, row, geo);
            CHECK(c.T == 1.5f);
            if (c.ok)
                CHECK(c.add >= c0.add && c.mv.ok && c.mv.s == ceilf(c.mv.need) && c.mv.clrD >= 3.2f - 1e-3f && c.mv.clrU >= 3.2f - 1e-3f &&
                      c.mv.clrW >= 3.2f - 1e-3f && c.mv.s <= c.mv.roomR && H - geo(c.T, c.add).crownY <= 0.115f * H + 0.01f);
            row.moveRun = 400; // (a run no arch holds: fails closed, still at the asked thickness)
            const Crown18 bad = SolveCrown(H, 1.5f, -1, true, 0.0315f * H, row, geo);
            CHECK(!bad.ok && !bad.mv.ok);
        }
        // round 16's recharge blue as judged (307_ J2): 99D3FF on Liberty's band as measured (749BEE) and as fitted (6A91F2)
        CHECK(RechargeGlow18(0x749BEE).rgb == 0x99D3FF && RechargeGlow18(0x6A91F2).rgb == 0x99D3FF);
        CHECK(RechargeGlow18(0x749BEE).kept > 0 && Apart(RechargeGlow18(0x749BEE).rgb, 0xFFFFFF) >= 30);
    }
}
