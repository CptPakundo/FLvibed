// The native bench's drawer (cmd.h): Direct3D 9 off screen on this machine's card, fixed-function, the commands as given. No
// window is ever shown: the device is made on a hidden popup that never appears on the taskbar; the picture is a render target
// (multisampled when the wrapper's rule says so), resolved with StretchRect and read back with GetRenderTargetData.
// d3d9.dll is loaded at run time (no import library: the bench builds without the DirectX SDK).
#include "cmd.h"
#include "../safefmt.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d9.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace classic
{
namespace
{
template <typename T> void Rel(T*& p)
{
    if (p)
        p->Release();
    p = nullptr;
}

HWND HiddenWindow()
{
    static HWND w = nullptr;
    if (!w)
        w = nofocus::HiddenWindow("flbench_classic_drawer"); // never activatable (nofocus.h)
    return w;
}

// Direct3D 8's stage states 13..21 and 25 are Direct3D 9's sampler states
int SamplerOf(int tss8)
{
    switch (tss8)
    {
    case 13: return D3DSAMP_ADDRESSU;
    case 14: return D3DSAMP_ADDRESSV;
    case 15: return D3DSAMP_BORDERCOLOR;
    case 16: return D3DSAMP_MAGFILTER;
    case 17: return D3DSAMP_MINFILTER;
    case 18: return D3DSAMP_MIPFILTER;
    case 19: return D3DSAMP_MIPMAPLODBIAS;
    case 20: return D3DSAMP_MAXMIPLEVEL;
    case 21: return D3DSAMP_MAXANISOTROPY;
    case 25: return D3DSAMP_ADDRESSW;
    default: return 0;
    }
}

// Render states Direct3D 9 does not have under the same number and meaning (Direct3D 8: LINEPATTERN 10, ZVISIBLE 30,
// EDGEANTIALIAS 40, ZBIAS 47, SOFTWAREVERTEXPROCESSING 153, PATCHSEGMENTS 164): skipped, named in the report when set
bool Rs8Only(int rs) { return rs == 10 || rs == 30 || rs == 40 || rs == 47 || rs == 153 || rs == 164; }

u32 BytesPerRow(u32 fmt, u32 w)
{
    if (fmt == MAKEFOURCC('D', 'X', 'T', '1'))
        return ((w + 3) / 4) * 8;
    if (fmt >= MAKEFOURCC('D', 'X', 'T', '2') && fmt <= MAKEFOURCC('D', 'X', 'T', '5'))
        return ((w + 3) / 4) * 16;
    if (fmt == D3DFMT_A8R8G8B8 || fmt == D3DFMT_X8R8G8B8)
        return w * 4;
    if (fmt == D3DFMT_R8G8B8)
        return w * 3;
    return w * 2;
}
bool IsDxt(u32 fmt) { return fmt >= MAKEFOURCC('D', 'X', 'T', '1') && fmt <= MAKEFOURCC('D', 'X', 'T', '5'); }

IDirect3DTexture9* Upload(IDirect3DDevice9* dev, const Texture& t)
{
    IDirect3DTexture9* tex = nullptr;
    const UINT levels = static_cast<UINT>(t.levels.size());
    if (FAILED(dev->CreateTexture(t.w, t.h, levels, 0, static_cast<D3DFORMAT>(t.format), D3DPOOL_MANAGED, &tex, nullptr)))
        return nullptr;
    for (UINT l = 0; l < levels; ++l)
    {
        const u32 w = (std::max)(1u, t.w >> l), h = (std::max)(1u, t.h >> l);
        const u32 row = BytesPerRow(t.format, w), rows = IsDxt(t.format) ? (h + 3) / 4 : h;
        D3DLOCKED_RECT lr;
        if (FAILED(tex->LockRect(l, &lr, nullptr, 0)))
            continue;
        const auto& src = t.levels[l];
        for (u32 y = 0; y < rows && (static_cast<size_t>(y) + 1) * row <= src.size(); ++y)
            memcpy(static_cast<u8*>(lr.pBits) + static_cast<size_t>(y) * lr.Pitch, src.data() + static_cast<size_t>(y) * row, row);
        tex->UnlockRect(l);
    }
    return tex;
}
} // namespace

namespace
{
bool RenderOnce(const Target& target, const std::vector<DrawCmd>& cmds, const Wrapper& wrapper, Result& out);
}

// A device or read-back the machine refused is tried once more after 2 s (28 Nov 2026: VAN 3840x2160 docked0 frames 16-20,
// ten seconds of a proof's judging, came out with no picture and a rerun drew them all; the machine's commit was spent the
// same morning: nofocus.h "a draw that fails"); a second refusal fails the draw with both answers and the memory named.
// The second try is the same commands into a new device, as every draw is (each verb's draws are new devices already).
template <typename F> bool RenderTwice(Result& out, F once)
{
    if (once(out))
        return true;
    const std::string first = out.error;
    Sleep(2000);
    if (once(out))
    {
        out.device += "; drawn at the second try (the first: " + first + ")";
        fprintf(stderr, "flbench: the draw's first try failed (%s); drawn at the second\n", first.c_str());
        return true;
    }
    out.error = first == out.error ? out.error + " (twice, 2 s apart)" : first + "; then, 2 s later: " + out.error;
    out.error += "; " + nofocus::MemoryNote();
    return false;
}

bool Render(const Target& target, const std::vector<DrawCmd>& cmds, const Wrapper& wrapper, Result& out)
{
    return RenderTwice(out, [&](Result& r) { return RenderOnce(target, cmds, wrapper, r); });
}

namespace
{
bool RenderOnce(const Target& target, const std::vector<DrawCmd>& cmds, const Wrapper& wrapper, Result& out)
{
    out = Result{};
    if (!nofocus::EnterPrivateDesktop(out.error)) // before any graphics DLL loads (nofocus.h, opt-in)
        return false;
    HMODULE lib = LoadLibraryA("d3d9.dll");
    auto create = lib ? reinterpret_cast<IDirect3D9*(WINAPI*)(UINT)>(GetProcAddress(lib, "Direct3DCreate9")) : nullptr;
    IDirect3D9* d3d = create ? create(D3D_SDK_VERSION) : nullptr;
    if (!d3d)
    {
        out.error = "no Direct3D 9";
        return false;
    }
    D3DADAPTER_IDENTIFIER9 id = {};
    d3d->GetAdapterIdentifier(D3DADAPTER_DEFAULT, 0, &id);
    D3DPRESENT_PARAMETERS pp = {};
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferFormat = D3DFMT_UNKNOWN;
    pp.BackBufferWidth = pp.BackBufferHeight = 1;
    pp.hDeviceWindow = HiddenWindow();
    IDirect3DDevice9* dev = nullptr;
    const DWORD flags = target.behaviour ? target.behaviour : D3DCREATE_MIXED_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE;
    // the multisample type: the wrapper's, or the card's highest for X8R8G8B8 in a window
    D3DMULTISAMPLE_TYPE ms = D3DMULTISAMPLE_NONE;
    DWORD quality = 0;
    if (wrapper.msaa && !getenv("FLBENCH_NO_MSAA")) // (FLBENCH_NO_MSAA: drawer8.cpp's switch, single-valued pictures)
    {
        for (int t = wrapper.msaaType ? wrapper.msaaType : 16; t >= 2; --t)
        {
            DWORD q = 0;
            if (SUCCEEDED(d3d->CheckDeviceMultiSampleType(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, D3DFMT_X8R8G8B8, TRUE,
                                                          static_cast<D3DMULTISAMPLE_TYPE>(t), &q)) &&
                SUCCEEDED(d3d->CheckDeviceMultiSampleType(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, D3DFMT_D24S8, TRUE,
                                                          static_cast<D3DMULTISAMPLE_TYPE>(t), nullptr)))
            {
                ms = static_cast<D3DMULTISAMPLE_TYPE>(t);
                quality = wrapper.msaaQuality >= 0 ? static_cast<DWORD>(wrapper.msaaQuality) : (q ? q - 1 : 0);
                break;
            }
        }
    }
    // a probe (--d3d9-backbuffer): draw into a multisampled back buffer of the target's size, as the game's device does,
    // instead of a render target of its own
    if (target.backBuffer)
    {
        pp.BackBufferFormat = D3DFMT_X8R8G8B8;
        pp.BackBufferWidth = static_cast<UINT>(target.w), pp.BackBufferHeight = static_cast<UINT>(target.h);
        pp.MultiSampleType = ms, pp.MultiSampleQuality = quality;
        pp.EnableAutoDepthStencil = TRUE, pp.AutoDepthStencilFormat = D3DFMT_D24X8;
    }
    if (const HRESULT hr = d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, pp.hDeviceWindow, flags, &pp, &dev); FAILED(hr))
    {
        Rel(d3d);
        out.error = benchfmt::Fmt("CreateDevice refused (0x%08lX)", static_cast<unsigned long>(hr));
        return false;
    }
    if (flags & D3DCREATE_MIXED_VERTEXPROCESSING)
        dev->SetSoftwareVertexProcessing(target.softwareVertexProcessing ? TRUE : FALSE);
    D3DCAPS9 caps = {};
    dev->GetDeviceCaps(&caps);
    IDirect3DSurface9 *rt = nullptr, *ds = nullptr, *resolved = nullptr, *sys = nullptr;
    bool ok = (target.backBuffer ? SUCCEEDED(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &rt)) &&
                                       SUCCEEDED(dev->GetDepthStencilSurface(&ds))
                                 : SUCCEEDED(dev->CreateRenderTarget(target.w, target.h, D3DFMT_X8R8G8B8, ms, quality, FALSE, &rt, nullptr)) &&
                                       SUCCEEDED(dev->CreateDepthStencilSurface(target.w, target.h, D3DFMT_D24S8, ms, quality, TRUE, &ds, nullptr))) &&
              SUCCEEDED(dev->CreateRenderTarget(target.w, target.h, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &resolved, nullptr)) &&
              SUCCEEDED(dev->CreateOffscreenPlainSurface(target.w, target.h, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &sys, nullptr));
    const std::string info = benchfmt::Fmt("%s (driver %u.%u.%u.%u), multisample %d quality %lu, %s vertex processing, %dx%d", id.Description,
                                           HIWORD(id.DriverVersion.HighPart), LOWORD(id.DriverVersion.HighPart), HIWORD(id.DriverVersion.LowPart),
                                           LOWORD(id.DriverVersion.LowPart), static_cast<int>(ms), quality, target.softwareVertexProcessing ? "software" : "hardware",
                                           target.w, target.h);
    out.device = info;
    if (!ok)
    {
        out.error = "the card refused a " + std::to_string(target.w) + "x" + std::to_string(target.h) + " target";
        Rel(rt), Rel(ds), Rel(resolved), Rel(sys), Rel(dev), Rel(d3d);
        return false;
    }
    dev->SetRenderTarget(0, rt);
    dev->SetDepthStencilSurface(ds);
    dev->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, 0xFF000000u | target.clear, 1.0f, 0);
    // dxwrapper's AntiAliasing also turns on the card's transparency supersampling where the card answers for it (NVIDIA's
    // D3DRS_ADAPTIVETESS_Y = 'SSAA', set at each BeginScene; audit 328_ C1b, 341_ C6c): every alpha-tested draw -
    // all the interface art under rp8's ALPHATEST GREATER 0 - is shaded per sample, not per pixel
    // (a probe, never a default, 341_ C6c: FLBENCH_NO_SSAA=1 leaves ADAPTIVETESS_Y untouched - multisampling alone)
    bool ssaa = false;
    if (ms != D3DMULTISAMPLE_NONE && wrapper.transparencySupersampling && !getenv("FLBENCH_NO_SSAA") &&
        SUCCEEDED(d3d->CheckDeviceFormat(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, D3DFMT_X8R8G8B8, 0, D3DRTYPE_SURFACE,
                                         static_cast<D3DFORMAT>(MAKEFOURCC('S', 'S', 'A', 'A')))))
        ssaa = SUCCEEDED(dev->SetRenderState(D3DRS_ADAPTIVETESS_Y, MAKEFOURCC('S', 'S', 'A', 'A')));
    if (ssaa)
        out.device += ", transparency supersampling";
    // a multisampled target settled after every draw, and a depth-tested triangle list after every triangle, as the chain
    // drawer's (drawer8.cpp: its measures, and FLBENCH_SETTLE_TRIANGLES / FLBENCH_CARD_SPREAD); resolved into `resolved`, a
    // scene closed around it. FLBENCH_NO_MSAA = 1 (above): no multisampling at all, as the chain drawer's switch
    const bool settle = ms != D3DMULTISAMPLE_NONE && !getenv("FLBENCH_CARD_SPREAD");
    const bool everyTriangle = getenv("FLBENCH_SETTLE_TRIANGLES") != nullptr;
    HRESULT settleHr = S_OK; // (the first settle that failed)
    if (settle)
        out.device += everyTriangle ? ", settled after every triangle" : ", settled after every draw (a depth-tested one after every triangle)";
    dev->BeginScene();
    for (int s = 0; s < 2; ++s)
        dev->SetTransform(static_cast<D3DTRANSFORMSTATETYPE>(D3DTS_TEXTURE0 + s),
                          reinterpret_cast<const D3DMATRIX*>(target.entryTtKnown[s] ? target.entryTt[s].data() : Stage{}.tt.data()));
    std::map<const Texture*, IDirect3DTexture9*> uploaded; // (each texture object to its device texture; owned by byContent)
    std::map<std::string, IDirect3DTexture9*> byContent;
    const DWORD anisoMax = wrapper.maxAniso ? wrapper.maxAniso : caps.MaxAnisotropy;
    for (const DrawCmd& c : cmds)
    {
        if (c.tag == "resolve") // (the game's back-buffer resolve: only the chain drawer sends it, drawer8.cpp)
            continue;
        // (ADAPTIVETESS_Y as logged - the wrapper's 'SSAA', HUD 2's 0 - only on a device this drawer supersamples: the plain
        // device, FLBENCH_NO_SSAA's and a card without it keep theirs)
        for (const auto& r : c.rs)
            if (!Rs8Only(r.first) && (r.first != D3DRS_ADAPTIVETESS_Y || ssaa))
                dev->SetRenderState(static_cast<D3DRENDERSTATETYPE>(r.first), r.second);
        bool pointSampled = false;
        for (int s = 0; s < 4; ++s)
        {
            const Stage& st = c.st[s];
            if (s >= c.stages)
            {
                dev->SetTextureStageState(s, D3DTSS_COLOROP, D3DTOP_DISABLE);
                dev->SetTextureStageState(s, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
                dev->SetTexture(s, nullptr);
                continue;
            }
            u32 mag = 0, min = 0, mip = 0;
            for (const auto& t : st.tss)
            {
                const int samp = SamplerOf(t.first);
                if (!samp)
                    dev->SetTextureStageState(s, static_cast<D3DTEXTURESTAGESTATETYPE>(t.first), t.second);
                else if (t.first == 16)
                    mag = t.second;
                else if (t.first == 17)
                    min = t.second;
                else if (t.first == 18)
                    mip = t.second;
                else if (!(t.first == 21 && wrapper.filterToAniso)) // the wrapper drops the call's MAXANISOTROPY
                    dev->SetSamplerState(s, static_cast<D3DSAMPLERSTATETYPE>(samp), t.second);
            }
            if (s == 0 && (mag == D3DTEXF_POINT || min == D3DTEXF_POINT))
                pointSampled = true;
            if (wrapper.filterToAniso)
            {
                if (mag == D3DTEXF_LINEAR && wrapper.magToAniso)
                    mag = D3DTEXF_ANISOTROPIC;
                if (min == D3DTEXF_LINEAR)
                    min = D3DTEXF_ANISOTROPIC;
                dev->SetSamplerState(s, D3DSAMP_MAXANISOTROPY, anisoMax);
            }
            if (wrapper.mipToLinear && mip == D3DTEXF_POINT)
                mip = D3DTEXF_LINEAR;
            dev->SetSamplerState(s, D3DSAMP_MAGFILTER, mag);
            dev->SetSamplerState(s, D3DSAMP_MINFILTER, min);
            dev->SetSamplerState(s, D3DSAMP_MIPFILTER, mip);
            IDirect3DTexture9* tex = nullptr;
            if (st.tex)
            {
                auto it = uploaded.find(st.tex.get());
                if (it != uploaded.end())
                    tex = it->second;
                else // one device texture per content (cmd.h TextureContentKey)
                {
                    const std::string key = TextureContentKey(*st.tex);
                    auto ic = byContent.find(key);
                    tex = uploaded[st.tex.get()] = ic != byContent.end() ? ic->second : (byContent[key] = Upload(dev, *st.tex));
                }
            }
            dev->SetTexture(s, tex);
            if (st.ttSet) // (else the matrix before stands, as on the game's device: cmd.h Stage::ttSet)
                dev->SetTransform(static_cast<D3DTRANSFORMSTATETYPE>(D3DTS_TEXTURE0 + s), reinterpret_cast<const D3DMATRIX*>(st.tt.data()));
        }
        if (wrapper.msaa && wrapper.msaaOffOnPointSampler)
            dev->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, pointSampled ? FALSE : TRUE);
        dev->SetTransform(D3DTS_WORLD, reinterpret_cast<const D3DMATRIX*>(c.world.data()));
        dev->SetTransform(D3DTS_VIEW, reinterpret_cast<const D3DMATRIX*>(c.view.data()));
        dev->SetTransform(D3DTS_PROJECTION, reinterpret_cast<const D3DMATRIX*>(c.proj.data()));
        D3DVIEWPORT9 vp = {c.vp[0], c.vp[1], c.vp[2], c.vp[3], c.vpz[0], c.vpz[1]};
        if (!vp.Width || !vp.Height)
            vp = {0, 0, static_cast<DWORD>(target.w), static_cast<DWORD>(target.h), 0.0f, 1.0f};
        dev->SetViewport(&vp);
        dev->SetMaterial(reinterpret_cast<const D3DMATERIAL9*>(c.mat.data()));
        for (DWORD i = 0; i < 8; ++i)
            dev->LightEnable(i, FALSE);
        for (size_t i = 0; i < c.lights.size() && i < 8; ++i)
        {
            dev->SetLight(static_cast<DWORD>(i), reinterpret_cast<const D3DLIGHT9*>(c.lights[i].data()));
            dev->LightEnable(static_cast<DWORD>(i), TRUE);
        }
        dev->SetFVF(c.fvf);
        dev->SetVertexShader(nullptr);
        dev->SetPixelShader(nullptr);
        const UINT nverts = c.stride ? static_cast<UINT>(c.verts.size() / c.stride) : 0;
        HRESULT hr = E_FAIL;
        auto settleNow = [&]() {
            dev->EndScene();
            const HRESULT sh = dev->StretchRect(rt, nullptr, resolved, nullptr, D3DTEXF_NONE);
            if (FAILED(sh) && SUCCEEDED(settleHr))
                settleHr = sh;
            dev->BeginScene();
        };
        const auto z = c.rs.find(D3DRS_ZENABLE);
        if (settle && nverts && c.prims && c.prim == D3DPT_TRIANGLELIST && (everyTriangle || (z != c.rs.end() && z->second)))
            for (UINT at = 0; at < c.prims; ++at)
            {
                hr = c.idx.empty() ? dev->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, c.verts.data() + static_cast<size_t>(at) * 3 * c.stride, c.stride)
                                   : dev->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, nverts, 1, c.idx.data() + static_cast<size_t>(at) * 3,
                                                                 D3DFMT_INDEX16, c.verts.data(), c.stride);
                if (FAILED(hr))
                    break;
                settleNow();
            }
        else if (nverts && c.prims)
        {
            hr = c.idx.empty() ? dev->DrawPrimitiveUP(static_cast<D3DPRIMITIVETYPE>(c.prim), c.prims, c.verts.data(), c.stride)
                               : dev->DrawIndexedPrimitiveUP(static_cast<D3DPRIMITIVETYPE>(c.prim), 0, nverts, c.prims, c.idx.data(),
                                                             D3DFMT_INDEX16, c.verts.data(), c.stride);
            if (settle)
                settleNow();
        }
        SUCCEEDED(hr) ? ++out.drawn : ++out.failed;
    }
    dev->EndScene();
    ok = SUCCEEDED(dev->StretchRect(rt, nullptr, resolved, nullptr, D3DTEXF_NONE)) &&
         SUCCEEDED(dev->GetRenderTargetData(resolved, sys));
    if (ok)
    {
        D3DLOCKED_RECT lr;
        if (SUCCEEDED(sys->LockRect(&lr, nullptr, D3DLOCK_READONLY)))
        {
            out.w = target.w, out.h = target.h;
            out.bgra.resize(static_cast<size_t>(target.w) * target.h);
            for (int y = 0; y < target.h; ++y)
                memcpy(&out.bgra[static_cast<size_t>(y) * target.w], static_cast<u8*>(lr.pBits) + static_cast<size_t>(y) * lr.Pitch,
                       static_cast<size_t>(target.w) * 4);
            sys->UnlockRect();
        }
        else
            ok = false;
    }
    if (ok && FAILED(settleHr)) // (a settle that failed: the picture would not repeat, refused)
    {
        ok = false;
        char b[80];
        sprintf_s(b, "the settle's resolve failed (0x%08lX)", static_cast<unsigned long>(settleHr));
        out.error = b;
    }
    else if (!ok)
        out.error = "read-back failed";
    for (auto& u : byContent)
        Rel(u.second);
    Rel(rt), Rel(ds), Rel(resolved), Rel(sys), Rel(dev), Rel(d3d);
    return ok;
}
} // namespace

// (the frames' writer and reader: framestore.cpp)
} // namespace classic
