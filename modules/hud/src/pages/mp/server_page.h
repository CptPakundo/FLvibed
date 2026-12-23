// FLvibed - the multiplayer front end's four windows (server list, account, character select, character create) as pages that are out of
// sight while HUD 2 draws them (h2_menus.h Takes): their descriptions. Their models and actions are core's (core\game\screens\mpsession_*: the
// windows' fields, the game's rules, every choice the window's own); the verbs (core\game\menu.cpp `mpsessionmodel`, `mpsessionpress`) use them too.
#pragma once
#include "../page.h"
#include "../page_view.h"

namespace serverpage
{
extern const page::DialogDesc kServerList, kAccount, kCharSelect, kCharCreate;
// The view: draws nothing (h2_menus.cpp does); used = 0.
void View(const page::ViewIn& in, const void* model, page::PageState& st, page::ViewOut& out);
} // namespace serverpage
