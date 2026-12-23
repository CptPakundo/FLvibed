// The 3D views' field of view kept at 4:3's height wider than 4:3, where no other plugin does it (viewfit.h; the rules in
// viewfit_rules.h).
#include "viewfit.h"

#include "flexe.h"
#include "fov.h"
#include "game/fov_rules.h"
#include "hook.h"
#include "log.h"
#include "viewfit_rules.h"

namespace viewfit
{
namespace
{
bool g_installed = false, g_active = false;
char g_why[160] = "not installed (the interface fit is not FLvibed's)";
int g_w = 0, g_h = 0, g_applied = 0;
uintptr_t g_set = 0;
// Per flight camera: the 4:3 half-angle it means (the game's or its cameras.ini's value) and what FLvibed left at +0x98.
float g_base[kSetCameraCount] = {}, g_wrote[kSetCameraCount] = {};
bool g_camOk = true;
float g_fov = fovrules::kGames; // the player's `fov` as it acts on this screen
// The room camera's last angle through the hook: the game's (4:3) and the fitted one it got.
float g_roomIn = 0, g_roomOut = 0;
float g_cinema = 0; // what FLvibed wrote (0 = nothing)
double g_lod = 0;

template <class T> T& At(uintptr_t va) { return *reinterpret_cast<T*>(va); }

// The player's `fov` taken out of the flown cameras that still hold what FLvibed wrote: fitted to the screen alone.
void TakeOutFov()
{
    g_fov = fovrules::kGames;
    for (int i = 0; i < kFlownCameras; ++i)
    {
        const uintptr_t cam = g_set + kSetCameras[i];
        const float fit = FitHalf(g_base[i], g_w, g_h);
        float found = 0.0f;
        if (g_wrote[i] != 0.0f && At<float>(cam + 0x98) == g_wrote[i] && fit != g_wrote[i])
            g_wrote[i] = fov::SetHalf(static_cast<unsigned>(cam), fit, &found) ? found : 0.0f;
    }
}

// Fitted to the screen, and the views the player flies in widened or narrowed by their `fov`: one write for both (fov.h).
void FitFlightCameras()
{
    if (!g_set || !g_camOk)
        return;
    for (int i = 0; i < kSetCameraCount; ++i)
    {
        const float now = At<float>(g_set + kSetCameras[i] + 0x98);
        if (now > 0.0f && now < 90.0f && (g_wrote[i] == 0.0f || now != g_wrote[i]))
            g_base[i] = now; // the game or cameras.ini put its own (4:3) value there
    }
    g_fov = fov::Acting(ChaseOwn());
    for (int i = 0; i < kSetCameraCount; ++i)
    {
        const uintptr_t cam = g_set + kSetCameras[i];
        const float now = At<float>(cam + 0x98);
        if (!(now > 0.0f && now < 90.0f))
            continue; // not a built camera: left alone
        const float fit = FitHalf(g_base[i], g_w, g_h), want = i < kFlownCameras ? fovrules::Half(fit, g_fov) : fit;
        float found = now;
        if (want != now && !fov::SetHalf(static_cast<unsigned>(cam), want, &found))
        {
            Log("view fit: the %s camera was asked for %.3f and holds %.3f: left so", kSetCameraNames[i], want, found);
            g_wrote[i] = 0;
            if (want != fit)
            {
                fov::Refuse(kSetCameraNames[i], want, found);
                TakeOutFov(); // (the ones before it; the ones after it are fitted alone from here)
            }
            continue;
        }
        g_wrote[i] = found;
    }
}

// The LOD ranges' tangent, with the player's `fov` in it: a model switches detail at the same size on the screen. The game's
// own value, or the one FLvibed wrote last: anything else is another plugin's (left alone; the cinematic ratio too).
void FitLod()
{
    if (!exe::LodFovTan.ok())
        return;
    double& t = Mem<double>(exe::LodFovTan);
    if (!(std::fabs(t - kLodTan43) < 1e-12 || (g_lod != 0.0 && t == g_lod)))
        return;
    const double want = LodTan(g_w, g_h) * fovrules::Factor(g_fov);
    if (t != want)
        hk::Write(exe::LodFovTan.get(), &want, sizeof(want));
    g_lod = want;
}

void FitRatios()
{
    if (exe::CinematicAspect.ok())
    {
        float& r = Mem<float>(exe::CinematicAspect);
        if (r == kCinema43 || (g_cinema != 0.0f && r == g_cinema))
        {
            const float want = CinemaRatio(g_w, g_h);
            if (r != want)
                hk::Write(exe::CinematicAspect.get(), &want, sizeof(want));
            g_cinema = want;
        }
    }
    FitLod();
}

// The room / script camera (FRoomCamera). Its half-angle +0x14 stays the game's 4:3 one - what its getter (vt+0x18) hands
// back, so the game's own copies (a camera move's start 0x44BA60, a scene's saved camera 0x455290, ...) and the Thorn pool's
// values stay in one measure - while its projection (the tangents +0x24 / +0x28, the aspect +0x2C, the scales) is the fitted
// one. The game rebuilds the tangents from +0x14 in three places: the angle's setter (0x556CE0), the near setter (0x556E00)
// and the letterbox (0x41A140); each is followed by the fitted rebuild. Only a camera spanning the screen's width (a room
// camera always does; the letterbox keeps the width).
typedef void(__cdecl* RoomFovFn)(void* cam, float half);
typedef void(__cdecl* RoomNearFn)(void* cam, float zNear);
typedef void(__cdecl* RoomLetterboxFn)(void* cam, float dt);
RoomFovFn g_origRoomFov = nullptr;
RoomNearFn g_origRoomNear = nullptr;
RoomLetterboxFn g_origRoomLetterbox = nullptr;

bool SpansWidth(void* cam)
{
    typedef const int*(__stdcall * RectFn)(void*);
    const int* r = reinterpret_cast<RectFn>((*reinterpret_cast<void***>(cam))[0x14 / 4])(cam);
    return r && r[2] - r[0] + 1 == g_w;
}

// The fitted projection for the camera's 4:3 angle (+0x14), unless it already has it.
void Refit(void* cam)
{
    if (!g_active || !cam || !Wider(g_w, g_h))
        return;
    const uintptr_t c = reinterpret_cast<uintptr_t>(cam);
    const float half43 = At<float>(c + 0x14), fit = FitHalf(half43, g_w, g_h);
    if (fit == half43)
        return;
    const double rad = 3.14159265358979323846 / 180.0, want = std::tan(fit * rad);
    if (std::fabs(At<float>(c + 0x24) - want) <= 1e-6 * want || !SpansWidth(cam))
        return; // (every frame through the letterbox's step: the cheap test first)
    g_origRoomFov(cam, fit);
    At<float>(c + 0x14) = half43;
}

void __cdecl RoomFovHook(void* cam, float half)
{
    g_origRoomFov(cam, half); // the game's own first (its +0x14 = half)
    Refit(cam);
    g_roomIn = half, g_roomOut = g_active ? FitHalf(half, g_w, g_h) : half;
}
void __cdecl RoomNearHook(void* cam, float zNear)
{
    g_origRoomNear(cam, zNear);
    Refit(cam);
}
void __cdecl RoomLetterboxHook(void* cam, float dt)
{
    g_origRoomLetterbox(cam, dt);
    Refit(cam);
}

// Another plugin fits the views if the cameras' fovx read or JFLP's thorn.dll sites are not the files' own bytes.
bool SitesAreGames(char* why, size_t len)
{
    const u8* file = hk::OriginalAt(exe::CamFovxRead.get(), 6);
    if (!file || memcmp(file, reinterpret_cast<const void*>(exe::CamFovxRead.get()), 6) != 0)
    {
        sprintf_s(why, len, "the cameras' fovx read at 0x%06X is not the game's (another plugin fits the angle)",
                  static_cast<u32>(exe::CamFovxRead.get()));
        return false;
    }
    const uintptr_t thorn = reinterpret_cast<uintptr_t>(GetModuleHandleA("thorn.dll"));
    for (const ThornSite& s : kThornSites)
    {
        const u8* orig = thorn ? hk::OriginalAt(thorn + s.rva, s.len) : nullptr;
        if (!orig || memcmp(orig, reinterpret_cast<const void*>(thorn + s.rva), s.len) != 0)
        {
            sprintf_s(why, len, "thorn.dll+0x%X is not the file's (another plugin fits the scripts' cameras)", s.rva);
            return false;
        }
    }
    return true;
}
} // namespace

void Install()
{
    if (!exe::CameraSet.ok() || !exe::CamFovxRead.ok() || !exe::RoomCamSetFov.ok() || !exe::RoomCamSetNear.ok() || !exe::RoomLetterbox.ok() ||
        !exe::CinematicAspect.ok() || !exe::LodFovTan.ok() || !exe::CamTurret.ok() || !exe::CamCutscene.ok() ||
        !exe::CamDocking.ok())
    {
        sprintf_s(g_why, "off (a symbol unverified)");
        Log("view fit: %s", g_why);
        return;
    }
    char why[160];
    if (!SitesAreGames(why, sizeof(why)))
    {
        sprintf_s(g_why, "left to another plugin: %s", why);
        Log("view fit: %s", g_why);
        return;
    }
    g_set = exe::CameraSet.get();
    // the set's layout, checked against the cameras the getters name
    g_camOk = g_set + 0x3C8 == exe::CamTurret.get() && g_set + 0x760 == exe::CamCutscene.get() && g_set + 0xA9C == exe::CamDocking.get();
    if (!g_camOk)
        Log("view fit: the camera set's layout differs (turret 0x%08X cutscene 0x%08X docking 0x%08X): flight cameras left alone",
            static_cast<u32>(exe::CamTurret.get()), static_cast<u32>(exe::CamCutscene.get()), static_cast<u32>(exe::CamDocking.get()));
    // the three together or none (a rebuild left unhooked would show the 4:3 picture until the next set)
    g_origRoomFov = static_cast<RoomFovFn>(hk::Detour(exe::RoomCamSetFov, reinterpret_cast<void*>(RoomFovHook), 6, "view fit"));
    if (g_origRoomFov)
        g_origRoomNear = static_cast<RoomNearFn>(hk::Detour(exe::RoomCamSetNear, reinterpret_cast<void*>(RoomNearHook), 8, "view fit"));
    if (g_origRoomNear)
        g_origRoomLetterbox =
            static_cast<RoomLetterboxFn>(hk::Detour(exe::RoomLetterbox, reinterpret_cast<void*>(RoomLetterboxHook), 5, "view fit"));
    if (!g_origRoomLetterbox)
    {
        // the hooks that went in stay as pass-throughs (g_active false): nothing of the game's changes
        sprintf_s(g_why, "off (the room camera's setters could not be hooked)");
        Log("view fit: %s", g_why);
        return;
    }
    g_installed = g_active = true;
    strcpy_s(g_why, "");
    Log("view fit: installed (every 3D view keeps 4:3's vertical angle at every display mode wider than 4:3)");
}

void Apply(int w, int h)
{
    if (!g_active)
        return;
    g_w = w, g_h = h;
    FitFlightCameras();
    FitRatios();
    ++g_applied;
    Log("view fit: %dx%d -> tangents x %.4f (chase 35 -> %.3f), cinematic ratio %.4f, LOD tan %.4f", w, h, Factor(w, h),
        FitHalf(35.0f, w, h), g_cinema, g_lod);
}

bool RefitCinema()
{
    if (!g_active || !exe::CinematicAspect.ok() || g_w <= 0 || g_h <= 0)
        return false;
    const float want = CinemaRatio(g_w, g_h);
    if (Mem<float>(exe::CinematicAspect) != want && !hk::Write(exe::CinematicAspect.get(), &want, sizeof(want)))
        return false;
    g_cinema = want;
    return true;
}

void AfterCamerasRead()
{
    if (!g_active)
        return;
    FitFlightCameras();
    FitLod(); // (the setting may have changed)
}

bool Active() { return g_active && g_set && g_camOk; }

float ChaseOwn() { return FitHalf(g_base[kChase], g_w, g_h); }

float ChaseLeft() { return g_wrote[kChase]; }

void DropFov()
{
    TakeOutFov();
    FitLod();
}

void Withdraw()
{
    if (!g_installed || !g_active)
        return;
    g_active = false;
    strcpy_s(g_why, "left to another plugin (the interface fit yielded)");
    Log("view fit: %s", g_why);
}

void Status(char* out, size_t len)
{
    const float chase = g_set && g_camOk ? At<float>(g_set + 0x1B0 + 0x98) : 0.0f;
    sprintf_s(out, len, "view fit: %s%s%s%s %dx%d, chase half %.3f (4:3 %.3f), room %.3f -> %.3f, cinematic %.4f, applied %d",
              g_active ? "flvibed" : "off", g_why[0] ? " (" : "", g_why, g_why[0] ? ")" : "", g_w, g_h, chase, g_base[1],
              g_roomIn, g_roomOut, g_cinema, g_applied);
}
} // namespace viewfit
