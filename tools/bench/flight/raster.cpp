// HUD 2's dry plan drawn into a picture (raster.h).
#include "raster.h"

#include "../washnavy.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <exception>
#include <memory>
#include <mutex>
#include <thread>

namespace flight
{
namespace
{
// a texture the rasteriser samples: the atlas, or the host's own (the speaker's head: h2_comm.h)
struct Tex
{
    const uint32_t* t = nullptr;
    int w = 0, h = 0;
};
Tex AtlasTex(const h2::Atlas& at) { return {at.Texels().data(), h2::Atlas::kW, at.Height()}; }
// the threats' models' own texture, as core\game\render_blocks.cpp SheetTexture writes it
struct SheetTex
{
    std::vector<uint32_t> argb;
    Tex tex;
    explicit SheetTex(const h2::ModelSheet* s)
    {
        if (!s || s->h <= 0)
            return;
        argb.assign(static_cast<size_t>(h2::ModelSheet::kW) * s->h, 0);
        for (const h2::ModelBand& b : s->band)
            for (int y = 0; b.stamp && b.texels && y < b.h && b.h <= b.rows && b.y + b.rows <= s->h; ++y)
                for (int x = 0; x < b.w; ++x)
                {
                    const uint16_t t = b.texels[static_cast<size_t>(y) * b.w + x];
                    argb[static_cast<size_t>(b.y + y) * h2::ModelSheet::kW + x] = static_cast<uint32_t>(t >> 8) << 24 | (t & 0xFFu) * 0x010101u;
                }
        tex = {argb.data(), h2::ModelSheet::kW, s->h};
    }
    SheetTex(const SheetTex&) = delete; // (tex points into argb)
    SheetTex& operator=(const SheetTex&) = delete;
};

void Sample(const Tex& tx, float u, float v, float out[4])
{
    const uint32_t* t = tx.t;
    const int TW = tx.w, TH = tx.h;
    if (TH <= 0 || TW <= 0 || !t)
    {
        out[0] = out[1] = out[2] = out[3] = 1;
        return;
    }
    const float x = u * TW - 0.5f, y = v * TH - 0.5f;
    const int x0 = static_cast<int>(floorf(x)), y0 = static_cast<int>(floorf(y));
    const float fx = x - x0, fy = y - y0;
    auto at4 = [&](int xx, int yy, float w, float* acc) {
        xx = xx < 0 ? 0 : xx >= TW ? TW - 1 : xx, yy = yy < 0 ? 0 : yy >= TH ? TH - 1 : yy;
        const uint32_t c = t[static_cast<size_t>(yy) * TW + xx];
        acc[0] += w * ((c >> 16) & 0xFF) / 255.0f, acc[1] += w * ((c >> 8) & 0xFF) / 255.0f, acc[2] += w * (c & 0xFF) / 255.0f;
        acc[3] += w * (c >> 24) / 255.0f;
    };
    out[0] = out[1] = out[2] = out[3] = 0;
    at4(x0, y0, (1 - fx) * (1 - fy), out), at4(x0 + 1, y0, fx * (1 - fy), out), at4(x0, y0 + 1, (1 - fx) * fy, out), at4(x0 + 1, y0 + 1, fx * fy, out);
}

// `mode`: 0 blended (SRCALPHA / INVSRCALPHA), 1 added (SRCALPHA / ONE), and the wash-out pass's draws (h2_wash.h Wash),
// each after the alpha test (alpha >= k): kTriCeil the ceiling (colour the texture factor `ceil`; blend op MIN: min(scene,
// ceil) per channel), kTriNavy the copy of the scene
// `copy` led to the cap `ceil` by washnavy.h, kTriNavyAnew the same where panels are drawn already (h2_frame.h kPassAtop): a pixel
// not led is the copy's own again
enum : int
{
    kTriCeil = 2,
    kTriNavy,
    kTriNavyAnew,
    kTriOwn // the host's own texture: premultiplied, ONE / INVSRCALPHA (render_blocks.h Run::tex)
};
// the rows a triangle may write (Paint's band; All: the picture)
struct Rows
{
    int top = 0, bottom = -1;
};
Rows All(const Image& im) { return {0, im.H - 1}; }

// `map`, `luv`: the light map's coat and the corners' coordinates in it (h2_light.h; null: not lit): the device's stage 1, colour
// x the texel's, alpha x twice the texel's, held at 1
void Tri(Image& im, Rows rows, const h2::V* v, const Tex& at, int mode, float k = 0, uint32_t ceil = 0, const std::vector<float>* copy = nullptr, float light = 1,
         const Tex* map = nullptr, const float* luv = nullptr)
// (`light`: the draw's alpha factor - h2_frame.h Draw::light, the device's TFACTOR modulate: render_blocks.cpp)
{
    const bool add = mode == 1;
    const h2::NavyK navyK = mode == kTriNavy || mode == kTriNavyAnew ?h2::NavyKOf(ceil) : h2::NavyK();
    const float ceilC[3] = {((ceil >> 16) & 0xFF) / 255.0f, ((ceil >> 8) & 0xFF) / 255.0f, (ceil & 0xFF) / 255.0f};
    const h2::V *a = &v[0], *b = &v[1], *c = &v[2];
    auto edge = [](const h2::V* p, const h2::V* q, float x, float y) { return (q->x - p->x) * (y - p->y) - (q->y - p->y) * (x - p->x); };
    float area = edge(a, b, c->x, c->y);
    if (fabsf(area) < 1e-9f)
        return;
    if (area < 0)
        std::swap(b, c), area = -area;
    // the top-left rule: a pixel centre on an edge belongs to one of the two triangles sharing it
    auto owns = [](const h2::V* p, const h2::V* q) { return (q->y - p->y) > 0 || ((q->y - p->y) == 0 && (q->x - p->x) < 0); };
    const bool o0 = owns(b, c), o1 = owns(c, a), o2 = owns(a, b);
    const int x0 = std::max(0, static_cast<int>(floorf(std::min({a->x, b->x, c->x})))), x1 = std::min(im.W - 1, static_cast<int>(ceilf(std::max({a->x, b->x, c->x}))));
    const int y0 = std::max(rows.top, static_cast<int>(floorf(std::min({a->y, b->y, c->y})))),
              y1 = std::min(rows.bottom, static_cast<int>(ceilf(std::max({a->y, b->y, c->y}))));
    auto ch = [](uint32_t col, int s) { return ((col >> s) & 0xFF) / 255.0f; };
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x)
        {
            const float px = x + 0.5f, py = y + 0.5f;
            const float w0 = edge(b, c, px, py), w1 = edge(c, a, px, py), w2 = edge(a, b, px, py);
            if (w0 < 0 || w1 < 0 || w2 < 0 || (w0 == 0 && !o0) || (w1 == 0 && !o1) || (w2 == 0 && !o2))
                continue;
            const float l0 = w0 / area, l1 = w1 / area, l2 = w2 / area;
            float t[4];
            Sample(at, l0 * a->u + l1 * b->u + l2 * c->u, l0 * a->v + l1 * b->v + l2 * c->v, t);
            const float cr = l0 * ch(a->col, 16) + l1 * ch(b->col, 16) + l2 * ch(c->col, 16);
            const float cg = l0 * ch(a->col, 8) + l1 * ch(b->col, 8) + l2 * ch(c->col, 8);
            const float cb = l0 * ch(a->col, 0) + l1 * ch(b->col, 0) + l2 * ch(c->col, 0);
            const float ca = l0 * ch(a->col, 24) + l1 * ch(b->col, 24) + l2 * ch(c->col, 24);
            float sa = t[3] * ca, s[3] = {t[0] * cr, t[1] * cg, t[2] * cb};
            if (map)
            {
                const float *la = luv + 2 * (a - v), *lb = luv + 2 * (b - v), *lc = luv + 2 * (c - v);
                float m[4];
                Sample(*map, l0 * la[0] + l1 * lb[0] + l2 * lc[0], l0 * la[1] + l1 * lb[1] + l2 * lc[1], m);
                s[0] *= m[0], s[1] *= m[1], s[2] *= m[2], sa = std::min(1.0f, sa * m[3] * 2);
            }
            sa *= light;
            float* d = &im.px[(static_cast<size_t>(y) * im.W + x) * 3];
            if (mode == kTriCeil)
            {
                // (the alpha test compares the 8-bit alpha, as the device does)
                if (floorf(sa * 255.0f + 0.5f) >= floorf(k * 255.0f + 0.5f))
                    for (int c3 = 0; c3 < 3; ++c3)
                        d[c3] = std::min(d[c3], ceilC[c3]);
                continue;
            }
            if (mode == kTriNavy || mode == kTriNavyAnew)
            {
                // the copy's texel 8-bit (an X8R8G8B8 copy of the back buffer); a pixel not led on writes the copy's own value
                // back, which on the device is the pixel as it was: left as it is here
                if (!copy || floorf(sa * 255.0f + 0.5f) < floorf(k * 255.0f + 0.5f))
                    continue;
                uint8_t t8[3][3]; // (the pixel, the one to its left, the one to its right)
                const int side = washnavy::Side(im.H), at3[3] = {x, std::max(0, x - side), std::min(im.W - 1, x + side)};
                for (int i = 0; i < 9; ++i)
                    t8[i / 3][i % 3] = static_cast<uint8_t>(washnavy::Sat((*copy)[(static_cast<size_t>(y) * im.W + at3[i / 3]) * 3 + i % 3]) * 255.0f + 0.5f);
                float o[3];
                if (washnavy::Pixel(t8[0], t8[1], t8[2], navyK, o) > 0)
                    d[0] = o[0], d[1] = o[1], d[2] = o[2];
                else if (mode == kTriNavyAnew)
                    for (int i = 0; i < 3; ++i)
                        d[i] = (*copy)[(static_cast<size_t>(y) * im.W + x) * 3 + i];
                continue;
            }
            for (int c3 = 0; c3 < 3; ++c3)
            {
                const float o = add ? d[c3] + s[c3] * sa : s[c3] * (mode == kTriOwn ? light : sa) + d[c3] * (1 - sa); // (premultiplied: the draw's light alone)
                d[c3] = o < 0 ? 0 : o > 1 ? 1 : o;
            }
        }
}

// a run of triangles as the painting takes them, in the order drawn (Execute, ExecuteLists gather them; Paint draws them)
struct Job
{
    const h2::V* v = nullptr;
    size_t tris = 0;
    Tex tx;
    int mode = 0;
    float light = 1;
    Tex map;
    const float* uv = nullptr; // (the corners' places in `map`, two each; null: not lit)
};
// `src`'s vertices from..to, whole triangles of it (a run past its end drawn to the end)
void Take(std::vector<Job>& jobs, const std::vector<h2::V>& src, size_t from, size_t to, const Tex& tx, int mode, float light = 1,
          const Tex* map = nullptr, const float* uv = nullptr)
{
    to = std::min(to, src.size());
    if (from >= to || to - from < 3)
        return;
    const bool lit = map && uv;
    jobs.push_back({&src[from], (to - from) / 3, tx, mode, light, lit ? *map : Tex(), lit ? uv + 2 * from : nullptr});
}

// The jobs drawn in order by threads, each on its own bands of rows: a pixel is worked out from the triangles over it alone, in
// the same order as one thread draws them, so the bytes are the same (the wash-out pass, which reads its neighbours' copy,
// stays before and on one thread). Threads: half the machine's logical ones, at most 16 (16 on the 32-thread PC the bench
// plan measured; the other half left to the builds beside; the times: tools\tooling_ledger.tsv, 12 Dec, the painting in
// bands). A thread not started leaves its bands to the others; every started one is joined on every path, a failure of any
// thrown again after.
constexpr unsigned kMostThreads = 16;
void Paint(Image& im, const std::vector<Job>& jobs)
{
    if (jobs.empty() || im.H <= 0)
        return;
    const unsigned threads = std::max(1u, std::min(kMostThreads, std::thread::hardware_concurrency() / 2));
    const int bands = std::min(im.H, static_cast<int>(threads) * 4), per = (im.H + bands - 1) / bands; // (four each: the HUD's rows are uneven)
    std::atomic<int> next{0};
    const auto work = [&] {
        for (int b; (b = next.fetch_add(1)) < bands;)
        {
            const Rows rows{b * per, std::min(im.H, (b + 1) * per) - 1};
            for (const Job& j : jobs)
                for (size_t t = 0; t < j.tris; ++t)
                    Tri(im, rows, j.v + 3 * t, j.tx, j.mode, 0, 0, nullptr, j.light, j.uv ? &j.map : nullptr, j.uv ? j.uv + 6 * t : nullptr);
        }
    };
    std::exception_ptr failed; // (a helper's failure: the first, kept for after the joins)
    std::mutex failedLock;
    std::vector<std::thread> helpers;
    struct Joiner
    {
        std::vector<std::thread>& t;
        ~Joiner()
        {
            for (std::thread& h : t)
                if (h.joinable())
                    h.join();
        }
    } joiner{helpers};
    try
    {
        helpers.reserve(threads);
        for (unsigned i = 1; i < threads; ++i)
            helpers.emplace_back([&] {
                try
                {
                    work();
                }
                catch (...)
                {
                    const std::lock_guard<std::mutex> hold(failedLock);
                    if (!failed)
                        failed = std::current_exception();
                }
            });
    }
    catch (...)
    {
    }
    work();
    for (std::thread& t : helpers)
        t.join();
    if (failed)
        std::rethrow_exception(failed);
}

// `only`: that element's triangles alone (-1: the frame), of its host texture or of the atlas (`onlyHost`); no wash-out pass then
void Execute(const h2::Frame& fr, Image& im, const Pictures* host, int only = -1, bool onlyHost = false)
{
    const Tex atlas = AtlasTex(fr.atlas);
    const h2::Look& look = fr.LookNow();
    std::vector<float> copy; // (kWashNavy: the scene as the card's copy holds it)
    // the wash-out pass (h2_wash.h Wash), first, on the scene itself, by the method a back end draws (WashDrawn)
    const h2::Wash& w = look.wash;
    const int method = h2::WashDrawn(w);
    auto wash = [&](int pass) { // (the frame's own first; a pass's again before its layers: h2_frame.h kPassAtop)
        for (const h2::Draw& d : fr.plan)
        {
            if (!d.wash || d.pass != pass || method == h2::kWashOff || only >= 0)
                continue;
            const std::vector<h2::V>& src = fr.WashList();
            auto draw = [&](int mode, uint32_t factor) {
                for (size_t i = d.first; i + 3 <= d.first + d.count && i + 3 <= src.size(); i += 3)
                    Tri(im, All(im), &src[i], atlas, mode, w.ref, factor, &copy);
            };
            if (pass != h2::kPassUnder) // (over the copy taken for the first)
                draw(kTriNavyAnew, w.colour);
            else if (method == h2::kWashNavy) // the back buffer copied on the card just before the draw (render_copy.h CopyRegion)
                copy = im.px, draw(kTriNavy, w.colour);
            else // the fallback (h2_wash.h Wash::ceiling)
                draw(kTriCeil, w.ceiling);
        }
    };
    wash(h2::kPassUnder);
    std::unique_ptr<SheetTex> models; // (made where a draw needs it)
    // a layer's lists, gathered once for both passes: its pieces end to end, and in a light layer each vertex's place in the
    // light map beside it (Frame::Buffers and LightMap::Uv are const and write only what they are handed, h2_frame.cpp,
    // h2_light.cpp: the same lists for the second pass as for the first)
    struct Layer
    {
        bool made = false;
        std::vector<h2::Piece> kept, live;
        std::vector<h2::V> allKept, allLive;
        std::vector<float> uvKept, uvLive;
    };
    std::vector<Layer> layers(h2::kLayers);
    std::vector<Job> jobs;
    // a layer's own draws of a pass (h2_frame.h Draw::pass), in the plan's order
    auto run = [&](int L, int pass) {
        Layer& g = layers[static_cast<size_t>(L)];
        const bool lit = h2::LightLayer(L);
        if (!g.made)
        {
            g.made = true;
            fr.Buffers(L, g.kept, g.live);
            auto take = [&](const std::vector<h2::Piece>& from, std::vector<h2::V>& to, std::vector<float>& uv) {
                for (const h2::Piece& p : from)
                {
                    to.insert(to.end(), p.v, p.v + p.n);
                    const size_t at2 = uv.size();
                    if (lit && p.n)
                        uv.resize(at2 + 2 * p.n), fr.LightOf().Uv(*p.of, L, p.from, p.n, uv.data() + at2);
                }
            };
            take(g.kept, g.allKept, g.uvKept), take(g.live, g.allLive, g.uvLive);
        }
        for (const h2::Draw& d : fr.plan)
        {
            if (d.layer != L || d.pass != pass || d.wash || (only >= 0 && (d.tex != 0) != onlyHost) || (only >= 0 && d.tex && d.element != only))
                continue;
            Tex tx = atlas;
            if (L == h2::kLModel && !d.tex) // (a host texture's run there needs no sheet: render_blocks.cpp's rule)
            {
                if (!models && fr.models)
                {
                    const h2::ModelSheet sheet = fr.models->Sheet();
                    models = std::make_unique<SheetTex>(&sheet);
                }
                if (!models || !models->tex.t)
                    continue; // (no texture of theirs: nothing drawn)
                tx = models->tex;
            }
            const std::vector<h2::V>* src = d.element >= 0 ? &g.allKept : &g.allLive;
            const int mode = d.tex ? static_cast<int>(kTriOwn) : h2::LayerAdds(L) ? 1 : 0;
            if (d.tex) // a host texture: the element's host list, the picture the host binds (a second sampler, bilinear, clamped)
            {
                tx = Tex();
                if (d.element < 0 || static_cast<size_t>(d.element) >= fr.els.size())
                    continue;
                if (host)
                    for (const auto& p : *host)
                        if (p.first == d.tex && p.second.n > 0)
                            tx = {p.second.argb.data(), p.second.n, p.second.n};
                if (!tx.t)
                    continue; // (not bound: nothing drawn)
                src = &fr.els[static_cast<size_t>(d.element)].host;
            }
            const bool mapped = lit && !d.tex;
            const Tex map{fr.LightOf().Texels(d.coat), h2::LightMap::kW, h2::LightMap::kH};
            const std::vector<float>& uv = d.element >= 0 ? g.uvKept : g.uvLive;
            const auto draw = [&](size_t from, size_t to) { Take(jobs, *src, from, to, tx, mode, d.light, mapped ? &map : nullptr, mapped ? uv.data() : nullptr); };
            if (only < 0 || d.tex)
            {
                draw(d.first, d.first + d.count);
                continue;
            }
            size_t at = 0; // (a run holds many elements' pieces, and the live slots' draw every element's)
            for (const h2::Piece& p : d.element >= 0 ? g.kept : g.live)
            {
                if (p.element == only)
                    draw(std::max(at, d.first), std::min(at + p.n, d.first + d.count));
                at += p.n;
            }
        }
    };
    for (int pass = 0; pass < h2::kPasses; ++pass)
    {
        if (std::none_of(fr.plan.begin(), fr.plan.end(), [&](const h2::Draw& d) { return d.pass == pass && (!d.wash || pass != h2::kPassUnder); }))
            continue;
        if (pass != h2::kPassUnder && std::any_of(fr.plan.begin(), fr.plan.end(), [&](const h2::Draw& d) { return d.wash && d.pass == pass; }))
            Paint(im, jobs), jobs.clear(), wash(pass); // (what lies under it painted first)
        for (int L = 0; L < h2::kLayers; ++L)
            run(L, pass);
    }
    Paint(im, jobs);
}
} // namespace

void ExecuteLists(const h2::Lists& l, const h2::Atlas& at, Image& im, const h2::ModelSheet* models)
{
    const Tex tx = AtlasTex(at);
    const SheetTex own(models);
    std::vector<Job> jobs;
    for (int L = 0; L < h2::kLayers; ++L)
        if (L != h2::kLModel || own.tex.t)
            Take(jobs, l.v[L], 0, l.v[L].size(), L == h2::kLModel ? own.tex : tx, h2::LayerAdds(L) ? 1 : 0);
    Paint(im, jobs);
}

Lit LitBy(const h2::Frame& fr, int element, int W, int H, const Pictures* host)
{
    const h2::ElementOut& e = fr.els[static_cast<size_t>(element)];
    const auto lit = [&](bool ofHost, float share) {
        Image im;
        im.W = W, im.H = H, im.px.assign(static_cast<size_t>(W) * H * 3, 0.0f);
        Execute(fr, im, host, element, ofHost);
        const float at = kLitAt * share;
        size_t n = 0;
        for (size_t i = 0; i < im.px.size(); i += 3)
            n += im.px[i] >= at || im.px[i + 1] >= at || im.px[i + 2] >= at;
        return n;
    };
    const float share = e.stand.all ? 1.0f : e.light; // (one standing for its stand-in's life has that life's light: h2_frame.cpp Plan)
    return {share > 0 ? lit(false, share) : 0, e.host.empty() ? 0 : lit(true, 1), share};
}

Image Alone(const h2::Frame& fr, int element, int W, int H, const Pictures* host)
{
    Image im;
    im.W = W, im.H = H, im.px.assign(static_cast<size_t>(W) * H * 3, 0.0f);
    Execute(fr, im, host, element, false);
    return im;
}

std::vector<uint32_t> Render(const h2::Frame& fr, int W, int H, const std::vector<uint32_t>& back, int bw, int bh, const Pictures* host,
                             const h2::Lists* title, const h2::Atlas* titleAtlas)
{
    Image im;
    im.W = W, im.H = H, im.px.assign(static_cast<size_t>(W) * H * 3, 0.0f);
    if (bw == W && bh == H)
        for (size_t i = 0; i < back.size(); ++i)
            im.px[i * 3] = ((back[i] >> 16) & 0xFF) / 255.0f, im.px[i * 3 + 1] = ((back[i] >> 8) & 0xFF) / 255.0f, im.px[i * 3 + 2] = (back[i] & 0xFF) / 255.0f;
    Execute(fr, im, host);
    if (title && titleAtlas)
        ExecuteLists(*title, *titleAtlas, im);
    std::vector<uint32_t> out(static_cast<size_t>(W) * H);
    for (size_t i = 0; i < out.size(); ++i)
    {
        auto q = [&](int k) { return static_cast<uint32_t>(im.px[i * 3 + k] * 255.0f + 0.5f); };
        out[i] = 0xFF000000u | q(0) << 16 | q(1) << 8 | q(2);
    }
    return out;
}
} // namespace flight
