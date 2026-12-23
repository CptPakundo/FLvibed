// Advanced Autopilot - the focus's impure half: the player's standing order (kept outside the run's State: Start resets
// that), the ORDER / CLEAR verb every device calls, the facts focus::Decide reads from the live game, and the one place
// that applies its verdict (the target, the record, the game's selection). The rule itself: focus.h.
#include "autopilot_impl.h"

namespace autopilot
{
static focus::Order s_order; // the player's standing order (focus.h Order)
static u32 s_pausedId = 0;   // the order paused at its mission floor (logged once at each edge; ids repeat per load: reset with the order)

// The game's selection and who wrote it last (the lead, 12 Dec 2026: "by who wrote last, through your one write path").
// Every selection the autopilot makes goes through SelectAs; any other change seen while it runs is the player's (a
// target key, a click, the pad's picker or fire-select) - or the game's own clear at a kill, which picks nothing.
static u32 s_selSeen = 0;         // the selection as last seen or written
static bool s_playerLast = false; // the player wrote it last (and it names an object)
static u32 s_pickOffered = 0;     // the player's pick already offered to ORDER (a refusal is not repeated every frame)

bool SelectAs(u32 id)
{
    const bool ok = space::SetTarget(id);
    s_selSeen = fl::TargetId();
    s_playerLast = false;
    return ok;
}

void NoteSelection()
{
    const u32 sel = fl::TargetId();
    if (!Active())
    {
        // a pick made before the run is no pick "afterwards": the run may select over it (a start takes it as its own)
        s_selSeen = sel, s_playerLast = false, s_pickOffered = 0;
        return;
    }
    if (sel == s_selSeen)
        return;
    s_selSeen = sel;
    s_playerLast = sel != 0;
    s_pickOffered = 0;
}

bool PlayerPicked()
{
    return s_playerLast && s_selSeen != 0;
}

// A selection a device tool made that is not (yet) the player's pick, or one that is (views AutopilotView NoteSelect):
// the pad picker's preview and its restore are tools (`pick` false); its confirm is the pick (`pick` true).
void NoteSelect(bool pick)
{
    s_selSeen = fl::TargetId();
    s_playerLast = pick && s_selSeen != 0 && Active();
    s_pickOffered = 0;
}

// A fight begins (Start: combat, escort): a pick the player made before it is no pick "afterwards" (the lead's rule 2)
// - the fight may select over it; one that is hostile was offered as the order by the start itself (StartForTarget).
void ForgetPick()
{
    s_selSeen = fl::TargetId();
    s_playerLast = false;
    s_pickOffered = 0;
}

// A hostile the player picked while the autopilot fights becomes the player's order onto it (focus.h Adopts); any other
// pick is no order (no refusal logged either) and the fight's verdict takes the selection back: its flight
// (aim::Current) and its missiles go for the selection.
void AdoptPick()
{
    const u32 sel = s_selSeen;
    if (!PlayerPicked() || sel == s_pickOffered)
        return;
    const space::Contact c = FindContact(sel);
    if (!focus::Adopts(true, true, sel, c.id && Attackable(c), s_order.target))
        return;
    s_pickOffered = sel;
    Order(sel, "pick");
}

const focus::Order& CurrentOrder()
{
    return s_order;
}

// What the run that flies is for (focus.h PressOf): whatever an order starts beside a fight, however it was started. A fight's order is s_order;
// the mission's own goal is nobody's order.
static u32 RunTarget()
{
    if (!Active() || g_obj.on)
        return 0;
    switch (g.mode)
    {
    case Mode::Escort: return g.escorted;
    case Mode::Travel: return g.tr.destObject;
    case Mode::Dock:
    case Mode::Goto: return g.target;
    default: return 0;
    }
}

u32 OrderTarget()
{
    return s_order.target ? s_order.target : RunTarget();
}

const char* FocusSource()
{
    return focus::SourceName(Active() && g.target ? g.combat.focus.source : focus::Source::None);
}

const char* FocusReason()
{
    return Active() && g.target ? g.combat.focusReason : "";
}

void NoteOrder(u32 id, const char* device)
{
    if (s_order.target == id)
        return;
    s_order = focus::Order(), s_pausedId = 0;
    s_order.target = id;
    events::Push("autopilot order id=%u device=%s", id, device);
}

void ForgetOrder(const char* why)
{
    if (!s_order.target)
        return;
    events::Push("autopilot order-ended id=%u why=%s", s_order.target, why);
    s_order = focus::Order(), s_pausedId = 0;
}

// The mission's constraint on an order (autopilot.md 8.2 "never target labelled friendlies"): a friendly the mission
// points at (its marks, its objective's objects).
static bool MissionForbids(const space::Contact& c, const std::vector<space::Contact>& all)
{
    if (!FriendlyContact(c))
        return false;
    u32 ids[32];
    const int n = MissionObjectIds(ids, 32, all);
    return std::find(ids, ids + n, c.id) != ids + n;
}

bool OrderPaused()
{
    return s_pausedId != 0 && s_pausedId == s_order.target;
}

bool FocusHeld()
{
    return g.combat.focus.Held() && g.combat.focus.target == g.target;
}

u32 FocusMark(int* by)
{
    const focus::Record& f = g.combat.focus;
    const bool on = Active() && g.target && f.target == g.target && f.source != focus::Source::None;
    if (by)
        *by = !on ? 0 : f.source == focus::Source::Order ? 1 : 2;
    return on ? f.target : 0;
}

focus::Facts FocusFacts(bool poll, u32 pick)
{
    focus::Facts f;
    f.gunner = g.mode == Mode::Gunner;
    f.poll = poll;
    f.pick = pick;
    f.order = s_order;
    if (s_order.target)
    {
        const space::Contact c = FindContact(s_order.target);
        f.orderAlive = c.id && c.health != 0;
        if (poll && c.id)
            f.orderForbidden = MissionForbids(c, Contacts());
        const auto it = g.combat.ignored.find(s_order.target);
        f.orderSuspended = it != g.combat.ignored.end() && it->second > g.time;
        // held at its mission floor (Act_Invulnerable): the order pauses, the ranking fights others, back when it lifts
        f.orderAtFloor = f.orderAlive && space::AtInvincibleFloor(c.id, c.health);
    }
    if (!poll || !g.target)
    {
        f.onlyOne = poll && g_set.engage == 0 && g.combat.kills > 0;
        f.fleeing = poll && g.tactic == Tactic::Flee;
        return f;
    }
    // The ranking's stickiness: the old keep rules of UpdateCombat, unchanged (each from its case).
    const space::Contact cur = FindContact(g.target);
    // a big target worked from its blind spot is kept until it dies (M10 22 Oct 2026: three experimental ships, the
    // pick flipped between them every second, no spot was ever reached, dead)
    f.holdBig = g.combat.blindOn && g.combat.blindTarget == g.target && cur.id;
    // a live target is kept at least target_dwell seconds (M09 22 Oct 2026, the user: "indecisiveness while targeting
    // the shield generators" - the pressed rule's shield hysteresis and the nearer-wins ranking flipped generator <->
    // attacking fighter every ~3 s, each switch a new approach and nothing fired)
    f.dwell = g.time - g.combat.targetSince < g_set.targetDwell && cur.id;
    // a static target being held is fired upon until it dies (speedrun #1: "as soon as a Nomad generator was
    // targeted, it was fired upon without pause until it was destroyed") - only an emergency (hull under 35 %) lets the
    // ranking switch to the attackers
    const float hullNow = ai::PlayerHealth();
    const bool emergency = hullNow >= 0 && hullNow < 0.35f;
    f.holdStatic = g.hold.on && g.hold.target == g.target && cur.id && !emergency;
    // a live enemy ship is finished before the next (`finish_target`; "when dealing with enemy NPCs (and especially
    // when under speedrun conditions), the correct move is to still finish the current target. The idea is speed and
    // efficiency" - the ranking's attacker bonus (-800) beat the current target's (-400), so every new attacker took the
    // guns off a half-dead one) - unless the hull is under 35 % (as the static hold) or it has run beyond 1 km (the
    // chase limit gives it up then)
    f.finish = g_set.finishTarget && !f.holdStatic && !emergency && cur.id && cur.ship && cur.health > 0 &&
               attitude::Hostile(cur.attitude) && cur.distance < 1000.0f;
    f.onlyOne = g_set.engage == 0 && g.combat.kills > 0;
    f.fleeing = g.tactic == Tactic::Flee;
    return f;
}

void ApplyFocus(const focus::Verdict& v, bool rejoin)
{
    if (v.orderEnds)
        ForgetOrder(s_order.target && !FindContact(s_order.target).id ? "destroyed" : "dead or forbidden");
    // the pause's two edges, once each (the bench row and the log read them: the order stays, only its turn waits)
    const u32 pausedNow = v.orderPaused ? s_order.target : 0;
    if (pausedNow != s_pausedId)
    {
        if (pausedNow)
            events::Push("autopilot order-paused id=%u why=at its floor", pausedNow);
        else if (s_order.target == s_pausedId)
            events::Push("autopilot order-resumed id=%u", s_pausedId);
        s_pausedId = pausedNow;
    }
    const focus::Record was = g.combat.focus;
    if (v.rec.target != g.target)
    {
        g.target = v.rec.target;
        // (the escort's rejoin never restarted the dwell clock nor the chase limit: kept so, 12 Dec 2026)
        if (!rejoin)
            g.combat.targetSince = g.time, g.combat.outOfRange = 0;
        if (v.rec.target)
            events::Push("autopilot target id=%u", v.rec.target);
    }
    g.combat.focus = v.rec;
    if (v.rec.target && (v.rec.source != was.source || v.rec.target != was.target))
        events::Push("autopilot focus id=%u source=%s reason=%s", v.rec.target, focus::SourceName(v.rec.source), v.reason);
    g.combat.focusReason = v.reason;
    // the game's selection: the autopilot's weapons' target (docs\game\combat.md "What a selection sets"); a rejoin's
    // pick is written by the fight's first frame, as before
    if (v.select && !rejoin && fl::TargetId() != v.rec.target)
        SelectAs(v.rec.target);
}

void DropFocus()
{
    g.target = 0;
    g.combat.focus = focus::Record();
}

void GiveUpFocus()
{
    // the no-progress rule (the mission's script keeps the target invulnerable: the game's Act_Invulnerable): an order
    // waits out the rule's 20 s (the ignored list) and comes back;
    // a held start passes its hold to the next pick (today's `chosen`, kept for parity)
    if (g.combat.focus.source == focus::Source::Order)
        g.combat.focus = focus::Record();
    else
        g.combat.focus.target = 0;
    g.target = 0;
}

bool TakesOrder()
{
    return Active() && (g.mode == Mode::Combat || g.mode == Mode::Escort || g.mode == Mode::Gunner);
}

// The ORDER verb on a hostile (every device and the goal panel): focus on `id` (0 = the game's selection) until it dies. A fight or
// an escort running takes it at once; otherwise a fight starts on it (as the goal panel's ATTACK always did).
bool Order(u32 id, const char* device, bool anyObject)
{
    if (!id)
        id = fl::TargetId();
    const space::Contact c = id ? FindContact(id) : space::Contact();
    focus::Thing t;
    t.there = id != 0, t.hostile = true; // (an order is a fight, whatever the object)
    std::string refused = RefusalText(focus::FitOf(t, LimitsNow()).why);
    if (id && !c.id)
        refused = "not in this system";
    else if (id && !anyObject && !Attackable(c))
        refused = "not hostile";
    else if (id && MissionForbids(c, Contacts()))
        refused = "a friendly the mission points at";
    if (!refused.empty())
    {
        events::Push("autopilot order refused id=%u device=%s (%s)", id, device, refused.c_str());
        return false;
    }
    if (TakesOrder())
    {
        NoteOrder(id, device);
        g.combat.pickTimer = 0, g.combat.seekTimer = 0; // (decided at once)
    }
    else
    {
        if (!Start(OwnDuties().steers ? Mode::Combat : Mode::Gunner, id, nullptr, focus::Source::Order))
            return false;
        NoteOrder(id, device);
    }
    // the order is the player's selection: the verb writes it once when it named another object (the picker's row,
    // `ap focus <id>`); the order's verdict keeps it there (focus.h Verdict::select)
    if (fl::TargetId() != id)
        SelectAs(id);
    else
        s_playerLast = false; // (the pick is the order now: once the order ends or waits, the selection is free again)
    return true;
}

static bool TakeBack(focus::Press what, const char* device)
{
    if (what == focus::Press::Order)
        return false;
    events::Push("autopilot order-cleared id=%u device=%s", what == focus::Press::ClearRun ? RunTarget() : s_order.target, device);
    if (what == focus::Press::ClearRun) // the ship is the player's again
        Stop(StopReason::PlayerInput);
    else
        s_order = focus::Order(), s_pausedId = 0, g.combat.pickTimer = 0;
    return true;
}

bool OrderToggle(u32 id, const char* device)
{
    if (!id)
        id = fl::TargetId();
    if (TakeBack(focus::PressOf(s_order.target, RunTarget(), id), device))
        return true;
    const bool attack = FitsTarget(id).does == focus::Fit::Attack;
    if (!StartOnTarget(id, device))
        return false;
    if (attack) // (s_order's: it stands until its target dies)
        return true;
    ForgetOrder("another order");
    g_obj.on = false; // the player's order outranks the mission's own goal
    events::Push("autopilot order id=%u device=%s does=%s", id, device, ModeName(g.mode));
    return true;
}

apmode::OrderHint OrderHint(u32 id)
{
    if (!id)
        id = fl::TargetId();
    if (focus::PressOf(s_order.target, RunTarget(), id) != focus::Press::Order)
        return {L"CLEAR ORDER", Mode::Off};
    return focus::HintOf(FitsTarget(id).does);
}

bool ClearOrder(const char* device)
{
    return TakeBack(focus::PressOf(s_order.target, RunTarget(), 0), device);
}
} // namespace autopilot
