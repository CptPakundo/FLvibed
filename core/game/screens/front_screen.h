// FLvibed - the front end's main menu and load screen (character select): reads and actions (audit 176_ U3). The game's windows stay
// on the screen under the skin and every choice is their own (borrowed): a main menu button is the menu's own click of it
// (menu::ClickMainButton: the parent's 0x3004 with the id, deferred to the frame's end as the game's release is), a row's select the
// list's own click (+0x8AC, then the screen's 0xF001 with the row's item id), the load the message LoadCharacter's release sends (0x3004
// with its id), delete and back their buttons' clicks; the handlers 0x566BD0 / 0x56C360 run every check and play the click sound. The
// front end exists outside a game only. The rules: front_rules.h.
#pragma once
#include "action.h"
#include "front_model.h"

namespace frontscreen
{
// The windows' classes (exe::VtMainMenu, exe::VtLoadScreen): the pages' claims.
extern const hk::Sym* const kMainClass;
extern const hk::Sym* const kLoadClass;

// The windows' fields into the model. False: not that class, or a field cannot be read.
bool ReadMain(MainModel& m, u32 root);
bool ReadLoad(LoadModel& m, u32 root);
// The open windows' roots (the main menu: the parent of a shown front button; the load screen: session::CharSelect); 0 none.
u32 OpenMain();
u32 OpenLoad();

// The pages' actions: frontrules::MainAction / LoadAction (kSelect takes the row as arg), each the window's own (borrowed).
extern const screens::ActionDesc kMainActions[];
extern const int kMainActionCount;
extern const screens::ActionDesc kLoadActions[];
extern const int kLoadActionCount;
// One action on the open window through the runner's rules (its May, then the window's own control): the pad's, the skin's
// CONTINUE and the verbs' way in. `why`: the refusal or failure, "" when it ran.
bool PressMain(int action, const char** why);
bool PressLoad(int action, int arg, const char** why);
} // namespace frontscreen
