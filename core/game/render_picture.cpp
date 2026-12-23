// A picture the game draws into a texture of ours: render_picture.h.
#include "game/render_picture.h"

#include "game/render_state.h"

namespace renderpicture
{
namespace
{
template <typename R, typename... A> R Vt(void* obj, int slot, A... a)
{
    void** vt = *static_cast<void***>(obj);
    return reinterpret_cast<R(__stdcall*)(void*, A...)>(vt[slot])(obj, a...);
}
bool Ok(long hr) { return hr >= 0; }
void Rel(void*& o)
{
    if (o)
        Vt<unsigned long>(o, 2);
    o = nullptr;
}
enum : int // IDirect3DDevice8 (d3d8.h order); IDirect3DSurface8 / IDirect3DTexture8
{
    CreateTexture = 20, CreateRenderTarget = 25, CreateDepthStencilSurface = 26, CopyRects = 28, SetRenderTarget = 31, GetRenderTarget = 32,
    GetDepthStencilSurface = 33, Clear = 36, SetViewport = 40, GetViewport = 41, SetRenderState = 50, GetRenderState = 51, GetTexture = 60, SetTexture = 61,
    GetTextureStageState = 62, SetTextureStageState = 63, DrawPrimitiveUP = 72, SetVertexShader = 76, SetPixelShader = 88,
    SurfaceGetDesc = 8, TextureGetSurfaceLevel = 15,
};
constexpr int kFormat = 0, kMultiSample = 5; // D3DSURFACE_DESC's words
constexpr unsigned long kA8R8G8B8 = 21, kColourWrite = 168, kFactor = 60;

struct Vertex // XYZRHW | DIFFUSE | SPECULAR | TEX4: every stage reads the one picture at the same place
{
    float x, y, z, rhw;
    uint32_t col, spec;
    float uv[8];
};
constexpr unsigned long kFvf = 0x004 | 0x040 | 0x080 | 0x400;

uint32_t Byte(float x) { return x <= 0 ? 0u : x >= 1 ? 255u : static_cast<uint32_t>(x * 255.0f + 0.5f); }

void Quad(Vertex* v, int w, int h, float z, uint32_t col, uint32_t spec)
{
    const float x[6] = {0, 1, 1, 0, 1, 0}, y[6] = {0, 0, 1, 0, 1, 1};
    for (int i = 0; i < 6; ++i)
    {
        v[i] = {x[i] * static_cast<float>(w) - 0.5f, y[i] * static_cast<float>(h) - 0.5f, z, 1, col, spec, {}};
        for (int k = 0; k < 8; ++k)
            v[i].uv[k] = k % 2 ? y[i] : x[i];
    }
}

bool Make(Picture& p, void* dev, int w, int h)
{
    if (p.dev == dev && p.w == w && p.h == h && p.depth && p.tex[1])
        return true;
    if (p.dev == dev)
        Release(p);
    p.colour = p.depth = p.tex[0] = p.tex[1] = p.soft[0] = p.soft[1] = p.shown = nullptr; // (another device's are gone with it)
    uint32_t colour[8] = {}, depth[8] = {};
    if (!Ok(Vt<long>(p.backColour, SurfaceGetDesc, static_cast<void*>(colour))) || !Ok(Vt<long>(p.backDepth, SurfaceGetDesc, static_cast<void*>(depth))))
        return p.why = "the back buffer's description", false;
    p.dev = dev, p.w = w, p.h = h;
    const unsigned uw = static_cast<unsigned>(w), uh = static_cast<unsigned>(h);
    const unsigned long ms = colour[kMultiSample];
    const bool ok = Ok(Vt<long>(dev, CreateRenderTarget, uw, uh, kA8R8G8B8, ms, 0, &p.colour)) && p.colour &&
                    Ok(Vt<long>(dev, CreateDepthStencilSurface, uw, uh, static_cast<unsigned long>(depth[kFormat]), ms, &p.depth)) && p.depth &&
                    Ok(Vt<long>(dev, CreateTexture, uw, uh, 1u, 1ul /*USAGE_RENDERTARGET*/, kA8R8G8B8, 0ul /*POOL_DEFAULT*/, &p.tex[0])) && p.tex[0] &&
                    Ok(Vt<long>(dev, CreateTexture, uw, uh, 1u, 1ul, kA8R8G8B8, 0ul, &p.tex[1])) && p.tex[1];
    if (ok)
        return ++p.made, true;
    Release(p);
    return p.why = "our surfaces refused", false;
}

// `tex`'s level 0 (a reference: the caller's to give back)
void* Level(void* tex)
{
    void* s = nullptr;
    return Ok(Vt<long>(tex, TextureGetSurfaceLevel, 0u, &s)) ? s : nullptr;
}

// what no depth covers cleared to nothing (the plate behind the head): one quad at the far plane, drawn where the depth is
// still the clear's
bool ClearUncovered(Picture& p)
{
    auto rs = [&](unsigned long s, unsigned long v) { Vt<long>(p.dev, SetRenderState, s, v); };
    auto tss = [&](unsigned long st, unsigned long t, unsigned long v) { Vt<long>(p.dev, SetTextureStageState, st, t, v); };
    rs(7, 1), rs(23, 4 /*LESSEQUAL*/), rs(14, 0), rs(27, 0), rs(kColourWrite, 0xF);
    tss(0, 1, 2 /*SELECTARG1*/), tss(0, 2, 0 /*DIFFUSE*/), tss(0, 4, 2), tss(0, 5, 0), tss(1, 1, 1 /*DISABLE*/), tss(1, 4, 1);
    Vertex v[6];
    Quad(v, p.w, p.h, 1, 0, 0);
    ++p.draws;
    return Ok(Vt<long>(p.dev, DrawPrimitiveUP, 4ul, 2u, static_cast<const void*>(v), static_cast<unsigned>(sizeof(Vertex))));
}

// the light form: each quad turns one channel c of the picture into min(1, c x gain) in every channel - stage 0 half of it on
// a half (the factor's alpha), stage 1 the dot product that picks the channel (its vector the quad's diffuse), stage 2 the
// gain (the specular, x 4) - and stage 3 mixes the coverage into the alpha by `core` (the diffuse's alpha); the three kept by
// their maximum
bool LightForm(Picture& p, const Form& f)
{
    auto rs = [&](unsigned long s, unsigned long v) { Vt<long>(p.dev, SetRenderState, s, v); };
    auto tss = [&](unsigned long st, unsigned long t, unsigned long v) { Vt<long>(p.dev, SetTextureStageState, st, t, v); };
    constexpr unsigned long kDiffuse = 0, kCurrent = 1, kTexture = 2, kTFactor = 3, kSpecular = 4, kSelect1 = 2, kSelect2 = 3, kModulate4x = 6,
                            kBlendDiffuseAlpha = 12, kBlendFactorAlpha = 14, kDot3 = 24;
    rs(7, 0), rs(14, 0), rs(27, 1), rs(19, 2), rs(20, 2), rs(171, 5 /*MAX*/), rs(kColourWrite, 0xF), rs(kFactor, 0x80FFFFFFu);
    tss(0, 1, kBlendFactorAlpha), tss(0, 2, kTexture), tss(0, 3, kTFactor), tss(0, 4, kSelect1), tss(0, 5, kTFactor);
    tss(1, 1, kDot3), tss(1, 2, kCurrent), tss(1, 3, kDiffuse), tss(1, 4, kSelect2), tss(1, 5, kCurrent), tss(1, 6, kCurrent);
    tss(2, 1, kModulate4x), tss(2, 2, kCurrent), tss(2, 3, kSpecular), tss(2, 4, kModulate4x), tss(2, 5, kCurrent), tss(2, 6, kSpecular);
    tss(3, 1, kSelect1), tss(3, 2, kCurrent), tss(3, 4, kBlendDiffuseAlpha), tss(3, 5, kTexture), tss(3, 6, kCurrent);
    tss(4, 1, 1), tss(4, 4, 1);
    for (unsigned long st : {0ul, 3ul})
    {
        Vt<long>(p.dev, SetTexture, st, p.tex[0]);
        tss(st, 11, 0), tss(st, 24, 0), tss(st, 13, 3), tss(st, 14, 3), tss(st, 16, 2), tss(st, 17, 2), tss(st, 18, 0);
    }
    const uint32_t core = Byte(f.core) << 24, gain = Byte(f.gain / 4) * 0x01010101u;
    Vertex v[18];
    Quad(v, p.w, p.h, 0, core | 0xFF8080u, gain), Quad(v + 6, p.w, p.h, 0, core | 0x80FF80u, gain), Quad(v + 12, p.w, p.h, 0, core | 0x8080FFu, gain);
    ++p.draws;
    return Ok(Vt<long>(p.dev, DrawPrimitiveUP, 4ul, 6u, static_cast<const void*>(v), static_cast<unsigned>(sizeof(Vertex))));
}

// the states of stages 1 to 4 our draws move that render_state.h does not keep
constexpr unsigned long kStages[] = {1, 2, 3, 4}, kStageStates[] = {1, 2, 3, 4, 5, 6, 11, 24, 13, 14, 16, 17, 18};
struct Stages
{
    unsigned long v[4][13] = {}, factor = 0, zfunc = 0;
    void* tex3 = nullptr; // (stage 3's texture, a reference)
    bool ok = true;
};
void Keep(void* dev, Stages& s)
{
    for (int i = 0; i < 4; ++i)
        for (int k = 0; k < 13; ++k)
            s.ok = s.ok && Ok(Vt<long>(dev, GetTextureStageState, kStages[i], kStageStates[k], &s.v[i][k]));
    s.ok = s.ok && Ok(Vt<long>(dev, GetRenderState, kFactor, &s.factor)) && Ok(Vt<long>(dev, GetRenderState, 23ul, &s.zfunc)) &&
           Ok(Vt<long>(dev, GetTexture, 3ul, &s.tex3));
}
void PutBack(void* dev, Stages& s)
{
    for (int i = 0; i < 4; ++i)
        for (int k = 0; k < 13; ++k)
            Vt<long>(dev, SetTextureStageState, kStages[i], kStageStates[k], s.v[i][k]);
    Vt<long>(dev, SetRenderState, kFactor, s.factor), Vt<long>(dev, SetRenderState, 23ul, s.zfunc);
    Vt<long>(dev, SetTexture, 3ul, s.tex3);
    Rel(s.tex3);
}
} // namespace

bool Begin(Picture& p, void* dev, int w, int h, uint32_t clear)
{
    p.why = "", p.draws = 0;
    if (!dev || w <= 0 || h <= 0)
        return p.why = "no device or no size", false;
    if (!Ok(Vt<long>(dev, GetRenderTarget, &p.backColour)) || !p.backColour || !Ok(Vt<long>(dev, GetDepthStencilSurface, &p.backDepth)) || !p.backDepth)
        p.why = "the game's target does not read";
    else if (!Ok(Vt<long>(dev, GetViewport, static_cast<void*>(p.viewport))) || !Ok(Vt<long>(dev, GetRenderState, kColourWrite, &p.writeMask)))
        p.why = "the device's states do not read";
    else if (Make(p, dev, w, h))
    {
        if (Ok(Vt<long>(dev, SetRenderTarget, p.colour, p.depth)))
        {
            // (a clear writes only what the colour writes let through, and the game leaves them at RGB: all four, so the clear's alpha
            // lands. The live ships read their coverage from it (0 outside the ship). The head's picture is cleared to 0xFF000000: where
            // the head covers it its alpha is now 1 (before: what the last frame left there, the head's draw writing RGB only); where it
            // does not, ClearUncovered writes 0 over it as before. That alpha is read where the HUD lays the picture: render_blocks.cpp's
            // host run blends ONE / INVSRCALPHA with stage 0's alpha the texel's times the vertex's, so it is how much of the scene it hides)
            Vt<long>(dev, SetRenderState, kColourWrite, 0xFul);
            Vt<long>(dev, Clear, 0ul, static_cast<const void*>(nullptr), 3ul /*TARGET | ZBUFFER*/, static_cast<unsigned long>(clear), 1.0f, 0ul);
            Vt<long>(dev, SetRenderState, kColourWrite, 7ul);
            return true;
        }
        Vt<long>(dev, SetRenderTarget, p.backColour, p.backDepth);
        Vt<long>(dev, SetViewport, static_cast<const void*>(p.viewport));
        p.why = "our surfaces do not bind";
    }
    Rel(p.backColour), Rel(p.backDepth);
    return false;
}

bool End(Picture& p, const Form& f, bool drew)
{
    void* dev = p.dev;
    p.shown = nullptr;
    void* level = drew ? Level(p.tex[0]) : nullptr;
    bool ok = level != nullptr;
    if (drew && !ok)
        p.why = "the texture's surface";
    auto copy = [&]() {
        return Ok(Vt<long>(dev, CopyRects, p.colour, static_cast<const void*>(nullptr), 0u, level, static_cast<const void*>(nullptr)));
    };
    renderstate::Saved kept;
    if (ok && !f.hologram)
        ok = copy(), p.shown = ok ? p.tex[0] : nullptr, p.why = ok ? "" : "the copy into the texture";
    else if (ok && !renderstate::Save(kept, dev, renderstate::kStream0))
        ok = false, p.why = "the device's states could not be kept";
    else if (ok)
    {
        Stages stages;
        Keep(dev, stages);
        for (unsigned long s : {15ul, 28ul, 29ul, 52ul, 137ul, 152ul}) // (no alpha test, fog, specular add, stencil, light, clip planes)
            Vt<long>(dev, SetRenderState, s, 0ul);
        Vt<long>(dev, SetRenderState, 8ul, 3ul), Vt<long>(dev, SetRenderState, 22ul, 1ul);
        Vt<long>(dev, SetPixelShader, 0ul), Vt<long>(dev, SetVertexShader, kFvf);
        void* light = Level(p.tex[1]);
        p.why = !stages.ok ? "the stages' states do not read" : !light ? "the light form's surface" : "";
        ok = stages.ok && light && ClearUncovered(p) && copy();
        if (ok && Ok(Vt<long>(dev, SetRenderTarget, light, static_cast<void*>(nullptr))))
        {
            Vt<long>(dev, Clear, 0ul, static_cast<const void*>(nullptr), 1ul, 0ul, 1.0f, 0ul);
            ok = LightForm(p, f);
        }
        else
            ok = false;
        if (!ok && !*p.why)
            p.why = "the light form refused";
        p.shown = ok ? p.tex[1] : nullptr;
        Rel(light);
        if (stages.ok)
            PutBack(dev, stages);
        renderstate::Restore(kept);
    }
    Rel(level);
    Back(p);
    p.drawn += ok;
    return ok;
}

void Back(Picture& p)
{
    Vt<long>(p.dev, SetRenderTarget, p.backColour, p.backDepth);
    Vt<long>(p.dev, SetViewport, static_cast<const void*>(p.viewport));
    Vt<long>(p.dev, SetRenderState, kColourWrite, p.writeMask);
    Rel(p.backColour), Rel(p.backDepth);
}

// ---- several pictures of one drawing
namespace
{
// our own draws' states, the device's kept round them
class Ours
{
  public:
    explicit Ours(Picture& p) : dev_(p.dev)
    {
        Keep(dev_, stages_);
        if (!renderstate::Save(kept_, dev_, renderstate::kStream0))
            stages_.ok = false;
        if (!stages_.ok)
        {
            p.why = "the device's states could not be kept";
            return;
        }
        for (unsigned long s : {15ul, 28ul, 29ul, 52ul, 137ul, 152ul}) // (no alpha test, fog, specular add, stencil, light, clip planes)
            Rs(s, 0ul);
        Rs(8, 3), Rs(22, 1), Rs(14, 0), Rs(171, 1);
        Vt<long>(dev_, SetPixelShader, 0ul);
    }
    ~Ours()
    {
        if (stages_.ok)
            PutBack(dev_, stages_);
        renderstate::Restore(kept_);
    }
    Ours(const Ours&) = delete;
    Ours& operator=(const Ours&) = delete;
    bool ok() const { return stages_.ok; }
    void Rs(unsigned long s, unsigned long v) { Vt<long>(dev_, SetRenderState, s, v); }
    void Tss(unsigned long stage, unsigned long t, unsigned long v) { Vt<long>(dev_, SetTextureStageState, stage, t, v); }
    // the colour, then the alpha of a stage
    void Stage(unsigned long at, unsigned long op, unsigned long a, unsigned long b, unsigned long aop, unsigned long aa, unsigned long ab)
    {
        Tss(at, 1, op), Tss(at, 2, a), Tss(at, 3, b), Tss(at, 4, aop), Tss(at, 5, aa), Tss(at, 6, ab);
    }
    void Off(unsigned long at) { Tss(at, 1, 1), Tss(at, 4, 1); }
    void Sampled(unsigned long at, void* tex)
    {
        Vt<long>(dev_, SetTexture, at, tex);
        Tss(at, 11, at), Tss(at, 24, 0), Tss(at, 13, 3), Tss(at, 14, 3), Tss(at, 16, 2), Tss(at, 17, 2), Tss(at, 18, 0);
    }
    bool Send(const void* v, uint32_t n, unsigned stride)
    {
        constexpr uint32_t kMost = 60000; // (vertices a call: the old cards' limit is 65,535 triangles)
        const unsigned char* at = static_cast<const unsigned char*>(v);
        bool ok = true;
        for (uint32_t i = 0; ok && i + 3 <= n; i += kMost)
            ok = Ok(Vt<long>(dev_, DrawPrimitiveUP, 4ul, (n - i < kMost ? n - i : kMost) / 3, static_cast<const void*>(at + static_cast<size_t>(i) * stride), stride));
        return ok;
    }

  private:
    void* dev_;
    Stages stages_;
    renderstate::Saved kept_;
};
void Whole(Picture& p) // the viewport on all of our surface
{
    const unsigned long v[6] = {0, 0, static_cast<unsigned long>(p.w), static_cast<unsigned long>(p.h), 0, 0x3F800000 /*1.0f*/};
    Vt<long>(p.dev, SetViewport, static_cast<const void*>(v));
}
// what stands on our surface into tex[at]
bool Take(Picture& p, int at)
{
    void* level = Level(p.tex[at]);
    const bool ok = level && Ok(Vt<long>(p.dev, CopyRects, p.colour, static_cast<const void*>(nullptr), 0u, level, static_cast<const void*>(nullptr)));
    Rel(level);
    if (!ok)
        p.why = "the copy into the texture";
    return ok;
}
constexpr unsigned long kAlphaAlone = 0x20; // (D3DTA_ALPHAREPLICATE)
} // namespace

bool Paint(Picture& p)
{
    Whole(p);
    {
        Ours o(p);
        if (!o.ok())
            return false;
        // the alpha, where the depth is nearer than the clear's: one quad at the far plane
        o.Rs(7, 1), o.Rs(23, 5 /*GREATER*/), o.Rs(27, 0), o.Rs(kColourWrite, 8);
        o.Stage(0, 2 /*SELECTARG1*/, 0 /*DIFFUSE*/, 0, 2, 0, 0), o.Off(1);
        Vt<long>(p.dev, SetVertexShader, kFvf);
        Vertex v[6];
        Quad(v, p.w, p.h, 1, 0xFFFFFFFF, 0);
        if (!o.Send(v, 6, sizeof(Vertex)))
            return p.why = "the picture's cover", false;
    }
    return Take(p, 0);
}

bool Lines(Picture& p, const LineVtx* v, uint32_t n)
{
    Whole(p);
    {
        Ours o(p);
        if (!o.ok())
            return false;
        o.Rs(kColourWrite, 0xF);
        Vt<long>(p.dev, Clear, 0ul, static_cast<const void*>(nullptr), 1ul, 0ul, 1.0f, 0ul);
        o.Rs(7, 1), o.Rs(27, 1), o.Rs(19, 2 /*ONE*/), o.Rs(20, 6 /*INVSRCALPHA*/);
        o.Stage(0, 2, 0, 0, 2, 0, 0), o.Off(1);
        Vt<long>(p.dev, SetVertexShader, 0x044ul);
        o.Rs(23, 4 /*LESSEQUAL*/);
        if (!o.Send(v, n, sizeof(LineVtx)))
            return p.why = "the lines", false;
    }
    return Take(p, 1);
}

static bool Over(void* dev, const LineVtx* v, uint32_t n, const char*& why, bool depth)
{
    n -= n % 3;
    if (!dev || !v || !n)
        return why = "no lines", false;
    renderstate::Viewport vp = {};
    if (!Ok(Vt<long>(dev, GetViewport, static_cast<void*>(&vp))) || vp.minZ != 0.0f || vp.maxZ != 1.0f)
        return why = "the viewport's depth is not the world's", false;
    unsigned long zfunc = 0, write = 0, zwrite = 0;
    if (!Ok(Vt<long>(dev, GetRenderState, 23ul /*ZFUNC*/, &zfunc)) || !Ok(Vt<long>(dev, GetRenderState, 168ul /*COLORWRITEENABLE*/, &write)) ||
        !Ok(Vt<long>(dev, GetRenderState, 14ul /*ZWRITEENABLE*/, &zwrite)))
        return why = "the depth's states would not read", false;
    if (depth && !Ok(Vt<long>(dev, Clear, 0ul, static_cast<const void*>(nullptr), 2ul /*ZBUFFER*/, 0ul, 1.0f, 0ul)))
        return why = "the depth would not clear", false;
    renderstate::Saved kept;
    if (!renderstate::Save(kept, dev, renderstate::kStream0))
        return why = "the device's states could not be kept", false;
    const auto rs = [&](unsigned long s, unsigned long x) { Vt<long>(dev, SetRenderState, s, x); };
    const auto tss = [&](unsigned long st, unsigned long t, unsigned long x) { Vt<long>(dev, SetTextureStageState, st, t, x); };
    rs(7, 1), rs(14, 0), rs(8, 3), rs(15, 0), rs(27, 1), rs(19, 2 /*ONE*/), rs(20, 6 /*INVSRCALPHA*/), rs(171, 1), rs(22, 1), rs(28, 0), rs(29, 0), rs(52, 0),
        rs(137, 0), rs(152, 0), rs(168, depth ? 0 : 0xF), rs(23, 4 /*LESSEQUAL*/);
    if (depth)
        rs(14, 1);
    Vt<long>(dev, SetPixelShader, 0ul), Vt<long>(dev, SetVertexShader, 0x044ul);
    Vt<long>(dev, SetTexture, 0ul, static_cast<void*>(nullptr)), Vt<long>(dev, SetTexture, 1ul, static_cast<void*>(nullptr));
    tss(0, 1, 2 /*SELECTARG1*/), tss(0, 2, 0 /*DIFFUSE*/), tss(0, 4, 2), tss(0, 5, 0), tss(1, 1, 1), tss(1, 4, 1);
    constexpr uint32_t kMostATime = 3 * 20000; // (a Direct3D 8 card's least MaxPrimitiveCount is 65,535)
    bool ok = true;
    for (uint32_t at = 0; ok && at < n; at += kMostATime)
        ok = Ok(Vt<long>(dev, DrawPrimitiveUP, 4ul /*TRIANGLELIST*/, std::min(n - at, kMostATime) / 3, static_cast<const void*>(v + at), static_cast<unsigned>(sizeof(LineVtx))));
    renderstate::Restore(kept);
    rs(23, zfunc), rs(168, write), rs(14, zwrite);
    why = ok ? "" : "the draw was refused";
    return ok;
}
bool LinesOver(void* dev, const LineVtx* v, uint32_t n, const char*& why) { return Over(dev, v, n, why, false); }
bool DepthOver(void* dev, const LineVtx* v, uint32_t n, const char*& why) { return Over(dev, v, n, why, true); }

bool HaveSheet(Sheet& s, void* dev, int side)
{
    if (s.tex && s.dev == dev && s.side == side)
        return true;
    if (s.dev == dev)
        Rel(s.tex);
    s.tex = nullptr, s.dev = dev, s.side = side;
    const unsigned n = static_cast<unsigned>(side);
    const bool made = side > 0 && Ok(Vt<long>(dev, CreateTexture, n, n, 1u, 1ul /*USAGE_RENDERTARGET*/, kA8R8G8B8, 0ul /*POOL_DEFAULT*/, &s.tex)) && s.tex;
    s.made += made; // (only a texture made is another one: a failed try changes nothing kept)
    return made;
}
void Release(Sheet& s) { Rel(s.tex), s.dev = nullptr, s.side = 0; }

namespace
{
constexpr int kSofter = 4; // the soft picture's side is so many times smaller
// tex[at] into soft[at]: four copies of a quarter each, each read between four texels, so every texel of it is the mean of its 4 x 4
bool Soften(Picture& p, Ours& o, int at)
{
    void*& soft = p.soft[at];
    if (!soft && !Ok(Vt<long>(p.dev, CreateTexture, static_cast<unsigned>(p.w / kSofter), static_cast<unsigned>(p.h / kSofter), 1u, 1ul /*USAGE_RENDERTARGET*/, kA8R8G8B8, 0ul, &soft)))
        return false;
    void* onto = Level(soft);
    const bool bound = onto && Ok(Vt<long>(p.dev, SetRenderTarget, onto, static_cast<void*>(nullptr)));
    Rel(onto);
    if (!bound)
        return false;
    o.Rs(kColourWrite, 0xF);
    Vt<long>(p.dev, Clear, 0ul, static_cast<const void*>(nullptr), 1ul, 0ul, 1.0f, 0ul);
    o.Rs(7, 0), o.Rs(27, 1), o.Rs(19, 2), o.Rs(20, 2 /*ONE*/);
    o.Sampled(0, p.tex[at]), o.Stage(0, 4 /*MODULATE*/, 2, 0, 4, 2, 0), o.Off(1);
    Vt<long>(p.dev, SetVertexShader, 0x004ul | 0x040 | 0x200);
    const float w = static_cast<float>(p.w), h = static_cast<float>(p.h), x1 = static_cast<float>(p.w / kSofter) - 0.5f, y1 = static_cast<float>(p.h / kSofter) - 0.5f;
    LayVtx v[24];
    for (int i = 0; i < 24; ++i)
    {
        const int corner = (i % 6 == 3) ? 2 : (i % 6 == 4) ? 1 : (i % 6 == 5) ? 3 : i % 6; // 0 1 2, 2 1 3
        const float r = static_cast<float>(corner & 1), b = static_cast<float>(corner >> 1);
        const float dx = i / 6 & 1 ? 1.0f : -1.0f, dy = i / 12 ? 1.0f : -1.0f;
        v[i] = {r ? x1 : -0.5f, b ? y1 : -0.5f, 0, 1, 0x40404040, r + dx / w, b + dy / h, 0, 0};
    }
    return o.Send(v, 24, sizeof(LayVtx));
}
} // namespace

bool Lay(Picture& p, Sheet& s, const long* clear, uint32_t nClear, const Pass* passes, int n)
{
    void* onto = Level(s.tex);
    Ours o(p);
    for (int at = 0; at < 2; ++at)
    {
        bool soft = false;
        for (int i = 0; i < n; ++i)
            soft = soft || (passes[i].soft && passes[i].n && passes[i].from == at);
        if (soft && o.ok() && !Soften(p, o, at))
            return Rel(onto), p.why = "the softer picture", false;
    }
    bool ok = o.ok() && onto && Ok(Vt<long>(p.dev, SetRenderTarget, onto, static_cast<void*>(nullptr)));
    Rel(onto);
    if (!ok)
        return p.why = "the kept texture does not bind", false;
    o.Rs(kColourWrite, 0xF);
    if (nClear) // (a target just bound has its whole as its viewport)
        Vt<long>(p.dev, Clear, static_cast<unsigned long>(nClear), static_cast<const void*>(clear), 1ul, 0ul, 1.0f, 0ul);
    o.Rs(7, 0), o.Rs(27, 1), o.Rs(19, 2), o.Rs(20, 6), o.Off(2);
    Vt<long>(p.dev, SetVertexShader, 0x004ul | 0x040 | 0x200);
    for (int i = 0; ok && i < n; ++i)
    {
        const Pass& q = passes[i];
        if (!q.n)
            continue;
        o.Sampled(0, q.soft ? p.soft[q.from & 1] : p.tex[q.from & 1]);
        o.Stage(0, 4 /*MODULATE*/, q.what == Pass::Shape ? 2 | kAlphaAlone : 2, 0, 4, 2, 0);
        if (q.inside)
            o.Sampled(1, p.tex[0]), o.Stage(1, 4, 1 /*CURRENT*/, 2 | kAlphaAlone, 4, 1, 2);
        else
            o.Off(1), o.Sampled(1, nullptr);
        ok = o.Send(q.v, q.n, sizeof(LayVtx));
    }
    for (unsigned long at : {0ul, 1ul})
        Vt<long>(p.dev, SetTexture, at, static_cast<void*>(nullptr)); // (none of ours stays bound: they go with a Reset)
    if (!ok)
        p.why = "a pass";
    return p.drawn += ok, ok;
}

void Release(Picture& p)
{
    Rel(p.colour), Rel(p.depth), Rel(p.tex[0]), Rel(p.tex[1]), Rel(p.soft[0]), Rel(p.soft[1]);
    p.shown = nullptr, p.w = p.h = 0, p.dev = nullptr;
}
} // namespace renderpicture
