// THE CONTACT LIST WAKES IN CALM FLIGHT (the maintainer, 22 Dec 2026, OW 2667-2671: "Even when the HUD is calm and the target list is
// hidden according to our behavior rules, I want it to wake up and show all targets within our own weapons range whenever a target
// enters or leaves that range"; "everything targetable"; "I don't even want this as a switch - this is the new target list behavior
// when the HUD is allowed to fade when calm"). The RULE (WakeStep, pure; the caller keeps the carry and hands every object that can be
// targeted with the range the list shows of it, its nearest surface: surfacerange.h):
// - OUR RANGE is the longest of what the player can fire now: the guns switched on (Weapons::reach) and each loaded launcher's seeker
//   (WeaponsReach). No weapon, or its reach unread: nothing wakes. Another weapon group moves the range, not a target: what is in range
//   then is taken as known;
// - a crossing: in range where it was not (one never seen before that is in range has entered it), or out of it, or gone (shot,
//   docked, tractored) for `gone` s. One in range leaves it only `margin` of it further out, so what rests on the edge crosses once;
// - each crossing keeps the list awake `hold` s from then. It goes to sleep `hold` s after the last one, whatever is in range;
// - what is near after a launch, a load, a jump or a trade lane is taken as known for `silence` s, and nothing wakes in a lane or a jump
//   (no weapon fires there, and a ring passes every few seconds). In danger or a fight the list stands by itself: crossings are only
//   learned.
// What it shows: every object in range, the nearest first, whatever filter is picked. With nothing in range there is nothing to show: it
// does not wake.
// Its rows stand in the order of the game's own list, which shows all while this one is awake (core\game\contactlist.h; hud2.cpp
// SetListFilter), so NEXT / PREVIOUS TARGET step through them; those the game lacks after them in this order:
// ITS ORDER IS STEADY (WakeOrder): as it wakes, the nearest first; awake, a row goes over another only where it is clearly nearer - `trade`
// of the other's range, `tradeLeast` m at least -, so two ships that cross by a few metres do not swap to and fro. No row stands under one
// it is clearly nearer than; one that comes in stands by its range.
// UNDER THE POINTER NO ROW CHANGES: a list awake stays so while the pointer is on it, its rows, the allies' at its foot with them
// (h2_allies.h), and their order as they stood when it came (one that is gone leaves), each to be clicked, and sleeps `hold` s after it left; one the pointer opened shows the player's filter
// and does not wake. A filter picked (a tab, the key) is the player's word: the list shows that one, awake no more.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_model.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace h2
{
struct WakeObj
{
    uint32_t id = 0;
    float range = -1; // m to its nearest surface, < 0 unread
};
struct WakeIn
{
    double t = 0;
    bool fades = false;  // the HUD may fade in calm (hud_fade)
    bool flying = false; // in space, the player's ship there
    bool travel = false; // in a trade lane or a jump
    bool calm = false;   // h2_house.h SitPeace
    bool pointer = false; // on the list (ElementOut::hovered)
    int filter = -1;     // the filter picked (ListFilter)
    float reach = 0;     // m (WeaponsReach); 0: no weapon, or unread
    std::vector<WakeObj> objs;
    std::vector<uint32_t> foot; // who stands at the list's foot now, in its order (AlliesStep)
};
struct WakeRule
{
    float hold = 4, silence = 3, gone = 1; // s (the hold: hudwake.h kLingerS, every other part's)
    float margin = 0.10f, marginLeast = 50; // of the range, m
    float trade = 0.10f, tradeLeast = 10;   // of the farther row's range, m
};
struct WakeCarry
{
    struct One
    {
        uint32_t id = 0;
        bool in = false;
        double seen = 0;
        float range = 0;
    };
    double t = -1e300, silentUntil = -1e300, until = -1e300;
    float reach = 0;
    int filter = -1;
    std::vector<One> all;
    std::vector<uint32_t> shown, foot; // the rows as last given, over the foot and at it (kept under the pointer)
    // the last crossing: whose, which way, how far (what `hud2 wake` says)
    int crossings = 0, wakes = 0;
    uint32_t lastId = 0;
    bool lastIn = false;
    float lastRange = 0;
    double lastAt = -1e300;
};

inline float WakeOut(float reach, const WakeRule& k) { return reach + std::max(k.marginLeast, k.margin * reach); }

// the rows' order: `at` (what is in range, the nearest first) against `was`, the rows as they stood (none: `at` as it is). Those that stood
// keep their places but for one clearly nearer than a row over it, which goes over that one; then each that came in, over the first row
// farther than it
inline void WakeOrder(std::vector<const WakeCarry::One*>& at, const std::vector<uint32_t>& was, const WakeRule& k)
{
    using One = const WakeCarry::One*;
    std::vector<One> to;
    const auto over = [&](One o, auto&& before) { to.insert(std::find_if(to.begin(), to.end(), before), o); };
    const auto stood = [&](One o) { return std::find(was.begin(), was.end(), o->id) != was.end(); };
    for (const uint32_t id : was)
        if (const auto o = std::find_if(at.begin(), at.end(), [&](One x) { return x->id == id; }); o != at.end())
            over(*o, [&](One x) { return x->range - (*o)->range >= std::max(k.tradeLeast, k.trade * x->range); });
    for (const One o : at)
        if (!stood(o))
            over(o, [&](One x) { return x->range > o->range; });
    at.swap(to);
}

// one step (the foot's rows: WakeCarry::foot, awake or not); `inRange` (may be null): the ids in range, the nearest first. True: the list is awake
inline bool WakeStep(const WakeIn& in, const WakeRule& k, WakeCarry& c, std::vector<uint32_t>* inRange = nullptr)
{
    if (inRange)
        inRange->clear();
    if (!in.fades || !in.flying || !(in.reach > 0) || !std::isfinite(in.reach) || !(in.t >= c.t))
    {
        c = WakeCarry(), c.foot = in.foot;
        if (!in.fades || !in.flying || !(in.reach > 0) || !std::isfinite(in.reach))
            return false;
    }
    if (c.t < -1e299 || in.travel)
        c.silentUntil = in.t + k.silence;
    const bool known = in.t < c.silentUntil || std::fabs(in.reach - c.reach) > 1; // (learned, no crossing)
    const bool stood = c.t < c.until; // (awake a step ago: its rows stand)
    c.t = in.t, c.reach = in.reach;
    if (in.travel || !in.calm || in.filter != c.filter)
        c.until = -1e300;
    c.filter = in.filter;
    const bool held = in.pointer && in.t < c.until; // (awake, and the pointer on it)
    if (held)
        c.until = in.t + k.hold;
    auto crossed = [&](uint32_t id, bool into, float range) {
        if (known || !in.calm || in.pointer)
            return;
        c.wakes += !(in.t < c.until);
        ++c.crossings, c.lastId = id, c.lastIn = into, c.lastRange = range, c.lastAt = in.t, c.until = in.t + k.hold;
    };
    const float out = WakeOut(in.reach, k);
    for (const WakeObj& o : in.objs)
    {
        if (!o.id)
            continue;
        auto s = std::find_if(c.all.begin(), c.all.end(), [&](const WakeCarry::One& x) { return x.id == o.id; });
        if (s == c.all.end())
            c.all.push_back({o.id, false, in.t, o.range}), s = c.all.end() - 1;
        s->seen = in.t;
        if (!(o.range >= 0)) // (unread: as it was)
            continue;
        s->range = o.range;
        const bool now = o.range <= (s->in ? out : in.reach);
        if (now != s->in)
            s->in = now, crossed(o.id, now, o.range);
    }
    for (size_t i = 0; i < c.all.size();)
        if (in.t - c.all[i].seen > k.gone)
        {
            const WakeCarry::One was = c.all[i];
            c.all.erase(c.all.begin() + static_cast<long>(i));
            if (was.in)
                crossed(was.id, false, was.range);
        }
        else
            ++i;
    if (held)
        for (std::vector<uint32_t>* rows : {&c.shown, &c.foot})
            rows->erase(std::remove_if(rows->begin(), rows->end(), [&](uint32_t id) { return std::none_of(c.all.begin(), c.all.end(), [&](const WakeCarry::One& o) { return o.id == id; }); }), rows->end());
    else
    {
        c.foot = in.foot;
        std::vector<const WakeCarry::One*> at;
        for (const WakeCarry::One& o : c.all)
            if (o.in)
                at.push_back(&o);
        std::stable_sort(at.begin(), at.end(), [](const WakeCarry::One* a, const WakeCarry::One* b) { return a->range < b->range; });
        if (stood && in.t < c.until)
            WakeOrder(at, c.shown, k);
        c.shown.clear();
        for (const WakeCarry::One* o : at)
            c.shown.push_back(o->id);
    }
    if (inRange)
        *inRange = c.shown;
    return in.t < c.until && !c.shown.empty();
}

// how far the player can fire now (m; 0: nothing to fire, or unread): the longest of the guns switched on and of every launcher with a
// round aboard and a seeker that is not shot off (Launcher::reach: farther than that the game never locks); a mine and a
// countermeasure are dropped, not fired
inline float WeaponsReach(const Weapons& w)
{
    float r = w.reach.Has() && std::isfinite(w.reach.v) ? std::max(0.0f, w.reach.v) : 0.0f;
    for (const Launcher& l : w.launchers)
        if (l.reach.Has() && std::isfinite(l.reach.v) && !(l.rounds.Has() && l.rounds.v <= 0) && !(l.health.Has() && l.health.v <= 0) &&
            !(l.kind.Has() && (l.kind.v == kLaunchMine || l.kind.v == kLaunchCm)))
            r = std::max(r, l.reach.v);
    return r;
}
} // namespace h2
