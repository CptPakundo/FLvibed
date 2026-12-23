// A 2D pass's state keeping without a state block (core\game\render_state.cpp) on a fake IDirect3DDevice8: every kept state
// back as it was, every reference given back, the indices never touched, a refused Get keeps nothing, says so and
// moves nothing (the pass draws nothing); never a state block. And the draw kit's own pass (core\ui\hud2_kit_d3d8.cpp Submit: no state block) on
// the same device: every drawable layer in order, 'SSAA' off for them, the alpha kept when asked, the device as it was after.
#include "../../core/game/render_state.h"

// (the game's back end under a name of its own: the program's one is the bench's, tools\bench\kitlist.cpp)
#define backend backend_d3d8
#include "../../core/ui/hud2_kit_d3d8.cpp"
#undef backend

#include "test.h"

#include <cstring>
#include <map>
#include <set>
#include <vector>

// what that back end asks of the game beside the device: nothing the pass needs
namespace render
{
void SetDevice(void*) {}
void FreeFont(Font&) {}
bool BuildFont(Font&, const wchar_t*, int, int, const std::wstring&) { return false; }
u32 LettersTaken() { return 0; }
bool BuildFace(Font&, const FaceAsk&, const std::wstring&) { return false; }
const Font* FontOfTexture(const void*) { return nullptr; }
std::string FontPrintOf(const Font&) { return std::string(); }
} // namespace render
namespace flicons
{
bool Uv(Icon, float, void**, float*) { return false; }
} // namespace flicons

namespace
{
using ul = unsigned long;
struct Res // a texture / buffer: only its references
{
    void** vt;
    int refs = 1;
};
struct State
{
    std::map<ul, ul> rs;
    std::map<std::pair<ul, ul>, ul> tss;
    void* tex[8] = {};
    ul vs = 0, ps = 0;
    renderstate::Viewport vp = {};
    void* vb = nullptr;
    unsigned stride = 0;
    bool operator==(const State& o) const
    {
        return rs == o.rs && tss == o.tss && !memcmp(tex, o.tex, sizeof tex) && vs == o.vs && ps == o.ps && !memcmp(&vp, &o.vp, sizeof vp) &&
               vb == o.vb && stride == o.stride;
    }
};
struct Draw // a DrawPrimitiveUP and what it was drawn with
{
    const void* v;
    ul verts;
    void* tex;
    ul colorop, ssaa, write, vs;
    renderstate::Viewport vp;
};
struct Dev
{
    void** vt;
    State s;
    std::set<int> refuse; // refused Get slots
    ul refuseRs = 0;      // a refused render state's Get
    std::vector<Draw> draws;
};
Dev* D(void* p) { return static_cast<Dev*>(p); }
Res* R(void* p) { return static_cast<Res*>(p); }
void AddRef(void* r)
{
    if (r)
        ++R(r)->refs;
}
void Bind(void*& slot, void* r)
{
    AddRef(r);
    if (slot)
        --R(slot)->refs;
    slot = r;
}
constexpr long kFail = static_cast<long>(0x8876086Cu); // D3DERR_INVALIDCALL

ul __stdcall ResAddRef(void* p) { return ++R(p)->refs; }
ul __stdcall ResRelease(void* p) { return --R(p)->refs; }
void* g_resVt[4] = {};

long __stdcall SetViewport(void* d, const void* v) { return memcpy(&D(d)->s.vp, v, sizeof(renderstate::Viewport)), 0; }
long __stdcall GetViewport(void* d, void* v) { return D(d)->refuse.count(41) ? kFail : (memcpy(v, &D(d)->s.vp, sizeof(renderstate::Viewport)), 0); }
long __stdcall SetRS(void* d, ul k, ul v) { return D(d)->s.rs[k] = v, 0; }
long __stdcall GetRS(void* d, ul k, ul* v) { return D(d)->refuseRs == k ? kFail : (*v = D(d)->s.rs[k], 0); }
long __stdcall GetTex(void* d, ul st, void** out) { return D(d)->refuse.count(60) ? kFail : (*out = D(d)->s.tex[st], AddRef(*out), 0); }
long __stdcall SetTex(void* d, ul st, void* t) { return Bind(D(d)->s.tex[st], t), 0; }
long __stdcall GetTSS(void* d, ul st, ul k, ul* v) { return *v = D(d)->s.tss[{st, k}], 0; }
long __stdcall SetTSS(void* d, ul st, ul k, ul v)
{
    if (st == 0 && (k == 16 || k == 17))
        D(d)->s.rs[161] = v == 1 ? 0 : 1; // (dxwrapper's MULTISAMPLEANTIALIAS: off at a point filter, on at another)
    return D(d)->s.tss[{st, k}] = v, 0;
}
long __stdcall DrawUP(void* d, ul type, unsigned prims, const void* at, unsigned stride)
{
    Dev* v = D(d);
    if (type != 4 || stride != 28)
        return kFail;
    Bind(v->s.vb, nullptr), v->s.stride = 0; // (Direct3D 8: stream 0 is NULL after DrawPrimitiveUP)
    v->draws.push_back({at, prims * 3, v->s.tex[0], v->s.tss[{0, 1}], v->s.rs[181], v->s.rs[168], v->s.vs, v->s.vp});
    return 0;
}
long __stdcall SetVS(void* d, ul h) { return D(d)->s.vs = h, 0; }
long __stdcall GetVS(void* d, ul* h) { return *h = D(d)->s.vs, 0; }
long __stdcall SetSS(void* d, unsigned, void* vb, unsigned stride) { return Bind(D(d)->s.vb, vb), D(d)->s.stride = stride, 0; }
long __stdcall GetSS(void* d, unsigned, void** vb, unsigned* stride) { return *vb = D(d)->s.vb, AddRef(*vb), *stride = D(d)->s.stride, 0; }
long __stdcall SetPS(void* d, ul h) { return D(d)->s.ps = h, 0; }
long __stdcall GetPS(void* d, ul* h) { return *h = D(d)->s.ps, 0; }
void* g_devVt[100] = {}; // (SetIndices 85, GetIndices 86 and the state blocks' 52 to 57 stay null: a call to one ends the test)

void Tables()
{
    g_resVt[1] = reinterpret_cast<void*>(ResAddRef), g_resVt[2] = reinterpret_cast<void*>(ResRelease);
    const std::pair<int, void*> dev[] = {
        {40, reinterpret_cast<void*>(SetViewport)}, {41, reinterpret_cast<void*>(GetViewport)}, {50, reinterpret_cast<void*>(SetRS)},
        {51, reinterpret_cast<void*>(GetRS)},       {60, reinterpret_cast<void*>(GetTex)},      {61, reinterpret_cast<void*>(SetTex)},
        {62, reinterpret_cast<void*>(GetTSS)},      {63, reinterpret_cast<void*>(SetTSS)},      {76, reinterpret_cast<void*>(SetVS)},
        {77, reinterpret_cast<void*>(GetVS)},       {83, reinterpret_cast<void*>(SetSS)},       {84, reinterpret_cast<void*>(GetSS)},
        {88, reinterpret_cast<void*>(SetPS)},       {89, reinterpret_cast<void*>(GetPS)},       {72, reinterpret_cast<void*>(DrawUP)}};
    for (const auto& e : dev)
        g_devVt[e.first] = e.second;
}

// a game-like state: values no pass sets, a buffer on stream 0, textures
void Preset(Dev& d, Res& t0, Res& t1, Res& vb)
{
    for (ul k : renderstate::kRs)
        d.s.rs[k] = 100 + k;
    d.s.rs[60] = 0x12345678; // (a state outside the list)
    for (ul k : renderstate::kTss0)
        d.s.tss[{0, k}] = 200 + k;
    for (ul k : renderstate::kTss1)
        d.s.tss[{1, k}] = 300 + k;
    Bind(d.s.tex[0], &t0), Bind(d.s.tex[1], &t1), Bind(d.s.vb, &vb);
    d.s.stride = 32, d.s.vs = 0x142, d.s.ps = 7, d.s.vp = {8, 8, 100, 50, 0.1f, 0.9f};
}
void Unbind(Dev& d) { Bind(d.s.tex[0], nullptr), Bind(d.s.tex[1], nullptr), Bind(d.s.vb, nullptr); }

// ---- the kit's pass
void KitPass()
{
    namespace kit = hud2kit;
    constexpr ul kSsaa = 0x41415353u; // 'SSAA', as dxwrapper's BeginScene leaves state 181
    Res font{g_resVt}, icon{g_resVt};
    kit::Layer l[kit::LAll];
    l[kit::LShape].v.resize(9), l[kit::LShape].tex = &font;
    l[kit::LIconBig].v.resize(6), l[kit::LIconBig].tex = &icon;
    l[kit::LIconSmall].tex = &icon;   // empty: not drawn
    l[kit::LTextSmall].v.resize(3);   // no texture: not drawn
    l[kit::LTextBig].v.resize(12), l[kit::LTextBig].tex = &font;
    l[kit::LShip].v.resize(3), l[kit::LShip].tex = &icon;
    const int order[] = {kit::LShape, kit::LIconBig, kit::LTextBig, kit::LShip};
    // run 0: 'SSAA' on and the alpha written; 1: the alpha kept; 2: another value in 181, never touched; 3: a read refused: nothing
    // drawn, nothing moved
    for (int run = 0; run < 4; ++run)
    {
        const bool keep = run == 1 || run == 3;
        Dev d{g_devVt};
        Res t0{g_resVt}, t1{g_resVt}, vb{g_resVt};
        Preset(d, t0, t1, vb);
        d.s.rs[181] = run == 2 ? 5 : kSsaa;
        d.refuseRs = run == 3 ? 27 : 0;
        const State before = d.s;
        u32 calls = 10; // (counted on)
        kit::backend_d3d8::Bind(&d);
        kit::backend_d3d8::Submit(l, kit::LAll, 1280, 800, keep, calls);
        kit::backend_d3d8::Bind(nullptr);
        CHECK(run == 3 ? calls == 10 && d.draws.empty() : calls == 14 && d.draws.size() == 4);
        for (size_t i = 0; i < d.draws.size() && i < 4; ++i)
        {
            const Draw& x = d.draws[i];
            const kit::Layer& from = l[order[i]];
            CHECK(x.v == from.v.data() && x.verts == from.v.size() && x.tex == from.tex);
            CHECK(x.colorop == (kit::IconLayer(order[i]) ? 3u : 4u)); // (an icon: the vertex's colour alone)
            CHECK(x.ssaa == (run == 2 ? 5u : 0u) && x.write == (keep ? 0x7u : 0xFu) && x.vs == 0x144);
            CHECK(x.vp.x == 0 && x.vp.y == 0 && x.vp.w == 1280 && x.vp.h == 800);
        }
        CHECK(d.s == before); // (181 too)
        CHECK(font.refs == 1 && icon.refs == 1 && t0.refs == 2 && t1.refs == 2 && vb.refs == 2);
        Unbind(d);
    }
}
} // namespace

void Test_render_state()
{
    Tables();
    using namespace renderstate;
    // ---- Save / Restore: every kept state and reference back
    {
        Dev d{g_devVt};
        Res t0{g_resVt}, t1{g_resVt}, vb{g_resVt}, other{g_resVt};
        Preset(d, t0, t1, vb);
        const State before = d.s;
        const int r0 = t0.refs, r1 = t1.refs, rv = vb.refs;
        g_stats = Stats();
        Saved s;
        Save(s, &d, kStream0);
        CHECK(s.kept && g_stats.saves == 1 && g_stats.refused == 0);
        CHECK(t0.refs == r0 + 1 && vb.refs == rv + 1); // (the Gets' references held until Restore)
        for (ul k : kRs)
            d.s.rs[k] = 1;
        for (ul k : kTss0)
            d.s.tss[{0, k}] = 1;
        for (ul k : kTss1)
            d.s.tss[{1, k}] = 1;
        Bind(d.s.tex[0], &other), Bind(d.s.tex[1], nullptr), Bind(d.s.vb, &other);
        d.s.stride = 28, d.s.vs = 0x144, d.s.ps = 0, d.s.vp = {0, 0, 640, 480, 0, 1};
        Restore(s);
        CHECK(d.s == before);
        CHECK(t0.refs == r0 && t1.refs == r1 && vb.refs == rv && other.refs == 1);
        CHECK(!s.kept && s.dev == nullptr);
        Unbind(d);
    }
    // ---- a refused Get, at any place: nothing kept, the earlier Gets' references given back, counted, the device as it was
    {
        Dev d{g_devVt};
        Res t0{g_resVt}, t1{g_resVt}, vb{g_resVt};
        Preset(d, t0, t1, vb);
        const State before = d.s;
        const int r0 = t0.refs, r1 = t1.refs, rv = vb.refs;
        d.refuse.insert(41); // GetViewport (after the textures' Gets)
        g_stats = Stats();
        Saved s;
        CHECK(!Save(s, &d, kStream0) && !s.kept && g_stats.refused == 1 && g_stats.saves == 0 && t0.refs == r0);
        CHECK(g_stats.refusedGet == static_cast<uint32_t>(kRsN + kTss0N + kTss1N + 2 + 2 + 1));
        Restore(s);
        CHECK(d.s == before && s.dev == nullptr);
        d.refuse.clear(), d.refuseRs = 7;
        CHECK(!Save(s, &d, kStream0) && g_stats.refused == 2);
        CHECK(g_stats.refusedGet == static_cast<uint32_t>(kRsN + kTss0N + kTss1N + 2 + 2 + 1)); // (the first kept)
        CHECK(!Save(s, nullptr, 0));
        d.refuseRs = 0;
        CHECK(Save(s, &d, kStream0) && g_stats.saves == 1);
        Restore(s);
        CHECK(d.s == before && t0.refs == r0 && t1.refs == r1 && vb.refs == rv);
        Unbind(d);
    }
    KitPass();
}
