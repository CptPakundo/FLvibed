// FLvibed - route 1's rewind spike (rewind.h; TEST ONLY; plan 3 R1-3 tier T1: "snapshot / restore of the game's writable memory at a
// frame boundary inside a held world"). Run only from the silent engine's hold (core\host\engine.cpp: `engine snap | restore | hash
// ref | hash cmp | rewind`), on the main thread, at rest, with every other thread of the process suspended while memory is read or
// written.
//  - What is kept: every committed, writable, private or image region of the 32-bit address space (the game's and every module's
//    heaps and data sections, FLvibed's included), except: memory mapped from a section (the bench's command channel, shared
//    memory); every thread's TEB (32- and 64-bit) and the PEBs; the 64-bit stacks and heaps WOW64 keeps below 4 GB; the other
//    threads' 32-bit stacks; the main thread's stack below the rewind point (the rewind's own frames); the rewind's own memory
//    (its control block, the copy, the page hashes); and the `keeps` the engine names (its hold's counting: the bench's step count
//    goes on). Everything else is the world.
//  - The point: Point() runs at the same place of the hold each time (engine.cpp's loop, after the commands were read). A snapshot
//    records the main thread's registers there (CaptureCtx, a setjmp of our own: the SEH chain head in the TEB too) and copies the
//    regions; a restore writes them back and jumps to the recorded registers: the main thread returns from Point as it returned from
//    the snapshot, its stack above the point as it was then.
//  - Refused, with the reason (`engine rewind`), when the world changed beyond what the copy can restore: another thread set, another
//    module list, a kept region now part of another allocation; or a TEB that does not look like one (fails closed).
// No heap is touched between suspending the other threads and resuming them (one of them may hold the heap's lock): every table is
// in the control block (VirtualAlloc).
#include "all.h"

#include "clock.h"
#include "rewind.h"

namespace rewind
{
namespace
{
using u64 = unsigned long long;
struct Region
{
    u32 base, size, protect, allocBase, type, store; // store: offset in the copy
};
struct Range
{
    u32 lo, hi;
};
struct Ctx
{
    u32 ebx, esi, edi, ebp, esp, eip, seh;
};
struct DiffRow
{
    u32 allocBase, pages, type;
};
constexpr int kMaxRegions = 32768, kMaxEx = 4096, kMaxAllocEx = 64, kMaxThreads = 512, kMaxModules = 1024, kMaxDiffRows = 512;
// the copy is kept in blocks of 32 MB (a 32-bit process seldom has one free range as large as the world: a flight world's 430 MB
// copy found none, a6.log), no region piece across two
constexpr u32 kBlock = 32u << 20;
constexpr int kMaxBlocks = 96;

struct Control // VirtualAlloc'd once: never kept, never written back
{
    Op pending;
    bool have, haveRef;
    Ctx ctx;
    u32 boundary;     // the main thread's stack below this address is the rewind's own
    u32 stackLo, stackHi; // the main thread's 32-bit stack (reservation), for naming
    Region regions[kMaxRegions];
    int nRegions;
    Range ex[kMaxEx];
    int nEx;
    u32 allocEx[kMaxAllocEx]; // whole allocations left out (WOW64's 64-bit heaps)
    int nAllocEx;
    u8* blocks[kMaxBlocks];
    int nBlocks;
    u32 storeUsed;
    u64* pageHash;
    u32 pageCap, pages;
    DWORD threads[kMaxThreads];
    int nThreads;
    HANDLE suspended[kMaxThreads];
    int nSuspended;
    u32 modules[kMaxModules];
    int nModules;
    u8 keepBuf[4096];
    u32 pageBuf[1024]; // (one page read for its hash)
    // results
    u32 snaps, restores, hashRefs, hashCmps, recommitted;
    u32 asked[5], points[5]; // per Op: asked (Ask), taken up at the point (Point)
    double snapMs, restoreMs, hashMs;
    char refusal[512];
    u64 refTotal, cmpTotal;
    u32 diffPages, goneRegions;
    DiffRow diff[kMaxDiffRows];
    int nDiff;
};
Control* g_c = nullptr;

// (each refusal since the last snapshot taken is kept, in order: a later one never hides the first)
void Refuse(const char* fmt, ...)
{
    char one[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(one, sizeof(one), fmt, ap);
    va_end(ap);
    if (g_c->refusal[0])
        strncat_s(g_c->refusal, sizeof(g_c->refusal), " | ", _TRUNCATE);
    strncat_s(g_c->refusal, sizeof(g_c->refusal), one, _TRUNCATE);
}

double Ms(long long t0) { return (flclock::CostTicks() - t0) * 1000.0 / static_cast<double>(flclock::CostTicksPerSec()); }

// ------------------------------------------------------------------ the main thread's registers (a setjmp / longjmp of our own)
// CaptureCtx returns 0 when it records, and 1 when ResumeCtx jumps back to the recorded place (esp as after CaptureCtx's ret, cdecl).
__declspec(naked) int __cdecl CaptureCtx(Ctx*)
{
    __asm {
        mov eax, [esp+4]
        mov [eax+0], ebx
        mov [eax+4], esi
        mov [eax+8], edi
        mov [eax+12], ebp
        lea ecx, [esp+4]
        mov [eax+16], ecx
        mov ecx, [esp]
        mov [eax+20], ecx
        mov ecx, fs:[0]
        mov [eax+24], ecx
        xor eax, eax
        ret
    }
}
__declspec(naked) void __cdecl ResumeCtx(const Ctx*)
{
    __asm {
        mov eax, [esp+4]
        mov ecx, [eax+24]
        mov fs:[0], ecx
        mov ebx, [eax+0]
        mov esi, [eax+4]
        mov edi, [eax+8]
        mov ebp, [eax+12]
        mov edx, [eax+20]
        mov esp, [eax+16]
        mov eax, 1
        jmp edx
    }
}

// ------------------------------------------------------------------ threads and modules
int ListThreads(DWORD* ids, int max)
{
    const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return -1;
    THREADENTRY32 t = {};
    t.dwSize = sizeof(t);
    int n = 0;
    for (BOOL ok = Thread32First(snap, &t); ok; ok = Thread32Next(snap, &t))
        if (t.th32OwnerProcessID == GetCurrentProcessId())
        {
            if (n >= max)
            {
                n = -1;
                break;
            }
            ids[n++] = t.th32ThreadID;
        }
    CloseHandle(snap);
    if (n > 0)
        std::sort(ids, ids + n);
    return n;
}

// every other thread suspended (and its suspension made sure: GetThreadContext waits for it); false when one could not be
bool SuspendOthers()
{
    DWORD ids[kMaxThreads];
    const int n = ListThreads(ids, kMaxThreads);
    g_c->nSuspended = 0;
    if (n < 0)
        return Refuse("no thread list"), false;
    for (int i = 0; i < n; ++i)
    {
        if (ids[i] == GetCurrentThreadId())
            continue;
        const HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, ids[i]);
        if (!h)
            continue; // (ended since the list)
        if (SuspendThread(h) == static_cast<DWORD>(-1))
        {
            CloseHandle(h);
            continue;
        }
        CONTEXT cx = {};
        cx.ContextFlags = CONTEXT_CONTROL;
        GetThreadContext(h, &cx);
        g_c->suspended[g_c->nSuspended++] = h;
    }
    return true;
}
void ResumeOthers()
{
    for (int i = 0; i < g_c->nSuspended; ++i)
        ResumeThread(g_c->suspended[i]), CloseHandle(g_c->suspended[i]);
    g_c->nSuspended = 0;
}

int ListModules(u32* bases, int max)
{
    typedef BOOL(WINAPI * EnumFn)(HANDLE, HMODULE*, DWORD, DWORD*);
    static const auto en = reinterpret_cast<EnumFn>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "K32EnumProcessModules"));
    HMODULE m[kMaxModules];
    DWORD got = 0;
    if (!en || !en(GetCurrentProcess(), m, sizeof(m), &got) || got > sizeof(m))
        return -1;
    const int n = static_cast<int>(got / sizeof(HMODULE));
    for (int i = 0; i < n && i < max; ++i)
        bases[i] = static_cast<u32>(reinterpret_cast<uintptr_t>(m[i]));
    std::sort(bases, bases + std::min(n, max));
    return std::min(n, max);
}

// ------------------------------------------------------------------ what is left out
void AddEx(u32 lo, u32 hi)
{
    if (hi > lo && g_c->nEx < kMaxEx)
        g_c->ex[g_c->nEx++] = {lo, hi};
}
u32 Page(u32 a) { return a & ~0xFFFu; }
u32 PageUp(u32 a) { return (a + 0xFFFu) & ~0xFFFu; }

typedef LONG(NTAPI* QueryThreadFn)(HANDLE, int, void*, ULONG, ULONG*);
struct ThreadBasic
{
    LONG exitStatus;
    void* teb;
    void* pid;
    void* tid;
    ULONG_PTR affinity;
    LONG priority, basePriority;
};

// one thread's TEBs, stacks and PEBs (32-bit, and WOW64's 64-bit ones below 4 GB); false (refused) when its TEB is not one
bool ExcludeThread(u32 teb32, bool self)
{
    __try
    {
        if (*reinterpret_cast<u32*>(static_cast<uintptr_t>(teb32 + 0x18)) != teb32)
            return Refuse("thread TEB %08X: NtTib.Self does not point at it", teb32), false;
        const u32 base32 = *reinterpret_cast<u32*>(static_cast<uintptr_t>(teb32 + 0x04));
        const u32 dealloc32 = *reinterpret_cast<u32*>(static_cast<uintptr_t>(teb32 + 0xE0C));
        if (self)
            AddEx(Page(dealloc32), Page(g_c->boundary)), g_c->stackLo = dealloc32, g_c->stackHi = base32;
        else
            AddEx(Page(dealloc32), PageUp(base32));
        AddEx(Page(teb32), Page(teb32) + 0x1000);
        const u32 peb32 = *reinterpret_cast<u32*>(static_cast<uintptr_t>(teb32 + 0x30));
        AddEx(Page(peb32), Page(peb32) + 0x1000);
        const LONG wowOff = *reinterpret_cast<LONG*>(static_cast<uintptr_t>(teb32 + 0xFDC)); // TEB.WowTebOffset
        if (!wowOff)
            return true; // (a 32-bit Windows: no 64-bit side)
        const u32 teb64 = teb32 + static_cast<u32>(wowOff);
        if (*reinterpret_cast<u64*>(static_cast<uintptr_t>(teb64 + 0x30)) != teb64)
            return Refuse("thread TEB %08X: its 64-bit TEB %08X (WowTebOffset %ld) does not point at itself", teb32, teb64, wowOff), false;
        AddEx(Page(teb64), Page(teb64) + 0x2000);
        const u64 base64 = *reinterpret_cast<u64*>(static_cast<uintptr_t>(teb64 + 0x08));
        const u64 dealloc64 = *reinterpret_cast<u64*>(static_cast<uintptr_t>(teb64 + 0x1478));
        if (base64 <= 0xFFFFFFFFull && dealloc64 < base64)
            AddEx(Page(static_cast<u32>(dealloc64)), PageUp(static_cast<u32>(base64)));
        const u64 peb64 = *reinterpret_cast<u64*>(static_cast<uintptr_t>(teb64 + 0x60));
        if (peb64 <= 0xFFFFFFFFull && peb64)
        {
            const u32 p = static_cast<u32>(peb64);
            AddEx(Page(p), Page(p) + 0x1000);
            // the 64-bit heaps (PEB64 NumberOfHeaps +0xE8, ProcessHeaps +0xF0): whole allocations left out
            const u32 nHeaps = *reinterpret_cast<u32*>(static_cast<uintptr_t>(p + 0xE8));
            const u64 heaps = *reinterpret_cast<u64*>(static_cast<uintptr_t>(p + 0xF0));
            for (u32 i = 0; heaps && heaps <= 0xFFFFFFFFull && i < nHeaps && i < 64; ++i)
            {
                const u64 h = *reinterpret_cast<u64*>(static_cast<uintptr_t>(heaps) + i * 8);
                MEMORY_BASIC_INFORMATION mb = {};
                if (h && h <= 0xFFFFFFFFull && VirtualQuery(reinterpret_cast<void*>(static_cast<uintptr_t>(h)), &mb, sizeof(mb)) && g_c->nAllocEx < kMaxAllocEx)
                {
                    const u32 ab = static_cast<u32>(reinterpret_cast<uintptr_t>(mb.AllocationBase));
                    if (std::find(g_c->allocEx, g_c->allocEx + g_c->nAllocEx, ab) == g_c->allocEx + g_c->nAllocEx)
                        g_c->allocEx[g_c->nAllocEx++] = ab;
                }
            }
        }
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return Refuse("thread TEB %08X: unreadable", teb32), false;
    }
}

bool BuildExclusions()
{
    g_c->nEx = 0, g_c->nAllocEx = 0;
    const u32 cb = static_cast<u32>(reinterpret_cast<uintptr_t>(g_c));
    AddEx(cb, PageUp(cb + sizeof(Control)));
    for (int i = 0; i < g_c->nBlocks; ++i)
    {
        const u32 s = static_cast<u32>(reinterpret_cast<uintptr_t>(g_c->blocks[i]));
        AddEx(s, s + kBlock);
    }
    if (g_c->pageHash)
    {
        const u32 s = static_cast<u32>(reinterpret_cast<uintptr_t>(g_c->pageHash));
        AddEx(s, PageUp(s + g_c->pageCap * 8));
    }
    const auto query = reinterpret_cast<QueryThreadFn>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationThread"));
    if (!query)
        return Refuse("no NtQueryInformationThread"), false;
    for (int i = 0; i < g_c->nThreads; ++i)
    {
        const DWORD id = g_c->threads[i];
        u32 teb = 0;
        if (id == GetCurrentThreadId())
            teb = static_cast<u32>(reinterpret_cast<uintptr_t>(NtCurrentTeb()));
        else if (HANDLE h = OpenThread(THREAD_QUERY_INFORMATION, FALSE, id))
        {
            ThreadBasic b = {};
            if (query(h, 0 /* ThreadBasicInformation */, &b, sizeof(b), nullptr) == 0)
                teb = static_cast<u32>(reinterpret_cast<uintptr_t>(b.teb));
            CloseHandle(h);
        }
        if (!teb)
            return Refuse("thread %lu: no TEB", id), false;
        if (!ExcludeThread(teb, id == GetCurrentThreadId()))
            return false;
    }
    std::sort(g_c->ex, g_c->ex + g_c->nEx, [](const Range& a, const Range& b) { return a.lo < b.lo; });
    int m = 0; // merged
    for (int i = 0; i < g_c->nEx; ++i)
        if (m && g_c->ex[i].lo <= g_c->ex[m - 1].hi)
            g_c->ex[m - 1].hi = std::max(g_c->ex[m - 1].hi, g_c->ex[i].hi);
        else
            g_c->ex[m++] = g_c->ex[i];
    g_c->nEx = m;
    return true;
}

bool Writable(DWORD p)
{
    if (p & (PAGE_GUARD | PAGE_NOACCESS))
        return false;
    return (p & 0xFF) == PAGE_READWRITE || (p & 0xFF) == PAGE_WRITECOPY || (p & 0xFF) == PAGE_EXECUTE_READWRITE || (p & 0xFF) == PAGE_EXECUTE_WRITECOPY;
}

// the regions kept: [lo, hi) of one VirtualQuery region less the exclusions
bool AddPieces(u32 lo, u32 hi, const MEMORY_BASIC_INFORMATION& mb)
{
    for (int i = 0; i < g_c->nEx && lo < hi; ++i)
    {
        const Range& e = g_c->ex[i];
        if (e.hi <= lo || e.lo >= hi)
            continue;
        if (e.lo > lo && !AddPieces(lo, e.lo, mb))
            return false;
        lo = std::max(lo, e.hi);
    }
    if (lo >= hi)
        return true;
    for (u32 p = lo; p < hi;) // (pieces of a block at most)
    {
        const u32 e = hi - p > kBlock ? p + kBlock : hi;
        if (g_c->nRegions >= kMaxRegions)
            return Refuse("more than %d regions", kMaxRegions), false;
        g_c->regions[g_c->nRegions++] = {p, e - p, mb.Protect, static_cast<u32>(reinterpret_cast<uintptr_t>(mb.AllocationBase)), mb.Type, 0};
        p = e;
    }
    return true;
}

bool Enumerate(u32& total)
{
    g_c->nRegions = 0;
    total = 0;
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    const u32 top = static_cast<u32>(reinterpret_cast<uintptr_t>(si.lpMaximumApplicationAddress));
    for (u32 a = 0x10000; a < top;)
    {
        MEMORY_BASIC_INFORMATION mb = {};
        if (!VirtualQuery(reinterpret_cast<void*>(static_cast<uintptr_t>(a)), &mb, sizeof(mb)) || !mb.RegionSize)
            break;
        const u32 lo = static_cast<u32>(reinterpret_cast<uintptr_t>(mb.BaseAddress));
        const u32 hi = static_cast<u32>(std::min<u64>(static_cast<u64>(lo) + mb.RegionSize, 0xFFFFF000ull));
        const u32 ab = static_cast<u32>(reinterpret_cast<uintptr_t>(mb.AllocationBase));
        if (mb.State == MEM_COMMIT && mb.Type != MEM_MAPPED && Writable(mb.Protect) &&
            std::find(g_c->allocEx, g_c->allocEx + g_c->nAllocEx, ab) == g_c->allocEx + g_c->nAllocEx && !AddPieces(lo, hi, mb))
            return false;
        if (hi <= a)
            break;
        a = hi;
    }
    for (int i = 0; i < g_c->nRegions; ++i)
    {
        if (total % kBlock + g_c->regions[i].size > kBlock)
            total = (total / kBlock + 1) * kBlock;
        g_c->regions[i].store = total;
        total += g_c->regions[i].size;
    }
    return true;
}

u8* StoreAt(u32 off) { return g_c->blocks[off / kBlock] + off % kBlock; }

// a copy that faults (a page gone or guarded since) is counted, not fatal
bool SafeCopy(void* to, const void* from, size_t n)
{
    __try
    {
        memcpy(to, from, n);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

__declspec(noinline) void DoSnap()
{
    const long long t0 = flclock::CostTicks();
    g_c->have = false, g_c->haveRef = false;
    u32 total = 0;
    if (!BuildExclusions() || !Enumerate(total))
        return;
    const int need = static_cast<int>((static_cast<u64>(total) + kBlock - 1) / kBlock);
    if (need > kMaxBlocks)
        return Refuse("the copy needs %d blocks of 32 MB (at most %d)", need, kMaxBlocks);
    while (g_c->nBlocks < need) // (blocks kept from snapshot to snapshot; the ones made now are not in this enumeration)
    {
        u8* b = static_cast<u8*>(VirtualAlloc(nullptr, kBlock, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (!b)
            return Refuse("no memory for the copy (block %d of %d, 32 MB each)", g_c->nBlocks + 1, need);
        g_c->blocks[g_c->nBlocks++] = b;
    }
    const u32 pages = total / 4096;
    if (pages > g_c->pageCap)
    {
        if (g_c->pageHash)
            VirtualFree(g_c->pageHash, 0, MEM_RELEASE), g_c->pageHash = nullptr, g_c->pageCap = 0;
        const u32 cap = pages + 16384;
        g_c->pageHash = static_cast<u64*>(VirtualAlloc(nullptr, cap * 8, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (!g_c->pageHash)
            return Refuse("no memory for the page hashes");
        g_c->pageCap = cap;
    }
    g_c->pages = pages;
    for (int i = 0; i < g_c->nRegions; ++i)
    {
        const Region& r = g_c->regions[i];
        if (!SafeCopy(StoreAt(r.store),reinterpret_cast<void*>(static_cast<uintptr_t>(r.base)), r.size))
            return Refuse("region %08X+%X (allocation %08X) unreadable at the snapshot", r.base, r.size, r.allocBase);
    }
    g_c->storeUsed = total;
    g_c->have = true;
    g_c->refusal[0] = 0;
    ++g_c->snaps;
    g_c->snapMs = Ms(t0);
}

// the range ready to be written as the snapshot found it: committed (a page decommitted or freed since is committed again at its
// address), with the snapshot's protection; false (nothing written yet) when the address is another allocation's now
bool Ready(const Region& r, bool doIt)
{
    for (u32 a = r.base; a < r.base + r.size;)
    {
        MEMORY_BASIC_INFORMATION mb = {};
        if (!VirtualQuery(reinterpret_cast<void*>(static_cast<uintptr_t>(a)), &mb, sizeof(mb)))
            return Refuse("VirtualQuery %08X failed", a), false;
        const u32 lo = static_cast<u32>(reinterpret_cast<uintptr_t>(mb.BaseAddress));
        const u32 hi = std::min<u32>(static_cast<u32>(std::min<u64>(static_cast<u64>(lo) + mb.RegionSize, 0xFFFFF000ull)), r.base + r.size);
        const u32 ab = static_cast<u32>(reinterpret_cast<uintptr_t>(mb.AllocationBase));
        if (mb.State != MEM_FREE && ab != r.allocBase)
            return Refuse("kept region %08X (allocation %08X) is part of allocation %08X now", a, r.allocBase, ab), false;
        if (doIt)
        {
            void* p = reinterpret_cast<void*>(static_cast<uintptr_t>(a));
            if (mb.State == MEM_FREE && VirtualAlloc(p, hi - a, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE) != p)
                return Refuse("region %08X freed since: not reserved again at its address", a), false;
            if (mb.State == MEM_RESERVE && !VirtualAlloc(p, hi - a, MEM_COMMIT, PAGE_READWRITE))
                return Refuse("region %08X decommitted since: not committed again", a), false;
            if (mb.State != MEM_COMMIT)
                ++g_c->recommitted;
            DWORD was = 0; // (a page still writable is written as it is: an image page copied on write since reads READWRITE)
            if (mb.State == MEM_COMMIT && !Writable(mb.Protect) && !VirtualProtect(p, hi - a, r.protect, &was))
                return Refuse("region %08X: protection %08X not set again", a, r.protect), false;
        }
        a = hi;
    }
    return true;
}

__declspec(noinline) void DoRestore(const Keep* keeps, int nKeeps)
{
    if (!g_c->have)
        return Refuse("restore: no snapshot kept");
    u32 mods[kMaxModules];
    const int nMods = ListModules(mods, kMaxModules);
    if (nMods != g_c->nModules || memcmp(mods, g_c->modules, sizeof(u32) * static_cast<size_t>(nMods)) != 0)
        return Refuse("restore refused: the module list changed (%d modules now, %d at the snapshot)", nMods, g_c->nModules);
    size_t keepBytes = 0;
    for (int i = 0; i < nKeeps; ++i)
        keepBytes += keeps[i].size;
    if (keepBytes > sizeof(g_c->keepBuf))
        return Refuse("restore: the keeps are larger than %u bytes", static_cast<unsigned>(sizeof(g_c->keepBuf)));
    const long long t0 = flclock::CostTicks();
    if (!SuspendOthers())
        return;
    DWORD ids[kMaxThreads];
    const int n = ListThreads(ids, kMaxThreads);
    if (n != g_c->nThreads || memcmp(ids, g_c->threads, sizeof(DWORD) * static_cast<size_t>(n)) != 0)
    {
        ResumeOthers();
        return Refuse("restore refused: the thread set changed (%d threads now, %d at the snapshot)", n, g_c->nThreads);
    }
    for (int i = 0; i < g_c->nRegions; ++i)
        if (!Ready(g_c->regions[i], false))
            return ResumeOthers();
    size_t at = 0;
    for (int i = 0; i < nKeeps; ++i)
        memcpy(g_c->keepBuf + at, keeps[i].at, keeps[i].size), at += keeps[i].size;
    g_c->recommitted = 0;
    for (int i = 0; i < g_c->nRegions; ++i)
    {
        const Region& r = g_c->regions[i];
        if (!Ready(r, true))
        {
            // (some regions written, this one not: the world is neither the old nor the new one; it must not go on)
            TerminateProcess(GetCurrentProcess(), 0xBE0D);
        }
        memcpy(reinterpret_cast<void*>(static_cast<uintptr_t>(r.base)), StoreAt(r.store), r.size);
    }
    at = 0;
    for (int i = 0; i < nKeeps; ++i)
        memcpy(keeps[i].at, g_c->keepBuf + at, keeps[i].size), at += keeps[i].size;
    ResumeOthers();
    ++g_c->restores;
    g_c->restoreMs = Ms(t0);
    g_c->refusal[0] = 0;
    ResumeCtx(&g_c->ctx); // (never returns: the main thread goes on from the snapshot's Point)
}

// one page's hash, the keeps' bytes read as zeros (the hold's counting differs from run to run by design)
u64 PageHash(u32 page, const Keep* keeps, int nKeeps, bool* ok)
{
    u32* const buf = g_c->pageBuf;
    if (!SafeCopy(buf, reinterpret_cast<void*>(static_cast<uintptr_t>(page)), 4096))
        return *ok = false, 0;
    *ok = true;
    for (int i = 0; i < nKeeps; ++i)
    {
        const u32 lo = static_cast<u32>(reinterpret_cast<uintptr_t>(keeps[i].at)), hi = lo + static_cast<u32>(keeps[i].size);
        if (hi <= page || lo >= page + 4096)
            continue;
        const u32 a = std::max(lo, page), b = std::min(hi, page + 4096);
        memset(reinterpret_cast<u8*>(buf) + (a - page), 0, b - a);
    }
    u32 h1 = 2166136261u, h2 = 0x9E3779B9u;
    for (int i = 0; i < 1024; ++i)
    {
        h1 = (h1 ^ buf[i]) * 16777619u;
        h2 = (h2 + buf[i]) * 0x85EBCA6Bu;
        h2 ^= h2 >> 13;
    }
    return (static_cast<u64>(h1) << 32) | h2;
}

__declspec(noinline) void DoHash(Op op, const Keep* keeps, int nKeeps)
{
    if (!g_c->have)
        return Refuse("hash: no snapshot kept (its regions are the ones hashed)");
    if (op == kHashCmp && !g_c->haveRef)
        return Refuse("hash cmp: no reference (hash ref first)");
    const long long t0 = flclock::CostTicks();
    if (!SuspendOthers())
        return;
    u64 total = 1469598103934665603ull;
    u32 p = 0, diffs = 0, gone = 0;
    int nDiff = 0;
    for (int i = 0; i < g_c->nRegions; ++i)
    {
        const Region& r = g_c->regions[i];
        u32 regionDiffs = 0;
        // (the main thread's stack above the point is not compared: it holds the hold's own frames, whose locals are the command
        // being run; a restore puts it back whole all the same)
        const bool stack = r.base >= g_c->stackLo && r.base < g_c->stackHi;
        if (stack)
        {
            p += r.size / 4096;
            continue;
        }
        for (u32 a = r.base; a < r.base + r.size && p < g_c->pageCap; a += 4096, ++p)
        {
            bool ok = true;
            const u64 h = PageHash(a, keeps, nKeeps, &ok);
            if (!ok)
                ++gone;
            total = (total ^ h) * 1099511628211ull;
            if (op == kHashRef)
                g_c->pageHash[p] = h;
            else if (g_c->pageHash[p] != h || !ok)
                ++diffs, ++regionDiffs;
        }
        if (regionDiffs)
        {
            int k = 0;
            while (k < nDiff && g_c->diff[k].allocBase != r.allocBase)
                ++k;
            if (k == nDiff && nDiff < kMaxDiffRows)
                g_c->diff[nDiff++] = {r.allocBase, 0, r.type};
            if (k < nDiff)
                g_c->diff[k].pages += regionDiffs;
        }
    }
    ResumeOthers();
    g_c->hashMs = Ms(t0);
    g_c->goneRegions = gone;
    if (op == kHashRef)
        g_c->refTotal = total, g_c->haveRef = true, ++g_c->hashRefs, g_c->nDiff = 0, g_c->diffPages = 0;
    else
        g_c->cmpTotal = total, g_c->diffPages = diffs, g_c->nDiff = nDiff, ++g_c->hashCmps;
}
} // namespace

bool Pending() { return g_c && g_c->pending != kNone; }

bool Ask(Op op, std::string& o)
{
    if (!g_c)
    {
        g_c = static_cast<Control*>(VirtualAlloc(nullptr, sizeof(Control), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
        if (!g_c)
            return o += "engine rewind: no memory for its control block\n", false;
    }
    if (g_c->pending != kNone)
        return o += "engine rewind: an operation is still pending\n", false;
    if (op == kSnap)
    {
        // (the module list read here, with the heap free to use: the snapshot itself touches no heap)
        g_c->nModules = ListModules(g_c->modules, kMaxModules);
        g_c->nThreads = ListThreads(g_c->threads, kMaxThreads);
        if (g_c->nModules < 0 || g_c->nThreads < 0)
            return o += "engine rewind: no module or thread list\n", false;
    }
    g_c->pending = op;
    ++g_c->asked[op];
    o += "engine rewind: asked; done at the hold's next look (`engine rewind` reads the result)\n";
    return true;
}

__declspec(noinline) void Point(const Keep* keeps, int n)
{
    if (!g_c || g_c->pending == kNone)
        return;
    const Op op = g_c->pending;
    g_c->pending = kNone;
    ++g_c->points[op];
    if (op == kSnap)
    {
        if (!SuspendOthers())
            return;
        g_c->nThreads = ListThreads(g_c->threads, kMaxThreads); // (the set the restore must find again)
        if (CaptureCtx(&g_c->ctx) != 0)
            return; // (back from a restore: the threads were resumed there)
        g_c->boundary = g_c->ctx.esp;
        DoSnap();
        ResumeOthers();
    }
    else if (op == kRestore)
        DoRestore(keeps, n); // (returns only when refused)
    else
        DoHash(op, keeps, n);
}

void Status(std::string& o)
{
    if (!g_c)
    {
        o += "rewind none (engine snap first)\n";
        return;
    }
    char line[1024];
    sprintf_s(line,
              "rewind have=%d snaps=%u snap_ms=%.1f regions=%d bytes=%u threads=%d modules=%d excluded_ranges=%d excluded_heaps64=%d "
              "restores=%u restore_ms=%.1f recommitted=%u\n"
              "hash refs=%u cmps=%u hash_ms=%.1f pages=%u ref=%016llX cmp=%016llX differing_pages=%u unreadable_pages=%u\n",
              g_c->have, g_c->snaps, g_c->snapMs, g_c->nRegions, g_c->storeUsed, g_c->nThreads, g_c->nModules, g_c->nEx, g_c->nAllocEx,
              g_c->restores, g_c->restoreMs, g_c->recommitted, g_c->hashRefs, g_c->hashCmps, g_c->hashMs, g_c->pages, g_c->refTotal,
              g_c->cmpTotal, g_c->diffPages, g_c->goneRegions);
    o += line;
    sprintf_s(line, "asked snap=%u restore=%u hashref=%u hashcmp=%u; taken up snap=%u restore=%u hashref=%u hashcmp=%u; pending=%d\n",
              g_c->asked[kSnap], g_c->asked[kRestore], g_c->asked[kHashRef], g_c->asked[kHashCmp], g_c->points[kSnap],
              g_c->points[kRestore], g_c->points[kHashRef], g_c->points[kHashCmp], static_cast<int>(g_c->pending));
    o += line;
    if (g_c->refusal[0])
        o += std::string("refused: ") + g_c->refusal + "\n";
    // the differing pages by allocation, the most first: the module (an image's data), the main stack, or a private allocation
    std::vector<DiffRow> rows(g_c->diff, g_c->diff + g_c->nDiff);
    std::sort(rows.begin(), rows.end(), [](const DiffRow& a, const DiffRow& b) { return a.pages > b.pages; });
    for (size_t i = 0; i < rows.size() && i < 24; ++i)
    {
        char what[MAX_PATH] = "private";
        if (rows[i].type == MEM_IMAGE)
        {
            char path[MAX_PATH] = {};
            GetModuleFileNameA(reinterpret_cast<HMODULE>(static_cast<uintptr_t>(rows[i].allocBase)), path, MAX_PATH);
            const char* s = strrchr(path, '\\');
            strcpy_s(what, s ? s + 1 : path);
        }
        else if (rows[i].allocBase >= g_c->stackLo && rows[i].allocBase < g_c->stackHi)
            strcpy_s(what, "the main thread's stack");
        sprintf_s(line, "differ %08X %s pages=%u\n", rows[i].allocBase, what, rows[i].pages);
        o += line;
    }
}
} // namespace rewind
