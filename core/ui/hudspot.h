// Where a part of the HUD stands on the screen now, asked by who tells the player of it (core\game\screens\tutorial_model.h): the HUD that
// stands answers - HUD 2 from its own frame (modules\hud\src\h2_where.cpp), the game's own from its live controls (tutorial_screen.cpp), so
// no size, screen shape, setting or mod is a case of its own. The parts are one table, a row each. No game include.
#pragma once
#include <cstring>

namespace hudspot
{
enum class Seen : int
{
    None = 0, // not on this HUD, or turned off
    Empty,    // nothing in it now: its place known
    Closed,   // closed to its title bar
    Rests,    // hidden in calm, its place kept: the pointer there brings it back
    Shown
};
struct Spot
{
    Seen seen = Seen::None;
    bool placed = false;
    float x = 0, y = 0; // the point of it the player looks at, shares of the screen
};

// where a page of HUD 2's on a base has the part: with the rooms' tabs, on the prompt line, or as in flight, an element of its own
enum class OnBase : int
{
    None = 0,
    Tabs,
    Prompts,
    Element
};
struct Part
{
    const char* name;       // in the tutorial's words
    const char* element;    // HUD 2's (h2\h2_elements.cpp); null: it has none
    OnBase base;
    const char* controls[2]; // the game's own HUD's, the first there is
};
inline constexpr Part kParts[] = {
    {"targets", "list", OnBase::None, {"ImportantFilterButton", "SwitchToContactList"}},
    {"maneuvers", "maneuvers", OnBase::None, {"ManeuverButton2"}},
    {"neuralnet", "nn", OnBase::Tabs, {"NNPlayerInfoButtonRoot"}},
    {"supplies", "pad", OnBase::None, {"UseBatteryButton"}},
    {"objective", "objective", OnBase::Element, {"MissionObjectiveText"}},
    {"navline", "navline", OnBase::None, {}},
    {"rooms", nullptr, OnBase::Tabs, {"ButtonControl3", "ButtonControl1"}},
    {"prompts", "prompts", OnBase::Prompts, {}},
    {"loot", nullptr, OnBase::None, {"LootButton"}},
    {"cruise", nullptr, OnBase::None, {"ManeuverCruiseButton"}},
    {"scan", nullptr, OnBase::None, {"TargetScanButton"}},
};
inline const Part* PartOf(const char* name)
{
    for (const Part& p : kParts)
        if (!strcmp(p.name, name))
            return &p;
    return nullptr;
}
} // namespace hudspot
