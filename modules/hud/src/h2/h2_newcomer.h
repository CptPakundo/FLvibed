// A NEW HOSTILE'S OWN MOMENT (OW 956; decided 10 Dec 21:32: "Yes, in both places", the target list and the threat sphere): one
// white-blue flash, fading within a second. Who is new, since when, its colour and its light stand here once, so the list's
// row (h2_panels_list.cpp RowFlash) and the sphere's ship flash together and alike.
// To wear it: ElementOut::newcomers (the frame's one, stepped once a frame, whatever is shown) gives the age,
//   const float age = e.newcomers->Age(id, m.given.t);            // the space object's id; -1: not new
//   const float k = e.life->Flash(age, kNewcomerFlash);           // 1 .. 0, how far toward kNewcomerRgb (motion in it)
// and the age goes into the element's live key (its light moves every frame it runs, and stands still at -1).
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_life.h"
#include "h2_model.h"

#include <cstdint>

namespace h2
{
constexpr float kNewcomerS = 1.0f;           // the flash's time
constexpr FlashForm kNewcomerFlash{0, kNewcomerS};
constexpr uint32_t kNewcomerRgb = 0x96C8FF;  // its colour

struct Newcomers
{
    static constexpr int kMost = 64;
    struct One
    {
        uint32_t id = 0;
        double seen = -1e300, at = -1e300; // last here; when it came (none: it was known)
        bool hostile = false;
    } who[kMost];
    double t = -1e300;

    // the frame's hostile ships, the list's and the threats'. Who is here at the first frame, after a load or a second without
    // one is known; one that turns hostile is new; one out of sight for Arrivals::kForgetSec is new again
    void Step(const Model& m)
    {
        const double now = m.given.t;
        if (now == t)
            return;
        const bool first = !(now >= t && now - t < 1);
        if (!(now >= t))
            *this = Newcomers();
        t = now;
        for (const ThreatBody& b : m.threats.bodies) // (first: a ship either of the two says is hostile is)
            if (b.ship.Has() && b.ship.v && !b.gone.Has() && b.hostile.Has() && b.hostile.v)
                Seen(b.id, true, now, first);
        for (const Contact& c : m.contacts)
            if (Listed(c))
                Seen(c.id, c.attitude.Has() && c.attitude.v == kHostile, now, first);
    }
    // seconds since it came, under kNewcomerS; -1: not new
    float Age(uint32_t id, double now) const
    {
        for (const One& o : who)
            if (id && o.id == id)
                return now - o.at >= 0 && now - o.at < kNewcomerS ? static_cast<float>(now - o.at) : -1.0f;
        return -1;
    }

  private:
    void Seen(const Fact<uint32_t>& id, bool hostile, double now, bool first)
    {
        if (!id.Has() || !id.v)
            return;
        One* o = &who[0];
        for (One& q : who) // (its own, else the one longest out of sight gives its place)
            if (q.id == id.v)
            {
                o = &q;
                break;
            }
            else if (q.seen < o->seen)
                o = &q;
        if (o->id != id.v)
            *o = One(), o->id = id.v;
        else if (now - o->seen > Arrivals::kForgetSec)
            o->hostile = false;
        if (hostile && !o->hostile)
            o->at = first ? -1e300 : now;
        o->hostile = hostile || (o->hostile && o->seen == now), o->seen = now;
    }
};
} // namespace h2
