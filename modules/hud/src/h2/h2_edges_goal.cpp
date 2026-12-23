// HUD 2's edges (h2_edges.h): a new objective's arrival and the speedrun clock, the two late pieces of the Neural Net panel.
// THE ARRIVAL (lane_scratch\lastpieces\design.md section 1; h2_model.h Fin::objectiveAge): bare writing at the top centre -
// "NEW OBJECTIVE" over the objective's words, the diamond before them, white when new - that stands obj_hold seconds and then
// goes to the panel's own objective row. One place at a time: while a line is spoken, where the top edge's free span is
// short or the words take more than two rows, the bare line is not shown and the panel announces it itself (its row larger,
// its outline flashing white once; h2_frame.cpp Announce).
// In a base's rooms it stands under the page's panels and who speaks, and goes with its time: no panel there has an objective row.
// THE CLOCK (design.md section 5, OW 1286): the panel's foot row - the split's name at the left, the difference to the best
// run before the time at the right. Only the figures that change are sent again (live slots).
#include "h2_edges_kit.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace h2
{
namespace edgekit
{
namespace
{
// (times: plan_050 unit 12's, sidechat.md section 4)
constexpr float kGoalIn = 0.25f, kGoalGo = 0.4f;
constexpr float kGoalSpan = 300, kGoalAir = 16; // (u: the least span it stands in, the span's air it leaves)
constexpr int kGoalRows = 2;
constexpr float kGoalHead = 24;                 // (its headline row's height, u)
std::wstring ClockText(float s)
{
    const long long t = static_cast<long long>(floor(std::max(0.0, static_cast<double>(s)) * 10 + 0.001)); // (tenths)
    const int h = static_cast<int>(t / 36000), mi = static_cast<int>(t / 600 % 60), se = static_cast<int>(t / 10 % 60), d = static_cast<int>(t % 10);
    wchar_t b[32];
    if (h > 0)
        swprintf(b, 32, L"%d:%02d:%02d.%d", h, mi, se, d);
    else
        swprintf(b, 32, L"%d:%02d.%d", mi, se, d);
    return b;
}
std::wstring DeltaText(float s)
{
    const long long t = static_cast<long long>(fabs(static_cast<double>(s)) * 10 + 0.001);
    wchar_t b[32];
    swprintf(b, 32, L"%ls%lld.%lld", s < 0 ? L"-" : L"+", t / 10, t % 10);
    return b;
}
// a word of the clock in a live slot, its right end at x1; its width
float LiveRight(Env& v, float x1, float rowTop, float rowH, const std::wstring& s, float px, float tier)
{
    const Cap cap = CapAt(v.p, kRoleListRow, px);
    RoleAs vo(v.p, kRoleListRow);
    if (v.c)
        v.c->Live(x1, rowTop + rowH / 2 - (cap.top + cap.foot) / 2, s, px, "ra", tier, 0);
    return v.p.Width(s, px);
}
} // namespace

uint64_t GoalShowing(const Model& m) { return Hash().S(m.fin.objective.v).Fact(m.fin.objectiveSeq).h; }
bool GoalToPanel(const Model& m) { return m.given.scene == kSceneFlight && !(m.fin.objectiveKind.Has() && m.fin.objectiveKind.v == kObjectiveNone); }
GoalPhase GoalNow(const Model& m, const LifeNow& life, const EdgesLook& k)
{
    GoalPhase g;
    const Fin& f = m.fin;
    if (!(k.objHold > 0) || !f.objective.Has() || f.objective.v.empty() || !f.objectiveAge.Has() || f.objectiveAge.v < 0)
        return g;
    const bool still = !life.moves;
    const float t = f.objectiveAge.v, stands = kGoalIn + k.objHold;
    if (t >= stands + (still ? 0 : kGoalGo))
        return g;
    g.light = still ? 1 : std::max(1.0f / 16, Quant(t / kGoalIn));
    g.fresh = !still && t < kGoalIn && life.fx > 0; // (its white outline once: none with the flashes off, LifeNow::fx)
    g.go = t > stands ? (t - stands) / kGoalGo : 0;
    return g;
}

void GoalDiamond(Env& v, Painter& q, Lists& out, float x, float yc, float d, bool fresh)
{
    const float cx = x + d / 2, fx = v.life.fx;
    const std::vector<P> pts = {{cx, yc - d / 2}, {cx + d / 2, yc}, {cx, yc + d / 2}, {cx - d / 2, yc}};
    if (!fresh || fx >= 1)
        return q.Cell(pts, fresh ? kFamIce : v.k.diamondFam, true, out.v[kLCells]);
    // (new, below Full: its colour toward the ice at the flashes' share, LifeNow::fx)
    Look lk = q.LookOf();
    for (int e = 0; e < 2; ++e)
        lk.fam[v.k.diamondFam][e] = Mix(lk.fam[v.k.diamondFam][e], lk.fam[kFamIce][e], fx);
    Painter r = q.With(lk);
    r.Cell(pts, v.k.diamondFam, true, out.v[kLCells]);
    if (!r.ok)
        q.ok = false, q.why = r.why;
}

float BodyGoalLine(Env& v, float x0, float y0, float x1)
{
    const GoalPhase g = GoalNow(v.m, v.life, v.k);
    if (!(g.light > 0) || !v.st)
        return 0;
    const float u = v.u, px = v.el.text * u, pitch = v.el.pitch * u, headPx = v.k.nameText * u, d = v.k.diamond * u, lead = d > 0 ? d + 10 * u : 0;
    const int kind = v.m.fin.objectiveKind.Has() ? v.m.fin.objectiveKind.v : static_cast<int>(kObjectiveNew);
    const std::wstring head = kind == kObjectiveNew ? v.k.objWord : kind == kObjectiveAgain ? v.k.objAgain : std::wstring(); // (none: the game's other lines, words alone)
    const float headH = head.empty() ? 0 : kGoalHead * u;
    std::vector<std::wstring>& rows = v.st->goalRows;
    if (!v.c)
    {
        rows.clear();
        const float room = std::min(v.k.objW * u, x1 - x0 - kGoalAir * u) - lead;
        if (x1 - x0 < kGoalSpan * u || !(room > 0))
            return 0;
        rows = Wrap(v.p, kRoleCardName, v.m.fin.objective.v, px, room, room, kGoalRows + 1);
        if (static_cast<int>(rows.size()) > kGoalRows)
            return rows.clear(), 0.0f;
    }
    float textW = 0, headW = 0;
    {
        RoleAs vo(v.p, kRolePanelTitle);
        headW = head.empty() ? 0 : v.p.Width(head, headPx);
    }
    {
        RoleAs vo(v.p, kRoleCardName);
        for (const std::wstring& r : rows)
            textW = std::max(textW, v.p.Width(r, px));
    }
    const float w = std::max(headW, lead + textW), h = headH + pitch * static_cast<float>(rows.size());
    v.need = std::max(v.need, w);
    if (!v.c)
        return h;
    // its words at (x, y) into `out`
    const Look base = v.p.LookOf();
    Look look = base;
    look.stroke *= g.light;
    auto words = [&](Lists& out, float x, float y) {
        Painter q = v.p.With(out, look);
        q.Into({v.c->e.x0, v.c->e.y0, v.c->e.x1, v.c->e.y1});
        if (d > 0)
            GoalDiamond(v, q, out, x, y + pitch / 2, d, g.fresh);
        RoleAs vq(q, kRoleCardName);
        const Cap cap = CapAt(q, kRoleCardName, px);
        for (size_t i = 0; i < rows.size(); ++i)
            q.Word(x + lead, y + pitch * (static_cast<float>(i) + 0.5f) - (cap.top + cap.foot) / 2, rows[i], px, "la", g.light, 0);
        if (!q.ok)
            v.p.ok = false, v.p.why = q.why;
    };
    const float bx = x0 + (w - lead - textW) / 2, by = y0 + headH;
    if (!(g.go > 0))
    {
        if (v.draw)
        {
            if (!head.empty())
                Say(v, kRolePanelTitle, x0 + (w - headW) / 2, y0, headH, head, headPx, "la", 0.86f * g.light, 0);
            words(v.c->e.kept, bx, by);
        }
        return h;
    }
    // on its way to the panel's row (a panel not shown: it stays where it stands and goes with its time)
    const EdgeState* nn = v.c->e.goesTo && v.c->e.goesTo->shown ? static_cast<const EdgeState*>(v.c->e.goesTo->kindState.get()) : nullptr;
    const float s = g.go * g.go * (3 - 2 * g.go), gx = nn ? bx + (nn->goalX - bx) * s : bx, gy = nn ? by + (nn->goalY - pitch / 2 - by) * s : by;
    if (Lists* out = v.c->Own(Hash().I(0x474F).F(gx).F(gy).I(static_cast<int64_t>(v.c->lookKey)).S(v.m.fin.objective.v).h))
        words(*out, gx, gy);
    return h;
}

float BodyClock(Env& v, float x0, float y, float x1)
{
    const Fin& f = v.m.fin;
    if (!f.runTime.Has())
        return 0;
    const float u = v.u, px = v.el.text * u, big = v.k.clockText * u, pitch = std::max(v.el.pitch, v.k.clockText + 6) * u, air = 6 * u;
    RowFrom(v, Hash().I(0x434C4B).h, y);
    if (v.draw)
        v.p.Line({{x0, y + air / 2}, {x1, y + air / 2}}, 1.5f, kFamFrame, v.p.Quiet(0.8f), v.p.QuietGlow(0.3f), v.p.QuietGlow(0.4f));
    const float yt = y + air;
    // the time: its last three characters (seconds and tenths) apart from the rest, so ten times a second only they are sent
    const std::wstring t = ClockText(f.runTime.v);
    const size_t cut = t.size() - 3;
    float x = x1 - LiveRight(v, x1, yt, pitch, t.substr(cut), big, 1.0f);
    x -= LiveRight(v, x, yt, pitch, t.substr(0, cut), big, 1.0f) + 12 * u;
    // the difference: ahead in the game's friendly green, behind in white with "+" (never red: red is damage and alarm)
    if (f.runDelta.Has())
    {
        const std::wstring s = DeltaText(f.runDelta.v);
        if (f.runDelta.v < 0)
        {
            float w = 0;
            {
                RoleAs vo(v.p, kRoleListRow);
                w = v.p.Width(s, px);
            }
            SayIn(v, x - w, yt, pitch, s, px, StandingName(v.m.travel.colours, kFriendly), 1, 1);
            x -= w + 12 * u;
        }
        else
            x -= LiveRight(v, x, yt, pitch, s, px, 1.0f) + 12 * u;
    }
    float under = 0; // (the split's further lines, under its first)
    if (f.runSplit.Has())
    {
        // (its room beside the figures at their widest: a running clock never sends a word to another line)
        float figures = 0;
        {
            RoleAs vo(v.p, kRoleListRow);
            auto wide = [&](std::wstring s, float at) {
                for (wchar_t& c : s)
                    c = c >= L'0' && c <= L'9' ? L'8' : c;
                return v.p.Width(s, at) + 12 * u;
            };
            figures = wide(t.substr(cut), big) - 12 * u + wide(t.substr(0, cut), big) + (f.runDelta.Has() ? wide(DeltaText(f.runDelta.v), px) : 0);
            v.need = std::max(v.need, v.p.Width(f.runSplit.v, px) + figures);
        }
        const float room = std::max(1.0f, x1 - x0 - figures), line = v.el.pitch * u;
        const std::vector<std::wstring> lines = Wrap(v.p, kRoleListRow, f.runSplit.v, px, room, room);
        for (size_t i = 0; i < lines.size(); ++i)
            Say(v, kRoleListRow, x0, yt + line * static_cast<float>(i), pitch, lines[i], px, "la", 0.86f, 0);
        under = line * static_cast<float>(std::max<size_t>(1, lines.size()) - 1);
    }
    v.need = std::max(v.need, x1 - x);
    return air + pitch + under;
}
void ClockKeys(const Model& m, Hash& kept, Hash& live)
{
    const Fin& f = m.fin;
    kept.I(static_cast<int>(f.runTime.k)).I(f.runTime.Has() ? static_cast<int>(ClockText(f.runTime.v).size()) : 0).Fact(f.runSplit);
    kept.I(static_cast<int>(f.runDelta.k)).I(f.runDelta.Has() && f.runDelta.v < 0);
    if (f.runDelta.Has())
        (f.runDelta.v < 0 ? kept : live).I(static_cast<int64_t>(floorf(f.runDelta.v * 10)));
    if (f.runTime.Has())
        live.I(static_cast<int64_t>(floor(static_cast<double>(f.runTime.v) * 10 + 0.001)));
}
} // namespace edgekit

bool EdgesAnnounce(const Model& m, const FrameIn& in, const LifeNow& life, const ElementOut& line)
{
    if (!in.edges || !in.edges->el[kEdgeGoal].show || line.shown)
        return false;
    const edgekit::GoalPhase g = edgekit::GoalNow(m, life, *in.edges);
    return g.light > 0 && !(g.go > 0) && edgekit::GoalToPanel(m);
}
} // namespace h2
