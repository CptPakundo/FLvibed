// The Display module's host part: the borderless window (winmode.*). Keep running out of focus is its switch too, with the
// hook in core\host\focus.cpp, which the background guard shares. It has no logic: every setting is read at the game's start. Its core
// headers and `Log` come from build.cmd's :wrappart.
#include "chasecam.h"
#include "fov.h"
#include "interfacefit.h"
#include "viewfit.h"
#include "winmode.h"

// `winmode` (borderless status, `winmode altenter`), `winmode fit` (the interface fit's state), `winmode view` (the 3D
// views' angle), `winmode fov` (the player's field of view), `winmode camera` (the chase camera's place).
static void WinmodeVerb(int, const char* cmd, char* reply, size_t len)
{
    const char* args = cmd + 7;
    while (*args == ' ')
        ++args;
    if (strcmp(args, "fit") == 0)
        interfacefit::Status(reply, len);
    else if (strcmp(args, "view") == 0)
        viewfit::Status(reply, len);
    else if (strcmp(args, "fov") == 0)
        fov::Status(reply, len);
    else if (strncmp(args, "camera", 6) == 0)
        chasecam::Command(args + 6, reply, len);
    else
        winmode::Command(cmd + 7, reply, len);
}

static int HomeModule() { return router::LogChannel(router::kController) >= 0 ? router::kController : router::kSubtitles; }

// Before the game creates its window (the DPI awareness, the display hooks), and before the controller's own hooks.
void Start()
{
    g_logChannel = router::LogChannel(HomeModule());
    hk::Owner own(router::CoreOwner());
    router::SetFlightCameras(fov::Cameras); // what the logic asks of this module (hostcalls::Table)
    router::SetCinemaRefit(viewfit::RefitCinema); // (the Subtitles' cutscene bars hand the cinematic aspect back through it)
    winmode::Install(chosen::View().ours.count("borderless") != 0, chosen::NewDisplay(), focus::BackgroundTestStart());
    chosen::OnSetUp([] { winmode::Again(chosen::View().ours.count("borderless") != 0); });
    interfacefit::Install();
    fov::Install();
    chasecam::Install();
}

// Once the channels are open. It answers on the controller's, or the subtitles' without it.
void AddVerbs()
{
    const int channel = cmd::ChannelOf(HomeModule());
    if (channel >= 0)
        cmd::Add(channel, "winmode", true, WinmodeVerb);
}
