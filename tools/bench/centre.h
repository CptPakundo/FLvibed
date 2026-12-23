// FLvibed design bench - two numbers per drawn flight frame for the design sheets (ideas bundle 5, idea 1; GitHub 86):
// "centre cover", how much of the disc round the crosshair the HUD covers, and "eye travel", how far from the crosshair
// the values a pilot reads in a fight stand. Report numbers only: the weights are a judgement, printed with every report,
// and nothing gates on them (`flbench centre`, bench.cpp).
//
// Centre cover: the over pass's triangles (the kit's lists are triangle lists, three vertices each; a triangle whose three
// vertices are transparent is skipped) rasterised at pixel centres inside the disc of radius kCoverR x H round the
// crosshair; the share of the disc's pixels any triangle covers. A glyph counts its whole quad (its transparent texels
// too) and a plate its whole fill: the drawn area, an upper bound on the ink. The crosshair is the screen's centre (the
// ring's centre: modules\hud\src\hud2_layout.h `L.cx = W / 2, L.cy = H / 2`).
//
// Eye travel: per value (kReads), the nearest drawn item whose tag begins with one of its tags (the kit's recorder,
// core\ui\hud2_kit.h Drawn; an item drawn under kVisibleAlpha is not read); its distance from the crosshair to the
// item's centre (an arc: the point at its middle angle on its radius), in units of H. The weighted mean over the values
// the frame draws; a value it does not draw is named, not counted.
#pragma once
#include "../../core/ui/hud2_kit.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace benchcentre
{
constexpr float kCoverR = 0.25f;      // the disc's radius, x H
constexpr float kVisibleAlpha = 0.05f; // an item drawn fainter is not read (the layout sweep's threshold: hud2_sweep.h)

struct Read
{
    const char* name;
    float weight;
    const char* tags[3]; // tag prefixes ("ship" matches "ship" and "ship.row"); nullptr ends
};
// The values read in a fight, and their weights (a judgement: printed, never gated on).
constexpr Read kReads[] = {
    {"shield", 2.0f, {"ring.shield", "ship", nullptr}},
    {"hull", 2.0f, {"ring.hull", "ship", nullptr}},
    {"speed", 1.0f, {"ring.speed", nullptr, nullptr}},
    {"target", 1.5f, {"card", "target.card", nullptr}},
    {"alert", 1.0f, {"alert", nullptr, nullptr}},
};
constexpr int kReadCount = sizeof kReads / sizeof kReads[0];

inline bool TagIs(const char* tag, const char* prefix)
{
    const size_t n = strlen(prefix);
    return tag && strncmp(tag, prefix, n) == 0 && (tag[n] == 0 || tag[n] == '.');
}

// The share (0..1) of the disc round (cx, cy) of radius r that the triangles cover. `xy` holds x, y per vertex, three
// vertices a triangle; `alpha` each vertex's alpha byte (a triangle with all three 0 is skipped).
inline float Cover(const std::vector<float>& xy, const std::vector<unsigned char>& alpha, float cx, float cy, float r)
{
    const int x0 = (int)std::floor(cx - r), y0 = (int)std::floor(cy - r), n = (int)std::ceil(2 * r) + 1;
    if (n <= 0 || r <= 0)
        return 0;
    std::vector<unsigned char> hit((size_t)n * n, 0), in((size_t)n * n, 0);
    size_t disc = 0;
    for (int j = 0; j < n; ++j)
        for (int i = 0; i < n; ++i)
        {
            const float dx = x0 + i + 0.5f - cx, dy = y0 + j + 0.5f - cy;
            if (dx * dx + dy * dy <= r * r)
                in[(size_t)j * n + i] = 1, ++disc;
        }
    const size_t tris = std::min(xy.size() / 6, alpha.size() / 3);
    for (size_t t = 0; t < tris; ++t)
    {
        if (!alpha[t * 3] && !alpha[t * 3 + 1] && !alpha[t * 3 + 2])
            continue;
        const float ax = xy[t * 6], ay = xy[t * 6 + 1], bx = xy[t * 6 + 2], by = xy[t * 6 + 3], qx = xy[t * 6 + 4], qy = xy[t * 6 + 5];
        const float area = (bx - ax) * (qy - ay) - (by - ay) * (qx - ax);
        if (!(std::fabs(area) > 1e-6f)) // (degenerate, or not finite)
            continue;
        const int i0 = std::max(0, (int)std::floor(std::min({ax, bx, qx})) - x0), i1 = std::min(n - 1, (int)std::ceil(std::max({ax, bx, qx})) - x0);
        const int j0 = std::max(0, (int)std::floor(std::min({ay, by, qy})) - y0), j1 = std::min(n - 1, (int)std::ceil(std::max({ay, by, qy})) - y0);
        for (int j = j0; j <= j1; ++j)
            for (int i = i0; i <= i1; ++i)
            {
                const size_t k = (size_t)j * n + i;
                if (!in[k] || hit[k])
                    continue;
                const float px = x0 + i + 0.5f, py = y0 + j + 0.5f;
                const float e0 = (bx - ax) * (py - ay) - (by - ay) * (px - ax), e1 = (qx - bx) * (py - by) - (qy - by) * (px - bx),
                            e2 = (ax - qx) * (py - qy) - (ay - qy) * (px - qx);
                if ((e0 >= 0 && e1 >= 0 && e2 >= 0) || (e0 <= 0 && e1 <= 0 && e2 <= 0))
                    hit[k] = 1;
            }
    }
    size_t covered = 0;
    for (size_t k = 0; k < hit.size(); ++k)
        covered += hit[k];
    return disc ? (float)covered / (float)disc : 0;
}

// An item's centre (an arc: its middle angle on its radius; the kit's angles are degrees, 0 = 3 o'clock, clockwise on
// screen, as hud2_kit.h's arcs draw them).
inline void Centre(const hud2kit::Drawn& d, float& x, float& y)
{
    if (d.kind == 'A' && d.r > 0)
    {
        const float m = (d.a0 + d.a1) * 0.5f * 3.14159265f / 180.0f;
        x = d.cx + d.r * std::cos(m), y = d.cy + d.r * std::sin(m);
        return;
    }
    x = (d.x0 + d.x1) * 0.5f, y = (d.y0 + d.y1) * 0.5f;
}

struct Travel
{
    float mean = -1;             // the weighted mean distance (x H); -1: no value drawn
    float dist[kReadCount] = {}; // per value (x H); -1 not drawn
    float weights = 0;           // the weights of the values drawn
};
inline Travel EyeTravel(const std::vector<hud2kit::Drawn>& items, float cx, float cy, float H)
{
    Travel t;
    float sum = 0;
    for (int r = 0; r < kReadCount; ++r)
    {
        float best = -1;
        for (const hud2kit::Drawn& d : items)
        {
            if (d.alpha < kVisibleAlpha)
                continue;
            bool match = false;
            for (const char* p : kReads[r].tags)
                match = match || (p && TagIs(d.tag, p));
            if (!match)
                continue;
            float x, y;
            Centre(d, x, y);
            const float dist = std::hypot(x - cx, y - cy) / H;
            if (std::isfinite(dist) && (best < 0 || dist < best))
                best = dist;
        }
        t.dist[r] = best;
        if (best >= 0)
            sum += best * kReads[r].weight, t.weights += kReads[r].weight;
    }
    t.mean = t.weights > 0 ? sum / t.weights : -1;
    return t;
}

// ---------------------------------------------------------------- ink (`flbench ink`; ideas bundle 14 idea 1, GitHub 86)
// The measures audit 170_ section 4 listed and bundle 14 added, so "obscures less while staying there" is a number:
//   - ink: per pixel the over pass composited as it blends, 1 - prod(1 - a) over the triangles covering the pixel centre,
//     a = the vertex alpha (interpolated) x the texture's alpha at the interpolated texel (nearest): a glyph's clear
//     texels count nothing, where Cover counts its whole quad. A layer whose texture's pixels the bench lacks counts a = the
//     vertex alpha (an upper bound, counted in the report). Mean ink over a region = its "effective cover" (area x opacity).
//   - the lower-centre band (x 0.30-0.70 W, y 0.62-1.00 H; 170_ (b)): cover (any triangle, as Cover) and ink.
//   - scene ink in the band: the band's ink outside the player's ship, over the band's pixels outside it (170_ (d)). The
//     ship is an ESTIMATE: an ellipse at (0.5 W, kShipCy H), half-axes kShipRx x kShipRy H, read from chase-view frames of a
//     light fighter at 16:9 (bundle 14 idea 1 risk: both numbers are reported).
//   - fixed ink in the sightline: the disc's ink split by the recorder's items into marks tied to a scene object
//     (kTiedTags: the target's marks, the other objects' marks) and fixed ones (all else: the ring, its numerals, panels).
//     A pixel counts as tied when it lies in a tied item's box (+1 px); the rest of the disc's ink is fixed (an
//     approximation: the triangles carry no tag).
//   - reading ratio per drawn text = its size (em, px) / the distance of its box's centre from the crosshair (px): the size
//     a text needs grows in step with that distance (Anstis 1974), so a lower ratio is harder to read without moving the
//     eye. The ring's own numerals (tags "ring...") are the baseline; no absolute limit is claimed.
constexpr float kBandX0 = 0.30f, kBandX1 = 0.70f, kBandY0 = 0.62f, kBandY1 = 1.00f; // x W, y H
constexpr float kShipCy = 0.80f, kShipRx = 0.16f, kShipRy = 0.08f;                     // x H (an estimate: above)
constexpr const char* kTiedTags[] = {"target.mark", "target.others"};

struct AlphaTex
{
    int w = 0, h = 0;
    const unsigned* argb = nullptr; // 0xAARRGGBB, w x h top-down; null: alpha 1
};
struct InkTri
{
    float x[3], y[3], u[3], v[3], a[3]; // a: 0..1
    AlphaTex tex;
};

// The over pass's ink per pixel (W x H, row-major), and whether any triangle touched the pixel (Cover's sense).
inline void InkMap(int W, int H, const std::vector<InkTri>& tris, std::vector<float>& ink, std::vector<unsigned char>& any)
{
    ink.assign((size_t)W * H, 0.0f);
    any.assign((size_t)W * H, 0);
    for (const InkTri& t : tris)
    {
        const float area = (t.x[1] - t.x[0]) * (t.y[2] - t.y[0]) - (t.y[1] - t.y[0]) * (t.x[2] - t.x[0]);
        if (!(std::fabs(area) > 1e-6f) || !(t.a[0] > 0 || t.a[1] > 0 || t.a[2] > 0))
            continue;
        const int i0 = std::max(0, (int)std::floor(std::min({t.x[0], t.x[1], t.x[2]}))), i1 = std::min(W - 1, (int)std::ceil(std::max({t.x[0], t.x[1], t.x[2]})));
        const int j0 = std::max(0, (int)std::floor(std::min({t.y[0], t.y[1], t.y[2]}))), j1 = std::min(H - 1, (int)std::ceil(std::max({t.y[0], t.y[1], t.y[2]})));
        for (int j = j0; j <= j1; ++j)
            for (int i = i0; i <= i1; ++i)
            {
                // (the sample point is nudged off the pixel centre by a sliver, so a pixel on the shared diagonal of a quad's
                // two triangles falls in one of them, not both: blended twice, a half-alpha quad would ink 0.75 there)
                const float px = i + 0.5f + 1.3e-3f, py = j + 0.5f + 2.9e-3f;
                // barycentric weights: w0 for vertex 0 (the edge 1-2's side), and so on
                const float w0 = ((t.x[2] - t.x[1]) * (py - t.y[1]) - (t.y[2] - t.y[1]) * (px - t.x[1])) / area,
                            w1 = ((t.x[0] - t.x[2]) * (py - t.y[2]) - (t.y[0] - t.y[2]) * (px - t.x[2])) / area, w2 = 1 - w0 - w1;
                if (w0 < 0 || w1 < 0 || w2 < 0)
                    continue;
                float a = w0 * t.a[0] + w1 * t.a[1] + w2 * t.a[2];
                if (t.tex.argb && t.tex.w > 0 && t.tex.h > 0)
                {
                    const float u = w0 * t.u[0] + w1 * t.u[1] + w2 * t.u[2], v = w0 * t.v[0] + w1 * t.v[1] + w2 * t.v[2];
                    const int tx = std::clamp((int)std::floor(u * t.tex.w), 0, t.tex.w - 1), ty = std::clamp((int)std::floor(v * t.tex.h), 0, t.tex.h - 1);
                    a *= (float)(t.tex.argb[(size_t)ty * t.tex.w + tx] >> 24) / 255.0f;
                }
                const size_t k = (size_t)j * W + i;
                any[k] = 1;
                if (a > 0)
                    ink[k] = 1 - (1 - ink[k]) * (1 - std::min(1.0f, a));
            }
    }
}

inline bool Tied(const char* tag)
{
    for (const char* p : kTiedTags)
        if (TagIs(tag, p))
            return true;
    return false;
}

struct InkOut
{
    float discCover = 0, discInk = 0, discFixed = 0, discTied = 0; // the disc r kCoverR H round the crosshair: shares of it
    float bandCover = 0, bandInk = 0, bandScene = 0;               // the lower-centre band; scene = outside the ship estimate
};
inline InkOut InkMeasures(int W, int H, const std::vector<float>& ink, const std::vector<unsigned char>& any,
                          const std::vector<hud2kit::Drawn>& items)
{
    InkOut o;
    const float cx = W * 0.5f, cy = H * 0.5f, r = kCoverR * H;
    std::vector<const hud2kit::Drawn*> tied;
    for (const hud2kit::Drawn& d : items)
        if (d.alpha >= kVisibleAlpha && Tied(d.tag))
            tied.push_back(&d);
    double disc = 0, dAny = 0, dInk = 0, dTied = 0, band = 0, bAny = 0, bInk = 0, scene = 0, sInk = 0;
    const float bx0 = kBandX0 * W, bx1 = kBandX1 * W, by0 = kBandY0 * H, by1 = kBandY1 * H;
    const float scx = W * 0.5f, scy = kShipCy * H, srx = kShipRx * H, sry = kShipRy * H;
    for (int j = 0; j < H; ++j)
        for (int i = 0; i < W; ++i)
        {
            const float px = i + 0.5f, py = j + 0.5f;
            const size_t k = (size_t)j * W + i;
            if ((px - cx) * (px - cx) + (py - cy) * (py - cy) <= r * r)
            {
                ++disc, dAny += any[k], dInk += ink[k];
                if (ink[k] > 0)
                    for (const hud2kit::Drawn* d : tied)
                        if (px >= d->x0 - 1 && px <= d->x1 + 1 && py >= d->y0 - 1 && py <= d->y1 + 1)
                        {
                            dTied += ink[k];
                            break;
                        }
            }
            if (px >= bx0 && px < bx1 && py >= by0 && py < by1)
            {
                ++band, bAny += any[k], bInk += ink[k];
                const float ex = (px - scx) / srx, ey = (py - scy) / sry;
                if (ex * ex + ey * ey > 1)
                    ++scene, sInk += ink[k];
            }
        }
    if (disc > 0)
        o.discCover = (float)(dAny / disc), o.discInk = (float)(dInk / disc), o.discTied = (float)(dTied / disc), o.discFixed = (float)((dInk - dTied) / disc);
    if (band > 0)
        o.bandCover = (float)(bAny / band), o.bandInk = (float)(bInk / band);
    if (scene > 0)
        o.bandScene = (float)(sInk / scene);
    return o;
}

struct TextRatio
{
    float ratio;     // size / distance (both px)
    bool ring;       // the ring's own numerals (the baseline)
    const char* tag; // the recorder's
};
// Every drawn text's reading ratio (texts drawn under kVisibleAlpha, or at the crosshair itself, are skipped).
inline std::vector<TextRatio> ReadingRatios(const std::vector<hud2kit::Drawn>& items, float cx, float cy)
{
    std::vector<TextRatio> out;
    for (const hud2kit::Drawn& d : items)
    {
        if (d.kind != 'T' || d.alpha < kVisibleAlpha || !(d.size > 0))
            continue;
        const float dist = std::hypot((d.x0 + d.x1) * 0.5f - cx, (d.y0 + d.y1) * 0.5f - cy);
        if (!(dist >= 1) || !std::isfinite(dist))
            continue;
        out.push_back({d.size / dist, TagIs(d.tag, "ring"), d.tag});
    }
    return out;
}
} // namespace benchcentre
