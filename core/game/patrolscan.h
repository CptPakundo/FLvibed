// A patrol scans the player's cargo: what the client can know of it. The game has no such state there (the scan is a state machine
// of the server's, Content.dll PatrolGuides); it hears the patrol's radio lines to the player's ship alone (exe::Comm): the
// announcement (gcs_scan_announce_NN-), then "nothing found" or the order to drop cargo, whose box then stands
// (the interface's to say: h2_ask.h Demand). Only the navies and the police announce (the factions' scan_announce): an outlaw's scan
// that finds nothing is never told to the client, so nothing here can say it.
// Scanned: from the announcement to the patrol's next line about it, the patrol gone or out of its scan's reach, or a time limit
// (a closing line the game never played). Watch is the pure rule; the rest is its live part.
#pragma once
#include "common.h"

#include <string>

namespace patrolscan
{
constexpr float kReach = 2500.0f; // m: the server looks for a ship to scan within this
constexpr double kMostS = 60.0;   // (it closes in and scans well within it)

struct Watch
{
    u32 by = 0; // the patrol's ship, 0 none
    double since = 0;
    void Announce(u32 from, double t) { by = from, since = t; }
    void Close(u32 from) { by = from == by ? 0 : by; }
    // `dist` to the patrol's ship, m; under 0: it is gone. A clock gone back (a load) ends it
    bool On(double t, float dist)
    {
        if (by && (dist < 0 || dist > kReach || t < since || t - since > kMostS))
            by = 0;
        return by != 0;
    }
};

// Every frame, docked and loading too, on the game's thread: a line counts from the frame it comes in (hostcalls::Table::CommLinesSince).
// Another ship of the player's or none (a dock, a death), another system (a jump) or a game loaded (`loads` counts them) forgets the patrol
void Frame(u32 loads);
bool Scanned(); // as of this frame
// The verb `patrolscan`: who scans, the lines heard; with a ship's id and a line's name: as if that ship had said it to the player (TEST ONLY)
std::string Verb(u32 from, const std::string& line);
} // namespace patrolscan
