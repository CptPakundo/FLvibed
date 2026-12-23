// FLvibed - the LB modifier (plan_050 unit 11; the maintainer, OW 1232 23a, 4 Dec: "LB is the targets/contacts list button as before,
// holding LB becomes the new modifier button which, when held, allows the player to do actions that previously required the
// action wheel (now it'll be LB + a button on the controller)"). Pure and game-free: the actions as rows, where each one's
// hint stands (his answers per action, OW 1288-1289), what each needs to be offered and to be ready (the game's rules the
// wheel already keeps, modules\controller\src\impl\wheel.cpp Build), and the views the pad publishes for HUD 2: the
// modifier's offer, the target picker's rows, the autopilot goal panel's rows. The Controller module fills them (lbpad.cpp,
// picker.cpp, the Autopilot module's goals.cpp); HUD 2 reads them into its model (modules\hud\src\h2_lbfill.h) and draws
// them as its own elements (h2\h2_lb.h). Which button does what under LB is a table (presets.h Layer, or the player's
// layout, bindings.h), and LB itself is whatever button the flight table gives the action wheel.
// Part of HUD 2's flight HUD: that button held is the modifier while that HUD carries its hints
// (ChordSetNow below), else the action wheel, as before.
// No header that reaches the game (apmode.h is names alone): the bench and the unit tests read the same rows.
#pragma once
#include "game/apmode.h"
#include "ui/presets.h"

#include <cstdint>
#include <string>
#include <vector>

namespace lbmod
{
// the actions, by the numbers HUD 2 and its recorded frames know them
enum class Act : int
{
    Scan = 0,
    WeaponGroup,
    EditGroups,
    CruiseDisruptor,
    Formation,
    Comms,
    Filter,
    Goals,
    HudMode,
    EngineKill,
    Order, // the autopilot's order on the target (LB only: the wheel's plates do not offer it)
    Cockpit, // the game's cockpit / chase view toggle (OW 2564: LB + B)
    NextPart, // the target's parts (LB + A, X held; A held none of them)
    PrevPart,
    WholeShip,
    Count
};
constexpr int kActs = static_cast<int>(Act::Count);
// (where an action's hint stands is HUD 2's: h2_lb.cpp PaintLayer)
// what an action needs. SHOWN needs (the wheel's own: without them the action is not offered at all): the Autopilot
// module, HUD 2 up. READY needs (offered, greyed until met): a target, a ship targeted, a
// weapon group with guns besides the active one, a cruise disruptor mounted
enum Need : uint32_t
{
    kNeedTarget = 1u << 0,
    kNeedShipTarget = 1u << 1, // (formation: "the formation join button only EVER works when you target a ship", OW 1288)
    kNeedOtherGroup = 1u << 2, // (wheel's WeaponGroup: wgroups::NextGroup over the groups with guns; "no other group has guns")
    kNeedDisruptor = 1u << 3,
    kNeedParts = 1u << 5, // (the target has parts the game's keys step through: space::SubtargetParts)
    kNeedOrder = 1u << 4, // (something fits the target, or a standing order can be taken back: Facts::order)
    kShownMask = 0xFFFFu,      // (above: the shown needs)
    kNeedAutopilot = 1u << 16, // (wheel.cpp: views::ApPresent)
    kNeedHud2 = 1u << 17,      // (wheel.cpp: views::HudActive)
};
using presets::Action;
struct ActRow
{
    Act act;
    Action action;       // the same thing in a table (controller_flight.cpp Apply does it)
    const char* name;    // its name (the report, the debug verb)
    const wchar_t* word; // what the hint says (the wheel's plate words)
    uint32_t needs;
};
inline const ActRow* Rows(int& n)
{
    static constexpr ActRow k[] = {
        {Act::Scan, Action::Scan, "scan", L"SCAN CARGO", kNeedTarget},
        {Act::WeaponGroup, Action::WeaponGroup, "weapon_group", L"NEXT GROUP", kNeedOtherGroup},
        {Act::EditGroups, Action::EditGroups, "edit_groups", L"EDIT GROUPS", 0},
        {Act::CruiseDisruptor, Action::CruiseDisruptor, "cruise_disruptor", L"CRUISE DISRUPTOR", kNeedDisruptor},
        {Act::Formation, Action::Formation, "formation", L"FORMATION", kNeedShipTarget},
        {Act::Comms, Action::Hail, "comms", L"HAIL", kNeedTarget}, // (USER_RADIO "Hails the targeted ship": wheel.cpp Build)
        {Act::Filter, Action::ContactFilter, "filter", L"CONTACT FILTER", 0},
        {Act::Goals, Action::GoalPanel, "goals", L"AUTOPILOT GOALS", kNeedAutopilot},
        {Act::HudMode, Action::HudMode, "hud_mode", L"HUD FADES", kNeedHud2}, // (the word follows hud_fade: Facts::hudFades)
        {Act::EngineKill, Action::EngineKill, "engine_kill", L"ENGINE KILL", 0},
        {Act::Order, Action::Order, "order", L"ORDER", kNeedOrder | kNeedAutopilot}, // (the word: what it will do, Facts::order)
        {Act::Cockpit, Action::Cockpit, "cockpit", L"COCKPIT VIEW", 0},
        {Act::NextPart, Action::NextPart, "next_part", L"NEXT PART", kNeedParts},
        {Act::PrevPart, Action::PrevPart, "prev_part", L"PREVIOUS PART", kNeedParts},
        {Act::WholeShip, Action::WholeShip, "whole_ship", L"WHOLE SHIP", kNeedParts},
    };
    static_assert(sizeof k / sizeof k[0] == kActs, "one row per action, in Act's order");
    n = kActs;
    return k;
}
// The row of a table's action; null: the layer's hints know none of it (it runs there like any bind)
inline const ActRow* RowOf(Action a)
{
    int n;
    const ActRow* r = Rows(n);
    for (int i = 0; i < n; ++i)
        if (r[i].action == a)
            return &r[i];
    return nullptr;
}

// What the game says this frame (the pad fills it: lbpad.cpp)
struct Facts
{
    bool target = false, shipTarget = false, otherGroup = false, disruptor = false, parts = false;
    bool autopilot = false, hud2 = false;
    bool hudFades = true; // hud_fade's value (the HUD mode's word: the setting as the options page says it)
    apmode::OrderHint order; // what the autopilot's ORDER verb would do now (views::ApOrderHint)
};
// hud_fade's row says what a press makes it, by the options page's words (the maintainer, 6 Nov 2026)
inline const wchar_t* HudModeWord(const Facts& f) { return f.hudFades ? L"HUD ALWAYS" : L"HUD FADES"; }
inline bool Offered(const ActRow& r, const Facts& f) { return !((r.needs & kNeedAutopilot) && !f.autopilot) && !((r.needs & kNeedHud2) && !f.hud2); }
inline bool Ready(const ActRow& r, const Facts& f)
{
    return !((r.needs & kNeedTarget) && !f.target) && !((r.needs & kNeedShipTarget) && !f.shipTarget) && !((r.needs & kNeedOtherGroup) && !f.otherGroup) &&
           !((r.needs & kNeedDisruptor) && !f.disruptor) && !((r.needs & kNeedParts) && !f.parts) && !((r.needs & kNeedOrder) && !f.order.word);
}
constexpr Action presets::Binding::*kSlots[] = {&presets::Binding::tap, &presets::Binding::hold, &presets::Binding::dbl}; // (bindings.h Press's order)
// The layer's table as it runs now: without the modifier's own button, and of its hints' actions without those not offered
// and those the flight table has on the same press (engine kill on the LS click: the layer's only where the afterburner
// took that). Those presses stay the flight's.
inline presets::Table LayerNow(const Facts& f, const presets::Table& layer, const presets::Table& flight, glyphs::Id modifier)
{
    presets::Table t = layer;
    if (modifier != glyphs::COUNT)
        t.b[modifier] = {};
    for (int b = 0; b < glyphs::kAllCount; ++b)
        for (const auto slot : kSlots)
            if (const ActRow* r = RowOf(t.b[b].*slot); r && (!Offered(*r, f) || r->action == flight.b[b].*slot))
                t.b[b].*slot = Action::None;
    return t;
}
// One action as the modifier offers it
struct Entry
{
    Act act = Act::Scan;
    int button = -1;    // glyphs::Id
    int press = 0;      // 0 a tap, 1 held, 2 a double tap (bindings.h Press)
    bool ready = false; // its ready needs met: the chord does it (else refused, said)
    std::wstring word;
    apmode::Mode does = apmode::Mode::Off; // the order's: the mode it would be (its picture)
};
// The modifier's state this frame
struct Offer
{
    bool on = false;      // the flight HUD carries the hints (ChordSetNow) and the pad is the device in flight
    int modifier = glyphs::LB, partner = glyphs::RB; // the layer's button, and the one that makes the torpedoes with it (torpedoChord)
    bool held = false;    // the modifier is down
    bool shown = false;   // held past the hint's delay (a tap never flashes the hints)
    float heldFor = 0;    // seconds it has been down
    int set = 0;          // ChordSetNow's value
    std::vector<Entry> entries; // the actions offered (shown needs met, a button in the layer), in Act's order
    int lastAct = -1;     // the last chord's action (-1 none) and whether it was done
    bool lastDone = false;
    uint32_t seq = 0;     // moves on with each chord
    // the shoulders (his design, 9 Dec 04:21; LB the modifier, RB the partner): LB + RB together (either order within
    // kShoulderSec) = the torpedoes; RB tap = the missiles; RB held = the cruise disruptor, the torpedoes when no disruptor
    // is mounted. `torpedoChord`: the torpedoes are on LB + RB now (the modifier on); `disruptor`: one mounted (RB held is its)
    bool torpedoChord = false;
    bool disruptor = false;
};
// the both-shoulders window (his "about 0.06 s"; every missile tap waits it while the modifier is on)
constexpr float kShoulderSec = 0.06f;
// The offer for these facts: every action the running layer (LayerNow) has a button for, ready when its ready needs are met.
inline void Build(const Facts& f, const presets::Table& layer, Offer& out)
{
    out.entries.clear();
    int n;
    const ActRow* rows = Rows(n);
    for (int i = 0; i < n; ++i)
    {
        const ActRow& r = rows[i];
        Entry e;
        glyphs::Id b;
        if (!presets::Find(layer, r.action, b, e.press))
            continue;
        e.act = r.act, e.button = b;
        e.ready = Ready(r, f);
        // (the word = what the chord makes it)
        e.word = r.act == Act::HudMode ? HudModeWord(f) : r.act == Act::Order && f.order.word ? f.order.word : r.word;
        if (r.act == Act::Order)
            e.does = f.order.does;
        out.entries.push_back(e);
    }
}
// The action a button does in this offer; false: none (the button stays the flight's)
inline bool ActOf(const Offer& o, int button, Entry& out)
{
    for (const Entry& e : o.entries)
        if (e.button == button)
            return out = e, true;
    return false;
}

// ---- the target picker as HUD 2 draws it (picker.cpp Snapshot): LB tap, "the targets/contacts list button as before"
constexpr int kPickerCats = 5; // THREATS, MISSION, NAVIGATION, SHIPS, LOOT (picker.cpp Cat)
struct PickRow
{
    uint32_t id = 0;       // the object (0: the mission waypoint)
    bool waypoint = false;
    std::wstring name, verb; // its name; what A would start on it (ATTACK / DOCK / FLY TO / TRACTOR)
    float range = -1;      // m; < 0 unread
    int attitude = 0;      // 0 neutral, 1 hostile, 2 friendly (h2::Attitude's numbers); -1 unread
    bool attacker = false; // it has the player targeted
};
struct PickerView
{
    bool open = false;
    int cat = 0;
    int counts[kPickerCats] = {};
    int focus = 0, first = 0; // the focused row and the first row shown (of the category's)
    int total = 0;            // the category's rows
    std::vector<PickRow> rows; // the rows shown (from `first`, at most the picker's visible count)
};

// ---- the autopilot goal panel as HUD 2 draws it (goals.cpp Snapshot; "Wait, what autopilot panel? Explain that one",
// OW 1286; its place: "We can try top center... And the prompt's rim itself can even cycle RGB", OW 1289)
struct GoalRow
{
    std::wstring word, line; // the action and its one line of what it will do (a setting: its name and value)
    bool ready = true;       // greyed when false
};
struct GoalView
{
    bool open = false;
    int tab = 0; // 0 ACTIONS, 1 QUEUE, 2 SETTINGS (goals.cpp)
    int focus = 0, first = 0; // the focused row, the first shown
    std::wstring title; // the objective line or the mode, as the panel heads it; under SETTINGS the focused one's help
    std::vector<GoalRow> rows;
};
// a piece of the drawn panel the mouse can press, px: 0..2 the tabs, 3 CLOSE, 4 / 5 a row up / down, 6.. the rows by their number in
// GoalView::rows (h2\h2_lb.h GoalPiece's; goals.cpp HotSlot's)
struct GoalBox
{
    float x0, y0, x1, y1;
    int piece;
};

// ---- the views the modules publish (null: no publisher - the module off, the pad not the device: nothing shown)
struct Publish
{
    bool (*offer)(lbmod::Offer& out) = nullptr;       // the Controller module (lbpad.cpp)
    bool (*picker)(lbmod::PickerView& out) = nullptr; // the Controller module (picker.cpp)
    bool (*goals)(lbmod::GoalView& out) = nullptr;    // the Autopilot module (goals.cpp)
};
inline Publish view = {};
// ---- what HUD 2 drew last frame (the HUD module publishes; null: it draws none): the old picker and goal panel stand
// down while HUD 2 draws theirs (picker.cpp / goals.cpp Render), so a panel is never drawn twice
struct Drawn
{
    bool (*picker)() = nullptr;
    bool (*goals)() = nullptr;
    // 1 while the flight HUD carries the layer's hints (its LB look read and standing), 0 not:
    // the modifier is that HUD's, so its button held is the action wheel wherever nothing would draw the layer
    int (*chordSet)() = nullptr;
    int (*goalBoxes)(GoalBox* out, int max) = nullptr; // where the mouse can press the goal panel of the last frame drawn
};
inline Drawn drawn = {};
inline int ChordSetNow() { return drawn.chordSet ? drawn.chordSet() : 0; }
inline bool HudDrewPicker() { return drawn.picker && drawn.picker(); }
inline bool HudDrewGoals() { return drawn.goals && drawn.goals(); }
inline int HudGoalBoxes(GoalBox* out, int max) { return drawn.goalBoxes ? drawn.goalBoxes(out, max) : 0; }
} // namespace lbmod
