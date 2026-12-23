// `flbench core --time` (plan_050 row P: the speed agent's bench measure). HUD 2's new renderer driven as the game drives it
// (modules\hud\src\h2_game.cpp Draw: Frame::Build, h2blocks::Make, renderblocks::Draw) on a counting stand-in for the game's
// IDirect3DDevice8 (no window, no GPU: its buffers and its texture are memory, its draws counted), per scenario from a fresh
// frame, the font rasters forgotten as at a start: cold (the first frame; coldgdi: the same with no font file, every raster
// built by GDI), first96 (a fight's first 96 frames: the atlas's uploads while it fills), rest (nothing but
// the clock moves), value (one number), fight (the shields, hull, speed and ranges move), list (a contact gone and back),
// size (1920 x 1080 and 1280 x 720 in turn), plate (the shield across the plate's 25 % and its 30 % each frame), switch
// (another target every 30 frames, new words on the card: its frame_ms_max is the switch's frame), target (no target, then
// the first target - the card's first show - and two targets in turn: the game's quiet timing's switches), bare (fight with
// no target: the card's share of fight). After the first, each scenario's frames follow one unmeasured frame of the model
// (target, bare: of their frame 0, no target). Every measured frame's cost line: core_time_frames.tsv (kFrameHeader). Per scenario: CPU ms a frame (build / make / device; median,
// max, min over every frame of --repeat runs), the font rasters' ms, the vertices sent and kept, the plan's draws, the
// layers laid out again and the kept blocks written again with their bytes, the texture's uploads and their bytes; after
// every frame the stand-in's texture is checked equal to the atlas (tex_equal), and each scenario's last frame is hashed
// (the atlas's texels and the vertices drawn, in order: a speed fix keeps it). The counts are exact (no load moves them);
// the ms are this machine's (report-only). --against <tsv>: each count that differs from that table's row, and the ms ratio.
// Bench-only (included by h2core.cpp); the baseline: tools\bench\h2time_baseline.tsv.
#pragma once
#include "../../core/clock.h"
#include "../../core/game/render_blocks.h"
#include "../../modules/hud/src/h2/h2_modelpics.h"
#include "../../modules/hud/src/h2_blocks.h"
#include "../../modules/hud/src/hud2_bars.h"

#include <intrin.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace benchtime
{
// ---- the stand-in device (IDirect3DDevice8's slots that render_blocks.cpp and render_state.cpp call, d3d8.h order)
namespace dev8
{
using ul = unsigned long;
constexpr long kFail = static_cast<long>(0x8876086Cu);
struct Dev;
struct Obj // a vertex buffer or a texture
{
    void** vt;
    int refs = 1;
    std::vector<unsigned char> bytes;
    int pitch = 0, w = 0, h = 0;
    Dev* dev = nullptr;
    int texel = 0; // (a texture's: bytes)
};
struct Dev
{
    void** vt;
    ul rs[256] = {};
    ul tss[8][32] = {}; // (D3D8's eight stages: the wash-out pass sets stage 2)
    void* tex[8] = {};
    ul vs = 0, ps = 0;
    unsigned char vp[24] = {};
    void* vb = nullptr;
    unsigned stride = 0;
    unsigned long long verts = 0; // vertices drawn
    std::vector<Obj*> objs;
    // --stream: every vertex drawn hashed in order (FNV-1a over its bytes); off: nothing hashed
    bool hashOn = false;
    unsigned long long stream = 14695981039346656037ull;
    void Hash(const unsigned char* p, size_t n)
    {
        for (size_t i = 0; i < n; ++i)
            stream = (stream ^ p[i]) * 1099511628211ull;
    }
    explicit Dev(void** table) : vt(table) {}
    Dev(const Dev&) = delete;
    Dev& operator=(const Dev&) = delete;
    ~Dev()
    {
        for (Obj* o : objs)
            delete o;
    }
};
inline Dev* D(void* p) { return static_cast<Dev*>(p); }
inline Obj* O(void* p) { return static_cast<Obj*>(p); }
inline ul __stdcall AddRefO(void* p) { return static_cast<ul>(++O(p)->refs); }
inline ul __stdcall ReleaseO(void* p) { return static_cast<ul>(--O(p)->refs); }
inline long __stdcall VbLock(void* p, unsigned off, unsigned n, unsigned char** out, ul)
{
    Obj* b = O(p);
    if (static_cast<size_t>(off) + n > b->bytes.size())
        return kFail;
    return *out = b->bytes.data() + off, 0;
}
inline long __stdcall Unlock(void*) { return 0; }
// LockRect as Direct3D 8 answers it: the bits at the rectangle's top-left (the whole level when none), its pitch
inline long __stdcall TxLock(void* p, unsigned, void* lr, const void* rect, ul)
{
    Obj* t = O(p);
    long x0 = 0, y0 = 0, x1 = t->w, y1 = t->h;
    if (rect)
    {
        const long* r = static_cast<const long*>(rect);
        x0 = r[0], y0 = r[1], x1 = r[2], y1 = r[3];
        if (x0 < 0 || y0 < 0 || x1 > t->w || y1 > t->h || x0 >= x1 || y0 >= y1)
            return kFail;
    }
    struct L
    {
        int pitch;
        unsigned char* bits;
    };
    static_cast<L*>(lr)->pitch = t->pitch, static_cast<L*>(lr)->bits = t->bytes.data() + static_cast<size_t>(y0) * t->pitch + static_cast<size_t>(x0) * t->texel;
    return 0;
}
inline long __stdcall TxUnlock(void*, unsigned) { return 0; }
inline void* g_vbVt[13] = {};
inline void* g_txVt[18] = {};
inline long __stdcall CreateTex(void* d, unsigned w, unsigned h, unsigned levels, ul, ul fmt, ul pool, void** out)
{
    if (levels != 1 || (fmt != 21 && fmt != 51) || pool != 1)
        return kFail;
    Obj* t = new Obj{g_txVt};
    t->texel = fmt == 21 ? 4 : 2; // (A8R8G8B8; A8L8, the threats' models')
    t->w = static_cast<int>(w), t->h = static_cast<int>(h), t->pitch = static_cast<int>(w) * t->texel + 16; // (a pitch wider than a row, as a card's may be)
    t->bytes.assign(static_cast<size_t>(t->pitch) * h, 0xCD), t->dev = D(d); // (a new texture's texels are not zero)
    D(d)->objs.push_back(t);
    return *out = t, 0;
}
inline long __stdcall CreateVB(void* d, unsigned len, ul, ul fvf, ul pool, void** out)
{
    if ((fvf != renderblocks::kFvf && fvf != renderblocks::kLitFvf && fvf != renderblocks::kOverFvf) || pool != 1) // (a layer's, a lit layer's, the guard's: render_blocks.h Light, Over)
        return kFail;
    Obj* b = new Obj{g_vbVt};
    b->bytes.resize(len), b->dev = D(d);
    D(d)->objs.push_back(b);
    return *out = b, 0;
}
inline void Bind(void*& slot, void* r)
{
    if (r)
        ++O(r)->refs;
    if (slot)
        --O(slot)->refs;
    slot = r;
}
inline long __stdcall SetViewport(void* d, const void* v) { return memcpy(D(d)->vp, v, 24), 0; }
inline long __stdcall GetViewport(void* d, void* v) { return memcpy(v, D(d)->vp, 24), 0; }
inline long __stdcall SetRS(void* d, ul k, ul v) { return k < 256 ? (D(d)->rs[k] = v, 0) : kFail; }
inline long __stdcall GetRS(void* d, ul k, ul* v) { return k < 256 ? (*v = D(d)->rs[k], 0) : kFail; }
inline long __stdcall GetTex(void* d, ul st, void** out)
{
    if (st >= 8)
        return kFail;
    *out = D(d)->tex[st];
    if (*out)
        ++O(*out)->refs;
    return 0;
}
inline long __stdcall SetTex(void* d, ul st, void* t) { return st < 8 ? (Bind(D(d)->tex[st], t), 0) : kFail; }
inline long __stdcall GetTSS(void* d, ul st, ul k, ul* v) { return st < 8 && k < 32 ? (*v = D(d)->tss[st][k], 0) : kFail; }
inline long __stdcall SetTSS(void* d, ul st, ul k, ul v) { return st < 8 && k < 32 ? (D(d)->tss[st][k] = v, 0) : kFail; }
// the stride the vertex format set asks for (0: none of this pass's)
inline unsigned StrideSet(const Dev* x)
{
    return x->vs == renderblocks::kFvf ? renderblocks::kStride : x->vs == renderblocks::kLitFvf ? renderblocks::kLitStride : x->vs == renderblocks::kOverFvf ? renderblocks::kOverStride : 0;
}
inline long __stdcall DrawUP(void* d, ul type, unsigned prims, const void* v, unsigned stride)
{
    Dev* x = D(d);
    if (type != 4 || !stride || stride != StrideSet(x))
        return kFail;
    Bind(x->vb, nullptr), x->stride = 0;
    if (x->hashOn)
        x->Hash(static_cast<const unsigned char*>(v), prims * 3ull * stride);
    return x->verts += prims * 3ull, 0;
}
inline long __stdcall DrawPrim(void* d, ul type, unsigned first, unsigned prims)
{
    Dev* x = D(d);
    if (type != 4 || !x->vb || !x->stride || x->stride != StrideSet(x) || (first + prims * 3ull) * x->stride > O(x->vb)->bytes.size())
        return kFail;
    if (x->hashOn)
        x->Hash(O(x->vb)->bytes.data() + static_cast<size_t>(first) * x->stride, prims * 3ull * x->stride);
    return x->verts += prims * 3ull, 0;
}
inline long __stdcall SetVS(void* d, ul h) { return D(d)->vs = h, 0; }
inline long __stdcall GetVS(void* d, ul* h) { return *h = D(d)->vs, 0; }
inline long __stdcall SetSS(void* d, unsigned, void* vb, unsigned stride) { return Bind(D(d)->vb, vb), D(d)->stride = stride, 0; }
inline long __stdcall GetSS(void* d, unsigned, void** vb, unsigned* stride)
{
    *vb = D(d)->vb, *stride = D(d)->stride;
    if (*vb)
        ++O(*vb)->refs;
    return 0;
}
// the scene's copy for the wash-out guard (render_blocks.h Over::copy): a texture of the screen's size kept, as the game's host
// keeps it; its texels nothing (the picture is flight\raster.cpp's), so the copy itself costs nothing here
inline const char* CopyScene(void* d, int w, int h, void*& tex)
{
    if (tex && O(tex)->w == w && O(tex)->h == h)
        return nullptr;
    if (tex)
        ReleaseO(tex), tex = nullptr;
    return CreateTex(d, static_cast<unsigned>(w), static_cast<unsigned>(h), 1, 0, 21, 1, &tex) ? "no texture" : nullptr;
}
// D3DCAPS8 as a card that draws the wash-out guard and blends its fallback answers (render_blocks.cpp CapsOf)
inline long __stdcall GetCaps(void*, void* caps)
{
    ul* c = static_cast<ul*>(caps);
    memset(c, 0, 53 * sizeof(ul));
    c[22] = c[23] = 16384; // (MaxTextureWidth, MaxTextureHeight)
    c[8] = 0x800 | 0x400, c[11] = c[12] = 0x1FFF, c[13] = 0xFF, c[36] = 0xFFFFFFFF;
    c[35] = 8, c[37] = c[38] = 8; // (the light map's: coordinate sets, texture stages, textures at once)
    return 0;
}
inline long __stdcall SetPS(void* d, ul h) { return D(d)->ps = h, 0; }
inline long __stdcall GetPS(void* d, ul* h) { return *h = D(d)->ps, 0; }
inline void** Table()
{
    static void* dev[100] = {};
    if (!dev[20])
    {
        g_vbVt[1] = reinterpret_cast<void*>(AddRefO), g_vbVt[2] = reinterpret_cast<void*>(ReleaseO);
        g_vbVt[11] = reinterpret_cast<void*>(VbLock), g_vbVt[12] = reinterpret_cast<void*>(Unlock);
        g_txVt[1] = reinterpret_cast<void*>(AddRefO), g_txVt[2] = reinterpret_cast<void*>(ReleaseO);
        g_txVt[16] = reinterpret_cast<void*>(TxLock), g_txVt[17] = reinterpret_cast<void*>(TxUnlock);
        const std::pair<int, void*> fns[] = {
            {7, reinterpret_cast<void*>(GetCaps)},  {20, reinterpret_cast<void*>(CreateTex)}, {23, reinterpret_cast<void*>(CreateVB)}, {40, reinterpret_cast<void*>(SetViewport)},
            {41, reinterpret_cast<void*>(GetViewport)}, {50, reinterpret_cast<void*>(SetRS)}, {51, reinterpret_cast<void*>(GetRS)},
            {60, reinterpret_cast<void*>(GetTex)},  {61, reinterpret_cast<void*>(SetTex)},  {62, reinterpret_cast<void*>(GetTSS)},
            {63, reinterpret_cast<void*>(SetTSS)},  {70, reinterpret_cast<void*>(DrawPrim)}, {72, reinterpret_cast<void*>(DrawUP)},
            {76, reinterpret_cast<void*>(SetVS)},   {77, reinterpret_cast<void*>(GetVS)},   {83, reinterpret_cast<void*>(SetSS)},
            {84, reinterpret_cast<void*>(GetSS)},   {88, reinterpret_cast<void*>(SetPS)},   {89, reinterpret_cast<void*>(GetPS)}};
        for (const auto& f : fns)
            dev[f.first] = f.second;
    }
    return dev;
}
} // namespace dev8

inline double Ms(long long from, long long to) { return 1000.0 * static_cast<double>(to - from) / static_cast<double>(flclock::CostTicksPerSec()); }

// the font source timed: every raster the frame asks for, its ms
struct FontClock
{
    const h2::FontSource* src = nullptr;
    double ms = 0;
    int n = 0;
};
inline bool TimedFace(void* ctx, int px, render::Raster& out)
{
    FontClock& c = *static_cast<FontClock*>(ctx);
    const long long t0 = flclock::CostTicks();
    const bool ok = c.src->raster && c.src->raster(c.src->ctx, px, out);
    c.ms += Ms(t0, flclock::CostTicks()), ++c.n;
    return ok;
}
// a house's voice (h2_paint.h FontSource::voice), timed the same; its size share passed through
inline bool TimedVoice(void* ctx, const char* type, int voice, int px, render::Raster& out)
{
    FontClock& c = *static_cast<FontClock*>(ctx);
    const long long t0 = flclock::CostTicks();
    const bool ok = c.src->voice && c.src->voice(c.src->ctx, type, voice, px, out);
    c.ms += Ms(t0, flclock::CostTicks()), ++c.n;
    return ok;
}
// ... and the letters made by use
inline bool TimedLetters(void* ctx, const char* type, int voice, int px, const std::vector<std::wstring>& words, letters::Set& out)
{
    FontClock& c = *static_cast<FontClock*>(ctx);
    const long long t0 = flclock::CostTicks();
    const bool ok = c.src->letters && c.src->letters(c.src->ctx, type, voice, px, words, out);
    c.ms += Ms(t0, flclock::CostTicks());
    return ok;
}
inline float TimedShare(void* ctx, const char* type)
{
    const FontClock& c = *static_cast<const FontClock*>(ctx);
    return c.src->share ? c.src->share(c.src->ctx, type) : 1.0f;
}

struct Engine // what the game keeps (h2_game.cpp State), fresh
{
    h2::Frame fr;
    h2blocks::Lists lists;
    renderblocks::Gpu gpu;
    dev8::Dev dev{dev8::Table()};
    Engine() { dev.rs[181] = 0x41415353u; } // ('SSAA', as HD Edition's dxwrapper leaves it)
    ~Engine() { renderblocks::Release(gpu); }
};

struct Tally
{
    std::vector<double> build, make, device, total; // ms a frame
    double rasterMs = 0;
    int rasters = 0, frames = 0, refused = 0;
    unsigned long long sent = 0, kept = 0, planDraws = 0;
    renderblocks::Stats dev; // summed over the frames
    bool texEqual = true;
    unsigned long long hash = 0;
    std::string* lines = nullptr; // the per-frame cost lines (kFrameHeader), when asked
    std::string prefix;           // their first columns: model, size, scenario, repeat
};
inline const char* kFrameHeader = "model\tsize\tscenario\trepeat\tframe\tbuild_ms\tmake_ms\tdevice_ms\tframe_ms\traster_ms\trasters\tsent\tlookups\t"
                                  "atlas_repaint\tatlas_h\tlayouts\tblock_writes\tkept_bytes\ttex_uploads\ttex_bytes\tfresh";

// a coat of the light map, whole: one no light needed yet is blank (h2_light.h)
inline const uint32_t* CoatTexels(const h2::LightMap& lm, int c)
{
    static const std::vector<uint32_t> blank(static_cast<size_t>(h2::LightMap::kW) * h2::LightMap::kH, 0x00FFFFFFu);
    return lm.Texels(c) ? lm.Texels(c) : blank.data();
}
inline void Fnv(unsigned long long& h, const void* p, size_t n)
{
    const unsigned char* b = static_cast<const unsigned char*>(p);
    for (size_t i = 0; i < n; ++i)
        h = (h ^ b[i]) * 1099511628211ull;
}
// the frame as the device draws it: the atlas's texels, the threats' models' where they have any, then per layer the plan's vertices in order (flight\raster.cpp Execute's)
inline unsigned long long FrameHash(const h2::Frame& fr)
{
    unsigned long long h = 14695981039346656037ull;
    const std::vector<uint32_t>& tx = fr.atlas.Texels();
    if (!tx.empty())
        Fnv(h, tx.data(), tx.size() * 4);
    for (int c = 0; c < h2::LightMap::kCoats; ++c) // (the light map: what moves without a vertex, h2_light.h)
        Fnv(h, CoatTexels(fr.LightOf(), c), static_cast<size_t>(h2::LightMap::kW) * h2::LightMap::kH * 4);
    const h2::ModelSheet sheet = fr.models ? fr.models->Sheet() : h2::ModelSheet();
    for (const h2::ModelBand& b : sheet.band)
        if (sheet.h && b.stamp && b.texels)
            Fnv(h, b.texels, static_cast<size_t>(b.w) * b.h * sizeof *b.texels);
    std::vector<h2::Piece> kept, live;
    std::vector<h2::V> allKept, allLive;
    for (int L = 0; L < h2::kLayers; ++L)
    {
        fr.Buffers(L, kept, live);
        allKept.clear(), allLive.clear();
        for (const h2::Piece& v : kept)
            allKept.insert(allKept.end(), v.v, v.v + v.n);
        for (const h2::Piece& v : live)
            allLive.insert(allLive.end(), v.v, v.v + v.n);
        for (const h2::Draw& d : fr.plan)
            if (d.layer == L)
            {
                if (d.tex && (d.element < 0 || static_cast<size_t>(d.element) >= fr.els.size()))
                    continue;
                // (a host texture's draw, the comm head: its element's host list, as flight\raster.cpp Execute draws it)
                // (the wash-out pass, h2_wash.h Wash: its own list, Frame::WashList)
                const std::vector<h2::V>& src = d.wash ? fr.WashList() : d.tex ? fr.els[static_cast<size_t>(d.element)].host : d.element >= 0 ? allKept : allLive;
                if (d.first + d.count <= src.size() && d.count)
                    Fnv(h, &src[d.first], d.count * sizeof(h2::V));
            }
    }
    return h;
}
// the stand-in's textures equal to the atlas and the light map's coats, texel for texel
inline bool TexEqual(const Engine& e)
{
    const auto same = [](const void* tex, const uint32_t* tx, int W, int H) {
        const dev8::Obj* t = static_cast<const dev8::Obj*>(tex);
        if (!t || t->w != W || t->h != H)
            return false;
        for (int y = 0; y < H; ++y)
            if (memcmp(t->bytes.data() + static_cast<size_t>(y) * t->pitch, tx + static_cast<size_t>(y) * W, static_cast<size_t>(W) * 4))
                return false;
        return true;
    };
    const std::vector<uint32_t>& tx = e.fr.atlas.Texels();
    const int H = e.fr.atlas.Height();
    bool ok = tx.size() >= static_cast<size_t>(h2::Atlas::kW) * H && same(e.gpu.tex, tx.data(), h2::Atlas::kW, H);
    for (int c = 0; ok && e.gpu.last.lightHow == 1 && c < h2::LightMap::kCoats; ++c)
        ok = !e.fr.LightOf().Texels(c) || same(e.gpu.light[c].tex, e.fr.LightOf().Texels(c), h2::LightMap::kW, h2::LightMap::kH);
    return ok;
}

inline void Step(Engine& e, const h2::Model& m, const h2::FrameIn& in, FontClock& fc, Tally* t)
{
    std::string why;
    const double r0 = fc.ms;
    const int n0 = fc.n;
    const long long a = flclock::CostTicks();
    const bool built = e.fr.Build(m, in, why);
    const long long b = flclock::CostTicks();
    renderblocks::Frame bf;
    const bool made = built && h2blocks::Make(e.fr, e.lists, bf, m.given.W, m.given.H);
    bf.wash.over.copy = dev8::CopyScene;
    const long long c = flclock::CostTicks();
    const bool drawn = made && renderblocks::Draw(e.gpu, &e.dev, bf);
    const long long d = flclock::CostTicks();
    if (!t)
        return;
    t->build.push_back(Ms(a, b)), t->make.push_back(Ms(b, c)), t->device.push_back(Ms(c, d)), t->total.push_back(Ms(a, d));
    t->rasterMs += fc.ms - r0, t->rasters += fc.n - n0, ++t->frames;
    t->refused += !drawn;
    t->sent += e.fr.cost.sent, t->kept = e.fr.cost.kept, t->planDraws += e.fr.cost.draws;
    const renderblocks::Stats& l = e.gpu.last;
    renderblocks::Stats& s = t->dev;
    s.draws += l.draws, s.vbDraws += l.vbDraws, s.upDraws += l.upDraws, s.layouts += l.layouts, s.blockWrites += l.blockWrites;
    s.texUploads += l.texUploads, s.fails += l.fails, s.keptBytes += l.keptBytes, s.liveVerts += l.liveVerts, s.texBytes += l.texBytes;
    if (drawn && !TexEqual(e))
        t->texEqual = false;
    if (t->lines) // (one line a frame: where a single frame's ms went, and what it made)
    {
        std::string fresh; // (each element whose kept block was made; ".words": its words block alone)
        for (const h2::ElementOut& x : e.fr.els)
            if ((x.fresh || x.freshWords) && x.row)
                fresh += (fresh.empty() ? "" : ",") + std::string(x.row->id) + (x.fresh ? "" : ".words");
        char ln[512];
        snprintf(ln, sizeof ln, "%s\t%d\t%.4f\t%.4f\t%.4f\t%.4f\t%.3f\t%d\t%zu\t%zu\t%d\t%d\t%u\t%u\t%llu\t%u\t%llu\t%s\n", t->prefix.c_str(), t->frames,
                 Ms(a, b), Ms(b, c), Ms(c, d), Ms(a, d), fc.ms - r0, fc.n - n0, e.fr.cost.sent, e.fr.cost.lookups, e.fr.cost.atlasRepaint,
                 e.fr.atlas.Height(), l.layouts, l.blockWrites, static_cast<unsigned long long>(l.keptBytes), l.texUploads,
                 static_cast<unsigned long long>(l.texBytes), fresh.empty() ? "-" : fresh.c_str());
        *t->lines += ln;
    }
}

// the scenarios' changes: frame f (1...) of scenario `name` from the model `base`
inline void Change(const std::string& name, int f, const h2::Model& base, h2::Model& m)
{
    m = base;
    m.given.t = base.given.t + f / 60.0;
    if (name == "value")
    {
        if (m.own.speed.Has())
            m.own.speed.v = base.own.speed.v + static_cast<float>(f);
    }
    else if (name == "fight" || name == "first96")
    {
        const float s = sinf(0.3f * static_cast<float>(f));
        if (m.own.shield.Has() && base.own.shield.v >= 0.3f)
            m.own.shield.v = std::min(1.0f, std::max(0.3f, base.own.shield.v + 0.05f * s));
        if (m.own.hull.Has() && base.own.hull.v >= 0.3f)
            m.own.hull.v = std::min(1.0f, std::max(0.3f, base.own.hull.v - 0.03f * s));
        if (m.own.speed.Has())
            m.own.speed.v = base.own.speed.v + static_cast<float>(f % 40);
        if (m.target.range.Has())
            m.target.range.v = std::max(10.0f, base.target.range.v - 3.0f * static_cast<float>(f));
        if (m.target.shield.Has())
            m.target.shield.v = std::max(0.0f, base.target.shield.v - 0.002f * static_cast<float>(f));
        for (size_t i = 0; i < m.contacts.size(); ++i)
            if (m.contacts[i].range.Has())
                m.contacts[i].range.v = std::max(10.0f, base.contacts[i].range.v - 2.0f * static_cast<float>(f));
    }
    else if (name == "bare") // (the fight with no target: the card not drawn; fight's twin for the card's share)
    {
        Change("fight", f, base, m);
        m.target = h2::Target(), m.target.id.SetNone();
    }
    else if (name == "list")
    {
        if (f % 2 && !m.contacts.empty())
            m.contacts.pop_back();
    }
    else if (name == "size")
    {
        if (f % 2)
            m.given.W = 1280, m.given.H = 720;
    }
    else if (name == "switch")
    {
        // (a target switch every 30 frames, frames 1, 31, 61, 91: the game's 4.3 ms frame on its first switch, gate G; every
        // fact h2_gamefill.h Fill sets for a target changes, the names bringing glyphs the base's target did not use)
        struct To
        {
            uint32_t id;
            const wchar_t *name, *cls, *faction;
            int level;
            float shield, hull, range, closing;
        };
        static const To kTo[] = {{105, L"Kress Quorvak", L"GUNBOAT", L"XENOS", 2, 0.92f, 0.55f, 280, -40},
                                 {104, L"Wyatt Nordlander", L"CRUISER", L"JUNKERS", 5, 0.0f, 0.81f, 310, 12},
                                 {102, L"Zofia Dettweiler", L"BOMBER", L"CORSAIRS", 4, 0.66f, 0.4f, 520, 150},
                                 {101, L"Grayson Mercer", L"FREIGHTER", L"OUTCASTS", 1, 0.2f, 0.97f, 640, -7}};
        if (f >= 1)
        {
            const To& t = kTo[static_cast<size_t>((f - 1) / 30) % (sizeof kTo / sizeof kTo[0])];
            m.target.id.Set(t.id), m.target.name.Set(t.name), m.target.cls.Set(t.cls), m.target.faction.Set(t.faction);
            m.target.level.Set(t.level), m.target.shield.Set(t.shield), m.target.hull.Set(t.hull);
            m.target.range.Set(t.range), m.target.closing.Set(t.closing);
        }
    }
    else if (name == "target")
    {
        // (the game's fight window: no target, then the first target at frame 1 - the card's first show - and two targets
        // in turn every 30 frames, 31, 61, 91: quietprof's switches 1-4, the first the game's 6.6 ms frame at 4K)
        if (f == 0)
            m.target = h2::Target(), m.target.id.SetNone();
        else if ((f - 1) / 30 % 2)
        {
            m.target.id.Set(105), m.target.name.Set(L"Kress Quorvak"), m.target.cls.Set(L"GUNBOAT"), m.target.faction.Set(L"XENOS");
            m.target.level.Set(2), m.target.shield.Set(0.92f), m.target.hull.Set(0.55f), m.target.range.Set(280), m.target.closing.Set(-40);
        }
    }
    else if (name == "plate")
    {
        if (m.own.shield.Has())
            // (under hud2bars::kOnAt, the plate's 25 %, and over kOffAt: the plate's hysteresis, h2_arch.cpp Low, holds it
            // on between the two, so a crossing goes past both)
            m.own.shield.v = f % 2 ? hud2bars::kOnAt - 0.01f : hud2bars::kOffAt + 0.01f;
    }
}

struct Scenario
{
    const char* name;
    int frames;       // counted
    bool warm;        // one unmeasured frame of the model first
    bool disk = true; // the font rasters' files may answer (coldgdi: none, every raster built by GDI)
    bool zero = false; // the unmeasured frame is the scenario's frame 0 (Change), not the model (target: no target yet)
};
inline const Scenario kScenarios[] = {{"cold", 1, false},    {"coldgdi", 1, false, false}, {"first96", 96, false}, {"rest", 120, true},
                                      {"value", 120, true},  {"fight", 120, true},         {"list", 60, true},     {"size", 8, true},
                                      {"plate", 60, true}, {"switch", 120, true}, {"target", 120, true, true, true},
                                      {"bare", 120, true, true, true}};

inline double Pick(std::vector<double> v, double q) // the q-quantile (0 min, 0.5 median, 1 max)
{
    if (v.empty())
        return 0;
    std::sort(v.begin(), v.end());
    return v[static_cast<size_t>(std::lround(q * static_cast<double>(v.size() - 1)))];
}

inline const char* kHeader = "model\tsize\tscenario\tframes\trepeats\tbuild_ms_med\tmake_ms_med\tdevice_ms_med\tframe_ms_med\tframe_ms_max\tframe_ms_min\t"
                             "raster_ms\trasters\tsent\tkept\tplan_draws\tdevice_draws\tlayouts\tblock_writes\tkept_bytes\ttex_uploads\ttex_bytes\t"
                             "tex_equal\tcounts_same\thash";
constexpr size_t kExactFrom = 12; // the exact columns, rasters .. hash, that --against compares (the ones before: ms)

inline std::string StreamLine(const std::string& model, const std::string& size, const char* scenario, const Engine& e)
{
    char b[64];
    snprintf(b, sizeof b, "\t%016llx\tlaid %llu\n", e.dev.stream, static_cast<unsigned long long>(e.gpu.last.laidVerts));
    return "# stream\t" + model + "\t" + size + "\t" + scenario + b;
}

// Every scenario at the model's size, `repeat` times each from a fresh frame: one TSV row a scenario (kHeader). `cold`:
// the host's font rasters forgotten before each run as at a start (core\game\fontcache.h), their files allowed or not.
// `lines`: every measured frame's cost line appended (kFrameHeader; core_time_frames.tsv). `stream`: every vertex the
// stand-in draws hashed (--stream), a `# stream` line after each row: the first run's hash of every frame's drawn vertices and
// the vertices its last frame's buffers hold
inline std::string Run(const std::string& modelName, const h2::Model& base, const h2::FrameIn& in0, int repeat, void (*cold)(bool disk),
                       std::string* lines = nullptr, bool stream = false)
{
    std::string rows;
    const std::string size = std::to_string(base.given.W) + "x" + std::to_string(base.given.H);
    for (const Scenario& sc : kScenarios)
    {
        Tally all, first;
        bool same = true;
        double rasterMs = 0;
        std::string streamLine;
        for (int r = 0; r < repeat; ++r)
        {
            FontClock fc;
            fc.src = in0.fonts;
            h2::FontSource timed;
            timed.ctx = &fc, timed.raster = TimedFace;
            if (fc.src->voice) // (a house's voices: --house; the base look asks none, h2_frame.cpp FontFor)
                timed.voice = TimedVoice;
            if (fc.src->share)
                timed.share = TimedShare;
            if (fc.src->letters)
                timed.letters = TimedLetters;
            h2::FrameIn in = in0;
            in.fonts = &timed, in.area = false; // (as the game builds: h2_game.cpp)
            if (cold)
                cold(sc.disk);
            auto e = std::make_unique<Engine>();
            e->dev.hashOn = stream; // (hashing costs: only when asked)
            h2::Model m;
            if (sc.warm && sc.zero)
                Change(sc.name, 0, base, m), Step(*e, m, in, fc, nullptr);
            else if (sc.warm)
                Step(*e, base, in, fc, nullptr);
            Tally t;
            t.lines = lines, t.prefix = modelName + "\t" + size + "\t" + sc.name + "\t" + std::to_string(r + 1);
            for (int f = 0; f < sc.frames; ++f)
            {
                if (!sc.warm && f == 0)
                    m = base;
                else
                    Change(sc.name, sc.warm ? f + 1 : f, base, m);
                Step(*e, m, in, fc, &t);
            }
            t.hash = FrameHash(e->fr);
            rasterMs += t.rasterMs;
            if (r == 0 && stream)
                streamLine = StreamLine(modelName, size, sc.name, *e);
            if (r == 0)
                first = t;
            else
                same = same && t.sent == first.sent && t.dev.blockWrites == first.dev.blockWrites && t.dev.layouts == first.dev.layouts &&
                       t.dev.texBytes == first.dev.texBytes && t.hash == first.hash && t.rasters == first.rasters;
            all.build.insert(all.build.end(), t.build.begin(), t.build.end());
            all.make.insert(all.make.end(), t.make.begin(), t.make.end());
            all.device.insert(all.device.end(), t.device.begin(), t.device.end());
            all.total.insert(all.total.end(), t.total.begin(), t.total.end());
            all.texEqual = all.texEqual && t.texEqual;
            all.refused += t.refused;
        }
        char b[1024];
        const renderblocks::Stats& s = first.dev;
        snprintf(b, sizeof b, "%s\t%s\t%s\t%d\t%d\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.2f\t%d\t%llu\t%llu\t%llu\t%u\t%u\t%u\t%llu\t%u\t%llu\t%s\t%s\t%016llx\n",
                 modelName.c_str(), size.c_str(), sc.name, sc.frames, repeat, Pick(all.build, 0.5), Pick(all.make, 0.5), Pick(all.device, 0.5),
                 Pick(all.total, 0.5), Pick(all.total, 1), Pick(all.total, 0), repeat ? rasterMs / repeat : 0.0, first.rasters, first.sent, first.kept,
                 first.planDraws, s.draws, s.layouts, s.blockWrites, static_cast<unsigned long long>(s.keptBytes), s.texUploads,
                 static_cast<unsigned long long>(s.texBytes), all.refused ? "REFUSED" : all.texEqual ? "yes" : "NO", same ? "yes" : "NO", first.hash);
        rows += b + streamLine;
    }
    if (cold)
        cold(true);
    return rows;
}

// `--replay <models.txt>`: a game's frames as the game fed them (`hud2 core trace <n> models`, modules\hud\src\h2_game.h
// Trace: each model's text after a `# frame <k>` line) stepped in order from a fresh frame, `repeat` times: frame 0
// unmeasured (the game's frame had drawn before it), so a measured line's frame column is the game trace's frame number and
// its counts compare with that trace's line. One row, scenario "replay", at the models' own size; `how` as Run's.
inline std::string RunReplay(const std::string& modelName, const std::vector<h2::Model>& frames, const h2::FrameIn& in0, int repeat,
                             void (*cold)(bool disk), std::string* lines, bool stream = false, int (*bake)(h2::ModelPics&) = nullptr)
{
    // (bake: the threats' models a frame asked for, between the frames and outside the clock: a worker's work in the game)
    if (frames.size() < 2)
        return std::string();
    const std::string size = std::to_string(frames[0].given.W) + "x" + std::to_string(frames[0].given.H);
    Tally all, first;
    bool same = true;
    double rasterMs = 0;
    std::string streamLine;
    for (int r = 0; r < repeat; ++r)
    {
        FontClock fc;
        fc.src = in0.fonts;
        h2::FontSource timed;
        timed.ctx = &fc, timed.raster = TimedFace;
        if (fc.src->voice)
            timed.voice = TimedVoice;
        if (fc.src->share)
            timed.share = TimedShare;
        if (fc.src->letters)
            timed.letters = TimedLetters;
        h2::FrameIn in = in0;
        in.fonts = &timed, in.area = false; // (as the game builds: h2_game.cpp)
        if (cold)
            cold(true);
        h2::ModelPics models;
        in.models = bake && in.sphere ? &models : nullptr;
        auto e = std::make_unique<Engine>();
        e->dev.hashOn = stream; // (as Run)
        Step(*e, frames[0], in, fc, nullptr);
        Tally t;
        t.lines = lines, t.prefix = modelName + "\t" + size + "\treplay\t" + std::to_string(r + 1);
        for (size_t f = 1; f < frames.size(); ++f)
        {
            if (in.models)
                bake(models);
            Step(*e, frames[f], in, fc, &t);
        }
        t.hash = FrameHash(e->fr);
        rasterMs += t.rasterMs;
        if (r == 0 && stream)
            streamLine = StreamLine(modelName, size, "replay", *e);
        if (r == 0)
            first = t;
        else
            same = same && t.sent == first.sent && t.dev.blockWrites == first.dev.blockWrites && t.dev.layouts == first.dev.layouts &&
                   t.dev.texBytes == first.dev.texBytes && t.hash == first.hash && t.rasters == first.rasters;
        all.build.insert(all.build.end(), t.build.begin(), t.build.end());
        all.make.insert(all.make.end(), t.make.begin(), t.make.end());
        all.device.insert(all.device.end(), t.device.begin(), t.device.end());
        all.total.insert(all.total.end(), t.total.begin(), t.total.end());
        all.texEqual = all.texEqual && t.texEqual;
        all.refused += t.refused;
    }
    char b[1024];
    const renderblocks::Stats& s = first.dev;
    snprintf(b, sizeof b, "%s\t%s\treplay\t%d\t%d\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.2f\t%d\t%llu\t%llu\t%llu\t%u\t%u\t%u\t%llu\t%u\t%llu\t%s\t%s\t%016llx\n",
             modelName.c_str(), size.c_str(), static_cast<int>(frames.size() - 1), repeat, Pick(all.build, 0.5), Pick(all.make, 0.5),
             Pick(all.device, 0.5), Pick(all.total, 0.5), Pick(all.total, 1), Pick(all.total, 0), repeat ? rasterMs / repeat : 0.0, first.rasters,
             first.sent, first.kept, first.planDraws, s.draws, s.layouts, s.blockWrites, static_cast<unsigned long long>(s.keptBytes), s.texUploads,
             static_cast<unsigned long long>(s.texBytes), all.refused ? "REFUSED" : all.texEqual ? "yes" : "NO", same ? "yes" : "NO", first.hash);
    if (cold)
        cold(true);
    return b + streamLine;
}

// flbench core --blocks-out <folder>: the frame as the device back end takes it (h2blocks::Make: its layers' blocks, live
// slots and runs, the wash-out pass's list and its fallback, the atlas) written to blocks_<W>x<H>.bin for `flbench classic lumgpu
// --blocks <file>` (tools\bench\classic\lumgpu8.cpp: that frame drawn by renderblocks::Draw on a renderer chain's real
// device, and each element's GPU time). Little-endian: "FLB5", W, H, the
// elements (count, then each its row's id: a block's element is its id modulo the count, h2_blocks.h Make's ids), the
// atlas (w, h, texels), the light map (w, h, its coats' texels), the wash-out pass (ref, whether it has its fallback, its ceiling, its list as a layer), the
// layers (count, each: add, lit, blocks {id, n, vertices; lit: n pairs of light coordinates}, live lists {n, vertices; lit:
// the same}, runs {live, first, count, alpha, coat, top}; a layer of another texture, the threats' models', without its runs).
// False: nothing to draw, or the file not written.
inline bool WriteBlocks(const std::string& path, const h2::Frame& fr, int W, int H)
{
    h2blocks::Lists ls;
    renderblocks::Frame f;
    if (!h2blocks::Make(fr, ls, f, W, H))
        return false;
    std::string o = "FLB5";
    auto u32 = [&](uint32_t x) { o.append(reinterpret_cast<const char*>(&x), 4); };
    auto bytes = [&](const void* p, size_t n) { o.append(static_cast<const char*>(p), n); };
    std::vector<float> uv;
    auto layer = [&](const renderblocks::Layer& l, int li) {
        auto light = [&](const void* of, uint32_t from, uint32_t n) {
            if (!l.lit)
                return;
            uv.assign(2 * static_cast<size_t>(n), 0.0f);
            if (of)
                f.light.uv(f.light.ctx, of, li, from, n, uv.data());
            bytes(uv.data(), uv.size() * sizeof(float));
        };
        u32(l.add ? 1u : 0u), u32(l.lit ? 1u : 0u), u32(static_cast<uint32_t>(l.nBlocks));
        for (int i = 0; i < l.nBlocks; ++i)
            u32(l.blocks[i].id), u32(l.blocks[i].n), bytes(l.blocks[i].v, static_cast<size_t>(l.blocks[i].n) * renderblocks::kStride),
                light(l.blocks[i].of, l.blocks[i].from, l.blocks[i].n);
        u32(static_cast<uint32_t>(l.nLive));
        for (int i = 0; i < l.nLive; ++i)
            u32(l.liveN[i]), bytes(l.live[i], static_cast<size_t>(l.liveN[i]) * renderblocks::kStride), light(l.liveOf ? l.liveOf[i] : nullptr, 0, l.liveN[i]);
        const int runs = l.sheet ? 0 : l.nRuns;
        u32(static_cast<uint32_t>(runs));
        for (int i = 0; i < runs; ++i)
            u32(l.runs[i].live ? 1u : 0u), u32(l.runs[i].first), u32(l.runs[i].count), u32(l.runs[i].alpha), u32(l.runs[i].coat), u32(l.runs[i].pass);
    };
    u32(static_cast<uint32_t>(W)), u32(static_cast<uint32_t>(H)), u32(static_cast<uint32_t>(fr.els.size()));
    for (const h2::ElementOut& e : fr.els)
    {
        const std::string id = e.row ? e.row->id : "";
        u32(static_cast<uint32_t>(id.size())), bytes(id.data(), id.size());
    }
    u32(static_cast<uint32_t>(f.texW)), u32(static_cast<uint32_t>(f.texH)), bytes(f.texels, static_cast<size_t>(f.texW) * f.texH * 4);
    u32(static_cast<uint32_t>(f.light.w)), u32(static_cast<uint32_t>(f.light.h));
    for (int c = 0; c < h2::LightMap::kCoats; ++c)
        bytes(CoatTexels(fr.LightOf(), c), static_cast<size_t>(f.light.w) * f.light.h * 4);
    u32(f.wash.ref), u32(f.wash.fallback ? 1u : 0u), u32(f.wash.ceiling);
    layer(f.wash.list, 0);
    u32(static_cast<uint32_t>(f.count));
    for (int L = 0; L < f.count; ++L)
        layer(f.layers[L], L);
    FILE* fp = nullptr;
    if (fopen_s(&fp, path.c_str(), "wb") || !fp)
        return false;
    const bool ok = fwrite(o.data(), 1, o.size(), fp) == o.size();
    return fclose(fp) == 0 && ok;
}

inline std::vector<std::string> Cols(const std::string& line)
{
    std::vector<std::string> c;
    std::stringstream ss(line.empty() || line.back() != '\r' ? line : line.substr(0, line.size() - 1));
    for (std::string x; std::getline(ss, x, '\t');)
        c.push_back(x);
    return c;
}
// the rows that measured nothing to go by, "" none: no row at all, a frame the stand-in device refused, its texture not the
// atlas, or the repeats' counts not the same (then neither they nor a baseline's mean anything)
inline std::string Faults(const std::string& rows)
{
    const std::vector<std::string> names = Cols(kHeader);
    const auto column = [&](const char* n) { return static_cast<size_t>(std::find(names.begin(), names.end(), n) - names.begin()); };
    const size_t tex = column("tex_equal"), same = column("counts_same");
    std::string o;
    int measured = 0;
    std::stringstream ss(rows);
    for (std::string l; std::getline(ss, l);)
    {
        const std::vector<std::string> c = Cols(l);
        if (l.empty() || l[0] == '#')
            continue;
        const bool whole = c.size() == names.size();
        ++measured;
        if (!whole || c[tex] != "yes" || c[same] != "yes")
            o += !whole ? "a row cut short; "
                        : c[0] + " " + c[1] + " " + c[2] + (c[tex] == "REFUSED" ? ": a frame refused; " : c[tex] != "yes" ? ": a texture is not the atlas, or not the light map; " : ": the repeats' counts differ; ");
    }
    return measured ? o : "no row measured; ";
}
// each row of `now` against `then`'s row of the same model, size and scenario: the counts that differ, the median ms ratio (read,
// not judged: a count may move on purpose); `missing`: the rows with none to stand against
inline std::string Against(const std::string& now, const std::string& then, int& missing)
{
    missing = 0;
    std::vector<std::vector<std::string>> old;
    std::stringstream ts(then);
    for (std::string l; std::getline(ts, l);)
        if (!l.empty() && l[0] != '#' && l.rfind("model\t", 0) != 0)
            old.push_back(Cols(l));
    const std::vector<std::string> names = Cols(kHeader);
    std::string o;
    std::stringstream ns(now);
    for (std::string l; std::getline(ns, l);)
    {
        const std::vector<std::string> c = Cols(l);
        if (c.size() != names.size())
            continue;
        const std::vector<std::string>* hit = nullptr;
        for (const auto& r : old)
            if (r.size() == names.size() && r[0] == c[0] && r[1] == c[1] && r[2] == c[2])
                hit = &r;
        if (!hit)
        {
            o += c[0] + " " + c[1] + " " + c[2] + ": no row in the baseline\n", ++missing;
            continue;
        }
        std::string diff;
        for (size_t k = kExactFrom; k < names.size(); ++k)
            if (c[k] != (*hit)[k])
                diff += "  " + names[k] + " " + (*hit)[k] + " -> " + c[k];
        char b[200];
        const double was = atof((*hit)[8].c_str()), is = atof(c[8].c_str());
        snprintf(b, sizeof b, "%s %s %-8s frame ms (median) %.4f -> %.4f (x%.2f), rasters' ms %s -> %s", c[0].c_str(), c[1].c_str(), c[2].c_str(), was, is,
                 was > 0 ? is / was : 0.0, (*hit)[11].c_str(), c[11].c_str());
        o += b + (diff.empty() ? std::string("  counts as the baseline") : diff) + "\n";
    }
    return o;
}

inline std::string Machine() // the CPU's brand (the ms are this machine's)
{
    int r[4] = {};
    char brand[49] = {};
    __cpuid(r, static_cast<int>(0x80000000));
    if (static_cast<unsigned>(r[0]) >= 0x80000004u)
        for (int i = 0; i < 3; ++i)
        {
            __cpuid(r, static_cast<int>(0x80000002u + i));
            memcpy(brand + 16 * i, r, 16);
        }
    std::string s = brand;
    while (!s.empty() && s[0] == ' ')
        s.erase(0, 1);
    while (!s.empty() && s.back() == ' ')
        s.pop_back();
    return s.empty() ? std::string("unknown CPU") : s;
}
} // namespace benchtime
