// The comm window under HUD 2: hud2_comm.h.
#include "hud2_comm.h"

#include "game/commwin.h"
#include "ui/winplates.h"

#include <algorithm>

namespace hud2comm
{
constexpr float kMaxSize = 0.11f, kGap = 0.012f; // the subtitles' own fallback, display.cpp: the same place with them or without
static commwin::Slot g_slot;
static commwin::Placed g_placed;
static bool g_held = false;

void Frame(bool up, float x, float below, float H)
{
    const u32 recv = commwin::Receiver();
    bool want = up && recv && commwin::IsOpen(recv) && !commwin::HeldBy(commwin::Who::Subtitles); // (the panel's slot wins, by what it holds now, not by its settings)
    if (want)
    {
        g_slot.s = std::min(commwin::NativePx(), H * kMaxSize);
        g_slot.x = std::max(1.0f, x), g_slot.y = below + H * kGap;
        want = g_slot.s > 1 && g_slot.y + g_slot.s < H * 0.6f && commwin::Put(commwin::Who::Hud, g_slot, g_placed);
    }
    if (!want && g_held)
        commwin::Let(commwin::Who::Hud);
    g_held = want;
}

void ReadIn(std::wstring& caption, float rect[4])
{
    caption.clear();
    rect[0] = rect[1] = rect[2] = rect[3] = 0;
    const u32 cap = commwin::Caption();
    if (!cap || !winplates::TextOf(cap, caption))
        caption.clear();
    float r[4];
    if (commwin::WindowRect(r))
        rect[0] = r[0], rect[1] = r[1], rect[2] = r[2], rect[3] = r[3];
}
} // namespace hud2comm
