// modules\hud\src\h2_gamefill.h (pure; plan_050 unit 6): HUD 2's new model from the game side's facts of a frame. Outside a
// flight frame only the given (every fact unknown, the last flight's values never left standing); sentinels and empty words
// unknown; no target = target.id none; the target's attitude only from the caller's read (never the card's word); the
// bars' facts unknown when the card has no bars; a prompt never filled unknown; contacts = the threat facts' ships once (missiles, solars, repeats out), a
// hostile one hostile, another's attitude unknown, ranges from the one reader's table, arrival numbers carried; the engine
// state's order; the hits not taken this frame none; the D-pad's directions as read (unread unknown, unbound none); the
// text it writes reads back whole.
#include "../../core/game/indicators.h"
#include "../../core/game/screens/unbroken.h"
#include "../../modules/hud/src/h2_askfill.h"
#include "../../modules/hud/src/h2_edgesfill.h"
#include "../../modules/hud/src/h2_gamefill.h"
#include "../../modules/hud/src/h2_gamefin.h"
#include "../../modules/hud/src/h2/h2_panels_kit.h"
#include "../../modules/hud/src/h2/h2_text.h"
#include "../../modules/hud/src/hud2_frame.h"

#include "test.h"

#include <string>
#include <vector>

namespace
{
struct Frame
{
    hud2::Model m;
    reticlemodel::Model r;
    threatmodel::Model thr;
    std::vector<surfacerange::Range> ranges;
    h2gamefill::Reads x;
};

Frame Flying()
{
    Frame f;
    f.x.scene = h2::kSceneFlight, f.x.W = 1920, f.x.H = 1080, f.x.t = 10;
    f.r.flying = true, f.r.hull = 0.75f, f.r.shield = 0.5f, f.r.shieldUp = true, f.r.hullMax = 1200, f.r.shieldMax = 0;
    f.r.power = -1, f.r.speed = 80, f.r.throttle = 0.6f, f.r.boost = 1, f.r.batteries = 3, f.r.nanobots = -1;
    f.m.nano = -1, f.m.batt = 3, f.m.cm = 0, f.m.mines = 12, f.m.enemies = 2;
    return f;
}
threatmodel::Threat Ship(uint32_t id, bool hostile)
{
    threatmodel::Threat t;
    t.id = id, t.ship = true, t.hostile = hostile;
    return t;
}
int Known(h2::Model& m)
{
    int n = 0;
    h2text::Walk(m, [&](const std::string&, h2::Known& k) { n += k != h2::Known::Unknown; });
    return n;
}
} // namespace

void Test_h2_gamefill()
{
    h2::Arrivals carry;
    h2::Model out;
    // ---- not a flight frame: the given only
    {
        Frame f = Flying();
        f.r.flying = false; // (a menu or a letterbox over the flight: the reticle's facts down)
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.given.scene == h2::kSceneFlight && out.given.W == 1920);
        CHECK(Known(out) == 0);
        f = Flying();
        f.x.scene = h2::kSceneDocked; // (the reticle's facts of the last flight still flying: never taken)
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.given.scene == h2::kSceneDocked && Known(out) == 0);
    }
    // ---- hud_prompts and what the player did (h2_rules.h PromptsRest), in flight alone
    {
        Frame f = Flying();
        f.x.promptShow = 1, f.x.acted = true;
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.given.promptShow == 1 && out.given.acted && out.edges.promptsRest.IsUnknown() && out.given.groupCue);
        f.x.groupCue = false;
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(!out.given.groupCue && !out.given.energyBand && !out.given.commHologram);
        f.x.energyBand = f.x.commHologram = true;
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.given.energyBand && out.given.commHologram);
        f.x.scene = h2::kSceneDocked;
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.given.promptShow == 0 && !out.given.acted);
    }
    // ---- the navigation line says which of the two places it runs to: that one's arrow goes while it is drawn, it ends at that one's mark
    {
        Frame f = Flying();
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.travel.lineKind.Has() && out.travel.lineKind.v == h2::kWayWaypoint);
        f.x.nav.to = indicators::kWayGoal;
        f.m.wMarks[1].on = f.m.wMarks[1].onScreen = true, f.m.wMarks[1].x = 960, f.m.wMarks[1].y = 270, f.m.wMarks[1].id = 14, f.x.waySpeaks[1] = true;
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.travel.lineKind.v == h2::kWayObjective && out.travel.ways.size() == 1);
        if (out.travel.ways.size() == 1)
            CHECK(out.travel.ways[0].kind.v == h2::kWayObjective && out.travel.ways[0].id.v == 14 && out.travel.ways[0].speaks.Has());
    }
    // ---- hud_size's preset as the given's HUD size (unread or Automatic: Normal)
    {
        Frame f = Flying();
        const int want[5] = {1, 0, 1, 2, 1}; // (Automatic, Small, Normal, Large, out of range)
        for (int p = 0; p < 5; ++p)
        {
            f.x.hudPreset = p;
            h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
            CHECK(out.given.hudSize == want[p]);
        }
        CHECK(h2gamefill::HudSizeOf(-1) == 1);
    }
    // ---- the own ship, the supplies: values, sentinels unknown
    {
        Frame f = Flying();
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.own.hull.Has() && out.own.hull.v == 0.75f);
        CHECK(out.own.shield.Has() && out.own.shieldState.Has() && out.own.shieldState.v == h2::kShieldUp);
        CHECK(out.own.hullMax.Has() && out.own.shieldMax.IsUnknown());
        CHECK(out.own.power.IsUnknown() && out.own.speedUnit.IsUnknown()); // (the unit unread: unknown, no literal stand-in)
        f.x.speedUnit = L"m/s"; // (the game's text 1760 as the reader hands it: h2_reads.cpp H2Reads)
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.own.speedUnit.Has() && out.own.speedUnit.v == L"m/s");
        f.x.speedUnit.clear();
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.own.batteries.Has() && out.own.nanobots.IsUnknown());
        CHECK(out.own.engine.Has() && out.own.engine.v == h2::kEngNormal);
        CHECK(out.own.cruiseCharge.Has() && out.own.cruiseCharge.v == 0 && out.own.cruiseSeconds.IsNone());
        CHECK(out.supplies.nano.IsUnknown() && out.supplies.cm.Has() && out.supplies.cm.v == 0);
        CHECK(out.hostiles.Has() && out.hostiles.v == 2);
        CHECK(out.target.id.IsNone() && out.target.name.IsUnknown()); // (no target: its id none, as the calm fixture writes it)
        CHECK(out.situation.hits[0].band.IsNone() && out.situation.hits[1].share.IsNone());
        // the pattern keys (h2_pattern.h PatternKey): each mounted item's id, a 0 (nothing of that kind read) unknown
        CHECK(out.own.shipKey.IsUnknown() && out.own.engineKey.IsUnknown() && out.own.thrusterKey.IsUnknown());
        f.r.key.ship = 11, f.r.key.shield = 22, f.r.key.engine = 33, f.r.key.thruster = 0;
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.own.shipKey.v == 11 && out.own.shieldKey.v == 22 && out.own.engineKey.Has() && out.own.engineKey.v == 33);
        CHECK(out.own.thrusterKey.IsUnknown());
        f.r.key = reticlemodel::Model().key;
        f.r.shield = -1, f.r.shieldUp = false; // (no shield, or unread: unknown, and so its state)
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.own.shield.IsUnknown() && out.own.shieldState.IsUnknown());
        f.r.hull = std::nanf(""); // (not finite: unknown)
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.own.hull.IsUnknown());
    }
    // ---- the engine's state, strongest first
    {
        reticlemodel::Model r;
        r.kill = true, r.burner = true;
        CHECK(h2gamefill::EngineOf(r) == h2::kEngBurner);
        r.cruise = 1;
        CHECK(h2gamefill::EngineOf(r) == h2::kEngCruiseCharge);
        r.cruiseWait = 0.4f;
        CHECK(h2gamefill::EngineOf(r) == h2::kEngDisrupted);
        r = reticlemodel::Model();
        r.reverse = true;
        CHECK(h2gamefill::EngineOf(r) == h2::kEngReverse);
    }
    // ---- the target: the attitude from the read only, the bars none without bars, range and reach from their readers
    {
        Frame f = Flying();
        f.m.target = true, f.m.targetId = 7, f.m.tName = L"Rogue Ace", f.m.tClass = L"FIGHTER", f.m.tAtt = L"HOSTILE";
        f.m.tLevel = -1, f.m.tBars = false;
        surfacerange::Range g;
        g.id = 7, g.ok = true, g.surface = 850, g.closingOk = false;
        f.ranges.push_back(g);
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.target.id.Has() && out.target.id.v == 7u && out.target.name.v == L"Rogue Ace");
        CHECK(out.target.speaks.Has() && !out.target.speaks.v);
        f.x.targetSpeaks = true; // (the selected target speaks on the comm: OW 2646)
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.target.speaks.Has() && out.target.speaks.v);
        // what a scan of it found: the same thing on several mounts is one line, counted; a part the game has no name for is none
        f.x.targetScanRead = f.x.targetScanned = true, f.x.targetCargo = {{L"Small Turret", 1, 5}, {L"", 1, 0}, {L"Engine", 1, 0}, {L"Small Turret", 3, 5}};
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.target.cargo.size() == 2 && out.target.cargo[0].name.v == L"Small Turret" && out.target.cargo[0].count.v == 4 && out.target.cargo[1].name.v == L"Engine" && out.target.cargo[1].count.v == 1);
        CHECK(out.target.faction.IsUnknown() && out.target.level.IsUnknown());
        CHECK(out.target.attitude.IsUnknown()); // (the card's word "HOSTILE" is never read back)
        CHECK(out.target.shield.IsUnknown() && out.target.hull.IsUnknown()); // (no bars: the card's rule, not a read)
        CHECK(out.target.range.Has() && out.target.range.v == 850 && out.target.closing.IsUnknown());
        CHECK(out.target.reach.IsUnknown());
        f.x.targetAttKnown = true, f.x.targetAtt = h2::kHostile;
        f.m.tBars = true, f.m.tShield = -1, f.m.tHull = 0.4f;
        threatmodel::Threat t = Ship(7, true);
        t.reach = 600;
        f.thr.threats.push_back(t);
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.target.attitude.Has() && out.target.attitude.v == h2::kHostile);
        CHECK(out.target.shield.IsUnknown() && out.target.hull.Has() && out.target.hull.v == 0.4f);
        CHECK(out.target.reach.Has() && out.target.reach.v == 600);
    }
    // ---- the contacts: ships once, attitudes, ranges, the arrival carry
    {
        h2::Arrivals fresh;
        Frame f = Flying();
        threatmodel::Threat missile;
        missile.id = 50, missile.missile = true;
        threatmodel::Threat solar;
        solar.id = 51;
        threatmodel::Threat a = Ship(20, true);
        a.rounds = 2, a.missiles = 1;
        threatmodel::Threat b = Ship(21, false);
        b.hitShield = 30;
        f.thr.threats = {missile, a, solar, b, a};
        surfacerange::Range g;
        g.id = 21, g.ok = true, g.surface = 1200, g.closingOk = true, g.closing = -15;
        f.ranges.push_back(g);
        f.x.names = {{20, L"HALE"}, {21, L""}};
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, fresh, out);
        CHECK(out.contacts.size() == 2);
        CHECK(out.contacts[0].id.v == 20u && out.contacts[0].name.v == L"HALE" && out.contacts[0].attitude.v == h2::kHostile);
        CHECK(out.contacts[0].firing.v && !out.contacts[0].hitting.v && out.contacts[0].missiles.v == 1);
        CHECK(out.contacts[0].range.IsUnknown());
        CHECK(out.contacts[1].name.IsUnknown() && out.contacts[1].attitude.IsUnknown() && out.contacts[1].hitting.v);
        CHECK(out.contacts[1].range.v == 1200 && out.contacts[1].closing.v == -15);
        CHECK(out.contacts[0].arrival.v == 1u && out.contacts[1].arrival.v == 2u);
        f.thr.threats = {b, a}; // (the next frame: the numbers kept)
        f.x.t += 0.1;
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, fresh, out);
        CHECK(out.contacts[0].id.v == 21u && out.contacts[0].arrival.v == 2u && out.contacts[1].arrival.v == 1u);
    }
    // ---- the held target's row always (OW 896): a target with no threat facts is a row of its own, no deed, no arrival;
    // a filter picked (OW 1289): its rows in their order, a threat's facts on its row, the held row after them
    {
        h2::Arrivals fresh;
        Frame f = Flying();
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, fresh, out);
        CHECK(out.contacts.empty()); // (calm, no target, no filter: no rows - the list hidden, the 9 Dec card)
        f.m.target = true, f.m.targetId = 30, f.m.tName = L"Manhattan";
        f.x.targetAttKnown = true, f.x.targetAtt = h2::kFriendly;
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, fresh, out);
        CHECK(out.contacts.size() == 1 && out.contacts[0].id.v == 30u && out.contacts[0].name.v == L"Manhattan");
        CHECK(out.contacts[0].attitude.v == h2::kFriendly && out.contacts[0].arrival.IsUnknown());
        CHECK(out.contacts[0].firing.Has() && !out.contacts[0].firing.v && !out.contacts[0].hitting.v && out.contacts[0].missiles.v == 0);
        threatmodel::Threat a = Ship(20, true);
        a.rounds = 2;
        f.thr.threats = {a};
        f.x.listOn = true;
        h2gamefill::Listed s1, s2;
        s1.id = 40, s1.name = L"Trade Lane", s2.id = 20, s2.name = L"HALE", s2.attKnown = true, s2.att = h2::kNeutral;
        f.x.listed = {s1, s2, s1};
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, fresh, out);
        CHECK(out.contacts.size() == 3 && out.contacts[0].id.v == 20u && out.contacts[1].id.v == 40u && out.contacts[2].id.v == 30u);
        CHECK(out.contacts[0].attitude.v == h2::kHostile && out.contacts[0].arrival.Has()); // (the threat's facts win)
        CHECK(out.contacts[1].attitude.IsUnknown() && out.contacts[1].arrival.IsUnknown());
        // (their places: the rows of the game's own list, what it lacks after them by its id, whatever the order they came in)
        CHECK(out.contacts[0].place.v == 0 && out.contacts[1].place.v == 2 && out.contacts[2].place.v == 1);
        f.x.order = {99, 40, 20};
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, fresh, out);
        CHECK(out.contacts[0].place.v == 1 && out.contacts[1].place.v == 0 && out.contacts[2].place.v == 2);
        f.x.order.clear();
        // (the list awake in calm: the game's rows first, the rest as they came - h2_wake.h WakeOrder)
        h2gamefill::Listed n1, n2, n3;
        n1.id = 7, n2.id = 5, n3.id = 6, f.x.awake = true, f.x.near = {n1, n2, n3}, f.x.order = {6};
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, fresh, out);
        CHECK(out.awake.rows.size() == 3 && out.awake.rows[2].place.v == 0 && out.awake.rows[0].place.v == 1 && out.awake.rows[1].place.v == 2);
        f.x.awake = false, f.x.near.clear(), f.x.order.clear();
        f.x.listed = {s1}; // (a narrow filter, STATIONS: the enemy still a row, its fire still the situation rule's)
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, fresh, out);
        CHECK(out.contacts.size() == 3 && out.contacts[0].id.v == 20u && out.contacts[0].firing.v);
        // (a row's icon and meters, RowRead: none read, all unknown; unread shares unknown; no shield on it, no bars at all: none)
        CHECK(out.contacts[0].kind.IsUnknown() && out.contacts[0].arch.IsUnknown() && out.contacts[0].shield.IsUnknown() && out.contacts[0].hull.IsUnknown());
        h2gamefill::RowRead ship, gone, lane, held;
        ship.id = 20, ship.kind = h2::kThingShip, ship.arch = 7, ship.shieldGen = 9, ship.bars = true, ship.shield = 0.25f;
        gone.id = 99, gone.kind = h2::kThingShip, gone.bars = true, gone.hull = 1; // (no row of its)
        lane.id = 40, lane.kind = h2::kThingLane;
        held.id = 30, held.kind = h2::kThingStation, held.bars = true, held.fitted = false, held.shield = 1, held.hull = 0.5f;
        f.x.rows = {ship, gone, lane, held};
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, fresh, out);
        CHECK(out.contacts.size() == 3);
        CHECK(out.contacts[0].kind.v == h2::kThingShip && out.contacts[0].arch.v == 7u && out.contacts[0].shield.v == 0.25f && out.contacts[0].hull.IsUnknown());
        auto none = [](const auto& a) { return !a.Has() && !a.IsUnknown(); };
        CHECK(out.contacts[1].kind.v == h2::kThingLane && none(out.contacts[1].arch) && none(out.contacts[1].shield) && none(out.contacts[1].hull));
        CHECK(none(out.contacts[2].shield) && out.contacts[2].hull.v == 0.5f);
        CHECK(out.contacts[0].shieldKey.v == 9u && !out.contacts[1].shieldKey.Has() && !out.contacts[2].shieldKey.Has()); // (its bar's picture)
    }
    // ---- the mission's time, a fact of its own whatever its words; the line it came first in without it
    {
        hud2::Model m;
        const int kinds[3] = {-1, -1, -1};
        out = h2::Model();
        out.given.scene = h2::kSceneFlight;
        m.timer = L"T 1:42", m.info = m.timer + L" \x00B7 " + hud2::kTractorActive, m.infoTractor = static_cast<int>(m.info.size());
        h2edgesfill::Fill(m, kinds, out);
        CHECK(out.edges.nn.time.v == L"T 1:42" && out.edges.nn.info.v == hud2::kTractorActive);
        CHECK(out.edges.nn.infoTractor.v == static_cast<int>(out.edges.nn.info.v.size()));
        m.info = m.timer, m.infoTractor = 0;
        h2edgesfill::Fill(m, kinds, out);
        CHECK(out.edges.nn.time.Has() && out.edges.nn.info.IsNone() && out.edges.nn.infoTractor.IsNone());
        m.timer.clear(), m.info = L"TIME FLIES"; // (words that start as the time does)
        h2edgesfill::Fill(m, kinds, out);
        CHECK(out.edges.nn.time.IsNone() && out.edges.nn.info.v == L"TIME FLIES");
        out = h2::Model();
    }
    // ---- the context prompts: the lanes' and, calm on the pad with no target, the picker's and the wheel's; under a window of the
    // pad's, or a box of the game's that the pad answers (its buttons are on the box: h2_ask.h), none of the flight's
    {
        hud2::FrameState st;
        hud2::FrameIn in;
        hud2::Model& m = st.m;
        const int kinds[3] = {-1, -1, -1};
        auto fill = [&] {
            (void)hud2::StepShared(in, st, false);
            out = h2::Model(), out.given.scene = h2::kSceneFlight;
            h2edgesfill::Fill(m, kinds, out, in.ctx.modal);
            return out.edges.prompts.size();
        };
        auto flight = [&] { // (what the 10 Hz pass writes)
            m.nCtx = m.nLanes = 0, m.kbm = false, m.state = hud2::State::Calm, m.target = false;
            hud2::Prompt p;
            p.btn = glyphs::B, p.hold = true, p.label = L"REVERSE";
            hud2::PushCtx(m, p, presets::Action::Reverse, L"REVERSE");
            m.pickerBtn.btn = glyphs::R3, m.pickerBtn.label = L"TARGETS";
        };
        in.ctx.space = in.ctx.pad = true;
        flight();
        CHECK(fill() == 2);
        // (what wakes them: the button with its press, or the key, that a prompt names, no other; nothing pressed is no match)
        hud2::Prompt did;
        CHECK(!hud2::LaneNames(m, did));
        did.btn = glyphs::B, did.hold = true;
        CHECK(hud2::LaneNames(m, did));
        did.hold = false;
        CHECK(!hud2::LaneNames(m, did));
        did = hud2::Prompt(), did.key = L"S";
        CHECK(!hud2::LaneNames(m, did));
        m.lanes[0].btn = glyphs::COUNT, m.lanes[0].hold = false, m.lanes[0].key = L"S";
        CHECK(hud2::LaneNames(m, did));
        in.ctx.modal = true; // (the picker, the goal panel)
        CHECK(fill() == 0);
        out = h2::Model();
    }
    // ---- a question of the game's (h2_askfill.h): its words, its time in words and as a share, its answers in their order, the lit one
    {
        h2askfill::Question q;
        q.title = L"Andrew Farhat", q.paras = {L"Hand over your Nanobots(15) or I'll open fire!"}, q.live = true;
        q.answers.resize(2);
        q.answers[0].word = L"DROP CARGO", q.answers[0].key.glyph.Set(glyphs::A);
        q.answers[1].word = L"CANCEL", q.answers[1].key.glyph.Set(glyphs::B);
        q.left = 13.2f, q.whole = 20, q.lit = 1;
        h2::Window w = h2askfill::Describe(q, 3);
        CHECK(w.top && w.live && w.panes.size() == 3 && w.panes[0].kind == h2::kPaneText && w.panes[1].kind == h2::kPaneFacts && w.panes[2].kind == h2::kPaneActs);
        CHECK(w.facts.size() == 1 && w.facts[0].value.s == L"14 SECONDS" && w.facts[0].widest == L"20 SECONDS" && fabsf(w.facts[0].share - 0.66f) < 0.001f);
        CHECK(w.acts.size() == 2 && w.acts[0].word == L"DROP CARGO" && w.acts[1].key.glyph.v == glyphs::B);
        CHECK(w.pointed == h2::WinSubject({3, h2::kPartAct, 0, 1}));
        q.left = 0; // (its last moment: never "0 SECONDS" while it can be answered)
        CHECK(h2askfill::Describe(q, 0).facts[0].value.s == L"1 SECOND");
        q.left = -1, q.lit = -1; // (its time not read, or one that waits for ever: no line of it)
        w = h2askfill::Describe(q, 0);
        CHECK(w.facts.empty() && w.panes.size() == 2 && w.pointed == 0);
        // which row a box's text is; a text that is not the English one keeps the game's own words
        using namespace h2askfill;
        for (int i = 0; i < kBoxes; ++i)
            CHECK(kRows[i].box == i);
        std::wstring name;
        const auto confirm = [&](const wchar_t* text, std::wstring* save = nullptr) { return BoxOf("confirm", text, false, false, save); };
        CHECK(!EscAnswersUndrawn(1) && EscAnswersUndrawn(2) && EscAnswersUndrawn(kAnswersMost)); // (a notice nobody saw is not read)
        CHECK(confirm(L"QUIT TO MAIN MENU") == kQuit && confirm(L"SPIEL BEENDEN") == kAsks && confirm(L"") == kAsks);
        CHECK(confirm(L"ARE YOU SURE YOU WANT TO DELETE Freeport 7?", &name) == kDelete && name == L"Freeport 7");
        CHECK(confirm(L"ARE YOU SURE YOU WANT TO DELETE ?") == kAsks && confirm(L"ARE YOU SURE YOU WANT TO DELETE Freeport 7") == kAsks); // (no name, no mark)
        CHECK(confirm(L"Do you want to leave this server and choose another?") == kLeave && confirm(L"Do you want to overwrite the existing savegame?") == kOverwrite);
        CHECK(BoxOf("exit", L"EXIT GAME?", false, true) == kExitMenu && BoxOf("exit", L"EXIT GAME?", false, false) == kExitGame && BoxOf("exit", L"x", false, true) == kExits);
        CHECK(BoxOf("prompt", L"x", true, false) == kPassword && BoxOf("prompt", L"x", false, true) == kPrompt && BoxOf("error", L"x", false, false) == kError);
        CHECK(BoxOf("netop", L"x", false, false) == kWait && BoxOf("popup", L"x", false, false) == kMission && BoxOf("offer", L"x", false, false) == kOffer && BoxOf("pause", L"x", false, false) == -1);
        // its words and its focus: on the answer that loses nothing, the exit's from the main menu on EXIT; Esc on the one that changes nothing
        auto asked = [&](int box, const wchar_t* text, int answers, const std::wstring& save = L"") {
            Question x;
            x.paras = {text};
            for (int i = 0; i < answers; ++i)
                x.answers.push_back({"b", i ? L"NO" : L"YES"});
            return Dress(x, box, save), x;
        };
        Question a = asked(kQuit, L"QUIT TO MAIN MENU", 2);
        CHECK(a.title == L"QUIT TO MAIN MENU?" && a.answers[0].word == L"QUIT" && a.answers[1].word == L"CANCEL" && a.risk && a.lit == 1 && a.esc == 1);
        CHECK(Describe(a, 0).risk && !Describe(a, 0).live);
        a = asked(kDelete, L"ARE YOU SURE YOU WANT TO DELETE Freeport 7?", 2, name);
        CHECK(a.paras.size() == 1 && a.paras[0] == L"Freeport 7" && a.risk && a.lit == 1);
        a = asked(kExitMenu, L"EXIT GAME?", 2);
        CHECK(!a.risk && a.lit == 0 && a.esc == 1 && a.paras.empty()); // (its one line is the question: the game's is not said again)
        a = asked(kAsks, L"ABBRECHEN?", 2); // (the game's one short line is the title, a longer one is read under none)
        CHECK(a.title == L"ABBRECHEN?" && a.paras.empty() && a.answers[0].word == L"YES" && a.lit == 1);
        a = asked(kError, L"A longer line of the game's that says what went wrong here.", 1);
        CHECK(a.title.empty() && a.paras.size() == 1 && a.lit == 0 && a.esc == 0);
        a = asked(kWait, L"Please wait. The requested operation is taking longer than expected.", 0); // (no answer: its words alone)
        CHECK(a.lit == -1 && a.esc == -1 && Describe(a, 0).panes.size() == 1);
        // sentences the game broke by hand for its own box, whole again; its bullets and its clear lines as they were (the text 21940's)
        // (its own blanks: a figure space and a hair space)
        const std::wstring in = L"\x2007\x200A";
        using screens::Unbroken;
        const std::vector<std::wstring> lines =
            Unbroken({L"SHIP MOVEMENT CONTROL:", L"\x2022 FREE FLIGHT: Hold down the left mouse button and move your mouse in the ", in + L"direction you want to turn.",
                      L"\x2022 MOUSE FLIGHT: Spacebar turns Mouse Flight on. Your ship now turns toward", in + L"the mouse cursor.", L"", L"  SHIP SPEED CONTROL:", L"\x2022 W key", L" "});
        CHECK(lines == (std::vector<std::wstring>{L"SHIP MOVEMENT CONTROL:", L"\x2022 FREE FLIGHT: Hold down the left mouse button and move your mouse in the direction you want to turn.",
                                                  L"\x2022 MOUSE FLIGHT: Spacebar turns Mouse Flight on. Your ship now turns toward the mouse cursor.", L"", L"SHIP SPEED CONTROL:", L"\x2022 W key"}));
        CHECK(Unbroken({}).empty() && Unbroken({L"One line."}) == std::vector<std::wstring>{L"One line."});
        // a list set in is no broken sentence: each of its lines stays one, whatever it starts with, also after a long line
        const std::wstring full = L"Bring all of these to the depot at Trenton Outpost before the next patrol";
        CHECK(Unbroken({L"Cargo:", L"   water", L"   food", L"   - Oxygen"}) == (std::vector<std::wstring>{L"Cargo:", L"water", L"food", L"- Oxygen"}));
        CHECK(Unbroken({full, L"   Water", L"   \x2022 food", L"   2 crates"}) == (std::vector<std::wstring>{full, L"Water", L"\x2022 food", L"2 crates"}));
        CHECK(Unbroken({full + L":", L"   water"}).size() == 2 && Unbroken({full, L"goes on"}).size() == 2 && Unbroken({full, L"", L"   goes on"}).size() == 3);
        // what makes a question another one in the same box (its presses begin anew then): its words or its answers; not what changes while it
        // stands. The bar's information, accepted with Enter held: its answer comes in the same window
        Question sale, sold;
        sale.title = sold.title = L"INFORMATION", sale.paras = {L"I'll upload all of the info for 500 credits."}, sold.paras = {L"The information has been uploaded."};
        sale.answers.resize(2), sale.answers[0].id = "OfferDialogAcceptButton", sale.answers[0].word = L"ACCEPT", sale.answers[1].id = "OfferDialogDeclineButton", sale.answers[1].word = L"DECLINE";
        sold.answers.resize(1), sold.answers[0].id = "OfferDialogClose2Button", sold.answers[0].word = L"CLOSE";
        CHECK(Asked(sale) != Asked(sold) && Asked(sale) == Asked(Question(sale)));
        Question same = sale;
        same.answers = sold.answers;
        CHECK(Asked(same) != Asked(sale)); // (the answers alone)
        same = sale, same.paras = sold.paras;
        CHECK(Asked(same) != Asked(sale)); // (the words alone)
        same = sale, same.left = 3, same.whole = 20, same.lit = 1, same.typed = 4, same.many = 2, same.most = 9, same.first = 5, same.who = {{L"Jun'ko Zane", h2::kToneWord}};
        Keys(same, {true, 1, 2, 3, L"ENTER", L"ESC"});
        CHECK(Asked(same) == Asked(sale));
        // the bar's offer: who asks over the words, its terms as lines by the answers, A on ACCEPT and B on DECLINE; words alone stay words
        a = Question();
        a.title = L"MISSION", a.paras = {L"Difficulty : 1", L"Reward : 2,300", L"Our patience has grown thin: attack."}, a.answers = sale.answers;
        a.who = {{L"Agent Cheryl Farley", h2::kToneWord}, {L"Liberty Security Force", h2::kToneGood}};
        TermsApart(a), Dress(a, kOffer, L"");
        CHECK(a.title == L"MISSION" && a.lit == 0 && a.esc == 1 && !a.live && !a.risk);
        CHECK(a.terms.size() == 2 && a.terms[0].first == L"Difficulty" && a.terms[1].second == L"2,300" && a.paras.size() == 1);
        Question told = sold; // (a rumour's one button: A and B both)
        Dress(told, kOffer, L"");
        CHECK(told.lit == 0 && told.esc == 0);
        a.read.key.Set(L"PAGE DOWN"); // (long words: what turns them, after the answers and never the one in hand)
        CHECK(Describe(a, 0).acts.size() == 3 && Describe(a, 0).acts[2].id == kReads && Describe(a, 0).pointed == h2::WinSubject({0, h2::kPartAct, 0, 0}));
        a.read = h2::Binding();
        w = Describe(a, 0);
        CHECK(w.panes.size() == 3 && w.panes[0].kind == h2::kPaneText && w.panes[1].kind == h2::kPaneFacts && w.panes[2].kind == h2::kPaneActs);
        CHECK(w.paras.size() == 4 && w.paras[1].text.tone == h2::kToneGood && w.paras[2].text.s.empty() && w.facts.size() == 2 && w.facts[1].value.s == L"2,300" && w.facts[1].share < 0);
        a = Question(), a.paras = {L"Reward : 5"}, TermsApart(a);
        CHECK(a.terms.empty() && a.paras.size() == 1);
        a.paras = {L"He said: go to New London and ask", L"for me."}, TermsApart(a);
        CHECK(a.terms.empty() && a.paras.size() == 2);
        // long words' bar, held: its head the first line, its foot and anything past it the last
        CHECK(LineAt(58, 58, 538, 16) == 0 && LineAt(300, 58, 538, 16) == 8 && LineAt(537, 58, 538, 16) == 15 && LineAt(900, 58, 538, 16) == 15 && LineAt(0, 58, 538, 16) == 0 && LineAt(5, 0, 0, 16) == 0);
        // the arrows: left and right to their ends, up and down round them all
        CHECK(StepFocus(1, 2, Step::Left) == 0 && StepFocus(0, 2, Step::Left) == 0 && StepFocus(0, 2, Step::Right) == 1 && StepFocus(1, 2, Step::Right) == 1);
        CHECK(StepFocus(0, 2, Step::Up) == 1 && StepFocus(1, 2, Step::Down) == 0 && StepFocus(2, 3, Step::Down) == 0 && StepFocus(0, 0, Step::Up) == -1);
        // what each answer's plate shows
        Marks k;
        k.a = glyphs::A, k.b = glyphs::B, k.x = glyphs::X, k.enter = L"ENTER", k.esc = L"ESC";
        a = asked(kDemand, L"Hand over", 2);
        Keys(a, k);
        CHECK(a.answers[0].key.key.IsNone() && a.answers[1].key.key.v == L"ENTER" && a.answers[1].also.key.v == L"ESC");
        a.lit = 0, Keys(a, k);
        CHECK(a.answers[0].key.key.v == L"ENTER" && a.answers[0].also.key.IsNone() && a.answers[1].key.key.v == L"ESC");
        k.pad = true, a.lit = 1, Keys(a, k); // (the hand on CANCEL: A and B are both its own, and no D-pad is the other's sign)
        CHECK(a.answers[0].key.glyph.IsNone() && a.answers[1].key.glyph.v == glyphs::A && a.answers[1].also.glyph.v == glyphs::B && a.lit == 1);
        a.lit = 0, Keys(a, k);
        CHECK(a.answers[0].key.glyph.v == glyphs::A && a.answers[1].key.glyph.v == glyphs::B && a.answers[1].also.glyph.IsNone());
        Question three; // (KEEP, REVERT, CANCEL: X is the middle one's wherever the hand is)
        three.answers.resize(3), three.lit = 0, three.esc = 2, Keys(three, k);
        CHECK(three.answers[0].key.glyph.v == glyphs::A && three.answers[1].key.glyph.v == glyphs::X && three.answers[2].key.glyph.v == glyphs::B);
        three.lit = 1, Keys(three, k);
        CHECK(three.answers[0].key.glyph.IsNone() && three.answers[1].key.glyph.v == glyphs::A && three.answers[1].also.glyph.v == glyphs::X && three.answers[2].key.glyph.v == glyphs::B);
        a.lit = 1;
        a.answers[0].pad = glyphs::A, a.answers[1].pad = glyphs::B, Keys(a, k); // (the flight's: buttons of their own, no focus)
        CHECK(a.answers[0].key.glyph.v == glyphs::A && a.answers[1].key.glyph.v == glyphs::B && a.lit == -1);
    }
    // ---- weapons and input
    {
        Frame f = Flying();
        f.r.mountsRead = true, f.r.nGuns = 2;
        f.r.guns[0].active = true, f.r.guns[1].active = true, f.r.guns[1].firing = true;
        f.r.nLaunchers = 2;
        f.r.launchers[0].kind = reticlemodel::Kind::Launcher, f.r.launchers[0].ammo = 9;
        f.r.launchers[1].kind = reticlemodel::Kind::Countermeasure, f.r.launchers[1].ammo = 4;
        f.x.launchersRead = true;
        h2gamefill::LauncherRead l;
        l.kind = h2::kLaunchTorpedo, l.ammo = 9, l.ready = false, l.reach = 900, l.refire = 2.5f, l.elapsed = 1;
        f.x.launchers.push_back(l);
        f.x.ourReach = 600;
        f.m.realGroups = false;
        f.m.fireBtn.btn = glyphs::COUNT, f.m.fireBtn.key = L"LMB";
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.weapons.guns.size() == 2 && out.weapons.guns[0].ready.v && !out.weapons.guns[1].ready.v);
        CHECK(out.weapons.guns[0].name.IsUnknown() && out.weapons.guns[0].group.IsUnknown());
        CHECK(out.weapons.active.IsNone());
        { // (a gun destroyed: its row kept where it stood, named by the game's destroyed event - h2_gamefin.h)
            Frame d = f;
            h2gamefill::MountRead a;
            a.sub = d.r.guns[0].sub = 6, a.name = L"Justice Mk II", a.health = 1;
            d.x.mounts.push_back(a);
            a.sub = d.r.guns[1].sub = 7, a.name = L"Justice Mk I";
            d.x.mounts.push_back(a);
            h2gamefin::Reads rd;
            h2gamefin::Carry fin;
            rd.flight = rd.wearRead = rd.eventsRead = true;
            h2gamefin::WearRead w;
            w.sub = 7, w.arch = 70, w.name = a.name, w.kind = h2::kItemGun;
            rd.wear.push_back(w);
            h2::Model o2;
            h2gamefill::Fill(d.m, d.r, d.thr, d.ranges, d.x, carry, o2);
            h2gamefin::Fill(rd, 1, fin, o2);
            CHECK(o2.weapons.gone.empty());
            rd.wear.clear(), rd.events.push_back(h2::kItemGun); // (off the ship, its event fired)
            d.x.mounts.pop_back(); // (the weapon list first: the reticle's read still has it this frame, no row of it)
            h2gamefill::Fill(d.m, d.r, d.thr, d.ranges, d.x, carry, o2 = h2::Model());
            h2gamefin::Fill(rd, 1.02, fin, o2);
            CHECK(o2.weapons.guns.size() == 1 && o2.weapons.gone.size() == 1);
            if (o2.weapons.gone.size() == 1)
                CHECK(o2.weapons.gone[0].name.v == L"Justice Mk I" && !o2.weapons.gone[0].launcher.v && o2.weapons.gone[0].turret.IsUnknown());
            { // (a lost gun was a turret or not: said where its arcs were read)
                h2::Model gm;
                h2::Gun gun;
                gun.name.Set(L"Justice Mk I"), gun.sub.Set(7), gun.health.Set(1.0f), gun.arcRight.Set(0xFFu), gun.arcLeft.Set(0xFFu);
                h2gamefin::Reads gr;
                h2gamefin::Carry gc;
                gr.flight = gr.wearRead = gr.eventsRead = true, gr.wear.push_back(w);
                gm.weapons.guns = {gun};
                h2gamefin::Fill(gr, 1, gc, gm);
                gr.wear.clear(), gr.events.push_back(h2::kItemGun), gm = h2::Model();
                h2gamefin::Fill(gr, 1.02, gc, gm);
                CHECK(gm.weapons.gone.size() == 1 && gm.weapons.gone[0].turret.Has() && !gm.weapons.gone[0].turret.v);
            }
            { // (a launcher lost: its rounds are still aboard, and count on while another one fires the same munition)
                h2gamefin::Reads lr;
                h2gamefin::Carry lc;
                lr.flight = lr.wearRead = lr.eventsRead = true;
                h2gamefin::WearRead lw;
                lw.sub = 11, lw.arch = 90, lw.name = L"Javelin Launcher", lw.kind = h2::kItemLauncher;
                lr.wear.push_back(lw);
                h2::Model o3;
                h2::Launcher la;
                la.kind.Set(h2::kLaunchMissile), la.munition.Set(L"Javelin Missile"), la.rounds.Set(12), la.sub.Set(11);
                o3.weapons.launchers.push_back(la);
                h2gamefin::Fill(lr, 1, lc, o3);
                lr.wear.clear(), lr.events.push_back(h2::kItemGun);
                o3 = h2::Model();
                h2gamefin::Fill(lr, 1.02, lc, o3);
                CHECK(o3.weapons.gone.size() == 1 && o3.weapons.gone[0].rounds.Has() && o3.weapons.gone[0].rounds.v == 12);
                lr.events.clear(), la.sub.Set(12), la.rounds.Set(9);
                o3 = h2::Model(), o3.weapons.launchers.push_back(la);
                h2gamefin::Fill(lr, 1.04, lc, o3);
                CHECK(o3.weapons.gone.size() == 1 && o3.weapons.gone[0].rounds.v == 9);
            }
            rd.events.clear(), rd.docked = true; // (docked: the flight's losses forgotten)
            h2gamefin::Fill(rd, 2, fin, o2);
            CHECK(o2.weapons.gone.empty());
        }
        CHECK(out.weapons.launchers.size() == 2); // (the list's torpedo, then the dropper; the reticle's launcher not twice)
        CHECK(out.weapons.launchers[0].kind.v == h2::kLaunchTorpedo && out.weapons.launchers[0].reload.v == 0.4f);
        for (const float elapsed : {0.0f, 0.3f, 1.0f, 2.4f, 2.5f, 7.0f}) // (the crosshair's symbol and the weapons box's ring: one share in one frame)
        {
            Frame q = f;
            q.x.launchers[0].elapsed = elapsed;
            h2::Model o;
            h2gamefill::Fill(q.m, q.r, q.thr, q.ranges, q.x, carry, o);
            const h2::Launcher& one = o.weapons.launchers[0];
            CHECK(one.reload.v == h2::panelkit::ReloadOf(one.refire, one.since, 0).share);
        }
        CHECK(out.weapons.launchers[0].refire.v == 2.5f && out.weapons.launchers[0].since.v == 1 && out.weapons.launchers[1].refire.IsUnknown());
        { // (a gun's and a dropper's own times come with their mounts)
            Frame q = f;
            h2gamefill::MountRead gun, cm;
            gun.sub = q.r.guns[0].sub = 6, gun.refire = 0.25f, gun.elapsed = 0.1f;
            cm.sub = q.r.launchers[1].sub = 31, cm.refire = 1, cm.elapsed = 40;
            q.x.mounts = {gun, cm};
            h2::Model o;
            h2gamefill::Fill(q.m, q.r, q.thr, q.ranges, q.x, carry, o);
            CHECK(o.weapons.guns.size() == 1 && o.weapons.guns[0].refire.v == 0.25f && o.weapons.guns[0].since.v == 0.1f);
            CHECK(o.weapons.launchers.size() == 2 && o.weapons.launchers[1].refire.v == 1 && o.weapons.launchers[1].since.v == 40);
        }
        CHECK(out.weapons.launchers[0].munition.IsUnknown());
        CHECK(out.weapons.launchers[0].reach.Has() && out.weapons.launchers[0].reach.v == 900 && !out.weapons.launchers[1].reach.Has());
        CHECK(out.weapons.launchers[1].kind.v == h2::kLaunchCm && out.weapons.launchers[1].rounds.v == 4);
        CHECK(out.weapons.launchers[1].ready.IsUnknown());
        CHECK(out.weapons.reach.Has() && out.weapons.reach.v == 600);
        CHECK(out.input.fire.glyph.IsNone() && out.input.fire.key.v == L"LMB" && out.input.fire.hold.Has());
        // a prompt never filled (no glyph, no key: the torpedo's key travels in its row's text): unknown, never none
        CHECK(out.input.torpedo.glyph.IsUnknown() && out.input.torpedo.key.IsUnknown() && out.input.torpedo.hold.IsUnknown());
        f.m.realGroups = true, f.m.activeGroup = 1, f.m.groupNum[1] = 3;
        f.x.launchersRead = false;
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.weapons.active.Has() && out.weapons.active.v == 3);
        CHECK(out.weapons.launchers.size() == 1);
        // the D-pad's directions: not read, unknown; read, each one's action and word, a direction bound to nothing none
        CHECK(out.input.dpad[0].action.IsUnknown() && out.input.dpad[3].word.IsUnknown());
        f.x.dpadRead = true, f.x.dpad[0] = h2::kActNanobot, f.x.dpadWord[0] = L"Nanobot", f.x.dpad[1] = 4, f.x.dpadWord[1] = L"Cruise";
        h2gamefill::Fill(f.m, f.r, f.thr, f.ranges, f.x, carry, out);
        CHECK(out.input.dpad[0].action.v == h2::kActNanobot && out.input.dpad[0].word.v == L"Nanobot");
        CHECK(out.input.dpad[1].action.v == 4 && out.input.dpad[1].word.v == L"Cruise");
        CHECK(out.input.dpad[2].action.IsNone() && out.input.dpad[2].word.IsNone());
        // ---- the objective's arrival follows the game's banner: every showing of it, never a second time, never over a page
        {
            h2gamefin::Carry c;
            h2::Model o;
            const auto at = [&](double t, uint32_t seq, float age, const wchar_t* words, bool objective, bool held) {
                h2gamefin::Objective({seq, age, words, objective}, held, t, c, o);
                return o.fin.objectiveAge.Has() ? o.fin.objectiveAge.v : -1.0f;
            };
            CHECK(at(1, 0, 1e9f, L"", true, false) < 0 && o.fin.objective.IsNone()); // (none seen yet)
            CHECK(at(2, 1, 0, L"Dock.", true, false) == 0 && o.fin.objective.v == L"Dock." && o.fin.objectiveKind.v == h2::kObjectiveAgain); // (the load's: the one that stood)
            CHECK(at(3, 1, 1, L"Dock.", true, false) == 1 && at(20, 1, 18, L"Dock.", true, false) == 18);
            CHECK(at(30, 2, 0, L"Dock.", true, false) == 0 && o.fin.objectiveKind.v == h2::kObjectiveAgain && o.fin.objectiveSeq.v == 2); // (the player's key, the mission's repeat)
            CHECK(at(40, 3, 0, L"Fly.", true, false) == 0 && o.fin.objectiveKind.v == h2::kObjectiveNew && o.fin.objective.v == L"Fly.");
            CHECK(at(50, 4, 0, L"GAME SAVED", false, false) == 0 && o.fin.objectiveKind.v == h2::kObjectiveNone);
            CHECK(at(60, 5, 0, L"Fly.", true, false) == 0 && o.fin.objectiveKind.v == h2::kObjectiveAgain); // (the saved line took nothing from the objective)
            CHECK(at(61, 5, 1, L"Fly.", true, true) < 0 && at(62, 5, 2, L"Fly.", true, false) < 0); // (a page over it: cut short, and not begun again when it goes ...)
            CHECK(at(63, 6, 0, L"Fly.", true, true) < 0 && at(63.5, 6, 0.5f, L"Fly.", true, false) == 0.5f); // (... but by the game's next showing)
            CHECK(at(70, 7, 5, L"Go.", true, false) == 7 && o.fin.objective.v == L"Fly."); // (one long over when first seen: not said late)
        }
        // ---- the text it makes reads back whole
        std::string err;
        h2::Model back;
        const std::string text = h2text::Write(out);
        CHECK(h2text::Read(text, back, err));
        CHECK(err.empty() && h2text::Write(back) == text);
    }
}
