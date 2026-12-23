// FLvibed - the LOG page's and the death page's models (the game's NeuroNetStoryStar window; the HUD 2 page framework, audit
// 70b F4a, moved from modules\hud\src\nnpage.cpp): what the pages draw round the game's journal, as plain values. The journal's
// text is the game's own, shown through a hole in the page; its two tabs and its scroll bar are the window's. Filled by
// mlog_screen.cpp; drawn by modules\hud\src\pages\neuronet\mlog_view.cpp and death_view.cpp. Nothing here calls the game.
#pragma once
#include "common.h"
#include "places_model.h"

#include <string>
#include <vector>

namespace mlogscreen
{
// LOG's actions (mlog_screen.cpp's table: the window's own tab buttons, the NeuroNet's map tab).
enum Action
{
    kActTab = 1,   // a tab: arg 1 MISSION (MissionButton), 0 JOURNAL (LogButton)
    kActShowOnMap, // SHOW ON MAP (the game's own map tab command)
};

struct Model
{
    // read in the frame's update (the runtime's Read)
    std::wstring objective;             // the current step's text as the game formats it, "" none
    std::vector<screens::Place> places; // what the player has found in this system, nearest first (none docked)
    u32 placesDue = 0;                  // when the places are read next (GetTickCount; 0 at once)
    // read at the view's moment (the runtime's Prepare), as the page read them while it drew
    bool mission = false; // the window's tab: MISSION, else JOURNAL
    float timer = 0;      // the mission's timer (seconds), 0 none
    screens::Here here;
    std::wstring ship;    // the ship's name
    int journal = 0;      // the journal's scroll bar's position (the bar's own unit, rounded; 0 with no bar): the test verb `page` prints it as first=
};

// One of the death screen's three buttons (the game's own, where the game put them): its box on the screen and its word.
struct DeathButton
{
    bool ok = false;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    std::wstring word;
};
// The journal with no window (HUD 2's docked LOG page): what the window's
// RebuildHistoryText 0x4BC2A0 would write, entry by entry, for one tab. `head`: the word the game puts before an entry with no ':'
// of its own ("OBJECTIVE:\n", "PERSONAL ENTRY:\n", death's first "MISSION FAILED"-like 987), "" none; `current`: the window's
// highlight style 0x3D0A (the current objective, or a death entry, mad-lib 0x723); `death`: that entry is a death's
struct Entry
{
    std::wstring head, text;
    bool current = false, death = false;
    bool objective = false; // (the highlight test's own hit: the current objective, not a death's entry)
    uintptr_t fs = 0;       // its FmtStr in the journal (JournalNow's, good for that frame)
};
constexpr int kTabLog = 0, kTabMission = 1; // (the window's +0x37C: 0 LOG, 1 MISSION)
// The force mode's buttons (NeuroNetStoryStar::Create 0x4BB810 builds them, SetProperty 0x4BC110 runs them): single player LOAD
// AUTOSAVE (ids 0x652), LOAD GAME (0x653), MAIN MENU (0x655); multiplayer RESPAWN (0x751), NEW PLAYER (0x5CE), NEW SERVER (0x5CF),
// MAIN MENU
enum DeathKey : int
{
    kDeathAutosave,
    kDeathLoadGame,
    kDeathMainMenu,
    kDeathRespawn,
    kDeathNewPlayer,
    kDeathNewServer,
};
struct Journal
{
    int tab = kTabMission;
    std::vector<Entry> entries; // newest first, as the window lists them
    std::wstring empty;         // the window's word with no entry at all (1039), "" when there are some
};
struct DeathModel
{
    DeathButton buttons[3]; // LOAD AUTOSAVE, MAIN MENU, LOAD GAME
    float mouseX = 0, mouseY = 0;
};
} // namespace mlogscreen
