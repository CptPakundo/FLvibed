// FLvibed - the multiplayer server list's servers, all of them: the game's window (mpsession_screen.h) holds only the rows in view. Read from the
// game's own records, filtered and sorted by the game's own function with the window's filter and order; a server is picked by bringing it into
// the window's view with its scroll bar and pressing its row there, so what is connected to is always the game's own selection.
// Fields: docs\game\multiplayer.md "The server list's records".
#pragma once
#include "common.h"

#include <string>
#include <vector>

namespace mpservers
{
enum Column : int // the window's, in its order
{
    kName = 0,
    kAddress,
    kVisited,
    kPing,
    kPlayers,
    kVersion,
    kLan,
    kOptions,
    kColumns
};
struct Server
{
    u32 id = 0; // the server's own, as the window tells them apart
    std::wstring name, address, about;
    int ping = -2; // ms; -1 no answer for a while, -2 not answered yet
    int players = 0, most = 0;
    u32 version = 0;    // major, minor in its two high bytes
    bool ours = false;  // this game's version: the game's window takes no pick of another (a plugin's may)
    bool visited = false, lan = false, locked = false, pvp = false;
    bool closed = false; // it makes no new accounts
};
struct List
{
    std::vector<Server> servers; // as the window's filter and order have them
    int held = 0;                // with those its filter leaves out
    int column = kVisited;
    bool up = true; // the column's least first
    bool picked = false;
    u32 pick = 0; // the window's selected server
};
// What the window's filter hides
struct Filter
{
    bool ping = false, unvisited = false, version = false, locked = false, internet = false;
    int most = 1000; // ms, the highest ping `ping` lets stand
};

// False: not that window, or a record of it cannot be read. Kept between two changes of the list and read again a few times a second
bool Read(List& l, u32 root);
u32 StatusControl(u32 root);     // the window's own line about the list server: its control (infobody::ReadText)
bool Sort(u32 root, int column); // a click on the column's head: again turns it round
bool ReadFilter(Filter& f, u32 root);
bool SetFilter(const Filter& f, u32 root); // as the filter box's OK writes it, the list made anew
// One step towards `id` being the window's selection; true: it is. Called each frame until then
bool Pick(u32 root, u32 id);
// TEST ONLY: `n` records of our own in the game's empty list, in the game's own memory, none of which the game would connect to
std::string Plant(int n);
} // namespace mpservers
