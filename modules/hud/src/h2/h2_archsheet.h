// The arch's moving lights baked into sheets (h2_paint.h Atlas::SheetPlace; drawn by h2_arch.cpp): what never changes while a
// shield breaks or a cell is lost - a shape - is added up once, with the chrome, and each frame sends only what does: where
// it lies, how large and how bright. Two shapes:
// - A BURST'S THROWN PICTURE with its echoes (reticle_view.cpp DrawBursts' passes): a lost cell throws its picture and larger,
//   fainter copies of it, each soft at its edges. In the picture's own measure the copies keep their places at every age, so
//   they are one shape: the hit's all about one middle (BurstCell), the break's each a step further out (BurstArc);
// - THE SHIELD'S CELLS in the break - their bodies, their rims, their pattern's copy - as the painter draws them, laid out
//   straight: x along the arch by the angle round its centre, y out from it. The white-hot catch (holo::Lit over every cell)
//   is a strip of the bodies and one of the rims, a lost cell its own piece of the copy.
// Coverages only (0..1, row by row): no atlas, no painter, no clock, no state.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_kinds.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace h2
{
// ---- the thrown picture and its echoes: how much larger and how bright each is, of the first
constexpr int kEchoes = 3;
constexpr float kEchoGrow[kEchoes] = {1.0f, 1.4f, 1.9f}, kEchoLight[kEchoes] = {1.0f, 0.5f, 0.3f};
// a picture (its light 0..1, row 0 its outer edge) laid over each copy; none: the plain soft shape
struct ThrownPic
{
    const std::vector<float>* light = nullptr;
    int w = 0, h = 0;
};
struct Thrown
{
    int echoes = 0;  // the copies, the first with them
    bool out = false; // each a step further out (the break's), else all about one middle
    float step = 0;  // that step, of a copy's own depth (reticle_view.h CellArc::step)
    float Grow() const { return kEchoGrow[echoes - 1]; } // the sheet's half length (and the middle kind's half depth), of the first's
    float Low(int i) const { return out ? 2 * step * (kEchoGrow[i] - 1) : -kEchoGrow[i]; } // copy i's inner edge, in the first's half depths
    float Bottom() const { return out ? 0.0f : -Grow(); }
    float Top() const { return Low(echoes - 1) + 2 * Grow(); }
    // soft at the edges: whole to half way out, then straight down to 0
    static float Soft(float t) { return std::max(0.0f, std::min(1.0f, 2 * (1 - fabsf(t)))); }
    // the copies' light at `along` (the first's half lengths from the middle) and `across` (half depths, outward), their sum
    float At(float along, float across, const ThrownPic& pic = ThrownPic()) const
    {
        float sum = 0;
        for (int i = 0; i < echoes; ++i)
        {
            const float g = kEchoGrow[i], a = along / g, w = (across - Low(i)) / g - 1;
            const float soft = kEchoLight[i] * Soft(a) * Soft(w);
            if (!(soft > 0))
                continue;
            float c = 1;
            if (pic.light)
            {
                const float x = std::max(0.0f, (0.5f + 0.5f * a) * pic.w - 0.5f), y = std::max(0.0f, (0.5f - 0.5f * w) * pic.h - 0.5f);
                const int x0 = std::min(pic.w - 1, static_cast<int>(x)), y0 = std::min(pic.h - 1, static_cast<int>(y));
                const int x1 = std::min(pic.w - 1, x0 + 1), y1 = std::min(pic.h - 1, y0 + 1);
                const float fx = x - x0, fy = y - y0;
                auto t = [&](int xx, int yy) { return (*pic.light)[static_cast<size_t>(yy) * pic.w + xx]; };
                c = (t(x0, y0) * (1 - fx) + t(x1, y0) * fx) * (1 - fy) + (t(x0, y1) * (1 - fx) + t(x1, y1) * fx) * fy;
            }
            sum += soft * c;
        }
        return sum;
    }
    // the most light its plain shape has anywhere: what a texel of 1 stands for (the picture's light is 1 at most)
    float Most() const
    {
        float most = 0;
        for (int i = 0; i <= 256; ++i)
            most = std::max(most, At(0, Bottom() + (Top() - Bottom()) * i / 256));
        return std::max(1e-3f, most);
    }
    // w x h texels over the whole shape, row 0 its outer edge, of Most()
    std::vector<float> Sheet(int w, int h, const ThrownPic& pic) const
    {
        const float most = Most();
        std::vector<float> s;
        s.reserve(static_cast<size_t>(w) * h);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                s.push_back(At(Grow() * (2.0f * x / (w - 1) - 1), Top() + (Bottom() - Top()) * y / (h - 1), pic) / most);
        return s;
    }
};

// ---- the cells, laid out straight
struct ArcBox // what the sheet covers: the angles from the crown (+ right) and the radii round the arch's centre
{
    float cx = 0, cy = 0, t0 = 0, t1 = 0, r0 = 0, r1 = 0;
};
// the cells `from` .. `to` - 1 of them (none: an empty box)
inline ArcBox CellsBox(const std::vector<CellShape>& cells, size_t from, size_t to, float cx, float cy)
{
    ArcBox b{cx, cy, 1e9f, -1e9f, 1e9f, 0};
    for (size_t i = from; i < to && i < cells.size(); ++i)
        for (const P& p : cells[i].outline)
        {
            const float t = atan2f(p.x - cx, cy - p.y), r = hypotf(p.x - cx, p.y - cy);
            b.t0 = std::min(b.t0, t), b.t1 = std::max(b.t1, t), b.r0 = std::min(b.r0, r), b.r1 = std::max(b.r1, r);
        }
    return b;
}
// all of them, `pad` px round
inline ArcBox ArcBoxOf(const std::vector<CellShape>& cells, float cx, float cy, float pad)
{
    ArcBox b = CellsBox(cells, 0, cells.size(), cx, cy);
    // (a straight side between two corners passes nearer the centre than they do: a cell's sagitta)
    b.r0 -= pad + 1, b.r1 += pad, b.t0 -= pad / std::max(1.0f, b.r0), b.t1 += pad / std::max(1.0f, b.r0);
    return b;
}
// what the painter drew into an adding list, as the light on w x h texels over `b` (row 0 the outer edge): each triangle's
// alpha x its atlas texel's (`tex`, texW x texH), at four points a texel; so a baked shape is the painter's own, to its edges
inline std::vector<float> ArcBake(const std::vector<V>& list, const std::vector<uint32_t>& tex, int texW, int texH, const ArcBox& b, int w, int h)
{
    std::vector<float> s(static_cast<size_t>(w) * h, 0.0f);
    const float dt = (b.t1 - b.t0) / (w - 1), dr = (b.r1 - b.r0) / (h - 1);
    auto texel = [&](float u, float v) {
        const float x = std::max(0.0f, u * texW - 0.5f), y = std::max(0.0f, v * texH - 0.5f);
        const int x0 = std::min(texW - 1, static_cast<int>(x)), y0 = std::min(texH - 1, static_cast<int>(y));
        const int x1 = std::min(texW - 1, x0 + 1), y1 = std::min(texH - 1, y0 + 1);
        const float fx = x - x0, fy = y - y0;
        auto a = [&](int xx, int yy) { return static_cast<float>(tex[static_cast<size_t>(yy) * texW + xx] >> 24); };
        return ((a(x0, y0) * (1 - fx) + a(x1, y0) * fx) * (1 - fy) + (a(x0, y1) * (1 - fx) + a(x1, y1) * fx) * fy) / 255;
    };
    for (size_t i = 0; i + 3 <= list.size(); i += 3)
    {
        const V* p = &list[i];
        const float area = (p[1].x - p[0].x) * (p[2].y - p[0].y) - (p[2].x - p[0].x) * (p[1].y - p[0].y);
        if (!(fabsf(area) > 1e-6f))
            continue;
        float t0 = 1e9f, t1 = -1e9f, r0 = 1e9f, r1 = 0;
        for (int k = 0; k < 3; ++k)
        {
            const float t = atan2f(p[k].x - b.cx, b.cy - p[k].y), r = hypotf(p[k].x - b.cx, p[k].y - b.cy);
            t0 = std::min(t0, t), t1 = std::max(t1, t), r0 = std::min(r0, r), r1 = std::max(r1, r);
        }
        r0 *= cosf((t1 - t0) / 2); // (a side passes nearer the centre than its ends)
        const int x0 = std::max(0, static_cast<int>((t0 - b.t0) / dt - 1)), x1 = std::min(w - 1, static_cast<int>((t1 - b.t0) / dt + 2));
        const int y0 = std::max(0, static_cast<int>((b.r1 - r1) / dr - 1)), y1 = std::min(h - 1, static_cast<int>((b.r1 - r0) / dr + 2));
        for (int n = 0; n < 4; ++n)
            for (int x = x0; x <= x1; ++x)
            {
                const float t = b.t0 + dt * (x + (n % 2 ? 0.25f : -0.25f)), sn = sinf(t), cs = cosf(t);
                for (int y = y0; y <= y1; ++y)
                {
                    const float r = b.r1 - dr * (y + (n / 2 ? 0.25f : -0.25f)), qx = b.cx + r * sn - p[0].x, qy = b.cy - r * cs - p[0].y;
                    const float k1 = (qx * (p[2].y - p[0].y) - (p[2].x - p[0].x) * qy) / area, k2 = ((p[1].x - p[0].x) * qy - qx * (p[1].y - p[0].y)) / area, k0 = 1 - k1 - k2;
                    if (k0 < 0 || k1 < 0 || k2 < 0)
                        continue;
                    const float a = (k0 * (p[0].col >> 24) + k1 * (p[1].col >> 24) + k2 * (p[2].col >> 24)) / 255;
                    s[static_cast<size_t>(y) * w + x] += a * texel(k0 * p[0].u + k1 * p[1].u + k2 * p[2].u, k0 * p[0].v + k1 * p[1].v + k2 * p[2].v) / 4;
                }
            }
    }
    return s;
}
} // namespace h2
