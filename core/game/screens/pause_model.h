// FLvibed - the pause menu's model (NN_Pause as a page of the HUD 2 page framework, audit 176_ U1): what the window holds
// and what the game's rules say about it now, as a plain value. The game's window stays where it is and does the work: its
// look is the skin's plate over it (core\ui\winplates.cpp family "pause", modules\hud\src\uiskin.cpp), its buttons stay
// built and hit-testable, and every choice is its own button (core\game\screens\pause_screen.cpp), so the game's handler
// PauseMessage 0x4A7130 -> 0x4A7210 runs every check it makes (in multiplayer code 6 runs 0x564B10(2) before 0xC5 there).
// Filled by pause_screen.cpp; nothing here calls the game.
#pragma once
#include "common.h"
#include "pause_rules.h"

#include <string>

namespace pausescreen
{
struct Model
{
    u32 root = 0;
    // The window's own slots (+0x338 boxes, +0x360 codes, +0x34C texts), in its order; n the built ones (box non-zero)
    int n = 0;
    int code[pauserules::kSlots] = {};
    u32 box[pauserules::kSlots] = {};
    std::wstring word[pauserules::kSlots]; // the button's own words (PauseButtonText%d)
    // The context the game decides by, read at the same time
    bool singlePlayer = true, docked = false, scriptsIdle = false;
    bool saveAllowed = false; // pauserules::SaveAllowed of the three
    bool asBuilt = false;     // the window's codes equal pauserules::ContextCodes for the context now
};
} // namespace pausescreen
