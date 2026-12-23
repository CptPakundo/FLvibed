// The player ship's flight performance from the game's own data and state (Common.dll CShip / PhySys / CEEngine), and
// the game's motion law in closed form, for deterministic planning (fast dock, approaches, goto): what speed, which
// thrust (engine, afterburner, cruise, reverse), when to brake - computed before moving instead of guessed or learned.
// Freelancer's linear motion: m dv/dt = F - d v (force F and linear drag d per thrust type and throttle,
// CShip::collect_force_components; mass PhySys::GetMass): top speed F / d, v(t) = vTop + (v0 - vTop) e^(-t d / m).
// Verified 18 Oct 2026: top speeds = the measured 80 (engine) / 200 (afterburner) m/s of the Starflier.
// One instance for the whole logic (core\game).
#pragma once
#include "common.h"

#include <string>

namespace flight
{
// One way of thrusting: its force and drag (the game's numbers), and the closed-form motion it gives.
struct Thrust
{
    float force = 0; // N (signed: reverse is negative)
    float drag = 0;  // linear drag coefficient (N per m/s)
    float mass = 1;  // kg
    bool ok() const { return drag > 0 && mass > 0; }
    float top() const { return force / drag; }       // the speed it settles at (m/s)
    float tau() const { return mass / drag; }        // time constant (s)
    float SpeedAfter(float v0, float t) const;       // speed after t seconds from v0
    float DistanceAfter(float v0, float t) const;    // distance covered in t seconds from v0
    float TimeToSpeed(float v0, float v1) const;     // seconds from v0 to v1 (-1 if never: beyond the top speed)
    float DistanceToSpeed(float v0, float v1) const; // distance covered from v0 until v1 (-1 if never)
};

// The player ship's model now: every thrust type the game has for it, and the cruise engine's state.
struct Model
{
    bool ok = false;
    float mass = 0;
    Thrust engine;                 // engine, full throttle (ThrustEquipType Normal)
    Thrust reverse;                // engine, full reverse (throttle -1)
    Thrust burner;                 // engine + afterburner (Thruster); force 0 if the ship has none
    Thrust cruise;                 // cruise engine (Cruise)
    float cruiseChargeTime = 0;    // CEEngine::GetCruiseChargeTime (s)
    float cruiseChargeElapsed = 0; // CEEngine::GetCruiseChargeTimeElapsed (s), while charging
    bool cruiseEngaged = false;    // CEEngine::IsCruiseEngaged (true from the request: charging or cruising)
    bool hasBurner = false;
    // Cruise in flight (verified 18 Oct 2026, Starflier): during the charge the ship holds the engine's top speed;
    // then the speed rises linearly at cruiseAccel (EngineEquipConsts CRUISING_SPEED / CRUISE_ACCEL_TIME = 60 m/s^2)
    // to cruiseSpeed (CRUISING_SPEED, 300); leaving cruise follows the force law (engine or reverse) again.
    float cruiseSpeed = 0, cruiseAccel = 0;
    // Turning: the top turn rate (rad/s) = steering torque / angular drag at full input (CShip::collect_angular_force_
    // components), the slower of pitch and yaw (Starflier 25000 / 15000 = 1.667 rad/s; measured 91-94 deg/s).
    float turnRate = 0;
    float TurnTime(float angle) const { return turnRate > 0 ? angle / turnRate : 0; }
    // How far it banks in a turn (rad; the ship file's max_bank_angle, CShip::get_max_bank_angle; 0: not at all), and the time
    // its roll takes to build up (s): its moment of inertia over its angular drag about its length (0 unread)
    float bankMost = 0, bankEase = 0;
};
bool ReadModel(Model& m);
// The same model of any ship (a CShip*, Common.dll's exported class checked; an NPC's: the dock queue's holders, GitHub
// 96): its forces, mass, engine and turn rate from its own object.
bool ReadModelOf(void* cship, Model& m);

// A straight run of `distance` metres from speed v0, arriving at vArrive, the fastest way the ship can: afterburner
// then full reverse, or (if it gains) cruise - charge, ramp, cruise, out and reverse. Simulated with the game's
// laws above (deterministic), before moving. `chargeDone`: seconds of cruise charge already elapsed. `turnAngle`
// (radians): the nose's angle off the way first - the turn (at the top turn rate) comes first in both runs, and the
// cruise charge runs during it (a player engages cruise while turning).
struct RunPlan
{
    float burnerTime = -1; // seconds by afterburner (engine if none) + braking
    float cruiseTime = -1; // seconds by cruise (-1: no cruise engine)
    bool cruise = false;   // the cruise run is the faster one
    float time() const { return cruise ? cruiseTime : burnerTime; }
};
// `coarse`: 50 ms steps instead of 5 ms (route planning evaluates many legs; ~0.05 s less exact).
RunPlan PlanRun(const Model& m, float v0, float distance, float vArrive, float chargeDone = 0, float turnAngle = 0,
                bool coarse = false);
// The same straight run in closed form (no simulation: for planners that evaluate many legs): the faster of the
// afterburner run (the force law's distance x(t) = top t + (v0 - top) tau (1 - e^(-t/tau)), solved for t) and the
// cruise run (charge at the engine's top speed, linear ramp, cruise), each plus a full-reverse stop when `stop`.
// From rest it matches PlanRun within ~0.1 s.
float QuickRunTime(const Model& m, float v0, float distance, bool stop);
// A run under way, as the ship flies it now (the game's goto / dock: the engine, cruise when the game engaged it): with
// cruise engaged the charge's rest (cruiseChargeElapsed), the ramp and cruise; else the engine's force law from v0 (the
// speed toward the point). `stop`: plus the stop at the end (as QuickRunTime). `cruiseOff` > 0: cruise ends that far
// before the point and the engine's law flies the rest (the game's dock maneuver: hudinfo::kDockCruiseOff). Seconds;
// -1 without a model. `exitDip`: leaving cruise the speed falls to ~20 m/s (a lane ring's / gate's dock: the face at
// 10 m/s follows the goto at once); false: the drag law down to the engine's speed (a move follows: a berth, the far
// side of a lane ring).
float TimeToReach(const Model& m, float v0, float distance, bool stop, float cruiseOff = 0, bool exitDip = true);

// The dock maneuver's final approach (Common.dll DockBehavior, Freelancer-Decomp common_dockbehavior.cpp
// BuildFinalApproachSpline; docs\FREELANCER_RE.md "The dock maneuver's path"): a Catmull-Rom segment P0..P3 from the
// ship (P1) into the dock point (P2), P0 = P1 + the ship's back axis x 0.5 span, P3 = P2 + the way x 2.5 span.
// DockSpline builds it as the game does; SplinePoint is ICRSplineSegment::calculate_spline_vector; SplineLeft the
// segment's length from its point nearest `me` to P2 (pure: tests\flight_test.cpp).
void DockSpline(const float from[3], const float back[3], const float dest[3], const float way[3], float out[4][3]);
void SplinePoint(const float p[4][3], float t, float out[3]);
float SplineLeft(const float p[4][3], const float me[3]);
// Distance needed to slow from v to vArrive at full reverse (leaving cruise first if cruising: the same law).
float BrakeDistance(const Model& m, float v, float vArrive);

// Debug: `perf` - the model and the cruise constants, for research and checks.
std::string Describe();

// Flight recorder (verification of plans against real flight): while on, one CSV line per frame - time
// (QueryPerformanceCounter), position, velocity, speed, the autopilot op, lane state (entry / exit ring), cruise - to
// <EXE>\<file>. RecordFrame is called once per frame by the module that owns the frame (controller); debug `rec start
// [file] | stop | status` (RecordCommand).
void RecordFrame();
std::string RecordCommand(const std::string& rest);
} // namespace flight
