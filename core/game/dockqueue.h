// Content.dll's dock queues, read live (single player; GitHub 96, the queue countdown's steps 1-2; docs\game\flight.md
// "The dock queues"). The single-player server's controller plugin keeps two global std::lists: the ships answered 3
// (queued) waiting for a terminal, and the ships holding one (granted and flying in, launching, moored). A terminal is
// in use while a docking entry carries its (target, index); only FinishDocking (one docking entry erased) grants the
// next waiter, and a player's request goes in before every waiting NPC (Freelancer-Decomp Content\DockQueues.cpp
// 86-95, 662-748, 1350-1449, checked in Ghidra). So what a queued player waits for is the holders of the terminals it
// fits, never a ship ahead of it.
//
// Every address and node offset comes from Content.dll's own code by signature (the dock tick, the cancel, the grant:
// dockqueue.cpp kTickSig / kCancelSig / kFinishSig), resolved once per Content.dll load (each save load is a fresh one;
// base + TimeDateStamp + SizeOfImage), a missing or inconsistent signature cached as missing. No raw address.
// Fails closed with the reason, never a guess: no Content.dll (a multiplayer client: the lists are on the remote
// server), a signature missing, an operand outside the image, a list whose links, size or values do not hold.
// Read on the game's thread only (the debug verb, the frame): the single-player server and Content.dll run there
// (docs\game\engine.md "The random numbers in flight": one MSVCRT rand stream on the game thread), so no list changes
// while it is read. No node pointer is kept past one read.
#pragma once
#include "common.h"
#include "game/arrival.h"

#include <string>
#include <vector>

namespace dockq
{
// One queue entry (a list node's value: Freelancer-Decomp DockQueues.h FDockQueueEntry)
struct Entry
{
    u32 system = 0, ship = 0, target = 0; // node +8, +0xC (the cancel's cmp), +0x10
    int index = -1;                       // +0x14: the terminal (get_dock_hardpoints / GetTerminalInfo index); -1 any
    bool inside = false;                  // +0x18: launching or moored (the tick's second flag test): never times out
    bool never = false;                   // +0x28: "never times out" (a request whose 4th argument was 1)
    double time = 0;                      // +0x20: the Content game clock when it entered the list (s)
};

struct Lists
{
    bool ok = false;
    std::string reason;   // why not ok
    double clock = 0;     // the Content game clock now (s; the entries' time base)
    double kick = 0;      // the tick's time-out (s; the constant its FCOMP reads: 90 in 1.1 / HD Edition 0.7.1)
    std::vector<Entry> waiting, docking; // in list order (waiting: the order FinishDocking retries them)
};

// Both lists now (game thread). Cheap: a few dozen guarded reads.
Lists Read();

// ---- step 2: the ships holding the terminals our ship fits ----
// A terminal of the dock target (Server.dll pub::SpaceObj::GetTerminalInfo: its type, the docking sphere's)
struct Terminal
{
    int index = -1;
    u32 type = 0; // 1, 2, 6 berths; 3 / 4 / 5 small / medium / large moors; 7, 8 any ship (gates, holes)
};
// The ship classes the game tests a terminal against (Content's DoesTerminalFitClasses: the ship's mission_property
// can_use_berths / can_use_*_moors)
enum Classes : u32
{
    kBerths = 1,
    kSmallMoors = 2,
    kMediumMoors = 4,
    kLargeMoors = 8,
};
// Does terminal type `type` take a ship of `classes` (Freelancer-Decomp DockQueues.cpp 60-83, the switch of FUN_06f6c580)
bool Fits(u32 type, u32 classes);

struct Queue
{
    Entry mine;                  // our waiting entry
    int ahead = 0;               // waiting entries before ours (0 in single player: players go first)
    std::vector<int> fit;        // the terminal indices our request can be granted
    std::vector<Entry> holders;  // the docking entries holding them, in list order
    std::vector<Entry> others;   // the target's other docking entries (terminals we do not fit)
};
// Our ship's place: its waiting entry (none: not queued, the reason), the terminals it fits (its entry's index when
// one is given, else every terminal of `terminals` that fits `classes`) and the docking entries on those (same system
// and target). nullptr on success.
const char* Holders(const Lists& l, u32 ship, const std::vector<Terminal>& terminals, u32 classes, Queue& out);

// The dock target's terminals (GetTerminalInfo 0, 1, ... until it fails, as ChooseDockTerminal walks them); empty
// when none or the export is missing.
std::vector<Terminal> Terminals(u32 target);

// ---- the request's answer foretold (R0: no countdown of our own leg while the game is about to queue us) ----
// Our DockBehavior sends the request entering state 4 from 3 (Common.dll common_dockbehavior.cpp 1479-1526), and
// Server's request calls Content's HandleDockRequest in the same call: reply 3 (queued) when no terminal we fit is free,
// a docking entry on each (Freelancer-Decomp Content\DockQueues.cpp 1370-1454; dock_queue run q8 queue_1.tsv, 29 Nov
// 2026: our states 1 / 2 / 3 / 4 at 0.115 / 0.215 / 0.415 / 0.615 s from 1200 m, the reply ~15 ms after the request).
// So the lists read before the request tell its answer, if nothing frees a terminal before it is sent.
// Imminent: our own dock state `state` (1-4) and, in state 1 (the goto toward the dock point, op range kGotoRange m:
// docs\game\combat.md "The dock maneuver's path"), our distance `toDest` to the dock point at `speed` m/s: the goto
// ends within kLead s. A far start reads not imminent (the holder may be gone long before we ask).
constexpr float kGotoRange = 1000.0f, kLead = 1.0f;
bool Imminent(int state, float toDest, float speed);
// Before our request (our ship in neither list): every terminal of `target` we fit held by a docking entry, `q.fit` /
// `q.holders` filled as Holders() does (q.mine unset). nullptr: the game would queue us; else why not.
const char* Predict(const Lists& l, u32 ship, u32 target, const std::vector<Terminal>& terminals, u32 classes, Queue& q);
// Before the server's answer reaches HUD 2 (its Docking() state 1): the words, not our own leg's countdown, from our
// request on in every order of the request, its answer and our reads. Our waiting entry for `target` in the lists:
// the game has queued us (its answer is on its way: dock_queue runs j1a queue_4 / j1b queue_5, 29 Nov 2026, the answer
// row 4.6 / 5 ms after the refresh that read our state 4 and our entry - that refresh drew our own leg's 0:09) - nullptr,
// `queued` set. Our docking entry: granted (our leg counts). Else, with the request `imminent`, Predict's forecast.
// nullptr: show the words.
const char* Foretell(const Lists& l, u32 ship, u32 target, const std::vector<Terminal>& terminals, u32 classes,
                     bool imminent, Queue& q, bool& queued);
// The `p` row's reason when our waiting entry is in the lists (Foretell's `queued`), and the reason a row recorded
// before Foretell gave for it (then counted not foretold): the replay reads either as the words
extern const char* const kOursQueued;
extern const char* const kOursQueuedOld;

// ---- step 3: when each holder lets its terminal go ----
// A docking entry ends (and FinishDocking grants the next waiter in the same server step) when the ship's "hpmount"
// hardpoint comes inside the bay's docking sphere (Server EqObj::process_dock_queue: |hpmount - the mount| < radius,
// Freelancer-Decomp server_gameobject.cpp 2466-2574; the mount is CEqObj::launch_pos = the sphere's hardpoint, the one
// get_dock_hardpoints gives), or at the game's time-out: an entry neither launching / moored nor "never" kicked after
// `kick` s of the Content clock (DockQueues.cpp 576-660; the tick skips a formation's follower). Seen at the Li01 ->
// Li02 gate (docs\game\flight.md "The dock queues"): our grant in the frame of the holder's release.
constexpr int kModeNotRecorded = -2; // Holder::behavior not read (a row before the cell, a Holder made by hand)
struct Holder
{
    Entry e;                  // its docking entry
    arrival::In in;           // its own reads as arrival::Eta takes them: me its centre, dp its dock state, the target's bays
    bool formationOk = false; // its formation read (IObjInspect::get_formation_leader)
    bool follower = false;    // a formation's follower: docks after its leader, the kick skips it (not modelled)
    // set with `follower` by the formation memory (FormationMemory::Why: its entry seen in a formation, or not seen
    // apart from one at its first appearance); null when `follower` is its own read. Recorded as the follower cell.
    const char* seen = nullptr;
    // its formation's followers (CShip::get_formation_follower_count; -1 unread): a leader's followers take entries on its
    // terminal at its release and hold it on (dock_queue run q2, 29 Nov 2026: a lone holder's follower held the gate 1 s
    // more; docs\game\flight.md "The dock queues": the last of a convoy 14 s after its leader) - not modelled
    int followers = -1;
    bool hpOk = false;        // its "hpmount" hardpoint read (world)
    float hp[3] = {};
    double game = -1;         // the game clock of these reads (s; its speed's change between reads: Track)
    // its running behaviour, read on every refresh (ai::DockMode; Released's quit): the index (7 Dock, 4 Flee, ...; -1
    // unread; kModeNotRecorded a row recorded before the cell, or a Holder made by hand), its dock read through a
    // dock-type Flee (`viaFlee`), its server object gone (`gone`: destroyed, or left the system)
    int behavior = kModeNotRecorded;
    bool viaFlee = false, gone = false;
};
// A holder's reads from one refresh to the next (one per holder, kept by the caller as its Memo; Released updates it):
// its speed then (the acceleration the force law reads), its spline (a rebuild: a disturbance), whether its number
// was shown, the disturbance's hold (R4: hidden until kCalm calm, consistent refreshes)
struct Track
{
    double game = -1;
    float speed = -1, est = -1;
    float sp[4][3] = {};
    // the game's spline follower's t on its spline (SplineMoveIdea +0x170 PersistedT, as Released reckons it: a rebuilt
    // spline keeps it, its search runs forward only; -1 none)
    float t = -1;
    bool in8 = false, shown = false, disturbed = false;
    int calm = 0;
    // the highest dock state read on this track and when (a restart: back below 8 after 8; kept across Follow's reset)
    int peak = 0;
    double peakAt = -1;
};
struct Release
{
    float bound = -1; // the time-out: the latest it holds (s; -1 none - launching, moored, "never", a follower)
    float est = -1;   // when it lets go (s, never past `bound`); -1 not known (`why`)
    // how `est` was made: 'l' a jump gate's last phase (dock state 8: the spline's arc to the dock point, then the line
    // on to the release; state 9: the line) by the game's own steering (LastPhase), its speed at or under its engine's
    // top and its way along the path; 'a' the same with the speed over the top (pushed); 'd' held by a disturbance
    // (Track), 't' its way off the path (turning, pushed off its spline); 'r' a
    // lane ring's last line, 'h' a hole's; 'c' the calculator to a gate's / ring's dock point, then the line; 'b' a
    // berth's calculator
    char how = '-';
    float reach = 0;  // m: its centre's distance from the mount at the release (the radius + its hpmount ahead)
    // the gate's last phase (recorded in the `H` row; -1 / -2 not reached): `path` m its centre has left to the
    // release, `arc` the spline's part of it (state 8), `along` the cosine of its velocity to the path's way (the
    // spline's tangent in state 8, the line to the mount in 9), `speed` its centre's m/s, `band` s the estimate at that
    // speed less the one at its engine's top speed (0 at or over the top; -1 its engine unread)
    float path = -1, arc = -1, along = -2, speed = -1, band = -1;
    bool trig = false; // this read set off the disturbance hold (Track: rebuilt spline, over the top, off its path)
    // the game's spline throttle now (state 8: SplineMoveIdea's bank factor, 0.1..1; -1 not reckoned) and the follower's
    // t it was read at (recorded last in the `H` row: a row without them was made by the force law before the spline
    // follower's model)
    float bank = -1, t = -1;
    const char* why = nullptr;
};
// One holder's own reads (game thread; dockqueue_game.cpp): its motion (space::ShipMotionOf), its CShip's flight model,
// its dock state from the server's behaviour manager (judged as a path: ai::JudgeDockPath), its granted bay, the
// target's bays (Server.dll's object -> get_dock_hardpoints), its formation leader and hpmount (its server IObjRW). The
// target's own pose, box, radii and type are the caller's to fill (hudinfo: our own dock's reads of the same target).
void ReadHolder(const Entry& e, Holder& h);
// A holder's obstacle avoidance (the recorder's `P` row only, to explain a disturbance; no estimate reads it): its
// behaviour manager +0x0C the PathfindManager, which embeds the ObstacleAvoidance at +0x268: Active (u8) +0x2D4, the
// contact's id +0x2F0 (Freelancer-Decomp src\include\common_iface.h 1370, common_pathfind.h 260, common_aisteer.h
// 101-143), taken only when the avoidance's Owner (+0x00) is that manager. -1 / 0: unread (not verified in game).
void ReadAvoidance(u32 ship, int& active, u32& contact);
// One holder's release (`clock` / `kick`: Lists'). `memo`: the holder's own arrival::Memo (one per holder); `track`
// its Track (one per holder; null: no follower's t carried, no disturbance hold).
// A gate's last phase: the game's own steering flown forward (LastPhase) - its speed by the force law (flight.h: m dv/dt
// = F - d v) toward the spline follower's throttle times its engine's top, its way turning onto its path at its turn
// rate. Its disturbance (R4): a spline rebuilt in state 8 (kHoldOnRebuild), a speed over its top, or its way off its
// path after a number - 'd', not shown, until kCalm reads in a row are calm, shown-worthy and consistent (each answer
// within kSteady s of the last one less the time between them).
Release Released(const Holder& h, double clock, double kick, arrival::Memo& memo, Track* track = nullptr);
// A gate holder's time to its release by the game's dock steering (Freelancer-Decomp src\Common: DockBehavior case 8 /
// 9 common_dockbehavior.cpp 1561-1580, SplineMoveIdea::Update common_splinemoveidea.cpp 231-420, ICRSplineSegment
// common_crspline.cpp, CShip common_cship.cpp 1384-1500). In state 8 the follower sets its throttle each frame to the
// bank factor max(0.1, cos(its way, Far - Look)): Look = its centre + its way x L (L = top x tau: the coast distance
// from the top, get_distance_travelled(0, top, 1000); get_initial_speed_to_coast_distance and get_projected_throttle
// turn the factor back into a throttle), Far = the spline at T2 + (its radius + 50) / |P2 - P1| (get_spline_length
// reads |P2 - P1|: its unsigned DIV), T2 the spline's t nearest Look searched forward from the follower's t. The
// spline is rebuilt from the ship while its face angle is >= pi/16 and the follower's t is kept (SetSpline does not
// reset PersistedT): its reference then stands ahead of the ship and the throttle falls (dock_queue run j1b, 29 Nov
// 2026, queue_6: holder 1382's speed share 0.88 against the bank factor 0.87 by the carried t, 0.97 by a fresh one).
// Flown forward from this read: along its spline from the nearest point (its flown path matched the planned one
// within 2 m once on it), its way turning onto the path at its turn rate (the share of its speed along the path),
// then the line from P2 at full throttle to the release (its path less `reach`). `t`: the follower's t now (the
// caller's carried one searched forward on this spline, else the nearest); `bank` the throttle now. -1 when unread.
float LastPhase(const Holder& h, const arrival::Bay& bay, float reach, float carriedT, float& t, float& bank);
// The cosine of the holder's velocity to the line from its centre to its bay's mount (-2: its position, bay or speed
// unread or too small to tell); Released's 'l' in state 9 needs it at least 0.90 (dockqueue.cpp kAimMin)
float LineAim(const Holder& h);
// The length of the dock spline `p` (P0..P3, Catmull-Rom from P1 to P2: flight::SplinePoint) left from the point on it
// nearest `me`: 64 chords, `me` projected onto the nearest (flight::SplineLeft adds the distance to the nearest sample
// instead, up to ~25 m off near P2 where the samples spread). `way` the unit direction of that chord, `off` m from it.
float ArcLeft(const float p[4][3], const float me[3], float way[3], float& off);

// The release kinds shown on the HUD: 'l' only, a jump gate's last phase by the holder's dock state and the game's own
// steering (LastPhase), judged on recorded legs (dock_queue runs q3-q7b, j1a / j1b, 29 Nov 2026: tests\unit\fixtures\
// eta\ queue_lone_*.tsv, queue_accel.tsv, queue_turn.tsv, queue_curve.tsv, queue_bump.tsv, queue_flash.tsv,
// queue_bank.tsv). Not proven in general: run
// q7's holder 375 (queue_bump.tsv) flew its straight spline at top speed for 7 s, read 2.35 s short, then was pushed
// (102.5 m/s of 80 in one refresh), swerved and slowed - nothing in its reads before foretold it; a follower's entry is
// kept out by the formation memory (FormationMemory). The others are computed and recorded, never shown, until a
// recorded leg proves them: 'a' a speed over the top (a push: queue_bump.tsv's 102.5 m/s; until round 2 of the R&D also
// a speed far under it, as run q5's holder 202 gathering speed after its own dock, queue_accel.tsv, 37 s long by the held
// speed - LastPhase reads it within 0.10 s), 'c' 16-21 s long for the followers of run q2 left alone at the gate (their leader gone: no
// formation read, a fresh dock from state 1, released 1 s later), 'b' / 'r' / 'h' never seen queued. (A deviation from
// "the calculator first": the calculator's answer for a holder is kept out of the HUD until a leg shows it right.)
bool Proven(char how);

// Released's quit reasons (a holder whose behaviour is recorded: Holder::behavior; report_rules_research.md, 30 Nov
// 2026): its server object gone; its behaviour switched away from Dock (7) and not a dock-type Flee (ai::DockMode
// viaFlee) - SetCurrentBehavior's outgoing Disengage cancels its entry; its dock state back below 8 after 8 on its Track
// (DockBehavior's cancel and restart, common_dockbehavior.cpp 1419-1425, 1718-1762). No estimate, never shown. QuitKind:
// "destroyed" / "switch" / "restart" for these reasons, else null (the replay's count).
extern const char* const kQuitGone;
extern const char* const kQuitSwitch;
extern const char* const kQuitRestart;
const char* QuitKind(const char* why);

struct Wait
{
    float seconds = -1; // until our terminal frees (-1 not known: `why`)
    float bound = -1;   // the time-out's bound on it (-1 none)
    // the wait shown: `seconds` known and every release in it of a Proven kind (else `why` says which is not)
    bool shown = false;
    const char* why = nullptr;
};
// Our wait: the soonest of the terminals we fit, each held by exactly one holder whose release is known (`rel`: one per
// `q.holders`, in order). Not known when a ship waits ahead of ours, a terminal we fit has no holder (a moving target's
// reply 3) or several (a convoy: DockFormationFollowers puts the followers on the leader's terminal), or a release is
// not known. Known but not shown when a release is of a kind not yet Proven.
Wait WaitOf(const Queue& q, const std::vector<Release>& rel);

// ---- the formation memory: each docking entry's formation from its first appearance ----
// A formation's follower gets its docking entry at its leader's grant, while the leader exists (Content's
// DockFormationFollowers: docs\game\flight.md "The dock queues"), then reads as no follower once the leader has gone
// (dock_queue runs q2 / q5 / q6, 29 Nov 2026: holders 202 / 146 / 259, left alone at the gate; 259 turned onto the line
// at top speed and read up to 8.95 s off). So each docking entry's formation is read once, at the first look that finds
// it, and kept while the entry stays in the list; a holder shows a wait only when its entry was seen apart from any
// formation then (verdict 'n'). Everything else reads as a follower (QUEUED): 'f' seen in a formation (a follower, or a
// leader with followers; at its first look or later, Mark), 'u' first seen without a look just before it (it appeared
// before the memory watched: the first look of a load, or after a gap of more than kMaxGap s), 'r' its formation
// unread at its first look, '-' never looked at. Reset at each game load (the caller's count) and when the entries'
// clock runs back (a fresh Content.dll). Pure: tests\unit\dockqueue_test.cpp.
class FormationMemory
{
public:
    // a ship's formation: 1 in one (a follower, or a leader with followers), 0 none, -1 unread
    typedef int (*ReadFn)(u32 ship, void* ctx);
    static constexpr double kMaxGap = 1.0; // s between looks for an entry new at a look to count as just appeared
    // One look at the lists (`l.ok`; a failed read changes nothing, its time counts toward the gap). `now` the wall
    // clock (s), `load` the game's load count.
    void Look(const Lists& l, double now, u32 load, ReadFn read, void* ctx);
    char Of(const Entry& e) const; // the entry's verdict ('-' not in the memory)
    void Mark(const Entry& e);     // the entry seen in a formation since (its own reads during our queue): 'f'
    void Reset();
    size_t Size() const { return recs_.size(); }
    static const char* Why(char verdict); // the reason the verdict hides the wait (null for 'n')

private:
    struct Rec
    {
        u32 ship = 0, target = 0, system = 0;
        char v = '-';
    };
    std::vector<Rec> recs_;
    double last_ = -1, clock_ = -1;
    u32 load_ = 0;
    bool have_ = false;
};

// The recorder's rows (hudinfo etarec; tests\unit\arrival_replay_test.cpp): `H` one holder (its entry, formation,
// hpmount, the answer), then its `N` row (arrival::Row of its `in`, tagged N, against that ship's row before); `Q` the
// wait (the entries' clock, kick, ahead, the terminals we fit, the answer). `now` the file's clock, `game` the game
// clock. hudinfo also writes `W now game` at the grant (the server's reply 4 after a 3).
std::string HolderRow(double now, double game, const Holder& h, const Release& r);
// h.in left as it is; a row without the followers' cell (recorded before it: runs q1 / q2) reads them unread (-1).
// `phase` (optional): whether the row carries the last phase's cells (path, arc, along, speed, band: recorded since
// the phase estimate; a row before them was made by the straight line to the mount, so its `est` is not the rule's now)
// `law` (optional): the row carries the disturbance trigger's cell (recorded since the force law and its Track: a row
// before it was made by the held speed, its `est` not the rule's now). `h.game`: the row's game clock.
// `steer` (optional): the row carries the spline follower's cells (bank, t: recorded since LastPhase; a row before them
// was made by the force law, its `est` not the rule's now).
// `mode` (optional): the row carries the holder's behaviour cells (Holder::behavior, viaFlee, gone: recorded since
// Released's quit reasons; a row before them keeps kModeNotRecorded and replays by the rule it was made by).
bool ParseHolderRow(const std::string& line, Holder& h, Release& r, bool* phase = nullptr, bool* law = nullptr,
                    bool* steer = nullptr, bool* mode = nullptr);
std::string WaitRow(double now, double game, const Lists& l, const Queue& q, const Wait& w);
// A `Q` row back: the entries' clock and kick, q.ahead and q.fit, the answer, the number of holders (their `H` rows
// before it in the same refresh)
bool ParseWaitRow(const std::string& line, double& clock, double& kick, Queue& q, Wait& w, u32& holders);

// Debug: `dockq` (both lists and our place), `dockq raw` (also the layout), `dockq ship <id>` (a ship's dock behaviour,
// server and client side), `dockq watch on|off` (a per-frame log of list changes and the holders' distance, for the
// timing check; dormant unless armed).
bool Command(const std::string& cmd, const std::string& rest, std::string* reply);
// Once per frame (core frame): returns at once unless `dockq watch on`.
void Watch();
// Once per frame (core frame, `loads` the game's load count) and before each queued refresh (QueueWait: the frame's
// count): the formation memory's look at the docking list, the new entries' formation read (Server.dll's object, the
// CShip's follower count). Single player (no Content.dll: nothing).
void Observe(u32 loads);
void Observe();
// The memory's verdict on a docking entry (FormationMemory::Of) and its Mark
char Remembered(const Entry& e);
void RememberFormation(const Entry& e);

// ---- the pure pieces (tests\unit\dockqueue_test.cpp drives them over a fake memory) ----
namespace raw
{
typedef bool (*ReadFn)(uintptr_t addr, void* out, size_t len, void* ctx);

struct Layout
{
    uintptr_t image = 0, imageEnd = 0;    // Content.dll's image (HMODULE .. + SizeOfImage)
    uintptr_t waitHeadAt = 0, dockHeadAt = 0; // the lists' head pointers (each list's size right after: +4)
    uintptr_t clockAt = 0;                // the Content game clock (double)
    double kick = 0;                      // the tick's time-out constant (s)
    u32 shipOff = 0, insideOff = 0, timeOff = 0, neverOff = 0; // node offsets from the code
    u32 systemOff = 8, targetOff = 0x10, indexOff = 0x14;      // node offsets from the decomp (DockQueues.h)
};

extern const char* const kTickSig;   // FUN_06f6c250 (the heartbeat's walk of the docking list)
extern const char* const kCancelSig; // FUN_06f6e810 (CancelShipDocking: the waiting list's erase)
extern const char* const kFinishSig; // FUN_06f6e9d0 (FinishDocking: the docking entry's erase, then the waiters)

// The layout from the three signature matches (the address each matched at) and the bytes around them: every operand
// read, each list's head / size / object checked against the others, the clock getter's bytes and the time-out's
// value checked. nullptr on success, else why not.
const char* ParseLayout(ReadFn read, void* ctx, uintptr_t tick, uintptr_t cancel, uintptr_t finish, Layout& out);

// Walks both lists (links both ways, the size, every value plausible). nullptr on success (`out` filled but its
// ok / reason), else the reason (`out`'s lists then empty).
const char* Walk(const Layout& l, ReadFn read, void* ctx, Lists& out);
} // namespace raw
} // namespace dockq
