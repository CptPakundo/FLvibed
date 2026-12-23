// The holographic reticle's facts as pure rules (GitHub 86): what HUD 2 read this frame (HudIn) and what
// reticle_screen.cpp read of the mounted equipment (Mounts) in, the frame's model (reticle_model.h) out, with the events
// the arch shows: each gun's shot, each launch, each fall of the shield or the hull. Every event is passed on in the frame
// it happens, one per event, never gathered, capped or thinned: a cue that mirrors a game event shows at the game's rate.
// What the rules carry from frame to frame is the caller's (Carry). No game, clock or file: the unit tests run them.
//
// A shot or a launch is what the game spends on it, not the timer alone: Common.dll's CELauncher::Fire sets the refire
// timer back on every try the refire delay does not stop, also one that fails for want of ammo or power, in a trade
// lane or cloaked (Freelancer-Decomp common_celauncher.cpp:235-240 Fire, :306-330 CanFire; seen in game: a missile
// launcher's timer went back at the launch command with its rounds unchanged, docs\game\combat.md "Weapons, munitions,
// countermeasures").
// So a launcher or dropper launched when its timer went back and its stack's rounds fell (DrawAmmoFromCargo); a gun shot
// when its timer went back and the weapon energy held what a shot draws (PowerNeedsMet), outside a trade lane.
#pragma once
#include "reticle_look.h"
#include "reticle_model.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace reticlerules
{
// What HUD 2's own reads of this frame give (hud2_data.cpp: its Model, its ai::ReadSelf, the game's last hit report it
// consumed), handed over so nothing is read twice.
struct HudIn
{
    bool flying = false; // in space, HUD 2 in its flight, no menu that holds the HUD under it, no letterbox
    float hull = -1, shield = -1, power = -1, speed = -1, throttle = 0, boost = -1, charge = 0, chargeLeft = 0, cruiseWait = 0;
    bool shieldUp = true, kill = false, reverse = false, burner = false, tail = false;
    int cruise = 0, missiles = 0;
    uint32_t ship = 0, shieldArch = 0; // ai::Self shipArch, shieldArch
    float hullMax = 0, shieldMax = 0;  // ai::Self hullMax, shieldMax
    uint32_t reportSeq = 0;            // the game's hit reports so far (host PlayerHit's sequence; 0 none yet)
    double reportAt = -1;              // when HUD 2 saw the last one (the same clock as `now`), -1 never
    bool reportSide = false;           // its bearing was read (the ship's pose was known)
    float reportBearing = 0;           // its screen bearing (degrees, 0 = right, clockwise; hud2_data.cpp Bearing)
    bool lane = false;                 // the ship rides a trade lane (no gun fires there: CELauncher::CanFire)
    bool zone = false;                 // the ship stands in a damaging zone (the game's own flag, exe::RadiationZone: the
                                       // RadiationAlert's): its damage drains the hull steadily, skipping the shield
    int batteries = -1, nanobots = -1; // ai::Self batteries, nanobots aboard (-1 unknown: no use is paired)
    uint32_t loads = 0;                // the game's loads so far (a load runs inside one frame: the values jump)
    double now = 0;                    // the frame's clock (seconds)
};

// One gun-class weapon, mine or countermeasure dropper as read (space::Weapon's fields this needs).
struct EquipRead
{
    uint32_t arch = 0;
    int sub = 0;
    reticlemodel::Kind kind = reticlemodel::Kind::Launcher; // (a gun-class entry: set by the rules from its draw)
    bool dropper = false; // a mine or countermeasure dropper (kind says which)
    bool active = false;
    float refire = 0, elapsed = 0, power = 0; // power: the weapon energy one shot draws (power_usage)
    int ammo = -1;                             // the rounds of its munition's stack, -1 none counted
    uint32_t ammoArch = 0;                     // that munition (launchers of one munition share the stack); 0 for a
                                               // dropper (a mine or countermeasure is no Munition): its own arch names it
};
constexpr int kMaxReads = reticlemodel::kMaxGuns + 8;

// reticle_screen.cpp's reads: the gun-class weapons in the ship's order, then the droppers; the engine and thruster; the
// power plant (the weapon energy's capacity and charge, so a gun's try is told from its shot).
struct Mounts
{
    bool ok = false; // read (false: not in space, or a read failed: no guns, no launchers, the key's mounts unknown)
    EquipRead items[kMaxReads];
    int n = 0;
    uint32_t engine = 0, thruster = 0;
    float powerCap = 0, powerRate = 0; // 0: not read (then no gun shot is passed on: a try cannot be told from a shot)
};

// What the rules keep from one frame to the next.
struct Carry
{
    bool primed = false; // a frame was seen: its values are the comparison for this one
    double at = 0;
    uint32_t loads = 0;
    float hull = -1, shield = -1, hullMax = 0, shieldMax = 0, power = -1;
    uint32_t ship = 0, shieldArch = 0;
    uint32_t reportSeq = 0;
    double reportAt = -1;
    unsigned untied = 0; // the reports in the window tied to no fall yet (each fall that is a hit ties one)
    struct Timer
    {
        uint32_t arch = 0;
        int sub = 0;
        bool dropper = false;
        float elapsed = 0;
        int ammo = -1;
        bool real = false; // its timer's last going back was a shot (not a try that failed)
    } timers[kMaxReads];
    int nTimers = 0;
    // the counts aboard last frame (-1 unknown) and each kind's half-made pair (Use below; 0 batteries, 1 nanobots):
    // when the count fell and when the meter's rise began (-1 none), the rise's values
    int batteries = -1, nanobots = -1;
    struct Pair
    {
        double fellAt = -1, roseAt = -1;
        float from = 0, to = 0;
    } pairs[2];
    // since the flight began (a debug count: the game's events against the model's; unpaired: rises no fall came to)
    unsigned shots = 0, launches = 0, hits = 0, drains = 0, reports = 0, frames = 0, uses = 0, unpaired = 0;
};

constexpr float kLossEps = 1e-5f;     // a fall smaller than this is float noise (hud2_data.cpp's hit rule uses the same)
constexpr float kTimerEps = 0.0005f;  // a timer that went back by more than this went back (the prototype's rule)
constexpr float kReportWindow = 0.5f; // a hit report this long before a fall pairs with it (HUD 2's hit flash, 25 Oct 2026)
constexpr double kGapSec = 1.0;       // a gap between two frames this long (a load, a switch of HUD): compare nothing across it
constexpr float kNoDraw = 0.0001f;    // a gun drawing at most this a second is a launcher (reticle_look.cpp's rule)
// A use (reticlemodel::Use): the meter's rise and the count's fall within this long of each other, either order (lane
// halo's round 19o rule, 28 Nov 2026: seen in game, a battery's points are set in one frame, CEShield::ShieldBatteryBoost,
// and the count falls in the same frame). The shield's rise must be 1 % or more in one frame (its own regeneration is
// less); the hull has no regeneration, so any rise counts (a nanobot's step in one frame is NOT verified in game).
constexpr double kUseWindow = 0.6;
constexpr float kBatteryRise = 0.01f;

// Energy a second while a gun fires.
inline float DrawOf(const EquipRead& e) { return e.refire > 0.001f ? e.power / e.refire : 0; }

// A timer that went back since the last frame: a try (a shot when what it spends was there). A refire shorter than a frame
// shows one per frame: the reading's own rate; the stock guns' shortest is 0.12 s.
inline bool WentBack(float before, float now) { return now + kTimerEps < before; }

// The look key of a model (reticle_look.h's form).
inline reticlelook::Key KeyOf(const reticlemodel::Model& m)
{
    reticlelook::Key k;
    k.ship = m.key.ship, k.shield = m.key.shield, k.engine = m.key.engine, k.thruster = m.key.thruster;
    for (int i = 0; i < m.key.nWeapons && i < reticlemodel::kMaxWeapons; ++i)
        k.weapons.push_back(m.key.weapons[i]);
    return k;
}

// Forget the last frame: the next one is compared with nothing (no event on it).
inline void Unprime(Carry& c)
{
    const unsigned shots = c.shots, launches = c.launches, hits = c.hits, drains = c.drains, reports = c.reports, frames = c.frames;
    const unsigned uses = c.uses, unpaired = c.unpaired;
    c = Carry();
    c.shots = shots, c.launches = launches, c.hits = hits, c.drains = drains, c.reports = reports, c.frames = frames;
    c.uses = uses, c.unpaired = unpaired;
}

// One frame. Fails closed: not flying, no hull read, a gap or a load -> the model says so and nothing is compared across.
inline void Step(Carry& c, const HudIn& in, const Mounts& mounts, reticlemodel::Model& m)
{
    using namespace reticlemodel;
    m = Model();
    if (!in.flying || in.hull < 0)
    {
        Unprime(c);
        return;
    }
    if (c.primed && (in.now - c.at > kGapSec || in.now < c.at || in.loads != c.loads))
        Unprime(c);
    ++c.frames;
    m.flying = true;
    m.hull = in.hull, m.shield = in.shield, m.shieldUp = in.shieldUp, m.power = in.power, m.speed = in.speed;
    m.throttle = in.throttle, m.kill = in.kill, m.reverse = in.reverse, m.burner = in.burner, m.boost = in.boost;
    m.cruise = in.cruise, m.charge = in.charge, m.chargeLeft = in.chargeLeft, m.cruiseWait = in.cruiseWait;
    m.missiles = in.missiles, m.tail = in.tail;
    m.hullMax = in.hullMax > 0 ? in.hullMax : 0;
    m.shieldMax = in.shield >= 0 && in.shieldMax > 0 ? in.shieldMax : 0;
    m.key.ship = in.ship, m.key.shield = in.shield >= 0 ? in.shieldArch : 0;

    // ---- the game's hit reports (the first one seen is the baseline: it may be from before this flight)
    if (c.primed && in.reportSeq != c.reportSeq)
    {
        m.reports = static_cast<int>(in.reportSeq - c.reportSeq); // (unsigned difference: a wrap counts right)
        c.reportAt = in.reportAt;
        c.reports += static_cast<unsigned>(m.reports);
        c.untied += m.reports > 0 ? static_cast<unsigned>(m.reports) : 0u;
    }
    const bool reported = c.primed && c.reportAt >= 0 && in.now - c.reportAt <= kReportWindow + 1e-6;
    if (!reported)
        c.untied = 0;
    const float side = reported && in.reportSide ? cosf(in.reportBearing * 3.14159265f / 180.0f) : 0.0f;

    // ---- the falls: compared only with the same ship, shield and capacity (a change of ship or shield is no hit).
    // A fall in a report's window is that report's hit. In a damaging zone the hull also falls by the zone's own damage,
    // which comes with no report: Server.dll's Ship::tick_zone_damage gathers the zone's damage and lays it on the hull
    // alone (and the equipment, never the shield) in steps of just over 1 % of the ship's hit points whenever that much
    // has gathered (Freelancer-Decomp server_gameobject.cpp:4942-5000; the flag is the zone's `damage` > 0:
    // common_universe.cpp:459-466). A standing shield takes a whole round or blast (EqObj::munition_hit, explosion_hit:
    // server_gameobject.cpp:2926-3002), so in a zone the hull's fall under a standing shield is the zone's, and with the
    // shield down a hit only while a report in the window is tied to no other fall (one fall each, the shield's too):
    // else a shield hit's window would make the zone's steps hull hits (seen in game: audit 311_, where a report comes
    // a frame before its fall and under fire one is nearly always in the window).
    const bool sameShip = c.primed && c.ship == in.ship;
    const bool standing = in.shield >= 0 && in.shieldUp;
    auto fall = [&](int band, float before, float now, float maxBefore, float maxNow) {
        if (!sameShip || before < 0 || now < 0 || fabsf(maxBefore - maxNow) > 0.5f || before - now <= kLossEps)
            return;
        const bool hit = reported && (band == 0 || !in.zone || (!standing && c.untied > 0));
        Hit& h = m.hits[m.nHits++];
        h.band = band, h.loss = before - now, h.points = h.loss * maxNow, h.reported = hit, h.side = hit ? side : 0;
        ++(hit ? c.hits : c.drains);
        if (hit && c.untied > 0)
            --c.untied;
    };
    if (c.shieldArch == m.key.shield)
        fall(0, c.shield, in.shield, c.shieldMax, m.shieldMax);
    fall(1, c.hull, in.hull, c.hullMax, m.hullMax);

    // ---- a shield battery's or a nanobot's use: the meter's rise (same ship, shield and capacity, as a fall) paired
    // within kUseWindow, either order, with a fall in the count aboard. A pair is spent when it fires: a second rise frame
    // after it is a new half that only a new fall completes (no second event; an event never amends an earlier frame's).
    // A count unknown pairs nothing; a rise no fall came to is forgotten (`unpaired`), as is a fall no rise came to.
    m.batteries = in.batteries >= 0 ? in.batteries : -1, m.nanobots = in.nanobots >= 0 ? in.nanobots : -1;
    auto use = [&](int kind, bool comparable, float before, float now, float rise, int countBefore, int countNow) {
        Carry::Pair& p = c.pairs[kind];
        if (p.fellAt >= 0 && in.now - p.fellAt > kUseWindow + 1e-6)
            p.fellAt = -1;
        if (p.roseAt >= 0 && in.now - p.roseAt > kUseWindow + 1e-6)
            p.roseAt = -1, ++c.unpaired;
        if (sameShip && countBefore >= 0 && countNow >= 0 && countNow < countBefore)
            p.fellAt = in.now;
        if (sameShip && comparable && before >= 0 && now >= 0 && now - before > kLossEps && now - before >= rise - kLossEps)
        {
            if (p.roseAt < 0)
                p.roseAt = in.now, p.from = before;
            p.to = now;
        }
        if (p.roseAt >= 0 && p.fellAt >= 0 && m.nUses < 2)
        {
            Use& u = m.uses[m.nUses++];
            u.kind = kind, u.from = p.from, u.to = p.to;
            p = Carry::Pair();
            ++c.uses;
        }
    };
    use(0, c.shieldArch == m.key.shield && fabsf(c.shieldMax - m.shieldMax) <= 0.5f, c.shield, in.shield, kBatteryRise,
        c.batteries, m.batteries);
    use(1, fabsf(c.hullMax - m.hullMax) <= 0.5f, c.hull, in.hull, kLossEps, c.nanobots, m.nanobots);

    // ---- the guns, launchers and droppers by their own timers and what a shot spends (matched by sub-object and
    // archetype: a new one shoots nothing on its first frame)
    Carry::Timer next[kMaxReads];
    int nNext = 0;
    m.mountsRead = mounts.ok;
    if (mounts.ok)
    {
        m.key.engine = mounts.engine, m.key.thruster = mounts.thruster;
        auto before = [&](const EquipRead& e) -> const Carry::Timer* {
            for (int t = 0; t < c.nTimers; ++t)
                if (c.timers[t].arch == e.arch && c.timers[t].sub == e.sub && c.timers[t].dropper == e.dropper)
                    return &c.timers[t];
            return nullptr;
        };
        // each stack's rounds spent this frame: its fall (one stack, however many launchers draw from it). A stack is its
        // munition's; a mine or countermeasure is no Munition (space::Weapon.ammoArch reads 0 for droppers), so a dropper's
        // stack is named by the dropper's own archetype (one archetype drops one projectile: droppers of one kind share it)
        struct Stack
        {
            uint32_t id;
            bool own; // named by the equipment's archetype (no munition read)
            bool operator==(const Stack& o) const { return id == o.id && own == o.own; }
        };
        auto stackOf = [](const EquipRead& e) { return e.ammoArch ? Stack{e.ammoArch, false} : Stack{e.arch, true}; };
        struct Spent
        {
            Stack stack;
            int left;
        } spent[kMaxReads];
        int nSpent = 0;
        for (int i = 0; i < mounts.n && i < kMaxReads; ++i)
        {
            const EquipRead& e = mounts.items[i];
            const Carry::Timer* t = before(e);
            if (!t || e.ammo < 0 || t->ammo < 0)
                continue;
            bool known = false;
            for (int s = 0; s < nSpent; ++s)
                known |= spent[s].stack == stackOf(e);
            if (!known)
                spent[nSpent++] = {stackOf(e), t->ammo > e.ammo ? t->ammo - e.ammo : 0};
        }
        // a round taken from the equipment's stack this frame (false: its stack did not fall, or no more fell than taken)
        auto take = [&](const EquipRead& e) {
            for (int s = 0; s < nSpent; ++s)
                if (spent[s].stack == stackOf(e) && spent[s].left > 0)
                {
                    --spent[s].left;
                    return true;
                }
            return false;
        };
        // the weapon energy the guns could draw this frame: what the last frame left and what the plant gave since (a
        // margin of half a point for the float reads); unknown (no plant read): no gun shot is passed on
        float energy = -1;
        if (c.primed && c.power >= 0 && mounts.powerCap > 0)
            energy = c.power * mounts.powerCap + std::max(0.0f, mounts.powerRate) * static_cast<float>(in.now - c.at) + 0.5f;
        for (int i = 0; i < mounts.n && i < kMaxReads; ++i)
        {
            const EquipRead& e = mounts.items[i];
            const Carry::Timer* t = before(e);
            const bool back = t && WentBack(t->elapsed, e.elapsed);
            bool real = t && t->real && !back, spentOne = false;
            if (m.key.nWeapons < kMaxWeapons)
                m.key.weapons[m.key.nWeapons++] = e.arch;
            const float draw = DrawOf(e);
            if (!e.dropper && draw > kNoDraw)
            {
                // (a gun with rounds counted spends one too: CanFire asks for both; energy guns count none, -1)
                if (back && e.active && !in.lane && energy >= e.power && (e.ammo < 0 || take(e)))
                    energy -= e.power, spentOne = true;
                real = back ? spentOne : real;
                if (m.nGuns < kMaxGuns)
                {
                    Gun& g = m.guns[m.nGuns++];
                    g.arch = e.arch, g.sub = e.sub, g.draw = draw, g.active = e.active, g.shot = spentOne;
                    g.firing = real && e.active && e.refire > 0.001f && e.elapsed < e.refire - kTimerEps;
                    c.shots += spentOne;
                }
            }
            else
            {
                if (back)
                    spentOne = e.ammo < 0 || take(e); // (no rounds counted: the timer alone)
                real = back ? spentOne : real;
                if (m.nLaunchers < kMaxLaunchers)
                {
                    Launcher& l = m.launchers[m.nLaunchers++];
                    l.arch = e.arch, l.sub = e.sub, l.kind = e.dropper ? e.kind : Kind::Launcher, l.ammo = e.ammo, l.launched = spentOne;
                    c.launches += spentOne;
                }
            }
            if (nNext < kMaxReads)
                next[nNext++] = {e.arch, e.sub, e.dropper, e.elapsed, e.ammo, real};
        }
    }

    c.primed = true, c.at = in.now, c.loads = in.loads, c.power = in.power;
    c.hull = in.hull, c.shield = in.shield, c.hullMax = m.hullMax, c.shieldMax = m.shieldMax;
    c.ship = in.ship, c.shieldArch = m.key.shield, c.reportSeq = in.reportSeq;
    c.batteries = m.batteries, c.nanobots = m.nanobots;
    if (mounts.ok) // (a failed read keeps the last timers: the next good frame compares with them)
    {
        for (int i = 0; i < nNext; ++i)
            c.timers[i] = next[i];
        c.nTimers = nNext;
    }
}
} // namespace reticlerules
