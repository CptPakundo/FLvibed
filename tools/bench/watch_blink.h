// The watcher's blink rule (`flbench watch`, watch.cpp T1 / T2): pure, header only. Unit test tests\unit\engine_hold_test.cpp
// (watch_blink).
//
// A control that shows and hides on its own beat through a transition is the game's blink, not a transient: the classic HUD's
// RADIATION alert in the badlands drew 42 frames, hid 42, and again, all through the fight (audit 338_ part 2, the engine's
// classic walk: 9 T2 findings a scene, one a blink). Whether a settled end catches it on or off is the blink's phase, so the
// runs a transition flags for one control are a blink when there are at least kBlinkRuns of them, each as long as the first
// (within a frame) and each starting one period after the one before (within a frame), with frames off between. Anything less
// regular stays a finding.
#pragma once

#include <cstddef>
#include <vector>

namespace benchblink
{
constexpr size_t kBlinkRuns = 3;

struct Run
{
    size_t first, last; // frames, inclusive
};

inline bool IsBlink(const std::vector<Run>& runs)
{
    if (runs.size() < kBlinkRuns)
        return false;
    auto near = [](size_t a, size_t b) { return a > b ? a - b <= 1 : b - a <= 1; };
    const size_t len = runs[0].last - runs[0].first + 1;
    const size_t period = runs[1].first - runs[0].first;
    if (runs[1].first <= runs[0].last + 1) // (no frame off between: one run, not a beat)
        return false;
    for (size_t i = 0; i < runs.size(); ++i)
    {
        if (runs[i].last < runs[i].first || !near(runs[i].last - runs[i].first + 1, len))
            return false;
        if (i && (runs[i].first <= runs[i - 1].last + 1 || !near(runs[i].first - runs[i - 1].first, period)))
            return false;
    }
    return true;
}
} // namespace benchblink
