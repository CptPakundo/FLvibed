// The HUD's waypoint (0x4F3DE0) reads the player's list twice: for what is near enough to be reached when no waypoint is targeted, and for
// the next one to target when one was reached. The original 1.1 asks for no system at either: with the same coordinates in another system
// the waypoint counted as reached, or was put up in this one. It is given none of those; every other reader of the list sees it whole.
#include "all.h"

#include "game/navview_rules.h"
#include "game/waypoint_entry.h"

namespace waypointhook
{
using space::WaypointEntry;

static const WaypointEntry* __cdecl EntryHere(int index)
{
    const WaypointEntry* const e = hk::Call<const WaypointEntry*(__cdecl*)(int)>(exe::GetWaypoint, index);
    return e && navview::Elsewhere(e->system, Mem<u32>(exe::PlayerSystem)) ? nullptr : e;
}

void Install()
{
    if (!exe::PlayerSystem.ok())
        return Log("waypoints: the player's system cannot be read - one in another system may count as reached");
    hk::TakeCall(exe::WaypointNearCall, exe::GetWaypoint, reinterpret_cast<void*>(EntryHere), "a waypoint in another system is not reached");
    hk::TakeCall(exe::WaypointNextCall, exe::GetWaypoint, reinterpret_cast<void*>(EntryHere), "a waypoint in another system is not targeted");
}
} // namespace waypointhook
