// FLvibed - the compare block's read (moved from modules\hud\src\nnpage_kit.h ReadCompare in audit 70b F3a, unchanged; that
// name stays there and calls this): what the pages show of an item against what the ship carries, from the game's data
// (gamedata Equip / Against, the tagged item, equip_rules' words). Drawn by modules\hud\src\pages\page_kit.h DrawCompare.
#pragma once
#include "compare_model.h"

namespace screens
{
// Item `arch` against the ship: `mounted` = the item sits on the ship (it compares only with the tagged one). `ok` false
// when the item has no numbers. `with` (not 0): against that item, the one on the hardpoint the player chose for it;
// kAgainstNothing: a place with nothing on it (a free hardpoint, the hold): the numbers alone.
constexpr u32 kAgainstNothing = 0xFFFFFFFFu;
CompareBlock ReadCompare(u32 arch, bool mounted, u32 with = 0);
} // namespace screens
