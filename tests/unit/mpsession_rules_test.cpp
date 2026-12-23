// core\game\screens\mpsession_rules.h (pure): the multiplayer front end's server list and account screen: which press the game's own
// handlers act on (audit 185_ U1; 0x59A3D0 / 0x5714D0 / 0x573010, the table 0x58F230); the character select (U2, 0x569670) and the
// character create (U3, 0x561630).
#include "test.h"

#include "../../core/game/screens/mpsession_rules.h"

using namespace mpsessionrules;

void Test_mpsession_rules()
{
    // each server-list action has its button, the select none
    CHECK(ServerButtonOf(kConnect) == kConnectButton);
    CHECK(ServerButtonOf(kBack) == kMainMenuButton);
    CHECK(ServerButtonOf(kFilter) == kFilterButton);
    CHECK(ServerButtonOf(kRefresh) == kRefreshButton);
    CHECK(ServerButtonOf(kSelect) == -1);
    CHECK(ServerButtonOf(kAccept) == -1);

    // a button: shown and enabled (+0x498), else the handler does nothing
    ServerState s;
    CHECK(ServerMay(s, kConnect, 0) == kNoButton);
    s.shown[kConnectButton] = true;
    CHECK(ServerMay(s, kConnect, 0) == kDisabled); // CONNECT stays off until a server is selected
    s.enabled[kConnectButton] = true;
    CHECK(ServerMay(s, kConnect, 0) == kMay);
    CHECK(ServerMay(s, kRefresh, 0) == kNoButton);
    CHECK(ServerMay(s, kAccept, 0) == kNoAction);

    // a row: inside the rows held and selectable by its flags; row 0 (the header) never is
    s.rows = 4;
    s.selectable = 0x6; // rows 1 and 2
    CHECK(ServerMay(s, kSelect, 1) == kMay);
    CHECK(ServerMay(s, kSelect, 2) == kMay);
    CHECK(ServerMay(s, kSelect, 0) == kNotSelectable);
    CHECK(ServerMay(s, kSelect, 3) == kNotSelectable); // an empty row (no server found there)
    CHECK(ServerMay(s, kSelect, 4) == kNoRow);
    CHECK(ServerMay(s, kSelect, -1) == kNoRow);
    CHECK(ServerMay(s, kSelect, kMaxRows) == kNoRow);

    // the screen has its choice and slides out: nothing more
    s.leaving = true;
    CHECK(ServerMay(s, kConnect, 0) == kLeaving);
    CHECK(ServerMay(s, kSelect, 1) == kLeaving);

    // the account screen: SELECT SERVER and BACK, the same gates
    CHECK(AccountButtonOf(kAccept) == kSelectServerButton);
    CHECK(AccountButtonOf(kAccountBack) == kAccountBackButton);
    CHECK(AccountButtonOf(kConnect) == -1);
    AccountState a;
    CHECK(AccountMay(a, kAccept) == kNoButton);
    a.shown[kSelectServerButton] = true;
    CHECK(AccountMay(a, kAccept) == kDisabled);
    a.enabled[kSelectServerButton] = true;
    CHECK(AccountMay(a, kAccept) == kMay);
    CHECK(AccountMay(a, kAccountBack) == kNoButton);
    CHECK(AccountMay(a, kSelect) == kNoAction);
    a.leaving = true;
    CHECK(AccountMay(a, kAccept) == kLeaving);

    // the character select (U2): each action its button, the select none; the server list's names are not its
    CHECK(CharButtonOf(kLoad) == kLoadButton);
    CHECK(CharButtonOf(kNewCharacter) == kNewButton);
    CHECK(CharButtonOf(kDelete) == kDeleteButton);
    CHECK(CharButtonOf(kCharBack) == kCharBackButton);
    CHECK(CharButtonOf(kCharMenu) == kCharMenuButton);
    CHECK(CharButtonOf(kCharSelect) == -1);
    CHECK(CharButtonOf(kConnect) == -1);
    CharState c;
    CHECK(CharMay(c, kLoad, 0) == kNoButton);
    c.shown[kLoadButton] = c.shown[kDeleteButton] = c.shown[kNewButton] = true;
    CHECK(CharMay(c, kLoad, 0) == kDisabled);   // LOAD and DELETE stay off until a character is selected
    CHECK(CharMay(c, kDelete, 0) == kDisabled);
    CHECK(CharMay(c, kNewCharacter, 0) == kDisabled); // NEW CHARACTER off at 5 characters (the game clears its byte)
    c.enabled[kLoadButton] = c.enabled[kDeleteButton] = true;
    CHECK(CharMay(c, kLoad, 0) == kMay);
    CHECK(CharMay(c, kDelete, 0) == kMay);
    CHECK(CharMay(c, kCharBack, 0) == kNoButton);
    CHECK(CharMay(c, kConnect, 0) == kNoAction);
    c.rows = 3;
    c.selectable = 0x2; // one character, row 1
    CHECK(CharMay(c, kCharSelect, 1) == kMay);
    CHECK(CharMay(c, kCharSelect, 0) == kNotSelectable);
    CHECK(CharMay(c, kCharSelect, 2) == kNotSelectable);
    CHECK(CharMay(c, kCharSelect, 3) == kNoRow);
    // DELETE's question stands (VERIFY U2): every press refused, the select too (its DELETE answer deletes the row selected then)
    c.asking = true;
    CHECK(CharMay(c, kCharSelect, 1) == kAsking);
    CHECK(CharMay(c, kLoad, 0) == kAsking);
    CHECK(CharMay(c, kDelete, 0) == kAsking);
    CHECK(CharMay(c, kNewCharacter, 0) == kAsking);
    CHECK(CharMay(c, kCharBack, 0) == kAsking);
    CHECK(CharMay(c, kCharMenu, 0) == kAsking);
    CHECK(CharMay(c, kConnect, 0) == kNoAction);
    CHECK(std::string(RefusalName(kAsking)) == "the delete question stands");
    c.asking = false;
    CHECK(CharMay(c, kLoad, 0) == kMay);
    c.leaving = true; // LOAD / NEW CHARACTER / BACK / MAIN MENU chosen: the screen slides out
    CHECK(CharMay(c, kLoad, 0) == kLeaving);
    CHECK(CharMay(c, kCharSelect, 1) == kLeaving);
    CHECK(std::string(ActionName(kCharSelect)) == "charselect");
    CHECK(std::string(ActionName(kDelete)) == "delete");
    CHECK(std::string(ActionName(kCharMenu)) == "charmenu");
    CHECK(std::string(ActionName(kCharMenu + 1)) == "?");

    // the character create (U3): CREATE and BACK its own buttons; CREATE needs a name (the game hides it on an empty edit), a modal
    // dialog over it (the create's NN_Error, the wait box) takes every press
    CHECK(CreateButtonOf(kCreate) == kCreateButton);
    CHECK(CreateButtonOf(kCreateBack) == kCreateBackButton);
    CHECK(CreateButtonOf(kCharBack) == -1);
    CreateState k;
    k.maxChars = 23;
    k.shown[kCreateBackButton] = k.enabled[kCreateBackButton] = true;
    CHECK(CreateMay(k, kCreate) == kNoName); // empty: refused before the button's own state
    CHECK(CreateMay(k, kCreateBack) == kMay);
    k.chars = 1;
    CHECK(CreateMay(k, kCreate) == kNoButton); // (the game's update shows it next frame)
    k.shown[kCreateButton] = true;
    CHECK(CreateMay(k, kCreate) == kDisabled);
    k.enabled[kCreateButton] = true;
    CHECK(CreateMay(k, kCreate) == kMay);
    CHECK(CreateMay(k, kLoad) == kNoAction);
    k.modal = true;
    CHECK(CreateMay(k, kCreate) == kModal);
    CHECK(CreateMay(k, kCreateBack) == kModal);
    k.modal = false, k.leaving = true;
    CHECK(CreateMay(k, kCreate) == kLeaving);
    CHECK(CreateMay(k, kCreateBack) == kLeaving);
    CHECK(std::string(ActionName(kCreate)) == "create");
    CHECK(std::string(ActionName(kCreateBack)) == "createback");
    CHECK(std::string(ActionName(kCreateBack + 1)) == "?");
    CHECK(std::string(RefusalName(kNoName)) == "the name is empty");
    CHECK(std::string(RefusalName(kModal)) == "a modal dialog stands");

    // names, both ways for the verbs
    for (int x = kSelect; x <= kBack; ++x)
        CHECK(std::string(ActionName(x)) != "?");
    CHECK(std::string(ActionName(kAccept)) == "accept");
    CHECK(std::string(ActionName(kAccountBack)) == "accountback");
    CHECK(std::string(ActionName(0)) == "?");
    CHECK(std::string(RefusalName(kLeaving)) == "the screen is leaving");
    CHECK(std::string(RefusalName(99)) == "?");
}
