// FLvibed - the bindings screen as the window kit's description (modules\hud\src\h2\h2_window.h): the place card, the list of actions with
// their buttons, the pad with its names, the prompt line, and the box that stands over them. The questions are the one question box's
// (h2_askfill.h Question, Keys, Describe). What is shown: binds_model.h; what a press does: binds_hand.h. Pure: no game include.
// Unit test: tests\unit\binds_screen_test.cpp.
#pragma once
#include "binds_hand.h"
#include "h2_askfill.h"

#include <cmath>
#include <string>
#include <vector>

namespace binds
{
constexpr const char* kPlaceId = "bindings.place";
constexpr const char* kPageId = "bindings";
constexpr const char* kActsId = "bindings.acts";
constexpr const char* kBoxId = "bindings.box";
// the panes, in the words of the face in use (h2_window.h THE SIZING RULE)
constexpr float kListChars = 68, kBoxChars = 46, kPickLayout = 11, kPickTime = 7, kPickPress = 11, kPickToggle = 4;
constexpr int kListRows = 18, kListFewest = 5;
constexpr size_t kFootChars = 52; // the list's foot line, as wide as the list

struct View
{
    h2askfill::Marks marks;     // the buttons and keys of the device in use
    const bool* down = nullptr; // the real pad's buttons now (glyphs::Id's order); null: none shown
    bool mouse = false;         // the mouse has the hand: no row is brought in for what it points at
};

inline h2::Binding Pad(glyphs::Id b)
{
    h2::Binding k;
    k.glyph.Set(static_cast<int>(b)), k.key.SetNone();
    return k;
}
inline h2::Binding Key(const std::wstring& name)
{
    h2::Binding k;
    k.glyph.SetNone(), k.key.Set(name);
    return k;
}
inline std::wstring Seconds(float s)
{
    wchar_t b[16];
    swprintf_s(b, L"%.2f S", s);
    return b;
}
inline h2::WinCell Pick(std::wstring value, float most) // a value between its arrows; `most` the letters of its longest
{
    h2::WinCell c;
    c.kind = h2::kCellPick, c.text.s = std::move(value), c.most = most;
    return c;
}

// ---------------------------------------------------------------- the list
inline h2::WinRow RowOf_(const Row& r, const Hand& h, bool inHand)
{
    const Desk& d = h.now;
    const Layout& l = Shown(d);
    h2::WinRow o;
    o.name.s = r.word;
    if (r.kind == Kind::Head)
        return o.head = true, o;
    o.id = r.kind == Kind::Act ? bindings::Name(r.action) : "option." + std::to_string(r.option);
    o.marks = r.changed ? h2::kMarkChanged : 0;
    if (r.kind == Kind::Act)
    {
        h2::WinCell c;
        c.kind = h2::kCellKeys;
        for (const Place& p : r.places)
            c.keys.push_back({Pad(p.btn), p.press == Press::Tap ? L"" : PressWord(p.press)});
        if (inHand)
            c.lit = h.cell, c.asks = h.box == Box::Listen;
        o.cells.push_back(c);
        const std::wstring how = r.noButton ? L"UNBOUND" : r.toggled ? L"TOGGLE" : L"";
        o.sub = {r.changed && !r.noButton ? how.empty() ? L"CHANGED" : L"CHANGED: " + how : how, r.noButton ? h2::kToneBad : h2::kToneWord};
        if (o.sub.s.empty() && r.places.empty()) // (an empty row says how its action is reached, where nothing else is to be said)
            o.sub = {ReachedWord(l, h.tab, r.action, d.layerRuns), h2::kToneQuiet};
        return o;
    }
    switch (r.option)
    {
    case kOptLayout: o.cells.push_back(Pick(LayoutName(d.preset), kPickLayout)); break;
    case kOptHold: o.cells.push_back(Pick(Seconds(l.holdTime), kPickTime)); break;
    case kOptDouble: o.cells.push_back(Pick(Seconds(l.doubleTime), kPickTime)); break;
    case kOptCapture: o.cells.push_back(Pick(std::to_wstring(static_cast<int>(lroundf(l.captureTime))) + L" S", kPickTime)); break;
    case kOptUndo: o.marks |= AnyChange(h.now, h.was) ? 0 : h2::kMarkLocked; break;
    case kOptReset: o.marks |= ReadOnly(d) ? h2::kMarkLocked : 0; break;
    default: break;
    }
    if (r.changed)
        o.sub.s = L"CHANGED";
    return o;
}
inline h2::WinList ListOf_(const Hand& h, const View& s)
{
    h2::WinList o;
    o.id = kPageId, o.slim = true, o.alone = h.box == Box::Listen;
    const std::wstring words[kTabs] = {L"FLIGHT", LayerTabWord(Shown(h.now)), L"AUTOPILOT", L"LAYOUTS"};
    for (int t = 0; t < kTabs; ++t)
    {
        h2::WinTab b;
        b.id = std::to_string(t), b.word = words[t], b.on = t == h.tab;
        o.tabs.push_back(b);
    }
    // (Q / E as on the options page; Page Up / Page Down still step the tabs: binds_screen.cpp Key, uikit.cpp's Q / E)
    o.prev = s.marks.pad ? Pad(glyphs::LB) : Key(L"Q"), o.next = s.marks.pad ? Pad(glyphs::RB) : Key(L"E");
    const std::vector<Row> rows = Rows(h.now, h.tab);
    for (size_t i = 0; i < rows.size(); ++i)
        o.rows.push_back(RowOf_(rows[i], h, static_cast<int>(i) == h.row[h.tab]));
    o.focus = h.row[h.tab], o.scroll = s.mouse ? -2.0f : -1.0f;
    if (h.tab != kTabSlot)
        o.foot = {NoButtonLine(NoButton(h.now, h.tab), kFootChars), h2::kToneBad};
    return o;
}

// ---------------------------------------------------------------- the pad
// the longest name a button's one press can have: the pane keeps room for it, so no layout moves a panel
inline const std::wstring& LongestName()
{
    static const std::wstring longest = [] {
        std::wstring most = Word(Action::Throttle) + L" / " + Word(Action::StrafeUd);
        for (const Entry& e : kEntries)
            if (std::wstring w = Word(e.action); w.size() > most.size())
                most = std::move(w);
        return most;
    }();
    return longest;
}
inline h2::PadPic PadOf(const Hand& h, const View& s)
{
    h2::PadPic o;
    const bool listens = h.box == Box::Listen;
    const Row r = InHand(h);
    if (listens)
    {
        const float whole = Shown(h.now).captureTime, left = std::max(0.0f, h.capture.Left());
        o.title.s = bindings::IsAxis(h.subject) ? L"MOVE A STICK" : L"PRESS A BUTTON", o.note.s = L"FOR " + Upper(Word(h.subject, h.now.layerRuns));
        const std::wstring asks = AsksFor(h);
        o.said.push_back({(asks.empty() ? L"" : asks + L" ") + CancelWords(h), h2::kToneWord});
        o.left = left, o.share = whole > 0 ? left / whole : 0, o.leftWord = std::to_wstring(static_cast<int>(ceilf(left))) + L" S";
    }
    else
    {
        const Told t = Tell(h);
        o.title = {t.title, h2::kToneFocus};
        for (const std::wstring& x : {t.text, t.note})
            if (!x.empty())
                o.said.push_back({x, h2::kToneWord});
    }
    o.rests = listens, o.widest = LongestName(), o.family = static_cast<int>(glyphs::Current());
    Place in;
    const bool placed = !listens && PlaceInHand(h, in);
    for (int side = 0; side < kSides; ++side)
        for (const glyphs::Id b : kLabels[side])
        {
            const Label l = LabelOf(h.now, h.tab, b, listens ? Action::None : r.action);
            h2::PadName n;
            n.key = Pad(b), n.word = l.word, n.changed = l.changed, n.lit = l.lit, n.off = l.holdsLayer, n.down = s.down && s.down[b];
            n.hand = l.lit && placed && in.btn == b;
            o.side[side].push_back(n);
        }
    return o;
}

// ---------------------------------------------------------------- the boxes
inline h2askfill::Question QuestionOf(const Hand& h)
{
    h2askfill::Question q;
    const Layout& l = Shown(h.now);
    const std::wstring base = LayoutName(l.copiedFrom);
    switch (h.box)
    {
    case Box::Taken:
    {
        const Action there = bindings::At(l.binds[h.tab].table, h.edit.to);
        const std::wstring other = Word(there, h.now.layerRuns);
        q.title = Upper(PlaceWords(h.edit.to)) + L" IS IN USE";
        q.paras = {L"Bound to " + other + L"."};
        if (Answers(h).size() == 3)
            q.paras.push_back(L"SWAP moves " + other + L" to " + PlaceWords(h.edit.from) + L".");
        q.paras.push_back((bindings::Places(l.binds[h.tab], there).size() > 1 ? L"REPLACE removes it from " : L"REPLACE unbinds ") + other + L".");
        break;
    }
    case Box::Fire: q.title = L"TOGGLE FIRE?", q.paras = {L"Guns keep firing until you press again."}; break;
    case Box::Copy:
    {
        q.title = L"COPY " + ShownName(h.now) + L" TO";
        std::wstring used;
        for (int i = 0; i < bindings::kSlots; ++i)
            used += !h.now.has[i] ? L"" : (used.empty() ? L"" : L", ") + LayoutName(presets::CUSTOM + i);
        q.paras.push_back(used.empty() ? L"All slots are empty." : L"Overwrites: " + used + L".");
        if (const std::wstring unread = UnreadWords(h.now); !unread.empty())
            q.paras.push_back(unread);
        break;
    }
    case Box::Sure:
    {
        const std::wstring tabs[kTabs] = {L"FLIGHT", LayerTabWord(l), L"AUTOPILOT", L"LAYOUTS"};
        if (h.edit.what == Edit::Undo)
            q.title = L"UNDO CHANGES?", q.paras = {L"All changes will be lost."};
        else if (h.edit.what == Edit::ResetTab)
            q.title = h.tab == kTabSlot ? L"RESET TIMES?" : L"RESET " + tabs[h.tab] + L"?", q.paras = {L"Restores " + base + (h.tab == kTabSlot ? L"'s times." : L"'s buttons.")};
        else
            q.title = L"RESET " + LayoutName(h.now.preset) + L"?", q.paras = {L"Restores " + base + L"'s buttons and times."};
        break;
    }
    case Box::Leave: q.title = L"KEEP CHANGES?", q.paras = {h.partly ? L"REVERT undoes those not saved." : L"REVERT undoes them all."}; break;
    default: break;
    }
    for (const Answer a : Answers(h))
    {
        const int slot = static_cast<int>(a) - static_cast<int>(Answer::Slot1);
        h2askfill::Answer o;
        o.word = a == Answer::Swap      ? L"SWAP"
                 : a == Answer::Replace ? L"REPLACE"
                 : a == Answer::Yes     ? (h.box != Box::Sure ? L"CONFIRM" : h.edit.what == Edit::Undo ? L"UNDO" : L"RESET")
                 : a == Answer::Keep    ? L"KEEP"
                 : a == Answer::Revert  ? L"REVERT"
                 : a == Answer::No || a == Answer::Cancel ? L"CANCEL"
                                        : LayoutName(presets::CUSTOM + slot);
        o.id = str::Narrow(o.word);
        q.answers.push_back(o);
    }
    q.lit = h.answer, q.esc = static_cast<int>(q.answers.size()) - 1;
    return q;
}
inline h2::WinAct Act(const View& s, const char* id, const std::wstring& word, int pad, const std::wstring& key)
{
    h2::WinAct a;
    a.id = id, a.word = word, a.key = s.marks.pad ? Pad(static_cast<glyphs::Id>(pad)) : Key(key);
    return a;
}
// an action's box: its lines in one panel, under them what the one in hand does (no wider than the lines: the box keeps its width as the hand walks)
inline h2::Window BoxOf(const Hand& h, const View& s)
{
    h2::Window w;
    w.id = kBoxId, w.top = true, w.title.s = Upper(Word(h.subject, h.now.layerRuns));
    const Layout& l = Shown(h.now);
    h2::WinList o;
    o.id = kBoxId, o.slim = true, o.focus = h.boxRow, o.scroll = -2;
    Place p;
    const bool placed = PlaceInHand(h, p);
    const std::vector<Line> lines = BoxLines(h);
    std::wstring help, does = L"CHANGE";
    for (size_t i = 0; i < lines.size(); ++i)
    {
        h2::WinRow r;
        std::wstring says, verb = L"CHANGE";
        switch (lines[i])
        {
        case Line::PressType:
            r.name.s = L"Press type";
            r.cells.push_back(Pick(PressWord(placed ? p.press : h.adding), kPickPress));
            says = placed ? L"For " + ButtonWord(p.btn) + L"." : L"For the new button.";
            verb = placed ? verb : L"BIND";
            break;
        case Line::Toggle:
            r.name.s = L"Toggle", r.cells.push_back(Pick(l.toggle[static_cast<int>(h.subject)] ? L"ENABLED" : L"DISABLED", kPickToggle));
            says = L"Press on, press off.";
            break;
        case Line::Prompts:
            r.name.s = h.cell > 0 ? L"Show in prompts" : L"Shown in prompts", r.marks = h.cell > 0 ? 0 : h2::kMarkLocked;
            says = L"Shown on screen.", verb = h.cell > 0 ? L"SHOW" : L"";
            break;
        case Line::Reset:
            r.name.s = L"Reset action", says = ReadOnly(h.now) ? L"Nothing to reset." : L"Restores " + LayoutName(l.copiedFrom) + L".", verb = L"RESET";
            break;
        }
        if (static_cast<int>(i) == h.boxRow)
            help = says, does = verb;
        o.rows.push_back(r);
    }
    w.lists.push_back(o);
    w.paras.push_back({{h.said.empty() ? help : h.said, h2::kToneWord}, false}); // (what the last change does, or why it was refused, in its place)
    h2::WinPane q;
    q.kind = h2::kPaneList, q.chars = kBoxChars, w.panes.push_back(q);
    q = {}, q.kind = h2::kPaneText, q.chars = kBoxChars, w.panes.push_back(q);
    q = {}, q.kind = h2::kPaneActs, w.panes.push_back(q);
    if (!does.empty())
        w.acts.push_back(Act(s, "accept", does, s.marks.a, s.marks.enter));
    w.acts.push_back(Act(s, "back", L"BACK", s.marks.b, s.marks.esc));
    return w;
}

// ---------------------------------------------------------------- the whole screen, as windows in their order; `base`: how many stand before them
inline void Describe(const Hand& h, const View& s, std::vector<h2::Window>& out, int base = 0)
{
    h2::Window place;
    place.id = kPlaceId, place.title.s = L"BINDINGS", place.note = {L"OPTIONS", h2::kToneQuiet}, place.ax = 0, place.ay = 0;
    int changed = 0;
    for (int t = 0; t < kTabs && !ReadOnly(h.now); ++t)
        for (const Row& r : Rows(h.now, t))
            changed += r.changed;
    h2::WinStat f;
    f.label = L"CHANGED", f.value.s = std::to_wstring(changed);
    place.facts.push_back(f);

    h2::Window page;
    page.id = kPageId, page.dim = true, page.frame = h2::kFramePanes, page.ax = 0.5f, page.ay = 0, page.under = kPlaceId;
    page.lists.push_back(ListOf_(h, s)), page.pads.push_back(PadOf(h, s));
    h2::WinPane list, pad;
    list.kind = h2::kPaneList, list.chars = kListChars, list.lines = kListRows, list.fewest = kListFewest, list.feet = 1;
    pad.kind = h2::kPanePad, pad.col = 1;
    page.panes = {list, pad};
    out.push_back(place), out.push_back(page);

    if (h.box != Box::Listen) // (every button is an answer then, none of them a prompt's)
    {
        const Row r = InHand(h);
        Place p;
        h2::Window lane;
        lane.id = kActsId, lane.frame = h2::kFrameNone, lane.ax = 1, lane.ay = 1;
        const bool act = r.kind == Kind::Act;
        const wchar_t* const does = act ? PlaceInHand(h, p) ? L"REBIND" : L"BIND" : r.option == kOptLayout ? L"NEXT" : r.option == kOptCopy ? L"COPY" : r.option == kOptUndo ? L"UNDO" : r.option == kOptReset ? L"RESET" : nullptr;
        if (does)
            lane.acts.push_back(Act(s, "accept", does, s.marks.a, s.marks.enter));
        if (PlaceInHand(h, p))
            lane.acts.push_back(Act(s, "clear", L"CLEAR", glyphs::X, L"DELETE"));
        if (act)
            lane.acts.push_back(Act(s, "more", L"MORE", glyphs::Y, L"HOME"));
        lane.acts.push_back(Act(s, "reset", L"RESET TAB", glyphs::MENU, L"END"));
        lane.acts.push_back(Act(s, "back", L"BACK", s.marks.b, s.marks.esc));
        out.push_back(lane);
    }
    if (h.box == Box::More)
        out.push_back(BoxOf(h, s));
    else if (h.box != Box::None && h.box != Box::Listen)
    {
        h2askfill::Question q = QuestionOf(h);
        h2askfill::Keys(q, s.marks);
        out.push_back(h2askfill::Describe(q, base + static_cast<int>(out.size())));
        out.back().id = kBoxId;
    }
}
} // namespace binds
