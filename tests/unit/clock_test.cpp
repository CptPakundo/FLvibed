// The one clock (core\clock.h, bench v2 unit B2 step 1): the game part is gameclock's own, the wall part follows the system's
// clocks it stands in for, the cost part never runs backwards and a stopwatch measures work.
#include "clock.h"
#include "clock_virtual.h"
#include "log.h"

#include "test.h"

#include <type_traits>

void Test_clock()
{
    // game time: exactly gameclock's
    gameclock::Reset();
    gameclock::Advance(0.5);
    CHECK_NEAR(flclock::GameSec(), gameclock::kStartSec + 0.5, 0);
    CHECK(flclock::GameMs64() == gameclock::NowMs64());
    CHECK(flclock::GameMs() == gameclock::NowMs());
    gameclock::Reset();

    // wall time: the 64-bit milliseconds are GetTickCount64's (within its step), the 32-bit ones their low half
    const unsigned long long sys = ::GetTickCount64();
    const unsigned long long w64 = flclock::WallMs64();
    CHECK(w64 >= sys && w64 - sys < 1000);
    CHECK(static_cast<u32>(flclock::WallMs64()) - flclock::WallMs() < 1000);
    // the fine wall clock moves forward and matches the coarse one's rate over a short wait
    const double s0 = flclock::WallSec();
    const unsigned long long m0 = flclock::WallMs64();
    ::Sleep(40);
    const double ds = flclock::WallSec() - s0;
    const double dm = (flclock::WallMs64() - m0) / 1000.0;
    CHECK(ds > 0.030 && ds < 2.0);
    CHECK(std::fabs(ds - dm) < 0.05); // (GetTickCount64 steps by ~16 ms: two steps of slack and some)

    // cost: ticks run forward, the rate is positive, a backwards pair is 0, a stopwatch sees a 20 ms sleep
    const long long a = flclock::CostTicks();
    const long long b = flclock::CostTicks();
    CHECK(b >= a);
    CHECK(flclock::CostTicksPerSec() > 0);
    CHECK(flclock::CostUs(b + 1000, b) == 0.0);
    CHECK_NEAR(flclock::CostUs(0, flclock::CostTicksPerSec()), 1e6, 1e-3);
    flclock::CostTimer t;
    ::Sleep(20);
    CHECK(t.Ms() >= 15 && t.Ms() < 2000);
    CHECK_NEAR(t.Us() / 1000.0, t.Ms(), 1.0);
    t.Restart();
    CHECK(t.Ms() < 15);
    // the thread's own cycles: work moves them, a sleep barely does
    const unsigned long long c0 = flclock::ThreadCycles();
    volatile double x = 0;
    for (int i = 0; i < 2000000; ++i)
        x = x + i * 0.5;
    CHECK(flclock::ThreadCycles() > c0);
}

// ---- the virtual clock (B2 step 2): the arithmetic of core\clock_virtual.h, and clock.h answering from it through flclock_virtual
// (the host's reader, core\host\clockhost.cpp, is this test's TestReader over the same State)
static vclock::State g_vs = {};
static int __cdecl TestReader(unsigned long long* ms64, double* sec)
{
    if (!vclock::On(g_vs))
        return 0;
    if (ms64)
        *ms64 = vclock::Ms64(g_vs);
    if (sec)
        *sec = vclock::Sec(g_vs);
    return 1;
}

void Test_clock_virtual()
{
    // refused steps leave it off
    vclock::State s = {};
    CHECK(!vclock::Start(s, 0.0, 1000, 5, 100, 10000000));
    CHECK(!vclock::Start(s, 0.0005, 1000, 5, 100, 10000000));
    CHECK(!vclock::Start(s, 2.0, 1000, 5, 100, 10000000));
    CHECK(!vclock::Start(s, 1.0 / 60, 1000, 5, 100, 0));
    CHECK(!vclock::On(s));
    CHECK(vclock::StepNs(1.0 / 60) == 16666667);

    // started: it stands at the real readings of the start until a step
    CHECK(vclock::Start(s, 1.0 / 60, 1000, 7, 500, 10000000));
    CHECK(vclock::On(s));
    CHECK(vclock::Ms64(s) == 1000 && vclock::Ms(s) == 1000 && vclock::Tgt(s) == 7 && vclock::Qpc(s) == 500);
    // stepping: each step 1/60 s whatever time passed; the milliseconds floor like a tick count (16, 33, 50, ...)
    ::Sleep(30);
    CHECK(vclock::Ms64(s) == 1000);
    vclock::Step(s);
    CHECK(vclock::Ms64(s) == 1016 && vclock::Tgt(s) == 23 && vclock::Qpc(s) == 500 + 166666);
    vclock::Step(s);
    CHECK(vclock::Ms64(s) == 1033);
    for (int i = 0; i < 58; ++i)
        vclock::Step(s);
    CHECK(s.steps == 60);
    CHECK(vclock::Ms64(s) == 2000);
    CHECK_NEAR(vclock::Sec(s) - 500.0 / 10000000, 1.0, 1e-6);
    // 600 steps = 10 s, to the counter's tick
    for (int i = 0; i < 540; ++i)
        vclock::Step(s);
    CHECK(vclock::Ms64(s) == 11000);
    CHECK(vclock::Qpc(s) - 500 == 100000002); // (16,666,667 ns x 600 = 10.0000002 s at 10 MHz)

    // the wrap: the 32-bit readings are the 64-bit ones' low half, so `now - stamp` stays right across it
    vclock::State w = {};
    CHECK(vclock::Start(w, 0.1, 0xFFFFFF00ULL, 0xFFFFFFF0u, 0, 1000));
    const u32 stamp = vclock::Ms(w), tgtStamp = vclock::Tgt(w);
    for (int i = 0; i < 5; ++i)
        vclock::Step(w);
    CHECK(vclock::Ms64(w) == 0xFFFFFF00ULL + 500);
    CHECK(vclock::Ms(w) == static_cast<u32>(0xFFFFFF00ULL + 500)); // wrapped past 0
    CHECK(vclock::Ms(w) < stamp && vclock::Ms(w) - stamp == 500);
    CHECK(vclock::Tgt(w) - tgtStamp == 500);
    // no overflow over a long run at a fast counter: a day of steps at 10 MHz
    vclock::State d = {};
    CHECK(vclock::Start(d, 1.0, 0, 0, 0, 10000000));
    for (int i = 0; i < 86400; ++i)
        vclock::Step(d);
    CHECK(vclock::Qpc(d) == 864000000000LL);
    CHECK(vclock::Ms64(d) == 86400000ULL);

    // stopped: no step moves it, the readings go back to the real ones through clock.h
    vclock::Stop(s);
    CHECK(!vclock::On(s));
    const long long before = vclock::Ns(s);
    vclock::Step(s);
    vclock::Advance(s, 1000000);
    CHECK(vclock::Ns(s) == before);

    // clock.h through the reader: wall time is virtual, cost and thread cycles stay real
    const flclock_VirtualFn saved = flclock_virtual;
    flclock_virtual = TestReader;
    g_vs = {};
    CHECK(flclock::WallMs64() >= ::GetTickCount64() - 1000); // off: the real clock
    CHECK(vclock::Start(g_vs, 0.5, 5000000000ULL, 0, 1000, 1000));
    CHECK(flclock::WallMs64() == 5000000000ULL);
    CHECK(flclock::WallMs() == static_cast<u32>(5000000000ULL));
    CHECK_NEAR(flclock::WallSec(), 1.0, 1e-9);
    const long long c0 = flclock::CostTicks();
    flclock::CostTimer t;
    ::Sleep(20); // a held frame: the wall clock does not move, the cost does
    CHECK(flclock::WallMs64() == 5000000000ULL);
    CHECK(flclock::CostTicks() > c0);
    CHECK(t.Ms() >= 15);
    vclock::Step(g_vs);
    CHECK(flclock::WallMs64() == 5000000500ULL);
    CHECK_NEAR(flclock::WallSec(), 1.5, 1e-9);
    vclock::Stop(g_vs);
    const unsigned long long real = ::GetTickCount64();
    CHECK(flclock::WallMs64() >= real && flclock::WallMs64() - real < 1000);
    flclock_virtual = saved;
}

// ---- B2 step 2's swaps are equal (its verifier, 22 Nov 2026: the equal-swap waiver, tools\test\README.md section 3, point 7). With
// the virtual clock off - no reader (the host before a Start, the unit tests) or a reader that answers "real" (core\host\clockhost.cpp's
// flclock_HostVirtual while stopped: TestReader over a stopped State is the same code) - each new call returns exactly what the call it
// replaced returns: GetTickCount64() -> WallMs64(), GetTickCount() and static_cast<u32>(GetTickCount()) -> WallMs(). The same type
// width and sign, the same value (compared inside a bracket where the system's count did not move), the same 32-bit wrap.
static int __cdecl AnswersReal(unsigned long long*, double*) { return 0; }

void Test_clock_equal()
{
    static_assert(std::is_same<decltype(flclock::WallMs64()), decltype(::GetTickCount64())>::value, "WallMs64 has GetTickCount64's type");
    static_assert(sizeof(flclock::WallMs()) == sizeof(::GetTickCount()) && std::is_unsigned<decltype(flclock::WallMs())>::value &&
                      std::is_unsigned<decltype(::GetTickCount())>::value,
                  "WallMs is unsigned 32-bit like GetTickCount");
    static_assert(sizeof(static_cast<u32>(::GetTickCount())) == sizeof(DWORD), "the old cast was the identity");

    const flclock_VirtualFn saved = flclock_virtual;
    g_vs = {}; // stopped
    const flclock_VirtualFn readers[] = {nullptr, AnswersReal, TestReader};
    for (const flclock_VirtualFn r : readers)
    {
        flclock_virtual = r;
        int bracket = 0, same64 = 0, same32 = 0;
        for (int i = 0; i < 20000; ++i)
        {
            const ULONGLONG a = ::GetTickCount64();
            const unsigned long long w64 = flclock::WallMs64();
            const DWORD g = ::GetTickCount();
            const u32 w32 = flclock::WallMs();
            const ULONGLONG b = ::GetTickCount64();
            if (a != b)
                continue; // the count moved inside the bracket: no exact comparison
            ++bracket;
            same64 += w64 == a;
            // GetTickCount is the low half of GetTickCount64's count (so it wraps with it), and so is WallMs
            same32 += g == static_cast<DWORD>(a) && w32 == g && static_cast<u32>(g) == w32;
        }
        CHECK(bracket > 1000);
        CHECK(same64 == bracket);
        CHECK(same32 == bracket);
    }

    // the wrap: WallMs is the 64-bit count's low half as GetTickCount is, so a window across 2^32 is the same number of milliseconds
    // (the reader puts the count just before the wrap: the derivation WallMs = static_cast<u32>(WallMs64) is the off path's own)
    flclock_virtual = TestReader;
    g_vs = {};
    CHECK(vclock::Start(g_vs, 0.016, 0xFFFFFFF0ULL, 0, 0, 1000));
    const u32 stamp = flclock::WallMs();
    const DWORD oldStamp = static_cast<DWORD>(0xFFFFFFF0ULL); // what GetTickCount answered at that count
    CHECK(stamp == oldStamp);
    vclock::Step(g_vs);
    vclock::Step(g_vs); // 32 ms on: past 2^32
    CHECK(flclock::WallMs64() == 0x100000010ULL);
    CHECK(flclock::WallMs() == 0x10u);
    CHECK(flclock::WallMs() - stamp == 32u);
    CHECK(static_cast<DWORD>(0x100000010ULL) - oldStamp == 32u); // GetTickCount's own arithmetic at the same counts
    CHECK(flclock::WallMs() - stamp < 250u);                     // a window (typeblock's 250 ms) stays right across the wrap
    vclock::Stop(g_vs);
    flclock_virtual = saved;
}

// The equal swap of bench E3 (audit 338_): perf::Now -> flclock::WallSec where HUD 2 and its draw kit time by it (the alerts' arming,
// the reticle's and the threat sphere's clocks and their hit reports, the marquees, the sim marks), calls and the function pointer
// alike. Off (no reader, a reader answering "real", a stopped virtual clock) both are the performance counter over its rate with no
// offset: the same type, and every WallSec read lies between the perf::Now reads around it (the same origin and units; the counter
// cannot be stood still to compare one value); a measured interval is the same length on both.
void Test_clock_equal_sec()
{
    static_assert(std::is_same<decltype(&flclock::WallSec), decltype(&perf::Now)>::value, "the same function type (h.seconds, the kit's clock)");
    static_assert(std::is_same<decltype(flclock::WallSec()), decltype(perf::Now())>::value, "the same result type");
    perf::SetClock(nullptr); // (the game's: no test clock)
    const flclock_VirtualFn saved = flclock_virtual;
    g_vs = {}; // stopped
    const flclock_VirtualFn readers[] = {nullptr, AnswersReal, TestReader};
    for (const flclock_VirtualFn r : readers)
    {
        flclock_virtual = r;
        int between = 0, ordered = 0;
        for (int i = 0; i < 20000; ++i)
        {
            const double a = perf::Now();
            const double w = flclock::WallSec();
            const double b = perf::Now();
            ++between;
            ordered += a <= w && w <= b;
        }
        CHECK(ordered == between);
        // an interval: 20 ms of sleep reads the same length on both, in seconds (WallSec's inside perf::Now's: the reads' order)
        const double p0 = perf::Now(), w0 = flclock::WallSec();
        Sleep(20);
        const double w1 = flclock::WallSec(), p1 = perf::Now();
        CHECK(w1 - w0 <= p1 - p0 && w1 - w0 > 0.5 * (p1 - p0));
        CHECK(p1 - p0 >= 0.015 && p1 - p0 < 10);
    }
    // the pointer: a function that holds either answers alike
    double (*seconds)() = flclock::WallSec;
    flclock_virtual = nullptr;
    const double a = perf::Now(), w = seconds(), b = perf::Now();
    CHECK(a <= w && w <= b);
    flclock_virtual = saved;
}
