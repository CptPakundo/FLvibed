// The nav map's frame and words (modules\hud\docs\UI_HUD2_SKIN.md 6.1, the first step): the frame off (+0x84 = -1, bit 1 of the two side windows), the game's icons
// hidden and replaced by words, each a chip calling the native button by its own action (uiclick::Click), around the native map at its own size. The game keeps
// its art, lanes, zones, pan, zoom and selection. Fails closed: a read that does not hold, or the test aid `navskin native on`, gives back the old map for the session.
//
// The chips reach both devices: the mouse through skinchip's click box, the pad's panel zone through the view (core\ui\views.h MapChip).
#pragma once
#include "common.h"
#include "navmap_layout.h"
#include "ui/views.h"
#include "ui/winplates.h"

#include <istream>
#include <string>

namespace navskin
{
// The controls to hide on this map: the frame's two side windows and every icon a chip replaces. False: leave this window native.
struct Hides
{
    u32 art[64];
    int nArt = 0;
};
bool Bind(u32 root, Hides& out);
// The map's window went away.
void Unbind();
// Set when a read stopped holding: uiskin restores the window once, and the map stays the game's for the session.
bool TakeFailure();

// The under pass's start, in any mode: no chip stands until Draw says so.
void BeginPass();
// The full-screen map's furniture drew this pass (its lane holds the open chat line: chatline.cpp).
bool FullShown();
// In the skin's draw pass, under the game's UI: the map's writes for this frame. Nothing while no map is bound.
void Draw(const winplates::Win* map, bool pad);
// Over the game's UI, its kit begun: the marks, then the panels and chips, their keep-outs and hotspots.
void DrawOver();

// ---- what HUD 2's page over the map (h2_dockmap.cpp) is told and presses: then the marks are drawn here, every panel is the page's
// The game's map window while it stands full-screen with its native buttons found (Bind), 0 none
u32 Window();
// ... in place of DrawOver: the marks, the labels, the route, the cells' legend, clear of `keep` (the page's panels as last drawn)
void DrawCanvas(const navlayout::Rect* keep, int nKeep);
// A native button of the map by its place in the one table (kDefs): its word, whether the game shows it now and it answers (`enabled`),
// whether it is what stands. All of them, in the table's order, shown or not
enum Group
{
    GView,
    GMission,
    GSelect,
    GLayer,
    GFilter
};
enum ButtonId : int // (those a rule names)
{
    kShipButton = 0,
    kUniverseButton = 1,
    kContinueButton = 2,
    kAbortButton = 3,
    kSetWaypointButton = 4,
    kBestPathButton = 5,
    kClearWaypointButton = 8,
    kClearAllButton = 9,
    kPhysicalButton = 12,
    kBaseListButton = 16,
    kLegendButton = 17,
    kLabelsButton = 19,
    kAllButton = 20 // (then friendly, hostile)
};
struct Button
{
    int id = -1, group = GView;
    const wchar_t* word = L"";
    bool shown = false, enabled = false, current = false;
};
int Buttons(Button* out, int max);
// The layer in force (exe::NavMapMode), -1 not read; the shown system's name
int LayerNow();
// The game's own card of a thing (a double click on it: 0x497E25) stands in the map's place, its buttons and its mouse off with it: closed
// again by its own button, the layer before it back. False: none stood
bool CloseCard();
std::wstring SystemShown();
// the mission briefing's own title (the game's MissionBriefingText, blanked while HUD 2's page stands over the map: its place card says it), "" none
std::wstring BriefingTitle();

// The mouse form's LAYERS chip as drawn this pass (left x, the gap the chips keep): false while it does not stand (nnpage's PAUSED stands left of it).
bool LayersChip(float& left, float& gap);

// The view
int Chips(views::MapChip* out, int max);
void ListOpen(bool on); // the pad's destination list: the hints show what still answers
void ChipPress(int id);
void ChipStep(int id, int dir);
void ChipFocus(int id);

// The old map was asked for this session (`navskin native on`, a test aid; the setting skin_native was retired 13 Nov 2026).
bool NativeAsked();

// Debug: navskin [state] | native on|off | press <id>
std::string Command(std::istream& in);
} // namespace navskin
