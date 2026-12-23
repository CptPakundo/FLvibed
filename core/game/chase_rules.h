// FLvibed - the chase camera (settings `camera_fit`, `camera_motion`), pure; the host applies it round the game's own solver
// (modules\display\src\chasecam.cpp). Unit test tests\unit\chase_test.cpp.
//
// Three parts that know nothing of each other:
// - the REST: where the camera stands behind this ship, one fixed offset from its true size and the field of view;
// - the PACE: the game's swing eases by the frame, so it is loose at 60 frames a second and tight at 240; here it goes by time (Pace);
// - the LIFE: many small causes, each a row of data with its own threshold, amounts and clock, none knowing another (kSteady what lasts, kBlow what comes at
//   once). A cause that is answered lightly and, past a second threshold, hard has two rows. One place sums them (Life), under ceilings. They move:
//   1. the LINE: how fast the ship is by its own marks, one number (StepsOf), has one distance and one field of view (kLine), held as long as the speed is;
//   2. the PUSH: what a change of speed feels like. Faster: the ship runs ahead, the view opens and the camera lags for as long as it gains; slower: the camera
//      runs up past its place and bounces back. The LUNGE: thrown forward by a crash, a lane's end, a jump's end, and back;
//   3. the LEAN: the ship to the outside of a turn, the picture banked into it. It STAYS on the side of the last turn until one the other way carries it over or
//      the view is changed (turret or cockpit view on and off: the attach's `snap`), OW 2369;
//   4. the JERK and the SWAY: a hit moves the camera the way the hit pushes, one kick and over, and a hard one rocks the picture, which settles;
//   5. the SHAKE: irregular noise of a small range at each cause's own pace: in the view's angle where nobody can aim, elsewhere in the ship's place and in a
//      roll about the crosshair; and a slow drift of the same kind that never repeats;
//   6. the DOLLY: on the way into a jump the camera comes in as the view opens, so the ship keeps its size while all round it stretches away. Through the tunnel
//      the view stays and the camera falls back, as far every second. From the moment the tunnel is gone one motion brings it up to the ship as the view
//      closes, faster and faster, its hardest part as the ship stops, and then back to its place (OW 2422). The cruise engine's charge does it smaller, its
//      start lets go.
//   In whose FRAME each moves (OW 2636: a push of the camera acts in its own frame first and settles back to the ship's):
//   - the camera's own: what pushes it. The push, the lunge and the jerk ahead or back go along the view's axis, toward the crosshair or away from it, whatever
//     place the ship has in the picture, so the camera goes neither up, down nor aside with them (OW 2393) and the ship swells away from the crosshair or shrinks
//     toward it. A kick is over as it came; what lasts the tether takes once the camera has come to rest (Free, Move). A hit's jerk aside or up, the sway and the shakes
//     are the view's own axes too. None turns the view's axis, so as the ship turns meanwhile the picture does not swing;
//   - the ship's: what is a manner of flying. The line of speed, the lean, a strafe, a climb, a drift place the camera to the ship; a dolly is made for the ship to
//     keep its size as all round it stretches; the tunnel's fall is away from the ship.
//   Where guns can fire the picture's middle stays: no cause pitches the view there. The crosshair and the arch have the last word (Move).
//   A hit's and a collision's strength: what it took of the ship (SeverityOf) and how big the ship is (SizeOf).
//   The calm setting (In::strength) takes part of the jerks, the shakes, the lean and the roll, and leaves the distances. What ordinary flight has on top
//   (Lively: the rows with a +, kLineLively, kRunLively) is the full setting's alone (OW 2424).
//
// Everything is in the camera's view: right, up, ahead (m). A share is a part of the screen's height from the crosshair; times
// View::tan it is metres per metre ahead. The ship is the ellipsoid in its own box (CObject::get_surface_extents): against pictures of
// five ships its edges stand within .03 H, .06 H too low for the Starflier; the plain box up to .12 H too low.
#pragma once
#include <algorithm>
#include <cmath>

namespace chaserules
{
struct Vec
{
    float x = 0, y = 0, z = 0; // right, up, ahead
};
inline float Length(const Vec& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
// The ship in the view: its box's middle, and half its size along each of its axes as vectors in the view.
struct Ship
{
    Vec mid, half[3];
};
// A jump tunnel's open back (rideread::Jump): nothing but a bare colour stands past its rim.
struct Rim
{
    bool on = false;
    float radius = 0, behind = 0; // m; radius 0: not known
};
struct View
{
    float tan = 1.05f;  // the screen's height in metres at one metre ahead
    float half = 0.89f; // half the screen's width, a share
    float low = 0.37f;  // where the arch begins under the crosshair, a share (Rest's lower line)
    Rim rim;
};

// How far the hull reaches along (0, 1, s): the largest up + s * ahead of its points, from its middle.
inline float Reach(const Ship& h, float s)
{
    float sum = 0;
    for (const Vec& a : h.half)
        sum += (a.y + s * a.z) * (a.y + s * a.z);
    return std::sqrt(sum);
}
// The same along (1, 0, -s): how far it reaches past a line of sight that leaves the view's axis by s to the right (under 0: to the left).
inline float ReachSide(const Ship& h, float s)
{
    float sum = 0;
    for (const Vec& a : h.half)
        sum += (a.x - s * a.z) * (a.x - s * a.z);
    return std::sqrt(sum);
}
inline float ReachRight(const Ship& h) { return std::sqrt(h.half[0].x * h.half[0].x + h.half[1].x * h.half[1].x + h.half[2].x * h.half[2].x); }
inline float ReachAhead(const Ship& h) { return std::sqrt(h.half[0].z * h.half[0].z + h.half[1].z * h.half[1].z + h.half[2].z * h.half[2].z); }
// x held inside lo..hi: itself in the middle, slower from the knee on, never past an end; no jump in place or speed.
constexpr float kKnee = 0.3f; // the part of the room in which it slows down before the limit
inline float Hold(float x, float lo, float hi)
{
    if (!(hi > lo))
        return 0.5f * (lo + hi);
    const float k = kKnee * 0.5f * (hi - lo);
    if (x > hi - k)
        return hi - k * std::exp(-(x - (hi - k)) / k);
    if (x < lo + k)
        return lo + k * std::exp(-((lo + k) - x) / k);
    return x;
}
// x never under `least` (over `most`), slower from `soft` before it.
inline float Over(float x, float least, float soft) { return x < least + soft ? least + soft * std::exp((x - least - soft) / std::max(soft, 1e-3f)) : x; }
inline float Under(float x, float most, float soft) { return x > most - soft ? most - soft * std::exp((most - soft - x) / std::max(soft, 1e-3f)) : x; }

// ---- the rest: the ship under the crosshair and over the arch, both seen at a field of view.
constexpr float kClear = 0.045f; // the ship's top stays this far under the crosshair
constexpr float kOver = 0.015f;  // and its bottom this far over the arch's crown
constexpr float kRoom = 0.85f;   // a ship fills at most this part of the height between
constexpr float kCrown = 0.885f; // the crown, from the screen's top, until HUD 2 has said where its arch stands (its own at four screens)
struct Stand
{
    float up = 0, back = 0; // the camera's move from the place the game's data give it (m)
};
// `rest`: the ship as the game's own offset shows it with no speed and no swing.
inline Stand Rest(const Ship& rest, const View& v, float crown)
{
    Stand s;
    const float t = kClear * v.tan, b = (crown - 0.5f - kOver) * v.tan;
    const float ahead = std::max(rest.mid.z, (Reach(rest, t) + Reach(rest, b)) / ((b - t) * kRoom));
    s.back = ahead - rest.mid.z;
    s.up = Hold(0.0f, rest.mid.y + t * ahead + Reach(rest, t), rest.mid.y + b * ahead - Reach(rest, b));
    return s;
}

// ---- 1. the line of speed, on the ship's OWN marks, whatever a mod made of them: -1 its full reverse, 0 standing, 1 full throttle, 2 the afterburner, 3 cruise,
// 4 a trade lane; between two marks by the part of the way (evenly up to full throttle, by the logarithm above it), past the last still growing.
struct Marks
{
    float reverse = 80, full = 80, burner = 200, cruise = 300, lane = 2500; // m/s (the original game's fighters; 0: the ship has none)
};
constexpr float kLaneSteps = 4, kMostSteps = 5.5f;
constexpr float kMarkApart = 1.08f; // a mark nearer than this to the one below it is none of its own
inline float StepsOf(float speed, const Marks& m)
{
    const float full = std::max(m.full, 1.0f), v = std::max(speed, 0.0f);
    if (v <= full)
        return v / full;
    const float marks[] = {m.burner, m.cruise, m.lane};
    float from = full, at = 1;
    for (int i = 0; i < 3; ++i)
    {
        if (!(marks[i] > from * kMarkApart))
            continue;
        const float to = static_cast<float>(i + 2);
        if (v <= marks[i])
            return at + (to - at) * std::log(v / from) / std::log(marks[i] / from);
        from = marks[i], at = to;
    }
    return std::min(at + 0.5f * std::log2(v / from), kMostSteps);
}
struct Point
{
    float steps, far, wide; // the distance, a part of the one at rest; the view's tangent, a part of its own
};
// (The game's own, a Patriot: 1.4, 1.65 and 1.77 times the rest at 80, 200 and 300 m/s, the view never, and neither in a lane or a jump. At a stop the
// ship is fairly close, "not too close": Move's window, which would hold it there in reverse too: so that is told by a push, kBackPush, at full reverse.)
constexpr float kBackPush = 0.32f;
constexpr Point kLine[] = {{-1, 0.78f, 0.95f}, {0, 0.80f, 0.97f}, {1, 1.15f, 1.0f}, {2, 1.60f, 1.09f}, {3, 1.94f, 1.18f}, {kLaneSteps, 2.55f, 1.43f}, {kMostSteps, 2.90f, 1.55f}};
// What the full setting adds (OW 2424), factors on the line: speed opens the view further, and the camera stays nearer for it. The calm one has none of it (Lively).
constexpr Point kLineLively[] = {{-1, 1, 1}, {0, 1, 1}, {1, 1, 1}, {2, 0.90f, 1.15f}, {3, 0.84f, 1.24f}, {kLaneSteps, 0.97f, 1.04f}, {kMostSteps, 1, 1.04f}};
// The way into a jump (In::pull, 0..1), parts of the line's own: the camera comes in as the view opens, so the ship keeps its size while gate or hole and sky
// stretch away round it. By the way left until the jump takes the ship (PullOf), faster and faster; a gate's two seconds of gathering add the last of it; held
// through the tunnel.
constexpr float kPullFar = 0.25f, kPullWide = 4.0f;    // the distance, the view's tangent (OW 2422: stronger)
constexpr float kPullFor = 6;                          // full speeds of way (6 s at full throttle) before the jump it begins
constexpr float kPullBend = 1.6f, kPullGate = 0.66f;   // faster and faster; what a gate's approach makes of it, its gathering the rest
constexpr float kPullNine = 0.3f;                      // s to nine tenths: it follows the way closely, and a docking broken off lets go as softly as kPullDrops
constexpr float kPullDrops = 0.9f;
// The measure of a cause's own dolly (Moves::dolly, Blow::dolly), its whole; under 0 the other way: back as the view closes.
constexpr float kDrawnFar = 0.375f, kDrawnWide = 2.65f;
// In the tunnel the camera is thrown back as it goes in (the blow "fling back"), then falls back from there, as many metres every second, until the flash
// that takes the ship to the other system (its state 3); there it holds (OW 2400, 2422, 2442). The view stays as wide, the ship as high. By the tunnel's own
// time (jump_out_tunnel_time, In::fall), so a tunnel of another length falls as far; one whose time was not read by the shipped one's 5 s.
constexpr float kAwayAll = 3.7f, kAwayRate = kAwayAll / 5; // of the distance the tunnel began with: at the flash; a second, where its time is not known
constexpr float kAwayNine = 0.4f;                          // s to nine tenths: how softly it sets in and stops
// The way out (OW 2422): one motion from the picture the tunnel is gone in, gently under its last light, faster and faster until the ship has come to a stop
// (HomeOf of that second): the view closes, the camera runs up on the ship. There it is at its fastest, so it goes past its place (kRunUp, then what that speed
// throws it), and backs home.
constexpr float kHomeBend = 4; // e times as fast every quarter of the way
constexpr float kRunUp = 0.5f; // the distance's logarithm, as the ship stops
inline float HomeOf(float part) { return (std::exp(kHomeBend * std::clamp(part, 0.0f, 1.0f)) - 1) / (std::exp(kHomeBend) - 1); }
// `left`: m until the gate or hole takes the ship (under 0: no such way); `gathered`: 0..1 of a gate's gathering, under 0 = not there.
inline float PullOf(float left, float full, bool gate, float gathered)
{
    if (gathered >= 0)
        return kPullGate + (1 - kPullGate) * std::min(gathered, 1.0f);
    const float way = kPullFor * std::max(full, 1.0f);
    return left < 0 ? 0.0f : (gate ? kPullGate : 1.0f) * std::pow(std::clamp(1 - left / way, 0.0f, 1.0f), kPullBend);
}
inline Point LineAt(float steps, const Point (&line)[std::size(kLine)] = kLine)
{
    constexpr int kLast = static_cast<int>(std::size(kLine)) - 1;
    const float s = std::clamp(steps, line[0].steps, line[kLast].steps);
    int i = 1;
    while (i < kLast && s > line[i].steps)
        ++i;
    const Point &a = line[i - 1], &b = line[i];
    const float part = (s - a.steps) / (b.steps - a.steps);
    return {s, a.far * std::pow(b.far / a.far, part), a.wide * std::pow(b.wide / a.wide, part)};
}

// ---- 2a. faster: the ship runs away and the camera catches up, as the game's own does (flown: 51.8 m behind an afterburner's start, then 29.3; it lets
// the ship go, then catches up harder the further it is behind). Every step up the line throws the lag, which comes home by itself: an afterburner's whole step at once is at its most after
// .25 s, half of it gone .3 s later; cruise and a trade lane's run-up hold it until their top, whatever speeds a mod gave them.
constexpr float kRunBack = 4, kRunHome = 8, kRunViewBack = 7; // the springs' own rates, 1/s: while the ship speeds up, on the way home; the view's
constexpr float kGains = 0.2f;                        // steps a second and more are speeding up (a lane .39, cruise .54)
constexpr float kRunFar = 0.68f, kRunWide = 0.12f;    // the logarithms at a lag of 1: the distance, the view
constexpr float kRunLively = 0.24f, kRunLivelyFar = -0.13f, kRunLivelyMost = 0.5f; // ... what the full setting adds: more of the view, less of the distance; up to this lag
constexpr float kRunMost = 1.4f;                      // a lag of more is none (a mod's speeds)
// ---- 2b. slower: a push nearer, at once, past the place the camera then stands in, as hard as the loss of speed itself: brakes at 200 m/s -1.25, a hard turn's
// loss -.1. It fades, and the camera bounces back. Slower is felt more: the strongest thing the racing game's camera does (filmed). The blows push too.
constexpr float kFeltFull = 8.75f, kFeltDead = 0.015f; // full speeds a second that are 1 here (measured: 700 m/s a second at 80); less than this of it: nothing
constexpr float kSlowRoot = 1.1f, kSlowTimes = 1.55f; // (over 1: the end of a brake is hardly felt, and there the camera bounces back)
constexpr float kPushFades = 0.45f, kSlowFades = 0.2f, kPushMost = 1.3f;
constexpr float kPushFar = 0.75f, kPushWide = 0.16f; // the logarithms at 1: the distance 2.1 times, the view 1.17
inline float SlowPush(float change, const Marks& m)
{
    const float x = std::max(-change / (kFeltFull * std::max(m.full, 1.0f)) - kFeltDead, 0.0f);
    return -std::min(kSlowTimes * std::pow(x, kSlowRoot), kPushMost);
}
// The view answers before the distance does: two clocks for one cause (Ace Combat's and the racing game's cameras, filmed).
constexpr float kFarNine = 0.10f, kWideNine = 0.07f; // s to nine tenths of the way
// The ship never gets smaller than this part of its size at rest, however many of them meet (but for a jump's tunnel, kAwayRate: nothing is aimed at there).
constexpr float kSmallest = 0.19f, kSmallSoft = 0.20f;
// ---- the way out of a trade lane: the streaks and the ring of light fall back within a second and the ship drifts to rest. The camera is thrown
// forward (kLeave with the last ring) while the view closes and the distance follows late, each slower and slower; a jump's: HomeOf. No brake is felt (the game sets
// the speed by hand there). So too after a hard collision, whose own throw is kKnock's.
constexpr float kOutWideNine = 0.8f, kOutFarNine = 1.3f, kOutFades = 1.6f; // s; the last: how long these clocks take to become the usual ones again
constexpr float kOutEnds = 0.2f, kOutEndsAt = 1.5f; // ... and when the player speeds up by so many steps a second
// ---- cruise ended by the player (In::eased), and an afterburner that stops: the same brake, smaller and over twice the time. A disruption, or an engine cut by
// a hit, is felt whole.
constexpr float kEasedPush = 0.77f, kBurnerPush = 0.5f, kEasedNine = 0.45f, kEasedFades = 0.5f; // (the first two: the part of it that is felt)
constexpr float kEasedFor = 1.2f, kEasedHolds = 0.8f; // s these clocks take to become the usual ones again, after so long
// ---- the throw forward: at its most after 1 / kLungeRate s, two thirds of it within .09, home within a second.
constexpr float kLungeRate = 4.5f, kLungeMost = 0.95f; // 1/s; the distance's logarithm
constexpr float kLeaveMost = 1.35f;                    // ... a lane's end alone: the hardest throw there is (OW 2400)
// ... a ride cut short, which no ring foretells: thrown as the lane is felt to let go, not in the picture it does, and not at once (OW 2423)
constexpr float kCutWaits = 0.12f, kCutOver = 0.10f;   // s: until it begins, over which it is given
constexpr float kZoomRate = 3.5f, kZoomMost = 0.6f;    // a blow's dolly: at its most after .29 s, home in a second; a part of kDrawnFar's

// ---- the causes
enum Cause : int
{
    kTurn,   // the turn aside, degrees a second, right positive; a full stick 80 to 92 (measured)
    kClimb,  // the same up, up positive
    kDrift,  // degrees between the nose and the flight, its side the flight's; a hard turn makes up to 23 (measured), an engine kill 50 to 180
    kAim,    // degrees between the nose and what the player aims at, its side the aim's
    kSlip,   // the speed sideways in the ship's own axes, right positive, a part of its full speed (a strafe)
    kLift,   // the same up
    kCharge, // 0..1 while the cruise engine charges (5 s)
    kCruise, // 1 while it runs
    kLane,   // in a trade lane: the steps of its speed
    kBurner, // 1 while the afterburner runs
    kKilled, // 1 while the engine is off (engine kill)
    kGather, // 0..1 while a gate gathers the ship (2 s; a hole has no such time: it takes the ship at once)
    kTunnel, // 1 from there to the other side (10 s)
    kRough,  // the same, a hole's alone
    kGiven,
    // what Life itself makes of the speed
    kUnderWay = kGiven, // the line's steps, forward
    kGain,              // the lag behind a ship that speeds up
    kLoss,              // a loss of speed, as it is felt
    kValues,
    // the blows: what comes at once and is over, in the frame it comes (In::blow). The first three are vectors in the view, the way the CAMERA goes, which
    // is the way the ship is pushed: hit from behind, ahead
    kKnock = kValues, // a bump or a blast: the ship's sudden change of speed, parts of its full speed
    kGlance,          // a hit a shield takes, its length what it took (SeverityOf)
    kShot,            // a hit on the hull, the same
    kBreak,           // the shield gone: z 1 (and so the others)
    kFire,            // the cruise engine fires
    kGrip,            // a trade lane takes the ship or lets it go
    kRing,            // a ring of it passed
    kLeave,           // a lane lets the ship go: at its last ring z 1, a ride cut or left before that kCutShort; a ring before, where it begins to slow, kSlows
    kFling,           // a gate or hole takes the ship into its tunnel; less at the tunnel's middle, where the systems change
    kArrive,          // the other side: the ship has come to a stop (a jump's state 5), the hardest moment of the way out (HomeOf)
    kCauses
};
constexpr float kCutShort = 1.5f, kSlows = 0.56f;
constexpr int kBlows = kCauses - kValues;
constexpr float kNever = 1e9f;
// ---- what lasts. Its strength runs 0..1 between `dead` and `full`, beyond `past` falls to `least` at `end` (a spin does not throw the camera).
struct Range
{
    float dead, full, past = kNever, end = kNever, least = 1;
};
// What it does at its full strength. Signed causes (a turn, a side) sign all but the push.
struct Moves
{
    float push = 0;  // the distance and the view (kPushFar, kPushWide)
    float lean = 0;  // its part in the lean (below), right positive: the camera to the cause's side, the ship to the other
    float aside = 0, up = 0; // the ship's place, shares. (No `up` for a change of speed: what goes ahead or back goes there alone, OW 2393)
    float roll = 0;  // degrees, the camera's, to the right
    float dolly = 0; // nearer as the view opens, a part of a jump's (kDrawnFar)
};
struct Shake
{
    float view = 0;  // degrees of the view's angle: the same rule
    float place = 0; // a share of the ship's place
    float tilt = 0;  // degrees of roll about the crosshair: the whole picture shakes, the shot does not
    float rate = 30; // points a second (Noise); under kSlowRate a drift, not a shake
};
struct Clock
{
    float grow, ease, damp = 1; // s to nine tenths of the way, in and out; growing, under 1 it swings past and settles
};
struct Steady
{
    const char* name;
    Cause in;
    Range at;
    Moves does;
    Shake shakes;
    Clock clock;
    bool lively = false; // the full setting's alone (Lively)
};
constexpr float kSlowRate = 3;
// The charge lets go as the cruise engine fires over a part of the time it took to charge (OW 2443: softer, and as the engine is: a modded one too)
constexpr float kChargeLets = 0.08f, kChargeLetsLeast = 0.2f, kChargeLetsMost = 1.2f; // s to nine tenths, per s of the charge; its bounds
constexpr Steady kSteady[] = {
    // the turn and what goes with it: light and hard
    // (two steps: lining up on something, 10 to 30 deg/s, leans a third of the way; by the turn's rate over its clock, so a mouse's corrections do not)
    {"gentle turn", kTurn, {2, 12}, {0, 0.33f, 0, 0, 0.8f}, {}, {0.12f, 0.18f}},
    {"turn", kTurn, {30, 62}, {0, 0.67f}, {}, {0.2f, 0.2f}},
    {"hard turn", kTurn, {50, 88}, {-0.07f, 0, 0, 0, 0.55f},{}, {0.6f, 0.8f, 0.75f}},
    {"aim", kAim, {3, 20, 60, 110, 0}, {0, 0.75f}, {}, {0.35f, 0.35f}},
    // (to the flight's side, as a camera that trails the flight shows it; the swing of the turn that began it goes there too, so the ship slides on and
    // stays. Away from the flight it crossed the whole picture as the swing let go: from .34 left to .13 right, measured. The times: the racing film's slide)
    {"drift", kDrift, {25, 70, 120, 180, 0.6f}, {-0.35f, -0.8f}, {}, {0.7f, 0.5f}},
    {"slide", kDrift, {30, 100, 150, 180, 0.5f}, {}, {0, 0.0016f, 0.10f, 26}, {0.4f, 0.4f}},
    {"strafe", kSlip, {0.1f, 0.5f}, {0, 0, 0.055f, 0, -0.7f}, {}, {0.35f, 0.5f, 0.8f}},
    // climb and dive: the swing shows them at once, the height follows late; past the second threshold the camera gives way
    {"climb", kClimb, {8, 55}, {0, 0, 0, -0.03f}, {}, {1.0f, 0.9f}},
    {"hard climb", kClimb, {50, 88}, {0.07f, 0, 0, -0.02f}, {}, {0.5f, 0.7f, 0.8f}},
    {"lifted", kLift, {0.1f, 0.5f}, {0, 0, 0, 0.03f}, {}, {0.4f, 0.6f, 0.8f}},
    // speed: the first metres from a stand, a hard gain, a hard loss
    {"pulling away", kUnderWay, {0, 0.12f, 0.35f, 1.0f, 0}, {0.13f}, {}, {0.25f, 0.6f}},
    {"hard gain", kGain, {0.35f, 0.9f}, {}, {0, 0.0012f, 0.08f, 36}, {0.1f, 0.5f}},
    {"hard brake", kLoss, {0.4f, 1.1f}, {}, {0, 0, 0.14f, 22}, {0.07f, 0.4f, 0.6f}},
    // the engines. The cruise engine gathers: the camera closes in on them as the view opens, slowly, then quicker, and a first tremble (the guns still work:
    // in the place); as they fire it lets go the other way (kFire)
    {"charge", kCharge, {0, 1.25f}, {-0.85f, 0, 0, 0, 0, 0.55f}, {0, 0.003f, 0, 34}, {0.3f, 0.25f}},
    {"burner", kBurner, {0, 1}, {}, {0, 0.0011f, 0.085f, 38}, {0.2f, 0.3f}},
    {"engine off", kKilled, {0, 1}, {-0.12f, 0, 0, -0.012f}, {}, {1.4f, 0.5f}},
    // (both as they run on at their top speed; on the way there twice as much: kRushAt)
    {"cruise", kCruise, {0, 1}, {}, {0.065f}, {0.5f, 0.2f}},
    {"lane", kLane, {0, kLaneSteps}, {}, {0.14f, 0, 0, 27}, {0.3f, 0.2f}},
    {"gather", kGather, {0, 1}, {}, {0.45f}, {0.15f, 0.15f}},
    {"tunnel", kTunnel, {0, 1}, {}, {0.28f, 0, 0, 25}, {0.1f, 0.2f}},
    {"rough", kRough, {0, 1}, {}, {0.12f, 0, 0, 40}, {0.1f, 0.2f}},
    // steady flight is never quite still: two slow drifts that never fall in step
    {"breath", kUnderWay, {0.1f, 0.9f}, {}, {0, 0.007f, 0.22f, 0.45f}, {2, 1}},
    {"long breath", kUnderWay, {0.3f, 1.5f}, {}, {0, 0.008f, 0.20f, 0.13f}, {3, 1}},
    // ordinary flight, once more of the same (OW 2424). Nearer alone the window does not let a steady camera come (Move), so what turns and slides hard brings it
    // in as the view opens: the ship keeps its size and the sky runs round it
    {"gentle turn +", kTurn, {2, 12}, {0, 0, 0, 0, 1.2f},{}, {0.12f, 0.18f}, true},
    {"hard turn +", kTurn, {50, 88}, {0, 0, -0.06f, 0, 0, 0.16f}, {}, {0.6f, 0.8f}, true},
    {"drift +", kDrift, {25, 70, 120, 180, 0.6f}, {0, 0, 0.24f, 0, 0, 0.04f}, {}, {0.7f, 0.5f}, true},
    {"strafe +", kSlip, {0.1f, 0.5f}, {0, 0, 0.045f, 0, -1.3f}, {}, {0.35f, 0.5f, 0.8f}, true},
    {"climb +", kClimb, {8, 55}, {0, 0, 0, -0.02f}, {}, {1.0f, 0.9f}, true},
    {"lifted +", kLift, {0.1f, 0.5f}, {0, 0, 0, 0.02f}, {}, {0.4f, 0.6f, 0.8f}, true},
    {"engine off +", kKilled, {0, 1}, {0, 0, 0, -0.03f, 0, 0.03f},{}, {1.4f, 0.6f}, true},
};
constexpr int kSteadies = static_cast<int>(std::size(kSteady));
constexpr float kRushAt = 0.2f; // the lag at which cruise and a lane shake twice as much: the engine works, then it runs
// ---- what comes at once, all of it within three frames of 60; over soon (the push: kPushFades, the shake: kBurstFades and kViewFades).
struct Blow
{
    const char* name;
    Cause in;
    float from, full;  // nothing below `from`; `full` above it the strength its numbers are for; evenly less below, more above, to the sums' ceilings
    bool hurts;        // less on a bigger ship (SizeOf)
    float side, ahead; // the jerk: aside and up a share of the screen's height, along the view the logarithm of the distance
    float push;
    float lunge;       // the throw forward, the distance's logarithm; its way is the blow's own (ahead positive)
    float sway;        // degrees the picture rocks, to the side of the blow
    float view, place, tilt; // a burst of the shake
    float dolly = 0;   // a part of a jump's (kDrawnFar), coming and going (kZoomRate)
};
constexpr Blow kBlow[] = {
    // name         cause    from  full  hurts  side    ahead  push   lunge   sway  view   place    tilt
    // (a ship thrown back is run up on by the camera: so the sign. Its burst and its rocking say the hard one)
    {"knock", kKnock, 0, 1.25f, true, 0.08f, 0, 0, -0.68f, 0, 0, 0.012f, 0},
    {"hard knock", kKnock, 0.5f, 1.25f, true, 0, 0, 0, 0, 1.6f, 0, 0.01f, 0.3f},
    {"glance", kGlance, 0, 1, true, 0.025f, 0.09f, 0, 0, 0, 0, 0.0045f, 0},
    {"hard glance", kGlance, 1.15f, 1, true, 0, 0, 0, 0, 0.5f, 0, 0, 0.15f},
    {"shot", kShot, 0, 1, true, 0.038f, 0.145f, 0, 0, 0, 0, 0.009f, 0},
    {"hard shot", kShot, 1.15f, 1, true, 0, 0, 0, 0, 0.9f, 0, 0, 0.25f},
    {"break", kBreak, 0, 1, true, 0, 0, 0.25f, 0, 0.6f, 0, 0.014f, 0.15f},
    {"fire", kFire, 0, 1, false, 0, 0, 0.2f, 0, 0, 0.40f, 0, 0, -0.26f}, // (more push, and the ship comes back nearer while it still speeds up)
    {"grip", kGrip, 0, 1, false, 0, 0, 0.2f, 0, 0, 0.35f, 0, 0},
    {"ring", kRing, 0, 1, false, 0, 0, 0.4f, 0, 0, 0.35f, 0, 0},
    {"leave", kLeave, 0, 1, false, 0, 0, 0, 0.36f, 0, 0.35f, 0, 0},
    // (no normal end: harder, and it rocks and shakes as well. Harder still, the aim's clear line would push the big ship down with the jerk)
    {"cut short", kLeave, 1, 0.5f, false, 0, 0, 0, 0.44f, 3.4f, 0.55f, 0, 0},
    {"fling", kFling, 0, 1, false, 0, 0, 0, 0, 0, 0.60f, 0, 0},
    // (going in, not at the flash: the camera thrown back a little, then the tunnel's fall, kAwayAll. OW 2442)
    {"fling back", kFling, 0.5f, 0.5f, false, 0, 0, 0, -0.30f, 0, 0, 0, 0},
    {"arrive", kArrive, 0, 1, false, 0, 0, 0, 0, 0.8f, 0.45f, 0, 0, -0.08f}, // (its throw: kRunUp)
};

// ---- how hard a hit is felt: by what it took, a part of the ship's own whole shield or hull, smooth between a floor and a ceiling (a gun's round takes about
// kTypical of a light fighter's); and by how big the ship is, the cube root of its box's half sizes multiplied (m), one smooth curve over its logarithm from
// a light fighter to a battleship (OW 2393): a freighter is near the fighter's end of it, a gunboat in the middle, nothing but a ship of the line at the other.
constexpr float kTypical = 0.02f, kSeverityLeast = 0.5f, kSeverityMost = 2.6f;
constexpr float kSizeFighter = 4, kSizeBattleship = 90, kSizeLeast = 0.14f; // m (measured in a world, 20 Dec 2026: a Liberty dreadnought 87, a cruiser 33, a Rheinland gunboat 18, a Clydesdale 8)
inline float SeverityOf(float part) { return std::clamp(std::sqrt(std::max(part, 0.0f) / kTypical), kSeverityLeast, kSeverityMost); }
inline float SizeOf(float x, float y, float z)
{
    const float mean = std::cbrt(std::max(x * y * z, 1e-3f)), part = std::clamp(std::log(mean / kSizeFighter) / std::log(kSizeBattleship / kSizeFighter), 0.0f, 1.0f);
    return 1 - (1 - kSizeLeast) * part * part * (3 - 2 * part);
}

// ---- the lean. What turns, aims and drifts ask for now (the rows' `lean`, -1..1) is a part of it; the rest is a side it has been carried to: as far as
// the turn leans, and no turn, no move, so it stays where the last turn left it (OW 2369): a gentle one a little aside, a hard one far, and a gentle one after
// a hard one the same way changes nothing.
constexpr float kLeanStays = 0.65f;                     // the part of it that stays
constexpr float kLeanRate = 3.2f, kLeanSoon = 2.0f;     // 1/s from half a lean on, nine tenths of the way over in .7 s; less in proportion under it
constexpr float kLeanAside = 0.30f, kLeanRoll = 3.2f;  // the whole: the ship's move, a share; degrees the picture is banked into the turn
constexpr float kLeanNine = 0.45f, kLeanDamp = 0.85f;
constexpr float kSwayNine = 0.42f, kSwayDamp = 0.3f, kSwayMost = 2.2f; // a blow's rocking: two or three swings, over in a second; degrees
constexpr float kLeaveSway = 3.4f;                                      // ... at the most for a lane cut short (OW 2400)

// The sums' ceilings. Aside the game's own swing (.33 to .40 H in a full turn) counts in it.
constexpr float kAsideMost = 0.58f, kJerkSide = 0.10f, kJerkAhead = 0.40f;
constexpr float kViewMost = 0.6f;    // degrees: what the racing game's mod adds up to at the most (its file; .33 in the film), the maintainer's upper bound (OW 2282)
constexpr float kPlaceMost = 0.022f; // a share
constexpr float kTiltMost = 0.5f, kRollMost = 5.3f; // degrees: the shake's roll; all of the roll
constexpr float kWidest = 77;     // degrees, half the view: past it a player's own wide field of view is not widened further
constexpr float kSideTurns = 25;     // a drift keeps its side as long as it lasts (past these degrees, its dead zone): a spin does not take the ship across

inline float Curve(const Range& c, float in)
{
    const float up = std::clamp((in - c.dead) / (c.full - c.dead), 0.0f, 1.0f);
    const float s = up * up * (3 - 2 * up);
    return in <= c.past ? s : s * (1 + (c.least - 1) * std::clamp((in - c.past) / (c.end - c.past), 0.0f, 1.0f));
}
constexpr float kNineTimes = 3.89f; // nine tenths of a step with no overshoot take this many of a spring's own times (1 / its rate)
// One spring, worked out exactly over dt: the same path at 30, 60 and 144 frames.
struct Spring
{
    float at = 0, speed = 0;
    // `nine`: s to nine tenths of a step with no overshoot
    void Step(float to, float nine, float damp, float dt)
    {
        const float w = kNineTimes / nine, d = at - to;
        if (damp >= 1)
        {
            const float e = std::exp(-w * dt), n = speed + w * d;
            at = to + (d + n * dt) * e, speed = (speed - w * n * dt) * e;
            return;
        }
        const float a = damp * w, r = w * std::sqrt(1 - damp * damp), e = std::exp(-a * dt), c = std::cos(r * dt), s = std::sin(r * dt);
        const float b = (speed + a * d) / r;
        at = to + e * (d * c + b * s);
        speed = e * (speed * c - (a * b + r * d) * s);
    }
};
// The speed that throws such a spring (damp under 1) from rest to `most` and no further.
inline float Strike(float most, float nine, float damp)
{
    const float w = kNineTimes / nine, r = std::sqrt(1 - damp * damp);
    return most * w * std::exp(damp / r * std::atan2(r, damp));
}

// ---- the frame a push ahead or back acts in (OW 2636): the camera's own. Every change of it is free of the ship at first, as it comes, as it goes and on top
// of one that is held; the tether takes what stays of it, late: its clock (Move's, kLevelNine) stands still while the camera moves. So a kick is over before
// the tether has any of it, and what is held ends where the tether has it.
struct Free
{
    Spring tied; // the part of the push the tether has
    float Step(float push, float nine, float dt, bool snap)
    {
        if (snap)
            tied = {push, 0};
        tied.Step(push, nine, 1, dt);
        return push - tied.at;
    }
};

// ---- 3. the jerk: at its peak after 24 ms, the second picture of 60 a second, back by 75 (the racing game's crash springs: 55 ms to the peak). Kicks one way
// that met each other would add up to a lean, so one ends before the next: a hit from the side a kick still goes to (kWorn of its strength left, about 90 ms)
// adds its burst of the shake alone, and fire from one side is ten kicks a second at the most, each back home. Another side, or a heavier weapon, comes through.
constexpr float kJerkNine = 0.08f, kJerkDamp = 0.55f, kWorn = 0.4f, kWornFades = 0.1f;
// ---- 5. the shake: irregular, smooth between random points, `rate` and 1.47 times as many of them a second, which never fall in step: at 30 20 changes of side
// a second, as the racing game's camera filmed by the same measure (18 to 28). By time alone, so the same at any frame rate. About -1..1.
constexpr float kRate = 30, kRateToo = 1.47f, kBurstFades = 0.09f, kViewFades = 0.35f; // (s: a hit's, in the place; an engine's, a ring's, a jump's, in the view)
inline float Points(double at, unsigned seed)
{
    const double whole = std::floor(at);
    const auto point = [seed](unsigned i) {
        unsigned h = (i * 0x9E3779B1u) ^ (seed * 0x85EBCA77u);
        h ^= h >> 15, h *= 0x2C1B3C6Du, h ^= h >> 12, h *= 0x297A2D39u, h ^= h >> 15;
        return static_cast<float>(h & 0xFFFF) / 32767.5f - 1;
    };
    const unsigned i = static_cast<unsigned>(static_cast<long long>(whole));
    const float f = static_cast<float>(at - whole), a = point(i), b = point(i + 1);
    return a + (b - a) * (f * f * f * (f * (f * 6 - 15) + 10));
}
inline float Noise(double t, unsigned seed, float rate = kRate)
{
    return std::clamp(0.8f * Points(t * rate, seed) + 0.6f * Points(t * rate * kRateToo, seed + 101), -1.0f, 1.0f);
}

struct In
{
    float speed = -1; // m/s, along a lane what it moves at; -1: not read, or a jump has the ship (the line stays where it was)
    float change = 0; // its change, m/s a second (PushOf); 0 round a knock, which is the jerk's, and where the game sets the speed by hand (a jump, a lane's end)
    float back = 0;   // m/s of it against the nose
    Marks marks;
    bool out = false;   // on the way out of a lane or a jump (kOutWideNine)
    bool crash = false; // a collision threw the ship in this picture: such a way out too
    bool eased = false; // the player ended cruise in this picture (kEasedPush)
    float pull = 0;     // the way into a jump (PullOf), 1 in its tunnel; on the way out what is left of it (1 - HomeOf), until kArrive
    float size = 1;     // SizeOf this ship: of every blow that hurts
    float strength = 1; // of the jerks, the shakes, the lean and the roll, nothing else (the calm setting: kCalm)
    float value[kGiven] = {}; // by Cause; the turns and the slips signed, the others from 0 up
    float side[kGiven];       // -1..1, right positive
    Vec blow[kBlows];
    float blind = 0; // a hit whose side is not known: its burst of the shake, no way to go
    float fall = -1; // in a jump's tunnel the part of its own time gone, 1 past the flash (kAwayAll); -1: not known, by seconds (kAwayRate)
    float chargeTime = 0; // s the cruise engine's charge takes, its own (kChargeLets); 0: not known, the row's clock
    In() { std::fill(std::begin(side), std::end(side), 1.0f); }
};
struct State
{
    Spring steady[kSteadies], far, wide, dolly, dollyView, pushFar, pushWide, jerk[3], lunge, sway, lean;
    Spring run, runView;                    // the lag behind a ship that speeds up
    float steps = 1, push = 0, loss = 0;    // where the line goes; the push, fading; the last picture's loss of speed, as felt
    bool known = false, gains = false;      // `steps` was read; the ship speeds up (kGains)
    float out = 0;                          // how far the clocks of the way out stand, 1..0
    float easedFor = 0, easedPart = kEasedPush; // s left of a cruise or an afterburner let go, and the part of its push that is felt
    bool burns = false;                     // the last picture's afterburner
    Spring zoom;                            // the blows' dolly
    Spring away;                            // how far the camera has fallen back in a tunnel (the distance's logarithm)
    float tunnel = 0, fell = 0;             // s in it; `away` as it ended
    float cut = 0;                          // s left until the throw of a ride cut short is given (kCutWaits, kCutOver)
    Spring level, raise;                    // Move's: the ship's height in the picture (a share of the screen), under 0; the causes' own part (Out::up)
    float ahead = 0, rushes = 0;            // ... the last picture's distance (m), how fast it goes (its logarithm, 1/s)
    float leant = 0;                        // the side the lean has been carried to, -1..1
    Vec worn;                               // the last hit's kick, its way and strength, fading
    float view = 0, place = 0, tilt = 0;    // the shake's bursts, fading
    Spring pass, across, dip;               // Move's
    Free freeFar, freeWide;                 // ... how much of the pushes the tether has, of the distance and of the view
    float driftSide = 0, passSide = 1;
    float off = 0;                          // how far off the crosshair the ship stood last (share): the camera off a tunnel's middle
    double clock = 0;                       // s, the shake's
    bool fresh = true;                      // nothing stepped yet: the first frame stands where its causes put it
};
struct Out
{
    float line = 1;           // the distance the speed and the dolly ask for, a part of the rest's: where the height belongs to
    float far = 1;            // the same with a blow's dolly in it
    float near = 1;           // the push's factor on it
    float wide = 0;           // the view's tangent grows by this part
    float opens = 0;          // the logarithm of what a push has of it
    float aside = 0, up = 0;  // the ship's move, a share, right and up positive
    float roll = 0;           // degrees the camera is rolled to the right about its axis, the shake's part in it
    Vec jerk;                 // the camera's: right and up a share, ahead the logarithm of the distance
    float view[2] = {};       // degrees the view turns, right and up: the shake
    float place[2] = {};      // the shake, shares of the ship's place
    float viewMost = 0, placeMost = 0; // the shake's range now
};
struct Given // all a picture gives the law (Life, then Move)
{
    In in;
    Ship now, rest;
    View v;
    float dt = 0;
    bool snap = false;
};
// The angle (degrees) and the side (-1..1) at which `to` stands off the view's axis.
inline float Off(const Vec& to, float* side)
{
    const float flat = std::hypot(to.x, to.y);
    *side = flat > 1e-3f ? to.x / flat : 0.0f;
    return std::atan2(flat, to.z) * 57.29578f;
}
// How far the ship flies backwards by its own engine, 0..1: under its full reverse speed, not a spin at speed with the engine off.
inline float Backing(const In& in)
{
    const float top = in.marks.reverse;
    if (!(in.back > 0 && top > 1 && in.speed > 0))
        return 0;
    const float part = std::min(in.back / in.speed, 1.0f);
    return part * part * std::clamp(2.2f - in.speed / top, 0.0f, 1.0f);
}
// The flight in the view (m/s; In::marks first): speed and drift. Nothing of a drift under kDrifts of the ship's full speed, all of it at that (Life), none in reverse.
constexpr float kDrifts = 0.375f;
inline void Flight(In& in, const Vec& flight)
{
    in.speed = Length(flight), in.back = std::max(-flight.z, 0.0f);
    in.value[kDrift] = in.speed > kDrifts * in.marks.full && Backing(in) < 0.5f ? Off(flight, &in.side[kDrift]) : 0.0f;
}
// Where the line goes. In a lane evenly with the speed, which the game adds and takes off evenly: by the marks the run-up would be told in its first second, and
// nearly all of the way out in its last tenth.
inline float StepsFor(const In& in)
{
    const Marks& m = in.marks;
    if (in.value[kLane] > 0 && in.speed > m.full && m.lane > m.full)
        return 1 + (kLaneSteps - 1) * std::min((in.speed - m.full) / (m.lane - m.full), 1.0f);
    const float by = Backing(in);
    return (1 - by) * StepsOf(in.speed, m) - by * std::min(in.back / std::max(m.reverse, 1.0f), 1.0f);
}
constexpr float kCalm = 0.5f; // In::strength on the calm setting
inline float Lively(float strength) { return std::clamp((strength - kCalm) / (1 - kCalm), 0.0f, 1.0f); } // the part of what the full setting alone has
inline float Fade(float seconds, float dt) { return std::exp(-std::max(dt, 0.0f) / seconds); }
// The blows on their springs. Evenly with the strength, so one knock spread over three frames is one knock.
inline void Struck(State& st, const In& in, float dt)
{
    const float worn = Fade(kWornFades, dt);
    st.worn.x *= worn, st.worn.y *= worn, st.worn.z *= worn;
    st.view *= Fade(kViewFades, dt), st.place *= Fade(kBurstFades, dt), st.tilt *= Fade(kBurstFades, dt);
    float* const at[3] = {&st.jerk[0].speed, &st.jerk[1].speed, &st.jerk[2].speed};
    const float most[3] = {Strike(kJerkSide, kJerkNine, kJerkDamp), Strike(kJerkSide, kJerkNine, kJerkDamp), Strike(kJerkAhead, kJerkNine, kJerkDamp)};
    constexpr float kThrow = 2.71828f * kLungeRate; // the speed that takes the lunge to 1
    Vec leave = in.blow[kLeave - kValues];
    float given = 1; // (the part of it that falls into this step)
    if (leave.z > 1)
        st.cut = kCutWaits + kCutOver, leave = Vec();
    if (st.cut > 0)
    {
        const float before = std::min(st.cut, kCutOver);
        st.cut = std::max(st.cut - dt, 0.0f), given = (before - std::min(st.cut, kCutOver)) / kCutOver;
        leave.z = given > 0 ? kCutShort : 0.0f;
    }
    for (const Blow& b : kBlow)
    {
        const float rocks = Strike(b.in == kLeave ? kLeaveSway : kSwayMost, kSwayNine, kSwayDamp);
        if (b.in == kGlance && b.from == 0)
            st.place = std::max(st.place, std::min(in.blind * in.size * in.strength * b.place, kPlaceMost));
        const Vec& blow = b.in == kLeave ? leave : in.blow[b.in - kValues];
        const float size = Length(blow);
        if (!(size > b.from))
            continue;
        const float way[3] = {blow.x / size, blow.y / size, blow.z / size};
        const float whole = (size - b.from) / b.full * in.strength * (b.hurts ? in.size : 1.0f), much = b.in == kLeave ? whole * given : whole;
        bool kick = b.side != 0 || b.ahead != 0;
        if (kick && (b.in == kGlance || b.in == kShot))
        {
            kick = st.worn.x * way[0] + st.worn.y * way[1] + st.worn.z * way[2] < kWorn * much;
            if (kick)
                st.worn = {much * way[0], much * way[1], much * way[2]};
        }
        // (what comes mostly from ahead or behind goes that way alone, its part up and down left out as that is the greater)
        for (int a = 0; a < 3 && kick; ++a)
            *at[a] = std::clamp(*at[a] + way[a] * much * (a == 1 ? 1 - way[2] * way[2] : 1.0f) * Strike(a < 2 ? b.side : b.ahead, kJerkNine, kJerkDamp), -most[a], most[a]);
        st.push = std::clamp(st.push + b.push * much, -kPushMost, kPushMost);
        if (b.in == kLeave && size >= 1) // (the last ring passes in the same moment: its push back would eat the throw, and so would the lag behind a run-up)
            st.push = std::min(st.push, 0.0f), st.run = st.runView = Spring();
        const float most_ = (b.in == kLeave ? kLeaveMost : kLungeMost) * kThrow;
        st.lunge.speed = std::clamp(st.lunge.speed + b.lunge * way[2] * much * kThrow, -most_, most_);
        st.sway.speed = std::clamp(st.sway.speed + (way[0] < 0 ? -1 : 1) * Strike(b.sway * much, kSwayNine, kSwayDamp), -rocks, rocks);
        st.zoom.speed = std::clamp(st.zoom.speed + b.dolly * much * 2.71828f * kZoomRate, -kZoomMost * 2.71828f * kZoomRate, kZoomMost * 2.71828f * kZoomRate);
        const float burst = b.in == kLeave && st.cut > 0 ? whole * (1 - st.cut / kCutOver) : whole;
        st.view = std::max(st.view, std::min(b.view * burst, kViewMost)), st.place = std::max(st.place, std::min(b.place * much, kPlaceMost));
        st.tilt = std::max(st.tilt, std::min(b.tilt * much, kTiltMost));
    }
}
inline Out Life(State& st, const In& in, float dt, bool snap)
{
    Out o;
    if (in.value[kDrift] < kSideTurns || st.driftSide == 0)
        st.driftSide = in.side[kDrift];
    st.clock += dt;
    if (snap) // (a load, a launch, a view change: nothing that came is left, and the lean stands in the middle again)
    {
        for (Spring& s : st.jerk)
            s = Spring();
        st.lunge = st.sway = st.lean = st.zoom = Spring();
        st.push = st.view = st.place = st.tilt = st.out = st.easedFor = st.leant = st.loss = st.cut = 0, st.worn = Vec();
    }
    // what lasts. (What the speed makes of itself, the lag and the loss, is the last picture's)
    float value[kValues];
    std::copy(std::begin(in.value), std::end(in.value), value);
    value[kUnderWay] = in.speed >= 0 ? std::max(st.known ? st.steps : StepsFor(in), 0.0f) : 0.0f, value[kGain] = snap ? 0.0f : st.run.at;
    const bool unarmed = in.value[kCruise] > 0 || in.value[kLane] > 0;
    value[kLoss] = st.loss;
    const double t = st.clock;
    const float lively = Lively(in.strength);
    float push = 0, want = 0, drawnBy = 0, view = 0, place = 0, tilt = 0, seen[2] = {}, stirred[2] = {}, tilted = 0;
    for (int i = 0; i < kSteadies; ++i)
    {
        const Steady& c = kSteady[i];
        Spring& s = st.steady[i];
        const float v = value[c.in], side = c.in == kDrift ? st.driftSide : c.in < kGiven ? in.side[c.in] : 1.0f;
        const float fast = c.in == kDrift ? std::clamp((in.speed / std::max(in.marks.full, 1.0f) - kDrifts) / (1 - kDrifts), 0.0f, 1.0f) : 1.0f;
        const float to = Curve(c.at, std::fabs(v)) * fast * side * (v < 0 ? -1 : 1) * (c.lively ? lively : 1.0f);
        if (snap) // (the view a camera is attached from may look anywhere: no lean comes of that)
            s = {c.does.lean != 0 ? 0.0f : to, 0};
        else if (std::fabs(to) > std::fabs(s.at))
            s.Step(to, c.clock.grow, c.clock.damp, dt);
        else
            s.Step(to, c.in == kCharge && in.chargeTime > 0 ? std::clamp(kChargeLets * in.chargeTime, kChargeLetsLeast, kChargeLetsMost) : c.clock.ease, 1, dt);
        const float much = std::fabs(s.at);
        push += c.does.push * much, want += c.does.lean * s.at, drawnBy += c.does.dolly * much;
        o.aside += c.does.aside * s.at, o.up += c.does.up * s.at, o.roll += c.does.roll * s.at * in.strength;
        // the shakes, each at its own pace; the slow ones move the ship and the picture as a cause does
        const Shake& k = c.shakes;
        const unsigned seed = 11 + 7 * i;
        const float way[2] = {Noise(t, seed, k.rate), Noise(t, seed + 1, k.rate)}, about = Noise(t, seed + 2, k.rate);
        if (k.rate < kSlowRate)
        {
            o.aside += k.place * much * way[0] * in.strength, o.up += k.place * much * way[1] * in.strength, o.roll += k.tilt * much * about * in.strength;
            continue;
        }
        view += k.view * much, place += k.place * much, tilt += k.tilt * much, tilted += k.tilt * much * about;
        for (int a = 0; a < 2; ++a)
            seen[a] += k.view * much * way[a], stirred[a] += k.place * much * way[a];
    }
    // the lean: carried over by what asks for it now, else left where it is; a jump draws all to the middle
    want = std::clamp(want, -1.0f, 1.0f);
    const float over = st.leant * want > 0 && std::fabs(st.leant) > std::fabs(want) ? st.leant : std::clamp(want, -1.0f, 1.0f);
    st.leant = (over + (st.leant - over) * std::exp(-kLeanRate * std::min(kLeanSoon * std::fabs(want), 1.0f) * dt)) *Fade(0.5f, dt * std::clamp(in.pull, 0.0f, 1.0f));
    if (!snap)
        st.lean.Step((kLeanStays * st.leant + (1 - kLeanStays) * want) * (1 - std::clamp(in.pull, 0.0f, 1.0f)), kLeanNine, kLeanDamp, dt);
    o.aside -= kLeanAside * st.lean.at * in.strength, o.roll += kLeanRoll * st.lean.at * in.strength;
    // what came
    const bool burns = in.value[kBurner] > 0, letGo = st.burns && !burns && !in.out; // (into cruise or a lane: no loss of speed, so nothing to ease)
    st.burns = burns && !snap;
    if (in.eased || letGo)
        st.easedPart = in.eased ? kEasedPush : kBurnerPush;
    st.easedFor = in.crash ? 0.0f : in.eased || letGo ? kEasedFor + kEasedHolds : std::max(st.easedFor - dt, 0.0f);
    const float eased = std::min(st.easedFor / kEasedFor, 1.0f);
    if (!snap)
    {
        const float faded = st.push * Fade(st.push < 0 ? kSlowFades + (kEasedFades - kSlowFades) * eased : kPushFades, dt);
        const float felt = in.out || in.crash || in.speed < 0 ? 0.0f : (1 - Backing(in)) * (1 - st.out) * (1 - (1 - st.easedPart) * eased) * SlowPush(in.change, in.marks);
        st.loss = -felt, st.push = felt < std::min(faded, -0.1f) ? felt : faded;
    }
    Struck(st, in, snap ? 0 : dt);
    // the line, the lag and the push, the view before the distance
    if (in.speed >= 0)
    {
        const float steps = StepsFor(in), up = snap || in.out || in.crash || !st.known ? 0.0f : std::max(steps - std::max(st.steps, st.out > 0 ? st.far.at : 0.0f), 0.0f);
        // (out of reverse: from a stand; on the way out of a lane or a jump: only what is faster than the place the camera still stands in)
        st.steps = steps, st.known = true, st.gains = up > kGains * dt;
        st.run.speed += 2.71828f * kRunBack * up, st.runView.speed += 2.71828f * kRunViewBack * up;
        st.out = snap ? 0.0f : in.out || in.crash ? 1.0f : std::max(st.out - dt / (up > kOutEndsAt * dt ? kOutEnds : kOutFades), 0.0f);
    }
    if (snap)
        st.run = st.runView = Spring();
    else
        st.run.Step(0, kNineTimes / (st.gains ? kRunBack : kRunHome), 1, dt), st.runView.Step(0, kNineTimes / kRunViewBack, 1, dt);
    st.run.at = std::min(st.run.at, kRunMost), st.runView.at = std::min(st.runView.at, kRunMost);
    push = std::clamp(push + st.push + kBackPush * std::min(st.steps, 0.0f), -kPushMost, kPushMost);
    const auto between = [](float a, float b, float part) { return a + (b - a) * part; };
    const float pushNine = between(kFarNine, kEasedNine, eased), viewNine = between(kWideNine, 0.7f * kEasedNine, eased);
    const float farNine = between(pushNine, kOutFarNine, st.out), wideNine = between(viewNine, kOutWideNine, st.out);
    // (the dolly: both clocks one on the way in, so the ship keeps its size; on the other side the view closes before the camera is back)
    const bool drawn = in.pull >= st.dolly.at;
    const float homeFar = drawn ? kPullNine : std::max(kPullDrops, farNine), homeWide = drawn ? kPullNine : kPullDrops;
    // (the tunnel's way back, and the way out of it: there the pull alone says where all of it stands)
    const bool tunnel = in.value[kTunnel] > 0, home = !tunnel && st.tunnel > 0 && in.pull > 0 && !snap;
    st.tunnel = tunnel ? st.tunnel + dt : home ? st.tunnel : 0.0f;
    const float back = tunnel ? std::log(1 + (in.fall >= 0 ? kAwayAll * std::min(in.fall, 1.0f) : std::min(kAwayRate * st.tunnel, kAwayAll))) : 0.0f;
    if (snap)
        st.away = {back, 0};
    else if (!home)
        st.away.Step(back, kAwayNine, 1, dt), st.fell = st.away.at;
    if (home)
    {
        const float left = std::min(in.pull, st.dolly.at), rate = dt > 0 ? (st.dolly.at - left) / dt : 0.0f;
        st.away = {st.fell * left, 0}, st.dolly = st.dollyView = {left, 0};
        // (all the camera's speed is the throw's, so nothing halts as the ship does)
        st.lunge = {kRunUp * (1 - left), rate * (kRunUp + st.fell + std::log(kPullFar))};
        st.sway.Step(0, kSwayNine, kSwayDamp, dt);
    }
    else if (snap)
        st.far = st.wide = {st.steps, 0}, st.pushFar = st.pushWide = {push, 0}, st.dolly = st.dollyView = {in.pull, 0};
    else
    {
        st.far.Step(st.steps, farNine, 1, dt), st.pushFar.Step(push, pushNine, 1, dt), st.dolly.Step(in.pull, homeFar, 1, dt);
        st.wide.Step(st.steps, wideNine, 1, dt), st.pushWide.Step(push, viewNine, 1, dt), st.dollyView.Step(in.pull, homeWide, 1, dt);
        st.lunge.Step(0, kNineTimes / kLungeRate, 1, dt), st.sway.Step(0, kSwayNine, kSwayDamp, dt), st.zoom.Step(0, kNineTimes / kZoomRate, 1, dt);
    }
    // (the causes' own dolly and a jump's: the more of the two, never the sum)
    const float drawnIn = std::min(std::log(kPullFar) * st.dolly.at, std::log(kDrawnFar) * drawnBy), opened = std::max(std::log(kPullWide) * st.dollyView.at, std::log(kDrawnWide) * drawnBy);
    const float nearer = std::pow(LineAt(st.far.at, kLineLively).far, lively), wider = std::pow(LineAt(st.wide.at, kLineLively).wide, lively);
    o.line = LineAt(st.far.at).far * nearer * std::exp(drawnIn), o.far = o.line * std::exp(std::log(kDrawnFar) * st.zoom.at + st.away.at);
    o.near = std::exp(kPushFar * st.pushFar.at + kRunFar * st.run.at + kRunLivelyFar * lively * std::min(st.run.at, kRunLivelyMost) - st.lunge.at);
    o.opens = kPushWide * st.pushWide.at + kRunWide * st.runView.at + kRunLively * lively * std::min(st.runView.at, kRunLivelyMost);
    o.wide = LineAt(st.wide.at).wide * wider * std::exp(opened + std::log(kDrawnWide) * st.zoom.at + o.opens) - 1;
    const float shrunk = std::log(o.far * o.near * (1 + o.wide)) - st.away.at;
    o.near *= std::exp(Under(shrunk, -std::log(kSmallest), kSmallSoft) - shrunk);
    // the jerk
    for (Spring& s : st.jerk)
        s.Step(0, kJerkNine, kJerkDamp, dt);
    o.jerk = {st.jerk[0].at, st.jerk[1].at, st.jerk[2].at};
    // the shake: the causes' own, scaled together to the ceiling, and what a burst has over them
    const float works = in.strength * (unarmed ? 1 + std::clamp(st.run.at / kRushAt, 0.0f, 1.0f) : 1.0f), least = 1e-6f;
    const float viewed = std::min(view * works, kViewMost), placed = std::min(place * in.strength, kPlaceMost), rolled = std::min(tilt * in.strength, kTiltMost);
    o.viewMost = std::max(viewed, st.view), o.placeMost = std::max(placed, st.place);
    for (int a = 0; a < 2; ++a)
    {
        o.view[a] += seen[a] * viewed / std::max(view, least) + (o.viewMost - viewed) * Noise(t, 1 + a);
        o.place[a] = stirred[a] * placed / std::max(place, least) + (o.placeMost - placed) * Noise(t, 3 + a);
    }
    o.roll += st.sway.at + tilted * rolled / std::max(tilt, least) + (std::max(rolled, st.tilt) - rolled) * Noise(t, 5);
    o.roll = std::clamp(o.roll, -kRollMost, kRollMost);
    return o;
}

// ---- the pace of the game's own swing. Its solver (0x518F20) takes at most `most` of the angle left a CALL (+0x1D8, .04) and lets the
// turn's rate grow by at most `grow` a call (+0x1D4, .05), never by dt: nine tenths of the swing take 1 s at 60 frames a second, .33 s at 270
// (measured). Its shape is right, so these two alone are set for the length of one call: at any frame rate what the game does at `pace`.
constexpr float kSwingPace = 90; // frames a second: nine tenths in .7 s, as the racing film's car goes aside (.5 to .7)
struct Pace
{
    float most, grow;
};
// `share` 0..1: how much of it is ours, the rest the game's own (a setting or a scene on its way in).
inline Pace PaceOf(const Pace& own, float dt, float pace, float share = 1)
{
    const float calls = std::pow(std::clamp(dt * pace, 1e-3f, 30.0f), share);
    return {own.most > 0 && own.most < 1 ? 1 - std::pow(1 - own.most, calls) : own.most, own.grow * calls};
}

// ---- the speed's change (In::change), m/s a second: each frame's own, smoothed over kPushWindow. One frame's alone is a difference of two
// floats by a tiny dt: at 1000 frames a second the last digit of 300 m/s is 0.03 m/s a second, and a step of the world between frames far more.
constexpr float kPushWindow = 0.015f; // s: under a frame at 60, so nothing waits for it
inline float PushOf(float last, float change, float dt)
{
    const float e = std::exp(-std::max(dt, 0.0f) / kPushWindow);
    return last * e + change * (dt > 1e-5f ? (1 - e) / dt : 1 / kPushWindow);
}

// ---- in and out: a setting switched in flight, or the game's camera back after another mod's, comes and goes over kSwitch seconds.
constexpr float kSwitch = 0.6f;
inline float Smooth(float t) { return t * t * (3 - 2 * t); } // 0..1, at rest at both ends (the bars of a scene move evenly)
struct Share
{
    float at = 0; // 0..1, even in time
    float Step(bool on, float dt, bool snap)
    {
        at = snap ? (on ? 1.0f : 0.0f) : std::clamp(at + (on ? dt : -dt) / kSwitch, 0.0f, 1.0f);
        return Smooth(at);
    }
};

// ---- another mod on the camera. The game writes the place in two spots only, the attach and the update, both straight from the solver
// (docs\game\flight.md), so one found changed was changed by someone else. One frame proves nothing to act on: kOthers seconds of them in a row
// (three at the least) do, and after kQuiet seconds without one FLvibed is back.
constexpr float kOthers = 0.16f, kQuiet = 5;
struct Watch
{
    bool aside = false;
    int seen = 0;
    float since = 0, quiet = 0;
    // true: `aside` has changed with this frame
    bool Step(bool other, float dt)
    {
        seen = other ? seen + 1 : 0, since = other ? since + dt : 0, quiet = other ? 0 : quiet + dt;
        if (aside ? quiet < kQuiet : seen < 3 || since < kOthers)
            return false;
        aside = !aside, seen = 0, since = quiet = 0;
        return true;
    }
};

// ---- the way past the crosshair: a dive swings the ship up over it. It is not held back; it goes round, aside by as much as its own
// width asks while it is that high, on a soft spring, to the side it already leans to.
constexpr float kPassNine = 0.26f, kPassTurn = 0.10f; // and it changes sides only once the swing stands this far (share) on the other
// How far aside (share) the crosshair is clear of a ship `y` above it, rx by ry about its middle; 0 while its edge stands clear of it, so
// nothing at rest or in a steady boost.
inline float PassOf(float y, float rx, float ry)
{
    const float u = std::fabs(y) / (1.15f * (ry + 0.4f * kClear));
    return u >= 1 ? 0.0f : (rx + kClear) * std::pow(1 - u * u, 0.8f);
}
// Where the ship changes sides at the crosshair's own height it goes round under it, not through it: down to the clear ellipse's lower half. Aside
// it follows a tenth of a second behind (kAcrossNine), so it is down before it is there (a filmed chase: .08 s on the crosshair without, 0 with).
constexpr float kDipNine = 0.18f, kDipMost = 1.3f, kAcrossNine = 0.2f;
inline float DipOf(float x, float y, float rx, float ry, float clear = kClear)
{
    const float a = rx + kClear, b = ry + clear, u = std::fabs(x) / a;
    return u >= 1 ? 0.0f : std::clamp(y + b * std::sqrt(1 - u * u), 0.0f, kDipMost * b) * std::min(1.0f, (1 - u) / 0.35f);
}

// ---- inside a jump tunnel. Its back is open and, as the ship goes in, right behind it: a camera thrown further back saw past the rim (bare blue
// and white in the corners, .45 s, filmed). So there the distance ends where the screen's corner would meet the rim, whatever the ship's size, and
// before the camera stands in the tunnel's wall; a ship too big for that has its view narrowed as well.
constexpr float kRimSafe = 0.9f;                       // of the radius: the rim has twelve sides, its path bends a little
constexpr float kRimSoft = 0.12f;                      // of the distance: there it slows down before the end
constexpr float kTightMost = 0.22f;                    // the part of the view it may take
inline float Corner(const View& v, float wide) { return v.tan * (1 + wide) * std::hypot(0.5f, v.half); } // metres off the axis a metre ahead
// `off`: the camera's way off the tunnel's middle, metres a metre of distance.
inline float RimFar(const View& v, float off, float wide)
{
    const float r = kRimSafe * v.rim.radius, c = Corner(v, wide);
    return std::min((r + v.rim.behind * c) / (off + c), off > 1e-3f ? r / off : kNever);
}
inline float RimWide(const View& v, float off, float z, float wide)
{
    if (!v.rim.on || !(v.rim.radius > 0))
        return v.rim.on ? std::min(wide, 0.0f) : wide;
    if (z <= v.rim.behind)
        return wide;
    return std::min(wide, std::max(std::max(kRimSafe * v.rim.radius - off * z, 0.0f) / ((z - v.rim.behind) * Corner(v, 0)) - 1, -kTightMost));
}

// ---- the move of the camera's place (right, up, ahead) for one frame, beside the game's own swing.
// The distance is ours: the game's own (speed x .05 and a slack that grows with the speed and is dropped the moment it falls) pumped for a second.
// Held, it is no nearer than where the hull's height fills the window between the crosshair's clear line and the arch; a moment's push or jerk may pass
// that by a part (kPastFits), the hull itself never.
constexpr float kOutside = 1.5f; // the camera stays this far (m) outside the hull: the one hard limit
constexpr float kNearest = 0.5f, kPastFits = 0.72f, kNearSoft = 0.08f;
constexpr float kRise = 0.5f;    // further back the ship stands nearer the crosshair, by this power of the distance (1: a camera that only backs away; 0: not at all)
constexpr float kRoomAside = 0.12f; // a share: less room than this beside the middle is none
constexpr float kJerkClear = 0.3f; // of the clear line is left when a hit from above takes the camera down, so the ship up, and while the camera jerks
// ---- the height (OW 2393). A push goes along the camera's own axis (Free); the line, a dolly and the tunnel along its line to the ship, which grows and shrinks
// where it stands in the picture. What the new distance asks of the height comes after the motion, on a soft clock of its own which stands still the faster the
// distance changes. Only the limits push at once, and what they pushed away comes back as late.
constexpr float kLevelNine = 0.7f;   // s to nine tenths, the camera still
constexpr float kLevelCalm = 0.22f;  // the distance's logarithm a second at which the clock goes at half its pace; at four times that hardly at all
constexpr float kRaiseNine = 0.12f;  // the same for what a climb or a slide up asks of it, which has its own clocks
constexpr float kLevelWaits = 0.2f; // s the fastest of a motion fades over: at the turn of a jerk, where it stands for a moment, nothing comes loose
constexpr float kFrame = 0.45f;     // a share of the picture either way: a push grows the ship toward its edge, no further than this
// A place in the picture (share) grown away from the crosshair `by` times, slower from half its way to an end on.
inline float Grown(float at, float by, float lo, float hi)
{
    const float way = at * (by - 1), room = std::max(way > 0 ? hi - at : at - lo, 0.0f), goes = Under(std::fabs(way), room, 0.5f * room);
    return at + (way > 0 ? goes : -goes);
}
// `now`: the ship as the game's camera shows it; `rest`: as it shows it at rest, no speed and no swing.
inline Vec Move(State& st, const Ship& now, const Ship& rest, const View& v, const Out& o, float dt, bool snap)
{
    Vec m;
    const float z0 = now.mid.z, still = rest.mid.z, open = 1 + o.wide;
    if (z0 < 1 || still < 1) // (the ship is not ahead of the camera: left as it is)
        return m;
    const float clear = kClear * open, low = v.low * open; // (on the screen, whatever the view is now)
    const float t = clear * v.tan, b = low * v.tan, hull = ReachAhead(now) + kOutside, fits = (Reach(now, t) + Reach(now, b)) / (b - t);
    const float held = Over(still * o.far, std::max(fits, hull), kNearSoft * still), least = std::max({kPastFits * std::min(fits, held), kNearest * still / std::max(open, 1.0f), hull});
    const auto reach = [&](float near, float jerk) {
        const float far_ = std::max(Over(held * near, least, kNearSoft * still) * std::exp(-jerk), std::max(0.9f * least, hull));
        if (!v.rim.on)
            return far_;
        const float far = v.rim.radius > 0 ? RimFar(v, st.off * v.tan, o.wide) : still; // (a tunnel that could not be read: no further than the rest)
        return std::max(Under(far_, far, kRimSoft * far), hull); // (outside the hull last of all: a hull too long for the tunnel shows its back's edge instead)
    };
    const float z = reach(o.near, o.jerk.z);
    // the clock of what comes after a motion
    const bool first = snap || !(st.ahead > 0);
    st.rushes = first ? 0.0f : dt > 0 ? std::max(std::fabs(std::log(z / st.ahead)) / dt, st.rushes * Fade(kLevelWaits, dt)) : st.rushes;
    const float part = st.rushes / kLevelCalm, calm = dt / (1 + part * part);
    st.ahead = z;
    // the push goes along the camera's own axis (OW 2636): beside it and up or down the camera stays where the tether has it at the distance without the push
    const float grows = std::exp(st.freeFar.Step(std::log(reach(1, 0) / z), kLevelNine, calm, first)), tied = z * grows;
    const float seen = open / std::exp(st.freeWide.Step(o.opens, kLevelNine, calm, first));
    // the height: the rest's own by the line's distance and in the window, reached as the camera comes to rest; and the game's swing from it
    const float under_ = v.low * seen, over_ = kJerkClear * kClear * seen;
    const float rx = ReachRight(now) / (tied * v.tan), ry = Reach(now, 0) / (tied * v.tan);
    const float steady = std::max(Over(still * o.line, std::max(fits, hull), kNearSoft * still), hull), tall = Reach(now, 0) / (steady * v.tan);
    const float goes = std::min(std::max(rest.mid.y / (still * v.tan) * std::pow(still / steady, kRise), tall - under_), -(tall + kClear * seen)) / seen;
    if (first)
        st.level = {goes, 0};
    else if (dt > 0)
        st.level.Step(goes, kLevelNine, 1, calm), st.raise.Step(o.up, kRaiseNine, 1, calm);
    if (snap)
        st.raise = {o.up, 0};
    const float base = std::min(std::max(st.level.at * seen, ry - under_), -(ry + over_));
    if (base != st.level.at * seen)
        st.level = {base / seen, 0};
    const float x0 = now.mid.x / (z0 * v.tan), y0 = base + (now.mid.y - rest.mid.y) / (z0 * v.tan);
    const float y = y0 + Hold(y0 + st.raise.at, ry - under_, -(ry + over_)) - Hold(y0, ry - under_, -(ry + over_)); // (a cause's own height stays in the window)
    // aside: no part of the hull past the picture's edge, the game's own swing counted, on any screen (a hull too big for that: the swing alone, as it is)
    const float edge = v.half * seen * v.tan, right_ = (edge * tied - ReachSide(now, edge)) / (tied * v.tan), left_ = (ReachSide(now, -edge) - edge * tied) / (tied * v.tan);
    const float hi = std::min(right_, kAsideMost), lo = std::max(left_, -kAsideMost);
    const float x = hi > kRoomAside && lo < -kRoomAside ? Hold(x0 + o.aside, lo, hi) : x0;
    const float need = PassOf(y, rx, ry);
    if (std::fabs(x) > (need > 0.02f ? kPassTurn : 0.01f))
        st.passSide = x < 0 ? -1.0f : 1.0f;
    if (snap)
        st.pass = {need * st.passSide, 0};
    else
        st.pass.Step(need * st.passSide, kPassNine, 1, dt);
    const float p = st.pass.at, way = std::hypot(x, p) + std::fabs(x);
    const float to = way > 1e-4f ? x + p * std::fabs(p) / way : x; // (the same side: the two as one way round)
    if (snap)
        st.across = {to, 0}, st.dip = Spring();
    else
        st.across.Step(to, kAcrossNine, 1, dt);
    const float at = st.across.at;
    // (on its way to the other side: as at the middle; the swing already over there, the way round not yet: as far as it is over)
    const float under = kClear * (kJerkClear + (1 - kJerkClear) / (1 + std::pow(st.rushes / kLevelCalm, 2.0f))); // (a jerk's growing hull is not a way over)
    float dip = std::max(DipOf(to, y, rx, ry, under), DipOf(at, y, rx, ry, under));
    if (to * at < 0 || x * to < 0)
        dip = std::max(dip, DipOf(0, y, rx, ry, under) * (to * at < 0 ? 1.0f : std::min(1.0f, std::fabs(x) / 0.05f)));
    if (!snap)
        st.dip.Step(dip, kDipNine, 1, dt);
    // The jerk and the shake, the camera's: the ship goes the other way in the picture. Neither throws it onto the crosshair: less the nearer its height is.
    const float free = 1 - std::min(1.0f, need / (rx + kClear));
    // (all above is the picture from the tether's distance; from the push's, on the same axis, the ship and its way off the crosshair have grown alike)
    const float stood = y - st.dip.at, high = ry * grows, frame = kFrame * open - high, beside = 2 * kFrame * v.half * open - rx * grows, top = -(high + kJerkClear * clear);
    const float stands = stood < 0 ? std::min(Grown(stood, grows, -frame, frame), std::max(top, stood * grows)) : Grown(stood, grows, -frame, frame);
    const float right = Grown(at, grows, -beside, beside) - free * (o.jerk.x + o.place[0]), jolt = -free * (o.jerk.y + o.place[1]);
    const float up = stands + (stands < 0 ? std::min(jolt, std::max(0.0f, top - stands)) : jolt);
    st.off = std::hypot(right, up);
    m.x = now.mid.x - right * z * v.tan;
    m.y = now.mid.y - up * z * v.tan;
    m.z = z0 - z;
    return m;
}
} // namespace chaserules
