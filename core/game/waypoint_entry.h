// One entry of the player's waypoint list as the game keeps it (exe::Waypoints; docs\game\flight.md "Waypoints").
#pragma once
#include "common.h"

namespace space
{
struct WaypointEntry // 24 bytes
{
    float pos[3];
    u32 system, object, seq;
};
static_assert(sizeof(WaypointEntry) == 24, "waypoint list entry");
} // namespace space
