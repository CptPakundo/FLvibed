// FLvibed - whose a pad button is while a panel of ours stands over a flight that runs on (the target picker, the action wheel, the
// autopilot's goals, the weapon groups' editor, a trade or a window HUD 2 draws there), pure: one rule for all of them, by what the button would do to the ship. The menu
// buttons are the panel's. Any other stays the ship's only while all it does there may go on under that panel: flying and the ways
// out of the flight always, the guns and the boost under a panel used in a fight. So a press the panel has no use for does nothing:
// it fires, drops and uses up nothing. tests\unit\panelpad_test.cpp
#pragma once
#include "ui/presets.h"

namespace panelpad
{
enum class Under
{
    Flying,   // the sticks, the throttle, and what leaves the flight (the menu, the map, the autopilot)
    Fighting, // ... and the guns and the boost
};
inline bool GoesOn(presets::Action a, Under under)
{
    using presets::Action;
    switch (a)
    {
    case Action::Pause:
    case Action::Hub:
    case Action::Autopilot:
    case Action::RollLeft:
    case Action::RollRight: return true;
    case Action::Fire:
    case Action::FireGroup1:
    case Action::FireGroup2:
    case Action::Afterburner: return under == Under::Fighting;
    default: return a == Action::None || presets::IsAxis(a);
    }
}
// What a menu is worked with; the panels have no other buttons
inline bool IsMenuButton(glyphs::Id b) { return b <= glyphs::RB || (b >= glyphs::DU && b <= glyphs::DR); }
// `live`: the table the ship is flown with now
inline bool Owns(glyphs::Id b, const presets::Table& live, Under under)
{
    const presets::Binding& does = live.b[b];
    return IsMenuButton(b) || !GoesOn(does.tap, under) || !GoesOn(does.hold, under) || !GoesOn(does.dbl, under);
}
} // namespace panelpad