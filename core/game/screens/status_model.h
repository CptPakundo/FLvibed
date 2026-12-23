// FLvibed - the STATUS page's model (the game's NN_PlayerInfo window; the HUD 2 page framework, audit 70b F4b, moved from
// modules\hud\src\nnpage.cpp): the pilot's numbers and the reputation list as plain values. The window stays on the screen:
// the focused faction's card is the game's own, shown through the page's hole. Filled by status_screen.cpp; drawn by
// modules\hud\src\pages\dealers\status_view.cpp. Nothing here calls the game.
#pragma once
#include "common.h"
#include "screen_rules.h"
#include "status_rules.h"

#include <algorithm>
#include <string>
#include <vector>

namespace statusscreen
{
constexpr int kStats = 13; // the window's rows: PlayerInfoHeading0..12, PlayerInfoStat0..12

// The page's clicks (it has no action of the game's: its card follows the focus, status_screen.cpp Follow).
enum Hit
{
    kHitRow = 100, // a click on a faction's row (arg: its index in the shown list): the focus
    kHitFilter,    // SHOW <the next filter>: as the pad's X
};

// One faction of the window's list: its reputation id, its place in the window's list (the card's index), the standing.
struct Rep
{
    u32 id = 0;
    int index = 0;
    float v = 0;
    std::wstring name;
};

// What outlives an open, as the page's statics always did: the filter, the sort, the list's focus and window, the headings.
// One of these (status_screen.cpp's); each model holds its copy for the view.
struct Focus
{
    statusrules::Filter filter = statusrules::All;
    bool byName = false;
    screens::List list;              // over `shown`; its rows the view's (its room), its count 0 on every open
    std::wstring head[kStats];       // the window's headings without their colons
};

struct Model
{
    mutable Focus focus;             // status_screen.cpp's one Focus, copied in right before the view (Prepare); the list's room the view's (taken back: Drawn)
    // read every 0.5 s, at once on the open (the runtime's Read)
    std::vector<Rep> reps, shown;    // the window's factions that have a name; those the filter passes, sorted
    std::wstring stat[kStats];       // the window's numbers (the game writes them under the card too: read hidden then)
    u32 root = 0;                    // the window
    u32 readDue = 0;                 // when they are read next (GetTickCount; 0 at once)
    // the card: the game's own, the focused faction's (Follow)
    bool card = false;               // a card was shown since the open
    int cardShown = -1;              // whose (Rep::index)
    std::wstring cardName;
    u32 stepAt = 0, cardAt = 0;      // the focus's last step, the card's last show (GetTickCount | 1; 0 never): a walk's card waits
};

// The window-free STATUS (HUD 2's docked page): what the window would show, read from the
// server's own answer (status_screen.h PilotNow) by the window's own function (NnPlayerInfo::OnPlayerStats 0x4A8820, run on a
// stand-in: its numbers' words, the kill split, the factions kept and their order). The window's heading ids, in its rows' order, and whether a
// gap stands before a row (Create's heading table, 0x4A7E5A: 1 a gap; decomp nn_player_info.cpp:76)
constexpr u32 kPilotHeads[kStats] = {0x61D, 0x61E, 0x61F, 0x64B, 0x641, 0x646, 0x647, 0x648, 0x649, 0x64A, 0x64C, 0x64D, 0x64E};
constexpr bool kPilotGap[kStats] = {false, false, false, true, false, false, false, false, false, true, false, false, false};
constexpr int kPilotNext = 2; // the next level's row (the window hides it on a server: windows.md "STATUS")
struct Pilot
{
    u32 seq = 0;                  // the answer's (0 none yet)
    std::wstring head[kStats];    // the headings as the game's strings say them
    std::wstring stat[kStats];    // the numbers in the window's words
    std::vector<Rep> reps;        // the factions the window keeps, in its order (Rep::index: the place in that order)
};

// The factions the focus's filter passes, in its sort's order (stable: the window's order among equals), the focus's list
// fitted to them. Pure: status_screen.cpp ShowReps runs it on its one Focus, the bench's press (tools\bench\plugins\
// hud2_press.cpp) on the Focus a scene recorded; tests\unit\bench_press_test.cpp holds it.
inline void ShowRepsOf(Model& m, Focus& f)
{
    m.shown.clear();
    for (const Rep& r : m.reps)
        if (statusrules::Passes(f.filter, r.v))
            m.shown.push_back(r);
    const bool byName = f.byName;
    std::stable_sort(m.shown.begin(), m.shown.end(), [byName](const Rep& a, const Rep& b) { return byName ? a.name < b.name : a.v < b.v; });
    f.list.count = static_cast<int>(m.shown.size());
    f.list.Fit();
}
} // namespace statusscreen
