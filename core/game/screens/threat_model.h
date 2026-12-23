// The threat sphere's facts for one frame (GitHub 86, audit 284_ section 3.1): the plain values a HUD
// (modules\hud\src\h2_gamefill.h, h2\h2_sphere.h) turns into marks, the same for any that wants them. Each field is what the game says
// now: the camera and its kind, the player ship's pose and size, the scanner's range, every hostile ship near, every ship
// that fires at, hits or launched at the player and every missile homing on the player. Made once a frame in HUD 2's
// flight by the pure threat_rules.h from threat_screen.cpp's reads and HUD 2's own (hud2.cpp ThreatFrame). No pointer, so
// it can be written down as it stands: `Fields` below lists every member once (modules\hud\src\hud2_state_io.h's writer,
// reader and layout check; its pin there fails the build when a member changes and the list does not).
#pragma once
#include "fields.h"

#include <cstdint>
#include <vector>

namespace threatmodel
{
using fields::OptionalMember;
using fields::OptionalValue;
// The game's own camera kind: which of the space state's cameras its current-camera pointer names
// (docs\game\engine.md "Frame / game state" 0x679738 and "Field of view": the camera set exe::CameraSet).
enum CameraKind
{
    Chase,   // the third-person camera: the shell round the ship
    Cockpit, // no ship to stand round: the small sphere over the arch
    Turret,  // the small sphere, measured from the camera's frame (284_ section 2 row 8)
    Rear,    // the look-back camera: the small sphere until card G says otherwise (284_ section 7 G)
    Other    // any other or unknown: the small sphere (fails closed, 284_ section 3.3)
};
// The camera as fl::CameraView holds it: rot's columns are its right / up / back, it looks along -back; the projection
// pixel = c + s * (view.xy / -view.z) (docs\game\input.md "Cameras and projection").
struct Camera
{
    float rot[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, pos[3] = {};
    float cx = 0, cy = 0, sx = 1, sy = -1, nearPlane = 3;
};
// One threat as the game says it is now.
struct Threat
{
    uint32_t id = 0;
    bool missile = false;
    float pos[3] = {};
    float dist = 0;        // to the player's ship (m)
    float radius = 0;      // its own size (m), 0 unknown
    float tti = 99;        // a missile: seconds until it is here
    bool targets = false;  // its own target is the player
    bool isTarget = false; // it is the player's target
    bool firing = false;   // rounds of its fly at the player now
    int hits = 0;          // the game's hit reports of this frame whose round, missile or blast is its (every one: never
                           // capped or gathered across frames)
    bool launched = false; // a missile of its homing on the player was first seen this frame
    uint32_t owner = 0;    // a missile: the ship that launched it (0 unknown); a ship: 0
    // a ship: its range rate to the player (m/s, positive = closing; rangerate::FromVelocity of the physics' velocities of both
    // ships, threat_screen.cpp Now), read when closingOk (else 0)
    float closing = 0;
    // how far its rounds come (m; space::GunReach Reach()), 0 unread or no gun; of the objects' list's last full read: one tick
    // old at most (threat_rules.h ObjectList)
    float reach = 0;
    bool closingOk = false; // `closing` was read (a missile or a failed read: false)
    bool arrived = false;   // a ship: this frame is its first listed as hostile this flight (threat_rules.h Carry::hostiles)
    // its share of this frame's fall of the player's shield / hull that was a hit (hit points; reticlemodel::Hit.points,
    // reported): 0 none of it, -1 unknown (the meter unread, no shield, a baseline frame, a fall no report could be tied to;
    // a missile: always, its hits are its launcher's). The fall is split equally over the reports it is tied to, each
    // report's share given to its attacker (threat_rules.h "the falls"): sized by the meters, not by the munition (a report
    // names no munition), and which attacker is the game's report's own owner (checked in game per shooter, 28 Nov 2026:
    // research\experience\runs\r2attr_2026-11-28). A fall whose missile report came a frame late: -1 in its own frame, its
    // shares in the next frame's
    float hitShield = -1;
    float hitHull = -1;
    // "firing at us", hit or not (threat_rules.h "the rounds"; a missile: all 0 / -1 / false). Of an owner hostile to the
    // player or targeting it only. A round is aimed at the player when its straight path
    // relative to the ship comes within kTowardM (80 m) of its centre within kTowardSec (1.5 s), both velocities the game's
    // now; it arrives when it also lives to that closest approach (its path within speed x its munition's lifetime)
    int rounds = 0;      // its rounds arriving now
    int roundsNear = 0;  // of them, those whose path passes within the near radius (the ship's radius + kNearMissM)
    int nearMisses = 0;  // its arriving rounds that ended this frame with no gun round report of its own as they left, and
                         // were seen within the near radius (flying on past it, or ending beside the ship): an event
    int missiles = 0;    // its missiles / torpedoes in flight homing on the player now (CGuided::get_target)
    float sinceShot = -1; // seconds since its newest round was first aimed at the player, -1 none this flight
    bool firingAt = false; // a round of its aimed at the player now (arriving or not), or within kFiringHoldSec (1 s)
    // what it is, as the objects' list read it (threat_rules.h ObjectRead): a ship (a missile, a solar: false), and one
    // whose attitude answer was read and is hostile (one listed only by a deed, a neutral that fired: false):
    // the flight HUD's facts carry both (modules\hud\src\h2_threatsfill.h)
    bool ship = false;
    bool hostile = false;
    bool deed = false; // it did something to the player this frame: listed for that, whatever its attitude (a missile: false)
    // its body, every frame (space::ObjectMotionOf; a missile: its velocity alone): its archetype's id (0 unread), its turn (world,
    // row-major; the columns its right / up / back, as shipRot) and its velocity (world, m/s)
    uint32_t arch = 0;
    bool poseOk = false, velOk = false;
    float rot[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, vel[3] = {};
};
// What a round, a missile or a mine is: its object's class and its munition's own data (space.h MunitionRead), never a name.
enum ShotKind
{
    GunRound,
    HomingMissile, // its seeker takes a target
    Rocket,        // a guided object whose seeker does not: it flies straight
    Torpedo,       // its munition's hp_type is the torpedo's
    Disruptor,     // its munition stops a cruise
    MineShot,
    KindUnread // its munition could not be read: no kind, no damage, no blast (never a gun's by default)
};
// What will come of it if both fly on as they do now: a round's straight path, a homing one's time against its life.
enum ShotForecast
{
    WillArrive,   // within the ship's radius (its explosion's beyond it)
    WillPassNear, // within the near radius (threat_rules.h NearRadius)
    WillGoWide,   // farther off, or no path at the ship
    WillFallShort // its life ends before it is here
};
// How it ended. A round that leaves the game's list says nothing: the hit report that names it comes up to kPendingSec later.
enum ShotEnd
{
    InFlight,
    HitMe,     // the game reported its hit
    MissedNear, // it flew on past the ship, within the near radius
    MissedWide, // ... farther off
    DiedShort,  // its life ran out before it was here
    Stopped,    // gone with life left and no report: something else took it (a rock, another ship; a missile shot down), or it
                // struck and the game said nothing. Which is not known: 5 to 41 shots of 100 in SaveG004's fight, at the hull and
                // 80-110 m off it, 1 of 100 under 8 bombers (10 Dec 2026)
    EndUnsaid   // gone from the game's list, its report still possible
};
// One round, missile, torpedo, disruptor, rocket or mine that comes or came at the player: every one, none thinned out.
struct Shot
{
    uint32_t serial = 0; // its own number this flight, the same from its first frame here to its last (the game numbers no round)
    uint32_t id = 0;     // its space id, 0 a round (the game gives it none)
    uint32_t owner = 0;  // the ship or solar that fired, launched or dropped it
    uint32_t arch = 0;   // its munition's archetype id, 0 unread
    int kind = KindUnread; // ShotKind
    bool homing = false; // it homes on the player now (the game's own target of it)
    bool velOk = false;
    float pos[3] = {}, vel[3] = {}; // world, m and m/s: its velocity is the munition's speed plus its shooter's own
    float hull = 0, energy = 0;     // a hit's damage, its explosion's with it (the data's numbers)
    float blast = 0;                // its explosion's radius (m), 0 none
    float first[3] = {};            // where it was first seen, and how far from the ship it was then
    float firstDist = 0;
    float age = 0;  // seconds since
    float left = -1; // seconds of its life left, -1 unread
    float miss = -1; // how near its path comes to the ship's middle (m); -1 no path (a homing one)
    float tti = 99;  // seconds until it is here or at its nearest
    int forecast = WillArrive; // ShotForecast, as last read
    int end = InFlight;     // ShotEnd; an ended one stays kEndedKeepSec, at its last place
    float since = -1;       // seconds since it ended or left the game's list, -1 flying
};
// Why a threat is none any more.
enum GoneWhy
{
    GoneDestroyed, // its hull was read at 0
    GoneDocked,    // it was docking, jumping or on a lane as last read
    GoneFar,       // beyond the range the list takes
    GoneCalm,      // no longer hostile, or what it did is over
    GoneUnsaid     // it left the system's objects and no read says why
};
// A ship or solar that was a threat and is none: as it last was, for kGoneKeepSec, so that a drawing can let it go.
struct Gone
{
    Threat last;
    int why = GoneUnsaid;
    float since = 0;
};
struct Model
{
    bool flying = false;   // in space, the HUD's flight frame stands (else a drawing resets and shows nothing)
    bool camOk = false;    // the camera was read (else nothing is shown: fails closed)
    int camera = Other;    // CameraKind
    Camera cam;
    float shipPos[3] = {}, shipRot[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // rot's columns: the ship's right / up / back
    float shipRadius = 0;  // the player ship's physical radius (m), 0 unknown
    float scanRange = 0;   // the mounted scanner's range (m), 0 unread (then threat_rules.h kNearUnreadM: 284_ 3.1)
    std::vector<Threat> threats;
    int reports = 0;  // the game's hit reports on the player this frame (rounds, blasts, bumps: the damage indicator's inputs)
    int unpaired = 0; // of them, the ones that lit no threat (a bump, no source seen, an attacker not in the player's system)
    float shipVel[3] = {};    // the player's velocity (world, m/s): a shot's as seen from the ship is its own less this
    std::vector<Shot> shots;  // what comes at the player, and what did a moment ago
    std::vector<Gone> gone;   // the threats of a moment ago
};

// One frame of a recorded trace (`hud2 threat trace`, one JSON object a line in the lists' format below): the frame's clock (HUD 2's, seconds), its step and its facts.
struct Frame
{
    double t = 0;
    float dt = 0;
    Model model;
};

// Every member once, in order: v(name, member) (modules\hud\src\hud2_state_io.h's writer, reader and layout check, whose
// unqualified Fields(v, x) finds these beside the structs; no forwarder there, as for reticle_model.h's lists).
template <class V> void Fields(V& v, Camera& x)
{
    v("rot", x.rot), v("pos", x.pos), v("cx", x.cx), v("cy", x.cy), v("sx", x.sx), v("sy", x.sy), v("near", x.nearPlane);
}
template <class V> void Fields(V& v, Threat& x)
{
    v("id", x.id), v("missile", x.missile), v("pos", x.pos), v("dist", x.dist), v("radius", x.radius), v("tti", x.tti),
        v("targets", x.targets), v("is_target", x.isTarget), v("firing", x.firing), v("hits", x.hits),
        v("launched", x.launched), v("owner", x.owner), v("closing", x.closing), v("reach", x.reach),
        v("closing_ok", x.closingOk), v("arrived", x.arrived), v("hit_shield", x.hitShield), v("hit_hull", x.hitHull),
        v("rounds", x.rounds), v("rounds_near", x.roundsNear), v("near_misses", x.nearMisses), v("missiles", x.missiles),
        v("since_shot", x.sinceShot), v("firing_at", x.firingAt), v("ship", x.ship), v("hostile", x.hostile), v("deed", x.deed),
        v("arch", x.arch), v("pose_ok", x.poseOk), v("vel_ok", x.velOk), v("rot", x.rot), v("vel", x.vel);
}
template <class V> void Fields(V& v, Shot& x)
{
    v("serial", x.serial), v("id", x.id), v("owner", x.owner), v("arch", x.arch), v("kind", x.kind), v("homing", x.homing),
        v("vel_ok", x.velOk), v("pos", x.pos), v("vel", x.vel), v("hull", x.hull), v("energy", x.energy), v("blast", x.blast),
        v("first", x.first), v("first_dist", x.firstDist), v("age", x.age), v("left", x.left), v("miss", x.miss), v("tti", x.tti),
        v("forecast", x.forecast), v("end", x.end), v("since", x.since);
}
template <class V> void Fields(V& v, Gone& x) { v("last", x.last), v("why", x.why), v("since", x.since); }
template <class V> void Fields(V& v, Model& x)
{
    v("flying", x.flying), v("cam_ok", x.camOk), v("camera", x.camera), v("cam", x.cam), v("ship_pos", x.shipPos),
        v("ship_rot", x.shipRot), v("ship_radius", x.shipRadius), v("scan_range", x.scanRange), v("threats", x.threats),
        v("reports", x.reports), v("unpaired", x.unpaired);
    // (later than the first records: left out of one at rest)
    OptionalValue(v, "ship_vel", x.shipVel, x.shipVel[0] == 0 && x.shipVel[1] == 0 && x.shipVel[2] == 0);
    OptionalMember(v, "shots", x.shots), OptionalMember(v, "gone", x.gone);
}
template <class V> void Fields(V& v, Frame& x) { v("t", x.t), v("dt", x.dt), v("model", x.model); }
} // namespace threatmodel
