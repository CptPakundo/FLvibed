// The nav bar takes no press of its buttons while the room fades, its camera moves or a scene has the screen (0x43E700, 0x43EE80). A dealer
// clicked himself has no such test in the original 1.1: his click was held for a room about to go, and in a camera move his window opened
// before the camera came. Three ways lead to his window (0x442200): his click, his script's end, and BACK in the ship dealer's final stage.
// Now a click in a fade is dropped, and one in a camera move opens his window when the camera has arrived, as with HD Edition's FLSharp.
#include "all.h"

#include "game/room_change.h"

namespace dealerhook
{
using namespace room;

constexpr u32 kCurrent = 0x3B8, kHeldCharacter = 0x3E0, kHeld = 0x3E4; // NavBar

// False: it cannot be read, the game goes on as it would
static bool Read(u32 nav, Change& c)
{
    __try
    {
        if (!nav || !exe::VtNavBar.is(Mem<u32>(nav)))
            return false;
        c = ReadChange(nav);
        return true;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return false;
    }
}

typedef bool(__fastcall* ClickedFn)(u32 nav, void* edx, void* character, int role);
static ClickedFn g_origClicked = nullptr;
static bool __fastcall ClickedHook(u32 nav, void* edx, void* character, int role)
{
    Change c;
    if (!Read(nav, c))
        return g_origClicked(nav, edx, character, role);
    if (DropsClick(c, role))
    {
        Log("room: a dealer (role %d) clicked while the room changes: left alone", role);
        return true; // (taken: neither his script nor his window starts)
    }
    const bool held = Mem<u8>(nav + kHeld) != 0;
    const bool taken = g_origClicked(nav, edx, character, role);
    if (!held && ForgetsClick(c))
        Mem<u8>(nav + kHeld) = 0, Mem<u32>(nav + kHeldCharacter) = 0;
    return taken;
}

typedef void(__cdecl* OpenFn)(int type);
static OpenFn g_origOpen = nullptr;
static void __cdecl OpenHook(int type)
{
    Change c;
    if (!Read(hk::Call<u32(__cdecl*)(const char*)>(exe::FindControl, "NavBar"), c) || !Fades(c))
        return g_origOpen(type);
    Log("room: a dealer (button %d) would open while the room changes: left alone", type);
}

// The camera sent to a dealer while a move runs: the game's function answers false ("no such camera") and his window opens at once. The
// move counts as started: its end opens the button pressed last (0x441C40).
static bool __fastcall TrackHook(u32 info, void*, const char* camera, void* done, void* nav, int arg)
{
    if (Mem<u8>(info + kCameraMoves))
        return true;
    return hk::Call<bool(__thiscall*)(u32, const char*, void*, void*, int)>(exe::RoomTrackCamera, info, camera, done, nav, arg);
}

// The fade's two uses of the button that began it, which is null once the bar was rebuilt meanwhile for another place (0x43F2E0): the
// original reads through it. None: the room's first camera, and nothing chosen when the picture is back.
static void __fastcall SelectHook(u32 nav, void*, void* button)
{
    if (button)
        hk::Call<void(__thiscall*)(u32, void*)>(exe::NavBarSelectRoom, nav, button);
    else
        Log("room: the fade ended with no button");
}
static void __fastcall DeskHook(u32 nav, void*)
{
    static u8 none[0x40]; // (a button with no hotspot, +0x1C)
    const u32 empty = static_cast<u32>(reinterpret_cast<uintptr_t>(none));
    const bool lost = !Mem<u32>(nav + kCurrent);
    if (lost)
        Mem<u32>(nav + kCurrent) = empty, Log("room: the fade is half over with no button: the room's first camera");
    hk::Call<void(__thiscall*)(u32)>(exe::NavBarToDesk, nav);
    if (lost && Mem<u32>(nav + kCurrent) == empty)
        Mem<u32>(nav + kCurrent) = 0;
}

// Bytes inside a function whose symbol is known. Not symbols of their own: HD Edition 0.8's own cures stand there before FLvibed starts,
// and that is no symbol missing.
static bool Stands(hk::Sym& s, u32 at, const u8* own, size_t len) { return s.ok() && memcmp(reinterpret_cast<const void*>(s.get() + at), own, len) == 0; }

void Install()
{
    static const u8 hold[] = {0xC6, 0x83, 0xE4, 0x03, 0x00, 0x00, 0x01}; // 0x441D28: mov byte [ebx+3E4h], 1
    static const u8 button[] = {0x8B, 0xE8, 0x8B, 0x46, 0x1C};           // 0x43FFB6: mov ebp,eax; mov eax,[esi+1Ch]
    const char* const what = "a dealer clicked while the room changes";
    if (!exe::VtNavBar.ok() || !exe::CursorShown.ok() || !exe::RoomInfo.ok() || !exe::RoomInfoOwner.ok() || !exe::FindControl.ok())
        return Log("room: the nav bar cannot be read - %s: off", what);
    if (!Stands(exe::CharacterClicked, 0xB8, hold, sizeof(hold)))
        Log("room: the dealer's held click is another mod's (HD Edition's own cure?) or not known - left alone");
    else // push ecx; push ebx; push ebp; mov ebx,ecx (1 + 1 + 1 + 2 bytes)
        g_origClicked = static_cast<ClickedFn>(hk::Detour(exe::CharacterClicked, reinterpret_cast<void*>(ClickedHook), 5, what));
    if (!hk::Calls(exe::EquipCameraCall, exe::RoomTrackCamera) || !hk::Calls(exe::TraderCameraCall, exe::RoomTrackCamera))
        Log("room: the dealer's camera is another mod's (HD Edition's own cure?) or not known - left alone");
    else
    {
        hk::TakeCall(exe::EquipCameraCall, exe::RoomTrackCamera, reinterpret_cast<void*>(TrackHook), "the equipment dealer opens when the camera has arrived");
        hk::TakeCall(exe::TraderCameraCall, exe::RoomTrackCamera, reinterpret_cast<void*>(TrackHook), "the trader opens when the camera has arrived");
        // push ebx; push esi; push edi; push imm32 (1 + 1 + 1 + 5 bytes)
        g_origOpen = static_cast<OpenFn>(hk::Detour(exe::NavBarOpenButton, reinterpret_cast<void*>(OpenHook), 8, what));
    }
    hk::TakeCall(exe::NavBarSelectCall, exe::NavBarSelectRoom, reinterpret_cast<void*>(SelectHook), "a fade that ends with no button");
    if (!Stands(exe::NavBarToDesk, 0x16, button, sizeof(button)))
        Log("room: the fade's button is another mod's (HD Edition's own cure?) or not known - left alone");
    else
        hk::TakeCall(exe::NavBarDeskCall, exe::NavBarToDesk, reinterpret_cast<void*>(DeskHook), "a fade half over with no button");
}
} // namespace dealerhook
