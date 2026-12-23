// HUD 2's own model (HUD2CORE, plan_050 unit 2; design: ..\.flvibed\lane_scratch\hud2core\design.md section 1): one plain
// list of the facts the new renderer draws (h2_frame.h), filled by an adapter from one source - the game (unit 5), the
// bench's text file (h2_text.h), other software later. Facts only: no word shaped for a panel, no screen place; the
// renderer formats every number and lays every element out.
// Every fact is a Fact<T>: unknown (not read: the renderer draws the element's unknown form), none (read: there is none,
// e.g. no shield mounted, no target) or a value. `Given` is what the host hands in besides the facts (the screen, the
// scene, the settings, the clock): not facts, never unknown; Check() refuses a given the renderer cannot draw for.
// `Fields(v, x)` lists every member once (the text writer and reader, the unit test's walk over every fact): a member added
// to a struct and not to its list fails the pins at the end (core\fields.h).
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "fields.h"
#include "h2_buttonnames.h"
#include "h2_sight.h"    // (the colour-blind presets' standing colours)
#include "ui/hudparts.h" // (the parts of the flight HUD the player turns off: a table, no host read)

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace h2
{
enum class Known : uint8_t
{
    Unknown = 0, // not read (the default: a fact nobody filled is unknown)
    None = 1,    // read: there is none
    Value = 2,
};
template <class T> struct Fact
{
    Known k = Known::Unknown;
    T v{};
    bool Has() const { return k == Known::Value; }
    bool IsNone() const { return k == Known::None; }
    bool IsUnknown() const { return k == Known::Unknown; }
    void Set(const T& x) { k = Known::Value, v = x; }
    void SetNone() { k = Known::None, v = T{}; }
    void Clear() { k = Known::Unknown, v = T{}; }
    bool operator==(const Fact& o) const { return k == o.k && (k != Known::Value || v == o.v); }
    bool operator!=(const Fact& o) const { return !(*this == o); }
};

// the meanings of the integer facts (the text file writes the number)
enum Scene : int
{
    kSceneNone = 0, // nothing of HUD 2 stands (a load, a movie)
    kSceneFlight,
    kSceneDocked,
    kSceneMenu,
    kScenes
};
// The contact list's filters (Model::filter; ActionKind::Filter's subject), the game's own five in its order (its HUD's
// ImportantFilterButton, ShipsFilterButton, SolarFilterButton, LootFilterButton, AllFilterButton: Freelancer.exe 0x4CF930 ..
// 0x4CFAE3, HUD_ContactList's Create), then none picked: the list's threats alone (the pad's LB chord steps through it)
enum ListFilter : int
{
    kFilterImportant = 0,
    kFilterShips,
    kFilterStations,
    kFilterLoot,
    kFilterAll,
    kFilterNone, // (none picked)
    kFilters = kFilterNone
};
// each one's name: under its tab, in the old HUD's header and the pad's face (hud2_impl.h kListFilters is this list), the
// buttons' names' (h2_buttonnames.h, the one table)
inline constexpr const wchar_t* kFilterWords[kFilters] = {ButtonWord(kBnImportant), ButtonWord(kBnShips), ButtonWord(kBnStations), ButtonWord(kBnLoot),
                                                          ButtonWord(kBnAll)};
enum Attitude : int
{
    kNeutral = 0,
    kHostile,
    kFriendly
};
enum Engine : int
{
    kEngNormal = 0,
    kEngKill,
    kEngReverse,
    kEngBurner,
    kEngCruiseCharge,
    kEngCruise,
    kEngDisrupted,
    kEngines
};
enum ShieldState : int
{
    kShieldUp = 0,
    kShieldRebuilding
};
enum LauncherKind : int
{
    kLaunchMissile = 0,
    kLaunchTorpedo,
    kLaunchMine,
    kLaunchCm,
    kLaunchDisruptor
};
enum Device : int
{
    kDevicePad = 0,
    kDeviceKeys
};
// the pad family the buttons are shown in (glyphs::Family's order, h2_gamefill.h asserts it: the connected pad's maker or
// the glyph_style setting; h2_buttons.h draws each family's own buttons)
enum PadFamily : int
{
    kPadXbox = 0,
    kPadPlayStation,
    kPadNintendo,
    kPadSteam,
    kPadFamilies
};
// the game's own cameras (core\game\screens\threat_model.h CameraKind, its numbers; h2_reads.cpp holds them equal). The turret
// and rear views draw as the chase view until the maintainer says what they show
enum View : int
{
    kViewChase = 0, // (a camera unread or none of the four: this one)
    kViewCockpit,
    kViewTurret,
    kViewRear,
    kViews
};

// ---- the player's own ship (the arch)
struct Own
{
    Fact<float> hull, shield;          // shares 0..1
    Fact<int> shieldState;             // ShieldState
    Fact<float> hullMax, shieldMax;    // hit points at full
    Fact<float> speed;                 // as the game shows it
    Fact<std::wstring> speedUnit;      // the game's own word (its text 1760)
    Fact<float> throttle;              // -1..1
    Fact<int> engine;                  // Engine
    Fact<float> boost;                 // the afterburner's fuel, 0..1
    Fact<float> cruiseCharge;          // 0..1
    Fact<float> cruiseSeconds;         // seconds left of the charge or the disruption
    Fact<float> power;                 // the weapon energy, 0..1
    Fact<uint32_t> shipKey, shieldKey; // the pattern keys (nickname hashes: the looks, unit 3)
    Fact<uint32_t> engineKey, thrusterKey; // ... the mounted engine's and thruster's (h2_pattern.h PatternKey)
    Fact<int> batteries, nanobots;     // aboard
    // how it flies, in shares of its own best (h2_hectic.h): its speed of the engine's top (over 1: the burner, a cruise, a
    // lane), how fast the nose turns of the rate it can hold, its speed across the nose of the engine's top
    Fact<float> pace, turn, slide;
};
// a mounted shield is down, its generator rebuilding it (not only failing)
inline bool ShieldDown(const Own& o) { return o.shieldState.Has() && o.shieldState.v == kShieldRebuilding && !o.shield.IsNone(); }
// ... or at 0.1 % or less: what shows as none (the arch, its rim's break, the glitching)
inline bool ShieldBroken(const Own& o) { return ShieldDown(o) || (o.shield.Has() && o.shield.v <= 0.001f); }

// ---- the target (none: no target)
// what its wire view is drawn from (h2_wire.h): a ship's or a solar's model by its archetype, a planet, moon or sun a ball
enum ShapeKind : int
{
    kShapeShip = 0,
    kShapeSolar,
    kShapeBall,
    kShapeKinds
};
// a part of it that is not whole (the game's collision groups: a wing, a fin, a station's arm)
struct TargetPart
{
    Fact<std::wstring> name; // the part's name in the model's file
    Fact<float> health;      // 0..1; 0: shot off, and all that hung on it
};
// a thing mounted on it that has a model of its own: a gun, a cargo pod, a station's annex
struct TargetMount
{
    Fact<uint32_t> arch;  // its archetype's id
    Fact<uint32_t> place; // the hash (CreateID) of the hardpoint it hangs on
    Fact<float> health;   // 0..1
    Fact<bool> armed;     // a gun its pilot fires (no turret that fires by itself, none switched off)
};
// a line of what a scan of its hold found (TARGETINFO: see Target::scanned)
struct TargetCargo
{
    Fact<std::wstring> name;
    Fact<int> count;
    Fact<int> pic; // its good's picture (h2_pictures.h kPicItem); none: none
};
struct Target
{
    Fact<uint32_t> id;
    Fact<std::wstring> name, cls, faction;
    Fact<int> attitude; // Attitude
    Fact<int> level;
    Fact<float> shield, hull; // shares
    Fact<float> range;        // to its surface (m)
    Fact<float> closing;      // m/s, + closing
    Fact<float> reach;        // ITS gun reach (m)
    Fact<int> shape;          // ShapeKind; none: nothing of it is drawn (loot, a waypoint)
    Fact<uint32_t> arch;      // its archetype's id (its nickname's hash); none: a ball. Its shape's alone
    Fact<uint32_t> hullKey;   // its archetype's id again, whatever its shape: what its hull's bar wears (h2_barlook.h)
    Fact<uint32_t> shieldKey; // its mounted shield generator's id: what its shield's bar wears (h2_barlook.h); none: none mounted
    Fact<bool> waypoint;      // a waypoint record stands on it (the player's first, the objective's): its colour (h2_travel.cpp)
    // our autopilot fights it (core\ui\views.h ApFocus; OW 1873 "the HUD marking the target and showing whether it's your order or
    // the autopilot's own choice"): 1 the player's order, 2 the autopilot's own choice, 0 it does not; none: not read
    Fact<int> apFocus;
    Fact<bool> speaks; // it speaks on the comm now (its own mark in view is its bracket: SeenMark::speaks is the others')
    // where the player's ship is, seen from the target: degrees clockwise from its ahead, degrees up; how far the target's up
    // leans on the view's screen, the player's own up its top (h2_sphere.h Eye)
    Fact<float> eyeYaw, eyePitch, eyeRoll;
    std::vector<TargetPart> parts; // those not whole
    std::vector<TargetMount> mounts;
    // ---- TARGETINFO's facts (the design round of 21 Dec 2026: the contextual panel, OW 652, 2099). The game adapter's: h2_reads.cpp
    // TargetInfoReads, h2_gamefill.h. The part the player chose on it (the player's ship's subtarget, a sub-object id:
    // IObjInspect::get_subtarget, core\fldll.h; the target panel keeps its own at +0x534, docs\game\ui.md: that the two are always
    // one is not verified; stepped by
    // USER_NEXT_SUBTARGET / USER_PREV_SUBTARGET, core\game\fl.h): its place in `mounts`; none: none chosen; unknown: one of its
    // collision groups (a wing) or a part not among `mounts`
    Fact<int> sub;
    Fact<std::wstring> subName;     // ... its name as the game names it (a group by its type, HudCollisionGroupTypeIds; equipment by its ids_name)
    // ... its place among the parts the game's subtarget keys step through (0 the first; space::SubtargetParts: the target panel's own
    // list rule, its groups too), of how many; its health (0..1); none: none chosen; unknown: not read, or not among them
    Fact<int> subAt, subCount;
    Fact<float> subHealth;
    // its hold was scanned: `cargo` is what the player's last scan of it found (empty: nothing), its hold and its mounted
    // equipment as the game's scan window lists them - kept as the game's own scan made it (core\game\cargoscan.h); false: no scan of it
    Fact<bool> scanned;
    std::vector<TargetCargo> cargo;
    Fact<int> count;                // it is loot: how many of its good float there (its name: `name`)
    Fact<int> pic;                  // it is loot: its good's picture (h2_pictures.h kPicItem; a model's art[] names its file)
};
// K1's look ahead: the range in this many seconds at the closing rate (surfacerange.h kTrendSec; equal: h2_gamefill.h)
constexpr float kTrendSec = 3.0f;

// ---- the ships round us (the contact list): the renderer's order is the installed game's own list's, by `place`
// what a contact is: its icon in the list where its own model gives no outline (h2_pictures.h ThingPicture)
enum ThingKind : int
{
    kThingShip = 0,
    kThingStation, // and every other solar (a wreck, a satellite, a weapons platform)
    kThingPlanet,  // a planet, a moon, a sun
    kThingGate,    // a jump gate or hole
    kThingLane,
    kThingLoot,
    kThingKinds
};
struct Contact
{
    Fact<float> shield, hull; // shares 0..1; none: no shield fitted, nothing with a health to show
    Fact<int> kind;           // ThingKind
    Fact<uint32_t> arch;      // its archetype's id (Target::arch); none: no model of its own
    Fact<uint32_t> shieldKey; // (Target::shieldKey)
    Fact<uint32_t> id;
    Fact<std::wstring> name;
    Fact<float> range, closing;
    Fact<int> attitude;
    Fact<bool> firing, hitting; // firing at us; its rounds landing on us
    Fact<int> missiles;         // its missiles homing on us
    Fact<int> place;            // its row in the installed game's own contact list, from the top (what that list lacks after its rows)
    Fact<uint32_t> arrival;     // its arrival's number this flight (the higher, the newer): the adapters' shared carry
    Fact<bool> solar;           // not a ship (a station that fired): a sign of a fight (h2_situation.h), no row in the contact list
    Fact<float> loss;           // of our shield and hull, the share its hits took this frame (Hit::share, each band's by its damage)
    Fact<float> shotAge;        // seconds since its newest round was first aimed at us (threat_model.h sinceShot); none: no round seen
    Fact<std::wstring> foe;     // an ally's alone (Model::allies): whom he fights, as the game names it; none: between two
};
// a row of the contact list, counted and targeted as one: the ships (a station that fired stands on the threat sphere,
// which has its own facts: Model::threats)
inline bool Listed(const Contact& c) { return !(c.solar.Has() && c.solar.v); }
// the contact list awake in calm flight (h2_wake.h): what is within the player's weapons' range, the nearest first
struct ListAwake
{
    Fact<bool> on;
    std::vector<Contact> rows;
};

// ---- weapons
struct Gun
{
    Fact<std::wstring> name;
    Fact<int> group; // its weapon group (1..), none: in no group
    Fact<bool> ready;
    Fact<bool> firing; // it shot within its refire delay (reticle_model.h Gun::firing): the middle's "you fire" and its gun mark's tick
    // its health, 0..1 (CEquip::GetRelativeHealth; space::Weapon::health); 0 destroyed; none / unknown: read as whole. A gun
    // not whole never shares a row with its like (the weapons box: h2_panels_weapons.cpp RowsOf, 9 Dec 05:06)
    Fact<float> health;
    Fact<int> sub; // its place on the ship (as Gear::sub: two of one kind are two guns)
    Fact<bool> on; // switched on (CEquip isActive); a group's guns are off while another group is the active one
    // where it can shoot, level round the ship: bit i the i-th of 32 equal parts from the nose to the tail, by starboard and by
    // port (space::PlayerGunArcs, the game's own test); unknown: not read, and no arc is drawn
    Fact<uint32_t> arcRight, arcLeft;
    Fact<bool> bears; // it can shoot toward the target now (its range not asked); none: no target
    Fact<uint32_t> key; // its archetype's id (the nickname's hash): its shot's colour through the patterns (h2_pattern.h ShotLook)
    Fact<float> draw;   // weapon energy a second while it fires (power_usage / refire_delay; reticle_model.h Gun::draw)
    Fact<float> refire, since; // its refire time and how long since its last shot (s; the game's own): its reload's ring (h2_panels_kit.h ReloadOf)
};
// A TURRET: a gun that can shoot abeam or aft (its arcs past the first 16 of 32 parts from the nose, by either side: the game's
// own test, muzzle cone counted) - what a fixed gun never can, so no name in a ship's or an equipment file decides it (the
// weapons box's turret arc, h2_panels_weapons.cpp, and the middle's gun mark read it). Its arcs not read: no
inline bool GunTurret(const Gun& g)
{
    constexpr uint32_t kAbeamOn = 0xFFFF0000u;
    return g.arcRight.Has() && g.arcLeft.Has() && ((g.arcRight.v | g.arcLeft.v) & kAbeamOn);
}
struct Launcher
{
    Fact<int> kind; // LauncherKind
    Fact<std::wstring> munition;
    Fact<int> rounds;
    Fact<bool> ready;
    Fact<float> reload; // 0..1 (1 ready)
    Fact<float> refire, since; // as Gun's (a dropper's too)
    Fact<int> sub;      // its place on the ship (Gun::sub)
    Fact<float> health; // as Gun::health
    Fact<bool> lock;    // ITS seeker holds the target (none: no seeker)
    Fact<float> reach;  // how far its seeker sees (m): farther than that the game never locks (hudinfo.cpp MissileLock)
    Fact<uint32_t> key; // its archetype's id (Gun::key): its launch flash's colour
};
// a weapon destroyed this flight: the game takes it off the ship (docs\game\ships_equipment.md), so it is in neither list
// above - only the weapons box shows it, in the row it had (h2_gamefin.h carries it)
struct LostWeapon
{
    Fact<bool> launcher;     // of the launchers; else of the guns
    Fact<int> at;            // its place in that list, the lost ones counted in
    Fact<std::wstring> name; // its row's words: the gun's name, the launcher's munition
    Fact<int> group;         // a gun's, as Gun::group
    Fact<int> kind;          // a launcher's, LauncherKind
    Fact<int> sub;           // the place on the ship it had (Gun::sub): which weapon's row it is that broke
    Fact<int> rounds;        // a launcher's, still aboard (Launcher::rounds)
    Fact<bool> turret;       // a gun's: it was one (GunTurret); its arcs never read: unknown
};
struct Weapons
{
    std::vector<Gun> guns;
    Fact<int> active; // the active group, none: no groups
    std::vector<Launcher> launchers;
    Fact<float> reach; // OUR guns' reach (m)
    std::vector<LostWeapon> gone; // the guns and launchers destroyed this flight, in their lists' order
};

// ---- supplies aboard (their pictures are the install's: Assets, h2_frame.h)
struct Supplies
{
    Fact<int> nano, batt, cm, mines;
};

// ---- input: a binding as the player sees it
struct Binding
{
    Fact<int> glyph;          // the pad button (glyphs::Id), none: a key
    Fact<std::wstring> key;   // the keyboard key's name
    Fact<bool> hold;
    Fact<int> with;           // the button held with it (the LB layer's: a chord); none, unknown: it alone
};
// a D-pad direction as the bindings give it: the action its press does (any action - today the supplies, after the full
// controller rebinding whatever the player puts there; HUD 2 shows that action, never assumes one)
struct PadSlot
{
    Fact<int> action;        // presets::Action's number (h2_gamefill.h asserts the ones below); none: nothing bound
    Fact<std::wstring> word; // the action in the player's words (presets::ActionWord): an action with no picture shows it
};
// the actions HUD 2 shows with a picture and a count (the supplies), as presets::Action numbers them
enum PadAction : int
{
    kActNanobot = 28,
    kActBattery = 29,
    kActCm = 30,
    kActMine = 31,
};
struct Input
{
    Fact<int> device; // Device
    Fact<int> family; // PadFamily (unknown: every key chip today's, h2_buttons.h)
    Binding fire, launch, targets, torpedo;
    Binding slots[4]; // nanobots, batteries, countermeasures, mines (their keys: the keyboard row)
    PadSlot dpad[4];  // the D-pad's directions: up, right, down, left (the pad's cross)
    // the player's mouse flight on (core\game\fl.h MouseFlightOn, the one definition): toggled (its toggle action, at once)
    // or the hold engaged (past the game's own 0.25 s; a click on a HUD hotspot never engages it, docs\game\flight.md);
    // unknown: the calm reveal does not act (h2_sense.h CalmPointer). (Not hud2::FrameIn::mouseFlight: that one is the game
    // steering this frame, fl.h MouseSteers)
    Fact<bool> mouseFlightOn;
    // (TARGETINFO, as Target::sub) what steps the chosen part back and on: the game's own commands USER_PREV_SUBTARGET and
    // USER_NEXT_SUBTARGET (Shift+S and Ctrl+S as the install binds them, DATA\INTERFACE\keymap.ini): the keyboard's keys from the
    // keymap (h2_reads.cpp); the pad's by its layout (presets::Action NextPart, PrevPart), and what drops the part (WholeShip: the
    // pad's alone, the game has no key for it)
    Binding subPrev, subNext, subWhole;
};

// ---- the situation
struct Hit
{
    Fact<int> band;     // 0 shield, 1 hull
    Fact<float> share;  // the fall, 0..1
    Fact<float> side;   // -1 left .. 1 right
    // where it came from, in the own ship's frame (plan_050 unit 9, the sphere's hit flash on the hit's side): the heading
    // round the ship, degrees clockwise from ahead (90 right, 180 behind), and the height, degrees (+90 straight above).
    // The attacker's place (threat_model.h Threat::pos with hits this frame); unknown: no side to flash
    Fact<float> yaw, pitch;
};
struct Situation
{
    Fact<bool> combat, autopilot, tail; // (a missile homing on us: h2_threats.h MissileHoming)
    Hit hits[2];                        // this frame's falls
    Fact<uint32_t> tailId;              // the ship on the tail (the nearest astern: the game names none); none: none found
    Fact<float> nearRange;              // what counts as near for a threat: the own scanner's range (m)
    Fact<bool> travel;                  // on a trade lane or in a jump (cruise: Own::engine)
    Fact<bool> scanned;                 // a patrol of the navies or the police scans ours, or its demand for cargo stands
                                        // (core\game\patrolscan.h; an outlaw's scan is not told to the client)
    Fact<int> good;                     // something good happened this frame: Good (h2_situation.h GoodOf; none: nothing)
    Fact<bool> field;                   // the ship is in a field of mines, or of gas that explodes
    Fact<bool> ahead;                   // it is about to run into something solid, flown by hand
    Fact<bool> thrown, reached;         // this frame: it threw cargo out; the game said a mission's objective is reached
};
enum Good : int // (OW 1079: "a uniquely positive event")
{
    kGoodNone = 0,
    kGoodShield, // the shield back
    kGoodRepair, // a shield battery or a nanobot used
    kGoodPaid,   // credits paid in
    kGoodObjective, // a mission's objective reached
    kGoodAlly,      // a friend comes to the fight
    kGoodOdds,      // half of the hostiles or more are gone
};

// ---- the head of who speaks to the player (docs\game\hud.md "comm window"; drawn by h2_comm.h)
struct Comm
{
    Fact<int> head; // the host's picture id of it (none: nobody speaks, or who does has none)
    Fact<uint32_t> face; // which face that is, the game's own for it (core\game\commwin.h Face): another one, another picture
    Fact<float> t;  // seconds since it came (the light form's opening)
    Fact<float> gone; // seconds since the game closed its window, while the head fades away; none: it stands
};

// ---- the middle of the screen (plan_050 unit 8): the aim cursor and the lead points. Screen points are SHARES of the
// screen (x of W, y of H; off-screen values kept): one model draws at every size (flbench core --size)
enum LeadClass : int
{
    kLeadOther = 0, // in the list, no mark of its own unless the target (a capital ship, a station; aimlead.h kOther)
    kLeadShip,      // a fighter .. transport, a miner (aimlead.h kShip)
    kLeadAsteroid,  // a dynamic asteroid: lights fire-now, never a mark (docs\game\hud.md "The lead crosses")
};
struct Lead
{
    Fact<uint32_t> id;  // the object (0 a dynamic asteroid)
    Fact<float> x, y;   // its lead point on the screen (shares)
    Fact<bool> target;  // the player's target
    Fact<int> cls;      // LeadClass
};
struct Aim
{
    Fact<float> x, y;       // the cursor, the aim mark (shares; the game's mouse, which the pad moves too)
    Fact<bool> fireNow;     // the aim snap: a lead in gun range under the cursor (core\game\aimlead.h Frame::snap)
    std::vector<Lead> leads; // the lead points: every object on the screen whose lead lies in gun range (none in cruise)
    Fact<float> tx, ty, tr;  // the target's mark (its centre, shares; its radius, a share of H); none: no target or off the screen
    // the target off the screen (behind the camera too): its screen bearing, degrees, 0 right, clockwise (hud2_impl.h
    // tMark.ang); none: on the screen, no target, or on the view axis (plan_050 unit 9: the edge arrow)
    Fact<float> ta;
    // the own ship's box on the screen in third person (shares: the ship's physical radius round its position, through the
    // camera); none: the cockpit view, or the ship not in front of the camera. The break flash stands round it (h2_travel.h)
    Fact<float> sx0, sy0, sx1, sy1;
    // ... and how the camera sees it: where the camera is in the ship's frame (degrees clockwise from the nose: 180 behind;
    // degrees up), and how far the ship's up leans clockwise on the screen (h2_sphere.h Eye)
    Fact<float> eyeYaw, eyePitch, eyeRoll;
};
} // namespace h2
// ---- the top left and the edges (plan_050 unit 10): their facts and field lists in a file of their own
#include "h2_edges_model.h"
// ---- the fight round the ship: the threats' bodies and every shot that comes at it, in a file of their own too
#include "h2_threats.h"
#include "h2_window.h"
namespace h2
{

// ---- travel (plan_050 unit 9): the places the HUD points the player at - the waypoints, loot, other players - each on the
// screen (its point, shares) or off it (its bearing), and the navigation line to the waypoint as the host projects it
enum WayKind : int
{
    kWayWaypoint = 0, // the player's own waypoint (the first of the player's list in this system: indicators kWaypointRec 0)
    kWayObjective,    // the current objective's navmarker (kWaypointRec 1)
    kWayLoot,         // loot floating in space
    kWayPlayer,       // another player's ship (multiplayer: space::Contact::player)
    kWayHostile,      // a hostile ship or solar near the player (the game's own edge arrows' rule, 0x4F0900)
    kWayMission,      // an object the mission watches (a ship, a station, loot)
    kWayKinds
};
struct Way
{
    Fact<int> kind; // WayKind
    Fact<uint32_t> id;
    Fact<std::wstring> name;
    Fact<float> range; // m
    Fact<float> x, y;  // on the screen (shares); none: off it
    Fact<float> ang;   // off the screen: its bearing, degrees, 0 right, clockwise (as Aim::ta); none: on it or on the view axis
    // the object it stands on (a waypoint's: the record's id; loot, a player: itself): its attitude to the player (Attitude)
    // and its kind (WayObj); none: a point in space
    Fact<int> att, obj;
    Fact<bool> speaks; // it speaks on the comm now (a hostile's, the mission's)
    Fact<bool> mate;   // another player's ship in the player's group (core\game\mpgroup.h ShipInGroup, the game's own test); none: not read
};
enum WayObj : int
{
    kObjPoint = 0, // a bare point in space
    kObjLane,      // a trade lane ring, a jump gate or hole
    kObjBase,      // a base the player can dock with
    kObjOther,     // any other object (a ship, a planet, a wreck)
};
// AN OBJECT IN VIEW the HUD marks where it is (h2_marks.h): the game's own small boxes' objects (0x4EBF70: every ship and all
// loot on the screen, and what else the mission watches)
enum SpotKind : int
{
    kSpotShip = 0,
    kSpotLoot,
    kSpotOther, // a station, a gate: marked only because the mission watches it
};
struct SeenMark
{
    Fact<uint32_t> id;
    Fact<int> kind, att;             // SpotKind; its attitude to the player (Attitude)
    Fact<float> range;               // m
    Fact<float> x, y, r;             // on the screen (shares); its body's radius there (a share of the height)
    Fact<bool> hot, speaks, watched; // the mouse is on it; it speaks on the comm now; the mission watches it
    Fact<std::wstring> name;         // another player's alone: its faction and the player's name (as Way's kWayPlayer)
    Fact<bool> player;
};
// THE NAVIGATION LINE: the way to the waypoint as our autopilot would fly it (core\game\navway.h), a ribbon in the world.
// A point of it in the camera's frame (m: right, up, ahead) and the ribbon's right there (unit, banked with the bends), from
// its beginning behind and over the chase camera toward the waypoint and on along a trade lane; how hard it bends there (its
// bank, a share of the most: 0..1; unread: none)
struct NavPoint
{
    Fact<float> x, y, z, rx, ry, rz, bend;
};
// a stretch of it behind something solid: from .. to, m along its points
struct NavHide
{
    Fact<float> from, to;
};
struct NavLine
{
    std::vector<NavPoint> points; // empty: no line (no waypoint, or no way planned)
    std::vector<NavHide> hides;
    Fact<float> rail;             // where the trade lane starts (m along it; none: it has none)
    Fact<float> past;             // (the anchored line, a contender) where the ship's anchor stands (m along it): before it, the
                                  // way flown; none: no way flown is drawn (the approved line)
    Fact<float> light;            // the share of its light it is drawn at (0..1; none or unread: all of it)
};
// how the line is seen: the camera (a point stands at cx + fx x / z of the screen's width, cy - fy y / z of its height), the
// ship's speed over its cruise speed and its turn rate over its top one (facts of the ship: the line in the world takes neither
// for its shape or its pattern; a look's nav_flow_pace alone adds the pace to its chevrons' speed)
struct NavView
{
    Fact<float> fx, fy, cx, cy, pace, turn;
};
// the game's own colours (approved 03:40 9 Dec: "The game clearly defines colors for friendies, neutral and hostiles, as
// well as a unique color for something is also a waypoint"), 0xRRGGBB as the install defines them (Freelancer.exe's
// HudReputationColor 0x45A4E0 and the waypoint draws: hostile 0x679BA8, friendly 0x679BAC, neutral 0x679B84, waypoint
// 0x679B80; a mod may rewrite them); none: the vanilla values (h2_travel.cpp GameColour)
struct GameColours
{
    Fact<uint32_t> hostile, friendly, neutral, waypoint;
    Fact<uint32_t> group; // a ship of the player's group (the game tests it before the standing)
    int set = 0; // the player's colour-blind preset (the setting color_blind; h2_sight.h SightSet), over them and over the look's
};
struct Travel
{
    std::vector<Way> ways;
    std::vector<SeenMark> spots; // (the target among them: it has its bracket, no mark)
    NavLine line;         // the line (a change of it glides: navway.h Track)
    NavView view;
    Fact<int> lineKind;    // WayKind of the waypoint the line runs to
    GameColours colours;
};

// ---- the pad's LB layer (plan_050 unit 11; h2_lb.h draws it; core\ui\lbmod.h the rules, modules\hud\src\h2_lbfill.h the fill)
struct LbEntry // one action the LB modifier offers
{
    Fact<int> act;    // lbmod::Act
    Fact<int> button; // its chord's button under LB (glyphs::Id)
    Fact<bool> ready; // its needs met (a target, a ship targeted, another group, a disruptor); false: greyed
    Fact<std::wstring> word;
    Fact<std::string> icon; // the picture of the game's button for it (or ours), as Maneuver::icon; none: it has no button, or that no picture
};
struct PickRow // a row of the target picker
{
    Fact<uint32_t> id;     // the object (0: the mission waypoint)
    Fact<std::wstring> name, verb; // what A would start on it (ATTACK / DOCK / FLY TO / TRACTOR)
    Fact<float> range;     // m
    Fact<int> attitude;    // Attitude
    Fact<bool> waypoint, attacker; // the mission waypoint; it has the player targeted
};
struct PickCat
{
    Fact<int> rows; // the category's rows
};
struct Picker
{
    Fact<bool> open;
    Fact<int> cat;        // 0 THREATS, 1 MISSION, 2 NAVIGATION, 3 SHIPS, 4 LOOT
    PickCat cats[5];      // each category's
    Fact<int> focus, first, total; // the focused row, the first shown, the category's rows
    std::vector<PickRow> rows;     // the rows shown, from `first`
};
struct GoalRow // a row of the autopilot goal panel
{
    Fact<std::wstring> word, line;
    Fact<bool> ready;
};
struct Goals
{
    Fact<bool> open;
    Fact<int> tab, focus, first; // 0 ACTIONS, 1 QUEUE, 2 SETTINGS; the focused row; the first shown
    Fact<std::wstring> title;
    std::vector<GoalRow> rows;
};
struct GroupGun // a gun of the ship in the weapon groups' editor
{
    Fact<std::wstring> name;
    Fact<bool> on;  // in the group shown
    Fact<bool> can; // it can be switched (the game has a command for its first ten weapons)
};
struct GroupEdit // the weapon groups' editor, the weapons box's own drawer (h2_groupedit.h; core\ui\padboxes.h fills it)
{
    Fact<bool> open;
    Fact<int> group, with, focus; // the group shown, the active one (1 ..); the groups that have guns (bit g - 1); the gun in hand
    Fact<int> accept, back;       // the menus' two buttons as the player has them (glyphs::Id; none: A, B)
    std::vector<GroupGun> guns;
};
struct Pad
{
    Fact<bool> on;   // the modifier is the LB hold's (the LB layer standing, lbmod::ChordSetNow; the pad the device)
    Fact<bool> held;  // LB down
    Fact<bool> shown; // held past the hints' delay
    Fact<int> set;    // the chord set
    std::vector<LbEntry> entries;
    Fact<int> lastAct;   // the last chord's action (none: no chord yet)
    Fact<bool> lastDone; // ... done (false: refused)
    Picker picker;
    Goals goals;
    Binding nearest; // the targeting press (the old cue's, hud2_impl.h nearestBtn)
    Fact<std::wstring> nearestWord; // what it does now (presets::TargetPressWord)
    Fact<std::wstring> filter; // the contact list's filter kind (hud2_impl.h kListFilters; "OFF": the list hidden)
    Fact<bool> torpedoChord;   // his shoulders: LB + RB together the torpedoes, RB held the cruise disruptor (lbmod.h Offer)
    Fact<int> modifier, partner; // ... the two buttons as the player has them bound (glyphs::Id; none: LB, RB)
    GroupEdit groupEdit;
};
// ---- the arch's finish and the last borrowed pieces (plan_050 unit 12, h2_arch12.h): the cruise disruption's run-down,
// the equipment's wear and its losses (OW 1073 damage spectrum, 1088 / 1095 the lost item's own name at its own place), the
// objective banner, the subtitles' line, the comm feed, the chat and the speedrun clock (HUD 2 draws them all on its own,
// OW 1227 2c)
enum ItemKind : int
{
    kItemGun = 0,  // a gun (it draws weapon energy)
    kItemLauncher, // a launcher of rounds: missiles, torpedoes, mines, countermeasures, a cruise disruptor
    kItemOther,
    kItemShield,   // the shield generator
    kItemEngine,
    kItemThruster,
    kItemCmDropper,
    kItemMineDropper,
};
struct Gear // (an item of the ship's equipment)
{
    Fact<uint32_t> id;       // its archetype (nickname hash)
    Fact<int> sub;           // its place on the ship (the sub-object id: two of one kind are two items)
    Fact<std::wstring> name; // the game's own name for it
    Fact<int> kind;          // ItemKind
    Fact<float> health;      // its hit points' share 0..1
    Fact<bool> lost;         // destroyed this flight (the game takes a destroyed item off the ship: docs\game\ships_equipment.md:142)
    Fact<float> lostAge;     // seconds since it was lost
};
enum ObjectiveKind : int
{
    kObjectiveNew = 0,
    kObjectiveAgain, // the one that stands, shown again: by the player's key, by the mission, after a load
    kObjectiveNone   // no objective: the game saved, a new level
};
struct Fin
{
    Fact<float> disrupt;          // a cruise disruption's wait left, a share 1..0 (none: no disruption; its seconds: own.cruise_seconds)
    std::vector<Gear> items;     // the guns' and launchers' wear, the lost ones kept for the flight
    Fact<std::wstring> objective; // the words the game's banner showed last: an objective, or another line it puts through it
    Fact<float> objectiveAge;     // seconds since it showed them (none: none since the load)
    Fact<int> objectiveKind;      // ObjectiveKind (none: a new one)
    Fact<int> objectiveSeq;       // which showing it is: the same objective shown again is another
    Fact<float> runTime;          // the speedrun clock (s; none: no run on, core\ui\runclock.h)
    Fact<std::wstring> runSplit;  // its next checkpoint's name
    Fact<float> runDelta;         // the last segment against the best (s, + slower), or the running one once behind; none: neither
};

// ---- the sensor-range cue (h2_sense.h; the design: ..\.flvibed\lane_scratch\sensecue\design.md): the
// one cue the rule (h2_sense.h SenseStep) shows now - an object that entered the game's own "near" for its kind while the
// frame is calm. id none: no cue. Its place on the screen (x, y shares; off it: ang, degrees clockwise from right as
// Aim::ta) and round the own ship (yaw clockwise from ahead, pitch up, degrees), as the host projects them
enum SenseKind : int
{
    kSenseShip = 0,
    kSensePlayer, // another player's ship (multiplayer only)
    kSenseSolar,  // a station, planet, gate, hole or lane ring
    kSenseLoot,
    kSenseKinds
};
struct Sense
{
    Fact<uint32_t> id;
    Fact<int> kind;            // SenseKind
    Fact<int> cls;             // its class (h2_sense.h SenseClass: the higher, the more important)
    Fact<int> attitude;        // Attitude
    Fact<std::wstring> name;   // as the list names it (the game's own name; an "Unknown" object is never told)
    Fact<int> count, more;     // its group's ships (1: alone); other arrivals merged into it (+n)
    Fact<float> range;         // m, its centre
    Fact<float> x, y, ang;     // on the screen / its bearing off it
    Fact<float> gx0, gy0, gx1, gy1; // a group: its ships on the screen, their extent (shares; h2_sense.h SenseGroupBox); none: alone, or one in view
    Fact<float> yaw, pitch;    // round the own ship
    Fact<float> age;           // seconds since the cue began (a merge renews its end, not its age)
    Fact<float> left;          // seconds until the rule ends it
};

// the parts of the HUD that fall asleep by themselves in calm flight and wake for what touches them: one rule, the host's
// (core\game\hudwake.h Elem; h2_gamefill.h holds the two to the same numbers). Which element is which part: h2_elements.h WakeOf
enum WakeBit : int
{
    kWakeArch = 3,   // (the ring's bit and the ship panel's: the arch is both)
    kWakeArms = 4,   // the weapons and the supplies
    kWakeTarget = 8, // the target's card, the contacts
    kWakeNav = 16,   // the Neural Net panel
    kWakeAll = 31
};

// ---- what the host hands in (not facts)
// a window of another program drawn over the HUD (FLUF's: core\ui\flufaware.h), in shares of the screen
struct OverWindow
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool takes = false; // it takes the mouse (its program's own rule, read not judged: core\hud_bus.h HudFlufWindow::mouse); a toast does not
    bool solid = false; // our frame stands round it (a mod's own window: h2_game.cpp ModFrames), its ground dark: a part wholly under it is not drawn, not dimmed
};
// WHOSE A PRESS IS: at (x, y), in shares of the screen, the press is a window's that lies there and takes it; else the HUD's
inline bool TakenAt(const std::vector<OverWindow>& over, float x, float y)
{
    for (const OverWindow& o : over)
        if (o.takes && x >= o.x0 && x < o.x1 && y >= o.y0 && y < o.y1)
            return true;
    return false;
}
constexpr float kGlowMost = 8; // (Given::glow)
struct Given
{
    int scene = kSceneNone; // Scene
    // in flight, the game's letterbox is up (a lane's or a gate's entry, a launch's tail, a scene in flight): no row stands,
    // only the subtitles (hud2_presets.md 1.4), the frame made for the flight kept (not a scene of its own: the bars' end
    // draws at once, h2_frame.cpp SetupKey). Bars under the game's cinematic or docking camera (gamemode Cutscene) are no
    // flight scene. The HUD hidden the same (hud2.cpp RowsOnly): only the marked rows stand (Row::bars)
    bool bars = false;
    int W = 0, H = 0;       // the screen (px)
    int view = kViewChase;  // View
    int hudSize = 1;        // 0 small, 1 normal, 2 large
    // THE BENCH'S CONTENDER (HUDSPACE phase 2, 17 Dec 2026; never a player setting, never set by the game: its adapter leaves
    // it 0): which text contender of the flight table the HUD size draws (h2_elements.h FlightTextAt: 0 the default; Small
    // 1..4 = S0..S3, Normal and Large 1 = a, 2 = b). Until the maintainer picks. (The gaps' contender P2 is the flight HUD's
    // own since 18 Dec, OW 2071: h2_elements.h GapsAt; the one base and its text table B, the flight's own since 18 Dec,
    // OW 2080 / 2088-2090: h2_onebase.h, h2_paint.h PenBaseEm)
    int textPick = 0;
    float floor = 0;        // (read by no rule since the one text table, h2_elements.h SizesFor: a field of the bench's files)
    std::string house;      // "" the base look; a house's key (h2_house.h: "LI", "OR"); one with no row draws the base, said
    int situation = 0;      // the frame's situation (h2_house.h Sit: 0 calm); the game's from the facts (h2_situation.h)
    int motion = 0;         // 0 full, 1 fades only, 2 none
    bool flow = false;      // the setting pattern_flow: the meters' patterns never rest (h2_pattern.h PatternFlow)
    float flashes = 1;      // the setting Hit effects (OW 1814 "Yes, calm the HUD too"): every flash's share, 1 Full, 0.5 Soft,
                            // 0 Off; read by the life alone (h2_life.h LifeNow::fx)
    float glow = 1;         // the setting hud_glow (OW 2360): every glow's strength times it (h2_paint.h Look::glowK); 0 none, 1 the one balance (kGlow)
    int dark = 0;           // the setting dark_mode (OW 1995): DarkSet's (h2_sight.h Suit, over the house's look)
    int numbers = 0;        // SHIELD % / HULL % over the arch (the setting hud_numbers): 0 when low or just hit, 1 always, 2 never
    int wake = kWakeAll;    // which parts of the HUD are awake, WakeBit's: the rest fades out (the setting hud_fade; core\game\hudwake.h)
    float opacity = 1;      // the whole frame's alpha (the setting hud_opacity, flight alone): every draw's at once (h2_frame.cpp Plan), the
                            // wash-out guard whole under it (the words keep their dark ground)
    float fade = 1;         // how far the flight HUD is in (the setting hud_transition's clock, hud2_frame.cpp StepStart): the light of every
                            // element but those that stand with the HUD hidden too (Row::bars); h2_frame.cpp Under
    int partsOff = 0;       // the parts the player turned off (the setting hud_parts; core\ui\hudparts.h Mask): placed as ever, never shown, their places kept empty
    int partsClosed = 0;    // ... and those closed to their title bar (h2_panels_kit.h ClosedHeight)
    int partsSecond = 0;    // ... and those on in their second form (hudparts.h Part::second: the threat sphere above the target list)
    int promptShow = 0;     // the setting hud_prompts: 0 the context prompts always stand, 1 they show on a change or an action, then rest (h2_rules.h)
    bool acted = false;     // the player did something since the last frame (hud2_frame.h StepFacts::action), what wakes the context prompts
    bool groupCue = true;   // the setting group_cue: the chosen group's number hollow while its guns do not reach the target (GroupReaches)
    bool energyBand = false;   // the setting energy_band: the weapon energy as a third band of the arch (OW 1245; else as the arch's look says)
    bool commHologram = false; // the setting comm_hologram: the speaker a free bust of light (OW 1277 "B2"; else as the edges' look says)
    bool targetRings = false;  // the setting target_rings: the held target's shield and hull as two rings round it, not two bars (OW 2509; h2_travel.cpp)
    std::vector<OverWindow> over; // other programs' windows over the HUD: the parts they cover dim (h2_frame.cpp Under), a press on one that takes it is its own (TakenAt)
    double t = 0;           // the clock (s)
};

// a character with an identifying colour of its own, among the names this frame shows (the subtitles' speaker table:
// core\ui\talk.h ownColour; the adapter asks it for each name it hands in): its name keeps that colour (NameRgb)
struct Character
{
    Fact<std::wstring> name; // as the game names it (the model's names compare whole)
    Fact<uint32_t> rgb;      // 0xRRGGBB
};
// THE SUBTITLES as the Subtitles module laid them out (core\ui\subsbox.h; the game's fill: h2_subsfill.h): which lines, their
// rows and pages, their place, size and times are the module's; the element `subs` draws them in HUD 2's look (h2_subs.h).
// Places in px of the screen
// a word being spoken: its letters [from, to) of the row's text, how lit (0..1: the module's word pop, its timing)
struct SubLit
{
    Fact<int> from, to;
    Fact<float> k;
};
struct SubRow
{
    Fact<std::wstring> text;
    Fact<int> name; // the letters at its start in the speaker's colour (the inline "Name: "; all of them: a name row)
    Fact<float> y;  // its middle
    std::vector<SubLit> lit; // its words being spoken, brightened (h2_subs.cpp)
};
struct SubLine
{
    Fact<uint32_t> rgb;     // the speaker's colour (0xRRGGBB)
    Fact<uint32_t> text;    // the text's colour, the player's (0xRRGGBB, [Subtitles] text_color); unknown: the look's white
    Fact<bool> hostile;     // a hostile speaker's line: HUD 2's hostile mark before its first row ([Subtitles] hostile_marker)
    Fact<float> x;          // the rows' centre
    Fact<float> top, bottom; // its block from the first row's top to the last row's foot
    Fact<float> px;         // the text size
    Fact<float> age;        // seconds since it came (the frame's clock)
    Fact<float> gone;       // seconds since it began to go; unknown: it stands
    std::vector<SubRow> rows; // its page's rows, top first
};
struct Subs
{
    Fact<bool> box; // in the house's panel (the player's setting "Box behind subtitles"); else bare, the default
    Fact<float> size; // the player's text size, a share of the screen's height (core\ui\subsbox.h kSizes): the letters made ahead (h2_ahead.h)
    std::vector<SubLine> lines;
};
// an item's picture by its number: the install's own file (a good's item_icon, under DATA\). A saved model's alone (`hud2
// model`), so the bench reads the pictures the game showed; a frame in play names none (the host holds them: h2_pictures.h)
struct ArtFile
{
    int id = 0;
    std::string file;
};

struct Model
{
    Given given;
    Own own;
    Target target;
    std::vector<Contact> contacts;
    std::vector<Contact> allies; // the ships that fight the player's foes (h2_allies.h), every one, in the order of the list's foot
    ListAwake awake;
    Fact<int> hostiles; // hostile ships near enough for the targeting press (its own rule)
    Fact<int> filter;   // the contact list's filter the player picked (ListFilter; kFilterNone: none); the mouse's tabs (h2_panels_list.cpp)
    Weapons weapons;
    Supplies supplies;
    Input input;
    Situation situation;
    Comm comm;
    Aim aim;
    Travel travel;
    Pad pad;
    Fin fin;
    Sense sense;
    Edges edges; // the top left and the edges (h2_edges_model.h)
    Threats threats; // the threats' bodies and the shots at the ship (h2_threats.h)
    std::vector<Character> characters; // the shown names' own colours (none: every name in its standing's)
    std::vector<Window> windows;       // the docked pages, menus and pop-ups as plain facts, the top one last (h2_window.h)
    std::vector<ArtFile> art;          // a saved model's: the files of the item pictures it names
    Subs subs;                         // the subtitles the Subtitles module laid out (h2_subs.h draws them)
};
// every row the contact list may show: `row(const Contact&)` for each (what its pictures, its bars and its names' colours are asked for)
template <class F> void EachRow(const Model& m, F&& row)
{
    for (const std::vector<Contact>* of : {&m.contacts, &m.allies, &m.awake.rows})
        for (const Contact& c : *of)
            row(c);
}
// a ship that fights on the player's side: it stands at the list's foot, not among the rows over it
inline bool IsAlly(const Model& m, const Fact<uint32_t>& id)
{
    return id.Has() && std::any_of(m.allies.begin(), m.allies.end(), [&](const Contact& a) { return a.id.Has() && a.id.v == id.v; });
}

// A NAME'S COLOUR, one rule for every HUD 2 panel that names a ship or a speaker (the list's rows, the card's name, the
// side chat and the spoken line; the owner, 9 Dec: "Name in standing color, and I also think I want this for
// other panels that show names"): the game's own HUD colour for its standing to the player - Freelancer.exe's
// HudReputationColor 0x45A4E0 picks hostile at or under -0.6, friendly at or over 0.6, else neutral (core\flexe.h
// HudColour*), the colours the install's (GameColours; none read: the vanilla ones); the standing itself is the model's
// attitude fact (the adapter's band). The game's neutral is white, so a neutral name stays white. A character with an
// identifying colour of its own keeps it (Model::characters; the owner, 9 Dec: "their identifying colors are kept, though
// they still get the same holoHUD treatment other names get"): `own` true. NameRgb false: the name in the look's white
// (an unknown standing).
// THE GROUP'S COLOUR, the one place it is said: the game's own (its pink, #FF7EFD; a mod's where it sets another), never the allies'
// green - the maintainer, 20 Dec 2026 (OW 2449): "Group is not the same as normal allies, that's why we keep the group's unique color."
constexpr uint32_t kVanillaGroupRgb = 0xFF7EFD;
inline uint32_t GroupRgbOf(const GameColours& g) { return g.group.Has() ? g.group.v & 0xFFFFFFu : kVanillaGroupRgb; }
static_assert(kSightWaypoint != kNeutral && kSightWaypoint != kHostile && kSightWaypoint != kFriendly, "the waypoint's colour is no standing's");
inline uint32_t StandingRgb(const GameColours& g, int attitude)
{
    auto c = [](const Fact<uint32_t>& f, uint32_t vanilla) { return f.Has() ? (f.v & 0xFFFFFFu) : vanilla; };
    return SightStanding(g.set, attitude, attitude == kHostile ? c(g.hostile, 0xBF1D1Du) : attitude == kFriendly ? c(g.friendly, 0x3BBF1Du) : attitude == kSightWaypoint ? c(g.waypoint, 0xCE5AFFu) : c(g.neutral, 0xFFFFFFu));
}
// THE FLOOR: a standing's colour darker than kNameFloorL (relative luminance, WCAG 2) is made brighter in its own hue until it reaches it, and only
// what its hue alone cannot give is mixed in from white: the least of either; a light colour untouched. 0.42 (the maintainer, 23 Dec 2026, "Names are
// lighter ... the only one that reads well over a planet too"): in a fight the game's hostile BF1D1D stands 3.3 to 5.8 : 1 beside its letters in the
// target list, over a planet 1.6 to 2.7 : 1 (0.25, mixed toward white at once: 1.1 to 2.6 : 1, over a planet as light as what was round it).
// It is a name's and a standing word's alone (NameFloor). A word in a colour of its own, a mark and a ship's outline are read by their colour itself:
// they stay as near the game's as they can be seen (OwnFloor).
constexpr float kNameFloorL = 0.42f, kOwnFloorL = 0.25f;
inline float SrgbLum(uint32_t rgb)
{
    auto lin = [](uint32_t c) {
        const float s = static_cast<float>(c & 0xFFu) / 255.0f;
        return s <= 0.04045f ? s / 12.92f : std::pow((s + 0.055f) / 1.055f, 2.4f);
    };
    return 0.2126f * lin(rgb >> 16) + 0.7152f * lin(rgb >> 8) + 0.0722f * lin(rgb);
}
inline uint32_t LiftTo(uint32_t rgb, float least)
{
    const uint32_t most = std::max({rgb >> 16 & 0xFFu, rgb >> 8 & 0xFFu, rgb & 0xFFu, 1u});
    for (int step = 0; step <= 64; ++step) // (to its hue at its brightest, then to white)
    {
        const float up = std::min(1.0f, static_cast<float>(step) / 32.0f), k = 1 + up * (255.0f / static_cast<float>(most) - 1), t = std::max(0.0f, static_cast<float>(step) / 32.0f - 1);
        auto mix = [k, t](uint32_t c) { return static_cast<uint32_t>(std::lround(std::min(255.0f, k * static_cast<float>(c & 0xFFu)) * (1 - t) + t * 255.0f)); };
        const uint32_t out = mix(rgb >> 16) << 16 | mix(rgb >> 8) << 8 | mix(rgb);
        if (SrgbLum(out) >= least)
            return out;
    }
    return 0xFFFFFFu;
}
inline uint32_t NameFloor(uint32_t rgb) { return LiftTo(rgb, kNameFloorL); }
inline uint32_t OwnFloor(uint32_t rgb) { return LiftTo(rgb, kOwnFloorL); }
// a standing's colour as a name or a word in it wears it. A colour-blind preset's are told apart by how light they are as well (h2_sight.cpp kSight,
// searched for that): not lifted to one lightness
inline uint32_t StandingName(const GameColours& g, int attitude)
{
    const uint32_t rgb = StandingRgb(g, attitude);
    return g.set ? OwnFloor(rgb) : NameFloor(rgb);
}
inline bool OwnRgb(const Model& m, const Fact<std::wstring>& name, uint32_t& rgb)
{
    if (!name.Has() || name.v.empty())
        return false;
    for (const Character& c : m.characters)
        if (c.name.Has() && c.rgb.Has() && c.name.v == name.v)
            return rgb = c.rgb.v & 0xFFFFFFu, true;
    return false;
}
inline bool NameRgb(const Model& m, const Fact<int>& attitude, const Fact<std::wstring>& name, uint32_t& rgb, bool& own)
{
    own = OwnRgb(m, name, rgb);
    if (own)
        return true;
    if (!attitude.Has() || attitude.v < kNeutral || attitude.v > kFriendly)
        return false;
    rgb = StandingName(m.travel.colours, attitude.v);
    return true;
}
// ONE POINTER AN OBJECT OFF THE SCREEN (the maintainer, 12 Dec 23:10: "duplicate arrows pointing at the waypoint when it's
// off-screen"): the target's edge arrow (h2_travel.cpp; approved 03:09 9 Dec) points at the target, in its colour (a waypoint's
// when it is one, approved 03:40 9 Dec); while it is placed every other edge mark of the same object - a waypoint's, loot's
// or a player's small arrow, the sensor cue's chevron (ElementOut::pointed) - yields to it. An id is the target's when both
// are read and equal (a waypoint on a bare point: the HUD's waypoint object made for it, space::ReadWaypointObject)
inline bool IsTarget(const Model& m, const Fact<uint32_t>& id) { return id.Has() && id.v != 0 && m.target.id.Has() && m.target.id.v == id.v; }
// an element the player turned off, or closed to its title bar. WHOEVER DECIDES BY ANOTHER ELEMENT'S BEING THERE asks these: one that is
// off is placed as any (Frame::Build takes it out last), so its place alone does not say that the player sees it
inline bool TurnedOff(const Model& m, const char* element) { return m.given.partsOff && hudparts::Has(static_cast<uint32_t>(m.given.partsOff), element); }
inline bool Closed(const Model& m, const char* element) { return m.given.partsClosed && hudparts::Has(static_cast<uint32_t>(m.given.partsClosed), element); }
inline bool SecondForm(const Model& m, const char* element) { return m.given.partsSecond && hudparts::Has(static_cast<uint32_t>(m.given.partsSecond), element); }
// the target card's standing tag (FRIENDLY, NEUTRAL): its standing's colour as a name has it, lifted to the floor - a friend's
// tag never in the hostile tint. False: the look's tint (HOSTILE, the approved salmon; an unknown standing)
inline bool TagRgb(const Model& m, const Fact<int>& attitude, uint32_t& rgb)
{
    if (!attitude.Has() || (attitude.v != kFriendly && attitude.v != kNeutral))
        return false;
    return rgb = StandingName(m.travel.colours, attitude.v), true;
}
// seconds since the own ship's shield generator was destroyed this flight (Fin::items); kLongGone: it is gone, nothing says since when
// (a state with no event: never in the game, h2_gamefin.h sets each loss's age); < 0: it was not, or nothing says so
constexpr float kLongGone = 1e5f;
inline float GeneratorGone(const Model& m)
{
    for (const Gear& it : m.fin.items)
        if (it.kind.Has() && it.kind.v == kItemShield && it.lost.Has() && it.lost.v)
            return it.lostAge.Has() && it.lostAge.v >= 0 ? it.lostAge.v : kLongGone;
    return -1;
}
// Whether the chosen weapon group's guns reach the target (the maintainer, 19 Dec,"Solid or hollow": the group's number at the
// cursor, h2_middle.cpp GunRow). REACH as the target card's range line has it, its one source: Weapons::reach, the longest
// reach of the guns switched on (the chosen group's, and an auto turret that is on: space_weapons.cpp GunReach), seeking
// rounds left out - so one gun that reaches is enough; against the range to the target's surface. True with no target, and while either is not read: nothing is said;
// and with the setting off (Given::groupCue): the number always solid. `was`: what it said last; a target at the edge of the reach does not
// make it flicker
constexpr float kReachHeld = 1.02f; // (once in reach, out of it this much past it)
inline bool InReach(const Fact<float>& range, const Fact<float>& reach, bool was)
{
    return !range.Has() || !reach.Has() || !(reach.v > 0) || range.v <= reach.v * (was ? kReachHeld : 1.0f);
}
inline bool GroupReaches(const Model& m, bool was = false) { return !m.given.groupCue || InReach(m.target.range, m.weapons.reach, was); }

// ... whether a launcher does (OW 1231 "Yes, icon says it"): by its own seeker's range; true where either is not read
inline bool LauncherReaches(const Model& m, const Launcher& l, bool was = false) { return InReach(m.target.range, l.reach, was); }

// The given checked before anything is drawn: false and why when the renderer cannot draw for it (the one place a
// screen's size is tested: the renderer itself never branches on it, design.md section 4).
inline bool Check(const Given& g, std::string& why)
{
    if (g.scene < 0 || g.scene >= kScenes)
        return why = "scene out of range", false;
    if (g.W < 1 || g.H < 1 || g.W > 16384 || g.H > 16384)
        return why = "screen size out of range", false;
    if (!std::isfinite(g.floor) || g.floor < 0 || !std::isfinite(g.t))
        return why = "floor or clock not finite", false;
    if (!(g.flashes >= 0 && g.flashes <= 1))
        return why = "flashes out of 0..1", false;
    if (!(g.glow >= 0 && g.glow <= kGlowMost))
        return why = "glow out of 0..8", false;
    if (!(g.opacity >= 0 && g.opacity <= 1) || !(g.fade >= 0 && g.fade <= 1))
        return why = "opacity or fade out of 0..1", false;
    for (const OverWindow& o : g.over)
        if (!std::isfinite(o.x0) || !std::isfinite(o.y0) || !std::isfinite(o.x1) || !std::isfinite(o.y1))
            return why = "a window over the HUD not finite", false;
    if (g.hudSize < 0 || g.hudSize > 2 || g.view < 0 || g.view >= kViews || g.motion < 0 || g.motion > 2 || g.situation < 0 || g.situation > 8 || g.wake < 0 || g.wake > kWakeAll)
        return why = "a setting out of range", false;
    if (g.textPick < 0 || g.textPick > 4)
        return why = "a bench contender out of range", false;
    return true;
}

// The model's carry across frames that every adapter shares (design.md section 1): a contact's arrival number. An id seen
// for the first time gets the next number; one gone longer than kForgetSec forgets its own. Pure; the caller keeps it.
struct Arrivals
{
    static constexpr double kForgetSec = 30.0;
    struct Seen
    {
        uint32_t id = 0, order = 0;
        double last = 0;
    };
    std::vector<Seen> seen;
    uint32_t next = 0;
    // the number for `id` at time `t` (also its refresh)
    uint32_t Of(uint32_t id, double t)
    {
        for (size_t i = 0; i < seen.size();)
            if (t - seen[i].last > kForgetSec || t < seen[i].last)
                seen.erase(seen.begin() + static_cast<long>(i));
            else
                ++i;
        for (Seen& s : seen)
            if (s.id == id)
                return s.last = t, s.order;
        seen.push_back({id, ++next, t});
        return next;
    }
};

// ---- the field lists (one per struct, every member once, in order)
template <class V> void Fields(V& v, Own& x)
{
    v("hull", x.hull), v("shield", x.shield), v("shield_state", x.shieldState), v("hull_max", x.hullMax), v("shield_max", x.shieldMax),
        v("speed", x.speed), v("speed_unit", x.speedUnit), v("throttle", x.throttle), v("engine", x.engine), v("boost", x.boost),
        v("cruise_charge", x.cruiseCharge), v("cruise_seconds", x.cruiseSeconds), v("power", x.power), v("ship_key", x.shipKey),
        v("shield_key", x.shieldKey), v("engine_key", x.engineKey), v("thruster_key", x.thrusterKey), v("batteries", x.batteries),
        v("nanobots", x.nanobots), v("pace", x.pace), v("turn", x.turn), v("slide", x.slide);
}
template <class V> void Fields(V& v, Target& x)
{
    v("id", x.id), v("name", x.name), v("cls", x.cls), v("faction", x.faction), v("attitude", x.attitude), v("level", x.level),
        v("shield", x.shield), v("hull", x.hull), v("range", x.range), v("closing", x.closing), v("reach", x.reach), v("shape", x.shape),
        v("arch", x.arch), v("hull_key", x.hullKey), v("shield_key", x.shieldKey), v("waypoint", x.waypoint), v("ap_focus", x.apFocus), v("speaks", x.speaks), v("eye_yaw", x.eyeYaw), v("eye_pitch", x.eyePitch), v("eye_roll", x.eyeRoll),
        v("parts", x.parts), v("mounts", x.mounts), v("sub", x.sub), v("sub_name", x.subName), v("sub_at", x.subAt), v("sub_count", x.subCount),
        v("sub_health", x.subHealth), v("scanned", x.scanned), v("cargo", x.cargo), v("count", x.count),
        v("pic", x.pic);
}
template <class V> void Fields(V& v, TargetMount& x) { v("arch", x.arch), v("place", x.place), v("health", x.health), v("armed", x.armed); }
template <class V> void Fields(V& v, TargetCargo& x) { v("name", x.name), v("count", x.count), v("pic", x.pic); }
template <class V> void Fields(V& v, TargetPart& x) { v("name", x.name), v("health", x.health); }
template <class V> void Fields(V& v, Contact& x)
{
    v("id", x.id), v("name", x.name), v("range", x.range), v("closing", x.closing), v("attitude", x.attitude), v("firing", x.firing),
        v("hitting", x.hitting), v("missiles", x.missiles), v("place", x.place), v("arrival", x.arrival), v("solar", x.solar), v("shield", x.shield), v("hull", x.hull),
        v("kind", x.kind), v("arch", x.arch), v("shield_key", x.shieldKey), v("loss", x.loss), v("shot_age", x.shotAge), v("foe", x.foe);
}
template <class V> void Fields(V& v, ListAwake& x) { v("on", x.on), v("rows", x.rows); }
template <class V> void Fields(V& v, Gun& x)
{
    v("name", x.name), v("group", x.group), v("ready", x.ready), v("firing", x.firing), v("health", x.health), v("sub", x.sub),
        v("on", x.on), v("arc_right", x.arcRight), v("arc_left", x.arcLeft), v("bears", x.bears), v("key", x.key), v("draw", x.draw), v("refire", x.refire), v("since", x.since);
}
template <class V> void Fields(V& v, Lead& x) { v("id", x.id), v("x", x.x), v("y", x.y), v("target", x.target), v("cls", x.cls); }
template <class V> void Fields(V& v, Aim& x)
{
    v("x", x.x), v("y", x.y), v("fire_now", x.fireNow), v("leads", x.leads), v("tx", x.tx), v("ty", x.ty), v("tr", x.tr);
    v("ship_x0", x.sx0), v("ship_y0", x.sy0), v("ship_x1", x.sx1), v("ship_y1", x.sy1), v("ta", x.ta);
    v("eye_yaw", x.eyeYaw), v("eye_pitch", x.eyePitch), v("eye_roll", x.eyeRoll);
}
template <class V> void Fields(V& v, Launcher& x)
{
    v("kind", x.kind), v("munition", x.munition), v("rounds", x.rounds), v("ready", x.ready), v("reload", x.reload), v("sub", x.sub),
        v("health", x.health), v("lock", x.lock), v("reach", x.reach), v("key", x.key), v("refire", x.refire), v("since", x.since);
}
template <class V> void Fields(V& v, LostWeapon& x)
{
    v("launcher", x.launcher), v("at", x.at), v("name", x.name), v("group", x.group), v("kind", x.kind), v("sub", x.sub), v("rounds", x.rounds),
        v("turret", x.turret);
}
template <class V> void Fields(V& v, Weapons& x)
{
    v("guns", x.guns), v("active", x.active), v("launchers", x.launchers), v("reach", x.reach), v("gone", x.gone);
}
template <class V> void Fields(V& v, Supplies& x) { v("nano", x.nano), v("batt", x.batt), v("cm", x.cm), v("mines", x.mines); }
template <class V> void Fields(V& v, Binding& x) { v("glyph", x.glyph), v("key", x.key), v("hold", x.hold), v("with", x.with); }
template <class V> void Fields(V& v, PadSlot& x) { v("action", x.action), v("word", x.word); }
template <class V> void Fields(V& v, Input& x)
{
    v("device", x.device), v("family", x.family), v("fire", x.fire), v("launch", x.launch), v("targets", x.targets), v("torpedo", x.torpedo), v("slots", x.slots),
        v("dpad", x.dpad), v("mouse_flight_on", x.mouseFlightOn), v("sub_prev", x.subPrev), v("sub_next", x.subNext), v("sub_whole", x.subWhole);
}
template <class V> void Fields(V& v, Hit& x) { v("band", x.band), v("share", x.share), v("side", x.side), v("yaw", x.yaw), v("pitch", x.pitch); }
template <class V> void Fields(V& v, Way& x)
{
    v("kind", x.kind), v("id", x.id), v("name", x.name), v("range", x.range), v("x", x.x), v("y", x.y), v("ang", x.ang), v("att", x.att), v("obj", x.obj), v("speaks", x.speaks), v("mate", x.mate);
}
template <class V> void Fields(V& v, SeenMark& x)
{
    v("id", x.id), v("kind", x.kind), v("att", x.att), v("range", x.range), v("x", x.x), v("y", x.y), v("r", x.r), v("hot", x.hot), v("speaks", x.speaks),
        v("watched", x.watched), v("name", x.name), v("player", x.player);
}
template <class V> void Fields(V& v, NavPoint& x) { v("x", x.x), v("y", x.y), v("z", x.z), v("rx", x.rx), v("ry", x.ry), v("rz", x.rz), v("bend", x.bend); }
template <class V> void Fields(V& v, NavHide& x) { v("from", x.from), v("to", x.to); }
template <class V> void Fields(V& v, NavLine& x) { v("points", x.points), v("hides", x.hides), v("rail", x.rail), v("past", x.past), v("light", x.light); }
template <class V> void Fields(V& v, NavView& x)
{
    v("fx", x.fx), v("fy", x.fy), v("cx", x.cx), v("cy", x.cy), v("pace", x.pace), v("turn", x.turn);
}
template <class V> void Fields(V& v, GameColours& x) { v("hostile", x.hostile), v("friendly", x.friendly), v("neutral", x.neutral), v("waypoint", x.waypoint), v("group", x.group), v("set", x.set); }
template <class V> void Fields(V& v, Travel& x)
{
    v("ways", x.ways), v("spots", x.spots), v("line", x.line), v("view", x.view), v("line_kind", x.lineKind), v("colours", x.colours);
}
template <class V> void Fields(V& v, Situation& x)
{
    v("combat", x.combat), v("autopilot", x.autopilot), v("tail", x.tail), v("hits", x.hits), v("tail_id", x.tailId), v("near", x.nearRange);
    v("travel", x.travel), v("scanned", x.scanned), v("good", x.good), v("field", x.field), v("ahead", x.ahead), v("thrown", x.thrown), v("reached", x.reached);
}
template <class V> void Fields(V& v, Comm& x)
{
    v("head", x.head), v("face", x.face), v("t", x.t), v("gone", x.gone);
}
template <class V> void Fields(V& v, Gear& x)
{
    v("id", x.id), v("sub", x.sub), v("name", x.name), v("kind", x.kind), v("health", x.health), v("lost", x.lost), v("lost_age", x.lostAge);
}
template <class V> void Fields(V& v, Fin& x)
{
    v("disrupt", x.disrupt), v("items", x.items), v("objective", x.objective), v("objective_age", x.objectiveAge), v("objective_kind", x.objectiveKind), v("objective_seq", x.objectiveSeq),
        v("run_time", x.runTime), v("run_split", x.runSplit), v("run_delta", x.runDelta);
}
template <class V> void Fields(V& v, OverWindow& x) { v("x0", x.x0), v("y0", x.y0), v("x1", x.x1), v("y1", x.y1), v("takes", x.takes), v("solid", x.solid); }
template <class V> void Fields(V& v, Given& x)
{
    v("scene", x.scene), v("bars", x.bars), v("w", x.W), v("h", x.H), v("view", x.view), v("hud_size", x.hudSize), v("text_pick", x.textPick), v("floor", x.floor), v("house", x.house),
        v("situation", x.situation), v("motion", x.motion), v("flashes", x.flashes), v("numbers", x.numbers), v("wake", x.wake), v("t", x.t);
    v("opacity", x.opacity), v("fade", x.fade), v("parts_off", x.partsOff), v("parts_closed", x.partsClosed), v("parts_second", x.partsSecond),v("prompt_show", x.promptShow), v("acted", x.acted), v("group_cue", x.groupCue), v("over", x.over);
    v("energy_band", x.energyBand), v("comm_hologram", x.commHologram), v("glow", x.glow), v("dark", x.dark), v("flow", x.flow);
    v("target_rings", x.targetRings);
}
template <class V> void Fields(V& v, Model& x)
{
    v("given", x.given), v("own", x.own), v("target", x.target), v("contacts", x.contacts), v("allies", x.allies), v("awake", x.awake), v("hostiles", x.hostiles), v("filter", x.filter), v("weapons", x.weapons),
        v("supplies", x.supplies), v("input", x.input), v("situation", x.situation), v("comm", x.comm), v("aim", x.aim), v("travel", x.travel),
        v("pad", x.pad), v("fin", x.fin), v("sense", x.sense), v("edges", x.edges), v("threats", x.threats), v("characters", x.characters),
        v("windows", x.windows), v("art", x.art), v("subs", x.subs);
}
template <class V> void Fields(V& v, SubLit& x) { v("from", x.from), v("to", x.to), v("k", x.k); }
template <class V> void Fields(V& v, SubRow& x) { v("text", x.text), v("name", x.name), v("y", x.y), v("lit", x.lit); }
template <class V> void Fields(V& v, SubLine& x)
{
    v("rgb", x.rgb), v("text", x.text), v("hostile", x.hostile), v("x", x.x), v("top", x.top), v("bottom", x.bottom), v("px", x.px), v("age", x.age), v("gone", x.gone), v("rows", x.rows);
}
template <class V> void Fields(V& v, Subs& x) { v("box", x.box), v("size", x.size), v("lines", x.lines); }
template <class V> void Fields(V& v, Sense& x)
{
    v("id", x.id), v("kind", x.kind), v("cls", x.cls), v("attitude", x.attitude), v("name", x.name), v("count", x.count), v("more", x.more),
        v("range", x.range), v("x", x.x), v("y", x.y), v("ang", x.ang), v("yaw", x.yaw), v("pitch", x.pitch), v("age", x.age), v("left", x.left),
        v("gx0", x.gx0), v("gy0", x.gy0), v("gx1", x.gx1), v("gy1", x.gy1);
}
template <class V> void Fields(V& v, Character& x) { v("name", x.name), v("rgb", x.rgb); }
template <class V> void Fields(V& v, ArtFile& x) { v("id", x.id), v("file", x.file); }
template <class V> void Fields(V& v, LbEntry& x) { v("act", x.act), v("button", x.button), v("ready", x.ready), v("word", x.word), v("icon", x.icon); }
template <class V> void Fields(V& v, PickRow& x)
{
    v("id", x.id), v("name", x.name), v("verb", x.verb), v("range", x.range), v("attitude", x.attitude), v("waypoint", x.waypoint),
        v("attacker", x.attacker);
}
template <class V> void Fields(V& v, Picker& x)
{
    v("open", x.open), v("cat", x.cat), v("cats", x.cats), v("focus", x.focus), v("first", x.first), v("total", x.total), v("rows", x.rows);
}
template <class V> void Fields(V& v, PickCat& x) { v("rows", x.rows); }
template <class V> void Fields(V& v, GoalRow& x) { v("word", x.word), v("line", x.line), v("ready", x.ready); }
template <class V> void Fields(V& v, Goals& x) { v("open", x.open), v("tab", x.tab), v("focus", x.focus), v("first", x.first), v("title", x.title), v("rows", x.rows); }
template <class V> void Fields(V& v, GroupGun& x) { v("name", x.name), v("on", x.on), v("can", x.can); }
template <class V> void Fields(V& v, GroupEdit& x) { v("open", x.open), v("group", x.group), v("with", x.with), v("focus", x.focus), v("accept", x.accept), v("back", x.back), v("guns", x.guns); }
template <class V> void Fields(V& v, Pad& x)
{
    v("on", x.on), v("held", x.held), v("shown", x.shown), v("set", x.set), v("entries", x.entries), v("last_act", x.lastAct),
        v("last_done", x.lastDone), v("picker", x.picker), v("goals", x.goals), v("nearest", x.nearest), v("nearest_word", x.nearestWord),
        v("filter", x.filter), v("torpedo_chord", x.torpedoChord), v("modifier", x.modifier), v("partner", x.partner),
        v("group_edit", x.groupEdit);
}

// The pins: a member added or removed without its list fails here (count as the compiler reads it; each Fact counts one).
static_assert(fields::MemberCount<Own>() == 22, "h2::Own changed: update its Fields list and this pin");
static_assert(fields::MemberCount<Target>() == 32, "h2::Target changed: update its Fields list and this pin");
static_assert(fields::MemberCount<TargetCargo>() == 3, "h2::TargetCargo changed: update its Fields list and this pin");
static_assert(fields::MemberCount<TargetMount>() == 4, "h2::TargetMount changed: update its Fields list and this pin");
static_assert(fields::MemberCount<TargetPart>() == 2, "h2::TargetPart changed: update its Fields list and this pin");
static_assert(fields::MemberCount<Contact>() == 19, "h2::Contact changed: update its Fields list and this pin");
static_assert(fields::MemberCount<ListAwake>() == 2, "h2::ListAwake changed: update its Fields list and this pin");
static_assert(fields::MemberCount<Gun>() == 14, "h2::Gun changed");
static_assert(fields::MemberCount<LostWeapon>() == 8, "h2::LostWeapon changed");
static_assert(fields::MemberCount<Lead>() == 5, "h2::Lead changed");
static_assert(fields::MemberCount<Aim>() == 15, "h2::Aim changed");
static_assert(fields::MemberCount<Way>() == 11, "h2::Way changed");
static_assert(fields::MemberCount<NavPoint>() == 7, "h2::NavPoint changed");
static_assert(fields::MemberCount<NavHide>() == 2, "h2::NavHide changed");
static_assert(fields::MemberCount<NavLine>() == 5, "h2::NavLine changed");
static_assert(fields::MemberCount<NavView>() == 6, "h2::NavView changed");
static_assert(fields::MemberCount<GameColours>() == 6, "h2::GameColours changed");
static_assert(fields::MemberCount<SeenMark>() == 12, "h2::SeenMark changed");
static_assert(fields::MemberCount<Travel>() == 6, "h2::Travel changed");
static_assert(fields::MemberCount<Launcher>() == 12, "h2::Launcher changed");
static_assert(fields::MemberCount<Weapons>() == 5, "h2::Weapons changed");
static_assert(fields::MemberCount<Supplies>() == 4, "h2::Supplies changed");
static_assert(fields::MemberCount<Binding>() == 4, "h2::Binding changed");
static_assert(fields::MemberCount<PadSlot>() == 2, "h2::PadSlot changed");
static_assert(fields::MemberCount<Input>() == 18,"h2::Input changed (slots and dpad count 4 each)");
static_assert(fields::MemberCount<Hit>() == 5, "h2::Hit changed");
static_assert(fields::MemberCount<Situation>() == 14, "h2::Situation changed (hits count 2)");
static_assert(fields::MemberCount<OverWindow>() == 6, "h2::OverWindow changed");
static_assert(fields::MemberCount<Given>() == 30, "h2::Given changed");
static_assert(fields::MemberCount<Model>() == 24, "h2::Model changed");
static_assert(fields::MemberCount<SubLit>() == 3, "h2::SubLit changed");
static_assert(fields::MemberCount<SubRow>() == 4, "h2::SubRow changed");
static_assert(fields::MemberCount<SubLine>() == 10, "h2::SubLine changed");
static_assert(fields::MemberCount<Subs>() == 3, "h2::Subs changed");
static_assert(fields::MemberCount<ThreatBody>() == 18, "h2::ThreatBody changed");
static_assert(fields::MemberCount<ThreatShot>() == 20, "h2::ThreatShot changed");
static_assert(fields::MemberCount<Threats>() == 3, "h2::Threats changed");
static_assert(fields::MemberCount<ArtFile>() == 2, "h2::ArtFile changed");
static_assert(fields::MemberCount<Sense>() == 19, "h2::Sense changed");
static_assert(fields::MemberCount<Character>() == 2, "h2::Character changed");
static_assert(fields::MemberCount<LbEntry>() == 5, "h2::LbEntry changed");
static_assert(fields::MemberCount<PickRow>() == 7, "h2::PickRow changed");
static_assert(fields::MemberCount<Picker>() == 11, "h2::Picker changed (cats count 5)");
static_assert(fields::MemberCount<PickCat>() == 1, "h2::PickCat changed");
static_assert(fields::MemberCount<GoalRow>() == 3, "h2::GoalRow changed");
static_assert(fields::MemberCount<Goals>() == 6, "h2::Goals changed");
static_assert(fields::MemberCount<GroupGun>() == 3, "h2::GroupGun changed");
static_assert(fields::MemberCount<GroupEdit>() == 7, "h2::GroupEdit changed");
static_assert(fields::MemberCount<Pad>() == 16, "h2::Pad changed");
static_assert(fields::MemberCount<Gear>() == 7, "h2::Gear changed");
static_assert(fields::MemberCount<Fin>() == 9, "h2::Fin changed");
static_assert(fields::MemberCount<Comm>() == 4, "h2::Comm changed");
} // namespace h2
