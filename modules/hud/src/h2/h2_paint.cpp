// HUD 2's new painter (h2_paint.h): the atlas (profiles, glyphs, pictures) and the PX4 parts as strips of quads.
// Every number names the part of holo_panel.cpp (the old kit) it follows; a blur there sampled at stations is a profile
// row here. What moves (breath, swell, glint, the fringe's light) is the light map's (h2_light.h, h2_life.h). Not yet
// carried over (design.md, HUD2CORE): the scene adapt (the bench has no backdrop; strokes use the over-space floor), the status tablet's withheld light, the lit cell's
// own dark bed (a lit cell draws its flare and core over the hollow cell's bed only).
#include "h2_paint.h"
#include "h2_buttons.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace h2
{
namespace
{
// (not a number: 0, so no colour, alpha or texel cast of it is undefined - Mix, a profile; a point that is not one fails at
// Vx; every number as before)
float Clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x == x ? x : 0; }
float Phi(float x) { return 0.5f * erfcf(-x * 0.70710678f); }
float BandAt(float lo, float hi, float s, float o) { return s <= 0 ? (o >= lo && o <= hi ? 1.0f : 0.0f) : Phi((hi - o) / s) - Phi((lo - o) / s); }
float TriCdf(float x, float h) // holo_panel.cpp TriCdf: the double box blur's ramp
{
    if (x <= -h)
        return 0;
    if (x >= h)
        return 1;
    const float t = (x + h) / h;
    return t <= 1 ? 0.5f * t * t : 1 - 0.5f * (2 - t) * (2 - t);
}
// the profiles (k: their numbers; o: px across, outward / leftward positive)
float FBand(float o, const float* k) { return k[3] * BandAt(k[0], k[1], k[2], o); }
float FBandSq(float o, const float* k)
{
    const float b = k[3] * BandAt(k[0], k[1], k[2], o);
    return b * b;
}
float FUnder(float o, const float* k) { return k[3] * std::min(1.0f, 1.4f * BandAt(k[0], k[1], k[2], o)); }
float FGlow2(float o, const float* k) { return k[3] * BandAt(k[0], k[1], k[2], o) + k[5] * BandAt(k[0], k[1], k[4], o); }
float FSecond(float o, const float* k)
{
    const float a = (o - k[0]) / k[1], b = (o - k[0]) / k[3];
    return k[2] * expf(-a * a) + k[4] * expf(-0.5f * b * b);
}
float FHalo(float o, const float* k) { return k[1] * (1 - Phi(o / k[0])) + (k[2] > 0 ? k[3] * (1 - Phi(o / k[2])) : 0.0f); }
// a cell's rim (CellRim): a band k[0] px wide inside the edge (its edges blurred k[1]) x k[2], and its glow inward x k[4]:
// personas_r4's (arch2.py paint dd_: 1 at the outline, 0 k[3] px in, linear - exactly 0 there; k[3] 0: none)
float FRim(float o, const float* k)
{
    const float rim = k[2] * BandAt(-k[0], 0, k[1], o);
    if (!(k[3] > 0))
        return rim;
    return rim + k[4] * Clamp01(1 + o / k[3]) * Phi(-o / k[1]);
}
float FSoft(float o, const float* k) { return Phi(-o / k[0]); }
float FPhi(float o, const float* k) { return Phi(o / k[0]); }
float FGauss(float o, const float* k) { return expf(-0.5f * (o / k[0]) * (o / k[0])); }
float FTri(float o, const float* k) { return TriCdf(o, k[0]); }
float FRampAbs(float o, const float* k)
{
    const float a = fabsf(o);
    return a <= k[0] ? k[2] : a >= k[1] ? 0.0f : k[2] * (k[1] - a) / (k[1] - k[0]);
}
// the panel's raster light across a row, from its side (holo_panel.cpp Panel: 0.10 + 0.30 fres^1.5, fres = clip(2 (1 -
// Phi(dx / s) Phi(dy / s))); py = Phi(dy / s) is the row's): x 2.4 so it fits the texel (the vertex alpha / 2.4)
float FRaster(float o, const float* k) { return 2.4f * (0.10f + 0.30f * powf(Clamp01(2 * (1 - k[1] * Phi(o / k[0]))), 1.5f)); }

bool Finite(float x) { return x == x && x - x == 0; }

// an atlas key: FNV-1a 64 over a name, then over numbers (no string made: the live path allocates nothing)
uint64_t KeyOf(const void* p, size_t n, uint64_t key)
{
    for (size_t i = 0; i < n; ++i)
        key = (key ^ static_cast<const unsigned char*>(p)[i]) * 1099511628211ull;
    return key;
}
uint64_t KeyOf(const char* name) { return KeyOf(name, strlen(name), 14695981039346656037ull); }
uint64_t KeyOf(std::initializer_list<float> k, uint64_t key) { return KeyOf(k.begin(), k.size() * sizeof(float), key); }

// how far a neon line's two glows reach (its band lo .. hi px at strength `k`, its light v; 6 u x b1, 30 u x b2): each cut
// where it falls under half a level (1 / 510) - its peak is the band's share of its blur, its tail a Gaussian's (a thin
// line's 30 u glow reaches a few u; a panel's frame, ~64 u). The light counts in eighths, up (nothing cut short): the reach
// is in the glow's atlas key, and a line whose light beats on the clock would take a new row at every level
float GlowReach(float u, float lo, float hi, float v, float b1, float b2, float k)
{
    const float lv = ceilf(std::min(1.0f, v) * 8 - 1e-3f) / 8;
    auto reach = [&](float s, float g) {
        const float peak = g * k * std::min(1.0f, (hi - lo) / (s * 2.5066f)) * lv * 510;
        return peak > 1 ? s * sqrtf(2 * logf(peak)) : 0.0f;
    };
    return std::max(reach(6 * u, b1), reach(30 * u, b2));
}

// the left and right ends of a convex polygon's row at y; false when y misses it
bool Span(const std::vector<P>& q, float y, float& l, float& r)
{
    l = 1e30f, r = -1e30f;
    const size_t n = q.size();
    for (size_t i = 0; i < n; ++i)
    {
        const P a = q[i], b = q[(i + 1) % n];
        if ((y < std::min(a.y, b.y)) || (y > std::max(a.y, b.y)))
            continue;
        if (fabsf(b.y - a.y) < 1e-6f)
        {
            l = std::min(l, std::min(a.x, b.x)), r = std::max(r, std::max(a.x, b.x));
            continue;
        }
        const float x = a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y);
        l = std::min(l, x), r = std::max(r, x);
    }
    return r >= l;
}
// the runs of any ring's row at y, left to right, into `ends` (two a run): one (Span's) for a convex one, two between two
// raised ends (the eaves, the hooks)
int Runs(const std::vector<P>& q, float y, float (&ends)[8])
{
    int n = 0;
    for (size_t i = 0; i < q.size(); ++i)
    {
        const P a = q[i], b = q[(i + 1) % q.size()];
        if ((a.y <= y) != (b.y <= y) && n++ < 8)
            ends[n - 1] = a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y);
    }
    if (n < 4 || n > 8)
        return Span(q, y, ends[0], ends[1]) ? 1 : 0;
    std::sort(ends, ends + n);
    return n / 2;
}
// a corner of a ring (clockwise) that turns inward at a right angle, a drawer's step (h2_drawer.h Stepped; no house's outline has one); the
// first of them (none: past the end)
bool StepIs(const std::vector<P>& q, size_t i)
{
    const size_t n = q.size();
    const P &a = q[(i + n - 1) % n], &b = q[i], &c = q[(i + 1) % n];
    const float ux = b.x - a.x, uy = b.y - a.y, vx = c.x - b.x, vy = c.y - b.y, l = hypotf(ux, uy) * hypotf(vx, vy);
    const bool upright = (fabsf(ux) < 0.01f && fabsf(vy) < 0.01f) || (fabsf(uy) < 0.01f && fabsf(vx) < 0.01f);
    return upright && l > 1 && ux * vy - uy * vx < -0.99f * l;
}
size_t StepAt(const std::vector<P>& q)
{
    size_t i = 0;
    while (i < q.size() && !StepIs(q, i))
        ++i;
    return i;
}
// the convex hull of a ring's points (Andrew's monotone chain; collinear points dropped), or the ring itself when it is
// convex already (the same points, the same order: no vertex moves)
std::vector<P> Hull(const std::vector<P>& in)
{
    const size_t n = in.size();
    if (n < 4)
        return in;
    auto cross = [](const P& o, const P& a, const P& b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
    int sign = 0;
    bool convex = true;
    for (size_t i = 0; i < n && convex; ++i)
    {
        const float c = cross(in[i], in[(i + 1) % n], in[(i + 2) % n]);
        if (fabsf(c) > 1e-3f)
            convex = sign == 0 || (c > 0) == (sign > 0), sign = c > 0 ? 1 : -1;
    }
    if (convex)
        return in;
    std::vector<P> p = in, h(2 * n);
    std::sort(p.begin(), p.end(), [](const P& a, const P& b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
    size_t k = 0;
    for (size_t i = 0; i < n; ++i)
    {
        while (k >= 2 && cross(h[k - 2], h[k - 1], p[i]) <= 0)
            --k;
        h[k++] = p[i];
    }
    for (size_t i = n - 1, t = k + 1; i > 0; --i)
    {
        while (k >= t && cross(h[k - 2], h[k - 1], p[i - 1]) <= 0)
            --k;
        h[k++] = p[i - 1];
    }
    h.resize(k > 1 ? k - 1 : k);
    return h;
}

void Box(const std::vector<P>& q, float& x0, float& y0, float& x1, float& y1)
{
    x0 = y0 = 1e30f, x1 = y1 = -1e30f;
    for (const P& p : q)
        x0 = std::min(x0, p.x), y0 = std::min(y0, p.y), x1 = std::max(x1, p.x), y1 = std::max(y1, p.y);
}
// (a clockwise ring with no corner turning in)
bool Convex(const std::vector<P>& q)
{
    for (size_t i = 0, n = q.size(); i < n; ++i)
    {
        const P &a = q[i], &b = q[(i + 1) % n], &c = q[(i + 2) % n];
        if ((b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x) < -0.01f)
            return false;
    }
    return true;
}
} // namespace

const Look& BaseLook()
{
    static const Look k;
    return k;
}

const HouseForm& BaseForm()
{
    static const HouseForm k = [] {
        HouseForm f;
        const Corner cut{kCornerCut, 14, 14};
        f.left.panel.c[0] = f.left.panel.c[2] = cut; // (PX4's: Painter::CutBox)
        OutlineForm& g = f.generic.panel;
        for (int i = 0; i < 4; ++i)
            g.c[i] = cut, g.smallC[i] = {kCornerCut, 8, 8};
        g.smallH = 40; // (two cuts of 14 would meet on the side of a lower one, a button's strip)
        f.chip.c[0] = f.chip.c[2] = {kCornerCut, 4, 4}; // (Painter::Chip's)
        return f;
    }();
    return k;
}

uint32_t Mix(uint32_t a, uint32_t b, float t)
{
    t = Clamp01(t);
    uint32_t o = 0;
    for (int s = 0; s < 24; s += 8)
    {
        const float ca = static_cast<float>((a >> s) & 0xFF), cb = static_cast<float>((b >> s) & 0xFF);
        o |= static_cast<uint32_t>(ca + (cb - ca) * t + 0.5f) << s;
    }
    return o;
}

// ---- the atlas
void Atlas::Begin()
{
    if (H_)
        return;
    H_ = 1024;
    argb_.assign(static_cast<size_t>(kW) * H_, 0);
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 5; ++x)
            argb_[static_cast<size_t>(y) * kW + x] = 0xFFFFFFFF;
    shelfX_ = 0, shelfY_ = kProfileRows + 1, shelfH_ = 0;
    Remade();
}

void Atlas::Remade()
{
    ++version_, base_ = version_;
    changeAt_ = changeN_ = 0;
}

void Atlas::Wrote(int x0, int y0, int x1, int y1)
{
    ++version_;
    if (changeN_ == kChanges) // (the oldest dropped: a copy of its version or older is written whole)
        base_ = changes_[changeAt_].version, changeAt_ = (changeAt_ + 1) % kChanges, --changeN_;
    changes_[(changeAt_ + changeN_) % kChanges] = {version_, x0, y0, x1, y1};
    ++changeN_;
}

bool Atlas::ChangedSince(uint32_t since, int boxes[2][4]) const
{
    for (int b = 0; b < 2; ++b)
        boxes[b][0] = boxes[b][1] = boxes[b][2] = boxes[b][3] = 0;
    if (since < base_ || since > version_)
        return false;
    for (size_t i = 0; i < changeN_; ++i)
        if (const Change& c = changes_[(changeAt_ + i) % kChanges]; c.version > since)
        {
            int* box = boxes[c.y0 > kProfileRows];
            if (box[2] <= box[0])
                box[0] = c.x0, box[1] = c.y0, box[2] = c.x1, box[3] = c.y1;
            else
                box[0] = std::min(box[0], c.x0), box[1] = std::min(box[1], c.y0), box[2] = std::max(box[2], c.x1), box[3] = std::max(box[3], c.y1);
        }
    return true;
}

// out(x, y) = the most of share(dx, dy) x src(x - off + dx, y - off + dy) over the disc of radius r (share: r + 1/2 less
// the offset's length, clamped to 0..1; src 0 outside its w x h), for out's W x H. Made by spreading each lit source texel
// over the disc: the same products and the same most as gathering the whole disc at every texel (the most is exact in any
// order), without the unlit texels and the square roots - a cold frame at 3840 x 2160 spent most of its time here.
// Only the taps no neighbour outdoes are spread: a target q off a texel p (q != p) is nearer the neighbour p' one step
// towards q along x (when q's x differs) or along y (when q's y differs), so a p' at least as bright gives q at least as much
// (the share falls with the distance, sqrtf and the float product are monotone); by induction on the distance the most at
// q is the same as with every tap, bit for bit. Inside a glyph's ink every neighbour is as bright: a texel there spreads
// only its own tap, an edge texel only the taps facing out (the cost of a placed glyph: its edge, not its area x the disc)
void DiscSpread::Run(const float* src, int w, int h, int off, int r, int W, int H)
{
    // a tap's run: 3 x (the direction it spreads to along y: -1 0 1) + (along x), +4 (the target is x - dx, y - dy)
    auto run = [](int dx, int dy) { return 3 * ((dy < 0) - (dy > 0) + 1) + (dx < 0) - (dx > 0) + 1; };
    if (r != r_)
    {
        disc_.clear(), r_ = r;
        for (int d = 0; d < 9; ++d)
        {
            at_[d] = disc_.size();
            for (int dy = -r; dy <= r; ++dy)
                for (int dx = -r; dx <= r; ++dx)
                {
                    const float wgt = Clamp01(static_cast<float>(r) + 0.5f - sqrtf(static_cast<float>(dx * dx + dy * dy)));
                    if (wgt > 0 && run(dx, dy) == d)
                        disc_.push_back({dx, dy, wgt});
                }
        }
        at_[9] = disc_.size();
    }
    most.assign(static_cast<size_t>(W) * H, 0.0f);
    for (int gy = 0; gy < h; ++gy)
        for (int gx = 0; gx < w; ++gx)
        {
            const float* s = src + static_cast<size_t>(gy) * w + gx;
            const float c = *s;
            if (!(c > 0)) // (an unlit texel adds nothing above 0; a NaN never wins a std::max either)
                continue;
            // (a neighbour at least as bright towards: -x, +x, -y, +y; outside the source: unlit)
            const bool nx = gx > 0 && s[-1] >= c, px = gx + 1 < w && s[1] >= c, ny = gy > 0 && s[-w] >= c, py = gy + 1 < h && s[w] >= c;
            for (int d = 0; d < 9; ++d)
            {
                const int sx = d % 3 - 1, sy = d / 3 - 1; // (the direction its taps spread to)
                if ((sx < 0 && nx) || (sx > 0 && px) || (sy < 0 && ny) || (sy > 0 && py))
                    continue;
                for (size_t i = at_[d]; i < at_[d + 1]; ++i)
                {
                    const Tap& t = disc_[i];
                    const int x = gx + off - t.dx, y = gy + off - t.dy;
                    if (x < 0 || y < 0 || x >= W || y >= H)
                        continue;
                    float& m = most[static_cast<size_t>(y) * W + x];
                    m = std::max(m, t.w * c);
                }
            }
        }
}

bool Atlas::Grow(int rows)
{
    if (rows <= H_)
        return true;
    int h = H_;
    while (h < rows)
        h *= 2;
    if (h > 4096)
        return false;
    argb_.resize(static_cast<size_t>(kW) * h, 0);
    H_ = h;
    Remade();
    return true;
}

bool Atlas::Place(int w, int h, int& x, int& y)
{
    Begin();
    if (w <= 0 || h <= 0 || w > kW)
        return false;
    if (shelfX_ + w > kW)
        shelfY_ += shelfH_ + 1, shelfX_ = 0, shelfH_ = 0;
    if (!Grow(shelfY_ + h + 1))
        return out_ = true, false;
    x = shelfX_, y = shelfY_;
    shelfX_ += w + 1, shelfH_ = std::max(shelfH_, h);
    return true;
}

bool Atlas::PlacePic(int id, int w, int h, int& x, int& y)
{
    Begin();
    const int top = shelfX_ + w > kW ? shelfY_ + shelfH_ + 1 : shelfY_;
    if (top + h < kPicRows && Place(w, h, x, y))
        return true;
    if (std::find(noRoom_.begin(), noRoom_.end(), id) == noRoom_.end())
        noRoom_.push_back(id);
    return false;
}

void Atlas::Clear()
{
    wants_.reset(); // (asked by the painting that follows)
    rows_.clear(), fonts_.clear(), widths.clear(), pics_.clear(), pats_.clear(), sheets_.clear(), argb_.clear(), scales_.clear(), noRoom_.clear();
    tiles_.erase(std::remove_if(tiles_.begin(), tiles_.end(), [](const ItemTile& t) { return !t.asked; }), tiles_.end());
    for (ItemTile& t : tiles_)
        t.asked = false;
    H_ = 0, full_ = out_ = false;
    Remade();
}

void Atlas::ClearProfiles() { rows_.clear(), full_ = false; }

int Atlas::Profile(uint64_t key, float o0, float o1, ProfileFn f, const float* k, float fade0, float fade1)
{
    Begin();
    for (size_t i = 0; i < rows_.size(); ++i)
        if (rows_[i].key == key)
            return static_cast<int>(i);
    const int n = static_cast<int>(rows_.size()), x = (n % 2) * kProfileTexels, y = 8 + 3 * (n / 2);
    if (!f || !Finite(o0) || !Finite(o1) || !(o1 > o0) || !Finite(fade0) || !Finite(fade1))
        return -1;
    if (y + 3 > kProfileRows)
        return full_ = true, -1;
    // (a pixel more at each end, holding the end's value: the game draws multisampled (docs\game\rendering.md), so an edge
    // pixel is sampled up to half a pixel past its strip - there the next profile in the texture showed as a thin line)
    const float from = o0 - 1, to = o1 + 1;
    for (int i = 0; i < kProfileTexels; ++i)
    {
        const float o = std::max(o0, std::min(o1, from + (to - from) * static_cast<float>(i) / (kProfileTexels - 1)));
        float a = f(o, k);
        a = Finite(a) ? Clamp01(a) : 0.0f;
        // the rolloff (Painter::Roll): the light x a smoothstep from 0 at the reach's end to 1 `fade` in from it - the last
        // texel exactly 0, the curve's slope 0 there (no edge seen, however far the screen lifts it)
        for (const float t : {fade0 > 0 ? (o - o0) / fade0 : 1.0f, fade1 > 0 ? (o1 - o) / fade1 : 1.0f})
        {
            const float c = Clamp01(t);
            a *= c * c * (3 - 2 * c);
        }
        const uint32_t t = static_cast<uint32_t>(a * 255.0f + 0.5f) << 24 | 0xFFFFFF;
        for (int r = 0; r < 3; ++r)
            argb_[static_cast<size_t>(y + r) * kW + x + i] = t;
    }
    rows_.push_back({key, x, y, from, to});
    Wrote(x, y, x + kProfileTexels, y + 3);
    return n;
}

float Atlas::ProfileU(int row, float o) const
{
    if (row < 0 || row >= static_cast<int>(rows_.size()))
        return WhiteU();
    const Row& r = rows_[row];
    const float t = Clamp01((o - r.o0) / (r.o1 - r.o0));
    return (static_cast<float>(r.x) + 0.5f + t * (kProfileTexels - 1)) / kW;
}

float Atlas::ProfileV(int row) const
{
    if (row < 0 || row >= static_cast<int>(rows_.size()))
        return WhiteV();
    return (static_cast<float>(rows_[row].y) + 1.5f) / static_cast<float>(H_);
}

Atlas::Glyph Atlas::BoxOf(const render::RasterGlyph& g, int src, int pad)
{
    Glyph o;
    o.advance = g.g.advance, o.src = src;
    if (g.g.w > 0 && g.g.h > 0)
        o.w = g.g.w + 2 * pad, o.h = g.g.h + 2 * pad, o.ox = g.g.ox - pad, o.oy = g.g.oy - pad;
    return o;
}

Atlas::Font* Atlas::FontAt(int px, int stroke, const FontSource& src, const char* type, int voice)
{
    if (!type)
        type = "";
    for (Font& f : fonts_)
        if (f.px == px && f.stroke == stroke && f.voice == voice && !strncmp(f.type, type, sizeof f.type - 1))
            return f.ok ? &f : nullptr;
    Begin();
    Font f;
    f.px = px, f.stroke = stroke, f.voice = voice;
    strncpy_s(f.type, type, _TRUNCATE);
    render::Raster r;
    auto good = [&]() { return r.metrics && r.texW > 0 && r.coverage.size() == static_cast<size_t>(r.texW) * r.texH; };
    const bool sizeOk = px > 0 && px <= 512 && stroke >= 0 && stroke <= 16;
    bool made = false;
    if (sizeOk && (type[0] || voice != kBody))
    {
        made = src.voice && src.voice(src.ctx, type, voice, px, r) && good();
        if (!made) // (the voice's face not made: the base face's Body draws it, said)
            r = render::Raster(), f.fallback = true;
    }
    if (!made && sizeOk)
        made = src.raster && src.raster(src.ctx, px, r) && good();
    if (made)
    {
        f.ascent = r.ascent, f.lineHeight = r.lineHeight;
        f.flat.assign(Font::kMade, Glyph{}), f.has.assign(256, 0);
        bool fit = true;
        for (size_t i = 0; i < r.glyphs.size(); ++i)
        {
            const render::RasterGlyph& g = r.glyphs[i];
            const unsigned c = static_cast<unsigned>(g.c);
            if (c >= 256)
                continue;
            if (g.g.w > 0 && g.g.h > 0 && (g.x < 0 || g.y < 0 || g.x + g.g.w > r.texW || g.y + g.g.h > r.texH))
                fit = false;
            f.flat[c] = BoxOf(g, static_cast<int>(i), stroke + 1), f.has[c] = 1;
        }
        for (wchar_t d = L'0'; d <= L'9'; ++d)
            if (f.has[d])
                f.digitAdvance = std::max(f.digitAdvance, f.flat[d].advance);
        f.ok = fit && f.has['?'];
        f.flat[Font::kBlank].advance = f.flat[f.Letter(L'n')].advance, f.flat[Font::kBlankSquare].advance = f.ascent;
        if (f.ok)
            f.rasterOwn = r.glyphs.size(), f.rowsOwn = f.y = r.texH, f.raster = std::move(r);
        if (letters::Set kept; f.ok && src.letters && src.letters(src.ctx, f.fallback ? "" : type, f.fallback ? static_cast<int>(kBody) : voice, px, {}, kept))
            TakeLetters(f, kept, nullptr, true); // (those met before)
    }
    fonts_.push_back(std::move(f));
    return fonts_.back().ok ? &fonts_.back() : nullptr;
}

float Atlas::TypeScale(const FontSource& src, const char* type)
{
    if (!type || !type[0])
        return 1;
    for (const auto& s : scales_)
        if (s.first == type)
            return s.second;
    // the capital H's inked height in each Body at 64 px (its raster's box, before the atlas's padding)
    auto capH = [&](Font* f) -> float {
        if (!f || !f->has['H'] || f->flat['H'].src < 0)
            return 0;
        return static_cast<float>(f->raster.glyphs[static_cast<size_t>(f->flat['H'].src)].g.h);
    };
    Font* t = FontAt(64, 1, src, type, kBody);
    const float ct = t && !t->fallback ? capH(t) : 0;
    const float cb = capH(FontAt(64, 1, src, "", kBody));
    float share = src.share ? src.share(src.ctx, type) : 1.0f;
    if (!(share > 0) || !(share < 4))
        share = 1;
    const float k = ct > 0 && cb > 0 ? std::max(0.5f, std::min(2.0f, share * cb / ct)) : 1.0f;
    scales_.push_back({type, k});
    return k;
}

std::vector<std::string> Atlas::Fallbacks() const
{
    static constexpr const char* kNames[kVoices] = {"Body", "Quiet", "Loud", "Italic", "Wide"};
    std::vector<std::string> o;
    for (const Font& f : fonts_)
        if (f.fallback)
        {
            const std::string s = std::string(f.type[0] ? f.type : "BASE") + " " + (f.voice >= 0 && f.voice < kVoices ? kNames[f.voice] : "?");
            if (std::find(o.begin(), o.end(), s) == o.end())
                o.push_back(s);
        }
    return o;
}

int Atlas::SmallestEm() const
{
    int least = 0;
    for (const Font& f : fonts_)
        if (f.ok && (!least || f.px < least))
            least = f.px;
    return least;
}

int Atlas::Advance(const Font& f, wchar_t c, unsigned at) const
{
    ++lookups;
    if (c >= L'0' && c <= L'9')
        return f.digitAdvance;
    return f.flat[at].advance;
}

const Atlas::Glyph* Atlas::Use(Font& f, unsigned at)
{
    ++lookups;
    Glyph& o = f.flat[at];
    if (o.placed || o.w <= 0 || o.src < 0)
        return &o;
    const render::Raster& r = f.raster;
    const render::RasterGlyph& g = r.glyphs[static_cast<size_t>(o.src)];
    const int w = g.g.w, h = g.g.h, stroke = f.stroke, pad = stroke + 1;
    int x = 0, y = 0;
    if (!Place(2 * o.w, o.h, x, y))
        return nullptr;
    // the coverage, then the stroke: the coverage dilated by a disc of `stroke` px (its rim antialiased: DiscSpread)
    src_.resize(static_cast<size_t>(w) * h);
    for (int gy = 0; gy < h; ++gy)
        for (int gx = 0; gx < w; ++gx)
            src_[static_cast<size_t>(gy) * w + gx] = r.coverage[static_cast<size_t>(g.y + gy) * r.texW + g.x + gx] / 255.0f;
    dil_.Run(src_.data(), w, h, pad, stroke, o.w, o.h);
    for (int yy = 0; yy < o.h; ++yy)
        for (int xx = 0; xx < o.w; ++xx)
        {
            const int gx = xx - pad, gy = yy - pad;
            const float a = gx < 0 || gy < 0 || gx >= w || gy >= h ? 0.0f : src_[static_cast<size_t>(gy) * w + gx];
            const float m = dil_.most[static_cast<size_t>(yy) * o.w + xx];
            argb_[static_cast<size_t>(y + yy) * kW + x + xx] = static_cast<uint32_t>(a * 255.0f + 0.5f) << 24 | 0xFFFFFF;
            argb_[static_cast<size_t>(y + yy) * kW + x + o.w + xx] = static_cast<uint32_t>(m * 255.0f + 0.5f) << 24 | 0xFFFFFF;
        }
    o.x = x, o.y = y, o.sx = x + o.w, o.placed = true;
    Wrote(x, y, x + 2 * o.w, y + o.h);
    return &o;
}

bool Atlas::PictureUv(int id, const Picture* pic, float uv[4], float strokeUv[4], const PicLook& form)
{
    // (the mask set's bytes, edge .. rows, key the placed picture with its id: the same picture under another set apart)
    uint64_t fk = 14695981039346656037ull;
    const unsigned char* fb = reinterpret_cast<const unsigned char*>(&form);
    for (size_t i = 0; i < offsetof(PicLook, glowU); ++i)
        fk = (fk ^ fb[i]) * 1099511628211ull;
    fk = (fk ^ (pic ? pic->key : 0)) * 1099511628211ull; // (and what it holds: another ship's outline under the ship's id)
    const Pic* hit = nullptr;
    for (const Pic& p : pics_)
        if (p.id == id && p.form == fk)
            hit = &p;
    if (!hit)
    {
        if (!pic || pic->n <= 0 || pic->n > 512 || pic->argb.size() != static_cast<size_t>(pic->n) * pic->n)
            return false;
        if (!(Finite(form.edge) && Finite(form.ramp) && form.ramp > 0 && Finite(form.lit) && Finite(form.dim) && form.rows > 0))
            return false;
        const int n = pic->n;
        int x = 0, y = 0;
        if (!PlacePic(id, 2 * (n + 2), n + 2, x, y))
            return false;
        // the light: the brightest channel x the alpha (an 8-bit picture's alpha is whole: its dark ground is no light)
        std::vector<float> lum(static_cast<size_t>(n) * n);
        for (size_t i = 0; i < lum.size(); ++i)
        {
            const uint32_t p = pic->argb[i];
            lum[i] = static_cast<float>(std::max((p >> 16) & 0xFF, std::max((p >> 8) & 0xFF, p & 0xFF))) * static_cast<float>(p >> 24) / (255.0f * 255.0f);
        }
        // its ground (a rendered picture stands on a lit card): the median light round its border is no light; its 98th
        // percentile above the ground is full light (a few hot texels do not leave the rest dim)
        std::vector<float> rim;
        for (int i = 0; i < n; ++i)
            rim.push_back(lum[static_cast<size_t>(i)]), rim.push_back(lum[static_cast<size_t>(n - 1) * n + i]), rim.push_back(lum[static_cast<size_t>(i) * n]),
                rim.push_back(lum[static_cast<size_t>(i) * n + n - 1]);
        const size_t q3 = rim.size() * 3 / 4; // (its upper quartile: a card shaded across is ground at its brighter side too)
        std::nth_element(rim.begin(), rim.begin() + static_cast<std::ptrdiff_t>(q3), rim.end());
        const float ground = rim[q3];
        std::vector<float> lit;
        for (float l : lum)
            if (l > ground + 1.0f / 255)
                lit.push_back(l - ground);
        float top = 1;
        if (!lit.empty())
        {
            const size_t k = std::min(lit.size() - 1, static_cast<size_t>(0.98 * static_cast<double>(lit.size())));
            std::nth_element(lit.begin(), lit.begin() + static_cast<std::ptrdiff_t>(k), lit.end());
            top = std::max(lit[k], 1.0f / 64);
        }
        // and the card's edge never shows: the mask fades out over its outer eighth
        const float fade = std::max(1.0f, n / 8.0f);
        for (int yy = 0; yy < n; ++yy)
            for (int xx = 0; xx < n; ++xx)
            {
                float& l = lum[static_cast<size_t>(yy) * n + xx];
                const float d = static_cast<float>(std::min(std::min(xx, n - 1 - xx), std::min(yy, n - 1 - yy))) + 0.5f;
                l = Clamp01((l - ground) / top) * Clamp01(d / fade);
            }
        // into HoloHUD by its set (PicLook): its edges the outline, its fill on a ramp in scan rows (an icon's: 6 scan pairs
        // across the picture, about 2.3 px a row at 30 px, no moire). Clamped: a set's numbers never leave the alpha's range
        {
            std::vector<float> t(lum.size());
            const int scan = std::max(2, n / form.rows);
            const auto at = [&](int xx, int yy) {
                xx = std::min(std::max(xx, 0), n - 1), yy = std::min(std::max(yy, 0), n - 1);
                return lum[static_cast<size_t>(yy) * n + xx];
            };
            for (int yy = 0; yy < n; ++yy)
                for (int xx = 0; xx < n; ++xx)
                {
                    const float gx = at(xx + 1, yy - 1) + 2 * at(xx + 1, yy) + at(xx + 1, yy + 1) - at(xx - 1, yy - 1) - 2 * at(xx - 1, yy) - at(xx - 1, yy + 1);
                    const float gy = at(xx - 1, yy + 1) + 2 * at(xx, yy + 1) + at(xx + 1, yy + 1) - at(xx - 1, yy - 1) - 2 * at(xx, yy - 1) - at(xx + 1, yy - 1);
                    const float edge = Clamp01(std::sqrt(gx * gx + gy * gy) * form.edge);
                    const float fill = Clamp01(std::pow(at(xx, yy), form.ramp) * ((yy / scan) % 2 ? form.dim : form.lit));
                    t[static_cast<size_t>(yy) * n + xx] = std::max(edge, fill);
                }
            lum.swap(t);
        }
        const int r = std::max(1, (n + 12) / 24); // (the keyline: about 2 px at the size it is drawn, a 64-texel icon at 30 px)
        dil_.Run(lum.data(), n, n, 0, r, n, n);
        for (int yy = 0; yy < n; ++yy)
            for (int xx = 0; xx < n; ++xx)
            {
                const size_t i = static_cast<size_t>(yy) * n + xx;
                argb_[static_cast<size_t>(y + 1 + yy) * kW + x + 1 + xx] = static_cast<uint32_t>(lum[i] * 255.0f + 0.5f) << 24 | 0xFFFFFF;
                argb_[static_cast<size_t>(y + 1 + yy) * kW + x + n + 3 + xx] = static_cast<uint32_t>(dil_.most[i] * 255.0f + 0.5f) << 24 | 0xFFFFFF;
            }
        pics_.push_back({id, x, y, n, fk});
        Wrote(x, y, x + 2 * (n + 2), y + n + 2);
        hit = &pics_.back();
    }
    PairUv(*hit, uv, strokeUv);
    return true;
}

void Atlas::PairUv(const Pic& p, float uv[4], float* second) const
{
    uv[0] = Uf(static_cast<float>(p.x + 1)), uv[1] = Vf(static_cast<float>(p.y + 1));
    uv[2] = Uf(static_cast<float>(p.x + 1 + p.n)), uv[3] = Vf(static_cast<float>(p.y + 1 + p.n));
    if (second)
    {
        second[0] = Uf(static_cast<float>(p.x + p.n + 3)), second[1] = uv[1];
        second[2] = Uf(static_cast<float>(p.x + 2 * p.n + 3)), second[3] = uv[3];
    }
}

void Atlas::PatUv(const PatTile& t, float uv[4], float knock[4]) const
{
    // (the first and last texels' centres; the margin round them)
    const float x0 = static_cast<float>(t.x + t.mx), y0 = static_cast<float>(t.y + t.my), along = static_cast<float>(t.w + 2 * t.mx);
    uv[0] = Uf(x0 + 0.5f), uv[1] = Vf(y0 + 0.5f), uv[2] = Uf(x0 + t.w - 0.5f), uv[3] = Vf(y0 + t.h - 0.5f);
    knock[0] = Uf(x0 + along + 0.5f), knock[1] = uv[1], knock[2] = Uf(x0 + along + t.w - 0.5f), knock[3] = uv[3];
}

bool Atlas::PatternUv(uint64_t key, float uv[4], float knock[4]) const
{
    for (const PatTile& t : pats_)
        if (t.key == key)
            return PatUv(t, uv, knock), true;
    return false;
}

bool Atlas::PatternPlace(uint64_t key, int w, int h, const std::vector<float>& cov, float clear, float uv[4], float knock[4])
{
    if (PatternUv(key, uv, knock))
        return true;
    std::vector<PatternFace> one(1);
    one[0].cov = cov;
    return PatternPlace(key, w, h, one, 0, clear, w, uv, knock);
}

bool Atlas::PatternPlace(uint64_t key, int w, int h, const std::vector<PatternFace>& faces, int shown, float clear, int cellW, float uv[4], float knock[4])
{
    if (PatternUv(key, uv, knock))
        return true;
    // (a tile along several cells may be wider than one cell's 512: the house's copies, h2_arch.cpp CopiesPattern - as long
    // as it and its knock-out fit the atlas' width)
    if (w < 2 || h < 2 || (w > 512 && 2 * (w + 2 * (static_cast<int>(ceilf(kPatternMargin * cellW)) + 1)) > kW) || h > 512 || !Finite(clear) ||
        faces.empty() || shown < 0 || shown >= static_cast<int>(faces.size()) || cellW < 2 || cellW > w)
        return false;
    for (const PatternFace& f : faces)
        if (f.cov.size() != static_cast<size_t>(w) * h || (!f.rgb.empty() && f.rgb.size() != f.cov.size()) ||
            (!f.knockRgb.empty() && f.knockRgb.size() != f.cov.size()) || (!f.dark.empty() && f.dark.size() != f.cov.size()))
            return false;
    const int mx = static_cast<int>(ceilf(kPatternMargin * cellW)) + 1, my = static_cast<int>(ceilf(kPatternMargin * h)) + 1;
    const int along = w + 2 * mx, across = h + 2 * my;
    int x = 0, y = 0;
    if (!Place(2 * along, across, x, y))
        return false;
    const float k = Clamp01(clear);
    PatTile t{key, x, y, w, h, mx, my};
    t.shown = shown, t.part = w % cellW == 0 ? cellW : w;
    for (size_t fi = 0; fi < faces.size(); ++fi)
    {
        if (faces.size() == 1) // (one face: written straight into the atlas, none kept)
            break;
        const PatternFace& f = faces[fi];
        std::vector<uint32_t> box(static_cast<size_t>(2 * along) * across);
        for (int yy = 0; yy < across; ++yy) // (the margin: no pattern)
            for (int xx = 0; xx < along; ++xx)
            {
                const int tx = xx - mx, ty = yy - my;
                const bool in = !(tx < 0 || ty < 0 || tx >= w || ty >= h);
                const size_t i = in ? static_cast<size_t>(ty) * w + tx : 0;
                const float c = in ? Clamp01(f.cov[i]) : 0.0f;
                const uint32_t rgb = in && !f.rgb.empty() ? f.rgb[i] & 0xFFFFFF : 0xFFFFFF;
                const size_t ki = static_cast<size_t>(std::min(h - 1, std::max(0, ty))) * w + std::min(w - 1, std::max(0, tx)); // (nearest)
                const uint32_t krgb = f.knockRgb.empty() ? 0xFFFFFF : f.knockRgb[ki] & 0xFFFFFF;
                const float kd = in && !f.dark.empty() ? 1 - Clamp01(f.dark[i]) : 1.0f;
                box[static_cast<size_t>(yy) * 2 * along + xx] = static_cast<uint32_t>(c * 255.0f + 0.5f) << 24 | rgb;
                box[static_cast<size_t>(yy) * 2 * along + along + xx] = static_cast<uint32_t>((1 - k * c) * kd * 255.0f + 0.5f) << 24 | krgb;
            }
        t.faces.push_back(std::move(box));
    }
    if (t.faces.empty())
    {
        const PatternFace& f = faces[0];
        for (int yy = 0; yy < across; ++yy) // (the margin: no pattern)
            for (int xx = 0; xx < along; ++xx)
            {
                const int tx = xx - mx, ty = yy - my;
                const bool in = !(tx < 0 || ty < 0 || tx >= w || ty >= h);
                const size_t i = in ? static_cast<size_t>(ty) * w + tx : 0;
                const float c = in ? Clamp01(f.cov[i]) : 0.0f;
                const size_t row = static_cast<size_t>(y + yy) * kW;
                argb_[row + x + xx] = static_cast<uint32_t>(c * 255.0f + 0.5f) << 24 | (in && !f.rgb.empty() ? f.rgb[i] & 0xFFFFFF : 0xFFFFFF);
                const size_t ki = static_cast<size_t>(std::min(h - 1, std::max(0, ty))) * w + std::min(w - 1, std::max(0, tx));
                const float kd = in && !f.dark.empty() ? 1 - Clamp01(f.dark[i]) : 1.0f;
                argb_[row + x + along + xx] = static_cast<uint32_t>((1 - k * c) * kd * 255.0f + 0.5f) << 24 | (f.knockRgb.empty() ? 0xFFFFFF : f.knockRgb[ki] & 0xFFFFFF);
            }
    }
    else
        for (int yy = 0; yy < across; ++yy)
            std::copy_n(t.faces[static_cast<size_t>(shown)].data() + static_cast<size_t>(yy) * 2 * along, 2 * along,
                        argb_.data() + static_cast<size_t>(y + yy) * kW + x);
    pats_.push_back(std::move(t));
    Wrote(x, y, x + 2 * along, y + across);
    PatUv(pats_.back(), uv, knock);
    return true;
}

bool Atlas::SheetAt(uint64_t key, int box[4]) const
{
    for (const SheetBox& s : sheets_)
        if (s.key == key)
            return box[0] = s.x, box[1] = s.y, box[2] = s.x + s.w, box[3] = s.y + s.h, true;
    return false;
}

bool Atlas::SheetPlace(uint64_t key, int w, int h, const std::vector<float>& cov, int box[4])
{
    if (SheetAt(key, box))
        return true;
    std::vector<uint32_t> argb(cov.size());
    for (size_t i = 0; i < cov.size(); ++i)
        argb[i] = static_cast<uint32_t>((Finite(cov[i]) ? Clamp01(cov[i]) : 0.0f) * 255.0f + 0.5f) << 24 | 0xFFFFFF;
    return SheetPlace(key, w, h, argb, box);
}

bool Atlas::SheetPlace(uint64_t key, int w, int h, const std::vector<uint32_t>& argb, int box[4])
{
    if (SheetAt(key, box))
        return true;
    SheetBox s;
    s.key = key, s.w = w, s.h = h;
    if (w < 1 || h < 1 || w > kW || h > 2048 || argb.size() != static_cast<size_t>(w) * h || !Place(w, h, s.x, s.y))
        return false;
    for (int y = 0; y < h; ++y)
        std::copy_n(&argb[static_cast<size_t>(y) * w], w, &argb_[static_cast<size_t>(s.y + y) * kW + s.x]);
    sheets_.push_back(s);
    Wrote(s.x, s.y, s.x + w, s.y + h);
    return SheetAt(key, box);
}

bool Atlas::SheetShow(uint64_t key, uint64_t of, const std::vector<uint32_t>* argb)
{
    for (SheetBox& s : sheets_)
        if (s.key == key)
        {
            if (s.of == of || (argb && argb->size() != static_cast<size_t>(s.w) * s.h))
                return false;
            for (int y = 0; y < s.h; ++y)
                if (uint32_t* to = &argb_[static_cast<size_t>(s.y + y) * kW + s.x]; !argb)
                    std::fill_n(to, s.w, 0u);
                else
                    std::copy_n(argb->data() + static_cast<size_t>(y) * s.w, s.w, to);
            s.of = of;
            Wrote(s.x, s.y, s.x + s.w, s.y + s.h);
            return true;
        }
    return false;
}

bool Atlas::PatternShow(uint64_t key, int face)
{
    for (PatTile& t : pats_)
        if (t.key == key)
        {
            if (face < 0 || face >= static_cast<int>(t.faces.size()) || face == t.shown)
                return false;
            const int along = t.w + 2 * t.mx, across = t.h + 2 * t.my;
            for (int yy = 0; yy < across; ++yy)
                std::copy_n(t.faces[static_cast<size_t>(face)].data() + static_cast<size_t>(yy) * 2 * along, 2 * along,
                            argb_.data() + static_cast<size_t>(t.y + yy) * kW + t.x);
            t.shown = face, t.slid = 0, t.still.clear();
            Wrote(t.x, t.y, t.x + 2 * along, t.y + across);
            return true;
        }
    return false;
}

bool Atlas::PatternSlide(uint64_t key, int px, int turn)
{
    for (PatTile& t : pats_)
        if (t.key == key)
        {
            if (turn < 2 || turn > t.part)
                return false;
            const int by = (px % turn + turn) % turn;
            if (by == t.slid)
                return false;
            const int along = t.w + 2 * t.mx;
            auto row = [&](int yy, int half) { return argb_.data() + static_cast<size_t>(t.y + t.my + yy) * kW + t.x + t.mx + half * along; };
            const size_t w = static_cast<size_t>(t.w);
            if (t.still.empty())
            {
                t.still.resize(2 * w * static_cast<size_t>(t.h));
                for (int yy = 0; yy < t.h; ++yy)
                    for (int half = 0; half < 2; ++half)
                        for (size_t i = 0; i < w; ++i)
                            t.still[(static_cast<size_t>(2 * yy + half)) * w + i] = static_cast<uint8_t>(row(yy, half)[i] >> 24);
            }
            for (int yy = 0; yy < t.h; ++yy)
                for (int half = 0; half < 2; ++half) // (the coverage: the more of the two copies a turn apart; its knock-out: the less)
                {
                    uint32_t* to = row(yy, half);
                    const uint8_t* from = t.still.data() + static_cast<size_t>(2 * yy + half) * w;
                    for (int at = 0; at < t.w; at += t.part)
                        for (int i = 0; i < t.part; ++i)
                        {
                            const int a = i + by, b = a - turn;
                            uint32_t v = half ? 255u : 0u;
                            if (a < t.part)
                                v = from[at + a];
                            if (b >= 0 && (by > 0 || a >= t.part))
                                v = half ? std::min(v, static_cast<uint32_t>(from[at + b])) : std::max(v, static_cast<uint32_t>(from[at + b]));
                            to[at + i] = (to[at + i] & 0xFFFFFFu) | v << 24;
                        }
                }
            t.slid = by;
            Wrote(t.x + t.mx, t.y + t.my, t.x + along + t.mx + t.w, t.y + t.my + t.h);
            return true;
        }
    return false;
}

// ---- the painter
Painter::Painter(Lists& out, Atlas& atlas, const FontSource& fonts, const Look& look, float u, float floor, float b)
    : o_(out), at_(atlas), src_(fonts), k_(look), u_(u), floor_(floor), b_(b)
{
    at_.Begin();
    if (!Finite(u) || !(u > 0) || !Finite(floor))
        Fail("painter: the unit is not a number");
}

void Painter::Fail(const std::string& w)
{
    if (ok)
        why = w;
    ok = false;
}

V Painter::Vx(float x, float y, uint32_t argb, float u, float v)
{
    if (!Finite(x) || !Finite(y) || !Finite(u) || !Finite(v))
    {
        Fail("a point is not a number");
        x = y = u = v = 0;
    }
    return V{x, y, 0.0f, 1.0f, argb, u, v};
}

void Painter::Quad(std::vector<V>& l, const P* p, const uint32_t* argb, const float* uv)
{
    const V a = Vx(p[0].x, p[0].y, argb[0], uv[0], uv[1]), b = Vx(p[1].x, p[1].y, argb[1], uv[2], uv[3]);
    const V c = Vx(p[2].x, p[2].y, argb[2], uv[4], uv[5]), d = Vx(p[3].x, p[3].y, argb[3], uv[6], uv[7]);
    l.push_back(a), l.push_back(b), l.push_back(c), l.push_back(a), l.push_back(c), l.push_back(d);
}

uint32_t Painter::Col(int fam, float x) const
{
    switch (fam)
    {
    case kColBlack:
        return 0;
    case kColWhite:
        return k_.white;
    case kColTint:
        return k_.tint;
    case kColDark:
        return k_.dark;
    case kColGround:
        return k_.groundRgb;
    default:
        break;
    }
    const float w = el_.x1 - el_.x0;
    if (fam == kColGlow)
        return Mix(k_.glow[0], k_.glow[1], w > 0 ? Clamp01((x - el_.x0) / w) : 0.0f);
    if (fam < 0 || fam >= kFams)
        return k_.white;
    if (white_ && fam == kFamFrame) // (a worn part: its colour is the sheet's)
        return 0xFFFFFF;
    if (fam == kFamFrame || fam == kFamCalm)
        AsksSit();
    return Mix(k_.fam[fam][0], k_.fam[fam][1], w > 0 ? Clamp01((x - el_.x0) / w) : 0.0f);
}

void Painter::AsksSit() const
{
    for (const Painter* q = this; q; q = q->up_)
        q->usedSit = true;
}

float Painter::Falloff(float y) const
{
    // holo_panel.cpp Neon: 1 - falloff x vn^0.8 down the element
    return 1 - k_.falloff * powf(Clamp01((y - el_.y0) / std::max(1.0f, el_.y1 - el_.y0)), 0.8f);
}

int Painter::Period() const // (3 px at 1080, 6 at 2160, 2 at 768 and 600: README_r10.md "Raster")
{
    return std::max(2, static_cast<int>(lroundf(b_ > 0 ? 3 * b_ : 2 * u_)));
}

float Painter::Inner(const std::vector<P>& pts) const
{
    float x0, y0, x1, y1;
    Box(pts, x0, y0, x1, y1);
    return 0.45f * std::min(x1 - x0, y1 - y0);
}

int Painter::Prof(const char* name, Atlas::ProfileFn f, std::initializer_list<float> k, float o0, float o1, float fade0, float fade1)
{
    // (its fades in its key only when it has one: a row without, the key it always had)
    uint64_t key = KeyOf({o0, o1}, KeyOf(k, KeyOf(name)));
    if (fade0 > 0 || fade1 > 0)
        key = KeyOf({fade0, fade1}, key);
    const int row = at_.Profile(key, o0, o1, f, k.begin(), fade0, fade1);
    if (row < 0)
        Fail(std::string("atlas: profile ") + name + " does not fit");
    return row;
}

std::vector<P> Painter::CutBox(float x0, float y0, float x1, float y1, float c) const
{
    c *= u_;
    return {{x0 + c, y0}, {x1, y0}, {x1, y1 - c}, {x1 - c, y1}, {x0, y1}, {x0, y0 + c}};
}

namespace
{
constexpr float kPi = 3.14159265f;
// a corner's points clockwise (k: 0 top-left, 1 top-right, 2 bottom-right, 3 bottom-left); every length times u first,
// then signed, so a cut lands where CutBox puts it (x0 + c, x1 - c) to the bit
void CornerPts(const Corner& c, int k, float x0, float y0, float x1, float y1, float u, float lim, int roundN, std::vector<P>& out)
{
    const float cx = k == 0 || k == 3 ? x0 : x1, cy = k < 2 ? y0 : y1, sx = k == 0 || k == 3 ? 1.0f : -1.0f, sy = k < 2 ? 1.0f : -1.0f;
    const bool vFirst = k == 0 || k == 2; // (top-left and bottom-right meet their side edge first, going clockwise)
    auto pair = [&](P h, P v) {
        out.push_back(vFirst ? v : h);
        out.push_back(vFirst ? h : v);
    };
    const float dx = c.dx * u, dy = c.dy * u;
    switch (c.kind)
    {
    case kCornerCut:
        if (dx > 0 && dy > 0)
            pair({cx + sx * dx, cy}, {cx, cy + sy * dy});
        else if (dx > 0)
            out.push_back({cx + sx * dx, cy});
        else if (dy > 0)
            out.push_back({cx, cy + sy * dy});
        else
            out.push_back({cx, cy});
        return;
    case kCornerRound:
    {
        const float r = std::min(dx, lim);
        if (r < 0.3f)
            break;
        const float ox = cx + sx * r, oy = cy + sy * r, a0 = k == 0 ? 180.0f : k == 1 ? 270.0f : k == 2 ? 0.0f : 90.0f; // (holo6.py cbox)
        const int n = std::max(1, roundN);
        for (int i = 0; i <= n; ++i)
        {
            const float a = (a0 + 90.0f * i / n) * kPi / 180.0f;
            out.push_back({ox + r * cosf(a), oy + r * sinf(a)});
        }
        return;
    }
    case kCornerStep:
        if (dx <= 0)
            break;
        if (vFirst)
            out.push_back({cx, cy + sy * dx}), out.push_back({cx + sx * dx, cy + sy * dx}), out.push_back({cx + sx * dx, cy});
        else
            out.push_back({cx + sx * dx, cy}), out.push_back({cx + sx * dx, cy + sy * dx}), out.push_back({cx, cy + sy * dx});
        return;
    case kCornerSpur:
    {
        const P h{cx + sx * dx, cy}, s{cx - sx * c.ox * u, cy - sy * c.oy * u}, v{cx, cy + sy * dy};
        out.push_back(vFirst ? v : h), out.push_back(s), out.push_back(vFirst ? h : v);
        return;
    }
    default:
        break;
    }
    out.push_back({cx, cy});
}
// how far a corner reaches down its side edge (u)
float CornerSide(const Corner& c)
{
    return c.kind == kCornerCut || c.kind == kCornerSpur ? c.dy : c.kind == kCornerSquare ? 0.0f : c.dx;
}
// an edge curve's offset (px) at x
float CurveAt(int kind, float amp, float pw, float x, float x0, float x1, float u)
{
    if (kind == kCurveNone || !(x1 > x0))
        return 0;
    const float s = std::max(0.0f, std::min(1.0f, (x - x0) / (x1 - x0)));
    switch (kind)
    {
    case kCurveArch:
        return -amp * u * (1 - (2 * s - 1) * (2 * s - 1));
    case kCurveRise:
        return -amp * u * powf(s, pw);
    case kCurveBelly:
        return amp * u * sinf(kPi * powf(1 - s, pw));
    case kCurveEaves:
        return -amp * u * powf(fabsf(2 * s - 1), pw);
    case kCurveCrown:
    {
        const float at = powf(0.5f, 1 / pw), t = s < at ? 1 - s / at : (s - at) / (1 - at);
        return -amp * u * (1 - t * t);
    }
    default:
        return 0;
    }
}
} // namespace

std::vector<P> OutlineOf(const OutlineForm& f, float x0, float y0, float x1, float y1, float u)
{
    const Corner* c = f.smallH > 0 && y1 - y0 < f.smallH * u ? f.smallC : f.c;
    const float lim = std::min(x1 - x0, y1 - y0) / 2;
    std::vector<P> tl, out;
    CornerPts(c[0], 0, x0, y0, x1, y1, u, lim, f.roundN, tl);
    for (P& p : tl)
        p.y += CurveAt(f.topCurve, f.topAmp, f.topPow, p.x, x0, x1, u);
    out.push_back(tl.back());
    std::vector<P> tr;
    CornerPts(c[1], 1, x0, y0, x1, y1, u, lim, f.roundN, tr);
    if (f.topCurve != kCurveNone)
    {
        const float xa = tl.back().x, xb = tr.front().x;
        for (int i = 1; i <= f.topN; ++i)
        {
            const float x = xa + (xb - xa) * i / (f.topN + 1);
            out.push_back({x, y0 + CurveAt(f.topCurve, f.topAmp, f.topPow, x, x0, x1, u)});
        }
    }
    else if (f.tabHalf > 0)
    {
        const float w = (x1 - x0) * f.tabHalf, t = f.tabRise * u, lo = tl.back().x + w + t, hi = tr.front().x - w - t;
        const float xm = lo < hi ? std::min(hi, std::max(lo, x0 + (x1 - x0) * f.tabAt)) : (x0 + x1) / 2;
        out.insert(out.end(), {{xm - w - t, y0}, {xm - w, y0 - t}, {xm + w, y0 - t}, {xm + w + t, y0}});
    }
    for (P p : tr)
        out.push_back({p.x, p.y + CurveAt(f.topCurve, f.topAmp, f.topPow, p.x, x0, x1, u)});
    const float ym = (y0 + y1) / 2;
    if (f.sideOut > 0)
    {
        const float d = std::max(CornerSide(c[1]), CornerSide(c[2])) * u, q = std::min(f.sideHalf * u, (y1 - y0) / 2 - d), p = f.sideOut * u;
        out.insert(out.end(), {{x1, ym - q}, {x1 + p, ym}, {x1, ym + q}});
    }
    std::vector<P> br, bl;
    CornerPts(c[2], 2, x0, y0, x1, y1, u, lim, f.roundN, br);
    CornerPts(c[3], 3, x0, y0, x1, y1, u, lim, f.roundN, bl);
    for (P p : br)
        out.push_back({p.x, p.y + CurveAt(f.botCurve, f.botAmp, f.botPow, p.x, x0, x1, u)});
    if (f.botCurve != kCurveNone)
    {
        const float xa = br.back().x, xb = bl.front().x;
        for (int i = 1; i <= f.botN; ++i)
        {
            const float x = xa + (xb - xa) * i / (f.botN + 1);
            out.push_back({x, y1 + CurveAt(f.botCurve, f.botAmp, f.botPow, x, x0, x1, u)});
        }
    }
    for (P p : bl)
        out.push_back({p.x, p.y + CurveAt(f.botCurve, f.botAmp, f.botPow, p.x, x0, x1, u)});
    if (f.sideOut > 0)
    {
        const float d = std::max(CornerSide(c[0]), CornerSide(c[3])) * u, q = std::min(f.sideHalf * u, (y1 - y0) / 2 - d), p = f.sideOut * u;
        out.insert(out.end(), {{x0, ym + q}, {x0 - p, ym}, {x0, ym - q}});
    }
    out.insert(out.end(), tl.begin(), tl.end() - 1); // (the top-left corner's side points last: CutBox's order)
    return out;
}

int OrnCopies(const Orn& o, float x0, float x1, float u)
{
    int n = o.rep;
    if (o.repEvery > 0 && u > 0)
    {
        const float c = (x1 - x0 - o.repSub * u) / (o.repEvery * u);
        n = std::max(o.repMin, static_cast<int>(o.repRound ? roundf(c) : floorf(c))) + o.repPlus;
    }
    return std::max(0, std::min(64, n));
}

std::vector<P> OrnPoints(const Orn& o, const OutlineForm& f, int i, float x0, float y0, float x1, float y1, float u, float& v)
{
    const float W = x1 - x0, H = y1 - y0, fi = static_cast<float>(i);
    float df = o.repDf;
    if (o.spread)
    {
        const int n = OrnCopies(o, x0, x1, u);
        df = n > 1 ? 1.0f / (n - 1) : 0;
    }
    v = o.v + fi * o.repDv;
    std::vector<P> pts;
    for (int k = 0; k < std::min(o.n, Orn::kPts); ++k)
    {
        const OrnPt& q = o.p[k];
        float x = q.ax == 0 ? x0 : q.ax == 1 ? (x0 + x1) / 2 : x1, y = q.ay == 0 ? y0 : q.ay == 1 ? (y0 + y1) / 2 : y1;
        x = x + q.fx * W + q.ux * u; // (with fx 0: x + 0 + ux u, the hand-written x + a u to the bit)
        y = y + q.fy * H + q.uy * u;
        x = x + fi * o.repDx * u + fi * df * W;
        y = y + fi * o.repDy * u + fi * o.repDfy * H;
        x = x + q.px * u;
        y = y + q.py * u;
        if (q.curve == 1)
            y += CurveAt(f.topCurve, f.topAmp, f.topPow, x, x0, x1, u);
        else if (q.curve == 2)
            y += CurveAt(f.botCurve, f.botAmp, f.botPow, x, x0, x1, u);
        pts.push_back({x, y});
    }
    if ((o.kind == kOrnCircle || o.kind == kOrnDisc) && !pts.empty())
    {
        const P c = pts[0];
        const float r = o.r * u;
        const int n = std::max(3, o.seg);
        pts.clear();
        for (int j = 0; j < n; ++j)
            pts.push_back({c.x + r * cosf(2 * kPi * j / n), c.y + r * sinf(2 * kPi * j / n)});
    }
    else if (o.kind == kOrnLens && pts.size() >= 2)
    {
        const P a = pts[0], b = pts[1];
        const float ex = b.x - a.x, ey = b.y - a.y, l = sqrtf(ex * ex + ey * ey);
        const int n = std::max(2, o.seg);
        pts.clear();
        if (l > 0)
            for (int j = 0; j <= n; ++j) // (the bulge to the left of a -> b, then back along the straight side)
            {
                const float s = static_cast<float>(j) / n, b2 = o.r * u * powf(std::max(0.0f, sinf(kPi * s)), o.pow); // (sin(pi) a hair under 0)
                pts.push_back({a.x + ex * s + ey / l * b2, a.y + ey * s - ex / l * b2});
            }
    }
    else if (o.kind == kOrnRail)
    {
        OutlineForm g = f; // (its round corners in at most `seg` segments, its curves `seg` points: a cheaper second line)
        g.roundN = std::min(g.roundN, std::max(1, o.seg)), g.topN = std::min(g.topN, o.seg), g.botN = std::min(g.botN, o.seg);
        pts = OutlineOf(g, x0 - o.r * u, y0 - o.r * u, x1 + o.r * u, y1 + o.r * u, u);
    }
    return pts;
}

std::vector<OrnShape> OrnShapes(const Orn& o, const OutlineForm& f, int sit, float x0, float y0, float x1, float y1, float u)
{
    std::vector<OrnShape> all;
    if ((o.minH > 0 && y1 - y0 < o.minH * u) || (o.minW > 0 && x1 - x0 < o.minW * u) || (o.sits && !(o.sits >> sit & 1)))
        return all;
    for (int i = 0, n = OrnCopies(o, x0, x1, u); i < n; ++i)
    {
        OrnShape s;
        s.pts = OrnPoints(o, f, i, x0, y0, x1, y1, u, s.v);
        if (o.both)
            all.push_back({MirrorX(s.pts, x0, x1), s.v});
        all.push_back(std::move(s));
    }
    return all;
}

bool Symmetric(const PanelForm& f, std::string& why)
{
    struct At
    {
        P p;
        const Orn* o; // (null: the outline's)
        float v;
    };
    for (const P& size : {P{600, 400}, P{180, 30}})
    {
        std::vector<At> at;
        for (const P& p : OutlineOf(f.panel, 0, 0, size.x, size.y, 1))
            at.push_back({p, nullptr, 0});
        for (int j = 0; j < std::min(f.orns, PanelForm::kOrns); ++j)
            for (int sit = 0; sit < (f.orn[j].sits ? kSitBits : 1); ++sit)
                for (const OrnShape& s : OrnShapes(f.orn[j], f.panel, sit, 0, 0, size.x, size.y, 1))
                    for (const P& p : s.pts)
                        at.push_back({p, &f.orn[j], s.v});
        // (every point has its reflection, within a hundredth of a unit, among those drawn the same way)
        for (const At& a : at)
            if (std::none_of(at.begin(), at.end(), [&](const At& b) {
                    const bool alike = a.o && b.o ? a.o->kind == b.o->kind && a.o->fam == b.o->fam && a.o->w == b.o->w && a.o->sits == b.o->sits : a.o == b.o;
                    return alike && fabsf(size.x - a.p.x - b.p.x) < 0.01f && fabsf(a.p.y - b.p.y) < 0.01f && fabsf(a.v - b.v) < 0.001f;
                }))
                return why = a.o ? "ornaments[" + std::to_string(a.o - f.orn) + "]" : size.y < 40 ? "its small outline" : "its outline", false;
    }
    return true;
}

void Painter::Strip(const std::vector<P>& in, bool closed, int row, float o0, float o1, int fam, float mixWhite, float alpha, int fall,
                    std::vector<V>& into, float ends, std::vector<uint16_t>* of)
{
    if (row < 0 || !(o1 > o0))
        return;
    if (mixWhite > 0 && Wears(fam, into)) // (the two lights the mix is: the white, the sheet's)
    {
        Strip(in, closed, row, o0, o1, kColWhite, 0, alpha * mixWhite, fall, into, ends, of);
        Strip(in, closed, row, o0, o1, fam, 0, alpha * (1 - mixWhite), fall, into, ends, of);
        return;
    }
    const Worn worn(*this, fam, into);
    std::vector<P> pts;
    std::vector<uint16_t> from; // (`of`: which of `in` each is)
    for (const P& p : in)
        if (pts.empty() || fabsf(p.x - pts.back().x) + fabsf(p.y - pts.back().y) > 1e-3f)
        {
            pts.push_back(p);
            if (of)
                from.push_back(static_cast<uint16_t>(&p - in.data()));
        }
    if (closed && pts.size() > 1 && fabsf(pts[0].x - pts.back().x) + fabsf(pts[0].y - pts.back().y) <= 1e-3f)
        pts.pop_back();
    const size_t n = pts.size();
    if (n < 2 || (closed && n < 3))
        return;
    const size_t edges = closed ? n : n - 1;
    float cx = 0, cy = 0;
    for (const P& p : pts)
        cx += p.x / n, cy += p.y / n;
    std::vector<P> nr(edges);
    for (size_t i = 0; i < edges; ++i)
    {
        const P a = pts[i], b = pts[(i + 1) % n];
        const float dx = b.x - a.x, dy = b.y - a.y, len = sqrtf(dx * dx + dy * dy);
        P m{-dy / len, dx / len}; // (the left of the way: a polyline's positive side)
        if (closed && m.x * ((a.x + b.x) / 2 - cx) + m.y * ((a.y + b.y) / 2 - cy) < 0)
            m.x = -m.x, m.y = -m.y; // (a ring's: outward)
        nr[i] = m;
    }
    std::vector<P> mt(n); // the mitre at each corner: o x mt lies o from both edges' lines
    for (size_t i = 0; i < n; ++i)
    {
        P a, b;
        if (closed)
            a = nr[(i + edges - 1) % edges], b = nr[i];
        else
            a = nr[i == 0 ? 0 : i - 1], b = nr[i == n - 1 ? n - 2 : i];
        const float d = std::max(0.2f, 1 + a.x * b.x + a.y * b.y);
        mt[i] = {(a.x + b.x) / d, (a.y + b.y) / d};
    }
    // (the rolloff: a polyline that closes on its first point - a ring wound open, a cell of several parts - mitred at that
    // corner as at every other, no seam where it starts)
    const bool loop = !closed && n > 3 && fabsf(pts[0].x - pts[n - 1].x) + fabsf(pts[0].y - pts[n - 1].y) <= 1e-3f;
    if (loop)
    {
        const P a = nr[edges - 1], b = nr[0];
        const float d = std::max(0.2f, 1 + a.x * b.x + a.y * b.y);
        mt[0] = mt[n - 1] = {(a.x + b.x) / d, (a.y + b.y) / d};
    }
    const float vv = at_.ProfileV(row);
    // (the rolloff: an open line's glow rounds each end - a half disc of radius `ends` whose light is the profile at the
    // distance from the end, as across the line at that offset: a line's profile, even about its middle, already faded
    // to 0 at its reach - so its light runs past the end to 0, no square end. kCapN fan triangles a cap: 5, under 8 px 3 -
    // a cell's base line, its cap a few pixels round, the fan's facets unseen there)
    if (!closed && !loop && ends > 0)
    {
        const int kCapN = ends < 8 ? 3 : 5; // (odd: no facet's edge at 45 degrees, which runs through the pixels' very middles)
        const float um = at_.ProfileU(row, 0), ur = at_.ProfileU(row, std::min(ends, o1));
        for (int e = 0; e < 2; ++e)
        {
            const size_t i = e ? n - 1 : 0, j = e ? n - 2 : 1;
            const float tx = pts[i].x - pts[j].x, ty = pts[i].y - pts[j].y, tl = sqrtf(tx * tx + ty * ty);
            if (!(tl > 1e-4f))
                continue;
            const P t{tx / tl, ty / tl}, m{-t.y, t.x};
            float a = alpha;
            if (fall)
                a *= fall == 2 ? Falloff(pts[i].y) * Falloff(pts[i].y) : Falloff(pts[i].y);
            const V c = Vx(pts[i].x, pts[i].y, Argb(Mix(Col(fam, pts[i].x), k_.white, mixWhite), a), um, vv);
            for (int s = 0; s < kCapN; ++s)
            {
                P r[2];
                for (int z = 0; z < 2; ++z)
                {
                    const float th = 3.14159265f * (static_cast<float>(s + z) / kCapN - 0.5f), cs = cosf(th), sn = sinf(th);
                    r[z] = {pts[i].x + ends * (cs * t.x + sn * m.x), pts[i].y + ends * (cs * t.y + sn * m.y)};
                }
                into.push_back(c);
                for (const P& q : r)
                    into.push_back(Vx(q.x, q.y, Argb(Mix(Col(fam, q.x), k_.white, mixWhite), a), ur, vv));
                if (of)
                    of->insert(of->end(), 3, from[i]);
            }
        }
    }
    for (size_t e = 0; e < edges; ++e)
    {
        const size_t i = e, j = (e + 1) % n;
        // (the edge's two mitres meet at one offset, `meet`: its length there is 0, its own at offset 0, linear between. The edge's
        // light ends where they meet - an edge shorter than its band is deep, a round corner's - and a band wholly past it has
        // none of this edge: drawn on, its two triangles would cover each other and lay the light twice, a hard-edged ray)
        const float ex = pts[j].x - pts[i].x, ey = pts[j].y - pts[i].y;
        const float turn = (mt[j].x - mt[i].x) * ex + (mt[j].y - mt[i].y) * ey, meet = turn != 0 ? -(ex * ex + ey * ey) / turn : 0.0f;
        const bool in0 = turn > 0 && meet > o0, in1 = turn < 0 && meet < o1;
        const float e0 = in0 ? meet : o0, e1 = in1 ? meet : o1;
        if (!(e1 > e0))
            continue;
        const float ua = at_.ProfileU(row, e0), ub = at_.ProfileU(row, e1);
        const P A{pts[i].x + e0 * mt[i].x, pts[i].y + e0 * mt[i].y}, B{pts[j].x + e0 * mt[j].x, pts[j].y + e0 * mt[j].y};
        const P C{pts[j].x + e1 * mt[j].x, pts[j].y + e1 * mt[j].y}, D{pts[i].x + e1 * mt[i].x, pts[i].y + e1 * mt[i].y};
        const int pieces = fall ? std::max(1, std::min(12, static_cast<int>(ceilf(fabsf(pts[j].y - pts[i].y) / (16 * u_))))) : 1;
        for (int k = 0; k < pieces; ++k)
        {
            const float s0 = static_cast<float>(k) / pieces, s1 = static_cast<float>(k + 1) / pieces;
            const P q[4] = {{A.x + (B.x - A.x) * s0, A.y + (B.y - A.y) * s0},
                            {A.x + (B.x - A.x) * s1, A.y + (B.y - A.y) * s1},
                            {D.x + (C.x - D.x) * s1, D.y + (C.y - D.y) * s1},
                            {D.x + (C.x - D.x) * s0, D.y + (C.y - D.y) * s0}};
            uint32_t c[4];
            for (int v = 0; v < 4; ++v)
            {
                float a = alpha;
                if (fall)
                    a *= fall == 2 ? Falloff(q[v].y) * Falloff(q[v].y) : Falloff(q[v].y);
                c[v] = Argb(Mix(Col(fam, q[v].x), k_.white, mixWhite), a);
            }
            const float uv[8] = {ua, vv, ua, vv, ub, vv, ub, vv};
            Quad(into, q, c, uv);
            if (in0) // (ended in a point: one triangle, the other has no area)
                into.erase(into.end() - 6, into.end() - 3);
            else if (in1)
                into.resize(into.size() - 3);
            if (of) // (Quad's two triangles: A B C, A C D; a piece's cut counts as its nearer end)
            {
                const uint16_t a = from[s0 < 0.5f ? i : j], b = from[s1 < 0.5f ? i : j];
                if (!in0)
                    of->insert(of->end(), {a, b, b});
                if (in0 || !in1)
                    of->insert(of->end(), {a, b, a});
            }
        }
    }
}

void Painter::Fill(const std::vector<P>& pts, int fam, float mixWhite, float a, std::vector<V>& into)
{
    if (pts.size() < 3)
        return;
    if (mixWhite > 0 && Wears(fam, into)) // (as Strip's)
    {
        Fill(pts, kColWhite, 0, a * mixWhite, into), Fill(pts, fam, 0, a * (1 - mixWhite), into);
        return;
    }
    const Worn worn(*this, fam, into);
    const float wu = at_.WhiteU(), wv = at_.WhiteV();
    auto vx = [&](const P& p) { return Vx(p.x, p.y, Argb(Mix(Col(fam, p.x), k_.white, mixWhite), a), wu, wv); };
    const V o = vx(pts[0]);
    for (size_t i = 1; i + 1 < pts.size(); ++i)
        into.push_back(o), into.push_back(vx(pts[i])), into.push_back(vx(pts[i + 1]));
}

void Painter::Band(const std::vector<Rung>& rungs, const char* name, Atlas::ProfileFn f, std::initializer_list<float> k, std::vector<V>& into)
{
    const int row = f ? Prof(name, f, k, -1, 1) : -1;
    if (f && row < 0)
        return;
    const float v = f ? at_.ProfileV(row) : at_.WhiteV();
    auto end = [&](const P& p, uint32_t c, float across, float place) {
        V o = Vx(p.x, p.y, c, f ? at_.ProfileU(row, across) : at_.WhiteU(), v);
        o.z = Clamp01(place);
        return o;
    };
    for (size_t i = 0; i + 1 < rungs.size(); ++i)
    {
        const Rung &r = rungs[i], &s = rungs[i + 1];
        if (!((r.ca | r.cb | s.ca | s.cb) >> 24)) // (no light anywhere on it)
            continue;
        const V A = end(r.a, r.ca, r.oa, r.ua), C = end(s.b, s.cb, s.ob, s.ub), D = end(s.a, s.ca, s.oa, s.ua);
        if (r.b.x != s.b.x || r.b.y != s.b.y) // (a join turns round one place: a triangle a step)
            into.insert(into.end(), {A, end(r.b, r.cb, r.ob, r.ub), C});
        into.insert(into.end(), {A, C, D});
    }
}

void Painter::SoftLine(const std::vector<P>& pts, float c, float w, int fam, float mixWhite, float a, std::vector<V>& into, std::vector<uint16_t>* of)
{
    const size_t n = pts.size();
    if (n < 2 || !(w > 0) || !Finite(c))
        return;
    // the path moved c to its left by each point's mitre (Strip's), then a strip of the band's profile: its edges blurred by
    // s (the neon band's 0.26 u, at least a third of a pixel so a small screen's edge stays smooth), reaching 4 s + 0.5 px
    // past them (Neon's band); keyed by the width alone, so every offset of one width shares a row
    std::vector<P> mid(n);
    for (size_t i = 0; i < n; ++i)
    {
        const P pa = pts[i > 0 ? i - 1 : 0], pb = pts[i > 0 ? i : 1], qa = pts[i + 1 < n ? i : n - 2], qb = pts[i + 1 < n ? i + 1 : n - 1];
        const float la = hypotf(pb.x - pa.x, pb.y - pa.y), lb = hypotf(qb.x - qa.x, qb.y - qa.y);
        const P na = la > 0 ? P{-(pb.y - pa.y) / la, (pb.x - pa.x) / la} : P{0, 0}, nb = lb > 0 ? P{-(qb.y - qa.y) / lb, (qb.x - qa.x) / lb} : P{0, 0};
        const float d = std::max(0.2f, 1 + na.x * nb.x + na.y * nb.y);
        mid[i] = {pts[i].x + c * (na.x + nb.x) / d, pts[i].y + c * (na.y + nb.y) / d};
    }
    const float h = w / 2, s = std::max(0.34f, 0.26f * u_), r = h + 4 * s + 0.5f;
    Strip(mid, false, Prof("softline", FBand, {-h, h, s, 1}, -r, r), -r, r, fam, mixWhite, a, 0, into, 0, of);
}

void Painter::Rows(const std::vector<P>& pts, int fam, float mixWhite, float lit, float gapK, std::vector<V>& into)
{
    // the raster: the lit rows (pp - 1 of every pp rows) at `lit`, the dark row between at lit x gapK (each pixel once). The
    // rows run along the shape's source (GlowDir, his word 9 Dec: "everything follows its own curve"): laid in the cell's
    // frame (s along it, d across, both from the screen's origin, so a straight row's rows stay on the screen's pixel rows)
    P mid, t, up;
    FrameOfCell(pts, mid, t, up);
    std::vector<P> loc;
    loc.reserve(pts.size());
    for (const P& p : pts)
        loc.push_back({p.x * t.x + p.y * t.y, -(p.x * up.x + p.y * up.y)});
    auto world = [&](float s, float d) { return P{t.x * s - up.x * d, t.y * s - up.y * d}; };
    float x0, y0, x1, y1;
    Box(loc, x0, y0, x1, y1);
    const int pp = Period();
    const float wu = at_.WhiteU(), wv = at_.WhiteV();
    for (int r = static_cast<int>(floorf(y0 / pp)); static_cast<float>(r * pp) < y1; ++r)
        for (int dark = 0; dark < 2; ++dark)
        {
            const float a = static_cast<float>(r * pp + (dark ? pp - 1 : 0)), b = static_cast<float>(r * pp + (dark ? pp : pp - 1));
            const float ya = std::max(a, y0), yb = std::min(b, y1);
            float la, ra, lb, rb;
            if (yb <= ya || !Span(loc, ya + 0.01f, la, ra) || !Span(loc, yb - 0.01f, lb, rb))
                continue;
            const P q[4] = {world(la, ya), world(ra, ya), world(rb, yb), world(lb, yb)};
            uint32_t c[4];
            for (int v = 0; v < 4; ++v)
                c[v] = Argb(Mix(Col(fam, q[v].x), k_.white, mixWhite), lit * (dark ? gapK : 1));
            const float uv[8] = {wu, wv, wu, wv, wu, wv, wu, wv};
            Quad(into, q, c, uv);
        }
}

void Painter::Halo(const std::vector<P>& pts, float s1, float g1, float s2, float g2, int fam, float a, std::vector<V>& into)
{
    // holo_panel.cpp ShapeHalo: the shape's blur outside it (cut where it is under a level of 255; the rolloff: to 0 there)
    float reach = std::max(2 * s1, g2 > 0 ? 1.25f * s2 : 0.0f);
    const float k = GlowNear();
    g1 *= k, g2 *= k;
    if (!(k > 0))
        return;
    const int row = Prof("halo", FHalo, {s1, g1, s2, g2}, 0, reach, 0, Roll(reach));
    Strip(pts, true, row, 0, reach, fam, 0, a, 0, into);
}

void Painter::SoftBox(float x0, float y0, float x1, float y1, float s, int fam, float a, std::vector<V>& into)
{
    a *= GlowNear(); // (every one a picture's glow; above 1 by the root: it lies under its shape)
    if (!(x1 > x0) || !(y1 > y0) || !(a > 0))
        return;
    const float in = std::min(3 * s, 0.45f * std::min(x1 - x0, y1 - y0));
    // A LOW ONE: its two ends and its middle from a sheet (Atlas::SheetPlace) of its left end, three pieces
    // where the ring and its middle are five - the same light, `s`, `in` and the fade to 0 at 3 s as below; the sheet a texel a px, its
    // last column the middle's. One sheet a height and softness, both on a grid of 1/16 px
    const float h = y1 - y0, sg = roundf(s * 16) / 16, hg = roundf(h * 16) / 16, out = 3 * sg;
    if (const float inY = std::min(3 * sg, 0.45f * hg); x1 - x0 >= 2 * inY && sg > 0 && 2 * out + hg <= 160)
    {
        const int cols = static_cast<int>(ceilf(out + inY)) + 1, rows = static_cast<int>(ceilf(2 * out + hg)) + 1;
        const float stepX = (out + inY) / (cols - 1), stepY = (2 * out + hg) / (rows - 1);
        const uint64_t key = KeyOf({sg, hg}, KeyOf("soft box"));
        int box[4];
        bool have = at_.SheetAt(key, box);
        if (!have)
        {
            const float fade = Roll(out), k[1] = {sg};
            std::vector<float> cov;
            cov.reserve(static_cast<size_t>(cols + 2) * (rows + 2));
            for (int j = -1; j <= rows; ++j)
                for (int i = -1; i <= cols; ++i) // (a texel more all round, as the one beside it: what a sample past a piece's edge reads)
                {
                    const int x = std::max(0, std::min(cols - 1, i)), y = std::max(0, std::min(rows - 1, j));
                    // (how far outside the box it lies, over its nearer side as the ring's mitres part them: under 0 inside)
                    const float px = out - x * stepX, py = std::max(out - y * stepY, y * stepY - out - hg), o = std::min(out, std::max(-inY, std::max(px, py)));
                    const float t = fade > 0 ? Clamp01((out - o) / fade) : 1.0f;
                    cov.push_back(FSoft(o, k) * t * t * (3 - 2 * t));
                }
            have = at_.SheetPlace(key, cols + 2, rows + 2, cov, box);
        }
        if (have) // (no room: the ring and its middle, below)
        {
            const float ua = at_.Uf(box[0] + 1.5f), ub = at_.Uf(box[2] - 1.5f), va = at_.Vf(box[1] + 1.5f), vb = at_.Vf(box[3] - 1.5f);
            const float ya = (y0 + y1) / 2 - hg / 2 - out, yb = (y0 + y1) / 2 + hg / 2 + out;
            auto piece = [&](float l, float r, float ul, float ur) {
                const P q[4] = {{l, ya}, {r, ya}, {r, yb}, {l, yb}};
                uint32_t c[4];
                for (int v = 0; v < 4; ++v)
                    c[v] = Argb(Col(fam, q[v].x), a);
                const float uv[8] = {ul, va, ur, va, ur, vb, ul, vb};
                Quad(into, q, c, uv);
            };
            const float l = x0 + inY, r = x1 - inY;
            piece(x0 - out, l, ua, ub);
            if (r > l)
                piece(l, r, ub, ub);
            piece(r, x1 + out, ub, ua);
            return;
        }
    }
    const std::vector<P> box = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    const int row = Prof("soft", FSoft, {s}, -in, 3 * s, 0, Roll(3 * s));
    Strip(box, true, row, -in, 3 * s, fam, 0, a, 0, into);
    if (x1 - x0 > 2 * in + 0.01f && y1 - y0 > 2 * in + 0.01f)
        Fill({{x0 + in, y0 + in}, {x1 - in, y0 + in}, {x1 - in, y1 - in}, {x0 + in, y1 - in}}, fam, 0, a * Phi(in / s), into);
}

void Painter::LineGlows(float lo, float hi, float share, float& b1, float& b2) const
{
    const float thin = sqrtf(std::max(1.0f, kGlow.lineOf * u_ / std::max(0.5f, hi - lo))), k = share * k_.glowK * std::min(2.0f, thin);
    b1 = kGlow.lineNear * k, b2 = kGlow.lineWide * k;
}

namespace
{
// A WHITE LIGHT lights in all three colours at once where a red or a blue one lights in one: as it nears white, every vertex laid into a
// list while this stands gives up to half its light, so a white-hot edge or a key chip blooms no more than a coloured line (the docked
// pages' pale blue frame is a colour, not white: it keeps all of its light)
struct WhiteHeld
{
    std::vector<V>& l;
    const size_t from;
    explicit WhiteHeld(std::vector<V>& into) : l(into), from(into.size()) {}
    ~WhiteHeld()
    {
        for (size_t i = from; i < l.size(); ++i)
        {
            const uint32_t c = l[i].col;
            const float white = static_cast<float>(std::min({(c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF})) / 255;
            l[i].col = ScaleAlpha(c, 1 - 0.5f * Clamp01((white - 0.82f) / 0.15f));
        }
    }
    WhiteHeld(const WhiteHeld&) = delete;
    WhiteHeld& operator=(const WhiteHeld&) = delete;
};
} // namespace

Painter::Deepened::~Deepened()
{
    if (!mine)
        return;
    p.deepening_ = false;
    for (size_t i = from; i < l.size(); ++i)
    {
        const uint32_t c = l[i].col;
        const auto sum = [](uint32_t rgb) { return static_cast<float>((rgb >> 16 & 0xFF) + (rgb >> 8 & 0xFF) + (rgb & 0xFF)); };
        if (!(c >> 24) || !(sum(c) > 0))
            continue;
        const uint32_t o = DeepRgb(c, kGlow.deep);
        const float more = sum(c) / sum(o);
        l[i].col = Argb(o, static_cast<float>(c >> 24) / 255 * more * sqrtf(more));
    }
}

void Painter::LineGlow(const std::vector<P>& pts, bool closed, float lo, float hi, int fam, float v, std::vector<V>& into, float share, bool wide,
                       bool fall, float outer, bool inward)
{
    const Deepened deep(*this, into); // (first, so ended last: what the white one leaves)
    const WhiteHeld held(into);
    // (a ring with a drawer's steps: round its hull its light would cross the scene beside them. Its light outward from step to step along its
    // own line; inward no deeper than half its narrowest part. The two meet on the line: while the drawer goes in, each stays on it, h2_grow.cpp)
    if (closed && StepAt(pts) < pts.size())
    {
        const size_t n = pts.size();
        const float u = u_ * GlowWide();
        float b1 = 0, b2 = 0, least = 1e30f;
        LineGlows(lo, hi, share, b1, b2);
        if (!wide)
            b2 = 0;
        const float r = GlowReach(u, lo, hi, v, b1, b2, 1);
        if (!(r > 0))
            return;
        for (size_t i = 0; i < n; ++i)
            if (const float l = hypotf(pts[(i + 1) % n].x - pts[i].x, pts[(i + 1) % n].y - pts[i].y); l > 14 * u_)
                least = std::min(least, l);
        const float a = std::max(lo - r, -floorf(std::min(Inner(pts), 0.45f * least))), b = hi + r;
        if (a < lo)
            Strip(pts, true, Prof("glow", FGlow2, {lo, hi, 6 * u, b1, 30 * u, b2}, a, hi, Roll(lo - a), 0), a, hi, fam, 0, v, fall ? 1 : 0, into);
        const int row = Prof("glow", FGlow2, {lo, hi, 6 * u, b1, 30 * u, b2}, hi, b, 0, Roll(b - hi));
        const size_t s = StepAt(pts);
        std::vector<P> run = {pts[s]};
        for (size_t i = 1; i <= n; ++i)
        {
            const P& p = pts[(s + i) % n];
            run.push_back(p);
            if (i < n && !StepIs(pts, (s + i) % n))
                continue;
            std::reverse(run.begin(), run.end()); // (an open strip's positive side: out of the panel)
            Strip(run, false, row, hi, b, fam, 0, v, fall ? 1 : 0, into);
            run = {p};
        }
        return;
    }
    // holo_panel.cpp Neon's glows (6 u x b1, 30 u x b2: cut at two sigmas)
    // (a ring's inner reach in steps of a 32nd of its power of two, downward: a mark that turns or grows on the screen has another
    // box every frame, and each made a profile of its own - in a fight the table was full after about 100 frames, the whole HUD
    // painted again: 9-14 ms, `hud2 core trace`, 20 Dec 2026)
    auto inStep = [](float x) {
        const float step = x > 0 ? exp2f(floorf(log2f(x))) / 32 : 1.0f;
        return floorf(x / step) * step;
    };
    const float u = u_ * GlowWide(), inner = closed ? inStep(Inner(pts)) : 1e30f, k = 1;
    float b1 = 0, b2 = 0;
    LineGlows(lo, hi, share, b1, b2);
    if (!wide)
        b2 = 0;
    auto lim = [&](float o) { return std::max(o, -inner); };
    const float r = GlowReach(u, lo, hi, v, b1, b2, k);
    if (!(r > 0) || pts.size() < 2)
        return;
    // (the rolloff: to 0 at both its reaches - a ring's inner one where the ring's middle holds it - and past an open
    // line's ends; a ring that is not convex (a house's side point, a tab) glows round its convex hull - offset tens of
    // pixels, its short notch edges' strips would turn over into hard-edged wedges)
    // (a polyline that closes on its first point - the pad's D-pad outline - glows as that ring: its notches' strips
    // would turn over the same way)
    const size_t np = pts.size();
    const bool loop = !closed && np > 3 && fabsf(pts[0].x - pts[np - 1].x) + fabsf(pts[0].y - pts[np - 1].y) <= 1e-3f;
    const bool ring = closed || loop;
    const std::vector<P> gp = ring ? Hull(loop ? std::vector<P>(pts.begin(), pts.end() - 1) : pts) : pts;
    // (a ring's inner reach held by its middle: the strips meet there, no edge - no fade, or the middle goes dark)
    const float a = loop ? std::max(lo - r, -inStep(Inner(gp))) : lim(lo - r), b = hi + r, in = a > lo - r + 1e-3f ? 0.0f : Roll(lo - a);
    // (the rolloff, an open line: cut at each corner so sharp its glow's strip would fold over on the inner side - a
    // chevron's - each run glowing on its own with round ends: the light adds where they meet, as two lit sticks', and
    // follows the shape with no hard seam on the corner's bisector; a gentle bend - an arc's - stays one strip)
    const int row = Prof("glow", FGlow2, {lo, hi, 6 * u, b1 * k, 30 * u, b2 * k}, a, b, in, Roll(b - hi));
    // (a line shorter than its glow is wide has that much less light to give: else a tick of a few px stood in a ball of it)
    auto glow = [&](const std::vector<P>& q, bool closedQ) {
        float len = 0;
        for (size_t i = 1; i < q.size(); ++i)
            len += hypotf(q[i].x - q[i - 1].x, q[i].y - q[i - 1].y);
        Strip(q, closedQ, row, a, b, fam, 0, closedQ ? v : v * std::min(1.0f, len / (6 * u * 2.5066f)), fall ? 1 : 0, into, closedQ ? 0.0f : b);
    };
    if (ring && outer != 1) // (its light outward another than inward: two strips that meet on the line)
    {
        if (inward)
            Strip(gp, true, Prof("glow", FGlow2, {lo, hi, 6 * u, b1 * k, 30 * u, b2 * k}, a, hi, in, 0), a, hi, fam, 0, v, fall ? 1 : 0, into);
        if (outer > 0)
            Strip(gp, true, Prof("glow", FGlow2, {lo, hi, 6 * u, b1 * k, 30 * u, b2 * k}, hi, b, 0, Roll(b - hi)), hi, b, fam, 0, v * outer, fall ? 1 : 0, into);
        return;
    }
    if (ring || np < 3)
        return glow(gp, ring);
    size_t s0 = 0;
    for (size_t i = 1; i + 1 < np; ++i)
    {
        const float ax = pts[i].x - pts[i - 1].x, ay = pts[i].y - pts[i - 1].y, bx = pts[i + 1].x - pts[i].x, by = pts[i + 1].y - pts[i].y;
        const float la = hypotf(ax, ay), lb = hypotf(bx, by);
        if (!(la > 1e-4f) || !(lb > 1e-4f))
            continue;
        const float half = 0.5f * acosf(std::max(-1.0f, std::min(1.0f, (ax * bx + ay * by) / (la * lb))));
        if (half > 1.5f || r * tanf(half) > 0.5f * std::min(la, lb))
        {
            glow(std::vector<P>(pts.begin() + static_cast<std::ptrdiff_t>(s0), pts.begin() + static_cast<std::ptrdiff_t>(i) + 1), false);
            s0 = i;
        }
    }
    glow(std::vector<P>(pts.begin() + static_cast<std::ptrdiff_t>(s0), pts.end()), false);
}

void Painter::Neon(const std::vector<P>& pts, bool closed, float lo, float hi, int fam, float v, float core, float glow, float k, bool fall)
{
    // holo_panel.cpp Neon: the dark under it (under x clip(1.4 x blur(band, 2.2 u))), the band (blur 0.4 px), its glows
    // (LineGlow, kGlow's line), the bright core, its colour kGlow.core to white (the faded band squared)
    const float u = u_, inner = closed ? Inner(pts) : 1e30f;
    auto lim = [&](float o) { return std::max(o, -inner); };
    {
        const float s = 2.2f * u, a = lim(lo - 3 * s), b = hi + 3 * s;
        Strip(pts, closed, Prof("under", FUnder, {lo, hi, s, k_.under}, a, b), a, b, kColBlack, 0, std::min(1.0f, v), 0, o_.v[kLDim]);
    }
    {
        const float s = 0.26f * u, a = lim(lo - 4 * s - 0.5f), b = hi + 4 * s + 0.5f;
        Strip(pts, closed, Prof("band", FBand, {lo, hi, s, k}, a, b), a, b, fam, 0, v, fall ? 1 : 0, o_.v[kLLight]);
    }
    LineGlow(pts, closed, lo, hi, fam, v, o_.v[kLLight], glow * k, true, fall);
    {
        const float s = 0.46f * u, a = lim(lo - 4 * s - 0.5f), b = hi + 4 * s + 0.5f;
        Strip(pts, closed, Prof("core", FBandSq, {lo, hi, s, core * k}, a, b), a, b, fam, kGlow.core, std::min(1.0f, v * v), fall ? 2 : 0,
              o_.v[kLLight]);
    }
}

void Painter::ButtonGlow(const std::vector<P>& all, float lo, float hi, int fam, float v, float k)
{
    // (a key sign is a small thing: one short light, no wide one, the same at every level's reach - in a stack 8 px apart each one's light
    // ends before the next, so a stack shines as one sign does, not as the sum)
    float b1 = 0, b2 = 0;
    LineGlows(lo, hi, 1, b1, b2);
    b1 *= kGlow.key, b2 = 0;
    const float s1 = kGlow.keySoft * u_, peak = b1 * k * std::min(1.0f, (hi - lo) / (s1 * 2.5066f)) * std::min(1.0f, v) * 510, u = s1 / 6;
    const float r = peak > 1 ? s1 * sqrtf(2 * logf(peak)) : 0.0f;
    const std::vector<P> hull = ButtonHull(all);
    if (!(r > 0) || hull.size() < 3)
        return;
    float x0, y0, x1, y1;
    Box(hull, x0, y0, x1, y1);
    // (how deep inside it reaches: Neon's, at most Inner's share of the hull's box, and never past a fold)
    float s = 0, safe = 0, depth = std::min(r - lo, Inner(hull));
    const std::vector<P> core = ButtonCore(hull, depth, 0.25f * std::min(x1 - x0, y1 - y0), s, safe);
    // (on a grid of 1/128 px: measured from points on the screen, the same button's depth differs by a float's last digits from
    // place to place - every place made two profiles of its own until none fitted, seen live 9 Dec 2026)
    auto grid = [](float x) { return roundf(x * 128) / 128; };
    s = grid(s), depth = grid(std::min(depth, safe));
    // outside, from the core's line out: the core grown s + 1 px, round (offsets from it: the hull's less 1 px)
    const float rho = 1, R = s + rho, b = hi + r - rho;
    Strip(ButtonGlowRing(core, R), true, Prof("glow", FGlow2, {lo - rho, hi - rho, 6 * u, b1 * k, 30 * u, b2 * k}, -R, b), -R, b, fam, 0, v, 0,
          o_.v[kLLight]);
    // inside, from the core's line in (offsets from it: the hull's plus s); More adds none to it: its letter stands in it
    const float in = k / std::max(1.0f, k_.glowK);
    if (depth > s + 1e-3f)
        Strip(core, true, Prof("glow", FGlow2, {lo + s, hi + s, 6 * u, b1 * in, 30 * u, b2 * in}, s - depth, 0), s - depth, 0, fam, 0, v, 0,
              o_.v[kLLight]);
}

void Painter::Raster(const std::vector<P>& pts, bool sides, float light)
{
    if (pts.size() < 3)
        return;
    const LitAs glass(*this, sheet, kLightGlass);
    const Worn worn(*this, kFamFrame, o_.v[kLLight]);
    const float u = u_;
    float x0, y0, x1, y1;
    Box(pts, x0, y0, x1, y1);
    std::vector<V>& L = o_.v[kLLight];
    // the raster and the body's light: lit rows / dark rows, brighter at the sides and the top (holo_panel.cpp Panel). The rows
    // are texels (Atlas::SheetPlace), laid on their side - a texel column a screen row, a texel row the light at its
    // distance from the side - in parts, each made when a panel first needs it: the light's fall from the top edge and the
    // one to the bottom edge, for the edge's place in the rows' period, and the rows between - so the body is a few bands of
    // three quads, not one of every row (36 vertices every 3 px: the most of a panel's chrome)
    const float sg = 12 * u, reach = 3 * sg;
    const int pp = Period(), cols = std::max(8, static_cast<int>(ceilf(reach)) + 1), edge = cols - 1, midRows = 64 * pp;
    const int kBetween = 2 * pp; // (the parts: 2 x the phase the top's, + 1 the bottom's, then the rows between)
    auto part = [&](int id, int box[4]) {
        const uint64_t key = KeyOf({static_cast<float>(pp), k_.gap, sg, static_cast<float>(id)}, KeyOf("panel rows"));
        if (at_.SheetAt(key, box))
            return true;
        const int n = id == kBetween ? midRows : edge;
        std::vector<float> cov;
        cov.reserve(static_cast<size_t>(cols) * n);
        for (int x = 0; x < cols; ++x)
            for (int y = 0; y < n; ++y)
            {
                const float k[2] = {sg, Phi((id == kBetween ? reach : id % 2 ? n - y - 0.5f : y + 0.5f) / sg)};
                const int screenRow = id == kBetween ? y : id / 2 + y;
                cov.push_back(FRaster(reach * x / (cols - 1), k) * (screenRow % pp < pp - 1 ? 1.0f : k_.gap));
            }
        return at_.SheetPlace(key, n, cols, cov, box);
    };
    auto lit = [&](float y) { return 1 + k_.topLit * (1.1f * powf(1 - Clamp01((y - y0) / std::max(1.0f, y1 - y0)), 1.5f) - 0.25f); };
    // (a band of rows from ya to yb inside the part `id`, whose first texel lies on the screen row `at`)
    auto rows = [&](float ya, float yb, int id, float at) {
        float t[8], f[8]; // (its runs' ends at its top and its foot)
        int box[4];
        if (yb <= ya)
            return;
        const int runs = std::min(Runs(pts, ya + 0.01f, t), Runs(pts, yb - 0.01f, f));
        if (runs && !part(id, box))
        {
            Fail("atlas: the panel's rows do not fit");
            return;
        }
        for (int i = 0; i < runs; ++i)
        {
            const float la = t[2 * i], ra = t[2 * i + 1], lb = f[2 * i], rb = f[2 * i + 1];
            const float e = sides ? std::max(0.0f, std::min(reach, std::min(ra - la, rb - lb) / 2)) : 0.0f;
            const float xt[4] = {la, la + e, ra - e, ra}, xb[4] = {lb, lb + e, rb - e, rb};
            const float off[4] = {sides ? 0 : reach, sides ? e : reach, sides ? e : reach, sides ? 0 : reach};
            const float ua = at_.Uf(box[0] + ya - at), ub = at_.Uf(box[0] + yb - at);
            const float aa = light * lit(ya) / 2.4f, ab = light * lit(yb) / 2.4f;
            for (int k = 0; k < 3; ++k)
            {
                if (xt[k + 1] - xt[k] < 0.01f && xb[k + 1] - xb[k] < 0.01f)
                    continue;
                const P q[4] = {{xt[k], ya}, {xt[k + 1], ya}, {xb[k + 1], yb}, {xb[k], yb}};
                uint32_t c[4];
                for (int v = 0; v < 4; ++v)
                    c[v] = Argb(Col(kFamFrame, q[v].x), v < 2 ? aa : ab);
                const float va = at_.Vf(box[1] + 0.5f + off[k] / reach * (cols - 1)), vb = at_.Vf(box[1] + 0.5f + off[k + 1] / reach * (cols - 1));
                const float uv[8] = {ua, va, ua, vb, ub, vb, ub, va};
                Quad(L, q, c, uv);
            }
        }
    };
    // the bands: the edges' falls (a body lower than both meets them in its middle) and the rows between, cut at every
    // corner's height (each band's sides straight) and at a third of the body (the top's light falls in straight pieces)
    const float topAt = floorf(y0), botAt = ceilf(y1) - edge, mid = roundf((y0 + y1) / 2);
    const float yT = std::min(topAt + edge, mid), yB = std::max(botAt, mid),
                most = std::max(static_cast<float>(pp), std::min((y1 - y0) / 3, static_cast<float>(midRows - pp)));
    auto phase = [&](float at) { return ((static_cast<int>(at) % pp) + pp) % pp; };
    for (float from = y0; from < y1 - 0.01f;)
    {
        float to = std::min(y1, from + most * 1.05f);
        for (const P& p : pts)
            if (p.y > from + 0.01f && p.y < to)
                to = p.y;
        for (const float y : {yT, yB})
            if (y > from + 0.01f && y < to)
                to = y;
        if (from < yT - 0.01f)
            rows(from, to, 2 * phase(topAt), topAt);
        else if (from < yB - 0.01f)
            rows(from, to, kBetween, pp * floorf(from / pp));
        else
            rows(from, to, 2 * phase(botAt) + 1, botAt);
        from = to;
    }
}

// the scene dimmed inside an outline; one that is not convex (side points, a tab: each row of it still one run) fanned from
// its middle
void Painter::Body(const std::vector<P>& pts, float dim)
{
    const int fam = k_.ground > 0 ? kColGround : kColBlack;
    dim = std::min(std::max(dim, k_.ground), groundMost); // (a page the game runs on behind: no more than its one value, OW 2455)
    if (Convex(pts))
        return Fill(pts, fam, 0, dim, o_.v[kLDim]);
    float x0, y0, x1, y1;
    Box(pts, x0, y0, x1, y1);
    if (StepAt(pts) < pts.size()) // (one with a drawer's steps: from no one point is all of it seen, so a band of it from each corner's height to the next)
    {
        std::vector<float> ys;
        for (const P& p : pts)
            ys.push_back(p.y);
        std::sort(ys.begin(), ys.end());
        for (size_t i = 1; i < ys.size(); ++i)
        {
            const float a = ys[i - 1], b = ys[i];
            float t[8], f[8];
            if (b - a < 0.02f)
                continue;
            for (int r = 0, n = std::min(Runs(pts, a + 0.005f, t), Runs(pts, b - 0.005f, f)); r < n; ++r)
                Fill({{t[2 * r], a}, {t[2 * r + 1], a}, {f[2 * r + 1], b}, {f[2 * r], b}}, fam, 0, dim, o_.v[kLDim]);
        }
        return;
    }
    const P mid{(x0 + x1) / 2, (y0 + y1) / 2};
    for (size_t i = 0; i < pts.size(); ++i)
        Fill({mid, pts[i], pts[(i + 1) % pts.size()]}, fam, 0, dim, o_.v[kLDim]);
}

void Painter::Panel(const std::vector<P>& pts)
{
    if (pts.size() < 3)
    {
        Fail("panel: fewer than 3 corners");
        return;
    }
    if (!frameOnly)
    {
        Body(pts, k_.bodyDim); // (over space: holo10.py Look10 0.16)
        if (k_.raster > 0)
            Raster(pts, true, bodyLight * k_.raster);
    }
    PanelOutline(pts);
    PanelEmitter(pts);
}

void Painter::EdgeLine(const std::vector<P>& pts, int fam, float v)
{
    if (pts.size() < 3)
        return;
    // (a whole px wide at least, its soft edge kept inside it: HollowLine's)
    const float w = std::max(1.0f, roundf(u_)), a = std::max(-Inner(pts), -w - 0.9f), b = 0.9f;
    const int row = Prof("band", FBand, {-w, 0, 0.3f, 1}, a, b);
    Strip(pts, true, row, a, b, fam, 0, k_.edge * v, 0, o_.v[kLLight]);
}

void Painter::PanelOutline(const std::vector<P>& pts)
{
    for (const Painter* q = this; q; q = q->up_)
        ++q->outlines, ++q->boxes;
    if (k_.edge > 0)
        return EdgeLine(pts, kFamFrame);
    const float u = u_;
    float x0, y0, x1, y1;
    Box(pts, x0, y0, x1, y1);
    std::vector<V>& L = o_.v[kLLight];
    const Deepened deep(*this, L);
    // the frame: a 2.8 u band inside the edge, its light falling off downward (x the house's frame strength)
    Neon(pts, true, -2.8f * u, 0, kFamFrame, 1.0f, 0.55f, kGlow.panel, k_.frameK * rimLight, true); // (x the painter's rimLight)
    // the second, inner line at SecondLineU (5 u): exp(-((d + 5 u) / 0.85 u)^2) x 0.62 and its 3 u blur x 0.30 (one strip, the colour
    // a little toward white: between the old two); a light a house turns off (this, the corners, the emitter) sends nothing
    const float second = k_.second * bodyLight; // (a light inside the outline: x the painter's bodyLight, as the raster)
    if (second > 0)
    {
        const float sg = 0.85f * u / 1.41421356f, s2 = sqrtf(sg * sg + 9 * u * u), at = SecondLineU() * u; // (every frame's, OW 2134)
        const float a = std::max(-Inner(pts), -at - 3 * s2), b = -at + 3 * s2;
        Strip(pts, true,
              Prof("second", FSecond, {-at, 0.85f * u, 0.62f * second, s2, 0.30f * second * (sg / s2) * k_.glowK}, a, b, Roll(-at - a), Roll(b + at)),
              a, b, kFamFrame, 0.1f, 1, 0, L);
    }
    // the fringe: the band's light split 2 u to either side of it, on the upright edges only (holo10.py neon(): the outline
    // shifted both ways less itself; its strength as measured beside the lines of the approved clip): left of the line a paler strip, right of it one in its colour. Each side wears
    // its own kind of the fringe's sheet (h2_life.h WriteFringe)
    if (sheet >= 0 && k_.frameK > 0)
    {
        const float s = 0.26f * u, w = 2 * u, lo[2] = {0, -2.8f * u - w}, hi[2] = {w, -2.8f * u};
        float turn = 0;
        for (size_t i = 0; i < pts.size(); ++i)
            turn += pts[i].x * pts[(i + 1) % pts.size()].y - pts[(i + 1) % pts.size()].x * pts[i].y;
        for (size_t i = 0; i < pts.size(); ++i)
        {
            P a = pts[i], z = pts[(i + 1) % pts.size()];
            if (turn > 0)
                std::swap(a, z); // (a strip's positive side: out of the panel)
            const float len = hypotf(z.x - a.x, z.y - a.y), nx = len > 1e-3f ? -(z.y - a.y) / len : 0;
            if (fabsf(nx) < 0.3f)
                continue;
            for (int in = 0; in < 2; ++in)
            {
                const LitAs side(*this, sheet + kLightFringe, (nx < 0) == (in == 0) ? kLightLine : kLightGlass);
                const float o0 = lo[in] - 3 * s, o1 = hi[in] + 3 * s;
                Strip({a, z}, false, Prof("fringe", FBand, {lo[in], hi[in], s, 0.40f * k_.frameK * rimLight}, o0, o1), o0, o1, kFamFrame, 0, fabsf(nx), 1, L);
            }
        }
    }
    // the hot corners: white on the band within ~12 u of each corner, by how sharp it is, and a 5 u glow
    if (k_.cornerHot > 0)
    {
        const size_t n = pts.size();
        const float wu = at_.WhiteU(), wv = at_.WhiteV(), mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
        const int gl = Prof("gauss", FGauss, {5 * u}, 0, 15 * u, 0, Roll(15 * u));
        auto hot = [&](float R, int box[4]) { // (the glow's sheet: that profile round a point, a texel a px, dark at its reach and past it)
            const uint64_t key = KeyOf({R}, KeyOf("corner glow"));
            if (at_.SheetAt(key, box))
                return true;
            const int n = std::max(9, std::min(129, static_cast<int>(ceilf(2 * R)) + 1));
            const float k[1] = {R / 3}, fade = Roll(R);
            std::vector<float> cov;
            cov.reserve(static_cast<size_t>(n + 2) * (n + 2));
            for (int y = -1; y <= n; ++y)
                for (int x = -1; x <= n; ++x)
                {
                    const float r = std::min(R, hypotf(x - (n - 1) / 2.0f, y - (n - 1) / 2.0f) * 2 * R / (n - 1)), t = Clamp01((R - r) / fade);
                    cov.push_back(FGauss(r, k) * t * t * (3 - 2 * t));
                }
            return at_.SheetPlace(key, n + 2, n + 2, cov, box);
        };
        for (size_t i = 0; i < n; ++i)
        {
            const P c = pts[i], pv = pts[(i + n - 1) % n], nx = pts[(i + 1) % n];
            const float ax = pv.x - c.x, ay = pv.y - c.y, bx = nx.x - c.x, by = nx.y - c.y;
            const float la = sqrtf(ax * ax + ay * ay), lb = sqrtf(bx * bx + by * by);
            if (la < 1e-3f || lb < 1e-3f)
                continue;
            const float ang = acosf(std::max(-1.0f, std::min(1.0f, (ax * bx + ay * by) / (la * lb)))) * 57.29578f;
            auto cn = [&](float s) {
                const float c0 = ang / 360.0f, cc = c0 + (0.5f - c0) * (2 * Phi(s / (7 * u)) - 1);
                return Clamp01((0.47f - cc) * 5);
            };
            if (cn(0) <= 0.01f)
                continue;
            for (int side = 0; side < 2; ++side)
            {
                const float dx = side ? bx / lb : ax / la, dy = side ? by / lb : ay / la, len = side ? lb : la;
                P in{-dy, dx};
                if (in.x * (mx - c.x) + in.y * (my - c.y) < 0)
                    in.x = -in.x, in.y = -in.y;
                const float reach = std::min(len / 2, 12 * u), w = 2.8f * u;
                for (int s = 0; s < 2; ++s) // (two pieces: in four no pixel of a frame differs by more than 15 of 255)
                {
                    const float s0 = reach * s / 2, s1 = reach * (s + 1) / 2;
                    const P q[4] = {{c.x + dx * s0, c.y + dy * s0}, {c.x + dx * s1, c.y + dy * s1}, {c.x + dx * s1 + in.x * w, c.y + dy * s1 + in.y * w},
                                    {c.x + dx * s0 + in.x * w, c.y + dy * s0 + in.y * w}};
                    const float a0 = 0.9f * k_.cornerHot * edgeLight * cn(s0), a1 = 0.9f * k_.cornerHot * edgeLight * cn(s1);
                    const uint32_t cc[4] = {Argb(k_.white, a0), Argb(k_.white, a1), Argb(k_.white, a1), Argb(k_.white, a0)};
                    if (!((cc[0] | cc[1]) >> 24)) // (no light on it: the corner's ends before its reach does)
                        break;
                    const float uv[8] = {wu, wv, wu, wv, wu, wv, wu, wv};
                    Quad(L, q, cc, uv);
                }
            }
            // the glow: a fan of 12 whose texture runs out from the corner (exp(-r^2 / 2 (5 u)^2))
            const float a0 = 0.8f * k_.cornerHot * edgeLight * cn(0) * (2.8f / (5 * 2.5066f)) * 1.6f * std::min(1.0f, k_.glowK), R = 15 * u; // (no more of it: it stands in the outline's own light, and the two made a white ball of a corner)
            if (!(a0 > 0))
                continue;
            const Worn worn(*this, kFamFrame, L);
            const uint32_t col = Argb(Col(kFamFrame, c.x), a0), rim = col;
            if (int box[4]; hot(R, box)) // (one quad of a round sheet; no room for it: the fan)
            {
                const P q[4] = {{c.x - R, c.y - R}, {c.x + R, c.y - R}, {c.x + R, c.y + R}, {c.x - R, c.y + R}};
                const uint32_t cq[4] = {col, col, col, col};
                const float ua = at_.Uf(box[0] + 1.5f), ub = at_.Uf(box[2] - 1.5f), va = at_.Vf(box[1] + 1.5f), vb = at_.Vf(box[3] - 1.5f);
                const float uv[8] = {ua, va, ub, va, ub, vb, ua, vb};
                Quad(L, q, cq, uv);
                continue;
            }
            const float u0 = at_.ProfileU(gl, 0), u1 = at_.ProfileU(gl, R), vv = at_.ProfileV(gl);
            for (int s = 0; s < 12; ++s)
            {
                const float t0 = 6.2831853f * s / 12, t1 = 6.2831853f * (s + 1) / 12;
                L.push_back(Vx(c.x, c.y, col, u0, vv));
                L.push_back(Vx(c.x + cosf(t0) * R, c.y + sinf(t0) * R, rim, u1, vv));
                L.push_back(Vx(c.x + cosf(t1) * R, c.y + sinf(t1) * R, rim, u1, vv));
            }
        }
    }
}

void Painter::PanelEmitter(const std::vector<P>& pts)
{
    if (!(k_.emitter > 0))
        return;
    const float u = u_;
    float x0, y0, x1, y1;
    Box(pts, x0, y0, x1, y1);
    std::vector<V>& L = o_.v[kLLight];
    // the emitter: the top edge: a 4.2 u band x 0.85, its colour kGlow.top to white, its sideways flare (the double box blur of 46 u) in the colour,
    // the light falling down (the band 7 u lower, blurred 9 u) x 0.45
    {
        const size_t n = pts.size();
        const float wu = at_.WhiteU(), wv = at_.WhiteV();
        for (size_t i = 0; i < n; ++i)
        {
            const P a = pts[i], b = pts[(i + 1) % n];
            if (fabsf(a.y - b.y) > 0.5f || std::min(a.y, b.y) > y0 + 0.5f)
                continue;
            const float xa = std::min(a.x, b.x), xb = std::max(a.x, b.x), yt = a.y, yd = yt + 4.2f * u;
            if (xb - xa < 1)
                continue;
            {
                const P q[4] = {{xa, yt}, {xb, yt}, {xb, yd}, {xa, yd}};
                const float t = 0.85f * k_.emitter * edgeLight, d = t * 0.92f; // (x the painter's edgeLight)
                const auto top = [&](float x, float v) { return Argb(Mix(Col(kFamFrame, x), k_.white, kGlow.top), v); };
                const uint32_t c[4] = {top(xa, t), top(xb, t), top(xb, d), top(xa, d)};
                const float uv[8] = {wu, wv, wu, wv, wu, wv, wu, wv};
                Quad(L, q, c, uv);
            }
            // three pieces along x: the ramp in, flat, the ramp out (each its profile across x)
            auto ends = [&](int row, float h, float y0r, float y1r, float aTop, float aBot) {
                const Worn worn(*this, kFamFrame, L);
                const float xs[4] = {xa - h, xa + h, xb - h, xb + h}, os[4] = {-h, h, h, -h};
                const float vv = at_.ProfileV(row);
                for (int k = 0; k < 3; ++k)
                {
                    if (xs[k + 1] - xs[k] < 0.01f)
                        continue;
                    const P q[4] = {{xs[k], y0r}, {xs[k + 1], y0r}, {xs[k + 1], y1r}, {xs[k], y1r}};
                    const uint32_t c[4] = {Argb(Col(kFamFrame, q[0].x), aTop), Argb(Col(kFamFrame, q[1].x), aTop), Argb(Col(kFamFrame, q[2].x), aBot),
                                           Argb(Col(kFamFrame, q[3].x), aBot)};
                    const float ua = at_.ProfileU(row, os[k]), ub = at_.ProfileU(row, os[k + 1]);
                    const float uv[8] = {ua, vv, ub, vv, ub, vv, ua, vv};
                    Quad(L, q, c, uv);
                }
            };
            const float h = std::min(46 * u, (xb - xa) / 2);
            { // (the rolloff: the flare past the corners a light quad - its top and foot faded to 0, the same light across)
                const int tr = Prof("tri", FTri, {h}, -h, h);
                const float w = yd - yt, ym = (yt + yd) / 2;
                // (the flare past the corners: x the painter's edgeLight; more than the whole: the rest laid over it)
                const WhiteHeld held(L);
                for (float e = std::min(1.0f, k_.emitter * edgeLight) * GlowNear(); e > 0; e -= 1)
                    ends(tr, h, yt - w / 2, ym, 0, e), ends(tr, h, ym, yd + w / 2, e, 0);
            }
            const float s = 9 * u, ly0 = yt + 7 * u, ly1 = yd + 7 * u;
            const float hs = std::min(3 * s, (xb - xa) / 2);
            const int ph = Prof("phi", FPhi, {s}, -hs, hs, Roll(hs), 0);
            const WhiteHeld held(L); // (it stands under the panel's first line of words)
            const float fall = 0.45f * k_.emitter * bodyLight * GlowNear(); // (a light inside the outline: x the painter's bodyLight)
            for (int r = 0; r < 6 && fall > 0; ++r)
            {
                const float ya = ly0 - 3 * s + (ly1 - ly0 + 6 * s) * r / 6, yb = ly0 - 3 * s + (ly1 - ly0 + 6 * s) * (r + 1) / 6;
                ends(ph, hs, std::max(ya, yt), yb, fall * BandAt(ly0, ly1, s, std::max(ya, yt)), fall * BandAt(ly0, ly1, s, yb));
            }
        }
    }
}

std::vector<P> MirrorX(std::vector<P> pts, float x0, float x1)
{
    for (P& p : pts)
        p.x = x0 + x1 - p.x;
    std::reverse(pts.begin(), pts.end());
    return pts;
}

std::vector<P> Painter::Outline(float x0, float y0, float x1, float y1) const
{
    const std::vector<P> pts = OutlineOf(FormHere().panel, x0, y0, x1, y1, u_);
    return side_ == kSideRight ? MirrorX(pts, x0, x1) : pts;
}

float Painter::KeepIn(const std::vector<P>& outline, float x, float y0, float y1, float in, int dir) const
{
    const size_t n = outline.size();
    const float px = scene_.base.s; // (its steps in the one base's px x s, h2_onebase.h: 1 off it)
    auto clear = [&](float xx) {
        for (float y = y0;; y = std::min(y1, y + px))
        {
            for (size_t i = 0; i < n; ++i)
            {
                const P a = outline[i], b = outline[(i + 1) % n];
                const float ex = b.x - a.x, ey = b.y - a.y, l2 = ex * ex + ey * ey;
                const float t = l2 > 0 ? std::max(0.0f, std::min(1.0f, ((xx - a.x) * ex + (y - a.y) * ey) / l2)) : 0;
                const float dx = xx - (a.x + t * ex), dy = y - (a.y + t * ey);
                if (dx * dx + dy * dy < (in - 0.25f * px) * (in - 0.25f * px)) // (a quarter pixel's slack: a foot set `in` over an edge)
                    return false;
            }
            if (y >= y1)
                return true;
        }
    };
    float xx = x;
    for (int k = 0; k < 256 && !clear(xx); ++k) // (at most 128 px: an outline that never clears leaves it there)
        xx += 0.5f * px * (dir < 0 ? -1 : 1);
    return clear(xx) ? xx : x;
}

void Painter::HousePanel(float x0, float y0, float x1, float y1, const DrawerStep* step, const DrawerBox* box)
{
    const Framing framing(o_, x0, y0, x1, y1, Reach(2), Reach(3));
    if (step && step->Any())
        Panel(Stepped(Outline(x0, y0, x1, y1), *step, kStepCut * u_));
    else
        Panel(Outline(x0, y0, x1, y1));
    if (step && step->Any() && box)
        x0 = box->x0, y0 = box->y0, x1 = box->x1, y1 = box->y1;
    // the look's ornaments (its file's, in their order: PanelForm), each copy into the layers its kind draws in
    const PanelForm& f = FormHere();
    for (int j = 0; j < std::min(f.orns, PanelForm::kOrns); ++j)
    {
        const Orn& o = f.orn[j];
        if (o.sits) // (drawn in some situations only: made again with them)
            AsksSit();
        for (OrnShape& s : OrnShapes(o, f.panel, k_.sit, x0, y0, x1, y1, u_))
        {
            const std::vector<P> pts = side_ == kSideRight ? MirrorX(std::move(s.pts), x0, x1) : std::move(s.pts);
            if (k_.edge > 0) // (Dark Mode: every one at the outline's strength; the Nomads' veins, 0.34 and behind the words, not at all)
            {
                if (s.v < 0.5f)
                    continue;
                s.v = k_.edge;
            }
            switch (o.kind)
            {
            case kOrnLine:
                Line(pts, o.w, o.fam, s.v, QuietGlow(kGlow.orn), QuietGlow(0.5f));
                break;
            case kOrnRing:
            case kOrnCircle:
            case kOrnRail:
                Ring(pts, o.w, o.fam, s.v, QuietGlow(kGlow.orn));
                break;
            case kOrnFill:
            case kOrnDisc:
            case kOrnLens:
                if (pts.size() >= 3)
                    Fill(pts, o.fam, 0, s.v, o_.v[kLLight]);
                break;
            default:
                break;
            }
        }
    }
}

void Painter::Line(const std::vector<P>& pts, float w, int fam, float v)
{
    if (pts.size() < 2)
        return;
    const float ww = std::max(1.0f, roundf(w * u_ * 2)) / 2; // (holo.py: the width rounded on the 2x canvas)
    Neon(pts, false, -ww / 2, ww / 2, fam, v, 0.5f, 1, 0.9f, false);
}

void Painter::Line(const std::vector<P>& pts, float w, int fam, float v, float glow, float core)
{
    if (pts.size() < 2)
        return;
    const float ww = std::max(1.0f, roundf(w * u_ * 2)) / 2, g = std::max(0.0f, glow);
    Neon(pts, false, -ww / 2, ww / 2, fam, v, core, g, 0.9f, false);
}

void Painter::Ring(const std::vector<P>& pts, float w, int fam, float v, float glow)
{
    if (pts.size() < 3)
        return;
    const float ww = std::max(1.0f, roundf(w * u_ * 2)) / 2;
    Neon(pts, true, -ww / 2, ww / 2, fam, v, glow > 0 ? 0.5f : QuietGlow(0.5f), glow, 0.9f, false);
}

void Painter::CutHole(std::vector<V>& into, size_t from) const
{
    const float hx = hole_.x, hy = hole_.y, r = hole_.r;
    auto apart = [&](const V* t) { // (its box off the circle's)
        return std::max({t[0].x, t[1].x, t[2].x}) <= hx - r || std::min({t[0].x, t[1].x, t[2].x}) >= hx + r ||
               std::max({t[0].y, t[1].y, t[2].y}) <= hy - r || std::min({t[0].y, t[1].y, t[2].y}) >= hy + r;
    };
    if (!(r > 0))
        return;
    while (from + 2 < into.size() && apart(&into[from]))
        from += 3;
    if (from + 2 >= into.size())
        return;
    // (the circle as kN sides round it: a triangle cut by one side after another, the part past that side kept, the rest
    // on to the next; what is left after the last lies inside; 36 sides: 0.2 px off the circle at 1080, under its rim's line)
    constexpr int kN = 36,kMost = kN + 4;
    auto mix = [](const V& a, const V& b, float t) {
        V o = a;
        o.x += (b.x - a.x) * t, o.y += (b.y - a.y) * t, o.u += (b.u - a.u) * t, o.v += (b.v - a.v) * t, o.col = 0;
        for (int s = 0; s <= 24; s += 8)
        {
            const float ca = static_cast<float>(a.col >> s & 0xFF), cb = static_cast<float>(b.col >> s & 0xFF);
            o.col |= static_cast<uint32_t>(ca + (cb - ca) * t + 0.5f) << s;
        }
        return o;
    };
    const std::vector<V> all(into.begin() + static_cast<std::ptrdiff_t>(from), into.end());
    into.resize(from);
    for (size_t i = 0; i + 2 < all.size(); i += 3)
    {
        const V* t = &all[i];
        if (apart(t))
        {
            into.insert(into.end(), t, t + 3);
            continue;
        }
        V in[kMost] = {t[0], t[1], t[2]}, past[kMost], rest[kMost];
        int n = 3;
        // (the side it lies towards first: most of it is past that one)
        const int s0 = static_cast<int>(lroundf(atan2f((t[0].y + t[1].y + t[2].y) / 3 - hy, (t[0].x + t[1].x + t[2].x) / 3 - hx) / 6.2831853f * kN)) + kN;
        for (int s = 0; s < kN && n >= 3; ++s)
        {
            const float a = 6.2831853f * static_cast<float>((s0 + (s & 1 ? -(s + 1) / 2 : s / 2)) % kN) / kN, dx = cosf(a), dy = sinf(a);
            float d[kMost];
            for (int j = 0; j < n; ++j)
            {
                d[j] = (in[j].x - hx) * dx + (in[j].y - hy) * dy - r;
                if (fabsf(d[j]) < 2e-3f) // (a corner an earlier cut laid on this side)
                    d[j] = 0;
            }
            int np = 0, nr = 0;
            for (int j = 0; j < n; ++j)
            {
                const int j1 = (j + 1) % n;
                if (d[j] >= 0)
                    past[np++] = in[j];
                if (d[j] <= 0)
                    rest[nr++] = in[j];
                if ((d[j] > 0 && d[j1] < 0) || (d[j] < 0 && d[j1] > 0))
                    past[np] = rest[nr] = mix(in[j], in[j1], d[j] / (d[j] - d[j1])), ++np, ++nr;
            }
            if (np < 3) // (none of it past this side; all of it: at most two corners rest on it, and the loop ends)
                continue;
            for (int j = 1; j + 1 < np; ++j)
                into.push_back(past[0]), into.push_back(past[j]), into.push_back(past[j + 1]);
            n = nr;
            std::copy(rest, rest + nr, in);
        }
    }
}

void Painter::CellBed(const std::vector<P>& pts)
{
    const size_t from = o_.v[kLBed].size();
    Fill(pts, kColDark, 0, k_.cellBed * 0.9f, o_.v[kLBed]);
    CutHole(o_.v[kLBed], from);
}

int Painter::HollowLine(const std::vector<P>& whole, float& a, float b)
{
    const float w = rim_ ? std::max(1.0f, rim_->hollowPx * (b_ > 0 ? b_ : u_)) : 1.0f;
    a = std::max(-Inner(whole), -w - 0.9f);
    return Prof("band", FBand, {-w, 0, 0.3f, rim_ ? rim_->hollow : 0.42f}, a, b);
}

void Painter::Cell(const std::vector<P>& pts, int fam, bool lit, std::vector<V>& into, float alpha)
{
    if (pts.size() < 3)
        return;
    const float u = u_;
    if (!lit) // hollow: a faint raster fill, a 1 px outline inside, the base line (1.2 u x 0.6, a line's 0.7)
    {
        const int pp = Period();
        Fill(pts, fam, 0, 0.07f * alpha * ((pp - 1) + k_.gap) / pp, into);
        float a = 0;
        constexpr float b = 0.9f;
        const int row = HollowLine(pts, a, b);
        Strip(pts, true, row, a, b, fam, 0, alpha, 0, into);
        if (rim_) // (an outline cell's: the same line all round)
            return;
        std::vector<P> base(2); // (its foot side, by its source's direction: Along)
        SideOf(pts, false, base[0], base[1]);
        const float ww = std::max(1.0f, roundf(1.2f * u * 2)) / 2;
        const float o = ww / 2 + u; // (its line alone: an empty cell sends no light)
        Strip(base, false, Prof("band", FBand, {-ww / 2, ww / 2, 0.26f * u, 1}, -o, o), -o, o, fam, 0, 0.42f * alpha, 0, into);
        return;
    }
    // lit: the raster fill (a little toward white; the gap of cells), its glows (6 u x 0.40, 22 u x 0.22), the sideways flare
    {
        const size_t n0 = into.size();
        Rows(pts, fam, 0.14f, 0.98f * alpha, k_.gapCells, into);
        if (pat_ && pat_->knockOut) // (a cell pattern laid over: the body's rows keep 1 - clear under it)
            PatKnock(into, n0, PatFrameOf(pts));
    }
    CellLight(pts, fam, alpha, into);
    if (fam == kFamShield || fam == kFamHull || fam == kFamPower) // the arch's lit top edge: the top 0.8 u inside the cell (its bands')
    {
        P a, b, up; // (its top side, by its source's direction: Along)
        SideOf(pts, true, a, b, &up);
        const P q[4] = {a, b, {b.x - up.x * 0.8f * u, b.y - up.y * 0.8f * u}, {a.x - up.x * 0.8f * u, a.y - up.y * 0.8f * u}};
        const float wu = at_.WhiteU(), wv = at_.WhiteV();
        uint32_t c[4];
        for (int v = 0; v < 4; ++v)
            c[v] = Argb(Mix(Col(fam, q[v].x), k_.white, 0.62f), k_.cellTop * alpha);
        const float uv[8] = {wu, wv, wu, wv, wu, wv, wu, wv};
        Quad(into, q, c, uv);
    }
}

void Painter::SmallCell(const std::vector<P>& pts, int fam, std::vector<V>& into, float alpha)
{
    if (pts.size() < 3)
        return;
    const float u = u_;
    Rows(pts, fam, 0.14f, 0.98f * alpha, k_.gapCells, into); // (Cell's body)
    CellLight(pts, fam, alpha, into);
    // (Cell's lit top edge: the top 0.8 u inside it, toward white; its top by its source's direction, Along)
    P a, b, up;
    SideOf(pts, true, a, b, &up);
    const P q[4] = {a, b, {b.x - up.x * 0.8f * u, b.y - up.y * 0.8f * u}, {a.x - up.x * 0.8f * u, a.y - up.y * 0.8f * u}};
    const float wu = at_.WhiteU(), wv = at_.WhiteV();
    uint32_t c[4];
    for (int v = 0; v < 4; ++v)
        c[v] = Argb(Mix(Col(fam, q[v].x), k_.white, 0.62f), k_.cellTop * alpha);
    const float uv[8] = {wu, wv, wu, wv, wu, wv, wu, wv};
    Quad(into, q, c, uv);
}

void Painter::CellOf(const std::vector<std::vector<P>>& parts, const std::vector<P>& outline, int fam, bool lit, std::vector<V>& into, float alpha,
                     const std::vector<float>* rimK)
{
    const size_t from = into.size();
    CellParts(parts, outline, fam, lit, into, alpha, rimK);
    if (pat_)
        PatCopy(parts, outline.size() >= 3 ? outline : parts.empty() ? outline : parts[0], lit, into, alpha);
    CutHole(into, from);
}

// ---- the cell pattern (CellPattern)
Painter::PatFrame Painter::PatFrameOf(const std::vector<P>& outline) const
{
    if (pat_->straight)
    {
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (const P& q : outline)
            x0 = std::min(x0, q.x), x1 = std::max(x1, q.x), y0 = std::min(y0, q.y), y1 = std::max(y1, q.y);
        PatFrame s;
        s.cx = (x0 + x1) / 2, s.cy = (y0 + y1) / 2;
        return s;
    }
    float lo = 1e9f, hi = -1e9f, r0 = 1e9f, r1 = -1e9f;
    for (const P& q : outline)
    {
        const float s = atan2f(q.x - pat_->cx, pat_->cy - q.y), r = hypotf(q.x - pat_->cx, q.y - pat_->cy);
        lo = std::min(lo, s), hi = std::max(hi, s), r0 = std::min(r0, r), r1 = std::max(r1, r);
    }
    PatFrame f;
    f.cx = pat_->cx, f.cy = pat_->cy;
    f.mid = (pat_->rIn + pat_->rOut) / 2;
    if (lo > hi)
        return f;
    if (pat_->fit)
        f.mid = (r0 + r1) / 2, f.size = std::max(0.25f, (r1 - r0) / std::max(1.0f, pat_->rOut - pat_->rIn));
    const float tc = (lo + hi) / 2, sn = sinf(tc), cs = cosf(tc);
    f.sg = tc < 0 ? -1.0f : 1.0f;                // (either side running outward from the crown, as the meter lights)
    f.ux = sn, f.uy = -cs, f.wx = cs, f.wy = sn; // (a point at angle t: r (sin t, -cos t); its way along: (cos t, sin t))
    if (pat_->along > 1 && pat_->a1 > pat_->a0) // (its part of a tile along the meter: by its middle's place, crown first)
        f.at = std::min(static_cast<float>(pat_->along - 1),
                        std::max(0.0f, floorf((fabsf(tc) - pat_->a0) / (pat_->a1 - pat_->a0) * static_cast<float>(pat_->along))));
    return f;
}

void Painter::PatUvAt(float x, float y, const PatFrame& f, const float box[4], float& u, float& v) const
{
    const CellPattern& k = *pat_;
    const float dx = x - f.cx, dy = y - f.cy, rad = dx * f.ux + dy * f.uy, along = dx * f.wx + dy * f.wy;
    // (within the tile's margin: a cell up to twice the tile's size unclamped, so every triangle's map stays linear)
    constexpr float lo = -Atlas::kPatternMargin, hi = 1 + Atlas::kPatternMargin;
    float s;
    if (k.along > 1) // (a tile along several cells: this cell's part of it, its margins a cell's)
    {
        const float n = static_cast<float>(k.along);
        s = std::min(1 + Atlas::kPatternMargin / n, std::max(-Atlas::kPatternMargin / n, (f.at + 0.5f + f.sg * along / std::max(1.0f, k.len)) / n));
    }
    else
        s = std::min(hi, std::max(lo, 0.5f + f.sg * along / std::max(1.0f, k.len * f.size)));
    const float t = std::min(hi, std::max(lo, 0.5f + (f.mid - rad) / std::max(1.0f, (k.rOut - k.rIn) * f.size)));
    u = box[0] + s * (box[2] - box[0]), v = box[1] + t * (box[3] - box[1]);
}

void Painter::PatKnock(std::vector<V>& into, size_t from, const PatFrame& f)
{
    for (size_t i = from; i < into.size(); ++i)
        PatUvAt(into[i].x, into[i].y, f, pat_->knock, into[i].u, into[i].v);
}

void Painter::PatCopy(const std::vector<std::vector<P>>& parts, const std::vector<P>& outline, bool lit, std::vector<V>& into, float alpha)
{
    const uint32_t col = ScaleAlpha(lit ? pat_->lit : pat_->unlit, alpha);
    if (!(col >> 24) || outline.size() < 3)
        return;
    const PatFrame f = PatFrameOf(outline);
    for (const std::vector<P>& part : parts)
    {
        // (the part's outline in one walk: each straight run as long as every point it skips lies within `tol` of it - an
        // arch cell's arcs at their few points, a house's corners kept; a run's points checked once each time it grows)
        std::vector<P> q;
        q.reserve(part.size());
        size_t from = 0;
        if (!part.empty())
            q.push_back(part[0]);
        for (size_t e = 2; e < part.size(); ++e)
        {
            const P& p0 = part[from];
            const P& p2 = part[e];
            const float dx = p2.x - p0.x, dy = p2.y - p0.y, l = hypotf(dx, dy);
            bool fits = true;
            for (size_t j = from + 1; j < e && fits; ++j)
            {
                const P& p1 = part[j];
                fits = (l > 1e-4f ? fabsf((p1.x - p0.x) * dy - (p1.y - p0.y) * dx) / l : hypotf(p1.x - p0.x, p1.y - p0.y)) < pat_->tol;
            }
            if (!fits)
                from = e - 1, q.push_back(part[from]);
        }
        if (part.size() > 1)
            q.push_back(part.back());
        if (q.size() < 3)
            continue;
        auto vx = [&](const P& p) {
            float u, v;
            PatUvAt(p.x, p.y, f, pat_->uv, u, v);
            return Vx(p.x, p.y, col, u, v);
        };
        const V o = vx(q[0]);
        for (size_t i = 1; i + 1 < q.size(); ++i)
            into.push_back(o), into.push_back(vx(q[i])), into.push_back(vx(q[i + 1]));
    }
}

void Painter::SideLight(const CellRim& k, float least, std::vector<V>& into, size_t from) const
{
    // (`least` at the side toward the other band, rising across the band to whole at its far side)
    const float face = k.lightIn ? k.rOut : k.rIn, far = k.lightIn ? k.rIn : k.rOut;
    for (size_t i = from; far != face && i < into.size(); ++i)
    {
        const float t = Clamp01((hypotf(into[i].x - k.cx, into[i].y - k.cy) - face) / (far - face));
        into[i].col = ScaleAlpha(into[i].col, least + (1 - least) * t);
    }
    for (size_t i = from; k.lightRgb && i < into.size(); ++i)
        into[i].col = (into[i].col & 0xFF000000u) | k.lightRgb;
}

// A STRAIGHT ROW OF CELLS LIGHTS AS ONE THING: one light round the whole row's outline, its corners round, soft on every side - not one a
// cell, which left a ripple at every gap and stopped dead at the row's corners (the lead, 20 Dec). Between two cells stands only
// a share of it (kGlow.cross), so each is told from the next. Each next cell of the row (the same list, colour and height, its gap to the last one small) joins it: the light
// already laid is laid again round both, in its own place in the list
void Painter::RowLight(const std::vector<P>& pts, const P& t, const P& up, float d0, float d1, float near, float g1, float s2, float g2, int fam, float a,
                       std::vector<V>& into)
{
    if (!(a > 0))
        return;
    float l = 1e30f, r = -1e30f;
    for (const P& p : pts)
        l = std::min(l, p.x * t.x + p.y * t.y), r = std::max(r, p.x * t.x + p.y * t.y);
    RowLit& w = row_;
    const float gap = std::max(2 * u_, 0.5f * (r - l)), off = std::max(l - w.r, w.l - r); // (between it and the row, on either side)
    const bool joins = w.into == &into && !w.runs.empty() && w.runs.back().first + w.runs.back().second <= into.size() && into[w.runs[0].first].x == w.x &&
                       into[w.runs[0].first].y == w.y && w.fam == fam &&
                       fabsf(w.d0 - d0) < 0.6f && fabsf(w.d1 - d1) < 0.6f && off > -1 && off <= gap;
    if (joins && off > 0.5f) // (some of their light in the dark between it and its neighbour: kGlow.cross)
    {
        const bool after = l > w.l;
        const RowCell* by = nullptr;
        for (const RowCell& c : w.cells)
            if (!by || (after ? c.r > by->r : c.l < by->l))
                by = &c;
        // (the facing end of a cell at its foot and its top: a slanted row's gap leans with it)
        auto end = [&](const std::vector<P>& q, bool right, bool top) {
            float s = right ? -1e30f : 1e30f;
            for (const P& p : q)
                if (const float d = p.x * up.x + p.y * up.y; top ? d > d1 - 0.3f * (d1 - d0) : d < d0 + 0.3f * (d1 - d0))
                    s = right ? std::max(s, p.x * t.x + p.y * t.y) : std::min(s, p.x * t.x + p.y * t.y);
            const float d = top ? d1 : d0;
            return P{s * t.x + d * up.x, s * t.y + d * up.y};
        };
        const std::vector<P>&left = after ? by->pts : pts, &right = after ? pts : by->pts;
        const Deepened deep(*this, into);
        Fill({end(left, true, false), end(right, false, false), end(right, false, true), end(left, true, true)}, fam, 0,
             Cross() * std::min(a, by->a), into);
    }
    if (!joins)
        w = RowLit(), w.into = &into, w.fam = fam, w.d0 = d0, w.d1 = d1, w.l = l, w.r = r;
    w.l = std::min(w.l, l), w.r = std::max(w.r, r);
    w.cells.push_back({pts, l, r, a});
    float most = 0;
    for (const RowCell& c : w.cells)
        most = std::max(most, c.a);
    // (a part lit cell at the row's end: so much of its length)
    std::vector<P> all;
    for (const RowCell& c : w.cells)
        for (const P& p : c.pts)
        {
            const float s = p.x * t.x + p.y * t.y, keep = c.a / most, to = c.l > w.l + 0.01f ? c.l + (s - c.l) * keep : c.r - (c.r - s) * keep;
            all.push_back({p.x + (to - s) * t.x, p.y + (to - s) * t.y});
        }
    // (from a ring 1 px out, its corners round; never over whole light at its edge - cut there it stood as a flat band with a hard foot)
    const float edge = std::min(0.95f, 0.75f * (fam == kFamShield || fam == kFamHull ? kGlow.meter : 1.0f) * GlowNear()); // (its light at the cells' own edge)
    const float reach = std::max(2 * near, 1.6f * s2), g = GlowNear(), rho = 1, k = g * std::min(1.0f, 2 * edge / std::max(0.01f, (g1 + g2) * g));
    std::vector<V> light;
    if (const Deepened deep(*this, light); true)
        Strip(ButtonGlowRing(all, rho, 0.4f), true, Prof("halo", FHalo, {near, g1 * k, s2, g2 * k}, -rho, reach, 0, Roll(reach)), -rho, reach, fam, 0, most, 0, light);
    // (a ship's shield over its hull, two lines close together: each lights most away from the other, or both turn white; `in`: so much
    // that Cross() of its light stands at its edge in the gap between them, as between the arch's two bands)
    // (two low lines, the target list's, stand 1 px apart: both lights lie whole in that gap, and past it on each other's cells)
    const bool low = d1 - d0 < 8 * u_;
    const float in = std::min(1.0f, (low ? 0.7f : 1.0f) * Cross() / std::max(0.01f, std::min(1.0f, (g1 + g2) * k / 2)));
    if (fam == kFamShield || fam == kFamHull)
        for (V& v : light)
        {
            const float q = Clamp01((v.x * up.x + v.y * up.y - d0) / std::max(1.0f, d1 - d0));
            v.col = ScaleAlpha(v.col, in + ((low ? kGlow.lowOut : 1.0f) - in) * (fam == kFamShield ? q : 1 - q));
        }
    // (a corner's step so short that its triangle has no area, or one with no light on it: nothing to draw)
    size_t kept = 0;
    for (size_t i = 0; i + 3 <= light.size(); i += 3)
    {
        const V &a0 = light[i], &b0 = light[i + 1], &c0 = light[i + 2];
        if (((a0.col | b0.col | c0.col) >> 24) && fabsf((b0.x - a0.x) * (c0.y - a0.y) - (b0.y - a0.y) * (c0.x - a0.x)) > 1e-3f)
        {
            for (size_t j = 0; j < 3; ++j)
                light[kept + j] = light[i + j];
            kept += 3;
        }
    }
    light.resize(kept);
    if (light.empty())
        return;
    // (the row's light so far made over where it stands, what it has more behind: another count of corners leaves no vertex over)
    size_t done = 0;
    for (const std::pair<size_t, size_t>& r : w.runs)
        for (size_t i = r.first; joins && i < r.first + r.second; ++i)
            if (done < light.size())
                into[i] = light[done++];
            else
                into[i].col = 0;
    if (done < light.size())
        w.runs.push_back({into.size(), light.size() - done}), into.insert(into.end(), light.begin() + static_cast<std::ptrdiff_t>(done), light.end());
    w.x = into[w.runs[0].first].x, w.y = into[w.runs[0].first].y;
}

void Painter::CellLight(const std::vector<P>& pts, int fam, float a, std::vector<V>& into)
{
    if (!(GlowK() > 0) || pts.size() < 3 || cellLight_ == kLightNone)
        return;
    P mid, t, up;
    FrameOfCell(pts, mid, t, up);
    float d0 = 1e30f, d1 = -1e30f;
    for (const P& p : pts)
        d0 = std::min(d0, p.x * up.x + p.y * up.y), d1 = std::max(d1, p.x * up.x + p.y * up.y);
    // (its reach by the cells' own height: over its neighbours - where every cell's light adds up - it stays too little to wash their
    // picture out, as a 22 u light on each did; never under 2.5 u and 9 u: the 4 px lines of the target list have their light too)
    // (the height on a grid of 1/128 px, as ButtonGlow's depth: measured on a turned cell its last digits differ from cell to cell,
    // and each made a profile of its own)
    const float h = roundf((d1 - d0) * 128) / 128, near =std::min(6 * u_, std::max(2.5f * u_, 0.22f * h)), wide = std::min(22 * u_, std::max(9 * u_, 0.75f * h));
    const size_t n0 = into.size();
    // (a meter's wide light grows with the whole of the player's glow, not its root alone - but the low lines', two of which stand 1 px
    // apart under a name, and the arch's, whose hull would turn the throttle under it red)
    const float more = h < 8 * u_ || along_.round ? 1.0f : sqrtf(std::max(1.0f, k_.glowK));
    // (a white cell - the throttle's - lights in all three colours at once where a blue or a red one lights in one: half as strong)
    const uint32_t c = Col(fam, mid.x);
    if (0.299f * ((c >> 16) & 0xFF) + 0.587f * ((c >> 8) & 0xFF) + 0.114f * (c & 0xFF) > 0.9f * 255)
        a *= 0.5f;
    // (the arch's hull its near one alone: its wide one lies over the throttle's row under it, where the fuel's flash when low would drown)
    const float meter = fam == kFamShield || fam == kFamHull ? kGlow.meter : 1.0f, far = fam == kFamHull && along_.round ? 1.0f : meter;
    const float s2 = h < 8 * u_ ? kGlow.lowWide * u_ : wide * GlowWide(), g1 = meter * kGlow.cellNear * (h < 8 * u_ ? kGlow.lowCell : 1.0f), g2 = far * kGlow.cellWide * more;
    if (cellLight_ == kLightRow && CellsJoin())
        return RowLight(pts, t, up, d0, d1, near, g1, s2, g2, fam, a, into);
    const Deepened deep(*this, into, !(fam == kFamHull && along_.round)); // (the arch's hull's lies on the throttle's row, where a deeper red would hide the fuel's flash when low)
    // (the arch's rows) each of its two long sides: its middle along the row and half its length
    const P c0{(d0 + d1) / 2 * up.x, (d0 + d1) / 2 * up.y};
    P at[2];
    float half[2], l0 = 1e30f, r0 = -1e30f;
    for (int s = 0; s < 2; ++s)
    {
        float l = 1e30f, r = -1e30f;
        for (const P& p : pts)
            if (const float d = p.x * up.x + p.y * up.y; s ? d < d0 + 0.2f * h : d > d1 - 0.2f * h)
                l = std::min(l, p.x * t.x + p.y * t.y), r = std::max(r, p.x * t.x + p.y * t.y);
        const float m = (l + r) / 2, o = s ? -h / 2 : h / 2;
        at[s] = {c0.x + m * t.x + o * up.x, c0.y + m * t.y + o * up.y}, half[s] = (r - l) / 2, l0 = std::min(l0, l), r0 = std::max(r0, r);
    }
    for (const P& p : pts)
        l0 = std::min(l0, p.x * t.x + p.y * t.y), r0 = std::max(r0, p.x * t.x + p.y * t.y);
    const float whole = r0 - l0, least = std::min(half[0], half[1]);
    if (least < 0.15f * whole) // (a diamond, a point: no cell of a row - its light all round it)
        Halo(Hull(pts), near, 0.6f * g1, s2, 0.6f * g2, fam, a, into);
    else
    {
        // LIGHT OF A ROW OF CELLS: out of its two long sides alone, each cell's running out along the row as the next one's runs in (a box
        // of the cell's length blurred by a box: such ramps add up to one even light), so no cell whitens its neighbour's picture, the
        // dark between two cells stays dark, and the whole row's light has no knots. Past a row's end it rolls off; beside it, cellSide
        const float reach = std::max(2 * near, 1.25f * s2), k = GlowNear();
        const int row = Prof("halo", FHalo, {near, g1 * k, s2, g2 * k}, 0, reach, 0, Roll(reach));
        // (a ship's shield over its hull, two straight lines close together: each lights away from the other, or both turn white)
        const bool pair = !along_.round && !rim_, upper = fam == kFamShield, lower = fam == kFamHull;
        for (int s = 0; s < 2; ++s)
        {
            const float side = pair && ((upper && s == 1) || (lower && s == 0)) ? kGlow.cross : 1.0f;
            const P o = s ? P{-up.x, -up.y} : up, d{o.y, -o.x}; // (Strip's positive side: the left of the way)
            // (the blur's box as long as one cell with its gap, or a few of them: then the gaps leave no knots in it either)
            // (a chevron: its side is short, its step along the row nearly its whole length)
            const float w = least < 0.33f * whole ? 0.42f * whole : half[s], pitch = 1.15f * w, r = pitch > s2 ? std::max(near, 0.5f * s2) : pitch * std::max(1.0f, roundf(0.5f * s2 / pitch)), flat = fabsf(w - r), top = std::min(1.0f, w / r);
            const size_t from = into.size();
            Strip({{at[s].x - (w + r) * d.x, at[s].y - (w + r) * d.y}, {at[s].x - flat * d.x, at[s].y - flat * d.y}, {at[s].x + flat * d.x, at[s].y + flat * d.y},
                   {at[s].x + (w + r) * d.x, at[s].y + (w + r) * d.y}},
                  false, row, 0, reach, fam, 0, a * side, 0, into);
            for (size_t i = from; i < into.size(); ++i)
            {
                const float l = fabsf((into[i].x - at[s].x) * d.x + (into[i].y - at[s].y) * d.y);
                into[i].col = ScaleAlpha(into[i].col, l <= flat + 0.01f ? top : 0.0f);
            }
        }
    }
    if (const CellRim* side = rim_ ? rim_ : pat_ ? pat_->side : nullptr)
        SideLight(*side, kGlow.bandSide, into, n0);
}

void Painter::RimCell(const std::vector<std::vector<P>>& parts, const std::vector<P>& outline, int fam, std::vector<V>& into, float alpha,
                      const std::vector<float>* rimK)
{
    const CellRim& k = *rim_;
    const std::vector<P>& whole = outline.size() >= 3 ? outline : parts[0];
    if (whole.size() < 3)
        return;
    // the body: DARK and flat, as personas_r4's (arch2.py:465 paint: the lit cell's colour x the shade, no scan rows) -
    // each part one fill in the dress row's body colour (the meter's own where it has none) times the shade by the radius
    // (shadeIn at the band's inner edge to shadeOut at its outer), at the row's bodyAlpha; a house's without the raster rows,
    // which read it as a lit block (the lead's review, 5 Dec), HUD 2's own with them (CellRim::rows)
    const PatFrame f = pat_ && pat_->knockOut ? PatFrameOf(whole) : PatFrame();
    const float span = std::max(1.0f, k.rOut - k.rIn);
    // (the body's own light, CellRim::bodyLight, added in its colour unshaded as the old builder's lit part (reticle_view.cpp):
    // folded into the body's light over its strength, so the same pixels with no second fill)
    const float lift = k.bodyLight > 0 ? k.bodyLight / std::max(0.01f, Clamp01(k.bodyAlpha)) : 0.0f;
    for (const std::vector<P>& q : parts)
    {
        const size_t n0 = into.size();
        if (k.rows)
            Rows(q, fam, 0, alpha * Clamp01(k.bodyAlpha), k_.gapCells, into);
        else
            Fill(q, fam, 0, alpha * Clamp01(k.bodyAlpha), into);
        for (size_t i = n0; i < into.size(); ++i)
        {
            const float t = Clamp01((hypotf(into[i].x - k.cx, into[i].y - k.cy) - k.rIn) / span);
            const float s = std::max(0.0f, k.shadeIn + (k.shadeOut - k.shadeIn) * t) + lift;
            const uint32_t c = k.bodyRgb ? k.bodyRgb : into[i].col & 0xFFFFFF;
            auto ch = [&](int sh) { return static_cast<uint32_t>(std::min(255.0f, ((c >> sh) & 0xFF) * s + 0.5f)) << sh; };
            into[i].col = (into[i].col & 0xFF000000u) | ch(16) | ch(8) | ch(0);
        }
        if (pat_ && pat_->knockOut)
            PatKnock(into, n0, f);
    }
    CellGlow(parts, fam, alpha, into);
    // the rim inside the whole outline - the bright part (one strip: a chevron's two parts share it), its glow inward
    if (!(k.px > 0) || !(k.alpha > 0)) // (a dress row with no rim: the body alone)
        return;
    const float sc = b_ > 0 ? b_ : u_, w = std::max(1.0f, k.px * sc), s = 0.3f, gr = k.glowAlpha * k_.glowK > 0 ? std::max(0.0f, k.glowPx * sc) : 0.0f;
    const float a = std::max(-Inner(whole), -std::max(w + 3 * s, gr)), b = 3 * s;
    const int row = Prof("rim", FRim, {w, s, Clamp01(k.alpha), gr, gr > 0 ? Clamp01(k.glowAlpha * GlowNear()) : 0.0f}, a, b);
    const size_t n = whole.size();
    bool shared = rimK && rimK->size() == n;
    if (shared)
    {
        shared = false;
        for (float x : *rimK)
            shared = shared || !(x > 0);
    }
    if (parts.size() == 1 && !shared) // (convex: a closed ring)
    {
        Strip(whole, true, row, a, b, fam, Clamp01(k.white), alpha, 0, into);
        return;
    }
    float area = 0; // (open: wound so its left is the outside - CellParts' hollow line's way)
    for (size_t i = 0; i < n; ++i)
        area += whole[i].x * whole[(i + 1) % n].y - whole[(i + 1) % n].x * whole[i].y;
    if (!shared)
    {
        std::vector<P> ring = whole;
        if (area > 0)
            std::reverse(ring.begin(), ring.end());
        ring.push_back(ring[0]);
        Strip(ring, false, row, a, b, fam, Clamp01(k.white), alpha, 0, into);
        return;
    }
    // a cell locked to its neighbour (CellShape::rimK: an edge 0 is the neighbour's - one hairline between two cells, as
    // r4's, drawn by the cell on the crown's side): the rim along each run of its own edges, open
    for (size_t e0 = 0; e0 < n; ++e0)
    {
        if (!((*rimK)[e0] > 0) || (*rimK)[(e0 + n - 1) % n] > 0)
            continue;
        std::vector<P> run = {whole[e0]};
        for (size_t e = e0; (*rimK)[e % n] > 0 && run.size() <= n; ++e)
            run.push_back(whole[(e + 1) % n]);
        if (area > 0)
            std::reverse(run.begin(), run.end());
        Strip(run, false, row, a, b, fam, Clamp01(k.white), alpha, 0, into);
    }
}

void Painter::CellParts(const std::vector<std::vector<P>>& parts, const std::vector<P>& outline, int fam, bool lit, std::vector<V>& into, float alpha,
                        const std::vector<float>* rimK)
{
    if (lit && rim_ && !parts.empty()) // (a house's cell: its outline form)
    {
        RimCell(parts, outline, fam, into, alpha, rimK);
        return;
    }
    if (parts.size() == 1)
    {
        Cell(parts[0], fam, lit, into, alpha);
        return;
    }
    if (parts.empty() || outline.size() < 3)
        return;
    const float u = u_;
    if (!lit) // hollow: each part's faint fill; the 1 px line inside the whole outline (open, its left the outside)
    {
        const int pp = Period();
        for (const std::vector<P>& q : parts)
            Fill(q, fam, 0, 0.07f * alpha * ((pp - 1) + k_.gap) / pp, into);
        std::vector<P> ring = outline;
        float area = 0;
        for (size_t i = 0; i < ring.size(); ++i)
            area += ring[i].x * ring[(i + 1) % ring.size()].y - ring[(i + 1) % ring.size()].x * ring[i].y;
        if (area > 0) // (screen y down: the left of the way is the outside when the area is negative)
            std::reverse(ring.begin(), ring.end());
        ring.push_back(ring[0]); // (closed by its last edge; the start's corner not mitred)
        float a = 0;
        constexpr float b = 0.9f;
        const int row = HollowLine(outline, a, b);
        Strip(ring, false, row, a, b, fam, 0, alpha, 0, into);
        return;
    }
    // lit: each part's raster fill and glows; one flare over the whole; the lit top edge on each part
    const PatFrame f = pat_ && pat_->knockOut ? PatFrameOf(outline) : PatFrame();
    for (const std::vector<P>& q : parts)
    {
        const size_t n0 = into.size();
        Rows(q, fam, 0.14f, 0.98f * alpha, k_.gapCells, into);
        if (pat_ && pat_->knockOut)
            PatKnock(into, n0, f);
    }
    CellGlow(parts, fam, alpha, into);
}

void Painter::FrameOfCell(const std::vector<P>& pts, P& mid, P& t, P& up) const
{
    mid = {0, 0};
    for (const P& p : pts)
        mid.x += p.x / static_cast<float>(pts.size()), mid.y += p.y / static_cast<float>(pts.size());
    float tx = along_.x, ty = along_.y;
    if (along_.round) // (the tangent round the centre at the cell's middle; up away from the centre)
    {
        const float rx = mid.x - along_.x, ry = mid.y - along_.y, r = sqrtf(rx * rx + ry * ry);
        tx = r > 1e-3f ? -ry / r : 1.0f, ty = r > 1e-3f ? rx / r : 0.0f;
        if (tx < 0) // (left to right, as a straight row: the flare's profile is symmetric, the family's gradient by x)
            tx = -tx, ty = -ty;
    }
    const float n = sqrtf(tx * tx + ty * ty);
    t = n > 1e-6f ? P{tx / n, ty / n} : P{1, 0};
    up = {t.y, -t.x}; // ((1, 0): up the screen)
    if (along_.round && (mid.x - along_.x) * up.x + (mid.y - along_.y) * up.y < 0)
        up = {-up.x, -up.y};
}

void Painter::SideOf(const std::vector<P>& pts, bool top, P& a, P& b, P* upOut) const
{
    P mid, t, up;
    FrameOfCell(pts, mid, t, up);
    float d0 = 1e30f, d1 = -1e30f;
    for (const P& p : pts)
    {
        const float d = (p.x - mid.x) * up.x + (p.y - mid.y) * up.y;
        d0 = std::min(d0, d), d1 = std::max(d1, d);
    }
    const float cut = 0.25f * (d1 - d0);
    float s0 = 1e30f, s1 = -1e30f;
    for (const P& p : pts)
    {
        const float d = (p.x - mid.x) * up.x + (p.y - mid.y) * up.y, s = (p.x - mid.x) * t.x + (p.y - mid.y) * t.y;
        if (top ? d < d1 - cut : d > d0 + cut)
            continue;
        if (s < s0)
            s0 = s, a = p;
        if (s > s1)
            s1 = s, b = p;
    }
    if (upOut)
        *upOut = up;
}

void Painter::Mark(float x, float y, float s, bool hollow)
{
    const float u = u_;
    const std::vector<P> pts = {{x, y - s}, {x + s * 1.1f, y}, {x, y + s}};
    const float sa = k_.stroke * k_.strokeMin, so = 2 * u + 0.6f;
    if (hollow)
    {
        const float a = std::max(-Inner(pts), -1.2f * u - 1), b = 1;
        Strip(pts, true, Prof("band", FBand, {-1.2f * u, 0, 0.3f, 1}, a, b), a, b, kFamHostile, 0, 0.8f, 0, o_.v[kLCells]);
    }
    else
    {
        Fill(pts, kColBlack, 0, 0.55f, o_.v[kLBed]);
        Rows(pts, kFamHostile, 0.14f, 0.9f * 0.98f, k_.gapCells, o_.v[kLCells]);
        Fill(pts, kFamHostile, 0.55f, k_.markHot, o_.v[kLCells]);
        CellLight(pts, kFamHostile, 0.9f, o_.v[kLCells]);
    }
    Strip(pts, true, Prof("ramp", FRampAbs, {2 * u, so, 1}, 0, so), 0, so, kColBlack, 0, sa, 0, o_.v[kLInk]);
}

void Painter::Ink(const std::vector<P>& pts, float a)
{
    if (pts.size() < 3)
        return;
    const float u = u_, so = 2 * u + 0.6f;
    Halo(pts, 4 * u, 0.55f, 0, 0, kFamFrame, a, o_.v[kLLight]);
    Strip(pts, true, Prof("ramp", FRampAbs, {2 * u, so, 1}, 0, so), 0, so, kColBlack, 0, k_.stroke * k_.strokeMin * a, 0, o_.v[kLInk]);
    Fill(pts, kColWhite, 0, a, o_.v[kLInk]);
}

void Painter::InkLine(const std::vector<P>& pts, float w, float a)
{
    if (pts.size() < 2)
        return;
    const float u = u_, ww = std::max(1.0f, roundf(w * u * 2)) / 2, h = ww / 2;
    if (k_.glowK > 0)
    {
        const float o = h + 12 * u;
        Strip(pts, false, Prof("band", FBand, {-h, h, 4 * u, 0.55f * k_.glowK}, -o, o, Roll(12 * u), Roll(12 * u)), -o, o, kFamFrame, 0, a, 0, o_.v[kLLight], o);
    }
    {
        const float o = h + 2 * u + 0.6f;
        Strip(pts, false, Prof("ramp", FRampAbs, {h + 2 * u, o, 1}, -o, o), -o, o, kColBlack, 0, k_.stroke * k_.strokeMin * a, 0, o_.v[kLInk]);
    }
    {
        const float o = h + 0.5f;
        Strip(pts, false, Prof("ramp", FRampAbs, {h, o, 1}, -o, o), -o, o, kColWhite, 0, a, 0, o_.v[kLInk]);
    }
}

// the dark a key's word stands on, inside its outline, over the light of the keys beside it and its own: `part` (convex) of a key's shape in
// the box `b`, drawn in to 2 u from its sides
void Painter::KeyDark(std::vector<P> part, const Element& b)
{
    const float w = b.x1 - b.x0, h = b.y1 - b.y0, a = kGlow.keyGround * std::min(2.0f, k_.glowK), cx = (b.x0 + b.x1) / 2, cy = (b.y0 + b.y1) / 2;
    if (!(a > 0) || w <= 8 * u_ || h <= 8 * u_)
        return;
    for (P& p : part)
        p = {cx + (p.x - cx) * (1 - 4 * u_ / w), cy + (p.y - cy) * (1 - 4 * u_ / h)};
    Fill(part, kColBlack, 0, a, o_.v[kLBed]);
}

// a grey key sign's outline in Dark Mode ("Quieter outlines", OW 2432), of its colour's light: 3.4 : 1 against black; its letter and the
// coloured buttons of a pad keep theirs
constexpr float kQuietKey = 0.45f;
// a D-pad direction's three other arms: its outline's light, of a key's (FaceCap; its own arm lit whole over them)
constexpr float kArmDim = 0.4f;

void Painter::Signed(float h) const
{
    for (const Painter* q = this; q; q = q->up_)
        q->signs.Take(h);
}
float Painter::Chip(float x, float y, const std::wstring& s, int fam)
{
    const bool padWord = !s.empty(); // (counted for the guard, never drawn otherwise: the caller's binding decides, ChipFace)
    for (const Painter* q = this; q; q = q->up_)
        ++q->outlines, q->padWords += padWord;
    const float asked = LabelPx(), u = u_, w = KeyW(s), hh = SignH();
    Signed(hh);
    // (holo6.py cbox: top-left and bottom-right cut 4 u - in every house, never mirrored: a key chip is the controller's
    // button, not the house's form (the maintainer, OW 5 Dec 18:49: "Button shapes are entirely unrelated - keep them
    // faithful ... I need to approve each button"); a house file's "chip" outline is the tooltip's plate)
    const std::vector<P> pts = CutBox(x, y, x + w, y + hh, 4);
    const Element was = el_;
    el_ = {x, y, x + w, y + hh};
    const bool quiet = k_.edge > 0 && fam == kFamKeyGrey; // (FaceCap's)
    Fill(pts, kColBlack, 0, quiet ? 1.0f : k_.chipDim, o_.v[kLDim]);
    const int pp = Period();
    if (!quiet)
        Fill(pts, fam, 0, k_.chipFill * ((pp - 1) + k_.gap) / pp, o_.v[kLLight]); // (the raster fill at its mean)
    Neon(pts, true, -1.5f * u, 0, fam, 1.0f, quiet ? 0.0f : 0.3f, 0, quiet ? kQuietKey : 0.85f, false);
    ButtonGlow(pts, -1.5f * u, 0, fam, 1.0f, quiet ? kQuietKey : 0.85f);
    KeyDark(pts, el_);
    Word(x + w / 2, y + hh / 2, s, asked, "mm", 0.95f, fam == kFamKeyGrey ? 0 : 10 + fam);
    el_ = was;
    return w;
}

void Painter::GroupMark(float cx, float cy, int group, bool held, float tier)
{
    const float r = GroupW() / 2;
    std::vector<P> disc;
    for (int i = 0; i < 32; ++i)
        disc.push_back({cx + r * sinf(6.2831853f * i / 32), cy - r * cosf(6.2831853f * i / 32)});
    if (held)
        Fill(disc, kFamGroup, 0, 0.95f * tier, o_.v[kLInk]);
    else
        Ring(disc, 1.2f, kFamGroup, 0.55f * tier);
    Word(cx, cy, std::to_wstring(group), LabelPx(), "mm", (held ? 1.0f : 0.86f) * tier, held ? 1 : 10 + kFamGroup, nullptr, !held);
}

bool Painter::Dial(float cx, float cy, float r, float wide, float share, int fam, float mixWhite, float a, std::vector<V>& into, bool soft)
{
    if (!(share > 0) || !(r > wide) || !(wide > 0) || !Finite(cx) || !Finite(cy))
        return true;
    const int half = static_cast<int>(ceilf(r)) + 2, n = 2 * half;
    const uint64_t key = uint64_t{0x4449414C} << 32 | static_cast<uint64_t>(lroundf(4 * r)) << 16 | static_cast<uint64_t>(lroundf(16 * wide)) << 1 | (soft ? 1 : 0);
    int box[4] = {};
    if (!at_.SheetAt(key, box))
    {
        std::vector<float> cov(static_cast<size_t>(n) * n);
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x)
            {
                const float d = fabsf(hypotf(x + 0.5f - half, y + 0.5f - half) - (r - wide / 2)) - wide / 2; // (px outside the line; < 0 in it)
                cov[static_cast<size_t>(y) * n + x] = std::min(1.0f, std::max(0.0f, soft ? 1 - d / 1.5f : 0.5f - d));
            }
        if (!at_.SheetPlace(key, n, n, cov, box))
            return false;
    }
    const float h = static_cast<float>(half);
    const uint32_t c = Argb(Mix(Col(fam, cx), k_.white, mixWhite), a);
    const auto at = [&](float x, float y) { return Vx(cx + x, cy + y, c, at_.Uf(box[0] + h + x), at_.Vf(box[1] + h + y)); };
    if (share >= 1)
    {
        for (const P& p : {P{-h, -h}, P{h, -h}, P{h, h}, P{-h, -h}, P{h, h}, P{-h, h}})
            into.push_back(at(p.x, p.y));
        return true;
    }
    // (the square cut like a pie: from its middle, over the corners the hand has passed)
    const float turn = 6.2831853f * share, sn = sinf(turn), cs = -cosf(turn), k = h / std::max(fabsf(sn), fabsf(cs));
    const P corners[4] = {{h, -h}, {h, h}, {-h, h}, {-h, -h}};
    P was{0, -h};
    const auto to = [&](P p) { into.push_back(at(0, 0)), into.push_back(at(was.x, was.y)), into.push_back(at(p.x, p.y)), was = p; };
    for (int i = 0; i < 4 && share > 0.125f + 0.25f * i; ++i)
        to(corners[i]);
    to({k * sn, k * cs});
    return true;
}

float Painter::Face(float x, float y, const ButtonFace& f, bool draw)
{
    if (draw)
        Signed(SignH());
    return FaceAt(x, y, f, SignH(), LabelPx(), draw);
}

float Painter::FaceAt(float x, float y, const ButtonFace& f, float hh, float asked, bool draw)
{
    for (const Painter* q = this; q && draw; q = q->up_)
        ++q->outlines;
    const float u = u_, gap = 4 * u;
    float at = x;
    for (int i = 0; i < f.n; ++i)
    {
        const ButtonRow& r = f.cap[i];
        const std::wstring& s = f.word[i];
        if (draw && r.set == kSetKeys) // (a keycap, a mouse button's too: the guard's, padWords)
            for (const Painter* q = this; q; q = q->up_)
                ++q->padWords;
        const bool word = r.mark == kMarkWord && !s.empty();
        // (a fixed chip - FixedWidth, h2_buttons.h: an extra button's - keeps its row's width; its word is set smaller until it fits,
        // never under half the asked size, and never moves the chip's neighbours: OW 1984-1986)
        const bool fixed = word && FixedWidth(r);
        float wa = asked;
        while (fixed && wa > 0.5f * asked && Width(s, Px(wa)) + 8 * u > hh * r.wh)
            wa *= 0.94f;
        const float px = Px(wa);
        const float ww = word ? Width(s, px) : 0;
        // (no measured outline: Chip's box round the word; a keycap as wide as its word and Chip's padding, no narrower than
        // it is tall - the maintainer, 6 Dec: "The spacebar is too wide (it should be only wide enough for the word
        // itself)"; else the measured w / h at the chip's height)
        // (a drawn outline with its name - a trigger, a bumper, a mouse button: from its own width or its word's, the wider,
        // then as wide as its name needs below - compact, the maintainer, 6 Dec)
        float w = fixed                                                 ? hh * r.wh
                  : r.form == kFormNone                                 ? ww + 16 * u
                  : r.form == kFormKeycap && word                       ? std::max(hh, ww + 16 * u)
                  : word && (r.form == kFormPoly || r.form == kFormStadium) ? std::max(hh * r.wh, ww + 8 * u)
                                                                        : hh * r.wh;
        const float w0 = w;
        // (where the word stands: a measured outline takes it where its letters' ink clears the outline - not always the
        // box's middle: a trigger's notch, a slant; FaceWord. Its name inside, as preferred (6 Dec): an outline too narrow
        // for it widens, a step at a time up to twice, before the word stands beside it. Judged at the box's top 0, so the
        // measure and the paint agree)
        // First the width where its ink stands on the inside's middle (a quarter pixel's leeway), then any width where it fits
        float wx = w / 2;
        bool inside = r.form == kFormNone || !word;
        if (fixed) // (inside at its own width: no widening step, never beside)
            FaceWord(r, w, hh, 0, s, px, wx, nullptr), inside = true;
        for (int pass = 0; pass < 2 && !inside; ++pass)
        {
            w = w0;
            for (int k = 0; !inside && k < 7; ++k, w *= 1.12f)
            {
                float off = 0;
                if (FaceWord(r, w, hh, 0, s, px, wx, &off) && (pass == 1 || off <= 0.25f * scene_.base.s)) // (the base's quarter px x s)
                {
                    inside = true;
                    break;
                }
            }
        }
        if (!inside)
            w = w0;        // (the chip moved by Word's rounding of the pen and the line - under half a pixel each way - so the ink stands where
        // it was centred, not half a pixel off: the gaps equal to the pixel)
        const float atWas = at, yWas = y;
        if (draw && word && inside)
        {
            const float lh = LineHeight(px), wxAt = at + (r.form == kFormNone ? FaceWordX(s, px, w) : wx), wyAt = y + FaceWordY(s, px, hh);
            at += roundf(wxAt - ww / 2) - (wxAt - ww / 2), y += roundf(wyAt - lh / 2) - (wyAt - lh / 2);
        }
        else if (draw && !word) // (a mark - the DualSense's, a D-pad's arm: its middle on a pixel's, its edges' blur alike)
        {
            const float mx = at + w / 2, my = y + hh / 2;
            at += floorf(mx) + 0.5f - mx, y += floorf(my) + 0.5f - my;
        }
        if (draw)
        {
            const CapBox box{at, y, w, hh, wx, inside, wa};
            if (const uint32_t rgb = k_.faceColours != 0 ? ButtonRgb(r) : 0) // (its maker's colour in the key grey's place)
            {
                Look own = k_;
                own.fam[kFamKeyGrey][0] = rgb, own.fam[kFamKeyGrey][1] = Mix(rgb, 0xFFFFFF, 0.12f); // (holo_panel.cpp Lighter)
                Painter q = With(own);
                q.FaceCap(r, s, box, 10 + kFamKeyGrey);
                if (!q.ok)
                    ok = false, why = q.why;
            }
            else
                FaceCap(r, s, box, 0);
        }
        at = atWas, y = yWas;
        at += w + (inside ? 0 : gap + ww) + (i + 1 < f.n ? gap : 0);
    }
    return at - x;
}

void Painter::FaceCap(const ButtonRow& r, const std::wstring& s, const CapBox& b, int tone)
{
    const float at = b.x, y = b.y, w = b.w, hh = b.h, u = u_, px = Px(b.asked);
    const std::vector<P> pts = r.form == kFormNone ? CutBox(at, y, at + w, y + hh, 4) : ButtonOutline(r, at, y, w, hh, 3);
    const Element was = el_;
    el_ = {at, y, at + w, y + hh};
    const int pp = Period();
    const bool quiet = k_.edge > 0 && tone == 0; // (a key without a colour of its maker's: Face; its letter keeps its light)
    // (A D-PAD DIRECTION, one rule for every family's own D-pad - the maintainer, OW 2573 "MUST always appear as their
    // appropriate icon", OW 2580 "all dpads include dimmed arms of their respective dpad look": the whole D-pad as the vendor
    // makes it - a cross, the Deck's one piece, the DualSense's four keys - its outline's neon and glow at kArmDim of a key's, no
    // core, and the direction's own arm or key lit whole over it, so each of the four reads as its own at the smallest prompt,
    // Small at 1280 x 800: the full neon lit the whole cross as brightly as the arm, the four alike)
    const bool arm = r.mark == kMarkArmLit || r.mark == kMarkKeyLit;
    const float ring = (quiet ? kQuietKey : 0.85f) * (arm ? kArmDim : 1.0f), core = quiet || arm ? 0.0f : 0.3f;
    std::vector<std::vector<P>> shapes; // (what is filled and stroked: the outline, or the DualSense's keys each)
    float kx[4] = {}, ky[4] = {}, kw[4] = {}, kh[4] = {};
    if (r.form == kFormKeys)
    {
        buttons::PsKeyBoxesIn(at, y, w, hh, kx, ky, kw, kh);
        for (int d = 0; d < 4; ++d)
            shapes.push_back(ButtonOutline(buttons::kPsKeys[d], kx[d], ky[d], kw[d], kh[d], 3));
    }
    else
        shapes.push_back(pts);
    for (const std::vector<P>& shape : shapes)
        for (const std::vector<P>& part : ButtonParts(shape))
        {
            Fill(part, kColBlack, 0, quiet ? 1.0f : k_.chipDim, o_.v[kLDim]);
            if (!quiet)
                Fill(part, kFamKeyGrey, 0, k_.chipFill * ((pp - 1) + k_.gap) / pp, o_.v[kLLight]); // (Chip's raster fill at its mean)
            if (r.mark == kMarkWord && !s.empty()) // (a mark's own lines are light, under it)
                KeyDark(part, el_);
        }
    const float cx = at + w / 2, cy = y + hh / 2, m = std::min(w, hh); // (a mark's square)
    std::vector<P> dish;
    if (r.form == kFormCross && r.dish > 1) // (the Xbox D-pad's dish behind the cross)
    {
        const float rr = std::min(w, hh) / 2;
        for (int k = 0; k < 32; ++k)
            dish.push_back({cx + rr * cosf(k * 6.2831853f / 32), cy + rr * sinf(k * 6.2831853f / 32)});
    }
    if (r.form == kFormNone) // (today's chip: Chip's neon)
    {
        Neon(pts, true, -1.5f * u, 0, kFamKeyGrey, 1.0f, core, 0, ring, false);
        ButtonGlow(pts, -1.5f * u, 0, kFamKeyGrey, 1.0f, ring);
    }
    else
    {
        // Chip's neon split: the band, core and dark under along the true outline (an open path: a concave
        // outline keeps each edge's side), its glow on the convex hull grown 1 px round (with the dish: the dish's)
        for (const std::vector<P>& shape : shapes)
            Neon(ButtonPath(shape), false, -1.5f * u, 0, kFamKeyGrey, 1.0f, core, 0, ring, false);
        std::vector<P> all = pts;
        all.insert(all.end(), dish.begin(), dish.end());
        ButtonGlow(all, -1.5f * u, 0, kFamKeyGrey, 1.0f, ring);
    }
    if (!dish.empty())
        dish.push_back(dish.front()), Line(dish, 1.0f, kFamKeyGrey, 0.4f, 0, 0.5f);
    const float lw = std::max(1.0f, 0.07f * m) / u; // (glyphs.cpp's 0.07 stroke, in u)
    // (a mark a few px across takes no glow of its own: a 36 u glow folds over itself in it; the chip's lights it)
    auto mark = [&](std::initializer_list<P> q, bool closed) {
        std::vector<P> v;
        for (const P& k : q)
            v.push_back({cx + (k.x - 0.5f) * m, cy + (k.y - 0.5f) * m});
        if (closed)
            v.push_back(v.front());
        Line(v, lw, kFamKeyGrey, 0.9f, 0, 0.5f);
    };
    switch (r.mark)
    {
    case kMarkPsCross: mark({{0.29f, 0.29f}, {0.71f, 0.71f}}, false), mark({{0.29f, 0.71f}, {0.71f, 0.29f}}, false); break;
    case kMarkPsCircle:
    {
        std::vector<P> v;
        // (32 pieces, the seam at the top left: its join's weight split between the two axes - 6 Dec, the gaps)
        for (int k = 0; k <= 32; ++k)
        {
            const float a = (k / 32.0f + 0.375f) * 6.2831853f;
            v.push_back({cx + 0.21f * m * cosf(a), cy + 0.21f * m * sinf(a)});
        }
        Line(v, lw, kFamKeyGrey, 0.9f, 0, 0.5f);
        break;
    }
    case kMarkPsSquare: mark({{0.29f, 0.29f}, {0.71f, 0.29f}, {0.71f, 0.71f}, {0.29f, 0.71f}}, true); break;
    case kMarkPsTriangle: // (its height 0.39 as glyphs.cpp's, centred on the cap: the gaps above and below alike, 6 Dec)
        mark({{0.5f, 0.29f}, {0.72f, 0.68f}, {0.28f, 0.68f}}, true);
        break;
    case kMarkMenu:
        for (float dy : {-0.18f, 0.0f, 0.18f})
            mark({{0.3f, 0.5f + dy}, {0.7f, 0.5f + dy}}, false);
        break;
    case kMarkView:
        mark({{0.28f, 0.4f}, {0.58f, 0.4f}, {0.58f, 0.68f}, {0.28f, 0.68f}}, true);
        mark({{0.42f, 0.3f}, {0.72f, 0.3f}, {0.72f, 0.58f}, {0.42f, 0.58f}}, true);
        break;
    case kMarkPlus: mark({{0.3f, 0.5f}, {0.7f, 0.5f}}, false), mark({{0.5f, 0.3f}, {0.5f, 0.7f}}, false); break;
    case kMarkMinus: mark({{0.3f, 0.5f}, {0.7f, 0.5f}}, false); break;
    // (the lit arm near white and opaque: at 1x the half-white arm read as the plain cross - unit 11, 9 Dec)
    case kMarkArmLit: Fill(ButtonArm(r, at, y, w, hh), kFamKeyGrey, 0.95f, 1.0f, o_.v[kLLight]); break;
    case kMarkKeyLit: // (the direction's key lit whole as an arm is; the other three dim, each its embossed arrow)
        for (int d = 0; d < 4 && r.form == kFormKeys; ++d)
        {
            if (d == (r.lit & 3))
            {
                for (const std::vector<P>& part : ButtonParts(shapes[static_cast<size_t>(d)]))
                    Fill(part, kFamKeyGrey, 0.95f, 1.0f, o_.v[kLLight]);
                continue;
            }
            const P* t = buttons::kPsArrow[d];
            std::vector<P> v;
            for (int k = 0; k < 3; ++k)
                v.push_back({kx[d] + t[k].x * kw[d], ky[d] + t[k].y * kh[d]});
            v.push_back(v.front());
            Line(v, std::max(1.0f, 0.07f * std::min(kw[d], kh[d])) / u, kFamKeyGrey, 0.9f * kArmDim, 0, 0.5f);
        }
        break;
    default: break;
    }
    if (r.mark == kMarkWord && !s.empty()) // (its ink centred: FaceWord across, FaceWordY down; today's chip's box: FaceWordX)
    {
        const float wy = y + FaceWordY(s, px, hh);
        if (!b.inside)
            Word(at + w + 4 * u, wy, s, b.asked, "lm", 0.95f, tone);
        else
            Word(at + (r.form == kFormNone ? FaceWordX(s, px, w) : b.wx), wy, s, b.asked, "mm", 0.95f, tone);
    }
    el_ = was;
}

bool Painter::FaceWord(const ButtonRow& r, float w, float hh, float, const std::wstring& s, float px, float& wx, float* off)
{
    if (off)
        *off = 0;
    wx = w / 2;
    // the letters' ink (its real rows and columns, not the line's or the advance's box) centred on the cap: its rows on the
    // cap's half height (Face sets the line so), its columns on the outline's inside across those rows (ButtonInsideMid: a
    // trigger's hollow, a bumper's taper) - the gaps to the edges equal as far as the shape allows (the maintainer, 6 Dec:
    // "See to it that text inside buttons is spaced equally from edges as much as possible"); `wx` the advance's middle
    // (Word's "mm" x). Half a pixel either way: Word rounds the pen
    float it = 0, ib = 0, il = 0, ir = 0;
    const float ww = Width(s, px);
    if (!InkRows(s, px, it, ib) || !InkCols(s, px, il, ir))
        return false;
    const float ih = ib - it, iy0 = (hh - ih) / 2, ink = (il + ir) / 2 - ww / 2; // (the ink's middle from the advance's)
    // (the shape's sums in the one base's px - in flight; else s 1, the screen's: h2_onebase.h - so a word placed inside at
    // 1080 is placed so at every size: their eighths of a pixel and the pixel's margin the base's, then x s)
    const float b = scene_.base.s;
    const float mid = b * ButtonInsideMid(r, w / b, hh / b, iy0 / b, (iy0 + ih) / b, 1.5f * u_ / b), want = std::max(0.0f, mid - ink); // (Neon's band)
    // (clear of the outline by the neon's band, 1.5 u inside it, and a pixel more: its blurred edge and the white core)
    float wb = 0;
    const bool in = ButtonWordPlace(r, w / b, hh / b, ww / b, (il - ww / 2) / b - 0.5f, (ir - ww / 2) / b + 0.5f, iy0 / b, (iy0 + ih) / b, 1.5f * u_ / b + 1, wb, want / b);
    wx = b * wb;
    if (off) // (how far the fit moved it off the inside's middle)
        *off = std::fabs(wx - want);
    // (whether it stands inside is the base's to say, one answer at every size; where, the ink's this screen's pens leave - its own fit in the
    // outline, or the base ink's middle where that leaves it no margin)
    if (float dl = 0, dr = 0; b != 1 && InkCols(s, px, dl, dr, true))
    {
        const float at = wx + (il + ir - dl - dr) / 2;
        wx = in && ButtonWordPlace(r, w / b, hh / b, ww / b, (dl - ww / 2) / b - 0.5f, (dr - ww / 2) / b + 0.5f, iy0 / b, (iy0 + ih) / b, 1.5f * u_ / b + 1, wb, at / b) ? b * wb : at;
    }
    return in;
}

float Painter::FaceWordY(const std::wstring& s, float px, float hh)
{
    // (Word's "mm" y for the ink's rows centred on a cap hh px tall from its top: Word sets its line's top at
    // roundf(y - the line's height / 2); the ink's rows from that top InkRows')
    float it = 0, ib = 0;
    if (!InkRows(s, px, it, ib))
        return hh / 2;
    return (hh - (ib - it)) / 2 - it + LineHeight(px) / 2;
}

float Painter::FaceWordX(const std::wstring& s, float px, float w)
{
    // (Word's "mm" x for the ink's columns centred across a box w px wide from its left)
    float il = 0, ir = 0;
    if (!InkCols(s, px, il, ir, true))
        return w / 2;
    return w / 2 - ((il + ir) / 2 - Width(s, px) / 2);
}

bool Painter::PadMark(float cx, float cy, float span, int family, float w, int fam, float a)
{
    const ButtonRow* r = PadButton(family, buttons::kDU);
    if (!r || r->form == kFormNone)
        return false;
    // each outline stroked glow-less, the glow Line's on the convex hull of them all (Face's split: a glow reaching ~36 u
    // folds over itself in a corner rounded 1 px)
    std::vector<P> all;
    auto line = [&](std::vector<P> v) {
        if (v.size() < 3)
            return;
        all.insert(all.end(), v.begin(), v.end());
        v.push_back(v.front());
        Line(v, w, fam, a, 0, 0.5f);
    };
    if (r->form == kFormCross) // (one piece; the Xbox's on its dish)
    {
        const float box = span * (r->dish > 1 ? r->dish : 1);
        line(ButtonOutline(*r, cx - box / 2, cy - box / 2, box, box, 3));
        if (r->dish > 1)
        {
            std::vector<P> dish;
            for (int k = 0; k < 32; ++k)
                dish.push_back({cx + box / 2 * cosf(k * 6.2831853f / 32), cy + box / 2 * sinf(k * 6.2831853f / 32)});
            line(dish);
        }
    }
    else if (r->mark == kMarkKeyLit) // (the DualSense: four keys, research.md section 11's layout)
    {
        float bx[4], by[4], bw[4], bh[4];
        buttons::PsKeyBoxes(cx, cy, span, bx, by, bw, bh);
        for (int d = 0; d < 4; ++d)
            line(ButtonOutline(buttons::kPsKeys[d], bx[d], by[d], bw[d], bh[d], 3));
    }
    else
        line(ButtonOutline(*r, cx - span / 2, cy - span / 2, span, span, 3)); // (the Deck's: its traced outline)
    const float ww = std::max(1.0f, roundf(w * u_ * 2)) / 2; // (Line's width)
    if (all.size() >= 3)
        ButtonGlow(all, -ww / 2, ww / 2, fam, a, 0.9f);
    return true;
}

float Painter::Status(float x, float y, const std::wstring& s, float asked, bool right, float above, int fam)
{
    const float px = Px(asked), u = u_, w = Width(s, px), xa = right ? x - w : x;
    const float x0 = xa - kStatusOver * u, x1 = xa + w + kStatusOver * u;
    const float ww = StatusLine(), o = ww / 2 + 1.5f;
    // its two lines as far from the word's ink as each other (the maintainer, 4 Dec 20:47: "The lines above and below
    // HOSTILE need to sit at an equal distance to it"): the inner edge of each `gap` whole pixels from the ink of a flat
    // capital (H: its cap top and its baseline, as the face rasterised them - a round letter's overshoot, O or S, not
    // counted; Word places the line's top at roundf(y)), so every house and size measures the same gap above as below;
    // with ink standing above (`above`), both gaps shrink together so the upper line never stands nearer to that ink
    float it = 0, ib = 0;
    if (InkRows(L"H", px, it, ib))
    {
        const float top = roundf(y), cap = top + it, foot = top + ib;
        float gap = StatusGap();
        if (std::isfinite(above))
            gap = std::max(1.0f, std::min(gap, floorf((cap - above - ww) / 2)));
        const int row = Prof("band", FBand, {-ww / 2, ww / 2, 0.3f, 0.9f}, -o, o);
        for (float yy : {cap - gap - ww / 2, foot + gap + ww / 2})
        {
            Strip({{x0, yy}, {x1, yy}}, false, row, -o, o, fam, 0, Quiet(1), 0, o_.v[kLLight]);
            if (!(k_.edge > 0))
                LineGlow({{x0, yy}, {x1, yy}}, false, -ww / 2, ww / 2, fam, 1, o_.v[kLLight], 1, false);
        }
    }
    Word(xa, y, s, asked, "la", 1.0f, fam == kColTint || fam < 0 ? 2 : 10 + fam);
    return w + 14 * u;
}

Painter::TypeAt Painter::TypeFor(float asked)
{    // (every voice with a house's type; the base look stays the locked r10 picture, Body in every role but the slant: its
    // Italic roles draw the base face slanted - the maintainer, 4 Dec 20:50 "Keep Italic" - the host's FontSource::voice
    // for type "" and kItalic; its other BASE rows of tools\bench\type_scheme.tsv wait for his word)
    const float k = k_.type[0] ? at_.TypeScale(src_, k_.type) : 1.0f;
    // (a role with its own smallest, SetLeast: the size asked is the floor after the house's scale where it is under the text floor)
    const int em = TypeEm(Px(asked), k, least_ > 0 ? std::min(TypeFloorPx(), Px(asked)) : TypeFloorPx()), fine = arc_.on && em < kArcFine ? 2 : 1;
    const bool fineCut = k_.type[0] && voice_ == kQuiet && kCapOfEm * Px(asked) < kSmallLabelCap; // (SMALL LABELS)
    return {at_.FontAt(fine * em, fine * std::max(1, static_cast<int>(lroundf(k_.strokeU * u_))), src_, k_.type,
                       !fineCut && (k_.type[0] || voice_ == kItalic) ? voice_ : static_cast<int>(kBody)),
            1.0f / fine, fineCut ? kSmallLabelLight : 1.0f};
}

float Painter::PenScale() const
{
    const SceneType& st = scene_;
    return st.flight && !arc_.on && !k_.type[0] ? st.base.s : 0.0f;
}

Painter::TypeAt Painter::FloorType(float asked, float s)
{
    // (TypeFor's at the base: the size asked and the floors over s, the stroke of the base's unit - every one of them this
    // screen's = the base's x s, so this is the face 1920x1080 draws; the bench's contenders B / B', pick 3 / 4, the base's size
    // made the table's, PenBaseEm, the stroke the base's own)
    // (the base's sizes free of the float noise of x s and back: a base 17.5 stays 17.5, never 17.4999 rounded down on one
    // screen and up on another)
    const auto base = [&](float v) { return OneBase{s}.Of(v); };
    const float px = base(Px(asked)), floorPx = base(TypeFloorPx());
    const int em = TypeEm(px, 1.0f, least_ > 0 ? std::min(floorPx, px) : floorPx), e = PenBaseEm(scene_, em);
    return {at_.FontAt(e, std::max(1, static_cast<int>(lroundf(base(k_.strokeU * u_)))), src_, k_.type, voice_ == kItalic ? voice_ : static_cast<int>(kBody)), 1.0f};
}

// the face a word of the base's face `base` is drawn with on a screen s times the base: its stroke x s and its em x s, whole px - but where
// that face's letters, wider there than the base's x s (GDI fits each em's letters to whole px: Agency FB's are as wide at 18 as at 21), run
// together in the base's word, a twentieth smaller at most (a tenth where they still do in every such face): the largest whose neighbours stand
// apart (Apart), else the one with the fewest that touch. The word keeps its width, so nothing beside it moves
Atlas::Font* Painter::DrawnFace(const Atlas::Font& base, float s)
{
    const int px = std::max(1, static_cast<int>(lroundf(base.px * s))), stroke = std::max(1, static_cast<int>(lroundf(base.stroke * s)));
    const int voice = voice_ == kItalic ? voice_ : static_cast<int>(kBody), track = PenTrack(scene_, base.px);
    const auto face = [&](int em) { return at_.FontAt(em, stroke, src_, k_.type, voice); };
    if (s == 1 || voice == kItalic) // (the base's own; a slanted letter leans over the next)
        return face(px);
    for (const Atlas::Font::DrawnAt& d : base.drawn)
        if (d.s == s && d.track == track)
            return face(d.px);
    int best = px;
    float least = 2;
    const int step = px - std::max(1, static_cast<int>(lroundf(px / 20.0f))), last = px - std::max(1, static_cast<int>(lroundf(px / 10.0f)));
    for (int em = px; em >= std::max(kApartFloor, least > kTouchBad ? last : step); --em)
    {
        const Atlas::Font* const f = face(em);
        if (!f)
            continue;
        const Neighbours n = Apart(base, *f, s, track);
        if (n.touch < least)
            least = n.touch, best = em;
        if (n.touch <= kTouchMost && (em < step || n.gap >= std::max(1.0f, em * kGapOfEm)))
        {
            best = em;
            break;
        }
    }
    base.drawn.push_back({s, track, best});
    return face(best);
}

// how the letters of a sentence stand in the face `drawn` in the base's word: the px between two neighbours' ink, the mean of them all, and
// the share of them with none. Read from the two faces' own rasters, a row against its own and the next one up and down
Painter::Neighbours Painter::Apart(const Atlas::Font& base, const Atlas::Font& drawn, float s, int track)
{
    struct Ink
    {
        int top = 0;
        std::vector<std::pair<int, int>> rows; // (from its pen; an empty row: first past last)
    };
    const auto inkOf = [&](const Atlas::Glyph& o) {
        Ink k;
        if (o.src < 0)
            return k;
        const render::RasterGlyph& g = drawn.raster.glyphs[static_cast<size_t>(o.src)];
        k.top = g.g.oy;
        for (int r = 0; r < g.g.h; ++r)
        {
            const uint8_t* const row = &drawn.raster.coverage[static_cast<size_t>(g.y + r) * drawn.raster.texW + g.x];
            int a = 0, b = g.g.w - 1;
            while (a <= b && row[a] < kInkSeen)
                ++a;
            while (b >= a && row[b] < kInkSeen)
                --b;
            k.rows.push_back({g.g.ox + a, g.g.ox + b});
        }
        return k;
    };
    PenWalk walk{s, static_cast<float>(track)};
    Ink was;
    int at = 0, n = 0, touch = 0;
    float all = 0;
    for (const wchar_t c : std::wstring(L"the quick brown fox jumps over a lazy dog thrown past matters of its first troops"))
    {
        const Atlas::Glyph& g = drawn.flat[drawn.Letter(c)];
        const int x = walk.Put(LetterOf(drawn, g, c, base.flat[base.Letter(c)].advance));
        Ink now = inkOf(g);
        int gap = 1 << 20;
        for (size_t i = 0; i < was.rows.size(); ++i)
            for (int d = -1; d <= 1; ++d)
            {
                const int j = was.top + static_cast<int>(i) + d - now.top;
                if (j >= 0 && j < static_cast<int>(now.rows.size()) && was.rows[i].first <= was.rows[i].second && now.rows[static_cast<size_t>(j)].first <= now.rows[static_cast<size_t>(j)].second)
                    gap = std::min(gap, x + now.rows[static_cast<size_t>(j)].first - at - was.rows[i].second - 1);
            }
        if (gap < 1 << 20)
            ++n, all += static_cast<float>(gap), touch += gap <= 0 ? 1 : 0;
        was = std::move(now), at = x;
    }
    return n ? Neighbours{all / static_cast<float>(n), static_cast<float>(touch) / static_cast<float>(n)} : Neighbours{1e9f, 0};
}

PenLetter Painter::LetterOf(const Atlas::Font& drawn, const Atlas::Glyph& g, wchar_t c, int baseAdvance)
{
    const bool digit = c >= L'0' && c <= L'9';
    const int pad = drawn.stroke + 1; // (the glyph's box round its ink: Atlas::FontAt)
    return {digit ? drawn.digitAdvance : g.advance, baseAdvance, g.w > 0 ? g.ox + pad : 0, g.w > 0 ? g.ox + g.w - pad : 0, digit};
}

bool Painter::InkRows(const std::wstring& s, float asked, float& top, float& bottom, bool drawn)
{
    // (the one base: the base face's rows x s, PenScale; `drawn`: those of the face Word draws it with, the screen's own whole px)
    const float sc = PenScale();
    TypeAt ty = sc > 0 ? FloorType(asked, sc) : TypeFor(asked);
    if (sc > 0)
        ty.k = sc;
    if (sc > 0 && drawn && ty.f)
        if (Atlas::Font* d = DrawnFace(*ty.f, sc))
            ty.f = d, ty.k = 1;
    Atlas::Font* const f = ty.f;
    if (!f)
        return false;
    bool any = false;
    const Atlas::Run run = at_.RunOf(*f, s, src_);
    for (size_t i = 0; i < s.size(); ++i)
    {
        const Atlas::Glyph& o = f->flat[run[i]];
        if (o.src < 0 || o.w <= 0)
            continue;
        // (the rows the eye sees: coverage at half or more - a round letter's faint overshoot row is no ink to measure from)
        const render::RasterGlyph& rg = f->raster.glyphs[static_cast<size_t>(o.src)];
        const render::Glyph& g = rg.g;
        int first = -1, last = -1;
        for (int r = 0; r < g.h; ++r)
        {
            const int yy = rg.y + r;
            bool seen = false;
            for (int xx = rg.x; xx < rg.x + g.w && !seen && yy >= 0 && yy < f->raster.texH && xx >= 0 && xx < f->raster.texW; ++xx)
                seen = f->raster.coverage[static_cast<size_t>(yy) * f->raster.texW + xx] >= 128;
            if (seen)
                first = first < 0 ? r : first, last = r;
        }
        if (first < 0)
            continue;
        const float t = ty.k * static_cast<float>(g.oy + first), b = ty.k * static_cast<float>(g.oy + last + 1);
        top = any ? std::min(top, t) : t, bottom = any ? std::max(bottom, b) : b, any = true;
    }
    return any;
}

bool Painter::InkCols(const std::wstring& s, float asked, float& left, float& right, bool drawn)
{
    // (the one base: the base face's columns x s, each from its letter's pen by Word's rule, PenWalk: `drawn` this screen's, else the base's x s)
    const float sc = PenScale();
    TypeAt ty = sc > 0 ? FloorType(asked, sc) : TypeFor(asked);
    if (sc > 0)
        ty.k = sc;
    Atlas::Font* const f = ty.f;
    if (!f)
        return false;
    drawn = drawn && sc > 0;
    Atlas::Font* const made = drawn ? DrawnFace(*f, sc) : nullptr;
    Atlas::Font& d = made ? *made : *f; // (the face whose pens they are)
    const Atlas::Run run = at_.RunOf(*f, s, src_), pens = at_.RunOf(d, s, src_);
    PenWalk walk{drawn ? sc : 1.0f, sc > 0 ? static_cast<float>(PenTrack(scene_, f->px)) : 0.0f};
    bool any = false;
    for (size_t i = 0; i < s.size(); ++i)
    {
        const wchar_t c = s[i];
        const Atlas::Glyph &o = f->flat[run[i]], &g1 = d.flat[pens[i]];
        // (Word's pen: a digit centred in the tabular advance)
        const bool digit = c >= L'0' && c <= L'9';
        const PenLetter let = LetterOf(d, g1, c, digit ? f->digitAdvance : o.advance);
        const float gx = (drawn ? 1.0f : ty.k) * (static_cast<float>(walk.Put(let)) + (digit ? roundf(static_cast<float>(let.own - g1.advance) / 2) : 0.0f));
        if (o.src < 0 || o.w <= 0)
            continue;
        const render::RasterGlyph& rg = f->raster.glyphs[static_cast<size_t>(o.src)];
        const render::Glyph& g = rg.g;
        int first = -1, last = -1;
        for (int col = 0; col < g.w; ++col)
        {
            const int xx = rg.x + col;
            bool seen = false;
            for (int yy = rg.y; yy < rg.y + g.h && !seen && xx >= 0 && xx < f->raster.texW && yy >= 0 && yy < f->raster.texH; ++yy)
                seen = f->raster.coverage[static_cast<size_t>(yy) * f->raster.texW + xx] >= 128;
            if (seen)
                first = first < 0 ? col : first, last = col;
        }
        if (first < 0)
            continue;
        const float l = gx + ty.k * static_cast<float>(g.ox + first), r = gx + ty.k * static_cast<float>(g.ox + last + 1);
        left = any ? std::min(left, l) : l, right = any ? std::max(right, r) : r, any = true;
    }
    return any;
}

float Painter::Width(const std::wstring& s, float asked)
{
    const TypeAt ty = TypeFor(asked);
    if (!ty.f)
    {
        Fail("font: the source could not make " + std::to_string(lroundf(Px(asked))) + " px");
        return 0;
    }
    if (const float sc = PenScale(); sc > 0) // (the one base: the base's width x s)
        if (const TypeAt fl = FloorType(asked, sc); fl.f)
        {
            float wf = 0;
            const Atlas::Run run = at_.RunOf(*fl.f, s, src_);
            for (size_t i = 0; i < s.size(); ++i)
                wf += static_cast<float>(at_.Advance(*fl.f, s[i], run[i]));
            if (!s.empty()) // (B / B': the base's px between letters, Word's)
                wf += static_cast<float>(PenTrack(scene_, fl.f->px) * static_cast<int>(s.size() - 1));
            return wf * sc;
        }
    float w = 0;
    const Atlas::Run run = at_.RunOf(*ty.f, s, src_);
    for (size_t i = 0; i < s.size(); ++i)
        w += static_cast<float>(at_.Advance(*ty.f, s[i], run[i]));
    return w * ty.k;
}

float Painter::WidthKept(int id, float asked, float (*make)(Painter&, float))
{
    const TypeAt ty = TypeFor(asked);
    const float sc = PenScale();
    const Atlas::Font* const base = sc > 0 ? FloorType(asked, sc).f : nullptr;
    const Atlas::WidthOf at{ty.f, base, base ? sc : ty.k, base ? PenTrack(scene_, base->px) : 0, id, 0};
    for (const Atlas::WidthOf& o : at_.widths)
        if (o.f == at.f && o.base == at.base && o.k == at.k && o.track == at.track && o.id == at.id)
            return o.w;
    const float w = make(*this, asked);
    if (at.f && w > 0) // (no face: said by Width, asked again)
        at_.widths.push_back(at), at_.widths.back().w = w;
    return w;
}

void Painter::Ready(const std::wstring& s, float asked)
{
    Atlas::Font* f = TypeFor(asked).f;
    if (const float sc = PenScale(); sc > 0) // (the one base: the face its widths are read from is made too, no letter of it - Width; the letters in the face Word draws them in, a px off the other where the two round apart)
        if (const TypeAt fl = FloorType(asked, sc); fl.f)
            if (Atlas::Font* d = DrawnFace(*fl.f, sc))
                f = d;
    if (!f)
        return;
    const Atlas::Run run = at_.RunOf(*f, s, src_);
    for (size_t i = 0; i < s.size(); ++i)
        at_.Use(*f, run[i]);
}

float Painter::LineHeight(float asked)
{
    if (const float sc = PenScale(); sc > 0) // (the one base: the base face's line x s)
        if (const TypeAt fl = FloorType(asked, sc); fl.f)
            return sc * static_cast<float>(fl.f->lineHeight);
    const TypeAt ty = TypeFor(asked);
    return ty.f ? ty.k * static_cast<float>(ty.f->lineHeight) : Px(asked) * 1.2f;
}

std::wstring Painter::Fit(const std::wstring& s, float px, float room)
{
    // (compared in the one base's px, h2_onebase.h: a word that fits at 1080 fits at every screen, never cut by x s noise)
    const OneBase& o = Base();
    const float in = o.Of(room);
    if (o.Of(Width(s, px)) <= in)
        return s;
    for (const Painter* q = this; q; q = q->up_)
        ++q->cuts;
    for (size_t n = s.size(); n-- > 0;)
    {
        const std::wstring t = s.substr(0, n) + L"...";
        if (o.Of(Width(t, px)) <= in)
            return t;
    }
    return L"";
}

// a stressed word's (Painter::SetStress), shares of its em: the older pages' bold (core\ui\hud2_kit.h kBoldSmear, the maintainer's "Synthetic
// emphasis"); how far under the letters' foot its line stands and how thick, a face's own where it says none
constexpr float kBoldOfEm = 0.025f, kUnderOfEm = 1 / 8.0f, kUnderThickOfEm = 1 / 16.0f;
float Painter::Word(float x, float y, const std::wstring& s, float asked, const char* anchor, float tier, int tone, Lists* into, bool glow)
{
    Lists& L = into ? *into : o_;
    const TypeAt ty = TypeFor(asked);
    Atlas::Font* f = ty.f;
    const float tk = ty.k;
    const bool bent = arc_.on;
    if (!f)
    {
        Fail("font: the source could not make " + std::to_string(lroundf(Px(asked))) + " px");
        return 0;
    }
    if (!anchor || !anchor[0] || !anchor[1])
        anchor = "la";
    // THE ONE BASE (PenScale): the face 1920x1080 draws the word with, each letter drawn at its em x s (whole px)
    const float fS = PenScale();
    TypeAt fl{};
    if (fS > 0)
    {
        fl = FloorType(asked, fS);
        if (fl.f)
            if (Atlas::Font* d = DrawnFace(*fl.f, fS))
                f = d;
    }
    // each glyph looked up once (placed in the atlas on its first use): its width from them, then its quads
    constexpr size_t kKeep = 64;
    const Atlas::Glyph* gs[kKeep];
    float w = 0;
    const unsigned long long waited = at_.waits;
    const Atlas::Run run = at_.RunOf(*f, s, src_), pens = fl.f ? at_.RunOf(*fl.f, s, src_) : Atlas::Run();
    for (size_t i = 0; i < s.size(); ++i)
    {
        const Atlas::Glyph* g = at_.Use(*f, run[i]);
        if (!g)
        {
            Fail("atlas: no room for a glyph");
            return 0;
        }
        if (i < kKeep)
            gs[i] = g;
        w += tk * static_cast<float>(s[i] >= L'0' && s[i] <= L'9' ? f->digitAdvance : g->advance);
    }
    // THE ONE BASE: the word as wide as the base's x s, the base em's own advances (and the table's spacing, PenTrack), its letters where
    // PenWalk puts them (the maintainer, 21 Dec 2026, at 3840x2160: "text appears to be a bit blurry": letters touched). `fPen` each one's
    // pen from the word's (px)
    std::vector<int> fPen;
    if (fS > 0 && fl.f)
    {
        fPen.assign(s.size(), 0);
        const int track = PenTrack(scene_, fl.f->px);
        PenWalk walk{fS, static_cast<float>(track)};
        int base = 0;
        for (size_t i = 0; i < s.size(); ++i) // (its letter as looked up above: no lookup more)
        {
            const int adv = at_.Advance(*fl.f, s[i], pens[i]);
            fPen[i] = walk.Put(LetterOf(*f, i < kKeep ? *gs[i] : f->flat[run[i]], s[i], adv));
            base += adv + (i + 1 < s.size() ? track : 0);
        }
        w = fS * static_cast<float>(base);
    }
    float cap0 = 0, cap1 = 0; // (a flat capital's ink, from the line's top)
    if (bent)
        InkRows(L"H", asked, cap0, cap1);
    float pen = anchor[0] == 'l' ? x : anchor[0] == 'r' ? x - w : x - w / 2;
    // (a middle anchor: the line LineHeight says - the one base's line x s, PenScale)
    float top = anchor[1] == 'a' ? y : y - (fS > 0 && fl.f ? fS * static_cast<float>(fl.f->lineHeight) : tk * static_cast<float>(f->lineHeight)) / 2.0f;
    if (!bent)
        pen = roundf(pen), top = roundf(top);
    // (along the circle: the word laid out level from its point (x, y), then each point of it taken to the circle - `at` the
    // pen's place its letter stands at, its own middle)
    const float rAt = hypotf(x - arc_.cx, y - arc_.cy), rMid = std::max(1.0f, rAt - (top + (cap0 + cap1) / 2 - y)), th0 = atan2f(x - arc_.cx, arc_.cy - y);
    auto bend = [&](float px, float py, float at) {
        const float t = th0 + (at - x) / rMid, sn = sinf(t), cs = cosf(t), up = rAt - (py - y), on = px - at;
        return P{arc_.cx + up * sn + on * cs, arc_.cy - up * cs + on * sn};
    };
    uint32_t c = inkOn_ && tone == 0 ? ink_ : k_.white;
    float a = tier * ty.light;
    if (tone == 1)
        c = k_.dark, a = 1;
    else if (tone == 2)
        c = k_.tint, a = 1;
    else if (tone >= 10 && tone < 10 + kFams)
        c = Mix(Col(tone - 10, x), k_.white, k_.glyMix);
    const uint32_t ink = Argb(c, a), dark = Argb(k_.dark, k_.stroke * k_.strokeMin * (InPanel() ? kGlow.wordDark : 1.0f));
    // (its light: each letter's dark edge's shape once more, wordReach past it on every side. None on letters still to come)
    const uint32_t light = Argb(Col(GlowFam(), x), glow && tone != 1 && !scene_.reads && at_.waits == waited ? kGlow.word * k_.wordGlow * GlowNear() : 0.0f);
    const float x0 = pen, bolder = bold_ ? std::max(1.0f, roundf(kBoldOfEm * Px(asked))) : 0.0f;
    for (size_t i = 0; i < s.size(); ++i)
    {
        const wchar_t ch = s[i];
        const Atlas::Glyph* gp = i < kKeep ? gs[i] : at_.Use(*f, run[i]);
        if (!gp)
            break;
        const Atlas::Glyph& g = *gp;
        const bool digit = ch >= L'0' && ch <= L'9';
        float adv = tk * static_cast<float>(digit ? f->digitAdvance : g.advance), in = (adv - tk * g.advance) / 2;
        if (!fPen.empty()) // (its own place; a figure centred in its cell, `in`)
            adv = 0, pen = x0 + static_cast<float>(fPen[i]);
        const float gx = digit ? pen + (bent ? in : roundf(in)) : pen;
        if (g.w > 0)
        {
            const float qx0 = gx + tk * g.ox, qy0 = top + tk * g.oy, qx1 = qx0 + tk * g.w, qy1 = qy0 + tk * g.h;
            P q[4] = {{qx0, qy0}, {qx1, qy0}, {qx1, qy1}, {qx0, qy1}};
            for (P& pt : q)
                if (bent)
                    pt = bend(pt.x, pt.y, pen + adv / 2);
            P more[4] = {q[0], q[1], q[2], q[3]};
            for (P& pt : more)
                pt.x += bolder;
            const float v0 = at_.Vf(static_cast<float>(g.y)), v1 = at_.Vf(static_cast<float>(g.y + g.h));
            const float u0 = at_.Uf(static_cast<float>(g.x)), u1 = at_.Uf(static_cast<float>(g.x + g.w));
            const float s0 = at_.Uf(static_cast<float>(g.sx)), s1 = at_.Uf(static_cast<float>(g.sx + g.w));
            if (tone != 1)
            {
                const uint32_t cs[4] = {dark, dark, dark, dark};
                const float uv[8] = {s0, v0, s1, v0, s1, v1, s0, v1};
                Quad(L.v[kLStroke], q, cs, uv);
                if (bold_)
                    Quad(L.v[kLStroke], more, cs, uv);
                if (light >> 24)
                {
                    const float reach = floorf(kGlow.wordReach * u_), wide = 1 + 2 * reach / (qx1 - qx0), high = 1 + 2 * reach / (qy1 - qy0); // (whole px: a small row's letters stand 2 px off its edge)
                    const P mid{(q[0].x + q[2].x) / 2, (q[0].y + q[2].y) / 2}, on{(q[1].x - q[0].x) / 2 * wide, (q[1].y - q[0].y) / 2 * wide}, down{(q[3].x - q[0].x) / 2 * high, (q[3].y - q[0].y) / 2 * high};
                    const P h[4] = {{mid.x - on.x - down.x, mid.y - on.y - down.y}, {mid.x + on.x - down.x, mid.y + on.y - down.y}, {mid.x + on.x + down.x, mid.y + on.y + down.y}, {mid.x - on.x + down.x, mid.y - on.y + down.y}};
                    const uint32_t cl[4] = {light, light, light, light};
                    Quad(L.v[kLGlow], h, cl, uv);
                }
            }
            const uint32_t cw[4] = {ink, ink, ink, ink};
            const float uv[8] = {u0, v0, u1, v0, u1, v1, u0, v1};
            Quad(L.v[kLWords], q, cw, uv);
            if (bold_)
                Quad(L.v[kLWords], more, cw, uv);
        }
        pen += adv;
    }
    if (float capTop = 0, foot = 0; under_ && !bent && InkRows(L"H", asked, capTop, foot, true))
    {
        const float em = Px(asked), y0 = roundf(top + foot + kUnderOfEm * em), y1 = y0 + std::max(1.0f, roundf(kUnderThickOfEm * em)), e = std::max(1.0f, roundf(k_.strokeU * u_));
        const float uv[8] = {at_.WhiteU(), at_.WhiteV(), at_.WhiteU(), at_.WhiteV(), at_.WhiteU(), at_.WhiteV(), at_.WhiteU(), at_.WhiteV()};
        auto line = [&](std::vector<V>& to, float out, uint32_t argb) {
            const P q[4] = {{x0 - out, y0 - out}, {x0 + w + out, y0 - out}, {x0 + w + out, y1 + out}, {x0 - out, y1 + out}};
            const uint32_t cs[4] = {argb, argb, argb, argb};
            Quad(to, q, cs, uv);
        };
        if (tone != 1)
            line(L.v[kLStroke], e, dark);
        line(L.v[kLWords], 0, ink);
    }
    return w;
}

float Painter::WordIn(uint32_t rgb, bool lift, float x, float y, const std::wstring& s, float px, const char* anchor, float tier, Lists* into)
{
    rgb &= 0xFFFFFFu;
    inkOn_ = true, ink_ = lift ? Mix(rgb, k_.white, k_.glyMix) : rgb;
    const float w = Word(x, y, s, px, anchor, tier, 0, into);
    inkOn_ = false;
    return w;
}

bool Painter::Pic(int id, const Picture* pic, float cx, float cy, float size, int fam, int kind, const uint32_t* rgb)
{
    if (kind < 0 || kind >= kPicKinds)
        return false;
    const uint32_t own = rgb ? *rgb & 0xFFFFFFu : Col(fam, cx);
    const PicLook& f = k_.pic[kind];
    float m4[4], s4[4];
    if (!at_.PictureUv(id, pic, m4, s4, f))
        return false;
    const float h = size / 2;
    const P q[4] = {{cx - h, cy - h}, {cx + h, cy - h}, {cx + h, cy + h}, {cx - h, cy + h}};
    // as a word, in HoloHUD's conversion by its kind's set (PicLook; OW 4 Dec 20:51 "Adopt it", 23:15 "Softer HoloHUD"):
    // the glow (the frame's colour; an icon's blurred 5 u, stronger than a word's), the dark keyline, the shape in its
    // family's own colour (an icon's three tenths of a chip letter's way to white) and an added copy of its light (light,
    // not a sticker)
    if (f.glow > 0)
        SoftBox(cx - 0.4f * h, cy - 0.4f * h, cx + 0.4f * h, cy + 0.4f * h, f.glowU * u_, GlowFam(), kGlow.pic * f.glow * k_.wordGlow,
                o_.v[kLGlow]);
    const uint32_t dark = Argb(k_.dark, k_.stroke * k_.strokeMin * f.keyline), ink = Argb(Mix(own, k_.white, f.white * k_.glyMix), 1);
    const uint32_t cd[4] = {dark, dark, dark, dark}, ci[4] = {ink, ink, ink, ink};
    const float uvS[8] = {s4[0], s4[1], s4[2], s4[1], s4[2], s4[3], s4[0], s4[3]};
    const float uvM[8] = {m4[0], m4[1], m4[2], m4[1], m4[2], m4[3], m4[0], m4[3]};
    Quad(o_.v[kLStroke], q, cd, uvS);
    Quad(o_.v[kLWords], q, ci, uvM);
    if (!(f.bloom * k_.glowK > 0))
        return true;
    // (its light added under the ink, `bloomScale` its size: a bloom of its own shape in its colour)
    const float g = f.bloomScale * h;
    const P qa[4] = {{cx - g, cy - g}, {cx + g, cy - g}, {cx + g, cy + g}, {cx - g, cy + g}};
    const uint32_t add = Argb(own, f.bloom * k_.glowK);
    const uint32_t ca[4] = {add, add, add, add};
    Quad(o_.v[kLGlow], qa, ca, uvM);
    return true;
}

bool Painter::HostRowsOf(int kind, float size, HostRows& out) const
{
    out = HostRows();
    if (kind < 0 || kind >= kPicKinds)
        return false;
    const PicLook& f = k_.pic[kind];
    if (!Finite(f.lit) || !Finite(f.dim) || !Finite(f.white) || f.rows <= 0 || !Finite(size) || !(size > 0))
        return false;
    out.lit = Clamp01(f.lit), out.dim = Clamp01(f.dim);
    if (out.lit != out.dim)
    {
        const int per = std::max(1, Period());
        out.band = static_cast<float>(per * std::max(1L, lroundf(size / static_cast<float>(f.rows) / static_cast<float>(per))));
    }
    return true;
}

uint32_t Painter::HostInk(int kind, int fam, float x, bool own) const
{
    if (kind < 0 || kind >= kPicKinds)
        return 0xFFFFFF;
    const PicLook& f = k_.pic[kind];
    return own ? Mix(Col(fam, x), 0xFFFFFF, f.white) : Mix(Col(fam, x), k_.white, f.white * k_.glyMix);
}

void Painter::Fan(P a0, P a1, P b0, P b1, int fam, float aFrom, float aTo, std::vector<V>& into)
{
    const Worn worn(*this, fam, into);
    const P q[4] = {a0, a1, b1, b0};
    const uint32_t c[4] = {Argb(Col(fam, a0.x), aFrom), Argb(Col(fam, a1.x), aFrom), Argb(Col(fam, b1.x), aTo), Argb(Col(fam, b0.x), aTo)};
    const float wu = at_.WhiteU(), wv = at_.WhiteV();
    const float uv[8] = {wu, wv, wu, wv, wu, wv, wu, wv};
    Quad(into, q, c, uv);
}

void Painter::Glint(P back, P at, P front, P h, int fam, float a, std::vector<V>& into)
{
    const float wu = at_.WhiteU(), wv = at_.WhiteV();
    const float uv[8] = {wu, wv, wu, wv, wu, wv, wu, wv};
    // its sides fade to 0 over r (kRollShare of the half-width, at least 3u: a thin arc's 0.4 x its half-width is under a
    // pixel, a cut) CENTRED on the part's edge: two bars that meet (a part beside another) cross-fade there to about one
    // bar's light (a fade wholly outside added a second core on top: a white spot where they met)
    const float hl = std::sqrt(h.x * h.x + h.y * h.y);
    if (!(hl > 0))
        return;
    const float r = std::max(kRollShare * hl, 3 * u_), gi = std::max(0.0f, hl - r / 2) / hl, g = (hl + r / 2) / hl;
    // the trail in kGlintSegs pieces, the front (3u) in one. A piece's light falls from `at` toward e; its side quads carry
    // the light on both inner corners, so their fade keeps its full width r (one quad with a single lit corner squeezes
    // it under a pixel where the trail is faint: vertex alpha cannot hold trail ramp x side ramp). Only the last piece,
    // 0 at e, has one lit corner: Quad's diagonal (first and third corners) then runs outer-at to inner-e, the lit
    // triangle falls at one slope (a piece's share of the light: shallow) and the other stays dark.
    constexpr int kGlintSegs = 4;
    auto pt = [&](P c, float s) { return P{c.x + s * h.x, c.y + s * h.y}; };
    for (int half = 0; half < 2; ++half)
    {
        const P e = half ? front : back;
        const int n = half ? 1 : kGlintSegs;
        for (int j = 0; j < n; ++j)
        {
            const float t0 = static_cast<float>(j) / n, t1 = static_cast<float>(j + 1) / n, a0 = a * (1 - t0), a1 = a * (1 - t1);
            const P c0{at.x + t0 * (e.x - at.x), at.y + t0 * (e.y - at.y)}, c1{at.x + t1 * (e.x - at.x), at.y + t1 * (e.y - at.y)};
            const P m[4] = {pt(c0, -gi), pt(c0, gi), pt(c1, gi), pt(c1, -gi)}; // (the core: lit a0 at t0, a1 at t1)
            const uint32_t cm[4] = {Argb(Col(fam, m[0].x), a0), Argb(Col(fam, m[1].x), a0), Argb(Col(fam, m[2].x), a1), Argb(Col(fam, m[3].x), a1)};
            Quad(into, m, cm, uv);
            for (float sd : {-1.0f, 1.0f})
            {
                const P i0 = pt(c0, sd * gi), i1 = pt(c1, sd * gi), o0 = pt(c0, sd * g), o1 = pt(c1, sd * g);
                const bool last = j == n - 1; // (a1 0: one lit corner)
                const P s[4] = {last ? o0 : i0, last ? i0 : i1, last ? i1 : o1, last ? o1 : o0};
                const float sa[4] = {last ? 0 : a0, last ? a0 : a1, 0, 0};
                const uint32_t cs[4] = {Argb(Col(fam, s[0].x), sa[0]), Argb(Col(fam, s[1].x), sa[1]), Argb(Col(fam, s[2].x), sa[2]), Argb(Col(fam, s[3].x), sa[3])};
                Quad(into, s, cs, uv);
            }
        }
    }
}
} // namespace h2
