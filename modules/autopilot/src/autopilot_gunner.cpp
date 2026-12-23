// Advanced Autopilot - the gunner (docs\design\autopilot.md 8.5, "What it does" ONLY SHOOTS): the player flies, the autopilot works the guns
// and the countermeasures. Its target is the player's: the hostile they select becomes the order (focus.h Adopts) and stays it until it
// dies, whatever they select that is not hostile; a gun that cannot bear on it may shoot another (gunshare.h). It presses nothing of the
// flight, never writes the selection, and its guns aim at their own points in every view. Missiles, torpedoes and mines are the player's, or
// with `gunner_launches` its too; repairs the player's. `fire_covering` and `bursts` are the flown fight's, not read here: any gun that can
// reach fires.
#include "autopilot_impl.h"

namespace autopilot
{
// What the flown fight would launch now, by its own judgement and its own measurements: the player's flight brings the nose on and the
// distance, no run in is flown. A missile homes on the ship's selected target, the player's to choose: none goes while that is another.
static void Launch(const ai::Self& self, float dt, Out& out)
{
    const space::Contact c = FindContact(g.target);
    CountDealt(c);
    TrackTargetShield();
    g.stats.engaged += dt;
    if (out.fire)
        g.stats.firing += dt;
    if (fl::TargetId() != g.target)
        return;
    HoldFacts(c);
    const aim::Target t = aim::Current(true);
    if (t.valid)
        PlanLaunches(t, self.hull, OnNose(t), false, dt, out);
    fl::Kinematics k = {};
    out.mine = g.hold.on && fl::PlayerKinematics(k) && HoldMine(c, k);
}

void UpdateGunner(float dt, Out& out)
{
    out = Out();
    if (ShipDied())
        return;
    RunClock(dt);
    CountShots(dt);
    out.active = true;
    Countermeasures(dt, out); // (its dodge is a maneuver: the player's, not taken)

    g.combat.pickTimer -= dt;
    const bool poll = g.combat.pickTimer <= 0;
    if (poll)
        g.combat.pickTimer = 0.5f;
    AdoptPick();
    ApplyFocus(focus::Decide(g.combat.focus, FocusFacts(poll, 0)));

    g.combat.wantFire = false;
    ai::Self self;
    const bool haveSelf = ai::ReadSelf(self), launches = OwnDuties().launches && haveSelf;
    if (launches)
        MeasureDamage(dt, self), TrackOwnMissiles();
    const aim::Target t = aim::Of(g.target);
    if (!t.valid)
        return;
    out.gunAim = true;
    memcpy(out.gunAimPos, t.world, sizeof(out.gunAimPos));
    out.stagger = g_set.stagger;
    flight::Model fm;
    // (nothing fires or launches at cruise, nor while a game sequence has the ship: a dock, a launch, a jump, a lane)
    const bool armed = haveSelf && space::PlayerControlExclusion() == 0 && !(flight::ReadModel(fm) && fm.cruiseEngaged);
    out.gunRange = self.gunRange;
    ReadGuns(t.world, self.gunRange, dt);
    ShareGuns(dt, out);
    out.fire = armed && t.inRange && GunsReach() && !GunsHeld(self.gunRange);
    g.combat.wantFire = out.fire;
    if (launches && armed)
        Launch(self, dt, out);
}
} // namespace autopilot
