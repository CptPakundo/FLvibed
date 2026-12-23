// FLvibed - the multiplayer character select's characters: all of them, in the order the game's window has them (its column, its way round), from
// the store that window reads (savelist.h); one is picked by pressing its row in that window, so what is loaded or deleted is always the game's
// own selection. Fields: docs\game\multiplayer.md "The multiplayer character select, its fields".
#pragma once
#include "common.h"

#include <string>
#include <vector>

namespace mpchars
{
enum Column : int // the window's, in its order
{
    kName = 0,
    kRank,
    kMoney,
    kShip,
    kSystem,
    kColumns
};
struct Character
{
    std::string id; // its CHARACTER_ID
    std::wstring name, ship, system;
    u32 rank = 0, money = 0;
};
struct List
{
    std::vector<Character> all;
    int column = 0;
    bool up = true;
    std::string pick; // the window's own selection; "" none
};
bool Read(List& l, u32 root); // false: not that window
bool Sort(u32 root, int column); // as a press on its head
// The window's selection on this one; true once it is. One out of its view is brought into it first
bool Pick(u32 root, const std::string& id);
} // namespace mpchars
