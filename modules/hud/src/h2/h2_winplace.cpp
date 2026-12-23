// Where everything of a window stands (h2_winlay.h Lay): its panel by its words, its tabs, the boxed pop-up, the window by a point, a
// page's room and what moves in it (the card's fold, the list in hand). How its panes share that room: h2_winsize.cpp.
#include "h2_winlay.h"

namespace h2
{
namespace
{
float PadOf(const WinSizes& z, const Window& w) { return w.frame == kFrameNone ? 0 : z.inset; }
} // namespace
// one panel round its lists (a pop-up: the question over them, under them what comes of it and the verbs); its question
// larger than its lists' heads
bool Boxed(const Window& w) { return w.frame == kFrameWindow && !w.panes.empty(); }
namespace
{
// (its acts drawn as plates in a pane of theirs, not as its prompt line)
bool ActsPane(const Window& w) { return std::any_of(w.panes.begin(), w.panes.end(), [](const WinPane& q) { return q.kind == kPaneActs; }); }
} // namespace
bool Plated(const Window& w)
{
    return w.frame == kFrameWindow && w.panes.empty() && !w.acts.empty() &&
           std::none_of(w.acts.begin(), w.acts.end(), [](const WinAct& a) { return a.key.glyph.Has() || a.key.key.Has() || a.also.glyph.Has() || a.also.key.Has(); });
}
float HeadPx(const WinSizes& z, const Window& w) { return Boxed(w) ? z.cardName : z.title; }
namespace
{
std::vector<std::vector<WinTab>> TabLines(const std::vector<WinTab>& tabs, bool lines)
{
    std::vector<std::vector<WinTab>> all;
    for (const WinTab& t : tabs)
    {
        if (all.empty() || (lines && all.back().back().group != t.group))
            all.emplace_back();
        all.back().push_back(t);
    }
    return all;
}
} // namespace
// its tabs, line under line; the widest line
float TabsBlock(Painter& p, const WinSizes& z, const Window& w, TabFit fit, float x, float mid, float pitch, const TabsInk* draw, std::vector<Box4>* boxes,
                TabRound* round)
{
    if (fit.shown > 0)
        return TabStrip(p, z, w.tabs, fit, x, mid, draw, boxes);
    float most = 0;
    TabRound r{w.keysGroup, fit.round};
    for (const std::vector<WinTab>& t : TabLines(w.tabs, fit.lines))
    {
        TabRound line{r.group, r.room};
        most = std::max(most, WinTabs(p, z, t, x, mid, fit.step, draw, boxes, fit.round > 0 ? &line : nullptr)), mid += pitch;
        if (line.x1 >= line.x0)
            r = line;
    }
    if (round)
        *round = r;
    return most;
}
namespace
{
// a small window's plates (Plated) stand at most so many side by side, a longer row goes on under it: it stands by a point of the screen
constexpr size_t kPlatesRow = 3;
float PlatesW(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w)
{
    const size_t n = w.acts.size(), rows = (n + kPlatesRow - 1) / kPlatesRow;
    const float per = static_cast<float>((n + rows - 1) / rows);
    return per * ActsWide(p, in, m, z, w) + (per - 1) * ActsGap(z);
}
// a window's content's own width (no panes)
float ContentW(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W, TabFit tabs)
{
    const float head = WinWidth(p, kRolePanelTitle, w.title.s, HeadPx(z, w)) + (w.note.s.empty() ? 0 : 14 * z.u + WinWidth(p, kRolePanelTitle, w.note.s, z.label));
    return std::max({head, FactsRow(p, z, w, 0, 0, nullptr), TabsBlock(p, z, w, tabs, 0, 0, 0, nullptr) + 2 * tabs.in, Plated(w) ? PlatesW(p, in, m, z, w) : ActsRow(p, in, m, z, w, W, 0, 0, false)});
}
} // namespace
// how a window's tabs stand in the screen's width, less the window described before it at the other end of the same edge
// (the place card and the tabs): closer and closer; where the closest still run into that window, each group on a line of its
// own, as far apart as that leaves room for. That window at its widest, so the tabs stand still whichever row is in hand
TabFit TabsOf(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W)
{
    TabFit fit;
    if (w.tabs.empty())
        return fit;
    const float keys = TabKeyRoom(p, z, w.tabs, w.prev, w.next);
    const bool round = keys > 0 && w.keysGroup >= 0 && !WinNamed(w.tabs) &&
                       std::any_of(w.tabs.begin(), w.tabs.end(), [&](const WinTab& t) { return t.group == w.keysGroup; });
    (round ? fit.round : fit.in) = keys; // (the same room either way: round the group or at the row's ends)
    float room = W - 2 * z.edge - 2 * PadOf(z, w) - 2 * keys;
    for (const Window& q : m.windows)
    {
        if (&q == &w)
            break;
        if (q.panes.empty() && q.under.empty() && w.under.empty() && q.ay == w.ay && q.ax + w.ax == 1 && q.ax != w.ax)
            room -= ContentW(p, in, m, z, q, W, {}) + 2 * PadOf(z, q) + z.between;
    }
    if (WinNamed(w.tabs)) // (one line whatever the screen: as many whole names as it holds, round the one that is on)
    {
        if (WinTabs(p, z, w.tabs, 0, 0, 0, nullptr) <= room)
            return fit;
        const float inner = room - 2 * TabStripLane(p, z);
        const int n = static_cast<int>(w.tabs.size());
        const auto holds = [&](int a, int b) { return a >= 0 && b <= n && WinTabs(p, z, {w.tabs.begin() + a, w.tabs.begin() + b}, 0, 0, 0, nullptr) <= inner; };
        int a = static_cast<int>(std::find_if(w.tabs.begin(), w.tabs.end(), [](const WinTab& t) { return t.on; }) - w.tabs.begin());
        a = a < n ? a : 0;
        int b = a + 1;
        for (bool more = true; more;)
        {
            more = false;
            if (holds(a, b + 1))
                ++b, more = true;
            if (holds(a - 1, b))
                --a, more = true;
        }
        fit.first = a, fit.shown = b - a, fit.room = room;
        return fit;
    }
    fit.step = WinTabsStep(p, z, w.tabs, room);
    fit.lines = w.tabs.front().group != w.tabs.back().group && WinTabs(p, z, w.tabs, 0, 0, fit.step, nullptr) > room;
    if (fit.lines)
    {
        fit.step = 0;
        for (const std::vector<WinTab>& t : TabLines(w.tabs, true))
            fit.step = std::max(fit.step, WinTabsStep(p, z, t, room));
    }
    return fit;
}
const WinList* ListOf(const Window& w, const WinPane& q) { return q.kind == kPaneList && q.at >= 0 && q.at < static_cast<int>(w.lists.size()) ? &w.lists[static_cast<size_t>(q.at)] : nullptr; }
// the list whose rows stand as cards side by side (kPaneRow); null none
const WinList* CardsOf(const Window& w)
{
    for (const WinPane& q : w.panes)
        if (q.kind == kPaneRow && q.at >= 0 && q.at < static_cast<int>(w.lists.size()))
            return &w.lists[static_cast<size_t>(q.at)];
    return nullptr;
}
// the card of a page that may fold: the one between its two lists; null none
const WinCard* FoldCard(const Window& w)
{
    return w.frame == kFramePanes && w.panes.size() == 3 && ListOf(w, w.panes[0]) && ListOf(w, w.panes[2]) && w.panes[1].kind == kPaneCard && w.panes[1].at >= 0 &&
                   w.panes[1].at < static_cast<int>(w.cards.size())
               ? &w.cards[static_cast<size_t>(w.panes[1].at)]
               : nullptr;
}
std::vector<P> GroundOf(const Look& look, const Box4& box, float W, float gap, float u)
{
    const HouseForm& f = look.form ? *look.form : BaseForm();
    const PanelSide side = PanelSideAt(box.x0, box.x1, W, gap);
    const std::vector<P> pts = OutlineOf((side == kSideGeneric ? f.generic : f.left).panel, box.x0, box.y0, box.x1, box.y1, u);
    return side == kSideRight ? MirrorX(pts, box.x0, box.x1) : pts;
}
Box4 ThingIn(const std::vector<P>& edge, const Box4& box, float top, float least, float most)
{
    const auto inside = [&](float x, float y) {
        bool in = false;
        for (size_t i = 0, j = edge.size() - 1; i < edge.size(); j = i++)
            if ((edge[i].y > y) != (edge[j].y > y) && x < (edge[j].x - edge[i].x) * (y - edge[i].y) / (edge[j].y - edge[i].y) + edge[i].x)
                in = !in;
        return in;
    };
    float d = least;
    while (d < most && !(inside(box.x0 + d, box.y1 - d) && inside(box.x1 - d, box.y1 - d)))
        d += 0.5f;
    d = ceilf(std::min(d, most));
    return {box.x0 + d, top, box.x1 - d, box.y1 - d};
}
BoxRoom BoxRoomOf(Painter& p, const WinSizes& z, float W, float H)
{
    BoxRoom r;
    const PanelSide was = p.Side();
    p.Stand(kSideGeneric);
    for (int i = 0; i < 4; ++i)
        r.side[i] = std::max(z.edge, p.Reach(i) + 1);
    p.Stand(was);
    r.pad = z.k.popInset * z.u;
    r.w = W - 2 * std::max(r.side[0], r.side[2]) - 2 * r.pad, r.h = H - 2 * std::max(r.side[1], r.side[3]) - 2 * r.pad;
    return r;
}
Box4 BoxAt(const Window& w, const BoxRoom& r, float W, float H, float bw, float bh)
{
    if (!w.by.Empty()) // (by a panel: beside it, towards the screen's middle, their feet at one line)
    {
        // (whole on the screen also where the panel's box is not: one laid for another screen)
        const float most = W - r.side[2] - bw, left = std::min(w.by.x0 - r.side[0] - bw, most), x = roundf(left >= r.side[0] ? left : std::min(w.by.x1 + r.side[0], most)), y = roundf(std::max(r.side[1], std::min(w.by.y1, H - r.side[3]) - bh));
        return {x, y, roundf(x + bw), roundf(y + bh)};
    }
    const float ox = w.ax < 0.25f ? r.side[0] : w.ax > 0.75f ? W - r.side[2] - bw : W / 2 - bw / 2;
    const float oy = w.ay < 0.25f ? r.side[1] : w.ay > 0.75f ? H - r.side[3] - bh : H / 2 - bh / 2;
    return {roundf(ox), roundf(oy), roundf(ox + bw), roundf(oy + bh)};
}
namespace
{
// Where a boxed window's pieces stand. As wide as its words need, so none is cut: its lists beside each other, or one over
// the other where the screen has no room for both; as high as its rows and what the screen holds of them (the sizing rule's 2 and 6: it
// stands over everything and while it stands nothing in it changes) - a longer list scrolls, all else in view
Lay BoxLay(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W, float H)
{
    Lay a;
    const BoxRoom r = BoxRoomOf(p, z, W, H);
    const float pad = r.pad, air = z.gap + 2 * z.u, line = std::max(1.0f, roundf(z.u)), between = 2 * roundf(z.inset) + line, roomW = r.w, roomH = r.h;
    const size_t n = w.panes.size();
    std::vector<float> wide(n), high(n);
    std::vector<int> rows(n, 1);
    float sum = between * static_cast<float>(n - 1), most = 0;
    for (size_t i = 0; i < n; ++i)
        if (const WinList* l = ListOf(w, w.panes[i]))
        {
            wide[i] = ListNeed(p, z, *l);
            rows[i] = std::max(1, static_cast<int>(l->rows.size()));
            sum += wide[i], most = std::max(most, wide[i]);
        }
    const bool beside = sum <= roomW;
    const float need = std::max(beside ? sum : most, ContentW(p, in, m, z, w, W, {})), wantW = std::min(need, roomW);
    a.cut = need > roomW;
    for (float& x : wide)
        x = beside ? x + (wantW - sum) / static_cast<float>(n) : wantW;
    // (down: the title, the lists, a line, the facts, the prompts)
    const float tl = WinLine(p, z.k, HeadPx(z, w)), act = std::max(p.SignH(), WinLine(p, z.k, z.title));
    const bool head = !w.title.s.empty() || !w.note.s.empty();
    const float top = head ? tl + 2 * air : 0;
    float foot = 0;
    const float factsAt = w.facts.empty() ? 0 : (foot += (foot > 0 ? air : 0) + z.nameLine) - z.nameLine / 2;
    const float actsAt = w.acts.empty() ? 0 : (foot += (foot > 0 ? air : 0) + act) - act / 2;
    const float under = foot > 0 ? 2 * air + line : 0; // (from the lists to the facts, the line in their middle)
    float lists = 0;
    for (;;) // (the longest list gives a row up until all of it stands on the screen)
    {
        lists = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const WinList* l = ListOf(w, w.panes[i]);
            high[i] = l ? ListHigh(p, z, *l, rows[i]) : 0;
            lists = beside ? std::max(lists, high[i]) : lists + high[i] + (i ? air : 0);
        }
        const auto longest = std::max_element(rows.rbegin(), rows.rend());
        if (top + lists + under + foot <= roomH || *longest <= 1)
            break;
        --*longest;
    }
    a.cut = a.cut || top + lists + under + foot > roomH;
    a.box = BoxAt(w, r, W, H, wantW + 2 * pad, top + lists + under + foot + 2 * pad);
    a.in = {a.box.x0 + pad, a.box.y0 + pad, a.box.x1 - pad, a.box.y1 - pad};
    a.titleMid = head ? a.in.y0 + tl / 2 : 0;
    const float y0 = roundf(a.in.y0 + top), y1 = y0 + lists, footY = y1 + under;
    a.ruleY = foot > 0 ? y1 + air : 0;
    a.factsMid = factsAt > 0 ? footY + factsAt : 0, a.actsMid = actsAt > 0 ? footY + actsAt : 0;
    float x = a.in.x0, y = y0;
    for (size_t i = 0; i < n; ++i)
    {
        WinSpot s;
        s.in = {roundf(x), y, roundf(x + wide[i]), y + high[i]};
        s.box = {i && beside ? s.in.x0 - between / 2 : a.box.x0, s.in.y0, i + 1 < n && beside ? s.in.x1 + between / 2 : a.box.x1, beside ? y1 : s.in.y1};
        if (i && beside)
            a.uprightX = s.in.x0 - roundf(between / 2), a.uprightY0 = y0, a.uprightY1 = y1;
        a.spots.push_back(s);
        (beside ? x : y) += beside ? wide[i] + between : high[i] + air;
    }
    return a;
}
// A window by a box on the screen (Window::by): over it, its middle over the box's middle; else left of it, else right of
// it, its top at the box's; each wholly on the screen (the HUD's gap from its edges) and clear of every other window of the frame laid
// by its own place (the fixed panels: they never give way, OW 1986), with the look's gap between. None clear: false - it stands
// nowhere (it never covers a panel: what it says is the panels' to say too, e.g. the bar's row in hand)
bool ByPoint(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W, float H, float bw, float bh, float& x, float& y)
{
    std::vector<Box4> others;
    for (const Window& q : m.windows)
        if (&q != &w && (q.by.Empty() || q.frame == kFramePanes || Asks(q)) && !q.top) // (a box of words by a panel, the map's legend, is as fixed as the panel)
            others.push_back(LayOf(p, in, m, z, q, W, H).box);
    const WinPoint& b = w.by;
    const float gap = z.gap + 2 * z.u;
    auto clampX = [&](float v) { return std::min(std::max(v, z.edge), W - z.edge - bw); };
    auto clampY = [&](float v) { return std::min(std::max(v, z.edge), H - z.edge - bh); };
    // (one rule for every anchored window: over the point, then left of it, then right; where a place covers a window, the same
    // place flipped past that window - beside it or over / under it, `gap` clear (z.gap + 2 units: never under 1 px). Of the
    // places that cover nothing, over the point first where that is one, else the nearest the point; none: the one covering least)
    const float base[3][2] = {{clampX((b.x0 + b.x1) / 2 - bw / 2), b.y0 - gap - bh}, {b.x0 - gap - bw, clampY(b.y0)}, {b.x1 + gap, clampY(b.y0)}};
    std::vector<std::pair<float, float>> tries;
    for (const auto& t : base)
        tries.push_back({t[0], t[1]});
    for (const auto& t : base)
        for (const Box4& o : others)
        {
            tries.push_back({o.x1 + gap, t[1]}), tries.push_back({o.x0 - gap - bw, t[1]});
            tries.push_back({t[0], o.y0 - gap - bh}), tries.push_back({t[0], o.y1 + gap});
        }
    const float mx = (b.x0 + b.x1) / 2, my = (b.y0 + b.y1) / 2;
    float best = -1, near = -1;
    bool clear = false;
    for (size_t i = 0; i < tries.size(); ++i)
    {
        const auto [tx, ty] = tries[i];
        if (tx < z.edge - 0.5f || ty < z.edge - 0.5f || tx + bw > W - z.edge + 0.5f || ty + bh > H - z.edge + 0.5f)
            continue; // (not wholly on the screen)
        if (tx < b.x1 && tx + bw > b.x0 && ty < b.y1 && ty + bh > b.y0)
            continue; // (over the point's own box: it would hide what it names)
        float over = 0;
        for (const Box4& o : others)
        {
            const float ix = std::min(tx + bw + gap, o.x1) - std::max(tx - gap, o.x0), iy = std::min(ty + bh + gap, o.y1) - std::max(ty - gap, o.y0);
            over += ix > 0 && iy > 0 ? ix * iy : 0;
        }
        if (i == 0 && over <= 0) // (over the point - a person's head - wherever that is clear: the maintainer, 18 Dec 2026, "on top of their head")
            return x = tx, y = ty, true;
        const float dx = tx + bw / 2 - mx, dy = ty + bh / 2 - my, d = dx * dx + dy * dy;
        if (over <= 0 ? (!clear || d < near) : (!clear && (best < 0 || over < best)))
            best = over, near = d, clear = over <= 0, x = tx, y = ty;
    }
    if (best < 0) // (no place is wholly on the screen: over the box, kept on it)
        x = clampX((b.x0 + b.x1) / 2 - bw / 2), y = clampY(b.y0 - gap - bh);
    return clear;
}
} // namespace
Lay LayOf(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W, float H, float hand, float fold, float foldHigh, const Grown& grown)
{
    if (ColumnOf(w))
        return ColumnLay(p, z, w, W, H);
    if (Boxed(w) && LettersOf(w))
        return LettersLay(p, in, m, z, w, W, H);
    if (Boxed(w))
        return Asks(w) ? AskLay(p, in, m, z, w, W, H) : BoxLay(p, in, m, z, w, W, H);
    // (the look's ornaments stand outside a panel, as far as its version for that place has them: on the screen at its top
    // edge, and never over the next pane's outline - the first pane's inner side, the middle one's either side - nor over what the keyboard stands on)
    auto reach = [&](PanelSide s, int way) {
        const PanelSide was = p.Side();
        p.Stand(s);
        const float r = p.Reach(way);
        p.Stand(was);
        return r;
    };
    Lay a;
    if (w.frame == kFramePanes && !w.by.Empty()) // (a panel at a place handed in, its one pane)
    {
        // (ours goes up by them; the frame round another mod's window stays round it)
        const float under = !LettersOf(w) ? 0 : reach(PanelSideAt(w.by.x0, w.by.x1, W, EdgeGapPx(*in.layout, H)), 3);
        a.box = {roundf(w.by.x0), roundf(w.by.y0 - under), roundf(w.by.x1), roundf(w.by.y1 - under)};
        a.in = {a.box.x0 + z.inset, a.box.y0 + z.inset, a.box.x1 - z.inset, a.box.y1 - z.inset};
        a.spots.resize(w.panes.size());
        if (!a.spots.empty())
            a.spots[0].box = a.box, a.spots[0].in = a.in;
        return a;
    }
    float foot = 0; // (of the windows it hangs under)
    EachAbove(m, w, [&](const Window& q) { foot = std::max(foot, LayOf(p, in, m, z, q, W, H).box.y1); });
    const float pad = PadOf(z, w), tl = WinLine(p, z.k, z.title);
    a.tabs = TabsOf(p, in, m, z, w, W);
    const bool panes = !w.panes.empty();
    const float bw = panes ? W - 2 * z.edge : std::min(ContentW(p, in, m, z, w, W, a.tabs) + 2 * pad, W - 2 * z.edge);
    float ch = 0;
    const float gap = z.gap + 2 * z.u;
    auto row = [&](bool on, float h) {
        if (!on)
            return 0.0f;
        ch += (ch > 0 ? gap : 0) + h;
        return ch - h / 2;
    };
    const float titleAt = row(!w.title.s.empty() || !w.note.s.empty(), tl);
    const float factsAt = row(!w.facts.empty(), z.nameLine);
    const float more = static_cast<float>(std::max<size_t>(1, TabLines(w.tabs, a.tabs.lines).size()) - 1);
    const float th = w.tabs.empty() ? 0 : WinTabsH(p, z, w.tabs);
    a.tabsPitch = th + gap;
    const float tabsAt = row(!w.tabs.empty(), th + more * a.tabsPitch) - more * a.tabsPitch / 2; // (its first line's middle)
    const float platesH = Plated(w) ? roundf(ActsHigh(p, in, m, z, w, bw - 2 * pad)) : 0;
    const float actsAt = row(!w.acts.empty() && !ActsPane(w), platesH > 0 ? platesH : std::max(p.SignH(), tl));
    const float own = w.ax < 0.25f ? z.edge : w.ax > 0.75f ? W - z.edge - bw : W / 2 - bw / 2, past = w.past + z.edge;
    const float ox = w.past > 0 && own < past && past + bw <= W - z.edge ? past : own;
    const float over1 = panes ? std::max(reach(kSideLeft, 1), reach(kSideGeneric, 1)) : reach(PanelSideAt(ox, ox + bw, W, EdgeGapPx(*in.layout, H)), 1);
    const float down = foot > 0 ? foot + z.k.under * z.u : std::max({z.edge, over1, w.below > 0 ? w.below + z.k.under * z.u : 0});
    const float between = std::max(z.between, roundf(std::max(reach(kSideLeft, 2), reach(kSideGeneric, 0))));
    const float bh = panes ? std::max(0.0f, std::min(H - z.k.foot * z.u, w.above > 0 ? w.above - gap : H) - down) : ch + 2 * pad;
    float oy = w.ay < 0.25f || CardsOf(w) ? down : w.ay > 0.75f ? H - z.edge - bh : H / 2 - bh / 2;
    float bx = ox;
    if (!panes && !w.by.Empty() && !ByPoint(p, in, m, z, w, W, H, bw, bh, bx, oy))
        return Lay{}; // (no place clear of the panels: it stands nowhere, an empty box)
    a.box = {roundf(bx), roundf(oy), roundf(bx + bw), roundf(oy + bh)};
    a.in = {a.box.x0 + pad, a.box.y0 + pad, a.box.x1 - pad, a.box.y1 - pad};
    const float y = a.in.y0;
    a.titleMid = titleAt > 0 ? y + titleAt : 0, a.factsMid = factsAt > 0 ? y + factsAt : 0, a.tabsMid = tabsAt > 0 ? y + tabsAt : 0;
    a.actsMid = actsAt > 0 && !(platesH > 0) ? y + actsAt : 0;
    if (platesH > 0)
        a.plates = {a.in.x0, roundf(y + actsAt - platesH / 2), a.in.x1, roundf(y + actsAt - platesH / 2) + platesH};
    if (!panes)
        return a;
    if (CardsOf(w)) // (its cards along the foot of the page's room, the prompt line clear under them)
        a.box.y1 = roundf(H - z.k.foot * z.u);
    PlacePanes(p, in, m, z, w, between, grown, a);
    if (!FoldCard(w))
        return a;
    if (fold > 0) // (its foot alone moves: nothing of it or beside it stands elsewhere for it)
    {
        WinSpot& s = a.spots[1];
        s.in.y1 -= roundf(std::max(0.0f, s.in.y1 - s.in.y0 - foldHigh) * fold), s.box.y1 = s.in.y1 + z.inset;
    }
    if (hand < 0)
        return a;
    // the list in hand wider, the other narrower (WinLook::handGrow). Whole pixels, so the card between them keeps one width all the
    // way - its words are laid out once and slide with it - and the gaps their own; the page's outer edges stand, and nothing of it
    // stands higher or lower for it. The other never narrower than its tabs with the signs at their ends: there the one in hand grows by less
    const float apart = a.spots[1].box.x0 - a.spots[0].box.x1, card = a.spots[1].box.x1 - a.spots[1].box.x0, lists = a.box.x1 - a.box.x0 - 2 * apart - card;
    const float heads = std::max(HeadNeed(p, z, *ListOf(w, w.panes[0])), HeadNeed(p, z, *ListOf(w, w.panes[2])));
    const float slim = std::max(roundf((1 - z.k.handGrow) * lists / 2), heads > 0 ? std::min(floorf(lists / 2), ceilf(heads + 2 * z.inset)) : 0), first = slim + roundf((lists - 2 * slim) * hand), other = lists - first;
    const float at[6] = {a.box.x0, a.box.x0 + first, a.box.x0 + first + apart, a.box.x1 - other - apart, a.box.x1 - other, a.box.x1};
    for (size_t i = 0; i < 3; ++i)
        a.spots[i].box.x0 = at[2 * i], a.spots[i].box.x1 = at[2 * i + 1], a.spots[i].in.x0 = at[2 * i] + z.inset, a.spots[i].in.x1 = at[2 * i + 1] - z.inset;
    a.least = slim - 2 * z.inset, a.most = lists - slim - 2 * z.inset;
    return a;
}
namespace
{
// what shows of a page's pieces under a pop-up, through the darkened page and the pop-up's own ground (h2_winlook.h popDim,
// popBody): at most this share of their light, and they are not drawn there - a white word under it is 4 of 255
constexpr float kUnseen = 1.0f / 64;
} // namespace
// The clear room inside the panel of the last pop-up described after `w` (a window: it has a ground of its own), where nothing
// of `w` would be seen - inside its outline whatever the look's corners; an empty box: none, or its look lets the page show
// through
Box4 CoverOf(Painter& p, const FrameIn& in, const Model& m, const WinSizes& z, const Window& w, float W, float H)
{
    const Window* top = nullptr;
    for (const Window* q = &w + 1; q < m.windows.data() + m.windows.size(); ++q)
        if (q->top && q->frame == kFrameWindow)
            top = q;
    if (!top || (1 - z.k.popDim) * (1 - z.k.popBody) > kUnseen)
        return {};
    return LayOf(p, in, m, z, *top, W, H).in;
}
} // namespace h2
