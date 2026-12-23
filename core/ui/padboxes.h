// FLvibed - the pad's two boxes as HUD 2 draws them: the on-screen keyboard (modules\controller\src\impl\osk.cpp) and the weapon groups'
// editor (wgroups.cpp). The Controller module owns what they do - the focus, the presses, what is typed - and publishes what stands (Publish);
// HUD 2 draws it in its own design (modules\hud\src\h2_letters.*, h2\h2_groupedit.*) and says so (Drawn), and the older drawing of the same box
// stands down (Turn). On the classic HUD nothing is said here and the older one draws as ever.
// Pure: no header that reaches the game. What is typed is nowhere in it: the keyboard's view knows its keys, never the text.
#pragma once
#include "common.h"

#include <string>
#include <vector>

namespace padboxes
{
// ---- the keyboard: rows of ten keys and a wide row under them (SPACE, BACKSPACE, DONE or SEND)
constexpr int kLetterCols = 10, kLetterRows = 5, kWideKeys = 3;
constexpr int kWideSpan[kWideKeys] = {4, 3, 3}; // (of the ten columns)
constexpr int kLetterKeys = kLetterCols * kLetterRows;
struct LettersView
{
    const wchar_t* rows[kLetterRows] = {}; // the letters as they are typed now (the shift layer's while it is on)
    const wchar_t* done = L"";             // the last wide key's word
    int focus = 0;                         // 0 .. kLetterKeys - 1 row by row, then the wide keys
    bool shift = false, lock = false;      // ... for the next letter; until it is taken back
    bool block = false;                    // over the chat in flight: at the typing block's place (core\ui\typeblock.h), else by the field it types into
};
// the key a place of the grid is: a wide key covers its columns
constexpr int KeyAt(int row, int col)
{
    if (row < kLetterRows)
        return row * kLetterCols + col;
    int k = 0;
    for (int from = kWideSpan[0]; k + 1 < kWideKeys && col >= from; from += kWideSpan[k])
        ++k;
    return kLetterKeys + k;
}

// ---- the weapon groups' editor: the guns of the ship and whether each is in the group shown, which is the active one
constexpr int kGroupsShown = 3; // (modules\controller\src\impl\wgroups_rules.h kGroups)
struct GroupGun
{
    std::wstring name;
    bool on = false, can = true; // in the group; it can be switched (the game has a command for its first ten weapons)
};
struct GroupsView
{
    int group = 1;     // 1 ..
    unsigned with = 0; // the groups that have guns (bit g - 1); 0 not known
    int focus = 0;
    std::vector<GroupGun> guns;
};

// ---- the views (null, or false: nothing stands)
struct Publish
{
    bool (*letters)(LettersView& out) = nullptr;
    bool (*groups)(GroupsView& out) = nullptr;
};
inline Publish view = {};
// ---- whether HUD 2 draws one: `may` it can now, `drew` its last frame did
struct Hud
{
    bool (*lettersMay)() = nullptr;
    bool (*lettersDrew)() = nullptr;
    bool (*groupsMay)() = nullptr;
    bool (*groupsDrew)() = nullptr;
};
inline Hud hud = {};
inline bool Says(bool (*f)()) { return f && f(); }

// WHOSE A BOX IS NOW, asked by the older drawing each frame it stands: HUD 2's while it draws it, and for kWaitMs after it opened or was last
// drawn while HUD 2 says it can (its first frame may be in the making); after that the older one's, so a box is never missing and never twice
constexpr ULONGLONG kWaitMs = 1500;
struct Turn
{
    ULONGLONG at = 0; // opened, or last seen drawn by HUD 2
    void Open(ULONGLONG now) { at = now; }
    bool Hud2(bool may, bool drew, ULONGLONG now)
    {
        if (drew)
            at = now;
        return drew || (may && now - at < kWaitMs);
    }
};
} // namespace padboxes
