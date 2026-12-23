// The pad's flight bindings as data from the spec, and the dispatcher turning button states into tap and hold actions.
#include "ui/presets.h"

#include "log.h"
#include "ui_meta.h" // the spec's binding tables

#include <algorithm>
#include <iterator>
#include <sstream>

namespace presets
{
static const char* kActionNames[static_cast<int>(Action::COUNT)] = {
    "none",         "fire",        "missile",     "torpedo",        "cruise",         "afterburner", "reverse",
    "steer",        "throttle",    "strafe_ud",   "aim",            "context",        "free_flight", "tractor",
    "turret",       "formation",   "goto",        "engine_kill",    "target_picker",  "action_wheel",
    "target_smart", "target_nearest", "next_enemy", "clear_target", "rear",           "autopilot",   "hub",
    "pause",        "nanobot",     "battery",     "cm",             "mine",           "weapon_group", "handback",
    "goal_panel",   "accept",      "cruise_disruptor", "scan",      "fire_group1",    "fire_group2",
    "hail",         "contact_filter", "hud_mode", "edit_groups",    "order",          "cockpit",
    "roll_left",    "roll_right",     "next_part", "prev_part",      "whole_ship"};

const char* ActionName(Action a)
{
    const int i = static_cast<int>(a);
    return i >= 0 && i < static_cast<int>(Action::COUNT) ? kActionNames[i] : "?";
}

Action ActionFromName(const char* name)
{
    for (int i = 0; name && i < static_cast<int>(Action::COUNT); ++i)
        if (_stricmp(kActionNames[i], name) == 0)
            return static_cast<Action>(i);
    return Action::None;
}

// (the context's three rows in this order: CommandOf; a command two actions do: the closer one first)
static constexpr struct
{
    Action action;
    const char* command;
} kCommands[] = {
    {Action::Goto, "USER_MANEUVER_GOTO"},
    {Action::Context, "USER_MANEUVER_GOTO"},
    {Action::Context, "USER_MANEUVER_DOCK"},
    {Action::Context, "USER_TRACTOR_BEAM"},
    {Action::FreeFlight, "USER_MANEUVER_FREE_FLIGHT"},
    {Action::Formation, "USER_MANEUVER_FORMATION"},
    {Action::Cruise, "USER_CRUISE"},
    {Action::EngineKill, "USER_MANEUVER_ENGINEKILL"},
    {Action::Reverse, "USER_MANEUVER_BRAKE_REVERSE"},
    {Action::Afterburner, "USER_AFTERBURN"},
    {Action::Hub, "USER_NAV_MAP"},
    {Action::Pause, "USER_PAUSE"},
    {Action::Nanobot, "USER_REPAIR_HEALTH"},
    {Action::Battery, "USER_REPAIR_SHIELD"},
    {Action::Cm, "USER_LAUNCH_COUNTERMEASURES"},
    {Action::Mine, "USER_LAUNCH_MINES"},
    {Action::Missile, "USER_LAUNCH_MISSILES"},
    {Action::Torpedo, "USER_LAUNCH_TORPEDOS"},
    {Action::CruiseDisruptor, "USER_LAUNCH_CRUISE_DISRUPTORS"},
    {Action::Fire, "USER_FIRE_WEAPONS"},
    {Action::Turret, "USER_AUTO_TURRET"},
    {Action::Tractor, "USER_COLLECT_LOOT"}, // (everything in reach; the targeted item: the context's)
    {Action::NextEnemy, "USER_NEXT_ENEMY"},
    {Action::TargetSmart, "USER_NEXT_ENEMY"},
    {Action::TargetNearest, "USER_CLOSEST_ENEMY"},
    {Action::ClearTarget, "USER_CLEAR_TARGET"},
    {Action::TargetPicker, "USER_CONTACT_LIST"},
    {Action::Scan, "USER_SCAN_CARGO"},
    {Action::Hail, "USER_RADIO"},
    {Action::Cockpit, "USER_COCKPIT_CAMERA_MODE"},
    {Action::NextPart, "USER_NEXT_SUBTARGET"},
    {Action::PrevPart, "USER_PREV_SUBTARGET"},
};
const char* CommandOf(Action a, bool dock, bool loot)
{
    int skip = a != Action::Context ? 0 : loot ? 2 : dock ? 1 : 0;
    for (const auto& r : kCommands)
        if (r.action == a && skip-- == 0)
            return r.command;
    return nullptr;
}
Action ActionOf(const char* command, int i)
{
    for (const auto& r : kCommands)
        if (command && _stricmp(r.command, command) == 0 && i-- == 0)
            return r.action;
    return Action::None;
}

bool IsHeldKind(Action a)
{
    switch (a)
    {
    case Action::Fire:
    case Action::Missile:
    case Action::Torpedo:
    case Action::CruiseDisruptor:
    case Action::Afterburner:
    case Action::Reverse:
    case Action::Rear:
    case Action::Turret:
    case Action::ActionWheel:
    case Action::RollLeft:
    case Action::RollRight:
    case Action::FireGroup1:
    case Action::FireGroup2: return true;
    default: return false;
    }
}

const char* PresetName(int preset)
{
    switch (preset)
    {
    case FREELANCER: return "FREELANCER";
    case ACE: return "ACE";
    case CUSTOM: return "CUSTOM 1";
    case CUSTOM + 1: return "CUSTOM 2"; // (the slots: bindings.h SlotOf)
    case CUSTOM + 2: return "CUSTOM 3";
    }
    return "?";
}

// ---------------------------------------------------------------- the tables
// Straight from the spec (docs\data\UI_SPEC.json `bindings`, generated into core\ui_meta.h kBind_*): until 29 Oct 2026 this
// file carried a hand transcription of them (identical then). ACE's triggers act as levers: LT throttle down and reverse
// at full pull, RT throttle up and afterburner at full pull (controller.cpp RunPreset). A name the dispatcher does not
// know fails loudly: logged once, that slot stays unbound.
static Action SpecAction(const char* set, const char* button, const char* name)
{
    const Action a = ActionFromName(name);
    if (a == Action::None && name && _stricmp(name, "none") != 0)
        Log("presets: the spec's %s %s action '%s' is unknown to the dispatcher - unbound", set, button, name);
    return a;
}

static Table FromSpec(const char* set, const uimeta::Bind* binds, int count)
{
    Table t;
    if (!binds)
        Log("presets: the spec has no binding table %s - every button unbound", set);
    for (int i = 0; binds && i < count; ++i)
    {
        const glyphs::Id id = glyphs::FromName(binds[i].button);
        if (id == glyphs::COUNT)
        {
            Log("presets: the spec's %s button '%s' is unknown - skipped", set, binds[i].button);
            continue;
        }
        t.b[id] = {SpecAction(set, binds[i].button, binds[i].tap), SpecAction(set, binds[i].button, binds[i].hold),
                   SpecAction(set, binds[i].button, binds[i].dbl)};
    }
    return t;
}

static Table FromSpecPreset(const char* name)
{
    for (const uimeta::BindSet& s : uimeta::kBindingPresets)
        if (_stricmp(s.name, name) == 0)
            return FromSpec(name, s.binds, s.count);
    return FromSpec(name, nullptr, 0);
}

const Table& Flight(int preset)
{
    static const Table freelancer = FromSpecPreset("FREELANCER"), ace = FromSpecPreset("ACE");
    return preset == ACE ? ace : freelancer;
}

const Table& FlightAp()
{
    static const Table ap = FromSpec("common.flight_ap", uimeta::kBind_common_flight_ap,
                                     static_cast<int>(sizeof(uimeta::kBind_common_flight_ap) / sizeof(uimeta::Bind)));
    return ap;
}

const Table& Layer()
{
    static const Table layer = FromSpec("common.layer", uimeta::kBind_common_layer, static_cast<int>(sizeof(uimeta::kBind_common_layer) / sizeof(uimeta::Bind)));
    return layer;
}

// weapon_groups 2 on the triggers: RT group 1, LT group 2, the afterburner on L3; the same in free flight and under the autopilot (GitHub issue 31)
static void GroupsOnTriggers(Table& t)
{
    t.b[glyphs::RT].tap = Action::FireGroup1;
    t.b[glyphs::LT].tap = Action::FireGroup2;
    t.b[glyphs::L3].tap = Action::Afterburner;
}

Table Effective(int preset, int weaponGroups, bool swapY)
{
    Table t = Flight(preset);
    // FREELANCER's Y: tap next group, hold cruise (GitHub issue 15). y_swap gives the old order
    // back, and without group cycling cruise takes the tap (the hold's weapon_group then drops, below). Only where Y is
    // next group / cruise, so nothing moves in ACE.
    if ((swapY || weaponGroups != 1) && t.b[glyphs::Y].tap == Action::WeaponGroup && t.b[glyphs::Y].hold == Action::Cruise)
        std::swap(t.b[glyphs::Y].tap, t.b[glyphs::Y].hold);
    if (weaponGroups == 0)
    {
        if (t.b[glyphs::Y].hold == Action::WeaponGroup)
            t.b[glyphs::Y].hold = Action::None;
    }
    else if (weaponGroups == 2)
    {
        // the triggers fire one group each (the Armored Core / MechWarrior pattern); the afterburner moves to L3, engine
        // kill goes into the action wheel (phase D: unbound until then)
        for (int i = 0; i < glyphs::kAllCount; ++i)
        {
            if (t.b[i].tap == Action::Fire)
                t.b[i].tap = Action::FireGroup1;
            if (t.b[i].hold == Action::WeaponGroup)
                t.b[i].hold = Action::None;
        }
        if (preset == ACE) // A / B fire the groups (controller.md 6.4)
        {
            t.b[glyphs::A].tap = Action::FireGroup1;
            t.b[glyphs::B].tap = Action::FireGroup2;
        }
        else
            GroupsOnTriggers(t);
    }
    return t;
}

Table EffectiveAp(int preset, int weaponGroups)
{
    Table t = FlightAp();
    // (ACE's groups stay off: its A and B are the autopilot's accept and hand-back here, and the triggers are no group buttons in its free flight)
    if (weaponGroups == 2 && preset != ACE)
        GroupsOnTriggers(t);
    return t;
}

bool Find(const Table& t, Action a, glyphs::Id& btn, int& slot)
{
    bool found = false;
    for (int i = 0; i < glyphs::kAllCount * 3; ++i)
    {
        const Binding& b = t.b[i / 3];
        if ((i % 3 == 0 ? b.tap : i % 3 == 1 ? b.hold : b.dbl) != a)
            continue;
        const bool marked = (t.first[i / 3] >> (i % 3)) & 1;
        if (marked || !found)
            btn = static_cast<glyphs::Id>(i / 3), slot = i % 3, found = true;
        if (marked)
            break;
    }
    return found;
}

// ---------------------------------------------------------------- the actions' names
// The game's own where it has one (keymap.ini ids_name: FREE FLIGHT, NANOBOTS, SHIELD BATTERY, CLOSEST ENEMY, SCAN CARGO), else the short usual word (OW 2358)
const char* ActionWord(Action a)
{
    static const char* const kWords[static_cast<int>(Action::COUNT)] = {
        "",                "Fire",            "Missile",         "Torpedo",        "Cruise",          "Afterburner",     "Reverse",
        "Steer",           "Throttle",        "Strafe",          "Aim",            "Dock / Go to",    "Free flight",     "Tractor",
        "Turret view",     "Formation",       "Go to",           "Engine kill",    "Target list",     "Action wheel",
        "Target ahead",    "Closest enemy",   "Next enemy",      "Clear target",   "Rear view",       "Autopilot",       "Neural Net",
        "Pause",           "Nanobots",        "Shield battery",  "Countermeasure", "Mine",            "Next weapon group", "Take control",
        "Goal panel",      "Accept",          "Cruise disruptor", "Scan cargo",    "Fire group 1",    "Fire group 2",
        "Hail",            "Contact filter",  "HUD mode",        "Edit weapon groups", "Autopilot order", "Cockpit view",
        "Roll left",       "Roll right",      "Next part",       "Previous part",  "Whole ship"};
    const int i = static_cast<int>(a);
    return i >= 0 && i < static_cast<int>(Action::COUNT) ? kWords[i] : "";
}

const wchar_t* TargetPressWord(Action a, bool target, bool enemies)
{
    switch (a)
    {
    case Action::TargetSmart: return !enemies ? L"TARGET AHEAD" : target ? L"AHEAD / NEXT ENEMY" : L"TARGET AHEAD / ENEMY";
    case Action::TargetNearest: return L"CLOSEST ENEMY";
    case Action::NextEnemy: return L"NEXT ENEMY";
    default: return L"";
    }
}

// A button's slots in words: "Missile; hold: torpedo". The later slots start in lower case, inside the sentence.
static std::string BindingWords(const Binding& b)
{
    std::string s = ActionWord(b.tap);
    const auto add = [&s](const char* how, Action a)
    {
        std::string w = ActionWord(a);
        if (w.empty())
            return;
        w[0] = static_cast<char>(tolower(static_cast<unsigned char>(w[0])));
        s += (s.empty() ? "" : "; ") + std::string(how) + w;
    };
    add("hold: ", b.hold);
    add("double tap: ", b.dbl);
    return s;
}

std::vector<LayoutLine> LayoutLines(const Table& t)
{
    std::vector<LayoutLine> out;
    const auto line = [&out](glyphs::Id id, const std::string& words)
    {
        if (!words.empty())
            out.push_back({id, words});
    };
    const auto stick = [&t](glyphs::Id axis, glyphs::Id click)
    {
        std::string s = BindingWords(t.b[axis]), c = BindingWords(t.b[click]);
        if (c.empty())
            return s;
        c[0] = static_cast<char>(tolower(static_cast<unsigned char>(c[0])));
        return s.empty() ? "Click: " + c : s + "; click: " + c;
    };
    for (const glyphs::Id id : {glyphs::RT, glyphs::LT, glyphs::RB, glyphs::LB, glyphs::A, glyphs::B, glyphs::X, glyphs::Y})
        line(id, BindingWords(t.b[id]));
    line(glyphs::RS, stick(glyphs::RS, glyphs::R3));
    line(glyphs::LS, stick(glyphs::LS, glyphs::L3));
    std::string dpad;
    for (const glyphs::Id id : {glyphs::DU, glyphs::DD, glyphs::DL, glyphs::DR})
    {
        const std::string w = BindingWords(t.b[id]);
        if (!w.empty())
            dpad += (dpad.empty() ? "" : ", ") + w;
    }
    line(glyphs::DU, dpad);
    line(glyphs::VIEW, BindingWords(t.b[glyphs::VIEW]));
    line(glyphs::MENU, BindingWords(t.b[glyphs::MENU]));
    return out;
}

// ---------------------------------------------------------------- the dispatcher
void Dispatcher::Start(Action a, glyphs::Id btn, int slot, Phase phase, const Feel& feel, std::vector<Event>& out)
{
    if (a == Action::None)
        return;
    BtnState& s = s_[btn];
    if (IsHeldKind(a))
    {
        if (CanToggle(a) && feel.toggle[static_cast<int>(a)])
        {
            bool& l = latch_[static_cast<int>(a)];
            l = !l;
            out.push_back({btn, a, l ? Phase::HoldStart : Phase::HoldEnd, s.layer});
            return;
        }
        s.held[slot] = a;
        phase = Phase::HoldStart;
    }
    out.push_back({btn, a, phase, s.layer});
}

void Dispatcher::End(int slot, glyphs::Id btn, std::vector<Event>& out)
{
    Action& held = s_[btn].held[slot];
    if (held != Action::None)
        out.push_back({btn, held, Phase::HoldEnd, s_[btn].layer});
    held = Action::None;
}

void Dispatcher::Update(float dt, const Input& in, std::vector<Event>& out)
{
    const auto theLayers = [&in](int b) { return in.layer && b != in.modifier && Bound(in.layer->b[b]); };
    for (int i = 0; i < static_cast<int>(Action::COUNT); ++i) // (no toggle any more: nothing would end it)
        latch_[i] = latch_[i] && in.feel.toggle[i];
    bool taken = false; // a press in the layer begins: the modifier's own is spent
    for (int i = 0; i < glyphs::kAllCount; ++i)
        taken = taken || (theLayers(i) && in.down[i] && !s_[i].down && !s_[i].spent);
    if (taken)
        Cancel(in.modifier);
    for (int i = 0; i < glyphs::kAllCount; ++i)
    {
        BtnState& s = s_[i];
        const glyphs::Id id = static_cast<glyphs::Id>(i);
        const bool wasDown = s.down;
        s.spent = in.down[i] && (s.spent || (wasDown && !s.layer && theLayers(i)));
        s.down = in.down[i] && !s.spent;
        if (!wasDown)
            s.sinceRelease += dt;
        // a deferred held-kind tap's pulse ends (kTapPulseSec after its release)
        if (s.pulse > 0 && (s.pulse -= dt) <= 0)
            End(kTap, id, out);
        // a pending tap: delivered when the double-tap window closes without a second press
        if (s.tapPending && !s.down && s.sinceRelease > in.feel.doubleTime)
        {
            s.tapPending = false;
            out.push_back({id, s.bind.tap, Phase::Tap, s.layer});
        }
        if (s.down && !wasDown) // the press chooses its bind
        {
            const bool layer = theLayers(i);
            const Binding& now = (layer ? *in.layer : in.live).b[i];
            if (layer != s.layer || memcmp(&now, &s.bind, sizeof now)) // (the last press ran another: its tap is no half of this one's double)
            {
                if (s.tapPending)
                    out.push_back({id, s.bind.tap, Phase::Tap, s.layer});
                End(kTap, id, out);
                s.tapPending = s.lastWasTap = false;
                s.pulse = 0;
                s.bind = now, s.layer = layer;
            }
        }
        if (s.down && !wasDown)
            s.noHold = in.can && s.bind.hold != Action::None && !in.can(s.bind.hold);
        const Binding& b = s.bind;
        const bool holds = b.hold != Action::None && !s.noHold;
        const bool deferTap = IsHeldKind(b.tap) && holds; // waits for the hold threshold
        if (s.down && !wasDown) // press
        {
            s.heldFor = 0;
            s.holdFired = false;
            s.consumed = taken && id == in.modifier;
            if (s.consumed)
                continue;
            if (in.lever && !s.layer && (id == glyphs::LT || id == glyphs::RT))
            {
                s.consumed = true;
                const Action all[kSlots] = {b.tap, b.hold, b.dbl};
                for (int k = 0; k < kSlots; ++k)
                    if (!IsAxis(all[k]))
                        Start(all[k], id, k, Phase::Tap, Feel(), out);
                continue;
            }
            if (b.dbl != Action::None && s.lastWasTap && s.sinceRelease <= in.feel.doubleTime)
            {
                s.tapPending = false;
                s.consumed = true;
                s.lastWasTap = false;
                Start(b.dbl, id, kDbl, Phase::Dbl, in.feel, out);
            }
            else if (IsHeldKind(b.tap) && !deferTap)
                Start(b.tap, id, kTap, Phase::Tap, in.feel, out);
            else if (b.tap != Action::None && !holds && b.dbl == Action::None)
            {
                // nothing else can come of this button: act on the press (as the pad did before the presets)
                out.push_back({id, b.tap, Phase::Tap, s.layer});
                s.consumed = true;
            }
        }
        else if (s.down) // held
        {
            s.heldFor += dt;
            if (!s.holdFired && !s.consumed && holds && s.heldFor >= in.feel.holdTime)
            {
                s.holdFired = true;
                s.tapPending = false;
                Start(b.hold, id, kHold, Phase::HoldStart, in.feel, out);
            }
        }
        else if (wasDown) // release
        {
            s.sinceRelease = 0;
            // the first half of a double where no tap waits for it: one that is held (it ran already), or none
            const bool half = b.dbl != Action::None && !s.holdFired && !s.consumed && s.heldFor < in.feel.holdTime;
            End(kTap, id, out); // (a previous pulse still running, too)
            if (deferTap && !s.holdFired && !s.consumed)
            {
                // released before the hold: the tap now, as a short hold (the game reads held commands per frame)
                Start(b.tap, id, kTap, Phase::Tap, in.feel, out);
                s.pulse = kTapPulseSec;
                s.lastWasTap = half;
                continue;
            }
            End(kHold, id, out), End(kDbl, id, out);
            if (s.holdFired || s.consumed || IsHeldKind(b.tap) || b.tap == Action::None)
                s.lastWasTap = half;
            else
            {
                s.lastWasTap = true;
                if (b.dbl != Action::None)
                    s.tapPending = true; // the window decides: a tap, or the first half of a double
                else
                    out.push_back({id, b.tap, Phase::Tap, s.layer});
            }
        }
    }
}

bool Dispatcher::HeldBy(Action a, glyphs::Id btn) const
{
    const Action(&held)[kSlots] = s_[btn].held;
    return a != Action::None && std::find(std::begin(held), std::end(held), a) != std::end(held);
}

bool Dispatcher::Held(Action a, glyphs::Id except) const
{
    if (Latched(a))
        return true;
    for (int b = 0; b < glyphs::kAllCount; ++b)
        if (b != except && HeldBy(a, static_cast<glyphs::Id>(b)))
            return true;
    return false;
}

bool Dispatcher::EndToggles()
{
    const bool any = std::find(std::begin(latch_), std::end(latch_), true) != std::end(latch_);
    memset(latch_, 0, sizeof(latch_));
    return any;
}

void Dispatcher::Cancel(glyphs::Id btn)
{
    BtnState& s = s_[btn];
    s.consumed = true;
    s.tapPending = false;
    s.lastWasTap = false;
    memset(s.held, 0, sizeof s.held);
    s.pulse = 0;
}

void Dispatcher::Reset()
{
    for (BtnState& s : s_)
        s = BtnState();
    memset(latch_, 0, sizeof(latch_));
}

// (an action past COUNT is an install's key command, bindings.h: never latched)
bool Dispatcher::Latched(Action a) const { return a < Action::COUNT && latch_[static_cast<int>(a)]; }

void Dispatcher::Unlatch(Action a)
{
    if (a < Action::COUNT)
        latch_[static_cast<int>(a)] = false;
}

float Dispatcher::HeldFor(glyphs::Id btn) const { return s_[btn].down ? s_[btn].heldFor : 0.0f; }

std::string Dispatcher::Status() const
{
    std::ostringstream o;
    o << "held:";
    static constexpr const char* kMark[kSlots] = {"=", "+=", "x2="};
    for (int i = 0; i < glyphs::kAllCount; ++i)
        for (int k = 0; k < kSlots; ++k)
            if (s_[i].held[k] != Action::None)
                o << " " << glyphs::Name(static_cast<glyphs::Id>(i)) << kMark[k] << ActionName(s_[i].held[k]);
    o << " latched:";
    for (int i = 0; i < static_cast<int>(Action::COUNT); ++i)
        if (latch_[i])
            o << " " << ActionName(static_cast<Action>(i));
    return o.str();
}
} // namespace presets
