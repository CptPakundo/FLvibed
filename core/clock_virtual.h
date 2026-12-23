// FLvibed - the bench's virtual clock, its arithmetic (bench v2 unit B2 step 2, audit 321_ section 2.3, 326_ section 4.3): pure,
// header only, no variable. The one state lives in the host (core\host\clockhost.cpp); core\clock.h's wall readings and, when
// the bench asks, the game modules' imported clock calls answer from it. Unit test tests\unit\clock_test.cpp.
//
// Started, it stands still at the real clocks' values of that moment (so no stamp taken before jumps) and moves only by Step:
// one fixed step per frame, however long the frame (or a capture inside it, or the bench's hold between frames) took. Time is
// kept as whole nanoseconds since the start, so equal steps give equal readings in every run (1/60 s = 16,666,667 ns: 20 ns
// off per second, against a millisecond resolution). Each reading keeps the origin and the units of the call it stands in for:
// the tick count's milliseconds (GetTickCount64, its low 32 bits for GetTickCount, so `now - stamp` stays right across the wrap),
// timeGetTime's own milliseconds, the performance counter's ticks at its own rate, and the fine wall seconds (counter / rate).
#pragma once
#include "common.h"

namespace vclock
{
constexpr long long kNsPerSec = 1000000000LL;
constexpr double kMinStepSec = 0.001, kMaxStepSec = 1.0; // a step outside: refused

struct State
{
    volatile LONG on;       // 1 = the readings below answer; written last by Start, first by Stop
    unsigned long long ms0; // GetTickCount64 at the start
    u32 tgt0;               // timeGetTime at the start
    long long qpc0;         // the performance counter at the start
    long long qpf;          // its rate (ticks per second, > 0)
    long long stepNs;       // one step
    volatile LONGLONG ns;   // time since the start (only the stepping thread writes it; every thread reads it)
    u32 steps;              // steps taken since the start
};

// The step in whole nanoseconds, 0 = refused (outside kMinStepSec..kMaxStepSec, or not a number).
inline long long StepNs(double stepSec)
{
    if (!(stepSec >= kMinStepSec && stepSec <= kMaxStepSec))
        return 0;
    return static_cast<long long>(stepSec * 1e9 + 0.5);
}

// Starts from the real clocks' readings of now; false (the state untouched) for a refused step or a rate <= 0.
inline bool Start(State& s, double stepSec, unsigned long long realMs64, u32 realTgt, long long realQpc, long long qpf)
{
    const long long step = StepNs(stepSec);
    if (!step || qpf <= 0)
        return false;
    InterlockedExchange(&s.on, 0);
    s.ms0 = realMs64, s.tgt0 = realTgt, s.qpc0 = realQpc, s.qpf = qpf, s.stepNs = step, s.steps = 0;
    InterlockedExchange64(&s.ns, 0);
    InterlockedExchange(&s.on, 1); // (a full barrier: every field above is seen before `on`)
    return true;
}
inline void Stop(State& s) { InterlockedExchange(&s.on, 0); }
inline bool On(const State& s) { return s.on != 0; }

// Time moves: one step, or `ns` more (the spin guard's millisecond); nothing while stopped.
inline void Advance(State& s, long long ns)
{
    if (s.on && ns > 0)
        InterlockedExchange64(&s.ns, s.ns + ns);
}
inline void Step(State& s)
{
    if (!s.on)
        return;
    Advance(s, s.stepNs);
    ++s.steps;
}

// The nanoseconds since the start, read whole on any thread (a 64-bit read on x86 is two reads otherwise).
inline long long Ns(const State& s) { return InterlockedCompareExchange64(const_cast<volatile LONGLONG*>(&s.ns), 0, 0); }

// The readings, each in its call's units and origin.
inline unsigned long long Ms64(const State& s) { return s.ms0 + static_cast<unsigned long long>(Ns(s) / 1000000); }
inline u32 Ms(const State& s) { return static_cast<u32>(Ms64(s)); }
inline u32 Tgt(const State& s) { return s.tgt0 + static_cast<u32>(Ns(s) / 1000000); }
// ticks = ns * qpf / 1e9 without the product's overflow (a day of nanoseconds times a 10 MHz rate is past 2^63)
inline long long Qpc(const State& s)
{
    const long long n = Ns(s);
    return s.qpc0 + (n / kNsPerSec) * s.qpf + (n % kNsPerSec) * s.qpf / kNsPerSec;
}
inline double Sec(const State& s) { return static_cast<double>(Qpc(s)) / static_cast<double>(s.qpf); }
} // namespace vclock
