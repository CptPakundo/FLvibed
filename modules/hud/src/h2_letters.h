// The pad's on-screen keyboard drawn by HUD 2 (core\ui\padboxes.h; modules\controller\src\impl\osk.cpp keeps its focus, its presses and what they
// type): a window over whatever stands, by the field it types into (h2\h2_winkeys.h), over the chat in flight at the typing block's place
// (core\ui\typeblock.h). In flight, docked and in the menus, by whichever pass draws HUD 2 there (hud2.cpp, beside h2_ask.h's).
#pragma once
#include "h2/h2_model.h"
#include "ui/glyphs.h"
#include "ui/padboxes.h"

#include <string>

namespace h2letters
{
inline constexpr const char* kId = "letters";
// what stands as a window (pure): its keys, the signs of the buttons that do a wide key's work, the prompts of the other two, the shift's state.
// `by` not empty: at that place, else by its field. Nothing of what is typed is in it
// (`accept`, `back`: the buttons that do so as the player has them, glyphs::Menu)
inline h2::Window Describe(const padboxes::LettersView& v, const h2::WinPoint& by, int accept = glyphs::A, int back = glyphs::B)
{
    const auto sign = [](int glyph) {
        h2::Binding b;
        b.key.SetNone(), glyph >= 0 ? b.glyph.Set(glyph) : b.glyph.SetNone();
        return b;
    };
    h2::Window w;
    w.id = kId, w.top = w.live = true, w.by = by, w.frame = by.Empty() ? h2::kFrameWindow : h2::kFramePanes;
    h2::WinPane q;
    q.kind = h2::kPaneLetters, w.panes.push_back(q);
    h2::LetterPad k;
    k.cols = padboxes::kLetterCols, k.hand = v.focus;
    for (const wchar_t* row : v.rows)
        for (int c = 0; c < padboxes::kLetterCols; ++c)
            k.keys.push_back({row && wcslen(row) > static_cast<size_t>(c) ? std::wstring(1, row[c]) : std::wstring(L" "), sign(-1), 1});
    const std::wstring wide[padboxes::kWideKeys] = {L"SPACE", L"BACKSPACE", v.done ? v.done : L"DONE"};
    const int button[padboxes::kWideKeys] = {glyphs::X, back, glyphs::MENU};
    for (int i = 0; i < padboxes::kWideKeys; ++i)
        k.keys.push_back({wide[i], sign(button[i]), padboxes::kWideSpan[i]});
    if (v.shift)
        k.state = {v.lock ? L"SHIFT LOCK" : L"SHIFT ON", h2::kToneFocus};
    w.letters.push_back(k);
    w.acts.push_back({"type", L"TYPE", sign(accept), false, false, sign(-1)});
    w.acts.push_back({"shift", L"SHIFT", sign(glyphs::LB), false, false, sign(glyphs::RB)});
    return w;
}
// The keyboard is open on the pad
bool Due();
// HUD 2 can draw it now; its last frame drew it
bool May();
bool Drew();
// The weapon groups' editor: HUD 2 can draw it in the weapons box's drawer (that it did: h2_game.h GroupsDrew)
bool GroupsMay();
// The frame about to be drawn: its window put into `m` after every other (or taken out of it); and drawn
void Frame(h2::Model& m, bool pad);
void Drawn();
} // namespace h2letters
