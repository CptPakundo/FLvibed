// HOW HECTIC THE FLIGHT IS: one number, 0 at rest .. 1 the worst moments, and its one owner. Every moving light of HUD 2 reads
// it for its strength and its tempo, through the light's moment (h2_life.h LifeNow, ElementOut::life); nothing else decides
// how lively the HUD is. His words (11 Dec 00:36): "The calmer things are (ship is at rest/not maneuvering/not under threat/
// not changing course/not performing actions), the weaker the animations are. The more hectic things are (...) the faster the
// animation is, with smooth transitions between levels of strength".
// - kHecticRows is the whole rule, a row a thing that counts: what it reads, between which two values it goes from nothing to
//   all, its weight, how fast it comes and how slowly it goes. To tune the HUD's liveliness, edit a row.
// - A STATE holds (a hostile near, the speed), a RATE is a change a second (turning, energy spent), a KNOCK jumps and fades (a
//   hit, a nanobot used); knocks close together build up. The ship is measured by its own best (its top speed, its turn
//   rate, its full energy), never by a fixed number. A fact the game did not give counts as nothing.
// - They are laid over each other, 1 - product of (1 - weight x value): many small things count and none clips. Speed alone
//   weighs little, its change more: a straight cruise is fast, not hectic.
// - The weights aim at: a calm cruise 0.1 - 0.2, a threat near 0.3 - 0.4, an ordinary fight 0.5 - 0.65, the worst moments
//   0.9 - 1. What holds all through a fight weighs little, so what happens in it has room.
// - The number follows softly, up within half a second, down over several (no corner at either end, no flutter at a limit).
// Not a row, the model has no fact for it: a scan of our ship (docs\STOPGAPS.md), a rock or a ship passed close by.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_house.h"
#include "h2_model.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace h2
{
// what the rows read beside the frame's model: the last frame's values, and how fast the ship's own change (a second)
struct HecticPast
{
    // each share followed by a soft follower: its rate is how far it runs ahead (a step of the game's clock makes no spike)
    struct Followed
    {
        float at = 0;
        bool known = false;
    } pace, power, shield, hull;
    int rounds = -1, batteries = -1, nanobots = -1, gone = -1, group = -1, engine = -1;
    uint32_t target = 0;
};
struct HecticIn
{
    const Model& m;
    const HecticPast& was;
    float pace = 0, power = 0, shield = 0, hull = 0; // their rates, a second
    bool calm = true;                                 // the frame's situation is no danger and no fight
};
enum HecticKind : int
{
    kHecticState = 0,
    kHecticRate,
    kHecticKnock
};
struct HecticRow
{
    const char* name;
    HecticKind kind;
    float (*read)(const HecticIn&);
    float lo, hi;     // what it reads: nothing at lo, all of it at hi, softly between
    float weight;     // how much of the way to 1 it takes by itself
    float rise, fall; // seconds to come, to go (nine tenths of the way)
};
namespace hectic
{
inline bool Yes(const Fact<bool>& f) { return f.Has() && f.v; }
inline int Rounds(const Model& m) // everything that is launched: missiles, torpedoes, mines, countermeasures
{
    int n = 0;
    for (const Launcher& l : m.weapons.launchers)
        n += l.rounds.Has() ? std::max(0, l.rounds.v) : 0;
    return n + (m.supplies.cm.Has() ? m.supplies.cm.v : 0) + (m.supplies.mines.Has() ? m.supplies.mines.v : 0);
}
inline int Coming(const Model& m) // the rounds in the air that will hit or pass close
{
    int n = 0;
    for (const ThreatShot& s : m.threats.shots)
        n += Flies(s) && s.forecast.Has() && (s.forecast.v == kShotArrives || s.forecast.v == kShotPassesNear);
    return n;
}
inline int Hostiles(const Model& m)
{
    int n = 0;
    for (const Contact& c : m.contacts)
        n += Listed(c) && c.attitude.Has() && c.attitude.v == kHostile;
    return n;
}
inline float Fewer(int now, int was) { return now >= 0 && was >= 0 && now < was ? 1.0f : 0.0f; }
} // namespace hectic

inline constexpr HecticRow kHecticRows[] = {
    // ---- how it flies
    {"speed", kHecticState, [](const HecticIn& i) { // (of its engine's top; a cruise or a lane adds the rest, slowly)
         const float p = i.m.own.pace.Has() ? i.m.own.pace.v : 0;
         return p <= 1 ? 0.6f * p : 0.6f + 0.4f * std::min(1.0f, (p - 1) / 2);
     }, 0.05f, 1, 0.18f, 0.8f, 2.0f},
    {"speeding up or braking", kHecticRate, [](const HecticIn& i) { return fabsf(i.pace); }, 0.08f, 0.9f, 0.16f, 0.2f, 1.5f},
    {"turning", kHecticRate, [](const HecticIn& i) { return i.m.own.turn.Has() ? i.m.own.turn.v : 0; }, 0.12f, 0.85f, 0.26f, 0.25f, 1.5f},
    {"sliding sideways", kHecticRate, [](const HecticIn& i) { return i.m.own.slide.Has() ? i.m.own.slide.v : 0; }, 0.15f, 0.8f, 0.10f, 0.25f, 1.5f},
    {"afterburner", kHecticState, [](const HecticIn& i) { return i.m.own.engine.Has() && i.m.own.engine.v == kEngBurner ? 1.0f : 0.0f; }, 0, 1, 0.10f, 0.2f, 1.2f},
    {"cruise charging", kHecticState, [](const HecticIn& i) {
         return i.m.own.engine.Has() && i.m.own.engine.v == kEngCruiseCharge && i.m.own.cruiseCharge.Has() ? i.m.own.cruiseCharge.v : 0.0f;
     }, 0, 1, 0.16f, 0.3f, 1.0f},
    // ---- its energy
    {"energy spent", kHecticRate, [](const HecticIn& i) { return -i.power; }, 0.01f, 0.25f, 0.14f, 0.2f, 1.5f},
    {"energy coming back", kHecticRate, [](const HecticIn& i) { return i.power; }, 0.02f, 0.15f, 0.10f, 0.4f, 1.5f},
    {"shield coming back", kHecticRate, [](const HecticIn& i) { return i.shield; }, 0.01f, 0.10f, 0.12f, 0.4f, 2.0f},
    // ---- what the player does
    {"own guns firing", kHecticState, [](const HecticIn& i) { // (the share of them that fire)
         int on = 0, firing = 0;
         for (const Gun& g : i.m.weapons.guns)
             on += !(g.on.Has() && !g.on.v), firing += hectic::Yes(g.firing);
         return on ? static_cast<float>(firing) / on : 0.0f;
     }, 0, 0.6f, 0.08f, 0.15f, 1.2f},
    {"missile, mine or countermeasure out", kHecticKnock, [](const HecticIn& i) { return hectic::Fewer(hectic::Rounds(i.m), i.was.rounds); }, 0, 1, 0.34f, 0, 2.5f},
    {"nanobot or battery used", kHecticKnock, [](const HecticIn& i) {
         return std::max(hectic::Fewer(i.m.own.nanobots.Has() ? i.m.own.nanobots.v : -1, i.was.nanobots),
                         hectic::Fewer(i.m.own.batteries.Has() ? i.m.own.batteries.v : -1, i.was.batteries));
     }, 0, 1, 0.34f, 0, 2.5f},
    {"target, weapon group or engine switched", kHecticKnock, [](const HecticIn& i) {
         const auto other = [](const Fact<int>& f, int was) { return f.Has() && was >= 0 && f.v != was; };
         return (i.m.target.id.Has() && i.m.target.id.v != i.was.target) || other(i.m.weapons.active, i.was.group) || other(i.m.own.engine, i.was.engine) ? 1.0f : 0.0f;
     }, 0, 1, 0.10f, 0, 1.0f},
    // ---- what is done to it
    {"hit", kHecticKnock, [](const HecticIn& i) { // (the share it took of the shield, of the hull twice that: a tenth is all of it,
         float x = 0;                             // and a scratch still counts)
         for (const Hit& h : i.m.situation.hits)
             x += h.share.Has() ? h.share.v * (h.band.Has() && h.band.v ? 2.0f : 1.0f) : 0.0f;
         return powf(10 * std::max(0.0f, x), 0.6f);
     }, 0, 1, 0.50f, 0, 2.0f},
    {"losing shield or hull", kHecticRate, [](const HecticIn& i) { return std::max(0.0f, -i.shield) + 2 * std::max(0.0f, -i.hull); }, 0.01f, 0.25f, 0.45f, 0.2f, 3.0f},
    {"weapon lost", kHecticKnock, [](const HecticIn& i) { return i.was.gone >= 0 && static_cast<int>(i.m.weapons.gone.size()) > i.was.gone ? 1.0f : 0.0f; }, 0, 1, 0.55f, 0, 4.0f},
    {"the zone damages it", kHecticState, [](const HecticIn& i) { return hectic::Yes(i.m.edges.nn.radiation) ? 1.0f : 0.0f; }, 0, 1, 0.30f, 0.3f, 2.0f},
    // ---- what threatens it
    {"hostile near", kHecticState, [](const HecticIn& i) { // (one: most of it; a crowd of five: all)
         return hectic::Yes(i.m.situation.combat) ? 0.6f + 0.1f * static_cast<float>(std::max(0, hectic::Hostiles(i.m) - 1)) : 0.0f;
     }, 0, 1, 0.24f, 0.5f, 4.0f},
    {"in a fight", kHecticState, [](const HecticIn& i) { return i.m.given.situation == kSitCombat ? 1.0f : 0.0f; }, 0, 1, 0.06f, 0.3f, 3.5f},
    {"fired upon", kHecticState, [](const HecticIn& i) {
         for (const Contact& c : i.m.contacts)
             if (hectic::Yes(c.firing) || hectic::Yes(c.hitting))
                 return 1.0f;
         return 0.0f;
     }, 0, 1, 0.06f, 0.2f, 3.0f},
    {"shots coming close", kHecticState, [](const HecticIn& i) { return static_cast<float>(hectic::Coming(i.m)); }, 0, 6, 0.10f, 0.2f, 2.0f},
    {"missile homing on it", kHecticState, [](const HecticIn& i) { return MissileHoming(i.m.threats) ? 1.0f : 0.0f; }, 0, 1, 0.45f, 0.2f, 2.5f},
    {"ship on its tail", kHecticState, [](const HecticIn& i) { return hectic::Yes(i.m.situation.tail) ? 1.0f : 0.0f; }, 0, 1, 0.08f, 0.5f, 3.0f},
    // (worn, but nobody near: a third of it, the way home is calm)
    {"hull low", kHecticState, [](const HecticIn& i) { return i.m.own.hull.Has() ? (i.calm ? 0.33f : 1.0f) * std::min(1.0f, std::max(0.0f, (0.6f - i.m.own.hull.v) / 0.45f)) : 0.0f; },
     0, 1, 0.22f, 0.5f, 4.0f},
    {"shield down", kHecticState, [](const HecticIn& i) { return ShieldDown(i.m.own) ? (i.calm ? 0.33f : 1.0f) : 0.0f; }, 0, 1, 0.25f, 0.3f, 3.0f},
};
constexpr int kHecticCount = static_cast<int>(sizeof kHecticRows / sizeof kHecticRows[0]);

struct Hectic
{
    float now = 0;                   // THE number, 0..1
    float held[kHecticCount] = {};   // each row's value this moment, 0..1 (its share of the number: times its weight)
    double t = -1e300;

    // the frame's step, once a frame, after the situation is known
    void Step(const Model& m)
    {
        const double at = m.given.t;
        if (at == t)
            return;
        const bool first = !(at >= t && at - t < 1); // (the first frame, a load, a clock gone back, a gap: the states alone, at once)
        const float dt = first ? 0 : static_cast<float>(at - t);
        if (first)
            *this = Hectic();
        t = at;
        HecticIn in{m, was_};
        in.pace = Rate(was_.pace, m.own.pace, dt), in.power = Rate(was_.power, m.own.power, dt);
        in.shield = Rate(was_.shield, m.own.shield, dt), in.hull = Rate(was_.hull, m.own.hull, dt);
        in.calm = m.given.situation != kSitDanger && m.given.situation != kSitCombat;
        float rest = 1;
        for (int i = 0; i < kHecticCount; ++i)
        {
            const HecticRow& r = kHecticRows[i];
            const float raw = r.read(in);
            float x = std::min(1.0f, std::max(0.0f, std::isfinite(raw) ? (raw - r.lo) / (r.hi - r.lo) : 0.0f));
            x = x * x * (3 - 2 * x);
            float& v = held[i];
            if (r.kind == kHecticKnock)
                v = first ? 0 : 1 - (1 - v * (1 - Share(dt, r.fall))) * (1 - x);
            else
                v = first ? (r.kind == kHecticState ? x : 0) : v + (x - v) * Share(dt, x > v ? r.rise : r.fall);
            rest *= 1 - r.weight * v;
        }
        // (two followers, one behind the other: it sets off and lands softly)
        const float all = 1 - rest;
        mid_ = first ? all : mid_ + (all - mid_) * Share(dt, all > mid_ ? kUpS : kDownS);
        now = first ? all : now + (mid_ - now) * Share(dt, kSoftS);
        if (now < 1e-3f && mid_ < 1e-3f) // (at rest: nothing moves)
            now = mid_ = 0;
        was_.rounds = hectic::Rounds(m), was_.gone = static_cast<int>(m.weapons.gone.size());
        was_.batteries = m.own.batteries.Has() ? m.own.batteries.v : -1, was_.nanobots = m.own.nanobots.Has() ? m.own.nanobots.v : -1;
        was_.group = m.weapons.active.Has() ? m.weapons.active.v : -1, was_.engine = m.own.engine.Has() ? m.own.engine.v : -1;
        if (m.target.id.Has())
            was_.target = m.target.id.v;
    }

  private:
    static constexpr float kUpS = 0.25f, kDownS = 2.5f, kSoftS = 0.25f; // seconds for nine tenths of the way
    static constexpr float kRateS = 0.2f;                               // over how long a change is measured
    static float Share(float dt, float s) { return s > 0 ? 1 - expf(-2.303f * dt / s) : 1.0f; }
    static float Rate(HecticPast::Followed& f, const Fact<float>& v, float dt)
    {
        if (!v.Has())
            return f.known = false, 0.0f;
        if (!f.known)
            return f.known = true, f.at = v.v, 0.0f;
        const float ahead = v.v - f.at;
        f.at += ahead * (1 - expf(-dt / kRateS));
        return ahead / kRateS;
    }
    HecticPast was_;
    float mid_ = 0;
};
} // namespace h2
