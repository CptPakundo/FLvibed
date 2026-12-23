// FLvibed - the borderless window the install has not itself. The pure decisions of winmode.cpp, header only; unit test tests\unit\winmode_test.cpp. docs\game\engine.md "Window mode path".
//
// Whether one is asked for is the choice display_mode's (core\game\choices\rows.h: the player's pick, or the original game's default); an
// install made borderless by its own setup, fullscreen and the bordered window are the game's own code, with nothing of this in it.
// While FLvibed provides it, every display setup the game asks for (its start, the Options screen, FLUF's Alt+Enter)
// becomes a windowed one - never exclusive fullscreen - at the monitor's size, and the window loses its frame. A request
// whose fullscreen byte differs from the applied settings' is a mode toggle (FLUF's Alt+Enter flips a copy of the
// applied settings): after the first setup it switches between the borderless window and the game's bordered one.
#pragma once
#include <cstdlib>
#include <vector>

namespace winmode
{
struct Request
{
    bool fullscreen;
    int w, h;
};

struct Setup
{
    Request out;    // what the game's SetupScreen gets
    bool borderless; // the window loses its frame after the game's own style call
    bool toggled;    // this request was a mode toggle (Alt+Enter)
};

// One display setup while FLvibed provides borderless. `bordered` = the toggle's state (kept by the caller), `started` =
// a setup already succeeded (the first one is never a toggle), `appliedFullscreen` = the applied settings' fullscreen
// byte, monW / monH = the size of the monitor the window is on (0 = unknown: the request's size is kept).
inline Setup Apply(const Request& req, bool appliedFullscreen, bool started, bool& bordered, int monW, int monH)
{
    Setup s = {req, false, false};
    if (started && req.fullscreen != appliedFullscreen)
    {
        bordered = !bordered;
        s.toggled = true;
    }
    s.out.fullscreen = false;
    s.borderless = !bordered;
    if (s.borderless && monW > 0 && monH > 0)
        s.out.w = monW, s.out.h = monH;
    return s;
}

// The fullscreen mode for a size: itself where the monitor has it; the monitor's own for the size Windows' scaling shows it at (`seen`); else
// the nearest, of the same shape before another.
struct Size
{
    int w, h;
};
inline Size Nearest(const std::vector<Size>& modes, Size want, Size seen, Size native)
{
    const Size aim = want.w == seen.w && want.h == seen.h ? native : want;
    Size best = want;
    int off = -1;
    for (const Size& m : modes)
    {
        const bool shape = std::abs(m.w * aim.h - aim.w * m.h) * 100 <= aim.w * m.h;
        const int far = std::abs(m.w - aim.w) + std::abs(m.h - aim.h) + (shape ? 0 : 100000);
        if (m.w == want.w && m.h == want.h)
            return want;
        if (off < 0 || far < off)
            best = m, off = far;
    }
    return best;
}

// The first bordered window: a size with no room on the desktop (`free`: what a window's inside can have there) shrinks to it in its own shape.
inline Size FitWindow(Size want, Size free)
{
    if (want.w <= 0 || want.h <= 0 || free.w <= 0 || free.h <= 0 || (want.w <= free.w && want.h <= free.h))
        return want;
    const bool byHeight = static_cast<long long>(want.w) * free.h < static_cast<long long>(free.w) * want.h;
    const Size to = byHeight ? Size{static_cast<int>(static_cast<long long>(want.w) * free.h / want.h), free.h} : Size{free.w, static_cast<int>(static_cast<long long>(want.h) * free.w / want.w)};
    return {to.w & ~1, to.h & ~1};
}

// Where the borderless window goes: the monitor's rectangle when the buffer is its size, else centred on it.
struct Rect
{
    int x, y, w, h;
};
inline Rect Place(int monX, int monY, int monW, int monH, int w, int h)
{
    if (w >= monW && h >= monH)
        return {monX, monY, monW, monH};
    return {monX + (monW - w) / 2, monY + (monH - h) / 2, w, h};
}
} // namespace winmode
