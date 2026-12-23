// HUD 2's new renderer on the game's device (plan_050 unit 5): core\game\render_blocks.cpp on a fake IDirect3DDevice8,
// fed by modules\hud\src\h2_blocks.h from the renderer's frame of the bench's fight model (tests\unit\fixtures\hud2core).
// The vertices the device draws, call by call, are the plan's (flight\raster.cpp Execute's order: per layer, each draw's range of
// the kept lists end to end or of the live slots), shifted by -0.5; an unchanged frame writes no buffer byte and no texel;
// one number changing writes no kept block; a changed chrome writes only its own block's range; the device's states and
// 'SSAA' are as they were after each pass; a refused vertex buffer sends the kept lists instead (the same vertices), a
// refused texture draws nothing. The wash-out pass here is its fallback (h2_wash.h Wash::ceiling: this device gives no copy of the
// scene): first, its list once a pass with the pass's blend states (the raised ceiling MIN, then x the tint), one draw a pass as
// Cost counts it; without a cap none, the frame drawn and every state back; off; the guard refused its copy. And the boundary's routing (modules\hud\src\h2\h2_input.h): a press and the pad's focus
// make the same "target this", a stale subject is refused, the source's refusal is answered as one.
#include "../../core/game/render_blocks.h"
#include "../../modules/hud/src/h2_blocks.h"
#include "../../modules/hud/src/h2/h2_input.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/reticle_view.h"

#include "h2_layout_fixture.h"
#include "test.h"

#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace h2test
{
bool BoxFace(void*, int px, render::Raster& r);
}

namespace
{
using ul = unsigned long;
using renderblocks::Vtx;
constexpr long kFail = static_cast<long>(0x8876086Cu);

struct Obj // a buffer or a texture
{
    void** vt;
    int refs = 1;
    std::vector<unsigned char> bytes;
    int pitch = 0, w = 0, h = 0;
    struct Dev* dev = nullptr;
    int locks = 0; // (a buffer: its Locks)
};
struct Dev
{
    void** vt;
    std::map<ul, ul> rs;
    std::map<std::pair<ul, ul>, ul> tss;
    void* tex[8] = {};
    ul vs = 0, ps = 0;
    unsigned char vp[24] = {};
    void* vb = nullptr;
    unsigned stride = 0;
    std::vector<Vtx> drawn; // every drawn vertex, in order
    int draws = 0, upDraws = 0, vbDraws = 0, vbLocks = 0, texLocks = 0, texRects = 0, vbCreates = 0, texCreates = 0;
    uint64_t vbBytesLocked = 0;
    bool refuseVb = false, refuseTex = false;
    std::vector<Obj*> objs;
    // the caps GetDeviceCaps answers (D3DCAPS8's DWORDs: PrimitiveMiscCaps, Src / DestBlendCaps, AlphaCmpCaps, TextureOpCaps);
    // refuseCaps: it fails; refuseGet: GetRenderState of that state fails
    ul misc = 0x800, srcBlend = 0x1FFF, dstBlend = 0x1FFF, alphaCmp = 0xFF, texOps = 0x03FEFFFF;
    bool refuseCaps = false;
    ul refuseGet = 0;
    int capsReads = 0;
    // each draw's blend states (ALPHATESTENABLE, SRCBLEND, DESTBLEND, BLENDOP, ALPHAREF, ALPHAFUNC, TEXTUREFACTOR, stage 0
    // COLOROP, COLORARG1, stage 1 ALPHAOP, stage 2 COLOROP) and its first vertex in `drawn`; stage 2 ALPHAOP, stage 3 COLOROP
    struct Snap
    {
        ul test, src, dst, op, ref, func, tf, cop, carg, aop1, cop2;
        size_t at;
        ul aop2, cop3;
    };
    std::vector<Snap> snaps;
};
Dev* D(void* p) { return static_cast<Dev*>(p); }
Obj* O(void* p) { return static_cast<Obj*>(p); }
ul __stdcall AddRefO(void* p) { return ++O(p)->refs; }
ul __stdcall ReleaseO(void* p) { return --O(p)->refs; }
long __stdcall VbLock(void* p, unsigned off, unsigned n, unsigned char** out, ul)
{
    Obj* b = O(p);
    if (off + n > b->bytes.size())
        return kFail;
    ++b->dev->vbLocks, b->dev->vbBytesLocked += n, ++b->locks;
    return *out = b->bytes.data() + off, 0;
}
long __stdcall Unlock(void*) { return 0; }
long __stdcall TxLock(void* p, unsigned, void* lr, const void* rect, ul) // (the bits at the rectangle's top-left, as Direct3D 8's)
{
    Obj* t = O(p);
    long x0 = 0, y0 = 0, x1 = t->w, y1 = t->h;
    if (rect)
    {
        const long* r = static_cast<const long*>(rect);
        x0 = r[0], y0 = r[1], x1 = r[2], y1 = r[3];
        if (x0 < 0 || y0 < 0 || x1 > t->w || y1 > t->h || x0 >= x1 || y0 >= y1)
            return kFail;
        ++t->dev->texRects;
    }
    ++t->dev->texLocks;
    struct L
    {
        int pitch;
        unsigned char* bits;
    };
    static_cast<L*>(lr)->pitch = t->pitch, static_cast<L*>(lr)->bits = t->bytes.data() + static_cast<size_t>(y0) * t->pitch + static_cast<size_t>(x0) * 4;
    return 0;
}
long __stdcall TxUnlock(void*, unsigned) { return 0; }
void* g_vbVt[13] = {};
void* g_txVt[18] = {};

long __stdcall CreateTex(void* d, unsigned w, unsigned h, unsigned levels, ul, ul fmt, ul pool, void** out)
{
    if (D(d)->refuseTex || levels != 1 || fmt != 21 || pool != 1)
        return kFail;
    Obj* t = new Obj{g_txVt};
    t->pitch = static_cast<int>(w * 4 + 16), t->bytes.assign(static_cast<size_t>(t->pitch) * h, 0xCD), t->dev = D(d);
    t->w = static_cast<int>(w), t->h = static_cast<int>(h);
    D(d)->objs.push_back(t), ++D(d)->texCreates;
    return *out = t, 0;
}
long __stdcall CreateVB(void* d, unsigned len, ul, ul fvf, ul pool, void** out)
{
    if (D(d)->refuseVb || (fvf != renderblocks::kFvf && fvf != renderblocks::kLitFvf) || pool != 1)
        return kFail;
    Obj* b = new Obj{g_vbVt};
    b->bytes.resize(len), b->dev = D(d);
    D(d)->objs.push_back(b), ++D(d)->vbCreates;
    return *out = b, 0;
}
void Bind(void*& slot, void* r)
{
    if (r)
        ++O(r)->refs;
    if (slot)
        --O(slot)->refs;
    slot = r;
}
long __stdcall SetViewport(void* d, const void* v) { return memcpy(D(d)->vp, v, 24), 0; }
long __stdcall GetViewport(void* d, void* v) { return memcpy(v, D(d)->vp, 24), 0; }
long __stdcall SetRS(void* d, ul k, ul v) { return D(d)->rs[k] = v, 0; }
long __stdcall GetRS(void* d, ul k, ul* v)
{
    if (D(d)->refuseGet && D(d)->refuseGet == k)
        return kFail;
    return *v = D(d)->rs[k], 0;
}
long __stdcall GetCaps(void* d, void* out)
{
    Dev* x = D(d);
    ++x->capsReads;
    if (x->refuseCaps)
        return kFail;
    ul* c = static_cast<ul*>(out);
    memset(c, 0, 53 * sizeof(ul)); // (D3DCAPS8: 53 DWORDs)
    c[8] = x->misc, c[11] = x->srcBlend, c[12] = x->dstBlend, c[13] = x->alphaCmp, c[36] = x->texOps;
    c[35] = 8, c[37] = c[38] = 8; // (the light map's: coordinate sets, stages, textures at once)
    return 0;
}
// the stride the vertex format set asks for: a layer's, or a lit layer's (its light coordinates dropped from `drawn`)
unsigned StrideSet(const Dev* x) { return x->vs == renderblocks::kLitFvf ? renderblocks::kLitStride : renderblocks::kStride; }
void Took(Dev* x, const uint8_t* v, size_t n, unsigned stride)
{
    for (size_t i = 0; i < n; ++i)
        x->drawn.push_back(*reinterpret_cast<const Vtx*>(v + i * stride));
}
void Snapshot(Dev* x)
{
    auto r = [&](ul k) { return x->rs.count(k) ? x->rs[k] : 0; };
    x->snaps.push_back({r(15), r(19), r(20), r(171), r(24), r(25), r(60), x->tss[{0, 1}], x->tss[{0, 2}], x->tss[{1, 4}], x->tss[{2, 1}], x->drawn.size(), x->tss[{2, 4}], x->tss[{3, 1}]});
}
long __stdcall GetTex(void* d, ul st, void** out)
{
    *out = D(d)->tex[st];
    if (*out)
        ++O(*out)->refs;
    return 0;
}
long __stdcall SetTex(void* d, ul st, void* t) { return Bind(D(d)->tex[st], t), 0; }
long __stdcall GetTSS(void* d, ul st, ul k, ul* v) { return *v = D(d)->tss[{st, k}], 0; }
long __stdcall SetTSS(void* d, ul st, ul k, ul v)
{
    if ((k == 16 || k == 17) && v == 1)
        D(d)->rs[999] = 1; // (a POINT filter: never)
    return D(d)->tss[{st, k}] = v, 0;
}
long __stdcall DrawUP(void* d, ul type, unsigned prims, const void* v, unsigned stride)
{
    Dev* x = D(d);
    if (type != 4 || stride != StrideSet(x))
        return kFail;
    Bind(x->vb, nullptr), x->stride = 0;
    Snapshot(x);
    Took(x, static_cast<const uint8_t*>(v), prims * 3ull, stride);
    return ++x->draws, ++x->upDraws, 0;
}
long __stdcall DrawPrim(void* d, ul type, unsigned first, unsigned prims)
{
    Dev* x = D(d);
    if (type != 4 || !x->vb || x->stride != StrideSet(x) || (first + prims * 3ull) * x->stride > O(x->vb)->bytes.size())
        return kFail;
    Snapshot(x);
    Took(x, O(x->vb)->bytes.data() + static_cast<size_t>(first) * x->stride, prims * 3ull, x->stride);
    return ++x->draws, ++x->vbDraws, 0;
}
long __stdcall SetVS(void* d, ul h) { return D(d)->vs = h, 0; }
long __stdcall GetVS(void* d, ul* h) { return *h = D(d)->vs, 0; }
long __stdcall SetSS(void* d, unsigned, void* vb, unsigned stride) { return Bind(D(d)->vb, vb), D(d)->stride = stride, 0; }
long __stdcall GetSS(void* d, unsigned, void** vb, unsigned* stride)
{
    *vb = D(d)->vb, *stride = D(d)->stride;
    if (*vb)
        ++O(*vb)->refs;
    return 0;
}
long __stdcall SetPS(void* d, ul h) { return D(d)->ps = h, 0; }
long __stdcall GetPS(void* d, ul* h) { return *h = D(d)->ps, 0; }
void* g_devVt[100] = {};

void Tables()
{
    g_vbVt[1] = reinterpret_cast<void*>(AddRefO), g_vbVt[2] = reinterpret_cast<void*>(ReleaseO);
    g_vbVt[11] = reinterpret_cast<void*>(VbLock), g_vbVt[12] = reinterpret_cast<void*>(Unlock);
    g_txVt[1] = reinterpret_cast<void*>(AddRefO), g_txVt[2] = reinterpret_cast<void*>(ReleaseO);
    g_txVt[16] = reinterpret_cast<void*>(TxLock), g_txVt[17] = reinterpret_cast<void*>(TxUnlock);
    const std::pair<int, void*> dev[] = {
        {7, reinterpret_cast<void*>(GetCaps)},  {20, reinterpret_cast<void*>(CreateTex)}, {23, reinterpret_cast<void*>(CreateVB)}, {40, reinterpret_cast<void*>(SetViewport)},
        {41, reinterpret_cast<void*>(GetViewport)}, {50, reinterpret_cast<void*>(SetRS)}, {51, reinterpret_cast<void*>(GetRS)},
        {60, reinterpret_cast<void*>(GetTex)},  {61, reinterpret_cast<void*>(SetTex)},  {62, reinterpret_cast<void*>(GetTSS)},
        {63, reinterpret_cast<void*>(SetTSS)},  {70, reinterpret_cast<void*>(DrawPrim)}, {72, reinterpret_cast<void*>(DrawUP)},
        {76, reinterpret_cast<void*>(SetVS)},   {77, reinterpret_cast<void*>(GetVS)},   {83, reinterpret_cast<void*>(SetSS)},
        {84, reinterpret_cast<void*>(GetSS)},   {88, reinterpret_cast<void*>(SetPS)},   {89, reinterpret_cast<void*>(GetPS)}};
    for (const auto& e : dev)
        g_devVt[e.first] = e.second;
}
void Preset(Dev& d)
{
    d.rs[181] = 0x41415353u; // 'SSAA'
    d.rs[20] = 77, d.rs[27] = 0, d.vs = 0x142, d.ps = 9;
    d.rs[15] = 1, d.rs[24] = 0x40, d.rs[25] = 5, d.rs[60] = 0x11223344u, d.rs[171] = 2, d.rs[19] = 9; // (the wash-out pass's states: not its own)
    d.tss[{0, 16}] = 3, d.tss[{0, 1}] = 2;
}

// the plan's vertices in flight\raster.cpp Execute's order, shifted as the device gets them: the wash-out pass's list once a pass
// (`passes`), then each layer's draws; `light`: the light layers' colours under that one texel of the light map all over
// (render_blocks.cpp Bake: the colour by its colour, the alpha by twice its alpha)
std::vector<Vtx> Expected(const h2::Frame& fr, int passes, uint32_t light = 0)
{
    auto under = [&](uint32_t col, int L) {
        uint32_t lit = 0;
        for (int s = 0; s < 32; s += 8)
            lit |= std::min(255u, ((col >> s & 0xFF) * (light >> s & 0xFF) * (s == 24 ? 2 : 1) + 127) / 255) << s;
        return light && h2::LightLayer(L) ? lit : col;
    };
    std::vector<Vtx> out;
    std::vector<h2::Piece> kept, live;
    std::vector<h2::V> allKept, allLive;
    const std::vector<h2::V>& wl = fr.WashList();
    for (int p = 0; p < passes; ++p)
        for (const h2::Draw& d : fr.plan)
            if (d.wash && d.pass == h2::kPassUnder) // (a later pass's part again: over a copy alone, h2_frame.h kPassAtop)
                for (size_t i = d.first; i + 3 <= d.first + d.count && i + 3 <= wl.size(); i += 3)
                    for (int k = 0; k < 3; ++k)
                        out.push_back({wl[i + k].x - 0.5f, wl[i + k].y - 0.5f, wl[i + k].z, wl[i + k].rhw, wl[i + k].col, wl[i + k].u, wl[i + k].v});
    for (int at = 0; at < h2::kPasses * h2::kLayers; ++at) // (each pass's layers: h2_frame.h Draw::pass)
    {
        const int L = at % h2::kLayers;
        fr.Buffers(L, kept, live);
        allKept.clear(), allLive.clear();
        for (const h2::Piece& v : kept)
            allKept.insert(allKept.end(), v.v, v.v + v.n);
        for (const h2::Piece& v : live)
            allLive.insert(allLive.end(), v.v, v.v + v.n);
        for (const h2::Draw& d : fr.plan)
            if (d.layer == L && !d.wash && d.pass == at / h2::kLayers)
            {
                const std::vector<h2::V>& src = d.element >= 0 ? allKept : allLive;
                for (size_t i = d.first; i + 3 <= d.first + d.count && i + 3 <= src.size(); ++i)
                    if ((i - d.first) % 3 == 0)
                        for (int k = 0; k < 3; ++k)
                            out.push_back({src[i + k].x - 0.5f, src[i + k].y - 0.5f, src[i + k].z, src[i + k].rhw, under(src[i + k].col, L), src[i + k].u, src[i + k].v});
            }
    }
    return out;
}
// two state maps equal, a state never set reading 0 (the fake's Gets and Restore's Sets add the states they touch)
template <class K> bool Eq(const std::map<K, ul>& a, const std::map<K, ul>& b)
{
    for (const auto& e : a)
        if (e.second != (b.count(e.first) ? b.at(e.first) : 0))
            return false;
    for (const auto& e : b)
        if (e.second != (a.count(e.first) ? a.at(e.first) : 0))
            return false;
    return true;
}
bool Same(const std::vector<Vtx>& a, const std::vector<Vtx>& b) { return a.size() == b.size() && (a.empty() || !memcmp(a.data(), b.data(), a.size() * sizeof(Vtx))); }
// the device's texture texel for texel the atlas
bool TexIs(const renderblocks::Gpu& g, const h2::Atlas& at)
{
    const Obj* t = static_cast<const Obj*>(g.tex);
    const int W = h2::Atlas::kW, H = at.Height();
    if (!t || t->w != W || t->h != H || at.Texels().size() < static_cast<size_t>(W) * H)
        return false;
    for (int y = 0; y < H; ++y)
        if (memcmp(t->bytes.data() + static_cast<size_t>(y) * t->pitch, at.Texels().data() + static_cast<size_t>(y) * W, static_cast<size_t>(W) * 4))
            return false;
    return true;
}
float Flat(float, const float*) { return 1; }

bool ArchSolve(float W, float H, reticleview::Geometry& g)
{
    reticleview::Size s;
    s.W = W, s.H = H, s.fit = 1;
    return reticleview::Solve(s, false, g);
}
bool Fixture(const char* name, h2::Model& m)
{
    const std::string path = g_test.fixtures + "\\hud2core\\" + name + ".txt";
    FILE* f = nullptr;
    std::string text, err;
    if (fopen_s(&f, path.c_str(), "rb") || !f)
        return false;
    char buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        text.append(buf, n);
    fclose(f);
    return h2text::Read(text, m, err);
}
// the base look with the wash-out guard's fallback asked for: what this device, which gives no copy of the scene, draws
const h2::Look& FallbackLook()
{
    static const h2::Look k = [] {
        h2::Look l = h2::BaseLook();
        l.wash.method = h2::kWashCeiling;
        return l;
    }();
    return k;
}
bool g_setOk = true;
uint32_t g_setId = 0;
bool FakeSet(void*, uint32_t id) { return g_setId = id, g_setOk; }
} // namespace

void Test_render_blocks()
{
    Tables();
    h2::Model m;
    CHECK(Fixture("fight", m));
    m.given.situation = h2::kSitCombat; // (in calm the contact list is hidden whole, OW 1900: no row to press below)
    h2::FontSource src;
    src.raster = h2test::BoxFace;
    h2::FrameIn in;
    in.fonts = &src, in.look = &FallbackLook(), in.archSolve = ArchSolve, in.layout = &ShippedLayout();
    const int W = m.given.W, H = m.given.H;
    h2::Frame fr;
    std::string why;
    h2blocks::Lists lists;
    renderblocks::Gpu gpu;
    Dev d{g_devVt};
    Preset(d);
    const std::map<ul, ul> rs0 = d.rs;
    const auto tss0 = d.tss;
    auto frame = [&](const h2::Model& mm) {
        d.drawn.clear(), d.snaps.clear(), d.draws = d.upDraws = d.vbDraws = d.vbLocks = d.texLocks = d.texRects = 0, d.vbBytesLocked = 0;
        renderblocks::Frame bf;
        return fr.Build(mm, in, why) && h2blocks::Make(fr, lists, bf, W, H) && renderblocks::Draw(gpu, &d, bf);
    };
    // ---- the first frame: every layer laid out, the texture written once, the plan's vertices drawn
    CHECK(frame(m));
    // (the fallback: the wash-out pass first, its list once - MIN with the ceiling -, then the layers with their own states again)
    CHECK(fr.plan[0].wash && !fr.WashList().empty());
    CHECK(Same(d.drawn, Expected(fr, 1)));
    CHECK(d.draws == static_cast<int>(fr.cost.draws) && gpu.last.washDraws == 1 && gpu.last.washFallback && !*gpu.washWhy && d.capsReads == 1);
    {
        const h2::Wash& w = h2::BaseLook().wash;
        const size_t wn = fr.WashList().size();
        CHECK(d.snaps.size() >= 2 && d.snaps[1].at == wn);
        if (d.snaps.size() >= 2)
        {
            const Dev::Snap &a = d.snaps[0], &c = d.snaps[1];
            CHECK(a.test == 1 && a.ref == 31 && a.func == 7 && a.cop == 2 && a.carg == 3 && a.op == 4 && a.src == 2 && a.dst == 2 &&
                  a.tf == (0xFF000000u | w.ceiling));
            CHECK(c.test == 0 && c.op == 1 && c.src == 5 && c.cop == 4 && c.carg == 2); // (the layers' own)
        }
    }
    // (the atlas's texture and the light map's first coat, each written whole once - no light here needs a further one; its
    // light by the device's two textures)
    CHECK(d.texCreates == 2 && d.texLocks == 2 && d.texRects == 0 && d.vbCreates >= 1 && d.vbDraws > 0 && gpu.last.lightHow == 1);
    CHECK(gpu.last.lightBytes == fr.cost.lightBytes && fr.LightOf().Texels(0) && !fr.LightOf().Texels(1) && !fr.LightOf().Texels(2));
    CHECK(TexIs(gpu, fr.atlas) && gpu.last.texBytes == static_cast<uint64_t>(h2::Atlas::kW) * fr.atlas.Height() * 4);
    CHECK(Eq(d.rs, rs0) && Eq(d.tss, tss0) && d.vs == 0x142 && d.ps == 9 && !d.vb && d.rs.count(999) == 0); // (states and 'SSAA' back; no POINT)
    // ---- unchanged: no buffer byte, no texel, the same picture
    const std::vector<Vtx> first = d.drawn;
    CHECK(frame(m));
    CHECK(d.vbLocks == 0 && d.texLocks == 0 && gpu.last.layouts == 0 && Same(d.drawn, first));
    // ---- one number: no layer's kept block written (the wash-out pass's buffer at most its parts the renderer sent again);
    // the plan's vertices still
    auto layerLocks = [&]() {
        int n = 0;
        for (const Obj* o : d.objs)
            n += o != gpu.layer[renderblocks::kLayers].vb ? o->locks : 0;
        return n;
    };
    const int locks0 = layerLocks();
    h2::Model one = m;
    if (one.own.speed.Has())
        one.own.speed.v += 7;
    CHECK(frame(one));
    CHECK(gpu.last.layouts == 0 && layerLocks() == locks0 && d.vbBytesLocked <= static_cast<uint64_t>(fr.cost.sent) * renderblocks::kLitStride);
    CHECK(Same(d.drawn, Expected(fr, 1)));
    // ---- a words change in one element (the target's name): only its words block made (no kept block, no other element's),
    // written as its own ranges or its layers laid out again (its counts may change); the picture the plan's
    h2::Model named = one;
    named.target.name.Set(L"Another Name Entirely");
    CHECK(frame(named));
    int freshN = 0, wordsN = 0;
    for (const h2::ElementOut& e : fr.els)
        freshN += e.fresh, wordsN += e.freshWords;
    CHECK(freshN == 0 && wordsN == 1 && fr.Find("card") && fr.Find("card")->freshWords);
    CHECK(Same(d.drawn, Expected(fr, 1)));
    CHECK(gpu.last.layouts > 0 || gpu.last.blockWrites > 0);
    // ---- a name of the same letters (every count as it was): the card's words block written in place, its own ranges (at
    // least one block a layer it has words in; the wash-out pass's parts too), no layer laid out again, its chrome not written
    {
        h2::Model same = named;
        same.target.name.Set(L"Another Nema Entirely");
        CHECK(frame(same));
        const h2::ElementOut* card = fr.Find("card");
        CHECK(card && card->freshWords && !card->fresh && Same(d.drawn, Expected(fr, 1)));
        int layers = 0;
        for (int L = 0; card && L < h2::kLayers; ++L)
            layers += !card->words.v[L].empty();
        CHECK(layers > 0 && gpu.last.layouts == 0 && gpu.last.blockWrites >= static_cast<uint32_t>(layers) &&
              gpu.last.keptBytes >= static_cast<uint64_t>(card ? card->words.Count() : 0) * renderblocks::kStride &&
              gpu.last.keptBytes < static_cast<uint64_t>(card ? card->kept.Count() : 0) * renderblocks::kStride);
        CHECK(frame(named));
    }
    CHECK(TexIs(gpu, fr.atlas));
    // ---- new glyphs placed: only the box of texels written since the device's copy is written (one rectangle), the texture
    // still the atlas texel for texel; a texture made anew is written whole
    {
        h2::Model fresh = named;
        fresh.target.name.Set(L"Qjxz Vwkq Zyxw");
        const int creates = d.texCreates;
        const uint32_t v0 = fr.atlas.Version();
        CHECK(frame(fresh));
        CHECK(fr.atlas.Version() != v0 && gpu.last.texUploads == 1 && TexIs(gpu, fr.atlas));
        if (d.texCreates == creates)
            CHECK(d.texRects == 1 && gpu.last.texBytes < static_cast<uint64_t>(h2::Atlas::kW) * fr.atlas.Height() * 4);
        CHECK(frame(fresh) && d.texLocks == 0 && TexIs(gpu, fr.atlas)); // (unchanged: no texel)
    }
    // ---- the atlas's account of what changed: each write's box since a version, nothing for the version it is, unknown for
    // a version before it was made or before its last kChanges writes
    {
        h2::Atlas at;
        int boxes[2][4] = {}; // (the line profiles' rows, the rows below them)
        const int *box = boxes[0], *low = boxes[1];
        CHECK(!at.ChangedSince(at.Version() + 1, boxes));
        at.Begin();
        const uint32_t v0 = at.Version();
        CHECK(at.ChangedSince(v0, boxes) && box[0] == box[2] && low[0] == low[2]);
        CHECK(!at.ChangedSince(v0 - 1, boxes));
        const float k[1] = {0};
        CHECK(at.Profile(1, 0, 1, Flat, k) == 0 && at.Profile(2, 0, 1, Flat, k) == 1);
        CHECK(at.ChangedSince(v0, boxes) && box[0] == 0 && box[1] == 8 && box[2] == 2 * h2::Atlas::kProfileTexels && box[3] == 11 && low[0] == low[2]);
        CHECK(at.ChangedSince(v0 + 1, boxes) && box[0] == h2::Atlas::kProfileTexels && box[1] == 8 && box[3] == 11);
        for (uint64_t key = 3; key <= 256; ++key)
            at.Profile(key, 0, 1, Flat, k);
        h2::Atlas::Font* f = at.FontAt(20, 2, src);
        CHECK(f && at.Use(*f, L'A'));
        CHECK(at.Version() == v0 + 257 && !at.ChangedSince(v0, boxes) && at.ChangedSince(v0 + 1, boxes) && box[3] > box[1] && low[1] > h2::Atlas::kProfileRows && low[3] > low[1]);
        at.Clear();
        CHECK(!at.ChangedSince(v0 + 257, boxes));
    }
    // ---- a refused vertex buffer: the kept lists sent instead, the same vertices
    {
        renderblocks::Gpu g2;
        h2blocks::Lists l2;
        Dev d2{g_devVt};
        Preset(d2);
        d2.refuseVb = true;
        renderblocks::Frame bf;
        CHECK(h2blocks::Make(fr, l2, bf, W, H));
        CHECK(renderblocks::Draw(g2, &d2, bf) && d2.vbDraws == 0 && d2.upDraws > 0);
        CHECK(Same(d2.drawn, Expected(fr, 1)));
        CHECK(g2.last.fails > 0);
        // a refused texture: nothing drawn
        Dev d3{g_devVt};
        d3.refuseTex = true;
        renderblocks::Gpu g3;
        CHECK(!renderblocks::Draw(g3, &d3, bf) && d3.draws == 0 && *g3.why);
        renderblocks::Release(g2), renderblocks::Release(g3);
        for (Dev* x : {&d2, &d3})
            for (Obj* o : x->objs)
                delete o;
    }
    // ---- the wash-out pass on devices that cannot blend its fallback (render_blocks.cpp Ceils): no factor ONE, BLENDOP,
    // alpha test or caps, or a state it could not put back: none, and why; the frame drawn and every state back in each case
    {
        const h2::Wash& w = h2::BaseLook().wash;
        renderblocks::Frame bf;
        h2blocks::Lists l4;
        CHECK(h2blocks::Make(fr, l4, bf, W, H) && bf.wash.fallback && bf.wash.ceiling == w.ceiling && bf.wash.list.nRuns == 1 && bf.wash.ref == 31);
        struct Case
        {
            ul misc, dst, cmp;
            bool refuseCaps;
            ul refuseGet;
            int passes;
        };
        const Case cases[] = {{0x800, 0x1FFF, 0xFF, false, 0, 1}, {0x800, 0x1FFF & ~0x2ul, 0xFF, false, 0, 0}, {0, 0x1FFF, 0xFF, false, 0, 0},
                              {0x800, 0x1FFF, 0xFF & ~0x40ul, false, 0, 0}, {0x800, 0x1FFF, 0xFF, true, 0, 0}, {0x800, 0x1FFF, 0xFF, false, 60, 0}};
        for (const Case& c : cases)
        {
            Dev dx{g_devVt};
            Preset(dx);
            dx.misc = c.misc, dx.dstBlend = c.dst, dx.alphaCmp = c.cmp, dx.refuseCaps = c.refuseCaps, dx.refuseGet = c.refuseGet;
            const std::map<ul, ul> rsBefore = dx.rs;
            const auto tssBefore = dx.tss;
            renderblocks::Gpu gx;
            // (no light map on such a device: its light in the vertices' colours, here one light all over the map; to a level,
            // the rounding of its bilinear sum)
            const bool baked = c.refuseCaps || c.refuseGet;
            const std::vector<uint32_t> one(static_cast<size_t>(bf.light.w) * bf.light.h, 0x60FF8040u);
            renderblocks::Frame bx = bf;
            if (baked)
                bx.light.texels[0] = one.data();
            CHECK(renderblocks::Draw(gx, &dx, bx));
            std::vector<Vtx> want = Expected(fr, c.passes, baked ? one[0] : 0), got = dx.drawn;
            CHECK(gx.last.lightHow == (baked ? 2 : 1));
            for (size_t i = 0; baked && i < got.size() && i < want.size(); ++i)
            {
                int off = 0;
                for (int s = 0; s < 32; s += 8)
                    off = std::max(off, abs(static_cast<int>(got[i].col >> s & 0xFF) - static_cast<int>(want[i].col >> s & 0xFF)));
                got[i].col = off <= 1 ? want[i].col : got[i].col;
            }
            CHECK(Same(got, want));
            CHECK(gx.last.washDraws == static_cast<uint32_t>(c.passes) && (c.passes > 0) == gx.last.washFallback && (c.passes > 0) == !*gx.washWhy);
            if (c.passes && !dx.snaps.empty())
                CHECK(dx.snaps[0].tf == (0xFF000000u | w.ceiling) && dx.snaps[0].op == 4 && dx.snaps[0].ref == 31);
            CHECK(Eq(dx.rs, rsBefore) && Eq(dx.tss, tssBefore));
            CHECK(renderblocks::Draw(gx, &dx, bf) && dx.capsReads == 1); // (the caps read once per device)
            renderblocks::Release(gx);
            for (Obj* o : dx.objs)
                delete o;
        }
    }
    // ---- off: no pass; the guard itself with no copy of the scene given: its fallback, and why
    for (int method : {static_cast<int>(h2::kWashOff), static_cast<int>(h2::kWashNavy)})
    {
        h2::Look lk = h2::BaseLook();
        lk.wash.method = method;
        h2::FrameIn in2 = in;
        in2.look = &lk;
        h2::Frame f2;
        h2blocks::Lists l5;
        renderblocks::Gpu g5;
        Dev d5{g_devVt};
        Preset(d5);
        renderblocks::Frame b5;
        CHECK(f2.Build(m, in2, why) && h2blocks::Make(f2, l5, b5, W, H) && renderblocks::Draw(g5, &d5, b5));
        const bool guard = method == h2::kWashNavy;
        const int passes = guard ? 1 : 0;
        CHECK(Same(d5.drawn, Expected(f2, passes)) && g5.last.washDraws == static_cast<uint32_t>(passes));
        CHECK(d5.draws == static_cast<int>(f2.cost.draws) && b5.wash.fallback == guard);
        CHECK((b5.wash.over.factor != 0) == guard && !g5.last.washCopy && (*g5.copyWhy != 0) == guard);
        renderblocks::Release(g5);
        for (Obj* o : d5.objs)
            delete o;
    }
    // ---- HUD 2's data-unknown stand-in (h2_standin.h, style A over the fight with the target's range unknown): its runs drawn
    // in their light through stage 1 (MODULATE by TEXTUREFACTOR's alpha), every other run with stage 1 off, every state back;
    // a frame inside the life writes no buffer byte; a device without MODULATE draws every run but those (fails closed)
    {
        h2::StandIn sa;
        sa.style = h2::kStandGhost;
        h2::FrameIn in6 = in;
        in6.dataUnknown = &sa;
        h2::Model u = m;
        u.target.range.Clear();
        h2::Model z = u;
        z.given.scene = h2::kSceneNone, z.given.t = u.given.t - 1.0 / 60;
        for (ul texOps : {0x03FEFFFFul, 0x03FEFFFFul & ~0x8ul})
        {
            h2::Frame f6;
            h2blocks::Lists l6;
            renderblocks::Gpu g6;
            Dev d6{g_devVt};
            Preset(d6);
            d6.texOps = texOps;
            d6.tss[{2, 1}] = 4, d6.tss[{2, 4}] = 2; // (a stage 2 left on by someone: off while a light is set, put back)
            const std::map<ul, ul> rsBefore = d6.rs;
            const auto tssBefore = d6.tss;
            bool ok = f6.Build(z, in6, why);
            for (double dt : {0.0, 0.4 - 1.0 / 60, 0.4})
            {
                h2::Model x = u;
                x.given.t = u.given.t + dt;
                renderblocks::Frame b6;
                d6.drawn.clear(), d6.snaps.clear(), d6.draws = 0, d6.vbBytesLocked = 0;
                ok = ok && f6.Build(x, in6, why) && h2blocks::Make(f6, l6, b6, W, H) && renderblocks::Draw(g6, &d6, b6);
            }
            CHECK(ok && f6.Find("card") && f6.Find("card")->stand.live);
            const ul lit = static_cast<ul>(sa.peak * 255.0f + 0.5f) << 24 | 0xFFFFFFu;
            int inLight = 0, off = 0;
            for (const Dev::Snap& sn : d6.snaps)
            { // (a lit layer's stage 1 is the light map's, MODULATE2X: its light then stage 2's)
                const bool map = sn.aop1 == 5, one = map ? sn.cop2 != 1 && sn.aop2 == 4 : sn.aop1 == 4;
                inLight += one && sn.tf == lit && (map ? sn.cop3 : sn.cop2) == 1, off += !one;
            }
            if (texOps & 0x8)
                CHECK(inLight > 0 && inLight + off == static_cast<int>(d6.snaps.size()) && Same(d6.drawn, Expected(f6, 1)) && d6.draws == static_cast<int>(f6.cost.draws));
            else
                CHECK(inLight == 0 && d6.draws > 0 && d6.draws < static_cast<int>(f6.cost.draws));
            // (inside the life: its light alone, and the light map's texels; a device that cannot multiply the map in has it in the
            // vertices, written again when a texel moves: How::Baked, 9b2031e5e)
            CHECK(!(texOps & 0x8) || d6.vbBytesLocked == 0);
            CHECK(Eq(d6.rs, rsBefore) && Eq(d6.tss, tssBefore));
            renderblocks::Release(g6);
            for (Obj* o : d6.objs)
                delete o;
        }
    }
    // ---- the boundary: a press on a row and the pad's Select on the same row make the same action
    {
        const h2::ElementOut* list = fr.Find("list");
        CHECK(list && !list->hits.empty());
        if (list && list->hits.size() >= 2)
        {
            const h2::HitBox& h1 = list->hits[1];
            h2::InputEvents ev;
            ev.presses.push_back({(h1.x0 + h1.x1) / 2, (h1.y0 + h1.y1) / 2});
            h2::Focus focus;
            std::vector<h2::Action> acts;
            h2::Route(fr, ev, focus, acts);
            CHECK(acts.size() == 1 && acts[0].kind == h2::ActionKind::Target && acts[0].subject == h1.subject);
            h2::InputEvents pad;
            pad.pad = {h2::PadCommand::Down, h2::PadCommand::Down, h2::PadCommand::Up, h2::PadCommand::Down, h2::PadCommand::Select};
            h2::Route(fr, pad, focus, acts); // (the first command focuses the first box, Down the second, Up back, Down again)
            CHECK(acts.size() == 1 && acts[0].subject == h1.subject && focus.element == "list" && focus.subject == h1.subject);
            g_setOk = true, g_setId = 0;
            CHECK(h2::PerformTarget(named, acts[0], FakeSet, nullptr).answer == h2::Answer::Done && g_setId == h1.subject);
            g_setOk = false;
            const h2::Outcome refused = h2::PerformTarget(named, acts[0], FakeSet, nullptr);
            CHECK(refused.answer == h2::Answer::Refused && refused.why.find("refused by the source") == 0);
            h2::Action stale = acts[0];
            stale.subject = 0x7FFFFFF1u;
            g_setId = 0;
            const h2::Outcome st = h2::PerformTarget(named, stale, FakeSet, nullptr);
            CHECK(st.answer == h2::Answer::Refused && st.why.find("stale") == 0 && g_setId == 0); // (never handed to the source)
        }
    }
    renderblocks::Release(gpu);
    int leaked = 0;
    for (Obj* o : d.objs)
        leaked += o->refs != 0, delete o;
    CHECK(leaked == 0);
}

namespace
{
// n quads as the painter writes one (h2_paint.cpp Quad: a b c, a c d), side by side from x0, in one colour
std::vector<Vtx> Quads(int n, float x0, uint32_t col)
{
    std::vector<Vtx> v;
    for (int i = 0; i < n; ++i)
    {
        const float x = x0 + 10.0f * static_cast<float>(i);
        const Vtx a{x, 0, 0, 1, col, 0, 0}, b{x + 8, 0, 0, 1, col, 1, 0}, c{x + 8, 8, 0, 1, col, 1, 1}, d{x, 8, 0, 1, col, 0, 1};
        v.insert(v.end(), {a, b, c, a, c, d});
    }
    return v;
}
// a frame made by hand: one layer of the given blocks, its runs, a white 4 x 4 texture
struct Hand
{
    std::vector<std::vector<Vtx>> lists;
    std::vector<uint32_t> stamps;
    std::vector<renderblocks::Block> blocks;
    std::vector<renderblocks::Run> runs;
    std::vector<uint32_t> tex = std::vector<uint32_t>(16, 0xFFFFFFFFu);
    renderblocks::Frame Make()
    {
        blocks.clear();
        for (size_t i = 0; i < lists.size(); ++i)
            blocks.push_back({static_cast<uint32_t>(i), stamps[i], lists[i].data(), static_cast<uint32_t>(lists[i].size())});
        renderblocks::Frame f;
        f.count = 1, f.layers[0].blocks = blocks.data(), f.layers[0].nBlocks = static_cast<int>(blocks.size());
        f.layers[0].runs = runs.data(), f.layers[0].nRuns = static_cast<int>(runs.size());
        f.texels = tex.data(), f.texW = f.texH = 4, f.texVersion = 1, f.W = 640, f.H = 480;
        return f;
    }
    // the runs' vertices of the blocks end to end, shifted as the device gets them
    std::vector<Vtx> Want() const
    {
        std::vector<Vtx> all, out;
        for (const auto& l : lists)
            all.insert(all.end(), l.begin(), l.end());
        for (const renderblocks::Run& r : runs)
            for (uint32_t i = r.first; i < r.first + r.count - r.count % 3 && i < all.size(); ++i)
                out.push_back({all[i].x - 0.5f, all[i].y - 0.5f, all[i].z, all[i].rhw, all[i].col, all[i].u, all[i].v});
        return out;
    }
};
void Reset(Dev& d)
{
    d.drawn.clear(), d.snaps.clear(), d.draws = d.upDraws = d.vbDraws = d.vbLocks = d.texLocks = d.texRects = 0;
    d.vbBytesLocked = 0;
}
int Leaks(Dev& d)
{
    int n = 0;
    for (Obj* o : d.objs)
        n += o->refs != 0, delete o;
    d.objs.clear();
    return n;
}
} // namespace

// A plain layer laid out again: the blocks before the first that differs stand in the buffer and are not written again, the rest
// is; the device draws the frame's own vertices each time
void Test_render_blocks_prefix()
{
    Tables();
    constexpr uint64_t kV = sizeof(Vtx);
    Dev d{g_devVt};
    Preset(d);
    renderblocks::Gpu g;
    Hand h;
    h.lists = {Quads(3, 0, 0xFF0000FFu), Quads(2, 100, 0xFF00FF00u), Quads(1, 200, 0xFFFF0000u)};
    h.stamps = {1, 2, 3}, h.runs = {{false, 0, 36}};
    const auto draw = [&](uint32_t layouts, int locks, uint64_t bytes) {
        Reset(d);
        const renderblocks::Frame f = h.Make();
        return renderblocks::Draw(g, &d, f) && Same(d.drawn, h.Want()) && g.last.layouts == layouts && d.vbLocks == locks && d.vbBytesLocked == bytes && g.last.keptBytes == bytes;
    };
    CHECK(draw(1, 1, 36 * kV));
    CHECK(draw(0, 0, 0)); // (nothing changed)
    // the middle block another length: the first stands, the two after it are written
    h.lists[1] = Quads(4, 100, 0xFF00FF00u), h.stamps[1] = 4, h.runs = {{false, 0, 48}};
    CHECK(draw(1, 1, 30 * kV));
    // a block more at the end: it alone
    h.lists.push_back(Quads(2, 300, 0xFF123456u)), h.stamps.push_back(5u), h.runs = {{false, 0, 60}};
    CHECK(draw(1, 1, 12 * kV));
    // the layer shrank to its first two blocks: laid out again, nothing written
    h.lists.resize(2), h.stamps.resize(2), h.runs = {{false, 0, 42}};
    CHECK(draw(1, 0, 0));
    // and grew again: the two stand, the third is written
    h.lists.push_back(Quads(1, 200, 0xFF808080u)), h.stamps.push_back(6u), h.runs = {{false, 0, 48}};
    CHECK(draw(1, 1, 6 * kV));
    // the first block's stamp moved as the last one's length did: no prefix, all of it
    h.stamps[0] = 7, h.lists[2] = Quads(2, 200, 0xFF808080u), h.stamps[2] = 8, h.runs = {{false, 0, 54}};
    CHECK(draw(1, 1, 54 * kV));
    // past the buffer's room (4,096 vertices): a new buffer, all of it
    h.lists.push_back(Quads(800, 0, 0xFFFFFFFFu)), h.stamps.push_back(9u), h.runs = {{false, 0, 54 + 4800}};
    CHECK(draw(1, 1, (54 + 4800) * kV));
    renderblocks::Release(g);
    CHECK(Leaks(d) == 0);
}
