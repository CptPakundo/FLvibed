// core\game\screens\saves_rules.h (pure): the in-game save / load window's enabled buttons per selection, the confirm each press
// opens, the save's overwrite rule and the press rule (audit 176_ U2; 0x486CA0, 0x487CB0, 0x487550).
#include "test.h"

#include "../../core/game/screens/saves_rules.h"

using namespace savesrules;

static State Window(int mode, bool selected, bool protectedRow)
{
    State s;
    s.mode = mode, s.rows = 10, s.selected = selected ? 3 : -1;
    Enabled(selected, protectedRow, s.enabled);
    s.shown[kSaveButton] = mode == kSaveMode;
    s.shown[kLoadButton] = mode == kLoadMode;
    s.shown[kDeleteButton] = s.shown[kMainButton] = s.shown[kResumeButton] = true;
    s.closeShown = true;
    return s;
}

void Test_saves_rules()
{
    // 0x487CB0: what the game enables
    bool e[kButtons] = {};
    Enabled(false, false, e); // no selection: SAVE, MAIN MENU, RESUME
    CHECK(e[kSaveButton] && !e[kLoadButton] && !e[kDeleteButton] && e[kMainButton] && e[kResumeButton]);
    Enabled(true, false, e); // a row: all five
    CHECK(e[kSaveButton] && e[kLoadButton] && e[kDeleteButton] && e[kMainButton] && e[kResumeButton]);
    Enabled(true, true, e); // the autosave / restart row (+0x200 / +0x201): SAVE and DELETE off, LOAD on
    CHECK(!e[kSaveButton] && e[kLoadButton] && !e[kDeleteButton] && e[kMainButton] && e[kResumeButton]);

    // the confirms' texts
    CHECK(ConfirmIds(kDeleteConfirm) == 1884);
    CHECK(ConfirmIds(kMainMenuConfirm) == 1883);
    CHECK(ConfirmIds(kOverwriteConfirm) == 1798);
    CHECK(ConfirmIds(kNoConfirm) == 0);

    // 0x487550: overwrite asked only over the selected row with its description unchanged
    CHECK(SaveConfirm(true, true) == kOverwriteConfirm);
    CHECK(SaveConfirm(true, false) == kNoConfirm);
    CHECK(SaveConfirm(false, true) == kNoConfirm);

    // the press rule: save mode, nothing selected
    State s = Window(kSaveMode, false, false);
    CHECK(ActionMay(s, kSave, 0) == kMay);
    CHECK(ActionMay(s, kLoad, 0) == kNoButton); // no LOAD in save mode
    CHECK(ActionMay(s, kDelete, 0) == kDisabled);
    CHECK(ActionMay(s, kMainMenu, 0) == kMay);
    CHECK(ActionMay(s, kResume, 0) == kMay);
    CHECK(ActionMay(s, kClose, 0) == kMay);
    CHECK(ActionMay(s, kSelect, 0) == kMay);
    CHECK(ActionMay(s, kSelect, 9) == kMay);
    CHECK(ActionMay(s, kSelect, 10) == kNoRow); // outside the rows held
    CHECK(ActionMay(s, kSelect, -1) == kNoRow);
    // a row selected; the autosave row refused for SAVE and DELETE
    s = Window(kSaveMode, true, false);
    CHECK(ActionMay(s, kDelete, 0) == kMay);
    s = Window(kSaveMode, true, true);
    CHECK(ActionMay(s, kSave, 0) == kDisabled);
    CHECK(ActionMay(s, kDelete, 0) == kDisabled);
    // load mode
    s = Window(kLoadMode, false, false);
    CHECK(ActionMay(s, kSave, 0) == kNoButton);
    CHECK(ActionMay(s, kLoad, 0) == kDisabled);
    s = Window(kLoadMode, true, true);
    CHECK(ActionMay(s, kLoad, 0) == kMay); // the autosave loads
    s.enabled[kLoadButton] = true, s.selected = -1; // an enabled byte with no selection: the handler still returns
    CHECK(ActionMay(s, kLoad, 0) == kNoSelection);
    // a confirm standing, multiplayer, an unknown action
    s = Window(kLoadMode, true, false);
    s.confirm = kDeleteConfirm;
    CHECK(ActionMay(s, kLoad, 0) == kConfirmUp);
    s.confirm = kNoConfirm, s.singlePlayer = false;
    CHECK(ActionMay(s, kClose, 0) == kMultiplayer);
    s.singlePlayer = true;
    CHECK(ActionMay(s, 99, 0) == kNoAction);
    s.closeShown = false;
    CHECK(ActionMay(s, kClose, 0) == kNoButton);

    CHECK(ButtonOf(kSave) == kSaveButton && ButtonOf(kResume) == kResumeButton && ButtonOf(kSelect) == -1 && ButtonOf(kClose) == -1);
    // the pad's focus picks the row it passes while loading, never while saving: a name typed stays (23 Dec 2026)
    CHECK(FocusSelects(kLoadMode) && !FocusSelects(kSaveMode));
    CHECK(RefusalName(kNoAction)[0] != '?' && RefusalName(99)[0] == '?');
}
