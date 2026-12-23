// Minimal Direct3D 8 overlay renderer: glyph atlas fonts, text, images, quads and screen region readback.
#include "render.h"

#include "clock.h"
#include "hook.h"
#include "log.h"
#include "prof.h"
#include "render_copy.h"
#include "render_state.h"
#include "fontcache.h"
#include "letters.h"
#include "letterworker.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>

namespace render
{
// IDirect3DDevice8 vtable indices
namespace dev
{
constexpr int GetBackBuffer = 16, CreateTexture = 20, BeginScene = 34, EndScene = 35, SetViewport = 40,
              GetViewport = 41, SetRenderState = 50, SetTexture = 61, SetTextureStageState = 63,
              DrawPrimitiveUP = 72, SetVertexShader = 76, SetPixelShader = 88;
}
constexpr int Release = 2, Surface_GetDesc = 8, Tex_LockRect = 16, Tex_UnlockRect = 17;

struct Vertex
{
    float x, y, z, rhw;
    u32 color;
    float u, v;
};
constexpr u32 kFvf = 0x004 | 0x040 | 0x100; // XYZRHW | DIFFUSE | TEX1

static void* g_dev = nullptr;
static const Font* g_font = nullptr;
static std::vector<Vertex> g_verts;

void SetDevice(void* device) { g_dev = device; }

static void* g_grabSurface = nullptr; // GrabRegion's staging surface (below)
static int g_grabW = 0, g_grabH = 0;

// Before every device Reset: GrabRegion's staging surface (CreateImageSurface; kept between grabs, recreated on the next
// one) - nothing of FLvibed's but MANAGED textures outlives a Reset (the Alt+Enter
// freeze audit; the surface is system memory, released anyway so no wrapper's pool mapping can make it count).
static u32 g_resets = 0;
u32 DeviceResets() { return g_resets; }

static void* g_resolveSurface = nullptr; // ResolveBackBuffer's target (below): DEFAULT pool, so released before every Reset
static u32 g_resolveW = 0, g_resolveH = 0, g_resolveFormat = 0;

static std::vector<void (*)()> g_atLost; // (AtDeviceLost)
void AtDeviceLost(void (*release)())
{
    if (std::find(g_atLost.begin(), g_atLost.end(), release) == g_atLost.end())
        g_atLost.push_back(release);
}

void OnDeviceLost()
{
    ++g_resets;
    for (void (*release)() : g_atLost)
        release();
    if (g_grabSurface)
        VCall<ULONG>(g_grabSurface, Release);
    g_grabSurface = nullptr, g_grabW = g_grabH = 0;
    if (g_resolveSurface)
        VCall<ULONG>(g_resolveSurface, Release);
    g_resolveSurface = nullptr, g_resolveW = g_resolveH = g_resolveFormat = 0;
}

// The HD darkening (docs\game\rendering.md "The HD darkening is the card's resolve"): on a multisampled back buffer the card
// resolves each block of HUD 2's small text one of two ways by the surface's history, 3-8 levels apart; one resolve of the
// whole surface before the text's draw gave the bench's (the lighter) value. The resolve: CopyRects from the back buffer into a
// render target of its size without multisampling, on the GPU (no read-back: GrabRegion's system-memory copy breaks every later
// Reset under d3d8to9, ReadbackSafe), the target released before every Reset (OnDeviceLost). Only on a multisampled back buffer:
// any other does nothing (vanilla's).
bool ResolveBackBuffer(void* device)
{
    if (!device)
        return false;
    SetDevice(device);
    constexpr int CreateRenderTarget = 25, CopyRects = 28;
    void* bb = nullptr;
    if (FAILED(VCall<HRESULT>(g_dev, dev::GetBackBuffer, 0u, 0u /*MONO*/, &bb)) || !bb)
        return false;
    u32 desc[8] = {}; // D3DSURFACE_DESC (d3d8): Format, Type, Usage, Pool, Size, MultiSampleType, Width, Height
    bool ok = false;
    static int s_said = -1;
    if (SUCCEEDED(VCall<HRESULT>(bb, Surface_GetDesc, static_cast<void*>(desc))) && desc[5] != 0)
    {
        if (g_resolveSurface && (g_resolveW != desc[6] || g_resolveH != desc[7] || g_resolveFormat != desc[0]))
        {
            VCall<ULONG>(g_resolveSurface, Release);
            g_resolveSurface = nullptr;
        }
        if (!g_resolveSurface &&
            SUCCEEDED(VCall<HRESULT>(g_dev, CreateRenderTarget, static_cast<UINT>(desc[6]), static_cast<UINT>(desc[7]), desc[0],
                                     0u /*D3DMULTISAMPLE_NONE*/, FALSE, &g_resolveSurface)) &&
            g_resolveSurface)
            g_resolveW = desc[6], g_resolveH = desc[7], g_resolveFormat = desc[0];
        ok = g_resolveSurface && SUCCEEDED(VCall<HRESULT>(g_dev, CopyRects, bb, static_cast<const RECT*>(nullptr), 0u,
                                                          g_resolveSurface, static_cast<const POINT*>(nullptr)));
    }
    if (s_said != (ok ? 1 : 0)) // once per outcome: whether the resolve runs on this back buffer
        s_said = ok ? 1 : 0,
        Log("render: the back buffer's resolve before HUD 2's text %s (format %u, multisample %u, %ux%u)",
            ok ? "on" : desc[5] ? "failed" : "off - not multisampled", desc[0], desc[5], desc[6], desc[7]);
    VCall<ULONG>(bb, Release);
    return ok;
}

void OnDeviceReset() {}

// Is the back-buffer readback (GrabRegion) safe on this device? Only on the system's own Direct3D 8 (the device's code in
// the Windows system directory). Under a D3D8 -> D3D9 wrapper in the game folder (HD Edition's DxWrapper / d3d8to9) one
// CopyRects from the back buffer leaves something of D3D9's default pool behind: every later device Reset fails
// D3DERR_INVALIDCALL for good, so a mode change or Alt+Enter would hang the game (bisected with the test
// host's `d3dreset` on HDE 0.7.1: with the subtitles' comm-portrait capture the game's own recovery failed after the
// first grab, 4 of 4 runs; with only CopyRects skipped it recovered 3 of 3, controller alone 10 of 10). Once per device.
bool ReadbackSafe()
{
    static void* checked = nullptr;
    static bool safe = false;
    if (!g_dev)
        return false;
    if (checked == g_dev)
        return safe;
    checked = g_dev;
    const char* what = "";
    safe = rendercopy::CodeOf(g_dev, &what).systemDir;
    Log("render: back-buffer readback %s (the device code %s)", safe ? "on" : "off - not the system's Direct3D 8", what);
    return safe;
}

// Copies a region of the back buffer into 0xAARRGGBB pixels (research captures at the game's own frame rate: every
// Present, out of focus). D3D8: GetBackBuffer -> CreateImageSurface (system memory) -> CopyRects -> LockRect.
// Only while the device is operational (TestCooperativeLevel D3D_OK). Players' features ask ReadbackSafe() first.
bool GrabRegion(int x, int y, int w, int h, std::vector<u32>& out)
{
    if (!g_dev || w <= 0 || h <= 0)
        return false;
    constexpr int TestCooperativeLevel = 3;
    if (FAILED(VCall<HRESULT>(g_dev, TestCooperativeLevel)))
        return false;
    constexpr int CreateImageSurface = 27, CopyRects = 28, Surf_LockRect = 9, Surf_UnlockRect = 10;
    void*& sys = g_grabSurface;
    int &sysW = g_grabW, &sysH = g_grabH;
    void* bb = nullptr;
    if (FAILED(VCall<HRESULT>(g_dev, dev::GetBackBuffer, 0u, 0u /*MONO*/, &bb)) || !bb)
        return false;
    u32 desc[8] = {};
    VCall<HRESULT>(bb, Surface_GetDesc, static_cast<void*>(desc));
    bool ok = false;
    if (desc[0] == 21 /*A8R8G8B8*/ || desc[0] == 22 /*X8R8G8B8*/)
    {
        if (!sys || sysW != w || sysH != h)
        {
            if (sys)
                VCall<ULONG>(sys, Release);
            sys = nullptr;
            VCall<HRESULT>(g_dev, CreateImageSurface, static_cast<UINT>(w), static_cast<UINT>(h), desc[0], &sys);
            sysW = w, sysH = h;
        }
        const RECT r = {x, y, x + w, y + h};
        const POINT p = {0, 0};
        if (sys && SUCCEEDED(VCall<HRESULT>(g_dev, CopyRects, bb, &r, 1u, sys, &p)))
        {
            struct
            {
                int pitch;
                u8* bits;
            } lr = {};
            if (SUCCEEDED(VCall<HRESULT>(sys, Surf_LockRect, static_cast<void*>(&lr), static_cast<const RECT*>(nullptr),
                                         0x10u /*READONLY*/)))
            {
                out.resize(static_cast<size_t>(w) * h);
                for (int yy = 0; yy < h; ++yy)
                    memcpy(&out[static_cast<size_t>(yy) * w], lr.bits + static_cast<size_t>(yy) * lr.pitch,
                           static_cast<size_t>(w) * 4);
                VCall<HRESULT>(sys, Surf_UnlockRect);
                ok = true;
            }
        }
    }
    VCall<ULONG>(bb, Release);
    return ok;
}

bool CopyRegion(Image& img, int x, int y, int w, int h)
{
    if (!g_dev)
        return false;
    if (img.texture && img.device != g_dev)
        img = Image(); // (another device's: dropped, as FreeImage does)
    static void* s_gateSaid = nullptr; // the allow-list's answer, once per device
    if (s_gateSaid != g_dev)
    {
        const char* what = "";
        const rendercopy::Gate gate = rendercopy::GateOf(g_dev, &what);
        s_gateSaid = g_dev;
        Log("render: the back buffer's copy on the card %s - the device code %s", rendercopy::GateName(gate), what);
    }
    void* tex = img.texture;
    const rendercopy::Why why = rendercopy::CopyRegion(g_dev, x, y, w, h, tex);
    if (tex)
        img.texture = tex, img.device = g_dev, img.w = w, img.h = h, img.target = true;
    else
        img = Image();
    static int s_said = -1; // once per outcome
    if (s_said != static_cast<int>(why))
        s_said = static_cast<int>(why),
        Log("render: the back buffer's copy on the card (no read-back) %s (%dx%d)", rendercopy::WhyName(why), w, h);
    return why == rendercopy::Why::Ok;
}

bool Viewport(int& x, int& y, int& w, int& h)
{
    x = y = w = h = 0;
    if (!g_dev)
        return false;
    struct
    {
        u32 x, y, w, h;
        float minZ, maxZ;
    } vp = {};
    if (FAILED(VCall<HRESULT>(g_dev, dev::GetViewport, static_cast<void*>(&vp))))
        return false;
    x = static_cast<int>(vp.x), y = static_cast<int>(vp.y), w = static_cast<int>(vp.w), h = static_cast<int>(vp.h);
    return true;
}

bool ScreenSize(int& w, int& h)
{
    w = h = 0;
    if (!g_dev)
        return false;
    void* surf = nullptr;
    if (FAILED(VCall<HRESULT>(g_dev, dev::GetBackBuffer, 0u, 0u, &surf)) || !surf)
        return false;
    u32 desc[8] = {}; // D3DSURFACE_DESC (d3d8): Format, Type, Usage, Pool, Size, MultiSample, Width, Height
    const HRESULT hr = VCall<HRESULT>(surf, Surface_GetDesc, static_cast<void*>(desc));
    VCall<ULONG>(surf, Release);
    if (FAILED(hr))
        return false;
    w = static_cast<int>(desc[6]);
    h = static_cast<int>(desc[7]);
    return w > 0 && h > 0;
}

void FreeFont(Font& font)
{
    if (font.texture)
        VCall<ULONG>(font.texture, Release);
    font.texture = nullptr;
    font.glyphs.clear();
    // the CPU copy too: a font is "built" by its texture or its coverage (the software target, the subtitles' name font
    // choice), so a rebuild that failed after this must not leave the old copy standing for an empty glyph table
    font.coverage.clear();
    font.texW = font.texH = 0;
    font.grows = false, font.asks.clear(), font.sent = 0;
}

// Every font object BuildFont was asked to fill (FontDump's list; each caller's fonts are statics, so the pointers stay
// valid for the module's life). Only a pointer comparison per build.
static std::vector<Font*> g_built;

static u32 g_builds = 0, g_lettersTaken = 0;
// what came into `font` (letters.h Into) onto its texture: the boxes alone, or all of it where the atlas grew
static void Put(Font& font, const letters::Grown& g)
{
    if (!g.taller && !g.emptied && g.put.empty())
        return;
    if (g.taller)
    {
        void* tex = nullptr;
        if (FAILED(VCall<HRESULT>(g_dev, dev::CreateTexture, static_cast<UINT>(font.texW), static_cast<UINT>(font.texH), 1u, 0u, 21u /*A8R8G8B8*/, 1u /*MANAGED*/, &tex)) || !tex)
        {
            Log("render: CreateTexture %dx%d failed: %ls %d px keeps no letter past its own", font.texW, font.texH, font.face.c_str(), font.px);
            return FreeFont(font); // (its owner builds it again)
        }
        VCall<ULONG>(font.texture, Release);
        font.texture = tex;
    }
    const int from = g.taller ? 0 : g.emptied ? font.letterRow : g.put.front().y;
    int to = font.texH;
    if (!g.taller && !g.emptied)
    {
        to = 0;
        for (const RasterGlyph& r : g.put)
            to = std::max(to, r.y + r.g.h);
    }
    struct
    {
        int pitch;
        u8* bits;
    } lr = {};
    const RECT rows = {0, from, font.texW, to};
    if (to <= from || FAILED(VCall<HRESULT>(font.texture, Tex_LockRect, 0u, static_cast<void*>(&lr), &rows, 0u)))
        return;
    if (g.taller || g.emptied)
        for (int y = from; y < to; ++y)
            memset(lr.bits + static_cast<size_t>(y - from) * lr.pitch, 0, static_cast<size_t>(font.texW) * 4);
    const auto box = [&](int x, int y, int w, int h) { // (white, its coverage as alpha: AtlasArgb's texels)
        for (int yy = std::max(y, from); yy < std::min(y + h, to); ++yy)
        {
            u32* const d = reinterpret_cast<u32*>(lr.bits + static_cast<size_t>(yy - from) * lr.pitch) + x;
            const u8* const a = font.coverage.data() + static_cast<size_t>(yy) * font.texW + x;
            for (int xx = 0; xx < w; ++xx)
                d[xx] = static_cast<u32>(a[xx]) << 24 | 0x00FFFFFF;
        }
    };
    if (g.taller)
    {
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x)
                reinterpret_cast<u32*>(lr.bits + static_cast<size_t>(y) * lr.pitch)[x] = 0xFFFFFFFF;
        for (const auto& [c, q] : font.glyphs)
            box(static_cast<int>(lroundf(q.u0 * static_cast<float>(font.texW))), static_cast<int>(lroundf(q.v0 * static_cast<float>(font.texH))), q.w, q.h);
    }
    else
        for (const RasterGlyph& r : g.put)
            box(r.x, r.y, r.g.w, r.g.h);
    VCall<HRESULT>(font.texture, Tex_UnlockRect, 0u);
}

// `font` filled from what `raster` makes of its face, px, weight and characters, and its atlas uploaded
template <class F> static bool Build(Font& font, const FaceAsk& ask, const std::wstring& chars, F raster)
{
    if (std::find(g_built.begin(), g_built.end(), &font) == g_built.end())
        g_built.push_back(&font);
    FreeFont(font);
    if (!g_dev || ask.px < 4)
        return false;
    const flclock::CostTimer took;
    font.face = ask.face;
    font.px = ask.px;
    font.weight = ask.weight;
    font.italic = ask.italic;
    font.chars = chars;
    font.grows = false;

    // the device-free half: GDI raster and packing (fontraster.cpp); the metrics count once the face resolved
    Raster ras;
    const bool rasterised = raster(ras);
    if (ras.metrics)
        font.ascent = ras.ascent, font.lineHeight = ras.lineHeight;
    if (!rasterised)
        return false;
    const int texW = ras.texW, texH = ras.texH;

    void* tex = nullptr;
    HRESULT hr = VCall<HRESULT>(g_dev, dev::CreateTexture, static_cast<UINT>(texW), static_cast<UINT>(texH), 1u, 0u,
                                21u /*A8R8G8B8*/, 1u /*MANAGED*/, &tex);
    if (FAILED(hr) || !tex)
    {
        Log("render: CreateTexture %dx%d failed 0x%08X", texW, texH, hr);
        return false;
    }
    struct
    {
        int pitch;
        u8* bits;
    } lr = {};
    if (FAILED(VCall<HRESULT>(tex, Tex_LockRect, 0u, static_cast<void*>(&lr), static_cast<const RECT*>(nullptr), 0u)))
    {
        VCall<ULONG>(tex, Release);
        return false;
    }
    AtlasArgb(ras, reinterpret_cast<u32*>(lr.bits), static_cast<size_t>(lr.pitch) / 4); // (fontraster: the bench's image too)
    FillFont(font, ras);
    VCall<HRESULT>(tex, Tex_UnlockRect, 0u);
    font.texture = tex, font.device = g_dev, font.build = ++g_builds, font.grows = true;
    if (letters::Set kept; fontcache::Letters(kept, ask.face, ask.px, ask.weight, ask.italic, {}, fontcache::Folder()) && !kept.glyphs.empty())
        Put(font, letters::Into(font, kept, nullptr)); // (those met before)
    Log("render: font %ls %d px (weight %d), %zu glyphs, atlas %dx%d, %.1f ms", ask.face, ask.px, ask.weight, font.glyphs.size(), texW,
        texH, took.Ms());
    return true;
}

bool BuildFont(Font& font, const wchar_t* face, int px, int weight, const std::wstring& chars)
{
    return Build(font, {face, px, weight, false}, chars, [&](Raster& r) { return RasterizeFont(r, face, px, weight, chars); });
}
bool BuildFace(Font& font, const FaceAsk& ask, const std::wstring& chars)
{
    return Build(font, ask, chars, [&](Raster& r) { return fontcache::Rasterize(r, ask.face, ask.px, ask.weight, chars, ask.italic, fontcache::Folder()); });
}

namespace
{
struct FontAsk // what one font asked (its face by value: the worker reads this alone)
{
    u32 build = 0; // (which: a font is moved about by its owner)
    std::wstring face, asked;
    int px = 0, weight = 0;
    bool italic = false, ok = false;
    letters::Set made;
};
struct LettersJob
{
    std::vector<FontAsk> fonts;
    std::atomic<bool> done{false}; // set last (also where the job was dropped unrun: each `ok` false, asked again)
    struct End
    {
        std::shared_ptr<LettersJob> job;
        ~End() { job->done = true; }
    };
};
std::shared_ptr<LettersJob> g_lettersJob;
} // namespace

u32 LettersTaken() { return g_lettersTaken; }
void TakeLetters()
{
    if (!g_dev)
        return;
    if (g_lettersJob && g_lettersJob->done)
    {
        const std::shared_ptr<LettersJob> job = std::move(g_lettersJob);
        g_lettersJob.reset();
        for (const FontAsk& a : job->fonts)
            for (Font* f : g_built)
                if (f->build == a.build && f->grows && f->texture && f->device == g_dev && a.ok)
                    Put(*f, letters::Into(*f, a.made, &a.asked)), ++g_lettersTaken;
    }
    if (g_lettersJob)
        return;
    std::shared_ptr<LettersJob> job;
    for (const Font* f : g_built)
        if (f->grows && f->device == g_dev && f->asks.size() > f->sent)
        {
            if (!job)
                job = std::make_shared<LettersJob>();
            FontAsk a;
            a.build = f->build, a.face = f->face, a.px = f->px, a.weight = f->weight, a.italic = f->italic, a.asked = f->asks.substr(f->sent);
            job->fonts.push_back(std::move(a));
        }
    if (!job)
        return;
    const auto end = std::make_shared<LettersJob::End>();
    end->job = job;
    if (!letterworker::Run([end] {
            for (FontAsk& a : end->job->fonts)
            {
                std::vector<std::wstring> each;
                for (const wchar_t c : a.asked)
                    each.push_back(std::wstring(1, c)); // (a letter for itself: this layer looks a glyph up by its character alone)
                a.ok = fontcache::Letters(a.made, a.face.c_str(), a.px, a.weight, a.italic, each, fontcache::Folder());
            }
        }))
        return;
    for (Font* f : g_built)
        if (f->grows && f->device == g_dev)
            f->sent = f->asks.size();
    g_lettersJob = job;
}

const Font* FontOfTexture(const void* texture)
{
    for (const Font* f : g_built)
        if (texture && f->texture == texture)
            return f;
    return nullptr;
}

std::string FontPrintOf(const Font& font)
{
    // the texture as uploaded (a managed texture: locked read-only, its system copy)
    unsigned long long texHash = 0;
    struct
    {
        int pitch;
        u8* bits;
    } lr = {};
    if (font.texture && SUCCEEDED(VCall<HRESULT>(font.texture, Tex_LockRect, 0u, static_cast<void*>(&lr),
                                                 static_cast<const RECT*>(nullptr), 0x10u /*READONLY*/)))
    {
        texHash = 1469598103934665603ull;
        for (int row = 0; row < font.texH; ++row)
            texHash = Fnv(lr.bits + static_cast<size_t>(row) * lr.pitch, static_cast<size_t>(font.texW) * 4, texHash);
        VCall<HRESULT>(font.texture, Tex_UnlockRect, 0u);
    }
    return FontPrint(font, texHash); // (fontraster: the bench prints its fonts the same way)
}

std::string FontDump(const std::string& path)
{
    std::vector<std::string> blocks;
    for (const Font* f : g_built)
        if (f->texture)
            blocks.push_back(FontPrintOf(*f));
    std::sort(blocks.begin(), blocks.end()); // (independent of which object holds which font)
    FILE* out = nullptr;
    if (fopen_s(&out, path.c_str(), "wb") != 0 || !out)
        return "fontdump: cannot write " + path;
    for (const std::string& s : blocks)
        fwrite(s.data(), 1, s.size(), out);
    fclose(out);
    return "fontdump: " + std::to_string(blocks.size()) + " fonts -> " + path;
}

// Software target: premultiplied BGRA pixels (for UpdateLayeredWindow), drawn directly by Box/Text.
static u32* g_soft = nullptr;
static int g_softW = 0, g_softH = 0;

// Draw batches: each font's atlas is one texture; a SetFont or Sprite starts a new batch (drawn in order at End).
struct Batch
{
    void* texture;
    size_t first;          // first vertex
    bool additive = false; // SRCALPHA / ONE
    bool linear = false;   // linear filtering (sprites); point for 1:1 text
    bool wrap = false;     // the texture repeated (Triangles' wrap); else clamped
    bool opaque = false;   // the texture's alpha not drawn (a CopyRegion image: Image::target), the vertex colour's alone
};
static std::vector<Batch> g_batches;

bool Begin(const Font& font)
{
    if (!g_dev || !font.texture)
        return false;
    g_font = &font;
    g_soft = nullptr;
    g_verts.clear();
    g_batches.assign(1, {font.texture, 0});
    return true;
}

static Image MakeImage(const u32* px, int w, int h)
{
    Image img;
    void* tex = nullptr;
    if (!g_dev ||
        FAILED(VCall<HRESULT>(g_dev, dev::CreateTexture, static_cast<UINT>(w), static_cast<UINT>(h), 1u, 0u,
                              21u /*A8R8G8B8*/, 1u /*MANAGED*/, &tex)) ||
        !tex)
        return img;
    struct
    {
        int pitch;
        u8* bits;
    } lr = {};
    if (FAILED(VCall<HRESULT>(tex, Tex_LockRect, 0u, static_cast<void*>(&lr), static_cast<const RECT*>(nullptr), 0u)))
    {
        VCall<ULONG>(tex, Release);
        return img;
    }
    for (int y = 0; y < h; ++y)
        memcpy(lr.bits + static_cast<size_t>(y) * lr.pitch, px + static_cast<size_t>(y) * w,
               static_cast<size_t>(w) * 4);
    VCall<HRESULT>(tex, Tex_UnlockRect, 0u);
    img.texture = tex, img.device = g_dev, img.w = w, img.h = h;
    return img;
}

bool UpdateImage(Image& img, int x, int y, int w, int h, const u32* argb)
{
    if (!img.texture || img.device != g_dev || !argb || w <= 0 || h <= 0 || x < 0 || y < 0 || x + w > img.w ||
        y + h > img.h)
        return false;
    struct
    {
        int pitch;
        u8* bits;
    } lr = {};
    const RECT r = {x, y, x + w, y + h};
    if (FAILED(VCall<HRESULT>(img.texture, Tex_LockRect, 0u, static_cast<void*>(&lr), &r, 0u)))
        return false;
    for (int yy = 0; yy < h; ++yy)
        memcpy(lr.bits + static_cast<size_t>(yy) * lr.pitch, argb + static_cast<size_t>(yy) * w, static_cast<size_t>(w) * 4);
    VCall<HRESULT>(img.texture, Tex_UnlockRect, 0u);
    return true;
}

bool BuildImage(Image& img, const std::vector<u32>& argb, int w, int h)
{
    FreeImage(img);
    if (w <= 0 || h <= 0 || argb.size() < static_cast<size_t>(w) * h)
        return false;
    img = MakeImage(argb.data(), w, h);
    return img.texture != nullptr;
}

bool ImageOnDevice(const Image& img) { return img.texture && img.device == g_dev; }

void FreeImage(Image& img)
{
    if (img.texture && img.device == g_dev)
        VCall<ULONG>(img.texture, Release);
    img = Image();
}

// The plain pass: a white 4x4 "font" without glyphs (Box / Gradient need a white texel).
static Font g_plain;
static void* g_plainDev = nullptr;
bool BeginPlain()
{
    if (!g_dev)
        return false;
    if (!g_plain.texture || g_plainDev != g_dev)
    {
        const u32 white[16] = {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
                               0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
                               0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF};
        const Image img = MakeImage(white, 4, 4);
        if (!img.texture)
            return false;
        g_plain.texture = img.texture, g_plain.texW = g_plain.texH = 4;
        g_plain.whiteU = g_plain.whiteV = 0.5f;
        g_plainDev = g_dev;
    }
    return Begin(g_plain);
}

void Sprite(const Image& img, float cx, float cy, float w, float h, float angle, u32 argb, bool additive)
{
    if (!g_font || g_soft || !img.texture || img.device != g_dev)
        return;
    g_batches.push_back({img.texture, g_verts.size(), additive, true, false, img.target});
    const float c = std::cos(angle), s = std::sin(angle), hw = w * 0.5f, hh = h * 0.5f;
    auto at = [&](float dx, float dy, float u, float v)
    { return Vertex{cx + dx * c - dy * s - 0.5f, cy + dx * s + dy * c - 0.5f, 0, 1, argb, u, v}; };
    const Vertex a = at(-hw, -hh, 0, 0), b = at(hw, -hh, 1, 0), d = at(hw, hh, 1, 1), e = at(-hw, hh, 0, 1);
    g_verts.insert(g_verts.end(), {a, b, d, a, d, e});
    g_batches.push_back({g_font->texture, g_verts.size()}); // following Box / Text calls
}

void Quad(const Image& img, const float xy[8], const float uv[8], const u32 argb[4], bool additive)
{
    if (!g_font || g_soft || !img.texture || img.device != g_dev)
        return;
    g_batches.push_back({img.texture, g_verts.size(), additive, true, false, img.target});
    auto at = [&](int i)
    { return Vertex{xy[i * 2] - 0.5f, xy[i * 2 + 1] - 0.5f, 0, 1, argb[i], uv[i * 2], uv[i * 2 + 1]}; };
    const Vertex a = at(0), b = at(1), c = at(2), d = at(3);
    g_verts.insert(g_verts.end(), {a, b, c, a, c, d});
    g_batches.push_back({g_font->texture, g_verts.size()}); // following Box / Text calls
}

void Triangles(const Image* img, const TriVertex* v, size_t count, bool additive, bool wrap)
{
    if (!g_font || g_soft || !v || count < 3)
        return;
    count -= count % 3;
    void* tex = img && img->texture && img->device == g_dev ? img->texture : g_font->texture;
    g_batches.push_back({tex, g_verts.size(), additive, true, wrap});
    g_verts.reserve(g_verts.size() + count);
    for (size_t i = 0; i < count; ++i)
        g_verts.push_back({v[i].x - 0.5f, v[i].y - 0.5f, v[i].z, v[i].rhw, v[i].argb, v[i].u, v[i].v});
    g_batches.push_back({g_font->texture, g_verts.size()}); // following Box / Text calls
}

void* Device() { return g_dev; }

bool SetFont(const Font& font)
{
    if (!g_font || (g_soft ? font.coverage.empty() : !font.texture))
        return false;
    g_font = &font;
    if (!g_soft)
    {
        if (g_batches.back().first == g_verts.size())
            g_batches.back().texture = font.texture;
        else
            g_batches.push_back({font.texture, g_verts.size()});
    }
    return true;
}

bool BeginSoftware(const Font& font, u32* pixels, int w, int h)
{
    if (font.coverage.empty() || !pixels)
        return false;
    g_font = &font;
    g_soft = pixels, g_softW = w, g_softH = h;
    g_verts.clear();
    return true;
}

// src over dst in premultiplied ARGB; argb is straight colour with alpha, scaled by coverage (0..255).
static void Blend(int x, int y, u32 argb, u32 cov)
{
    if (x < 0 || y < 0 || x >= g_softW || y >= g_softH)
        return;
    const u32 a = ((argb >> 24) * cov + 127) / 255;
    if (!a)
        return;
    u32& d = g_soft[static_cast<size_t>(y) * g_softW + x];
    const u32 inv = 255 - a;
    const u32 r = (((argb >> 16) & 0xFF) * a + ((d >> 16) & 0xFF) * inv + 127) / 255;
    const u32 g = (((argb >> 8) & 0xFF) * a + ((d >> 8) & 0xFF) * inv + 127) / 255;
    const u32 b = ((argb & 0xFF) * a + (d & 0xFF) * inv + 127) / 255;
    const u32 oa = a + ((d >> 24) * inv + 127) / 255;
    d = (oa << 24) | (r << 16) | (g << 8) | b;
}

static void Quad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, u32 c)
{
    x0 -= 0.5f, y0 -= 0.5f, x1 -= 0.5f, y1 -= 0.5f; // texel centers (D3D8 rasterization rules)
    const Vertex a = {x0, y0, 0, 1, c, u0, v0}, b = {x1, y0, 0, 1, c, u1, v0}, d = {x1, y1, 0, 1, c, u1, v1},
                 e = {x0, y1, 0, 1, c, u0, v1};
    g_verts.insert(g_verts.end(), {a, b, d, a, d, e});
}

void Box(float x, float y, float w, float h, u32 argb)
{
    if (!g_font)
        return;
    if (g_soft)
    {
        for (int yy = static_cast<int>(y); yy < static_cast<int>(y + h); ++yy)
            for (int xx = static_cast<int>(x); xx < static_cast<int>(x + w); ++xx)
                Blend(xx, yy, argb, 255);
        return;
    }
    Quad(x, y, x + w, y + h, g_font->whiteU, g_font->whiteV, g_font->whiteU, g_font->whiteV, argb);
}

void Gradient(float x, float y, float w, float h, u32 tl, u32 tr, u32 br, u32 bl)
{
    if (!g_font)
        return;
    if (g_soft)
    {
        auto mix = [](u32 a, u32 b, float t)
        {
            u32 o = 0;
            for (int s = 0; s < 32; s += 8)
                o |= static_cast<u32>(((a >> s) & 0xFF) * (1 - t) + ((b >> s) & 0xFF) * t + 0.5f) << s;
            return o;
        };
        for (int yy = static_cast<int>(y); yy < static_cast<int>(y + h); ++yy)
        {
            const float v = h > 1 ? (yy - y) / (h - 1) : 0;
            const u32 l = mix(tl, bl, v), r = mix(tr, br, v);
            for (int xx = static_cast<int>(x); xx < static_cast<int>(x + w); ++xx)
                Blend(xx, yy, mix(l, r, w > 1 ? (xx - x) / (w - 1) : 0), 255);
        }
        return;
    }
    const float u = g_font->whiteU, v = g_font->whiteV;
    const float x0 = x - 0.5f, y0 = y - 0.5f, x1 = x + w - 0.5f, y1 = y + h - 0.5f;
    const Vertex a = {x0, y0, 0, 1, tl, u, v}, b = {x1, y0, 0, 1, tr, u, v}, d = {x1, y1, 0, 1, br, u, v},
                 e = {x0, y1, 0, 1, bl, u, v};
    g_verts.insert(g_verts.end(), {a, b, d, a, d, e});
}

void Text(float x, float y, const std::wstring& s, u32 argb)
{
    if (!g_font)
        return;
    float pen = std::floor(x);
    y = std::floor(y);
    for (wchar_t c : s)
    {
        const Glyph* g = GlyphFor(*g_font, c);
        if (!g)
            continue;
        if (g->w > 0)
        {
            if (g_soft)
            {
                const int gx = static_cast<int>(g->u0 * g_font->texW + 0.5f),
                          gy = static_cast<int>(g->v0 * g_font->texH + 0.5f);
                for (int yy = 0; yy < g->h; ++yy)
                    for (int xx = 0; xx < g->w; ++xx)
                        Blend(static_cast<int>(pen) + g->ox + xx, static_cast<int>(y) + g->oy + yy, argb,
                              g_font->coverage[static_cast<size_t>(gy + yy) * g_font->texW + gx + xx]);
            }
            else
                Quad(pen + g->ox, y + g->oy, pen + g->ox + g->w, y + g->oy + g->h, g->u0, g->v0, g->u1, g->v1, argb);
        }
        pen += g->advance;
    }
}

void TextScaled(float x, float y, const std::wstring& s, u32 argb, float scale)
{
    if (!g_font)
        return;
    if (g_soft || scale == 1.0f) // the software target draws at the font's own size
    {
        Text(x, y, s, argb);
        return;
    }
    // linear filtering, no pixel snapping: any size between the atlas's (the glyphs keep 2 texels apart in it)
    g_batches.push_back({g_font->texture, g_verts.size(), false, true});
    float pen = x;
    for (wchar_t c : s)
    {
        const Glyph* g = GlyphFor(*g_font, c);
        if (!g)
            continue;
        if (g->w > 0)
        {
            const float x0 = pen + g->ox * scale, y0 = y + g->oy * scale;
            Quad(x0, y0, x0 + g->w * scale, y0 + g->h * scale, g->u0, g->v0, g->u1, g->v1, argb);
        }
        pen += g->advance * scale;
    }
    g_batches.push_back({g_font->texture, g_verts.size()}); // following Text calls: point-filtered again
}

size_t ZoomBegin()
{
    if (!g_font || g_soft || g_batches.empty())
        return g_verts.size();
    if (g_batches.back().first != g_verts.size()) // the range gets its own batches (the current state carried on)
    {
        Batch b = g_batches.back();
        b.first = g_verts.size();
        g_batches.push_back(b);
    }
    return g_verts.size();
}

void ZoomEnd(size_t from, float s, float ox, float oy)
{
    if (!g_font || g_soft || !(s > 0.0f && s < 1.0f) || from >= g_verts.size())
        return;
    // (the vertices carry the -0.5 texel-centre shift: zoomed about o in screen pixels, the shift kept)
    for (size_t i = from; i < g_verts.size(); ++i)
    {
        Vertex& v = g_verts[i];
        v.x = ox + (v.x + 0.5f - ox) * s - 0.5f;
        v.y = oy + (v.y + 0.5f - oy) * s - 0.5f;
    }
    for (Batch& b : g_batches) // (ZoomBegin split the batches at `from`)
        if (b.first >= from)
            b.linear = true;
    g_batches.push_back({g_font->texture, g_verts.size()}); // following Text calls: point-filtered again
}

static void SetRS(u32 state, u32 value) { VCall<HRESULT>(g_dev, dev::SetRenderState, state, value); }
static void SetTSS(u32 stage, u32 type, u32 value)
{
    VCall<HRESULT>(g_dev, dev::SetTextureStageState, stage, type, value);
}

static PassEndFn g_passEnd = nullptr; // (the pass recorder, while it records)
void SetPassListener(PassEndFn fn) { g_passEnd = fn; }

void End(bool ownScene)
{
    if (g_soft) // software target: already drawn
    {
        g_soft = nullptr;
        g_font = nullptr;
        return;
    }
    if (!g_dev || !g_font || g_verts.empty())
    {
        g_font = nullptr;
        return;
    }
    if (g_passEnd) // (the pass recorder: the batches as the loop below draws them)
    {
        std::vector<OpenBatch> open;
        for (size_t i = 0; i < g_batches.size(); ++i)
        {
            const size_t first = g_batches[i].first;
            const size_t last = i + 1 < g_batches.size() ? g_batches[i + 1].first : g_verts.size();
            if (last > first)
                open.push_back({g_batches[i].texture, g_verts.data() + first, last - first, g_batches[i].additive, g_batches[i].linear});
        }
        g_passEnd(open);
    }
    perf::Scope ps("render.End"); // (the device's part: the states, the draw calls; log.h)
    prof::Submit pf("submit.render", static_cast<u32>(g_verts.size()), static_cast<u32>(g_batches.size())); // (the HUD 2 profile, prof.h; TEST ONLY)
    renderstate::Saved kept; // (every state set below, and stream 0, which DrawPrimitiveUP leaves empty)
    if (!renderstate::Save(kept, g_dev, renderstate::kStream0)) // (nothing drawn; said once)
    {
        static bool s_said = false;
        if (!s_said)
            s_said = true, Log("render: the device does not tell its states (read %u refused): nothing of FLvibed's is drawn over the game", renderstate::g_stats.refusedGet);
        g_font = nullptr;
        return;
    }

    int sw = 0, sh = 0;
    ScreenSize(sw, sh);
    struct
    {
        u32 x, y, w, h;
        float minZ, maxZ;
    } vp = {0, 0, static_cast<u32>(sw), static_cast<u32>(sh), 0.0f, 1.0f};

    if (!ownScene || SUCCEEDED(VCall<HRESULT>(g_dev, dev::BeginScene)))
    {
        if (sw > 0)
            VCall<HRESULT>(g_dev, dev::SetViewport, static_cast<void*>(&vp));
        auto states = [] // (again after a caller's own drawing: Call)
        {
            SetRS(7, 0);     // ZENABLE
            SetRS(14, 0);    // ZWRITEENABLE
            SetRS(8, 3);     // FILLMODE solid
            SetRS(15, 0);    // ALPHATESTENABLE
            SetRS(27, 1);    // ALPHABLENDENABLE
            SetRS(19, 5);    // SRCBLEND srcalpha
            SetRS(20, 6);    // DESTBLEND invsrcalpha
            SetRS(171, 1);   // BLENDOP add
            SetRS(22, 1);    // CULLMODE none
            SetRS(28, 0);    // FOGENABLE
            SetRS(29, 0);    // SPECULARENABLE
            SetRS(52, 0);    // STENCILENABLE
            SetRS(137, 0);   // LIGHTING
            SetRS(152, 0);   // CLIPPLANEENABLE
            SetRS(168, 0xF); // COLORWRITEENABLE
            VCall<HRESULT>(g_dev, dev::SetPixelShader, 0u);
            VCall<HRESULT>(g_dev, dev::SetVertexShader, kFvf);
            VCall<HRESULT>(g_dev, dev::SetTexture, 1u, static_cast<void*>(nullptr));
            SetTSS(0, 1, 4);  // COLOROP modulate
            SetTSS(0, 2, 2);  // COLORARG1 texture
            SetTSS(0, 3, 0);  // COLORARG2 diffuse
            SetTSS(0, 4, 4);  // ALPHAOP modulate
            SetTSS(0, 5, 2);  // ALPHAARG1 texture
            SetTSS(0, 6, 0);  // ALPHAARG2 diffuse
            SetTSS(0, 11, 0); // TEXCOORDINDEX
            SetTSS(0, 24, 0); // TEXTURETRANSFORMFLAGS
            SetTSS(0, 13, 3); // ADDRESSU clamp
            SetTSS(0, 14, 3); // ADDRESSV clamp
            SetTSS(0, 16, 1); // MAGFILTER point (1:1 texels)
            SetTSS(0, 17, 1); // MINFILTER point
            SetTSS(0, 18, 0); // MIPFILTER none
            SetTSS(1, 1, 1);  // stage 1 COLOROP disable
            SetTSS(1, 4, 1);  // stage 1 ALPHAOP disable
        };
        states();
        bool opaque = false; // ALPHAOP as set above; an opaque batch's (and back after it) only where one is drawn
        for (size_t i = 0; i < g_batches.size(); ++i)
        {
            const size_t first = g_batches[i].first;
            const size_t last = i + 1 < g_batches.size() ? g_batches[i + 1].first : g_verts.size();
            if (last <= first)
                continue;
            if (g_batches[i].opaque != opaque)
                opaque = g_batches[i].opaque, SetTSS(0, 4, opaque ? 3 : 4); // ALPHAOP selectarg2 (diffuse) / modulate
            SetRS(20, g_batches[i].additive ? 2 : 6);   // DESTBLEND one / invsrcalpha
            SetTSS(0, 16, g_batches[i].linear ? 2 : 1); // MAGFILTER linear / point
            SetTSS(0, 17, g_batches[i].linear ? 2 : 1); // MINFILTER
            SetTSS(0, 13, g_batches[i].wrap ? 1 : 3);   // ADDRESSU wrap / clamp
            SetTSS(0, 14, g_batches[i].wrap ? 1 : 3);   // ADDRESSV
            VCall<HRESULT>(g_dev, dev::SetTexture, 0u, g_batches[i].texture);
            VCall<HRESULT>(g_dev, dev::DrawPrimitiveUP, 4u /*TRIANGLELIST*/, static_cast<UINT>((last - first) / 3),
                           static_cast<const void*>(g_verts.data() + first), static_cast<UINT>(sizeof(Vertex)));
        }
        if (ownScene)
            VCall<HRESULT>(g_dev, dev::EndScene);
    }
    renderstate::Restore(kept);
    g_font = nullptr;
}
} // namespace render
