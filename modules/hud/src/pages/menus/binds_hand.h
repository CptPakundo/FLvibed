// FLvibed - the hand on the bindings screen (docs\design\controller.md U33): one frame's presses of the pad, the keys or the mouse move it
// over the list, take a button for an action and change the layouts (binds_model.h Desk). A on one of a row's buttons listens at once and
// ends on the list. Every edit goes through one door (Commit), in memory until KEEP; REVERT puts back what the screen opened with.
// A shipped layout is never changed: an edit made on one goes into a copy, said. No bind is made twice or lost unsaid: a taken button asks.
// Pure: what the game has to do is in the answer (Out). Unit test: tests\unit\binds_screen_test.cpp.
#pragma once
#include "binds_model.h"
#include "ui/bindcapture.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace binds
{
enum class Box : int
{
    None,
    Listen, // no box: the row's cell waits for the button
    More,   // the action's: the press, toggle, what prompts show, reset
    Taken,  // SWAP / REPLACE / CANCEL
    Fire,   // fire on one press? asked each time it is switched on
    Copy,   // which slot takes a copy: asked for, or every slot holds one
    Sure,   // a reset, or undo: asks first
    Leave,  // KEEP / REVERT
};
// The lines of an action's box
enum class Line : int
{
    PressType, // left / right: the press of the button in hand, or of the one to be added
    Toggle,
    Prompts, // show this button in prompts
    Reset,
};
enum class Answer : int
{
    Swap,
    Replace,
    Cancel,
    Yes,
    No,
    Slot1,
    Slot2,
    Slot3,
    Keep,
    Revert,
};

// One edit of the layout shown (Commit)
struct Edit
{
    enum What : int
    {
        None,
        Change,  // `action` from `from` to `to`; `swap`: what stands at `to` goes to `from`, else it loses the place
        Add,     // `action` at `to`; what stands there loses the place
        Clear,   // `from`
        First,   // `from` is what the prompts show
        Toggle,  // `action`, on or off
        Time,    // `option` one step `dir` on
        ResetAction,
        ResetTab,
        ResetAll,
        Undo, // everything since the screen opened: no layout of its own (no copy is made for it)
    };
    What what = None;
    Action action = Action::None;
    Place from, to;
    bool swap = false;
    int option = 0, dir = 0;
};

// One frame. The steps are repeated presses already (the list's one repeat rule); a mouse names what it clicked
struct Ins
{
    int down = 0, across = 0; // rows; -1 left, 1 right
    int tab = 0;              // -1 LB, 1 RB
    bool accept = false, clear = false, more = false, reset = false, back = false; // A, X, Y, Menu, B (Enter, Delete, Home, End, Esc)
    bool escape = false;      // Esc, or a click beside the box: with the same button and the time, the ways out of listening
    const uikit::Input::PadExtra* raw = nullptr; // the pad as it is, for listening
    // the mouse: what it points at (-1 none) and clicked this frame
    int tabAt = -1, rowAt = -1, cellAt = -1, arrowAt = 0 /* a value's arrow: -1 left, 1 right */, labelAt = -1 /* a glyphs::Id */, boxAt = -1, answerAt = -1;
    bool moved = false, click = false;
};
struct Out
{
    bool close = false;
    unsigned save = 0;   // the slots to write, a bit each
    bool preset = false; // the layout flown changed: Desk::preset is the setting's new value
};

struct Hand
{
    Desk now, was; // was: as the screen opened
    int tab = kTabFlight;
    int row[kTabs] = {};
    int cell = 0; // the button in hand on the row in hand: one of its places, or the "+" after them
    Box box = Box::None;
    Box over = Box::None;          // what a question stands over: None the list, More the action's box
    int boxRow = 0;                // the line in hand in the action's box; it stays while a question stands over it
    int answer = 0;                // a question's answer in focus
    Action subject = Action::None; // the action the box is about
    Press adding = Press::Tap;     // the press a button added gets (More, on "+")
    bindcapture::Capture capture;
    Edit edit;        // what a question is about: done on its yes
    std::wstring said; // the last thing to tell, until the next press
    bool partly = false; // a KEEP wrote some slots and not all: `was` holds those as written, so an undo is of the rest
};

// ---------------------------------------------------------------- where the hand is
inline int FirstRow(const std::vector<Row>& rows)
{
    for (size_t i = 0; i < rows.size(); ++i)
        if (rows[i].kind != Kind::Head)
            return static_cast<int>(i);
    return 0;
}
// `steps` rows on, heads passed over, stopping at the ends
inline int StepRow(const std::vector<Row>& rows, int at, int steps)
{
    for (int left = std::abs(steps); left > 0; --left)
    {
        int next = at;
        do
            next += steps < 0 ? -1 : 1;
        while (next >= 0 && next < static_cast<int>(rows.size()) && rows[static_cast<size_t>(next)].kind == Kind::Head);
        if (next < 0 || next >= static_cast<int>(rows.size()))
            break;
        at = next;
    }
    return at;
}
// every tab's row stands on a row, whatever an edit or another layout did to the list
inline void Settle(Hand& h)
{
    for (int t = 0; t < kTabs; ++t)
    {
        const std::vector<Row> rows = Rows(h.now, t);
        h.row[t] = std::clamp(h.row[t], 0, std::max(0, static_cast<int>(rows.size()) - 1));
        if (rows[static_cast<size_t>(h.row[t])].kind == Kind::Head)
            h.row[t] = StepRow(rows, h.row[t], 1);
    }
}
inline void Open(Hand& h, const Desk& desk)
{
    h = Hand();
    h.now = h.was = desk;
    Settle(h);
}
// Changes the player never answered for (the screen went by itself: a death, a mission scene, a frame not drawn): `left`, the hand as
// it stood, is taken up again by the next opening, said - unless what it was made on is no more what the files and the setting say
inline void TakeUp(Hand& h, const Hand& left)
{
    if (!AnyChange(left.now, left.was) || AnyChange(h.was, left.was))
        return;
    for (int i = 0; i < bindings::kSlots; ++i)
        h.now.slot[i] = left.now.slot[i], h.now.has[i] = left.now.has[i];
    h.now.preset = left.now.preset, h.partly = left.partly;
    Settle(h);
    h.said = L"Your last changes are still here, not saved yet.";
}
inline Row InHand(const Hand& h)
{
    const std::vector<Row> rows = Rows(h.now, h.tab);
    return rows[static_cast<size_t>(std::clamp(h.row[h.tab], 0, static_cast<int>(rows.size()) - 1))];
}
inline void GoTo(Hand& h, Action a, int cell = 0) // the list, on that action's row
{
    if (const int r = RowOf(Rows(h.now, h.tab), a); r >= 0)
        h.row[h.tab] = r, h.cell = cell;
}
// The cells of an action's row: its places, then "+"
inline int CellsOf(const Row& r) { return r.kind == Kind::Act ? static_cast<int>(r.places.size()) + 1 : 1; }
// the cell in hand is a button (its place), not the "+"
inline bool PlaceInHand(const Hand& h, Place& out)
{
    const Row r = InHand(h);
    if (r.kind != Kind::Act || h.cell < 0 || h.cell >= static_cast<int>(r.places.size()))
        return false;
    out = r.places[static_cast<size_t>(h.cell)];
    return true;
}

// ---------------------------------------------------------------- the boxes' lines and answers
inline std::vector<Line> BoxLines(const Hand& h)
{
    std::vector<Line> out;
    if (!bindings::IsAxis(h.subject))
        out.push_back(Line::PressType);
    if (OffersToggle(Shown(h.now), h.tab, h.subject))
        out.push_back(Line::Toggle);
    if (Place p; PlaceInHand(h, p) && InHand(h).places.size() > 1)
        out.push_back(Line::Prompts);
    out.push_back(Line::Reset);
    return out;
}
// left to right; the one in hand first is FocusOf
inline std::vector<Answer> Answers(const Hand& h)
{
    const Layout& l = Shown(h.now);
    switch (h.box)
    {
    case Box::Taken: // (a button added has no place of its own to give in exchange)
        return h.edit.what == Edit::Change && bindings::CanBind(l, SectionOf(h.tab), h.edit.from, bindings::At(l.binds[h.tab].table, h.edit.to)) == bindings::Refused::No
                   ? std::vector<Answer>{Answer::Swap, Answer::Replace, Answer::Cancel}
                   : std::vector<Answer>{Answer::Replace, Answer::Cancel};
    case Box::Fire: return {Answer::Yes, Answer::No};
    case Box::Copy: return {Answer::Slot1, Answer::Slot2, Answer::Slot3, Answer::Cancel};
    case Box::Sure: return {Answer::Yes, Answer::Cancel};
    case Box::Leave: return {Answer::Keep, Answer::Revert, Answer::Cancel};
    default: return {};
    }
}
// a slot that takes a copy unasked: none is lost for it, and no file that does not read is put aside. The one shown first
inline int FreeSlot(const Desk& d)
{
    const auto free = [&d](int s) { return s >= 0 && !d.has[s] && !d.unread[s]; };
    if (free(bindings::SlotOf(d.preset)))
        return bindings::SlotOf(d.preset);
    for (int s = 0; s < bindings::kSlots; ++s)
        if (free(s))
            return s;
    return -1;
}
inline void Ask(Hand& h, Box box, const Edit& edit = {})
{
    h.over = h.box == Box::More ? Box::More : Box::None;
    h.box = box, h.edit = edit;
    // the focus starts where nothing is lost
    const int last = static_cast<int>(Answers(h).size()) - 1, free = FreeSlot(h.now);
    h.answer = box == Box::Taken ? (last == 2 ? 0 : last) : box == Box::Copy ? (free >= 0 ? free : last) : box == Box::Leave ? 0 : last;
}

// ---------------------------------------------------------------- the edits
// after an edit: the layer's own button may now cover what the layer has there
inline std::wstring LayerSays(const Layout& l)
{
    const std::vector<Action> under = UnderLayerButton(l);
    return under.empty() ? L"" : First(ButtonWord(LayerButton(l.binds[bindings::Flight].table))) + L" is held there. Rebind " + Word(under[0]) + L".";
}
// an action's buttons, and its toggle, as the copied layout has them; what stands there now gives way and is named
inline std::wstring ResetAction(Layout& l, const Layout& base, int tab, Action a)
{
    Binds& b = l.binds[tab];
    std::wstring gone;
    for (const Place& p : bindings::Places(b, a))
        bindings::Put(b, p, Action::None);
    for (const Place& p : bindings::Places(base.binds[tab], a)) // (its first one ahead: Put makes that the first)
    {
        if (const Action other = bindings::At(b.table, p); other != Action::None)
            gone += (gone.empty() ? L"" : L", ") + Word(other);
        bindings::Put(b, p, a);
    }
    if (bindings::CanToggle(a))
        l.toggle[static_cast<int>(a)] = base.toggle[static_cast<int>(a)];
    return Word(a) + L" reset." + (gone.empty() ? L"" : L" Replaced: " + gone + L".");
}
inline void ResetTab(Layout& l, const Layout& base, int tab)
{
    if (tab == kTabSlot)
        l.holdTime = base.holdTime, l.doubleTime = base.doubleTime, l.captureTime = base.captureTime;
    else
        l.binds[tab] = base.binds[tab];
    if (tab == kTabFlight) // (one switch for an action, whichever table runs it: they are told on this tab)
        std::copy(std::begin(base.toggle), std::end(base.toggle), std::begin(l.toggle));
}
inline float Stepped(float v, int dir, float step, float least, float most) { return std::clamp(roundf((v + static_cast<float>(dir) * step) / step) * step, least, most); }

// The one door every edit goes through: into the player's layout shown; on a shipped one into a copy of it in a free slot, said; with no
// slot free, which one gives way is asked first and the edit done after it.
inline void Commit(Hand& h, const Edit& e)
{
    if (e.what == Edit::Undo)
    {
        h.now = h.was, h.box = Box::None, h.said = L"Changes undone.";
        return Settle(h);
    }
    std::wstring copied;
    if (!Edited(h.now))
    {
        const int s = FreeSlot(h.now);
        if (s < 0)
            return Ask(h, Box::Copy, e);
        h.now.slot[s] = Layout(Shown(h.now)), h.now.has[s] = true;
        copied = L"Copied to " + LayoutName(presets::CUSTOM + s) + L".";
        h.now.preset = presets::CUSTOM + s;
    }
    Layout& l = *Edited(h.now);
    Binds& b = l.binds[std::min(h.tab, bindings::kSections - 1)]; // (the LAYOUTS tab's edits touch none)
    Place at = e.to; // the place the hand is on afterwards
    std::wstring said;
    h.box = h.over == Box::More ? Box::More : Box::None, h.over = Box::None;
    switch (e.what)
    {
    case Edit::Change:
        if (!e.swap)
            bindings::Put(b, e.to, Action::None);
        bindings::Swap(b, e.from, e.to); // (its first place moves with it)
        break;
    case Edit::Add: bindings::Put(b, e.to, e.action); break;
    case Edit::Clear:
        bindings::Put(b, e.from, Action::None), at = {};
        if (bindings::Places(b, e.action).empty())
            said = Word(e.action) + L" unbound.";
        break;
    case Edit::First: bindings::MakeFirst(b, e.from), at = e.from; break;
    case Edit::Toggle: l.toggle[static_cast<int>(e.action)] = !l.toggle[static_cast<int>(e.action)]; break;
    case Edit::Time:
        if (e.option == kOptHold)
            l.holdTime = Stepped(l.holdTime, e.dir, 0.05f, bindings::kHoldMin, bindings::kHoldMax);
        else if (e.option == kOptDouble)
            l.doubleTime = Stepped(l.doubleTime, e.dir, 0.05f, bindings::kDoubleMin, bindings::kDoubleMax);
        else
            l.captureTime = Stepped(l.captureTime, e.dir, 1, bindings::kCaptureMin, bindings::kCaptureMax);
        break;
    case Edit::ResetAction: said = ResetAction(l, BaseOf(h.now, l), h.tab, e.action); break;
    case Edit::ResetTab: ResetTab(l, BaseOf(h.now, l), h.tab), said = L"Tab reset."; break;
    case Edit::ResetAll: l = BaseOf(h.now, l), said = L"Layout reset."; break;
    default: break;
    }
    if (e.what == Edit::Change || e.what == Edit::Add)
    {
        h.adding = Press::Tap;
        if (e.action == Action::ActionWheel)
            said = LayerSays(l);
        for (int k = -1; said.empty() && k < bindings::kPresses; ++k) // (a bind also changes what the button's other presses do)
            said = PlaceNote(l, h.tab, {e.to.btn, k < 0 ? e.to.press : static_cast<Press>(k)});
    }
    h.said = copied.empty() ? said : said.empty() ? copied : copied + L" " + said;
    Settle(h);
    if (h.tab == kTabSlot || e.action == Action::None)
        return;
    GoTo(h, e.action, std::min(h.cell, static_cast<int>(bindings::Places(b, e.action).size())));
    const std::vector<Place> places = bindings::Places(b, e.action);
    for (size_t i = 0; at.btn != glyphs::COUNT && i < places.size(); ++i)
        if (places[i] == at)
            h.cell = static_cast<int>(i);
    if (h.box == Box::More)
        h.boxRow = std::clamp(h.boxRow, 0, static_cast<int>(BoxLines(h).size()) - 1);
}

// the action onto `e.to`: refused, there already, taken (asked), or done
inline void Want(Hand& h, Edit e)
{
    const Layout& l = Shown(h.now);
    if (bindings::IsAxis(e.action) || e.to.btn == glyphs::LS || e.to.btn == glyphs::RS)
        e.to.press = Press::Tap;
    if (e.what == Edit::Change && e.to == e.from)
        return;
    if (const bindings::Refused why = bindings::CanBind(l, SectionOf(h.tab), e.to, e.action); why != bindings::Refused::No)
        return void(h.said = RefusedWords(why, e.action, l));
    const Action there = bindings::At(l.binds[h.tab].table, e.to);
    if (there == e.action)
        return void(h.said = L"Already on " + PlaceWords(e.to) + L".");
    if (there != Action::None)
        return Ask(h, Box::Taken, e);
    Commit(h, e);
}
// the row in hand listens for the button of its cell: one changed, or on "+" one more
inline void StartListening(Hand& h)
{
    const Row r = InHand(h);
    Place p;
    h.edit = {}, h.edit.action = h.subject = r.action;
    if (PlaceInHand(h, p))
        h.edit.what = Edit::Change, h.edit.from = p, h.edit.to = {glyphs::COUNT, p.press};
    else
        h.edit.what = Edit::Add, h.edit.to = {glyphs::COUNT, h.adding};
    const bindcapture::Kind kind = r.action == Action::Throttle   ? bindcapture::Kind::Throttle
                                   : bindings::IsAxis(r.action)   ? bindcapture::Kind::Stick
                                   : r.action == Action::Handback ? bindcapture::Kind::Any // (either stick moved, or a button)
                                                                  : bindcapture::Kind::Button;
    h.capture.Start(kind, Shown(h.now).captureTime);
    h.box = Box::Listen, h.over = Box::None, h.said.clear();
}

// ---------------------------------------------------------------- the presses
inline void StepLayout(Hand& h, int dir) // FREELANCER, ACE, the slots that hold one
{
    constexpr int n = presets::CUSTOM + bindings::kSlots;
    for (int i = 0, at = h.now.preset; dir && i < n; ++i)
    {
        at = ((at + dir) % n + n) % n;
        const int s = bindings::SlotOf(at);
        if (at == presets::FREELANCER || at == presets::ACE || (s >= 0 && h.now.has[s]))
        {
            h.now.preset = at;
            break;
        }
    }
    Settle(h);
}
// a reset or the undo: nothing to do is said, else it asks first
inline void MaySure(Hand& h, const Edit& e)
{
    const Layout& l = Shown(h.now);
    if (e.what == Edit::Undo)
    {
        if (!AnyChange(h.now, h.was))
            return void(h.said = L"No changes.");
        return Ask(h, Box::Sure, e);
    }
    Layout reset = l;
    if (e.what == Edit::ResetTab)
        ResetTab(reset, BaseOf(h.now, l), h.tab);
    else
        reset = BaseOf(h.now, l);
    if (ReadOnly(h.now) || SameLayout(reset, l))
        return void(h.said = L"Nothing to reset.");
    Ask(h, Box::Sure, e);
}
inline Edit EditOf(Edit::What what, int option = 0, int dir = 0)
{
    Edit e;
    e.what = what, e.option = option, e.dir = dir;
    return e;
}
inline void OnOption(Hand& h, int option, int dir, bool accept)
{
    switch (option)
    {
    case kOptLayout: return StepLayout(h, dir ? dir : accept ? 1 : 0);
    case kOptHold:
    case kOptDouble:
    case kOptCapture:
        if (dir)
            Commit(h, EditOf(Edit::Time, option, dir));
        return;
    case kOptCopy:
        if (accept)
            Ask(h, Box::Copy);
        return;
    case kOptUndo:
    case kOptReset:
        if (accept)
            MaySure(h, EditOf(option == kOptUndo ? Edit::Undo : Edit::ResetAll));
        return;
    default: return;
    }
}

inline void AnswerIt(Hand& h, Answer a, Out& out)
{
    const Box back = h.over;
    Edit e = h.edit;
    switch (a)
    {
    case Answer::Swap: e.swap = true; return Commit(h, e);
    case Answer::Replace:
    case Answer::Yes: return Commit(h, e);
    case Answer::Slot1:
    case Answer::Slot2:
    case Answer::Slot3:
    {
        const int s = static_cast<int>(a) - static_cast<int>(Answer::Slot1);
        const Layout copy = Shown(h.now); // (a copy onto itself changes nothing)
        h.now.slot[s] = copy, h.now.has[s] = true, h.now.preset = presets::CUSTOM + s;
        h.box = back, h.said.clear(), Settle(h);
        if (e.what != Edit::None) // (the edit that asked for a slot goes on there)
            h.over = back, Commit(h, e);
        if (h.said.empty() && h.box != Box::Taken)
            h.said = L"Copied to " + LayoutName(h.now.preset) + L".";
        return;
    }
    case Answer::Keep: out.save = ChangedSlots(h.now, h.was), out.preset = h.now.preset != h.was.preset, out.close = true; break;
    case Answer::Revert: h.now = h.was, out.close = true; break;
    case Answer::No:
    case Answer::Cancel: break;
    }
    h.box = back, h.over = Box::None;
}

inline void InQuestion(Hand& h, const Ins& in, Out& out)
{
    const std::vector<Answer> all = Answers(h);
    const int n = static_cast<int>(all.size());
    if (in.moved && in.answerAt >= 0 && in.answerAt < n)
        h.answer = in.answerAt;
    h.answer = std::clamp(h.answer + in.across, 0, n - 1);
    if (in.click ? in.answerAt >= 0 && in.answerAt < n : in.accept)
        return AnswerIt(h, all[static_cast<size_t>(in.click ? in.answerAt : h.answer)], out);
    if (in.back || in.escape)
        AnswerIt(h, all.back(), out); // (the last one changes nothing: NO, CANCEL)
    else if (in.raw && in.raw->x && n == 3) // (the pad's X: the one between, h2_askfill.h Third; Delete is no answer: no sign names it)
        AnswerIt(h, all[1], out);
}

inline void InListening(Hand& h, float dt, const Ins& in)
{
    const bool pad = in.raw && in.raw->connected;
    if (in.escape || in.click)
        h.capture.Cancel();
    else // (no pad to read: as one that went, which ends it)
        h.capture.Update(dt, in.raw ? *in.raw : uikit::Input::PadExtra{});
    switch (h.capture.Now())
    {
    case bindcapture::State::Off: h.box = Box::None; break;
    case bindcapture::State::Ended:
        h.box = Box::None, h.capture.Cancel();
        h.said = pad ? L"Timed out." : L"No controller connected.";
        break;
    case bindcapture::State::Taken:
        h.edit.to.btn = h.capture.Button();
        h.capture.Cancel();
        h.box = Box::None;
        Want(h, h.edit);
        break;
    default: break;
    }
}

inline void InMore(Hand& h, const Ins& in)
{
    const std::vector<Line> lines = BoxLines(h);
    const int n = static_cast<int>(lines.size());
    if ((in.moved || in.click) && in.boxAt >= 0 && in.boxAt < n)
        h.boxRow = in.boxAt;
    h.boxRow = std::clamp(h.boxRow + in.down, 0, n - 1);
    if (in.back || in.escape)
        return void(h.box = h.over = Box::None);
    const bool on = !in.click || (in.boxAt >= 0 && in.boxAt < n);
    const bool accept = on && (in.accept || (in.click && !in.arrowAt));
    const int across = !on ? 0 : in.click ? in.arrowAt : in.across;
    Edit e;
    e.action = h.subject;
    Place p;
    const bool placed = PlaceInHand(h, p);
    switch (lines[static_cast<size_t>(h.boxRow)])
    {
    case Line::PressType:
    {
        const auto step = [&](Press at) { return static_cast<Press>(((static_cast<int>(at) + (across ? across : 1)) % bindings::kPresses + bindings::kPresses) % bindings::kPresses); };
        if (!across && !accept)
            break;
        if (!placed) // ("+": the press of the button to come; A listens for it)
        {
            if (across)
                h.adding = step(h.adding);
            else
                StartListening(h);
            break;
        }
        e.what = Edit::Change, e.from = p, e.to = {p.btn, step(p.press)};
        h.over = Box::More; // (done unasked, it stays in this box)
        Want(h, e);
        break;
    }
    case Line::Toggle:
        if (across || accept)
        {
            e.what = Edit::Toggle;
            const bool fires = h.subject == Action::Fire || h.subject == Action::FireGroup1 || h.subject == Action::FireGroup2;
            if (!Shown(h.now).toggle[static_cast<int>(h.subject)] && fires)
                Ask(h, Box::Fire, e); // (OW 2110)
            else
                h.over = Box::More, Commit(h, e);
        }
        break;
    case Line::Prompts:
        if (accept && h.cell > 0)
            e.what = Edit::First, e.from = p, h.over = Box::More, Commit(h, e);
        break;
    case Line::Reset:
        if (accept)
            e.what = Edit::ResetAction, h.over = Box::More, Commit(h, e);
        break;
    }
}

// One frame of the screen
inline Out Step(Hand& h, float dt, const Ins& in)
{
    Out out;
    const bool pressed = in.down || in.across || in.tab || in.accept || in.clear || in.more || in.reset || in.back || in.escape || in.click;
    if (pressed && h.box != Box::Listen)
        h.said.clear();
    switch (h.box)
    {
    case Box::Listen: return InListening(h, dt, in), out;
    case Box::More: return InMore(h, in), out;
    case Box::None: break;
    default: return InQuestion(h, in, out), out;
    }
    if (in.back || in.escape)
    {
        if (AnyChange(h.now, h.was))
            Ask(h, Box::Leave);
        else
            out.close = true;
        return out;
    }
    if (const int t = in.click && in.tabAt >= 0 && in.tabAt < kTabs ? in.tabAt : ((h.tab + in.tab) % kTabs + kTabs) % kTabs; t != h.tab) // (round the ends)
        return h.tab = t, h.cell = 0, out;
    if (in.reset)
        return MaySure(h, EditOf(Edit::ResetTab)), out;
    if (in.click && in.labelAt >= 0 && in.labelAt < glyphs::COUNT) // a name under the pad: its action's row, on this button
    {
        const int t = std::min(h.tab, static_cast<int>(kTabAutopilot));
        for (int k = 0; h.tab != kTabSlot && k < bindings::kPresses; ++k)
            if (const Place p{static_cast<glyphs::Id>(in.labelAt), static_cast<Press>(k)}; bindings::At(Shown(h.now).binds[t].table, p) != Action::None)
            {
                const Action a = bindings::At(Shown(h.now).binds[t].table, p);
                const std::vector<Place> places = bindings::Places(Shown(h.now).binds[t], a);
                return GoTo(h, a, static_cast<int>(std::find(places.begin(), places.end(), p) - places.begin())), out;
            }
        return out;
    }

    const std::vector<Row> rows = Rows(h.now, h.tab);
    int& at = h.row[h.tab];
    const int was = at;
    const bool pointed = in.rowAt >= 0 && in.rowAt < static_cast<int>(rows.size()) && rows[static_cast<size_t>(in.rowAt)].kind != Kind::Head;
    if (in.click && !pointed)
        return out;
    if ((in.moved || in.click) && pointed)
        at = in.rowAt;
    at = StepRow(rows, at, in.down);
    const Row& r = rows[static_cast<size_t>(at)];
    if (at != was)
        h.cell = 0, h.adding = Press::Tap;
    if ((in.moved || in.click) && pointed && in.cellAt >= 0)
        h.cell = in.cellAt;
    const bool accept = in.accept || (in.click && !in.arrowAt);
    if (r.kind == Kind::Option)
        return OnOption(h, r.option, in.click ? in.arrowAt : in.across, accept), out;
    const int cell = std::clamp(h.cell + in.across, 0, CellsOf(r) - 1);
    if (cell != h.cell)
        h.cell = cell, h.adding = Press::Tap;
    if (accept)
        StartListening(h);
    else if (in.more)
        h.subject = r.action, h.box = Box::More, h.boxRow = 0;
    else if (Place p; in.clear && PlaceInHand(h, p))
    {
        Edit e;
        e.what = Edit::Clear, e.action = r.action, e.from = p;
        Commit(h, e);
    }
    return out;
}

// ---------------------------------------------------------------- what is said about the row in hand
// The panel at the right: the thing in hand, what it does, and what a player would not expect of its button. `said` goes before both
struct Told
{
    std::wstring title, text, note;
};
inline Told Tell(const Hand& h)
{
    Told t;
    const Layout& l = Shown(h.now);
    const Row r = InHand(h);
    t.title = r.word;
    if (r.kind == Kind::Option)
    {
        const std::wstring base = LayoutName(l.copiedFrom);
        switch (r.option)
        {
        case kOptLayout:
            t.title = LayoutName(h.now.preset);
            t.text = ReadOnly(h.now) ? L"Changes go to a copy." : L"Based on " + base + L".";
            t.note = UnreadWords(h.now);
            break;
        case kOptCopy: t.text = L"To CUSTOM 1, 2 or 3."; break;
        case kOptHold: t.text = L"How long a hold takes."; break;
        case kOptDouble: t.text = L"Longest gap between two presses."; break;
        case kOptCapture: t.text = L"How long a rebind waits for a button."; break;
        case kOptReset: t.text = ReadOnly(h.now) ? L"Nothing to reset." : L"Restores " + base + L"."; break;
        default: break;
        }
    }
    else
    {
        t.text = Says(r.action, h.now.layerRuns);
        Place p;
        if (r.places.empty())
            t.note = r.action == Action::Pause && h.tab != kTabLayer ? L"Hold " + ButtonWord(glyphs::MENU) + L" 2 s for the game menu." : L"";
        else if (PlaceInHand(h, p))
            t.note = PlaceNote(l, h.tab, p);
        if (h.tab == kTabLayer && t.note.empty())
        {
            const glyphs::Id b = LayerButton(l.binds[bindings::Flight].table);
            const std::vector<Action> under = UnderLayerButton(l);
            t.note = b == glyphs::COUNT ? L"Bind " + Word(Action::ActionWheel) + L" under FLIGHT to use this tab."
                     : !h.now.layerRuns ? L"Needs the new flight HUD."
                     : !under.empty()   ? First(ButtonWord(b)) + L" is held here. Rebind " + Word(under[0]) + L"."
                                        : L"";
        }
    }
    if (!h.said.empty())
        t.text = h.said, t.note.clear();
    return t;
}
// listening: what the title ("PRESS A BUTTON") leaves open; "" nothing
inline std::wstring AsksFor(const Hand& h)
{
    return h.subject == Action::Throttle      ? L"Or pull " + ButtonWord(glyphs::RT) + L"."
           : bindings::IsAxis(h.subject)      ? L""
           : h.edit.to.press == Press::Hold   ? L"Press the button to hold."
           : h.edit.to.press == Press::Double ? L"Press the button to double tap."
                                              : L"";
}
inline const wchar_t* CancelWords(const Hand& h) { return h.edit.what == Edit::Change ? L"Same button or Esc: cancel." : L"Esc: cancel."; }
} // namespace binds
