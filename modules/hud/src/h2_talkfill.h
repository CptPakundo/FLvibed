// HUD 2's who-is-talking facts (h2\h2_edges_model.h ChatLine: edges.chat, the side chat; edges.spoken, the top slot's one
// line) from the box the Subtitles module posts into (core\ui\talk.h: the one-speaker rule decided there), at the box's
// own clock. Called by the game's adapter (h2_reads.cpp CoreFrame) while the chat and spoken rows stand.
// Facts only: the drawing (short names, marks, live / heard / gone) is the edges kind's (h2\h2_edges.cpp).
// Part of HUD 2's game-free side: no game header, no mutable static.
#pragma once
#include "h2/h2_comm.h" // kTalkOutS
#include "h2/h2_model.h"
#include "ui/talk.h"

namespace h2talkfill
{
constexpr double kForgetSec = 900; // a side-chat message older than this is not handed on: how far back its history goes (the game's own log has it all)
inline void Line(const talk::Line& t, double now, h2::ChatLine& c)
{
    c.who.Set(t.name);
    c.text.Set(t.text);
    if (t.from)
        c.id.Set(t.from);
    else
        c.id.SetNone();
    if (t.faction.empty())
        c.faction.SetNone();
    else
        c.faction.Set(t.faction);
    c.rel.Set(t.rel);
    c.rgb.Set(t.rgb);
    if (t.ink)
        c.ink.Set(t.ink);
    else
        c.ink.SetNone();
    c.cls.Set(t.cls);
    c.age.Set(static_cast<float>(now - t.start));
    c.live.Set(t.live);
    c.portrait.Set(t.portrait);
    c.own.Set(t.own);
    c.past.Set(t.past);
    if (t.starts.empty())
        c.starts.SetNone();
    else
        c.starts.Set(t.starts);
}
inline void Fill(const talk::Box& b, h2::Model& m)
{
    const double now = b.Now();
    m.edges.chat.clear(), m.edges.spoken.clear();
    for (const talk::Line& t : b.side)
        if (now - t.start < kForgetSec)
        {
            h2::ChatLine c;
            Line(t, now, c);
            m.edges.chat.push_back(c);
        }
    if (b.hasTop && now - b.top.start < static_cast<double>(b.top.live) + 1.0) // (its fade after it: the kind's)
    {
        h2::ChatLine c;
        Line(b.top, now, c);
        m.edges.spoken.push_back(c);
    }
}
// the Neural Net's line for its panel (edges.nn.said): the box's one line until its fade after it is over (the
// fade is the kind's, h2_comm.h TalkOut, kTalkOutS: no longer, the panel may stand for the line alone), else none. Called while the panel
// draws the Neural Net's lines (Box::nnCore)
inline void FillNn(const talk::Box& b, h2::Model& m)
{
    const double now = b.Now();
    h2::NnSaid& s = m.edges.nn.said;
    if (!b.hasNn || b.nn.text.empty() || now - b.nn.start >= static_cast<double>(b.nn.live) + h2::kTalkOutS)
        return s.text.SetNone(), s.severity.SetNone(), s.age.SetNone(), s.live.SetNone();
    s.text.Set(b.nn.text);
    s.severity.Set(b.nn.severity);
    s.age.Set(static_cast<float>(now - b.nn.start));
    s.live.Set(b.nn.live);
}
} // namespace h2talkfill
