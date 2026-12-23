// A 2D pass's device states kept and put back without a state block (render_state.h says which and why).
#include "render_state.h"

namespace renderstate
{
Stats g_stats;

namespace
{
template <typename R, typename... A> R Vt(void* obj, int slot, A... a)
{
    using F = R(__stdcall*)(void*, A...);
    return reinterpret_cast<F>((*static_cast<void***>(obj))[slot])(obj, a...);
}
void Rel(void*& o)
{
    if (o)
        Vt<unsigned long>(o, 2);
    o = nullptr;
}
bool Ok(long hr) { return hr >= 0; }
// IDirect3DDevice8 slots (d3d8.h order; as render.cpp and tools\bench\classic\drawer8.cpp)
enum : int
{
    SetViewport = 40, GetViewport = 41, SetRenderState = 50, GetRenderState = 51, GetTexture = 60, SetTexture = 61, GetTextureStageState = 62, SetTextureStageState = 63,
    SetVertexShader = 76, GetVertexShader = 77, SetStreamSource = 83, GetStreamSource = 84,
    SetPixelShader = 88, GetPixelShader = 89,
};
void Drop(Saved& s) { Rel(s.tex[0]), Rel(s.tex[1]), Rel(s.vb); }
// every state read; the place of the first refused (0: none)
uint32_t ReadAll(Saved& s, void* dev)
{
    for (int i = 0; i < kRsN; ++i)
        if (!Ok(Vt<long>(dev, GetRenderState, kRs[i], &s.rs[i])))
            return 1 + i;
    uint32_t at = 1 + kRsN;
    for (int i = 0; i < kTss0N; ++i, ++at)
        if (!Ok(Vt<long>(dev, GetTextureStageState, 0ul, kTss0[i], &s.tss0[i])))
            return at;
    for (int i = 0; i < kTss1N; ++i, ++at)
        if (!Ok(Vt<long>(dev, GetTextureStageState, 1ul, kTss1[i], &s.tss1[i])))
            return at;
    for (unsigned long st = 0; st < 2; ++st, ++at)
        if (!Ok(Vt<long>(dev, GetTexture, st, &s.tex[st])))
            return at;
    if (!Ok(Vt<long>(dev, GetVertexShader, &s.vs)))
        return at;
    if (!Ok(Vt<long>(dev, GetPixelShader, &s.ps)))
        return at + 1;
    if (!Ok(Vt<long>(dev, GetViewport, static_cast<void*>(&s.vp))))
        return at + 2;
    if ((s.what & kStream0) && !Ok(Vt<long>(dev, GetStreamSource, 0u, &s.vb, &s.stride)))
        return at + 3;
    return 0;
}
} // namespace

bool Save(Saved& s, void* dev, uint32_t what)
{
    s = Saved();
    s.dev = dev, s.what = what;
    if (!dev)
        return false;
    if (const uint32_t refused = ReadAll(s, dev))
    {
        Drop(s); // (the references the Gets before the refused one took)
        g_stats.refusedGet = g_stats.refusedGet ? g_stats.refusedGet : refused;
        return ++g_stats.refused, false;
    }
    return ++g_stats.saves, s.kept = true;
}

void Restore(Saved& s)
{
    void* dev = s.dev;
    if (s.kept)
    {
        // (the stage states first: a wrapper's side effects of a filter's Set - dxwrapper's MULTISAMPLEANTIALIAS - are
        // overwritten by the render states after)
        for (int i = 0; i < kTss0N; ++i)
            Vt<long>(dev, SetTextureStageState, 0ul, kTss0[i], s.tss0[i]);
        for (int i = 0; i < kTss1N; ++i)
            Vt<long>(dev, SetTextureStageState, 1ul, kTss1[i], s.tss1[i]);
        for (int i = 0; i < kRsN; ++i)
            Vt<long>(dev, SetRenderState, kRs[i], s.rs[i]);
        Vt<long>(dev, SetTexture, 0ul, s.tex[0]);
        Vt<long>(dev, SetTexture, 1ul, s.tex[1]);
        Vt<long>(dev, SetVertexShader, s.vs);
        Vt<long>(dev, SetPixelShader, s.ps);
        Vt<long>(dev, SetViewport, static_cast<const void*>(&s.vp));
        if (s.what & kStream0)
            Vt<long>(dev, SetStreamSource, 0u, s.vb, s.stride);
    }
    Drop(s);
    s = Saved();
}
} // namespace renderstate
