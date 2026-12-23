// The player ship's flight model from game data: closed-form motion, brake distances, run plans, flight recording.
#include "game/flight.h"

#include "fldll.h"
#include "flexe.h"
#include "game/space.h"

#include <cmath>
#include <sstream>

namespace flight
{
// ------------------------------------------------------------------ closed-form motion (m dv/dt = F - d v)
float Thrust::SpeedAfter(float v0, float t) const
{
    if (!ok())
        return v0;
    return top() + (v0 - top()) * std::exp(-t / tau());
}

float Thrust::DistanceAfter(float v0, float t) const
{
    if (!ok())
        return v0 * t;
    return top() * t + (v0 - top()) * tau() * (1.0f - std::exp(-t / tau()));
}

float Thrust::TimeToSpeed(float v0, float v1) const
{
    if (!ok())
        return -1;
    const float a = v0 - top(), b = v1 - top();
    // v approaches the top speed from v0's side and never crosses it: v1 must lie between v0 and the top speed.
    if (a == 0 || b == 0 || (a > 0) != (b > 0) || std::fabs(b) > std::fabs(a))
        return std::fabs(a - b) < 1e-3f ? 0.0f : -1.0f;
    return tau() * std::log(a / b);
}

float Thrust::DistanceToSpeed(float v0, float v1) const
{
    const float t = TimeToSpeed(v0, v1);
    return t < 0 ? -1.0f : DistanceAfter(v0, t);
}

// ------------------------------------------------------------------ the game's numbers
enum ThrustType
{
    kNormal = 1,
    kThruster = 2,
    kCruise = 4,
};
constexpr int kEquipEngine = 1 << 17;   // EquipmentClass Engine
constexpr int kEquipThruster = 1 << 10; // EquipmentClass Thruster
constexpr uintptr_t kEqObjEquipManager = 0xE4;

struct Api
{
    void(__thiscall* forces)(const void* ship, float throttle, int type, float* force, float* drag) = nullptr;
    float(__cdecl* mass)(const void* obj) = nullptr;
    void*(__thiscall* equipFirst)(void* mgr, u32 cls) = nullptr;
    float(__thiscall* chargeTime)(const void* engine) = nullptr;
    float(__thiscall* chargeElapsed)(const void* engine) = nullptr;
    bool(__thiscall* cruiseEngaged)(const void* engine) = nullptr;
    // axis 0 / 1 / 2 (the archetype's angular drag vector component), input -1..1
    void(__thiscall* angForces)(const void* ship, u32 axis, float input, float* torque, float* drag) = nullptr;
    float(__thiscall* bankMost)(const void* ship) = nullptr;
    float*(__thiscall* inertia)(const void* obj, float* out) = nullptr; // (a Vector by value: its hidden pointer)
    bool ok = false;
};

static const Api& GetApi()
{
    static Api a;
    static bool done = false;
    HMODULE m = GetModuleHandleA("common.dll");
    if (done || !m)
        return a;
    done = true;
    auto get = [m](const char* n) { return reinterpret_cast<void*>(GetProcAddress(m, n)); };
    a.forces = reinterpret_cast<decltype(a.forces)>(
        get("?collect_force_components@CShip@@ABEXMW4ThrustEquipType@IObject@@AAM1@Z"));
    a.mass = reinterpret_cast<decltype(a.mass)>(get("?GetMass@PhySys@@YAMPBUCObject@@@Z"));
    a.equipFirst = reinterpret_cast<decltype(a.equipFirst)>(get("?FindFirst@CEquipManager@@QAEPAVCEquip@@I@Z"));
    a.chargeTime = reinterpret_cast<decltype(a.chargeTime)>(get("?GetCruiseChargeTime@CEEngine@@QBEMXZ"));
    a.chargeElapsed = reinterpret_cast<decltype(a.chargeElapsed)>(get("?GetCruiseChargeTimeElapsed@CEEngine@@QBEMXZ"));
    a.cruiseEngaged = reinterpret_cast<decltype(a.cruiseEngaged)>(get("?IsCruiseEngaged@CEEngine@@QBE_NXZ"));
    a.angForces = reinterpret_cast<decltype(a.angForces)>(get("?collect_angular_force_components@CShip@@ABEXIMAAM0@Z"));
    a.bankMost = reinterpret_cast<decltype(a.bankMost)>(get("?get_max_bank_angle@CShip@@QBEMXZ"));
    a.inertia = reinterpret_cast<decltype(a.inertia)>(get("?get_moment_of_inertia@CObject@@QBE?AVVector@@XZ"));
    a.ok = a.forces && a.mass && a.equipFirst;
    return a;
}

// The player's CShip, only if it is one (Common.dll's exported vtable).
static void* PlayerShip()
{
    void* iobj = hk::Call<void*(__cdecl*)()>(exe::GetPlayerIObj);
    if (!iobj)
        return nullptr;
    const auto cobject = dll::ObjCobject.get<dll::ObjCobjectFn>(iobj); // IObjInspect::cobject() by name
    if (!cobject)
        return nullptr;
    void* ship = nullptr;
    __try
    {
        ship = cobject(iobj);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return nullptr;
    }
    return hk::IsExportedClass(ship, "common.dll", "??_7CShip@@6BCEqObj@@@") ? ship : nullptr;
}

static bool ReadThrust(const Api& a, const void* ship, float mass, float throttle, int type, Thrust& t)
{
    __try
    {
        a.forces(ship, throttle, type, &t.force, &t.drag);
        t.mass = mass;
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

static void ReadEngine(const Api& a, void* ship, Model& m)
{
    __try
    {
        u8* mgr = static_cast<u8*>(ship) + kEqObjEquipManager;
        if (void* engine = a.equipFirst(mgr, kEquipEngine);
            engine && hk::IsExportedClass(engine, "common.dll", "??_7CEEngine@@6BCInternalEquip@@@"))
        {
            if (a.chargeTime)
                m.cruiseChargeTime = a.chargeTime(engine);
            if (a.chargeElapsed)
                m.cruiseChargeElapsed = a.chargeElapsed(engine);
            if (a.cruiseEngaged)
                m.cruiseEngaged = a.cruiseEngaged(engine);
        }
        m.hasBurner = a.equipFirst(mgr, kEquipThruster) != nullptr;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
}

// The slower of pitch and yaw at full input (axes 0 and 1; 2 is roll), rad/s; 0 if unreadable.
static float ReadTurnRate(const Api& a, const void* ship)
{
    if (!a.angForces)
        return 0;
    float rate = 0;
    __try
    {
        for (u32 axis = 0; axis < 2; ++axis)
        {
            float torque = 0, drag = 0;
            a.angForces(ship, axis, 1.0f, &torque, &drag);
            if (torque > 0 && drag > 0)
                rate = rate > 0 ? std::min(rate, torque / drag) : torque / drag;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
    return rate;
}

// Model::bankMost, bankEase; what does not read stays 0
static void ReadBank(const Api& a, const void* ship, Model& m)
{
    __try
    {
        const float most = a.bankMost ? a.bankMost(ship) : 0;
        if (most > 0 && most < 1000)
            m.bankMost = most;
        float torque = 0, drag = 0, inertia[3] = {};
        if (a.angForces && a.inertia)
            a.angForces(ship, 2, 1.0f, &torque, &drag), a.inertia(ship, inertia);
        if (drag > 0 && inertia[2] > 0)
            m.bankEase = inertia[2] / drag;
    }
    // a bad pointer only (the ship gone between the frame's reads and these calls): the values not read stay 0, which every
    // reader takes as unknown (the line then lies flat, its bank eased over no way); any other fault is not ours to swallow
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
    }
}

bool ReadModel(Model& m)
{
    const Api& a = GetApi();
    return ReadModelOf(a.ok ? PlayerShip() : nullptr, m);
}

bool ReadModelOf(void* ship, Model& m)
{
    m = Model();
    const Api& a = GetApi();
    if (!a.ok || !ship || !hk::IsExportedClass(ship, "common.dll", "??_7CShip@@6BCEqObj@@@"))
        return false;
    __try
    {
        m.mass = a.mass(ship);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
    if (m.mass <= 0 || !ReadThrust(a, ship, m.mass, 1, kNormal, m.engine) ||
        !ReadThrust(a, ship, m.mass, -1, kNormal, m.reverse) || !ReadThrust(a, ship, m.mass, 1, kCruise, m.cruise))
        return false;
    ReadEngine(a, ship, m);
    m.turnRate = ReadTurnRate(a, ship);
    ReadBank(a, ship, m);
    if (m.hasBurner)
        ReadThrust(a, ship, m.mass, 1, kThruster, m.burner);
    static const float* cruiseSpeed = reinterpret_cast<const float*>(
        GetProcAddress(GetModuleHandleA("common.dll"), "?CRUISING_SPEED@EngineEquipConsts@@3MA"));
    static const float* cruiseAccelTime = reinterpret_cast<const float*>(
        GetProcAddress(GetModuleHandleA("common.dll"), "?CRUISE_ACCEL_TIME@EngineEquipConsts@@3MA"));
    if (cruiseSpeed && cruiseAccelTime && *cruiseAccelTime > 0)
    {
        m.cruiseSpeed = *cruiseSpeed;
        m.cruiseAccel = *cruiseSpeed / *cruiseAccelTime;
    }
    m.ok = m.engine.ok() && m.reverse.ok();
    return m.ok;
}

float BrakeDistance(const Model& m, float v, float vArrive)
{
    if (v <= vArrive)
        return 0;
    const float d = m.reverse.DistanceToSpeed(v, vArrive);
    return d < 0 ? 0 : d;
}

// One straight run, simulated in small steps with the game's laws: `useCruise` = charge + linear ramp + cruise, else
// the afterburner (engine if none); braking by full reverse once the way left equals the braking distance.
static float SimulateRun(const Model& m, float v0, float distance, float vArrive, bool useCruise, float chargeDone,
                         float dt = 0.005f)
{
    const Thrust& fast = m.hasBurner && m.burner.ok() ? m.burner : m.engine;
    float v = v0, x = 0, t = 0, charge = chargeDone;
    bool braking = false;
    while (x < distance && t < 600)
    {
        if (!braking && distance - x <= BrakeDistance(m, v, vArrive) + v * dt)
            braking = true;
        if (braking)
        {
            if (v <= vArrive)
            {
                // At the arrival speed before the point: hold it (engine eases off) for the rest of the way; a stop
                // (vArrive 0) is there - the braking began one step's travel early (was: the last metre or so at
                // 1 m/s, ~0.9 s too long on every stopping run).
                if (vArrive >= 1)
                    t += (distance - x) / vArrive;
                break;
            }
            const float v1 = m.reverse.SpeedAfter(v, dt);
            x += m.reverse.DistanceAfter(v, dt);
            v = v1;
        }
        else if (useCruise && charge < m.cruiseChargeTime)
        {
            charge += dt; // charging: the engine's top speed
            const float v1 = m.engine.SpeedAfter(v, dt);
            x += m.engine.DistanceAfter(v, dt);
            v = v1;
        }
        else if (useCruise)
        {
            const float v1 = std::min(m.cruiseSpeed, std::max(v, m.engine.top()) + m.cruiseAccel * dt);
            x += (v + v1) * 0.5f * dt;
            v = v1;
        }
        else
        {
            const float v1 = fast.SpeedAfter(v, dt);
            x += fast.DistanceAfter(v, dt);
            v = v1;
        }
        t += dt;
    }
    return t;
}

RunPlan PlanRun(const Model& m, float v0, float distance, float vArrive, float chargeDone, float turnAngle, bool coarse)
{
    RunPlan p;
    if (!m.ok || distance <= 0)
        return p;
    // The turn first (no progress counted along the way during it), the charge running meanwhile.
    const float turn = m.TurnTime(turnAngle);
    const float dt = coarse ? 0.05f : 0.005f;
    p.burnerTime = turn + SimulateRun(m, v0, distance, vArrive, false, 0, dt);
    if (m.cruiseChargeTime > 0 && m.cruiseSpeed > 0)
    {
        p.cruiseTime = turn + SimulateRun(m, v0, distance, vArrive, true, chargeDone + turn, dt);
        p.cruise = p.cruiseTime < p.burnerTime;
    }
    return p;
}

// Time for a force-law run to cover d from v0 (Newton on x(t) = d; x is increasing and convex past the start).
static float ForceLawTime(const Thrust& th, float v0, float d)
{
    if (!th.ok() || th.top() <= 0)
        return d / std::max(1.0f, v0);
    float t = d / th.top() + std::max(0.0f, (th.top() - v0) / th.top()) * th.tau();
    for (int i = 0; i < 6; ++i)
    {
        const float f = th.DistanceAfter(v0, t) - d, v = th.SpeedAfter(v0, t);
        if (v <= 0)
            break;
        t -= f / v;
        if (t < 0)
            t = 0;
    }
    return t;
}

// Replacing the last stretch at speed v by a full-reverse stop: the extra seconds (distance d_b covered in t_b).
static float StopExtra(const Model& m, float v)
{
    if (!m.reverse.ok() || v <= 0)
        return 0;
    const float tb = m.reverse.TimeToSpeed(v, 0), db = m.reverse.DistanceToSpeed(v, 0);
    return tb > 0 && db > 0 ? tb - db / v : 0;
}

static bool HasCruise(const Model& m) { return m.cruiseChargeTime > 0 && m.cruiseSpeed > 0 && m.cruiseAccel > 0; }

// The cruise run in closed form: `tc` seconds of charge left at the engine's law, the linear ramp to the cruise speed,
// cruise (no stop).
static float CruiseRunTime(const Model& m, float v0, float distance, float tc)
{
    const float vE = m.engine.top();
    const float dc = m.engine.DistanceAfter(v0, tc);
    if (distance <= dc)
        return ForceLawTime(m.engine, v0, distance);
    const float v1 = std::max(vE, m.engine.SpeedAfter(v0, tc));
    const float tr = std::max(0.0f, (m.cruiseSpeed - v1) / m.cruiseAccel);
    const float dr = (v1 + m.cruiseSpeed) * 0.5f * tr;
    const float rest = distance - dc;
    if (rest <= dr) // still ramping: rest = v1 t + a t^2 / 2
        return tc + (std::sqrt(v1 * v1 + 2 * m.cruiseAccel * rest) - v1) / m.cruiseAccel;
    return tc + tr + (rest - dr) / m.cruiseSpeed;
}

float QuickRunTime(const Model& m, float v0, float distance, bool stop)
{
    if (!m.ok || distance <= 0)
        return 0;
    const Thrust& fast = m.hasBurner && m.burner.ok() ? m.burner : m.engine;
    float best = ForceLawTime(fast, v0, distance) + (stop ? StopExtra(m, fast.top()) : 0);
    if (HasCruise(m)) // charge at the engine's top speed, ramp to the cruise speed, cruise
        best = std::min(best, CruiseRunTime(m, v0, distance, m.cruiseChargeTime) + (stop ? StopExtra(m, m.cruiseSpeed) : 0));
    return best;
}

// Leaving cruise in the dock maneuver (measured 17 Nov 2026, audit 153_ run 3, docs\FREELANCER_RE.md "Docking"): the
// speed falls from 300 to ~20 m/s in ~0.7 s over ~85 m, then climbs back on the engine's law
static constexpr float kExitDropTime = 0.7f, kExitDropDist = 85, kExitDipSpeed = 20;

float TimeToReach(const Model& m, float v0, float distance, bool stop, float cruiseOff, bool exitDip)
{
    if (!m.ok)
        return -1;
    if (distance <= 0)
        return 0;
    v0 = std::max(0.0f, v0);
    if (m.cruiseEngaged && HasCruise(m))
    {
        // charging (the charge's rest at the engine's law) or cruising (faster than the engine's top: no charge left)
        const float left = v0 > m.engine.top() + 1 ? 0 : std::max(0.0f, m.cruiseChargeTime - m.cruiseChargeElapsed);
        // the game's dock maneuver leaves cruise `cruiseOff` metres before its point and flies the rest on the engine
        // (GitHub 96, measured 17 Nov 2026, audit 153_ run 3, docs\FREELANCER_RE.md "Docking": leaving cruise there the
        // speed falls from 300 to ~20 m/s in ~0.7 s over ~85 m, then climbs back on the engine's law; the force law from
        // the cruise speed had it coast fast and came ~1.3 s short)
        if (cruiseOff > 0 && distance > cruiseOff && !exitDip)
            return CruiseRunTime(m, v0, distance - cruiseOff, left) + ForceLawTime(m.engine, m.cruiseSpeed, cruiseOff) +
                   (stop ? StopExtra(m, m.engine.top()) : 0);
        if (cruiseOff > 0 && distance > cruiseOff)
        {
            const float rest = std::max(0.0f, cruiseOff - kExitDropDist);
            return CruiseRunTime(m, v0, distance - cruiseOff, left) + kExitDropTime +
                   ForceLawTime(m.engine, kExitDipSpeed, rest) + (stop ? StopExtra(m, m.engine.top()) : 0);
        }
        if (cruiseOff <= 0)
            return CruiseRunTime(m, v0, distance, left) + (stop ? StopExtra(m, m.cruiseSpeed) : 0);
    }
    // the dock maneuver just out of cruise, still faster than the engine: the rest of that fall to ~20 m/s (its share
    // left by the speed), not a coast on the drag law (GitHub 96, verify run of 17 Nov 2026: the coast from 241 m/s
    // read ~0.5 s short at the gate and the countdown, never rising, kept it to the end)
    if (exitDip && cruiseOff > 0 && HasCruise(m) && v0 > m.engine.top() + 1 && m.cruiseSpeed > kExitDipSpeed)
    {
        const float share = std::clamp((v0 - kExitDipSpeed) / (m.cruiseSpeed - kExitDipSpeed), 0.0f, 1.0f);
        const float fall = share * kExitDropDist;
        if (distance > fall)
            return share * kExitDropTime + ForceLawTime(m.engine, kExitDipSpeed, distance - fall) +
                   (stop ? StopExtra(m, m.engine.top()) : 0);
        return share * kExitDropTime * distance / std::max(1.0f, fall);
    }
    // the engine's law (from above its top speed after cruise: the drag slows the ship to it)
    return ForceLawTime(m.engine, v0, distance) + (stop ? StopExtra(m, m.engine.top()) : 0);
}

void DockSpline(const float from[3], const float back[3], const float dest[3], const float way[3], float out[4][3])
{
    const float dx = dest[0] - from[0], dy = dest[1] - from[1], dz = dest[2] - from[2];
    const float span = std::sqrt(dx * dx + dy * dy + dz * dz);
    for (int k = 0; k < 3; ++k)
    {
        out[1][k] = from[k];
        out[2][k] = dest[k];
        out[0][k] = from[k] + back[k] * 0.5f * span;
        out[3][k] = dest[k] + way[k] * 2.5f * span;
    }
}

void SplinePoint(const float p[4][3], float t, float out[3])
{
    const float t2 = t * t, t3 = t2 * t;
    for (int k = 0; k < 3; ++k)
    {
        const float p0 = p[0][k], p1 = p[1][k], p2 = p[2][k], p3 = p[3][k];
        out[k] = 0.5f * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2 + (3 * p1 - p0 - 3 * p2 + p3) * t3);
    }
}

float SplineLeft(const float p[4][3], const float me[3])
{
    // the nearest of 64 samples, then the chords from there to the end
    constexpr int kSteps = 64;
    float pts[kSteps + 1][3];
    int nearest = 0;
    float best = -1;
    for (int i = 0; i <= kSteps; ++i)
    {
        SplinePoint(p, static_cast<float>(i) / kSteps, pts[i]);
        const float dx = pts[i][0] - me[0], dy = pts[i][1] - me[1], dz = pts[i][2] - me[2], d2 = dx * dx + dy * dy + dz * dz;
        if (best < 0 || d2 < best)
            best = d2, nearest = i;
    }
    float left = std::sqrt(best);
    for (int i = nearest; i < kSteps; ++i)
    {
        const float dx = pts[i + 1][0] - pts[i][0], dy = pts[i + 1][1] - pts[i][1], dz = pts[i + 1][2] - pts[i][2];
        left += std::sqrt(dx * dx + dy * dy + dz * dz);
    }
    return left;
}

// ------------------------------------------------------------------ flight recorder
static FILE* g_rec = nullptr;
static LARGE_INTEGER g_recStart, g_recFreq;
static long g_recLines = 0;
static std::string g_recPath;

// The closest surface-to-surface gap to anything the ship can hit within 300 m (negative: contact).
static float MinGap(const float pos[3])
{
    float minGap = 9999;
    const float myRadius = space::PlayerRadius();
    for (const space::Obstacle& o : space::Obstacles(pos, 300))
    {
        const float d[3] = {o.pos[0] - pos[0], o.pos[1] - pos[1], o.pos[2] - pos[2]};
        minGap = std::min(minGap, std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) - o.radius - myRadius);
    }
    return minGap;
}

void RecordFrame()
{
    if (!g_rec)
        return;
    space::Pilot p;
    if (!space::ReadPilot(p))
        return;
    float v[3] = {};
    if (void* iobj = hk::Call<void*(__cdecl*)()>(exe::GetPlayerIObj))
        if (const auto vel = dll::ObjGetVelocity.get<dll::ObjVectorFn>(iobj))
        {
            __try
            {
                vel(iobj, v);
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
            }
        }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    const double t = static_cast<double>(now.QuadPart - g_recStart.QuadPart) / g_recFreq.QuadPart;
    const float minGap = MinGap(p.pos);
    float ls[3], ld[3];
    u32 laneNext = 0;
    if (!space::TargetLaneStart(ls, ld, laneNext))
        laneNext = 0;
    fprintf(g_rec, "%.4f,%.1f,%.1f,%.1f,%.2f,%.2f,%.2f,%.2f,%d,%d,%u,%u,%d,%u,%d,%u,%d,%.1f\n", t, p.pos[0], p.pos[1],
            p.pos[2], v[0], v[1], v[2], std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]), p.op, p.lane ? 1 : 0,
            p.laneEntry, p.laneExit, p.cruise ? 1 : 0, p.system, space::TargetLaneSide(), laneNext, p.jumping ? 1 : 0,
            minGap);
    ++g_recLines;
}

std::string RecordCommand(const std::string& rest)
{
    std::istringstream in(rest);
    std::string op, file;
    in >> op >> file;
    if (op == "start")
    {
        if (g_rec)
            fclose(g_rec);
        char path[MAX_PATH] = {};
        GetModuleFileNameA(nullptr, path, MAX_PATH); // Freelancer.exe: the record goes beside it
        if (char* slash = strrchr(path, '\\'))
            slash[1] = 0;
        g_recPath = std::string(path) + (file.empty() ? "FLRecord.csv" : file);
        g_rec = _fsopen(g_recPath.c_str(), "w", _SH_DENYWR);
        if (!g_rec)
            return "rec: cannot open " + g_recPath;
        fprintf(g_rec, "t,x,y,z,vx,vy,vz,speed,op,lane,entry,exit,cruise,system,laneside,lanenext,jumping,mingap\n");
        QueryPerformanceFrequency(&g_recFreq);
        QueryPerformanceCounter(&g_recStart);
        g_recLines = 0;
        return "rec started " + g_recPath;
    }
    if (op == "stop")
    {
        if (g_rec)
            fclose(g_rec);
        g_rec = nullptr;
        return "rec stopped " + std::to_string(g_recLines) + " lines " + g_recPath;
    }
    return std::string("rec ") + (g_rec ? "on " : "off ") + std::to_string(g_recLines) + " lines " + g_recPath;
}

static float Const(const char* name)
{
    HMODULE c = GetModuleHandleA("common.dll");
    const float* p = c ? reinterpret_cast<const float*>(GetProcAddress(c, name)) : nullptr;
    return p ? *p : NAN;
}

std::string Describe()
{
    Model m;
    if (!ReadModel(m))
        return "not flying (or the flight model is unreadable)";
    std::ostringstream o;
    o.setf(std::ios::fixed);
    o.precision(2);
    auto line = [&](const char* name, const Thrust& t)
    {
        o << name << ": force " << t.force << " drag " << t.drag << " top " << t.top() << " m/s tau " << t.tau()
          << " s\n";
    };
    o << "mass " << m.mass << "\n";
    line("engine", m.engine);
    line("reverse", m.reverse);
    if (m.hasBurner)
        line("burner", m.burner);
    else
        o << "burner: none\n";
    line("cruise", m.cruise);
    o << "cruise charge " << m.cruiseChargeTime << " s (elapsed " << m.cruiseChargeElapsed << ", engaged "
      << m.cruiseEngaged << ")\n";
    o << "constants: CRUISING_SPEED " << Const("?CRUISING_SPEED@EngineEquipConsts@@3MA") << " CRUISE_ACCEL_TIME "
      << Const("?CRUISE_ACCEL_TIME@EngineEquipConsts@@3MA") << " CRUISE_STEADY_TIME "
      << Const("?CRUISE_STEADY_TIME@EngineEquipConsts@@3MA") << " CRUISE_DRAG "
      << Const("?CRUISE_DRAG@EngineEquipConsts@@3MA") << " CRUISE_DISRUPT_TIME "
      << Const("?CRUISE_DISRUPT_TIME@EngineEquipConsts@@3MA") << "\n";
    // Worked examples: full reverse from the burner's top speed; burner from rest to 95 % of its top speed.
    const float vb = m.hasBurner ? m.burner.top() : m.engine.top();
    o << "stop from " << vb << " m/s by full reverse to 0: " << m.reverse.TimeToSpeed(vb, 0) << " s, "
      << m.reverse.DistanceToSpeed(vb, 0) << " m\n";
    if (m.hasBurner)
        o << "burner 0 -> " << 0.95f * vb << " m/s: " << m.burner.TimeToSpeed(0, 0.95f * vb) << " s, "
          << m.burner.DistanceToSpeed(0, 0.95f * vb) << " m\n";
    o << "turn rate " << m.turnRate << " rad/s (" << m.turnRate * 57.2958f << " deg/s)\n";
    o << "bank at most " << m.bankMost << " rad, builds up over " << m.bankEase << " s\n";
    o << "cruise law: " << m.cruiseAccel << " m/s^2 to " << m.cruiseSpeed << " m/s after the charge\n";
    // Plans from rest to a stop, by distance: which way is faster.
    for (float d : {500.0f, 1000.0f, 2000.0f, 3000.0f, 5000.0f, 10000.0f, 20000.0f})
    {
        const RunPlan p = PlanRun(m, 0, d, 0);
        o << "run " << d << " m: burner " << p.burnerTime << " s, cruise " << p.cruiseTime << " s -> "
          << (p.cruise ? "cruise" : "burner") << " | closed form " << QuickRunTime(m, 0, d, true) << " s\n";
    }
    return o.str();
}
} // namespace flight
