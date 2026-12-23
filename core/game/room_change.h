// What the game knows of a room's change, read in one place (room.cpp's "is the room ready", core\host\dealerhook.cpp). Unguarded: the
// caller's own __try, and its symbols checked (exe::RoomInfo, RoomInfoOwner, CursorShown).
#pragma once
#include "flexe.h"
#include "game/room_rules.h"

namespace room
{
constexpr u32 kCameraMoves = 0x1338; // RoomInfo: a camera move runs (0x44C4A0 reads it)
constexpr u32 kMoveLength = 0x133C, kMoveElapsed = 0x1344; // ... its length and its clock, s (docs\game\bases.md "The room camera's move")

inline bool CameraMoves()
{
    const u32 info = hk::Call<u32(__thiscall*)(u32)>(exe::RoomInfo, static_cast<u32>(exe::RoomInfoOwner.get()));
    return info && Mem<u8>(info + kCameraMoves) != 0;
}
// `nav`: the game's NavBar, its class checked by the caller
inline Change ReadChange(u32 nav)
{
    Change c;
    c.fadingOut = Mem<u8>(nav + 0x3BC) != 0, c.fadingIn = Mem<u8>(nav + 0x3C4) != 0;
    c.cursorOff = Mem<u8>(exe::CursorShown) == 0;
    c.cameraMoves = CameraMoves();
    return c;
}
} // namespace room
