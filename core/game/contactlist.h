// FLvibed - THE GAME'S OWN CONTACT LIST, read: its rows in its order, which NEXT / PREVIOUS TARGET walk (docs\game\ui.md). Every list of
// targets of ours stands in it, whatever a mod made of its sort or its pace (the maintainer, 23 Dec 2026, OW 2821: "Like the currently
// installed game acts"): HUD 2's target list and the pad's picker. The game builds it in its draw; hidden it does not draw, and Step has it
// go on (modules\hud\src\hudvis.cpp hides it and asks). The one owner of that window's fields.
#pragma once
#include "common.h"

#include <algorithm>
#include <vector>

namespace contactlist
{
// Its rows built while it does not draw, as often as its draw does, through `filter` (0 important, 1 ships, 2 solars, 3 loot, 4 all: its
// own five) - so the keys walk what is seen. The filter it had is the player's: Release puts it back, once the game draws it again
void Step(int filter);
void Release();
// its rows' object ids from its top; none where there is no such list (out of space)
void Rows(std::vector<u32>& ids);
// Where an object stands among ours: its row there; one that list lacks after all of its rows, by `after`, so that those stand still
// among themselves
inline uint64_t Place(const std::vector<u32>& order, u32 id, u32 after)
{
    const auto at = std::find(order.begin(), order.end(), id);
    return at != order.end() ? static_cast<uint64_t>(at - order.begin()) : uint64_t{1} << 32 | after;
}
} // namespace contactlist
