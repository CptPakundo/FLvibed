#pragma once
// hud_hidden's rule (core\ui\hud_rows.h; the maintainer, OW 501, OW 2243 "All but subtitles", OW 2257-2258): when the whole HUD is held hidden,
// what goes with it, and what the game's option table holds before, during and after. Pure: tests\unit\hudoff_test.cpp feeds it; its one
// user is core\game\hudhold.cpp.
//
// The table: the game's options 9 (NEURONET), 10 (HUD), 14 (DRAW MOUSE) and 22 (DRAW SCROLL BAR CONTROLS), the four HD Edition's HUDless
// writes (docs\game\ui.md "The option table and HD Edition's HUDless"). The game fills the table anew from constants at each start and no code
// that saves it was found (same place), so a held 0 lasts only while the process does.

namespace hudhide
{
inline constexpr int kOptions[] = {9, 10, 14, 22};
inline constexpr int kCount = 4;

struct In
{
    bool setting = false;     // hud_hidden on
    bool flightView = false;  // free flight: in space with no pause, box, text window or modal menu over it, not in a scene
    bool noWindow = false;    // the game's window manager was read: no NeuroNet window is open or on its way
    bool tableKnown = false;  // the option table resolved (exe::GameOptions)
    bool pauseKnown = false;  // the game's paused test resolved (exe::GamePaused)
    bool paused = false;      // the game is paused (the pause menu)
    bool optionsOpen = false; // FLvibed's options page is open
};

// Held only where nothing but the flight is on screen, and fails closed: anything unknown shows the HUD. The pause menu, Options and every
// NeuroNet window open over the HUD shown (the way back), and the hold resumes when they close.
constexpr bool Hold(const In& i)
{
    return i.setting && i.flightView && i.noWindow && i.tableKnown && i.pauseKnown && !i.paused && !i.optionsOpen;
}

// The chat window goes with the HUD, but for the player typing into it.
constexpr bool HidesChat(bool held, bool typing) { return held && !typing; }
// The game's option leaves out the HUD but for one thing: the target's picture, which its panel draws in a view of its own (exe::TargetViewDraw). So
// the panel itself goes.
constexpr bool HidesTarget(bool held) { return held; }
// The comm window (the speaker's picture) goes with the HUD unless the subtitles hold it beside their line: with Subtitles off nothing is left.
constexpr bool HidesComm(bool held, bool subtitlesHold) { return held && !subtitlesHold; }

// What the frame does to the table: Begin reads what is there and writes 0, Keep writes 0 again (HUDless's key or anything else may
// have written between frames), End writes back exactly what Begin found (a 0 found stays 0: HUDless had hidden it, and its own key
// brings it back), None touches nothing.
enum class Act
{
    None,
    Begin,
    Keep,
    End
};
constexpr Act Step(bool held, bool hold) { return hold ? (held ? Act::Keep : Act::Begin) : (held ? Act::End : Act::None); }

struct Found
{
    int v[kCount] = {};
};

// The act on the table through read(option) -> int and write(option, value). Returns whether the table is held after it.
template <class Read, class Write>
bool Apply(Act a, Found& found, Read read, Write write)
{
    if (a == Act::Begin)
        for (int i = 0; i < kCount; ++i)
            found.v[i] = read(kOptions[i]);
    if (a == Act::Begin || a == Act::Keep)
        for (int i = 0; i < kCount; ++i)
            write(kOptions[i], 0);
    if (a == Act::End)
        for (int i = 0; i < kCount; ++i)
            write(kOptions[i], found.v[i]);
    return a == Act::Begin || a == Act::Keep;
}
} // namespace hudhide
