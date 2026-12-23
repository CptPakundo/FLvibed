// FLvibed - a waypoint in another system is neither reached nor targeted (core\game\navview_rules.h Elsewhere; docs\game\flight.md "Waypoint arrival distances").
#pragma once

namespace waypointhook
{
// At the first frame, every plugin loaded: a call another mod has taken by then (HD Edition's FLSharp cures the first) stays its own.
void Install();
} // namespace waypointhook
