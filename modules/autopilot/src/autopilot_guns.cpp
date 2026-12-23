// Advanced Autopilot - the guns' half of a fight, flown or the gunner's (docs\design\autopilot.md 8.5): which gun bears on the first target,
// whose line of fire is clear, and what the guns that do not bear on it may shoot instead; and the turret helper, the same with the player's
// aim as the first. The rule of the seats: gunshare.h; the aim and the trigger: actuator.cpp.
#include "autopilot_impl.h"

#include "game/jobs.h"
#include "objective_kinds.h"

namespace autopilot
{
constexpr float kGunPoll = 0.2f; // s between two readings

// A friendly or neutral ship in the corridor to the object (bolts spread: 60 m) or behind it within `range` (a miss flies on), or something
// solid that is not hostile.
static bool LineBlocked(const space::Contact& c, float range, bool log)
{
    // (behind a solar - a generator, a platform - nothing: its own hull takes the misses; the maintainer, 28 Oct
    // 2026, M13: the guns silent 13 s at a generator 150 m off while a friendly flew somewhere behind it)
    // (`lof_caution`, "too much of an over-emphasis on avoiding friendly fire ...
    // tighten up the overhead of caution" - a bolt hardly spreads: at 0.35 a 21 m corridor, 31 m behind for 140 m)
    const float lc = g_set.lofCaution;
    const float past = c.ship ? std::min(std::max(0.0f, (range > 0 ? range : 600.0f) - c.distance), 400.0f * lc) : 0.0f;
    return c.id && LineOfFireBlocked(c.id, c.pos, 60.0f * lc, past, 90.0f * lc, log);
}

bool GunsHeld(float range)
{
    if (g.time - g.combat.lineCheckAt >= kGunPoll)
    {
        g.combat.lineCheckAt = g.time;
        const bool blocked = LineBlocked(FindContact(g.target), range, true);
        if (blocked != g.combat.lineBlocked)
            events::Push("autopilot line-of-fire %s target=%u", blocked ? "blocked" : "clear", g.target);
        g.combat.lineBlocked = blocked;
    }
    return g.combat.lineBlocked;
}

// The job's step says that no ship may be killed (objective_kinds.h): no gun looks for another target.
static bool JobForbidsKills()
{
    ObjectiveStep steps[8];
    const int n = HostObjectiveSteps(steps, 8);
    for (int i = 0; i < n; ++i)
        if (objkinds::NeverAttack(jobs::KindOf(jobs::Install(), steps[i].textId)))
            return true;
    ObjectiveStep now = {};
    return HostObjectiveNow(&now) && objkinds::NeverAttack(jobs::KindOf(jobs::Install(), now.textId));
}

// Who attacks the player, by the game's own reads: a ship with the player as its target; whoever fired a round that flies into the player's
// hull or a missile homing on it (a platform has no target to read); and whoever the game's hit reports name. Friend or foe is not asked here.
static void ReadAttackers()
{
    State::Guns& s = g.guns;
    for (const space::Contact& c : Contacts())
        if (c.targetsPlayer)
            s.attackers.Saw(c.id);
    for (const space::Round& r : space::IncomingRounds(1.0f))
        s.attackers.Saw(r.owner);
    for (const space::Missile& m : space::Missiles())
        if (m.targetsPlayer)
            s.attackers.Saw(m.owner);
    HitReport hits[64];
    int n = 0;
    u32 seq = s.hitSeq;
    if (hostcalls::PlayerHitsSince(s.hitSeq, hits, static_cast<int>(std::size(hits)), &n, &seq))
    {
        for (int i = 0; s.hitSeqRead && i < n; ++i)
            s.attackers.Saw(hits[i].owner);
        s.hitSeq = seq, s.hitSeqRead = true;
    }
}

// The hostiles the guns may shoot beside `first`, the nearest first; `help`: for the turret helper, by its own rule.
static int Others(u32 first, bool help, float range, u32* out, float (*at)[3], int max)
{
    int n = 0;
    ai::Self self;
    const bool hurt = !help && ai::ReadSelf(self) && HurtLately(self);
    const bool attackersOnly = help && (g_set.turretHelper == kHelpAttackers || (g_set.survivalCalm && SurvivalNow()));
    if (attackersOnly)
        ReadAttackers();
    else
        g.guns.attackers = {}, g.guns.hitSeqRead = false;
    for (const space::Contact& c : Contacts()) // (nearest first)
    {
        if (n >= max || c.distance > range)
            break;
        if (c.id == first || !(help ? MayHelpShoot(c, attackersOnly) : MayShootToo(c, hurt)) || LineBlocked(c, range, false))
            continue;
        const aim::Target t = aim::Of(c.id);
        if (!t.valid || !t.inRange)
            continue;
        if (n == 0 && JobForbidsKills())
            return 0;
        memcpy(at[n], t.world, sizeof(at[n]));
        out[n++] = c.id;
    }
    return n;
}

static void ReadBearings(const float first[3])
{
    State::Guns& s = g.guns;
    memcpy(s.at[0], first, sizeof(s.at[0]));
    space::GunBearing b[gunshare::kGuns];
    s.nGuns = space::PlayerGunsBearing(s.at, s.nTargets, s.players, b, gunshare::kGuns);
    for (int i = 0; i < s.nGuns; ++i)
        s.bearing[i].gun = b[i].id, s.bearing[i].bears = b[i].bears;
}

void ReadGuns(const float first[3], float range, float dt)
{
    State::Guns& s = g.guns;
    s.wait -= dt;
    if (!s.players && s.targets[0] == g.target && s.wait > 0)
        return;
    s.wait = kGunPoll;
    s.players = false;
    s.targets[0] = g.target;
    s.nTargets = 1 + (g.mode == Mode::Gunner || g_set.fireCovering ? Others(g.target, false, range, s.targets + 1, s.at + 1, gunshare::kTargets - 1) : 0);
    ReadBearings(first);
}

// The turret helper (`turret_helper`): the guns are the player's, and those that the game cannot fire where the player aims shoot the hostiles
// in reach, or of them those that attack the player. Never a launcher (WorkGuns). Not while a game sequence has the ship (a dock, a launch, a jump, a lane, a scene: the control exclusion), at cruise, or where the
// server lets no autopilot fight; a cloaked ship's guns refuse by themselves (CanFire). The player's aim is read every frame, so a gun that
// can fire there again is the player's in that frame. With nothing to shoot no gun is read and all are the player's.
void HelpGuns(float dt, Out& out)
{
    State::Guns& s = g.guns;
    out = Out();
    ai::Self self;
    flight::Model fm;
    float aims[3];
    if (!g_set.turretHelper || mprules::Autopilot() != mprules::Allow::Full || space::PlayerControlExclusion() != 0 || !ai::ReadSelf(self) ||
        (flight::ReadModel(fm) && fm.cruiseEngaged) || !space::PlayerAimPoint(aims))
    {
        s = State::Guns();
        return;
    }
    s.wait -= dt;
    s.attackers.Pass(dt);
    if (!s.players || s.wait <= 0)
    {
        s.wait = kGunPoll;
        s.players = true;
        s.targets[0] = 0;
        s.nTargets = 1 + Others(0, true, self.gunRange, s.targets + 1, s.at + 1, gunshare::kTargets - 1);
    }
    if (s.nTargets > 1)
        ReadBearings(aims);
    else
        for (int i = 0; i < s.nGuns; ++i)
            s.bearing[i].bears = 1;
    ShareGuns(dt, out);
    out.stagger = g_set.stagger;
    out.firstIsPlayers = true;
}

bool GunsReach()
{
    for (int i = 0; i < g.guns.nGuns; ++i)
        if (g.guns.bearing[i].bears & 1)
            return true;
    return false;
}

void ShareGuns(float dt, Out& out)
{
    State::Guns& s = g.guns;
    const gunshare::Seats was = s.seats;
    gunshare::Share(s.seats, s.bearing, s.nGuns, s.targets, s.nTargets, dt, s.players);
    out.otherGuns = 0;
    bool asked[gunshare::kTargets] = {}, there[gunshare::kTargets] = {};
    for (int i = 0; i < s.seats.n; ++i)
    {
        const gunshare::Seat& seat = s.seats.seat[i];
        const gunshare::Seat* before = was.Of(seat.gun);
        if (seat.on != (before ? before->on : 0))
            events::Push("autopilot gun=%u shoots=%u%s", seat.gun, seat.on ? seat.on : s.targets[0],
                         seat.on ? "" : s.players ? " (the player's)" : " (the first)");
        const int place = gunshare::PlaceOf(seat.on, s.targets, s.nTargets);
        if (!place)
            continue;
        if (!asked[place])
        {
            asked[place] = true;
            const aim::Target t = aim::Of(seat.on);
            there[place] = t.valid && t.inRange;
            memcpy(out.otherAt[place - 1], t.world, sizeof(t.world));
        }
        if (there[place])
        {
            out.otherGun[out.otherGuns] = seat.gun;
            out.otherPoint[out.otherGuns++] = place - 1;
        }
    }
}

// ap guns: what each gun bears on, shoots and is aimed at (first=0, shoots=0: the player's aim, or no target)
std::string GunsCommand()
{
    const State::Guns& s = g.guns;
    char line[200];
    sprintf_s(line, "guns %sfirst=%u others=%d", s.players ? "helper " : "", s.targets[0], std::max(0, s.nTargets - 1));
    std::string r = line;
    for (int i = 1; i < s.nTargets; ++i)
        r += " " + std::to_string(s.targets[i]);
    for (int i = 0; i < s.nGuns; ++i)
    {
        const gunshare::Seat* seat = s.seats.Of(s.bearing[i].gun);
        sprintf_s(line, "\n  gun %u bears=%X shoots=%u", s.bearing[i].gun, s.bearing[i].bears, seat && seat->on ? seat->on : s.targets[0]);
        r += line;
    }
    return r;
}
} // namespace autopilot
