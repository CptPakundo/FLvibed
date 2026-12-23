// FLvibed - the front end's main menu and its load screen (character select) as HUD 2 pages of the Hosted kind (audit 176_ U3): the
// game's windows stay alive and on the screen, their look the skin's as today (core\ui\winplates.cpp families "mainmenu" and
// "loadfront", uiskin.cpp; the main menu's CONTINUE: skinmenu.cpp; the rows that fit their panel: skinlists.cpp; UI_HUD2_SKIN.md 5),
// their controls built and hit-testable. Their models and actions are core's (core\game\screens\front_*: the windows' fields, the
// game's rules, every choice the window's own); the pad (padmenus.cpp MainMenu, LoadFront), the skin's CONTINUE (skinmenu.cpp) and the
// verbs (core\game\menu.cpp `frontmodel`, `frontpress`) use them.
#pragma once
#include "../page.h"
#include "../page_view.h"

namespace frontpage
{
extern const page::DialogDesc kMainMenu;
extern const page::DialogDesc kFrontLoad;
constexpr const char* kMainId = "mainmenu";
constexpr const char* kLoadId = "frontload";
// The view: draws nothing of its own (the look is the skin's, unchanged); used = 0.
void View(const page::ViewIn& in, const void* model, page::PageState& st, page::ViewOut& out);
} // namespace frontpage
