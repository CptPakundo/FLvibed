// FLvibed - the front end's main menu and load screen (character select) as pages of the HUD 2 page framework (audit 176_ U3): what
// each window holds and what the game's rules say about it now, as plain values. The game's windows stay where they are and do the
// work: their look is the skin's (core\ui\winplates.cpp families "mainmenu" and "loadfront", modules\hud\src\uiskin.cpp; the main
// menu's CONTINUE: modules\hud\src\skinmenu.cpp; the rows that fit their panel: skinlists.cpp), their controls stay built and
// hit-testable, and every choice is their own (core\game\screens\front_screen.cpp). Filled by front_screen.cpp; nothing here calls
// the game.
#pragma once
#include "common.h"
#include "front_rules.h"

#include <string>

namespace frontscreen
{
struct MainModel
{
    u32 root = 0;                                  // the main menu (the buttons' parent)
    frontrules::MainState state;
    u32 button[frontrules::kMainButtons] = {};     // the shown button of each id (0: none shown)
};

struct LoadModel
{
    u32 root = 0;                                  // the load screen
    u32 list = 0;                                  // +0xD8, the names list (CharSelDesc)
    frontrules::LoadState state;
    u32 button[frontrules::kLoadButtons] = {};     // LoadCharacter (+0xC8), DeleteCharacter (+0xCC), MainMenu (by its name, the screen's child)
    std::string selectedFile;                      // the selected row's CHARACTER_ID (+0x8C + 4 * row), "" none
};
} // namespace frontscreen
