// HUD 2's new model's unit-12 facts (h2\h2_model.h Fin, plan_050 unit 12) from the game: the cruise disruption's run-down and
// its seconds, the items and their losses, the objective's arrival (the banner). The rules (Fill) are pure and game-free; the
// reads (Update, h2_gamefin.cpp) are the game's. Called after h2gamefill::Fill on the same model (h2_reads.cpp, the
// frame's one fill).
// LOSSES come from the game's own "destroyed" events (the client's FCli*Fx::notify event 10 queues the Neural Net's destroyed
// line for the PLAYER's ship only; core\game\equiplost.h feeds them in, by kind) and from the mounts: a destroyed part reads
// health 0 for one frame, then leaves the ship's equipment (seen live, docs\game\ships_equipment.md "Parts destroyed in
// flight"). An event is NAMED when the parts of its class that left the mounts within kMatchS of it are no more than its
// class's events (no read says which item an event is about); else its item stays unnamed (its name unknown). The shield,
// the engine and the thruster are unnamed items of their kind. An item's health is the weapon box's own (h2::Gun::health).
// The weapons box keeps a lost gun's or launcher's row (h2::Weapons::gone): the words it had, at the place it had.
// Fails closed: a read that is missing leaves its fact UNKNOWN. Docked, with another ship, or at a game load the carry
// forgets every loss; a cutscene or a window in flight does not (the parts are still gone after it); a mount that is back is
// no loss.
// THE SPEEDRUN CLOCK is the Speedrun module's post (core\ui\runclock.h), shown while that box says HUD 2 draws it. WHAT THE
// PLAYER TYPES is the game's own chat line (core\game\screens\mpchat_screen.h: read, never written), handed on while HUD 2
// draws who is talking (core\ui\talk.h `core`); on the pad with its letter block's place (core\ui\typeblock.h).
#pragma once
#include "h2/h2_model.h"
#include "hud2_impl.h"
#include "game/screens/reticle_model.h"
#include "ui/runclock.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace h2gamefin
{
constexpr double kMatchS = 1.0; // an event and a mount leaving within this much of each other are the same loss
struct WearRead
{
    uint32_t sub = 0, arch = 0;
    std::wstring name; // the game's name (hudinfo::EquipName), "" unread
    int kind = h2::kItemOther; // h2::ItemKind (kItemGun, kItemLauncher, or a dropper's own: kItemCmDropper, kItemMineDropper)
};
struct Reads
{
    bool flight = false;        // a flight frame (the reticle's facts flying)
    bool docked = false;        // the docked scene (a new hull, a dealer's parts: the losses are the flight's)
    uint32_t loads = 0;         // the game's load count (another count: another flight)
    bool disruptRead = false;
    float disruptShare = 0;     // 1..0 (0: none)
    float disruptSeconds = 0;   // seconds left (0: none)
    bool wearRead = false;      // the mounts read this frame
    std::vector<WearRead> wear;
    bool eventsRead = false;    // the destroyed events are fed (their hooks in place)
    std::vector<int> events;    // this frame's destroyed events, by kind (h2::ItemKind; kItemGun: the gun-class one)
};
// what the game's objective banner showed last (hudinfo.h Banner)
struct Shown
{
    uint32_t seq = 0;
    float age = 0; // seconds since it began to
    std::wstring words;
    bool objective = true;
};
// What stands whether the ship is flown or a menu holds the pad (the target picker, the wheel): the run's clock and the line
// the player types
struct Hands
{
    runclock::Box run;          // (its `core` and `on`: read and shown)
    bool typingRead = false;    // the game's chat line read
    bool typingOpen = false, typingTo = false; // open; its receiver is the player's to choose (multiplayer)
    std::wstring typingWord, typingText;
    int typingCaret = 0;
    bool letters = false;       // the pad's letter block stands, its keys' and pills' box (shares of the screen)
    float lettersBox[4] = {};
};
struct Carry
{
    uint32_t ship = 0; // the ship the items are carried for (own.ship_key; 0 none)
    struct Seen
    {
        uint32_t sub = 0, arch = 0;
        std::wstring name;
        int kind = h2::kItemOther;
        bool gone = false; // left the mounts
        double goneAt = 0;
        bool lost = false; // a destroyed event matched it
        double lostAt = 0;
        bool whole = false; // its health has been over 0 on this flight
        // its row of the weapons box while it was mounted (h2::Weapons guns or launchers, by its sub): its words and marks
        h2::LostWeapon row;
    };
    uint32_t loads = 0;
    std::vector<Seen> seen;
    struct Event
    {
        int kind = 0;
        double at = 0;
        bool matched = false;
    };
    std::vector<Event> events; // this flight's destroyed events
    unsigned lostSeq = 0;      // (the reads' own place in the events, equiplost::Since)
    bool lostFirst = true;
    std::wstring obj;          // the objective shown last ("": none since the load)
    Shown shown;               // the banner's last showing
    double shownAt = -1;       // ... when it began (-1 none)
    int shownKind = 0;
    // a gun's "it can shoot toward the target" (h2::Gun::bears) as shown: another answer once it has stood kBearS, so a target
    // on an arc's edge does not flicker
    static constexpr double kBearS = 0.2;
    struct Bear
    {
        uint32_t sub = 0;
        bool shown = false, next = false;
        double since = 0;
    };
    std::vector<Bear> bears;
    bool Bears(uint32_t sub, bool now, double t)
    {
        for (Bear& b : bears)
            if (b.sub == sub)
            {
                if (now != b.next)
                    b.next = now, b.since = t;
                if (b.next != b.shown && (t - b.since >= kBearS || t < b.since))
                    b.shown = b.next;
                return b.shown;
            }
        bears.push_back({sub, now, now, t});
        return now;
    }
};
// the flight is over: its items and their losses forgotten (not the objective: a base's rooms show theirs)
inline void FlightOver(Carry& c) { c.ship = 0, c.seen.clear(), c.events.clear(), c.bears.clear(); }

inline void Fill(const Reads& x, double t, Carry& c, h2::Model& out)
{
    h2::Fin& f = out.fin;
    out.weapons.gone.clear();
    if (x.docked || x.loads != c.loads)
        FlightOver(c), c.loads = x.loads;
    if (!x.flight)
        return;
    // ---- the cruise disruption (its seconds into own.cruise_seconds, which h2gamefill leaves unknown in a disruption)
    if (x.disruptRead)
    {
        if (x.disruptShare > 0 && std::isfinite(x.disruptShare))
        {
            f.disrupt.Set(std::min(1.0f, x.disruptShare));
            if (x.disruptSeconds > 0 && std::isfinite(x.disruptSeconds))
                out.own.cruiseSeconds.Set(x.disruptSeconds);
        }
        else
            f.disrupt.SetNone();
    }
    // ---- the items and their losses
    const uint32_t ship = out.own.shipKey.Has() ? out.own.shipKey.v : 0;
    if (x.wearRead)
    {
        if (ship != c.ship)
            c.ship = ship, c.seen.clear(), c.events.clear();
        for (Carry::Seen& s : c.seen) // (a mount seen before and not read now: gone)
        {
            bool here = false;
            for (const WearRead& w : x.wear)
                here = here || (w.sub == s.sub && w.arch == s.arch);
            if (!here && !s.gone)
                s.gone = true, s.goneAt = t;
            else if (here && s.gone) // (back: no loss, or one mended)
                s.gone = s.lost = false;
        }
        for (const WearRead& w : x.wear)
        {
            bool known = false;
            for (const Carry::Seen& s : c.seen)
                known = known || (s.sub == w.sub && s.arch == w.arch);
            if (!known)
            {
                Carry::Seen s;
                s.sub = w.sub, s.arch = w.arch, s.name = w.name, s.kind = w.kind;
                c.seen.push_back(s);
            }
        }
        // each mounted one's row as the weapons box has it now (its words may be read a frame late; its group may change) - not
        // in its last frame, at health 0: the game's weapon list has dropped it by then and its group reads none
        for (Carry::Seen& s : c.seen)
        {
            if (s.gone)
                continue;
            const int sub = static_cast<int>(s.sub);
            s.row.sub.Set(sub);
            // (health 0 is a weapon shot off in this flight alone: one that never read more since it began is no loss, its health not known)
            const auto seen = [&](auto& w) {
                if (w.sub.Has() && w.sub.v == sub && w.health.Has())
                    (s.whole = s.whole || w.health.v > 0) ? void() : w.health.Clear();
            };
            for (h2::Gun& g : out.weapons.guns)
                seen(g);
            for (h2::Launcher& l : out.weapons.launchers)
                seen(l);
            for (const h2::Gun& g : out.weapons.guns)
                if (g.sub.Has() && g.sub.v == sub && !(g.health.Has() && g.health.v <= 0))
                {
                    s.row.launcher.Set(false), s.row.group = g.group, s.row.kind.SetNone();
                    if (g.name.Has() && !(s.row.name == g.name))
                        s.row.name = g.name;
                    if (g.arcRight.Has() && g.arcLeft.Has())
                        s.row.turret.Set(h2::GunTurret(g));
                }
            for (const h2::Launcher& l : out.weapons.launchers)
                if (l.sub.Has() && l.sub.v == sub && !(l.health.Has() && l.health.v <= 0))
                {
                    s.row.launcher.Set(true), s.row.kind = l.kind, s.row.group.SetNone(), s.row.rounds = l.rounds;
                    if (l.munition.Has() && !(s.row.name == l.munition))
                        s.row.name = l.munition;
                }
        }
    }
    if (x.eventsRead)
        for (int k : x.events)
            c.events.push_back({k, t, false});
    // an event matches a mount of its class gone within kMatchS of it (the gun class: a gun or a launcher; a dropper's its
    // own) when no more of them are gone than events say so (two guns shot off at once: two events, both named); more gone
    // than events: which one is not known - it stays unmatched (an unnamed loss)
    auto ofClass = [](int kind, int event) {
        return event == h2::kItemGun ? kind == h2::kItemGun || kind == h2::kItemLauncher : kind == event;
    };
    for (Carry::Event& e : c.events)
    {
        if (e.matched || (e.kind != h2::kItemGun && e.kind != h2::kItemCmDropper && e.kind != h2::kItemMineDropper))
            continue;
        Carry::Seen* first = nullptr;
        int gone = 0, said = 0;
        for (Carry::Seen& s : c.seen)
            if (s.gone && !s.lost && ofClass(s.kind, e.kind) && fabs(s.goneAt - e.at) <= kMatchS)
                first = first ? first : &s, ++gone;
        for (const Carry::Event& o : c.events)
            said += !o.matched && o.kind == e.kind && fabs(o.at - e.at) <= kMatchS;
        if (gone > 0 && gone <= said)
            first->lost = true, first->lostAt = e.at, e.matched = true;
    }
    // the weapons box's lost rows: each at the place it had, the lost ones before it counted in
    {
        int at[2] = {0, 0};
        for (const Carry::Seen& s : c.seen)
        {
            if (!s.row.launcher.Has() || (s.gone && !s.lost))
                continue;
            int& i = at[s.row.launcher.v ? 1 : 0];
            if (s.lost)
            {
                out.weapons.gone.push_back(s.row);
                h2::LostWeapon& lost = out.weapons.gone.back();
                lost.at.Set(i);
                // (a launcher's rounds are the cargo's, all of one munition one stack: another launcher that still fires them
                // counts them on; none does: as many as there were when it broke)
                for (const h2::Launcher& l : out.weapons.launchers)
                    if (lost.launcher.v && l.munition.Has() && l.munition == lost.name && l.rounds.Has() && !(l.health.Has() && l.health.v <= 0))
                        lost.rounds = l.rounds;
            }
            ++i;
        }
    }
    if (x.wearRead || x.eventsRead)
    {
        for (const Carry::Seen& s : c.seen)
        {
            if (s.gone && !s.lost)
                continue; // (gone with no event: not called a loss)
            h2::Gear it;
            it.id.Set(s.arch), it.sub.Set(static_cast<int>(s.sub)), it.kind.Set(s.kind);
            if (!s.name.empty())
                it.name.Set(s.name);
            it.lost.Set(s.lost);
            if (s.lost)
                it.lostAge.Set(static_cast<float>(t - s.lostAt)), it.health.Set(0.0f);
            else // (the row's own read: h2::Gun::health, h2::Launcher::health)
            {
                it.lostAge.SetNone();
                for (const h2::Gun& g : out.weapons.guns)
                    if (g.sub.Has() && g.sub.v == it.sub.v)
                        it.health = g.health;
                for (const h2::Launcher& l : out.weapons.launchers)
                    if (l.sub.Has() && l.sub.v == it.sub.v)
                        it.health = l.health;
            }
            f.items.push_back(it);
        }
        // the events no mount matched (yet, or ever: the other kinds): unnamed losses of their kind, while within the match
        // window a gun-class one may still be named - it shows unnamed meanwhile
        for (const Carry::Event& e : c.events)
            if (!e.matched)
            {
                h2::Gear it;
                it.kind.Set(e.kind), it.lost.Set(true), it.lostAge.Set(static_cast<float>(t - e.at));
                f.items.push_back(it);
                // (with its generator off the ship the game reads no shield, as with none fitted - ships_equipment.md: here it is
                // the one that was destroyed, down for as long as the flight lasts)
                if (e.kind == h2::kItemShield && !(out.own.shield.Has() && out.own.shield.v > 0))
                    out.own.shield.Set(0), out.own.shieldState.Set(h2::kShieldRebuilding);
            }
    }
}
// THE OBJECTIVE'S ARRIVAL, in flight and in a base's rooms: HUD 2 says what the game's banner says, each time the game shows it (that one hidden:
// hudvis.h). New is one other than the last shown; the first after a load is the one that stood. `held`: a page stands over its place - the game
// holds the banner back too and shows it again after it (hudvis.h HoldLines), so what was cut short is over
inline void Objective(const Shown& x, bool held, double t, Carry& c, h2::Model& out)
{
    h2::Fin& f = out.fin;
    constexpr float kNow = 1; // (one seen later than this is over or cut short: taken in as shown, after a load or a page)
    if (x.seq != c.shown.seq && !held && x.age > kNow)
        c.shown.seq = x.seq;
    else if (x.seq != c.shown.seq && !held)
    {
        c.shownKind = !x.objective ? h2::kObjectiveNone : c.obj.empty() || x.words == c.obj ? h2::kObjectiveAgain : h2::kObjectiveNew;
        c.shown = x, c.shownAt = t - x.age;
        if (x.objective)
            c.obj = x.words;
    }
    if (held)
        c.shownAt = -1;
    f.objectiveKind.Set(c.shownKind), f.objectiveSeq.Set(static_cast<int>(c.shown.seq));
    c.shown.words.empty() ? f.objective.SetNone() : f.objective.Set(c.shown.words);
    c.shownAt >= 0 && t >= c.shownAt ? f.objectiveAge.Set(static_cast<float>(t - c.shownAt)) : f.objectiveAge.SetNone();
}
inline void Fill(const Hands& x, h2::Model& out)
{
    h2::Fin& f = out.fin;
    // ---- the speedrun clock
    if (x.run.core && x.run.on)
    {
        f.runTime.Set(static_cast<float>(x.run.ms) / 1000), f.runSplit.Set(x.run.split);
        if (x.run.hasDelta)
            f.runDelta.Set(static_cast<float>(x.run.deltaMs) / 1000);
        else
            f.runDelta.SetNone();
    }
    else
        f.runTime.SetNone(), f.runSplit.SetNone(), f.runDelta.SetNone();
    // ---- what the player types
    h2::Typing& y = out.edges.typing;
    y = h2::Typing();
    if (x.typingRead)
    {
        y.open.Set(x.typingOpen);
        if (x.typingOpen)
        {
            y.text.Set(x.typingText), y.caret.Set(x.typingCaret);
            if (x.typingTo)
                y.to.Set(x.typingWord);
            else
                y.to.SetNone();
        }
        if (x.typingOpen && x.letters)
            y.x0.Set(x.lettersBox[0]), y.y0.Set(x.lettersBox[1]), y.x1.Set(x.lettersBox[2]), y.y1.Set(x.lettersBox[3]);
        else
            y.x0.SetNone(), y.y0.SetNone(), y.x1.SetNone(), y.y1.SetNone();
        // its keys, the game's own for its chat line (as chatline_view.cpp KeyRow names them); beside the letter block none:
        // the block's pills say the pad's (core\ui\typeblock.h)
        for (h2::Binding* b : {&y.send, &y.close})
            b->glyph.SetNone(), b->key.SetNone(), b->hold.SetNone();
        if (x.typingOpen && !x.letters)
            y.send.key.Set(L"ENTER"), y.close.key.Set(L"ESC");
    }
}

// The game's reads, then Fill (h2_gamefin.cpp): `t` the model's clock (the given's)
void Update(const hud2::Model& m, const reticlemodel::Model& r, double t, Carry& c, h2::Model& out);
// ... Objective alone, in a base's rooms
void Banner(double t, bool held, Carry& c, h2::Model& out);
} // namespace h2gamefin
