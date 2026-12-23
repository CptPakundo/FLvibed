// FLvibed - the silent engine's hold, its counting (TEST ONLY; core\host\engine.cpp runs it): pure, header only, no variable.
// The bench holds the engine between frames and asks for steps; the engine rests at its hold before each run of the game's frame
// timer while it is held with no step left. Unit test tests\unit\engine_hold_test.cpp.
//
// Why a target (E1's verifier, finding F1, audit 332_): the engine tells the bench "at rest" (its idle event) each time it comes to
// rest, and a step the bench sent while the engine still ran unheld (the first step after `engine hold`, or after a load) could see
// the arrival that came before its own frames ran. So a step's reply names the `stepped` count at which every step asked so far has
// ended (Target), and the bench's step ends only on a rest whose `stepped` has reached it (Done): an early or stale wake is no
// longer an end. A read is whole (Whole) only at rest with no step left; the report starts only then.
#pragma once

namespace enginehold
{
struct Hold
{
    bool hold = false;        // the bench holds the engine (`engine hold` until `engine run`)
    bool atRest = false;      // the main thread rests at the hold now
    bool stepRunning = false; // the frame running now was a step (counted in `stepped` when it ends)
    int steps = 0;            // frames the bench allowed and the engine has not begun yet
    unsigned frames = 0;      // runs of the frame timer
    unsigned stepped = 0;     // stepped frames that have ended

    // The frame timer is about to run (the frame before has ended): true = rest now (held, no step left).
    bool Arrive()
    {
        if (stepRunning)
            stepRunning = false, ++stepped;
        ++frames;
        return Resting();
    }
    bool Resting() const { return hold && steps == 0; }
    // The rest is over (a step came or the bench let go): the next frame begins, a step if one was asked.
    void Leave()
    {
        atRest = false;
        if (hold && steps > 0)
            --steps, stepRunning = true;
    }
    void OnHold() { hold = true, steps = 0; }
    void OnRun() { hold = false, steps = 0; }
    // `engine step n`: refused (false) unless held and 1..100000
    bool OnStep(int n)
    {
        if (!hold || n < 1 || n > 100000)
            return false;
        steps += n;
        return true;
    }
    // the `stepped` count at which every step asked so far has ended
    unsigned Target() const { return stepped + static_cast<unsigned>(steps) + (stepRunning ? 1u : 0u); }
    // a read made now sees whole frames only
    bool Whole() const { return atRest && steps == 0; }
    // a step whose reply named `target` has ended: the engine rests with every frame of it run
    bool Done(unsigned target) const { return Whole() && stepped >= target; }
};
} // namespace enginehold
