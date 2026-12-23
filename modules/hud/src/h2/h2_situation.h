// HUD 2's frame situation picked from the live facts (Given::situation; h2_house.h Sit): calm, danger (the orange: a threat
// with no fight) or combat (the red: a fight). The colour model's spectra (docs\design\hud2_presets.md "Colour model"; OW
// 1078: orange "enemies nearby, ... shields down"; red "during combat in general") and the crosshair block's fight ("In
// combat, together", OW 1246: you fire, or you are hit; h2_middle.cpp).
// - danger: a hostile near or targeted (Situation::combat, the game adapter's rule: hud2_data.cpp g_combat, a hostile target,
//   a hostile ship within 2 km or within 4 km targeting the player), a missile homing on the player
//   (h2_threats.h MissileHoming), the shields down (Own::shieldState rebuilding; h2_arch.cpp Down), a fall with no attacker placed (a
//   collision, a zone's drain: seen in game 9 Dec, the shield 1 -> 0.77 under the autopilot near Manhattan, no contact).
// - combat: fired upon (a contact's rounds at the player or landing: Contact::firing / hitting), hit by an attacker (a fall
//   this frame whose attacker's place is known: Hit::yaw / pitch, threat_model.h's attacker of the band), or the player's
//   guns firing while a danger holds (a shot at a rock in calm stays calm).
// - holds: a fight holds fightHoldS after its last sign (the crosshair block's linger, hudwake.h kLingerS / h2_middle.h
//   MiddleLook::lingerS), then falls to danger if one still holds, else calm; a danger holds threatHoldS after its last sign:
//   0, none ("At once, no hold", OW 9 Dec 11:23, card 2 of the colour review; how the colours then leave the screen: the
//   sweep rule, h2_life.h). An
//   unknown fact is no sign. A clock going back (a load, a re-based clock) forgets the carry.
// - danger too (OW 1078 "a vulnerable position"): the zone damaging the ship (Edges::nn.radiation), a ship on the tail; and where no
//   one means harm (guns fired there are no fight): in a field of mines or of gas that explodes (Situation::field), about to run into
//   something solid (ahead; held aheadHoldS, so a wall's edge makes no flicker), cargo thrown out (thrown; it shows for thrownS).
// - with none of them: scanned (violet: Situation::scanned), else fast travel (cyan: a trade lane, a jump, cruise at speed);
//   both end at once. The autopilot is no situation: its wheel lies under every one (h2_life.h).
// - something good (GoodOf, OW 1079): the shield back, a battery or a nanobot used, credits paid in, a mission's objective reached
//   (Situation::reached: the game says so); in a fight, a friend that comes to it, and the odds turned: of the most hostiles there were
//   at once, two or more, at least half are gone. An event, not a state.
// The raw situation only: a look's own mapping (a missile read as the fight, a danger kept calm) is the look's, not this rule's.
// Not covered (no fact in the model): a cruise disruption (its own warning), the player's launchers.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static; the caller keeps
// the carry (h2_rules.h RulesFill).
#pragma once
#include "h2_house.h"
#include "h2_model.h"

#include <algorithm>
#include <cstdint>

namespace h2
{
struct SitRule
{
    float fightHoldS = 4.0f;  // (hudwake.h kLingerS)
    float threatHoldS = 0.0f; // (none: "At once, no hold", OW 9 Dec 11:23)
    float thrownS = 4.0f, aheadHoldS = 0.8f;
};
struct SitCarry
{
    double t = -1e300, fightLast = -1e300, threatLast = -1e300, thrownLast = -1e300, aheadLast = -1e300;
    int sit = kSitCalm;
    const char* why = "no frame yet"; // the last sign that set the situation held (a literal)
    const char* fightWhy = "none";    // the newest fight sign, and the newest danger sign (literals: what the status says)
    const char* threatWhy = "none";
};

// `still`: the game is paused. Nothing happens to the ship then, so a frozen world is no sign: a zone's damage, a round in the air or a
// hostile near would keep a menu in its colour for ever. The fight held runs out in its time, the colours back to calm with it
// (the maintainer, 23 Dec 2026: "it was a nice flourish")
inline int SituationOf(const Model& m, SitCarry& c, const SitRule& k = SitRule(), bool still = false)
{
    const double t = m.given.t;
    if (!(t >= c.t)) // (a clock gone back, or not a number: no carry)
        c = SitCarry();
    c.t = t;
    if (still)
    {
        const bool held = t - c.fightLast <= k.fightHoldS;
        c.sit = held ? kSitCombat : kSitCalm, c.why = held ? "fight held" : "paused";
        return c.sit;
    }
    // ---- the danger's signs
    const char* threat = nullptr;
    if (m.situation.combat.Has() && m.situation.combat.v)
        threat = "hostile near or targeted";
    if (MissileHoming(m.threats))
        threat = "missile homing";
    if (!threat && m.own.shieldState.Has() && m.own.shieldState.v == kShieldRebuilding && m.own.shield.Has())
        threat = "shields down";
    if (!threat && m.edges.nn.radiation.Has() && m.edges.nn.radiation.v)
        threat = "the zone damages the ship";
    if (!threat && m.situation.tail.Has() && m.situation.tail.v)
        threat = "a ship on the tail";
    bool hitPlaced = false;
    for (const Hit& h : m.situation.hits)
        if (h.share.Has() && h.share.v > 0)
        {
            if (h.yaw.Has() && h.pitch.Has())
                hitPlaced = true;
            else if (!threat)
                threat = "a fall, no attacker";
        }
    if (threat)
        c.threatLast = t, c.threatWhy = threat;
    const bool dangerHeld = t - c.threatLast <= k.threatHoldS;
    // ---- ... and those with no foe in them
    const auto on = [](const Fact<bool>& f) { return f.Has() && f.v; };
    if (on(m.situation.thrown))
        c.thrownLast = t;
    if (on(m.situation.ahead))
        c.aheadLast = t;
    const char* alone = t - c.aheadLast <= k.aheadHoldS ? "a collision ahead" : on(m.situation.field) ? "in a field of mines or gas"
                        : t - c.thrownLast <= k.thrownS ? "cargo thrown out" : nullptr;
    if (alone && !threat)
        c.threatWhy = alone;
    // ---- the fight's signs
    const char* fight = nullptr;
    bool ownFire = false;
    for (const Gun& g : m.weapons.guns)
        ownFire = ownFire || (g.firing.Has() && g.firing.v);
    if (ownFire && dangerHeld)
        fight = "own guns firing";
    if (hitPlaced)
        fight = "hit";
    for (const Contact& x : m.contacts)
        if ((x.firing.Has() && x.firing.v) || (x.hitting.Has() && x.hitting.v))
            fight = "fired upon";
    if (fight)
        c.fightLast = t, c.fightWhy = fight;
    // ---- the situation
    if (t - c.fightLast <= k.fightHoldS)
        c.sit = kSitCombat, c.why = fight ? fight : "fight held";
    else if (dangerHeld || alone)
        c.sit = kSitDanger, c.why = threat ? threat : dangerHeld ? "danger held" : alone;
    else if (m.situation.scanned.Has() && m.situation.scanned.v)
        c.sit = kSitScanned, c.why = "scanned";
    else if ((m.situation.travel.Has() && m.situation.travel.v) || (m.own.engine.Has() && m.own.engine.v == kEngCruise))
        c.sit = kSitTravel, c.why = "fast travel";
    else
        c.sit = kSitCalm, c.why = "no sign";
    return c.sit;
}

// Something good this frame (Good; kGoodNone: nothing): a fact that turned for the better since the last frame. A break of
// over a second (docked, a load, the HUD away) starts anew: what changed meanwhile is no event
struct GoodCarry
{
    double t = -1e300;
    bool down = false;                          // the shield was rebuilding
    int batteries = -1, nanobots = -1, gain = 0; // (-1: not read)
    int last = kGoodNone;                       // the newest, and when
    double lastAt = -1e300;
    int64_t arrival = -1; // the newest arrival seen in the contact list
    int most = 0;         // the most hostiles at once since the odds last turned, or the fight began
};
// `sit`: this frame's situation (SituationOf)
inline int GoodOf(const Model& m, GoodCarry& c, int sit = kSitCalm)
{
    const double t = m.given.t;
    const bool on = t >= c.t && t - c.t <= 1; // (else no carry)
    const bool down = ShieldDown(m.own);
    const int batteries = m.own.batteries.Has() ? m.own.batteries.v : -1, nanobots = m.own.nanobots.Has() ? m.own.nanobots.v : -1;
    const int gain = m.edges.notice.gain.Has() ? m.edges.notice.gain.v : 0;
    // the fight's sides: a friend that was not there the frame before, and how many hostiles are left (their list unread: no event)
    int hostiles = 0;
    int64_t arrival = c.arrival;
    bool friends = false;
    for (const Contact& x : m.contacts)
        if (Listed(x) && x.attitude.Has())
        {
            hostiles += x.attitude.v == kHostile;
            const int64_t at = x.arrival.Has() ? static_cast<int64_t>(x.arrival.v) : -1;
            friends = friends || (x.attitude.v == kFriendly && at > c.arrival);
            arrival = std::max(arrival, at);
        }
    const bool fight = sit == kSitCombat;
    const int most = on && fight ? std::max(c.most, hostiles) : 0;
    const bool turned = on && fight && most >= 2 && 2 * hostiles <= most;
    int good = kGoodNone;
    if (turned)
        good = kGoodOdds;
    if (on && fight && hostiles > 0 && friends)
        good = kGoodAlly;
    if (on && gain > c.gain)
        good = kGoodPaid;
    if (on && m.situation.reached.Has() && m.situation.reached.v)
        good = kGoodObjective;
    if (on && ((batteries >= 0 && batteries < c.batteries) || (nanobots >= 0 && nanobots < c.nanobots)))
        good = kGoodRepair;
    if (on && c.down && !down && m.own.shieldState.Has() && m.own.shield.Has() && m.own.shield.v > 0)
        good = kGoodShield;
    c.t = t, c.down = down, c.batteries = batteries, c.nanobots = nanobots, c.gain = gain;
    c.arrival = arrival, c.most = turned ? hostiles : most;
    if (good)
        c.last = good, c.lastAt = t;
    return good;
}
} // namespace h2
