// HUD 2's edge arrow placement (h2_edge.h): the v9 rule, moved from tools\bench\h2core.cpp (its arrow sweep calls this).
#include "h2_edge.h"

#include "h2_elements.h"

#include <algorithm>
#include <cmath>

namespace h2
{
namespace
{
// squared distance (cells) from each cell to the nearest seed cell (Felzenszwalb and Huttenlocher's exact transform)
std::vector<double> SquaredDistance(const std::vector<uint8_t>& seed, int gw, int gh)
{
    const double inf = 1e20, far = 4.0 * (double(gw) * gw + double(gh) * gh); // (`far`: no seed; finite so the sums stay exact)
    std::vector<double> d(seed.size());
    for (size_t i = 0; i < seed.size(); ++i)
        d[i] = seed[i] ? 0 : far;
    const int n = std::max(gw, gh);
    std::vector<double> f(n), out(n), z(n + 1);
    std::vector<int> v(n);
    auto pass = [&](int len) {
        int k = 0;
        v[0] = 0, z[0] = -inf, z[1] = inf;
        auto cross = [&](int q, int p) { return ((f[q] + double(q) * q) - (f[p] + double(p) * p)) / (2.0 * q - 2.0 * p); };
        for (int q = 1; q < len; ++q)
        {
            double s = cross(q, v[k]);
            while (s <= z[k]) // (z[0] is -inf: k never goes below 0)
                --k, s = cross(q, v[k]);
            ++k, v[k] = q, z[k] = s, z[k + 1] = inf;
        }
        k = 0;
        for (int q = 0; q < len; ++q)
        {
            while (z[k + 1] < q)
                ++k;
            out[q] = (double(q) - v[k]) * (double(q) - v[k]) + f[v[k]];
        }
    };
    for (int i = 0; i < gw; ++i)
    {
        for (int j = 0; j < gh; ++j)
            f[j] = d[static_cast<size_t>(j) * gw + i];
        pass(gh);
        for (int j = 0; j < gh; ++j)
            d[static_cast<size_t>(j) * gw + i] = out[j];
    }
    for (int j = 0; j < gh; ++j)
    {
        for (int i = 0; i < gw; ++i)
            f[i] = d[static_cast<size_t>(j) * gw + i];
        pass(gw);
        for (int i = 0; i < gw; ++i)
            d[static_cast<size_t>(j) * gw + i] = out[i];
    }
    return d;
}
// a box and a keep-out's disc share area (the nearest point of the box to the centre inside the disc)
bool BoxDisc(const EdgeBox& b, const KeepOut& k)
{
    const float x0 = std::fmax(b.x0, k.x0), x1 = std::fmin(b.x1, k.x1), y0 = std::fmax(b.y0, k.y0), y1 = std::fmin(b.y1, k.y1);
    if (x1 <= x0 || y1 <= y0)
        return false;
    const float nx = std::fmin(x1, std::fmax(x0, k.cx)) - k.cx, ny = std::fmin(y1, std::fmax(y0, k.cy)) - k.cy;
    return nx * nx + ny * ny < k.r * k.r;
}
} // namespace

void ArrowKit::Set(float uu, int n, float szU, float stepU)
{
    u = uu, chevrons = std::max(1, std::min(6, n)), sz = szU * u, step = stepU;
    depth = (chevrons - 1) * step * u + 0.8f * sz;
    half = hypotf(depth / 2, sz) + 2 * u;
}

// the label's box (the mark's room, the name, the range; 0.6 px above and below its middle line) from the anchor at place lp,
// passing on side sw (+1 below the chevrons, -1 above): its box's centre runs at a fixed distance round the chevrons' circle,
// never nearer than at rest - up (or down) its side, a quarter turn, across, a quarter turn, back to the middle line - lp the
// share of that way gone, so the label never crosses them. Returns its left and its middle line's offset
P ArrowKit::LabelAt(float lp, float sw) const
{
    const float w = MarkRoom() + LabelWidth(), hh = 0.6f * px, rho = Clear(), q = 1.5707963f * rho;
    float s = std::fmax(0.0f, std::fmin(1.0f, lp)) * (2 * hh + 2 * q + w), cx = 0, cy = 0; // (the box's centre)
    if (s <= hh) // (along its side, to the corner's height)
        cx = -rho - w / 2, cy = s;
    else if ((s -= hh) <= q) // (round the near corner)
        cx = -w / 2 - rho * cosf(s / rho), cy = hh + rho * sinf(s / rho);
    else if ((s -= q) <= w) // (across)
        cx = -w / 2 + s, cy = hh + rho;
    else if ((s -= w) <= q) // (round the far corner)
        cx = w / 2 + rho * sinf(s / rho), cy = hh + rho * cosf(s / rho);
    else // (back down its side)
        cx = rho + w / 2, cy = hh - (s - q);
    return {cx - w / 2, sw * cy};
}
EdgeBox ArrowKit::Foot(float lp, float sw) const // (the footprint about the anchor)
{
    const P l = LabelAt(lp, sw);
    const float h = 0.6f * px, x1 = l.x + MarkRoom() + LabelWidth();
    return {std::fmin(-half, l.x), std::fmin(-half, l.y - h), std::fmax(half, x1), std::fmax(half, l.y + h)};
}

P EdgePoint(float p, float W, float H)
{
    p = EdgeMod(EdgeMod(p, 2 * (W + H)) + 2 * (W + H), 2 * (W + H));
    return {p < W ? p : p < W + H ? W : p < 2 * W + H ? W - (p - W - H) : 0, p < W ? 0 : p < W + H ? p - W : p < 2 * W + H ? H : H - (p - 2 * W - H)};
}
float EdgePlace(float W, float H, float dx, float dy)
{
    const float tx = fabsf(dx) > 1e-6f ? W / 2 / fabsf(dx) : 1e30f, ty = fabsf(dy) > 1e-6f ? H / 2 / fabsf(dy) : 1e30f;
    if (ty <= tx)
    {
        const float x = W / 2 + dx * ty;
        return dy < 0 ? x : W + H + (W - x);
    }
    const float y = H / 2 + dy * tx;
    return dx > 0 ? W + y : 2 * W + H + (H - y);
}
int EdgeHalf(float edgeX, float W, int held, float hold)
{
    const float past = edgeX - W / 2;
    return held != 0 && held * past >= -hold ? held : past > 0 ? 1 : -1;
}
int BearingHalf(const EdgeArrowRule& r, float bearing, float W, float H, int held)
{
    const float a = bearing * 3.14159265f / 180;
    return EdgeHalf(EdgePoint(EdgePlace(W, H, sinf(a), -cosf(a)), W, H).x, W, held, r.hysteresisPx * H / 1080);
}
bool OnHalf(float x, int half, float edgeX, float W) { return half * (x - W / 2) >= std::fmin(0.0f, half * (edgeX - W / 2)); }
float EdgeFrom(float a, float c, float L)
{
    float d = EdgeMod(a - c, L);
    if (d > L / 2)
        d -= L;
    else if (d <= -L / 2)
        d += L;
    return d;
}
float EdgeBearing(float p, float W, float H)
{
    const P e = EdgePoint(p, W, H);
    const float a = atan2f(e.x - W / 2, H / 2 - e.y) * 180 / 3.14159265f;
    return a < 0 ? a + 360 : a;
}
P RailAt(const EdgeRail& R, float s)
{
    s = EdgeMod(EdgeMod(s, R.len) + R.len, R.len);
    const size_t i = std::min(R.pts.size() - 1, static_cast<size_t>(std::upper_bound(R.cum.begin(), R.cum.end(), s) - R.cum.begin()) - 1);
    const P a = R.pts[i], c = R.pts[(i + 1) % R.pts.size()];
    const float seg = R.cum[i + 1] - R.cum[i], t = seg > 0 ? (s - R.cum[i]) / seg : 0;
    return {a.x + (c.x - a.x) * t, a.y + (c.y - a.y) * t};
}
float FootEdge(const EdgeBox& f, P at, float W, float H)
{
    return std::fmin(std::fmin(at.x + f.x0, at.y + f.y0), std::fmin(W - at.x - f.x1, H - at.y - f.y1));
}
bool FootHits(const EdgeBox& f, P at, float W, float H, const std::vector<KeepOut>& keep)
{
    const EdgeBox b{at.x + f.x0, at.y + f.y0, at.x + f.x1, at.y + f.y1};
    if (b.x0 < 0 || b.y0 < 0 || b.x1 > W || b.y1 > H)
        return true;
    for (const KeepOut& k : keep)
        if (k.circle ? BoxDisc(b, k) : std::fmin(b.x1, k.x1) - std::fmax(b.x0, k.x0) > 0.5f && std::fmin(b.y1, k.y1) - std::fmax(b.y0, k.y0) > 0.5f)
            return true;
    return false;
}

// the rail for a footprint `ft` (a box about the arrow's anchor: x0 / y0 <= 0 <= x1 / y1); the free region's own corners are
// not rounded, so a gap narrower than two radii stays open for the forms that fit in it
EdgeRail BuildEdgeRail(const EdgeArrowRule& r, float W, float H, float b, const EdgeBox& ft, const std::vector<KeepOut>& keep)
{
    EdgeRail o;
    o.fw = ft.x1 - ft.x0, o.fh = ft.y1 - ft.y0;
    const float k = H / 1080.0f, g = std::fmax(1.0f, r.gridPx * k), G = r.gapH * H, rho = r.cornerRadius * k, in = EdgeInset(r, b, H);
    // (a rounded turn round an element's corner cuts that corner of the gap; it stays off the element while the radius is at
    // most gap / (1 - 1/sqrt 2) = 3.41 gaps: else the rule refuses, it does not draw on an element)
    if (rho > 3.41f * G)
        return o.why = "cornerRadius over 3.41 x the gap (a rounded turn could reach an element)", o;
    const int gw = static_cast<int>(W / g), gh = static_cast<int>(H / g);
    if (gw < 4 || gh < 4)
        return o.why = "the screen too small for the rail's grid", o;
    std::vector<uint8_t> fr(static_cast<size_t>(gw) * gh, 0), ob(fr.size(), 0);
    // the footprint's centre inside the inset screen (fr); the centres whose footprint, grown by the gap, crosses a keep-out (ob)
    const float bx0 = in - ft.x0, bx1 = W - in - ft.x1, by0 = in - ft.y0, by1 = H - in - ft.y1;
    for (int j = 0; j < gh; ++j)
        for (int i = 0; i < gw; ++i)
        {
            const float x = (i + 0.5f) * g, y = (j + 0.5f) * g;
            fr[static_cast<size_t>(j) * gw + i] = x >= bx0 && x <= bx1 && y >= by0 && y <= by1;
        }
    const float ax0 = ft.x0 - G, ay0 = ft.y0 - G, ax1 = ft.x1 + G, ay1 = ft.y1 + G; // (the footprint grown by the gap)
    auto cells = [&](float x0, float y0, float x1, float y1, auto&& hit) {
        for (int j = std::max(0, static_cast<int>(y0 / g) - 1); j < std::min(gh, static_cast<int>(y1 / g) + 2); ++j)
            for (int i = std::max(0, static_cast<int>(x0 / g) - 1); i < std::min(gw, static_cast<int>(x1 / g) + 2); ++i)
                if (hit((i + 0.5f) * g, (j + 0.5f) * g))
                    ob[static_cast<size_t>(j) * gw + i] = 1;
    };
    for (const KeepOut& q : keep)
        if (!q.circle)
            cells(q.x0 - ax1, q.y0 - ay1, q.x1 - ax0, q.y1 - ay0,
                  [&](float x, float y) { return x > q.x0 - ax1 && x < q.x1 - ax0 && y > q.y0 - ay1 && y < q.y1 - ay0; });
        else // (the arch: its disc inside its box)
            cells(q.x0 - ax1, q.y0 - ay1, q.x1 - ax0, q.y1 - ay0, [&](float x, float y) {
                const float x0 = std::fmax(x + ax0, q.x0), x1 = std::fmin(x + ax1, q.x1), y0 = std::fmax(y + ay0, q.y0), y1 = std::fmin(y + ay1, q.y1);
                if (x1 <= x0 || y1 <= y0)
                    return false;
                const float nx = std::fmin(x1, std::fmax(x0, q.cx)) - q.cx, ny = std::fmin(y1, std::fmax(y0, q.cy)) - q.cy;
                return nx * nx + ny * ny <= q.r * q.r;
            });
    // the turns rounded by rho without moving a straight stretch: the keep-outs opened (their corners rounded, inside the gap)
    const double rc = rho / g;
    auto open = [&](std::vector<uint8_t>& m) {
        std::vector<uint8_t> seed(m.size());
        for (size_t i = 0; i < m.size(); ++i)
            seed[i] = !m[i];
        std::vector<double> d = SquaredDistance(seed, gw, gh);
        for (size_t i = 0; i < m.size(); ++i)
            seed[i] = m[i] && d[i] > rc * rc;
        d = SquaredDistance(seed, gw, gh);
        for (size_t i = 0; i < m.size(); ++i)
            m[i] = d[i] <= rc * rc + 1e-6;
    };
    open(ob);
    for (size_t i = 0; i < fr.size(); ++i)
        fr[i] = fr[i] && !ob[i];
    auto room = [&](float x, float y) {
        const int i = static_cast<int>(floorf(x / g)), j = static_cast<int>(floorf(y / g));
        return i >= 0 && j >= 0 && i < gw && j < gh && fr[static_cast<size_t>(j) * gw + i];
    };
    if (!room(W / 2, H / 2))
        return o.why = "the screen's middle has no room for the arrow", o;
    // the rail as seen from the middle: one line from the middle a px of the screen edge, clockwise from the top-left corner;
    // on each, the farthest place the anchor reaches (half-px steps) before it first leaves the free region. Where two
    // neighbouring lines' places differ by over a px, a radial step joins them on the line that reaches farther
    const float L = 2 * (W + H), step = 0.5f;
    const int M = static_cast<int>(L + 0.5f);
    std::vector<float> rr(M), ux(M), uy(M), pl(M);
    for (int i = 0; i < M; ++i)
    {
        pl[i] = L * i / M;
        const P e = EdgePoint(pl[i], W, H);
        const float ex = e.x - W / 2, ey = e.y - H / 2, len = hypotf(ex, ey);
        ux[i] = ex / len, uy[i] = ey / len;
        float t = 0;
        while (t + step <= len && room(W / 2 + ux[i] * (t + step), H / 2 + uy[i] * (t + step)))
            t += step;
        rr[i] = t;
    }
    for (int i = 0; i < M; ++i)
    {
        const int j = (i + 1) % M;
        const float pj = j ? pl[j] : L; // (the last join lies on the first line, one round on: the places never fall)
        o.pts.push_back({W / 2 + ux[i] * rr[i], H / 2 + uy[i] * rr[i]}), o.ray.push_back(pl[i]);
        if (rr[j] > rr[i] + 1)
            o.pts.push_back({W / 2 + ux[j] * rr[i], H / 2 + uy[j] * rr[i]}), o.ray.push_back(pj);
        else if (rr[i] > rr[j] + 1)
            o.pts.push_back({W / 2 + ux[i] * rr[j], H / 2 + uy[i] * rr[j]}), o.ray.push_back(pl[i]);
    }
    o.rr = rr;
    const size_t N = o.pts.size();
    o.cum.resize(N + 1);
    for (size_t i = 0; i < N; ++i)
        o.cum[i + 1] = o.cum[i] + hypotf(o.pts[(i + 1) % N].x - o.pts[i].x, o.pts[(i + 1) % N].y - o.pts[i].y);
    o.len = o.cum[N];
    o.top = H;
    for (const P& q : o.pts)
        o.top = std::fmin(o.top, q.y);
    for (int s = 0; s < 2; ++s) // (EdgeRail::low: here once, not by each arrow's each step - a walk of every point twice)
    {
        float edge = s ? -1e30f : 1e30f;
        for (const P& q : o.pts)
            edge = s ? std::max(edge, q.x) : std::min(edge, q.x);
        for (const P& q : o.pts)
            if (fabsf(q.x - edge) <= 3 && (!o.lowOn[s] || q.y > o.low[s].y))
                o.low[s] = q, o.lowOn[s] = true;
    }
    return o;
}

EdgeArrowRails BuildEdgeArrowRails(const EdgeArrowRule& r, const EdgeFeet& foot, float W, float H, float b, const std::vector<KeepOut>& keep)
{
    EdgeArrowRails o;
    o.L = 2 * (W + H);
    const float in = EdgeInset(r, b, H), tol = 3 * H / 1080; // (on the edge: at the inset, within 3 px)
    for (int s = 0; s < 2; ++s)
    {
        o.foot[s] = foot.at[s]; // (at rest: on the middle line, either way round)
        o.rail[s] = BuildEdgeRail(r, W, H, b, o.foot[s], keep);
        const EdgeRail& R = o.rail[s];
        o.place[s].assign(R.why.empty() ? R.pts.size() : 0, -1.0f);
        for (size_t i = 0; i < o.place[s].size(); ++i)
            if (FootEdge(o.foot[s], R.pts[i], W, H) <= in + tol)
                o.place[s][i] = fmodf(R.ray[i], o.L);
        // the gaps: the rail's runs of points on the edge, kept only if at least as long along the edge as the form is tall: a
        // shorter one is a slot the arrow can enter only along its own line from the middle (every move a glide; OW 4 Dec 21:33)
        const std::vector<float>& p = o.place[s];
        const size_t N = p.size();
        size_t from = 0;
        while (from < N && p[from] >= 0)
            ++from;
        std::vector<std::vector<int>> runs;
        for (size_t m = 1; m <= N; ++m)
        {
            const size_t i = (from + m) % N;
            if (p[i] < 0)
                continue;
            if (runs.empty() || p[(i + N - 1) % N] < 0)
                runs.emplace_back();
            runs.back().push_back(static_cast<int>(i));
        }
        for (const std::vector<int>& g : runs)
        {
            float lo = 0, hi = 0;
            for (int i : g)
                lo = std::fmin(lo, EdgeFrom(p[i], p[g[0]], o.L)), hi = std::fmax(hi, EdgeFrom(p[i], p[g[0]], o.L));
            if (hi - lo >= o.foot[s].y1 - o.foot[s].y0)
                o.gapPts.push_back(g), o.gapSide.push_back(s);
        }
    }
    return o;
}

GapSought SeekGap(const EdgeArrowRule& r, const EdgeArrowRails& rails, int half, float place, int inUse, bool sideOnly, float W, float H)
{
    const int s = half > 0 ? 0 : 1; // (the label toward the middle)
    const float hold = r.hysteresisPx * H / 1080, edgeX = EdgePoint(place, W, H).x;
    GapSought o;
    o.d = r.seekPx * H / 1080 + (inUse >= 0 ? hold : 0);
    for (size_t g = 0; g < rails.gapPts.size(); ++g)
    {
        if (rails.gapSide[g] != s)
            continue;
        const float nearer = static_cast<int>(g) == inUse ? hold : 0;
        for (int i : rails.gapPts[g])
        {
            const float x = EdgePoint(rails.place[s][i], W, H).x, d = fabsf(EdgeFrom(rails.place[s][i], place, rails.L)) - nearer;
            if (d < o.d && (sideOnly ? half * (x - W / 2) >= W / 2 : OnHalf(x, half, edgeX, W)))
                o.d = d, o.gap = static_cast<int>(g), o.at = i;
        }
    }
    return o;
}

float RailOnRay(const EdgeRail& R, float p, P near, float W, float H)
{
    const float L = 2 * (W + H), e = 0.01f;
    p = EdgeMod(EdgeMod(p, L) + L, L);
    const size_t N = R.pts.size();
    size_t i = static_cast<size_t>(std::upper_bound(R.ray.begin(), R.ray.end(), p) - R.ray.begin()) - 1; // (ray[0] is 0)
    for (int c = 0; c < 4 && fabsf(EdgeFrom(R.ray[(i + N - 1) % N], p, L)) <= e; ++c) // (back to the first point on the line)
        i = (i + N - 1) % N;
    const P ep = EdgePoint(p, W, H);
    const float dx = ep.x - W / 2, dy = ep.y - H / 2;
    float best = 1e30f, s = R.cum[i];
    for (size_t m = 0; m < 6; ++m) // (the segments from there that reach the line: crossing it, or along it)
    {
        const size_t a = (i + m) % N, b = (a + 1) % N;
        const float da = EdgeFrom(R.ray[a], p, L), db = EdgeFrom(R.ray[b], p, L);
        if (da > e)
            break;
        if (db < -e)
            continue;
        const P A = R.pts[a], B = R.pts[b];
        const float bx = B.x - A.x, by = B.y - A.y, ax = A.x - W / 2, ay = A.y - H / 2, den = dx * by - dy * bx, l2 = bx * bx + by * by;
        float t = 0;
        if (fabsf(db - da) <= 2 * e) // (a radial step: its point nearest `near`)
            t = l2 > 0 ? ((near.x - A.x) * bx + (near.y - A.y) * by) / l2 : 0;
        else if (fabsf(den) > 1e-9f) // (else where it meets the line)
            t = -(dx * ay - dy * ax) / den;
        t = std::fmax(0.0f, std::fmin(1.0f, t));
        const float d = hypotf(A.x + bx * t - near.x, A.y + by * t - near.y);
        if (d < best)
            best = d, s = R.cum[a] + t * (R.cum[a + 1] - R.cum[a]);
    }
    return s;
}

namespace
{
// from `at` toward the point of rail R at arc position `target`, over the lines from the middle between them in turn (the
// arrow's place about the middle turns only toward the target's, or holds), at most v px in all and vr px toward or from the
// middle. The way, on each line, a distance from the middle: the rail's, except that a stretch the rail goes out along and
// comes back in from before the target is cut at the lower of its two sides; no steeper than `slope`; the arrow's own excess
// over that closed at the same slope, out no farther than C, the rail of the label's side drawn
P Glide(const EdgeRail& R, const EdgeRail& C, P at, float target, float v, float vr, float slope, float W, float H)
{
    const float L = 2 * (W + H), M = static_cast<float>(R.rr.size()), sp = L / M, cx = W / 2, cy = H / 2;
    const P g = RailAt(R, target);
    const float pa = EdgePlace(W, H, at.x - cx, at.y - cy), pg = EdgePlace(W, H, g.x - cx, g.y - cy), d = EdgeFrom(pg, pa, L);
    const float ra = hypotf(at.x - cx, at.y - cy), rg = hypotf(g.x - cx, g.y - cy);
    auto rail = [&](const EdgeRail& Q, float p) { return Q.rr[static_cast<size_t>(EdgeMod(EdgeMod(p, L) + L, L) / sp + 0.5f) % Q.rr.size()]; };
    std::vector<float> pl{pa}, rl{rail(R, pa)};
    const float dir = d >= 0 ? 1.0f : -1.0f, first = dir > 0 ? sp - fmodf(fmodf(pa, sp) + sp, sp) : fmodf(fmodf(pa, sp) + sp, sp);
    for (float o = first > 1e-3f ? first : sp; o < fabsf(d) - 1e-3f; o += sp)
        pl.push_back(pa + dir * o), rl.push_back(rail(R, pa + dir * o));
    pl.push_back(pa + d), rl.push_back(rg); // (the target: a point of the rail)
    const size_t n = rl.size();
    std::vector<float> suf(n), w(n);
    suf[n - 1] = rl[n - 1];
    for (size_t j = n - 1; j-- > 0;)
        suf[j] = std::fmin(suf[j + 1], rl[j]);
    {
        float lo = rl[0];
        for (size_t j = 0; j < n; ++j)
            lo = std::fmin(lo, rl[j]), w[j] = std::fmin(rl[j], std::fmax(lo, suf[j]));
    }
    for (size_t j = 1; j < n; ++j)
        w[j] = std::fmin(w[j], w[j - 1] + slope * fabsf(pl[j] - pl[j - 1]));
    for (size_t j = n - 1; j-- > 0;)
        w[j] = std::fmin(w[j], w[j + 1] + slope * fabsf(pl[j + 1] - pl[j]));
    const float xs = ra - w[0];
    for (size_t j = 0; j < n; ++j)
    {
        const float s = fabsf(pl[j] - pa) * slope;
        w[j] = xs > 0 ? std::fmax(w[j], std::fmin(rail(C, pl[j]), w[j] + xs - s)) : w[j] + std::fmin(0.0f, xs + s);
    }
    auto on = [&](float p, float r) {
        const P e = EdgePoint(p, W, H);
        const float ex = e.x - cx, ey = e.y - cy, l = hypotf(ex, ey);
        return P{cx + ex / l * r, cy + ey / l * r};
    };
    P cur = at;
    float rc = ra;
    auto go = [&](P to, float rt) { // (moves on toward `to`, rt from the middle; true: a budget is spent)
        const float s = hypotf(to.x - cur.x, to.y - cur.y), dr = fabsf(rt - rc);
        const float f = std::fmin(1.0f, std::fmin(s > v ? v / s : 1.0f, dr > vr ? vr / dr : 1.0f));
        cur = {cur.x + (to.x - cur.x) * f, cur.y + (to.y - cur.y) * f}, rc += (rt - rc) * f, v -= s * f, vr -= dr * f;
        return f < 1;
    };
    for (size_t j = 0; j < n; ++j)
    {
        const float last = j ? w[j - 1] : 0;
        if (j > 0 && go(on(w[j] > last ? pl[j] : pl[j - 1], std::fmin(w[j], last)), std::fmin(w[j], last))) // (the radial join)
            return cur;
        if (go(on(pl[j], w[j]), w[j]))
            return cur;
    }
    go(g, rg); // (what the ramps could not take: the last move, at the target's line)
    return cur;
}
} // namespace

EdgeArrowOut PlaceEdgeArrow(const EdgeArrowRule& r, const EdgeArrowRails& rails, const ArrowKit& kit, float bearing, int half, float dt, float W, float H,
                            const std::vector<KeepOut>& keep, EdgeArrowState& st)
{
    EdgeArrowOut o;
    const float k = H / 1080.0f, a = bearing * 3.14159265f / 180, dx = sinf(a), dy = -cosf(a), E = EdgePlace(W, H, dx, dy), L = rails.L;
    if (st.lp <= 0 || st.lp >= 1) // (the label at rest: the way round it will take, toward the screen's middle)
        st.sw = st.at.y < H / 2 ? 1.0f : -1.0f;
    auto fits = [&](float lp, P p) { return !FootHits(kit.Foot(lp, st.sw), p, W, H, keep); };
    const GapSought sought = SeekGap(r, rails, half, E, st.init ? st.gap : -1, false, W, H);
    o.gap = sought.gap;
    // the goal: in the gap, its place nearest the bearing's; hugging, where the rail meets the bearing's line from the middle,
    // the label toward the middle (the other way if only that rail is made)
    if (o.gap >= 0)
        o.side = rails.gapSide[o.gap] ? 1 : -1, o.target = rails.rail[o.side > 0 ? 1 : 0].cum[sought.at], o.ok = true;
    else
        for (int side : {-half, half})
            if (const EdgeRail& Q = rails.rail[side > 0 ? 1 : 0]; !o.ok && Q.why.empty() && !Q.pts.empty())
                o.side = side, o.target = RailOnRay(Q, E, st.at, W, H), o.ok = true;
    if (!o.ok)
        return o; // (fails closed: nowhere to stand, no arrow)
    st.gap = o.gap;
    const EdgeRail& R = rails.rail[o.side > 0 ? 1 : 0];
    const P goal = RailAt(R, o.target);
    o.seek = fabsf(EdgeFrom(EdgePlace(W, H, goal.x - W / 2, goal.y - H / 2), E, L));
    const float want = o.side > 0 ? 1.0f : 0.0f;
    const P was = st.at;
    const bool first = !st.init;
    if (first) // (the first frame: at the goal, its label on the goal's side, else the other; neither fits: no arrow)
    {
        st.at = goal, st.lp = want;
        if (!fits(st.lp, st.at))
            st.lp = 1 - want;
        if (!fits(st.lp, st.at))
            return o.ok = false, o;
        st.init = true;
    }
    else
    {
        if (!fits(st.lp, st.at)) // (the keep-outs moved onto it: not drawn, placed afresh)
            return st.init = false, o.ok = false, o;
        // the label's slide and the move together, the form fitting every frame. In order, the first that fits: the label moved
        // on and the arrow moved (fitting there and one move on too); the label kept, the arrow moved; the label moved on, the
        // arrow held; the label kept, the move cut to a half, a quarter, an eighth; held (holding fits where it stood)
        const EdgeRail& C = rails.rail[st.lp >= 0.5f ? 1 : 0];
        if (C.pts.empty())
            return st.init = false, o.ok = false, o;
        const float srate = r.labelFlipEase > 0 ? dt / r.labelFlipEase : 1.0f, lp = st.lp + std::fmax(-srate, std::fmin(srate, want - st.lp));
        const float v = r.glideSpeed * k * dt, vr = r.inOutSpeed * k * dt;
        const P to = Glide(R, C, st.at, o.target, v, vr, r.inOutSlope, W, H);
        if (fits(lp, to) && fits(lp, Glide(R, C, to, o.target, v, vr, r.inOutSlope, W, H)))
            st.at = to, st.lp = lp;
        else if (fits(st.lp, to))
            st.at = to, o.waited = true;
        else if (lp != st.lp && fits(lp, st.at))
            st.lp = lp, o.waited = true;
        else
        {
            o.waited = true;
            for (float c = 0.5f; c > 0.1f; c /= 2)
                if (const P t = Glide(R, C, st.at, o.target, v * c, vr * c, r.inOutSlope, W, H); fits(st.lp, t))
                {
                    st.at = t;
                    break;
                }
        }
    }
    o.travel = first ? 0 : hypotf(st.at.x - was.x, st.at.y - was.y);
    o.toGoal = hypotf(goal.x - st.at.x, goal.y - st.at.y);
    o.lp = st.lp, o.sw = st.sw;
    o.edge = FootEdge(kit.Foot(st.lp, st.sw), st.at, W, H);
    return o;
}

bool StandEdgeArrow(const EdgeArrowRule& r, const ArrowKit& kit, float bearing, int half, float dt, float W, float H, float b,
                    const std::vector<KeepOut>& keep, const EdgeStand* was, EdgeStand& out)
{
    const float k = H / 1080, in = EdgeInset(r, b, H), G = r.gapH * H, L = 2 * (W + H), hold = r.hysteresisPx * k;
    const float a = bearing * 3.14159265f / 180, E = EdgePlace(W, H, sinf(a), -cosf(a)), edgeX = EdgePoint(E, W, H).x;
    auto free = [&](const EdgeBox& f, P at, float g) { return !FootHits({f.x0 - g, f.y0 - g, f.x1 + g, f.y1 + g}, at, W, H, keep) && OnHalf(at.x, half, edgeX, W); };
    auto off = [&](P at) { return fabsf(EdgeFrom(EdgePlace(W, H, at.x - W / 2, at.y - H / 2), E, L)); };
    const float side = half > 0 ? 0.0f : 1.0f; // (the label toward the middle)
    const EdgeBox under = kit.Foot(0.5f, 1), beside = kit.Foot(side, 1);
    EdgeStand to;
    bool found = false;
    for (int deep = 0; deep < 10 && !found; ++deep) // (on the edge, then a tenth of the way to the middle farther in each time)
        for (float d = 0, step = (deep ? 24.0f : 8.0f) * k; d <= L / 2 && !found; d += step)
            for (const float way : {1.0f, -1.0f})
            {
                const float p = EdgeMod(E + way * d + L, L);
                if (p > W + H && p < 2 * W + H)
                    continue;
                const bool top = p <= W;
                const EdgeBox& f = top ? under : beside;
                const P e = EdgePoint(p, W, H), at{std::fmin(W - in - f.x1, std::fmax(in - f.x0, e.x)), std::fmin(H - in - f.y1, std::fmax(in - f.y0, e.y))};
                const P q{at.x + (W / 2 - at.x) * 0.1f * deep, at.y + (H / 2 - at.y) * 0.1f * deep};
                if (free(f, q, G))
                {
                    to = {q, top ? 0.5f : side, 1}, found = true;
                    break;
                }
            }
    if (was)
        if (const EdgeBox f = kit.Foot(was->lp, was->sw); free(f, was->at, 0) && (!found || off(was->at) <= off(to.at) + 2 * hold))
        {
            out = *was;
            if (found && was->lp == to.lp)
            {
                const float dx = to.at.x - was->at.x, dy = to.at.y - was->at.y, d = hypotf(dx, dy), most = r.glideSpeed * k * dt, by = d > most ? most / d : 1;
                if (const P q{was->at.x + dx * by, was->at.y + dy * by}; free(f, q, 0))
                    out.at = q;
            }
            return true;
        }
    return found ? (out = to, true) : false;
}

std::vector<std::vector<P>> ChevronLines(const ArrowKit& kit, P at, float bearing)
{
    const float u = kit.u, a = bearing * 3.14159265f / 180, dx = sinf(a), dy = -cosf(a), nx = -dy, ny = dx;
    const float sz = kit.sz, tx = at.x + dx * kit.depth / 2, ty = at.y + dy * kit.depth / 2;
    std::vector<std::vector<P>> o;
    for (int k = 0; k < kit.chevrons; ++k)
    {
        const float oo = k * kit.step * u, bk = oo + sz * 0.8f;
        o.push_back({P{tx - dx * bk + nx * sz, ty - dy * bk + ny * sz}, P{tx - dx * oo, ty - dy * oo}, P{tx - dx * bk - nx * sz, ty - dy * bk - ny * sz}});
    }
    return o;
}
float ChevronGap(const ArrowKit& kit, P at, float bearing, const EdgeBox& b)
{
    const P corner[4] = {{b.x0, b.y0}, {b.x1, b.y0}, {b.x1, b.y1}, {b.x0, b.y1}};
    auto in = [&](P r) { return r.x >= b.x0 && r.x <= b.x1 && r.y >= b.y0 && r.y <= b.y1; };
    auto turn = [](P a, P c, P d) { return (c.x - a.x) * (d.y - a.y) - (c.y - a.y) * (d.x - a.x); };
    auto toBox = [&](P r) { return hypotf(std::fmax(0.0f, std::fmax(b.x0 - r.x, r.x - b.x1)), std::fmax(0.0f, std::fmax(b.y0 - r.y, r.y - b.y1))); };
    const float halfW = kit.lineW / 2 * kit.u;
    float best = 1e30f;
    for (const std::vector<P>& c : ChevronLines(kit, at, bearing))
        for (size_t s = 0; s + 1 < c.size(); ++s)
        {
            const P p = c[s], q = c[s + 1];
            if (in(p) || in(q))
                return -halfW;
            for (int e = 0; e < 4; ++e)
                if (const P e0 = corner[e], e1 = corner[(e + 1) % 4]; turn(p, q, e0) * turn(p, q, e1) <= 0 && turn(e0, e1, p) * turn(e0, e1, q) <= 0)
                    return -halfW;
            best = std::fmin(best, std::fmin(toBox(p), toBox(q)));
            const float ex = q.x - p.x, ey = q.y - p.y, l2 = ex * ex + ey * ey;
            for (const P& r : corner)
            {
                const float t = l2 > 0 ? std::fmax(0.0f, std::fmin(1.0f, ((r.x - p.x) * ex + (r.y - p.y) * ey) / l2)) : 0;
                best = std::fmin(best, hypotf(p.x + ex * t - r.x, p.y + ey * t - r.y));
            }
        }
    return best - halfW;
}
void DrawEdgeArrow(Painter& p, const ArrowKit& kit, P at, float bearing, float lp, float sw, int fam, bool hostile, EdgeBox& box, EdgeBox& label)
{
    const float u = kit.u, pad = 2 * u;
    box = {1e9f, 1e9f, -1e9f, -1e9f};
    auto grow = [&](float x0, float y0, float x1, float y1) { box = {std::fmin(box.x0, x0), std::fmin(box.y0, y0), std::fmax(box.x1, x1), std::fmax(box.y1, y1)}; };
    const std::vector<std::vector<P>> chev = ChevronLines(kit, at, bearing);
    for (size_t k = 0; k < chev.size(); ++k)
    {
        p.Line(chev[k], kit.lineW, fam, std::fmax(0.1f, 1.0f - kit.fade * k));
        for (const P& q : chev[k])
            grow(q.x - pad, q.y - pad, q.x + pad, q.y + pad);
    }
    const P l = kit.LabelAt(lp, sw);
    const float lw = kit.LabelWidth(), px = kit.px, mr = kit.MarkRoom(), x0 = at.x + l.x, y = at.y + l.y;
    if (hostile)
        p.Mark(x0 + mr * 7 / 19, y, 7 * u);
    float x = x0 + mr;
    if (!kit.name.empty())
    {
        kit.named ? p.WordIn(kit.nameRgb, false, x, y, kit.name, px, "lm") : p.Word(x, y, kit.name, px, "lm");
        x += kit.Width(kit.name, px) + (kit.range.empty() ? 0 : kit.Width(L"  ", px));
    }
    if (!kit.range.empty())
        p.Word(x, y, kit.range, px * kit.rangeTier, "lm", kit.rangeTier < 1 ? 0.86f : 1.0f);
    label = {x0, y - 0.6f * px, x0 + mr + lw, y + 0.6f * px};
    grow(label.x0, label.y0, label.x1, label.y1);
}

uint64_t EdgeRailsKey(const EdgeArrowRule& r, const ArrowKit& kit, float W, float H, float b, const std::vector<KeepOut>& keep)
{
    Hash h;
    h.F(W).F(H).F(b).F(r.insetB).F(r.marginU).F(r.gapH).F(r.cornerRadius).F(r.gridPx);
    const EdgeFeet feet(kit);
    for (const EdgeBox& f : feet.at)
    {
        h.F(roundf(f.x0)).F(roundf(f.y0)).F(roundf(f.x1)).F(roundf(f.y1));
    }
    for (const KeepOut& k : keep)
        h.I(k.circle).F(roundf(k.x0)).F(roundf(k.y0)).F(roundf(k.x1)).F(roundf(k.y1)).F(roundf(k.cx)).F(roundf(k.cy)).F(roundf(k.r));
    return h.h;
}
} // namespace h2
