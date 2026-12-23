// The movie clock (pure; tests\unit\movie_clock_test.cpp): the movie lines run on the movie's own position, the DirectShow graph's
// IMediaSeeking::GetCurrentPosition read by moviescreen.cpp, so a slow decoder start, a stall or a pause no longer shifts every
// later line. Rules: a reported position is the clock; a position reported unchanged (a coarse player, Wine's, or a paused one)
// is carried on at wall rate for at most kHold, then held; no position (no graph, a failed query) = the wall-time timer the lines
// had before, carried on from the last value; the clock never goes back.
#pragma once

namespace movieclock
{
constexpr double kHold = 0.25; // seconds past an unchanged position (one subtitle timing step, DISPLAY_PLAN.md)

struct Clock
{
    double t = 0;        // the last value given (seconds of movie)
    double wall = 0;     // the wall time it was given at
    double pos = -1;     // the last position the graph reported (-1: none yet)
    double posWall = 0;  // the wall time that position was first reported
    bool fromGraph = false; // the last value came from the graph

    void Reset(double now) { *this = Clock(), wall = now; }

    // `now`: wall seconds; `ok`: the graph reported `position` (seconds) at `now`.
    double Next(double now, bool ok, double position)
    {
        double cand;
        if (ok)
        {
            if (position != pos)
                pos = position, posWall = now;
            const double since = now - posWall;
            cand = pos + (since < kHold ? since : kHold);
        }
        else
            cand = t + (now - wall);
        fromGraph = ok;
        if (cand > t)
            t = cand;
        wall = now;
        return t;
    }
};
} // namespace movieclock
