// The skin's words as chips, and their clicks: the strip's tabs and the nav map's chips (modules\hud\docs\UI_HUD2_SKIN.md 4 "Chip", "Tab", "Focus"). A small
// helper that can move into the primitive set (skinkit) once that lands: it draws through core\ui\hud2_kit and owns nothing else.
//
// The clicks go through the box HUD 2's keyboard form uses (HostApi v22 SetHudHotspots, core\host\uibtn.cpp): the game's own hit test, hover and click sound.
// That box has one owner at a time; HUD 2 stands its set down while a window is open. A click is queued from the game's mouse dispatch and run from the
// frame, as HUD 2's are. Pad and mouse stay live together, so the set stands on both devices.
#pragma once
#include "chiplook.h" // (how a chip looks: Look, Chip, Tab, Section)

namespace skinchip
{
using Action = void (*)(int arg);
// Starts this frame's set: called once before anything records.
void HotBegin();
// A clickable rectangle for this frame, pixels. Returns its slot, -1 when the box is full (logged once).
int Hot(const navlayout::Rect& r, Action act, int arg);
// The chip under the game's cursor this frame, -1 none.
int Hovered();
// TEST ONLY (debug `nnstrip hover <slot>`; a test game in the background has no cursor of its own): from the next frame the slot is
// hovered while the set stands, as if the game's cursor were on it; -1 (the default) ends it.
void SetHoverTest(int slot);
// The rectangles recorded so far this frame: the slot the next Hot gets while the box has room.
int Count();
// From the frame: runs the queued clicks, hands this frame's set to the host. `allowed` false stands the set down.
void Frame(bool allowed);
// A click from the host, on the game's mouse dispatch: queued. False: the set is not standing, the click is HUD 2's.
bool OnClick(int slot);
// The set is down and the box given back.
void GiveBack();
std::string Status();
} // namespace skinchip
