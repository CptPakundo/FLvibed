// A shown time left (HUD 2's maneuver chip: lane ride, dock, goto): the model's estimate, read each refresh, turned into
// a countdown that runs down with the clock and follows the model without jitter. It never rises while the plan stays
// the same (a new target, maneuver or ride starts afresh); a model that stays well above it for a second (the ship
// stopped or turned away) is a new plan too. Pure (no game): tests\unit\countdown_test.cpp.
#pragma once

#include <algorithm>
#include <cstdint>

namespace eta
{
struct Countdown
{
    float shown = -1;  // seconds shown, -1 nothing
    double at = 0;     // when `shown` was set
    uint64_t plan = 0; // what it counts to
    double over = 0;   // how long the model has stayed well above the countdown

    // `raw`: the model's seconds left now (< 0 unknown: nothing shown); `now`: seconds (any clock).
    float Update(uint64_t key, float raw, double now)
    {
        constexpr float kFollow = 0.5f; // s: the time constant toward the model
        constexpr float kAbove = 1.0f;  // s: a model well above the countdown this long = a new plan
        if (raw < 0)
        {
            shown = -1, plan = 0, over = 0;
            return -1;
        }
        const double dt = now - at;
        if (key != plan || shown < 0 || dt < 0 || dt > 1.0)
        {
            plan = key, at = now, over = 0;
            return shown = raw;
        }
        const float expected = std::max(0.0f, shown - static_cast<float>(dt));
        over = raw > expected + std::max(2.0f, 0.2f * raw) ? over + dt : 0;
        if (over >= kAbove)
        {
            at = now, over = 0;
            return shown = raw;
        }
        float next = expected + (raw - expected) * std::min(1.0f, static_cast<float>(dt) / kFollow);
        next = std::min(next, shown); // never up
        at = now;
        return shown = std::max(0.0f, next);
    }
};

// The chip's words in place of the countdown while the dock waits in the game's queue (hudinfo::Docking state 2: the
// server's DockReply 3, the game's own line `waiting_to_dock` "DOCK IN USE - ENTERING QUEUE", docs\game\flight.md "Dock
// replies"): QUEUED, the owner's word (28 Nov 2026, docs\OWNER_WORDS.md: "Merge, say QUEUED."; the chip's line above
// already names the dock, and the 18 Nov "DOCK IN USE - QUEUED" ran past the nav's cap at 1024x768, 130 %). Every dock
// kind - a base, a lane ring, a gate's or hole's approach: the reply is the dock's (kind 0) for each - while its
// maneuver (`kind` HUD 2's: 2 dock, 5 a gate's / hole's approach) runs; the jump itself and a goto never queue. Null: the
// countdown as usual. `waitKnown`: the wait is known (hudinfo::QueueWait: the terminal's holder is one NPC flying in, its
// release estimated by a kind proven on a recorded leg, dockq::Proven, its entry seen apart from any formation,
// dockq::FormationMemory; GitHub 96, the owner's word of 28 Nov 2026 "Yes, build it" for "a countdown only when the bay
// holder is a normal NPC flying in; QUEUED otherwise"): no words, the countdown counts the wait and our own leg after it
// as one (QueuedLeft). Otherwise (a convoy, a launch or moor, a moving target, a read that failed, only the time-out's
// bound) the words: the countdown is dropped and starts afresh after the wait.
inline const wchar_t* QueuedWords(int kind, int dockState, bool waitKnown = false)
{
    return (kind == 2 || kind == 5) && dockState == 2 && !waitKnown ? L"QUEUED" : nullptr;
}
// The countdown's model while queued with the wait known: the wait, then our own leg from where the ship holds (arrival::Eta
// counts it from the request's state, granted now); -1 when either is unknown.
inline float QueuedLeft(float own, float wait) { return own >= 0 && wait >= 0 ? own + wait : -1; }
} // namespace eta
