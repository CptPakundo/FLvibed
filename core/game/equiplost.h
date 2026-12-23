// FLvibed - the player's equipment DESTROYED events (HUD 2's ITEM LOST, plan_050 unit 12): a pass-through detour of the
// Neural Net's queue (exe::QueueNN) that tells the game's own "destroyed" lines apart (exe::GunLostLine ... MineDropperLostLine).
// The client's FCli*Fx::notify handlers queue them on event 10 for the PLAYER's ship only
// (which fires, when: docs\game\ships_equipment.md "Parts destroyed in flight", seen live). Installed only by its
// reader (HUD 2's core drawn: h2_gamefin.cpp); the game's queue always runs.
#pragma once
#include <vector>

namespace equiplost
{
enum Kind : int // (h2_model.h ItemKind's numbers: kItemGun the gun-class one)
{
    kGun = 0, // a gun, a launcher or a turret (the gun-class handler's three lines)
    kShield = 3,
    kEngine = 4,
    kThruster = 5,
    kCmDropper = 6,
    kMineDropper = 7
};
// The detour in place: its reader asks every frame (put in on the first; false: a symbol unresolved or the detour refused,
// said once in the log)
bool Install();
bool Installed();
// Retires it before this logic's code goes (a reload): without it the next Neural Net line jumps into freed code (a
// missile warning, a part destroyed: two crashes of 9 Dec 2026, lane parts). The next Install puts it in again: the release
// build's reload keeps this file's statics
void Stop();
// The events after `seq` (a reader's own count, 0 at first: the events before its first call are not handed), oldest first,
// each a Kind; `seq` moved to now. Several readers each keep their own count (at most the last 64 kept).
std::vector<int> Since(unsigned& seq, bool& first);
// Two more of its lines, counted (the same detour, once it is in): the player threw cargo out (exe::CargoJettisonedLine, whichever
// window did it), and the game's "objective reached" (exe::ObjectiveReachedLine: a waypoint come within 150 m, the player's own too)
enum Said : int
{
    kSaidThrown = 0,
    kSaidReached,
    kSaids
};
unsigned SaidCount(Said line);
} // namespace equiplost
