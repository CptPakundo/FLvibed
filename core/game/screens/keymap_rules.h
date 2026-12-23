// FLvibed - the Options screen's CONTROLS page (NN_Preferences page 0, the key table) as part of the Options page (audit 176_ U4),
// pure: when a key button opens the capture, which keys the binder refuses, when the capture offers CLEAR, and what a key that
// another command holds does. Every rule is the game's, read in Freelancer.exe (HDE 0.7.1): the capture 0x4AFB80, the binder
// 0x4AD600 (reached through the window's button hook 0x4ADA40 "OnButton"), the handler PrefsMessage 0x4AC0A0's page-0 branch.
// The capture itself is the game's window and look (the maintainer's card of 17 Nov 2026, item 1: no HUD 2 look until the maintainer answers).
// No game include: core\game\screens\prefs_screen.cpp reads the values; tests\unit\prefs_rules_test.cpp holds them.
#pragma once

namespace keymaprules
{
// The keys the binder refuses (0x4AD600's first loop over the table at 0x611E28, 8 entries): the capture keeps waiting, the key
// binds nothing. Shift, Ctrl, Alt (modifiers only), Escape, F1, the left mouse button (-1: the key map's mouse code) and the two
// Windows keys.
constexpr int kRefusedKeys[] = {0x10, 0x11, 0x12, 0x1B, 0x70, -1, 0x5B, 0x5C};
inline bool BinderRefuses(int key)
{
    for (int k : kRefusedKeys)
        if (k == key)
            return true;
    return false;
}

// A row's key button opens the capture (0x4AFB80) only when the row's command has a kind (+0x24 of its 0x2C-byte record, non-zero)
// and is editable (+0x28 non-zero); otherwise the click does nothing.
inline bool CaptureOpens(int kind, bool editable) { return kind != 0 && editable; }

// The capture offers CLEAR (+0x4F4, word 0x698) for the primary key unless the command's kind is 3, for the secondary key only
// when the kind is 2 (0x4AFB80); CANCEL (+0x4F8) always.
inline bool ClearOffered(int kind, bool secondary) { return secondary ? kind == 2 : kind != 3; }

// What a key the binder takes does (0x4AD600): it searches the four groups' records for the same key and modifiers, primary
// first (+0x87D 0) then secondary (+0x87D 1). Found: the conflict question (text 0x5EB with the other command's key and name;
// YES = overwrite: the other command's key cleared, this one bound; NO = nothing). Not found: bound at once, and the page counts
// as changed (+0x848 = 1: CANCEL lit, leaving asks the Leave question).
enum class KeyResult : int
{
    Refused = 0, // the key is in the refused table: still waiting
    Bound,       // no other command holds it: bound
    Conflict,    // another command holds it: the question
};
inline KeyResult OnKey(int key, bool heldByAnother)
{
    if (BinderRefuses(key))
        return KeyResult::Refused;
    return heldByAnother ? KeyResult::Conflict : KeyResult::Bound;
}
} // namespace keymaprules
