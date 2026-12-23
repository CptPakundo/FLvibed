// What stands round the ship in a dealer's room (its walls, pillars, floor: the room model's own triangles), for the hardpoint camera
// (dockcam.h): how near the nearest is to an eye, what a line of sight meets first, what stands before a thing. Read from the
// install's files and placed by modules\hud\src\h2_dockroom.h. Pure: no game, no device, no clock.
//   Walls   the triangles in a grid of kCell; nothing in it (`ok` false): the room was not read, and nothing stands in any way
// A floor under the eye is no wall: the eye may stand low over it, and it fills the picture's foot rightly (`Under`).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace dockcam
{
struct V3
{
    float x = 0, y = 0, z = 0;
};
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float Len(V3 a) { return std::sqrt(Dot(a, a)); }
inline V3 Unit(V3 a)
{
    const float l = Len(a);
    return l > 1e-6f ? a * (1 / l) : V3{0, 1, 0};
}
inline float Clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

// the nearest point of a triangle to p (Ericson, Real-Time Collision Detection, 5.1.5)
inline V3 NearestOn(V3 p, V3 a, V3 b, V3 c)
{
    const V3 ab = b - a, ac = c - a, ap = p - a;
    const float d1 = Dot(ab, ap), d2 = Dot(ac, ap);
    if (d1 <= 0 && d2 <= 0)
        return a;
    const V3 bp = p - b;
    const float d3 = Dot(ab, bp), d4 = Dot(ac, bp);
    if (d3 >= 0 && d4 <= d3)
        return b;
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0)
        return a + ab * (d1 / (d1 - d3));
    const V3 cp = p - c;
    const float d5 = Dot(ab, cp), d6 = Dot(ac, cp);
    if (d6 >= 0 && d5 <= d6)
        return c;
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0)
        return a + ac * (d2 / (d2 - d6));
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0)
        return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    const float k = 1 / (va + vb + vc);
    return a + ab * (vb * k) + ac * (vc * k);
}

struct Walls
{
    static constexpr float kCell = 2.5f;
    static constexpr int kMostSide = 80; // cells a side (200 m)
    std::vector<V3> at;         // three corners a triangle
    std::vector<V3> up;         // its unit normal
    V3 lo;
    int n[3] = {0, 0, 0};
    std::vector<uint32_t> first; // a cell's first entry in `in`; one more at the end
    std::vector<uint32_t> in;    // triangles
    bool ok() const { return !in.empty(); }
    size_t size() const { return up.size(); }

    void Add(V3 a, V3 b, V3 c)
    {
        const V3 m = Cross(b - a, c - a);
        const float l = Len(m);
        if (!(l > 1e-6f)) // (no face, or no number)
            return;
        at.insert(at.end(), {a, b, c}), up.push_back(m * (1 / l));
    }
    // every triangle is in: the grid over what stands within `reach` of `mid`
    void Build(V3 mid, float reach)
    {
        first.clear(), in.clear();
        if (up.empty())
            return;
        V3 hi = at[0];
        lo = hi;
        for (const V3& v : at)
            lo = {std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z)}, hi = {std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z)};
        lo = {std::max(lo.x, mid.x - reach), std::max(lo.y, mid.y - reach), std::max(lo.z, mid.z - reach)};
        hi = {std::min(hi.x, mid.x + reach), std::min(hi.y, mid.y + reach), std::min(hi.z, mid.z + reach)};
        const V3 d = hi - lo;
        if (!(d.x >= 0 && d.y >= 0 && d.z >= 0))
            return;
        n[0] = std::min(kMostSide, static_cast<int>(d.x / kCell) + 1), n[1] = std::min(kMostSide, static_cast<int>(d.y / kCell) + 1), n[2] = std::min(kMostSide, static_cast<int>(d.z / kCell) + 1);
        first.assign(static_cast<size_t>(n[0]) * static_cast<size_t>(n[1]) * static_cast<size_t>(n[2]) + 1, 0);
        const auto each = [&](auto with) {
            for (uint32_t t = 0; t < up.size(); ++t)
            {
                const V3 *c = &at[t * 3], m = up[t];
                int a[3], b[3];
                if (!Span(std::min(c[0].x, std::min(c[1].x, c[2].x)) - lo.x, std::max(c[0].x, std::max(c[1].x, c[2].x)) - lo.x, n[0], a[0], b[0]) ||
                    !Span(std::min(c[0].y, std::min(c[1].y, c[2].y)) - lo.y, std::max(c[0].y, std::max(c[1].y, c[2].y)) - lo.y, n[1], a[1], b[1]) ||
                    !Span(std::min(c[0].z, std::min(c[1].z, c[2].z)) - lo.z, std::max(c[0].z, std::max(c[1].z, c[2].z)) - lo.z, n[2], a[2], b[2]))
                    continue;
                const float half = (std::fabs(m.x) + std::fabs(m.y) + std::fabs(m.z)) * (kCell / 2 + 0.01f);
                for (int z = a[2]; z <= b[2]; ++z)
                    for (int y = a[1]; y <= b[1]; ++y)
                        for (int x = a[0]; x <= b[0]; ++x)
                            if (std::fabs(Dot(Middle(x, y, z) - c[0], m)) <= half) // (its plane goes through the cell)
                                with(Cell(x, y, z), t);
            }
        };
        each([&](size_t cell, uint32_t) { ++first[cell + 1]; });
        for (size_t i = 1; i < first.size(); ++i)
            first[i] += first[i - 1];
        in.resize(first.back());
        std::vector<uint32_t> fill(first.begin(), first.end() - 1);
        each([&](size_t cell, uint32_t t) { in[fill[cell]++] = t; });
    }
    // a floor's triangle below the eye
    bool Under(uint32_t t, V3 eye) const { return std::fabs(up[t].y) > 0.7f && std::max(at[t * 3].y, std::max(at[t * 3 + 1].y, at[t * 3 + 2].y)) < eye.y; }
    // how near the nearest wall is (no floor under the eye); `most` when none is nearer
    float Near(V3 e, float most) const
    {
        if (!ok())
            return most;
        int a[3], b[3];
        if (!Span(e.x - most - lo.x, e.x + most - lo.x, n[0], a[0], b[0]) || !Span(e.y - most - lo.y, e.y + most - lo.y, n[1], a[1], b[1]) ||
            !Span(e.z - most - lo.z, e.z + most - lo.z, n[2], a[2], b[2]))
            return most;
        float best = most * most;
        for (int z = a[2]; z <= b[2]; ++z)
            for (int y = a[1]; y <= b[1]; ++y)
                for (int x = a[0]; x <= b[0]; ++x)
                    for (uint32_t i = first[Cell(x, y, z)]; i < first[Cell(x, y, z) + 1]; ++i)
                    {
                        const uint32_t t = in[i];
                        if (std::fabs(Dot(e - at[t * 3], up[t])) >= std::sqrt(best) || Under(t, e))
                            continue;
                        const V3 d = e - NearestOn(e, at[t * 3], at[t * 3 + 1], at[t * 3 + 2]);
                        best = std::min(best, Dot(d, d));
                    }
        return std::sqrt(best);
    }
    // the way from `a` to the first wall on the line to `b`, as a share of it; 1: none. `floors`: those under `a` too
    float Ray(V3 a, V3 b, bool floors) const
    {
        if (!ok())
            return 1;
        const V3 d = b - a;
        const float o[3] = {(a.x - lo.x) / kCell, (a.y - lo.y) / kCell, (a.z - lo.z) / kCell}, g[3] = {d.x / kCell, d.y / kCell, d.z / kCell};
        float t0 = 0, t1 = 1;
        for (int i = 0; i < 3; ++i) // the part of the line inside the grid
        {
            if (std::fabs(g[i]) < 1e-9f)
            {
                if (o[i] < 0 || o[i] >= static_cast<float>(n[i]))
                    return 1;
                continue;
            }
            const float u = -o[i] / g[i], v = (static_cast<float>(n[i]) - o[i]) / g[i];
            t0 = std::max(t0, std::min(u, v)), t1 = std::min(t1, std::max(u, v));
        }
        if (!(t0 < t1))
            return 1;
        int c[3], step[3];
        float next[3], wide[3];
        for (int i = 0; i < 3; ++i)
        {
            c[i] = std::min(n[i] - 1, std::max(0, static_cast<int>(std::floor(o[i] + g[i] * t0))));
            step[i] = g[i] > 0 ? 1 : -1;
            wide[i] = std::fabs(g[i]) < 1e-9f ? 1e9f : 1 / std::fabs(g[i]);
            next[i] = std::fabs(g[i]) < 1e-9f ? 1e9f : (static_cast<float>(c[i] + (g[i] > 0)) - o[i]) / g[i];
        }
        for (;;)
        {
            float best = 1;
            const size_t cell = Cell(c[0], c[1], c[2]);
            for (uint32_t i = first[cell]; i < first[cell + 1]; ++i)
            {
                const uint32_t t = in[i];
                const V3 &p = at[t * 3], e1 = at[t * 3 + 1] - p, e2 = at[t * 3 + 2] - p, pv = Cross(d, e2);
                const float det = Dot(e1, pv);
                if (std::fabs(det) < 1e-9f)
                    continue;
                const V3 tv = a - p, qv = Cross(tv, e1);
                const float u = Dot(tv, pv) / det, v = Dot(d, qv) / det, k = Dot(e2, qv) / det;
                if (u >= 0 && v >= 0 && u + v <= 1 && k > 1e-4f && k < best && (floors || !Under(t, a)))
                    best = k;
            }
            const int i = next[0] < next[1] ? (next[0] < next[2] ? 0 : 2) : next[1] < next[2] ? 1 : 2;
            if (best <= next[i] + 1e-4f || next[i] >= t1)
                return best;
            c[i] += step[i], next[i] += wide[i];
            if (c[i] < 0 || c[i] >= n[i])
                return best;
        }
    }
    // the triangles that can stand between the eye and the ball of `r` round `to`, each once, into `out`
    void Before(V3 eye, V3 to, float r, std::vector<uint32_t>& out) const
    {
        out.clear();
        if (!ok())
            return;
        const V3 axis = to - eye;
        const float len2 = std::max(Dot(axis, axis), 1e-4f), cell = kCell * 0.87f;
        for (int z = 0; z < n[2]; ++z)
            for (int y = 0; y < n[1]; ++y)
                for (int x = 0; x < n[0]; ++x)
                {
                    const size_t c = Cell(x, y, z);
                    if (first[c] == first[c + 1])
                        continue;
                    const V3 m = Middle(x, y, z);
                    const float k = Clamp(Dot(m - eye, axis) / len2, 0, 1), most = r * k + cell;
                    const V3 off = m - (eye + axis * k);
                    if (Dot(off, off) <= most * most)
                        out.insert(out.end(), in.begin() + first[c], in.begin() + first[c + 1]);
                }
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
    }

  private:
    static bool Span(float from, float to, int most, int& a, int& b) // the cells two heights over `lo` span; false: none
    {
        const float k = static_cast<float>(most);
        from /= kCell, to /= kCell;
        if (!(to >= 0 && from < k))
            return false;
        a = static_cast<int>(std::max(from, 0.0f)), b = static_cast<int>(std::min(to, k - 1));
        return true;
    }
    size_t Cell(int x, int y, int z) const { return (static_cast<size_t>(z) * static_cast<size_t>(n[1]) + static_cast<size_t>(y)) * static_cast<size_t>(n[0]) + static_cast<size_t>(x); }
    V3 Middle(int x, int y, int z) const { return lo + V3{static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f, static_cast<float>(z) + 0.5f} * kCell; }
};
} // namespace dockcam
