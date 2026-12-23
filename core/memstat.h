// FLvibed - the process's memory and address space in one line (audit 164_ bundle 9 idea 3), for the crash recorder's block
// (core\host\crashlog.cpp: inside an exception filter, so no allocation, no lock, no C runtime formatting) and the log (a line
// at the first frame and when the player's system changes, core\host\router.cpp and core\game\coreframe.cpp; nothing per
// frame). Freelancer.exe is a 32-bit program without the large-address flag (HD Edition 0.7.1's header bit read 17 Nov
// 2026: characteristics 0x010F, no 0x0020; docs\HDE_UPSTREAM.md), so the game, its textures, the wrapper and FLvibed
// share 2 GB: an out-of-memory crash shows as little free address space or no large free block. Numbers only, never a
// path or a name. Host-free: tests\unit\crashlog_test.cpp.
#pragma once
#include "host/crashlog_rules.h"

#include <windows.h>

namespace memstat
{
// PROCESS_MEMORY_COUNTERS_EX (psapi.h, not included: a system header after the first include may land inside a source's namespace)
struct Counters
{
    DWORD cb, pageFaults;
    SIZE_T peakWorkingSet, workingSet, quotaPeakPaged, quotaPaged, quotaPeakNonPaged, quotaNonPaged, pagefile, peakPagefile, privateUsage;
};
typedef BOOL(WINAPI* CountersFn)(HANDLE, Counters*, DWORD); // K32GetProcessMemoryInfo, kernel32's own export from Windows 7
inline CountersFn& CountersOf()
{
    static CountersFn fn = nullptr; // (constant-initialised: no guard, safe in a filter)
    return fn;
}
// Once on the game's thread before the first Read (GetProcAddress takes the loader lock: never inside a crash).
inline void Init()
{
    if (CountersOf())
        return;
    if (const HMODULE k = GetModuleHandleA("kernel32.dll"))
        CountersOf() = reinterpret_cast<CountersFn>(GetProcAddress(k, "K32GetProcessMemoryInfo"));
}

struct Facts
{
    uint32_t privateMb = 0; // committed private bytes (K32GetProcessMemoryInfo's PrivateUsage); 0 = not read
    uint32_t spanMb = 0;    // the user address space (GetSystemInfo's application range)
    uint32_t freeMb = 0;    // free regions in it, summed
    uint32_t largestMb = 0; // the largest free region
    uint32_t regions = 0;   // regions walked
};

// The fold over the address space's regions (pure: the tests feed it made-up regions).
struct Fold
{
    uint64_t free = 0, largest = 0, span = 0;
    uint32_t regions = 0;
    void Region(uint64_t size, bool isFree)
    {
        span += size;
        ++regions;
        if (!isFree)
            return;
        free += size;
        largest = size > largest ? size : largest;
    }
};

inline uint32_t Mb(uint64_t bytes) { return static_cast<uint32_t>(bytes >> 20); }

// "memory: private 812 MB; address space 2047 MB, free 412 MB, largest free block 96 MB" ("private ?" when unread)
inline crashrules::Text& Put(crashrules::Text& t, const Facts& f)
{
    t.Put("memory: private ");
    if (f.privateMb)
        t.Dec(f.privateMb).Put(" MB");
    else
        t.Put("?");
    return t.Put("; address space ").Dec(f.spanMb).Put(" MB, free ").Dec(f.freeMb).Put(" MB, largest free block ").Dec(f.largestMb).Put(" MB");
}

// Reads the process's facts: a VirtualQuery walk (no allocation, no lock of the mod's; a few thousand regions, well
// under a millisecond) and the private bytes. Safe inside an exception filter.
inline void Read(Facts& out)
{
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    Fold fold;
    uintptr_t p = reinterpret_cast<uintptr_t>(si.lpMinimumApplicationAddress);
    const uintptr_t end = reinterpret_cast<uintptr_t>(si.lpMaximumApplicationAddress);
    MEMORY_BASIC_INFORMATION m;
    while (p < end && VirtualQuery(reinterpret_cast<const void*>(p), &m, sizeof(m)) == sizeof(m) && m.RegionSize)
    {
        fold.Region(m.RegionSize, m.State == MEM_FREE);
        const uintptr_t next = reinterpret_cast<uintptr_t>(m.BaseAddress) + m.RegionSize;
        if (next <= p)
            break;
        p = next;
    }
    out.spanMb = Mb(fold.span);
    out.freeMb = Mb(fold.free);
    out.largestMb = Mb(fold.largest);
    out.regions = fold.regions;
    Counters c = {};
    c.cb = sizeof(c);
    out.privateMb = CountersOf() && CountersOf()(GetCurrentProcess(), &c, sizeof(c)) ? Mb(c.privateUsage) : 0;
}

// The log's line: "<memory line> (<when>)" into `out`. Returns the length.
inline size_t Line(char* out, size_t size, const char* when)
{
    Init();
    Facts f;
    Read(f);
    crashrules::Text t(out, size);
    Put(t, f).Put(" (").Put(when ? when : "").Char(')');
    return t.len;
}
} // namespace memstat
