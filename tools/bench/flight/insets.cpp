// `flbench core --insets` (PANELPAD, 5 Dec 2026; the maintainer, 4 Dec 23:15: "every panel's overall content had equal
// spacing to the edges"; 22:05: no text over the outline; studies.h): each panel in the house's outline (the kinds that draw
// it: h2_panels_*.cpp PaintCard, PaintList, PaintWeapons) measured on two pictures on black - the frame, and the panel's chrome
// alone (the house's panel at its box, by a painter of its own, as the kind draws it first); a pixel the frame lights more
// than the chrome by kInkOver in any channel is its content's ink (a word's glow under that is not). Per panel: the ink's box
// against the outline's (left, top, right, bottom, u), the nearest ink to each side of the outline by the true distance (a
// cut corner or a slanted side its own), the ink nearer than the frame's inner line (kInnerLineU, h2_paint.cpp Panel) and
// outside the outline, counted; its core (lit over the chrome by kCoreOver: the shapes and letters without most of their
// glow) boxed the same way. Then the screen space: each shown element's box (% of the screen), the area every two share
// (px2; the arch by its circle, as the frame places it) and the nearest two boxes' gap. A measure (report-only); `maskPng`:
// the ink white over the chrome at half light.
#include "studies.h"

#include "../fldl_write.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace flight
{
namespace
{
constexpr float kInkOver = 0.35f, kCoreOver = 0.7f, kInnerLineU = 8;
}
double SharedArea(const Box& a, const h2::ElementOut& e)
{
    const float x0 = std::max(a.x0, e.x0), y0 = std::max(a.y0, e.y0), x1 = std::min(a.x1, e.x1), y1 = std::min(a.y1, e.y1);
    if (x1 <= x0 || y1 <= y0)
        return 0;
    if (!e.circle)
        return static_cast<double>(x1 - x0) * (y1 - y0);
    double n = 0; // (sampled per pixel inside the boxes' overlap)
    for (float y = floorf(y0) + 0.5f; y < y1; ++y)
        for (float x = floorf(x0) + 0.5f; x < x1; ++x)
            n += (x - e.cx) * (x - e.cx) + (y - e.cy) * (y - e.cy) <= e.r * e.r;
    return n;
}
std::string Insets(const h2::Frame& fr, int W, int H, const h2::FontSource& fonts, const Pictures* host, const std::string& maskPng, std::string& undone)
{
    std::string r;
    int measured = 0; // (the panels)
    char buf[512];
    const std::vector<uint32_t> full = Render(fr, W, H, {}, 0, 0, host);
    std::vector<uint32_t> mask(static_cast<size_t>(W) * H, 0xFF000000u);
    const float u = fr.U(), b = H / 1080.0f;
    snprintf(buf, sizeof buf, "insets (u = %.3f px; the smallest word %d px em, the smallest label %.1f px; ink: lit over the chrome by %.2f; the inner line at %.0f u):\n", u,
             fr.atlas.SmallestEm(), h2::SmallestPx(u), kInkOver, kInnerLineU);
    r += buf;
    for (const h2::ElementOut& e : fr.els)
    {
        if (!e.shown || !e.row || !(e.row->kind == h2::kElCard || e.row->kind == h2::kElList || e.row->kind == h2::kElWeapons))
            continue;
        h2::Atlas ca;
        h2::Lists cl;
        h2::Painter cp(cl, ca, fonts, fr.LookNow(), u, 17 * u, b);
        cp.SetScene(fr.SceneNow()), cp.Into({e.x0, e.y0, e.x1, e.y1}), cp.Stand(e.side);
        const float ox0 = e.x0 + cp.Reach(0), oy0 = e.y0 + cp.Reach(1), ox1 = e.x1 - cp.Reach(2), oy1 = e.y1 - cp.Reach(3);
        cp.HousePanel(ox0, oy0, ox1, oy1);
        const std::vector<h2::P> ol = cp.Outline(ox0, oy0, ox1, oy1);
        Image ci;
        ci.W = W, ci.H = H, ci.px.assign(static_cast<size_t>(W) * H * 3, 0.0f);
        ExecuteLists(cl, ca, ci);
        // the outline's sides: level (top, bottom), upright (left, right), else slanted (a cut corner, a side's point)
        const size_t n = ol.size();
        std::vector<int> side(n);
        const float mx = (ox0 + ox1) / 2, my = (oy0 + oy1) / 2;
        for (size_t i = 0; i < n; ++i)
        {
            const h2::P a = ol[i], c = ol[(i + 1) % n];
            side[i] = fabsf(a.y - c.y) < 0.5f ? (a.y < my ? 1 : 3) : fabsf(a.x - c.x) < 0.5f ? (a.x < mx ? 0 : 2) : 4;
        }
        float near[5] = {1e9f, 1e9f, 1e9f, 1e9f, 1e9f};
        int ix0 = W, iy0 = H, ix1 = -1, iy1 = -1, kx0 = W, ky0 = H, kx1 = -1, ky1 = -1;
        long long ink = 0, inner = 0, outside = 0;
        const int bx0 = std::max(0, static_cast<int>(floorf(e.x0))), by0 = std::max(0, static_cast<int>(floorf(e.y0)));
        const int bx1 = std::min(W, static_cast<int>(ceilf(e.x1))), by1 = std::min(H, static_cast<int>(ceilf(e.y1)));
        for (int y = by0; y < by1; ++y)
            for (int x = bx0; x < bx1; ++x)
            {
                const size_t i = static_cast<size_t>(y) * W + x;
                const uint32_t f = full[i];
                const float fa[3] = {((f >> 16) & 0xFF) / 255.0f, ((f >> 8) & 0xFF) / 255.0f, (f & 0xFF) / 255.0f};
                float d = 0;
                for (int k = 0; k < 3; ++k)
                    d = std::max(d, fa[k] - ci.px[i * 3 + k]);
                auto q = [&](float v) { return static_cast<uint32_t>(std::min(1.0f, std::max(0.0f, v)) * 255.0f + 0.5f); };
                if (d < kInkOver)
                {
                    mask[i] = 0xFF000000u | q(ci.px[i * 3] / 2) << 16 | q(ci.px[i * 3 + 1] / 2) << 8 | q(ci.px[i * 3 + 2] / 2);
                    continue;
                }
                mask[i] = 0xFFFFFFFFu;
                ++ink, ix0 = std::min(ix0, x), iy0 = std::min(iy0, y), ix1 = std::max(ix1, x + 1), iy1 = std::max(iy1, y + 1);
                if (d >= kCoreOver)
                    kx0 = std::min(kx0, x), ky0 = std::min(ky0, y), kx1 = std::max(kx1, x + 1), ky1 = std::max(ky1, y + 1);
                const float px = x + 0.5f, py = y + 0.5f;
                bool in = false; // (crossings of a ray to the right: inside on an odd count; the outline need not be convex)
                float dmin = 1e9f;
                for (size_t k = 0; k < n; ++k)
                {
                    const h2::P a = ol[k], c = ol[(k + 1) % n];
                    if ((a.y > py) != (c.y > py) && px < a.x + (py - a.y) * (c.x - a.x) / (c.y - a.y))
                        in = !in;
                    const float ex = c.x - a.x, ey = c.y - a.y, l2 = ex * ex + ey * ey;
                    const float t = l2 > 0 ? std::max(0.0f, std::min(1.0f, ((px - a.x) * ex + (py - a.y) * ey) / l2)) : 0;
                    const float dd = hypotf(px - (a.x + t * ex), py - (a.y + t * ey));
                    near[side[k]] = std::min(near[side[k]], dd), dmin = std::min(dmin, dd);
                }
                outside += !in, inner += in && dmin < kInnerLineU * u;
            }
        if (!ink)
        {
            r += "  " + std::string(e.row->id) + ": no ink\n";
            continue;
        }
        auto f1 = [&](float v) {
            char t[24];
            if (v > 1e8f)
                return std::string("-");
            snprintf(t, sizeof t, "%.1f", v / u);
            return std::string(t);
        };
        const float il = ix0 - ox0, it = iy0 - oy0, ir = ox1 - ix1, ib = oy1 - iy1;
        const float lo = std::min(std::min(il, ir), std::min(it, ib)), hi = std::max(std::max(il, ir), std::max(it, ib));
        const float kl = kx0 - ox0, kt = ky0 - oy0, kr = ox1 - kx1, kb = oy1 - ky1;
        const float klo = std::min(std::min(kl, kr), std::min(kt, kb)), khi = std::max(std::max(kl, kr), std::max(kt, kb));
        snprintf(buf, sizeof buf,
                 "  %-8s outline %.0f,%.0f-%.0f,%.0f  ink box in from it: left %s top %s right %s bottom %s u (spread %s u)  core: left %s top %s "
                 "right %s bottom %s u (spread %s u)  nearest ink to the left %s top %s right %s bottom %s slanted %s u  ink under the inner line "
                 "%lld px, outside %lld px%s\n",
                 e.row->id, ox0, oy0, ox1, oy1, f1(il).c_str(), f1(it).c_str(), f1(ir).c_str(), f1(ib).c_str(), f1(hi - lo).c_str(),
                 kx1 < 0 ? "-" : f1(kl).c_str(), kx1 < 0 ? "-" : f1(kt).c_str(), kx1 < 0 ? "-" : f1(kr).c_str(), kx1 < 0 ? "-" : f1(kb).c_str(),
                 kx1 < 0 ? "-" : f1(khi - klo).c_str(), f1(near[0]).c_str(), f1(near[1]).c_str(), f1(near[2]).c_str(), f1(near[3]).c_str(),
                 f1(near[4]).c_str(), inner, outside, inner || outside ? "  TOUCHES" : "");
        r += buf, ++measured;
    }
    if (!measured)
        undone += "--insets: no panel with ink to measure; ";
    // the screen space
    double sum = 0;
    float gapMin = 1e9f;
    std::string gapPair;
    r += "space:";
    for (const h2::ElementOut& e : fr.els)
        if (e.shown && e.row)
        {
            const double a = 100.0 * (e.x1 - e.x0) * (e.y1 - e.y0) / (static_cast<double>(W) * H);
            sum += a;
            snprintf(buf, sizeof buf, " %s %.2f%%", e.row->id, a);
            r += buf;
        }
    snprintf(buf, sizeof buf, " (boxes' sum %.2f%%)\n", sum);
    r += buf;
    std::string shares;
    for (size_t i = 0; i < fr.els.size(); ++i)
        for (size_t j = i + 1; j < fr.els.size(); ++j)
        {
            const h2::ElementOut &p = fr.els[i], &q = fr.els[j];
            if (!p.shown || !q.shown || !p.row || !q.row)
                continue;
            const h2::ElementOut& boxOne = p.circle ? q : p;
            const h2::ElementOut& other = p.circle ? p : q;
            if (boxOne.circle) // (two circles: none here)
                continue;
            const double a = SharedArea(Box{boxOne.x0, boxOne.y0, boxOne.x1, boxOne.y1}, other);
            if (a > 0)
                shares += " " + std::string(p.row->id) + " x " + q.row->id + " " + std::to_string(static_cast<long long>(a + 0.5));
            if (!p.circle && !q.circle)
            {
                const float dx = std::max({q.x0 - p.x1, p.x0 - q.x1, 0.0f}), dy = std::max({q.y0 - p.y1, p.y0 - q.y1, 0.0f});
                const float g = dx > 0 && dy > 0 ? hypotf(dx, dy) : std::max(dx, dy);
                if (g < gapMin)
                    gapMin = g, gapPair = std::string(p.row->id) + " - " + q.row->id;
            }
        }
    snprintf(buf, sizeof buf, "  shared (px2):%s; the nearest two boxes: %s %.0f px\n", shares.empty() ? " none" : shares.c_str(), gapPair.c_str(), gapMin);
    r += buf;
    if (!maskPng.empty() && !fldl::WriteFile(maskPng, fldl::PngBytes(W, H, mask, "flbench core insets")))
        undone += "cannot write " + maskPng + "; ";
    return r;
}
} // namespace flight
