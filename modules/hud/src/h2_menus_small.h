// ONE SMALL PAGE over the menu that stands: a few settings a line each, the one in hand in full under them, A changes it, B goes back (NEW GAME
// and the first start's card over the main menu, the filter over the server list). It has the menu's place and presses while it stands; the menu under it is not drawn.
// What it looks like: pages\menus\options_fill.h (`brief`).
#pragma once
#include "h2_menukinds.h"
#include "pages/menus/options_fill.h"

#include <string>
#include <vector>

namespace h2menus
{
struct Small
{
    std::wstring title, note;
    // its settings as they are now; `said`: a word under them
    void (*Items)(std::vector<optfill::Item>& items, std::wstring& said) = nullptr;
    void (*Change)(const std::string& id, int dir) = nullptr; // `dir` -1 or 1; 0: A
    std::string focus;                                        // the first in hand
    // ---- what only some have
    std::wstring warning;              // said under every setting's own words, whichever is in hand
    std::wstring backWord = L"BACK";
    void (*Defaults)() = nullptr;      // DEFAULT: X, D
    void (*Each)(float dt) = nullptr;  // each frame it has the presses
    void (*Seen)() = nullptr;          // it stands on the screen, said once
    void (*Gone)() = nullptr;          // it closed, whatever closed it
    bool sample = false;               // it sets the subtitles: a sample of one stands under it
};
void OpenSmall(const Small& s);
void CloseSmall();
void SmallDrawn(bool drew); // each frame, once it was drawn or not (Small::Seen)
const Page* SmallPage(); // null: none stands

inline optfill::Item Setting(const char* id, const wchar_t* name, const std::wstring& value, const std::wstring& help, int form = h2::kSetWords)
{
    optfill::Item i;
    i.id = id, i.name = name, i.value = value, i.help = help, i.form = form;
    return i;
}
inline void AlsoHas(optfill::Item& i, const std::wstring& word) { i.all += (i.all.empty() ? L"" : L" / ") + word; } // (every value it can have)
} // namespace h2menus
