// HUD 2's light map (h2_light.h): its sheets' room in the texture, a light as texels, a vertex's place on its sheet.
#include "h2_light.h"

#include "h2_paint.h"

#include <algorithm>
#include <cmath>
#include <emmintrin.h>

namespace h2
{
namespace
{
constexpr int kOne = 4;                  // the constant texels: a block this wide at the top-left
constexpr uint32_t kOneTexel = 0x80FFFFFF; // (white, light 1)
constexpr uint32_t kBlank = 0x00FFFFFF;    // (no light)
float Hold(float x) { return x > 0 ? (x < 1 ? x : 1.0f) : 0.0f; } // (not a number: 0)
void Widen(int box[4], const int by[4])
{
    box[0] = std::min(box[0], by[0]), box[1] = std::min(box[1], by[1]), box[2] = std::max(box[2], by[2]), box[3] = std::max(box[3], by[3]);
}
} // namespace

void LightPlace::Of(const V& at, float& u, float& v) const
{
    if (along)
        u = Hold(at.z), v = 0;
    else
        Of(at.x, at.y, u, v);
}

void LightPlace::Of(float x, float y, float& u, float& v) const
{
    if (arc)
    {
        const float dx = x - cx, dy = cy - y;
        u = Hold((atan2f(dx, dy) - a0) / (a1 - a0)), v = Hold((sqrtf(dx * dx + dy * dy) - r0) / (r1 - r0));
    }
    else
        u = Hold((x - x0) / (x1 - x0)), v = Hold((y - y0) / (y1 - y0));
}

void LightPlace::At(float u, float v, float& x, float& y) const
{
    if (arc)
    {
        const float a = a0 + (a1 - a0) * u, r = r0 + (r1 - r0) * v;
        x = cx + sinf(a) * r, y = cy - cosf(a) * r;
    }
    else
        x = x0 + (x1 - x0) * u, y = y0 + (y1 - y0) * v;
}

LightMap::Sheet* LightMap::Find(int id)
{
    for (Sheet& s : sheets_)
        if (s.id == id)
            return &s;
    return nullptr;
}

void LightMap::Make(int c)
{
    tex_[c].assign(static_cast<size_t>(kW) * kH, kBlank);
    for (int y = 0; y < kOne && !c; ++y)
        for (int x = 0; x < kOne; ++x)
            tex_[c][static_cast<size_t>(y) * kW + x] = kOneTexel;
    const int whole[4] = {0, 0, kW, kH};
    Changed(c, whole);
}

void LightMap::Changed(int c, const int box[4])
{
    if (!open_[c])
        open_[c] = true, std::copy(box, box + 4, changes_[c][++version_[c] % kChanges]);
    else
        Widen(changes_[c][version_[c] % kChanges], box);
}

size_t LightMap::Bytes() const
{
    size_t n = 0;
    for (int c = 0; c < kCoats; ++c)
        if (const int* b = changes_[c][version_[c] % kChanges]; open_[c])
            n += static_cast<size_t>(b[2] - b[0]) * static_cast<size_t>(b[3] - b[1]) * sizeof(uint32_t);
    return n;
}

void LightMap::Clear()
{
    sheets_.clear(), shelves_.clear();
    for (auto& t : tex_)
        t.clear();
}

bool LightMap::Open(int id, int cols, int rows, uint32_t kinds, const LightPlace& at)
{
    if (tex_[0].empty())
        Make(0);
    Sheet* s = Find(id);
    if (!s)
    {
        int n = 0;
        for (int k = 0; k < kLightKinds; ++k)
            n += (kinds & LightBit(k)) != 0;
        const int h = rows * n;
        if (cols < 1 || rows < 1 || !n || cols > kW)
            return false;
        // the lowest shelf with room that it fills to more than half its height; else a new shelf; the map full: any with room
        auto shelf = [&](int least) {
            Shelf* best = nullptr;
            for (Shelf& f : shelves_)
                if (f.x + cols <= kW && h <= f.h && h * least > f.h && (!best || f.h < best->h))
                    best = &f;
            return best;
        };
        Shelf* f = shelf(2);
        if (const int y = shelves_.empty() ? kOne : shelves_.back().y + shelves_.back().h; !f && y + h <= kH)
            shelves_.push_back({0, y, h}), f = &shelves_.back();
        if (!f && !(f = shelf(kH)))
            return false;
        Sheet q;
        q.id = id, q.cols = cols, q.rows = rows, q.kinds = kinds, q.x = f->x, q.y = f->y;
        for (int k = 0, r = 0; k < kLightKinds; ++k)
            q.row[k] = kinds & LightBit(k) ? (r += rows) - rows : -1, q.coats[k] = 1;
        f->x += cols;
        sheets_.push_back(q);
        s = &sheets_.back();
    }
    if (s->cols != cols || s->rows != rows || s->kinds != kinds)
        return false;
    s->at = at;
    return true;
}

int LightMap::Coats(int id, int kind) const
{
    const Sheet* s = id >= 0 && kind >= 0 && kind < kLightKinds ? Find(id) : nullptr;
    return s ? s->coats[kind] : 1;
}

void LightMap::Put(Sheet& s, int kind, const float* rgb, size_t stride)
{
    const float *R = rgb, *G = R + stride * s.rows, *B = G + stride * s.rows;
    const int x0 = s.x, y0 = s.y + s.row[kind];
    const int was = s.coats[kind]; // (the further coats its last light left texels in)
    int lo[kCoats][4], coats = 1;
    for (auto& b : lo)
        b[0] = kW, b[1] = kH, b[2] = b[3] = 0;
    auto put = [&](int c, int x, int y, uint32_t t) {
        if (tex_[c].empty()) // (a further coat no light needed yet)
        {
            if (t == kBlank)
                return;
            Make(c);
        }
        uint32_t& at = tex_[c][static_cast<size_t>(y0 + y) * kW + x0 + x];
        if (at == t)
            return;
        at = t;
        int* q = lo[c];
        q[0] = std::min(q[0], x0 + x), q[1] = std::min(q[1], y0 + y), q[2] = std::max(q[2], x0 + x + 1), q[3] = std::max(q[3], y0 + y + 1);
    };
    // (every texel of a sheet each frame its light moves: the one hot loop of the mechanism, by SSE2)
    const __m128 zero = _mm_setzero_ps(), most4 = _mm_set1_ps(kMost), half = _mm_set1_ps(0.5f), faint = _mm_set1_ps(1.0f / 512);
    const __m128i rgbBits = _mm_set1_epi32(0xFFFFFF);
    for (int y = 0; y < s.rows; ++y)
    {
        uint32_t hue = 0xFFFFFF; // (a texel of no light keeps the colour beside it: a fall to dark does not pale on the way)
        const float *r = R + y * stride, *g = G + y * stride, *b = B + y * stride;
        alignas(16) uint32_t tex[4];
        alignas(16) float light[4];
        for (int x = 0; x < s.cols; ++x)
        {
            const int k4 = x & 3;
            if (!k4) // (four texels together: each channel held to 0 .. kMost - not a number: 0, _mm_max_ps's second - over the largest)
            {
                const __m128 pr = _mm_min_ps(_mm_max_ps(_mm_loadu_ps(r + x), zero), most4), pg = _mm_min_ps(_mm_max_ps(_mm_loadu_ps(g + x), zero), most4),
                             pb = _mm_min_ps(_mm_max_ps(_mm_loadu_ps(b + x), zero), most4), m = _mm_max_ps(pr, _mm_max_ps(pg, pb));
                const __m128 over = _mm_div_ps(_mm_set1_ps(255.0f), _mm_max_ps(m, faint));
                auto byte = [&](__m128 v) { return _mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(v, over), half)); };
                const __m128i rgb = _mm_or_si128(_mm_or_si128(_mm_slli_epi32(byte(pr), 16), _mm_slli_epi32(byte(pg), 8)), byte(pb));
                const __m128i lit = _mm_castps_si128(_mm_cmpgt_ps(m, faint));
                _mm_store_si128(reinterpret_cast<__m128i*>(tex), _mm_or_si128(_mm_and_si128(lit, rgb), _mm_andnot_si128(lit, _mm_set1_epi32(-1))));
                _mm_store_ps(light, m);
                // (the whole four in one coat and lit, as nearly always: their texels at once)
                if (was == 1 && x + 4 <= s.cols && _mm_movemask_ps(_mm_cmple_ps(m, _mm_set1_ps(kOneCoat))) == 15 && _mm_movemask_epi8(lit) == 0xFFFF)
                {
                    const __m128i a = _mm_slli_epi32(_mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(m, _mm_set1_ps(127.5f)), half)), 24);
                    const __m128i t = _mm_or_si128(a, _mm_and_si128(rgb, rgbBits));
                    __m128i* at = reinterpret_cast<__m128i*>(&tex_[0][static_cast<size_t>(y0 + y) * kW + x0 + x]);
                    if (_mm_movemask_epi8(_mm_cmpeq_epi32(_mm_loadu_si128(at), t)) != 0xFFFF)
                    {
                        _mm_storeu_si128(at, t);
                        int* q = lo[0];
                        q[0] = std::min(q[0], x0 + x), q[1] = std::min(q[1], y0 + y), q[2] = std::max(q[2], x0 + x + 4), q[3] = std::max(q[3], y0 + y + 1);
                    }
                    hue = tex[3], x += 3;
                    continue;
                }
            }
            const float most = light[k4];
            hue = tex[k4] == 0xFFFFFFFFu ? hue : tex[k4];
            // the coats: one up to kOneCoat, falling back to 1 by 2 as the second fills, the third past 2: their sum is the light
            if (most <= kOneCoat)
            {
                put(0, x, y, static_cast<uint32_t>(most * 127.5f + 0.5f) << 24 | hue);
                for (int c = 1; c < was; ++c)
                    put(c, x, y, kBlank);
                continue;
            }
            const float k0 = most < 2 ? kOneCoat - (most - kOneCoat) * (kOneCoat - 1) / (2 - kOneCoat) : 1.0f;
            const float k1 = std::min(1.0f, most - k0), k[kCoats] = {k0, k1, most - k0 - k1};
            for (int c = 0; c < kCoats; ++c)
            {
                const uint32_t a = static_cast<uint32_t>(std::max(0.0f, k[c]) * 127.5f + 0.5f);
                coats = a ? std::max(coats, c + 1) : coats;
                put(c, x, y, a ? a << 24 | hue : kBlank);
            }
        }
    }
    s.coats[kind] = coats;
    for (int c = 0; c < kCoats; ++c)
        if (lo[c][2] > lo[c][0])
            Changed(c, lo[c]);
}

bool LightMap::ChangedSince(int coat, uint32_t since, int box[4]) const
{
    const uint32_t now = version_[coat], n = now - since;
    if (n > kChanges)
        return false;
    box[0] = kW, box[1] = kH, box[2] = box[3] = 0;
    for (uint32_t v = since + 1; v != now + 1; ++v)
        Widen(box, changes_[coat][v % kChanges]);
    if (box[2] <= box[0])
        box[0] = box[1] = box[2] = box[3] = 0;
    return true;
}

void LightMap::Uv(const Lists& l, int layer, size_t from, size_t n, float* uv) const
{
    constexpr float one = 0.5f * kOne;
    const std::vector<V>& v = l.v[layer];
    n = from < v.size() ? std::min(n, v.size() - from) : 0;
    // a run of vertices on a sheet's kind: the texels' centres (0 the first's, 1 the last's: no neighbour's light bleeds in)
    auto run = [&](size_t a, size_t b, int sheet, int kind) {
        const Sheet* s = sheet >= 0 ? Find(sheet) : nullptr;
        if (s && (kind < 0 || kind >= kLightKinds || s->row[kind] < 0))
            s = nullptr;
        for (size_t i = std::max(a, from); i < std::min(b, from + n); ++i)
        {
            float x = one, y = one;
            if (s)
            {
                float pu, pv;
                s->at.Of(v[i], pu, pv);
                x = s->x + 0.5f + pu * (s->cols - 1), y = s->y + s->row[kind] + 0.5f + pv * (s->rows - 1);
            }
            uv[2 * (i - from)] = x / kW, uv[2 * (i - from) + 1] = y / kH;
        }
    };
    run(from, from + n, l.sheet, kLightOwn);
    for (const LitSpan& q : l.lit)
        if (q.layer == layer)
            run(q.first, q.first + q.count, q.sheet, q.kind);
}
} // namespace h2
