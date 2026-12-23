// FLvibed - the pause menu (NN_Pause) as a HUD 2 page: the game's window stays alive and answering but out of sight (Park::Sight), and the
// window kit's column of plates stands for it (h2_menus.h, the one driver of the column menus; h2\h2_wincol.cpp). Its model and actions
// are core's (core\game\screens\pause_*: the window's slots and codes, the game's rules, every choice the window's own button);
// the verbs (core\game\menu.cpp `pause`, `pauseload`, `pausepress`) use them too.
#pragma once
#include "../page.h"
#include "../page_view.h"

namespace pausepage
{
extern const page::DialogDesc kPause;
constexpr const char* kId = "pause";
// The view: draws nothing of its own (the column is in HUD 2's frame, hud2.cpp SubsPass); used = 0.
void View(const page::ViewIn& in, const void* model, page::PageState& st, page::ViewOut& out);
} // namespace pausepage
