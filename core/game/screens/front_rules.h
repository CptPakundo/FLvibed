// FLvibed - the front end's main menu and its load screen (character select) as pages (audit 176_ U3), pure: which press the game's
// own handlers act on. Every rule is the game's (docs\game\menus.md "Main menu, load screens, pause menu"): the main menu's
// buttons are acted on by their mouse handler 0x5664A0 while their enabled byte +0xE6 is set (then the menu's handler 0x566BD0 gets
// 0x3004 with the button's id); the load screen's buttons by 0x59A3D0 while +0x498 is set (then 0x56C360 gets 0x3004 with +0x4A4);
// its list's click selects a row and tells the screen 0xF001 (item id, row). No game include: core\game\screens\front_screen.cpp
// reads the windows' values into them; tests\unit\front_rules_test.cpp holds them.
#pragma once

namespace frontrules
{
// ---- the main menu (static 0x67B780, vt 0x5E27CC): five unnamed front buttons, by their id (+0xEC), in the menu's order
constexpr int kMainButtons = 5;
constexpr unsigned kMainIds[kMainButtons] = {0x10, 0x03, 0x04, 0x0A, 0x0B}; // NEW GAME, LOAD GAME, MULTIPLAYER, OPTIONS, EXIT

// The main menu's actions (ids): each the menu's own click of that button (menu::ClickMainButton: the parent's 0x3004 with the id).
enum MainAction : int
{
    kNewGame = 1,
    kLoadGame = 2,
    kMultiplayer = 3,
    kOptions = 4,
    kExit = 5,
};
inline int MainSlotOf(int action) { return action >= kNewGame && action <= kExit ? action - kNewGame : -1; }
inline int MainActionOf(unsigned id)
{
    for (int i = 0; i < kMainButtons; ++i)
        if (kMainIds[i] == id)
            return kNewGame + i;
    return 0;
}

struct MainState
{
    bool shown[kMainButtons] = {};   // +0x6C bit 0
    bool enabled[kMainButtons] = {}; // +0xE6 (the mouse handler acts only while it is set)
};

// ---- the load screen (character select, static 0x67AE10, vt 0x5E2A84): its three buttons and its list (+0xD8)
enum LoadButton : int
{
    kLoadCharacter = 0,   // +0xC8, id 0x3003: the load
    kDeleteCharacter = 1, // +0xCC, id 0x3002: the delete (its first press asks; the screen's +0x318 stands while it asks)
    kBackButton = 2,      // `MainMenu`: back to the main menu
};
constexpr int kLoadButtons = 3;

// The load screen's actions (ids): a row's select is the list's own click (+0x8AC written, then the screen's 0xF001 with the row's
// item id); the load is the message LoadCharacter's release sends (0x3004 with its id); delete and back are their buttons' clicks.
enum LoadAction : int
{
    kSelect = 11, // arg: the row
    kLoad = 12,
    kDelete = 13,
    kBack = 14,
};

struct LoadState
{
    int rows = 0;          // the list's +0x8A4
    int selected = -1;     // the list's +0x8AC
    bool shown[kLoadButtons] = {};
    bool enabled[kLoadButtons] = {}; // +0x498
    bool asking = false;   // the screen's +0x318: its delete question stands (0x56C360 hides the list and the buttons meanwhile)
};

// Why a press is refused (0: it may run): the game's own gates, beside the page's one (a question standing).
enum Refusal : int
{
    kMay = 0,
    kNoButton = 1, // the button is not shown
    kDisabled = 2, // its enabled byte is 0 (the mouse handler does nothing)
    kNoRow = 3,    // a select outside the rows held
    kAsking = 4,   // the load screen's delete question stands
    kNoAction = 5,
};

inline int MainMay(const MainState& s, int action)
{
    const int i = MainSlotOf(action);
    if (i < 0)
        return kNoAction;
    if (!s.shown[i])
        return kNoButton;
    return s.enabled[i] ? kMay : kDisabled;
}

inline int LoadButtonOf(int action)
{
    switch (action)
    {
    case kLoad: return kLoadCharacter;
    case kDelete: return kDeleteCharacter;
    case kBack: return kBackButton;
    }
    return -1;
}
inline int LoadMay(const LoadState& s, int action, int arg)
{
    if (action == kSelect)
        return s.asking ? kAsking : arg >= 0 && arg < s.rows ? kMay : kNoRow;
    const int b = LoadButtonOf(action);
    if (b < 0)
        return kNoAction;
    if (s.asking)
        return kAsking;
    if (!s.shown[b])
        return kNoButton;
    return s.enabled[b] ? kMay : kDisabled;
}

inline const char* RefusalName(int r)
{
    static const char* const k[] = {"may", "the button is not shown", "the button is off", "no such row", "the delete question stands",
                                    "no such action"};
    return r >= 0 && r <= kNoAction ? k[r] : "?";
}
inline const char* ActionName(int a)
{
    static const char* const kMain[] = {"newgame", "loadgame", "multiplayer", "options", "exit"};
    static const char* const kLoad[] = {"select", "load", "delete", "back"};
    if (a >= kNewGame && a <= kExit)
        return kMain[a - kNewGame];
    if (a >= kSelect && a <= kBack)
        return kLoad[a - kSelect];
    return "?";
}
} // namespace frontrules
