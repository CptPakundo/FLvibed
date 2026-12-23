// The navigation line's facts from the game (h2_navread.h).
#include "h2_navread.h"

#include "game/avoid.h"
#include "game/fl.h"
#include "game/flight.h"
#include "game/hudinfo.h"
#include "game/indicators.h"
#include "game/navway.h"
#include "game/route.h"
#include "game/space.h"
#include "log.h"
#include "workerguard.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

namespace h2nav
{
namespace
{
constexpr double kBeat = 0.4;       // (s) the bodies and the ship's abilities read again: neither moves between
constexpr float kBeside = 20000;    // (m) bodies this far past the way's own half length are in view of it
constexpr int kShipsMost = 12;      // the ships that may stand in front of it: the nearest
constexpr float kShipsWithin = 3000; // (m) ... within this
constexpr int kAsks = 60;           // the most questions to the game's ray test a frame
constexpr float kSizeUnread = 12;   // (m) the ship's radius when it does not read (a light fighter's)

struct Lane // the lane a waypoint's ring starts, or the one ridden
{
    u32 from = 0, to = 0;   // the rings asked for
    bool ok = false, start = false; // its rings read; where its ride starts read too
    bool ridden = false;    // the ship has been on it
    route::Lane rings;
    size_t i0 = 0, i1 = 0;  // `from` and `to` among them
    float off[3] = {};      // its track beside the rings' centres
    float dir[3] = {};
};
// (Say) the line's sharpest bend on the screen, between 8 px pieces of its first 2 km, kept under this (the lead's bound for his
// 12 Dec words "never bend in a way that destroys its curvature", navline2 round 5): frames over it are counted
constexpr float kScreenBendMost = 0.5236f; // (rad: 30 degrees)
// What only Say tells is measured while a record runs: so long after it was last asked (s). In play it never runs
constexpr double kRecordS = 120;
struct State
{
    navway::Track track;
    double beat = -1e9;
    float beatGoal[3] = {};
    flight::Model ship;
    float radius = 0;
    std::vector<space::Obstacle> round; // what the way may go round
    std::vector<space::Obstacle> solid; // what may stand in front of it
    uint64_t roundKey = 0;
    Lane lane;
    navway::Ask ask;
    // what Step gathered for the line, not put into the world yet (Advance: where the ship is when the picture is drawn, once a frame)
    navway::Begin begin;
    h2::NavLook look;
    bool due = false;
    float speed = 0; // the ship's now (m/s)
    float above = 0; // how high the route hangs over the ship's way (m)
    // the chase camera's place from the ship at rest (its own frame: m behind, m over; read from the game's camera, kept while
    // the ship turns, the camera swinging out): over it the route hangs, and there the line begins in another view
    float chaseBack = 0, chaseUp = 0, chaseFor = 0; // ... read for a ship of this radius (another ship: read again)
    bool chaseOk = false;
    navway::Hang hang; // where the line begins
    double hangT = -1;
    double now = 0, recordTo = -1; // the last Step's clock; until when a record runs (Say asked: kRecordS)
    int startSeen = 0, startFrames = 0; // (Say) frames its beginning stood in the picture, of all
    float scrBend = 0, scrBendS = 0, scrBendMost = 0, scrBendMostS = 0; // (Say) its sharpest bend on the screen (rad; where: m along)
    // ... frames over kScreenBendMost; at the most: the frame, the join's length (m), the turn left where it meets the path and
    // the angle between the camera's way and the straight way to there (rad)
    int scrOver = 0, scrFrames = 0, scrMostFrame = 0; // (frames measured: some bend of it in the picture)
    float scrMostJoinL = 0, scrMostTurnJ = 0, scrMostCamChord = 0;
    // ... on its near stretch (Track::nearL from its beginning: the join's bend) and on the rest: frames over, the most
    int scrNearOver = 0, scrFarOver = 0;
    float scrNearMost = 0, scrFarMost = 0;
    float eyeH = 0, eyeHMost = 0, offMost = 0; // ... the line's height over the camera's eye 1 km on (m: now, at the most); the
                                               // beginning's distance from the route at the most (m)
    bool on = false;
    int kind = -1; // the place the line runs to (indicators::WayRec), -1 none
    navway::Seen seen; // (Say: the last line seen, its camera)
    navway::Cam c;
    float cam[3] = {};
    // (Say)
    double layMs = 0, layMost = 0, gatherMs = 0, seeMs = 0; // (a route laid, on the worker: the last, the longest)
    unsigned lays = 0;
    int asked = 0;
    std::string why;
};
State g;

uint64_t Mix(uint64_t h, const void* p, size_t n)
{
    const unsigned char* b = static_cast<const unsigned char*>(p);
    for (size_t i = 0; i < n; ++i)
        h = (h ^ b[i]) * 1099511628211ull;
    return h;
}

// ---- the routes' worker: lays what the track orders (navway::Lay: pure, its order holds all it reads) off the game's thread. One
// order waits at most, the newest
SRWLOCK g_lock = SRWLOCK_INIT;
std::unique_ptr<navway::Order> g_next; // under g_lock: the order waiting
std::unique_ptr<navway::Laid> g_done;  // under g_lock: the last route laid ...
double g_doneMs = 0;                   // ... and how long that took
HANDLE g_thread = nullptr, g_wake = nullptr;
volatile LONG g_stop = 0, g_faulted = 0;
workerguard::Fault g_fault; // (written before g_faulted)
bool g_saidFault = false;

DWORD WINAPI Worker(void*)
{
    while (!g_stop)
    {
        WaitForSingleObject(g_wake, INFINITE);
        while (!g_stop)
        {
            AcquireSRWLockExclusive(&g_lock);
            std::unique_ptr<navway::Order> order = std::move(g_next);
            ReleaseSRWLockExclusive(&g_lock);
            if (!order)
                break;
            auto laid = std::make_unique<navway::Laid>();
            navway::Laid* to = laid.get();
            const navway::Order* what = order.get();
            const double t0 = perf::Now();
            if (!workerguard::Call("navline", [what, to] { navway::Lay(*what, *to); }, g_fault))
            {
                (void)laid.release(), (void)order.release(); // (left as the fault left them: never freed or read)
                InterlockedExchange(&g_faulted, 1);
                return 0;
            }
            AcquireSRWLockExclusive(&g_lock);
            g_done = std::move(laid), g_doneMs = (perf::Now() - t0) * 1000;
            ReleaseSRWLockExclusive(&g_lock);
        }
    }
    return 0;
}

// the order to the worker; false: there is none to be had (the caller lays it itself)
bool Send(const navway::Order& order)
{
    if (!g_thread)
    {
        g_stop = 0;
        g_wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        g_thread = g_wake ? CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr) : nullptr;
        if (!g_thread)
        {
            if (g_wake)
                CloseHandle(g_wake), g_wake = nullptr;
            return false;
        }
        // (below the game's thread: woken at its own priority on a busy PC it took its processor for the whole of a route, 12-17 ms)
        SetThreadPriority(g_thread, THREAD_PRIORITY_BELOW_NORMAL);
    }
    auto next = std::make_unique<navway::Order>(order);
    AcquireSRWLockExclusive(&g_lock);
    g_next = std::move(next);
    ReleaseSRWLockExclusive(&g_lock);
    SetEvent(g_wake);
    return true;
}

// a smoothed time for Say
void Took(double& held, double from) { held += ((perf::Now() - from) * 1000 - held) * 0.05; }
// the speed a way is laid and banked for: the game's cruise speed (EngineEquipConsts); unread, the engine's top one
float Cruise() { return g.ship.cruiseSpeed > 0 ? g.ship.cruiseSpeed : std::max(1.0f, g.ship.engine.ok() ? g.ship.engine.top() : 0.0f); }

void Gather(const fl::Kinematics& me, const float goal[3])
{
    const double t0 = perf::Now();
    flight::ReadModel(g.ship);
    g.radius = space::PlayerRadius();
    const float mid[3] = {(me.pos[0] + goal[0]) / 2, (me.pos[1] + goal[1]) / 2, (me.pos[2] + goal[2]) / 2};
    const float d[3] = {goal[0] - me.pos[0], goal[1] - me.pos[1], goal[2] - me.pos[2]};
    const float half = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) / 2;
    g.round.clear(), g.solid.clear(), g.roundKey = 14695981039346656037ull;
    int ships = 0;
    for (const space::Obstacle& o : space::Obstacles(mid, half + kBeside))
    {
        if (o.asteroid || o.mine || !(o.radius > 1))
            continue;
        if (o.ship)
        {
            const float s[3] = {o.pos[0] - me.pos[0], o.pos[1] - me.pos[1], o.pos[2] - me.pos[2]};
            if (ships >= kShipsMost || s[0] * s[0] + s[1] * s[1] + s[2] * s[2] > kShipsWithin * kShipsWithin)
                continue;
            ++ships;
        }
        else if (avoid::GoneRound(o))
        {
            g.round.push_back(o);
            g.roundKey = Mix(Mix(g.roundKey, o.pos, sizeof o.pos), &o.radius, sizeof o.radius);
        }
        if (!o.zone && !(o.type & space::kTradelaneRing)) // (a ring is an open frame the way runs through: nothing of it stands before it)
            g.solid.push_back(o);
    }
    Took(g.gatherMs, t0);
}

// the lane from ring `from` to ring `to`, its track where its ride starts; read once, the start asked again until it reads
void ReadLane(u32 from, u32 to, bool beat)
{
    Lane& L = g.lane;
    if (L.from != from || L.to != to)
    {
        L = Lane(), L.from = from, L.to = to;
        if (from && to && route::LaneBetween(from, to, L.rings))
        {
            const auto& r = L.rings.rings;
            const auto a = std::find(r.begin(), r.end(), from), b = std::find(r.begin(), r.end(), to);
            L.i0 = static_cast<size_t>(a - r.begin()), L.i1 = static_cast<size_t>(b - r.begin());
            L.ok = a != r.end() && b != r.end() && L.i0 < L.i1;
        }
        beat = true;
    }
    if (!L.ok || L.start || !beat)
        return;
    float start[3] = {}, dir[3] = {};
    if (space::LaneStartOf(from, L.rings.rings[L.i0 + 1], start, dir))
    {
        const float c[3] = {L.rings.x[L.i0], L.rings.y[L.i0], L.rings.z[L.i0]};
        for (int i = 0; i < 3; ++i)
            L.off[i] = start[i] - c[i], L.dir[i] = dir[i];
        L.start = true;
    }
}

void Rail(size_t from, std::vector<float>& out)
{
    const Lane& L = g.lane;
    for (size_t i = from; i <= L.i1; ++i)
        out.push_back(L.rings.x[i] + L.off[0]), out.push_back(L.rings.y[i] + L.off[1]), out.push_back(L.rings.z[i] + L.off[2]);
}

// is the lane ahead, not ridden yet, a quicker way to its exit ring than the straight flight there?
bool LaneQuicker(const float me[3])
{
    const Lane& L = g.lane;
    if (!L.ok || !L.start || L.ridden || !(g.ship.cruiseSpeed > 0))
        return false;
    auto far = [&](size_t ring, float off) {
        return std::hypot(L.rings.x[ring] + off * L.off[0] - me[0], L.rings.y[ring] + off * L.off[1] - me[1], L.rings.z[ring] + off * L.off[2] - me[2]);
    };
    return far(L.i0, 1) / g.ship.cruiseSpeed + route::RideTime(route::Law(), L.rings, L.rings.at[L.i0], L.rings.at[L.i1]) < far(L.i1, 0) / g.ship.cruiseSpeed;
}

float Size() { return g.radius > 1 ? g.radius : kSizeUnread; }
// The game's values, all of them numbers: one that is none (a flight's first frame) would stay in the way flown, and in the line, to the flight's end
template <size_t N> bool Numbers(const float (&v)[N])
{
    return std::all_of(std::begin(v), std::end(v), [](float x) { return std::isfinite(x); });
}
bool ReadShip(fl::Kinematics& me) { return fl::PlayerKinematics(me) && Numbers(me.pos) && Numbers(me.rot) && Numbers(me.vel) && Numbers(me.angVel); }
bool Good(const fl::CameraView& c) { return Numbers(c.pos) && Numbers(c.rot) && std::isfinite(c.cx + c.cy + c.sx + c.sy + c.nearPlane); }
// Where the line begins (navway::Hang), from the ship and the game's chase camera as they are now. The camera at rest: read while the ship flies straight
// (turning, it swings out and the place kept stands); before any read, kChaseBack / kChaseUp of the ship's radius
void Begins(const fl::Kinematics& me, const h2::NavLook& k, double t)
{
    constexpr float kStraight = 0.05f;                  // (rad/s) the ship turns no faster than this: the camera stands at rest
    constexpr float kChaseBack = 5.5f, kChaseUp = 1.8f; // (x radius) unread: over HDE's (42 m behind, 13-18 up a 10 m ship: world2)
    const float size = Size(), dt = g.hangT >= 0 ? static_cast<float>(std::clamp(t - g.hangT, 0.0, 0.25)) : 0.0f;
    g.hangT = t;
    if (size != g.chaseFor)
        g.chaseOk = false, g.chaseFor = size;
    fl::CameraView c;
    bool follows = false;
    if (fl::ReadChaseCamera(c) && Good(c))
    {
        const float rel[3] = {c.pos[0] - me.pos[0], c.pos[1] - me.pos[1], c.pos[2] - me.pos[2]};
        float back = 0, up = 0, right = 0; // (the ship's own axes: the columns of rot are right, up, back)
        for (int i = 0; i < 3; ++i)
            right += rel[i] * me.rot[i * 3], up += rel[i] * me.rot[i * 3 + 1], back += rel[i] * me.rot[i * 3 + 2];
        const float w = std::sqrt(me.angVel[0] * me.angVel[0] + me.angVel[1] * me.angVel[1] + me.angVel[2] * me.angVel[2]);
        // (a camera not following this ship, left where it was in another view, stands far off: not read)
        follows = rel[0] * rel[0] + rel[1] * rel[1] + rel[2] * rel[2] < 60 * 60 * size * size;
        if (follows && back > 0 && std::fabs(right) < 0.5f * back && (w < kStraight || !g.chaseOk))
            g.chaseBack = back, g.chaseUp = std::max(0.0f, up), g.chaseOk = true;
    }
    if (!g.chaseOk)
        g.chaseBack = kChaseBack * size, g.chaseUp = kChaseUp * size;
    g.above = g.chaseUp + k.above * size;
    const float nose[3] = {-me.rot[2], -me.rot[5], -me.rot[8]}, axis[3] = {c.rot[2], c.rot[5], c.rot[8]};
    g.hang.Step(me.pos, nose, follows ? c.pos : nullptr, axis, g.chaseBack, g.chaseUp, k.behind * size, k.above * size, dt);
}

// the waypoints after the one the line runs to (after the lane's exit ring when it runs
// on along a lane), to the last of the list in the same system: the line runs on through them (a gate's other system: it ends)
void More(navway::Ask& a, const indicators::Mark& way, const std::vector<space::Waypoint>& list)
{
    constexpr float kSame = 100; // (m) a waypoint of the list this near the one read is that one (a point has no object)
    const u32 last = a.rail.size() >= 3 ? g.lane.to : way.id;
    size_t at = list.size();
    for (size_t i = 0; i < list.size() && at == list.size(); ++i)
    {
        const float d[3] = {list[i].pos[0] - way.world[0], list[i].pos[1] - way.world[1], list[i].pos[2] - way.world[2]};
        if ((last && list[i].object == last) || (!a.rail.size() && d[0] * d[0] + d[1] * d[1] + d[2] * d[2] < kSame * kSame))
            at = i;
    }
    for (size_t i = at + 1; i < list.size() && list[i].system == list[at].system; ++i)
    {
        a.more.insert(a.more.end(), list[i].pos, list[i].pos + 3);
        a.moreIds.push_back(list[i].object);
    }
}

void Off(const char* why)
{
    if (g.on || !g.track.route.at.empty())
        g.track.Clear();
    g.on = g.due = false, g.why = why, g.hang = navway::Hang(), g.hangT = -1;
}

// (Say, while a record runs) the line `n` as the camera `c` draws it (navway::AsDrawn), counted
void Measure(const navway::Seen& n, const navway::Cam& c, float nearPlane)
{
    if (n.at.empty())
        return;
    const navway::Drawn d = navway::AsDrawn(n, c, nearPlane, g.track.nearL);
    g.startSeen += d.start, ++g.startFrames;
    g.scrBend = d.bend, g.scrBendS = d.bend > 0 ? d.bendS : g.scrBendS, g.eyeH = d.eyeH;
    const bool measured = d.measured;
    const float nearBend = d.nearBend, farBend = d.farBend;
    g.scrOver += g.scrBend > kScreenBendMost, g.scrFrames += measured; // (a frame with no bend in the picture: not measured)
    g.scrNearOver += nearBend > kScreenBendMost, g.scrNearMost = std::max(g.scrNearMost, nearBend);
    g.scrFarOver += farBend > kScreenBendMost, g.scrFarMost = std::max(g.scrFarMost, farBend);
    g.offMost = std::max(g.offMost, g.track.offB);
    if (g.scrBend > g.scrBendMost)
    {
        // ... and the pose it was in: the frame, the join's length and the turn left where it meets the path, how far the
        // straight way to there and the camera's own way part (the path behind the ship: near 180)
        const navway::Track& k = g.track;
        const float fw[3] = {-c.rot[2], -c.rot[5], -c.rot[8]}, ch[3] = {k.lastJ[0] - k.lastB[0], k.lastJ[1] - k.lastB[1], k.lastJ[2] - k.lastB[2]};
        const float chL = std::sqrt(ch[0] * ch[0] + ch[1] * ch[1] + ch[2] * ch[2]);
        const float cf = chL > 0 ? (fw[0] * ch[0] + fw[1] * ch[1] + fw[2] * ch[2]) / chL : 1.0f;
        g.scrBendMost = g.scrBend, g.scrBendMostS = g.scrBendS, g.scrMostFrame = g.startFrames, g.scrMostJoinL = k.joinL;
        g.scrMostTurnJ = k.turnJ, g.scrMostCamChord = std::acos(std::clamp(cf, -1.0f, 1.0f)), g.eyeHMost = g.eyeH;
    }
}

// THE LINE PUT INTO THE WORLD, from where the ship is NOW: in the draw, so the ship, the camera and the line of a picture are of one moment: in a
// trade lane a frame is 30 m of way, a slower one 60. Once a frame: what Step gathered, from where it begins now (Begins; his words of 12 Dec 03:13: "even the
// third person view of the ship won't see its start point")
void Advance(const fl::Kinematics& me)
{
    g.due = false;
    Begins(me, g.look, g.now);
    memcpy(g.ask.ship.pos, me.pos, sizeof g.ask.ship.pos);
    navway::Begin& b = g.begin;
    b.above = g.above, memcpy(b.from, g.hang.from, sizeof b.from);
    // (the worker's answer, some frames after its order: until then the track's line stands, or none after a Clear: navway.h)
    std::unique_ptr<navway::Laid> laid;
    AcquireSRWLockExclusive(&g_lock);
    laid = std::move(g_done);
    if (laid)
        g.layMs = g_doneMs, g.layMost = std::max(g.layMost, g.layMs), ++g.lays;
    ReleaseSRWLockExclusive(&g_lock);
    navway::Laid none;
    const unsigned orders = g.track.orders;
    g.track.Record(g.now < g.recordTo);
    g.track.Step(g.ask, b, g.round, g.roundKey, g.now, laid ? *laid : none);
    if (g.track.orders != orders && !Send(g.track.order)) // (no thread to be had: laid here, taken in the next frame)
    {
        auto own = std::make_unique<navway::Laid>();
        navway::Lay(g.track.order, *own);
        AcquireSRWLockExclusive(&g_lock);
        g_done = std::move(own);
        ReleaseSRWLockExclusive(&g_lock);
    }
    g.on = true, g.why.clear();
}
} // namespace

void Step(const h2::TravelLook* look, double t)
{
    g.now = t;
    if (!look || !look->nav.on)
        return Off("off (the look, or not in flight)");
    if (g_faulted)
    {
        if (!g_saidFault)
            g_saidFault = true, Log("hud2 nav line: the routes' worker faulted (%s): no navigation line this session", workerguard::Text(g_fault).c_str());
        return Off("the routes' worker faulted");
    }
    indicators::Mark way;
    fl::Kinematics me;
    const bool flies = ReadShip(me);
    if (flies && g.due) // (the last frame was not drawn)
        Advance(me);
    // (the player's own waypoint, else the objective's place: a story's steps set no waypoint of the player's)
    indicators::Mark goal;
    const bool own = indicators::ReadWay(indicators::kWayOwn, way);
    g.kind = indicators::LineTo(own, !own && indicators::ReadWay(indicators::kWayGoal, goal));
    if (g.kind < 0)
        return Off("no waypoint, no place of the objective's");
    if (!own)
        way = goal;
    if (!Numbers(way.world))
        return Off("the waypoint's place does not read");
    if (!flies)
        return Off("the ship does not read");
    if (!space::SystemZonesReady()) // (the worker is still on the system's death zones: no way planned without them)
        return Off("the system's zones are being read");
    perf::Scope ps("hud2.nav.step");
    const float gone[3] = {way.world[0] - g.beatGoal[0], way.world[1] - g.beatGoal[1], way.world[2] - g.beatGoal[2]};
    const float moved = gone[0] * gone[0] + gone[1] * gone[1] + gone[2] * gone[2];
    // (another goal at once; one that flies, an objective's ship, ten times a second at the most)
    const bool beat = t < g.beat || t - g.beat >= kBeat || moved > 200 * 200 || (moved > 10 * 10 && t - g.beat >= 0.1);
    if (beat)
        g.beat = t, memcpy(g.beatGoal, way.world, sizeof g.beatGoal), Gather(me, way.world);
    if (!g.ship.ok)
        return Off("the ship's abilities do not read");
    navway::Ask& a = g.ask;
    a = navway::Ask();
    g.speed = std::sqrt(me.vel[0] * me.vel[0] + me.vel[1] * me.vel[1] + me.vel[2] * me.vel[2]);
    // (its place: Advance)
    // laid for the cruise speed, the speed a way is flown at, never the throttle's now (the line does not breathe with it)
    a.ship.speed = Cruise(), a.ship.now = g.speed, a.ship.turnRate = g.ship.turnRate, a.ship.radius = g.radius;
    memcpy(a.goal, way.world, sizeof a.goal);
    a.goalId = way.id;
    // the lane: the one ridden, else the one the waypoint's ring starts when the next waypoint is a ring of it (the game's own
    // way: its entry ring, then its exit ring)
    space::Pilot pilot;
    const std::vector<space::Waypoint> list = own ? space::Waypoints() : std::vector<space::Waypoint>(); // (the objective's place is not of the list)
    if (space::ReadPilot(pilot) && pilot.lane)
    {
        const route::Lane* ride = hudinfo::Ride();
        if (ride)
            ReadLane(ride->rings.front(), ride->rings.back(), beat);
        else if (!g.lane.ok || pilot.laneEntry != g.lane.from) // (which way it goes is not known in its first moment, unless it is the lane
            return;                                            // the line led to: the line stands as it was)
        if (g.lane.ok)
        {
            const float p = g.lane.rings.Along(me.pos);
            size_t k = g.lane.i0;
            while (k <= g.lane.i1 && g.lane.rings.at[k] <= p + 1)
                ++k;
            Rail(k, a.rail);
            a.riding = g.lane.ridden = a.rail.size() >= 3;
        }
        if (a.riding)
            memcpy(a.goal, &a.rail[a.rail.size() - 3], sizeof a.goal);
    }
    else if (way.id)
    {
        // (the game ticks the entry ring off before the ship is in it: the lane stays the way to its exit ring while it is the quicker)
        const bool held = way.id == g.lane.to && LaneQuicker(me.pos);
        const bool leads = !held && list.size() > 1 && list[0].object == way.id && list[1].object;
        if (leads)
            ReadLane(way.id, list[1].object, beat), g.lane.ridden = false;
        if (held || (leads && g.lane.ok))
        {
            Rail(g.lane.i0, a.rail);
            a.goalId = g.lane.from;
            if (g.lane.start)
                for (int i = 0; i < 3; ++i)
                    a.goal[i] = a.rail[i] - g.lane.dir[i] * avoid::kLaneAim;
        }
    }
    const h2::NavLook& k = look->nav;
    navway::Begin& b = g.begin;
    b = navway::Begin();
    b.glide = k.glide, b.lag = k.lag, b.pastM = k.pastM, b.bend = k.bend, b.bendPer = k.bendPer;
    b.driftFrom = k.driftFrom, b.driftS = k.driftS, b.driftMost = k.driftMost;
    More(a, way, list);
    g.look = k, g.due = true;
}

void Read(double t, h2gamefill::Reads& x)
{
    h2gamefill::Reads::NavRead& n = x.nav;
    n = h2gamefill::Reads::NavRead();
    fl::CameraView cam;
    fl::Kinematics me;
    if (!(g.on || g.due) || !fl::ReadCamera(cam) || !Good(cam) || !ReadShip(me))
        return;
    perf::Scope ps("hud2.nav.read");
    const double t0 = perf::Now();
    if (g.due)
        Advance(me);
    navway::Cam c;
    memcpy(c.rot, cam.rot, sizeof c.rot), memcpy(c.pos, cam.pos, sizeof c.pos);
    c.cx = cam.cx, c.cy = cam.cy, c.sx = cam.sx, c.sy = cam.sy;
    c.W = static_cast<float>(fl::ScreenWidth()), c.H = static_cast<float>(fl::ScreenHeight());
    const float v = Cruise(); // (the bank of a bend flown at cruise: the throttle takes no part)
    const navway::Bank bank{g.ship.bankMost, v / std::max(0.1f, g.ship.turnRate), v * g.ship.bankEase};
    navway::See(g.track.shown, c, bank, n.now);
    n.light = g.track.light, n.to = g.kind;
    if (g.track.record)
        Measure(n.now, c, cam.nearPlane);
    // what stands in front of it: the ships where they are now, the rest where they stand
    std::vector<navway::Body> bodies;
    for (const space::Obstacle& o : g.solid)
    {
        float p[3] = {o.pos[0], o.pos[1], o.pos[2]}, q[3] = {};
        if (o.ship && !space::ObjectPos(o.id, p))
            continue;
        navway::ToCam(c, p, q);
        bodies.push_back({q[0], q[1], q[2], o.radius, o.ship || (o.type & space::kCelestial) != 0});
    }
    // (any other solid by the game's own ray test, on its real hull)
    const auto hull = [&](const float at[3]) {
        float w[3] = {};
        for (int i = 0; i < 3; ++i)
            w[i] = c.pos[i] + c.rot[i * 3] * at[0] + c.rot[i * 3 + 1] * at[1] - c.rot[i * 3 + 2] * at[2];
        return space::RayHitDistance(c.pos, w, nullptr, 0) >= 0;
    };
    int asks = kAsks;
    navway::Hide(n.now, c, bodies, hull, asks);
    g.asked = kAsks - asks;
    if (g.track.record) // (Say)
    {
        g.seen = n.now, g.c = c;
        for (int i = 0; i < 3; ++i)
            g.cam[i] = c.pos[i] - me.pos[i];
    }
    n.fx = c.sx, n.fy = -c.sy, n.cx = c.cx, n.cy = c.cy;
    n.pace = g.ship.cruiseSpeed > 0 ? std::min(1.5f, g.speed / g.ship.cruiseSpeed) : 0;
    const float w = std::sqrt(me.angVel[0] * me.angVel[0] + me.angVel[1] * me.angVel[1] + me.angVel[2] * me.angVel[2]);
    n.turn = g.ship.turnRate > 0 ? std::min(1.0f, w / g.ship.turnRate) : 0;
    Took(g.seeMs, t0);
}

void Drop()
{
    g.hang = navway::Hang(), g.hangT = -1, g.on = g.due = false;
    g.track.Clear(); // (a route being laid now is answered for this line: dropped when it lands)
    AcquireSRWLockExclusive(&g_lock);
    g_next.reset(), g_done.reset();
    ReleaseSRWLockExclusive(&g_lock);
}

void Shutdown()
{
    Drop();
    if (g_thread)
    {
        InterlockedExchange(&g_stop, 1);
        SetEvent(g_wake);
        SetThreadPriority(g_thread, THREAD_PRIORITY_NORMAL); // (its route in hand finishes at the caller's priority)
        WaitForSingleObject(g_thread, INFINITE); // (a route is tens of ms)
        CloseHandle(g_thread), g_thread = nullptr;
        Drop(); // (the route it had in hand, handed over after the first)
    }
    if (g_wake)
        CloseHandle(g_wake), g_wake = nullptr;
}

std::string Say(bool reset)
{
    struct Reset // (after the answer is made)
    {
        bool on;
        ~Reset()
        {
            if (on)
                g.startSeen = g.startFrames = 0, g.track.movedMost = 0, g.track.movedOver = 0, g.track.joinMost = 0, g.track.bendMost = 0, g.scrBendMost = 0,
                g.track.driftTop = g.track.restTop = 0, g.track.restFrames = g.track.driftFrames = 0,
                g.scrOver = g.scrFrames = g.scrMostFrame = 0, g.scrNearOver = g.scrFarOver = 0, g.scrNearMost = g.scrFarMost = 0,
                g.scrBendMostS = g.scrMostJoinL = g.scrMostTurnJ = g.scrMostCamChord = g.eyeHMost = g.offMost = 0;
        }
    } after{reset};
    char b[900];
    g.recordTo = g.now + kRecordS;
    if (!g.on)
        return "nav: none: " + g.why + "; a record begins with the next frame";
    const navway::Track& k = g.track;
    snprintf(b, sizeof b,
             "nav: %zu points (route %zu, %.0f m along it), rail from %zu, %zu bodies gone round of %zu, %zu solids, riding %d, lane %u -> %u ok %d start %d, "
             "cruise %.0f, speed %.0f, turn %.2f rad/s, radius %.0f m, ship %.1f m, bank %.3f rad over %.2f s, plans %u (last: %s), "
             "glide %.2f s ago; ms: gather %.3f, read %.4f; rays %d; routes laid on the worker %u, ms the last %.2f, the longest %.2f",
             k.shown.size(), k.route.size(), k.along, k.shown.rail, k.route.sides.size(), g.round.size(), g.solid.size(), k.route.riding ? 1 : 0, g.lane.from,
             g.lane.to, g.lane.ok ? 1 : 0, g.lane.start ? 1 : 0, g.ask.ship.speed, g.speed, g.ship.turnRate, g.ask.ship.speed / std::max(0.1f, g.ship.turnRate),
             g.radius, g.ship.bankMost, g.ship.bankEase, k.plans, k.why, k.lastT - k.glideAt, g.gatherMs,
             g.seeMs, g.asked, g.lays, g.layMs, g.layMost);
    std::string out = b;
    if (!k.record)
        out += "; NOT RECORDED so far (what is measured only for this: the moves, bends, frames, the line as seen): a record begins with the next frame";
    snprintf(b, sizeof b, "; ship (%.0f %.0f %.0f) goal (%.0f %.0f %.0f); chase camera %.1f m behind %.1f over (%s); its beginning in the picture %d of %d frames",
             g.ask.ship.pos[0], g.ask.ship.pos[1], g.ask.ship.pos[2], g.ask.goal[0], g.ask.goal[1], g.ask.goal[2], g.chaseBack, g.chaseUp,
             g.chaseOk ? g.hang.eyed ? "read, following" : "read before" : "unread: of its radius", g.startSeen, g.startFrames);
    out += b;
    snprintf(b, sizeof b, "; light %.2f, to another goal for %.2f s, orders %u%s", k.light, k.elsewhereS, k.orders, k.noWay ? ", no way from here" : "");
    out += b;
    snprintf(b, sizeof b, "; moved %.1f m from the last frame %.0f m from its end (most %.1f %.0f m from its end, %u frames over 25 m)", k.moved,
             k.movedR, k.movedMost, k.movedMostR, k.movedOver);
    out += b;
    snprintf(b, sizeof b,
             "; join changed %.2f m (most %.2f m: its beginning moved %.1f m, where it joins %.1f m); sharpest bend %.2f deg (most %.2f deg %.0f m from its beginning)",
             k.joinMoved, k.joinMost, k.joinMostB, k.joinMostJ, k.bend * 57.2958f, k.bendMost * 57.2958f, k.bendAt);
    out += b;
    snprintf(b, sizeof b,
             "; on the screen, its first 2 km, sharpest bend %.1f deg a %d px piece (most %.1f deg %.0f m from its beginning, frame %d: the join %.0f m long "
             "turning %.1f deg, the camera %.0f deg off the straight way to where it joins, the line %.0f m over the eye 1 km on; %d of %d frames over %.0f deg "
             "(of %d); its near stretch most %.1f deg, %d frames over; past it most %.1f deg, %d frames over)",
             g.scrBend * 57.2958f, 8, g.scrBendMost * 57.2958f, g.scrBendMostS, g.scrMostFrame, g.scrMostJoinL, g.scrMostTurnJ * 57.2958f,
             g.scrMostCamChord * 57.2958f, g.eyeHMost, g.scrOver, g.scrFrames, kScreenBendMost * 57.2958f, g.startFrames, g.scrNearMost * 57.2958f,
             g.scrNearOver, g.scrFarMost * 57.2958f, g.scrFarOver);
    out += b;
    snprintf(b, sizeof b,
             "; now: the join %.0f m, its near stretch %.0f m, turning %.1f deg, the line %.0f m over the eye 1 km on, the beginning %.0f m from the route "
             "(%.0f m of it up; most %.0f m)",
             k.joinL, k.nearL, k.turnJ * 57.2958f, g.eyeH, k.offB, k.offUp, g.offMost);
    out += b;
    snprintf(b, sizeof b, "; way flown %zu points, the beginning at point %zu, joins %.0f m ahead, %zu waypoints after it", k.trail.size() / 3, k.shown.now,
             k.leadS, g.ask.more.size() / 3);
    out += b;
    snprintf(b, sizeof b, "; drift: the ship %.1f m off the path, the path's fastest %.1f m/s (most %.1f), at rest %.2f m/s at the most; %u frames at rest, %u drifting",
             k.strayed, k.driftNow, k.driftTop, k.restTop, k.restFrames, k.driftFrames);
    out += b;
    for (const navway::Track::Was& l : k.laid) // (the join's change in that frame, the line's farthest move in a frame since)
    {
        snprintf(b, sizeof b, "; laid %.1f s ago (%s): join %.1f m, moved %.1f m a frame", k.lastT - l.t, l.why, l.join, l.moved);
        out += b;
    }
    for (const space::Obstacle& o : g.round) // (what it may go round, and the side it keeps of each)
    {
        // (how near the route as it hangs comes to it, of what the steering keeps)
        float near2 = 1e30f;
        for (size_t i = 0; i < k.route.size(); ++i)
        {
            const float d[3] = {k.route.at[3 * i] - o.pos[0], k.route.at[3 * i + 1] - g.above - o.pos[1], k.route.at[3 * i + 2] - o.pos[2]};
            near2 = std::min(near2, d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        }
        const float v = g.ask.ship.speed;
        snprintf(b, sizeof b, "; body %u (%.0f %.0f %.0f) r %.0f%s: the route %.1f m from it, the steering keeps %.1f", o.id, o.pos[0], o.pos[1], o.pos[2], o.radius,
                 o.zone ? " zone" : "", std::sqrt(near2), o.radius + g.radius + avoid::Berth(o, g.radius, v, g.ship.turnRate, avoid::Margin(v)));
        out += b;
    }
    for (const navway::Side& s : k.route.sides)
    {
        snprintf(b, sizeof b, "; side (%.2f %.2f %.2f) arc %.3f R %.0f", s.at[0], s.at[1], s.at[2], s.arc, s.R);
        out += b;
    }
    out += "; shown from the ship (m):"; // (from a little before the anchor, every 4th past it)
    const size_t from = k.shown.now > 4 ? k.shown.now - 4 : 0;
    for (size_t i = from, n = 0; i < k.shown.size() && n < 24; i += i < from + 4 ? 1 : 4, ++n)
    {
        snprintf(b, sizeof b, " (%.0f %.0f %.0f)", k.shown.at[3 * i] - g.ask.ship.pos[0], k.shown.at[3 * i + 1] - g.ask.ship.pos[1], k.shown.at[3 * i + 2] - g.ask.ship.pos[2]);
        out += b;
    }
    snprintf(b, sizeof b, "; the camera from the ship (m): (%.1f %.1f %.1f); seen (right up ahead m, along m, px):", g.cam[0], g.cam[1], g.cam[2]);
    out += b;
    size_t seenFrom = 0;
    while (g.seen.now > 0 && seenFrom + 1 < g.seen.at.size() && g.seen.at[seenFrom + 1].s < g.seen.now - 60)
        ++seenFrom;
    for (size_t i = seenFrom, n = 0; i < g.seen.at.size() && n < 24; i += i < seenFrom + 6 ? 1 : 4, ++n)
    {
        const navway::Seen::P& p = g.seen.at[i];
        const float z = std::max(0.01f, p.at[2]);
        snprintf(b, sizeof b, " (%.1f %.1f %.1f s%.0f %.0f,%.0f)", p.at[0], p.at[1], p.at[2], p.s, g.c.cx + g.c.sx * p.at[0] / z, g.c.cy + g.c.sy * p.at[1] / z);
        out += b;
    }
    for (const auto& h : g.seen.hidden)
        snprintf(b, sizeof b, " hidden %.0f-%.0f", h.first, h.second), out += b;
    return out;
}
} // namespace h2nav
