// FLvibed - the pause menu's reads and actions (NN_Pause as a page, audit 176_ U1). The game's window stays on the screen
// under the skin's plate and every choice is its own button (borrowed: the game's handler 0x4A7130 -> 0x4A7210 runs, with
// every check and call it makes, in single player and multiplayer alike). The rules: pause_rules.h.
#pragma once
#include "pause_model.h"
#include "action.h"

namespace pausescreen
{
// The window's class (NN_Pause's vtable, exe::VtPauseMenu): the page's claim.
extern const hk::Sym* const kClass;
// The window's slots and the context into `m`. False: not an NN_Pause, or a slot cannot be read (the menu stays the game's).
bool Read(Model& m, u32 root);
// The open pause menu's root (menu::PauseMenu: the owner of a shown PauseButtonBox0, by its class); 0 none.
u32 Open();
// The box of the window `root` that runs `code`; 0 none (the window did not build it).
u32 BoxOf(u32 root, int code);
// Why the game's opener 0x4A75C0 would refuse now (its gates read live; pauserules::OpenRefused), None: it opens.
pauserules::OpenRefusal OpenRefused();
// The menu opened by the game's own opener, as Escape does; nothing where it would refuse. False: refused, or the call faulted.
bool OpenNow();

// The page's actions: ids = the game's codes (pauserules::Code), each the window's own button (borrowed); arg unused.
extern const screens::ActionDesc kActions[];
extern const int kActionCount;
// One code on the open window through the runner's rules (its May, then the button): the pad's and the verbs' way in.
// `why`: the refusal or failure, "" when it ran.
bool Press(int code, const char** why);
} // namespace pausescreen
