// FLvibed - text entry's model (the game's focused text edit as a page, audit 176_ U7): which control holds the keyboard
// focus and, when it is a text edit, its text, caret and limits, as a plain value. The edit stays the game's and keeps the
// text, the caret and every keystroke; FLvibed's on-screen keyboard (modules\controller\src\impl\osk.cpp) sends keys through
// the game's own key path (core\game\screens\text_screen.cpp). Filled by text_screen.cpp; nothing here calls the game.
#pragma once
#include "common.h"
#include "text_rules.h"

#include <string>

namespace textscreen
{
struct Model
{
    u32 edit = 0;      // the focused text edit ([0x67C3AC] - 0x498), 0 when the focus is not a text edit
    u32 vt = 0;        // its class (vtable)
    std::string name;  // its control name (LoadSave_Edit2, CTID, ...), "" unnamed
    bool secret = false; // its letters are not read (text_rules.h Secret): `text` stays empty, state.chars says how many
    std::wstring text;   // the text as the edit holds it (read, never written)
    textrules::State state;
};
} // namespace textscreen
