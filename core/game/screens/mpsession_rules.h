// FLvibed - the multiplayer front end's server list, account screen (audit 185_ U1), character select (U2) and character create (U3)
// as pages, pure:
// which press the game's own
// handlers act on. Every rule is the game's (docs\game\multiplayer.md "The multiplayer front end"): the screens' text buttons are acted on
// by their mouse handler 0x59A3D0 while their enabled byte +0x498 is set (then the screen's handler gets 0x3004 with the button's id
// +0x4A4: the server list's 0x5714D0, the account screen's 0x573010); the server list's table (ServerTable) selects a row whose flags
// say selectable (row 0, the header, never) and tells the screen 0x300D; each screen, once a choice is made, sets its leaving byte
// (server list +0x110, account screen +0xC0), turns its buttons off and slides out. No game include: core\game\screens\mpsession_screen.cpp
// reads the windows' values into them; tests\unit\mpsession_rules_test.cpp holds them.
#pragma once

namespace mpsessionrules
{
// ---- the server list (vt 0x5E2BDC): its four buttons, by the screen's own fields
enum ServerButton : int
{
    kConnectButton = 0,  // +0xB8 `Connect` (the handler's id 0x3003: the selected server, its password prompt, the connect 0x572100)
    kMainMenuButton = 1, // +0xBC `MainMenu` (back to the main menu)
    kFilterButton = 2,   // +0xC0 `SetFilter` (the filter dialog 0x5637B0 over the screen's filter +0x2A4)
    kRefreshButton = 3,  // +0xD4 `Refresh` (the list emptied and searched again; the handler acts only while [0x67E9F4] is 0)
};
constexpr int kServerButtons = 4;
constexpr int kMaxRows = 64; // the table's rows that fit (+0x4A4..+0x4A8): a handful; more are not read

// The server list's actions (ids): a row's select is the table's own press (its selection +0x4D8 / +0x4DC, then the screen's 0x300D);
// every other action is its button's click.
enum ServerAction : int
{
    kSelect = 21, // arg: the row (1.. : row 0 is the header)
    kConnect = 22,
    kRefresh = 23,
    kFilter = 24,
    kBack = 25,
};

struct ServerState
{
    int rows = 0;                       // the table's rows that fit
    int selected = -1;                  // the table's selected row (-1 none)
    unsigned long long selectable = 0;  // bit r: row r's flags (+0x4C4 + 12 r) bytes 0 and 1 set
    bool shown[kServerButtons] = {};    // +0x6C bit 0
    bool enabled[kServerButtons] = {};  // +0x498
    bool leaving = false;               // +0x110: a choice was made, the screen slides out
};

// ---- the account screen (vt 0x5E2EF4; shown only while the account set has no key): the key's edit and two buttons
enum AccountButton : int
{
    kSelectServerButton = 0, // +0xE4 `SelectServer` (the handler's id 0x3EA: the edit's key, lowercased, CPlayerAccount::SetTextKey)
    kAccountBackButton = 1,  // +0xE8 `Back` (id 0x3E9: back to the main menu)
};
constexpr int kAccountButtons = 2;

enum AccountAction : int
{
    kAccept = 31,
    kAccountBack = 32,
};

struct AccountState
{
    bool shown[kAccountButtons] = {};
    bool enabled[kAccountButtons] = {};
    bool leaving = false; // +0xC0
};

// ---- the character select (vt 0x5E2934, audit 185_ U2): its table and five buttons, by the screen's own fields (controls 0x5674A0,
// handler 0x569670). The handler's ids: 0x3003 LOAD, 0x3001 NEW CHARACTER, 0x3002 DELETE (the question NN_Confirm through 0x488A80 with
// a row selected; its DELETE answers 0x3006 1, then CharDestroy), 0x3E9 / 0x3EA leave (-1 / -2). The game itself keeps LOAD and DELETE
// enabled only while a character is selected and NEW CHARACTER while the account holds under 5 (0x575950() < 5).
enum CharButton : int
{
    kLoadButton = 0,     // +0x2C0 `LoadCharacter`
    kNewButton = 1,      // +0x2C4 `NewCharacter`
    kDeleteButton = 2,   // +0x2C8 `DeleteCharacter`
    kCharBackButton = 3, // +0x2CC `Back` (back to the server list)
    kCharMenuButton = 4, // +0x2D0 `MainMenu`
};
constexpr int kCharButtons = 5;

enum CharAction : int
{
    kCharSelect = 41, // arg: the row (1.. : row 0 is the header)
    kLoad = 42,
    kNewCharacter = 43,
    kDelete = 44,
    kCharBack = 45,
    kCharMenu = 46,
};

struct CharState
{
    int rows = 0;                      // the table's rows that fit
    int selected = -1;                 // the table's selected row (-1 none)
    unsigned long long selectable = 0; // bit r: row r's flags bytes 0 and 1 set
    bool shown[kCharButtons] = {};     // +0x6C bit 0
    bool enabled[kCharButtons] = {};   // +0x498
    bool leaving = false;              // +0x5F0: a choice was made (LOAD, NEW CHARACTER, BACK, MAIN MENU), the screen slides out
    bool asking = false;               // DELETE's question (NN_Confirm, its parent this screen) stands: the game's UI update then runs
                                       // the question alone (0x59E080 while [0x67DCCC] != 0), and its DELETE answer deletes the row
                                       // selected at the answer (0x569670's 0x3006: 0x58D540 / 0x58D0B0), not the one it named
};

// ---- the character create (vt 0x5E1A4C, audit 185_ U3): the name's edit and two buttons, by the screen's own fields (controls
// 0x560310, handler 0x561630). The name is typed into the edit `CharacterName` (+0x110) through the text entry page (the game's key path;
// the edit's own maximum +0x510 = 23 characters, set by the bind). The game itself shows and enables CREATE (`SelectShip`, id 0x300D)
// only while the edit holds a character (its update 0x561790 every frame), and the create 0x561560 does nothing with an empty name; the
// account's five-character limit is the character select's (NEW CHARACTER off at 5) and the server's, nothing of this screen's.
enum CreateButton : int
{
    kCreateButton = 0,     // +0x10C `SelectShip` = CREATE (the handler's id 0x300D: the name to the server, 0x5AA750)
    kCreateBackButton = 1, // +0x108 `Back` (id 0x300C: back to the character select, the result -1)
};
constexpr int kCreateButtons = 2;

enum CreateAction : int
{
    kCreate = 51,
    kCreateBack = 52,
};

struct CreateState
{
    int chars = 0;                   // the name's length in the edit (entries of 12 bytes, +0x4C8 .. +0x4CC)
    int maxChars = 0;                // the edit's maximum +0x510 (23: the bind's)
    bool shown[kCreateButtons] = {}; // +0x6C bit 0
    bool enabled[kCreateButtons] = {};
    bool leaving = false;            // +0xE0: a choice was made, the screen slides out
    bool modal = false;              // a modal dialog stands ([0x67DCCC] != 0: the create's NN_Error 0x738, the wait box): the game's UI
                                     // update then runs that dialog alone, so the screen's buttons take no press
};

// Why a press is refused (0: it may run).
enum Refusal : int
{
    kMay = 0,
    kNoButton = 1,      // the button is not shown
    kDisabled = 2,      // its enabled byte is 0 (the mouse handler does nothing)
    kNoRow = 3,         // a select outside the rows held
    kNotSelectable = 4, // the row's flags say not selectable (the header, an empty row)
    kLeaving = 5,       // the screen has its choice and slides out
    kNoAction = 6,
    kAsking = 7,        // the character select's delete question stands (only its own answers act)
    kNoName = 8,        // CREATE with an empty name (the game hides CREATE and its create does nothing)
    kModal = 9,         // a modal dialog stands over the screen (only the dialog acts)
};

inline int ServerButtonOf(int action)
{
    switch (action)
    {
    case kConnect: return kConnectButton;
    case kRefresh: return kRefreshButton;
    case kFilter: return kFilterButton;
    case kBack: return kMainMenuButton;
    }
    return -1;
}
inline int ServerMay(const ServerState& s, int action, int arg)
{
    if (action == kSelect)
    {
        if (s.leaving)
            return kLeaving;
        if (arg < 0 || arg >= s.rows || arg >= kMaxRows)
            return kNoRow;
        return (s.selectable >> arg) & 1u ? kMay : kNotSelectable;
    }
    const int b = ServerButtonOf(action);
    if (b < 0)
        return kNoAction;
    if (s.leaving)
        return kLeaving;
    if (!s.shown[b])
        return kNoButton;
    return s.enabled[b] ? kMay : kDisabled;
}

inline int AccountButtonOf(int action) { return action == kAccept ? kSelectServerButton : action == kAccountBack ? kAccountBackButton : -1; }
inline int AccountMay(const AccountState& s, int action)
{
    const int b = AccountButtonOf(action);
    if (b < 0)
        return kNoAction;
    if (s.leaving)
        return kLeaving;
    if (!s.shown[b])
        return kNoButton;
    return s.enabled[b] ? kMay : kDisabled;
}

inline int CharButtonOf(int action)
{
    switch (action)
    {
    case kLoad: return kLoadButton;
    case kNewCharacter: return kNewButton;
    case kDelete: return kDeleteButton;
    case kCharBack: return kCharBackButton;
    case kCharMenu: return kCharMenuButton;
    }
    return -1;
}
inline int CharMay(const CharState& s, int action, int arg)
{
    if (action == kCharSelect)
    {
        if (s.asking)
            return kAsking;
        if (s.leaving)
            return kLeaving;
        if (arg < 0 || arg >= s.rows || arg >= kMaxRows)
            return kNoRow;
        return (s.selectable >> arg) & 1u ? kMay : kNotSelectable;
    }
    const int b = CharButtonOf(action);
    if (b < 0)
        return kNoAction;
    if (s.asking)
        return kAsking;
    if (s.leaving)
        return kLeaving;
    if (!s.shown[b])
        return kNoButton;
    return s.enabled[b] ? kMay : kDisabled;
}

inline int CreateButtonOf(int action) { return action == kCreate ? kCreateButton : action == kCreateBack ? kCreateBackButton : -1; }
inline int CreateMay(const CreateState& s, int action)
{
    const int b = CreateButtonOf(action);
    if (b < 0)
        return kNoAction;
    if (s.modal)
        return kModal;
    if (s.leaving)
        return kLeaving;
    if (action == kCreate && s.chars <= 0)
        return kNoName;
    if (!s.shown[b])
        return kNoButton;
    return s.enabled[b] ? kMay : kDisabled;
}

inline const char* RefusalName(int r)
{
    static const char* const k[] = {"may", "the button is not shown", "the button is off", "no such row", "the row is not selectable",
                                    "the screen is leaving", "no such action", "the delete question stands", "the name is empty",
                                    "a modal dialog stands"};
    return r >= 0 && r <= kModal ? k[r] : "?";
}
inline const char* ActionName(int a)
{
    static const char* const kServer[] = {"select", "connect", "refresh", "filter", "back"};
    static const char* const kAccount[] = {"accept", "accountback"};
    static const char* const kChar[] = {"charselect", "load", "new", "delete", "charback", "charmenu"};
    if (a >= kSelect && a <= kBack)
        return kServer[a - kSelect];
    if (a >= kAccept && a <= kAccountBack)
        return kAccount[a - kAccept];
    if (a >= kCharSelect && a <= kCharMenu)
        return kChar[a - kCharSelect];
    if (a == kCreate)
        return "create";
    if (a == kCreateBack)
        return "createback";
    return "?";
}
} // namespace mpsessionrules
