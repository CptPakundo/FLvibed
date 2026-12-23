// HUD 2's top left and edges (h2_edges.h): the look's fields and the kind `edges` - the Neural Net panel, the
// warnings, the own ship's tag, the notice, the prompts and the tooltip, each its row's own element.
// Each element lays itself out by one function (Body) that measures and, with the chrome, draws: the size Place sees is the
// size drawn. Everything an element shows that changes seldom is in its kept block (its key: the facts it shows and the
// look); a bar's fill (the protected ship's) is a meter range, a new warning's beat a kept copy.
// The line spoken to the player and the typing box: h2_edges_talk.cpp; the objective's arrival and the clock:
// h2_edges_goal.cpp; the maneuver row: h2_edges_man.cpp; what these files share: h2_edges_kit.h.
#include "h2_edges_kit.h"

#include "h2_barlook.h"
#include "h2_buttons.h"
#include "h2_chat.h"
#include "h2_gauge.h" // the warnings at each gauge: the answer's box, the Neural Net panel's state rows
#include "h2_lb.h" // the one hold mark HUD-wide (LbHoldW / LbHoldMark)
#include "h2_lookfile.h"
#include "h2_sense.h" // (FreePointer: the pointer over the side chat's place)
#include "ui/linebreak.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>

namespace h2
{
using namespace edgekit;
namespace
{
// ---- the file's rows (h2_lookfile.h)
namespace lf = lookfile;
constexpr const char* kFormNames[kEdgeForms] = {"panel", "thin", "bare"};
constexpr const char* kAlertNames[kAlerts] = {"shield", "hull", "missile", "disrupted", "holdfull", "tractor", "locked", "radiation", "invite", "trade"};
constexpr const char* kSupplyNames[4] = {"nano", "batt", "cm", "mines"};
constexpr lf::Words kFamWords(kFamNames, "alarm", kFamAlarm), kEls(kEdgeIds), kAlertKinds(kAlertNames);
// an element's
constexpr lf::Field<EdgeElLook> kElSets[] = {
    lf::Flag<&EdgeElLook::show>("show"),
    lf::Word<&EdgeElLook::form>("form", kFormNames),
    lf::Number<&EdgeElLook::text>("text", "u", 0, lf::kSize),
    lf::Number<&EdgeElLook::title>("title", "u", 0, lf::kSize),
    lf::Number<&EdgeElLook::pad>("pad", "u", 0, lf::kSize),
    lf::Number<&EdgeElLook::pitch>("pitch", "u", 0, lf::kSize),
    lf::Number<&EdgeElLook::minW>("min_w", "u", 0, lf::kWide), // (its most: its width in layout.tsv, the one home of widths)
};
// an alert's cells after its kind, in their order
constexpr lf::Field<AlertLook> kAlertCells[] = {
    lf::Word<&AlertLook::fam>("fam", kFamWords),
    lf::Text<&AlertLook::word>("word"),
    lf::Text<&AlertLook::out>("out"),
    lf::Text<&AlertLook::answer>("answer"),
    lf::Number<&AlertLook::art>("art", "", 0, 999), // (a picture's id: the host's are under 100)
    lf::Word<&AlertLook::supply>("supply", {kSupplyNames, "-", -1}),
};
constexpr lf::Field<EdgesLook> kWords[] = {
    lf::Text<&EdgesLook::nnTitle>("nn_title"),
    lf::Text<&EdgesLook::lagWord>("lag"),
    lf::Text<&EdgesLook::moreWord>("more"),
    lf::Text<&EdgesLook::creditsWord>("credits"),
    lf::Text<&EdgesLook::fullWord>("full"),
    lf::Text<&EdgesLook::objWord>("objective"),
    lf::Text<&EdgesLook::objAgain>("objective_again"),
    lf::Text<&EdgesLook::sendWord>("send"),
    lf::Text<&EdgesLook::closeWord>("close"),
};
constexpr int kPromptsMost = 8; // the prompts BodyPrompts can lay out
constexpr lf::Field<EdgesLook> kSets[] = {
    // the Neural Net panel
    lf::Flag<&EdgesLook::newsDot>("news_dot"),
    lf::Number<&EdgesLook::dot>("dot", "u", 0, lf::kThick),
    lf::Number<&EdgesLook::diamond>("diamond", "u", 0, lf::kSize),
    lf::Word<&EdgesLook::diamondFam>("diamond_fam", kFamWords),
    lf::Number<&EdgesLook::protectCells>("protect_cells", "", 0, lf::kCells),
    lf::Number<&EdgesLook::protectH>("protect_h", "u", 0, lf::kThick),
    lf::Number<&EdgesLook::emitter>("emitter", "u", 0, lf::kThick),
    lf::Number<&EdgesLook::sign>("sign", "u", 0, lf::kSize),
    lf::Number<&EdgesLook::stateForm>("state_form", "", 0, 1),
    // the warnings at each gauge
    lf::Above<&EdgesLook::callS>("call_s", "s", 0, lf::kHoldS),
    lf::Number<&EdgesLook::thinPic>("thin_pic", "u", 0, lf::kSize),
    lf::Number<&EdgesLook::thinH>("thin_h", "u", 0, lf::kSize),
    lf::Number<&EdgesLook::beatHz>("beat_hz", "Hz", 0, lf::kBeatHz),
    lf::Number<&EdgesLook::beatLow>("beat_low", "", 0, 1),
    lf::Number<&EdgesLook::beatW>("beat_w", "u", 0, lf::kThick),
    // the side chat
    lf::Number<&EdgesLook::chatLines>("chat_lines", "", 0, lf::kRows),
    lf::Number<&EdgesLook::chatLeast>("chat_least", "", 1, lf::kRows),
    lf::Number<&EdgesLook::railGap>("rail_gap", "u", 0, lf::kSize),
    lf::Number<&EdgesLook::railW>("rail_w", "u", 0, lf::kThick),
    lf::Number<&EdgesLook::railTick>("rail_tick", "u", 0, lf::kSize),
    lf::Number<&EdgesLook::heardA>("heard_a", "", 0, 1),
    lf::Number<&EdgesLook::heardNameA>("heard_name_a", "", 0, 1),
    lf::Number<&EdgesLook::nameEdge>("name_edge", "", 0, 4), // (x the dark outline's own light)
    lf::Number<&EdgesLook::quietS>("quiet_s", "s", 0, lf::kHoldS),
    lf::Number<&EdgesLook::nameText>("name_text", "u", 0, lf::kSize),
    lf::Number<&EdgesLook::fightHeard>("fight_heard", "", 0, 1),
    // the spoken line
    lf::Word<&EdgesLook::head, &HeadLook::form>("head_form", kHeadFormNames),
    lf::Above<&EdgesLook::head, &HeadLook::u>("head_u", "u", 0, 1000), // (a square: a little over the screen's height)
    lf::Above<&EdgesLook::head, &HeadLook::lightU>("bust_u", "u", 0, 1000),
    lf::Number<&EdgesLook::head, &HeadLook::gap>("bust_gap", "", 0, 1),
    lf::Number<&EdgesLook::head, &HeadLook::fade>("bust_fade", "", 0, 1),
    lf::Number<&EdgesLook::head, &HeadLook::emitter>("bust_emitter", "", 0, 1),
    lf::Number<&EdgesLook::head, &HeadLook::cone>("bust_cone", "", 0, 1),
    lf::Number<&EdgesLook::head, &HeadLook::openS>("bust_open", "s", 0, lf::kEaseS),
    lf::Number<&EdgesLook::head, &HeadLook::gain>("bust_gain", "x", 1, 4), // (4: render_picture.h Form::gain's end)
    lf::Number<&EdgesLook::head, &HeadLook::core>("bust_core", "", 0, 1),
    lf::Number<&EdgesLook::spokenW>("spoken_w", "u", 0, lf::kWide),
    // a new objective's arrival, the speedrun clock
    lf::Number<&EdgesLook::objHold>("obj_hold", "s", 0, lf::kHoldS),
    lf::Number<&EdgesLook::objW>("obj_w", "u", 0, lf::kWide),
    lf::Number<&EdgesLook::objBig>("obj_big", "x", 1, 4), // (x the row's own size: four rows high at most)
    lf::Number<&EdgesLook::clockText>("clock_text", "u", 0, lf::kSize),
    // the notice, the prompts, the own ship's tag, the tooltip
    lf::Number<&EdgesLook::lootMax>("loot_max", "", 0, lf::kRows),
    lf::Number<&EdgesLook::baseLine>("base_line", "u", 0, lf::kThick),
    lf::Number<&EdgesLook::barH>("bar_h", "u", 0, lf::kThick),
    lf::Number<&EdgesLook::barW>("bar_w", "u", 0, lf::kWide),
    lf::Number<&EdgesLook::centre>("centre", "", 0, 1),
    lf::Number<&EdgesLook::promptMax>("prompt_max", "", 0, kPromptsMost),
    lf::Flag<&EdgesLook::shipOneRow>("ship_one_row"),
    lf::Number<&EdgesLook::tipDx>("tip_dx", "u", 0, lf::kSize),
    lf::Number<&EdgesLook::tipDy>("tip_dy", "u", 0, lf::kSize),
    lf::Number<&EdgesLook::tipMaxW>("tip_max_w", "u", 0, lf::kWide),
    lf::Number<&EdgesLook::tipFill>("tip_fill", "", 0, 1),
};
bool ReadEl(EdgesLook& k, const lf::Cells& c, std::string& why)
{
    int e = 0;
    if (!kEls.Of(c[2], e))
        return why = c[2] + " is not " + kEls.All(), false;
    return lf::Set(kElSets, k.el[e], c, 3, why);
}
bool ReadAlert(EdgesLook& k, const lf::Cells& c, std::string& why)
{
    int a = 0;
    if (!kAlertKinds.Of(c[2], a))
        return why = c[2] + " is not " + kAlertKinds.All(), false;
    return lf::Place(kAlertCells, k.alert[a], c, 3, why);
}
bool ReadWord(EdgesLook& k, const lf::Cells& c, std::string& why) { return lf::Set(kWords, k, c, 2, why); }
bool ReadSet(EdgesLook& k, const lf::Cells& c, std::string& why) { return lf::Set(kSets, k, c, 2, why); }
constexpr lf::Row<EdgesLook> kLookRows[] = {{"el", "el key element field value", 5, 5, 4, ReadEl},
                                            {"alert", "alert key kind fam word out answer art supply", 9, 9, 3, ReadAlert},
                                            {"word", "word key name text", 4, 4, 3, ReadWord},
                                            {"set", "set key name value", 4, 4, 3, ReadSet}};

EdgeState& State(ElementOut& e)
{
    if (!e.kindState)
        e.kindState = std::make_shared<EdgeState>();
    return *static_cast<EdgeState*>(e.kindState.get());
}
int ElOf(const Row& r)
{
    for (int i = 0; i < kEdgeEls; ++i)
        if (r.id && !strcmp(r.id, kEdgeIds[i]))
            return i;
    return -1;
}
std::wstring Thousands(long long v)
{
    const bool neg = v < 0;
    std::wstring d = std::to_wstring(neg ? -v : v), o;
    for (size_t i = 0; i < d.size(); ++i)
    {
        if (i && (d.size() - i) % 3 == 0)
            o += L',';
        o += d[i];
    }
    return neg ? L"-" + o : o;
}
std::wstring Format(const std::wstring& pattern, int n) // ("%d" replaced by n)
{
    const size_t at = pattern.find(L"%d");
    return at == std::wstring::npos ? pattern : pattern.substr(0, at) + std::to_wstring(n) + pattern.substr(at + 2);
}
// a binding's word: the pad's button, else the key's name; empty: none or unknown
std::wstring KeyOf(const Binding& b)
{
    if (b.glyph.Has())
        return GlyphWord(b.glyph.v);
    if (b.key.Has())
        return Upper(b.key.v);
    return std::wstring();
}
bool Bound(const Binding& b) { return b.glyph.Has() || b.key.Has(); }
Hash& Bind(Hash& h, const Binding& b) { return h.Fact(b.glyph).Fact(b.key).Fact(b.hold); }
const Fact<int>& SupplyOf(const Supplies& s, int i) { return i == 0 ? s.nano : i == 1 ? s.batt : i == 2 ? s.cm : s.mines; }
// a short notice the notice shows (the radiation stays in the Neural Net panel's state rows, design.md section 8: not a
// short notice too)
bool NoteShown(const EdgesLook& k, const ShortNote& s)
{
    return s.kind.Has() && s.kind.v >= 0 && s.kind.v < kAlerts && !IsWarning(s.kind.v) && s.kind.v != kAlertRadiation &&
           !k.alert[s.kind.v].word.empty();
}
// the Neural Net's spoken line now (edges.nn.said): its light (in and out as the spoken line at the top, h2_comm.h TalkIn and
// TalkOut, 1 while live; in sixteenths: the kept block's key), its family by its severity - the
// warnings' own: a danger the alarm red, a warning the used-up amber, info the panel's - and whether its row has the beat's outline (a
// warning or a danger for the call seconds, as a new state row). The outline has the words' light, and once they fade nothing beats: it
// goes out with them from the light its beat had then (`held`, in sixteenths). A bench file's line with no clock stands live, no outline
struct SaidNow
{
    float a = 0;
    int fam = kFamFrame;
    bool framed = false;
    float held = -1; // (-1: it beats)
};
SaidNow SaidOf(const Model& m, const LifeNow& life, const EdgesLook& k)
{
    const NnSaid& s = m.edges.nn.said;
    SaidNow o;
    if (!s.text.Has() || s.text.v.empty())
        return o;
    const int sev = s.severity.Has() ? std::clamp(s.severity.v, 0, 2) : 0;
    o.fam = sev == 2 ? kFamAlarm : sev == 1 ? kFamAmber : kFamFrame;
    if (!s.age.Has() || !s.live.Has())
        return o.a = 1, o;
    const float age = std::max(0.0f, s.age.v), in = TalkIn(age, life);
    o.a = Quant(age < s.live.v ? in : std::min(in, TalkOut(age - s.live.v, life)));
    o.framed = sev > 0 && o.a > 0 && std::min(age, s.live.v) < k.callS;
    if (o.framed && age >= s.live.v)
        o.held = Quant(BeatLight(m, life, &k, age - s.live.v));
    return o;
}

} // namespace
namespace edgekit
{
Cap CapAt(Painter& p, int role, float px)
{
    RoleAs vo(p, role);
    Cap c;
    if (!p.InkRows(L"H", px, c.top, c.foot))
        c.top = 0, c.foot = p.Px(px);
    return c;
}
float Say(Env& v, int role, float x, float rowTop, float rowH, const std::wstring& s, float px, const char* anchor, float tier, int tone)
{
    if (s.empty())
        return 0;
    RoleAs vo(v.p, role);
    if (!v.draw)
        return v.p.Width(s, px);
    const Cap cap = CapAt(v.p, role, px);
    const float y = rowTop + rowH / 2 - (cap.top + cap.foot) / 2;
    if (tone >= 10 && (tone - 10 == kFamAlarm || tone - 10 == kFamAmber))
    {
        float w = 0;
        Inked(v, tone - 10, [&](Painter& q, int f) {
            RoleAs vq(q, role);
            w = q.Word(x, y, s, px, anchor, tier, 10 + f);
        });
        return w;
    }
    return tone == kToneTitle ? v.p.Title(x, y, s, px, anchor, tier) : v.p.Word(x, y, s, px, anchor, tier, tone);
}
void FrameBox(Env& v, int form, float x0, float y0, float x1, float y1, int fam)
{
    if (!v.draw || form == kEdgeBare)
        return;
    if (fam == kFamAlarm)
        Inked(v, kFamAlarm, [&](Painter& q, int) { q.HousePanel(x0, y0, x1, y1); });
    else
        v.p.HousePanel(x0, y0, x1, y1);
}
float Chip(Env& v, const Binding& b, float x, float y)
{
    ButtonFace f;
    if (ChipFace(v.in.buttons, b, v.m.input.family, f)) // (a pad button always its face: OW 2573)
        return v.p.Face(x, y, f, v.draw);
    const std::wstring w = KeyOf(b);
    if (w.empty())
        return 0;
    VoiceAs vo(v.p, kBody);
    if (!v.draw)
        return v.p.KeyW(w);
    return v.p.Chip(x, y, w, kFamKeyGrey);
}
// words that end at `x` in a colour of their own (0xRRGGBB, as a name has it: read, never half way to white), 0 the look's
float SayOwn(Env& v, int role, float x, float rowTop, float rowH, const std::wstring& s, float px, float tier, int rgb)
{
    if (!rgb || !v.draw || s.empty())
        return Say(v, role, x, rowTop, rowH, s, px, "ra", tier, 0);
    RoleAs vo(v.p, role);
    const Cap cap = CapAt(v.p, role, px);
    return v.p.WordIn(OwnFloor(static_cast<uint32_t>(rgb)), false, x, rowTop + rowH / 2 - (cap.top + cap.foot) / 2, s, px, "ra", tier);
}
float Tablet(Env& v, int role, float x, float rowTop, float rowH, const std::wstring& s, float px, int fam, bool right, float lit, int rgb)
{
    if (s.empty())
        return 0;
    const float over = Painter::kStatusOver * v.u;
    float w = 0;
    {
        RoleAs vo(v.p, role);
        w = v.p.Width(s, px);
    }
    if (!v.draw)
        return w + 2 * over;
    const float xa = right ? x - over - w : x + over;
    const Cap cap = CapAt(v.p, role, px);
    const float y = rowTop + rowH / 2 - (cap.top + cap.foot) / 2, g = v.p.StatusGap() + v.p.StatusLine() / 2;
    const float yt = roundf(y) + cap.top - g, yb = roundf(y) + cap.foot + g;
    Inked(v, fam, [&](Painter& q, int f) {
        for (float yy : {yt, yb})
            q.Line({{xa - over, yy}, {xa + w + over, yy}}, 1.5f, f, q.Quiet(lit), q.QuietGlow(0.4f), q.QuietGlow(0.4f)); // (lit: its lines' strength, 1 but on a notice's plate)
    });
    SayOwn(v, role, xa + w, rowTop, rowH, s, px, 1.0f, rgb);
    return w + 2 * over;
}
} // namespace edgekit
namespace
{
// a lit bar (an emitter: the frameless panel's, the bare notice's end)
void Emitter(Env& v, float x0, float y0, float x1, float y1, int fam)
{
    if (!v.draw || !v.c || !(x1 > x0) || !(y1 > y0))
        return;
    Inked(v, fam, [&](Painter& q, int f) { q.Cell({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, f, true, v.c->e.kept.v[kLCells]); });
}
// a mod's alert's own picture's id (0 not read yet or no picture in its file: the base look's triangle)
int ModArt(const Env& v, const ModWarning& w)
{
    int id = 0;
    IconPicture(v.in, w.icon, id);
    return id;
}
// a warning's mark in `fam` (h2_gauge.h AlertMark: the install's picture, else the base look's triangle), or (`trefoil`, no
// picture) the radiation sign's three blades
void Picture_(Env& v, int id, float cx, float cy, float s, int fam, bool trefoil, const ModWarning* mod = nullptr)
{
    if (!v.draw || !(s > 0))
        return;
    Inked(v, fam, [&](Painter& q, int f) {
        if (trefoil && v.c && !PictureOf(v.in, id))
        {
            const float r = s / 2;
            for (int i = 0; i < 3; ++i)
            {
                const float a = -1.5708f + i * 2.0944f, d = 0.5236f; // (blades 60 deg wide, the first up)
                std::vector<P> b = {{cx + 0.28f * r * cosf(a - d), cy + 0.28f * r * sinf(a - d)}, {cx + r * cosf(a - d), cy + r * sinf(a - d)},
                                    {cx + r * cosf(a), cy + r * sinf(a)}, {cx + r * cosf(a + d), cy + r * sinf(a + d)},
                                    {cx + 0.28f * r * cosf(a + d), cy + 0.28f * r * sinf(a + d)}};
                q.Cell(b, f, true, v.c->e.kept.v[kLCells]);
            }
            q.Cell(q.CutBox(cx - 0.14f * r, cy - 0.14f * r, cx + 0.14f * r, cy + 0.14f * r, 0.05f * r / v.u), f, true, v.c->e.kept.v[kLCells]);
            return;
        }
        AlertMark(q, v.in, id, cx, cy, s, f, mod && mod->tint.Has() ? &mod->tint.v : nullptr); // (a mod's: the colour the game's draw adds)
    });
}
// the bare block's base line under it (as wide as its longest row) and the emitter bar at its end
void BaseLine(Env& v, float x0, float x1, float y, bool right)
{
    if (!v.draw || v.k.baseLine <= 0)
        return;
    const float u = v.u;
    v.p.Line({{x0, y}, {x1, y}}, v.k.baseLine, kFamFrame, 0.8f, 0.3f, 0.4f);
    const float bw = std::min(v.k.barW * u, x1 - x0);
    if (right)
        Emitter(v, x1 - bw, y - v.k.barH * u / 2, x1, y + v.k.barH * u / 2, kFamFrame);
    else
        Emitter(v, x0, y - v.k.barH * u / 2, x0 + bw, y + v.k.barH * u / 2, kFamFrame);
}
// a hull's bar of the arch's cells (h2_kinds.h Meter: the fill a range of the kept block, its partial cell a slot), in the picture
// of the ship it shows (`arch`: h2_barlook.h; `whose`: in the report; `bar`: Meter's)
void Bar(Env& v, int id, float x0, float y, float x1, float h, int n, int fam, const Fact<float>& value, const char* path, const Fact<uint32_t>& arch, const std::string& whose, uint64_t bar)
{
    if (!v.c || n <= 0)
        return;
    const std::vector<std::vector<P>> cells = v.draw ? BarCells(x0, y, x1, h, n, std::max(1.0f, 2 * v.u), 0) : std::vector<std::vector<P>>();
    CellPattern pat;
    const bool worn = v.c->chrome && !cells.empty() && value.Has() && BarPattern(*v.c, 1, arch, cells[0], whose, pat);
    PatternAs as(v.p, worn ? &pat : nullptr);
    Meter(*v.c, id, cells, false, fam, value, path, bar);
}

// ---- the Neural Net panel (OW 1232 18a-18c; contenders.md 1.3): the header (the key chip, the title, the news dot); then by
// context, as today's nav block (hud2_parts.cpp DrawNav): the objective with its diamond and the protected ship's name and hull,
// the place, the maneuver in an outline chip, the dock / lane answer, the contextual line, the radiation sign and words
// with LAG at the row's end. Every word whole, on as many lines as it needs (Wrap), in the height the column leaves the panel
// (Env::high, NnMost). Short of it: the goal and the state rows first, then all that the Neural Net says, then the rest in their
// order - a row with no line left is not drawn (the report names it), a word with fewer lines than it needs ends in "..."
float BodyNN(Env& v, float x0, float y0, float x1)
{
    const Model& m = v.m;
    const NeuralNet& n = m.edges.nn;
    const EdgesLook& k = v.k;
    Painter& p = v.p;
    const float u = v.u, pitch = v.el.pitch * u, px = v.el.text * u, tpx = v.el.title * u;
    float y = y0;
    const bool frameless = v.el.form == kEdgeBare;
    if (v.st && v.draw)
        v.st->radiationRow = v.st->tractorRow = false, v.st->modRows = 0;
    // the header
    {
        const float chipH = v.p.SignH(), hh = std::max(pitch, chipH + 2 * Painter::kChipLight * u);
        float x = x0;
        if (frameless && k.emitter > 0)
            y += k.emitter * u + 4 * u;
        // (the mouse's player has every window's own button under the title, so no one chip for them all)
        const bool chip = !NnWindowsShown(m);
        const float cw = chip ? Chip(v, n.key, x, y + (hh - chipH) / 2) : 0;
        if (chip && !Bound(n.key) && v.c && v.draw && n.key.glyph.IsUnknown())
            v.c->Unknown("edges.nn.key");
        x += cw > 0 ? cw + 8 * u : 0;
        x += Say(v, kRolePanelTitle, x, y, hh, k.nnTitle, px, "la", 0.75f, kToneTitle); // (Dark Mode: Painter::Title)
        if (k.newsDot && n.news.Has() && n.news.v)
        {
            const float d = k.dot * u, cx = x + 6 * u + d / 2, cy = y + hh / 2;
            if (v.draw && v.c)
                p.Cell(p.CutBox(cx - d / 2, cy - d / 2, cx + d / 2, cy + d / 2, 1.5f), kFamGroup, true, v.c->e.kept.v[kLCells]);
            x += 6 * u + d;
        }
        if (const wchar_t* const sit = TitleWord(m)) // (at the line's right end, in the outlines' colour; no room: the title)
            if (x + 12 * u + [&] { return RoleAs(p, kRoleStatus), p.Width(sit, px); }() <= x1)
                Say(v, kRoleStatus, x1, y, hh, sit, px, "ra", 1, 10 + kFamFrame);
        if (frameless && k.emitter > 0) // (the emitter bar over the header, as wide as it)
            Emitter(v, x0, y - k.emitter * u - 4 * u, x, y - 4 * u, kFamFrame);
        v.need = std::max(v.need, x - x0);
        y += hh;
    }
    const float room = x1 - x0;
    y += BodyNnWindows(v, x0, y, x1); // (always right under the title, whatever the rows below say)
    // the warnings at each gauge (h2_gauge.h; design.md sections 6 and 8): the lasting states with no gauge of their own -
    // the radiation, then each mod's declared warning - as the panel's last rows (below)
    const GaugeNow g = GaugeNowOf(m, &k);
    struct State
    {
        std::wstring word;
        bool sign, fresh; // (sign: a picture before its words, the radiation's or the mod's own)
        const ModWarning* mod = nullptr;
    };
    std::vector<State> states;
    if (g.held[kGaugeRadiation])
    {
        const AlertLook& a = k.alert[kAlertRadiation];
        states.push_back({a.out.empty() ? a.word : a.word + L" \x00B7 " + a.out, true, g.fresh[kGaugeRadiation]});
    }
    for (const ModWarning& w : m.edges.mods)
        if (w.name.Has() && w.since.Has())
            states.push_back({Upper(w.name.v), w.icon.Has(), w.since.v < k.callS, &w});
    const bool lag = n.lag.Has() && n.lag.v;
    if (states.empty() && lag)
        states.push_back({std::wstring(), false, false});
    const int stateRows = std::min(3, static_cast<int>(states.size()));
    const SaidNow said = SaidOf(m, v.life, k);
    // (the lines of `step` px the panel's height leaves from here, `kept` px of it for rows under them)
    auto left = [&](float step, float kept) { return std::max(0, static_cast<int>(std::min(999.0f, floorf((y0 + v.high - y - kept) / step + 0.02f)))); };
    // (what the rows over them leave the lower ones, whole: a state row's every line, the spoken line's every line; the goal alone
    // takes the spoken line's but its first)
    const int shown = static_cast<int>(states.size()) > 3 ? 2 : static_cast<int>(states.size());
    Env dry{v.m, v.in, v.k, v.el, v.p, u, v.rows, false, nullptr, v.st, v.life};
    const float lagW = lag ? Say(dry, kRoleListRow, 0, 0, pitch, k.lagWord, 16 * u, "ra", 0, 0) : 0, signW = k.sign * u + 8 * u;
    auto stateIn = [&](int i) { // (state row i's words' room)
        return std::max(1.0f, room - (i == 0 && lagW > 0 ? lagW + 12 * u : 0) - (states[static_cast<size_t>(i)].sign ? signW : 0) - 2 * Painter::kStatusOver * u);
    };
    auto statesFrom = [&](int i) { // (the state rows' height from row i on)
        float h = i <= shown && stateRows > shown ? pitch : 0;
        for (; i < shown; ++i)
            h += pitch * static_cast<float>(std::max<size_t>(1, Wrap(p, kRoleListRow, states[static_cast<size_t>(i)].word, px, stateIn(i), stateIn(i)).size()));
        return h;
    };
    const float saidBar = 3 * u, saidX = saidBar + 8 * u;
    const float keptStates = statesFrom(0), keptLeast = keptStates + (said.a > 0 ? pitch : 0);
    const float keptSaid = said.a > 0 ? keptStates + pitch * static_cast<float>(std::max<size_t>(1, Wrap(p, kRoleListRow, n.said.text.v, px, room - saidX, room - saidX).size())) : keptStates;
    auto noRoom = [&](const char* what) { // (a row with no line left: said in the report)
        if (v.draw && v.c)
            v.c->e.drew.push_back(std::string("no line left for ") + what);
    };
    // THE MISSION'S TIME NEVER DROPS (19 Dec), and its home is one for a goal's words, whatever else is said:
    // at the end of the goal's last line; else on the place's line or, with no room there, a line of its
    // own, kept for it before the goal's and the spoken line's further lines (`own`). Judged by its widest figures, so a running
    // clock never moves it; in the goal's rows it costs no height. `info`: the line it comes first in
    const std::wstring time = n.time.Has() ? n.time.v : std::wstring(), rest = n.info.Has() ? n.info.v : std::wstring(),
                       place = n.place.Has() ? n.place.v : n.where.Has() ? n.where.v : std::wstring();
    const bool timed = !time.empty();
    std::wstring info = timed && !rest.empty() ? time + L" \x00B7 " + rest : time + rest;
    float own = timed ? pitch : 0;
    auto infoW = [&](std::wstring s) { // (its width at its widest figures)
        for (wchar_t& c : s)
            c = c >= L'0' && c <= L'9' ? L'8' : c;
        RoleAs vo(p, kRoleListRow);
        return p.Width(s, px);
    };
    // the objective: a diamond, its words, the protected ship's name and hull under it
    enum : uint64_t { kGoal = 1, kPlace, kSpoken, kManeuver, kEvent, kInfo, kMoreStates, kLag, kEta, kTurret, kFlies }; // (its rows' names: RowFrom)
    if (n.objective.Has())
    {
        RowFrom(v, kGoal, y);
        // (announcing a new one: the row obj_big x its size; h2_edges_goal.cpp)
        const bool fresh = v.st && v.st->announce > 0;
        const float big = fresh ? k.objBig : 1, d = k.diamond * big * u, tx = x0 + (d > 0 ? d + 8 * u : 0), opx = tpx * big, op = pitch * big;
        const std::wstring& goal = n.objective.v;
        // THE SHIP TO PROTECT (ProtectShown): whose hull it is, then its bar at the row's end, in the hull's colour, as a
        // row's in the list; a name past its room goes on under itself
        // (its cells 10 u wide: at 800x600 no narrower one has room for the hull's own picture)
        const float cells = k.protectCells * 10 * u, beside = timed ? kSpacing.inset * u + infoW(time) : 0;
        const bool guards = k.protectCells > 0 && ProtectShown(m);
        const std::wstring hull = L" \x00B7 HULL";
        auto wide = [&](const std::wstring& s) {
            RoleAs vo(p, kRoleListRow);
            return p.Width(s, px);
        };
        std::vector<std::wstring> whose;
        if (guards)
        {
            const float at = std::max(1.0f, x1 - tx - cells - 8 * u);
            whose = Wrap(p, kRoleListRow, n.protectName.v, px, at, at);
            if (!whose.empty() && p.Base().Of(wide(whose.back() + hull)) <= p.Base().Of(at + 4 * u)) // (4 u clear of the bar; no room for the word: the bar's colour says it, as in the list)
                whose.back() += hull;
        }
        // (its row as low as the bar's: the panel no higher for the name, so the HUD's share of the screen stands)
        const float row = (k.protectH + 8) * u, under = whose.empty() ? 0 : row + pitch * static_cast<float>(whose.size() - 1);
        auto fits = [&](float w) { return p.Base().Of(tx - x0 + w + beside) <= p.Base().Of(room); };
        bool byGoal = false;
        if (timed)
        {
            const std::vector<std::wstring> whole = Wrap(p, kRoleCardName, goal, opx, x1 - tx, x1 - tx); // (of its words alone, not of the lines left now)
            RoleAs vo(p, kRoleCardName);
            byGoal = !whole.empty() && fits(p.Width(whole.back(), opx));
        }
        if (byGoal)
            own = 0, info = rest;
        const std::vector<std::wstring> lines =
            Wrap(p, kRoleCardName, goal, opx, x1 - tx, x1 - tx, std::max(1, left(op, keptLeast + under + own)), byGoal ? beside : 0);
        {
            RoleAs vo(p, kRoleCardName);
            v.need = std::max(v.need, tx - x0 + p.Width(goal, opx) + (byGoal ? beside : 0));
        }
        if (v.st && v.draw)
            v.st->goalX = x0, v.st->goalY = y + op / 2;
        if (d > 0 && v.draw && v.c)
            GoalDiamond(v, p, v.c->e.kept, x0, y + op / 2, d, fresh && v.st->announce == 1);
        for (const std::wstring& l : lines)
            Say(v, kRoleCardName, tx, y, op, l, opx, "la", 1.0f, 0), y += op;
        if (byGoal)
            Say(v, kRoleListRow, x1, y - op, op, time, px, "ra", 0.86f, 0);
        if (under > 0)
        {
            Bar(v, 1, x1 - cells, y + (row - k.protectH * u) / 2, x1, k.protectH * u, k.protectCells, kFamHull, n.protect, "edges.nn.protect", n.protectArch, "the protected ship", kLowProtected);
            for (size_t i = 0; i < whose.size(); ++i) // (1 base px up: the row is lower than a line's pitch, so its tails stay clear of the next line)
                Say(v, kRoleListRow, tx, y + (row - pitch) / 2 - p.Base().s + static_cast<float>(i) * pitch,pitch, whose[i], px, "la", 0.86f, 0);
            v.need = std::max(v.need, tx - x0 + wide(n.protectName.v + hull) + 8 * u + cells);
            y += under;
        }
    }
    auto line = [&](uint64_t id, const std::wstring& s, float tier, int tone, float kept) { // (its lines as drawn; none: not drawn)
        std::vector<std::wstring> lines;
        const int most = left(pitch, kept);
        if (s.empty() || most < 1)
        {
            if (!s.empty())
                noRoom(id == kPlace ? "the place" : id == kEvent ? "the answer" : "the info");
            return lines;
        }
        RowFrom(v, id, y);
        {
            RoleAs vo(p, kRoleListRow);
            v.need = std::max(v.need, p.Width(s, px));
        }
        lines = Wrap(p, kRoleListRow, s, px, room, room, most);
        for (const std::wstring& l : lines)
            Say(v, kRoleListRow, x0, y, pitch, l, px, "la", tier, tone), y += pitch;
        return lines;
    };
    // (the info - a mission's time, the tractor beam - stands at the right end of the place's line: the two are the panel's
    // least width, one rule at every HUD size (the maintainer, OW 2114-2117: "Small is small, Normal is Normal, Large is
    // Large"), over the row's width too (Env::whole), so neither a short objective nor a size sends it to a row of its own (a
    // place on more lines does). Its figures measured as their widest: a running clock never moves it from one to the other)
    const float placeY = y;
    bool infoHere = false;
    if (!info.empty() && !place.empty())
    {
        float w = 0;
        {
            RoleAs vo(p, kRoleListRow);
            w = p.Width(place, px);
        }
        if (p.Base().Of(w) <= p.Base().Of(room))
        {
            const float both = w + kSpacing.inset * u + infoW(info);
            v.whole = std::max(v.whole, both); // (never cut, over its row's width too: Env::whole - Small's row is narrower than its words)
            infoHere = p.Base().Of(both) <= p.Base().Of(room); // (in base px: h2_onebase.h)
        }
    }
    // (the time with it: before the spoken line's further lines; on a line of its own, that line kept under the place)
    infoHere = !line(kPlace, place, 0.86f, 0, own > 0 && infoHere ? keptLeast : keptSaid + own).empty() && infoHere;
    if (infoHere)
        Say(v, kRoleListRow, x1, placeY, pitch, info, px, "ra", 0.86f, 0), own = 0;
    // the Neural Net's spoken line (the maintainer, 12 Dec 18:27: "In the Neural Net panel": under the place name, one at a
    // time - a new one replaces it, core\ui\talk.h PostNn): its words, a lit bar before them, both in its severity's family
    // (SaidOf); a warning's or a danger's row beats for the call seconds as a new state row. One row at least (as the clock's
    // foot row: the subtitles do not draw it, so it shows here or nowhere)
    std::vector<EdgeState::Card> saidCards;
    if (said.a > 0)
    {
        const float bar = saidBar, tx = x0 + saidX;
        // (at the width the panel's other words give it, never wider: a line said moves nothing beside the panel - widened, it
        // folded the maneuver row at the top centre into two rows at 1920x1080, nnpanel\after 12 Dec)
        const std::vector<std::wstring> lines = Wrap(p, kRoleListRow, n.said.text.v, px, x1 - tx, x1 - tx, std::max(1, left(pitch, keptStates + own)));
        const float top = y;
        RowFrom(v, kSpoken, y);
        const int tone = said.fam == kFamFrame ? 0 : 10 + said.fam;
        float right = tx;
        for (const std::wstring& l : lines)
            right = std::max(right, tx + Say(v, kRoleListRow, tx, y, pitch, l, px, "la", said.a, tone)), y += pitch;
        Inked(v, said.fam, [&](Painter& q, int f) { q.Line({{x0 + bar / 2, top + 4 * u}, {x0 + bar / 2, y - 4 * u}}, bar / u, f, said.a, 0.4f, 0.4f); });
        if (said.framed && v.st && v.draw)
            saidCards.push_back({x0 - 4 * u, top + 1 * u, std::min(x1, right) + 4 * u, y - 1 * u, said.fam == kFamAmber, said.a, said.held});
    }
    // an outline chip round its words, what belongs to it at the end of that row, as the mission's time stands at the end of the place's;
    // with no room there, on a line of its own under it. Judged by its widest figures too
    auto chipRow = [&](uint64_t id, const std::wstring& s, const Fact<std::wstring>& tail, uint64_t tailId, const char* what) {
        const int most = left(pitch, keptStates + own);
        if (most < 1)
            return noRoom(what);
        RowFrom(v, id, y);
        float w = 0;
        {
            RoleAs vo(p, kRoleListRow);
            w = p.Width(s, px);
        }
        v.need = std::max(v.need, w + 16 * u);
        // (`s` fits `ww` by its own width: the line it is then, no 16 u taken off and put on again)
        const float ww = std::min(w + 16 * u, room), in = std::max(1.0f, w + 16 * u <= room ? w + p.Base().s : ww - 16 * u);
        const std::vector<std::wstring> lines = Wrap(p, kRoleListRow, s, px, in, in, most);
        const float both = tail.Has() ? w + 16 * u + kSpacing.inset * u + infoW(tail.v) : 0;
        const bool here = tail.Has() && lines.size() == 1 && p.Base().Of(both) <= p.Base().Of(room);
        if (here)
            v.whole = std::max(v.whole, both), Say(v, kRoleListRow, x1, y, pitch, tail.v, px, "ra", 1.0f, 0);
        if (k.stateForm != 1 && v.draw) // (one outline round them all)
        {
            p.Ring(p.CutBox(x0, y + 2 * u, x0 + ww, y + pitch * static_cast<float>(lines.size()) - 2 * u, 4), 1.2f, kFamFrame, 0.9f);
            for (const Painter* q = &p; q; q = q->up_)
                ++q->outlines;
        }
        for (const std::wstring& l : lines)
        {
            if (k.stateForm == 1) // (a tablet: the word between two lit lines)
                Tablet(v, kRoleListRow, x0 + 8 * u, y, pitch, l, px, kFamFrame, false);
            else
                Say(v, kRoleListRow, x0 + 8 * u, y, pitch, l, px, "la", 1.0f, 0);
            y += pitch;
        }
        if (tail.Has() && !here)
            line(tailId, tail.v, 1.0f, 0, keptStates + own);
    };
    // turret view and who flies meanwhile (OW 1971); the maneuver and its time left (OW 461, 1010, 1143)
    if (n.view.Has())
        chipRow(kTurret, n.view.v, n.flies, kFlies, "the turret view");
    if (n.maneuver.Has())
        chipRow(kManeuver, n.dest.Has() ? n.maneuver.v + L" \x00B7 " + n.dest.v : n.maneuver.v, n.eta, kEta, "the maneuver");
    if (n.event.Has())
        line(kEvent, n.event.v, 1.0f, 0, keptStates + own);
    if (!info.empty())
    {
        std::wstring drew = infoHere ? info : std::wstring();
        if (!infoHere)
            for (const std::wstring& l : line(kInfo, info, 0.86f, 0, keptStates))
                drew += (drew.empty() ? L"" : L" ") + l;
        // (the tractor beam's words end there, with the time before them where it stands in this line)
        const int to = n.infoTractor.Has() && n.infoTractor.v > 0 ? n.infoTractor.v + static_cast<int>(info.size() - rest.size()) : 0;
        if (to > 0 && v.st && v.draw)
            v.st->tractorRow = drew.size() >= static_cast<size_t>(to) && !drew.compare(0, static_cast<size_t>(to), info, 0, static_cast<size_t>(to)); // (a row cut before its end says it not)
    }
    // the state rows: each a word between two lit lines in the alarm red, beating for its call seconds; past three, the last
    // row counts the rest; LAG at the first row's end
    if (v.st && v.draw)
        v.st->cards = saidCards;
    for (int i = 0; i <= shown; ++i)
    {
        if (i == shown && static_cast<int>(states.size()) <= 3)
            break;
        const std::wstring& word = i < shown ? states[static_cast<size_t>(i)].word : k.moreWord;
        RowFrom(v, i == shown ? kMoreStates : word.empty() ? kLag : Hash().S(word).h, y);
        float x = x0;
        size_t lines = 1;
        if (i == 0 && lag)
            Say(v, kRoleListRow, x1, y, pitch, k.lagWord, 16 * u, "ra", 0.86f, 0);
        if (i == shown) // (the rest counted)
            v.need = std::max(v.need, Say(v, kRoleListRow, x, y, pitch, Format(k.moreWord, static_cast<int>(states.size()) - shown), px, "la", 0.75f, 0));
        else if (!states[static_cast<size_t>(i)].word.empty())
        {
            const State& s = states[static_cast<size_t>(i)];
            if (v.st && v.draw)
                v.st->radiationRow |= s.sign && !s.mod, v.st->modRows += s.mod != nullptr;
            if (s.sign)
            {
                const float sg = k.sign * u;
                Picture_(v, s.mod ? ModArt(v, *s.mod) : k.alert[kAlertRadiation].art, x + sg / 2, y + pitch / 2, sg, kFamAlarm, !s.mod, s.mod);
                x += signW;
            }
            // (its lines under each other from its own x, the rows still to come kept whole)
            const float in = stateIn(i);
            const std::vector<std::wstring> words = Wrap(p, kRoleListRow, s.word, px, in, in, std::max(1, left(pitch, statesFrom(i + 1))));
            float tw = 0;
            lines = std::max<size_t>(1, words.size());
            for (size_t j = 0; j < words.size(); ++j)
                tw = std::max(tw, Tablet(v, kRoleListRow, x, y + pitch * static_cast<float>(j), pitch, words[j], px, kFamAlarm, false));
            {
                RoleAs vo(p, kRoleListRow);
                v.need = std::max(v.need, x - x0 + p.Width(s.word, px) + 2 * Painter::kStatusOver * u + (i == 0 && lagW > 0 ? lagW + 12 * u : 0));
            }
            if (s.fresh && v.st && v.draw) // (its beat: the row's outline on the shared clock, PaintEdges)
                v.st->cards.push_back({x0 - 4 * u, y + 1 * u, std::min(x1, x + tw) + 4 * u, y + pitch * static_cast<float>(lines) - 1 * u});
        }
        y += pitch * static_cast<float>(lines);
    }
    return y - y0;
}
// the panel whole: its rows, then its foot row (the speedrun clock, h2_edges_goal.cpp), its height kept for it first
float BodyNNWhole(Env& v, float x0, float y0, float x1)
{
    Env foot{v.m, v.in, v.k, v.el, v.p, v.u, v.rows, false, nullptr, v.st, v.life};
    const float all = v.high;
    v.high = all - BodyClock(foot, x0, y0, x1);
    const float h = BodyNN(v, x0, y0, x1);
    v.high = all;
    return h + BodyClock(v, x0, y0 + h, x1);
}

// ---- the warnings at each gauge (h2_gauge.h; design.md sections 4-5, 7): the answer's box on the D-pad cluster, one row a
// new warning that has an answer, in the fixed order missile, hull, shield, then a mod's with a button; each row the
// warning's picture (a mod's: its name), the real button, the count and the answer's word; its supply out: amber, the
// used-up words. Open for the call seconds only, then it closes into the item counts (GaugeArm). Giving way (fewer rows
// than its row's): the words dropped, never a row
struct GaugeRow
{
    int alert = -1;           // its alert's look (EdgeAlert); -1 a mod's
    const ModWarning* mod = nullptr;
    Binding key;              // the button that answers it
    const Fact<int>* count = nullptr;
    bool out = false;         // its supply used up or not fitted, or no button
};
std::vector<GaugeRow> GaugeRows(const Model& m, const EdgesLook& k)
{
    std::vector<GaugeRow> rows;
    const GaugeNow g = GaugeNowOf(m, &k);
    for (int gk : {kGaugeMissile, kGaugeHull, kGaugeShield})
    {
        if (!g.fresh[gk])
            continue;
        GaugeRow r;
        r.alert = gk == kGaugeMissile ? kAlertMissile : gk == kGaugeHull ? kAlertHull : kAlertShield;
        const AlertLook& a = k.alert[r.alert];
        // the button: the game's card for it carries the one it offers (hud2_data.cpp AlertPrompt); else the supply's own
        const Warning* card = nullptr;
        for (const Warning& w : m.edges.warnings)
            if (w.kind.Has() && w.kind.v == r.alert)
            {
                card = &w;
                break;
            }
        const int s = GaugeSupplyOf(gk);
        if (card && Bound(card->answer))
            r.key = card->answer;
        else if (s >= 0 && Bound(m.input.slots[s]))
            r.key = m.input.slots[s];
        r.count = a.supply >= 0 && a.supply < 4 ? &SupplyOf(m.supplies, a.supply) : nullptr;
        r.out = !Bound(r.key) || (card && card->out.Has() && card->out.v) || (r.count && (!r.count->Has() || r.count->v <= 0));
        rows.push_back(r);
    }
    for (const ModWarning& w : m.edges.mods)
        if (w.name.Has() && w.since.Has() && w.since.v < k.callS && Bound(w.answer))
        {
            GaugeRow r;
            r.mod = &w, r.key = w.answer;
            rows.push_back(r);
        }
    return rows;
}
// (a row of the answer's box: clear round the button in it)
float WarnRowH(const EdgesLook& k, const Painter& p, float u) { return std::max(k.thinH * u, p.SignH() + 4 * p.GroupU()); }
float BodyWarnings(Env& v, float x0, float y0, float x1)
{
    const Model& m = v.m;
    const EdgesLook& k = v.k;
    const float u = v.u, g = v.p.GroupU(), pad = v.el.pad * u, h = WarnRowH(k, v.p, u), s = k.thinPic * u, px = v.el.text * u;
    const std::vector<GaugeRow> rows = GaugeRows(m, k);
    if (rows.empty())
        return 0;
    const bool compact = v.st && v.rows < v.st->maxRows; // (giving way: the words dropped)
    Env dry = v;
    dry.draw = false;
    const float boxH = 2 * pad + h * static_cast<float>(rows.size());
    FrameBox(v, kEdgePanel, x0, y0, x1, y0 + boxH, kFamAlarm);
    if (v.st && v.draw)
        v.st->cards.clear(), v.st->cards.push_back({x0, y0, x1, y0 + boxH});
    float y = y0 + pad;
    for (const GaugeRow& r : rows)
    {
        const AlertLook* a = r.alert >= 0 ? &k.alert[r.alert] : nullptr;
        const int fam = r.out ? kFamAmber : kFamAlarm;
        float xl = x0 + pad;
        if (a)
            Picture_(v, a->art, xl + s / 2, y + h / 2, s, fam, false);
        else if (r.mod->icon.Has())
            Picture_(v, ModArt(v, *r.mod), xl + s / 2, y + h / 2, s, fam, false, r.mod);
        xl += s + 8 * u;
        const std::wstring name = r.mod ? Upper(r.mod->name.v) : std::wstring(); // (a mod's own: its picture is not one the player knows)
        float nameW = 0;
        if (!compact && !name.empty())
            nameW = Say(v, kRoleStatus, xl, y, h, name, px, "la", 1.0f, 10 + kFamAlarm) + 12 * u;
        // the answer from the right: used up its words (compact: the count, 0), else the answer's word, the count, the chip
        const float right = x1 - pad;
        float xa = right;
        const std::wstring cnt = r.count && r.count->Has() ? L"\x00D7" + std::to_wstring(r.count->v) : std::wstring();
        if (r.out)
        {
            const std::wstring said = compact || !a || a->out.empty() ? (r.count ? L"\x00D7" + std::to_wstring(r.count->Has() ? std::max(0, r.count->v) : 0) : std::wstring())
                                                                       : a->out;
            xa -= Say(v, kRoleListRow, xa, y, h, said, px, "ra", 1.0f, 10 + kFamAmber);
        }
        else
        {
            if (!compact && a && !a->answer.empty())
                xa -= Say(v, kRoleListRow, xa, y, h, a->answer, v.p.LabelPx(), "ra", 0.86f, 0) + 8 * g;
            if (!cnt.empty())
                xa -= Say(v, kRoleListRow, xa, y, h, cnt, v.p.LabelPx(), "ra", 0.86f, 0) + 4 * g; // (beside its button: the group's label)
            const float cw = Chip(dry, r.key, 0, 0);
            Chip(v, r.key, xa - cw, y + (h - v.p.SignH()) / 2);
            xa -= cw;
        }
        v.need = std::max(v.need, 2 * pad + s + 8 * u + nameW + (right - xa));
        y += h;
    }
    return boxH;
}

// ---- the own ship's tag (OW 1232 21b, map A: top right, in calm; hidden while ENEMIES NEARBY shows, unit 11's): the name
// over the class, or one row "NAME - CLASS"; set from the right
float BodyShip(Env& v, float x0, float y0, float x1)
{
    const OwnTag& s = v.m.edges.ship;
    Painter& p = v.p;
    const float u = v.u, room = x1 - x0, pitch = v.el.pitch * u;
    float h = 0;
    auto words = [&](int role, const std::wstring& w, float px, float step, float tier) { // (on as many lines as they need)
        {
            RoleAs vo(p, role);
            v.need = std::max(v.need, p.Width(w, px));
        }
        for (const std::wstring& l : Wrap(p, role, w, px, room, room))
            Say(v, role, x1, y0 + h, step, l, px, "ra", tier, 0), h += step;
    };
    if (v.k.shipOneRow)
        words(kRoleListRow, s.cls.Has() ? s.name.v + L" \x00B7 " + Upper(s.cls.v) : s.name.v, v.el.text * u, pitch, 1.0f);
    else
    {
        words(kRoleCardName, s.name.v, v.el.title * u, pitch, 1.0f);
        if (s.cls.Has())
            words(kRoleCardClass, Upper(s.cls.v), 16 * u, 22 * u, 0.75f);
    }
    if (v.el.form == kEdgeBare)
        BaseLine(v, x1 - std::min(room, v.need), x1, y0 + h + 2 * u, true), h += 4 * u;
    return h;
}

// ---- the notice (OW 1232 20a "Keep, payouts and loot"; 19c the short notices with it; contenders.md 1.5): "CREDITS +n",
// a row an item ("name xN", "- FULL" at the limit), "+n MORE", then each short notice (its first word on a tablet, the rest
// and the game's own words after it); every row set from the right; bare: a base line under the block
float BodyNotice(Env& v, float x0, float y0, float x1)
{
    const Model& m = v.m;
    const Notice& n = m.edges.notice;
    const EdgesLook& k = v.k;
    Painter& p = v.p;
    const float u = v.u, px = v.el.text * u, pitch = v.el.pitch * u, room = x1 - x0;
    float y = y0;
    int row = 0;
    enum : uint64_t { kGain = 1, kMore }; // (its rows' names: RowFrom; an item's and a short notice's their own)
    // EACH NOTICE ON ITS OWN PLATE (the maintainer, 18 Dec 22:47, OW 2213: "Each notice gets its own plate, so that we can have
    // the granularity of context and severity for each"): the panels' plate as wide as its words, the element's pad round
    // them, a row's pitch high less the panels' gap between two outlines; in its family - a gain and its loot the frame's, a
    // short notice its kind's (edges.tsv alert: ICE for a failure or a hold full, ALARM for a danger)
    // (its words the panels' inset in from the plate's outline every side: PanelGaps; the plate's outline in its family - the
    // frame's look with that family's colours, as the alarm's look is: Inked)
    const float in = PanelGaps(p, u).inset, gap = PanelGaps(p, u).between;
    // (WORDS THAT READ ON THEIR PLATE, the maintainer 18 Dec, OW 2214: a one-row plate is lower than the raster's light falls
    // from its top and foot (Painter::Raster, 3 x 12 u each): they met over its whole body, under the words - the frame's
    // plates measured 3.1:1 at Large 1920x1080. So a plate's raster is lit kPlateLight (Painter::bodyLight), its outline, its
    // colours and its severity every panel's: the words at least 4.5:1 on each family)
    // (A CALM PLATE, the maintainer 19 Dec, OW 2233 "The glow effect on those plates is kind of overkill": the light its
    // edges send past the outline - the emitter's band and its flare past the corners, the hot corners - kPlateEdge of a
    // panel's, Painter::edgeLight; the outline itself, its family's colours and the words unchanged)
    // (THE WORDS THE BRIGHTEST THING ON IT, the maintainer 19 Dec, OW 2234 "Make sure the text inside isn't overshadowed by
    // the glow": the outline's own band, glows and fringe kPlateRim
    // of a panel's (Painter::rimLight), and a gain's and its loot's frame plates drawn as every other family's are - their
    // own painter in their family's colours (through the element's own painter their top edge stayed white at rimLight 0.25:
    // the light map's light for a fresh hit, up to 3 x, on top of it).
    // Measured (diag notelight.py): the outline at most 0.76 of the words' light, was 1.31-1.46)
    // (a plate wearing the light map keeps kWornBody of that body's light: the map lays a hit's flash on it again, up to 3 x;
    // its outline's light is evened in the map itself, ElementDef::even: at kPlateRim a calm one all but went out)
    // (A LITTLE OF THE PANELS' SHINE, the maintainer 19 Dec, OW 2274 "The notices should also have at least a LITTLE bit of a
    // panel's outline shine. Not a lot, but some of it at least", OW 2295 "One notch more": the outline at 0.39 of a panel's,
    // and 0.45 of what a panel's edges send past it - the emitter along its top, its flare, the hot corners - by the
    // panels' own painter, so it goes with the situation and a hit as theirs does)
    // (a notice's words past the row on more lines under themselves, its plate as much taller: `under`; so its count and its
    // "FULL", said last, always stand)
    constexpr float kPlateLight = 0.25f, kPlateEdge = 0.45f, kWornBody = 0.4f;
    const float kPlateRim = p.LookOf().edge > 0 ? 1.0f : 0.39f; // (Dark Mode: its thin line as every panel's)
    const float step = LineStep(p, kRoleListRow, px);
    auto under = [&](const std::vector<std::wstring>& lines) { return step * static_cast<float>(std::max<size_t>(1, lines.size()) - 1); };
    auto widest = [&](const std::vector<std::wstring>& lines) {
        RoleAs vo(p, kRoleListRow);
        float w = 0;
        for (const std::wstring& l : lines)
            w = std::max(w, p.Width(l, px));
        return w;
    };
    auto words = [&](const std::vector<std::wstring>& lines, float tier, float right) { // (set from the right, from this row down; the widest's width)
        float w = 0;
        for (size_t i = 0; i < lines.size(); ++i)
            w = std::max(w, Say(v, kRoleListRow, right, y + step * static_cast<float>(i), pitch - gap, lines[i], px, "ra", tier, 0));
        return w;
    };
    auto plate = [&](float w, float more, int fam) {
        if (!v.draw)
            return;
        const float foot = y + pitch - gap + more;
        if (fam == kFamAlarm || fam == kFamAmber || !v.c)
            return Inked(v, fam, [&](Painter& q, int) {
                const float was = q.bodyLight, wasEdge = q.edgeLight, wasRim = q.rimLight;
                q.bodyLight = kPlateLight, q.edgeLight = kPlateEdge, q.rimLight = kPlateRim;
                q.HousePanel(x1 - w - in, y, x1 + in, foot);
                q.bodyLight = was, q.edgeLight = wasEdge, q.rimLight = wasRim;
            });
        Look tinted = p.LookOf();
        tinted.fam[kFamFrame][0] = tinted.fam[fam][0], tinted.fam[kFamFrame][1] = tinted.fam[fam][1];
        Painter q = p.With(v.c->e.kept, tinted);
        q.bodyLight = kPlateLight, q.edgeLight = kPlateEdge, q.rimLight = kPlateRim;
        // (a frame plate wears its element's sheet of the light map as the panels' outlines do - painted white, the situation's
        // colour, its waves and a hit's flash from the map, h2_light.h. Painter::With makes a painter with no sheet: through
        // it alone the plate had the fight's crimson but stayed so while a hit turned every panel orange. Another family's
        // plate keeps its own colours)
        if (fam == kFamFrame)
            q.sheet = p.sheet, q.sheetKind = p.sheetKind, q.bodyLight *= kWornBody;
        q.Into({v.c->e.x0, v.c->e.y0, v.c->e.x1, v.c->e.y1});
        q.HousePanel(x1 - w - in, y, x1 + in, foot);
        if (!q.ok)
            p.ok = false, p.why = q.why;
    };
    auto say = [&](uint64_t id, const std::wstring& s, float tier) {
        RowFrom(v, id, y);
        const std::vector<std::wstring> lines = Wrap(p, kRoleListRow, s, px, room, room);
        v.need = std::max(v.need, widest(lines)); // (as wide as its widest line: at that width it breaks alike)
        plate(widest(lines), under(lines), kFamFrame);
        words(lines, tier, x1);
        y += pitch + under(lines), ++row;
    };
    // (the short notices keep their rows: the loot lines give way first, then "+n MORE" says what is cut)
    int noteRows = 0;
    for (const ShortNote& s : m.edges.notes)
        noteRows += NoteShown(k, s) ? 1 : 0;
    const int lootRows = std::max(0, v.rows - noteRows);
    if (n.gain.Has() && n.gain.v > 0 && row < lootRows)
        say(kGain, k.creditsWord + L" +" + Thousands(n.gain.v), 1.0f);
    int lines = 0, past = 0;
    int lootNames = 0;
    for (const Loot& l : n.loot)
        lootNames += l.name.Has() ? 1 : 0;
    for (size_t i = 0; i < n.loot.size(); ++i)
    {
        const Loot& l = n.loot[i];
        if (!l.name.Has())
            continue;
        // (a row kept for "+n MORE" when lines are left out)
        const int room = lootRows - (lootNames - lines > lootRows - row ? 1 : 0);
        if (row >= room || lines >= k.lootMax)
        {
            ++past;
            continue;
        }
        std::wstring s = l.name.v;
        if (l.count.Has())
            s += L" \x00D7" + std::to_wstring(l.count.v);
        if (l.full.Has() && l.full.v)
            s += L" \x00B7 " + k.fullWord;
        say(Hash().S(l.name.v).h, s, 0.86f), ++lines;
    }
    const int more = past + (n.more.Has() ? n.more.v : 0);
    if (more > 0 && row < lootRows)
        say(kMore, Format(k.moreWord, more), 0.75f);
    for (const ShortNote& s : m.edges.notes)
    {
        if (!NoteShown(k, s) || row >= v.rows)
            continue;
        const AlertLook& a = k.alert[s.kind.v];
        RowFrom(v, s.kind.v < kAlertInvite ? Hash().I(s.kind.v).h : Hash().I(s.kind.v).Fact(s.detail).h, y); // (a row for each who asks)
        // its first word on a tablet, the rest after it, then the game's words (or the look's); the button that opens its window at the row's end
        const size_t sp = a.word.find(L' ');
        const std::wstring first = a.word.substr(0, sp), rest = sp == std::wstring::npos ? std::wstring() : a.word.substr(sp + 1);
        const std::wstring more2 = s.detail.Has() ? s.detail.v : a.out;
        const std::wstring tail = rest + (more2.empty() ? L"" : (rest.empty() ? L"" : L" \x00B7 ") + more2);
        float tw = 0;
        {
            RoleAs vo(p, kRoleListRow);
            tw = tail.empty() ? 0 : p.Width(tail, px);
        }
        Env dry = v;
        dry.draw = false;
        const float fw = Tablet(dry, kRoleStatus, 0, 0, pitch, first, px, a.fam, false);
        const float chip = Chip(dry, s.key, 0, 0), kw = chip > 0 ? chip + 8 * u : 0;
        int art = 0; // (its picture before its words, once it is read; its room from the start)
        const Picture* const pic = s.icon.Has() ? IconPicture(v.in, s.icon, art) : nullptr;
        const float ps = s.icon.Has() ? 0.8f * (pitch - gap) : 0, pw = ps > 0 ? ps + 14 * u : 0; // (clear of the plate's lines and of its cut corner)
        const float tailRoom = std::max(1.0f, room - fw - 6 * u - kw - pw);
        const std::vector<std::wstring> tails = Wrap(p, kRoleListRow, tail, px, tailRoom, tailRoom);
        v.need = std::max(v.need, fw + (tw > 0 ? 6 * u + widest(tails) : 0) + kw + pw);
        plate(fw + (tw > 0 ? 6 * u + widest(tails) : 0) + kw + pw, under(tails), a.fam);
        float xr = x1 - kw;
        if (chip > 0)
            Chip(v, s.key, x1 - chip, y + (pitch - gap - v.p.SignH()) / 2);
        if (tw > 0 && (s.wordRgb || s.detailRgb)) // (its words and the game's, each in its own colour, from the right)
        {
            const size_t word = rest.size();
            size_t at = 0;
            float wide = 0;
            for (size_t i = 0; i < tails.size(); ++i)
            {
                const std::wstring& l = tails[i];
                if (const size_t found = tail.find(l, at); found != std::wstring::npos)
                    at = found;
                const size_t cut = std::min(l.size(), word > at ? word - at : 0);
                const float top = y + step * static_cast<float>(i), end = SayOwn(v, kRoleListRow, xr, top, pitch - gap, l.substr(cut), px, 0.86f, s.detailRgb);
                wide = std::max(wide, end + SayOwn(v, kRoleListRow, xr - end, top, pitch - gap, l.substr(0, cut), px, 0.86f, s.wordRgb)), at += l.size();
            }
            xr -= wide + 6 * u;
        }
        else if (tw > 0)
            xr -= words(tails, 0.86f, xr) + 6 * u;
        const float lead = Tablet(v, kRoleStatus, xr, y, pitch - gap, first, px, a.fam, true, kPlateRim, s.wordRgb); // (its lines as the plate's outline: under the words)
        if (pic)
            Picture_(v, art, xr - lead - 4 * u - ps / 2, y + (pitch - gap) / 2, ps, a.fam, false);
        y += pitch + under(tails), ++row;
    }
    return y - y0;
}

// ENEMIES NEARBY says this prompt's press at the top right (OW 1232 23b: "Keep, top right", the prompt steps aside while it shows)
bool SaidNearby(const EdgeState& st, const Pad& pad, const Prompt& q)
{
    return st.pressSaid && q.word.Has() && q.word.v == pad.nearestWord.v &&
           (q.key.glyph.Has() ? pad.nearest.glyph.Has() && q.key.glyph.v == pad.nearest.glyph.v
                              : q.key.key.Has() && pad.nearest.key.Has() && q.key.key.v == pad.nearest.key.v);
}
// a prompt as the thing that stands (ElementOut::shows): its button on this device, in the cockpit or out of it, whatever its
// words say now ("TRACTOR ... 412 m" counts down; the press is the one the player sees there)
uint64_t PromptKey(const Model& m, const Prompt& q)
{
    Hash h;
    return h.I(m.given.view == kViewCockpit).Fact(m.input.family).Fact(q.key.glyph).Fact(q.key.key).Fact(q.key.hold).h;
}
// ---- the prompts (OW 1232 22a: by context, each button in its real shape; their places: h2_elements.cpp's row; the pad
// prompt bar folded in, card 7; contenders.md 1.5): rows growing upward, the first at the foot; a row: HOLD before the
// button when it is held (the one hold mark HUD-wide, OW 9 Dec 05:06 / 05:33 "HOLD [RB]": unit 11's own, h2_lb.h LbHoldW /
// LbHoldMark), the chip, the label. Centred in their row (OW 1435): (a) the chips flush left, chip and words on the row's
// middle line; (b) the chips also centred on one axis, the labels from one x. `shows`: what stands, told to the frame (its measure's)
float BodyPrompts(Env& v, float x0, float y0, std::vector<uint64_t>* shows = nullptr)
{
    const Model& m = v.m;
    const EdgesLook& k = v.k;
    const float u = v.u, px = v.p.LabelPx(), g = v.p.GroupU(), pitch = v.el.pitch * u, chipH = v.p.SignH();
    const float rh = std::max(pitch, chipH + 2 * Painter::kChipLight * u);
    Env dry = v;
    dry.draw = false;
    int idx[kPromptsMost], n = 0;
    float keyW = 0, wordW = 0, holdW = 0;
    for (size_t i = 0; i < m.edges.prompts.size() && n < std::min({k.promptMax, v.rows, kPromptsMost}); ++i)
    {
        const Prompt& q = m.edges.prompts[i];
        const float cw = Chip(dry, q.key, 0, 0);
        if (cw <= 0 || !q.word.Has() || !PromptIn(v.st->el, q.lane) || SaidNearby(*v.st, m.pad, q)) // (its lane's element only)
            continue;
        idx[n++] = static_cast<int>(i);
        keyW = std::max(keyW, cw);
        if (q.key.hold.Has() && q.key.hold.v) // (the HOLD column before the buttons: the word and its gap, unit 11's)
            holdW = std::max(holdW, LbHoldW(v.p));
        if (shows)
            shows->push_back(PromptKey(m, q));
    }
    if (n == 0)
        return 0;
    // A LABEL PAST ITS ROOM ON MORE LINES: in a room (EdgeState::roomW) a label wider than what the row leaves it goes on under
    // itself at the same size (Wrap), its row a line (the text's size) taller for each. Out of a room nothing folds: the place
    // is as wide as its words
    const float room = v.st->roomW > 0 ? std::max(1.0f, v.st->roomW - holdW - keyW - 8 * g) : 1e9f, step = px;
    std::vector<std::wstring> ls[kPromptsMost];
    // (a label's lines from its row's middle line down, its row `at` high: its widest)
    auto label = [&](Env& e, int i, float x, float at) {
        float w = 0;
        for (const std::wstring& s : ls[i])
            w = std::max(w, Say(e, kRoleListRow, x, at, rh, s, px, "la", 1.0f, 0)), at += step;
        return w;
    };
    float rowH[kPromptsMost], all = 0;
    for (int i = 0; i < n; ++i)
    {
        ls[i] = Wrap(v.p, kRoleListRow, m.edges.prompts[static_cast<size_t>(idx[i])].word.v, px, room, room);
        rowH[i] = rh + step * static_cast<float>(std::max<size_t>(1, ls[i].size()) - 1), all += rowH[i];
    }
    const float kx = x0 + holdW; // (the buttons' column)
    for (int i = 0; i < n; ++i)
    {
        const Prompt& q = m.edges.prompts[static_cast<size_t>(idx[i])];
        wordW = std::max(wordW, label(dry, i, 0, 0) + (k.centre ? 0 : Chip(dry, q.key, 0, 0) - keyW));
    }
    float y = y0 + all; // (rows growing upward, the first at the foot)
    for (int i = 0; i < n; ++i)
    {
        const Prompt& q = m.edges.prompts[static_cast<size_t>(idx[i])];
        y -= rowH[i];
        const float cw = Chip(dry, q.key, 0, 0);
        RowFrom(v, PromptKey(m, q), y);
        const float cx = k.centre ? kx + (keyW - cw) / 2 : kx, cy = y + (rowH[i] - chipH) / 2; // (the button on the row's middle)
        Chip(v, q.key, cx, cy);
        if (q.key.hold.Has() && q.key.hold.v && v.draw) // ("HOLD [RB]": the word right against its button, in the room before it)
            LbHoldMark(v.p, cx, cy, cw, chipH, cx - x0);
        const float lx = (k.centre ? kx + keyW : cx + cw) + 8 * g;
        v.need = std::max(v.need, lx - x0 + label(v, i, lx, y));
    }
    v.need = std::max(v.need, holdW + keyW + 8 * g + wordW);
    return all;
}

// ---- who is talking (core\ui\talk.h; lane_scratch\hudlang\sidechat.md): the side chat (S1 bare lines, S2 lines on a rail,
// S3 a framed panel) and the line spoken to the player at the top with its head (D1 between two lit lines, D2 framed); the
// speaker named by the look's NameForm (N1 / N2 / N3). Writing never takes the situation's colour; the rail, the ticks, the
// lit lines and the head's outline do (the frame family). Every value of the look a proposal [P].
const Contact* ContactOf(const Model& m, const ChatLine& l)
{
    if (!l.id.Has() || !l.id.v)
        return nullptr;
    for (const Contact& c : m.contacts)
        if (c.id.Has() && c.id.v == l.id.v)
            return &c;
    return nullptr;
}
// its standing (an Attitude): its row's on the contact list (the list's attitude), else the line's own (talk::Rel: 0
// neutral, 1 friendly, 2 hostile); none: unknown (the player, another player, a bench line with no standing)
Fact<int> StandingOf(const Model& m, const ChatLine& l)
{
    if (const Contact* c = ContactOf(m, l))
        if (c->attitude.Has())
            return c->attitude;
    Fact<int> a;
    if (l.rel.Has() && l.rel.v >= 0 && l.rel.v <= 2)
        a.Set(l.rel.v == 2 ? kHostile : l.rel.v == 1 ? kFriendly : kNeutral);
    else
        a.SetNone();
    return a;
}
// its short name [P]: a ship on the contact list the surname of its row's name (its last word; a number after it kept:
// "Alpha 1"), anyone else its name as the game gives it (a station, a planet, a story character)
std::wstring ShortName(const Model& m, const ChatLine& l)
{
    const Contact* c = ContactOf(m, l);
    std::wstring n = c && c->name.Has() && !c->name.v.empty() ? c->name.v : l.who.Has() ? l.who.v : std::wstring();
    while (!n.empty() && n.back() == L' ')
        n.pop_back();
    if (!c)
        return n;
    size_t sp = n.rfind(L' ');
    if (sp == std::wstring::npos)
        return n;
    bool digits = sp + 1 < n.size();
    for (size_t i = sp + 1; i < n.size(); ++i)
        digits = digits && n[i] >= L'0' && n[i] <= L'9';
    if (digits && sp > 0)
    {
        const size_t sp2 = n.rfind(L' ', sp - 1);
        return sp2 == std::wstring::npos ? n : n.substr(sp2 + 1);
    }
    return n.substr(sp + 1);
}
} // namespace
namespace edgekit
{
ChatTime TimeOf(const ChatLine& l) { return l.age.Has() && l.live.Has() ? ChatTime{true, std::max(0.0f, l.age.v), l.live.v} : ChatTime(); }
// the spoken line's light at the top: its fade-in (0.125 s, built: display.cpp), 1 while its voice and tail run, its fade after it
// (h2_comm.h TalkOut). A line with no clock (a bench file's) is live
float SpokenLight(const LifeNow& life, const ChatLine& l)
{
    const ChatTime t = TimeOf(l);
    return !t.clocked ? 1.0f : t.Over() < 0 ? TalkIn(t.age, life) : TalkOut(t.Over(), life);
}
// a side chat's line's: its fade-in, 1 while it is live, then heard, at `heard` (the look's heardA: its words, heardNameA: its name),
// and `go` of that once all has been quiet (h2_chat.h ChatGo); `past`: its history's light, over that
float ChatLight(const LifeNow& life, const ChatLine& l, float heard, float go, float past)
{
    const ChatTime t = TimeOf(l);
    return !t.clocked ? 1.0f : std::max(t.Over() < 0 ? 1.0f : heard * go, past) * TalkIn(t.age, life);
}
float Quant(float a) { return roundf(std::min(1.0f, std::max(0.0f, a)) * 16) / 16; }
std::vector<std::wstring> Wrap(Painter& p, int role, const std::wstring& s, float px, float first, float room, int lines, float end)
{
    return WordLines(p, {role}, s, px, first, room, lines, end);
}
// writing in a colour of its own: its letters at the light `a`, their dark outline at `edge` - whole while the line stands,
// going with it (a fading line leaves none behind); dimmed with a heard line's letters it fell under the wash-out guard's
// alpha test (Wash::ref), and the line over a bright scene had neither outline nor guard (1.8 : 1 measured): a painter
// of a copy of the look whose white is `rgb` (kLookWhite: the look's own), into the kept block; its width
float SayIn(Env& v, float x, float rowTop, float rowH, const std::wstring& s, float px, uint32_t rgb, float a, float edge, const char* anchor)
{
    if (s.empty())
        return 0;
    if (!v.draw || !v.c)
    {
        RoleAs vo(v.p, kRoleListRow);
        return v.p.Width(s, px);
    }
    Look look = v.p.LookOf();
    if (rgb != kLookWhite)
        look.white = rgb;
    look.stroke *= edge;
    Painter q = v.p.With(v.c->e.kept, look);
    q.Into({v.c->e.x0, v.c->e.y0, v.c->e.x1, v.c->e.y1});
    RoleAs vq(q, kRoleListRow);
    const Cap cap = CapAt(q, kRoleListRow, px);
    if (anchor[0] == 'm') // (its ink on that middle: the painter's one rule for it)
        x += q.FaceWordX(s, px, 0);
    const float w = q.Word(x, rowTop + rowH / 2 - (cap.top + cap.foot) / 2, s, px, anchor, a, 0);
    if (!q.ok)
        v.p.ok = false, v.p.why = q.why;
    return w;
}
// his 9 Dec answer (N2): the one name colour rule (h2_model.h NameRgb: its standing's colour), but a character with an
// identifying colour of its own keeps it ("their identifying colors are kept, though they still get the same holoHUD
// treatment other names get"; the subtitles' speaker table's main and side tiers and Trent: ChatLine::own); the player white
Named NameOf(const Model& m, const ChatLine& l, bool full)
{
    Named n;
    n.name = full ? (l.who.Has() ? l.who.v : std::wstring()) : ShortName(m, l);
    if (full && l.faction.Has() && !l.faction.v.empty() && l.faction.v != n.name)
        n.name += L" \x00B7 " + l.faction.v;
    n.name = Upper(n.name);
    uint32_t rgb = 0;
    bool ownToo = false; // (the shown names' table: Model::characters)
    if (l.own.Has() && l.own.v && l.rgb.Has())
        n.rgb = l.rgb.v & 0xFFFFFFu;
    else if (l.rel.Has() && l.rel.v == 3)
        return n;
    else if (NameRgb(m, StandingOf(m, l), l.who, rgb, ownToo))
        n.rgb = rgb;
    return n;
}
} // namespace edgekit
namespace
{
// one message laid out at a width: its name (on rows of its own when wider than a third of the lane), its words' rows
struct Msg
{
    size_t i = 0;
    Named n;
    float nameW = 0;
    std::vector<std::wstring> who; // the name's own rows (none: it stands before the first words)
    std::vector<std::wstring> rows;
    float a = 0, nameA = 0, edge = 0; // (its words' light, its name's, their dark outline's: ChatLight)
    bool fresh = false; // entered in the last half second (S2: its tick flashes white once)
    int leaf = 0;       // which of its pages `rows` is
};
// (`most`: the rows the lane has now - a message is cut to them, its name beside its words when only one row is left, so
// the newest always shows: at 800x600 with no list the give-way left fewer rows than any whole message, and the lane drew
// nothing, 9 Dec launch frame)
Msg LayMsg(Env& v, const ChatLine& l, size_t i, float width, int most)
{
    const float u = v.u, namePx = v.k.nameText * u, px = v.el.text * v.u;
    Msg g;
    g.i = i, g.n = NameOf(v.m, l, false);
    g.fresh = l.age.Has() && l.age.v < 0.5f && v.life.moves && v.life.fx > 0; // (none with the flashes off: LifeNow::fx)
    {
        RoleAs vo(v.p, kRoleListRow);
        g.nameW = g.n.name.empty() ? 0 : v.p.Width(g.n.name, namePx);
    }
    const float lead = g.nameW > 0 ? g.nameW + 6 * u : 0;
    if (lead > width / 3 && most >= 2)
        g.who = Wrap(v.p, kRoleListRow, g.n.name, namePx, width, width, most - 1);
    const std::wstring text = l.text.Has() ? l.text.v : std::wstring();
    const int room = std::max(1, most - static_cast<int>(g.who.size()));
    const bool turns = l.cls.Has() && l.cls.v != 2 && l.age.Has() && l.live.Has() && l.live.v > 0;
    g.rows = Wrap(v.p, kRoleListRow, text, px, !g.who.empty() ? width : std::max(1.0f, width - lead), width, turns ? 64 : room);
    // (a line spoken to the player, or typed, is never cut: longer than its rows it turns pages while it is said, each for its share of them, the last
    // one standing after it. Chatter is cut, as ever: its log has it whole)
    if (const int n = static_cast<int>(g.rows.size()); n > room)
    {
        const int at = std::min(n - 1, static_cast<int>(std::max(0.0f, l.age.v) / l.live.v * static_cast<float>(n)));
        g.leaf = at / room;
        g.rows = {g.rows.begin() + g.leaf * room, g.rows.begin() + std::min(n, (g.leaf + 1) * room)};
    }
    return g;
}
int RowsOf(const Msg& g) { return static_cast<int>(g.rows.size() + g.who.size()); }
float BodyTalk(Env& v, float x0, float y0, float x1)
{
    const Model& m = v.m;
    const EdgesLook& k = v.k;
    const float u = v.u, pitch = v.el.pitch * u, namePx = k.nameText * u, px = v.el.text * u;
    const std::vector<ChatLine>& lines = m.edges.chat;
    const float past = v.st ? v.st->chatPast : 0.0f;
    const bool nowOnly = m.situation.combat.Has() && m.situation.combat.v && !k.fightHeard; // (in a fight only what is said now)
    auto isPast = [](const ChatLine& l) { return l.past.Has() && l.past.v; };
    std::vector<size_t> said; // (the lines there are - a bench file's may come with no words yet -; the history's own with it alone)
    for (size_t i = 0; i < lines.size(); ++i)
        if (lines[i].text.Has() && !lines[i].text.v.empty() && (past > 0 || !(isPast(lines[i]) || (nowOnly && TimeOf(lines[i]).Over() >= 0))))
            said.push_back(i);
    const size_t n = said.size();
    auto time = [&](size_t j) { return isPast(lines[said[j]]) ? ChatTime{true, 1e30f, 0} : TimeOf(lines[said[j]]); }; // (the history's own: no part of the chat's quiet)
    // which stand (h2_chat.h): the last ones the rows hold of those said since it last fell quiet; with its history, of all
    const float go = ChatGo(ChatQuiet(n, time), k.quietS);
    const size_t run = ChatRun(n, time, k.quietS);
    const size_t from = past > 0 ? 0 : run;
    const int most = std::max(0, std::min(k.chatLines, v.rows));
    if (v.st)
        v.st->said.assign(lines.size(), 0), v.st->leaf.assign(lines.size(), 0), v.st->chatFirst = 0;
    if (from >= n || !(std::max(go, past) > 0) || most < 1)
        return 0;
    const float tx0 = x0 + k.railGap * u, width = std::max(1.0f, x1 - tx0);
    std::vector<Msg> laid(n); // (each laid out when asked for: from the newest up to the first with no room)
    std::vector<bool> done(n, false);
    auto msg = [&](size_t j) -> Msg& {
        if (!done[j])
            laid[j] = LayMsg(v, lines[said[j]], said[j], width, most), done[j] = true;
        return laid[j];
    };
    auto rowsOf = [&](size_t j) { return RowsOf(msg(j)); };
    const size_t first = ChatFirst(from, n, most, rowsOf);
    // (what the new ones pushed out: over the top edge, going there with the rest and cut at it - h2_grow.cpp ByOf)
    std::vector<float> leaves(first, 0.0f);
    size_t start = first;
    while (v.life.moves && start > from && (leaves[start - 1] = ChatLeaves(start - 1, from, n, most, rowsOf, time)) > 0)
        --start;
    float y = y0;
    const float railTop = y;
    float railA = 0;
    for (size_t j = start; j < first; ++j)
        y -= static_cast<float>(rowsOf(j)) * pitch;
    for (size_t j = start; j < n; ++j)
    {
        Msg& g = msg(j);
        const ChatLine& l = lines[g.i];
        const float share = j < first ? leaves[j] : 1.0f, still = j < run || isPast(l) || (nowOnly && TimeOf(l).Over() >= 0) ? 0 : go; // (what was said before the last quiet, or at the top: its history alone)
        g.a = Quant(ChatLight(v.life, l, k.heardA, still, past) * share), g.nameA = Quant(ChatLight(v.life, l, k.heardNameA, still, past) * share), g.edge = Quant(ChatLight(v.life, l, 1, still, past) * share);
        if (v.st)
            v.st->said[g.i] = g.a, v.st->leaf[g.i] = g.leaf;
        RowFrom(v, Hash().Fact(l.who).Fact(l.text).h, y);
        if (j >= first)
            railA = std::max(railA, g.a);
        // the rail's tick where it starts (white once when new: a white-hot line)
        if (v.draw)
        {
            const float ty = y + pitch / 2;
            const std::vector<P> tick = {{x0, ty}, {x0 + k.railTick * u, ty}};
            const float hot = g.fresh ? v.life.fx : 0.0f; // (below Full the two crossfaded at the flashes' share, LifeNow::fx)
            if (hot >= 1)
                v.p.InkLine(tick, k.railW, g.a);
            else
            {
                v.p.Line(tick, k.railW, kFamFrame, 0.9f * g.a * (1 - hot), 0.3f, 0.4f);
                if (hot > 0)
                    v.p.InkLine(tick, k.railW, g.a * hot);
            }
        }
        float xa = tx0;
        for (const std::wstring& w : g.who)
            SayIn(v, tx0, y, pitch, w, namePx, g.n.rgb, g.nameA, k.nameEdge * g.edge), y += pitch;
        if (g.nameW > 0 && g.who.empty())
            xa += SayIn(v, xa, y, pitch, g.n.name, namePx, g.n.rgb, g.nameA, k.nameEdge * g.edge) + 6 * u;
        for (size_t r = 0; r < g.rows.size(); ++r)
        {
            SayIn(v, r == 0 ? xa : tx0, y, pitch, g.rows[r], px, l.ink.Has() ? OwnFloor(l.ink.v) : kLookWhite, g.a, g.edge); // (a channel's colour, as light as it needs to be read)
            y += pitch;
        }
    }
    if (v.st)
        v.st->chatFirst = first;
    if (v.draw) // (the rail: as tall as the lines showing, at their light)
        v.p.Line({{x0, railTop + 2 * u}, {x0, y - 2 * u}}, k.railW, kFamFrame, 0.8f * railA, 0.3f, 0.4f);
    v.need = std::max(v.need, x1 - x0);
    return y - y0;
}
// an element that frames its own parts, or none (the warnings' answer box, the spoken line's words, the bare objective line, the typing
// box: the chat's drawer, never a panel)
bool OwnFrame(int el) { return el == kEdgeWarnings || el == kEdgeSpoken || el == kEdgeGoal || el == kEdgeHead || el == kEdgeTyping; }
// THE COLUMN UNDER THE NEURAL NET PANEL (the maintainer, 19 Dec, OW 2271: the side chat "right under the Neural Net panel ... then
// grow downwards", the typing box at its foot): the look's keep between its parts (px)
float ColumnKeep(const FrameIn& in, float H) { return in.layout->keep * H / 1080; }
// THE SIDE CHAT'S WIDTH and its typing box's (px): its row's, and no more than the room beside the clear centre on this screen (h2_elements.h
// CentreClear), the keep between - of the screen and the text's size alone, never of what is said or who else stands
float ChatWide(const Row& row, const FrameIn& in, float u, float W, float H)
{
    float side = 0;
    EdgeGap(*in.layout, Home::TopLeft, H, side);
    return std::max(1.0f, std::min(row.w * u, CentreClear(W, H, ColumnKeep(in, H)).x0 - side));
}
// THE SIDE CHAT'S HISTORY is asked for (h2_chat.h): the player types, or the free pointer (h2_sense.h FreePointer: the keyboard and
// mouse, the mouse not steering) is over the chat's place - its width under what it hangs from, as high as it stands now and
// its least lines at the least, so there is a place to point at while nothing is shown. Its light comes and goes by the frames' clock
void ChatAsked(const Model& m, const Row& row, const FrameIn& in, const EdgesLook& k, float u, float W, float H, const ElementOut& e, const LifeNow& life, EdgeState& st)
{
    float x = 0, y = 0;
    const float gap = row.home == Home::Under ? ColumnKeep(in, H) : 0, tall = std::max(st.chatTall, std::min(k.chatLeast, k.chatLines) * k.el[kEdgeChat].pitch * u);
    const bool over = row.home == Home::Under && FreePointer(m, x, y) && x >= e.underX && x <= e.underX + ChatWide(row, in, u, W, H) && y >= e.underY + gap && y <= e.underY + gap + tall;
    const bool asked = over || TypingOpen(m);
    const double dt = m.given.t - st.chatT;
    st.chatPast = st.chatT < 0 || dt < 0 || dt > 1 || !life.moves ? (asked ? 1.0f : 0.0f) : ChatPast(st.chatPast, asked, static_cast<float>(dt));
    st.chatT = m.given.t;
}
// the typing box's height at the chat's width (px; 0: the player is not typing). It hangs at the chat's foot, no room between
float TypingHigh(const Model& m, const FrameIn& in, const EdgesLook& k, Painter& p, float u, float wide, EdgeState& st, const LifeNow& life)
{
    if (!TypingOpen(m))
        return 0;
    Env v{m, in, k, k.el[kEdgeTyping], p, u, kTypedRows, false, nullptr, &st, life};
    return BodyTyping(v, 0, 0, wide);
}
// what the side chat needs under what it hangs from, whatever is said now (px): the keep, the look's chat_least lines and the
// typing box at their foot - Size::keeps, so the target picker over the list never takes it
float ChatKeeps(const Model& m, const char* on, const FrameIn& in, const EdgesLook& k, Painter& p, float u, float W, float H, EdgeState& st, const LifeNow& life)
{
    if (k.chatLines <= 0 || !k.el[kEdgeChat].show)
        return 0;
    for (const Row& r : in.layout->rows)
        if (r.home == Home::Under && r.parent && !strcmp(r.parent, on) && !strcmp(r.id, kEdgeIds[kEdgeChat]))
        {
            const float typing = TypingHigh(m, in, k, p, u, ChatWide(r, in, u, W, H), st, life), keep = ColumnKeep(in, H);
            return keep + std::min(k.chatLeast, k.chatLines) * k.el[kEdgeChat].pitch * u + typing + std::max(0.0f, keep - kExtentGap * u);
        }
    return 0;
}
} // namespace

// ---- the kind
Size MeasureEdges(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u, float, float W, float H, int rows)
{
    Size s;
    if (!in.edges)
    {
        s.none = "no edges look handed in (the shipped looks\\edges.tsv; bench --edges)", s.need = "edges";
        return s;
    }
    const EdgesLook& k = *in.edges;
    const int el = ElOf(row);
    if (el < 0)
    {
        s.none = "not an element of the edges kind";
        return s;
    }
    const EdgeElLook& L = k.el[el];
    if (!L.show)
    {
        s.none = "left out by the look";
        return s;
    }
    EdgeState& st = State(e);
    st.el = el, st.maxRows = row.maxRows, st.lookKey = e.edgesLookKey; // (the frame's stamp of `k`)
    st.alarm = GaugeAlarm(p), st.amber = GaugeAmber(p), st.look = &k, st.roomW = e.roomW, st.roomH = e.roomH, st.atEdge = e.atEdge, st.hangs = e.hangsW > 0;
    st.pressSaid = LbNearestPress(in, m);
    const Edges& x = m.edges;
    const LifeNow& life = *e.life;
    switch (el)
    {
    case kEdgeNN:
        st.announce = e.announce ? (GoalNow(m, life, k).fresh ? 1 : 2) : 0;
        break;
    case kEdgeGoal:
    {
        if (!(GoalNow(m, life, k).light > 0))
            return st.goalLeft = 0, s.none = "no new objective", s;
        // (one place: an objective the panel announced stays with it, the line ending sooner or not)
        const uint64_t goal = GoalShowing(m);
        if (st.goalLeft == goal)
            return s.none = "the Neural Net panel announces it", s;
        for (const ChatLine& l : x.spoken) // (where that panel cannot say it, the line stands under who speaks: h2_frame.cpp Place)
            if (GoalToPanel(m) && SpokenLight(life, l) > 0)
                return st.goalLeft = goal, s.none = "a line is spoken: the Neural Net panel announces it", s;
        break;
    }
    case kEdgeTyping:
        if (!TypingOpen(m))
            return s.none = "the player is not typing", s;
        break;
    case kEdgeLetters: // (another module's window: the room it stands on, no ink of this kind's)
        if (!TypingOpen(m) || !x.typing.x1.Has())
            return s.none = "no letter block on the screen", s;
        s.x = x.typing.x0.v * W, s.y = x.typing.y0.v * H, s.w = (x.typing.x1.v - x.typing.x0.v) * W, s.h = (x.typing.y1.v - x.typing.y0.v) * H;
        return s;
    case kEdgeWarnings:
        if (GaugeRows(m, k).empty())
            return s.none = "no new warning with an answer (each held one at its gauge)", s;
        break;
    case kEdgeShip:
        if (!x.ship.name.Has())
            return s.none = x.ship.name.IsUnknown() ? "edges.ship.name unknown" : "no ship name", s;
        if (!(m.situation.combat.Has() && !m.situation.combat.v) || m.target.id.Has())
            return s.none = "not calm (the tag shows in calm with no target, map A)", s;
        if (m.hostiles.Has() && m.hostiles.v > 0)
            return s.none = "ENEMIES NEARBY shows (unit 11's): the tag hides", s;
        break;
    case kEdgeNotice:
    {
        bool any = (x.notice.gain.Has() && x.notice.gain.v > 0) || (x.notice.more.Has() && x.notice.more.v > 0);
        for (const Loot& l : x.notice.loot)
            any = any || l.name.Has();
        for (const ShortNote& n : x.notes)
            any = any || NoteShown(k, n);
        if (!any)
            return s.none = "no notice", s;
        break;
    }
    case kEdgePrompts: // (LB held: its layer's hints stand, in the prompts' place too; the face buttons are the layer's then)
    case kEdgeMoves:
        if (m.pad.on.Has() && m.pad.on.v && m.pad.shown.Has() && m.pad.shown.v)
            return s.none = "LB held: the layer's hints stand", s;
        break;
    case kEdgeChat:
        if (k.chatLines <= 0)
            return s.none = "the room left empty (no chat lines in the look)", s;
        if (x.chat.empty())
            return st.chatPast = 0, s.none = "no chat lines (core\\ui\\talk.h)", s;
        ChatAsked(m, row, in, k, u, W, H, e, life, st);
        break;
    case kEdgeSpoken:
        if (!SpokenStands(x)) // (its layout kept until its drawer is back: whether the head stands in that, HeadInLine)
            return st.spoken = e.fade > 0 ? st.spoken : EdgeState::Spoken(), s.none = "no spoken line (core\\ui\\talk.h)", s;
        if (const ChatLine& l = x.spoken.front(); l.age.Has() && l.live.Has() && l.age.v >= l.live.v) // (what it shows goes with it: Fade, Grow)
            return s.none = "the line is over: its drawer goes back", s;
        break;
    case kEdgeHead:
        if (!m.comm.head.Has() || !m.comm.head.v || m.comm.gone.Has()) // (its window closed: it goes as it stood, h2_elements.h FadeRow)
            return s.none = "nobody with a head speaks", s;
        if (e.lineHead)
            return s.none = "its line is drawn: the head stands in that box", s;
        s.w = k.head.Side() * u, s.h = s.w + HeadRoom(k.head, u);
        st.headRows = HeadRows(k.head, m.comm, life, s.w, p.RowPeriod());
        st.headLight = 1;
        return s;
    case kEdgeTip:
        if (!x.tip.text.Has() || !x.tip.x.Has() || !x.tip.y.Has())
            return s.none = x.tip.text.IsUnknown() ? "edges.tip unknown (the game's hover help not read)" : "no tooltip", s;
        s.w = W, s.h = H; // (the whole screen: its box at the point it names, PaintEdges)
        return s;
    case kEdgeMan:
        if (!ManeuversShown(m))
            return st.heldW = 0, s.none = "a controller flies, or the game's maneuver bar is not read", s;
        break;
    default:
        break;
    }
    const float pad = (OwnFrame(el) ? 0 : L.pad) * u;
    const bool panel = L.form != kEdgeBare && !OwnFrame(el);
    const float rx = panel ? p.Reach(0) + p.Reach(2) : 0, ry = panel ? p.Reach(1) + p.Reach(3) : 0;
    float most = row.w * u; // (its width: layout.tsv's)
    if (row.cap > 0)        // (... in its box's cap, one at every HUD size: Row::cap)
        most = std::min(most, p.Base().Floor(row.cap * p.Base().s) - rx);
    const float least = (L.minW > 0 ? L.minW : 0) * u;
    // (at most the room its place leaves it; what hangs under the Neural Net panel keeps its own width - that panel's goes with its
    // words, and a chat as wide would break its lines anew at each)
    if (st.roomW > 0 && row.home != Home::Under)
        most = std::min(most, st.roomW);
    // THE MANEUVER ROW'S ROOM (the maintainer, 12 Dec 17:58: "it could've been one wide row"): the free span the panels beside
    // it leave now, so it is one line wherever that span holds one (BodyManeuvers: else as few lines as it takes, as even as
    // they come). While the pointer is on one of its buttons it neither grows wider nor moves (ElementOut::held: the buttons
    // stay under the pointer); it narrows or slides at once when a panel beside it widens, as every outline keeps clear. (Asked
    // again in the same frame it answers the same: the held width is the least of the two.) Held, it does not widen back when
    // the panel narrows again: more room only changes its lines (fewer, so every button after the first moves), which is the
    // very move the hold keeps from under the pointer; it widens the frame the pointer leaves its buttons. The hold lasts only
    // while it stands: not shown last frame, nothing is held. Until 12 Dec it kept the least span it had ever had: one target
    // card with its wire view (779 px at 1920 x 1080) made it two lines for the rest of the flight
    if (el == kEdgeMan)
    {
        e.held = m.edges.manHover.Has() && e.wasShown;
        if (e.held && st.heldW > 0)
            most = std::min(most, st.heldW);
        st.heldW = most;
    }
    const bool always = el == kEdgeNN || el == kEdgeMan;
    if (el == kEdgeNN)
        NnMost(m, in, p, u, H, 2 * pad + ry, st);
    if (always) // (it stands all the time: its words measured when what its paint is keyed by changes, not each frame)
    {
        Hash kept, words, live;
        KeysEdges(m, e, kept, words, live);
        const uint64_t key = TrimKey(kept.I(static_cast<int64_t>(live.h)).F(most).F(rx).F(ry).I(rows), p, u, in);
        if (st.sizeKey == key)
        {
            s = st.size;
            if (el == kEdgeNN && s.h > 0)
                s.keeps = ChatKeeps(m, row.id, in, k, p, u, W, H, st, life), s.drawer = LbBandW(p, in, m, "nn"), s.w += s.drawer;
            return s;
        }
        st.sizeKey = key;
    }
    Env v{m, in, k, L, p, u, std::max(1, rows), false, nullptr, &st, *e.life};
    if (el == kEdgeNN)
        v.high = st.most;
    // THE SIDE CHAT'S LINES: as many as its room holds - under the Neural Net panel down to the list's, the picker's or the letter
    // block's top, the typing box's room at its foot -, its row's at most, the look's chat_least at least: the list's hard cap
    // (layout.tsv) leaves them that at every size. Fewer lines: the oldest go (BodyTalk)
    if (row.home == Home::Under && (el == kEdgeChat || el == kEdgeTyping))
    {
        // (the typing box is the chat's own drawer: at its foot, no room between - under the Neural Net panel while no chat stands)
        s.gap = el == kEdgeTyping && row.parent && !strcmp(row.parent, kEdgeIds[kEdgeChat]) && !x.chat.empty() ? 0 : ColumnKeep(in, H);
        most = ChatWide(row, in, u, W, H);
    }
    if (row.home == Home::Under && el == kEdgeChat)
    {
        const float typing = TypingHigh(m, in, k, p, u, most, st, life);
        const float room = st.roomH - s.gap - 2 * pad - ry - typing;
        const int holds = static_cast<int>(floorf(room / (L.pitch * u) + 0.02f));
        v.rows = std::max(std::min(k.chatLeast, rows), std::min(rows, holds));
    }
    float h = 0, w = most;
    // (the side chat's width first - as wide as its row, the contact list's; giving way, its least, clear of the centre - so
    // its messages wrap at the width it takes; the typing box at its foot the same)
    const float chatW = rows < row.maxRows && least > 0 ? least : most;
    switch (el)
    {
    case kEdgeNN: h = BodyNNWhole(v, 0, 0, most - 2 * pad); break;
    case kEdgeWarnings: h = BodyWarnings(v, 0, 0, most); break;
    case kEdgeShip: h = BodyShip(v, 0, 0, most - 2 * pad); break;
    case kEdgeNotice: h = BodyNotice(v, 0, 0, most - 2 * pad); break;
    case kEdgePrompts:
    case kEdgeMoves: e.shows.clear(), h = BodyPrompts(v, 0, 0, &e.shows); break;
    case kEdgeChat: h = BodyTalk(v, 0, 0, chatW - 2 * pad), st.chatTall = h; break;
    case kEdgeSpoken: h = BodySpoken(v, 0, 0, most); break;
    case kEdgeTyping: h = BodyTyping(v, 0, 0, chatW - 2 * pad - rx); break;
    case kEdgeMan: h = BodyManeuvers(v, 0, 0, most - 2 * pad - rx); break;
    case kEdgeGoal:
        h = BodyGoalLine(v, 0, 0, most);
        if (!(h > 0))
            return st.goalLeft = GoalToPanel(m) ? GoalShowing(m) : 0, s.none = "the free span is short: the Neural Net panel announces it", s;
        break;
    default: break;
    }
    if (el == kEdgeWarnings) // (as wide as its words)
        w = std::max(least, std::min(most, p.Base().Ceil(v.need) + p.Base().s));
    else if (el == kEdgeChat)
        w = chatW;
    else if (el == kEdgeTyping) // (the chat's width, its frame in it: one lane)
        w = chatW - rx;
    else if (el == kEdgeSpoken && e.hangsW > 0) // (a drawer: as wide as the panel it hangs from)
        w = e.hangsW;
    else // (by its words, between its least and its most)
    {
        const OneBase& o = p.Base(); // (the one base's whole px, h2_onebase.h)
        const float whole = v.whole > 0 ? o.Ceil(v.whole + 2 * pad) + o.s : 0; // (what it never cuts, over its row's width: Env::whole)
        w = std::max({least, whole, std::min(most, o.Ceil(v.need + 2 * pad) + o.s)});
        // (its height again at the width it takes: a narrower box wraps its words onto more lines)
        Env again{m, in, k, L, p, u, std::max(1, rows), false, nullptr, &st, *e.life};
        again.high = v.high;
        if (el == kEdgeNN)
            h = BodyNNWhole(again, 0, 0, w - 2 * pad);
        else if (el == kEdgeShip)
            h = BodyShip(again, 0, 0, w - 2 * pad);
        else if (el == kEdgeNotice)
            h = BodyNotice(again, 0, 0, w - 2 * pad);
    }
    const bool prompts = el == kEdgePrompts || el == kEdgeMoves;
    if (prompts)
        w = v.need + 2 * pad;
    if (!(h > 0) || !(w > 0))
        s.none = "nothing to show";
    else
        s.w = w + rx, s.h = h + 2 * pad + ry, s.rows = el == kEdgeChat ? v.rows : rows, s.wFrom = prompts ? 0 : row.w * u; // (the prompts: their words')
    for (int k = 0; k < 4 && panel; ++k)
        s.reach[k] = p.Reach(k);
    if (always)
        st.size = s;
    if (el == kEdgeNN && s.h > 0) // (THE SHARED LB DRAWER, h2_lb.h: while LB is held its drawer at its right, the cached size without it)
        s.keeps = ChatKeeps(m, row.id, in, k, p, u, W, H, st, life), s.drawer = LbBandW(p, in, m, "nn"), s.w += s.drawer;
    return s;
}

const wchar_t* TitleWord(const Model& m)
{
    const wchar_t* const sit = SitWord(m.given.situation);
    return sit ? sit : m.edges.nn.request.Has() && m.edges.nn.request.v ? L"REQUEST" : nullptr;
}

bool ProtectShown(const Model& m)
{
    constexpr float kWhole = 0.995f; // (under half a per cent off: whole)
    const NeuralNet& n = m.edges.nn;
    return n.protect.Has() && std::isfinite(n.protect.v) && n.protectName.Has() && !n.protectName.v.empty() && (n.protect.v < kWhole || !SitPeace(m.given.situation));
}

void KeysEdges(const Model& m, const ElementOut& e, Hash& k, Hash&, Hash& l)
{
    const EdgeState* st = static_cast<const EdgeState*>(e.kindState.get());
    if (!st)
        return;
    k.I(static_cast<int64_t>(st->lookKey)).I(st->el).Fact(m.input.family);
    const Edges& x = m.edges;
    switch (st->el)
    {
    case kEdgeNN:
    {
        const NeuralNet& n = x.nn;
        LbBandKeys(m, k); // (its LB drawer's, h2_lb.h)
        Bind(k, n.key).Fact(n.news).Fact(n.objective).I(ProtectShown(m)).Fact(n.protectName).Fact(n.maneuver).Fact(n.dest).Fact(n.eta).Fact(n.view).Fact(n.flies).Fact(n.place).Fact(n.where);
        k.Fact(n.event).Fact(n.time).Fact(n.info).Fact(n.infoTractor).Fact(n.radiation).Fact(n.lag).I(st->announce).F(st->most);
        k.S(TitleWord(m) ? TitleWord(m) : L"");
        NnWindowKeys(m, k);
        if (const SaidNow said = SaidOf(m, *e.life, *st->look); said.a > 0) // (the spoken line: its words, family, light, outline)
            k.Fact(n.said.text).I(said.fam).F(said.a).I(said.framed).F(said.held);
        if (st->announce == 1 && e.life->fx < 1) // (its white outline and ice diamond at the flashes' share)
            k.F(e.life->fx);
        l.Fact(n.protect);
        GaugeKeys(GaugeNowOf(m, st->look), k); // (its state rows: h2_gauge.h)
        for (const ModWarning& w : x.mods)
            k.Fact(w.name).I(w.icon.Has() ? IconKey(w.icon.v) : 0).I(w.tint.Has() ? static_cast<int>(w.tint.v) : -1).I(w.since.Has()).I(w.since.Has() && w.since.v < st->look->callS);
        ClockKeys(m, k, l);
        break;
    }
    case kEdgeWarnings:
        for (const Warning& w : x.warnings)
            Bind(k.Fact(w.kind), w.answer).Fact(w.out);
        k.Fact(m.supplies.nano).Fact(m.supplies.batt).Fact(m.supplies.cm).Fact(m.supplies.mines);
        GaugeKeys(GaugeNowOf(m, st->look), k); // (its rows by the states, the buttons the supplies' own)
        for (const Binding& b : m.input.slots)
            Bind(k, b);
        for (const ModWarning& w : x.mods)
            Bind(k.Fact(w.name).I(w.icon.Has() ? IconKey(w.icon.v) : 0).I(w.since.Has() && w.since.v < st->look->callS), w.answer);
        break;
    case kEdgeShip:
        k.Fact(x.ship.name).Fact(x.ship.cls);
        break;
    case kEdgeNotice:
        k.Fact(x.notice.gain).Fact(x.notice.cash).Fact(x.notice.more);
        for (const Loot& o : x.notice.loot)
            k.Fact(o.name).Fact(o.count).Fact(o.full);
        for (const ShortNote& n : x.notes)
            Bind(k.Fact(n.kind).Fact(n.detail).I(n.wordRgb).I(n.detailRgb).I(n.icon.Has() ? IconKey(n.icon.v) : 0), n.key);
        break;
    case kEdgePrompts:
    case kEdgeMoves:
        for (const Prompt& q : x.prompts)
            if (PromptIn(st->el, q.lane))
                Bind(k, q.key).Fact(q.word).I(SaidNearby(*st, m.pad, q));
        break;
    case kEdgeTip:
        k.Fact(x.tip.text).Fact(x.tip.x).Fact(x.tip.y);
        break;
    case kEdgeTyping:
        Bind(Bind(k.I(static_cast<int64_t>(st->typed.key)).Fact(x.typing.to), x.typing.send), x.typing.close);
        break;
    case kEdgeGoal:
    {
        const GoalPhase g = GoalNow(m, *e.life, *st->look);
        k.Fact(m.fin.objective).Fact(m.fin.objectiveKind).F(g.light).I(g.fresh).I(g.go > 0);
        if (g.fresh && e.life->fx < 1) // (its ice diamond at the flashes' share)
            k.F(e.life->fx);
        l.F(g.go);
        break;
    }
    case kEdgeMan:
        ManeuverKeys(m, k);
        break;
    case kEdgeHead:
        k.Fact(m.comm.head).Fact(m.comm.face), l.I(st->headRows);
        break;
    case kEdgeChat:
    case kEdgeSpoken:
    {
        // (the facts each line shows, its light this frame in sixteenths and whether its S2 tick is still new; the
        // contacts' names and standings and the game's colours its short names and marks read)
        k.I(e.rows).Fact(m.situation.combat).I(TypingOpen(m));
        if (st->el == kEdgeSpoken)
            k.I(static_cast<int64_t>(st->spoken.key)).I(st->page).Fact(m.comm.head).Fact(m.comm.face).F(st->headLight), l.I(st->headRows);
        else
            k.I(static_cast<int64_t>(st->chatFirst));
        const std::vector<ChatLine>& ls = st->el == kEdgeChat ? x.chat : x.spoken;
        for (size_t i = 0; i < ls.size(); ++i)
        {
            const ChatLine& c = ls[i];
            k.Fact(c.who).Fact(c.text).Fact(c.id).Fact(c.faction).Fact(c.rel).Fact(c.rgb).Fact(c.ink).Fact(c.cls).Fact(c.portrait).Fact(c.own);
            k.F(i < st->said.size() ? st->said[i] : -1).I(st->el == kEdgeChat && i < st->leaf.size() ? st->leaf[i] : 0).I(c.age.Has() && c.age.v < 0.5f);
            if (e.life->fx < 1 && c.age.Has() && c.age.v < 0.5f) // (its new tick at the flashes' share)
                k.F(e.life->fx);
            if (c.id.Has())
                for (const Contact& o : m.contacts)
                    if (o.id.Has() && o.id.v == c.id.v)
                        k.Fact(o.name).Fact(o.attitude);
        }
        NameKeys(m, k);
        break;
    }
    default:
        break;
    }
}

namespace
{
// THE LEFT COLUMN'S ROOM for the Neural Net panel and the contact list together (px): the screen's height less what always
// stands between them, whatever is said now - the side chat's chat_least lines, with `typed` the typing box with both its rows, the
// layout's keep round each - and the two margins. `panel`: the Neural Net panel with its layout row's rows, its frame in it. A
// very large number: no look, or no chat under that panel in the layout
float ColumnRoom(const FrameIn& in, Painter& p, float u, float H, bool typed, float& panel)
{
    constexpr float kFree = 1e9f;
    panel = 0;
    if (!in.edges || !in.layout || in.edges->chatLines <= 0)
        return kFree;
    const Row *nn = nullptr, *chat = nullptr;
    for (const Row& r : in.layout->rows)
        if (!strcmp(r.id, kEdgeIds[kEdgeNN]))
            nn = &r;
        else if (!strcmp(r.id, kEdgeIds[kEdgeChat]))
            chat = &r;
    if (!nn || !chat || chat->home != Home::Under || !chat->parent || strcmp(chat->parent, nn->id))
        return kFree;
    const EdgesLook& k = *in.edges;
    const EdgeElLook &n = k.el[kEdgeNN], &t = k.el[kEdgeTyping];
    const float reach = p.Reach(1) + p.Reach(3), keep = ColumnKeep(in, H);
    const float chip = p.SignH() + 2 * Painter::kChipLight * u; // (a row of signs)
    panel = std::max(n.pitch * u, chip) + (nn->maxRows - 1) * n.pitch * u + 2 * n.pad * u + reach;
    const float typing = (kTypedRows * t.pitch + kTypedAir + kTypedEdge) * u + chip; // (BodyTyping's)
    float top = 0, foot = 0;
    EdgeGap(*in.layout, Home::TopLeft, H, top), EdgeGap(*in.layout, Home::BottomLeft, H, foot);
    return H - top - keep - std::min(k.chatLeast, k.chatLines) * k.el[kEdgeChat].pitch * u - keep - (typed ? typing : 0.0f) - foot;
}
} // namespace
// ---- the contact list's hard cap (h2_edges.h ListRoom)
float ListRoom(const FrameIn& in, Painter& p, float u, float H)
{
    float panel = 0;
    const float both = ColumnRoom(in, p, u, H, true, panel);
    return both - panel;
}
namespace edgekit
{
// the Neural Net panel's rows' height at most, its frame (`frame`: its pads and reaches, px) not counted, into st.most: what its
// column leaves over the list at its cap - so with every row on it, at any size and on any screen, the chat's least lines and the
// typing box still stand under it and never on the list. Of the size, the device, the names listed (two very long ones pass the
// list's cap) and whether the player types (the box's room is the panel's until it opens: no word is cut for what does not stand);
// found once for them
void NnMost(const Model& m, const FrameIn& in, Painter& p, float u, float H, float frame, EdgeState& st)
{
    const bool tabs = m.filter.Has() && m.input.device.Has() && m.input.device.v == kDeviceKeys, typed = TypingOpen(m);
    const uint64_t key = TrimKey(Hash().I(0x4E4D).I(tabs).I(typed).I(static_cast<int64_t>(ListNamesKey(m))).F(H).F(frame).I(static_cast<int64_t>(in.layout ? in.layout->stamp : 0)).I(static_cast<int64_t>(st.lookKey)), p, u, in);
    if (key == st.mostKey)
        return;
    float panel = 0;
    st.mostKey = key;
    st.most = std::max(0.0f, ColumnRoom(in, p, u, H, typed, panel) - ListTallest(m, in, p, u) - frame);
}
} // namespace edgekit

bool HeadInLine(const ElementOut* els, int n)
{
    if (!els[n].row || ElOf(*els[n].row) != kEdgeHead)
        return false;
    for (int i = 0; i < n; ++i)
        if (els[i].row && (els[i].shown || els[i].wasHere || els[i].leaving) && els[i].kindState && ElOf(*els[i].row) == kEdgeSpoken) // (its drawer on its way back too)
            return static_cast<const EdgeState*>(els[i].kindState.get())->spoken.head > 0;
    return false;
}

void PaintEdges(Ctx& c)
{
    if (!c.in.edges || !c.e.kindState)
        return;
    EdgeState& st = *static_cast<EdgeState*>(c.e.kindState.get());
    const EdgesLook& k = *c.in.edges;
    if (st.el < 0 || st.el >= kEdgeEls)
        return;
    const EdgeElLook& L = k.el[st.el];
    Painter& p = c.p;
    const float u = c.u;
    Env v{c.m, c.in, k, L, p, u, std::max(1, c.e.rows), c.chrome, &c, &st, *c.e.life};
    if (st.el == kEdgeNN)
        v.high = st.most;
    if (st.el == kEdgeTip)
    {
        // its words on a dark plate in the house's small outline (HouseForm::chip), the spacing rule's inset round their ink;
        // right of and under the point it names, turned back onto the screen. All of it one live slot of the last layer, bottom
        // first: over every panel and the arch, and no draw of its own (ElementOut::top would cut each layer's, and is a pop-up's)
        const Tooltip& t = c.m.edges.tip;
        Lists* const out = c.Own(Hash().S(t.text.v).F(t.x.v).F(t.y.v).F(u).I(static_cast<int64_t>(st.lookKey)).I(static_cast<int64_t>(c.lookKey)).h | 2);
        if (!out)
            return;
        Lists own; // (its layers apart, then laid one on another; the words' glow left out: light past the plate)
        Painter q = p.With(own);
        Env vq{c.m, c.in, k, L, q, u, 1, true, &c, &st, *c.e.life};
        const float px = L.text * u, pitch = L.pitch * u, most = k.tipMaxW * u, in = kSpacing.inset * u;
        const std::vector<std::wstring> lines = Wrap(p, kRoleListRow, t.text.v, px, most, most);
        float tw = 0;
        {
            RoleAs vo(p, kRoleListRow);
            for (const std::wstring& l : lines)
                tw = std::max(tw, p.Width(l, px));
        }
        // (from a line's row to the plate's edge: above the first line and under the last the same)
        const float over = in - (pitch - CapAt(p, kRoleListRow, px).H()) / 2;
        const float th = lines.size() * pitch, ax = t.x.v * c.W, ay = t.y.v * c.H;
        float x0 = ax + k.tipDx * u, y0 = ay + k.tipDy * u;
        if (x0 + tw + in > c.W)
            x0 = ax - k.tipDx * u - tw;
        if (y0 + th + over > c.H)
            y0 = ay - (k.tipDy + 4) * u - th;
        x0 = std::max(in, std::min(x0, c.W - in - tw)), y0 = std::max(over, std::min(y0, c.H - over - th));
        const std::vector<P> plate = OutlineOf((p.LookOf().form ? *p.LookOf().form : BaseForm()).chip, x0 - in, y0 - over, x0 + tw + in, y0 + th + over, u);
        q.Body(plate, k.tipFill);
        // (its line inside the edge, from the middle of the top edge round to it: no corner is an end. No light past the plate)
        const P mid{(plate[0].x + plate[1].x) / 2, (plate[0].y + plate[1].y) / 2};
        std::vector<P> ring{mid};
        ring.insert(ring.end(), plate.begin() + 1, plate.end());
        ring.push_back(plate[0]), ring.push_back(mid);
        const float w = 1.5f * u; // (Painter::Chip's)
        q.SoftLine(ring, w / 2, w, kFamFrame, 0, q.Quiet(0.9f), own.v[kLInk]);
        for (const std::wstring& l : lines)
            Say(vq, kRoleListRow, x0, y0, pitch, l, px, "la", 1.0f, 0), y0 += pitch;
        if (!q.ok)
            c.p.ok = false, c.p.why = q.why;
        for (const int from : {kLDim, kLInk, kLStroke, kLWords})
            out->v[kLWords].insert(out->v[kLWords].end(), own.v[from].begin(), own.v[from].end());
        return;
    }
    const bool panel = L.form != kEdgeBare && !OwnFrame(st.el);
    const float x0 = c.e.x0 + (panel ? p.Reach(0) : 0), y0 = c.e.y0 + (panel ? p.Reach(1) : 0);
    const float x1 = c.e.x1 - (panel ? p.Reach(2) : 0), y1 = c.e.y1 - (panel ? p.Reach(3) : 0);
    const float pad = (OwnFrame(st.el) ? 0 : L.pad) * u;
    if (st.el == kEdgeLetters)
        return;
    if (st.el == kEdgeNN && st.announce == 1 && v.draw && L.form != kEdgeBare) // (a new objective: its outline white once)
    {
        Look white = p.LookOf();
        for (uint32_t& f : white.fam[kFamFrame]) // (toward the white at the flashes' share, LifeNow::fx: Mix's ends exact)
            f = Mix(f, white.white, c.e.life->fx);
        Painter q = p.With(c.e.kept, white);
        q.Into({c.e.x0, c.e.y0, c.e.x1, c.e.y1});
        q.HousePanel(x0, y0, x1, y1);
        if (!q.ok)
            p.ok = false, p.why = q.why;
    }
    else if (!OwnFrame(st.el))
        FrameBox(v, L.form, x0, y0, x1, y1 + c.e.down); // (round its open drawer too: ElementOut::down)
    switch (st.el)
    {
    case kEdgeNN: // (THE SHARED LB DRAWER, h2_lb.h: while LB is held a band at its right, its words left of it)
    {
        const float band = panel ? LbBandW(p, c.in, c.m, "nn") : 0;
        BodyNNWhole(v, x0 + pad, y0 + pad, x1 - band - pad);
        if (band > 0 && v.draw)
        {
            const float in = PanelGaps(p, u).inset;
            const InDrawer held(p.Out());
            p.Line({{x1 - band, y0 + in}, {x1 - band, y1 - in}}, 1.0f, kFamIce, 0.35f);
            LbBand(c, "nn", x1 - band, y0, x1, y1);
        }
        break;
    }
    case kEdgeWarnings: BodyWarnings(v, x0, y0, x1); break;
    case kEdgeShip: BodyShip(v, x0 + pad, y0 + pad, x1 - pad); break;
    case kEdgeNotice: BodyNotice(v, x0 + pad, y0 + pad, x1 - pad); break;
    case kEdgePrompts:
    case kEdgeMoves: BodyPrompts(v, x0 + pad, y0 + pad); break;
    case kEdgeChat: BodyTalk(v, x0 + pad, y0 + pad, x1 - pad); break;
    case kEdgeSpoken: BodySpoken(v, x0, y0, x1); break;
    case kEdgeTyping: BodyTyping(v, x0 + pad, y0 + pad, x1 - pad); break;
    case kEdgeGoal: BodyGoalLine(v, x0, y0, x1); break;
    case kEdgeMan: BodyManeuvers(v, x0 + pad, y0 + pad, x1 - pad); break;
    case kEdgeHead:
        if (v.draw)
        {
            const InDrawer face(v.p.Out(), &Lists::face);
            PaintHead(c, k.head, c.m.comm.head.v, x0, y0, k.head.Side() * u, st.headLight);
            c.e.whose = Hash().I(c.m.comm.face.Has() ? c.m.comm.face.v : 0).h, c.e.faceTurns = true; // (another one's comes once the last one is gone, as in a line's drawer)
        }
        OpenHead(c, y0, st.headRows);
        break;
    default: break;
    }
    // the new warnings' beat: the answer's box and the Neural Net panel's new state rows, their outlines in the alarm red,
    // beating brighter and thicker ("Alarm red, beats brighter", OW 9 Dec 11:14) by their kept copy (h2_gauge.h BeatLine:
    // nothing sent per beat)
    if (c.chrome)
        for (const EdgeState::Card& d : st.cards) // (an outline in both lists: the answer's box is the panel's own, and grows with it)
        {
            const Framing line(p.Out(), d.x0, d.y0, d.x1, d.y1), copy(c.e.beat, d.x0, d.y0, d.x1, d.y1);
            BeatLine(c, d.amber ? st.amber : st.alarm, p.CutBox(d.x0, d.y0, d.x1, d.y1, 6), true, 1.5f, d.a, true, k, d.held);
        }
}

// ---- the file
bool ReadLook(const std::string& text, const std::string& key, EdgesLook& out, std::string& why, Drafts drafts)
{
    return lf::Read(text, key, kLookRows, out, why, drafts);
}

uint64_t EdgesLookKey(const EdgesLook& k)
{
    Hash h;
    h.Bytes(k.key.data(), k.key.size());
    for (const EdgeElLook& L : k.el)
        lf::Stamp(h, kElSets, L);
    for (const AlertLook& a : k.alert)
        lf::Stamp(h, kAlertCells, a);
    lf::Stamp(h, kWords, k);
    lf::Stamp(h, kSets, k);
    return h.h;
}
void NnDrew(const ElementOut& e, bool& radiation, bool& tractor, int& mods)
{
    const EdgeState* st = e.row && !strcmp(e.row->id, "nn") ? static_cast<const EdgeState*>(e.kindState.get()) : nullptr;
    radiation = st && st->radiationRow, tractor = st && st->tractorRow, mods = st ? st->modRows : 0;
}
} // namespace h2
