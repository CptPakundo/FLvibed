// The dock / goto countdown replayed offline (GitHub 96; audit 157_ E): every recorded leg in tests\unit\fixtures\eta\*.tsv
// (written in game by `hudinfo etarec`, tests\game\dock_sites.ps1 and tests\game\lane_rings.ps1 -Record) runs through
// core\game\arrival.cpp's Eta, the function the game runs, and HUD 2's countdown (core\game\countdown.h) at the recorded
// refreshes. Checks: the replay is faithful (the model's answer and the drawn value as the game logged them). Prints per
// leg the unrounded error of the shown time left against the real end (a gate's / hole's: its first jump read): max |err|
// in the leg's first 2 s / after (when) / mean after / rises / 0:00 early, with the owner's bar (<= 1 s in the first 2 s,
// <= 0.5 s after, never rising) as PASS / FAIL. The bar is printed, not checked: the model is tuned against the TUNING
// legs' table; the HELD-OUT legs (kHeldOut) are judged only with FLV_ETA_HELDOUT=1.
// A lane ride (kind 4) runs route::RideTimeLeft on its recorded inputs (`L` / `l` rows; a leg recorded before them: its
// recorded values); a gate's / hole's jump runs arrival::JumpLeft on its `j` rows, judged as `<leg>:jump` to the jump-in's end
// on the game clock (a row's own cell; rows recorded before it: put on it between the `J` and `E` rows).
#include "test.h"

#include "game/arrival.h"
#include "game/countdown.h"
#include "game/dockqueue.h"
#include "game/route.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>

namespace
{
// The split (audit 153_ "STATE tune offline", fixed 17 Nov 2026 before the tuning began): the model is tuned on the
// TUNING legs only; the HELD-OUT legs are judged once after it and never tuned on. The rule: the legs grouped by site
// kind as the model reads it (base b, planet ring p, gate g, hole h, lane ring r, goto o, lane ride: lr_d_dock and
// lr_d2_dock are base docks), each group in name order; held out = the first leg of every group of two or more, and the
// fifth of a group of six or more (8 of 28). lr_e_gate (first recorded 17 Nov 2026, rec2): held out, assigned before its
// result was seen (the rule would have moved lr_c_gate; the split stays as fixed).
const char* const kHeldOut[] = {"baseBaltimore_1800", "baseNewark_1800", "baseManhattan_1800", "gateCalifornia_1800", "hole_1800",
                                "lr_a_approach",      "ringnear_1800",   "lr_a_ride",          "lr_e_gate"};
bool HeldOut(const std::string& leg)
{
    for (const char* h : kHeldOut)
        if (leg == h)
            return true;
    return false;
}

struct Shown
{
    double t = 0;
    int kind = 0;
    float raw = -1, shown = -1; // as recorded
    float rawReplay = -1, shownReplay = -1;
    float countdownRec = -1; // the countdown run on the recorded raw (the replay's own faithfulness)
    bool cine = false, replayed = false;
    double g = -1; // the game clock (the row's last cell; -1 not recorded)
    arrival::Parts parts; // the replayed model's parts at the row before
};

struct LegResult
{
    std::string name;
    int frames = 0;
    float rawDiff = 0, shownDiff = 0; // max |replay - recording| (the model's answer; the countdown on the recorded answers)
    std::vector<Shown> s;
    double end = -1, jump = -1;
    double endG = -1, jumpG = -1; // the same on the game clock (-1 not recorded)
    bool game = false;            // judged on the game clock
    std::vector<std::pair<double, double>> clock; // the `G` rows: wall, game
    struct Wait
    {
        double a = 0, b = 0;
    };
    std::vector<Wait> waits; // the dock read in state 4 (the request's wait: a queue or a busy bay), wall clock
    // the game clock at wall time `t` (the nearest `G` row before; none: `t`)
    double Game(double t) const
    {
        const std::pair<double, double>* best = nullptr;
        for (const auto& c : clock)
            if (c.first <= t)
                best = &c;
        return best ? best->second + (t - best->first) : t;
    }
    bool gate = false; // a gate / hole: the approach ends at the first jump read
    char kind = '-';   // the model's kind at the first answer (arrival::Parts::kind; '4' a lane ride)
    // a lane ring's / gate's first state-6 answer: the face left (rad past pi/8) and the nose's angle off the dock point
    float face6 = -1, nose6 = -1;
    // the ride (`L` / `l` rows): route::RideTimeLeft recomputed against the recorded answer; the jump (`j` rows):
    // arrival::JumpLeft recomputed, judged on its own rows against the jump-in's end (is_jumping let go)
    double endE = -1, endEG = -1; // the `E` row (a gate's / hole's: the jump-in ended), wall and game clock
    float rideDiff = 0, jumpDiff = 0;
    float flight = -1, flightDiff = 0; // a hole's flight in (arrival::HoleFlight on the last `F` row before the jump)
    bool flightSet = false;
    int rideRows = 0;
    struct JRow
    {
        double t = 0, g = -1; // wall, game clock (-1: a row recorded before the cell)
        float total = 0, since = 0, arrivedAgo = -1;
        float left = 0;
    };
    std::vector<JRow> j;
    // the jump judged on the game clock (GitHub 96, 28 Nov 2026: the jump runs on game time, hudinfo::Jumping counts it
    // there): 'g' every row carries it, 'l' rows recorded before the cell (their since / change counted on the wall) put
    // on it linearly between the `J` and `E` rows' game cells, 'w' neither (the wall clock)
    char jumpClock = 'w';
    // the dock queue (`H` / `N` / `Q` / `W` rows, GitHub 96 steps 3-5): each refresh's wait replayed from its holders'
    // recorded reads (dockq::Released / WaitOf), the recorded one beside it, and the grant
    struct QRow
    {
        double t = 0, g = -1;
        // the recorded estimate, the replayed one, the replayed one as shown (-1: the words; dockq::Wait::shown)
        float wait = -1, waitReplay = -1, shown = -1, bound = -1;
        int holders = 0;
        float topShare = -1; // the slowest holder's speed over its engine's top speed (-1 none read)
        float aim = -3;      // the least aimed holder's dockq::LineAim (-2 unread; -3 no holder)
        float along = -3;    // the least along its path (dockq::Release::along as replayed; -3 none)
        float overTop = -1;  // the fastest holder's speed over its engine's top speed (-1 none read)
        char how = '-';      // the first holder's (FLV_ETA_DUMP's view)
        float band = -1, path = -1;
        bool trig = false, disturbed = false; // a holder's disturbance trigger / hold this refresh (dockq::Track)
        bool s8 = false;                      // the first holder in its dock state 8 or 9 (R2's refreshes)
    };
    std::vector<QRow> q;
    double grant = -1, grantG = -1;
    float holderDiff = 0, waitDiff = 0; // max |replayed - recorded| (a holder's release; the wait's estimate)
    // holder rows recorded before the last phase's cells (dockq::ParseHolderRow `phase`): made by the straight line, so
    // neither they nor their refresh's wait are held to the replayed rule (faithfulness: the rows with the cells only)
    int oldRows = 0;
    int known = 0;                       // refreshes whose wait was shown (the countdown counted through the queue)
    int hidden = 0;                      // refreshes whose wait was estimated but not shown (a kind not yet proven)
    // the forecast before the answer (`p` rows, hudinfo::QueuePredicted; R0): rows, forecast queued, the imminence
    // replayed against the recorded one (dockq::Imminent: mismatches), a forecast without imminence (never)
    int pRows = 0, pQueued = 0, pMismatch = 0, pOurs = 0; // (pOurs: rows that read our own waiting entry)
    // a holder's behaviour (H rows with the cells, dockq::ParseHolderRow `mode`; Fix A / B of 30 Nov 2026): rows with
    // them, rows reading index 4, read through a Flee; quit rows by kind (switch, restart, destroyed: dockq::QuitKind as
    // replayed), rows whose replayed quit is not the recorded one; the first refresh with a quit (file clock) and the
    // numbers shown on a quit refresh / on a later one
    int modeRows = 0, flee4 = 0, viaFlee = 0, quitDiff = 0, shownOnQuit = 0, shownAfterQuit = 0;
    int quits[3] = {};
    double quitFirst = -1;
    double pImminent = -1; // the first `p` row with the request imminent (R0's window: our request on; -1 none)
};

struct Verdict
{
    int n = 0, rises = 0;
    double length = 0, first = 0, after = 0, afterAt = 0, mean = 0, zeroEarly = -1;
    double wait = 0; // judged before a wait of this long (0: none)
    bool pass = false;
};

// `remembered`: a holder's ship replayed as the formation memory would have read its entry (seen in a formation:
// dockq::FormationMemory, recorded in the `H` row's follower cell since; 0 none) - for a leg recorded before the memory
LegResult Replay(const std::string& path, const std::string& name, u32 remembered = 0)
{
    LegResult r;
    r.name = name;
    arrival::In in;
    arrival::Memo memo;
    eta::Countdown cd, cdRec;
    float lastReplay = -1;
    bool haveRow = false;
    arrival::Parts lastParts;
    route::Lane ride;
    float fromS = 0, rideLeft = -1;
    bool haveRide = false, inWait = false;
    double waitA = 0;
    // the queue: each holder's reads and memo by ship, this refresh's holders and the wait
    std::map<u32, arrival::In> holderIn;
    std::map<u32, arrival::Memo> holderMemo;
    std::map<u32, dockq::Track> holderTrack;
    dockq::Holder pendingH;
    dockq::Release pendingR;
    bool havePending = false, pendingPhase = false, pendingMode = false, queuedNow = false, wasKnownRep = false,
         wasKnownRec = false;
    std::vector<bool> refreshMode; // this refresh's holder rows carry the behaviour cells
    bool foretoldNow = false; // this refresh's `p` row forecast the queue (HUD 2 shows the words)
    std::vector<dockq::Holder> refreshH;   // this refresh's holders as recorded (`H` + `N`)
    std::vector<dockq::Release> refreshR; // their recorded releases
    std::vector<bool> refreshPhase;        // their rows carry the last phase's cells
    float waitNow = -1;
    for (const std::string& line : ReadLines(path))
    {
        if (line.empty() || line[0] == '#')
            continue;
        if (line[0] == 'M')
        {
            CHECK(arrival::ParseMemo(line, memo));
            continue;
        }
        if (line[0] == 'H')
        {
            pendingH = dockq::Holder{}, pendingR = dockq::Release{};
            bool law = false, steer = false;
            havePending = dockq::ParseHolderRow(line, pendingH, pendingR, &pendingPhase, &law, &steer, &pendingMode);
            // (held to the rule now: rows made by LastPhase, the game's steering - round 2 of the R&D)
            pendingPhase = pendingPhase && law && steer;
            CHECK(havePending);
            if (remembered && pendingH.e.ship == remembered)
                pendingH.follower = true, pendingH.seen = dockq::FormationMemory::Why('f');
            continue;
        }
        if (line[0] == 'N')
        {
            CHECK(havePending);
            if (!havePending)
                continue;
            std::string f = line;
            f[0] = 'F';
            float rec = -1;
            arrival::In& hin = holderIn[pendingH.e.ship]; // (its cells against that ship's row before)
            CHECK(arrival::ParseRow(f, hin, rec));
            pendingH.in = hin;
            refreshH.push_back(pendingH), refreshR.push_back(pendingR), refreshPhase.push_back(pendingPhase);
            refreshMode.push_back(pendingMode);
            havePending = false;
            continue;
        }
        if (line[0] == 'Q')
        {
            double clock = 0, kick = 0;
            dockq::Queue q;
            dockq::Wait w;
            u32 n = 0;
            CHECK(dockq::ParseWaitRow(line, clock, kick, q, w, n));
            LegResult::QRow row;
            const char* p = line.c_str() + 2;
            char* e = nullptr;
            row.t = strtod(p, &e), row.g = strtod(e, nullptr), row.wait = w.seconds, row.bound = w.bound;
            row.holders = static_cast<int>(n);
            // each holder's release replayed on its recorded reads (its own memo), then the wait
            std::vector<dockq::Release> rel;
            bool allPhase = true;
            for (size_t i = 0; i < refreshH.size(); ++i)
            {
                rel.push_back(dockq::Released(refreshH[i], clock, kick, holderMemo[refreshH[i].e.ship],
                                              &holderTrack[refreshH[i].e.ship]));
                row.trig = row.trig || rel.back().trig;
                row.disturbed = row.disturbed || rel.back().how == 'd';
                if (refreshPhase[i])
                    r.holderDiff = std::max(r.holderDiff, std::fabs(rel.back().est - refreshR[i].est));
                else
                    ++r.oldRows, allPhase = false;
            }
            bool quitNow = false;
            for (size_t i = 0; i < refreshH.size() && i < refreshMode.size(); ++i)
            {
                if (!refreshMode[i])
                    continue;
                ++r.modeRows, r.flee4 += refreshH[i].behavior == 4 ? 1 : 0, r.viaFlee += refreshH[i].viaFlee ? 1 : 0;
                const char* a = dockq::QuitKind(rel[i].why);
                const char* b = dockq::QuitKind(refreshR[i].why);
                if ((a == nullptr) != (b == nullptr) || (a && strcmp(a, b) != 0))
                    ++r.quitDiff;
                if (a)
                    quitNow = true, ++r.quits[a[0] == 's' ? 0 : a[0] == 'r' ? 1 : 2];
            }
            CHECK(n == refreshH.size());
            for (size_t i = 0; i < refreshH.size(); ++i)
            {
                const dockq::Holder& h = refreshH[i];
                q.holders.push_back(h.e);
                const float top = h.in.modelOk ? h.in.m.engine.top() : 0, v = std::sqrt(h.in.vel[0] * h.in.vel[0] +
                                                                                     h.in.vel[1] * h.in.vel[1] +
                                                                                     h.in.vel[2] * h.in.vel[2]);
                if (top > 1)
                {
                    row.topShare = row.topShare < 0 ? v / top : std::min(row.topShare, v / top);
                    row.overTop = std::max(row.overTop, v / top);
                }
                const float aim = dockq::LineAim(h);
                row.aim = row.aim < -2.5f ? aim : std::min(row.aim, aim);
                row.along = row.along < -2.5f ? rel[i].along : std::min(row.along, rel[i].along);
                if (i == 0)
                    row.how = rel[i].how, row.band = rel[i].band, row.path = rel[i].path,
                    row.s8 = h.in.read && h.in.dp.state >= 8;
            }
            // (a refresh that read no lists or no place: its recorded answer, -1, never shown)
            const bool replays = n == refreshH.size() && !q.fit.empty();
            const dockq::Wait wr = replays ? dockq::WaitOf(q, rel) : dockq::Wait{};
            row.waitReplay = replays ? wr.seconds : w.seconds;
            row.shown = replays && wr.shown ? wr.seconds : -1;
            if (allPhase)
                r.waitDiff = std::max(r.waitDiff, std::fabs(row.waitReplay - row.wait));
            r.known += row.shown >= 0 ? 1 : 0;
            r.hidden += row.waitReplay >= 0 && row.shown < 0 ? 1 : 0;
            if (quitNow && r.quitFirst < 0)
                r.quitFirst = row.t;
            if (row.shown >= 0 && quitNow)
                ++r.shownOnQuit;
            else if (row.shown >= 0 && r.quitFirst >= 0)
                ++r.shownAfterQuit;
            r.q.push_back(row);
            queuedNow = true, waitNow = row.shown;
            // our own leg while queued: a hole's start counts from the grant (hudinfo::QueueWait does the same after
            // this refresh's own row)
            arrival::HoldQueued(memo, in.now);
            refreshH.clear(), refreshR.clear(), refreshPhase.clear(), refreshMode.clear();
            continue;
        }
        if (line[0] == 'W')
        {
            const char* p = line.c_str() + 2;
            char* e = nullptr;
            r.grant = strtod(p, &e);
            char* e2 = nullptr;
            const double g = strtod(e, &e2);
            r.grantG = e2 != e ? g : -1;
            continue;
        }
        if (line[0] == 'p')
        {
            // `p now game state toDest speed imminent fit holders predicted why`
            const char* p = line.c_str() + 2;
            char* e = nullptr;
            const double pt = strtod(p, &e);
            strtod(e, &e);
            const int state = static_cast<int>(strtol(e, &e, 10));
            const float toDest = strtof(e, &e), speed = strtof(e, &e);
            const bool imminent = strtol(e, &e, 10) != 0;
            strtoul(e, &e, 10), strtoul(e, &e, 10);
            const bool recorded = strtol(e, &e, 10) != 0;
            while (*e == '\t')
                ++e;
            // our waiting entry read in the lists (dockq::Foretell, round 2 of the R&D): the words, whatever the row was
            // made by - a row before Foretell gave it as not foretold (runs j1a queue_4, j1b queue_5: the 0:09 flash)
            const std::string why = e;
            const bool ours = why.rfind(dockq::kOursQueued, 0) == 0 || why.rfind(dockq::kOursQueuedOld, 0) == 0;
            const bool predicted = recorded || ours;
            ++r.pRows, r.pQueued += predicted ? 1 : 0, r.pOurs += ours ? 1 : 0;
            if (imminent && r.pImminent < 0)
                r.pImminent = pt;
            if (dockq::Imminent(state, toDest, speed) != imminent || (predicted && !imminent && !ours))
                ++r.pMismatch;
            foretoldNow = predicted;
            continue;
        }
        if (line[0] == 'F')
        {
            queuedNow = false, waitNow = -1, foretoldNow = false; // (a refresh starts: its `Q` / `p` row comes after)
            float raw = -1;
            CHECK(arrival::ParseRow(line, in, raw));
            arrival::Parts parts;
            lastReplay = arrival::Eta(in, memo, parts);
            if (lastReplay >= 0)
            {
                lastParts = parts;
                if (r.kind == '-')
                    r.kind = parts.kind;
                if (r.face6 < 0 && in.read && (in.dp.lane || in.dp.bay) && in.dp.state == 6)
                {
                    float to[3], d2 = 0, dot = 0;
                    for (int k = 0; k < 3; ++k)
                        to[k] = in.dp.dest[k] - in.me[k], d2 += to[k] * to[k], dot -= in.back[k] * to[k];
                    r.face6 = parts.shortBy, r.nose6 = d2 > 1 ? std::acos(std::clamp(dot / std::sqrt(d2), -1.0f, 1.0f)) : 0;
                }
            }
            const bool waiting = in.read && in.dp.state == 4;
            if (waiting && !inWait)
                waitA = in.now;
            else if (!waiting && inWait)
                r.waits.push_back({waitA, in.now});
            inWait = waiting;
            haveRow = true;
            ++r.frames;
            r.rawDiff = std::max(r.rawDiff, std::fabs(lastReplay - raw));
            if (in.read && (in.dp.flags & (0x40 | 0x800)))
                r.gate = true;
            continue;
        }
        const char* p = line.c_str() + 2;
        char* e = nullptr;
        if (line[0] == 'G')
        {
            const double w = strtod(p, &e), g = strtod(e, nullptr);
            r.clock.push_back({w, g});
            continue;
        }
        if (line[0] == 'L')
        {
            ride = route::Lane{};
            strtod(p, &e);
            fromS = strtof(e, &e), ride.speed = strtof(e, &e);
            const long n = strtol(e, &e, 10);
            for (long i = 0; i < n; ++i)
            {
                ride.x.push_back(strtof(e, &e)), ride.y.push_back(strtof(e, &e)), ride.z.push_back(strtof(e, &e));
                ride.at.push_back(strtof(e, &e));
                ride.rings.push_back(0);
            }
            haveRide = n > 1;
            continue;
        }
        if (line[0] == 'l')
        {
            strtod(p, &e);
            const float atS = strtof(e, &e), rec = strtof(e, &e);
            // (built: the recorded answer is one; the place along the ride is negative before the entry ring - run n96b's
            // ringnear_5000 at -3.5 m, which an `atS >= 0` test took for "not built")
            rideLeft = haveRide && rec >= 0 ? route::RideTimeLeft(route::Law(), ride, fromS, atS) : -1;
            if (rec >= 0 && haveRide) // (a ride whose `L` row came before the recorder was armed: not replayed)
                r.rideDiff = std::max(r.rideDiff, std::fabs(rideLeft - rec)), ++r.rideRows;
            continue;
        }
        if (line[0] == 'j')
        {
            LegResult::JRow j;
            j.t = strtod(p, &e);
            const bool running = strtol(e, &e, 10) != 0;
            const float total = strtof(e, &e), since = strtof(e, &e), arrivedAgo = strtof(e, &e);
            const bool inSeen = strtol(e, &e, 10) != 0, pj = strtol(e, &e, 10) != 0;
            const float rec = strtof(e, &e);
            // a hole's flight as recorded (a row before the cell: none, the gates' rule) and as the last `F` row gives it
            char* e2 = nullptr;
            const float flightRec = strtof(e, &e2);
            const bool hasFlight = e2 != e;
            char* e3 = nullptr;
            const double g = hasFlight ? strtod(e2, &e3) : 0;
            j.g = hasFlight && e3 != e2 ? g : -1;
            if (r.j.empty() && !r.flightSet)
                r.flight = arrival::HoleFlight(in), r.flightSet = true;
            if (hasFlight)
                r.flightDiff = std::max(r.flightDiff, std::fabs(flightRec - r.flight));
            if (running && total > 0)
            {
                // faithful: the recorded answer from the recorded reads; judged: the model now (after the leg: its clock)
                r.jumpDiff = std::max(r.jumpDiff, std::fabs(arrival::JumpLeft(total, since, arrivedAgo, hasFlight ? flightRec : -1) - rec));
                j.total = total, j.since = since, j.arrivedAgo = arrivedAgo;
                r.j.push_back(j);
            }
            (void)inSeen, (void)pj; // (the jump-in's end writes no row: the leg's `E` is it)
            continue;
        }
        if (line[0] == 'S')
        {
            Shown s;
            s.t = strtod(p, &e), s.kind = static_cast<int>(strtol(e, &e, 10)), s.raw = strtof(e, &e);
            s.shown = strtof(e, &e), s.cine = strtol(e, &e, 10) != 0;
            char* e2 = nullptr;
            const double g = strtod(e, &e2); // the game clock (a row before the cell: none)
            s.g = e2 != e ? g : -1;
            // the countdown on the replayed model (a lane ride on route::RideTimeLeft recomputed; a ride recorded without
            // its `L` rows on the recorded values), keyed as the game keys it
            s.replayed = s.kind == 4 ? haveRide && rideLeft >= 0 : haveRow;
            s.rawReplay = s.replayed ? (s.kind == 4 ? rideLeft : lastReplay) : s.raw;
            // queued (a `Q` row in this refresh): the wait and our own leg as one, or the words (-1), as HUD 2 feeds it
            if (s.replayed && queuedNow && s.kind != 4)
                s.rawReplay = eta::QueuedLeft(lastReplay, waitNow);
            else if (s.replayed && foretoldNow && s.kind != 4) // (the queue foretold: the words)
                s.rawReplay = -1;
            const uint64_t key = static_cast<uint64_t>(s.kind) << 32;
            // armed mid-countdown (lane_rings: the first shown value is not the model's own, as a countdown's start is):
            // the game's countdown as it stood
            if (r.s.empty() && s.shown >= 0 && std::fabs(s.shown - s.raw) > 0.001f)
            {
                cd.shown = s.shown, cd.at = s.t, cd.plan = key, cd.over = 0, s.shownReplay = s.shown;
                cdRec = cd, s.countdownRec = s.shown;
            }
            else
            {
                // the wait known from this refresh: a new plan (hud2_data's queueKnown), for each countdown on its own raw
                const bool knownRep = queuedNow && s.rawReplay >= 0, knownRec = queuedNow && s.raw >= 0;
                if (knownRep && !wasKnownRep)
                    cd.plan = 0;
                if (knownRec && !wasKnownRec)
                    cdRec.plan = 0;
                wasKnownRep = knownRep, wasKnownRec = knownRec;
                s.shownReplay = cd.Update(key, s.rawReplay, s.t), s.countdownRec = cdRec.Update(key, s.raw, s.t);
            }
            s.parts = lastParts;
            if (s.kind == 4 && r.kind == '-')
                r.kind = '4';
            if (s.replayed)
                r.shownDiff = std::max(r.shownDiff, std::fabs(s.countdownRec - s.shown));
            r.s.push_back(s);
        }
        else if (line[0] == 'J' && r.jump < 0)
        {
            r.jump = strtod(p, &e);
            char* e2 = nullptr;
            const double g = strtod(e, &e2);
            r.jumpG = e2 != e ? g : -1;
        }
        else if (line[0] == 'E')
        {
            r.end = strtod(p, &e);
            char* e2 = nullptr;
            const double g = strtod(e, &e2);
            r.endG = e2 != e ? g : -1;
        }
    }
    if (inWait)
        r.waits.push_back({waitA, in.now});
    r.endE = r.end, r.endEG = r.endG;
    // the jump's rows on its clock (JumpClock above) and the model's answer on them
    bool allG = !r.j.empty();
    for (const LegResult::JRow& j : r.j)
        allG = allG && j.g >= 0;
    const bool linear = !allG && r.jump >= 0 && r.jumpG >= 0 && r.endE > r.jump && r.endEG > r.jumpG;
    const double rate = linear ? (r.endEG - r.jumpG) / (r.endE - r.jump) : 1;
    r.jumpClock = allG && r.endEG >= 0 ? 'g' : linear ? 'l' : 'w';
    for (LegResult::JRow& j : r.j)
    {
        if (r.jumpClock == 'l')
            j.g = r.jumpG + (j.t - r.jump) * rate;
        const float k = r.jumpClock == 'l' ? static_cast<float>(rate) : 1.0f;
        j.left = arrival::JumpLeft(j.total, j.since * k, j.arrivedAgo >= 0 ? j.arrivedAgo * k : -1, r.flight);
    }
    if (r.gate && r.jump >= 0)
        r.end = r.jump, r.endG = r.jumpG;
    // the game clock where every shown row and the end carry it (the model counts game seconds: under fixeddt a frame
    // rate under 60 runs the game slower than the wall, 28 Nov 2026 baseNewark_1800 0.57-0.71x)
    r.game = r.endG >= 0 && !r.s.empty();
    for (const Shown& s : r.s)
        r.game = r.game && s.g >= 0;
    return r;
}

// The jump countdown on its recomputed rows (raw, every read) against the leg's `E` (the jump-in ended), as Judge
Verdict JudgeJump(const LegResult& r)
{
    Verdict v;
    const bool game = r.jumpClock != 'w';
    const double end = game ? r.endEG : r.endE;
    if (r.j.empty() || end < 0)
        return v;
    const double t0 = game ? r.j[0].g : r.j[0].t;
    float prev = -1;
    double sum = 0;
    int nAfter = 0;
    for (const LegResult::JRow& j : r.j)
    {
        const double t = game ? j.g : j.t;
        if (t >= end)
            break;
        ++v.n;
        const double since = t - t0, e = j.left - (end - t);
        if (since < 2)
            v.first = std::max(v.first, std::fabs(e));
        else
        {
            if (std::fabs(e) > v.after)
                v.after = std::fabs(e), v.afterAt = since;
            sum += e, ++nAfter;
        }
        if (prev >= 0 && std::ceil(j.left - 0.001f) > std::ceil(prev - 0.001f))
            ++v.rises;
        prev = j.left;
    }
    v.length = end - t0;
    v.mean = nAfter ? sum / nAfter : 0;
    v.pass = v.n > 0 && v.first <= 1 && v.after <= 0.5 && v.rises == 0;
    return v;
}

// The queue's wait (GitHub 96 step 5): its replayed answer at each queued refresh against the time left to the grant
// (`W`; on the game clock when every row carries it). The bar (the pass mark set before the first run, 29 Nov 2026):
// within 1.0 s at its first answer, within 0.5 s over the last 2 s before the grant.
struct WaitVerdict
{
    int n = 0, known = 0;
    int flips = 0; // a known refresh followed by one not known (the number gone again before the grant)
    double first = -1, last2 = 0, worst = 0, firstAt = -1; // |error| s; firstAt: the first answer's time before the grant
    bool game = false, pass = false;
    // P4 (dock_queue run q6's mark, 29 Nov 2026): every number given meets the bar - within 1.0 s, within 0.5 s over
    // the last 2 s (none given: in)
    bool every = true;
};
// `estimates`: every replayed estimate, the ones not shown too (the evidence a kind needs before dockq::Proven takes it);
// else the shown wait only (what the countdown counts)
WaitVerdict JudgeWait(const LegResult& r, bool estimates = false)
{
    WaitVerdict v;
    v.game = r.grantG >= 0 && !r.q.empty();
    for (const LegResult::QRow& q : r.q)
        v.game = v.game && q.g >= 0;
    const double end = v.game ? r.grantG : r.grant;
    if (end < 0)
        return v;
    bool wasKnown = false;
    for (const LegResult::QRow& q : r.q)
    {
        const double t = v.game ? q.g : q.t;
        if (t >= end)
            continue;
        ++v.n;
        const float wait = estimates ? q.waitReplay : q.shown;
        if (wait < 0)
        {
            v.flips += wasKnown ? 1 : 0, wasKnown = false;
            continue;
        }
        ++v.known, wasKnown = true;
        const double e = std::fabs(wait - (end - t));
        if (v.first < 0)
            v.first = e, v.firstAt = end - t;
        if (end - t <= 2)
            v.last2 = std::max(v.last2, e);
        v.worst = std::max(v.worst, e);
    }
    v.pass = v.known > 0 && v.first <= 1 && v.last2 <= 0.5;
    v.every = v.worst <= 1 && v.last2 <= 0.5;
    return v;
}

// R2 / R4 (the R&D mark of 29 Nov 2026) on the replayed wait: R2 the share of queued refreshes from the holder's dock
// state 8 on that show a number, and the seconds of QUEUED from there to the first; R4 a disturbed leg (a trigger
// after a number was shown): the time from that trigger to the first refresh without a number, the worst number
// shown before it and from it on (1.0 s the bar), shown again after it
struct R24Verdict
{
    int n8 = 0, shown8 = 0;
    double queuedBefore = -1;
    bool disturbed = false, again = false;
    double latency = -1, preWorst = 0, postWorst = 0;
};
R24Verdict JudgeR24(const LegResult& r)
{
    R24Verdict v;
    const bool game = r.grantG >= 0;
    const double end = game ? r.grantG : r.grant;
    if (end < 0)
        return v;
    double first8 = -1, onset = -1;
    bool wasShown = false;
    for (const LegResult::QRow& q : r.q)
    {
        const double t = game && q.g >= 0 ? q.g : q.t;
        if (t >= end)
            continue;
        if (q.s8)
        {
            if (first8 < 0)
                first8 = t;
            ++v.n8, v.shown8 += q.shown >= 0 ? 1 : 0;
            if (q.shown >= 0 && v.queuedBefore < 0)
                v.queuedBefore = t - first8;
        }
        if (onset < 0 && q.trig && wasShown)
            onset = t, v.disturbed = true;
        if (onset >= 0 && v.latency < 0 && q.shown < 0)
            v.latency = t - onset;
        if (q.shown >= 0)
        {
            const double e = std::fabs(q.shown - (end - t));
            (onset < 0 ? v.preWorst : v.postWorst) = std::max(onset < 0 ? v.preWorst : v.postWorst, e);
            v.again = v.again || (onset >= 0 && v.latency >= 0);
        }
        wasShown = q.shown >= 0;
    }
    return v;
}

// R0: the countdown HUD 2 shows (replayed) from our request on to the queue's first refresh (the game's answer 3): every
// number within 0.5 s of the real end (the words: in). "Our request on": from the first `p` row that read it imminent
// (dockq::Imminent: our goto ending - a far start's approach before it is the approach's own countdown, not the
// request's); a leg recorded before the forecast: from its first shown sample
struct R0Verdict
{
    int n = 0, nums = 0;
    double worst = 0;
    bool pass = true;
};
R0Verdict JudgeR0(const LegResult& r)
{
    R0Verdict v;
    const double end = r.game ? r.endG : r.end;
    if (r.q.empty() || end < 0)
        return v;
    for (const Shown& s : r.s)
    {
        if (s.t >= r.q[0].t || s.cine || s.kind != r.s[0].kind || (r.pRows > 0 && (r.pImminent < 0 || s.t < r.pImminent)))
            continue;
        ++v.n;
        if (s.shownReplay < 0)
            continue;
        ++v.nums;
        v.worst = std::max(v.worst, std::fabs(s.shownReplay - (end - (r.game ? s.g : s.t))));
    }
    v.pass = v.worst <= 0.5;
    return v;
}

// The leg judged as tests\game\dock_sites.ps1 Judge does: the samples HUD 2 shows (no letterbox, a time shown) before the end.
// `through`: through a queue whose wait was shown (GitHub 96 step 4), no wait set aside
Verdict Judge(const LegResult& r, bool replayed, bool through = false)
{
    Verdict v;
    double t0 = -1, sum = 0;
    int nAfter = 0;
    float prev = -1;
    const double end = r.game ? r.endG : r.end;
    // a wait for the grant over 1 s in all (state 4: a queue or a busy bay, which no model knows; as dock_sites Judge):
    // judged before it, the time left counted without it
    double wait = 0, from = -1;
    for (const LegResult::Wait& w : r.waits)
    {
        wait += w.b - w.a;
        if (from < 0 && w.b - w.a > 1)
            from = w.a;
    }
    v.wait = wait > 1 && !through ? wait : 0;
    for (const Shown& s : r.s)
    {
        const float shown = replayed ? s.shownReplay : s.shown;
        const double t = r.game ? s.g : s.t;
        // the leg's own maneuver only (a lane ring's approach ends where the ride's countdown starts); through a queue
        // from its first refresh (before the server's reply 3 no model knows of a wait)
        if (s.cine || shown < 0 || t >= end || s.kind != r.s[0].kind || (v.wait > 0 && from >= 0 && s.t >= from) ||
            (through && !r.q.empty() && s.t < r.q[0].t))
            continue;
        if (t0 < 0)
            t0 = t;
        ++v.n;
        double after = 0; // the waits still ahead
        for (const LegResult::Wait& w : r.waits)
            if (v.wait > 0 && w.a >= s.t)
                after += r.game ? r.Game(w.b) - r.Game(w.a) : w.b - w.a;
        const double since = t - t0, left = end - t - after, e = shown - left;
        if (since < 2)
            v.first = std::max(v.first, std::fabs(e));
        else
        {
            if (std::fabs(e) > v.after)
                v.after = std::fabs(e), v.afterAt = since;
            sum += e, ++nAfter;
        }
        if (prev >= 0 && std::ceil(shown - 0.001f) > std::ceil(prev - 0.001f))
            ++v.rises;
        if (v.zeroEarly < 0 && shown <= 0.001f)
            v.zeroEarly = left;
        prev = shown;
    }
    v.length = t0 >= 0 ? end - t0 : 0;
    v.mean = nAfter ? sum / nAfter : 0;
    v.pass = v.n > 0 && v.first <= 1 && v.after <= 0.5 && v.rises == 0 && (v.zeroEarly < 0 || v.zeroEarly <= 0.5);
    return v;
}
} // namespace

void Test_arrival_replay()
{
    // the row format reads back what it wrote (a cell left empty = the row before's)
    {
        arrival::In a, b, back;
        a.now = 1.5, a.target = 77, a.dock = true, a.meOk = true, a.me[0] = -50503.4141f, a.dp.state = 6, a.dp.flags = 0x100;
        arrival::Bay y;
        y.index = 2, y.type = 1, y.p2[1] = 12.5f, y.radius = 4.5f;
        a.bays.push_back(y);
        b = a, b.now = 1.6, b.me[0] = -50500.25f, b.dp.state = 7;
        float raw = 0;
        CHECK(arrival::ParseRow(arrival::Row(a, nullptr, 12.25f), back, raw));
        CHECK(arrival::ParseRow(arrival::Row(b, &a, 11.5f), back, raw));
        CHECK(back.now == b.now && back.target == 77 && back.me[0] == b.me[0] && back.dp.state == 7);
        CHECK(back.dp.flags == 0x100 && back.bays.size() == 1 && back.bays[0].p2[1] == 12.5f && raw == 11.5f);
        CHECK(back.bays[0].radius == 4.5f);
        // a bay recorded before its radius (11 numbers): radius 0 (unknown)
        std::string old = arrival::Row(a, nullptr, 12.25f);
        const size_t cut = old.rfind(",4.5");
        CHECK(cut != std::string::npos);
        old.erase(cut, 4);
        CHECK(arrival::ParseRow(old, back, raw) && back.bays.size() == 1 && back.bays[0].radius == 0 && back.bays[0].p2[1] == 12.5f);
    }
    // a station's bay ends on its docking sphere (GitHub 96, 28 Nov 2026: the last place in space 9.8 m from Fort Bush's
    // mount, radius 10): state 7 at p2 of a bay p2 -> p1 192 m, p1 -> mount 73 m, radius 10: (265 - 10) / 18 + 0.63 s;
    // state 9 30 m from the mount: (30 - 10) / 18 + 0.37 s
    {
        arrival::In a;
        a.now = 5, a.target = 9, a.dock = true, a.meOk = true;
        a.modelOk = true, a.m.ok = true, a.m.mass = 100, a.m.turnRate = 1.667f;
        a.m.engine.force = 48000, a.m.engine.drag = 600, a.m.engine.mass = 100;
        a.vel[0] = -18, a.back[0] = 1;
        a.read = true, a.dp.state = 7, a.dp.flags = 0x100, a.dp.points = true, a.dp.radius = 10;
        a.dp.intercept[0] = 265, a.dp.dest[0] = 73, a.me[0] = 265; // the mount at the origin, the way -x
        a.poseOk = a.posOk = a.typeOk = true, a.rot[0] = a.rot[4] = a.rot[8] = 1, a.type = 0x100, a.targetRadius = 500;
        arrival::Memo memo;
        arrival::Parts parts;
        const float seven = arrival::Eta(a, memo, parts);
        CHECK(std::fabs(seven - (255.0f / 18 + 0.63f)) < 0.01f && parts.kind == 'b');
        a.now = 6, a.dp.state = 9, a.me[0] = 30;
        const float nine = arrival::Eta(a, memo, parts);
        CHECK(std::fabs(nine - (20.0f / 18 + 0.37f)) < 0.01f);
    }
    // a read that fails after the dock's state was read: the last read state held for a second, then nothing - never the
    // fresh goto's guess (GitHub 96: a lane dock in state 6 whose next read failed counted a goto to the ring's centre)
    {
        arrival::In a;
        a.now = 10, a.target = 5, a.dock = true, a.meOk = true, a.me[2] = -400;
        a.modelOk = true, a.m.ok = true, a.m.mass = 100, a.m.turnRate = 1.667f;
        a.m.engine.force = 48000, a.m.engine.drag = 600, a.m.engine.mass = 100;
        a.vel[2] = 10, a.back[2] = -1; // the nose on the dock point
        a.read = true, a.dp.state = 6, a.dp.flags = 0x80, a.dp.lane = true, a.dp.points = true;
        a.dp.dest[1] = 250, a.dp.facing[2] = 1, a.dp.intercept[1] = 250, a.dp.intercept[2] = -136; // the ring's start off its centre
        a.poseOk = a.posOk = a.typeOk = true, a.rot[0] = a.rot[4] = a.rot[8] = 1, a.type = 0x80, a.targetRadius = 300;
        arrival::Memo memo;
        arrival::Parts parts;
        CHECK(arrival::Eta(a, memo, parts) > 0);
        arrival::In b = a;
        b.now = 10.2, b.me[2] = -398;
        arrival::Memo readMemo = memo;
        const float withRead = arrival::Eta(b, readMemo, parts);
        b.read = false; // the same moment, the read failed
        arrival::Memo failMemo = memo;
        const float failed = arrival::Eta(b, failMemo, parts);
        CHECK(withRead > 0 && std::fabs(failed - withRead) < 0.01f && parts.assigned == 6);
        float last = 0; // no read for 1.5 s (the refreshes go on): nothing shown at the end (no guess)
        for (b.now = 10.3; b.now < 11.55; b.now += 0.1)
            last = arrival::Eta(b, failMemo, parts);
        CHECK(last < 0);
        // a fresh dock that never read its state: the goto's guess as before
        arrival::Memo fresh;
        b.now = 20;
        CHECK(arrival::Eta(b, fresh, parts) > 0 && parts.assigned == 1);
    }
    // a berth's points before the grant (state 3, the request; the grant enters 2) are not its: the bay's p2 / p1 / mount
    // (Newark 1.8 km, run n96fix: points 4 m from the origin read in state 3, the answer 548 s for a dock of ~40)
    {
        arrival::In a;
        a.now = 8.3, a.target = 9, a.dock = true, a.meOk = true, a.me[0] = -34731, a.me[2] = -26174;
        a.modelOk = true, a.m.ok = true, a.m.mass = 100, a.m.turnRate = 1.667f;
        a.m.engine.force = 48000, a.m.engine.drag = 600, a.m.engine.mass = 100;
        a.vel[0] = -70, a.vel[2] = 37, a.back[0] = 0.88f, a.back[2] = -0.47f;
        a.read = true, a.dp.state = 3, a.dp.flags = 0x100, a.dp.points = true, a.dp.radius = 1000, a.dp.cap = 1000;
        a.dp.dest[0] = -0.72f, a.dp.dest[2] = 4.37f, a.dp.intercept[2] = 0.72f, a.dp.saved[0] = 4.6f; // stale
        a.poseOk = a.posOk = true, a.rot[0] = a.rot[4] = a.rot[8] = 1, a.c[0] = a.pos[0] = -35763, a.c[2] = a.pos[2] = -25450;
        a.targetRadius = 900, a.shipRadius = 10;
        arrival::Bay y;
        y.index = 0, y.type = 1;
        const float mount[3] = {-35706, 6, -25445}, p1[3] = {-35642, 6, -25439}, p2[3] = {-35452, 6, -25423};
        memcpy(y.mount, mount, sizeof(mount)), memcpy(y.p1, p1, sizeof(p1)), memcpy(y.p2, p2, sizeof(p2));
        a.bays.push_back(y);
        arrival::Memo memo;
        arrival::Parts parts;
        const float eta = arrival::Eta(a, memo, parts);
        CHECK(eta > 20 && eta < 60);
    }
    // a jump's time left in numbers (arrival::JumpLeft, HoleFlight): a hole 1000 m out at a top speed of 79.5 m/s flies
    // (1000 - kHoleIn 150) / 79.5 = 10.69 s into the hole, the tunnel kHoleTunnel 7.25 s, the jump-in kJumpInAfterChange
    // 3.85 s after the change; a gate (12.5 s of effect times) 12.5 - 1.55 + 3.85 = 14.8 s; 0:01 held at the end
    {
        arrival::In a;
        a.read = true, a.dp.flags = 0x800, a.meOk = a.posOk = a.modelOk = true, a.pos[0] = 1000;
        a.m.engine.force = 7950, a.m.engine.drag = 100; // top() 79.5 m/s
        const float flight = arrival::HoleFlight(a);
        CHECK(std::fabs(flight - 850.0f / 79.5f) < 0.001f);
        CHECK(std::fabs(arrival::JumpLeft(12.5f, 0, -1, flight) - (flight + 7.25f + 3.85f)) < 0.001f);
        CHECK(std::fabs(arrival::JumpLeft(12.5f, 5, -1, flight) - (flight + 7.25f + 3.85f - 5)) < 0.001f);
        CHECK(std::fabs(arrival::JumpLeft(12.5f, 20, 1, flight) - 2.85f) < 0.001f); // after the change: re-anchored
        CHECK(arrival::JumpLeft(12.5f, 30, 3.8f, flight) == 0.5f);                    // the hold
        CHECK(std::fabs(arrival::JumpLeft(12.5f, 0, -1) - 14.8f) < 0.001f);          // a gate
        a.dp.flags = 0x40; // a gate's dock: no flight
        CHECK(arrival::HoleFlight(a) == -1);
        a.dp.flags = 0x800, a.modelOk = false; // no engine read: no flight (the gates' rule)
        CHECK(arrival::HoleFlight(a) == -1);
    }
    // FLV_ETA_DIR=<folder>: replay that folder's legs instead (a run's recordings kept under scratch, dock_sites -RecDir)
    char other[MAX_PATH] = {};
    const bool otherDir = GetEnvironmentVariableA("FLV_ETA_DIR", other, sizeof(other)) > 0;
    const std::string dir = otherDir ? std::string(other) : g_test.fixtures + "\\eta";
    std::vector<std::string> files;
    WIN32_FIND_DATAA d;
    HANDLE h = FindFirstFileA((dir + "\\*.tsv").c_str(), &d);
    if (h != INVALID_HANDLE_VALUE)
    {
        do
            files.push_back(d.cFileName);
        while (FindNextFileA(h, &d));
        FindClose(h);
    }
    std::sort(files.begin(), files.end());
    if (files.empty())
    {
        printf("arrival_replay: no recorded legs in %s\n", dir.c_str());
        return;
    }
    // FLV_ETA_DUMP=<leg>: that leg's every shown sample (the tuning's view); FLV_ETA_HELDOUT=1: the held-out legs judged
    // too (once, after the tuning: audit 153_)
    char dump[64] = {}, held[8] = {};
    GetEnvironmentVariableA("FLV_ETA_DUMP", dump, sizeof(dump));
    const bool showHeld = GetEnvironmentVariableA("FLV_ETA_HELDOUT", held, sizeof(held)) > 0 && held[0] == '1';
    printf("\n=== dock / goto countdown replayed (tests\\unit\\fixtures\\eta): unrounded shown - real, s. d_raw: the model now -\n"
           "    the recorded one; d_shw: the countdown on the recorded answers - the drawn value (faithful: 0)\n");
    for (int set = 0; set < 2; ++set)
    {
        if (set == 1 && !showHeld)
        {
            printf("=== HELD-OUT legs (%d) not judged: FLV_ETA_HELDOUT=1 (never tune on them)\n",
                   static_cast<int>(sizeof(kHeldOut) / sizeof(kHeldOut[0])));
            break;
        }
        printf("--- %s\n%-22s %c %6s %5s | %5s %5s | %6s %6s %5s %6s %5s %6s | %s\n", set ? "HELD-OUT" : "TUNING", "leg", 'k',
               "length", "rows", "d_raw", "d_shw", "first2", "after", "at", "mean", "rises", "0:00", "bar");
        int pass = 0, judged = 0;
        for (const std::string& f : files)
        {
            const std::string leg = f.substr(0, f.size() - 4);
            if (HeldOut(leg) != (set == 1))
                continue;
            const LegResult r = Replay(dir + "\\" + f, leg);
            // faithful: HUD 2's countdown on the game's own answers gives the drawn value back
            CHECK(r.shownDiff <= 0.1f);
            // state 6 of a lane ring / gate counts the face left past pi/8 (GitHub 96, 28 Nov 2026: the nose's angle read
            // 0 under a 1 m floor, so a state 6 begun 109 deg off counted no face and read ~1 s short at ringmid)
            if (r.face6 >= 0)
                CHECK(std::fabs(r.face6 - std::max(0.0f, r.nose6 - 0.3927f)) < 0.01f);
            if (leg == dump)
                for (const Shown& s : r.s)
                    printf("  t %7.3f k%d c%d left %6.2f shown %6.2f raw %6.2f rec %6.2f | %c s%d cr%d turn %5.2f run %5.2f "
                           "seq %5.2f rest %7.1f face %4.2f cf %7.1f cl %6.1f d %7.1f\n",
                           s.t, s.kind, s.cine ? 1 : 0, r.end - s.t, s.shownReplay, s.rawReplay, s.raw, s.parts.kind,
                           s.parts.assigned, s.parts.cruise, s.parts.turn, s.parts.run, s.parts.seq, s.parts.rest,
                           s.parts.shortBy, s.parts.cruiseOff, s.parts.closing, s.parts.d);
            if (leg == dump) // (the queue's refreshes: the first holder's kind and reads as replayed)
                for (const LegResult::QRow& q : r.q)
                    printf("  q t %7.3f left %6.2f shown %6.2f est %6.2f rec %6.2f | %c top %5.3f over %5.3f "
                           "along %6.3f aim %6.3f band %6.2f path %7.1f\n",
                           q.t, r.grant - q.t, q.shown, q.waitReplay, q.wait, q.how, q.topShare, q.overTop, q.along, q.aim,
                           q.band, q.path);
            if (r.end < 0)
            {
                printf("%-22s no real end recorded\n", r.name.c_str());
                continue;
            }
            const Verdict v = Judge(r, true);
            ++judged, pass += v.pass ? 1 : 0;
            char zero[16] = "never";
            if (v.zeroEarly >= 0)
                sprintf_s(zero, "%.2f", v.zeroEarly);
            // faithful: the ride's and the jump's recomputed answers are the recorded ones
            if (!(r.rideDiff <= 0.001f && r.jumpDiff <= 0.001f && r.flightDiff <= 0.01f))
                printf("%s: not faithful: ride %.4f jump %.4f flight %.4f\n", r.name.c_str(), r.rideDiff, r.jumpDiff, r.flightDiff);
            CHECK(r.rideDiff <= 0.001f && r.jumpDiff <= 0.001f && r.flightDiff <= 0.01f);
            // a hole's jump counts its flight into the hole (GitHub 96: the gates' rule read it 6 s short); a gate's none
            if (!r.j.empty())
                CHECK((r.kind == 'h') == (r.flight >= 0));
            const bool recordedOnly = r.kind == '4' && !r.rideRows;
            char waited[48] = "";
            if (v.wait > 0)
                sprintf_s(waited, " (before a wait of %.1f s)", v.wait);
            printf("%-22s %c %6.1f %5d | %5.2f %5.3f | %6.2f %6.2f %5.1f %+6.2f %5d %6s | %s%s%s%s\n", r.name.c_str(), r.kind,
                   v.length, r.kind == '4' ? r.rideRows : r.frames, r.kind == '4' ? r.rideDiff : r.rawDiff, r.shownDiff,
                   v.first, v.after, v.afterAt, v.mean, v.rises, zero, v.pass ? "PASS" : "FAIL", r.game ? " (game clock)" : "",
                   waited, recordedOnly ? " (recorded values)" : "");
            if (!r.q.empty())
            {
                // faithful: the holders' releases and the wait replayed are the recorded ones
                if (!(r.holderDiff <= 0.01f && r.waitDiff <= 0.01f))
                    printf("%s: queue not faithful: holder %.4f wait %.4f\n", r.name.c_str(), r.holderDiff, r.waitDiff);
                CHECK(r.holderDiff <= 0.01f && r.waitDiff <= 0.01f);
                const WaitVerdict wv = JudgeWait(r);
                if (wv.known > 0) // (none shown: the words throughout, nothing to judge)
                    ++judged, pass += wv.pass ? 1 : 0;
                printf("%-22s q %6.1f %5d | %5.3f %5s | %6.2f %6.2f %5s %6.2f %5d %6s | %s (wait to the grant; %d of %d "
                       "refreshes shown%s; every shown number %s, %d gone again)\n",
                       (r.name + ":wait").c_str(), wv.firstAt, wv.n, r.waitDiff, "", wv.first, wv.last2, "", wv.worst, 0, "",
                       wv.known == 0 ? "QUEUED" : wv.pass ? "PASS" : "FAIL", wv.known, wv.n,
                       wv.game ? ", game clock" : "", wv.every ? "in" : "OUT", wv.flips);
                if (r.oldRows > 0)
                    printf("%-22s q   %d holder rows recorded before the last phase's cells (the straight line's): "
                           "their release and wait not compared\n",
                           (r.name + ":old").c_str(), r.oldRows);
                // R0 (the R&D mark of 29 Nov 2026): between our request and the queue's answer no number unless within
                // 0.5 s of the real end; the forecast's imminence replayed as recorded
                const R24Verdict r24 = JudgeR24(r);
                printf("%-22s q   R2 %d of %d refreshes from state 8 shown (%.0f %%), %.1f s QUEUED before the first; R4 %s\n",
                       (r.name + ":r24").c_str(), r24.shown8, r24.n8, r24.n8 ? 100.0 * r24.shown8 / r24.n8 : 0.0,
                       r24.queuedBefore, r24.disturbed ? "disturbed" : "no disturbance after a number");
                if (r24.disturbed)
                    printf("%-22s q   R4 hidden %.2f s after the trigger, shown again %s; worst number %.2f s before it, "
                           "%.2f s from it on\n",
                           (r.name + ":r4").c_str(), r24.latency, r24.again ? "yes" : "no", r24.preWorst, r24.postWorst);
                const R0Verdict r0 = JudgeR0(r);
                CHECK(r.pMismatch == 0);
                printf("%-22s q   R0 before the answer: %d refreshes, %d with a number, worst %.2f s off: %s%s\n",
                       (r.name + ":r0").c_str(), r0.n, r0.nums, r0.worst, r0.pass ? "PASS" : "FAIL",
                       r.pRows == 0 ? " (recorded before the forecast: no `p` rows)" : "");
                // Fix A / B (30 Nov 2026): a holder's behaviour on every refresh; no number on a refresh whose holder
                // quit (switch / restart / destroyed: dockq::QuitKind), the replayed quit the recorded one
                if (r.modeRows > 0)
                {
                    printf("%-22s q   behaviour cells on %d holder rows (index 4 on %d, read through a Flee on %d); quit rows "
                           "switch %d restart %d destroyed %d, first %s; numbers on a quit refresh %d, after it %d; "
                           "replayed quit = recorded: %s\n",
                           (r.name + ":quit").c_str(), r.modeRows, r.flee4, r.viaFlee, r.quits[0], r.quits[1], r.quits[2],
                           r.quitFirst < 0 ? "none"
                                           : (std::to_string(r.grant - r.quitFirst).substr(0, 5) + " s before the grant").c_str(),
                           r.shownOnQuit, r.shownAfterQuit, r.quitDiff == 0 ? "yes" : "NO");
                    CHECK(r.quitDiff == 0 && r.shownOnQuit == 0);
                }
                // no number off by more than the bar on any recorded queue leg (P4), but the recorded miss (queue_bump:
                // a push nothing in the holder's reads foretold, its own CHECKs below)
                if (!otherDir && leg.rfind("queue_bump", 0) != 0)
                    CHECK(wv.every);
                Verdict t;
                if (r.known > 0)
                {
                    t = Judge(r, true, true);
                    ++judged, pass += t.pass ? 1 : 0;
                    printf("%-22s %c %6.1f %5d | %5s %5s | %6.2f %6.2f %5.1f %+6.2f %5d %6s | %s (through the queue)\n",
                           (r.name + ":queue").c_str(), r.kind, t.length, t.n, "", "", t.first, t.after, t.afterAt, t.mean,
                           t.rises, "", t.pass ? "PASS" : "FAIL");
                }
                if (r.hidden > 0) // the estimates not shown (a kind not yet proven), judged for the record only
                {
                    const WaitVerdict ev = JudgeWait(r, true);
                    printf("%-22s q %6.1f %5d | %5s %5s | %6.2f %6.2f %5s %6.2f %5d %6s | %s (estimates, %d not shown: "
                           "not judged)\n",
                           (r.name + ":est").c_str(), ev.firstAt, ev.n, "", "", ev.first, ev.last2, "", ev.worst, 0, "",
                           ev.pass ? "in" : "out", r.hidden);
                }
                // the recorded queue legs (dock_queue run q3, 29 Nov 2026): a lone holder at the gate shows its wait on
                // every queued refresh, within the bar (1.0 s at the first answer, 0.5 s over the last 2 s) and the
                // countdown through the queue within its own; a convoy never shows a number
                // (the force law needs a second read of the holder's speed: its first refresh shows nothing, 'w')
                if (leg.rfind("queue_lone", 0) == 0)
                {
                    CHECK(wv.n > 0 && wv.known >= wv.n - 1 && wv.pass && wv.flips == 0);
                    CHECK(r.known > 0 && t.pass && t.rises == 0);
                }
                // a lone holder on a curved spline (run q7b queue_7, holder 479: 1000 m of path against 676 m of line):
                // the recorded straight line read over 3 s short at its first refresh; along the spline at its speed
                // within 0.5 s from its first refresh on, every refresh shown, not gone again; the countdown through
                // the queue within the dock_queue runs' mark (P2: 1.5 s at its first second, no rise)
                if (leg.rfind("queue_curve", 0) == 0)
                {
                    CHECK(!r.q.empty() && r.grant > r.q[0].t && r.q[0].wait >= 0);
                    if (!r.q.empty())
                        CHECK(r.grant - r.q[0].t - r.q[0].wait > 3);
                    CHECK(wv.n > 0 && wv.known >= wv.n - 1 && wv.pass && wv.every && wv.flips == 0 && wv.first <= 0.5);
                    CHECK(r.known > 0 && t.first <= 1.5 && t.rises == 0);
                }
                // the recorded miss (run q7 queue_5, holder 375): its straight spline at top speed for 7 s, every
                // read as the clean legs' (off its spline <= 4.4 m, its way within 0.9998 of it, the hpmount 60 m
                // ahead), shown 2.35 s short; then a push (one refresh 102.5 m/s of 80), the spline rebuilt every
                // other refresh, 49 m/s, 12.5 m/s at state 8 -> 9: nothing before it foretold the 2.6 s it lost.
                // Kept as it is: the first shown number over 2 s off, numbers OUT, right over the last 2 s
                if (leg.rfind("queue_bump", 0) == 0)
                {
                    float pushed = 0;
                    for (const LegResult::QRow& q : r.q)
                        pushed = std::max(pushed, q.overTop);
                    CHECK(pushed > 1.2f);
                    CHECK(wv.known > 0 && wv.first > 2 && !wv.every && wv.last2 <= 0.5);
                    // R4 (round 1): the disturbance caught - the number hidden within 0.3 s of its trigger (the
                    // spline's rebuild / the speed over the top), every number from there on within 1.0 s; the numbers
                    // before it stay over 2 s short (no read before the push foretold it: R4's "no shown number ever
                    // more than 1.0 s off" NOT met on this leg)
                    CHECK(r24.disturbed && r24.latency >= 0 && r24.latency <= 0.3 && r24.postWorst <= 1.0);
                    CHECK(r24.preWorst > 2);
                }
                if (leg.rfind("queue_convoy", 0) == 0)
                    CHECK(r.known == 0 && wv.n > 0);
                // R0 round 2 (run j1b queue_5, ge_armored 831, the round-1 judge's flash: state 4 and our waiting
                // entry read 5 ms before the answer reached HUD 2, our own leg's 0:09 drawn): the words on that
                // refresh (dockq::Foretell), no number from our request to the answer; the lone leg's wait as before
                if (leg.rfind("queue_flash", 0) == 0)
                {
                    CHECK(r.pOurs == 1 && r.pMismatch == 0);
                    CHECK(r0.n > 0 && r0.nums == 0 && r0.pass);
                    CHECK(wv.n > 0 && wv.known >= wv.n - 1 && wv.pass && wv.flips == 0 && wv.worst <= 0.2);
                }
                // R1 / R2 round 2 (run j1b queue_6, ge_transport 1382: queued in its state 6 at 10 m/s, its state 8
                // entered 45 deg off its spline, turning onto it at ~15 deg/s of its 16; the spline curving into the
                // dock point, rebuilt on every other refresh while it could not follow; the round-1 rule 0.53 s short
                // on its shown rows, 30 % shown): by the game's own throttle (dockq::LastPhase) every shown number
                // within R1's 0.5 s, none long by more than 0.25 s
                if (leg.rfind("queue_bank", 0) == 0)
                {
                    CHECK(wv.n > 0 && wv.known > 0 && wv.worst <= 0.5);
                    double longest = 0;
                    for (const LegResult::QRow& q : r.q)
                        if (q.shown >= 0 && q.t < r.grant)
                            longest = std::max(longest, q.shown - (r.grantG >= 0 && q.g >= 0 ? r.grantG - q.g : r.grant - q.t));
                    CHECK(longest <= 0.25);
                }
                // a lone holder gathering speed on its last line (run q5's 202 after its own fresh dock, 7.3 m/s of 80
                // at our first refresh: 41.0 s by the held speed with 4.0 s to go): until round 2 hidden there (dockq
                // kBand); by the game's own throttle and the force law (dockq::LastPhase) its number from its first
                // refresh, the 7.3 m/s one too, within R1's 0.5 s every refresh (hidden only by the disturbance hold:
                // its spline rebuilt in state 8, dockq kHoldOnRebuild)
                if (leg.rfind("queue_accel", 0) == 0)
                {
                    CHECK(!r.q.empty() && r.q[0].shown >= 0 && r.q[0].topShare >= 0 && r.q[0].topShare < 0.2f);
                    CHECK(wv.n > 0 && wv.known > 0 && wv.pass && wv.every && wv.worst <= 0.5);
                    CHECK(wv.known == wv.n || (r24.disturbed && wv.flips <= 1));
                }
                // a formation's follower left alone at top speed, turning onto its last line (run q6 queue_4, holder
                // 259: the cosine to the mount 0.24-0.43 while the straight line read up to 8.95 s off): along its
                // spline the number within the bar on those rows too; it slowed in its spline's rebuilds after (67-76
                // m/s), the number hidden there and shown again (recorded: 1 flip, a P4 fail were it shown live); with
                // its entry remembered as seen in a formation (dockq::FormationMemory: 259 shared the gate with 256-258
                // before we asked, the recording made before the memory) nothing at all - as it runs live
                if (leg.rfind("queue_turn", 0) == 0)
                {
                    int turning = 0;
                    for (const LegResult::QRow& q : r.q)
                        turning += q.shown >= 0 && q.aim > -2 && q.aim < 0.5f ? 1 : 0;
                    CHECK(turning >= 10 && wv.known > 0 && wv.known < wv.n && wv.every && wv.flips == 1);
                    const LegResult m = Replay(dir + "\\" + f, leg, 259);
                    CHECK(!m.q.empty() && m.known == 0 && m.hidden == 0);
                    printf("%-22s q   with its entry remembered in a formation: %d of %d refreshes shown\n",
                           (r.name + ":memory").c_str(), m.known, static_cast<int>(m.q.size()));
                }
                // Fix A (30 Nov 2026; run j3d queue_2, verbatim: holder 663 fled to the gate - its Dock switched to a
                // Flee 2 s before our request, its entry cancelled and asked again - Flee +0x2C 1 / +0x34 2 / +0x38 0,
                // its DockBehavior's state 6 -> 8 -> 9 read through it, released at the sphere): read on every
                // refresh, numbers from its state 8 on within R1's 0.5 s (hidden while its spline was rebuilt)
                if (leg.rfind("queue_flee", 0) == 0)
                {
                    CHECK(r.modeRows == wv.n && r.flee4 == r.modeRows && r.viaFlee == r.modeRows);
                    CHECK(wv.n > 0 && wv.known > wv.n / 2 && wv.every && wv.worst <= 0.5 && wv.last2 <= 0.2);
                    CHECK(wv.flips == 0 || r24.disturbed);
                    CHECK(r.quits[0] + r.quits[1] + r.quits[2] == 0);
                }
                // Fix B (SYNTHETIC: run j3b queue_4's lone release, holder 1059, its last 3 queued refreshes (0.31 s
                // before the grant) rewritten as a switch away from its dock - behaviour 4 not read as a dock, the
                // answer Released gives a quit; no quit was caught live): numbers before it, none on or after it,
                // the replayed quit the recorded one
                if (leg.rfind("queue_quit", 0) == 0)
                {
                    CHECK(r.quits[0] == 3 && r.quits[1] == 0 && r.quits[2] == 0 && r.quitDiff == 0);
                    CHECK(r.shownOnQuit == 0 && r.shownAfterQuit == 0 && r.quitFirst > 0 && r.grant > r.quitFirst);
                    CHECK(wv.known > 0 && wv.every && wv.known == wv.n - 3);
                }
            }
            if (!r.j.empty())
            {
                const Verdict w = JudgeJump(r);
                ++judged, pass += w.pass ? 1 : 0;
                printf("%-22s j %6.1f %5d | %5.3f %5s | %6.2f %6.2f %5.1f %+6.2f %5d %6s | %s%s\n", (r.name + ":jump").c_str(),
                       w.length, static_cast<int>(r.j.size()), r.jumpDiff, "", w.first, w.after, w.afterAt, w.mean, w.rises,
                       "", w.pass ? "PASS" : "FAIL",
                       r.jumpClock == 'g' ? " (game clock)" : r.jumpClock == 'l' ? " (game clock, linear J..E)" : "");
            }
        }
        printf("=== %s: %d of %d legs within the bar\n", set ? "HELD-OUT" : "TUNING", pass, judged);
    }
}
