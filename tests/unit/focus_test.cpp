// The autopilot's focus rule (modules\autopilot\src\focus.h): one record, one decision. The no-order cases are the ones each
// old keep rule of UpdateCombat was made for (M09 dwell, M10 big-ship hold, the static hold, finish_target, engage 0, the
// flee, a start's held target and its hold passed on after the no-progress give-up): the same picks as the block it
// replaced (autopilot_combat.cpp before 12 Dec 2026). The order cases are the maintainer's answers of 12 Dec 2026 18:30.
#include "../../modules/autopilot/src/focus.h"
#include "../../modules/controller/src/impl/lbpad.h"

#include "test.h"
#include "ui/lbmod.h"

#include <cstring>

void Test_focus()
{
    using namespace focus;
    const u32 A = 101, B = 202, C = 303;

    // --- nothing running, nothing ranked: no focus, nothing written into the game's selection
    {
        const Verdict v = Decide(Record(), Facts());
        CHECK(v.rec.target == 0 && !v.select && !v.orderEnds);
    }

    // --- the ranking (no order): its pick at its poll, own choice, written into the selection (as every frame before)
    Facts poll;
    poll.poll = true;
    poll.pick = A;
    {
        const Verdict v = Decide(Record(), poll);
        CHECK(v.rec.target == A && v.rec.source == Source::Own && v.rec.ends == Ends::Ranking);
        CHECK(v.select && !v.rec.Held());
    }
    Record ownA;
    ownA.target = A, ownA.source = Source::Own;
    // between two polls the record stands, whatever the ranking would say (the old block ran only at its poll)
    {
        Facts f;
        f.pick = B;
        const Verdict v = Decide(ownA, f);
        CHECK(v.rec == ownA && v.select);
    }
    // a better pick at the poll switches when no keep rule holds
    {
        Facts f = poll;
        f.pick = B;
        CHECK(Decide(ownA, f).rec.target == B);
    }
    // each keep rule holds the current target at the poll: M10's big-ship hold, M09's dwell, the static hold,
    // finish_target, engage 0 after a kill, the flee
    for (int rule = 0; rule < 6; ++rule)
    {
        Facts f = poll;
        f.pick = B;
        f.holdBig = rule == 0, f.dwell = rule == 1, f.holdStatic = rule == 2, f.finish = rule == 3, f.onlyOne = rule == 4,
        f.fleeing = rule == 5;
        const Verdict v = Decide(ownA, f);
        CHECK(v.rec.target == A);
        CHECK(v.reason[0] == 'k'); // "kept: ..."
    }
    // engage 0 after a kill: nothing new is picked even with no target (the old `!(engage == 0 && kills > 0)`)
    {
        Facts f = poll;
        f.onlyOne = true;
        CHECK(Decide(Record(), f).rec.target == 0);
    }
    // the same pick as the current: no change
    {
        Facts f = poll;
        f.pick = A;
        CHECK(Decide(ownA, f).rec == ownA);
    }

    // --- a start's held target (was `chosen`): kept until it dies, whatever the ranking and the keep rules
    Record startA;
    startA.target = A, startA.source = Source::Start, startA.ends = Ends::Death;
    Record objA = startA;
    objA.source = Source::Objective;
    for (const Record& held : {startA, objA})
    {
        Facts f = poll;
        f.pick = B;
        const Verdict v = Decide(held, f);
        CHECK(v.rec == held && v.rec.Held() && v.select);
    }
    // the no-progress give-up zeroes the target and leaves the hold: the next pick is held (today's `chosen`, for parity)
    {
        Record given = objA;
        given.target = 0;
        Facts f = poll;
        f.pick = C;
        const Verdict v = Decide(given, f);
        CHECK(v.rec.target == C && v.rec.source == Source::Objective && v.rec.Held());
    }
    // a kill empties the record (the adapter's DropFocus): the ranking picks freely again
    {
        Facts f = poll;
        f.pick = C;
        const Verdict v = Decide(Record(), f);
        CHECK(v.rec.target == C && v.rec.source == Source::Own && !v.rec.Held());
    }

    // --- the player's order (rung 2): first over everything but the mission's constraints, at once (no poll needed)
    Facts ordered;
    ordered.order.target = B;
    ordered.orderAlive = true;
    {
        Facts f = ordered;
        f.dwell = true, f.finish = true, f.holdStatic = true; // (the keep rules do not hold against an order)
        for (const Record& prev : {Record(), ownA, startA, objA})
        {
            const Verdict v = Decide(prev, f);
            CHECK(v.rec.target == B && v.rec.source == Source::Order && v.rec.Held());
            CHECK(!v.orderEnds && v.select); // put back after the autopilot's own writes and over a pick that is not hostile
        }
    }
    Record orderB;
    orderB.target = B, orderB.source = Source::Order, orderB.ends = Ends::Death;
    // "When the target dies": the order ends, the autopilot back to its own choice at the poll
    {
        Facts f = ordered;
        f.orderAlive = false;
        f.poll = true, f.pick = C;
        const Verdict v = Decide(Record(), f); // (the kill emptied the record)
        CHECK(v.orderEnds && v.rec.target == C && v.rec.source == Source::Own);
    }
    // cleared (no order any more) while its target lives: kept as the ranking's own until the ranking moves on
    {
        Facts f; // no order, between polls
        const Verdict v = Decide(orderB, f);
        CHECK(v.rec.target == B && v.rec.source == Source::Own && !v.rec.Held());
        Facts p = poll;
        p.pick = C;
        CHECK(Decide(orderB, p).rec.target == C);
        p.dwell = true; // ... unless a keep rule holds it
        CHECK(Decide(orderB, p).rec.target == B);
    }
    // the mission's constraint: an order on a friendly it points at ends, and the target is dropped, not kept by a keep rule
    {
        Facts f = ordered;
        f.orderForbidden = true;
        f.poll = true, f.dwell = true, f.pick = 0;
        const Verdict v = Decide(orderB, f);
        CHECK(v.orderEnds && v.rec.target == 0);
    }
    // given up for now (invulnerable by the script): the order waits, the ranking fights meanwhile; back after
    {
        Facts f = ordered;
        f.orderSuspended = true;
        f.poll = true, f.pick = C;
        const Verdict v = Decide(Record(), f); // (GiveUpFocus emptied an order's record)
        CHECK(!v.orderEnds && v.rec.target == C && v.rec.source == Source::Own);
        Record ownC = v.rec;
        Facts back = ordered;
        back.dwell = true;
        CHECK(Decide(ownC, back).rec == orderB);
    }
    // held at its mission floor (OW 2131, 18 Dec 2026, "Pause the order"): the order stays (not ended), its turn waits, the
    // ranking fights others and no keep rule holds the floor ship; the frame the floor lifts the order wins again
    {
        Facts f = ordered;
        f.orderAtFloor = true;
        f.poll = true, f.pick = C, f.dwell = true, f.finish = true;
        // the first frame: the order's record (B at its floor) is dropped and no keep rule holds it; the keep rules of the
        // dropped target hold nothing (FocusFacts reads none once the target is 0), so the next poll's pick is the ranking's
        const Verdict v = Decide(orderB, f);
        CHECK(v.orderPaused && !v.orderEnds && v.rec.target == 0);
        CHECK(std::strcmp(v.reason, "order paused: at its floor") == 0);
        f.dwell = false, f.finish = false;
        const Verdict w = Decide(v.rec, f);
        CHECK(w.orderPaused && !w.orderEnds && w.rec.target == C && w.rec.source == Source::Own);
        CHECK(std::strcmp(w.reason, "order paused: at its floor") == 0);
        f.pick = 0; // nothing else to fight: no target, the order still stands
        CHECK(Decide(v.rec, f).orderPaused && Decide(v.rec, f).rec.target == 0);
        Record ownB; // a floor ship the ranking itself picked (an objective's mark): its own, not dropped every frame
        ownB.target = B, ownB.source = Source::Own, ownB.ends = Ends::Ranking;
        Facts between = ordered; // (between polls)
        between.orderAtFloor = true;
        CHECK(Decide(ownB, between).rec == ownB);
        Facts gunner = ordered; // the gunner has only the order: nothing to shoot while it waits, the reason says why
        gunner.gunner = true, gunner.orderAtFloor = true;
        CHECK(Decide(orderB, gunner).orderPaused && Decide(orderB, gunner).rec.target == 0);
        CHECK(std::strcmp(Decide(orderB, gunner).reason, "order paused: at its floor") == 0);
        Facts g = ordered; // the floor lifted
        g.dwell = true;
        const Verdict back = Decide(v.rec, g);
        CHECK(!back.orderPaused && back.rec == orderB);
    }

    // the fight is not over while the order waits at its target's floor (the only hostile left, not attacking: the run
    // would stop "no enemies left" and forget the order, against "ends when the target dies")
    CHECK(FightOver(true, 0, 0, 0, false));  // nothing to fight, nobody attacking: over
    CHECK(!FightOver(true, 0, 0, 0, true));  // ... but not with the order waiting
    CHECK(!FightOver(false, 0, 0, 0, false) && !FightOver(true, B, 0, 0, false)); // the other conditions as before
    CHECK(!FightOver(true, 0, 1, 0, false) && !FightOver(true, 0, 0, 2, false));

    // the selection (the lead, 12 Dec 2026): the fight's target is written whenever it has one (the guns aim at the
    // selection alone, docs\design\autopilot.md 8.5: a pick that is not the order is taken back), never in a lull
    {
        Facts f = poll;
        f.pick = B;
        CHECK(Decide(ownA, f).select && Decide(startA, f).select);
        Facts lull; // (no target, nothing ranked: the selection left as it is)
        CHECK(!Decide(Record(), lull).select);
    }
    // the gunner: the player's order is all it has, and their selection is never written; nothing ranked, held or kept gives it another target
    {
        Facts g = ordered;
        g.gunner = true;
        const Verdict v = Decide(Record(), g);
        CHECK(v.rec == orderB && !v.select && !v.orderEnds);
        g.orderAlive = false, g.poll = true, g.pick = C, g.dwell = true;
        CHECK(Decide(orderB, g).orderEnds && Decide(orderB, g).rec.target == 0);
        Facts none;
        none.gunner = true, none.poll = true, none.pick = C;
        for (const Record& was : {Record(), ownA, startA, orderB}) // (an order taken back leaves nothing either)
            CHECK(Decide(was, none).rec.target == 0 && !Decide(was, none).select);
    }
    // a hostile pick made during a fight is adopted as the order: only a fight, only the player's, only a hostile, only
    // something new; any other pick is no order
    CHECK(Adopts(true, true, C, true, 0) && Adopts(true, true, C, true, B));
    CHECK(!Adopts(false, true, C, true, 0)); // (no fight: a pick is only a pick)
    CHECK(!Adopts(true, false, C, true, 0)); // (the autopilot wrote it)
    CHECK(!Adopts(true, true, 0, true, B));  // (cleared: nothing to adopt)
    CHECK(!Adopts(true, true, C, false, B)); // (not hostile: the fight takes the selection back)
    CHECK(!Adopts(true, true, B, true, B));  // (already the order)

    // the one ORDER / CLEAR verb of every device: nothing stands -> ORDER (also with nothing named: refused later, nothing
    // selected); what stands and the same object or nothing -> CLEAR; another object -> ORDER (re-aimed)
    CHECK(PressOf(0, 0, A) == Press::Order && PressOf(0, 0, 0) == Press::Order);
    CHECK(PressOf(B, 0, B) == Press::ClearFight && PressOf(B, 0, 0) == Press::ClearFight && PressOf(B, 0, A) == Press::Order);
    CHECK(PressOf(0, B, B) == Press::ClearRun && PressOf(0, B, 0) == Press::ClearRun && PressOf(0, B, A) == Press::Order);
    // (an ordered fight on an escort: each by its own name, the fight first with nothing named)
    CHECK(PressOf(B, A, B) == Press::ClearFight && PressOf(B, A, A) == Press::ClearRun && PressOf(B, A, 0) == Press::ClearFight);
    // what it does: what fits the target, and the hint's word for it
    {
        Thing none, foe, ship, base, gate, ring, rock;
        foe.there = ship.there = base.there = gate.there = ring.there = rock.there = true;
        foe.hostile = foe.ship = ship.ship = base.dock = gate.gate = ring.ring = ring.dock = true;
        const Limits free;
        CHECK(FitOf(none, free).does == Fit::None && FitOf(foe, free).does == Fit::Attack && FitOf(ship, free).does == Fit::Escort);
        CHECK(FitOf(base, free).does == Fit::Travel && FitOf(gate, free).does == Fit::Travel);
        CHECK(FitOf(ring, free).does == Fit::Dock && FitOf(rock, free).does == Fit::Fly);
        Thing hostileBase = base;
        hostileBase.hostile = true;
        CHECK(FitOf(hostileBase, free).does == Fit::Attack);
        // what stands in the way, and that the answer says which: nothing selected, the role, the mission, the server
        auto refused = [](const Thing& t, const Limits& may, Why why) {
            const Answer a = FitOf(t, may);
            return a.does == Fit::None && a.why == why;
        };
        CHECK(refused(none, free, Why::Nothing));
        Limits shoots, held, travel, off;
        shoots.steers = false, held.held = true, travel.mayFight = false, off.mayFight = off.mayFly = false;
        CHECK(FitOf(foe, shoots).does == Fit::Attack);
        CHECK(refused(foe, travel, Why::Server) && FitOf(base, travel).does == Fit::Travel);
        for (const Thing& t : {ship, base, gate, ring, rock})
            CHECK(refused(t, shoots, Why::Role) && refused(t, held, Why::Mission) && refused(t, off, Why::Server));
        CHECK(refused(foe, held, Why::Mission) && refused(foe, off, Why::Server));
        held.fights = true; // (a fight that runs takes the order; nothing else starts)
        CHECK(FitOf(foe, held).does == Fit::Attack && refused(base, held, Why::Mission));
        // a start by the same rule: (the ship, a fight) = a flight (true, false), combat (true, true), the gunner (false, true)
        CHECK(Refuses(true, true, held) == Why::Mission); // (a new start: no running fight takes it)
        CHECK(Refuses(true, false, free) == Why::No && Refuses(true, true, free) == Why::No && Refuses(false, true, free) == Why::Role);
        CHECK(Refuses(true, false, shoots) == Why::Role && Refuses(true, true, shoots) == Why::Role && Refuses(false, true, shoots) == Why::No);
        CHECK(Refuses(true, false, travel) == Why::No && Refuses(true, true, travel) == Why::Server && Refuses(true, false, off) == Why::Server);
        shoots.held = true; // (the mission holds the ship, not the guns)
        CHECK(Refuses(false, true, shoots) == Why::No && FitOf(foe, shoots).does == Fit::Attack && refused(base, shoots, Why::Role));
        shoots.mayFight = false;
        CHECK(Refuses(false, true, shoots) == Why::Server && refused(foe, shoots, Why::Server));
        auto hint = [](Fit f, const wchar_t* word, apmode::Mode does) { return std::wstring(HintOf(f).word) == word && HintOf(f).does == does; };
        CHECK(!HintOf(Fit::None).word && hint(Fit::Attack, L"ATTACK", apmode::Mode::Combat) && hint(Fit::Escort, L"ESCORT", apmode::Mode::Escort));
        CHECK(hint(Fit::Travel, L"DOCK", apmode::Mode::Dock) && hint(Fit::Dock, L"DOCK", apmode::Mode::Dock) && hint(Fit::Fly, L"FLY THERE", apmode::Mode::Goto));
    }
    // LB held + the right stick's click: offered with the autopilot module, ready when the verb has something to do, in its word
    {
        lbmod::Facts f;
        lbmod::Offer o;
        lbmod::Entry e;
        int groups = 1;
        glyphs::Id modifier = glyphs::LB;
        const auto on = [&](int button) {
            lbmod::Build(f, lbmod::LayerNow(f, presets::Layer(), presets::Effective(presets::FREELANCER, groups), modifier), o);
            return lbmod::ActOf(o, button, e);
        };
        CHECK(!on(glyphs::R3));
        f.autopilot = true;
        CHECK(on(glyphs::R3) && e.act == lbmod::Act::Order && !e.ready);
        f.order = HintOf(Fit::Escort);
        CHECK(on(glyphs::R3) && e.ready && e.word == L"ESCORT" && e.does == apmode::Mode::Escort);
        // engine kill is the layer's only where the flight table does not have it on the same press
        CHECK(!on(glyphs::L3));
        groups = 2;
        CHECK(on(glyphs::L3) && e.act == lbmod::Act::EngineKill && e.ready && e.press == 0);
        modifier = glyphs::R3; // (the layer moved onto the order's button: that one is the hand that holds it)
        CHECK(!on(glyphs::R3) && on(glyphs::X));
    }
    // LB held: the target's parts (the maintainer, 23 Dec 2026): A the next, held the whole ship, X held the part before, its tap the scan;
    // refused with nothing to step through - never the flight's own A; ACE: RB held. A step is the key's own command
    {
        using presets::Action;
        const presets::Table &layer = presets::Layer(), &ace = presets::Effective(presets::ACE, 1);
        CHECK(layer.b[glyphs::A].tap == Action::NextPart && layer.b[glyphs::A].hold == Action::WholeShip);
        CHECK(layer.b[glyphs::X].tap == Action::Scan && layer.b[glyphs::X].hold == Action::PrevPart);
        CHECK(ace.b[glyphs::RB].tap == Action::NextEnemy && ace.b[glyphs::RB].hold == Action::NextPart && ace.b[glyphs::LB].hold == Action::None);
        CHECK(!strcmp(presets::CommandOf(Action::NextPart), "USER_NEXT_SUBTARGET") && !strcmp(presets::CommandOf(Action::PrevPart), "USER_PREV_SUBTARGET") &&
              !presets::CommandOf(Action::WholeShip));
        lbmod::Facts f;
        for (const bool parts : {false, true})
        {
            f.parts = parts;
            lbmod::Offer o;
            const presets::Table now = lbmod::LayerNow(f, layer, presets::Effective(presets::FREELANCER, 1), glyphs::LB);
            CHECK(now.b[glyphs::A].tap == Action::NextPart && now.b[glyphs::A].hold == Action::WholeShip);
            lbmod::Build(f, now, o);
            int seen = 0;
            for (const lbmod::Entry& e : o.entries)
                if (e.act == lbmod::Act::NextPart || e.act == lbmod::Act::PrevPart || e.act == lbmod::Act::WholeShip)
                {
                    ++seen;
                    CHECK(e.ready == parts && e.press == (e.act == lbmod::Act::NextPart ? 0 : 1) && e.button == (e.act == lbmod::Act::PrevPart ? glyphs::X : glyphs::A));
                }
            CHECK(seen == 3);
        }
        // A HOLD THAT COULD DO NOTHING IS NOT WAITED FOR: with parts to step through a tap runs as the button comes up and the hold in its time; with none
        // it runs on the press, by the action's own needs - in the layer (A, X) as on ACE's RB
        static lbmod::Facts now;
        now = lbmod::Facts(), now.target = true;
        CHECK(lbpad::MayAct(Action::Scan, now) && !lbpad::MayAct(Action::PrevPart, now) && lbpad::MayAct(Action::NextEnemy, now) && lbpad::MayAct(Action::Torpedo, now));
        const auto press = [&](glyphs::Id b, bool inLayer, bool parts, int frames, int& at) { // (what ran, the last of it, and in which frame)
            now.parts = parts;
            presets::Dispatcher d;
            Action ran = Action::None;
            for (int f = 0; f < frames + 2; ++f)
            {
                bool down[glyphs::kAllCount] = {};
                down[b] = f < frames, down[glyphs::LB] = inLayer;
                std::vector<presets::Event> ev;
                const presets::Feel feel;
                presets::Input run{inLayer ? presets::Effective(presets::FREELANCER, 1) : ace, down, feel};
                run.layer = inLayer ? &layer : nullptr, run.modifier = glyphs::LB, run.can = [](Action a) { return lbpad::MayAct(a, now); };
                d.Update(1.0f / 60, run, ev);
                for (const presets::Event& e : ev)
                    ran = e.action, at = f;
            }
            return ran;
        };
        int at = -1;
        CHECK(press(glyphs::X, true, true, 6, at) == Action::Scan && at == 6);
        CHECK(press(glyphs::X, true, true, 60, at) == Action::PrevPart && at > 6 && at < 59);
        CHECK(press(glyphs::X, true, false, 6, at) == Action::Scan && at == 0);
        CHECK(press(glyphs::X, true, false, 60, at) == Action::Scan && at == 0);
        CHECK(press(glyphs::A, true, true, 6, at) == Action::NextPart && at == 6);
        CHECK(press(glyphs::A, true, true, 60, at) == Action::WholeShip && at > 6);
        CHECK(press(glyphs::RB, false, true, 6, at) == Action::NextEnemy && at == 6);
        CHECK(press(glyphs::RB, false, true, 60, at) == Action::NextPart && at > 6);
        CHECK(press(glyphs::RB, false, false, 60, at) == Action::NextEnemy && at == 0);
    }

    // names for the log and the HUD
    CHECK(SourceName(Source::Order)[0] == 'o' && SourceName(Source::Own)[1] == 'w' && SourceName(Source::COUNT)[0] == '?');
}
