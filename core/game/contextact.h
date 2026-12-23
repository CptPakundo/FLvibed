// WHAT THE CONTEXT BUTTON DOES (the pad's A; the keys USER_MANEUVER_DOCK / _GOTO, USER_TRACTOR_BEAM): the one answer for the press itself, HUD 2's prompt, the
// classic HUD's legend and the badge on the maneuver bar, so none names what the press would not do. Pure: the caller's facts in; whether the game
// takes a goto now is the game's own question (maneuverbar::Takes, the one the bar's picture is grey by), asked only where the answer hangs on it.
#pragma once

namespace contextact
{
enum class Does
{
    Nothing,        // (the game would refuse the goto - a ship that flies, a trade lane, a mission's lock -, or there is nothing to act on)
    Dock,           // dock, ride the lane, jump
    Tractor,        // take the targeted loot
    TractorNearest, // ... with no target the nearest in reach
    Goto,           // fly to it (loot out of the tractor's reach too)
};
struct Seen
{
    bool target = false;
    bool dockable = false;  // a base, a lane's ring, a jump gate or hole
    bool inReach = false;   // it is loot the tractor can take now
    bool lootNear = false;  // some loot is, whatever is targeted
};
template <class Takes> Does Of(const Seen& s, Takes takesGoto)
{
    if (!s.target)
        return s.lootNear ? Does::TractorNearest : Does::Nothing;
    return s.dockable ? Does::Dock : s.inReach ? Does::Tractor : takesGoto() ? Does::Goto : Does::Nothing;
}
} // namespace contextact
