// Who owns the input in flight, pure: the rules of the module split plan's "P7's priority table" (private). tests\unit\input_rules_test.cpp holds each
// against the expression the frame used. The table's quirks are kept on purpose. `sqrtf` comes with core\pre.h.
#pragma once

namespace inputrules
{
// The held actions the autopilot's flight and the pad's both reach.
enum class Channel : int
{
    Fire,
    Missile,
    Afterburner,
    Reverse,
    Rear,
    Slide
};

// While the autopilot flies, who a channel listens to.
enum class Merge : int
{
    Pad,       // the player's button works, as in the player's flight
    Autopilot, // the pad is not heard
    Either
};

constexpr Merge WhileFlying(Channel c)
{
    switch (c)
    {
    case Channel::Afterburner: return Merge::Either;
    case Channel::Reverse:
    case Channel::Slide: return Merge::Autopilot;
    default: return Merge::Pad;
    }
}

constexpr bool Want(Channel c, bool autopilot, bool pad)
{
    const Merge m = WhileFlying(c);
    return m == Merge::Either ? autopilot || pad : m == Merge::Autopilot ? autopilot : pad;
}

// Who holds a command: read by debug `owners`. A release is for all of them (`ReleaseAll`).
enum Owner : int
{
    OwnerNone,
    OwnerPad,
    OwnerAutopilot,
    OwnerBot
};

constexpr Owner ClaimedBy(Channel c, bool autopilot, bool pad)
{
    const Merge m = WhileFlying(c);
    return m != Merge::Pad && autopilot ? OwnerAutopilot : m != Merge::Autopilot && pad ? OwnerPad : OwnerNone;
}

// Who owns what while the autopilot is on (docs\design\autopilot.md 8.5): the ship, the guns (aim and trigger), what it launches (missiles,
// torpedoes and mines: with the guns while it flies, a gunner's by a setting of its own) and the countermeasures. What is not the autopilot's is the player's, whatever the camera: the view is in no row, and decides
// the right stick alone (RightStickDoes).
enum class Role : int
{
    Both,   // it flies and shoots
    Pilot,  // it flies, the player shoots
    Gunner  // it shoots, the player flies
};

struct Duties
{
    bool steers, guns, countermeasures, launches;
};

// `mayShoot`: the server lets the autopilot fight (mprules.h); without it nothing of the guns is its, and a gunner has nothing to do.
// `gunnerLaunches`: the gunner launches too. The player's own launch buttons work whoever else launches.
constexpr Duties DutiesOf(Role role, bool mayShoot, bool gunnerLaunches)
{
    if (role == Role::Gunner)
        return {false, mayShoot, mayShoot, mayShoot && gunnerLaunches};
    const bool guns = role == Role::Both && mayShoot;
    return {true, guns, true, guns};
}

// What the pad's right stick is while the autopilot is on.
enum class RightStick : int
{
    Looks, // turret view: the camera's
    Aims,  // the guns are the player's
    Flies  // the player's flight: it takes the ship back
};

constexpr RightStick RightStickDoes(const Duties& d, bool turretView)
{
    return turretView ? RightStick::Looks : d.steers && !d.guns ? RightStick::Aims : RightStick::Flies;
}

// The sticks as the press gate leaves them.
struct Sticks
{
    float lx, ly, rx, ry;
    bool leftTakes = true, rightTakes = true; // it hands the ship back (a bind the player may clear)
};

// The player's own steering takes the ship back at once: any stick that flies past `autopilot_cancel` (0: never). A gunner has no ship to give back.
inline bool TakesBack(const Sticks& s, const Duties& d, bool turretView, float cancel)
{
    const float right = s.rightTakes && RightStickDoes(d, turretView) == RightStick::Flies ? sqrtf(s.rx * s.rx + s.ry * s.ry) : 0.0f;
    const float left = s.leftTakes ? sqrtf(s.lx * s.lx + s.ly * s.ly) : 0.0f;
    const float stick = right < left ? left : right;
    return d.steers && cancel > 0 && stick > cancel;
}

// The open options page owns the pad and the keys, and its ownership outlasts its close until every button is up. True: the page has
// this frame; the autopilot flies on under it unless the game is paused (FliesUnderWindow).
inline bool PageHolds(bool wantsInput, bool anyButton, bool& latch)
{
    if (wantsInput)
    {
        latch = true;
        return true;
    }
    if (latch)
    {
        if (anyButton)
            return true;
        latch = false;
    }
    return false;
}

// The autopilot keeps working if the game isn't paused: no window, menu or page stops it. `spaceUi`: a NeuroNet window has the cursor;
// `pageHolds`, `inSpace`: the options page over the flight. True: it flies, and the window or the page keeps the pad, the keys and the
// cursor, so nothing the player does there steers the ship or hands it back.
constexpr bool FliesUnderWindow(bool autopilotActive, bool spaceUi, bool pageHolds, bool inSpace, bool paused)
{
    return autopilotActive && !paused && (spaceUi || (pageHolds && inSpace));
}

// Who gets the frame past the page. Flight: the test bot or the autopilot flies, whoever touched the mouse or pad last: a keyboard start
// comes here, and the pad is read for it. Window: the autopilot flies under a window, the pad is the window's. Device: the physical mouse
// and keyboard are in use. Pad: FLUF, the menus, then the mode.
enum class Frame : int
{
    Flight,
    Window,
    Device,
    Pad
};

constexpr Frame WhoHasTheFrame(bool autoFlies, bool inSpace, bool padOwns, bool underWindow)
{
    return underWindow ? Frame::Window : autoFlies && inSpace ? Frame::Flight : !padOwns ? Frame::Device : Frame::Pad;
}

// A goto to a point is submitted only once the steering override is off (docs\game\ai.md "AI on the player ship"): any steering call
// that reaches the game's goto to a point, a zero one too, makes it fly straight along the nose until the next directive (Common.dll
// GotoBehavior::set_direction sets +0x2EA for a point whatever the direction; for an object a zero direction clears it, "back to the
// target"). The pad's flight sends a zero steer every frame at rest, and a release sends zeros for 3 frames. `overrideOn`: steering or
// releasing (flightio::SteerOverrideOn). Wait while it is on; after `maxWait` frames submit anyway, and the caller says so.
enum class PointGoto : int
{
    Wait,
    Submit,
    SubmitLate
};

constexpr PointGoto PointGotoGate(bool overrideOn, int framesWaited, int maxWait)
{
    return !overrideOn ? PointGoto::Submit : framesWaited >= maxWait ? PointGoto::SubmitLate : PointGoto::Wait;
}

// A raw key's way, first taker wins; FLUF's text box ends it with nobody answering.
enum class KeyStep : int
{
    Fluf,
    Page,
    GoalPanel,
    Modules,
    BarButton
};
inline constexpr KeyStep kKeyChain[] = {KeyStep::Fluf, KeyStep::Page, KeyStep::GoalPanel, KeyStep::Modules, KeyStep::BarButton};

// Whose a key message is that reaches the game's key handler (exe::WinKey): one FLvibed sends itself (game\fl.h SendKey, SendChar) carries this
// mark, every other is the player's. Who called says nothing: a mod that chains the game's call hands the player's key on from its own code
// (HD Edition's cyrillic_chat.dll). The mark is two bits of lParam that Windows keeps for itself and leaves 0 (25 and 26; 27 and 28 are its own
// dialog and menu flags); the host's detour takes them off (core\host\input.cpp WinKeyHook), so the game's side of it gets the key clean. A hook
// that sits outside ours - FLUF's until ours moves to its handler, or one set later - sees the mark first.
inline constexpr long kOwnKeyMark = 0x06000000;
constexpr long MarkOwnKey(long lParam) { return lParam | kOwnKeyMark; }
constexpr bool IsOwnKey(long lParam) { return (lParam & kOwnKeyMark) == kOwnKeyMark; }
constexpr long WithoutKeyMark(long lParam) { return IsOwnKey(lParam) ? lParam & ~kOwnKeyMark : lParam; }
} // namespace inputrules
