// What the flight HUD does as things happen to the ship (pure): the rim's events (modules\hud\src\h2\h2_archrim.h: the burner's kick,
// the charge's dashes, cruise reached, a charge called off, the hull's red run and embers, the generator destroyed), the rule book
// (h2_archnews.h: the low rows' beat, the ship's fill and its news, the destroyed generator's times), the glitching
// (h2_life.h: full motion and the flashes' share alone, a blow told from the fire), the patterns' motion (h2_pattern.h PatternFlow:
// rest, still, refill, the engine's own way; none without the full motion), a tile's texels moved round in their cell and back
// (Atlas::PatternSlide), a strip of a panel torn sideways (h2_grow.h Grown).
#include "../../modules/hud/src/h2/h2_archrim.h"
#include "../../modules/hud/src/h2/h2_grow.h"
#include "../../modules/hud/src/h2/h2_life.h"
#include "../../modules/hud/src/h2/h2_pattern.h"

#include "test.h"

#include <cmath>
#include <vector>

namespace
{
h2::Own Ship(float shield, float hull, int engine)
{
    h2::Own o;
    o.shield.Set(shield), o.hull.Set(hull), o.engine.Set(engine), o.throttle.Set(0.5f);
    return o;
}
// the rim stepped at 60 a second from `t` for `secs`
void Run(h2::RimWake& w, const h2::Own& o, double& t, float secs, int motion = 0, float fx = 1, float gen = -1)
{
    for (int i = 0, n = static_cast<int>(secs * 60 + 0.5f); i < n; ++i)
        t += 1.0 / 60, h2::RimStep(w, o, t, o.shield.v <= 0, false, motion, fx, gen < 0 ? gen : gen + i / 60.0f);
}
} // namespace

void Test_h2_arch()
{
    using namespace h2;
    // ---- the rim's events
    {
        RimWake w;
        double t = 10;
        Own o = Ship(1, 1, kEngNormal);
        Run(w, o, t, 0.5f);
        RimNow n = RimNowOf(w);
        CHECK(n.kick == 0 && n.ends == 0 && n.off == 0 && n.dash < 0 && n.run < 0 && n.news == 0 && n.embers == 0 && !n.gen);
        o.engine.Set(kEngBurner);
        Run(w, o, t, 0.1f);
        CHECK(RimNowOf(w).kick > 0.8f);
        Run(w, o, t, 1);
        CHECK(RimNowOf(w).kick == 0);
        o.engine.Set(kEngCruiseCharge), o.cruiseCharge.Set(0.5f);
        Run(w, o, t, 0.2f);
        const float d0 = RimNowOf(w).dash;
        Run(w, o, t, 0.1f);
        CHECK(d0 >= 0 && RimNowOf(w).dash >= 0 && RimNowOf(w).dash != d0);
        o.engine.Set(kEngCruise);
        Run(w, o, t, 0.1f);
        n = RimNowOf(w);
        CHECK(n.run >= 0 && n.dash < 0 && n.off == 0);
        Run(w, o, t, 2);
        CHECK(RimNowOf(w).run < 0 && RimNowOf(w).ends == 0);
        o.engine.Set(kEngCruiseCharge), Run(w, o, t, 0.2f), o.engine.Set(kEngNormal), Run(w, o, t, 0.05f);
        CHECK(RimNowOf(w).off > 0.9f && RimNowOf(w).run < 0); // (called off: no cruise)
    }
    // ... the hull low: the red run from the crown and the embers; with less motion nothing rises, nothing runs
    for (int motion = 0; motion < 3; ++motion)
    {
        RimWake w;
        double t = 10;
        Run(w, Ship(1, 0.5f, kEngNormal), t, 0.2f, motion);
        const int few = RimNowOf(w).embers;
        Run(w, Ship(1, 0.1f, kEngNormal), t, 0.5f, motion);
        bool moved = false;
        for (int i = 0; i < 70; ++i)
        {
            Run(w, Ship(1, 0.1f, kEngNormal), t, 1 / 60.0f, motion);
            const RimNow n = RimNowOf(w);
            moved = moved || n.beatRun >= 0;
            CHECK(n.embers == (motion ? 0 : RimWakeLook::kEmbers));
        }
        CHECK(motion ? few == 0 : few > 0 && few < RimWakeLook::kEmbers);
        CHECK(moved == (motion == 0));
    }
    // ---- the rule book (h2_archnews.h): the low rows' one beat - faster the nearer to empty, hull and shield its leaders, lit at once by
    // a hit, none while a row fills, steady without the flashes
    {
        struct Seen
        {
            int beats = 0, hull = 0; // the beats; those the hull's row flashed with
            float most[kArchRows] = {};
        };
        auto flies = [](float hull, float shield, float power, float fuel, int hitEvery = 0, float back = 0) {
            ArchBeat b;
            BeatIn in;
            Seen s;
            bool was = false;
            for (int i = 0; i < 1200; ++i)
            {
                const float fall = 1e-5f * i;
                in.t = 5 + i / 60.0, in.dt = 1 / 60.0f, in.hit = in.hullHit = hitEvery && i % hitEvery == 0;
                in.share[kRowHull] = hull - fall, in.share[kRowPower] = power < 0 ? power : power - fall, in.share[kRowEngine] = fuel < 0 ? fuel : fuel - fall;
                in.share[kRowShield] = hitEvery ? shield + back * static_cast<float>(i % hitEvery) : shield; // (it fills between two hits)
                b.Step(in);
                CHECK(!in.hit || i == 0 || !b.warns[kRowHull] || b.on); // (a hit: lit at once)
                for (int r = 0; r < kArchRows; ++r)
                    s.most[r] = std::max(s.most[r], b.low[r]);
                s.hull += b.low[kRowHull] > 0.1f && !was, was = b.low[kRowHull] > 0.1f;
            }
            return s.beats = b.count, s;
        };
        const Seen calm = flies(0.9f, 1, -1, -1), some = flies(0.24f, 1, -1, -1), more = flies(0.12f, 1, -1, -1), most = flies(0.03f, 1, -1, -1);
        CHECK(calm.beats == 0 && some.beats > 15 && more.beats > some.beats && most.beats > more.beats);
        CHECK(flies(0.03f, 0.2f, -1, -1).beats == most.beats); // (two low rows: the beat of the lower one)
        const Seen fuel = flies(0.24f, 1, 0.02f, 0.02f), alone = flies(0.9f, 1, 0.02f, -1);
        CHECK(fuel.beats == some.beats && fuel.hull == some.hull); // (energy and fuel nearly out neither hurry nor slow the hull's)
        CHECK(alone.beats > 15 && alone.most[kRowPower] == kRowWarn[kRowPower].strength && alone.most[kRowHull] == 0);
        CHECK(flies(0.9f, 0.1f, -1, -1, 20, 0.001f).most[kRowShield] > 0.9f); // (under fire a shield fills between two hits: it warns all the same)
        for (const bool first : {true, false}) // (a shield down from the first step is no news; one that breaks is)
        {
            ArchBeat b;
            BeatIn in;
            in.t = 5, in.dt = 1 / 60.0f, in.down = first;
            b.Step(in), in.t += 1 / 60.0, in.down = true, b.Step(in);
            CHECK(b.blinks == !first);
        }
        for (const bool still : {false, true})
        {
            ArchBeat b;
            BeatIn in;
            in.still = still;
            bool shown = false, full = false;
            for (int i = 0; i < 400; ++i) // (it fills from 5 % to whole)
            {
                in.t = 5 + i / 60.0, in.dt = 1 / 60.0f, in.share[kRowHull] = std::min(1.0f, 0.05f + 0.004f * i);
                b.Step(in);
                shown = shown || (i > 2 && b.low[kRowHull] > 0), full = full || b.full[kRowHull] > 0;
            }
            CHECK(!shown && full == !still);
            in.share[kRowHull] = 0.2f;
            for (int i = 0; i < 120; ++i)
            {
                in.t += 1 / 60.0, b.Step(in);
                CHECK(!still || i < 1 || b.low[kRowHull] == hud2bars::kBeatHeld);
            }
        }
    }
    // ... the ship's fill falls with the hull and turns red from half on, the worst news has its outline, a load tells nothing
    {
        ShipWake s;
        ShipIn in;
        auto step = [&](float hull, float shield) { in.t += 1 / 60.0, in.hull = hull, in.shield = shield, s.Step(in); };
        in.t = 3, in.at[kNewsHullHit] = 1;
        step(1, 1);
        CHECK(s.now.level == 1 && s.now.red == 0 && s.now.news == kNewsNone && s.now.arc == 1 && s.now.ship && s.now.ring);
        in.at[kNewsShieldHit] = in.at[kNewsHullHit] = in.t;
        step(0.6f, 0.4f);
        CHECK(s.now.level == 0.6f && s.now.red == 0 && s.now.arcRed > 0 && s.now.news == kNewsHullHit && s.now.newsA > 0.9f);
        in.at[kNewsShieldHit] = in.t;
        step(0.2f, 0.3f);
        CHECK(s.now.red == 1 && s.now.news == kNewsHullHit); // (the worse one keeps the outline)
        for (int i = 0; i < 12; ++i) // (hit in every second frame: each hit at its full light)
        {
            if (i % 2 == 0)
                in.at[kNewsHullHit] = in.t + 1 / 60.0;
            step(0.2f, 0.3f);
            CHECK(i % 2 || s.now.newsA == 1);
        }
        step(0.3f, 0.3f);
        CHECK(s.now.mendA > 0 && s.now.mend == 0.2f);
        in.down = true, in.motion = 1, in.at[kNewsHullHit] = in.t;
        step(0.25f, 0.3f);
        CHECK(s.now.arc == 0 && s.now.newsA == 0 && s.now.stutter < 0);
    }
    // ... the generator destroyed: the row's end before the rim has come in, the sparks one after the other, for as long as it is gone
    {
        CHECK(!RowGone(0.1f, 0) && RowGone(0.1f, 1) && RowGone(1, 0) && RimIn(-1, 0) == 0 && RimIn(0.5f, 0) == 0 && RimIn(2, 0) == 1 && RimIn(0, 2) == 1);
        float was = 1e9f;
        int bursts = 0;
        float last = -1;
        for (int i = 0; i < 6000; ++i)
        {
            const float gen = i / 60.0f, age = StumpAt(40 + i / 60.0, gen).age;
            CHECK(age <= gen - kSparksFrom + 0.05f && (StumpAt(40 + i / 60.0, kLongGone).age >= 0) == (StumpAt(40 + i / 60.0, 99).age >= 0));
            if (age >= 0 && age < was)
            {
                CHECK(last < 0 || gen - last > 0.31f);
                last = gen, ++bursts;
            }
            was = age >= 0 ? age : 1e9f;
        }
        CHECK(bursts > 90 && last > 95);
    }
    // ... the generator destroyed: the rim in its own light, red and amber in turn, steady without the flashes
    {
        RimWake w, calm;
        double t = 10, u = 10;
        Run(w, Ship(1, 1, kEngNormal), t, 0.2f), Run(calm, Ship(1, 1, kEngNormal), u, 0.2f, 0, 0);
        bool amber = false, red = false;
        for (int i = 0; i < 120; ++i)
        {
            Run(w, Ship(0, 1, kEngNormal), t, 1 / 60.0f, 0, 1, i / 60.0f);
            const RimNow n = RimNowOf(w);
            CHECK(n.gen && n.failed && !n.beat);
            amber = amber || n.genAmber, red = red || !n.genAmber;
            Run(calm, Ship(0, 1, kEngNormal), u, 1 / 60.0f, 0, 0, i / 60.0f);
            const RimNow c = RimNowOf(calm);
            CHECK(c.gen && !c.genAmber && c.level == 1 && c.genTry == 0);
        }
        CHECK(amber && red);
    }
    // ---- the glitching: a calm flight whole; a shield lost at once a blow; less motion or no flashes: none
    for (int k = 0; k < 4; ++k) // (full; fades only; no motion; full with the flashes off)
    {
        Model m;
        m.given.motion = k < 3 ? k : 0, m.given.flashes = k == 3 ? 0.0f : 1.0f;
        m.own = Ship(1, 1, kEngNormal);
        uint32_t ends[kSits][2] = {};
        LifeCarry c;
        LifeNow now;
        auto run = [&](float secs) {
            for (int i = 0, n = static_cast<int>(secs * 60 + 0.5f); i < n; ++i)
                m.given.t += 1.0 / 60, LifeStep(m, ends, 0, 0xFF0000, 0, c, now);
        };
        run(1);
        CHECK(now.glitch == 0 && !now.blow && now.weaponFlash == 0);
        m.own.shield.Set(0.05f), m.own.shieldState.Set(kShieldRebuilding); // (broken, its value climbing already)
        run(0.1f);
        CHECK(k == 0 ? now.glitch > 0.5f && now.blow : now.glitch == 0 && !now.blow);
        run(2);
        CHECK(now.glitch == 0);
        m.weapons.gone.push_back(LostWeapon());
        run(1 / 60.0f);
        CHECK(k == 3 ? now.weaponFlash == 0 : now.weaponFlash > 0);
        run(2);
        CHECK(now.weaponFlash == 0 && now.glitch == 0);
        // (the fire: the hull losing a tenth five times a second - torn at the hit, whole again before the next)
        for (int i = 0; i < 5; ++i)
        {
            m.own.hull.Set(m.own.hull.v - 0.1f), run(1 / 60.0f);
            CHECK(k == 0 ? now.glitch > 0.5f && !now.blow : now.glitch == 0);
            run(0.1f);
            CHECK(now.glitch == 0);
            run(1 / 12.0f);
        }
        run(2);
        // (a load: the ship another one after a gap, nothing of it lost under fire)
        m.given.t += 3, m.own.hull.Set(0.1f), m.own.shield.Set(0.01f), m.weapons.gone.push_back(LostWeapon());
        run(1 / 60.0f);
        CHECK(now.glitch == 0 && now.weaponFlash == 0);
        // (a drain tells the same at any frame rate: half the hull in a second at 400 a second, 0.00125 a frame)
        m.own.hull.Set(1);
        run(1);
        float most = 0;
        for (int i = 0; i < 400; ++i)
            m.own.hull.Set(m.own.hull.v - 0.00125f), m.given.t += 1 / 400.0, LifeStep(m, ends, 0, 0xFF0000, 0, c, now), most = std::max(most, now.glitch);
        CHECK(k == 0 ? most > 0.5f : most == 0);
    }
    // ---- ONE RULE FOR EVERY LOW BAR (hud2_bars.h LowBar): the own ship's row, a target's, a row of the list, an ally's and the protected
    // ship's hull, all falling alike, beat alike: whole for kQuietAfter s after the last loss, then at kQuietDepth of it and on; a new
    // loss brings the whole beat back; one that fills does not warn; Hit effects Soft and Off, and less motion, calm them alike
    for (const bool both : {false, true}) // (the hull alone; the shield too, the lower one: one beat for a ship's two)
        for (const auto& [motion, flashes] : {std::pair<int, float>{0, 1.0f}, {0, 0.5f}, {0, 0.0f}, {1, 1.0f}, {2, 1.0f}})
        {
            Model m;
            m.given.t = 50, m.given.scene = kSceneFlight, m.given.motion = motion, m.given.flashes = flashes, m.own = Ship(1, 1, kEngNormal);
            m.target.id.Set(1), m.contacts.resize(2), m.allies.resize(1), m.contacts[0].id.Set(1), m.contacts[1].id.Set(2), m.allies[0].id.Set(3);
            uint32_t ends[kSits][2] = {};
            LifeCarry c;
            LifeNow now;
            LowBars lows;
            const uint64_t others[] = {LowKey(1, true), LowKey(2, true), LowKey(3, true), kLowProtected};
            float top = 0, foot = 9;
            int beats = 0;
            auto run = [&](float hull, float secs) { // (the most and the least light in it, and how often it came on)
                top = 0, foot = 9, beats = 0;
                m.own.hull.Set(hull), m.target.hull.Set(hull), m.contacts[1].hull.Set(hull), m.allies[0].hull.Set(hull), m.edges.nn.protect.Set(hull);
                const float shield = !both ? 1.0f : hull > 0.3f ? hull : 0.4f * hull;
                m.own.shield.Set(shield), m.target.shield.Set(shield), m.contacts[1].shield.Set(shield), m.allies[0].shield.Set(shield);
                m.contacts[0].hull.Set(hull + 0.02f); // (the target's own row, read later: the target's own read counts)
                float was = 0;
                for (int i = 0, n = static_cast<int>(secs * 60 + 0.5f); i < n; ++i)
                {
                    m.given.t += 1.0 / 60, LifeStep(m, ends, 0, 0xFF0000, 0, c, now), lows.Step(m, now);
                    const float own = now.arch->low[kRowHull];
                    for (const uint64_t bar : others) // (their shields, and their hulls; nothing left: another's has nothing to beat in)
                    {
                        if (hull <= 0 || (both && bar == kLowProtected)) // (that one has no shield of its own)
                            continue;
                        CHECK_NEAR(lows.Light(bar), own, 1e-5);
                        CHECK_NEAR(lows.Light(bar & ~uint64_t{1}), now.arch->low[kRowShield], 1e-5);
                    }
                    top = std::max(top, own), foot = std::min(foot, own), beats += own > 0.1f && was <= 0.1f, was = own;
                }
            };
            const bool moves = motion == 0 && flashes > 0;
            const float whole = moves ? 1 - (1 - hud2bars::kBeatHeld) * (1 - flashes) : hud2bars::kBeatHeld;
            run(0.9f, 1);
            CHECK(top == 0 && !lows.Low(others[0]));
            run(0.2f, 1), run(0.2f, hud2bars::kQuietAfter - 1.5f);
            CHECK_NEAR(top, whole, 0.01);
            CHECK(lows.Low(others[0]) && (flashes < 1 || !moves || (foot == 0 && beats > 5)) && (moves || foot == top));
            run(0.2f, 2), run(0.2f, 10); // (long after the last loss: on at 40 %)
            CHECK_NEAR(top, whole * hud2bars::kQuietDepth, 0.01);
            CHECK(flashes < 1 || !moves || (foot == 0 && beats > 10));
            run(0.19f, 1);
            CHECK_NEAR(top, whole, 0.01);
            for (int i = 0; i < 30; ++i) // (it fills)
                run(0.19f + 0.001f * i, 1 / 60.0f);
            CHECK(top == 0);
            run(0.9f, 1);
            CHECK(top == 0 && !lows.Low(others[3]));
            run(0, 1);
            CHECK(!lows.Low(others[1])); // (nothing left: nothing to beat in)
        }
    // ---- the patterns' motion
    {
        PatternFlow f;
        double t = 5;
        Own o = Ship(0.5f, 1, kEngNormal);
        auto run = [&](float secs, const PatternState* e = nullptr, bool moves = true) {
            for (int i = 0, n = static_cast<int>(secs * 30 + 0.5f); i < n; ++i)
                t += 1.0 / 30, f.Step(o, e, 10, t, moves);
        };
        run(1);
        CHECK(f.at[0] > 0.1f && f.at[0] < 0.2f && f.at[1] > 0.1f);
        run(12);
        CHECK(f.at[0] == 0 && f.at[1] == 0 && f.at[2] == 0); // (still, each figure whole in its cell)
        o.shield.Set(0.6f);
        run(0.2f);
        CHECK(f.at[0] > 0.1f && f.at[1] == 0); // (filling: faster, the shield's alone)
        PatternState burn;
        burn.lit = true, burn.flowSpeed = 0.1f, burn.flowIn = false; // (one cell a second, outward)
        run(12);
        run(0.25f, &burn);
        CHECK(f.at[2] > 0.6f && f.at[2] < 0.9f);
        run(0.1f, &burn, false);
        CHECK(f.at[0] == 0 && f.at[2] == 0);
    }
    // ---- a tile's texels moved round in their cell: the colours stay, a whole turn is where it began
    {
        Atlas at;
        const int w = 12, h = 4;
        std::vector<float> cov(w * h, 0.0f);
        for (int y = 0; y < h; ++y)
            cov[y * w + 2] = 1;
        float uv[4], knock[4];
        CHECK(at.PatternPlace(77, w, h, cov, 1, uv, knock));
        auto snap = [&] { return std::vector<uint32_t>(at.Texels()); };
        const std::vector<uint32_t> was = snap();
        CHECK(!at.PatternSlide(78, 3, w) && !at.PatternSlide(77, 0, w) && !at.PatternSlide(77, 3, w + 1));
        CHECK(at.PatternSlide(77, 3, w) && !at.PatternSlide(77, 3, w) && !at.PatternSlide(77, 3 + w, w));
        const std::vector<uint32_t> moved = snap();
        size_t alpha = 0, colour = 0;
        for (size_t i = 0; i < was.size(); ++i)
            alpha += (was[i] >> 24) != (moved[i] >> 24), colour += (was[i] & 0xFFFFFF) != (moved[i] & 0xFFFFFF);
        CHECK(alpha == 4u * h && colour == 0); // (the column gone and come, in the coverage and in its knock-out)
        CHECK(at.PatternSlide(77, w, w) && snap() == was);
    }
    // ---- a strip torn: its part of a triangle across by dx, the rest where it was painted; an outline's as well
    for (int framed = 0; framed < 2; ++framed)
    {
        Lists from, to;
        const float corner[3][2] = {{0, 0}, {100, 0}, {0, 100}};
        for (const auto& p : corner)
        {
            V v = {};
            v.x = p[0], v.y = p[1], v.rhw = 1, v.col = 0xFFFFFFFF;
            from.v[kLLight].push_back(v);
        }
        if (framed)
        {
            Framed f;
            f.x1 = f.y1 = 100, f.end[kLLight] = 3;
            from.frames.push_back(f);
        }
        GrowBy by;
        by.x1 = by.y1 = 100;
        by.held.band[1].y = 40, by.held.band[1].dx = 7;
        by.held.band[2].y = 60;
        GrowMap map;
        Grown(from, nullptr, by, to, map);
        float top = 1e9f, mid = 1e9f, low = 1e9f;
        const std::vector<V>& v = to.v[kLLight];
        CHECK(v.size() > 3 && v.size() % 3 == 0);
        for (size_t i = 0; i + 3 <= v.size(); i += 3)
        {
            const float y = (v[i].y + v[i + 1].y + v[i + 2].y) / 3, x = std::min(v[i].x, std::min(v[i + 1].x, v[i + 2].x));
            float& least = y < 40 ? top : y < 60 ? mid : low;
            least = std::min(least, x);
        }
        CHECK(fabsf(top) < 0.01f && fabsf(mid - 7) < 0.01f && fabsf(low) < 0.01f);
    }
}
