// Extended HUD 2's skin over the game's non-flight windows (docs\design\hud2_skin.md): on whenever HUD 2 is selected (the classic HUD
// is the game's own look, untouched; `ui_style`, which gave HUD 2 the game's own menus, was retired 13 Nov 2026). The game's windows, rows, buttons, texts and flows stay: only their
// ART is taken away (state bit 1 on art children; the own mesh handle +0x84 = -1 on windows / buttons that draw their
// art themselves, after the draw slot was checked against the signed base draw) and HUD 2 glass is drawn under the UI
// pass in its place (plates from the window's own control rects, the modal scrim, the focus fill, header rules, tab
// plates, the room bar's slim glass and current-room underline, the NeuroNet box plate); titles are recoloured through
// the title text's own colour (+0x348). An unknown window stays native (fails closed); every write is restored when
// the skin goes off (only the bytes still holding FLvibed's value: the game's own later writes win).
//
// The open windows, their plates and the prompt lane's keep-outs are core's (core\ui\winplates.*: the pad needs them on the classic HUD too); this is what
// writes to them and paints on them. Per frame: the NavBar's frame / tab re-cleared (the game re-shows them every frame), a few cached reads and the quads.
#pragma once
#include "common.h"

#include <istream>
#include <string>

namespace uiskin
{
struct Context
{
    bool skin = false;    // HUD 2 is selected (its look over the menus comes with it: ui_style retired 13 Nov 2026)
    bool pad = false;     // the pad is the device (the LB / RB glyphs at the room bar, the focus fill's source)
    bool enabled = true;  // the controller module is on
};
// Once per frame (OnFrame).
void Update(float dt, const Context& c);
// After the game's update, before its UI pass: the game's name card hidden again while a room character is hovered (uistrip::HoverTipNow), so the
// card the game shows or re-places during the frame never draws over HUD 2's
void TipUnder();
// From OnRenderUnderHud, any mode: the registry refresh, the art hides / re-clears / restores, the glass.
void RenderUnder(void* device);
// The skin is on (HUD 2 selected and the controller on): the prompt bar / options page take their HUD 2 look.
bool On();
bool PadOwns(); // the pad is the device, as this frame's Update said
// From the overlay pass (promptbar::Draw calls it first): what must sit over the game's own UI - the confirm dialog's
// focus (its native dimming box covers the under-pass glass). Nothing when the skin is off.
void DrawOver(void* device);
// Over the game's UI, under the prompt lane: a window that fell to native says so. Any mode; nothing when the skin is off.
void DrawModal(void* device);
// Over the game's UI: the nav map's marks and panels (navskin::DrawOver).
void DrawMap(void* device);
// ... with HUD 2's page over the map (h2_dock.h OverMap): the map's marks, names and route alone, under that page's panels
void DrawMapCanvas(void* device);
// A modal menu is shown now (pause, save / load, Options - the scrim's families - or the confirm dialog) while the skin
// is on (false while it is off). From OnRenderUnderHud before the skin's own pass: the registry is brought current
// first (on the host's UI generation: a compare when nothing changed), then a few cached state reads - no search.
bool ModalOpen();
// Everything restored (hot reload, unload).
void Shutdown();
void GiveBack(); // a fault's: the windows' art and colours back, the game's own
// After the game's UI pass (the overlay's last slot): the hover help skinover draws in HUD 2's look was hidden for that pass alone; its shown bit goes back, so
// the game's own state (rest timer, placing, a click's dismissal) runs on as without the skin.
void GiveHelpBack();
// After the game's UI pass, before the docked words draw (the strip's slot): the room bar's and the NeuroNet box's buttons under HUD 2's words were
// hidden for that pass alone (audit 316_); their shown bit goes back, so every other read sees the game's own state.
void GiveWordIconsBack();
// Debug: uiskin state | ask | windows | restore | rescan | seams | loadplace <0|1> | hover <x> <y> | hover off (TEST ONLY: the game's hover at a pixel)
std::string Command(std::istream& in);
} // namespace uiskin
