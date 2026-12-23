// HUD 2's panels growing, shrinking and moving (h2_grow.h): the drawn outline's way, and the painted lists as they are drawn on it.
#include "h2_grow.h"

#include "h2_kinds.h" // (Box4, CutTriangle)
#include "h2_pictures.h" // (kHostHead)

#include "ui/ease.h"

#include <algorithm>
#include <cmath>

namespace h2
{
namespace
{
constexpr float kFar = 1e30f, kHardly = 0.5f; // (no cut there; px: an edge that near is where it goes)
constexpr float kCorner = 24, kLine = 2;      // (u: no house's cut corner or point reaches further in; the outline's own line)
constexpr float kSlow = 20;                   // (px a second: an edge there and no faster stands)
constexpr float kSoftEdge = 24;               // (u: what a drawer holds comes up over so much from the edge that uncovers it)
constexpr float kRowsOut = 4;                 // (u: a row that leaves over its panel's top edge is cut so far over it, ByOf)

// an outline's vertices from its painted side a .. b to one moved by da, db at its ends: rigid `c` in from each, spread between
struct Spread
{
    float a = 0, b = 0, da = 0, db = 0, c = 0;
    Spread(float from, float to, float d0, float d1, float corner) : a(from), b(to), da(d0), db(d1)
    {
        c = std::max(0.0f, std::min(corner, std::min(b - a, b + db - a - da) / 2));
    }
    float Of(float x) const
    {
        if (x <= a + c)
            return x + da;
        if (x >= b - c)
            return x + db;
        return x + da + (db - da) * (x - a - c) / (b - a - 2 * c);
    }
};
bool RidesX(const Framed& f, const GrowBy& by) { return f.x1 + f.right >= by.x1 - 1; }
bool RidesY(const Framed& f, const GrowBy& by) { return f.y1 + f.foot >= by.y1 - 1; }

// a premultiplied colour (a host's picture's) at a share of its light
uint32_t Shared(uint32_t col, float share)
{
    uint32_t out = 0;
    for (int b = 0; b < 32; b += 8)
        out |= static_cast<uint32_t>(static_cast<float>((col >> b) & 0xFF) * share + 0.5f) << b;
    return out;
}
// what a panel holds, each of its rows with its own band: so far down, and cut where that ends
Box4 HeldCut(const GrowBy::Held& h, int k) { return {h.x0, h.band[k].y0, h.x1, h.band[k].y1}; }
void PutHeld(V (&t)[3], const GrowBy::Held& h, std::vector<V>& to, bool premultiplied = false)
{
    // (a triangle across by where its middle stands, Held::Rides - a word's glow and dark bed with the word; the parts of one glow
    // over more than one band go together, by the whole triangle's)
    const float mid = (t[0].x + t[1].x + t[2].x) / 3, midY = (t[0].y + t[1].y + t[2].y) / 3, across = h.Across(mid, midY);
    const bool rides = h.Rides(mid, midY);
    auto put = [&](V (&p)[3], int k) {
        for (V& v : p)
            v.x += across + h.band[k].dx, v.y += h.band[k].dy;
        Box4 cut = HeldCut(h, k);
        if (rides) // (what goes with the right edge is where it was painted against it: never cut there - a mark past the end)
            cut.x1 = kFar;
        const size_t from = to.size();
        CutTriangle(p, cut, to);
        for (size_t i = from; k == 0 && h.soft > 0 && i < to.size(); ++i)
            if (const float share = std::max(0.0f, (to[i].y - cut.y0) / h.soft); share < 1)
                to[i].col = premultiplied ? Shared(to[i].col, share) : ScaleAlpha(to[i].col, share);
    };
    const int a = h.At(std::min(t[0].y, std::min(t[1].y, t[2].y))), b = h.At(std::max(t[0].y, std::max(t[1].y, t[2].y)));
    if (a == b)
        return put(t, a);
    std::vector<V> part; // (a glow over more than one: each part of it with its own)
    for (int k = a; k <= b; ++k)
    {
        const Box4 band = {-kFar, h.band[k].y, kFar, k + 1 < GrowBy::Held::kBands ? h.band[k + 1].y : kFar};
        part.clear();
        CutTriangle(t, band, part);
        for (size_t i = 0; i + 3 <= part.size(); i += 3)
        {
            V p[3] = {part[i], part[i + 1], part[i + 2]};
            put(p, k);
        }
    }
}

// what stands at `i` of a list, as it is torn: the four corners of two triangles side by side whose place, colour and texture run on
// evenly from one to the other (cut across once, not twice: half the vertices), else a triangle's three. Returns how many
int ShapeAt(const std::vector<V>& a, size_t i, const Pose* pose, V (&c)[4])
{
    const V* t = &a[i];
    int n = 3;
    c[0] = t[0], c[1] = t[1], c[2] = t[2];
    auto same = [](const V& p, const V& q) { return p.x == q.x && p.y == q.y && p.u == q.u && p.v == q.v && p.col == q.col; };
    if (i + 6 <= a.size() && same(t[3], t[0]) && same(t[4], t[2]))
    {
        // (the fourth corner as the first triangle says it: outward, and the same colour and texture there)
        const V& d = t[5];
        const float x1 = t[1].x - t[0].x, y1 = t[1].y - t[0].y, x2 = t[2].x - t[0].x, y2 = t[2].y - t[0].y, dx = d.x - t[0].x, dy = d.y - t[0].y;
        const float area = x1 * y2 - x2 * y1, s = area != 0 ? (dx * y2 - x2 * dy) / area : 1, r = area != 0 ? (x1 * dy - dx * y1) / area : 0;
        auto runsOn = [&](float v0, float v1, float v2, float v3, float off) { return fabsf(v0 + s * (v1 - v0) + r * (v2 - v0) - v3) <= off; };
        bool even = s <= 0 && r >= 0 && s + r <= 1 && runsOn(t[0].u, t[1].u, t[2].u, d.u, 1e-4f) && runsOn(t[0].v, t[1].v, t[2].v, d.v, 1e-4f);
        for (int b = 0; b < 32 && even; b += 8)
        {
            auto of = [&](const V& v) { return static_cast<float>((v.col >> b) & 0xFF); };
            even = runsOn(of(t[0]), of(t[1]), of(t[2]), of(d), 3);
        }
        if (even)
            c[3] = d, n = 4;
    }
    for (int k = 0; k < n && pose; ++k)
    {
        const P q = pose->Of(c[k].x, c[k].y);
        c[k].x = q.x, c[k].y = q.y;
    }
    return n;
}
// `c` into `to`, each strip's part of it with its strip; `side` not 0: the strips' red or blue alone, `split` px to that side of them
void PutTorn(const V (&c)[4], int n, const GrowBy::Held& h, int side, std::vector<V>& to)
{
    float least = c[0].y, most = c[0].y;
    for (int k = 1; k < n; ++k)
        least = std::min(least, c[k].y), most = std::max(most, c[k].y);
    for (int k = h.At(least), last = h.At(most); k <= last; ++k)
    {
        const float dx = h.band[k].dx;
        if (side && dx == 0)
            continue;
        const size_t first = to.size();
        CutShape(c, n, {-kFar, h.band[k].y, kFar, k + 1 < GrowBy::Held::kBands ? h.band[k + 1].y : kFar}, to);
        for (size_t i = first; i < to.size(); ++i)
        {
            to[i].x += dx + static_cast<float>(side) * h.split;
            if (side)
                to[i].col = (to[i].col & 0xFF000000) | (side > 0 ? 0x2E9BFF : 0xFF2A3C);
        }
    }
}

// the box a panel is painted at: its element's, or the one panel that is the whole of an element that places itself
bool GrowBox(const ElementOut& e, float out[4])
{
    if (e.row->home != Home::Screen)
        return out[0] = e.x0, out[1] = e.y0, out[2] = e.x1, out[3] = e.y1 + e.down, true;
    if (e.kept.frames.size() != 1 || !e.kept.frames[0].whole)
        return false;
    const Framed& f = e.kept.frames[0];
    return out[0] = f.x0, out[1] = f.y0, out[2] = f.x1 + f.right, out[3] = f.y1 + f.foot, true;
}

// how far off its place the panel is that a newcomer at `e` rests on (ElementOut::restsOn), at the edge that faces it
void RestsAt(const ElementOut& e, const float box[4], float (&d)[2], float (&v)[2])
{
    float &dx = d[0], &dy = d[1];
    int kx = 0, ky = 0; // (whose edges: their speed too)
    if (!e.restsOn || !e.restsOn->grow.has)
        return;
    const Growth& o = e.restsOn->grow;
    auto off = [&](int k) { return o.shell[k] - o.shellTo[k]; }; // (the panel's own edges: it does not rest on its drawer)
    if (box[3] <= o.to[1] + 1 || box[1] >= o.to[3] - 1) // (over or under it, its nearer side on the other's)
        ky = box[3] <= o.to[1] + 1 ? 1 : 3, kx = fabsf(box[0] - o.to[0]) <= fabsf(box[2] - o.to[2]) ? 0 : 2;
    else // (beside it, their feet on one line)
        kx = box[2] <= o.to[0] + 1 ? 0 : 2, ky = 3;
    dx = off(kx), dy = off(ky), v[0] = o.shellV[kx], v[1] = o.shellV[ky];
}

GrowBy ByOf(const Growth& g, const std::vector<Framed>& frames, float u)
{
    GrowBy b;
    float d[4];
    for (int k = 0; k < 4; ++k)
        d[k] = roundf(g.now[k] - g.to[k]);
    b.dx = d[0], b.dy = d[1], b.ex = d[2], b.ey = d[3], b.x1 = g.to[2], b.y1 = g.to[3], b.corner = kCorner * u;
    GrowBy::Held& h = b.held;
    h.mx = g.middle ? roundf((d[0] + d[2]) / 2) : g.fromRight ? d[2] : d[0], h.band[0].dy = d[1];
    if (g.fromFoot && g.hides > 0) // (a drawer on its way out: cut at the edge it comes from)
    {
        h.band[0].y0 = g.to[1] + d[1], h.soft = frames.front().soft;
        h.band[0].dy = std::min(d[1], d[1] - roundf(g.hides - frames.front().slack)); // (what it holds stands until its foot is there)
    }
    if (g.fromRight) // (a drawer over its panel's top, h2_drawer.h: what it holds stands too, and comes out from under its top edge)
        h.band[0].dy = d[3], h.band[0].y0 = d[1] > d[3] ? g.to[1] + d[1] + kLine * u : -kFar;
    int n = 0;                              // (its last band)
    bool head = false;                      // (its second is what stands under its head, a height it keeps `kept` further down)
    float kept = 0;
    float right = 0, foot = 0, most = g.fromFoot ? h.band[0].dy : g.fromRight ? b.ey : b.dy; // (the outline's inner side: its ornaments and its line; how far down the lowest of it is: a drawer's goes with its foot, never past it)
    for (const Framed& f : frames)
    {
        if (RidesX(f, b))
            right = std::max(right, f.right + kLine * u);
        if (f.column > 0 && RidesX(f, b) && !g.middle && h.col > 1e29f) // (its column: what stands right of it with the right edge)
            h.col = f.column, h.cx = d[2], h.colHead = f.headColumn > 0 ? f.headColumn : f.column, h.colY = f.headY;
        if (RidesY(f, b))
            foot = std::max(foot, f.foot + kLine * u);
        const float over = roundf(g.size[1] - g.asked[1]); // (a height it keeps: GrowHolds)
        if (f.head > 0 && !n && (b.dy != b.ey || over > 0)) // (its rows with its foot, coming out from under its head)
            h.band[++n] = {f.y0 + f.head, b.ey + over, b.ey + over < b.dy ? f.y0 + f.head + b.dy : -kFar, kFar}, head = true, kept = over;
    }
    // its rows, each on its own way; what is over one that has not made its room yet ends where that one is drawn
    const bool passes = std::any_of(g.rows.begin(), g.rows.end(), [](const Growth::RowWay& r) { return r.over > 0; });
    const int above = n; // (the bands over the rows)
    for (size_t i = 0; passes && i < g.rows.size() && n + 1 < GrowBy::Held::kBands; ++i)
    {
        // (rows that change places, RowsGo: of two that meet the one that moves lies whole over the other, which ends where that one is
        // drawn; two that keep their order part as below. A band a row)
        const Growth::RowWay& r = g.rows[i];
        const float down = roundf(r.now - r.at), top = r.at + down, from = r.under && head ? h.band[1].y0 : -kFar;
        for (int k = r.under ? 1 : 0; k <= above && down < h.band[k].dy; ++k)
            h.band[k].y1 = std::min(h.band[k].y1, top);
        h.band[++n] = {r.at, down, from}, most = std::max(most, top - g.rows.back().at - (r.under ? kept : 0.0f));
        const float foot1 = (i + 1 < g.rows.size() ? g.rows[i + 1].at : g.to[3]) + down;
        for (int k = above + 1; k < n; ++k) // (each row painted over it)
        {
            const Growth::RowWay& o = g.rows[static_cast<size_t>(k - above - 1)];
            GrowBy::Held::Band& up = h.band[k];
            const float upTop = up.y + up.dy, upFoot = h.band[k + 1].y + up.dy;
            if (top >= upFoot || upTop >= foot1)
                continue;
            GrowBy::Held::Band& under = r.over > o.over || (r.over == o.over && top >= upTop) ? up : h.band[n];
            const bool lower = &under == &up; // (which of the two is cut: where the other one's box begins or ends)
            const float mine = lower ? upTop : top, itsTop = lower ? top : upTop, itsFoot = lower ? foot1 : upFoot;
            mine < itsTop ? under.y1 = std::min(under.y1, itsTop) : under.y0 = std::max(under.y0, itsFoot);
        }
    }
    for (const Growth::RowWay& r : g.rows)
    {
        if (passes)
            break;
        const float down = roundf(r.now - r.at);
        if (down == h.band[n].dy || n + 1 >= GrowBy::Held::kBands)
            continue;
        for (int k = r.under ? 1 : 0; k <= n && down < h.band[n].dy; ++k) // (one under the head never cuts that)
            h.band[k].y1 = std::min(h.band[k].y1, r.at + down);
        const float from = r.under && head ? h.band[1].y0 : -kFar;
        h.band[++n] = {r.at, down, from}, most = std::max(most, down - (r.under ? kept : 0.0f));
    }
    // (rows painted over its top edge are on their way out there - the side chat's oldest, pushed up by a new line -: they and what
    // follows them end at that edge as it is drawn, but for the reach of a letter's own light)
    if (!g.rows.empty() && g.rows.front().at < g.to[1] - 1)
        for (int k = 1; k <= n; ++k)
            h.band[k].y0 = std::max(h.band[k].y0, g.to[1] + b.dy - kRowsOut * u);
    if (b.ex < h.mx)
        h.x1 = b.x1 + b.ex - right;
    if (b.dx > h.mx)
        h.x0 = g.to[0] + b.dx + kLine * u;
    for (int k = 0; k <= n && b.ey < most; ++k)
        h.band[k].y1 = std::min(h.band[k].y1, b.y1 + b.ey - foot);
    return b;
}

// ROWS THAT CHANGE PLACES (a list sorted anew: the target list's in a fight, as often as the game sorts its own): one after the other, each
// over the rows it passes, which make room for it by its height. So on the way every row but the one passed has a place of its own - all
// at once they would meet in the middle, one over the other, a list turned round in one heap -, and the fewest move: the longest run of
// them that stands in the new order already stays. kTurnS apart, a whole list in kTurnsS
constexpr float kTurnS = 0.10f, kTurnsS = 0.45f;
// one row of `order` to its place in `want` (the same ids); false: they stand so. `left`: how many moves are left after it
bool TurnOne(std::vector<uint64_t>& order, const std::vector<uint64_t>& want, uint64_t& moved, int& left)
{
    const size_t n = order.size();
    std::vector<size_t> to(n), run(n, 1), from(n, n);
    size_t end = 0;
    for (size_t i = 0; i < n; ++i)
    {
        to[i] = static_cast<size_t>(std::find(want.begin(), want.end(), order[i]) - want.begin());
        for (size_t k = 0; k < i; ++k)
            if (to[k] < to[i] && run[k] + 1 > run[i])
                run[i] = run[k] + 1, from[i] = k;
        if (run[i] > run[end])
            end = i;
    }
    if (n == 0 || run[end] == n)
        return false;
    std::vector<bool> stays(n, false);
    for (size_t i = end; i < n; i = from[i])
        stays[i] = true;
    left = static_cast<int>(n - run[end]) - 1;
    size_t one = n, after = n;
    for (size_t i = 0; i < n; ++i) // (the one that goes highest first, behind the last that stands over its place)
        if (!stays[i] && (one == n || to[i] < to[one]))
            one = i;
    for (size_t i = 0; i < n; ++i)
        if (stays[i] && to[i] < to[one])
            after = i;
    moved = order[one];
    order.erase(order.begin() + static_cast<ptrdiff_t>(one));
    const size_t at = after == n ? 0 : after + 1 - (one < after ? 1 : 0);
    order.insert(order.begin() + static_cast<ptrdiff_t>(at), moved);
    return true;
}

// the rows as painted, from the top down, each on its way from where the last frame drew it: the outline's glide. One that was not there
// is as far off its place as what is over it - or, where the rows come and go under a head (Framed::head) that is no row itself, with the
// panel's foot: at its place, coming out from under the head (ByOf), all of them as far down as the height the panel keeps (GrowHolds)
void RowsGo(Growth& g, const std::vector<RowMark>& painted, const std::vector<Framed>& frames, bool was, bool moves, float dt)
{
    float under = kFar;
    for (const Framed& f : frames)
        if (f.head > 0 && under >= kFar)
            under = f.y0 + f.head - kHardly;
    for (const RowMark& r : painted)
        if (r.y < under)
            under = kFar;
    const float over = roundf(g.size[1] - g.asked[1]), foot = g.now[3] - g.to[3];
    g.rowsWere.swap(g.rows), g.rows.clear();
    if (!was)
        g.rowsWere.clear();
    for (const RowMark& r : painted)
        g.rows.push_back({r.id, r.y, r.y + (under < kFar ? over : 0.0f), r.y, 0, under < kFar});
    std::sort(g.rows.begin(), g.rows.end(), [](const Growth::RowWay& a, const Growth::RowWay& b) { return a.to < b.to; });
    // (the order they go to: a row that came stands at its painted place at once, one that left is out of it)
    std::vector<uint64_t> want;
    for (const Growth::RowWay& r : g.rows)
        want.push_back(r.id);
    bool twice = false; // (two of one name: no order to tell)
    for (size_t i = 0; i < want.size(); ++i)
        twice = twice || std::find(want.begin() + static_cast<ptrdiff_t>(i) + 1, want.end(), want[i]) != want.end();
    if (!was || !moves || twice)
        g.order = want;
    g.order.erase(std::remove_if(g.order.begin(), g.order.end(), [&](uint64_t id) { return std::find(want.begin(), want.end(), id) == want.end(); }), g.order.end());
    for (size_t i = 0; i < want.size(); ++i)
        if (std::find(g.order.begin(), g.order.end(), want[i]) == g.order.end())
            g.order.insert(i ? std::find(g.order.begin(), g.order.end(), want[i - 1]) + 1 : g.order.begin(), want[i]);
    if (g.order.size() != want.size()) // (a name that stood twice)
        g.order = want;
    g.turnIn = std::max(0.0f, g.turnIn - dt);
    uint64_t turned = 0;
    int left = 0;
    if (g.turnIn <= 0 && TurnOne(g.order, want, turned, left))
        g.turnIn = std::min(kTurnS, kTurnsS / static_cast<float>(left + 1));
    int top = 0;
    for (const Growth::RowWay& r : g.rowsWere)
        top = std::max(top, r.over);
    // (all of them twice as fast then: a row passed is cut only as long as the one over it is not past)
    const float over1 = top > 0 || turned ? uiease::kGlideS / 2 : uiease::kGlideS;
    // (where a row goes meanwhile: under those over it in that order, by their heights as painted)
    const auto goal = [&](const Growth::RowWay& r) {
        if (g.order == want)
            return r.to;
        float y = g.rows.front().to;
        for (const uint64_t id : g.order)
        {
            if (id == r.id)
                break;
            const size_t k = static_cast<size_t>(std::find(want.begin(), want.end(), id) - want.begin());
            y += k + 1 < g.rows.size() ? g.rows[k + 1].to - g.rows[k].to : std::min(g.to[3] - g.rows[k].at, k ? g.rows[k].to - g.rows[k - 1].to : kFar); // (the last as high as the one over it)
        }
        return y;
    };
    float off = g.now[1] - g.to[1], offV = g.shellV[1];
    for (Growth::RowWay& r : g.rows)
    {
        const float to = goal(r);
        const auto old = std::find_if(g.rowsWere.begin(), g.rowsWere.end(), [&](const Growth::RowWay& o) { return o.id == r.id; });
        if (old == g.rowsWere.end())
            r.now = r.to + (r.under ? foot : off), r.speed = r.under ? g.shellV[3] : offV;
        else
        {
            r.now = old->now, r.speed = old->speed, r.over = old->over;
            uiease::Glide(r.now, r.speed, to, dt, over1);
            g.rowsWere.erase(old); // (one of the same name twice: each its own)
        }
        if (r.id == turned && turned)
            r.over = top + 1;
        if (!moves || (fabsf(r.now - to) < kHardly && fabsf(r.speed) < kSlow))
        {
            r.now = to, r.speed = 0;
            if (g.order == want)
                r.over = 0;
        }
        off = r.now - r.to, offV = r.speed;
    }
}

// THE TEAR (h2_life.h LifeNow::glitch): strips of an element - its outline, its words, its meters, the arch - drawn aside, red and
// blue beside their words, at their place again at the latest after three pictures; no box is pressed elsewhere. By the bands above,
// so an element on its way to another size is left alone. The numbers: between clips 11 and 12 (OW 1679), measured on them: a strip
// 8 to 26 u aside at the fire's most, a blow's half as much again, a third to a half of the height torn in the first picture
constexpr float kTearLeast = 8, kTearMore = 18, kTearSplit = 4, kTearCell = 42; // (u; the cell: one strip in each so much of the height)
// (`whole`: the panel and its drawer as one, Frame::LifeOf: the same strips run through both)
void Tear(const LifeNow& n, const ElementOut& e, const LifeBox& whole, GrowBy& by)
{
    const int id = whole.phase;
    const float g = n.glitch, u = e.u;
    if (n.blow && (e.circle ? n.picture % 3 != 0 : n.picture && (n.picture + id) % 3 == 0)) // (whole between two: never more than
        return;                                                                             // three torn in a row; the arch one in three, it is the dearest)
    const float top = e.circle ? e.cy - e.r : whole.y0, h = (e.circle ? e.y1 : whole.y1) - top;
    const int strips = std::max(1, std::min((GrowBy::Held::kBands - 1) / 2, static_cast<int>(h / (kTearCell * u) + 0.5f)));
    const float cell = h / strips, share = n.blow || !n.picture ? 1.0f : 0.5f;
    by.held.split = roundf(kTearSplit * std::min(1.0f, 0.5f + 0.5f * g) * u);
    for (int i = 0, band = 0; i < strips; ++i)
    {
        const float r = n.Chance(id, 30 + i), tall = cell * share * (0.3f + 0.4f * n.Chance(id, 40 + i));
        const float from = roundf(top + cell * i + (cell - tall - 2) * n.Chance(id, 20 + i) + 1), to = std::max(from + 1, roundf(from + tall));
        const float off = std::max(1.0f, roundf((kTearLeast + kTearMore * r * sqrtf(r)) * g * u));
        by.held.band[++band] = {from, 0, -kFar, kFar, n.Chance(id, 50 + i) < 0.5f ? -off : off};
        by.held.band[++band] = {to, 0, -kFar, kFar, 0};
    }
}

// what an element painted changes places with what is drawn of it (its words block apart)
void Swap(ElementOut& e)
{
    Growth& g = e.grow;
    std::swap(e.kept, g.kept), std::swap(e.beat, g.beat), std::swap(e.host, g.host), std::swap(e.hostDrawn, g.hostDrawn), std::swap(e.hostGone, g.hostGone);
    std::swap(e.wordsAt, g.wordsAt), std::swap(e.regions, g.regions), std::swap(e.spans, g.spans), std::swap(e.hits, g.hits);
}

// the vertices of `v` from `from` to `to` at a share `light` of themselves, and up from none over `soft` px in from the edges of `in`
void Dim(std::vector<V>& v, size_t from, size_t to, float light, const Box4& in, float soft, bool premultiplied)
{
    if (light >= 1 && !(soft > 0))
        return;
    for (size_t i = from; i < std::min(to, v.size()); ++i)
    {
        float share = light;
        if (soft > 0)
            share *= std::max(0.0f, std::min(1.0f, std::min(std::min(v[i].x - in.x0, in.x1 - v[i].x), std::min(v[i].y - in.y0, in.y1 - v[i].y)) / soft));
        v[i].col = premultiplied ? Shared(v[i].col, share) : ScaleAlpha(v[i].col, share);
    }
}
// where what stands in the drawer of `e` is uncovered this moment (px; no edge of it: that drawer goes no further there), and how soft that is
float DrawerEdge(const ElementOut& e, const GrowBy& by, Box4& in)
{
    const ElementOut::Slide& s = e.slide;
    const float line = kLine * e.u;
    float under = 0;
    in = {-kFar, -kFar, kFar, kFar};
    float* const edge[4] = {&in.x0, &in.y0, &in.x1, &in.y1};
    const float at[4] = {e.grow.to[0] + by.dx + line, e.grow.to[1] + by.dy + line, e.grow.to[2] + by.ex - line, e.grow.to[3] + by.ey - line};
    for (int k = 0; k < 4 && !e.row->drawerDown; ++k)
        if (const float rest = fabsf(s.deep[k] - s.out[k]); s.deep[k] != 0 && rest > 0)
            *edge[k] = at[k], under = std::max(under, rest);
    return std::min(kSoftEdge * e.u, under);
}

// what stood in the drawer of `e` into its drawn lists, over the panel, at a light of its own: standing with the edge the panel stands with, cut
// at the inner side of its outline as that is drawn now
void DrawerGoes(ElementOut& e, const Growth::Gone& gone, float light, bool shuts)
{
    Growth& g = e.grow;
    const GrowBy& by = g.by;
    if (!gone.Count() || !(light > 0))
        return;
    const float line = kLine * e.u;
    GrowBy way;
    GrowBy::Held& h = way.held;
    const bool right = g.fromRight;
    h.mx = right ? g.to[2] + by.ex - gone.at[2] : g.to[0] + by.dx - gone.at[0];
    h.band[0].dy = right ? g.to[3] + by.ey - gone.at[3] : g.to[1] + by.held.band[0].dy - gone.at[1];
    if (!e.kept.frames.empty()) // (a head alone has no outline that cuts it)
    {
        const Framed& f = e.kept.frames.front();
        h.x0 = f.x0 + by.dx + line, h.x1 = f.x1 + by.ex - line, h.band[0].y0 = f.y0 + by.dy + line, h.band[0].y1 = f.y1 + by.ey - line;
    }
    if (g.fromFoot)
        h.band[0].y0 = by.held.band[0].y0, h.soft = by.held.soft;
    Box4 in;
    const float soft = shuts ? DrawerEdge(e, by, in) : 0;
    Lists out;
    GrowMap map;
    Grown(gone.lists, nullptr, way, out, map);
    for (LitSpan s : out.lit)
        s.first += g.kept.v[s.layer].size(), g.kept.lit.push_back(s);
    for (int L = 0; L < kLayers; ++L)
    {
        Dim(out.v[L], 0, out.v[L].size(), light, in, soft, false);
        g.kept.v[L].insert(g.kept.v[L].end(), out.v[L].begin(), out.v[L].end());
    }
    const size_t first = g.host.size();
    for (size_t i = 0; i + 3 <= gone.host.size(); i += 3)
    {
        V t[3] = {gone.host[i], gone.host[i + 1], gone.host[i + 2]};
        PutHeld(t, h, g.host, true);
    }
    Dim(g.host, first, g.host.size(), light, in, soft, true);
    g.hostGone += g.host.size() - first;
}

// words that go cross ahead of the ones that come, by the square of their light: what that is a share of, for one that itself had come `stood` far
float Ahead(float stood) { return stood > 0 ? 1 / FadeLight(stood) : 1.0f; }

// its words block as it comes in another's place, and that one's over it, going: where it stood, by the edge the panel stands with
void WordsCross(ElementOut& e)
{
    Growth& g = e.grow;
    if (g.crossWords >= 1)
        return;
    ScaleAlpha(g.words, g.lit[5]);
    const Growth::Said& o = g.wordsGone;
    const bool right = o.at[0] + o.at[2] > e.x0 + e.x1 || fabsf(o.at[2] - g.to[2]) <= fabsf(o.at[0] - g.to[0]);
    const float dx = (right ? g.to[2] - o.at[2] + g.by.ex : g.to[0] - o.at[0] + g.by.dx), dy = g.to[1] - o.at[1] + g.by.dy, left = 1 - g.lit[5];
    for (LitSpan s : o.lists.lit)
        s.first += g.words.v[s.layer].size(), g.words.lit.push_back(s);
    for (int L = 0; L < kLayers; ++L)
        for (V v : o.lists.v[L])
            v.x += dx, v.y += dy, v.col = ScaleAlpha(v.col, o.from * left * left), g.words.v[L].push_back(v);
}

// the drawn lists of `e` into its `grow`, from what it painted
void MakeDrawn(ElementOut& e)
{
    Growth& g = e.grow;
    const GrowBy& by = g.by;
    GrowMap map, beat;
    Grown(e.kept, nullptr, by, g.kept, map);
    Grown(e.beat, nullptr, by, g.beat, beat);
    for (int L = 0; L < kLayers; ++L)
        g.wordsAt[L] = e.wordsAt[L] < e.kept.v[L].size() ? map.Of(L, e.wordsAt[L]) : static_cast<size_t>(-1);
    // (what its drawer holds, in the drawer's light, or coming in the place of what stood there)
    Box4 in;
    const float soft = DrawerEdge(e, by, in);
    for (int L = 0; L < kLayers; ++L)
    {
        const DrawerRuns &d = e.kept.drawer, &face = e.kept.face;
        Dim(g.kept.v[L], map.Of(L, d.first[L]), map.Of(L, d.end[L]), g.lit[0] * g.lit[1], in, soft, false); // (h2_frame.h Growth::lit)
        Dim(g.kept.v[L], map.Of(L, face.first[L]), map.Of(L, face.end[L]), g.lit[2], in, 0, false);
        Dim(g.kept.v[L], map.Of(L, e.kept.also.first[L]), map.Of(L, e.kept.also.end[L]), g.lit[2], in, 0, false);
    }
    auto spans = [&](const std::vector<Span>& from, std::vector<Span>& to) {
        to.clear();
        for (const Span& s : from)
        {
            const size_t a = map.Of(s.layer, s.first);
            to.push_back({s.layer, a, map.Of(s.layer, s.first + s.count) - a});
        }
    };
    spans(e.regions, g.regions), spans(e.spans, g.spans);
    // (the host's pictures, in triangles: their first `hostDrawn` vertices drawn)
    g.host.clear(), g.hostDrawn = 0;
    for (size_t i = 0; i + 3 <= e.host.size(); i += 3)
    {
        if (i == e.hostDrawn / 3 * 3)
            g.hostDrawn = g.host.size();
        V t[3] = {e.host[i], e.host[i + 1], e.host[i + 2]};
        PutHeld(t, by.held, g.host, true);
    }
    if (e.hostDrawn >= e.host.size())
        g.hostDrawn = g.host.size();
    if (e.whose)
        Dim(g.host, 0, g.host.size(), g.lit[2], in, 0, true);
    g.hostGone = 0;
    DrawerGoes(e, g.drawer, e.kept.drawer.Any() || e.row->drawerDown ? g.lit[3] : g.lit[0], !e.kept.drawer.Any());
    DrawerGoes(e, g.face, g.lit[4], false);
    // (a box beyond the outline's inner side is left with no room: its row can still be in hand, never clicked)
    g.hits = e.hits;
    for (HitBox& h : g.hits)
    {
        const int k = by.held.At((h.y0 + h.y1) / 2);
        const float down = by.held.band[k].dy;
        const Box4 cut = HeldCut(by.held, k);
        const float across = by.held.Across((h.x0 + h.x1) / 2, (h.y0 + h.y1) / 2);
        h.x0 = std::min(std::max(h.x0 + across, cut.x0), cut.x1), h.x1 = std::max(h.x0, std::min(h.x1 + across, cut.x1));
        h.y0 = std::min(std::max(h.y0 + down, cut.y0), cut.y1), h.y1 = std::max(h.y0, std::min(h.y1 + down, cut.y1));
    }
}
} // namespace

void KeepDrawer(ElementOut& e)
{
    Growth& g = e.grow;
    const auto keep = [&](const DrawerRuns& r, Growth::Gone& to, uint64_t is) {
        if (!r.Any()) // (shut already: what is on its way back stays)
            return;
        to.lists.sheet = e.kept.sheet, to.is = is;
        for (LitSpan s : e.kept.lit) // (the light its lines and words wear)
        {
            const size_t from = std::max(s.first, r.first[s.layer]), end = std::min(s.first + s.count, r.end[s.layer]);
            if (end > from)
                s.first = to.lists.v[s.layer].size() + from - r.first[s.layer], s.count = end - from, to.lists.lit.push_back(s);
        }
        for (int L = 0; L < kLayers; ++L)
            to.lists.v[L].insert(to.lists.v[L].end(), e.kept.v[L].begin() + static_cast<std::ptrdiff_t>(r.first[L]), e.kept.v[L].begin() + static_cast<std::ptrdiff_t>(r.end[L]));
        std::copy(g.to, g.to + 4, to.at);
    };
    g.spare.Clear(), g.spareFace.Clear();
    keep(e.kept.drawer, g.spare, e.holds);
    if (!e.faceInPlace)
        keep(e.kept.face, g.spareFace, e.whose), keep(e.kept.also, g.spareFace, e.whose);
    if (e.whose && !e.host.empty())
        std::copy(g.to, g.to + 4, g.spareFace.at), g.spareFace.is = e.whose, g.spareFace.tex = e.hostTex == kHostHead ? kHostHeadGone : e.hostTex;
    if (g.spareFace.is)
        g.spareFace.host.assign(e.host.begin(), e.host.begin() + static_cast<std::ptrdiff_t>(std::min(e.hostDrawn, e.host.size()) / 3 * 3));
}

bool GrowHolds(const Growth& g, int axis, float& size, double t, float H)
{
    const float less = g.size[axis] - size;
    const double since = t - g.opened[axis]; // (under 0: the clock went back, a test's alone - the HUD's is the PC's; the time is over)
    if (!g.has || !(less > 0) || !(since >= 0 && since < (less < uiease::kContentHyst * H ? kGrowHoldSmall : kGrowHold)))
        return false;
    size = g.size[axis];
    return true;
}

void Grown(const Lists& from, const Pose* pose, const GrowBy& by, Lists& to, GrowMap& map)
{
    const GrowBy::Held& h = by.held;
    const bool cuts = h.Cuts();
    for (int L = 0; L < kLayers; ++L)
    {
        const std::vector<V>& a = from.v[L];
        std::vector<V>& b = to.v[L];
        std::vector<size_t>& starts = map.at[L];
        b.clear(), b.reserve(a.size()), starts.clear();
        // (the triangles from `i` to `end`, each where `put` says)
        auto each = [&](size_t i, size_t end, auto put) {
            for (; i + 3 <= end; i += 3)
            {
                V t[3] = {a[i], a[i + 1], a[i + 2]};
                if (cuts)
                    starts.push_back(b.size());
                put(t);
            }
        };
        auto holds = [&](V (&t)[3]) {
            for (int k = 0; k < 3 && pose; ++k)
            {
                const P q = pose->Of(t[k].x, t[k].y);
                t[k].x = q.x, t[k].y = q.y;
            }
            PutHeld(t, h, b);
        };
        V c[4];
        for (size_t k = 0; (L == kLWords || L == kLInk) && h.Torn() && k + 3 <= a.size();) // (the red and blue, under every run of the list)
        {
            const int n = ShapeAt(a, k, pose, c);
            PutTorn(c, n, h, -1, b), PutTorn(c, n, h, 1, b);
            k += n == 4 ? 6 : 3;
        }
        size_t i = 0;
        for (const Framed& f : from.frames)
        {
            if (h.Torn()) // (an outline tears with what it holds)
                break;
            const bool rx = RidesX(f, by), ry = RidesY(f, by);
            if (!(rx && ry) || f.first[L] < i || f.end[L] <= f.first[L]) // (an outline of a part alone: as what the panel holds)
                continue;
            each(i, f.first[L], holds);
            // (with a drawer's steps: the panel's own part of it stands, the drawer's alone is spread)
            const Spread x(f.x0, f.stepX > 0 ? f.stepX : f.x1, by.dx, by.ex, by.corner), y(f.y0, f.stepY > 0 ? f.stepY : f.y1, by.dy, by.ey, by.corner);
            if (f.fromFoot && by.ey < by.dy) // (a drawer part of the way out: whole as painted, so far up with its foot, cut at its edge -
            {                                // squeezed shorter than its light reaches, that light would stand under its foot)
                each(f.first[L], f.end[L], [&](V (&t)[3]) {
                    for (V& v : t)
                        v.x = x.Of(v.x), v.y += by.ey;
                    CutTriangle(t, {-kFar, f.y0 + by.dy, kFar, kFar}, b);
                });
                i = f.end[L];
                continue;
            }
            each(f.first[L], f.end[L], [&](V (&t)[3]) {
                for (V& v : t)
                    v.x = x.Of(v.x), v.y = y.Of(v.y);
                b.insert(b.end(), t, t + 3);
            });
            i = f.end[L];
        }
        while (h.Torn() && i + 3 <= a.size()) // (what stands in one strip whole is as many vertices as before)
        {
            const int n = ShapeAt(a, i, pose, c);
            starts.insert(starts.end(), n == 4 ? 2 : 1, b.size());
            PutTorn(c, n, h, 0, b);
            i += n == 4 ? 6 : 3;
        }
        each(i, a.size(), holds);
        if (cuts)
            starts.push_back(b.size());
    }
    to.frames.clear(), to.rows.clear(); // (what is drawn is never moved again)
    to.sheet = from.sheet, to.scrim = map.Of(kLDim, from.scrim), to.lit.clear();
    for (LitSpan s : from.lit)
    {
        const size_t first = map.Of(s.layer, s.first);
        s.count = map.Of(s.layer, s.first + s.count) - first, s.first = first;
        if (s.count)
            to.lit.push_back(s);
    }
}

void Frame::GrowBack()
{
    for (ElementOut& e : els)
    {
        Growth& g = e.grow;
        g.wasOut = g.out, g.wasSaid = g.saidOut, g.out = g.saidOut = false;
        if (g.wasOut)
            Swap(e);
        if (g.wasSaid)
            std::swap(e.words, g.words);
    }
}

// EVERY DRAWER'S WAY OUT AND BACK (OW 2530, 2611 "our one behavior"; the maintainer, 23 Dec 2026: "all transitions and fades smoothened out, LB
// stuff included"), the one course of them all: how far it is out is its light, so its outline and what it holds come and go together, slow at
// both ends, from wherever they are when it turns round. A panel's own drawer (LB's, the weapon groups', the scan's) has its time here; one that is
// an element of its own (who speaks) goes by that one's light (Fade: the last frame's, or at once as that is), and the panel it hangs from is
// painted round it as far as it is out, each frame of that quarter second: a painted outline drawn at another height would stretch the raster of
// its glass. What it holds larger or smaller than before, the drawer open: by the same ease. With no motion it stands at its size while its light
// comes and goes; with none at all it is there and gone at once
void Frame::Slides(double dt)
{
    const bool goes = dt >= 0 && dt < 1, moves = lifeNow_.moves && goes, still = lifeNow_.still || !goes;
    for (ElementOut& e : els)
        e.down = 0;
    for (ElementOut& e : els)
    {
        ElementOut::Slide& s = e.slide;
        if (!e.row)
            continue;
        const bool own = !e.row->drawerDown, leaves = !e.shown && e.ok && e.fade > 0 && !still;
        float to[4] = {}; // (how far the drawer it is placed with takes the outline)
        bool open = !own;
        if (!e.shown && !leaves)
        {
            s = {};
            continue;
        }
        if (e.shown && !own)
            to[3] = e.y1 - e.hangsY;
        else if (e.shown && !e.closed && e.seat.Open())
            to[0] = -e.seat.left, to[1] = -e.seat.rise, open = !(e.shuts[0] > 0 || e.shuts[1] > 0);
        else if (e.shown && !e.closed && e.drawer > 0)
            to[e.x0 + e.x1 < W_ ? 2 : 0] = e.x0 + e.x1 < W_ ? e.drawer : -e.drawer, open = true;
        if (e.shown)
            std::copy(to, to + 4, s.placed);
        const float step = static_cast<float>(goes ? dt : 0);
        if (e.shown && open)
        {
            const bool out = own ? s.way > 0 : e.fade > 0;
            bool other = false;
            for (int k = 0; k < 4; ++k)
                other = other || fabsf(to[k] - s.to[k]) >= kHardly;
            if (!moves || !out)
                s.ease = 1;
            else if (other)
                std::copy(s.deep, s.deep + 4, s.was), s.ease = !own && to[3] < s.deep[3] ? -kDrawerOut / kDrawerIn : 0.0f; // (who speaks in fewer rows: once the last one's words are gone)
            s.ease = moves ? std::min(1.0f, s.ease + step / kDrawerIn) : 1.0f;
            for (int k = 0; k < 4; ++k)
                s.to[k] = to[k], s.deep[k] = s.ease < 1 ? s.was[k] + (to[k] - s.was[k]) * FadeLight(std::max(0.0f, s.ease)) : to[k];
        }
        if (own && e.shown)
            s.way = still ? (open ? 1.0f : 0.0f) : open ? std::min(1.0f, s.way + step / kHandIn) : std::max(0.0f, s.way - step / kHandOut);
        else if (!own)
            s.way = still && e.shown ? 1.0f : e.fade;
        s.light = FadeLight(s.way);
        const float share = moves ? s.light : own && !(s.way > 0) ? 0.0f : 1.0f;
        for (int k = 0; k < 4; ++k)
            s.out[k] = share < 1 || s.ease < 1 ? roundf(s.deep[k] * share) : s.deep[k]; // (whole px, both outlines the same)
        if (!own && e.joins > 0)
            for (ElementOut& p : els)
                if (p.row && p.shown && p.row->id == e.hangsFrom)
                    p.down = s.out[3];
    }
}

void Frame::Grow(const Model& m, double dt)
{
    // (at once with the motion reduced or off, the HUD's first frame or its first after a while, and while its clock stands)
    const bool moves = lifeNow_.moves && dt > 0 && dt < 1;
    constexpr size_t kTornMost = 90000; // (vertices, as drawn)
    size_t torn = 0;
    for (ElementOut& e : els)
    {
        Growth& g = e.grow;
        float box[4];
        const bool here = e.row && e.ok && e.shown && !e.stand.all && e.row->home != Home::Given && !e.row->described && !e.circle && GrowBox(e, box);
        const bool was = g.has && (!here || e.bare == e.wasBare); // (another form of it comes as a new panel: Fade)
        g.has = here || (was && e.ok && !e.shown && e.fade > 0); // (one that leaves goes on to where it was placed)
        GrowBy by;
        if (here)
        {
            for (int k = 0; k < 2; ++k)
            {
                if (!was)
                    g.opened[k] = -1e300;
                else if (g.asked[k] > g.was[k] + kHardly)
                    g.opened[k] = m.given.t;
                g.was[k] = g.asked[k], g.size[k] = box[2 + k] - box[k] - (k ? e.down : 0.0f);
            }
            g.hung = e.down;
            g.middle = e.kept.frames.size() == 1 && e.kept.frames[0].middle;
            // (and until it is back at its own width: a drawer that shuts goes under the edge it came out of)
            g.fromRight = (e.kept.frames.size() == 1 && e.kept.frames[0].fromRight) || (was && g.fromRight && g.now[2] - g.now[0] > box[2] - box[0] + kHardly);
            g.fromTop = e.kept.frames.size() == 1 && e.kept.frames[0].fromTop;
            g.fromFoot = e.kept.frames.size() == 1 && e.kept.frames[0].fromFoot;
            std::copy(box, box + 4, g.to);
            // (the panel's own edges, without its drawer)
            const float whole = g.fromFoot || !e.row->drawerDown ? 1.0f : 0.0f; // (who speaks in its frameless look only comes and goes with its light)
            for (int k = 0; k < 4; ++k)
                g.shellTo[k] = box[k] - whole * e.slide.placed[k] - (k == 3 ? g.hung : 0.0f);
            if (!was) // (one that comes: its light brings it, at its place and as far off it as what it rests on)
            {
                float d[2] = {}, v[2] = {};
                if (moves && !(e.joins > 0) && !g.fromTop) // (what is joined to its panel comes out of it: that one's top stands, its foot is what goes)
                    RestsAt(e, box, d, v);
                for (int k = 0; k < 4; ++k)
                    g.shell[k] = g.shellTo[k] + d[k & 1], g.shellV[k] = v[k & 1];
            }
        }
        if (g.has)
        {
            // (how far its drawer takes them: a panel's own, who speaks, and one whose whole panel is the drawer - out from under what it stands
            // on, Framed::fromFoot, or down from over the screen's top edge, Framed::fromTop - by its own light)
            float out[4] = {};
            g.hides = 0;
            const float hidden = lifeNow_.moves && dt >= 0 && dt < 1 ? 1 - FadeLight(e.fade) : 0.0f;
            if (g.fromTop)
                out[1] = out[3] = -roundf(g.to[3] * hidden);
            else if (g.fromFoot && !e.row->drawerDown)
                g.hides = roundf((g.to[3] - g.to[1]) * hidden), out[3] = -g.hides;
            else if (g.fromFoot || !e.row->drawerDown)
                std::copy(e.slide.out, e.slide.out + 4, out), g.hides = e.row->drawerDown ? e.slide.deep[3] - e.slide.out[3] : 0.0f;
            for (int k = 0; k < 4; ++k)
            {
                if (was)
                    uiease::Glide(g.shell[k], g.shellV[k], g.shellTo[k], static_cast<float>(dt));
                if (!moves || (fabsf(g.shell[k] - g.shellTo[k]) < kHardly && fabsf(g.shellV[k]) < kSlow))
                    g.shell[k] = g.shellTo[k], g.shellV[k] = 0;
                g.now[k] = g.shell[k] + out[k] + (k == 3 ? g.hung : 0.0f);
                if (fabsf(g.now[k] - g.to[k]) < 0.01f)
                    g.now[k] = g.to[k];
            }
            g.shut = (e.shuts[0] > 0 || e.shuts[1] > 0) && !(e.slide.way > 0);
            if (g.shut) // (and no size of it is kept)
                g.opened[0] = g.opened[1] = -1e300;
            RowsGo(g, e.kept.rows, e.kept.frames, was, moves, static_cast<float>(dt));
            by = ByOf(g, e.kept.frames, e.u);
        }
        // (what was painted anew: the drawer shut, or it holds something else than it did - that crosses with what stood there)
        const bool still = lifeNow_.still || !(dt >= 0 && dt < 1), seen = was && e.fade > 0 && !still;
        const float step = still ? 1.0f : static_cast<float>(dt) / kCross;
        const bool speaks = e.row && e.row->drawerDown;
        const auto crosses = [&](bool now, uint64_t is, Growth::Gone& last, Growth::Gone& gone, uint64_t& shows, float& way) {
            // (`way` 0..1: the two cross; or, ElementOut::turns, the first half the old goes, the second the new comes)
            const bool turns = e.turns || (e.faceTurns && &gone == &g.face);
            is = now ? is : 0;
            if (!seen)
                gone.Clear(), gone.turns = false, way = 1;
            else if (last.Count() && (is != last.is || !now))
            {
                // (however fast one follows another, the brighter of the two that cross goes on from its light and the new one takes the other's
                // place: never dark, never a jump of more than what was hardly seen; what comes back while it goes turns round)
                const float stood = gone.turns ? std::max(0.0f, 2 * way - 1) : way, goes = !gone.Count() ? 1 - way : gone.turns ? std::max(0.0f, 1 - 2 * way) : 1 - way;
                const bool face = &gone == &g.face, back = gone.Count() && is && is == gone.is;
                if (back && turns && goes > stood)
                    gone.Clear(), gone.turns = true, way = (1 + goes) / 2;
                else if (!gone.Count() && goes > stood)
                    way = turns ? (1 + stood) / 2 : stood, gone.turns = turns; // (it came to an empty place itself)
                else
                {
                    const bool stays = goes > stood && !back;
                    if (!stays)
                        std::swap(gone, last), gone.from = face || turns ? 1.0f : Ahead(stood);
                    const float at = stays ? goes : stood;
                    way = !now && !speaks && !face ? 1.0f : turns ? (1 - at) / 2 : 1 - at, gone.turns = turns; // (a drawer that shuts goes in its own light)
                }
            }
            else if ((speaks || &gone == &g.face) && is && is != shows && !last.Count() && gone.turns && gone.Count() && way < 0.5f)
                ; // (a face that comes a frame after its words: the last one goes on going, and this comes after it)
            else if ((speaks || &gone == &g.face) && is && is != shows && !last.Count())
                gone.Clear(), gone.turns = e.turns && &gone == &g.face && g.cross < 1, way = 0; // (nothing stood there: a face that comes with other words, after the last ones, or to words already read)
            last.Clear();
            shows = is, way = std::min(1.0f, way + (still ? 1.0f : !gone.turns ? step : static_cast<float>(dt) / (2 * (way < 0.5f ? kDrawerOut : kDrawerIn))));
        };
        // (their lights: what comes, what goes - words that cross lie on one another: the old ones a little ahead, so no two lines are read at once)
        const auto comes = [](const Growth::Gone& gone, float way) { return gone.turns ? FadeLight(std::max(0.0f, 2 * way - 1)) : FadeLight(way); };
        const auto leaves = [](const Growth::Gone& gone, float way, bool words) {
            const float left = gone.turns ? FadeLight(std::max(0.0f, 1 - 2 * way)) : 1 - FadeLight(way);
            return gone.from * (words && !gone.turns ? left * left : left);
        };
        const bool paints = g.seen != e.subSeen;
        if (paints || g.cross < 1 || g.crossFace < 1)
        {
            crosses(e.kept.drawer.Any(), e.holds, g.spare, g.drawer, g.shows[0], g.cross);
            crosses(e.kept.face.Any() || e.whose, e.whose, g.spareFace, g.face, g.shows[1], g.crossFace);
        }
        if (!was || (e.kept.drawer.Any() || speaks ? g.cross >= 1 : !(e.slide.way > 0)))
            g.drawer.Clear();
        if (!was || g.crossFace >= 1)
            g.face.Clear();
        // (its words block: another's, at the same place - the target card at another target)
        if (Growth::Said& last = g.wordsWere; last.is && last.is != e.says && e.says && seen && dt > 0)
            if (!(g.wordsGone.is && g.wordsGone.is != e.says && g.crossWords < 0.5f)) // (as what a drawer holds: another so soon, and the last one goes on going)
                std::swap(g.wordsGone, last), g.wordsGone.from = Ahead(g.crossWords), g.crossWords = 1 - g.crossWords;
        g.wordsWere.Clear();
        g.crossWords = seen ? std::min(1.0f, g.crossWords + step) : 1.0f;
        if (g.crossWords >= 1)
            g.wordsGone.Clear();
        const float lit[6] = {speaks ? 1.0f : e.slide.light, comes(g.drawer, g.cross), comes(g.face, g.crossFace), leaves(g.drawer, g.cross, true), leaves(g.face, g.crossFace, false), FadeLight(g.crossWords)};
        const bool drawer = g.drawer.Count() > 0 || g.face.Count() > 0 || (e.kept.drawer.Any() && lit[0] * lit[1] < 1) || ((e.kept.face.Any() || e.whose) && lit[2] < 1);
        const bool dims = !std::equal(lit, lit + 5, g.lit), saysDims = lit[5] != g.lit[5];
        std::copy(lit, lit + 6, g.lit);
        // (not the marks at screen points: an aim that jumps would point elsewhere)
        if (lifeNow_.glitch > 0 && !by.On() && !drawer && e.row && e.ok && e.shown && !e.stand.all && e.row->home != Home::Screen && e.row->home != Home::Given && !e.row->described)
        {
            // (a torn part is made and sent again, twice what it was or a little over: only so much of the HUD a picture, the arch at a blow alone)
            const size_t n = e.kept.Count() + e.words.Count();
            if ((!e.circle || lifeNow_.blow) && e.row->kind != kElMiddle && torn + 2 * n <= kTornMost)
                Tear(lifeNow_, e, LifeOf(e), by);
        }
        const bool same = by == g.by && g.wasOut && !dims, said = (by.On() && (by.held.On() || !e.words.frames.empty())) || g.crossWords < 1;
        g.by = by;
        for (Slot& s : e.slots)
            s.Grow(by.held);
        if (by.On() || drawer)
        {
            if (!same || g.seen != e.subSeen) // (or painted again: its meters' lit runs and its boxes with every paint)
                MakeDrawn(e);
            Swap(e), g.out = true;
            torn += by.held.Torn() ? e.kept.Count() + e.words.Count() : 0;
        }
        if (said) // (its words block by itself: another target's leaves the panel's own as it was sent)
        {
            if ((!same || saysDims || !g.wasSaid || e.freshWords))
            {
                GrowMap map;
                Grown(e.words, nullptr, by, g.words, map);
                WordsCross(e);
                e.freshWords = true;
            }
            std::swap(e.words, g.words), g.saidOut = true;
        }
        g.seen = e.subSeen;
        e.fresh = e.fresh || (g.out ? !same : g.wasOut);
        e.freshWords = e.freshWords || (g.wasSaid && !said);
    }
}
} // namespace h2
