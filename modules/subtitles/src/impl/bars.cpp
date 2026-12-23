// FLvibed Subtitles: the cutscene bars' step (bars.h): exe::CinematicAspect kept to cutscene_bars, handed back to its owner.
#include "bars.h"

#include "clock.h"
#include "flexe.h"
#include "hook.h"
#include "log.h"

#include <cmath>
#include <cstdio>

namespace bars
{
static State g_state;
static bool g_yieldLogged = false;
static char g_report[240];

static float ScreenAspect(int& w, int& h)
{
    w = exe::ScreenW.ok() ? Mem<int>(exe::ScreenW) : 0, h = exe::ScreenH.ok() ? Mem<int>(exe::ScreenH) : 0;
    // A as the letterbox steps compute it: (float)(int)W / (float)(int)H
    return w > 0 && h > 0 ? static_cast<float>(w) / static_cast<float>(h) : 0.0f;
}

void Step(bool barsOn, bool (*refit)())
{
    if (!exe::CinematicAspect.ok() || !exe::ScreenW.ok() || !exe::ScreenH.ok())
        return;
    int w = 0, h = 0;
    const float a = ScreenAspect(w, h);
    const float was = Mem<float>(exe::CinematicAspect);
    float value = was;
    const Act act = Next(g_state, barsOn, was, a, flclock::WallSec(), value);
    if (g_state.yielded && !g_yieldLogged)
        Log("cutscene bars: another writer keeps changing the cinematic aspect (%.4f now): left to it", was);
    g_yieldLogged = g_state.yielded;
    if (act == kNone)
        return;
    if (act == kGiveBack && refit && refit())
    {
        Log("cutscene bars on: the cinematic aspect handed back to the view fit (%.4f -> %.4f, screen %dx%d)", was,
            Mem<float>(exe::CinematicAspect), w, h);
        return;
    }
    if (hk::Write(exe::CinematicAspect.get(), &value, sizeof(value)))
        Log("cutscene bars %s: cinematic aspect %.4f -> %.4f (screen %dx%d)", barsOn ? "on" : "off", was, value, w, h);
    else
    {
        g_state.wrote = false; // nothing changed: K stays the owner's
        Log("cutscene bars: the cinematic aspect could not be written: left as it is");
    }
}

void Restore(bool (*refit)())
{
    if (g_state.wrote)
        Step(true, refit);
}

const char* Report()
{
    int w = 0, h = 0;
    const float a = ScreenAspect(w, h);
    const float k = exe::CinematicAspect.ok() ? Mem<float>(exe::CinematicAspect) : 0.0f;
    const float amount = exe::LetterboxAmount.ok() ? Mem<float>(exe::LetterboxAmount) : 0.0f;
    const float framed = a + (k - a) * amount;
    // the bar as the letterbox steps compute it (0x41A207) at this amount
    const int bar = framed > 0.0f ? static_cast<int>(std::floor((h - w / framed) * 0.5f + 0.5f)) : 0;
    sprintf_s(g_report,
              "cinematic aspect %.4f, screen %dx%d (aspect %.4f), letterbox amount %.2f -> bar %d px, written here %s, theirs "
              "%.4f%s",
              k, w, h, a, amount, bar, g_state.wrote ? "yes" : "no", g_state.theirs, g_state.yielded ? ", left to another writer" : "");
    return g_report;
}
} // namespace bars
