// Targeting and aiming helpers: the current target's lead, steering toward a point, gimbal, the cursor's safe area.
#include "game/aim.h"

#include "game/aimlead.h"
#include "game/steer_law.h"
#include "game/target_cycle.h"

#include "game/fl.h"
#include "game/flight.h"
#include "game/flightio.h"
#include "game/ai.h"
#include "game/gameclock.h"
#include "game/hudinfo.h"
#include "game/space.h"
#include "ui/ui.h"

namespace aim
{
// The player's guns, read once a second: the game's range, the active ones' mean muzzle speed (0 each: none).
static const aimlead::Guns& PlayerGuns()
{
    static aimlead::Guns g;
    static DWORD next = 0;
    if (gameclock::NowMs() >= next)
    {
        next = gameclock::NowMs() + 1000;
        g = aimlead::Guns();
        for (const space::Weapon& w : space::PlayerWeapons())
            if (w.active && !w.homing && w.muzzleVelocity > 0)
                aimlead::Add(g, w.muzzleVelocity, 0, false);
        aimlead::Close(g);
        ai::Self self;
        g.range = ai::ReadSelf(self) && self.gunRange > 0 ? self.gunRange : 0;
    }
    return g;
}

// The aim at an object moving as `tgt`; `lead` its lead point in weapons range, null outside it. `t` holds its attitude and radius.
static void AimAt(Target& t, const fl::Kinematics& me, const fl::Kinematics& tgt, const float* lead, bool flightFrame)
{
    t.valid = true;
    t.hostile = attitude::Hostile(t.attitude);
    const float d[3] = {tgt.pos[0] - me.pos[0], tgt.pos[1] - me.pos[1], tgt.pos[2] - me.pos[2]};
    t.dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (t.dist > 1e-3f)
    {
        const float rv[3] = {tgt.vel[0] - me.vel[0], tgt.vel[1] - me.vel[1], tgt.vel[2] - me.vel[2]};
        t.closing = -(rv[0] * d[0] + rv[1] * d[1] + rv[2] * d[2]) / t.dist;
    }
    memcpy(t.world, tgt.pos, sizeof(t.world));
    if (lead)
    {
        t.inRange = true;
        memcpy(t.world, lead, sizeof(t.world));
    }
    else
    {
        // Beyond the HUD's lead cross (it shows only in weapons range) a player eyeballs where it will appear and
        // steers there (not head-on at the target, then a swing onto the cross at range): our own
        // intercept from 2x the guns' range in - the point the target reaches when a shot at our guns' muzzle speed
        // would (relative velocity: |d + v t| = s t).
        const float speed = PlayerGuns().speed, range = PlayerGuns().range;
        if (speed > 0 && range > 0 && t.dist <= 2 * range)
        {
            const float v[3] = {tgt.vel[0] - me.vel[0], tgt.vel[1] - me.vel[1], tgt.vel[2] - me.vel[2]};
            float tt = 0;
            // (only a shot faster than the target moves: a slower one is no lead to fly to)
            if (v[0] * v[0] + v[1] * v[1] + v[2] * v[2] < speed * speed && aimlead::MeetTime(d, v, speed, tt) && tt < 10)
                for (int i = 0; i < 3; ++i)
                    t.world[i] = tgt.pos[i] + v[i] * tt;
        }
    }
    // A huge static target (the Dyson city's generators: radius 915 m, the hull ~430 m from the centre): the autopilot
    // aims at its hull in front of us, not at its centre - the centre lay beyond gun reach 260 m off the hull, the game's
    // CanPointAt refused it ("guns 1 of 5 point") and every hold had to hug the hull ("the ship
    // does not need to hug the huge generator solars so tightly")
    if (flightFrame && t.radius >= 500.0f)
    {
        const float sp2 = tgt.vel[0] * tgt.vel[0] + tgt.vel[1] * tgt.vel[1] + tgt.vel[2] * tgt.vel[2];
        const float hit = sp2 < 4.0f ? space::RayHitDistance(me.pos, tgt.pos) : -1.0f;
        if (hit > 0 && t.dist > 1)
        {
            for (int i = 0; i < 3; ++i)
                t.world[i] = me.pos[i] + d[i] / t.dist * hit;
            // ...and "in range" by that hull point: the game's lead cross measures to the centre, so the ships never
            // opened fire on the city generators with the hull well inside gun reach ("the ships
            // never opened fire, not once")
            if (PlayerGuns().range > 0)
                t.inRange = hit <= PlayerGuns().range;
        }
    }
    float s[3];
    const float w = static_cast<float>(fl::ScreenWidth()), h = static_cast<float>(fl::ScreenHeight());
    if ((flightFrame ? fl::WorldToFlightScreen(t.world, s) : fl::WorldToScreen(t.world, s)) && s[0] >= 0 && s[0] < w &&
        s[1] >= 0 && s[1] < h)
    {
        t.onScreen = true;
        t.screenX = s[0];
        t.screenY = s[1];
    }
}

Target Current(bool flightFrame)
{
    Target t;
    fl::Kinematics me, tgt;
    if (!fl::PlayerKinematics(me) || !fl::TargetKinematics(tgt))
        return t;
    fl::TargetAttitude(t.attitude);
    fl::TargetRadius(t.radius);
    float lead[3];
    AimAt(t, me, tgt, fl::TargetLeadPos(lead) == 1 ? lead : nullptr, flightFrame);
    return t;
}

Target Of(u32 id)
{
    if (id && id == fl::TargetId())
        return Current(true);
    Target t;
    fl::Kinematics me, tgt = {};
    if (!id || !fl::PlayerKinematics(me))
        return t;
    for (const space::Contact& c : space::Contacts())
        if (c.id == id)
        {
            t.attitude = c.attitude;
            if (const float r = hudinfo::ObjectRadius(id); r > 0)
                t.radius = r;
            space::ShipMotion m;
            const bool moves = c.ship && space::ShipMotionOf(id, m) && m.ok;
            memcpy(tgt.pos, moves ? m.pos : c.pos, sizeof(tgt.pos));
            if (moves)
                memcpy(tgt.vel, m.vel, sizeof(tgt.vel));
            // the game has a lead point for its selection alone: by the same rule here (aimlead.h Point)
            float lead[3];
            AimAt(t, me, tgt, aimlead::Point(PlayerGuns(), me.pos, me.vel, tgt.pos, tgt.pos, tgt.vel, lead) ? lead : nullptr, true);
            break;
        }
    return t;
}

// The proportional zone's floor this frame (steer_law.h): from the ship's top turn rate and the frame's dt; 0 (the law as
// before) when the flight model cannot be read or the switch is off.
static bool g_frameFloor = true;
void SetFrameFloor(bool on) { g_frameFloor = on; }

static float FrameFloor(float scale)
{
    if (!g_frameFloor)
        return steerlaw::FloorFor(false, scale, 0, 0);
    flight::Model fm;
    return flight::ReadModel(fm) ? steerlaw::FloorFor(true, scale, fm.turnRate, flightio::FrameDt()) : 0.0f;
}

bool TurnTowards(const float world[3], float scale, float& sx, float& sy)
{
    fl::Kinematics me;
    if (!fl::PlayerKinematics(me))
        return false;
    const float w[3] = {world[0] - me.pos[0], world[1] - me.pos[1], world[2] - me.pos[2]};
    float d[3]; // R^T * w: x right, y up, -z forward
    for (int i = 0; i < 3; ++i)
        d[i] = me.rot[0 * 3 + i] * w[0] + me.rot[1 * 3 + i] * w[1] + me.rot[2 * 3 + i] * w[2];
    // full rate at any angle but the last two frames' turn (steer_law.h FrameFloor)
    steerlaw::Rate(atan2f(d[0], -d[2]), atan2f(d[1], -d[2]), scale, 0, sx, sy, FrameFloor(scale));
    return true;
}

bool SteerTowards(const float world[3], float scale, float fullAngle, float& sx, float& sy)
{
    fl::Kinematics me;
    if (!fl::PlayerKinematics(me))
        return false;
    const float w[3] = {world[0] - me.pos[0], world[1] - me.pos[1], world[2] - me.pos[2]};
    float d[3]; // R^T * w: x right, y up, -z forward
    for (int i = 0; i < 3; ++i)
        d[i] = me.rot[0 * 3 + i] * w[0] + me.rot[1 * 3 + i] * w[1] + me.rot[2 * 3 + i] * w[2];
    // Rate proportional to the angle up to fullAngle, full beyond (direction kept): core\game\steer_law.h.
    steerlaw::Rate(atan2f(d[0], -d[2]), atan2f(d[1], -d[2]), scale, fullAngle, sx, sy, FrameFloor(scale));
    return true;
}

void LevelSteer(float& sx, float& sy, const float* frame, const float* into)
{
    fl::Kinematics me;
    if (!fl::PlayerKinematics(me))
        return;
    const float* f = frame ? frame : me.rot;
    const float right[3] = {f[0 * 3 + 0], f[1 * 3 + 0], f[2 * 3 + 0]};
    const float up[3] = {f[0 * 3 + 1], f[1 * 3 + 1], f[2 * 3 + 1]};
    const float fwd[3] = {-me.rot[0 * 3 + 2], -me.rot[1 * 3 + 2], -me.rot[2 * 3 + 2]}; // (-z)
    // the turn frame's right: the level one = fwd x (0, 1, 0), or `into`'s right (the camera's) square to the nose; its up =
    // right x fwd
    float lr[3] = {-fwd[2], 0.0f, fwd[0]};
    if (into)
    {
        const float ir[3] = {into[0 * 3 + 0], into[1 * 3 + 0], into[2 * 3 + 0]};
        const float d = ir[0] * fwd[0] + ir[1] * fwd[1] + ir[2] * fwd[2];
        for (int i = 0; i < 3; ++i)
            lr[i] = ir[i] - d * fwd[i];
    }
    const float n = sqrtf(lr[0] * lr[0] + lr[1] * lr[1] + lr[2] * lr[2]);
    if (n < 0.2f)
        return;
    lr[0] /= n, lr[1] /= n, lr[2] /= n;
    const float lu[3] = {lr[1] * fwd[2] - lr[2] * fwd[1], lr[2] * fwd[0] - lr[0] * fwd[2],
                         lr[0] * fwd[1] - lr[1] * fwd[0]};
    // the wanted turn as a world direction, then its components on the level axes (a rotation by the bank)
    float c[3];
    for (int i = 0; i < 3; ++i)
        c[i] = sx * right[i] + sy * up[i];
    sx = c[0] * lr[0] + c[1] * lr[1] + c[2] * lr[2];
    sy = c[0] * lu[0] + c[1] * lu[1] + c[2] * lu[2];
}

static bool g_hudTransparent = false;
void SetHudTransparent(bool on) { g_hudTransparent = on; }

bool NearbyEnemy(const space::Contact& c)
{
    return c.ship && c.id && !c.player && c.health != 0 && c.attitudeAsked && attitude::Hostile(c.attitude) && c.distance < tcycle::kReach;
}

void ClampToSafeArea(float& x, float& y)
{
    if (g_hudTransparent)
    {
        x = Clampf(x, 1.0f, static_cast<float>(fl::ScreenWidth() - 2));
        y = Clampf(y, 1.0f, static_cast<float>(fl::ScreenHeight() - 2));
        return;
    }
    // Ask Freelancer's own UI hit test (works for any HUD layout, e.g. HudShift): if the point would
    // hover a control, pull it back towards the screen center until it does not.
    const float w = static_cast<float>(fl::ScreenWidth()), h = static_cast<float>(fl::ScreenHeight());
    x = Clampf(x, w * 0.02f, w * 0.98f);
    y = Clampf(y, h * 0.02f, h * 0.98f);
    if (!ui::HitTest(x, y))
        return;
    const float cx = w * 0.5f, cy = h * 0.5f;
    if (ui::HitTest(cx, cy))
        return;           // something covers the center: nothing sensible to do
    float lo = 0, hi = 1; // fraction of the way from the center to (x, y); lo is known to be free
    for (int i = 0; i < 8; ++i)
    {
        const float mid = (lo + hi) * 0.5f;
        if (ui::HitTest(cx + (x - cx) * mid, cy + (y - cy) * mid))
            hi = mid;
        else
            lo = mid;
    }
    const float t = lo * 0.97f; // small margin off the control's edge
    x = cx + (x - cx) * t;
    y = cy + (y - cy) * t;
}
} // namespace aim

namespace aim
{
void Gimbal(float cone, float& x, float& y)
{
    x = fl::ScreenWidth() * 0.5f;
    y = fl::ScreenHeight() * 0.5f;
    const aim::Target t = Current();
    if (t.hostile && t.onScreen && AngleFromCenter(t.screenX, t.screenY) <= cone)
    {
        x = t.screenX;
        y = t.screenY;
    }
    ClampToSafeArea(x, y);
}

float AngleFromCenter(float x, float y)
{
    // the current 3D camera's pixel centre and scale (pixels per unit of tan): fl.h CameraView
    fl::CameraView c;
    if (!fl::ReadCamera(c))
        return 180.0f;
    const float sx = fabsf(c.sx), sy = fabsf(c.sy);
    if (sx < 1 || sy < 1)
        return 180.0f;
    const float tx = (x - c.cx) / sx, ty = (y - c.cy) / sy;
    return atanf(sqrtf(tx * tx + ty * ty)) * 57.29578f;
}
} // namespace aim
