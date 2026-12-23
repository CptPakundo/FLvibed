// The game's own flight HUD as places (hudplaces.h): its panels from its live controls, the open windows, the game's and others', from their pieces.
#include "ui/hudplaces.h"

#include "clock.h"
#include "game/room.h" // uiclick::FindVisible
#include "game/screens/modwindows.h"
#include "ui/flufaware.h"
#include "ui/hud_door.h"
#include "ui/ui.h"
#include "ui/winplates.h"

namespace hudplaces
{
static std::vector<Box> g_panels, g_windows;

// The game's part of the board, read anew when it is older than 100 ms (a walk of its controls).
static void Read(float W, float H)
{
    static uint64_t readAt = 0;
    static float forW = 0;
    const uint64_t now = flclock::WallMs64();
    if (readAt && now - readAt < 100 && forW == W)
        return;
    readAt = now, forW = W;
    g_panels.clear(), g_windows.clear();
    if (huddoor::FlightHud())
        return;
    const std::vector<ui::Item> items = ui::Collect();
    const bool core = std::any_of(items.begin(), items.end(), [](const ui::Item& i) { return !strcmp(i.name, "HUD_Core"); });
    const u32 health = core ? uiclick::FindVisible("HealthBar") : 0;
    ui::Item strip;
    const bool gauges = health && ui::ControlRect(health, strip);
    const float middle[2] = {strip.x, strip.y};
    g_panels = PanelsOf(items, gauges ? middle : nullptr, W, H);
    std::vector<winplates::KeepOut> stand;
    winplates::StandingWindows(W, H, stand);
    for (const winplates::KeepOut& k : stand)
        g_windows.push_back({k.x0, k.y0, k.x1, k.y1});
    for (const modwindows::Panel& p : modwindows::Panels())
        if (p.shows)
            g_windows.push_back({p.x0, p.y0, p.x1, p.y1});
    flufaware::KeepOuts(W, H, [](float x0, float y0, float x1, float y1, void* to) { static_cast<std::vector<Box>*>(to)->push_back({x0, y0, x1, y1}); }, &g_windows);
}

std::vector<Box> Ask(Who who, float W, float H)
{
    Read(W, H);
    if (huddoor::FlightHud())
        return {};
    const uint64_t now = flclock::WallMs64();
    Say(Who::Panels, g_panels, now), Say(Who::Windows, g_windows, now);
    return Before(who, now);
}

float FootNow(float W, float H)
{
    Read(W, H);
    std::vector<Box> foot = Of(Who::Badges, flclock::WallMs64());
    foot.insert(foot.end(), g_panels.begin(), g_panels.end());
    return g_panels.empty() ? 0 : FootTop(foot, H);
}
} // namespace hudplaces
