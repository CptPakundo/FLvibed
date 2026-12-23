// The nav map's destinations: what the player has found in the system he flies in and can go to, nearest first. One reading for the pad's walk
// over the map (modules\controller\src\impl\padmap.cpp) and the map page's list (modules\hud\src\h2_dockmap.cpp).
#pragma once
#include "common.h"

#include <string>
#include <vector>

namespace navdests
{
struct Dest
{
    u32 id = 0, system = 0;
    std::wstring name;
    const wchar_t* kind = L"";     // BASE / PLANET / GATE / HOLE / STATION
    float dist = 0, pos[3] = {};
};
// From the game's object registry (space::Contacts): bases and planets with a dock, stations, gates and holes, kMost at most; none docked
constexpr int kMost = 40;
void Read(std::vector<Dest>& out);
// The one the pad's walk over the map or a press on the page's list went to last (its id), 0 none: both go on from it
inline u32 chosen = 0;
} // namespace navdests
