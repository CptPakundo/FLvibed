// The way ahead as POINTS: what the navigation line draws (the maintainer's, OW "navline", rounds 4 and 5). ONE RULE for the
// whole line, with the autopilot on or off: the way OUR AUTOPILOT FLIES (OW 1070, 1084: "how our autopilot does it"): its own
// steering, avoid::Steer (the band round the bodies in its window, their berths, the side it takes), run forward from the line's
// beginning to the goal by a ship at cruise speed turning at its turn rate (Plan: the roll). So the line bends where and as the
// autopilot will, on the side it will (12 Dec, the planet at 300 m/s: the earlier tangent from a sphere 3.3 km out turned ~1 km
// before the steering did, and the ship flew 400 m off the line; the roll lies within 21-40 m of the flight, world3\proto5.py).
// THE LINE IS A THING IN SPACE (his words of 11 Dec 03:49): it does not turn with the ship, and ends at the waypoint raised by the
// height it begins at along SPACE's up (world +y: the system's plane is level, core\game\geom.h RollDeg, avoid.cpp's level plane).
// It is a FIXED PATH "like a monorail ... a guideline for how the fixed path itself should look like ... adjust itself smoothly ...
// every frame, and never bend in a way that destroys its curvature" (12 Dec 21:45), "the player ship simply being one such anchor
// point" (12 Dec 17:58); switched on at his word (17 Dec 14:33). So:
//   - the ROUTE is laid once in the world and kept (Track::route), on through the waypoints after the goal to the last; the ship's
//     heading, roll, throttle and the camera take no part in its shape: it is rolled out at the cruise speed from the ship's place,
//     and its first leg carried back past the line's beginning, so the beginning stands on it. Smoothed where it bends but never
//     off the way the ship will fly (its corners, a lane's ring and the berth round a body stay: navway.cpp Smooth);
//   - it is laid again only when it is truly wrong: another goal, a lane ridden or left, another side of a body, or its beginning
//     far off it. A route took 11-25 ms measured (94 at the most), so it is ORDERED (Track::order), laid off the game's
//     thread (Lay) and taken when it is done, a frame or two later on a PC with a processor free. Until then the line goes on as
//     it was: after a Clear (no waypoint, another system, docked, HUD 2 off) there is none, and after a new waypoint it still runs
//     to the old one; later than about 1 s it fades out (Track::light). Every change GLIDES (Begin::glide): the first frame of a
//     glide is the old shape exactly;
//   - the ship off it, it drifts back to the ship (Track::Drift);
//   - its beginning (Hang) stands behind and over the game's chase camera (his words of 12 Dec 03:13: no view of the ship sees
//     it). Only the JOIN from there onto the route is made anew every frame (Track::Join): all its turning in its first `bend` m, close to the ship (his 13 Dec 02:06 "Bend close to the ship"; a turn far down a line seen end-on is drawn
//     as a V, his 23:10 "kvetch"), then straight along the route's own way into it, eased (`lag`);
//   - the way its beginning has flown is kept and drawn: where the line WAS (Track::trail).
// Then the line as the camera sees it (See): in the camera's frame, its flat side level to space's up, banked into its own bends;
// and the stretches something stands in front of (Hide).
// Pure: no game read here (the HUD's reader: modules\hud\src\h2_navread.cpp).
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace space
{
struct Obstacle;
}

namespace navway
{
struct Ship
{
    float pos[3] = {};
    float speed = 0, turnRate = 0, radius = 0; // m/s (the speed its berths and bends are laid for), rad/s, its own radius (m)
    float now = 0;                             // m/s it flies now (the drift alone: no shape is made of it)
};
// What the way is planned from
struct Ask
{
    Ship ship;
    float goal[3] = {};      // where the line runs to (a lane: the point 10 m before its ride's start, where the autopilot aims)
    uint32_t goalId = 0;         // the object there: never gone round
    std::vector<float> rail; // the lane behind the goal, x y z a point: where its ride starts, then each ring's
    bool riding = false;     // on the lane: no plan, the way is the ship, then the rail
    // the waypoints after it, x y z a point, to the last of the list in this system, and the object at each (never gone round on its
    // own leg): the line runs on through them to its end
    std::vector<float> more;
    std::vector<uint32_t> moreIds;
};
// A body gone round: the side of it the line passes (unit, from its centre to the line's nearest point), how far round it the
// line goes within its berth (rad), at what distance
struct Side
{
    uint64_t body = 0;
    float at[3] = {};
    float arc = 0, R = 0;
};
struct Way
{
    std::vector<float> at; // x y z a point, the world's metres, from the ship to the goal, then the rail
    size_t rail = 0;       // the first point of the rail (the count: none)
    size_t now = 0;        // the ship's anchor: the points before it are the way flown (0: none flown)
    std::vector<Side> sides;
    float goal[3] = {};
    bool riding = false;
    size_t size() const { return at.size() / 3; }
};
// A route to be laid, with all it is laid from, so it is laid on any thread (Lay); Track::Step gives the order and takes the route
struct Order
{
    unsigned id = 0;      // (0: none) never the same twice
    const char* why = ""; // the reason
    bool check = false;   // only if it goes another way round the bodies than `sides`
    Ask ask;
    float above = 0, from[3] = {}; // Begin's
    std::shared_ptr<const std::vector<space::Obstacle>> bodies;
    uint64_t bodiesKey = 0, moreKey = 0; // the bodies, the waypoints after the goal
    bool rail = false;                   // a lane behind the goal: its end
    float railEnd[3] = {};
    std::vector<Side> sides;
};
struct Laid
{
    unsigned id = 0;   // the order's
    bool other = true; // (Order::check) it goes another way round: `route` is it; else none is laid
    Way route;
};
void Lay(const Order& order, Laid& out);

// Where the line begins, and how it changes (the travel look's nav_ settings: h2_navline.h NavLook)
struct Begin
{
    float above = 10;   // the route's height over the ship's way along space's up (m); the waypoint's end stands as high over it
    float from[3] = {}; // the beginning (Hang)
    float glide = 1;    // (s) a change of the route runs out over this
    float lag = 0.5f;   // (s) the join's change half shown after this (a critically damped spring: it eases, never snaps)
    float pastM = 3000; // (m) the way flown kept so far back
    float bend = 300, bendPer = 1.5f; // the join's bend close to the ship: so long (m), or so many times as far as it steps across
    // the path drifts back (his card of 17 Dec 03:58, "Route drifts back": "stays still in space while you fly along it; once you
    // stray it glides slowly back toward your ship"): the ship this far off it (m) starts it; half way back after driftS, at
    // driftMost m/s (or the ship's own speed) at the most (Track::Drift)
    float driftFrom = 12, driftS = 1, driftMost = 80;
};
// WHERE IT BEGINS: behind the chase camera and over it, as that stands in this frame, so no view of the ship sees it (his words of 12 Dec 03:13).
// ALL of it goes with the camera, its swing to the side too, though the maintainer finds it "a bit more tethered to the camera than it is to the ship itself"
// (23 Dec 2026). Both other ways were flown that day against the game's own camera (tests\unit\navhang_test.cpp has its flights): fixed to the ship's way, a
// boost folds the line down over the ship; with the swing to the side alone taken out, the line, 7 m over the eye, turns on its edge as the camera swings 18 m
// aside in a hard turn - under .7 of its breadth in 51 of 184 places, up to 464 px away - and as much as leaves it whole (2 m) is hardly seen
struct Hang
{
    float from[3] = {};             // the beginning
    float off[3] = {};              // what is left of the way over from where another view had it (m)
    bool had = false, eyed = false; // it stood somewhere last frame; from a camera
    // `ship`, `nose` (unit); `eye`, `axis`: the chase camera's place and its back axis (unit); null: another view, then `back` and `up` m behind and over the
    // ship. `behind`, `above`: so much farther than that
    void Step(const float ship[3], const float nose[3], const float* eye, const float* axis, float back, float up, float behind, float above, float dt);
};
// The line held from frame to frame
struct Track
{
    Way route;            // laid in the world and kept: from behind where its beginning stood to the goal, then the rail, all raised
    Way shown;            // this frame's line: its beginning, the curve into the route, the rest of the route
    uint64_t roundKey = 0; // the bodies `route` was laid round
    float railEnd[3] = {}; // ... the lane's end it was laid to (hasRail)
    bool hasRail = false;
    std::vector<float> cum; // `route`'s length at each of its points (m)
    float along = 0;      // its beginning's foot on `route` (m along it)
    unsigned orders = 0;    // orders given
    Order order;            // the route waited for (id 0: none): whoever steps the track has it laid (Lay) and gives it to a later Step
    // a glide: the path before the last change (`old`) and the new one in the glide's first frame (`new0`); a point of the path
    // now stands moved by (1 - the glide's ease) of old less new0 as many metres along, so its first frame is the old path and its
    // bends do not slide as the beginning moves on; `path`: what the join runs onto, `route` from a little behind its beginning on
    Way old, new0, path;
    double glideAt = -1e9, lastT = -1; // (s)
    float glideS = 1;
    unsigned plans = 0;   // routes laid (the debug verb's count)
    const char* why = ""; // ... the last one's reason
    // a record runs (Record: the debug verb asked): only then is what (the debug verb) below names measured, it costs many times
    // the line itself
    bool record = false;
    float moved = 0, movedMost = 0; // (the debug verb) the line's farthest move from the last frame past its first kPinM m: now, the most
    unsigned movedOver = 0;         // ... frames it moved over kSnapM
    float movedR = 0, movedMostR = 0; // ... where: m from the waypoint's end (now, at the most)
    // (the debug verb) the join's change of shape from the last frame (m: its points from the beginning, the most), and
    // the line's sharpest bend between neighbouring pieces ahead of its beginning (rad: now, the most; m from its beginning)
    float joinMoved = 0, joinMost = 0, bend = 0, bendMost = 0, bendAt = 0;
    std::vector<float> joinWas; // ... last frame's join, from its beginning
    float lastB[3] = {}, lastJ[3] = {}, joinMostB = 0, joinMostJ = 0; // ... last frame's beginning and join; at the most, their moves
    bool relayed = false;                                            // ... a new path laid this frame
    // ... each time the path was laid (the last kLaidMost): why, when, the join's change in that frame, the line's farthest move in
    // a frame since (m)
    struct Was
    {
        const char* why;
        double t;
        float join, moved;
    };
    std::vector<Was> laid;
    // the way the beginning flew, x y z a point, the line's start first; the line ahead last frame (the debug verb's); the join's
    // spring: how far ahead of the beginning's foot it joins (m) and how fast that moves
    std::vector<float> trail;
    Way ahead;
    float leadS = -1, leadV = 0;
    // the path's drift back to the ship: on, its velocity (m/s); for the debug verb how far the ship is off the path
    // (m), the path's fastest point (m/s: now, the most), and at rest (no drift) its fastest and the frames of all
    bool drifting = false, driftWas = false, settled = false; // (moving last frame; come to rest in this one: its sides asked again)
    float driftV[3] = {};
    float strayed = 0, driftNow = 0, driftTop = 0, restTop = 0;
    unsigned restFrames = 0, driftFrames = 0;
    // (the debug verb) the join's turn (rad: its bend's farthest way off the path's own), its length and its bend's (m), the
    // beginning's distance from its foot on the route and how much of that is up (m)
    float turnJ = 0, joinL = 0, nearL = 0, offB = 0, offUp = 0;
    uint64_t moreKey = 0; // the waypoints after the goal the route was laid through
    float light = 1;      // `shown` is drawn at this share of its light (under 1: fading out to another goal, or in again after)
    float elsewhereS = 0; // (s) so long the line has run to another goal than the one asked
    bool noWay = false;   // the last route laid was none (the ship on its goal), asked from here
    float noWayAt[3] = {};
    // the line of `ask` at `t`. `bodiesKey`: another for other bodies. `done`: a route laid since the last step, taken and emptied
    void Step(const Ask& ask, const Begin& begin, const std::vector<space::Obstacle>& bodies, uint64_t bodiesKey, double t, Laid& done);
    void Clear() // (a route still being laid is not this line's)
    {
        const unsigned n = orders;
        *this = Track(), orders = n;
    }
    void Record(bool on);

  private:
    void LetGo(); // the line gone (what its route was laid for kept): the next one begins anew
    void Glide(Way& line, double t); // `line` gliding from `old`
    void Moved(const Way& prev);     // (moved: from the last frame's)
    bool Drift(const Ask& ask, const Begin& bg, const std::vector<space::Obstacle>& bodies, float dt); // (`route` back to the ship; moved it?)
    // `shown` from its beginning B (its foot on the path `on` s m along it; `c`: its length at each point): the join, then the path
    void Join(const Begin& bg, const Way& on, const std::vector<float>& c, const float B[3], float s, const float foot[3], float dt);
    // (the debug verb) the join, `shown` as far as it is made: its points to where it joins, `curve` of them its curve; the path's way there
    void Measure(size_t curve, const float way[3]);
};

// The camera a frame is drawn with (fl::CameraView: the columns of rot its right, up and back axes; a point x right, y up, z
// ahead of it stands at cx + sx x / z, cy + sy y / z px)
struct Cam
{
    float rot[9] = {}, pos[3] = {};
    float cx = 0, cy = 0, sx = 0, sy = 0, W = 0, H = 0;
};
struct Seen
{
    struct P
    {
        float at[3] = {};          // the camera's frame: right, up, ahead (m)
        float right[3] = {1, 0, 0}; // the ribbon's right there (unit, across the line): level to the camera, then banked
        float s = 0;               // along the line (m)
        float bend = 0;            // how hard it bends there: its bank, a share of the most (0..1)
    };
    std::vector<P> at;
    float rail = -1;                             // where along it the rail starts (m; -1: none)
    float now = -1;                              // where along it the ship's anchor stands: before, the way flown (m; -1: none)
    std::vector<std::pair<float, float>> hidden; // the stretches behind something (m along it)
};
// How the ribbon banks: into a bend by the bend's share of the ship's tightest turn at cruise (cruise speed / turn rate) times
// `most` (the ship's max_bank_angle, rad; 0: flat), eased in over the way the ship flies at cruise while its roll builds up (`ease` m)
struct Bank
{
    float most = 0, radius = 0, ease = 0;
};
// the line in the camera's frame, its flat side level to space's up
void See(const Way& way, const Cam& cam, const Bank& bank, Seen& out);
// How the line is DRAWN (the reader's `hud2 core nav`, the tests): its beginning in the picture or not; its sharpest bend on the screen, between neighbouring
// pieces of its middle, each at least 8 px long (shorter ones joined), in front of the camera and within the picture, over its first 2 km from the ship's
// anchor (his 12 Dec 21:45 "never bend in a way that destroys its curvature" is seen, not measured in space: a gentle bend in space seen end-on is a crease
// on the screen); `nearL`: how long the join's bend is
struct Drawn
{
    bool start = false, measured = false; // (no bend of it in the picture: not measured)
    float bend = 0, bendS = 0;            // rad; where (m from the anchor)
    float nearBend = 0, farBend = 0;      // ... on the join's bend, past it
    float eyeH = 0;                       // the line's height over the camera's eye 1 km on (m; 0: it is shorter)
};
Drawn AsDrawn(const Seen& line, const Cam& cam, float nearPlane, float nearL);
// What stands in front of it. A round thing (a planet, a sun) hides by its sphere; for any other, inside its sphere, `hull` is
// asked whether something solid stands between the camera and a point (the camera's frame; null: its sphere hides). At most `asks`
// questions a call, spread evenly along it: more wanted, wider apart
struct Body
{
    float x = 0, y = 0, z = 0, r = 0; // the camera's frame (m)
    bool round = false;
};
void Hide(Seen& line, const Cam& cam, const std::vector<Body>& bodies, const std::function<bool(const float at[3])>& hull, int& asks);
// a world point in the camera's frame
void ToCam(const Cam& cam, const float world[3], float out[3]);
} // namespace navway
