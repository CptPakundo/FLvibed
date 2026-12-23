// The autopilot's actuator: applies what autopilot.cpp decides. Each frame it flies, in the frame's slot (core\ui\views.h Fly): the steering, the
// guns' aim, the throttle, the held commands and the taps, all through core\game\flightio.h, merged with the pad by core\game\input_rules.h. The
// pad is a view here: without the Controller module nothing merges and no stick hands back.
#include "autopilot.h"

#include "game/aim.h"
#include "game/fl.h"
#include "game/modslots.h"
#include "game/flight.h"
#include "game/flightio.h"
#include "game/gameclock.h"
#include "game/geom.h"
#include "game/hostcalls.h"
#include "game/pursuit.h"
#include "game/events.h"
#include "game/space.h"
#include "log.h"
#include "ui/views.h"

namespace autopilot
{
using flightio::Claim;
using flightio::ReleaseAll;
using flightio::ReleaseSteer;
using flightio::SetSteer;
using flightio::Tap;
using inputrules::Channel;
using leadchase::Pursue;
using leadchase::Pursuit;
using leadchase::PursuitOut;

// The trigger's clocks: s since the burst at the first target began and since the others' did; under 0 none.
static float g_burst[2] = {-1, -1};

void ReleaseGuns()
{
    if (hostcalls::g.SetGunPoints)
        hostcalls::g.SetGunPoints(nullptr);
    g_burst[0] = g_burst[1] = -1;
}

// The guns while they are the autopilot's, aimed and fired: each powered gun with no seeker and no ammunition to spend has its point - what the
// run aims at (else a point ahead of the nose), or another target's if it shoots that (gunshare.h) - and fires at it by the game's own call, one
// per point, so a server hears of one shot per target. The game would aim them along the cursor's ray through the current camera, and both
// are the player's, whatever view they look through. `commands`: the launch commands (missiles) aim at the first point too: while the autopilot
// flies, and in the frame a gunner launches; else where the player aims.
// Staggered fire (the player's trick, user 17 Oct 2026), for any loadout: in a burst gun k of N starts at k*r/N, r the slowest refire - the guns
// stay out of phase for the whole burst, a steady stream of shots instead of volleys.
static void WorkGuns(const Out& o, bool fire, bool commands, float dt)
{
    GunPoints p;
    if (o.gunAim)
        memcpy(p.command, o.gunAimPos, sizeof(p.command));
    else
    {
        fl::Kinematics k = {};
        if (!fl::PlayerKinematics(k))
            return ReleaseGuns();
        float fwd[3];
        geom::Forward(fwd, k.rot);
        for (int i = 0; i < 3; ++i)
            p.command[i] = k.pos[i] + fwd[i] * 1000.0f;
    }
    p.commands = commands;
    p.ownOnly = o.firstIsPlayers;
    p.ship = space::PlayerCShip();
    int target[GunPoints::kMost] = {}; // 0 the first, else 1 + its place in otherAt
    float refire = 0;
    for (const space::Weapon& w : space::PlayerWeapons())
    {
        if (!w.active || w.homing || w.ammo >= 0 || w.refire <= 0 || p.n >= GunPoints::kMost)
            continue;
        for (int i = 0; i < o.otherGuns; ++i)
            if (o.otherGun[i] == w.subObj)
                target[p.n] = 1 + o.otherPoint[i];
        if (o.firstIsPlayers && !target[p.n]) // (not in the table: the game aims it as ever)
            continue;
        memcpy(p.at[p.n], target[p.n] ? o.otherAt[target[p.n] - 1] : p.command, sizeof(p.at[0]));
        p.gun[p.n++] = w.subObj;
        refire = std::max(refire, w.refire);
    }
    if (!hostcalls::g.SetGunPoints || !hostcalls::g.SetGunPoints(&p))
    {
        // No gun stands at a point of its own: shots at another target would be wasted (the host's log says what is missing)
        static bool logged[2] = {};
        if (!logged[p.ownOnly])
            Log("autopilot: the guns cannot be given their points: %s",
                p.ownOnly ? "no turret helper, all are the player's" : "they shoot at the first target only");
        logged[p.ownOnly] = true;
        std::fill(std::begin(target), std::end(target), 0);
    }

    const bool on[2] = {fire, o.otherGuns > 0};
    for (int b = 0; b < 2; ++b)
        g_burst[b] = on[b] ? std::max(g_burst[b], 0.0f) + dt : -1.0f;
    const float step = o.stagger && p.n > 1 ? refire / p.n : 0.0f;
    for (int t = 0; t <= static_cast<int>(std::size(o.otherAt)); ++t)
    {
        const float since = g_burst[t ? 1 : 0];
        u16 ids[GunPoints::kMost];
        int n = 0;
        for (int i = 0; i < p.n; ++i)
            if (target[i] == t && since >= i * step)
                ids[n++] = p.gun[i];
        space::FireAt(ids, n, t ? o.otherAt[t - 1] : p.command);
    }
}

static void TapLaunches(const Out& o)
{
    if (o.missile)
        Tap(fl::USER_LAUNCH_MISSILES);
    if (o.torpedo)
        Tap(fl::USER_LAUNCH_TORPEDOS);
    if (o.mine)
        Tap(fl::USER_LAUNCH_MINES);
}

// Every frame in flight whose guns its flight (Fly) does not work (docs\design\autopilot.md 8.5): the gunner's, the guns' aim and trigger, the
// countermeasures and what it launches, nothing else pressed; or, the guns the player's, the turret helper's. With nothing to shoot at the guns are on the player's
// cursor. Core calls it once, before Fly and whoever has the frame.
void Guns(float dt)
{
    const inputrules::Duties own = OwnDuties();
    if (Active() && own.steers && own.guns)
        return;
    modslots::FaultPoint(modslots::kAutopilot, 1);
    Out o;
    if (!Active() || own.steers)
        HelpGuns(dt, o);
    else
    {
        Update(dt, o);
        if (!Active()) // (it stopped: StopImpl gave the guns back)
            return;
    }
    if (o.gunAim || o.otherGuns)
        WorkGuns(o, o.fire, o.missile || o.torpedo, dt);
    else
        ReleaseGuns();
    TapLaunches(o); // (the command acts at once: the aim above is this launch's)
    if (o.cm)
        Tap(fl::USER_LAUNCH_COUNTERMEASURES);
}

bool Fly(float dt)
{
    modslots::FaultPoint(modslots::kAutopilot, 1);
    // When it stops, everything it held goes back first (was: pad flight re-holds only its own commands, so a slide
    // up / down or a missile hold of the last autopilot frame stayed held).
    static bool flew = false;
    const inputrules::Duties own = OwnDuties();
    const auto handBack = [&]
    {
        if (flew)
        {
            ReleaseAll(); // (the hand-back pulse: haptics.cpp, on the autopilot's end in flight)
            if (own.guns)      // (also where the run goes on: a frame it flies nothing; else Guns had them this frame)
                ReleaseGuns();
        }
        return flew = false;
    };
    if (!Active() || !own.steers)
    {
        TracePlayer(dt); // (the player's own flight in the same trace: the reference runs)
        return handBack();
    }
    inputrules::Sticks p;
    views::PadSticks(p); // as the press gate leaves them; none without the pad
    // The player's own steering takes the ship back at once (never re-issued by the autopilot).
    const bool rightAims = inputrules::RightStickDoes(own, fl::TurretView()) == inputrules::RightStick::Aims;
    if (inputrules::TakesBack(p, own, fl::TurretView(), flightio::Get().autopilotCancel))
    {
        Stop("player input");
        return handBack();
    }
    Out o;
    Update(dt, o);
    if (!o.active)
        return handBack();
    if (!own.guns) // (whatever a run planned: nothing of the player's is pressed for them)
        o.fire = o.missile = o.torpedo = o.mine = false;
    if (!own.countermeasures)
        o.cm = false;
    flew = true;
    static Pursuit pursuit;
    static float fireHold = 0; // keeps the guns going through a one-frame loss of alignment
    bool fire = o.fire, reverse = false;
    // The coast (`big_coast`; "Killing the engine when in cruise engine only works when NO
    // additional engine-related input is sent ... no stopping, no throttle action. Just engine kill"): the steering
    // alone - no throttle, reverse, afterburner, slide or cruise toggle while it lasts (all released below)
    if (o.coast)
    {
        pursuit = Pursuit();
        float sx = 0, sy = 0;
        aim::SteerTowards(o.steerPos, flightio::Get().steerScale, 0.35f, sx, sy);
        float cam[9];
        if (o.steerLevel)
            aim::LevelSteer(sx, sy, nullptr, o.steerLevel == 2 && fl::FlightScreenAxes(cam) ? cam : nullptr);
        SetSteer(sx, sy);
        o.afterburn = false, o.slide = 0, o.dodgeSlide = 0, o.cruise = -1;
    }
    else if (o.pursue)
    {
        // Lead pursuit (the bot's flight): the nose on the lead cross; the guns fire on it. On the screen the ship is flown
        // by (aim::Current(true)): the same flight whatever camera the player looks through.
        const aim::Target t = aim::Current(true);
        // the head-on pass's predictive turn: the nose at the point ahead of the target (the guns keep the lead)
        aim::Target ts = t;
        float sp[3];
        if (o.steerAhead && fl::WorldToFlightScreen(o.steerAheadPos, sp))
        {
            ts.screenX = sp[0], ts.screenY = sp[1];
            ts.onScreen = sp[0] >= 0 && sp[1] >= 0 && sp[0] < fl::ScreenWidth() && sp[1] < fl::ScreenHeight();
            memcpy(ts.world, o.steerAheadPos, sizeof(ts.world));
        }
        PursuitOut po = Pursue(ts, dt, pursuit, o.pursueBand, o.fireCone, o.gunRange, o.weave, o.weaveRadius);
        float axes[9];
        const bool haveAxes = fl::FlightScreenAxes(axes);
        // (Pursue steers along the flight screen's axes - the camera's, or the ship's off screen; restated into the frame the
        // game turns in: `steer_level` 1 the level frame, 2 the camera's - measured in fights: the turn followed the screen)
        if (o.steerLevel)
            aim::LevelSteer(po.sx, po.sy, po.screenFrame && haveAxes ? axes : nullptr,
                            o.steerLevel == 2 && haveAxes ? axes : nullptr);
        // (debug `steer_check`: where the lead sits round the nose in the ship's frame vs where the nose turns, every
        // 0.25 s while it is 5+ deg off - the steering's frame measured in a fight)
        static DWORD checkAt = 0;
        fl::Kinematics kc = {};
        if (o.steerCheck && haveAxes && gameclock::NowMs() >= checkAt && fl::PlayerKinematics(kc))
        {
            checkAt = gameclock::NowMs() + 250;
            const float w[3] = {ts.world[0] - kc.pos[0], ts.world[1] - kc.pos[1], ts.world[2] - kc.pos[2]};
            float d[3];
            for (int i = 0; i < 3; ++i)
                d[i] = kc.rot[0 * 3 + i] * w[0] + kc.rot[1 * 3 + i] * w[1] + kc.rot[2 * 3 + i] * w[2];
            const float len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            const float off = len > 1 ? acosf(Clampf(-d[2] / len, -1, 1)) * 57.3f : 0;
            float spin[3] = {};
            if (off > 5 && space::PlayerSpin(spin))
            {
                // the camera's up in the ship's frame: its roll against the ship's
                const float cu[3] = {axes[0 * 3 + 1], axes[1 * 3 + 1], axes[2 * 3 + 1]};
                const float cx = kc.rot[0] * cu[0] + kc.rot[3] * cu[1] + kc.rot[6] * cu[2];
                const float cy = kc.rot[1] * cu[0] + kc.rot[4] * cu[1] + kc.rot[7] * cu[2];
                events::Push("autopilot steer-check off=%.0f phi=%.0f turn=%.0f w=%.2f bank=%.0f camroll=%.0f screen=%d level=%d", off,
                        atan2f(d[0], d[1]) * 57.3f, atan2f(-spin[1], spin[0]) * 57.3f,
                        sqrtf(spin[0] * spin[0] + spin[1] * spin[1]), geom::RollDeg(kc.rot), atan2f(cx, cy) * 57.3f,
                        po.screenFrame ? 1 : 0, o.steerLevel);
            }
        }
        SetSteer(po.sx, po.sy);
        flightio::LastSteerX() = po.sx;
        flightio::LastSteerY() = po.sy;
        fireHold = po.aligned && t.inRange ? 0.15f : fireHold - dt;
        fire = fire && fireHold > 0;
        reverse = po.reverse;
        o.afterburn = o.afterburn || po.burn;
        if (o.turnManeuver) // the autopilot's turn maneuver decides the throttle (autopilot.cpp, turn_evade)
        {
            reverse = o.turnManeuver == 2;
            o.afterburn = !reverse;
        }
        if (!reverse)
            fl::SetThrottle(1.0f);
        fl::Kinematics k = {};
        if (o.station && fl::PlayerKinematics(k))
        {
            // Station keeping: a velocity toward the point that shrinks with the distance left (40 % of it per second,
            // at most 60 m/s along the nose, 40 sideways), reached by partial throttle / reverse along the nose and the
            // slide keys across it (the larger sideways error); no afterburner.
            const float err[3] = {o.stationPos[0] - k.pos[0], o.stationPos[1] - k.pos[1], o.stationPos[2] - k.pos[2]};
            auto axis = [&](int c, float sign, const float* v)
            { return sign * (v[0] * k.rot[0 * 3 + c] + v[1] * k.rot[1 * 3 + c] + v[2] * k.rot[2 * 3 + c]); };
            const float along = axis(2, -1, err), vAlong = axis(2, -1, k.vel);
            const float want = Clampf(along * 0.4f, -60.0f, 60.0f);
            reverse = want - vAlong < -5.0f;
            fl::SetThrottle(reverse ? 0.0f : Clampf((want - vAlong) / 40.0f, 0.0f, 1.0f));
            o.afterburn = false;
            const float right = axis(0, 1, err), vRight = axis(0, 1, k.vel);
            const float up = axis(1, 1, err), vUp = axis(1, 1, k.vel);
            const float dr = Clampf(right * 0.4f, -40.0f, 40.0f) - vRight, du = Clampf(up * 0.4f, -40.0f, 40.0f) - vUp;
            if (!o.dodgeSlide && !o.slide) // (a slide already set - the autopilot's wall slide - wins)
                o.slide = std::max(fabsf(dr), fabsf(du)) < 8.0f ? 0
                          : fabsf(dr) >= fabsf(du)              ? (dr > 0 ? 2 : 1)
                                                                : (du > 0 ? 3 : 4);
        }
    }
    else if (o.steerTo)
    {
        // Between targets: keep flying, nose towards the next one (never coast in a fight).
        pursuit = Pursuit();
        fireHold = 0;
        float sx = 0, sy = 0;
        if (o.steerFullAngle > 0)
            aim::SteerTowards(o.steerPos, flightio::Get().steerScale, o.steerFullAngle, sx, sy); // navigation: calm
        else
            aim::TurnTowards(o.steerPos, flightio::Get().steerScale, sx, sy);
        float cam[9];
        if (o.steerLevel) // (the ship's frame restated into the game's turn frame)
            aim::LevelSteer(sx, sy, nullptr, o.steerLevel == 2 && fl::FlightScreenAxes(cam) ? cam : nullptr);
        SetSteer(sx, sy);
        fl::SetThrottle(o.steerThrottle);
        reverse = o.steerReverse;
    }
    else if (o.brake)
    {
        // Hold position (e.g. inside the tractor's reach): throttle 0, reverse while still moving.
        pursuit = Pursuit();
        fireHold = 0;
        SetSteer(0, 0);
        fl::SetThrottle(0.0f);
        fl::Kinematics k = {};
        if (fl::PlayerKinematics(k))
            reverse = sqrtf(k.vel[0] * k.vel[0] + k.vel[1] * k.vel[1] + k.vel[2] * k.vel[2]) > 5.0f;
    }
    else
    {
        pursuit = Pursuit();
        fireHold = 0;
        ReleaseSteer(); // the game's behaviour steers
    }
    // The cursor is the player's: the pad's reticle and the turret camera by the right stick, a mouse untouched.
    views::PadReticle(p.rx, p.ry, rightAims);
    if (own.guns)
        WorkGuns(o, fire, true, dt);
    // Manual weapons stay available: the player's fire and missile buttons (the flight_ap bindings) as always.
    Claim(Channel::Fire, fl::USER_FIRE_WEAPONS, false, views::PadHeld(Channel::Fire));
    Claim(Channel::Missile, fl::USER_LAUNCH_MISSILES, false, views::PadHeld(Channel::Missile));
    views::PadTorpedoSlot();
    views::PadFireGroups();
    TapLaunches(o);
    if (o.engineKill)
        Tap(fl::USER_MANEUVER_ENGINEKILL);
    if (o.cm)
        Tap(fl::USER_LAUNCH_COUNTERMEASURES);
    if (o.closestEnemy)
        Tap(fl::USER_CLOSEST_ENEMY);
    if (o.repairHull)
        Tap(fl::USER_REPAIR_HEALTH); // the game's own repair command (the HUD's nanobot button)
    if (o.repairShield)
        Tap(fl::USER_REPAIR_SHIELD); // shield battery
    // Cruise by the engine's real state (CEEngine::IsCruiseEngaged: true from the request, charging or cruising): the
    // toggle only when it differs from what the autopilot wants, and not again before the game has run a few frames
    // since the last toggle (it shows in the engine's state by then).
    static u32 cruiseTapFrame = 0;
    if (o.cruise >= 0 && !o.coast && flightio::Frame() >= cruiseTapFrame + 3)
    {
        flight::Model fm;
        if (flight::ReadModel(fm) && fm.cruiseEngaged != (o.cruise == 1))
        {
            Tap(fl::USER_CRUISE);
            cruiseTapFrame = flightio::Frame();
        }
    }
    if (o.collectAll)
        Tap(fl::USER_COLLECT_LOOT); // tractor beam, all items in reach
    if (o.dodgeSlide)
    {
        o.slide = o.dodgeSlide; // a missile dodge wins over the evasion's slide bursts
        o.afterburn = true;
    }
    Claim(Channel::Afterburner, fl::USER_AFTERBURN, o.afterburn, views::PadHeld(Channel::Afterburner));
    Claim(Channel::Reverse, fl::USER_MANEUVER_BRAKE_REVERSE, reverse, views::PadHeld(Channel::Reverse));
    Claim(Channel::Rear, fl::USER_REARVIEW_CAMERA_MODE, false, views::PadHeld(Channel::Rear));
    Claim(Channel::Slide, fl::USER_MANEUVER_SLIDE_EVADE_LEFT, o.slide == 1, false);
    Claim(Channel::Slide, fl::USER_MANEUVER_SLIDE_EVADE_RIGHT, o.slide == 2, false);
    Claim(Channel::Slide, fl::USER_MANEUVER_SLIDE_EVADE_UP, o.slide == 3, false);
    Claim(Channel::Slide, fl::USER_MANEUVER_SLIDE_EVADE_DOWN, o.slide == 4, false);
    return true;
}
} // namespace autopilot
