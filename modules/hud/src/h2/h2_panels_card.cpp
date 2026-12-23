// HUD 2's target card (h2_kinds.h's card kind): the target's words, its range against our reach, its bars. What the panels share:
// h2_panels_kit.h.
#include "h2_panels_kit.h"
#include "h2_barlook.h" // (what its bars wear: the target's own equipment's pictures)
#include "h2_edges.h" // (the warnings' beat the wire view's parts take: EdgesLook)
#include "h2_house.h" // the orange of every threat (SitEnds)
#include "h2_lb.h"    // the shared LB drawer's band (LbBand)
#include "h2_wire.h"  // the target's wire view in the card
#include "h2_shipcell.h" // ... and the live ship in its stead

#include <algorithm>
#include <optional>
#include <cmath>
#include <cstdio>

namespace h2
{
using namespace panelkit;

// ---- the target card (px4_panels.cpp Build: "the target card, with K1"; r10: its words row under the bars, "SHIELD 30%"
// left and "74% HULL" right, kept so: OW 2213). Six rows by the panels' spacing: the name with the class line, the faction
// with the status tablet, the range and the closing rate, the range's line (its pointer kCardPointer over it, its ticks
// kCardTick under it), the shield's bar over the hull's, each the content's full width (the maintainer, OW 2207: "I rather
// the shield bar be on top of the health bar than have them side-by-side. IF that means the contextual panel grows
// vertically, so be it"), the words row; each row's words on one baseline, its ends kept `inset` from the outline (a cut
// corner by its true distance; the maintainer, 4 Dec 22:05: no text over the outline)
namespace
{
// ---- the panels' spacing (h2_elements.h Spacing): each panel's rows stacked down from the outline's top, `inset` over the
// first row's ink, `gap` between rows, `inset` under the last; a row's words set by their faces' own ink (InkRows)
// (a chip's height, its neon's reach and the status tablet's lines: the painter's own measures, Painter::SignH,
// kChipLight, kStatusOver, StatusReach)
// the rows' tops (from the outline's top) for their ink heights, and the panel's height
float Stack(const float* h, int n, const Gaps& g, float* top) // (`g`: the flight gap system, h2_elements.h Gaps)
{
    float y = g.inset;
    for (int i = 0; i < n; ++i)
        top[i] = y, y += h[i] + (i + 1 < n ? g.row : 0);
    return y + g.inset;
}
constexpr float kCardWordsPx = 21, kCardPointer = 15, kCardTick = 5; // (and kCardBarH: h2_panels_kit.h)
// the range's moving parts' reach either side of their place on the line (the pointer 6.5 u, the trend's head 7 u): the
// line's scale stands that far in from the content's ends, so a range at either end stays inside them
constexpr float kCardReach = 7;
constexpr int kCardRows = 6, kCardBar[2] = {3, 4}, kCardSay = 5; // (its rows; the shield's and the hull's bars, the words row)
struct CardRows
{
    Cap name, cls, fac, st, rng, rate;
    float lt = 0, lb = 0, ft = 0, fb = 0; // the words row's label and figure ink (their own strings: a digit's ink is not H's)
    float ext = 0;                        // the status lines' reach over and under its letters
    float top[kCardRows] = {}, h[kCardRows] = {}, H = 0;
    Gaps g;       // its gaps (PanelGaps)
    OneBase base; // its screen's one base (h2_onebase.h)
    // (the name's and the faction's further lines, under their row's first: a line's step down, all of them's height)
    float step[2] = {}, under[2] = {};
    float Foot(int i) const { return top[i] + h[i] - (i < 2 ? under[i] : 0); } // (a words row's baseline, its first line's)
    float OneLine() const { return H - under[0] - under[1]; }                  // (the card's height with one line each)
};
// the lines the target's name and faction take now (LiveEnds, as CardLines made them): one each at least
struct CardWordLines
{
    int name = 1, faction = 1;
};
CardWordLines LinesNow(const ElementOut& e)
{
    const LiveEnds* ends = static_cast<const LiveEnds*>(e.kindState.get());
    CardWordLines n;
    if (ends)
        n.name = std::max(1, static_cast<int>(ends->name.size())), n.faction = std::max(1, static_cast<int>(ends->faction.size()));
    return n;
}
// (its rows asked: 6 all and the target's wire view beside them, 5 without the view, 4 without the range's line (the range and
// the rate stay in words), 3 without the bars too (their values stay in their words rows): CardShows. ElementOut::rows: the
// rows it shows, 3 to 5, and kCardView more with the view)
constexpr int kCardWithView = 6, kCardView = 8;
int CardRowsOf(const ElementOut& e) { return e.rows & (kCardView - 1); }
bool CardHasView(const ElementOut& e) { return (e.rows & kCardView) != 0; }
bool CardShows(int rows, int row) { return rows <= 0 || rows >= 5 || (row != 2 && (rows >= 4 || (row != kCardBar[0] && row != kCardBar[1]))); }
CardRows CardLayout(Painter& p, float u, int rows = 5, const CardWordLines& lines = CardWordLines())
{
    CardRows r;
    r.g = PanelGaps(p, u), r.base = p.Base();
    r.name = CapOf(p, kRoleCardName, 31 * u, kAscend), r.cls = CapOf(p, kRoleCardClass, 20 * u), r.fac = CapOf(p, kRoleCardFaction, 21 * u);
    r.st = CapOf(p, kRoleStatus, 21 * u), r.rng = CapOf(p, kRoleCardRange, 23 * u), r.rate = CapOf(p, kRoleCardRate, 23 * u);
    const float wpx = kCardWordsPx * u;
    r.lb = r.fb = wpx;
    // (each string's ink in parts of at most 7 letters, a wide string's own room: no allocation in a frame's measure)
    auto ink = [&](int role, const wchar_t* const* parts, int n, float& top, float& foot) {
        RoleAs vo(p, role);
        for (int i = 0; i < n; ++i)
        {
            float t = 0, b = 0;
            if (p.InkRows(parts[i], wpx, t, b))
                top = i ? std::min(top, t) : t, foot = i ? std::max(foot, b) : b;
        }
    };
    static constexpr const wchar_t* kLabel[] = {L"SHIELD", L"HULL"};
    static constexpr const wchar_t* kFigure[] = {L"0123456", L"789%"};
    ink(kRoleMeterLabel, kLabel, 2, r.lt, r.lb);
    ink(kRoleMeterFigure, kFigure, 2, r.ft, r.fb);
    r.ext = p.StatusReach();
    const float capB = std::max({r.fac.H(), r.rng.H(), r.rate.H(), r.st.H() + r.ext});
    r.h[0] = std::max(r.name.H(), r.cls.H());
    r.h[1] = capB + r.ext;                   // (its baseline capB down: the tablet's lower line under it)
    r.step[0] = LineStep(p, kRoleCardName, 31 * u);
    r.step[1] = std::max(LineStep(p, kRoleCardFaction, 21 * u), r.base.Ceil(r.ext + r.g.caption + r.fac.H())); // (clear of the tablet's lower line)
    r.under[0] = r.step[0] * static_cast<float>(lines.name - 1), r.under[1] = r.step[1] * static_cast<float>(lines.faction - 1);
    r.h[0] += r.under[0], r.h[1] += r.under[1];
    r.h[2] = (kCardPointer + kCardTick) * u; // (the line kCardPointer down)
    r.h[kCardBar[0]] = r.h[kCardBar[1]] = kCardBarH * u, r.h[kCardSay] = std::max(r.lb - r.lt, r.fb - r.ft);
    if (rows > 0 && rows < 5) // (the rows left out: their places none high, no gap after them)
    {
        float h[kCardRows] = {}, top[kCardRows] = {};
        int n = 0;
        for (int i = 0; i < kCardRows; ++i)
            if (CardShows(rows, i))
                h[n++] = r.h[i];
        r.H = Stack(h, n, r.g, top);
        for (int i = 0, k = 0; i < kCardRows; ++i)
            if (CardShows(rows, i))
                r.top[i] = top[k++];
            else
                r.top[i] = k < n ? top[k] : r.H - r.g.inset, r.h[i] = 0;
        return r;
    }
    r.H = Stack(r.h, kCardRows, r.g, r.top);
    return r;
}
// THE TARGET'S WIRE VIEW (h2_wire.h): a square at the card's left end, as tall as its rows with one line each (a longer name
// makes the card taller, never its view), the words beside it. Its room is kept by WireRoom (h2_wire.h)
// (its room in the one base's whole px x s, h2_onebase.h; the view's side the whole screen px in it)
float CardViewSpan(const CardRows& lay) { return std::max(8 * lay.base.s, lay.base.Floor(lay.OneLine() - 2 * lay.g.inset)); }
int CardViewSide(const CardRows& lay) { return std::max(1, static_cast<int>(floorf(CardViewSpan(lay) + 1e-3f))); }
float CardViewRoom(const CardRows& lay) { return CardViewSpan(lay) + lay.g.row; }
// the view's quad in the card's kept block, its texels in the atlas: those of the target's last picture, none until it has one
// ---- THE CHOSEN PART AND THE LOOT'S PICTURE (TARGETINFO, the maintainer's picks of 21 Dec 2026, OW 2505-2512; their facts -
// Target::sub, pic, count - the game adapter's, h2_reads.cpp TargetInfoReads: unknown, nothing of this shows, the card as it was)
// THE CHOSEN PART IN THE VIEW (OW 2099's sub-system targeting; OW 2510 "Breath + corners"): the part the player chose
// (Target::sub) drawn over the view in its own picture (h2_wire.h WireShot::chosen, a little wider than its own lines),
// breathing kChosenLow..1 once in kChosenPeriod s - slow and never dark, so it is not the damage's beat (which flashes at the
// warnings' beat) - with four corners round its box, which say it by shape too; with the motion off it stands whole.
constexpr float kChosenPeriod = 0.9f, kChosenLow = 0.3f;
// LOOT HAS A PICTURE (OW 2510 "loot pic"): a target with no shape of its own that names its good's picture (Target::pic, the
// dealer's and the supplies' item picture: Painter::Item) shows it in the view's place, how many beside its class
// THE PART CAMERA (OW 2506: "the wireframe view of our target to move from the normal view of it to an equipment-dealer-camera-
// like view of the subsystem we are targeting ... whenever we cycle between subsystems the target view itself moves its camera
// around to the relevant subsystem ... transition in and out of subsystem targeting"; OW 2512: not zoomed in too much, "just
// enough so that the part is centered and the corners are visible with some overhead beyond"). The view's camera goes from
// where it stands to the chosen part (or back to the target whole) in kPartCamTime s, eased; each step of its way is a
// picture the host makes (h2_wire.cpp BakeWire), kPartCamSteps of them a move. Motion off: it stands there at once.
constexpr float kPartCamTime = 0.5f, kPartCamFill = 0.22f;
constexpr int kPartCamSteps = 30;
int SubOf(const Target& t) { return t.sub.Has() && t.sub.v >= 0 && t.sub.v < static_cast<int>(t.mounts.size()) ? t.sub.v : -1; }
// how far the camera is on its way (a step of kPartCamSteps; the last: there), from the card's own state as its paint left it;
// -1: it has not set out for this part yet (the paint does that). Another target's view stands there at once
int PartCamStep(const Model& m, const ElementOut& e)
{
    const LiveEnds* st = static_cast<const LiveEnds*>(e.kindState.get());
    if (!st || !m.target.id.Has() || st->cam.id != m.target.id.v)
        return kPartCamSteps;
    if (st->cam.to != SubOf(m.target))
        return -1;
    if (e.life && e.life->still)
        return kPartCamSteps;
    const float w = std::max(0.0f, std::min(1.0f, static_cast<float>((m.given.t - st->cam.t0) / kPartCamTime)));
    return static_cast<int>(lroundf(w * w * (3 - 2 * w) * kPartCamSteps)); // (eased at both ends)
}
// the chosen part's breath in the colour of its health left (OW 2512 "the breathing colors to represent the health remaining
// for that part"): whole white, half the caution's, none the alarm's red, in tenths (a picture made again a tenth)
uint32_t ChosenTone(const Model& m, Painter& p)
{
    const int sub = SubOf(m.target);
    const Fact<float>* h = sub >= 0 ? &m.target.mounts[static_cast<size_t>(sub)].health : nullptr;
    if (!h || !h->Has())
        return p.LookOf().white;
    const float v = roundf(std::max(0.0f, std::min(1.0f, h->v)) * 10) / 10;
    return v >= 0.5f ? Mix(SitEnds(kSitDanger)[0], p.LookOf().white, (v - 0.5f) * 2) : Mix(kAlarmRed, SitEnds(kSitDanger)[0], v * 2);
}
// the breath's light at this moment, a step of 24 (the card's live key holds it, so the slot is made again when it moves and
// only then; found 21 Dec: without it the film stood at its first step); with the motion off it stands whole
int ChosenStep(const Model& m, const ElementOut& e)
{
    if (e.life && e.life->still)
        return 24;
    const float ph = static_cast<float>(std::fmod(m.given.t, static_cast<double>(kChosenPeriod)) / kChosenPeriod);
    return static_cast<int>(lroundf((kChosenLow + (1 - kChosenLow) * (0.5f - 0.5f * cosf(2 * 3.14159265f * ph))) * 24));
}
bool LootPicture(const Model& m, const FrameIn& in)
{
    return m.target.pic.Has() && !WireRoom(m, in) && PictureOf(in, m.target.pic.v);
}
void CardView(Ctx& c, const CardRows& lay, float x, float y)
{
    Painter& p = c.p;
    const int n = CardViewSide(lay);
    if (LootPicture(c.m, c.in)) // (the good's picture in the view's square, no wire view asked)
    {
        if (c.chrome)
            p.Item(c.m.target.pic.v, PictureOf(c.in, c.m.target.pic.v), roundf(x) + n / 2.0f, roundf(y) + n / 2.0f, roundf(n * 0.78f));
        c.e.wire = WireLook();
        return;
    }
    const uint64_t key = 0x5769726500000000ull + static_cast<uint64_t>(n);
    WireLook& k = c.e.wire;
    k.n = n, k.line = std::max(1.0f, 1.1f * c.u);
    const EdgesLook still; // (no edges look: the warnings' own rest)
    const EdgesLook& beat = c.in.edges ? *c.in.edges : still;
    k.low = std::max(0.0f, std::min(1.0f, beat.beatLow)), k.wide = k.line + beat.beatW * c.u;
    // (a ship is drawn in ice, as the own one in the arch, so a hurt part's colour reads in every house; the light is the panel's)
    k.tone[kWireWhole] = p.Col(kFamIce, x), k.light = p.Col(p.GlowFam(), x), k.glow = p.GlowK();
    k.tone[kWireQuarter] = SitEnds(kSitDanger)[0], k.tone[kWireHalf] = kAlarmRed;
    // (what is mounted apart from the hull, as the game has it: guns in the weapons' yellow, the rest in the panel's light)
    k.tone[kWireMounted] = Mix(k.light, p.LookOf().white, 0.2f), k.tone[kWireGun] = p.Col(kFamGroup, x);
    k.tone[kWireChosen] = ChosenTone(c.m, p); // (the chosen part's own picture: in the colour of its health left)
    k.camTo = k.camFrom = -1, k.camMove = 1, k.camFill = kPartCamFill;
    if (c.m.target.id.Has())
    {
        // (the part camera: a new target stands at its view at once; another part, or none, and it sets out from where it stood)
        LiveEnds::PartCam& cam = EndsOf(c.e).cam;
        const int sub = SubOf(c.m.target);
        if (cam.id != c.m.target.id.v)
            cam = {c.m.target.id.v, sub, sub, -1e9};
        else if (cam.to != sub)
            cam.from = cam.to, cam.to = sub, cam.t0 = c.m.given.t;
        const int step = PartCamStep(c.m, c.e);
        k.camTo = cam.to, k.camFrom = step >= kPartCamSteps ? cam.to : cam.from, k.camMove = step >= kPartCamSteps ? 1 : static_cast<float>(step) / kPartCamSteps;
    }
    // THE LIVE SHIP in its stead (h2_shipcell.h; his word: OWNER_WORDS.md:1788): the card asks for it at the view's side, and shows it
    // once its picture is there - one quad of the host's texture, its margin's light round the square - with no wire view made or sent
    // meanwhile; until then, and when none can be made, the wire view as without it. Why a seat showed it: the game says (h2::ShipsNotShown
    // after the frame is built: `hud2 core status` "live ships asked", each lasting reason logged once; h2_game.cpp Draw)
    if (c.in.ships && c.m.target.id.Has())
    {
        c.e.seats.push_back({c.m.target.id.v, kCellCard, n});
        if (const ShipPic* live = c.in.ships->Of(c.m.target.id.v, kCellCard, n); live && live->there)
        {
            if (c.chrome)
            {
                // LOOK DEPARTURE (docs\STOPGAPS.md, live ships): the quad takes the picture's margin, its light round the ship, so that
                // light spills past the view's square into the panel by the margin (CellMargin: the look's widest light, glow_far 1.76 px +
                // 0.016 of the side, x1.6, + 2 + 1: 10 px at 1080 lines for a 150 px view, 11 for 170), unasked by what he approved (the gate's
                // reading, 12 Dec). Ends with his card on it: room kept round the square (CardViewRoom), or the light cut at it
                const float m = live->margin, x0 = roundf(x) - m, y0 = roundf(y) - m, x1 = roundf(x) + n + m, y1 = roundf(y) + n + m;
                const P at4[4] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
                const uint32_t white[4] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
                const float uv[8] = {live->u0, live->v0, live->u1, live->v0, live->u1, live->v1, live->u0, live->v1};
                p.TexQuad(at4, white, uv, c.e.host);
                c.e.hostTex = kHostShips, c.e.hostLayer = kLInk, c.e.hostDrawn = c.e.host.size();
            }
            k = WireLook(); // (no wire view asked of the host: WireAsked)
            return;
        }
    }
    const WireShot* w = c.in.wire;
    const bool its = w && w->id == c.m.target.id.v && w->n == n;
    Atlas& at = p.AtlasOf();
    // (two pictures, each in a sheet of its own: the view; over it, while a part beats, the beating parts at the warnings' beat)
    auto picture = [&](uint64_t sheet, const std::vector<uint32_t>* argb, std::vector<V>& into) {
        int box[4];
        if (c.chrome)
        {
            if (!at.SheetAt(sheet, box) && !at.SheetPlace(sheet, n, n, std::vector<uint32_t>(static_cast<size_t>(n) * n, 0u), box))
                return c.e.pending.push_back("the target's wire view (no room in the atlas)");
            const float x0 = roundf(x), y0 = roundf(y), x1 = x0 + n, y1 = y0 + n;
            const P at4[4] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
            const uint32_t white[4] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
            const float u0 = at.Uf(static_cast<float>(box[0])), u1 = at.Uf(static_cast<float>(box[2]));
            const float v0 = at.Vf(static_cast<float>(box[1])), v1 = at.Vf(static_cast<float>(box[3]));
            const float uv[8] = {u0, v0, u1, v0, u1, v1, u0, v1};
            p.TexQuad(at4, white, uv, into);
        }
        at.SheetShow(sheet, argb ? w->serial : 0, argb);
    };
    picture(key, its ? &w->still : nullptr, p.Out().v[kLLight]);
    if (its && w->beats())
        picture(key | 1ull << 31, &w->beat, c.e.beat.v[kLLight]);
    if (SubOf(c.m.target) >= 0) // (the chosen part's picture: its sheet kept beside the view's, its quad PaintCard's own slot, ChosenPulse)
    {
        int box[4];
        const uint64_t sheet = key | 1ull << 30;
        const bool has = its && !w->chosen.empty();
        if (c.chrome && !at.SheetAt(sheet, box) && !at.SheetPlace(sheet, n, n, std::vector<uint32_t>(static_cast<size_t>(n) * n, 0u), box))
            return c.e.pending.push_back("the chosen part's picture (no room in the atlas)");
        at.SheetShow(sheet, has ? w->serial : 0, has ? &w->chosen : nullptr);
    }
}
// the chosen part's breath: its picture's quad over the view at this moment's light, in a slot of its own made again only when the
// light moves a step (1 of 24), and four corners round its box. (x, y): the view's corner
void ChosenPulse(Ctx& c, const CardRows& lay, float x, float y, float bx0, float by0, float bx1, float by1)
{
    Painter& p = c.p;
    const int n = CardViewSide(lay);
    const WireShot* w = c.in.wire;
    const bool on = w && c.m.target.id.Has() && w->id == c.m.target.id.v && w->n == n && !w->chosen.empty();
    const int step = on ? ChosenStep(c.m, c.e) : 0;
    Hash h;
    h.I(0x43686F73).I(step).I(static_cast<int64_t>(w ? w->serial : 0)).F(x).F(y).I(static_cast<int64_t>(c.lookKey));
    Lists* out = c.Own(on ? h.h : 1);
    int box[4];
    if (!out || !on || !p.AtlasOf().SheetAt(0x5769726500000000ull + static_cast<uint64_t>(n) | 1ull << 30, box))
        return;
    Painter q = p.With(*out);
    q.Into({bx0, by0, bx1, by1});
    Atlas& at = p.AtlasOf();
    const float x0 = roundf(x), y0 = roundf(y), x1 = x0 + n, y1 = y0 + n, light = step / 24.0f;
    const P at4[4] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    const uint32_t v = static_cast<uint32_t>(lroundf(255 * light)), argb = v << 24 | v << 16 | v << 8 | v;
    const uint32_t col[4] = {argb, argb, argb, argb};
    const float u0 = at.Uf(static_cast<float>(box[0])), u1 = at.Uf(static_cast<float>(box[2])), v0 = at.Vf(static_cast<float>(box[1])), v1 = at.Vf(static_cast<float>(box[3]));
    const float uv[8] = {u0, v0, u1, v0, u1, v1, u0, v1};
    q.TexQuad(at4, col, uv, out->v[kLLight]);
    {
        const float pad = 3 * c.u, arm = 5 * c.u;
        const float l = std::max(x0, x0 + w->box[0] - pad), t = std::max(y0, y0 + w->box[1] - pad), r = std::min(x1, x0 + w->box[2] + pad), b = std::min(y1, y0 + w->box[3] + pad);
        for (const P d : {P{-1, -1}, P{1, -1}, P{1, 1}, P{-1, 1}})
        {
            const P cn{d.x < 0 ? l : r, d.y < 0 ? t : b};
            q.InkLine({{cn.x, cn.y - d.y * arm}, cn, {cn.x - d.x * arm, cn.y}}, 1.4f, 0.35f + 0.65f * light);
        }
    }
    if (!q.ok)
        p.ok = false, p.why = q.why;
}
// the closing rate's column: its widest word ("000 m/s") and the spacing's inset before it (the range set by its right end
// that far in from the content's end)
float CardCol(Painter& p, float u) { return WidthAs(p, kRoleCardRate, L"000 m/s", 23 * u) + PanelGaps(p, u).inset; }
// the class line as the card says it ("FIGHTER", a dot, "LV 3")
std::wstring CardClass(const Target& t)
{
    std::wstring cls = t.cls.Has() ? Upper(t.cls.v) : std::wstring();
    if (t.level.Has())
        cls += (cls.empty() ? L"LV " : L" \x00B7 LV ") + std::to_wstring(t.level.v);
    if (t.count.Has()) // (loot: how many)
        cls += (cls.empty() ? L"" : L" \x00B7 ") + std::to_wstring(t.count.v);
    return cls;
}
// the card's width for its rows' words (px): its name row `need0` (the name, 12 u, the class line), its faction row (the
// hostile mark's room, the faction `fac`, the status tablet `tab`, then the range's widest word (DistWidest) and the rate's
// column), its words row ("SHIELD 100%", "100% HULL"); each row's ends moved in off the cut corners, the two insets
// (`spare`: what the row's full width leaves its first two rows over those words, px; under 0: the name, the faction go on
// under themselves)
float CardFit(Painter& p, float u, const Row& row, const CardRows& lay, float need0, float fac, float tab, float spare[2])
{
    const float in0 = PanelGaps(p, u).inset, wpx = kCardWordsPx * u;
    const float need1 = 15 * u + fac + tab + in0 + WidthAs(p, kRoleCardRange, DistWidest(p, 23 * u, kRoleCardRange), 23 * u) + CardCol(p, u);
    const float need4 = WidthAs(p, kRoleMeterLabel, L"SHIELD ", wpx) + WidthAs(p, kRoleMeterFigure, L"100%", wpx) + in0 +
                        WidthAs(p, kRoleMeterFigure, L"100%", wpx) + WidthAs(p, kRoleMeterLabel, L" HULL", wpx);
    const float full = row.w * u;
    const std::vector<P> outline = p.Outline(0, 0, full, lay.H);
    float w = 0;
    const float need[kCardRows] = {need0, need1, 0, 0, 0, need4};
    for (int i : {0, 1, kCardSay})
    {
        const float row1 = need[i] + CornerIn(p, outline, full, lay.top[i], lay.top[i] + lay.h[i], in0);
        if (i < 2)
            spare[i] = full - 2 * in0 - row1;
        w = std::max(w, row1);
    }
    return std::min(full, p.Base().Ceil(w + 2 * in0));
}
// the card's trimmed width: this target's words', measured once per what it reads; what they need past the row's full width goes
// on more lines (LiveEnds::name, faction: the name's first line beside the class line, the faction's before the status
// tablet and the range, the rest of each across the card), the card as much taller
float CardWidth(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u, const CardRows& lay)
{
    if (e.noneKnown) // (hidden whole: no word measured)
        return row.w * u;
    LiveEnds& ends = EndsOf(e);
    // (never under 14 of the body's capitals - the bars' cells stay countable - nor over its row's width: the box changes only
    // when the target does)
    float own = 0, kh = 0;
    const Gaps g = PanelGaps(p, u);
    const float room = std::min(row.w * u, p.Base().Ceil(14 * g.C + 2 * g.inset));
    const Target& t = m.target;
    Hash ht;
    ht.Fact(t.name).Fact(t.cls).Fact(t.level).Fact(t.faction).Fact(t.attitude).F(row.w).F(lay.H);
    const uint64_t kt = TrimKey(ht, p, u, in);
    if (!ends.own.Find(kt, own, kh) || ends.linesKey != kt)
    {
        // (an unknown name or faction keeps its stand-in word's room, "NAME", "FACTION")
        const std::wstring cls = CardClass(t), said = t.faction.Has() ? Upper(t.faction.v) : std::wstring();
        const float name = WidthAs(p, kRoleCardName, t.name.Has() ? t.name.v : t.name.IsUnknown() ? L"NAME" : L"", 31 * u);
        const float fac = WidthAs(p, kRoleCardFaction, t.faction.Has() ? Upper(t.faction.v) : t.faction.IsUnknown() ? L"FACTION" : L"", 21 * u);
        const float tab = t.attitude.Has() ? g.wordNumber + WidthAs(p, kRoleStatus, StandingWord(t.attitude.v), 21 * u) + Painter::kStatusOver * u : 0;
        const float beside = cls.empty() ? 0 : WidthAs(p, kRoleCardClass, cls, 20 * u) + g.wordNumber;
        float spare[2] = {};
        own = ends.own.Put(kt, CardFit(p, u, row, lay, name + beside, fac, tab, spare), lay.H);
        auto lines = [&](int role, const std::wstring& s, float px, float wide, float over, float after) {
            return over >= 0 || s.empty() ? std::vector<std::wstring>{s} : WordLines(p, {role}, s, px, std::max(1.0f, wide + over), std::max(1.0f, wide + over + after));
        };
        // (across the card: what stands after the first line's words there is free under it)
        const float rest = tab + PanelGaps(p, u).inset + WidthAs(p, kRoleCardRange, DistWidest(p, 23 * u, kRoleCardRange), 23 * u) + CardCol(p, u);
        ends.name = lines(kRoleCardName, t.name.Has() ? t.name.v : std::wstring(), 31 * u, name, spare[0], beside);
        ends.faction = lines(kRoleCardFaction, said, 21 * u, fac, spare[1], rest);
        ends.linesKey = kt;
    }
    return std::max(room, own);
}
} // namespace

// ---- THE CONTEXTUAL PANEL: THE CARD'S ONE DRAWER (TARGETINFO, the maintainer's picks of 21 Dec 2026; the facts it reads -
// h2_model.h Target::sub, scanned, cargo - the game adapter's, h2_reads.cpp TargetInfoReads: none of them, it never opens).
// The maintainer, OW 652: "The top-right panel becomes the "contextual" panel, which can show details about the current target,
// sub-systems, cargo scan contents, allied ships (like the current lower-left panel), etc."; OW 2099: it "should also allow
// sub-system targeting"; OW 2505: "One drawer, allow scans to show more items at a time." One section at a time: what a scan of
// the hold found (CARGO), else the part the player chose (PART); the wing stays in the contact list (OW 1284). Which act was
// the player's newest (the scan or the part) is no fact of the model yet: the scan stands first.
// WHERE IT OPENS (OW 2524 "Left, shut on LB"; under the card it pushed the LB drawer and the notices, against OW 1984): to the
// card's left at the card's own height, kLeftW u wide, so nothing under the card moves; one column of kLeftRows goods, or the
// part's lines one under another. While LB is held it shows the card's actions instead (h2_lb.h THE SHARED LB DRAWER). Who speaks
// at the top centre takes its place as if it were shut and lies over it (OW 2578, in the place of OW 2539's "Shut while
// speaking"; ElementDef::overDrawers). It opens and shuts as every panel
// does: the card's box takes another width and the frame's one rule glides its outline there (h2_grow.h; OW 2530), the card's
// own content standing where it is (Framed::fromRight); motion off: at once
namespace
{
constexpr int kLeftRows = 6;
constexpr float kLeftW = 240, kLeftMost = 1.25f; // (u; the most it widens for a long name, of its own width: past that the name goes on under itself, OW 2226)
constexpr double kDrawerWay = 1.0; // (s: longer than the outline's way shut - h2_grow.h's hold and glide)
// (kSectLb: THE SHARED LB DRAWER, h2_lb.h LbLook::drawers - while LB is held the drawer holds the card's actions, the LB
// drawer under the card gone; its section the first while LB is held, the part or the scan back when LB is let go. The measure
// says it to the keys and the paint in the card's rows, kCardLb)
constexpr int kSectPart = 0, kSectCargo = 1, kSectLb = 2, kSects = 3;
constexpr int kCardLb = 16;
bool CardLb(const ElementOut& e) { return (e.rows & kCardLb) != 0; }
constexpr const wchar_t* kSectWord[kSects] = {L"PART", L"CARGO", L"LB"};
struct ContextPlan
{
    bool has[kSects] = {};
    int all[kSects] = {}; // what a section holds
    int sect = -1;        // the section the open drawer shows; -1: the drawer is shut
    int rows = 0;         // ... and its rows shown (its title's line apart)
    bool Left() const { return sect >= 0; }
};
ContextPlan ContextOf(const Model& m, bool lb)
{
    ContextPlan c;
    const Target& t = m.target;
    c.all[kSectLb] = lb ? 1 : 0;
    // (the part: placed among those the game's keys step - Target::subAt; a wing too)
    c.all[kSectPart] = t.subAt.Has() && t.subCount.Has() && t.subAt.v >= 0 && t.subAt.v < t.subCount.v ? 1 : 0;
    c.all[kSectCargo] = t.scanned.Has() && t.scanned.v ? std::max(1, static_cast<int>(t.cargo.size())) : 0; // (an empty hold: its one line)
    for (int s = 0; s < kSects; ++s)
        c.has[s] = c.all[s] > 0;
    // (LB held: the card's actions first. Who speaks lies over it, drawn after it: h2_frame.h kPassAtop, OW 2578)
    c.sect = c.has[kSectLb] ? kSectLb : c.has[kSectCargo] ? kSectCargo : c.has[kSectPart] ? kSectPart : -1;
    if (c.sect >= 0)
        c.rows = std::min(c.all[c.sect], kLeftRows);
    return c;
}
// the open drawer's width: kLeftW u, or what the card's actions need in the room it has (DrawerRoom; h2_lb.h LbBandW: their names keep
// the type's floor at every HUD size)
float LeftW(Painter& p, const FrameIn& in, const Model& m, float u, const ContextPlan& plan, const LiveEnds& ends);
// its lines' sizes: a words line, a line with key chips on it (the part's title), a line's step
struct ContextSizes
{
    float px = 0, line = 0, chip = 0, pic = 0, bar = 0;
    Cap label, figure, title, does; // (does: the word beside a button's sign)
    Gaps g;
};
ContextSizes ContextSizesOf(Painter& p, float u)
{
    ContextSizes z;
    z.g = PanelGaps(p, u), z.px = kCardWordsPx * u;
    z.label = CapOf(p, kRoleMeterLabel, z.px), z.figure = CapOf(p, kRoleMeterFigure, z.px), z.title = CapOf(p, kRolePanelTitle, 18 * u), z.does = CapOf(p, kRoleMeterLabel, p.LabelPx());
    z.line = p.Base().Ceil(std::max({z.label.H(), z.figure.H(), z.title.H()}));
    z.chip = p.Base().Ceil(std::max(z.line, p.SignH())), z.pic = p.Base().Ceil(z.line + z.g.row), z.bar = roundf(10 * u);
    return z;
}
// a good's own line: its picture's room before its name, and its count after it ("x4"; one is not said)
std::wstring CountOf(const TargetCargo& g) { return g.count.Has() && g.count.v > 1 ? L"x" + std::to_wstring(g.count.v) : std::wstring(); }
float CountW(Painter& p, const ContextSizes& z, const TargetCargo& g)
{
    const std::wstring n = CountOf(g);
    return n.empty() ? 0 : WidthAs(p, kRoleMeterFigure, n, z.px) + z.g.wordNumber;
}
// THE ROOM BESIDE THE CARD for its actions while LB is held: up to where the words of who speaks reach out of the top edge (h2_edges.h SpokenReach),
// whether anyone does or not, so the drawer looks the same each time for one target and under a line that comes. No panel moves and no sign shrinks
// for it (OW 1984; 23 Dec 2026 08:01): where the words would lie over the list, it takes the place of the ship's picture for as long (true: a large
// HUD, a narrow screen), at last without its own small pictures. What is wider still lies under who speaks (OW 2578)
bool DrawerRoom(Painter& p, const FrameIn& in, const Model& m, LiveEnds& ends, float u, float W, float H, float shut, float view, float tall)
{
    float edge = 0;
    EdgeGap(*in.layout, Home::TopRight, H, edge);
    const float inset = in.lb ? in.lb->itemPad * p.GroupU() : 0; // (its buttons clear of the words)
    ends.lbRoom = {W / 2 - edge - shut - SpokenReach(in, u) + inset, tall};
    if (!(view > 0) || LbBandW(p, in, m, "card", {W, tall}) <= ends.lbRoom.list)
        return false;
    ends.lbRoom.list += view;
    return true;
}
// the pad's presses about the chosen part, from x: line 0 what steps it on and back, line 1 what drops it (Input::subNext, subPrev, subWhole): the button
// held with each (`with` false: said for all of them, PartBlock), HOLD where it is held, the button, its word (OW 2506 "One or two words at most"); drawn or only measured, its width. A button
// whose icon cannot be drawn is not said (OW 2573)
float PartPresses(Painter& p, const FrameIn& in, const Model& m, const ContextSizes& z, int line, float x, float y, bool draw, bool with)
{
    const Input& at = m.input;
    const std::pair<const Binding*, const wchar_t*> all[3] = {{&at.subNext, L"NEXT"}, {&at.subPrev, L"PREV"}, {&at.subWhole, L"WHOLE SHIP"}};
    const float start = x, cy = y + (z.chip - p.SignH()) / 2;
    for (int i = line ? 2 : 0; i < (line ? 3 : 2); ++i)
    {
        const Binding& b = *all[i].first;
        float w = 0, ww = 0;
        if (!b.glyph.Has() || !ButtonChip(p, in, m, b, 0, 0, false, w))
            continue;
        x += x > start ? z.g.column : 0;
        if (with && b.with.Has())
        {
            Binding held;
            held.glyph = b.with;
            if (ButtonChip(p, in, m, held, x, cy, draw, ww))
                x += ww + z.g.iconWord;
        }
        if (b.hold.Has() && b.hold.v)
        {
            const float hw = LbHoldW(p);
            x += hw;
            if (draw)
                LbHoldMark(p, x, cy, w, p.SignH(), hw);
        }
        if (draw)
            ButtonChip(p, in, m, b, x, cy, true, w);
        x += w + z.g.iconWord;
        if (draw)
        {
            RoleAs vo(p, kRoleMeterLabel);
            p.Word(x, y + (z.chip - z.does.H()) / 2 - z.does.top, all[i].second, p.LabelPx(), "la", 0.75f);
        }
        x += WidthAs(p, kRoleMeterLabel, all[i].second, p.LabelPx());
    }
    return x - start;
}
// ... all of them in `rows` lines (NEXT and PREV on one, WHOLE SHIP under it), their width. One button held with every one of them (LB's layer) stands once,
// in the middle of their left, a bracket from it round the lines: it is all theirs
float PartBlock(Painter& p, const FrameIn& in, const Model& m, const ContextSizes& z, int rows, float x, float y, bool draw)
{
    const Fact<int>* with = nullptr;
    bool one = true;
    for (const Binding* b : {&m.input.subNext, &m.input.subPrev, &m.input.subWhole})
        if (b->glyph.Has())
            one = one && b->with.Has() && (!with || *with == b->with), with = &b->with;
    const float step = z.chip + z.g.row, high = (rows - 1) * step + z.chip;
    float w = 0, at = x;
    Binding held;
    if (one && with)
        held.glyph = *with;
    if (one = one && with && ButtonChip(p, in, m, held, x, y + (high - p.SignH()) / 2, draw, w); one)
    {
        const float g = z.g.iconWord, bx = x + w + g, t = 0.12f * p.SignH();
        if (draw)
            p.Line({{bx + g, y + t}, {bx, y + t}, {bx, y + high - t}, {bx + g, y + high - t}}, 1.2f, kFamKeyGrey, 0.9f);
        at = bx + 2 * g;
    }
    float most = 0;
    for (int i = 0; i < rows; ++i)
        most = std::max(most, PartPresses(p, in, m, z, i, at, y + i * step, draw, !one));
    return at - x + most;
}
float LeftW(Painter& p, const FrameIn& in, const Model& m, float u, const ContextPlan& plan, const LiveEnds& ends)
{
    const float w = roundf(kLeftW * u);
    if (plan.sect == kSectPart)
    {
        const ContextSizes z = ContextSizesOf(p, u);
        return std::max(w, ceilf(2 * z.g.inset + PartBlock(p, in, m, z, 2, 0, 0, false)) + 2);
    }
    if (plan.sect == kSectLb)
        return LbBandW(p, in, m, "card", ends.lbRoom);
    if (plan.sect != kSectCargo)
        return w;
    const ContextSizes z = ContextSizesOf(p, u);
    float most = w;
    for (const TargetCargo& g : m.target.cargo) // (whichever of them stand: no width of its own for the rest)
        if (g.name.Has())
            most = std::max(most, ceilf(2 * z.g.inset + z.pic + z.g.iconWord + WidthAs(p, kRoleMeterLabel, Upper(g.name.v), z.px) + CountW(p, z, g)) + 2);
    return std::min(most, roundf(kLeftMost * kLeftW * u));
}
void ContextKeys(const Model& m, bool lb, Hash& k)
{
    const ContextPlan c = ContextOf(m, lb);
    LbBandKeys(m, k);
    const Target& t = m.target;
    k.I(c.sect).Fact(t.sub).Fact(t.subName).Fact(t.scanned).I(static_cast<int64_t>(t.cargo.size()));
    if (c.has[kSectPart])
    {
        k.Fact(t.subAt).Fact(t.subCount).Fact(t.subHealth);
        for (const Binding* b : {&m.input.subPrev, &m.input.subNext, &m.input.subWhole})
            k.Fact(b->glyph).Fact(b->key).Fact(b->hold).Fact(b->with);
    }
    for (const TargetCargo& g : t.cargo)
        k.Fact(g.name).Fact(g.count).Fact(g.pic);
}
// the open drawer's section from `y` down between x0 and x1 (the content's ends)
void ContextSect(Ctx& c, const ContextPlan& plan, const ContextSizes& z, const std::vector<P>& outline, float x0, float x1, float y, float foot)
{
    const int s = plan.sect;
    Painter& p = c.p;
    const Target& t = c.m.target;
    const float u = c.u, in = z.g.inset;
    auto ends = [&](float y0, float h, float& l, float& r) { l = p.KeepIn(outline, x0, y0, y0 + h, in, 1), r = p.KeepIn(outline, x1, y0, y0 + h, in, -1); };
    auto word = [&](int role, const Cap& cap, float x, float y0, float h, const std::wstring& s2, float px, const char* anchor, float tier) {
        RoleAs vo(p, role);
        return p.Word(x, y0 + (h - cap.H()) / 2 - cap.top, s2, px, anchor, tier);
    };
    auto bar = [&](float xa, float xb, float y0, float h, float value, int fam, int n) {
        const std::vector<std::vector<P>> cells = BarCells(xa, y0, xb, h, n, 2 * u, p.LookOf().cellSlant * u * h / (kCardBarH * u));
        for (int i = 0; i < static_cast<int>(cells.size()); ++i)
        {
            const std::vector<P>& cl = cells[static_cast<size_t>(i)];
            p.CellBed(cl);
            p.CellOf({cl}, cl, fam, false, p.Out().v[kLLight]);
            const float aa = std::max(0.0f, std::min(1.0f, value * n - static_cast<float>(i)));
            if (aa > 0)
                p.SmallCell(cl, fam, p.Out().v[kLCells], aa);
        }
    };
    float l = 0, r = 0;
    // what steps the part on and back and drops it, from the right end `kx`: the model's bindings (Input::subNext, subPrev, subWhole - a
    // key's name, or a pad's button; none stated: no chip), each with its word (OW 2506 "minimal text that instructs what the prompts do.
    // One or two words at most"). Items `from`..`to` of them (right to left), drawn or only measured: the width they take
    const Binding* const keys[3] = {&c.m.input.subNext, &c.m.input.subPrev, &c.m.input.subWhole};
    constexpr const wchar_t* kDoes[3] = {L"NEXT", L"PREV", L"WHOLE SHIP"};
    // (a pad button only ever as its pad icon - the maintainer, OW 2573: "dpad left and dpad right MUST always appear as their
    // appropriate icon", never a keycap with DL / DR: one whose icon cannot be drawn - its pad's family unknown, the setting off - is
    // not drawn, nor its word; a key of the keyboard as its keycap)
    auto drawable = [&](int i, float& w) {
        if (!keys[i])
            return false;
        bool unknown = false;
        if (KeyWord(*keys[i], unknown).empty())
            return false;
        if (keys[i]->glyph.Has())
            return ButtonChip(p, c.in, c.m, *keys[i], 0, 0, false, w);
        w = ChipW(p, c.in, c.m, *keys[i]);
        return true;
    };
    auto prompts = [&](float kx, float py, float h, int from, int to, bool draw) {
        const float cy = py + (h - p.SignH()) / 2, start = kx;
        float gap = 0;
        for (int i = from; i <= to; ++i)
        {
            float w = 0;
            if (!drawable(i, w))
                continue;
            kx -= gap;
            if (kDoes[i])
                kx -= (draw ? word(kRoleMeterLabel, z.does, kx, py, h, kDoes[i], p.LabelPx(), "ra", 0.75f) : WidthAs(p, kRoleMeterLabel, kDoes[i], p.LabelPx())) +
                      z.g.iconWord;
            kx -= w;
            if (draw && !ButtonChip(p, c.in, c.m, *keys[i], kx, cy, true, w))
            {
                bool unknown = false;
                VoiceAs vo(p, kBody);
                p.Chip(kx, cy, KeyWord(*keys[i], unknown), kFamKeyGrey); // (a key's keycap only: drawable)
            }
            gap = i == 1 ? z.g.column : z.g.iconWord;
        }
        return start - kx;
    };
    if (s == kSectPart)
    {
        // (the part's lines stand one under another: which of how many, its name, its health, its keys)
        const Fact<float>& health = t.subHealth;
        const float step = z.line + z.g.row;
        wchar_t of[32];
        swprintf(of, 32, L"%d / %d", t.subAt.v + 1, t.subCount.v);
        ends(y, z.line, l, r);
        const float tx = l + word(kRolePanelTitle, z.title, l, y, z.line, kSectWord[s], 18 * u, "la", 0.75f);
        word(kRoleMeterFigure, z.figure, tx + z.g.wordNumber, y, z.line, of, z.px, "la", 0.75f);
        y += step;
        ends(y, z.line, l, r);
        {
            RoleAs vo(p, kRoleMeterLabel);
            word(kRoleMeterLabel, z.label, l, y, z.line, p.Fit(t.subName.Has() ? Upper(t.subName.v) : std::wstring(L"PART"), z.px, r - l), z.px, "la", 1);
        }
        y += step;
        ends(y, z.line, l, r);
        if (health.Has())
        {
            const float pw = word(kRoleMeterFigure, z.figure, r, y, z.line, Pct(health.v), z.px, "ra", 1);
            bar(l, r - std::max(pw, WidthAs(p, kRoleMeterFigure, L"100%", z.px)) - z.g.wordNumber, y + (z.line - z.bar) / 2, z.bar, health.v,
                health.v <= 0.25f ? kFamGroup : kFamHull, 10);
        }
        y += step + z.g.row;
        ends(y, z.chip, l, r);
        // (a pad's: PartBlock)
        if (keys[0]->glyph.Has() || keys[1]->glyph.Has() || keys[2]->glyph.Has())
        {
            // (the ship whole again where the card has the height for it)
            const int rows = y + 2 * z.chip + z.g.row <= foot ? 2 : y + z.chip <= foot ? 1 : 0;
            ends(y, rows > 1 ? 2 * z.chip + z.g.row : z.chip, l, r);
            if (rows)
                PartBlock(p, c.in, c.m, z, rows, l, y, true);
            return;
        }
        // (the keys on one line while they fit between the drawer's ends; else PREV on one, NEXT under it - the
        // drawer's height has the room: its six goods' rows; the maintainer, 21 Dec 2026: the keyboard's SHIFT S PREV CTRL S NEXT ran
        // out of the drawer at 1920x1080)
        if (prompts(r, y, z.chip, 0, 1, false) <= r - l)
            prompts(r, y, z.chip, 0, 1, true);
        else
        {
            prompts(r, y, z.chip, 1, 1, true);
            y += z.chip + z.g.row;
            ends(y, z.chip, l, r);
            prompts(r, y, z.chip, 0, 0, true);
        }
        return;
    }
    // the scan: its title's line with how many more there are, then each good - its picture, its name whole, on more lines where it needs them,
    // how many at its first line's end -, as many as the drawer's lines hold
    ends(y, z.line, l, r);
    word(kRolePanelTitle, z.title, l, y, z.line, kSectWord[s], 18 * u, "la", 0.75f);
    const float step = z.line + z.g.row, titleY = y;
    y += step;
    size_t said = 0;
    for (int line = 0; line < kLeftRows && said < t.cargo.size(); ++said)
    {
        const TargetCargo& g = t.cargo[said];
        const Picture* const pic = g.pic.Has() ? PictureOf(c.in, g.pic.v) : nullptr;
        float x0s = 0, x1s = 0;
        ends(y, z.line, x0s, x1s);
        const float in0 = pic ? z.pic + z.g.iconWord : 0, room = x1s - x0s - in0;
        std::vector<std::wstring> name;
        {
            RoleAs vo(p, kRoleMeterLabel);
            name = WordLines(p, {kRoleMeterLabel}, g.name.Has() ? Upper(g.name.v) : std::wstring(), z.px, room - CountW(p, z, g), room);
        }
        if (line + static_cast<int>(std::max<size_t>(1, name.size())) > kLeftRows)
            break;
        if (pic)
            p.Item(g.pic.v, pic, x0s + z.pic / 2, y + z.line / 2, z.pic);
        if (const std::wstring n = CountOf(g); !n.empty())
            word(kRoleMeterFigure, z.figure, x1s, y, z.line, n, z.px, "ra", 1);
        for (size_t i = 0; i < std::max<size_t>(1, name.size()); ++i, ++line, y += step)
            if (i < name.size())
                word(kRoleMeterLabel, z.label, x0s + in0, y, z.line, name[i], z.px, "la", 1);
    }
    if (t.cargo.empty())
        ends(y, z.line, l, r), word(kRoleMeterLabel, z.label, l, y, z.line, L"HOLD EMPTY", z.px, "la", 0.75f);
    if (said < t.cargo.size())
        ends(titleY, z.line, l, r), word(kRoleMeterFigure, z.figure, r, titleY, z.line, L"+" + std::to_wstring(t.cargo.size() - said) + L" MORE", z.px, "ra", 0.75f);
}
// the open drawer in the card's kept block: its section from the top, a line between it and the card's own content
void PaintContext(Ctx& c, const ContextPlan& plan, float x0, float y0, float x1, float y1)
{
    Painter& p = c.p;
    const ContextSizes z = ContextSizesOf(p, c.u);
    const std::vector<P> outline = p.Outline(x0, y0, x1, y1);
    const float xs = x0 + LeftW(p, c.in, c.m, c.u, plan, EndsOf(c.e));
    const InDrawer held(p.Out());
    c.e.holds = 1 + static_cast<uint64_t>(plan.sect); // (what it shows, one after the other: they cross)
    p.Line({{xs, y0 + z.g.inset}, {xs, y1 - z.g.inset}}, 1.0f, kFamIce, 0.35f);
    if (plan.sect == kSectLb) // (the card's actions: the shared drawer's band, h2_lb.h LbBand)
        return LbBand(c, "card", x0, y0, xs, y1, EndsOf(c.e).lbRoom);
    ContextSect(c, plan, z, outline, x0 + z.g.inset, xs - z.g.inset, y0 + z.g.inset, y1 - z.g.row);
}
} // namespace

// ITS ROWS are its own at every HUD size (OW 2114-2117; hudspace\sizes\study.md R3): of the `rows` asked, 5 at most; `lay` their
// layout in, the whole card's, and out
namespace
{
int CardFits(Painter& p, float u, int rows, const CardWordLines& lines, CardRows& lay)
{
    const int show = rows <= 0 ? 5 : std::min(rows, 5);
    if (show < 5 || lines.name + lines.faction > 2)
        lay = CardLayout(p, u, show, lines);
    return show;
}
} // namespace

// (its name and its faction each on two lines, or its list of actions whole)
float TallCard(const Model&, const FrameIn&, Painter& p, float u) { return std::max(CardLayout(p, u, 5, {2, 2}).H, LbCardTall(p)) + p.Reach(1) + p.Reach(3); }

Size MeasureCard(const Model& m, const Row& row, ElementOut& e, const FrameIn& in, Painter& p, float u, float, float W, float H, int rows)
{
    Size s;
    const CardRows lay = CardLayout(p, u); // (first: its type made while it is not shown, h2_kinds.h KindFns::measure)
    if (m.target.id.IsNone())
    {
        s.none = "no target";
        return s;
    }
    // (its width the whole card's rows' - the rows left out are none of its widest; the wire view beside them, past its row's
    // width, as tall as the rows shown)
    CardRows shown = lay;
    const float wide = CardWidth(m, row, e, in, p, u, lay); // (first: it makes the name's and the faction's lines)
    const int show = CardFits(p, u, rows, e.noneKnown ? CardWordLines() : LinesNow(e), shown);
    bool view = (rows <= 0 || rows >= kCardWithView) && (WireRoom(m, in) || LootPicture(m, in));
    const bool lb = LbBandW(p, in, m, "card") > 0; // (the shared drawer's: LB held, the card's actions in its drawer)
    const float viewW = view ? CardViewRoom(shown) : 0, bare = wide + p.Reach(0) + p.Reach(2);
    if (lb && DrawerRoom(p, in, m, EndsOf(e), u, W, H, bare + viewW, viewW, shown.H))
        view = false;
    s.w = bare + (view ? viewW : 0);
    float high = shown.H; // (its actions' list, where that is higher: five of them, a ship with parts; the card's own words stay where they stand; a px is its rounding)
    if (lb)
        (void)LbBandW(p, in, m, "card", EndsOf(e).lbRoom, &high);
    s.h = (high > shown.H + 1 ? high : shown.H) + p.Reach(1) + p.Reach(3), s.rows = show + (view ? kCardView : 0), s.wFrom = row.w * u; // (trimmed: CardFit)
    if (lb)
        s.rows |= kCardLb;
    if (const ContextPlan plan = ContextOf(m, lb); plan.Left()) // (the drawer open to its left: so much wider, no higher)
        s.drawer = LeftW(p, in, m, u, plan, EndsOf(e)), s.w += s.drawer;
    return s;
}

// The card's blocks (h2_kinds.h KindFns::words): its chrome (the panel, the range's line, ticks and pointer, the bars'
// cells, their names) in the kept block, its name, class and faction rows (the hostile mark, the status tablet) in the words
// block, drawn after the panel and before the range's line as ever - a target switch makes only those again.
void KeysCard(const Model& m, const ElementOut& e, Hash& k, Hash& w, Hash& l)
{
    const Target& t = m.target;
    const CardWordLines lines = LinesNow(e);
    k.I(lines.name).I(lines.faction);
    w.Fact(t.id).Fact(t.name).Fact(t.cls).Fact(t.faction).Fact(t.attitude).Fact(t.level); // (whose they are: another's of the same name cross too, h2_grow.h)
    w.Fact(t.count), k.Fact(t.pic); // (loot: how many, its picture)
    NameKeys(m, w); // (the name in its standing's colour)
    k.Fact(m.weapons.reach);
    k.I(static_cast<int>(t.shield.k)).I(static_cast<int>(t.hull.k)).I(static_cast<int>(t.range.k)).I(static_cast<int>(t.closing.k));
    l.Fact(t.range).Fact(t.closing).Fact(t.shield).Fact(t.hull);
    if (SubOf(t) >= 0) // (the chosen part's breath, a step of its light; its health's colour)
        l.I(ChosenStep(m, e)), k.Fact(t.mounts[static_cast<size_t>(SubOf(t))].health);
    l.I(SubOf(t)).I(PartCamStep(m, e)); // (the part camera on its way: the view is asked for again each step, WireLook::camMove)
    ContextKeys(m, CardLb(e), k);
    if (CardLb(e) && e.kindState) // (its actions' room)
    {
        const BandRoom& r = static_cast<const LiveEnds*>(e.kindState.get())->lbRoom;
        k.F(r.list).F(r.tall);
    }
    w.I(ContextOf(m, CardLb(e)).Left() ? 1 : 0); // (the drawer open: the card's words stand past it)
}

namespace
{
// the name and faction rows (the card's words block; `c`: Ctx::Words)
void CardWords(Ctx& c)
{
    const Target& t = c.m.target;
    Painter& p = c.p;
    const float u = c.u, x0 = c.e.x0 + p.Reach(0), y0 = c.e.y0 + p.Reach(1), x1 = c.e.x1 - p.Reach(2), y1 = c.e.y1 - p.Reach(3);
    const bool hostile = t.attitude.Has() && t.attitude.v == kHostile;
    const CardRows lay = CardLayout(p, u, CardRowsOf(c.e), LinesNow(c.e));
    const LiveEnds& ends = EndsOf(c.e); // (the name's and the faction's lines, as the measure made them: CardWidth)
    // (the drawer open to the card's left: the card's own words start past it)
    const float in = PanelGaps(p, u).inset, cx1 = x1 - in;
    const float cx0 = x0 + in + (CardHasView(c.e) ? CardViewRoom(lay) : 0) + (ContextOf(c.m, CardLb(c.e)).Left() ? LeftW(p, c.in, c.m, u, ContextOf(c.m, CardLb(c.e)), EndsOf(c.e)) : 0);
    // (the first line's baseline of each; its further lines a step down each)
    const float footA = y0 + lay.Foot(0), footB = y0 + lay.Foot(1) - lay.ext;
    const std::vector<P> outline = p.Outline(x0, y0, x1, y1);
    {
        std::wstring cls = Said(c, t.cls, "target.cls", true);
        if (t.level.Has())
            cls += (cls.empty() ? L"LV " : L" \x00B7 LV ") + std::to_wstring(t.level.v);
        else if (t.level.IsUnknown())
            c.Unknown("target.level");
        if (t.count.Has()) // (loot: how many; as CardClass)
            cls += (cls.empty() ? L"" : L" \x00B7 ") + std::to_wstring(t.count.v);
        // (the roles' voices: type_scheme.tsv "Target card: name" Loud, "class line" Quiet, "faction" Body)
        // the name row: the name from the left (off the top-left cut), the class line to the right, one baseline
        const float capA = y0 + lay.top[0];
        const float nx = p.KeepIn(outline, cx0, capA, footA, in, 1), clx = p.KeepIn(outline, cx1, capA, footA, in, -1);
        float clsW = 0;
        if (!cls.empty())
        {
            RoleAs vo(p, kRoleCardClass);
            clsW = p.Width(cls, 20 * u) + PanelGaps(p, u).wordNumber;
        }
        Said(c, t.name, "target.name"); // (an unknown one named)
        if (t.name.IsUnknown()) // (its part: the name's room on its row, a capital high)
            c.UnknownAt("target.name", {kPartName, nx, footA - lay.name.H(), clx - clsW, footA, kFamIce, "NAME"});
        const float nameTop = footA - lay.name.foot;
        float nameInk = footA, nt = 0, nb = 0; // (the name's lowest ink; none: its baseline)
        if (t.name.Has())
        {
            RoleAs vo(p, kRoleCardName);
            for (size_t i = 0; i < ends.name.size(); ++i)
            {
                const float top = nameTop + lay.step[0] * static_cast<float>(i);
                NameWord(p, c.m, t.attitude, t.name, nx, top, ends.name[i], 31 * u, "la");
                if (p.InkRows(ends.name[i], 31 * u, nt, nb))
                    nameInk = roundf(top) + nb; // (Word's line top)
            }
        }
        if (!cls.empty())
        {
            RoleAs vo(p, kRoleCardClass);
            p.Word(clx + EndBearing(p, kRoleCardClass, cls, 20 * u), footA - lay.cls.foot, cls, 20 * u, "ra", 0.75f);
        }
        // the faction row: the hostile mark (7 u, its point 7.7 u right) and the faction from the content's left, the status
        // tablet after the faction, all on the row's baseline (the mark on the faction's capital's middle)
        if (hostile)
            p.Mark(cx0, footB - lay.fac.H() / 2, 7 * u);
        float fw = 0; // (its first line's width: the tablet stands after it)
        RoleAs fvo(p, kRoleCardFaction);
        Said(c, t.faction, "target.faction", true); // (an unknown one named)
        {
            for (size_t i = 0; t.faction.Has() && i < ends.faction.size(); ++i)
            {
                fw = i ? fw : p.Width(ends.faction[i], 21 * u);
                p.Word(cx0 + 15 * u, footB - lay.fac.foot + lay.step[1] * static_cast<float>(i), ends.faction[i], 21 * u, "la");
            }
            if (t.faction.IsUnknown()) // (its part: a faction's room before the status tablet)
                c.UnknownAt("target.faction", {kPartName, cx0 + 15 * u, footB - lay.fac.H(), cx0 + 15 * u + p.Width(L"FACTION", 21 * u), footB, kFamIce, "FACTION"});
        }
        if (t.attitude.IsUnknown())
            c.Unknown("target.attitude");
        if (t.attitude.Has())
        {
            RoleAs vo(p, kRoleStatus);
            const std::wstring st = StandingWord(t.attitude.v);
            // its lines as far from its letters as each other (OW 4 Dec 20:47), never nearer the name's ink above than the
            // word (a house's taller name)
            Look look = p.LookOf(); // (its standing's colour; HOSTILE keeps the tint: h2_model.h TagRgb, keyed by NameKeys)
            TagRgb(c.m, t.attitude, look.tint);
            Painter q = p.With(look);
            q.Status(cx0 + 29 * u + fw, footB - lay.st.foot, st, 21 * u, false, nameInk);
            if (!q.ok)
                p.ok = false, p.why = q.why;
        }
    }
}
} // namespace

void PaintCard(Ctx& c)
{
    const Target& t = c.m.target;
    Painter& p = c.p;
    const float u = c.u, xo = c.e.x0 + p.Reach(0), y0 = c.e.y0 + p.Reach(1), x1 = c.e.x1 - p.Reach(2);
    // the rows (CardLayout) from the outline's top; the content's ends `in` inside the outline's sides (cx0, cx1), a row's
    // end word moved further in off a cut corner (KeepIn: its ink's rows); each words row's voices on its baseline (the
    // name and faction rows: CardWords)
    const int shown = CardRowsOf(c.e);
    const CardRows lay = CardLayout(p, u, shown, LinesNow(c.e));
    const ContextPlan plan = ContextOf(c.m, CardLb(c.e));
    // (the drawer open to the card's left: the card's own content starts past it (x0; the outline from xo))
    const float x0 = xo + (plan.Left() ? LeftW(p, c.in, c.m, u, plan, EndsOf(c.e)) : 0), y1 = c.e.y1 - p.Reach(3);
    const bool line = CardShows(shown, 2), bars = CardShows(shown, kCardBar[0]);
    const bool view = CardHasView(c.e);
    const float wpx = kCardWordsPx * u, in = PanelGaps(p, u).inset, cx0 = x0 + in + (view ? CardViewRoom(lay) : 0), cx1 = x1 - in;
    const float footB = y0 + lay.Foot(1) - lay.ext;
    const float foot = y0 + lay.Foot(kCardSay);
    const float wyL = floorf(foot - lay.lb), wyF = floorf(foot - lay.fb), inkTop = std::min(wyL + lay.lt, wyF + lay.ft);
    LiveEnds& ends = EndsOf(c.e);
    if (c.chrome)
    {
        const std::vector<P> outline = p.Outline(xo, y0, x1, y1); // (the live words' ends kept, LiveEnds)
        // (the right end words set by their ink's end: HULL, the closing rate's "m/s")
        ends.x[0] = p.KeepIn(outline, cx0, inkTop, foot, in, 1);
        ends.x[1] = p.KeepIn(outline, cx1, inkTop, foot, in, -1) + EndBearing(p, kRoleMeterLabel, L"HULL", wpx);
        ends.x[2] = cx1 + EndBearing(p, kRoleCardRate, L"m/s", 23 * u);
        ends.x[3] = CardCol(p, u); // (the closing rate's column, the trim's)
    }
    const float wl = ends.x[0], wr = ends.x[1], rateX = ends.x[2], colW = ends.x[3];
    // (the bars' tops; no shield (none: not mounted, or its generator shot off): the hull's bar centred across both rows, the
    // maintainer, 18 Dec 22:47, OW 2214: "the health bar can take a centered position between the two rows")
    const bool noShield = c.m.target.shield.IsNone();
    const float by0 = y0 + lay.top[kCardBar[0]], by1 = y0 + lay.top[kCardBar[1]];
    const float by[2] = {by0, noShield ? (by0 + by1) / 2 : by1};
    const float yb = y0 + lay.top[2] + kCardPointer * u, xl = cx0 + kCardReach * u, xr = cx1 - kCardReach * u;
    const bool reachOk = c.m.weapons.reach.Has() && c.m.weapons.reach.v > 0;
    const float reach = reachOk ? c.m.weapons.reach.v : 1000.0f; // (unread: the line's scale 1 km, no reach drawn)
    auto X = [&](float mtr) { return xl + (xr - xl) * std::min(1.0f, std::max(0.0f, mtr / (2 * reach))); };
    if (c.chrome)
    {
        p.HousePanel(xo, y0, x1, y1);
        // (the card stands at the screen's right and its drawer opens to its left: its own content stays where it is, the
        // drawer comes out from under the outline's left edge on its way - h2_grow.h's one rule, Framed::fromRight. Only
        // while the drawer is open and for its way shut: a card that takes another width for its words grows as it did)
        if (ends.drawer != plan.Left())
            ends.drawer = plan.Left(), ends.drawerAt = c.m.given.t;
        if (!p.Out().frames.empty() && (plan.Left() || c.m.given.t - ends.drawerAt < kDrawerWay))
            p.Out().frames.back().fromRight = true;
    }
    if (view)
    {
        // (another target's picture crosses with the last one's as its words and figures do: h2_grow.h)
        std::optional<InDrawer> face;
        if (c.chrome)
            face.emplace(p.Out(), &Lists::face), c.e.whose = t.id.Has() ? t.id.v : 0;
        CardView(c, lay, x0 + in, y0 + (lay.H - CardViewSide(lay)) / 2);
        if (c.chrome)
            c.e.faceInPlace = c.e.host.empty() && !LootPicture(c.m, c.in);
    }
    else
        c.e.wire = WireLook();
    Ctx cw = c.Words(); // (its words where they were always drawn: after the panel, before the range's line)
    if (c.w)
        CardWords(cw), c.e.says = t.id.Has() ? t.id.v : 0;
    if (c.chrome)
    {
        // K1: OUR reach on the range's line - the line, its ticks and its pointer the range's scale: a range not drawn, none
        // of them (OW 4 Dec 20:55, hide unknowns everywhere)
        if (c.m.weapons.reach.IsUnknown())
            c.Unknown("weapons.reach");
        if (t.range.Has() && line)
        {
            if (reachOk)
            {
                p.Line({{X(reach), yb}, {xr, yb}}, 1.2f, kFamIce, 0.5f);
                // (its tick stands in the line's light, the line over the shield's: at whole shares their end was a white ball)
                p.Line({{xl, yb}, {X(reach), yb}}, 2.4f, kFamGroup, 0.85f, 0.5f, 0.5f);
                p.Line({{X(reach), yb - 8 * u}, {X(reach), yb + kCardTick * u}}, 2.2f, kFamGroup, 1.0f, 0.15f, 0.5f);
            }
            else
                p.Line({{xl, yb}, {xr, yb}}, 1.2f, kFamIce, 0.5f);
            for (float mm : {0.5f, 1.5f, 2.0f})
                p.Line({{X(mm * reach), yb}, {X(mm * reach), yb + 4 * u}}, 1.2f, kFamIce, 0.6f);
            p.Line({{xl, yb - 6 * u}, {xl, yb + kCardTick * u}}, 1.6f, kFamIce, 0.9f, 0.15f, 0.5f);
            if (Lists* tp = PartTemplate(c, 0)) // the range's pointer, made once at x 0
            {
                Painter q = p.With(*tp);
                q.Into({x0, y0, x1, y1});
                const float ck = 6.5f * u;
                q.Ink({{-ck, yb - 15 * u}, {ck, yb - 15 * u}, {0, yb - 3 * u}});
                if (!q.ok)
                    p.ok = false, p.why = q.why;
            }
        }
        // (the range and its rate's parts: their values' rooms, set from their right ends as the live words are)
        if (t.range.IsUnknown())
        {
            RoleAs vo(p, kRoleCardRange);
            const float rx = cx1 - colW;
            c.UnknownAt("target.range", {kPartNumber, rx - p.Width(L"000m", 23 * u), footB - lay.rng.H(), rx, footB, kFamIce, "RANGE"});
        }
        if (t.closing.IsUnknown())
        {
            RoleAs vo(p, kRoleCardRate);
            c.UnknownAt("target.closing", {kPartNumber, rateX - p.Width(L"00 m/s", 23 * u), footB - lay.rate.H(), rateX, footB, kFamIce, "RANGE"});
        }
    }
    // live: the range and the closing rate, the pointer, the bars' lit runs (an unknown value: no word, its slot kept, so
    // the slots after it keep theirs)
    if (t.closing.Has())
    {
        RoleAs vo(p, kRoleCardRate);
        wchar_t b[24];
        swprintf(b, 24, L"%d m/s", static_cast<int>(fabsf(t.closing.v) + 0.5f));
        c.Live(rateX, footB - lay.rate.foot, b, 23 * u, "ra");
    }
    else if (t.closing.IsUnknown())
        c.Live(rateX, footB - lay.rate.foot, L"", 23 * u, "ra");
    if (t.range.Has())
    {
        {
            RoleAs vo(p, kRoleCardRange);
            c.Live(cx1 - colW, footB - lay.rng.foot, Dist(t.range.v), 23 * u, "ra");
        }
        if (line)
            PartAt(c, 0, X(t.range.v), 0);
    }
    else if (t.range.IsUnknown())
        c.Live(cx1 - colW, footB - lay.rng.foot, L"", 23 * u, "ra");
    // K1's trend (hud2_presets.md 3.3, "a bar to where it will be in 3 s"; px4_panels.cpp's K1): a white-hot bar from the
    // pointer to where the range stands in kTrendSec at its closing rate, an arrow head there - white against the reach's
    // yellow (the maintainer, 4 Dec 18:50: "that different color ... would help make it readable"); its own slot, made again
    // when either end moves a quarter pixel; no closing rate, or under 2 u of travel: none
    {
        const bool has = line && t.range.Has() && t.closing.Has();
        const float xc = has ? X(t.range.v) : 0, xg = has ? X(t.range.v - kTrendSec * t.closing.v) : 0;
        const bool draw = has && fabsf(xg - xc) > 2 * u;
        Hash h;
        h.I(0x6B31).I(static_cast<int64_t>(lroundf(xc * 4))).I(static_cast<int64_t>(lroundf(xg * 4))).F(yb).I(static_cast<int64_t>(c.lookKey));
        Lists* out = c.Own(draw ? h.h : 1);
        if (out && draw)
        {
            Painter q = p.With(*out);
            q.Into({x0, y0, x1, y1});
            q.InkLine({{xc, yb - 9 * u}, {xg, yb - 9 * u}}, 3.0f);
            if (!q.ok)
                p.ok = false, p.why = q.why;
        }
        // (its head: painted once a way it points, standing at its slot's pose)
        const float sg = xg > xc ? 1.0f : -1.0f;
        Lists* head = c.Own(draw ? Hash().I(0x6B32).I(xg > xc).F(u).I(static_cast<int64_t>(c.lookKey)).h : 1, 1, draw ? Pose::At({xg, yb - 9 * u}) : Pose());
        if (head && draw)
        {
            Painter q = p.With(*head);
            q.Into({x0 - xg, y0 - yb + 9 * u, x1 - xg, y1 - yb + 9 * u});
            q.Ink({{sg * 7 * u, 0}, {0, -5.5f * u}, {0, 5.5f * u}});
            if (!q.ok)
                p.ok = false, p.why = q.why;
        }
    }
    using Cells = std::vector<std::vector<P>>;
    // the bars, the shield's over the hull's: each the content's width, its outer cells' edges on the content's ends less a lit
    // cell's halo (Painter::kCellLight: its light keeps the inset as the words' ink does; a cell keeps half its 3 u gap each
    // side; a house's slant leans its top edge right); no shield: no shield bar (its slot kept, empty)
    const float sl = p.LookOf().cellSlant * u, cg = 3 * u, bx0 = cx0 + Painter::kCellLight * u, bx1 = cx1 - Painter::kCellLight * u;
    static const char* const kFact[2] = {"target.shield", "target.hull"};
    static const char* const kShort[2] = {"SHIELD", "HULL"};
    const int kFam[2] = {kFamShield, kFamHull};
    for (int k = 0; k < 2; ++k)
    {
        const Fact<float>& v = k ? t.hull : t.shield;
        if (bars)
        {
            const Cells cells = c.chrome && !(k == 0 && noShield) ? BarCells(bx0 - cg / 2, by[k], bx1 + cg / 2 - sl, kCardBarH * u, 10, cg, sl) : Cells();
            CellPattern pat; // (the target's own equipment's: h2_barlook.h)
            const bool worn = !cells.empty() && v.Has() && BarPattern(c, k, k ? t.hullKey : t.shieldKey, cells[0], "the target", pat);
            PatternAs as(p, worn ? &pat : nullptr);
            Meter(c, k, cells, false, kFam[k], v, kFact[k], LowKey(t.id.Has() ? t.id.v : 0, k == 1, kLowTarget));
        }
        if (bars && c.chrome && v.IsUnknown()) // (a bar's part: its cells' box)
            c.UnknownAt(kFact[k], {kPartBar, bx0, by[k], bx1, by[k] + kCardBarH * u, kFam[k], kShort[k]});
    }
    // the words row under them, as before the bars were stacked (the maintainer, OW 2213: "Keep the text of Shield and Hull
    // percentage in one row, as before"): "SHIELD 30%" left, "74% HULL" right, the names kept, the values live (none or
    // unknown: neither)
    if (c.chrome && plan.Left())
        PaintContext(c, plan, xo, y0, x1, y1);
    if (t.shield.Has())
    {
        float lw = 0;
        {
            RoleAs vo(p, kRoleMeterLabel);
            if (c.chrome)
                p.Word(wl, wyL, L"SHIELD", wpx, "la");
            lw = p.Width(L"SHIELD ", wpx);
        }
        RoleAs vo(p, kRoleMeterFigure);
        c.Live(wl + lw, wyF, Pct(t.shield.v), wpx, "la");
    }
    if (t.hull.Has())
    {
        float lw = 0;
        {
            RoleAs vo(p, kRoleMeterLabel);
            if (c.chrome)
                p.Word(wr, wyL, L"HULL", wpx, "ra");
            lw = p.Width(L" HULL", wpx);
        }
        RoleAs vo(p, kRoleMeterFigure);
        c.Live(wr - lw, wyF, Pct(t.hull.v), wpx, "ra");
    }
    // (the chosen part's breath over the view: a slot of its own, the card's last, there only while a part is chosen - so
    // the slots before it are the same card's with and without)
    if (view && SubOf(t) >= 0)
        ChosenPulse(c, lay, x0 + in, y0 + (lay.H - CardViewSide(lay)) / 2, x0, y0, x1, y1);
}
} // namespace h2
