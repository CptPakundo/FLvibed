// FLvibed - the event router and the hooks the modules share (router.h).
#include "all.h"
#include "early.h"
#include "modules_rules.h"
#include "envblock.h"
#include "memstat.h"
#include "settings_bus.h"
#include "version.h"

extern "C" const SettingsBus* flv_settings_bus();

namespace router
{
static const Client* g_clients[kModules] = {};
static bool g_on[kModules] = {};
static int g_logChannels[kModules] = {-1, -1, -1};
static void LogSettingsCheck(); // (below: the first frame's check of the settings files)
static bool g_mouseHere = false; // a background test start without the controller: the virtual mouse is served from here

// ------------------------------------------------------------------ the table
// The order of every event, traced from the two hosts as they chained (the module split plan, private): the subtitles' detours went in
// first and each later detour chains in front, so at every shared site the controller ran outermost - first in whatever
// comes before the game's own call, last in whatever comes after it.
static constexpr int kFrameOrder[] = {kController, kSubtitles};
static constexpr int kAfterGameOrder[] = {kSubtitles, kController};
static constexpr int kModalOrder[] = {kController}; // the subtitles' frame never ran in a dialog's own loop
static constexpr int kDeviceLostOrder[] = {kController, kSubtitles};
static constexpr int kDeviceResetOrder[] = {kSubtitles, kController};
static constexpr int kCommOrder[] = {kController, kSubtitles};
static constexpr int kManeuverOrder[] = {kSubtitles, kController};
static constexpr int kCharacterOrder[] = {kSubtitles};
static constexpr int kMovieOrder[] = {kMovies, kSubtitles, kController}; // the picture first, as one module did it: the lines draw over it; the pad's skip
// The cursor pass (CursorUpdateHook): the controller's overlay, then under the cursor hide the subtitles, then the game: the
// subtitles draw over the controller's overlay, under the cursor.

template <size_t N, class F> static void Each(const int (&order)[N], F call)
{
    for (int m : order)
        if (const Client* c = g_clients[m])
            call(*c);
}

// A line every module's log had while each host hooked the same thing.
static void SayAll(const char* fmt, ...)
{
    char line[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    line[sizeof(line) - 1] = 0;
    for (int channel : g_logChannels)
        if (channel >= 0)
            LogTo(channel, line);
}

// ------------------------------------------------------------------ the frame
typedef void(__cdecl* FrameUpdateFn)(double dt);
static FrameUpdateFn g_origFrameUpdate = nullptr;

// Modal loops: some of the game's dialogs run their own loop (Freelancer.exe 0x4740F0 and its siblings around
// 0x473A00..0x474600: Sleep(10), the message pump, the UI update and render - 0x473DC4 UiRender, 0x473F35 CursorUpdate)
// and never return to the frame update until closed: the Multiplayer button's "LAN / INTERNET" prompt (verified 28 Oct
// 2026: the pad and the debug channel went silent there), the connection dialogs. A second CursorUpdate without a
// frame update in between is such a loop: the frame is served from there (commands, the virtual mouse, the logic's
// OnFrame) - only while no logic call is on the stack (a click from the logic is deferred to the frame's end, so this
// holds for the front end's buttons).
static u32 g_frameSerial = 0, g_cursorSerial = 0;
static bool g_modal = false;
static u32 g_modalFrames = 0;

static void ModalFrame()
{
    static LARGE_INTEGER freq{}, last{};
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (!freq.QuadPart)
        QueryPerformanceFrequency(&freq);
    const double dt = g_modal && last.QuadPart ? double(now.QuadPart - last.QuadPart) / double(freq.QuadPart) : 0.016;
    last = now;
    if (!g_modal)
    {
        g_modal = true;
        g_modalFrames = 0;
        bool waits = false;
        Each(kModalOrder, [&](const Client& c) { waits = waits || (c.logicOnStack && c.logicOnStack()); });
        Log("modal loop: the game runs a dialog's own loop - frames served from its render%s",
            waits ? " (a logic call is on the stack: commands and logic wait)" : "");
    }
    ++g_modalFrames;
    Each(kModalOrder, [&](const Client& c) {
        if (c.modalFrame)
            c.modalFrame(dt > 0.25 ? 0.25 : dt);
    });
}

static void GuardedMouseUpdate()
{
    __try
    {
        dimouse::Update();
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        g_mouseHere = false;
        Log("FATAL: exception 0x%08X in the virtual mouse; it stays off", GetExceptionCode());
    }
}

static void __cdecl FrameUpdateHook(double dt)
{
    ++g_frameSerial;
    if (g_modal)
    {
        g_modal = false;
        Log("modal loop: ended after %u frames", g_modalFrames);
    }
    Each(kFrameOrder, [&](const Client& c) {
        if (c.beforeGame)
            c.beforeGame(dt);
    });
    if (g_mouseHere)
        GuardedMouseUpdate();
    input::SoundFrame();
    g_origFrameUpdate(input::TakeCommandFrame() ? 0.0 : dt); // (a command under the NeuroNet pause: its answer on a frame with no time, input.cpp)
    Each(kAfterGameOrder, [&](const Client& c) {
        if (c.afterGame)
            c.afterGame(dt);
    });
    // every DLL is loaded at the first frame: FLUF loaded after FLvibed moves FLvibed's hooks to its handlers; again
    // when a hook saw FLUF as its caller (a FLUF hook made later)
    static bool adopted = false;
    if (!adopted || hk::AdoptPending())
    {
        if (!adopted)
        {
            crashlog::FirstFrame();
            char line[512];
            if (startclock::Line(line, sizeof(line), perf::Now()) > 0)
                Log("%s", line);
            if (memstat::Line(line, sizeof(line), "the first frame"))
                Log("%s", line);
            LogSettingsCheck();
        }
        const bool first = !adopted;
        adopted = true;
        hk::AdoptRestoreStyle("host");
        if (first)
            fixes::AllLoaded();
    }
    chosen::Frame();
}

// ------------------------------------------------------------------ the cursor pass
// Freelancer polls the mouse and draws its cursor here, last in the frame's UI rendering.
typedef void(__cdecl* CursorUpdateFn)();
static CursorUpdateFn g_origCursorUpdate = nullptr;
static bool g_cursorHidden = false;

// The pad screens hide the game's arrow while the pad cursor is "hidden" (the focus carries on without it). The game's own
// cursor-shown flag (exe::CursorShown, 0x6107DC) gates the draw half of CursorUpdate after its mouse poll: cleared around the
// game's call and put back, so nothing of the game's state changes.
void SetCursorHidden(bool on) { g_cursorHidden = on && exe::CursorShown.ok(); }

static void SubtitlesPass()
{
    if (const Client* c = g_clients[kSubtitles])
        if (c->cursorPass)
            c->cursorPass();
}

static void __cdecl CursorUpdateHook()
{
    if (g_cursorSerial == g_frameSerial && g_frameSerial && g_clients[kController])
        ModalFrame();
    g_cursorSerial = g_frameSerial;
    if (const Client* c = g_clients[kController])
    {
        if (c->cursorPass)
            c->cursorPass();
        dimouse::BackgroundCursor();
    }
    else if (g_mouseHere)
        dimouse::BackgroundCursor();
    if (g_cursorHidden && exe::CursorShown.ok())
    {
        const u8 shown = Mem<u8>(exe::CursorShown);
        Mem<u8>(exe::CursorShown) = 0;
        // Beside FLUF this hook wraps FLUF's handler, which draws an ImGui arrow for the game's current cursor and
        // ignores CursorShown: no current cursor for that call either (the game reads it only in the draw half the
        // flag skips), put back after unless the game set another meanwhile.
        const bool fluf = exe::CurrentCursor.ok() && hk::ModeOf(exe::CursorUpdate.get()) == hk::HookAtHandler;
        const u32 cursor = fluf ? Mem<u32>(exe::CurrentCursor) : 0;
        if (cursor)
            Mem<u32>(exe::CurrentCursor) = 0;
        SubtitlesPass();
        g_origCursorUpdate();
        if (cursor && !Mem<u32>(exe::CurrentCursor))
            Mem<u32>(exe::CurrentCursor) = cursor;
        Mem<u8>(exe::CursorShown) = shown;
    }
    else
    {
        SubtitlesPass();
        g_origCursorUpdate();
    }
}

// ------------------------------------------------------------------ the UI pass (exe::UiRender)
// Freelancer's UI pass: each state's frame calls it after its 3D scene; it draws every visible control (the space HUD too), then the
// cursor. Drawing first puts the drawing between the scene and the HUD.
typedef void(__cdecl* UiRenderFn)();
static UiRenderFn g_origUiRender = nullptr;

static void __cdecl UiRenderHook()
{
    uibtn::BeforeUiDraw(); // the game's Options page stays hidden under FLvibed's page
    if (exe::UiRenderSkip.ok())
        if (const Client* c = g_clients[kController])
            if (c->underHud)
                c->underHud();
    engine::UiPass(true); // the silent engine's tap: the draw calls from here to the end are the interface's
    faultwatch::UiPass(); // (TEST ONLY: a frame with an interface pass is not a load's)
    g_origUiRender();
    engine::UiPass(false);
}

// ------------------------------------------------------------------ the world pass's return (exe::WorldPass)
// The space cameras draw the world, then (the chase / turret / rear ones, while the game's HUD is on) clear the depth before
// their HUD camera's draw (docs\game\input.md "The world's depth buffer"): what is drawn depth-tested in the world goes on the
// pass's return. The game's pass runs first and whole; the module's event after it. Installed by the first that draws there
// (InstallWorldPass), never at the start.
typedef void(__fastcall* WorldPassFn)(void* camera, void* edx, int a, int b);
static WorldPassFn g_origWorldPass = nullptr;

static void __fastcall WorldPassHook(void* camera, void* edx, int a, int b)
{
    g_origWorldPass(camera, edx, a, b);
    if (const Client* c = g_clients[kController])
        if (c->worldDone)
            c->worldDone(camera, exe::WorldPassThirdCall.ok() && reinterpret_cast<uintptr_t>(_ReturnAddress()) == exe::WorldPassThirdCall.get() + 5);
}

bool InstallWorldPass()
{
    static bool asked = false; // (a refusal is logged once and stands for the session)
    if (!asked)
    {
        asked = true;
        hk::Owner own(CoreOwner());
        // WorldPass: mov eax,2020h (5 bytes)
        g_origWorldPass = reinterpret_cast<WorldPassFn>(hk::Detour(exe::WorldPass, reinterpret_cast<void*>(&WorldPassHook), 5, "drawing in the world (depth-tested)"));
    }
    return g_origWorldPass != nullptr;
}

// ------------------------------------------------------------------ the load's frame (exe::UiBatchClose at exe::LoadBracketCall)
// A load skips the UI pass, so nothing above runs in it. The game's frame 0x578F70 closes its batch with the scene still open: the one place that sees every
// load frame, called on every path. The thunk runs for every UI batch too, so only the load's call site counts. The game never waits: the drawing is the
// logic's, one guarded call, and a fault gives the native screen back for good. `before`: the same frame's start (exe::LoadFrame), before the game queues its
// own word: at the bracket that word is on its way to the screen already, so a load's first frame showed both (the maintainer's test, 21 Dec 2026).
typedef void(__cdecl* BatchCloseFn)();
static BatchCloseFn g_origBatchClose = nullptr;
typedef void(__fastcall* LoadFrameFn)(void* self, void* edx, float dt);
static LoadFrameFn g_origLoadFrame = nullptr;
static void (*g_loadDraw)() = nullptr;
static void (*g_loadBefore)() = nullptr;

static bool (*g_loadOver)() = nullptr;

void SetLoadDraw(void (*draw)(), void (*before)(), bool (*over)()) { g_loadDraw = draw, g_loadBefore = draw ? before : nullptr, g_loadOver = draw ? over : nullptr; }

static void GuardedLoad(void (*call)())
{
    __try
    {
        call();
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        g_loadDraw = g_loadBefore = nullptr, g_loadOver = nullptr;
        Log("FATAL: exception 0x%08X in the load's frame; the game's own loading screen from now on", GetExceptionCode());
    }
}

static void __fastcall LoadFrameHook(void* self, void* edx, float dt)
{
    if (g_loadBefore)
        GuardedLoad(g_loadBefore);
    g_origLoadFrame(self, edx, dt);
}

static void __cdecl BatchCloseHook()
{
    const uintptr_t from = reinterpret_cast<uintptr_t>(_ReturnAddress());
    g_origBatchClose();
    if (g_loadDraw && exe::LoadBracketCall.ok() && from == exe::LoadBracketCall.get() + 5)
        GuardedLoad(g_loadDraw);
}

// The game's fade goes over the whole frame, the UI's too. `over`: a load's screen of ours stands on this frame (the menu drawn once more after
// a load is asked, its fade whole), so no black frame comes before or between the bright LOADING ones.
typedef void(__cdecl* DrawFadeFn)(void* viewport);
static DrawFadeFn g_origDrawFade = nullptr;
static bool LoadOver()
{
    __try
    {
        return g_loadOver && g_loadOver();
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        g_loadOver = nullptr;
        Log("FATAL: exception 0x%08X asking for the load's screen; the game's fade is drawn as ever", GetExceptionCode());
        return false;
    }
}
static void __cdecl DrawFadeHook(void* viewport)
{
    if (!LoadOver())
        g_origDrawFade(viewport);
}

void InstallHud2Hooks()
{
    if (!ModuleOn(modules::kHud))
        return;
    hk::Owner own(CoreOwner()); // (the owner the start-time installs had: the controller's, or the subtitles' with the controller off)
    // UiBatchClose: mov eax, [abs] (5 bytes)
    if (!g_origBatchClose && exe::UiBatchClose.ok() && exe::LoadBracketCall.ok())
        g_origBatchClose = static_cast<BatchCloseFn>(hk::Detour(exe::UiBatchClose, BatchCloseHook, 5, "the loading screen"));
    // LoadFrame: push ecx; push esi; mov esi, ecx; mov al, [esi+23h] (7 bytes)
    if (!g_origLoadFrame && g_origBatchClose && exe::LoadFrame.ok())
        g_origLoadFrame = static_cast<LoadFrameFn>(hk::Detour(exe::LoadFrame, LoadFrameHook, 7, "the loading screen's start"));
    // DrawFade: sub esp, 14h; fld [abs] (9 bytes)
    if (!g_origDrawFade && g_origBatchClose && exe::DrawFade.ok())
        g_origDrawFade = static_cast<DrawFadeFn>(hk::Detour(exe::DrawFade, DrawFadeHook, 9, "the fade over a load's screen"));
    uihooks::InstallTargetMute();
    uihooks::InstallMapZones();
    uihooks::InstallDoors();
}

bool RawKeysWanted() { return g_clients[kController] && g_clients[kController]->rawKey; }
bool RawKey(int vk, bool down, bool textField) { return g_clients[kController]->rawKey(vk, down, textField); }

void ButtonClicked(int id)
{
    if (const Client* c = g_clients[kController])
        if (c->uiButton)
            c->uiButton(id);
}

// ------------------------------------------------------------------ comm receipt (exe::Comm)
// thiscall(comm player, ?, record) ret 8 (the body reads the record from [esp+44h] = the 2nd argument): a comm starts playing.
typedef void(__fastcall* CommFn)(void* self, void* edx, u32 a1, const u8* rec);
static CommFn g_origComm = nullptr;

// The lines received, the last kCommLines (the game thread's alone). The record: +0 from, +4 to, +44 line ids, +84 their count
// (docs\game\multiplayer.md "Comms").
static constexpr u32 kCommLines = 64;
static CommLine g_commLines[kCommLines];
static u32 g_commSeq = 0;
static void KeepComm(const u8* rec)
{
    __try
    {
        const u32 from = *reinterpret_cast<const u32*>(rec), to = *reinterpret_cast<const u32*>(rec + 0x04);
        const int n = *reinterpret_cast<const int*>(rec + 0x84);
        for (int i = 0; i < n && i < 16; ++i)
        {
            const u32 line = *reinterpret_cast<const u32*>(rec + 0x44 + 4 * i);
            const u32 seq = g_commSeq + 1;
            g_commLines[seq % kCommLines] = {seq, from, to, line};
            g_commSeq = seq;
        }
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
    }
}
u32 CommLinesSince(u32 after, CommLine* out, int max, int* count)
{
    int n = 0;
    const u32 oldest = g_commSeq > kCommLines ? g_commSeq - kCommLines + 1 : 1;
    for (u32 s = after + 1 > oldest ? after + 1 : oldest; s <= g_commSeq && n < max; ++s)
        out[n++] = g_commLines[s % kCommLines];
    if (count)
        *count = n;
    return g_commSeq;
}

static void __fastcall CommHook(void* self, void* edx, u32 a1, const u8* rec)
{
    Each(kCommOrder, [&](const Client& c) {
        if (c.comm)
            c.comm(self, rec);
    });
    KeepComm(rec);
    g_origComm(self, edx, a1, rec);
}

// ------------------------------------------------------------------ maneuver bar layout (exe::ManeuverLayout)
// The game re-lays the bar out every frame: the modules work on it right after, before it is drawn.
typedef void(__fastcall* ManeuverLayoutFn)(void* self, void* edx);
static ManeuverLayoutFn g_origManeuverLayout = nullptr;

static void __fastcall ManeuverLayoutHook(void* self, void* edx)
{
    g_origManeuverLayout(self, edx);
    Each(kManeuverOrder, [&](const Client& c) {
        if (c.maneuverLayout)
            c.maneuverLayout(reinterpret_cast<u32>(self));
    });
}

void* ManeuverLayoutOriginal() { return reinterpret_cast<void*>(g_origManeuverLayout); }

// ------------------------------------------------------------------ base-room characters (vtable 0x5CB930)
// Constructor 0x443ED0 thiscall(this, a1, a2) ret 8, destructor 0x4440C0 thiscall(this). Both start with an SEH frame:
// push -1; push 5B97C8h (7 bytes, no relative addressing).
typedef void*(__fastcall* CharCtorFn)(void* self, void* edx, void* a1, void* a2);
typedef void(__fastcall* CharDtorFn)(void* self, void* edx);
static CharCtorFn g_origCharCtor = nullptr;
static CharDtorFn g_origCharDtor = nullptr;
static void* g_chars[128];
static int g_charCount = 0;

static void* __fastcall CharCtorHook(void* self, void* edx, void* a1, void* a2)
{
    void* r = g_origCharCtor(self, edx, a1, a2);
    Each(kCharacterOrder, [&](const Client& c) {
        if (c.roomCharacter)
            c.roomCharacter(self, true, g_charCount + 1);
    });
    if (g_charCount < 128)
        g_chars[g_charCount++] = self;
    return r;
}

static void __fastcall CharDtorHook(void* self, void* edx)
{
    Each(kCharacterOrder, [&](const Client& c) {
        if (c.roomCharacter)
            c.roomCharacter(self, false, g_charCount);
    });
    for (int i = 0; i < g_charCount; ++i)
        if (g_chars[i] == self)
        {
            memmove(&g_chars[i], &g_chars[i + 1], sizeof(void*) * (g_charCount - i - 1));
            --g_charCount;
            break;
        }
    g_origCharDtor(self, edx);
}

int RoomCharacters(void** out, int max)
{
    const int n = std::min(max, g_charCount);
    memcpy(out, g_chars, sizeof(void*) * n);
    return n;
}

// ------------------------------------------------------------------ Direct3D 8
// One chain, one owner: Direct3DCreate8 -> CreateDevice -> Reset. Each slot is patched by the one hook, which closes the
// ping-pong two hosts had on a second CreateDevice (each saw the other's hook in the slot and took it for the original).
namespace d3d8idx
{
constexpr int D3D_CreateDevice = 15;
constexpr int Dev_Reset = 14;
} // namespace d3d8idx

typedef void*(WINAPI* Direct3DCreate8Fn)(UINT sdk);
typedef HRESULT(WINAPI* CreateDeviceFn)(void* d3d, UINT adapter, DWORD type, HWND wnd, DWORD flags, void* pp,
                                        void** outDevice);
typedef HRESULT(WINAPI* ResetFn)(void* dev, void* pp);
static Direct3DCreate8Fn g_origCreate8 = nullptr;
static CreateDeviceFn g_origCreateDevice = nullptr;
static ResetFn g_origReset = nullptr;
static void* g_device = nullptr;

void* D3DDevice() { return g_device; }

// The presentation parameters of the last CreateDevice / successful Reset (D3DPRESENT_PARAMETERS, D3D8: 13 DWORDs) - for
// the test-only `d3dreset`.
static u32 g_lastPp[13] = {};
static bool g_havePp = false;

static void DeviceLost()
{
    Each(kDeviceLostOrder, [](const Client& c) {
        if (c.deviceLost)
            c.deviceLost();
    });
}

static HRESULT WINAPI ResetHook(void* dev, void* pp)
{
    if (dev == g_device)
        DeviceLost();
    HRESULT hr = g_origReset(dev, pp);
    SayAll("D3D8 device Reset -> 0x%08X", hr);
    if (dev == g_device && SUCCEEDED(hr) && pp)
        memcpy(g_lastPp, pp, sizeof(g_lastPp)), g_havePp = true;
    if (dev == g_device && SUCCEEDED(hr))
        Each(kDeviceResetOrder, [](const Client& c) {
            if (c.deviceReset)
                c.deviceReset();
        });
    return hr;
}

// `d3dreset` (the Alt+Enter freeze of the maintainer's run): a background test start only (never the player's
// game) resets the device in place with its own last parameters, through the device's vtable - every Reset hook in the
// chain runs (this one, FLUF's) as for the game's own Reset (a resolution change). D3D_OK = no D3DPOOL_DEFAULT resource or
// state block of anyone stood in the way; D3DERR_INVALIDCALL = something was not released. The reply names
// TestCooperativeLevel before and after.
void D3dResetReply(char* reply, size_t len)
{
    if (!focus::Forced())
    {
        strcpy_s(reply, len, "d3dreset: background test starts only");
        return;
    }
    if (!g_device || !g_havePp)
    {
        strcpy_s(reply, len, "d3dreset: no device / parameters yet");
        return;
    }
    void** vt = *static_cast<void***>(g_device);
    typedef HRESULT(WINAPI * TclFn)(void*);
    const TclFn tcl = reinterpret_cast<TclFn>(vt[3]); // IDirect3DDevice8::TestCooperativeLevel
    u32 pp[13];
    memcpy(pp, g_lastPp, sizeof(pp));
    const HRESULT before = tcl(g_device);
    HRESULT hr = E_FAIL;
    __try
    {
        hr = reinterpret_cast<ResetFn>(vt[d3d8idx::Dev_Reset])(g_device, pp);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        hr = E_UNEXPECTED;
    }
    const HRESULT after = tcl(g_device);
    Log("d3dreset: TestCooperativeLevel 0x%08X, Reset -> 0x%08X, then 0x%08X", before, hr, after);
    sprintf_s(reply, len, "d3dreset: cooperative 0x%08X, Reset 0x%08X, cooperative after 0x%08X", before, hr, after);
}

// HD Edition's dxwrapper 1.3.7700.25: its d3d8to9 device's Release (dxwrapper+0x12CE60) and the count of live state
// blocks that Release compares (+0xD4 of the device), their tokens from the list it walks to delete them (+0xD0: the
// list's head node; a node {next, prev, token}). -1 on any other Direct3D 8 (the layout is that build's only).
static int Dxwrapper8StateBlocks(void* device, u32* tokens, int maxTokens)
{
    const HMODULE dxw = GetModuleHandleW(L"dxwrapper.dll");
    if (!dxw)
        return -1;
    __try
    {
        void** vt = *static_cast<void***>(device);
        if (reinterpret_cast<uintptr_t>(vt[2]) != reinterpret_cast<uintptr_t>(dxw) + 0x12CE60)
            return -1;
        const char* d = static_cast<const char*>(device);
        const int n = *reinterpret_cast<const int*>(d + 0xD4);
        const u32* head = *reinterpret_cast<u32* const*>(d + 0xD0);
        const u32* node = reinterpret_cast<const u32*>(static_cast<uintptr_t>(head[0]));
        for (int i = 0; i < n && i < maxTokens && node != head; ++i)
            tokens[i] = node[2], node = reinterpret_cast<const u32*>(static_cast<uintptr_t>(node[0]));
        return n;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return -1;
    }
}

// `d3dref poison`: a state block the Release deleted, its memory written as a reuse of the heap would write it (the
// wrapper's proxy pointer at +8, which its Capture reads first, dxwrapper+0x13AE6, zeroed). Freed memory: test only.
// False when the page is gone (nothing written).
static bool PoisonFreed(u32 token)
{
    __try
    {
        *reinterpret_cast<u32*>(static_cast<uintptr_t>(token) + 8) = 0;
        return true;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return false;
    }
}

// `d3dref` (audit 340_): a background test start only. The device asked for itself (QueryInterface IID_IDirect3DDevice8)
// and released at once: the balanced reference another plugin, an overlay or a capture tool takes. dxwrapper 1.3.7700.25
// counts that Release as the game's last when the device's count is one above its state blocks and shaders, and deletes
// them all (its Release, dxwrapper+0x12CE60): whoever holds a state block between frames holds freed memory after it.
// The reply names the QueryInterface's result, Release's count and the live state blocks before / after (-1: not that
// dxwrapper). `poison`: then the state blocks that Release deleted are written as the heap's reuse would write them, so
// whoever still holds one faults on its next use (dxwrapper.dll+0x13AE9) instead of only when the heap happens to reuse
// it (335_: about 1 s later, not in every run).
void D3dRefReply(bool poison, char* reply, size_t len)
{
    if (!focus::Forced())
    {
        strcpy_s(reply, len, "d3dref: background test starts only");
        return;
    }
    if (!g_device)
    {
        strcpy_s(reply, len, "d3dref: no device yet");
        return;
    }
    static const GUID kIidDevice8 = {0x7385E5DF, 0x8FE8, 0x41D5, {0x86, 0xB6, 0xD7, 0xB4, 0x85, 0x47, 0xB6, 0xCF}};
    typedef HRESULT(WINAPI * QiFn)(void*, const GUID*, void**);
    typedef ULONG(WINAPI * ReleaseFn)(void*);
    void** vt = *static_cast<void***>(g_device);
    u32 held[16] = {}, left[16] = {};
    const int before = Dxwrapper8StateBlocks(g_device, held, 16);
    void* same = nullptr;
    const HRESULT hr = reinterpret_cast<QiFn>(vt[0])(g_device, &kIidDevice8, &same);
    const ULONG count = SUCCEEDED(hr) && same ? reinterpret_cast<ReleaseFn>(vt[2])(same) : 0;
    const int after = Dxwrapper8StateBlocks(g_device, left, 16);
    int poisoned = 0;
    if (poison && before > 0 && after == 0) // (all of them deleted: none of the tokens is a live block)
        for (int i = 0; i < before && i < 16; ++i)
            if (held[i] && PoisonFreed(held[i]))
                ++poisoned;
    // where the device's Release lives (module + offset): names the Direct3D 8 the reply's counts were read from
    char where[MAX_PATH] = "?";
    HMODULE owner = nullptr;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<const char*>(vt[2]), &owner) &&
        owner)
    {
        char path[MAX_PATH] = {};
        GetModuleFileNameA(owner, path, MAX_PATH);
        const char* name = strrchr(path, '\\');
        sprintf_s(where, "%s+0x%X", name ? name + 1 : path,
                  static_cast<unsigned>(reinterpret_cast<uintptr_t>(vt[2]) - reinterpret_cast<uintptr_t>(owner)));
    }
    Log("d3dref: QueryInterface 0x%08X, Release -> %lu, state blocks %d -> %d (Release at %s), deleted ones poisoned %d", hr,
        count, before, after, where, poisoned);
    sprintf_s(reply, len,
              "d3dref: QueryInterface 0x%08X, Release %lu, state blocks %d -> %d (Release at %s), deleted ones poisoned %d", hr,
              count, before, after, where, poisoned);
}

static void LostFor(int module)
{
    if (const Client* c = g_clients[module])
        if (c->deviceLost)
            c->deviceLost();
}

static HRESULT WINAPI CreateDeviceHook(void* d3d, UINT adapter, DWORD type, HWND wnd, DWORD flags, void* pp,
                                       void** outDevice)
{
    // route 1's world started with its null device (TEST ONLY, engine::NullDevice: FLVIBED_ENGINE_NULLDEV=1, render off): the device
    // is core\host\nulldev.cpp's, no GPU work; everything below wraps it as it wraps a real one
    // never a pure device (D3DCREATE_PUREDEVICE, dacom.ini [RenderPipeline] puredevice; off as both games ship): it answers no read of its
    // states, and every pass of ours reads them to put them back (core\game\render_state.h). The game draws on it as on any other
    constexpr DWORD kPure = 0x10;
    if (flags & kPure)
        SayAll("D3D8 CreateDevice: asked pure, made without it (its states must read)");
    flags &= ~kPure;
    HRESULT hr = engine::NullDevice() ? nulldev::Create(d3d, adapter, type, wnd, flags, pp, outDevice)
                                      : g_origCreateDevice(d3d, adapter, type, wnd, flags, pp, outDevice);
    SayAll("D3D8 CreateDevice -> 0x%08X device=%p%s", hr, outDevice ? *outDevice : nullptr, engine::NullDevice() ? " (the null device)" : "");
    if (SUCCEEDED(hr) && outDevice && *outDevice)
    {
        const bool replaced = g_device != nullptr;
        if (replaced)
            LostFor(kSubtitles);
        g_device = *outDevice;
        if (pp)
            memcpy(g_lastPp, pp, sizeof(g_lastPp)), g_havePp = true;
        void** vt = *static_cast<void***>(g_device);
        // (a refused patch returns null: the previous pointer stays for a hook already installed elsewhere)
        if (vt[d3d8idx::Dev_Reset] != ResetHook)
        {
            hk::Owner own(SharedOwner());
            if (void* o = hk::PatchVtable(vt, d3d8idx::Dev_Reset, ResetHook))
                g_origReset = static_cast<ResetFn>(o);
        }
        // the silent engine's draw-call tap (TEST ONLY; nothing in a player's game), before the modules' own patches: its Present
        // is then the inner one, so with the world's render off the subtitles' present pass still runs and only the device's skips
        engine::DeviceCreated(vt);
        if (const Client* c = g_clients[kSubtitles])
            if (c->deviceCreated)
                c->deviceCreated(vt);
        if (replaced)
            LostFor(kController);
    }
    return hr;
}

static void* WINAPI Direct3DCreate8Hook(UINT sdk)
{
    void* d3d = g_origCreate8(sdk);
    SayAll("Direct3DCreate8(%u) -> %p", sdk, d3d);
    if (d3d)
    {
        void** vt = *static_cast<void***>(d3d);
        if (vt[d3d8idx::D3D_CreateDevice] != CreateDeviceHook)
        {
            hk::Owner own(SharedOwner());
            if (void* o = hk::PatchVtable(vt, d3d8idx::D3D_CreateDevice, CreateDeviceHook))
                g_origCreateDevice = static_cast<CreateDeviceFn>(o);
        }
    }
    return d3d;
}

// ------------------------------------------------------------------ game loads
// Every game load loads a fresh Content.dll: its loader notification (ntdll LdrRegisterDllNotification) counts one. The
// first game after the start reuses the Content.dll loaded at the start (docs\game\README.md).
struct LdrUStr
{
    USHORT length, maxLength;
    const wchar_t* buffer;
};
struct LdrNotifyData
{
    ULONG flags;
    const LdrUStr* fullName;
    const LdrUStr* baseName;
    void* base;
    ULONG size;
};
static volatile LONG g_contentLoads = 0;
static void (*volatile g_contentSubscriber)(HMODULE) = nullptr;

static VOID CALLBACK ContentModuleLoaded(ULONG reason, const LdrNotifyData* d, void*)
{
    static const wchar_t kName[] = L"content.dll";
    const size_t len = sizeof(kName) / sizeof(kName[0]) - 1;
    if (reason != 1 || !d || !d->baseName || !d->baseName->buffer || d->baseName->length / sizeof(wchar_t) != len ||
        _wcsnicmp(d->baseName->buffer, kName, len) != 0)
        return;
    InterlockedIncrement(&g_contentLoads);
    if (auto fn = g_contentSubscriber)
        fn(static_cast<HMODULE>(d->base));
}

u32 ContentLoads() { return static_cast<u32>(g_contentLoads); }

static bool g_watchOn = false;

bool OnContentLoaded(void (*fn)(HMODULE content))
{
    g_contentSubscriber = fn;
    return g_watchOn;
}

static void WatchContentLoads()
{
    typedef LONG(NTAPI * RegisterFn)(ULONG, void*, void*, void**);
    static void* cookie = nullptr;
    auto reg = reinterpret_cast<RegisterFn>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "LdrRegisterDllNotification"));
    g_watchOn = reg && reg(0, reinterpret_cast<void*>(ContentModuleLoaded), nullptr, &cookie) == 0;
    SayAll("game load watch (Content.dll loads) %s", g_watchOn ? "on" : "FAILED");
}

// ------------------------------------------------------------------ the start
u32 SharedOwner() { return (g_on[kController] ? OwnerOf(kController) : 0) | (g_on[kSubtitles] ? OwnerOf(kSubtitles) : 0); }
u32 CoreOwner() { return OwnerOf(g_on[kController] ? kController : kSubtitles); }
int LogChannel(int module) { return g_logChannels[module]; }
void Register(int module, const Client* client) { g_clients[module] = client; }

void MovieEvent(int event, void* hwnd, const char* path)
{
    Each(kMovieOrder, [&](const Client& c) {
        if (c.movie)
            c.movie(event, hwnd, path);
    });
}

void MoviePoll()
{
    Each(kMovieOrder, [&](const Client& c) {
        if (c.moviePoll)
            c.moviePoll();
    });
}

static void InstallShared()
{
    hk::Owner own(SharedOwner());
    WatchContentLoads();
    // FrameUpdate: push ecx; push ebp; push esi; xor ebp,ebp (5 bytes)
    g_origFrameUpdate = static_cast<FrameUpdateFn>(hk::Detour(exe::FrameUpdate, FrameUpdateHook, 5, "every module's frame"));
    // Comm: sub esp,34h; push ebx; push ebp (5 bytes)
    g_origComm = static_cast<CommFn>(hk::Detour(exe::Comm, CommHook, 5, "comm subtitles, the comm player"));
    // CursorUpdate: mov eax, fs:[0] (6 bytes)
    g_origCursorUpdate =
        static_cast<CursorUpdateFn>(hk::Detour(exe::CursorUpdate, CursorUpdateHook, 6, "the overlay and subtitle drawing"));
    // ManeuverLayout: sub esp,34h; push ebp; push esi; mov ebp,ecx (7 bytes)
    g_origManeuverLayout = static_cast<ManeuverLayoutFn>(
        hk::Detour(exe::ManeuverLayout, reinterpret_cast<void*>(ManeuverLayoutHook), 7,
                   "the bar's autopilot button, the scaled maneuver bar (narrow screens)"));
    // CharCtor / CharDtor: push -1; push <SEH handler> (7 bytes). Both or neither (the list must stay consistent): the
    // destructor first and the constructor only once it is in - a list filled without its removals would keep freed pointers.
    if (exe::CharCtor.ok() && exe::CharDtor.ok())
    {
        g_origCharDtor = static_cast<CharDtorFn>(hk::Detour(exe::CharDtor, CharDtorHook, 7, "room characters"));
        if (g_origCharDtor)
            g_origCharCtor = static_cast<CharCtorFn>(hk::Detour(exe::CharCtor, CharCtorHook, 7, "room characters"));
    }
    else
        SayAll("Hooks CharCtor/CharDtor NOT installed: signature mismatch - room characters off");
    // Direct3D: Freelancer's render pipeline (RP8.dll) creates the D3D8 object after plugins load.
    HMODULE rp8 = GetModuleHandleA("rp8.dll");
    g_origCreate8 = static_cast<Direct3DCreate8Fn>(
        hk::PatchImport(rp8, "d3d8.dll", "Direct3DCreate8", reinterpret_cast<void*>(Direct3DCreate8Hook)));
    SayAll("Direct3DCreate8 import hook %s (rp8=%p)", g_origCreate8 ? "installed" : "NOT FOUND", rp8);
}

static const bool* g_moduleRows = nullptr;
void SetModuleRows(const bool* rows) { g_moduleRows = rows; }
bool ModuleOn(int row) { return g_moduleRows && row >= 0 && row < modules::kRows && g_moduleRows[row]; }

static const ApHost* g_apHost = nullptr;
void SetApHost(const ApHost* host) { g_apHost = host; }
int ApJumpInCount() { return g_apHost ? g_apHost->JumpInCount() : -1; }
bool ApGuardEvade(void** vtable) { return g_apHost && g_apHost->GuardEvade(vtable); }
bool ApSetGunPoints(const GunPoints* points) { return g_apHost && g_apHost->SetGunPoints(points); }

static fovrules::Cams (*g_flightCameras)(float* own) = nullptr;
void SetFlightCameras(fovrules::Cams (*reader)(float* own)) { g_flightCameras = reader; }
fovrules::Cams FlightCameras(float* own)
{
    *own = 0.0f;
    return g_flightCameras ? g_flightCameras(own) : fovrules::Cams::Off;
}

static bool (*g_cinemaRefit)() = nullptr;
void SetCinemaRefit(bool (*refit)()) { g_cinemaRefit = refit; }
bool CinemaRefit() { return g_cinemaRefit && g_cinemaRefit(); }

// The first thing to read in a player's log from an older Windows: which one, and whether VxKex runs the game (it rewrites imports and
// can change what the look-ups find).
static void LogWindows()
{
    typedef LONG(WINAPI * RtlGetVersionFn)(OSVERSIONINFOW*);
    const auto getVersion = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlGetVersion"));
    OSVERSIONINFOW v = {};
    v.dwOSVersionInfoSize = sizeof(v);
    if (getVersion && getVersion(&v) == 0)
        Log("windows %lu.%lu build %lu%s", v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber, GetModuleHandleA("KexDll.dll") ? ", VxKex" : "");
}

// The other plugins of this game, for a bug report: every [Libraries] entry DACOM was given in its order, by file name and size
// (choices::LibraryFile), and the exe's size. Names only: no folder of the player's PC reaches the log.
static long long FileSize(const char* dir, const char* name)
{
    char p[MAX_PATH];
    if (_snprintf_s(p, sizeof(p), _TRUNCATE, "%s%s", dir, name) < 0)
        return -1;
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExA(p, GetFileExInfoStandard, &a) || (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        return -1;
    return (static_cast<long long>(a.nFileSizeHigh) << 32) | a.nFileSizeLow;
}

static void LogPlugins()
{
    char dir[MAX_PATH];
    const DWORD n = GetModuleFileNameA(nullptr, dir, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return;
    char* slash = strrchr(dir, '\\');
    if (!slash)
        return;
    const char* exeName = slash + 1;
    Log("exe: %s, %lld bytes", exeName, FileSize(dir, ""));
    slash[1] = '\0';
    std::vector<std::string> lines = early::Given(); // (with the options' choices in it; else the file's)
    if (lines.empty())
    {
        char ini[MAX_PATH];
        if (_snprintf_s(ini, sizeof(ini), _TRUNCATE, "%sdacom.ini", dir) < 0)
            return;
        static char section[16384];
        const DWORD got = GetPrivateProfileSectionA("Libraries", section, sizeof(section), ini);
        for (const char* e = section; got && *e; e += strlen(e) + 1)
            lines.push_back(e);
    }
    int count = 0;
    for (const std::string& line : lines)
    {
        const std::string file = choices::LibraryFile(line);
        const char* const name = file.c_str();
        if (file.empty())
            continue;
        ++count;
        if (name[0] == '@')
            Log("plugin %d: %s", count, name);
        else
        {
            const long long size = FileSize(dir, name);
            if (size < 0)
                Log("plugin %d: %s (not in EXE)", count, name);
            else if (const HMODULE m = GetModuleHandleA(name))
                Log("plugin %d: %s, %lld bytes, at %p", count, name, size, m);
            else
                Log("plugin %d: %s, %lld bytes, not loaded", count, name, size);
        }
    }
    if (!count)
        Log("plugins: none read from dacom.ini [Libraries]");
}

// The log's ENVIRONMENT lines, start part (core\envblock.h): version, exe, Windows or Wine, changed settings (the dacom
// plugins: LogPlugins above, once). No path, no user or machine name (envblock prints file names and plain values only).
static void LogEnvironment()
{
    envblock::StartFacts f;
    f.version = FLV_VERSION;
    char exe[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    f.exe = envblock::BaseName(exe);
    const auto* base = reinterpret_cast<const BYTE*>(GetModuleHandleA(nullptr));
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (base && dos->e_magic == IMAGE_DOS_SIGNATURE)
        f.exeStamp = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew)->FileHeader.TimeDateStamp;
    const HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    typedef const char*(__cdecl * WineVersionFn)();
    typedef void(__cdecl * WineHostFn)(const char** sysname, const char** release);
    if (const auto wineVersion = ntdll ? reinterpret_cast<WineVersionFn>(GetProcAddress(ntdll, "wine_get_version")) : nullptr)
    {
        const char* v = wineVersion();
        f.wine = v && *v ? v : "unknown";
        if (const auto wineHost = reinterpret_cast<WineHostFn>(GetProcAddress(ntdll, "wine_get_host_version")))
        {
            const char *sys = nullptr, *rel = nullptr;
            wineHost(&sys, &rel);
            f.wineHost = sys ? sys : "";
        }
    }
    f.steam = GetEnvironmentVariableA("SteamAppId", nullptr, 0) != 0;
    const std::string dir = DllDir();
    f.changed = envblock::ChangedSettings([&](const char* section, const char* key) {
        const std::string file = dir + (strcmp(section, "Modules") == 0     ? "FLvibed.ini"
                                        : strcmp(section, "Subtitles") == 0 ? "FLSubtitles.ini"
                                                                            : "FLController.ini");
        char v[256] = {};
        GetPrivateProfileStringA(section, key, "", v, sizeof(v), file.c_str());
        std::string s = v;
        const size_t semi = s.find(';'); // (a hand-edited "; note" after the value)
        if (semi != std::string::npos)
            s.resize(semi);
        while (!s.empty() && (s.back() == ' ' || s.back() == '\t'))
            s.pop_back();
        return s;
    });
    for (const std::string& line : envblock::StartLines(f))
        Log("%s", line.c_str());
}

// A hand-edited settings file's lines that were not read as written (core\envblock.h ConfigLines), at the first frame:
// every module's logic has registered its rows on the settings bus by then. A section is checked for unknown keys only
// while the module that owns all its rows is on (`whole`; [Autopilot]: any owner holds all of them).
static void LogSettingsCheck()
{
    const SettingsBus* bus = flv_settings_bus();
    if (!bus || !bus->Count || !bus->Section || !bus->Find)
        return;
    static const struct
    {
        const char* file;
        const char* section;
        const char* whole; // the owner that registers every row; null = any owner
    } kFiles[] = {{"FLvibed.ini", "Modules", "core"},
                  {"FLController.ini", "Controller", "controller"},
                  {"FLController.ini", "Autopilot", nullptr},
                  {"FLSubtitles.ini", "Subtitles", "subtitles"}};
    const std::string dir = DllDir();
    std::vector<std::string> problems;
    std::vector<char> buf(65536);
    for (const auto& f : kFiles)
    {
        bool owned = false, complete = false;
        for (int i = 0; i < bus->Count(); ++i)
            if (const SettingsBusSection* s = bus->Section(i))
                if (s->section && _stricmp(s->section, f.section) == 0)
                    owned = true, complete = complete || !f.whole || (s->module && strcmp(s->module, f.whole) == 0);
        if (!owned)
            continue; // its module is off: nothing reads the section
        std::fill(buf.begin(), buf.end(), '\0');
        const DWORD got = GetPrivateProfileSectionA(f.section, buf.data(), static_cast<DWORD>(buf.size()), (dir + f.file).c_str());
        std::vector<std::string> lines;
        for (const char* p = buf.data(); got && *p; p += strlen(p) + 1)
            lines.push_back(p);
        envblock::ConfigLines(f.file, f.section, lines, [&](const std::string& key) { return bus->Find(f.section, key.c_str()); },
                              complete, problems);
    }
    for (const std::string& line : envblock::ConfigLog(problems))
        Log("%s", line.c_str());
    // the settings with no options-page row that differ from their default (envblock FileOnlyChanged)
    std::vector<envblock::RowValue> rows;
    for (int i = 0; i < bus->Count(); ++i)
        if (const SettingsBusSection* s = bus->Section(i))
            for (size_t r = 0; s->section && s->defs && r < s->count; ++r)
            {
                const settings::Def& d = s->defs[r];
                char def[96] = {};
                if (d.name && bus->Default && bus->Default(s->section, d.name, def, sizeof(def)))
                    rows.push_back({s->section, d.name, settings::Value(d), def});
            }
    Log("%s", envblock::FileOnlyLine(envblock::FileOnlyChanged(rows)).c_str());
}

void Start(HINSTANCE self, bool subtitles, bool controller, const char* rows, const bool* moduleRows)
{
    g_moduleRows = moduleRows;
    g_on[kSubtitles] = subtitles;
    g_on[kController] = controller;
    if (subtitles)
        g_logChannels[kSubtitles] = LogOpen(self, "FLSubtitles.log");
    if (controller)
        g_logChannels[kController] = LogOpen(self, "FLController.log");
    Log("modules: %s", rows);
    LogWindows();
    LogEnvironment();
    LogPlugins();
    crashlog::Install(); // before any hook: a crash from here on names its place
    win7sim::Install(self);

    // Every Freelancer.exe address is verified by its signature; a hook whose code is not what we expect is not installed
    // (its feature stays off, logged), the rest works.
    exe::ResolveAll("host");
    hk::LogRestoreStyleAtStart("host");

    InstallShared();
    hk::Owner own(CoreOwner());
    input::InstallKeys();
    uibtn::Install(); // FLvibed's native button in the Options screen
    // UiRender: mov eax,1008h (5 bytes)
    g_origUiRender = static_cast<UiRenderFn>(hk::Detour(exe::UiRender, UiRenderHook, 5, "drawing under the HUD"));
    // (the loading screen's hook is HUD 2's alone: installed at its first selection, InstallHud2Hooks; the world pass's by its
    // first user, InstallWorldPass)
    focus::Start(ModuleOn(modules::kDisplay));
    fixes::Install();
    chatlines::Install(); // the server's word on the autopilot; its tag line stays out of the chat, whichever modules run
    tractorhook::Install(); // two listeners: HUD 2 and the subtitles both show the reason
    if (!controller)
        pagehost::Start();
    g_mouseHere = !controller && focus::Forced();
}
} // namespace router
