// core\game\countdown.h: the shown time left runs down with the clock, follows the model, never rises within one plan,
// starts afresh on a new plan, and takes a model that stays well above it for a second as a new plan.
#include "test.h"

#include "game/countdown.h"

#include <string>

void Test_countdown()
{
    eta::Countdown c;
    CHECK(c.Update(1, -1, 0) < 0); // unknown: nothing
    CHECK_NEAR(c.Update(1, 30, 0), 30, 1e-4); // a new plan: the model's value
    // an exact model: the countdown runs with the clock
    double t = 0;
    for (int i = 0; i < 50; ++i)
        t += 0.1, c.Update(1, static_cast<float>(30 - t), t);
    CHECK_NEAR(c.shown, 25, 0.01);
    // a noisy model a little above: never up within the plan
    float last = c.shown;
    for (int i = 0; i < 5; ++i)
    {
        t += 0.1;
        const float shown = c.Update(1, static_cast<float>(30 - t) + 1.5f, t);
        CHECK(shown <= last + 1e-4f);
        last = shown;
    }
    // a model below: followed within about a second
    for (int i = 0; i < 10; ++i)
        t += 0.1, c.Update(1, static_cast<float>(30 - t) - 3, t);
    CHECK_NEAR(c.shown, static_cast<float>(30 - t) - 3, 0.5);
    // the ship stopped: the model well above for a second = a new plan
    const float stopped = c.shown + 20;
    for (int i = 0; i < 9; ++i)
        t += 0.1, c.Update(1, stopped, t);
    CHECK(c.shown < stopped - 10);
    t += 0.2, c.Update(1, stopped, t);
    CHECK_NEAR(c.shown, stopped, 1e-4);
    // a new target: afresh; at the end never below 0
    CHECK_NEAR(c.Update(2, 4, t), 4, 1e-4);
    for (int i = 0; i < 60; ++i)
        t += 0.1, c.Update(2, 0, t);
    CHECK(c.shown == 0);
    // a gap of more than a second (the HUD paused): afresh
    t += 5;
    CHECK_NEAR(c.Update(2, 9, t), 9, 1e-4);

    // QUEUED (the owner's word, 28 Nov 2026): only while a dock / a gate's approach waits in the queue
    // (hudinfo::Docking state 2), never requested (1), granted (3), in the sequence (4), on a goto (1), a ride (4) or a jump
    CHECK(eta::QueuedWords(2, 2) && std::wstring(eta::QueuedWords(2, 2)) == L"QUEUED");
    CHECK(eta::QueuedWords(5, 2) != nullptr);
    for (int s : {0, 1, 3, 4})
        CHECK(!eta::QueuedWords(2, s) && !eta::QueuedWords(5, s));
    for (int k : {0, 1, 3, 4, 6})
        CHECK(!eta::QueuedWords(k, 2));
    // the wait known (GitHub 96, the owner's word "Yes, build it", 28 Nov 2026: a countdown when the bay's holder is a
    // normal NPC flying in): no words; the wait and our own leg as one model, unknown when either is
    CHECK(!eta::QueuedWords(2, 2, true) && !eta::QueuedWords(5, 2, true) && eta::QueuedWords(2, 2, false));
    CHECK_NEAR(eta::QueuedLeft(4.5f, 6.25f), 10.75f, 1e-5);
    CHECK(eta::QueuedLeft(-1, 6) < 0 && eta::QueuedLeft(4, -1) < 0);
    // one countdown through the grant: counting the wait down, the model falls by the clock; at the grant the wait is 0
    // and our own leg alone is what is left - no step
    {
        eta::Countdown g;
        float shown = 0;
        for (double u = 200; u < 205.95; u += 0.05)
            shown = g.Update(9, eta::QueuedLeft(4, static_cast<float>(6 - (u - 200))), u);
        CHECK_NEAR(shown, 4.05, 0.06);
        CHECK_NEAR(g.Update(9, 4, 206.0), 4.0, 0.06); // the grant: our leg alone
    }
    // the countdown dropped through the queue (HUD 2 feeds -1) starts afresh after it, above where it stood
    eta::Countdown q;
    q.Update(7, 12, 100);
    for (double u = 100.1; u < 120; u += 0.1)
        q.Update(7, -1, u); // queued 20 s
    CHECK_NEAR(q.Update(7, 11, 120), 11, 1e-4);
    // at 3 fps single player steps the world 0.0999 s a frame (gameclock.h), and the models (a distance over a world
    // speed, the lane law) fall by that: on the world clock (HUD 2 feeds flclock::WorldSec, clock audit C3) the countdown
    // is the model; on the frame's 1/3 s it ran ahead and the follow (kFollow) held it ~0.12 s under the model
    {
        eta::Countdown w, f;
        double world = 300, wall = 300;
        float model = 40, sw = 0, sf = 0;
        w.Update(5, model, world), f.Update(5, model, wall);
        for (int i = 0; i < 10; ++i)
        {
            world += 0.0999, wall += 1.0 / 3, model -= 0.0999f;
            sw = w.Update(5, model, world), sf = f.Update(5, model, wall);
        }
        CHECK_NEAR(sw, model, 1e-3);
        CHECK(sf < model - 0.08f && sf > model - 0.2f);
    }
}
