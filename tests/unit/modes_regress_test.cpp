// The mode model's named regressions (mode tests U3, audit 157B): each closed mode-class bug as a short event sequence through
// tests\unit\modes\chain.h (FLvibed's real pure rules), with every invariant checked on every frame and the bug's own outcome
// asserted at its moment. Where a bug is not a mode transition, or needs the game, it is named at the end with where it is held.
#include "test.h"

#include "modes/chain.h"

namespace
{
using modes::Ev;
using gamemode::Mode;

struct Seq
{
    const char* name;
    modes::World w;
    modes::Chain c;
    explicit Seq(const char* n) : name(n) {}
    void Do(Ev e, int a = 16)
    {
        modes::Run(w, c, modes::Event{e, a});
        if (!c.bad.empty())
        {
            fprintf(stderr, "modes_regress %s: %s\n", name, c.bad.c_str());
            c.bad.clear(); // (one report per break)
            ++g_test.failures;
        }
        ++g_test.checks;
    }
    void Frames(int n, int ms = 16)
    {
        for (int i = 0; i < n; ++i)
            Do(Ev::Tick, ms);
    }
    void InSpace() { Do(Ev::LoadGame, 0), Frames(6, 250); } // a save in space; the load's second over
    void Docked() { Do(Ev::LoadGame, 1), Frames(6, 250); } // a save on a base
};
} // namespace

void Test_modes_regress()
{
    // Issue 12: a docking enters the base ~2 s before its camera ends; the chat window stays held over those last shots.
    {
        Seq s("issue 12 docking tail");
        s.InSpace();
        CHECK(s.c.mode == Mode::Space && s.c.entered);
        s.Do(Ev::Dock), s.Frames(3);
        CHECK(s.c.mode == Mode::Cutscene && s.c.chatHeld);
        s.Do(Ev::Dock), s.Frames(3); // on the base, the docking camera still up
        CHECK(s.c.mode == Mode::Docked && s.c.chatHeld);
        s.Do(Ev::CamEnd), s.Frames(1);
        CHECK(s.c.chatHeld); // (the base itself holds it since audit 308_ A5)
    }
    // Issue 92: a room's scene holds the chat window too (HUD 2 wanted); after it the base holds it (audit 308_ A5).
    {
        Seq s("issue 92 room scene");
        s.Docked();
        s.Do(Ev::RoomTalk), s.Frames(1);
        CHECK(s.c.chatHeld);
        s.Do(Ev::RoomTalk), s.Frames(1);
        CHECK(s.c.chatHeld);
        s.Do(Ev::Style, 0), s.Do(Ev::RoomTalk), s.Frames(1); // classic: the game's chat as it was
        CHECK(!s.c.chatHeld);
    }
    // Issue 89: a page over the flight hides the comm window.
    {
        Seq s("issue 89 comm under a page");
        s.InSpace();
        CHECK(s.c.commKept);
        s.Do(Ev::Options);
        CHECK(!s.c.commKept);
        s.Do(Ev::Options);
        CHECK(s.c.commKept);
    }
    // Issue 79: INVENTORY mounts and unmounts only on a base (its filters ALL, weapons, equipment).
    {
        Seq s("issue 79 mount in flight");
        s.InSpace();
        s.Do(Ev::OpenNN, 2);
        CHECK(s.w.nnCmd == nntabs::kCmdInventory && !s.c.canMount);
        s.Docked();
        s.Do(Ev::OpenNN, 2);
        CHECK(s.c.canMount);
        s.Do(Ev::InvFilter, 1);
        CHECK(!s.c.canMount);
    }
    // Issue 70: a game load (from space into space, the HUD never leaving the flight) never shows the loaded balance as a payout;
    // a true payout still shows.
    {
        Seq s("issue 70 load is no payout");
        s.InSpace();
        s.Do(Ev::Reward, 3), s.Frames(1);
        CHECK(s.c.payout == 0 || s.c.payout == 2000);
        long long shown = 0;
        s.Do(Ev::LoadGame, 96); // a rich save (960 000), into space
        for (int i = 0; i < 8; ++i)
            s.Do(Ev::Tick, 250), shown += s.c.payout;
        CHECK(shown == 0);
        s.Do(Ev::Reward, 0); // (paid and read in its own frame)
        shown = s.c.payout;
        for (int i = 0; i < 3; ++i)
            s.Do(Ev::Tick, 16), shown += s.c.payout;
        CHECK(shown == 500);
    }
    // Issue 62 (0d43256b): the game's arrow over a NeuroNet window opened in flight on the pad, in the debounce's frames too.
    {
        Seq s("issue 62 arrow on page open");
        s.InSpace();
        s.Do(Ev::PadPress, 1), s.Do(Ev::PadRelease, 1);
        CHECK(s.c.padActive);
        s.Do(Ev::OpenNN, 1);
        CHECK(s.c.mode == Mode::Space && s.c.arrowHidden); // (the mode still Space: no Update decided yet)
        s.Frames(3);
        CHECK(s.c.mode == Mode::SpaceUi && s.c.arrowHidden);
    }
    // Held commands are released on every mode change (coreframe.cpp ReleaseAll): a pad button held into a docking holds nothing after.
    {
        Seq s("held release on a mode change");
        s.InSpace();
        s.Do(Ev::PadPress, 0);
        CHECK(s.c.held != 0);
        s.Do(Ev::Dock), s.Frames(3);
        CHECK(s.c.mode == Mode::Cutscene && s.c.held == 0);
        s.Do(Ev::CamEnd), s.Frames(3); // (the camera ends in space: the docking was cut short)
        CHECK(s.c.mode == Mode::Space && s.c.held == 0); // still down, but no new press
    }
    // The debounce: a window's flicker of 1-2 frames is never a mode, and the cargo demand's box (the arrow, flight by FlightViewOnly)
    // stays flight; its pad prompt is modal.
    {
        Seq s("debounce flicker and cargo demand");
        s.InSpace();
        s.Do(Ev::PadPress, 2), s.Do(Ev::PadRelease, 2);
        s.Do(Ev::OpenNN, 0), s.Do(Ev::CloseNN);
        s.Frames(4);
        CHECK(s.c.mode == Mode::Space);
        s.Do(Ev::CargoDemand), s.Frames(4);
        CHECK(s.c.mode == Mode::Space && s.c.detected == Mode::Space);
        s.Do(Ev::CargoDemand), s.Frames(1);
        CHECK(s.c.mode == Mode::Space);
    }
    // Idea 3 of 164_ bundle 3: a sleep of 8 h mid-flight, a pad lost and back, a device reset, focus lost.
    {
        Seq s("sleep, pad lost, device reset");
        s.InSpace();
        s.Do(Ev::PadPress, 0);
        s.Do(Ev::Sleep, 12), s.Frames(2); // 5 s * 2^12 > 8 h: capped
        CHECK(s.c.mode == Mode::Space && !doorrules::Loading(s.c.loadAt, static_cast<unsigned long>(s.w.tick)));
        s.Do(Ev::PadLost);
        CHECK(s.c.held == 0 && s.c.padActive); // nothing held; the form stays the pad's (no new input took it)
        s.Do(Ev::PadBack), s.Frames(1);
        CHECK(s.c.padActive);
        s.Do(Ev::DeviceReset, 2), s.Frames(2);
        s.Do(Ev::FocusLost), s.Frames(2), s.Do(Ev::FocusBack), s.Frames(2);
        CHECK(s.c.mode == Mode::Space);
    }
    // A load across the tick counter's wrap: the door still sees the load end a second after its last frame.
    {
        Seq s("load across the tick wrap");
        s.w.tick = 0xFFFFFFFFull - 100;
        s.Do(Ev::LoadGame, 0);
        CHECK(!s.c.entered); // (inside the load's second: no enter)
        s.Frames(6, 250);
        CHECK(s.c.entered);
    }
    // hud_style 0 written mid-load (the door's `huddoor loadstyle` aid): the game's screen to the load's end, classic after.
    {
        Seq s("style change mid-load");
        s.InSpace();
        CHECK(s.c.entered);
        s.Do(Ev::LoadGame, 2); // flips 2 -> 0 at the 3rd load frame
        CHECK(!s.c.entered && s.w.hudStyle == 0);
        s.Do(Ev::LoadGame, 2); // flips 0 -> 2 at the 3rd frame: refused for that load (I2 checks every frame)
        s.Frames(6, 250);
        CHECK(s.c.entered);
    }
    // A bumper's tab pick outlived its NeuroNet window (163_ U3 finding, audit 182_): nntabs::Press sent it once the 0.45 s settle ran
    // out, whatever had closed the window meanwhile; in multiplayer a CHAT or GROUP pick reached single player. A pick belongs to its window.
    {
        Seq s("bumper pick outlives its window");
        s.InSpace();
        s.Do(Ev::OpenNN, 0), s.Frames(2); // LOG
        s.Do(Ev::Bumper, 1), s.Frames(10); // MAP picked, inside the settle
        CHECK(s.c.press.Held());
        s.Do(Ev::CloseNN), s.Frames(60); // closed by the game (a key, a dock): nothing sent after (I4 every frame)
        CHECK(!s.c.press.Held() && !s.w.nnOpen);
        s.Docked();
        s.Do(Ev::OpenNN, 0), s.Do(Ev::Bumper, 1), s.Frames(5);
        s.Do(Ev::Launch), s.Frames(60); // the launch closes the window
        CHECK(!s.c.press.Held() && !s.w.nnOpen);
        s.Do(Ev::Mp, 1), s.Frames(6, 250); // multiplayer: joined onto a base
        s.Do(Ev::OpenNN, 6), s.Do(Ev::Bumper, 0), s.Frames(5); // GROUP, CHAT picked
        CHECK(s.c.press.cmd == nntabs::kCmdChat);
        s.Do(Ev::Mp, 0), s.Frames(60); // left to the menu: CHAT never sent into single player
        CHECK(!s.c.press.Held() && !s.w.mp);
        s.Docked();
        s.Do(Ev::OpenNN, 0), s.Do(Ev::Bumper, 1), s.Frames(40); // a pick in a window that stays still opens its tab
        CHECK(s.w.nnOpen && s.w.nnCmd == nntabs::kCmdMap);
    }
    // Not placed in this model (each named where it is held; 157B "unplaced", 157b archaeology):
    //  #36 dealers' right stick: a page rule, tests\unit\dealer_rules_test.cpp (issue 36 block);
    //  #41 / #45 the ship dealer's wheel, the job and news boards on a pad: page input, game only (pad_page_moves net);
    //  #43: no commit names it (git log, 17 Nov 2026): game only until its fix is found;
    //  #73 STATUS Total Time while the page is open: a page's clock (ac70203d), not a mode rule;
    //  109 2d / group 1, the job row once, the room name card: HUD 2 draw state below StepStart, game only (classic, hud_modules nets);
    //  options page rebuild (9c15e876): in the chain (optrules::Rebuild, I4 "stale settings") on every walk frame.
}
