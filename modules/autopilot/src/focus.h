// The autopilot's focus: ONE record of what it is after and why, and ONE pure rule that decides it (the maintainer, 12 Dec
// 2026: "Do we have a way to order the autopilot to focus its efforts on a specific target? This feels like something we
// shouldn't handle in a patchwork type way"; his answers of 18:30: an order ends "When the target dies", "Turrets may
// defend", as gunner it shoots "My selection"; what a gun that cannot bear on it shoots: gunshare.h). Facts in, verdict out - no game call, no statics - so tests\unit\focus_test.cpp runs the same
// code as the game. The impure adapter (the facts from the live game, the order's storage, the ORDER / CLEAR verb, the
// apply) is autopilot_focus.cpp; the fight reads the verdict in UpdateCombat (autopilot_combat.cpp) and the escort's
// rejoin (autopilot_frame.cpp). Compiled into the autopilot's logic and, plain, into build\test\fltest.exe; no system
// headers here (core\pre.h / common.h have them).
//
// It replaces (12 Dec 2026): `State::Combat::chosen` (a start with a target, kept until it died - now Record::ends ==
// Ends::Death with its source); the keep-or-switch block of UpdateCombat (the five keep rules are now Facts' stickiness
// of the ranking's rung); the escort's own pick on its rejoin; the unconditional write of the autopilot's target into the
// game's selection (now Verdict::select, through one write path that knows who wrote last: a hostile the player picks
// during a fight is adopted as the player's order - Adopts; any other pick is taken back while the fight has a target).
#pragma once
#include "common.h"
#include "game/apmode.h"

namespace focus
{
// Who set the focus. The order of the rungs is the order of Decide below.
enum class Source : u8
{
    None,      // nothing to fight
    Order,     // the player's order: the ORDER verb on every device, the goal panel's ATTACK, a start on a hostile
               // target (the autopilot key / bar button / View hold), `ap focus <id>`, `ap start combat <id>`, and a
               // hostile the player picks while the autopilot fights (Adopts)
    Objective, // the objective mode's start onto its target
    Start,     // the autopilot's own start onto a target (the big ship's coast in cruise)
    Own,       // its own ranking (PickTarget's best, kept by the stickiness rules)
    COUNT
};
// When the focus ends: at the target's death (held: the old `chosen`), or whenever the ranking moves on.
enum class Ends : u8
{
    Ranking,
    Death,
    COUNT
};

inline const char* SourceName(Source s)
{
    static const char* const k[] = {"none", "order", "objective", "start", "own"};
    return static_cast<unsigned>(s) < static_cast<unsigned>(Source::COUNT) ? k[static_cast<unsigned>(s)] : "?";
}

// The one record: the target, who set it, when it ends.
struct Record
{
    u32 target = 0;
    Source source = Source::None;
    Ends ends = Ends::Ranking;
    // Held until it dies (was `combat.chosen && g.target`): the fight's chase limit spares it, `disable_at` ends the fight on
    // it, a player's ship held so counts as a foe (autopilot_target.cpp).
    bool Held() const { return target != 0 && ends == Ends::Death; }
};
inline bool operator==(const Record& a, const Record& b)
{
    return a.target == b.target && a.source == b.source && a.ends == b.ends;
}
inline bool operator!=(const Record& a, const Record& b) { return !(a == b); }

// The player's standing order. Kept apart from the autopilot's run state (Start resets that: a restart by the objective
// mode or the coast keeps the order); ends at its target's death, on CLEAR, on any stop but a restart, on a new game.
struct Order
{
    u32 target = 0;
};

// What an order on an object does: what fits it (OW 17 Dec 2026 03:20 "Whatever fits the target"). The one rule of the plain start, of the
// ORDER verb on every device and of the word their hints show.
enum class Fit : u8
{
    None,   // nothing it may do with it
    Attack, // a hostile
    Escort, // any other ship
    Travel, // a base, a gate or a jump hole: the fastest way there, the dock or the jump at its end
    Dock,   // a lane ring, or a dock no trip leads to: the game's own dock
    Fly     // anything else
};
struct Thing
{
    bool there = false, hostile = false, ship = false;
    bool dock = false, gate = false, ring = false; // it takes a dock request; a jump gate or hole; a trade lane's ring
};
// What may stand in its way: whose the ship is ("What it does"), a mission that holds it, the server's word.
struct Limits
{
    bool steers = true;               // the ship is the autopilot's
    bool held = false, fights = false; // the mission holds the ship; a fight, an escort or the gunner runs already: it takes an order without a start
    bool mayFly = true, mayFight = true; // the server's
};
// Why it may not: every refusal of the autopilot's is one of these (its words: autopilot.cpp RefusalText).
enum class Why : u8
{
    No, // (nothing in the way)
    Nothing,
    Role,
    Mission,
    Server
};
struct Answer
{
    Fit does = Fit::None;
    Why why = Why::No; // of a None
};
// The one refusal rule, of a start (autopilot.cpp Start) and of an order (FitOf): what it takes, the ship and a fight of its own. Nothing that
// flies goes while the ship is the player's, and the gunner never while it is not; a mission holds the ship, not the guns.
constexpr Why Refuses(bool ship, bool fight, const Limits& may)
{
    if (ship != may.steers)
        return Why::Role;
    if (ship && may.held)
        return Why::Mission;
    return (fight ? may.mayFight : may.mayFly) ? Why::No : Why::Server;
}
constexpr Answer FitOf(const Thing& t, Limits may)
{
    if (!t.there)
        return {Fit::None, Why::Nothing};
    may.held = may.held && !(t.hostile && may.fights);
    if (const Why why = Refuses(!t.hostile || may.steers, t.hostile, may); why != Why::No) // (a hostile: the fight's, or the gunner's)
        return {Fit::None, why};
    return {t.hostile ? Fit::Attack : t.ship ? Fit::Escort : t.ring ? Fit::Dock : t.dock || t.gate ? Fit::Travel : Fit::Fly, Why::No};
}
constexpr apmode::OrderHint HintOf(Fit f)
{
    switch (f)
    {
    case Fit::None: return {};
    case Fit::Attack: return {L"ATTACK", apmode::Mode::Combat};
    case Fit::Escort: return {L"ESCORT", apmode::Mode::Escort};
    case Fit::Travel:
    case Fit::Dock: return {L"DOCK", apmode::Mode::Dock};
    case Fit::Fly: return {L"FLY THERE", apmode::Mode::Goto};
    }
    return {};
}

// The one ORDER / CLEAR verb of every device (Ctrl + the autopilot key, Ctrl-click on its button, the pad's LB held + right stick click and
// its picker's X): `id` the object it names (the selection, the picker's row; 0 none). It takes back what it names, or with nothing named
// whatever stands: the ordered fight (`fight` its target, 0 none), else the run (`run` what it is for, read from the run itself, so that a
// plain start, an order and a restart are one; 0 none). Else it orders `id`.
enum class Press : u8
{
    Order,
    ClearFight,
    ClearRun
};
constexpr Press PressOf(u32 fight, u32 run, u32 id)
{
    if (fight && (!id || id == fight))
        return Press::ClearFight;
    return run && (!id || id == run) ? Press::ClearRun : Press::Order;
}

// A pick the player makes while the autopilot fights is the player's order onto it (the lead's policy of 12 Dec 2026 on
// his answers of 18:30; all settings): the player wrote the selection last (`playerPick`), it names a hostile, and it is
// not the order already. The adapter then calls the ORDER verb. A pick that is not hostile never becomes an order (the
// lead, 12 Dec 2026): the fight takes the selection back at once (Verdict::select).
inline bool Adopts(bool fighting, bool playerPick, u32 selection, bool hostile, u32 order)
{
    return fighting && playerPick && selection != 0 && hostile && selection != order;
}

// The fight is over (autopilot_combat.cpp: an assessment after the enemy was lost finds nothing to fight in reach, nobody
// attacking, nothing hidden nearby) - never while an order waits at its target's mission floor: the order ends only when
// its target dies (OW 2131, 12 Dec 18:30), so the run does not stop and forget it; the ship holds near the target
// until the floor lifts.
inline bool FightOver(bool assessedQuiet, u32 best, int attackers, int hiddenNear, bool orderPaused)
{
    return assessedQuiet && best == 0 && attackers == 0 && hiddenNear == 0 && !orderPaused;
}

struct Facts
{
    bool gunner = false; // it works the guns alone: the order is all it has, and the game's selection stays the player's
    // --- the player's order and its target now
    Order order;
    bool orderAlive = false;     // the ordered object is in the system with hull left
    bool orderForbidden = false; // the mission's constraint: a friendly the mission points at (autopilot.md 8.2)
    bool orderSuspended = false; // given up while the mission's script keeps it invulnerable (the no-progress rule's 20 s)
    bool orderAtFloor = false;   // the ordered ship is held at its mission floor now (space::AtInvincibleFloor): the order pauses
    // --- the ranking (its 0.5 s poll: Reassess, PickTarget)
    bool poll = false; // the ranking is consulted now (else the record stands, as between two polls before)
    u32 pick = 0;      // the ranking's best (0: nothing)
    // --- the ranking's stickiness: the old keep rules, each true when it keeps the current target now
    bool holdBig = false;    // a big target worked from its blind spot (M10 22 Oct 2026)
    bool dwell = false;      // `target_dwell` seconds not yet over (M09 22 Oct 2026)
    bool holdStatic = false; // a static target being held, the hull above 35 % (speedrun #1)
    bool finish = false;     // `finish_target`: a live hostile ship within 1 km, the hull above 35 %
    bool onlyOne = false;    // `engage` 0 and a kill made: nothing new is picked
    bool fleeing = false;    // the flee tactic: the target is not changed while leaving
};

struct Verdict
{
    Record rec;
    bool orderEnds = false; // the order is over (its target died or the mission forbids it): the adapter forgets it
    bool orderPaused = false; // the order stands but waits: its target is at its mission floor (the ranking fights meanwhile)
    bool select = false;    // write rec.target into the game's selection (the selection is the weapons' target:
                            // docs\game\combat.md "what a selection sets"): the fight's target. A pick the player made
                            // is the order by now (Adopts) or not hostile: taken back, as the guns aim at the selection
                            // alone until each gun has a point of its own (docs\design\autopilot.md 8.5: "Turrets may
                            // defend"; meanwhile guns that cannot reach the order shoot nothing new)
    const char* reason = ""; // one line for the log and the HUD ("your order", "own choice", "kept: dwell"...)
};

// The rungs, first that applies: (1) the mission's constraints void an order on a friendly it points at, (2) the player's
// order, (3) a start's held target (the objective's, its own), (4) its own ranking, the old keep rules as its stickiness.
inline Verdict Decide(const Record& prev, const Facts& f)
{
    Verdict v;
    // (1) + (2) the order
    if (f.order.target)
    {
        if (!f.orderAlive || f.orderForbidden)
        {
            v.orderEnds = true; // (dead: "when the target dies"; forbidden: never a mission's friendly)
        }
        else if (f.orderAtFloor)
        {
            // Paused, not ended and not the 20 s ignore (OW 2131, 18 Dec 2026: "Pause the order"; OW 12 Dec 18:30: it ends
            // when the target dies): the mission holds the target at its hull floor, so the ranking fights others; the
            // order is back the frame the floor lifts (docs\design\autopilot.md)
            v.orderPaused = true;
            v.reason = "order paused: at its floor";
        }
        else if (!f.orderSuspended)
        {
            v.rec.target = f.order.target, v.rec.source = Source::Order, v.rec.ends = Ends::Death;
            // (the order is the player's own selection - the verb writes it once; put back after the autopilot's own
            // writes - a loot, the escort's leader -, into an emptied one and over a pick that is not hostile)
            v.select = !f.gunner;
            v.reason = "your order";
            return v;
        }
    }
    if (f.gunner)
        return v;
    // the record as it stands, minus an order that no longer rules it (ended, suspended or cleared: the target is kept
    // as the ranking's own until the ranking moves on)
    Record cur = prev;
    if (cur.target == f.order.target && (v.orderEnds || (v.orderPaused && cur.source == Source::Order)))
        cur = Record(); // (an order the mission forbids, or holds at its floor, is not kept by the ranking's stickiness either;
                        // a floor ship the ranking itself picked, a mark the objective names, is its own and stays)
    if (cur.source == Source::Order)
        cur.source = Source::Own, cur.ends = Ends::Ranking;
    // (3) a start's held target: kept until it dies
    if (cur.Held())
    {
        v.rec = cur;
        v.select = true;
        v.reason = cur.source == Source::Objective ? "the objective's target" : "its start target";
        return v;
    }
    // (4) the ranking, only at its poll; a switch only when no keep rule holds the current one
    v.rec = cur;
    v.reason = cur.target ? "own choice" : "";
    if (f.poll)
    {
        const char* keep = f.holdBig      ? "kept: big-ship hold"
                           : f.dwell      ? "kept: dwell"
                           : f.holdStatic ? "kept: static hold"
                           : f.finish     ? "kept: finish"
                           : f.onlyOne    ? "kept: engage 0"
                           : f.fleeing    ? "kept: fleeing"
                                          : nullptr;
        if (!keep && f.pick && f.pick != cur.target)
        {
            // A held start whose target was given up (the no-progress rule zeroes the target, the hold stays) passes its
            // hold to the next pick - today's behaviour of `chosen`, kept for parity (12 Dec 2026; not judged good or bad).
            const bool passHold = cur.target == 0 && cur.ends == Ends::Death;
            v.rec.target = f.pick;
            v.rec.source = passHold ? cur.source : Source::Own;
            v.rec.ends = passHold ? Ends::Death : Ends::Ranking;
            v.reason = passHold ? "its start target (the next pick)" : "own choice";
        }
        else if (keep && cur.target)
            v.reason = keep;
    }
    if (v.orderPaused)
        v.reason = "order paused: at its floor"; // (the focus line and the HUD say why the order is not the target)
    v.select = v.rec.target != 0; // (no target, a lull: the selection is left as it is)
    return v;
}
} // namespace focus
