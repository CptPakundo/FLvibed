// The player's field of view in the flight cameras (fov.h; the rules in core\game\fov_rules.h).
#include "fov.h"

#include "camerasread.h"
#include "chasecam.h"
#include "flexe.h"
#include "game/fov_rules.h"
#include "hook.h"
#include "log.h"
#include "settings_bus.h"
#include "viewfit.h"
#include "viewfit_rules.h"

extern "C" const SettingsBus* flv_settings_bus(); // core\settings_bus.cpp

namespace fov
{
namespace
{
bool g_on = false, g_refused = false;
bool g_read = false; // cameras.ini has been read: until then the cameras hold what they were built with
uintptr_t g_set = 0;
// Per flown camera: the angle its owner gave it, and what FLvibed left there (0 = the owner's stands).
float g_base[viewfit::kFlownCameras] = {}, g_wrote[viewfit::kFlownCameras] = {};

float& HalfOf(uintptr_t cam) { return *reinterpret_cast<float*>(cam + 0x98); }
// The chase camera's own half-angle on this screen, without the setting.
float ChaseOwn() { return viewfit::Active() ? viewfit::ChaseOwn() : g_base[viewfit::kChase]; }

float Setting()
{
    char v[32];
    const SettingsBus* bus = flv_settings_bus();
    return bus && bus->Get("Controller", "fov", v, sizeof(v)) ? static_cast<float>(atof(v)) : fovrules::kGames;
}

// What FLvibed wrote taken back, where it still stands: all the flown cameras widen together or none does.
void PutBack()
{
    for (int i = 0; i < viewfit::kFlownCameras; ++i)
    {
        const uintptr_t cam = g_set + viewfit::kSetCameras[i];
        float found = 0.0f;
        if (g_wrote[i] != 0.0f && HalfOf(cam) == g_wrote[i])
            SetHalf(static_cast<unsigned>(cam), g_base[i], &found);
        g_wrote[i] = 0.0f;
    }
}

// The cameras just read: their owner's angles stand in them (a camera the file does not name keeps FLvibed's).
void AfterRead()
{
    g_read = true;
    if (viewfit::Active())
        return; // the original 1.1: the view fit writes them, with Acting's factor in its own angle
    for (int i = 0; i < viewfit::kFlownCameras; ++i)
    {
        const float now = HalfOf(g_set + viewfit::kSetCameras[i]);
        if (fovrules::Angle(now) && (g_wrote[i] == 0.0f || now != g_wrote[i]))
            g_base[i] = now, g_wrote[i] = 0.0f;
    }
    const float act = Acting(g_base[viewfit::kChase]);
    for (int i = 0; i < viewfit::kFlownCameras; ++i)
    {
        const float want = fovrules::Half(g_base[i], act);
        if (!fovrules::Angle(g_base[i]) || want == HalfOf(g_set + viewfit::kSetCameras[i]))
            continue; // at the game's own setting: nothing is written
        float found = 0.0f;
        if (!SetHalf(static_cast<unsigned>(g_set + viewfit::kSetCameras[i]), want, &found))
        {
            Refuse(viewfit::kSetCameraNames[i], want, found);
            PutBack();
            return;
        }
        g_wrote[i] = act == fovrules::kGames ? 0.0f : found;
    }
}

// The one test of who holds the cameras. An owner that answers the game's read after FLvibed's own read-back is seen here: the
// chase camera's resting angle (+0xC8, which nothing but its setter writes; a jump tunnel moves +0x98 alone) is not what was left.
fovrules::Cams Look()
{
    const float left = viewfit::Active() ? viewfit::ChaseLeft() : g_wrote[viewfit::kChase];
    if (g_on && g_read && !g_refused && left != 0.0f && !chasecam::HoldsRest() && Acting(ChaseOwn()) != fovrules::kGames)
    {
        const float rests = *reinterpret_cast<float*>(g_set + viewfit::kSetCameras[viewfit::kChase] + 0xC8);
        if (!fovrules::Took(left, rests))
        {
            Refuse(viewfit::kSetCameraNames[viewfit::kChase], left, rests);
            viewfit::Active() ? viewfit::DropFov() : PutBack();
        }
    }
    return fovrules::StateOf(g_on, g_read, g_refused);
}
} // namespace

void Install()
{
    g_set = exe::CameraSet.ok() ? exe::CameraSet.get() : 0;
    // the set's layout, checked against the cameras the getters name (as viewfit::Install does)
    if (!g_set || !exe::CamTurret.ok() || !exe::CamCutscene.ok() || g_set + 0x3C8 != exe::CamTurret.get() ||
        g_set + 0x760 != exe::CamCutscene.get())
    {
        Log("field of view: off (the flight cameras are not where this FLvibed knows them)");
        return;
    }
    g_on = camerasread::Add(AfterRead);
    if (!g_on)
        Log("field of view: off (the cameras' read could not be hooked)");
}

float Acting(float chase) { return g_on && !g_refused ? fovrules::Acting(Setting(), chase) : fovrules::kGames; }

bool SetHalf(unsigned cam, float half, float* found)
{
    // the camera's own property setter (vt+0x4C, as cameras.ini's reader calls it): "fovx" sets +0x98 and the scales, and a
    // game camera re-caches its resting angle +0xC8 (0x51B3F0), which the jump tunnel's draw restores (0x51C252). The game
    // reads the number with atof, which ends at the "!"; JFLP takes a number with "!" as it stands (jflp.c Fovx).
    typedef bool(__thiscall * SetPropFn)(void* cam, const char* name, const char* value);
    char value[32];
    sprintf_s(value, "%.6f!", 2.0 * static_cast<double>(half));
    const SetPropFn set = reinterpret_cast<SetPropFn>((*reinterpret_cast<void***>(cam))[0x4C / 4]);
    const bool said = set && set(reinterpret_cast<void*>(cam), "fovx", value);
    *found = HalfOf(cam);
    return said && fovrules::Took(half, *found);
}

void Refuse(const char* camera, float asked, float found)
{
    if (!g_refused)
        Log("field of view: the %s camera was asked for %.3f and holds %.3f: another mod sets the camera's angle, so the setting does nothing",
            camera, asked, found);
    g_refused = true;
}

fovrules::Cams Cameras(float* own)
{
    const fovrules::Cams c = Look();
    *own = c == fovrules::Cams::Off || !g_read ? 0.0f : ChaseOwn();
    return c;
}

void Status(char* out, size_t len)
{
    const uintptr_t chase = g_set + viewfit::kSetCameras[viewfit::kChase];
    const char* state = fovrules::kCamsNames[static_cast<int>(Look())];
    const auto half = [](int i) { return g_set ? HalfOf(g_set + viewfit::kSetCameras[i]) : 0.0f; };
    sprintf_s(out, len, "field of view: %s, setting %.1f, writer %s; chase half %.3f, own %.3f, resting %.3f; cockpit %.3f turret %.3f rear %.3f",
              state, Setting(), viewfit::Active() ? "view fit" : "fov", half(viewfit::kChase), ChaseOwn(),
              g_set ? *reinterpret_cast<float*>(chase + 0xC8) : 0.0f, half(0), half(2), half(3));
}
} // namespace fov
