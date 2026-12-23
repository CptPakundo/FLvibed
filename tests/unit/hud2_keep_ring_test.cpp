// The recorder's kept seconds (modules\hud\src\hud2_record.h KeepRing): a background game's ~200 frames a second keep the
// whole span asked; frames with no clock reading, before and between the ones with one, never empty the ring; the memory cap.
#include "../../modules/hud/src/hud2_record.h"

#include "test.h"

void Test_hud2_keep_ring()
{
    using hud2rec::KeepRing;
    const unsigned long long t0 = 8431203; // (a GetTickCount64 reading, as the verifier's clip)

    // 200 frames a second for 5 s, every frame clocked: the last 2 s kept (the 60-a-second cap kept 0.6 s)
    {
        KeepRing<int> r;
        r.Span(2);
        for (int k = 0; k < 1000; ++k)
            r.Add(true, t0 + 5ull * k, 0.005f, k);
        CHECK(r.Seconds() >= 1.99 && r.Seconds() <= 2.0);
        CHECK(r.Size() == 401 && r.Items().back().second == 999 && r.Items().front().second == 599);
    }
    // frames with no reading first (their stamps from 0), then clocked ones: placed back from the first reading, kept
    {
        KeepRing<int> r;
        r.Span(2);
        for (int k = 0; k < 50; ++k)
            r.Add(false, 0, 0.005f, k);
        CHECK(r.Size() == 50);
        for (int k = 50; k < 100; ++k)
            r.Add(true, t0 + 5ull * k, 0.005f, k);
        CHECK(r.Size() == 100 && r.Items().front().second == 0); // (none emptied by the first reading)
        CHECK(r.Items().front().first == t0 && r.Items()[49].first == t0 + 5 * 49);
        CHECK(r.Seconds() >= 0.49 && r.Seconds() <= 0.5);
        // then the span goes on by the readings: 2 s later the unclocked ones are gone as their time says
        for (int k = 100; k < 600; ++k)
            r.Add(true, t0 + 5ull * k, 0.005f, k);
        CHECK(r.Items().front().second == 199 && r.Seconds() <= 2.0);
    }
    // a frame with no reading between clocked ones: the last time plus its dt
    {
        KeepRing<int> r;
        r.Span(2);
        r.Add(true, t0, 0.005f, 0);
        r.Add(false, 0, 0.016f, 1);
        r.Add(true, t0 + 30, 0.014f, 2);
        CHECK(r.Size() == 3 && r.Items()[1].first == t0 + 16);
    }
    // a gap in the frames longer than the span: what came before is older than the span, it goes
    {
        KeepRing<int> r;
        r.Span(2);
        for (int k = 0; k < 10; ++k)
            r.Add(true, t0 + 5ull * k, 0.005f, k);
        r.Add(true, t0 + 3000, 0.25f, 10);
        CHECK(r.Size() == 1 && r.Items().front().second == 10);
    }
    // the memory cap: a second of the span holds at most kFramesPerSecond frames
    {
        KeepRing<int> r;
        r.Span(1);
        for (int k = 0; k < 1000; ++k)
            r.Add(true, t0 + k / 2, 0.0005f, k); // (2000 frames a second)
        CHECK(r.Size() == static_cast<size_t>(KeepRing<int>::kFramesPerSecond));
        r.Span(30);
        for (int k = 0; k < 8000; ++k)
            r.Add(true, t0 + 1000 + k / 4, 0.00025f, k); // (4000 a second: the cap in all)
        CHECK(r.Size() == KeepRing<int>::kMostFrames && r.Items().back().second == 7999);
    }
    // off: nothing kept, the ring emptied
    {
        KeepRing<int> r;
        r.Add(true, t0, 0.005f, 0);
        CHECK(r.Empty());
        r.Span(2);
        r.Add(false, 0, 0.005f, 0);
        r.Span(0);
        CHECK(r.Empty() && r.Span() == 0);
    }
}
