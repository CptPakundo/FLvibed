// Weapons: a ship's guns / launchers / droppers through the equipment traverser, the HUD fire slots, turret cover
// (CEGun::CanPointAt) and the player's countermeasures. Split from space.cpp on 24 Oct 2026 (a file move: the
// functions are unchanged).
#include "game/space_internal.h"

#include "clock.h"
#include "fldll.h"
#include "flexe.h"
#include "game/room.h"
#include "log.h"

namespace space
{
int ReadWeapons(void* ship, Weapon* out, int max, int equipClass /* = kEquipClassGun */)
{
    const Accessors& acc = Acc();
    if (!acc.CanWalk() || !ship || !acc.equipId || !acc.equipArch || !acc.projArch ||
        !(IsClass(ship, "??_7CShip@@6BCEqObj@@@") || IsClass(ship, "??_7CSolar@@6B@")))
        return 0;
    int n = 0;
    __try
    {
        EquipWalk walk(ship, equipClass);
        for (void* e = walk.Next(); e && n < max; e = walk.Next())
        {
            if (!IsLauncherEquip(e))
                continue; // not a gun / launcher / dropper class we know: never read by offset
            const uintptr_t p = reinterpret_cast<uintptr_t>(e);
            Weapon& w = out[n++];
            w.subObj = acc.equipId(e);
            w.active = Mem<u8>(p + kEquipActive) != 0;
            if (acc.equipHealth)
                w.health = acc.equipHealth(e);
            w.elapsed = Mem<float>(p + kLauncherElapsed);
            // CExternalEquip mountedHardpoint +0x20 (FLSDK): the hardpoint name ("HpWeapon02")
            if (const char* hp = Mem<const char*>(p + kExternalHardpoint))
                strncpy_s(w.hardpoint, hp, _TRUNCATE);
            // CELauncher::GetAmmoCount: rounds left for ammo launchers, -1 for energy guns (unlimited).
            const auto ammo = dll::LauncherGetAmmoCount.get<dll::LauncherAmmoFn>(e);
            w.ammo = ammo ? ammo(e) : -1;
            const uintptr_t arch = reinterpret_cast<uintptr_t>(acc.equipArch(e));
            if (arch && IsLauncherArch(reinterpret_cast<const void*>(arch)))
            {
                // Archetype::Root::get_id (the id at +8, the nickname hash). The old raw +4 read was an unrelated field
                // (426997752 for the Azrael whose id is 3058004237; found by the READERS track)
                if (const Api& a = GetApi(); a.archId)
                    w.archId = a.archId(reinterpret_cast<const void*>(arch), nullptr);
                w.power = Mem<float>(arch + kArchPower);
                w.refire = Mem<float>(arch + kArchRefire);
                w.muzzleVelocity = Mem<float>(arch + kArchMuzzle);
            }
            const uintptr_t proj = reinterpret_cast<uintptr_t>(acc.projArch(e));
            if (proj && IsMunitionArch(reinterpret_cast<const void*>(proj)))
            {
                const MunitionRead m = MunitionOf(reinterpret_cast<const void*>(proj));
                w.projArch = proj, w.hullDamage = m.hull, w.blastRadius = m.blast, w.lifetime = m.life;
                w.homing = m.Homes(), w.cruiseDisruptor = m.cruiseDisruptor;
                w.seekerRange = m.seekerRange, w.seekerFovDeg = m.seekerFovDeg, w.maxTurn = m.maxTurn, w.detonationDist = m.detonationDist;
                w.motorDelay = m.motorDelay, w.motorAccel = m.motorAccel, w.motorTime = m.motorTime;
            }
            // Archetype::Root::get_id (the raw +4 read gave other values for munitions); a dropper's round is a class of its own
            if (const Api& a = GetApi(); proj && a.archId && IsRoundArch(reinterpret_cast<const void*>(proj)))
                w.ammoArch = a.archId(reinterpret_cast<const void*>(proj), nullptr);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return n;
}

// The game's fire slots (USER_FIRE_WEAPON1..10) are the HUD status window's weapon list, not the equipment order the
// traverser walks (the traverser gives the Javelin first, the game fires it on slot 2). Freelancer.exe:
// the "HUD_Status" control's command handler (switch at 0x4DBACB, case USER_FIRE_WEAPON1 0x4DBEC2) fires entry n-1 of
// the vector at object +0x590 / +0x594 (36-byte entries, u16 sub-object id first); USER_TOGGLE_WEAPON1..10 (0x4DC252)
// take the same entries. Read from there and accepted only when every entry is one of the ship's weapons; else by
// hardpoint name, which matched the measurement on some ships only. Shown or not: HUD 2 hides HUD_Status and the list
// stays the game's (SaveC706: by name HpWeapon06 read 7, the game's TOGGLE2 / list entry 2).
static bool HudFireSlots(Weapon* w, int n)
{
    // The control lookup walks every UI control: once per 2 s (the read below validates the cached one each time).
    static u32 ctl = 0;
    static DWORD at = 0;
    if (!ctl || flclock::WallMs() - at > 2000)
    {
        ctl = uiclick::Find("HUD_Status");
        at = flclock::WallMs();
    }
    if (!ctl)
        return false;
    __try
    {
        // The named control is the object's sub-object at +0x38 (its vtable is the one the constructor 0x4DA170 stores
        // there): the list is at object +0x590 = control +0x558.
        const u32 begin = Mem<u32>(ctl + 0x558), end = Mem<u32>(ctl + 0x55C);
        if (!begin || end < begin || (end - begin) % 36 != 0 || (end - begin) / 36 > 16)
            return false;
        // Entries that are not guns / launchers (the list also holds other equipment, e.g. a 4th entry on the M02 ship)
        // keep their slot number; the read counts only when every gun and launcher of ours is in it.
        const int count = static_cast<int>((end - begin) / 36);
        int slotOf[16] = {};
        for (int k = 0; k < count && k < 10; ++k)
        {
            const u16 sub = Mem<u16>(begin + 36 * k);
            for (int i = 0; i < n; ++i)
                if (w[i].subObj == sub)
                    slotOf[i] = k + 1;
        }
        for (int i = 0; i < n; ++i)
            if (!slotOf[i])
                return false; // not the list we think it is
        for (int i = 0; i < n; ++i)
            w[i].fireSlot = slotOf[i];
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

bool g_fireSlotsHud = false; // the last numbering came from the HUD list (debug `weapons`)
bool FireSlotsAreTheGames() { return g_fireSlotsHud; }
static void NumberFireSlots(Weapon* w, int n)
{
    g_fireSlotsHud = HudFireSlots(w, n);
    if (g_fireSlotsHud)
        return;
    for (int i = 0; i < n; ++i)
    {
        w[i].fireSlot = 0;
        if (!w[i].hardpoint[0])
            continue;
        int rank = 1;
        for (int j = 0; j < n; ++j)
            if (j != i && w[j].hardpoint[0] && _stricmp(w[j].hardpoint, w[i].hardpoint) < 0)
                ++rank;
        w[i].fireSlot = rank;
    }
}

static std::vector<Weapon> PlayerWeaponsScan()
{
    Weapon buf[16];
    const int n = InSpace() ? ReadWeapons(PlayerCShip(), buf, 16) : 0;
    NumberFireSlots(buf, n);
    return std::vector<Weapon>(buf, buf + n);
}

// Memoised per frame (space.h BeginFrame); g_fireSlotsHud keeps the scan's value.
static FrameMemo<std::vector<Weapon>> g_weaponsMemo;

std::vector<Weapon> PlayerWeapons()
{
    if (!FrameStamp())
        return PlayerWeaponsScan(); // memo off: a plain scan, as before
    return g_weaponsMemo.Valid() ? g_weaponsMemo.value : g_weaponsMemo.Fill(PlayerWeaponsScan());
}

std::vector<Weapon> ShipWeapons(u32 id)
{
    const Api& a = GetApi();
    if (!a.ok || !id || !InSpace())
        return {};
    std::vector<void*> objs;
    Collect(a, kClassShip, Mem<u32>(exe::PlayerSystem), objs);
    for (void* o : objs)
        if (ObjectId(a, o) == id)
        {
            Weapon buf[16];
            const int n = ReadWeapons(o, buf, 16);
            return std::vector<Weapon>(buf, buf + n);
        }
    return {};
}

// The game can fire the gun at the point: somewhere its joints reach lies within the muzzle cone (rad) round it. The tolerance alone says it
// for one joint at its limit; near a joint's axis a wide turn is a small angle, so directions on the cone's rim are asked too.
static bool ConeReaches(const Accessors& acc, const void* gun, const float from[3], const float at[3], float cone)
{
    if (acc.gunPoints(gun, at, cone))
        return true;
    float u[3] = {at[0] - from[0], at[1] - from[1], at[2] - from[2]};
    const float len = sqrtf(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
    if (!(len > 1.0f))
        return true;
    for (float& x : u)
        x /= len;
    const int least = fabsf(u[0]) < fabsf(u[1]) ? (fabsf(u[0]) < fabsf(u[2]) ? 0 : 2) : (fabsf(u[1]) < fabsf(u[2]) ? 1 : 2);
    float v[3] = {-u[least] * u[0], -u[least] * u[1], -u[least] * u[2]}; // the axis least along u, what of it is across u
    v[least] += 1.0f;
    const float vl = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    for (float& x : v)
        x /= vl;
    const float w[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
    constexpr int kRim = 12;
    for (int k = 0; k < kRim; ++k)
    {
        const float turn = 6.2831853f * k / kRim, a = sinf(cone) * cosf(turn), b = sinf(cone) * sinf(turn);
        float p[3];
        for (int i = 0; i < 3; ++i)
            p[i] = from[i] + (u[i] * cosf(cone) + v[i] * a + w[i] * b) * 1000.0f;
        if (acc.gunPoints(gun, p, 0))
            return true;
    }
    return false;
}

// Turret reach by the game's own test (Common.dll CEGun; Accessors gunPoints, gunOrigin, gunRange): the guns that can point at each
// point and reach it counted in `counts`, the points each of the first `max` guns reaches in `each` (either may be null). `cone` over 0:
// pts[0] is asked by ConeReaches instead, at any distance.
static int CoverPoints(void* obj, const float (*pts)[3], int n, float tolerance, int* counts, GunBearing* each, int max, float cone = 0)
{
    const Accessors& acc = Acc();
    if (!acc.CanWalk() || !acc.gunPoints || !acc.gunOrigin || !acc.gunRange || !obj || (each && !acc.equipId) ||
        !(IsClass(obj, "??_7CShip@@6BCEqObj@@@") || IsClass(obj, "??_7CSolar@@6B@")))
        return -1;
    int guns = 0;
    __try
    {
        EquipWalk walk(obj, kEquipClassGun);
        for (void* e = walk.Next(); e; e = walk.Next())
        {
            if (!IsClass(e, "??_7CEGun@@6B@") || !Mem<u8>(reinterpret_cast<uintptr_t>(e) + kEquipActive))
                continue;
            float o[3] = {};
            acc.gunOrigin(e, o);
            const float reach = acc.gunRange(e);
            unsigned bears = 0;
            for (int i = 0; i < n; ++i)
            {
                const float d[3] = {pts[i][0] - o[0], pts[i][1] - o[1], pts[i][2] - o[2]};
                const bool aimed = cone > 0 && i == 0;
                if (!aimed && reach > 0 && d[0] * d[0] + d[1] * d[1] + d[2] * d[2] > reach * reach)
                    continue;
                if (aimed ? !ConeReaches(acc, e, o, pts[i], cone) : !acc.gunPoints(e, pts[i], tolerance))
                    continue;
                if (counts)
                    ++counts[i];
                if (i < 32)
                    bears |= 1u << i;
            }
            if (each && guns < max)
                each[guns].id = acc.equipId(e), each[guns].bears = bears;
            ++guns;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
    return guns;
}

int GunsCovering(u32 id, const float (*pts)[3], int n, int* counts, float tolerance)
{
    for (int i = 0; i < n; ++i)
        counts[i] = 0;
    const Api& a = GetApi();
    if (!a.ok || !id || !InSpace())
        return -1;
    for (u32 cls : {kClassShip, kClassSolar})
    {
        std::vector<void*> objs;
        Collect(a, cls, Mem<u32>(exe::PlayerSystem), objs);
        for (void* o : objs)
            if (ObjectId(a, o) == id)
                return CoverPoints(o, pts, n, tolerance, counts, nullptr, 0);
    }
    return -1;
}

bool PlayerAimPoint(float out[3])
{
    const uintptr_t hud = InSpace() && exe::TargetableObjects.ok() ? Mem<uintptr_t>(exe::TargetableObjects) : 0;
    if (!hud)
        return false;
    __try
    {
        memcpy(out, reinterpret_cast<const void*>(hud + exe::kHudAimPoint), 3 * sizeof(float));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
    return std::isfinite(out[0]) && std::isfinite(out[1]) && std::isfinite(out[2]);
}

int PlayerGunsBearing(const float (*pts)[3], int n, bool playerAims, GunBearing* out, int max)
{
    void* ship = InSpace() ? PlayerCShip() : nullptr;
    // A gun turned as far as it goes still hits a point within the muzzle cone of its barrel: the shot flies from the barrel's end to the
    // point it is fired at, not along the barrel (Common.dll 0x62998D0, from CEGun::ComputeLaunchInfo_OneBarrel 0x6297870). Only a munition
    // with force_gun_ori follows the barrel: in HDE, beside mines and countermeasures, the forward guns of NPC cruisers and gunboats.
    // The tolerance widens each of two joints, so both at their limit stay inside the cone with its 1 / sqrt(2)
    const float* degrees = Acc().muzzleCone;
    const float cone = degrees && *degrees > 0 && *degrees < 90 ? *degrees * 0.0174533f : 0.0f;
    if (playerAims && cone <= 0) // (which guns are the player's cannot be told: all)
        return 0;
    return ship ? std::max(0, std::min(CoverPoints(ship, pts, n, cone * 0.7071f, nullptr, out, max, playerAims ? cone : 0.0f), max)) : 0;
}

// The arcs kept: one a gun of the ship flown (its sub-object id, its archetype's address), another ship's dropped.
static struct
{
    u32 ship = 0;
    int n = 0;
    struct
    {
        const void* arch;
        GunArc arc;
    } guns[kMostGuns];
} g_arcs;
int PlayerGunArcs(const float* at, GunArc* out, int max)
{
    const Accessors& acc = Acc();
    void* ship = InSpace() ? PlayerCShip() : nullptr;
    const float* degrees = acc.muzzleCone;
    const float cone = degrees && *degrees > 0 && *degrees < 90 ? *degrees * 0.0174533f : 0.0f; // (as PlayerGunsBearing)
    if (!ship || !out || cone <= 0 || !acc.CanWalk() || !acc.gunPoints || !acc.gunOrigin || !acc.equipId || !acc.equipArch || !IsClass(ship, "??_7CShip@@6BCEqObj@@@"))
        return 0;
    const u32 id = PlayerShipId();
    if (id != g_arcs.ship)
        g_arcs.ship = id, g_arcs.n = 0;
    // (the client's own pose: the guns' frames hang on that ship, the server's may be a step behind in a turn)
    float pos[3] = {}, rot[9] = {};
    const bool posed = ClientPose(GetApi(), id, pos, rot) && std::isfinite(rot[0]);
    int n = 0;
    bool asked = false; // (one new gun a call: 64 bearings, each up to 13 questions)
    __try
    {
        EquipWalk walk(ship, kEquipClassGun);
        for (void* e = walk.Next(); e && n < max; e = walk.Next())
        {
            if (!IsClass(e, "??_7CEGun@@6B@"))
                continue;
            const u16 sub = acc.equipId(e);
            const void* arch = acc.equipArch(e);
            int k = 0;
            while (k < g_arcs.n && g_arcs.guns[k].arc.id != sub)
                ++k;
            float o[3] = {};
            acc.gunOrigin(e, o);
            if (k == g_arcs.n || g_arcs.guns[k].arch != arch)
            {
                if (asked || !posed || k >= kMostGuns)
                    continue;
                asked = true;
                GunArc a;
                a.id = sub;
                for (int side = 0; side < 2; ++side)
                    for (int i = 0; i < 32; ++i)
                    {
                        const float turn = (i + 0.5f) * 3.14159265f / 32, ahead = cosf(turn), aside = side ? -sinf(turn) : sinf(turn);
                        float p[3];
                        for (int c = 0; c < 3; ++c) // (rot's columns: starboard, up, aft)
                            p[c] = o[c] + (rot[3 * c] * aside - rot[3 * c + 2] * ahead) * 1000.0f;
                        if (ConeReaches(acc, e, o, p, cone))
                            (side ? a.left : a.right) |= 1u << i;
                    }
                g_arcs.guns[k].arch = arch, g_arcs.guns[k].arc = a;
                if (k == g_arcs.n)
                    ++g_arcs.n;
            }
            out[n] = g_arcs.guns[k].arc;
            out[n++].bears = !at ? -1 : ConeReaches(acc, e, o, at, cone) ? 1 : 0;
        }
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        // (said once: a ship with no gun that turns draws no arc either, and that is no fault)
        if (static bool said = false; !said)
            said = true, Log("space: the guns' arcs did not read (an access violation after %d guns of ship %u): no arcs are drawn", n, id);
        return 0;
    }
    return n;
}

// The game's own fire call on the player's ship (exe::FireLaunchers), the vtable slot verified as ai::UseConsumable does its own.
// Only guns whose own CanFire says yes are named: the call asks the same again, and for a no it would click (no ammunition) or
// put up the "not in cruise" notice. The player locked out (CEqObj +0x190 bit 4, what the game's own fire-all asks): none.
int FireAt(const u16* guns, int n, const float at[3])
{
    constexpr int kSlot = 13; // +0x34 of the IObjRW's sub-object at +4
    const Accessors& acc = Acc();
    void* iobj = InSpace() ? PlayerIObj() : nullptr;
    void* ship = iobj ? PlayerCShip() : nullptr;
    if (n <= 0 || !ship || !IsClass(ship, "??_7CShip@@6BCEqObj@@@") || !acc.CanWalk() || !acc.equipId || !acc.gunCanFire ||
        !exe::FireLaunchers.ok())
        return 0;
    const int excluded = PlayerControlExclusion();
    if (excluded < 0 || (excluded & 4))
        return 0;
    __try
    {
        u8* object = static_cast<u8*>(iobj) + 4;
        void** vtbl = *reinterpret_cast<void***>(object);
        if (!vtbl || !exe::FireLaunchers.is(reinterpret_cast<uintptr_t>(vtbl[kSlot])))
        {
            static bool logged = false;
            if (!logged)
            {
                logged = true;
                Log("space: the fire slot (vtable 13 = %p) is not exe::FireLaunchers: the autopilot's guns stay silent",
                    vtbl ? vtbl[kSlot] : nullptr);
            }
            return 0;
        }
        u16 ready[kMostGuns];
        int fire = 0;
        EquipWalk walk(ship, kEquipClassGun);
        for (void* e = walk.Next(); e && fire < kMostGuns; e = walk.Next())
        {
            if (!IsClass(e, "??_7CEGun@@6B@") || !Mem<u8>(reinterpret_cast<uintptr_t>(e) + kEquipActive))
                continue;
            const u16 id = acc.equipId(e);
            for (int i = 0; i < n; ++i)
                if (guns[i] == id && acc.gunCanFire(e, at) == kGunFires)
                {
                    ready[fire++] = id;
                    break;
                }
        }
        if (fire)
            reinterpret_cast<int(__thiscall*)(void*, const u16*, u32, const float*, int)>(vtbl[kSlot])(object, ready, fire, at, -1);
        return fire;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}

// Debug `gunpoint`: each active player gun's own verdict on a world point - CEGun::CanPointAt (its joint limits),
// CanFire (the game's FireResult, FLHookSDK Enums: 9 success, 5 gun angle, 4 power, 2 refire, 6 cruise), the distance against its munition's reach, the hardpoint
// (on the M13 generators / a Nomad battleship not every gun fired - probe before a fix).
static const char* FireResultName(int r)
{
    static const char* const n[] = {"destroyed", "disabled", "refire", "ammo", "power", "angle", "cruise", "lane", "cloak", "ok"};
    return r >= 0 && r <= 9 ? n[r] : "?";
}
static const char* GunPointRaw(const float pt[3], char* buf, int size)
{
    const Accessors& acc = Acc();
    void* ship = InSpace() ? PlayerCShip() : nullptr;
    if (!acc.CanWalk() || !acc.gunPoints || !acc.gunOrigin || !acc.gunRange || !acc.gunCanFire || !ship)
        return "gunpoint: not in space or the CEGun exports are missing";
    int used = sprintf_s(buf, size, "gunpoint at %.0f,%.0f,%.0f\n", pt[0], pt[1], pt[2]);
    __try
    {
        EquipWalk walk(ship, kEquipClassGun);
        for (void* e = walk.Next(); e && used < size - 200; e = walk.Next())
        {
            if (!IsClass(e, "??_7CEGun@@6B@"))
                continue;
            float o[3] = {};
            acc.gunOrigin(e, o);
            const float d[3] = {pt[0] - o[0], pt[1] - o[1], pt[2] - o[2]};
            const char* hp = Mem<const char*>(reinterpret_cast<uintptr_t>(e) + kExternalHardpoint);
            const float* aim = reinterpret_cast<const float*>(reinterpret_cast<uintptr_t>(e) + kGunTargetPoint); // from its origin
            const int w = _snprintf_s(buf + used, size - used, _TRUNCATE,
                                      "%s active=%d point=%d point5deg=%d fire=%s dist=%.0f reach=%.0f aims=%.0f,%.0f,%.0f\n",
                                      hp && !IsBadStringPtrA(hp, 32) ? hp : "-",
                                      Mem<u8>(reinterpret_cast<uintptr_t>(e) + kEquipActive) ? 1 : 0, acc.gunPoints(e, pt, 0) ? 1 : 0,
                                      acc.gunPoints(e, pt, 0.087f) ? 1 : 0, FireResultName(acc.gunCanFire(e, pt)),
                                      sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), acc.gunRange(e), aim[0] + o[0], aim[1] + o[1],
                                      aim[2] + o[2]);
            if (w <= 0)
                break;
            used += w;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return "gunpoint: fault";
    }
    return buf;
}
int GunFireAt(const float pt[3], GunFire* out, int max)
{
    const Accessors& acc = Acc();
    void* ship = InSpace() ? PlayerCShip() : nullptr;
    if (!acc.CanWalk() || !acc.gunRange || !acc.gunCanFire || !ship || !out)
        return 0;
    int n = 0;
    __try
    {
        EquipWalk walk(ship, kEquipClassGun);
        for (void* e = walk.Next(); e && n < max; e = walk.Next())
        {
            if (!IsClass(e, "??_7CEGun@@6B@"))
                continue;
            GunFire& g = out[n++];
            const char* hp = Mem<const char*>(reinterpret_cast<uintptr_t>(e) + kExternalHardpoint);
            if (hp && !IsBadStringPtrA(hp, 32))
                strncpy_s(g.hardpoint, hp, _TRUNCATE);
            g.reach = acc.gunRange(e);
            g.fire = acc.gunCanFire(e, pt);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return n;
}

std::string GunPointReport(const float pt[3])
{
    char buf[2048];
    return GunPointRaw(pt, buf, sizeof buf);
}

int PlayerCountermeasures()
{
    Weapon buf[4];
    const int n = InSpace() ? ReadWeapons(PlayerCShip(), buf, 4, 1 << 6) : 0; // EquipmentClass CM
    // Every mounted dropper counts by its ammo: the equip "active" flag reads 0 for droppers and launchers (guns 1) -
    // filtering on it made this -1 with a dropper of 28 aboard, and no countermeasure was ever dropped (M04 West Point
    // deaths to missiles, 20 Oct 2026; `equipall`).
    int ammo = -1;
    for (int i = 0; i < n; ++i)
        ammo = std::max(ammo, 0) + std::max(0, buf[i].ammo);
    return ammo;
}

int PlayerMines()
{
    // As the countermeasures: every mounted dropper by its ammo (the "active" flag reads 0 for droppers). FLHookSDK
    // EquipmentClass Mine = 1 << 5 (CM 1 << 6, Gun 1 << 7).
    Weapon buf[4];
    const int n = InSpace() ? ReadWeapons(PlayerCShip(), buf, 4, 1 << 5) : 0;
    int ammo = -1;
    for (int i = 0; i < n; ++i)
        ammo = std::max(ammo, 0) + std::max(0, buf[i].ammo);
    return ammo;
}

int PlayerDroppers(bool mines, Weapon* out, int max)
{
    return InSpace() && out && max > 0 ? ReadWeapons(PlayerCShip(), out, max, mines ? 1 << 5 : 1 << 6) : 0;
}

// CShip::get_farthest_active_gun_range on any ship (SEH: trivially destructible locals only): 1 true, 0 false, -1 a fault
typedef bool(__fastcall* FarthestGunFn)(void* ship, void* edx, float* range);
static int CallGunRange(FarthestGunFn fn, void* ship, float& range)
{
    __try
    {
        return fn(ship, nullptr, &range) ? 1 : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
}

bool GunReach(u32 id, GunReachRead& out)
{
    static const FarthestGunFn fn =
        reinterpret_cast<FarthestGunFn>(GetProcAddress(GetModuleHandleA("common.dll"), "?get_farthest_active_gun_range@CShip@@QBE_NAAM@Z"));
    out = GunReachRead();
    const Api& a = GetApi();
    if (!a.ok || !id || !InSpace())
        return false;
    void* ship = ClientFind(a, id, true);
    if (ship)
    {
        float r = 0;
        if (fn && IsClass(ship, "??_7CShip@@6BCEqObj@@@") && CallGunRange(fn, ship, r) == 1 && std::isfinite(r) && r > 0)
            out.game = r;
        constexpr int kMost = 64; // (a battleship that is a solar carries 15 turrets)
        Weapon w[kMost];
        const int n = ReadWeapons(ship, w, kMost);
        for (int i = 0; i < n; ++i)
        {
            const float reach = w[i].muzzleVelocity * w[i].lifetime;
            if (w[i].active && !w[i].homing && std::isfinite(reach) && reach > 0)
                out.all = std::max(out.all, reach), ++out.guns;
        }
    }
    ClientRelease(a, ship);
    return out.game > 0 || out.all > 0;
}
} // namespace space
