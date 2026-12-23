// FLvibed - the depth probe (TEST ONLY; depthprobe.h): the debug verb `depthprobe`, reached through the debug channel (which exists only
// with the test switch, core\common.h TestSwitch) and refusing without it. Nothing is hooked, drawn or logged until `depthprobe on`.
// The question (build\package\centre_rnd\phase2\navline_rnd\depth_rnd\README.md section 3, game-check 1): the space cameras clear the
// depth after the world and before the HUD while option 10 is on (0x51B275..0x51B288), yet the 18 Nov prototype saw ships cut its ring at
// the under-HUD point. The probe draws, depth-tested (ZENABLE 1, LESSEQUAL, ZWRITE 0), opaque quads in the world behind the player's
// target, at two points:
//   (b) "world": on the return of the world pass exe::WorldPass (0x51C200; core's hook, coreframe::OnWorldDone), before the HUD's
//       depth clear;
//   (a) "under": at exe::UiRender's entry (coreframe::OnRenderUnderHud), FLvibed's under-HUD point.
// With both armed each gets one half of the screen picture (world: the quads' left halves, green far / yellow front; under: the right
// halves, magenta far / cyan front), so neither overdraws the other's cut. The far quad stands `behind` metres beyond the target's
// surface on the camera's ray, 1.6x the target's radius across (onto open sky round it); the front quad, a quarter of that, halfway to
// the target (a control: never cut). `full` adds a screen-filling blue quad at a fixed view depth (the viewport test of the clear).
// Both points build z from the same camera and projection: the ones read at (b) this frame (else the current camera at (a)).
//
//   depthprobe on [world|under|both]   arm (default both)
//   depthprobe off                      draw nothing
//   depthprobe behind <m>               the far quad's distance beyond the target's surface (default 1000)
//   depthprobe z cam|inf|dev            z from the camera's near / far (default), an infinite far, or the device's PROJECTION read at (b)
//   depthprobe front on|off             the front control quad (default on)
//   depthprobe full <m> [world|under] | full off   the full-screen quad at view depth <m> (default under)
//   depthprobe clears <frames>          tap the device's Clear for that many frames; `depthprobe clears` lists the records
//   depthprobe state                    the last readings at each point (also the reply to every other form)
#include "depthprobe.h"

#include "flexe.h"
#include "hook.h"
#include "log.h"
#include "game/coreframe.h"
#include "game/debugverbs.h"
#include "game/fl.h"
#include "game/hostcalls.h"
#include "game/render_state.h"

#include <sstream>

namespace depthprobe
{
namespace
{
namespace dev
{
constexpr int Release = 2, Surface_GetDesc = 8, GetBackBuffer = 16, GetDepthStencilSurface = 33, Clear = 36, GetTransform = 38,
              SetViewport = 40, GetViewport = 41, SetRenderState = 50, GetRenderState = 51, SetTexture = 61, SetTextureStageState = 63, DrawPrimitiveUP = 72, SetVertexShader = 76,
              SetPixelShader = 88;
}

struct Viewport
{
    u32 x, y, w, h;
    float minZ, maxZ;
};

// One point's readings (the last armed frame it ran).
struct Reading
{
    u32 frame = 0, runs = 0, third = 0; // (third: the chase / turret / rear cameras' world pass, 0 the cockpit's or the under-HUD point)
    int option10 = -2;
    bool cam = false, target = false, drawn = false, fault = false;
    float camNear = 0, camFar = 0;
    float P[16] = {}, V[16] = {};
    Viewport vp = {};
    u32 zenable = 0, zwrite = 0, zfunc = 0;
    u32 bbW = 0, bbH = 0, bbFmt = 0, bbMs = 0, zFmt = 0, zMs = 0, zW = 0, zH = 0;
    float zq = 0, zDepth = 0, tDist = 0, tRadius = 0; // the far quad's view depth and device depth, the target's distance, radius
};

struct ClearRec
{
    u32 frame, count, flags, color, stencil, ret;
    float z;
    long r[4];
    Viewport vp;
    char phase; // 'b' before the world pass's return this frame, 'm' between (b) and (a), 'a' after (a)
};

bool g_world = false, g_under = false, g_front = true;
float g_behind = 1000;
int g_zMode = 0; // 0 cam, 1 inf, 2 dev
float g_full = 0;
bool g_fullUnder = true;

// the frame's camera and projection terms, from (b) when it ran this frame
struct Frame
{
    u32 frame = 0;
    bool ok = false;
    fl::CameraView cam{};
    float p10 = 1, p14 = 0, minZ = 0, maxZ = 1;
} g_fr;

Reading g_b, g_a;
u32 g_bFrame = 0, g_aFrame = 0;

// the Clear tap
using ClearFn = HRESULT(WINAPI*)(void* d, u32 count, const long* rects, u32 flags, u32 color, float z, u32 stencil);
ClearFn g_clearOrig = nullptr;
void** g_clearVt = nullptr;
int g_clearLeft = 0;
ClearRec g_clears[96];
int g_clearCount = 0;
u32 g_clearSeen = 0;

void SetRS(void* d, u32 s, u32 v) { VCall<HRESULT>(d, dev::SetRenderState, s, v); }
void SetTSS(void* d, u32 st, u32 t, u32 v) { VCall<HRESULT>(d, dev::SetTextureStageState, st, t, v); }

bool ReadCam(uintptr_t cam, fl::CameraView& out, float& farPlane)
{
    __try
    {
        memcpy(out.rot, reinterpret_cast<const void*>(cam + 4), sizeof(out.rot));
        memcpy(out.pos, reinterpret_cast<const void*>(cam + 0x28), sizeof(out.pos));
        out.cx = Mem<float>(cam + 0x68), out.cy = Mem<float>(cam + 0x6C);
        out.sx = Mem<float>(cam + 0x78), out.sy = Mem<float>(cam + 0x7C);
        out.nearPlane = Mem<float>(cam + 0xA4);
        farPlane = Mem<float>(cam + 0xA8); // exe::CamSetClip stores near +0xA4, far +0xA8
        return true;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) // (a bad pointer only)
    {
        return false;
    }
}

// Every device reading of one point (no drawing).
void ReadDevice(void* d, Reading& r)
{
    VCall<HRESULT>(d, dev::GetTransform, 3u /*PROJECTION*/, static_cast<void*>(r.P));
    VCall<HRESULT>(d, dev::GetTransform, 2u /*VIEW*/, static_cast<void*>(r.V));
    VCall<HRESULT>(d, dev::GetViewport, static_cast<void*>(&r.vp));
    VCall<HRESULT>(d, dev::GetRenderState, 7u, &r.zenable);
    VCall<HRESULT>(d, dev::GetRenderState, 14u, &r.zwrite);
    VCall<HRESULT>(d, dev::GetRenderState, 23u, &r.zfunc);
    u32 desc[8] = {}; // D3DSURFACE_DESC (D3D8): Format, Type, Usage, Pool, Size, MultiSampleType, Width, Height
    void* s = nullptr;
    if (SUCCEEDED(VCall<HRESULT>(d, dev::GetBackBuffer, 0u, 0u, &s)) && s)
    {
        VCall<HRESULT>(s, dev::Surface_GetDesc, static_cast<void*>(desc));
        r.bbFmt = desc[0], r.bbMs = desc[5], r.bbW = desc[6], r.bbH = desc[7];
        VCall<ULONG>(s, dev::Release);
    }
    s = nullptr;
    if (SUCCEEDED(VCall<HRESULT>(d, dev::GetDepthStencilSurface, &s)) && s)
    {
        VCall<HRESULT>(s, dev::Surface_GetDesc, static_cast<void*>(desc));
        r.zFmt = desc[0], r.zMs = desc[5], r.zW = desc[6], r.zH = desc[7];
        VCall<ULONG>(s, dev::Release);
    }
    r.option10 = fl::GameOption(10);
}

struct Vtx
{
    float x, y, z, rhw;
    u32 col;
};
Vtx g_v[64];
int g_n = 0;

// A view-space rectangle at view depth zv (all four corners at one depth): x0..x1, y0..y1 in view units.
void Rect(const Frame& f, float x0, float x1, float y0, float y1, float zv, u32 col, float* depthOut = nullptr)
{
    if (g_n + 6 > 64 || !(zv > f.cam.nearPlane))
        return;
    float d = f.p10 + f.p14 / zv;
    d = d < 0 ? 0 : d > 1 ? 1 : d;
    const float z = f.minZ + d * (f.maxZ - f.minZ), rhw = 1 / zv;
    if (depthOut)
        *depthOut = z;
    auto at = [&](float vx, float vy) { return Vtx{f.cam.cx + f.cam.sx * (vx / zv), f.cam.cy + f.cam.sy * (vy / zv), z, rhw, col}; };
    const Vtx a = at(x0, y0), b = at(x1, y0), c = at(x1, y1), e = at(x0, y1);
    g_v[g_n++] = a, g_v[g_n++] = b, g_v[g_n++] = c, g_v[g_n++] = a, g_v[g_n++] = c, g_v[g_n++] = e;
}

// The point's quads into g_v; false: no target or behind the camera.
bool Build(const Frame& f, bool world, Reading& r)
{
    g_n = 0;
    const bool split = g_world && g_under; // each point its own half
    const bool full = g_full > 0 && (g_fullUnder ? !world : world);
    if (full)
    {
        const float zv = g_full, hw = 4 * zv * (f.cam.cx > 0 ? f.cam.cx : 2000) / fabsf(f.cam.sx), hh = 4 * zv * (f.cam.cy > 0 ? f.cam.cy : 2000) / fabsf(f.cam.sy);
        Rect(f, -hw, hw, -hh, hh, zv, 0xFF0000FFu);
    }
    fl::Kinematics t;
    float radius = 0;
    r.target = fl::TargetKinematics(t) && fl::TargetRadius(radius) && radius > 0;
    if (!r.target)
        return g_n > 0;
    const float dp[3] = {t.pos[0] - f.cam.pos[0], t.pos[1] - f.cam.pos[1], t.pos[2] - f.cam.pos[2]};
    float v[3];
    for (int i = 0; i < 3; ++i)
        v[i] = f.cam.rot[0 * 3 + i] * dp[0] + f.cam.rot[1 * 3 + i] * dp[1] + f.cam.rot[2 * 3 + i] * dp[2];
    v[2] = -v[2]; // view depth forward
    const float dist = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    r.tDist = dist, r.tRadius = radius;
    if (!(v[2] > f.cam.nearPlane) || dist < 1)
        return g_n > 0;
    auto quad = [&](float along, float half, u32 col, float* depth)
    {
        const float k = along / dist, cx = v[0] * k, cy = v[1] * k, zv = v[2] * k, h = half * along / dist;
        const float x0 = split && !world ? cx : cx - h, x1 = split && world ? cx : cx + h;
        Rect(f, x0, x1, cy - h, cy + h, zv, col, depth);
        return zv;
    };
    r.zq = quad(dist + radius + g_behind, 1.6f * radius, world ? 0xFF00FF00u : 0xFFFF00FFu, &r.zDepth);
    if (g_front && dist - radius > 2 * f.cam.nearPlane)
        quad(0.5f * (dist - radius), 0.4f * radius, world ? 0xFFFFFF00u : 0xFF00FFFFu, nullptr);
    return g_n > 0;
}

// The draw, the device's states kept and put back (render_state.h, and the two it does not keep), the viewport the whole
// back buffer with MinZ 0 / MaxZ 1 (z is mapped by hand through the world's own range)
void DrawNow(void* d, u32 bbW, u32 bbH)
{
    renderstate::Saved kept;
    if (!renderstate::Save(kept, d, renderstate::kStream0))
        return;
    u32 zFunc = 0, zBias = 0;
    if (FAILED(VCall<HRESULT>(d, dev::GetRenderState, 23u, &zFunc)) || FAILED(VCall<HRESULT>(d, dev::GetRenderState, 47u, &zBias)))
        return renderstate::Restore(kept);
    Viewport vp = {0, 0, bbW, bbH, 0.0f, 1.0f};
    VCall<HRESULT>(d, dev::SetViewport, static_cast<void*>(&vp));
    SetRS(d, 7, 1);    // ZENABLE
    SetRS(d, 23, 4);   // ZFUNC lessequal
    SetRS(d, 14, 0);   // ZWRITEENABLE off: the world's depth stays as it was
    SetRS(d, 47, 0);   // ZBIAS
    SetRS(d, 8, 3);    // FILLMODE solid
    SetRS(d, 15, 0);   // ALPHATESTENABLE
    SetRS(d, 27, 0);   // ALPHABLENDENABLE off: opaque pure colours
    SetRS(d, 22, 1);   // CULLMODE none
    SetRS(d, 28, 0);   // FOGENABLE
    SetRS(d, 29, 0);   // SPECULARENABLE
    SetRS(d, 52, 0);   // STENCILENABLE
    SetRS(d, 137, 0);  // LIGHTING
    SetRS(d, 152, 0);  // CLIPPLANEENABLE
    SetRS(d, 168, 0xF); // COLORWRITEENABLE
    VCall<HRESULT>(d, dev::SetPixelShader, 0u);
    VCall<HRESULT>(d, dev::SetVertexShader, 0x044u /*XYZRHW | DIFFUSE*/);
    VCall<HRESULT>(d, dev::SetTexture, 0u, static_cast<void*>(nullptr));
    SetTSS(d, 0, 1, 2); // COLOROP selectarg1
    SetTSS(d, 0, 2, 0); // COLORARG1 diffuse
    SetTSS(d, 0, 4, 2); // ALPHAOP selectarg1
    SetTSS(d, 0, 5, 0); // ALPHAARG1 diffuse
    SetTSS(d, 1, 1, 1); // stage 1 off
    SetTSS(d, 1, 4, 1);
    VCall<HRESULT>(d, dev::DrawPrimitiveUP, 4u /*TRIANGLELIST*/, static_cast<UINT>(g_n / 3), static_cast<const void*>(g_v),
                   static_cast<UINT>(sizeof(Vtx)));
    SetRS(d, 23, zFunc), SetRS(d, 47, zBias);
    renderstate::Restore(kept);
}

bool DrawGuarded(void* d, u32 bbW, u32 bbH)
{
    __try
    {
        DrawNow(d, bbW, bbH);
        return true;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) // (a bad pointer only)
    {
        return false;
    }
}

void Point(void* d, bool world, uintptr_t cam, u32 third)
{
    Reading& r = world ? g_b : g_a;
    r.frame = coreframe::g_frame, r.third = third, ++r.runs, r.drawn = false;
    ReadDevice(d, r);
    if (world || g_fr.frame != coreframe::g_frame || !g_fr.ok)
    {
        Frame f;
        f.frame = coreframe::g_frame;
        float farPlane = 0;
        f.ok = cam && ReadCam(cam, f.cam, farPlane) && f.cam.nearPlane > 0;
        r.cam = f.ok, r.camNear = f.cam.nearPlane, r.camFar = farPlane;
        const float n = f.cam.nearPlane;
        if (g_zMode == 2 && world)
            f.p10 = r.P[10], f.p14 = r.P[14];
        else if (g_zMode == 0 && farPlane > n)
            f.p10 = farPlane / (farPlane - n), f.p14 = -n * farPlane / (farPlane - n);
        else
            f.p10 = 1, f.p14 = -n;
        f.minZ = r.vp.minZ, f.maxZ = r.vp.maxZ;
        if (f.maxZ <= f.minZ)
            f.minZ = 0, f.maxZ = 1;
        g_fr = f;
    }
    else // (a) reuses (b)'s frame terms; its own camera read for the record
    {
        fl::CameraView c{};
        float farPlane = 0;
        r.cam = cam && ReadCam(cam, c, farPlane);
        r.camNear = c.nearPlane, r.camFar = farPlane;
    }
    if (!g_fr.ok || !(world ? g_world : g_under) || !r.bbW || !r.bbH)
        return;
    if (!Build(g_fr, world, r))
        return;
    if (!DrawGuarded(d, r.bbW, r.bbH))
    {
        r.fault = true, g_world = g_under = false;
        Log("depthprobe: a fault in the %s draw: disarmed", world ? "world" : "under-HUD");
        return;
    }
    r.drawn = true;
    if (r.runs == 1 || r.runs % 600 == 0)
        Log("depthprobe: %s frame %u third %u opt10 %d near %.9g far %.9g P10 %.9g (0x%08X) P14 %.9g (0x%08X) vp %u,%u %ux%u z %.3g..%.3g "
            "bb %ux%u zsurf fmt %u ms %u %ux%u Z %u/%u/%u target %.1f m r %.1f far quad zv %.1f depth %.9g",
            world ? "world" : "under", r.frame, r.third, r.option10, r.camNear, r.camFar, r.P[10], *reinterpret_cast<const u32*>(&r.P[10]),
            r.P[14], *reinterpret_cast<const u32*>(&r.P[14]), r.vp.x, r.vp.y, r.vp.w, r.vp.h, r.vp.minZ, r.vp.maxZ, r.bbW, r.bbH, r.zFmt, r.zMs,
            r.zW, r.zH, r.zenable, r.zwrite, r.zfunc, r.tDist, r.tRadius, r.zq, r.zDepth);
}

void* Device() { return hostcalls::g.GetD3DDevice ? hostcalls::g.GetD3DDevice() : nullptr; }

HRESULT WINAPI ClearHook(void* d, u32 count, const long* rects, u32 flags, u32 color, float z, u32 stencil)
{
    if (g_clearLeft > 0 && g_clearCount < static_cast<int>(sizeof(g_clears) / sizeof(g_clears[0])))
    {
        ClearRec& c = g_clears[g_clearCount++];
        c = ClearRec();
        c.frame = coreframe::g_frame, c.count = count, c.flags = flags, c.color = color, c.stencil = stencil, c.z = z;
        c.ret = reinterpret_cast<u32>(_ReturnAddress());
        if (count && rects)
            memcpy(c.r, rects, sizeof(c.r));
        VCall<HRESULT>(d, dev::GetViewport, static_cast<void*>(&c.vp));
        c.phase = g_bFrame != c.frame ? 'b' : g_aFrame != c.frame ? 'm' : 'a';
    }
    if (g_clearSeen != coreframe::g_frame)
        g_clearSeen = coreframe::g_frame, g_clearLeft = g_clearLeft > 0 ? g_clearLeft - 1 : 0;
    return g_clearOrig(d, count, rects, flags, color, z, stencil);
}

// (the world pass's return is core's hook: router.cpp WorldPassHook -> coreframe::OnWorldDone -> WorldDone below)
bool InstallWorld(std::string& why)
{
    if (!hostcalls::g.InstallWorldPass || !hostcalls::g.InstallWorldPass())
        return why = "the world pass's hook does not stand (the log says why)", false;
    return true;
}

bool InstallClear(std::string& why)
{
    void* d = Device();
    if (!d)
        return why = "no device", false;
    void** vt = *reinterpret_cast<void***>(d);
    if (g_clearVt == vt && vt[dev::Clear] == reinterpret_cast<void*>(&ClearHook))
        return true;
    void* o = hk::PatchVtable(vt, dev::Clear, reinterpret_cast<void*>(&ClearHook));
    if (!o)
        return why = "the device's Clear slot was not written", false;
    g_clearOrig = reinterpret_cast<ClearFn>(o), g_clearVt = vt;
    return true;
}

void Describe(std::ostringstream& o, const char* name, const Reading& r)
{
    char b[1024];
    sprintf_s(b,
              "%s: frame %u runs %u third %u drawn %d fault %d opt10 %d cam %d near %.9g far %.9g\n"
              "  P0 %.9g P5 %.9g P10 %.9g (0x%08X) P11 %.9g P14 %.9g (0x%08X) P15 %.9g; V identity %d\n"
              "  viewport %u,%u %ux%u z %.9g..%.9g; ZENABLE %u ZWRITE %u ZFUNC %u\n"
              "  back buffer %ux%u fmt %u ms %u; depth surface %ux%u fmt %u ms %u\n"
              "  target %d dist %.1f r %.1f; far quad view depth %.1f device z %.9g\n",
              name, r.frame, r.runs, r.third, r.drawn, r.fault, r.option10, r.cam, r.camNear, r.camFar, r.P[0], r.P[5], r.P[10],
              *reinterpret_cast<const u32*>(&r.P[10]), r.P[11], r.P[14], *reinterpret_cast<const u32*>(&r.P[14]), r.P[15],
              r.V[0] == 1 && r.V[5] == 1 && r.V[10] == 1 && r.V[15] == 1 && r.V[12] == 0 && r.V[13] == 0 && r.V[14] == 0, r.vp.x, r.vp.y, r.vp.w,
              r.vp.h, r.vp.minZ, r.vp.maxZ, r.zenable, r.zwrite, r.zfunc, r.bbW, r.bbH, r.bbFmt, r.bbMs, r.zW, r.zH, r.zFmt, r.zMs, r.target,
              r.tDist, r.tRadius, r.zq, r.zDepth);
    o << b;
}
} // namespace

void UnderHud(void* device)
{
    if (!g_world && !g_under)
        return;
    g_aFrame = coreframe::g_frame;
    if (device)
        Point(device, false, fl::CurrentCamera(), 0);
}

void WorldDone(void* camera, bool third)
{
    g_bFrame = coreframe::g_frame;
    if (void* d = (g_world || g_under) ? Device() : nullptr)
        Point(d, true, reinterpret_cast<uintptr_t>(camera), third ? 1 : 0);
}

void Stop()
{
    g_world = g_under = false, g_clearLeft = 0;
    if (g_clearVt)
    {
        const bool ok = hk::UnpatchVtable(g_clearVt, dev::Clear, reinterpret_cast<void*>(&ClearHook), reinterpret_cast<void*>(g_clearOrig));
        Log("depthprobe: the device's Clear %s", ok ? "restored" : "NOT restored (the slot no longer holds ours)");
        g_clearVt = nullptr, g_clearOrig = nullptr;
    }
}
} // namespace depthprobe

void debug::StopDepthProbe() { depthprobe::Stop(); }

// (at namespace scope: debugverbs.cpp declares it inside a function, as LeadsProbe)
std::string DepthProbe(std::istream& in)
{
    using namespace depthprobe;
    if (!TestSwitch())
        return "depthprobe: the test switch is off";
    std::string what, v, w;
    in >> what >> v >> w;
    std::string why;
    std::ostringstream o;
    if (what == "on")
    {
        if (!InstallWorld(why))
            return "depthprobe: " + why;
        g_world = v.empty() || v == "both" || v == "world";
        g_under = v.empty() || v == "both" || v == "under";
        g_b = Reading(), g_a = Reading();
        o << "depthprobe: armed world " << g_world << " under " << g_under << "\n";
    }
    else if (what == "off")
        g_world = g_under = false, o << "depthprobe: off\n";
    else if (what == "behind")
        g_behind = static_cast<float>(atof(v.c_str())), o << "depthprobe: behind " << g_behind << " m\n";
    else if (what == "z")
        g_zMode = v == "inf" ? 1 : v == "dev" ? 2 : 0, o << "depthprobe: z " << (g_zMode == 1 ? "inf" : g_zMode == 2 ? "dev" : "cam") << "\n";
    else if (what == "front")
        g_front = v != "off", o << "depthprobe: front " << g_front << "\n";
    else if (what == "full")
    {
        g_full = v == "off" ? 0 : static_cast<float>(atof(v.c_str()));
        g_fullUnder = w != "world";
        o << "depthprobe: full " << g_full << " m at " << (g_fullUnder ? "under" : "world") << "\n";
    }
    else if (what == "clears")
    {
        if (!v.empty())
        {
            if (!InstallClear(why))
                return "depthprobe: " + why;
            g_clearCount = 0, g_clearLeft = atoi(v.c_str());
            return "depthprobe: tapping Clear for " + v + " frames\n";
        }
        char b[256];
        for (int i = 0; i < g_clearCount; ++i)
        {
            const ClearRec& c = g_clears[i];
            sprintf_s(b, "clear frame %u phase %c flags 0x%X count %u rect %ld,%ld,%ld,%ld z %.9g color 0x%08X ret 0x%08X vp %u,%u %ux%u z %.3g..%.3g\n",
                      c.frame, c.phase, c.flags, c.count, c.r[0], c.r[1], c.r[2], c.r[3], c.z, c.color, c.ret, c.vp.x, c.vp.y, c.vp.w, c.vp.h,
                      c.vp.minZ, c.vp.maxZ);
            o << b;
        }
        o << "clears: " << g_clearCount << " records, " << g_clearLeft << " frames left\n";
        return o.str();
    }
    o << "depthprobe: world " << g_world << " under " << g_under << " behind " << g_behind << " z "
      << (g_zMode == 1 ? "inf" : g_zMode == 2 ? "dev" : "cam") << " front " << g_front << " full " << g_full << (g_fullUnder ? " under" : " world")
      << " frame " << coreframe::g_frame << "\n";
    Describe(o, "world (b)", g_b);
    Describe(o, "under (a)", g_a);
    return o.str();
}
