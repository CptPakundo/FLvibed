// Content.dll's dock queues: the pure pieces (dockqueue.h; the game side: dockqueue_game.cpp). No game: compiled into
// the unit tests (tests\unit\dockqueue_test.cpp).
#include "game/dockqueue.h"

namespace dockq
{
namespace raw
{
// The heartbeat's tick (Content.dll FUN_06f6c250 at 06f6c28a in 1.1 / HD Edition 0.7.1, RVA 0xCC28A): mov ecx,[<docking
// head>]; mov eax,[ecx]; cmp eax,ecx; ...; mov cl,[eax+<never>]; test; jnz; mov cl,[eax+<inside>]; test; jnz; call
// <clock getter>; fstp; mov ecx,[esp+0Ch]; add ecx,<time>; ...; call <elapsed>; fcomp [<time-out: 90.0>]. Unique in
// both builds (the vanilla 1.1 and HD Edition files, 28 Nov 2026).
const char* const kTickSig =
    "8B 0D ?? ?? ?? ?? 8B 01 3B C1 89 B4 24 A4 00 00 00 89 44 24 0C 0F 84 ?? ?? ?? ?? BB 01 00 00 00 EB 04 33 F6 8B FF "
    "8A 48 ?? 84 C9 0F 85 ?? ?? ?? ?? 8A 48 ?? 84 C9 0F 85 ?? ?? ?? ?? E8 ?? ?? ?? ?? DD 5C 24 30 8B 4C 24 0C 83 C1 ?? 51 "
    "8D 54 24 34 52 E8 ?? ?? ?? ?? DC 1D ?? ?? ?? ??";
// CancelShipDocking (FUN_06f6e810 at 06f6e830, RVA 0xCE830): push <waiting list>; ...; mov eax,[<waiting head>]; ...;
// cmp [esi+<ship>],edx; ...; mov eax,[esi+<ship>]; ...; the node unlinked; mov eax,[<waiting size>]; dec eax; mov
// [<waiting size>],eax.
const char* const kCancelSig =
    "8D 4C 24 10 68 ?? ?? ?? ?? 51 33 DB 33 FF E8 ?? ?? ?? ?? 8B 74 24 18 A1 ?? ?? ?? ?? 83 C4 0C 3B F0 74 ?? 8B 54 24 34 "
    "39 56 ?? 75 ?? 3B FB 75 ?? 83 C6 08 56 E8 ?? ?? ?? ?? 8B 74 24 10 83 C4 04 8B F8 8B 46 ?? 57 6A 01 53 50 E8 ?? ?? ?? "
    "?? 8B 44 24 1C 8B 50 04 8B 30 8D 48 04 89 32 8B 10 8B 09 50 89 4A 04 E8 ?? ?? ?? ?? A1 ?? ?? ?? ?? 83 C4 14 48 A3 ?? "
    "?? ?? ??";
// FinishDocking (FUN_06f6e9d0 at 06f6ea4f, RVA 0xCEA4F): the docking node unlinked and freed; mov edx,[<docking size>];
// dec edx; mov [<docking size>],edx; ...; mov eax,[<waiting head>]; mov esi,[eax]; cmp esi,eax (the waiters' retry).
const char* const kFinishSig = "8B 00 8B 50 04 8B 08 89 0A 8B 10 8B 48 04 50 89 4A 04 E8 ?? ?? ?? ?? 8B 15 ?? ?? ?? ?? 83 C4 "
                               "04 4A 89 15 ?? ?? ?? ?? 8B 54 24 68 89 16 A1 ?? ?? ?? ?? 8B 30 3B F0 0F 84";

namespace
{
const u32 kMaxEntries = 256; // every system Content tracks; a handful in practice (a torn list never loops)

bool Rd32(ReadFn read, void* ctx, uintptr_t a, u32& v) { return a && read(a, &v, 4, ctx); }
bool Rd8(ReadFn read, void* ctx, uintptr_t a, u8& v) { return a && read(a, &v, 1, ctx); }
bool Finite(double v) { return v == v && v < 1e300 && v > -1e300; }
} // namespace

const char* ParseLayout(ReadFn read, void* ctx, uintptr_t tick, uintptr_t cancel, uintptr_t finish, Layout& l)
{
    if (!tick || !cancel || !finish)
        return "a signature is missing in Content.dll (another build)";
    u32 dockHead = 0, rel = 0, kickAt = 0, waitObj = 0, waitHead = 0, waitSize = 0, waitSize2 = 0, dockSize = 0,
        dockSize2 = 0, waitHead2 = 0, clockAt = 0;
    u8 never = 0, inside = 0, time = 0, ship = 0, ship2 = 0;
    if (!Rd32(read, ctx, tick + 2, dockHead) || !Rd8(read, ctx, tick + 40, never) || !Rd8(read, ctx, tick + 51, inside) ||
        !Rd32(read, ctx, tick + 61, rel) || !Rd8(read, ctx, tick + 75, time) || !Rd32(read, ctx, tick + 89, kickAt) ||
        !Rd32(read, ctx, cancel + 5, waitObj) || !Rd32(read, ctx, cancel + 24, waitHead) ||
        !Rd8(read, ctx, cancel + 41, ship) || !Rd8(read, ctx, cancel + 68, ship2) ||
        !Rd32(read, ctx, cancel + 107, waitSize) || !Rd32(read, ctx, cancel + 116, waitSize2) ||
        !Rd32(read, ctx, finish + 25, dockSize) || !Rd32(read, ctx, finish + 35, dockSize2) ||
        !Rd32(read, ctx, finish + 46, waitHead2))
        return "the signatures' operands are unreadable";
    // the clock getter the tick calls: fld qword [<clock>]; ret
    const uintptr_t getter = static_cast<uintptr_t>(static_cast<u32>(tick + 65 + rel));
    u8 g[7] = {};
    if (!read(getter, g, sizeof g, ctx) || g[0] != 0xDD || g[1] != 0x05 || g[6] != 0xC3)
        return "the tick's clock call is not the clock getter (fld qword [x]; ret)";
    memcpy(&clockAt, g + 2, 4);
    const auto in = [&](u32 a, u32 n) { return a >= l.image && a + n <= l.imageEnd && a + n > a; };
    if (!in(dockHead, 8) || !in(waitObj, 12) || !in(clockAt, 8) || !in(kickAt, 8) || !in(static_cast<u32>(getter), 7))
        return "a signature's operand is outside Content.dll (another build)";
    // one list object each (std::list: allocator, head +4, size +8): the code that reads its head and its size agrees
    if (waitHead != waitObj + 4 || waitHead2 != waitHead || waitSize != waitObj + 8 || waitSize2 != waitSize)
        return "the waiting list's head, size and object do not agree (another build)";
    if (dockSize != dockHead + 4 || dockSize2 != dockSize)
        return "the docking list's head and size do not agree (another build)";
    if (ship != ship2 || ship < 8 || never < 8 || inside < 8 || time < 8 || ship > 0x40 || never > 0x40 || inside > 0x40 ||
        time > 0x40 || (time & 7) != 0)
        return "the node offsets are implausible (another build)";
    double kick = 0;
    if (!read(kickAt, &kick, sizeof kick, ctx) || !Finite(kick) || kick <= 0 || kick > 3600)
        return "the tick's time-out constant is implausible";
    l.waitHeadAt = waitHead, l.dockHeadAt = dockHead, l.clockAt = clockAt, l.kick = kick;
    l.shipOff = ship, l.insideOff = inside, l.timeOff = time, l.neverOff = never;
    return nullptr;
}

static const char* WalkOne(const Layout& l, ReadFn read, void* ctx, uintptr_t headAt, double clock, const char* name,
                           std::vector<Entry>& out, char* why, size_t whyLen)
{
    out.clear();
    u32 head = 0, size = 0, n = 0, back = 0;
    if (!Rd32(read, ctx, headAt, head) || !Rd32(read, ctx, headAt + 4, size) || !Rd32(read, ctx, head, n) ||
        !Rd32(read, ctx, head + 4, back))
    {
        sprintf_s(why, whyLen, "the %s list is unreadable", name);
        return why;
    }
    if (size > kMaxEntries)
    {
        sprintf_s(why, whyLen, "the %s list's size %u is implausible", name, size);
        return why;
    }
    u32 prev = head;
    for (u32 i = 0; n != head; ++i)
    {
        if (i >= size)
        {
            sprintf_s(why, whyLen, "the %s list is longer than its size %u (changed while read)", name, size);
            return why;
        }
        u32 next = 0, p = 0;
        Entry e;
        u32 idx = 0;
        u8 inside = 0, never = 0;
        if (!Rd32(read, ctx, n, next) || !Rd32(read, ctx, n + 4, p) || !Rd32(read, ctx, n + l.systemOff, e.system) ||
            !Rd32(read, ctx, n + l.shipOff, e.ship) || !Rd32(read, ctx, n + l.targetOff, e.target) ||
            !Rd32(read, ctx, n + l.indexOff, idx) || !Rd8(read, ctx, n + l.insideOff, inside) ||
            !Rd8(read, ctx, n + l.neverOff, never) || !read(n + l.timeOff, &e.time, sizeof e.time, ctx))
        {
            sprintf_s(why, whyLen, "a %s list node is unreadable", name);
            return why;
        }
        e.index = static_cast<int>(idx);
        if (p != prev)
        {
            sprintf_s(why, whyLen, "a %s list node's back link is broken (not a list, or changed while read)", name);
            return why;
        }
        if (!e.system || !e.ship || !e.target || e.index < -1 || e.index > 63 || inside > 1 || never > 1 ||
            !Finite(e.time) || e.time < 0 || e.time > clock + 1)
        {
            sprintf_s(why, whyLen, "a %s list entry is implausible (ship %u target %u index %d time %.3f)", name, e.ship,
                      e.target, e.index, Finite(e.time) ? e.time : -1.0);
            return why;
        }
        e.inside = inside != 0, e.never = never != 0;
        out.push_back(e);
        prev = n;
        n = next;
    }
    if (out.size() != size || back != prev)
    {
        sprintf_s(why, whyLen, "the %s list is shorter than its size %u or its end does not link back", name, size);
        return why;
    }
    return nullptr;
}

const char* Walk(const Layout& l, ReadFn read, void* ctx, Lists& out)
{
    static char why[160]; // (the game thread's; read before the next walk)
    out.waiting.clear(), out.docking.clear();
    out.kick = l.kick;
    if (!read(l.clockAt, &out.clock, sizeof out.clock, ctx) || !Finite(out.clock) || out.clock < 0)
        return "the Content game clock is unreadable or implausible";
    const char* r = WalkOne(l, read, ctx, l.waitHeadAt, out.clock, "waiting", out.waiting, why, sizeof why);
    if (!r)
        r = WalkOne(l, read, ctx, l.dockHeadAt, out.clock, "docking", out.docking, why, sizeof why);
    if (r)
        out.waiting.clear(), out.docking.clear();
    return r;
}
} // namespace raw

bool Fits(u32 type, u32 classes)
{
    switch (type)
    {
    case 1:
    case 2:
    case 6:
        return (classes & kBerths) != 0;
    case 3:
        return (classes & kSmallMoors) != 0;
    case 4:
        return (classes & kMediumMoors) != 0;
    case 5:
        return (classes & kLargeMoors) != 0;
    case 7:
    case 8:
        return true;
    default:
        return false;
    }
}

const char* Holders(const Lists& l, u32 ship, const std::vector<Terminal>& terminals, u32 classes, Queue& q)
{
    q = Queue{};
    if (!l.ok)
        return "the lists are not read";
    if (!ship)
        return "no ship";
    bool found = false;
    for (const Entry& e : l.waiting)
    {
        if (e.ship == ship)
        {
            q.mine = e;
            found = true;
            break;
        }
        ++q.ahead;
    }
    if (!found)
    {
        q.ahead = 0;
        for (const Entry& e : l.docking)
            if (e.ship == ship)
                return "not queued: our ship holds a terminal (granted)";
        return "not queued: our ship is in neither list";
    }
    // the terminals the game can grant us: the one our request names, else each that fits (ChooseDockTerminal)
    for (const Terminal& t : terminals)
        if (q.mine.index >= 0 ? t.index == q.mine.index : Fits(t.type, classes))
            q.fit.push_back(t.index);
    if (q.fit.empty())
        return terminals.empty() ? "the target's terminals are unknown" : "no terminal of the target fits our ship";
    for (const Entry& e : l.docking)
    {
        if (e.target != q.mine.target || e.system != q.mine.system)
            continue;
        bool f = false;
        for (int i : q.fit)
            f = f || i == e.index;
        (f ? q.holders : q.others).push_back(e);
    }
    return nullptr;
}

bool Imminent(int state, float toDest, float speed)
{
    if (state >= 2 && state <= 4)
        return true;
    return state == 1 && toDest >= 0 && speed >= 0 && toDest <= kGotoRange + speed * kLead;
}

const char* Predict(const Lists& l, u32 ship, u32 target, const std::vector<Terminal>& terminals, u32 classes, Queue& q)
{
    q = Queue{};
    if (!l.ok)
        return "the lists are not read";
    if (!ship || !target)
        return "no ship or target";
    for (const Entry& e : l.waiting)
        if (e.ship == ship)
            return kOursQueuedOld;
    for (const Entry& e : l.docking)
        if (e.ship == ship)
            return "our request is in (granted)";
    for (const Terminal& t : terminals)
        if (Fits(t.type, classes))
            q.fit.push_back(t.index);
    if (q.fit.empty())
        return terminals.empty() ? "the target's terminals are unknown" : "no terminal of the target fits our ship";
    for (int t : q.fit)
    {
        bool held = false;
        for (const Entry& e : l.docking)
            held = held || (e.target == target && e.index == t);
        if (!held)
            return "a terminal we fit is free (granted at once)";
    }
    for (const Entry& e : l.docking)
    {
        if (e.target != target)
            continue;
        bool f = false;
        for (int i : q.fit)
            f = f || i == e.index;
        (f ? q.holders : q.others).push_back(e);
    }
    return nullptr;
}

const char* const kOursQueued = "queued: our request is in (the answer on its way)";
const char* const kOursQueuedOld = "our request is in (queued)";

const char* Foretell(const Lists& l, u32 ship, u32 target, const std::vector<Terminal>& terminals, u32 classes,
                     bool imminent, Queue& q, bool& queued)
{
    queued = false;
    q = Queue{};
    if (!l.ok)
        return "the lists are not read";
    if (!ship || !target)
        return "no ship or target";
    for (const Entry& e : l.waiting)
        if (e.ship == ship && e.target == target)
            return queued = true, q.mine = e, nullptr;
    if (!imminent)
        return "the request is not imminent";
    return Predict(l, ship, target, terminals, classes, q);
}

// ---- step 3: the releases ----
namespace
{
// The kick is checked at the heartbeat (1.0 s: Content.dll 0x06FCE770 = 1.0f, SpaceSupport.cpp 58-59), and the Content
// clock steps in whole seconds (docs\game\flight.md "The dock queues": every value read an integer), so an entry's age
// reads up to 1 s short: the bound is the time-out after both.
constexpr float kHeartbeat = 1.0f, kClockStep = 1.0f;
// A ship flying its last line slower than this is not counted along it (stopped, turning back: the estimate would run
// away; the calculator or nothing then)
constexpr float kLineMinSpeed = 5;
// The gate's last phase by the holder's dock state (Common.dll DockBehavior, docs\game\combat.md "The dock maneuver's
// path": 8 the Catmull-Rom spline from the ship into the dock point P2, 9 the move on toward the mount): its path left
// along the spline, then on to the release, at the speed its centre holds. Dock_queue run q7b, 29 Nov 2026
// (research\experience\runs\queuecd_2026-11-29\q7b\queue_7.tsv, tests\unit\fixtures\eta\queue_curve.tsv): holder 479 on
// a curved spline, 1000 m of path against 676 m of straight line - the line at top speed read 3.36 s short; along the
// spline at its speed within 0.5 s every refresh. Its speed fell to 71.5 m/s of 80 on the curve and held there, so a
// speed under the top counts too, while the answer it gives and the answer at the engine's top speed (force / drag: the
// ship gathering its speed back at once) differ by at most kBand s - the truth lies between them. A ship gathering speed
// after its own fresh dock reads far apart: run q5's 202 (research\experience\runs\queuecd_2026-11-29\q5\queue_3.tsv,
// tests\unit\fixtures\eta\queue_accel.tsv) at 7.3 m/s of 80 estimated 41.0 s with 4.0 s to go; run q6's 356 at 73.4
// m/s with 900 m to go 1.0 s long. 0.75 s: inside the first answer's bar (1.0 s) with room for the path's own error
// (up to 0.27 s on the lone legs); fitted on runs q3-q7b (12 lone or alone legs: 0.5 hides run q7b's 479 for 10
// refreshes and shows it again, 1.0 lets q5's 202 show 0.76 s long), NOT PROVEN. Round 2 of the R&D (30 Nov 2026): no
// longer a gate - LastPhase flies the speed forward by the game's own throttle (queue_accel's 202 within 0.10 s on every
// refresh, its 7.3 m/s ones too); the band is still recorded (the `H` row's band cell).
// ... and not over its engine's top speed by more than this share (a push: run q7's 375 read 102.5 m/s of 80 once,
// then swerved; tests\unit\fixtures\eta\queue_bump.tsv). Until run q7b the speed had to be the top within this share:
// run q5's 202 dipped to 0.979 of it on the line after reaching it (its state 8 -> 9); the lone holders at top speed
// (runs q2-q5, 8 legs, 559 refreshes) read 0.9996-1.0000 of it but for q5 queue_4 / queue_5's first refreshes (0.94).
constexpr float kTopShare = 0.03f;
// ... and only while it flies along its path: the cosine of its velocity to the path's way at least this (state 8 the
// spline's tangent, state 9 the line to the mount; until run q7b the line to the mount in both - run q7b's 479 on its
// curved spline read 0.45 to the mount while the spline's way held it within 0.5 s).
// Dock_queue run q6, 29 Nov 2026 (research\experience\runs\queuecd_2026-11-29\q6\queue_4.tsv, tests\unit\fixtures\eta\
// queue_turn.tsv): holder 259, a formation's follower left alone, at top speed (77.6-80.0 of 80) in state 8 but flying
// the gate's curve after a turn at 10 m/s: the cosine to the mount 0.43 -> 0.24, the straight line 8.4 -> 13.1 s while
// the grant came in 5.9 -> 3.9 s (8.95 s off); along its spline within 0.5 s. Every row within the bar on runs q3-q6
// read >= 0.9588 to the mount (the lone legs 0.993-0.9995, q5's 202 0.977); along the spline the clean lone legs read
// >= 0.9997, run q7b's 479 >= 0.996. 0.90: a ship 26 deg off its way covers its path about 10 % slower than its speed.
constexpr float kAimMin = 0.90f;

float Dist3(const float a[3], const float b[3])
{
    const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return std::sqrt(x * x + y * y + z * z);
}

// The force law along the path left and the disturbance hold (Released's note in dockqueue.h). Fitted on the lone /
// alone legs of dock_queue runs q3-q8b (29 Nov 2026, the fixer's sweep scratch\rnd1\qr4.py, round 1 of the R&D): the
// answer at the held speed read 0.36-0.67 s long at the first refresh of every straight leg (the ship still gathering
// the last 2-5 m/s of its 80: the error = the band exactly), the force law -0.02..+0.03 s there; q6's 259 (turning, its
// nose off its velocity) 0.68 s by the acceleration's settling speed alone, 0.13 by the nose's heading alone, 0.31 the
// mean; q7b's 479 (a curved spline, its speed falling on the curve later) 0.53 s worst by any of them (NOT met).
// A read more than kStale s after the last starts a new track (nothing carried over).
// Round 2 of the R&D (30 Nov 2026): the force law's estimate is replaced by LastPhase (the game's own steering); the
// track keeps the disturbance hold and the follower's t. kHoldOnRebuild: a spline rebuilt in state 8 sets off the hold
// (R4 as written). LastPhase reckons the game's rebuild (its carried t) - false would show through it (run j1b queue_6:
// rebuilt on every other refresh over 75 % of its state 8).
constexpr float kStale = 0.5f, kSteady = 0.15f, kRebuilt = 0.5f;
constexpr int kCalm = 3;
constexpr bool kHoldOnRebuild = true;
bool Fresh(const Holder& h, const Track& t)
{
    const double now = h.game >= 0 ? h.game : h.in.now;
    const float dt = t.game >= 0 ? static_cast<float>(now - t.game) : -1;
    return dt > 0.02f && dt <= kStale;
}
float Follow(const Holder& h, Release& r, Track& t, float est, float top)
{
    const arrival::In& in = h.in;
    const double now = h.game >= 0 ? h.game : in.now;
    const float dt = t.game >= 0 ? static_cast<float>(now - t.game) : -1;
    const bool fresh = Fresh(h, t);
    if (!fresh)
    {
        const int peak = t.peak; // (Released's restart memory: kept, it ages on its own clock)
        const double peakAt = t.peakAt;
        t = Track{};
        t.peak = peak, t.peakAt = peakAt;
    }
    const float speed = r.speed;
    bool rebuilt = false;
    if (kHoldOnRebuild && fresh && t.in8 && in.dp.state == 8 && in.dp.spline)
        for (int j = 0; j < 4; ++j)
            rebuilt = rebuilt || Dist3(in.dp.sp[j], t.sp[j]) > kRebuilt;
    const bool over = top > 1 && speed > (1 + kTopShare) * top;
    const bool off = fresh && t.shown && !(r.along >= kAimMin);
    r.trig = rebuilt || over || off;
    bool disturbed = fresh && t.disturbed;
    int calm = fresh ? t.calm : 0;
    if (r.trig)
        disturbed = true, calm = 0;
    else if (disturbed)
    {
        const bool steady = r.how == 'l' && t.est >= 0 && std::fabs(est - (t.est - dt)) <= kSteady;
        calm = steady ? calm + 1 : 0;
        if (calm >= kCalm)
            disturbed = false;
    }
    if (disturbed && r.how == 'l')
        r.how = 'd';
    t.game = now, t.speed = speed, t.est = est, t.calm = calm, t.disturbed = disturbed;
    t.in8 = in.dp.state == 8 && in.dp.spline;
    t.t = t.in8 ? r.t : -1;
    memcpy(t.sp, in.dp.sp, sizeof(t.sp));
    t.shown = r.how == 'l';
    return est;
}
} // namespace

float ArcLeft(const float p[4][3], const float me[3], float way[3], float& off)
{
    constexpr int kSteps = 64;
    float pts[kSteps + 1][3];
    for (int i = 0; i <= kSteps; ++i)
        flight::SplinePoint(p, static_cast<float>(i) / kSteps, pts[i]);
    int at = 0;
    float best = -1, u = 0;
    for (int i = 0; i < kSteps; ++i)
    {
        float ab[3], am[3];
        for (int k = 0; k < 3; ++k)
            ab[k] = pts[i + 1][k] - pts[i][k], am[k] = me[k] - pts[i][k];
        const float l2 = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2];
        const float t = l2 > 0 ? std::clamp((am[0] * ab[0] + am[1] * ab[1] + am[2] * ab[2]) / l2, 0.0f, 1.0f) : 0;
        float q[3];
        for (int k = 0; k < 3; ++k)
            q[k] = pts[i][k] + ab[k] * t;
        const float d = Dist3(q, me);
        if (best < 0 || d < best)
            best = d, at = i, u = t;
    }
    off = best;
    const float seg = Dist3(pts[at], pts[at + 1]);
    for (int k = 0; k < 3; ++k)
        way[k] = seg > 0 ? (pts[at + 1][k] - pts[at][k]) / seg : 0;
    float left = (1 - u) * seg;
    for (int i = at + 1; i < kSteps; ++i)
        left += Dist3(pts[i], pts[i + 1]);
    return left;
}

float LineAim(const Holder& h)
{
    const arrival::In& in = h.in;
    if (!in.meOk)
        return -2;
    for (const arrival::Bay& b : in.bays)
        if (b.index == h.e.index)
        {
            const float d = Dist3(in.me, b.mount);
            const float v = std::sqrt(in.vel[0] * in.vel[0] + in.vel[1] * in.vel[1] + in.vel[2] * in.vel[2]);
            if (!(d > 1) || !(v > 0.1f))
                return -2;
            const float c = (in.vel[0] * (b.mount[0] - in.me[0]) + in.vel[1] * (b.mount[1] - in.me[1]) +
                             in.vel[2] * (b.mount[2] - in.me[2])) / (d * v);
            return c == c ? std::clamp(c, -1.0f, 1.0f) : -2;
        }
    return -2;
}

namespace
{
// LastPhase's constants: the game's (SplineMoveIdea: StepNumerator 10, ExtrapolateBase 50, the bank factor's floor 0.1;
// common_splinemoveidea.cpp 50-51, 318) and the integration's own (its step, the path table's samples)
constexpr float kFollowerStep = 10.0f, kFarBonus = 50.0f, kBankMin = 0.1f, kSteerDt = 1.0f / 30;
constexpr int kPathSamples = 128, kNearSamples = 256;
constexpr float kSteerMax = 120.0f; // s: no answer past this

float NearestT(const float p[4][3], const float me[3])
{
    float best = -1, bt = 0, pt[3];
    for (int i = 0; i <= kNearSamples; ++i)
    {
        const float t = static_cast<float>(i) / kNearSamples;
        flight::SplinePoint(p, t, pt);
        const float d = Dist3(pt, me);
        if (best < 0 || d < best)
            best = d, bt = t;
    }
    float lo = std::max(0.0f, bt - 1.0f / kNearSamples), hi = std::min(1.0f, bt + 1.0f / kNearSamples), a[3], b[3];
    for (int i = 0; i < 24; ++i)
    {
        const float m1 = lo + (hi - lo) / 3, m2 = hi - (hi - lo) / 3;
        flight::SplinePoint(p, m1, a), flight::SplinePoint(p, m2, b);
        if (Dist3(a, me) < Dist3(b, me))
            hi = m2;
        else
            lo = m1;
    }
    return 0.5f * (lo + hi);
}

// ICRSplineSegment::get_t_from_point (common_crspline.cpp 114-142): forward from `t0` while the distance does not grow
float ForwardT(const float p[4][3], const float at[3], float t0, float step)
{
    float pt[3];
    flight::SplinePoint(p, t0, pt);
    float best = Dist3(pt, at), t = t0;
    for (int i = 0; i < 1000 && t < 2; ++i)
    {
        flight::SplinePoint(p, t + step, pt);
        const float d = Dist3(pt, at);
        if (d > best)
            break;
        best = d, t += step;
    }
    return t;
}

// a unit vector turned toward unit `to` by at most `ang` rad
void TurnToward(float v[3], const float to[3], float ang)
{
    const float c = std::clamp(v[0] * to[0] + v[1] * to[1] + v[2] * to[2], -1.0f, 1.0f), a = std::acos(c);
    if (a <= ang || a < 1e-6f)
    {
        memcpy(v, to, 3 * sizeof(float));
        return;
    }
    float q[3] = {to[0] - v[0] * c, to[1] - v[1] * c, to[2] - v[2] * c};
    const float ql = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
    if (!(ql > 1e-6f))
        return;
    float n = 0;
    for (int k = 0; k < 3; ++k)
        v[k] = v[k] * std::cos(ang) + q[k] / ql * std::sin(ang), n += v[k] * v[k];
    n = std::sqrt(n);
    for (int k = 0; k < 3; ++k)
        v[k] /= n;
}

// the planned path: the spline from t0 to its end, then on from P2 along the way
struct Path
{
    float pts[kPathSamples + 1][3] = {};
    float s[kPathSamples + 1] = {};
    float way[3] = {};
    float arc = 0; // the spline's part
    void At(float x, float out[3]) const
    {
        if (x >= arc)
        {
            for (int k = 0; k < 3; ++k)
                out[k] = pts[kPathSamples][k] + way[k] * (x - arc);
            return;
        }
        if (x <= 0)
        {
            memcpy(out, pts[0], sizeof(pts[0]));
            return;
        }
        int lo = 0, hi = kPathSamples;
        while (hi - lo > 1)
        {
            const int m = (lo + hi) / 2;
            if (s[m] <= x)
                lo = m;
            else
                hi = m;
        }
        const float f = s[hi] > s[lo] ? (x - s[lo]) / (s[hi] - s[lo]) : 0;
        for (int k = 0; k < 3; ++k)
            out[k] = pts[lo][k] + (pts[hi][k] - pts[lo][k]) * f;
    }
};
} // namespace

float LastPhase(const Holder& h, const arrival::Bay& bay, float reach, float carriedT, float& t, float& bank)
{
    t = -1, bank = -1;
    const arrival::In& in = h.in;
    const float top = in.modelOk ? in.m.engine.top() : 0, tau = in.modelOk ? in.m.engine.tau() : 0;
    const float speed = std::sqrt(in.vel[0] * in.vel[0] + in.vel[1] * in.vel[1] + in.vel[2] * in.vel[2]);
    if (!(top > 1 && top < 1e5f && tau > 0 && tau < 10) || !in.meOk)
        return -1;
    const float fade = 1 - std::exp(-kSteerDt / tau);
    float v = speed, time = 0;
    // the line on at full throttle (EnterState 9 for a gate: the move to the saved point along the way)
    const auto line = [&]() -> float {
        const float rest = std::max(0.0f, Dist3(in.me, bay.mount) - reach);
        for (float x = 0; time < kSteerMax; time += kSteerDt)
        {
            if (x >= rest)
                return time - (x - rest) / std::max(v, 1.0f);
            v += (top - v) * fade, x += v * kSteerDt;
        }
        return -1;
    };
    if (in.dp.state == 9)
        return line();
    if (in.dp.state != 8 || !in.dp.spline || !(in.shipRadius > 0))
        return -1;
    const float(&sp)[4][3] = in.dp.sp;
    const float chord = Dist3(sp[1], sp[2]);
    const float wl = std::sqrt(in.dp.facing[0] * in.dp.facing[0] + in.dp.facing[1] * in.dp.facing[1] +
                               in.dp.facing[2] * in.dp.facing[2]);
    if (!(chord > 1) || !(wl > 0.5f && wl < 1.5f))
        return -1;
    const float t0 = NearestT(sp, in.me);
    if (t0 > 1 - 1e-3f) // (past the spline's end, or a spline not built from it: the line from where it is, as Released)
        return line();
    Path path;
    for (int k = 0; k < 3; ++k)
        path.way[k] = in.dp.facing[k] / wl;
    for (int i = 0; i <= kPathSamples; ++i)
    {
        flight::SplinePoint(sp, t0 + (1 - t0) * i / kPathSamples, path.pts[i]);
        path.s[i] = i ? path.s[i - 1] + Dist3(path.pts[i - 1], path.pts[i]) : 0;
    }
    path.arc = path.s[kPathSamples];
    // the follower's t: carried (searched forward on this spline, as the game does after a rebuild) or the nearest; its
    // reference stands that far along the path (the spline's t to metres by its arc over its chord)
    t = carriedT >= 0 ? std::max(t0, ForwardT(sp, in.me, carriedT, kFollowerStep / chord)) : t0;
    const float k = 1 - t0 > 1e-3f ? path.arc / (chord * (1 - t0)) : 1;
    const float ref0 = std::max(0.0f, (t - t0) * chord * k);
    const float rel = path.arc + Dist3(sp[2], bay.mount) - reach;
    if (!(rel > 0))
        return 0;
    const float L = top * tau, far = (in.shipRadius + kFarBonus) * k;
    float hd[3] = {in.vel[0], in.vel[1], in.vel[2]};
    for (float x = 0; time < kSteerMax; time += kSteerDt)
    {
        if (x >= rel)
            return time - (x - rel) / std::max(v, 1.0f);
        float pos[3], next[3], tg[3];
        path.At(x, pos), path.At(x + 1, next);
        const float tl = Dist3(next, pos);
        for (int j = 0; j < 3; ++j)
            tg[j] = tl > 0 ? (next[j] - pos[j]) / tl : path.way[j];
        if (time == 0)
        {
            if (speed > 1)
                for (float& c : hd)
                    c /= speed;
            else
                memcpy(hd, tg, sizeof(hd));
        }
        else if (in.m.turnRate > 0)
            TurnToward(hd, tg, in.m.turnRate * kSteerDt);
        else
            memcpy(hd, tg, sizeof(hd));
        float b = 1;
        if (x < path.arc)
        {
            float look[3], fp[3], d[3];
            path.At(std::max(std::max(ref0, x), x + L) + far, fp);
            for (int j = 0; j < 3; ++j)
                look[j] = pos[j] + hd[j] * L, d[j] = fp[j] - look[j];
            const float dl = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
            b = dl > 0 ? std::clamp((d[0] * hd[0] + d[1] * hd[1] + d[2] * hd[2]) / dl, kBankMin, 1.0f) : 1;
        }
        if (time == 0)
            bank = b;
        v += (b * top - v) * fade;
        x += v * kSteerDt * std::max(0.0f, hd[0] * tg[0] + hd[1] * tg[1] + hd[2] * tg[2]);
    }
    return -1;
}

Release Released(const Holder& h, double clock, double kick, arrival::Memo& memo, Track* track)
{
    Release r;
    const Entry& e = h.e;
    const arrival::In& in = h.in;
    const bool timesOut = !e.inside && !e.never && h.formationOk && !h.follower && h.followers == 0;
    if (timesOut)
        r.bound = std::max(0.0f, static_cast<float>(kick - (clock - e.time)) + kHeartbeat + kClockStep);
    if (e.inside)
        return r.why = "launching or moored (released by leaving the dock point: not modelled)", r;
    if (e.never)
        return r.why = "its dock never times out (not an AI dock)", r;
    // a quit (dockqueue.h kQuitGone): its object gone, its behaviour switched away from its dock, its dock restarted -
    // the game cancels its entry and grants the next waiter at once, nothing in its motion before it foretells it
    // (report_rules_research.md, 30 Nov 2026: DockCancel from Disengage, CancelShipDocking, a new request)
    const bool mode = h.behavior != kModeNotRecorded;
    if (mode && h.gone)
        return r.why = kQuitGone, r;
    if (!h.formationOk)
        return r.why = "its formation is unread", r;
    if (h.follower)
        return r.why = h.seen ? h.seen : "a formation's follower (docks after its leader: not modelled)", r;
    if (h.followers < 0)
        return r.why = "its formation's followers are unread", r;
    if (h.followers > 0)
        return r.why = "it leads a formation (its followers hold the terminal after it: not modelled)", r;
    if (mode && h.behavior < 0)
        return r.why = "its behaviour is unread", r;
    if (mode && h.behavior != 7 && !h.viaFlee)
        return r.why = kQuitSwitch, r;
    if (!in.meOk)
        return r.why = "its position is unread", r;
    if (!in.read || in.dp.state < 1 || in.dp.state > 9)
        return r.why = "its dock state is unread", r;
    if (mode && track)
    {
        // a restart: back below state 8 after a state 8 / 9 read on this track (kStale between reads)
        const double now = h.game >= 0 ? h.game : in.now;
        if (!(track->peakAt >= 0 && now >= track->peakAt && now - track->peakAt <= kStale))
            track->peak = 0;
        track->peakAt = now;
        if (track->peak >= 8 && in.dp.state < 8)
            return r.why = kQuitRestart, r;
        track->peak = std::max(track->peak, in.dp.state);
    }
    const arrival::Bay* bay = nullptr;
    for (const arrival::Bay& b : in.bays)
        if (b.index == e.index)
            bay = &b;
    if (!bay || !(bay->radius > 0))
        return r.why = "its bay is unread", r;
    if (!h.hpOk)
        return r.why = "its hpmount is unread", r;
    // the release: its hpmount within the radius of the mount, the hpmount carried ahead of its centre toward it
    const float d = Dist3(in.me, bay->mount);
    float ahead = 0;
    if (d > 1)
        for (int k = 0; k < 3; ++k)
            ahead += (h.hp[k] - in.me[k]) * (bay->mount[k] - in.me[k]) / d;
    r.reach = bay->radius + ahead;
    const u32 flags = in.dp.flags;
    const bool hole = (flags & 0x800) != 0, gate = in.dp.lane || in.dp.bay;
    float est = -1;
    if (hole || (in.dp.lane && in.dp.state >= 8))
    {
        // a hole's flight in after its grant, a lane ring's last line: straight at the mount at the speed it closes
        // (not yet seen queued: their own kinds, never shown)
        const float closing = d > 1 ? (in.vel[0] * (bay->mount[0] - in.me[0]) + in.vel[1] * (bay->mount[1] - in.me[1]) +
                                       in.vel[2] * (bay->mount[2] - in.me[2])) / d
                                    : 0;
        if (!(closing >= kLineMinSpeed))
            return r.why = "not closing on its bay", r;
        est = std::max(0.0f, d - r.reach) / closing, r.how = hole ? 'h' : 'r';
    }
    else if (gate && in.dp.state >= 8)
    {
        // a jump gate's last phase (kBand's note): state 8 the spline's arc left to the dock point P2, then the
        // line from P2 to the release; state 9 the line from the ship. The release where the hpmount meets the sphere,
        // the hpmount ahead along the ship's nose (it flies nose first onto the line: its offset on the line to the
        // mount swings while it turns - run q7's 375, 60 m ahead, read 50 on that line in its swerve)
        const float nose[3] = {-in.back[0], -in.back[1], -in.back[2]};
        const float nl = std::sqrt(nose[0] * nose[0] + nose[1] * nose[1] + nose[2] * nose[2]);
        if (!(nl > 0.9f && nl < 1.1f))
            return r.why = "its nose is unread", r;
        float fwd = 0;
        for (int k = 0; k < 3; ++k)
            fwd += (h.hp[k] - in.me[k]) * nose[k] / nl;
        r.reach = bay->radius + fwd;
        const float speed = std::sqrt(in.vel[0] * in.vel[0] + in.vel[1] * in.vel[1] + in.vel[2] * in.vel[2]);
        r.speed = speed;
        if (in.dp.state == 8)
        {
            if (!in.dp.spline)
                return r.why = "its spline is unread (state 8)", r;
            float way[3], off = 0;
            r.arc = ArcLeft(in.dp.sp, in.me, way, off);
            // (past the spline's end, or a spline not built from it: the line from where it is)
            r.path = r.arc > 0 ? r.arc + Dist3(in.dp.sp[2], bay->mount) - r.reach : d - r.reach;
            r.along = speed > 0.1f ? (in.vel[0] * way[0] + in.vel[1] * way[1] + in.vel[2] * way[2]) / speed : -2;
        }
        else
            r.path = d - r.reach, r.along = LineAim(h);
        if (!(r.along > -1.5f && r.along * speed >= kLineMinSpeed))
            return r.why = "not flying along its path", r;
        r.how = 'l';
        // (recorded: the answer at its speed less the one at its engine's top, the gate before LastPhase; kBand's note)
        const float top = in.modelOk ? in.m.engine.top() : 0;
        if (top > 1 && top < 1e5f)
            r.band = speed < top ? std::max(0.0f, r.path) * (1 / speed - 1 / top) : 0;
        // the game's steering flown forward from here (LastPhase), the follower's t carried while the track is fresh
        const bool carried = track && in.dp.state == 8 && track->t >= 0 && track->in8 && Fresh(h, *track);
        est = LastPhase(h, *bay, r.reach, carried ? track->t : -1, r.t, r.bank);
        if (est < 0)
            return r.why = "its last phase is unread (its engine, radius, way or spline)", r;
        // shown only at or under its engine's top (a push read over it: kTopShare) and flying along its path (kAimMin)
        if (!(top > 1 && speed <= (1 + kTopShare) * top))
            r.how = 'a';
        else if (!(r.along >= kAimMin))
            r.how = 't';
        if (track)
            est = Follow(h, r, *track, est, top);
    }
    else
    {
        // the calculator on its own reads: a gate's to its dock point (the spline's end), then the line on from there
        // to the release at its engine's speed; a berth's ends on the docking sphere by the centre (kBayEnd), the
        // hpmount ahead of it reaching the sphere that much sooner at the cap
        arrival::Parts parts;
        const float calc = arrival::Eta(in, memo, parts);
        if (calc < 0)
            return r.why = "the calculator has no answer for it", r;
        if (gate)
        {
            const float top = in.modelOk ? in.m.engine.top() : 0;
            if (!(top > 1))
                return r.why = "its engine is unread", r;
            est = std::max(0.0f, calc + (Dist3(in.dp.dest, bay->mount) - r.reach) / top), r.how = 'c';
        }
        else
            est = std::max(0.0f, calc - ahead / arrival::kBerthCap), r.how = 'b';
    }
    if (!(est >= 0 && est < 1e6f))
        return r.why = "its estimate is implausible", r;
    r.est = r.bound >= 0 ? std::min(est, r.bound) : est;
    return r;
}

bool Proven(char how) { return how == 'l'; }

const char* const kQuitGone = "quit: its ship is gone (destroyed, or left: its entry ends)";
const char* const kQuitSwitch = "quit: its behaviour is no longer Dock or a Flee to a dock (a switch: its entry cancelled)";
const char* const kQuitRestart = "quit: its dock restarted (its state back below 8 after 8: its entry cancelled)";

const char* QuitKind(const char* why)
{
    if (!why)
        return nullptr;
    const std::string w = why;
    return w == kQuitGone ? "destroyed" : w == kQuitSwitch ? "switch" : w == kQuitRestart ? "restart" : nullptr;
}

Wait WaitOf(const Queue& q, const std::vector<Release>& rel)
{
    Wait w;
    const char* unproven = nullptr;
    if (q.ahead > 0)
        return w.why = "ships wait ahead of ours", w;
    if (q.fit.empty())
        return w.why = "no terminal we fit", w;
    if (rel.size() != q.holders.size())
        return w.why = "the holders' releases are not all read", w;
    for (int t : q.fit)
    {
        int n = 0;
        size_t at = 0;
        for (size_t i = 0; i < q.holders.size(); ++i)
            if (q.holders[i].index == t)
                ++n, at = i;
        if (n == 0)
            return w = Wait{}, w.why = "a terminal we fit has no holder (a moving target, or the grant due)", w;
        if (n > 1)
            return w = Wait{}, w.why = "several ships hold a terminal we fit (a convoy)", w;
        const Release& r = rel[at];
        if (r.est < 0)
            return w = Wait{}, w.why = r.why ? r.why : "a holder's release is not known", w;
        w.seconds = w.seconds < 0 ? r.est : std::min(w.seconds, r.est);
        if (r.bound >= 0) // (the soonest terminal frees by its bound at the latest)
            w.bound = w.bound < 0 ? r.bound : std::min(w.bound, r.bound);
        if (!Proven(r.how) && !unproven)
            unproven = r.how == 'a'   ? "a holder's last phase at a gate over its engine's top speed (pushed: not shown)"
                       : r.how == 't' ? "a holder's last phase at a gate flown off its path (turning: not shown)"
                       : r.how == 'd' ? "a holder disturbed (spline rebuilt, over its top, off its path: not shown)"
                       : r.how == 'c' ? "a holder's release by the calculator (not proven on a recorded leg: not shown)"
                       : r.how == 'b' ? "a holder's release at a berth (not yet proven on a recorded leg: not shown)"
                       : r.how == 'r' ? "a holder's last line at a lane ring (not yet proven on a recorded leg: not shown)"
                       : r.how == 'h' ? "a holder's line into a hole (not yet proven on a recorded leg: not shown)"
                                      : "a holder's release of an unknown kind (not shown)";
    }
    w.shown = w.seconds >= 0 && !unproven;
    w.why = unproven;
    return w;
}

// ---- the formation memory ----
void FormationMemory::Reset()
{
    recs_.clear();
    last_ = clock_ = -1;
    have_ = false;
}

void FormationMemory::Look(const Lists& l, double now, u32 load, ReadFn read, void* ctx)
{
    if (!l.ok)
        return;
    // another game: a load, or the entries' clock run back (a fresh Content.dll: its clock starts again; ship ids are
    // reused across games, so nothing is carried over)
    if (have_ && (load != load_ || l.clock + 1 < clock_))
        Reset();
    const bool fresh = have_ && now >= last_ && now - last_ <= kMaxGap;
    std::vector<Rec> next;
    next.reserve(l.docking.size());
    for (const Entry& e : l.docking)
    {
        const Rec* old = nullptr;
        for (const Rec& r : recs_)
            if (r.ship == e.ship && r.target == e.target && r.system == e.system)
                old = &r;
        bool twice = false; // (an entry listed twice: one record)
        for (const Rec& r : next)
            twice = twice || (r.ship == e.ship && r.target == e.target && r.system == e.system);
        if (twice)
            continue;
        Rec r;
        r.ship = e.ship, r.target = e.target, r.system = e.system;
        if (old)
            r.v = old->v;
        else if (!fresh)
            r.v = 'u';
        else
        {
            const int f = read ? read(e.ship, ctx) : -1;
            r.v = f > 0 ? 'f' : f == 0 ? 'n' : 'r';
        }
        next.push_back(r);
    }
    recs_.swap(next); // (the entries gone from the list dropped)
    last_ = now, clock_ = l.clock, load_ = load, have_ = true;
}

char FormationMemory::Of(const Entry& e) const
{
    for (const Rec& r : recs_)
        if (r.ship == e.ship && r.target == e.target && r.system == e.system)
            return r.v;
    return '-';
}

void FormationMemory::Mark(const Entry& e)
{
    for (Rec& r : recs_)
        if (r.ship == e.ship && r.target == e.target && r.system == e.system)
            r.v = 'f';
}

const char* FormationMemory::Why(char v)
{
    switch (v)
    {
    case 'n':
        return nullptr;
    case 'f':
        return "its entry seen in a formation (a follower docks after its leader: not modelled)";
    case 'u':
        return "its entry appeared before the formation memory watched (its formation then not known)";
    case 'r':
        return "its formation was unread when its entry appeared";
    default:
        return "its entry is not in the formation memory";
    }
}

// ---- the recorder's rows ----
std::string HolderRow(double now, double game, const Holder& h, const Release& r)
{
    // (28 numbers of at most ~16 characters, the why under 160: well inside; sprintf_s stops the game on an overflow)
    char b[1024];
    sprintf_s(b,
              "H\t%.6f\t%.6f\t%u\t%u\t%u\t%d\t%d\t%d\t%.3f\t%d\t%d\t%d\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%c\t%.9g\t%d\t"
              "%.160s\t%.9g\t%.9g\t%.9g\t%.9g\t%.9g\t%d\t%.9g\t%.9g\t%d\t%d\t%d\n",
              now, game, h.e.ship, h.e.target, h.e.system, h.e.index, h.e.inside ? 1 : 0, h.e.never ? 1 : 0, h.e.time,
              h.formationOk ? 1 : 0, h.follower ? 1 : 0, h.hpOk ? 1 : 0, h.hp[0], h.hp[1], h.hp[2], r.est, r.bound, r.how,
              r.reach, h.followers, r.why ? r.why : "-", r.path, r.arc, r.along, r.speed, r.band, r.trig ? 1 : 0, r.bank,
              r.t, h.behavior, h.viaFlee ? 1 : 0, h.gone ? 1 : 0);
    return b;
}

bool ParseHolderRow(const std::string& line, Holder& h, Release& r, bool* phase, bool* law, bool* steer, bool* mode)
{
    if (mode)
        *mode = false;
    if (phase)
        *phase = false;
    if (law)
        *law = false;
    if (steer)
        *steer = false;
    if (line.size() < 3 || line[0] != 'H' || line[1] != '\t')
        return false;
    const char* p = line.c_str() + 2;
    char* e = nullptr;
    const double now = strtod(p, &e); // now (the caller's)
    (void)now;
    h.game = strtod(e, &e); // the game clock (Track's)
    h.e.ship = static_cast<u32>(strtoul(e, &e, 10)), h.e.target = static_cast<u32>(strtoul(e, &e, 10));
    h.e.system = static_cast<u32>(strtoul(e, &e, 10)), h.e.index = static_cast<int>(strtol(e, &e, 10));
    h.e.inside = strtol(e, &e, 10) != 0, h.e.never = strtol(e, &e, 10) != 0, h.e.time = strtod(e, &e);
    h.formationOk = strtol(e, &e, 10) != 0, h.follower = strtol(e, &e, 10) != 0, h.hpOk = strtol(e, &e, 10) != 0;
    for (float& f : h.hp)
        f = strtof(e, &e);
    r.est = strtof(e, &e), r.bound = strtof(e, &e);
    while (*e == '\t')
        ++e;
    r.how = *e ? *e++ : '-';
    char* e2 = nullptr;
    r.reach = strtof(e, &e2);
    if (e2 == e)
        return false;
    // the followers (a row before the cell, runs q1 / q2 of 29 Nov 2026: none read then) - unread, so such a row's holder
    // replays as not known (fails closed: its recorded answer was made without them)
    char* e3 = nullptr;
    const long n = strtol(e2, &e3, 10);
    h.followers = e3 != e2 ? static_cast<int>(n) : -1;
    // the last phase's cells after the why (a row before them: none, `phase` false)
    if (e3 == e2 || *e3 != '\t')
        return true;
    const char* tail = strchr(e3 + 1, '\t'); // (past the why: it holds no tab)
    if (!tail)
        return true;
    // a quit's reason back as its constant (QuitKind; the other reasons are not kept: `why` stays null)
    {
        const std::string why(e3 + 1, static_cast<size_t>(tail - (e3 + 1)));
        for (const char* q : {kQuitGone, kQuitSwitch, kQuitRestart})
            if (why == q)
                r.why = q;
    }
    float v[5];
    char* at = const_cast<char*>(tail);
    for (float& f : v)
    {
        char* next = nullptr;
        f = strtof(at, &next);
        if (next == at)
            return true;
        at = next;
    }
    r.path = v[0], r.arc = v[1], r.along = v[2], r.speed = v[3], r.band = v[4];
    if (phase)
        *phase = true;
    // the disturbance hold's trigger (recorded since the force law and its Track: a row before it, `law` false)
    char* next = nullptr;
    const long trig = strtol(at, &next, 10);
    r.trig = next != at && trig != 0;
    if (law)
        *law = next != at;
    if (next == at)
        return true;
    // the spline follower's cells (recorded since LastPhase: a row before them, `steer` false)
    at = next;
    const float bank = strtof(at, &next);
    if (next == at)
        return true;
    at = next;
    const float t = strtof(at, &next);
    if (next == at)
        return true;
    r.bank = bank, r.t = t;
    if (steer)
        *steer = true;
    // its behaviour, the read through a Flee, its object gone (recorded since Released's quit: a row before them keeps
    // kModeNotRecorded, replayed by the rule it was made by)
    at = next;
    const long beh = strtol(at, &next, 10);
    if (next == at)
        return true;
    at = next;
    const long via = strtol(at, &next, 10);
    if (next == at)
        return true;
    at = next;
    const long gone = strtol(at, &next, 10);
    if (next == at)
        return true;
    h.behavior = static_cast<int>(beh), h.viaFlee = via != 0, h.gone = gone != 0;
    if (mode)
        *mode = true;
    return true;
}

std::string WaitRow(double now, double game, const Lists& l, const Queue& q, const Wait& w)
{
    std::string fit;
    for (int t : q.fit)
        fit += (fit.empty() ? "" : ",") + std::to_string(t);
    char b[400];
    sprintf_s(b, "Q\t%.6f\t%.6f\t%.3f\t%.3f\t%d\t%s\t%u\t%.9g\t%.9g\t%s\n", now, game, l.clock, l.kick, q.ahead,
              fit.empty() ? "-" : fit.c_str(), static_cast<u32>(q.holders.size()), w.seconds, w.bound, w.why ? w.why : "-");
    return b;
}

bool ParseWaitRow(const std::string& line, double& clock, double& kick, Queue& q, Wait& w, u32& holders)
{
    if (line.size() < 3 || line[0] != 'Q' || line[1] != '\t')
        return false;
    const char* p = line.c_str() + 2;
    char* e = nullptr;
    double clocks = strtod(p, &e); // now, game (the caller's)
    clocks = strtod(e, &e);
    (void)clocks;
    clock = strtod(e, &e), kick = strtod(e, &e);
    q.ahead = static_cast<int>(strtol(e, &e, 10));
    while (*e == '\t')
        ++e;
    q.fit.clear();
    while (*e && *e != '\t')
    {
        if (*e == '-' || *e == ',')
        {
            ++e;
            continue;
        }
        char* e2 = nullptr;
        const long t = strtol(e, &e2, 10);
        if (e2 == e)
            return false;
        q.fit.push_back(static_cast<int>(t)), e = e2;
    }
    holders = static_cast<u32>(strtoul(e, &e, 10));
    char* e2 = nullptr;
    w.seconds = strtof(e, &e2);
    if (e2 == e)
        return false;
    w.bound = strtof(e2, &e);
    return true;
}
} // namespace dockq
