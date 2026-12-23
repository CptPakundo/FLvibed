// core\game\screens\reticle_rules.h (pure): the holographic reticle's facts from HUD 2's reads and the mounted equipment.
// Each event in the frame it happens, one per event, none gathered or capped (a gun's every shot by its own timer as the
// game runs it, every fall of the shield and the hull); nothing compared across what is not the same flight (not flying,
// no hull, a gap, a load, another ship, shield or capacity); no shield mounted leaves out the shield alone; the look key.
#include "game/screens/reticle_rules.h"

#include "test.h"

#include <algorithm>
#include <initializer_list>

namespace
{
using reticlemodel::Kind;
using reticlemodel::Model;
using reticlerules::Carry;
using reticlerules::EquipRead;
using reticlerules::HudIn;
using reticlerules::Mounts;

HudIn Flying(double now, float shield = 1, float hull = 1)
{
    HudIn in;
    in.flying = true, in.hull = hull, in.shield = shield, in.power = 1, in.speed = 80, in.boost = 1;
    in.ship = 101, in.shieldArch = 202, in.hullMax = 2000, in.shieldMax = shield >= 0 ? 1000.0f : 0.0f;
    in.now = now;
    return in;
}
EquipRead Gun(uint32_t arch, int sub, float refire, float elapsed, float power = 20)
{
    EquipRead e;
    e.arch = arch, e.sub = sub, e.active = true, e.refire = refire, e.elapsed = elapsed, e.power = power;
    return e;
}
EquipRead Dropper(uint32_t arch, int sub, Kind kind, float elapsed, int ammo)
{
    EquipRead e;
    e.arch = arch, e.sub = sub, e.dropper = true, e.kind = kind, e.refire = 1, e.elapsed = elapsed, e.ammo = ammo;
    e.ammoArch = 0; // as the game reads a dropper: its mine or countermeasure is no Munition (in game 21 Nov 2026)
    return e;
}
// a gun-class launcher (no weapon energy) and its munition's stack
EquipRead Launch(uint32_t arch, int sub, float elapsed, int ammo, uint32_t ammoArch)
{
    EquipRead e = Gun(arch, sub, 2, elapsed, 0);
    e.active = false, e.ammo = ammo, e.ammoArch = ammoArch; // (the equip's active flag reads 0 for launchers)
    return e;
}
Mounts With(std::initializer_list<EquipRead> items)
{
    Mounts m;
    m.ok = true, m.engine = 303, m.thruster = 404, m.powerCap = 1000, m.powerRate = 100;
    for (const EquipRead& e : items)
        m.items[m.n++] = e;
    return m;
}
} // namespace

void Test_reticle_facts()
{
    using namespace reticlerules;
    const Mounts none = With({});
    // ---- not flying, no hull: nothing, and nothing compared across
    {
        Carry c;
        Model m;
        HudIn in = Flying(1);
        in.flying = false;
        Step(c, in, none, m);
        CHECK(!m.flying && m.hull < 0 && !c.primed && m.nHits == 0);
        in = Flying(1);
        in.hull = -1;
        Step(c, in, none, m);
        CHECK(!m.flying && !c.primed);
    }
    // ---- the values HUD 2 read go through as they are
    {
        Carry c;
        Model m;
        HudIn in = Flying(1, 0.4f, 0.7f);
        in.throttle = -0.5f, in.reverse = true, in.kill = true, in.burner = true, in.boost = 0.3f, in.cruise = 1, in.charge = 0.25f;
        in.chargeLeft = 3.5f, in.cruiseWait = 0.6f, in.missiles = 2, in.tail = true, in.shieldUp = false, in.power = 0.8f, in.speed = 123;
        Step(c, in, none, m);
        CHECK(m.flying && m.hull == 0.7f && m.shield == 0.4f && !m.shieldUp && m.power == 0.8f && m.speed == 123);
        CHECK(m.throttle == -0.5f && m.reverse && m.kill && m.burner && m.boost == 0.3f && m.cruise == 1 && m.charge == 0.25f);
        CHECK(m.chargeLeft == 3.5f && m.cruiseWait == 0.6f && m.missiles == 2 && m.tail && m.hullMax == 2000 && m.shieldMax == 1000);
        CHECK(m.nHits == 0); // the first frame is the comparison only
    }
    // ---- falls: one event a meter a frame, its share and points; rises are no hit
    {
        Carry c;
        Model m;
        Step(c, Flying(1, 1, 1), none, m);
        Step(c, Flying(1.016, 0.9f, 1), none, m);
        CHECK(m.nHits == 1 && m.hits[0].band == 0);
        CHECK_NEAR(m.hits[0].loss, 0.1f, 1e-6f);
        CHECK_NEAR(m.hits[0].points, 100.0f, 1e-3f);
        CHECK(!m.hits[0].reported && m.hits[0].side == 0); // no hit report: a drain
        Step(c, Flying(1.032, 0.7f, 0.95f), none, m);
        CHECK(m.nHits == 2 && m.hits[0].band == 0 && m.hits[1].band == 1);
        CHECK_NEAR(m.hits[1].points, 100.0f, 1e-3f);
        Step(c, Flying(1.048, 0.8f, 0.97f), none, m); // a battery, a nanobot
        CHECK(m.nHits == 0);
        Step(c, Flying(1.064, 0.8f, 0.97f), none, m);
        CHECK(m.nHits == 0);
        CHECK(c.drains == 3 && c.hits == 0);
    }
    // ---- the game's hit reports: counted per frame; a fall pairs with one this frame or in the 0.5 s before; its side
    {
        Carry c;
        Model m;
        HudIn in = Flying(1);
        in.reportSeq = 7, in.reportAt = 0.5; // (a report from before the flight: the baseline)
        Step(c, in, none, m);
        CHECK(m.reports == 0);
        in = Flying(1.016, 0.95f, 1);
        in.reportSeq = 7, in.reportAt = 0.5;
        Step(c, in, none, m);
        CHECK(m.nHits == 1 && !m.hits[0].reported); // the baseline report is not this hit's
        in = Flying(1.032, 0.9f, 1);
        in.reportSeq = 10, in.reportAt = 1.032, in.reportSide = true, in.reportBearing = 180; // three rounds, from the left
        Step(c, in, none, m);
        CHECK(m.reports == 3 && m.nHits == 1 && m.hits[0].reported);
        CHECK_NEAR(m.hits[0].side, -1.0f, 1e-5f);
        in = Flying(1.4, 0.85f, 0.99f); // 0.37 s after the report, no new one: still paired
        in.reportSeq = 10, in.reportAt = 1.032, in.reportSide = true, in.reportBearing = 0;
        Step(c, in, none, m);
        CHECK(m.reports == 0 && m.nHits == 2 && m.hits[0].reported && m.hits[1].reported);
        CHECK_NEAR(m.hits[1].side, 1.0f, 1e-5f);
        in = Flying(1.6, 0.8f, 0.99f); // 0.57 s after it
        in.reportSeq = 10, in.reportAt = 1.032, in.reportSide = true;
        Step(c, in, none, m);
        CHECK(m.nHits == 1 && !m.hits[0].reported && m.hits[0].side == 0);
        in = Flying(1.616, 0.8f, 0.99f);
        in.reportSeq = 11, in.reportAt = 1.616, in.reportSide = false; // no pose: paired, side unknown
        Step(c, in, none, m);
        CHECK(m.reports == 1 && m.nHits == 0);
        CHECK(c.reports == 4);
    }
    // ---- no cap: a fall in each of 120 frames at 60 Hz is 120 events (the arch shows every hit at the game's rate)
    {
        Carry c;
        Model m;
        Step(c, Flying(1, 1, 1), none, m);
        int events = 0;
        for (int i = 1; i <= 120; ++i)
        {
            HudIn in = Flying(1 + i / 60.0, 1 - i * 0.005f, 1 - i * 0.001f);
            in.reportSeq = static_cast<uint32_t>(i), in.reportAt = in.now; // (none before the flight: each one counts)
            Step(c, in, none, m);
            events += m.nHits;
            CHECK(m.reports == 1);
        }
        CHECK(events == 240);
        CHECK(c.hits == 240 && c.drains == 0 && c.reports == 120);
    }
    // ---- a damaging zone (radiation, a minefield's zone; the game's own flag, HudIn zone): the zone's damage lands on the
    // hull alone in steps of just over 1 % (Server.dll Ship::tick_zone_damage: Rh04's minefield, 200 a second on a
    // 2000-point ship, one 20-point step each 0.1 s) with no hit report. A hull fall there is the zone's under a standing
    // shield, and with the shield down a hit only while a report is tied to no earlier fall; the shield's falls and
    // everything outside a zone pair with the window as before.
    auto zoneIn = [&](int i, float shield, float hull) {
        HudIn in = Flying(1 + i / 60.0, shield, hull);
        in.zone = true;
        return in;
    };
    const float zoneStep = 0.0102f; // (20.4 points: the step's own overshoot of 1 %)
    auto zoneFalls = [](int i) { return i % 6 == 1; }; // a step each 0.1 s at 60 frames a second (never in a hit's frame)
    // the drain alone: every step a drain
    {
        Carry c;
        Model m;
        Step(c, zoneIn(0, 1, 1), none, m);
        float hull = 1;
        for (int i = 1; i <= 60; ++i)
        {
            if (zoneFalls(i))
                hull -= zoneStep;
            Step(c, zoneIn(i, 1, hull), none, m);
            CHECK(m.nHits == (zoneFalls(i) ? 1 : 0));
            CHECK(!m.nHits || (m.hits[0].band == 1 && !m.hits[0].reported && m.hits[0].side == 0));
        }
        CHECK(c.hits == 0 && c.drains == 10);
    }
    // shield hits at 4 a second with the drain (the critic's case, audit 309a_ finding 2): the shield's falls are hits,
    // every hull step inside their windows a drain (the rule before 21 Nov 2026 made those steps hull hits: audit 311_)
    {
        Carry c;
        Model m;
        Step(c, zoneIn(0, 1, 1), none, m);
        float shield = 1, hull = 1;
        uint32_t seq = 0;
        double at = -1;
        int shieldHits = 0, hullHits = 0, hullDrains = 0;
        for (int i = 1; i <= 120; ++i)
        {
            const bool hit = i > 10 && i % 15 == 0;
            if (hit)
                shield -= 0.05f, ++seq, at = 1 + i / 60.0;
            if (zoneFalls(i))
                hull -= zoneStep;
            HudIn in = zoneIn(i, shield, hull);
            in.reportSeq = seq, in.reportAt = at, in.reportSide = true, in.reportBearing = 90;
            Step(c, in, none, m);
            for (int h = 0; h < m.nHits; ++h)
                if (m.hits[h].band == 0)
                    shieldHits += m.hits[h].reported ? 1 : 0;
                else
                    (m.hits[h].reported ? hullHits : hullDrains) += 1;
        }
        CHECK(shieldHits == 8 && hullHits == 0 && hullDrains == 20);
        CHECK(c.hits == 8 && c.drains == 20);
    }
    // a step in the frame of a shield hit, its report a frame before and a new one in this frame (the game's trace,
    // Li01 badlands radiation, 50 a second: a 61.7-point step of a 3600-point hull each 5.2 s under ~10 shield hits a
    // second, audit 311_): the shield's hit, the hull's drain
    {
        Carry c;
        Model m;
        Step(c, zoneIn(0, 1, 1), none, m);
        HudIn in = zoneIn(1, 1, 1);
        in.reportSeq = 1, in.reportAt = in.now;
        Step(c, in, none, m);
        in = zoneIn(2, 0.996f, 1 - 0.01713f);
        in.reportSeq = 2, in.reportAt = in.now;
        Step(c, in, none, m);
        CHECK(m.nHits == 2 && m.hits[0].band == 0 && m.hits[0].reported && m.hits[1].band == 1 && !m.hits[1].reported);
        CHECK(m.hits[1].side == 0 && c.hits == 1 && c.drains == 1);
    }
    // the hull falls under a standing shield in a zone with reports open: the zone's (a standing shield takes a whole
    // round or blast); with no shield mounted the hull's reported fall is a hit
    {
        Carry c;
        Model m;
        Step(c, zoneIn(0, 0.5f, 1), none, m);
        HudIn in = zoneIn(1, 0.5f, 0.98f);
        in.reportSeq = 1, in.reportAt = in.now;
        Step(c, in, none, m);
        CHECK(m.nHits == 1 && !m.hits[0].reported);
        Carry c2;
        Step(c2, zoneIn(0, -1, 1), none, m);
        in = zoneIn(1, -1, 0.98f);
        in.reportSeq = 1, in.reportAt = in.now;
        Step(c2, in, none, m);
        CHECK(m.nHits == 1 && m.hits[0].band == 1 && m.hits[0].reported);
    }
    // hull hits with the shield down during the drain: each round's report its hit, each step between them a drain
    {
        Carry c;
        Model m;
        Step(c, zoneIn(0, 0, 1), none, m);
        float hull = 1;
        uint32_t seq = 0;
        double at = -1;
        for (int i = 1; i <= 60; ++i)
        {
            const bool round = i % 10 == 0; // 6 rounds a second, 30 points each
            if (round)
                hull -= 0.015f, ++seq, at = 1 + i / 60.0;
            if (zoneFalls(i))
                hull -= zoneStep;
            HudIn in = zoneIn(i, 0, hull);
            in.shieldUp = false, in.reportSeq = seq, in.reportAt = at;
            Step(c, in, none, m);
            CHECK(m.nHits == (round || zoneFalls(i) ? 1 : 0));
            if (m.nHits)
                CHECK(m.hits[0].band == 1 && m.hits[0].reported == round);
        }
        CHECK(c.hits == 6 && c.drains == 10);
    }
    // two reports a frame apart, then two rounds' falls (the game's trace: 90313.640 / .659 / .664, audit 311_): each
    // report ties one fall, so both are hits; a step after them, the reports all tied, drains
    {
        Carry c;
        Model m;
        Step(c, zoneIn(0, 0, 1), none, m);
        auto at = [&](int i, float hull, uint32_t seq, int reportFrame) {
            HudIn in = zoneIn(i, 0, hull);
            in.shieldUp = false, in.reportSeq = seq, in.reportAt = 1 + reportFrame / 60.0;
            Step(c, in, none, m);
        };
        at(1, 1, 1, 1);
        CHECK(m.nHits == 0);
        at(2, 0.985f, 2, 2);
        CHECK(m.nHits == 1 && m.hits[0].reported);
        at(3, 0.97f, 2, 2);
        CHECK(m.nHits == 1 && m.hits[0].reported);
        at(4, 0.97f - zoneStep, 2, 2);
        CHECK(m.nHits == 1 && !m.hits[0].reported);
        CHECK(c.hits == 2 && c.drains == 1 && c.untied == 0);
        // a fall long after the window: no report to tie, as before
        at(60, 0.9f, 2, 2);
        CHECK(m.nHits == 1 && !m.hits[0].reported && c.untied == 0);
    }
    // a real hull hit in the same frame as a step: one fall, the hit's (its points both together)
    {
        Carry c;
        Model m;
        Step(c, zoneIn(0, 0, 1), none, m);
        HudIn in = zoneIn(1, 0, 1 - zoneStep - 0.04f);
        in.shieldUp = false, in.reportSeq = 1, in.reportAt = in.now;
        Step(c, in, none, m);
        CHECK(m.nHits == 1 && m.hits[0].reported);
        CHECK_NEAR(m.hits[0].points, 2000 * (zoneStep + 0.04f), 0.05f);
    }
    // hull hits with the shield down outside a zone: every fall in a report's window a hit, a report taken or not (as
    // before: no drain is expected there)
    {
        Carry c;
        Model m;
        Step(c, Flying(1, 0, 1), none, m);
        for (int i = 1; i <= 30; ++i)
        {
            HudIn in = Flying(1 + i / 60.0, 0, 1 - i * 0.002f);
            in.reportSeq = 1, in.reportAt = 1 + 1 / 60.0;
            Step(c, in, none, m);
            CHECK(m.nHits == 1 && m.hits[0].band == 1 && m.hits[0].reported);
        }
        CHECK(c.hits == 30 && c.drains == 0);
    }
    // ---- no shield mounted (shield -1, capacity 0: a gunboat, a transport, a shield sold): the shield alone is left out
    {
        Carry c;
        Model m;
        const Mounts guns = With({Gun(11, 1, 0.25f, 5)});
        Step(c, Flying(1, -1, 1), guns, m);
        CHECK(m.flying && m.shield < 0 && m.shieldMax == 0 && m.key.shield == 0 && m.nGuns == 1);
        Step(c, Flying(1.016, -1, 0.9f), With({Gun(11, 1, 0.25f, 0)}), m);
        CHECK(m.nHits == 1 && m.hits[0].band == 1 && m.nGuns == 1 && m.guns[0].shot);
        // a shield that goes away (sold, a load into another loadout without one) and comes back is no hit
        Step(c, Flying(1.032, 0.5f, 0.9f), none, m);
        CHECK(m.nHits == 0);
        Step(c, Flying(1.048, -1, 0.9f), none, m);
        CHECK(m.nHits == 0);
    }
    // ---- not the same flight: another ship, another shield, another capacity, a gap, a load: no event
    {
        Carry c;
        Model m;
        Step(c, Flying(1, 1, 1), none, m);
        HudIn in = Flying(1.016, 0.5f, 0.5f);
        in.ship = 999;
        Step(c, in, none, m);
        CHECK(m.nHits == 0);
        in = Flying(1.032, 0.4f, 0.4f);
        in.ship = 999, in.shieldArch = 777; // a shield change: the hull still compares
        Step(c, in, none, m);
        CHECK(m.nHits == 1 && m.hits[0].band == 1);
        in = Flying(1.048, 0.3f, 0.3f);
        in.ship = 999, in.shieldArch = 777, in.shieldMax = 1500, in.hullMax = 2500;
        Step(c, in, none, m);
        CHECK(m.nHits == 0);
        in = Flying(2.2, 0.2f, 0.2f); // 1.15 s later
        in.ship = 999, in.shieldArch = 777, in.shieldMax = 1500, in.hullMax = 2500;
        Step(c, in, none, m);
        CHECK(m.nHits == 0 && m.flying);
        in.now = 2.216, in.loads = 1, in.hull = 0.1f, in.shield = 0.1f;
        Step(c, in, none, m);
        CHECK(m.nHits == 0);
        in.now = 2.232, in.hull = 0.05f;
        Step(c, in, none, m);
        CHECK(m.nHits == 1);
        in.now = 2.248, in.flying = false; // docked, a menu, a letterbox
        Step(c, in, none, m);
        in.now = 2.264, in.flying = true, in.hull = 0.01f;
        Step(c, in, none, m);
        CHECK(m.nHits == 0);
    }
    // ---- a gun's shots by its own timer, as the game runs it (Common.dll CELauncher: the timer counts up every update, a
    // shot sets it to 0 when it stands at the refire delay; Freelancer-Decomp common_celauncher.cpp:160-164, 239, 381-385):
    // every shot counted, none more, at 60 and at 144 frames a second, for the stock guns' shortest delay and a slow one
    for (const double fps : {60.0, 144.0, 30.0})
        for (const float refire : {0.12f, 0.5f})
        {
            Carry c;
            Model m;
            const float dt = static_cast<float>(1 / fps);
            float elapsed = 100;
            int fired = 0, seen = 0, firingFrames = 0;
            for (int f = 0; f < static_cast<int>(fps * 3); ++f)
            {
                elapsed = std::min(10000.0f, elapsed + dt);
                const bool held = f > 10 && f < fps * 2;
                if (held && elapsed >= refire)
                    elapsed = 0, ++fired;
                Step(c, Flying(1 + f * dt), With({Gun(11, 1, refire, elapsed)}), m);
                CHECK(m.nGuns == 1);
                seen += m.guns[0].shot;
                firingFrames += m.guns[0].firing;
            }
            CHECK(fired > 0 && seen == fired);
            CHECK(firingFrames > 0 && !m.guns[0].firing); // (rested a second at the end)
            CHECK(c.shots == static_cast<unsigned>(fired));
        }
    // ---- a paused game (the timer stands) and the timer's ceiling (10000 s): no shot
    {
        Carry c;
        Model m;
        for (int f = 0; f < 5; ++f)
            Step(c, Flying(1 + f / 60.0), With({Gun(11, 1, 0.2f, 0.05f), Gun(12, 2, 0.2f, 10000)}), m);
        CHECK(c.shots == 0 && !m.guns[0].firing && !m.guns[1].firing); // (firing follows a shot seen, never the timer alone)
    }
    // ---- guns and launchers: two guns of one kind are two; a gun that draws nothing is a launcher; a new one shoots
    // nothing on its first frame; two launchers of one munition share their rounds, the one whose timer went back launched
    {
        Carry c;
        Model m;
        const uint32_t laser = 11, javelin = 21, mine = 31, cm = 41;
        Step(c, Flying(1), With({Gun(laser, 1, 0.25f, 3), Gun(laser, 2, 0.25f, 3), Launch(javelin, 3, 9, 10, 99),
                                 Launch(javelin, 4, 9, 10, 99), Dropper(mine, 5, Kind::Mine, 9, 10), Dropper(cm, 6, Kind::Countermeasure, 9, 20)}), m);
        CHECK(m.mountsRead && m.nGuns == 2 && m.nLaunchers == 4);
        CHECK_NEAR(m.guns[0].draw, 80.0f, 1e-3f);
        CHECK(m.launchers[0].kind == Kind::Launcher && m.launchers[2].kind == Kind::Mine && m.launchers[3].kind == Kind::Countermeasure);
        Step(c, Flying(1.016), With({Gun(laser, 1, 0.25f, 0), Gun(laser, 2, 0.25f, 3.016f), Launch(javelin, 3, 9.016f, 9, 99),
                                     Launch(javelin, 4, 0, 9, 99), Dropper(mine, 5, Kind::Mine, 0, 9), Dropper(cm, 6, Kind::Countermeasure, 9.016f, 20),
                                     Gun(51, 7, 0.25f, 0)}), m);
        CHECK(m.nGuns == 3 && m.guns[0].shot && !m.guns[1].shot && !m.guns[2].shot); // (sub 7: new, its first frame)
        CHECK(!m.launchers[0].launched && m.launchers[1].launched && m.launchers[2].launched && !m.launchers[3].launched);
        CHECK(m.launchers[2].ammo == 9 && c.launches == 2 && c.shots == 1);
        // a failed read: nothing listed, the key's mounts unknown; the next good frame compares with the timers kept
        Mounts failed;
        Step(c, Flying(1.032, 0.9f), failed, m);
        CHECK(!m.mountsRead && m.nGuns == 0 && m.nLaunchers == 0 && m.key.nWeapons == 0 && m.key.engine == 0 && m.nHits == 1);
        Step(c, Flying(1.048), With({Gun(laser, 1, 0.25f, 0.032f), Gun(laser, 2, 0.25f, 0)}), m);
        CHECK(!m.guns[0].shot && m.guns[1].shot);
    }
    // ---- a try is not a shot (CELauncher::Fire sets the timer back on a try that fails; seen in game 21 Nov 2026: a
    // missile launcher's timer went back at the launch command, its rounds unchanged)
    {
        // a launcher whose timer went back with its rounds unchanged launched nothing; two launchers of one munition both
        // back while the stack fell by one: one launch (the first); by two: both
        Carry c;
        Model m;
        Step(c, Flying(1), With({Launch(21, 3, 9, 22, 98), Launch(22, 4, 9, 17, 99), Launch(23, 5, 9, 17, 99)}), m);
        Step(c, Flying(1.016), With({Launch(21, 3, 0, 22, 98), Launch(22, 4, 0, 16, 99), Launch(23, 5, 0, 16, 99)}), m);
        CHECK(!m.launchers[0].launched && m.launchers[1].launched && !m.launchers[2].launched && c.launches == 1);
        Step(c, Flying(1.032), With({Launch(21, 3, 2.1f, 22, 98), Launch(22, 4, 2.1f, 16, 99), Launch(23, 5, 2.1f, 16, 99)}), m);
        Step(c, Flying(1.048), With({Launch(21, 3, 2.2f, 22, 98), Launch(22, 4, 0, 14, 99), Launch(23, 5, 0, 14, 99)}), m);
        CHECK(!m.launchers[0].launched && m.launchers[1].launched && m.launchers[2].launched && c.launches == 3);
        // the rounds fell with no timer going back (a refire shorter than a frame, a jettison): no launch to name
        Step(c, Flying(1.064), With({Launch(21, 3, 2.3f, 21, 98), Launch(22, 4, 0.1f, 14, 99), Launch(23, 5, 0.1f, 14, 99)}), m);
        CHECK(!m.launchers[0].launched && c.launches == 3);
    }
    {
        // droppers (no munition read: ammoArch 0) count their own stack: a drop when the timer went back and it fell; a try
        // with the stack unchanged (empty, or the delay) is none; two droppers of one kind share the stack; the stack of a
        // dropper is not a launcher's whose munition id equals the dropper's archetype id
        Carry c;
        Model m;
        Step(c, Flying(1), With({Dropper(31, 5, Kind::Mine, 9, 10), Dropper(41, 6, Kind::Countermeasure, 9, 20)}), m);
        Step(c, Flying(1.016), With({Dropper(31, 5, Kind::Mine, 0, 9), Dropper(41, 6, Kind::Countermeasure, 0, 19)}), m);
        CHECK(m.nLaunchers == 2 && m.launchers[0].launched && m.launchers[1].launched && c.launches == 2);
        CHECK(m.launchers[0].kind == Kind::Mine && m.launchers[1].kind == Kind::Countermeasure);
        Step(c, Flying(1.032), With({Dropper(31, 5, Kind::Mine, 1.5f, 9), Dropper(41, 6, Kind::Countermeasure, 1.5f, 19)}), m);
        Step(c, Flying(1.048), With({Dropper(31, 5, Kind::Mine, 0, 9), Dropper(41, 6, Kind::Countermeasure, 0, 19)}), m);
        CHECK(!m.launchers[0].launched && !m.launchers[1].launched && c.launches == 2);
        Carry c2;
        Step(c2, Flying(1), With({Dropper(31, 5, Kind::Mine, 9, 10), Dropper(31, 6, Kind::Mine, 9, 10), Launch(21, 3, 9, 10, 31)}), m);
        Step(c2, Flying(1.016), With({Dropper(31, 5, Kind::Mine, 0, 9), Dropper(31, 6, Kind::Mine, 0, 9), Launch(21, 3, 0, 10, 31)}), m);
        CHECK(m.launchers[0].launched && !m.launchers[1].launched && !m.launchers[2].launched && c2.launches == 1);
    }
    {
        // a gun whose rounds are counted (a mod's ammo gun) spends one too: energy held but the stack unchanged is a try
        Carry c;
        Model m;
        EquipRead g = Gun(61, 1, 0.25f, 3);
        g.ammo = 5, g.ammoArch = 77;
        Step(c, Flying(1), With({g}), m);
        g.elapsed = 0;
        Step(c, Flying(1.016), With({g}), m);
        CHECK(m.nGuns == 1 && !m.guns[0].shot && c.shots == 0);
        g.elapsed = 0.3f;
        Step(c, Flying(1.3), With({g}), m);
        g.elapsed = 0, g.ammo = 4;
        Step(c, Flying(1.316), With({g}), m);
        CHECK(m.guns[0].shot && c.shots == 1);
    }
    {
        // a gun's try with the weapon energy empty, in a trade lane, or with no power plant read: no shot, not firing
        Carry c;
        Model m;
        HudIn in = Flying(1);
        in.power = 0.001f; // 1 point of 1000; a shot draws 20, the plant gives 100 a second
        Step(c, in, With({Gun(11, 1, 0.25f, 3)}), m);
        in.now = 1.016;
        Step(c, in, With({Gun(11, 1, 0.25f, 0)}), m);
        CHECK(m.nGuns == 1 && !m.guns[0].shot && !m.guns[0].firing && c.shots == 0);
        in.now = 1.032, in.power = 0.5f;
        Step(c, in, With({Gun(11, 1, 0.25f, 0.016f)}), m);
        CHECK(!m.guns[0].firing); // (the last try failed: the timer under its delay says nothing)
        in.now = 1.3;
        Step(c, in, With({Gun(11, 1, 0.25f, 0)}), m);
        CHECK(m.guns[0].shot && m.guns[0].firing && c.shots == 1);
        in.now = 1.5;
        Step(c, in, With({Gun(11, 1, 0.25f, 0.2f)}), m);
        in.now = 1.6, in.lane = true;
        Step(c, in, With({Gun(11, 1, 0.25f, 0)}), m);
        CHECK(!m.guns[0].shot && !m.guns[0].firing && c.shots == 1);
        in.now = 1.8, in.lane = false;
        Step(c, in, With({Gun(11, 1, 0.25f, 0.2f)}), m);
        in.now = 1.9;
        Mounts noPlant = With({Gun(11, 1, 0.25f, 0)});
        noPlant.powerCap = 0;
        Step(c, in, noPlant, m);
        CHECK(!m.guns[0].shot && c.shots == 1);
        // two guns' timers back in one frame: each shot the energy held, in the ship's order
        in.now = 2.2, in.power = 0.02f;
        Step(c, in, With({Gun(11, 1, 0.25f, 0.3f), Gun(12, 2, 0.25f, 0.3f)}), m);
        in.now = 2.21; // 20 + 100 x 0.01 + 0.5 = 21.5 points: one shot of 20
        Step(c, in, With({Gun(11, 1, 0.25f, 0), Gun(12, 2, 0.25f, 0)}), m);
        CHECK(m.guns[0].shot && !m.guns[1].shot && c.shots == 2);
        in.now = 2.5, in.power = 0.1f;
        Step(c, in, With({Gun(11, 1, 0.25f, 0.29f), Gun(12, 2, 0.25f, 0.29f)}), m);
        in.now = 2.51; // 100 + 1 + 0.5 points: both
        Step(c, in, With({Gun(11, 1, 0.25f, 0), Gun(12, 2, 0.25f, 0)}), m);
        CHECK(m.guns[0].shot && m.guns[1].shot && c.shots == 4);
    }
    // ---- the look key: the ship, its shield (none: 0), engine, thruster, the weapons in the ship's order, the droppers after
    {
        Carry c;
        Model m;
        Step(c, Flying(1), With({Gun(11, 1, 0.25f, 3), Gun(21, 3, 0.5f, 9, 0), Dropper(31, 5, Kind::Mine, 9, 10)}), m);
        const reticlelook::Key k = KeyOf(m);
        CHECK(k.ship == 101 && k.shield == 202 && k.engine == 303 && k.thruster == 404);
        CHECK(k.weapons.size() == 3 && k.weapons[0] == 11 && k.weapons[1] == 21 && k.weapons[2] == 31);
        Step(c, Flying(1.016, -1), With({Gun(11, 1, 0.25f, 3)}), m);
        CHECK(KeyOf(m).shield == 0 && KeyOf(m) != k);
        Step(c, Flying(1.032), With({Gun(11, 1, 0.25f, 3), Gun(21, 3, 0.5f, 9, 0), Dropper(31, 5, Kind::Mine, 9, 10)}), m);
        CHECK(KeyOf(m) == k);
    }
    // ---- the debug counts outlive an unprime (they count the session's flights)
    {
        Carry c;
        Model m;
        Step(c, Flying(1, 1, 1), none, m);
        Step(c, Flying(1.016, 0.5f, 1), none, m);
        Unprime(c);
        CHECK(c.drains == 1 && c.frames == 2 && !c.primed);
    }
    // ---- a shield battery's and a nanobot's use (the plan's D2a, lane halo's 19o rule): the meter's rise paired within
    // 0.6 s, either order, with a fall in the count aboard; one event when the pair completes, from / to the rise's values
    {
        auto at = [](double now, float shield, float hull, int batt, int nano) {
            HudIn in = Flying(now, shield, hull);
            in.batteries = batt, in.nanobots = nano;
            return in;
        };
        // the counts go through; unknown stays -1
        {
            Carry c;
            Model m;
            Step(c, at(1, 0.5f, 1, 7, 3), none, m);
            CHECK(m.batteries == 7 && m.nanobots == 3 && m.nUses == 0);
            Step(c, Flying(1.016, 0.5f, 1), none, m);
            CHECK(m.batteries == -1 && m.nanobots == -1 && m.nUses == 0);
        }
        // the same frame (as seen in game: the points and the count change together)
        {
            Carry c;
            Model m;
            Step(c, at(1, 0.4f, 1, 7, 3), none, m);
            Step(c, at(1.016, 0.9f, 1, 6, 3), none, m);
            CHECK(m.nUses == 1 && m.uses[0].kind == 0 && m.uses[0].from == 0.4f && m.uses[0].to == 0.9f);
            CHECK(c.uses == 1 && m.nHits == 0);
            Step(c, at(1.032, 0.95f, 1, 6, 3), none, m); // a second rise frame: no second event (the pair is spent)
            CHECK(m.nUses == 0);
            Step(c, at(1.7, 0.95f, 1, 6, 3), none, m); // ... and it is forgotten unpaired
            CHECK(m.nUses == 0 && c.unpaired == 1 && c.uses == 1);
        }
        // the count falls first, the rise 0.5 s later: the rise's frame
        {
            Carry c;
            Model m;
            Step(c, at(1, 0.4f, 1, 7, 3), none, m);
            Step(c, at(1.016, 0.4f, 1, 6, 3), none, m);
            CHECK(m.nUses == 0);
            Step(c, at(1.516, 0.8f, 1, 6, 3), none, m);
            CHECK(m.nUses == 1 && m.uses[0].from == 0.4f && m.uses[0].to == 0.8f);
        }
        // the rise first (over two frames), the count's fall 0.5 s later: the fall's frame, from the first rise to the last
        {
            Carry c;
            Model m;
            Step(c, at(1, 0.4f, 1, 7, 3), none, m);
            Step(c, at(1.016, 0.6f, 1, 7, 3), none, m);
            Step(c, at(1.032, 0.8f, 1, 7, 3), none, m);
            CHECK(m.nUses == 0);
            Step(c, at(1.516, 0.805f, 1, 6, 3), none, m); // (0.005: the shield's own regeneration, no rise)
            CHECK(m.nUses == 1 && m.uses[0].from == 0.4f && m.uses[0].to == 0.8f);
        }
        // 0.61 s apart either way: nothing
        {
            Carry c;
            Model m;
            Step(c, at(1, 0.4f, 1, 7, 3), none, m);
            Step(c, at(1.016, 0.8f, 1, 7, 3), none, m);
            Step(c, at(1.626, 0.8f, 1, 6, 3), none, m);
            CHECK(m.nUses == 0 && c.unpaired == 1);
            Step(c, at(2.236, 1.0f, 1, 6, 3), none, m);
            CHECK(m.nUses == 0);
        }
        // a rise under 1 % (regeneration), a count unknown, a fall with no rise (jettisoned), a rise with no fall (none
        // used): nothing
        {
            Carry c;
            Model m;
            Step(c, at(1, 0.4f, 1, 7, 3), none, m);
            Step(c, at(1.016, 0.405f, 1, 6, 3), none, m); // under 1 %
            CHECK(m.nUses == 0);
            Step(c, at(2, 0.405f, 1, 6, 3), none, m);
            Step(c, at(2.016, 0.9f, 1, -1, 3), none, m); // the count unknown
            CHECK(m.nUses == 0);
            Step(c, at(2.032, 0.9f, 1, 5, 3), none, m); // (read again: -1 before it, no fall)
            CHECK(m.nUses == 0);
            Step(c, at(3, 0.9f, 1, 4, 3), none, m); // a fall with no rise
            CHECK(m.nUses == 0);
            Step(c, at(3.9, 1.0f, 1, 4, 3), none, m); // a rise with no fall
            CHECK(m.nUses == 0);
            Step(c, at(4.8, 1.0f, 1, 4, 3), none, m);
            CHECK(m.nUses == 0 && c.uses == 0 && c.unpaired == 2);
        }
        // another ship or shield, a gap: no pair across
        {
            Carry c;
            Model m;
            Step(c, at(1, 0.4f, 1, 7, 3), none, m);
            HudIn in = at(1.016, 0.9f, 1, 6, 3);
            in.shieldArch = 203;
            Step(c, in, none, m);
            CHECK(m.nUses == 0);
            Step(c, at(1.032, 0.4f, 1, 7, 3), none, m);
            Step(c, at(3, 0.9f, 1, 6, 3), none, m);
            CHECK(m.nUses == 0);
        }
        // a nanobot: any rise of the hull with the nanobots' fall (one nanobot's step in one frame: not verified in game);
        // with a battery in the same frame both, the battery's first
        {
            Carry c;
            Model m;
            Step(c, at(1, 0.4f, 0.5f, 7, 3), none, m);
            Step(c, at(1.016, 0.9f, 0.505f, 6, 2), none, m);
            CHECK(m.nUses == 2 && m.uses[0].kind == 0 && m.uses[1].kind == 1);
            CHECK(m.uses[1].from == 0.5f && m.uses[1].to == 0.505f);
            Step(c, at(1.032, 0.9f, 0.505f, 6, 2), none, m);
            CHECK(m.nUses == 0 && c.uses == 2);
        }
    }
}
