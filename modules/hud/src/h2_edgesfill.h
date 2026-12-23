// HUD 2's top left and edges' facts (h2\h2_edges_model.h, plan_050 unit 10) filled from what the game side already reads
// each frame: HUD 2's model (hud2_impl.h: the nav block's lines, the alert cards with their kinds, the flight notice, the
// context prompts, the ship's name and class). Called by the game's adapter (h2_reads.cpp) right after
// h2gamefill::Fill, in a flight frame only. Pure: no game call.
// Fails closed as Fill does: a binding not filled stays unknown; an alert whose kind was not said (-1) is not handed on; a
// line HUD 2's model writes every frame and left empty is NONE (read: nothing to say), never the last frame's. The tooltip
// is filled after this: a button's hover help (HelpUnder: the mode bar's, the Neural Net's), else the game's own (h2_reads.cpp
// HelpFill).
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "h2/h2_model.h"
#include "hud2_impl.h"
#include "hud2_simfill.h" // (CtxSide: a prompt's lane)

#include <algorithm>
#include <climits>
#include <cmath>

namespace h2edgesfill
{
inline void Line(h2::Fact<std::wstring>& f, const std::wstring& w)
{
    if (w.empty())
        f.SetNone();
    else
        f.Set(w);
}
inline void Key(h2::Binding& b, const hud2::Prompt& p)
{
    const bool glyph = p.btn != glyphs::COUNT;
    if (!glyph && p.key.empty())
        return;
    if (glyph)
        b.glyph.Set(static_cast<int>(p.btn));
    else
        b.glyph.SetNone();
    if (p.key.empty())
        b.key.SetNone();
    else
        b.key.Set(p.key);
    b.hold.Set(p.hold);
}
// the hover help of a button of HUD 2's under the pointer, at its box's foot (px); no words: none of its own
inline void HelpUnder(const std::wstring& words, float x0, float x1, float foot, h2::Model& out)
{
    if (!words.empty() && out.given.W > 0 && out.given.H > 0)
        out.edges.tip.text.Set(words), out.edges.tip.x.Set((x0 + x1) / 2 / out.given.W), out.edges.tip.y.Set(foot / out.given.H);
}
inline int Credits(long long v) { return static_cast<int>(std::max<long long>(INT_MIN, std::min<long long>(INT_MAX, v))); }

// the characters of Model::info the mission's time has at its start (Model::timer, first in it with the dot after it): the Neural
// Net's time is a fact of its own
inline size_t InfoTimed(const hud2::Model& m)
{
    return m.timer.empty() || m.info.compare(0, m.timer.size(), m.timer) ? 0 : std::min(m.info.size(), m.timer.size() + 3);
}

// `kinds`: what the current alert card [0] and the held ones [1], [2] are about (hud2_data.h AlertKinds); a frame that
// is not a flight frame (the given's scene, set by h2gamefill::Fill first) leaves every fact unknown. `modal`: a window of the
// pad's has its buttons (Context::modal), no prompt of the flight's is true then
inline void Fill(const hud2::Model& m, const int kinds[3], h2::Model& out, bool modal = false)
{
    if (out.given.scene != h2::kSceneFlight)
        return;
    h2::Edges& e = out.edges;
    // ---- the Neural Net panel (hud2_parts.cpp DrawNav's lines)
    h2::NeuralNet& n = e.nn;
    Key(n.key, m.neuro);
    n.news.Set(m.news);
    Line(n.objective, m.cine ? std::wstring() : m.objective);
    if (std::isfinite(m.protect) && m.protect >= 0)
        n.protect.Set(std::min(1.0f, m.protect));
    else
        n.protect.SetNone();
    if (m.man)
    {
        Line(n.maneuver, m.manName), Line(n.dest, m.manDest), Line(n.eta, m.eta);
        if (std::isfinite(m.progress) && m.progress >= 0)
            n.progress.Set(std::min(1.0f, m.progress));
        else
            n.progress.SetNone();
    }
    else
        n.maneuver.SetNone(), n.dest.SetNone(), n.progress.SetNone(), n.eta.SetNone();
    // turret view (OW 1971: "a short note of who is flying: you or the autopilot"): FLvibed's autopilot or a maneuver of the game's, else
    // the player, by the game's own name for it; not read yet: not said
    Line(n.view, m.turret ? L"TURRET VIEW" : L"");
    Line(n.flies, !m.turret || (!m.ap && m.manRun < 0) ? L"" : m.ap || m.manRun > 0 ? L"AUTOPILOT" : L"FREE FLIGHT");
    Line(n.place, m.placeLeft > 0 ? m.place : std::wstring());
    Line(n.where, m.where);
    Line(n.event, m.event);
    Line(n.time, m.timer);
    Line(n.info, m.info.substr(InfoTimed(m)));
    if (m.infoTractor > 0)
        n.infoTractor.Set(m.infoTractor - static_cast<int>(InfoTimed(m)));
    else
        n.infoTractor.SetNone();
    n.radiation.Set(m.radiation);
    n.lag.Set(m.lag);
    // ---- the alerts: the current card and the ones it pushed down, newest first, by their kinds
    auto alert = [&](int kind, float left, bool out_, const hud2::Prompt* answer, int nAnswers, const std::wstring& none) {
        if (kind < 0 || kind >= h2::kAlerts || !(left > 0))
            return;
        if (h2::IsWarning(kind))
        {
            h2::Warning w;
            w.kind.Set(kind), w.left.Set(left), w.out.Set(out_);
            if (nAnswers > 0)
                Key(w.answer, answer[0]);
            else
                w.answer.glyph.SetNone(), w.answer.key.SetNone(), w.answer.hold.SetNone();
            e.warnings.push_back(w);
        }
        else
        {
            h2::ShortNote s;
            s.kind.Set(kind), s.left.Set(left);
            if (kind == h2::kAlertTractor && !none.empty())
                s.detail.Set(none); // (the tractor's reason in the game's own words: hud2_data.cpp AlertTractor)
            else
                s.detail.SetNone();
            e.notes.push_back(s);
        }
    };
    if (!m.alert.empty())
        alert(kinds[0], m.alertLeft, m.nAlertPrompts == 0 && !m.alertNone.empty(), m.alertPrompts, m.nAlertPrompts, m.alertNone);
    for (int i = 0; i < 2; ++i)
    {
        const hud2::AlertCard& h = m.held[i];
        if (!h.text.empty())
            alert(kinds[1 + i], h.left, h.n == 0 && !h.none.empty(), h.prompts, h.n, h.none);
    }
    // ---- the flight notice
    h2::Notice& t = e.notice;
    if (m.notice.Up() && !m.notice.Empty())
    {
        if (m.notice.credits)
            t.gain.Set(Credits(m.notice.gain)), t.cash.Set(Credits(m.notice.cash));
        else
            t.gain.SetNone(), t.cash.SetNone();
        for (int i = 0; i < m.notice.nItems && i < hud2notice::kMaxItems; ++i)
        {
            const hud2notice::Item& it = m.notice.items[i];
            h2::Loot l;
            if (!it.name.empty())
                l.name.Set(it.name);
            l.count.Set(it.count), l.full.Set(it.full);
            t.loot.push_back(l);
        }
        t.more.Set(m.notice.nExtra);
        t.alpha.Set(std::max(0.0f, std::min(1.0f, m.notice.alpha)));
    }
    else
        t.gain.SetNone(), t.cash.SetNone(), t.more.SetNone(), t.alpha.SetNone();
    // ---- the context prompts, and in calm flight on the pad the target picker (tap) and the action wheel (hold): the pad
    // prompt bar folded into the prompts (unit 4 card 7, OW 1287)
    // Each in its lane (hud2_simfill.h CtxSide, three a lane: OW 2215 "Split by kind"); the picker and the wheel by the same rule
    auto prompt = [&](const hud2::Prompt& p, int lane) {
        if (p.label.empty())
            return;
        h2::Prompt q;
        Key(q.key, p);
        if (q.key.glyph.IsUnknown() && q.key.key.IsUnknown())
            return;
        // (a button pressed twice says so in the word: the model's button has a mark for a hold alone, h2_model.h Binding)
        q.word.Set(p.twice ? presets::PressMark(2) + (L" " + p.label) : p.label);
        q.lane.Set(lane);
        e.prompts.push_back(q);
    };
    for (int i = 0; i < m.nLanes && i < static_cast<int>(std::size(m.lanes)); ++i)
        prompt(m.lanes[i], m.lanes[i].side);
    if (!modal && !m.kbm && m.state == hud2::State::Calm && !m.target)
        prompt(m.pickerBtn, hud2::CtxSide(presets::Action::TargetPicker, nullptr)), prompt(m.wheelBtn, hud2::CtxSide(presets::Action::ActionWheel, nullptr));
    // ---- the own ship's name and class
    if (!m.shipName.empty())
        e.ship.name.Set(m.shipName);
    if (!m.shipClass.empty())
        e.ship.cls.Set(m.shipClass);
}
} // namespace h2edgesfill
