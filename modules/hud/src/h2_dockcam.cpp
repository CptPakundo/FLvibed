// The equipment dealer's hardpoint camera in the game (h2_dockcam.h); its recorder and test verb: h2_dockcam_test.cpp.
#include "h2_dockcam_state.h"

#include "archlook.h"
#include "clock.h"
#include "common.h"
#include "dimouse.h"
#include "flexe.h"
#include "game/baseinfo.h"
#include "game/coreframe.h"
#include "game/dealers.h"
#include "game/fl.h"
#include "game/flhash.h"
#include "game/gamemode.h"
#include "game/hostcalls.h"
#include "game/render.h"
#include "game/render_picture.h"
#include "game/room.h"
#include "game/roomship.h"
#include "h2/h2_shipwire.h"
#include "h2_dock.h" // MapGround
#include "h2_dockroom.h"
#include "h2_picread.h"
#include "log.h"
#include "modelslot.h"
#include "ui/hud_rows.h"
#include "ui/views.h"
#include "ui/winplates.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <sstream>
#include <vector>

namespace h2dockcam
{
State g;
namespace
{
// ---- the models: the hull's and the mounted things', read and their lines made on the looks' worker, one job at a time; kept
// while the room is (a ship has a dozen kinds of things on it at most)
h2picread::ModelStore g_store; // the worker's alone
bool BodyJob(const reticlelook::Files& files, Body& b)
{
    return b.time.Steps([&] {
        if (b.make)
            return !b.make->Step();
        if (!g_store.tables.read[static_cast<size_t>(b.kind)])
            return (void)shipshape::TableStep(g_store.tables, files, b.kind), false;
        b.model = g_store.Of(files, b.kind, b.arch);
        if (!b.model->ok())
            return true;
        b.make = std::make_unique<h2::ShipLinesMake>(b.model, b.kind == shipshape::Kind::Ship);
        return false;
    });
}

// the engine's own objects of ours, which it holds by address
alignas(16) unsigned char g_holder[modelslot::kHolderSize];
alignas(16) unsigned char g_cam[0x100];
modelslot::Lamps g_lamps;

std::string Low(std::string s)
{
    for (char& c : s)
        c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    return s;
}
bool Starts(const std::string& s, const char* with) { return s.rfind(with, 0) == 0; }
// nothing to show at it: the whole ship is (the study's list)
bool Inside(const std::string& hp)
{
    for (const char* p : {"hpshield", "hpengine", "hppower", "hpscanner", "hptractor", "hparmor"})
        if (Starts(hp, p))
            return true;
    return hp.empty();
}
bool Rear(const std::string& hp) { return Starts(hp, "hpmine") || Starts(hp, "hpcm") || Starts(hp, "hpthruster"); }

Pose Mul(const Pose& a, const Pose& b)
{
    Pose o;
    for (int r = 0; r < 3; ++r)
    {
        for (int c = 0; c < 3; ++c)
            o.r[r * 3 + c] = a.r[r * 3] * b.r[c] + a.r[r * 3 + 1] * b.r[3 + c] + a.r[r * 3 + 2] * b.r[6 + c];
        o.p[r] = a.r[r * 3] * b.p[0] + a.r[r * 3 + 1] * b.p[1] + a.r[r * 3 + 2] * b.p[2] + a.p[r];
    }
    return o;
}
Pose Back(const Pose& a) // its inverse (a turn and a place)
{
    Pose o;
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
            o.r[r * 3 + c] = a.r[c * 3 + r];
    for (int r = 0; r < 3; ++r)
        o.p[r] = -(o.r[r * 3] * a.p[0] + o.r[r * 3 + 1] * a.p[1] + o.r[r * 3 + 2] * a.p[2]);
    return o;
}
void Put(Pose& p, V3 v) { p.p[0] = v.x, p.p[1] = v.y, p.p[2] = v.z; }
} // namespace

bool PlaceNow(const modelslot::Engine& e, int inst, Pose& out)
{
    __try
    {
        const float* m = VCall<const float*>(e.engine, 40, inst);
        if (!m)
            return false;
        memcpy(out.r, m, 36), memcpy(out.p, m + 9, 12);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

namespace
{
void FreeGhost()
{
    if (g.ghostInst != -1)
        modelslot::HolderFree(g_holder);
    memset(g_holder, 0, sizeof g_holder);
    g.ghost = 0, g.ghostInst = -1, g.ghostFailed = false;
}
void DeviceLost() { render::FreeImage(g.under); }

// The mounted thing a considered one stands in for: the game draws the ship with all that hangs on it in one go, each thing placed anew
// from its joint to the ship, so the joint's point is out of the way from our update to the room's draw and back right after (the
// picture alone: the ship's lists, what is mounted and what is paid know nothing of it). Engine's GetInstanceRelative (0xC4): the
// joint as it is kept, its kind, its point on the parent at +4, a fixed one's whole way at +0x10; the place is made anew from it once
// the joint's own value is set (0xC8; here to what it is, 0xCC). Freelancer-Decomp EngBase.cpp ApplyFixJoint, ApplyRestTranslation,
// EngineSetJointParams
constexpr float kAway = -5000;
bool Joint(const modelslot::Engine& e, int inst, float& y, bool away, const Pose& at)
{
    __try
    {
        float* const joint = VCall<float*>(e.engine, 0xC4 / 4, inst);
        float value[7] = {};
        if (!joint || !VCall<u32>(e.engine, 0xCC / 4, inst, 0u, value))
            return false;
        float& height = joint[*reinterpret_cast<const u32*>(joint) == 0 ? 5 : 2];
        if (away)
            y = height;
        height = away ? y + kAway : y;
        VCall<u32>(e.engine, 0xC8 / 4, inst, 0u, value);
        if (!away)
        {
            float m[12];
            memcpy(m, at.r, 36), memcpy(m + 9, at.p, 12);
            VCall<int>(e.engine, 0x9C / 4, inst, m);
        }
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
// (what left the ship in the meantime - sold, another ship - is not touched)
bool Hangs(int inst)
{
    roomship::Now n;
    return inst != -1 && roomship::Read(n) && roomship::Hardpoints(n, g.hung) && std::any_of(g.hung.begin(), g.hung.end(), [&](const auto& h) { return h.instance == inst; });
}
void PutBack()
{
    modelslot::Engine e;
    if (g.gone != -1 && modelslot::EngineNow(e) && Hangs(g.gone))
        Joint(e, g.gone, g.goneY, false, g.goneAt);
    g.gone = -1;
}
void TakeOut(const modelslot::Engine& e)
{
    if (g.gone == -1 && g.gave != -1 && PlaceNow(e, g.gave, g.goneAt) && Joint(e, g.gave, g.goneY, true, g.goneAt))
        g.gone = g.gave;
}

// The mouse's button held no longer counts: the pointer back where the turning began
void MouseRest()
{
    if (g.turning && hostcalls::g.MouseMoveTo)
        hostcalls::g.MouseMoveTo(g.downX, g.downY), g.release = true;
    g.turning = false;
}
// The camera's own near plane back where ours (dockcam.h kNearMost) is still in it, whatever ends our hold: the next take, and the game's
// own views, have theirs. While the game's move runs it is written too (that move begins from the camera's fields and ends on its
// goal's near plane). A refused write is said once
void GiveNear()
{
    static bool said = false;
    roomship::Now n;
    const float ours = std::min(g.homeNear, dockcam::kNearMost);
    if (g.homeNear > 0 && ours < g.homeNear && roomship::Read(n) && n.room == g.room && n.camera == g.camera && n.nearZ == ours &&
        !roomship::WriteNear(n, g.homeNear) && !said)
        said = true, Log("hud2 dock camera: the near plane was not given back (%.2f m stays, the game's %.2f)", ours, g.homeNear);
}
// The camera is nobody's of ours any more, nothing of the room kept. (A trigger held now stays whose it was until it is let go:
// Update forgets the presses no page asks about)
void Drop(const char* why)
{
    if (g.stage != kOff)
        Log("hud2 dock camera: let go (%s)", why), GiveNear();
    g.stage = kOff, g.written = false, g.key.clear(), g.point = -1, g.light = 0, g.pull = 0;
    g.hand = dockcam::Hand(), g.why = why, g.flight = State::Flight(), g.gave = -1;
    MouseRest();
    FreeGhost();
}
// ... its pose given back first, where the room's camera still is the one it was taken from and the game does not move it
void DropHome(const char* why)
{
    if (g.stage != kOff && g.now.room == g.room && g.now.camera == g.camera && !g.now.moving)
        roomship::Write(g.now, g.home, false, g.homeNear);
    Drop(why);
}
void Forget()
{
    g.body = dockcam::Ship(), g.points.clear(), g.mounts.clear(), g.builtOf.clear(), g.builtPoint = -1, g.builtItem = 0, g.bodies.clear(), g.hull.reset();
    g.blocked.clear(), g.steer.seen = g.steer.on = false; // (a move steered so far ends on its own: straight from there, its own end)
}

// The room's walls, asked for once a room. False: they are being read (2 s at the most: then without them)
bool WallsRead()
{
    const std::string room = baseinfo::RoomKey();
    char of[96];
    sprintf_s(of, "%08X %.48s %08X", fl::PlayerBase(), room.c_str(), g.now.room);
    if (g.wallsOf != of)
    {
        modelslot::Engine e;
        if (room.empty() || !modelslot::EngineNow(e))
            return true;
        auto r = std::make_shared<h2dockroom::Read>();
        r->base = fl::PlayerBase(), r->room = room, r->mid = At(g.now.body);
        h2dockroom::Things(e.engine, r->things);
        g.walls = r, g.wallsOf = of, g.wallsAsked = perf::Now();
        if (!archlook::Read("the dealer's room", [r](const reticlelook::Files& files) { h2dockroom::Job(files, *r), r->back = true; }))
            r->why = "the worker takes no reads", r->back = true;
    }
    return !g.walls || g.walls->back || perf::Now() - g.wallsAsked > 2;
}
} // namespace
const dockcam::Walls& WallsNow()
{
    static const dockcam::Walls kNo;
    return g.walls && g.walls->back ? g.walls->walls : kNo;
}
namespace
{

std::shared_ptr<Body> Want(shipshape::Kind kind, u32 arch)
{
    for (const auto& b : g.bodies)
        if (b->kind == kind && b->arch == arch)
            return b;
    auto b = std::make_shared<Body>();
    b->kind = kind, b->arch = arch;
    g.bodies.push_back(b);
    return b;
}
// the worker's job taken in, the next handed over; true: every model asked for is read
bool Models()
{
    if (g.out && g.out->back)
        g.out.reset();
    bool all = true;
    for (const auto& b : g.bodies)
    {
        if (!b->back || !b->done)
            all = false;
        if (!g.out && b->back && !b->done)
        {
            b->back = false, g.out = b;
            if (!archlook::Read("the dealer camera's model", [b](const reticlelook::Files& files) { b->done = BodyJob(files, *b), b->back = true; }))
                b->done = true, b->back = true, g.out.reset(); // (the worker takes no reads: no model)
        }
    }
    return all;
}

} // namespace
// where a hardpoint is now. The game's summary has its place in the frame of the ship's PART it is on (a wing, an engine) and is
// the model's, so it names no instance of that part; the ship's file has the parts at rest (shipshape.h), and so does the room
bool PointNow(const modelslot::Engine& e, const roomship::Hardpoint& h, Pose& out)
{
    Pose root;
    if (!g.hull || !g.hull->ok() || !PlaceNow(e, g.now.instance, root))
        return false;
    const u32 name = flhash::CreateId(h.name);
    for (const shipshape::Mount& m : g.hull->model->mounts)
        if (m.name == name && name)
        {
            Pose own;
            memcpy(own.r, m.turn, 36), memcpy(own.p, m.at.v, 12);
            return out = Mul(root, own), true;
        }
    return false;
}
namespace
{

// The ship as it stands in the room with everything on it and the considered item: false while its models are read, or never
// (why). `same`: nothing of it changed since it was built
bool Build(const modelslot::Engine& e, const Ask& a, bool& same)
{
    std::vector<int> of;
    of.push_back(static_cast<int>(dealers::ShipArch())), of.push_back(static_cast<int>(g.now.summary)), of.push_back(g.now.instance);
    for (const roomship::Hardpoint& h : g.points)
        of.push_back(h.instance);
    const std::string hp = Low(a.hardpoint);
    int point = -1;
    for (size_t i = 0; i < g.points.size() && !hp.empty(); ++i)
        if (Low(g.points[i].name) == hp)
            point = static_cast<int>(i);
    if (!hp.empty() && point < 0 && !Inside(hp))
        return g.why = "the ship has no such hardpoint", false;
    const u32 item = point >= 0 && !Inside(hp) ? a.item : 0;
    // the hardpoint in hand changes only with a ship built for it: while models are read, the old one and its mounts stay paired
    const auto take = [&] {
        g.point = Inside(hp) ? -1 : point;
        g.gave = item ? g.points[static_cast<size_t>(point)].instance : -1; // (what is mounted there gives way to the considered one)
    };
    same = g.body.ok() && of == g.builtOf && item == g.builtItem && (!item || point == g.builtPoint);
    if (same)
        return take(), true;
    const std::shared_ptr<Body> hull = g.hull = Want(shipshape::Kind::Ship, dealers::ShipArch());
    std::vector<Mount> mounts;
    const std::vector<dealers::Desc> held = dealers::Held();
    for (size_t i = 0; i < g.points.size(); ++i)
    {
        Mount m;
        m.point = static_cast<int>(i), m.instance = g.points[i].instance;
        if (m.instance != -1)
            for (const dealers::Desc& d : held)
                if (d.mounted && Low(d.hp) == Low(g.points[i].name))
                    m.arch = d.arch;
        if (static_cast<int>(i) == point && item)
            m.arch = item, m.instance = -1;
        if (m.arch)
            m.body = Want(shipshape::Kind::Mounted, m.arch), mounts.push_back(m);
    }
    if (!Models())
        return g.why = "the ship's models are being read", false;
    const long long t0 = flclock::CostTicks();
    if (!hull->ok())
        return g.why = "the ship's model does not read", false;
    Pose root;
    if (!PlaceNow(e, g.now.instance, root))
        return g.why = "the engine does not say where the ship is", false;
    const bool had = g.body.ok();
    const V3 mid0 = g.body.mid;
    g.body = dockcam::Ship();
    const shipshape::Model& m = *hull->model;
    g.body.Add(m.points[0].v, 3, m.points.size(), m.tris.data(), m.tris.size(), root.r, root.p, -1);
    g.body.Measure(root.r);
    for (const Mount& t : mounts)
    {
        Pose at;
        if (!t.body->ok())
            continue; // (a thing with no model: nothing of it is seen)
        if (t.instance != -1)
        {
            if (!PlaceNow(e, t.instance, at))
                continue;
        }
        else
        {
            if (!PointNow(e, g.points[static_cast<size_t>(t.point)], at))
                return g.why = "the engine does not say where the hardpoint is", false;
            for (const shipshape::Mount& c : t.body->model->mounts)
                if (c.name == t.body->model->child && c.name)
                {
                    Pose own;
                    memcpy(own.r, c.turn, 36), memcpy(own.p, c.at.v, 12);
                    at = Mul(at, Back(own));
                    break;
                }
        }
        const shipshape::Model& q = *t.body->model;
        g.body.Add(q.points[0].v, 3, q.points.size(), q.tris.data(), q.tris.size(), at.r, at.p, t.point);
    }
    g.mounts = std::move(mounts), g.builtOf = std::move(of), g.builtItem = item, g.builtPoint = point;
    g.usBuild = flclock::CostUs(t0, flclock::CostTicks());
    if (!g.body.ok())
        return g.why = "the ship's model is empty", false;
    // (the ship's middle moved - a ship the game set down after the room was built, 7.5 m in Manhattan's: the mover's places, kept
    // round the middle, are kept where they are in the room, else the eye would jump with it)
    if (had && g.stage != kOff && dockcam::Len(mid0 - g.body.mid) > 1e-4f)
        for (float* q : {g.mover.x, g.mover.g, g.flight.from})
        {
            const float turn = q[0];
            dockcam::Mover::In(g.body.mid, dockcam::Mover::Out(mid0, q), q);
            q[0] = turn + std::remainder(q[0] - turn, 2 * dockcam::kPi);
        }
    return take(), true;
}
const Mount* InHand()
{
    for (const Mount& m : g.mounts)
        if (m.point == g.point && g.point >= 0)
            return &m;
    return nullptr;
}
// where a thing on the ship stands now
bool PlaceOf(const modelslot::Engine& e, const Mount& m, Pose& out)
{
    if (m.instance != -1)
        return PlaceNow(e, m.instance, out);
    if (m.point < 0 || static_cast<size_t>(m.point) >= g.points.size() || !PointNow(e, g.points[static_cast<size_t>(m.point)], out))
        return false;
    for (const shipshape::Mount& c : m.body->model->mounts)
        if (c.name == m.body->model->child && c.name)
        {
            Pose own;
            memcpy(own.r, c.turn, 36), memcpy(own.p, c.at.v, 12);
            out = Mul(out, Back(own));
            break;
        }
    return true;
}

} // namespace
float OwnNear() { return g.testNear > 0 ? g.testNear : std::min(g.homeNear, dockcam::kNearMost); }
dockcam::Lens LensNow()
{
    dockcam::Lens l;
    int w = 0, h = 0;
    if (render::ScreenSize(w, h))
        l.W = static_cast<float>(w), l.H = static_cast<float>(h);
    // (ours: the near plane we write, dockcam.h kNearMost; the game's own move, or the camera not ours: the one it has)
    l.tanX = g.now.tanX, l.tanY = g.now.tanY, l.nearZ = g.stage == kOff ? g.now.nearZ : std::min(g.now.nearZ, dockcam::kNearMost);
    return l;
}
namespace
{
// ... as our pictures will have it: a shot or a way planned in the frame the camera is taken (the game's near plane still on it, its
// track view's up to 10 m) is judged with the plane we write (ku02_02_base's thruster shot was judged clear with the game's and drawn cut)
dockcam::Lens OurLens()
{
    dockcam::Lens l = LensNow();
    l.nearZ = std::min(g.homeNear, dockcam::kNearMost);
    return l;
}
std::string KeyOf(const Ask& a)
{
    char s[16];
    sprintf_s(s, " %08X", a.item);
    return Low(a.hardpoint) + s;
}
bool Same(const dockcam::Window& a, const dockcam::Window& b)
{
    return std::fabs(a.x0 - b.x0) < 0.5f && std::fabs(a.y0 - b.y0) < 0.5f && std::fabs(a.x1 - b.x1) < 0.5f && std::fabs(a.y1 - b.y1) < 0.5f;
}

// The mover's goal is new: the spring straight to it where that way is short and open (dockcam.h WayOpen), else a way planned round
// the ship and flown whole (PlanWay); from where the eye is now, with the hand let go of on paper
constexpr float kSpringMost = 1.5f; // m
void Go(bool cuts, bool home = false)
{
    g.flight = State::Flight();
    if (cuts)
        return g.mover.Cut();
    const long long t0 = flclock::CostTicks();
    const dockcam::Walls& walls = WallsNow();
    const dockcam::Lens l = OurLens();
    const float* const to = g.mover.g;
    const V3 a = dockcam::Keep(g.body, dockcam::Reach(g.space, g.mover.Eye(g.body.mid)), g.mover.Eye(g.body.mid));
    // (home: the game's own view itself, where the flight lands to the last digit)
    const V3 b = home ? dockcam::Mover::Out(g.body.mid, to) : dockcam::Keep(g.body, dockcam::Reach(g.space, dockcam::Mover::Out(g.body.mid, to)), dockcam::Mover::Out(g.body.mid, to));
    // (nothing to fly - the new goal the pose the camera has, as a shield's shot can be the whole ship's: at rest at once, no flight of
    // nothing for TimeOf's 0.7 s)
    const float* const x = g.mover.x;
    if (dockcam::Len(b - a) < 0.01f && dockcam::Len(V3{to[3] - x[3], to[4] - x[4], to[5] - x[5]}) < 0.01f && std::fabs(to[6] - x[6]) < 0.5f && std::fabs(to[7] - x[7]) < 0.5f)
        return void(g.mover.Cut()), void(g.way = 0);
    // (the spring only for a short way: over a long one it would leave at a jolt, 30 m in a third of a second; a longer way is flown
    // eased, the game's own (1 - cos) / 2, in TimeOf's time)
    if (dockcam::Len(b - a) <= kSpringMost && dockcam::WayOpen(walls, l, g.body, g.space, g.mover, g.mover.g))
        return void(g.way = 0), void(g.usWay = flclock::CostUs(t0, flclock::CostTicks()));
    State::Flight& f = g.flight;
    std::copy(g.mover.x, g.mover.x + dockcam::Mover::kN, f.from);
    f.way = dockcam::PlanWay(walls, g.body, a, b, dockcam::kMargin, [&](float u, V3 eye, float m[9], dockcam::Lens& lens) {
        const auto mix = [&](int i) { return f.from[i] + (to[i] - f.from[i]) * u; }; // (flown: both by the same eased share)
        lens = l, dockcam::Aim(eye, {mix(3), mix(4), mix(5)}, l, mix(6), mix(7), m);
    }, V3{f.from[3], f.from[4], f.from[5]} - a, V3{to[3], to[4], to[5]} - b, g.space.floor,
       [&](V3 v) { return dockcam::Keep(g.body, dockcam::Reach(g.space, v), v); });
    f.on = true, f.length = dockcam::TimeOf(f.way.Length()), f.t = 0;
    g.way = f.way.bad ? 3 : 2, g.usWay = flclock::CostUs(t0, flclock::CostTicks());
}

// The shot of what is in hand: the flight's new goal. False: none can be had (why)
bool Pick(const modelslot::Engine& e, const Ask& a, bool cuts)
{
    const long long t0 = flclock::CostTicks();
    dockcam::Point p;
    p.inside = g.point < 0, p.index = g.point;
    std::vector<V3> item;
    if (!p.inside)
    {
        Pose w;
        if (!PointNow(e, g.points[static_cast<size_t>(g.point)], w))
            return g.why = "the engine does not say where the hardpoint is", false;
        p.at = At(w), p.up = {w.r[1], w.r[4], w.r[7]}, p.rear = Rear(Low(a.hardpoint));
        for (size_t t = 0; t < g.body.ownerOf.size(); ++t)
            if (g.body.ownerOf[t] == g.point)
                for (int k = 0; k < 3; ++k)
                    item.push_back(g.body.points[g.body.tris[t * 3 + static_cast<size_t>(k)]]);
    }
    const dockcam::Shot s = dockcam::ShotOf(g.body, g.space, WallsNow(), OurLens(), a.window, p, std::move(item), g.mover.Eye(g.body.mid));
    g.usShot = flclock::CostUs(t0, flclock::CostTicks());
    if (!s.ok)
        return g.why = "the ship leaves no room for the camera", false;
    g.shot = s, g.shotFor = a.window;
    // (the window alone moved - the page's panels grow and shrink: the same thing in hand, its wire and the player's zoom stay)
    if (g.stage != kFlies || g.key != KeyOf(a))
        g.light = cuts ? 1.0f : 0.0f, g.hand.Forget();
    // (the flight's goal the rest's own last word, dockcam.h Uncut: where every place has a wall in its picture - a freighter's belly
    // turret over the floor - the shot is the least veiled, and the way would end in it: br_05_deck's, 3 frames cut and the next CHANGE
    // VIEW's 9 from there)
    V3 eye = s.eye;
    {
        const dockcam::Lens l = OurLens();
        const V3 kept = dockcam::Keep(g.body, dockcam::Reach(g.space, eye), eye);
        V3 e = kept;
        if (dockcam::Uncut(WallsNow(), g.body, l, e, s.at, a.window.mid().x, a.window.mid().y) && dockcam::Len(e - kept) > 1e-3f)
            eye = e;
    }
    g.mover.Pick(g.body.mid, eye, s.at, a.window.mid());
    Go(cuts);
    return true;
}
void GoHome(bool cuts)
{
    if (g.stage != kFlies)
        return;
    const dockcam::Lens l = LensNow();
    const V3 eye = At(g.home), ahead = {-g.home.r[2], -g.home.r[5], -g.home.r[8]};
    g.mover.Pick(g.body.mid, eye, eye + ahead * 20, {l.W / 2, l.H / 2, 0});
    Go(cuts, true);
    g.stage = kHome, g.key.clear(), g.point = -1, g.light = 0, g.gave = -1, g.hand.Forget();
    FreeGhost();
}

// the right stick as a docked page reads it (h2_dockcam.h Sticks)
void RightStick(float& x, float& y)
{
    float s[4] = {};
    Sticks(s);
    x = s[2], y = s[3];
}
// The player's hand: the right stick; the right button pressed over the window and the mouse's way with it
dockcam::HandIn HandNow(const Ask& a, bool pad, float H)
{
    dockcam::HandIn in;
    if (g.test)
    {
        in = g.testHand;
        g.testHand.dragX = g.testHand.dragY = 0, g.testHand.notches = 0;
    }
    if (pad && a.hand)
    {
        float rx = 0, ry = 0;
        RightStick(rx, ry);
        if (rx != 0 || ry != 0)
            in.stickX = rx, in.stickY = ry;
    }
    const float x = static_cast<float>(fl::MouseX()), y = static_cast<float>(fl::MouseY());
    const bool down = (fl::MouseButtons() & 2u) != 0 || dimouse::ButtonDown(1);
    if (!a.hand) // (the page's hand: a turn under way ends; none begins, whatever the remembered window lies under)
        MouseRest();
    else if (down && !g.wasDown && x >= a.window.x0 && x < a.window.x1 && y >= a.window.y0 && y < a.window.y1)
        g.turning = true, g.downX = g.lastX = x, g.downY = g.lastY = y;
    else if (!down)
        MouseRest();
    if (g.turning)
    {
        const float k = H > 0 ? 1080 / H : 1;
        in.held = true, in.dragX += (x - g.lastX) * k, in.dragY += (y - g.lastY) * k;
        g.lastX = x, g.lastY = y;
    }
    in.notches += a.notches;
    if (g.pull != 0)
        in.nearer = g.pull;
    return in;
}

// ---- the game's own moves of the camera (opening the dealer, CHANGE VIEW, closing; any room with the player's ship)
// the camera's pose at the share `u` of a way of ours: looking from the start's aimed point to the goal's, each turned about that line
// as its end is (roll), so both ends are the game's own to the last digit
void SteerPose(float u, V3 eye, float m[9])
{
    const State::Steer& s = g.steer;
    if (s.straight)
        return dockcam::RowsOf(dockcam::Slerp(s.from, s.to, u), m);
    const dockcam::Lens plain = {2, 2, 1, 1, 0};
    float look[9], rest[9];
    dockcam::Aim(eye, s.atFrom + (s.atTo - s.atFrom) * u, plain, 1, 1, look);
    dockcam::RowsOf(dockcam::Slerp(s.restFrom, s.restTo, u), rest);
    dockcam::Times(look, rest, m);
}
// ... and its lens there: the view's angle and the far plane as the game's move has them; the near plane comes to the goal's late (a
// pad's track view's 10 m would cut the ship away on the way)
void SteerLens(float u, dockcam::Lens& l, float& fov, float& nearZ, float& farZ)
{
    const roomship::Move& m = g.steer.move;
    fov = m.fromFov + (m.toFov - m.fromFov) * u, farZ = m.fromFar + (m.toFar - m.fromFar) * u;
    nearZ = m.fromNear + (m.toNear - m.fromNear) * (g.steer.straight ? u : u * u * u);
    const float t = std::tan(fov * dockcam::kPi / 360);
    l = LensNow(), l.tanX = g.steer.tanX * t, l.tanY = g.steer.tanY * t, l.nearZ = nearZ;
}
// The near plane a pose of the game's move is drawn with: the move's own, drawn in as far as its box then cuts no wall, floor or ship
// open (the game's own views stand that near a wall too: li_07_deck's track view 1.66 m from one with a 1.66 m plane), never under
// kLeastNear
constexpr float kLeastNear = 0.25f;
float ClearNear(V3 eye, const float m[9], dockcam::Lens l)
{
    const float want = l.nearZ;
    for (const float k : {1.0f, 0.8f, 0.6f, 0.45f, 0.3f, 0.2f, 0.0f})
    {
        l.nearZ = std::max(want * k, kLeastNear);
        if (dockcam::Whole(WallsNow(), &g.body, eye, m, l))
            return l.nearZ;
        if (l.nearZ <= kLeastNear)
            break;
    }
    return std::max(want * 0.2f, kLeastNear);
}
// The game's own goal view cut open even with the least near plane: its eye stands behind a wall it sees through (ku_harajuku_station_
// deck's track view 0.37 m behind one, its picture's foot a black block): the move lands drawn in along that view's own line of sight
// to the first place whose picture is clear (its turn and angle kept; roomship.h EndMove writes the place). False: the goal stays
static constexpr float kLandMost = 6, kLandRoom = 0.6f; // m drawn in at the most; m to the nearest wall there at the least
bool Land(roomship::Move& m)
{
    const dockcam::Walls& walls = WallsNow();
    if (!walls.ok() || !g.body.ok() || g.straight)
        return false;
    dockcam::Lens l = LensNow();
    const float t = std::tan(m.toFov * dockcam::kPi / 360);
    l.tanX = g.steer.tanX * t, l.tanY = g.steer.tanY * t, l.nearZ = kLeastNear;
    const V3 b = At(m.to), f = {-m.to.r[2], -m.to.r[5], -m.to.r[8]};
    const float deep = std::max(4.0f, dockcam::Dot(g.body.mid - b, f)); // (as far ahead as the ship's middle: the line of sight in the open)
    const auto clear = [&](V3 e) {
        return dockcam::Whole(walls, &g.body, e, m.to.r, l) && walls.Ray(e, e + f * deep, true) >= 1 && walls.Near(e, kLandRoom) >= kLandRoom;
    };
    if (clear(b))
        return false;
    for (float k = 0.25f; k <= kLandMost; k += 0.25f)
        if (clear(b + f * k))
            return Put(m.to, b + f * k), true;
    return false;
}
// Its first frame: where its own straight way cuts nothing open (judged as the game flies it: the turn slerped, the lens eased) it
// is left alone; else the way planned round the ship (dockcam.h PlanWay), where it is better. Then every frame of ours: that way's pose
// asked of the move (roomship.h SteerMove: its clock held at its start), and at the way's end the move's own end (roomship.h EndMove:
// its goal to the last digit, then whatever the game does at its end). Our hold ending any way, the move flies on straight from where it
// is to its own goal (fails open)
void PlanSteer(roomship::Move m)
{
    State::Steer& s = g.steer;
        const int count = s.count + 1, steered = s.steered;
        s = State::Steer();
        s.seen = true, s.move = m, s.count = count, s.steered = steered;
            // (under a millimetre and a tenth of a degree: the game's own step draws such a turn in steps of its float's precision, the same
        // picture on many frames: nothing a flight could show)
        const auto none = [&] {
            const dockcam::Quat a = dockcam::QuatOf(m.from.r), b = dockcam::QuatOf(m.to.r);
            return dockcam::Len(At(m.from) - At(m.to)) < 1e-3f && std::fabs(a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z) > std::cos(0.05f * dockcam::kPi / 180);
        };
        s.nothing = none();
        const dockcam::Walls& walls = WallsNow();
        const float t0 = std::tan(m.fromFov * dockcam::kPi / 360);
        if (!g.body.ok() || !(t0 > 0) || g.straight)
            return void(g.why = g.body.ok() ? "the game's own move (TEST straight)" : "the game's own move: the ship not read yet");
        s.tanX = g.now.tanX / t0, s.tanY = g.now.tanY / t0;
        s.landed = Land(m), s.move = m;
        const long long c0 = flclock::CostTicks();
        const V3 a = At(m.from), b = At(m.to);
        dockcam::Path own = dockcam::Straight(a, b);
        const dockcam::Quat qa = dockcam::QuatOf(m.from.r), qb = dockcam::QuatOf(m.to.r);
        dockcam::Judge(own, walls, g.body, 0, [&](float u, V3 eye, float r[9], dockcam::Lens& l) {
            dockcam::RowsOf(dockcam::Slerp(qa, qb, u), r);
            const float fov = m.fromFov + (m.toFov - m.fromFov) * u, t = std::tan(fov * dockcam::kPi / 360);
            l = LensNow(), l.tanX = s.tanX * t, l.tanY = s.tanY * t, l.nearZ = m.fromNear + (m.toNear - m.fromNear) * u;
            if (!g.straight)
                l.nearZ = kLeastNear; // (ClearNear's verdict: clear at some plane of its ladder iff clear at its least; a sixth of the cost)
        });
        s.from = qa, s.to = qb;
        // nothing to fly once landed (the move from the place an earlier move of the game's landed on back to that view's own eye behind
        // its wall: rh02_01_base's opening, 2 s of one picture before the flight to the desk): ended at once, the camera at rest; the
        // game's next move follows when its own scene has it
        if ((s.nothing = none()))
            return void(g.why = "the game's move: nothing to fly"), void(s.way = std::move(own)), void(s.on = s.straight = true), void(s.length = 1e-3f);
        if (own.bad == 0) // (its own way, flown by our clock: its end lands on the goal once, as every way of ours)
            return void(g.why = "the game's move on its own way"), void(s.way = std::move(own)), void(s.on = s.straight = true), void(s.length = m.length);
        // the aimed points: along each end's line of sight, as far as the ship's middle is (4 m at the least)
        const auto ahead = [&](const Pose& p) {
            const V3 f = {-p.r[2], -p.r[5], -p.r[8]};
            return At(p) + f * std::max(4.0f, dockcam::Dot(g.body.mid - At(p), f));
        };
        s.atFrom = ahead(m.from), s.atTo = ahead(m.to);
        const auto restOf = [&](const Pose& p, V3 at) {
            const dockcam::Lens plain = {2, 2, 1, 1, 0};
            float look[9], back[9], rest[9];
            dockcam::Aim(At(p), at, plain, 1, 1, look), dockcam::Turned(look, back), dockcam::Times(back, p.r, rest);
            return dockcam::QuatOf(rest);
        };
        s.restFrom = restOf(m.from, s.atFrom), s.restTo = restOf(m.to, s.atTo);
        dockcam::Path way = dockcam::PlanWay(walls, g.body, a, b, 0, [&](float u, V3 eye, float r[9], dockcam::Lens& l) {
            float fov, nearZ, farZ;
            SteerPose(u, eye, r), SteerLens(u, l, fov, nearZ, farZ);
            l.nearZ = kLeastNear; // (as above: the verdict ClearNear will draw it by)
        }, V3{-m.from.r[2], -m.from.r[5], -m.from.r[8]}, V3{-m.to.r[2], -m.to.r[5], -m.to.r[8]}, g.space.floor);
        g.usWay = flclock::CostUs(c0, flclock::CostTicks());
        const bool round = way.bad < own.bad;
        s.way = std::move(round ? way : own), s.on = true, s.straight = !round, s.bad = s.way.bad, s.steered += round;
        g.why = round ? "the game's move on our way round" : "the game's move on its own way: none round is better";
        s.length = m.length * dockcam::Clamp(s.way.Length() / std::max(dockcam::Len(b - a), 1.0f), 1, 1.6f);
}
// Nobody sees the room: the full-screen map's ground lies whole over it. A move of its camera then has nothing to show and lands at once, for the
// game draws no window of the Neural Net's while one runs (the cursor is off then, and the box's draw 0x45CA00 ends there): a dealer's window
// closing as the map opened left our names and rings for its 2 s over no lanes, planets or sun
bool Unseen() { return h2dock::MapGround() >= 1; }
void SteerGame(float dt)
{
    State::Steer& s = g.steer;
    g.drift = g.askedOn ? dockcam::Len(At(g.now.eye) - At(g.asked)) : -1, g.askedOn = false;
    roomship::Move m;
    if (!roomship::ReadMove(g.now, m))
        return void(s.seen = s.on = false);
    if (!s.seen)
        PlanSteer(m);
    if (!s.on) // (TEST trace: the pose its own step draws this frame, as 0x449990 makes it)
    {
        const float u = dockcam::Ease((m.elapsed + std::max(dt, 0.0f)) / m.length);
        Put(g.wrote, At(m.from) + (At(m.to) - At(m.from)) * u);
        dockcam::RowsOf(dockcam::Slerp(dockcam::QuatOf(m.from.r), dockcam::QuatOf(m.to.r), u), g.wrote.r);
        g.steerNear = m.fromNear + (m.toNear - m.fromNear) * u;
        return;
    }
    s.t = Unseen() ? s.length : s.t + std::min(std::max(dt, 0.0f), 0.1f);
    if (s.t + 0.5f * dt >= s.length) // (this frame's step lands on the move's own goal, its near plane drawn in where it cuts)
    {
        dockcam::Lens l;
        float fov, nearZ, farZ;
        SteerLens(1, l, fov, nearZ, farZ);
        nearZ = ClearNear(At(s.move.to), s.move.to.r, l);
        if (!roomship::EndMove(g.now, nearZ, s.landed ? s.move.to.p : nullptr))
            s.on = false;
        g.wrote = g.asked = s.move.to, g.steerNear = nearZ, g.steerTan[0] = l.tanX, g.steerTan[1] = l.tanY, g.why = "the game's move, its end";
        return;
    }
    const float u = dockcam::Ease(s.t / s.length);
    Pose p;
    Put(p, s.way.Eye(u));
    SteerPose(u, At(p), p.r);
    dockcam::Lens l;
    float fov, nearZ, farZ;
    SteerLens(u, l, fov, nearZ, farZ);
    nearZ = ClearNear(At(p), p.r, l);
    if (!roomship::SteerMove(g.now, p, fov, nearZ, farZ, dt))
        return void(s.on = false), void(g.wrote = g.now.eye);
    g.wrote = g.asked = p, g.askedOn = true, g.steerNear = nearZ, g.steerTan[0] = l.tanX, g.steerTan[1] = l.tanY, g.why = "the game's move on our way";
}
// ... and one we do not fly: a room without the ship, one not read yet, the setting off
void LandUnseen()
{
    if (Unseen() && !g.steer.on && baseinfo::Docked())
        (void)room::LandCameraMove();
}
// Where the camera is not ours: the ship and the room's walls read ahead (the opening move comes before any page), the game's moves
// looked at
void Escort(float dt)
{
    if (!roomship::Read(g.now))
        return void(g.steer.seen = g.steer.on = false);
    modelslot::Engine e;
    bool same = false;
    if (modelslot::EngineNow(e) && roomship::Hardpoints(g.now, g.points))
        Build(e, Ask(), same);
    WallsRead();
    if (!g.now.moving)
        return void(g.steer.seen = g.steer.on = false);
    SteerGame(dt), Say(dt);
}

// The eye asked of a frame of ours, as drawn: where it leaves the line the drawn eye came on by more than kGlideJump in one frame (a
// flight picked anew from rest while the eye still moves, the ship rebuilt as a model is read and its margin pushing the eye out, a
// hold), the drawn eye goes on along its line at its speed and comes to the asked one as a critically damped spring (kGlide): never a
// jump, never a stop at speed. From the last pose written when the frame before was not ours (the game's own move's end)
constexpr float kGlideJump = 0.2f, kGlideShare = 0.5f, kGlide = 7; // m off the line in one frame, and of the two steps; 1/s
V3 Glide(V3 e, float dt)
{
    State::Glide& s = g.glide;
    if (s.tick != g.tick - 1 || !(dt > 0))
    {
        const int caught = s.caught;
        s = State::Glide();
        s.caught = caught, s.drawn = s.e = g.written ? At(g.wrote) : e;
    }
    s.tick = g.tick;
    if (!(dt > 0))
        return s.drawn = s.e = e;
    const float k = std::exp(-kGlide * dt);
    const auto spring = [&](float& x, float& v) {
        const float t = (v + kGlide * x) * dt;
        x = (x + t) * k, v = (v - kGlide * t) * k;
    };
    spring(s.off.x, s.offV.x), spring(s.off.y, s.offV.y), spring(s.off.z, s.offV.z);
    // (a jump: the asked eye's step longer or shorter than its last by more than kGlideJump - a start or a stop at speed too. Its turn
    // is none - a way's bend, or a bound it keeps taking hold, turns it at speed: caught as one it was flown on straight, 1.8 m off
    // rh02_01_base's way home and dropped at its end)
    // Judged as the sweep judges a jump (dockcam_sweep.py jumps(): the step's change over a share of the two steps), a little tighter:
    // a bend of a way flown fast, or a speed that changes as a bound takes hold, is none (caught frame after frame they flew the eye on
    // 2.4 m off its way, li_elite's hpweapon03 in rh01_01_base)
    const V3 expect = s.drawn + s.v * dt, ev = (e - s.e) * (1 / dt), turn = (e - s.e) - s.ve * dt;
    if (dockcam::Len(turn) > kGlideJump && dockcam::Len(turn) > kGlideShare * (dockcam::Len(e - s.e) + dockcam::Len(s.ve) * dt))
        s.off = expect - e, s.offV = s.v - ev, ++s.caught;
    const V3 drawn = e + s.off;
    s.v = (drawn - s.drawn) * (1 / dt), s.ve = ev, s.drawn = drawn, s.e = e;
    return drawn;
}

void Run(float dt, bool pad)
{
    const bool docked = gamemode::Detect(nullptr, nullptr) == gamemode::Mode::Docked && baseinfo::Docked();
    const bool allowed = (coreframe::opts.dockCamera || g.test) && docked;
    const bool want = allowed && g.fed && !winplates::WindowOpen();
    if (!want && g.stage == kOff)
    {
        if ((!g.bodies.empty() || g.walls) && !allowed)
            Forget(), g.walls.reset(), g.wallsOf.clear(), DeviceLost(); // (the picture of the screen too)
        g.why = allowed ? "nothing in hand" : "off, or not docked";
        if (!g.fed)
            g.blocked.clear(); // (the page closed: the next pick is a new one)
        if (allowed)
            Escort(dt);
        return;
    }
    if (!docked)
        return Drop("the base was left"), Forget(); // (switched off with the camera out: it goes home below, as when the page closes)
    if (!roomship::Read(g.now))
        return Drop("no ship in this room, or no camera"), Forget();
    if (g.broken)
        return DropHome(g.broken);
    if (g.stage != kOff && g.now.room == g.room && g.now.camera == g.camera && g.now.ship != g.ship && g.shipArch && dealers::ShipArch() == g.shipArch)
        g.ship = g.now.ship; // (the game makes the same ship anew after a purchase or a sale: the view stays on it; Build reads it again)
    if (g.stage != kOff && (g.now.room != g.room || g.now.camera != g.camera || g.now.ship != g.ship))
        return DropHome("another room, or another ship"), Forget();
    if (!g.now.moving && room::InScene()) // (the game's own flight to a desk and back reads as a scene too: below)
        return Drop("a scene plays"), Forget();
    const int motion = hudrows::g.skinMotion;
    if (g.now.moving) // the game's own move: the camera is its, flown on our way where its own would cut the ship or the room open
    {
        if (g.stage != kOff)
            Drop("the game moves the camera");
        WallsRead();
        return SteerGame(dt), Say(dt);
    }
    g.steer.seen = g.steer.on = false;
    if (g.written && (memcmp(g.now.eye.p, g.wrote.p, 12) != 0 || memcmp(g.now.eye.r, g.wrote.r, 36) != 0))
    {
        g.blocked = KeyOf(g.ask);
        return Drop("another hand is on the camera");
    }
    const std::string key = want ? KeyOf(g.ask) : std::string();
    if (!key.empty() && key == g.blocked)
        return void(g.why = "another hand is on the camera");
    if (want)
        g.blocked.clear();
    modelslot::Engine e;
    if (!modelslot::EngineNow(e))
        return DropHome("no engine");
    const float step = std::min(std::max(dt, 0.0f), 0.1f);
    bool go = want, same = false;
    if (go && !roomship::Hardpoints(g.now, g.points))
    {
        g.mounts.clear(), g.builtOf.clear(), go = false, g.why = "the ship's hardpoints do not read";
        if (g.stage == kOff)
            return; // (nothing taken yet: the camera is not ours to write)
    }
    else if (go && (!Build(e, g.ask, same) || (g.stage == kOff && !WallsRead())))
    {
        if (g.stage == kOff)
            return;
        // (a model still being read: the camera waits where it is, or ends the flight it is on)
        go = !Models();
        same = true;
    }
    else if (go)
    {
        if (g.stage == kOff) // TAKEN: from the pose the camera has
        {
            g.room = g.now.room, g.camera = g.now.camera, g.ship = g.now.ship, g.shipArch = dealers::ShipArch(), g.home = g.now.eye, g.homeNear = g.now.nearZ;
            g.space = dockcam::RoomOf(At(g.now.body), At(g.home), g.body.mid.y + g.body.Support({0, 1, 0}));
            const dockcam::Lens l = LensNow();
            const V3 eye = At(g.home), ahead = {-g.home.r[2], -g.home.r[5], -g.home.r[8]};
            g.mover.Start(g.body.mid, eye, eye + ahead * 20, {l.W / 2, l.H / 2, 0});
            g.hand = dockcam::Hand();
        }
        // the page's panels grow and shrink (0.18 s at every change of side): meanwhile the same shot, its point kept in the window's
        // middle; a new one once the window has stood still, where its size asks for one
        g.windowStill = Same(g.ask.window, g.window) ? g.windowStill + step : 0, g.window = g.ask.window;
        const auto grown = [](float a, float b) { return std::fabs(a - b) > 0.08f * std::max(a, b); };
        const bool resized = g.windowStill > 0.1f && (grown(g.window.x1 - g.window.x0, g.shotFor.x1 - g.shotFor.x0) || grown(g.window.y1 - g.window.y0, g.shotFor.y1 - g.shotFor.y0));
        if (g.stage == kFlies && key == g.key)
        {
            const V3 mid = g.ask.window.mid();
            if (mid.x != g.mover.g[6] || mid.y != g.mover.g[7])
            {
                g.mover.g[6] = mid.x, g.mover.g[7] = mid.y; // (a flight of ours goes to it from where it began)
                if (motion != 0)
                    g.mover.x[6] = mid.x, g.mover.x[7] = mid.y;
                else if (g.mover.Rests())
                    g.mover.since = 0;
            }
        }
        if (key != g.key || !same || resized || g.stage != kFlies)
        {
            go = Pick(e, g.ask, motion != 0);
            if (go)
            {
                if (g.stage == kOff)
                    g.wrote = g.now.eye, g.written = true; // (the flight begins at the game's own view)
                g.key = key, g.stage = kFlies, g.why = "on it";
            }
            else if (g.stage == kOff)
                return;
        }
    }
    if (!go)
        GoHome(motion != 0);
    if (g.stage == kOff)
        return; // (no flight of ours: also the first still frame after the game's own flight with the page closed)
    const dockcam::Lens l = LensNow();
    dockcam::HandIn in;
    if (g.stage == kFlies)
        in = HandNow(g.ask, pad, l.H);
    else
        MouseRest();
    g.pull = 0; // (a page that stops asking zooms no more)
    g.hand.Step(in, step, motion != 0);
    g.light = std::min(1.0f, g.light + step / 0.15f);
    if (State::Flight& f = g.flight; f.on) // a planned way: the eye along it, the aimed point and its place on the picture by the same share
    {
        f.t += step;
        if (f.t >= f.length)
            g.mover.Cut(), f.on = false; // (its end: the goal, at rest)
        else
        {
            const float u = dockcam::Ease(f.t / f.length);
            float q[dockcam::Mover::kN];
            for (int i = 3; i < dockcam::Mover::kN; ++i)
                q[i] = f.from[i] + (g.mover.g[i] - f.from[i]) * u;
            dockcam::Mover::In(g.body.mid, f.way.Eye(u), q);
            std::copy(q, q + dockcam::Mover::kN, g.mover.x), std::fill(g.mover.v, g.mover.v + dockcam::Mover::kN, 0.0f), g.mover.since = 0;
        }
    }
    else
        g.mover.Step(step);
    // (given back once a jump glided over is landed too: never the rest of it at once in the last frame)
    if (g.stage == kHome && g.mover.Rests() && (dockcam::Len(g.glide.off) < 0.02f || g.blind || g.mover.since > 2 * dockcam::kCap))
    {
        if (!roomship::Write(g.now, g.home, false, g.homeNear)) // (to the last digit)
            return Drop("the camera would not be written");
        g.wroteNear = g.homeNear;
        g.wrote = g.home, Say(dt);
        return Drop("given back");
    }
    const V3 at = g.mover.At();
    const V3 raw = g.mover.Eye(g.body.mid);
    const dockcam::Room reach = dockcam::Reach(g.space, raw);
    // (a planned way's own place as it is: its places were kept in bounds and judged when it was planned, PlanWay's fix; kept again between
    // two of them it would jump where the bound's push turns - 1.7 m in a frame round co_curacao_Equip's freighter. The hand's turn off
    // the way is kept)
    const bool onWay = g.flight.on && std::fabs(g.hand.turn) + std::fabs(g.hand.tilt) + std::fabs(g.hand.zoom) < 1e-3f;
    const auto turned = [&](float share) {
        dockcam::Hand h = g.hand;
        h.turn *= share, h.tilt *= share, h.zoom *= share;
        return onWay ? h.Of(raw, at) : dockcam::Keep(g.body, reach, h.Of(raw, at));
    };
    const dockcam::Walls& walls = WallsNow();
    // (a place the hand may turn to: no wall nearer than a rest pose keeps, kWall; none before the aimed point; none cut open by the
    // picture. In a flight, whose way keeps only kPass, the hand so waits for room)
    const auto open = [&](V3 eye1) {
        float m[9];
        dockcam::Aim(eye1, at, l, g.mover.x[6], g.mover.x[7], m);
        return walls.Near(eye1, dockcam::kWall) >= dockcam::kWall && walls.Ray(eye1, at, true) > 0.95f && dockcam::Whole(walls, nullptr, eye1, m, l);
    };
    if (walls.ok() && !g.blind && std::fabs(g.hand.turn) + std::fabs(g.hand.tilt) + std::fabs(g.hand.zoom) > 1e-3f)
    {
        // the player's turn and zoom as far as the walls let them: at once back from one, gently on when it ends; in a flight too, and
        // none where the flight's own place is not open: fails closed
        float lo = 0, hi = std::min(1.0f, g.share + step * 2);
        if (!open(turned(0)))
            hi = 0;
        else if (!open(turned(hi)))
        {
            for (int i = 0; i < 7; ++i)
                (open(turned((lo + hi) / 2)) ? lo : hi) = (lo + hi) / 2;
            hi = lo;
        }
        g.share = hi;
    }
    else
        g.share = 1;
    V3 eye = turned(g.share);
    // (on the way home the clamps let go as it lands: the game's own view, written to the last digit at its end, may stand nearer the
    // ship or farther out than ours keep - rh02_01_base's, 0.95 m in its last frame - and its way was judged whole when planned)
    // (and the mover's goal, which keeps its ball's bounds, is the game's view itself by its end: rh02_01_base's, 0.95 m off)
    if (g.stage == kHome)
    {
        const float u = g.flight.on ? dockcam::Ease(g.flight.t / g.flight.length) : 1.0f;
        eye = eye + (raw - eye) * u + (At(g.home) - dockcam::Mover::Out(g.body.mid, g.mover.g)) * u;
    }
    if (walls.ok() && !g.blind)
    {
        // the last word on every pose written (dockcam.h Uncut): the way from the last picture through no wall and nothing cut open by
        // the picture (else the eye drawn in along the line of sight). Where the hand's share fails it, the flight's own pose, judged
        // when its way was planned; where that fails too, a flight still flies on (never a still), a view at rest stays as it is
        const bool flying = g.flight.on || !g.mover.Rests();
        // (drawn in first, then the way from the last picture judged: a pose drawn in one frame and not the next would flip between
        // two eyes every frame, ku_harajuku_station_deck's way out from its track view)
        // In a flight no pose is drawn in (its way was judged when planned; a draw-in by steps would jump as it flies)
        const auto fits = [&](V3& e1) {
            if (flying)
            {
                float m[9];
                dockcam::Aim(e1, at, l, g.mover.x[6], g.mover.x[7], m);
                return dockcam::Whole(walls, nullptr, e1, m, l) && !(g.written && walls.Ray(At(g.wrote), e1, true) < 1);
            }
            return dockcam::Uncut(walls, g.body, l, e1, at, g.mover.x[6], g.mover.x[7]) && !(g.written && walls.Ray(At(g.wrote), e1, true) < 1);
        };
        if (!fits(eye))
        {
            V3 own = turned(0);
            if (g.share > 0 && fits(own))
                eye = own, g.share = 0;
            else if (!flying)
                return void(roomship::Write(g.now, g.wrote, false, OwnNear())), void(g.wroteNear = OwnNear()), g.stage == kFlies ? TakeOut(e) : void(), Say(dt);
        }
    }
    if (!g.blind)
    {
        // the glide over a jump only where its eye is as clear as the asked one: never carried on into the ship or a wall (lifeboat
        // ku02_02_base: a flight's bend at the ship's bound caught as a jump and flown on straight through the ship). Else as little of
        // it as is clear (the asked eye at the least: fails closed)
        const V3 asked = eye, drawn = Glide(eye, step);
        const auto clear = [&](V3 e1) {
            float m[9];
            dockcam::Aim(e1, at, l, g.mover.x[6], g.mover.x[7], m);
            return dockcam::Whole(walls, &g.body, e1, m, l) && !(walls.ok() && (walls.Ray(asked, e1, true) < 1 || (g.written && walls.Ray(At(g.wrote), e1, true) < 1)));
        };
        if (dockcam::Len(drawn - asked) < 1e-4f || clear(drawn))
            eye = drawn;
        else
        {
            float lo = 0, hi = 1;
            for (int i = 0; i < 6; ++i)
                (clear(asked + (drawn - asked) * ((lo + hi) / 2)) ? lo : hi) = (lo + hi) / 2;
            eye = asked + (drawn - asked) * lo;
            g.glide.off = eye - asked, g.glide.offV = {}, g.glide.drawn = eye; // (the glide goes on from what was drawn)
        }
    }
    Pose p;
    Put(p, eye);
    dockcam::Aim(eye, at, l, g.mover.x[6], g.mover.x[7], p.r);
    if (!roomship::Write(g.now, p, false, OwnNear()))
        return Drop("the camera would not be written");
    g.wroteNear = OwnNear();
    g.wrote = p, g.written = true, Say(dt);
    if (g.stage == kFlies)
        TakeOut(e);
}

// ---- drawn
bool EngineReady(const modelslot::Engine& e, const Pose& eye, const dockcam::Lens& l)
{
    if (!g.camReady && !(g.camReady = modelslot::CameraMake(g_cam)))
        return false;
    if (g_lamps.made < modelslot::kMostLamps && !modelslot::LampsMake(g_lamps))
        return false;
    float* c = reinterpret_cast<float*>(g_cam+ 4);
    memcpy(c, eye.r, 36), memcpy(c + 9, eye.p, 12), g_cam[0x34] = 1; // (its matrices are to be made again)
    // a warm light from above and before it, a cool one from the other side: the room's own lamps are off by this pass
    static const float kDir[3][3] = {{-0.45f, -0.8f, -0.4f}, {0.8f, -0.25f, 0.55f}, {0, 1, 0}};
    static const unsigned char kRgb[3][4] = {{255, 236, 208, 255}, {96, 112, 140, 255}, {48, 48, 56, 255}};
    for (int i = 0; i < 3; ++i)
    {
        float d[3];
        const float n = 1 / std::sqrt(kDir[i][0] * kDir[i][0] + kDir[i][1] * kDir[i][1] + kDir[i][2] * kDir[i][2]);
        for (int k = 0; k < 3; ++k)
            d[k] = kDir[i][k] * n;
        if (!modelslot::LampSet(g_lamps, i, d, kRgb[i]))
            return false;
    }
    const int rect[4] = {0, 0, static_cast<int>(l.W) - 1, static_cast<int>(l.H) - 1};
    return modelslot::LampsOn(g_lamps, 3, g_cam, 70) && modelslot::CameraClip(g_cam, g.now.nearZ, g.now.farZ) &&
           modelslot::CameraAim(e, g_cam, rect, std::atan(l.tanY) * 180 / dockcam::kPi, "dockcam", false);
}
// The ship's own depth, all that is on it but the thing in hand: by this pass the room's is gone. Clipped where the camera's picture
// begins, by the formula of the engine's projection and the wire's (h2_shipwire.cpp)
bool ShipDepth(void* device, const Pose& eye, const dockcam::Lens& l, const char*& why)
{
    const float n = g.now.nearZ, f = g.now.farZ, a = f / (f - n);
    g.lines.clear();
    const auto put = [&](V3 p0, V3 p1, V3 p2) {
        const V3 from[3] = {p0, p1, p2};
        V3 c[3], q[4];
        int k = 0;
        for (int i = 0; i < 3; ++i) // (right, up, ahead)
        {
            const V3 d = from[i] - At(eye);
            c[i] = {d.x * eye.r[0] + d.y * eye.r[3] + d.z * eye.r[6], d.x * eye.r[1] + d.y * eye.r[4] + d.z * eye.r[7],
                    -(d.x * eye.r[2] + d.y * eye.r[5] + d.z * eye.r[8])};
        }
        for (int i = 0; i < 3; ++i)
        {
            const V3 &u = c[i], &v = c[(i + 1) % 3];
            if (u.z >= n)
                q[k++] = u;
            if ((u.z >= n) != (v.z >= n))
                q[k++] = u + (v - u) * ((n - u.z) / (v.z - u.z));
        }
        for (int i = 1; i + 1 < k; ++i)
            for (const V3& p : {q[0], q[i], q[i + 1]})
            {
                const float w = std::max(p.z, n);
                g.lines.push_back({l.W / 2 * (1 + p.x / (w * l.tanX)), l.H / 2 * (1 - p.y / (w * l.tanY)), std::min(1.0f, std::max(0.0f, a * (1 - n / w))), 1 / w, 0});
            }
    };
    for (size_t t = 0; t < g.body.ownerOf.size(); ++t)
        if (g.point < 0 || g.body.ownerOf[t] != g.point)
            put(g.body.points[g.body.tris[t * 3]], g.body.points[g.body.tris[t * 3 + 1]], g.body.points[g.body.tris[t * 3 + 2]]);
    const dockcam::Walls& walls = WallsNow(); // (the room's that can stand before it)
    walls.Before(At(eye), g.shot.at, g.shot.size * 1.2f, g.before);
    for (const uint32_t t : g.before)
        put(walls.at[t * 3], walls.at[t * 3 + 1], walls.at[t * 3 + 2]);
    return renderpicture::DepthOver(device, reinterpret_cast<const renderpicture::LineVtx*>(g.lines.data()), static_cast<uint32_t>(g.lines.size()), why);
}
constexpr float kPaint = 0.66f; // the considered item's own paint (at least 60 %: the brief), the rest the room behind it

// The considered item, see-through: the room behind it copied, the item drawn solid where the ship's depth (ShipDepth) lets it be seen,
// the copy laid back over it thinly. What it does not cover is laid over itself: unchanged
const char* DrawGhost(const modelslot::Engine& e, const Mount& m, const Pose& eye, const dockcam::Lens& l)
{
    if (modelslot::WorldChanged(g.world)) // (the slots' own rule)
        FreeGhost();
    if (g.ghost != m.arch)
    {
        FreeGhost();
        g.ghost = m.arch;
        std::string file = m.body->model->file;
        if (Low(file).rfind("data\\", 0) == 0)
            file.erase(0, 5);
        g.ghostFailed = !modelslot::HolderLoad(g_holder, file.c_str(), g.ghostInst);
        if (g.ghostFailed)
            modelslot::HolderFree(g_holder), memset(g_holder, 0, sizeof g_holder), g.ghostInst = -1, Log("hud2 dock camera: %s would not load", file.c_str());
    }
    if (g.ghostFailed || g.ghostInst == -1)
        return "the considered item's model would not load";
    Pose at;
    if (!PlaceOf(e, m, at))
        return "no place for the considered item";
    float xf[12];
    memcpy(xf, at.r, 36), memcpy(xf + 9, at.p, 12);
    // its box on the screen
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (const shipshape::P3& q : m.body->model->points)
    {
        const V3 w = {at.r[0] * q.v[0] + at.r[1] * q.v[1] + at.r[2] * q.v[2] + at.p[0], at.r[3] * q.v[0] + at.r[4] * q.v[1] + at.r[5] * q.v[2] + at.p[1],
                      at.r[6] * q.v[0] + at.r[7] * q.v[1] + at.r[8] * q.v[2] + at.p[2]};
        float x, y;
        if (!dockcam::Project(At(eye), eye.r, l, w, x, y))
            return "the considered item is behind the eye";
        x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
    }
    const int bx = std::max(0, static_cast<int>(x0) - 3), by = std::max(0, static_cast<int>(y0) - 3);
    const int bw = std::min(static_cast<int>(l.W), static_cast<int>(x1) + 4) - bx, bh = std::min(static_cast<int>(l.H), static_cast<int>(y1) + 4) - by;
    if (bw < 2 || bh < 2)
        return "the considered item is off the screen";
    modelslot::View view;
    if (!modelslot::ViewNow(view))
        return "the game's view does not read";
    if (!render::CopyRegion(g.under, bx, by, bw, bh))
        return "no copy of the room behind it";
    const bool ready = modelslot::Place(e, g.ghostInst, xf) && EngineReady(e, eye, l);
    const bool drew = ready && modelslot::RenderOne(e, g_cam, g.ghostInst, 1.0f, 0x300);
    const bool flushed = modelslot::Flush(e), back = modelslot::ViewBack(view);
    if (!flushed || !back || !ready)
        return g.broken = "the engine's draw of the considered item faulted";
    if (render::BeginPlain())
    {
        const float w = static_cast<float>(bw), h = static_cast<float>(bh);
        const float paint = g.ask.paint < 0 ? kPaint : std::min(g.ask.paint, 1.0f);
        const u32 thin = static_cast<u32>((1 - paint) * 255 + 0.5f) << 24 | 0xFFFFFF;
        render::Sprite(g.under, static_cast<float>(bx) + w / 2, static_cast<float>(by) + h / 2, w, h, 0, thin, false);
        render::End(false);
    }
    return drew ? "" : "the engine's draw of the considered item faulted";
}

void Pieces(const Body& b, const Pose& at, const Pose& eye, int kind)
{
    const h2::ShipLines& l = b.make->out;
    const Pose view = Back(eye);
    for (size_t i = 0; i + 1 < l.from.size() && i < l.part.size(); ++i)
        for (const shipshape::Part& part : b.model->parts)
            if (Low(part.object) == l.part[i])
            {
                Pose own;
                memcpy(own.r, part.turn, 36), memcpy(own.p, part.at.v, 12);
                const Pose v = Mul(view, Mul(at, own));
                h2::WirePiece p;
                p.of = &l, p.part = static_cast<int>(i), p.mount = kind;
                memcpy(p.turn, v.r, 36), memcpy(p.at, v.p, 12);
                g.pieces.push_back(p);
                break;
            }
}
constexpr uint32_t kGun = 0xF5EA52, kThing = 0x7C9CFF, kHull = 0x87C3E0, kPlain = 0xC8D2DC;
const char* DrawWires(void* device, const modelslot::Engine& e, const Pose& eye, const dockcam::Lens& l)
{
    const Mount* m = InHand();
    Pose at;
    const Body* body = nullptr;
    uint32_t rgb = kHull;
    bool considered = false;
    if (m)
    {
        if (m->point < 0 || static_cast<size_t>(m->point) >= g.points.size() || !m->body->ok() || !m->body->make || !PlaceOf(e, *m, at))
            return "what is in hand has no lines";
        const std::string& type = Low(g.points[static_cast<size_t>(m->point)].name);
        body = m->body.get(), considered = m->instance == -1;
        rgb = considered ? kPlain : Starts(type, "hpweapon") || Starts(type, "hpturret") || Starts(type, "hptorpedo") ? kGun : kThing;
    }
    else if (g.point < 0)
    {
        if (g.hull && g.hull->ok() && g.hull->make) // (the store may hold the ship before this one too)
            body = g.hull.get();
        if (!body ||!PlaceNow(e, g.now.instance, at))
            return "the ship has no lines";
    }
    else
        return "an empty hardpoint";
    g.pieces.clear(), g.lines.clear();
    Pieces(*body, at, eye, h2::kLineGun);
    h2::WireView v;
    v.cx = l.W / 2, v.cy = l.H / 2, v.x1 = l.W, v.y1 = l.H, v.focal = l.W / 2 / l.tanX;
    v.nearZ = g.now.nearZ, v.farZ = g.now.farZ, v.scale = l.H / 1080;
    const float far1 = dockcam::Len(g.shot.at - At(eye));
    v.middle = far1, v.radius = std::max(g.shot.size, 0.3f), v.px = h2::WireStyle::kBig;
    const auto pass = [&](float wide, float light) {
        h2::WireStyle s;
        h2::LineStyle& k = s.kind[h2::kLineGun];
        k.rgb = rgb, k.thin = k.wide = wide, k.light = light * g.light * (m && !considered && g.ask.paint >= 0 ? std::min(g.ask.paint, 1.0f) : 1), k.dim = 1, k.need = 0;
        s.nearer = m ? 0.05f : 0.01f;
        h2::DrawWire(g.pieces, v, s, g.lines);
    };
    if (considered)
        pass(1.1f, 0.42f); // (thin, unglowing, no colour of its own)
    else if (m)
        pass(9, 0.10f), pass(4.5f, 0.22f), pass(1.8f, 1);
    else
        pass(5, 0.06f), pass(1.3f, 0.6f);
    static_assert(sizeof(h2::WireVtx) == sizeof(renderpicture::LineVtx), "one vertex");
    const char* why = "";
    renderpicture::LinesOver(device, reinterpret_cast<const renderpicture::LineVtx*>(g.lines.data()), static_cast<uint32_t>(g.lines.size()), why);
    return why;
}
} // namespace

void Sticks(float out[4])
{
    float raw[6] = {};
    u32 buttons = 0;
    if (views::padflight.Raw)
        views::padflight.Raw(raw, &buttons);
    for (int i = 0; i < 4; ++i)
        out[i] = raw[i];
}
void Feed(const Ask& a) { g.ask = a, g.fed = true; }
bool Turning() { return g.turning; }
void TakeTriggers(bool pad, float& lt, float& rt)
{
    float x = 0, y = 0;
    if (g.test)
        x = g.testHand.stickX, y = g.testHand.stickY;
    if (pad)
    {
        float rx = 0, ry = 0;
        RightStick(rx, ry);
        if (rx != 0 || ry != 0)
            x = rx, y = ry;
    }
    g.trigSeen = true;
    g.pull = g.triggers.Step(g.stage == kFlies && (x != 0 || y != 0), lt, rt);
}

void Update(float dt, bool pad)
{
    PutBack(); // (a frame whose room was not drawn)
    if (g.release) // (the pointer is where it was: ours no more)
        g.release = false, hostcalls::g.MouseReleaseTarget ? hostcalls::g.MouseReleaseTarget() : void();
    if (!g.trigSeen && !g.test) // (a press no page asks about is nobody's; the test's word is said once, not each frame)
        g.triggers = dockcam::Triggers();
    g.trigSeen = false;
    if (!coreframe::opts.dockCamera && !g.test && g.stage == kOff) // (switched off in the game's move: it flies on straight from there)
    {
        g.steer.seen = g.steer.on = false, g.fed = false;
        return LandUnseen();
    }
    const long long t0 = flclock::CostTicks();
    if (g.test && !g.fed && !g.testAsk.window.ok()) // (the study's window: 1080p x 643..1277, y 550..986, its height kept)
    {
        int w = 0, h = 0;
        render::ScreenSize(w, h);
        const float k = static_cast<float>(h) / 1080, cx = static_cast<float>(w) / 2;
        g.testAsk.window = {cx - 317 * k, 550 * k, cx + 317 * k, 986 * k};
    }
    if (g.test && !g.fed && g.testAsk.window.ok() && g.testAsk.hardpoint != "off")
        Feed(g.testAsk);
    ++g.tick;
    Run(dt, pad);
    LandUnseen();
    g.wasDown = (fl::MouseButtons() & 2u) != 0 || dimouse::ButtonDown(1); // (also while the camera is away: a button held then is no new press)
    g.fed = false;
    const double us = flclock::CostUs(t0, flclock::CostTicks());
    g.usUpdate += us, g.usUpdateMost = std::max(g.usUpdateMost, us), ++g.frames;
}

static void Shown(void* device);
void Under(void* device)
{
    PutBack();
    if (roomship::Now n; g.steer.on && device && roomship::Read(n)) // TEST (status): the game's move drawn from the pose asked of it
        ++g.steerDrawn, g.steerElse += dockcam::Len(At(n.eye) - At(g.asked)) > 0.01f ? 1 : 0;
    if (!device || g.stage == kOff)
        return;
    render::AtDeviceLost(DeviceLost);
    if (g.stage == kFlies && !g.broken)
        Shown(device);
}
static void Shown(void* device)
{
    const long long t0 = flclock::CostTicks();
    modelslot::Engine e;
    roomship::Now n;
    // (the camera as the room was drawn by it: read back, never from the flight)
    if (!roomship::Read(n) || n.room != g.room || n.camera != g.camera || n.ship != g.ship || !modelslot::EngineNow(e))
        return;
    g.now = n;
    const dockcam::Lens l = LensNow();
    const Mount* m = InHand();
    const char* said = "";
    if (!ShipDepth(device, n.eye, l, said)) // (nothing drawn rather than drawn through the ship)
        return void(g.drew = said);
    if (m && m->instance == -1 && m->body && m->body->ok())
        said = DrawGhost(e, *m, n.eye, l); // (its model is kept while something else is in hand: the player walks over the hardpoints)
    const char* wires = g.broken ? "" : DrawWires(device, e, n.eye, l);
    g.drew = *said ? said : wires;
    const double us = flclock::CostUs(t0, flclock::CostTicks());
    g.usUnder += us, g.usUnderMost = std::max(g.usUnderMost, us), ++g.under_;
}

void GiveBack()
{
    if (g.stage != kOff && roomship::Read(g.now) && g.now.room == g.room && g.now.camera == g.camera && !g.now.moving)
        roomship::Write(g.now, g.home, false, g.homeNear);
    PutBack();
    Drop("hud2 gives back"), Forget();
    g.walls.reset(), g.wallsOf.clear(), g.triggers = dockcam::Triggers();
    g.test = g.fed = false;
    DeviceLost();
    if (g_lamps.made)
        modelslot::LampsDrop(g_lamps);
}
} // namespace h2dockcam
