// FLvibed's own on-screen keyboard (docs\data\UI_SPEC.json `save` state `keyboard`, `chat`; controller.md 6.4 "text entry"):
// QWERTY rows, digits and punctuation drawn by FLvibed over the game's screen; the D-pad / left stick moves the focus,
// A types the focused key, X space, B backspace, LB / RB shift (upper case and the digit row's symbols), Menu = done.
// Every key is a press of the text entry page (core\game\screens\text_screen.h, audit 176_ U7): refused unless a text
// edit holds the keyboard focus, else sent through the game's own key path - the game's keyboard message handler
// (exe::WinKey) with WM_CHAR, exactly what a physical key produces, so the edit's own handler (vtable slot 0xC8: case
// mode, allowed characters, maximum length) accepts or refuses it; Backspace and Enter go as key messages (WM_KEYDOWN /
// UP through the same handler: the edit's key handler moves the caret, erases, notifies its owner with 0xF003 on
// Enter). The edit keeps the text and the caret, so the plugins hooked into those handlers keep working
// (docs\PLUGIN_SCREENS.tsv: console.dll, FLSharp, cyrillic_chat). The Windows touch keyboard is never involved.
#pragma once
#include "common.h"
#include "ui/padboxes.h"
#include "ui/uikit.h"

#include <istream>
#include <string>

namespace osk
{
enum class Purpose
{
    Save, // the save screen's description: DONE closes the keyboard (the description stays in the edit)
    Chat, // the chat field: DONE = Enter (sends the line, the game closes the field)
    Other // any other focused edit: DONE = Enter
};
void Open(Purpose p);
void Close();
bool IsOpen();
Purpose Current();
// Open for the chat with HUD 2 drawing its chat line outside the prompt lane: the keyboard, its pills and the line stand as one block at the
// bottom right (core\ui\typeblock.h). False on the classic HUD, over a page or the map, and for the save screen.
bool ChatBlock();
// Per frame while open, with the frame's pad input (padmenus polls once for every pad screen).
void Input(const uikit::UiInput& in, const uikit::Input::PadExtra& x);
// What stands, for HUD 2, which draws it in its own design (core\ui\padboxes.h); false: shut. Never what is typed.
bool Snapshot(padboxes::LettersView& out);
// Inside the overlay pass (ctl::OnRenderOverlay): the classic HUD's look; nothing while HUD 2 draws the keyboard.
void Draw();
// Types a string through the same path the keys use (debug `osk type`).
int Type(const std::wstring& s);
// Debug: osk open|close|type <s>|state
std::string Command(std::istream& in);
std::string Status();
} // namespace osk
