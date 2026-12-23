// core\game\screens\threat_rules.h (pure): the threat sphere's facts from threat_screen.cpp's reads and HUD 2's. Every hit
// report lit on its own attacker in its frame, none gathered or capped (the maintainer's "every hit at the game's own rate");
// a report with no attacker lights nothing; a launch on a missile's first sight only; a ship that
// only carries missiles is nothing; nothing compared across what is not the same flight (not flying, a gap, a load,
// another ship); the camera's kind and the missile's time to impact by its source; a ship's closing speed and gun reach
// as read (fails closed); an arrival on a ship's first frame listed as hostile, never on a baseline frame; a hit fall's
// share per attacker (split over the reports it is tied to; unknown where it cannot be).
#include "game/screens/threat_rules.h"
#include "../../modules/hud/src/h2_threatsfill.h"

#include "test.h"

namespace
{
using threatmodel::Model;
using threatmodel::Threat;
using threatrules::Carry;
using threatrules::In;
using threatrules::MissileRead;
using threatrules::ObjectRead;
using threatrules::ReportRead;

constexpr uint32_t kPlayer = 9000, kShip = 101;

In Flying(double now)
{
    In in;
    in.flying = true, in.now = now, in.player = kPlayer, in.shipArch = kShip, in.camOk = true, in.poseOk = true;
    in.camera = threatmodel::Chase, in.shipRadius = 12, in.scanRange = 2500, in.reportsRead = true;
    return in;
}
ObjectRead Ship(uint32_t id, float dist, bool hostile = true)
{
    ObjectRead o;
    o.id = id, o.ship = true, o.pos[2] = -dist, o.dist = dist, o.radius = 9, o.hostile = hostile;
    return o;
}
ReportRead Report(uint32_t seq, uint32_t owner, int cls = 1, int via = 1, int kind = 1)
{
    ReportRead r;
    r.seq = seq, r.kind = kind, r.via = via, r.cls = cls, r.owner = owner, r.object = 50000 + seq;
    return r;
}
MissileRead Missile(uint32_t id, uint32_t owner, float dist)
{
    MissileRead m;
    m.id = id, m.owner = owner, m.pos[2] = -dist, m.dist = dist;
    return m;
}
const Threat* Find(const Model& m, uint32_t id)
{
    for (const Threat& t : m.threats)
        if (t.id == id)
            return &t;
    return nullptr;
}
int Hits(const Model& m, uint32_t id)
{
    const Threat* t = Find(m, id);
    return t ? t->hits : -1;
}
} // namespace

void Test_threat_facts()
{
    using namespace threatrules;
    // ---- not flying: an empty model, nothing carried (the counts stay)
    {
        Carry c;
        Model m;
        In in = Flying(1);
        in.flying = false;
        in.objects.push_back(Ship(1, 500));
        Step(c, in, m);
        CHECK(!m.flying && m.threats.empty() && !c.primed);
    }
    // ---- the first frame of a flight: its reports and its missiles are the baseline (they came before it)
    {
        Carry c;
        Model m;
        In in = Flying(1);
        in.objects = {Ship(1, 500)};
        in.reportSeq = 7, in.reports = {Report(6, 1), Report(7, 1)};
        in.missiles = {Missile(300, 1, 900)};
        Step(c, in, m);
        CHECK(m.flying && m.reports == 0 && Hits(m, 1) == 0 && !Find(m, 1)->launched && c.reportSeq == 7 && c.launches == 0);
        CHECK(Find(m, 300) && Find(m, 300)->missile && Find(m, 300)->owner == 1);
    }
    // ---- every report on its own attacker, in its frame: N of one ship in one frame -> N; two ships in one frame -> both
    {
        Carry c;
        Model m;
        In in = Flying(1);
        in.objects = {Ship(1, 500), Ship(2, 700)};
        Step(c, in, m);
        in = Flying(1.016);
        in.objects = {Ship(1, 500), Ship(2, 700)};
        in.reportSeq = 5, in.reports = {Report(1, 1), Report(2, 1), Report(3, 2), Report(4, 1), Report(5, 2, 2)};
        Step(c, in, m);
        CHECK(m.reports == 5 && m.unpaired == 0 && Hits(m, 1) == 3 && Hits(m, 2) == 2 && c.lit == 5);
        // the next frame lights nothing new: a hit is the frame's own
        in = Flying(1.032);
        in.objects = {Ship(1, 500), Ship(2, 700)};
        in.reportSeq = 5;
        Step(c, in, m);
        CHECK(m.reports == 0 && Hits(m, 1) == 0 && Hits(m, 2) == 0);
        // a report already taken is never taken twice (the host answers after the carry's sequence; this guards it)
        in = Flying(1.048);
        in.objects = {Ship(1, 500)};
        in.reportSeq = 5, in.reports = {Report(5, 1)};
        Step(c, in, m);
        CHECK(m.reports == 0 && Hits(m, 1) == 0);
    }
    // ---- no cap at any rate: one hit every frame at 30 / 60 / 144 fps for 2 s, and 7 / 10 a second, all passed on
    for (const double fps : {30.0, 60.0, 144.0})
    {
        Carry c;
        Model m;
        uint32_t seq = 0;
        unsigned lit = 0;
        const int frames = static_cast<int>(2 * fps);
        for (int f = 0; f <= frames; ++f)
        {
            In in = Flying(1 + f / fps);
            in.objects = {Ship(1, 300)};
            if (f > 0)
                in.reports = {Report(++seq, 1)};
            in.reportSeq = seq;
            Step(c, in, m);
            lit += static_cast<unsigned>(std::max(0, Hits(m, 1)));
        }
        CHECK(lit == static_cast<unsigned>(frames) && c.lit == lit && c.unpaired == 0);
    }
    for (const double perSec : {7.0, 10.0})
    {
        Carry c;
        Model m;
        uint32_t seq = 0;
        unsigned lit = 0, frames = 0;
        double next = 1 + 1 / perSec;
        for (int f = 0; f <= 180; ++f) // 3 s at 60 fps
        {
            const double now = 1 + f / 60.0;
            In in = Flying(now);
            in.objects = {Ship(1, 300)};
            while (f > 0 && now >= next)
                in.reports.push_back(Report(++seq, 1)), next += 1 / perSec;
            in.reportSeq = seq;
            Step(c, in, m);
            lit += static_cast<unsigned>(std::max(0, Hits(m, 1)));
            frames += Hits(m, 1) > 0;
        }
        CHECK(lit == seq && seq >= static_cast<uint32_t>(3 * perSec) - 1 && frames == lit); // (one a frame at these rates)
    }
    // ---- what lights nothing, counted: a bump, a report with no source, an attacker not in the system, the player's own
    {
        Carry c;
        Model m;
        In in = Flying(1);
        in.objects = {Ship(1, 500)};
        Step(c, in, m);
        in = Flying(1.016);
        in.objects = {Ship(1, 500)};
        in.reportSeq = 6;
        in.reports = {Report(1, 0, 0, 0, 2), Report(2, 1, 1, 0), Report(3, 0, 2, 2), Report(4, 4444), Report(5, kPlayer, 2, 2),
                      Report(6, 1, 2, 2)};
        Step(c, in, m);
        CHECK(m.reports == 6 && m.unpaired == 5 && Hits(m, 1) == 1);
        CHECK(c.bumps == 1 && c.noSource == 2 && c.notHere == 2 && c.lit == 1 && c.unpaired == 5);
        CHECK(!Find(m, 4444)); // (an attacker the system does not hold is no mark)
    }
    // ---- reports the host no longer held: known to have come, lighting nothing
    {
        Carry c;
        Model m;
        In in = Flying(1);
        in.objects = {Ship(1, 500)};
        in.reportSeq = 10;
        Step(c, in, m);
        in = Flying(1.016);
        in.objects = {Ship(1, 500)};
        in.reportSeq = 110; // 100 reports in one frame; the host kept the newest 64
        for (uint32_t s = 47; s <= 110; ++s)
            in.reports.push_back(Report(s, 1));
        Step(c, in, m);
        CHECK(m.reports == 100 && Hits(m, 1) == 64 && m.unpaired == 36 && c.lost == 36 && c.reportSeq == 110);
    }
    // ---- a launch is a missile's first sight while the flight is watched: once; a carrier is nothing until it launches;
    // its missile keeps it listed while it homes
    {
        Carry c;
        Model m;
        In in = Flying(1);
        in.objects = {Ship(5, 1500, false)}; // a neutral ship that carries missiles
        Step(c, in, m);
        CHECK(m.threats.empty());
        in = Flying(1.016);
        in.objects = {Ship(5, 1500, false)};
        in.missiles = {Missile(301, 5, 1450)};
        Step(c, in, m);
        CHECK(Find(m, 5) && Find(m, 5)->launched && c.launches == 1 && Find(m, 301)->owner == 5);
        for (int f = 2; f < 60; ++f)
        {
            in = Flying(1 + f / 60.0);
            in.objects = {Ship(5, 1500, false)};
            in.missiles = {Missile(301, 5, 1450 - 10.0f * f)};
            Step(c, in, m);
            CHECK(Find(m, 5) && !Find(m, 5)->launched);
        }
        CHECK(c.launches == 1);
        // the missile gone a frame and back (a read that missed it): no second launch
        in = Flying(2.0);
        in.objects = {Ship(5, 1500, false)};
        Step(c, in, m);
        CHECK(m.threats.empty()); // (no deed left: the neutral launcher is no mark)
        in = Flying(2.016);
        in.objects = {Ship(5, 1500, false)};
        in.missiles = {Missile(301, 5, 800)};
        Step(c, in, m);
        CHECK(!Find(m, 5)->launched && c.launches == 1);
        // a second missile: a second launch
        in = Flying(2.032);
        in.objects = {Ship(5, 1500, false)};
        in.missiles = {Missile(301, 5, 790), Missile(302, 5, 1440)};
        Step(c, in, m);
        CHECK(Find(m, 5)->launched && c.launches == 2);
    }
    // ---- hostile ships near are listed, far ones not (the scanner's range or 5000 m, whichever is more); any deed lists
    {
        Carry c;
        Model m;
        In in = Flying(1);
        in.objects = {Ship(1, 4900), Ship(2, 5100), Ship(3, 300, false), Ship(4, 9000, false)};
        in.firing = {4};
        in.targetId = 1;
        Step(c, in, m);
        CHECK(Find(m, 1) && Find(m, 1)->isTarget && !Find(m, 2) && !Find(m, 3) && Find(m, 4) && Find(m, 4)->firing);
        CHECK(Find(m, 4) && Find(m, 4)->ship && !Find(m, 4)->hostile); // (a neutral ship listed by its deed)
        in.scanRange = 6000, in.now = 1.016;
        Step(c, in, m);
        CHECK(Find(m, 2) && m.scanRange == 6000);
        in.scanRange = 0, in.now = 1.032; // unread: 2500 m is near, 5000 m still lists
        Step(c, in, m);
        CHECK(Find(m, 1) && !Find(m, 2) && m.scanRange == 0);
        ObjectRead station = Ship(7, 3000, false); // a station's guns: not a ship, listed by its deed
        station.ship = false;
        in.objects.push_back(station), in.firing = {7}, in.now = 1.048;
        Step(c, in, m);
        CHECK(Find(m, 7) && Find(m, 7)->firing);
        // what each is (PX4's list: ships only, each with its attitude): a hostile ship, a station's guns
        CHECK(Find(m, 1)->ship && Find(m, 1)->hostile && !Find(m, 7)->ship && !Find(m, 7)->hostile);
    }
    // ---- the gates compare nothing across: a gap, a load, another ship, another ship type
    for (int gate = 0; gate < 4; ++gate)
    {
        Carry c;
        Model m;
        In in = Flying(1);
        in.objects = {Ship(1, 500)};
        Step(c, in, m);
        in = Flying(gate == 0 ? 2.5 : 1.016);
        in.loads = gate == 1 ? 1 : 0;
        in.player = gate == 2 ? kPlayer + 1 : kPlayer;
        in.shipArch = gate == 3 ? kShip + 1 : kShip;
        in.objects = {Ship(1, 500)};
        in.reportSeq = 3, in.reports = {Report(1, 1), Report(2, 1), Report(3, 1)};
        in.missiles = {Missile(400, 1, 900)};
        Step(c, in, m);
        CHECK(m.flying && m.reports == 0 && Hits(m, 1) == 0 && !Find(m, 1)->launched && c.reportSeq == 3);
        // the frame after it: watched again
        in.now += 0.016, in.reportSeq = 4, in.reports = {Report(4, 1)}, in.missiles.push_back(Missile(401, 1, 950));
        Step(c, in, m);
        CHECK(Hits(m, 1) == 1 && Find(m, 1)->launched && c.launches == 1);
    }
    // ---- a clock that goes back is a gap too; no host call: no report is known, the sequence untouched
    {
        Carry c;
        Model m;
        In in = Flying(5);
        in.objects = {Ship(1, 500)};
        Step(c, in, m);
        in.now = 4, in.reportSeq = 2, in.reports = {Report(1, 1), Report(2, 1)};
        Step(c, in, m);
        CHECK(Hits(m, 1) == 0 && c.reportSeq == 2);
        in.now = 4.016, in.reportsRead = false, in.reportSeq = 0, in.reports.clear();
        Step(c, in, m);
        CHECK(m.reports == 0 && c.reportSeq == 2);
    }
    // ---- the camera's kind as read; no pose: no camera (nothing can stand round the ship)
    for (const int kind : {threatmodel::Chase, threatmodel::Cockpit, threatmodel::Turret, threatmodel::Rear, threatmodel::Other})
    {
        Carry c;
        Model m;
        In in = Flying(1);
        in.camera = kind, in.cam.cx = 640;
        Step(c, in, m);
        CHECK(m.camera == kind && m.camOk && m.cam.cx == 640);
        in.poseOk = false, in.now = 1.016;
        Step(c, in, m);
        CHECK(!m.camOk);
    }
    // ---- a missile's time to impact: its own velocity (the game's), else its closing speed, else 150 m/s; each counted
    {
        Carry c;
        Model m;
        In in = Flying(1);
        MissileRead a = Missile(500, 1, 1000), b = Missile(501, 1, 1000), d = Missile(502, 1, 1000), e = Missile(503, 1, 1000);
        a.velOk = true, a.vel[2] = 250;              // straight at the player (the ship at the origin, the missile at -z)
        in.shipVel[2] = -50;                         // the ship flies toward it: closing 300 m/s
        b.closing = 200;                             // no velocity read: from the positions
        e.velOk = true, e.vel[2] = -100;             // flying away: as slow as the least closing speed
        in.objects = {Ship(1, 1200)};
        in.missiles = {a, b, d, e};
        Step(c, in, m);
        CHECK(fabsf(Find(m, 500)->tti - 1000.0f / 300) < 1e-3f);
        CHECK(fabsf(Find(m, 501)->tti - 5.0f) < 1e-4f);
        CHECK(fabsf(Find(m, 502)->tti - 1000.0f / kGuessSpeed) < 1e-3f);
        CHECK(fabsf(Find(m, 503)->tti - 1000.0f / kLeastClosing) < 1e-2f);
        CHECK(c.speedGame == 2 && c.speedClosing == 1 && c.speedGuess == 1);
    }
    // ---- the counts outlive an unprime; same inputs, same model
    {
        Carry c1, c2;
        Model m1, m2;
        for (int f = 0; f < 3; ++f)
        {
            In in = Flying(1 + f * 0.016);
            in.objects = {Ship(1, 500), Ship(2, 900)};
            in.firing = {2};
            in.reportSeq = static_cast<uint32_t>(f), in.reports = {Report(static_cast<uint32_t>(f), 1)};
            Step(c1, in, m1), Step(c2, in, m2);
        }
        CHECK(m1.threats.size() == m2.threats.size() && Hits(m1, 1) == Hits(m2, 1) && c1.lit == c2.lit && c1.lit == 2);
        Unprime(c1);
        CHECK(!c1.primed && c1.lit == 2 && c1.frames == 3 && c1.seen.empty());
    }

    // ---- the objects' list between full reads (audit 299_ FIX after verifier)
    {
        using threatrules::Keep;
        using threatrules::NeedFullList;
        using threatrules::ObjectList;
        ObjectList l;
        const std::vector<uint32_t> none;
        CHECK(NeedFullList(l, false, 1.0, kPlayer, 3, none)); // no list yet
        ObjectRead station = Ship(7, 3000, false);
        station.ship = false;
        l.valid = true, l.at = 1.0, l.player = kPlayer, l.loads = 3, l.objects = {Ship(1, 500), Ship(2, 900), station};
        l.missing = {66};
        CHECK(!NeedFullList(l, false, 1.05, kPlayer, 3, none));          // the list stands between ticks
        CHECK(NeedFullList(l, true, 1.05, kPlayer, 3, none));            // HUD 2's tick: in full
        CHECK(NeedFullList(l, false, 1.0 + threatrules::kListMaxAgeSec, kPlayer, 3, none)); // too old
        CHECK(NeedFullList(l, false, 0.5, kPlayer, 3, none));            // the clock went back
        CHECK(NeedFullList(l, false, 1.05, kPlayer + 1, 3, none));       // another ship
        CHECK(NeedFullList(l, false, 1.05, kPlayer, 4, none));           // a load
        CHECK(!NeedFullList(l, false, 1.05, kPlayer, 3, {1, 7, kPlayer, 0})); // owners it holds, the player, none
        CHECK(NeedFullList(l, false, 1.05, kPlayer, 3, {1, 55}));       // an owner it lacks: in full this frame
        CHECK(!NeedFullList(l, false, 1.05, kPlayer, 3, {66}));         // one the last full read did not find: not again
        // what a full read keeps: ships; another object that did something now, or was kept before
        ObjectRead buoy = station;
        buoy.id = 8;
        CHECK(Keep(ObjectList(), Ship(3, 100), none) && !Keep(ObjectList(), buoy, none) && Keep(ObjectList(), buoy, {8}));
        CHECK(Keep(l, station, none) && !Keep(l, buoy, none));
        // a frame between: the ships and the objects that did something now, at the positions of now, nearest first; one gone
        const float me[3] = {0, 0, 0};
        auto pos = [](ObjectRead& o) {
            if (o.id == 2)
                return false; // gone
            o.pos[0] = 0, o.pos[1] = 0, o.pos[2] = o.id == 1 ? -800.0f : -200.0f;
            return true;
        };
        std::vector<ObjectRead> now = threatrules::Objects(l, none, me, pos);
        CHECK(now.size() == 1 && now[0].id == 1 && std::fabs(now[0].dist - 800) < 0.01f && now[0].hostile && now[0].radius == 9);
        now = threatrules::Objects(l, {7}, me, pos);
        CHECK(now.size() == 2 && now[0].id == 7 && std::fabs(now[0].dist - 200) < 0.01f && now[1].id == 1 && !now[0].ship);
        // so the rules see between ticks what they would see from a full read at those positions: a hit on the station lit
        Carry c;
        Model m;
        In in = Flying(1.0);
        in.objects = threatrules::Objects(l, none, me, pos);
        threatrules::Step(c, in, m);
        In next = Flying(1.016);
        next.objects = threatrules::Objects(l, {7}, me, pos), next.reportSeq = 1, next.reports = {Report(1, 7)};
        threatrules::Step(c, next, m);
        CHECK(c.lit == 1 && Hits(m, 7) == 1);
        // the list carries each ship's closing speed and reach between full reads (one tick old at most)
        l.objects[0].closingOk = true, l.objects[0].closing = 55, l.objects[0].reach = 700;
        now = threatrules::Objects(l, none, me, pos);
        CHECK(now.size() == 1 && now[0].closingOk && now[0].closing == 55 && now[0].reach == 700);
    }
    // ---- closing speed and gun reach: a ship's and a solar's as read; unread or not a number -> not read (0); a missile's none
    {
        Carry c;
        Model m;
        In in = Flying(1);
        ObjectRead a = Ship(1, 500), b = Ship(2, 600), s = Ship(7, 800, false), n = Ship(3, 900);
        a.closingOk = true, a.closing = 120, a.reach = 600;
        b.closingOk = true, b.closing = -35, b.reach = -5;  // leaving; a reach below 0 is none
        n.closingOk = true, n.closing = std::nanf(""), n.reach = HUGE_VALF;
        s.ship = false, s.closingOk = true, s.closing = 10, s.reach = 900; // a solar that fired
        in.objects = {a, b, s, n};
        in.firing = {7};
        in.missiles = {Missile(300, 1, 900)};
        Step(c, in, m);
        CHECK(Find(m, 1) && Find(m, 1)->closingOk && Find(m, 1)->closing == 120 && Find(m, 1)->reach == 600);
        CHECK(Find(m, 2) && Find(m, 2)->closingOk && Find(m, 2)->closing == -35 && Find(m, 2)->reach == 0);
        CHECK(Find(m, 3) && !Find(m, 3)->closingOk && Find(m, 3)->closing == 0 && Find(m, 3)->reach == 0);
        CHECK(Find(m, 7) && Find(m, 7)->closingOk && Find(m, 7)->closing == 10 && Find(m, 7)->reach == 900 && !Find(m, 7)->ship);
        CHECK(Find(m, 300) && !Find(m, 300)->closingOk && Find(m, 300)->reach == 0 && !Find(m, 300)->arrived);
        a.closingOk = false; // unread: no value, whatever the number
        in = Flying(1.016), in.objects = {a};
        Step(c, in, m);
        CHECK(Find(m, 1) && !Find(m, 1)->closingOk && Find(m, 1)->closing == 0 && Find(m, 1)->reach == 600);
    }
    // ---- an arrival: a ship's first frame listed as hostile this flight, once; none on a flight's first frame or the
    // first after a gap, a load, another ship or not flying; a neutral turning hostile and a ship coming into range arrive
    {
        Carry c;
        Model m;
        auto step = [&](double now, std::vector<ObjectRead> objs, uint32_t loads = 0) {
            In in = Flying(now);
            in.objects = std::move(objs), in.loads = loads;
            Step(c, in, m);
        };
        auto arrived = [&](uint32_t id) { const Threat* t = Find(m, id); return t && t->arrived; };
        step(1.000, {Ship(1, 500)});
        CHECK(Find(m, 1) && !arrived(1) && c.arrivals == 0); // the first frame: the baseline
        step(1.016, {Ship(1, 500), Ship(2, 700)});
        CHECK(!arrived(1) && arrived(2) && c.arrivals == 1);
        step(1.032, {Ship(1, 500), Ship(2, 700)});
        CHECK(!arrived(1) && !arrived(2) && c.arrivals == 1); // once
        // a neutral that fires is listed by its deed: not an arrival; turned hostile it arrives
        {
            In in = Flying(1.048);
            in.objects = {Ship(1, 500), Ship(2, 700), Ship(3, 400, false)};
            in.firing = {3};
            Step(c, in, m);
            CHECK(Find(m, 3) && !arrived(3) && c.arrivals == 1);
        }
        step(1.064, {Ship(1, 500), Ship(2, 700), Ship(3, 400)});
        CHECK(arrived(3) && c.arrivals == 2);
        // out of the list's range: not listed; coming into it: an arrival
        step(1.080, {Ship(1, 500), Ship(4, threatrules::kHostileListM + 100)});
        CHECK(!Find(m, 4) && c.arrivals == 2);
        step(1.096, {Ship(1, 500), Ship(4, threatrules::kHostileListM - 100)});
        CHECK(arrived(4) && c.arrivals == 3);
        // a gap: the frame after it is a baseline (no arrival), the one after that compares again
        step(1.096 + threatrules::kGapSec + 0.1, {Ship(1, 500), Ship(5, 600)});
        CHECK(!arrived(1) && !arrived(5) && c.arrivals == 3);
        const double t0 = 1.096 + threatrules::kGapSec + 0.1;
        step(t0 + 0.016, {Ship(1, 500), Ship(5, 600), Ship(6, 650)});
        CHECK(!arrived(5) && arrived(6) && c.arrivals == 4);
        // a load: a baseline again
        step(t0 + 0.032, {Ship(1, 500), Ship(8, 600)}, 1);
        CHECK(!arrived(8) && c.arrivals == 4);
        // another ship of the player's: a baseline
        {
            In in = Flying(t0 + 0.048);
            in.objects = {Ship(1, 500), Ship(9, 600)}, in.loads = 1, in.shipArch = kShip + 1;
            Step(c, in, m);
            CHECK(!arrived(9) && c.arrivals == 4);
        }
        // not flying, then flying: a baseline
        {
            In in = Flying(t0 + 0.064);
            in.flying = false;
            Step(c, in, m);
            in = Flying(t0 + 0.080);
            in.objects = {Ship(10, 600)}, in.loads = 1, in.shipArch = kShip + 1;
            Step(c, in, m);
            CHECK(!arrived(10) && c.arrivals == 4 && !c.hostiles.empty());
        }
    }
    // ---- a ship not listed as hostile for kSeenKeepSec is forgotten: listed again it arrives again (frames kept within
    // kGapSec, so nothing else is compared away)
    {
        Carry c;
        Model m;
        auto step = [&](double now, std::vector<ObjectRead> objs) {
            In in = Flying(now);
            in.objects = std::move(objs);
            Step(c, in, m);
        };
        step(0, {Ship(2, 500)});
        step(0.5, {Ship(1, 500), Ship(2, 500)});
        CHECK(Find(m, 1) && Find(m, 1)->arrived && c.arrivals == 1);
        double t = 0.5;
        for (; t < 0.5 + threatrules::kSeenKeepSec - 1; t += 0.5) // ship 1 away less than the keep time
            step(t + 0.5, {Ship(2, 500)});
        step(t + 0.5, {Ship(1, 500), Ship(2, 500)});
        CHECK(Find(m, 1) && !Find(m, 1)->arrived && c.arrivals == 1);
        const double back = t + 0.5;
        for (t = back; t < back + threatrules::kSeenKeepSec + 1; t += 0.5) // away longer: forgotten
            step(t + 0.5, {Ship(2, 500)});
        step(t + 0.5, {Ship(1, 500), Ship(2, 500)});
        CHECK(Find(m, 1) && Find(m, 1)->arrived && c.arrivals == 2);
        CHECK(Find(m, 2) && !Find(m, 2)->arrived); // seen all along
    }
    // ---- a hit's size per attacker: a frame's hit falls split equally over the reports they are tied to (the frames'
    // before, else the frame's own), each share to the attacker the report lit, no one's for an unpaired one; -1 unknown
    {
        Carry c;
        Model m;
        uint32_t seq = 0;
        // a frame: the reports' owners (0: one with no source seen), the falls (points, -1 unread)
        auto step = [&](double now, std::vector<uint32_t> owners, float shield, float hull,
                        std::vector<ObjectRead> objs = {Ship(1, 500), Ship(2, 600), Ship(3, 700, false)}) {
            In in = Flying(now);
            in.objects = std::move(objs);
            for (uint32_t o : owners)
                ++seq, in.reports.push_back(o ? Report(seq, o) : Report(seq, 0, 0, 0));
            in.reportSeq = seq, in.fallShield = shield, in.fallHull = hull;
            Step(c, in, m);
        };
        auto shield = [&](uint32_t id) { const Threat* t = Find(m, id); return t ? t->hitShield : -99.0f; };
        auto hull = [&](uint32_t id) { const Threat* t = Find(m, id); return t ? t->hitHull : -99.0f; };
        step(1.000, {1}, 30, 0); // the baseline frame: nothing known (its report and fall came before the watch)
        CHECK(shield(1) == -1 && hull(1) == -1 && c.untaken.empty() && c.falls == 0);
        // reports in one frame, their fall the next (the rule): 4 reports, 40 points, 10 each: ship 1 twice, ship 2 once,
        // the sourceless one no one's
        step(1.016, {1, 1, 2, 0}, 0, 0);
        CHECK(shield(1) == 0 && hull(1) == 0 && shield(2) == 0 && Hits(m, 1) == 2 && Hits(m, 2) == 1 && c.untaken.size() == 4);
        step(1.032, {}, 40, 0);
        CHECK(shield(1) == 20 && shield(2) == 10 && hull(1) == 0 && hull(2) == 0 && Hits(m, 1) == 0 && c.untaken.empty());
        CHECK(c.falls == 1 && c.fallPoints == 40 && c.givenPoints == 30); // (the 10 left: the sourceless report's, no one's)
        CHECK(!Find(m, 3)); // a neutral that did nothing is not listed
        // a report and its fall in one frame, none before: the frame's own report takes it
        step(1.048, {2}, 0, 25);
        CHECK(hull(2) == 25 && hull(1) == 0 && shield(2) == 0 && c.falls == 2);
        // an older report and a new one with a fall: the older takes it, the new one the next fall
        step(1.064, {1}, 0, 0);
        step(1.080, {2}, 18, 0);
        CHECK(shield(1) == 18 && shield(2) == 0 && c.untaken.size() == 1);
        step(1.096, {}, 7, 0);
        CHECK(shield(2) == 7 && shield(1) == 0 && c.untaken.empty());
        // a neutral's report: its share lists it (a deed) though it fires no more and is not hostile
        step(1.112, {3}, 0, 0);
        step(1.128, {}, 12, 0);
        CHECK(Find(m, 3) && shield(3) == 12 && Hits(m, 3) == 0);
        // a solar's (a station's guns): its report, then its share; the screen keeps it among the objects while its report
        // is untaken (threat_screen.cpp: Carry::untaken's attackers are owners), and the share lists it
        ObjectRead solar = Ship(40, 900, false);
        solar.ship = false;
        step(1.132, {40}, 0, 0, {Ship(1, 500), Ship(2, 600), solar});
        CHECK(Find(m, 40) && Hits(m, 40) == 1 && c.untaken.size() == 1 && c.untaken[0].id == 40);
        step(1.138, {}, 6, 0, {Ship(1, 500), Ship(2, 600), solar});
        CHECK(Find(m, 40) && shield(40) == 6 && hull(40) == 0 && Hits(m, 40) == 0 && shield(1) == 0);
        // the list between full reads keeps a solar only for the owners it is given: the untaken report's attacker is one
        {
            threatrules::ObjectList l;
            l.valid = true, l.objects = {Ship(1, 500), solar};
            const float me[3] = {};
            auto pos = [](ObjectRead&) { return true; };
            CHECK(threatrules::Objects(l, {}, me, pos).size() == 1);
            CHECK(threatrules::Objects(l, {40}, me, pos).size() == 2);
        }
        // both meters fall in one frame: each split over the same reports
        step(1.144, {1, 2}, 0, 0);
        step(1.160, {}, 10, 30);
        CHECK(shield(1) == 5 && shield(2) == 5 && hull(1) == 15 && hull(2) == 15);
        // a meter unread (no shield): that one -1, the other known
        step(1.176, {1}, -1, 0);
        step(1.192, {}, -1, 9);
        CHECK(shield(1) == -1 && shield(2) == -1 && hull(1) == 9 && hull(2) == 0);
        step(1.208, {}, std::nanf(""), 0); // a value that is no number: unread
        CHECK(shield(1) == -1 && hull(1) == 0);
        // a hit fall with no report to tie to: unknown for every threat; it waits one frame for a missile's report, and a
        // round's report then is not one (it stays for its own fall): counted untied then
        const unsigned untied = c.fallsUntied;
        step(1.224, {}, 14, 0);
        CHECK(shield(1) == -1 && shield(2) == -1 && hull(1) == 0 && c.pending && c.fallsUntied == untied);
        // a report older than the window is no fall's
        step(1.240, {1}, 0, 0);
        CHECK(shield(1) == 0 && !c.pending && c.fallsUntied == untied + 1 && c.fallsLate == 0);
        step(1.240 + threatrules::kFallWindowSec * 0.9, {}, 0, 0);
        CHECK(c.untaken.size() == 1);
        const unsigned stale = c.reportsStale;
        step(1.240 + threatrules::kFallWindowSec + 0.05, {}, 16, 0);
        CHECK(shield(1) == -1 && c.untaken.empty() && c.pending && c.reportsStale == stale + 1);
        // a share whose attacker is gone from the objects: no one's (conservation: given counts only the listed)
        const float given = c.givenPoints;
        const double t1 = 1.240 + threatrules::kFallWindowSec + 0.066;
        step(t1, {2}, 0, 0);
        CHECK(c.fallsUntied == untied + 2 && c.untaken.size() == 1);
        step(t1 + 0.016, {}, 8, 0, {Ship(1, 500)});
        CHECK(!Find(m, 2) && shield(1) == 0 && c.givenPoints == given && c.untaken.empty());
        // a load between the report and the fall: the reports go with the flight (Unprime), the load frame a baseline
        step(t1 + 0.032, {1}, 0, 0);
        {
            In in = Flying(t1 + 0.048);
            in.objects = {Ship(1, 500)}, in.loads = 1, in.reportSeq = seq, in.fallShield = 20, in.fallHull = 0;
            Step(c, in, m);
            CHECK(shield(1) == -1 && hull(1) == -1 && c.untaken.empty());
        }
        // a missile's are always unknown (its hits are its launcher's)
        {
            In in = Flying(t1 + 0.064);
            in.objects = {Ship(1, 500)}, in.loads = 1, in.reportSeq = seq, in.fallShield = 0, in.fallHull = 0;
            in.missiles = {Missile(300, 1, 900)};
            Step(c, in, m);
            CHECK(Find(m, 300) && Find(m, 300)->hitShield == -1 && Find(m, 300)->hitHull == -1 && shield(1) == 0);
        }
    }
    // ---- the tie on the game check's own frames (research\experience\runs\r2attr_2026-11-28, the traces' clock and
    // reports; replayed in r2tie_2026-11-28\r2tie_replay.py): a fall takes the newest report frame before it, the older
    // untaken dropped; a fall with no report takes the next frame's missile report
    {
        Carry c;
        Model m;
        uint32_t seq = 0;
        struct Rep
        {
            uint32_t owner;
            int cls;
        };
        auto step = [&](double now, std::vector<Rep> reps, float shield, float hull) {
            In in = Flying(now);
            in.objects = {Ship(26, 550), Ship(27, 210), Ship(28, 190), Ship(29, 490), Ship(30, 310)};
            for (const Rep& r : reps)
                ++seq, in.reports.push_back(Report(seq, r.owner, r.cls));
            in.reportSeq = seq, in.fallShield = shield, in.fallHull = hull;
            Step(c, in, m);
        };
        auto hull = [&](uint32_t id) { const Threat* t = Find(m, id); return t ? t->hitHull : -99.0f; };
        auto shield = [&](uint32_t id) { const Threat* t = Find(m, id); return t ? t->hitShield : -99.0f; };
        // G004_203038 70382.94-70383.06: ship 30's reports, one with no loss after it (.9731), then ship 29's report and
        // its 29.9 hull fall: R2 split it 14.95 / 14.95; now ship 29's alone, ship 30's stale report dropped
        step(70382.9383, {}, 0, 0);
        step(70382.9434, {{30, 1}}, 0, 0);
        step(70382.9503, {{30, 1}}, 0, 19.6f); // (the fall takes .9434's; this frame's own report waits for the next)
        CHECK(hull(30) == 19.6f && hull(29) == 0 && c.untaken.size() == 1);
        step(70382.9559, {}, 0, 29.9f);
        CHECK(hull(30) == 29.9f && c.untaken.empty());
        step(70382.9731, {{30, 1}}, 0, 0);
        step(70382.9989, {}, 0, 0);
        step(70383.0328, {{29, 1}}, 0, 0);
        const unsigned stale = c.reportsStale;
        step(70383.0544, {}, 0, 29.9f);
        CHECK(hull(29) == 29.9f && hull(30) == 0 && c.untaken.empty() && c.reportsStale == stale + 1);
        // 70383.82-.84: a missile's 2445 hull fall with no report (unknown in its frame), its class-2 report from ship 30
        // the next frame beside ship 29's round's, then that round's 29.9 fall: 2445 to ship 30 (in the report's frame),
        // 29.9 to ship 29 (R2: the 2445 to no one, the 29.9 split 14.95 / 14.95)
        const unsigned late = c.fallsLate, untied = c.fallsUntied;
        step(70383.8138, {}, 0, 0);
        step(70383.8213, {}, 0, 2445);
        CHECK(hull(30) == -1 && hull(29) == -1 && shield(30) == 0 && c.pending);
        step(70383.8303, {{30, 2}, {29, 1}}, 0, 0);
        CHECK(hull(30) == 2445 && hull(29) == 0 && Hits(m, 30) == 1 && Hits(m, 29) == 1 && c.fallsLate == late + 1);
        CHECK(!c.pending && c.untaken.size() == 1 && c.untaken[0].id == 29 && c.fallsUntied == untied);
        step(70383.8352, {}, 0, 29.9f);
        CHECK(hull(29) == 29.9f && hull(30) == 0 && c.untaken.empty());
        // a missile's fall and report in one frame: taken as any (no wait)
        step(70383.9000, {{28, 2}}, 0, 2445);
        CHECK(hull(28) == 2445 && !c.pending);
        // G004_202623 70119.13-.15 (godmode just ended): ship 26's reports from the godmode phase untaken (they predate the
        // trace: these four are a reconstruction that gives R2's recorded 3.03 / 4.55 of the 7.585 fall), then ship 27's
        // and its fall: now all ship 27's
        step(70118.7000, {}, 0, 0); // (the clock went back: a baseline frame)
        step(70118.7500, {{26, 1}, {26, 1}}, 0, 0);
        step(70118.9000, {{27, 1}, {27, 1}}, 0, 0);
        step(70119.1266, {{27, 1}}, 0, 0);
        step(70119.1473, {}, 7.585f, 0);
        CHECK(shield(27) == 7.585f && shield(26) == 0 && c.untaken.empty());
        // the late tie is the next frame's only: a frame later, a missile report finds no fall waiting
        step(70119.2000, {}, 0, 100);
        step(70119.2100, {}, 0, 0);
        CHECK(!c.pending && hull(30) == 0);
        step(70119.2200, {{30, 2}}, 0, 0);
        CHECK(hull(30) == 0 && c.untaken.size() == 1);
        // a fall waiting across a gap: untied, nothing carried (Unprime)
        step(70119.2300, {}, 0, 50); // (the untaken missile report takes it)
        CHECK(hull(30) == 50 && c.untaken.empty());
        step(70119.2400, {}, 0, 50);
        CHECK(c.pending);
        const unsigned untied2 = c.fallsUntied;
        step(70119.2400 + threatrules::kGapSec + 0.1, {{30, 2}}, 0, 0);
        CHECK(!c.pending && c.fallsUntied == untied2 + 1 && hull(30) == -1);
    }
    // ---- "firing at us", hit or not: rounds aimed at / arriving at the player per hostile (or targeting) owner, each
    // arriving one followed to one end (hit by its owner's report as it leaves / near miss seen within the near radius /
    // other); a round's life and its identity (object, owner, a flight that continues); the held flag and the time since
    // the last shot; the missiles homing on us per launcher. The player at the origin at rest, radius 12 (near 37 m)
    {
        Carry c;
        Model m;
        uint32_t seq = 0;
        // a round of `owner` at (x, 0, z) flying +z at 800 m/s: its path passes `x` m from the centre
        const auto round = [](uint32_t id, uint32_t owner, float x, float z) {
            RoundRead r;
            r.key = 0x10000 + id, r.owner = owner, r.pos[0] = x, r.pos[2] = z, r.vel[2] = 800; // (no id: as the game's)
            return r;
        };
        const auto step = [&](double now, std::vector<RoundRead> rounds, std::vector<ReportRead> reports = {},
                              std::vector<ObjectRead> objects = {}) {
            In in = Flying(now);
            in.objects = objects.empty() ? std::vector<ObjectRead>{Ship(1, 500), Ship(2, 700)} : objects;
            in.roundsRead = true, in.rounds = rounds, in.roundsWalked = static_cast<int>(rounds.size()) + 3;
            for (const ReportRead& r : reports)
                seq = std::max(seq, r.seq);
            in.reportSeq = seq, in.reports = reports;
            Step(c, in, m);
        };
        // the path: before, after and beside
        {
            In in = Flying(1);
            float t = 0, miss = 0;
            CHECK(Path(in, round(1, 1, 20, -400), t, miss) && std::fabs(t - 0.5f) < 1e-4f && std::fabs(miss - 20) < 1e-3f);
            CHECK(Path(in, round(1, 1, 20, 40), t, miss) && t < 0 && std::fabs(miss - 20) < 1e-3f); // (past it: the same line)
            CHECK(Toward(0.5f, 20) && !Toward(0.5f, 81) && !Toward(-0.1f, 20) && !Toward(1.6f, 20));
            in.poseOk = false;
            CHECK(!Path(in, round(1, 1, 20, -400), t, miss));
            CHECK(NearRadius(Flying(1)) == 12 + kNearMissM);
        }
        // the first frame: its rounds count as aimed and arriving now, none followed (the baseline), no shot
        step(1.000, {round(1, 1, 20, -400)});
        CHECK(Find(m, 1)->rounds == 1 && Find(m, 1)->roundsNear == 1 && Find(m, 1)->firing && Find(m, 1)->sinceShot == -1 &&
              Find(m, 1)->firingAt && c.fire.followed == 0 && c.fire.aimed == 0);
        // a new round aimed: followed, the owner's shot now; ship 2 fires nothing
        step(1.016, {round(2, 1, 20, -300)});
        CHECK(c.fire.followed == 1 && c.fire.aimed == 1 && Find(m, 1)->sinceShot == 0 && Find(m, 1)->firingAt);
        CHECK(Find(m, 2)->rounds == 0 && !Find(m, 2)->firingAt && Find(m, 2)->sinceShot == -1 && Find(m, 2)->nearMisses == 0);
        // ...and seen flying on past its closest approach, 20 m off (seen so between two reads): a near miss of ship 1, its
        // frame's own
        step(1.032, {round(2, 1, 20, -100)});
        CHECK(Find(m, 1)->nearMisses == 0 && Find(m, 1)->rounds == 1);
        step(1.048, {round(2, 1, 20, 30)});
        CHECK(Find(m, 1)->nearMisses == 1 && Find(m, 1)->rounds == 0 && c.fire.passed == 1 && c.fire.nearMisses == 1 &&
              c.fire.bands[1] == 1);
        step(1.064, {round(2, 1, 20, 50)});
        CHECK(Find(m, 1)->nearMisses == 0 && c.fire.passed == 1); // (once)
        // the hold: no round toward, firingAt stands kFiringHoldSec after the last shot (1.016), then falls
        CHECK(Find(m, 1)->firingAt && !Find(m, 1)->firing && std::fabs(Find(m, 1)->sinceShot - 0.048f) < 1e-3f);
        step(1.016 + kFiringHoldSec + 0.02, {});
        CHECK(!Find(m, 1)->firingAt && Find(m, 1)->sinceShot > kFiringHoldSec);
        // 60 m off: aimed but not near; passed, no near miss (band 25-50 beyond the radius)
        double t0 = 2.2;
        step(t0, {round(3, 2, 60, -200)});
        CHECK(Find(m, 2)->rounds == 1 && Find(m, 2)->roundsNear == 0 && Find(m, 2)->firingAt);
        step(t0 + 0.016, {round(3, 2, 60, 10)});
        CHECK(Find(m, 2)->nearMisses == 0 && c.fire.passed == 2 && c.fire.nearMisses == 1 && c.fire.bands[3] == 1 && c.fire.other == 1);
        // a hit: its owner's gun round report as it leaves the list -> hit, never a near miss (the game names no round:
        // the join is by owner)
        t0 = 2.5;
        step(t0, {round(4, 1, 5, -200)});
        step(t0 + 0.016, {round(4, 1, 5, -10)}, {Report(1, 1)});
        CHECK(Find(m, 1)->hits == 1 && c.fire.hit == 0);
        step(t0 + 0.032, {});
        CHECK(c.fire.hit == 1 && c.fire.nearMisses == 1 && Find(m, 1)->nearMisses == 0);
        // a report a frame after the round left the list: still a hit (kPendingSec); a missile's report (cls 2) is none
        t0 = 2.8;
        step(t0, {round(5, 1, 5, -100)});
        step(t0 + 0.016, {}, {Report(2, 1, 2)});
        CHECK(c.rounds.size() == 1 && c.fire.hit == 1);
        step(t0 + 0.032, {}, {Report(3, 1)});
        CHECK(c.fire.hit == 2 && c.rounds.empty());
        // another owner's report is not this round's: it ends with no report, seen 20.6 m off (beside the ship): a near
        // miss of its own owner, after kPendingSec
        t0 = 3.2;
        step(t0, {round(6, 1, 5, -300)});
        step(t0 + 0.016, {round(6, 1, 5, -20)});
        step(t0 + 0.032, {}, {Report(4, 2)});
        CHECK(c.fire.nearMisses == 1 && Find(m, 1)->nearMisses == 0);
        step(t0 + 0.032 + kPendingSec + 0.01, {});
        CHECK(c.fire.nearMisses == 2 && Find(m, 1)->nearMisses == 1 && c.fire.hit == 2 && c.fire.passed == 2 && c.rounds.empty());
        // ...and one that leaves 600 m short: neither
        step(t0 + 0.4, {round(7, 1, 5, -600)});
        step(t0 + 0.42, {});
        step(t0 + 0.42 + kPendingSec + 0.01, {});
        CHECK(c.fire.other == 2 && c.fire.nearMisses == 2);
        // a friendly's round aimed at us (its target past us): `firing` and its listing as before, none of the new facts
        t0 = 4.0;
        const std::vector<ObjectRead> withNeutral = {Ship(1, 500), Ship(8, 600, false)};
        step(t0, {round(8, 8, 10, -200)}, {}, withNeutral);
        CHECK(Find(m, 8) && Find(m, 8)->firing && Find(m, 8)->rounds == 0 && !Find(m, 8)->firingAt && c.fire.friendly == 1);
        step(t0 + 0.016, {round(8, 8, 10, 20)}, {}, withNeutral);
        CHECK(!Find(m, 8) && c.fire.nearMisses == 2 && c.fire.followed == 6);
        // ...but a neutral that targets us counts; its near miss with the neutral no longer listed: unlisted
        t0 = 4.3;
        std::vector<ObjectRead> targeting = {Ship(1, 500), Ship(9, 600, false)};
        targeting[1].targets = true;
        step(t0, {round(9, 9, 10, -200)}, {}, targeting);
        CHECK(Find(m, 9) && Find(m, 9)->rounds == 1 && Find(m, 9)->firingAt && c.fire.followed == 7);
        step(t0 + 0.016, {round(9, 9, 10, 20)}, {}, {Ship(1, 500)});
        CHECK(!Find(m, 9) && c.fire.unlisted == 1 && c.fire.nearMisses == 3);
        // the player's own rounds and rounds of no owner are nobody's
        t0 = 4.5;
        step(t0 + 0.032, {round(10, kPlayer, 5, -200), round(11, 0, 5, -200)});
        CHECK(Find(m, 1)->rounds == 0 && c.rounds.empty());
        // the missiles homing on us, per launcher
        {
            In in = Flying(t0 + 0.048);
            in.objects = {Ship(1, 500), Ship(2, 700)}, in.reportSeq = seq, in.roundsRead = true;
            in.missiles = {Missile(300, 1, 900), Missile(301, 1, 800), Missile(302, 2, 700)};
            Step(c, in, m);
            CHECK(Find(m, 1)->missiles == 2 && Find(m, 2)->missiles == 1 && Find(m, 300)->missiles == 0);
        }
        // a gap: the followed rounds and the shooters go, the counts stay; no pose or no read: nothing aged or counted
        step(t0 + 0.1, {round(12, 1, 5, -300)});
        CHECK(c.rounds.size() == 1);
        const unsigned followed = c.fire.followed, other = c.fire.other;
        step(t0 + 0.1 + kGapSec + 0.5, {});
        CHECK(c.rounds.empty() && c.shooters.empty() && c.shotReports.empty() && c.fire.followed == followed &&
              c.fire.other == other && Find(m, 1)->sinceShot == -1);
        {
            In in = Flying(t0 + 2);
            in.objects = {Ship(1, 500)}, in.reportSeq = seq, in.roundsRead = true, in.rounds = {round(13, 1, 5, -300)};
            in.poseOk = false;
            Step(c, in, m);
            CHECK(Find(m, 1)->rounds == 0 && !Find(m, 1)->firing);
        }
        // a round's life: one that dies before its closest approach is aimed (the flag, the shot) but does not arrive
        // (400 m to go at 800 m/s with 0.3 s of life left); with 1 s it arrives; one with none read does (shown, not hidden)
        t0 = 7.0;
        RoundRead shortLife = round(20, 1, 5, -400), longLife = round(21, 2, 5, -400);
        shortLife.left = 0.3f, longLife.left = 1.0f;
        step(t0, {shortLife, longLife});
        step(t0 + 0.016, {shortLife, longLife});
        CHECK(Find(m, 1)->rounds == 0 && Find(m, 1)->firingAt && Find(m, 1)->sinceShot < 0.02f && Find(m, 2)->rounds == 1);
        CHECK(Arrives(0.5f, 1.0f) && !Arrives(0.5f, 0.3f) && !Arrives(0.5f, 0) && Arrives(1, -1));
        // the same game object read again off its flight's line: a new round in its place (counted), the old one ends missing
        step(7.2, {}), step(7.35, {}); // (the rounds above end first)
        CHECK(c.rounds.empty());
        t0 = 7.5;
        RoundRead reused = round(22, 1, 5, -300);
        step(t0, {reused});
        step(t0 + 0.016, {reused});
        const unsigned breaks = c.fire.breaks, other2 = c.fire.other, followed2 = c.fire.followed;
        reused.pos[0] = 300; // (300 m off the line it flew: another round)
        step(t0 + 0.032, {reused});
        CHECK(c.fire.breaks == breaks + 1 && c.fire.followed == followed2);
        step(t0 + 0.032 + kPendingSec + 0.01, {reused});
        CHECK(c.fire.other == other2 + 1);
        // a pause: the round stands where it was (no clock is asked of the game): the same round
        t0 = 8.2;
        step(t0, {round(23, 1, 5, -300)});
        step(t0 + 0.2, {round(23, 1, 5, -300)});
        CHECK(c.fire.breaks == breaks + 1);
        CHECK(c.fire.mostWalked >= 4 && c.fire.frames > 0 && c.fire.noLife > 0);
        // the step's closest point
        {
            const float a[3] = {20, 0, -100}, b[3] = {20, 0, 30}, e[3] = {0, 0, -50}, f[3] = {0, 0, -40};
            CHECK(std::fabs(StepDist(a, b) - 20) < 1e-3f && std::fabs(StepDist(e, f) - 40) < 1e-3f && std::fabs(StepDist(e, e) - 50) < 1e-3f);
        }
    }
    // ---- every shot at the player in the model: one number from its first frame to its last, a solar's as a ship's, what it
    // is, what will come of it, how it ended; a mine out of its reach is none
    {
        Carry c;
        Model m;
        ObjectRead guns = Ship(7, 900);
        guns.ship = false, guns.reach = 1200;
        const auto step = [&](double now, std::vector<RoundRead> rounds, std::vector<MissileRead> loose = {}, std::vector<ReportRead> reports = {}) {
            In in = Flying(now);
            in.objects = {guns, Ship(1, 500)}, in.roundsRead = true, in.rounds = std::move(rounds), in.loose = std::move(loose);
            for (const ReportRead& r : reports)
                in.reportSeq = std::max(c.reportSeq, r.seq);
            in.reportSeq = std::max(in.reportSeq, c.reportSeq), in.reports = reports;
            Step(c, in, m);
        };
        const auto round = [](uint32_t key, uint32_t owner, float x, float z, float left) {
            RoundRead r;
            r.key = key, r.owner = owner, r.pos[0] = x, r.pos[2] = z, r.vel[2] = 1000, r.left = left;
            r.what.arch = 55, r.what.kind = threatmodel::GunRound, r.what.hull = 20;
            return r;
        };
        const auto shot = [&](uint32_t owner) -> const threatmodel::Shot* {
            for (const threatmodel::Shot& s : m.shots)
                if (s.owner == owner)
                    return &s;
            return nullptr;
        };
        MissileRead mine;
        mine.id = 40, mine.owner = 1, mine.pos[0] = 90, mine.dist = 90, mine.left = 9, mine.what.kind = threatmodel::MineShot, mine.what.seekDist = 50;
        step(1.00, {});
        step(1.01, {round(1, 7, 5, -400, 0.8f), round(2, 1, 5, -700, 0.3f)}, {mine});
        CHECK(m.shots.size() == 2 && shot(7) && shot(1));
        const uint32_t serial = shot(7) ? shot(7)->serial : 0;
        CHECK(serial && shot(7)->kind == threatmodel::GunRound && shot(7)->arch == 55 && shot(7)->hull == 20 && shot(7)->forecast == threatmodel::WillArrive);
        CHECK(shot(7)->end == threatmodel::InFlight && std::fabs(shot(7)->tti - 0.4f) < 1e-3f && std::fabs(shot(7)->miss - 5) < 1e-3f);
        CHECK(shot(1)->forecast == threatmodel::WillFallShort && shot(1)->serial != serial);
        mine.pos[0] = mine.dist = 45; // (within its reach)
        step(1.31, {round(1, 7, 5, -100, 0.5f), round(2, 1, 5, -400, 0)}, {mine});
        CHECK(m.shots.size() == 3 && shot(7)->serial == serial && std::fabs(shot(7)->age - 0.3f) < 1e-3f && std::fabs(shot(7)->firstDist - 400.03f) < 0.1f);
        step(1.39, {round(1, 7, 5, -20, 0.42f)}, {mine});
        step(1.41, {}, {mine}, {Report(1, 7)});
        CHECK(shot(7) && shot(7)->end == threatmodel::HitMe && shot(7)->serial == serial);
        step(1.39 + kPendingSec + 0.03, {}, {mine});
        bool died = false, lies = false;
        for (const threatmodel::Shot& s : m.shots)
            died = died || (s.kind == threatmodel::GunRound && s.owner == 1 && s.end == threatmodel::DiedShort),
            lies = lies || (s.kind == threatmodel::MineShot && s.id == 40 && s.end == threatmodel::InFlight);
        CHECK(died && lies);
        step(1.41 + kEndedKeepSec + 0.2, {}, {mine}); // (an ended one is let go)
        CHECK(m.shots.size() == 1);
        // its number on another one (more life left than it had): a shot of its own, the first one gone
        const uint32_t first = shot(1) ? shot(1)->serial : 0;
        mine.left = 20;
        step(3.00, {}, {mine});
        unsigned here = 0, gone = 0;
        for (const threatmodel::Shot& s : m.shots)
            here += s.id == 40 && s.serial != first && s.end == threatmodel::InFlight, gone += s.serial == first && s.end == threatmodel::EndUnsaid;
        CHECK(m.shots.size() == 2 && here == 1 && gone == 1);
        // a munition that could not be read: no kind, never a gun's round
        RoundRead blank = round(3, 7, 5, -400, 0.8f);
        blank.what = Munition();
        step(3.01, {blank}, {mine});
        CHECK(shot(7) && shot(7)->kind == threatmodel::KindUnread && !shot(7)->arch && shot(7)->hull == 0);
        // gone, and the same game object back in its place: the gun's next round
        const uint32_t gun = shot(7) ? shot(7)->serial : 0;
        step(3.03, {}, {mine});
        step(3.05, {round(3, 7, 5, -400, 0.8f)}, {mine});
        unsigned next = 0;
        for (const threatmodel::Shot& s : m.shots)
            next += s.owner == 7 && s.serial != gun && s.end == threatmodel::InFlight;
        CHECK(next == 1);
        // another system: nothing is carried over
        In in = Flying(3.07);
        in.system = 9, in.objects = {guns, Ship(1, 500)}, in.reportSeq = c.reportSeq;
        Step(c, in, m);
        CHECK(m.shots.empty() && c.rounds.empty() && c.guided.empty() && c.system == 9);
    }
    // ---- a threat that is none any more: why, at its last place, for kGoneKeepSec; back again: none of them
    {
        Carry c;
        Model m;
        const auto step = [&](double now, std::vector<ObjectRead> objects) {
            In in = Flying(now);
            in.objects = std::move(objects);
            Step(c, in, m);
        };
        const auto why = [&](uint32_t id) {
            for (const threatmodel::Gone& g : m.gone)
                if (g.last.id == id)
                    return g.why;
            return -1;
        };
        ObjectRead dock = Ship(5, 500);
        dock.leaving = true;
        step(1.00, {Ship(1, 500), Ship(2, 500), Ship(3, 500), Ship(4, kHostileListM - 100), dock, Ship(6, 500)});
        CHECK(m.gone.empty());
        ObjectRead dead = Ship(1, 500, false);
        dead.dead = true;
        step(1.02, {dead, Ship(2, 500, false), Ship(4, kHostileListM + 100), Ship(6, 500)});
        CHECK(m.gone.size() == 5 && why(1) == threatmodel::GoneDestroyed && why(2) == threatmodel::GoneCalm && why(3) == threatmodel::GoneUnsaid &&
              why(4) == threatmodel::GoneFar && why(5) == threatmodel::GoneDocked && why(6) == -1);
        step(1.04, {Ship(2, 480)});
        CHECK(why(2) == -1 && why(1) == threatmodel::GoneDestroyed && why(6) == threatmodel::GoneUnsaid);
        step(1.04 + 0.4, {Ship(2, 480)}), step(1.04 + 0.8, {Ship(2, 480)}), step(1.04 + 1.2, {Ship(2, 480)}), step(1.04 + kGoneKeepSec + 0.05, {Ship(2, 480)});
        CHECK(m.gone.empty());
    }
    // ---- the HUD model's: places and velocities in the own ship's frame, against its own velocity
    {
        Model t;
        t.flying = true;
        // (the ship looks along the world's +x: its back is -x, its right +z, its up +y)
        const float rot[9] = {0, 0, -1, 0, 1, 0, 1, 0, 0};
        std::copy(rot, rot + 9, t.shipRot), t.shipPos[0] = 100, t.shipVel[0] = 80;
        Threat th;
        th.id = 3, th.ship = th.hostile = th.poseOk = th.velOk = true, th.arch = 9, th.pos[0] = 400, th.pos[1] = 20, th.pos[2] = 50, th.vel[0] = 30;
        const float facing[9] = {0, 0, 1, 0, 1, 0, -1, 0, 0}; // (it looks along -x: at us)
        std::copy(facing, facing + 9, th.rot);
        t.threats.push_back(th);
        threatmodel::Shot s;
        s.serial = 6, s.velOk = true, s.pos[0] = 200, s.vel[0] = -600, s.tti = 99;
        t.shots.push_back(s);
        t.gone.push_back({th, threatmodel::GoneFar, 0.5f});
        h2::Model out;
        h2threatsfill::Fill(t, out);
        CHECK(out.threats.bodies.empty()); // (no flight frame: nothing)
        out.given.scene = h2::kSceneFlight;
        h2threatsfill::Fill(t, out);
        CHECK(out.threats.bodies.size() == 2 && out.threats.shots.size() == 1);
        const h2::ThreatBody& b = out.threats.bodies[0];
        CHECK(b.pos.x.v == 50 && b.pos.y.v == 20 && b.pos.z.v == 300 && b.vel.z.v == -50 && b.vel.x.v == 0 && b.nose.z.v == -1 && b.up.y.v == 1);
        CHECK(b.gone.IsNone() && b.radius.IsUnknown() && b.shield.IsUnknown() && out.threats.bodies[1].gone.v == h2::kGoneFar);
        const h2::ThreatShot& o = out.threats.shots[0];
        CHECK(o.pos.z.v == 100 && o.vel.z.v == -680 && o.speed.v == 600 && o.id.IsNone() && o.tti.IsNone() && o.miss.IsNone() && o.left.IsUnknown());
        CHECK(o.arch.IsUnknown() && o.kind.IsUnknown() && o.hull.IsUnknown() && o.energy.IsUnknown() && o.blast.IsUnknown()); // (its munition unread)
    }
}
