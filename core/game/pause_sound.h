// FLvibed - the sounds under the NeuroNet pause (core\host\input.cpp): the game's own pause stops every sound that plays and goes on with them
// when it ends (0x42D6F0: 0x428550, 0x428580), a voice mid-word too; the NeuroNet pause holds the world alone, so it asks for the same here.
// Which of the two to do this frame; the game's own pause may begin and end inside it (a menu over the window). Pure; unit test
// tests\unit\gameclock_test.cpp.
#pragma once

namespace pausesound
{
enum Act : int
{
    kNothing = 0,
    kPause,
    kResume
};
struct Hold
{
    bool held = false; // the sounds stand by this pause
    bool game = false; // the game's own pause held them in the last frame
};
// Once a frame: `hold` the NeuroNet pause holds the world, `game` the game's own pause runs.
inline Act Step(Hold& h, bool hold, bool game)
{
    const bool was = h.held, ended = h.game && !game; // (its end sets every sound going, ours too)
    h.held = hold, h.game = game;
    if (game) // (all of them stand by the game's own, which sets them going when it ends)
        return kNothing;
    return hold ? (!was || ended ? kPause : kNothing) : was && !ended ? kResume : kNothing;
}
} // namespace pausesound
