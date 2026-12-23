// HUD 2's edges (h2_edges.h): the line spoken to the player at the top centre with its head, and the box the player types
// into at the foot of the side chat. (The side chat itself and how a speaker is named: h2_edges.cpp.)
#include "h2_edges_kit.h"
#include "h2_kinds.h" // (CutOver)

#include "ui/linebreak.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace h2
{
namespace edgekit
{
namespace
{
// THE NARROW TOP (lane_scratch\hudlang\sidechat.md section 6, one rule by the free room, never by a screen's size): the head
// left of the words; the words' column down to kColLeast and the head smaller, as tall as the words' box at most and down to
// kHeadLeast; the head over the name
// where the clear centre leaves the height; then the name and the words alone. The words keep their size, fill up to three rows
// a page and turn pages (core\ui\linebreak.h FillPages), so none of them is cut
constexpr float kColLeast = 226;    // (u: so the head has its room in a drawer of the narrowest maneuver row, the Bounty Hunters')
constexpr float kColFree = 560;     // (u: the words' widest with no panel to fill: out of the screen's edge, as wide as they are, a long row would lie over its neighbours)
constexpr float kOpenTop = 40;     // (u: how far over the drawer's edge its panel is painted: past every house's corner)
constexpr float kHeadLeast = 76;    // (u: 48 px at 800 x 600, u 0.64 there, under which a face is not one)
struct Type // what linebreak measures with
{
    Painter* p;
    float px;
};
int WidthOf(const std::wstring& s, const void* ctx)
{
    const Type& t = *static_cast<const Type*>(ctx);
    return static_cast<int>(ceilf(t.p->Width(s, t.px)));
}
constexpr float kReadWordS = 0.2f; // (s: a word read, at the full light of a page that turns)
constexpr size_t kPageRows = 3; // (a page's rows at most)
// when each word is said (s; ChatLine::starts)
std::vector<float> WordStarts(const std::wstring& s)
{
    std::vector<float> out;
    for (size_t a = 0; a < s.size();)
    {
        const size_t b = std::min(s.size(), s.find(L',', a));
        const int ms = _wtoi(s.substr(a, b - a).c_str());
        out.push_back(ms < 0 ? -1.0f : static_cast<float>(ms) / 1000);
        a = b + 1;
    }
    return out;
}
// the line's pages at a column, filled (linebreak::FillPages), each turning when its first word is said (`starts`; not known: by its
// share of the letters); the widest row and the tallest page into `o`. `least` over 0: the box is as wide as its words, its name that wide -
// no wider then than its rows need, so it covers no more of the screen than they do
void Pages(Painter& p, const std::wstring& text, const std::wstring& starts, float px, float col, float least, float live, EdgeState::Spoken& o)
{
    RoleAs vo(p, kRoleListRow);
    const Type type{&p, px};
    linebreak::Fit fit{WidthOf, &type, std::max(1, static_cast<int>(col)), 0};
    std::vector<std::wstring> w;
    for (std::wstring& s : linebreak::SplitWords(text)) // (a word wider than the column in the pieces that fit it: the flight HUD's one wrap rule)
        if (WidthOf(s, &type) <= fit.maxW)
            w.push_back(std::move(s));
        else
            for (std::wstring& piece : Wrap(p, kRoleListRow, s, px, col, col))
                w.push_back(std::move(piece));
    if (least > 0)
        fit.maxW = linebreak::NarrowRow(fit, w, static_cast<int>(ceilf(least)));
    std::vector<float> chars;
    std::vector<std::pair<size_t, size_t>> shown; // (each page's words)
    o.pages.clear(), o.turns.clear(), o.rows = 1;
    for (const linebreak::RowSpans& page : linebreak::FillPages(fit, w, kPageRows))
    {
        std::vector<std::wstring> rows;
        float n = 0;
        for (const auto& r : page)
        {
            rows.push_back(linebreak::Join(w, r.first, r.second));
            n += static_cast<float>(rows.back().size() + 1), o.textW = std::max(o.textW, p.Width(rows.back(), px));
        }
        o.rows = std::max(o.rows, static_cast<int>(rows.size()));
        chars.push_back(n), shown.push_back({page.front().first, page.back().second}), o.pages.push_back(std::move(rows));
    }
    for (const auto& t : linebreak::PageTimes(chars, static_cast<float>(std::max<size_t>(1, text.size())), live, shown, 0, w.size(), WordStarts(starts)))
        o.turns.push_back(t.first);
}
} // namespace

bool HasHead(const Model& m, const LifeNow& life, const ChatLine& l)
{
    return m.comm.head.Has() && m.comm.head.v && HeadLight(m.comm, life) > 0 && !(l.portrait.Has() && !l.portrait.v);
}

// the spoken line at the top (sidechat.md 4.1, 6): ONE speaker; the head (h2_comm.h; a speaker with none: the box closes over
// its place; one that fades away before the words do leaves its place empty, EdgeState::Spoken::headed), the full name and faction over the words. D1 (the element's form bare): two lit lines from the head's top and
// bottom corners, as long as the words, the writing between them; D2 (panel): the house's panel round name and words, joined to the head -
// A DRAWER (the maintainer, 21 Dec 2026 16:43; ElementDef::drawerDown): the head and the panel hang from the box's top edge, the
// panel open there and as wide as the box
float BodySpoken(Env& v, float x0, float y0, float x1)
{
    const Model& m = v.m;
    const EdgesLook& k = v.k;
    if (m.edges.spoken.empty() || !v.st)
        return 0;
    const ChatLine& l = m.edges.spoken.front();
    EdgeState::Spoken& o = v.st->spoken;
    const float u = v.u, namePx = v.el.title * u, px = v.el.text * u, pitch = v.el.pitch * u;
    const bool panel = v.el.form != kEdgeBare;
    const float inset = panel ? 12 * u : 0, gapU = 12 * u;
    const float topIn = panel && v.st->atEdge ? 0 : inset; // (out of the screen's edge there is no outline over the words: the row's own air over its letters is the room)
    const float foot = HeadRoom(k.head, u); // (the emitter's room under a free bust)
    // JOINED (OW 2609-2611, "our one behavior"): hanging from a panel of its width it has no outline of its own: that panel's grows round
    // it (ElementOut::down), as the panels with an LB drawer do; the head stands in it, so far clear of its line
    const bool joined = panel && v.st->hangs;
    const float clear = joined ? 6 * u : 0, beyond = joined ? clear : gapU; // (... and what its place takes beside its own width)
    const Named n = NameOf(m, l, true);
    if (!v.c) // (measured: the paint draws what its measure laid out)
    {
        const std::wstring text = l.text.Has() ? l.text.v : std::wstring(), starts = l.starts.Has() ? l.starts.v : std::wstring();
        const uint64_t line = Hash().S(text).S(n.name).h, by = Hash().S(n.name).h;
        const bool head = HasHead(m, v.life, l) || (o.headed && o.line == line);
        const float live = l.live.Has() ? l.live.v : 0, roomW = x1 - x0, roomH = v.st->roomH > 0 ? v.st->roomH : 1e9f;
        const uint64_t key = TrimKey(Hash().S(text).S(starts).S(n.name).I(head).F(topIn).F(clear).F(roomW).F(roomH).F(live).I(static_cast<int64_t>(v.st->lookKey)).I(v.p.VoiceOf()), v.p, u, v.in);
        if (key != o.key)
        {
            o = EdgeState::Spoken(), o.key = key, o.line = line, o.headed = head, o.by = by;
            const float full = k.head.Side() * u, least = std::min(full, kHeadLeast * u), colLeast = kColLeast * u;
            auto blockH = [&](size_t names, int rows) { return pitch * (static_cast<float>(names) + rows) + topIn + inset; };
            auto lay = [&](float hs, bool above, float col) {
                o.head = hs, o.above = above, o.col = std::min((joined ? k.spokenW : std::min(k.spokenW, kColFree)) * u, col), o.textW = 0;
                o.who = Wrap(v.p, kRoleListRow, n.name, namePx, o.col, o.col);
                o.who.resize(std::max<size_t>(1, o.who.size()));
                float least = joined ? 0.0f : 1.0f;
                if (RoleAs vo(v.p, kRoleListRow); !joined)
                    for (const std::wstring& w : o.who)
                        least = std::max(least, w.empty() ? 0 : std::min(o.col, v.p.Width(w, namePx)));
                Pages(v.p, text, starts, px, o.col, least, live, o);
                const float bh = blockH(o.who.size(), o.rows);
                if (!above && hs > 0 && (hs < full || joined)) // (short of room, or in the words' own outline: as tall as the words)
                    o.head = std::max(least, std::min(hs, bh - foot - 2 * clear));
                return (above ? hs + foot + gapU / 2 + bh : std::max(o.head + foot + 2 * clear, bh)) <= roomH;
            };
            const float beside = roomW - 2 * inset - beyond - colLeast, over = roomH - blockH(1, 2) - foot - gapU / 2;
            const bool stands = (head && beside >= least && lay(std::min(full, beside), false, roomW - 2 * inset - beyond - std::min(full, beside))) ||
                                (head && roomW - 2 * inset >= colLeast && over >= least && lay(std::min(full, over), true, roomW - 2 * inset));
            if (!stands)
                lay(0, false, std::max(colLeast, roomW - 2 * inset));
            RoleAs vo(v.p, kRoleListRow);
            for (const std::wstring& w : o.who)
                o.textW = std::max(o.textW, w.empty() ? 0 : std::min(o.col, v.p.Width(w, namePx)));
        }
        v.st->page = 0;
        for (size_t i = 1; i < o.turns.size() && l.age.Has() && l.live.Has(); ++i)
            if (l.age.v >= o.turns[i])
                v.st->page = static_cast<int>(i);
        v.st->headRows = HeadRows(k.head, m.comm, v.life, o.head, v.p.RowPeriod());
        v.st->headLight = HasHead(m, v.life, l) ? Quant(HeadLight(m.comm, v.life)) : 0;
        v.st->said.assign(1, 1.0f); // (its drawer brings it, and crosses it with what it held before: Frame::Slides)
    }
    const float hs = o.head, headH = hs > 0 ? hs + foot + (o.above ? 0 : 2 * clear) : 0, side = hs > 0 && !o.above ? hs + beyond : 0;
    const float blockH = pitch * (static_cast<float>(std::max<size_t>(1, o.who.size())) + o.rows) + topIn + inset, bodyH = o.above ? blockH : std::max(headH, blockH), h = bodyH + (o.above ? headH + gapU / 2 : 0);
    const float tx = x0 + side + inset, by = y0 + (h - bodyH) + (bodyH - blockH) / 2, yt = by + topIn, hy = o.above ? y0 : y0 + (bodyH - headH) / 2 + clear;
    // CENTRED (the maintainer, 23 Dec 2026: "I want the subtitles to be center-aligned in their drawer"): the name's rows and the words' on the
    // middle of the outline they stand in, beside a head of the room it leaves, a head over them on it too. Each by its whole width, so none
    // moves as a page turns
    const float left = joined || !(side > 0) ? x0 + side : x0 + side - gapU / 2, mid = panel ? (left + x1) / 2 : tx + o.textW / 2, hx = side > 0 ? x0 + clear : mid - hs / 2;
    const bool paged = v.st->page < static_cast<int>(o.pages.size());
    v.need = std::max(v.need, std::max(side + o.textW + 2 * inset, hs));
    if (v.draw)
    {
        const float lx1 = panel ? x1 : tx + o.textW + inset;
        Lists& ls = v.p.Out();
        size_t from[kLayers];
        for (int L = 0; L < kLayers; ++L)
            from[L] = ls.v[L].size();
        const size_t had = ls.frames.size();
        if (joined) // (its place alone, for the slide: what it holds comes with its foot)
        {
            Framed f;
            f.x0 = x0, f.y0 = y0, f.x1 = x1, f.y1 = y0 + h;
            std::copy(from, from + kLayers, f.first), std::copy(from, from + kLayers, f.end);
            ls.frames.push_back(f);
        }
        else if (panel) // D2: the house's panel round name and words, from the head's edge (a head over them: round both)
            FrameBox(v, kEdgePanel, x0 + side - (side > 0 ? gapU / 2 : 0), y0 - kOpenTop * u, lx1, y0 + h);
        else // D1: the two lit lines (with no head, the block's own; brighter while the voice is heard)
        {
            const float la = hs > 0 ? 0.9f : 1.0f, ya = side > 0 ? hy : yt - 4 * u, yb = side > 0 ? hy + hs : yt + blockH + 4 * u;
            for (float yy : {ya, yb})
                v.p.Line({{side > 0 ? x0 + hs : tx, yy}, {lx1, yy}}, 1.5f, kFamFrame, la, 0.4f, 0.4f);
        }
        if (panel && !joined) // (the panel and the head's plate end at the drawer's edge, their light too: the same standing and on the way)
            CutOver(ls, from, had, y0);
        if (hs > 0 && v.c && v.st->headLight > 0)
        {
            const InDrawer face(ls, &Lists::face);
            for (int L = 0; L < kLayers; ++L)
                from[L] = ls.v[L].size();
            PaintHead(*v.c, k.head, m.comm.head.v, hx, hy, hs, v.st->headLight);
            if (panel && !joined)
                CutOver(ls, from, ls.frames.size(), y0);
            v.c->e.whose = Hash().I(static_cast<int64_t>(o.by)).I(m.comm.face.Has() ? m.comm.face.v : 0).h;
        }
        if (v.c)
        {
            // (another line: the last one goes first, then it comes. So a page of the same one's, where each keeps its reading time at that;
            // else the two cross)
            const auto reads = [&](int page) {
                const size_t i = static_cast<size_t>(page);
                float words = 0;
                for (const std::wstring& r : o.pages[i])
                    words += 1 + static_cast<float>(std::count(r.begin(), r.end(), L' '));
                return (i + 1 < o.turns.size() ? o.turns[i + 1] : l.live.Has() ? l.live.v : 1e9f) - o.turns[i] >= kDrawerOut + kDrawerIn + kReadWordS * words;
            };
            const int page = v.st->page;
            v.c->e.holds = Hash().I(static_cast<int64_t>(o.line)).I(page).h;
            v.c->e.turns = page == 0 || (paged && static_cast<size_t>(page) < o.turns.size() && reads(page - 1) && reads(page));
        }
        if (panel && ls.frames.size() == had + 1) // (on its way: a page of fewer rows than its line's tallest stands until the foot is at its last)
        {
            Framed& f = ls.frames.back();
            const float rows = static_cast<float>(o.who.size() + (paged ? o.pages[static_cast<size_t>(v.st->page)].size() : 0));
            const float words = y0 + h - inset - (yt + pitch * rows), face = hs > 0 && !o.above ? y0 + h - clear - foot - (hy + hs) : words;
            f.fromFoot = true, f.middle = !joined, f.soft = pitch / 2, f.slack = std::max(0.0f, std::min(words, face));
        }
    }
    if (v.c)
        OpenHead(*v.c, hy, v.st->headRows);
    float y = yt;
    std::optional<InDrawer> held; // (the name and the words: SayIn's, into the kept block)
    if (v.draw && v.c)
        held.emplace(v.c->e.kept);
    for (const std::wstring& w : o.who)
        SayIn(v, mid, y, pitch, w, namePx, n.rgb, 1, 1, "ma"), y += pitch;
    if (paged)
        for (const std::wstring& r : o.pages[static_cast<size_t>(v.st->page)])
            SayIn(v, mid, y, pitch, r, px, kLookWhite, 1, 1, "ma"), y += pitch;
    return h;
}

// ---- the typing box (sidechat.md section 5; OW 1529, 650): the side chat's own drawer at its foot, as wide, no panel (the maintainer,
// 22 Dec 2026: "It shouldn't look like a full on panel, it should have the more minimalistic aesthetic of a drawer"): the chat's rail
// goes on down beside it, one thin line under what is typed. The words white as the chat's, a caret where the game's own edit has it; in
// multiplayer the receiver's word before the text, as the game names it. A long text takes a second row, then its end stays in view with
// "..." at its start. At its foot the keys that send and close it, small (his card of 10 Dec 00:14, "Add key hints"). It comes out from
// under the chat and goes back (Framed::fromFoot)
bool TypingOpen(const Model& m) { return m.edges.typing.open.Has() && m.edges.typing.open.v; }
namespace
{
constexpr float kCaretU = 2.5f; // (the caret's width, u)
// `s` from `from` on in rows [a, b), the first `first` px wide, the others `room`; true when `caret` stands in them
bool RowsFrom(Painter& p, const std::wstring& s, size_t from, size_t caret, float px, float first, float room, int most,
              const std::wstring& lead, std::vector<std::pair<size_t, size_t>>& out)
{
    out.clear();
    size_t at = from;
    while (static_cast<int>(out.size()) < most)
    {
        const float r = (out.empty() ? first : room) - (out.empty() && !lead.empty() ? p.Width(lead, px) : 0);
        size_t b = at;
        while (b < s.size() && p.Width(s.substr(at, b + 1 - at), px) <= r)
            ++b;
        if (b < s.size() && static_cast<int>(out.size()) + 1 < most) // (broken at the last space that fits; a longer word at the letter)
        {
            const size_t sp = s.rfind(L' ', b);
            if (sp != std::wstring::npos && sp > at)
                b = sp + 1;
        }
        out.push_back({at, b});
        if (b >= s.size() || b == at)
            break;
        at = b;
    }
    return caret <= out.back().second;
}
// the box's foot row from y down: each key's chip and what it does, the word as high as the chip's letters; too narrow for
// the words, the chips alone. Its height (0: no key known)
float TypingKeys(Env& v, float x0, float y, float width)
{
    const Typing& t = v.m.edges.typing;
    const std::pair<const Binding*, const std::wstring*> keys[] = {{&t.send, &v.k.sendWord}, {&t.close, &v.k.closeWord}};
    const float u = v.u, px = v.p.LabelPx(), chipH = v.p.SignH(), gap = 5 * v.p.GroupU(), between = 14 * v.p.GroupU();
    Env dry{v.m, v.in, v.k, v.el, v.p, u, v.rows, false, nullptr, v.st, v.life};
    float chips = 0, words = 0;
    int n = 0;
    for (const auto& k : keys)
        if (const float w = Chip(dry, *k.first, 0, 0); w > 0)
            chips += w + (n ? between : 0), words += gap + Say(dry, kRoleListRow, 0, 0, chipH, *k.second, px, "la", 0, 0), ++n;
    if (!n)
        return 0;
    const float rowH = chipH + 2 * Painter::kChipLight * u;
    if (!v.draw)
        return rowH;
    float x = x0;
    for (const auto& k : keys)
        if (const float w = Chip(v, *k.first, x, y + (rowH - chipH) / 2); w > 0)
        {
            x += w;
            if (chips + words <= width)
                x += gap, x += SayIn(v, x, y, rowH, *k.second, px, kLookWhite, 0.86f, 1);
            x += between;
        }
    return rowH;
}
} // namespace
float BodyTyping(Env& v, float left, float y0, float x1)
{
    const Typing& t = v.m.edges.typing;
    if (!TypingOpen(v.m) || !v.st)
        return 0;
    const float u = v.u, px = v.el.text * u, pitch = v.el.pitch * u, x0 = left + v.k.railGap * u, width = std::max(1.0f, x1 - x0), caretW = std::max(1.0f, roundf(kCaretU * u));
    EdgeState::Typed& o = v.st->typed;
    const std::wstring to = t.to.Has() && !t.to.v.empty() ? Upper(t.to.v) + L" >" : std::wstring();
    RoleAs vo(v.p, kRoleListRow);
    const float toW = to.empty() ? 0 : v.p.Width(to, px) + 6 * u;
    if (!v.c)
    {
        const std::wstring s = t.text.Has() ? t.text.v : std::wstring();
        const size_t caret = t.caret.Has() && t.caret.v >= 0 ? std::min(s.size(), static_cast<size_t>(t.caret.v)) : s.size();
        const int most = std::max(1, std::min(kTypedRows, v.rows));
        const uint64_t key = TrimKey(Hash().S(s).I(static_cast<int64_t>(caret)).I(most).F(width).F(toW).F(px).I(v.p.VoiceOf()), v.p, u, v.in);
        if (key != o.key)
        {
            const float first = std::max(1.0f, width - toW - caretW), room = std::max(1.0f, width - caretW);
            std::vector<std::pair<size_t, size_t>> rows;
            size_t from = 0;
            while (!RowsFrom(v.p, s, from, caret, px, first, room, most, from ? L"..." : L"", rows) && from < caret)
                ++from;
            // (a cut inside a word goes on to the next word's start, while the caret is past it)
            if (const size_t gap = from && s[from - 1] != L' ' ? s.find(L' ', from) : std::wstring::npos; gap < caret)
                RowsFrom(v.p, s, from = gap + 1, caret, px, first, room, most, L"...", rows);
            o = EdgeState::Typed(), o.key = key;
            for (size_t i = 0; i < rows.size(); ++i)
            {
                const std::wstring lead = i == 0 && from ? L"..." : L"";
                o.rows.push_back(lead + s.substr(rows[i].first, rows[i].second - rows[i].first));
                if (caret >= rows[i].first && caret <= rows[i].second)
                    o.caretRow = static_cast<int>(i), o.caretX = v.p.Width(lead + s.substr(rows[i].first, caret - rows[i].first), px);
            }
        }
    }
    float y = y0 + kTypedAir * u;
    if (v.draw) // (its tick on the rail, as each of the chat's lines has one: white, this line is the player's now)
        v.p.InkLine({{left, y + pitch / 2}, {left + v.k.railTick * u, y + pitch / 2}}, v.k.railW, 1);
    for (size_t i = 0; i < o.rows.size(); ++i, y += pitch)
    {
        RowFrom(v, i + 1, y);
        float x = x0;
        if (i == 0 && !to.empty())
            SayIn(v, x, y, pitch, to, px, v.p.LookOf().fam[kFamKeyGrey][0], 0.86f, 1), x += toW;
        SayIn(v, x, y, pitch, o.rows[i], px, kLookWhite, 1, 1);
        if (v.draw && v.c && static_cast<int>(i) == o.caretRow)
        {
            const Cap cap = CapAt(v.p, kRoleListRow, px);
            const float cx = roundf(x + o.caretX + 1.5f * u), ch = cap.H() / 2 + 2 * u, cy = y + pitch / 2;
            v.p.Cell({{cx, cy - ch}, {cx + caretW, cy - ch}, {cx + caretW, cy + ch}, {cx, cy + ch}}, kFamIce, true, v.c->e.kept.v[kLCells]);
        }
    }
    RowFrom(v, 0, y); // (its keys)
    if (v.draw)
        v.p.Line({{x0, y + kTypedEdge * u / 2}, {x1, y + kTypedEdge * u / 2}}, 1.0f, kFamFrame, 0.7f, 0.3f, 0.4f);
    y += kTypedEdge * u;
    y += TypingKeys(v, x0, y, width);
    if (v.draw) // (the chat's rail on down to its foot; its place alone, for the slide: BodySpoken's)
    {
        v.p.Line({{left, y0 - 2 * u}, {left, y - 2 * u}}, v.k.railW, kFamFrame, 0.8f, 0.3f, 0.4f);
        Lists& ls = v.p.Out();
        Framed f;
        f.x0 = left, f.y0 = y0, f.x1 = x1, f.y1 = y, f.fromFoot = true;
        for (int L = 0; L < kLayers; ++L)
            f.first[L] = f.end[L] = ls.v[L].size();
        ls.frames.push_back(f);
    }
    v.need = std::max(v.need, x1 - left);
    return y - y0;
}
} // namespace edgekit
float SpokenReach(const FrameIn& in, float u)
{
    if (!in.edges || !in.edges->el[kEdgeSpoken].show)
        return 0;
    const EdgesLook& k = *in.edges;
    return (std::min(k.spokenW, edgekit::kColFree) + 2 * 12) * u / 2; // (BodySpoken's: the words, the panel's insets)
}
} // namespace h2
