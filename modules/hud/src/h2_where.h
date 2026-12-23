// Where a part of HUD 2's stands now, by the name it has in the tutorial's words (core\ui\hudspot.h; core\game\screens\tutorial_model.h kParts):
// in flight out of the last frame drawn, on a base by its page's own places. views::hud PartAt.
#pragma once
#include "ui/hudspot.h"

namespace h2where
{
// False: HUD 2 has no such part where the player is
bool PartAt(const char* part, hudspot::Spot& out);
} // namespace h2where
