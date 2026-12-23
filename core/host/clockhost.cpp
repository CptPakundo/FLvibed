// FLvibed - the bench's virtual clock in the host (clockhost.h; TEST ONLY). One vclock::State for the process; the reader below
// is what core\clock.h's flclock_virtual points at, in the host (Start sets it) and in the logic (the loader hands it over at every
// load, core\loader.cpp). Nothing here runs unless a test start asks: Start refuses without the test switch.
//  - FLvibed's wall readings: every thread reads the virtual time while it runs (a stamp taken on one thread is compared on another).
//  - The game's imported clock calls (with gameImports): only the game's thread gets the virtual time, every other thread the real
//    call's (the sound libraries' and the other plugins' threads pace themselves by real time: frozen, they could wait for ever).
//    The calls patched: kernel32 GetTickCount, GetTickCount64, QueryPerformanceCounter, winmm timeGetTime, in the import tables
//    of the game's folder's modules (Freelancer.exe, common.dll, server.dll, ..., the install's plugins), never FLvibed's own,
//    never a system DLL. A slot another mod already rewrote is left as it is (its hook keeps the chain) and counted as foreign.
//    Not covered: a clock read through GetProcAddress, the shared time page read directly, the C runtime's clock() / time(), the
//    times of day (GetSystemTime*, GetLocalTime): seeds, saves' stamps, chat.
//  - The spin guard: the game's own loops that wait for time to pass outside the main loop (a loading screen's pacing; the frame
//    timer's minimum frame time when the step is shorter than it) would never end on a clock that moves only by frames. After
//    kSpinReads virtual answers on the game's thread with no frame between, each further one moves the clock by 1 ms, logged
//    once per start: the wait ends, the run is no longer exactly stepped there and says so.
//  - Modules loaded after Start (Server.dll at a game's start, a plugin) are patched at the next rescan: Start, then every
//    kRescanFrames frames.
#include "all.h"

#include "clock.h"
#include "clock_virtual.h"
#include "clockhost.h"

namespace clockhost
{
static vclock::State g_s = {};
static DWORD g_thread = 0;          // the game's thread (Start's caller)
static bool g_imports = false;      // the game's imports answer from it
static LONG g_spinReads = 0;        // virtual answers to the game's imports since the last frame (game's thread only)
static u32 g_spinMs = 0;            // milliseconds the spin guard added since the start
static u32 g_patched = 0, g_foreign = 0, g_scans = 0;
constexpr LONG kSpinReads = 100000;
constexpr u32 kRescanFrames = 64;

// ---- the game's imports
typedef DWORD(WINAPI* TickFn)();
typedef ULONGLONG(WINAPI* Tick64Fn)();
typedef BOOL(WINAPI* QpcFn)(LARGE_INTEGER*);
static TickFn g_realTick = nullptr, g_realTgt = nullptr;
static Tick64Fn g_realTick64 = nullptr;
static QpcFn g_realQpc = nullptr;

static bool Virtual()
{
    return g_s.on && g_imports && GetCurrentThreadId() == g_thread;
}
static void SpinGuard()
{
    if (++g_spinReads <= kSpinReads)
        return;
    vclock::Advance(g_s, 1000000);
    if (g_spinMs++ == 0)
        Log("wallclock: the game's thread read the clock %ld times with no frame between (a wait outside the main loop): from here each "
            "read moves it 1 ms until the next frame",
            static_cast<long>(kSpinReads));
}
static DWORD WINAPI TickHook()
{
    if (!Virtual())
        return g_realTick();
    SpinGuard();
    return vclock::Ms(g_s);
}
static ULONGLONG WINAPI Tick64Hook()
{
    if (!Virtual())
        return g_realTick64();
    SpinGuard();
    return vclock::Ms64(g_s);
}
static BOOL WINAPI QpcHook(LARGE_INTEGER* c)
{
    if (!c || !Virtual())
        return g_realQpc(c);
    SpinGuard();
    c->QuadPart = vclock::Qpc(g_s);
    return TRUE;
}
static DWORD WINAPI TgtHook()
{
    if (!Virtual())
        return g_realTgt();
    SpinGuard();
    return vclock::Tgt(g_s);
}

static bool ResolveReal()
{
    const HMODULE k = GetModuleHandleA("kernel32.dll");
    const HMODULE w = GetModuleHandleA("winmm.dll");
    g_realTick = k ? reinterpret_cast<TickFn>(GetProcAddress(k, "GetTickCount")) : nullptr;
    g_realTick64 = k ? reinterpret_cast<Tick64Fn>(GetProcAddress(k, "GetTickCount64")) : nullptr;
    g_realQpc = k ? reinterpret_cast<QpcFn>(GetProcAddress(k, "QueryPerformanceCounter")) : nullptr;
    g_realTgt = w ? reinterpret_cast<TickFn>(GetProcAddress(w, "timeGetTime")) : nullptr;
    return g_realTick && g_realTick64 && g_realQpc; // (winmm: the game imports it, so it is loaded; without it its slot is skipped)
}

static void PatchModule(HMODULE m)
{
    struct Import
    {
        const char* dll;
        const char* name;
        void* real;
        void* hook;
    };
    const Import list[] = {
        {"kernel32.dll", "GetTickCount", reinterpret_cast<void*>(g_realTick), reinterpret_cast<void*>(TickHook)},
        {"kernel32.dll", "GetTickCount64", reinterpret_cast<void*>(g_realTick64), reinterpret_cast<void*>(Tick64Hook)},
        {"kernel32.dll", "QueryPerformanceCounter", reinterpret_cast<void*>(g_realQpc), reinterpret_cast<void*>(QpcHook)},
        {"winmm.dll", "timeGetTime", reinterpret_cast<void*>(g_realTgt), reinterpret_cast<void*>(TgtHook)},
    };
    for (const Import& i : list)
    {
        void** slot = i.real ? hk::ImportSlot(m, i.dll, i.name) : nullptr;
        if (!slot || *slot == i.hook)
            continue;
        if (*slot != i.real)
        {
            ++g_foreign;
            continue;
        }
        if (hk::PatchImport(m, i.dll, i.name, i.hook))
            ++g_patched;
    }
}

// Every module whose file is in the game's folder, but FLvibed's own (FLvibed.dll, FLvibedLogic*.dll).
static void PatchGame()
{
    ++g_scans;
    char exe[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    char* slash = strrchr(exe, '\\');
    if (!slash)
        return;
    const size_t dirLen = static_cast<size_t>(slash - exe) + 1;
    const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap == INVALID_HANDLE_VALUE)
        return;
    MODULEENTRY32 e = {};
    e.dwSize = sizeof(e);
    for (BOOL ok = Module32First(snap, &e); ok; ok = Module32Next(snap, &e))
    {
        const char* file = strrchr(e.szExePath, '\\');
        if (!file || static_cast<size_t>(file - e.szExePath) + 1 != dirLen || _strnicmp(e.szExePath, exe, dirLen) != 0)
            continue;
        if (_strnicmp(file + 1, "FLvibed", 7) == 0)
            continue;
        PatchModule(e.hModule);
    }
    CloseHandle(snap);
}

// ---- the reader (core\clock.h flclock_virtual)
} // namespace clockhost

extern "C" int __cdecl flclock_HostVirtual(unsigned long long* ms64, double* sec)
{
    if (!vclock::On(clockhost::g_s))
        return 0;
    if (ms64)
        *ms64 = vclock::Ms64(clockhost::g_s);
    if (sec)
        *sec = vclock::Sec(clockhost::g_s);
    return 1;
}

namespace clockhost
{
bool Start(double stepSec, bool gameImports, const char* why)
{
    if (!TestSwitch())
        return false;
    const bool real = ResolveReal();
    LARGE_INTEGER c, f;
    QueryPerformanceCounter(&c);
    QueryPerformanceFrequency(&f);
    const u32 tgt = g_realTgt ? g_realTgt() : 0;
    if (!vclock::Start(g_s, stepSec, GetTickCount64(), tgt, c.QuadPart, f.QuadPart))
        return false;
    g_thread = GetCurrentThreadId();
    g_spinReads = 0, g_spinMs = 0;
    flclock_virtual = flclock_HostVirtual; // (the host's copy; the logic's is the loader's, core\loader.cpp)
    if (gameImports && !g_imports)
    {
        if (real)
        {
            g_imports = true;
            PatchGame();
        }
        else
            Log("wallclock: the system's clock calls not found: the game's imports stay real");
    }
    Log("wallclock: virtual from %s, step %.6f s, the game's imports %s (%u patched, %u foreign)", why ? why : "?", stepSec,
        g_imports ? "virtual on its thread" : "real", g_patched, g_foreign);
    return true;
}

void Stop()
{
    if (!vclock::On(g_s))
        return;
    vclock::Stop(g_s);
    Log("wallclock: real again after %u steps", g_s.steps);
}

bool On() { return vclock::On(g_s); }

void Frame()
{
    if (!vclock::On(g_s) || GetCurrentThreadId() != g_thread)
        return;
    vclock::Step(g_s);
    g_spinReads = 0;
    if (g_imports && g_s.steps % kRescanFrames == 0)
        PatchGame();
}

void Describe(char* out, size_t len)
{
    const bool on = vclock::On(g_s);
    sprintf_s(out, len,
              "wallclock %s step_ns=%lld steps=%u ms=%llu imports=%s patched=%u foreign=%u scans=%u spin_ms=%u\n",
              on ? "virtual" : "real", g_s.stepNs, g_s.steps, on ? vclock::Ms64(g_s) : GetTickCount64(),
              g_imports ? "virtual" : "real", g_patched, g_foreign, g_scans, g_spinMs);
}

void Command(const char* args, char* reply, size_t len)
{
    while (*args == ' ')
        ++args;
    if (!strncmp(args, "virtual", 7))
    {
        int fps = 60;
        const char* p = args + 7;
        const bool imports = strstr(p, "imports") != nullptr;
        if (sscanf_s(p, "%d", &fps) != 1)
            fps = 60;
        if (fps < 1 || !Start(1.0 / fps, imports, "the wallclock verb"))
        {
            sprintf_s(reply, len, "wallclock virtual: refused (the test switch, fps 1..1000)\n");
            return;
        }
    }
    else if (!strncmp(args, "off", 3))
        Stop();
    else if (strncmp(args, "state", 5) && *args)
    {
        sprintf_s(reply, len, "wallclock: virtual [fps, default 60] [imports] | off | state\n");
        return;
    }
    Describe(reply, len);
}
} // namespace clockhost
