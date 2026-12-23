// The silent engine's hold (core\host\engine_hold.h) and the watcher's two-run comparison (tools\bench\watch_agree.h): the
// two findings of E1's verifier (audit 332_), F1 a step ending at an arrival that came before its frames, F2 `--agree` calling a
// page's T7 intermittent, each planted as it happened.
#include "host/engine_hold.h"

#include "test.h"

#include "../../tools/bench/watch_agree.h"
#include "../../tools/bench/watch_blink.h"

// The watcher's blink rule (tools\bench\watch_blink.h), planted as the classic walk met it (audit 338_ part 2): the RADIATION
// alert 42 frames on, 42 off, nine times through the fight (trace frames 135-176, 219-260, ...).
void Test_watch_blink()
{
    using benchblink::IsBlink;
    using benchblink::Run;
    std::vector<Run> rad;
    for (size_t s = 135; s <= 807; s += 84)
        rad.push_back({s, s + 41});
    CHECK(IsBlink(rad));
    CHECK(IsBlink({{135, 176}, {219, 260}, {303, 344}}));             // three runs are enough
    CHECK(!IsBlink({{135, 176}, {219, 260}}));                       // two are not
    CHECK(IsBlink({{10, 19}, {41, 49}, {71, 81}}));                  // a frame of slack in the length and the period
    CHECK(!IsBlink({{10, 19}, {41, 49}, {75, 84}}));                 // a period off by more: no beat
    CHECK(!IsBlink({{10, 19}, {30, 59}, {60, 69}}));                 // a long run among short ones: a transient
    CHECK(!IsBlink({{10, 19}, {20, 29}, {30, 39}}));                 // no frame off between: one run cut up, not a beat
    CHECK(!IsBlink({}));
}

namespace
{
using enginehold::Hold;

// one frame timer run of the engine as engine.cpp makes it: arrive, rest while held with no step (the bench's commands come in
// `atRest`), then leave
bool Arrive(Hold& h)
{
    const bool rest = h.Arrive();
    if (rest)
        h.atRest = true;
    return rest;
}
} // namespace

void Test_engine_hold()
{
    // ---- F1: `engine hold` and the first step both land while the engine still runs unheld (the same frame): the arrival that
    // follows is no rest (a step is left), and the step ends only when its frame has ended
    {
        Hold h;
        Arrive(h), h.Leave(); // running unheld
        h.OnHold();
        CHECK(h.OnStep(1));
        CHECK(h.Target() == 1);
        CHECK(!h.Done(h.Target())); // (the old end test: the idle wake of any arrival)
        CHECK(!Arrive(h));          // no rest: the step runs
        h.Leave();
        CHECK(h.stepRunning && h.stepped == 0 && !h.Done(1));
        CHECK(Arrive(h));
        CHECK(h.stepped == 1 && h.Done(1));
    }
    // ---- F1 as E1's verifier saw it: the arrival at the hold sets the idle wake; a step of 30 sent after it is not ended by that
    // wake: at rest, but its target not reached and a step left
    {
        Hold h;
        Arrive(h), h.Leave();
        h.OnHold();
        CHECK(Arrive(h) && h.Done(0)); // the hold's own rest (the bench's Hold() returns here)
        CHECK(h.OnStep(30));
        const unsigned target = h.Target();
        CHECK(target == 30);
        CHECK(!h.Whole() && !h.Done(target)); // a state read now is not whole; the stale wake ends nothing
        int frames = 0;
        while (h.Resting() == false && frames < 100)
        {
            h.Leave();
            ++frames;
            if (Arrive(h))
                break;
        }
        CHECK(frames == 30);
        CHECK(h.stepped == 30 && h.Done(target));
    }
    // ---- a step asked while a stepped frame runs counts that frame: the target is every frame begun or asked
    {
        Hold h;
        h.OnHold();
        Arrive(h);
        h.OnStep(1);
        h.Leave(); // the step's frame runs
        CHECK(h.stepRunning && h.Target() == 1);
        CHECK(h.OnStep(2)); // (an impatient bench)
        CHECK(h.Target() == 3);
        int n = 0;
        while (!Arrive(h) && n < 10)
            h.Leave(), ++n;
        CHECK(h.stepped == 3 && h.Done(3));
    }
    // ---- refusals, `run`, and a long walk's counts
    {
        Hold h;
        CHECK(!h.OnStep(1)); // not held
        h.OnHold();
        CHECK(!h.OnStep(0) && !h.OnStep(100001) && h.steps == 0);
        Arrive(h);
        h.OnRun(); // let go at rest: frames run unheld, nothing counts as stepped
        CHECK(!h.Resting());
        h.Leave();
        for (int i = 0; i < 5; ++i)
        {
            CHECK(!Arrive(h));
            h.Leave();
        }
        CHECK(h.stepped == 0 && !h.Whole());
        h.OnHold();
        CHECK(Arrive(h));
        unsigned asked = 0;
        for (int i = 1; i <= 600; ++i)
        {
            h.OnStep(i % 7 + 1);
            asked += i % 7 + 1;
            const unsigned target = h.Target();
            while (!h.Done(target))
            {
                h.Leave();
                Arrive(h);
            }
        }
        CHECK(h.stepped == asked);
        CHECK(h.frames == asked + 7); // the frames before the hold (1 + 5 unheld + 1 to the rest) are no steps
    }
}

void Test_watch_agree()
{
    const std::string head = "transition\trule\tcontrol\tframes\tpicture\n";
    // ---- F2: run A's page T7 at the repair open, run B's at the commodity open (as E1's main runs against B1's): two differences
    {
        const std::string a = head + "open_repair\tT7\t(text boxes)\t1\t2009\nopen_ships\tT7\t(text boxes)\t4\t2496\n";
        const std::string b = head + "open_commodity\tT7\t(text boxes)\t1\t1152\nopen_ships\tT7\t(text boxes)\t3\t2490\n";
        const benchagree::Result r = benchagree::Compare(a, b);
        CHECK(!r.Agree());
        CHECK(r.onlyA.size() == 1 && r.onlyA[0] == "open_repair\tT7\t(text boxes)");
        CHECK(r.onlyB.size() == 1 && r.onlyB[0] == "open_commodity\tT7\t(text boxes)");
        CHECK(r.interA.empty() && r.interB.empty());
    }
    // ---- the hover help's one ToolTip frame after one close or the next: intermittent, the runs agree
    {
        const std::string a = head + "close_USER_NAV_MAP\tT1+T2\tToolTip\t1\t270\r\nopen_ships\tT7\t(text boxes)\t4\t2496\r\n";
        const std::string b = head + "close_USER_INVENTORY\tT1+T2\tToolTip\t1\t431\nopen_ships\tT7\t(text boxes)\t4\t2500\n";
        const benchagree::Result r = benchagree::Compare(a, b);
        CHECK(r.Agree());
        CHECK(r.interA.size() == 1 && r.interB.size() == 1 && r.keysA == 2 && r.keysB == 2);
    }
    // ---- a named control only one run finds at all is a difference; a finding's frames and picture are not its key
    {
        const std::string a = head + "open_jobs\tT1\tNN_MissionVendor/MissionVendorMissionFullText\t1\t2915\n";
        const benchagree::Result r = benchagree::Compare(a, head);
        CHECK(!r.Agree() && r.onlyA.size() == 1 && r.interA.empty());
        const std::string a2 = head + "open_jobs\tT1\tNN_MissionVendor/MissionVendorMissionFullText\t2\t2917\n";
        CHECK(benchagree::Compare(a, a2).Agree());
    }
}
