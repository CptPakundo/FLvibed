// The game clock (core\game\gameclock.h): Advance / NowSec / NowMs64 / NowMs, what Advance ignores, the start past the
// callers' "0 = never" windows, and the u32 difference across the wrap (the GetTickCount idiom the callers keep); the
// world clock's AdvanceWorld / WorldSec (the step clamp, no clamp, what it ignores), the world frames and the NeuroNet
// pause's hold (WorldHeld: world time stands still, game time runs on; the autopilot's settle waits for world frames).
// What is said under a pause: the speech clock stands and goes on without a jump, the sounds stand and go on once each (game\pause_sound.h).
#include "game/gameclock.h"
#include "game/pause_sound.h"

#include "test.h"

namespace
{
void WhatIsSaid()
{
    using namespace pausesound;
    gameclock::Reset();
    CHECK_NEAR(gameclock::SpeechSec(100), 100, 0);
    gameclock::HoldSpeech(true, 100);
    gameclock::HoldSpeech(true, 107);
    CHECK_NEAR(gameclock::SpeechSec(110), 100, 0); // (a line 2 s old when the map opened is 2 s old when it closes)
    gameclock::HoldSpeech(false, 110);
    CHECK_NEAR(gameclock::SpeechSec(110), 100, 0);
    CHECK_NEAR(gameclock::SpeechSec(111.5), 101.5, 1e-9);
    gameclock::HoldSpeech(true, 112);
    gameclock::HoldSpeech(false, 115);
    CHECK_NEAR(gameclock::SpeechSec(116), 103, 1e-9);

    Hold h;
    CHECK(Step(h, false, false) == kNothing);
    CHECK(Step(h, true, false) == kPause && Step(h, true, false) == kNothing);
    CHECK(Step(h, false, false) == kResume && Step(h, false, false) == kNothing);
    // the game's own pause inside ours: its end sets every sound going, so ours stops them again
    CHECK(Step(h, true, false) == kPause && Step(h, true, true) == kNothing && Step(h, true, false) == kPause);
    // ours ends under the game's: they stand until the game's ends, which sets them going itself
    CHECK(Step(h, true, true) == kNothing && Step(h, false, true) == kNothing && Step(h, false, false) == kNothing);
    // the game's own pause alone is the game's
    CHECK(Step(h, false, true) == kNothing && Step(h, false, false) == kNothing);
}
} // namespace

void Test_gameclock()
{
    WhatIsSaid();
    // the start: one day, so a 0 stamp reads "long ago" against every window the callers use (the longest 30 min)
    gameclock::Reset();
    CHECK_NEAR(gameclock::NowSec(), gameclock::kStartSec, 0);
    CHECK(gameclock::NowMs64() == 86400000ull);
    CHECK(gameclock::NowMs() == 86400000u);
    CHECK(gameclock::NowMs64() - 0ull > 30ull * 60 * 1000);
    CHECK(gameclock::NowMs() != 0);

    // paused (0), negative, NaN and absurd dt add nothing
    gameclock::Advance(0);
    gameclock::Advance(-0.5);
    gameclock::Advance(std::nan(""));
    gameclock::Advance(7200);
    CHECK(gameclock::NowMs64() == 86400000ull);

    // exact steps: 4 x 0.25 s = 1 s
    for (int i = 0; i < 4; ++i)
        gameclock::Advance(0.25);
    CHECK(gameclock::NowMs64() == 86401000ull);
    CHECK_NEAR(gameclock::NowSec(), gameclock::kStartSec + 1.0, 0);

    // fixed dt 1/60 (the debug `fixeddt 60`): 60 frames = 1 s of game time, however fast they run; 10 min of frames
    // (36000) stays within a microsecond
    gameclock::Reset();
    const unsigned long long t0 = gameclock::NowMs64();
    for (int i = 0; i < 60; ++i)
        gameclock::Advance(1.0 / 60);
    CHECK_NEAR(gameclock::NowSec(), gameclock::kStartSec + 1.0, 1e-9);
    const unsigned long long d = gameclock::NowMs64() - t0;
    CHECK(d >= 999 && d <= 1000);
    for (int i = 0; i < 36000 - 60; ++i)
        gameclock::Advance(1.0 / 60);
    CHECK_NEAR(gameclock::NowSec(), gameclock::kStartSec + 600.0, 1e-6);

    // the callers' idioms: `stamp && now - stamp < window` and `now >= next`
    gameclock::Reset();
    const unsigned long long stamp = gameclock::NowMs64();
    gameclock::Advance(2.5);
    CHECK(stamp && gameclock::NowMs64() - stamp < 5000);
    gameclock::Advance(2.5);
    CHECK(!(gameclock::NowMs64() - stamp < 5000)); // 5000 ms on the dot: the window is over
    u32 next = gameclock::NowMs() + 1000;
    gameclock::Advance(0.5);
    CHECK(!(gameclock::NowMs() >= next));
    gameclock::Advance(0.5);
    CHECK(gameclock::NowMs() >= next);

    // u32 wrap (49.7 days of game time after the start): the unsigned difference stays right across it
    gameclock::Reset(4294966.5); // 2^32 ms - 796 ms (exact in binary)
    const u32 before = gameclock::NowMs();
    CHECK(before == 4294966500u);
    gameclock::Advance(1.0);
    const u32 after = gameclock::NowMs();
    CHECK(after == 204u); // wrapped
    CHECK(after < before);
    CHECK(static_cast<u32>(after - before) == 1000u);
    CHECK(gameclock::NowMs64() == 4294967500ull); // the 64-bit view does not wrap

    // the world clock: Reset puts it with the game clock; a step at most stepMax (single player's 0.0999 s clamp)
    const double kClamp = 0.0999;
    gameclock::Reset();
    CHECK_NEAR(gameclock::WorldSec(), gameclock::kStartSec, 0);
    // under the clamp (60 fps): the world keeps the game's time
    for (int i = 0; i < 60; ++i)
        gameclock::AdvanceWorld(1.0 / 60, kClamp);
    CHECK_NEAR(gameclock::WorldSec(), gameclock::kStartSec + 1.0, 1e-9);
    // over it (3 fps): each frame steps the world 0.0999 s, so 3 frames are 0.2997 s of world time
    gameclock::Reset();
    for (int i = 0; i < 3; ++i)
    {
        gameclock::Advance(1.0 / 3);
        gameclock::AdvanceWorld(1.0 / 3, kClamp);
    }
    CHECK_NEAR(gameclock::NowSec(), gameclock::kStartSec + 1.0, 1e-9);
    CHECK_NEAR(gameclock::WorldSec(), gameclock::kStartSec + 3 * kClamp, 1e-9);
    // exactly the clamp: one whole step
    gameclock::Reset();
    gameclock::AdvanceWorld(kClamp, kClamp);
    CHECK_NEAR(gameclock::WorldSec(), gameclock::kStartSec + kClamp, 1e-12);
    // no clamp (multiplayer, or the clamp unread): 0, negative, NaN = the frame's whole dt
    gameclock::Reset();
    gameclock::AdvanceWorld(0.5, 0);
    gameclock::AdvanceWorld(0.5, -1);
    gameclock::AdvanceWorld(0.5, std::nan(""));
    CHECK_NEAR(gameclock::WorldSec(), gameclock::kStartSec + 1.5, 1e-12);
    // what Advance ignores, AdvanceWorld ignores too (paused 0, negative, NaN, absurd), clamp or not
    gameclock::AdvanceWorld(0, kClamp);
    gameclock::AdvanceWorld(-0.5, kClamp);
    gameclock::AdvanceWorld(std::nan(""), kClamp);
    gameclock::AdvanceWorld(7200, kClamp);
    gameclock::AdvanceWorld(7200, 0);
    CHECK_NEAR(gameclock::WorldSec(), gameclock::kStartSec + 1.5, 1e-12);
    // the world clock never moves the game clock
    CHECK_NEAR(gameclock::NowSec(), gameclock::kStartSec, 0);

    // world frames: each frame the world was stepped; what AdvanceWorld ignores is no world frame
    gameclock::Reset();
    CHECK(gameclock::WorldFrames() == 0);
    for (int i = 0; i < 5; ++i)
        gameclock::AdvanceWorld(1.0 / 60, kClamp);
    gameclock::AdvanceWorld(0, kClamp);
    gameclock::AdvanceWorld(std::nan(""), kClamp);
    CHECK(gameclock::WorldFrames() == 5);

    // the NeuroNet pause (the world stands still kWorldPauseHoldMs of wall time after the HUD's last stamp, game time runs
    // on): no stamp = never held; held from the stamp to just before the hold's end; a 0 stamp still counts (wall 0)
    gameclock::Reset();
    CHECK(!gameclock::WorldHeld(0) && !gameclock::WorldHeld(123456));
    gameclock::NoteWorldPause(10000);
    CHECK(gameclock::WorldHeld(10000));
    CHECK(gameclock::WorldHeld(10000 + gameclock::kWorldPauseHoldMs - 1));
    CHECK(!gameclock::WorldHeld(10000 + gameclock::kWorldPauseHoldMs));
    gameclock::NoteWorldPause(0);
    CHECK(gameclock::WorldHeld(100));
    // across the u32 wrap
    gameclock::NoteWorldPause(0xFFFFFFF0u);
    CHECK(gameclock::WorldHeld(0x00000010u)); // 32 ms on
    CHECK(!gameclock::WorldHeld(0xFFFFFFF0u + gameclock::kWorldPauseHoldMs));

    // the autopilot's case (autopilot.cpp SubmitSettled, 4 Dec 2026): a goto submitted in the pause's tail waits until the
    // world has run 2 frames; frames counted in the tail ended it 15 ms in. At 60 fps (wall 16 ms a frame) the window's last
    // stamp at wall 1000, the submit right after: the world stands still through the frame at 1240, the frame at 1256 is
    // not counted either (the hold's end is not sure there), so the world's first two frames are 1272 and 1288
    gameclock::Reset();
    gameclock::NoteWorldPause(1000);
    const double world0 = gameclock::WorldSec(), game0 = gameclock::NowSec();
    const u32 submitAt = gameclock::WorldFrames();
    u32 wall = 1000, frames = 0, settledAtWall = 0;
    while (!settledAtWall && frames < 100)
    {
        wall += 16;
        ++frames;
        gameclock::Advance(1.0 / 60);
        gameclock::AdvanceWorld(1.0 / 60, kClamp, gameclock::WorldHeld(wall));
        if (gameclock::WorldFrames() - submitAt >= 2)
            settledAtWall = wall;
        if (wall < 1000 + gameclock::kWorldPauseHoldMs)
            CHECK_NEAR(gameclock::WorldSec(), world0, 0); // world time stands still under the pause
    }
    CHECK(settledAtWall == 1288);
    CHECK(frames == 18);
    CHECK_NEAR(gameclock::NowSec(), game0 + 18.0 / 60, 1e-9); // game time ran on all along
    CHECK_NEAR(gameclock::WorldSec(), world0 + 2.0 / 60, 1e-9);
    // in play (no pause) the same wait is 2 frames
    const u32 playAt = gameclock::WorldFrames();
    gameclock::AdvanceWorld(1.0 / 60, kClamp, false);
    CHECK(gameclock::WorldFrames() - playAt == 1);
    gameclock::AdvanceWorld(1.0 / 60, kClamp, false);
    CHECK(gameclock::WorldFrames() - playAt == 2);

    gameclock::Reset();
}
