// FLvibed - text entry's reads and actions (the game's focused text edit as a page, audit 176_ U7). The edit keeps the text,
// the caret and every keystroke; each action sends what a keyboard sends to it through the game's own key handler
// (exe::WinKey 0x577850: WM_CHAR for a character, WM_KEYDOWN / UP for Backspace and Enter), never the edit's buffer, so the
// game's handlers and every plugin hooked into them run (console.dll's line editing and history, FLSharp's copy / paste,
// cyrillic_chat). The rules: text_rules.h.
#pragma once
#include "text_model.h"
#include "action.h"

namespace textscreen
{
// The control holding the keyboard focus as an edit ([0x67C3AC] - 0x498), whatever it is; 0 when nothing holds the focus.
u32 Focused();
// The focus and, when it is a text edit, its fields into `m` (m.state.focus / textEdit say how far it got). False: no focus.
bool Read(Model& m);
// One control read as a text edit into `m` (the chat line's CTID found by name while it does not hold the focus too): true when it is
// one and its fields read whole (m.edit set); false otherwise (m.state.textEdit false).
bool ReadEdit(u32 edit, Model& m);

// The page's actions (ids = textrules::Action), each the game's key path; arg = the character for kChar.
extern const screens::ActionDesc kActions[];
extern const int kActionCount;
// One action on the focused edit through the runner's rules (its May, then the key path): the on-screen keyboard's, the
// description pre-fill's and the verbs' way in. `why`: the refusal or failure, "" when the game's handler took it.
bool Press(int action, int arg, const char** why);
// Every character of `s` as kChar presses; the number the game's handler took.
int Type(const std::wstring& s);
} // namespace textscreen
