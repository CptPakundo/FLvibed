// A texture's pattern as shapes: motif_trace.h.
#include "motif_trace.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace motiftrace
{
namespace
{
constexpr int N = kGrid;

struct Grid
{
    std::vector<float> v = std::vector<float>(static_cast<size_t>(N) * N, 0.0f);
    float& at(int x, int y) { return v[static_cast<size_t>(y) * N + x]; }
    float get(int x, int y) const { return x < 0 || y < 0 || x >= N || y >= N ? 0.0f : v[static_cast<size_t>(y) * N + x]; }
};

// separable Gaussian, outside = 0 (the haze is off: nothing lies outside)
Grid Blur(const Grid& g, float sigma)
{
    const int r = static_cast<int>(ceilf(3 * sigma));
    std::vector<float> k(static_cast<size_t>(2 * r + 1));
    float sum = 0;
    for (int i = -r; i <= r; ++i)
        sum += k[static_cast<size_t>(i + r)] = expf(-0.5f * i * i / (sigma * sigma));
    for (float& x : k)
        x /= sum;
    Grid t, o;
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
        {
            float s = 0;
            for (int i = -r; i <= r; ++i)
                s += k[static_cast<size_t>(i + r)] * g.get(x + i, y);
            t.at(x, y) = s;
        }
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
        {
            float s = 0;
            for (int i = -r; i <= r; ++i)
                s += k[static_cast<size_t>(i + r)] * t.get(x, y + i);
            o.at(x, y) = s;
        }
    return o;
}

float SegDist(float px, float py, float ax, float ay, float bx, float by)
{
    const float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
    float t = l2 > 1e-9f ? ((px - ax) * dx + (py - ay) * dy) / l2 : 0.0f;
    t = std::min(1.0f, std::max(0.0f, t));
    return hypotf(px - ax - t * dx, py - ay - t * dy);
}

// Douglas-Peucker on a point list (x y pairs, grid px)
void Simplify(const std::vector<float>& in, size_t a, size_t b, float eps, std::vector<char>& keep)
{
    if (b <= a + 1)
        return;
    float worst = -1;
    size_t at = a;
    for (size_t i = a + 1; i < b; ++i)
    {
        const float d = SegDist(in[2 * i], in[2 * i + 1], in[2 * a], in[2 * a + 1], in[2 * b], in[2 * b + 1]);
        if (d > worst)
            worst = d, at = i;
    }
    if (worst > eps)
    {
        keep[at] = 1;
        Simplify(in, a, at, eps, keep);
        Simplify(in, at, b, eps, keep);
    }
}
// (the points kept, as a mask over the points; `per` a value per point kept alongside, may be null)
std::vector<float> Simplified(const std::vector<float>& in, float eps, std::vector<float>* per = nullptr)
{
    const size_t n = in.size() / 2;
    if (n < 3)
        return in;
    std::vector<char> keep(n, 0);
    keep[0] = keep[n - 1] = 1;
    Simplify(in, 0, n - 1, eps, keep);
    std::vector<float> o, po;
    for (size_t i = 0; i < n; ++i)
        if (keep[i])
        {
            o.push_back(in[2 * i]), o.push_back(in[2 * i + 1]);
            if (per && i < per->size())
                po.push_back((*per)[i]);
        }
    if (per)
        *per = po;
    return o;
}
float Length(const std::vector<float>& p, bool closed)
{
    float l = 0;
    const size_t n = p.size() / 2;
    for (size_t i = 1; i < n; ++i)
        l += hypotf(p[2 * i] - p[2 * i - 2], p[2 * i + 1] - p[2 * i - 1]);
    if (closed && n > 2)
        l += hypotf(p[0] - p[2 * n - 2], p[1] - p[2 * n - 1]);
    return l;
}
float Area(const std::vector<float>& p)
{
    float a = 0;
    const size_t n = p.size() / 2;
    for (size_t i = 0; i < n; ++i)
    {
        const size_t j = (i + 1) % n;
        a += p[2 * i] * p[2 * j + 1] - p[2 * j] * p[2 * i + 1];
    }
    return a / 2;
}
bool Inside(const std::vector<float>& p, float x, float y)
{
    bool in = false;
    const size_t n = p.size() / 2;
    for (size_t i = 0, j = n - 1; i < n; j = i++)
    {
        const float xi = p[2 * i], yi = p[2 * i + 1], xj = p[2 * j], yj = p[2 * j + 1];
        if ((yi > y) != (yj > y) && x < (xj - xi) * (y - yi) / (yj - yi) + xi)
            in = !in;
    }
    return in;
}
// A loop's turn at kTurnN points evenly along it: at each, the angle between the chords to the points kTurnH before and
// after it, in units of a circle's turn there (a circle 1 everywhere, a straight side 0). Under 3 points: empty.
constexpr int kTurnN = 72, kTurnH = 3;
std::vector<float> Turns(const std::vector<float>& pts, std::vector<float>* points = nullptr)
{
    const size_t n = pts.size() / 2;
    std::vector<float> out;
    const float total = Length(pts, true);
    if (n < 3 || total <= 1e-6f)
        return out;
    std::vector<float> own;
    std::vector<float>& q = points ? *points : own; // (the points themselves, for the caller that asks)
    q.clear(), q.reserve(2 * kTurnN);
    size_t seg = 0;
    float at = 0; // the length before segment `seg`
    for (int k = 0; k < kTurnN; ++k)
    {
        const float want = total * k / kTurnN;
        for (;;)
        {
            const size_t a = seg % n, b = (seg + 1) % n;
            const float l = hypotf(pts[2 * b] - pts[2 * a], pts[2 * b + 1] - pts[2 * a + 1]);
            if (at + l >= want || seg + 1 >= n)
            {
                const float f = l > 1e-9f ? std::min(1.0f, std::max(0.0f, (want - at) / l)) : 0.0f;
                q.push_back(pts[2 * a] + (pts[2 * b] - pts[2 * a]) * f), q.push_back(pts[2 * a + 1] + (pts[2 * b + 1] - pts[2 * a + 1]) * f);
                break;
            }
            at += l, ++seg;
        }
    }
    const float circle = 2 * 3.14159265f * kTurnH / kTurnN; // (a circle's turn between the two chords)
    out.resize(kTurnN);
    for (int k = 0; k < kTurnN; ++k)
    {
        const int a = (k + kTurnN - kTurnH) % kTurnN, b = (k + kTurnH) % kTurnN;
        const float t0 = atan2f(q[2 * k + 1] - q[2 * a + 1], q[2 * k] - q[2 * a]), t1 = atan2f(q[2 * b + 1] - q[2 * k + 1], q[2 * b] - q[2 * k]);
        float d = fabsf(t1 - t0);
        if (d > 3.14159265f)
            d = 2 * 3.14159265f - d;
        out[static_cast<size_t>(k)] = d / circle;
    }
    return out;
}
// The area of the convex hull of integer points (Andrew's chain; the points sorted in place).
float HullArea(std::vector<std::pair<int, int>>& p)
{
    std::sort(p.begin(), p.end());
    p.erase(std::unique(p.begin(), p.end()), p.end());
    if (p.size() < 3)
        return 0;
    std::vector<std::pair<int, int>> h(2 * p.size());
    auto cross = [](const std::pair<int, int>& o, const std::pair<int, int>& a, const std::pair<int, int>& b) {
        return static_cast<long long>(a.first - o.first) * (b.second - o.second) - static_cast<long long>(a.second - o.second) * (b.first - o.first);
    };
    size_t k = 0;
    for (size_t i = 0; i < p.size(); ++i)
    {
        while (k >= 2 && cross(h[k - 2], h[k - 1], p[i]) <= 0)
            --k;
        h[k++] = p[i];
    }
    for (size_t i = p.size() - 1, lo = k + 1; i-- > 0;)
    {
        while (k >= lo && cross(h[k - 2], h[k - 1], p[i]) <= 0)
            --k;
        h[k++] = p[i];
    }
    double a = 0;
    for (size_t i = 0; i + 1 < k; ++i)
        a += static_cast<double>(h[i].first) * h[i + 1].second - static_cast<double>(h[i + 1].first) * h[i].second;
    return static_cast<float>(fabs(a) / 2);
}

// Marks in `cov` the grid's pixels an element reaches: a stroke within its half width + reach, a filled outline inside it
// or within reach of its edge (grid px).
void Cover(const std::vector<float>& p, bool closed, bool filled, float halfW, float reach, std::vector<char>& cov)
{
    const size_t n = p.size() / 2;
    if (n == 0)
        return;
    const float r = halfW + reach;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (size_t i = 0; i < n; ++i)
        x0 = std::min(x0, p[2 * i]), x1 = std::max(x1, p[2 * i]), y0 = std::min(y0, p[2 * i + 1]), y1 = std::max(y1, p[2 * i + 1]);
    const int ix0 = std::max(0, static_cast<int>(floorf(x0 - r))), ix1 = std::min(N - 1, static_cast<int>(ceilf(x1 + r)));
    const int iy0 = std::max(0, static_cast<int>(floorf(y0 - r))), iy1 = std::min(N - 1, static_cast<int>(ceilf(y1 + r)));
    for (int y = iy0; y <= iy1; ++y)
        for (int x = ix0; x <= ix1; ++x)
        {
            char& c = cov[static_cast<size_t>(y) * N + x];
            if (c)
                continue;
            const float px = x + 0.5f, py = y + 0.5f;
            if (filled && Inside(p, px, py))
            {
                c = 1;
                continue;
            }
            float d = 1e9f;
            for (size_t i = 0; i + 1 < n && d > r; ++i)
                d = std::min(d, SegDist(px, py, p[2 * i], p[2 * i + 1], p[2 * i + 2], p[2 * i + 3]));
            if (closed && n > 2)
                d = std::min(d, SegDist(px, py, p[2 * n - 2], p[2 * n - 1], p[0], p[1]));
            if (n == 1)
                d = hypotf(px - p[0], py - p[1]);
            if (d <= r)
                c = 1;
        }
}

// The level lines of `v` (W x H) at `level` (marching squares over the grid padded with 0: every line closes), in grid px
// (pixel centres at i + 0.5).
std::vector<std::vector<float>> LevelLines(const std::vector<float>& v, int W, int H, float level)
{
    const int M = std::max(W, H) + 2; // padded (a square frame: the ids below)
    auto val = [&](int i, int j) {
        --i, --j;
        return i < 0 || j < 0 || i >= W || j >= H ? 0.0f : v[static_cast<size_t>(j) * W + i];
    };
    // an edge's point: h edges (i,j)-(i+1,j) id 2 (j M + i), v edges (i,j)-(i,j+1) id 2 (j M + i) + 1
    auto point = [&](int id, float& x, float& y) {
        const int base = id / 2, i = base % M, j = base / M;
        const bool h = (id & 1) == 0;
        const float a = val(i, j), b = h ? val(i + 1, j) : val(i, j + 1);
        const float t = fabsf(b - a) > 1e-9f ? std::min(1.0f, std::max(0.0f, (level - a) / (b - a))) : 0.5f;
        x = i - 1 + 0.5f + (h ? t : 0.0f), y = j - 1 + 0.5f + (h ? 0.0f : t);
    };
    std::vector<int> segs; // pairs of edge ids
    for (int j = 0; j + 1 < M; ++j)
        for (int i = 0; i + 1 < M; ++i)
        {
            const float v0 = val(i, j), v1 = val(i + 1, j), v2 = val(i + 1, j + 1), v3 = val(i, j + 1);
            const int c = (v0 >= level) | (v1 >= level) << 1 | (v2 >= level) << 2 | (v3 >= level) << 3;
            if (c == 0 || c == 15)
                continue;
            const int top = 2 * (j * M + i), right = 2 * (j * M + i + 1) + 1, bottom = 2 * ((j + 1) * M + i), left = 2 * (j * M + i) + 1;
            auto seg = [&](int a, int b) { segs.push_back(a), segs.push_back(b); };
            const bool centre = (v0 + v1 + v2 + v3) / 4 >= level;
            switch (c)
            {
            case 1: case 14: seg(left, top); break;
            case 2: case 13: seg(top, right); break;
            case 3: case 12: seg(left, right); break;
            case 4: case 11: seg(right, bottom); break;
            case 6: case 9: seg(top, bottom); break;
            case 7: case 8: seg(left, bottom); break;
            case 5: if (centre) seg(left, top), seg(right, bottom); else seg(left, bottom), seg(top, right); break;
            case 10: if (centre) seg(top, right), seg(left, bottom); else seg(left, top), seg(right, bottom); break;
            default: break;
            }
        }
    // link the segments at their shared edge points
    std::vector<std::vector<int>> at(static_cast<size_t>(2 * M * M));
    for (size_t k = 0; k < segs.size(); ++k)
        if (segs[k] >= 0 && segs[k] < static_cast<int>(at.size()))
            at[static_cast<size_t>(segs[k])].push_back(static_cast<int>(k / 2));
    std::vector<char> used(segs.size() / 2, 0);
    std::vector<std::vector<float>> lines;
    for (size_t s0 = 0; s0 < used.size(); ++s0)
    {
        if (used[s0])
            continue;
        used[s0] = 1;
        std::vector<int> ids = {segs[2 * s0], segs[2 * s0 + 1]};
        for (int guard = 0; guard < 4 * M * M; ++guard)
        {
            int next = -1;
            for (int sg : at[static_cast<size_t>(ids.back())])
                if (!used[static_cast<size_t>(sg)])
                {
                    next = sg;
                    break;
                }
            if (next < 0)
                break;
            used[static_cast<size_t>(next)] = 1;
            ids.push_back(segs[2 * static_cast<size_t>(next)] == ids.back() ? segs[2 * static_cast<size_t>(next) + 1] : segs[2 * static_cast<size_t>(next)]);
        }
        if (ids.size() > 1 && ids.front() == ids.back())
            ids.pop_back();
        std::vector<float> p;
        for (int id : ids)
        {
            float x, y;
            point(id, x, y);
            p.push_back(x), p.push_back(y);
        }
        lines.push_back(std::move(p));
    }
    return lines;
}
} // namespace

Trace Make(const uint32_t* argb, int w, int h)
{
    Trace t;
    t.done = true;
    if (!argb || w < 2 || h < 2)
        return t.fallback = "blank", t;
    // the light, its haze (the border's median) off
    const size_t n = static_cast<size_t>(w) * h;
    std::vector<float> m(n);
    float peak = 0;
    double mean = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const uint32_t c = argb[i];
        m[i] = static_cast<float>(std::max({c >> 16 & 255u, c >> 8 & 255u, c & 255u}) * (c >> 24)) / (255.0f * 255.0f);
        peak = std::max(peak, m[i]), mean += m[i];
    }
    mean /= static_cast<double>(n);
    if (peak < 0.004f)
        return t.fallback = "blank", t;
    double var = 0;
    for (const float v : m)
        var += (v - mean) * (v - mean);
    if (sqrt(var / static_cast<double>(n)) < 0.05 * mean) // (one light over the whole square: nothing to draw a shape of)
        return t.fallback = "flat", t;
    const int bw = std::max(1, std::min(w, h) / 32);
    std::vector<float> border;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (x < bw || y < bw || x >= w - bw || y >= h - bw)
                border.push_back(m[static_cast<size_t>(y) * w + x]);
    std::nth_element(border.begin(), border.begin() + static_cast<long>(border.size() / 2), border.end());
    const float haze = border[border.size() / 2];
    std::vector<double> mx(static_cast<size_t>(w), 0), my(static_cast<size_t>(h), 0);
    double total = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            float& v = m[static_cast<size_t>(y) * w + x];
            v = std::max(0.0f, v - haze);
            mx[static_cast<size_t>(x)] += v, my[static_cast<size_t>(y)] += v, total += v;
        }
    if (total <= 1e-4 * static_cast<double>(n) * peak)
        return t.fallback = "flat", t;
    // the crop: the box holding 96 % of the light (2 % cut each side), squared, 10 % margin
    auto span = [&](const std::vector<double>& a, int& lo, int& hi) {
        double c = 0;
        lo = 0, hi = static_cast<int>(a.size()) - 1;
        for (size_t i = 0; i < a.size(); ++i)
            if ((c += a[i]) >= 0.02 * total)
            {
                lo = static_cast<int>(i);
                break;
            }
        c = 0;
        for (size_t i = a.size(); i-- > 0;)
            if ((c += a[i]) >= 0.02 * total)
            {
                hi = static_cast<int>(i);
                break;
            }
    };
    int x0, x1, y0, y1;
    span(mx, x0, x1), span(my, y0, y1);
    float side = std::max(x1 - x0 + 1, y1 - y0 + 1) * 1.1f + 2;
    side = std::min(side, static_cast<float>(std::min(w, h)));
    float bx = (x0 + x1 + 1) / 2.0f - side / 2, by = (y0 + y1 + 1) / 2.0f - side / 2;
    bx = std::min(std::max(0.0f, bx), w - side), by = std::min(std::max(0.0f, by), h - side);
    t.box[0] = bx / w, t.box[1] = by / h, t.box[2] = (bx + side) / w, t.box[3] = (by + side) / h;
    // resampled to the analysis square (bilinear points, k x k per grid pixel when the box is larger than the grid)
    auto sample = [&](float x, float y) {
        x -= 0.5f, y -= 0.5f;
        const int ix = static_cast<int>(floorf(x)), iy = static_cast<int>(floorf(y));
        const float fx = x - ix, fy = y - iy;
        auto px = [&](int xx, int yy) {
            xx = std::min(w - 1, std::max(0, xx)), yy = std::min(h - 1, std::max(0, yy));
            return m[static_cast<size_t>(yy) * w + xx];
        };
        return (px(ix, iy) * (1 - fx) + px(ix + 1, iy) * fx) * (1 - fy) + (px(ix, iy + 1) * (1 - fx) + px(ix + 1, iy + 1) * fx) * fy;
    };
    const int k = std::min(8, std::max(1, static_cast<int>(ceilf(side / N))));
    Grid g;
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
        {
            float s = 0;
            for (int sy = 0; sy < k; ++sy)
                for (int sx = 0; sx < k; ++sx)
                    s += sample(bx + (x + (sx + 0.5f) / k) * side / N, by + (y + (sy + 0.5f) / k) * side / N);
            g.at(x, y) = s / (k * k);
        }
    std::vector<float> sorted;
    for (const float v : g.v)
        if (v > 0)
            sorted.push_back(v);
    if (sorted.size() < 4)
        return t.fallback = "blank", t;
    std::sort(sorted.begin(), sorted.end());
    const float p99 = sorted[std::min(sorted.size() - 1, static_cast<size_t>(0.99 * sorted.size()))];
    if (p99 <= 0)
        return t.fallback = "blank", t;
    double gsum = 0;
    for (float& v : g.v)
        gsum += v = std::min(1.0f, v / p99);
    const Grid s1 = Blur(g, 1.0f), s2 = Blur(g, 2.0f), s4 = Blur(g, 4.0f);

    // ---- a material (a smoke card): its light spread over its area with no hole, not round about one centre, in many
    // small blobs - drawn as its own light (Grain), not as an outline. Measured on every picture (reported).
    {
        std::vector<char> lit(static_cast<size_t>(N) * N), out(lit.size(), 0);
        int nLit = 0;
        for (size_t i = 0; i < lit.size(); ++i)
            nLit += lit[i] = s1.v[i] >= 0.25f;
        std::vector<int> stack; // (the unlit reached from the border: outside; the rest unlit: holes)
        for (int i = 0; i < N; ++i)
            for (const int q : {i, (N - 1) * N + i, i * N, i * N + N - 1})
                if (!lit[static_cast<size_t>(q)] && !out[static_cast<size_t>(q)])
                    out[static_cast<size_t>(q)] = 1, stack.push_back(q);
        while (!stack.empty())
        {
            const int q = stack.back();
            stack.pop_back();
            const int x = q % N;
            for (const int d : {-1, 1, -N, N})
            {
                const int r = q + d;
                if ((d == -1 && x == 0) || (d == 1 && x == N - 1) || r < 0 || r >= N * N)
                    continue;
                if (!lit[static_cast<size_t>(r)] && !out[static_cast<size_t>(r)])
                    out[static_cast<size_t>(r)] = 1, stack.push_back(r);
            }
        }
        int holes = 0;
        for (size_t i = 0; i < lit.size(); ++i)
            holes += !lit[i] && !out[i];
        const float solid = nLit > 0 ? static_cast<float>(nLit) / static_cast<float>(nLit + holes) : 0.0f;
        t.spread = static_cast<float>(nLit) / (N * N);
        // its departure from round: |s1 - its mean at that radius about the light's centre|, over its inside (s4 at half
        // its peak or more), as a share of its light there
        double cxs = 0, cys = 0;
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
                cxs += g.get(x, y) * (x + 0.5), cys += g.get(x, y) * (y + 0.5);
        cxs /= std::max(1e-9, gsum), cys /= std::max(1e-9, gsum);
        std::vector<double> rs(N * 2, 0), rn(N * 2, 0);
        auto rad = [&](int x, int y) { return std::min(2 * N - 1, static_cast<int>(hypot(x + 0.5 - cxs, y + 0.5 - cys))); };
        float s4max = 0;
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
                rs[static_cast<size_t>(rad(x, y))] += s1.get(x, y), rn[static_cast<size_t>(rad(x, y))] += 1, s4max = std::max(s4max, s4.get(x, y));
        double dev = 0, in = 0;
        int ix0 = N, ix1 = -1, iy0 = N, iy1 = -1;
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
                if (s4.get(x, y) >= 0.5f * s4max)
                {
                    const size_t b = static_cast<size_t>(rad(x, y));
                    dev += fabs(s1.get(x, y) - rs[b] / std::max(1.0, rn[b])), in += s1.get(x, y);
                    ix0 = std::min(ix0, x), ix1 = std::max(ix1, x), iy0 = std::min(iy0, y), iy1 = std::max(iy1, y);
                }
        t.asym = in > 0 ? static_cast<float>(dev / in) : 0.0f;
        // its blobs: the maxima of s1 over 5 x 5, rising 0.08 or more over their 9 x 9 low, lit, under the peak's plateau
        float s1max = 0;
        for (const float v : s1.v)
            s1max = std::max(s1max, v);
        std::vector<char> top(lit.size(), 0);
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
            {
                const float c = s1.get(x, y);
                if (c < 0.2f || c >= 0.97f * s1max)
                    continue;
                float hi = -1, lo = 9;
                for (int j = -4; j <= 4; ++j)
                    for (int i = -4; i <= 4; ++i)
                    {
                        const float v = s1.get(x + i, y + j);
                        lo = std::min(lo, v);
                        if (std::abs(i) <= 2 && std::abs(j) <= 2)
                            hi = std::max(hi, v);
                    }
                top[static_cast<size_t>(y) * N + x] = c >= hi - 1e-6f && c - lo >= 0.08f;
            }
        for (int q = 0; q < N * N; ++q) // (count them as 8-connected groups)
            if (top[static_cast<size_t>(q)] == 1)
            {
                ++t.blobs;
                stack.assign(1, q), top[static_cast<size_t>(q)] = 2;
                while (!stack.empty())
                {
                    const int p = stack.back(), px = p % N, py = p / N;
                    stack.pop_back();
                    for (int j = -1; j <= 1; ++j)
                        for (int i = -1; i <= 1; ++i)
                            if (px + i >= 0 && px + i < N && py + j >= 0 && py + j < N && top[static_cast<size_t>((py + j) * N + px + i)] == 1)
                                top[static_cast<size_t>((py + j) * N + px + i)] = 2, stack.push_back((py + j) * N + px + i);
                }
            }
        // (a card: its light falls off inside the crop - at most an eighth of the square's border lit; noise or a wash
        // reaches it all round)
        int rim = 0;
        for (int i = 0; i < N; ++i)
            rim += (s1.get(i, 0) >= 0.25f) + (s1.get(i, N - 1) >= 0.25f) + (s1.get(0, i) >= 0.25f) + (s1.get(N - 1, i) >= 0.25f);
        if (solid >= 0.9f && t.spread >= 0.4f && t.asym >= 0.07f && t.blobs >= 6 && rim <= N / 2 && ix1 > ix0 + 4 && iy1 > iy0 + 4)
        {
            t.kind = "material", t.explained = 1, t.field = g.v;
            t.inner[0] = static_cast<float>(ix0) / N, t.inner[1] = static_cast<float>(iy0) / N;
            t.inner[2] = static_cast<float>(ix1 + 1) / N, t.inner[3] = static_cast<float>(iy1 + 1) / N;
            return t;
        }
    }

    // ---- ridges: the Hessian's strongest bend across, at two scales, thinned across its direction, traced into lines
    Grid R, nxG, nyG, sg;
    for (int sc = 0; sc < 2; ++sc)
    {
        const Grid& s = sc ? s2 : s1;
        const float sig = sc ? 2.0f : 1.0f;
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
            {
                const float c = s.get(x, y);
                const float hxx = s.get(x + 1, y) - 2 * c + s.get(x - 1, y), hyy = s.get(x, y + 1) - 2 * c + s.get(x, y - 1);
                const float hxy = (s.get(x + 1, y + 1) - s.get(x - 1, y + 1) - s.get(x + 1, y - 1) + s.get(x - 1, y - 1)) / 4;
                const float tr = hxx + hyy, d = sqrtf((hxx - hyy) * (hxx - hyy) / 4 + hxy * hxy), l1 = tr / 2 - d;
                const float r = sig * sig * std::max(0.0f, -l1);
                if (r > R.at(x, y))
                {
                    float ex = hxy, ey = l1 - hxx;
                    if (fabsf(ex) + fabsf(ey) < 1e-9f)
                        ex = l1 - hyy, ey = hxy;
                    const float el = hypotf(ex, ey);
                    R.at(x, y) = r, nxG.at(x, y) = el > 1e-9f ? ex / el : 1.0f, nyG.at(x, y) = el > 1e-9f ? ey / el : 0.0f, sg.at(x, y) = sig;
                }
            }
    }
    float rmax = 0;
    for (const float v : R.v)
        rmax = std::max(rmax, v);
    std::vector<char> ridge(static_cast<size_t>(N) * N, 0);
    for (int y = 0; y < N && rmax > 0; ++y)
        for (int x = 0; x < N; ++x)
        {
            const float r = R.get(x, y);
            if (r < 0.12f * rmax || s1.get(x, y) < 0.15f)
                continue;
            const int dx = static_cast<int>(lroundf(nxG.get(x, y))), dy = static_cast<int>(lroundf(nyG.get(x, y)));
            if (r >= R.get(x + dx, y + dy) && r >= R.get(x - dx, y - dy))
                ridge[static_cast<size_t>(y) * N + x] = 1;
        }
    auto isR = [&](int x, int y) { return x >= 0 && y >= 0 && x < N && y < N && ridge[static_cast<size_t>(y) * N + x]; };
    std::vector<char> seen(ridge.size(), 0);
    struct Line
    {
        std::vector<float> p, lum;
        bool closed;
        float width, light;
    };
    std::vector<Line> lines;
    for (int pass = 0; pass < 2; ++pass) // (ends first, then what is left: loops)
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
            {
                if (!isR(x, y) || seen[static_cast<size_t>(y) * N + x])
                    continue;
                int nb = 0;
                for (int j = -1; j <= 1; ++j)
                    for (int i = -1; i <= 1; ++i)
                        nb += (i || j) && isR(x + i, y + j);
                if (pass == 0 && nb != 1)
                    continue;
                Line L{{}, {}, false, 0, 0};
                int cx = x, cy = y, pdx = 0, pdy = 0, cnt = 0;
                for (;;)
                {
                    seen[static_cast<size_t>(cy) * N + cx] = 1;
                    L.p.push_back(cx + 0.5f), L.p.push_back(cy + 0.5f), L.lum.push_back(s1.get(cx, cy));
                    L.width += 2 * sg.get(cx, cy), L.light += g.get(cx, cy), ++cnt;
                    int bx2 = 0, by2 = 0;
                    float best = -9;
                    for (int j = -1; j <= 1; ++j)
                        for (int i = -1; i <= 1; ++i)
                            if ((i || j) && isR(cx + i, cy + j) && !seen[static_cast<size_t>(cy + j) * N + cx + i])
                            {
                                const float sc = (pdx || pdy) ? (i * pdx + j * pdy) / (hypotf(static_cast<float>(i), static_cast<float>(j)) * hypotf(static_cast<float>(pdx), static_cast<float>(pdy))) : 0.0f;
                                if (sc > best)
                                    best = sc, bx2 = i, by2 = j;
                            }
                    if (best < -1)
                        break;
                    pdx = bx2, pdy = by2, cx += bx2, cy += by2;
                }
                L.width /= static_cast<float>(cnt);
                lines.push_back(std::move(L));
            }
    for (Line& L : lines)
    {
        const size_t np = L.p.size() / 2;
        L.closed = np >= 8 && fabsf(L.p[0] - L.p[2 * np - 2]) <= 1.5f && fabsf(L.p[1] - L.p[2 * np - 1]) <= 1.5f;
        L.p = Simplified(L.p, 0.6f, &L.lum);
        float lmax = 0; // (the light along it as a share of its own brightest)
        for (const float v : L.lum)
            lmax = std::max(lmax, v);
        for (float& v : L.lum)
            v = lmax > 0 ? v / lmax : 1.0f;
    }
    lines.erase(std::remove_if(lines.begin(), lines.end(), [](const Line& l) { return Length(l.p, l.closed) < 4; }), lines.end());
    auto explained = [&](const std::vector<Element>& es) {
        std::vector<char> cov(static_cast<size_t>(N) * N, 0);
        for (const Element& e : es)
        {
            std::vector<float> p = e.pts;
            for (float& v : p)
                v *= N;
            Cover(p, e.closed, e.filled, e.width * N / 2, 1.5f, cov);
        }
        double s = 0;
        for (size_t i = 0; i < cov.size(); ++i)
            s += cov[i] ? g.v[i] : 0.0f;
        return gsum > 0 ? static_cast<float>(s / gsum) : 0.0f;
    };
    auto toElem = [&](const std::vector<float>& p, bool closed, bool filled, float widthPx, float light) {
        Element e;
        e.pts = p;
        for (float& v : e.pts)
            v /= N;
        e.closed = closed, e.filled = filled, e.width = widthPx / N, e.length = Length(p, closed) / N;
        e.weight = gsum > 0 ? static_cast<float>(light / gsum) : 0.0f;
        return e;
    };
    std::vector<Element> lineEls;
    float allLen = 0, longLen = 0;
    for (const Line& L : lines)
    {
        const float len = Length(L.p, L.closed);
        allLen += len, longLen += len >= N / 8.0f ? len : 0.0f;
        lineEls.push_back(toElem(L.p, L.closed, false, L.width, L.light));
        lineEls.back().lum = L.lum;
    }
    auto byWeight = [](std::vector<Element>& es) { std::stable_sort(es.begin(), es.end(), [](const Element& a, const Element& b) { return a.weight > b.weight; }); };
    const float fLines = explained(lineEls);
    // ---- the form (motif_trace.h Trace::form), measured on the light itself whatever was traced, and each loop's corners
    auto form = [&] {
        // the lump: the largest 4-connected part of the lit area (s1 at kLumpLevel or more), its share and its hull's fill
        std::vector<int> comp(static_cast<size_t>(N) * N, 0), stack;
        int nLit = 0, best = 0, bestId = 0, ids = 0;
        for (int q0 = 0; q0 < N * N; ++q0)
        {
            if (s1.v[static_cast<size_t>(q0)] < kLumpLevel || comp[static_cast<size_t>(q0)])
                continue;
            int cnt = 0;
            comp[static_cast<size_t>(q0)] = ++ids, stack.assign(1, q0);
            while (!stack.empty())
            {
                const int q = stack.back(), x = q % N;
                stack.pop_back(), ++cnt;
                for (const int d : {-1, 1, -N, N})
                {
                    const int r = q + d;
                    if ((d == -1 && x == 0) || (d == 1 && x == N - 1) || r < 0 || r >= N * N)
                        continue;
                    if (s1.v[static_cast<size_t>(r)] >= kLumpLevel && !comp[static_cast<size_t>(r)])
                        comp[static_cast<size_t>(r)] = ids, stack.push_back(r);
                }
            }
            nLit += cnt;
            if (cnt > best)
                best = cnt, bestId = ids;
        }
        if (nLit <= 0)
            return;
        std::vector<std::pair<int, int>> hull;
        double sw = 0, sx = 0, sy = 0;
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
            {
                const size_t q = static_cast<size_t>(y) * N + x;
                if (comp[q] == bestId)
                    hull.push_back({x, y}), hull.push_back({x + 1, y}), hull.push_back({x, y + 1}), hull.push_back({x + 1, y + 1});
                if (comp[q])
                    sw += g.v[q], sx += g.v[q] * (x + 0.5), sy += g.v[q] * (y + 0.5);
            }
        const float ha = HullArea(hull);
        t.lumpShare = static_cast<float>(best) / static_cast<float>(nLit), t.hullFill = ha > 0 ? std::min(1.0f, best / ha) : 0.0f;
        // its outline: the largest level line at kLumpLevel
        std::vector<float> outline;
        float oa = 0;
        for (std::vector<float>& p : LevelLines(s1.v, N, N, kLumpLevel))
            if (fabsf(Area(p)) > oa)
                oa = fabsf(Area(p)), outline = Simplified(p, 0.6f);
        Element oe;
        oe.pts = outline, oe.closed = true;
        t.straight = Straight(oe), t.corners = Corners(oe);
        // its light's spread about its centre: the long axis and how long
        if (sw > 0)
        {
            sx /= sw, sy /= sw;
            double mxx = 0, myy = 0, mxy = 0;
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x)
                    if (comp[static_cast<size_t>(y) * N + x])
                    {
                        const double w = g.v[static_cast<size_t>(y) * N + x], dx = x + 0.5 - sx, dy = y + 0.5 - sy;
                        mxx += w * dx * dx, myy += w * dy * dy, mxy += w * dx * dy;
                    }
            const double h = (mxx + myy) / 2, d = sqrt((mxx - myy) * (mxx - myy) / 4 + mxy * mxy);
            t.elongLight = h - d > 1e-9 * sw ? static_cast<float>(sqrt((h + d) / (h - d))) : 99.0f;
        }
        // ... and its traced shapes' own (what is drawn, the haze about it left out): each centre line's and outline's
        // length about their common middle
        {
            double sl = 0, cx = 0, cy = 0, mxx = 0, myy = 0, mxy = 0;
            for (int pass = 0; pass < 2; ++pass)
                for (const Element& e : t.elems)
                {
                    const size_t np = e.pts.size() / 2;
                    for (size_t j = 0; !e.soft && np >= 2 && j < (e.closed ? np : np - 1); ++j)
                    {
                        const size_t k = (j + 1) % np;
                        const double ax = e.pts[2 * j], ay = e.pts[2 * j + 1], bx = e.pts[2 * k], by = e.pts[2 * k + 1], l = hypot(bx - ax, by - ay);
                        if (!pass)
                            sl += l, cx += l * (ax + bx) / 2, cy += l * (ay + by) / 2;
                        else // (a segment's second moments about the middle: its own length's, and its middle's)
                        {
                            const double mx = (ax + bx) / 2 - cx, my = (ay + by) / 2 - cy, dx = bx - ax, dy = by - ay;
                            mxx += l * (mx * mx + dx * dx / 12), myy += l * (my * my + dy * dy / 12), mxy += l * (mx * my + dx * dy / 12);
                        }
                    }
                    if (!pass && &e == &t.elems.back() && sl > 0)
                        cx /= sl, cy /= sl;
                }
            if (sl > 0)
            {
                const double h = (mxx + myy) / 2, d = sqrt((mxx - myy) * (mxx - myy) / 4 + mxy * mxy);
                t.elong = h - d > 1e-9 * sl ? static_cast<float>(sqrt((h + d) / (h - d))) : 99.0f;
                t.axis = static_cast<float>(0.5 * atan2(2 * mxy, mxx - myy));
            }
        }
        const bool cornered = t.corners >= 3 && t.straight >= kStraightMin;
        t.form = t.lumpShare >= kLumpMin && t.hullFill >= kHullMin && !cornered ? "blob" : t.elong >= kLongMin ? "long" : "compact";
        // each loop and filled outline with corners: its polygon - its straight sides, a hard bend between two of them
        // drawn as the one vertex their lines meet in (the picture's blur rounds a corner; the shape has one), a soft
        // bend (a rounded corner) kept as it runs
        for (Element& e : t.elems)
        {
            if (!e.closed || e.soft || Corners(e) < 3 || Straight(e) < kStraightMin)
                continue;
            std::vector<float> q;
            const std::vector<float> turn = Turns(e.pts, &q);
            const size_t n = turn.size();
            std::vector<char> side(n, 0);
            for (size_t k = 0; k < n; ++k)
                side[k] = turn[k] < 0.25f && (turn[(k + 1) % n] < 0.25f || turn[(k + n - 1) % n] < 0.25f);
            size_t start = n;
            for (size_t k = 0; k < n && start == n; ++k)
                if (side[k] && !side[(k + n - 1) % n])
                    start = k; // (a side's first point)
            if (start == n)
                continue;
            // each side from its first point A to its last B; the bend after it: hard - the two sides' lines met in one
            // vertex, where they meet near the bend - or its own points
            struct Run
            {
                size_t a, b;      // the side's first and last point
                bool hard;        // the bend after it turns hard somewhere
                size_t b0, bn;    // the bend's first point and how many
            };
            std::vector<Run> runs;
            for (size_t s = 0; s < n;)
            {
                Run r{(start + s) % n, 0, false, 0, 0};
                while (s < n && side[(start + s) % n])
                    r.b = (start + s) % n, ++s;
                r.b0 = (start + s) % n;
                while (s < n && !side[(start + s) % n])
                    r.hard = r.hard || turn[(start + s) % n] >= kCornerTurn, ++r.bn, ++s;
                runs.push_back(r);
            }
            std::vector<float> p;
            std::vector<char> met(runs.size(), 0);
            std::vector<float> vx(runs.size()), vy(runs.size());
            for (size_t i = 0; i < runs.size(); ++i)
            {
                const Run& r = runs[i];
                const Run& r2 = runs[(i + 1) % runs.size()];
                const float ax = q[2 * r.a], ay = q[2 * r.a + 1], dx = q[2 * r.b] - ax, dy = q[2 * r.b + 1] - ay;
                const float cx = q[2 * r2.a], cy = q[2 * r2.a + 1], ex = q[2 * r2.b] - cx, ey = q[2 * r2.b + 1] - cy;
                const float den = dx * ey - dy * ex, gap = hypotf(cx - q[2 * r.b], cy - q[2 * r.b + 1]);
                if (!r.hard || runs.size() < 3 || fabsf(den) < 1e-6f * (hypotf(dx, dy) * hypotf(ex, ey) + 1e-9f) + 1e-12f)
                    continue;
                const float s = ((cx - ax) * ey - (cy - ay) * ex) / den;
                vx[i] = ax + s * dx, vy[i] = ay + s * dy;
                // (one point-like corner: the bend no longer than the turn's own measuring window smears a sharp corner, two
                // points to spare - a longer one is a rounded corner, kept round, or holds a side that was not found
                // straight, which a vertex would cut off; and the vertex near it: the way round by it under three bends)
                const float arc = Length(e.pts, true) * static_cast<float>(r.bn + 1) / static_cast<float>(n);
                met[i] = gap > 0 && r.bn <= 2 * kTurnH + 2 && hypotf(vx[i] - q[2 * r.b], vy[i] - q[2 * r.b + 1]) + hypotf(vx[i] - cx, vy[i] - cy) <= 3 * arc;
            }
            for (size_t i = 0; i < runs.size(); ++i)
            {
                const Run& r = runs[i];
                if (!met[(i + runs.size() - 1) % runs.size()])
                    p.push_back(q[2 * r.a]), p.push_back(q[2 * r.a + 1]);
                if (met[i])
                {
                    p.push_back(vx[i]), p.push_back(vy[i]);
                    continue;
                }
                if (r.b != r.a)
                    p.push_back(q[2 * r.b]), p.push_back(q[2 * r.b + 1]);
                for (size_t k = 0; k < r.bn; ++k)
                    p.push_back(q[2 * ((r.b0 + k) % n)]), p.push_back(q[2 * ((r.b0 + k) % n) + 1]);
            }
            if (p.size() < 6)
                continue;
            e.pts = p, e.cornered = true, e.sides = static_cast<int>(runs.size()), e.length = Length(p, true), e.lum.clear();
        }
    };
    if (!lineEls.empty() && fLines >= 0.5f && longLen >= 0.5f * allLen)
    {
        byWeight(lineEls);
        t.kind = "lines", t.elems = std::move(lineEls), t.explained = fLines;
        form();
        return t;
    }

    // ---- shapes: where lines do not hold the light, its level lines (a filled core at 0.6, a halo at 0.25) and the long
    // ridges with them
    // (light reaching the square's edges all round - the crop could not close on a shape - is noise or a wash: a shape's
    // light falls off inside the crop's margin)
    int edgeLit = 0;
    for (int i = 0; i < N; ++i)
        edgeLit += (s1.get(i, 0) >= 0.25f) + (s1.get(i, N - 1) >= 0.25f) + (s1.get(0, i) >= 0.25f) + (s1.get(N - 1, i) >= 0.25f);
    if (edgeLit > 2 * N) // (over half the border)
        return t.fallback = "noise", t;
    std::vector<Element> shapes;
    int halos = 0;
    for (int lv = 0; lv < 2; ++lv)
    {
        const float level = lv ? 0.25f : 0.6f;
        for (std::vector<float>& p : LevelLines(s1.v, N, N, level))
        {
            p = Simplified(p, 0.6f);
            if (p.size() < 6)
                continue;
            const float area = fabsf(Area(p)), per = Length(p, true);
            if (lv == 0 ? area < (N / 10.0f) * (N / 10.0f) : per < N / 4.0f)
                continue;
            float light = 0;
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x)
                    if (Inside(p, x + 0.5f, y + 0.5f))
                        light += g.get(x, y) * (lv ? 0.25f : 1.0f);
            shapes.push_back(toElem(p, true, lv == 0, 1.0f, light));
            shapes.back().soft = lv == 1; // (the halo: a glow's light fading out to it, never a hard ring)
            halos += lv;
        }
    }
    if (halos > 8) // (a fragmented field of islands: noise)
        return t.fallback = "noise", t;
    for (size_t i = 0; i < lineEls.size(); ++i)
        if (lineEls[i].length * N >= N / 8.0f)
            shapes.push_back(lineEls[i]);
    const float fShapes = explained(shapes);
    if (shapes.empty() || fShapes < 0.3f)
        return t.fallback = "noise", t;
    byWeight(shapes);
    t.kind = "shapes", t.elems = std::move(shapes), t.explained = fShapes;
    form();
    return t;
}

std::vector<Element> Grain(const Trace& t, int cols, int rows, float level, bool mirror)
{
    std::vector<Element> out;
    if (t.kind != "material" || t.field.size() != static_cast<size_t>(N) * N || cols < 2 || rows < 2)
        return out;
    // the crop: the field's inside, cut to the frame's aspect about its middle (grid px)
    float x0 = t.inner[0] * N, y0 = t.inner[1] * N, x1 = t.inner[2] * N, y1 = t.inner[3] * N;
    const float want = static_cast<float>(cols) / rows;
    if ((x1 - x0) / (y1 - y0) > want)
    {
        const float c = (x0 + x1) / 2, h = (y1 - y0) * want / 2;
        x0 = c - h, x1 = c + h;
    }
    else
    {
        const float c = (y0 + y1) / 2, h = (x1 - x0) / want / 2;
        y0 = c - h, y1 = c + h;
    }
    auto at = [&](float x, float y) { // (bilinear, pixel centres at i + 0.5)
        x -= 0.5f, y -= 0.5f;
        const int ix = static_cast<int>(floorf(x)), iy = static_cast<int>(floorf(y));
        const float fx = x - ix, fy = y - iy;
        auto px = [&](int xx, int yy) { return t.field[static_cast<size_t>(std::min(N - 1, std::max(0, yy))) * N + std::min(N - 1, std::max(0, xx))]; };
        return (px(ix, iy) * (1 - fx) + px(ix + 1, iy) * fx) * (1 - fy) + (px(ix, iy + 1) * (1 - fx) + px(ix + 1, iy + 1) * fx) * fy;
    };
    std::vector<float> v(static_cast<size_t>(cols) * rows);
    const int k = 4;
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c)
        {
            float s = 0;
            for (int j = 0; j < k; ++j)
                for (int i = 0; i < k; ++i)
                    s += at(x0 + (x1 - x0) * (c + (i + 0.5f) / k) / cols, y0 + (y1 - y0) * (r + (j + 0.5f) / k) / rows);
            v[static_cast<size_t>(r) * cols + (mirror ? cols - 1 - c : c)] = s / (k * k);
        }
    // its grain: each cell against the mean of the 3 x 3 about it (the card's broad light off: puffs, not one cloud)
    {
        const std::vector<float> u = v;
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c)
            {
                float s = 0;
                for (int j = -1; j <= 1; ++j)
                    for (int i = -1; i <= 1; ++i)
                        s += u[static_cast<size_t>(std::min(rows - 1, std::max(0, r + j))) * cols + std::min(cols - 1, std::max(0, c + i))];
                v[static_cast<size_t>(r) * cols + c] = u[static_cast<size_t>(r) * cols + c] - s / 9;
            }
    }
    std::vector<float> sorted = v;
    std::sort(sorted.begin(), sorted.end());
    const float lo = sorted[sorted.size() / 10], hi = sorted[sorted.size() * 9 / 10];
    if (hi - lo < 1e-4f)
        return out;
    for (float& x : v)
        x = std::min(1.0f, std::max(0.0f, (x - lo) / (hi - lo)));
    for (std::vector<float>& p : LevelLines(v, cols, rows, level))
    {
        if (p.size() < 6 || fabsf(Area(p)) < 0.75f) // (a speck under three quarters of a grain cell: left out)
            continue;
        Element e;
        e.closed = e.filled = true;
        e.weight = fabsf(Area(p)) / (cols * rows);
        for (size_t i = 0; i + 1 < p.size(); i += 2)
            e.pts.push_back(std::min(1.0f, std::max(0.0f, p[i] / cols))), e.pts.push_back(std::min(1.0f, std::max(0.0f, p[i + 1] / rows)));
        e.length = Length(e.pts, true);
        out.push_back(std::move(e));
    }
    std::stable_sort(out.begin(), out.end(), [](const Element& a, const Element& b) { return a.weight > b.weight; });
    return out;
}

float Straight(const Element& e)
{
    const size_t n = e.pts.size() / 2;
    if (!e.closed || n < 3)
        return 0;
    const std::vector<float> turn = Turns(e.pts);
    if (turn.empty())
        return 0;
    int straight = 0;
    for (const float d : turn)
        straight += d < 0.25f;
    return static_cast<float>(straight) / static_cast<float>(turn.size());
}

int Corners(const Element& e)
{
    if (!e.closed || e.pts.size() < 6)
        return 0;
    const std::vector<float> turn = Turns(e.pts);
    // its sides: runs of two or more points running straight (a turn under a quarter of a circle's, as Straight); a corner:
    // the bend between two sides next to each other, where it turns hard somewhere (no side: no corner - an oval's ends)
    const size_t n = turn.size();
    std::vector<char> side(n, 0);
    for (size_t k = 0; k < n; ++k)
        if (turn[k] < 0.25f && (turn[(k + 1) % n] < 0.25f || turn[(k + n - 1) % n] < 0.25f))
            side[k] = 1;
    size_t start = n;
    for (size_t k = 0; k < n && start == n; ++k)
        if (side[k] && !side[(k + 1) % n])
            start = (k + 1) % n; // (the first point after a side)
    if (start == n)
        return 0;
    int corners = 0;
    bool hard = false;
    for (size_t s = 0; s < n; ++s)
    {
        const size_t k = (start + s) % n;
        if (!side[k])
            hard = hard || turn[k] >= kCornerTurn;
        else if (!side[(k + n - 1) % n]) // (a side begins: the bend before it ends)
            corners += hard, hard = false;
    }
    return corners;
}

bool ShortLines(const Trace& t, float sidePx, float strokePx)
{
    float sum = 0, sum2 = 0;
    for (const Element& e : t.elems)
        if (!e.filled && !e.soft)
            sum += e.length, sum2 += e.length * e.length;
    return t.done && t.fallback.empty() && sum > 0 && sum2 / sum * sidePx < kLineRun * strokePx;
}

Layout Lay(const Trace& t, float lenPx, float heightPx, float lean, float minStrokePx)
{
    Layout o;
    o.opening = 99;
    if (!t.done || t.kind == "material" || lenPx < 3 || heightPx < 3)
        return o;
    if (!t.fallback.empty()) // (light with no shape: the glow; no light: nothing)
    {
        if (t.fallback != "blank")
            o.drawn = "glow", o.why = t.fallback;
        return o;
    }
    if (t.form == "blob")
        return o.drawn = "glow", o.why = "blob", o;
    const float minW = std::max(0.5f, minStrokePx), leanLen = hypotf(1.0f, lean);
    const bool along = t.form == "long";
    // the map from the picture's square to the cell's pixels: a square copy, or the long axis laid along the cell
    float ca = 1, sa = 0, u0 = 0, u1 = 1, v0 = 0, v1 = 1, kx = 1, ky = 1;
    if (!along)
    {
        o.copies = std::max(1, std::min(3, static_cast<int>(lenPx / (1.2f * leanLen * heightPx))));
        o.side = std::min(heightPx, lenPx / o.copies / leanLen), o.pitch = lenPx / o.copies;
        kx = ky = o.side;
    }
    else
    {
        ca = cosf(t.axis), sa = sinf(t.axis);
        u0 = v0 = 1e9f, u1 = v1 = -1e9f;
        for (const Element& e : t.elems)
            for (size_t j = 0; !e.soft && j + 1 < e.pts.size(); j += 2)
            {
                const float x = e.pts[j] - 0.5f, y = e.pts[j + 1] - 0.5f, u = x * ca + y * sa, v = -x * sa + y * ca;
                u0 = std::min(u0, u), u1 = std::max(u1, u), v0 = std::min(v0, v), v1 = std::max(v1, v);
            }
        if (u1 - u0 < 1e-4f)
            return o.drawn = "glow", o.why = "illegible", o.fail = "no shape", o;
        o.copies = 1, o.side = heightPx, o.pitch = lenPx;
        const float w0 = std::max(minW, 0.06f * o.side);
        kx = std::max(1.0f, lenPx - w0) / (u1 - u0);
        ky = std::min(kx, std::max(1.0f, heightPx - w0) / std::max(1e-4f, v1 - v0)); // (never stretched more across than along)
    }
    auto place = [&](float x, float y, float& X, float& Y) {
        if (!along)
        {
            X = (x - 0.5f) * kx, Y = (y - 0.5f) * ky;
            return;
        }
        x -= 0.5f, y -= 0.5f;
        X = (x * ca + y * sa - (u0 + u1) / 2) * kx, Y = (-x * sa + y * ca - (v0 + v1) / 2) * ky;
    };
    float core = 0; // (a halo's fade starts at its core's edge: the largest filled outline's area, in the square's units)
    for (const Element& e : t.elems)
        if (e.filled)
            core = std::max(core, fabsf(Area(e.pts)));
    struct Kept
    {
        std::vector<float> pts;
        float w;
        bool filled, closed;
        size_t at; // its index in o.els
    };
    std::vector<Kept> kept;
    const float budget = 0.6f * (along ? lenPx * heightPx : o.side * o.side);
    float left = budget, all = 0, got = 0;
    for (const Element& el : t.elems)
    {
        const size_t np = el.pts.size() / 2;
        if (np < 2)
            continue;
        // its points in the cell (those closer than 0.5 px dropped), the light along it with them
        std::vector<float> plain, lp;
        const bool hasLum = el.lum.size() == np;
        for (size_t j = 0; j < np; ++j)
        {
            float X, Y;
            place(el.pts[2 * j], el.pts[2 * j + 1], X, Y);
            if (plain.empty() || hypotf(X - plain[plain.size() - 2], Y - plain.back()) >= 0.5f)
                plain.push_back(X), plain.push_back(Y), lp.push_back(hasLum ? el.lum[j] : 1.0f);
        }
        const size_t m = plain.size() / 2;
        if (m < 2)
        {
            all += el.soft ? 0.0f : el.weight;
            continue;
        }
        if (el.soft) // a glow's halo: light fading from its core's edge out to it (never a stroke, never in a test)
        {
            if (m < 3)
                continue;
            Placed p;
            p.pts = plain, p.closed = p.soft = true;
            p.core = std::min(0.9f, std::max(0.0f, sqrtf(core / std::max(1e-6f, fabsf(Area(el.pts))))));
            o.els.push_back(std::move(p));
            continue;
        }
        all += el.weight;
        const bool closed = el.closed || el.filled;
        const float len = Length(plain, closed);
        float w = std::max(minW, std::min(std::max(el.width * ky, 0.06f * o.side), o.side / 4));
        if (el.cornered && !el.filled && el.sides >= 3) // (its corners stay open: the stroke a quarter of its mean side at most)
            w = std::max(0.75f * minW, std::min(w, len / static_cast<float>(el.sides) / 4));
        if (!el.filled && len < 2 * w)
            continue;
        const float cost = el.filled ? fabsf(Area(plain)) : len * w;
        if (cost > left && left < budget)
            continue;
        std::vector<float> sub, ls; // (segments 1.5 px at most: the drawing's changes along it stay local)
        for (size_t j = 0; j < m; ++j)
        {
            if (!closed && j + 1 == m)
            {
                sub.push_back(plain[2 * j]), sub.push_back(plain[2 * j + 1]), ls.push_back(lp[j]);
                break;
            }
            const size_t j2 = (j + 1) % m;
            const float ax = plain[2 * j], ay = plain[2 * j + 1], bx = plain[2 * j2], by = plain[2 * j2 + 1];
            const int k = std::max(1, static_cast<int>(ceilf(hypotf(bx - ax, by - ay) / 1.5f)));
            for (int s = 0; s < k; ++s)
                sub.push_back(ax + (bx - ax) * s / k), sub.push_back(ay + (by - ay) * s / k), ls.push_back(lp[j] + (lp[j2] - lp[j]) * s / k);
        }
        const size_t ns = sub.size() / 2;
        // (an open stroke's half width per point: its width times the light there against its mean, 1.6 times at most,
        // the floor at least - a star's middle and a bolt's trunk wider than their arms; a loop keeps one width; a faint
        // end - its light under the mean - narrows to a point over its last 1.5 widths)
        std::vector<float> hw(ns, el.filled ? 0.0f : w / 2);
        if (!el.filled && !closed && hasLum)
        {
            float mean = 0;
            for (const float v : ls)
                mean += v / ls.size();
            for (size_t j = 0; j < ns && mean > 1e-3f; ++j)
                hw[j] = std::max(minW / 2, w / 2 * std::min(1.6f, ls[j] / mean));
            for (int end = 0; end < 2 && ns >= 2 && mean > 1e-3f; ++end)
            {
                if (ls[end ? ns - 1 : 0] >= mean)
                    continue;
                float run = 0;
                for (size_t s = 0; s < ns; ++s)
                {
                    const size_t j = end ? ns - 1 - s : s;
                    if (s > 0)
                    {
                        const size_t jp = end ? j + 1 : j - 1;
                        run += hypotf(sub[2 * j] - sub[2 * jp], sub[2 * j + 1] - sub[2 * jp + 1]);
                    }
                    if (run >= 1.5f * w)
                        break;
                    hw[j] = std::max(0.075f * minW, hw[j] * run / (1.5f * w));
                }
            }
        }
        // the gap: an element running mostly within 1.5 px of an outline already drawn (or inside a filled one) would merge
        // with it into a smudge - left out, its light counted as drawn there (a halo hugging its core, ridges inside a
        // filled shape; an open stroke meeting another open one is a junction: the `merged` measure's, below)
        {
            int close = 0;
            for (size_t j = 0; j < ns; ++j)
            {
                const float px = sub[2 * j], py = sub[2 * j + 1];
                bool beside = false; // (not `near`: windows.h defines it)
                for (size_t kk = 0; kk < kept.size() && !beside; ++kk)
                {
                    const Kept& kp = kept[kk];
                    if (kp.filled && Inside(kp.pts, px, py))
                        beside = true;
                    const float reach = (w + kp.w) / 2 + 1.5f;
                    for (size_t q = 0; (closed || kp.closed) && q + 1 < kp.pts.size() && !beside; q += 2)
                        beside = fabsf(kp.pts[q] - px) < reach && fabsf(kp.pts[q + 1] - py) < reach && hypotf(kp.pts[q] - px, kp.pts[q + 1] - py) < reach;
                }
                close += beside;
            }
            if (2 * close > static_cast<int>(ns))
            {
                got += el.weight;
                continue;
            }
        }
        left -= cost, got += el.weight;
        o.stroke = std::max(o.stroke, el.filled ? 0.0f : w);
        if (closed && !el.filled)
            o.opening = std::min(o.opening, (4 * fabsf(Area(plain)) / std::max(1e-4f, len) - w) / w);
        kept.push_back({sub, el.filled ? 0.0f : w, el.filled, closed, o.els.size()});
        Placed p;
        p.pts = std::move(sub), p.half = std::move(hw), p.closed = closed, p.filled = el.filled, p.width = el.filled ? 0.0f : w;
        o.els.push_back(std::move(p));
    }
    // the measures: the light drawn; the strokes' length lying within a stroke's width of another stroke
    o.kept = all > 0 ? got / all : 0.0f;
    size_t pts = 0, fused = 0;
    for (size_t a = 0; a < kept.size(); ++a)
    {
        if (kept[a].filled)
            continue;
        // (a point is merged where another stroke's ink touches its own - the two half widths there - while running its way,
        // within 45 degrees: a fork's branches closed up, lines side by side; strokes crossing or meeting at an angle - a
        // star's arms - are a junction, not a smudge)
        const std::vector<float>& pa = kept[a].pts;
        const size_t na = pa.size() / 2;
        auto dir = [](const std::vector<float>& p, size_t j, float& dx, float& dy) {
            const size_t n = p.size() / 2, j0 = j > 0 ? j - 1 : j, j1 = j + 1 < n ? j + 1 : j;
            dx = p[2 * j1] - p[2 * j0], dy = p[2 * j1 + 1] - p[2 * j0 + 1];
            const float l = hypotf(dx, dy);
            dx = l > 1e-6f ? dx / l : 1.0f, dy = l > 1e-6f ? dy / l : 0.0f;
        };
        for (size_t j = 0; j < na; ++j, ++pts)
        {
            float ax, ay;
            dir(pa, j, ax, ay);
            bool hit = false;
            for (size_t b = 0; b < kept.size() && !hit; ++b)
            {
                if (b == a || kept[b].filled)
                    continue;
                const std::vector<float>& pb = kept[b].pts;
                for (size_t q = 0; 2 * q + 1 < pb.size() && !hit; ++q)
                {
                    const float reach = o.els[kept[a].at].half[j] + o.els[kept[b].at].half[q];
                    if (fabsf(pb[2 * q] - pa[2 * j]) >= reach || hypotf(pb[2 * q] - pa[2 * j], pb[2 * q + 1] - pa[2 * j + 1]) >= reach)
                        continue;
                    float bx, by;
                    dir(pb, q, bx, by);
                    // (... and lying beside it, not ahead of its end: two arms of one straight line meet end to end)
                    const float ox = pb[2 * q] - pa[2 * j], oy = pb[2 * q + 1] - pa[2 * j + 1];
                    hit = fabsf(ax * bx + ay * by) >= 0.7071f && fabsf(ox * ax + oy * ay) <= fabsf(ox * ay - oy * ax) + 0.5f;
                }
            }
            fused += hit;
        }
    }
    o.merged = pts ? static_cast<float>(fused) / static_cast<float>(pts) : 0.0f;
    o.fail = kept.empty() ? "too short" :o.kept < kKeptMin ? "kept" : o.merged > kMergedMax ? "merged" : o.opening < kOpenMin ? "opening" : "";
    if (!o.fail.empty())
        return o.els.clear(), o.drawn = "glow", o.why = "illegible", o;
    o.drawn = along ? "along" : "shapes";
    return o;
}

std::string Summary(const Trace& t)
{
    if (!t.done)
        return "not traced";
    char b[224];
    if (!t.fallback.empty())
        snprintf(b, sizeof b, "fallback %s", t.fallback.c_str());
    else if (t.kind == "material")
        snprintf(b, sizeof b, "material, blobs %d, spread %.2f, asym %.2f", t.blobs, t.spread, t.asym);
    else
    {
        int cornered = 0;
        for (const Element& e : t.elems)
            cornered += e.cornered;
        snprintf(b, sizeof b, "%s %d, F %.2f, %s (lump %.2f, hull %.2f, corners %d, straight %.2f, long %.2f, light's %.2f%s)", t.kind.c_str(),
                 static_cast<int>(t.elems.size()), t.explained, t.form.c_str(), t.lumpShare, t.hullFill, t.corners, t.straight, t.elong, t.elongLight,
                 cornered ? ", a cornered shape" : "");
    }
    return b;
}
} // namespace motiftrace
