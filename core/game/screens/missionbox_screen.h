// FLvibed - the reads and answers of the mission message box (the game's NeuroNetMissionMessage, exe::VtMissionMessage; phase 2
// NeuroNet U2a). The game's box stands and does the work; HUD 2 draws it (modules\hud\src\h2_ask.*, its words read by
// dialog_screen.cpp). Every answer is a click on one of its own buttons: the box's handler (0x48AF30) sends the server's PopUpDialog
// (IServer vt+0x128: YES 1, NO 2, LATER 4, OK 8) and clears UiBusy; nothing here calls PopUpDialog or the handler itself.
#pragma once
#include "missionbox_model.h"
#include "common.h"

#include <string>

namespace missionboxscreen
{
// The story's popup: told from the same class's drop-cargo form (IsDropForm) and from a box with none of the popup's answers (the
// death / mission-failed dialog).
bool IsBox(u32 root);

// The box's answer buttons shown now, as missionbox::Bit's mask (0: no box).
unsigned Shown();
// Answer by the game's own button `b` (a missionbox::Button); false: that button is not shown.
bool Answer(int b);

// ---- The drop-cargo form (a cargo demand; phase 2 NeuroNet U2b; docs\game\ui.md "The cargo demand"): the same class as the
// builder 0x48A4C0 makes it in mode 4, with DropCargoButton / DropCargoText and DCCancelButton / DCCancelText and no MM* button. A box
// over the flight, not a window: the game neither pauses for it nor hides its own HUD under it, and closes it by itself 20 s on.
// The form is told by the box's own children (the controls this box's builder made, found by walking its tree), never by the box's
// button fields +0x330..+0x35C, which the game leaves as a freed box held them.
bool IsDropForm(u32 root);
// A drop-cargo form among the shown roots (ui::VisibleRoots).
bool DropFormUp();
// The form's reads into `d`: the demand's words (the box's FmtStr by the game's own formatter), its two buttons' words, the
// demanding ship's name, the seconds it has stood. False: a word cannot be read.
bool ReadDrop(u32 root, missionbox::Drop& d);

// The popup's own words, as the script's text has them (the FmtStr the box was made from, by the game's own formatter; never what stands in
// its control, which tutorial_screen.cpp may have written). False: they cannot be read.
bool ReadText(std::wstring& out);

// TEST ONLY (the verb `uiskin popup`, single player): the box opened as a mission script opens it, server.dll's
// pub::Player::PopUpDialog(own client, caption ids, text ids, buttons); the result, or why not.
std::string Open(u32 buttons, u32 caption, u32 text);
} // namespace missionboxscreen
