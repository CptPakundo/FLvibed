// The HUD 2 profile (core\game\prof.h): off records nothing; on starts at a frame start; self and inclusive time through nested
// roots, parts, perf scopes (the bridge) and kit tags (laps); a submit's time, vertices and passes charged to every scope around
// it; PX4's scopes told apart; the medians and p90s per frame; scopes a fault left open dropped and counted.
#include "test.h"
#include "common.h"
#include "log.h"
#include "game/prof.h"

#include <sstream>
#include <string>

namespace
{
long long g_t = 0;      // ticks: one a microsecond (SetClocks' rate below)
long long g_stolen = 0; // time the thread was off the core (no cycles)
long long Ticks() { return g_t; }
unsigned long long Cycles() { return static_cast<unsigned long long>(g_t - g_stolen) * 3; } // 3 cycles a microsecond on the core
double g_perfNow = 0;
double PerfClock() { return g_perfNow; }
void Spin(long long us) { g_t += us; }
std::string Verb(const char* line)
{
    std::istringstream in(line);
    return prof::Command(in);
}
bool Near(double a, double b) { return a > b - 0.01 && a < b + 0.01; }
} // namespace

void Test_prof()
{
    prof::SetClocks(Ticks, Cycles, 1000000, 3.0);
    perf::SetClock(PerfClock);

    // off: nothing recorded, the scopes inert
    prof::NewFrame();
    {
        prof::Scope r("idle", prof::kRoot);
        Spin(50);
    }
    prof::NewFrame();
    CHECK(!prof::On() && prof::TotalsNow().frames == 0);
    prof::Row row;
    CHECK(!prof::RowOf("idle", prof::kRoot, row));

    // on: from the next frame start only
    CHECK(Verb("on").find("next frame") != std::string::npos);
    CHECK(!prof::On());
    {
        prof::Scope r("early", prof::kRoot); // (before the frame start: not recorded)
        Spin(5);
    }
    prof::NewFrame();
    CHECK(prof::On());

    // 10 frames: root "a" = 100 us, inside it part "b" = 30 us holding a submit of 10 us (60 vertices, 2 draws), a perf scope
    // "brid" of 20 us, kit tags "t1" 5 us and "t2" 7 us (t2 ends with "a"), and "a"'s own 38 us; a second root "c" of k us
    // (k = 1..10); a perf scope and a tag outside every root (not recorded); a PX4 perf scope inside "c" in frame 10 only
    for (int k = 1; k <= 10; ++k)
    {
        {
            prof::Tag("loose"); // (no root open: ignored)
            perf::Scope outside("outside");
            Spin(3);
        }
        {
            prof::Scope a("a", prof::kRoot);
            Spin(10);
            {
                prof::Scope b("b", prof::kPart);
                Spin(20);
                prof::Submit s("submit.kit", 60, 2);
                Spin(10);
            }
            {
                perf::Scope br("brid");
                Spin(20);
            }
            Spin(28);
            prof::Tag("t1");
            Spin(5);
            prof::Tag("t2");
            Spin(7);
        }
        {
            prof::Scope c("c", prof::kRoot);
            Spin(k);
            if (k == 10)
            {
                perf::Scope px("hud2.px4.build");
                Spin(40);
                prof::Submit s("submit.render", 6, 1);
                Spin(10);
            }
        }
        prof::NewFrame();
    }
    const prof::Totals t = prof::TotalsNow();
    CHECK(t.frames == 10 && t.notTimed == 0);
    // HUD 2 total per frame: 100 + k (+50 in frame 10): medians of 101..109, 160
    CHECK(Near(t.hudMed, 105) && Near(t.hudP90, 109));
    CHECK(Near(t.threadMed, 105)); // (the roots' cycles at 3 a microsecond)
    CHECK(Near(t.hud, (1000 + 55 + 50) / 10.0));
    CHECK(Near(t.submit, (100 + 10) / 10.0) && Near(t.px4, 5.0) && Near(t.px4Submit, 1.0));
    CHECK(Near(t.verts, 60 + 0.6) && Near(t.passes, 1.1));

    CHECK(prof::RowOf("a", prof::kRoot, row));
    CHECK(Near(row.inclMed, 100) && Near(row.selfMed, 38) && Near(row.submit, 10) && Near(row.verts, 60) && Near(row.passes, 1) &&
          Near(row.draws, 2) && Near(row.threadMed, 100) && row.parent == nullptr && row.framesRan == 10);
    CHECK(Near(row.share, 100.0 * 380 / 1105));
    CHECK(prof::RowOf("b", prof::kPart, row) && Near(row.inclMed, 30) && Near(row.selfMed, 20) && Near(row.submit, 10) && row.parent &&
          std::string(row.parent) == "a");
    CHECK(prof::RowOf("submit.kit", prof::kSubmit, row) && Near(row.inclMed, 10) && Near(row.submit, 10) && std::string(row.parent) == "b");
    CHECK(prof::RowOf("brid", prof::kBridge, row) && Near(row.selfMed, 20));
    CHECK(prof::RowOf("t1", prof::kLap, row) && Near(row.selfMed, 5));
    CHECK(prof::RowOf("t2", prof::kLap, row) && Near(row.selfMed, 7)); // (closed with "a")
    CHECK(prof::RowOf("c", prof::kRoot, row) && Near(row.inclMed, 5) && Near(row.inclP90, 9) && row.framesRan == 10);
    CHECK(prof::RowOf("hud2.px4.build", prof::kBridge, row) && row.framesRan == 1 && Near(row.inclMed, 50) && Near(row.selfMed, 40));
    CHECK(!prof::RowOf("outside", prof::kBridge, row) && !prof::RowOf("loose", prof::kLap, row) && !prof::RowOf("early", prof::kRoot, row));
    // the shares of all rows sum to 100 %
    double sum = 0;
    for (const auto& [n, k] : {std::pair<const char*, prof::Kind>{"a", prof::kRoot}, {"b", prof::kPart}, {"submit.kit", prof::kSubmit},
                               {"brid", prof::kBridge}, {"t1", prof::kLap}, {"t2", prof::kLap}, {"c", prof::kRoot},
                               {"hud2.px4.build", prof::kBridge}, {"submit.render", prof::kSubmit}})
        if (prof::RowOf(n, k, row))
            sum += row.share;
    CHECK(Near(sum, 100.0));
    const std::string d = Verb("dump");
    CHECK(d.find("prof on: 10 frames") != std::string::npos && d.find("R a < -") != std::string::npos && d.find("L #t2 < a") != std::string::npos);
    CHECK(d.find("without PX4") != std::string::npos);

    // a scope a fault skipped (left open at the frame start): dropped and counted, the next frame clean
    {
        const int tok = prof::Enter("faulted", prof::kRoot);
        CHECK(tok == 0);
        Spin(4);
    }
    prof::NewFrame();
    CHECK(prof::TotalsNow().notTimed == 1);
    // reset: the window empties at the next frame start
    Verb("reset");
    prof::NewFrame();
    CHECK(prof::TotalsNow().frames == 0 && prof::TotalsNow().notTimed == 0);
    // one submit name in two surfaces: a row each, by the scope it is in
    for (const char* surface : {"x", "y"})
    {
        prof::Scope r(surface, prof::kRoot);
        prof::Tag("p"); // (a part before the submit: it ends at the submit, the submit is the surface's)
        Spin(2);
        prof::Submit s("submit.kit", surface[0] == 'x' ? 10 : 20, 1);
        Spin(surface[0] == 'x' ? 3 : 4);
    }
    prof::NewFrame();
    CHECK(prof::RowOf("submit.kit", prof::kSubmit, row, "x") && Near(row.verts, 10) && Near(row.inclMed, 3));
    CHECK(prof::RowOf("submit.kit", prof::kSubmit, row, "y") && Near(row.verts, 20) && Near(row.inclMed, 4));
    CHECK(prof::RowOf("p", prof::kLap, row, "x") && Near(row.inclMed, 2) && Near(row.submit, 0) && Near(row.verts, 0));
    CHECK(!prof::RowOf("submit.kit", prof::kSubmit, row, "b")); // (b's, from before the reset: not in this window)
    // a frame the thread lost the core in (wall 510 us, thread 10 us): left out of the medians and shares while enough are undisturbed
    Verb("reset");
    prof::NewFrame();
    for (int k = 0; k <= 10; ++k)
    {
        {
            prof::Scope q("q", prof::kRoot);
            Spin(10);
            if (k == 10)
                g_t += 500, g_stolen += 500;
        }
        prof::NewFrame();
    }
    const prof::Totals td = prof::TotalsNow();
    CHECK(td.frames == 11 && td.clean == 10 && td.cleanRead && Near(td.hudMed, 10) && Near(td.hudP90, 10));
    CHECK(prof::RowOf("q", prof::kRoot, row) && Near(row.selfMed, 10) && Near(row.inclP90, 10) && Near(row.mean, 10) && Near(row.share, 100));
    CHECK(Verb("dump").find("undisturbed frames (10 of 11") != std::string::npos);
    // the wait column reads EVERY frame: the lost-core frame's 500 us shows (mean 500 / 11) though the rows above leave it out
    CHECK(Near(row.waitMean, 500.0 / 11));
    CHECK(Verb("dump").find("roots' wait, every frame") != std::string::npos);
    // the tail line (tools\test\quietprof.ps1 parses it): every frame, the lost-core one too: p50 10, p99 and max 510
    CHECK(Verb("dump").find("tail, every frame (11 frames): HUD 2 total us mean 55.5 p50 10.0 p90 10.0 p99 510.0 max 510.0;") != std::string::npos);
    // off: from the next frame start; the window stays readable, scopes inert again
    Verb("off");
    prof::NewFrame();
    CHECK(!prof::On());
    {
        prof::Scope r("after", prof::kRoot);
        Spin(5);
    }
    prof::NewFrame();
    CHECK(!prof::RowOf("after", prof::kRoot, row) && Verb("status").find("prof off") == 0);
    CHECK(Verb("bogus").find("usage") == 0);

    prof::SetClocks(nullptr, nullptr, 0, 0);
    perf::SetClock(nullptr);
    perf::Report();
}
