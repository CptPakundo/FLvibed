// Advanced Autopilot: the player ship flies with the game's own NPC behaviours (core\game\ai.*: goto, follow,
// formation, dock, face, trail, evade, break) chosen by a tactical loop that plays the part of an NPC state graph,
// tuned by a pilot personality (any of the game's [Pilot] definitions, every field overridable). It aims the guns
// at a point in the world, not by the cursor (the guns' gimbal does the rest), and decides when to fire, launch missiles
// and countermeasures. The player's own input takes over at once.
#pragma once
#include "game/apmode.h"
#include "common.h"
#include "game/input_rules.h"
#include "game/route.h"
#include "game/space.h"
#include "settings.h"

#include <istream>
#include <string>

namespace autopilot
{
using Mode = apmode::Mode;
const char* ModeName(Mode m);

// What the actuator must do this frame (actuator.cpp: steering, guns' aim, held commands, taps).
struct Out
{
    bool active = false;       // the autopilot flies: the controller does not steer
    bool fire = false;         // hold the guns
    bool gunAim = false;       // the guns aim at gunAimPos, else straight ahead of the nose (the cursor's ray in no view)
    float gunAimPos[3] = {};
    // the guns (Weapon::subObj) that cannot bear on that and shoot another target, whatever `fire` says: otherGun[i] at otherAt[otherPoint[i]]
    bool firstIsPlayers = false; // the turret helper: every other gun is the player's, to aim and to fire
    int otherGuns = 0;
    u16 otherGun[16] = {};
    int otherPoint[16] = {};
    float otherAt[3][3] = {};
    bool steerAhead = false;   // pursuit: steer the nose at steerAheadPos (the head-on pass's predictive turn) while
    float steerAheadPos[3] = {}; // the guns keep the lead (gunAim)
    bool missile = false;      // tap missiles
    bool torpedo = false;      // tap torpedoes
    bool mine = false;         // tap mines (the game ignores it without a dropper / ammo)
    bool engineKill = false;   // tap engine kill (a toggle: the engine off / on)
    bool coast = false;        // coast: steer at steerPos only - no throttle, reverse, afterburner, slide or cruise input
    bool cm = false;           // tap countermeasures
    bool closestEnemy = false; // tap "closest enemy" (target selection)
    int slide = 0;             // hold a slide evade: 1 left, 2 right, 3 up, 4 down (the player's own dodge keys)
    int dodgeSlide = 0;        // missile dodge: overrides `slide` (same codes) and adds the afterburner
    bool afterburn = false;
    bool pursue = false;     // fly lead pursuit on the current target (core\game\pursuit.h: the nose on the lead
                             // cross, binary throttle); the guns fire only when `fire` and the lead is near the nose
    float pursueBand = 0;    // pursuit: close distance (m), 0 = by the target's size (at most half the gun range)
    float gunRange = 0;      // the ship's farthest gun range (m), 0 unknown
    float fireCone = 0.5f;   // pursuit: fire while the lead cross is within this offset of the nose (half-screen)
    bool repairHull = false; // tap: use nanobots (the game's repair command)
    bool repairShield = false; // tap: use a shield battery
    bool collectAll = false;   // tap: tractor all loot in reach (USER_COLLECT_LOOT)
    bool brake = false;        // stop the ship (reverse to standstill), no steering
    float weave = 0;           // pursuit: corkscrew around the lead cross (0..1; evasion while tracking)
    float weaveRadius = 0.6f;  // pursuit: the corkscrew's radius at full weave, as a fraction of fireCone
    int turnManeuver = 0;      // pursuit, turning onto a target far off the nose under fire: 1 afterburner (never
                               // reverse), 2 reverse thrust (never afterburner) - overrides the pursuit's own throttle
    bool stagger = false;      // staggered fire: each burst starts the guns one by one, evenly over their refire cycle
                               // (they refire out of phase: a steady stream of shots)
    bool steerTo = false;      // no target selected yet: fly towards steerPos at full throttle
    float steerPos[3] = {};
    float steerThrottle = 1;   // steerTo: throttle 0..1 (fast dock: 0 while braking)
    bool steerReverse = false; // steerTo: reverse thrust while steering (fast dock: braking before the bay)
    float steerFullAngle = 0;  // steerTo: 0 = full-rate turns (a fight); > 0 = proportional below this angle (rad)
    bool steerCheck = false;   // debug `steer_check`: log the lead round the nose vs the turn in a fight
    int steerLevel = 0;        // restate the steering into the game's turn frame: 1 level, 2 the camera's (`steer_level`)
    bool station = false;      // pursuit: hold stationPos with throttle and slides (the nose and guns stay on the
    float stationPos[3] = {};  // target): a capital ship's turret blind spot
    int cruise = -1;           // want the cruise engine: 1 on, 0 off, -1 leave it as it is (the controller toggles by
                               // the game's state: CEEngine::IsCruiseEngaged)
};

void Update(float dt, Out& out); // once per frame while in space
void TracePlayer(float dt);      // once per frame in space while the player flies: the motion trace (FLMotion.tsv)
void NoteMenu();            // the game is in its menu (a load passes through it): the spawns so far are another game's
void ArbiterForgetGame();   // a new game (host v34 GameLoads): the goal queue and its pause forgotten (A37 S7)
void ForgetGame();          // a new game: whatever flew in the last one stops, the objective mode with it
void Stop(const char* why); // hands control back (free flight)
void GiveBackGame();        // a fault's or a reload's stop: the ship's personality and the player's waypoints back, nothing else
bool Active();
// What is the autopilot's now and what is the player's: the one answer (input_rules.h DutiesOf) to the role, the pad's preset and the server's
// word. The fight's planning asks it before every shot, missile and mine, and the actuator lets nothing through that is not the autopilot's.
inputrules::Duties OwnDuties();
bool Fly(float dt);  // actuator.cpp: the frame's slot
void Guns(float dt); // actuator.cpp: its frame while the player flies or has the guns
void HelpGuns(float dt, Out& out); // autopilot_guns.cpp: the turret helper
void ReleaseGuns();  // actuator.cpp: the guns are the player's again: aim and trigger
void DockSkip(float dt, bool cutscene); // its own dock's cutscene, each frame
// The autopilot began the dock that is running now (its own request: stopped "docking" in the last 5 s, its run still
// flying that dock, or the objective mode is on): its docking / landing cutscene is skipped as a player's Escape skips it.
bool OwnDock();
u32 OwnDockObject(u32 target); // the object of that dock, `target` when no run of ours names one
Mode Current();
// Read only, for the module's own panels (autopilot_view.cpp); the HUD and the pad read core\ui\views.h.
u32 TargetId();
bool ObjectiveOn();
const char* ObjectiveActionName();
const wchar_t* WaitReason();
bool Engages();
bool FastDock();
float FollowDistance();
const int* MpAutopilotSetting();
const route::Plan* TravelPlan(); // null without a plan
size_t TravelStep();
space::Contact FindContact(u32 id);
// Hostile to the player (the game's attitude: a ship's own, a solar's by its reputation) or pre_aggro's overlay: the one
// judgement of the goal panel's ATTACK row, the ORDER verb and a fight's adopted pick.
bool Attackable(const space::Contact& c);
bool StartTravelTo(u32 target); // the travel mode to an object: false when it has no place
bool StartMode(Mode m, u32 target);
// The focus order (autopilot_focus.cpp; the rule focus.h): ORDER = fight `id` (0: the game's selection) until it dies -
// a running fight or escort takes it at once, else a fight starts on it; refused (false, an event says why) when nothing
// is selected, the object is not hostile (unless `anyObject`: the debug verb), a friendly the mission points at, or the
// server's rule forbids a fight. CLEAR = the order dropped, the autopilot back to its own choice (false: no order).
// `device` names the caller in the events ("key", "pad", "goal panel", "ap").
bool Order(u32 id, const char* device, bool anyObject = false);
bool ClearOrder(const char* device);
// The one ORDER / CLEAR verb every device calls (the key with Ctrl, the bar button Ctrl-clicked, the pad's LB held + right stick click, its
// picker's X): `id` 0 = the game's selection; nothing there, or the ordered object itself = CLEAR; else ORDER, what fits the object
// (StartOnTarget), the autopilot started for it when it is off. OrderHint: what the verb would do with it now.
bool OrderToggle(u32 id, const char* device);
apmode::OrderHint OrderHint(u32 id);
// A device tool changed the game's selection: `pick` false = not the player's pick (the pad picker's preview, its
// restore), true = the player's pick (its confirm). A fight adopts a hostile pick as the order, takes any other back.
void NoteSelect(bool pick);
u32 OrderTarget();         // the standing order's target (0: none)
const char* FocusSource();  // who set the fight's target now: "order", "objective", "start", "own", "none"
const char* FocusReason();  // the last verdict's reason line ("your order", "own choice", "kept: dwell", ...)
void PublishView();
void WithdrawView();
// What fits an object (focus.h FitOf: attack, escort, dock, fly there) done: false when nothing does or the start is refused.
bool StartOnTarget(u32 id, const char* device);
// The target-based start: what fits the selection; with none, combat on the closest enemy.
void StartForTarget();
// The plain start of every device (the autopilot key, the bar button, View held, `ap start smart`; the
// identical on keyboard + mouse and the pad): with start_smart 1, from the game's live state - an
// objective now (the game's objective text) -> the objective mode; else a waypoint list (the nav map's: the player's
// plotted route or the mission's) -> travel along it (across systems); else StartForTarget. start_smart 0 =
// StartForTarget alone. With the ship left to the player (`role` 2) it starts the gunner whatever there is to fly. Returns what it chose:
// "objective", "waypoints", "target", "gunner", "refused".
const char* StartSmart();
// The objective mode on (as `ap start objective`); false with a host older than v11.
bool StartObjective();
// Travel along the waypoint list as it is (as `ap start travel` without a destination); false when refused / empty.
bool StartWaypoints();
void Load(const std::string& iniPath); // [Autopilot] section of FLController.ini
void Put(iniwrite::Edit& edit); // the values into a write of the file
bool Save(const std::string& iniPath); // the values only (`ap save`); false: not written
// The settings registry (autopilot_settings.cpp kDefs; core\settings.h): every [Autopilot] key but `knowledge` and
// `consumables`, which set several fields / take words. `WriteCommented` writes the whole section with a help line per
// setting (the file's first time); `SettingsReference` lists everything with values and help (`ap settings`).
const settings::Def* Defs(size_t& count);
void WriteCommented(FILE* f);
std::string SettingsReference();
// The settings bus changed a row (the options page; core\settings_bus.h `applied`): the reactions `ap set` has.
void OnSettingApplied(const settings::Def* def);
std::string Command(std::istream& in, const std::string& iniPath); // debug: ap ...
} // namespace autopilot
