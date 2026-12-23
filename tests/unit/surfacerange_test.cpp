// core\game\surfacerange.h: the game's target label rule (Freelancer.exe 0x4EEF50: the centre-of-mass distance less the
// physical radius, never under 0; no radius = the centre distance), the closing speed of that range from the two velocities,
// the 3 s trend, the frame's lookup by id, and every bad input reading as no value (fails closed).
#include "test.h"

#include "game/surfacerange.h"

#include <algorithm>
#include <limits>
#include <string>

void Test_surfacerange()
{
    using surfacerange::Range;
    float s = -1;
    // the label: distance less radius; inside the sphere 0; no radius (0, negative, NaN) = the centre distance
    CHECK(surfacerange::Surface(312.7f, 205, s) && s == 312.7f - 205);
    CHECK(surfacerange::Surface(150, 205, s) && s == 0);
    CHECK(surfacerange::Surface(205, 205, s) && s == 0);
    CHECK(surfacerange::Surface(80, 0, s) && s == 80);
    CHECK(surfacerange::Surface(80, -3, s) && s == 80);
    CHECK(surfacerange::Surface(80, std::numeric_limits<float>::quiet_NaN(), s) && s == 80);
    s = -1;
    CHECK(!surfacerange::Surface(std::numeric_limits<float>::quiet_NaN(), 10, s) && s == -1);
    CHECK(!surfacerange::Surface(std::numeric_limits<float>::infinity(), 10, s) && s == -1);
    CHECK(!surfacerange::Surface(-1, 10, s) && s == -1);

    // one object: 500 m ahead (3-4-5 in x and y), radius 14.6 (a fighter's), we close at 100 m/s along the line of sight
    const float me[3] = {1000, 2000, -50}, com[3] = {1300, 2400, -50};
    const float meVel[3] = {60, 80, 0}, still[3] = {0, 0, 0};
    const Range r = surfacerange::From(7, me, com, 14.6f, true, meVel, still);
    CHECK(r.ok && r.id == 7 && r.closingOk);
    CHECK_NEAR(r.centre, 500, 1e-3);
    CHECK_NEAR(r.surface, 500 - 14.6f, 1e-3);
    CHECK_NEAR(r.radius, 14.6f, 1e-6);
    CHECK_NEAR(r.closing, 100, 1e-3);
    CHECK_NEAR(surfacerange::Trend(r), 500 - 14.6f - 300, 1e-3); // (where it stands in 3 s: past the line is the view's to clamp)
    // a docking ring's sphere (205 m) with the ship inside it: 0, still closing
    const float inside[3] = {1100, 2000, -50};
    const Range ring = surfacerange::From(8, me, inside, 205, true, meVel, still);
    CHECK(ring.ok && ring.surface == 0 && ring.closingOk && ring.closing > 0);
    // no velocities read: the range stands, the closing speed unread, the trend is the range
    const Range noVel = surfacerange::From(9, me, com, 14.6f, false, meVel, still);
    CHECK(noVel.ok && !noVel.closingOk && noVel.closing == 0 && surfacerange::Trend(noVel) == noVel.surface);
    // a velocity that is no number: the closing speed unread, the range read
    const float bad[3] = {std::numeric_limits<float>::quiet_NaN(), 0, 0};
    const Range badVel = surfacerange::From(10, me, com, 14.6f, true, meVel, bad);
    CHECK(badVel.ok && !badVel.closingOk && badVel.closing == 0);
    // at the very centre: the range 0 (inside), the closing speed unread (no line of sight)
    const Range centre = surfacerange::From(11, me, me, 14.6f, true, meVel, still);
    CHECK(centre.ok && centre.surface == 0 && !centre.closingOk);
    // a position that is no number: nothing read
    const Range badPos = surfacerange::From(12, me, bad, 14.6f, true, meVel, still);
    CHECK(!badPos.ok && badPos.id == 12 && badPos.surface == 0);

    // the frame's lookup: by id, an unread entry is none, id 0 is none
    const std::vector<Range> all = {r, badPos, ring};
    CHECK(surfacerange::Find(all, 7) == &all[0] && surfacerange::Find(all, 8) == &all[2]);
    CHECK(!surfacerange::Find(all, 12) && !surfacerange::Find(all, 99) && !surfacerange::Find(all, 0));

    // one frame's table into the places that print it (hud2_data.cpp Ranges: the list's rows and HUD 2's own marks), each by
    // its object: a mark and a row of one object print the one number, whatever their order or the frame they were made in
    {
        struct Row
        {
            uint32_t id;
            std::string dist;
        };
        auto text = [](const Range* x) { return x ? std::to_string(static_cast<int>(x->surface)) : std::string(); };
        Row rows[4] = {{7, "old"}, {8, "old"}, {12, "old"}, {99, "old"}}; // (read, read, unread, not in the table)
        surfacerange::Retext(all, rows, 4, [&](int i) { return rows[i].id; }, text);
        CHECK(rows[0].dist == text(&all[0]) && rows[1].dist == "0" && rows[2].dist.empty() && rows[3].dist.empty());
        const uint32_t markIds[2] = {8, 7}; // (the marks: the model keeps no id, Fast keeps them beside it)
        Row marks[2] = {{0, "stale"}, {0, "stale"}};
        surfacerange::Retext(all, marks, 2, [&](int i) { return markIds[i]; }, text);
        CHECK(marks[0].dist == rows[1].dist && marks[1].dist == rows[0].dist && marks[1].dist == "485");
        Row none[1] = {{0, "stale"}};
        surfacerange::Retext(all, none, 1, [](int) { return 0u; }, text); // (id 0: no object, no number)
        CHECK(none[0].dist.empty());
    }
}
