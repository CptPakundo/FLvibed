// FLvibed - what HUD 2 (modules\hud\docs\UI_HUD2.md) needs to know that the other readers do not give yet (UI_HUD2.md 4): the
// weapon groups, display names, the target's faction / class / level, the engine's states, credits, the tractor, the
// trade lane run, jumps, docking, cruise disruption, the missile lock, the formation, a mission timer. Every call is
// cheap (cached internally where it touches strings or lists; names cached by id) and fails closed: an unknown value
// is reported as unknown (-1, "", false), never guessed. Owner: the READERS track; the HUD2 track only calls these.
// Facts behind each: docs\game\hud.md "HUD 2 readers". Compiled into each module part that uses it (core\game).
#pragma once
#include "common.h"
#include "game/surfacerange.h"

#include <string>
#include <vector>

namespace route
{
struct Lane; // game/route.h
}
namespace hudinfo
{
// ---- weapons
// The active weapon group as the game keeps it (1..6), -1 unknown.
int ActiveWeaponGroup();
// A mounted weapon (the player's, in the HUD weapon list's order) with its display name and group membership.
struct WeaponInfo
{
    u32 arch = 0;          // equipment archetype id
    std::wstring name;     // display name (the equipment's ids_name), "" unknown
    u32 groups = 0;        // bit g-1 set = member of weapon group g (1..6); 0 = none / unknown
    bool launcher = false; // missile / torpedo / mine / countermeasure launcher
    int ammo = -1;         // -1 unlimited / unknown
    bool on = false;       // switched on now (the active group's guns)
    int slot = 0;          // its USER_TOGGLE_WEAPON<n> number in the game's list, 0 unknown
    u32 sub = 0;           // its sub-object id on the ship (space::Weapon::subObj: the same mount in reticlemodel::Gun::sub)
};
std::vector<WeaponInfo> Weapons();
// A ship by object id with a reference; ReleaseShip() it after use. Null when it is not a ship.
void* AcquireShip(u32 id);
void ReleaseShip(void* ship);
// Any equipment's display name by archetype id (cached), "" unknown.
std::wstring EquipName(u32 arch);

// ---- names
// The player's system and the zone at the ship (display names, cached by id), "" unknown.
std::wstring SystemName();
std::wstring SystemNameOf(u32 system); // any system's, by its id; "" unknown
std::wstring ZoneName();
// A ship's affiliation (the reputation group's short name: "Rogues", "Liberty Police"), "" unknown.
std::wstring FactionName(u32 objId);
// A reputation group's full name by its id (Reputation::get_name), "" unknown.
std::wstring RepName(u32 repId);
// A ship's class as a word ("FIGHTER", "FREIGHTER", "TRANSPORT", "GUNBOAT", "CRUISER", "BATTLESHIP", ...) or a solar's kind
// ("STATION", "PLANET", "TRADE LANE", "JUMP GATE", "JUMP HOLE", "LOOT", "WEAPONS PLATFORM", ...); "" unknown.
std::wstring ClassName(u32 objId);
// An object's physical radius (CSimple::get_physical_radius_r), 0 unknown: what the game's own label leaves out of a distance.
float ObjectRadius(u32 id);
// ... and its centre of mass with it (a ship, a solar or loot, read now): where the game's own marks stand. False: not read.
bool ObjectBody(u32 id, float center[3], float& radius);
// An object's range to its nearest surface and its closing speed as the game's target label measures them (surfacerange.h:
// the player's ship to the object's centre of mass, less its physical radius; the client's objects, read now). False (and
// `out.ok` false) when the player's ship or the object does not read. The one source of every range the flight HUD shows.
bool SurfaceRange(u32 id, surfacerange::Range& out);
// Debug (`hud2 range`): that read beside the other sources (the radius by CSimple's export and by the target's IObjInspect,
// the object's origin and the server's position).
std::string SurfaceProbe(u32 id);
// An NPC ship's level (its loadout / rank as the game shows "LEVEL n"), -1 unknown.
int Level(u32 objId);
// An object's name exactly as the game's target panel / contact list shows it now: "Unknown Jump Gate" (Moon, Planet,
// Sun, Trade Lane Ring, Station, Object) for a solar the player has not visited / discovered (the game's own test,
// exe::ObjectUnknown), else its name (space::SpeakerName). Cached per id, re-checked every second (a visit changes it).
std::wstring DisplayName(u32 objId);
// The game calls this solar unknown now: not visited, not discovered (that same test). False when it cannot tell.
bool Undiscovered(u32 objId);
// A trade lane ring. The test above never says unknown for one, whatever its lane's ends are: all 78 of New York's in SaveC706, Norfolk Shipyard not found (7 Nov 2026).
bool IsLaneRing(u32 objId);
// An object's name in a route's list, seen from anywhere on the map: as DisplayName, but a ring's lane name only when the player has found both its ends (the maintainer, 7 Nov 2026), else
// "Trade Lane". An end that names no place of this system counts as not found.
std::wstring RouteName(u32 objId);
// A trade lane ring's lane as the game's target panel names it ("Planet Manhattan->Fort Bush": the end on the viewer's
// side first, Freelancer.exe 0x4E8D30); "" unknown. DisplayName uses it for a known ring.
std::wstring LaneName(u32 ringId);

// ---- the player's ship
bool AfterburnerOn();
bool AfterburnerKnown(); // the reader resolved: AfterburnerOn's false means off
bool EngineKilled();
// The afterburner's gauge: CShip::get_thrust_power_ratio, 0..1, -1 unknown (docs\game "thruster / afterburner energy gauge").
float ThrustGauge();
// The mounted engine's archetype id (its nickname's hash), 0 unknown.
u32 EngineArch();
// Credits, -1 unknown.
long long Credits();
// The tractor beam: active now, and how many loot objects are within its reach.
bool TractorActive();
int LootInReach();

// ---- travel
// The trade lane run: on a lane, the rings left to the last ring, the object the lane leads to (its exit ring / the
// destination's name: the last ring's tradelane_space_name), seconds to the ride's end by the game's lane law
// (route::RideTimeLeft; -1 until the ride's direction is known). False when not on a lane or on a ride's first frames
// (its direction unknown). ringsTotal / progress: the whole ride (from the entry ring), for a bar that fills over the ride.
struct LaneRun
{
    int ringsLeft = -1;
    std::wstring toward;
    float eta = -1;
    int ringsTotal = -1;  // the ride's rings after the entry ring, -1 unknown
    float progress = -1;  // 0..1 along the ride's path (entry ring -> last ring), -1 unknown
};
bool Lane(LaneRun& out);
// The ride under way as Lane() last read it: its rings from the entry ring to the last (two at least); null when not on a lane or
// its way is not known yet.
const route::Lane* Ride();
// Seconds until a goto (`dock` false) or a dock (`dock` true: a base's bay, a gate, a lane ring's ride start) with
// `target` arrives, from the ship's flight model and state now (flight::TimeToReach: cruise charge left, the speed
// toward the point, the stop). -1 unknown. A base: until the base, its docking sequence included; a gate: until its
// sequence (the jump countdown's: Jumping); a goto: to the game's stop range. The lane ride's own: LaneRun::eta (the
// lane law, route::RideTimeLeft).
float ArrivalEta(u32 target, bool dock);
// HUD 2's countdown after this refresh (`kind` its maneuver: 1 goto, 2 dock, 4 lane ride, 5 gate approach; `raw` its model's,
// `shown` the countdown's, `cine` the letterbox up: HUD 2 away), for the recorder (`hudinfo etarec`); nothing while it is off.
void ArrivalShown(int kind, float raw, float shown, bool cine);
// A jump in progress (gate / hole): the seconds until the jump, the destination system's name. False when none.
struct Jump
{
    float secondsLeft = -1;
    std::wstring toward;
};
bool Jumping(Jump& out);
// The system a jump gate / hole leads to (its display name), "" when the object is none or unknown.
std::wstring JumpToward(u32 objId);
// The game's system arrival line for the player's system as NN_ArrivalText words it: "New York System, Liberty Space."
// (IDS 1374 with the house by the game's own table, exe::ArrivalHouse) or "Omega-3 System." (1373 without a house);
// cached per system, "" unknown.
std::wstring ArrivalLine();
// Docking: the state of the player's dock request / approach (0 none, 1 requested, 2 queued, 3 granted / approaching,
// 4 in the docking sequence), the queue position (-1 unknown), the bay number (-1 unknown).
struct Dock
{
    int state = 0;
    int queue = -1;
    int bay = -1;
};
bool Docking(Dock& out);
// While our dock waits in the game's queue (Docking() state 2, the dock to `target`): the seconds until the terminal we
// wait for frees, from its holder's release (core\game\dockqueue.h Released / WaitOf: one lone NPC flying in per
// terminal we fit, its time-out the bound); -1 when not known or estimated by a kind not yet proven on a recorded leg
// (dockq::Proven: a gate's last phase, spline and line, at the holder's speed near its top along its path only; the
// chip keeps QUEUED, the estimate recorded), or the holder's entry not seen apart from any formation at its first
// appearance (dockq::FormationMemory: a follower whose leader has gone).
// Single player only (the queues are Content.dll's). Records the holders and the wait while `hudinfo etarec` runs.
// Once per refresh, while queued.
float QueueWait(u32 target);
// Before the server's answer (Docking() state 1) at a jump gate (not a lane ring: no recorded leg): the game is about to queue our request -
// it is imminent (our dock state 2-4, or the goto's end within dockq::kLead s) and every terminal of `target` we fit
// is held (dockq::Imminent / Predict). HUD 2 shows QUEUED then, not our own leg (R0, the queue countdown's R&D mark of
// 29 Nov 2026: the "0:10" before the answer). A holder that lets go before the request is sent: granted at once, the
// countdown from there. Our own waiting entry in the lists (the game queued us, its answer not yet here): the words too,
// imminent or not (dockq::Foretell). Records a `p` row (and the holders' `P` rows) while `hudinfo etarec` runs. Once per
// refresh.
bool QueuePredicted(u32 target);
// The server's dock answers, which only the controller host sees (host API v14 DockReply: sequence, kind, response): the
// HUD2 track calls this every flight frame with what HostDockReply returns (kind 0 = dock; response 3 queued, 4 granted).
// Without it Docking() still reports 1 requested / 3 approaching (port held) / 4 sequence, never 2 queued.
void SetDockReply(u32 seq, u32 kind, u32 response);
// The cruise engine was disrupted (a cruise disruptor / a lane disruption) within the last `withinSeconds`.
bool CruiseDisrupted(float withinSeconds = 3.0f);
// What is left of a disruption's wait, 1..0: the charge clock on its way up from -CRUISE_DISRUPT_TIME. 0 = the engine can charge.
float CruiseDisruptLeft();
// The same wait in seconds (the charge clock's distance below 0; 0 = none). HUD 2's arch counts the block down with it
// (plan_050 unit 12, OW 1234: whole seconds; the game's own clock, never a written 5)
float CruiseDisruptSeconds();

// ---- combat
// The player's missile lock on the current target: 0..1 progress, -1 when the game keeps none / no launcher.
// `onlySub`: that launcher's own seeker alone (its sub-object id, space::Weapon::subObj); 0 the best of them all.
float MissileLock(u32 onlySub = 0);
// The player's formation: the leader (0 none) and the members (ids), the player included where the game lists it.
struct Formation
{
    u32 leader = 0;
    std::vector<u32> members;
};
bool PlayerFormation(Formation& out);

// ---- missions
// A countdown the mission shows (seconds left), -1 none.
float MissionTimer();

// Debug: a one-line-per-reader status for `hudinfo` (controller debug command).
// The objective line as the game's banner shows it; "" when there is none. Never raw: an unfilled format code is dropped.
std::wstring ObjectiveLine(u32 textId);
// THE BANNER ITSELF (exe::ObjectiveBanner), each time the game shows it: a new objective, the same again by the player's key
// (USER_DISPLAY_LAST_OBJECTIVE) or by the mission every 180 s (Content.dll 0x6F1B4F0), and the two other lines the game puts through it, GAME SAVED
// (1890) and a new level (979). Read each frame; `seq` moves on with each showing (0: none seen yet), `words` as the objective is written where
// it is one, else as the banner has them.
struct BannerShown
{
    u32 seq = 0;
    double at = 0; // (flclock::WallSec)
    std::wstring words;
    bool objective = true; // (false: one of the other two)
};
const BannerShown& Banner();
std::string Status();
// Debug: research dumps behind the readers (`hudinfo wg|engine|lock|tractor|obj <id>|sys [id]|equip <arch>`).
std::string Research(const std::string& what);
// Debug (`hudinfo probe 4` / `hudinfo probe off`): a research request the native HUD switch (hudvis) acts on each frame while
// HUD 2 shows: 4 = the game's arrival line hidden. mode 0 = off.
struct Probe
{
    int mode = 0;
};
Probe& DebugProbe();
} // namespace hudinfo
