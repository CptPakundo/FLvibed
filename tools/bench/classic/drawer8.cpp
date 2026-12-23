// The drawer's second device path (audit 326_ 4.2 "sent through the same chain the install uses"; 328_ C1b): the commands
// drawn through Direct3D 8 as the game asks it, by a d3d8.dll the caller names - the install's own graphics wrapper (HD
// Edition: dxwrapper's d3d8to9 stub, its dxwrapper.dll and dxwrapper.ini beside it, and whatever d3d9.dll that folder holds)
// or the system's Direct3D 8. Nothing of the wrapper is modelled here: its rewrites (filters, anisotropy, multisampling)
// happen in the wrapper, as in the game. The device is made as rp8.dll makes the game's (decomp RP8\RP8.cpp:2609-2627,
// 2968-3040): windowed, COPY swap effect, no multisampling asked, an automatic depth buffer, the vertex processing flag of the
// install's dacom.ini [RenderPipeline]; the picture is the back buffer, read as the reference capture reads the game's
// (CopyRects into a system-memory surface: tools\test\mptest\flmptest_classicref.h). No window is ever shown.
// Direct3D 8 has no header in the Windows SDK: the calls go through the vtable slots (d3d8.h's declaration order).
#include "cmd.h"
#include "d9probe.h"

#include <float.h>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace classic
{
namespace
{
template <typename R, typename... A> R V8(void* obj, int slot, A... a)
{
    using F = R(__stdcall*)(void*, A...);
    return reinterpret_cast<F>((*static_cast<void***>(obj))[slot])(obj, a...);
}
void Rel8(void*& o)
{
    if (o)
        V8<ULONG>(o, 2);
    o = nullptr;
}

// IDirect3D8 / IDirect3DDevice8 / IDirect3DTexture8 / IDirect3DSurface8 slots used here
enum : int
{
    D8_GetAdapterIdentifier = 5, D8_CreateDevice = 15,
    Dev_GetBackBuffer = 16, Dev_CreateTexture = 20, Dev_CreateImageSurface = 27, Dev_CopyRects = 28, Dev_BeginScene = 34,
    Dev_EndScene = 35, Dev_Clear = 36, Dev_SetTransform = 37, Dev_SetViewport = 40, Dev_SetMaterial = 42, Dev_SetLight = 44,
    Dev_LightEnable = 46, Dev_SetRenderState = 50, Dev_SetTexture = 61, Dev_SetTextureStageState = 63, Dev_DrawPrimitiveUP = 72,
    Dev_DrawIndexedPrimitiveUP = 73, Dev_SetVertexShader = 76,
    Tex_LockRect = 16, Tex_UnlockRect = 17,
    Surf_GetDesc = 8, Surf_LockRect = 9, Surf_UnlockRect = 10,
};

struct PresentParams8
{
    UINT w, h;
    DWORD format;
    UINT count;
    DWORD multisample, swap;
    HWND window;
    BOOL windowed, autoDepth;
    DWORD depthFormat, flags;
    UINT refresh, interval;
};
struct Locked8
{
    INT pitch;
    void* bits;
};

// How many of n pixels (X8R8G8B8) differ by more than tol in a colour channel
size_t PixelsApart(const u32* a, const u32* b, size_t n, int tol)
{
    size_t apart = 0;
    for (size_t i = 0; i < n; ++i)
        if ((a[i] ^ b[i]) & 0xFFFFFF)
            for (int ch = 0; ch < 24; ch += 8)
                if (abs(static_cast<int>((a[i] >> ch) & 255) - static_cast<int>((b[i] >> ch) & 255)) > tol)
                {
                    ++apart;
                    break;
                }
    return apart;
}

HWND HiddenWindow8()
{
    static HWND w = nullptr;
    if (!w)
        w = nofocus::HiddenWindow("flbench_classic_drawer8"); // never activatable (nofocus.h)
    return w;
}

u32 RowBytes8(u32 fmt, u32 w)
{
    if (fmt == MAKEFOURCC('D', 'X', 'T', '1'))
        return ((w + 3) / 4) * 8;
    if (fmt >= MAKEFOURCC('D', 'X', 'T', '2') && fmt <= MAKEFOURCC('D', 'X', 'T', '5'))
        return ((w + 3) / 4) * 16;
    return fmt == 21 || fmt == 22 ? w * 4 : fmt == 20 ? w * 3 : w * 2;
}

void* Upload8(void* dev, const Texture& t)
{
    void* tex = nullptr;
    const UINT levels = static_cast<UINT>(t.levels.size());
    if (FAILED(V8<HRESULT>(dev, Dev_CreateTexture, static_cast<UINT>(t.w), static_cast<UINT>(t.h), levels, 0ul,
                           static_cast<DWORD>(t.format), 1ul /* D3DPOOL_MANAGED */, &tex)) || !tex)
        return nullptr;
    const bool dxt = t.format >= MAKEFOURCC('D', 'X', 'T', '1') && t.format <= MAKEFOURCC('D', 'X', 'T', '5');
    for (UINT l = 0; l < levels; ++l)
    {
        const u32 w = (std::max)(1u, t.w >> l), h = (std::max)(1u, t.h >> l);
        const u32 row = RowBytes8(t.format, w), rows = dxt ? (h + 3) / 4 : h;
        Locked8 lr = {};
        if (FAILED(V8<HRESULT>(tex, Tex_LockRect, l, &lr, static_cast<const RECT*>(nullptr), 0ul)))
            continue;
        const auto& src = t.levels[l];
        for (u32 y = 0; y < rows && (static_cast<size_t>(y) + 1) * row <= src.size(); ++y)
            memcpy(static_cast<u8*>(lr.bits) + static_cast<size_t>(y) * lr.pitch, src.data() + static_cast<size_t>(y) * row, row);
        V8<HRESULT>(tex, Tex_UnlockRect, l);
    }
    return tex;
}
} // namespace

bool ChainCaps(const Chain& chain, u32& maxW, u32& maxH, u32& vendor, u32& device, std::string& why)
{
    maxW = maxH = vendor = device = 0;
    if (!nofocus::EnterPrivateDesktop(why)) // before the chain's DLLs load (nofocus.h, opt-in)
        return false;
    SetDllDirectoryA(chain.dir.c_str());
    const std::string path = chain.dir + "\\d3d8.dll";
    HMODULE lib = chain.dir.empty() ? LoadLibraryA("d3d8.dll") : LoadLibraryExA(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    auto create = lib ? reinterpret_cast<void*(WINAPI*)(UINT)>(GetProcAddress(lib, "Direct3DCreate8")) : nullptr;
    void* d3d = create ? create(220) : nullptr;
    if (!d3d)
        return why = "no Direct3D 8 from " + (chain.dir.empty() ? std::string("the system's d3d8.dll") : path), false;
    // D3DCAPS8: MaxTextureWidth +0x58, MaxTextureHeight +0x5C; D3DADAPTER_IDENTIFIER8: VendorId +1032, DeviceId +1036
    u8 caps[0x200] = {}, ident[1024 + 8 + 16 + 16 + 4 + 64] = {};
    const HRESULT hr = V8<HRESULT>(d3d, 13 /* GetDeviceCaps */, 0u, 1ul /* HAL */, static_cast<void*>(caps));
    const HRESULT hi = V8<HRESULT>(d3d, D8_GetAdapterIdentifier, 0u, 0ul, static_cast<void*>(ident));
    Rel8(d3d);
    if (FAILED(hr) || FAILED(hi))
        return why = "Direct3D 8 GetDeviceCaps / GetAdapterIdentifier refused", false;
    memcpy(&maxW, caps + 0x58, 4), memcpy(&maxH, caps + 0x5C, 4);
    memcpy(&vendor, ident + 1032, 4), memcpy(&device, ident + 1036, 4);
    why = chain.dir.empty() ? "the system's Direct3D 8" : "Direct3D 8 through " + path;
    return true;
}

namespace
{
bool RenderChainOnce(const Target& target, const std::vector<DrawCmd>& cmds, const Chain& chain, Result& out);
}

// (a refusal tried once more after 2 s, both answers and the memory named when it fails again: drawer.cpp RenderTwice)
bool RenderChain(const Target& target, const std::vector<DrawCmd>& cmds, const Chain& chain, Result& out)
{
    return RenderTwice(out, [&](Result& r) { return RenderChainOnce(target, cmds, chain, r); });
}

namespace
{
bool RenderChainOnce(const Target& target, const std::vector<DrawCmd>& cmds, const Chain& chain, Result& out)
{
    out = Result{};
    if (!nofocus::EnterPrivateDesktop(out.error)) // before the chain's DLLs load (nofocus.h, opt-in)
        return false;
    // the folder's own DLLs first (its d3d9.dll, when it has one, is what the wrapper loads, as in the game's folder)
    SetDllDirectoryA(chain.dir.c_str());
    const std::string path = chain.dir + "\\d3d8.dll";
    HMODULE lib = chain.dir.empty() ? LoadLibraryA("d3d8.dll") : LoadLibraryExA(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    auto create = lib ? reinterpret_cast<void*(WINAPI*)(UINT)>(GetProcAddress(lib, "Direct3DCreate8")) : nullptr;
    void* d3d = create ? create(220 /* D3D_SDK_VERSION of Direct3D 8.1 */) : nullptr;
    if (!d3d)
    {
        out.error = "no Direct3D 8 from " + (chain.dir.empty() ? std::string("the system's d3d8.dll") : path);
        return false;
    }
    char ident[1024 + 8 + 16 + 16 + 4 + 64] = {};
    V8<HRESULT>(d3d, D8_GetAdapterIdentifier, 0u, 0ul, static_cast<void*>(ident));
    PresentParams8 pp = {};
    pp.w = static_cast<UINT>(target.w), pp.h = static_cast<UINT>(target.h);
    pp.format = 22; // X8R8G8B8, as the game's back buffer (the capture's "backbuffer ... format 22")
    pp.count = 1;
    pp.swap = 3; // D3DSWAPEFFECT_COPY: rp8's windowed choice
    pp.window = HiddenWindow8();
    pp.windowed = TRUE, pp.autoDepth = TRUE;
    void* dev = nullptr;
    HRESULT hr = E_FAIL;
    for (DWORD depth : {chain.depthFormat, 77ul /* D24X8 */, 75ul /* D24S8 */, 80ul /* D16 */})
    {
        if (!depth)
            continue;
        pp.depthFormat = depth;
        hr = V8<HRESULT>(d3d, D8_CreateDevice, 0u, 1ul /* HAL */, pp.window, chain.behaviour, &pp, &dev);
        if (SUCCEEDED(hr) && dev)
            break;
    }
    if (!dev)
    {
        Rel8(d3d);
        char b[96];
        sprintf_s(b, "CreateDevice refused (0x%08lX)", static_cast<unsigned long>(hr));
        out.error = b;
        return false;
    }
    void* bb = nullptr;
    u32 desc[8] = {};
    if (FAILED(V8<HRESULT>(dev, Dev_GetBackBuffer, 0u, 0ul, &bb)) || !bb)
    {
        Rel8(dev), Rel8(d3d);
        out.error = "no back buffer";
        return false;
    }
    V8<HRESULT>(bb, Surf_GetDesc, static_cast<void*>(desc));
    char info[700];
    sprintf_s(info, "%s through %s, behaviour 0x%lX, depth %lu; back buffer %ux%u format %u multisample %u", ident + 512,
              chain.dir.empty() ? "the system's d3d8.dll" : path.c_str(), chain.behaviour, pp.depthFormat, desc[6], desc[7], desc[0],
              desc[5]);
    out.device = info;
    V8<HRESULT>(dev, Dev_Clear, 0ul, static_cast<const void*>(nullptr), 3ul /* TARGET | ZBUFFER */, 0xFF000000ul | target.clear, 1.0f,
                0ul);
    // a probe (FLBENCH_FPU = 24 | 53 | 64): the x87 precision the draws run under (Direct3D sets 24 at CreateDevice without
    // FPU_PRESERVE; a game may set another after)
    if (const char* fpu = getenv("FLBENCH_FPU"))
    {
        unsigned cw = 0;
        const unsigned pc = !strcmp(fpu, "64") ? _PC_64 : !strcmp(fpu, "53") ? _PC_53 : _PC_24;
        _controlfp_s(&cw, pc, _MCW_PC);
        out.device += std::string(", x87 precision ") + fpu;
    }
    std::map<const Texture*, void*> uploaded;    // (each texture object to its device texture; owned by byContent)
    std::map<std::string, void*> byContent;
    // Probes of the card's own spread (audit 341_ "C6d"; docs\game\rendering.md "The card's two resolves"), never defaults
    // (on a multisampled back buffer with FLBENCH_CARD_SPREAD = 1: settled after every draw otherwise, below, it has none):
    //   FLBENCH_REPEAT = n            the frame drawn n times on this one device (a Clear between), each read back: the report
    //                                 counts the pixels every repeat differs from the first by; the picture kept is the last
    //   FLBENCH_REPEAT_PRESENT = 1    a Present between the repeats, as the game's frames have
    //   FLBENCH_REPEAT_DUMP = <path>  every repeat after the first written as <path>_<n>.png (resolve_states.py's bench set)
    //   FLBENCH_CHUNK = n             a triangle list handed over in calls of at most n triangles: more calls, and more of the
    //                                 picture's 8x4 blocks come out resolved the other way
    //   FLBENCH_REREAD = 1            the same back buffer read back twice, nothing drawn between (0 px differ: a second
    //                                 resolve repeats the first; the spread comes with the frame's drawing)
    //   FLBENCH_SUBPIXEL = dx,dy      the whole frame drawn shifted by (dx, dy) pixels (audit 326_ "HD DARKENING"): through a
    //                                 chain without multisampling, one picture per sample position of the card's 8x pattern
    //                                 gives that sample's value at every pixel, so both of the card's resolves can be computed
    //                                 exactly (sample_resolve.py)
    const char* repeatEnv = getenv("FLBENCH_REPEAT");
    const char* chunkEnv = getenv("FLBENCH_CHUNK");
    float shift[2] = {0, 0};
    if (const char* sp = getenv("FLBENCH_SUBPIXEL"))
    {
        if (sscanf_s(sp, "%f,%f", &shift[0], &shift[1]) == 2)
        {
            char b[64];
            sprintf_s(b, ", shifted %g,%g px", shift[0], shift[1]);
            out.device += b;
        }
        else
            shift[0] = shift[1] = 0;
    }
    const char* dumpEnv = getenv("FLBENCH_REPEAT_DUMP");
    const int passes = repeatEnv ? (std::max)(1, atoi(repeatEnv)) : 1;
    const UINT chunk = chunkEnv ? static_cast<UINT>((std::max)(0, atoi(chunkEnv))) : 0;
    std::vector<u32> firstPicture;
    bool ok = false;
    void* sys = nullptr;
    void* resolveRt = nullptr; // the `resolve` commands' target (below)
    const HRESULT sysHr =
        V8<HRESULT>(dev, Dev_CreateImageSurface, static_cast<UINT>(desc[6]), static_cast<UINT>(desc[7]), static_cast<DWORD>(desc[0]), &sys);
    HRESULT copyHr = E_FAIL, lockHr = E_FAIL;
    //   FLBENCH_PROBE = <file>        the Direct3D 9 device under the chain's d3d8 one (d9probe.h) described, its states written
    //                                 at the frame's start and their changes after every draw, and with FLBENCH_PROBE_RECTS =
    //                                 x0,y0,x1,y1[;...] the back buffer read back after every draw and those pixels written: the
    //                                 same lines as the game's capture writes (flmptest_classicref.h, FLVIBED_CLASSICREF_PROBE),
    //                                 for the last repeat only (audit 326_ "HD DARKENING")
    // the Direct3D 9 device under HD Edition's dxwrapper (only there: a d3d8 device whose code is dxwrapper.dll's), for a logged
    // multisampling OFF (below, at the draw)
    void* d9below = nullptr;
    {
        std::string m = d9probe::ModuleOf(*static_cast<void**>(dev));
        for (char& ch : m)
            ch = static_cast<char>(tolower(static_cast<unsigned char>(ch)));
        if (m.size() >= 13 && !m.compare(m.size() - 13, 13, "dxwrapper.dll") && !getenv("FLBENCH_MSAA_AS_SENT"))
            d9below = d9probe::Find(dev).device;
        if (d9below)
            out.device += ", multisampling OFF held on the Direct3D 9 device under the wrapper";
    }
    // FLVIBED_CLASSICREF_SYNC (flbench prove's environment reaches its judges; tools\test\mptest\flmptest_classicref.h): the back
    // buffer resolved after every draw, as the capture did in the game, so both pictures come of the same call sequence
    const bool syncDraws = getenv("FLVIBED_CLASSICREF_SYNC") != nullptr;
    if (syncDraws)
        out.device += ", the back buffer resolved after every draw (FLVIBED_CLASSICREF_SYNC)";
    // The multisampled back buffer settled (unit benchdet, 5 Dec 2026; docs\game\rendering.md "The card's two resolves"):
    // resolved into a video-memory target (no read-back, no wait) after every draw, and after every triangle of a
    // depth-tested triangle list (a 3D model), so which way the card resolves a block hangs much less on when the triangles
    // reach it. Measured on a 1280x800 docked walk through HD Edition's 8x chain, three runs side by side: unsettled, every
    // frame 200-2 200 px apart (with or without its 'SSAA'); so settled, 176 of 180 frames byte-equal (the rest: 8-15 px
    // where one draw writes a block more than once), the game judge as before (173 of 180, the pixels it cannot judge 1 655
    // against 1 818) and nearer the game's frame (frames 0 / 60 / 173: 34 / 204 / 157 px off it, unsettled about 2 200 /
    // 1 000 / 380-1 270). FLBENCH_SETTLE_TRIANGLES = 1: every triangle list settled triangle by triangle: 180 of 180 byte-
    // equal (the setting for one bench picture against another), but 10 000-23 000 px off the game (blocks the other way:
    // the judge's unjudged pixels 158 217). FLBENCH_CARD_SPREAD = 1: not settled (the card's own spread: the probes above).
    // FLBENCH_CHUNK's draws are settled after the draw. The capture's FLVIBED_CLASSICREF_SYNC read-back after every draw
    // settles too (not by triangle), and so does a wait for the card to go idle (an event query, no resolve: the same
    // picture); 'SSAA' off alone does not (4-71 px apart), multisampling off does. FLBENCH_NO_MSAA = 1: multisampling held
    // off on every draw (every sample of a pixel alike): single-valued, far from the game (261 508 px at frame 173). So the
    // way a block resolves hangs on when the triangles reach the card; the state inside it stays unknown. (rendering.md's
    // "not found to matter: a read-back between the draws" was judged against the game, not run against run.)
    // Runs: FLvibed-lane-benchdet\scratch\ rep (frames), walk3\p* (by draws), t* (by triangles), d* (default), judge_*.
    const bool noMsaa = desc[5] && getenv("FLBENCH_NO_MSAA") != nullptr;
    const bool settle = desc[5] && !noMsaa && !syncDraws && !getenv("FLBENCH_CARD_SPREAD");
    const bool everyTriangle = getenv("FLBENCH_SETTLE_TRIANGLES") != nullptr;
    if (noMsaa)
        out.device += ", multisampling held off on every draw (FLBENCH_NO_MSAA)";
    if (settle)
        out.device += everyTriangle ? ", the back buffer settled after every triangle (FLBENCH_SETTLE_TRIANGLES)"
                                    : ", the back buffer settled after every draw (a depth-tested one after every triangle)";
    HRESULT settleHr = S_OK; // (the first settle that failed: the picture is refused, never passed off as settled)
    auto settleNow = [&]() { // (the same CopyRects as a `resolve` command, into its target)
        HRESULT hr = S_OK;
        if (!resolveRt)
            hr = V8<HRESULT>(dev, 25 /* CreateRenderTarget */, static_cast<UINT>(desc[6]), static_cast<UINT>(desc[7]),
                             static_cast<DWORD>(desc[0]), 0ul /* no multisampling */, FALSE, &resolveRt);
        if (SUCCEEDED(hr))
            hr = resolveRt ? V8<HRESULT>(dev, Dev_CopyRects, bb, static_cast<const RECT*>(nullptr), 0u, resolveRt, static_cast<const POINT*>(nullptr))
                           : E_FAIL;
        if (FAILED(hr) && SUCCEEDED(settleHr))
            settleHr = hr;
    };
    FILE* probe = nullptr;
    void* d9 = nullptr;
    d9probe::State d9prev;
    const std::vector<d9probe::Rect> probeRects = d9probe::ParseRects(getenv("FLBENCH_PROBE_RECTS"));
    if (const char* pf = getenv("FLBENCH_PROBE"))
        if (fopen_s(&probe, pf, "wb") == 0 && probe)
        {
            const d9probe::Found found = d9probe::Find(dev);
            d9 = found.device;
            fprintf(probe, "d9chain %s\n", found.path.c_str());
            if (d9)
                d9probe::WriteDevice(probe, d9);
        }
    auto probeAt = [&](const std::string& where) {
        if (!probe)
            return;
        if (d9)
            d9probe::WriteStates(probe, where.c_str(), d9probe::Read(d9), d9prev);
        Locked8 pl = {};
        if (!probeRects.empty() && sys &&
            SUCCEEDED(V8<HRESULT>(dev, Dev_CopyRects, bb, static_cast<const RECT*>(nullptr), 0u, sys, static_cast<const POINT*>(nullptr))) &&
            SUCCEEDED(V8<HRESULT>(sys, Surf_LockRect, static_cast<void*>(&pl), static_cast<const RECT*>(nullptr), 0x10ul)))
        {
            std::vector<DWORD> px(static_cast<size_t>(desc[6]) * desc[7]);
            for (u32 y = 0; y < desc[7]; ++y)
                memcpy(&px[static_cast<size_t>(y) * desc[6]], static_cast<u8*>(pl.bits) + static_cast<size_t>(y) * pl.pitch, desc[6] * 4);
            V8<HRESULT>(sys, Surf_UnlockRect);
            d9probe::WritePixels(probe, where.c_str(), probeRects, px.data(), static_cast<int>(desc[6]), static_cast<int>(desc[7]));
        }
    };
    for (int pass = 0; pass < passes; ++pass)
    {
        if (pass)
        {
            if (getenv("FLBENCH_REPEAT_PRESENT"))
                V8<HRESULT>(dev, 15 /* Present */, static_cast<const RECT*>(nullptr), static_cast<const RECT*>(nullptr),
                            static_cast<HWND>(nullptr), static_cast<const void*>(nullptr));
            V8<HRESULT>(dev, Dev_Clear, 0ul, static_cast<const void*>(nullptr), 3ul, 0xFF000000ul | target.clear, 1.0f, 0ul);
        }
        V8<HRESULT>(dev, Dev_BeginScene);
        for (DWORD s = 0; s < 2; ++s)
            V8<HRESULT>(dev, Dev_SetTransform, 16ul + s /* D3DTS_TEXTURE0 */, static_cast<const void*>(
                target.entryTtKnown[s] ? target.entryTt[s].data() : Stage{}.tt.data()));
        const bool probing = probe && pass == passes - 1;
        if (probing)
            probeAt("entry");
        int drawNo = 0;
        for (const DrawCmd& c : cmds)
        {
            if (c.tag == "resolve") // the game's resolve of its back buffer here (FLvibed's render::ResolveBackBuffer before
            {                       // HUD 2's text layers, logged by the capture): the same CopyRects into a render target
                if (desc[5] && !resolveRt)
                    V8<HRESULT>(dev, 25 /* CreateRenderTarget */, static_cast<UINT>(desc[6]), static_cast<UINT>(desc[7]),
                                static_cast<DWORD>(desc[0]), 0ul /* no multisampling */, FALSE, &resolveRt);
                if (resolveRt)
                    V8<HRESULT>(dev, Dev_CopyRects, bb, static_cast<const RECT*>(nullptr), 0u, resolveRt, static_cast<const POINT*>(nullptr));
                continue;
            }
            if (c.tag == "present") // a frame boundary (a probe: the card's state across a Present, as the game's frames have)
            {
                V8<HRESULT>(dev, Dev_EndScene);
                V8<HRESULT>(dev, 15 /* Present */, static_cast<const RECT*>(nullptr), static_cast<const RECT*>(nullptr),
                            static_cast<HWND>(nullptr), static_cast<const void*>(nullptr));
                V8<HRESULT>(dev, Dev_BeginScene);
                continue;
            }
            for (const auto& r : c.rs)
                V8<HRESULT>(dev, Dev_SetRenderState, static_cast<DWORD>(r.first), static_cast<DWORD>(r.second));
            for (DWORD s = 0; s < 4; ++s)
            {
                const Stage& st = c.st[s];
                if (static_cast<int>(s) >= c.stages)
                {
                    V8<HRESULT>(dev, Dev_SetTextureStageState, s, 1ul /* COLOROP */, 1ul /* DISABLE */);
                    V8<HRESULT>(dev, Dev_SetTextureStageState, s, 4ul /* ALPHAOP */, 1ul);
                    V8<HRESULT>(dev, Dev_SetTexture, s, static_cast<void*>(nullptr));
                    continue;
                }
                // every stage state as the game's device held it, filters included (Direct3D 8 keeps them on the stage)
                for (const auto& t : st.tss)
                    V8<HRESULT>(dev, Dev_SetTextureStageState, s, static_cast<DWORD>(t.first), static_cast<DWORD>(t.second));
                void* tex = nullptr;
                if (st.tex)
                {
                    auto it = uploaded.find(st.tex.get());
                    if (it != uploaded.end())
                        tex = it->second;
                    else // one device texture per content (cmd.h TextureContentKey)
                    {
                        const std::string key = TextureContentKey(*st.tex);
                        auto ic = byContent.find(key);
                        tex = uploaded[st.tex.get()] = ic != byContent.end() ? ic->second : (byContent[key] = Upload8(dev, *st.tex));
                    }
                }
                V8<HRESULT>(dev, Dev_SetTexture, s, tex);
                if (st.ttSet) // (else the matrix before stands, as on the game's device: cmd.h Stage::ttSet)
                    V8<HRESULT>(dev, Dev_SetTransform, 16ul + s /* D3DTS_TEXTURE0 */, static_cast<const void*>(st.tt.data()));
            }
            // A logged MULTISAMPLEANTIALIAS OFF held on the device itself (audit 326_ "HD DARKENING"): the logged value is the
            // device's (the capture's probe read the Direct3D 9 device below the wrapper: equal at all 12 084 draws of both HD
            // Editions' docked0 walks at 1024x768), but the calls above cannot always land it through HD Edition's dxwrapper,
            // which turns multisampling on at every SetRenderState of it and decides it by the filter calls: upstream's 1.9
            // reads stage 0's MIN back ANISOTROPIC where the game set POINT (its text pages, MAG then MIN POINT: 0x417F10), so
            // the logged MIN sent again turned multisampling back ON there (upstream docked0 frame 146's miss). So an OFF is set
            // on the Direct3D 9 device under the wrapper (d9probe.h Find: no reference taken), after every call of the draw.
            // Only an OFF: a native text command asks ON with POINT filters and leaves the off to the wrapper (text.cpp
            // TextCmd), as the game's calls do. FLBENCH_MSAA_AS_SENT = 1: not set (a probe)
            if (auto ms = c.rs.find(161 /* D3DRS_MULTISAMPLEANTIALIAS */); d9below && ms != c.rs.end() && ms->second == 0)
                d9probe::Call<HRESULT>(d9below, d9probe::D9_SetRenderState, 161ul, 0ul);
            if (noMsaa) // (FLBENCH_NO_MSAA, above: every sample of a pixel the same value)
                d9below ? d9probe::Call<HRESULT>(d9below, d9probe::D9_SetRenderState, 161ul, 0ul)
                        : V8<HRESULT>(dev, Dev_SetRenderState, 161ul /* D3DRS_MULTISAMPLEANTIALIAS */, 0ul);
            V8<HRESULT>(dev, Dev_SetTransform, 256ul /* WORLD */, static_cast<const void*>(c.world.data()));
            V8<HRESULT>(dev, Dev_SetTransform, 2ul /* VIEW */, static_cast<const void*>(c.view.data()));
            struct
            {
                DWORD x, y, w, h;
                float zn, zf;
            } vp = {c.vp[0], c.vp[1], c.vp[2], c.vp[3], c.vpz[0], c.vpz[1]};
            if (!vp.w || !vp.h)
                vp = {0, 0, static_cast<DWORD>(target.w), static_cast<DWORD>(target.h), 0.0f, 1.0f};
            const bool rhw = (c.fvf & 0xE) == 4; // D3DFVF_XYZRHW: screen positions, shifted in the vertices
            std::array<float, 16> proj = c.proj;
            if ((shift[0] || shift[1]) && !rhw) // clip x += 2 dx / w * clip w; clip y -= 2 dy / h * clip w (row vectors)
                for (int i = 0; i < 4; ++i)
                    proj[i * 4 + 0] += 2.0f * shift[0] / static_cast<float>(vp.w) * proj[i * 4 + 3],
                        proj[i * 4 + 1] -= 2.0f * shift[1] / static_cast<float>(vp.h) * proj[i * 4 + 3];
            V8<HRESULT>(dev, Dev_SetTransform, 3ul /* PROJECTION */, static_cast<const void*>(proj.data()));
            std::vector<u8> moved;
            if ((shift[0] || shift[1]) && rhw && c.stride >= 8)
            {
                moved = c.verts;
                for (size_t at = 0; at + 8 <= moved.size(); at += c.stride)
                {
                    float xy[2];
                    memcpy(xy, moved.data() + at, 8);
                    xy[0] += shift[0], xy[1] += shift[1];
                    memcpy(moved.data() + at, xy, 8);
                }
            }
            const u8* verts = moved.empty() ? c.verts.data() : moved.data();
            V8<HRESULT>(dev, Dev_SetViewport, static_cast<const void*>(&vp));
            V8<HRESULT>(dev, Dev_SetMaterial, static_cast<const void*>(c.mat.data()));
            for (DWORD i = 0; i < 8; ++i)
                V8<HRESULT>(dev, Dev_LightEnable, i, FALSE);
            for (size_t i = 0; i < c.lights.size() && i < 8; ++i)
            {
                V8<HRESULT>(dev, Dev_SetLight, static_cast<DWORD>(i), static_cast<const void*>(c.lights[i].data()));
                V8<HRESULT>(dev, Dev_LightEnable, static_cast<DWORD>(i), TRUE);
            }
            V8<HRESULT>(dev, Dev_SetVertexShader, static_cast<DWORD>(c.fvf)); // Direct3D 8: the FVF is the vertex shader handle
            const UINT nverts = c.stride ? static_cast<UINT>(c.verts.size() / c.stride) : 0;
            const auto z = c.rs.find(7 /* D3DRS_ZENABLE */);
            const bool perTriangle = settle && !chunk && nverts && c.prims && c.prim == 4 /* TRIANGLELIST */ &&
                                     (everyTriangle || (z != c.rs.end() && z->second));
            HRESULT dr = E_FAIL;
            if (chunk && nverts && c.prims && c.idx.empty() && c.prim == 4 /* TRIANGLELIST */)
                for (UINT at = 0; at < static_cast<UINT>(c.prims); at += chunk)
                    dr = V8<HRESULT>(dev, Dev_DrawPrimitiveUP, 4ul, (std::min)(chunk, static_cast<UINT>(c.prims) - at),
                                     static_cast<const void*>(verts + static_cast<size_t>(at) * 3 * c.stride),
                                     static_cast<UINT>(c.stride));
            else if (perTriangle) // (a depth-tested triangle list settled after every triangle: above)
                for (UINT at = 0; at < static_cast<UINT>(c.prims); ++at)
                {
                    dr = c.idx.empty()
                             ? V8<HRESULT>(dev, Dev_DrawPrimitiveUP, 4ul, 1u,
                                           static_cast<const void*>(verts + static_cast<size_t>(at) * 3 * c.stride), static_cast<UINT>(c.stride))
                             : V8<HRESULT>(dev, Dev_DrawIndexedPrimitiveUP, 4ul, 0u, nverts, 1u,
                                           static_cast<const void*>(c.idx.data() + static_cast<size_t>(at) * 3), 101ul /* D3DFMT_INDEX16 */,
                                           static_cast<const void*>(verts), static_cast<UINT>(c.stride));
                    if (FAILED(dr))
                        break;
                    settleNow();
                }
            else if (nverts && c.prims)
                dr = c.idx.empty()
                         ? V8<HRESULT>(dev, Dev_DrawPrimitiveUP, static_cast<DWORD>(c.prim), static_cast<UINT>(c.prims),
                                       static_cast<const void*>(verts), static_cast<UINT>(c.stride))
                         : V8<HRESULT>(dev, Dev_DrawIndexedPrimitiveUP, static_cast<DWORD>(c.prim), 0u, nverts,
                                       static_cast<UINT>(c.prims), static_cast<const void*>(c.idx.data()), 101ul /* D3DFMT_INDEX16 */,
                                       static_cast<const void*>(verts), static_cast<UINT>(c.stride));
            SUCCEEDED(dr) ? ++out.drawn : ++out.failed;
            if (syncDraws && sys) // (the capture's FLVIBED_CLASSICREF_SYNC: the same resolve after every draw as the game's frame had)
                V8<HRESULT>(dev, Dev_CopyRects, bb, static_cast<const RECT*>(nullptr), 0u, sys, static_cast<const POINT*>(nullptr));
            if (settle && !perTriangle) // (else settled triangle by triangle above)
                settleNow();
            if (probing) // (named by the command's tag: a replay's is the capture's draw number)
                probeAt("cmd" + std::to_string(drawNo) + ":" + (c.tag.empty() ? std::string("-") : c.tag));
            ++drawNo;
        }
        if (probing)
            probeAt("end");
        V8<HRESULT>(dev, Dev_EndScene);
        ok = false;
        Locked8 lr = {};
        // (each step's answer kept: a read-back that fails says which call refused and how)
        copyHr = sys ? V8<HRESULT>(dev, Dev_CopyRects, bb, static_cast<const RECT*>(nullptr), 0u, sys, static_cast<const POINT*>(nullptr)) : E_FAIL;
        lockHr = sys && SUCCEEDED(copyHr) ? V8<HRESULT>(sys, Surf_LockRect, static_cast<void*>(&lr), static_cast<const RECT*>(nullptr), 0x10ul /* READONLY */) : E_FAIL;
        if (sys && SUCCEEDED(copyHr) && SUCCEEDED(lockHr))
        {
            out.w = static_cast<int>(desc[6]), out.h = static_cast<int>(desc[7]);
            out.bgra.resize(static_cast<size_t>(out.w) * out.h);
            for (int y = 0; y < out.h; ++y)
                memcpy(&out.bgra[static_cast<size_t>(y) * out.w], static_cast<u8*>(lr.bits) + static_cast<size_t>(y) * lr.pitch,
                       static_cast<size_t>(out.w) * 4);
            V8<HRESULT>(sys, Surf_UnlockRect);
            ok = SUCCEEDED(settleHr);
        }
        if (!ok)
            break;
        if (getenv("FLBENCH_REREAD") &&
            SUCCEEDED(V8<HRESULT>(dev, Dev_CopyRects, bb, static_cast<const RECT*>(nullptr), 0u, sys, static_cast<const POINT*>(nullptr))) &&
            SUCCEEDED(V8<HRESULT>(sys, Surf_LockRect, static_cast<void*>(&lr), static_cast<const RECT*>(nullptr), 0x10ul)))
        {
            size_t differ = 0;
            for (int y = 0; y < out.h; ++y)
                differ += PixelsApart(&out.bgra[static_cast<size_t>(y) * out.w],
                                      reinterpret_cast<const u32*>(static_cast<u8*>(lr.bits) + static_cast<size_t>(y) * lr.pitch),
                                      static_cast<size_t>(out.w), 0);
            V8<HRESULT>(sys, Surf_UnlockRect);
            out.device += "; reread " + std::to_string(pass) + ": " + std::to_string(differ) + " px differ";
        }
        if (passes > 1 && !pass)
            firstPicture = out.bgra;
        else if (passes > 1)
        {
            out.device += "; repeat " + std::to_string(pass) + ": " +
                          std::to_string(PixelsApart(out.bgra.data(), firstPicture.data(), out.bgra.size(), 0)) +
                          " px differ from the first (" +
                          std::to_string(PixelsApart(out.bgra.data(), firstPicture.data(), out.bgra.size(), 2)) + " over 2)";
            if (dumpEnv)
                WriteFrame(std::string(dumpEnv) + "_" + std::to_string(pass) + ".png", out.bgra.data(), out.w, out.h);
        }
    }
    if (!ok)
    {
        char b[200];
        if (!sys)
            sprintf_s(b, "read-back failed: no %lux%lu system-memory surface (CreateImageSurface 0x%08lX)", static_cast<unsigned long>(desc[6]),
                      static_cast<unsigned long>(desc[7]), static_cast<unsigned long>(sysHr));
        else if (FAILED(settleHr))
            sprintf_s(b, "the settle's resolve failed (0x%08lX): the picture would not repeat", static_cast<unsigned long>(settleHr));
        else
            sprintf_s(b, "read-back failed (CopyRects 0x%08lX, LockRect 0x%08lX)", static_cast<unsigned long>(copyHr),
                      static_cast<unsigned long>(lockHr));
        out.error = b;
    }
    if (probe)
        fclose(probe);
    for (auto& u : byContent)
        Rel8(u.second);
    Rel8(resolveRt), Rel8(sys), Rel8(bb), Rel8(dev), Rel8(d3d);
    return ok;
}
} // namespace
} // namespace classic
