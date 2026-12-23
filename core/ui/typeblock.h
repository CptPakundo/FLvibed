// FLvibed - the pad's typing block under HUD 2 (the maintainer, 22 Nov 2026: "move away the typing interface so
// it doesn't block the chat rows"): one block at the bottom right, top to bottom HUD 2's chat line, the on-screen keyboard, its prompt pills.
// The left column stays the chat's, the lower centre empty. One rectangle for its three owners: the keyboard (modules\controller\src\impl\
// osk.cpp), its pills (promptbar.cpp) and the line (modules\hud\src\chatline.cpp). Pure: pixels from the screen and the settings given.
// Not over a page or the map (the line stands in the prompt lane there, audit 185_ U5), not on the classic HUD, not the save screen's keyboard.
#pragma once
#include "clock.h"
#include "common.h"
#include "game/textfit.h"

#include <algorithm>
#include <cmath>

namespace typeblock
{
// The keyboard's grid as osk.cpp builds it: 10 columns, 5 key rows and the wide row, a cell of 0.042 H x the text size, 0.12 cell apart,
// 0.4 cell of frame each side: 12.12 cells wide, 7.64 tall
constexpr int kCols = 10, kRows = 6;
constexpr float kCellH = 0.042f, kGap = 0.12f, kFrame = 0.8f;
inline float PanelCells(int n) { return n * (1 + kGap) + kGap + kFrame; }
constexpr float kPillH = 0.040f, kPillRowGap = 0.008f; // the pills' height (2 x promptbar's half) and their rows' gap, of H
constexpr int kPillRows = 2;                           // the rows the block keeps for its pills
constexpr float kAir = 0.0075f;                        // between the line, the keyboard and the pills, of H
constexpr float kLineH = 0.0700f;                      // the line's pad plate (chatline_page.h PlaceOf)
constexpr float kRightmost = 0.60f;                    // the keyboard never left of this (of W): the lower centre stays empty

// HUD 2 says each frame whether its chat line stands outside the prompt lane (modules\hud\src\chatline.cpp Draw: no page, no map); the
// keyboard and its pills ask Wanted. Fresh for 250 ms: with HUD 2 gone (the classic HUD) the marks stop and the block with them.
inline ULONGLONG g_wantedAt = 0;
inline void Mark(bool want) { g_wantedAt = want ? flclock::WallMs64() : 0; }
inline bool Wanted() { return g_wantedAt && flclock::WallMs64() - g_wantedAt < 250; }
// ... and whether HUD 2's CHAT page stands: it is drawn after the pad's screens, so HUD 2 draws the keyboard over it itself
// (views.h DeviceView::DrawOver) and the pad's own pass leaves it out (modules\controller\src\impl\padmenus.cpp Draw).
inline ULONGLONG g_overPageAt = 0;
inline void MarkOverPage(bool over) { g_overPageAt = over ? flclock::WallMs64() : 0; }
inline bool OverPage() { return g_overPageAt && flclock::WallMs64() - g_overPageAt < 250; }

// The new flight HUD says each frame where its arch and the panels of its right column stand (modules\hud\src\h2_game.cpp), all of them
// fixtures: the block moves, never they. The arch's circle (its centre, its rim and the room it keeps from an outline), the panels' room
// from the screen's edges, the free strip between the target card and the supplies (`top`, `foot`) and the left edge of what stands in the
// bottom corner (`left`; none there: 0), each with the room kept; pixels. Every owner of the block asks Pad, so the block clears them in Pad
// alone. Fresh for 250 ms, as the mark above; never said (the old HUD): the block stands as ever.
struct HudAt
{
    float cx = 0, cy = 0, r = 0, edge = 0, top = 0, foot = 0, left = 0;
    ULONGLONG at = 0;
};
inline HudAt g_hud;
inline void KeepOff(HudAt hud) { hud.at = flclock::WallMs64(), g_hud = hud; }
// a key no smaller than its letter stands in with air round it (its em, uikit::FontsFor's label: 0.0235 H x the text size, the legibility
// floor at least), and no keyboard narrower than two rows of its pills at their full size (of H)
constexpr float kLetterH = 0.0235f, kKeyPerLetter = 1.3f, kPillsW = 0.44f;
constexpr float kKeyPerLetterTight = 1.2f; // (... over the supplies)

struct Rect
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
struct Block
{
    Rect line, keys, pills; // pixels; pills = the room its rows take, right-aligned, their foot on the lane's
    float cell = 0;         // the keyboard's cell (pixels)
};
// W, H the screen; textSize the text size (1 = 100 %); side the deck's side margin (of W, deckmode::SideW); laneBottomH the lane's foot (of H,
// deckmode::LaneBottomH)
inline Block Pad(float W, float H, float textSize, float side, float laneBottomH)
{
    Block b;
    const float wCells = PanelCells(kCols);
    float right = W - side * W, foot = laneBottomH * H;
    b.cell = std::max(1.0f, std::min(H * kCellH * textSize, (right - kRightmost * W) / wCells));
    const HudAt& a = g_hud;
    const bool hud = a.at && flclock::WallMs64() - a.at < 250;
    const float letter = std::max(kLetterH * H * textSize, textfit::MinSize(H)), least = std::max(kKeyPerLetter * letter, kPillsW * H / wCells);
    // the new HUD's bottom corner taken: the block in the strip over the supplies, out of the screen's middle, its keys smaller where the
    // strip is low, down to the least a letter takes there (the pills then in their narrower words: Pills' caller); lower than that: left
    // of the corner's panels, as below
    bool over = false;
    if (hud && a.left > 0)
    {
        const float rest = (kPillRows * kPillH + (kPillRows - 1) * kPillRowGap + 2 * kAir + kLineH) * H, fits = (a.foot - a.top - rest) / PanelCells(kRows);
        over = fits >= std::min(kKeyPerLetterTight * letter, b.cell), right = over ? W - a.edge : a.left;
        if (over)
            b.cell = std::min(b.cell, fits), foot = a.foot;
    }
    // the arch met: the block to the panels' own room from the corner, then its keys smaller, then the block up beside the arch's rim
    const auto off = [&](float y) { return y < a.cy && a.cy - y < a.r ? a.cx + sqrtf(a.r * a.r - (a.cy - y) * (a.cy - y)) : a.cx; }; // (the rim at y)
    if (hud && !over && right - wCells * b.cell < off(foot))
    {
        right = a.left > 0 ? a.left : std::max(right, W - a.edge), foot = std::max(foot, H - a.edge);
        b.cell = std::max(std::min(least, b.cell), std::min(b.cell, (right - off(foot)) / wCells));
        if (const float dx = right - wCells * b.cell - a.cx; dx < a.r && dx < off(foot) - a.cx)
            foot = std::min(foot, a.cy - sqrtf(a.r * a.r - std::max(0.0f, dx) * std::max(0.0f, dx)));
    }
    const float panelW = wCells * b.cell, panelH = PanelCells(kRows) * b.cell;
    b.pills = {right - panelW, foot - (kPillRows * kPillH + (kPillRows - 1) * kPillRowGap) * H, right, foot};
    b.keys = {right - panelW, b.pills.y0 - kAir * H - panelH, right, b.pills.y0 - kAir * H};
    b.line = {b.keys.x0, b.keys.y0 - kAir * H - kLineH * H, right, b.keys.y0 - kAir * H};
    return b;
}
// The pills in the block's room: rows right-aligned on its right edge, filled in their order top row first, no row wider than the room,
// `pitch` apart in a row; the last row's foot on the room's foot, rows kPillRowGap x H apart. Each pill's left edge and centre line out
// (pixels); returns the rows used (more than kPillRows: they rise over the room's top - the caller tries narrower widths first).
inline int Pills(const Rect& room, float H, int n, const float* w, float pitch, float* x0, float* cy)
{
    if (n <= 0)
        return 0;
    int rowOf[32] = {};
    int rows = 1;
    float used = 0;
    const float width = room.x1 - room.x0;
    for (int i = 0; i < n && i < 32; ++i)
    {
        const float need = (used > 0 ? pitch : 0) + w[i];
        if (used > 0 && used + need > width)
            ++rows, used = w[i];
        else
            used += need;
        rowOf[i] = rows - 1;
    }
    const float rowH = kPillH * H, step = rowH + kPillRowGap * H;
    for (int r = 0; r < rows; ++r)
    {
        float x = room.x1;
        for (int i = n < 32 ? n - 1 : 31; i >= 0; --i)
            if (rowOf[i] == r)
            {
                x -= w[i];
                x0[i] = x, cy[i] = room.y1 - (rows - 1 - r) * step - rowH / 2;
                x -= pitch;
            }
    }
    return rows;
}
} // namespace typeblock
