// core\game\movie_clock.h (pure): the movie lines' clock from the graph's position, the wall timer only without one.
#include "test.h"

#include "../../core/game/movie_clock.h"

void Test_movie_clock()
{
    using movieclock::Clock;
    // no graph at all: today's timer, seconds since Begin
    {
        Clock c;
        c.Reset(100.0);
        CHECK_NEAR(c.Next(100.5, false, 0), 0.5, 1e-9);
        CHECK_NEAR(c.Next(103.0, false, 0), 3.0, 1e-9);
        CHECK(!c.fromGraph);
    }
    // a slow decoder start: the graph reports 0 for 1.5 s, then plays; the clock waits at most kHold, then follows the movie
    {
        Clock c;
        c.Reset(0.0);
        CHECK_NEAR(c.Next(0.1, true, 0.0), 0.0, 1e-9);
        CHECK_NEAR(c.Next(1.5, true, 0.0), movieclock::kHold, 1e-9);
        CHECK_NEAR(c.Next(2.0, true, 0.2), movieclock::kHold, 1e-9); // never back: holds until the movie passes it
        CHECK_NEAR(c.Next(2.5, true, 0.7), 0.7, 1e-9);
        CHECK_NEAR(c.Next(4.5, true, 2.7), 2.7, 1e-9); // the timer would say 4.5
        CHECK(c.fromGraph);
    }
    // a coarse player (a new position once a second): carried on between reports, never past kHold, never back
    {
        Clock c;
        c.Reset(0.0);
        CHECK_NEAR(c.Next(1.0, true, 1.0), 1.0, 1e-9);
        CHECK_NEAR(c.Next(1.1, true, 1.0), 1.1, 1e-9);
        CHECK_NEAR(c.Next(1.9, true, 1.0), 1.0 + movieclock::kHold, 1e-9);
        CHECK_NEAR(c.Next(2.0, true, 2.0), 2.0, 1e-9);
    }
    // a pause (position unchanged for 5 s): the lines wait with the movie
    {
        Clock c;
        c.Reset(0.0);
        c.Next(10.0, true, 10.0);
        CHECK_NEAR(c.Next(15.0, true, 10.0), 10.0 + movieclock::kHold, 1e-9);
        CHECK_NEAR(c.Next(15.1, true, 10.1), 10.0 + movieclock::kHold, 1e-9);
    }
    // the query fails midway: the timer carries on from the last value, and the graph takes over again without a step back
    {
        Clock c;
        c.Reset(0.0);
        c.Next(5.0, true, 4.0);
        CHECK_NEAR(c.Next(6.0, false, 0), 5.0, 1e-9);
        CHECK(!c.fromGraph);
        CHECK_NEAR(c.Next(6.5, true, 4.8), 5.0, 1e-9); // the graph is behind the carried timer: hold, never back
        CHECK_NEAR(c.Next(7.0, true, 5.6), 5.6, 1e-9);
    }
}
