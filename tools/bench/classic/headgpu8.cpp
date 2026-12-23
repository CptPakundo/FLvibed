// `flbench classic headgpu`: the speaker's head in its two forms on a renderer chain's real Direct3D 8 device (gpuchain8.cpp's:
// windowed, a hidden window on the private desktop) against the rule the bench draws by. TEST-ONLY: nothing a player runs.
// One rule stands in two places: the game has its device make a head's picture (core\game\render_picture.cpp, three quads and
// four fixed-function stages), the bench makes a still's with h2_headform.h HeadTexel. Here the game's own code draws
// lumgpu8.cpp's test picture (hues x levels, greys, noise) as a head does - a plate that writes no depth over the whole
// picture, the "head" with depth over its left three quarters - and every texel of the texture it makes is read back against
// HeadTexel of what stands there: the picture where there is depth; elsewhere the plate in the game's form, nothing in the light
// form. PASS: no channel further off than the gain + 2 steps of 255: the first stage's rounding (half of the picture on a half:
// a whole step of it) grows by the gain, the gain's own byte and the last stage round once each (10 Dec 2026: 3 at the shipped
// gain 2.2, 3 at 1, 4 at 4).
// Usage: flbench classic headgpu --chain <folder>|system [--install <game>] [--out <folder>]
// Output: <out>\headgpu.txt; exit 0 every verdict PASS, 4 not, 3 no device.
#include "../../../core/game/render_picture.cpp" // (the game's own code, built into the bench here)
#include "../../../modules/hud/src/h2/h2_headform.h"

namespace classic
{
namespace headgpu
{
using gpuchain::Device;
using gpuchain::Report;
constexpr int kN = 256, kHeadW = kN * 3 / 4;
constexpr u32 kPlate = 0xFF304050u;

// the texture End made, read back through an image surface of its own format
bool ReadTexture(void* dev, void* tex, std::vector<u32>& px)
{
    void* from = nullptr;
    void* sys = nullptr;
    Locked8 lr = {};
    const bool ok = SUCCEEDED(V8<HRESULT>(tex, 15 /* GetSurfaceLevel */, 0u, &from)) && from &&
                    SUCCEEDED(V8<HRESULT>(dev, grabgpu::Dv_CreateImageSurface, static_cast<UINT>(kN), static_cast<UINT>(kN), 21ul, &sys)) && sys &&
                    SUCCEEDED(V8<HRESULT>(dev, grabgpu::Dv_CopyRects, from, static_cast<const RECT*>(nullptr), 0u, sys, static_cast<const POINT*>(nullptr))) &&
                    SUCCEEDED(V8<HRESULT>(sys, grabgpu::Sf_LockRect, static_cast<void*>(&lr), static_cast<const RECT*>(nullptr), 0x10ul /* READONLY */));
    if (ok)
    {
        px.resize(static_cast<size_t>(kN) * kN);
        for (int y = 0; y < kN; ++y)
            memcpy(&px[static_cast<size_t>(y) * kN], static_cast<u8*>(lr.bits) + static_cast<size_t>(y) * lr.pitch, kN * 4);
        V8<HRESULT>(sys, grabgpu::Sf_UnlockRect);
    }
    Rel8(sys), Rel8(from);
    return ok;
}

int Run(int argc, char** argv)
{
    const std::string chainArg = Arg(argc, argv, "--chain"), outDir = Arg(argc, argv, "--out", ".");
    if (chainArg.empty())
        return fprintf(stderr, "usage: flbench classic headgpu --chain <folder>|system [--install <game>] [--out <folder>]\n"), 1;
    const Chain chain = ChainOf(chainArg, Arg(argc, argv, "--install"));
    Report rep;
    CreateDirectoryA(outDir.c_str(), nullptr);
    fopen_s(&rep.f, (outDir + "\\headgpu.txt").c_str(), "wb");
    Device d;
    if (!gpuchain::Open(chain, 2 * kN, 2 * kN, d))
        return rep.Line("headgpu: NO DEVICE: %s", d.error.c_str()), 3;
    rep.Line("headgpu: %s", d.ident.c_str());
    std::vector<u32> head(static_cast<size_t>(kN) * kN);
    for (int y = 0; y < kN; ++y)
        for (int x = 0; x < kN; ++x)
            head[static_cast<size_t>(y) * kN + x] = lumgpu::Picture(x, y, kN, kN);
    void* tex = grabgpu::MakeTexture(d.dev, kN, kN, head);
    void* plate = grabgpu::MakeTexture(d.dev, kN, kN, std::vector<u32>(head.size(), kPlate));
    int failed = 0;
    h2::HeadLook looks[h2::kHeadForms + 2]; // (both forms; the light one at the ends of its gain and its core too)
    looks[0].form = h2::kHeadGame;
    for (int i = 1; i < h2::kHeadForms + 2; ++i)
        looks[i].form = h2::kHeadLight;
    looks[2].gain = 1, looks[2].core = 0, looks[3].gain = 4, looks[3].core = 1;
    renderpicture::Picture pic;
    for (const h2::HeadLook& k : looks)
    {
        renderpicture::Form form;
        form.hologram = k.Light(), form.gain = k.gain, form.core = k.core;
        V8<HRESULT>(d.dev, grabgpu::Dv_BeginScene);
        bool ok = tex && plate && renderpicture::Begin(pic, d.dev, kN, kN);
        if (ok)
        {
            grabgpu::States(d.dev, kN, kN);
            grabgpu::Quad(d.dev, plate, 0, 0, kN, kN, 0xFFFFFFFFu, true, true);
            grabgpu::Rs(d.dev, 7, 1), grabgpu::Rs(d.dev, 14, 1), grabgpu::Rs(d.dev, 23, 4);
            grabgpu::Quad(d.dev, tex, 0, 0, kHeadW, kN, 0xFFFFFFFFu, true, true, 0, 0, static_cast<float>(kHeadW) / kN, 1);
            ok = renderpicture::End(pic, form, true);
        }
        V8<HRESULT>(d.dev, grabgpu::Dv_EndScene);
        std::vector<u32> got;
        ok = ok && pic.shown && ReadTexture(d.dev, pic.shown, got);
        int worst = 0, off = 0, wx = 0, wy = 0;
        u32 wGot = 0, wWant = 0;
        for (int y = 0; ok && y < kN; ++y)
            for (int x = 0; x < kN; ++x)
            {
                const size_t i = static_cast<size_t>(y) * kN + x;
                const u32 want = x < kHeadW ? h2::HeadTexel(k, head[i]) : k.Light() ? 0u : h2::HeadTexel(k, kPlate);
                int far = 0;
                for (int s = 0; s < 32; s += 8)
                    far = (std::max)(far, abs(static_cast<int>((got[i] >> s) & 0xFF) - static_cast<int>((want >> s) & 0xFF)));
                off += far > 0;
                if (far > worst)
                    worst = far, wx = x, wy = y, wGot = got[i], wWant = want;
            }
        const int most = 2 + static_cast<int>(k.gain);
        const bool pass = ok && worst <= most;
        failed += !pass;
        rep.Line("worst %s gain %.1f core %.1f: %d of 255 (at most %d) at %d,%d (the device 0x%08X, HeadTexel 0x%08X); texels off at all %d of %d%s%s", h2::kHeadFormNames[k.form], k.gain,
                 k.core, worst, most, wx, wy, wGot, wWant, off, kN * kN, ok ? "" : "; NOT DRAWN: ", ok ? "" : pic.why);
        rep.Line("verdict %s gain %.1f core %.1f %s", h2::kHeadFormNames[k.form], k.gain, k.core, pass ? "PASS" : "FAIL");
    }
    renderpicture::Release(pic);
    Rel8(tex), Rel8(plate);
    return failed ? 4 : 0;
}
} // namespace headgpu
int HeadGpuMain(int argc, char** argv) { return headgpu::Run(argc, argv); }
} // namespace classic
