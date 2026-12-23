// HUD 2's own lead points (aimlead.h): the player's guns and the objects around them read from the game's world (Common.dll's objects, as the
// game's own rule reads them), once a frame. Nothing here reads or hooks the classic HUD. A read that fails leaves its object out; a ship whose
// speed, guns or camera do not read has no points at all.
#include "aimlead.h"

#include "fldll.h"
#include "game/ai.h"
#include "game/attitude.h"
#include "game/coreframe.h"
#include "game/fl.h"
#include "game/space.h"
#include "game/world_objects.h"
#include "log.h"

namespace aimlead
{
using space::kClassDynamicAsteroid;

typedef float*(__fastcall* VecFn)(const void* self, void* edx, float* out); // a Vector by value: the hidden pointer
static hk::Virtual g_com{"common.dll", "??_7CObject@@6B@", "?get_center_of_mass@CObject@@UBE?AVVector@@XZ"};
static hk::Virtual g_velocity{"common.dll", "??_7CObject@@6B@", "?get_velocity@CObject@@UBE?AVVector@@XZ"};
static hk::Virtual g_functioning{"common.dll", "??_7CEGun@@6B@", "?IsFunctioning@CEquip@@UBE_NXZ"};
static hk::Virtual g_partCom{"common.dll", "??_7IObjInspectImpl@@6BIObjInspect@@@", "?get_subtarget_center_of_mass@IObjInspectImpl@@UBEHAAVVector@@@Z"};

struct Fns
{
    bool(__cdecl* solid)(const void*) = nullptr;        // PhySys::GetCollisionState
    void*(__fastcall* aimedAt)(void*, void*) = nullptr; // CGuided::get_target
    bool(__thiscall* seen)(const void*) = nullptr;      // CSimple::is_targetable (a ship's own: world_objects.h)
    float(__thiscall* fog)(const void*) = nullptr;      // CSimple::get_scanner_interference: its zone's, 0 clear .. 1 blind
    bool ok() const { return seen && fog; }
};
static const Fns& F()
{
    static Fns f;
    static bool done = false;
    if (HMODULE c = done ? nullptr : GetModuleHandleA("common.dll"))
    {
        done = true;
        f.solid = reinterpret_cast<decltype(f.solid)>(GetProcAddress(c, "?GetCollisionState@PhySys@@YA_NPBUCObject@@@Z"));
        f.aimedAt = reinterpret_cast<decltype(f.aimedAt)>(GetProcAddress(c, "?get_target@CGuided@@QBEPAUIObjRW@@XZ"));
        f.seen = reinterpret_cast<decltype(f.seen)>(GetProcAddress(c, "?is_targetable@CSimple@@UBE_NXZ"));
        f.fog = reinterpret_cast<decltype(f.fog)>(GetProcAddress(c, "?get_scanner_interference@CSimple@@QBEMXZ"));
    }
    return f;
}

// ---- the guarded reads (SEH: plain locals only)
static bool ReadGuns(void* ship, Guns& g)
{
    using namespace space;
    const Accessors& acc = Acc();
    if (!acc.CanWalk() || !acc.gunRange || !acc.equipArch || !acc.projArch)
        return false;
    __try
    {
        EquipWalk walk(ship, kEquipClassGun);
        for (void* e = walk.Next(); e; e = walk.Next())
        {
            if (!IsClass(e, "??_7CEGun@@6B@"))
                continue;
            const auto works = g_functioning.get<bool(__thiscall*)(const void*)>(e);
            if (!works)
                return false;
            const void* arch = acc.equipArch(e);
            const void* round = acc.projArch(e);
            if (works(e) && IsLauncherArch(arch) && IsMunitionArch(round))
            {
                const MunitionRead what = MunitionOf(round);
                if (!what.arch)
                    return false;
                Add(g, Mem<float>(reinterpret_cast<uintptr_t>(arch) + kArchMuzzle), acc.gunRange(e), what.seeker != 0);
            }
        }
        Close(g);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

struct Body
{
    u32 id, type;
    float place[3], aim[3], vel[3];
    bool atPlayer; // a missile that flies at the player
    bool hidden;   // cloaked or not to be targeted
    float fog;     // its scanner interference
};

static bool ReadBody(const space::Api& a, void* o, u32 cls, Body& b)
{
    const VecFn com = g_com.get<VecFn>(o), vel = g_velocity.get<VecFn>(o);
    if (!com || !vel || !a.enginePos)
        return false;
    b = Body();
    __try
    {
        if (cls == kClassDynamicAsteroid)
        {
            if (!F().solid || !F().solid(o))
                return false;
            b.type = kAsteroidType;
        }
        else
            b.id = *a.getId(o, nullptr), b.type = a.getType(o, nullptr);
        if (cls == space::kClassGuided)
        {
            const void* t = F().aimedAt ? F().aimedAt(o, nullptr) : nullptr;
            const auto id = dll::ObjGetId.get<dll::ObjGetIdFn>(t);
            b.atPlayer = id && id(t) == Mem<u32>(exe::PlayerShipId);
        }
        if (cls && cls != kClassDynamicAsteroid)
            b.hidden = !(cls == space::kClassShip ? a.isTargetable(o, nullptr) : F().seen(o)), b.fog = F().fog(o);
        memcpy(b.place, a.enginePos(o, nullptr), sizeof b.place);
        com(o, nullptr, b.aim);
        vel(o, nullptr, b.vel);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

static bool ReadOwn(const space::Api& a, void* ship, float pos[3], float vel[3], float& fog, bool& busy)
{
    const VecFn v = g_velocity.get<VecFn>(ship);
    if (!F().ok() || !v || !a.enginePos || !a.cruise || !a.usingLane)
        return false;
    __try
    {
        busy = a.cruise(ship, nullptr) || a.usingLane(ship, nullptr);
        memcpy(pos, a.enginePos(ship, nullptr), 12);
        v(ship, nullptr, vel);
        fog = F().fog(ship);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

// The player's target (its object), and the selected part's centre when one is selected (the aim point then).
static void* ReadTarget(void* player, float part[3], bool& partOn)
{
    partOn = false;
    const auto get = dll::ObjGetTarget.get<dll::ObjGetObjFn>(player);
    const auto partCom = g_partCom.get<int(__thiscall*)(const void*, float*)>(player);
    if (!get)
        return nullptr;
    __try
    {
        void* t = nullptr;
        get(player, &t);
        const auto object = t ? dll::ObjCobject.get<dll::ObjCobjectFn>(t) : nullptr;
        void* o = object ? object(t) : nullptr;
        partOn = o && partCom && partCom(player, part) == 0;
        return o;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return nullptr;
    }
}

// On the screen as the game asks it: in front of the camera and inside the surface.
static bool OnScreen(const float w[3], float W, float H)
{
    float s[3];
    return fl::WorldToScreen(w, s) && s[0] >= 0 && s[0] <= W - 1 && s[1] >= 0 && s[1] <= H - 1;
}

static int Band(u32 id)
{
    float att = 0;
    if (!id || !space::AttitudeToPlayer(id, att))
        return 0;
    return static_cast<int>(attitude::Of(att));
}

// ---- one frame
struct Eyes // the player's scanner: what it does not see gets no mark, but the target and an asteroid
{
    float range = 0, fog = 0; // m (in the player's own zone); the interference there
};

static void Look(const space::Api& a, Frame& f, void* o, u32 cls, const Eyes& eyes, const float* part, bool target, float W, float H)
{
    Body b;
    if (f.n >= kMax || !ReadBody(a, o, cls, b) || !Wanted(target, b.type, true, b.atPlayer) ||
        !OnScreen(cls == kClassDynamicAsteroid ? b.place : b.aim, W, H)) // (the point the game tests: 0x4F1E83 / 0x4ED5FB)
        return;
    if (!target && cls != kClassDynamicAsteroid && (b.hidden || !Scanned(f.me, b.place, eyes.range, eyes.fog, b.fog)))
        return;
    Lead& l = f.lead[f.n];
    l = Lead();
    float s[3];
    if (!Point(f.guns, f.me, f.myVel, part ? part : b.aim, b.place, b.vel, l.world) || !fl::WorldToScreen(l.world, s))
        return;
    l.id = b.id, l.type = b.type, l.target = target, l.cls = Classify(b.type), l.sx = s[0], l.sy = s[1];
    // (its attitude last: the one read that asks the game's reputations, for the few objects in range)
    l.band = l.cls == kAsteroid ? 0 : Band(b.id);
    if (Wanted(target, b.type, l.band == -1, b.atPlayer))
        ++f.n;
}

// Does something slow under the cursor stand before the lead the snap would take (the player's own ship aside)?
static void SnapStep(Frame& f, float W, float H)
{
    const float cx = static_cast<float>(fl::MouseX()), cy = static_cast<float>(fl::MouseY());
    fl::CameraView c;
    if (!fl::ReadCamera(c) || fabsf(c.sx) < 1 || fabsf(c.sy) < 1)
        return;
    f.snap = Snap(f.lead, f.n, cx, cy, W, H, c.pos);
    if (f.snap < 0) // (the ray only with a lead under the cursor)
        return;
    const float v[3] = {(cx - c.cx) / c.sx, (cy - c.cy) / c.sy, -1.0f};
    const float len = sqrtf(v[0] * v[0] + v[1] * v[1] + 1.0f);
    float to[3];
    double d = 0; // (the ray as long as the farthest point it can matter for: the guns' range past the ship)
    for (int i = 0; i < 3; ++i)
        d += (static_cast<double>(f.me[i]) - c.pos[i]) * (static_cast<double>(f.me[i]) - c.pos[i]);
    const float reach = static_cast<float>(sqrt(d)) + std::max(f.guns.range, f.guns.launcherRange);
    for (int i = 0; i < 3; ++i)
        to[i] = c.pos[i] + (c.rot[i * 3] * v[0] + c.rot[i * 3 + 1] * v[1] + c.rot[i * 3 + 2] * v[2]) / len * reach;
    space::RayStop stop;
    if (space::FirstOnRay(c.pos, to, stop) && stop.speed < kStopSpeed && (stop.type & kStopTypes) != 0)
        f.snap = Snap(f.lead, f.n, cx, cy, W, H, c.pos, static_cast<double>(stop.distance) * stop.distance);
}

static void Work(Frame& f)
{
    using namespace space;
    const Api& a = GetApi();
    void* player = a.ok && InSpace() ? fl::PlayerIObj() : nullptr;
    void* ship = player ? PlayerCShip() : nullptr;
    bool busy = false;
    const float W = static_cast<float>(fl::ScreenWidth()), H = static_cast<float>(fl::ScreenHeight());
    Eyes eyes;
    if (!ship || W < 2 || H < 2 || !ReadOwn(a, ship, f.me, f.myVel, eyes.fog, busy) || busy || !ReadGuns(ship, f.guns))
        return;
    f.read = true;
    if (!f.guns.n && !f.guns.launchers)
        return;
    ai::ScannerRange(eyes.range); // (none mounted: 0, it sees nothing)
    float part[3];
    bool partOn = false;
    void* target = ReadTarget(player, part, partOn);
    if (target)
        Look(a, f, target, 0, eyes, partOn ? part : nullptr, true, W, H);
    static std::vector<void*> objs; // (the game's thread only; kept, so a frame allocates nothing)
    for (u32 cls : {kClassShip, kClassGuided, kClassMine, kClassDynamicAsteroid})
    {
        objs.clear();
        Collect(a, cls, Mem<u32>(exe::PlayerSystem), objs);
        for (void* o : objs)
            if (o != ship && o != target)
                Look(a, f, o, cls, eyes, nullptr, false, W, H);
    }
    SnapStep(f, W, H);
}

const Frame& Now()
{
    static Frame f;
    if (f.frame != coreframe::g_frame || !f.frame)
    {
        perf::Scope ps("aimlead");
        f = Frame();
        f.frame = coreframe::g_frame;
        Work(f);
    }
    return f;
}

bool CursorPoint(float out[3])
{
    const Frame& f = Now();
    const float W = static_cast<float>(fl::ScreenWidth()), H = static_cast<float>(fl::ScreenHeight());
    const float cx = static_cast<float>(fl::MouseX()), cy = static_cast<float>(fl::MouseY());
    fl::CameraView c;
    if (W < 2 || H < 2 || !fl::ReadCamera(c) || !(fabsf(c.sx) >= 1) || !(fabsf(c.sy) >= 1))
        return false;
    const float v[3] = {(cx - c.cx) / c.sx, (cy - c.cy) / c.sy, -1.0f}, len = sqrtf(v[0] * v[0] + v[1] * v[1] + 1.0f);
    // (m: CShip::get_farthest_active_gun_range 0x62B14B0, the launchers' with no gun; neither: the game's own number, 0x4F2220)
    // (a reach that reads 0 is none either: never an aim point at the eye)
    const float reach = f.guns.n ? f.guns.range : f.guns.launchers ? f.guns.launcherRange : 0;
    float far1 = reach > 0 ? reach : 1e10f;
    if (f.snap >= 0)
    {
        const Lead& l = f.lead[f.snap];
        const float dx = (cx - l.sx) / W, dy = (cy - l.sy) / H, d[3] = {l.world[0] - c.pos[0], l.world[1] - c.pos[1], l.world[2] - c.pos[2]};
        if ((fl::GameOption(0x35) < 1 || fl::GameOption(0x36) != 5) && dx * dx + dy * dy < 0.001f) // (the two options as the game asks them)
            return memcpy(out, l.world, 12), true;
        far1 = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    }
    float to[3];
    auto at = [&](float m) {
        for (int i = 0; i < 3; ++i)
            to[i] = c.pos[i] + (c.rot[i * 3] * v[0] + c.rot[i * 3 + 1] * v[1] + c.rot[i * 3 + 2] * v[2]) / len * m;
    };
    at(std::min(far1, 1e5f));
    space::RayStop stop;
    if (f.snap < 0 && space::FirstOnRay(c.pos, to, stop) && stop.distance < far1)
        far1 = stop.distance;
    at(far1);
    for (int i = 0; i < 3; ++i)
        out[i] = to[i];
    return std::isfinite(out[0]) && std::isfinite(out[1]) && std::isfinite(out[2]);
}
} // namespace aimlead
