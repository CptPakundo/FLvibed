// FLvibed - the game fixes that belong to no feature: core\host\fixes.cpp.
#pragma once

namespace fixes
{
void Install(); // at the start: the LAN list, and the message pump (`pump_no_block`)
// At the first frame, every plugin loaded: the original 1.1's faults that HD Edition 0.8 cures by a plugin of its own. Each looks at the
// game's code as it stands now and leaves what another mod has taken.
void AllLoaded();
} // namespace fixes
