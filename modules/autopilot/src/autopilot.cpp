// Advanced Autopilot - core: modes, settings and personality, the state, start / stop. Shared state and declarations in
// autopilot_impl.h, the module API in autopilot.h.
#include "autopilot_impl.h"
#include "autopilot_ashride.h"
#include "dock_skip.h"
#include "situation_exec.h"
#include "ui/hud_door.h"
#include "ui/uiopt.h"
#include "ui/views.h"

namespace autopilot
{
const char* ModeName(Mode m)
{
    switch (m)
    {
    case Mode::Off: return "off";
    case Mode::Goto: return "goto";
    case Mode::Dock: return "dock";
    case Mode::Follow: return "follow";
    case Mode::Formation: return "formation";
    case Mode::Face: return "face";
    case Mode::Escort: return "escort";
    case Mode::Combat: return "combat";
    case Mode::Travel: return "travel";
    case Mode::Hold: return "hold";
    case Mode::Shoot: return "shoot";
    case Mode::Gunner: return "gunner";
    }
    return "?";
}

Mode ModeFromName(const std::string& s)
{
    for (Mode m : {Mode::Off, Mode::Goto, Mode::Dock, Mode::Follow, Mode::Formation, Mode::Face, Mode::Escort,
                   Mode::Combat, Mode::Travel, Mode::Hold, Mode::Shoot, Mode::Gunner})
        if (_stricmp(s.c_str(), ModeName(m)) == 0)
            return m;
    return Mode::Off;
}

const char* ActionName(Action a)
{
    switch (a)
    {
    case Action::None: return "-";
    case Action::Leash: return "leash";
    case Action::Airlock: return "airlock";
    case Action::Jump: return "jump";
    case Action::ToMarks: return "to-marks";
    case Action::ScriptKill: return "script-kill";
    case Action::Dock: return "dock";
    case Action::ScriptGoal: return "script-goal";
    case Action::PreStage: return "pre-stage";
    case Action::PreAggro: return "pre-aggro";
    case Action::Survive: return "survive";
    case Action::Escort: return "escort";
    case Action::Fight: return "fight";
    case Action::Formation: return "formation";
    case Action::Follow: return "follow";
    case Action::LaneWait: return "lane-wait";
    case Action::Lane: return "lane";
    case Action::SurviveHold: return "survive-hold";
    case Action::SurviveStay: return "survive-stay";
    case Action::MissionForm: return "mission-form";
    case Action::Pass: return "pass";
    case Action::Rest: return "rest";
    case Action::Route: return "route";
    case Action::Arrive: return "arrive";
    case Action::Via: return "via";
    case Action::Navmarker: return "navmarker";
    case Action::DockWait: return "dock-wait";
    case Action::LeadStall: return "lead-stall";
    }
    return "?";
}

const char* StopText(StopReason r)
{
    switch (r)
    {
    case StopReason::None: return "";
    case StopReason::Restart: return "restart";
    case StopReason::Command: return "command";
    case StopReason::PlayerInput: return "player input";
    case StopReason::Pad: return "pad";
    case StopReason::PlayerDied: return "player died";
    case StopReason::Docked: return "docked";
    case StopReason::Docking: return "docking";
    case StopReason::LeftSpace: return "left space";
    case StopReason::MissionControls: return "mission controls the ship";
    case StopReason::GameDocks: return "the game docks the ship";
    case StopReason::ManeuverEnded: return "maneuver ended";
    case StopReason::LeaderGone: return "leader gone";
    case StopReason::EscortedGone: return "escorted ship gone";
    case StopReason::TargetDisabled: return "target disabled";
    case StopReason::TargetDestroyed: return "target destroyed";
    case StopReason::NoEnemiesLeft: return "no enemies left";
    case StopReason::Fled: return "fled";
    case StopReason::Yield: return "yield";
    case StopReason::Arrived: return "arrived";
    case StopReason::PodsDone: return "pods done";
    case StopReason::TooManyReplans: return "travel: too many re-plans";
    case StopReason::NoBestPath: return "travel: no best path";
    case StopReason::NoWay: return "travel: the game found no way (locked gate?)";
    case StopReason::NoPlan: return "travel: no plan (no waypoints in this system)";
    case StopReason::Hostile: return "travel: the destination is hostile"; // (the stop's text adds the attitude)
    case StopReason::DockRefused: return "travel: dock refused";
    case StopReason::Other: return "?";
    }
    return "?";
}

StopReason StopReasonOf(const char* text)
{
    for (int i = static_cast<int>(StopReason::Restart); i < static_cast<int>(StopReason::Other); ++i)
        if (i != static_cast<int>(StopReason::Hostile) && !strcmp(text, StopText(static_cast<StopReason>(i))))
            return static_cast<StopReason>(i);
    return StopReason::Other;
}

// ------------------------------------------------------------------ settings (player's choices, FLController.ini)
Settings g_set;
ai::Personality g_p;
bool g_pReady = false;

void BuildPersonality()
{
    std::string err;
    g_pReady = ai::LoadPilot(g_set.pilot, g_p, &err);
    if (!g_pReady)
    {
        Log("autopilot: pilot %s: %s (defaults)", g_set.pilot.c_str(), err.c_str());
        g_p = ai::Current();
        g_pReady = true;
    }
    for (const auto& kv : g_set.overrides)
        if (!ai::SetField(g_p, kv.first, kv.second, &err))
            Log("autopilot: override %s: %s", kv.first.c_str(), err.c_str());
}

float Pf(float v, float lo, float hi, float fallback) { return v > 0 ? Clampf(v, lo, hi) : fallback; }

// ------------------------------------------------------------------ state
const char* TacticName(Tactic t)
{
    switch (t)
    {
    case Tactic::Engage: return "engage";
    case Tactic::Evade: return "evade";
    case Tactic::Break: return "break";
    case Tactic::Flee: return "flee";
    case Tactic::Seek: return "seek";
    case Tactic::Rejoin: return "rejoin";
    case Tactic::Loot: return "loot";
    case Tactic::Extend: return "extend";
    }
    return "?";
}

// The run-in's gate per target ship type (launching "without maneuvering to ensure they hit" is
// what NPCs do): the longest predicted flight a launch may have - 1.5 s to start; a miss tightens it to just under
// the flight that missed (not below 0.6 s), each hit relaxes it 0.05 s back towards 1.5 s. Types that dodge get the
// close, fast launches; types that do not keep the tempo (the fight matrix of 21 Oct 2026: 30 of 30 planned hits).
std::map<u32, float> g_missileGate;
float MissileGate(u32 arch)
{
    const auto it = g_missileGate.find(arch);
    return it == g_missileGate.end() ? 1.5f : it->second;
}


// `self_burst` (gate mpb21, M13: at the sphere's last generator - radius 915 - rounds launched 557-569 m from its centre, 52-60 m
// off its hull, were gone 0.01 s after their launch and burst on us: 2,424 (a torpedo's full damage), 2,071, then a salvo
// that killed the ship at 94 % hull; launched from 782 m they flew 2 s and hit. The blast and flank rules saw nothing -
// the ray test finds the hull 52 m off). Learned per target: a round of ours gone within 0.12 s of its launch = a burst at
// the launch, and no round goes at that target again from closer to its centre than that launch + 150 m.
std::map<u32, float> g_selfBurst;
State g;

float Dot3(const float* a, const float* b) { return geom::Dot(a, b); }
float Len3(const float* a) { return geom::Len(a); }
constexpr u32 kFramesToAct = 2; // a submitted behaviour shows in the manager's op within the next frame or two

// The game has run enough frames since our last submit to show its answer (the op it runs, or refused it). World
// frames: under the tail of a NeuroNet window's pause (250 ms after it closes) the space update is shut and the op stays
// free flight, so frames counted there ended every goto started from a window 15 ms in ("maneuver ended", 7 Nov - 4 Dec
// 2026: research\experience\runs\press_drive\rules3_expA_i88).
bool SubmitSettled() { return g.worldFrames >= g.submitFrame + kFramesToAct; }
void MarkSubmit() { g.submitFrame = g.worldFrames; }
// Every behaviour handed to the game goes through these (the submit frame is recorded).
int SubmitNow(const ai::Directive& d)
{
    MarkSubmit();
    return ai::Submit(d);
}
void FreeFlightNow()
{
    MarkSubmit();
    ai::FreeFlight();
}

bool ObjectiveOn();
// The objective mode counts as on between the modes it starts (its supervisor runs from Update).
bool Active() { return g.mode != Mode::Off || ObjectiveOn(); }
Mode Current() { return g.mode; }

inputrules::Duties OwnDuties()
{
    return inputrules::DutiesOf(static_cast<inputrules::Role>(g_set.role), mprules::Autopilot() == mprules::Allow::Full, g_set.gunnerLaunches);
}

std::string CombatStats()
{
    char buf[1024];
    sprintf_s(
        buf,
        "engaged=%.1f on-target=%.1f firing=%.1f avg-dist=%.0f hit-time=%.1f evade-time=%.1f evade-nohit=%.1f "
        "evade-on-target=%.1f lost=%.2f dealt=%.0f dps=%.1f extends=%d extend-time=%.1f incoming-missile-hits=%d "
        "incoming-missile-misses=%d gun-shots=%d gun-duty=%.2f gun-accuracy=%.2f own-missile-hits=%d "
        "own-missile-misses=%d turns=%d turn-time=%.1f duel=%.1f they-on=%.2f we-on=%.2f both-on=%.2f turn-ratio=%.2f "
        "dealt-shield=%.0f pvp-maneuver=%.1f pvp-defend=%.1f pvp-trade=%.1f pvp-punish=%.1f pvp-break=%.1f "
        "ord-launches=%d ord-possible=%.1f",
        g.stats.engaged, g.stats.onTarget, g.stats.firing,
        g.stats.engaged > 0 ? g.stats.distTime / g.stats.engaged : 0.0f, g.stats.hitTime, g.stats.evadeTime,
        g.stats.evadeNoHit, g.stats.evadeOnTarget, g.combat.lost, g.combat.dealt,
        g.stats.firing > 0 ? g.combat.dealt / g.stats.firing : 0.0f, g.stats.extends, g.stats.extendTime,
        g.missiles.hits, g.missiles.misses, g.stats.gunShots,
        g.stats.gunMaxShots > 0 ? g.stats.gunShots / g.stats.gunMaxShots : 0.0f,
        g.stats.gunShotDamage > 0
            ? std::max(0.0f, g.combat.dealt + g.combat.dealtShield - g.missiles.ownMissileDealt) / g.stats.gunShotDamage
            : 0.0f,
        g.missiles.ownMissileHits, g.missiles.ownMissileMisses, g.stats.turns, g.stats.turnTime, g.combat.duelT,
        g.combat.duelT > 0 ? g.combat.duelTheyOn / g.combat.duelT : 0.0f,
        g.combat.duelT > 0 ? g.combat.duelWeOn / g.combat.duelT : 0.0f,
        g.combat.duelT > 0 ? g.combat.duelBoth / g.combat.duelT : 0.0f, g.combat.duelTurnRatio, g.combat.dealtShield,
        g.combat.pvpT[0], g.combat.pvpT[1], g.combat.pvpT[2], g.combat.pvpT[3], g.combat.pvpT[4], g.stats.ordLaunches,
        g.stats.ordPossible);
    return buf;
}

ObjectiveRun g_obj;

bool ObjectiveOn() { return g_obj.on; }
void DuelLog();

// The mission whose intent was read (its title id) and whether it is a survival mission: outlives the objective run
// (ap start objective again after a docked scene keeps the stance for the same mission).
u32 g_survivalTitle = 0;
bool g_survivalMission = false;
// `survival_until_jump`: the system an escape title's stance began in, and whether it ended for this title
u32 g_survivalSystem = 0;
bool g_survivalEnded = false;

// Hands back. `cancel`: also end the running behaviour (free flight); false when the game ended it itself or a
// game sequence (docking, a lane ride, a jump) must go on.
void GiveBackGame()
{
    if (g.mode == Mode::Travel && g.tr.plotted)
    {
        g.tr.plotted = false;
        space::RestoreWaypoints();
    }
    ai::RestoreShipPersonality();
}

void StopImpl(StopReason why, bool cancel, const char* text)
{
    if (!text)
        text = StopText(why);
    if (g.mode != Mode::Off)
    {
        strncpy_s(g_obj.lastStop, text, _TRUNCATE); // (the objective mode reads why its sub-mode ended)
        g_obj.lastStopReason = why;
    }
    if (why == StopReason::Command || why == StopReason::PlayerInput || why == StopReason::Pad ||
        why == StopReason::PlayerDied)
    {
        // (A37 S7, situation_arbiter - D10: the player's stop pauses with the queue kept; a death forgets it)
        if (g_obj.on && g_set.situationArbiter)
        {
            if (why == StopReason::PlayerDied)
                situation::ArbiterForgetGame();
            else
                situation::ArbiterPause();
        }
        g_obj.on = false;
        CoastAbort(why == StopReason::PlayerDied); // (no frame reaches the coast's guards after this)
    }
    // The player's focus order lasts while the autopilot runs (its own restarts and the objective mode's sub-mode stops
    // included) and ends with the autopilot, a dock, a launch or leaving space (focus.h Order).
    if (why == StopReason::Docked || why == StopReason::Docking || why == StopReason::LeftSpace ||
        (why != StopReason::Restart && !g_obj.on))
        ForgetOrder(text);
    if (g.mode == Mode::Off)
        return;
    events::Push("autopilot stop mode=%s why=%s kills=%u time=%.1f %s", ModeName(g.mode), text, g.combat.kills, g.time,
                 CombatStats().c_str());
    DuelLog();
    Log("autopilot: stop (%s)", text);
    // the guns back to the player: a stop by the keyboard or the bar never reaches the frame's hand-back (the device row flies nothing), and the guns would
    // keep the last aim point until the autopilot ran again
    ReleaseGuns();
    // The player's own waypoints come back after our route (unless the mission has set new ones meanwhile).
    if (g.mode == Mode::Travel && g.tr.plotted)
        space::RestoreWaypoints();
    const Mode mode = g.mode;
    g = State();
    ai::RestoreShipPersonality();
    if (cancel && mode != Mode::Gunner) // (the maneuver and the cruise are the player's)
    {
        ai::FreeFlight();
        // Free flight keeps a running cruise and the ship cruises straight on (a harness stop of a travel in M01a /
        // M02: out of the mission's area). End it - unless the player takes over (their call), a restart
        // (the next mode decides) or a flight away from a fight (fled: keep going).
        // ...nor a trip that arrived while the objective mode runs: its next step decides within a frame (M12
        // lair: each "arrived" ended the cruise and the next trip charged 5-7 s at 80 m/s again; run 3 keeps the cruise
        // across "Fly to the Core" / "Tractor" / "Exit")
        // ...nor while `ash_ride` loops / intercepts at cruise (leaving cruise costs the 8.5 s charge at his spawn)
        const bool ride = g_obj.on && AshRideFlying();
        const bool keep = why == StopReason::Restart || why == StopReason::PlayerInput || why == StopReason::Pad ||
                          why == StopReason::Fled || (g_obj.on && why == StopReason::Arrived) || ride;
        flight::Model fm;
        if (!keep && flight::ReadModel(fm) && fm.cruiseEngaged)
        {
            const int cmd = fl::USER_CRUISE;
            const u32 flags = fl::CommandFlags(cmd);
            if (flags & fl::CMDF_KEYDOWN)
                fl::FireCommand(cmd, true);
            if (flags & fl::CMDF_KEYUP)
                fl::FireCommand(cmd, false);
        }
        // A fight that ended (nothing left to fight) leaves the ship at rest, not flying on at the fight's throttle
        // (after saving Beta 4 in M01b the ship flew on aimlessly).
        const bool fight = mode == Mode::Combat || mode == Mode::Escort;
        if (!ride && (why == StopReason::NoEnemiesLeft || why == StopReason::TargetDisabled ||
                      why == StopReason::TargetDestroyed || (fight && why == StopReason::Command)))
            fl::SetThrottle(0.0f);
    }
    // hold_defend: the fight a Hold began is over - hold again at its point
    if (g_holdResume.on)
    {
        const HoldResume r = g_holdResume;
        g_holdResume = HoldResume();
        if (mode == Mode::Combat && (why == StopReason::NoEnemiesLeft || why == StopReason::TargetDestroyed))
        {
            events::Push("autopilot hold-defend over (%s): holding again", text);
            Start(Mode::Hold, 0, r.hasPos ? r.pos : nullptr);
        }
    }
}

HoldResume g_holdResume;

static ULONGLONG g_ownDockAt = 0; // when the autopilot's own dock went through (Stop "docking")
static u32 g_ownDockObject = 0;   // ...and with what

bool OurDock(u32& object)
{
    object = 0;
    if (g.mode == Mode::Dock && g.started)
    {
        object = g.target;
        return true;
    }
    if (g.mode != Mode::Travel || !g.dock.fastRequested || g.tr.step >= g.tr.plan.steps.size())
        return false;
    const route::Step& s = g.tr.plan.steps[g.tr.step];
    if (s.kind != route::Kind::Dock)
        return false;
    object = s.object;
    return true;
}

void Stop(StopReason why, const char* text)
{
    const bool gameSequence = why == StopReason::Docked || why == StopReason::Docking || why == StopReason::LeftSpace;
    if (why == StopReason::Docking && g.mode != Mode::Off)
    {
        g_ownDockAt = gameclock::NowMs64();
        OurDock(g_ownDockObject);
    }
    // (a refused dock is no dock the step still wants: M04's trade lane; was strstr(why, "refused"), which only
    // "travel: dock refused" contains)
    if (gameSequence || why == StopReason::DockRefused)
        g_obj.lastDock = 0;
    if (gameSequence || why == StopReason::PlayerDied)
        g_obj.cruiseLock = false;
    if (gameSequence && why != StopReason::Docking && g_set.situationArbiter)
        situation::ArbiterNoteDocked(); // (a pause fact: docked / left space while paused - A37 S7, D10)
    // (a dead ship has no behaviour to cancel: the death camera's stop, controller.cpp)
    StopImpl(why, !gameSequence && why != StopReason::PlayerDied, text);
}

// The module API (the controller: "player input", "pad", "docked", "left space"): its text as the reason.
void Stop(const char* why) { Stop(StopReasonOf(why), why); }

// A ring locks the ship a frame before the docking camera, so UpdateModes stops "docking" first; a station's bay does not
// (docs\game\flight.md): its run is still on when the camera comes, and stops "docked" after the scene. Both
// are the autopilot's own dock (was: only the stop counted, so outside the objective mode no station's scene was skipped).
static dockskip::Facts DockFacts()
{
    dockskip::Facts f;
    f.setting = g_set.skipDockScene;
    f.objective = ObjectiveOn();
    f.stopped = g_ownDockAt && gameclock::NowMs64() - g_ownDockAt < 5000;
    f.stoppedObject = g_ownDockObject;
    f.flying = OurDock(f.flyingObject);
    f.multiplayer = space::Multiplayer();
    return f;
}

bool OwnDock() { return dockskip::Own(DockFacts()); }

u32 OwnDockObject(u32 target) { return dockskip::Object(DockFacts(), target); }

// pre_aggro's ships (SetPreHostile; was space::SetPreHostile, applied inside space::Contacts until the core audit of 24
// Oct 2026, audit_core 1.1 b: core reports what the game says, the policy is the autopilot's).
static std::vector<u32> g_preShips;
static float g_preRange = 0;

void SetPreHostile(const std::vector<u32>& ships, float range)
{
    g_preShips = ships;
    g_preRange = range;
}

std::vector<space::Contact> Contacts()
{
    // space::Contacts() stays memoised per frame (a copy each call); the overlay goes on this copy, so a new list or range
    // takes effect at the next call with no memo invalidation
    std::vector<space::Contact> all = space::Contacts();
    if (g_preShips.empty())
        return all;
    for (space::Contact& c : all)
        if (c.attitudeAsked && c.distance <= g_preRange && attitude::Of(c.attitude) == attitude::Stand::Neutral &&
            std::find(g_preShips.begin(), g_preShips.end(), c.id) != g_preShips.end())
            c.attitude = -0.65f, c.preHostile = true;
    return all;
}

space::Contact FindContact(u32 id)
{
    for (const space::Contact& c : Contacts())
        if (c.id == id)
            return c;
    return {};
}

// The objects the mission points at as space ids, newest marks first: marks are space ids; an objective's 'R' value is a
// reputation instance (space::ObjectiveObject: M03 Walker = 8; reps overlap the small ship ids). An older host (v10)
// gives one merged list: taken as it is.
int MissionObjectIds(u32* out, int max, const std::vector<space::Contact>& all)
{
    int n = HostMissionMarks(out, max);
    if (n < 0)
        return HostMissionObjects(out, max);
    u32 refs[16];
    const int r = HostObjectiveRefs(refs, 16);
    for (int i = 0; i < r && n < max; ++i)
        if (const u32 id = space::ObjectiveObject(refs[i], all))
            if (std::find(out, out + n, id) == out + n)
                out[n++] = id;
    // the script's destroy condition for this step (ObjectiveDecide): its objects as marks
    for (int i = 0; g_obj.on && i < g_obj.scriptMarkN && n < max; ++i)
        if (std::find(out, out + n, g_obj.scriptMarks[i]) == out + n)
            out[n++] = g_obj.scriptMarks[i];
    return n;
}

void ResetSituation();

static bool s_adopt = false; // (StartAdopt: no free flight at the restart, the maneuver taken as started)
static u32 s_startSeq = 0;
u32 StartSeq()
{
    return s_startSeq;
}
// What stands in the way now (focus.h Refuses, the one rule). A multiplayer server's word (mprules.h): off = no autopilot, travel = no fight of
// its own (a combat start and the gunner are refused; the other modes fly, evade and use repairs and countermeasures, but never shoot).
focus::Limits LimitsNow()
{
    focus::Limits may;
    may.steers = OwnDuties().steers, may.held = ai::MissionHolds(), may.fights = TakesOrder();
    const mprules::Allow allow = mprules::Autopilot();
    may.mayFly = allow != mprules::Allow::Off, may.mayFight = allow == mprules::Allow::Full;
    return may;
}
// A refusal in the log's words.
std::string RefusalText(focus::Why why)
{
    switch (why)
    {
    case focus::Why::No: break;
    case focus::Why::Nothing: return "nothing selected";
    case focus::Why::Role: return OwnDuties().steers ? "what it does: it flies" : "what it does: it only shoots";
    case focus::Why::Mission: return "the mission controls the ship";
    case focus::Why::Server: return mprules::Source();
    }
    return "";
}
static bool Refused(Mode m, const focus::Limits& may)
{
    const focus::Why why = focus::Refuses(m != Mode::Gunner, m == Mode::Combat || m == Mode::Gunner, may);
    if (why == focus::Why::No)
        return false;
    const std::string text = RefusalText(why);
    events::Push("autopilot refused: %s", text.c_str());
    if (why == focus::Why::Server)
        Log("autopilot: refused %s (%s)", ModeName(m), text.c_str());
    return true;
}

bool Start(Mode m, u32 target, const float* pos, focus::Source who)
{
    if (Refused(m, LimitsNow()))
        return false;
    if (!Active())
        SyncDockReplies();
    // a fight begins (not one restarted): the player's picks made before it are no picks of the fight's (none is
    // adopted as an order: focus.h Adopts)
    if ((m == Mode::Combat || m == Mode::Escort) && !(Active() && (g.mode == Mode::Combat || g.mode == Mode::Escort)))
        ForgetPick();
    if (s_adopt)
        StopImpl(StopReason::Restart, false); // (the game's maneuver goes on: no free flight)
    else
        Stop(StopReason::Restart);
    if (!g_pReady)
        BuildPersonality();
    // The ship's own behaviours (the game's Evade, Trail breaks) fly by the chosen pilot while the autopilot flies - but
    // never launch consumables on their own timer: the autopilot decides every missile and mine (traced 18 Oct 2026:
    // rounds left 1400-3000 frames after our last tap - the game's behaviours firing on missile_launch_interval_time,
    // the "second missile" of M02's jailbreak fight).
    ai::Personality ship = g_p;
    ship.Missile.missile_launch_range = 0;
    ship.Missile.missile_launch_allow_out_of_range = false;
    ship.Missile.missile_launch_interval_time = 1e6f;
    ship.Missile.anti_cruise_missile_max_distance = 0;
    ship.Mine.mine_launch_range = 0;
    ship.Mine.mine_launch_interval = 1e6f;
    if (m != Mode::Gunner && !ai::ApplyShipPersonality(ship))
        Log("autopilot: personality not applied to the ship");
    g = State();
    g.worldSeen = gameclock::WorldFrames(); // (g.worldFrames counts the world's frames from here)
    ResetSituation(); // nothing read from the last run
    g.mode = m;
    g.target = target;
    if (pos)
    {
        g.hasPos = true;
        memcpy(g.pos, pos, sizeof(g.pos));
    }
    if (m == Mode::Escort)
    {
        g.escorted = target;
        g.tactic = Tactic::Rejoin;
    }
    else if (m == Mode::Combat)
    {
        g.tactic = target ? Tactic::Engage : Tactic::Seek;
        // a start onto a target holds it until it dies (focus.h: the player's order, the objective's target, its own
        // start - was `combat.chosen`); with none the ranking picks
        if (target)
        {
            g.combat.focus.target = target;
            g.combat.focus.source = who == focus::Source::Order || who == focus::Source::Objective ? who : focus::Source::Start;
            g.combat.focus.ends = focus::Ends::Death;
        }
    }
    else if (m == Mode::Gunner)
        NoteSelect(true); // what the player has selected is the pick it starts on: the order when it is hostile, or once it turns so
    if (s_adopt)
        g.started = true; // (the maneuver runs already: no request)
    events::Push("autopilot start mode=%s target=%u pilot=%s%s", ModeName(m), target, g_set.pilot.c_str(),
                 s_adopt ? " (adopted: the game's own maneuver)" : "");
    Log("autopilot: start %s target %u", ModeName(m), target);
    ++s_startSeq;
    return true;
}

bool StartAdopt(Mode m, u32 target)
{
    s_adopt = true;
    const bool ok = Start(m, target, nullptr, focus::Source::Objective); // (its one caller: the objective's executor)
    s_adopt = false;
    return ok;
}

// A37 S7 (situation_arbiter): an activation - a running objective mode is paused first (its queue kept), the next
// decision resumes (D10). Off: nothing.
void ArbiterActivation()
{
    if (!g_set.situationArbiter)
        return;
    if (g_obj.on)
        situation::ArbiterPause();
    situation::ArbiterActivated();
}
// A new game: the goal queue and its pause forgotten (whatever the switch: nothing else reads them)
void ArbiterForgetGame()
{
    situation::ArbiterForgetGame();
}

// A new game (a save load, New Game, the load after a death): nothing flies on into it unasked. A load from the pause menu
// goes space, space-ui, game-load, space and never meets Mode::Menu, so neither "left space" nor NoteMenu came. The ship is
// the old game's by now: no free flight, and a plotted route is not put back over the new game's waypoints.
void ForgetGame()
{
    ArbiterForgetGame();
    ForgetOrder("a new game");
    g_obj.on = false;
    g.tr.plotted = false;
    StopImpl(StopReason::LeftSpace, false, "a new game");
    ForgetCoastAndGrant();
    NoteMenu();
}

focus::Answer FitsTarget(u32 id)
{
    const space::Contact c = FindContact(id);
    focus::Thing t;
    t.there = id != 0, t.hostile = Attackable(c), t.ship = c.ship, t.dock = c.dock;
    t.gate = (c.type & (space::kJumpGate | space::kJumpHole)) != 0, t.ring = (c.type & space::kTradelaneRing) != 0;
    return focus::FitOf(t, LimitsNow());
}

bool StartOnTarget(u32 id, const char* device)
{
    const focus::Answer fits = FitsTarget(id);
    switch (fits.does)
    {
    case focus::Fit::None:
        events::Push("autopilot order refused id=%u device=%s (%s)", id, device, RefusalText(fits.why).c_str());
        // (on the screen too, whether the mission locked the maneuvers or flies the ship with one of its own: ai::MissionHolds)
        if (fits.why == focus::Why::Mission)
            huddoor::LockNotice();
        return false;
    case focus::Fit::Attack: return Order(id, device); // (kept until it dies: focus.h)
    case focus::Fit::Escort: return Start(Mode::Escort, id, nullptr);
    case focus::Fit::Travel:
        // the travel there - the game's best path, the lanes when they are faster, then the dock / the jump (the plain Dock
        // maneuver flies a straight line: the maintainer, 28 Oct 2026, watching a multiplayer test cruise past the lane beside
        // its route; and it ends at once beyond the game's dock range, as on a gate 60 km away). The game's dock when no trip can start.
        return StartTravelTo(id) || Start(Mode::Dock, id, nullptr);
    case focus::Fit::Dock: return Start(Mode::Dock, id, nullptr);
    case focus::Fit::Fly: return Start(Mode::Goto, id, nullptr);
    }
    return false;
}

void StartForTarget()
{
    if (const u32 id = fl::TargetId())
        StartOnTarget(id, "start");
    else
        Start(Mode::Combat, 0, nullptr); // no target: fight the closest enemy
}

bool StartObjective()
{
    focus::Limits role; // (the ship's owner alone: each step's own start asks for the mission and the server)
    role.steers = OwnDuties().steers;
    if (!hostcalls::g.ObjectiveNow || Refused(Mode::Travel, role))
        return false;
    if (!Active())
        SyncDockReplies();
    ArbiterActivation(); // (A37 S7, situation_arbiter: the paused queue is resumed by the first decision)
    g_obj = ObjectiveRun();
    g_obj.on = true;
    g_obj.seq = ~0u; // decide at once
    ObjectiveSupervise();
    return true;
}

bool StartWaypoints()
{
    if (space::Waypoints().empty())
        return false;
    State::Travel t;
    t.phase = State::Travel::Plan; // the list as it is (the travel plans its lanes / gates across systems)
    if (!Start(Mode::Travel, 0, nullptr))
        return false;
    g.tr = t;
    return true;
}

const char* StartSmart()
{
    if (!OwnDuties().steers)
        return Start(Mode::Gunner, 0, nullptr) ? "gunner" : "refused";
    const char* chose = "target";
    if (g_set.startSmart)
    {
        // an objective now: the game's own step (its text id; 0 = none - free roam, between jobs)
        ObjectiveStep st = {};
        const bool objective = HostObjectiveNow(&st) != 0 && st.textId != 0;
        const size_t waypoints = space::Waypoints().size();
        if (objective && StartObjective())
            chose = "objective";
        else if (waypoints && StartWaypoints())
            chose = "waypoints";
        events::Push("autopilot smart-start objective=%d waypoints=%u -> %s", objective ? 1 : 0,
                     static_cast<unsigned>(waypoints), chose);
    }
    if (strcmp(chose, "target") == 0)
        StartForTarget();
    return Active() ? chose : "refused";
}

} // namespace autopilot
