// FLvibed - the setting `fov` on the logic's side (fov.h).
#include "game/fov.h"

#include "flexe.h"
#include "game/coreframe.h"
#include "game/fl.h"
#include "game/hostcalls.h"
#include "game/world_objects.h"
#include "hook.h"
#include "log.h"

namespace fov
{
static float g_asked = -1.0f; // the setting the cameras were last read with
static bool g_dead = false;   // the read faulted: not asked for again this session

// The Display module's word on the cameras (fov_rules.h Cams); `own`: the chase camera's own half-angle, 0 unread.
static fovrules::Cams Ask(float* own)
{
    *own = 0.0f;
    return hostcalls::g.FlightCameras ? hostcalls::g.FlightCameras(own) : fovrules::Cams::Off;
}

static bool Read()
{
    __try
    {
        hk::Call<void(__thiscall*)(uintptr_t)>(exe::CamerasRead, exe::CameraSet.get());
        return true;
    }
    __except (space::AccessViolation(GetExceptionCode()))
    {
        return false;
    }
}

void Frame()
{
    const float want = coreframe::opts.fov;
    if (want == g_asked)
        return;
    const bool first = g_asked < 0.0f;
    g_asked = want;
    float own = 0.0f;
    // the start, or cameras unread: the entry to space reads them with the setting. A change of the screen's size: their fitter does.
    if (first || g_dead || Ask(&own) != fovrules::Cams::Ours)
        return;
    if (!exe::CamerasRead.ok() || !exe::CameraSet.ok() || !Read())
    {
        g_dead = true;
        Log("field of view: the game's read of cameras.ini failed: not asked for again this session");
        return;
    }
    Ask(&own); // (whoever answers the read after the module's own look is found now, not when the page opens)
}

View Now()
{
    View v;
    float own = 0.0f;
    v.state = Ask(&own);
    if (g_dead)
        v.state = fovrules::Cams::Off;
    v.own = fovrules::Own(own, fl::ScreenWidth(), fl::ScreenHeight());
    v.highest = fovrules::Highest(v.own);
    return v;
}

std::string Caption(float setting)
{
    const float own = Now().own;
    return std::to_string(fovrules::Shown(fovrules::Half(own, fovrules::Acting(setting, own)))) + "\xC2\xB0" +
           (setting == fovrules::kGames ? " (GAME'S OWN)" : "");
}
} // namespace fov
