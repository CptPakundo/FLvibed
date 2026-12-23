// The skin's chips and their clicks: skinchip.h.
#include "skinchip.h"

#include "game/fl.h"
#include "game/hostcalls.h"
#include "game/screens/modwindows.h"
#include "log.h"
#include "ui/hud2_kit.h"
#include "ui_buttons.h"

#include <sstream>

namespace skinchip
{
using namespace hud2kit;

struct Spot
{
    Action act = nullptr;
    int arg = 0;
};
static HudHotspot g_set[kUiBtnHud2Count] = {};
static Spot g_spot[kUiBtnHud2Count] = {};
static Spot g_live[kUiBtnHud2Count] = {}; // the set the host holds: a click may come a frame after a new one was recorded
static int g_count = 0;
static bool g_pushed = false, g_fullLogged = false;
static int g_hover = -1;
static int g_hoverTest = -1; // TEST ONLY (SetHoverTest)
void SetHoverTest(int slot) { g_hoverTest = slot < 0 ? -1 : slot; }
static int g_queue[8];
static int g_nQueue = 0;
static u32 g_clicks = 0;

void HotBegin()
{
    for (int i = 0; i < g_count; ++i)
        g_set[i].shown = 0;
    g_count = 0;
}

int Hot(const navlayout::Rect& r, Action act, int arg)
{
    if (g_count >= kUiBtnHud2Count)
    {
        if (!g_fullLogged)
            Log("skinchip: the click box is full (%d): a chip has no mouse route this frame", kUiBtnHud2Count), g_fullLogged = true;
        return -1;
    }
    g_set[g_count] = {std::floor(r.x0), std::floor(r.y0), std::ceil(r.x1), std::ceil(r.y1), 1}; // (whole pixels: the host places on a change)
    g_spot[g_count] = {act, arg};
    return g_count++;
}

int Hovered() { return g_hover; }

int Count() { return g_count; }

void Frame(bool allowed)
{
    // (a mod's window under the pointer has the press: its controls are the game's as these boxes are, and the game's hit test gives these the
    // press first. So the one under the pointer steps aside, and a click queued as the pointer came there is nobody's: as hud2_click.cpp HotUpdate)
    const float mx = static_cast<float>(fl::MouseX()), my = static_cast<float>(fl::MouseY());
    const bool mods = modwindows::Takes(mx, my);
    for (int i = 0; i < g_nQueue && !mods; ++i)
    {
        const int s = g_queue[i];
        if (s >= 0 && s < kUiBtnHud2Count && g_live[s].act)
        {
            ++g_clicks;
            g_live[s].act(g_live[s].arg);
        }
    }
    g_nQueue = 0;
    const bool on = allowed && g_count > 0 && hostcalls::g.SetHudHotspots;
    if (on)
    {
        static HudHotspot now[kUiBtnHud2Count]; // (the set itself stays: a frame may come with no new one recorded)
        memcpy(now, g_set, sizeof(now));
        for (int i = 0; mods && i < g_count; ++i)
            if (mx >= now[i].x0 && mx < now[i].x1 && my >= now[i].y0 && my < now[i].y1)
                now[i].shown = 0;
        hostcalls::g.SetHudHotspots(now, g_count);
        memcpy(g_live, g_spot, sizeof(g_live));
        g_pushed = true;
        const int h = hostcalls::g.HudHotspotHovered ? hostcalls::g.HudHotspotHovered() : 0;
        g_hover = h >= kUiBtnHud2 && h < kUiBtnHud2 + g_count ? h - kUiBtnHud2 : -1;
        if (g_hoverTest >= 0) // (TEST ONLY: SetHoverTest)
            g_hover = g_hoverTest < g_count ? g_hoverTest : -1;
    }
    else
        GiveBack();
}

bool OnClick(int slot)
{
    if (!g_pushed)
        return false;
    if (g_nQueue < 8)
        g_queue[g_nQueue++] = slot;
    return true;
}

void GiveBack()
{
    if (g_pushed && hostcalls::g.SetHudHotspots)
    {
        static const HudHotspot none[1] = {};
        hostcalls::g.SetHudHotspots(none, 0);
    }
    g_pushed = false;
    g_hover = -1;
}

std::string Status()
{
    std::ostringstream o;
    o << "chips hot=" << g_count << " pushed=" << g_pushed << " hover=" << g_hover << " clicks=" << g_clicks;
    return o.str();
}
} // namespace skinchip
