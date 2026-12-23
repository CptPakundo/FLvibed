// HUD 2's facts of a fight (h2\h2_threats.h) from the frame's threat facts (core\game\screens\threat_model.h), every frame:
// each body and each shot turned from the world into the own ship's frame. Called by h2_reads.cpp beside h2edgesfill::Fill.
// Fails closed: no flight, or a ship whose own turn is not finite - nothing; a value not read stays unknown.
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "game/screens/threat_model.h"
#include "h2/h2_model.h"

#include <cmath>

namespace h2threatsfill
{
static_assert(h2::kShotRound == threatmodel::GunRound && h2::kShotMissile == threatmodel::HomingMissile && h2::kShotRocket == threatmodel::Rocket &&
                  h2::kShotTorpedo == threatmodel::Torpedo && h2::kShotDisruptor == threatmodel::Disruptor && h2::kShotMine == threatmodel::MineShot,
              "h2::ShotKind is threatmodel::ShotKind");
static_assert(h2::kShotArrives == threatmodel::WillArrive && h2::kShotPassesNear == threatmodel::WillPassNear &&
                  h2::kShotGoesWide == threatmodel::WillGoWide && h2::kShotFallsShort == threatmodel::WillFallShort,
              "h2::ShotForecast is threatmodel::ShotForecast");
static_assert(h2::kShotFlying == threatmodel::InFlight && h2::kShotHit == threatmodel::HitMe && h2::kShotMissedNear == threatmodel::MissedNear &&
                  h2::kShotMissedWide == threatmodel::MissedWide && h2::kShotDied == threatmodel::DiedShort &&
                  h2::kShotStopped == threatmodel::Stopped && h2::kShotUnsaid == threatmodel::EndUnsaid,
              "h2::ShotEnd is threatmodel::ShotEnd");
static_assert(h2::kGoneDestroyed == threatmodel::GoneDestroyed && h2::kGoneDocked == threatmodel::GoneDocked && h2::kGoneFar == threatmodel::GoneFar &&
                  h2::kGoneCalm == threatmodel::GoneCalm && h2::kGoneUnsaid == threatmodel::GoneUnsaid,
              "h2::GoneWhy is threatmodel::GoneWhy");

// a world vector in the frame of a turn (row-major, the columns right / up / back): x right, y up, z ahead
inline void Turned(const float rot[9], float a, float b, float c, h2::Vec3& out)
{
    const float x = a * rot[0] + b * rot[3] + c * rot[6], y = a * rot[1] + b * rot[4] + c * rot[7], z = -(a * rot[2] + b * rot[5] + c * rot[8]);
    if (std::isfinite(x) && std::isfinite(y) && std::isfinite(z))
        out.x.Set(x), out.y.Set(y), out.z.Set(z);
}
inline void Apart(const float rot[9], const float from[3], const float to[3], h2::Vec3& out)
{
    Turned(rot, to[0] - from[0], to[1] - from[1], to[2] - from[2], out);
}
// a value of the threat model: below `least` is its word for none
inline void Least(h2::Fact<float>& f, float v, float least = 0)
{
    if (!std::isfinite(v))
        return;
    if (v < least)
        f.SetNone();
    else
        f.Set(v);
}
inline void Id(h2::Fact<uint32_t>& f, uint32_t v)
{
    if (v)
        f.Set(v);
    else
        f.SetNone();
}
inline h2::ThreatBody BodyOf(const threatmodel::Model& t, const threatmodel::Threat& th)
{
    h2::ThreatBody b;
    b.id.Set(th.id);
    if (th.arch)
        b.arch.Set(th.arch);
    b.ship.Set(th.ship), b.hostile.Set(th.hostile);
    Apart(t.shipRot, t.shipPos, th.pos, b.pos);
    if (th.velOk)
        Apart(t.shipRot, t.shipVel, th.vel, b.vel);
    if (th.poseOk)
        Turned(t.shipRot, -th.rot[2], -th.rot[5], -th.rot[8], b.nose), Turned(t.shipRot, th.rot[1], th.rot[4], th.rot[7], b.up);
    if (th.radius > 0)
        b.radius.Set(th.radius);
    b.target.Set(th.isTarget), b.aims.Set(th.targets), b.firing.Set(th.firingAt), b.hits.Set(th.hits);
    if (th.reach > 0)
        b.reach.Set(th.reach);
    if (th.hitShield >= 0)
        b.shield.Set(th.hitShield);
    if (th.hitHull >= 0)
        b.hull.Set(th.hitHull);
    b.gone.SetNone(), b.since.SetNone();
    return b;
}
inline h2::ThreatShot ShotOf(const threatmodel::Model& t, const threatmodel::Shot& s)
{
    h2::ThreatShot o;
    o.serial.Set(static_cast<int>(s.serial)), Id(o.id, s.id), Id(o.owner, s.owner);
    if (s.arch) // (else its munition could not be read: what it is and does stays unknown)
    {
        o.arch.Set(s.arch), o.kind.Set(s.kind), o.hull.Set(s.hull), o.energy.Set(s.energy);
        if (s.blast > 0)
            o.blast.Set(s.blast);
        else
            o.blast.SetNone();
    }
    o.homing.Set(s.homing);
    Apart(t.shipRot, t.shipPos, s.pos, o.pos);
    if (s.velOk)
    {
        Apart(t.shipRot, t.shipVel, s.vel, o.vel);
        Least(o.speed, std::sqrt(s.vel[0] * s.vel[0] + s.vel[1] * s.vel[1] + s.vel[2] * s.vel[2]));
    }
    o.first.Set(s.firstDist), o.age.Set(s.age);
    if (s.left >= 0)
        o.left.Set(s.left);
    Least(o.miss, s.miss);
    if (std::isfinite(s.tti) && s.tti >= 0 && s.tti < 99)
        o.tti.Set(s.tti);
    else
        o.tti.SetNone();
    o.forecast.Set(s.forecast), o.end.Set(s.end), Least(o.since, s.since);
    return o;
}
inline void Fill(const threatmodel::Model& t, h2::Model& out)
{
    out.threats.bodies.clear(), out.threats.shots.clear(), out.threats.radius = h2::Fact<float>();
    if (out.given.scene != h2::kSceneFlight || !t.flying)
        return;
    out.threats.bodies.reserve(t.threats.size() + t.gone.size()), out.threats.shots.reserve(t.shots.size());
    if (t.shipRadius > 0)
        out.threats.radius.Set(t.shipRadius);
    for (const threatmodel::Threat& th : t.threats)
        if (!th.missile) // (a missile is a shot)
            out.threats.bodies.push_back(BodyOf(t, th));
    for (const threatmodel::Gone& g : t.gone)
    {
        out.threats.bodies.push_back(BodyOf(t, g.last));
        out.threats.bodies.back().gone.Set(g.why), out.threats.bodies.back().since.Set(g.since);
    }
    for (const threatmodel::Shot& s : t.shots)
        out.threats.shots.push_back(ShotOf(t, s));
}
} // namespace h2threatsfill
