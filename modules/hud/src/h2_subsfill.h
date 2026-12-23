// HUD 2's subtitles (h2\h2_model.h Subs, drawn by the element `subs`, h2\h2_subs.h) from the board the Subtitles module posts
// (core\ui\subsbox.h): its lines as it laid them out, their ages carried to now (`late`: seconds since the post, the module's
// clock). A board older than kStaleSec is no frame's (the module stopped posting): nothing is handed in. Called by the game's
// adapter (h2_reads.cpp CoreFrame) every fill, in every scene. Pure: no game header, no mutable static.
#pragma once
#include "h2/h2_model.h"
#include "ui/subsbox.h"

namespace h2subsfill
{
constexpr double kStaleSec = 0.25;
// one line, `d` seconds after it was laid out
inline void Add(const subsbox::Line& l, float d, h2::Model& m)
{
    h2::SubLine s;
    s.rgb.Set(l.rgb & 0xFFFFFFu), s.hostile.Set(l.hostile), s.x.Set(l.x), s.top.Set(l.top), s.bottom.Set(l.bottom), s.px.Set(l.px), s.age.Set(l.age + d);
    if (l.gone >= 0)
        s.gone.Set(l.gone + d);
    if (l.text) // (0: the player's white - the look's own)
        s.text.Set(l.text & 0xFFFFFFu);
    for (const subsbox::Row& r : l.rows)
    {
        h2::SubRow o;
        o.text.Set(r.text), o.name.Set(r.name), o.y.Set(r.y);
        for (const subsbox::Row::Lit& w : r.lit) // (its strength at the post: the module's clock, at most a frame behind)
        {
            h2::SubLit x;
            x.from.Set(w.from), x.to.Set(w.to), x.k.Set(w.k);
            o.lit.push_back(x);
        }
        s.rows.push_back(o);
    }
    m.subs.lines.push_back(std::move(s));
}
// whether a scene's lines are still going (Board::crosses): the frame is theirs alone until they are out. None handed in (the module stopped posting): no
inline bool Crosses(const subsbox::Board& b, const h2::Model& m) { return b.crosses > 0 && !m.subs.lines.empty(); }
// the board's serial read (0: none handed in)
inline uint32_t Fill(const subsbox::Board& b, double late, h2::Model& m)
{
    m.subs = h2::Subs();
    if (b.size > 0) // (the player's setting, told while no line stands too: the letters made ahead at it, h2_ahead.h)
        m.subs.size.Set(b.size);
    if (b.serial == 0 || !(late >= 0 && late < kStaleSec))
        return 0;
    m.subs.box.Set(b.box);
    for (const subsbox::Line& l : b.lines)
        Add(l, static_cast<float>(late), m);
    return b.serial;
}
// a page's sample line (core\ui\options_kit.h Sample), beside whatever the board holds: straight into the frame's model, never on the board,
// which the module begins anew each frame, over the menus too - a line put there from here was gone before the next fill read it
inline void Sample(const subsbox::Line& l, bool box, h2::Model& m) { m.subs.box.Set(box), Add(l, 0, m); }
} // namespace h2subsfill
