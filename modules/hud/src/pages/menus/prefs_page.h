// FLvibed - the game's Options screen (NN_Preferences) as a HUD 2 page (audit 176_ U4): the window stays alive and answering but out of sight
// (Park::Sight), and the one options screen stands for it (h2_menus_options.cpp, OW 2368), FLvibed's own tabs in it. Its model and actions
// are core's (core\game\screens\prefs_*: the pages, the questions, the CONTROLS page's keys; every choice the window's own button); the verbs
// (core\game\menu.cpp `prefsmodel`, `prefspress`) use them too.
#pragma once
#include "../page.h"
#include "../page_view.h"

namespace prefspage
{
extern const page::DialogDesc kPrefs;
constexpr const char* kId = "prefs";
// The view: draws nothing of its own (the screen is in HUD 2's frame, hud2.cpp SubsPass); used = 0.
void View(const page::ViewIn& in, const void* model, page::PageState& st, page::ViewOut& out);
} // namespace prefspage
