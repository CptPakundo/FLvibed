// `flbench classic lumgpu`: HUD 2's wash-out passes on a renderer chain's real Direct3D 8 device (gpuchain8.cpp's device:
// windowed, COPY, X8R8G8B8, a hidden window on the private desktop), against the bench's emulation. TEST-ONLY: nothing a
// player runs. The fallback's ceiling (alpha test, colour the navy as the texture factor, BLENDOP MIN), and kWashNavy, the guard
// over a copy of the scene (the back buffer copied into a render-target texture mid-scene, render_copy.h CopyRegion, then eight
// fixed-function stages: h2_wash.h NavyK, emulated by tools\bench\washnavy.h). Probes (--probes, any of):
//   caps   the device's answers: D3DPMISCCAPS_BLENDOP and TSSARGTEMP, the texture ops kWashNavy uses (SELECTARG1, MODULATE,
//          ADD, ADDSMOOTH, DOTPRODUCT3, MULTIPLYADD, LERP), the blend stages and simultaneous textures, the pixel shader version (info)
//   min    a 512 x 512 test picture (hues x levels, greys), the ceiling drawn over it through a mask (alpha 0, 20, 31, 40,
//          255 in 16 px blocks: the alpha test >= 31); read back against min(picture, navy) where the mask passes (PASS
//          within --tol); ValidateDevice's answer for the states
//   navy   the same picture, the copy taken inside the scene (as the overlay pass would: the game's UI drawn, its scene
//          open), the guard drawn from it through the mask; and again with the copy between two scenes. Read back against
//          washnavy.h (PASS within --tol); first, on a device of its own, six such frames then a same-size Reset (the
//          lost-device release of the copy before it): PASS = the Reset D3D_OK (no read-back before it: gpuprobe finding 1);
//          then half the size and back, drawn by the game's back end at each (navy-resize: PASS = drawn, the last as the others)
//   time   (info) at 1920x1080, medians of --frames: a frame of the picture alone, with the copy, with the copy and the
//          cap over the whole screen (an upper bound: HUD 2's list covers about 0.25 screen), each frame finished (Sync)
//   wash   THE GAME'S BACK END: core\game\render_blocks.cpp Draw itself draws the wash-out pass over the picture (the mask
//          as the frame's texture, a full-screen grid of quads as its list, the blends modules\hud\src\h2_blocks.h WashBlends
//          gives for the fallback (kWashCeiling) and for the guard (kWashNavy, h2::Wash's default), the copy taken inside the scene);
//          read back against the bench's arithmetic (flight\raster.cpp Tri: each pass's blend in floats, rounded once) (PASS within --tol); every render state the
//          pass moves read before and after (PASS: equal)
//   washtime (info) the same Draw, the fallback and the guard, at 1920x1080 and 3840x2160, medians of --frames finished frames (wall time: the
//          calls and the card, each frame finished by Sync), the frames with and without the pass interleaved: a list of
//          392 triangles (about HUD 2's fight list: 1,206 vertices, h2_frame_test) on an opaque texture (every pixel passes
//          the alpha test, as a body's do) over 0.25 screen (the fight list's area) and over the whole screen; and a frame
//          against an identical frame (the noise floor)
//   blocks (only when asked, with --blocks <file>[,<file>]) HUD 2's frame from flbench core --blocks-out drawn by the game's
//          back end (PASS: drawn and read); blockstime (info): the frame's and each element's time over the picture alone
//          (BlocksProbe below). With --ground <picture of the frame's size>: that frame over it instead, as the game draws it on
//          this renderer - the guard's copy through the game's own gate, else its fallback - and nothing else measured
//          (verdict ground: drawn and read, and by which; lumgpu_<label>_ground.png)
// Every pass draws with dxwrapper's 'SSAA' off (render state 181, as render_blocks.cpp's pass); ValidateDevice is reported,
// not judged (dxwrapper 1.3.7700.25 answers UNSUPPORTEDTEXTUREFILTER for states it then draws exactly: 4 Dec 2026).
// --judge background: the guard (navy-inside, navy-between, wash-navy) judged as the guard's own gate reads it (render_copy.h
// Use::Scene): against the arithmetic over a copy sampled at most one pixel off (Background: half pixels or 1/64, clamped or cyclic at
// the edges), the place found named; exact (the default): over the copy exact. --size WxH: the screen of the caps, min, navy and
// wash probes (512x512 by default). --navy-upto <n> (diagnosis): the navy probes write the current colour after stage n (0-6),
// the alpha test off, not judged.
// Usage: flbench classic lumgpu --chain <folder>|system [--install <game>] [--out <folder>] [--name <label>]
//        [--probes caps,min,navy,time,wash,washtime[,blocks --blocks <file>[,<file>] [--ground <picture>]]] [--tol 1]
//        [--frames 60] [--judge exact|background] [--size 512x512] [--navy-upto <n>]
// Output: <out>\lumgpu_<label>.txt ("verdict ..." lines), a failed check's frames lumgpu_<label>_<what>[_want].png; exit 0
// every verdict PASS, 4 not, 3 no device.
// (the wash-out guard's headers alone, no header of the renderer's painter or frame: those are HUD 2's reloadable library's,
// tools\bench\core\hot.h - a save of one reloads it, never the whole bench)
#include "../../../modules/hud/src/h2/h2_wash.h"
#include "../../../modules/hud/src/h2_washblocks.h" // (with core\game\render_blocks.h: the game's back end itself, linked into the bench)
#include "../washnavy.h"

namespace classic
{
namespace lumgpu
{
using grabgpu::Present;
using grabgpu::Rs;
using grabgpu::Tss;
using gpuchain::Device;
using gpuchain::Report;
enum : int
{
    Dv_GetDeviceCaps = 7, Dv_BeginScene = 34, Dv_EndScene = 35, Dv_Clear = 36, Dv_GetRenderState = 51, Dv_SetTexture = 61, Dv_GetTextureStageState = 62, Dv_ValidateDevice = 64,
    Dv_DrawPrimitiveUP = 72, Dv_SetVertexShader = 76,
};
constexpr u32 kNavy = h2::Wash().colour;
constexpr DWORD kRef = 31; // the ceiling's alpha test, Look::washRef 0.12 x 255

// the test picture: hues across, levels down (the top half saturated, the next quarter half-saturated), greys and seeded
// noise at the bottom; opaque
u32 Picture(int x, int y, int W, int H)
{
    if (y >= H * 3 / 4)
    {
        if (x < W / 2)
        {
            const u32 g = static_cast<u32>(x * 255 / (W / 2 - 1));
            return 0xFF000000u | g << 16 | g << 8 | g;
        }
        u32 s = static_cast<u32>(x * 7919 + y * 104729) * 2654435761u;
        s ^= s >> 13, s *= 0x5bd1e995u, s ^= s >> 15;
        return 0xFF000000u | (s & 0xFFFFFFu);
    }
    const float h = 6.0f * x / W, band = static_cast<float>(H * 3 / 8);
    const bool half = y >= band;
    const float v = 1.0f - (half ? y - band : static_cast<float>(y)) / band, sat = half ? 0.5f : 1.0f;
    const int i = static_cast<int>(h) % 6;
    const float f = h - static_cast<int>(h);
    const float p = v * (1 - sat), q = v * (1 - sat * f), t = v * (1 - sat * (1 - f));
    float r = v, g = t, b = p;
    if (i == 1)
        r = q, g = v, b = p;
    else if (i == 2)
        r = p, g = v, b = t;
    else if (i == 3)
        r = p, g = q, b = v;
    else if (i == 4)
        r = t, g = p, b = v;
    else if (i == 5)
        r = v, g = p, b = q;
    auto B = [](float c) { return static_cast<u32>(c * 255.0f + 0.5f); };
    return 0xFF000000u | B(r) << 16 | B(g) << 8 | B(b);
}
// the mask's alpha: 16 px blocks cycling 0, 20, 31, 40, 255, 255 (both sides of the alpha test, the threshold itself)
u32 MaskAlpha(int x, int y)
{
    static const u32 a[6] = {0, 20, 31, 40, 255, 255};
    return a[static_cast<unsigned>(x / 16 + 3 * (y / 16)) % 6];
}

struct Scene
{
    int W = 0, H = 0;
    void* pic = nullptr;
    void* mask = nullptr;
    ~Scene() { Rel8(pic), Rel8(mask); }
    bool Make(void* dev, int w, int h, const std::vector<u32>* ground = nullptr) // (`ground`: w x h, in the test picture's place)
    {
        W = w, H = h;
        std::vector<u32> p(static_cast<size_t>(w) * h), m(p.size());
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const size_t i = static_cast<size_t>(y) * w + x;
                p[i] = ground ? (*ground)[i] | 0xFF000000u : Picture(x, y, w, h), m[i] = MaskAlpha(x, y) << 24 | 0xFFFFFFu;
            }
        pic = grabgpu::MakeTexture(dev, w, h, p), mask = grabgpu::MakeTexture(dev, w, h, m);
        return pic && mask;
    }
    void Back(void* dev) const // the scene: the picture 1:1, opaque, LINEAR (texel centres: exact)
    {
        V8<HRESULT>(dev, Dv_Clear, 0ul, static_cast<const void*>(nullptr), 3ul, 0xFF000000ul, 1.0f, 0ul);
        grabgpu::States(dev, static_cast<UINT>(W), static_cast<UINT>(H));
        // dxwrapper's transparency supersampling ('SSAA' in ADAPTIVETESS_Y, set at each BeginScene) off, as HUD 2's pass
        // turns it off (render_blocks.cpp): shaded per sample, a 1:1 picture would be filtered across its pixels
        Rs(dev, 181, 0);
        grabgpu::Quad(dev, pic, 0, 0, static_cast<float>(W), static_cast<float>(H), 0xFFFFFFFFu, true);
    }
    // the whole screen through the mask (and the copy: each pixel's own place, its left, its right), the -0.5 pixel-centre shift
    void Cover(void* dev, u32 col) const
    {
        const float s = washnavy::Side(H) / static_cast<float>(W);
        auto at = [&](float u, float v) { return renderblocks::OverVtx{{u * W - 0.5f, v * H - 0.5f, 0, 1, col, u, v}, {{u, v}, {u - s, v}, {u + s, v}}}; };
        const renderblocks::OverVtx q[6] = {at(0, 0), at(1, 0), at(1, 1), at(0, 0), at(1, 1), at(0, 1)};
        V8<HRESULT>(dev, Dv_SetVertexShader, static_cast<DWORD>(renderblocks::kOverFvf));
        V8<HRESULT>(dev, Dv_DrawPrimitiveUP, 4ul, 2u, static_cast<const void*>(q), static_cast<UINT>(renderblocks::kOverStride));
        V8<HRESULT>(dev, Dv_SetVertexShader, grabgpu::kFvf);
    }
};
void Linear(void* dev, DWORD st, DWORD coords)
{
    Tss(dev, st, 11, coords), Tss(dev, st, 13, 3), Tss(dev, st, 14, 3), Tss(dev, st, 16, 2), Tss(dev, st, 17, 2), Tss(dev, st, 18, 0), Tss(dev, st, 24, 0);
}
// the states after a pass: the scene's own again (grabgpu::States' stages, the alpha test off, BLENDOP add)
void Restore(void* dev, const Scene& sc)
{
    for (DWORD st = 1; st < 8; ++st)
        V8<HRESULT>(dev, Dv_SetTexture, st, static_cast<void*>(nullptr)), Tss(dev, st, 1, 1), Tss(dev, st, 4, 1), Tss(dev, st, 11, st), Tss(dev, st, 28, 1);
    Rs(dev, 15, 0), Rs(dev, 171, 1);
    grabgpu::States(dev, static_cast<UINT>(sc.W), static_cast<UINT>(sc.H));
}
// kPassCeil: alpha test >= kRef on mask x diffuse, colour the texture factor, ONE / ONE with BLENDOP MIN
void MinStates(void* dev, const Scene& sc)
{
    V8<HRESULT>(dev, Dv_SetTexture, 0ul, sc.mask);
    Linear(dev, 0, 0);
    Tss(dev, 0, 1, 2), Tss(dev, 0, 2, 3); // COLOROP selectarg1 tfactor
    Tss(dev, 0, 4, 4), Tss(dev, 0, 5, 2), Tss(dev, 0, 6, 0); // ALPHAOP modulate texture diffuse
    Tss(dev, 1, 1, 1), Tss(dev, 1, 4, 1);
    Rs(dev, 60, kNavy | 0xFF000000u), Rs(dev, 15, 1), Rs(dev, 24, kRef), Rs(dev, 25, 7), Rs(dev, 27, 1), Rs(dev, 19, 2), Rs(dev, 20, 2), Rs(dev, 171, 4);
    Rs(dev, 181, 0); // ('SSAA' off, as HUD 2's pass: render_blocks.cpp)
}
// kWashNavy: h2_wash.h NavyK's eight stages, the copy on stages 0 (left, coordinates 2), 1 (right, 3), 2 and 7 (the pixel, 1),
// the mask on stage 6 (coordinates 0); written opaque where the alpha test passes
void NavyStates(void* dev, const Scene& sc, void* copy, const h2::NavyK& k)
{
    constexpr DWORD kCur = 1, kTex = 2, kTf = 3, kTemp = 5, kAlpha = 0x20;
    // a stage: its texture and the coordinates it reads, its operation on arguments 1 and 2 (and 0), its alpha passed on
    auto stage = [&](DWORD st, void* tex, DWORD coords, DWORD op, DWORD a1, DWORD a2, DWORD a0 = 1) {
        V8<HRESULT>(dev, Dv_SetTexture, st, tex);
        if (tex)
            Linear(dev, st, coords);
        Tss(dev, st, 1, op), Tss(dev, st, 2, a1), Tss(dev, st, 3, a2), Tss(dev, st, 26, a0), Tss(dev, st, 4, 2), Tss(dev, st, 5, st ? kCur : kTex);
    };
    stage(0, copy, 2, 2, kTex, kCur);                 // SELECTARG1(left)
    stage(1, copy, 3, 7, kTex, kCur);                 // ADD(right, current)
    stage(2, copy, 1, 25, kTex, kCur, kTf | kAlpha);  // MULTIPLYADD(A, the pixel, current)
    stage(3, nullptr, 0, 24, kCur, 0);                // DOTPRODUCT3(current, diffuse)
    stage(4, nullptr, 0, 11, kCur, kCur);             // ADDSMOOTH(current, current)
    stage(5, nullptr, 0, 4, kTf, kCur);               // MODULATE(the navy, current) ...
    Tss(dev, 5, 28, kTemp);                           // ... in TEMP
    stage(6, sc.mask, 0, 11, kCur, kCur);             // ADDSMOOTH(current, current)
    Tss(dev, 6, 4, 4), Tss(dev, 6, 5, 2), Tss(dev, 6, 6, 0); // ALPHAOP modulate(mask, diffuse): the alpha test's
    stage(7, copy, 1, 26, kTemp, kTex, kCur);         // LERP(current, temp, the pixel)
    Rs(dev, 60, k.tf), Rs(dev, 15, 1), Rs(dev, 24, kRef), Rs(dev, 25, 7), Rs(dev, 27, 0), Rs(dev, 171, 1);
    Rs(dev, 181, 0); // ('SSAA' off, as HUD 2's pass: render_blocks.cpp; on, the copy is sampled per sample and blurs)
}

// the expected frames (the bench's arithmetic)
std::vector<u32> WantMin(int W, int H)
{
    std::vector<u32> o(static_cast<size_t>(W) * H);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const u32 p = Picture(x, y, W, H);
            u32 r = p;
            if (MaskAlpha(x, y) >= kRef)
            {
                r = 0xFF000000u;
                for (int s = 0; s <= 16; s += 8)
                    r |= std::min((p >> s) & 0xFF, (kNavy >> s) & 0xFF) << s;
            }
            o[static_cast<size_t>(y) * W + x] = r;
        }
    return o;
}
// The copy as the guard samples it at (x, y): the picture `pic` (W x H) sampled hx / 64, hy / 64 pixels off (-64..64: between
// two pixels their weighted mean, as a linear filter there), at the edges clamped or, `cyclic`, from the other side.
// Measured (--judge background): dgVoodoo 2.86.2's copy is the scene one pixel up and left, cyclic (its last row and column the
// first: hx = hy = 64), and with a filter forced in its settings (dgVoodoo.conf [DirectX] Filtering: bilinear, trilinear,
// anisotropic) half a pixel (32), 12 Dec 2026; dgVoodoo 2.54 samples EVERY texture 1/64 of a pixel off, the game's own too
// (kFine), 23 Dec 2026.
constexpr int kHalf = 32, kFine = 1;
void CopyAt(const std::vector<u32>& pic, int x, int y, int W, int H, int hx, int hy, bool cyclic, float out[3])
{
    float sum[3] = {};
    const int x0 = x + (hx >> 6), y0 = y + (hy >> 6), fx = hx & 63, fy = hy & 63; // (an arithmetic shift: the floor)
    for (int j = 0; j < (fy ? 2 : 1); ++j)
        for (int i = 0; i < (fx ? 2 : 1); ++i)
        {
            int sx = x0 + i, sy = y0 + j;
            if (cyclic)
                sx = (sx % W + W) % W, sy = (sy % H + H) % H;
            else
                sx = std::clamp(sx, 0, W - 1), sy = std::clamp(sy, 0, H - 1);
            const u32 p = pic[static_cast<size_t>(sy) * W + sx];
            const float part = static_cast<float>((i ? fx : 64 - fx) * (j ? fy : 64 - fy)) / 4096.0f;
            for (int c = 0; c < 3; ++c)
                sum[c] += part * static_cast<float>((p >> (16 - 8 * c)) & 0xFF);
        }
    for (int c = 0; c < 3; ++c)
        out[c] = sum[c];
}
std::vector<u32> PictureOf(int W, int H)
{
    std::vector<u32> pic(static_cast<size_t>(W) * H);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            pic[static_cast<size_t>(y) * W + x] = Picture(x, y, W, H);
    return pic;
}
// washnavy.h over the picture, the copy sampled (hx, hy) / 64 pixels off (0, 0: the copy exact); the sampler clamps (stages 0, 1:
// the sides)
std::vector<u32> WantNavy(int W, int H, const h2::NavyK& k, const std::vector<u32>& pic, int hx = 0, int hy = 0, bool cyclic = false)
{
    std::vector<u32> o(static_cast<size_t>(W) * H);
    const int side = washnavy::Side(H);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const u32 p = pic[static_cast<size_t>(y) * W + x];
            u32 r = p;
            if (MaskAlpha(x, y) >= kRef)
            {
                float t[3][3];
                CopyAt(pic, x, y, W, H, hx, hy, cyclic, t[0]);
                CopyAt(pic, std::max(0, x - side), y, W, H, hx, hy, cyclic, t[1]);
                CopyAt(pic, std::min(W - 1, x + side), y, W, H, hx, hy, cyclic, t[2]);
                float f[3];
                washnavy::Pixel(t[0], t[1], t[2], k, f);
                r = 0xFF000000u;
                for (int i = 0; i < 3; ++i)
                    r |= static_cast<u32>(f[i] * 255.0f + 0.5f) << (16 - 8 * i);
            }
            o[static_cast<size_t>(y) * W + x] = r;
        }
    return o;
}
// the copy as the back end asks it (render_blocks.h Over::copy), past the allow-list: the probe's chains are any
const char* CopyAny(void* dev, int w, int h, void*& tex)
{
    const rendercopy::Why why = rendercopy::CopyRegionUngated(dev, 0, 0, w, h, tex);
    return why == rendercopy::Why::Ok ? nullptr : rendercopy::WhyName(why);
}
struct Diff
{
    int max = 0;
    size_t over = 0, n = 0;
};
Diff Against(const std::vector<u32>& got, const std::vector<u32>& want, int tol)
{
    Diff d;
    d.n = want.size();
    for (size_t i = 0; i < want.size() && i < got.size(); ++i)
    {
        int m = 0;
        for (int s = 0; s <= 16; s += 8)
            m = std::max(m, std::abs(static_cast<int>((got[i] >> s) & 0xFF) - static_cast<int>((want[i] >> s) & 0xFF)));
        d.max = std::max(d.max, m), d.over += m > tol;
    }
    return d;
}
// The guard judged as a background (--judge background; the guard's own gate, render_copy.h Use::Scene): the picture drawn
// is washnavy.h's over a copy sampled at most one pixel off, in half pixels (either edge model) or kFine, within tol. The best
// of these copies (the exact one first: it wins a tie). `pic`: the scene as this device draws it without the pass, read back
// (SceneAlone): what the device does to a texture of the scene's own is no fault of the guard's.
struct Bg
{
    Diff d;
    int hx = 0, hy = 0;
    bool cyclic = false;
    std::vector<u32> want;
    // "(1, 0.5) cyclic"
    std::string Where() const
    {
        char s[64];
        sprintf_s(s, "(%g, %g)%s", hx / 64.0, hy / 64.0, hx || hy ? cyclic ? " cyclic" : " clamped" : "");
        return s;
    }
};
Bg Background(const std::vector<u32>& got, const std::vector<u32>& pic, int W, int H, const h2::NavyK& k, int tol)
{
    Bg best;
    best.want = WantNavy(W, H, k, pic), best.d = Against(got, best.want, tol);
    for (int cyclic = 0; cyclic < 2; ++cyclic)
        for (int hy : {-2 * kHalf, -kHalf, -kFine, 0, kFine, kHalf, 2 * kHalf})
            for (int hx : {-2 * kHalf, -kHalf, -kFine, 0, kFine, kHalf, 2 * kHalf})
            {
                if (!hx && !hy)
                    continue;
                std::vector<u32> want = WantNavy(W, H, k, pic, hx, hy, cyclic != 0);
                const Diff d = Against(got, want, tol);
                if (d.over < best.d.over || (d.over == best.d.over && d.max < best.d.max))
                    best.d = d, best.hx = hx, best.hy = hy, best.cyclic = cyclic != 0, best.want = std::move(want);
            }
    return best;
}

// the scene alone, drawn and read back (false: not read)
bool SceneAlone(Device& d, const Scene& sc, std::vector<u32>& out)
{
    V8<HRESULT>(d.dev, Dv_BeginScene);
    sc.Back(d.dev);
    V8<HRESULT>(d.dev, Dv_EndScene);
    return d.Read(out);
}

// The wash probes' frame for the game's back end (render_blocks.h Frame): the mask (alpha MaskAlpha, white) as its texture,
// no layer, the wash-out pass's list a grid of nx x ny quads over the box x0,y0-x1,y1 (pixel corners; the texture spread over
// the screen, a texel a pixel), its blends from h2_blocks.h WashBlends; `opaque`: the texture's alpha 255 throughout. Points
// into itself: never copied.
struct WashFrame
{
    std::vector<u32> tex;
    std::vector<renderblocks::Vtx> v;
    renderblocks::Block block;
    renderblocks::Run run;
    renderblocks::Frame f;
    WashFrame(const WashFrame&) = delete;
    WashFrame& operator=(const WashFrame&) = delete;
    WashFrame(int W, int H, const h2::Wash& w, float x0, float y0, float x1, float y1, int nx, int ny, bool opaque = false)
    {
        tex.resize(static_cast<size_t>(W) * H);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
                tex[static_cast<size_t>(y) * W + x] = (opaque ? 255u : MaskAlpha(x, y)) << 24 | 0xFFFFFFu;
        auto P = [&](float x, float y) { return renderblocks::Vtx{x, y, 0, 1, 0xFFFFFFFFu, x / W, y / H}; };
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i)
            {
                const float a = x0 + (x1 - x0) * i / nx, b = x0 + (x1 - x0) * (i + 1) / nx, c = y0 + (y1 - y0) * j / ny, e = y0 + (y1 - y0) * (j + 1) / ny;
                const renderblocks::Vtx q[6] = {P(a, c), P(b, c), P(b, e), P(a, c), P(b, e), P(a, e)};
                v.insert(v.end(), q, q + 6);
            }
        block = {0, 1, v.data(), static_cast<uint32_t>(v.size())};
        run = {false, 0, static_cast<uint32_t>(v.size())};
        f.count = 0, f.texels = tex.data(), f.texW = W, f.texH = H, f.texVersion = 1, f.W = W, f.H = H;
        f.wash.list.blocks = &block, f.wash.list.nBlocks = 1, f.wash.list.runs = &run, f.wash.list.nRuns = 1;
        h2blocks::WashBlends(w, f.wash);
    }
};
// The bench's arithmetic for the fallback (flight\raster.cpp Tri: the alpha test on the 8-bit alpha, then MIN per channel)
std::vector<u32> WantWash(int W, int H, const renderblocks::Wash& w)
{
    std::vector<u32> o(static_cast<size_t>(W) * H);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const u32 p = Picture(x, y, W, H);
            u32 r = p;
            if (MaskAlpha(x, y) >= w.ref)
            {
                r = 0xFF000000u;
                for (int s = 0; s <= 16; s += 8)
                    r |= std::min((p >> s) & 0xFF, (w.ceiling >> s) & 0xFF) << s;
            }
            o[static_cast<size_t>(y) * W + x] = r;
        }
    return o;
}

// ---- --probes blocks --blocks <file>[,<file>]: HUD 2's frame as the device back end takes it (flbench core --blocks-out,
// tools\bench\h2time.h WriteBlocks) drawn by renderblocks::Draw on this chain's device at the file's size, over the test
// picture. verdict blocks-drawn: the frame, a second one from its kept buffers, drawn and read back, and not equal to the
// picture alone; beside it the same again from buffers of its own: the chain's own repeatability, said.
// blockslight (info): the light map (h2_light.h) by the device's two textures against the same light in the vertices.
// verdict blocks-sheet: a layer of a texture of its own between two lit ones moves nothing beside it (SheetProbe; _sheet.png).
// verdict blocks-atop: a panel over another panel stands on the scene, not doubled (AtopProbe; _atop1..3.png).
// blockstime (info): medians of --frames finished frames, interleaved (as washtime): the picture alone twice (the noise
// floor), the whole frame, and each element's kept runs alone (no wash-out pass, no live slots).
struct BlockFrame
{
    int W = 0, H = 0;
    std::vector<std::string> names;
    std::vector<u32> tex, light[renderblocks::kCoats];
    int texW = 0, texH = 0, lightW = 0, lightH = 0;
    struct L
    {
        bool add = false, lit = false;
        std::vector<std::vector<float>> uv, liveUv; // (lit) each block's, each live list's light coordinates
        std::vector<const void*> liveOf;
        std::vector<renderblocks::Block> blocks;
        std::vector<std::vector<renderblocks::Vtx>> verts, live;
        std::vector<const renderblocks::Vtx*> livePtr;
        std::vector<uint32_t> liveN;
        std::vector<renderblocks::Run> runs;
    };
    L wash;
    std::vector<L> layers;
    renderblocks::Wash washOut;
    bool Read(const std::string& path, std::string& why)
    {
        std::vector<char> b;
        FILE* f = nullptr;
        if (fopen_s(&f, path.c_str(), "rb") || !f)
            return why = "cannot open", false;
        char buf[65536];
        for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
            b.insert(b.end(), buf, buf + n);
        fclose(f);
        size_t at = 0;
        bool ok = b.size() >= 4 && !memcmp(b.data(), "FLB5", 4);
        at = 4;
        auto take = [&](void* out, size_t n) {
            if (!ok || at + n > b.size())
                return ok = false, void();
            memcpy(out, b.data() + at, n), at += n;
        };
        auto u = [&]() {
            u32 x = 0;
            take(&x, 4);
            return x;
        };
        auto light2 = [&](const L& l, std::vector<std::vector<float>>& to, u32 n) {
            to.emplace_back(l.lit ? 2 * static_cast<size_t>(n) : 0);
            if (l.lit)
                take(to.back().data(), to.back().size() * sizeof(float));
        };
        auto layer = [&](L& l) {
            l.add = u() != 0, l.lit = u() != 0;
            const u32 nb = u();
            for (u32 i = 0; ok && i < nb && i < 4096; ++i)
            {
                renderblocks::Block k;
                k.id = u(), k.n = u();
                if (k.n > (1u << 20))
                    return ok = false, void();
                l.verts.emplace_back(k.n);
                take(l.verts.back().data(), static_cast<size_t>(k.n) * renderblocks::kStride);
                light2(l, l.uv, k.n);
                l.blocks.push_back(k);
            }
            const u32 nl = u();
            for (u32 i = 0; ok && i < nl && i < 4096; ++i)
            {
                const u32 n = u();
                if (n > (1u << 20))
                    return ok = false, void();
                l.live.emplace_back(n), l.liveN.push_back(n);
                take(l.live.back().data(), static_cast<size_t>(n) * renderblocks::kStride);
                light2(l, l.liveUv, n);
            }
            const u32 nr = u();
            for (u32 i = 0; ok && i < nr && i < 4096; ++i)
            {
                renderblocks::Run r;
                r.live = u() != 0, r.first = u(), r.count = u(), r.alpha = static_cast<uint8_t>(u()), r.coat = static_cast<uint8_t>(u()), r.pass = static_cast<uint8_t>(u());
                l.runs.push_back(r);
            }
        };
        W = static_cast<int>(u()), H = static_cast<int>(u());
        const u32 ne = u();
        for (u32 i = 0; ok && i < ne && i < 256; ++i)
        {
            std::string s(u(), '\0');
            if (s.size() > 256)
                return why = "a name too long", false;
            take(s.data(), s.size()), names.push_back(s);
        }
        texW = static_cast<int>(u()), texH = static_cast<int>(u());
        if (!ok || texW <= 0 || texH <= 0 || texW > 8192 || texH > 8192)
            return why = "no atlas", false;
        tex.resize(static_cast<size_t>(texW) * texH);
        take(tex.data(), tex.size() * 4);
        lightW = static_cast<int>(u()), lightH = static_cast<int>(u());
        if (!ok || lightW <= 0 || lightH <= 0 || lightW > 2048 || lightH > 2048)
            return why = "no light map", false;
        for (std::vector<u32>& t : light)
            t.resize(static_cast<size_t>(lightW) * lightH), take(t.data(), t.size() * 4);
        washOut.ref = u(), washOut.fallback = u() != 0, washOut.ceiling = u();
        layer(wash);
        const u32 nL = u();
        for (u32 i = 0; ok && i < nL && i < static_cast<u32>(renderblocks::kLayers); ++i)
            layers.emplace_back(), layer(layers.back());
        if (!ok || W <= 0 || H <= 0 || names.empty())
            return why = "short or malformed", false;
        Point(wash);
        for (L& l : layers)
            Point(l);
        return true;
    }
    static void Point(L& l)
    {
        for (size_t i = 0; i < l.blocks.size(); ++i)
            l.blocks[i].v = l.verts[i].data(), l.blocks[i].of = l.uv[i].data(); // (Light::uv's question here: the file's own coordinates)
        l.livePtr.clear(), l.liveOf.clear();
        for (const auto& v : l.live)
            l.livePtr.push_back(v.data());
        for (const auto& v : l.liveUv)
            l.liveOf.push_back(v.data());
    }
    // the frame: all of it (element < 0), or element e's kept runs alone (each run cut to that element's blocks; no live
    // run, no wash-out pass); `cut` holds the cut runs
    renderblocks::Frame Make(int e, std::vector<std::vector<renderblocks::Run>>& cut) const
    {
        renderblocks::Frame f;
        cut.assign(layers.size(), {});
        auto put = [&](renderblocks::Layer& o, const L& l, const std::vector<renderblocks::Run>& runs) {
            o.blocks = l.blocks.data(), o.nBlocks = static_cast<int>(l.blocks.size());
            o.live = l.livePtr.data(), o.liveN = l.liveN.data(), o.nLive = static_cast<int>(l.live.size());
            o.runs = runs.data(), o.nRuns = static_cast<int>(runs.size()), o.add = l.add, o.lit = l.lit, o.liveOf = l.liveOf.data();
        };
        for (size_t L0 = 0; L0 < layers.size(); ++L0)
        {
            const L& l = layers[L0];
            if (e < 0)
            {
                put(f.layers[L0], l, l.runs);
                continue;
            }
            uint32_t pos = 0;
            for (const renderblocks::Block& k : l.blocks)
            {
                if (static_cast<int>(k.id % names.size()) == e)
                    for (const renderblocks::Run& r : l.runs)
                    {
                        const uint32_t a = std::max(r.first, pos), z = std::min(r.first + r.count, pos + k.n);
                        if (!r.live && a < z)
                            cut[L0].push_back({false, a, z - a, r.alpha, r.tex, r.coat, r.pass});
                    }
                pos += k.n;
            }
            put(f.layers[L0], l, cut[L0]);
        }
        f.count = static_cast<int>(layers.size());
        if (e < 0)
            f.wash = washOut, put(f.wash.list, wash, wash.runs);
        f.texels = tex.data(), f.texW = texW, f.texH = texH, f.texVersion = 1, f.W = W, f.H = H;
        for (int c = 0; c < renderblocks::kCoats; ++c)
            f.light.texels[c] = light[c].data(), f.light.version[c] = 1;
        f.light.w = lightW, f.light.h = lightH, f.light.ctx = this;
        f.light.uv = [](const void*, const void* of, int, uint32_t from, uint32_t n, float* out) {
            memcpy(out, static_cast<const float*>(of) + 2 * static_cast<size_t>(from), 2 * sizeof(float) * n);
        };
        return f;
    }
};
// blocks-sheet: a layer of a texture of its own (renderblocks::Sheet) put between two layers the light map lights, one run of it
// in a light (Run::alpha). The frame with it, without it, and it alone: past its quads no pixel moved (the lit layer after it
// reads the atlas and its light as before), in them where the HUD draws nothing it is as it is alone (the light map's stage off),
// and the stages' states are the caller's again after each
bool SheetProbe(Report& rep, Device& d, Scene& sc, const BlockFrame& bfr, const std::string& dumpBase)
{
    std::vector<std::vector<renderblocks::Run>> cut;
    const renderblocks::Frame all = bfr.Make(-1, cut);
    int first = -1, last = -1, spare = -1; // (the first and last lit layers drawn; one drawn nowhere, whose place the sheet's takes)
    for (int i = 0; i < all.count; ++i)
    {
        const renderblocks::Layer& l = all.layers[i];
        if (l.lit && l.nRuns)
            first = first < 0 ? i : first, last = i;
        if (!l.nRuns)
            spare = i;
    }
    if (first == last || (all.count == renderblocks::kLayers && spare < 0))
        return rep.Line("verdict blocks-sheet FAIL: not done: the frame has no two lit layers, or no layer to spare"), false;
    constexpr int kSide = 32;
    std::vector<uint16_t> texels(static_cast<size_t>(kSide) * kSide);
    for (int i = 0; i < kSide * kSide; ++i) // (squares of 4, light and half light, over an alpha that falls across them)
        texels[i] = static_cast<uint16_t>((255 - i % kSide * 4) << 8 | ((i % kSide / 4 + i / kSide / 4) & 1 ? 255 : 128));
    std::vector<renderblocks::Vtx> v;
    const float side = static_cast<float>(bfr.H) / 12;
    for (int q = 0; q < 24; ++q) // (two rows of twelve: the second the run in a light)
    {
        const float x = (q % 12 + 0.5f) * static_cast<float>(bfr.W) / 12 - side / 2, y = static_cast<float>(bfr.H) * (q < 12 ? 0.3f : 0.8f);
        const renderblocks::Vtx c[4] = {{x, y, 0, 1, 0xFFE87722u, 0, 0}, {x + side, y, 0, 1, 0xFFE87722u, 1, 0}, {x, y + side, 0, 1, 0xFFE87722u, 0, 1}, {x + side, y + side, 0, 1, 0xFFE87722u, 1, 1}};
        for (int k : {0, 1, 2, 2, 1, 3})
            v.push_back(c[k]);
    }
    const uint32_t half = static_cast<uint32_t>(v.size() / 2);
    const renderblocks::Block block = {0, 1, v.data(), static_cast<uint32_t>(v.size())};
    constexpr uint8_t kHud = 1; // (h2_frame.h kPassHud, the panels' pass: in Run's own 0 every panel would be drawn over it)
    const renderblocks::Run runs[2] = {{false, 0, half, 255, nullptr, 0, kHud}, {false, half, half, 128, nullptr, 0, kHud}};
    constexpr int kPics = 5;
    std::vector<u32> pic[kPics]; // the picture alone, the frame without, with, the sheet's layer alone, the frame without again
    bool did = true, kept = true;
    const DWORD types[] = {1, 2, 3, 4, 5, 6, 11, 13, 14, 16, 17, 18, 24};
    auto states = [&]() {
        std::vector<DWORD> s;
        for (DWORD stage = 0; stage < 4; ++stage)
            for (DWORD t : types)
                s.push_back(0), V8<HRESULT>(d.dev, Dv_GetTextureStageState, stage, t, &s.back());
        return s;
    };
    for (int k = 0; k < kPics; ++k)
    {
        renderblocks::Frame f = all;
        f.wash = renderblocks::Wash(), f.count = 0;
        f.sheet.w = f.sheet.h = kSide, f.sheet.bands[0] = {0, kSide, texels.data(), kSide, kSide, 1};
        auto put = [&](const renderblocks::Layer& l, bool runsToo) { f.layers[f.count] = l, f.layers[f.count++].nRuns = runsToo ? l.nRuns : 0; };
        for (int i = 0; i < all.count; ++i) // (a lit layer on either side of it: the last one drawn early, in every picture)
        {
            if (i != spare && i != last)
                put(all.layers[i], k != 3);
            if (i == first)
            {
                renderblocks::Layer own;
                own.blocks = &block, own.nBlocks = 1, own.runs = runs, own.nRuns = 2, own.sheet = true;
                put(own, k == 2 || k == 3), put(all.layers[last], k != 3);
            }
        }
        renderblocks::Gpu g;
        for (int twice = 0; twice < 2; ++twice) // (the second from its kept buffers, after a frame that had the sheet)
        {
            V8<HRESULT>(d.dev, Dv_BeginScene);
            sc.Back(d.dev);
            const std::vector<DWORD> was = states();
            did = (!k || renderblocks::Draw(g, d.dev, f)) && did;
            kept = kept && states() == was;
            V8<HRESULT>(d.dev, Dv_EndScene);
            did = (!twice || d.Read(pic[k])) && did;
            Present(d);
        }
        did = did && !*g.sheetWhy && (!k || k == 3 || g.last.lightHow == 1);
        renderblocks::Release(g);
    }
    for (int k = 1; k < kPics; ++k)
        did = did && pic[k].size() == pic[0].size();
    size_t moved = 0, noise = 0, own = 0, other = 0;
    for (size_t i = 0; did && i < pic[0].size(); ++i)
    {
        const bool in = pic[3][i] != pic[0][i];
        moved += !in && pic[1][i] != pic[2][i], noise += !in && pic[1][i] != pic[4][i];
        if (in && pic[1][i] == pic[0][i])
            ++own, other += pic[2][i] != pic[3][i];
    }
    const bool pass = did && kept && own && !moved && !other;
    rep.Line("verdict blocks-sheet %s: %dx%d: a texture of its own between layers %d and %d: %s; past it %zu px moved (without it, drawn again: %zu, the chain's own repeatability); where it stands alone %zu px, %zu "
             "not as without the HUD; the stages' states %s",
             pass ? "PASS" : "FAIL", bfr.W, bfr.H, first, last, did ? "drawn by both textures and read" : "NOT drawn or read", moved, noise, own, other, kept ? "put back" : "NOT put back");
    if (did)
        WriteFrame(dumpBase + "_sheet.png", pic[2].data(), bfr.W, bfr.H);
    return pass;
}
// blocks-atop: a panel drawn over another of the HUD's (h2_frame.h kPassAtop), the wash-out pass over a copy of the scene: 1 the
// frame, 2 the frame without that part of the wash-out pass drawn again (the two panels doubled), 3 the frame with nothing under
// it but the scene and its wash. Where 1 and 2 part it is as 3: one panel on the scene; and every state is the caller's again
bool AtopProbe(Report& rep, Device& d, Scene& sc, const BlockFrame& bfr, const std::string& dumpBase)
{
    std::vector<std::vector<renderblocks::Run>> cut;
    const renderblocks::Frame all = bfr.Make(-1, cut);
    int kAtop = 0; // (the one pass past the first that has a part of the wash-out list)
    for (int i = 0; i < all.wash.list.nRuns; ++i)
        kAtop = (std::max)(kAtop, static_cast<int>(all.wash.list.runs[i].pass));
    if (!kAtop)
        return rep.Line("blocks-atop (info): no panel drawn over another in this frame"), true;
    std::vector<u32> pic[4];
    bool did = true;
    for (int k = 1; k < 4; ++k)
    {
        renderblocks::Frame f = all;
        h2blocks::WashBlends(h2::Wash(), f.wash), f.wash.over.copy = CopyAny;
        std::vector<std::vector<renderblocks::Run>> runs(static_cast<size_t>(f.count) + 1);
        auto keep = [&](renderblocks::Layer& l, std::vector<renderblocks::Run>& to, auto want) {
            for (int i = 0; i < l.nRuns; ++i)
                if (want(l.runs[i]))
                    to.push_back(l.runs[i]);
            l.runs = to.data(), l.nRuns = static_cast<int>(to.size());
        };
        if (k == 2)
            keep(f.wash.list, runs.back(), [&](const renderblocks::Run& r) { return r.pass != kAtop; });
        for (int L = 0; k == 3 && L < f.count; ++L)
            keep(f.layers[L], runs[static_cast<size_t>(L)], [&](const renderblocks::Run& r) { return r.pass == kAtop; });
        renderblocks::Gpu g;
        V8<HRESULT>(d.dev, Dv_BeginScene);
        sc.Back(d.dev);
        did = renderblocks::Draw(g, d.dev, f) && g.last.washCopy && did;
        V8<HRESULT>(d.dev, Dv_EndScene);
        did = d.Read(pic[k]) && did;
        Present(d);
        if (*g.copyWhy)
            rep.Line("blocks-atop: no copy of the scene: %s", g.copyWhy);
        renderblocks::Release(g);
    }
    size_t part = 0, wrong = 0;
    int most = 0;
    for (size_t i = 0; did && i < pic[1].size() && pic[2].size() == pic[1].size() && pic[3].size() == pic[1].size(); ++i)
        if (pic[1][i] != pic[2][i])
        {
            int m = 0;
            for (int s = 0; s < 24; s += 8)
                m = (std::max)(m, std::abs(static_cast<int>(pic[1][i] >> s & 0xFF) - static_cast<int>(pic[3][i] >> s & 0xFF)));
            ++part, wrong += m > 1, most = (std::max)(most, m);
        }
    const bool pass = did && part && !wrong;
    rep.Line("verdict blocks-atop %s: %dx%d: %s; %zu px where the panel stands on the scene in place of the panels under it, %zu of them not as with nothing under it (most %d a channel)",
             pass ? "PASS" : "FAIL", bfr.W, bfr.H, did ? "drawn over the copy and read" : "NOT drawn or read", part, wrong, most);
    for (int k = 1; did && k < 4; ++k)
        WriteFrame(dumpBase + "_atop" + std::to_string(k) + ".png", pic[k].data(), bfr.W, bfr.H);
    return pass;
}
int BlocksProbe(Report& rep, Device& d, Scene& sc, const BlockFrame& bfr, const std::string& file, int frames, const std::string& dumpBase)
{
    std::vector<std::vector<renderblocks::Run>> cutAll;
    const renderblocks::Frame all = bfr.Make(-1, cutAll);
    // ---- drawn: each twice (the second from its kept buffers), read back: 0 the picture alone, 1 the frame, 2 the frame
    // again from buffers of its own (the chain's own repeatability)
    std::vector<u32> got[3];
    renderblocks::Gpu own[3];
    bool drawn[3] = {true, true, true}, read[3] = {};
    for (int k = 0; k < 3; ++k)
        for (int rep2 = 0; rep2 < 2; ++rep2)
        {
            V8<HRESULT>(d.dev, Dv_BeginScene);
            sc.Back(d.dev);
            if (k)
                drawn[k] = renderblocks::Draw(own[k], d.dev, all) && drawn[k];
            V8<HRESULT>(d.dev, Dv_EndScene);
            if (rep2 == 1)
                read[k] = d.Read(got[k]);
            Present(d);
        }
    bool sameSize = true;
    for (int k = 0; k < 3; ++k)
        sameSize = sameSize && read[k] && got[k].size() == got[0].size();
    size_t drew = 0, noise = 0;
    int mostNoise = 0; // (the largest channel difference)
    auto chan = [](u32 a, u32 b) {
        int m = 0;
        for (int s = 0; s < 24; s += 8)
            m = (std::max)(m, std::abs(static_cast<int>(a >> s & 0xFF) - static_cast<int>(b >> s & 0xFF)));
        return m;
    };
    for (size_t i = 0; sameSize && i < got[1].size(); ++i)
    {
        drew += got[0][i] != got[1][i];
        if (got[1][i] != got[2][i])
            ++noise, mostNoise = (std::max)(mostNoise, chan(got[1][i], got[2][i]));
    }
    const bool pass = drawn[1] && drawn[2] && sameSize && drew > 0;
    rep.Line("verdict blocks-drawn %s: %s %dx%d: %s (%llu vertices held); read-backs %s: %zu px drawn over the picture; the frame again %zu px of %zu "
             "(most %d: the chain's own repeatability)",
             pass ? "PASS" : "FAIL", file.c_str(), bfr.W, bfr.H, drawn[1] ? "drawn" : own[1].why, static_cast<unsigned long long>(own[1].last.laidVerts),
             sameSize ? "read" : "NOT read", drew, noise, sameSize ? got[1].size() : 0, mostNoise);
    // the light map by this device's two textures against its light worked out here into the vertices (renderblocks' way on a
    // device without the caps: its own withheld), no wash-out pass in either: what stage 1 makes of it, to a level or two
    // where the light moves slowly across a panel (a sharp front is the map's alone: between two vertices the other is flat)
    {
        std::vector<std::vector<renderblocks::Run>> c;
        renderblocks::Frame bare = bfr.Make(-1, c);
        bare.wash = renderblocks::Wash();
        renderblocks::Gpu gl[2];
        std::vector<u32> pic[2];
        bool did = true;
        for (int k = 0; k < 2; ++k)
        {
            if (k)
                gl[k].dev = d.dev, gl[k].caps.read = true, gl[k].caps.ok = false;
            V8<HRESULT>(d.dev, Dv_BeginScene);
            sc.Back(d.dev);
            did = renderblocks::Draw(gl[k], d.dev, bare) && did;
            V8<HRESULT>(d.dev, Dv_EndScene);
            did = d.Read(pic[k]) && did;
            Present(d);
        }
        size_t px = 0, far = 0;
        int top = 0;
        for (size_t i = 0; did && i < pic[0].size() && pic[1].size() == pic[0].size(); ++i)
            if (const int m = chan(pic[0][i], pic[1][i]))
                ++px, far += m > 2, top = (std::max)(top, m);
        rep.Line("blockslight (info) %dx%d: %s; the light map by %s against %s: %zu px differ, %zu by over 2, most %d a channel", bfr.W, bfr.H, did ? "drawn and read" : "NOT drawn or read",
                 gl[0].last.lightHow == 1 ? "the device's textures" : "NOT its textures", gl[1].last.lightHow == 2 ? "the vertices" : "NOT the vertices", px, far, top);
        if (did && far)
        {
            WriteFrame(dumpBase + "_light_map.png", pic[0].data(), bfr.W, bfr.H);
            WriteFrame(dumpBase + "_light_baked.png", pic[1].data(), bfr.W, bfr.H);
        }
        renderblocks::Release(gl[0]), renderblocks::Release(gl[1]);
    }
    const bool sheetOk = SheetProbe(rep, d, sc, bfr, dumpBase), atopOk = AtopProbe(rep, d, sc, bfr, dumpBase);
    for (renderblocks::Gpu& g : own)
        renderblocks::Release(g);
    // ---- time: interleaved modes, each its own kept buffers (as the game holds them)
    struct Mode
    {
        std::string name;
        int e;
    };
    std::vector<Mode> modes = {{"picture", -2}, {"picture again", -2}, {"frame", -1}};
    for (size_t e = 0; e < bfr.names.size(); ++e)
    {
        std::vector<std::vector<renderblocks::Run>> c;
        const renderblocks::Frame f = bfr.Make(static_cast<int>(e), c);
        bool any = false;
        for (int L0 = 0; L0 < f.count; ++L0)
            any = any || f.layers[L0].nRuns > 0;
        if (any)
            modes.push_back({bfr.names[e].empty() ? "element " + std::to_string(e) : bfr.names[e], static_cast<int>(e)});
    }
    const size_t nm = modes.size();
    std::vector<renderblocks::Gpu> gs(nm);
    std::vector<std::vector<std::vector<renderblocks::Run>>> cuts(nm);
    std::vector<renderblocks::Frame> fs(nm);
    for (size_t m = 0; m < nm; ++m)
        if (modes[m].e > -2)
            fs[m] = bfr.Make(modes[m].e, cuts[m]);
    std::vector<std::vector<double>> ms(nm);
    LARGE_INTEGER fq;
    QueryPerformanceFrequency(&fq);
    for (int f = 0; f < frames + 5; ++f)
        for (size_t m = 0; m < nm; ++m)
        {
            LARGE_INTEGER a, b;
            QueryPerformanceCounter(&a);
            V8<HRESULT>(d.dev, Dv_BeginScene);
            sc.Back(d.dev);
            if (modes[m].e > -2)
                renderblocks::Draw(gs[m], d.dev, fs[m]);
            V8<HRESULT>(d.dev, Dv_EndScene);
            d.Sync();
            QueryPerformanceCounter(&b);
            if (f >= 5)
                ms[m].push_back(1000.0 * static_cast<double>(b.QuadPart - a.QuadPart) / static_cast<double>(fq.QuadPart));
            Present(d);
        }
    std::vector<double> med(nm);
    for (size_t m = 0; m < nm; ++m)
        med[m] = grabgpu::Median(ms[m]);
    std::string line;
    char b[160];
    for (size_t m = 2; m < nm; ++m)
        snprintf(b, sizeof b, "; %s %+.3f", modes[m].name.c_str(), med[m] - med[0]), line += b;
    rep.Line("blockstime (info) %dx%d, medians of %d finished frames, interleaved, ms over the picture alone (%.3f ms; again %+.3f, the noise floor)%s",
             bfr.W, bfr.H, frames, med[0], med[1] - med[0], line.c_str());
    for (renderblocks::Gpu& g : gs)
        renderblocks::Release(g);
    return pass && sheetOk && atopOk ? 0 : 1;
}

// --ground: the frame over a picture as the game draws it on this device (h2_game.cpp CopyScene's gate)
const char* CopyGated(void* dev, int w, int h, void*& tex)
{
    const rendercopy::Why why = rendercopy::CopyRegion(dev, 0, 0, w, h, tex, rendercopy::Use::Scene);
    return why == rendercopy::Why::Ok ? nullptr : rendercopy::WhyName(why);
}
bool GroundProbe(Report& rep, Device& d, const BlockFrame& bfr, const std::vector<u32>& ground, const std::string& out)
{
    Scene sc;
    std::vector<std::vector<renderblocks::Run>> cut;
    renderblocks::Frame f = bfr.Make(-1, cut);
    h2blocks::WashBlends(h2::Wash(), f.wash), f.wash.over.copy = CopyGated;
    renderblocks::Gpu g;
    std::vector<u32> px;
    V8<HRESULT>(d.dev, Dv_BeginScene);
    const bool made = sc.Make(d.dev, bfr.W, bfr.H, &ground);
    if (made)
        sc.Back(d.dev);
    const bool drawn = made && renderblocks::Draw(g, d.dev, f);
    V8<HRESULT>(d.dev, Dv_EndScene);
    const bool pass = drawn && d.Read(px) && (g.last.washCopy || g.last.washFallback);
    rep.Line("verdict ground %s: %dx%d: %s; behind the panels %s%s%s", pass ? "PASS" : "FAIL", bfr.W, bfr.H, drawn ? "drawn" : g.why,
             g.last.washCopy ? "the guard over the copy" : g.last.washFallback ? "its fallback: " : "nothing: ", g.copyWhy, g.washWhy);
    for (u32& p : px)
        p |= 0xFF000000u;
    if (pass)
        WriteFrame(out, px.data(), bfr.W, bfr.H);
    renderblocks::Release(g);
    return pass;
}

int Run(int argc, char** argv)
{
    const std::string chainArg = Arg(argc, argv, "--chain");
    if (chainArg.empty())
        return fprintf(stderr, "usage: flbench classic lumgpu --chain <folder>|system [--install <game>] [--out <folder>] [--name <label>] "
                               "[--probes caps,min,navy,time,wash,washtime[,blocks --blocks <file>[,<file>] [--ground <picture>]]] [--tol 1] [--frames 60] "
                               "[--judge exact|background] [--size 512x512] [--navy-upto <n>]\n"),
               1;
    const std::string install = Arg(argc, argv, "--install"), outDir = Arg(argc, argv, "--out", "."), label = Arg(argc, argv, "--name", "chain"),
                      probes = Arg(argc, argv, "--probes", "caps,min,navy,time,wash,washtime");
    const int tol = atoi(Arg(argc, argv, "--tol", "1").c_str()), frames = (std::max)(5, atoi(Arg(argc, argv, "--frames", "60").c_str()));
    const bool background = Arg(argc, argv, "--judge", "exact") == "background";
    const int upto = atoi(Arg(argc, argv, "--navy-upto", "7").c_str()); // (diagnosis: the navy probes write stage upto's current; 7 = all)
    const Chain chain = ChainOf(chainArg, install);
    Report rep;
    CreateDirectoryA(outDir.c_str(), nullptr);
    fopen_s(&rep.f, (outDir + "\\lumgpu_" + label + ".txt").c_str(), "wb");
    rep.Line("lumgpu %s: chain %s (%s), behaviour 0x%lX; probes %s; tol %d", label.c_str(), chain.dir.empty() ? "system" : chain.dir.c_str(), chain.how.c_str(),
             chain.behaviour, probes.c_str(), tol);
    const h2::NavyK k = h2::NavyKOf(kNavy);
    rep.Line("the guard over the copy: NavyKOf(0x%06X) TFACTOR 0x%08X, vertex colour 0x%06X", kNavy, k.tf, k.rgb);
    int failed = 0, noDevice = 0;
    bool named = false;
    using rendercopy::Why;
    auto has = [&](const char* p) { return probes.find(p) != std::string::npos; };
    auto open = [&](int W, int H, Device& d) {
        if (!gpuchain::Open(chain, static_cast<UINT>(W), static_cast<UINT>(H), d))
            return rep.Line("lumgpu %s: NO DEVICE at %dx%d: %s", label.c_str(), W, H, d.error.c_str()), ++failed, ++noDevice, false;
        if (!named)
        {
            const char* what = "";
            const rendercopy::Gate gate = rendercopy::GateOf(d.dev, &what), scene = rendercopy::GateOf(d.dev, nullptr, rendercopy::Use::Scene);
            rep.Line("lumgpu %s: device %s; depth %lu; the copy's gate %s, the guard's (Use::Scene) %s (%s)", label.c_str(), d.ident.c_str(), d.pp.depthFormat,
                     rendercopy::GateName(gate), rendercopy::GateName(scene), what);
            named = true;
        }
        return true;
    };
    auto dump = [&](const char* what, const std::vector<u32>& px, int W, int H) {
        std::vector<u32> o = px;
        for (u32& p : o)
            p |= 0xFF000000u;
        WriteFrame(outDir + "\\lumgpu_" + label + "_" + what + ".png", o.data(), W, H);
    };
    int W = 512, H = 512; // (--size: the caps, min, navy and wash probes' screen; a game's own size shows what a square one cannot)
    if (sscanf_s(Arg(argc, argv, "--size", "512x512").c_str(), "%dx%d", &W, &H) != 2 || W < 64 || H < 64 || W > 7680 || H > 4320)
        return rep.Line("lumgpu %s: --size %s not WxH (64x64 to 7680x4320)", label.c_str(), Arg(argc, argv, "--size").c_str()), 1;

    if (has("caps"))
    {
        Device d;
        if (open(W, H, d))
        {
            DWORD c[128] = {};
            const HRESULT hr = V8<HRESULT>(d.dev, Dv_GetDeviceCaps, static_cast<void*>(c));
            const DWORD misc = c[8], ops = c[36], dst = c[12];
            auto op = [&](int o) { return (ops >> (o - 1)) & 1 ? "yes" : "NO"; };
            // (D3DPBLENDCAPS_SRCCOLOR is 0x4, D3DPCMPCAPS_GREATEREQUAL 0x40: d3d9caps.h, the same in d3d8caps.h)
            rep.Line("caps 0x%08lX: PrimitiveMiscCaps 0x%08lX (BLENDOP %s); TextureOpCaps 0x%08lX: SELECTARG1 %s MODULATE %s DOTPRODUCT3 %s MULTIPLYADD %s "
                     "LERP %s; MaxTextureBlendStages %lu, MaxSimultaneousTextures %lu; SrcBlendCaps 0x%08lX (ZERO %s ONE %s), DestBlendCaps 0x%08lX "
                     "(SRCCOLOR %s ONE %s); AlphaCmpCaps 0x%08lX (GREATEREQUAL %s); PixelShaderVersion 0x%08lX",
                     static_cast<unsigned long>(hr), misc, (misc & 0x800) ? "yes" : "NO", ops, op(2), op(4), op(24), op(25), op(26), c[37], c[38], c[11],
                     (c[11] & 0x1) ? "yes" : "NO", (c[11] & 0x2) ? "yes" : "NO", dst, (dst & 0x4) ? "yes" : "NO", (dst & 0x2) ? "yes" : "NO", c[13],
                     (c[13] & 0x40) ? "yes" : "NO", c[51]);
            const bool pass = SUCCEEDED(hr) && (misc & 0xC00) == 0xC00 && (ops & 0x0380044A) == 0x0380044A && c[37] >= 8 && c[38] >= 5;
            failed += !pass;
            rep.Line("verdict caps %s: the ceiling needs BLENDOP; the guard over the copy needs TSSARGTEMP, its seven ops, 8 stages, 5 textures", pass ? "PASS" : "FAIL");
        }
    }
    if (has("min"))
    {
        Device d;
        Scene sc;
        if (open(W, H, d) && sc.Make(d.dev, W, H))
        {
            V8<HRESULT>(d.dev, Dv_BeginScene);
            sc.Back(d.dev);
            MinStates(d.dev, sc);
            DWORD passes = 0;
            const HRESULT v = V8<HRESULT>(d.dev, Dv_ValidateDevice, &passes);
            sc.Cover(d.dev, 0xFFFFFFFFu);
            Restore(d.dev, sc);
            V8<HRESULT>(d.dev, Dv_EndScene);
            std::vector<u32> got;
            const bool read = d.Read(got);
            const Diff df = read ? Against(got, WantMin(W, H), tol) : Diff();
            const bool pass = read && df.n && df.over == 0;
            failed += !pass;
            rep.Line("verdict min %s: ValidateDevice 0x%08lX (%lu pass); against min(picture, navy): max %d, %zu of %zu px over %d", pass ? "PASS" : "FAIL",
                     static_cast<unsigned long>(v), passes, df.max, df.over, df.n, tol);
            if (read && !pass)
                dump("min", got, W, H), dump("min_want", WantMin(W, H), W, H);
        }
    }
    if (has("navy"))
    {
        {
            Device d;
            Scene sc;
            if (open(W, H, d) && sc.Make(d.dev, W, H))
            {
                void* copy = nullptr;
                int refused = 0;
                Why last = Why::Ok;
                for (int f = 0; f < 6; ++f)
                {
                    V8<HRESULT>(d.dev, Dv_BeginScene);
                    sc.Back(d.dev);
                    const Why w = rendercopy::CopyRegionUngated(d.dev, 0, 0, W, H, copy); // (inside the scene)
                    refused += w != Why::Ok, last = w != Why::Ok ? w : last;
                    if (copy)
                        NavyStates(d.dev, sc, copy, k), sc.Cover(d.dev, 0xFF000000u | k.rgb), Restore(d.dev, sc);
                    V8<HRESULT>(d.dev, Dv_EndScene);
                    Present(d);
                }
                Rel8(copy);
                const HRESULT hr = d.Reset();
                const bool pass = refused == 0 && SUCCEEDED(hr);
                failed += !pass;
                rep.Line("verdict navy-reset %s: 6 frames, the copy inside the scene %d refused%s%s; the Reset after the release 0x%08lX", pass ? "PASS" : "FAIL", refused,
                         refused ? ", the last: " : "", refused ? rendercopy::WhyName(last) : "", static_cast<unsigned long>(hr));
                // the window made smaller and back, the game's back end over the same device: every Reset, and the last size's picture
                renderblocks::Gpu g;
                std::string sizes;
                bool all = SUCCEEDED(hr);
                std::vector<u32> got, alone;
                for (const int part : {2, 1})
                {
                    const int w = W / part, h = H / part;
                    d.pp.w = static_cast<UINT>(w), d.pp.h = static_cast<UINT>(h);
                    const HRESULT to = d.Reset();
                    Scene at;
                    WashFrame wf(w, h, h2::Wash(), 0, 0, static_cast<float>(w), static_cast<float>(h), 8, 8);
                    wf.f.wash.over.copy = CopyAny, wf.f.texVersion = static_cast<uint32_t>(part); // (the mask another at each size)
                    bool drew = SUCCEEDED(to) && at.Make(d.dev, w, h);
                    for (int f = 0; drew && f < 3; ++f)
                    {
                        V8<HRESULT>(d.dev, Dv_BeginScene);
                        at.Back(d.dev);
                        drew = renderblocks::Draw(g, d.dev, wf.f) && g.last.washCopy;
                        V8<HRESULT>(d.dev, Dv_EndScene);
                        if (part == 1 && f == 2)
                            drew = drew && d.Read(got);
                        Present(d);
                    }
                    if (part == 1)
                        drew = drew && SceneAlone(d, at, alone);
                    renderblocks::Lost(g);
                    char b[64];
                    sprintf_s(b, "; %dx%d 0x%08lX %s", w, h, static_cast<unsigned long>(to), drew ? "drawn" : "NOT drawn");
                    sizes += b, all = all && drew;
                }
                renderblocks::Release(g);
                const Diff df = !all ? Diff() : background ? Background(got, alone, W, H, k, tol).d : Against(got, WantNavy(W, H, k, PictureOf(W, H)), tol);
                all = all && df.n && !df.over;
                failed += !all;
                rep.Line("verdict navy-resize %s: the Reset to each size and three frames of the game's back end%s; the last: max %d, %zu of %zu px over %d", all ? "PASS" : "FAIL",
                         sizes.c_str(), df.max, df.over, df.n, tol);
            }
        }
        for (int inside = 1; inside >= 0; --inside)
        {
            Device d;
            Scene sc;
            if (!open(W, H, d) || !sc.Make(d.dev, W, H))
                continue;
            void* copy = nullptr;
            V8<HRESULT>(d.dev, Dv_BeginScene);
            sc.Back(d.dev);
            Why w = Why::Ok;
            if (inside)
                w = rendercopy::CopyRegionUngated(d.dev, 0, 0, W, H, copy);
            else
            {
                V8<HRESULT>(d.dev, Dv_EndScene);
                w = rendercopy::CopyRegionUngated(d.dev, 0, 0, W, H, copy);
                V8<HRESULT>(d.dev, Dv_BeginScene);
            }
            DWORD passes = 0;
            HRESULT v = E_FAIL;
            if (copy)
            {
                NavyStates(d.dev, sc, copy, k);
                if (upto >= 0 && upto < 7)
                    Tss(d.dev, static_cast<DWORD>(upto + 1), 1, 1), Rs(d.dev, 15, 0); // (COLOROP DISABLE: the stages after upto off; the alpha test off)
                v = V8<HRESULT>(d.dev, Dv_ValidateDevice, &passes);
                sc.Cover(d.dev, 0xFF000000u | k.rgb);
                Restore(d.dev, sc);
            }
            V8<HRESULT>(d.dev, Dv_EndScene);
            std::vector<u32> got;
            const bool read = w == Why::Ok && d.Read(got);
            if (upto >= 0 && upto < 7)
            {
                rep.Line("navy-%s up to stage %d (diagnosis, not judged): the copy %s; ValidateDevice 0x%08lX (%lu pass)", inside ? "inside" : "between", upto,
                         rendercopy::WhyName(w), static_cast<unsigned long>(v), passes);
                if (read)
                    dump((std::string(inside ? "navy_inside" : "navy_between") + "_upto" + std::to_string(upto)).c_str(), got, W, H);
                Rel8(copy);
                continue;
            }
            std::vector<u32> alone;
            const Bg bg = background && read && SceneAlone(d, sc, alone) ? Background(got, alone, W, H, k, tol) : Bg();
            const std::vector<u32> want = background && read ? bg.want : WantNavy(W, H, k, PictureOf(W, H));
            const Diff df = read ? (background ? bg.d : Against(got, want, tol)) : Diff();
            const bool pass = read && df.n && df.over == 0;
            failed += !pass;
            char how[96] = "washnavy.h";
            if (background)
                sprintf_s(how, "washnavy.h over the copy sampled %s off", bg.Where().c_str());
            rep.Line("verdict navy-%s %s: the copy %s; ValidateDevice 0x%08lX (%lu pass); against %s: max %d, %zu of %zu px over %d", inside ? "inside" : "between",
                     pass ? "PASS" : "FAIL", rendercopy::WhyName(w), static_cast<unsigned long>(v), passes, how, df.max, df.over, df.n, tol);
            if (read && (!pass || inside))
                dump(inside ? "navy_inside" : "navy_between", got, W, H);
            if (read && !pass)
                dump("navy_want", want, W, H);
            Rel8(copy);
        }
    }
    if (has("time"))
    {
        Device d;
        Scene sc;
        const int TW = 1920, TH = 1080;
        if (open(TW, TH, d) && sc.Make(d.dev, TW, TH))
        {
            void* copy = nullptr;
            double med[3] = {};
            for (int mode = 0; mode < 3; ++mode)
            {
                std::vector<double> ms;
                for (int f = 0; f < frames + 5; ++f)
                {
                    LARGE_INTEGER a, b, fq;
                    QueryPerformanceFrequency(&fq);
                    QueryPerformanceCounter(&a);
                    V8<HRESULT>(d.dev, Dv_BeginScene);
                    sc.Back(d.dev);
                    if (mode >= 1)
                        rendercopy::CopyRegionUngated(d.dev, 0, 0, TW, TH, copy);
                    if (mode == 2 && copy)
                        NavyStates(d.dev, sc, copy, k), sc.Cover(d.dev, 0xFF000000u | k.rgb), Restore(d.dev, sc);
                    V8<HRESULT>(d.dev, Dv_EndScene);
                    d.Sync();
                    QueryPerformanceCounter(&b);
                    if (f >= 5)
                        ms.push_back(1000.0 * static_cast<double>(b.QuadPart - a.QuadPart) / static_cast<double>(fq.QuadPart));
                    Present(d);
                }
                med[mode] = grabgpu::Median(ms);
            }
            Rel8(copy);
            rep.Line("time (info) at %dx%d, medians of %d finished frames: the picture %.3f ms; + the copy %.3f ms (+%.3f); + the cap over the whole screen %.3f ms "
                     "(+%.3f over the copy)",
                     TW, TH, frames, med[0], med[1], med[1] - med[0], med[2], med[2] - med[1]);
        }
    }
    auto getRs = [](void* dev, DWORD s) {
        DWORD v = 0xDEADBEEFu;
        V8<HRESULT>(dev, Dv_GetRenderState, s, &v);
        return v;
    };
    if (has("wash"))
    {
        const h2::Wash navy; // (h2_wash.h's default: the guard)
        h2::Wash fallback;
        fallback.method = h2::kWashCeiling;
        const struct
        {
            const char* name;
            const h2::Wash* w;
        } cases[] = {{"fallback", &fallback}, {"navy", &navy}};
        // every stage state of stages 0..7, the pass's own and the frame's, in one list
        auto stages = [](void* dev) {
            std::vector<DWORD> v;
            for (DWORD st = 0; st < 8; ++st)
                for (DWORD t : {1, 2, 3, 4, 5, 6, 11, 13, 14, 16, 17, 18, 24, 26, 28})
                    v.push_back(0xDEADBEEFu), V8<HRESULT>(dev, Dv_GetTextureStageState, st, t, &v.back());
            return v;
        };
        // the render states the pass moves (render_blocks.cpp Draw), and 'SSAA' and MULTISAMPLEANTIALIAS
        static const DWORD kMoved[] = {15, 19, 20, 171, 24, 25, 60, 27, 181, 161};
        constexpr int kMovedN = sizeof kMoved / sizeof kMoved[0];
        for (const auto& c : cases)
        {
            Device d;
            Scene sc;
            if (!open(W, H, d) || !sc.Make(d.dev, W, H))
                continue;
            WashFrame wf(W, H, *c.w, 0, 0, static_cast<float>(W), static_cast<float>(H), 8, 8);
            const bool over = wf.f.wash.over.factor != 0;
            if (over)
                wf.f.wash.over.copy = CopyAny;
            renderblocks::Gpu g;
            DWORD before[kMovedN], after[kMovedN];
            V8<HRESULT>(d.dev, Dv_BeginScene);
            sc.Back(d.dev);
            Rs(d.dev, 24, 0x55), Rs(d.dev, 25, 8), Rs(d.dev, 60, 0x12345678u); // (not the pass's own: put back after it)
            for (int i = 0; i < kMovedN; ++i)
                before[i] = getRs(d.dev, kMoved[i]);
            const std::vector<DWORD> stBefore = stages(d.dev);
            const bool drawn = renderblocks::Draw(g, d.dev, wf.f);
            const std::vector<DWORD> stAfter = stages(d.dev);
            for (int i = 0; i < kMovedN; ++i)
                after[i] = getRs(d.dev, kMoved[i]);
            V8<HRESULT>(d.dev, Dv_EndScene);
            std::vector<u32> got;
            const bool read = d.Read(got);
            std::vector<u32> alone;
            const bool bgJudged = over && background && read && SceneAlone(d, sc, alone);
            const Bg bg = bgJudged ? Background(got, alone, W, H, k, tol) : Bg();
            const std::vector<u32> want = bgJudged ? bg.want : over ? WantNavy(W, H, k, PictureOf(W, H)) : WantWash(W, H, wf.f.wash);
            const Diff df = read ? (bgJudged ? bg.d : Against(got, want, tol)) : Diff();
            int moved = 0;
            for (int i = 0; i < kMovedN; ++i)
                moved += before[i] != after[i];
            for (size_t i = 0; i < stBefore.size(); ++i)
                moved += stBefore[i] != stAfter[i];
            const bool pass = drawn && read && (over ? g.last.washCopy : g.last.washFallback) && df.over == 0 && moved == 0;
            failed += !pass;
            char how[96] = "";
            if (bgJudged)
                sprintf_s(how, " over the copy sampled %s off", bg.Where().c_str());
            rep.Line("verdict wash-%s %s: renderblocks::Draw %s; %s (%u draws; the fallback's ceiling 0x%06X%s%s), ref %u; over the copy: %s%s; against the "
                     "bench's arithmetic%s: max %d, %zu of %zu px over %d; render and stage states left moved by the pass %d of %d",
                     c.name, pass ? "PASS" : "FAIL", drawn ? "ok" : g.why, g.last.washFallback ? "the fallback" : "not the fallback", g.last.washDraws, wf.f.wash.ceiling,
                     *g.washWhy ? "; " : "", g.washWhy, wf.f.wash.ref, g.last.washCopy ? "yes" : "no ", g.copyWhy, how, df.max, df.over, df.n, tol, moved,
                     kMovedN + static_cast<int>(stBefore.size()));
            if (read && !pass)
                dump((std::string("wash_") + c.name).c_str(), got, W, H), dump((std::string("wash_") + c.name + "_want").c_str(), want, W, H);
            renderblocks::Release(g);
        }
    }
    if (has("washtime"))
    {
        const int sizes[2][2] = {{1920, 1080}, {3840, 2160}};
        for (const auto& s : sizes)
        {
            const int TW = s[0], TH = s[1];
            Device d;
            Scene sc;
            if (!open(TW, TH, d) || !sc.Make(d.dev, TW, TH))
                continue;
            const h2::Wash navy;
            h2::Wash fallback;
            fallback.method = h2::kWashCeiling;
            const float fw = static_cast<float>(TW), fh = static_cast<float>(TH);
            // the same back end with no pass (its fixed cost), the fallback over 0.25 screen (a box W/2 x H/2 as 14 x 14 quads,
            // 392 triangles) and over the whole screen (the same grid), the texture opaque
            WashFrame none(TW, TH, fallback, 0, 0, fw, fh, 14, 14, true), quarter(TW, TH, fallback, fw / 4, fh / 4, fw * 3 / 4, fh * 3 / 4, 14, 14, true),
                whole(TW, TH, fallback, 0, 0, fw, fh, 14, 14, true);
            none.f.wash.fallback = false;
            WashFrame copied(TW, TH, navy, fw / 4, fh / 4, fw * 3 / 4, fh * 3 / 4, 14, 14, true);
            copied.f.wash.over.copy = CopyAny;
            renderblocks::Gpu gn, gq, gw, gc;
            // interleaved, a frame each: 0 the picture, 1 the picture again (the noise floor), 2 + Draw without the pass, 3 + Draw
            // with it over 0.25 screen, 4 + over the whole screen, 5 + the pass over a copy of the whole screen, over 0.25 of it
            constexpr int kModes = 6;
            std::vector<double> ms[kModes];
            LARGE_INTEGER fq;
            QueryPerformanceFrequency(&fq);
            for (int f = 0; f < frames + 5; ++f)
                for (int mode = 0; mode < kModes; ++mode)
                {
                    LARGE_INTEGER a, b;
                    QueryPerformanceCounter(&a);
                    V8<HRESULT>(d.dev, Dv_BeginScene);
                    sc.Back(d.dev);
                    if (mode == 2)
                        renderblocks::Draw(gn, d.dev, none.f);
                    else if (mode == 3)
                        renderblocks::Draw(gq, d.dev, quarter.f);
                    else if (mode == 4)
                        renderblocks::Draw(gw, d.dev, whole.f);
                    else if (mode == 5)
                        renderblocks::Draw(gc, d.dev, copied.f);
                    V8<HRESULT>(d.dev, Dv_EndScene);
                    d.Sync();
                    QueryPerformanceCounter(&b);
                    if (f >= 5)
                        ms[mode].push_back(1000.0 * static_cast<double>(b.QuadPart - a.QuadPart) / static_cast<double>(fq.QuadPart));
                    Present(d);
                }
            double med[kModes];
            for (int m = 0; m < kModes; ++m)
                med[m] = grabgpu::Median(ms[m]);
            rep.Line("washtime (info) at %dx%d, medians of %d finished frames, interleaved: the picture %.3f ms, again %.3f ms (noise floor %+.3f); + the back end "
                     "without the pass %.3f ms; + the fallback (%u draws) over 0.25 screen %.3f ms (%+.3f ms over the back end without it), over the "
                     "whole screen %.3f ms (%+.3f ms); + the guard over a copy of the screen (%s%s), over 0.25 of it %.3f ms (%+.3f ms)",
                     TW, TH, frames, med[0], med[1], med[1] - med[0], med[2], gq.last.washDraws, med[3], med[3] - med[2], med[4], med[4] - med[2],
                     gc.last.washCopy ? "drawn so" : "NOT drawn so: ", gc.copyWhy, med[5], med[5] - med[2]);
            renderblocks::Release(gn), renderblocks::Release(gq), renderblocks::Release(gw), renderblocks::Release(gc);
        }
    }
    if (has("blocks")) // (HUD 2's frame from flbench core --blocks-out: drawn, and each element's time)
    {
        const std::string files = Arg(argc, argv, "--blocks") + ",";
        for (size_t s = 0, p; (p = files.find(',', s)) != std::string::npos; s = p + 1)
        {
            const std::string file = files.substr(s, p - s);
            if (file.empty())
                continue;
            BlockFrame bfr;
            std::string why;
            if (!bfr.Read(file, why))
            {
                rep.Line("verdict blocks FAIL: %s does not read (%s)", file.c_str(), why.c_str()), ++failed;
                continue;
            }
            Device d;
            Scene sc;
            if (const std::string ground = Arg(argc, argv, "--ground"); !ground.empty())
            {
                std::vector<u32> px;
                int gw = 0, gh = 0;
                if (!ReadFrame(ground, px, gw, gh) || gw != bfr.W || gh != bfr.H)
                    rep.Line("verdict ground FAIL: %s does not read, or is not %dx%d", ground.c_str(), bfr.W, bfr.H), ++failed;
                else if (open(bfr.W, bfr.H, d))
                    failed += !GroundProbe(rep, d, bfr, px, outDir + "\\lumgpu_" + label + "_ground.png");
                continue;
            }
            if (!open(bfr.W, bfr.H, d) || !sc.Make(d.dev, bfr.W, bfr.H))
                continue;
            const std::string stem = file.substr(file.find_last_of("\\/") + 1), dir = file.substr(0, file.find_last_of("\\/"));
            failed += BlocksProbe(rep, d, sc, bfr, file, frames,
                                  outDir + "\\lumgpu_" + label + "_" + dir.substr(dir.find_last_of("\\/") + 1) + "_" + stem.substr(0, stem.rfind('.')));
        }
    }
    rep.Line("lumgpu %s: %s (%d failed%s)", label.c_str(), failed ? "FAIL" : "PASS", failed, noDevice ? ", no device" : "");
    if (rep.f)
        fclose(rep.f);
    return noDevice ? 3 : failed ? 4 : 0;
}
} // namespace lumgpu
int LumGpuMain(int argc, char** argv) { return lumgpu::Run(argc, argv); }
} // namespace classic
