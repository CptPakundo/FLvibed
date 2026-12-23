// The interface fitted to the screen's height where no other plugin does it (interfacefit.h; the rules in interfacefit_rules.h,
// the sites in interfacefit_sites.h).
#include "interfacefit.h"

#include "camerasread.h"
#include "flexe.h"
#include "hook.h"
#include "interfacefit_rules.h"
#include "interfacefit_sites.h"
#include "log.h"
#include "viewfit.h"

namespace interfacefit
{
namespace
{
enum class State
{
    Off,     // never installed: the call site or a symbol unverified
    Yielded, // another plugin fits the interface (or a site differs): nothing of the game's is touched
    Waiting, // the call is ours, the first display mode not set yet
    Active   // fitting
};
const char* StateName(State s)
{
    switch (s)
    {
    case State::Off: return "off";
    case State::Yielded: return "another plugin's or the game's";
    case State::Waiting: return "flvibed (waiting for the first display mode)";
    default: return "flvibed";
    }
}

State g_state = State::Off;
char g_why[160] = "not installed";
uintptr_t g_site = 0, g_next = 0; // the call at 0x424AD4 and where it went before FLvibed
// What the game's width reads read once redirected (JFLP's width43), and the nav map's 4:3 angle.
u32 g_width43 = 0;
float g_fov43 = kFov43;
bool g_redirected = false;
bool g_groupOk[kShiftGroups] = {};
double g_orig[sizeof(kShiftSites) / sizeof(kShiftSites[0])] = {};
int g_w = 0, g_h = 0, g_applied = 0;
float g_fov = kFov43, g_dx = 0;

template <class T> T At(uintptr_t va) { return *reinterpret_cast<const T*>(va); }

bool WidthSiteIsGames(const WidthSite& s)
{
    const u8* p = reinterpret_cast<const u8*>(s.va);
    return p[-2] == s.op[0] && p[-1] == s.op[1] && At<u32>(s.va) == static_cast<u32>(exe::ScreenW.get());
}
bool WidthSiteIsOurs(const WidthSite& s) { return At<u32>(s.va) == static_cast<u32>(reinterpret_cast<uintptr_t>(&g_width43)); }

// Every site holds the game's own value (before the first fit), or what FLvibed wrote (after it). Anything else: another
// plugin fits the interface (JFLP and FLUF write the same sites) -> yield. `why` names the first difference.
bool SitesAreGamesOrOurs(char* why, size_t len)
{
    for (const WidthSite& s : kWidthSites)
        if (!(g_redirected ? WidthSiteIsOurs(s) : WidthSiteIsGames(s)))
        {
            sprintf_s(why, len, "the width read at 0x%06X is not the game's (another plugin fits the interface)", s.va);
            return false;
        }
    if (At<u8>(kFovPush) != 0x68 || (!g_redirected && At<u32>(kFovPush + 1) != kFovBits))
    {
        sprintf_s(why, len, "the UI camera's angle at 0x%06X is not the game's", kFovPush);
        return false;
    }
    const uintptr_t navOperand = At<u32>(kNavFovLoad + 2);
    const uintptr_t navGame = exe::UiCamera.get() + kUiCameraFovOffset;
    if (At<u8>(kNavFovLoad) != 0xD9 || At<u8>(kNavFovLoad + 1) != 0x05 ||
        navOperand != (g_redirected ? reinterpret_cast<uintptr_t>(&g_fov43) : navGame))
    {
        sprintf_s(why, len, "the nav map's angle read at 0x%06X is not the game's", kNavFovLoad);
        return false;
    }
    if (!g_redirected && At<double>(kBarWidth) != kBar43)
    {
        sprintf_s(why, len, "the gauges' bar width at 0x%06X is not the game's", kBarWidth);
        return false;
    }
    return true;
}

// HUD Shift's groups: a group moves only if every one of its sites holds vanilla's value (read once, kept as the original).
void ReadShiftOriginals()
{
    for (bool& ok : g_groupOk)
        ok = true;
    int i = 0;
    for (const ShiftSite& s : kShiftSites)
    {
        const double v = s.isDouble ? At<double>(s.va) : At<float>(s.va);
        g_orig[i++] = v;
        if (!(std::fabs(v - s.original) < 5e-5))
            g_groupOk[s.group] = false;
    }
    char bad[64] = "";
    for (int g = 0; g < kShiftGroups; ++g)
        if (!g_groupOk[g] && strlen(bad) < sizeof(bad) - 4)
            sprintf_s(bad + strlen(bad), sizeof(bad) - strlen(bad), " %d", g);
    if (bad[0])
        Log("interface fit: HUD groups left where the game puts them (a value differs from vanilla 1.1's):%s", bad);
}

bool WriteU32(uintptr_t va, u32 v) { return hk::Write(va, &v, sizeof(v)); }

void Apply()
{
    const int w = Mem<int>(exe::DisplaySettings, 8), h = Mem<int>(exe::DisplaySettings, 0xC);
    if (w <= 0 || h <= 0)
        return;
    char why[160];
    if (!SitesAreGamesOrOurs(why, sizeof(why)))
    {
        g_state = State::Yielded;
        strcpy_s(g_why, why);
        Log("interface fit: left to the game / another plugin: %s", why);
        viewfit::Withdraw();
        return;
    }
    if (!g_redirected)
    {
        ReadShiftOriginals();
        g_width43 = static_cast<u32>(w);
        bool ok = true;
        for (const WidthSite& s : kWidthSites)
            ok &= WriteU32(s.va, static_cast<u32>(reinterpret_cast<uintptr_t>(&g_width43)));
        ok &= WriteU32(kNavFovLoad + 2, static_cast<u32>(reinterpret_cast<uintptr_t>(&g_fov43)));
        g_redirected = true;
        if (!ok)
            Log("interface fit: a site could not be written");
    }
    g_w = w, g_h = h, g_fov = CameraFov(w, h), g_dx = ShiftDx(w, h);
    g_width43 = static_cast<u32>(Width43(w, h));
    hk::Write(kFovPush + 1, &g_fov, sizeof(g_fov));                // the camera's build at the start (0x59D5A0)
    if (exe::UiCamera.ok() && Mem<float>(exe::UiCamera, 0x70) > 0) // built already: SetupScreen re-rects it next (0x59DCC0)
        Mem<float>(exe::UiCamera, kUiCameraFovOffset) = g_fov;
    const double bar = BarWidth(w, h);
    hk::Write(kBarWidth, &bar, sizeof(bar));
    int i = 0, moved = 0;
    for (const ShiftSite& s : kShiftSites)
    {
        const double v = g_orig[i++] + (g_groupOk[s.group] ? s.side * static_cast<double>(g_dx) * s.scale : 0.0);
        if (s.isDouble)
            hk::Write(s.va, &v, sizeof(v));
        else
        {
            const float f = static_cast<float>(v);
            hk::Write(s.va, &f, sizeof(f));
        }
        moved += g_groupOk[s.group] ? 1 : 0;
    }
    g_state = State::Active;
    ++g_applied;
    viewfit::Apply(w, h); // the 3D views' angle for the same mode
    Log("interface fit: %dx%d -> UI camera angle %.3f (the 4:3 frame %s the height), width reads %u, bar %.4f, HUD shift %.4f "
        "(%d positions)",
        w, h, g_fov, Wider(w, h) ? "fits" : "already fits", g_width43, bar, g_dx, moved);
}

// cameras.ini, read at every entry to space, puts the game's own 27.216 back into the UI camera ([WinCamera] fovx): the fit's
// angle again right after it (the game's own setter, which recomputes the camera's scales), so space, and every screen after it,
// stays fitted. JFLP and FLUF answer the same read with their angle (jflp.c Fovx).
void AfterCamerasRead()
{
    if (g_state == State::Active && Wider(g_w, g_h))
        hk::Call<void(__thiscall*)(uintptr_t, float)>(exe::CamSetFovX, exe::UiCamera.get(), g_fov);
    if (g_state == State::Active)
        viewfit::AfterCamerasRead(); // the flight cameras cameras.ini just set (at 4:3 too: the values stay the game's)
}

// The call at 0x424AD4 (SetupScreen, the mode just set): fit, then whatever the call reached before.
void __cdecl ModeSet()
{
    if (g_state == State::Waiting || g_state == State::Active)
    {
        // A plugin that redirected the call after FLvibed (it chains to this function): it fits the interface itself.
        const uintptr_t live = g_site + 5 + At<i32>(g_site + 1);
        if (live != reinterpret_cast<uintptr_t>(&ModeSet))
        {
            g_state = State::Yielded;
            sprintf_s(g_why, "the display mode call was redirected after FLvibed (to 0x%08X)", static_cast<u32>(live));
            Log("interface fit: left to another plugin: %s", g_why);
            viewfit::Withdraw();
        }
        else
            Apply();
    }
    reinterpret_cast<void(__cdecl*)()>(g_next)();
}
} // namespace

void Install()
{
    if (!exe::ModeSetCall.ok() || !exe::ScreenW.ok() || !exe::UiCamera.ok() || !exe::DisplaySettings.ok() ||
        !exe::CamerasRead.ok() || !exe::CamSetFovX.ok())
    {
        Log("interface fit: off (a symbol unverified: the call %d, width %d, camera %d, settings %d, cameras %d, fov %d)",
            exe::ModeSetCall.ok(), exe::ScreenW.ok(), exe::UiCamera.ok(), exe::DisplaySettings.ok(), exe::CamerasRead.ok(),
            exe::CamSetFovX.ok());
        return;
    }
    g_site = exe::ModeSetCall.get();
    const u8* file = hk::OriginalAt(g_site, 5);
    const uintptr_t live = g_site + 5 + At<i32>(g_site + 1);
    const uintptr_t game = file ? g_site + 5 + *reinterpret_cast<const i32*>(file + 1) : 0;
    char why[160];
    if (!game || live != game)
    {
        g_state = State::Yielded;
        sprintf_s(g_why, "the display mode call already leads to 0x%08X (JFLP / HUD Shift), the game's 0x%08X",
                  static_cast<u32>(live), static_cast<u32>(game));
        Log("interface fit: left to another plugin: %s", g_why);
        return;
    }
    if (!SitesAreGamesOrOurs(why, sizeof(why)))
    {
        g_state = State::Yielded;
        strcpy_s(g_why, why);
        Log("interface fit: left to another plugin: %s", why);
        return;
    }
    // cameras.ini's read first: without it space would undo the fit, so neither is installed
    if (!camerasread::Add(AfterCamerasRead))
    {
        Log("interface fit: off (the cameras' read could not be hooked)");
        return;
    }
    g_next = live;
    const i32 rel = static_cast<i32>(reinterpret_cast<uintptr_t>(&ModeSet) - (g_site + 5));
    if (!hk::Write(g_site + 1, &rel, sizeof(rel)))
    {
        Log("interface fit: off (the call could not be redirected)");
        return;
    }
    g_state = State::Waiting;
    strcpy_s(g_why, "");
    Log("interface fit: installed (no other plugin fits the interface; it applies at every display mode wider than 4:3)");
    viewfit::Install(); // the 3D views ride on it: no plugin fits the game here
}

void Status(char* out, size_t len)
{
    sprintf_s(out, len, "interface fit: %s%s%s; %dx%d angle %.3f width reads %u shift %.4f, applied %d", StateName(g_state),
              g_why[0] ? ": " : "", g_why, g_w, g_h, g_fov, g_width43, g_dx, g_applied);
}
} // namespace interfacefit
