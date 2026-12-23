// FLvibed - text entry (the game's focused text edit: the save description, the chat line, any other edit) as a HUD 2 page
// of the Hosted kind (audit 176_ U7): the game's edit stays alive and on the screen and keeps the text, the caret and every
// keystroke; its look is the game's own (and the skin's around it), FLvibed's on-screen keyboard draws itself as today
// (modules\controller\src\impl\osk.cpp). Its model and actions are core's (core\game\screens\text_*: the focus, the edit's
// fields, every action what a keyboard sends through the game's own key path); the on-screen keyboard, the save description's
// pre-fill (padmenus.cpp) and the verbs (core\game\menu.cpp `textmodel`, `textpress`) use them.
#pragma once
#include "../page.h"
#include "../page_view.h"

namespace textpage
{
extern const page::HostedDesc kText;
constexpr const char* kId = "textentry";
// The view: draws nothing of its own (the edit is the game's, the keyboard the controller module's); used = 0.
void View(const page::ViewIn& in, const void* model, page::PageState& st, page::ViewOut& out);
} // namespace textpage
