// A lane ride's early end (modules\autopilot\src\lane_end.h): the game's code 1 at any time during the ride names the
// disruption; other codes only, no result or no listener keep the old guess (the nearest ring closed, "disrupted?").
// The sequences follow core\host\events.cpp ManeuverResult: every result grows `seq`, a code 1 also `disrupted`.
#include "../../modules/autopilot/src/lane_end.h"

#include "test.h"

namespace
{
// the host's tally, as events.cpp keeps it
struct Tally
{
    u32 seq = 0, disrupted = 0;
    int code = -1;
    void Report(int c)
    {
        code = c;
        if (c == 1)
            ++disrupted;
        ++seq;
    }
};

laneend::Facts Ride(const Tally& atStart, const Tally& atEnd)
{
    laneend::Facts f;
    f.seqStart = atStart.seq, f.disruptedStart = atStart.disrupted;
    f.seqEnd = atEnd.seq, f.disruptedEnd = atEnd.disrupted, f.codeEnd = atEnd.code;
    return f;
}
} // namespace

void Test_lane_end()
{
    // code 1 seen during the ride, then code 4 every frame (a formation lost, game check 2 of 17 Nov 2026): still the game's word
    {
        Tally h;
        h.Report(5); // an earlier ride's results are not this ride's
        const Tally start = h;
        h.Report(1);
        for (int i = 0; i < 188; ++i)
            h.Report(4);
        const laneend::Facts f = Ride(start, h);
        CHECK(laneend::GameSaysDisrupted(f));
        CHECK(laneend::LoggedCode(f) == 4);
    }
    // only code 1, the latest (4 of 4 early ends of audit 162_)
    {
        Tally h;
        const Tally start = h;
        h.Report(1);
        CHECK(laneend::GameSaysDisrupted(Ride(start, h)));
        CHECK(laneend::LoggedCode(Ride(start, h)) == 1);
    }
    // other codes only during the ride: the old guess (nothing named)
    {
        Tally h;
        h.Report(1); // a disruption before this ride does not count
        const Tally start = h;
        h.Report(5);
        h.Report(4);
        const laneend::Facts f = Ride(start, h);
        CHECK(!laneend::GameSaysDisrupted(f));
        CHECK(laneend::LoggedCode(f) == 4);
    }
    // no result during the ride: the old guess, code -1 logged
    {
        Tally h;
        h.Report(1);
        const Tally start = h;
        const laneend::Facts f = Ride(start, h);
        CHECK(!laneend::GameSaysDisrupted(f));
        CHECK(laneend::LoggedCode(f) == -1);
    }
    // no listener (an older host, the symbol not found): the old guess, code -1 logged
    {
        laneend::Facts f; // both sequences kNoListener
        f.disruptedEnd = 3, f.codeEnd = 1;
        CHECK(!laneend::GameSaysDisrupted(f));
        CHECK(laneend::LoggedCode(f) == -1);
    }
}
