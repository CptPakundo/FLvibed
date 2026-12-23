// FLvibed - the in-game save / load window's rules (NN_LoadSave as a page, audit 176_ U2), pure: which of its buttons the game
// enables for a selection, which press its own handler acts on, and which confirm a press asks. Every rule is the game's, read in
// Freelancer.exe (HDE 0.7.1, Ghidra, 17 Nov 2026): the window's message handler 0x486CA0 (vt[0x5C]), its panel fill 0x487CB0
// and its save 0x487550 (docs\game\menus.md "In-game load/save screen"). No game include: core\game\screens\saves_screen.cpp
// reads the window's values into them; tests\unit\saves_rules_test.cpp holds them.
#pragma once

namespace savesrules
{
// The window's mode, +0x334 (0x488970's argument): 1 load, 2 save.
enum Mode : int
{
    kLoadMode = 1,
    kSaveMode = 2,
};

// The window's five buttons, in its own order: the control at +0x5AC + 4 * i, its enabled byte at +0x5D4 + i (0x487CB0 writes
// both the byte and the control's look); the handler acts on a click only while the byte is set.
enum Button : int
{
    kSaveButton = 0,   // LoadSave_SaveGame (+0x5AC): 0x487550, the save (save mode)
    kLoadButton = 1,   // LoadSave_LoadGame (+0x5B0): 0x4880F0(+0xE88), the load-by-index (load mode)
    kDeleteButton = 2, // LoadSave_Delete (+0x5B4): NN_Confirm with IDS 1884, the confirm state 1
    kMainButton = 3,   // LoadSave_MainMenu (+0x5B8): NN_Confirm with IDS 1883, the confirm state 2
    kResumeButton = 4, // LoadSave_ResumeGame (+0x5BC): 0x4A7690(+0x330), the window closed
};
constexpr int kButtons = 5;

// What the game enables (0x487CB0): no row selected (-1, its argument after a save or delete): SAVE, MAIN MENU, RESUME;
// a row: all five, but a row whose record has +0x200 or +0x201 set (the autosave and the restart: the game's own saves)
// keeps SAVE and DELETE off. `out[kButtons]` gets 1 / 0.
inline void Enabled(bool selected, bool protectedRow, bool* out)
{
    out[kSaveButton] = !selected || !protectedRow;
    out[kLoadButton] = selected;
    out[kDeleteButton] = selected && !protectedRow;
    out[kMainButton] = true;
    out[kResumeButton] = true;
}

// The confirm a press opens (NN_Confirm, the window's +0x338 state while it stands), with its text's IDS.
enum Confirm : int
{
    kNoConfirm = 0,
    kDeleteConfirm = 1,    // IDS 1884 (0x75C), the save's description formatted in
    kMainMenuConfirm = 2,  // IDS 1883 (0x75B)
    kOverwriteConfirm = 4, // IDS 1798 (0x706)
};
inline int ConfirmIds(int confirm)
{
    return confirm == kDeleteConfirm ? 1884 : confirm == kMainMenuConfirm ? 1883 : confirm == kOverwriteConfirm ? 1798 : 0;
}

// The save's outcome (0x487550): with a row selected whose description equals the edit's text (as typed, before the empty text
// takes the "save<N>" template), the game asks to overwrite that save; else it writes a new one at once.
inline int SaveConfirm(bool selected, bool descriptionEqual) { return selected && descriptionEqual ? kOverwriteConfirm : kNoConfirm; }

// The page's actions (ids), each the window's own control: a row's select is the list's own message to the window
// (vt[0x5C](0xF001, 0, row)), every other one the window's own button (or the X).
enum Action : int
{
    kSelect = 1,   // arg: the row
    kLoad = 2,
    kSave = 3,
    kDelete = 4,
    kMainMenu = 5,
    kResume = 6,
    kClose = 7,    // the X, LoadSave_Close (+0x1788): no enabled byte, always closes
};

// The window as the rules see it.
struct State
{
    int mode = 0;
    int rows = 0;          // +0xE80, the names column's rows held
    int selected = -1;     // +0xE88
    bool enabled[kButtons] = {};
    bool shown[kButtons] = {}; // the button shown (the mode decides: SAVE in save mode, LOAD in load mode)
    bool closeShown = false;
    int confirm = 0;       // +0x338: a confirm the window opened and waits on
    bool singlePlayer = true;
};

// Does the pad's focus select the rows it passes? While loading: one row lit, its save's facts beside it. While saving a select writes that row's
// description over the name the player typed (0x486CA0): there a row is selected only by a press on it.
inline bool FocusSelects(int mode) { return mode != kSaveMode; }

// Why a press is refused (0: it may run). The window's own gates in its handler's order, beside the page's: a confirm already
// up (the window waits on it; its own buttons lie under the modal box), multiplayer (the window has no load or save there).
enum Refusal : int
{
    kMay = 0,
    kNoButton = 1,    // the window does not show that button in this mode
    kDisabled = 2,    // its enabled byte is 0 (the handler returns without acting)
    kNoSelection = 3, // LOAD / DELETE with no row selected (+0xE88 == -1: the handler returns)
    kNoRow = 4,       // a select outside the rows held (the handler's range check keeps the old selection)
    kConfirmUp = 5,   // the window's confirm stands
    kMultiplayer = 6, // the window exists in single player only
    kNoAction = 7,
};
inline int ButtonOf(int action)
{
    switch (action)
    {
    case kLoad: return kLoadButton;
    case kSave: return kSaveButton;
    case kDelete: return kDeleteButton;
    case kMainMenu: return kMainButton;
    case kResume: return kResumeButton;
    }
    return -1;
}
inline int ActionMay(const State& s, int action, int arg)
{
    if (!s.singlePlayer)
        return kMultiplayer;
    if (s.confirm != kNoConfirm)
        return kConfirmUp;
    if (action == kSelect)
        return arg >= 0 && arg < s.rows ? kMay : kNoRow;
    if (action == kClose)
        return s.closeShown ? kMay : kNoButton;
    const int b = ButtonOf(action);
    if (b < 0)
        return kNoAction;
    if (!s.shown[b])
        return kNoButton;
    if (!s.enabled[b])
        return kDisabled;
    if ((action == kLoad || action == kDelete) && s.selected == -1)
        return kNoSelection;
    return kMay;
}

inline const char* RefusalName(int r)
{
    static const char* const k[] = {"may", "no such button in this mode", "the button is off", "no row selected",
                                    "no such row", "a confirm stands", "multiplayer", "no such action"};
    return r >= 0 && r <= kNoAction ? k[r] : "?";
}
inline const char* ActionName(int a)
{
    static const char* const k[] = {"?", "select", "load", "save", "delete", "mainmenu", "resume", "close"};
    return a >= kSelect && a <= kClose ? k[a] : "?";
}
} // namespace savesrules
