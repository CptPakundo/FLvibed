// What a flight will show, known before there is one: a made-up flight (h2\h2_text.h's format) in EVERY situation the HUD knows
// (Every, the one list of them), each built into one frame by the looks worker before any first frame of a flight
// (h2_making.cpp Make: while the game loads, or as the HUD is switched on or set up anew), so the letters, sheets and pictures a
// flight needs stand in the atlas before they are asked for. NEVER SHOWN: its frame is thrown away, only the atlas is kept.
// Every panel, a damaged gun, launcher and dropper (their signal's look, a weapons row's health meter: h2\h2_panels_weapons.cpp,
// h2_damage.h), every warning at its gauge, a missile homing, and somebody speaking as a new objective comes (so the Neural
// Net panel announces it in its large letters), the fight once more at the keyboard (the list's filter tabs, the mode bar's names: Every); its names
// the alphabet, its numbers every digit. A fact it
// lacks costs only a letter made later; a whole FACE of letters that a stored scene shows and these do not fails the decisions
// check (tools\bench\flight\decisions.cpp; lane.ps1 verify). Pure (tests and lint: no game header).
#pragma once
#include "h2/h2_buttonnames.h"
#include "h2/h2_situation.h"
#include "h2/h2_text.h"
#include "ui/lbmod.h" // (kActs)
#include "ui/subsbox.h" // (PxOf: the subtitles' px, the module's rule)

#include <algorithm>
#include <cmath>
#include <string>

namespace h2ahead
{
inline constexpr const char* kFight = R"(
own.hull = 0.18
own.shield = 0.23
own.shield_state = 0
own.hull_max = 1500
own.shield_max = 1200
own.speed = 82
own.speed_unit = "m/s"
own.throttle = 0.75
own.engine = 0
own.boost = 1
own.power = 0.86
target.id = 4
target.name = "Abcdefghijklm"
target.cls = "FREIGHTER"
target.faction = "BOUNTY HUNTERS"
target.attitude = 1
target.level = 19
target.shield = 0.3
target.hull = 0.74
target.range = 427
target.closing = 85
contacts[0].id = 4
contacts[0].name = "ABCDEFGHI"
contacts[0].range = 1980
contacts[0].attitude = 1
contacts[0].firing = true
contacts[0].hitting = true
contacts[0].missiles = 1
contacts[0].arrival = 4
contacts[0].kind = 0
contacts[0].shield = 0.31
contacts[0].hull = 0.74
contacts[1].id = 5
contacts[1].name = "JKLMNOPQR"
contacts[1].range = 346
contacts[1].attitude = 0
contacts[1].firing = true
contacts[1].hitting = false
contacts[1].missiles = 0
contacts[1].arrival = 3
contacts[1].kind = 0
contacts[1].shield = 1
contacts[1].hull = 1
contacts[2].id = 6
contacts[2].name = "STUVWXYZ-."
contacts[2].range = 757
contacts[2].attitude = 2
contacts[2].firing = false
contacts[2].hitting = false
contacts[2].missiles = 0
contacts[2].arrival = 2
contacts[2].kind = 0
contacts[2].shield = none
contacts[2].hull = 0.5
allies[0].id = 14
allies[0].name = "A"
allies[0].attitude = 2
allies[0].shield = 0.5
allies[0].hull = 0.5
allies[0].foe = "ABCDEFGHIabcdefghi"
allies[1].id = 15
allies[1].name = "B"
allies[1].attitude = 2
allies[1].shield = none
allies[1].hull = 0.5
allies[1].foe = "JKLMNOPQRjklmnopqr"
allies[2].id = 16
allies[2].name = "C"
allies[2].attitude = 0
allies[2].shield = 1
allies[2].hull = 1
allies[2].foe = "STUVWXYZ-.stuvwxyz"
hostiles = 6
threats.radius = 12
threats.bodies[0].id = 4
threats.bodies[0].ship = true
threats.bodies[0].firing = true
threats.bodies[0].hits = 1
threats.bodies[0].reach = 600
threats.bodies[0].pos.x = 128
threats.bodies[0].pos.y = 17
threats.bodies[0].pos.z = 153
threats.bodies[1].id = 5
threats.bodies[1].ship = true
threats.bodies[1].pos.x = -113
threats.bodies[1].pos.y = -35
threats.bodies[1].pos.z = -161
threats.shots[0].serial = 1
threats.shots[0].owner = 4
threats.shots[0].kind = 1
threats.shots[0].homing = true
threats.shots[0].pos.x = 90
threats.shots[0].pos.y = 12
threats.shots[0].pos.z = 108
threats.shots[0].tti = 3.4
threats.shots[1].serial = 2
threats.shots[1].owner = 4
threats.shots[1].kind = 0
threats.shots[1].pos.x = 64
threats.shots[1].pos.y = 8
threats.shots[1].pos.z = 76
threats.shots[1].vel.x = -380
threats.shots[1].vel.y = -50
threats.shots[1].vel.z = -450
weapons.guns[0].name = "Abcdefghijklm"
weapons.guns[0].group = 1
weapons.guns[0].ready = true
weapons.guns[1].name = "Nopqrstuvwxyz"
weapons.guns[1].group = 2
weapons.guns[1].ready = true
weapons.guns[1].health = 0.18
weapons.active = 1
weapons.launchers[0].kind = 0
weapons.launchers[0].munition = "BCDFGHJKLMNP"
weapons.launchers[0].rounds = 49
weapons.launchers[0].ready = true
weapons.launchers[0].health = 0.5
weapons.launchers[1].kind = 2
weapons.launchers[1].rounds = 35
weapons.launchers[1].health = 0.5
weapons.launchers[2].kind = 3
weapons.launchers[2].rounds = 17
weapons.launchers[3].kind = 4
weapons.launchers[3].munition = "QRSTVWXYZ"
weapons.launchers[3].rounds = 68
weapons.launchers[3].ready = true
weapons.reach = 600
supplies.nano = 13
supplies.batt = 40
supplies.cm = 25
supplies.mines = 67
situation.combat = true
edges.ship.name = "Abcdefghijklm"
edges.ship.cls = "Nopqrstuvwxyz"
edges.nn.news = true
edges.nn.objective = "Abcdefghijklm nopqrstuvwxyz"
edges.nn.where = "Abcdefghijklm Nopqrstuvwxyz"
edges.nn.time = "TIME 1:42"
fin.objective = "Abcdefghijklm nopqrstuvwxyz"
fin.objective_age = 1
edges.spoken[0].who = "Abcdefghijklm"
edges.spoken[0].text = "Nopqrstuvwxyz"
edges.spoken[0].age = 1
edges.spoken[0].live = 10
edges.warnings[0].kind = 0
edges.warnings[0].out = false
edges.warnings[0].left = 2.4
edges.warnings[1].kind = 1
edges.warnings[1].out = false
edges.warnings[1].left = 2.4
edges.warnings[2].kind = 2
edges.warnings[2].out = false
edges.warnings[2].left = 2.4
edges.gauge[0].since = 0.5
edges.gauge[1].since = 0.5
edges.gauge[2].since = 0.5
edges.gauge[3].since = 0.5
edges.gauge[4].since = 0.5
edges.notes[0].kind = 5
edges.notes[0].detail = "Abcdefghijklm"
edges.notes[0].left = 2
edges.notes[1].kind = 8
edges.notes[1].detail = "Nopqrstuvwxyz"
edges.notes[1].left = 2
edges.notes[2].kind = 9
edges.notes[2].left = 2
edges.nn.request = true
aim.x = 0.5
aim.y = 0.5
aim.tx = 0.62
aim.ty = 0.36
aim.tr = 0.035
aim.leads[0].id = 4
aim.leads[0].x = 0.595
aim.leads[0].y = 0.385
aim.leads[0].target = true
aim.leads[0].cls = 1
)";

// The situations a flight can be in: all the rule gives (h2\h2_situation.h SituationOf)
inline constexpr int kSituations[] = {h2::kSitCombat, h2::kSitDanger, h2::kSitCalm};
// ... and those it never gives (a panel's own light or the wheel: h2_house.h Sit). Each situation stands in one of the two: a new one
// does not compile until it is said which
inline constexpr int kNoFlights[] = {h2::kSitAutopilot, h2::kSitTravel, h2::kSitScanned, h2::kSitDamage, h2::kSitGood, h2::kSitNews};
constexpr bool EachOnce()
{
    int times[h2::kSits] = {};
    for (const int s : kSituations)
        ++times[s];
    for (const int s : kNoFlights)
        ++times[s];
    for (const int n : times)
        if (n != 1)
            return false;
    return true;
}
static_assert(EachOnce(), "a situation of h2_house.h Sit is in neither list, or in both");

// The flight in one of them, for the screen, the house, the size and the ship of `as`. Its FACTS make the situation, as in the
// game: the rule reads them, and one that reads another situation in them fails (`err`), so a sign added to the rule is met here
inline bool Flight(int situation, const h2::Model& as, h2::Model& out, std::string& err)
{
    out = h2::Model();
    if (!h2text::Read(kFight, out, err))
        return false;
    out.given = as.given, out.given.scene = h2::kSceneFlight, out.given.t = 1, out.own.shipKey = as.own.shipKey;
    if (situation != h2::kSitCombat) // (nobody fires)
    {
        for (h2::Contact& c : out.contacts)
            c.firing.Set(false), c.hitting.Set(false);
        for (h2::ThreatBody& b : out.threats.bodies)
            b.firing.Set(false), b.hits.Set(0);
    }
    if (situation == h2::kSitCalm) // (nobody there: what a fight hides stands - the own ship's name and class, in the card's place;
                                   // and the engine in reverse, the arch's longest words, which its row sets smaller: the others' stand in the fights)
        // (... and the contact list awake, h2_wake.h: its header's words)
        out.awake.on.Set(true), out.awake.rows.assign(1, out.contacts[0]), out.awake.rows[0].attitude.Set(h2::kNeutral), out.allies.clear(),
            out.own.engine.Set(h2::kEngReverse), out.target = h2::Target(), out.contacts.clear(), out.threats = h2::Threats(), out.hostiles.Set(0), out.situation.combat.Set(false);
    h2::SitCarry none;
    out.given.situation = h2::SituationOf(out, none);
    if (out.given.situation != situation)
        return err = "its facts for situation " + std::to_string(situation) + " are read as " + std::to_string(out.given.situation) + ": " + none.why, false;
    // the subtitles (h2\h2_subs.cpp): a line at the player's size on this screen (`as`' subs.size, the module's setting:
    // core\ui\subsbox.h; none told, none made - another size, the stack fit's or a long line's smaller letters are made when
    // first drawn), its name and its text the alphabet. One size, not all five: those took a flight's atlas at 1920x1080 from
    // 1482 to 1913 of its 2048 texel rows (12 Dec 2026)
    const float H = static_cast<float>(std::max(1, out.given.H)), W = static_cast<float>(std::max(1, out.given.W));
    if (as.subs.size.Has() && as.subs.size.v > 0)
    {
        const float px = static_cast<float>(subsbox::PxOf(H, as.subs.size.v));
        h2::SubLine l;
        l.rgb.Set(0xFFFFFFu), l.x.Set(W / 2), l.px.Set(px), l.age.Set(1.0f);
        l.top.Set(H / 2 - px), l.bottom.Set(H / 2 + px);
        h2::SubRow r;
        r.text.Set(L"Abcdefghijklm: nopqrstuvwxyz NOPQRSTUVWXYZ 0123456789.,'?!-"), r.name.Set(15), r.y.Set(H / 2);
        l.rows.push_back(r);
        out.subs.lines.push_back(l);
    }
    return true;
}
// Every one of them handed to `build` (bool(const h2::Model&, std::string& err)), which makes them in ONE frame, one after the
// other, so one atlas holds the letters of all; false: the first that failed, `err` why
template <class Build> bool Every(const h2::Model& as, Build build, std::string& err)
{
    h2::Model m;
    for (const int situation : kSituations)
        if (!Flight(situation, as, m, err) || !build(m, err))
            return false;
    // (and the fight with names so long that the target list writes them a step smaller - h2\h2_panels_list.cpp Gives -: the alphabet at
    // that size, in the held row's voice and in a row's)
    if (!Flight(h2::kSitCombat, as, m, err))
        return false;
    for (h2::Contact& c : m.contacts)
        c.name.Set(L"ABCDEFGHI JKLMNOPQR STUVWXYZ abcdefghi jklmnopqr stuvwxyz 0123456789 .,'- ABCDEFGHI JKLMNOPQR STUVWXYZ");
    if (!build(m, err))
        return false;
    // (and the fight at the keyboard and mouse: the list's filter tabs, their names at the size the row lets them, under the
    // text floor where it is narrow - h2\h2_panels_list.cpp TabNamePx; the device a fact the pad's flights above leave unknown; and
    // the mode bar, its names in their small row - h2\h2_iconcell.h, the role "Icon name" - the alphabet, no picture, no key)
    if (!Flight(h2::kSitCombat, as, m, err))
        return false;
    m.input.device.Set(h2::kDeviceKeys), m.filter.Set(h2::kFilterImportant);
    h2::Maneuver bar;
    bar.op.Set(h2::kManAutopilot), bar.word.Set(L"ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789"), bar.on.Set(false), bar.possible.Set(true);
    m.edges.maneuvers.push_back(bar);
    for (int i = 0; i < h2::kNnWindows; ++i) // (the Neural Net's windows: their own words, under the text floor's rule and not the bar's)
    {
        h2::NnWindow w;
        w.tab.Set(i), w.word.Set(h2::NnTabWord(i)), w.key.glyph.SetNone(), w.key.key.Set(L"F" + std::to_wstring(5 + i));
        m.edges.nn.windows.push_back(w);
    }
    if (!build(m, err))
        return false;
    // (and the fight with a pad while LB is held: the words beside its buttons, all at the one size of a button's sign - core\game\signsize.h -, a
    // prompt's and the LB layer's, the alphabet)
    if (!Flight(h2::kSitCombat, as, m, err))
        return false;
    m.input.device.Set(h2::kDevicePad), m.input.family.Set(0);
    m.input.fire.glyph.Set(7), m.input.launch.glyph.Set(5), m.input.torpedo.glyph.Set(5), m.input.torpedo.hold.Set(true); // (the weapon rows' key column: RT, RB)
    const wchar_t* const words[] = {L"ABCDEFGHIJKLM", L"NOPQRSTUVWXYZ", L"0123456789 -"};
    for (int i = 0; i < 2; ++i)
    {
        h2::Prompt p;
        p.key.glyph.Set(i), p.key.key.SetNone(), p.key.hold.Set(i == 0), p.word.Set(words[i]), p.lane.Set(i);
        m.edges.prompts.push_back(p);
    }
    if (!build(m, err))
        return false;
    m.pad.on.Set(true), m.pad.held.Set(true), m.pad.shown.Set(true), m.pad.set.Set(1);
    m.pad.torpedoChord.Set(true);
    for (int act = 0; act < lbmod::kActs; ++act) // (every action the layer knows: whichever drawer or row it stands in)
    {
        h2::LbEntry x;
        x.act.Set(act), x.button.Set(act % 4), x.ready.Set(true), x.word.Set(words[act % 3]), x.icon.SetNone();
        m.pad.entries.push_back(x);
    }
    if (!build(m, err))
        return false;
    // (and a weapon's name too long for its row, which stands smaller - h2_panels_weapons.cpp RowsLines, kLongNames -: one longer than any size brings
    // onto its line asks each of them)
    {
        h2::Model longName = m;
        longName.weapons.guns[0].name.Set(L"Abcdef Ghijkl Mnopqr Stuvwx Yz ABCDE FGHIJ KLMNO PQRST UVWXYZ 01234 56789 .-");
        if (!build(longName, err))
            return false;
    }
    // (and at Large, whose weapon rows stand at any size from Normal's to Large's, by their longest word - h2_panels_weapons.cpp RowUnit -: the
    // alphabet once for each length such a word has, so whichever size the ship's own names ask for has its letters)
    constexpr wchar_t kLongest[] = L"Abcdefghijklmn";
    const wchar_t* const short_[] = {L"Abcdef Ghijkl", L"Mnopqr Stuvwx", L"Yz ABCD EFGHI", L"JKLMN OPQRST", L"UVWXYZ 01234 56789 .-"}; // (the two guns' and three launchers')
    for (size_t half = 12; m.given.hudSize == 2 && half < 2 * std::size(kLongest); ++half) // (by half a letter: an "i")
    {
        size_t at = 0;
        for (h2::Gun& g : m.weapons.guns)
            g.name.Set(short_[at++ % std::size(short_)]);
        for (h2::Launcher& l : m.weapons.launchers)
            l.munition.Set(short_[at++ % std::size(short_)]);
        m.weapons.launchers.back().munition.Set(std::wstring(kLongest, half / 2) + (half % 2 ? L"i" : L""));
        if (!build(m, err))
            return false;
    }
    return true;
}
} // namespace h2ahead
