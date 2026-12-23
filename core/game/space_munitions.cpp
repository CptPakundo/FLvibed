// What a projectile is - a gun round, a missile, a torpedo, a cruise disruptor, a mine - from its loaded archetype (MunitionOf: the
// one reader of a munition's fields), and the mines in flight (Mines). The rounds and missiles themselves: space_rounds.cpp; the
// debug verbs that hold these reads to the data files: space_debug.cpp.
#include "game/space_internal.h"

#include "flexe.h"

#include <algorithm>
#include <cmath>

namespace space
{
constexpr u32 kRootExplosion = 0x24; // Archetype::Root explosionArchId
// Archetype::Explosion (FLHookSDK): radius +0x4, hull_damage +0xC, energy_damage +0x10
constexpr u32 kExplosionRadius = 0x4, kExplosionHull = 0xC, kExplosionEnergy = 0x10;
constexpr float kMostLifeSec = 1e6f; // a lifetime at or over this is no number of a data file: unread

static float Finite(float v, float most) { return std::isfinite(v) && v > 0 && v < most ? v : 0; }

static MunitionFailures g_failures;
MunitionFailures MunitionsUnread() { return g_failures; }

// The seeker's and the motor's numbers of a LOCK one (inside ReadMunition's guard)
static void ReadSeeker(uintptr_t p, MunitionRead& m)
{
    static const auto getMotor =
        reinterpret_cast<const void*(__cdecl*)(u32)>(GetProcAddress(GetModuleHandleA("common.dll"), "?GetMotor@Archetype@@YAPBUMotorData@1@I@Z"));
    m.seekerRange = Mem<float>(p + kMunitionSeekerRange), m.maxTurn = Mem<float>(p + kMunitionMaxTurn);
    // stored as the cosine of seeker_fov_deg (Javelin 35 -> 0.819152): a half-angle
    m.seekerFovDeg = acosf(std::max(-1.0f, std::min(1.0f, Mem<float>(p + kMunitionSeekerFov)))) * 57.29578f;
    // (squared in the archetype; a value outside 0..100 m is taken as unread)
    if (const float d2 = Mem<float>(p + kMunitionDetonationSq); d2 > 0 && d2 <= 10000.0f)
        m.detonationDist = std::sqrt(d2);
    const u32 id = Mem<u32>(p + kMunitionMotor);
    if (const uintptr_t motor = id && getMotor ? reinterpret_cast<uintptr_t>(getMotor(id)) : 0)
        m.motorDelay = Mem<float>(motor + kMotorDelay), m.motorAccel = Mem<float>(motor + kMotorAccel), m.motorTime = Mem<float>(motor + kMotorLifetime);
}

static MunitionRead ReadMunition(const void* archetype)
{
    static const auto getExplosion = reinterpret_cast<const void*(__cdecl*)(const u32*)>(
        GetProcAddress(GetModuleHandleA("common.dll"), "?GetExplosion@Archetype@@YAPAUExplosion@1@ABUID_String@@@Z"));
    MunitionRead m;
    const Api& a = GetApi();
    const bool mine = IsClass(archetype, "??_7Mine@Archetype@@6B@");
    if (!a.archId || (!mine && !IsMunitionArch(archetype)))
        return ++g_failures.unknown, m;
    __try // (the game's own memory: an archetype, its explosion and its motor, read by offset)
    {
        const uintptr_t p = reinterpret_cast<uintptr_t>(archetype);
        m.arch = a.archId(archetype, nullptr), m.mine = mine;
        m.life = Finite(Mem<float>(p + kProjLifetime), kMostLifeSec);
        if (mine)
            m.seekDist = Finite(Mem<float>(p + kMineSeekDist), 1e5f);
        else
        {
            m.hull = Mem<float>(p + kMunitionHullDamage), m.energy = Mem<float>(p + kMunitionEnergyDamage);
            m.seeker = Mem<int>(p + kMunitionSeeker), m.hpType = Mem<u32>(p + kMunitionHpType), m.torpedo = m.hpType == kHpTorpedo;
            m.cruiseDisruptor = Mem<u8>(p + kMunitionCruiseDisruptor) != 0;
            if (m.Homes())
                ReadSeeker(p, m);
        }
        const u32 explosion = Mem<u32>(p + kRootExplosion); // (a missile's, a torpedo's and a mine's damage is here)
        if (const uintptr_t e = explosion && getExplosion ? reinterpret_cast<uintptr_t>(getExplosion(&explosion)) : 0)
            m.blast = Mem<float>(e + kExplosionRadius), m.hull += Mem<float>(e + kExplosionHull), m.energy += Mem<float>(e + kExplosionEnergy);
        return m;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return ++g_failures.faults, MunitionRead();
    }
}

MunitionRead MunitionOf(const void* archetype) { return archetype ? ReadMunition(archetype) : (++g_failures.unknown, MunitionRead()); }

float LifeLeft(const void* projectile)
{
    __try // (the game's own memory: a projectile in flight, read by offset)
    {
        const float left = Mem<float>(reinterpret_cast<uintptr_t>(projectile) + kProjectileLeft);
        return std::isfinite(left) && left < kMostLifeSec ? std::max(0.0f, left) : -1;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
}

// ---- the mines
static hk::Virtual g_mineVelocity{"common.dll", "??_7CMine@@6B@", "?get_velocity@CObject@@UBE?AVVector@@XZ"};
static bool ReadMine(const Api& a, const void* o, Mine& m)
{
    typedef float*(__fastcall * VelocityFn)(const void*, void*, float*); // (the Vector by value: a hidden pointer)
    const Accessors& acc = Acc();
    const VelocityFn velocity = g_mineVelocity.get<VelocityFn>(o);
    if (!acc.getArchetype || !acc.projOwner || !a.enginePos || !IsClass(o, "??_7CMine@@6B@"))
        return false;
    __try // (the game's own memory and calls on it: an object that goes while it is read)
    {
        const u32* id = a.getId(const_cast<void*>(o), nullptr);
        const u32* owner = acc.projOwner(o);
        const float* p = a.enginePos(o, nullptr);
        if (!p || !std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2]))
            return false;
        m.id = id ? *id : 0, m.owner = owner ? *owner : 0;
        std::copy(p, p + 3, m.pos);
        if (velocity)
            velocity(o, nullptr, m.vel), m.velOk = std::isfinite(m.vel[0]) && std::isfinite(m.vel[1]) && std::isfinite(m.vel[2]);
        m.left = LifeLeft(o), m.what = MunitionOf(acc.getArchetype(o));
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

std::vector<Mine> Mines()
{
    std::vector<Mine> out;
    const Api& a = GetApi();
    if (!a.ok || !InSpace())
        return out;
    std::vector<void*> objs;
    Collect(a, kClassMine, Mem<u32>(exe::PlayerSystem), objs);
    for (void* o : objs)
    {
        Mine m;
        if (ReadMine(a, o, m))
            out.push_back(m);
    }
    return out;
}
} // namespace space
