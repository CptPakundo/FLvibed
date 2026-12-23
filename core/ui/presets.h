// The pad's flight bindings as data (docs\data\UI_SPEC.json `bindings`: the presets FREELANCER / ACE and the
// shared `flight_ap` situation), in the spec's own action vocabulary, and the dispatcher that turns button states into
// tap / hold / double-tap actions (docs\design\controller.md 6.4; the UI build record's HUD track, private). The tables are read from the spec's
// generated core\ui_meta.h (since 29 Oct 2026; tests\unit\presets_test.cpp). What each action does in the game is controller.cpp's
// (RunPreset): this file knows buttons, timing and the action names only.
#pragma once
#include "common.h"
#include "ui/glyphs.h"

#include <string>
#include <vector>

namespace presets
{
enum class Action : u16 // (past COUNT: the install's own key commands, as many as it has: bindings.h KeyCommand)
{
    None,
    Fire,
    Missile,
    Torpedo,
    Cruise,
    Afterburner,
    Reverse,
    Steer,    // an axis: the stick that steers
    Throttle, // an axis: the throttle lever (a stick's vertical axis, or the triggers in ACE)
    StrafeUd, // an axis: strafe up / down (and left / right) on a stick
    Aim,      // an axis: the reticle without steering (no layout binds it; recorded frames hold the numbers)
    Context,  // dock / lane / jump / fly to the target, loot in reach: whatever applies
    FreeFlight,
    Tractor,
    Turret,
    Formation,
    Goto,
    EngineKill,
    TargetPicker, // phase D modal
    ActionWheel,  // phase D modal
    TargetSmart,  // the object under the reticle, else the nearest enemy; again = next; (dbl clear, hold rear)
    TargetNearest,
    NextEnemy,
    ClearTarget,
    Rear,
    Autopilot,
    Hub,
    Pause,
    Nanobot,
    Battery,
    Cm,
    Mine,
    WeaponGroup,
    Handback,
    GoalPanel, // phase D modal
    Accept,
    CruiseDisruptor,
    Scan,
    FireGroup1, // weapon_groups 2: the triggers fire one group each
    FireGroup2,
    Hail, // these five: the LB layer's, with no button of their own in a preset (Layer)
    ContactFilter,
    HudMode,
    EditGroups,
    Order, // the autopilot's order on the target
    Cockpit, // the game's cockpit / chase view toggle (USER_COCKPIT_CAMERA_MODE): one tap, the game keeps the state (OW 2561-2562, 2564)
    RollLeft,  // held: the ship rolls, through the host's SetRoll as the gyro does: on every install, no key of the game's (OW 2585: no default button)
    RollRight,
    NextPart, // the target's parts, stepped by the installed game's own keys (core\game\subtarget.h; the maintainer, 23 Dec 2026: LB + A)
    PrevPart,
    WholeShip, // ... and none of them: the target chosen again as the game's list does it (space::SetTarget)
    COUNT
};
const char* ActionName(Action a); // the spec's string ("target_smart")
Action ActionFromName(const char* name);
// The game's key command that does what an action does (keymap.ini's nickname), ONE table both ways: the keyboard's prompt of an action
// (`dock`, `loot`: which of the context's three it is; null: none), and the pad's actions that do a command, the closest first (`i` from 0; None: no more)
const char* CommandOf(Action a, bool dock = false, bool loot = false);
Action ActionOf(const char* command, int i);
// Held-kind actions: active while the button is down (a tap slot) or from the hold threshold to the release (a hold
// slot); the others are one-shot taps.
bool IsHeldKind(Action a);

enum Preset : int
{
    FREELANCER = 0,
    ACE = 1,
    CUSTOM = 3, // the player's first slot, 4 and 5 the others (bindings.h SlotOf); FREELANCER's while its file is none. 2 is none: a layout until 0.4.9 (0.5.0's settings reset leaves no such file; one put back by hand flies as FREELANCER: bindings.cpp Flown, controller.cpp PadOptions)
};
const char* PresetName(int preset);

struct Binding
{
    Action tap = Action::None, hold = Action::None, dbl = Action::None;
};
struct Table
{
    Binding b[glyphs::kAllCount];
    u16 first[glyphs::kAllCount] = {}; // per button a bit per slot: the place of its action the prompts show (a player's layout: bindings.h). None: Find's order
};
// The spec's tables as written.
const Table& Flight(int preset);
const Table& FlightAp(); // common.flight_ap: while the autopilot flies (every preset)
// common.layer: while the layer's button is down (every preset). The maintainer's map (9 Dec): X scan, Y hail, the D-pad toward
// each home, View the HUD's mode, the LS click engine kill; the cruise disruptor and the torpedoes are the shoulders' own
// (modules\controller\src\impl\lbpad.h). The RS click, the targeting stick's press, orders the autopilot onto the target (17 Dec).
const Table& Layer();
// The flight table with the layout option applied: `weaponGroups` (0 simple: Y is cruise on the tap, nothing held; 2 two groups:
// RT / LT fire group 1 / 2, afterburner moves to the LS click and engine kill is unbound). The autopilot is View held in
// every preset (the alternatives - a stick-click chord, hold Menu - removed 28 Oct 2026: never the maintainer's choice).
// `swapY` (y_swap): with weapon_groups 1, FREELANCER's Y back to the old order: tap cruise, hold next group.
Table Effective(int preset, int weaponGroups, bool swapY = false);
Table EffectiveAp(int preset, int weaponGroups); // flight_ap with the group buttons as in free flight
// The button an action sits on in a table (slot 0 tap, 1 hold, 2 dbl), the one every prompt shows: the place the player put first
// (Table::first), else the first match in the buttons' order; false when unbound.
bool Find(const Table& t, Action a, glyphs::Id& btn, int& slot);
// How a prompt says the slot Find gave beside the button: a tap says nothing
inline const wchar_t* PressMark(int slot) { return slot == 1 ? L"HOLD" : slot == 2 ? L"DOUBLE TAP" : L""; }

// The layout card's words (docs\UI_OPTIONS.md 4), read from a table: an action in a player's words, and one line per button, the stick clicks with their stick and the D-pad as
// one line. A button with nothing on it has no line.
const char* ActionWord(Action a);
// What the press of a targeting action does now, as every prompt that names one says it (HUD 2's line and its enemies cue,
// the pad's rows): TargetSmart takes the object under the crosshair first, then an enemy while one is near, the next one
// when there is a target (controller_flight.cpp SmartTarget). Any other action: "".
const wchar_t* TargetPressWord(Action a, bool target, bool enemies);
struct LayoutLine
{
    glyphs::Id btn;
    std::string words;
};
std::vector<LayoutLine> LayoutLines(const Table& t);

// Timing (controller.md 6.4): a hold fires at kHoldSec (a layout may say another: Feel); a second press within kDblSec of a tap's
// release is a double tap; a tap on a button that has a double-tap action is delivered when the window closes (or dropped for
// the double). A button whose tap is held (fire), or that has none, counts a press shorter than the hold as the first of the
// double too; a held action in the double's slot runs while the second press is down.
// A held-kind tap on a button that also has a hold action (FREELANCER's RB: missile / hold torpedo) waits for the
// threshold: released before it = the tap, held for kTapPulseSec (the game reads held commands per frame); reaching it =
// the hold alone. Until 29 Oct 2026 the tap started on the press, so every torpedo also launched a missile (seen in
// game: SaveC706, RB held 0.8 s - torpedo 20 -> 19 and missile 17 -> 16).
constexpr float kHoldSec = 0.4f;
constexpr float kDblSec = 0.3f;
constexpr float kTapPulseSec = 0.1f;

// How a layout's presses are read (bindings.h Layout is one): the actions that are toggles, and its two times
struct Feel
{
    bool toggle[static_cast<int>(Action::COUNT)] = {}; // press once to start, again to stop (CanToggle)
    float holdTime = kHoldSec, doubleTime = kDblSec;
};
// The actions that may be toggles, the one list (fire and the groups: OW 2110). Not Turret: each hold toggles the view itself
inline bool CanToggle(Action a)
{
    return a == Action::Afterburner || a == Action::Reverse || a == Action::Rear || a == Action::Fire || a == Action::FireGroup1 || a == Action::FireGroup2;
}
// holds_as_toggles, the one setting for a preset: the three that were toggles before a layout had a switch for each; never fire
inline Feel FeelOf(bool holdsAsToggles)
{
    Feel f;
    for (const Action a : {Action::Afterburner, Action::Reverse, Action::Rear})
        f.toggle[static_cast<int>(a)] = holdsAsToggles;
    return f;
}
inline bool IsAxis(Action a) { return a == Action::Steer || a == Action::Throttle || a == Action::StrafeUd || a == Action::Aim; }
// The two triggers as one throttle lever: RT has the throttle. Their other binds run at full pull (Input::lever)
inline bool Lever(const Table& live) { return live.b[glyphs::RT].tap == Action::Throttle; }
inline bool Bound(const Binding& b) { return b.tap != Action::None || b.hold != Action::None || b.dbl != Action::None; }

enum class Phase
{
    Tap,
    Dbl,
    HoldStart, // a hold slot reached the hold time (one-shot actions act now; held-kind ones start, on whatever slot)
    HoldEnd,   // a held-kind action ends (the button released; nothing for a toggle)
};
struct Event
{
    glyphs::Id btn;
    Action action;
    Phase phase;
    bool layer = false; // a press in the layer's table
};

// What the dispatcher reads in a frame. `layer`: a second table, given only while the layer's button `modifier` is down. A
// button with a bind there is the layer's for as long: pressed, it runs that bind to its release, whichever of the two comes
// up first, and the modifier's own press is spent; already down, its press of the live table ends and it is nobody's until
// it comes up. A button with none in the layer stays the live table's.
struct Input
{
    const Table& live;
    const bool* down; // glyphs::Id's order
    const Feel& feel;
    const Table* layer = nullptr;
    glyphs::Id modifier = glyphs::COUNT;
    bool (*can)(Action) = nullptr; // could this action do anything now? A press whose hold could not is not kept waiting for it (null: every one could)
    bool lever = false; // the live table's triggers are the lever, `down` their full pull: all they have runs while there, no toggle
};

// A latch follows what the game is doing (holds_as_toggles): the game ends a boost by itself, when the thrust energy runs out, and turret
// view ends the rear view, and neither comes back on a held key. A latch left on would make the next press only clear it, so the player
// presses twice. True: `on`, the game's own state, says the action ended, so drop the latch. It gets 0.5 s to start (a press the game
// refuses, a cruise or no energy, ends there too) and 0.1 s of a short break once it ran.
struct LatchWatch
{
    bool seen = false; // the game has run it since the latch went on
    float off = 0;
};

inline bool LatchEnded(LatchWatch& w, bool latched, bool on, float dt)
{
    if (!latched)
    {
        w = LatchWatch();
        return false;
    }
    if (on)
    {
        w.seen = true;
        w.off = 0;
        return false;
    }
    w.off += dt;
    if (w.off < (w.seen ? 0.1f : 0.5f))
        return false;
    w = LatchWatch();
    return true;
}

class Dispatcher
{
  public:
    // Once per frame. Events in delivery order. A press keeps the bind it began with, whatever the tables become under it.
    void Update(float dt, const Input& in, std::vector<Event>& out);
    void Update(float dt, const Table& t, const bool down[glyphs::kAllCount], std::vector<Event>& out, const Feel& feel = Feel()) { Update(dt, Input{t, down, feel}, out); }
    // A held-kind action active now (a button down in its slot, or latched); `except`: not counting that button.
    bool Held(Action a, glyphs::Id except = glyphs::COUNT) const;
    bool HeldBy(Action a, glyphs::Id btn) const;
    // Drops the pending tap / the hold of a button (a chord consumed it): its release then yields nothing.
    void Cancel(glyphs::Id btn);
    // Releases every hold and latch (a mode change, the device switching away).
    void Reset();
    bool Latched(Action a) const;
    void Unlatch(Action a); // the game ended it: the next press starts it again (LatchEnded)
    bool EndToggles();      // every latch off, what a hand holds stays; true: there was one
    float HeldFor(glyphs::Id btn) const; // seconds the button has been down (0 up)
    std::string Status() const;

  private:
    static constexpr int kTap = 0, kHold = 1, kDbl = 2, kSlots = 3;
    struct BtnState
    {
        Binding bind;         // what this press, or the last one, runs
        bool layer = false;   // ... from the layer's table
        bool spent = false;   // the layer took the button mid-press: up for everyone until the hand lets go
        bool down = false;
        float heldFor = 0;
        bool holdFired = false;
        bool noHold = false;  // this press began while its hold could do nothing (Input::can): it is the tap's alone
        bool consumed = false; // this press was a double tap's second press (or cancelled): no tap on release
        bool tapPending = false;
        float sinceRelease = 1e9f;
        bool lastWasTap = false;
        Action held[kSlots] = {}; // held-kind actions active from this button, by its slot
        float pulse = 0; // a deferred held-kind tap still held after its release (kTapPulseSec)
    } s_[glyphs::kAllCount];
    bool latch_[static_cast<int>(Action::COUNT)] = {};
    void Start(Action a, glyphs::Id btn, int slot, Phase phase, const Feel& feel, std::vector<Event>& out);
    void End(int slot, glyphs::Id btn, std::vector<Event>& out);
};
} // namespace presets
