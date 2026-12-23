// FLvibed - the in-game save / load window (NN_LoadSave) as a HUD 2 page of the Hosted kind (audit 176_ U2): the game's window
// stays alive and on the screen, its look the skin's plate over it as today (core\ui\winplates.cpp family "loadsave", uiskin.cpp;
// the rows that fit their panel: skinlists.cpp; UI_HUD2_SKIN.md 5), its controls built and hit-testable, its description edit the
// game's own. Its model and actions are core's (core\game\screens\saves_*: the window's fields, the game's rules, every choice the
// window's own control); the pad (padmenus.cpp LoadGame / Save) and the verbs (core\game\menu.cpp `savesmodel`, `savespress`) use them.
#pragma once
#include "../page.h"
#include "../page_view.h"

namespace savespage
{
extern const page::DialogDesc kSaves;
constexpr const char* kId = "saves";
// The view: draws nothing of its own (the plate is the skin's family plate, unchanged); used = 0.
void View(const page::ViewIn& in, const void* model, page::PageState& st, page::ViewOut& out);
} // namespace savespage
