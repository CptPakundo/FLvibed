// A model drawn small (h2_modelcell.h).
#include "h2_modelcell.h"

#include <algorithm>
#include <cmath>

namespace h2
{
namespace
{
constexpr int kSub = 4;          // samples a texel each way (its coverage in sixteenths)
constexpr float kEndShare = 0.04f; // the hindmost share of a ship's length its tail is the middle of
constexpr float kFar = 1e30f;
// ---- the look (chosen on `flbench models`' sheet, 10 Dec 2026); px: the screen's
constexpr float kRimIn = 0.75f, kRimOut = 0.75f; // the bright outline, inside and outside the model's own edge (px)
constexpr float kRimTail = 0.45f;                // its light at a ship's tail (1 at the nose; a solar's 1 all round)
constexpr float kEdge = 1.5f, kEdgeA = 0.75f;    // the dark line outside it (px), its strength
// the body's light, from kDark to kLit by three shares of one sum: a face's turn toward the nose, its turn upward, its place from
// the tail to the nose
constexpr float kDark = 0.10f, kLit = 0.95f, kFace = 0.35f, kUp = 0.25f, kAlong = 0.40f;
// a view foreshortened (a long ship from the front) is drawn at least this share of the mark's size: an attitude is read from the
// light, a speck is read from nothing
constexpr float kLeast = 0.66f;
constexpr float kApart = 4; // two engines this far apart (px) are two lights

float Clamp1(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
float Step(float a, float b, float v)
{
    const float t = Clamp1((v - a) / (b - a));
    return t * t * (3 - 2 * t);
}
uint32_t Grey(float g, float a)
{
    const uint32_t v = static_cast<uint32_t>(Clamp1(g) * 255 + 0.5f);
    return static_cast<uint32_t>(Clamp1(a) * 255 + 0.5f) << 24 | v << 16 | v << 8 | v;
}
// a face's light: how it turns to the nose, upward, and where it stands along the ship
float LightOf(const CellModel& cm, const float n[3], float z)
{
    const float up = 0.5f + 0.5f * n[1];
    if (!cm.ahead) // (no nose: from above alone, over the same range)
        return kDark + (kLit - kDark) * (0.15f + 0.70f * up);
    const float face = 0.5f - 0.5f * n[2], len = cm.hi[2] - cm.lo[2], along = len > 0 ? (cm.hi[2] - z) / len : 0.5f;
    return kDark + (kLit - kDark) * (kFace * face + kUp * up + kAlong * along) / (kFace + kUp + kAlong);
}
void NormalOf(const float a[3], const float b[3], const float c[3], float n[3])
{
    const float u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    n[0] = u[1] * v[2] - u[2] * v[1], n[1] = u[2] * v[0] - u[0] * v[2], n[2] = u[0] * v[1] - u[1] * v[0];
    const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    for (int i = 0; i < 3; ++i)
        n[i] = l > 0 ? n[i] / l : 0;
}
// a triangle's normal on the eye's side (a hull's faces are wound either way in mods' files: the side seen is the one lit)
void SeenNormal(const CellModel& cm, const Seen& s, const uint32_t* t, float n[3])
{
    const std::vector<shipshape::P3>& pts = cm.m->points;
    NormalOf(pts[t[0]].v, pts[t[1]].v, pts[t[2]].v, n);
    if (s.At(n).z < 0)
        n[0] = -n[0], n[1] = -n[1], n[2] = -n[2];
}

// the model's triangles on a cell's samples, W x H of them
struct Raster
{
    struct Tri
    {
        float x[3], y[3], z[3], area; // area 0: on its edge, nothing of it seen
        int x0, y0, x1, y1;           // its box, both ends in it
    };
    const Seen s;
    const int W, H;
    Raster(const CellModel& cm, const Eye& e, const Cell& c) : s(e), W(c.w * kSub), H(c.h * kSub), T(cm.m->tris)
    {
        const float K = c.scale * kSub, halfW = W / 2.0f, halfH = H / 2.0f;
        seen.reserve(cm.m->points.size());
        for (const shipshape::P3& p : cm.m->points)
        {
            const V3 q = s.At(p.v);
            seen.push_back({(q.x - c.mid.x) * K + halfW, (q.y - c.mid.y) * K + halfH, q.z});
        }
    }
    Tri At(size_t i) const
    {
        Tri t;
        for (int j = 0; j < 3; ++j)
        {
            const V3& q = seen[T[i + j]];
            t.x[j] = q.x, t.y[j] = q.y, t.z[j] = q.z;
        }
        const float *x = t.x, *y = t.y, area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
        t.area = std::fabs(area) < 1e-6f ? 0 : area;
        t.x0 = std::max(0, static_cast<int>(std::floor(std::min({x[0], x[1], x[2]}))));
        t.x1 = std::min(W - 1, static_cast<int>(std::ceil(std::max({x[0], x[1], x[2]}))));
        t.y0 = std::max(0, static_cast<int>(std::floor(std::min({y[0], y[1], y[2]}))));
        t.y1 = std::min(H - 1, static_cast<int>(std::ceil(std::max({y[0], y[1], y[2]}))));
        return t;
    }
    double Work() const // (CellWork)
    {
        double n = 0;
        for (size_t i = 0; i + 2 < T.size(); i += 3)
        {
            const Tri t = At(i);
            n += kTriWork + (t.area ? static_cast<double>(std::max(0, t.x1 - t.x0 + 1)) * std::max(0, t.y1 - t.y0 + 1) : 0);
        }
        return n;
    }

  private:
    const std::vector<uint32_t>& T;
    std::vector<V3> seen;
};

// the squared distance to the nearest set sample along one line (Felzenszwalb's lower envelope of parabolas): rows, then columns
void Line(const float* f, int n, int step, float* out, std::vector<int>& v, std::vector<float>& z)
{
    v.assign(static_cast<size_t>(n), 0), z.assign(static_cast<size_t>(n) + 1, 0);
    int k = 0;
    z[0] = -kFar, z[1] = kFar;
    for (int q = 1; q < n; ++q)
    {
        float s = 0;
        for (;;)
        {
            const int r = v[static_cast<size_t>(k)];
            s = ((f[q * step] + static_cast<float>(q * q)) - (f[r * step] + static_cast<float>(r * r))) / static_cast<float>(2 * (q - r));
            if (s > z[static_cast<size_t>(k)] || k == 0)
                break;
            --k;
        }
        if (s <= z[static_cast<size_t>(k)]) // (k 0: the first parabola hidden whole)
            v[0] = q, z[0] = -kFar, z[1] = kFar;
        else
            ++k, v[static_cast<size_t>(k)] = q, z[static_cast<size_t>(k)] = s, z[static_cast<size_t>(k) + 1] = kFar;
    }
    k = 0;
    for (int q = 0; q < n; ++q)
    {
        while (z[static_cast<size_t>(k) + 1] < static_cast<float>(q))
            ++k;
        const int r = v[static_cast<size_t>(k)];
        out[q] = static_cast<float>((q - r) * (q - r)) + f[r * step];
    }
}
std::vector<float> Distance(const std::vector<uint8_t>& set, uint8_t to, int W, int H)
{
    constexpr float kNone = 1e8f;
    std::vector<float> d(set.size()), row(static_cast<size_t>(std::max(W, H)));
    for (size_t i = 0; i < set.size(); ++i)
        d[i] = set[i] == to ? 0 : kNone;
    std::vector<int> v;
    std::vector<float> z;
    for (int y = 0; y < H; ++y)
    {
        float* r = &d[static_cast<size_t>(y) * W];
        Line(r, W, 1, row.data(), v, z);
        std::copy_n(row.begin(), W, r);
    }
    for (int x = 0; x < W; ++x)
    {
        Line(&d[static_cast<size_t>(x)], H, W, row.data(), v, z);
        for (int y = 0; y < H; ++y)
            d[static_cast<size_t>(y) * W + x] = std::sqrt(row[static_cast<size_t>(y)]);
    }
    return d;
}
} // namespace

CellModel CellModelOf(const shipshape::Model& m, bool ship)
{
    CellModel c;
    c.m = &m, c.ahead = ship;
    if (m.points.empty())
        return c;
    for (int i = 0; i < 3; ++i)
    {
        float lo = kFar, hi = -kFar;
        for (const shipshape::P3& p : m.points)
            lo = std::min(lo, p.v[i]), hi = std::max(hi, p.v[i]);
        c.lo[i] = lo, c.hi[i] = hi;
        c.size = std::max(c.size, hi - lo);
        c.tail[i] = (lo + hi) / 2;
    }
    if (!ship)
        return c;
    const float end = (c.hi[2] - c.lo[2]) * kEndShare;
    for (int i = 0; i < 3; ++i) // (the box of that end's points: a dense part does not pull it)
    {
        float lo = kFar, hi = -kFar;
        for (const shipshape::P3& p : m.points)
            if (p.v[2] >= c.hi[2] - end)
                lo = std::min(lo, p.v[i]), hi = std::max(hi, p.v[i]);
        if (hi >= lo)
            c.tail[i] = (lo + hi) / 2, c.tailW = i == 0 ? hi - lo : i == 1 ? std::min(c.tailW, hi - lo) : c.tailW;
    }
    return c;
}

int CellSide(float px)
{
    // (each side of the middle: the outline, the dark line, its fade and a clear texel: a quad's bilinear edge samples nothing)
    return 2 * static_cast<int>(std::ceil(px / 2 + kRimOut + kEdge + 2));
}

bool CellOf(const CellModel& cm, const Eye& e, float px, Cell& out)
{
    out = Cell();
    if (!cm.m || cm.m->tris.size() < 3 || !(cm.size > 0) || !(px > 0))
        return false;
    const Seen s(e);
    float x0 = kFar, y0 = kFar, x1 = -kFar, y1 = -kFar;
    for (const shipshape::P3& p : cm.m->points)
    {
        const V3 q = s.At(p.v);
        x0 = std::min(x0, q.x), x1 = std::max(x1, q.x), y0 = std::min(y0, q.y), y1 = std::max(y1, q.y);
    }
    const float span = std::max(x1 - x0, y1 - y0);
    if (!(span > 0))
        return false;
    out.mid = {(x0 + x1) / 2, (y0 + y1) / 2}, out.px = px;
    out.scale = std::min(px, std::max(kLeast * px, span / cm.size * px)) / span;
    out.size = {(x1 - x0) * out.scale, (y1 - y0) * out.scale};
    out.w = CellSide(out.size.x), out.h = CellSide(out.size.y);
    return true;
}

double CellWork(const CellModel& cm, const Eye& e, const Cell& c) { return Raster(cm, e, c).Work(); }
bool BakeCell(const CellModel& cm, const Eye& e, Cell& c)
{
    const Raster r(cm, e, c);
    if (r.Work() > kCellMost)
        return false;
    const Seen& s = r.s;
    const int w = c.w, h = c.h, W = r.W, H = r.H;
    const float halfW = W / 2.0f, halfH = H / 2.0f;
    std::vector<float> depth(static_cast<size_t>(W) * H, -kFar), light(depth.size(), 0.0f);
    std::vector<uint8_t> hit(depth.size(), 0);
    const std::vector<uint32_t>& T = cm.m->tris;
    for (size_t i = 0; i + 2 < T.size(); i += 3)
    {
        const Raster::Tri t = r.At(i);
        if (!t.area)
            continue;
        const float *x = t.x, *y = t.y, *z = t.z;
        float nrm[3];
        SeenNormal(cm, s, &T[i], nrm);
        for (int yy = t.y0; yy <= t.y1; ++yy)
            for (int xx = t.x0; xx <= t.x1; ++xx)
            {
                const float qx = xx + 0.5f, qy = yy + 0.5f;
                const float b1 = ((qx - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (qy - y[0])) / t.area;
                const float b2 = ((x[1] - x[0]) * (qy - y[0]) - (qx - x[0]) * (y[1] - y[0])) / t.area;
                if (b1 < 0 || b2 < 0 || b1 + b2 > 1)
                    continue;
                const float zz = z[0] + b1 * (z[1] - z[0]) + b2 * (z[2] - z[0]);
                const size_t at = static_cast<size_t>(yy) * W + xx;
                if (zz <= depth[at])
                    continue;
                const std::vector<shipshape::P3>& P0 = cm.m->points;
                const float mz = P0[T[i]].v[2] + b1 * (P0[T[i + 1]].v[2] - P0[T[i]].v[2]) + b2 * (P0[T[i + 2]].v[2] - P0[T[i]].v[2]);
                depth[at] = zz, hit[at] = 1, light[at] = LightOf(cm, nrm, mz);
            }
    }
    const std::vector<float> outside = Distance(hit, 1, W, H), inside = Distance(hit, 0, W, H);
    c.argb.assign(static_cast<size_t>(w) * h, 0);
    // the outline's light: its place on the screen between the nose's side and the tail's, whole as the nose comes to the eye
    auto rim = [&](float x, float y) {
        const float g = 0.5f + 0.5f * (-s.az.z - (s.az.x * (x - halfW) + s.az.y * (y - halfH)) / (kSub * c.px / 2));
        return cm.ahead ? kRimTail + (1 - kRimTail) * Clamp1(g) : 1;
    };
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            float a = 0, g = 0;
            for (int j = 0; j < kSub * kSub; ++j)
            {
                const size_t at = static_cast<size_t>(y * kSub + j / kSub) * W + x * kSub + j % kSub;
                const float off = outside[at] / kSub; // (px past the model's edge)
                const float line = rim(static_cast<float>(x * kSub + j % kSub), static_cast<float>(y * kSub + j / kSub));
                float sa = 0, sg = 0;
                if (hit[at])
                    sa = 1, sg = inside[at] / kSub <= kRimIn ? line : light[at];
                else if (off <= kRimOut)
                    sa = 1, sg = line;
                else
                    sa = kEdgeA * (1 - Step(kEdge, kEdge + 1, off - kRimOut));
                a += sa, g += sa * sg;
            }
            if (a > 0)
                c.argb[static_cast<size_t>(y) * w + x] = Grey(g / a, a / (kSub * kSub));
        }
    return true;
}

void LightsOf(const CellModel& cm, const Eye& e, const Cell& cell, std::vector<CellLight>& out)
{
    out.clear();
    if (!cm.m || !cm.ahead)
        return;
    const Seen s(e);
    auto add = [&](const float at[3], float size) {
        const V3 q = s.At(at);
        out.push_back({{(q.x - cell.mid.x) * cell.scale, (q.y - cell.mid.y) * cell.scale}, (size > 0 ? size : cm.tailW) * cell.scale});
    };
    for (const shipshape::Engine& g : cm.m->engines)
        add(g.at.v, g.size);
    if (out.empty())
        add(cm.tail, cm.tailW);
    for (size_t i = 0; i < out.size(); ++i) // (nine at most: shipshape.h Engine)
        for (size_t j = i + 1; j < out.size();)
        {
            CellLight &a = out[i], &b = out[j];
            const float d = std::hypot(a.at.x - b.at.x, a.at.y - b.at.y);
            if (d >= kApart)
            {
                ++j;
                continue;
            }
            a = {{(a.at.x + b.at.x) / 2, (a.at.y + b.at.y) / 2}, std::max(a.size, b.size) + d};
            out.erase(out.begin() + static_cast<std::ptrdiff_t>(j));
            j = i + 1; // (its middle moved: the others looked at again)
        }
}

void BakeLight(int n, std::vector<uint32_t>& argb)
{
    argb.assign(static_cast<size_t>(n) * n, 0);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            argb[static_cast<size_t>(y) * n + x] = Grey(1, 1 - Step(0.25f, 1.0f, std::hypot(x + 0.5f - n / 2.0f, y + 0.5f - n / 2.0f) / (n / 2.0f)));
}
void BakeTrail(int w, int h, std::vector<uint32_t>& argb)
{
    argb.assign(static_cast<size_t>(w) * h, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const float s = (x + 0.5f) / w, t = std::fabs((y + 0.5f) / h * 2 - 1);
            argb[static_cast<size_t>(y) * w + x] = Grey(1, (1 - Step(0.55f, 1.0f, t / (1 - 0.40f * s))) * std::sqrt(1 - s));
        }
}
} // namespace h2
