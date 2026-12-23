// FLvibed - the one clock (bench v2 unit B2, audit 321_ section 2.3, critic finding X2 in 322_): every time FLvibed reads, in four
// kinds, through this header only. tools\test\clock_lint.py refuses a direct clock read (GetTickCount*, QueryPerformanceCounter,
// timeGetTime, the std::chrono clocks, ...) anywhere else in core\ and modules\; the files that read one today are its baseline
// (tools\test\clock_reads.tsv), which may only shrink.
//
//   game time   the sum of the game's frame dt: decision timers, rate estimates; still while paused. Logic only: it is
//               core\game\gameclock.h (gameclock::NowSec / NowMs / NowMs64), reached here as flclock::GameSec / GameMs / GameMs64.
//               The host has no game clock (its copy of gameclock would never advance): the lint refuses flclock::Game* in the
//               host's files.
//   wall time   the player's clock: UI animation, settle and debounce windows, caches, the logs' stamps. In bench mode it answers
//               from the bench's virtual clock (core\clock_virtual.h, driven by core\host\clockhost.h): one fixed step per frame
//               however long a capture took, so a held frame of 500 ms moves no FLvibed timer. Never for real-time pacing (a
//               wait for a real interval to pass): that is cost time.
//   cost        how long FLvibed's own work took (profiling, budgets, the trace's game-thread time), and real-time pacing. Never
//               virtual: a cost is real time on the real thread. Never a timer: nothing decides by it but a budget or a pace.
//   the game's  its C runtime's clock, with which it stamps what it keeps (a request in its GROUP window). Real in a held world too, as
//   own stamps  the game's own reads of it are. Only to compare with stamps the game wrote: never a timer of FLvibed's.
//
// Step 1 made the door and the lint; step 2 (audit 331_) moved the files behind menus, modes, focus, the pad screens, the docked
// screens and the HUD's timers onto it, behaviour unchanged, and added the virtual mode. Header only. Its one variable is
// `flclock_virtual` below, a C-linkage selectany pointer: one per image whatever namespace includes this header (the host's
// flv_host, the logic's global scope; the release build links both into one image, so one there too). Null (a player's game
// before the logic loads, the unit tests unless they set it) = the real clocks. The host's points at clockhost's reader; the
// loader hands the same reader to the logic's copy at every load (core\loader.h LogicApi::clock). Off, the reader answers
// "real" and every reading is exactly the call it replaced. Unit test tests\unit\clock_test.cpp.
#pragma once
#include "common.h"
#include "game/gameclock.h"

extern "C"
{
// The virtual clock's reader: 1 and the virtual readings (either pointer may be null) while it runs, 0 = read the real clocks.
typedef int(__cdecl* flclock_VirtualFn)(unsigned long long* ms64, double* sec);
__declspec(selectany) flclock_VirtualFn flclock_virtual = nullptr;
}

namespace flclock
{
// ---- game time (logic only, above)
inline double GameSec() { return gameclock::NowSec(); }
inline unsigned long long GameMs64() { return gameclock::NowMs64(); }
inline u32 GameMs() { return gameclock::NowMs(); }
// World time: how far single player's physics has stepped the world (each frame at most 0.0999 s, so behind GameSec
// below 10 fps; gameclock.h). The clock for rates from world positions.
inline double WorldSec() { return gameclock::WorldSec(); }

// ---- the game's own stamps
// What the game would stamp something with now, in its milliseconds; 0: its runtime is not there. (Asked of the runtime the game itself
// uses: FLvibed's own counts from another start.)
inline u32 CrtStampMs()
{
    const HMODULE crt = ::GetModuleHandleA("msvcrt.dll");
    const FARPROC clock = crt ? ::GetProcAddress(crt, "clock") : nullptr;
    return clock ? static_cast<u32>(reinterpret_cast<long(__cdecl*)()>(clock)()) : 0;
}

// ---- wall time
// Milliseconds since an arbitrary start, 64 bits: the stand-in for GetTickCount64 (its ~16 ms steps, its "0 = never" stamps).
inline unsigned long long WallMs64()
{
    unsigned long long v = 0;
    const flclock_VirtualFn f = flclock_virtual;
    if (f && f(&v, nullptr))
        return v;
    return ::GetTickCount64();
}
// Milliseconds, 32 bits like GetTickCount (its low half): `WallMs() - stamp < window` stays right across the wrap.
inline u32 WallMs() { return static_cast<u32>(WallMs64()); }
// Seconds since an arbitrary start, fine-grained (the performance counter): the stand-in for QueryPerformanceCounter /
// timeGetTime / steady_clock used as a time of day for animation.
inline double WallSec()
{
    double s = 0;
    const flclock_VirtualFn fn = flclock_virtual;
    if (fn && fn(nullptr, &s))
        return s;
    LARGE_INTEGER f, c;
    ::QueryPerformanceFrequency(&f);
    ::QueryPerformanceCounter(&c);
    return f.QuadPart > 0 ? static_cast<double>(c.QuadPart) / static_cast<double>(f.QuadPart) : 0.0;
}
// The same, still while a pause holds the voices (gameclock.h HoldSpeech; logic only, as Game* is): the clock of every line said.
inline double SpeechSec() { return gameclock::SpeechSec(WallSec()); }

// ---- cost
// A raw performance-counter stamp and its rate: the cheapest pair for timing a piece of work.
inline long long CostTicks()
{
    LARGE_INTEGER c;
    ::QueryPerformanceCounter(&c);
    return c.QuadPart;
}
inline long long CostTicksPerSec()
{
    LARGE_INTEGER f;
    ::QueryPerformanceFrequency(&f);
    return f.QuadPart > 0 ? f.QuadPart : 1;
}
// Microseconds between two CostTicks stamps (0 if they run backwards).
inline double CostUs(long long from, long long to) { return to > from ? (to - from) * 1e6 / static_cast<double>(CostTicksPerSec()) : 0.0; }
// The calling thread's CPU cycles so far (QueryThreadCycleTime): its own work, not the time others ran (audit 321_ T6).
inline unsigned long long ThreadCycles()
{
    ULONG64 c = 0;
    ::QueryThreadCycleTime(::GetCurrentThread(), &c);
    return c;
}
// The rate ThreadCycles counts at (the processor's own counter), measured over the time since `from` was made.
struct CycleRate
{
    unsigned long long from = __rdtsc();
    long long tick = CostTicks();
    double Us(unsigned long long cycles) const
    {
        const double us = CostUs(tick, CostTicks()), n = static_cast<double>(__rdtsc() - from);
        return n > 0 ? static_cast<double>(cycles) * us / n : 0.0;
    }
};
// A started stopwatch: CostTimer t; ... t.Us().
struct CostTimer
{
    long long start = CostTicks();
    double Us() const { return CostUs(start, CostTicks()); }
    double Ms() const { return Us() / 1000.0; }
    void Restart() { start = CostTicks(); }
};
} // namespace flclock
