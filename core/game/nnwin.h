// FLvibed - the NeuroNet's windows as a row of tabs: which one the game has open, and a press on one (core\game\nntabs.h over the game's
// window manager exe::NNManager). Core, because the HUD's strip and the pad's bumpers ask for the same thing and neither may call the other.
// Every press is the game's own command: its gates, its toggle and its switch.
#pragma once
#include "common.h"

namespace nnwin
{
// The manager's symbols resolved: a press can reach the game.
bool Ready();
// The command of the NeuroNet window the game has open, the one it is switching to while a switch runs, 0 for none or a symbol unresolved.
// A dealer shares the inventory's command: the caller tells them apart by the window.
int OpenCommand();
// The switch button of the open window (the manager's +0x3A8, a child of the box; the window hangs under it), 0 none
u32 OpenSwitch();
// The manager was read and no window is open or on its way. False when it cannot be read too: for a caller that must not act over a window.
bool NoWindow();
// A window stands open: asked for another, the game closes this one first and opens the other at the slide's end, by the same opener
// (0x45CCF0 queues it, 0x45D5A0 calls again). False when the manager cannot be read too.
bool ClosesFirst();
// The game closed one of its windows for the one it opens now (its press queued over that close, whose sound was this change's).
bool Switching();
// CHAT and GROUP exist: the box has their buttons (multiplayer).
bool Multiplayer();
// TEST ONLY (mpgroup::TestScene): the world is taken for a server's, whose box has CHAT and GROUP (INFO's button stands for theirs).
extern bool testServer;
// The tab of the open window, -1 for none.
int OpenTab();
// A press on a tab's command; the neighbour tab, wrapping; the open window's close. Held through a slide, the last press wins. False: no window open.
bool Go(int cmd);
bool Step(int dir);
bool Close();
// The tab's command with no window open: what a click on the box's button sends (HUD 2's words in a room).
void Press(int cmd);
// Once a frame while a window may be open: sends a held press when the slide is over.
void Frame(float dt);
// The command of the window a HUD 2 page stands in for now, 0 none (the page says it: the game has no window open then). A press held
// through the slide to that window is the page's as it was the window's: it is sent, not dropped (INVENTORY, RB, RB).
inline int (*pageWindow)() = nullptr;
// The command a held press will send, 0 none: the strip shows where the player is going.
int Held();
// The NeuroNet box's button that sends `cmd` (an icon button under NN_MainButton, its command at +0x34C, its hint IDS at +0xCC), the
// control a tab stands for; 0 none (the box not built, or no such button: CHAT and GROUP in single player).
u32 BoxButton(int cmd);
// How often the buttons were looked for: what was read off them holds until it moves (asked after BoxButton).
u32 BoxLooks();

// The seconds of each slide: 0 leaves the game's own. The write is remembered and restored while it still holds FLvibed's value.
// False when the symbol is not resolved or the page refused it.
bool SetSlideSeconds(float seconds);
float SlideSeconds();
} // namespace nnwin
