// What the mod costs, written by the player's log (audit 164_ bundle 3 idea 4; core\log.h CostLine, the slow-frame watch in
// perf::NewFrame): the cost line's form (the costliest scopes first, no path, bounded), the slow-frame lines (not in the first
// kSlowFrameAfter frames, at most kSlowFrameLines, the mode named), the worst frame kept as before, and what writing costs.
#include "test.h"
#include "common.h"
#include "log.h"

#include <string>
#include <vector>

namespace
{
std::vector<std::string> g_lines;
void Sink(const char* line) { g_lines.push_back(line); }

// The test's own clock (perf::SetClock): time passes only when Spin says so, so no scope's length depends on the machine's load.
double g_now = 1000;
long g_reads = 0;
double Clock()
{
    ++g_reads;
    return g_now;
}
void Spin(double sec) { g_now += sec; }
} // namespace

void Test_costline()
{
    LogSetSink(Sink, "");
    perf::SetClock(Clock);
    perf::Report(); // (a clean table)
    perf::SetTag("Space");
    // frames of three scopes: "big" 40 us, "small" 5 us inside it, "other" 10 us beside it
    for (int i = 0; i < 200; ++i)
    {
        perf::NewFrame();
        {
            perf::Scope a("big");
            Spin(35e-6);
            perf::Scope b("small");
            Spin(5e-6);
        }
        perf::Scope c("other");
        Spin(10e-6);
    }
    perf::NewFrame();
    char line[512];
    const int n = perf::CostLine(line, sizeof(line));
    const std::string s = line;
    CHECK(n == static_cast<int>(s.size()) && n > 0);
    CHECK(s.rfind("[COST] ", 0) == 0 && s.find("201 frames") != std::string::npos);
    const size_t big = s.find(" big "), other = s.find(" other "), small = s.find(" small ");
    CHECK(big != std::string::npos && other != std::string::npos && small != std::string::npos && big < other && other < small);
    CHECK(s.find('\\') == std::string::npos && s.find(":/") == std::string::npos); // (no path: scope names and numbers only)
    // bounded: a short buffer is cut, never overrun
    char tiny[24];
    memset(tiny, 'x', sizeof(tiny));
    const int t = perf::CostLine(tiny, sizeof(tiny));
    CHECK(t == static_cast<int>(sizeof(tiny)) - 1 && tiny[sizeof(tiny) - 1] == 0);
    CHECK(perf::CostLine(line, sizeof(line), 1) < n); // (the top one only)

    // the slow-frame watch: none in the first kSlowFrameAfter frames, then a line per slow frame up to kSlowFrameLines
    perf::Report();
    g_lines.clear();
    auto frame = [](double work) {
        perf::NewFrame();
        perf::Scope s("work");
        Spin(work);
    };
    frame(perf::kSlowFrameSec * 1.5); // (a load's frame: frame 1)
    for (long i = 1; i < perf::kSlowFrameAfter; ++i)
        frame(0);
    perf::NewFrame();
    CHECK(g_lines.empty());
    // a mode change's own work is not a hitch (audit 192_): a slow frame just before a change is dropped, the frames just after
    // one are not watched, and the same mode named again is no change
    frame(perf::kSlowFrameSec * 2);
    for (int i = 0; i < perf::kSlowFrameSettle / 2; ++i)
        frame(0);
    perf::SetTag("Docked");
    frame(perf::kSlowFrameSec * 3);
    for (int i = 0; i < perf::kSlowFrameSettle + 2; ++i)
        frame(0);
    perf::NewFrame();
    CHECK(g_lines.empty());
    perf::SetTag("Space");
    for (int i = 0; i < perf::kSlowFrameSettle + 2; ++i)
        frame(0);
    static const char space[] = "Space"; // (another pointer, the same name)
    perf::SetTag(space);
    // then a line per slow frame in steady flight, written kSlowFrameSettle frames after it, up to kSlowFrameLines
    for (int i = 0; i < perf::kSlowFrameLines + 2; ++i)
    {
        frame(perf::kSlowFrameSec * 1.3);
        for (int k = 0; k < perf::kSlowFrameSettle + 1; ++k)
            frame(0);
    }
    perf::NewFrame();
    int slow = 0;
    for (const std::string& l : g_lines)
        slow += l.find("[COST] slow frame") == 0 && l.find("mode Space") != std::string::npos;
    CHECK(slow == perf::kSlowFrameLines && static_cast<int>(g_lines.size()) == slow);
    // the worst frame is still the worst (the watch kept it: the load's frame)
    perf::CostLine(line, sizeof(line));
    const char* w = strstr(line, "worst frame ");
    CHECK(w && atof(w + 12) >= perf::kSlowFrameSec * 1.5e6 * 0.95);

    // what writing costs. Not timed (a wall-clock threshold fails on a loaded machine): counted in clock reads, the cost's real unit.
    // NewFrame reads no clock (one compare), a cost line reads it once, a scope twice.
    perf::Report();
    for (int i = 0; i < 32; ++i)
    {
        static const char* const names[32] = {"s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7", "s8", "s9", "s10", "s11", "s12", "s13", "s14", "s15",
                                              "s16", "s17", "s18", "s19", "s20", "s21", "s22", "s23", "s24", "s25", "s26", "s27", "s28", "s29", "s30", "s31"};
        perf::Scope sc(names[i]);
    }
    g_reads = 0;
    for (int i = 0; i < 1000; ++i)
        perf::CostLine(line, sizeof(line));
    CHECK(g_reads == 1000);
    g_reads = 0;
    for (int i = 0; i < 100000; ++i)
        perf::NewFrame();
    CHECK(g_reads == 0);
    // the table's bound (128 names): a name past it is counted, never timed, and both reports say so; the top ten by default
    perf::Report();
    {
        static char names[134][8];
        for (int i = 0; i < 134; ++i)
        {
            snprintf(names[i], sizeof names[i], "n%d", i);
            perf::Scope sc(names[i]);
            Spin(i < 10 ? 1e-3 : 1e-6);
        }
        perf::Scope again(names[130]); // (a dropped name again: one more run, not one more name)
    }
    perf::NewFrame();
    char wide[2048];
    perf::CostLine(wide, sizeof(wide));
    const std::string cost = wide;
    CHECK(cost.find("; 7 scope runs untimed (table full, first n128)") != std::string::npos);
    CHECK(cost.find(" n9 ") != std::string::npos && cost.find(" n10 ") == std::string::npos); // (ten rows: n0..n9, the slow ones)
    const std::string rep = perf::Report();
    CHECK(rep.find("  n127 ") != std::string::npos && rep.find("  n128 ") == std::string::npos);
    CHECK(rep.find("7 runs not timed, of n128, n129, n130, n131, n132, n133)") != std::string::npos);
    if (g_test.verbose) // (real time, printed only: the maintainer's look at the cost, never a check)
    {
        perf::SetClock(nullptr);
        const double t0 = perf::Now();
        for (int i = 0; i < 1000; ++i)
            perf::CostLine(line, sizeof(line));
        const double perLine = (perf::Now() - t0) / 1000;
        const double t1 = perf::Now();
        for (int i = 0; i < 100000; ++i)
            perf::NewFrame();
        const double perFrame = (perf::Now() - t1) / 100000;
        printf("  costline: a cost line %.2f us, NewFrame %.3f us\n", perLine * 1e6, perFrame * 1e6);
    }
    perf::SetClock(nullptr);
    perf::Report(); // (the real clock's table again: nothing of the test's time stays)
    if (g_test.verbose) // (main.cpp's sink back)
        LogSetSink([](const char* l) { fprintf(stderr, "  log: %s\n", l); }, "");
    else
        LogSetSink(nullptr, "");
}
