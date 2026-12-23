// The door's rules, pure: which interface a frame selects (Want, Decide), whether a load still runs (Loading) and what a load frame shows
// (Choose). core\ui\hud_door.cpp keeps the state and makes the calls into HUD 2; tests\unit\hud_door_rules_test.cpp holds each rule against the
// code the door ran before. Nothing here reaches HUD 2 (the door's uses, HUD2_DOOR_USES in tools\test\module_lint.py, stay in hud_door.cpp).
#pragma once

namespace doorrules
{
// HUD 2 is wanted: the HUD module runs (`present`), it registered its Enter, and hud_style is not 0.
inline bool Want(bool present, bool hasEnter, int style) { return present && hasEnter && style != 0; }

// The decision, once a frame (values as the door's counters read them).
enum class Step : int
{
    Stay = 0,  // nothing changes
    Enter = 1, // HUD 2 enters: wanted, not entered, no load running (a switch during a load is HUD 2's after the load)
    Leave = 2, // HUD 2 leaves: entered and no longer wanted, at once, a load or not
};
inline Step Decide(bool want, bool entered, bool loading)
{
    if (want && !entered && !loading)
        return Step::Enter;
    if (!want && entered)
        return Step::Leave;
    return Step::Stay;
}

// A load still runs: a load frame (`loadAt`, GetTickCount; 0 none yet) within the last second of `now`. A load's frames came every few tens
// of ms; a gap of a whole second is no load's. Unsigned: right across the tick counter's wrap.
inline bool Loading(unsigned long loadAt, unsigned long now) { return loadAt && now - loadAt < 1000; }

// One load's state, cleared when the load is over (the door's Frame, when Loading is false).
struct LoadState
{
    bool gameSeen = false; // the game's own loading screen showed in this load
    bool hud2Drew = false; // HUD 2 drew the previous load frame
};
// What one load frame does.
struct LoadFrame
{
    bool draw = false;     // HUD 2's loading screen (else the game's own)
    bool refused = false;  // HUD 2 is selected but the game's screen already showed in this load: the game's stays
    bool callHud2 = false; // call HUD 2's LoadDraw(draw): while it draws, and once more to give its screen back
};
// A load frame: HUD 2 draws while it is selected (`entered` and hud_style not 0) until the game's screen showed once; from then the load is
// the game's to its end (no HUD 2 frame after a game frame in the same load). `hasLoadDraw`: HUD 2 registered its LoadDraw. Updates `st`.
inline LoadFrame Choose(LoadState& st, bool entered, int style, bool hasLoadDraw)
{
    LoadFrame f;
    const bool hud2 = entered && style != 0;
    f.refused = hud2 && st.gameSeen;
    st.gameSeen |= !hud2;
    f.draw = hud2 && !st.gameSeen;
    f.callHud2 = hasLoadDraw && (f.draw || st.hud2Drew);
    st.hud2Drew = f.draw;
    return f;
}
} // namespace doorrules
