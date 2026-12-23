// HUD 2's input facts become actions (HUD2CORE, plan_050 unit 5; design.md section 3): a frame's presses meet the element
// hit boxes (Frame::Press: the topmost box under the point), its pad commands move a focus over the focusable boxes (rows
// whose `focus` group is not 0, in group, order and drawing order) and Select takes the focused box's action. The focus is
// held by its element and subject id, never a screen row, so a list that moved its rows keeps the same ship focused; a
// subject gone moves it to the first box. PerformTarget is every adapter's "target this": refused as stale when the subject
// is no longer one the list can show (h2_sense.h ListRowOf), else the adapter's setter decides (the game: space::SetTarget, h2_game.cpp).
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_frame.h"
#include "h2_sense.h" // (ListRowOf: what the list can show a row for)

#include <string>
#include <utility>
#include <vector>

namespace h2
{
// (Focus: h2_actions.h)
struct FocusBox
{
    const ElementOut* e = nullptr;
    const HitBox* h = nullptr;
};
// the focusable boxes of a frame in the pad's order. The pad has no point: a box whose middle another program's window takes
// (Frame::Taken) is none, one with its middle free is, however much of its edge is covered
inline void Focusables(const Frame& f, std::vector<FocusBox>& out)
{
    out.clear();
    for (const ElementOut& e : f.els)
        if (e.shown && e.ok && e.row && e.row->focus > 0)
            for (const HitBox& h : e.hits)
                if (h.kind != ActionKind::None && h.kind != ActionKind::Panel && !f.Taken(h))
                    out.push_back({&e, &h});
    for (size_t i = 1; i < out.size(); ++i) // (stable: the drawing order inside one element)
        for (size_t j = i; j > 0; --j)
        {
            const Row &a = *out[j - 1].e->row, &b = *out[j].e->row;
            if (a.focus < b.focus || (a.focus == b.focus && a.order <= b.order))
                break;
            std::swap(out[j - 1], out[j]);
        }
}

// The frame's input as actions, in the order given (presses first, then the pad's commands)
inline void Route(Frame& f, const InputEvents& ev, Focus& focus, std::vector<Action>& out)
{
    out.clear();
    for (const Press& p : ev.presses)
    {
        Action a;
        if (f.Press(p.x, p.y, a))
            out.push_back(a);
    }
    if (ev.pad.empty())
        return;
    std::vector<FocusBox> boxes;
    Focusables(f, boxes);
    int at = -1;
    for (size_t i = 0; i < boxes.size(); ++i)
        if (focus.element == boxes[i].e->row->id && focus.subject == boxes[i].h->subject)
            at = static_cast<int>(i);
    for (PadCommand c : ev.pad)
    {
        if (boxes.empty())
            break;
        if (at < 0)
            at = 0;
        else if (c == PadCommand::Up)
            at = at > 0 ? at - 1 : 0;
        else if (c == PadCommand::Down)
            at = at + 1 < static_cast<int>(boxes.size()) ? at + 1 : at;
        if (c == PadCommand::Select)
        {
            Action a;
            a.kind = boxes[static_cast<size_t>(at)].h->kind, a.subject = boxes[static_cast<size_t>(at)].h->subject;
            a.seq = ++focus.seq, a.from = boxes[static_cast<size_t>(at)].e->row->id;
            out.push_back(a);
        }
    }
    if (at >= 0 && at < static_cast<int>(boxes.size()))
        focus.element = boxes[static_cast<size_t>(at)].e->row->id, focus.subject = boxes[static_cast<size_t>(at)].h->subject;
}

// "target this" as every adapter performs it: the subject must be one of the contact list's rows (else stale), then `set`
// (the adapter's own: the game's space::SetTarget) answers; false from it = refused by the source
inline Outcome PerformTarget(const Model& m, const Action& a, bool (*set)(void* ctx, uint32_t id), void* ctx)
{
    Outcome o;
    if (a.kind != ActionKind::Target)
        return o.why = "not a target action", o;
    Contact cue;
    if (!ListRowOf(m, a.subject, cue))
        return o.why = "stale: no contact " + std::to_string(a.subject), o;
    if (!set || !set(ctx, a.subject))
        return o.why = "refused by the source: target " + std::to_string(a.subject), o;
    o.answer = Answer::Done;
    return o;
}
// an edge arrow's object made the target: one travel or the sensor cue points at (else stale; it may be no contact of the list: loot, a
// waypoint's station), then `set`, as above
inline Outcome PerformArrow(const Model& m, const Action& a, bool (*set)(void* ctx, uint32_t id), void* ctx)
{
    Outcome o;
    bool shown = m.sense.id.Has() && m.sense.id.v == a.subject;
    for (const Way& w : m.travel.ways)
        shown = shown || (w.id.Has() && w.id.v == a.subject);
    if (!a.subject || !shown)
        return o.why = "stale: no arrow's object " + std::to_string(a.subject), o;
    if (!set || !set(ctx, a.subject))
        return o.why = "refused by the source: target " + std::to_string(a.subject), o;
    o.answer = Answer::Done;
    return o;
}
// a panel closed to its title bar or opened again: `turn` writes the player's choice (the setting hud_parts) the other way round
inline Outcome PerformPanel(const Action& a, bool (*turn)(void* ctx, int part), void* ctx)
{
    Outcome o;
    if (a.subject >= static_cast<uint32_t>(hudparts::kCount) || !hudparts::kParts[a.subject].closes)
        return o.why = "no panel that closes: " + std::to_string(a.subject), o;
    if (!turn || !turn(ctx, static_cast<int>(a.subject)))
        return o.why = std::string("refused by the source: ") + hudparts::kParts[a.subject].key, o;
    o.answer = Answer::Done;
    return o;
}
// a maneuver ordered, as every adapter performs it: the subject must be one the row shows (else stale), then `press` (the game's:
// its own bar's button, core\game\maneuverbar.h) answers. What the game makes of the press it says itself (its voice, the row)
inline Outcome PerformManeuver(const Model& m, const Action& a, bool (*press)(void* ctx, int op), void* ctx)
{
    Outcome o;
    bool shown = false;
    for (const Maneuver& n : m.edges.maneuvers)
        shown = shown || (n.op.Has() && n.op.v == static_cast<int>(a.subject));
    if (!shown)
        return o.why = "stale: no maneuver " + std::to_string(a.subject), o;
    if (!press || !press(ctx, static_cast<int>(a.subject)))
        return o.why = "refused by the source: maneuver " + std::to_string(a.subject), o;
    o.answer = Answer::Done;
    return o;
}
// one of the Neural Net's windows opened, as every adapter performs it: the subject must be one the panel has a button for (else
// stale), then `open` (the game's: nnstrip.h PressWord) answers
inline Outcome PerformNnWindow(const Model& m, const Action& a, bool (*open)(void* ctx, int tab), void* ctx)
{
    Outcome o;
    bool shown = false;
    for (const NnWindow& n : m.edges.nn.windows)
        shown = shown || (n.tab.Has() && n.tab.v == static_cast<int>(a.subject));
    if (!shown)
        return o.why = "stale: no window " + std::to_string(a.subject), o;
    if (!open || !open(ctx, static_cast<int>(a.subject)))
        return o.why = "refused by the source: window " + std::to_string(a.subject), o;
    o.answer = Answer::Done;
    return o;
}
// the contact list's filter set, as every adapter performs it and whoever asks (a tab's click, the pad's LB filter chord: one
// action, one path): the subject one of ListFilter's (kFilterNone: none picked), then `set` (the game's: hud2.cpp SetListFilter)
// answers
inline Outcome PerformFilter(const Action& a, bool (*set)(void* ctx, int filter), void* ctx)
{
    Outcome o;
    if (a.kind != ActionKind::Filter || a.subject > static_cast<uint32_t>(kFilterNone))
        return o.why = "not a filter: " + std::to_string(a.subject), o;
    if (!set || !set(ctx, static_cast<int>(a.subject)))
        return o.why = "refused by the source: filter " + std::to_string(a.subject), o;
    o.answer = Answer::Done;
    return o;
}
} // namespace h2
