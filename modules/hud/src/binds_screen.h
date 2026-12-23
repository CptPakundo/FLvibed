// FLvibed - the bindings screen over the game (docs\design\controller.md U33): FLvibed's options page opens it and stands still under it
// (core\ui\options_page.cpp OpenBindings), HUD 2's window kit draws it in whichever pass draws HUD 2 there (hud2.cpp DockPass, SubsPass),
// the pad, the mouse and the keys are its own while it stands. What it shows: pages\menus\binds_fill.h; what a press does: binds_hand.h.
// This is the rest: the slots read and written, the input gathered. Fails closed: while HUD 2 cannot draw it, it does not open, and one
// that stops being drawn (kMissS) closes with nothing written. Changes not answered for then wait for the next opening (TakeUp).
#pragma once
#include "h2/h2_model.h"

#include <string>

namespace h2binds
{
// Open it on the layout `preset`; `kept`: the player kept another one to fly (pad_preset's new number). The options are what a shipped layout flies
// with (bindings::Flown). False: HUD 2 cannot draw it now
bool Open(int preset, int weaponGroups, bool swapY, bool holdsAsToggles, void (*kept)(int preset));
bool IsOpen();
// The frame about to be drawn: its windows put into `m` after the others, or taken out of it
void Frame(h2::Model& m, bool pad);
void Ground(void* device); // ... the dark ground it stands on, before it
void Drawn(); // ... and drawn: whether it stands
void Update(float dt, bool pad);
bool Key(int vk, bool down); // a raw key; true: it was the screen's
void Close();                // nothing written (the options went, a fault, HUD 2 off)
std::string Status();        // what stands, for the test surface (`uiskin binds`)
} // namespace h2binds
