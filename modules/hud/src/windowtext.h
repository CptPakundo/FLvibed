// The game's windows' text by role (`window_text`; modules\hud\docs\UI_HUD2.md 5.5, core\game\roletext.h): text takes the room it has.
#pragma once
#include "common.h"

#include <string>

namespace windowtext
{
// A text control's height as laid out, pixels (0 = none): what stands under a text goes by it, the text having grown.
float TextHeight(u32 ctl);
void Park(u32 ctl); // this text off the screen until another or 0 is asked: HUD 2 says it instead
std::string Overflows(); // every text out of its frame or box, one a line: `gametext fit`
float TextWidthPx(u32 ctl); // a shown text's laid out width, 0 none
// Every frame. `on`: the setting and HUD 2, at any game_text_size: the ladder reads the fonts as the game holds them and the rich table goes back to the size
// applied, so Large's 125 keeps text by role. Off puts every font back.
void Frame(bool on);
// Before the UI pass draws: the row names cut to fit (the text-fit rule's last step) set again where the game put the full name back
void ApplyCuts();
// In HUD 2's draw pass: those names drawn whole as marquees over their rows
void DrawMarquees();
// R8's frame: the NeuroNet windows stand on one top line and left edge. The log, status and info windows always; NN_Inventory only with this, until probe 18
// has shown its hit boxes follow (debug `gametext frame 0|1`).
void SetInventoryFrame(bool on);
// TEST ONLY (`gametext cardfail 0|1`): the camera read a card's narrowing needs fails, so the fallback (the game's width, its text shown) is seen.
void SetCardReadFail(bool on);
// Whether a text box of the open window stands laid out where it stays: after the window's one frame (R8), the boxes' placing and the opening's fit of the
// rich text's size. Until then the box is still on its way from the game's place (the window's own title passed where it will stand) or its text is still
// to be wrapped again: the pages' holes, and what they lay out by the text, wait for it. True for a box not placed here.
bool TextReady(u32 ctl);// A text control's centre to this height in pixels, through its position property (the mission briefing's title over the full-screen map: navskin).
void StandText(const char* name, float centreY);
// Every frame, after Frame: a mod's window's words (modwindows.h Shown) in our look's face, through the game's text path (a font of the game's
// own kind in that face, at the mod's height x the face's share); a word in the game's caption colour (no colour of the mod's) in `white`
// (the look's word colour, 0xRRGGBB). `type`: the look's type key ("" the base: nothing changed). Off, or a window gone: the mod's own back.
void ModLetters(bool on, const char* type, uint32_t white);
std::string ModLettersReport(); // (`gametext modwords`)
// Debug `gametext window`: what the open window has now.
std::string Status();
// Debug `gametext texts`: every shown text and rich text of any window, with its font, size and box.
std::string Texts();
} // namespace windowtext
