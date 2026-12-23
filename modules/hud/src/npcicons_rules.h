// The NPC icons' game-free half (GitHub 84 + 85; design audit 146_ "Ship icons v2", build 147_): a ship's top-down
// silhouette from its own model (core\game\shipshape.h: every part's Level0 mesh at its place; here its triangles projected
// on x / z, nose up), filled into a square mask, simplified as the v2 sheet did (slits between parts
// closed, a long hull's width raised to a floor), and baked to an alpha cell at the size it is drawn (thin parts kept about
// one pixel wide); and the rank tier of a pilot's name from the factions' rank words (faction_prop.ini rank_desig). Pure:
// tests\unit\npcicons_test.cpp.
#pragma once
#include "game/shipshape.h"
#include "str.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace npcicons
{
using byte = unsigned char;


struct Tri2
{
    float x[3], y[3]; // model x (right) and z (nose = -z: up on the screen)
};

// Every triangle of a model (core\game\shipshape.h), top-down; none when it did not read.
inline std::vector<Tri2> TopDown(const shipshape::Model& m)
{
    std::vector<Tri2> out(m.tris.size() / 3);
    for (size_t t = 0; t < out.size(); ++t)
        for (size_t k = 0; k < 3; ++k)
        {
            const shipshape::P3& p = m.points[m.tris[3 * t + k]];
            out[t].x[k] = p.v[0], out[t].y[k] = p.v[2];
        }
    return out;
}

// The silhouette as a square mask (n x n, 0 / 255), simplified: slits between parts closed (a close of `closeR` pixels),
// cropped to the ship, the width raised to `widthFloor` of the length for a long hull (146_ v2: 0.5 for freighters,
// transports, capital ships; 0 for fighters), centred in the square. False: no triangle, or a degenerate span.
struct Mask
{
    int n = 0;
    std::vector<byte> px;
    float lengthM = 0, widthM = 0; // the model's own top-down size (metres)
};
inline bool Silhouette(const std::vector<Tri2>& tris, int n, float widthFloor, Mask& out, int closeR = 2)
{
    if (tris.empty() || n < 16)
        return false;
    float x0 = 1e30f, x1 = -1e30f, y0 = 1e30f, y1 = -1e30f;
    for (const Tri2& t : tris)
        for (int k = 0; k < 3; ++k)
            x0 = std::min(x0, t.x[k]), x1 = std::max(x1, t.x[k]), y0 = std::min(y0, t.y[k]), y1 = std::max(y1, t.y[k]);
    const float span = std::max(x1 - x0, y1 - y0);
    if (!(span > 1e-3f))
        return false;
    // fill: a pixel is in when its centre lies inside a triangle or within half a pixel of its edges (the trace's polygon
    // fill draws the outline too: a vertical wall seen from above is a line, and a thin spar stays)
    const int pad = closeR + 1, inner = n - 2 * pad;
    const float sc = inner / span, cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    std::vector<byte> a(size_t(n) * n, 0);
    for (const Tri2& t : tris)
    {
        float X[3], Y[3];
        for (int k = 0; k < 3; ++k)
            X[k] = n / 2.0f + (t.x[k] - cx) * sc, Y[k] = n / 2.0f + (t.y[k] - cy) * sc;
        const int bx0 = std::max(0, int(std::floor(std::min({X[0], X[1], X[2]}) - 0.5f))),
                  bx1 = std::min(n - 1, int(std::ceil(std::max({X[0], X[1], X[2]}) + 0.5f))),
                  by0 = std::max(0, int(std::floor(std::min({Y[0], Y[1], Y[2]}) - 0.5f))),
                  by1 = std::min(n - 1, int(std::ceil(std::max({Y[0], Y[1], Y[2]}) + 0.5f)));
        const float area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
        const float s = area < 0 ? -1.0f : 1.0f;
        float len[3];
        for (int e = 0; e < 3; ++e)
        {
            const int f = (e + 1) % 3;
            len[e] = std::sqrt((X[f] - X[e]) * (X[f] - X[e]) + (Y[f] - Y[e]) * (Y[f] - Y[e]));
        }
        for (int y = by0; y <= by1; ++y)
            for (int x = bx0; x <= bx1; ++x)
            {
                const float px = x + 0.5f, py = y + 0.5f;
                bool in = true;
                for (int e = 0; e < 3 && in; ++e)
                {
                    const int f = (e + 1) % 3;
                    const float ed = s * ((X[f] - X[e]) * (py - Y[e]) - (Y[f] - Y[e]) * (px - X[e]));
                    in = ed >= -0.5f * len[e]; // signed distance x length >= -half a pixel x length
                }
                if (in)
                    a[size_t(y) * n + x] = 255;
            }
    }
    // close: dilate then erode, square of radius closeR (separable)
    auto morph = [n](std::vector<byte>& m, int r, bool dilate) {
        std::vector<byte> tmp(m.size());
        for (int pass = 0; pass < 2; ++pass)
        {
            const std::vector<byte>& src = pass ? tmp : m;
            std::vector<byte>& dst = pass ? m : tmp;
            std::vector<byte> copy = src;
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                {
                    byte v = dilate ? 0 : 255;
                    for (int d = -r; d <= r; ++d)
                    {
                        const int xx = pass ? x : x + d, yy = pass ? y + d : y;
                        const byte s = (xx < 0 || yy < 0 || xx >= n || yy >= n) ? 0 : copy[size_t(yy) * n + xx];
                        v = dilate ? std::max(v, s) : std::min(v, s);
                    }
                    dst[size_t(y) * n + x] = v;
                }
        }
    };
    if (closeR > 0)
        morph(a, closeR, true), morph(a, closeR, false);
    int mx0 = n, mx1 = -1, my0 = n, my1 = -1;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            if (a[size_t(y) * n + x])
                mx0 = std::min(mx0, x), mx1 = std::max(mx1, x), my0 = std::min(my0, y), my1 = std::max(my1, y);
    if (mx1 < 0)
        return false;
    const float w = float(mx1 - mx0 + 1), h = float(my1 - my0 + 1);
    float ww = w;
    if (h > w && w / h < widthFloor)
        ww = h * widthFloor; // a long hull's width raised to the floor (146_ v2)
    const float side = std::max(ww, h), ox = (side - ww) / 2, oy = (side - h) / 2;
    out.n = n;
    out.px.assign(size_t(n) * n, 0);
    out.widthM = x1 - x0, out.lengthM = y1 - y0;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
        {
            // the square's pixel -> the crop's (stretched across when floored)
            const float u = (x + 0.5f) * side / n - ox, v = (y + 0.5f) * side / n - oy;
            if (u < 0 || v < 0 || u >= ww || v >= h)
                continue;
            const int sx = mx0 + std::min(int(w) - 1, int(u * w / ww)), sy = my0 + std::min(int(h) - 1, int(v));
            out.px[size_t(y) * n + x] = a[size_t(sy) * n + sx];
        }
    return true;
}

// The mask baked to an alpha cell `size` px square (0..255): sampled at 4x, thin parts dilated by a quarter of a final pixel
// each side (146_ v2: a spar keeps about one pixel), then averaged down.
inline std::vector<byte> Bake(const Mask& m, int size)
{
    std::vector<byte> out;
    if (m.n <= 0 || size <= 0)
        return out;
    const int s = 4, g = size * s;
    std::vector<byte> hi(size_t(g) * g, 0), dil(size_t(g) * g, 0);
    for (int y = 0; y < g; ++y)
        for (int x = 0; x < g; ++x)
        {
            const int sx = std::min(m.n - 1, int((x + 0.5f) * m.n / g)), sy = std::min(m.n - 1, int((y + 0.5f) * m.n / g));
            hi[size_t(y) * g + x] = m.px[size_t(sy) * m.n + sx] ? 1 : 0;
        }
    for (int y = 0; y < g; ++y)
        for (int x = 0; x < g; ++x)
        {
            byte v = 0;
            for (int dy = -1; dy <= 1 && !v; ++dy)
                for (int dx = -1; dx <= 1 && !v; ++dx)
                {
                    const int xx = x + dx, yy = y + dy;
                    v = (xx >= 0 && yy >= 0 && xx < g && yy < g) ? hi[size_t(yy) * g + xx] : 0;
                }
            dil[size_t(y) * g + x] = v;
        }
    out.assign(size_t(size) * size, 0);
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x)
        {
            int sum = 0;
            for (int dy = 0; dy < s; ++dy)
                for (int dx = 0; dx < s; ++dx)
                    sum += dil[size_t(y * s + dy) * g + x * s + dx];
            out[size_t(y) * size + x] = static_cast<byte>(sum * 255 / (s * s));
        }
    return out;
}

// The width floor for a ship's type (its [Ship]'s `type` word, any case): 146_ v2 floored freighters, transports, cruisers
// and capital ships.
inline float WidthFloor(const std::string& type)
{
    const std::string t = str::Lower(type);
    return t == "freighter" || t == "transport" || t == "cruiser" || t == "capital" ? 0.5f : 0.0f;
}

// ---- rank: the factions' rank words (faction_prop.ini rank_desig low, mid, high), the tier of a pilot's name
// A word -> its tier 1..3, or 0 when two factions put it at different tiers (no mark then: fails closed).
class RankWords
{
  public:
    void AddFaction(const std::wstring words[3])
    {
        for (int i = 0; i < 3; ++i)
        {
            if (words[i].empty())
                continue;
            const auto it = m_tier.find(words[i]);
            if (it == m_tier.end())
                m_tier[words[i]] = i + 1;
            else if (it->second != i + 1)
                it->second = 0;
        }
    }
    // The tier of `name`'s leading rank word (1..3), 0 none; `wordLen` the characters of the word and its space.
    int TierOf(const std::wstring& name, size_t* wordLen = nullptr) const
    {
        int best = 0;
        size_t bestLen = 0;
        for (const auto& [w, tier] : m_tier)
            if (w.size() > bestLen && name.size() > w.size() + 1 && name.compare(0, w.size(), w) == 0 &&
                name[w.size()] == L' ')
                best = tier, bestLen = w.size();
        if (wordLen)
            *wordLen = best ? bestLen + 1 : 0;
        return best;
    }
    size_t Size() const { return m_tier.size(); }
    size_t Ambiguous() const
    {
        size_t n = 0;
        for (const auto& kv : m_tier)
            n += kv.second == 0;
        return n;
    }

  private:
    std::map<std::wstring, int> m_tier;
};
} // namespace npcicons
