// One call of the game's taken over (hk::TakeCall): only while its bytes stand and it still calls what it called; another mod's stays.
#include "hook.h"

#include <cstring>

#include "test.h"

namespace
{
int __cdecl Mine(int x) { return x + 100; }
int __cdecl Theirs(int x) { return x + 1000; }
void PointCall(u8* at, const void* to) { *reinterpret_cast<i32*>(at + 1) = static_cast<i32>(reinterpret_cast<uintptr_t>(to) - (reinterpret_cast<uintptr_t>(at) + 5)); }
} // namespace

void Test_hook_call()
{
    // a caller (push [esp+4]; call callee; add esp,4; ret) and its callee (mov eax,[esp+4]; inc eax; ret), as an image of its own
    u8* const mem = static_cast<u8*>(VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    CHECK(mem != nullptr);
    if (!mem)
        return;
    const u8 caller[] = {0xFF, 0x74, 0x24, 0x04, 0xE8, 0, 0, 0, 0, 0x83, 0xC4, 0x04, 0xC3}, callee[] = {0x8B, 0x44, 0x24, 0x04, 0x40, 0xC3};
    memcpy(mem + 0x10, caller, sizeof caller), memcpy(mem + 0x40, callee, sizeof callee);
    PointCall(mem + 0x14, mem + 0x40);
    const u32 base = static_cast<u32>(reinterpret_cast<uintptr_t>(mem));
    const hk::Image before = hk::GetImage();
    hk::SetImage({mem, base, base, 0x1000, 0x1000});
    const auto call = reinterpret_cast<int(__cdecl*)(int)>(mem + 0x10);

    hk::Sym site = {"site", hk::Code, base + 0x14, 0, 0, "E8 ?? ?? ?? ?? 83 C4 04 C3", 0, hk::SymUnresolved};
    hk::Sym to = {"callee", hk::Code, base + 0x40, 0, 0, "8B 44 24 04 40 C3", 0, hk::SymUnresolved};
    CHECK(site.ok() && to.ok() && call(1) == 2);
    CHECK(hk::Untouched(site) && hk::Calls(site, to));

    // another mod's call after the start: seen, and left alone
    PointCall(mem + 0x14, reinterpret_cast<const void*>(Theirs));
    CHECK(!hk::Calls(site, to));
    CHECK(!hk::TakeCall(site, to, reinterpret_cast<void*>(Mine), "test") && call(1) == 1001);
    PointCall(mem + 0x14, mem + 0x40);

    // its jump over the place, or the code after it changed: the same
    mem[0x14] = 0xE9;
    CHECK(!hk::Untouched(site) && !hk::TakeCall(site, to, reinterpret_cast<void*>(Mine), "test"));
    mem[0x14] = 0xE8, mem[0x19] = 0x90;
    CHECK(!hk::Untouched(site) && !hk::TakeCall(site, to, reinterpret_cast<void*>(Mine), "test"));
    mem[0x19] = 0x83;

    // the game's own
    CHECK(hk::TakeCall(site, to, reinterpret_cast<void*>(Mine), "test") && call(1) == 101);
    CHECK(!hk::Calls(site, to)); // (never twice)

    // not found at all: nothing is written
    hk::Sym gone = {"gone", hk::Code, base + 0x80, 0, 0, "E8 ?? ?? ?? ?? 12 34 56 78", 0, hk::SymUnresolved};
    CHECK(!hk::Untouched(gone) && !hk::TakeCall(gone, to, reinterpret_cast<void*>(Mine), "test"));

    hk::SetImage(before);
    VirtualFree(mem, 0, MEM_RELEASE);
}
