// A patrol's scan of the player, from its radio lines: patrolscan.h.
#include "game/patrolscan.h"

#include "game/events.h"
#include "game/fl.h"
#include "game/flhash.h"
#include "game/gameclock.h"
#include "game/hostcalls.h"
#include "game/space.h"

#include <cmath>
#include <cstdio>

namespace patrolscan
{
static Watch g_watch;
static bool g_scanned = false;
static u32 g_heard = 0; // (the newest line looked at)

// what a line says of a scan: 1 it begins, -1 it ended, 0 neither
static int Says(u32 line)
{
    static constexpr const char* kKinds[] = {"announce", "nothingfound", "orderdrop", "comply", "refuse", "happy", "angry", "lootdestroyed"};
    static constexpr int kTakes = 3; // (counted 20 Dec 2026 in DATA\AUDIO\*.utf and voices_*.ini of 1.1, HD Edition 0.7.1 and 0.8: 01 to 03 of every kind in every voice)
    static u32 ids[sizeof kKinds / sizeof *kKinds][kTakes] = {};
    if (!ids[0][0])
        for (size_t k = 0; k < sizeof kKinds / sizeof *kKinds; ++k)
            for (int n = 0; n < kTakes; ++n)
            {
                char name[48];
                snprintf(name, sizeof name, "gcs_scan_%s_%02d-", kKinds[k], n + 1);
                ids[k][n] = flhash::CreateId(name);
            }
    for (size_t k = 0; k < sizeof kKinds / sizeof *kKinds; ++k)
        for (const u32 id : ids[k])
            if (id == line)
                return k ? -1 : 1;
    return 0;
}

static void Say(u32 from, u32 line, double now)
{
    const int says = Says(line);
    if (says > 0)
        g_watch.Announce(from, now);
    else if (says < 0)
        g_watch.Close(from);
}

static void Hear(u32 me, double now)
{
    if (!hostcalls::g.CommLinesSince)
        return;
    CommLine lines[64];
    int n = 0;
    g_heard = hostcalls::g.CommLinesSince(g_heard, lines, 64, &n);
    for (int i = 0; i < n; ++i)
        if (const CommLine& l = lines[i]; me && l.from && l.to == me)
            Say(l.from, l.line, now);
}

std::string Verb(u32 from, const std::string& line)
{
    if (from && !line.empty())
        Say(from, flhash::CreateId(line), gameclock::WorldSec());
    char b[160];
    snprintf(b, sizeof b, "patrolscan: scanned by %08X since %.2f s, %u radio lines heard, the ship %08X", g_watch.by, g_watch.since, g_heard, space::PlayerShipId());
    return b;
}

void Frame(u32 loads)
{
    static u32 wasShip = 0, wasSystem = 0, wasLoads = 0;
    const u32 ship = space::PlayerShipId(), system = fl::PlayerSystem();
    const double now = gameclock::WorldSec();
    if (ship != wasShip || system != wasSystem || loads != wasLoads)
        g_watch = Watch(), wasShip = ship, wasSystem = system, wasLoads = loads;
    Hear(ship, now);
    g_scanned = false;
    if (g_watch.by)
    {
        float me[3], at[3], dist = -1;
        if (ship && space::ObjectPos(ship, me) && space::ObjectPos(g_watch.by, at))
            dist = sqrtf((at[0] - me[0]) * (at[0] - me[0]) + (at[1] - me[1]) * (at[1] - me[1]) + (at[2] - me[2]) * (at[2] - me[2]));
        g_scanned = g_watch.On(now, dist);
    }
}

bool Scanned() { return g_scanned; }
} // namespace patrolscan
