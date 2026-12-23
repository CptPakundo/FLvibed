// core\game\dockqueue.cpp's pure pieces without the game: the layout from the three Content.dll signature matches (the
// operands HD Edition 0.7.1's file holds at them, and each way it refuses another build), the walk of both lists over a
// fake memory (torn, endless, broken, implausible lists fail closed) and our place in the queue (the holders of the
// terminals we fit; DoesTerminalFitClasses' table).
#include "test.h"

#include "game/dockqueue.h"

#include <map>

namespace
{
typedef std::map<u32, u8> Bytes; // address -> byte (a read must hit every byte)

bool FakeRead(uintptr_t addr, void* out, size_t len, void* ctx)
{
    const Bytes& m = *static_cast<const Bytes*>(ctx);
    for (size_t i = 0; i < len; ++i)
    {
        const auto it = m.find(static_cast<u32>(addr + i));
        if (it == m.end())
            return false;
        static_cast<u8*>(out)[i] = it->second;
    }
    return true;
}

void Put(Bytes& m, u32 a, const void* p, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        m[a + static_cast<u32>(i)] = static_cast<const u8*>(p)[i];
}
void Put32(Bytes& m, u32 a, u32 v) { Put(m, a, &v, 4); }
void Put8(Bytes& m, u32 a, u8 v) { m[a] = v; }
void PutD(Bytes& m, u32 a, double v) { Put(m, a, &v, 8); }

// HD Edition 0.7.1's Content.dll (base 0x06EA0000): the matches and their operands (read from the file, 28 Nov 2026)
const u32 kBase = 0x06EA0000, kSize = 0x145000;
const u32 kTick = 0x06F6C28A, kCancel = 0x06F6E830, kFinish = 0x06F6EA4F, kGetter = 0x06EFEC10;
const u32 kWaitObj = 0x06FD1BB8, kDockHead = 0x06FD1BCC, kClock = 0x06FCF430, kKick = 0x06FBBD20;

struct Code
{
    Bytes m;
    dockq::raw::Layout l;
    Code()
    {
        l.image = kBase, l.imageEnd = kBase + kSize;
        Put32(m, kTick + 2, kDockHead);
        Put8(m, kTick + 40, 0x28);
        Put8(m, kTick + 51, 0x18);
        Put32(m, kTick + 61, kGetter - (kTick + 65)); // the call's rel32
        Put8(m, kTick + 75, 0x20);
        Put32(m, kTick + 89, kKick);
        const u8 getter[7] = {0xDD, 0x05, 0, 0, 0, 0, 0xC3};
        Put(m, kGetter, getter, 7);
        Put32(m, kGetter + 2, kClock);
        PutD(m, kKick, 90.0);
        Put32(m, kCancel + 5, kWaitObj);
        Put32(m, kCancel + 24, kWaitObj + 4);
        Put8(m, kCancel + 41, 0x0C);
        Put8(m, kCancel + 68, 0x0C);
        Put32(m, kCancel + 107, kWaitObj + 8);
        Put32(m, kCancel + 116, kWaitObj + 8);
        Put32(m, kFinish + 25, kDockHead + 4);
        Put32(m, kFinish + 35, kDockHead + 4);
        Put32(m, kFinish + 46, kWaitObj + 4);
    }
    const char* Parse() { return dockq::raw::ParseLayout(FakeRead, &m, kTick, kCancel, kFinish, l); }
};

// one list: its head pointer at `headAt` (size at +4), nodes at `nodes` (0x30 apart), a sentinel at `sentinel`
struct Node
{
    u32 system, ship, target;
    int index;
    u8 inside, never;
    double time;
};
void PutList(Bytes& m, u32 headAt, u32 sentinel, u32 nodes, const std::vector<Node>& v)
{
    Put32(m, headAt, sentinel);
    Put32(m, headAt + 4, static_cast<u32>(v.size()));
    const auto at = [&](size_t i) { return i < v.size() ? nodes + 0x40 * static_cast<u32>(i) : sentinel; };
    Put32(m, sentinel, at(0));
    Put32(m, sentinel + 4, v.empty() ? sentinel : at(v.size() - 1));
    for (size_t i = 0; i < v.size(); ++i)
    {
        const u32 n = at(i);
        Put32(m, n, at(i + 1));
        Put32(m, n + 4, i ? at(i - 1) : sentinel);
        Put32(m, n + 8, v[i].system);
        Put32(m, n + 0xC, v[i].ship);
        Put32(m, n + 0x10, v[i].target);
        Put32(m, n + 0x14, static_cast<u32>(v[i].index));
        Put8(m, n + 0x18, v[i].inside);
        for (u32 k = 0x19; k < 0x20; ++k)
            Put8(m, n + k, 0);
        PutD(m, n + 0x20, v[i].time);
        Put8(m, n + 0x28, v[i].never);
    }
}

const u32 kSys = 0x2F, kGate = 0x7701, kBase2 = 0x7702, kUs = 0x10001, kNpcA = 0x10002, kNpcB = 0x10003, kNpcC = 0x10004;

struct World
{
    Code c;
    const u32 waitSentinel = 0x300000, dockSentinel = 0x400000;
    World()
    {
        CHECK(c.Parse() == nullptr);
        PutD(c.m, kClock, 1000.0);
        PutList(c.m, kWaitObj + 4, waitSentinel, waitSentinel + 0x100, {{kSys, kUs, kGate, -1, 0, 0, 998.5}});
        PutList(c.m, kDockHead, dockSentinel, dockSentinel + 0x100,
                {{kSys, kNpcA, kGate, 0, 0, 0, 960.0}, {kSys, kNpcB, kBase2, 1, 1, 0, 990.0}, {kSys, kNpcC, kGate, 1, 0, 1, 995.0}});
    }
    const char* Walk(dockq::Lists& l)
    {
        const char* r = dockq::raw::Walk(c.l, FakeRead, &c.m, l);
        l.ok = !r;
        return r;
    }
};
} // namespace

void Test_dockqueue()
{
    using namespace dockq;
    // ---- the layout: HD Edition's operands give the decomp's layout ----
    {
        Code c;
        CHECK(c.Parse() == nullptr);
        CHECK(c.l.waitHeadAt == kWaitObj + 4 && c.l.dockHeadAt == kDockHead && c.l.clockAt == kClock);
        CHECK(c.l.shipOff == 0xC && c.l.insideOff == 0x18 && c.l.timeOff == 0x20 && c.l.neverOff == 0x28);
        CHECK_NEAR(c.l.kick, 90.0, 1e-9);
    }
    // ---- each inconsistency refuses the layout (another build) ----
    {
        Code c;
        CHECK(raw::ParseLayout(FakeRead, &c.m, kTick, 0, kFinish, c.l) != nullptr); // a signature missing
    }
    {
        Code c;
        Put32(c.m, kCancel + 24, kWaitObj + 8); // the head read is not the object's +4
        CHECK(c.Parse() != nullptr);
    }
    {
        Code c;
        Put32(c.m, kFinish + 46, kWaitObj + 0x10); // the grant's waiting head is another list
        CHECK(c.Parse() != nullptr);
    }
    {
        Code c;
        Put32(c.m, kFinish + 25, kDockHead + 8); // the docking size is not the head's +4
        CHECK(c.Parse() != nullptr);
    }
    {
        Code c;
        Put8(c.m, kGetter + 6, 0x90); // the call does not go to fld qword [x]; ret
        CHECK(c.Parse() != nullptr);
    }
    {
        Code c;
        Put32(c.m, kTick + 2, 0x01000000); // an operand outside the image
        CHECK(c.Parse() != nullptr);
    }
    {
        Code c;
        PutD(c.m, kKick, -1.0); // the time-out implausible
        CHECK(c.Parse() != nullptr);
    }
    {
        Code c;
        Put8(c.m, kTick + 75, 0x1C); // the time not 8-aligned
        CHECK(c.Parse() != nullptr);
    }
    {
        Code c;
        Put8(c.m, kCancel + 68, 0x10); // the two reads of the ship disagree
        CHECK(c.Parse() != nullptr);
    }
    {
        Code c;
        c.m.erase(kCancel + 107); // an operand unreadable
        CHECK(c.Parse() != nullptr);
    }
    // ---- the walk ----
    {
        World w;
        Lists l;
        CHECK(w.Walk(l) == nullptr);
        CHECK(l.waiting.size() == 1 && l.docking.size() == 3);
        CHECK_NEAR(l.clock, 1000.0, 1e-9);
        CHECK_NEAR(l.kick, 90.0, 1e-9);
        if (l.docking.size() == 3 && l.waiting.size() == 1)
        {
            CHECK(l.waiting[0].ship == kUs && l.waiting[0].index == -1 && l.waiting[0].target == kGate);
            CHECK(l.docking[1].ship == kNpcB && l.docking[1].inside && !l.docking[1].never && l.docking[1].index == 1);
            CHECK(l.docking[2].never && !l.docking[2].inside);
            CHECK_NEAR(l.docking[0].time, 960.0, 1e-9);
        }
        // our place: the gate's terminals 0 and 1 take any ship (7); both are held, the other target's is not ours
        Queue q;
        CHECK(Holders(l, kUs, {{0, 7}, {1, 7}}, kBerths, q) == nullptr);
        CHECK(q.ahead == 0 && q.fit.size() == 2 && q.holders.size() == 2 && q.others.empty());
        if (q.holders.size() == 2)
            CHECK(q.holders[0].ship == kNpcA && q.holders[1].ship == kNpcC);
        // a terminal we do not fit (a large moor without the class) is not ours: its holder is among the others
        CHECK(Holders(l, kUs, {{0, 7}, {1, 5}}, kBerths, q) == nullptr);
        CHECK(q.fit.size() == 1 && q.holders.size() == 1 && q.others.size() == 1);
        // none fits / none known / not queued: fails closed with the reason
        CHECK(Holders(l, kUs, {{0, 5}}, kBerths, q) != nullptr);
        CHECK(Holders(l, kUs, {}, kBerths, q) != nullptr);
        CHECK(Holders(l, kNpcA, {{0, 7}}, kBerths, q) != nullptr); // holds a terminal: not queued
        CHECK(Holders(l, 0x9999, {{0, 7}}, kBerths, q) != nullptr);
        Lists bad = l;
        bad.ok = false;
        CHECK(Holders(bad, kUs, {{0, 7}}, kBerths, q) != nullptr);
    }
    {
        // a request naming its terminal (a ring's 0): only that one; a ship ahead of us is counted
        World w;
        PutList(w.c.m, kWaitObj + 4, w.waitSentinel, w.waitSentinel + 0x100,
                {{kSys, kNpcB, kGate, -1, 0, 0, 990.0}, {kSys, kUs, kGate, 1, 0, 0, 998.5}});
        Lists l;
        CHECK(w.Walk(l) == nullptr);
        Queue q;
        CHECK(Holders(l, kUs, {{0, 7}, {1, 7}}, kBerths, q) == nullptr);
        CHECK(q.ahead == 1 && q.fit.size() == 1 && q.holders.size() == 1);
        if (q.holders.size() == 1)
            CHECK(q.holders[0].ship == kNpcC);
    }
    // ---- the request's answer foretold (R0): before our request, every terminal we fit held = queued ----
    {
        const u32 gate = 0x4242, other = 0x4343, us = 7, a = 11, b = 12;
        Lists l;
        l.ok = true;
        Entry ea;
        ea.ship = a, ea.target = gate, ea.index = 0;
        l.docking.push_back(ea);
        Queue q;
        // one terminal (a gate's 0), held: queued; its holder named
        CHECK(Predict(l, us, gate, {{0, 7}}, kBerths, q) == nullptr);
        CHECK(q.fit.size() == 1 && q.holders.size() == 1 && q.holders[0].ship == a);
        // two terminals, one free: granted at once (no prediction); both held: queued
        CHECK(Predict(l, us, gate, {{0, 7}, {1, 7}}, kBerths, q) != nullptr);
        Entry eb = ea;
        eb.ship = b, eb.index = 1;
        l.docking.push_back(eb);
        CHECK(Predict(l, us, gate, {{0, 7}, {1, 7}}, kBerths, q) == nullptr && q.holders.size() == 2);
        // the holder released before the request (its entry gone): granted at once
        Lists freed = l;
        freed.docking.clear();
        CHECK(Predict(freed, us, gate, {{0, 7}}, kBerths, q) != nullptr);
        // another target's entry holds nothing of ours
        CHECK(Predict(l, us, other, {{0, 7}}, kBerths, q) != nullptr);
        // our request already in (waiting or docking): the server's answer, not a forecast
        Lists in = l;
        Entry mine;
        mine.ship = us, mine.target = gate;
        in.waiting.push_back(mine);
        CHECK(Predict(in, us, gate, {{0, 7}}, kBerths, q) != nullptr);
        // unknown terminals, none fitting, unread lists, no ship: fails closed (no forecast)
        CHECK(Predict(l, us, gate, {}, kBerths, q) != nullptr);
        CHECK(Predict(l, us, gate, {{0, 5}}, kBerths, q) != nullptr);
        Lists bad = l;
        bad.ok = false;
        CHECK(Predict(bad, us, gate, {{0, 7}}, kBerths, q) != nullptr);
        CHECK(Predict(l, 0, gate, {{0, 7}}, kBerths, q) != nullptr);
        // imminent: states 2-4 always; state 1 only with the goto's end (kGotoRange m of the dock point) within kLead s;
        // a far start (state 1, 5 km out at 300 m/s cruise) not; granted states (6+) or none not
        CHECK(Imminent(2, 5000, 0) && Imminent(3, 900, 80) && Imminent(4, 0, 0));
        CHECK(Imminent(1, 1050, 80) && !Imminent(1, 5000, 300) && !Imminent(1, 1100, 50));
        CHECK(!Imminent(6, 100, 80) && !Imminent(8, 100, 80) && !Imminent(0, 100, 80) && !Imminent(1, -1, 80));
    }
    // ---- R0 round 2: the words from our request to the answer, in every order (Foretell) ----
    // From dock_queue run j1a queue_4 / j1b queue_5 (research\experience\runs\queuecd_2026-11-29, 29 Nov 2026): the gate
    // 2293643521 (Colorado), terminal 0 (type 7) held by ge_transport 1066 (entry clock 29) / ge_armored 831 (22); our
    // own `p` rows read states 2, 2, 3, 3 (toDest 597.6 m, speed 0: imminent, every terminal held, foretold), then state
    // 4 with our waiting entry in (the request sent; "our request is in (queued)": not foretold then - the refresh drew
    // our own leg's 8.19 s, 0:09), the answer's `D` row (response 3) 4.6 / 5.1 ms later, the queue's first refresh
    // 0.1 s after. Our ship's id is not in the rows (any id: kOurs).
    {
        const u32 gate = 2293643521u, kOurs = 77, sys = 2208796239u;
        for (const u32 holder : {1066u, 831u})
        {
            Lists l;
            l.ok = true, l.clock = holder == 1066u ? 30 : 23;
            Entry eh;
            eh.system = sys, eh.ship = holder, eh.target = gate, eh.index = 0, eh.time = holder == 1066u ? 29 : 22;
            l.docking.push_back(eh);
            Entry mine;
            mine.system = sys, mine.ship = kOurs, mine.target = gate, mine.index = -1, mine.time = l.clock;
            const std::vector<Terminal> gateTerms = {{0, 7}};
            Queue q;
            bool ours = true;
            // 1. before the request (states 2 / 3, imminent): every terminal held, our entry not in - foretold
            CHECK(Foretell(l, kOurs, gate, gateTerms, kBerths, Imminent(2, 597.630066f, 0), q, ours) == nullptr);
            CHECK(!ours && q.holders.size() == 1 && q.holders[0].ship == holder);
            // 2. state 4 read before the request is sent in the frame (our entry not yet in): foretold
            CHECK(Foretell(l, kOurs, gate, gateTerms, kBerths, Imminent(4, 597.630066f, 0), q, ours) == nullptr && !ours);
            // 3. the recorded flash: state 4, our waiting entry in, the answer not yet at HUD 2 - the words
            Lists in = l;
            in.waiting.push_back(mine);
            CHECK(Foretell(in, kOurs, gate, gateTerms, kBerths, Imminent(4, 597.630066f, 0), q, ours) == nullptr);
            CHECK(ours && q.mine.ship == kOurs && q.mine.target == gate);
            // ... imminent or not (our dock state read late, moved on, or a far reading): the game has queued us
            CHECK(Foretell(in, kOurs, gate, gateTerms, kBerths, false, q, ours) == nullptr && ours);
            // ... and with the holder gone in the same step (FinishDocking grants the next waiter at once; were our
            // entry still waiting, it is still the game's queue)
            Lists alone = in;
            alone.docking.clear();
            CHECK(Foretell(alone, kOurs, gate, gateTerms, kBerths, true, q, ours) == nullptr && ours);
            // 4. the answer at HUD 2 (its Docking() state 2): QueueWait counts from there, Foretell not asked
            //    (hud2_data.cpp: the forecast only in state 1) - nothing to test here but its order: covered by 3.
            // 5. granted at once (the holder released before our request: our docking entry, none waiting): our leg
            Lists granted = l;
            granted.docking.clear();
            Entry mineDock = mine;
            mineDock.index = 0;
            granted.docking.push_back(mineDock);
            CHECK(Foretell(granted, kOurs, gate, gateTerms, kBerths, true, q, ours) != nullptr && !ours);
            // 6. our waiting entry for another target (a stale request): not this dock's queue
            Lists elsewhere = l;
            Entry other = mine;
            other.target = gate + 1;
            elsewhere.waiting.push_back(other);
            CHECK(Foretell(elsewhere, kOurs, gate, gateTerms, kBerths, false, q, ours) != nullptr && !ours);
            // 7. a far start (not imminent, our entry not in): our own approach's countdown
            CHECK(Foretell(l, kOurs, gate, gateTerms, kBerths, Imminent(1, 5000, 300), q, ours) != nullptr && !ours);
            // 8. the lists unread: fails closed (our own leg, as before the forecast)
            Lists bad = in;
            bad.ok = false;
            CHECK(Foretell(bad, kOurs, gate, gateTerms, kBerths, true, q, ours) != nullptr && !ours);
        }
        // the replay's reading of the `p` row's reason: the old one (a row before Foretell) and the new one
        CHECK(std::string(kOursQueued) != kOursQueuedOld && std::string(kOursQueuedOld) == "our request is in (queued)");
    }
    // ---- torn and implausible lists fail closed (and leave no half answer) ----
    {
        World w;
        Put32(w.c.m, kDockHead + 4, 2); // the size says 2, three nodes linked
        Lists l;
        CHECK(w.Walk(l) != nullptr && l.waiting.empty() && l.docking.empty());
    }
    {
        World w;
        Put32(w.c.m, kDockHead + 4, 4); // the size says 4, three nodes linked
        Lists l;
        CHECK(w.Walk(l) != nullptr);
    }
    {
        World w;
        const u32 n1 = w.dockSentinel + 0x140;
        Put32(w.c.m, n1, n1); // the second node points at itself: never ends
        Lists l;
        CHECK(w.Walk(l) != nullptr);
    }
    {
        World w;
        Put32(w.c.m, w.dockSentinel + 0x140 + 4, w.dockSentinel); // a back link broken
        Lists l;
        CHECK(w.Walk(l) != nullptr);
    }
    {
        World w;
        Put32(w.c.m, w.dockSentinel + 4, w.dockSentinel + 0x100); // the end does not link back to the last node
        Lists l;
        CHECK(w.Walk(l) != nullptr);
    }
    {
        World w;
        Put32(w.c.m, w.dockSentinel + 0x100 + 0x14, 200); // an index past any terminal
        Lists l;
        CHECK(w.Walk(l) != nullptr);
    }
    {
        World w;
        PutD(w.c.m, w.dockSentinel + 0x100 + 0x20, 1500.0); // entered the list after now
        Lists l;
        CHECK(w.Walk(l) != nullptr);
    }
    {
        World w;
        Put8(w.c.m, w.dockSentinel + 0x100 + 0x18, 7); // a flag not a bool
        Lists l;
        CHECK(w.Walk(l) != nullptr);
    }
    {
        World w;
        Put32(w.c.m, w.waitSentinel + 0x100 + 0xC, 0); // no ship
        Lists l;
        CHECK(w.Walk(l) != nullptr);
    }
    {
        World w;
        w.c.m.erase(w.dockSentinel + 0x180 + 0x28); // a node unreadable
        Lists l;
        CHECK(w.Walk(l) != nullptr);
    }
    {
        World w;
        Put32(w.c.m, kDockHead + 4, 100000); // a size no list has
        Lists l;
        CHECK(w.Walk(l) != nullptr);
    }
    {
        World w;
        PutD(w.c.m, kClock, -5.0);
        Lists l;
        CHECK(w.Walk(l) != nullptr);
    }
    {
        World w;
        PutList(w.c.m, kWaitObj + 4, w.waitSentinel, w.waitSentinel + 0x100, {}); // empty lists read as empty
        PutList(w.c.m, kDockHead, w.dockSentinel, w.dockSentinel + 0x100, {});
        Lists l;
        CHECK(w.Walk(l) == nullptr && l.waiting.empty() && l.docking.empty());
    }
    // ---- DoesTerminalFitClasses ----
    CHECK(Fits(1, kBerths) && Fits(2, kBerths) && Fits(6, kBerths) && !Fits(1, kLargeMoors));
    CHECK(Fits(3, kSmallMoors) && Fits(4, kMediumMoors) && Fits(5, kLargeMoors) && !Fits(5, kBerths));
    CHECK(Fits(7, 0) && Fits(8, 0) && !Fits(0, 0xF) && !Fits(9, 0xF));

    // ---- step 3: a holder's release ----
    // A gate's holder on its last line (the Li01 -> Li02 gate, run queueread 2's holder 73: state 8, 745.8 m from the
    // mount at 79-81 m/s, released 285 m from it, the radius 225): its hpmount 60 m ahead of its centre, the mount at the
    // origin, the ship on +x flying -x at 80 m/s: (745.8 - 285) / 80 = 5.76 s. The entry 10 s old of the 90 s time-out:
    // bound 90 - 10 + the heartbeat 1 + the clock's whole-second step 1 = 82 s.
    const auto gateHolder = [] {
        Holder h;
        h.e = Entry{kSys, kNpcA, kGate, 0, false, false, 990.0};
        arrival::In& in = h.in;
        in.now = 50, in.target = kGate, in.dock = true, in.meOk = true, in.me[0] = 745.8f, in.vel[0] = -80, in.back[0] = 1;
        in.modelOk = true, in.m.ok = true, in.m.mass = 100, in.m.turnRate = 1.667f;
        in.m.engine.force = 48000, in.m.engine.drag = 600, in.m.engine.mass = 100; // top 80 m/s
        in.m.reverse.force = -48000, in.m.reverse.drag = 600, in.m.reverse.mass = 100;
        in.read = true, in.dp.state = 8, in.dp.flags = 0x40, in.dp.bay = true, in.dp.points = true;
        in.dp.dest[0] = 369, in.dp.facing[0] = -1;
        // its spline from where it flies into the dock point (straight here: the ship on the line)
        flight::DockSpline(in.me, in.back, in.dp.dest, in.dp.facing, in.dp.sp), in.dp.spline = true;
        in.poseOk = in.posOk = true, in.rot[0] = in.rot[4] = in.rot[8] = 1, in.targetRadius = 400;
        arrival::Bay b;
        b.index = 0, b.type = 7, b.radius = 225;
        in.bays.push_back(b);
        h.formationOk = true, h.hpOk = true, h.hp[0] = 745.8f - 60, h.followers = 0;
        in.shipRadius = 60; // (LastPhase's Far: the radius + 50 ahead)
        return h;
    };
    // one refresh's release on a fresh memo of its own
    const auto Rel = [](const Holder& h, arrival::Memo& memo) {
        memo = arrival::Memo{};
        return Released(h, 1000, 90, memo);
    };
    // ---- the game's steering (LastPhase) and the disturbance hold (dockq::Track: R1 / R4 of the R&D) ----
    {
        arrival::Memo memo;
        Track t;
        Holder h = gateHolder(); // top 80 m/s, tau = 100 / 600 s
        h.game = 10, h.in.vel[0] = -75;
        const Release r1 = Released(h, 1000, 90, memo, &t);
        // its first read already counts (round 2: no acceleration needed): on a straight spline the bank factor is 1,
        // the speed settling at the top by the force law - the path at the top plus the lag (80 - 75) tau / 80
        CHECK(r1.how == 'l' && !r1.trig);
        CHECK_NEAR(r1.est, (745.8 - 285 + (80 - 75) * 100.0 / 600) / 80, 2e-2);
        CHECK_NEAR(r1.bank, 1.0, 1e-3);
        // 0.1 s later on the force law from 75 (80 - 5 e^-0.6 = 77.26 m/s), 7.6 m on, the same spline: the law's answer
        // (the speed settling at the top), not the held speed's
        Holder h2 = h;
        h2.game = 10.1, h2.in.me[0] -= 7.6f, h2.hp[0] -= 7.6f, h2.in.vel[0] = -77.26f;
        const Release r2 = Released(h2, 1000, 90, memo, &t);
        CHECK(r2.how == 'l' && !r2.trig);
        CHECK_NEAR(r2.est, (745.8 - 7.6 - 285 + (80 - 77.26) * 100.0 / 600) / 80, 1e-2);
        CHECK(r2.est < (745.8 - 7.6 - 285) / 77.26 - 0.15);
        // its spline rebuilt (a disturbance): hidden ('d') at once, and on until 3 calm reads in a row agree
        Holder h3 = h2;
        h3.game = 10.2, h3.in.me[0] -= 8, h3.hp[0] -= 8, h3.in.me[1] = 3, h3.hp[1] = 3, h3.in.vel[0] = -80;
        flight::DockSpline(h3.in.me, h3.in.back, h3.in.dp.dest, h3.in.dp.facing, h3.in.dp.sp);
        const Release r3 = Released(h3, 1000, 90, memo, &t);
        CHECK(r3.trig && r3.how == 'd' && !Proven('d'));
        char hows[4] = {};
        for (int i = 0; i < 3; ++i)
        {
            h3.game += 0.1, h3.in.me[0] -= 8, h3.hp[0] -= 8;
            hows[i] = Released(h3, 1000, 90, memo, &t).how;
        }
        CHECK(hows[0] == 'd' && hows[1] == 'd' && hows[2] == 'l');
        // over its top (a push): a trigger again; a read 1 s after the last: a new track (no hold carried, its t not
        // carried either)
        Holder fast = h3;
        fast.game += 0.1, fast.in.vel[0] = -90;
        CHECK(Released(fast, 1000, 90, memo, &t).trig);
        fast.game += 1.0, fast.in.vel[0] = -80;
        const Release rStale = Released(fast, 1000, 90, memo, &t);
        CHECK(rStale.how == 'l' && !rStale.trig);
        // no track: the same answer, no hold
        CHECK(Released(h, 1000, 90, memo).how == 'l');
    }
    // ---- Fix A / B (30 Nov 2026): a holder's behaviour read on every refresh ----
    {
        arrival::Memo memo;
        Holder dock = gateHolder();
        dock.game = 10;
        CHECK(dock.behavior == kModeNotRecorded); // (made by hand: the rule before the cells)
        const Release before = Rel(dock, memo);
        // A: a Flee to a dock read through its DockBehavior answers as Dock does (the same reads, the same release)
        Holder dk = dock, fl = dock;
        dk.behavior = 7, fl.behavior = 4, fl.viaFlee = true;
        const Release rd = Rel(dk, memo), rf = Rel(fl, memo);
        CHECK(rd.how == 'l' && rf.how == 'l' && rd.est == before.est && rf.est == rd.est && !rf.why);
        // B: a switch (any other behaviour, a Flee not read as a dock), its object gone, its behaviour unread: no
        // estimate, the reason named
        Holder sw = dock;
        sw.behavior = 4;
        const Release rs = Rel(sw, memo);
        CHECK(rs.est < 0 && rs.why == kQuitSwitch && QuitKind(rs.why) && std::string(QuitKind(rs.why)) == "switch");
        sw.behavior = 2;
        CHECK(Rel(sw, memo).why == kQuitSwitch);
        Holder gone = dk;
        gone.gone = true, gone.formationOk = false, gone.in.meOk = false;
        const Release rg = Rel(gone, memo);
        CHECK(rg.est < 0 && rg.why == kQuitGone && std::string(QuitKind(rg.why)) == "destroyed");
        Holder un = dock;
        un.behavior = -1;
        CHECK(Rel(un, memo).est < 0 && !QuitKind(Rel(un, memo).why));
        // a follower stays a follower's reason (the formation checks first: its Formation behaviour is no switch)
        Holder fo = dock;
        fo.behavior = 10, fo.follower = true;
        CHECK(!QuitKind(Rel(fo, memo).why));
        // B: a restart - back to state 4 after state 8 on a fresh track: no estimate, on while the track is fresh; a
        // new track (a read over kStale later) forgets it
        Track t;
        Holder s8 = dk;
        s8.game = 20;
        CHECK(Released(s8, 1000, 90, memo, &t).how == 'l' && t.peak == 8);
        Holder s4 = s8;
        s4.game = 20.1, s4.in.dp.state = 4, s4.in.dp.spline = false;
        const Release rr = Released(s4, 1000, 90, memo, &t);
        CHECK(rr.est < 0 && rr.why == kQuitRestart && std::string(QuitKind(rr.why)) == "restart");
        s4.game = 20.2;
        CHECK(Released(s4, 1000, 90, memo, &t).why == kQuitRestart);
        s4.game = 21.5;
        CHECK(!QuitKind(Released(s4, 1000, 90, memo, &t).why));
        // the old rule (no cells): a state 4 after 8 is not a restart (rows recorded before the cells replay as made)
        Track t2;
        Holder o8 = dock, o4 = dock;
        o8.game = 30, o4.game = 30.1, o4.in.dp.state = 4, o4.in.dp.spline = false;
        Released(o8, 1000, 90, memo, &t2);
        CHECK(!QuitKind(Released(o4, 1000, 90, memo, &t2).why));
        // the rows: the cells and a quit's reason read back; a row without the cells keeps kModeNotRecorded
        Holder back;
        Release rb;
        bool hasMode = false;
        CHECK(ParseHolderRow(HolderRow(1, 1, fl, rf), back, rb, nullptr, nullptr, nullptr, &hasMode) && hasMode);
        CHECK(back.behavior == 4 && back.viaFlee && !back.gone && !rb.why);
        CHECK(ParseHolderRow(HolderRow(1, 1, gone, rg), back, rb, nullptr, nullptr, nullptr, &hasMode) && hasMode);
        CHECK(back.gone && back.behavior == 7 && rb.why == kQuitGone);
        CHECK(ParseHolderRow(HolderRow(1, 1, sw, Rel(sw, memo)), back, rb, nullptr, nullptr, nullptr, &hasMode));
        CHECK(hasMode && back.behavior == 2 && rb.why == kQuitSwitch);
        std::string old = HolderRow(1, 1, dk, rd);
        for (int k = 0; k < 3; ++k) // (the three cells cut: a row recorded before them)
            old.erase(old.find_last_of('\t'));
        old += "\n";
        Holder ob;
        CHECK(ParseHolderRow(old, ob, rb, nullptr, nullptr, nullptr, &hasMode) && !hasMode);
        CHECK(ob.behavior == kModeNotRecorded);
    }
    // ---- LastPhase: the follower's carried t (a rebuilt spline keeps it) lowers the throttle on a curve ----
    {
        // a curved spline (the ship at P1 flying -y, the dock point 600 m ahead and 400 m aside, its way -x, as below):
        // the bank factor under 1 there; with the follower's t carried ahead (a rebuild after it had flown half its
        // old spline: run j1b queue_6 tg 8.3, t 0.49) lower still and the answer longer
        Holder c = gateHolder();
        arrival::In& in = c.in;
        in.me[0] = 969, in.me[1] = 400, in.back[0] = 0, in.back[1] = 1;
        in.vel[0] = 0, in.vel[1] = -80;
        c.hp[0] = 969, c.hp[1] = 340;
        flight::DockSpline(in.me, in.back, in.dp.dest, in.dp.facing, in.dp.sp);
        float t0 = -1, b0 = -1, t1 = -1, b1 = -1;
        const float fresh = LastPhase(c, in.bays[0], 285, -1, t0, b0);
        const float carried = LastPhase(c, in.bays[0], 285, 0.49f, t1, b1);
        CHECK(fresh > 0 && carried > fresh && b0 > 0.1f && b0 < 1 && b1 < b0 && t0 < 0.05f && t1 >= 0.49f);
        // the path at the top is a floor: the curve's throttle only adds
        float ignored = 0, ignored2 = 0;
        CHECK(fresh > 600.0f / 80 && LastPhase(c, in.bays[0], 285, -1, ignored, ignored2) == fresh);
        // unread: no engine, no radius, no spline in state 8
        Holder u = c;
        u.in.shipRadius = 0;
        CHECK(LastPhase(u, in.bays[0], 285, -1, ignored, ignored2) < 0);
        u = c, u.in.modelOk = false;
        CHECK(LastPhase(u, in.bays[0], 285, -1, ignored, ignored2) < 0);
        u = c, u.in.dp.spline = false;
        CHECK(LastPhase(u, in.bays[0], 285, -1, ignored, ignored2) < 0);
    }
    {
        arrival::Memo memo;
        const Holder h = gateHolder();
        // the spline's arc to the dock point (745.8 -> 369), then the line on to the release (369 -> 285)
        const Release r = Rel(h, memo);
        CHECK(r.how == 'l' && !r.why);
        CHECK_NEAR(r.reach, 285.0, 1e-3);
        CHECK_NEAR(r.arc, 745.8 - 369, 0.05);
        CHECK_NEAR(r.path, 745.8 - 285, 0.05);
        CHECK_NEAR(r.est, (745.8 - 285) / 80, 1e-3);
        CHECK_NEAR(r.bound, 82.0, 1e-6);
        CHECK_NEAR(r.along, 1.0, 1e-5);
        CHECK_NEAR(r.speed, 80.0, 1e-4);
        CHECK_NEAR(r.band, 0.0, 1e-4);
        // an entry 89 s old: its time-out comes first
        Holder old = h;
        old.e.time = 911;
        const Release ro = Rel(old, memo);
        CHECK_NEAR(ro.bound, 3.0, 1e-6);
        CHECK_NEAR(ro.est, 3.0, 1e-6);
        // past the release point (and past the spline's end): 0, not negative
        Holder in = h;
        in.in.me[0] = 280, in.hp[0] = 220;
        CHECK(Rel(in, memo).est == 0);
        // state 9: the line from the ship at its speed
        Holder nine = h;
        nine.in.dp.state = 9, nine.in.me[0] = 350, nine.hp[0] = 290;
        const Release r9 = Rel(nine, memo);
        CHECK(r9.how == 'l' && r9.arc < 0);
        CHECK_NEAR(r9.est, (350 - 285) / 80.0, 1e-3);
        // state 8 before its spline reads: no estimate
        Holder noSpline = h;
        noSpline.in.dp.spline = false;
        const Release rns = Rel(noSpline, memo);
        CHECK(rns.est < 0 && rns.why);
        // its nose unread: no reach to tell
        Holder noNose = h;
        noNose.in.back[0] = 0;
        CHECK(Rel(noNose, memo).est < 0);
        // the hpmount ahead along the nose, not along the line to the mount: the ship off to the side of the mount by
        // 100 m (the spline still straight ahead of it) keeps its 60 m
        Holder side = h;
        side.in.me[1] = 100, side.hp[1] = 100;
        flight::DockSpline(side.in.me, side.in.back, side.in.dp.dest, side.in.dp.facing, side.in.dp.sp);
        CHECK_NEAR(Rel(side, memo).reach, 285.0, 1e-3);
        // its speed well off its engine's top (run q5's holder 202, 7.3 m/s of 80 after its own fresh dock: 41.0 s by
        // the held speed with 4.0 s to go): round 2 counts it, the force law gathering the speed (tau 1/6 s)
        Holder slow = h;
        slow.in.vel[0] = -7.3f;
        const Release rs = Rel(slow, memo);
        CHECK(rs.how == 'l' && !rs.why);
        CHECK_NEAR(rs.est, (745.8 - 285 + (80 - 7.3) * 100.0 / 600) / 80, 3e-2);
        Queue q;
        q.fit = {0};
        q.holders = {slow.e};
        const Wait ws = WaitOf(q, {rs});
        CHECK(ws.seconds == rs.est && ws.shown && !ws.why);
        CHECK(WaitOf(q, {r}).shown);
        // under its top: the band still recorded (460.8 m at 71 m/s 6.49 s, at 80 5.76 s), no longer a gate
        slow.in.vel[0] = -71;
        CHECK(Rel(slow, memo).how == 'l');
        CHECK_NEAR(Rel(slow, memo).band, (745.8 - 285) / 71 - (745.8 - 285) / 80, 1e-3);
        slow.in.vel[0] = -70.5f;
        CHECK(Rel(slow, memo).how == 'l');
        slow.in.vel[0] = -83; // over its engine's top by more than 3 % (thrust, a push): its own kind 'a', not shown
        const Release rPush = Rel(slow, memo);
        CHECK(rPush.how == 'a' && !rPush.why && !Proven('a'));
        q.holders = {slow.e};
        CHECK(!WaitOf(q, {rPush}).shown && WaitOf(q, {rPush}).why);
        slow.in.vel[0] = -82; // 1.025
        CHECK(Rel(slow, memo).how == 'l' && Rel(slow, memo).band == 0);
        // at that speed but off its path's way (run q7's 375 pushed off its spline): its own kind 't', the path at its
        // speed, never shown. Within 0.90 of the spline's way: 'l'.
        slow.in.vel[0] = -60, slow.in.vel[1] = -50; // 78.1 m/s, the cosine 0.768
        const Release rside = Rel(slow, memo);
        CHECK(rside.how == 't' && !rside.why && !Proven('t'));
        CHECK_NEAR(rside.along, 60 / std::sqrt(60.0 * 60 + 50 * 50), 1e-4);
        // (turning onto its path at its turn rate: longer than the path at the top)
        CHECK(rside.est > (745.8 - 285) / 80);
        CHECK_NEAR(LineAim(slow), 60 / std::sqrt(60.0 * 60 + 50 * 50), 1e-4);
        q.holders = {slow.e};
        CHECK(!WaitOf(q, {rside}).shown && WaitOf(q, {rside}).why);
        slow.in.vel[0] = -72, slow.in.vel[1] = -34.5f; // 79.8 m/s, the cosine 0.9018
        CHECK(Rel(slow, memo).how == 'l');
        slow.in.vel[0] = -71.5f, slow.in.vel[1] = -35.5f; // 79.8 m/s, the cosine 0.8957
        CHECK(Rel(slow, memo).how == 't');
        Holder noBay = slow; // its bay not among the target's: no aim to tell (and no release either)
        noBay.in.bays[0].index = 5;
        CHECK(LineAim(noBay) == -2);
        Holder unread = h; // its engine unread: no last phase to fly (fails closed: no estimate, the reason)
        unread.in.modelOk = false;
        CHECK(Rel(unread, memo).est < 0 && Rel(unread, memo).why);
    }
    {
        // a curved spline (run q7b's 479: 1000 m of path against 676 m of line): its arc, not the line. The ship at
        // P1 flying its nose's way, the dock point 600 m ahead and 400 m aside, its way into the dock point -x.
        Holder h = gateHolder();
        arrival::In& in = h.in;
        in.me[0] = 969, in.me[1] = 400, in.back[0] = 0, in.back[1] = 1; // nose -y
        in.vel[0] = 0, in.vel[1] = -80;
        h.hp[0] = 969, h.hp[1] = 340;
        flight::DockSpline(in.me, in.back, in.dp.dest, in.dp.facing, in.dp.sp);
        arrival::Memo memo;
        const Release r = Rel(h, memo);
        const auto Dist = [](const float* a, const float* b) {
            const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
            return std::sqrt(x * x + y * y + z * z);
        };
        const float line = std::sqrt(969.0f * 969 + 400 * 400) - 285;
        CHECK(r.arc > Dist(in.me, in.dp.dest) + 10 && r.path > line + 10);
        CHECK_NEAR(r.path, r.arc + 369 - 285, 0.05);
        // (round 2: the game throttles down on the curve - the bank factor - so a little over the path at the top)
        CHECK(r.est > r.path / 80 + 0.02f && r.est < r.path / 80 + 1.0f);
        // its arc from P1 is flight::SplineLeft's there (both start at the first sample); half way along a chord, the
        // chord's half counts (SplineLeft adds the distance to the nearest sample instead)
        float way[3], off = -1;
        CHECK_NEAR(ArcLeft(in.dp.sp, in.me, way, off), flight::SplineLeft(in.dp.sp, in.me), 0.01);
        CHECK(off < 0.01f && std::fabs(way[0] * way[0] + way[1] * way[1] + way[2] * way[2] - 1) < 1e-3f);
        float mid[3], next[3], between[3];
        flight::SplinePoint(in.dp.sp, 32.0f / 64, mid), flight::SplinePoint(in.dp.sp, 33.0f / 64, next);
        for (int k = 0; k < 3; ++k)
            between[k] = (mid[k] + next[k]) / 2;
        const float atMid = ArcLeft(in.dp.sp, mid, way, off);
        CHECK(off < 0.01f);
        const float atBetween = ArcLeft(in.dp.sp, between, way, off);
        CHECK(off < 0.01f && std::fabs(atMid - atBetween - Dist(mid, between)) < 0.01f);
        // 30 m off its spline: that far reported
        float aside[3] = {mid[0], mid[1], mid[2] + 30};
        ArcLeft(in.dp.sp, aside, way, off);
        CHECK_NEAR(off, 30.0, 0.5);
    }
    {
        // fails closed, each with its reason: launching / moored (no time-out either), "never", a follower, an unread
        // formation, hpmount, dock state, position or bay, a ship not closing on its bay
        arrival::Memo memo;
        Holder h = gateHolder();
        h.e.inside = true;
        Release r = Released(h, 1000, 90, memo);
        CHECK(r.est < 0 && r.bound < 0 && r.why);
        h = gateHolder(), h.e.never = true;
        r = Released(h, 1000, 90, memo);
        CHECK(r.est < 0 && r.bound < 0 && r.why);
        h = gateHolder(), h.follower = true;
        r = Released(h, 1000, 90, memo);
        CHECK(r.est < 0 && r.bound < 0 && r.why);
        h = gateHolder(), h.formationOk = false;
        r = Released(h, 1000, 90, memo);
        CHECK(r.est < 0 && r.bound < 0 && r.why);
        // a formation's leader (its followers take the terminal at its release: run q2's lone holder 201, its follower 202
        // held the gate 1 s more), or its followers unread
        h = gateHolder(), h.followers = 2;
        r = Released(h, 1000, 90, memo);
        CHECK(r.est < 0 && r.bound < 0 && r.why);
        h = gateHolder(), h.followers = -1;
        r = Released(h, 1000, 90, memo);
        CHECK(r.est < 0 && r.bound < 0 && r.why);
        h = gateHolder(), h.hpOk = false;
        r = Released(h, 1000, 90, memo);
        CHECK(r.est < 0 && r.bound >= 0 && r.why); // (the bound still holds: only the bound is known)
        h = gateHolder(), h.in.read = false;
        CHECK(Released(h, 1000, 90, memo).est < 0);
        h = gateHolder(), h.in.meOk = false;
        CHECK(Released(h, 1000, 90, memo).est < 0);
        h = gateHolder(), h.in.bays[0].index = 1; // its terminal's bay not among the target's
        CHECK(Released(h, 1000, 90, memo).est < 0);
        h = gateHolder(), h.in.bays[0].radius = 0;
        CHECK(Released(h, 1000, 90, memo).est < 0);
        h = gateHolder(), h.in.vel[0] = 80; // flying away
        CHECK(Released(h, 1000, 90, memo).est < 0);
        h = gateHolder(), h.in.vel[0] = -2; // nearly stopped
        CHECK(Released(h, 1000, 90, memo).est < 0);
    }
    {
        // before its last line (state 6, the face): the calculator to its dock point, then the line from there to the
        // release at its engine's top speed ((369 - 285) / 80 more)
        Holder h = gateHolder();
        h.in.dp.state = 6, h.in.me[0] = 900, h.hp[0] = 900 - 60;
        arrival::Memo m1, m2;
        arrival::Parts parts;
        const float calc = arrival::Eta(h.in, m1, parts);
        const Release r = Released(h, 1000, 90, m2);
        CHECK(calc > 0 && r.how == 'c');
        CHECK_NEAR(r.est, calc + (369.0f - 285) / 80, 1e-3);
        // the follower of run q2 left alone at the gate (its leader gone: no formation read, no followers, a fresh dock
        // from state 1 at the gate): the calculator answers, recorded - never shown (dockq::Proven: 'c' not yet proven)
        Holder alone = gateHolder();
        alone.in.dp.state = 1, alone.in.me[0] = 600, alone.hp[0] = 600 - 60;
        arrival::Memo m3;
        const Release ra = Released(alone, 1000, 90, m3);
        CHECK(ra.how == 'c' && ra.est > 0 && !ra.why);
        Queue q;
        q.fit = {0};
        q.holders = {alone.e};
        const Wait w = WaitOf(q, {ra});
        CHECK(w.seconds == ra.est && !w.shown && w.why);
        CHECK(Proven('l') && !Proven('c') && !Proven('b') && !Proven('r') && !Proven('h') && !Proven('-'));
        // a lane ring's and a hole's last line: their own kinds, not shown either
        Holder ring = gateHolder();
        ring.in.dp.bay = false, ring.in.dp.lane = true, ring.in.dp.flags = 0x80;
        arrival::Memo m4, m5;
        CHECK(Released(ring, 1000, 90, m4).how == 'r');
        Holder hole = gateHolder();
        hole.in.dp.bay = false, hole.in.dp.flags = 0x800, hole.in.dp.state = 9;
        CHECK(Released(hole, 1000, 90, m5).how == 'h');
    }
    {
        // a berth: the calculator ends on the docking sphere by the centre; the hpmount 9 m ahead reaches it 9 / 18 s
        // sooner (state 9, 30 m from the mount, radius 10: (30 - 10) / 18 + 0.37 s, as arrival_replay's check)
        Holder h;
        h.e = Entry{kSys, kNpcA, kGate, 2, false, false, 995.0};
        arrival::In& in = h.in;
        in.now = 5, in.target = kGate, in.dock = true, in.meOk = true, in.me[0] = 30, in.vel[0] = -18, in.back[0] = 1;
        in.modelOk = true, in.m.ok = true, in.m.mass = 100, in.m.turnRate = 1.667f;
        in.m.engine.force = 48000, in.m.engine.drag = 600, in.m.engine.mass = 100;
        in.read = true, in.dp.state = 9, in.dp.flags = 0x100, in.dp.points = true, in.dp.radius = 10;
        in.poseOk = in.posOk = in.typeOk = true, in.rot[0] = in.rot[4] = in.rot[8] = 1, in.type = 0x100, in.targetRadius = 500;
        arrival::Bay b;
        b.index = 2, b.type = 1, b.radius = 10;
        in.bays.push_back(b);
        h.formationOk = h.hpOk = true, h.hp[0] = 21, h.followers = 0;
        arrival::Memo memo;
        const Release r = Released(h, 1000, 90, memo);
        CHECK(r.how == 'b');
        CHECK_NEAR(r.est, 20.0 / 18 + 0.37 - 9.0 / 18, 0.01);
    }
    // ---- our wait: the soonest terminal we fit, each held by one known release ----
    {
        Queue q;
        q.fit = {0};
        q.holders = {Entry{kSys, kNpcA, kGate, 0, false, false, 990.0}};
        Release a;
        a.est = 5.5f, a.bound = 82, a.how = 'l';
        Wait w = WaitOf(q, {a});
        CHECK(!w.why && w.seconds == 5.5f && w.bound == 82 && w.shown);
        // the release not known (only its bound): no wait (the words)
        Release b;
        b.bound = 60, b.why = "its hpmount is unread";
        w = WaitOf(q, {b});
        CHECK(w.seconds < 0 && w.why);
        // a convoy: the leader and a follower on the one terminal
        q.holders.push_back(Entry{kSys, kNpcB, kGate, 0, false, false, 990.0});
        CHECK(WaitOf(q, {a, a}).seconds < 0);
        // two terminals, each held: the sooner
        q.fit = {0, 1};
        q.holders[1].index = 1;
        Release c;
        c.est = 3.25f, c.bound = 70, c.how = 'l';
        w = WaitOf(q, {a, c});
        CHECK(w.seconds == 3.25f && w.bound == 70 && w.shown);
        // one of them by an unproven kind (a berth): the soonest still estimated, not shown
        Release cb = c;
        cb.how = 'b';
        w = WaitOf(q, {a, cb});
        CHECK(w.seconds == 3.25f && !w.shown && w.why);
        Release ab = a;
        ab.how = 'c';
        CHECK(!WaitOf(q, {ab, c}).shown); // (the later terminal's kind counts too: the soonest is a minimum over all)
        // a terminal we fit with no holder (a moving target's reply 3, or the grant due): not known
        q.fit = {0, 1, 2};
        CHECK(WaitOf(q, {a, c}).seconds < 0);
        // a ship ahead of ours; the releases not all given
        q.fit = {0, 1};
        q.ahead = 1;
        CHECK(WaitOf(q, {a, c}).seconds < 0);
        q.ahead = 0;
        CHECK(WaitOf(q, {a}).seconds < 0);
    }
    // ---- the recorder's rows read back ----
    {
        arrival::Memo memo;
        Holder h = gateHolder(), back;
        const Release r = Rel(h, memo);
        Release rb;
        bool phase = false;
        CHECK(ParseHolderRow(HolderRow(1.25, 1.5, h, r), back, rb, &phase) && phase);
        CHECK(back.e.ship == kNpcA && back.e.target == kGate && back.e.system == kSys && back.e.index == 0);
        CHECK(!back.e.inside && !back.e.never && back.e.time == 990.0 && back.formationOk && !back.follower && back.hpOk);
        CHECK(back.hp[0] == h.hp[0] && rb.how == 'l' && back.followers == 0);
        // the last phase's cells after the why
        CHECK(rb.path == r.path && rb.arc == r.arc && rb.along == r.along);
        CHECK(rb.speed == r.speed && rb.band == r.band);
        Holder lead = h, leadBack;
        lead.followers = 3;
        CHECK(ParseHolderRow(HolderRow(1, 1, lead, r), leadBack, rb) && leadBack.followers == 3);
        // the longest why the rows carry fits (sprintf_s stops the game on an overflow)
        Release longWhy = r;
        longWhy.why = FormationMemory::Why('u');
        longWhy.path = longWhy.arc = longWhy.along = longWhy.speed = longWhy.band = -1.23456789e+30f;
        CHECK(ParseHolderRow(HolderRow(123456.123456, 123456.123456, lead, longWhy), leadBack, rb, &phase) && phase);
        // a row recorded before the last phase's cells (runs q1-q7b): read, `phase` false (its est made by the line)
        std::string old = HolderRow(1, 1, h, r);
        for (int i = 0; i < 8; ++i) // (the behaviour's 3 cells, then the 5 the test cut before them)
            old.erase(old.rfind('\t'));
        old += "\n";
        Release ra;
        CHECK(ParseHolderRow(old, back, ra, &phase) && !phase);
        CHECK(ra.path == -1 && ra.band == -1 && back.followers == 0);
        CHECK_NEAR(ra.est, r.est, 1e-5);
        // a row recorded before the followers' cell (runs q1 / q2): unread (-1), so it replays as not known (fails closed)
        const size_t cut = old.rfind("\t0\t");
        CHECK(cut != std::string::npos);
        old.erase(cut, 2);
        leadBack.followers = -5;
        CHECK(ParseHolderRow(old, leadBack, rb) && leadBack.followers == -1);
        arrival::Memo mo;
        leadBack.in = h.in; // (the same reads: only the followers' cell is missing)
        const Release ro = Released(leadBack, 1000, 90, mo);
        CHECK(ro.est < 0 && ro.why && strstr(ro.why, "followers are unread"));
        CHECK_NEAR(rb.est, r.est, 1e-5);
        CHECK_NEAR(rb.bound, r.bound, 1e-5);
        CHECK_NEAR(rb.reach, r.reach, 1e-3);
        Lists l;
        l.clock = 1000, l.kick = 90;
        Queue q, qb;
        q.fit = {0, 3};
        q.holders = {h.e};
        Wait w, wb;
        w.seconds = 5.75f, w.bound = 82;
        double clock = 0, kick = 0;
        u32 n = 0;
        CHECK(ParseWaitRow(WaitRow(1.25, 1.5, l, q, w), clock, kick, qb, wb, n));
        CHECK(clock == 1000 && kick == 90 && qb.ahead == 0 && qb.fit.size() == 2 && qb.fit[1] == 3 && n == 1);
        CHECK(wb.seconds == 5.75f && wb.bound == 82);
        w = Wait{}, w.why = "several ships hold a terminal we fit (a convoy)";
        q.fit.clear();
        CHECK(ParseWaitRow(WaitRow(2, 2, l, q, w), clock, kick, qb, wb, n) && qb.fit.empty() && wb.seconds < 0);
        CHECK(!ParseHolderRow("Q\t1", back, rb) && !ParseWaitRow("H\t1", clock, kick, qb, wb, n));
    }
    // ---- the formation memory: each docking entry's formation at its first appearance ----
    {
        // the fake game: each ship's formation now (1 in one, 0 none, -1 unread) and the reads asked
        struct Fake
        {
            std::map<u32, int> f;
            int reads = 0;
        } fake;
        const FormationMemory::ReadFn read = [](u32 ship, void* ctx) {
            Fake& k = *static_cast<Fake*>(ctx);
            ++k.reads;
            const auto it = k.f.find(ship);
            return it != k.f.end() ? it->second : -1;
        };
        const Entry lone{kSys, kNpcA, kGate, 0, false, false, 990.0}, lead{kSys, kNpcB, kGate, 0, false, false, 991.0},
            foll{kSys, kNpcC, kGate, 0, false, false, 991.0};
        Lists l;
        l.ok = true, l.clock = 991, l.kick = 90;
        FormationMemory m;
        // the first look of a load: an entry already there was not seen appear (its formation then unknown): 'u'
        l.docking = {lone};
        fake.f = {{kNpcA, 0}, {kNpcB, 1}, {kNpcC, 1}};
        m.Look(l, 10.0, 1, read, &fake);
        CHECK(m.Of(lone) == 'u' && fake.reads == 0 && FormationMemory::Why('u'));
        // a convoy granted while we watch (the leader and its follower in one frame): both read once, both 'f'
        l.docking = {lone, lead, foll};
        m.Look(l, 10.016, 1, read, &fake);
        CHECK(m.Of(lead) == 'f' && m.Of(foll) == 'f' && fake.reads == 2 && m.Size() == 3);
        // the leader released, its follower left alone: its formation now reads none, the memory keeps 'f' (run q6's
        // 259); no read again for an entry already noted
        fake.f[kNpcC] = 0;
        l.docking = {lone, foll};
        m.Look(l, 10.032, 1, read, &fake);
        CHECK(m.Of(foll) == 'f' && m.Of(lead) == '-' && fake.reads == 2 && m.Size() == 2);
        // a lone ship granted while we watch: read, 'n' (the only verdict that shows a wait)
        const Entry lone2{kSys, kUs + 9, kGate, 0, false, false, 992.0};
        fake.f[kUs + 9] = 0;
        l.docking = {foll, lone2};
        m.Look(l, 10.048, 1, read, &fake);
        CHECK(m.Of(lone2) == 'n' && !FormationMemory::Why('n') && fake.reads == 3 && m.Of(lone) == '-');
        // a ship whose formation is unread at its first look: 'r' (fails closed)
        const Entry odd{kSys, kUs + 10, kGate, 0, false, false, 992.0};
        l.docking = {lone2, odd};
        m.Look(l, 10.064, 1, read, &fake);
        CHECK(m.Of(odd) == 'r' && FormationMemory::Why('r'));
        // seen in a formation later (QueueWait's own read during the queue): 'f' from then on
        m.Mark(lone2);
        CHECK(m.Of(lone2) == 'f');
        // a failed read of the lists changes nothing; a gap of more than kMaxGap since the last good look: an entry new
        // then was not seen appear ('u', no read)
        Lists bad;
        m.Look(bad, 10.5, 1, read, &fake);
        CHECK(m.Size() == 2 && m.Of(odd) == 'r');
        const Entry late{kSys, kUs + 11, kGate, 0, false, false, 993.0};
        fake.f[kUs + 11] = 0;
        l.docking = {lone2, odd, late};
        const int before = fake.reads;
        m.Look(l, 10.064 + FormationMemory::kMaxGap + 0.1, 1, read, &fake);
        CHECK(m.Of(late) == 'u' && fake.reads == before);
        // the same entry under the same ship id after a load: the memory starts again ('u', not the old verdict)
        m.Look(l, 12.0, 2, read, &fake);
        CHECK(m.Of(lone2) == 'u' && m.Of(odd) == 'u' && m.Of(late) == 'u');
        // a lone ship new at a look on the same load: 'n'; then the entries' clock run back (a fresh Content.dll):
        // forgotten
        const Entry lone3{kSys, kUs + 12, kGate, 0, false, false, 993.0};
        fake.f[kUs + 12] = 0;
        l.docking = {lone2, odd, late, lone3};
        m.Look(l, 12.016, 2, read, &fake);
        CHECK(m.Of(lone3) == 'n');
        l.clock = 5;
        m.Look(l, 12.032, 2, read, &fake);
        CHECK(m.Of(lone3) == 'u');
        // an entry not in the memory at all: hidden too
        CHECK(m.Of(Entry{kSys, kUs + 99, kGate, 0, false, false, 993.0}) == '-' && FormationMemory::Why('-'));
        m.Reset();
        CHECK(m.Size() == 0);
        // the holder the memory marks: Released refuses it with the memory's reason (recorded as a follower)
        Holder h = gateHolder();
        arrival::Memo memo;
        CHECK(Rel(h, memo).how == 'l');
        h.follower = true, h.seen = FormationMemory::Why('f');
        const Release r = Released(h, 1000, 90, memo);
        CHECK(r.est < 0 && r.why == FormationMemory::Why('f'));
    }
}
