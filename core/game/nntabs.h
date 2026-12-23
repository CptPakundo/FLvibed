// FLvibed - the NeuroNet's tabs, pure: their order, their words, the step between them and the press held through a slide
// (modules\hud\docs\UI_HUD2_SKIN.md 6.1 "Every NeuroNet window stays one step away"). The HUD's strip draws them and the pad steps them;
// both ask through core\game\nnwin.*, which is this over the game's window manager.
#pragma once

namespace nntabs
{
// The game's commands, the Roots' own (0x45B8F0): one path for a click and a key.
constexpr int kCmdMap = 0x63, kCmdStatus = 0x65, kCmdInventory = 0x66, kCmdLog = 0x67, kCmdChat = 0x68, kCmdGroup = 0x69, kCmdInfo = 0x6A;

struct Tab
{
    int cmd; // (its name: HUD 2's one table of the buttons' names, modules\hud\src\h2\h2_buttonnames.h, kBnLog on in this order)
};
// The game's own order, its top-right buttons left to right (Log 3310, Map 3417, Inventory 3527, Status 3632, Info 3736 at 4K): Shockwave via the maintainer,
// 7 Nov 2026, "Position of Map and Inventory should be swapped ... to match vanilla UI button positions in the upper-right corner" (was: the map in the middle).
constexpr Tab kTabs[] = {{kCmdLog}, {kCmdMap}, {kCmdInventory}, {kCmdStatus}, {kCmdInfo}, {kCmdChat}, {kCmdGroup}};
constexpr int kSinglePlayerTabs = 5, kAllTabs = 7;

// CHAT and GROUP exist in multiplayer only, as the game's box builds them.
inline int Count(bool multiplayer) { return multiplayer ? kAllTabs : kSinglePlayerTabs; }

// The tab of a command, -1 for none of the shown ones.
inline int IndexOf(int cmd, bool multiplayer)
{
    const int n = Count(multiplayer);
    for (int i = 0; i < n; ++i)
        if (kTabs[i].cmd == cmd)
            return i;
    return -1;
}

// A window on its way from flight that takes the pad from the ship: the five single-player tabs, whose roots the frame's mode reads as a window
// (gamemode::SpaceWindowOpen). From the manager's open until that root stands (about 0.7 s) the mode reads flight while HUD 2 already stands the
// page's cover, so the flight dispatch steps aside for these (controller.cpp Mode::Space; audit 313_: the D-pad's right dropped a mine under
// INVENTORY). CHAT and GROUP stand in flight in multiplayer: the ship keeps the pad.
inline bool TakesPadFromFlight(int cmd) { return IndexOf(cmd, false) >= 0; }

// The neighbour of `index`, wrapping.
inline int Step(int index, int dir, int count)
{
    if (count <= 0)
        return -1;
    const int i = (index + (dir < 0 ? -1 : 1)) % count;
    return i < 0 ? i + count : i;
}

// The game loses a press during a slide (0x45CCF0 returns at once), so a press then is held and sent the first frame after. The last
// press wins, so two bumper presses land on the second tab, one slide later. A hold that outlasts kHoldSeconds is dropped: never late.
constexpr float kHoldSeconds = 2.0f;
// The bumpers pick, the pause opens (the maintainer, 7 Nov 2026: "the player 'spams' the shoulder buttons to highlight the tab they want, and when the player stops
// spamming THEN you open the highlighted tab"): a step only moves the held press; it goes once no step came for this long.
constexpr float kSettleSeconds = 0.45f; // (the maintainer on the pad, 7 Nov 2026: 0.5 tried, "0.45 s feels better")

struct Press
{
    int cmd = 0;       // the command held, 0 none
    bool close = false; // the held press closes the window: it is sent even though it is the open one
    float left = 0;
    float settle = 0; // a picked tab waits this long for the next step

    bool Held() const { return cmd != 0; }
    void Clear() { cmd = 0, close = false, left = 0, settle = 0; }
    // A bumper's step to `want`: held (and shown) until the steps stop for kSettleSeconds; back on the open window's own tab: nothing to send.
    void Pick(int want, int open)
    {
        if (want == open)
        {
            Clear();
            return;
        }
        cmd = want, close = false, settle = kSettleSeconds, left = kHoldSeconds + kSettleSeconds;
    }
    // Where a step starts from: the press already held, else the open window.
    int Target(int open) const { return cmd ? cmd : open; }

    // Go to `want`. Returns the command to send now, 0 for none. The open window's own command would close it, so it only cancels a hold.
    int Go(int want, int open, bool busy)
    {
        if (busy)
        {
            cmd = want, close = false, left = kHoldSeconds;
            return 0;
        }
        Clear();
        return want == open ? 0 : want;
    }
    // Close the open window: the game's same command again.
    int Close(int open, bool busy)
    {
        if (!open && !busy)
            return 0;
        if (busy)
        {
            cmd = open ? open : cmd, close = true, left = kHoldSeconds;
            return 0;
        }
        Clear();
        return open;
    }
    // Once a frame. Returns the command to send now, 0 for none. A pick belongs to its window: with none open and none sliding (a close,
    // dock, launch, load or multiplayer leave) the hold is dropped, and a held tab this game does not show (CHAT, GROUP in single player)
    // is never sent (mode tests U3, audit 182_: the late send).
    int Tick(float dt, int open, bool busy, bool multiplayer)
    {
        if (!cmd)
            return 0;
        if ((!open && !busy) || IndexOf(cmd, multiplayer) < 0)
        {
            Clear();
            return 0;
        }
        if (settle > 0)
        {
            settle -= dt;
            return 0;
        }
        if (busy)
        {
            left -= dt;
            if (left <= 0)
                Clear();
            return 0;
        }
        const int send = cmd;
        const bool closing = close;
        Clear();
        if (closing)
            return send == open ? send : 0; // (the window it meant has gone already)
        return send == open ? 0 : send;
    }
};
} // namespace nntabs
