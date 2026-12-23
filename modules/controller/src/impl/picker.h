// The target picker (docs\data\UI_SPEC.json `hud` state `picker`; AUTOPILOT_UX.md 5.4a; controller.md 6.5): LB tap opens a
// pad-native list over the same objects the game lists, filter-independent (space::Contacts), in categories on the
// bumpers - THREATS (hostile ships), MISSION (what the objective points at, the mission waypoint),
// NAVIGATION (bases, docking rings, lane rings, gates, holes), SHIPS (the others), LOOT - rows in the order of the
// game's own contact list (core\game\contactlist.h), as HUD 2's target list, with name, distance, the HUD's attitude colour and the action A would start. D-pad up / down walks the rows (never the
// left stick: it keeps flying); moving the focus previews the target NATIVELY (space::SetTarget, the game's own target
// box follows); A keeps the selection and closes, B restores the target the player had and closes. Drawn right-middle
// where the legend was (padhud steps aside: SetModal), with its own prompt bar bottom right.
#pragma once
#include "common.h"
#include "ui/glyphs.h"
#include "ui/lbmod.h"

#include <istream>
#include <string>

namespace picker
{
void Open();
// keep = false restores the target the player had when the picker opened (B); true keeps the previewed one (A).
void Close(bool keep);
bool IsOpen();
// Once per frame while open (controller.cpp UpdateSpace, before the flight dispatch): the pad's buttons this frame.
void Update(float dt, const bool down[glyphs::kAllCount]);
// Inside the overlay pass (after padhud::Render).
void Render(void* device);
// HUD 2's view of it (core\ui\lbmod.h view.picker: h2 kind `picker` draws it with an LB look): false when closed
bool Snapshot(lbmod::PickerView& out);
// Debug: picker open|close|state|up|down|next|prev|a|b
std::string Command(std::istream& in);
} // namespace picker
