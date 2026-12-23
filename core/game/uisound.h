// FLvibed - the game's own interface sounds, by their place in its table (Freelancer.exe 0x6149E8, read from the exe; exe::PlayUiSound).
#pragma once
#include "common.h"
#include "flexe.h"
#include "hook.h"

namespace uisound
{
// ui_window_open and ui_nav_map_expand: the game's Options play both as a page of theirs comes (0x4AEE30). ui_motion_swish: every window of
// the Neural Net's as it opens or closes (0x45CCF0, 0x45CF60), and the room's services' (0x4400D0, 0x440260, 0x4424F0)
constexpr u32 kWindowOpen = 0x02, kMapExpand = 0x05, kSwish = 0x1B;
inline void Play(u32 id)
{
    if (exe::PlayUiSound.ok())
        hk::Call<void(__cdecl*)(u32)>(exe::PlayUiSound, id);
}
} // namespace uisound
