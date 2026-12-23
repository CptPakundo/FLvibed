// core\game\input_rules.h (pure): each rule against the expression the frame used, written out here, over every case. A
// difference is a change of behaviour. The call sites are not seen from here: the legs and tests\game\input_owner.ps1 cover those.
#include "test.h"

#include <algorithm>
#include <cmath>

#include "../../core/game/input_rules.h"

using namespace inputrules;

static bool PastCancel(float lx, float ly, float rx, float ry, bool rightFlies, float cancel)
{
    const float stick = std::max(rightFlies ? sqrtf(rx * rx + ry * ry) : 0.0f, sqrtf(lx * lx + ly * ly));
    return cancel > 0 && stick > cancel;
}

// Who owns what: the whole table, a row per role and server word.
static void OwnersTable()
{
    struct Row
    {
        Role role;
        bool mayShoot;         // asked
        bool steers, guns, cm; // the answer
        RightStick right, rightTurret; // the right stick outside turret view and in it
    };
    const Row rows[] = {
        {Role::Both, true, true, true, true, RightStick::Flies, RightStick::Looks},       // it flies and shoots
        {Role::Both, false, true, false, true, RightStick::Aims, RightStick::Looks},      // a server's "travel": it never shoots
        {Role::Pilot, true, true, false, true, RightStick::Aims, RightStick::Looks},      // it flies, the player shoots
        {Role::Pilot, false, true, false, true, RightStick::Aims, RightStick::Looks},
        {Role::Gunner, true, false, true, true, RightStick::Flies, RightStick::Looks},    // it shoots, the player flies
        {Role::Gunner, false, false, false, false, RightStick::Flies, RightStick::Looks}, // nothing left: refused at the start
    };
    const float vals[] = {-1.0f, -0.3f, 0.0f, 0.25f, 0.6f};
    const float cancels[] = {0.0f, 0.1f, 0.25f, 0.6f, 1.5f};
    for (const Row& r : rows)
    {
        const Duties d = DutiesOf(r.role, r.mayShoot, false), all = DutiesOf(r.role, r.mayShoot, true);
        CHECK(d.steers == r.steers && d.guns == r.guns && d.countermeasures == r.cm);
        CHECK(all.steers == d.steers && all.guns == d.guns && all.countermeasures == d.countermeasures);
        CHECK(d.launches == (r.role != Role::Gunner && r.guns) && all.launches == r.guns); // the setting is the gunner's alone
        CHECK(!d.guns || r.mayShoot); // never a shot where the server says no
        CHECK(RightStickDoes(d, false) == r.right && RightStickDoes(d, true) == r.rightTurret);
        for (int turret = 0; turret < 2; ++turret)
        {
            const bool flies = !turret && r.right == RightStick::Flies;
            for (float lx : vals)
                for (float ly : vals)
                    for (float rx : vals)
                        for (float ry : vals)
                            for (float cancel : cancels)
                                CHECK(TakesBack({lx, ly, rx, ry}, d, turret != 0, cancel) == (r.steers && PastCancel(lx, ly, rx, ry, flies, cancel)));
        }
    }
    const Duties both = DutiesOf(Role::Both, true, false), pilot = DutiesOf(Role::Pilot, true, false), gunner = DutiesOf(Role::Gunner, true, false);
    CHECK(!TakesBack({0.25f, 0, 0, 0}, both, false, 0.25f)); // strictly past it
    CHECK(TakesBack({0, 0, 1, 0}, both, false, 0.5f));
    CHECK(!TakesBack({0, 0, 1, 0}, pilot, false, 0.5f));     // the right stick aims
    CHECK(TakesBack({1, 0, 0, 0}, pilot, false, 0.5f));
    CHECK(!TakesBack({1, 0, 0, 0, false, true}, both, false, 0.5f) && !TakesBack({0, 0, 1, 0, true, false}, both, false, 0.5f)); // (its hand-back cleared)
    CHECK(!TakesBack({0, 0, 1, 0}, both, true, 0.5f));       // the turret's camera
    CHECK(!TakesBack({1, 0, 1, 0}, both, false, 0.0f));      // 0: never
    CHECK(!TakesBack({1, 1, 1, 1}, gunner, false, 0.1f));    // the player flies: no stick ends the gunner
}

void Test_input_rules()
{
    for (int a = 0; a < 2; ++a)
        for (int p = 0; p < 2; ++p)
        {
            const bool ap = a != 0, pad = p != 0;
            CHECK(Want(Channel::Fire, ap, pad) == pad);                // Held(Fire); the autopilot's guns fire by the game's call, no command held
            CHECK(Want(Channel::Afterburner, ap, pad) == (ap || pad)); // o.afterburn || Held(Afterburner)
            CHECK(Want(Channel::Reverse, ap, pad) == ap);              // reverse
            CHECK(Want(Channel::Slide, ap, pad) == ap);                // o.slide == n
            CHECK(Want(Channel::Missile, ap, pad) == pad);             // Held(Missile); the autopilot taps apart
            CHECK(Want(Channel::Rear, ap, pad) == pad);                // Held(Rear)
            for (Channel c : {Channel::Fire, Channel::Missile, Channel::Afterburner, Channel::Reverse, Channel::Rear, Channel::Slide})
                CHECK(Want(c, ap, pad) == (ClaimedBy(c, ap, pad) != OwnerNone)); // whoever a command is held for owns it
        }
    CHECK(ClaimedBy(Channel::Afterburner, true, true) == OwnerAutopilot);
    CHECK(ClaimedBy(Channel::Afterburner, false, true) == OwnerPad);
    CHECK(ClaimedBy(Channel::Afterburner, false, false) == OwnerNone);
    CHECK(ClaimedBy(Channel::Fire, true, true) == OwnerPad);
    CHECK(ClaimedBy(Channel::Reverse, false, true) == OwnerNone); // not heard
    CHECK(ClaimedBy(Channel::Missile, true, true) == OwnerPad);

    OwnersTable();

    // the page's latch, as the two ifs stood
    for (int wants = 0; wants < 2; ++wants)
        for (int button = 0; button < 2; ++button)
            for (int was = 0; was < 2; ++was)
            {
                bool latch = was != 0, oldLatch = was != 0, oldStop = false;
                if (wants)
                {
                    oldLatch = true;
                    oldStop = true;
                }
                else if (oldLatch)
                {
                    if (button)
                        oldStop = true;
                    else
                        oldLatch = false;
                }
                CHECK(PageHolds(wants != 0, button != 0, latch) == oldStop);
                CHECK(latch == oldLatch);
            }

    // who gets the frame: `autoFlies && Space` first, then `!padOwns`
    for (int f = 0; f < 2; ++f)
        for (int s = 0; s < 2; ++s)
            for (int o = 0; o < 2; ++o)
            {
                Frame old = Frame::Pad; // the two ifs as they stood
                if (f && s)
                    old = Frame::Flight;
                else if (!o)
                    old = Frame::Device;
                CHECK(WhoHasTheFrame(f != 0, s != 0, o != 0, false) == old);
            }
    CHECK(WhoHasTheFrame(true, true, false, false) == Frame::Flight); // a keyboard start flies past the device's row
    CHECK(WhoHasTheFrame(true, false, false, false) == Frame::Device);
    CHECK(WhoHasTheFrame(true, false, true, true) == Frame::Window); // under a window, whoever owns the device
    CHECK(WhoHasTheFrame(true, false, false, true) == Frame::Window);

    // the autopilot keeps working if the game isn't paused: a window or the page never stops it, the pause always does
    CHECK(FliesUnderWindow(true, true, false, false, false));   // a NeuroNet window
    CHECK(FliesUnderWindow(true, false, true, true, false));    // the page over the flight
    CHECK(FliesUnderWindow(true, true, true, false, false));    // the page over a window
    CHECK(!FliesUnderWindow(true, true, false, false, true));   // paused
    CHECK(!FliesUnderWindow(true, false, true, true, true));
    CHECK(!FliesUnderWindow(false, true, false, false, false)); // nothing to fly
    CHECK(!FliesUnderWindow(true, false, true, false, false));  // the page in a base or a menu
    CHECK(!FliesUnderWindow(true, false, false, true, false));  // plain flight: the frame's own row

    // A goto to a point waits for the steering override to be off: never submitted under it before the deadline, at once without it
    for (int w = 0; w < 14; ++w)
    {
        CHECK(PointGotoGate(false, w, 10) == PointGoto::Submit);
        CHECK(PointGotoGate(true, w, 10) == (w >= 10 ? PointGoto::SubmitLate : PointGoto::Wait));
    }
    {
        // the pad at rest (a zero steer each frame), then the start: the release's 3 zero frames, then off - the submit comes in the
        // first frame with the override off, not late
        int waited = 0, submitAt = -1;
        bool late = false;
        for (int frame = 0; frame < 20 && submitAt < 0; ++frame)
        {
            const bool overrideOn = frame < 4; // the frame of the start and the 3 release frames
            const PointGoto g = PointGotoGate(overrideOn, waited, 10);
            if (g == PointGoto::Wait)
                ++waited;
            else
                submitAt = frame, late = g == PointGoto::SubmitLate;
        }
        CHECK(submitAt == 4);
        CHECK(!late);
        // an override that never goes off: submitted late at the deadline, said by the caller
        waited = 0, submitAt = -1;
        for (int frame = 0; frame < 20 && submitAt < 0; ++frame)
        {
            const PointGoto g = PointGotoGate(true, waited, 10);
            if (g == PointGoto::Wait)
                ++waited;
            else
                submitAt = frame, late = g == PointGoto::SubmitLate;
        }
        CHECK(submitAt == 10);
        CHECK(late);
    }

    CHECK(kKeyChain[0] == KeyStep::Fluf);
    CHECK(kKeyChain[1] == KeyStep::Page);
    CHECK(kKeyChain[2] == KeyStep::GoalPanel);
    CHECK(kKeyChain[3] == KeyStep::Modules);
    CHECK(kKeyChain[4] == KeyStep::BarButton);

    // whose a key is, by the key alone: what Windows sends (every scan code, extended or not, held, let go, with Alt, in a dialog or a menu)
    // is the player's and goes on untouched, whoever hands it on; what fl::SendKey sends is FLvibed's own and goes on without its mark
    for (long scan = 0; scan < 0x200; ++scan)
        for (const unsigned long flags : {0x00000001ul, 0x0000FFFFul, 0x08000001ul, 0x10000001ul, 0x20000001ul, 0x40000001ul, 0xC0000001ul, 0xF8000001ul})
        {
            const long key = static_cast<long>(flags | static_cast<unsigned long>(scan) << 16);
            CHECK(!IsOwnKey(key) && WithoutKeyMark(key) == key);
            CHECK(IsOwnKey(MarkOwnKey(key)) && WithoutKeyMark(MarkOwnKey(key)) == key);
        }
}
