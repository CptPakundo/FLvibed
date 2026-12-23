// FLvibed - the game's own difficulty: the one option DIFFICULTY_SCALE (PerfOptions.ini, the Options screen's slider), by which the
// single-player server multiplies the damage the player's ship takes; nothing else reads it. FLvibed keeps no setting of its own:
// the game sends the option at its login and the Options screen at a change, and the server then holds it (docs\game\missions.md
// "The difficulty"). Measured 19 Dec 2026, HD Edition: the main menu, a load from it, quitting to it and a load again, a load from
// inside a game, a new game. The original 1.1: the main menu and a load from it, nothing more. Read in the code alone, on neither
// measured: the reload after a death, the way back from multiplayer. What was missing is a call that sets it from a menu of ours.
// Unit test tests\unit\difficulty_test.cpp (the levels).
#pragma once
#include <cmath>

namespace difficulty
{
// The Options slider's four stops (IDS 1794-1797), value = stop / 2 (0x4B1660).
enum Level : int
{
    GodMode = 0,
    Easy,
    Average,
    Hard,
    kLevels
};
inline float ScaleOf(int level) { return level >= 0 && level < kLevels ? level * 0.5f : -1.0f; }
// The stop a scale stands at, as the Options screen shows it; -1: none of the four (a hand-written file).
inline int LevelOf(float scale)
{
    for (int l = 0; l < kLevels; ++l)
        if (std::fabs(scale - ScaleOf(l)) < 0.005f) // (the file keeps two decimals)
            return l;
    return -1;
}

// The scale the player has chosen (the game's applied value); -1 unknown.
float Chosen();
// The player picks a level (a New Game menu): the game's own option set and written as its Options screen does, and the game's own
// request sent if its single-player server is up; else its login sends it. False, nothing changed, with *why set: multiplayer, a
// level that is none, or a game this FLvibed does not know.
bool Choose(int level, const char** why);

// The request alone, without the option (the `godmode` verb's 0). The scale sent, else -1 with *why set: never in multiplayer.
float Send(float scale, const char** why);
// The scale the single-player server holds for the player now (a request arrives a frame or so later); -1 unknown.
float Held();
} // namespace difficulty
