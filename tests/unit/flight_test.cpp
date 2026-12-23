// core\game\flight.cpp's closed forms over a synthetic flight model (a Starflier-like ship: engine 80 m/s, afterburner
// 200 m/s, cruise 300 m/s after a 5 s charge at 60 m/s^2): the force law's Thrust methods, BrakeDistance, and
// QuickRunTime against the simulated PlanRun (the header: from rest they agree within ~0.1 s).
#include "test.h"

#include "game/flight.h"

void Test_flight()
{
    flight::Model m;
    m.ok = true;
    m.mass = 100;
    m.engine = {8000, 100, 100};   // top 80 m/s, tau 1 s
    m.reverse = {-8000, 100, 100}; // full reverse
    m.burner = {20000, 100, 100};  // top 200 m/s
    m.hasBurner = true;
    m.cruiseChargeTime = 5;
    m.cruiseSpeed = 300;
    m.cruiseAccel = 60;
    m.turnRate = 1.6f;

    // the force law: v(t) = top + (v0 - top) e^(-t / tau)
    CHECK_NEAR(m.engine.top(), 80, 1e-4);
    CHECK_NEAR(m.engine.tau(), 1, 1e-4);
    CHECK_NEAR(m.engine.SpeedAfter(0, 1), 80 * (1 - std::exp(-1.0)), 1e-3);
    CHECK_NEAR(m.engine.SpeedAfter(0, 100), 80, 1e-3);
    CHECK_NEAR(m.engine.DistanceAfter(0, 100), 80 * 100 - 80, 0.5); // x(t) = top t + (v0 - top) tau (1 - e^(-t/tau))
    CHECK_NEAR(m.engine.TimeToSpeed(0, 40), std::log(2.0), 1e-3);
    CHECK(m.engine.TimeToSpeed(0, 100) < 0); // never: beyond the top speed
    CHECK_NEAR(m.burner.TimeToSpeed(0, 100), std::log(2.0), 1e-3);
    // braking from 200 m/s to rest at full reverse, and no braking when already slower
    const float brake = flight::BrakeDistance(m, 200, 0);
    CHECK(brake > 0 && brake < 300);
    CHECK_NEAR(m.reverse.DistanceToSpeed(200, 0), brake, 1e-3);
    CHECK(flight::BrakeDistance(m, 50, 80) == 0);
    CHECK(flight::BrakeDistance(m, 200, 0) > flight::BrakeDistance(m, 100, 0));

    // QuickRunTime vs PlanRun from rest, stopping at the end
    for (const float d : {300.0f, 2000.0f, 20000.0f})
    {
        const float quick = flight::QuickRunTime(m, 0, d, true);
        const flight::RunPlan plan = flight::PlanRun(m, 0, d, 0);
        if (std::fabs(quick - plan.time()) > 0.3f)
            fprintf(stderr, "  d = %g: QuickRunTime %.3f s, PlanRun %.3f s (cruise %d)\n", d, quick, plan.time(),
                    plan.cruise);
        CHECK_NEAR(quick, plan.time(), 0.3);
    }
    // a long run goes by cruise: charge (5 s at 80 m/s), ramp 80 -> 300 (3.67 s), the rest at 300
    const float longRun = flight::QuickRunTime(m, 0, 20000, false);
    CHECK(longRun > 65 && longRun < 75);
    CHECK(flight::PlanRun(m, 0, 20000, 0).cruise);
    // a short run is faster on the afterburner
    CHECK(!flight::PlanRun(m, 0, 300, 0).cruise);
    CHECK(flight::QuickRunTime(m, 0, 0, true) == 0);
    flight::Model off;
    CHECK(flight::QuickRunTime(off, 0, 1000, true) == 0);
    CHECK(flight::PlanRun(off, 0, 1000, 0).time() < 0);
    // the turn first, the charge during it
    CHECK_NEAR(flight::PlanRun(m, 0, 2000, 0, 0, 1.6f).time(), flight::PlanRun(m, 0, 2000, 0).time() + 1, 0.6);

    // Every ship the install sells, not only the Starflier (audit 171_bundle6 idea 6): HDE 0.7.1's fighters and freighters
    // span mass 50 .. 1000 (shiparch.ini; ge_lifter the heaviest) and ship linear_drag 1 .. 184 beside the engines'
    // 48000 N / 599 (engine_equip.ini: 80 m/s with drag 1), so tau = mass / drag runs 0.08 .. 1.7 s. Over that range
    // the closed form keeps agreeing with the simulation, braking grows with mass, and a longer run never takes less.
    for (const float mass : {50.0f, 150.0f, 400.0f, 1000.0f})
        for (const float shipDrag : {1.0f, 184.0f})
        {
            flight::Model s = m;
            const float drag = 599 + shipDrag;
            s.mass = mass;
            s.engine = {48000, drag, mass};
            s.reverse = {-48000, drag, mass};
            s.burner = {48000 + 72000, drag, mass}; // an afterburner of 72000 N: 200 m/s at drag 600
            float prev = 0;
            for (const float d : {300.0f, 2000.0f, 8000.0f, 20000.0f})
            {
                const float quick = flight::QuickRunTime(s, 0, d, true);
                const flight::RunPlan plan = flight::PlanRun(s, 0, d, 0);
                if (std::fabs(quick - plan.time()) > 0.3f)
                    fprintf(stderr, "  mass %g drag %g d %g: QuickRunTime %.3f s, PlanRun %.3f s\n", mass, drag, d, quick,
                            plan.time());
                CHECK_NEAR(quick, plan.time(), 0.3);
                CHECK(plan.time() > prev);
                prev = plan.time();
            }
            CHECK_NEAR(flight::BrakeDistance(s, 200, 0), s.reverse.DistanceToSpeed(200, 0), 1e-2);
            if (mass > 50)
            {
                flight::Model light = s;
                light.mass = 50;
                light.reverse.mass = 50;
                CHECK(flight::BrakeDistance(s, 200, 0) > flight::BrakeDistance(light, 200, 0));
            }
        }
    // TimeToReach: the run as the ship flies it now. Cruise not engaged: the engine's law (+ the stop)
    CHECK(flight::TimeToReach(off, 0, 1000, true) < 0);
    CHECK(flight::TimeToReach(m, 80, 0, true) == 0);
    const float engineRun = flight::TimeToReach(m, 80, 8000, false);
    CHECK_NEAR(engineRun, 100, 0.01); // at the engine's top speed already: d / 80
    CHECK(flight::TimeToReach(m, 80, 8000, true) > engineRun);
    // charging: the charge's rest; 2 s elapsed of 5 = 2 s sooner than from the charge's start
    flight::Model c = m;
    c.cruiseEngaged = true;
    c.cruiseChargeElapsed = 0;
    const float fromCharge = flight::TimeToReach(c, 80, 20000, false);
    c.cruiseChargeElapsed = 2;
    CHECK_NEAR(flight::TimeToReach(c, 80, 20000, false), fromCharge - 2 + 2 * 80 / 300.0f, 0.05);
    // from the charge's start it is the closed-form cruise run QuickRunTime takes (no burner run is faster at 20 km)
    CHECK_NEAR(fromCharge, flight::QuickRunTime(m, 80, 20000, false), 0.01);
    // cruising at the cruise speed: no charge, d / 300
    CHECK_NEAR(flight::TimeToReach(c, 300, 3000, false), 10, 0.01);
    // after cruise, slower than cruise but above the engine's top: the engine's drag law, between d / 300 and d / 80
    const float coasting = flight::TimeToReach(m, 300, 3000, false);
    CHECK(coasting > 10 && coasting < 3000 / 80.0f);
    // the dock maneuver leaves cruise 915 m before its point: cruise to there, the engine's law for the rest
    const float docking = flight::TimeToReach(c, 300, 3000, false, 915);
    // (leaving cruise: ~0.7 s and 85 m down to ~20 m/s, then the engine's law from there)
    CHECK_NEAR(docking, 2085 / 300.0f + 0.7f + flight::TimeToReach(m, 20, 830, false), 0.01);
    CHECK(docking > 3000 / 300.0f + 5); // ~11 s at 80 m/s instead of ~3 s at 300
    // inside that distance (the maneuver has left cruise), cruise flag or not: the rest of the fall, then the engine
    CHECK_NEAR(flight::TimeToReach(c, 300, 800, false, 915), flight::TimeToReach(m, 300, 800, false, 915), 0.01);
    CHECK_NEAR(flight::TimeToReach(m, 300, 800, false, 915), 0.7f + flight::TimeToReach(m, 20, 715, false), 0.01);
    // half way down (160 m/s) half the fall is left; at the engine's speed none (the engine's law)
    CHECK_NEAR(flight::TimeToReach(m, 160, 800, false, 915), 0.35f + flight::TimeToReach(m, 20, 757.5f, false), 0.01);
    CHECK_NEAR(flight::TimeToReach(m, 80, 800, false, 915), 10, 0.01);
    // the coast without a dock (a goto) is unchanged
    CHECK(flight::TimeToReach(m, 300, 800, false) < flight::TimeToReach(m, 300, 800, false, 915));

    // the dock's final spline: lined up, its length is the straight distance; across the way, longer; from its middle,
    // about the rest
    const float from[3] = {0, 0, 0}, back[3] = {0, 0, 1}, dest[3] = {0, 0, -1000}, ahead[3] = {0, 0, -1}, side[3] = {1, 0, 0};
    float sp[4][3];
    flight::DockSpline(from, back, dest, ahead, sp);
    CHECK_NEAR(flight::SplineLeft(sp, from), 1000, 1);
    float mid[3];
    flight::SplinePoint(sp, 0.5f, mid);
    CHECK_NEAR(flight::SplineLeft(sp, mid), 1000 + mid[2], 1); // (lined up: what is left of the line)
    CHECK_NEAR(flight::SplineLeft(sp, dest), 0, 1);
    float p1[3];
    flight::SplinePoint(sp, 0, p1);
    CHECK_NEAR(p1[2], 0, 1e-3);
    flight::DockSpline(from, back, dest, side, sp);
    CHECK(flight::SplineLeft(sp, from) > 1050);
}
