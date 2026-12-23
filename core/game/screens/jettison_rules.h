// FLvibed - the jettison panel's JETTISON in the INVENTORY (in space): the game's own rules, pure (audit 178_ U2). Read [dis] in
// NN_Inventory's control handler 0x479D10, the JettisonAcceptButton (+0x934) branch 0x47A9F2-0x47AA6B (docs\game
// "Mount, jettison, the final stage"), in the game's order:
//   the panel is hidden first (0x4795F0(0)), whatever follows; then, silently, nothing more unless the window has a selected
//   row (+0x3A4 != -1), its +0x4E3 is 0, the selected item (InvSelected 0x47E790) is not mounted (+0xC) and the player's
//   object exists (GetPlayerIObj 0x54BAF0); then the player object's IObjRW +4 vtable slot 14 (+0x38, JettisonCargo 0x5467E0)
//   with (the item's id, the window's count +0x93C, the client id), the window's +0x914 = 1.0f (a one-second timer its
//   update 0x47B310 counts down), and the Neural Net line cargo_jettisoned.
// The game sends whatever count the window holds. A count outside 1..the item's stack is not refused here: it goes to the
// window's own button (the game decides; no page answer of its own where the game's might differ, audit 178_ U1 VERIFY).
// No game include: tests\unit\jettison_rules_test.cpp holds them.
#pragma once

namespace jettisonrules
{
// What a press reads from the window itself, at its moment.
struct Ask
{
    bool read = false;     // the window (an NN_Inventory) and its accept button found
    int row = -1;          // the window's selected row (+0x3A4)
    bool busy = false;     // the window's +0x4E3 (no non-zero writer found: always 0, audit 178_ U0)
    bool item = false;     // InvSelected answered an item
    bool mounted = false;  // that item's +0xC
    bool player = false;   // the player's object (in space)
    int count = 0;         // the window's count (+0x93C)
    int stack = 0;         // the item's count now (EquipDesc +0x14)
};

// The press's answer.
enum Answer
{
    kThrow = 0,   // the panel hides and the item goes: JettisonCargo, the timer, the line
    kNotRead = 1, // no window or no accept button: nothing (the runner refuses)
    kHideOnly,    // the game's silent checks stop it after the panel hides: no row, +0x4E3, no item, mounted, no player object
    kToWindow,    // a count outside 1..the stack: the window's own button decides
};

// The runner's May: the game's button always answers (its panel hides before any check), so the page refuses only what it
// cannot read.
inline int May(const Ask& a) { return a.read ? 0 : kNotRead; }

// What the press does, in the game's order. (The game reads InvSelected without a null test: a selected row with no item is
// not reachable; the page hides the panel only.)
inline int Decide(const Ask& a)
{
    if (!a.read)
        return kNotRead;
    if (a.row == -1 || a.busy || !a.item || a.mounted || !a.player)
        return kHideOnly;
    if (a.count < 1 || a.count > a.stack)
        return kToWindow;
    return kThrow;
}
} // namespace jettisonrules
