// The game's menu screens on the pad (docs\data\UI_SPEC.json screens mainmenu, load, pause_space, pause_docked, save,
// death, chat; controller.md 6.4 "menus"): while the pad is the device and one of those screens is up, this adds what the
// generic D-pad focus (controller.cpp UpdateUiNav / UpdateFreeCursor: focus by the cursor, A = the game's click) does
// not give - the prompts, the first focus the spec names, single-A loads, the one-second delete hold, B as the screen's
// own back / resume / close button (native clicks), the New Game prompt, the save description's pre-fill, the on-screen
// keyboard for the description and the chat. Everything ends in the game's own logic (its buttons, its load-by-index,
// its text path). The pad input is polled once per frame here (uikit::Input) and handed to the OSK and the prompt.
#pragma once
#include "common.h"

#include <istream>
#include <string>

namespace padmenus
{
void Init();
void Shutdown();
// Every frame while the pad is the device and the controller is on, before controller.cpp's own menu / space pad
// handling (any mode: the chat's field is open in `space`). `modeName` = ctl's ModeName(g_mode).
void Update(float dt, const char* modeName);
// True when this owns the pad this frame: the New Game prompt or the OSK is open, or a button was consumed here (the
// caller skips its UI navigation, the free cursor's click and the Menu = pause tap for the frame).
bool OwnsInput();
// A frame another layer drives the pad (FLUF's windows): the pad's state is read, nothing acts.
void Idle(float dt);
// Inside the overlay pass: the prompt, the OSK, the tags, the prompt bar (in this order, over the game's screen).
void Draw();
// The window that stands over the game while the game's keyboard focus names none (ui::ModalRoot misses it): a prompt that never takes it (LAN or
// INTERNET), and any of the pause menu's windows once a question over it was answered, which takes the focus along (23 Dec 2026: from LOAD
// GAME's delete question the D-pad went on to the room's buttons behind). Its root, else 0. The D-pad focus stays inside it.
uintptr_t ModalRoot();
// True for a control outside the question that stands: the confirm (quit to the main menu, delete a save) is a child of the
// pause menu's window, so the root filter alone keeps the pause menu's boxes in the D-pad's reach (controller_menus.cpp drops them).
bool OutsideModalBox(uintptr_t ctl);
// The count of this layer's own focus snaps (a screen's first focus, SnapTo): controller_menus.cpp's UpdateUiNav, run after Update in the
// same frame, lets a new one stand - its own snap's pending release must not drop the cursor's new target (audit 315_).
unsigned FocusSnaps();
// Debug: menus state
std::string Command(std::istream& in);
std::string Status();
} // namespace padmenus
