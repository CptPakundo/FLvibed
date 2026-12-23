// The threat sphere's facts as pure rules (GitHub 86, audit 284_ section 3.1): what threat_screen.cpp and HUD 2's frame
// read this frame (In) in, the frame's model (threat_model.h) out, with the events the sphere shows: every hit report on
// the player lit on the ship whose round, missile or blast it was, a launch on a missile's first sight and an arrival on a
// ship's first frame listed as hostile; per ship also its closing speed and gun reach (of the screen's reads) and its share
// of the frame's hit falls of the player's shield and hull (Step's "the falls"). Every event is
// passed on in the frame it happens, one per event, never gathered, capped or thinned (the maintainer's "every hit at the
// game's own rate"). What the rules carry from frame to frame is the caller's (Carry). No game, clock
// or file: the unit tests run them (tests\unit\threat_facts_test.cpp).
//
// The attacker of a hit is the game's own: the host stamps each damage indicator report with the object the game was
// reporting at that moment (a round's or a colliding missile's hit through the client ship's slot 105, a blast through
// Action_Explode::Create) and that object's owner (CProjectile::get_owner); audit 299_ R6, docs\game\README.md
// HUD_DamageIndicator. So no window and no prediction pairs a report with a round here: a report with no source lights
// nothing (fails closed, counted).
#pragma once
#include "threat_model.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace threatrules
{
// An object of the player's system as the screen read it (space::Contacts), the player's own ship left out: every ship,
// every hostile solar with guns (a station, a weapons platform), and any other object that fired at, hit or launched at the
// player.
struct ObjectRead
{
    uint32_t id = 0;
    bool ship = false;
    float pos[3] = {};
    float dist = 0;       // to the player's ship (m)
    float radius = 0;     // its physical radius (space::Obstacles), 0 unknown
    bool hostile = false; // the game's attitude answer was read and is hostile (attitude.h); a dead one never
    bool targets = false; // its own target is the player (CShip::get_target; a solar's is never read)
    bool closingOk = false; // `closing` was read
    float closing = 0;      // m/s toward the player (positive = closing), when closingOk
    float reach = 0;        // its gun reach (m, space::GunReach Reach()), 0 unread or none
    bool dead = false;      // its hull was read at 0
    bool leaving = false;   // a ship in a docking sequence, jumping or on a lane as read
    // its body (space::ObjectMotionOf), of the ones that can be listed (Listable) alone
    uint32_t arch = 0;
    bool poseOk = false, velOk = false;
    float rot[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, vel[3] = {};
};

// What a projectile is, from its munition's own data (space.h MunitionRead)
struct Munition
{
    uint32_t arch = 0;                  // 0: not read, nor anything below
    int kind = threatmodel::KindUnread; // threatmodel::ShotKind
    float hull = 0, energy = 0, blast = 0, seekDist = 0;
};

// A guided missile or torpedo homing on the player (space::Missiles, its target the player's ship); and any other guided
// object or mine in flight (In::loose).
struct MissileRead
{
    uint32_t id = 0, owner = 0;
    float pos[3] = {};
    float dist = 0;
    bool velOk = false;  // its own velocity was read (CObject::get_velocity, the game's value now)
    float vel[3] = {};
    float closing = 0;   // m/s toward the player from the game's positions between frames (space::Missile closing), 0 none
    float left = -1;     // seconds of its life left, -1 unread
    Munition what;
};

// One of the game's hit reports on the player (the host's damage indicator hook: hostcalls PlayerHitsSince, HitReport).
struct ReportRead
{
    uint32_t seq = 0;    // its sequence (the same numbers HUD 2's hit report and the reticle's facts count)
    int kind = 0;        // 1 a source (a round or a blast), 2 a contact (a bump)
    int via = 0;         // 0 no source seen, 1 a munition's hit (round or colliding missile), 2 a blast
    int cls = 0;         // the source's class: 0 other, 1 gun round, 2 missile / torpedo, 3 mine
    uint32_t owner = 0;  // the ship (or solar) that fired, launched or dropped it, 0 unknown or none
    uint32_t object = 0; // the projectile's own id, 0 unknown
};

// A gun round of another object in flight near the player (space::RoundsNear: CBeam, as the game holds it now).
struct RoundRead
{
    uint32_t id = 0;    // its space id (CSimple::get_id: what a hit report names as ReportRead::object), 0 unread
    uint64_t key = 0;   // the game's object (its address: a second identity while the id is unread)
    uint32_t owner = 0; // the ship or solar that fired it (CProjectile::get_owner)
    float pos[3] = {}, vel[3] = {};
    float left = -1;    // seconds of its life left (the game's own count of it; -1 unread): its path ends there
    Munition what;
};

struct In
{
    bool flying = false; // in space, HUD 2 in its flight, no menu that holds the HUD under it, no letterbox
    double now = 0;      // the frame's clock (seconds)
    uint32_t loads = 0;  // the game's loads so far (a load runs inside one frame)
    uint32_t player = 0, shipArch = 0; // the player ship's space id and archetype (a change: a new flight)
    uint32_t system = 0;               // the player's system (a change: another one's objects and numbers: a new flight)
    bool camOk = false;
    threatmodel::Camera cam;
    int camera = threatmodel::Other;
    bool poseOk = false; // HUD 2's fl::PlayerKinematics this frame
    float shipPos[3] = {}, shipRot[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, shipVel[3] = {};
    float shipRadius = 0;
    uint32_t targetId = 0;
    float scanRange = 0; // the mounted scanner's range (CEScanner::GetRadarRange), 0 unread
    std::vector<ObjectRead> objects;
    std::vector<uint32_t> firing; // owners of rounds flying at the player now (also made from `rounds` here: Toward)
    bool roundsRead = false;        // `rounds` was read this frame (false: no round is known, none is aged)
    std::vector<RoundRead> rounds;  // every round of another object within kRoundsListM (the "firing at us" reader)
    int roundsWalked = 0;           // the game's rounds walked to find them (the reader's cost goes with it)
    std::vector<MissileRead> missiles;
    std::vector<MissileRead> loose; // the other guided objects in flight (a rocket, one homing elsewhere or on nothing) and the mines
    bool reportsRead = false;// the host's report list answered (false: no host call: no report is known)
    uint32_t reportSeq = 0;   // the newest report's sequence (0 none yet)
    std::vector<ReportRead> reports; // the reports after Carry::reportSeq, oldest first (the newest the host keeps if more)
    // this frame's falls of the player's shield and hull that were hits, in hit points (HUD 2's reticle facts of the same
    // frame, made before these: reticlemodel::Hit with `reported`; a drain, a zone's step, is none of them): 0 none, -1 the
    // meter unread (no shield mounted, no ship read)
    float fallShield = -1, fallHull = -1;
};

struct Carry
{
    bool primed = false; // a frame was seen: its values are the comparison for this one
    double at = 0;
    uint32_t loads = 0, player = 0, shipArch = 0, system = 0;
    uint32_t reportSeq = 0; // the last report taken (the screen asks for the ones after it)
    struct Seen
    {
        uint32_t id = 0;
        double at = 0;
        int cls = 0;     // an untaken report's: its source's class (ReportRead::cls; 0 a lost one)
        float left = -1; // a missile's: its life left as last read (MissileRead::left)
    };
    std::vector<Seen> seen; // the missiles seen this flight (a launch is a missile's first sight)
    std::vector<Seen> hostiles; // the ships listed as hostile this flight (an arrival is a ship's first frame so listed)
    // the reports no fall has taken yet, within kFallWindowSec: `id` the attacker it lit, 0 none (a bump, no source, not
    // here, lost); a fall's share for those goes to no one
    std::vector<Seen> untaken;
    // the last frame's hit falls (points by band, 0 none) that had no report to tie to: this frame's missile reports may
    // take them (Step "the falls")
    bool pending = false;
    float pendingFall[2] = {};
    // since the flight began (debug: the game's events against the model's)
    unsigned frames = 0, reports = 0, lit = 0, unpaired = 0, bumps = 0, noSource = 0, notHere = 0, lost = 0, launches = 0;
    unsigned arrivals = 0;
    unsigned falls = 0, fallsUntied = 0; // the frames whose hit falls were split over reports; those with no report to tie to
    unsigned fallsLate = 0, reportsStale = 0; // of the falls, those tied a frame late (a missile's report); reports no fall took
    float fallPoints = 0, givenPoints = 0; // the hit points of the split falls; of them, given to a listed attacker
    unsigned speedGame = 0, speedClosing = 0, speedGuess = 0; // missiles' time to impact by its source (the fallbacks)

    // ---- the "firing at us" reader (Step's "the rounds"): every round near the player, by its game object and owner (the
    // game gives a round no id: CSimple::get_id read 0 for every round, 28 Nov 2026) and the continuity of its flight; and
    // every guided object and mine, by its space id. The ones that come at the player are followed to one end
    struct Round
    {
        uint32_t id = 0, owner = 0;
        uint64_t key = 0;
        float pos[3] = {}, vel[3] = {}; // as last read
        float rel[3] = {};              // its position less the ship's, as last read
        float first[3] = {};            // where it was first seen, how far from the ship, and when
        float firstDist = 0;
        double firstAt = 0;
        float miss = -1, t = 99;        // the last read's closest approach of its path (m, to the ship's centre) and time to it
        float closest = 1e9f;           // the closest it came as seen (m: over each step between two reads), once it came at us
        float left = -1;                // seconds of its life left as last read, -1 unread
        bool velOk = true, homing = false;
        Munition what;
        uint32_t serial = 0;            // threatmodel::Shot's, once it came at us
        double at = 0;                  // last seen
        double goneAt = -1;             // the first frame it was missing (-1 still seen): its report may come then
        bool aimed = false;             // it was once aimed at the player (its owner's shot at us)
        bool shot = false;              // it was once on a path at the player, whatever its time (threatmodel::Shot)
        bool followed = false;          // it was once arriving (Arrives) while the flight was watched: it counts in `fire`
        bool ended = false;             // it hit or passed (held while the game still lists it)
        bool drop = false;              // done with: taken off the list this frame
        bool hostile = false;           // its owner is hostile to or targets the player (the facts count it)
    };
    std::vector<Round> rounds; // (at most kMaxRounds)
    std::vector<Round> guided; // the guided objects and the mines that came at the player (as many as the game's own lists hold)
    uint32_t serial = 0;       // the last Shot::serial given this flight
    struct EndedShot
    {
        threatmodel::Shot shot; // as it last was
        double at = 0;          // when it ended or left the game's list
    };
    std::vector<EndedShot> endedShots; // within kEndedKeepSec
    std::vector<threatmodel::Threat> listed; // the last frame's ships and solars
    struct GoneThreat
    {
        threatmodel::Threat last;
        int why = threatmodel::GoneUnsaid;
        double at = 0;
    };
    std::vector<GoneThreat> gone;  // within kGoneKeepSec
    std::vector<uint32_t> leaving; // the last frame's objects that were docking, jumping or on a lane
    std::vector<Seen> shooters; // per owner: its newest round first aimed at the player (`at`), this flight
    struct Report
    {
        uint32_t owner = 0, object = 0;
        double at = 0;
        bool used = false;
        int cls = 1; // ReportRead::cls
    };
    std::vector<Report> shotReports; // the rounds', missiles' and mines' reports within kReportedKeepSec: the hit join
    struct Fire
    {
        // since the flight began: rounds that arrived (followed) and how each ended: hit (a report of its owner as it left),
        // a near miss (seen within the near radius, no report), other (neither); `passed` of them seen flying on after
        // their closest approach; `expired` of the others left at the end of their life
        unsigned aimed = 0, followed = 0, hit = 0, nearMisses = 0, other = 0, passed = 0, expired = 0;
        unsigned bands[5] = {}; // the ended non-hits by the closest seen beyond the ship's radius (m): in it, 0-10, 10-25, 25-50, 50+
        unsigned friendly = 0;  // rounds aimed at the player by an owner neither hostile nor targeting it (not counted)
        unsigned breaks = 0;    // a game object read again with a flight that does not continue (a new round in its place)
        unsigned noLife = 0;    // rounds with no life left read (their reach unknown: taken to arrive)
        unsigned unlisted = 0;  // near misses of an owner not listed as a threat that frame (not shown)
        unsigned frames = 0, mostNear = 0, mostWalked = 0; // frames read; the most rounds near / walked in one frame
        double walked = 0;      // rounds walked, summed over `frames`
    } fire;
    // TEST ONLY (`hud2 threat rounds on`): each followed round's end, for the checks
    struct Ended
    {
        double at = 0;
        uint32_t owner = 0;
        int how = 0;                // 1 hit, 2 near miss, 3 other
        bool passed = false, expired = false;
        float closest = 0, miss = 0, t = 0, travel = 0, speed = 0, left = 0, dist = 0; // dist: its last seen, to the centre
    };
    bool logRounds = false;
    std::vector<Ended> log;
};

constexpr double kGapSec = 1.0;        // a gap between two frames this long (a load, a switch of HUD): compare nothing across it
// a missile unseen this long is forgotten (a missile flies seconds: weapon_equip.ini lifetime); a ship not listed as hostile
// this long too (back after it: it arrives again)
constexpr double kSeenKeepSec = 30.0;
constexpr float kHostileListM = 5000;  // hostile ships listed within this or the scanner's range if more
constexpr float kNearUnreadM = 2500;   // the scanner's range while unread (the stock scanners')
constexpr float kLeastClosing = 30;    // m/s: a closing speed under this says nothing of the time (the prototype's rule)
constexpr float kGuessSpeed = 150;     // m/s: the last resort with no speed read at all (284_ finding 14: counted, logged)
// a report this long before a fall can be that fall's (reticle_rules.h kReportWindow, the reticle's own pairing)
constexpr double kFallWindowSec = 0.5;
constexpr size_t kMaxUntaken = 256;    // the reports kept for the falls (more in the window: the oldest go, as no one's)
// the "firing at us" reader: a round flies toward the player when its straight path relative to the ship comes within
// kTowardM of its centre within kTowardSec (threat_screen.cpp's former kFiringHorizon / kFiringReach, the prototype's)
constexpr float kTowardSec = 1.5f, kTowardM = 80;
constexpr float kRoundsListM = 2500;    // the rounds read: within this of the ship (a round flies <= ~1 km/s: 1.5 s ahead)
constexpr float kNearMissM = 25;        // a near miss: a round seen within this beyond the ship's radius
constexpr float kNearUnreadRadiusM = 10; // the ship's radius while unread
constexpr double kFiringHoldSec = 1.0;  // firingAt holds this long after the owner's last round aimed at the player
constexpr double kPendingSec = 0.1;     // a round gone from the list waits this long for its owner's report (a frame or two)
constexpr double kReportedKeepSec = 1.0; // a round's or missile's report kept this long for the join
constexpr double kEndedKeepSec = 1.0;    // an ended shot stays in the model this long: a drawing lets it go meanwhile
constexpr double kGoneKeepSec = 1.5;     // ... a threat that is none any more
constexpr float kLifeSlackSec = 0.02f;  // a round arrives if its path reaches the closest approach within its life + this
constexpr float kBreakM = 30;           // a game object read again this far off its flight is a new round in its place
constexpr size_t kMaxRounds = 2048;     // rounds held (more: the newest are not held, counted as aimed / arriving only)
constexpr size_t kMaxLog = 4096;        // TEST ONLY log entries kept until dumped

// A round's straight path relative to the player's ship (both velocities the game's, now): its time to the closest
// approach `t` (s; negative: already past it, flying away) and that closest distance `miss` (m, to the ship's centre: the
// line's, so the same before and after it). False: no pose, or no relative motion.
inline bool Path(const In& in, const RoundRead& r, float& t, float& miss)
{
    if (!in.poseOk)
        return false;
    float d[3], w[3], ww = 0, dw = 0;
    for (int k = 0; k < 3; ++k)
        d[k] = r.pos[k] - in.shipPos[k], w[k] = r.vel[k] - in.shipVel[k], ww += w[k] * w[k], dw += d[k] * w[k];
    if (!std::isfinite(ww) || !std::isfinite(dw) || ww < 1)
        return false;
    t = -dw / ww;
    float c2 = 0;
    for (int k = 0; k < 3; ++k)
        c2 += (d[k] + w[k] * t) * (d[k] + w[k] * t);
    miss = std::sqrt(c2);
    return std::isfinite(miss);
}
inline bool Toward(float t, float miss) { return t > 0 && t <= kTowardSec && miss <= kTowardM; }
inline float NearRadius(const In& in) { return (in.shipRadius > 0 ? in.shipRadius : kNearUnreadRadiusM) + kNearMissM; }
// The closest a straight step from `a` to `b` comes to the origin (both relative to the ship's centre).
inline float StepDist(const float a[3], const float b[3])
{
    float ab[3], aa = 0, abab = 0, aab = 0;
    for (int k = 0; k < 3; ++k)
        ab[k] = b[k] - a[k], aa += a[k] * a[k], abab += ab[k] * ab[k], aab += a[k] * ab[k];
    const float s = abab > 1e-6f ? std::min(1.0f, std::max(0.0f, -aab / abab)) : 0.0f;
    float d2 = 0;
    for (int k = 0; k < 3; ++k)
        d2 += (a[k] + ab[k] * s) * (a[k] + ab[k] * s);
    return std::sqrt(d2);
}
// Whether a round aimed at the player lives to its closest approach, `t` seconds away with `left` seconds of its life left.
// No life read: it arrives (fails toward the cue: a round that may reach the ship is shown).
inline bool Arrives(float t, float left) { return left < 0 || t <= left + kLifeSlackSec; }
// Whether the life left rose from `was` to `now`: a projectile's only falls, so this is another one in the same object or with
// the same number. Unread: it says nothing.
inline bool Rises(float was, float now) { return was >= 0 && now > was + 0.001f; }
inline float Between(const float a[3], const float b[3])
{
    const float d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
    return std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
}
// Whether an object can be a threat by its attitude and place alone: hostile, with guns where it is no ship, within `listM`
inline bool Listable(const ObjectRead& o, float listM) { return o.hostile && (o.ship || o.reach > 0) && o.dist <= listM; }
// The range the hostile are listed within: the scanner's where it is the larger (0: unread)
inline float ListRange(float scanRange) { return std::max(kHostileListM, scanRange > 0 ? scanRange : kNearUnreadM); }

inline bool Holds(const std::vector<uint32_t>& ids, uint32_t id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); }

// Forget the last frame: the next one is compared with nothing (no event on it). The counts stay (a fall still waiting
// for its report: untied).
inline void Unprime(Carry& c)
{
    Carry k;
    k.frames = c.frames, k.reports = c.reports, k.lit = c.lit, k.unpaired = c.unpaired, k.bumps = c.bumps;
    k.noSource = c.noSource, k.notHere = c.notHere, k.lost = c.lost, k.launches = c.launches, k.arrivals = c.arrivals;
    k.falls = c.falls, k.fallsUntied = c.fallsUntied + (c.pending ? 1 : 0), k.fallPoints = c.fallPoints;
    k.givenPoints = c.givenPoints, k.fallsLate = c.fallsLate, k.reportsStale = c.reportsStale;
    k.speedGame = c.speedGame, k.speedClosing = c.speedClosing, k.speedGuess = c.speedGuess;
    k.fire = c.fire, k.logRounds = c.logRounds, k.log = std::move(c.log); // (the rounds, shooters, reports go: another flight's)
    k.serial = c.serial;
    c = k;
}

// A missile's seconds to the player: its own velocity against the ship's (the game's values now), else the closing speed
// from its positions, else the last resort; `source` 0 / 1 / 2 says which.
inline float TimeToImpact(const In& in, const MissileRead& mi, int& source)
{
    const float dist = std::max(0.0f, mi.dist);
    if (mi.velOk && in.poseOk && dist > 0.001f)
    {
        float closing = 0;
        for (int k = 0; k < 3; ++k)
            closing += (mi.vel[k] - in.shipVel[k]) * (in.shipPos[k] - mi.pos[k]) / dist;
        source = 0;
        return dist / std::max(closing, kLeastClosing); // (turning away: as slow as the least closing)
    }
    if (mi.closing > kLeastClosing)
        return source = 1, dist / mi.closing;
    return source = 2, dist / kGuessSpeed;
}

// What an owner's rounds did this frame
struct FireDeed
{
    uint32_t id;
    int aimed, rounds, close, nearMisses; // (`near` is a Windows macro)
};
// One frame of the shots at the player: Rounds (the guns'), Guided (the missiles and the mines), then Give to the model; the
// rules the two share are the private ones.
// "Firing at us", whatever they hit (the maintainer, 28 Nov 2026: "We don't have as many cues for something firing at us,
// separate of whether or not it's hit us"): per owner its rounds flying toward the player now (Toward) and, of them, those that
// live to their closest approach (Arrives) and pass within the near radius; each arriving round followed to one end: hit (its
// owner's gun round report came as it left the game's list: the game names no round, so the join is by owner and time), near
// miss (no such report, and seen within the near radius: flying on past its closest approach, or ending beside the ship), or
// neither. A near miss is an event of the frame it is resolved in. A round's first frame aimed at the player is its owner's
// newest shot at us (the hold and the time since). Only owners hostile to the player or targeting it count (a friendly's rounds
// aimed past us at its own target do not).
// And every round of such an owner whose path comes within kTowardM, however long it still flies, is a Shot of the model from
// then to its end, with the guided objects and the mines that come at the player.
class ShotsPass
{
public:
    ShotsPass(const In& frame, Carry& carry, bool watched) : in(frame), c(carry), primed(watched), nearR(NearRadius(frame)) {}
    std::vector<FireDeed> fire;
    std::vector<uint32_t> firing; // the owners whose rounds fly at the player now, whatever their side

    // the gun rounds near
    void Rounds()
    {
        Carry::Fire& f = c.fire;
        ++f.frames, f.walked += in.roundsWalked;
        f.mostWalked = std::max(f.mostWalked, static_cast<unsigned>(std::max(0, in.roundsWalked)));
        f.mostNear = std::max(f.mostNear, static_cast<unsigned>(in.rounds.size()));
        for (const RoundRead& r : in.rounds)
        {
            if (!r.owner || r.owner == in.player)
                continue;
            float t = 0, miss = 0;
            if (!Path(in, r, t, miss))
                continue;
            Carry::Round* x = nullptr;
            for (Carry::Round& k : c.rounds)
                if (k.at < in.now && Continues(k, r))
                    x = &k;
            if (!x)
            {
                for (const Carry::Round& k : c.rounds)
                    if (k.owner == r.owner && k.key == r.key && k.at < in.now)
                        ++f.breaks; // (counted; the old one ends as missing)
                if (c.rounds.size() >= kMaxRounds)
                    continue;
                x = &First(c.rounds, r.id, r.owner, r.pos);
                x->key = r.key, x->hostile = HostileOwner(r.owner);
                f.noLife += r.left >= 0 ? 0 : 1;
            }
            const bool aimed = Toward(t, miss);
            const bool arrives = aimed && Arrives(t, r.left);
            if (aimed && !Holds(firing, r.owner))
                firing.push_back(r.owner);
            if (aimed && x->hostile)
            {
                FireDeed& d = FireOf(r.owner);
                ++d.aimed;
                if (arrives)
                    ++d.rounds, d.close += miss <= nearR ? 1 : 0;
            }
            if (aimed && !x->aimed)
            {
                x->aimed = true;
                if (primed && x->hostile)
                    ++f.aimed, Shooter(r.owner);
                else if (primed)
                    ++f.friendly;
            }
            Moved(*x, r.pos, r.vel, r.left, r.what, t, miss);
            if (x->hostile && t > 0 && miss <= kTowardM)
                Comes(*x);
            if (arrives && x->shot && primed && !x->followed && !x->ended)
                x->followed = true, ++f.followed;
            // flying on past its closest approach, out of the hull's sphere again: it missed
            if (x->shot && !x->ended && t <= 0 && Between(r.pos, in.shipPos) > nearR - kNearMissM)
                End(*x, false, true);
        }
        Left(c.rounds, true);
    }

    // The guided objects and the mines: one homing on the player, whoever sent it; of a hostile owner one whose straight path
    // comes at the player within its life (a rocket, a missile drawn off), a mine the player is within the reach of. Each by its
    // space id, to one end as the rounds (it may turn back: passing the ship is no end)
    void Guided()
    {
        for (const MissileRead& mi : in.missiles)
            GuidedOne(mi, true);
        for (const MissileRead& mi : in.loose)
            GuidedOne(mi, false);
        Left(c.guided, false);
    }

    // every one on its way and every one ended a moment ago (no more than the game's lists hold, the rounds kMaxRounds at most)
    void Give(threatmodel::Model& m) const
    {
        for (const std::vector<Carry::Round>* l : {&c.guided, &c.rounds})
            for (const Carry::Round& x : *l)
                if (x.shot && !x.ended)
                {
                    threatmodel::Shot s = ShotOf(x);
                    if (x.goneAt >= 0)
                        s.end = threatmodel::EndUnsaid, s.since = static_cast<float>(in.now - x.goneAt);
                    m.shots.push_back(s);
                }
        for (const Carry::EndedShot& e : c.endedShots)
            m.shots.push_back(e.shot), m.shots.back().since = static_cast<float>(in.now - e.at);
    }

private:
    const In& in;
    Carry& c;
    const bool primed;
    const float nearR;
    struct Side
    {
        uint32_t id;
        bool hostile;
    };
    std::vector<Side> sides;

    FireDeed& FireOf(uint32_t id)
    {
        for (FireDeed& f : fire)
            if (f.id == id)
                return f;
        fire.push_back({id, 0, 0, 0, 0});
        return fire.back();
    }
    void Shooter(uint32_t id) // its newest shot at us is now
    {
        bool known = false;
        for (Carry::Seen& s : c.shooters)
            if (s.id == id)
                known = true, s.at = in.now;
        if (!known)
            c.shooters.push_back({id, in.now});
    }
    // an owner counts when hostile to or targeting the player (as the objects read it); one not read: none (fails closed)
    bool HostileOwner(uint32_t id)
    {
        for (const Side& s : sides)
            if (s.id == id)
                return s.hostile;
        bool h = false;
        for (const ObjectRead& o : in.objects)
            if (o.id == id)
                h = o.hostile || o.targets;
        sides.push_back({id, h});
        return h;
    }
    // whether one read with `left` of its life can be `x` still: no more than it had, and `x` never off the game's list (none
    // comes back: what stands there a few frames on is the gun's next round, the same object in the same place)
    static bool SameLife(const Carry::Round& x, float left) { return x.goneAt < 0 && !Rises(x.left, left); }
    // the same round as before: the same game object and owner (and id, were one read), its life, at a place on its flight's
    // line (a pause stops it there: no clock is asked), flying the same way
    static bool Continues(const Carry::Round& x, const RoundRead& r)
    {
        if (x.owner != r.owner || x.key != r.key || x.id != r.id || !SameLife(x, r.left))
            return false;
        float vv = 0, rv = 0, along = 0, dd = 0;
        for (int k = 0; k < 3; ++k)
        {
            const float d = r.pos[k] - x.pos[k];
            vv += x.vel[k] * x.vel[k], rv += x.vel[k] * r.vel[k], along += d * x.vel[k], dd += d * d;
        }
        if (vv < 1)
            return dd <= kBreakM * kBreakM;
        const float a = along / std::sqrt(vv); // (m along the flight)
        return rv > 0.9f * vv && a > -kBreakM && dd - a * a <= kBreakM * kBreakM;
    }
    void GuidedOne(const MissileRead& mi, bool homing)
    {
        if (!mi.id || mi.owner == in.player)
            return;
        RoundRead r;
        std::copy(mi.pos, mi.pos + 3, r.pos), std::copy(mi.vel, mi.vel + 3, r.vel);
        float t = 99, miss = -1;
        const bool path = mi.velOk && Path(in, r, t, miss) && t > 0;
        if (!path)
            t = 99;
        if (homing)
        {
            int source = 0;
            t = TimeToImpact(in, mi, source);
        }
        Carry::Round* x = nullptr;
        for (Carry::Round& k : c.guided)
            if (k.id == mi.id && k.owner == mi.owner && SameLife(k, mi.left)) // (else its number on another: the old one ends as missing)
                x = &k;
        const bool seeks = mi.what.kind == threatmodel::MineShot && mi.dist <= mi.what.seekDist;
        if (!x)
        {
            if (!homing && !((seeks || (path && miss <= kTowardM && Arrives(t, mi.left))) && HostileOwner(mi.owner)))
                return;
            x = &First(c.guided, mi.id, mi.owner, mi.pos);
            x->hostile = true;
        }
        Comes(*x);
        Moved(*x, mi.pos, mi.vel, mi.left, mi.what, t, miss);
        x->velOk = mi.velOk, x->homing = homing;
    }
    Carry::Round& First(std::vector<Carry::Round>& list, uint32_t id, uint32_t owner, const float pos[3]) // first seen here
    {
        Carry::Round n;
        n.id = id, n.owner = owner;
        std::copy(pos, pos + 3, n.first), std::copy(pos, pos + 3, n.pos);
        for (int k = 0; k < 3; ++k)
            n.rel[k] = pos[k] - in.shipPos[k];
        n.firstDist = Between(pos, in.shipPos), n.firstAt = in.now;
        list.push_back(n);
        return list.back();
    }
    // one comes at us from now: its number, and the closest it came so far
    void Comes(Carry::Round& x)
    {
        if (!x.shot)
            x.shot = true, x.serial = ++c.serial, x.closest = Between(x.pos, in.shipPos);
    }
    // as read this frame
    void Moved(Carry::Round& x, const float pos[3], const float vel[3], float left, const Munition& what, float t, float miss)
    {
        float rel[3];
        for (int k = 0; k < 3; ++k)
            rel[k] = pos[k] - in.shipPos[k];
        if (x.shot && !x.ended)
            x.closest = std::min(x.closest, StepDist(x.rel, rel));
        std::copy(pos, pos + 3, x.pos), std::copy(vel, vel + 3, x.vel), std::copy(rel, rel + 3, x.rel);
        x.left = left, x.t = t, x.miss = miss, x.at = in.now;
        if (what.kind != threatmodel::KindUnread) // (a read that failed takes nothing back)
            x.what = what;
    }
    // the report that names it, else its owner's of its class, as it left; none: null
    Carry::Report* ReportOf(const Carry::Round& x, bool gun)
    {
        for (Carry::Report& g : c.shotReports)
            if (!g.used && (g.cls == 1) == gun && g.owner == x.owner && (!g.object || !x.id || g.object == x.id) && g.at >= x.at - 0.05)
                return &g;
        return nullptr;
    }
    // whether one that left the game's list had no life left
    static bool Expired(const Carry::Round& x)
    {
        return x.left >= 0 && x.left <= static_cast<float>(std::max(0.0, x.goneAt - x.at)) + kLifeSlackSec;
    }
    // a shot as the model gives it
    threatmodel::Shot ShotOf(const Carry::Round& x) const
    {
        using namespace threatmodel;
        Shot s;
        s.serial = x.serial, s.id = x.id, s.owner = x.owner, s.arch = x.what.arch, s.kind = x.what.kind, s.homing = x.homing;
        s.velOk = x.velOk, std::copy(x.pos, x.pos + 3, s.pos), std::copy(x.vel, x.vel + 3, s.vel);
        s.hull = x.what.hull, s.energy = x.what.energy, s.blast = x.what.blast;
        std::copy(x.first, x.first + 3, s.first), s.firstDist = x.firstDist, s.age = static_cast<float>(in.now - x.firstAt);
        s.left = x.left, s.miss = x.homing ? -1 : x.miss, s.tti = x.t;
        const float radius = in.shipRadius > 0 ? in.shipRadius : kNearUnreadRadiusM;
        s.forecast = !x.homing && x.miss < 0            ? WillGoWide
                     : !Arrives(x.t, x.left)             ? WillFallShort
                     : s.miss <= radius + x.what.blast   ? WillArrive // (a homing one's is -1)
                     : s.miss <= nearR                   ? WillPassNear
                                                         : WillGoWide;
        return s;
    }
    // how it ended: once for the model, and the arriving ones for the counts
    void End(Carry::Round& x, bool hit, bool passed)
    {
        using namespace threatmodel;
        Carry::EndedShot last;
        last.shot = ShotOf(x), last.at = x.goneAt >= 0 ? x.goneAt : in.now;
        last.shot.end = hit ? HitMe : passed ? (x.closest <= nearR ? MissedNear : MissedWide) : Expired(x) ? DiedShort : Stopped;
        c.endedShots.push_back(last);
        x.ended = true;
        if (!x.followed)
            return;
        Carry::Fire& f = c.fire;
        const float none[3] = {};
        Carry::Ended e;
        e.at = in.now, e.owner = x.owner, e.passed = passed, e.closest = x.closest, e.miss = x.miss, e.t = x.t, e.left = x.left;
        e.travel = Between(x.pos, x.first), e.speed = Between(x.vel, none), e.dist = Between(x.rel, none);
        e.expired = !passed && !hit && Expired(x);
        if (hit)
            e.how = 1, ++f.hit;
        else
        {
            const float beyond = x.closest - (nearR - kNearMissM);
            ++f.bands[beyond < 0 ? 0 : beyond < 10 ? 1 : beyond < 25 ? 2 : beyond < 50 ? 3 : 4];
            if (x.closest <= nearR)
                e.how = 2, ++f.nearMisses, ++FireOf(x.owner).nearMisses;
            else
                e.how = 3, ++f.other;
        }
        f.passed += passed ? 1 : 0, f.expired += e.expired ? 1 : 0;
        if (c.logRounds && c.log.size() < kMaxLog)
            c.log.push_back(e);
    }
    // the ones not seen now: one that came at us waits kPendingSec for its owner's report (a hit), then ends
    void Left(std::vector<Carry::Round>& list, bool gun)
    {
        for (Carry::Round& x : list)
        {
            if (x.at >= in.now)
                continue;
            if (!x.shot || x.ended)
            {
                x.drop = true;
                continue;
            }
            if (x.goneAt < 0)
                x.goneAt = in.now;
            Carry::Report* hit = ReportOf(x, gun);
            if (hit)
                hit->used = true;
            if (hit || in.now - x.goneAt >= kPendingSec || in.now < x.goneAt)
                End(x, hit != nullptr, false), x.drop = true;
        }
        list.erase(std::remove_if(list.begin(), list.end(), [](const Carry::Round& x) { return x.drop; }), list.end());
    }
};

// One frame. Fails closed: not flying -> an empty model; a gap, a load, a new ship or system -> nothing compared across (no hit, no
// launch on that frame: the reports and missiles already there are the baseline).
inline void Step(Carry& c, const In& in, threatmodel::Model& m)
{
    using namespace threatmodel;
    m = Model();
    if (!in.flying)
    {
        Unprime(c);
        return;
    }
    if (c.primed && (in.now - c.at > kGapSec || in.now < c.at || in.loads != c.loads || in.player != c.player ||
                     in.shipArch != c.shipArch || in.system != c.system))
        Unprime(c);
    const bool primed = c.primed;
    ++c.frames;
    m.flying = true;
    m.camOk = in.camOk && in.poseOk; // (no pose: nothing can stand round the ship)
    m.camera = in.camera, m.cam = in.cam;
    std::copy(in.shipPos, in.shipPos + 3, m.shipPos), std::copy(in.shipRot, in.shipRot + 9, m.shipRot);
    m.shipRadius = in.shipRadius > 0 ? in.shipRadius : 0;
    m.scanRange = in.scanRange > 0 ? in.scanRange : 0;
    std::copy(in.shipVel, in.shipVel + 3, m.shipVel);

    // what each object did this frame
    struct Deed
    {
        uint32_t id;
        bool firing, launched, missile;
        int hits;
        float shield, hull; // its shares of this frame's falls (points)
    };
    std::vector<Deed> deeds;
    auto deed = [&](uint32_t id) -> Deed& {
        for (Deed& d : deeds)
            if (d.id == id)
                return d;
        deeds.push_back({id, false, false, false, 0, 0, 0});
        return deeds.back();
    };
    auto here = [&](uint32_t id) {
        for (const ObjectRead& o : in.objects)
            if (o.id == id)
                return true;
        return false;
    };
    for (uint32_t id : in.firing)
        if (id && id != in.player)
            deed(id).firing = true;

    // ---- the game's hit reports: every one after the last taken, each lit on its own attacker (the first frame of a
    // flight takes them as its baseline: they came before it)
    if (in.reportsRead)
    {
        if (primed)
        {
            uint32_t given = 0;
            for (const ReportRead& r : in.reports)
            {
                if (r.seq <= c.reportSeq || r.seq > in.reportSeq)
                    continue;
                ++given, ++m.reports, ++c.reports;
                // (a gun round's hit, a missile's or a mine's hit or blast: the shots' join)
                if (r.kind == 1 && r.owner && ((r.via == 1 && r.cls == 1) || r.cls == 2 || r.cls == 3))
                {
                    Carry::Report g;
                    g.owner = r.owner, g.object = r.object, g.at = in.now, g.cls = r.cls;
                    c.shotReports.push_back(g);
                }
                bool litOne = false;
                if (r.kind != 1)
                    ++c.bumps;
                else if (r.via == 0 || r.owner == 0)
                    ++c.noSource;
                else if (r.owner == in.player || !here(r.owner))
                    ++c.notHere;
                else
                    ++deed(r.owner).hits, litOne = true;
                if (litOne)
                    ++c.lit;
                else
                    ++m.unpaired, ++c.unpaired;
                c.untaken.push_back({litOne ? r.owner : 0u, in.now, r.cls});
            }
            // reports the host no longer held (more in one frame than it keeps): known to have come, their attacker not
            const uint32_t gone = in.reportSeq - c.reportSeq > given ? in.reportSeq - c.reportSeq - given : 0;
            m.reports += static_cast<int>(gone), m.unpaired += static_cast<int>(gone);
            c.reports += gone, c.unpaired += gone, c.lost += gone;
            for (uint32_t i = 0; i < gone && i < kMaxUntaken; ++i)
                c.untaken.push_back({0u, in.now});
        }
        c.reportSeq = in.reportSeq;
    }

    // ---- the falls: this frame's hit falls of the shield and the hull (the reticle's) split equally over the reports
    // they are tied to, each report's share given to the attacker it lit (a bump's, a sourceless or a lost report's to no
    // one). A round's report comes before its fall, by 0 to about 6 frames (reticle_rules.h, audit 311_; the game check of
    // 28 Nov 2026: 0-49 ms at 110-170 fps, research\experience\runs\r2attr_2026-11-28), and one report frame's fall comes
    // before the next one's; so a fall takes the untaken reports of the NEWEST frame before this one, and the older
    // untaken are dropped as no fall's (their fall came already, merged into an earlier one, or never: a hit with no loss;
    // left, they were split into later falls of other ships). With none before, the fall takes this frame's own. With none
    // at all it waits one frame: a missile's or torpedo's report comes a frame AFTER its fall (the same game check), so
    // the next frame's reports of class 2 take it (shares given in that frame's model); a round's report then is no such
    // fall's (it comes before its own). Reports older than kFallWindowSec are no fall's. A hit fall nothing takes: its
    // attacker unknown (-1 for every threat in its frame). The split counts reports, not their kinds or sizes (a missile's
    // and a round's report weigh the same: one frame's two rounds of different guns are split equally).
    const size_t untakenBefore = c.untaken.size();
    c.untaken.erase(std::remove_if(c.untaken.begin(), c.untaken.end(),
                                   [&](const Carry::Seen& s) { return in.now - s.at > kFallWindowSec || in.now < s.at; }),
                    c.untaken.end());
    if (c.untaken.size() > kMaxUntaken)
        c.untaken.erase(c.untaken.begin(), c.untaken.end() - static_cast<std::ptrdiff_t>(kMaxUntaken));
    c.reportsStale += static_cast<unsigned>(untakenBefore - c.untaken.size());
    const float fall[2] = {std::isfinite(in.fallShield) ? in.fallShield : -1, std::isfinite(in.fallHull) ? in.fallHull : -1};
    bool sized[2] = {primed && fall[0] >= 0, primed && fall[1] >= 0};
    // split `points` (by band, 0 none) over the untaken reports `pick` names, give each its share, take them out
    auto tie = [&](const float points[2], auto pick) {
        size_t tied = 0;
        for (const Carry::Seen& s : c.untaken)
            tied += pick(s) ? 1 : 0;
        if (!tied)
            return false;
        ++c.falls;
        for (int b = 0; b < 2; ++b)
            c.fallPoints += points[b] > 0 ? points[b] : 0;
        for (const Carry::Seen& s : c.untaken)
            if (pick(s) && s.id)
            {
                Deed& d = deed(s.id);
                for (int b = 0; b < 2; ++b)
                    if (points[b] > 0)
                        (b ? d.hull : d.shield) += points[b] / static_cast<float>(tied);
            }
        c.untaken.erase(std::remove_if(c.untaken.begin(), c.untaken.end(), pick), c.untaken.end());
        return true;
    };
    // the last frame's fall that had no report: this frame's missile and torpedo reports (a gap or a load between: gone
    // with Unprime, untied)
    if (c.pending)
    {
        c.pending = false;
        if (primed && tie(c.pendingFall, [&](const Carry::Seen& s) { return s.at == in.now && s.cls == 2; }))
        {
            ++c.fallsLate;
            for (int b = 0; b < 2; ++b)
                sized[b] = sized[b] || c.pendingFall[b] > 0; // (its band known in this frame though this frame's meter is not)
        }
        else
            ++c.fallsUntied;
    }
    if ((sized[0] && fall[0] > 0) || (sized[1] && fall[1] > 0))
    {
        const float points[2] = {sized[0] && fall[0] > 0 ? fall[0] : 0, sized[1] && fall[1] > 0 ? fall[1] : 0};
        double newest = -1;
        for (const Carry::Seen& s : c.untaken)
            if (s.at < in.now)
                newest = std::max(newest, s.at);
        if (newest >= 0)
        {
            tie(points, [&](const Carry::Seen& s) { return s.at == newest; });
            const size_t left = c.untaken.size();
            c.untaken.erase(std::remove_if(c.untaken.begin(), c.untaken.end(), [&](const Carry::Seen& s) { return s.at < in.now; }),
                            c.untaken.end());
            c.reportsStale += static_cast<unsigned>(left - c.untaken.size());
        }
        else if (!tie(points, [&](const Carry::Seen& s) { return s.at == in.now; }))
        {
            // none to take: unknown in this frame (a late tie's shares in it too: fails closed), the next frame's missile
            // reports may take it
            c.pending = true;
            for (int b = 0; b < 2; ++b)
            {
                c.pendingFall[b] = points[b];
                if (points[b] > 0)
                    sized[b] = false;
            }
        }
    }

    // ---- missiles homing on the player: a launch is a first sight while the flight was already watched
    for (const MissileRead& mi : in.missiles)
    {
        if (!mi.id)
            continue;
        bool known = false;
        for (Carry::Seen& s : c.seen)
            if (s.id == mi.id && !Rises(s.left, mi.left)) // (more life than it had: another one with its number)
                known = true, s.at = in.now, s.left = mi.left;
        if (!known)
        {
            c.seen.push_back({mi.id, in.now, 0, mi.left});
            if (primed && mi.owner && mi.owner != in.player)
                deed(mi.owner).launched = true, ++c.launches;
        }
        if (mi.owner && mi.owner != in.player)
            deed(mi.owner).missile = true;
    }
    c.seen.erase(std::remove_if(c.seen.begin(), c.seen.end(),
                                [&](const Carry::Seen& s) { return in.now - s.at > kSeenKeepSec || in.now < s.at; }),
                 c.seen.end());

    // ---- the shots at the player (ShotsPass); its facts go only to threats listed by the rules below (`firing` keeps its
    // meaning and listing: any owner, no lifetime)
    c.shotReports.erase(std::remove_if(c.shotReports.begin(), c.shotReports.end(),
                                       [&](const Carry::Report& r) { return in.now - r.at > kReportedKeepSec || in.now < r.at; }),
                        c.shotReports.end());
    c.endedShots.erase(std::remove_if(c.endedShots.begin(), c.endedShots.end(),
                                      [&](const Carry::EndedShot& e) { return in.now - e.at > kEndedKeepSec || in.now < e.at; }),
                       c.endedShots.end());
    ShotsPass shots(in, c, primed);
    if (in.roundsRead && in.poseOk)
        shots.Rounds();
    for (uint32_t id : shots.firing)
        deed(id).firing = true; // (any owner, its reach not asked)
    if (in.poseOk)
        shots.Guided();
    shots.Give(m);
    const std::vector<FireDeed>& fire = shots.fire;
    c.shooters.erase(std::remove_if(c.shooters.begin(), c.shooters.end(),
                                    [&](const Carry::Seen& s) { return in.now - s.at > kSeenKeepSec || in.now < s.at; }),
                     c.shooters.end());

    // ---- the threats: hostile ships and armed solars near, and every object with a deed (whatever its attitude), then the
    // missiles
    const float listM = ListRange(m.scanRange);
    for (const ObjectRead& o : in.objects)
    {
        if (!o.id || o.id == in.player)
            continue;
        const Deed* d = nullptr;
        for (const Deed& x : deeds)
            if (x.id == o.id)
                d = &x;
        const bool hostile = Listable(o, listM);
        if (!d && !hostile)
            continue;
        Threat t;
        t.id = o.id, std::copy(o.pos, o.pos + 3, t.pos), t.dist = o.dist, t.radius = o.radius > 0 ? o.radius : 0;
        t.targets = o.targets, t.isTarget = in.targetId && o.id == in.targetId;
        t.ship = o.ship, t.hostile = o.hostile, t.deed = d != nullptr;
        t.arch = o.arch, t.poseOk = o.poseOk, t.velOk = o.velOk;
        std::copy(o.rot, o.rot + 9, t.rot), std::copy(o.vel, o.vel + 3, t.vel);
        if (d)
            t.firing = d->firing, t.hits = d->hits, t.launched = d->launched;
        t.hitShield = sized[0] ? (d ? d->shield : 0) : -1;
        t.hitHull = sized[1] ? (d ? d->hull : 0) : -1;
        c.givenPoints += (t.hitShield > 0 ? t.hitShield : 0) + (t.hitHull > 0 ? t.hitHull : 0);
        t.closingOk = o.closingOk && std::isfinite(o.closing); // (fails closed: a value that is no number is unread)
        t.closing = t.closingOk ? o.closing : 0;
        t.reach = std::isfinite(o.reach) && o.reach > 0 ? o.reach : 0;
        // its rounds and missiles at the player (the "firing at us" facts: Step's "the rounds")
        int aimedNow = 0;
        for (const FireDeed& f : fire)
            if (f.id == o.id)
                aimedNow = f.aimed, t.rounds = f.rounds, t.roundsNear = f.close, t.nearMisses = f.nearMisses;
        for (const Carry::Seen& s : c.shooters)
            if (s.id == o.id)
                t.sinceShot = static_cast<float>(in.now - s.at);
        t.firingAt = aimedNow > 0 || (t.sinceShot >= 0 && t.sinceShot <= kFiringHoldSec);
        for (const MissileRead& mi : in.missiles)
            t.missiles += mi.id && mi.owner == o.id ? 1 : 0;
        // an arrival: the first frame a ship is listed as hostile this flight, while the flight was already watched (the
        // hostiles of the first frame after a gap, a load or a new ship are its baseline); a ship listed only by a deed
        // (a neutral that fired) has not arrived until it is listed as hostile
        if (hostile && o.ship)
        {
            bool known = false;
            for (Carry::Seen& s : c.hostiles)
                if (s.id == o.id)
                    known = true, s.at = in.now;
            if (!known)
            {
                c.hostiles.push_back({o.id, in.now});
                if (primed)
                    t.arrived = true, ++c.arrivals;
            }
        }
        m.threats.push_back(t);
    }
    for (const FireDeed& f : fire) // (near misses of an owner no threat stands for: counted, not shown)
        if (f.nearMisses)
        {
            bool listed = false;
            for (const Threat& t : m.threats)
                listed = listed || (!t.missile && t.id == f.id);
            c.fire.unlisted += listed ? 0 : static_cast<unsigned>(f.nearMisses);
        }
    c.hostiles.erase(std::remove_if(c.hostiles.begin(), c.hostiles.end(),
                                    [&](const Carry::Seen& s) { return in.now - s.at > kSeenKeepSec || in.now < s.at; }),
                     c.hostiles.end());
    // ---- the threats of a moment ago: one listed the last frame and not this one, with why as far as a read says it; one
    // that is back is none of them
    for (const Threat& t : c.listed)
    {
        bool still = false;
        for (const Threat& n : m.threats)
            still = still || n.id == t.id;
        if (still)
            continue;
        Carry::GoneThreat g;
        g.last = t, g.at = in.now;
        const ObjectRead* o = nullptr;
        for (const ObjectRead& x : in.objects)
            o = x.id == t.id ? &x : o;
        g.why = !o                                ? (Holds(c.leaving, t.id) ? GoneDocked : GoneUnsaid)
                : o->dead                         ? GoneDestroyed
                : o->hostile && o->dist > listM   ? GoneFar
                                                  : GoneCalm;
        c.gone.push_back(g);
    }
    c.listed = m.threats; // (ships and solars: the missiles come after)
    c.leaving.clear();
    for (const ObjectRead& o : in.objects)
        if (o.leaving)
            c.leaving.push_back(o.id);
    c.gone.erase(std::remove_if(c.gone.begin(), c.gone.end(),
                                [&](const Carry::GoneThreat& g) {
                                    bool back = in.now - g.at > kGoneKeepSec || in.now < g.at;
                                    for (const Threat& n : m.threats)
                                        back = back || n.id == g.last.id;
                                    return back;
                                }),
                 c.gone.end());
    for (const Carry::GoneThreat& g : c.gone)
        m.gone.push_back({g.last, g.why, static_cast<float>(in.now - g.at)});
    for (const MissileRead& mi : in.missiles)
    {
        if (!mi.id)
            continue;
        Threat t;
        t.arch = mi.what.arch, t.velOk = mi.velOk, std::copy(mi.vel, mi.vel + 3, t.vel);
        t.id = mi.id, t.missile = true, std::copy(mi.pos, mi.pos + 3, t.pos), t.dist = mi.dist;
        t.targets = true, t.isTarget = in.targetId && mi.id == in.targetId, t.owner = mi.owner;
        int source = 0;
        t.tti = TimeToImpact(in, mi, source);
        ++(source == 0 ? c.speedGame : source == 1 ? c.speedClosing : c.speedGuess);
        m.threats.push_back(t);
    }

    c.primed = true, c.at = in.now, c.loads = in.loads, c.player = in.player, c.shipArch = in.shipArch, c.system = in.system;
}

// ---- the objects' list between full reads (audit 299_ FIX after verifier: a full space::Contacts scan every frame cost
// the facts ~110 us of their ~200). The screen reads the list in full (Contacts, Obstacles for the sizes, the scanner) on
// HUD 2's own model tick, whose Contacts scan the frame's memo hands it (space.h BeginFrame), and whenever a frame names
// an object (a round's, a report's, a missile's owner) the list does not hold; between, each listed object's position is
// read again every frame (with its turn and velocity where it can be a threat), its attitude, target, reach and size the
// list's (one tick old at most, ~0.1 s). Every hit, round and missile is still read every frame.
struct ObjectList
{
    bool valid = false;
    double at = 0;                      // the full read's clock (seconds, the caller's)
    uint32_t player = 0, loads = 0;     // whose flight it was read in
    std::vector<ObjectRead> objects;    // ships, and the other objects that did something this flight (its pos: of the read)
    std::vector<uint32_t> missing;      // owners the full read did not find (not asked again until the next one)
    std::vector<uint32_t> unarmed;      // the solars of this flight read to have no gun (not asked again)
    float scanRange = 0;                // the scanner's range of the read
};
constexpr double kListMaxAgeSec = 0.25; // a full read at least this often, whatever the tick (the tick is HUD 2's 10 Hz)

inline bool Lists(const ObjectList& l, uint32_t id)
{
    for (const ObjectRead& o : l.objects)
        if (o.id == id)
            return true;
    return false;
}

// Whether this frame reads the list in full: no list, HUD 2's tick (`tick`: its scan is this frame's already), another
// flight or load, the list too old (or the clock back), or an owner named this frame that the list neither holds nor missed.
inline bool NeedFullList(const ObjectList& l, bool tick, double now, uint32_t player, uint32_t loads, const std::vector<uint32_t>& owners)
{
    if (!l.valid || tick || l.player != player || l.loads != loads || now - l.at >= kListMaxAgeSec || now < l.at)
        return true;
    for (uint32_t id : owners)
        if (id && id != player && !Lists(l, id) && !Holds(l.missing, id))
            return true;
    return false;
}

// What a full read keeps: every ship, every hostile solar with guns; another object when it did something this frame or was
// kept before.
inline bool Keep(const ObjectList& before, const ObjectRead& o, const std::vector<uint32_t>& owners)
{
    return o.ship || (o.hostile && o.reach > 0) || Holds(owners, o.id) || (before.valid && Lists(before, o.id));
}
// Whether the rules are given it: the others that did nothing now are kept for later alone.
inline bool Given(const ObjectRead& o, const std::vector<uint32_t>& owners)
{
    return o.ship || (o.hostile && o.reach > 0) || Holds(owners, o.id);
}

// This frame's objects from the list: the Given, each as `now(object)` reads it (false: gone, left out), its distance to
// `me`, nearest first (as space::Contacts orders them).
template <class NowFn>
inline std::vector<ObjectRead> Objects(const ObjectList& l, const std::vector<uint32_t>& owners, const float me[3], NowFn now)
{
    std::vector<ObjectRead> out;
    for (const ObjectRead& o : l.objects)
    {
        if (!Given(o, owners))
            continue;
        ObjectRead n = o;
        if (!now(n))
            continue;
        const float dx = n.pos[0] - me[0], dy = n.pos[1] - me[1], dz = n.pos[2] - me[2];
        n.dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        out.push_back(n);
    }
    std::sort(out.begin(), out.end(), [](const ObjectRead& x, const ObjectRead& y) { return x.dist < y.dist; });
    return out;
}
} // namespace threatrules
