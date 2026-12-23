// FLvibed - the CHAT window and the player list as a HUD 2 page (audit 185_ U5; the maintainer's card 5, 18 Nov 2026, sheet 6, answers A and
// B): a page over the game's ChatControl, which stays where it stands under the page's ground. The chat log at the left (the game's own
// store, mpchat's model: a player's line split into the name column and its text, every other line whole, each piece in the game's
// colour), the channels the line can send to and the players at the right, the current recipient lit. A row's click or the pad's A is
// the window's own row select (core\game\screens\mpchat_screen.cpp SelectRecipient), so the game's handler sets the recipient; no
// other action (invite and trade stay target-based). Its shell: nnpage.cpp.
#pragma once
#include "../page.h"
#include "../page_view.h"

namespace chatwinpage
{
extern const page::PageDesc kChat;
constexpr const char* kId = "chat";
// The view (chatwin_view.cpp): the two panels, the rows' hit boxes (mpchat::kHitRow, arg the row).
void View(const page::ViewIn& in, const void* model, page::PageState& st, page::ViewOut& out);
} // namespace chatwinpage
