// FLvibed - the silent engine (engine.h; TEST ONLY). The native bench's way E (audit 326_): the bench starts the chosen install's
// own Freelancer.exe and owns its loop; this file is the game-side half (probe E0, audit 330_; the docked engine E1, 332_). It runs
// only in a process started with FLVIBED_ENGINE=1 and FLVIBED_TEST=1 and FLVIBED_BACKGROUND=1 and the bench's process id in
// FLVIBED_ENGINE_PARENT; nothing here runs, allocates, hooks or opens a file in a player's game (every entry returns at On()).
//  - Hidden: the focus guard (focus.cpp) never shows a top-level window of the process (engine::HidesWindow).
//  - Held: before each run of the game's frame timer (exe::FrameTimer, the start of every frame of the main loop) the engine
//    waits while the bench holds it and runs one frame per step it asks for; the time step is `fixeddt`'s (the controller host).
//    While held the main thread looks at its message queue (Windows marks a thread that stops doing so "not responding") and
//    serves both debug channels. The wait sleeps on two events (no polling): the bench's process (it ended: the engine ends) and
//    the bench's wake event (Local\FLvibedEngineWake_<engine pid>, set by the bench after it writes a command); at most 50 ms
//    pass between two looks at the queue. Each time the engine comes to rest at the hold with no step left it sets the idle
//    event (Local\FLvibedEngineIdle_<engine pid>, auto-reset): the bench waits on it instead of reading a state mid-frame.
//    The first hold turns the one virtual clock on (core\host\clockhost.h, audit 331_): FLvibed's and the game modules' wall-clock
//    reads then advance 1/60 s a frame, so timers count frames as in the game at 1x however fast the bench steps.
//    `stepped` counts the stepped frames that have ENDED (counted at the next frame timer), and the state's `idle=1` says the
//    reply was made at rest at the hold: a state read with idle=1 sees whole frames only (E0's verifier saw a read race the
//    last step: +2 / +4 frames after 3 steps). The idle event is only a wake: a step's reply names its `target` (the stepped
//    count once every step asked has ended) and the bench's step ends on `engine rest` idle=1 with stepped >= target, so a wake
//    from an earlier arrival (a step sent while the engine still ran unheld: E1's verifier, finding F1) ends nothing. The
//    counting is engine_hold.h (pure, tested).
//  - Bound to the bench: when the bench's process ends, the engine ends itself (a hidden game nobody owns must not stay).
//  - Sizes: `engine size <w> <h>` calls the game's own SetupScreen (exe::SetupScreen) with a windowed request of that size;
//    the game clamps a windowed request larger than the desktop (GetDesktopWindow + GetWindowRect inside SetupScreen), so during
//    that one call Freelancer.exe's GetWindowRect of the desktop answers at least the requested size.
//  - The draw-call tap: the device's draw calls (IDirect3DDevice8 DrawPrimitive, DrawIndexedPrimitive, DrawPrimitiveUP,
//    DrawIndexedPrimitiveUP), each with its primitive, count, texture of stage 0, vertex shader (FVF), the projection in effect
//    (its _22: the UI camera's is the cot of its vertical half angle), the frame's phase (before, inside or after exe::UiRender)
//    and which module called it; per frame (a frame timer run to the next), the last whole frame kept for `engine tap`. The
//    game's interface draws are issued inside exe::UiRender by RP8.dll (docs\game\engine.md "The silent engine"). Its two
//    call lists are allocated at Start (E0's verifier: 0.35 MB of static buffers sat in every player's image).
//  - The models: a detour on the mesh holder's loader (exe::MeshLoad 0x59EC80) records which model file each holder loaded and
//    the order of the first asks (the session's material and texture libraries are one per game, keyed by name: audit 328_),
//    so the bench's native drawer (tools\bench\classic\) builds a control's art from the install's own file.
//  - The report (`engine report <file>`, a bare name in EXE\): per frame the frame's number, the stamp its run began at (the
//    real performance counter, the stamp the UI trace's F lines carry: core\game\uitrace.h) and its draw calls, delta coded;
//    every model load. Format: tools\bench\README.md "The engine's report".
//  - Route 1's world (plan 3 R1-2; tools\bench\world.cpp, started only by tools\bench\engine\world.ps1): `engine render off|on`
//    (FLVIBED_ENGINE_RENDER=0 from the start) answers the device's draws, clears and presents with S_OK unforwarded - the real
//    device stays, so `render on` draws the next frame again; FLVIBED_WORLD_DIR names the world's folder, where the game's registry
//    write calls are recorded instead of made; `engine world` reports both. The scene shot (tools\bench\world.cpp `flbench scene`):
//    `engine plate on|off` leaves the interface's draws and FLvibed's out of the picture (the game's scene alone), `engine shot
//    <name.pix>` writes the next presented frame's back buffer into the world's folder (after it, `engine size` is refused: a readback
//    leaves later Resets refused on HD Edition's dxwrapper).
#include "all.h"

#include "clock.h"
#include "clockhost.h"
#include "engine.h"
#include "engine_hold.h"

#include <map>
#include <new>
#include <vector>

namespace engine
{
static bool ReadOn()
{
    char v[8] = {};
    return TestSwitch() && focus::BackgroundTestStart() && GetEnvironmentVariableA("FLVIBED_ENGINE", v, sizeof(v)) &&
           v[0] == '1' && v[1] == 0;
}

bool On()
{
    static const bool on = ReadOn();
    return on;
}

bool HidesWindow(HWND h)
{
    if (!On() || !h)
        return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    return pid == GetCurrentProcessId() && !(GetWindowLongA(h, GWL_STYLE) & WS_CHILD);
}

// ------------------------------------------------------------------ the bench's process and its events
static HANDLE g_bench = nullptr;
static HANDLE g_wake = nullptr; // set by the bench after it writes a command: the hold looks at once
static HANDLE g_idle = nullptr; // set by the engine each time it comes to rest at the hold with no step left

static void EndWithoutBench(const char* why)
{
    Log("engine: %s - the engine ends itself", why);
    TerminateProcess(GetCurrentProcess(), 0xBE0C);
}

// `wait` ms at most (0 = a look): returns when the bench's process lives on (the wait ran out or the bench woke the engine)
static void WatchBench(DWORD wait)
{
    if (!g_bench)
        return;
    HANDLE hs[2] = {g_bench, g_wake};
    if (WaitForMultipleObjects(g_wake ? 2 : 1, hs, FALSE, wait) == WAIT_OBJECT_0)
        EndWithoutBench("the bench's process ended");
}

// ------------------------------------------------------------------ the desktop-size lift (Freelancer.exe's GetWindowRect)
typedef BOOL(WINAPI* GetWindowRectFn)(HWND, RECT*);
static GetWindowRectFn g_getWindowRect = nullptr;
static bool g_sizing = false;
static int g_wantW = 0, g_wantH = 0;
static int g_lifts = 0;

static BOOL WINAPI GetWindowRectHook(HWND h, RECT* r)
{
    const BOOL ok = g_getWindowRect(h, r);
    if (ok && r && g_sizing && h == GetDesktopWindow())
    {
        if (r->right - r->left < g_wantW)
            r->right = r->left + g_wantW, ++g_lifts;
        if (r->bottom - r->top < g_wantH)
            r->bottom = r->top + g_wantH, ++g_lifts;
    }
    return ok;
}

// ------------------------------------------------------------------ the report file
static FILE* g_report = nullptr;
static std::string* g_repBuf = nullptr; // (allocated with the report)
static u32 g_reportFrames = 0;

static void RepAdd(const char* fmt, ...)
{
    if (!g_report || !g_repBuf)
        return;
    char line[600];
    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n > 0)
        g_repBuf->append(line, static_cast<size_t>(std::min<int>(n, static_cast<int>(sizeof(line)) - 1)));
}

static void RepFlush()
{
    if (g_report && g_repBuf && !g_repBuf->empty())
        fwrite(g_repBuf->data(), 1, g_repBuf->size(), g_report), g_repBuf->clear();
}

// ------------------------------------------------------------------ the models (exe::MeshLoad)
typedef bool(__thiscall* MeshLoadFn)(void*, const char*, const char*, char);
static MeshLoadFn g_meshLoad = nullptr;
static std::map<u32, std::string>* g_holders = nullptr; // holder -> "file|res2", the latest load at that address
static std::vector<std::string>* g_loads = nullptr;     // every model file asked for, first asks only, in order

// (no C++ object in a function with __try: the copy goes into a plain buffer)
static void CopyString(const char* s, char* out, size_t n)
{
    size_t i = 0;
    __try
    {
        for (; s && s[i] && i + 1 < n; ++i)
            out[i] = s[i];
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) // (a bad pointer only)
    {
        i = 0;
    }
    out[i] = 0;
}
static std::string SafeString(const char* s)
{
    char b[264];
    CopyString(s, b, sizeof(b));
    for (const char* p = b; *p; ++p) // (a caller that hands no file name: seen once at the start, bytes that are no path)
        if (static_cast<unsigned char>(*p) < 0x20 || static_cast<unsigned char>(*p) > 0x7E)
            return "?";
    return b;
}

static void NoteModel(void* holder, const char* file, const char* res2)
{
    if (!g_holders || !g_loads)
        return;
    const std::string f = SafeString(file), entry = f + "|" + SafeString(res2);
    const u32 h = static_cast<u32>(reinterpret_cast<uintptr_t>(holder));
    (*g_holders)[h] = entry;
    const bool first = !f.empty() && f != "?" && std::find(g_loads->begin(), g_loads->end(), f) == g_loads->end();
    if (first)
        g_loads->push_back(f);
    if (g_report)
    {
        if (first)
            RepAdd("l %s\n", f.c_str());
        RepAdd("h %lld %08X %s\n", flclock::CostTicks(), h, entry.c_str());
    }
}

static bool __fastcall MeshLoadHook(void* holder, void*, const char* file, const char* res2, char keep)
{
    const bool ok = g_meshLoad(holder, file, res2, keep);
    NoteModel(holder, file, res2);
    return ok;
}

// ------------------------------------------------------------------ the draw-call tap
namespace dev
{
constexpr int Release = 2, TestCooperativeLevel = 3, Present = 15, GetBackBuffer = 16, CreateImageSurface = 27, CopyRects = 28, Clear = 36,
              SetTransform = 37, GetViewport = 41, SetTexture = 61, DrawPrimitive = 70, DrawIndexedPrimitive = 71, DrawPrimitiveUP = 72, DrawIndexedPrimitiveUP = 73,
              SetVertexShader = 76;
constexpr int Surface_GetDesc = 8, Surface_LockRect = 9, Surface_UnlockRect = 10;
} // namespace dev

struct Call
{
    u8 kind;  // 0 DrawPrimitive, 1 DrawIndexedPrimitive, 2 DrawPrimitiveUP, 3 DrawIndexedPrimitiveUP
    u8 ui;    // the frame's phase: 0 before exe::UiRender, 1 inside it, 2 after it
    u8 prim;  // D3DPRIMITIVETYPE
    u8 caller; // index into g_callers
    u32 count; // primitives
    u32 tex0;  // the texture of stage 0 (its address: equal = the same texture)
    u32 shader; // the vertex shader handle (an FVF code in D3D8)
    float proj22; // the projection in effect (SetTransform D3DTS_PROJECTION): its _22, the camera's cot(half angle)
};
constexpr int kMaxCalls = 8192;
static Call* g_cur = nullptr; // the frame's calls so far; g_last: the last whole frame's; g_prev: the report's last written frame's
static Call* g_last = nullptr; // (the three allocated at Start)
static Call* g_prev = nullptr;
static int g_curN = 0, g_lastN = 0, g_prevN = 0, g_curDropped = 0, g_lastDropped = 0;
static u32 g_tex0 = 0, g_shader = 0;
static float g_proj22 = 0;
static int g_uiDepth = 0;
static bool g_uiDone = false; // this frame's exe::UiRender has returned
static u32 g_tappedFrames = 0;
// the modules that call (by image base), named on first sight
static uintptr_t g_callerBase[32];
static char g_callerName[32][32];
static bool g_callerOwn[32] = {}; // an FLvibed module ("FLvibed*" by its file name; the clean plate leaves its draws out)
static int g_callers = 0;

static u8 CallerOf(const void* ret)
{
    HMODULE m = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       static_cast<LPCSTR>(ret), &m);
    const uintptr_t base = reinterpret_cast<uintptr_t>(m);
    for (int i = 0; i < g_callers; ++i)
        if (g_callerBase[i] == base)
            return static_cast<u8>(i);
    if (g_callers >= 32)
        return 31;
    g_callerBase[g_callers] = base;
    char path[MAX_PATH] = {};
    if (!m || !GetModuleFileNameA(m, path, MAX_PATH))
        strcpy_s(path, "?");
    const char* name = strrchr(path, '\\') ? strrchr(path, '\\') + 1 : path;
    strncpy_s(g_callerName[g_callers], name, _TRUNCATE);
    g_callerOwn[g_callers] = _strnicmp(name, "FLvibed", 7) == 0;
    return static_cast<u8>(g_callers++);
}

// The clean plate (route 1's scene shot, `engine plate on|off`; tools\bench\world.cpp `flbench scene`): the game's space or room
// scene alone. While on, every draw of the interface's phase (inside exe::UiRender, where RP8.dll draws every control, the space HUD,
// its brackets and the cursor, and after it) and every draw an FLvibed module issues (HUD 2, the subtitles, the controller's layer
// under the HUD, in any phase) is answered S_OK unforwarded, as the render switch does; so are the clears of those phases. The game's
// frame runs as ever (the HUD's state, the facts HUD 2 reads): only those draws are left out of the picture. Three more kinds of the
// interface's draws come before the pass (seen in the first scene shots, SaveG004, 9 Dec 2026: `engine tap`, `engine report`): the
// target indicators' batches (the contacts' brackets, the lead crosses, the off-screen arrows: RP8.dll, pre-transformed screen
// vertices, FVF 0x1C4 - XYZRHW, the one position kind no 3D object of the scene was seen drawn with; and the contacts' corner ticks:
// RP8.dll, untextured lines under a flat (orthographic) projection, which no 3D object of the scene was seen drawn with), draws under the UI camera's
// projection (the one the game's own draws use inside the pass, learnt there: _11 and _22 equal), and the panels' 3D views (the
// player-ship view of HD Edition's HudStatus: docs\game\rendering.md "HD Edition's interface plugins"), drawn into a viewport smaller
// than the screen (exe::ScreenW / ScreenH). Each kind is counted (`engine plate`): a scene that loses a part of itself to one of them
// shows it there.
static bool g_plate = false;
static u32 g_platedClears = 0;
static u32 g_platedBy[6] = {}; // the interface's phase, FLvibed's, the UI camera's projection, a part of the screen's viewport, screen
                               // vertices, a flat projection
static float g_proj11 = 0, g_uiProj11 = 0, g_uiProj22 = 0;
static bool g_uiProjKnown = false, g_projFlat = false;

static int PlateReason(void* d, u8 ui, u8 who)
{
    if (ui != 0)
        return 0;
    if (g_callerOwn[who])
        return 1;
    if (g_uiProjKnown && g_proj11 == g_uiProj11 && g_proj22 == g_uiProj22)
        return 2;
    struct
    {
        DWORD x, y, w, h;
        float minZ, maxZ;
    } vp = {};
    typedef HRESULT(WINAPI * GetViewportFn)(void*, void*);
    if (exe::ScreenW.ok() && exe::ScreenH.ok() &&
        SUCCEEDED(reinterpret_cast<GetViewportFn>((*static_cast<void***>(d))[dev::GetViewport])(d, &vp)) &&
        (vp.x || vp.y || static_cast<int>(vp.w) < Mem<int>(exe::ScreenW) || static_cast<int>(vp.h) < Mem<int>(exe::ScreenH)))
        return 3;
    if ((g_shader & 0x00E) == 0x004) // D3DFVF_POSITION_MASK: D3DFVF_XYZRHW (a vertex shader handle with these bits is an FVF code)
        return 4;
    if (g_projFlat)
        return 5;
    return -1;
}

// The draw recorded for the tap; true when the plate leaves it out
static bool Record(void* d, u8 kind, u32 prim, u32 count, const void* ret)
{
    const u8 ui = g_uiDepth > 0 ? 1 : g_uiDone ? 2 : 0;
    const u8 who = CallerOf(ret);
    const int why = g_plate ? PlateReason(d, ui, who) : -1;
    const bool plated = why >= 0;
    if (!g_cur || g_curN >= kMaxCalls)
        ++g_curDropped;
    else
    {
        Call& c = g_cur[g_curN++];
        c.kind = kind;
        c.ui = ui;
        c.prim = static_cast<u8>(prim);
        c.caller = who;
        c.count = count;
        c.tex0 = g_tex0;
        c.shader = g_shader;
        c.proj22 = g_proj22;
    }
    if (plated)
        ++g_platedBy[why];
    return plated;
}

typedef HRESULT(WINAPI* SetTransformFn)(void*, u32, const float*);
static SetTransformFn g_setTransform = nullptr;
static HRESULT WINAPI SetTransformHook(void* d, u32 state, const float* m)
{
    if (state == 3 && m) // D3DTS_PROJECTION
    {
        g_proj11 = m[0], g_proj22 = m[5];
        g_projFlat = m[11] == 0.0f && m[15] == 1.0f; // an orthographic projection (_34 0, _44 1)
        // the UI camera's: the game's own inside the interface pass (not FLvibed's), a perspective one (a flat one has _22 ~ 0)
        if (g_uiDepth > 0 && m[5] > 0.01f && !g_callerOwn[CallerOf(_ReturnAddress())])
            g_uiProj11 = m[0], g_uiProj22 = m[5], g_uiProjKnown = true;
    }
    return g_setTransform(d, state, m);
}
typedef HRESULT(WINAPI* SetTextureFn)(void*, DWORD, void*);
typedef HRESULT(WINAPI* SetVertexShaderFn)(void*, DWORD);
typedef HRESULT(WINAPI* DrawPrimitiveFn)(void*, u32, UINT, UINT);
typedef HRESULT(WINAPI* DrawIndexedPrimitiveFn)(void*, u32, UINT, UINT, UINT, UINT);
typedef HRESULT(WINAPI* DrawPrimitiveUPFn)(void*, u32, UINT, const void*, UINT);
typedef HRESULT(WINAPI* DrawIndexedPrimitiveUPFn)(void*, u32, UINT, UINT, UINT, const void*, u32, const void*, UINT);
static SetTextureFn g_setTexture = nullptr;
static SetVertexShaderFn g_setVertexShader = nullptr;
static DrawPrimitiveFn g_drawPrimitive = nullptr;
static DrawIndexedPrimitiveFn g_drawIndexed = nullptr;
static DrawPrimitiveUPFn g_drawUP = nullptr;
static DrawIndexedPrimitiveUPFn g_drawIndexedUP = nullptr;

static HRESULT WINAPI SetTextureHook(void* d, DWORD stage, void* tex)
{
    if (stage == 0)
        g_tex0 = static_cast<u32>(reinterpret_cast<uintptr_t>(tex));
    return g_setTexture(d, stage, tex);
}
static HRESULT WINAPI SetVertexShaderHook(void* d, DWORD handle)
{
    g_shader = handle;
    return g_setVertexShader(d, handle);
}
// The world's render switch (route 1, R1-2; `engine render off|on`, or FLVIBED_ENGINE_RENDER=0 at the start): off, the device's
// draws, clears and presents answer S_OK (D3D_OK) and do nothing (the draw-call tap still records each draw: the frame's work is the same
// up to the device). Not a null device: the device, its textures and buffers are the real chain's (created, filled, reset); only the
// drawing is left out. On again, the next frame is drawn and presented as ever (a picture when one is wanted).
static bool g_render = true;
static u32 g_skippedDraws = 0, g_skippedPresents = 0, g_skippedClears = 0;
// The null device (route 1's world, R1-3): FLVIBED_ENGINE_NULLDEV=1 with the render off from the start (read at Start): the router's
// CreateDevice gives core\host\nulldev.cpp's device, so no GPU work is done at all; `render on` is refused (nothing could be drawn).
static bool g_nullDevice = false;
bool NullDevice() { return On() && g_nullDevice; }
typedef HRESULT(WINAPI* PresentFn)(void*, const RECT*, const RECT*, HWND, const void*);
typedef HRESULT(WINAPI* ClearFn)(void*, DWORD, const void*, DWORD, DWORD, float, DWORD);
static PresentFn g_present = nullptr;
static ClearFn g_clear = nullptr;
// The scene shot (route 1, `engine shot <name.pix>`; tools\bench\world.cpp `flbench scene`): the next presented frame's back buffer,
// whole, written just before its Present into the world's folder as bare pixels (4 u32: 'FLVP', 1, width, height; then the rows top
// down, B G R A bytes, alpha 255) for the bench to write as PNG (no image encoder in the game's DLL). A system-memory copy and a
// lock, as core\game\render.cpp GrabRegion: on HD Edition's dxwrapper such a readback leaves every later device Reset refused
// (render.cpp ReadbackSafe, render_copy.h), so once a shot is taken `engine size` is refused in this world (a scene sizes first,
// then shoots, then ends the world).
static std::string* g_worldDir = nullptr; // the world's folder (FLVIBED_WORLD_DIR; the registry writes below are recorded there too)
static std::string* g_shotName = nullptr; // armed: the file to write at the next Present
static std::string* g_shotSaid = nullptr; // the last shot's answer
static bool g_shotTaken = false;
constexpr u32 kShotMagic = 0x50564C46; // "FLVP"
static std::string Shoot(void* d)
{
    void** vt = *static_cast<void***>(d);
    typedef HRESULT(WINAPI * TclFn)(void*);
    typedef HRESULT(WINAPI * GetBackBufferFn)(void*, UINT, UINT, void**);
    typedef HRESULT(WINAPI * GetDescFn)(void*, void*);
    typedef HRESULT(WINAPI * CreateImageSurfaceFn)(void*, UINT, UINT, u32, void**);
    typedef HRESULT(WINAPI * CopyRectsFn)(void*, void*, const RECT*, UINT, void*, const POINT*);
    typedef HRESULT(WINAPI * LockRectFn)(void*, void*, const RECT*, DWORD);
    typedef HRESULT(WINAPI * UnlockRectFn)(void*);
    typedef ULONG(WINAPI * ReleaseFn)(void*);
    auto release = [](void* o) { reinterpret_cast<ReleaseFn>((*static_cast<void***>(o))[dev::Release])(o); };
    if (FAILED(reinterpret_cast<TclFn>(vt[dev::TestCooperativeLevel])(d)))
        return "the device is not operational (lost or resetting)";
    void* bb = nullptr;
    if (FAILED(reinterpret_cast<GetBackBufferFn>(vt[dev::GetBackBuffer])(d, 0, 0, &bb)) || !bb)
        return "no back buffer";
    u32 desc[8] = {}; // D3DSURFACE_DESC (D3D8): Format, Type, Usage, Pool, Size, MultiSampleType, Width, Height
    reinterpret_cast<GetDescFn>((*static_cast<void***>(bb))[dev::Surface_GetDesc])(bb, desc);
    const int w = static_cast<int>(desc[6]), h = static_cast<int>(desc[7]);
    std::string why;
    void* sys = nullptr;
    if (desc[0] != 21 && desc[0] != 22) // A8R8G8B8, X8R8G8B8
        why = "the back buffer's format " + std::to_string(desc[0]) + " is not A8R8G8B8 / X8R8G8B8";
    else if (w < 1 || h < 1 || FAILED(reinterpret_cast<CreateImageSurfaceFn>(vt[dev::CreateImageSurface])(d, desc[6], desc[7], desc[0], &sys)) || !sys)
        why = "no system-memory surface of the back buffer's size";
    else
    {
        const RECT r = {0, 0, w, h};
        const POINT p = {0, 0};
        struct
        {
            int pitch;
            u8* bits;
        } lr = {};
        void** svt = *static_cast<void***>(sys);
        if (FAILED(reinterpret_cast<CopyRectsFn>(vt[dev::CopyRects])(d, bb, &r, 1u, sys, &p)))
            why = "CopyRects refused";
        else if (FAILED(reinterpret_cast<LockRectFn>(svt[dev::Surface_LockRect])(sys, &lr, nullptr, 0x10u /*READONLY*/)) || !lr.bits)
            why = "LockRect refused";
        else
        {
            const std::string path = *g_worldDir + "\\" + *g_shotName;
            FILE* f = nullptr;
            if (fopen_s(&f, path.c_str(), "wb") || !f)
                why = "cannot write " + path;
            else
            {
                const u32 head[4] = {kShotMagic, 1u, static_cast<u32>(w), static_cast<u32>(h)};
                bool ok = fwrite(head, sizeof(head), 1, f) == 1;
                std::vector<u32> row(static_cast<size_t>(w));
                for (int y = 0; ok && y < h; ++y)
                {
                    memcpy(row.data(), lr.bits + static_cast<size_t>(y) * lr.pitch, static_cast<size_t>(w) * 4);
                    for (u32& px : row)
                        px |= 0xFF000000u;
                    ok = fwrite(row.data(), 4, row.size(), f) == row.size();
                }
                ok = fclose(f) == 0 && ok;
                if (!ok)
                    why = "the write of " + path + " failed";
            }
            reinterpret_cast<UnlockRectFn>(svt[dev::Surface_UnlockRect])(sys);
        }
    }
    if (sys)
        release(sys);
    release(bb);
    g_shotTaken = true; // (a copy was asked of the device: its later Resets are not to be trusted, whatever came of it)
    char line[160];
    if (why.empty())
        sprintf_s(line, "engine shot: %s %dx%d written (frame %u, plate %s)", g_shotName->c_str(), w, h, g_tappedFrames, g_plate ? "on" : "off");
    return why.empty() ? std::string(line) : "engine shot: FAILED: " + why;
}

static HRESULT WINAPI PresentHook(void* d, const RECT* src, const RECT* dst, HWND wnd, const void* dirty)
{
    if (!g_render)
        return ++g_skippedPresents, S_OK;
    if (g_shotName && !g_shotName->empty() && g_shotSaid && g_worldDir)
    {
        *g_shotSaid = Shoot(d);
        Log("%s", g_shotSaid->c_str());
        g_shotName->clear();
    }
    return g_present(d, src, dst, wnd, dirty);
}
static HRESULT WINAPI ClearHook(void* d, DWORD n, const void* rects, DWORD flags, DWORD colour, float z, DWORD stencil)
{
    if (!g_render)
        return ++g_skippedClears, S_OK;
    if (g_plate && (g_uiDepth > 0 || g_uiDone))
        return ++g_platedClears, S_OK;
    return g_clear(d, n, rects, flags, colour, z, stencil);
}

static HRESULT WINAPI DrawPrimitiveHook(void* d, u32 prim, UINT start, UINT count)
{
    const bool plated = Record(d, 0, prim, count, _ReturnAddress());
    if (!g_render)
        return ++g_skippedDraws, S_OK;
    if (plated)
        return S_OK;
    return g_drawPrimitive(d, prim, start, count);
}
static HRESULT WINAPI DrawIndexedPrimitiveHook(void* d, u32 prim, UINT minIndex, UINT vertices, UINT start, UINT count)
{
    const bool plated = Record(d, 1, prim, count, _ReturnAddress());
    if (!g_render)
        return ++g_skippedDraws, S_OK;
    if (plated)
        return S_OK;
    return g_drawIndexed(d, prim, minIndex, vertices, start, count);
}
static HRESULT WINAPI DrawPrimitiveUPHook(void* d, u32 prim, UINT count, const void* data, UINT stride)
{
    const bool plated = Record(d, 2, prim, count, _ReturnAddress());
    if (!g_render)
        return ++g_skippedDraws, S_OK;
    if (plated)
        return S_OK;
    return g_drawUP(d, prim, count, data, stride);
}
static HRESULT WINAPI DrawIndexedPrimitiveUPHook(void* d, u32 prim, UINT minIndex, UINT vertices, UINT count,
                                                 const void* indices, u32 format, const void* data, UINT stride)
{
    const bool plated = Record(d, 3, prim, count, _ReturnAddress());
    if (!g_render)
        return ++g_skippedDraws, S_OK;
    if (plated)
        return S_OK;
    return g_drawIndexedUP(d, prim, minIndex, vertices, count, indices, format, data, stride);
}

// ------------------------------------------------------------------ the world's registry writes (route 1, R1-2)
// A world (FLVIBED_WORLD_DIR names its folder) never writes the registry: the write calls the install's modules import (advapi32
// RegSetValueEx, RegDeleteValue, RegDeleteKey, A and W; RegCreateKeyEx opens an existing key for reading and is refused for a new one)
// are answered here and each is recorded in <world folder>\registry_writes.txt instead. Single player writes none that we know of
// (docs\game\multiplayer.md "Registry": the first multiplayer session's): the record shows what a run asked.
static u32 g_regWrites = 0, g_regPatched = 0;
static void RegNote(const char* what, const char* name)
{
    ++g_regWrites;
    if (!g_worldDir)
        return;
    FILE* f = nullptr;
    if (!fopen_s(&f, (*g_worldDir + "\\registry_writes.txt").c_str(), "ab") && f)
    {
        char n[200];
        CopyString(name, n, sizeof(n));
        fprintf(f, "%s %s\n", what, n);
        fclose(f);
    }
}
static std::string Narrow(const wchar_t* w)
{
    std::string s;
    for (int i = 0; w && w[i] && i < 190; ++i)
        s += w[i] < 0x80 ? static_cast<char>(w[i]) : '?';
    return s;
}
static LSTATUS WINAPI RegSetValueExAHook(HKEY, LPCSTR name, DWORD, DWORD, const BYTE*, DWORD)
{
    return RegNote("set", name ? name : "(default)"), ERROR_SUCCESS;
}
static LSTATUS WINAPI RegSetValueExWHook(HKEY, LPCWSTR name, DWORD, DWORD, const BYTE*, DWORD)
{
    return RegNote("set", name ? Narrow(name).c_str() : "(default)"), ERROR_SUCCESS;
}
static LSTATUS WINAPI RegDeleteValueAHook(HKEY, LPCSTR name) { return RegNote("delete-value", name ? name : ""), ERROR_SUCCESS; }
static LSTATUS WINAPI RegDeleteValueWHook(HKEY, LPCWSTR name) { return RegNote("delete-value", Narrow(name).c_str()), ERROR_SUCCESS; }
static LSTATUS WINAPI RegDeleteKeyAHook(HKEY, LPCSTR sub) { return RegNote("delete-key", sub ? sub : ""), ERROR_SUCCESS; }
static LSTATUS WINAPI RegDeleteKeyWHook(HKEY, LPCWSTR sub) { return RegNote("delete-key", Narrow(sub).c_str()), ERROR_SUCCESS; }
static LSTATUS WINAPI RegCreateKeyExAHook(HKEY k, LPCSTR sub, DWORD, LPSTR, DWORD, REGSAM sam, const LPSECURITY_ATTRIBUTES, PHKEY out,
                                          LPDWORD disp)
{
    const LSTATUS r = RegOpenKeyExA(k, sub, 0, KEY_READ | (sam & (KEY_WOW64_32KEY | KEY_WOW64_64KEY)), out);
    if (r == ERROR_SUCCESS && disp)
        *disp = REG_OPENED_EXISTING_KEY;
    if (r != ERROR_SUCCESS)
        RegNote("create-key (refused)", sub ? sub : "");
    return r == ERROR_SUCCESS ? r : ERROR_ACCESS_DENIED;
}
static LSTATUS WINAPI RegCreateKeyExWHook(HKEY k, LPCWSTR sub, DWORD, LPWSTR, DWORD, REGSAM sam, const LPSECURITY_ATTRIBUTES, PHKEY out,
                                          LPDWORD disp)
{
    const LSTATUS r = RegOpenKeyExW(k, sub, 0, KEY_READ | (sam & (KEY_WOW64_32KEY | KEY_WOW64_64KEY)), out);
    if (r == ERROR_SUCCESS && disp)
        *disp = REG_OPENED_EXISTING_KEY;
    if (r != ERROR_SUCCESS)
        RegNote("create-key (refused)", Narrow(sub).c_str());
    return r == ERROR_SUCCESS ? r : ERROR_ACCESS_DENIED;
}

// Every module whose file lies under the install's folder (the EXE folder's parent: EXE\ and DLLS\bin\), FLvibed's own excepted:
// its registry write imports answered by the hooks above. Run at the start and at each hold's first rest (Server.dll and Content.dll
// come later).
static void PatchRegistry()
{
    if (!g_worldDir)
        return;
    struct Import
    {
        const char* name;
        void* hook;
    };
    static const Import list[] = {
        {"RegSetValueExA", reinterpret_cast<void*>(RegSetValueExAHook)},   {"RegSetValueExW", reinterpret_cast<void*>(RegSetValueExWHook)},
        {"RegDeleteValueA", reinterpret_cast<void*>(RegDeleteValueAHook)}, {"RegDeleteValueW", reinterpret_cast<void*>(RegDeleteValueWHook)},
        {"RegDeleteKeyA", reinterpret_cast<void*>(RegDeleteKeyAHook)},     {"RegDeleteKeyW", reinterpret_cast<void*>(RegDeleteKeyWHook)},
        {"RegCreateKeyExA", reinterpret_cast<void*>(RegCreateKeyExAHook)}, {"RegCreateKeyExW", reinterpret_cast<void*>(RegCreateKeyExWHook)},
    };
    char exe[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    char* slash = strrchr(exe, '\\');
    if (!slash)
        return;
    *slash = 0;
    char* up = strrchr(exe, '\\'); // the install's folder: EXE\'s parent
    if (!up)
        return;
    const size_t rootLen = static_cast<size_t>(up - exe) + 1;
    const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap == INVALID_HANDLE_VALUE)
        return;
    hk::Owner own(router::CoreOwner());
    MODULEENTRY32 e = {};
    e.dwSize = sizeof(e);
    for (BOOL ok = Module32First(snap, &e); ok; ok = Module32Next(snap, &e))
    {
        const char* file = strrchr(e.szExePath, '\\');
        if (!file || strlen(e.szExePath) <= rootLen || _strnicmp(e.szExePath, exe, rootLen) != 0 || _strnicmp(file + 1, "FLvibed", 7) == 0)
            continue;
        for (const Import& i : list)
            for (const char* dll : {"advapi32.dll", "api-ms-win-core-registry-l1-1-0.dll"}) // (the names match case-blind)
            {
                void** slot = hk::ImportSlot(e.hModule, dll, i.name);
                if (slot && *slot != i.hook && hk::PatchImport(e.hModule, dll, i.name, i.hook))
                    ++g_regPatched;
            }
    }
    CloseHandle(snap);
}

template <class F> static void Tap(void** vt, int slot, void* hook, F& orig)
{
    if (vt[slot] == hook)
        return;
    if (void* o = hk::PatchVtable(vt, slot, hook))
        orig = reinterpret_cast<F>(o);
}

void Start()
{
    if (!On())
        return;
    char v[16] = {};
    const DWORD pid = GetEnvironmentVariableA("FLVIBED_ENGINE_PARENT", v, sizeof(v)) ? strtoul(v, nullptr, 10) : 0;
    g_bench = pid ? OpenProcess(SYNCHRONIZE, FALSE, pid) : nullptr;
    if (!g_bench)
        EndWithoutBench("no bench process (FLVIBED_ENGINE_PARENT names none that runs)");
    char name[64];
    sprintf_s(name, "Local\\FLvibedEngineWake_%lu", GetCurrentProcessId());
    g_wake = CreateEventA(nullptr, FALSE, FALSE, name);
    sprintf_s(name, "Local\\FLvibedEngineIdle_%lu", GetCurrentProcessId());
    g_idle = CreateEventA(nullptr, FALSE, FALSE, name);
    g_cur = new (std::nothrow) Call[kMaxCalls];
    g_last = new (std::nothrow) Call[kMaxCalls];
    g_prev = new (std::nothrow) Call[kMaxCalls];
    g_holders = new (std::nothrow) std::map<u32, std::string>();
    g_loads = new (std::nothrow) std::vector<std::string>();
    if (!g_cur || !g_last || !g_prev || !g_holders || !g_loads || !g_wake || !g_idle)
        EndWithoutBench("no memory or events for the engine");
    hk::Owner own(router::CoreOwner());
    g_getWindowRect = reinterpret_cast<GetWindowRectFn>(
        hk::PatchImport(GetModuleHandleA(nullptr), "user32.dll", "GetWindowRect", reinterpret_cast<void*>(GetWindowRectHook)));
    if (exe::MeshLoad.ok()) // (push -1; push imm32: 7 whole bytes, the signature's first two instructions)
        g_meshLoad = reinterpret_cast<MeshLoadFn>(hk::Detour(exe::MeshLoad, reinterpret_cast<void*>(MeshLoadHook), 7, "the engine's model files"));
    // the world (route 1): its folder (registry writes recorded there, never made), its render switch at the start
    char wd[MAX_PATH] = {};
    if (GetEnvironmentVariableA("FLVIBED_WORLD_DIR", wd, sizeof(wd)) && wd[0])
    {
        g_worldDir = new (std::nothrow) std::string(wd);
        g_shotName = new (std::nothrow) std::string();
        g_shotSaid = new (std::nothrow) std::string("engine shot: none taken");
    }
    if (GetEnvironmentVariableA("FLVIBED_ENGINE_RENDER", v, sizeof(v)) && v[0] == '0')
        g_render = false;
    g_nullDevice = !g_render && GetEnvironmentVariableA("FLVIBED_ENGINE_NULLDEV", v, sizeof(v)) && v[0] == '1' && v[1] == 0;
    PatchRegistry();
    Log("engine: silent engine for the bench (process %lu): windows never shown, frames held on request; desktop-size lift %s; "
        "model files %s; render %s; device %s; world folder %s (registry write imports answered: %u)",
        pid, g_getWindowRect ? "in place" : "NOT in place (sizes above the desktop are clamped)",
        g_meshLoad ? "recorded" : "NOT recorded (no MeshLoad: the bench draws no art natively)", g_render ? "on" : "OFF (no draws, clears, presents)",
        g_nullDevice ? "NULL (core\\host\\nulldev.cpp: no GPU work)" : "the install's", g_worldDir ? g_worldDir->c_str() : "none", g_regPatched);
}

void DeviceCreated(void** vt)
{
    if (!On() || !vt)
        return;
    hk::Owner own(router::CoreOwner());
    Tap(vt, dev::SetTransform, reinterpret_cast<void*>(SetTransformHook), g_setTransform);
    Tap(vt, dev::SetTexture, reinterpret_cast<void*>(SetTextureHook), g_setTexture);
    Tap(vt, dev::SetVertexShader, reinterpret_cast<void*>(SetVertexShaderHook), g_setVertexShader);
    Tap(vt, dev::DrawPrimitive, reinterpret_cast<void*>(DrawPrimitiveHook), g_drawPrimitive);
    Tap(vt, dev::DrawIndexedPrimitive, reinterpret_cast<void*>(DrawIndexedPrimitiveHook), g_drawIndexed);
    Tap(vt, dev::DrawPrimitiveUP, reinterpret_cast<void*>(DrawPrimitiveUPHook), g_drawUP);
    Tap(vt, dev::DrawIndexedPrimitiveUP, reinterpret_cast<void*>(DrawIndexedPrimitiveUPHook), g_drawIndexedUP);
    // (Present and Clear once per vtable: a second device of the same class finds the subtitles' Present over ours in the slot, and
    // wrapping it again would make the two call each other)
    static void** s_switchVt = nullptr;
    if (vt != s_switchVt)
    {
        s_switchVt = vt;
        Tap(vt, dev::Present, reinterpret_cast<void*>(PresentHook), g_present);
        Tap(vt, dev::Clear, reinterpret_cast<void*>(ClearHook), g_clear);
    }
    Log("engine: draw-call tap %s (device vtable %p), render switch %s",
        g_setTransform && g_setTexture && g_setVertexShader && g_drawPrimitive && g_drawIndexed && g_drawUP && g_drawIndexedUP ? "in place"
                                                                                                             : "INCOMPLETE",
        vt, g_present && g_clear ? "in place" : "INCOMPLETE");
}

void UiPass(bool begin)
{
    if (!On())
        return;
    g_uiDepth += begin ? 1 : -1;
    if (!begin && g_uiDepth == 0)
        g_uiDone = true;
}

// ------------------------------------------------------------------ the hold
static enginehold::Hold g_h;         // the hold's counting (engine_hold.h): held, at rest, steps left, frames, stepped
static u32 g_holds = 0, g_holdPolls = 0;
static long long g_runQpc = 0;       // the stamp the frame running now began at (its hold released)
static int g_callersWritten = 0;

// One ended frame in the report: E <frame> <stamp its run began at> <calls> <dropped>, then the frame's calls against the last
// written frame's: `D =` (the same list), or `D <n> <changed>` and one `d <index> ...` line a call that differs from the call at that
// index before (or is new); a module first seen as a caller first gets its `c` line.
static void ReportFrame()
{
    while (g_callersWritten < g_callers)
        RepAdd("c %d %s\n", g_callersWritten, g_callerName[g_callersWritten]), ++g_callersWritten;
    RepAdd("E %u %lld %d %d\n", g_h.frames, g_runQpc, g_lastN, g_lastDropped);
    const bool first = g_reportFrames == 0;
    int changed = 0;
    for (int i = 0; i < g_lastN; ++i)
        changed += first || i >= g_prevN || memcmp(&g_last[i], &g_prev[i], sizeof(Call)) != 0;
    if (!changed && g_lastN == g_prevN)
        RepAdd("D =\n");
    else
    {
        RepAdd("D %d %d\n", g_lastN, changed);
        for (int i = 0; i < g_lastN; ++i)
            if (first || i >= g_prevN || memcmp(&g_last[i], &g_prev[i], sizeof(Call)) != 0)
            {
                const Call& c = g_last[i];
                RepAdd("d %d %u %u %u %u %08X %08X %.4f %u\n", i, c.kind, c.ui, c.prim, c.count, c.tex0, c.shader, c.proj22, c.caller);
            }
    }
    memcpy(g_prev, g_last, sizeof(Call) * g_lastN);
    g_prevN = g_lastN;
    ++g_reportFrames;
    if (g_repBuf && g_repBuf->size() > (1u << 20))
        RepFlush();
}

static void EndFrame()
{
    if (!g_cur || !g_last)
        return;
    memcpy(g_last, g_cur, sizeof(Call) * g_curN);
    g_lastN = g_curN, g_lastDropped = g_curDropped;
    g_curN = 0, g_curDropped = 0;
    g_uiDone = false;
    ++g_tappedFrames;
    if (g_report)
        ReportFrame();
}

// The rewind's point (core\host\rewind.cpp, route 1 R1-3): what it leaves as it is - the hold's counting (the bench's step targets go
// on across a restore) and the stamp of the running frame (wall clock).
static __declspec(noinline) void RewindPoint()
{
    const rewind::Keep keeps[] = {{&g_h, sizeof(g_h)}, {&g_holds, sizeof(g_holds)}, {&g_holdPolls, sizeof(g_holdPolls)}, {&g_runQpc, sizeof(g_runQpc)}};
    rewind::Point(keeps, static_cast<int>(sizeof(keeps) / sizeof(keeps[0])));
}

void BeforeFrameTimer(void (*pollCommands)())
{
    if (!On())
        return;
    WatchBench(0);
    EndFrame(); // a frame timer run = the previous frame's end
    if (g_h.Arrive())
    {
        ++g_holds;
        g_h.atRest = true;
        SetEvent(g_idle); // at rest: the bench looks (its step ends only when `engine rest` says its target is reached)
        while (g_h.Resting())
        {
            MSG m;
            PeekMessageA(&m, nullptr, 0, 0, PM_NOREMOVE); // the thread answers Windows: never "not responding" while held
            ++g_holdPolls;
            if (pollCommands)
                pollCommands();
            cmd::Poll(cmd::ChannelOf(router::kSubtitles));
            if (rewind::Pending()) // (R1-3: the same place each time; a restore comes back out of this call as its snapshot did)
                RewindPoint();
            if (g_h.Resting())
                WatchBench(50); // until the bench writes a command (its wake event), 50 ms at most between two looks
        }
    }
    g_h.Leave();
    g_runQpc = flclock::CostTicks();
}

// ------------------------------------------------------------------ the verb
static void BackBuffer(int& w, int& h, HRESULT& coop)
{
    w = h = 0;
    coop = E_FAIL;
    void* d = router::D3DDevice();
    if (!d)
        return;
    void** vt = *static_cast<void***>(d);
    coop = reinterpret_cast<HRESULT(WINAPI*)(void*)>(vt[dev::TestCooperativeLevel])(d);
    void* surf = nullptr;
    if (FAILED(reinterpret_cast<HRESULT(WINAPI*)(void*, UINT, u32, void**)>(vt[dev::GetBackBuffer])(d, 0, 0, &surf)) || !surf)
        return;
    u32 desc[8] = {}; // D3DSURFACE_DESC (D3D8): Format, Type, Usage, Pool, Size, MultiSampleType, Width, Height
    void** svt = *static_cast<void***>(surf);
    if (SUCCEEDED(reinterpret_cast<HRESULT(WINAPI*)(void*, void*)>(svt[dev::Surface_GetDesc])(surf, desc)))
        w = static_cast<int>(desc[6]), h = static_cast<int>(desc[7]);
    reinterpret_cast<ULONG(WINAPI*)(void*)>(svt[dev::Release])(surf);
}

static void StateReply(std::string& o)
{
    char line[512];
    HWND w = exe::MainHwnd.ok() ? Mem<HWND>(exe::MainHwnd) : nullptr;
    RECT wr = {};
    if (w)
        GetWindowRect(w, &wr);
    int bw = 0, bh = 0;
    HRESULT coop = E_FAIL;
    BackBuffer(bw, bh, coop);
    sprintf_s(line,
              "engine on=1 held=%d idle=%d steps_left=%d frames=%u stepped=%u target=%u holds=%u hold_polls=%u report=%u\n"
              "time dt=%.9f raw=%.9f sum=%.9f\n"
              "screen %dx%d backbuffer %dx%d cooperative 0x%08X\n"
              "window %p visible=%d rect=%ld,%ld,%ld,%ld foreground=%d\n",
              g_h.hold, g_h.Whole(), g_h.steps, g_h.frames, g_h.stepped, g_h.Target(), g_holds, g_holdPolls, g_report ? g_reportFrames : 0,
              Mem<double>(exe::FrameDt), Mem<double>(exe::FrameDtRaw), Mem<double>(exe::FrameDtAccum), Mem<int>(exe::ScreenW),
              Mem<int>(exe::ScreenH), bw, bh, static_cast<u32>(coop), w, w ? IsWindowVisible(w) : 0, wr.left, wr.top, wr.right,
              wr.bottom, w && GetForegroundWindow() == w);
    o += line;
    // the game's loads so far (Content.dll loaded: core\host\events.cpp): the bench's park sees its load begun by its count
    sprintf_s(line, "game loads=%u\n", events::GameLoads());
    o += line;
}

static void TapReply(std::string& o, int list, size_t room)
{
    int kinds[4] = {}, prims = 0;
    // groups: the frame's phase (before / inside / after exe::UiRender), the calling module, the camera (projection _22)
    struct Group
    {
        u8 phase, caller;
        float proj22;
        int calls, prims, textures;
        u32 tex[64];
    };
    std::vector<Group> groups;
    for (int i = 0; g_last && i < g_lastN; ++i)
    {
        const Call& c = g_last[i];
        ++kinds[c.kind & 3];
        prims += c.count;
        size_t g = 0;
        while (g < groups.size() && !(groups[g].phase == c.ui && groups[g].caller == c.caller && fabsf(groups[g].proj22 - c.proj22) < 1e-4f))
            ++g;
        if (g == groups.size())
        {
            if (groups.size() == 64)
                continue;
            groups.push_back({c.ui, c.caller, c.proj22, 0, 0, 0, {}});
        }
        Group& gr = groups[g];
        ++gr.calls, gr.prims += c.count;
        if (gr.textures < 64 && std::find(gr.tex, gr.tex + gr.textures, c.tex0) == gr.tex + gr.textures)
            gr.tex[gr.textures++] = c.tex0;
    }
    char line[512];
    sprintf_s(line, "tap frame=%u calls=%d dropped=%d prims=%d (DP %d, DIP %d, DPUP %d, DIPUP %d) groups=%zu\n", g_tappedFrames,
              g_lastN, g_lastDropped, prims, kinds[0], kinds[1], kinds[2], kinds[3], groups.size());
    o += line;
    static const char* const kPhase[] = {"before-ui", "in-ui", "after-ui"};
    for (const Group& gr : groups)
    {
        sprintf_s(line, "group %s by=%s proj22=%.4f calls=%d prims=%d textures=%d\n", kPhase[gr.phase % 3], g_callerName[gr.caller & 31],
                  gr.proj22, gr.calls, gr.prims, gr.textures);
        o += line;
    }
    static const char* const kKind[] = {"DP", "DIP", "DPUP", "DIPUP"};
    for (int i = 0; g_last && i < g_lastN && i < list && o.size() + 128 < room; ++i)
    {
        const Call& c = g_last[i];
        sprintf_s(line, "%d %s %s prim=%u n=%u tex=%08X fvf=%08X proj22=%.4f by=%s\n", i, kKind[c.kind & 3], kPhase[c.ui % 3],
                  c.prim, c.count, c.tex0, c.shader, c.proj22, g_callerName[c.caller & 31]);
        o += line;
    }
}

static bool SetSize(int w, int h, std::string& o)
{
    typedef bool(__cdecl * SetupScreenFn)(HWND, const u8*, u8*);
    HWND wnd = exe::MainHwnd.ok() ? Mem<HWND>(exe::MainHwnd) : nullptr;
    if (!wnd || !exe::SetupScreen.ok() || !exe::DisplaySettings.ok())
    {
        o += "engine size: refused (no window, SetupScreen or display settings symbol)\n";
        return false;
    }
    u8* applied = &Mem<u8>(exe::DisplaySettings);
    u8 req[0x28]; // DisplaySettings: +8 width, +0xC height, +0x25 fullscreen
    memcpy(req, applied, sizeof(req));
    memcpy(req + 8, &w, 4);
    memcpy(req + 0xC, &h, 4);
    req[0x25] = 0;
    g_sizing = true, g_wantW = w, g_wantH = h;
    const int liftsBefore = g_lifts;
    const bool ok = reinterpret_cast<SetupScreenFn>(exe::SetupScreen.get())(wnd, req, applied);
    g_sizing = false;
    char line[256];
    sprintf_s(line, "engine size %dx%d: SetupScreen %s, desktop lifted %d time(s)\n", w, h, ok ? "ok" : "FAILED",
              g_lifts - liftsBefore);
    o += line;
    Log("engine: size %dx%d -> SetupScreen %s, render %dx%d", w, h, ok ? "ok" : "FAILED", Mem<int>(exe::ScreenW),
        Mem<int>(exe::ScreenH));
    return ok;
}

// `engine threads`: the process's threads (route 1's rewind needs to know who runs beside the main thread): each one's id, where
// it started (module+offset of its Win32 start address, ntdll's ThreadQuerySetWin32StartAddress), its CPU time so far (a thread
// whose time grows between two looks at rest is a live writer), the calling thread marked.
static void ThreadsReply(std::string& o, size_t room)
{
    typedef LONG(NTAPI * QueryThreadFn)(HANDLE, int, void*, ULONG, ULONG*);
    const auto query = reinterpret_cast<QueryThreadFn>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationThread"));
    const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE || !query)
    {
        o += "engine threads: no thread list\n";
        if (snap != INVALID_HANDLE_VALUE)
            CloseHandle(snap);
        return;
    }
    THREADENTRY32 t = {};
    t.dwSize = sizeof(t);
    int n = 0;
    std::string rows;
    for (BOOL ok = Thread32First(snap, &t); ok; ok = Thread32Next(snap, &t))
    {
        if (t.th32OwnerProcessID != GetCurrentProcessId())
            continue;
        ++n;
        char where[MAX_PATH + 32] = "?";
        double cpuMs = -1;
        if (HANDLE h = OpenThread(THREAD_QUERY_INFORMATION, FALSE, t.th32ThreadID))
        {
            void* start = nullptr;
            HMODULE m = nullptr;
            if (query(h, 9 /* ThreadQuerySetWin32StartAddress */, &start, sizeof(start), nullptr) == 0 && start &&
                GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                   static_cast<LPCSTR>(start), &m) &&
                m)
            {
                char path[MAX_PATH] = {};
                GetModuleFileNameA(m, path, MAX_PATH);
                const char* name = strrchr(path, '\\');
                sprintf_s(where, "%s+0x%X", name ? name + 1 : path,
                          static_cast<unsigned>(reinterpret_cast<uintptr_t>(start) - reinterpret_cast<uintptr_t>(m)));
            }
            else if (start)
                sprintf_s(where, "%p (no module)", start);
            FILETIME c, e, k, u;
            if (GetThreadTimes(h, &c, &e, &k, &u))
                cpuMs = ((static_cast<unsigned long long>(k.dwHighDateTime) << 32 | k.dwLowDateTime) +
                         (static_cast<unsigned long long>(u.dwHighDateTime) << 32 | u.dwLowDateTime)) /
                        1e4;
            CloseHandle(h);
        }
        char line[MAX_PATH + 96];
        sprintf_s(line, "thread %lu start=%s cpu_ms=%.1f%s\n", t.th32ThreadID, where, cpuMs,
                  t.th32ThreadID == GetCurrentThreadId() ? " (main: the hold)" : "");
        if (rows.size() + strlen(line) + 64 < room)
            rows += line;
    }
    CloseHandle(snap);
    char head[64];
    sprintf_s(head, "engine threads %d\n", n);
    o += head + rows;
}

// `engine report <file>` (a bare name in EXE\; only at rest at the hold, so its first frame is whole) | `engine report stop`
static void ReportVerb(const char* a, std::string& o)
{
    while (*a == ' ')
        ++a;
    if (!strncmp(a, "stop", 4))
    {
        if (!g_report)
        {
            o = "engine report: off\n";
            return;
        }
        RepFlush();
        fclose(g_report);
        g_report = nullptr;
        char line[96];
        sprintf_s(line, "engine report: stopped after %u frames\n", g_reportFrames);
        o = line;
        delete g_repBuf, g_repBuf = nullptr;
        return;
    }
    const std::string name(a);
    if (name.empty() || name.find_first_of("\\/: ") != std::string::npos || !g_holders || !g_loads)
    {
        o = "engine report: <file name in EXE\\> | stop\n";
        return;
    }
    if (g_report)
    {
        o = "engine report: already on (stop first)\n";
        return;
    }
    if (!g_h.Whole())
    {
        o = "engine report: refused (only at rest at the hold, so its first frame is whole: hold, then wait for `engine rest` idle=1)\n";
        return;
    }
    const std::string path = DllDir() + name;
    if (fopen_s(&g_report, path.c_str(), "wb") || !g_report)
    {
        g_report = nullptr;
        o = "engine report: cannot write " + path + "\n";
        return;
    }
    g_repBuf = new (std::nothrow) std::string();
    if (!g_repBuf)
    {
        fclose(g_report), g_report = nullptr;
        o = "engine report: no memory\n";
        return;
    }
    g_reportFrames = 0, g_prevN = 0, g_callersWritten = 0;
    RepAdd("engine-report 1 qpcfreq=%lld screen=%dx%d\n", flclock::CostTicksPerSec(), Mem<int>(exe::ScreenW), Mem<int>(exe::ScreenH));
    for (const std::string& f : *g_loads)
        RepAdd("l %s\n", f.c_str());
    for (const auto& h : *g_holders)
        RepAdd("h 0 %08X %s\n", h.first, h.second.c_str());
    o = "engine report: on, " + path + "\n";
}

void Command(const char* args, char* reply, size_t len)
{
    std::string o;
    if (!args)
        args = "";
    while (*args == ' ')
        ++args;
    if (!On())
        o = "engine: not a silent engine (FLVIBED_ENGINE=1 on a background test start)\n";
    else if (!strncmp(args, "hold", 4))
    {
        g_h.OnHold(), o = "engine: held (at rest from the next frame timer: `engine rest` idle=1)\n";
        PatchRegistry(); // (a world: the modules loaded since the start)
        // the one clock (audit 331_): from the first hold every wall-clock read of FLvibed and of the game's modules is the
        // virtual clock, one 1/60 s step a frame (clockhost::Frame opens each frame timer run, after this hold)
        if (!clockhost::On())
            o += clockhost::Start(1.0 / 60, true, "engine") ? "engine: the virtual clock on (1/60 s a frame, the game's imports too)\n"
                                                             : "engine: the virtual clock REFUSED (frames keep wall-clock timers)\n";
    }
    else if (!strncmp(args, "run", 3))
        g_h.OnRun(), o = "engine: running\n";
    else if (!strncmp(args, "render", 6) || !strncmp(args, "world", 5))
    {
        const char* a = args + (args[0] == 'r' ? 6 : 5);
        while (*a == ' ')
            ++a;
        if (args[0] == 'r' && !strncmp(a, "off", 3))
            g_render = false;
        else if (args[0] == 'r' && !strncmp(a, "on", 2) && g_nullDevice)
            o = "engine render on: refused (the null device draws nothing: start the world with render=1 for a picture)\n";
        else if (args[0] == 'r' && !strncmp(a, "on", 2))
            g_render = true;
        PatchRegistry(); // (modules loaded since: Server.dll, Content.dll)
        char line[400];
        sprintf_s(line,
                  "engine world render=%s device=%s skipped draws=%u clears=%u presents=%u folder=%s registry_imports=%u registry_writes=%u "
                  "frames=%u stepped=%u\n",
                  g_render ? "on" : "off", g_nullDevice ? "null" : "real", g_skippedDraws, g_skippedClears, g_skippedPresents,
                  g_worldDir ? g_worldDir->c_str() : "none", g_regPatched, g_regWrites, g_h.frames, g_h.stepped);
        o += line;
        if (g_nullDevice)
            nulldev::Report(o);
    }
    else if (!strncmp(args, "step", 4))
    {
        if (!g_h.OnStep(args[4] == ' ' ? atoi(args + 5) : 1))
            o = "engine step: refused (hold first; 1..100000 frames)\n";
        else
        {
            char line[128];
            sprintf_s(line, "engine: %d frame(s) to run, stepped=%u target=%u\n", g_h.steps, g_h.stepped, g_h.Target());
            o = line;
        }
    }
    else if (!strncmp(args, "rest", 4) && (args[4] == 0 || args[4] == ' ')) // the step's end test (engine_hold.h Done): cheap, no device call
    {
        char line[128];
        sprintf_s(line, "rest held=%d idle=%d stepped=%u target=%u frames=%u\n", g_h.hold, g_h.Whole(), g_h.stepped, g_h.Target(),
                  g_h.frames);
        o = line;
    }
    else if (!strncmp(args, "size ", 5))
    {
        int w = 0, h = 0;
        if (sscanf_s(args + 5, "%d %d", &w, &h) != 2 || w < 320 || h < 240 || w > 16384 || h > 16384)
            o = "engine size: <w> <h>, 320x240 .. 16384x16384\n";
        else if (g_shotTaken)
            o = "engine size: refused (a shot was read back from this device: on HD Edition's dxwrapper every later Reset fails; size "
                "before the first shot, or start the world again)\n";
        else
            SetSize(w, h, o);
    }
    else if (!strncmp(args, "plate", 5) && (args[5] == 0 || args[5] == ' ')) // the clean plate (route 1's scene shot): g_plate above
    {
        const char* a = args + 5;
        while (*a == ' ')
            ++a;
        if (!g_worldDir)
            o = "engine plate: refused (a route 1 world only: FLVIBED_WORLD_DIR)\n";
        else
        {
            if (!strcmp(a, "on") || !strcmp(a, "off"))
                g_plate = a[1] == 'n';
            else if (*a)
                o = "engine plate: on | off\n";
            if (o.empty())
            {
                char line[512];
                sprintf_s(line,
                          "engine plate %s: left out so far: draws of the interface's phase %u, FLvibed's %u, under the UI camera's "
                          "projection %u (%s), into a part of the screen %u (%s), of screen vertices %u, under a flat projection %u; clears %u\n",
                          g_plate ? "on" : "off", g_platedBy[0], g_platedBy[1], g_platedBy[2], g_uiProjKnown ? "learnt" : "NOT learnt yet",
                          g_platedBy[3], exe::ScreenW.ok() && exe::ScreenH.ok() ? "the screen's size read" : "NO screen size symbol: not left out",
                          g_platedBy[4], g_platedBy[5], g_platedClears);
                o = line;
            }
        }
    }
    else if (!strncmp(args, "shot", 4) && (args[4] == 0 || args[4] == ' ')) // the scene shot: Shoot above
    {
        const char* a = args + 4;
        while (*a == ' ')
            ++a;
        const size_t n = strlen(a);
        bool name = n >= 5 && n <= 64 && !_stricmp(a + n - 4, ".pix");
        for (size_t i = 0; name && i < n; ++i)
            name = isalnum(static_cast<unsigned char>(a[i])) || a[i] == '_' || a[i] == '-' || a[i] == '.';
        if (!g_worldDir || !g_shotName || !g_shotSaid)
            o = "engine shot: refused (a route 1 world only: FLVIBED_WORLD_DIR)\n";
        else if (!*a)
            o = (g_shotName->empty() ? *g_shotSaid : "engine shot: armed (" + *g_shotName + ")") + "\n";
        else if (!name)
            o = "engine shot: <name.pix> (a bare file name, written in the world's folder at the next Present)\n";
        else if (!g_render || g_nullDevice)
            o = "engine shot: refused (the render is off or the device is the null one: nothing is drawn)\n";
        else
            *g_shotName = a, *g_shotSaid = "engine shot: armed (" + *g_shotName + ")", o = *g_shotSaid + ": the next presented frame\n";
    }
    else if (!strncmp(args, "tap", 3))
        TapReply(o, args[3] == ' ' ? atoi(args + 4) : 0, len);
    else if (!strncmp(args, "report", 6))
        ReportVerb(args + 6, o);
    else if (!strncmp(args, "threads", 7))
        ThreadsReply(o, len);
    else if (!strncmp(args, "snap", 4) || !strncmp(args, "restore", 7) || !strncmp(args, "hash", 4))
    {
        // route 1's rewind (R1-3, TEST ONLY): only in a world (its folder named), only held at rest
        const rewind::Op op = args[0] == 's' ? rewind::kSnap : args[0] == 'r' ? rewind::kRestore : strstr(args, "cmp") ? rewind::kHashCmp : rewind::kHashRef;
        if (!g_worldDir)
            o = "engine rewind: refused (a route 1 world only: FLVIBED_WORLD_DIR)\n";
        else if (!g_h.Whole())
            o = "engine rewind: refused (only held at rest: hold, then wait for `engine rest` idle=1)\n";
        else
            rewind::Ask(op, o);
    }
    else if (!strncmp(args, "rewind", 6))
        rewind::Status(o);
    else if (args[0] && strncmp(args, "state", 5) != 0)
        o = "engine: hold | run | step [n] | rest | size <w> <h> | tap [list] | report <file> | report stop | render [on|off] | world | plate [on|off] | "
            "shot [<name.pix>] | "
            "threads | snap | restore | hash ref|cmp | rewind | state\n";
    if (On() && (o.empty() || !strncmp(args, "size", 4) || !strncmp(args, "state", 5)))
        StateReply(o);
    strncpy_s(reply, len, o.c_str(), _TRUNCATE);
}
} // namespace engine
