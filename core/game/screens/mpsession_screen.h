// FLvibed - the multiplayer front end's server list and account screen: reads and actions (audit 185_ U1). The game's windows stay on
// the screen and every choice is their own (borrowed): a row's select is the table's own press (uiclick::SelectTableRow: +0x4DC / +0x4D8,
// then the screen's 0x300D), CONNECT / REFRESH LIST / SET FILTER / MAIN MENU and the account screen's SELECT SERVER / BACK their buttons'
// clicks (uiclick::Click: the screen's 0x3004 with the button's id, deferred to the frame's end as the game's release is, since CONNECT's
// password prompt and SET FILTER's dialog run modal loops). The character select (U2): a row's select the same table press, LOAD / NEW
// CHARACTER / DELETE / BACK / MAIN MENU their buttons' clicks (DELETE's question is the game's NN_Confirm, the Dialog page's). The
// character create (U3): CREATE / BACK their buttons' clicks; the name is the text entry page's (the game's key path into its edit). The handlers 0x5714D0 / 0x573010 run every check and play the click sound;
// nothing is sent to the server that the game's own buttons do not send. The front end exists outside a game only. The rules:
// mpsession_rules.h.
#pragma once
#include "action.h"
#include "mpsession_model.h"

namespace mpsession
{
// The windows' classes (exe::VtServerList, exe::VtAccountScreen): the pages' claims.
extern const hk::Sym* const kServerClass;
extern const hk::Sym* const kAccountClass;
extern const hk::Sym* const kCharClass; // exe::VtMpCharSelect (audit 185_ U2)
extern const hk::Sym* const kCreateClass; // exe::VtMpCharCreate (audit 185_ U3)

// The windows' fields into the model. False: not that class, or a field cannot be read.
bool ReadServer(ServerModel& m, u32 root);
bool ReadAccount(AccountModel& m, u32 root);
bool ReadChar(CharModel& m, u32 root);
bool ReadCreate(CreateModel& m, u32 root);
// The letters of the account's ID, its key, in the open account screen's field. For the page that shows them in the game's window's place
// alone (h2_menus_account.cpp), while that window stands: a player writes the ID down there. They go to the drawing and nowhere else - no log,
// verb, snapshot, stored scene or file; any other reader has how many there are (text_rules.h Secret).
bool AccountLetters(u32 root, std::wstring& out);
// The open windows' roots (the screen that owns a shown ServerTable / SelectServer / CharacterTable / CharacterName); 0 none.
u32 OpenServer();
u32 OpenAccount();
u32 OpenChar();
u32 OpenCreate();

// The pages' actions: mpsessionrules::ServerAction (kSelect takes the row as arg) / AccountAction, each the window's own (borrowed).
extern const screens::ActionDesc kServerActions[];
extern const int kServerActionCount;
extern const screens::ActionDesc kAccountActions[];
extern const int kAccountActionCount;
extern const screens::ActionDesc kCharActions[]; // mpsessionrules::CharAction (kCharSelect takes the row as arg)
extern const int kCharActionCount;
extern const screens::ActionDesc kCreateActions[]; // mpsessionrules::CreateAction
extern const int kCreateActionCount;
// One action on the open window through the runner's rules (its May, then the window's own control): the pad's and the verbs' way in.
// `why`: the refusal or failure, "" when it ran.
bool PressServer(int action, int arg, const char** why);
bool PressAccount(int action, const char** why);
bool PressChar(int action, int arg, const char** why);
bool PressCreate(int action, const char** why);
} // namespace mpsession
