// modules\hud\src\holo_kit.h (pure): HUD 2's holographic parts. The cut at a screen row (CutBelow), the colour ramp, the
// unbroken band (Run: the fill ends at the value), the segmented band (Band: `partial`, the lean of a cut, BandPlace by
// length and by area), and the curved band whose last cell ends on the screen's bottom row (EdgeBand / EdgeSolve /
// EdgeAt: every cell the same area, nothing under the row, the end mark's thickness), with the arch's own numbers at
// 1920 x 1080.
#include "../../modules/hud/src/holo_kit.h"

#include "test.h"

#include <algorithm>

void Test_holo_kit()
{
    // ---- the cut: above kept, under left out, across cut along the row with its values carried
    {
        std::vector<holo::Vtx> v, tmp;
        auto tri = [&](float x0, float y0, float x1, float y1, float x2, float y2, uint32_t col) {
            for (const float* p : {&x0, &x1, &x2})
            {
                holo::Vtx q{};
                q.x = *p, q.y = p == &x0 ? y0 : p == &x1 ? y1 : y2, q.rhw = 1, q.col = col;
                v.push_back(q);
            }
        };
        tri(0, 0, 10, 0, 0, 10, 0xFF112233);    // above the row 20
        tri(0, 30, 10, 30, 0, 40, 0xFF112233);  // under it
        tri(0, 10, 20, 10, 0, 30, 0x80FFFFFF);  // one corner under: a quad is kept (two triangles)
        tri(0, 30, 20, 30, 10, 10, 0x80FFFFFF); // two corners under: one triangle is kept
        v[8].col = 0x00FFFFFF;                  // (the third triangle's lower corner: alpha 0, so the cut edge is half way)
        holo::CutStat st;
        holo::CutBelow(v, 0, 20, tmp, &st);
        CHECK(st.in == 4 && st.dropped == 1 && st.cut == 2 && st.out == 4);
        CHECK(v.size() == 12);
        bool under = false, halfAlpha = false;
        float area = 0;
        for (size_t i = 0; i < v.size(); i += 3)
            area += holo::TriArea(v[i], v[i + 1], v[i + 2]);
        for (const holo::Vtx& q : v)
            under |= q.y > 20.001f, halfAlpha |= q.y == 20 && q.x == 0 && (q.col >> 24) == 0x40;
        CHECK(!under && halfAlpha);
        // kept: 50 (the first) + 150 (the third's part above: 200 less its 50 under) + 50 (the fourth's tip)
        CHECK(fabsf(area - 250) < 0.01f && fabsf(st.under - (50 + 50 + 150)) < 0.01f);
        // from an index on: what stood before it is not touched
        std::vector<holo::Vtx> w(v.begin(), v.begin() + 3);
        tri(0, 30, 10, 30, 0, 40, 0);
        w.insert(w.end(), v.end() - 3, v.end());
        holo::CutBelow(w, 3, 20, tmp);
        CHECK(w.size() == 3);
    }
    // ---- a ramp of colours from the head to the start
    {
        uint32_t ramp[3] = {0xFF0000, 0x00FF00, 0x0000FF};
        CHECK(holo::RampAt(ramp, 3, 0) == 0xFF0000 && holo::RampAt(ramp, 3, 0.5f) == 0x00FF00 && holo::RampAt(ramp, 3, 1) == 0x0000FF);
    }
    // ---- the unbroken band (holo::Run). A level path of 5 stations from x 0 to 400; the fill must end at the value
    // itself whatever step it falls in, the mark must stand there, and nothing lit may lie past it.
    {
        holo::Station st[5];
        for (int j = 0; j < 5; ++j)
            st[j].x = 100.0f * j, st[j].y = 50, st[j].nx = 0, st[j].ny = -1, st[j].d = j / 4.0f;
        holo::Look k;
        for (const float value : {0.0f, 0.13f, 0.5f, 0.87f, 1.0f})
        {
            std::vector<holo::Vtx> dark, light;
            holo::Sink s;
            s.dark = &dark, s.light = &light;
            holo::RunIn b;
            b.st = st, b.n = 5, b.width = 10, b.lit = value, b.ghost = std::min(1.0f, value + 0.1f), b.rgb = 0xE8D25C, b.H = 800;
            holo::Run(s, k, b);
            // the fill: the light list's vertices in the value's colour at the look's bodyAlpha (0.46: 117 of 255; the glow
            // is fainter, an empty part's outline stronger, the rims and the lost part's outline paler in colour)
            float fillEnd = -1, markAt = -1;
            for (const holo::Vtx& q : light)
            {
                const uint32_t rgb = q.col & 0xFFFFFF, a = q.col >> 24;
                if (rgb == 0xE8D25C && a >= 115 && a <= 119)
                    fillEnd = std::max(fillEnd, q.x);
                if (rgb == 0xFFFFFF && a == 255)
                    markAt = std::max(markAt, q.x);
            }
            if (value <= 0)
                CHECK(fillEnd < 0 && markAt < 0);
            else
                CHECK(fabsf(fillEnd - 400 * value) < 0.01f);
            if (value > 0 && value < 1)
                CHECK(fabsf(markAt - 400 * value) < 0.01f); // the end mark stands at the value
            else
                CHECK(markAt < 0); // (empty or full: no mark)
            CHECK(!dark.empty()); // the dark rim under it, always
        }
        // the path as four places with their own rim and glow colours: the fill still ends at the value (0.6: x 240),
        // and each colour lies in its own place only - the fourth, wholly past the value, nowhere
        {
            std::vector<holo::Vtx> dark, light;
            holo::Sink s;
            s.dark = &dark, s.light = &light;
            const uint32_t tones[4] = {0x10FF20, 0xFF8010, 0x2040FF, 0xFF20F0};
            holo::RunIn b;
            b.st = st, b.n = 5, b.width = 10, b.lit = 0.6f, b.rgb = 0xE8D25C, b.H = 800, b.rimTones = tones, b.rimCount = 4;
            holo::Run(s, k, b);
            float fillEnd = -1, lo[4] = {1e9f, 1e9f, 1e9f, 1e9f}, hi[4] = {-1, -1, -1, -1};
            for (const holo::Vtx& q : light)
            {
                const uint32_t rgb = q.col & 0xFFFFFF, a = q.col >> 24;
                if (rgb == 0xE8D25C && a >= 115 && a <= 119)
                    fillEnd = std::max(fillEnd, q.x);
                for (int t = 0; t < 4; ++t)
                    if (rgb == tones[t] || rgb == holo::Mix(tones[t], 0xFFFFFF, k.rimWhite))
                        lo[t] = std::min(lo[t], q.x), hi[t] = std::max(hi[t], q.x);
            }
            CHECK(fabsf(fillEnd - 240) < 0.01f);
            CHECK(lo[0] > -0.01f && hi[0] < 100.01f && lo[1] > 99.99f && hi[1] < 200.01f && lo[2] > 199.99f && fabsf(hi[2] - 240) < 0.01f);
            CHECK(hi[3] < 0);
        }
        // places with their own ends (a pulse somewhere in the band): each colour between its two ends only, cut at the
        // value; the fill still ends at the value
        {
            std::vector<holo::Vtx> dark, light;
            holo::Sink s;
            s.dark = &dark, s.light = &light;
            const uint32_t tones[3] = {0xE8D25C, 0x10FF20, 0xE8D25C};
            const float edges[4] = {0, 0.45f, 0.7f, 1};
            holo::RunIn b;
            b.st = st, b.n = 5, b.width = 10, b.lit = 0.6f, b.rgb = 0xE8D25C, b.H = 800, b.rimTones = tones, b.rimCount = 3, b.rimEdges = edges;
            holo::Run(s, k, b);
            float fillEnd = -1, lo = 1e9f, hi = -1;
            for (const holo::Vtx& q : light)
            {
                const uint32_t rgb = q.col & 0xFFFFFF, a = q.col >> 24;
                if (rgb == 0xE8D25C && a >= 115 && a <= 119)
                    fillEnd = std::max(fillEnd, q.x);
                if (rgb == tones[1] || rgb == holo::Mix(tones[1], 0xFFFFFF, k.rimWhite))
                    lo = std::min(lo, q.x), hi = std::max(hi, q.x);
            }
            CHECK(fabsf(fillEnd - 240) < 0.01f);
            CHECK(fabsf(lo - 180) < 0.01f && fabsf(hi - 240) < 0.01f);
        }
        const holo::Station m = holo::Mid(st[1], st[2], 0.25f);
        CHECK(fabsf(m.x - 125) < 1e-4f && fabsf(m.d - 0.3125f) < 1e-6f);
    }
    // ---- a segmented band's `partial`: the segment the value ends in lit to the value, its rest an outline; without it,
    // 95 % lights all ten segments (a segment lit once the value passes its middle)
    {
        constexpr int kSegs = 10, kPer = 3;
        holo::Station st[kSegs * kPer];
        for (int i = 0; i < kSegs; ++i)
            for (int j = 0; j < kPer; ++j)
            {
                const float d = (i + 0.05f + 0.9f * j / (kPer - 1)) / kSegs; // (a tenth of each segment its gap)
                st[i * kPer + j].x = 1000 * d, st[i * kPer + j].y = 50, st[i * kPer + j].nx = 0, st[i * kPer + j].ny = -1, st[i * kPer + j].d = d;
            }
        holo::Look k;
        auto fillEnd = [&](float value, bool partial, float* mark) {
            std::vector<holo::Vtx> dark, light;
            holo::Sink s;
            s.dark = &dark, s.light = &light;
            holo::BandIn b;
            b.st = st, b.segs = kSegs, b.per = kPer, b.width = 10, b.lit = value, b.rgb = 0xE8D25C, b.H = 800, b.partial = partial, b.flow = 0;
            holo::Band(s, k, b);
            float end = -1, at = -1;
            for (const holo::Vtx& q : light)
            {
                const uint32_t rgb = q.col & 0xFFFFFF, a = q.col >> 24;
                if (rgb == 0xE8D25C && a >= 115 && a <= 119)
                    end = std::max(end, q.x);
                if (rgb == 0xFFFFFF && a == 255)
                    at = std::max(at, q.x);
            }
            if (mark)
                *mark = at;
            return end;
        };
        float mark = -1;
        CHECK(fabsf(fillEnd(0.95f, false, nullptr) - 995) < 0.01f); // (without `partial`: ten of ten)
        CHECK(fabsf(fillEnd(0.95f, true, &mark) - 950) < 0.01f && fabsf(mark - 950) < 0.01f); // nine and a half, the mark at it
        CHECK(fabsf(fillEnd(0.55f, true, &mark) - 550) < 0.01f && fabsf(mark - 550) < 0.01f);
        CHECK(fabsf(fillEnd(1.0f, true, &mark) - 995) < 0.01f && mark < 0); // full: every segment, no mark
        CHECK(fabsf(fillEnd(0.5f, true, &mark) - 495) < 0.01f && fabsf(mark - 495) < 0.01f); // on a segment's end: whole ones
        CHECK(fillEnd(0.003f, true, nullptr) < 0); // (inside the first gap: nothing lit)
        // a cut that leans: the distance across measured from its own line (a station whose across lies along x: 0 apart
        // from one beside it on that line, 10 from one 10 along the path)
        holo::Station p, q;
        p.nx = 1, p.ny = 1, q.x = 5, q.y = 5;
        CHECK(fabsf(holo::AcrossDist(p, q)) < 1e-4f);
        q.x = 10, q.y = 0;
        CHECK(fabsf(holo::AcrossDist(p, q) - 7.0711f) < 1e-3f);
        // how far a mark's cut leans: square 0, 45 degrees 0.586, 60 degrees and more 1
        CHECK(holo::MarkLean(p, q) > 0.58f && holo::MarkLean(p, q) < 0.59f);
        p.nx = 0, p.ny = -1;
        CHECK(holo::MarkLean(p, q) < 1e-4f);
        p.nx = 2, p.ny = -1;
        CHECK(fabsf(holo::MarkLean(p, q) - 1) < 1e-4f);
        // a band lit to where its own length reaches the value: on the straight band above (every segment as long) the
        // place is the value; on a band whose last five segments are twice as long, 50 % of its length lies a sixth of
        // the way into those (the first five hold a third of it: 50 % is 0.5 + 0.5 * 0.25 of a segment's d)
        CHECK(fabsf(holo::BandPlace(st, kSegs, kPer, 0, 0.55f) - 0.55f) < 1e-4f);
        CHECK(fabsf(holo::BandPlace(st, kSegs, kPer, 0, 0.5f) - 0.5f) < 1e-6f); // (a segment's end: lit whole)
        CHECK(holo::BandPlace(st, kSegs, kPer, 0, 1.0f) == 1.0f && holo::BandPlace(st, kSegs, kPer, 0, 0.0f) == 0.0f);
        holo::Station st2[kSegs * kPer];
        for (int i = 0; i < kSegs * kPer; ++i)
        {
            st2[i] = st[i];
            const float x = 1000 * st[i].d;
            st2[i].x = x <= 500 ? x : 500 + 2 * (x - 500);
        }
        // drawn length: 5 x 90 + 5 x 180 = 1350; 50 % = 675 = 450 + 225, 1.25 segments of 180 into the long ones: the
        // second long segment (d 0.6 ..) a quarter in: its drawn part starts at d 0.605 and spans 0.09
        const float pl = holo::BandPlace(st2, kSegs, kPer, 0, 0.5f);
        CHECK(fabsf(pl - (0.605f + 0.25f * 0.09f)) < 1e-4f);
        CHECK(fabsf(holo::BandPlace(st2, kSegs, kPer, 0, 0.5f, 10) - pl) < 1e-4f); // (by area: the same on a band of even width)
        CHECK(fabsf(holo::BandPlace(st2, kSegs, kPer, 0, 450.0f / 1350) - 0.5f) < 1e-5f); // (the fifth segment's end: whole)
    }
    // ---- a curved band that ends on a straight row: only its last cell is skewed, and it is as large as the others (the
    // arch's own numbers at 1920 x 1080: the path 0.285 H to each side, 0.078 H high; the shield's band outside the path,
    // the hull's inside)
    {
        const float H = 1080, a = 0.285f * H, bb = 0.078f * H, R = (a * a + bb * bb) / (2 * bb);
        constexpr int kPer = 5;
        auto band = [&](float off, float w, int segs, float gap) {
            holo::EdgeBand e;
            e.cx = 960, e.cy = H + R - bb, e.rowY = H - 0.5f, e.R = R, e.rIn = R + off - w / 2, e.rOut = R + off + w / 2, e.segs = segs, e.gap = gap;
            return e;
        };
        auto quad = [](const holo::Station& p, const holo::Station& q, float o0, float o1) {
            const float x[4] = {p.x + p.nx * o0, q.x + q.nx * o0, q.x + q.nx * o1, p.x + p.nx * o1};
            const float y[4] = {p.y + p.ny * o0, q.y + q.ny * o0, q.y + q.ny * o1, p.y + p.ny * o1};
            float s = 0;
            for (int k = 0; k < 4; ++k)
                s += x[k] * y[(k + 1) % 4] - x[(k + 1) % 4] * y[k];
            return fabsf(s) / 2;
        };
        const float gap = 0.0055f * H, wS = 0.015f * H, wH = 0.013f * H;
        holo::EdgeBand eS = band(gap / 2 + wS / 2, wS, 10, 0.12f), eH = band(-(gap / 2 + wH / 2), wH, 10, 0.12f);
        CHECK(holo::EdgeSolve(eS, kPer) && holo::EdgeSolve(eH, kPer));
        // the last cell reads as the others: its area theirs to a thousandth; a real cell, not a wedge (its inner edge
        // over half a cell's length, its outer edge under one and a half)
        CHECK(fabsf(eS.lastArea - 1) < 1e-3f && fabsf(eH.lastArea - 1) < 1e-3f);
        CHECK(eS.lastIn > 0.5f && eS.lastOut < 1.5f && eH.lastIn > 0.45f && eH.lastOut < 1.55f);
        CHECK(fabsf(eS.lastIn + eS.lastOut - 2) < 0.02f); // (a trapezoid of a cell's own mean length)
        // each meter its own cell size: the outer band runs further before it meets the row
        CHECK(eS.step > eH.step * 1.08f && eS.step < eH.step * 1.16f);
        for (holo::EdgeBand* e : {&eS, &eH})
        {
            const float o0 = e->rIn - e->R, o1 = e->rOut - e->R, D = e->cy - e->rowY;
            holo::Station st[10 * kPer];
            float area[10] = {}, low = 0;
            for (int i = 0; i < 10; ++i)
                for (int j = 0; j < kPer; ++j)
                {
                    holo::Station& s = st[i * kPer + j];
                    holo::EdgeAt(*e, 1, (i + e->gap / 2 + (1 - e->gap) * j / (kPer - 1)) / 10, s);
                    low = std::max(low, std::max(s.y + s.ny * o0, s.y + s.ny * o1) - e->rowY);
                    if (j)
                        area[i] += quad(st[i * kPer + j - 1], s, o0, o1);
                    // every cut but the last cell's end along the radius: the across a unit, pointing away from the centre
                    if (i < 9)
                        CHECK(fabsf(s.nx * s.nx + s.ny * s.ny - 1) < 1e-4f && fabsf((s.x - e->cx) * s.ny - (s.y - e->cy) * s.nx) < 0.01f);
                }
            CHECK(low <= 1e-3f); // nothing of the band under its row
            for (int i = 1; i < 10; ++i)
                CHECK(fabsf(area[i] / area[0] - 1) < 1.5e-3f); // every cell the first one's size, the skewed one too
            // the last cell's end IS the row: both its corners on it, where the band's two circles meet it
            const holo::Station& end = st[10 * kPer - 1];
            CHECK(end.y + end.ny * o0 == e->rowY && end.y + end.ny * o1 == e->rowY);
            CHECK(fabsf(end.x + end.nx * o0 - (e->cx + sqrtf(e->rIn * e->rIn - D * D))) < 0.02f);
            CHECK(fabsf(end.x + end.nx * o1 - (e->cx + sqrtf(e->rOut * e->rOut - D * D))) < 0.02f);
            // ... and its start a square cut like every other
            const holo::Station& first = st[9 * kPer];
            CHECK(fabsf((first.x - e->cx) * first.ny - (first.y - e->cy) * first.nx) < 0.01f);
            // a value on a cut lights whole cells: half the value, half the band's drawn area, to the cut
            CHECK(fabsf(holo::BandPlace(st, 10, kPer, (o0 + o1) / 2, 0.5f, o1 - o0) - 0.5f) < 0.5f * e->gap / 10 + 1e-3f);
            // the left half mirrors the right
            holo::Station l, r2;
            holo::EdgeAt(*e, -1, 0.97f, l), holo::EdgeAt(*e, 1, 0.97f, r2);
            CHECK(fabsf((l.x - e->cx) + (r2.x - e->cx)) < 1e-3f && fabsf(l.y - r2.y) < 1e-4f && fabsf(l.nx + r2.nx) < 1e-5f);
        }
        // the end mark inside the fanned last cell (95 %): one thickness along the cut with markEven, the look's minMark
        {
            holo::Station st[10 * kPer];
            for (int i = 0; i < 10; ++i)
                for (int j = 0; j < kPer; ++j)
                    holo::EdgeAt(eS, 1, (i + eS.gap / 2 + (1 - eS.gap) * j / (kPer - 1)) / 10, st[i * kPer + j]);
            auto thick = [&](bool even, float& t0, float& t1, float& reach) {
                std::vector<holo::Vtx> dark, light;
                holo::Sink s;
                s.dark = &dark, s.light = &light, s.floorY = eS.rowY;
                holo::Look k;
                holo::BandIn b;
                b.st = st, b.segs = 10, b.per = kPer, b.off = (eS.rIn + eS.rOut) / 2 - eS.R, b.width = eS.rOut - eS.rIn, b.lit = 0.95f, b.rgb = 0x2060E0;
                b.H = H, b.partial = true, b.leaning = true, b.markEven = even;
                holo::Band(s, k, b);
                // the mark: the last six light vertices in pure white at full alpha (m at o0, cut at o0, cut at o1, m at o0, cut at o1, m at o1)
                std::vector<holo::Vtx> w;
                for (const holo::Vtx& q : light)
                    if (q.col == 0xFFFFFFFFu)
                        w.push_back(q);
                CHECK(w.size() == 6);
                if (w.size() != 6)
                    return;
                auto dist = [](const holo::Vtx& p, const holo::Vtx& a, const holo::Vtx& c) { // p from the line a-c
                    const float dx = c.x - a.x, dy = c.y - a.y;
                    return fabsf((p.x - a.x) * dy - (p.y - a.y) * dx) / sqrtf(dx * dx + dy * dy);
                };
                t0 = dist(w[0], w[1], w[2]), t1 = dist(w[5], w[1], w[2]);
                // how far the mark stands past the band's outer edge, across the band (from the arch's centre)
                reach = sqrtf((w[2].x - eS.cx) * (w[2].x - eS.cx) + (w[2].y - eS.cy) * (w[2].y - eS.cy)) - eS.rOut;
                for (const holo::Vtx& q : light)
                    CHECK(q.y <= eS.rowY); // (nothing of the band under its row, its glow and marks with it)
            };
            float a0 = 0, a1 = 0, e0 = 0, e1 = 0, ra = 0, re = 0;
            thick(false, a0, a1, ra), thick(true, e0, e1, re);
            CHECK(fabsf(e0 - 2) < 0.02f && fabsf(e1 - 2) < 0.02f); // even: minMark at both edges
            CHECK(a1 > 1.8f * a0);                                  // not even: a wedge, well over the mark at the outer edge
            // even: it stands past the band as far as a square cut's mark does (endGrow of the height: 2.16 px), no further
            CHECK(re > 0.5f && re <= 0.0020f * H + 0.05f);
        }
        // upright: the same cell and cell size; its inner lines stand along the radius, cut off by the row
        for (const holo::EdgeBand* from : {&eS, &eH})
        {
            holo::EdgeBand u = *from;
            u.upright = true;
            CHECK(holo::EdgeSolve(u, kPer) && fabsf(u.lastArea - 1) < 1e-3f && fabsf(u.step / from->step - 1) < 3e-3f);
            const float o0 = u.rIn - u.R, o1 = u.rOut - u.R, D = u.cy - u.rowY, mid = (o0 + o1) / 2, wide = o1 - o0;
            holo::Station st[10 * kPer];
            float area[10] = {}, low = 0;
            for (int i = 0; i < 10; ++i)
                for (int j = 0; j < kPer; ++j)
                {
                    holo::Station& s = st[i * kPer + j];
                    holo::EdgeAt(u, 1, (i + u.gap / 2 + (1 - u.gap) * j / (kPer - 1)) / 10, s);
                    low = std::max(low, std::max(s.y + s.ny * o0, s.y + s.ny * o1) - u.rowY);
                    if (j)
                        area[i] += quad(st[i * kPer + j - 1], s, o0, o1);
                    // every line but the far corner's stub passes through the circles' centre: upright across the band
                    const float px = s.x + s.nx * o1 - u.cx, py = s.y + s.ny * o1 - u.cy, len = sqrtf(s.nx * s.nx + s.ny * s.ny);
                    if (i < 9 || j < kPer - 1)
                        CHECK(fabsf(px * s.ny - py * s.nx) / (len * sqrtf(px * px + py * py)) < 2e-3f);
                }
            CHECK(low <= 1e-3f);
            for (int i = 1; i < 10; ++i)
                CHECK(fabsf(area[i] / area[0] - 1) < 1.5e-3f);
            // the middle station of the last cell stands on the corner where the inner edge meets the row; the end on
            // the outer edge's corner, a stub under a pixel long lying on the row
            const holo::Station& knee = st[9 * kPer + kPer / 2];
            const holo::Station& end = st[10 * kPer - 1];
            CHECK(fabsf(knee.y + knee.ny * o0 - u.rowY) < 1e-3f && fabsf(knee.x + knee.nx * o0 - (u.cx + sqrtf(u.rIn * u.rIn - D * D))) < 0.02f);
            CHECK(end.y + end.ny * o0 == u.rowY && end.y + end.ny * o1 == u.rowY);
            CHECK(fabsf(end.x + end.nx * o1 - (u.cx + sqrtf(u.rOut * u.rOut - D * D))) < 0.02f && fabsf(end.nx * wide - 0.75f) < 0.01f);
            // a value inside the last cell: lit to BandPlace's place, the lit share of the drawn area is the value
            // (the pieces narrow toward the corner: by each piece's own area, not its length), on an upright line
            float all = 0;
            for (int i = 0; i < 10; ++i)
                all += area[i];
            for (float v : {0.93f, 0.97f, 0.99f, 0.999f})
            {
                const float pl = holo::BandPlace(st, 10, kPer, mid, v, wide);
                float lit = 0;
                for (int i = 0; i < 10; ++i)
                    for (int j = 0; j + 1 < kPer; ++j)
                    {
                        const holo::Station& p = st[i * kPer + j];
                        const holo::Station& q = st[i * kPer + j + 1];
                        if (pl >= q.d)
                            lit += quad(p, q, o0, o1);
                        else if (pl > p.d)
                        {
                            const holo::Station m = holo::Mid(p, q, (pl - p.d) / (q.d - p.d));
                            lit += quad(p, m, o0, o1);
                            const float px = m.x + m.nx * o1 - u.cx, py = m.y + m.ny * o1 - u.cy, len = sqrtf(m.nx * m.nx + m.ny * m.ny);
                            if (v < 0.995f) // (but in the last pixel before the corner: upright within two degrees)
                                CHECK(fabsf(px * m.ny - py * m.nx) / (len * sqrtf(px * px + py * py)) < 0.035f);
                            // ... and never longer than the band is wide: no line lying along the row
                            CHECK(len * wide <= wide + 0.01f);
                        }
                    }
                CHECK(fabsf(lit / all - v) < 2e-4f);
                // the end mark on that line: drawn, and no longer than a square cut's (the band's width and its reach)
                std::vector<holo::Vtx> dark, light, w;
                holo::Sink s;
                s.dark = &dark, s.light = &light, s.floorY = u.rowY;
                holo::Look k;
                holo::BandIn b;
                b.st = st, b.segs = 10, b.per = kPer, b.off = mid, b.width = wide, b.lit = pl, b.rgb = 0x2060E0;
                b.H = H, b.partial = true, b.leaning = true, b.markEven = true;
                holo::Band(s, k, b);
                for (const holo::Vtx& q : light)
                    if (q.col == 0xFFFFFFFFu)
                        w.push_back(q);
                CHECK(w.size() == 6);
                if (w.size() == 6)
                {
                    const float len = sqrtf((w[2].x - w[1].x) * (w[2].x - w[1].x) + (w[2].y - w[1].y) * (w[2].y - w[1].y));
                    CHECK(len > 1.5f && len <= wide + 2 * 0.0020f * H + 0.1f);
                }
                for (const holo::Vtx& q : light)
                    CHECK(q.y <= u.rowY);
            }
        }
        // fails closed: a band that never comes down to its row, and one flat row over the centre
        holo::EdgeBand flat = band(0, wS, 10, 0.12f);
        flat.rowY = flat.cy - flat.rOut - 5;
        CHECK(!holo::EdgeSolve(flat, kPer));
        // more cells than fit: the last one's inner edge shrinks toward nothing (the caller takes fewer, larger cells)
        holo::EdgeBand many = band(gap / 2 + wS / 2, wS, 16, 0.12f);
        CHECK(holo::EdgeSolve(many, kPer) && many.lastIn < 0.45f && many.lastIn > 0.1f && many.lastIn < eS.lastIn && fabsf(many.lastArea - 1) < 2e-3f);
        // a vertex under a sink's floor stands on it
        holo::Sink s;
        s.floorY = 100;
        holo::Station q;
        q.x = 10, q.y = 98, q.nx = 0, q.ny = 1;
        CHECK(holo::At(s, q, 5, 0xFFFFFF, 1, 0).y == 100 && holo::At(s, q, 1, 0xFFFFFF, 1, 0).y == 99);
    }
    // ---- a small quad far out on a 4K screen keeps its area (measured from its first corner, not from the screen's)
    {
        CHECK(holo::QuadArea(3001.25f, 2101.5f, 3011.25f, 2101.5f, 3011.25f, 2106.5f, 3001.25f, 2106.5f) == 50.0f);
        CHECK(fabsf(holo::QuadArea(3000.3f, 2100.7f, 3007.9f, 2103.1f, 3006.2f, 2108.4f, 2998.6f, 2106.0f) - 44.36f) < 0.01f);
    }
}
