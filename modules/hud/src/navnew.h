// The new map behind its own seam (modules\hud\docs\UI_HUD2_SKIN.md 6.1, step 10): off until the hit-box sweep and a second install have passed. Off, every entry here
// answers as if it were not there and the map is navskin's: the game's own size, the game's own labels.
#pragma once
#include "common.h"
#include "navmap_layout.h"
#include "navmap_scene.h"

#include <istream>
#include <string>
#include <vector>

namespace navnew
{
// Once a draw pass while the map shows: `map` its viewport in pixels. `pad`: the pad drives the zoom and pan (controller padmap.*); else the mouse's wheel and drag do, here.
void Frame(u32 root, const navlayout::Rect& map, bool pad);
// The map is at the solver's size: the panels stand where the solver says.
bool Grown();
// The full-screen map is switched on.
bool On();
bool LabelsShown(bool game); // the map's names as the player has them: HUD 2's while they stand for the game's, whose own byte (`game`) is off then
// What the panels hold above their chips: heights in pixels.
float LeftHeight(const navlayout::Rect& panel, float H);
float RightHeight(const navlayout::Rect& panel, float H);
// The left card has something to say: an objective or a route. The right one: the selection's card.
bool HasInfo();
bool HasCard();
// What the full-screen map's cards say (navmap_scene.h SceneIn draws them): the objective ("" none) and the route's rows (up to eight, their
// distances empty when the player's place does not read); the selection (`card`), its name read (`read`), its accent edge's colour (its relation
// to the player), its name, and its second line (faction, distance) when it has an id.
void ReadLeft(std::wstring& objective, std::vector<navscene::RouteRow>& route);
void ReadRight(bool& card, bool& read, u32& edge, std::wstring& name, bool& hasId, std::wstring& line);
// HUD 2's labels, marks, sectors and route over the map's viewport; no label crosses a keep-out (the plates and words drawn over the map, and the hover's name tag, whose
// place keeps no label of its own while it shows).
void DrawOverMap(const navlayout::Rect& map, const navlayout::Rect* keep = nullptr, int nKeep = 0);
// The map holds a selection (its Set / Clear Waypoint stand): the record at the game's selected point gets the card.
void SetSelected(bool on);
// Where what is selected stands on the screen, pixels: its object, else the point itself. False: nothing selected, or off the screen's map.
bool SelectedAt(float& x, float& y);
// What the selection is, for its card: a named object (`record` its name, its infocard's ids, its object's id, the system it is in) or none of them (a bare point).
struct Selected
{
    bool object = false;
    u32 nameIds = 0, infoIds = 0, id = 0;
    u8 visit = 0; // (the map's own byte of it, the player's visit map is another)
    bool placed = false;
    float world[3] = {}; // where it is in the system on show, metres
};
Selected SelectedNow();
constexpr float kWaypointReach = 0.02f; // of the screen's height: so near a waypoint's mark is on it
// The map's window went: the game's label flag back. A write inside the window goes with it.
void Closed();
// Everything back while it still holds FLvibed's value.
void Shutdown();
// Debug: navnew [state] | on | off
std::string Command(std::istream& in);
std::string Status();
} // namespace navnew
