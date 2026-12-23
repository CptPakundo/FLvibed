// The map's influence cells kept per system (modules\hud\src\mapcells_keep.h; GitHub 95): find, replace, the byte cap dropping the least recently
// used, the entry just put kept even over the cap, clear.
#include "../../modules/hud/src/mapcells_keep.h"

#include "test.h"

void Test_mapcells_keep()
{
    mapcells::Keep<int> k(100);
    CHECK(!k.Find(1));
    k.Put(1, 10, 40);
    k.Put(2, 20, 40);
    CHECK(k.Find(1) && *k.Find(1) == 10); // (1 is now the most recently used)
    CHECK(k.Count() == 2 && k.Bytes() == 80);
    k.Put(3, 30, 40); // over the cap: 2, the least recently used, goes
    CHECK(!k.Find(2) && k.Find(1) && k.Find(3));
    CHECK(k.Count() == 2 && k.Bytes() == 80);
    k.Put(3, 31, 50); // replaced in place: its bytes counted once
    CHECK(k.Find(3) && *k.Find(3) == 31 && k.Bytes() == 90 && k.Count() == 2);
    k.Put(4, 40, 150); // alone over the cap: every other goes, it stays
    CHECK(k.Count() == 1 && k.Find(4) && *k.Find(4) == 40 && k.Bytes() == 150);
    k.Clear();
    CHECK(k.Count() == 0 && k.Bytes() == 0 && !k.Find(4));

    // the background start (option B)
    mapcells::BackgroundIn in;
    in.inGame = true, in.playerSystem = 7, in.lastPlayerSystem = 0;
    CHECK(mapcells::BackgroundTarget(in) == 7); // a game load: the player's system
    in.lastPlayerSystem = 7, in.workSystem = 7, in.busy = true;
    CHECK(mapcells::BackgroundTarget(in) == 0); // already its work: never a second job
    in.busy = false;
    CHECK(mapcells::BackgroundTarget(in) == 0);
    in.workSystem = 9, in.busy = true; // the map's work for another system, the player not moved: it ends first
    CHECK(mapcells::BackgroundTarget(in) == 0);
    in.busy = false;
    CHECK(mapcells::BackgroundTarget(in) == 7); // ended: back to the player's
    in.playerSystem = 8, in.busy = true; // a jump while other work runs: the player's new system
    CHECK(mapcells::BackgroundTarget(in) == 8);
    in.mapAsked = true;
    CHECK(mapcells::BackgroundTarget(in) == 0); // the map open decides
    in.mapAsked = false, in.inGame = false;
    CHECK(mapcells::BackgroundTarget(in) == 0); // the menus
    in.inGame = true, in.playerSystem = 0;
    CHECK(mapcells::BackgroundTarget(in) == 0);
    const float ms[4] = {16, 17, 15, 40};
    const mapcells::FrameStats s = mapcells::StatsOf(ms, 4);
    CHECK(s.n == 4 && s.mean == 22 && s.max == 40);
    CHECK(mapcells::StatsOf(ms, 0).n == 0 && mapcells::StatsOf(ms, 0).mean == 0);
}
