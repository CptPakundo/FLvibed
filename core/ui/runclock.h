// FLvibed - the speedrun clock's hand-over to HUD 2: the Speedrun module (modules\speedrun\src\runtimer.cpp, which owns the run,
// its splits and the player's bests) posts what its timer says each frame; HUD 2 reads it into its model (modules\hud\src\
// h2_gamefin.cpp) and draws it as the Neural Net panel's foot row (h2\h2_edges_goal.cpp). `core`: HUD 2's renderer draws it,
// so the module's own timer stands down (set by the HUD module each flight frame, as core\ui\talk.h's; DEFAULT OFF).
// One instance in the logic (core_all.h includes every core\ui header at global scope: `inline` is one object).
#pragma once
#include <string>

namespace runclock
{
struct Box
{
    bool core = false;     // HUD 2's renderer draws the clock this frame
    bool on = false;       // a run is on and its timer is shown (the player's setting)
    unsigned ms = 0;       // the run's time
    std::wstring split;    // the next checkpoint's name
    bool hasDelta = false; // a difference to show: the last split's against its best for its seconds, else the running one once behind
    int deltaMs = 0;       // (+ slower)
};
inline Box box;
} // namespace runclock
