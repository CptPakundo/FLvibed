// The design bench's two numbers per layout (tools\bench\centre.h, ideas bundle 5 idea 1): centre cover rasterises
// triangles inside the disc round the crosshair; eye travel takes the nearest drawn item of each value by its tag.
#include "test.h"

#include "../../tools/bench/centre.h"
#include "../../tools/bench/contrast.h"

#include <cmath>

namespace
{
void Quad(std::vector<float>& xy, std::vector<unsigned char>& a, float x0, float y0, float x1, float y1, unsigned char alpha)
{
    const float v[12] = {x0, y0, x1, y0, x1, y1, x0, y0, x1, y1, x0, y1};
    xy.insert(xy.end(), v, v + 12);
    a.insert(a.end(), 6, alpha);
}
hud2kit::Drawn Box(const char* tag, float x0, float y0, float x1, float y1, float alpha = 1)
{
    hud2kit::Drawn d;
    d.kind = 'S', d.tag = tag, d.x0 = x0, d.y0 = y0, d.x1 = x1, d.y1 = y1, d.alpha = alpha;
    return d;
}
} // namespace

void Test_bench_centre()
{
    using namespace benchcentre;
    // nothing drawn: 0; a quad over the whole disc: 1; the right half: about 0.5; a transparent quad: 0
    {
        std::vector<float> xy;
        std::vector<unsigned char> a;
        CHECK(Cover(xy, a, 100, 100, 50) == 0);
        Quad(xy, a, 0, 0, 200, 200, 255);
        CHECK(std::fabs(Cover(xy, a, 100, 100, 50) - 1) < 1e-6f);
        std::vector<float> half;
        std::vector<unsigned char> ha;
        Quad(half, ha, 100, 0, 200, 200, 255);
        CHECK(std::fabs(Cover(half, ha, 100, 100, 50) - 0.5f) < 0.02f);
        std::vector<float> clear;
        std::vector<unsigned char> ca;
        Quad(clear, ca, 0, 0, 200, 200, 0);
        CHECK(Cover(clear, ca, 100, 100, 50) == 0);
        // two overlapping quads count once; a quad outside the disc counts nothing
        Quad(half, ha, 100, 0, 200, 200, 255);
        Quad(half, ha, 300, 300, 400, 400, 255);
        CHECK(std::fabs(Cover(half, ha, 100, 100, 50) - 0.5f) < 0.02f);
        // a degenerate or non-finite triangle is skipped
        std::vector<float> bad = {10, 10, 10, 10, 10, 10, NAN, 0, 1, 1, 2, 2};
        std::vector<unsigned char> ba(6, 255);
        CHECK(Cover(bad, ba, 100, 100, 50) == 0);
    }
    // eye travel: the nearest item per value, by tag prefix (a dot boundary: "shipx" is not "ship"); faint items unread
    {
        const float H = 1000, cx = 500, cy = 500;
        std::vector<hud2kit::Drawn> items;
        items.push_back(Box("ship.row", 400, 880, 600, 920)); // centre 900: 0.4 H (shield and hull both)
        items.push_back(Box("shipx", 490, 490, 510, 510));
        items.push_back(Box("alert", 490, 590, 510, 610, 0.01f)); // too faint
        Travel t = EyeTravel(items, cx, cy, H);
        CHECK(std::fabs(t.dist[0] - 0.4f) < 1e-4f && std::fabs(t.dist[1] - 0.4f) < 1e-4f);
        CHECK(t.dist[2] < 0 && t.dist[3] < 0 && t.dist[4] < 0);
        CHECK(std::fabs(t.mean - 0.4f) < 1e-4f && t.weights == 4.0f);
        // an arc at 0 deg (3 o'clock) to 90 deg (6 o'clock, clockwise on screen): its middle at 45 deg below right
        hud2kit::Drawn arc;
        arc.kind = 'A', arc.tag = "ring.shield", arc.cx = cx, arc.cy = cy, arc.r = 100, arc.a0 = 0, arc.a1 = 90, arc.alpha = 1;
        float x, y;
        Centre(arc, x, y);
        CHECK(x > cx && y > cy && std::fabs(std::hypot(x - cx, y - cy) - 100) < 1e-3f);
        items.push_back(arc);
        items.push_back(Box("card", 800, 100, 900, 200)); // centre (850, 150): 0.495 H
        t = EyeTravel(items, cx, cy, H);
        CHECK(std::fabs(t.dist[0] - 0.1f) < 1e-4f);        // the arc is nearer than the ship panel
        CHECK(std::fabs(t.dist[3] - 0.49497f) < 1e-3f);
        const float want = (0.1f * 2 + 0.4f * 2 + 0.49497f * 1.5f) / 5.5f;
        CHECK(std::fabs(t.mean - want) < 1e-3f);
        CHECK(EyeTravel({}, cx, cy, H).mean < 0);
    }
    // ink (centre.h, bundle 14 idea 1): an opaque quad = ink 1 where it lies; a half-alpha quad 0.5; two half-alpha quads
    // over each other 0.75 (blended, not summed); a texture whose alpha is 0 in its left half inks only the right half;
    // the band's scene ink leaves the ship estimate out; tied ink is what lies in a target mark's box
    {
        using namespace benchcentre;
        auto quad = [](std::vector<InkTri>& out, float x0, float y0, float x1, float y1, float a, AlphaTex tex = {})
        {
            InkTri t1{{x0, x1, x1}, {y0, y0, y1}, {0, 1, 1}, {0, 0, 1}, {a, a, a}, tex};
            InkTri t2{{x0, x1, x0}, {y0, y1, y1}, {0, 1, 0}, {0, 1, 1}, {a, a, a}, tex};
            out.push_back(t1), out.push_back(t2);
        };
        const int W = 200, H = 100;
        std::vector<InkTri> tris;
        std::vector<float> ink;
        std::vector<unsigned char> any;
        quad(tris, 0, 0, 10, 10, 1);
        quad(tris, 20, 0, 30, 10, 0.5f);
        quad(tris, 40, 0, 50, 10, 0.5f);
        quad(tris, 40, 0, 50, 10, 0.5f);
        const unsigned texels[2] = {0x00FFFFFF, 0xFFFFFFFF}; // 2 x 1: left clear, right opaque
        quad(tris, 60, 0, 80, 10, 1, AlphaTex{2, 1, texels});
        InkMap(W, H, tris, ink, any);
        CHECK(std::fabs(ink[5 * W + 5] - 1) < 1e-5f && ink[5 * W + 15] == 0 && any[5 * W + 5] && !any[5 * W + 15]);
        CHECK(std::fabs(ink[5 * W + 25] - 0.5f) < 1e-5f);
        CHECK(std::fabs(ink[5 * W + 45] - 0.75f) < 1e-5f);
        CHECK(ink[5 * W + 65] == 0 && any[5 * W + 65] && std::fabs(ink[5 * W + 75] - 1) < 1e-5f);
        // the band (x 60..140, y 62..100 at 200 x 100) filled opaque: band ink 1, and the scene ink too (the ship's
        // ellipse is left out of both its ink and its pixels); a target mark's box at the centre: the disc's ink is tied
        std::vector<InkTri> band;
        quad(band, 0, 62, 200, 100, 1);
        InkMap(W, H, band, ink, any);
        InkOut o = InkMeasures(W, H, ink, any, {});
        CHECK(std::fabs(o.bandInk - 1) < 1e-5f && std::fabs(o.bandScene - 1) < 1e-5f && std::fabs(o.bandCover - 1) < 1e-5f);
        std::vector<InkTri> mark;
        quad(mark, 95, 45, 105, 55, 1);
        InkMap(W, H, mark, ink, any);
        std::vector<hud2kit::Drawn> items;
        items.push_back(Box("target.mark", 95, 45, 105, 55));
        o = InkMeasures(W, H, ink, any, items);
        CHECK(o.discInk > 0 && std::fabs(o.discTied - o.discInk) < 1e-4f && o.discFixed < 1e-4f && o.bandInk == 0);
        items[0].tag = "ring.speed"; // the same box, a fixed item: all fixed
        o = InkMeasures(W, H, ink, any, items);
        CHECK(o.discTied == 0 && std::fabs(o.discFixed - o.discInk) < 1e-5f);
        // ink only on the ship estimate: band ink > 0, scene ink 0
        std::vector<InkTri> ship;
        quad(ship, 98, 78, 102, 82, 1);
        InkMap(W, H, ship, ink, any);
        o = InkMeasures(W, H, ink, any, {});
        CHECK(o.bandInk > 0 && o.bandScene == 0);
        // reading ratio: size / distance; the ring's numerals flagged; a text at the crosshair or too faint skipped
        hud2kit::Drawn t = Box("ring.speed", 90, 60, 110, 70); // centre (100, 65): 15 px from (100, 50)
        t.kind = 'T', t.size = 6;
        hud2kit::Drawn u = Box("nav", 0, 0, 20, 10); // centre (10, 5): about 100.6 px away
        u.kind = 'T', u.size = 10;
        hud2kit::Drawn c = Box("alert", 90, 45, 110, 55);
        c.kind = 'T', c.size = 10;
        hud2kit::Drawn f = Box("card", 150, 0, 160, 10, 0.01f);
        f.kind = 'T', f.size = 10;
        const std::vector<TextRatio> r = ReadingRatios({t, u, c, f}, 100, 50);
        CHECK(r.size() == 2 && r[0].ring && std::fabs(r[0].ratio - 0.4f) < 1e-4f && !r[1].ring &&
              std::fabs(r[1].ratio - 10 / std::hypot(90.0f, 45.0f)) < 1e-4f);
    }
    // contrast (contrast.h): WCAG's endpoints; no outline and no plate is 1:1; the navy outline holds white text above
    // 4.5:1 on every grey, its worst on white; the dim label blue (0x5C80A0) falls under 3:1 on white; an opaque black
    // plate gives white text 21:1 whatever lies behind
    {
        using namespace benchcontrast;
        CHECK(std::fabs(Ratio(Lum(255, 255, 255), Lum(0, 0, 0)) - 21) < 0.01f);
        CHECK(WorstContrast(0xFFFFFFFF, false).ratio == 1);
        const Worst white = WorstContrast(0xFFFFFFFF, true);
        CHECK(white.ratio > 9 && white.ratio < 12 && white.grey == 255);
        const Worst dim = WorstContrast(0xFF5C80A0, true);
        CHECK(dim.ratio > 2.5f && dim.ratio < 3 && dim.ratio < Need(20));
        CHECK(std::fabs(WorstContrast(0xFFFFFFFF, false, {0xFF000000}).ratio - 21) < 0.01f);
        CHECK(WorstContrast(0xFFFFFFFF, false, {0x80000000}).ratio < WorstContrast(0xFFFFFFFF, false, {0x80000000, 0x80000000}).ratio);
        CHECK(Need(18.66f) == kNeedLarge && Need(18.0f) == kNeed);
    }
}
