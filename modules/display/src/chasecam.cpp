// The chase camera (chasecam.h; the rules in core\game\chase_rules.h).
#include "chasecam.h"

#include "chase_trial.h"
#include "fldll.h"
#include "flexe.h"
#include "game/chase_rules.h"
#include "game/ride_read.h"
#include "hook.h"
#include "hud_bus.h"
#include "log.h"
#include "settings_bus.h"
#include "viewfit_rules.h"

extern "C" const SettingsBus* flv_settings_bus(); // core\settings_bus.cpp
extern "C" const HudBus* flv_hud_bus();           // core\hud_bus.cpp

namespace chasecam
{
namespace
{
using chaserules::Vec;
// bool thiscall(chase camera, float out[12] the view's axes by columns and its place, float dt, bool reset) ret 0Ch
typedef bool(__fastcall* SolveFn)(u8* cam, void* edx, float* out, float dt, bool reset);
SolveFn g_orig = nullptr;
chaserules::Watch g_watch; // another mod holds the camera: nothing is written until it lets go
int g_fit = 0, g_motion = 0; // the settings; the motion 0 off, 1 calm, 2 full
chaserules::Share g_fitIn, g_motionIn;

// the rest: the ship's own offset (camera_offset, +0x140) as the attach copied it, and what stands there instead (g_isPut)
float g_own[3] = {}, g_put[3] = {};
bool g_isPut = false;
float g_crown = chaserules::kCrown;

// the swing's two numbers as the last attach was called with them: found changed in an update, another mod paces it (Paced)
chaserules::Pace g_swing = {0, 0};
bool g_paced = false;

chaserules::State g_state;
float g_left[3] = {}; // the place left in the camera, to see whether it still stands at the next frame
bool g_leftSet = false;
float g_wide = 0; // the half-angle FLvibed left in the camera, 0 = its own stands
float g_restOwn = 0, g_restPut = 0; // the same of its resting angle, in a jump's tunnel alone (Widen); g_restOwn 0: nothing is put
u8** g_jumpShake = nullptr; // the ship's jump effect while its shake is FLvibed's (Solved)

// What the last frames leave for the next reading of the causes.
struct Past
{
    float speed = -1;     // -1 = none: the next frame starts the speed's change anew
    float change = 0;     // its change
    float vel[3] = {};    // the ship's velocity (m/s, the world's axes)
    float sudden[3] = {}; // its change over the last few frames past what engines do, fading (kSudden)
    float knock = 0;      // s left in which a change of it is a knock's
    float blind = 0;      // a hit with no report of its side, since the layers last stepped
    float hull = 1, guard = 0; // the hull and the shield that stood, parts of a whole one
    float took[2] = {};   // what of them the last moment took, hull and shield, fading (kTook)
    Vec hit;              // the hits reported whose damage has not come yet, their ways
    bool hull1 = false;   // ... the hull was hit
    float waits = 0;      // s they still wait for it (kTells)
    Vec thrown;           // what a knock has thrown the ship by so far: what it broke comes after and counts on it
    float aim[3] = {}, aimed = 0; // the point aimed at and how much longer it counts as one (s; kAimed)
    u32 hits = 0;         // the last hit report read
    bool set = false;     // what is below and `vel`, `hits`, `hull`, `guard` were read at the last frame: a change of them is one
    bool lane = false, cruise = false, shield = false;
    u32 ring = 0;
    float laneSpeed = 0;
    bool laneEnds = false; // the lane takes its speed off the ship: the last ring is near or the ride was cut
    bool slows = false, left = false; // ... and that was told (kLeave): its slowing, its end
    float ringAge = 0;                // s since a ring was passed
    int jump = 0; // its state (rideread::Jump)
    Vec blow[chaserules::kBlows]; // come since the camera's life last stepped
} g_past;
// A knock: what the ship's velocity changes by around a bump's or a blast's report, this long before and after it (s; the physics' step and
// the report come in either order), less what its engines can have done to it. All of it in the ship's own speeds: full ones a second for its engine, cruise
// ones for a cruise let go (the hardest measured, 1370 m/s a second from 300).
constexpr float kSudden = 0.03f, kKnockFor = 0.08f, kTook = 0.05f, kEngineFull = 17.5f, kEngineCruise = 4.7f;
constexpr float kTells = 0.025f;   // s: a hit's damage is in the ship's state one step after its report (measured, 145 hits in two flights, 20 Dec 2026)
constexpr float kAimed = 0.1f;     // s
constexpr float kCrash = 0.375f;  // of its full speed a knock threw the ship by in one frame: a collision the camera does not run up after (chaserules::kOutWideNine)
constexpr float kLeftEarly = 0.6f; // of the speed it has a second, as the lane takes it off: more is the ride's end, less its slowing before it (.3 at most)
constexpr float kRingJust = 0.05f; // s: the end comes with a ring (its last), or on its own (cut short)
constexpr float kLaneFalls = 0.1f; // of its top speed a second: a lane that loses more is ending (the game takes all of it in a second)

// The ship's own marks on the line of speed, read again now and then: equipment changes at a base, a mod's numbers with the ship.
chaserules::Marks g_marks;
float g_marksAge = -1; // s; under 0: not read for this ship
constexpr float kMarksFor = 1;
void MarksOf(void* ship, float dt, bool reset)
{
    static bool said = false;
    g_marksAge = reset || g_marksAge < 0 ? kMarksFor : g_marksAge + dt;
    if (g_marksAge < kMarksFor)
        return;
    g_marksAge = 0;
    const rideread::Tops t = rideread::TopsOf(ship);
    if (!(t.full > 1))
    {
        if (!said)
            Log("chase camera: the ship's top speeds could not be read: the original fighters' stand in");
        said = true, g_marks = chaserules::Marks();
        return;
    }
    const chaserules::Marks m = {t.reverse > 1 ? t.reverse : t.full, t.full, t.burner, t.cruise, t.lane};
    if (memcmp(&m, &g_marks, sizeof(m)) != 0)
        Log("chase camera: the ship's marks: reverse %.0f, full throttle %.0f, afterburner %.0f, cruise %.0f, trade lane %.0f m/s", m.reverse, m.full, m.burner, m.cruise, m.lane);
    g_marks = m;
}

struct Seen // (the verb's)
{
    float fit, motion; // how much of each setting stands
    float x, y, ahead, rx, ry, half;
    Vec moved;
    chaserules::In in;
    float lane;          // m/s, 0 outside one
    int jump;            // its state
    chaserules::Out out; // what its causes make of it
    float steps, push;   // the line and the push as they stand
    chaserules::Rim rim; // a jump tunnel's open back
    unsigned knocks, shots, rings, blind; // counted since the start
    Vec hit;             // the way the last hit pushed
    float hull, guard, lean, took; // what stands of both; where the lean has been carried to; the part the last hit took
} g_seen;

template <class T> T& At(u8* p, int o) { return *reinterpret_cast<T*>(p + o); }
// A reading that fails gives no cause, never a false one; the log has the first of each.
void Failed(bool& said, const char* what)
{
    if (!said)
        Log("chase camera: %s could not be read: the camera goes without it", what);
    said = true;
}

int Read(const SettingsBus* bus, const char* key, int most)
{
    char v[32];
    return bus->Get("Controller", key, v, sizeof(v)) ? std::clamp(atoi(v), 0, most) : 0;
}
void Settings()
{
    const SettingsBus* bus = flv_settings_bus(); // (read each time: the ini's load and the debug `set` do not move its change counter)
    if (!bus)
        return;
    g_fit = Read(bus, "camera_fit", 1), g_motion = Read(bus, "camera_motion", 2);
    chasetrial::Turn(g_fit, g_motion);
}

// What the solver works with: the watched ship's place, axes (columns right, up, back), speed, turn and box, and how it travels.
struct Facts
{
    float pos[3], rot[9], vel[3], turn[3], mn[3], mx[3];
    float aim[3]; // where the guns are aimed, a world point
    bool aims;
    u8* hit;     // the ship object's byte of the hits not yet shown (kHitHull, kHitShield)
    u8** effect; // and its jump effect's place (Solved)
    void* ship;
    bool shield; // it stands
    float hull, guard; // the hull and the shield, parts of a whole one
    rideread::Ride ride;
    rideread::Jump jump;
};
constexpr int kHitByte = 0x18C; // set by the ship's slot 105 (0x545ED0), taken by the camera's shake (0x51DB00)
constexpr u8 kHitHull = 1, kHitShield = 2;
hk::Virtual g_extents{"common.dll", "??_7CShip@@6BCEqObj@@@", "?get_surface_extents@CObject@@UBE_NAAVVector@@0@Z"};
bool ReadShip(u8* cam, Facts& f)
{
    f.aims = f.shield = false, f.hit = nullptr, f.ship = nullptr;
    static bool said = false;
    __try
    {
        u8* held = At<u8*>(cam, 0xC0); // the watched object's Watchable, 8 into it (0x518F29)
        if (!held || held == reinterpret_cast<u8*>(8))
            return false;
        u8* obj = held - 8;
        const auto pos = dll::ObjGetPosition.get<dll::ObjRefFn>(obj);
        const auto rot = dll::ObjGetOrientation.get<dll::ObjRefFn>(obj);
        const auto vel = dll::ObjGetVelocity.get<dll::ObjVectorFn>(obj);
        const auto turn = dll::ObjGetAngularVelocity.get<dll::ObjVectorFn>(obj);
        const auto cobj = dll::ObjCobject.get<dll::ObjCobjectFn>(obj);
        void* ship = cobj ? cobj(obj) : nullptr;
        if (!pos || !rot || !vel || !turn || !ship || !hk::IsExportedClass(ship, "common.dll", "??_7CShip@@6BCEqObj@@@"))
            return false;
        typedef bool(__thiscall * ExtentsFn)(void*, float*, float*);
        const ExtentsFn ext = g_extents.get<ExtentsFn>(ship);
        if (!ext || !ext(ship, f.mn, f.mx))
            return false;
        memcpy(f.pos, pos(obj), sizeof(f.pos));
        memcpy(f.rot, rot(obj), sizeof(f.rot));
        vel(obj, f.vel);
        turn(obj, f.turn);
        const uintptr_t hud = exe::TargetableObjects.ok() ? Mem<uintptr_t>(exe::TargetableObjects) : 0;
        if (hud)
            memcpy(f.aim, reinterpret_cast<const void*>(hud + exe::kHudAimPoint), sizeof(f.aim)), f.aims = std::isfinite(f.aim[0] + f.aim[1] + f.aim[2]);
        f.hit = obj + kHitByte, f.effect = reinterpret_cast<u8**>(obj + rideread::kJumpEffect), f.ship = ship, f.jump = rideread::JumpOf(obj);
        float most = 0, stands = 0;
        if (exe::ShieldLevels.ok())
            hk::Call<void(__cdecl*)(void*, float*, float*, u8*)>(exe::ShieldLevels, ship, &most, &stands, nullptr);
        f.shield = stands > 0, f.guard = most > 0 && std::isfinite(stands / most) ? std::clamp(stands / most, 0.0f, 1.0f) : 0.0f;
        const auto health = rideread::Common().health;
        f.hull = health ? std::clamp(health(ship), 0.0f, 1.0f) : 1.0f;
        float all = f.mx[0] - f.mn[0] + f.mx[1] - f.mn[1] + f.mx[2] - f.mn[2];
        for (int i = 0; i < 9; ++i)
            all += f.rot[i] + (i < 3 ? f.pos[i] + f.vel[i] + f.turn[i] : 0.0f);
        return f.mx[0] > f.mn[0] && f.mx[1] > f.mn[1] && f.mx[2] > f.mn[2] && std::isfinite(all);
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) // (a bad pointer only; anything else reaches the crash log)
    {
        Failed(said, "the ship");
        return false;
    }
}
// The hits the game would answer with white noise on the view's axis (so on the aim, and by the frame: three times as short at 180 a second):
// taken before its solver, they are kShot and kGlance. Nothing but that shake reads the two bits (the game's damage indicator, its sounds and
// FLvibed's own cues and rumble hang on the reports, uihooks.h); asked for only with `camera_motion` on.
u8 TakeHits(const Facts& f)
{
    if (!exe::ShipMunitionHit.ok() || !exe::CameraShake.ok()) // (the byte's writer and its reader: without both this is not the exe whose ships hold it there)
        return 0;
    static bool said = false;
    __try
    {
        const u8 hit = *f.hit & (kHitHull | kHitShield);
        if (hit)
            *f.hit &= ~(kHitHull | kHitShield);
        return hit;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) // (a bad pointer only; anything else reaches the crash log)
    {
        Failed(said, "the hits on the ship");
        return 0;
    }
}

// A world vector in the view `m` (columns right, up, back).
Vec InView(const float* m, float x, float y, float z)
{
    return {m[0] * x + m[3] * y + m[6] * z, m[1] * x + m[4] * y + m[7] * z, -(m[2] * x + m[5] * y + m[8] * z)};
}
Vec InView(const float* m, const float* v) { return InView(m, v[0], v[1], v[2]); }
// The view turned about its own place, to the right (`side` 0) or up (1).
void Turned(float* m, int side, float degrees)
{
    const float c = std::cos(degrees / 57.29578f), s = std::sin(degrees / 57.29578f);
    for (int i = 0; i < 3; ++i)
    {
        const float a = m[3 * i + side], back = m[3 * i + 2];
        m[3 * i + side] = a * c + back * s, m[3 * i + 2] = back * c - a * s;
    }
}

// The view rolled about its own axis, to the right: its up leans to its right, what it shows turns the other way about the crosshair.
void Rolled(float* m, float degrees)
{
    const float c = std::cos(degrees / 57.29578f), s = std::sin(degrees / 57.29578f);
    for (int i = 0; i < 3; ++i)
    {
        const float right = m[3 * i], up = m[3 * i + 1];
        m[3 * i] = right * c - up * s, m[3 * i + 1] = up * c + right * s;
    }
}

// The screen at the camera's own resting angle (+0xC8, half, degrees), whatever the angle of this moment (+0x98) is.
bool Screen(u8* cam, chaserules::View& v)
{
    const float cx = At<float>(cam, 0x68), cy = At<float>(cam, 0x6C), sy = At<float>(cam, 0x7C); // the projection's centre and scale, pixels (fl.h CameraView)
    const float own = At<float>(cam, 0xC8), now = At<float>(cam, 0x98);
    if (!(cx > 0 && cy > 0 && std::fabs(sy) > 1 && own > 1 && own < 89 && now > 1 && now < 89))
        return false;
    v.tan = 2 * cy / std::fabs(sy) * std::tan(own / 57.29578f) / std::tan(now / 57.29578f);
    v.half = cx / (2 * cy), v.low = g_crown - 0.5f - chaserules::kOver;
    return std::isfinite(v.tan) && v.tan > 0.05f;
}
// The box's middle in the ship's axes, its half sizes in the view (null: in the ship's own axes).
void Box(const Facts& k, const float* view, float mid[3], chaserules::Ship& s)
{
    for (int i = 0; i < 3; ++i)
        mid[i] = (k.mn[i] + k.mx[i]) / 2;
    const float half[3] = {(k.mx[0] - k.mn[0]) / 2, (k.mx[1] - k.mn[1]) / 2, (k.mx[2] - k.mn[2]) / 2};
    for (int a = 0; a < 3; ++a)
        s.half[a] = view ? InView(view, k.rot[a] * half[a], k.rot[3 + a] * half[a], k.rot[6 + a] * half[a])
                         : Vec{a == 0 ? half[0] : 0, a == 1 ? half[1] : 0, a == 2 ? half[2] : 0};
}
// The ship as the game's offset `off` shows it at rest: the camera at the cockpit's point and the offset, both in the ship's axes (0x51929F).
chaserules::Ship AtRest(u8* cam, const Facts& k, const float off[3])
{
    chaserules::Ship s;
    float mid[3];
    Box(k, nullptr, mid, s);
    s.mid = {mid[0] - At<float>(cam, 0x100) - off[0], mid[1] - At<float>(cam, 0x104) - off[1], At<float>(cam, 0x108) + off[2] - mid[2]};
    return s;
}

// The crown of HUD 2's arch as it publishes it each frame (shares of the screen's height); hidden, or another HUD: where it last stood, so
// the ship does not move as the HUD goes. Eased in half a second: a size changed on the options page shows as a drift, not a jump.
void Crown(float dt, bool reset)
{
    HudLayout l;
    const HudBus* bus = flv_hud_bus();
    if (!bus || !bus->ReadLayout || !bus->ReadLayout(&l) || !l.active || !(l.context.y1 > l.context.y0) || !(l.context.y0 > 0.7f && l.context.y0 < 1))
        return;
    g_crown += (l.context.y0 - g_crown) * (reset ? 1 : 1 - std::exp(-std::max(dt, 0.0f) / 0.5f));
}

// The rest goes in before the solver, where the ship's own offset stands: the swing then works on it as on any ship's. `share` 0: the ship's
// own back. Nothing is written where the same stands.
void PutRest(u8* cam, const Facts* k, const chaserules::View& v, float share)
{
    float* at = &At<float>(cam, 0x140);
    if (!g_isPut || memcmp(at, g_put, sizeof(g_put)) != 0) // (the attach has copied the ship's)
        memcpy(g_own, at, sizeof(g_own)), g_isPut = false;
    float want[3] = {g_own[0], g_own[1], g_own[2]};
    if (k && share > 0)
    {
        const chaserules::Stand s = chaserules::Rest(AtRest(cam, *k, g_own), v, g_crown);
        if (std::isfinite(s.up + s.back))
            want[1] += s.up * share, want[2] += s.back * share;
    }
    if (memcmp(at, want, sizeof(want)) != 0)
        memcpy(at, want, sizeof(want));
    memcpy(g_put, want, sizeof(g_put)), g_isPut = memcmp(want, g_own, sizeof(want)) != 0;
}

// The camera's own resting angle again, where it still stands as Widen left it (a system's change reads the cameras anew).
void RestAgain(u8* cam)
{
    if (g_restOwn != 0 && At<float>(cam, 0xC8) == g_restPut)
        At<float>(cam, 0xC8) = g_restOwn;
    g_restOwn = 0;
}
// The view's angle, `part` wider in its tangent; 0 = the camera's own back. A camera whose angle another one moves now is left. `tunnel`: in a jump the
// game's draw puts the camera back to its resting angle before the tunnel and the ship (0x51C252), so for this frame that is the wide one too; the next call
// of the solver gives it back first (RestAgain, in Hook), and so does the camera's leaving (Leave).
void Widen(u8* cam, float part, bool tunnel = false)
{
    float& half = At<float>(cam, 0x98);
    const float own = At<float>(cam, 0xC8);
    if (!exe::CamSetFovX.ok() || !(own > 1 && own < 89) || (half != own && half != g_wide))
    {
        g_wide = 0;
        return;
    }
    const float want = std::fabs(part) > 1e-4f ? std::min(std::atan(std::tan(own / 57.29578f) * (1 + part)) * 57.29578f, std::max(own, chaserules::kWidest)) : own;
    if (want != half)
        hk::Call<void(__thiscall*)(void*, float)>(exe::CamSetFovX, cam, want);
    g_wide = want != own ? half : 0;
    if (tunnel && g_wide != 0)
        g_restOwn = own, g_restPut = At<float>(cam, 0xC8) = half;
}
// Another view takes over, or the flight ends: the solver is not called again until the chase view is back, so both angles are the camera's own now.
typedef void(__fastcall* LeaveFn)(u8* cam, void* edx);
LeaveFn g_origLeave = nullptr;
void __fastcall Leave(u8* cam, void* edx)
{
    RestAgain(cam);
    if (g_wide != 0)
        Widen(cam, 0);
    g_origLeave(cam, edx);
}

// The blows since the last frame: what threw the ship and what hit it, from the game's own reports; what took or left it, from its state.
void Blows(const Facts& f, const float* view, u8 hit, float dt)
{
    using namespace chaserules;
    Past& p = g_past;
    HitReport reports[8];
    int n = 0;
    const u32 last = uihooks::PlayerHitsSince(p.hits, reports, static_cast<int>(std::size(reports)), &n);
    const bool was = p.knock > 0, set = p.set;
    const auto blow = [&p](Cause c) -> Vec& { return p.blow[c - kValues]; };
    if (!set) // (what came before this camera is over)
        n = 0;
    p.hits = last, p.set = true;

    // Each round, missile and blast with its own side: the report's point is the contact less 1000 times the round's velocity (a blast: its middle), so from
    // there to the ship is the way it pushes. Hull or shield: the game's bits, or whether a shield stands. The game sets the bits in the same call that makes the
    // report (0x545ED0), which is missing only with no damage indicator there ([0x674A10] null): then the burst of the shake, and no way to go.
    const Cause where = (hit ? (hit & kHitHull) != 0 : !f.shield) ? kShot : kGlance;
    // What it took, a part of the whole hull or shield: how hard it is felt (SeverityOf), whatever weapon or mod it came from.
    const float before[2] = {p.hull, p.guard}, stands[2] = {f.hull, f.guard};
    float lost = 0;
    for (int i = 0; i < 2; ++i)
    {
        const float less = set ? std::max(before[i] - stands[i], 0.0f) : 0.0f;
        p.took[i] = p.took[i] * std::exp(-dt / kTook) + less, lost += less;
    }
    p.hull = f.hull, p.guard = f.guard;
    bool told = false;
    p.knock -= dt;
    Vec from;
    for (int i = 0; i < n; ++i)
    {
        const HitReport& r = reports[i];
        if (r.kind == 2 || r.via == 2)
            p.knock = kKnockFor;
        if (r.kind == 2)
            continue;
        const Vec to = InView(view, f.pos[0] - r.point[0], f.pos[1] - r.point[1], f.pos[2] - r.point[2]);
        const float away = Length(to);
        if (!std::isfinite(away) || away < 0.1f)
            continue;
        from.x += to.x / away, from.y += to.y / away, from.z += to.z / away;
        told = true, ++g_seen.shots, g_seen.hit = {to.x / away, to.y / away, to.z / away};
    }
    // (several before their damage is seen: it is one, and so are they)
    if (told)
    {
        if (p.waits <= 0)
            p.hit = Vec(), p.hull1 = false, p.waits = kTells;
        p.hit.x += from.x, p.hit.y += from.y, p.hit.z += from.z, p.hull1 |= where == kShot;
    }
    else if (p.waits > 0)
        p.waits -= dt;
    if (const float sum = Length(p.hit); sum > 0.01f && (lost > 0 || p.waits <= 0))
    {
        const Cause at = p.hull1 ? kShot : kGlance;
        g_seen.took = std::max(p.took[0], p.took[1]);
        const float much = SeverityOf(g_seen.took) / sum;
        Vec& b = blow(at);
        b.x += p.hit.x * much, b.y += p.hit.y * much, b.z += p.hit.z * much;
        p.hit = Vec(), p.waits = 0, p.took[0] = p.took[1] = 0;
    }
    if (hit && !told)
        p.blind = 1, ++g_seen.blind;
    float now[3] = {}, size = 0;
    for (int a = 0; a < 3; ++a)
    {
        now[a] = set && f.ride.ok && !f.ride.lane && !p.lane ? f.vel[a] - p.vel[a] : 0.0f;
        size += now[a] * now[a], p.vel[a] = f.vel[a];
    }
    size = std::sqrt(size);
    const float full = std::max(g_marks.full, 1.0f), engines = std::max(kEngineFull * full, kEngineCruise * g_marks.cruise) * dt;
    const float past = size > engines ? 1 - engines / size : 0.0f, keep = std::exp(-dt / kSudden);
    for (int a = 0; a < 3; ++a)
        now[a] *= past, p.sudden[a] = p.sudden[a] * keep + now[a];
    if (p.knock > 0)
    {
        const Vec d = InView(view, was ? now : p.sudden); // (a knock's first frame takes what came just before its report)
        // (what it broke counts beside how hard it threw; it comes after, so it counts on all that the knock has thrown so far)
        const float broke = std::min(2 * lost, 0.6f);
        if (!was)
            p.thrown = Vec();
        p.thrown.x += d.x, p.thrown.y += d.y, p.thrown.z += d.z;
        Vec& b = blow(kKnock);
        b.x += (d.x + p.thrown.x * broke) / full, b.y += (d.y + p.thrown.y * broke) / full, b.z += (d.z + p.thrown.z * broke) / full;
        g_seen.knocks += !was;
    }
    if (set && p.shield && !f.shield)
        blow(kBreak).z = 1;
    if (set && f.ride.ok)
    {
        if (f.ride.cruise && !p.cruise)
            blow(kFire).z = 1;
        if (f.ride.lane && !p.lane)
            blow(kGrip).z = 1;
        if (f.ride.lane && p.lane && f.ride.ring != p.ring && p.ring)
            blow(kRing).z = 1, ++g_seen.rings;
    }
    if (set && f.jump.state != p.jump)
    {
        if (f.jump.state == 2 || f.jump.state == 3)
            blow(kFling).z = p.jump == 2 ? 0.45f : 1.0f;
        // (the ship has come to a stop: the second of the way out, state 4, is In::pull's)
        if (p.jump >= 2 && p.jump <= 4 && (f.jump.state == 5 || f.jump.state == 0))
            blow(kArrive).z = 1;
    }
    p.shield = f.shield, p.cruise = f.ride.cruise, p.lane = f.ride.lane, p.ring = f.ride.lane ? f.ride.ring : 0, p.jump = f.jump.state;
}

// The causes as they stand: one reading each.
void Causes(chaserules::In& in, const Facts& f, const float* out, u8 hit, float dt, bool reset)
{
    using namespace chaserules;
    Past& p = g_past;
    if (reset) // (a load, a launch, a view change: what came before is over)
        p = Past();
    const bool was = p.lane, same = was == f.ride.lane, cruised = p.cruise; // (a lane takes and leaves the ship with a step of its velocity that is no brake)
    MarksOf(f.ship, dt, reset);
    Blows(f, out, hit, dt);
    in.marks = g_marks, in.strength = g_motion == 1 ? kCalm : 1.0f;
    in.size = SizeOf((f.mx[0] - f.mn[0]) / 2, (f.mx[1] - f.mn[1]) / 2, (f.mx[2] - f.mn[2]) / 2);
    const rideread::Way way = f.jump.state == 0 ? rideread::WayOf(f.ship, f.pos) : rideread::Way();
    in.pull = f.jump.state == 0 || f.jump.state == 1 ? PullOf(way.left, g_marks.full, way.gate, f.jump.state == 1 ? f.jump.part : -1.0f) : f.jump.state == 4 ? 1 - HomeOf(f.jump.part) : f.jump.state < 4 ? 1.0f : 0.0f;
    in.value[kGather] = f.jump.state == 1 ? f.jump.part : 0.0f;
    in.value[kTunnel] = f.jump.state == 2 || f.jump.state == 3 ? 1.0f : 0.0f;
    in.fall = f.jump.state == 2 ? f.jump.part : f.jump.state == 3 ? 1.0f : -1.0f; // (past the flash, state 3, the fall holds: OW 2442)
    in.value[kRough] = f.jump.hole ? in.value[kTunnel] : 0.0f;
    if (!f.ride.ok) // (whether a lane moves the ship is not known: its velocity would read as a hard brake there)
    {
        p.speed = -1, p.change = 0;
        return;
    }
    if (f.ride.lane)
        Flight(in, InView(out, -f.rot[2] * f.ride.laneSpeed, -f.rot[5] * f.ride.laneSpeed, -f.rot[8] * f.ride.laneSpeed));
    else
        Flight(in, InView(out, f.vel));
    const Vec turn = InView(out, f.turn); // (about the view's up: to the left; about its right: up)
    in.value[kTurn] = -turn.y * 57.29578f, in.value[kClimb] = turn.x * 57.29578f;
    const bool rides = f.ride.lane || f.jump.state != 0;
    if (!rides)
    {
        const Vec slip = InView(f.rot, f.vel); // (in the ship's own axes)
        in.value[kSlip] = slip.x / std::max(g_marks.full, 1.0f), in.value[kLift] = slip.y / std::max(g_marks.full, 1.0f);
    }
    // (a knock's own change of speed is the jerk's: told twice, the camera would run up on a ship it was just thrown back from. A jump's is the game's
    // alone: a hole stops the ship from 80 m/s in the picture that takes it, a brake that would undo the throw. So is a lane's)
    const bool crash = p.knock > 0 && Length(p.blow[kKnock - kValues]) > kCrash;
    if (reset || p.speed < 0 || p.knock > 0 || f.jump.state != 0 || f.ride.lane)
        p.change = 0;
    else if (same)
        p.change = PushOf(p.change, in.speed - p.speed, dt);
    p.speed = in.speed, in.change = p.change;
    const float lost = f.ride.lane && was ? p.laneSpeed - f.ride.laneSpeed : 0.0f;
    p.laneEnds = f.ride.lane && (lost > kLaneFalls * g_marks.lane * dt || (p.laneEnds && lost >= 0)), p.laneSpeed = f.ride.laneSpeed;
    if (f.jump.state >= 1 && f.jump.state <= 4)
        in.speed = -1; // (the jump has the ship and sets its speed by hand: the line stays where the way in left it)
    const bool ends = p.laneEnds || (was && !f.ride.lane);
    // (a whole ride: a ring before its last it begins to slow, 2500 to 400 in 6.5 s; at the last the rest goes in .9 s. One the player leaves, or a cut one, loses
    // all of it in a second with no ring passed, 0x062C19D0's state 4)
    p.ringAge = p.blow[kRing - kValues].z > 0 ? 0.0f : p.ringAge + dt;
    const bool gone = ends && (!f.ride.lane || lost > kLeftEarly * (lost + f.ride.laneSpeed) * dt);
    if (gone && !p.left)
        p.blow[kLeave - kValues].z = p.ringAge < kRingJust ? 1.0f : kCutShort;
    else if (ends && !p.slows)
        p.blow[kLeave - kValues].z = kSlows;
    p.left = gone || (p.left && f.ride.lane), p.slows = ends || (p.slows && f.ride.lane);
    in.out = ends || f.jump.state == 5 || p.blow[kArrive - kValues].z > 0, in.crash = crash;
    in.eased = cruised && !f.ride.cruise && !f.ride.cut && !f.ride.off && !rides && p.knock <= 0;
    // (a world point the game works out from the cursor; one that stands still as the ship flies is an old one: a pad that aims at nothing)
    p.aimed = f.aims && memcmp(p.aim, f.aim, sizeof(f.aim)) != 0 ? kAimed : p.aimed - dt;
    if (f.aims)
        memcpy(p.aim, f.aim, sizeof(p.aim));
    if (f.aims && p.aimed > 0 && !rides)
        in.value[kAim] = Off(InView(out, f.aim[0] - out[9], f.aim[1] - out[10], f.aim[2] - out[11]), &in.side[kAim]);
    in.chargeTime = f.ride.chargeTime;
    in.value[kCharge] = f.ride.charge, in.value[kCruise] = f.ride.cruise, in.value[kLane] = f.ride.lane ? StepsOf(f.ride.laneSpeed, in.marks) : 0.0f;
    in.value[kBurner] = f.ride.burner, in.value[kKilled] = f.ride.off;
}

void Place(u8* cam, float* out, const Facts& f, const chaserules::View& v, u8 hit, const chaserules::Ship& rest, float dt, bool reset, float fit, float share)
{
    chaserules::In in;
    float part = 0;
    if (g_motionIn.at > 0 || chasetrial::kOn)
    {
        Causes(in, f, out, hit, dt, reset);
        std::copy(std::begin(g_past.blow), std::end(g_past.blow), in.blow), in.blind = g_past.blind;
    }
    g_seen.fit = fit, g_seen.motion = share, g_seen.in = in, g_seen.moved = Vec(), g_seen.lane = f.ride.laneSpeed, g_seen.jump = f.jump.state, g_seen.rim = v.rim;
    g_seen.out = chaserules::Out(), g_seen.hull = f.hull, g_seen.guard = f.guard, g_seen.lean = 0;
    chaserules::Ship now;
    float mid[3], at[3];
    Box(f, out, mid, now);
    for (int i = 0; i < 3; ++i)
        at[i] = f.pos[i] - out[9 + i] + f.rot[3 * i] * mid[0] + f.rot[3 * i + 1] * mid[1] + f.rot[3 * i + 2] * mid[2];
    now.mid = InView(out, at);
    if (g_motionIn.at > 0)
    {
        chaserules::State& st = chasetrial::StateOf(g_motion, g_state, dt);
        const bool snap = reset || chasetrial::ResetOwed() || st.fresh;
        st.fresh = false;
        std::fill(std::begin(g_past.blow), std::end(g_past.blow), Vec()), g_past.blind = 0;
        chasetrial::Keep(in, now, rest, v, dt, snap);
        chaserules::Out o = chaserules::Life(st, in, dt, snap);
        Vec m = chaserules::Move(st, now, rest, v, o, dt, snap);
        o.wide = chaserules::RimWide(v, st.off * v.tan, now.mid.z - m.z, o.wide);
        m.x *= share, m.y *= share, m.z *= share;
        if (!std::isfinite(m.x + m.y + m.z + o.wide + o.view[0] + o.view[1] + o.roll))
        {
            st = chaserules::State(), g_past = Past();
            Widen(cam, 0);
            return;
        }
        for (int i = 0; i < 3; ++i)
        {
            const float by = out[3 * i] * m.x + out[3 * i + 1] * m.y - out[3 * i + 2] * m.z;
            out[9 + i] += by, at[i] -= by;
        }
        // (the axis turns only where nobody aims: kSteady's `view` and `pitch`, kBlow's `view`. The roll leaves it, and so the crosshair, where it is)
        for (int a = 0; a < 2; ++a)
            if (o.view[a] != 0)
                Turned(out, a, o.view[a] * share);
        if (o.roll != 0)
            Rolled(out, o.roll * share);
        now.mid = InView(out, at);
        part = o.wide * share;
        g_seen.moved = m, g_seen.out = o, g_seen.steps = st.far.at, g_seen.push = st.pushFar.at, g_seen.lean = st.leant;
    }
    Widen(cam, part, v.rim.on);
    const float k = std::max(now.mid.z, 0.1f) * v.tan * (1 + part);
    g_seen.x = now.mid.x / k, g_seen.y = now.mid.y / k, g_seen.ahead = now.mid.z, g_seen.rx = chaserules::ReachRight(now) / k,
    g_seen.ry = chaserules::Reach(now, 0) / k, g_seen.half = At<float>(cam, 0x98);
}

// The two numbers of the game's swing, its own again however the solver is left.
struct SwingKept
{
    float &grow, &most;
    const chaserules::Pace own;
    explicit SwingKept(u8* cam) : grow(At<float>(cam, 0x1D4)), most(At<float>(cam, 0x1D8)), own{most, grow} {}
    ~SwingKept() { most = own.most, grow = own.grow; }
    SwingKept(const SwingKept&) = delete;
    SwingKept& operator=(const SwingKept&) = delete;
};
// The solver with a jump's own shake left out: white noise on the axes by the frame, up to .86 degrees (0x51DBD0), where FLvibed's is by time and smaller
// (kSteady). The game asks the ship's jump effect for its strength inside the solver and nowhere else in it (0x51DB9E), and takes a ship with none as still.
// That nothing else there reads it is the disassembly's (20 Dec 2026): of the 19 functions of the exe the solver reaches, 0x51DB00 alone has the ship's +0x188;
// the rest are three getters of the ship's, seven calls on its behavior manager (Common.dll, which knows the ship object to +0xE3 only) and the matrix engine.
bool Solved(u8* cam, void* edx, float* out, float dt, bool reset, u8** effect)
{
    u8* const kept = *effect;
    bool ok = false;
    __try
    {
        *effect = nullptr;
        ok = g_orig(cam, edx, out, dt, reset);
    }
    __finally
    {
        *effect = kept;
    }
    return ok;
}
// The game's solver, its swing by time (chaserules::PaceOf) as far as `share` goes; 0 = untouched. FLSharp's camera_motion_fix (HD Edition 0.8)
// times the same two numbers round this very call: found other than the attach was called with, they are paced already and stay as they came.
bool Paced(u8* cam, void* edx, float* out, float dt, bool reset, float share)
{
    const SwingKept kept(cam);
    if (reset)
        g_swing = kept.own;
    g_paced = g_swing.most > 0 && (kept.own.most != g_swing.most || kept.own.grow != g_swing.grow);
    if (share > 0 && dt > 1e-5f && !g_paced)
    {
        const chaserules::Pace p = chaserules::PaceOf(kept.own, dt, chaserules::kSwingPace, share);
        kept.most = p.most, kept.grow = p.grow;
    }
    return g_jumpShake && share > 0 ? Solved(cam, edx, out, dt, reset, g_jumpShake) : g_orig(cam, edx, out, dt, reset);
}

// Back to the game's own: the offset, the angle, and nothing remembered.
void Rest(u8* cam)
{
    RestAgain(cam);
    PutRest(cam, nullptr, chaserules::View(), 0);
    if (g_wide != 0)
        Widen(cam, 0);
    g_state = chaserules::State(), g_seen = Seen(), g_past = Past();
}

bool __fastcall Hook(u8* cam, void* edx, float* out, float dt, bool reset)
{
    Settings();
    RestAgain(cam), g_jumpShake = nullptr;
    if (!(dt >= 0 && dt < 10)) // (a broken step stays out of everything FLvibed keeps; the solver has its own)
        return Paced(cam, edx, out, dt, reset, 0);
    if (!g_fit && !g_motion && g_fitIn.at == 0 && g_motionIn.at == 0 && !chasetrial::kOn)
    {
        // both off: the two settings are read, no more
        if (g_leftSet)
            Rest(cam), g_leftSet = false, g_watch = chaserules::Watch();
        return Paced(cam, edx, out, dt, reset, 0);
    }
    // another writer of the place left at the last frame, or of the spare offset the game itself only ever clears (0x518B03)
    const bool other = (g_leftSet && memcmp(g_left, cam + 0x28, sizeof(g_left)) != 0) || At<float>(cam, 0x14C) != 0 || At<float>(cam, 0x150) != 0 ||
                       At<float>(cam, 0x154) != 0;
    if (!reset && g_watch.Step(other, dt))
    {
        Log("chase camera: %s", g_watch.aside ? "another mod moves it: FLvibed leaves it alone" : "no other mod moves it any more: FLvibed's again");
        if (g_watch.aside)
            Rest(cam), g_fitIn.at = g_motionIn.at = 0;
    }
    Facts f;
    chaserules::View v;
    const bool read = !g_watch.aside && ReadShip(cam, f) && Screen(cam, v), cut = reset || chasetrial::Turns();
    const float fit = g_fitIn.Step(read && g_fit, dt, cut), motion = g_motionIn.Step(read && g_motion, dt, cut);
    chaserules::Ship rest;
    u8 hit = 0;
    if (read)
    {
        static bool said = false;
        f.ride = rideread::Of(f.ship);
        if (!f.ride.ok)
            Failed(said, "how the ship travels (lane, cruise)");
        static bool open = false;
        v.rim = {f.jump.state == 2 || f.jump.state == 3, f.jump.rim, f.jump.behind};
        if (v.rim.on && !(v.rim.radius > 0))
            Failed(open, "a jump's tunnel");
        Crown(dt, reset);
        PutRest(cam, &f, v, fit);
        rest = AtRest(cam, f, &At<float>(cam, 0x140));
        if (g_motionIn.at == 0 && !chasetrial::Turns())
            g_state = chaserules::State(), g_past = Past();
        if (g_motion || chasetrial::Turns())
        {
            hit = TakeHits(f);
            if (f.jump.state != 0 && exe::ShipMunitionHit.ok() && exe::CameraShake.ok())
                g_jumpShake = f.effect;
        }
        if (reset) // (taken in another view: over)
            hit = 0;
    }
    else
        Rest(cam);
    // (the swing's pace is the motion's: with that off the game's camera moves as it does without FLvibed, whatever the fit does to its rest)
    const bool ok = chasetrial::Solve(cam, reset, g_motion != 0, motion, read ? f.hit : nullptr, hit,
                                      [&](float share) { return Paced(cam, edx, out, dt, reset, share); });
    if (ok && read)
        Place(cam, out, f, v, hit, rest, dt, reset, fit, motion);
    g_leftSet = ok;
    if (ok)
        memcpy(g_left, out + 9, sizeof(g_left));
    return ok;
}
} // namespace

void Install()
{
    if (!exe::ChaseSolve.ok())
    {
        Log("chase camera: off (its solver is not where this FLvibed knows it)");
        return;
    }
    if (*reinterpret_cast<const u8*>(exe::ChaseSolve.get()) == 0xE9)
    {
        Log("chase camera: off (another mod has hooked its solver)");
        return;
    }
    g_orig = static_cast<SolveFn>(hk::Detour(exe::ChaseSolve, reinterpret_cast<void*>(Hook), 6, "chase camera")); // sub esp, 164h
    if (!g_orig)
    {
        Log("chase camera: off (its solver could not be hooked)");
        return;
    }
    uihooks::InstallHits(); // (what hits and knocks the ship; the HUD's and the autopilot's too, and either may be off)
    // (the chase camera's own table; one changed by another mod is left: the wide view then goes back with the next chase view, as Hook does it)
    constexpr int kLeaveSlot = 26; // vt+0x68
    void** const table = exe::CameraSet.ok() ? Mem<void**>(exe::CameraSet.get() + viewfit::kSetCameras[viewfit::kChase]) : nullptr;
    if (table && exe::CameraLeave.is(reinterpret_cast<uintptr_t>(table[kLeaveSlot])))
        g_origLeave = reinterpret_cast<LeaveFn>(table[kLeaveSlot]), hk::PatchVtable(table, kLeaveSlot, reinterpret_cast<void*>(Leave));
    else
        Log("chase camera: its leaving is not where this FLvibed knows it: a view left in a jump's tunnel keeps its width until it is back");
}

void Command(const char* args, char* out, size_t len)
{
    chasetrial::Command(args);
    const Seen& s = g_seen;
    const float* in = s.in.value;
    const chaserules::Out& o = s.out;
    sprintf_s(out, len,
              "chase camera: %s%s, fit %d (%.2f), motion %d (%.2f); ship x %.4f y %.4f H, half %.4f x %.4f H, %.2f m ahead; half angle %.3f; "
              "moved %.3f %.3f %.3f; turn %.1f push %.1f speed %.1f drift %.1f %+.2f aim %.1f %+.2f charge %.2f jump %d lane %.0f; "
              "knocks %u shots %u rings %u; roll %+.2f lean %+.2f pull %.2f up %+.3f slip %+.2f %+.2f climb %.1f burner %d off %d hull %.4f shield %.4f took %.4f size %.2f; blind %u hit %+.2f %+.2f %+.2f jerk %+.4f %+.4f %+.4f line %.2f push %+.2f shake %+.3f %+.3f of %.3f deg %+.4f %+.4f of %.4f H; "
              "tunnel %.1f m wide from %.1f m behind; arch from %.4f H",
              !g_orig ? "off" : g_watch.aside ? "another mod's" : "ours", g_paced ? " (paced by another mod)" : "", g_fit, s.fit, g_motion, s.motion, s.x, s.y, s.rx, s.ry,
              s.ahead, s.half, s.moved.x, s.moved.y, s.moved.z, in[chaserules::kTurn], s.in.change, s.in.speed, in[chaserules::kDrift],
              s.in.side[chaserules::kDrift], in[chaserules::kAim], s.in.side[chaserules::kAim], in[chaserules::kCharge], s.jump, s.lane,
              s.knocks, s.shots, s.rings, o.roll, s.lean, s.in.pull, o.up, in[chaserules::kSlip], in[chaserules::kLift], in[chaserules::kClimb],
              in[chaserules::kBurner] > 0, in[chaserules::kKilled] > 0, s.hull, s.guard, s.took, s.in.size, s.blind, s.hit.x, s.hit.y, s.hit.z, o.jerk.x, o.jerk.y, o.jerk.z, s.steps, s.push, o.view[0], o.view[1], o.viewMost,
              o.place[0], o.place[1], o.placeMost, 2 * s.rim.radius, s.rim.behind, g_crown);
}
bool HoldsRest() { return g_restOwn != 0; }
} // namespace chasecam
