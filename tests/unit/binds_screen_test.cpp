// The bindings screen's rows, words and hand (modules\hud\src\pages\menus\binds_model.h, binds_hand.h): A on a button listens and ends on
// the list, a button taken asks, SWAP and REPLACE leave no action twice and none lost unsaid, a shipped layout is never changed, nothing
// is copied before something changes, REVERT and CANCEL put everything back, and every action has one row. The rules of a bind are
// bindings_test.cpp's.
#include "test.h"
#include "../../modules/hud/src/pages/menus/binds_hand.h"

#include <set>

namespace
{
using namespace binds;

Desk Fresh(int preset, bool withSlot = true)
{
    Desk d;
    for (int p = 0; p < kShipped; ++p)
        d.shipped[p] = bindings::Flown(p, 1, false, false);
    d.preset = preset;
    if (withSlot)
        d.slot[0] = d.shipped[0], d.has[0] = true;
    return d;
}
Hand OpenOn(int preset, bool withSlot = true)
{
    Hand h;
    Open(h, Fresh(preset, withSlot));
    return h;
}
Action On(const Hand& h, int tab, glyphs::Id b, Press p = Press::Tap) { return bindings::At(Shown(h.now).binds[tab].table, {b, p}); }
Out Press1(Hand& h, void (*set)(Ins&))
{
    Ins in;
    set(in);
    return Step(h, 0.016f, in);
}
void A(Ins& i) { i.accept = true; }
void B(Ins& i) { i.back = true; }
void X(Ins& i) { i.clear = true; }
void Y(Ins& i) { i.more = true; }
void Menu(Ins& i) { i.reset = true; }
void Down(Ins& i) { i.down = 1; }
void Right(Ins& i) { i.across = 1; }
void Left(Ins& i) { i.across = -1; }
void Next(Ins& i) { i.tab = 1; }

// the pad while it listens: everything up for a frame, the button down for a while, up again
void Give(Hand& h, glyphs::Id b)
{
    CHECK(h.box == Box::Listen);
    uikit::Input::PadExtra pad{};
    pad.connected = true;
    Ins in;
    in.raw = &pad;
    Step(h, 0.016f, in);
    const auto hold = [&](bool on)
    {
        if (b == glyphs::LT || b == glyphs::RT)
            (b == glyphs::LT ? pad.lt : pad.rt) = on ? 1.0f : 0.0f;
        else if (b == glyphs::LS || b == glyphs::RS)
            (b == glyphs::LS ? pad.lx : pad.rx) = on ? 1.0f : 0.0f;
        else
            pad.down[b] = on;
    };
    hold(true);
    for (int i = 0; i < 30; ++i)
        Step(h, 0.016f, in);
    hold(false);
    Step(h, 0.016f, in);
}
// A on the action's first button
void To(Hand& h, Action a)
{
    GoTo(h, a);
    Press1(h, A);
}
void MoreLine(Hand& h, Action a, Line line) // its box, on that line
{
    GoTo(h, a, h.cell);
    Press1(h, Y);
    const std::vector<Line> lines = BoxLines(h);
    h.boxRow = static_cast<int>(std::find(lines.begin(), lines.end(), line) - lines.begin());
    CHECK(h.box == Box::More && h.boxRow < static_cast<int>(lines.size()));
}
int Count(const Hand& h, int tab, Action a) { return static_cast<int>(bindings::Places(Shown(h.now).binds[tab], a).size()); }

void TheRows()
{
    std::set<Action> seen;
    for (const Entry& e : kEntries)
    {
        CHECK(seen.insert(e.action).second);
        CHECK(!Word(e.action).empty());
        CHECK(Word(e.action).size() <= 20 && wcslen(Says(e.action)) <= 48 && wcslen(Says(e.action, false)) <= 48); // (a name; one short line or none: OW 2358)
    }
    for (int i = 1; i < static_cast<int>(Action::COUNT); ++i) // (a new action has to be given a row, or a reason here)
        if (const Action a = static_cast<Action>(i); a != Action::Aim && a != Action::Accept)
            CHECK(seen.count(a) == 1);
    std::set<int> labels;
    for (const auto& side : kLabels)
        for (const glyphs::Id b : side)
            CHECK(labels.insert(b).second);
    CHECK(labels.size() == glyphs::COUNT);

    for (const int preset : {0, 1, 3})
    {
        const Desk d = Fresh(preset);
        for (int t = 0; t < kTabs; ++t)
        {
            const std::vector<Row> rows = Rows(d, t);
            CHECK(rows[0].kind == Kind::Option && rows[0].option == kOptLayout); // (the layout leads every tab)
            for (const Row& r : rows)
                CHECK(!r.changed && (r.kind != Kind::Option || t == kTabSlot || r.option == kOptLayout)); // (a fresh copy differs in nothing)
            CHECK(rows.back().kind != Kind::Head);
            for (const Row& r : rows) // (an empty row is never mute: UNBOUND, or how its action is reached)
                if (r.kind == Kind::Act && r.places.empty() && t != kTabLayer)
                    CHECK(r.noButton == ReachedWord(Shown(d), t, r.action, d.layerRuns).empty());
        }
        // whatever a table has is shown on a row, but for what has none by choice
        for (int t = 0; t < bindings::kSections; ++t)
            for (int b = 0; b < glyphs::COUNT; ++b)
                if (const Action a = bindings::At(Shown(d).binds[t].table, {static_cast<glyphs::Id>(b), Press::Tap}); a != Action::None && a != Action::Accept)
                    CHECK(RowOf(Rows(d, t), a) >= 0);
    }
    CHECK(LayerTabWord(Fresh(0).shipped[0]) == L"HOLD LB");
    CHECK(LayerTabWord(Fresh(1).shipped[1]) == L"SECOND LAYER"); // (ACE has none)
    const Desk d = Fresh(0);
    CHECK(ReachedWord(Shown(d), kTabFlight, Action::StrafeUd, true) == L"LEFT STICK" && ReachedWord(Shown(d), kTabFlight, Action::CruiseDisruptor, true) == L"HOLD RB");
    CHECK(ReachedWord(Shown(d), kTabFlight, Action::FireGroup1, true) == L"Y THEN RT" && ReachedWord(Shown(d), kTabAutopilot, Action::StrafeUd, true) == L"AUTOPILOT");
    CHECK(LabelOf(d, kTabFlight, glyphs::LS,Action::None).word == L"Throttle / Strafe");
    CHECK(LabelOf(d, kTabFlight, glyphs::RB, Action::Torpedo).lit && LabelOf(d, kTabFlight, glyphs::RB, Action::Torpedo).word == L"Missile");
    CHECK(LabelOf(d, kTabLayer, glyphs::LB, Action::None).holdsLayer);
}

void NoButtons()
{
    const Desk d = Fresh(0);
    const std::vector<Action> none = NoButton(d, kTabFlight);
    const auto has = [&none](Action a) { return std::find(none.begin(), none.end(), a) != none.end(); };
    CHECK(has(Action::TargetNearest) && has(Action::Goto));
    CHECK(!has(Action::Fire) && !has(Action::FireGroup1) && !has(Action::StrafeUd) && !has(Action::Scan) && !has(Action::CruiseDisruptor));
    Desk noLayer = d;
    noLayer.layerRuns = false;
    const std::vector<Action> more = NoButton(noLayer, kTabFlight);
    CHECK(std::find(more.begin(), more.end(), Action::Scan) != more.end());

    const std::vector<Action> three = {Action::Goto, Action::Hail, Action::Pause};
    CHECK(NoButtonLine({}, 80).empty());
    CHECK(NoButtonLine(three, 80) == L"UNBOUND: PAUSE (HOLD MENU 2 S), GO TO, HAIL");
    for (size_t most = 24; most < 80; ++most)
        CHECK(NoButtonLine(three, most).size() <= most);
    CHECK(NoButtonLine(three, 41) == L"UNBOUND: PAUSE (HOLD MENU 2 S) + 2 MORE");
}

void ShippedIsNeverChanged()
{
    Hand h = OpenOn(presets::FREELANCER, false);
    const Layout shipped = h.now.shipped[0];
    // listening alone copies nothing; the same button again neither
    To(h, Action::Tractor);
    CHECK(h.box == Box::Listen && h.now.preset == presets::FREELANCER);
    Give(h, glyphs::X);
    CHECK(h.box == Box::None && h.said.empty() && !AnyChange(h.now, h.was));
    // a change goes into a copy, said
    Press1(h, A);
    Give(h, glyphs::DU); // the nanobots'
    CHECK(h.box == Box::Taken && !AnyChange(h.now, h.was));
    Press1(h, A); // SWAP
    CHECK(h.box == Box::None && h.now.preset == presets::CUSTOM && h.now.has[0] && h.said.find(L"CUSTOM 1") != std::wstring::npos);
    CHECK(On(h, kTabFlight, glyphs::DU) == Action::Tractor && On(h, kTabFlight, glyphs::X) == Action::Nanobot);
    CHECK(SameLayout(h.now.shipped[0], shipped));
    CHECK(ChangedSlots(h.now, h.was) == 1);

    // a slot whose file does not read is never taken unasked; the slot shown, empty, goes first
    Desk d = Fresh(presets::FREELANCER, false);
    d.unread[0] = true;
    CHECK(FreeSlot(d) == 1);
    d.preset = presets::CUSTOM + 2;
    CHECK(FreeSlot(d) == 2);
    d.preset = presets::FREELANCER, d.has[1] = d.has[2] = true, d.slot[1] = d.slot[2] = d.shipped[1];
    Open(h, d);
    GoTo(h, Action::Mine);
    Press1(h, X);
    CHECK(h.box == Box::Copy && Answers(h)[static_cast<size_t>(h.answer)] == Answer::Cancel);
    Hand other = h;
    Press1(h, A);
    CHECK(h.box == Box::None && !AnyChange(h.now, h.was));
    Press1(other, Left), Press1(other, A); // CUSTOM 3: the edit goes on there
    CHECK(other.now.preset == presets::CUSTOM + 2 && On(other, kTabFlight, glyphs::DR) == Action::None && ChangedSlots(other.now, other.was) == 4);
}

void TakenAsks()
{
    // SWAP, REPLACE, CANCEL; the first place stays the first
    for (const int answer : {0, 1, 2})
    {
        Hand h = OpenOn(presets::CUSTOM);
        To(h, Action::Tractor);
        Give(h, glyphs::DR);
        CHECK(h.box == Box::Taken && Answers(h).size() == 3 && h.answer == 0);
        for (int i = 0; i < answer; ++i)
            Press1(h, Right);
        Press1(h, A);
        CHECK(h.box == Box::None && InHand(h).action == Action::Tractor); // (its row stays in hand)
        CHECK(Count(h, kTabFlight, Action::Tractor) == 1);
        CHECK(On(h, kTabFlight, glyphs::DR) == (answer == 2 ? Action::Mine : Action::Tractor));
        CHECK(On(h, kTabFlight, glyphs::X) == (answer == 0 ? Action::Mine : answer == 1 ? Action::None : Action::Tractor));
        Place first;
        CHECK(bindings::FirstPlace(Shown(h.now).binds[kTabFlight], Action::Tractor, first) && first.btn == (answer == 2 ? glyphs::X : glyphs::DR));
    }
    // a button added has nothing to give in exchange: no SWAP, the focus on CANCEL. The press it gets is chosen on "+"
    Hand h = OpenOn(presets::CUSTOM);
    GoTo(h, Action::Tractor);
    Press1(h, Right), Press1(h, Right);
    Place p;
    CHECK(h.cell == 1 && !PlaceInHand(h, p));
    Press1(h, Y), Press1(h, Right); // HOLD
    CHECK(h.adding == Press::Hold);
    Press1(h, A);
    Give(h, glyphs::RB); // the torpedoes' hold
    CHECK(h.box == Box::Taken && Answers(h)[0] == Answer::Replace && Answers(h)[static_cast<size_t>(h.answer)] == Answer::Cancel);
    Hand other = h;
    Press1(h, A);
    CHECK(On(h, kTabFlight, glyphs::RB, Press::Hold) == Action::Torpedo && Count(h, kTabFlight, Action::Tractor) == 1);
    Press1(other, Left), Press1(other, A);
    CHECK(On(other, kTabFlight, glyphs::RB, Press::Hold) == Action::Tractor && Count(other, kTabFlight, Action::Tractor) == 2 && other.cell == 1);
    // the place put first is the one every prompt finds (presets::Find), wherever it stands among the buttons
    Binds& b = h.now.slot[0].binds[kTabFlight];
    for (const Place q : {Place{glyphs::DL, Press::Double}, Place{glyphs::X, Press::Tap}})
    {
        if (q.btn == glyphs::DL)
            bindings::Put(b, q, Action::Tractor);
        bindings::MakeFirst(b, q);
        glyphs::Id btn = glyphs::COUNT;
        int slot = -1;
        CHECK(presets::Find(b.table, Action::Tractor, btn, slot) && btn == q.btn && slot == static_cast<int>(q.press));
    }
}

void Refusals()
{
    Hand h = OpenOn(presets::CUSTOM);
    To(h, Action::Steer);
    Give(h, glyphs::LS); // the throttle's: the sticks change places
    CHECK(h.box == Box::Taken && Answers(h)[0] == Answer::Swap);
    Press1(h, A);
    CHECK(On(h, kTabFlight, glyphs::LS) == Action::Steer && On(h, kTabFlight, glyphs::RS) == Action::Throttle);
    // the layer's own button in the layer
    h = OpenOn(presets::CUSTOM);
    Press1(h, Next);
    CHECK(h.tab == kTabLayer);
    To(h, Action::Scan);
    Give(h, glyphs::LB);
    CHECK(h.box == Box::None && !h.said.empty() && On(h, kTabLayer, glyphs::X) == Action::Scan);
}

void TheBox()
{
    // toggle: fire asks first
    Hand h = OpenOn(presets::CUSTOM);
    MoreLine(h, Action::Fire, Line::Toggle);
    Press1(h, A);
    CHECK(h.box == Box::Fire && h.answer == 1);
    Press1(h, A); // NO
    CHECK(h.box == Box::More && !Shown(h.now).toggle[static_cast<int>(Action::Fire)]);
    Press1(h, A), Press1(h, Left), Press1(h, A); // YES
    CHECK(h.box == Box::More && Shown(h.now).toggle[static_cast<int>(Action::Fire)]);
    Press1(h, B);
    CHECK(h.box == Box::None && InHand(h).toggled && InHand(h).changed);
    // what is on the throttle's lever runs at full pull: no switch there
    const Desk ace = Fresh(presets::ACE);
    CHECK(!OffersToggle(ace.shipped[1], kTabFlight, Action::Afterburner) && OffersToggle(ace.shipped[1], kTabFlight, Action::Fire));

    // the press of a button: a bind like any other, so one that is taken asks; the box stays
    h = OpenOn(presets::CUSTOM);
    MoreLine(h, Action::Missile, Line::PressType); // RB, its hold the torpedoes'
    Press1(h, Right);
    CHECK(h.box == Box::Taken && Answers(h)[0] == Answer::Swap);
    Press1(h, A);
    CHECK(h.box == Box::More && On(h, kTabFlight, glyphs::RB, Press::Hold) == Action::Missile && On(h, kTabFlight, glyphs::RB) == Action::Torpedo);
    Press1(h, Right); // DOUBLE TAP is free
    CHECK(h.box == Box::More && On(h, kTabFlight, glyphs::RB, Press::Double) == Action::Missile && On(h, kTabFlight, glyphs::RB, Press::Hold) == Action::None);
    Press1(h, B);
    CHECK(h.box == Box::None && InHand(h).action == Action::Missile);

    // the one prompts show
    h = OpenOn(presets::CUSTOM);
    bindings::Put(h.now.slot[0].binds[kTabFlight], {glyphs::DL, Press::Double}, Action::Tractor);
    h.cell = 1;
    MoreLine(h, Action::Tractor, Line::Prompts);
    Press1(h, A);
    Place first;
    CHECK(h.box == Box::More && h.cell == 0 && bindings::FirstPlace(Shown(h.now).binds[kTabFlight], Action::Tractor, first) && first.btn == glyphs::DL);
    // reset, and no box is left behind for the next edit
    MoreLine(h, Action::Tractor, Line::Reset);
    Press1(h, A);
    CHECK(Count(h, kTabFlight, Action::Tractor) == 1 && On(h, kTabFlight, glyphs::X) == Action::Tractor);
    Press1(h, B), Press1(h, X);
    CHECK(h.box == Box::None && Count(h, kTabFlight, Action::Tractor) == 0 && !h.said.empty());
}

void TheMouse()
{
    Hand h = OpenOn(presets::CUSTOM);
    // a name under the pad: its action's row, on that button
    Ins in;
    in.click = true, in.labelAt = glyphs::DR;
    Step(h, 0.016f, in);
    CHECK(h.box == Box::None && InHand(h).action == Action::Mine && h.cell == 0);
    // a click on a row's "+" listens for one more; a click anywhere ends it
    in = {};
    in.click = true, in.rowAt = h.row[kTabFlight], in.cellAt = 1;
    Step(h, 0.016f, in);
    CHECK(h.box == Box::Listen && h.edit.what == Edit::Add);
    in = {};
    in.click = true;
    Step(h, 0.016f, in);
    CHECK(h.box == Box::None && !AnyChange(h.now, h.was));
    // a value's arrow
    in = {};
    in.click = true, in.rowAt = 0, in.arrowAt = 1;
    Step(h, 0.016f, in);
    CHECK(h.now.preset == presets::FREELANCER);
}

void Leaving()
{
    Hand h = OpenOn(presets::CUSTOM);
    CHECK(Press1(h, B).close); // nothing changed: no question
    const auto clearMine = [&h]() { GoTo(h, Action::Mine), Press1(h, X); };
    h = OpenOn(presets::CUSTOM);
    clearMine();
    CHECK(On(h, kTabFlight, glyphs::DR) == Action::None);
    CHECK(!Press1(h, B).close && h.box == Box::Leave);
    CHECK(!Press1(h, B).close && h.box == Box::None); // (B on the question: stays)
    Press1(h, B);
    Hand other = h;
    const Out keep = Press1(h, A);
    CHECK(keep.close && keep.save == 1 && !keep.preset);
    Press1(other, Right);
    const Out revert = Press1(other, A);
    CHECK(revert.close && revert.save == 0 && SameLayout(other.now.slot[0], other.was.slot[0]));
    // the screen gone by itself with a change: the next opening has it, said; on files that changed meanwhile, or after a KEEP, not
    h = OpenOn(presets::CUSTOM);
    clearMine();
    const Hand left = h;
    h = OpenOn(presets::CUSTOM);
    TakeUp(h, left);
    CHECK(AnyChange(h.now, h.was) && On(h, kTabFlight, glyphs::DR) == Action::None && !h.said.empty());
    h = OpenOn(presets::FREELANCER);
    TakeUp(h, left);
    CHECK(!AnyChange(h.now, h.was) && h.said.empty());
    Hand kept = left;
    kept.was = kept.now;
    h = OpenOn(presets::CUSTOM);
    TakeUp(h, kept);
    CHECK(!AnyChange(h.now, h.was) && h.said.empty());
    // undo: asks, puts everything back and stays
    h = OpenOn(presets::CUSTOM);
    clearMine();
    h.tab = kTabSlot, h.row[kTabSlot] = kOptUndo;
    Press1(h, A);
    CHECK(h.box == Box::Sure && Answers(h)[static_cast<size_t>(h.answer)] == Answer::Cancel);
    Press1(h, Left);
    CHECK(!Press1(h, A).close && h.box == Box::None && !AnyChange(h.now, h.was));
    // Menu: the open tab alone, asked first; with nothing to do, said
    h.tab = kTabFlight;
    clearMine();
    Press1(h, Next), Press1(h, Menu);
    CHECK(h.box == Box::None && !h.said.empty() && On(h, kTabFlight, glyphs::DR) == Action::None);
    h.tab = kTabFlight;
    Press1(h, Menu);
    CHECK(h.box == Box::Sure);
    Press1(h, Left), Press1(h, A);
    CHECK(On(h, kTabFlight, glyphs::DR) == Action::Mine && !AnyChange(h.now, h.was));
    // listening that nobody answers changes nothing; with no pad it ends at once and says why
    To(h, Action::Mine);
    uikit::Input::PadExtra pad{};
    pad.connected = true;
    Ins in;
    in.raw = &pad;
    for (int i = 0; i < 2000 && h.box == Box::Listen; ++i)
        Step(h, 0.016f, in);
    CHECK(h.box == Box::None && !AnyChange(h.now, h.was));
    Press1(h, A);
    pad.connected = false;
    Step(h, 0.016f, in);
    CHECK(h.box == Box::None && h.said.find(L"No controller") == 0);
}

void TheLayouts()
{
    Hand h = OpenOn(presets::FREELANCER);
    CHECK(h.row[kTabFlight] == kOptLayout); // (the list opens on it, in every tab the same row)
    Press1(h, Right);
    CHECK(h.now.preset == presets::ACE);
    Press1(h, Right);
    CHECK(h.now.preset == presets::CUSTOM); // (the slot that holds one; 2 is no layout)
    Press1(h, Right);
    CHECK(h.now.preset == presets::FREELANCER);
    Press1(h, Left);
    CHECK(h.now.preset == presets::CUSTOM);
    h.tab = kTabSlot, h.row[kTabSlot] = kOptHold;
    for (int i = 0; i < 40; ++i)
        Press1(h, Right);
    CHECK_NEAR(Shown(h.now).holdTime, bindings::kHoldMax, 1e-4f);
    h.row[kTabSlot] = kOptReset;
    Press1(h, A), Press1(h, Left), Press1(h, A);
    CHECK(SameLayout(Shown(h.now), BaseOf(h.now, Shown(h.now))));
    // a slot that holds none shows what flies, and is not the player's yet
    Desk d = Fresh(presets::CUSTOM + 1);
    CHECK(ReadOnly(d) && SameLayout(Shown(d), d.shipped[0]));
    // another layout's list is another length: every tab still stands on a row
    for (int i = 0; i < 3; ++i)
    {
        Press1(h, Next);
        h.row[h.tab] = 999;
        StepLayout(h, 1);
        for (int t = 0; t < kTabs; ++t)
            CHECK(Rows(h.now, t)[static_cast<size_t>(h.row[t])].kind != Kind::Head);
    }
}
} // namespace

void Test_binds_screen()
{
    TheRows();
    NoButtons();
    ShippedIsNeverChanged();
    TakenAsks();
    Refusals();
    TheBox();
    TheMouse();
    Leaving();
    TheLayouts();
}
