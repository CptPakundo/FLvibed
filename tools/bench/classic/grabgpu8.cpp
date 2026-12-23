// `flbench classic grabgpu`: the subtitles' held comm portrait copied on the card (core\game\render_copy.cpp, the game's own
// code; portrait_gpu) proven on a renderer chain's Direct3D 8 device as rp8.dll makes it (gpuchain8.cpp's device: windowed,
// COPY, X8R8G8B8, a hidden window on the private desktop). TEST-ONLY: nothing a player runs.
// The game's order: a frame drawn, then (in Present, outside the scene) the slot's region copied into a render-target texture
// every capture; when the window closes that texture becomes the held picture and the next capture makes another; both are
// released before a device Reset (display.cpp DropCardPortrait).
// Probes (--probes, any of):
//   reset    a device of its own, never read back before its Reset (dxwrapper's refusal needs a system-memory read-back,
//            gpuprobe finding 1): six frames (source drawn, the held texture drawn from frame 3 on, a copy and a Present
//            each), both textures alive until the lost-device release, then a same-size Reset: PASS = every copy Ok and
//            the Reset D3D_OK. Then, on the reset device, a copy drawn back 1:1 against its source region (PASS within
//            --tol), and the control: a system-memory read-back (GrabRegion's) then another Reset, reported as it answers
//            (dxwrapper with ReShade + forced AA refuses it: the probe can see the failure it guards against)
//   compare  a device of its own: the held picture from the card (opaque: the tint's alpha) and from GrabRegion's read-back
//            (alpha forced to 255, a MANAGED texture as render::BuildImage makes it) drawn the same ways - 1:1 white, the
//            fold's tint with alpha 0xC0 at 0.75, 1.3 x - each frame against the other (the subtitles' picture with
//            portrait_gpu 1 vs 0; PASS within --tol), and the card's 1:1 against the source region
//   time     (info) the CPU time of one capture each way at 1920x1080, medians of --frames, the other cores' load
// Usage: flbench classic grabgpu --chain <folder>|system [--install <game>] [--out <folder>] [--name <label>]
//        [--probes reset,compare,time] [--tol 1] [--frames 60]
// The probes copy ungated (rendercopy::CopyRegionUngated: the closed renderers measured too); the gate (render_copy.h
// Decide, the game's CopyRegion) is printed and judged: open = every probe PASS and the game's copy made, closed = the game's
// copy refused (the probes then report only).
// Output: <out>\grabgpu_<label>.txt ("verdict ..." lines); exit 0 the gate's verdict PASS, 4 not, 3 no device.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "../../../core/game/render_copy.cpp"

namespace classic
{
namespace grabgpu
{
using gpuchain::Apart;
using gpuchain::Compare;
using gpuchain::Device;
using gpuchain::Report;
enum : int
{
    Dv_Present = 15, Dv_CreateTexture = 20, Dv_CreateImageSurface = 27, Dv_CopyRects = 28, Dv_BeginScene = 34, Dv_EndScene = 35, Dv_Clear = 36, Dv_SetViewport = 40,
    Dv_SetRenderState = 50, Dv_SetTexture = 61, Dv_SetTextureStageState = 63, Dv_DrawPrimitiveUP = 72, Dv_SetVertexShader = 76,
    Dv_SetPixelShader = 88, Tx_LockRect = 16, Tx_UnlockRect = 17, Sf_LockRect = 9, Sf_UnlockRect = 10,
};
struct V // render.cpp's Vertex: XYZRHW | DIFFUSE | TEX1
{
    float x, y, z, rhw;
    u32 c;
    float u, v;
};
constexpr DWORD kFvf = 0x004 | 0x040 | 0x100;

void Rs(void* dev, DWORD s, DWORD v) { V8<HRESULT>(dev, Dv_SetRenderState, s, v); }
void Tss(void* dev, DWORD st, DWORD t, DWORD v) { V8<HRESULT>(dev, Dv_SetTextureStageState, st, t, v); }

// render.cpp End's states (the subtitles' pass), the filter linear as for a Sprite
void States(void* dev, UINT W, UINT H)
{
    struct
    {
        DWORD x, y, w, h;
        float minZ, maxZ;
    } vp = {0, 0, W, H, 0.0f, 1.0f};
    V8<HRESULT>(dev, Dv_SetViewport, static_cast<void*>(&vp));
    Rs(dev, 7, 0), Rs(dev, 14, 0), Rs(dev, 8, 3), Rs(dev, 15, 0), Rs(dev, 27, 1), Rs(dev, 19, 5), Rs(dev, 20, 6), Rs(dev, 171, 1), Rs(dev, 22, 1);
    Rs(dev, 28, 0), Rs(dev, 29, 0), Rs(dev, 52, 0), Rs(dev, 137, 0), Rs(dev, 152, 0), Rs(dev, 168, 0xF);
    V8<HRESULT>(dev, Dv_SetPixelShader, 0ul), V8<HRESULT>(dev, Dv_SetVertexShader, kFvf);
    V8<HRESULT>(dev, Dv_SetTexture, 1ul, static_cast<void*>(nullptr));
    Tss(dev, 0, 1, 4), Tss(dev, 0, 2, 2), Tss(dev, 0, 3, 0), Tss(dev, 0, 4, 4), Tss(dev, 0, 5, 2), Tss(dev, 0, 6, 0), Tss(dev, 0, 11, 0), Tss(dev, 0, 24, 0);
    Tss(dev, 0, 13, 3), Tss(dev, 0, 14, 3), Tss(dev, 0, 16, 2), Tss(dev, 0, 17, 2), Tss(dev, 0, 18, 0), Tss(dev, 1, 1, 1), Tss(dev, 1, 4, 1);
}
// a textured quad as render::Sprite draws it (the -0.5 texel-centre shift; opaque = ALPHAOP SELECTARG2, the batch flag)
void Quad(void* dev, void* tex, float x, float y, float w, float h, u32 tint, bool opaque, bool point = false, float u0 = 0, float v0 = 0, float u1 = 1,
          float v1 = 1)
{
    Tss(dev, 0, 4, opaque ? 3 : 4);
    Tss(dev, 0, 16, point ? 1 : 2), Tss(dev, 0, 17, point ? 1 : 2);
    V8<HRESULT>(dev, Dv_SetTexture, 0ul, tex);
    const float x0 = x - 0.5f, y0 = y - 0.5f, x1 = x + w - 0.5f, y1 = y + h - 0.5f;
    const V q[6] = {{x0, y0, 0, 1, tint, u0, v0}, {x1, y0, 0, 1, tint, u1, v0}, {x1, y1, 0, 1, tint, u1, v1},
                    {x0, y0, 0, 1, tint, u0, v0}, {x1, y1, 0, 1, tint, u1, v1}, {x0, y1, 0, 1, tint, u0, v1}};
    V8<HRESULT>(dev, Dv_DrawPrimitiveUP, 4ul /* TRIANGLELIST */, 2u, static_cast<const void*>(q), static_cast<UINT>(sizeof(V)));
    Tss(dev, 0, 4, 4), Tss(dev, 0, 16, 2), Tss(dev, 0, 17, 2);
}
void* MakeTexture(void* dev, int w, int h, const std::vector<u32>& px)
{
    void* t = nullptr;
    if (FAILED(V8<HRESULT>(dev, Dv_CreateTexture, static_cast<UINT>(w), static_cast<UINT>(h), 1u, 0ul, 21ul /* A8R8G8B8 */, 1ul /* MANAGED */, &t)) || !t)
        return nullptr;
    Locked8 lr = {};
    if (FAILED(V8<HRESULT>(t, Tx_LockRect, 0u, &lr, static_cast<const RECT*>(nullptr), 0ul)))
        return Rel8(t), nullptr;
    for (int y = 0; y < h; ++y)
        memcpy(static_cast<u8*>(lr.bits) + static_cast<size_t>(y) * lr.pitch, &px[static_cast<size_t>(y) * w], static_cast<size_t>(w) * 4);
    V8<HRESULT>(t, Tx_UnlockRect, 0u);
    return t;
}
// the stand-in portrait: every texel its own value (gradients, a ring, seeded noise), opaque; plus a full white texel
// texture for the background's shapes
std::vector<u32> Portrait(int s)
{
    std::vector<u32> px(static_cast<size_t>(s) * s);
    u32 seed = 12345u;
    for (int y = 0; y < s; ++y)
        for (int x = 0; x < s; ++x)
        {
            seed = seed * 1664525u + 1013904223u;
            const float dx = x - s * 0.5f, dy = y - s * 0.45f, r = std::sqrt(dx * dx + dy * dy) / s;
            const int ring = r < 0.32f ? 200 - static_cast<int>(400 * r) : 40;
            const u32 cr = static_cast<u32>((x * 255 / s + (seed >> 29)) & 255), cg = static_cast<u32>((ring + (seed >> 28)) & 255),
                      cb = static_cast<u32>((y * 255 / s) ^ (x & 31));
            px[static_cast<size_t>(y) * s + x] = 0xFF000000u | cr << 16 | cg << 8 | (cb & 255);
        }
    return px;
}

struct Scene
{
    int W = 0, H = 0, S = 0, sx = 0, sy = 0; // the screen, the portrait's size and its slot
    void* src = nullptr;                     // the stand-in portrait (MANAGED)
    void* white = nullptr;
    ~Scene() { Rel8(src), Rel8(white); }
    bool Make(void* dev, int w, int h, int s, int x, int y)
    {
        W = w, H = h, S = s, sx = x, sy = y;
        src = MakeTexture(dev, s, s, Portrait(s));
        white = MakeTexture(dev, 4, 4, std::vector<u32>(16, 0xFFFFFFFFu));
        return src && white;
    }
    // the game's frame as far as the copy sees it: a background, the comm window's picture in its slot
    void Draw(void* dev) const
    {
        V8<HRESULT>(dev, Dv_Clear, 0ul, static_cast<const void*>(nullptr), 3ul /* TARGET | ZBUFFER */, 0xFF203048ul, 1.0f, 0ul);
        States(dev, static_cast<UINT>(W), static_cast<UINT>(H));
        Quad(dev, white, 0, static_cast<float>(H) * 0.6f, static_cast<float>(W), static_cast<float>(H) * 0.4f, 0x80608090u, false);
        Quad(dev, src, static_cast<float>(sx), static_cast<float>(sy), static_cast<float>(S), static_cast<float>(S), 0xFFFFFFFFu, false, true);
    }
};

// GrabRegion's read-back (render.cpp: the full surface here, the region cut out), alpha forced as CapturePortrait does
bool ReadRegion(Device& d, int x, int y, int w, int h, std::vector<u32>& out)
{
    std::vector<u32> all;
    if (!d.Read(all))
        return false;
    out.resize(static_cast<size_t>(w) * h);
    for (int r = 0; r < h; ++r)
        for (int c = 0; c < w; ++c)
            out[static_cast<size_t>(r) * w + c] = all[static_cast<size_t>(y + r) * d.pp.w + x + c] | 0xFF000000u;
    return true;
}
std::vector<u32> Cut(const std::vector<u32>& all, UINT W, int x, int y, int w, int h)
{
    std::vector<u32> out(static_cast<size_t>(w) * h);
    for (int r = 0; r < h; ++r)
        for (int c = 0; c < w; ++c)
            out[static_cast<size_t>(r) * w + c] = all[static_cast<size_t>(y + r) * W + x + c];
    return out;
}
void Present(Device& d) { V8<HRESULT>(d.dev, Dv_Present, static_cast<const RECT*>(nullptr), static_cast<const RECT*>(nullptr), static_cast<HWND>(nullptr), static_cast<const void*>(nullptr)); }

// a failed check's frame for a look (<out>\grabgpu_<label>_<what>.png, opaque)
void Dump(const std::string& outDir, const std::string& label, const char* what, std::vector<u32> px, UINT W, UINT H)
{
    for (u32& p : px)
        p |= 0xFF000000u;
    WriteFrame(outDir + "\\grabgpu_" + label + "_" + what + ".png", px.data(), static_cast<int>(W), static_cast<int>(H));
}

double Median(std::vector<double> x)
{
    if (x.empty())
        return 0;
    std::sort(x.begin(), x.end());
    return x[x.size() / 2];
}

int Run(int argc, char** argv)
{
    const std::string chainArg = Arg(argc, argv, "--chain");
    if (chainArg.empty())
        return fprintf(stderr, "usage: flbench classic grabgpu --chain <folder>|system [--install <game>] [--out <folder>] [--name <label>] "
                               "[--probes reset,compare,time] [--tol 1] [--frames 60]\n"),
               1;
    const std::string install = Arg(argc, argv, "--install"), outDir = Arg(argc, argv, "--out", "."), label = Arg(argc, argv, "--name", "chain"),
                      probes = Arg(argc, argv, "--probes", "reset,compare,time");
    const int tol = atoi(Arg(argc, argv, "--tol", "1").c_str()), frames = (std::max)(5, atoi(Arg(argc, argv, "--frames", "60").c_str()));
    const Chain chain = ChainOf(chainArg, install);
    Report rep;
    CreateDirectoryA(outDir.c_str(), nullptr);
    fopen_s(&rep.f, (outDir + "\\grabgpu_" + label + ".txt").c_str(), "wb");
    rep.Line("grabgpu %s: chain %s (%s), behaviour 0x%lX; probes %s; tol %d", label.c_str(), chain.dir.empty() ? "system" : chain.dir.c_str(), chain.how.c_str(),
             chain.behaviour, probes.c_str(), tol);
    int failed = 0, noDevice = 0;
    bool named = false;
    using rendercopy::Why;
    rendercopy::Gate gate = rendercopy::Gate::Closed;
    Why gated = Why::NoDevice; // the game's (gated) CopyRegion on the first device
    auto has = [&](const char* p) { return probes.find(p) != std::string::npos; };
    auto open = [&](int W, int H, Device& d) {
        if (!gpuchain::Open(chain, static_cast<UINT>(W), static_cast<UINT>(H), d))
            return rep.Line("grabgpu %s: NO DEVICE at %dx%d: %s", label.c_str(), W, H, d.error.c_str()), ++failed, ++noDevice, false;
        if (!named)
        {
            rep.Line("grabgpu %s: device %s; depth %lu", label.c_str(), d.ident.c_str(), d.pp.depthFormat), named = true;
            // the allow-list (render_copy.h Decide) as the game meets it: the gate of this device's code, then the game's copy
            const char* what = "";
            gate = rendercopy::GateOf(d.dev, &what);
            void* t = nullptr;
            gated = rendercopy::CopyRegion(d.dev, 0, 0, 16, 16, t);
            Rel8(t);
            rep.Line("gate %s: the device code %s; the game's copy %s", rendercopy::GateName(gate), what, rendercopy::WhyName(gated));
        }
        return true;
    };

    // ---- reset
    if (has("reset"))
    {
        Device d;
        Scene sc;
        if (open(1024, 768, d) && sc.Make(d.dev, 1024, 768, 256, 96, 64))
        {
            const float hx = 640, hy = 64; // the held picture's place
            void *cap = nullptr, *held = nullptr;
            int copies = 0, refused = 0;
            Why last = Why::Ok;
            for (int f = 0; f < 6; ++f)
            {
                V8<HRESULT>(d.dev, Dv_BeginScene);
                sc.Draw(d.dev);
                if (held)
                    Quad(d.dev, held, hx, hy, static_cast<float>(sc.S), static_cast<float>(sc.S), 0xFFFFFFFFu, true);
                V8<HRESULT>(d.dev, Dv_EndScene);
                const Why w = rendercopy::CopyRegionUngated(d.dev, sc.sx, sc.sy, sc.S, sc.S, cap);
                ++copies, refused += w != Why::Ok, last = w != Why::Ok ? w : last;
                if (f == 2) // the window closes: the capture becomes the held picture, the next copy makes a new texture
                    held = cap, cap = nullptr;
                Present(d);
            }
            const bool bothAlive = cap && held;
            Rel8(cap), Rel8(held); // the lost-device release (display.cpp DropCardPortrait)
            const HRESULT hr = d.Reset();
            const bool pass = refused == 0 && bothAlive && SUCCEEDED(hr);
            failed += !pass;
            rep.Line("verdict reset %s: %d copies, %d refused%s%s; both textures alive until the release: %s; a same-size Reset after it 0x%08lX", pass ? "PASS" : "FAIL",
                     copies, refused, refused ? ", the last: " : "", refused ? rendercopy::WhyName(last) : "", bothAlive ? "yes" : "NO", static_cast<unsigned long>(hr));
            if (SUCCEEDED(hr))
            {
                // the picture after the Reset: a fresh copy drawn 1:1 beside its source (the first read-back of this device)
                V8<HRESULT>(d.dev, Dv_BeginScene), sc.Draw(d.dev), V8<HRESULT>(d.dev, Dv_EndScene);
                const Why w = rendercopy::CopyRegionUngated(d.dev, sc.sx, sc.sy, sc.S, sc.S, cap);
                V8<HRESULT>(d.dev, Dv_BeginScene);
                sc.Draw(d.dev);
                if (cap) // (point-filtered as the source: the copy's texels themselves; a renderer's own filtering left out)
                    Quad(d.dev, cap, hx, hy, static_cast<float>(sc.S), static_cast<float>(sc.S), 0xFFFFFFFFu, true, true);
                V8<HRESULT>(d.dev, Dv_EndScene);
                std::vector<u32> all;
                const bool read = w == Why::Ok && d.Read(all);
                Apart p;
                if (read)
                    p = Compare(Cut(all, d.pp.w, sc.sx, sc.sy, sc.S, sc.S), Cut(all, d.pp.w, static_cast<int>(hx), static_cast<int>(hy), sc.S, sc.S), tol);
                const bool ppass = read && p.overTol == 0;
                failed += !ppass;
                if (read && !ppass)
                {
                    Dump(outDir, label, "after_reset", all, d.pp.w, d.pp.h);
                    // where the copy's texels match best: the source cut shifted by up to 3 px each way (a renderer's offset)
                    int bx = 0, by = 0;
                    size_t best = p.overTol;
                    for (int dy = -3; dy <= 3; ++dy)
                        for (int dx = -3; dx <= 3; ++dx)
                        {
                            const Apart q = Compare(Cut(all, d.pp.w, sc.sx + dx, sc.sy + dy, sc.S, sc.S), Cut(all, d.pp.w, static_cast<int>(hx), static_cast<int>(hy), sc.S, sc.S), tol);
                            if (q.overTol < best)
                                best = q.overTol, bx = dx, by = dy;
                        }
                    rep.Line("picture after the Reset: the best match is the source shifted by (%d, %d): %zu px over %d", bx, by, best, tol);
                    // the diagnosis: the copy's own bytes (its level read back: a copy's offset, or the drawing's)
                    void *lvl = nullptr, *mem = nullptr;
                    Locked8 lr = {};
                    if (cap && SUCCEEDED(V8<HRESULT>(cap, 15 /* GetSurfaceLevel */, 0u, &lvl)) && lvl &&
                        SUCCEEDED(V8<HRESULT>(d.dev, Dv_CreateImageSurface, static_cast<UINT>(sc.S), static_cast<UINT>(sc.S), 22ul, &mem)) && mem &&
                        SUCCEEDED(V8<HRESULT>(d.dev, Dv_CopyRects, lvl, static_cast<const RECT*>(nullptr), 0u, mem, static_cast<const POINT*>(nullptr))) &&
                        SUCCEEDED(V8<HRESULT>(mem, Sf_LockRect, static_cast<void*>(&lr), static_cast<const RECT*>(nullptr), 0x10ul)))
                    {
                        std::vector<u32> bytes(static_cast<size_t>(sc.S) * sc.S);
                        for (int y = 0; y < sc.S; ++y)
                            memcpy(&bytes[static_cast<size_t>(y) * sc.S], static_cast<u8*>(lr.bits) + static_cast<size_t>(y) * lr.pitch, static_cast<size_t>(sc.S) * 4);
                        V8<HRESULT>(mem, Sf_UnlockRect);
                        int cx = 0, cy = 0;
                        size_t cbest = static_cast<size_t>(-1);
                        for (int dy = -3; dy <= 3; ++dy)
                            for (int dx = -3; dx <= 3; ++dx)
                            {
                                const Apart q = Compare(Cut(all, d.pp.w, sc.sx + dx, sc.sy + dy, sc.S, sc.S), bytes, tol);
                                if (q.overTol < cbest)
                                    cbest = q.overTol, cx = dx, cy = dy;
                            }
                        rep.Line("picture after the Reset, diagnosis: the copy's own bytes match the source shifted by (%d, %d): %zu px over %d", cx, cy, cbest, tol);
                    }
                    else
                        rep.Line("picture after the Reset, diagnosis: the copy's bytes not read");
                    Rel8(mem), Rel8(lvl);
                    // the diagnosis: the whole surface copied (no source rectangle) and the region drawn from it by its UVs
                    void* whole = nullptr;
                    V8<HRESULT>(d.dev, Dv_BeginScene), sc.Draw(d.dev), V8<HRESULT>(d.dev, Dv_EndScene);
                    const Why ww = rendercopy::CopyRegionUngated(d.dev, 0, 0, static_cast<int>(d.pp.w), static_cast<int>(d.pp.h), whole);
                    V8<HRESULT>(d.dev, Dv_BeginScene);
                    sc.Draw(d.dev);
                    const float W = static_cast<float>(d.pp.w), H = static_cast<float>(d.pp.h);
                    if (whole)
                        Quad(d.dev, whole, hx, hy, static_cast<float>(sc.S), static_cast<float>(sc.S), 0xFFFFFFFFu, true, true, sc.sx / W, sc.sy / H,
                             (sc.sx + sc.S) / W, (sc.sy + sc.S) / H);
                    V8<HRESULT>(d.dev, Dv_EndScene);
                    std::vector<u32> all2;
                    if (ww == Why::Ok && d.Read(all2))
                    {
                        const Apart q0 = Compare(Cut(all2, d.pp.w, sc.sx, sc.sy, sc.S, sc.S), Cut(all2, d.pp.w, static_cast<int>(hx), static_cast<int>(hy), sc.S, sc.S), tol);
                        int wx = 0, wy = 0;
                        size_t wbest = q0.overTol;
                        for (int dy = -3; dy <= 3; ++dy)
                            for (int dx = -3; dx <= 3; ++dx)
                            {
                                const Apart q = Compare(Cut(all2, d.pp.w, sc.sx + dx, sc.sy + dy, sc.S, sc.S), Cut(all2, d.pp.w, static_cast<int>(hx), static_cast<int>(hy), sc.S, sc.S), tol);
                                if (q.overTol < wbest)
                                    wbest = q.overTol, wx = dx, wy = dy;
                            }
                        rep.Line("picture after the Reset, diagnosis: the whole surface copied, the region drawn by its UVs: max %d (%zu px over %d); best match shifted by (%d, %d): %zu",
                                 q0.max, q0.overTol, tol, wx, wy, wbest);
                    }
                    else
                        rep.Line("picture after the Reset, diagnosis: the whole surface's copy %s", rendercopy::WhyName(ww));
                    Rel8(whole);
                }
                rep.Line("verdict picture after the Reset %s: copy %s; its texels (1:1, point) vs its source max %d (%zu px over 0, %zu over %d)", ppass ? "PASS" : "FAIL",
                         rendercopy::WhyName(w), p.max, p.over0, p.overTol, tol);
                Rel8(cap);
                // the control: GrabRegion's read-back (just done above, d.Read) and another Reset
                const HRESULT hc = d.Reset();
                rep.Line("control: a Reset after a system-memory read-back (GrabRegion's) 0x%08lX %s (report only: the failure portrait_gpu avoids where it is "
                         "REFUSED)",
                         static_cast<unsigned long>(hc), SUCCEEDED(hc) ? "ok" : "REFUSED");
            }
        }
        else if (d.dev)
            rep.Line("reset: NOT RUN (textures refused)"), ++failed;
    }

    // ---- compare
    if (has("compare"))
    {
        Device d;
        Scene sc;
        if (open(1280, 800, d) && sc.Make(d.dev, 1280, 800, 300, 120, 80))
        {
            V8<HRESULT>(d.dev, Dv_BeginScene), sc.Draw(d.dev), V8<HRESULT>(d.dev, Dv_EndScene);
            void* card = nullptr;
            const Why w = rendercopy::CopyRegionUngated(d.dev, sc.sx, sc.sy, sc.S, sc.S, card); // (first: before any read-back of this frame)
            std::vector<u32> px;
            void* cpu = ReadRegion(d, sc.sx, sc.sy, sc.S, sc.S, px) ? MakeTexture(d.dev, sc.S, sc.S, px) : nullptr;
            const float S = static_cast<float>(sc.S), x0 = 520, y0 = 60, xp = 840, yp = 400;
            auto held = [&](void* tex, bool opaque, std::vector<u32>& out) {
                V8<HRESULT>(d.dev, Dv_BeginScene);
                sc.Draw(d.dev);
                Quad(d.dev, tex, x0, y0, S, S, 0xFFFFFFFFu, opaque);
                Quad(d.dev, tex, x0 + S + 20, y0, S * 0.75f, S * 0.75f, 0xC0A0D1FFu, opaque); // the fold's tint, alpha 0xC0
                Quad(d.dev, tex, 120, y0 + S + 20, S * 1.3f, S * 1.3f, 0xFFFFFFFFu, opaque);
                Quad(d.dev, tex, xp, yp, S, S, 0xFFFFFFFFu, opaque, true); // point-filtered 1:1: the texels against the source
                V8<HRESULT>(d.dev, Dv_EndScene);
                return d.Read(out);
            };
            std::vector<u32> g, c;
            const bool drawn = w == Why::Ok && cpu && held(card, true, g) && held(cpu, false, c);
            Apart both, src;
            if (drawn)
                both = Compare(g, c, tol),
                src = Compare(px, Cut(g, d.pp.w, static_cast<int>(xp), static_cast<int>(yp), sc.S, sc.S), tol);
            const bool pass = drawn && both.overTol == 0 && src.overTol == 0;
            failed += !pass;
            if (drawn && !pass)
                Dump(outDir, label, "held_card", g, d.pp.w, d.pp.h), Dump(outDir, label, "held_readback", c, d.pp.w, d.pp.h);
            rep.Line("verdict compare %s: copy %s, read-back %s; the frame with the card's held picture vs the read-back's: max %d (%zu px over 0, %zu over %d); the card's "
                     "texels (1:1, point) vs the source region: max %d (%zu over 0, %zu over %d)",
                     pass ? "PASS" : "FAIL", rendercopy::WhyName(w), cpu ? "ok" : "REFUSED", both.max, both.over0, both.overTol, tol, src.max, src.over0, src.overTol, tol);
            Rel8(card), Rel8(cpu);
        }
        else if (d.dev)
            rep.Line("compare: NOT RUN (textures refused)"), ++failed;
    }

    // ---- time (info)
    if (has("time"))
    {
        Device d;
        Scene sc;
        if (open(1920, 1080, d) && sc.Make(d.dev, 1920, 1080, 400, 160, 120))
        {
            LARGE_INTEGER fq;
            QueryPerformanceFrequency(&fq);
            const gpuchain::Load l0 = gpuchain::Load::Now();
            std::vector<double> tCard, tRead;
            void *card = nullptr, *sys = nullptr; // (sys: GrabRegion's region-sized system-memory surface)
            V8<HRESULT>(d.dev, Dv_CreateImageSurface, static_cast<UINT>(sc.S), static_cast<UINT>(sc.S), 22ul /* X8R8G8B8 */, &sys);
            std::vector<u32> px(static_cast<size_t>(sc.S) * sc.S);
            for (int k = 0; k < 2 * frames && sys; ++k)
            {
                const bool way = (k & 1) != 0; // alternating: the card's copy, GrabRegion's read-back (its calls, render.cpp)
                V8<HRESULT>(d.dev, Dv_BeginScene), sc.Draw(d.dev), V8<HRESULT>(d.dev, Dv_EndScene);
                LARGE_INTEGER a, b;
                QueryPerformanceCounter(&a);
                if (way)
                {
                    const RECT r = {sc.sx, sc.sy, sc.sx + sc.S, sc.sy + sc.S};
                    const POINT at = {0, 0};
                    Locked8 lr = {};
                    if (SUCCEEDED(V8<HRESULT>(d.dev, Dv_CopyRects, d.bb, &r, 1u, sys, &at)) &&
                        SUCCEEDED(V8<HRESULT>(sys, Sf_LockRect, static_cast<void*>(&lr), static_cast<const RECT*>(nullptr), 0x10ul /* READONLY */)))
                    {
                        for (int y = 0; y < sc.S; ++y)
                            memcpy(&px[static_cast<size_t>(y) * sc.S], static_cast<u8*>(lr.bits) + static_cast<size_t>(y) * lr.pitch, static_cast<size_t>(sc.S) * 4);
                        V8<HRESULT>(sys, Sf_UnlockRect);
                    }
                }
                else
                    rendercopy::CopyRegionUngated(d.dev, sc.sx, sc.sy, sc.S, sc.S, card);
                QueryPerformanceCounter(&b);
                (way ? tRead : tCard).push_back(1000.0 * static_cast<double>(b.QuadPart - a.QuadPart) / static_cast<double>(fq.QuadPart));
                Present(d);
            }
            const gpuchain::Load l1 = gpuchain::Load::Now();
            const double mc = Median(tCard), mr = Median(tRead);
            rep.Line("time 1920x1080, a %dx%d capture, medians of %zu / %zu (ms of this thread's wall time): the card's copy %.4f, GrabRegion's read-back %.4f, "
                     "ratio %.3f; other cores' load %.2f (report only: the PC is shared)",
                     sc.S, sc.S, tCard.size(), tRead.size(), mc, mr, mr > 0 ? mc / mr : 0.0, gpuchain::OtherCores(l0, l1));
            Rel8(card), Rel8(sys);
        }
    }
    // the gate judged: open = every probe above PASS (the copy proven here) and the game's copy made; closed = the game's
    // copy refused before any device call, the probes (the ungated copy) report only
    const bool isOpen = gate != rendercopy::Gate::Closed;
    const bool pass = !noDevice && (isOpen ? failed == 0 && gated == Why::Ok : gated == Why::Closed);
    rep.Line("verdict gate %s: %s, the game's copy %s; the ungated probes %s%s", pass ? "PASS" : "FAIL", isOpen ? "open" : "closed", rendercopy::WhyName(gated),
             failed ? "FAIL" : "PASS", isOpen ? "" : " (report only: closed)");
    rep.Line("verdict grabgpu %s", pass ? "PASS" : "FAIL");
    if (rep.f)
        fclose(rep.f);
    return noDevice ? 3 : pass ? 0 : 4;
}
} // namespace grabgpu

int GrabGpuMain(int argc, char** argv) { return grabgpu::Run(argc, argv); }
} // namespace classic
