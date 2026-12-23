// FLvibed - what the bindings screen shows (docs\design\controller.md U33; OW 2106, 2136, 2142): the three slots and the two shipped
// layouts as the player works on them, the actions by section, what each has and what differs from the layout it was copied from,
// which have no button, and what a bind does that a player would not expect, in sentences. Every rule of a bind is
// core\ui\bindings.h's: this file only asks it. Pure: no game, no drawing; the hand that changes it: binds_hand.h; its picture: binds_fill.h.
// Unit test: tests\unit\binds_screen_test.cpp.
#pragma once
#include "str.h"
#include "ui/bindings.h"
#include "ui/lbmod.h"
#include "ui/presets.h"

#include <algorithm>
#include <string>
#include <vector>

namespace binds
{
using bindings::Action;
using bindings::Binds;
using bindings::Layout;
using bindings::Place;
using bindings::Press;

// The tabs; the first three are the layout's tables, bindings::Section's numbers
enum Tab : int
{
    kTabFlight = bindings::Flight,
    kTabLayer = bindings::Layer,
    kTabAutopilot = bindings::FlightAp,
    kTabSlot = bindings::kSections,
    kTabs,
};
inline bindings::Section SectionOf(int tab) { return static_cast<bindings::Section>(tab); } // (a table's tab only)

// ---------------------------------------------------------------- the layouts worked on
constexpr int kShipped = 2; // FREELANCER, ACE: presets::Preset 0 and 1
struct Desk
{
    Layout shipped[kShipped]; // as they fly now, the options applied (bindings::Flown): what a copy is made of
    Layout slot[bindings::kSlots];
    bool has[bindings::kSlots] = {};
    bool unread[bindings::kSlots] = {}; // its file is there and does not read (bindings::File): said, and put aside by the next save
    int preset = presets::FREELANCER; // the layout shown, and flown from KEEP on
    bool layerRuns = true;            // the flight HUD carries the layer's hints (lbpad.h): else its button is the action wheel
};
// the layout shown is not the player's: a shipped one, or a slot that holds none (which flies FREELANCER's: bindings::Flown)
inline bool ReadOnly(const Desk& d)
{
    const int s = bindings::SlotOf(d.preset);
    return s < 0 || !d.has[s];
}
inline const Layout& Shown(const Desk& d)
{
    const int s = bindings::SlotOf(d.preset);
    return !ReadOnly(d) ? d.slot[s] : d.shipped[d.preset == presets::ACE ? presets::ACE : presets::FREELANCER];
}
inline Layout* Edited(Desk& d)
{
    return ReadOnly(d) ? nullptr : &d.slot[bindings::SlotOf(d.preset)];
}
inline std::wstring LayoutName(int preset) { return str::Widen(presets::PresetName(preset)); }
// the layout shown, by the name of what it is: a slot that holds none shows FREELANCER's
inline std::wstring ShownName(const Desk& d) { return LayoutName(ReadOnly(d) && d.preset != presets::ACE ? static_cast<int>(presets::FREELANCER) : d.preset); }
// "CUSTOM 2's file cannot be read": said wherever that slot is in hand; "" all read
inline std::wstring UnreadWords(const Desk& d)
{
    std::wstring s;
    for (int i = 0; i < bindings::kSlots; ++i)
        if (d.unread[i] && !d.has[i])
            s += (s.empty() ? L"" : L", ") + LayoutName(presets::CUSTOM + i);
    return s.empty() ? s : L"Cannot be read: " + s + L". Saving there keeps the old file.";
}

// The layout a slot is measured against and reset to: the shipped one it was copied from, as a copy of it starts (the options applied)
inline const Layout& BaseOf(const Desk& d, const Layout& l) { return d.shipped[l.copiedFrom == presets::ACE ? presets::ACE : presets::FREELANCER]; }

inline bool Same(const std::vector<Place>& a, const std::vector<Place>& b) { return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin()); }
// (the first place counts: it is what the prompts show)
inline bool SameBinds(const Binds& a, const Binds& b)
{
    for (int i = 0; i < glyphs::kAllCount; ++i)
        if (a.table.first[i] != b.table.first[i] ||a.table.b[i].tap != b.table.b[i].tap || a.table.b[i].hold != b.table.b[i].hold || a.table.b[i].dbl != b.table.b[i].dbl)
            return false;
    return true;
}
inline bool SameLayout(const Layout& a, const Layout& b)
{
    for (int s = 0; s < bindings::kSections; ++s)
        if (!SameBinds(a.binds[s], b.binds[s]))
            return false;
    return std::equal(std::begin(a.toggle), std::end(a.toggle), std::begin(b.toggle)) && a.holdTime == b.holdTime && a.doubleTime == b.doubleTime &&
           a.captureTime == b.captureTime && a.copiedFrom == b.copiedFrom;
}
// What KEEP has to write: the slots that changed, a bit each; the layout chosen is the caller's setting
inline unsigned ChangedSlots(const Desk& now, const Desk& was)
{
    unsigned bits = 0;
    for (int i = 0; i < bindings::kSlots; ++i)
        if (now.has[i] != was.has[i] || (now.has[i] && !SameLayout(now.slot[i], was.slot[i])))
            bits |= 1u << i;
    return bits;
}
inline bool AnyChange(const Desk& now, const Desk& was) { return now.preset != was.preset || ChangedSlots(now, was) != 0; }

// ---------------------------------------------------------------- the actions, by section
struct Entry
{
    const wchar_t* head; // the section's, on its first action
    Action action;
    unsigned tabs; // 1 << Tab: where it always has a row; anywhere else it has one while something is bound there
};
constexpr unsigned kFree = 1u << kTabFlight, kInLayer = 1u << kTabLayer, kAp = 1u << kTabAutopilot, kEvery = kFree | kInLayer | kAp, kAxes = kFree | kAp;
// Not here: Aim, which no table may name with an effect (presets.h), and Accept, which does nothing yet (controller_flight.cpp)
inline constexpr Entry kEntries[] = {
    {L"FLY", Action::Steer, kAxes},
    {nullptr, Action::Throttle, kAxes},
    {nullptr, Action::StrafeUd, kAxes},
    {nullptr, Action::RollLeft, kFree},
    {nullptr, Action::RollRight, kFree},
    {nullptr, Action::Afterburner, kEvery},
    {nullptr, Action::Reverse, kEvery},
    {nullptr, Action::Cruise, kEvery},
    {nullptr, Action::EngineKill, kEvery},
    {nullptr, Action::Context, kEvery},
    {nullptr, Action::Goto, kEvery},
    {nullptr, Action::Formation, kEvery},
    {nullptr, Action::FreeFlight, kEvery},
    {nullptr, Action::Autopilot, kEvery},
    {nullptr, Action::Handback, kAp},
    {nullptr, Action::Order, kEvery},
    {nullptr, Action::GoalPanel, kEvery},
    {L"FIGHT", Action::Fire, kEvery},
    {nullptr, Action::FireGroup1, kEvery},
    {nullptr, Action::FireGroup2, kEvery},
    {nullptr, Action::WeaponGroup, kEvery},
    {nullptr, Action::EditGroups, kEvery},
    {nullptr, Action::Missile, kEvery},
    {nullptr, Action::Torpedo, kEvery},
    {nullptr, Action::CruiseDisruptor, kEvery},
    {nullptr, Action::Mine, kEvery},
    {nullptr, Action::Cm, kEvery},
    {L"TARGET", Action::TargetSmart, kEvery},
    {nullptr, Action::TargetNearest, kEvery},
    {nullptr, Action::NextEnemy, kEvery},
    {nullptr, Action::ClearTarget, kEvery},
    {nullptr, Action::TargetPicker, kEvery},
    {nullptr, Action::NextPart, kEvery},
    {nullptr, Action::PrevPart, kEvery},
    {nullptr, Action::WholeShip, kEvery},
    {nullptr, Action::ContactFilter, kEvery},
    {nullptr, Action::Scan, kEvery},
    {nullptr, Action::Hail, kEvery},
    {nullptr, Action::Tractor, kEvery},
    {L"SHIP", Action::Nanobot, kEvery},
    {nullptr, Action::Battery, kEvery},
    {nullptr, Action::Rear, kEvery},
    {nullptr, Action::Turret, kEvery},
    {nullptr, Action::Cockpit, kEvery},
    {L"SYSTEM", Action::ActionWheel, kAxes},
    {nullptr, Action::Hub, kEvery},
    {nullptr, Action::HudMode, kEvery},
    {nullptr, Action::Pause, kEvery},
};

// An action in the player's words; a key command of the install by its own name ("key.x": X)
inline std::wstring Word(Action a, bool layerRuns = true)
{
    if (a == Action::ActionWheel) // (what its button does is the layer's while that runs: lbpad.h On)
        return layerRuns ? L"More actions" : L"Action wheel";
    if (!bindings::IsKeyCommand(a))
        return str::Widen(presets::ActionWord(a));
    std::wstring s = str::Widen(bindings::Name(a));
    if (const size_t dot = s.find(L'.'); dot != std::wstring::npos)
        s.erase(0, dot + 1);
    std::replace(s.begin(), s.end(), L'_', L' ');
    str::Capitalize(s);
    return s;
}
inline const wchar_t* PressWord(Press p) { return p == Press::Tap ? L"PRESS" : p == Press::Hold ? L"HOLD" : L"DOUBLE TAP"; }
// a button inside a sentence, as the pad in use is marked (its faces: h2_buttons.h, and glyphs.cpp for a DualSense's touch pad)
inline std::wstring ButtonWord(glyphs::Id b)
{
    static constexpr const wchar_t* kMarked[4][8] = {{L"A", L"B", L"X", L"Y", L"LB", L"RB", L"LT", L"RT"},
                                                     {L"Cross", L"Circle", L"Square", L"Triangle", L"L1", L"R1", L"L2", L"R2"},
                                                     {L"B", L"A", L"Y", L"X", L"L", L"R", L"ZL", L"ZR"},
                                                     {L"A", L"B", L"X", L"Y", L"L1", L"R1", L"L2", L"R2"}};
    const glyphs::Family f = glyphs::Current();
    if (b >= glyphs::A && b <= glyphs::RT)
        return kMarked[static_cast<int>(f)][b];
    if (b >= glyphs::RP1 && b <= glyphs::M6) // (the chips' marks where the pad prints one: h2_buttons.h H2B_EXTRA)
    {
        static constexpr const wchar_t* kPaddles[2][4] = {{L"paddle P1", L"paddle P3", L"paddle P2", L"paddle P4"}, {L"R4", L"L4", L"R5", L"L5"}};
        static constexpr const wchar_t* kFirst[4] = {L"Share", L"Mute", L"Capture", L"Quick Access"};
        static constexpr const wchar_t* kTouch[4] = {L"left stick touch", L"right stick touch", L"left grip", L"right grip"};
        const bool steam = f == glyphs::Family::Steam;
        return b < glyphs::M1      ? kPaddles[steam][b - glyphs::RP1]
               : b == glyphs::M1   ? kFirst[static_cast<int>(f)]
               : steam && b >= glyphs::M3 ? kTouch[b - glyphs::M3]
                                   : L"extra button " + std::to_wstring(b - glyphs::M1 + 1);
    }
    switch (b)
    {
    case glyphs::LS: return L"left stick";
    case glyphs::RS: return L"right stick";
    case glyphs::L3: return L"left stick click";
    case glyphs::R3: return L"right stick click";
    case glyphs::DU: return L"D-pad up";
    case glyphs::DD: return L"D-pad down";
    case glyphs::DL: return L"D-pad left";
    case glyphs::DR: return L"D-pad right";
    case glyphs::VIEW: return f == glyphs::Family::PlayStation ? L"touch pad" : f == glyphs::Family::Nintendo ? L"Minus" : L"View";
    case glyphs::MENU: return f == glyphs::Family::PlayStation ? L"Options" : f == glyphs::Family::Nintendo ? L"Plus" : L"Menu";
    default: return str::Widen(glyphs::Name(b));
    }
}
inline std::wstring Upper(std::wstring s)
{
    return str::Upper(std::move(s));
}
inline std::wstring First(std::wstring s) // (a sentence's first letter)
{
    str::Capitalize(s);
    return s;
}
// "X", "hold X", "double tap X", as the list marks them
inline std::wstring PlaceWords(Place p) { return (p.press == Press::Tap ? L"" : p.press == Press::Hold ? L"hold " : L"double tap ") + ButtonWord(p.btn); }
// What an action does, one short line, from what its press sends (controller_flight.cpp Apply, HeldActions); "" where its name says it (OW 2358)
inline const wchar_t* Says(Action a, bool layerRuns = true)
{
    switch (a)
    {
    case Action::Throttle: return L"Left and right strafe.";
    case Action::RollLeft:
    case Action::RollRight: return L"Not under autopilot, in turret or rear view.";
    case Action::EngineKill: return L"Drifts with the engine off.";
    case Action::Context: return L"Docks, jumps, tractors or flies to the target.";
    case Action::FreeFlight: return L"Cancels docking, go to, formation and cruise.";
    case Action::Handback: return L"Ends the autopilot.";
    case Action::Order: return L"Sends the autopilot to the target.";
    case Action::GoalPanel: return L"Shows the autopilot's goals.";
    case Action::Cockpit: return L"Switches between the cockpit and the chase view.";
    case Action::TargetSmart: return L"Or the closest enemy. Again: the next one.";
    case Action::NextPart: return L"Its engines, turrets, wings.";
    case Action::WholeShip: return L"Aims at no single part.";
    case Action::Tractor: return L"Collects all loot in range.";
    case Action::Nanobot: return L"Repairs the hull.";
    case Action::Battery: return L"Recharges the shield.";
    case Action::ActionWheel: return layerRuns ? L"Hold for the next tab's actions." : L"Hold to open.";
    case Action::HudMode: return L"Fades in calm flight, or always on.";
    default: return L"";
    }
}

// ---------------------------------------------------------------- the layer's button
// The button that holds the layer in a table; COUNT none. (A double press of the action wheel opens the wheel: no layer, bindings.h IsModifier)
inline glyphs::Id LayerButton(const presets::Table& t)
{
    for (int b = 0; b < glyphs::kAllCount; ++b)
        if (bindings::IsModifier(t, static_cast<glyphs::Id>(b)))
            return static_cast<glyphs::Id>(b);
    return glyphs::COUNT;
}
// the layer's tab: "HOLD LB", after the button that holds it
inline std::wstring LayerTabWord(const Layout& l)
{
    const glyphs::Id b = LayerButton(l.binds[bindings::Flight].table);
    return b == glyphs::COUNT ? L"SECOND LAYER" : L"HOLD " + Upper(ButtonWord(b));
}

// ---------------------------------------------------------------- has an action a button
// Either way of firing covers the other: the groups' triggers, or fire with the next group. The cruise disruptor is the shoulders' own
// where the layer runs and one button has the missiles on its tap and the torpedoes on its hold (lbpad.h Partner).
inline bool Covered(Action a, const presets::Table& live, const presets::Table& layer, bool layerRuns)
{
    const auto has = [&](Action x) { return bindings::Reachable(x, live, layer, layerRuns); };
    if (has(a))
        return true;
    const bool groups = has(Action::FireGroup1) || has(Action::FireGroup2);
    switch (a)
    {
    case Action::Fire:
    case Action::WeaponGroup: return groups;
    case Action::FireGroup1:
    case Action::FireGroup2: return !groups;
    case Action::StrafeUd: // (the throttle's stick strafes to its sides: controller_flight.cpp)
        return (live.b[glyphs::LS].tap == Action::Throttle) || (live.b[glyphs::RS].tap == Action::Throttle);
    case Action::CruiseDisruptor:
        if (layerRuns && LayerButton(live) != glyphs::COUNT)
            for (const presets::Binding& b : live.b)
                if (b.tap == Action::Missile && b.hold == Action::Torpedo)
                    return true;
        return false;
    default: return false;
    }
}
// What an action's empty row on a flying tab says: how it is reached all the same, as the pad is marked (Covered's cases, in its order);
// "" on the layer's tab and where nothing reaches it
inline std::wstring ReachedWord(const Layout& l, int tab, Action a, bool layerRuns)
{
    if (tab != kTabFlight && tab != kTabAutopilot)
        return L"";
    const presets::Table& live = l.binds[tab].table;
    if (tab == kTabAutopilot && bindings::IsAxis(a)) // (it has the sticks)
        return L"AUTOPILOT";
    if (!Covered(a, live, l.binds[bindings::Layer].table, layerRuns))
        return L"";
    if (!bindings::Places(l.binds[kTabLayer], a).empty())
        return LayerTabWord(l);
    const auto at = [&](Action x)
    {
        const std::vector<Place> all = bindings::Places(l.binds[tab], x);
        return all.empty() ? Upper(Word(x)) : Upper(PlaceWords(all[0]));
    };
    switch (a)
    {
    case Action::StrafeUd: return at(Action::Throttle);
    case Action::CruiseDisruptor: // (the missiles' button held: the disruptor's when one is mounted, else the torpedoes', lbpad.h Partner)
        for (int b = 0; b < glyphs::kAllCount; ++b)
            if (live.b[b].tap == Action::Missile && live.b[b].hold == Action::Torpedo)
                return Upper(PlaceWords({static_cast<glyphs::Id>(b), Press::Hold}));
        return L"";
    case Action::FireGroup1: // (the next group's button picks it, the trigger fires it)
    case Action::FireGroup2: return at(Action::WeaponGroup) + L" THEN " + at(Action::Fire);
    case Action::Fire:
    case Action::WeaponGroup: return at(Action::FireGroup1) + L" / " + at(Action::FireGroup2); // (a trigger a group)
    default: return L"";
    }
}
// Every action no button reaches: in free flight, or while the autopilot flies (the layer's tab: free flight's)
inline std::vector<Action> NoButton(const Desk& d, int tab)
{
    const Layout& l = Shown(d);
    const int live = tab == kTabAutopilot ? kTabAutopilot : kTabFlight;
    std::vector<Action> out;
    for (const Entry& e : kEntries)
        if ((e.tabs & (1u << live)) && e.action != Action::ActionWheel && !Covered(e.action, l.binds[live].table, l.binds[bindings::Layer].table, d.layerRuns) &&
            !(live == kTabAutopilot && bindings::IsAxis(e.action))) // (the autopilot has the sticks)
            out.push_back(e.action);
    return out;
}
// ... on one line of `most` characters, never cut: whole names, then how many more there are (each says it on its own row too).
// Pause leads, with the way to the game's menu that always stands (OW 2142)
inline std::wstring NoButtonLine(const std::vector<Action>& all, size_t most)
{
    if (all.empty())
        return L"";
    std::vector<std::wstring> words;
    for (const Action a : all)
        if (a == Action::Pause)
            words.insert(words.begin(), L"PAUSE (HOLD " + Upper(ButtonWord(glyphs::MENU)) + L" 2 S)");
        else
            words.push_back(Upper(Word(a)));
    std::wstring s = L"UNBOUND: ";
    const size_t bare = s.size();
    for (size_t i = 0; i < words.size(); ++i)
    {
        const size_t left = words.size() - i - 1;
        const std::wstring next = (s.size() > bare ? L", " : L"") + words[i], tail = left ? L" + " + std::to_wstring(left) + L" MORE" : L"";
        if (s.size() + next.size() + tail.size() > most)
            return s.size() == bare ? L"UNBOUND: " + std::to_wstring(words.size()) + L" ACTIONS" : s + L" + " + std::to_wstring(left + 1) + L" MORE";
        s += next;
    }
    return s;
}

// ---------------------------------------------------------------- the rows
enum class Kind : int
{
    Head,   // a section's word: never in hand
    Act,    // an action
    Option, // the LAYOUTS tab's; the first of them leads every tab
};
enum Option : int
{
    kOptLayout,  // which layout flies: left / right
    kOptCopy,    // this layout into a slot
    kOptHold,    // the times: left / right
    kOptDouble,
    kOptCapture,
    kOptUndo,    // everything since the screen opened
    kOptReset,   // the whole layout as the one it was copied from
    kOptions,
};
inline constexpr const wchar_t* kOptionWords[kOptions] = {L"Layout", L"Copy layout", L"Hold time", L"Double tap time", L"Rebind timeout", L"Undo changes", L"Reset layout"};
struct Row
{
    Kind kind = Kind::Act;
    std::wstring word;
    Action action = Action::None;
    int option = -1;
    std::vector<Place> places; // its first one ahead
    bool changed = false;
    bool toggled = false;   // one press starts it, the next stops it
    bool noButton = false;  // nothing reaches it
};

inline bool ActionChanged(const Layout& l, const Layout& base, int tab, Action a)
{
    if (!Same(bindings::Places(l.binds[tab], a), bindings::Places(base.binds[tab], a)))
        return true;
    return bindings::CanToggle(a) && l.toggle[static_cast<int>(a)] != base.toggle[static_cast<int>(a)] && !bindings::Places(l.binds[tab], a).empty();
}
inline bool PlaceChanged(const Layout& l, const Layout& base, int tab, Place p) { return bindings::At(l.binds[tab].table, p) != bindings::At(base.binds[tab].table, p); }

// TOGGLE may be offered: a held action (bindings.h CanToggle) with a place whose press ends; a trigger that is the throttle's lever runs what
// it has while it is at full pull, and no toggle (presets.h Input::lever)
inline bool OffersToggle(const Layout& l, int tab, Action a)
{
    if (!bindings::CanToggle(a))
        return false;
    const bool lever = tab != kTabLayer && bindings::Lever(l.binds[tab].table);
    const std::vector<Place> all = bindings::Places(l.binds[tab], a);
    return all.empty() || std::any_of(all.begin(), all.end(), [lever](Place p) { return !lever || (p.btn != glyphs::LT && p.btn != glyphs::RT); });
}

inline std::vector<Row> Rows(const Desk& d, int tab)
{
    std::vector<Row> out;
    const Layout& l = Shown(d);
    const Layout& base = BaseOf(d, l);
    for (int o = 0; o < (tab == kTabSlot ? static_cast<int>(kOptions) : kOptLayout + 1); ++o)
    {
        Row r;
        r.kind = Kind::Option, r.option = o, r.word = kOptionWords[o];
        r.changed = !ReadOnly(d) && ((o == kOptHold && l.holdTime != base.holdTime) || (o == kOptDouble && l.doubleTime != base.doubleTime) || (o == kOptCapture && l.captureTime != base.captureTime));
        out.push_back(r);
    }
    if (tab == kTabSlot)
        return out;
    const presets::Table& live = l.binds[tab == kTabAutopilot ? kTabAutopilot : kTabFlight].table;
    const auto add = [&](Action a)
    {
        Row r;
        r.word = Word(a, d.layerRuns), r.action = a, r.places = bindings::Places(l.binds[tab], a);
        r.changed = !ReadOnly(d) && ActionChanged(l, base, tab, a);
        r.toggled = bindings::CanToggle(a) && l.toggle[static_cast<int>(a)] && OffersToggle(l, tab, a) && !r.places.empty();
        r.noButton = r.places.empty() && tab != kTabLayer && !(tab == kTabAutopilot && bindings::IsAxis(a)) && !Covered(a, live, l.binds[bindings::Layer].table, d.layerRuns);
        out.push_back(r);
    };
    const auto head = [&](const wchar_t* word)
    {
        Row r;
        r.kind = Kind::Head, r.word = word;
        out.push_back(r);
    };
    const wchar_t* section = nullptr;
    for (const Entry& e : kEntries)
    {
        section = e.head ? e.head : section;
        if (!(e.tabs & (1u << tab)) && bindings::Places(l.binds[tab], e.action).empty())
            continue;
        if (section)
            head(section), section = nullptr;
        add(e.action);
    }
    // what a file binds beside them: the install's own key commands, each action once
    std::vector<Action> more;
    for (int b = 0; b < glyphs::kAllCount; ++b)
        for (int k = 0; k < bindings::kPresses; ++k)
            if (const Action a = bindings::At(l.binds[tab].table, {static_cast<glyphs::Id>(b), static_cast<Press>(k)});
                bindings::IsKeyCommand(a) && std::find(more.begin(), more.end(), a) == more.end())
                more.push_back(a);
    if (!more.empty())
        head(L"GAME KEYS");
    for (const Action a : more)
        add(a);
    return out;
}
inline int RowOf(const std::vector<Row>& rows, Action a)
{
    for (size_t i = 0; i < rows.size(); ++i)
        if (rows[i].kind == Kind::Act && rows[i].action == a)
            return static_cast<int>(i);
    return -1;
}

// ---------------------------------------------------------------- the pad's eighteen names
constexpr int kSides = 2, kSideLabels = glyphs::COUNT / kSides;
// the two columns under the drawing: the pad's left half, its right half, each from the top
inline constexpr glyphs::Id kLabels[kSides][kSideLabels] = {
    {glyphs::LT, glyphs::LB, glyphs::VIEW, glyphs::LS, glyphs::L3, glyphs::DU, glyphs::DL, glyphs::DR, glyphs::DD},
    {glyphs::RT, glyphs::RB, glyphs::MENU, glyphs::Y, glyphs::B, glyphs::X, glyphs::A, glyphs::RS, glyphs::R3},
};
// What one press of a button does; a hold and a double tap beside it stand in the list alone
struct Label
{
    glyphs::Id btn = glyphs::COUNT;
    std::wstring word;       // "" nothing
    bool changed = false;    // another press of it counts too: the mark is the button's
    bool lit = false;        // the action in hand has this button, on any press
    bool holdsLayer = false; // the layer's tab, its own button: down already, so what the layer has there cannot be reached
};
inline Label LabelOf(const Desk& d, int tab, glyphs::Id b, Action inHand)
{
    Label o;
    o.btn = b;
    const int t = tab == kTabSlot ? kTabFlight : tab;
    const Layout& l = Shown(d);
    const Layout& base = BaseOf(d, l);
    o.holdsLayer = t == kTabLayer && b == LayerButton(l.binds[bindings::Flight].table);
    Action tap = Action::None; // (one that has its hold or its double tap alone: that)
    for (int k = 0; tap == Action::None && k < bindings::kPresses; ++k)
        tap = bindings::At(l.binds[t].table, {b, static_cast<Press>(k)});
    o.word =o.holdsLayer ? L"Held" : tap == Action::None ? L"" : Word(tap, d.layerRuns);
    // (the throttle's stick strafes to its sides where no stick of its own does: Covered)
    if (tap == Action::Throttle && (b == glyphs::LS || b == glyphs::RS) && bindings::Places(l.binds[t], Action::StrafeUd).empty())
        o.word += L" / " + Word(Action::StrafeUd);
    for (int k = 0; k < bindings::kPresses; ++k)
    {
        const Place p{b, static_cast<Press>(k)};
        o.changed = o.changed || (!ReadOnly(d) && PlaceChanged(l, base, t, p));
        o.lit = o.lit || (inHand != Action::None && bindings::At(l.binds[t].table, p) == inHand);
    }
    return o;
}

// ---------------------------------------------------------------- what is said
// The layer's actions that its own button covers, out of reach until they are bound elsewhere
inline std::vector<Action> UnderLayerButton(const Layout& l)
{
    std::vector<Action> out;
    const glyphs::Id m = LayerButton(l.binds[bindings::Flight].table);
    for (int k = 0; m != glyphs::COUNT && k < bindings::kPresses; ++k)
        if (const Action a = bindings::At(l.binds[bindings::Layer].table, {m, static_cast<Press>(k)}); a != Action::None)
            out.push_back(a);
    return out;
}
// Why a bind is refused: what to press instead ("" it is not)
inline std::wstring RefusedWords(bindings::Refused why, Action a, const Layout& l)
{
    switch (why)
    {
    case bindings::Refused::StickMoves: return L"Click the stick, or press a button.";
    case bindings::Refused::NotAnAxis: return a == Action::Throttle ? Word(a) + L" needs a stick or " + ButtonWord(glyphs::RT) + L"." : Word(a) + L" needs a stick.";
    case bindings::Refused::LayerButton: return First(ButtonWord(LayerButton(l.binds[bindings::Flight].table))) + L" is held here. Press another button.";
    case bindings::Refused::AxisInLayer: return L"Change the sticks under FLIGHT.";
    default: return L"";
    }
}
// What a bind does that nobody would guess from its row: the first that applies; "" nothing to say (design_v4 4.5)
inline std::wstring PlaceNote(const Layout& l, int tab, Place p)
{
    if (tab < 0 || tab >= bindings::kSections)
        return L"";
    const presets::Table& t = l.binds[tab].table;
    const presets::Binding& b = t.b[p.btn];
    const Action a = bindings::At(t, p);
    if (a == Action::None || bindings::IsAxis(a))
        return L"";
    const std::wstring word = Word(a);
    if (tab != kTabLayer && bindings::Lever(t) && (p.btn == glyphs::LT || p.btn == glyphs::RT)) // (the trigger is the throttle's lever)
        return word + L" runs at full pull.";
    if (p.press == Press::Tap && presets::IsHeldKind(a) && b.hold != Action::None) // (the hold has to be told from it first)
        return word + L": a short burst on release.";
    if (p.press != Press::Double && b.dbl != Action::None && b.tap != Action::None)
    {
        if (presets::IsHeldKind(b.tap)) // (with the first of the two presses)
            return L"Double tap also runs " + Word(b.tap) + L".";
        if (p.press == Press::Tap)
        {
            wchar_t s[8];
            swprintf_s(s, L"%.2g", l.doubleTime);
            return word + L": " + s + L" s delay (double tap).";
        }
    }
    if (tab != kTabLayer && p.press == Press::Hold && p.btn == LayerButton(t) && a != Action::ActionWheel)
        return L"Holding " + ButtonWord(p.btn) + L" also runs " + word + L".";
    return L"";
}
} // namespace binds
