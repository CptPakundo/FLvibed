// The borderless window the install has not itself (winmode.h; decisions in modules\display\src\winmode_rules.h).
#include "winmode.h"

#include "flexe.h"
#include "hook.h"
#include "log.h"
#include "winmode_rules.h"

#include <algorithm>
#include <utility>

namespace winmode
{
namespace
{
typedef bool(__cdecl* SetupScreenFn)(HWND wnd, const u8* request, u8* applied);
typedef void(__cdecl* WindowStyleFn)(HWND wnd, bool fullscreen, int w, int h);
SetupScreenFn g_origSetup = nullptr;
WindowStyleFn g_origStyle = nullptr;

constexpr int kSettingsSize = 0x28, kOffW = 8, kOffH = 0xC, kOffFullscreen = 0x25;

bool g_testStart = false;
bool g_asked = false; // the choice stands on it
bool g_ours = false;  // ... and FLvibed provides it: both hooks stand
bool g_bordered = false;   // Alt+Enter's state: the game's bordered window instead of FLvibed's borderless one
bool g_started = false;    // a display setup succeeded
bool g_borderless = false; // the setup in progress / last applied asks for the borderless window
Size g_picked = {0, 0};    // the player's resolution, where this module set the display up at another size
bool g_first = false;      // the next setup is the first of a display mode just picked
Size g_back = {0, 0};      // ... or the first after one that went back: at the player's own resolution
bool g_moved = false;      // FirstWindow moved the window; where it stood
POINT g_stood = {};
int g_dpiStart = -1, g_dpiNow = -1; // the process's DPI awareness (-1 unknown, 0 unaware, 1 system, 2 per monitor)
u32 g_setups = 0, g_rewrites = 0, g_toggles = 0, g_styled = 0;

// The process's DPI awareness (GetAwarenessFromDpiAwarenessContext of the thread's context, the process default
// unless a thread overrides it); -1 when the system cannot tell (before Windows 10 1607: IsProcessDPIAware).
int DpiAwareness()
{
    HMODULE u = GetModuleHandleA("user32.dll");
    typedef void*(WINAPI * GetCtxFn)();
    typedef int(WINAPI * AwarenessFn)(void*);
    auto getCtx = u ? reinterpret_cast<GetCtxFn>(GetProcAddress(u, "GetThreadDpiAwarenessContext")) : nullptr;
    auto aw = u ? reinterpret_cast<AwarenessFn>(GetProcAddress(u, "GetAwarenessFromDpiAwarenessContext")) : nullptr;
    if (getCtx && aw)
        return aw(getCtx());
    typedef BOOL(WINAPI * IsAwareFn)();
    auto isAware = u ? reinterpret_cast<IsAwareFn>(GetProcAddress(u, "IsProcessDPIAware")) : nullptr;
    return isAware ? (isAware() ? 1 : 0) : -1;
}

// The DPI awareness is the exe's (a manifest - HDE's -, the Windows compatibility flag HIGHDPIAWARE, __COMPAT_LAYER):
// FLvibed cannot change it for the game. The game creates its window (0x5B32E5, exe::MainHwnd) before it loads the
// DACOM libraries (0x5B1300) that load FLvibed, and a window keeps the awareness it was created with. A DPI-unaware
// game gets the borderless window at the monitor's logical size, scaled up by Windows (covers the monitor, soft at
// high DPI); an aware one renders at the physical size. Logged once.
void LogDpi()
{
    g_dpiStart = g_dpiNow = DpiAwareness();
    Log("winmode: DPI awareness %d (%s; the exe's own: FLvibed loads after the game window exists)", g_dpiStart,
        g_dpiStart == 0 ? "unaware: the borderless window is scaled by Windows at high DPI" : "aware: physical pixels");
}

bool MonitorOf(HWND wnd, RECT& r)
{
    HMONITOR mon = MonitorFromWindow(wnd, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi = {sizeof(mi)};
    if (!mon || !GetMonitorInfoA(mon, &mi))
        return false;
    r = mi.rcMonitor;
    return r.right > r.left && r.bottom > r.top;
}

// After the game's own windowed style call: no caption / frame, the monitor's rectangle (or centred on it).
void MakeBorderless(HWND wnd, int w, int h)
{
    RECT mon;
    if (!wnd || !MonitorOf(wnd, mon))
    {
        Log("winmode: no monitor for the window - the game's window as it is");
        return;
    }
    const LONG style = GetWindowLongA(wnd, GWL_STYLE);
    const LONG ex = GetWindowLongA(wnd, GWL_EXSTYLE);
    const LONG nstyle = (style & ~static_cast<LONG>(WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX |
                                                     WS_MAXIMIZEBOX | WS_BORDER | WS_DLGFRAME)) |
                        static_cast<LONG>(WS_POPUP);
    const LONG nex = ex & ~static_cast<LONG>(WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_DLGMODALFRAME);
    SetWindowLongA(wnd, GWL_STYLE, nstyle);
    SetWindowLongA(wnd, GWL_EXSTYLE, nex);
    const Rect p = Place(mon.left, mon.top, mon.right - mon.left, mon.bottom - mon.top, w, h);
    SetWindowPos(wnd, nullptr, p.x, p.y, p.w, p.h,
                 SWP_FRAMECHANGED | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
    ++g_styled;
    RECT wr = {}, cr = {};
    GetWindowRect(wnd, &wr);
    GetClientRect(wnd, &cr);
    Log("winmode: borderless window %dx%d at (%d,%d) on the monitor (%d,%d %dx%d); style 0x%08X -> 0x%08X; client %dx%d",
        static_cast<int>(wr.right - wr.left), static_cast<int>(wr.bottom - wr.top), static_cast<int>(wr.left),
        static_cast<int>(wr.top), static_cast<int>(mon.left), static_cast<int>(mon.top),
        static_cast<int>(mon.right - mon.left), static_cast<int>(mon.bottom - mon.top), static_cast<u32>(style),
        static_cast<u32>(GetWindowLongA(wnd, GWL_STYLE)), static_cast<int>(cr.right), static_cast<int>(cr.bottom));
}

// Fullscreen at a size the monitor has no mode of (the size of a borderless window under Windows' scaling, kept in the game's options): the
// nearest one it has. The game itself falls to 800x600 there.
void FitMode(HWND wnd, u8* request)
{
    MONITORINFOEXA mi = {};
    mi.cbSize = sizeof(mi);
    HMONITOR mon = MonitorFromWindow(wnd, MONITOR_DEFAULTTOPRIMARY);
    DEVMODEA dm = {};
    dm.dmSize = sizeof(dm);
    if (!mon || !GetMonitorInfoA(mon, &mi) || !EnumDisplaySettingsA(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm))
        return;
    const Size native = {static_cast<int>(dm.dmPelsWidth), static_cast<int>(dm.dmPelsHeight)};
    const Size seen = {mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top}; // (as Windows scales it for this game)
    std::vector<Size> modes;
    for (DWORD i = 0; EnumDisplaySettingsA(mi.szDevice, i, &dm); ++i)
        if (dm.dmBitsPerPel == 32)
            modes.push_back({static_cast<int>(dm.dmPelsWidth), static_cast<int>(dm.dmPelsHeight)});
    int& w = *reinterpret_cast<int*>(request + kOffW);
    int& h = *reinterpret_cast<int*>(request + kOffH);
    const Size to = Nearest(modes, {w, h}, seen, native);
    if (to.w == w && to.h == h)
        return;
    Log("winmode: no fullscreen mode %dx%d on this monitor: %dx%d", w, h, to.w, to.h);
    w = to.w, h = to.h;
}

bool Framed() { return exe::WindowedStyle.ok() && (Mem<u32>(exe::WindowedStyle, 1) & WS_CAPTION) == WS_CAPTION; }
// A framed window to the middle of its monitor's desktop, its title bar never over the edge; where it stood into `from`
bool Centre(HWND wnd, POINT* from)
{
    MONITORINFO mi = {sizeof(mi)};
    HMONITOR mon = MonitorFromWindow(wnd, MONITOR_DEFAULTTOPRIMARY);
    RECT r = {};
    if (!mon || !GetMonitorInfoA(mon, &mi) || !GetWindowRect(wnd, &r))
        return false;
    const RECT& free = mi.rcWork;
    const Rect at = Place(free.left, free.top, free.right - free.left, free.bottom - free.top, r.right - r.left, r.bottom - r.top);
    if (from)
        *from = {r.left, r.top};
    return SetWindowPos(wnd, nullptr, std::max<int>(at.x, free.left), std::max<int>(at.y, free.top), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE) != 0;
}

// The first window after another mode. A bordered one: the resolution kept is then the whole screen's, and its foot would stand under the
// screen's edge, so it gets the desktop's free area, in the middle of it. One without a frame (the exe's own borderless): the screen's.
// A resolution picked later is the player's.
bool FirstWindow(HWND wnd, u8* request, u8* applied)
{
    MONITORINFO mi = {sizeof(mi)};
    HMONITOR mon = MonitorFromWindow(wnd, MONITOR_DEFAULTTOPRIMARY);
    RECT frame = {};
    if (!mon || !GetMonitorInfoA(mon, &mi) || !exe::WindowedStyle.ok() || !AdjustWindowRectEx(&frame, Mem<u32>(exe::WindowedStyle, 1), FALSE, 0))
        return g_origSetup(wnd, request, applied);
    int& w = *reinterpret_cast<int*>(request + kOffW);
    int& h = *reinterpret_cast<int*>(request + kOffH);
    const RECT &free = mi.rcWork, &all = mi.rcMonitor;
    const bool framed = Framed();
    const Size was = {w, h}, room = {free.right - free.left - (frame.right - frame.left), free.bottom - free.top - (frame.bottom - frame.top)};
    const Size to = framed ? FitWindow(was, room) : Size{all.right - all.left, all.bottom - all.top};
    w = to.w, h = to.h;
    if (!g_origSetup(wnd, request, applied))
        return false;
    if (framed && (to.w != was.w || to.h != was.h) && Centre(wnd, &g_stood))
        g_moved = true, Log("winmode: the first window %dx%d instead of %dx%d, in the middle of the desktop's free area", to.w, to.h, was.w, was.h);
    return true;
}

bool __cdecl SetupScreenHook(HWND wnd, const u8* request, u8* applied)
{
    ++g_setups;
    const bool first = g_first;
    const Size back = g_back;
    g_first = false, g_back = {0, 0};
    if (!request)
        return g_origSetup(wnd, request, applied);
    u8 buf[kSettingsSize];
    memcpy(buf, request, sizeof(buf));
    if (back.w > 0)
        *reinterpret_cast<int*>(buf + kOffW) = back.w, *reinterpret_cast<int*>(buf + kOffH) = back.h, Log("winmode: the resolution before the last display mode: %dx%d", back.w, back.h);
    if (!g_ours && !buf[kOffFullscreen] && !first)
        return g_origSetup(wnd, buf, applied);
    g_picked = {*reinterpret_cast<int*>(buf + kOffW), *reinterpret_cast<int*>(buf + kOffH)};
    if (first)
        chosen::KeepSize(g_picked.w, g_picked.h);
    if (!g_ours && !buf[kOffFullscreen])
        return FirstWindow(wnd, buf, applied);
    if (!g_ours)
    {
        FitMode(wnd, buf);
        return g_origSetup(wnd, buf, applied);
    }
    Request req = {buf[kOffFullscreen] != 0, *reinterpret_cast<int*>(buf + kOffW), *reinterpret_cast<int*>(buf + kOffH)};
    const bool appliedFull = applied ? applied[kOffFullscreen] != 0 : req.fullscreen;
    RECT mon = {};
    const bool haveMon = wnd && MonitorOf(wnd, mon);
    const Setup s = Apply(req, appliedFull, g_started, g_bordered, haveMon ? mon.right - mon.left : 0,
                          haveMon ? mon.bottom - mon.top : 0);
    buf[kOffFullscreen] = s.out.fullscreen ? 1 : 0;
    *reinterpret_cast<int*>(buf + kOffW) = s.out.w;
    *reinterpret_cast<int*>(buf + kOffH) = s.out.h;
    g_borderless = s.borderless;
    if (s.toggled)
        ++g_toggles;
    if (req.fullscreen != s.out.fullscreen || req.w != s.out.w || req.h != s.out.h)
        ++g_rewrites;
    const bool ok = g_origSetup(wnd, buf, applied);
    if (ok)
        g_started = true;
    Log("winmode: display setup %dx%d %s (applied %s)%s -> %dx%d windowed, %s: %s; render %dx%d, applied fullscreen "
        "byte %d",
        req.w, req.h, req.fullscreen ? "fullscreen" : "windowed", appliedFull ? "fullscreen" : "windowed",
        s.toggled ? " = Alt+Enter toggle" : "", s.out.w, s.out.h, s.borderless ? "borderless" : "bordered",
        ok ? "ok" : "FAILED", Mem<int>(exe::ScreenW), Mem<int>(exe::ScreenH), applied ? applied[kOffFullscreen] : -1);
    return ok;
}

void __cdecl WindowStyleHook(HWND wnd, bool fullscreen, int w, int h)
{
    g_origStyle(wnd, fullscreen, w, h);
    if (!g_ours || fullscreen || !g_borderless || w <= 0 || h <= 0)
        return;
    MakeBorderless(wnd, w, h);
}
} // namespace

// Both hooks, once; false: a site is unverified, and neither acts.
static bool Hooked()
{
    static bool tried = false;
    if (!tried)
    {
        tried = true;
        // SetupScreen: mov eax, ds:[imm32] (5 bytes, absolute); WindowStyle: mov al,[esp+8]; sub esp,10h (7 bytes)
        g_origSetup = static_cast<SetupScreenFn>(
            hk::Detour(exe::SetupScreen, reinterpret_cast<void*>(SetupScreenHook), 5, "borderless windowed"));
        g_origStyle = static_cast<WindowStyleFn>(
            hk::Detour(exe::WindowStyle, reinterpret_cast<void*>(WindowStyleHook), 7, "borderless windowed"));
    }
    // A hook without its partner would rewrite a setup without restyling the window (or the reverse): both act or neither.
    return g_origSetup && g_origStyle && exe::WindowedStyle.ok();
}

static bool StartsFullscreen() { return exe::DisplayStart.ok() && *reinterpret_cast<const u8*>(exe::DisplayStart.get()) != 0; }

static void Stand(bool asked)
{
    g_asked = asked, g_ours = asked && Hooked();
    g_started = g_bordered = false; // (the next setup is a first one, no toggle)
    if (!asked && (g_first || g_back.w > 0 || StartsFullscreen()))
        (void)Hooked(); // (FirstWindow, FitMode)
    Log("winmode: %s%s", !asked ? "the display mode is the game's own" : "a borderless window by FLvibed",
        asked && !g_ours ? ": NOT possible here (a site unverified), the game's own display mode" : "");
}

void Install(bool asked, bool first, bool testStart)
{
    g_testStart = testStart;
    g_first = first;
    if (!chosen::SizeBack(g_back.w, g_back.h))
        g_back = {0, 0};
    LogDpi();
    Stand(asked);
}

void Again(bool asked)
{
    Stand(asked);
    const HWND wnd = Mem<HWND>(exe::MainHwnd);
    if (!wnd || !exe::SetupScreen.ok() || !exe::DisplaySettings.ok() || !exe::DisplayStart.ok())
        return Log("winmode: the display NOT set up again: a site unverified; the next start does it");
    u8* const applied = &Mem<u8>(exe::DisplaySettings);
    u8 buf[kSettingsSize];
    memcpy(buf, applied, sizeof(buf));
    buf[kOffFullscreen] = !asked && StartsFullscreen();
    if (g_picked.w > 0)
        *reinterpret_cast<int*>(buf + kOffW) = g_picked.w, *reinterpret_cast<int*>(buf + kOffH) = g_picked.h;
    const bool moved = std::exchange(g_moved, false);
    if (moved) // (the game's own setup sets the size alone)
        SetWindowPos(wnd, nullptr, g_stood.x, g_stood.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
    const bool ok = reinterpret_cast<SetupScreenFn>(exe::SetupScreen.get())(wnd, buf, applied);
    if (ok && !moved && !asked && !applied[kOffFullscreen] && Framed()) // (the last mode covered the screen: its window would stand at that one's corner)
        (void)Centre(wnd, nullptr);
    if (ok && exe::PerfOptionsWrite.ok()) // (as after the start's setup, 0x5B1885: the size in the options is this one)
        hk::Call<void(__cdecl*)(const char*)>(exe::PerfOptionsWrite, "PerfOptions.ini");
    Log("winmode: the display set up again: %s, %dx%d %s", ok ? "ok" : "FAILED", Mem<int>(exe::ScreenW), Mem<int>(exe::ScreenH),
        applied[kOffFullscreen] ? "fullscreen" : "windowed");
}

void Command(const char* args, char* reply, size_t len)
{
    while (args && *args == ' ')
        ++args;
    if (args && strcmp(args, "altenter") == 0)
    {
        // As FLUF's Alt+Enter: a copy of the applied settings, the fullscreen byte flipped, SetupScreen with the game
        // window and the applied settings. Only where FLvibed's rewrite is certain to apply (it never reaches exclusive
        // fullscreen): a background test start, the window FLvibed's, a setup done, the applied settings readable.
        HWND wnd = Mem<HWND>(exe::MainHwnd);
        if (!g_testStart || !g_ours || !g_started || !exe::DisplaySettings.ok() || !wnd)
        {
            sprintf_s(reply, len, "winmode altenter: refused (test start %d, by FLvibed %d, started %d, settings %d)",
                      g_testStart, g_ours, g_started, exe::DisplaySettings.ok());
            return;
        }
        u8* applied = &Mem<u8>(exe::DisplaySettings);
        u8 buf[kSettingsSize];
        memcpy(buf, applied, sizeof(buf));
        buf[kOffFullscreen] ^= 1;
        const bool ok = SetupScreenHook(wnd, buf, applied);
        sprintf_s(reply, len, "winmode altenter: setup %s, now %s", ok ? "ok" : "FAILED",
                  g_bordered ? "bordered" : "borderless");
        return;
    }
    HWND wnd = Mem<HWND>(exe::MainHwnd);
    RECT wr = {}, cr = {}, mon = {};
    LONG style = 0;
    if (wnd)
    {
        GetWindowRect(wnd, &wr);
        GetClientRect(wnd, &cr);
        style = GetWindowLongA(wnd, GWL_STYLE);
        MonitorOf(wnd, mon);
    }
    // GetDpiForWindow is Windows 10 1607+: resolved at run time, never imported (an import of it kept the whole DLL from
    // loading on Windows 7 - a player report)
    typedef UINT(WINAPI * DpiForWindowFn)(HWND);
    static const auto dpiForWindow =
        reinterpret_cast<DpiForWindowFn>(GetProcAddress(GetModuleHandleA("user32.dll"), "GetDpiForWindow"));
    sprintf_s(reply, len,
              "winmode: by %s, fullscreen flag %d\ngame windowed style 0x%08X\ndpi start %d now %d (window %u)\n"
              "state: %s, %s; setups %u rewrites %u toggles %u styled %u\n"
              "window (%d,%d %dx%d) client %dx%d style 0x%08X; monitor (%d,%d %dx%d); render %dx%d",
              g_ours ? "flvibed" : g_asked ? "the game (FLvibed's borderless not possible)" : "the game",
              exe::DisplaySettings.ok() ? (&Mem<u8>(exe::DisplaySettings))[kOffFullscreen] : -1,
              exe::WindowedStyle.ok() ? Mem<u32>(exe::WindowedStyle, 1) : 0, g_dpiStart, g_dpiNow, wnd && dpiForWindow ? dpiForWindow(wnd) : 0, g_started ? "started" : "not started",
              g_bordered ? "bordered" : (g_borderless ? "borderless" : "game's"), g_setups, g_rewrites, g_toggles,
              g_styled, static_cast<int>(wr.left), static_cast<int>(wr.top), static_cast<int>(wr.right - wr.left),
              static_cast<int>(wr.bottom - wr.top), static_cast<int>(cr.right), static_cast<int>(cr.bottom),
              static_cast<u32>(style), static_cast<int>(mon.left), static_cast<int>(mon.top),
              static_cast<int>(mon.right - mon.left), static_cast<int>(mon.bottom - mon.top), Mem<int>(exe::ScreenW),
              Mem<int>(exe::ScreenH));
}
} // namespace winmode
