// FLvibed - the in-game save / load window's reads and actions (NN_LoadSave as a page, audit 176_ U2). The game's window stays on
// the screen under the skin's plate and every choice is its own control (borrowed: a row's select is the list's own message to the
// window, vt[0x5C](0xF001, 0, row); every other choice the window's own button, whose click runs the handler 0x486CA0 with every
// check it makes). The window exists in single player only. The rules: saves_rules.h.
#pragma once
#include "saves_model.h"
#include "action.h"

namespace savesscreen
{
// The window's class (NN_LoadSave's vtable, exe::VtGameLoadScreen): the page's claim.
extern const hk::Sym* const kClass;
// The window's fields and the selected row into `m`. False: not an NN_LoadSave, or a field cannot be read.
bool Read(Model& m, u32 root);
// The open window's root (menu::LoadSaveScreen: the owner of a shown LoadSave_LoadGame or LoadSave_SaveGame); 0 none.
u32 Open();

// The page's actions: ids = savesrules::Action (kSelect takes the row as arg), each the window's own control (borrowed).
extern const screens::ActionDesc kActions[];
extern const int kActionCount;
// One action on the open window through the runner's rules (its May, then the control): the pad's and the verbs' way in.
// `why`: the refusal or failure, "" when it ran.
bool Press(int action, int arg, const char** why);
} // namespace savesscreen
