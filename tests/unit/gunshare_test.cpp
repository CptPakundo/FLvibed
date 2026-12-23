// Which gun shoots what (modules\autopilot\src\gunshare.h): the first target's claim, what a gun that cannot bear on it takes, and that no gun
// flips between two targets.
#include "../../modules/autopilot/src/gunshare.h"

#include "test.h"

using namespace gunshare;

constexpr float kDt = 1.0f / 60;

static u32 On(const Seats& s, u16 gun)
{
    const Seat* seat = s.Of(gun);
    return seat ? seat->on : ~0u;
}

// `seconds` of the same reading
static void Run(Seats& s, const Bearing* guns, int count, const u32* targets, int n, float seconds)
{
    for (float t = 0; t < seconds; t += kDt)
        Share(s, guns, count, targets, n, kDt);
}

void Test_gunshare()
{
    const u32 A = 100, B = 200, C = 300;
    const u32 abc[] = {A, B, C};
    // the first gets every gun that bears on it, whatever else it bears on; the rest the nearest other; one that bears on none stays
    {
        Seats s;
        const Bearing g[] = {{1, 1}, {2, 1 | 2 | 4}, {3, 2 | 4}, {4, 4}, {5, 0}};
        Run(s, g, 5, abc, 3, 1);
        CHECK(s.n == 5);
        CHECK(On(s, 1) == 0 && On(s, 2) == 0 && On(s, 3) == B && On(s, 4) == C && On(s, 5) == 0);
    }
    // no other: all on the first
    {
        Seats s;
        const Bearing g[] = {{1, 1}, {2, 0}};
        Run(s, g, 2, abc, 1, 1);
        CHECK(On(s, 1) == 0 && On(s, 2) == 0);
    }
    // the first at the edge of a turret's reach, there one reading and gone the next (5 a second): the gun never leaves it
    {
        Seats s;
        for (int i = 0; i < 50; ++i)
        {
            const Bearing g[] = {{1, i & 1 ? 3u : 2u}};
            Run(s, g, 1, abc, 2, 0.2f);
            CHECK(On(s, 1) == 0);
        }
        // ...nor the other, once it is on that
        const Bearing only[] = {{1, 2}};
        Run(s, only, 1, abc, 2, 1);
        CHECK(On(s, 1) == B);
        for (int i = 0; i < 50; ++i)
        {
            const Bearing g[] = {{1, i & 1 ? 2u : 3u}};
            Run(s, g, 1, abc, 2, 0.2f);
            CHECK(On(s, 1) == B);
        }
        // back on the first for good: it goes, after the settling time
        const Bearing back[] = {{1, 3}};
        Run(s, back, 1, abc, 2, kSettle * 0.5f);
        CHECK(On(s, 1) == B);
        Run(s, back, 1, abc, 2, kSettle);
        CHECK(On(s, 1) == 0);
    }
    // it keeps the other it shoots while it bears on it, whichever is nearer now
    {
        Seats s;
        const Bearing c[] = {{1, 4}}, bc[] = {{1, 2 | 4}};
        Run(s, c, 1, abc, 3, 1);
        CHECK(On(s, 1) == C);
        Run(s, bc, 1, abc, 3, 2);
        CHECK(On(s, 1) == C);
        const u32 acb[] = {A, C, B}; // (the places moved, not the gun)
        Run(s, bc, 1, acb, 3, 2);
        CHECK(On(s, 1) == C);
        // gone: the next at once
        const u32 ab[] = {A, B};
        const Bearing b[] = {{1, 2}};
        Share(s, b, 1, ab, 2, kDt);
        CHECK(On(s, 1) == B);
        Share(s, b, 1, ab, 1, kDt);
        CHECK(On(s, 1) == 0);
    }
    // a new first target asks nothing of the guns on the old one: their seat is "the first"
    {
        Seats s;
        const Bearing g[] = {{1, 1}};
        Run(s, g, 1, abc, 3, 1);
        const u32 ba[] = {B, A};
        Share(s, g, 1, ba, 2, kDt);
        CHECK(On(s, 1) == 0);
    }
    // the turret helper: the first is the player's aim; a gun is lent after the settling time and goes back the frame it can fire there
    {
        const u32 aim[] = {0, B};
        Seats s;
        const Bearing off[] = {{1, 2}, {2, 1 | 2}}, back[] = {{1, 1 | 2}, {2, 1 | 2}};
        Share(s, off, 2, aim, 2, kDt, true);
        CHECK(On(s, 1) == 0);
        for (float t = 0; t < 1; t += kDt)
            Share(s, off, 2, aim, 2, kDt, true);
        CHECK(On(s, 1) == B && On(s, 2) == 0);
        Share(s, back, 2, aim, 2, kDt, true);
        CHECK(On(s, 1) == 0);
    }
    // who attacks the player: one for kAttackerFor after its last sign, each new sign from the start again; no more than fit, the oldest out
    {
        Attackers a;
        a.Saw(0);
        CHECK(a.n == 0 && !a.Has(0) && !a.Has(A));
        a.Saw(A);
        a.Pass(kAttackerFor - 1);
        a.Saw(B);
        CHECK(a.Has(A) && a.Has(B));
        a.Pass(1.5f);
        CHECK(!a.Has(A) && a.Has(B));
        a.Saw(B), a.Saw(B);
        CHECK(a.n == 1);
        a.Pass(kAttackerFor - 0.1f);
        CHECK(a.Has(B));
        a.Pass(0.2f);
        CHECK(a.n == 0);
        a.Saw(1000);
        a.Pass(1);
        for (u32 id = 1; id <= Attackers::kMost; ++id)
            a.Saw(id);
        CHECK(a.n == Attackers::kMost && !a.Has(1000) && a.Has(1) && a.Has(Attackers::kMost));
    }
    // a gun gone (shot off) leaves no seat
    {
        Seats s;
        const Bearing g[] = {{1, 1}, {2, 1}};
        Run(s, g, 2, abc, 1, 0.1f);
        Share(s, g + 1, 1, abc, 1, kDt);
        CHECK(s.n == 1 && !s.Of(1) && s.Of(2));
    }
}
