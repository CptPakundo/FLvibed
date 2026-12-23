// modules\hud\src\hud2_frame.h ChatHold (pure, mode tests U2 seam S3): the chat window's hold on an Away frame, against the
// expression modules\hud\src\hud2.cpp Update ran before the seam, written out here as Old. A difference is a change of
// behaviour, and so is a different call of the room's scene (it reads the game: asked only when the old code asked it).
#include "test.h"

#include "../../modules/hud/src/hud2_frame.h"

namespace
{
// hud2.cpp Update before the seam; `docking` / `cutscene`: the camera's two tests, `asked`: RoomScene's calls.
bool Old(bool feed, bool want, bool room, bool held, bool docking, bool cutscene, int& asked)
{
    auto RoomScene = [&] { ++asked; return room; };
    return feed || (want && RoomScene()) || (held && (docking || cutscene));
}
} // namespace

void Test_chat_hold()
{
    for (int bits = 0; bits < 64; ++bits)
    {
        const bool feed = bits & 1, want = bits & 2, room = bits & 4, held = bits & 8, docking = bits & 16, cutscene = bits & 32;
        int oldAsked = 0, newAsked = 0;
        const bool old = Old(feed, want, room, held, docking, cutscene, oldAsked);
        const bool now = hud2::ChatHold(feed, want, [&] { ++newAsked; return room; }, held, docking || cutscene);
        CHECK(now == old);
        CHECK(newAsked == oldAsked);
    }
    // a walk: the hold carried frame to frame as hud2.cpp carries g_cutsceneChat (a docking's tail in the base)
    unsigned x = 0x9E3779B9u;
    bool oldHeld = false, newHeld = false;
    for (int i = 0; i < 4096; ++i)
    {
        x ^= x << 13, x ^= x >> 17, x ^= x << 5;
        const bool feed = (x & 7) == 0, want = x & 8, room = (x & 0x30) == 0, cam = x & 0x40;
        int a = 0, b = 0;
        oldHeld = Old(feed, want, room, oldHeld, cam, false, a);
        newHeld = hud2::ChatHold(feed, want, [&] { ++b; return room; }, newHeld, cam);
        CHECK(newHeld == oldHeld);
        CHECK(a == b);
    }
    // the named cases: a cutscene's feed holds; a bar talk with HUD 2 wanted holds (issues 12, 92); the classic HUD never asks
    // the room; the docking's last shots keep a hold on, the base's camera 0 ends it
    int n = 0;
    CHECK(hud2::ChatHold(true, false, [&] { ++n; return false; }, false, false) && n == 0);
    CHECK(hud2::ChatHold(false, true, [&] { ++n; return true; }, false, false) && n == 1);
    CHECK(!hud2::ChatHold(false, false, [&] { ++n; return true; }, false, true) && n == 1);
    CHECK(hud2::ChatHold(false, true, [] { return false; }, true, true));
    CHECK(!hud2::ChatHold(false, true, [] { return false; }, true, false));
}
