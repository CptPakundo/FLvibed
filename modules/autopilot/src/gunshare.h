// Which gun shoots what (docs\design\autopilot.md 8.5): the first target, the fight's or the player's order, gets every gun that bears on it;
// a gun that does not may shoot another hostile it bears on. Pure: which gun bears on what in, a seat per gun out
// (tests\unit\gunshare_test.cpp); the game's half is autopilot_guns.cpp.
#pragma once
#include "common.h"

namespace gunshare
{
constexpr int kGuns = 16, kTargets = 4; // targets[0] the first, then the others, the best first
constexpr float kSettle = 0.4f;         // s a better seat must stand before the gun takes it: no flipping at the edge of its reach

struct Bearing
{
    u16 gun = 0;
    unsigned bears = 0; // bit i: it can fire at and reach targets[i]
};

struct Seat
{
    u16 gun = 0;
    u32 on = 0;       // the other target it shoots, 0 the first
    u32 want = 0;     // where it would go...
    float stood = 0;  // ...for how long (s)
};

struct Seats
{
    int n = 0;
    Seat seat[kGuns];
    const Seat* Of(u16 gun) const
    {
        for (int i = 0; i < n; ++i)
            if (seat[i].gun == gun)
                return &seat[i];
        return nullptr;
    }
};

// Who attacks the player: an attacker stays one for kAttackerFor after its last sign, so a gun on it does not stop and start.
constexpr float kAttackerFor = 5; // s
struct Attackers
{
    static constexpr int kMost = 32;
    int n = 0;
    u32 id[kMost] = {};
    float left[kMost] = {};

    bool Has(u32 who) const { return std::find(id, id + n, who) != id + n; }
    void Saw(u32 who)
    {
        if (!who)
            return;
        int i = static_cast<int>(std::find(id, id + n, who) - id);
        if (i == n && n < kMost)
            ++n;
        else if (i == n) // (full: the one nearest its end makes room)
            i = static_cast<int>(std::min_element(left, left + n) - left);
        id[i] = who, left[i] = kAttackerFor;
    }
    void Pass(float dt)
    {
        int k = 0;
        for (int i = 0; i < n; ++i)
            if ((left[i] -= dt) > 0)
                id[k] = id[i], left[k++] = left[i];
        n = k;
    }
};

// The place of `id` among the others, 0 when it is none of them.
inline int PlaceOf(u32 id, const u32* targets, int n)
{
    for (int i = 1; id && i < n; ++i)
        if (targets[i] == id)
            return i;
    return 0;
}

// One gun's wish: the first while it bears on it; else the other it is on or going to, while it bears on that; else the best other it bears on.
// A gun that bears on none stays with the first.
inline u32 Wish(const Seat& s, unsigned bears, const u32* targets, int n)
{
    if (bears & 1)
        return 0;
    for (u32 id : {s.on, s.want})
        if (const int p = PlaceOf(id, targets, n); p && (bears & (1u << p)))
            return id;
    for (int i = 1; i < n; ++i)
        if (targets[i] && (bears & (1u << i)))
            return targets[i];
    return 0;
}

// A frame: every gun of `guns` has its seat after it. A gun moves once its wish has stood kSettle, at once when what it shoots is gone.
// `players`: the first is where the player aims (the turret helper): a gun that bears on it goes back at once.
inline void Share(Seats& seats, const Bearing* guns, int count, const u32* targets, int n, float dt, bool players = false)
{
    Seats next;
    for (int i = 0; i < count && next.n < kGuns; ++i)
    {
        const Seat* old = seats.Of(guns[i].gun);
        Seat s = old ? *old : Seat();
        s.gun = guns[i].gun;
        const u32 wish = Wish(s, guns[i].bears, targets, n);
        s.stood = wish == s.want ? s.stood + dt : 0.0f;
        s.want = wish;
        if (s.want == s.on)
            s.stood = 0;
        else if (s.stood >= kSettle || (s.on && !PlaceOf(s.on, targets, n)) || (players && (guns[i].bears & 1)))
            s.on = s.want, s.stood = 0;
        next.seat[next.n++] = s;
    }
    seats = next;
}
} // namespace gunshare
