// A lane ride's early end: whether the game itself reported a trade lane disruption (maneuver result code 1) at any time
// during the ride, not only as its latest result (code 4 came every frame for 1.1 s after a formation was lost, audit
// 171_bundle6). Facts in, verdict out - no game call, no statics - so tests\unit\lane_end_test.cpp runs the same code as the game.
// The facts are HostManeuverResult's (aphost.h) at the ride's start and at its end; the caller is autopilot_travel.cpp.
// No system headers here (core\pre.h / common.h have them).
#pragma once
#include "common.h"

namespace laneend
{
constexpr u32 kNoListener = 0xFFFFFFFFu; // HostManeuverResult's sequence when the listener is not in

struct Facts
{
    u32 seqStart = kNoListener; // the result sequence when the ride began
    u32 disruptedStart = 0;     // the count of code-1 results when the ride began
    u32 seqEnd = kNoListener;   // the same at the early end
    u32 disruptedEnd = 0;
    int codeEnd = -1;           // the latest result's code at the early end
};

// The game reported code 1 during this ride (else the caller keeps its own guess, unchanged).
inline bool GameSaysDisrupted(const Facts& f)
{
    return f.seqStart != kNoListener && f.seqEnd != kNoListener && f.disruptedEnd != f.disruptedStart;
}

// The code to log: the latest result during this ride, -1 when none came or no listener is in.
inline int LoggedCode(const Facts& f)
{
    return f.seqStart != kNoListener && f.seqEnd != kNoListener && f.seqEnd != f.seqStart ? f.codeEnd : -1;
}
} // namespace laneend
