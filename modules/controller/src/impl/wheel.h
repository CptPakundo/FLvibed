// The action wheel (docs\data\UI_SPEC.json `hud` state `wheel`; controller.md 6.4 / 6.5): LB held past the hold threshold
// opens a wheel of the rare, contextual actions - SCAN CARGO, WEAPON GROUP, EDIT GROUPS, CRUISE DISRUPTOR, FORMATION, COMMS, CONTACT
// FILTER, AUTOPILOT GOALS (with the autopilot module), HUD ALWAYS / FADES (with HUD 2) and ENGINE KILL (with weapon_groups =
// two groups on the triggers, which unbinds L3) - spread evenly round the ring, slot 0 at the top and clockwise, no fixed
// compass slots - picked with the right stick past a dead zone (angle -> slot; the D-pad steps too), done when LB is
// released. No rear view (GitHub issue 65): it is the right stick's click held in every layout. The
// left stick keeps flying; the right stick belongs to the wheel while it is open (controller.cpp suppresses its
// steering and the autopilot's right-stick hand-back). Native actions only: the game's commands (USER_SCAN_CARGO, the
// weapon group cycle, USER_LAUNCH_CRUISE_DISRUPTORS, USER_MANEUVER_FORMATION, USER_MANEUVER_ENGINEKILL), the HUD's own
// filter buttons through uiclick, the goal panel. COMMS = USER_RADIO, the game's "RADIO - Hails the targeted ship." (keymap P).
#pragma once
#include "common.h"
#include "ui/glyphs.h"
#include "ui/presets.h"

#include <istream>
#include <string>

namespace wheel
{
void Open();
// The button released: closes, and gives the highlighted plate's action for the caller to apply as any press of it (None: nothing highlighted).
presets::Action Commit();
// The contact filter's next step (Action::ContactFilter, whatever press asks for it)
void CycleFilter();
void Cancel(); // closes without an action (the mode changed, the device switched)
bool IsOpen();
// Once per frame while open: the pad's buttons and the right stick (dead-zoned by the Gamepad).
void Update(float dt, const bool down[glyphs::kAllCount], float rx, float ry);
void Render(void* device);
// Debug: wheel open|pick <n>|commit|cancel|state
std::string Command(std::istream& in);
} // namespace wheel
