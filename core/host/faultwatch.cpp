// FLvibed - the bench's detectors of causes outside the picture (faultwatch.h; TEST ONLY; bench v2 unit B9, audit 343_). It runs only
// in a process started with FLVIBED_FAULTWATCH=1 and FLVIBED_TEST=1 and FLVIBED_BACKGROUND=1; nothing here runs, allocates, hooks or
// opens a file in a player's game (every entry returns at On()). What it records, as lines the bench's judge reads
// (tools\bench\engine\b9_judge.py; the format: tools\bench\README.md "Causes outside the picture (B9)"):
//  - Frames (T6). A frame is one run of the game's main loop, from the frame timer's hold (engine.h) to the next frame timer. Its
//    wall time (the real performance counter) and the game thread's own cycles (QueryThreadCycleTime through flclock); a frame
//    with no interface pass is one of a load's (router.cpp "the load's frame"). A frame over the budget (`faultwatch budget`)
//    gets a line, and while it lasts the watchdog thread samples the game thread's stack (suspended for a copy of its context and
//    the top of its stack, nothing else: no allocation, no lock, no log while it is held).
//  - Blocking calls on the game's thread (B9 (2)). FLvibed's own image's imports from kernel32 (and the logic DLL's in a
//    development build): the file opens and reads (CreateFile, FindFirstFile, GetFileAttributes, LoadLibrary, ReadFile), each one
//    recorded; the waits (WaitForSingleObject, Sleep, the condition variable, the SRW locks and critical sections when not free at
//    once) recorded when they last longer than `faultwatch waits <us>`. Each with the calling stack's return addresses (a scan of
//    the stack for values just after a call into a loaded module: the build omits frame pointers). Calls inside a debug verb are
//    marked (the harness's, not the game's). Calls of other threads and of the game's own modules are not taps.
//  - Held workers (B9 (4)). `faultwatch hold on [ms]`: every thread FLvibed made (those its CreateThread import starts, and the
//    ones already running whose start address is in FLvibed's image) is held: a new one from its birth (started suspended), a
//    running one only when caught inside a wait (its context in one of ntdll's wait calls: it holds no lock the game could need
//    then, by the call it is in). While the workers are held, a game thread found waiting for longer than the limit is a held-
//    worker finding: the watchdog records the game thread's stack and lets every worker go (the game goes on).
//  - The cursor's target (T9). Each write (dimouse MoveTo / ReleaseTarget / MoveBy) with its stack, and the first read of a target
//    by the game: the judge finds a target set by one owner and dropped by another before any read (audit 315_'s collision).
#include "all.h"

#include "clock.h"
#include "faultwatch.h"

#include <algorithm>
#include <intrin.h>
#include <new>
#include <psapi.h>
#include <string>
#include <tlhelp32.h>
#include <vector>

namespace faultwatch
{
static bool ReadOn()
{
    char v[8] = {};
    return TestSwitch() && focus::BackgroundTestStart() && GetEnvironmentVariableA("FLVIBED_FAULTWATCH", v, sizeof(v)) &&
           v[0] == '1' && v[1] == 0;
}

bool On()
{
    static const bool on = ReadOn();
    return on;
}

// ------------------------------------------------------------------ the record
static CRITICAL_SECTION g_lineLock;
static std::vector<std::string>* g_lines = nullptr;
static u32 g_dropped = 0;
constexpr size_t kMaxLines = 400000;

static void Add(const std::string& s)
{
    EnterCriticalSection(&g_lineLock);
    if (g_lines && g_lines->size() < kMaxLines)
        g_lines->push_back(s);
    else
        ++g_dropped;
    LeaveCriticalSection(&g_lineLock);
}

// ------------------------------------------------------------------ the modules and the stack's return addresses
struct Mod
{
    uintptr_t base, end;
    char name[40];
};
constexpr int kMaxMods = 512; // (a game with HD Edition's plugins loads about 130)
static Mod g_mods[kMaxMods];
static int g_modN = 0;
static HMODULE g_hm[kMaxMods];

static void ScanModules()
{
    DWORD need = 0;
    if (!K32EnumProcessModules(GetCurrentProcess(), g_hm, sizeof(g_hm), &need))
        return;
    int n = 0;
    for (DWORD i = 0; i < need / sizeof(HMODULE) && i < static_cast<DWORD>(kMaxMods); ++i)
    {
        MODULEINFO mi = {};
        if (!K32GetModuleInformation(GetCurrentProcess(), g_hm[i], &mi, sizeof(mi)))
            continue;
        Mod& m = g_mods[n];
        m.base = reinterpret_cast<uintptr_t>(mi.lpBaseOfDll);
        m.end = m.base + mi.SizeOfImage;
        if (!K32GetModuleBaseNameA(GetCurrentProcess(), g_hm[i], m.name, sizeof(m.name)))
            strcpy_s(m.name, "?");
        ++n;
    }
    g_modN = n; // (a module list read by the watchdog: written whole before the count)
}

static int ModOf(uintptr_t a)
{
    for (int i = 0; i < g_modN; ++i)
        if (a >= g_mods[i].base && a < g_mods[i].end)
            return i;
    return -1;
}

// The bytes before `a` are a call (E8 rel32; FF /2 through a register, [reg+disp8], [disp32] or [reg*s+disp32]).
static bool AfterCall(uintptr_t a)
{
    __try
    {
        const u8* p = reinterpret_cast<const u8*>(a);
        if (p[-5] == 0xE8)
            return true;
        if (p[-2] == 0xFF && (p[-1] & 0xF8) == 0xD0)
            return true;
        if (p[-3] == 0xFF && (p[-2] & 0xF8) == 0x50)
            return true;
        if (p[-6] == 0xFF && (p[-5] == 0x15 || (p[-5] & 0xF8) == 0x90))
            return true;
        if (p[-7] == 0xFF && p[-6] == 0x14)
            return true;
        return false;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

// Up to `max` return-address candidates among `n` words of a stack copy, as "module+0xoffset" separated by spaces.
static int Candidates(const uintptr_t* w, size_t n, uintptr_t* out, int max)
{
    int k = 0;
    for (size_t i = 0; i < n && k < max; ++i)
        if (ModOf(w[i]) >= 0 && AfterCall(w[i]))
            out[k++] = w[i];
    return k;
}

static std::string Where(uintptr_t a)
{
    char b[80];
    const int m = ModOf(a);
    if (m < 0)
        sprintf_s(b, "%08X", static_cast<u32>(a));
    else
        sprintf_s(b, "%s+0x%X", g_mods[m].name, static_cast<u32>(a - g_mods[m].base));
    return b;
}

static std::string StackText(const uintptr_t* c, int n)
{
    std::string s;
    for (int i = 0; i < n; ++i)
        s += (i ? " " : "") + Where(c[i]);
    return s;
}

static uintptr_t g_stackHigh = 0; // the game thread's stack base (its TIB)

// This thread's own stack from `from` up: its return-address candidates (24 at most: the C runtime's file calls are ten deep).
static std::string OwnStack(const void* from)
{
    const uintptr_t lo = reinterpret_cast<uintptr_t>(from);
    const uintptr_t hi = static_cast<uintptr_t>(__readfsdword(0x04));
    const size_t n = hi > lo ? std::min<size_t>((hi - lo) / 4, 4096) : 0;
    uintptr_t c[24];
    return StackText(c, Candidates(reinterpret_cast<const uintptr_t*>(lo), n, c, 24));
}

// ------------------------------------------------------------------ the game's thread and its frames
static DWORD g_gameTid = 0;
static HANDLE g_gameThread = nullptr;
static volatile LONG g_frame = 0;       // frames begun
static volatile LONG g_inFrame = 0;     // the game thread runs a frame now (not at the engine's hold, not between)
static long long g_frameQpc = 0;        // the frame's begin (cost ticks)
static unsigned long long g_frameCyc = 0;
static bool g_ui = false;               // the frame's interface pass ran
static int g_verbDepth = 0;
static u32 g_budgetUs = 50000;          // T6 and the stack samples: a frame longer than this
static u32 g_waitUs = 1000;             // a wait longer than this is recorded
static u32 g_frameLines = 0;            // lines this frame added (its E line follows)
static u32 g_overBudget = 0, g_files = 0, g_waits = 0, g_heldFindings = 0, g_focusWrites = 0;
static HANDLE g_beginEvt = nullptr;     // set at every frame's begin: the watchdog's look

static bool OnGame() { return g_gameTid && GetCurrentThreadId() == g_gameTid; }

// ------------------------------------------------------------------ the held workers
struct Worker
{
    DWORD tid;
    HANDLE h;
    uintptr_t start;
    bool born;  // started by FLvibed's CreateThread while recorded (else found running)
    bool held;  // suspended by the hold now
};
static CRITICAL_SECTION g_workerLock;
static Worker g_workers[64];
static int g_workerN = 0;
static volatile LONG g_hold = 0;
static u32 g_holdLimitMs = 2000;
static DWORD g_watchTid = 0;
static uintptr_t g_waitStub[12] = {};
static int g_waitStubN = 0;

static bool InWaitStub(uintptr_t eip)
{
    for (int i = 0; i < g_waitStubN; ++i)
        if (eip >= g_waitStub[i] && eip < g_waitStub[i] + 0x20)
            return true;
    return false;
}

static void ResolveWaitStubs()
{
    HMODULE nt = GetModuleHandleA("ntdll.dll");
    for (const char* n : {"NtWaitForSingleObject", "NtWaitForMultipleObjects", "NtDelayExecution", "NtWaitForAlertByThreadId",
                          "NtRemoveIoCompletion", "NtWaitForKeyedEvent", "NtSignalAndWaitForSingleObject"})
        if (FARPROC p = nt ? GetProcAddress(nt, n) : nullptr)
            g_waitStub[g_waitStubN++] = reinterpret_cast<uintptr_t>(p);
    // a thread with a message loop waits in win32u (GetMessage, MsgWaitForMultipleObjects; the raw input thread)
    HMODULE wu = GetModuleHandleA("win32u.dll");
    for (const char* n : {"NtUserGetMessage", "NtUserMsgWaitForMultipleObjectsEx", "NtUserWaitMessage"})
        if (FARPROC p = wu ? GetProcAddress(wu, n) : nullptr)
            g_waitStub[g_waitStubN++] = reinterpret_cast<uintptr_t>(p);
}

static int FindWorker(DWORD tid)
{
    for (int i = 0; i < g_workerN; ++i)
        if (g_workers[i].tid == tid)
            return i;
    return -1;
}

static void Track(DWORD tid, HANDLE h, uintptr_t start, bool born, bool held)
{
    EnterCriticalSection(&g_workerLock);
    if (FindWorker(tid) < 0 && g_workerN < 64)
        g_workers[g_workerN++] = {tid, h, start, born, held};
    else if (h)
        CloseHandle(h);
    LeaveCriticalSection(&g_workerLock);
}

// Every held worker goes on (`why` in the record).
static void Release(const char* why)
{
    EnterCriticalSection(&g_workerLock);
    int n = 0;
    for (int i = 0; i < g_workerN; ++i)
    {
        Worker& w = g_workers[i];
        DWORD code = 0;
        const bool ended = !w.held && w.h && GetExitCodeThread(w.h, &code) && code != STILL_ACTIVE;
        char s[120]; // (what the hold covered: each thread as it was when let go)
        sprintf_s(s, "H was %ld %lu %s %s", g_frame, w.tid, Where(w.start).c_str(), w.held ? "held" : ended ? "ended" : "running");
        Add(s);
        if (w.held)
            ResumeThread(w.h), w.held = false, ++n;
    }
    InterlockedExchange(&g_hold, 0);
    LeaveCriticalSection(&g_workerLock);
    char b[160];
    sprintf_s(b, "H release %ld %d %s", g_frame, n, why);
    Add(b);
}

// While held: each running worker is tried once a frame, held only when caught inside a wait.
static void HoldRunning()
{
    if (!g_hold)
        return;
    EnterCriticalSection(&g_workerLock);
    for (int i = 0; i < g_workerN; ++i)
    {
        Worker& w = g_workers[i];
        if (w.held || !w.h)
            continue;
        DWORD code = 0;
        if (GetExitCodeThread(w.h, &code) && code != STILL_ACTIVE)
            continue; // (a worker whose job is done and that ended: nothing to hold)
        if (SuspendThread(w.h) == static_cast<DWORD>(-1))
            continue;
        CONTEXT c = {};
        c.ContextFlags = CONTEXT_CONTROL;
        if (GetThreadContext(w.h, &c) && InWaitStub(c.Eip))
        {
            w.held = true;
            char b[120];
            sprintf_s(b, "H held %ld %lu %s", g_frame, w.tid, Where(w.start).c_str());
            LeaveCriticalSection(&g_workerLock);
            Add(b);
            EnterCriticalSection(&g_workerLock);
        }
        else
            ResumeThread(w.h);
    }
    LeaveCriticalSection(&g_workerLock);
}

// The threads already running whose start address is in FLvibed's image (made before the taps, or by a module's own path).
static uintptr_t g_selfBase = 0, g_selfEnd = 0;
typedef LONG(NTAPI* NtQitFn)(HANDLE, int, void*, ULONG, ULONG*);
static void FindRunning()
{
    static NtQitFn qit = reinterpret_cast<NtQitFn>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationThread"));
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE || !qit)
        return;
    THREADENTRY32 te = {sizeof(te)};
    for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te))
    {
        if (te.th32OwnerProcessID != GetCurrentProcessId() || te.th32ThreadID == g_gameTid || te.th32ThreadID == g_watchTid ||
            te.th32ThreadID == GetCurrentThreadId())
            continue;
        EnterCriticalSection(&g_workerLock);
        const bool known = FindWorker(te.th32ThreadID) >= 0;
        LeaveCriticalSection(&g_workerLock);
        if (known)
            continue;
        HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID);
        uintptr_t start = 0;
        if (h && qit(h, 9 /* ThreadQuerySetWin32StartAddress */, &start, sizeof(start), nullptr) == 0 && start >= g_selfBase &&
            start < g_selfEnd)
            Track(te.th32ThreadID, h, start, false, false);
        else if (h)
            CloseHandle(h);
    }
    CloseHandle(snap);
}

// ------------------------------------------------------------------ the import taps
typedef HANDLE(WINAPI* CreateThreadFn)(LPSECURITY_ATTRIBUTES, SIZE_T, LPTHREAD_START_ROUTINE, LPVOID, DWORD, LPDWORD);
typedef HANDLE(WINAPI* CreateFileAFn)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef HANDLE(WINAPI* CreateFileWFn)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef HANDLE(WINAPI* FindFirstAFn)(LPCSTR, LPWIN32_FIND_DATAA);
typedef HANDLE(WINAPI* FindFirstExWFn)(LPCWSTR, FINDEX_INFO_LEVELS, LPVOID, FINDEX_SEARCH_OPS, LPVOID, DWORD);
typedef DWORD(WINAPI* AttrAFn)(LPCSTR);
typedef BOOL(WINAPI* AttrExAFn)(LPCSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
typedef BOOL(WINAPI* AttrExWFn)(LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
typedef HMODULE(WINAPI* LoadAFn)(LPCSTR);
typedef HMODULE(WINAPI* LoadWFn)(LPCWSTR);
typedef HMODULE(WINAPI* LoadExAFn)(LPCSTR, HANDLE, DWORD);
typedef HMODULE(WINAPI* LoadExWFn)(LPCWSTR, HANDLE, DWORD);
typedef BOOL(WINAPI* ReadFileFn)(HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
typedef DWORD(WINAPI* WaitFn)(HANDLE, DWORD);
typedef DWORD(WINAPI* WaitExFn)(HANDLE, DWORD, BOOL);
typedef void(WINAPI* SleepFn)(DWORD);
typedef BOOL(WINAPI* SleepCvFn)(PCONDITION_VARIABLE, PSRWLOCK, DWORD, ULONG);
typedef void(WINAPI* SrwFn)(PSRWLOCK);
typedef void(WINAPI* CsFn)(LPCRITICAL_SECTION);

static CreateThreadFn g_createThread = nullptr;
static CreateFileAFn g_createFileA = nullptr;
static CreateFileWFn g_createFileW = nullptr;
static FindFirstAFn g_findFirstA = nullptr;
static FindFirstExWFn g_findFirstExW = nullptr;
static AttrAFn g_attrA = nullptr;
static AttrExAFn g_attrExA = nullptr;
static AttrExWFn g_attrExW = nullptr;
static LoadAFn g_loadA = nullptr;
static LoadWFn g_loadW = nullptr;
static LoadExAFn g_loadExA = nullptr;
static LoadExWFn g_loadExW = nullptr;
static ReadFileFn g_readFile = nullptr;
static WaitFn g_wait = nullptr;
static WaitExFn g_waitEx = nullptr;
static SleepFn g_sleep = nullptr;
static SleepCvFn g_sleepCv = nullptr;
static SrwFn g_srwX = nullptr, g_srwS = nullptr;
static CsFn g_enterCs = nullptr;

static int g_inTap = 0; // (the game thread only: a tap's own record makes no record)

static std::string Narrow(const wchar_t* w)
{
    char b[300] = {};
    if (w)
        WideCharToMultiByte(CP_UTF8, 0, w, -1, b, sizeof(b) - 1, nullptr, nullptr);
    return b;
}

// One file call of the game thread: F <frame> <call> <verb> <in frame> <path> TAB <stack>
static void FileCall(const char* fn, const std::string& path, const void* from)
{
    if (g_inTap || !OnGame())
        return;
    ++g_inTap;
    char b[96];
    sprintf_s(b, "F %ld %s v=%d f=%ld ", g_frame, fn, g_verbDepth > 0 ? 1 : 0, g_inFrame);
    std::string s = b + path + "\t" + OwnStack(from);
    for (char& ch : s)
        if (ch == '\n' || ch == '\r')
            ch = ' ';
    Add(s);
    ++g_files, ++g_frameLines;
    --g_inTap;
}

// One wait of the game thread over the threshold: W <frame> <call> <us> <verb> <in frame> <held> TAB <stack>
static void WaitDone(const char* fn, long long t0, const void* from)
{
    const double us = flclock::CostUs(t0, flclock::CostTicks());
    if (us < g_waitUs || g_inTap)
        return;
    ++g_inTap;
    char b[128];
    sprintf_s(b, "W %ld %s %.0f v=%d f=%ld hold=%ld\t", g_frame, fn, us, g_verbDepth > 0 ? 1 : 0, g_inFrame, g_hold);
    Add(b + OwnStack(from));
    ++g_waits, ++g_frameLines;
    --g_inTap;
}

static HANDLE WINAPI CreateThreadTap(LPSECURITY_ATTRIBUTES sa, SIZE_T stack, LPTHREAD_START_ROUTINE fn, LPVOID arg, DWORD flags, LPDWORD id)
{
    DWORD tid = 0;
    HANDLE h = g_createThread(sa, stack, fn, arg, flags | CREATE_SUSPENDED, &tid);
    if (id)
        *id = tid;
    if (!h)
        return h;
    HANDLE mine = nullptr;
    DuplicateHandle(GetCurrentProcess(), h, GetCurrentProcess(), &mine, 0, FALSE, DUPLICATE_SAME_ACCESS);
    const bool hold = g_hold != 0 && mine;
    Track(tid, mine, reinterpret_cast<uintptr_t>(fn), true, hold);
    char b[120];
    sprintf_s(b, "H born %ld %lu %s%s", g_frame, tid, Where(reinterpret_cast<uintptr_t>(fn)).c_str(), hold ? " held" : "");
    Add(b);
    if (!hold && !(flags & CREATE_SUSPENDED))
        ResumeThread(h);
    return h;
}

static HANDLE WINAPI CreateFileATap(LPCSTR n, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD c, DWORD f, HANDLE t)
{
    FileCall("CreateFileA", n ? n : "", _AddressOfReturnAddress());
    return g_createFileA(n, a, s, sa, c, f, t);
}
static HANDLE WINAPI CreateFileWTap(LPCWSTR n, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD c, DWORD f, HANDLE t)
{
    if (OnGame())
        FileCall("CreateFileW", Narrow(n), _AddressOfReturnAddress());
    return g_createFileW(n, a, s, sa, c, f, t);
}
static HANDLE WINAPI FindFirstATap(LPCSTR n, LPWIN32_FIND_DATAA d)
{
    FileCall("FindFirstFileA", n ? n : "", _AddressOfReturnAddress());
    return g_findFirstA(n, d);
}
static HANDLE WINAPI FindFirstExWTap(LPCWSTR n, FINDEX_INFO_LEVELS l, LPVOID d, FINDEX_SEARCH_OPS o, LPVOID f, DWORD fl)
{
    if (OnGame())
        FileCall("FindFirstFileExW", Narrow(n), _AddressOfReturnAddress());
    return g_findFirstExW(n, l, d, o, f, fl);
}
static DWORD WINAPI AttrATap(LPCSTR n)
{
    FileCall("GetFileAttributesA", n ? n : "", _AddressOfReturnAddress());
    return g_attrA(n);
}
static BOOL WINAPI AttrExATap(LPCSTR n, GET_FILEEX_INFO_LEVELS l, LPVOID d)
{
    FileCall("GetFileAttributesExA", n ? n : "", _AddressOfReturnAddress());
    return g_attrExA(n, l, d);
}
static BOOL WINAPI AttrExWTap(LPCWSTR n, GET_FILEEX_INFO_LEVELS l, LPVOID d)
{
    if (OnGame())
        FileCall("GetFileAttributesExW", Narrow(n), _AddressOfReturnAddress());
    return g_attrExW(n, l, d);
}
static HMODULE WINAPI LoadATap(LPCSTR n)
{
    FileCall("LoadLibraryA", n ? n : "", _AddressOfReturnAddress());
    return g_loadA(n);
}
static HMODULE WINAPI LoadWTap(LPCWSTR n)
{
    if (OnGame())
        FileCall("LoadLibraryW", Narrow(n), _AddressOfReturnAddress());
    return g_loadW(n);
}
static HMODULE WINAPI LoadExATap(LPCSTR n, HANDLE f, DWORD fl)
{
    FileCall("LoadLibraryExA", n ? n : "", _AddressOfReturnAddress());
    return g_loadExA(n, f, fl);
}
static HMODULE WINAPI LoadExWTap(LPCWSTR n, HANDLE f, DWORD fl)
{
    if (OnGame())
        FileCall("LoadLibraryExW", Narrow(n), _AddressOfReturnAddress());
    return g_loadExW(n, f, fl);
}
static BOOL WINAPI ReadFileTap(HANDLE h, LPVOID b, DWORD n, LPDWORD got, LPOVERLAPPED o)
{
    if (!OnGame())
        return g_readFile(h, b, n, got, o);
    const long long t0 = flclock::CostTicks();
    const BOOL r = g_readFile(h, b, n, got, o);
    char p[48];
    sprintf_s(p, "%lu bytes %.0f us", n, flclock::CostUs(t0, flclock::CostTicks()));
    FileCall("ReadFile", p, _AddressOfReturnAddress());
    return r;
}
static DWORD WINAPI WaitTap(HANDLE h, DWORD ms)
{
    if (!OnGame())
        return g_wait(h, ms);
    const long long t0 = flclock::CostTicks();
    const DWORD r = g_wait(h, ms);
    WaitDone("WaitForSingleObject", t0, _AddressOfReturnAddress());
    return r;
}
static DWORD WINAPI WaitExTap(HANDLE h, DWORD ms, BOOL alertable)
{
    if (!OnGame())
        return g_waitEx(h, ms, alertable);
    const long long t0 = flclock::CostTicks();
    const DWORD r = g_waitEx(h, ms, alertable);
    WaitDone("WaitForSingleObjectEx", t0, _AddressOfReturnAddress());
    return r;
}
static void WINAPI SleepTap(DWORD ms)
{
    if (!OnGame())
        return g_sleep(ms);
    const long long t0 = flclock::CostTicks();
    g_sleep(ms);
    WaitDone("Sleep", t0, _AddressOfReturnAddress());
}
static BOOL WINAPI SleepCvTap(PCONDITION_VARIABLE cv, PSRWLOCK l, DWORD ms, ULONG fl)
{
    if (!OnGame())
        return g_sleepCv(cv, l, ms, fl);
    const long long t0 = flclock::CostTicks();
    const BOOL r = g_sleepCv(cv, l, ms, fl);
    WaitDone("SleepConditionVariableSRW", t0, _AddressOfReturnAddress());
    return r;
}
// The locks: free at once (the try) costs nothing more; only a lock another thread holds is timed.
static void WINAPI SrwXTap(PSRWLOCK l)
{
    if (!OnGame())
        return g_srwX(l);
    if (TryAcquireSRWLockExclusive(l))
        return;
    const long long t0 = flclock::CostTicks();
    g_srwX(l);
    WaitDone("AcquireSRWLockExclusive", t0, _AddressOfReturnAddress());
}
static void WINAPI SrwSTap(PSRWLOCK l)
{
    if (!OnGame())
        return g_srwS(l);
    if (TryAcquireSRWLockShared(l))
        return;
    const long long t0 = flclock::CostTicks();
    g_srwS(l);
    WaitDone("AcquireSRWLockShared", t0, _AddressOfReturnAddress());
}
static void WINAPI EnterCsTap(LPCRITICAL_SECTION cs)
{
    if (!OnGame())
        return g_enterCs(cs);
    if (TryEnterCriticalSection(cs))
        return;
    const long long t0 = flclock::CostTicks();
    g_enterCs(cs);
    WaitDone("EnterCriticalSection", t0, _AddressOfReturnAddress());
}

static int g_taps = 0, g_tapsMissing = 0;
static HMODULE g_tapped[2] = {};
// The original is known before the slot is written (another FLvibed thread may call through it at once).
template <class F> static void Tap(HMODULE m, const char* name, void* hook, F& orig)
{
    if (!orig)
        if (HMODULE k32 = GetModuleHandleA("kernel32.dll"))
            orig = reinterpret_cast<F>(GetProcAddress(k32, name));
    if (!orig || !hk::ImportSlot(m, "KERNEL32.dll", name))
    {
        ++g_tapsMissing;
        return;
    }
    void* o = hk::PatchImport(m, "KERNEL32.dll", name, hook);
    if (!o)
    {
        ++g_tapsMissing;
        return;
    }
    ++g_taps;
    if (o != hook && !g_tapped[1])
        orig = reinterpret_cast<F>(o); // (the first image's slot as it was: a hook already there keeps its chain)
}

static void TapModule(HMODULE m)
{
    if (!m || m == g_tapped[0] || m == g_tapped[1])
        return;
    (g_tapped[0] ? g_tapped[1] : g_tapped[0]) = m;
    hk::Owner own(router::CoreOwner());
    Tap(m, "CreateThread", reinterpret_cast<void*>(CreateThreadTap), g_createThread);
    Tap(m, "CreateFileA", reinterpret_cast<void*>(CreateFileATap), g_createFileA);
    Tap(m, "CreateFileW", reinterpret_cast<void*>(CreateFileWTap), g_createFileW);
    Tap(m, "FindFirstFileA", reinterpret_cast<void*>(FindFirstATap), g_findFirstA);
    Tap(m, "FindFirstFileExW", reinterpret_cast<void*>(FindFirstExWTap), g_findFirstExW);
    Tap(m, "GetFileAttributesA", reinterpret_cast<void*>(AttrATap), g_attrA);
    Tap(m, "GetFileAttributesExA", reinterpret_cast<void*>(AttrExATap), g_attrExA);
    Tap(m, "GetFileAttributesExW", reinterpret_cast<void*>(AttrExWTap), g_attrExW);
    Tap(m, "LoadLibraryA", reinterpret_cast<void*>(LoadATap), g_loadA);
    Tap(m, "LoadLibraryW", reinterpret_cast<void*>(LoadWTap), g_loadW);
    Tap(m, "LoadLibraryExA", reinterpret_cast<void*>(LoadExATap), g_loadExA);
    Tap(m, "LoadLibraryExW", reinterpret_cast<void*>(LoadExWTap), g_loadExW);
    Tap(m, "ReadFile", reinterpret_cast<void*>(ReadFileTap), g_readFile);
    Tap(m, "WaitForSingleObject", reinterpret_cast<void*>(WaitTap), g_wait);
    Tap(m, "WaitForSingleObjectEx", reinterpret_cast<void*>(WaitExTap), g_waitEx);
    Tap(m, "Sleep", reinterpret_cast<void*>(SleepTap), g_sleep);
    Tap(m, "SleepConditionVariableSRW", reinterpret_cast<void*>(SleepCvTap), g_sleepCv);
    Tap(m, "AcquireSRWLockExclusive", reinterpret_cast<void*>(SrwXTap), g_srwX);
    Tap(m, "AcquireSRWLockShared", reinterpret_cast<void*>(SrwSTap), g_srwS);
    Tap(m, "EnterCriticalSection", reinterpret_cast<void*>(EnterCsTap), g_enterCs);
}

// ------------------------------------------------------------------ the watchdog (its own thread, made with the real CreateThread)
static HANDLE g_watch = nullptr;
static uintptr_t g_copy[2048]; // (the watchdog's alone: a stack copy taken while the game thread is suspended)

// One look at the suspended game thread: its EIP and the top of its stack copied (nothing else while it is held).
static bool Sample(uintptr_t& eip, size_t& words)
{
    if (SuspendThread(g_gameThread) == static_cast<DWORD>(-1))
        return false;
    CONTEXT c = {};
    c.ContextFlags = CONTEXT_CONTROL;
    bool ok = GetThreadContext(g_gameThread, &c) != 0;
    words = 0;
    if (ok)
    {
        eip = c.Eip;
        const uintptr_t lo = c.Esp, hi = g_stackHigh;
        words = lo && hi > lo ? std::min<size_t>((hi - lo) / 4, 2048) : 0;
        if (words)
            memcpy(g_copy, reinterpret_cast<const void*>(lo), words * 4);
    }
    ResumeThread(g_gameThread);
    return ok;
}

// Wakes at every frame's begin; a frame still running after the budget is sampled every 20 ms until it ends (40 lines at most).
static DWORD WINAPI Watchdog(void*)
{
    LONG watched = -1; // the frame being watched, -1 none
    long long begun = 0;
    int samples = 0;
    double waitingSinceMs = -1;
    DWORD look = 1000;
    for (;;)
    {
        if (g_wait(g_beginEvt, watched >= 0 ? look : 1000) == WAIT_OBJECT_0)
        {
            watched = g_frame, begun = g_frameQpc, samples = 0, waitingSinceMs = -1;
            look = std::max<DWORD>(1, g_budgetUs / 1000);
            continue;
        }
        if (watched < 0 || !g_inFrame || g_frame != watched)
        {
            watched = -1;
            continue;
        }
        look = 20;
        uintptr_t eip = 0;
        size_t words = 0;
        if (!Sample(eip, words))
            continue;
        const double ms = flclock::CostUs(begun, flclock::CostTicks()) / 1000.0;
        uintptr_t c[24];
        c[0] = eip;
        const int n = 1 + Candidates(g_copy, words, c + 1, 23);
        const bool waiting = InWaitStub(eip);
        if (samples++ < 40)
        {
            char b[96];
            sprintf_s(b, "S %ld %.1f wait=%d\t", watched, ms, waiting ? 1 : 0);
            Add(b + StackText(c, n));
        }
        if (!waiting)
            waitingSinceMs = -1;
        else if (waitingSinceMs < 0)
            waitingSinceMs = ms;
        if (g_hold && waiting && ms - waitingSinceMs >= g_holdLimitMs)
        {
            char b[96];
            sprintf_s(b, "X %ld %.1f held-worker wait\t", watched, ms);
            Add(b + StackText(c, n));
            ++g_heldFindings;
            Release("the game thread waited past the limit while the workers were held");
        }
    }
}

// ------------------------------------------------------------------ the frame
void Start()
{
    if (!On())
        return;
    InitializeCriticalSection(&g_lineLock);
    InitializeCriticalSection(&g_workerLock);
    g_lines = new (std::nothrow) std::vector<std::string>();
    if (g_lines)
        g_lines->reserve(4096);
    HMODULE self = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCSTR>(&Start), &self);
    MODULEINFO mi = {};
    if (self && K32GetModuleInformation(GetCurrentProcess(), self, &mi, sizeof(mi)))
        g_selfBase = reinterpret_cast<uintptr_t>(mi.lpBaseOfDll), g_selfEnd = g_selfBase + mi.SizeOfImage;
    ResolveWaitStubs();
    ScanModules();
    TapModule(self);
    g_beginEvt = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    if (g_createThread && g_beginEvt)
        g_watch = g_createThread(nullptr, 0, Watchdog, nullptr, 0, &g_watchTid);
    Log("faultwatch: the fault watch for the bench (TEST ONLY): %d import taps in place, %d missing; watchdog %s; wait stubs %d", g_taps,
        g_tapsMissing, g_watch ? "running" : "NOT running", g_waitStubN);
}

void FrameBegin()
{
    if (!On())
        return;
    if (!g_gameTid)
    {
        g_gameTid = GetCurrentThreadId();
        g_gameThread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, g_gameTid);
        g_stackHigh = static_cast<uintptr_t>(__readfsdword(0x04));
    }
    if (g_frame % 300 == 0) // the modules loaded since (each game load's Content.dll; the logic DLL of a development build: its imports too)
    {
        ScanModules();
        HMODULE logic = GetModuleHandleA("FLvibedLogic.dll");
        if (logic && logic != g_tapped[1])
        {
            g_tapped[1] = nullptr;
            TapModule(logic);
        }
    }
    g_ui = false;
    g_frameLines = 0;
    g_frameQpc = flclock::CostTicks();
    g_frameCyc = flclock::ThreadCycles();
    InterlockedIncrement(&g_frame);
    InterlockedExchange(&g_inFrame, 1);
    if (g_beginEvt)
        SetEvent(g_beginEvt);
}

void FrameEnd()
{
    if (!On() || !g_inFrame || !OnGame())
        return;
    InterlockedExchange(&g_inFrame, 0);
    const double us = flclock::CostUs(g_frameQpc, flclock::CostTicks());
    const unsigned long long cyc = flclock::ThreadCycles() - g_frameCyc;
    const bool over = us > g_budgetUs;
    if (over)
        ++g_overBudget;
    if (over || g_frameLines)
    {
        char b[128];
        sprintf_s(b, "%c %ld %.0f %llu load=%d", over ? 'T' : 'E', g_frame, us, cyc, g_ui ? 0 : 1);
        Add(b);
    }
    HoldRunning();
}

void UiPass()
{
    if (On() && OnGame())
        g_ui = true;
}

void VerbBegin()
{
    if (On() && OnGame())
        ++g_verbDepth;
}
void VerbEnd()
{
    if (On() && OnGame() && g_verbDepth > 0)
        --g_verbDepth;
}

// ------------------------------------------------------------------ the cursor's target
static bool g_readSinceWrite = true;
void FocusWrite(int kind, const void* caller, float x, float y)
{
    if (!On() || !OnGame() || g_inTap)
        return;
    ++g_inTap;
    char b[128];
    sprintf_s(b, "P %ld %s %.0f %.0f %s\t", g_frame, kind == 0 ? "to" : kind == 1 ? "release" : "by", x, y,
              Where(reinterpret_cast<uintptr_t>(caller)).c_str());
    Add(b + OwnStack(_AddressOfReturnAddress()));
    g_readSinceWrite = false;
    ++g_focusWrites;
    --g_inTap;
}

void FocusRead()
{
    if (!On() || g_readSinceWrite || !OnGame())
        return;
    g_readSinceWrite = true;
    char b[48];
    sprintf_s(b, "R %ld", g_frame);
    Add(b);
}

// ------------------------------------------------------------------ the verb
static std::string Dump(const char* name)
{
    const std::string n(name);
    if (n.empty() || n.find_first_of("\\/: ") != std::string::npos)
        return "faultwatch dump: <file name in EXE\\>\n";
    FILE* f = nullptr;
    const std::string path = DllDir() + n;
    if (fopen_s(&f, path.c_str(), "wb") || !f)
        return "faultwatch dump: cannot write " + path + "\n";
    ScanModules();
    fprintf(f, "faultwatch 1 budget_us=%u waits_us=%u hold_limit_ms=%u dropped=%u game_tid=%lu\n", g_budgetUs, g_waitUs, g_holdLimitMs,
            g_dropped, g_gameTid);
    const int self = ModOf(g_selfBase);
    fprintf(f, "self %s\n", self >= 0 ? g_mods[self].name : "?"); // (FLvibed's own image, its build's map file resolves it)
    if (g_tapped[1])
        for (int i = 0; i < g_modN; ++i)
            if (g_mods[i].base == reinterpret_cast<uintptr_t>(g_tapped[1]))
                fprintf(f, "self %s\n", g_mods[i].name);
    for (int i = 0; i < g_modN; ++i)
        fprintf(f, "m %s %08X %08X\n", g_mods[i].name, static_cast<u32>(g_mods[i].base), static_cast<u32>(g_mods[i].end - g_mods[i].base));
    // each FLvibed thread as it is now: w <thread id> <start> born|found held|running|ended
    EnterCriticalSection(&g_workerLock);
    for (int i = 0; i < g_workerN; ++i)
    {
        const Worker& w = g_workers[i];
        DWORD code = 0;
        const bool ended = w.h && GetExitCodeThread(w.h, &code) && code != STILL_ACTIVE;
        fprintf(f, "w %lu %s %s %s\n", w.tid, Where(w.start).c_str(), w.born ? "born" : "found", w.held ? "held" : ended ? "ended" : "running");
    }
    LeaveCriticalSection(&g_workerLock);
    EnterCriticalSection(&g_lineLock);
    size_t lines = 0;
    if (g_lines)
        for (const std::string& l : *g_lines)
            fprintf(f, "%s\n", l.c_str()), ++lines;
    LeaveCriticalSection(&g_lineLock);
    fclose(f);
    char b[64];
    sprintf_s(b, " (%zu lines)\n", lines);
    return "faultwatch dump: " + path + b;
}

void Command(const char* args, char* reply, size_t len)
{
    std::string o;
    if (!args)
        args = "";
    while (*args == ' ')
        ++args;
    char b[400];
    if (!On())
        o = "faultwatch: off (FLVIBED_FAULTWATCH=1 on a background test start)\n";
    else if (!strncmp(args, "hold on", 7))
    {
        const int ms = atoi(args + 7);
        if (ms > 0)
            g_holdLimitMs = static_cast<u32>(ms);
        FindRunning();
        InterlockedExchange(&g_hold, 1);
        sprintf_s(b, "faultwatch: holding FLvibed's threads (%d known; new ones from birth, running ones when caught waiting); limit %u ms\n",
                  g_workerN, g_holdLimitMs);
        o = b;
        Add("H on " + std::to_string(g_frame));
    }
    else if (!strncmp(args, "hold off", 8))
    {
        Release("the bench let them go");
        o = "faultwatch: the workers go on\n";
    }
    else if (!strncmp(args, "budget ", 7))
        g_budgetUs = static_cast<u32>(atoi(args + 7)) * 1000, o = "faultwatch: budget " + std::to_string(g_budgetUs / 1000) + " ms\n";
    else if (!strncmp(args, "waits ", 6))
        g_waitUs = static_cast<u32>(atoi(args + 6)), o = "faultwatch: waits over " + std::to_string(g_waitUs) + " us recorded\n";
    else if (!strncmp(args, "mark ", 5))
        Add("M " + std::to_string(g_frame) + " " + (args + 5)), o = "faultwatch: marked\n";
    else if (!strncmp(args, "dump ", 5))
        o = Dump(args + 5);
    else if (!strncmp(args, "threads", 7))
    {
        FindRunning();
        EnterCriticalSection(&g_workerLock);
        for (int i = 0; i < g_workerN; ++i)
        {
            sprintf_s(b, "thread %lu %s%s%s\n", g_workers[i].tid, Where(g_workers[i].start).c_str(), g_workers[i].born ? " born" : "",
                      g_workers[i].held ? " held" : "");
            o += b;
        }
        LeaveCriticalSection(&g_workerLock);
    }
    else
    {
        sprintf_s(b, "faultwatch: frames %ld over-budget %u files %u waits %u held-findings %u focus-writes %u hold %ld workers %d taps %d "
                     "missing %d lines %zu dropped %u\n",
                  g_frame, g_overBudget, g_files, g_waits, g_heldFindings, g_focusWrites, g_hold, g_workerN, g_taps, g_tapsMissing,
                  g_lines ? g_lines->size() : 0, g_dropped);
        o = b;
    }
    strcpy_s(reply, len, o.c_str());
}
} // namespace faultwatch
