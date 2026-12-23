// The nav map's continuous zoom and pan (docs\MAP_PLAN.md "P2's design"): the game's own view-2 transform driven through its own fields and placement calls, so the game's map stays the game's.
// The pure part: navview_rules.h. Fails closed: a map that does not read is left alone.
#pragma once
#include "common.h"
#include "game/navview_rules.h"

#include <istream>
#include <string>

namespace navview
{
// Once a frame while the map is open, with this frame's input and the game's cursor in pixels. True when the view moved.
bool Frame(u32 root, const Drive& in, float dt, float cursorX, float cursorY);
// The view can move now: the system's or sector's view, no game animation running, a layer that shows the map.
bool Movable();
// At the widest: the system's whole map (view 1), nothing left to zoom out.
bool AtWidest();
// The full-screen map (modules\hud\src\navnew.*): the box units its viewport shows, which are not the game's fields there. 0: the game's.
void SetFrame(float boxW, float boxH);
// The screen's pixels for a box unit at the depth the map's objects are held at, by the camera; 0 none.
float PixelsPerBox(u32 root);
// The game places everything again by its fields: after they changed.
void Replace(u32 root);
// The full-screen map stays in view 2, at any zoom (the lanes follow its fields only there: read in frames, 7 Nov 2026): call each frame, with or without a pad.
void Settle(u32 root);
// The cursor stands on the map's viewport.
bool OnMap(u32 root, float x, float y);
// The player's waypoint under the cursor (its index in the game's list), -1 none: the map's waypoint records (+0x4B8 by index, type 3), within `reach` pixels.
int WaypointAt(u32 root, float x, float y, float reach);
// A map point (the records' coordinates) on the screen, pixels, by the map's own camera (+0xC80 vt[0x34]) at the place 0x496600 gives a record: where the game draws it. False: no camera.
bool Project(u32 root, float wx, float wz, float& sx, float& sy);
// THE VIEW THE MAP IS ON (its +0x7D0), asked here alone: 0 all of Sirius, 1 a system, 2 a sector in it; -1 not read (then neither of the two below)
int ViewOf(u32 root);
inline bool ShowsSirius(u32 root) { return ViewOf(root) == 0; } // (there the points are the systems', and no waypoint stands or is set)
inline bool ShowsSystem(u32 root) { return ViewOf(root) > 0; }
// The map shows the system the ship is in, at a system's or sector's view: what +0x7E0 says against the player's system, the game's own compare in 0x49EA50.
bool ShowsShipSystem(u32 root);
// The id of the system the map shows (+0x7E0's vt[0]), 0 when none (the universe view).
u32 ShownSystemId(u32 root);
bool Moving(u32 root); // the game's own flight between two views runs (it takes no other view meanwhile)
// A vertex of the zones' triangle list (x, y, z as exe::NavMapZoneBuild leaves it) on the screen, pixels, by the zone draw's transform and the map's camera.
bool ProjectZone(u32 root, const float* v, float& sx, float& sy);
// The same for a point of the world, in metres.
bool ProjectWorld(u32 root, float x, float z, float& sx, float& sy);
// The named object nearest this pixel within `reach` pixels: its world point in metres and its id (0: a record with none).
bool ObjectAt(u32 root, float x, float y, float reach, float* world, u32& id);
// The game's own click here takes a system of Sirius, or an object (its hit test 0x496D40, by each one's size, not by a distance on the screen).
bool ClickHits(u32 root, float x, float y);
// The world's point at this pixel, in metres, in the map's own plane (y 0). False: not read, or it does not come back to the pixel.
bool PointAt(u32 root, float x, float y, float* world);
// The map's waypoint commands, for mouse, keys and pad alike: each asks the game's own test first (space.h MaySetWaypoint, MayRemoveWaypoint) and has
// the map's own sound when it was done. False: refused, nothing changed.
bool SetWaypoint(const float* world, u32 object, u32 system);
bool RemoveWaypoint(int index);
bool PlotRoute(const float* world, u32 object, u32 system); // (in space; docked by the game's own button)
// One more waypoint where the pixel points, in the system on show: on the named object there, else on the bare point.
bool SetWaypointAt(u32 root, float x, float y, float reach);
// The name's string id of this object as the map on show names it; 0: not on it, or not known to the player.
u32 NameOf(u32 root, u32 object);
// The selection's popup closed, as the game closes it.
void HidePopup(u32 root);
// The named objects on the viewport now, pixels: x, y pairs into xy[0..2 max). Returns how many.
int Objects(u32 root, float* xy, int max);
// The map centres on this world point at the next Frame, at the zoom it has.
void CentreOn(float x, float z);
// The window went.
void Closed();
// Debug: map view [state] | zoom <z> | pan <du> <dt>: what the pad does, without one.
std::string Command(std::istream& in);
} // namespace navview
