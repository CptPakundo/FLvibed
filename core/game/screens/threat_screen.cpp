// The threat sphere's own reads of the game: threat_screen.h.
#include "threat_screen.h"

#include "clock.h"
#include "flexe.h"
#include "game/ai.h"
#include "game/aim.h"
#include "game/fl.h"
#include "game/hostcalls.h"
#include "game/rangerate.h"
#include "game/space.h"
#include "log.h"

#include <algorithm>
#include <cmath>

namespace threatscreen
{
constexpr u32 kClassScanner = 1u << 19; // FLHookSDK Enums.hpp EquipmentClass Scanner
// The space state's cameras, as offsets in its camera set (exe::CameraSet; docs\game\input.md "Field of view": the
// cockpit's 0x678BA4, the chase camera's 0x678D48, the turret's 0x678F60, the rear view's 0x679098 in v1.1)
constexpr u32 kCockpitAt = 0xC, kChaseAt = 0x1B0, kTurretAt = 0x3C8, kRearAt = 0x500;
constexpr int kReports = 64;                                  // as many as the host keeps

static Stat g_stat;
const Stat& LastStat() { return g_stat; }

static int KindOf(u32 cam, u32 set)
{
    if (!cam || !set)
        return threatmodel::Other;
    return cam == set + kChaseAt     ? threatmodel::Chase
           : cam == set + kCockpitAt ? threatmodel::Cockpit
           : cam == set + kTurretAt  ? threatmodel::Turret
           : cam == set + kRearAt    ? threatmodel::Rear
                                     : threatmodel::Other;
}

// A munition as the rules take it: its kind from its class and its data (space.h MunitionRead)
static threatrules::Munition What(const space::MunitionRead& m)
{
    threatrules::Munition w;
    if (!m.arch)
        return w; // (unread: no kind; counted by space::MunitionOf, `shots` shows it)
    w.arch = m.arch, w.hull = m.hull, w.energy = m.energy, w.blast = m.blast, w.seekDist = m.seekDist;
    w.kind = m.mine              ? threatmodel::MineShot
             : m.cruiseDisruptor ? threatmodel::Disruptor
             : m.torpedo         ? threatmodel::Torpedo
             : m.seeker == 2     ? threatmodel::HomingMissile
             : m.seeker == 1     ? threatmodel::Rocket
                                 : threatmodel::GunRound;
    return w;
}

static float Apart(const float a[3], const float b[3])
{
    const float d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
    return std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
}

// An object as it is now: its place, and of one that can be a threat (`body`) its turn, velocity, archetype and closing speed
// too. False: gone
static bool Now(const threatrules::In& in, bool body, threatrules::ObjectRead& o)
{
    if (!body)
        return space::ObjectPos(o.id, o.pos);
    space::ObjectMotion m;
    if (!space::ObjectMotionOf(o.id, m))
        return false;
    std::copy(m.pos, m.pos + 3, o.pos), std::copy(m.rot, m.rot + 9, o.rot), std::copy(m.vel, m.vel + 3, o.vel);
    o.poseOk = true, o.velOk = m.velOk, o.arch = m.arch;
    const float rel[3] = {m.pos[0] - in.shipPos[0], m.pos[1] - in.shipPos[1], m.pos[2] - in.shipPos[2]};
    const float rv[3] = {m.vel[0] - in.shipVel[0], m.vel[1] - in.shipVel[1], m.vel[2] - in.shipVel[2]};
    o.closing = 0, o.closingOk = in.poseOk && m.velOk && rangerate::FromVelocity(rel, rv, o.closing);
    return true;
}

static threatrules::ObjectList g_list;      // the objects' list of the last full read
static u32 g_listSystem = 0;                  // (the system it is of)
static bool g_scannerRead = false;            // (of the last full read)
static u32 g_scannerArch = 0;
static unsigned g_frames = 0, g_fullReads = 0; // since launch: frames read, those that read the list in full

bool Read(threatrules::In& in, unsigned after, bool tick, unsigned loads, const std::vector<threatrules::Carry::Seen>& untaken)
{
    g_stat = Stat();
    const u32 player = space::PlayerShipId();
    if (!player)
        return false;
    in.player = player, in.system = fl::PlayerSystem();
    if (in.system != g_listSystem)
        g_list = threatrules::ObjectList(), g_listSystem = in.system; // (another system's objects)
    ++g_frames;

    // the camera and the game's own kind of it
    fl::CameraView v;
    in.camOk = fl::ReadCamera(v);
    if (in.camOk)
    {
        std::copy(v.rot, v.rot + 9, in.cam.rot), std::copy(v.pos, v.pos + 3, in.cam.pos);
        in.cam.cx = v.cx, in.cam.cy = v.cy, in.cam.sx = v.sx, in.cam.sy = v.sy, in.cam.nearPlane = v.nearPlane;
    }
    g_stat.camera = fl::CurrentCamera();
    g_stat.cameraSet = exe::CameraSet.ok() ? static_cast<u32>(exe::CameraSet.get()) : 0;
    in.camera = KindOf(g_stat.camera, g_stat.cameraSet);
    in.shipRadius = space::PlayerRadius();

    // every hit report after the last taken, with its source
    HitReport buf[kReports];
    int n = 0;
    u32 seq = 0;
    in.reportsRead = g_stat.hostCall = hostcalls::PlayerHitsSince(after, buf, kReports, &n, &seq);
    in.reportSeq = seq;
    std::vector<u32> owners;
    auto owner = [&](u32 id) {
        if (id && id != player && std::find(owners.begin(), owners.end(), id) == owners.end())
            owners.push_back(id);
    };
    for (int i = 0; i < n; ++i)
    {
        threatrules::ReportRead r;
        r.seq = buf[i].seq, r.kind = static_cast<int>(buf[i].kind), r.via = static_cast<int>(buf[i].via);
        r.cls = static_cast<int>(buf[i].cls), r.owner = buf[i].owner, r.object = buf[i].object;
        in.reports.push_back(r);
        owner(r.owner);
    }

    // every round near the player (one walk of the game's rounds: the "firing at us" facts follow them, threat_rules.h "the
    // rounds"), those flying at it now naming their owners; the missiles homing on it
    if (in.poseOk)
    {
        in.roundsRead = true;
        for (const space::RoundRead& r : space::RoundsNear(in.shipPos, threatrules::kRoundsListM, &in.roundsWalked))
        {
            threatrules::RoundRead x;
            x.id = r.id, x.key = r.key, x.owner = r.owner, x.left = r.left, x.what = What(r.what);
            std::copy(r.pos, r.pos + 3, x.pos), std::copy(r.vel, r.vel + 3, x.vel);
            in.rounds.push_back(x);
            float t = 0, miss = 0;
            if (x.owner && x.owner != player && threatrules::Path(in, x, t, miss) && threatrules::Toward(t, miss) &&
                std::find(in.firing.begin(), in.firing.end(), x.owner) == in.firing.end())
                in.firing.push_back(x.owner), owner(x.owner);
        }
    }
    for (const space::Missile& mi : space::Missiles())
    {
        if (mi.owner == player)
            continue;
        threatrules::MissileRead m;
        m.id = mi.id, m.owner = mi.owner, std::copy(mi.pos, mi.pos + 3, m.pos), m.dist = mi.distance;
        m.velOk = mi.velOk, std::copy(mi.vel, mi.vel + 3, m.vel), m.closing = mi.closing, m.left = mi.left, m.what = What(mi.what);
        if (mi.targetsPlayer)
            in.missiles.push_back(m), owner(mi.owner);
        else
            in.loose.push_back(m);
    }
    for (const space::Mine& mi : space::Mines())
    {
        if (mi.owner == player)
            continue;
        threatrules::MissileRead m;
        m.id = mi.id, m.owner = mi.owner, std::copy(mi.pos, mi.pos + 3, m.pos), m.dist = Apart(mi.pos, in.shipPos);
        m.velOk = mi.velOk, std::copy(mi.vel, mi.vel + 3, m.vel), m.left = mi.left, m.what = What(mi.what);
        in.loose.push_back(m);
    }
    for (const threatrules::Carry::Seen& s : untaken) // (a report's attacker, its share of a fall still to come)
        owner(s.id);

    // the objects: every ship, and any other object that did one of the above. In full (their sizes from the obstacles near)
    // on HUD 2's tick or when this frame names one the list lacks; else the list's, at the positions of now (threat_rules.h
    // ObjectList)
    float me[3] = {};
    const bool meOk = space::ObjectPos(player, me);
    threatrules::ObjectList& l = g_list;
    const double now = flclock::WallSec();
    if (threatrules::NeedFullList(l, tick, now, player, loads, owners) || !meOk)
    {
        static const threatrules::ObjectList kNone;
        const threatrules::ObjectList& before = l.player == player && l.loads == loads ? l : kNone; // (another flight keeps nothing)
        threatrules::ObjectList next;
        next.valid = meOk, next.at = now, next.player = player, next.loads = loads, next.missing = owners, next.unarmed = before.unarmed;
        float range = 0;
        g_scannerRead = ai::ScannerRange(range);
        next.scanRange = g_scannerRead ? range : 0;
        g_scannerArch = ai::MountedArch(kClassScanner);
        std::vector<space::Obstacle> near;
        const float listM = threatrules::ListRange(next.scanRange);
        if (meOk)
            near = space::Obstacles(me, listM, false); // (the objects' sizes only: the system's lethal zones would parse its file here)
        for (const space::Contact& c : space::Contacts())
        {
            if (!c.id || c.id == player)
                continue;
            const bool did = threatrules::Holds(owners, c.id);
            threatrules::ObjectRead o;
            o.id = c.id, o.ship = c.ship, std::copy(c.pos, c.pos + 3, o.pos), o.dist = c.distance;
            o.dead = c.health == 0, o.leaving = c.dockPort || c.jumping || c.lane;
            o.targets = c.targetsPlayer;
            if (c.ship)
                o.hostile = c.attitudeAsked && attitude::Hostile(c.attitude) && !o.dead;
            else if ((did ||c.distance <= listM) && !threatrules::Holds(next.unarmed, c.id))
            {
                // (a solar's attitude stands in no contact: asked here of the armed ones alone, most have no gun)
                float att = 0;
                space::GunReachRead g;
                if (!space::GunReach(c.id, g))
                    next.unarmed.push_back(c.id);
                else
                    o.reach = g.Reach(), o.hostile = !o.dead && space::AttitudeToPlayer(c.id, att) && attitude::Hostile(att);
            }
            if (!threatrules::Keep(before, o, owners))
                continue;
            for (const space::Obstacle& ob : near)
                if (ob.id == c.id)
                {
                    o.radius = ob.radius;
                    break;
                }
            next.missing.erase(std::remove(next.missing.begin(), next.missing.end(), c.id), next.missing.end());
            // a ship's gun reach on the full read only (the list carries it between, one tick old at most, as its attitude)
            if (did || threatrules::Listable(o, listM))
            {
                space::GunReachRead g;
                if (o.ship)
                    o.reach = space::GunReach(o.id, g) ? g.Reach() : 0;
                Now(in, true, o);
            }
            next.objects.push_back(o);
        }
        for (const threatrules::ObjectRead& o : next.objects) // (in the contacts' order, as read)
            if (threatrules::Given(o, owners))
                in.objects.push_back(o);
        l = std::move(next);
        ++g_fullReads;
        g_stat.fullRead = true;
    }
    else
    {
        const float listM = threatrules::ListRange(l.scanRange);
        in.objects = threatrules::Objects(l, owners, me, [&](threatrules::ObjectRead& o) {
            return Now(in, threatrules::Listable(o, listM) || threatrules::Holds(owners, o.id), o);
        });
    }
    in.scanRange = l.scanRange;
    g_stat.scannerRead = g_scannerRead, g_stat.scannerArch = g_scannerArch;
    g_stat.frames = g_frames, g_stat.fullReads = g_fullReads;
    return true;
}
} // namespace threatscreen
