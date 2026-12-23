// FLvibed - HUD 2's own lead points beside the game's, a probe (TEST ONLY): the debug verb `leads`, reached through the debug channel (which
// exists only with the test switch, core\common.h TestSwitch) and refusing without it. It only reads: the points HUD 2 worked out
// (aimlead.h) and the classic HUD's list of the same frame, which stands between two frames (indicators.h kLeads, docs\game\hud.md).
//
//   leads    one line for the frame (with the guns' aim point and how far aimlead::CursorPoint is from it, m), one for each object either has: how far apart the two points are (m, and px on the screen), how far the
//            projections alone are (px), the object's distance, speed, turn rate and closing speed
#include "fldll.h"
#include "flexe.h"
#include "game/aimlead.h"
#include "game/coreframe.h"
#include "game/debugverbs.h"
#include "game/fl.h"
#include "game/geom.h"
#include "game/indicators.h"
#include "game/space.h"
#include "safemem.h"

#include <sstream>

namespace
{
struct Theirs
{
    u32 id = 0, type = 0;
    float world[3] = {}, sx = 0, sy = 0, vel[3] = {}, turn = 0, place[3] = {};
};
int ReadList(uintptr_t obj, Theirs* out, int max)
{
    using namespace indicators;
    int n = 0;
    __try
    {
        const uintptr_t head = *reinterpret_cast<const uintptr_t*>(obj + kLeads);
        for (uintptr_t p = head ? *reinterpret_cast<const uintptr_t*>(head) : 0; p && p != head && n < max; p = *reinterpret_cast<const uintptr_t*>(p))
        {
            const uintptr_t w = *reinterpret_cast<const uintptr_t*>(p + kLeadWatcher);
            Theirs& t = out[n++];
            t = Theirs();
            memcpy(t.world, reinterpret_cast<const void*>(p + kLeadWorld), 12);
            t.sx = *reinterpret_cast<const float*>(p + kLeadScreen), t.sy = *reinterpret_cast<const float*>(p + kLeadScreen + 4);
            if (!w) // (the object went after the frame was drawn, a missile that hit: only its point is left, id and type 0)
                continue;
            void* o = reinterpret_cast<void*>(w - 8);
            if (auto f = dll::ObjGetId.get<dll::ObjGetIdFn>(o))
                t.id = f(o);
            if (auto f = dll::ObjGetType.get<dll::ObjGetTypeFn>(o))
                f(o, &t.type);
            if (auto f = dll::ObjGetVelocity.get<dll::ObjVectorFn>(o))
                f(o, t.vel);
            if (auto f = dll::ObjGetPosition.get<dll::ObjRefFn>(o))
                memcpy(t.place, f(o), 12);
            float a[3] = {};
            if (auto f = dll::ObjGetAngularVelocity.get<dll::ObjVectorFn>(o))
                f(o, a);
            // (how fast its course bends: the turn without the roll about the way it flies)
            const float v2 = t.vel[0] * t.vel[0] + t.vel[1] * t.vel[1] + t.vel[2] * t.vel[2];
            const float roll = v2 > 1 ? (a[0] * t.vel[0] + a[1] * t.vel[1] + a[2] * t.vel[2]) / v2 : 0;
            for (int k = 0; k < 3; ++k)
                a[k] -= roll * t.vel[k];
            t.turn = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return n;
}

float Px(float ax, float ay, float bx, float by) { return sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }
} // namespace

// (at namespace scope: debugverbs.cpp declares it inside a function, as DealProbe)
std::string LeadsProbe(std::istream&)
{
    if (!TestSwitch())
        return "leads: the test switch is off";
    const aimlead::Frame& f = aimlead::Now();
    std::ostringstream o;
    o.setf(std::ios::fixed);
    o.precision(3);
    static Theirs list[aimlead::kMax];
    const uintptr_t obj = indicators::Object();
    const int n = obj ? ReadList(obj, list, aimlead::kMax) : 0;
    u8 snapped = 0;
    safemem::Read(obj + indicators::kAimSnapped, &snapped, 1);
    o << "leads frame=" << f.frame << " now=" << coreframe::g_frame << " read=" << (f.read ? 1 : 0) << " ours=" << f.n << " game=" << n
      << " guns=" << f.guns.n << " speed=" << f.guns.speed << " range=" << f.guns.range << " launchers=" << f.guns.launchers << " screen="
      << fl::ScreenWidth() << "x" << fl::ScreenHeight() << " snap=" << (f.snap >= 0 ? 1 : 0) << "/" << static_cast<int>(snapped);
    if (float ours[3], theirs[3]; aimlead::CursorPoint(ours) && space::PlayerAimPoint(theirs))
        o << " aim=" << theirs[0] << "," << theirs[1] << "," << theirs[2] << " aim_off=" << geom::Dist(ours, theirs);
    bool used[aimlead::kMax] = {};
    for (int i = 0; i < f.n; ++i)
    {
        const aimlead::Lead& l = f.lead[i];
        int at = -1; // (an asteroid has no id: the nearest one's, a farther one is another asteroid and both are named below)
        float best = l.id ? 1e9f : 20.0f;
        for (int j = 0; j < n; ++j)
        {
            const float d = Px(l.sx, l.sy, list[j].sx, list[j].sy);
            if (!used[j] && list[j].type == l.type && list[j].id == l.id && d < best)
                at = j, best = d;
        }
        if (at < 0)
        {
            o << "\nonly_ours id=" << l.id << " type=0x" << std::hex << l.type << std::dec << " band=" << l.band << " at=" << l.sx << "," << l.sy;
            continue;
        }
        used[at] = true;
        const Theirs& t = list[at];
        float dm = 0, dist = 0, rvr = 0, s[3] = {};
        for (int k = 0; k < 3; ++k)
            dm += (l.world[k] - t.world[k]) * (l.world[k] - t.world[k]), dist += (t.place[k] - f.me[k]) * (t.place[k] - f.me[k]),
                rvr += (t.vel[k] - f.myVel[k]) * (t.place[k] - f.me[k]);
        dist = sqrtf(dist);
        fl::WorldToScreen(t.world, s);
        o << "\nboth id=" << l.id << " type=0x" << std::hex << l.type << std::dec << " target=" << (l.target ? 1 : 0) << " off_m=" << sqrtf(dm)
          << " off_px=" << best << " proj_px=" << Px(s[0], s[1], t.sx, t.sy) << " dist=" << dist << " speed="
          << sqrtf(t.vel[0] * t.vel[0] + t.vel[1] * t.vel[1] + t.vel[2] * t.vel[2]) << " turn=" << t.turn * 57.29578f << " closing=" << (dist > 1 ? -rvr / dist : 0)
          << " at=" << l.sx << "," << l.sy;
    }
    for (int j = 0; j < n; ++j)
        if (!used[j])
            o << "\nonly_game id=" << list[j].id << " type=0x" << std::hex << list[j].type << std::dec << " at=" << list[j].sx << "," << list[j].sy;
    return o.str();
}
