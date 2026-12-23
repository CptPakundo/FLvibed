// HUD 2's new painter (HUD2CORE; design.md section 2): the HoloHUD look's named parts (r10's PX4, README_r10.md section 1)
// drawn as few vertices that stay on the graphics card. The old kit (holo_panel.cpp) sampled every blur at stations on the
// CPU, every frame; here a blur across a line is a row of ONE texture the renderer makes (Atlas: the profiles, the words'
// glyphs and their dark stroke, the install's pictures), and a line is a strip of quads whose texture coordinate is the
// distance across it - exact, because that distance is affine over each quad. The numbers are PX4's (holo10.py VAR['PX4'],
// as holo_panel.cpp names them): Look, one table.
// Every length is in the panels' unit u (the screen's H / 1080 x the set's lift): nothing here tests a screen's size.
// Pure: no game, no device, no clock; tools\test\module_lint.py holds it (BENCH_CORE).
#pragma once
#include "game/fontraster.h"
#include "game/glyphset.h"
#include "game/signsize.h"
#include "game/letters.h" // (which face draws a letter this one lacks: Atlas::RunOf)
#include "h2_drawer.h"    // (a panel's outline with its drawer's steps: HousePanel)
#include "h2_light.h"     // (the light map: what a light list wears)
#include "h2_onebase.h"   // (the one base 1920x1080 and its scale: SceneType::base)
#include "h2_typefaces.h" // (the type scheme's five voices: Voice)
#include "h2_wash.h"      // (the wash-out guard: Wash, NavyK)

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <deque>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace h2
{
// The vertex every list holds: Direct3D 8's pre-transformed XYZRHW | DIFFUSE | TEX1 (28 B), in screen pixels (the back end
// shifts by half a pixel). Lists are triangle lists: two lists side by side draw as one.
struct V
{
    float x, y, z, rhw;
    uint32_t col; // 0xAARRGGBB
    float u, v;
};
// The lists, drawn in this order, each MODULATE(atlas, diffuse); `adds` ones SRCALPHA / ONE, the rest SRCALPHA / INVSRCALPHA.
enum Layer : int
{
    kLDim = 0, // the bodies' dim, the dark under lines
    kLLight,   // frames, raster, emitters (added)
    kLBed,     // the cells' dark beds
    kLCells,   // cells (added)
    kLInk,     // white-hot inks, marks, pictures
    kLModel,   // the threats' models: its texture is their own (h2_modelpics.h Sheet), never the atlas
    kLGlow,    // the words' glow (added)
    kLStroke,  // the words' dark stroke
    kLWords,   // the words
    kLayers
};
inline bool LayerAdds(int l) { return l == kLLight || l == kLCells || l == kLGlow; }
inline bool LightLayer(int l) { return l == kLLight || l == kLCells; } // (drawn through the light map, h2_light.h; the words' glow holds still)
inline const char* LayerName(int l)
{
    static constexpr const char* k[kLayers] = {"dim", "light", "bed", "cells", "ink", "model", "glow", "stroke", "words"};
    return l >= 0 && l < kLayers ? k[l] : "?";
}
// An outline as it stands in a list: its box (px), how far its ornaments reach past its right edge and its foot, its vertices' runs, so
// it is drawn at another size without being painted again (h2_grow.h). `whole`: it is the whole of an element that places itself (its box
// the screen: the goals, the subtitles); `middle`: what it holds is centred in it (the subtitles); `fromRight`: what it holds stands with
// its right edge, so more of it comes out from under its left one (the target card, whose drawer opens to its left); `head`: its rows come and go under a
// head of this height, so the head goes with its top edge and the rows with its foot (the contact list, its newest first; 0: all of it
// goes with its top edge)
struct Framed
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0, right = 0, foot = 0, head = 0;
    // what it holds right of this x (px, as painted; 0: none) goes with its right edge while the panel's width glides - a list's
    // ranges and marks at the row's end, so words are never cut by the outline nor left behind it (h2_grow.h)
    // ... over `headY` (its header) right of `headColumn` (0: `column`)
    float column = 0, headColumn = 0, headY = 0;
    bool whole = false, middle = false, fromRight = false;
    // `fromTop` (with `whole`): it comes down from the screen's top edge and goes back up there - a drawer with no panel of its
    // own to come out of (the LB layer's autopilot chip, h2_lb.cpp PaintTop; h2_grow.cpp Frame::Grow)
    bool fromTop = false;
    // `fromFoot`: a drawer that opens downward (ElementDef::drawerDown): its outline grows out of its top edge, what it holds comes
    // with its foot, cut at that edge, and it shuts the same way
    bool fromFoot = false;
    // ... on the way what it holds stands until its outline's foot is there, `slack` px under that at rest; under the edge it comes out of
    // its light goes over `soft` px, so nothing is cut there at full light (0, 0: it goes with the foot, cut)
    float slack = 0, soft = 0;
    float stepX = 0, stepY = 0; // (px, 0: none; a drawer's steps, h2_drawer.h: right of the one and under the other its outline stands with its right edge and its foot)
    size_t first[kLayers] = {}, end[kLayers] = {};
};
// What stands in a panel's open drawer, as runs of its list (InDrawer). Painted without it - the drawer shuts - the panel goes on showing the
// runs it had, going back under the edge they came out from until its outline is back (h2_grow.h; OW 2530: every retract is animated)
struct DrawerRuns
{
    size_t first[kLayers] = {}, end[kLayers] = {};
    bool Any() const
    {
        for (int L = 0; L < kLayers; ++L)
            if (end[L] > first[L])
                return true;
        return false;
    }
};
// a row of a panel whose rows come and go: what it is (the same from frame to frame), and where it begins (px). What stands from there to
// the next one's beginning goes with it (h2_grow.h)
struct RowMark
{
    uint64_t id = 0;
    float y = 0;
};
struct Lists
{
    std::vector<V> v[kLayers];
    std::vector<Framed> frames; // the outlines in it (Framing), in their order
    std::vector<RowMark> rows;  // its rows, in any order (none: all of it is one)
    DrawerRuns drawer;          // what its open drawer holds; who speaks: the name and the words
    DrawerRuns face, also;      // ... what crosses by itself (ElementOut::whose): the head of who speaks, the card's ship, a key in a row, and another in a second place
    size_t scrim = 0; // the dim list's first vertices that darken the scene itself: no body, so no guard under them (h2_wash.h)
    // the light map's sheet its light layers wear (h2_light.h; -1 none: as painted), and the runs of them painted white for a
    // sheet's colour (all the rest: their own colour in that sheet's plain light)
    int sheet = -1;
    std::vector<LitSpan> lit;
    std::vector<uint16_t> of; // a line painted with it asked (Painter::SoftLine): the point of its path each vertex stands by
    void Wear(int layer, size_t from, int s, int kind) // (the layer's vertices from `from` on)
    {
        const size_t n = v[layer].size() - from;
        if (!lit.empty() && lit.back().layer == layer && lit.back().first + lit.back().count == from && lit.back().sheet == s && lit.back().kind == kind)
            lit.back().count += n;
        else if (n)
            lit.push_back({layer, from, n, s, kind});
    }
    void Clear()
    {
        scrim = 0;
        for (auto& l : v)
            l.clear();
        lit.clear(), of.clear(), frames.clear(), rows.clear(), drawer = face = also = {};
    }
    size_t Count() const
    {
        size_t n = 0;
        for (const auto& l : v)
            n += l.size();
        return n;
    }
};
// what is painted into a list while it lives is one outline of it (Lists::frames)
class Framing
{
  public:
    Framing(Lists& into, float x0, float y0, float x1, float y1, float right = 0, float foot = 0) : o_(into)
    {
        f_.x0 = x0, f_.y0 = y0, f_.x1 = x1, f_.y1 = y1, f_.right = right, f_.foot = foot;
        for (int L = 0; L < kLayers; ++L)
            f_.first[L] = o_.v[L].size();
    }
    ~Framing()
    {
        for (int L = 0; L < kLayers; ++L)
            f_.end[L] = o_.v[L].size();
        o_.frames.push_back(f_);
    }
    Framing(const Framing&) = delete;
    Framing& operator=(const Framing&) = delete;

  private:
    Lists& o_;
    Framed f_;
};

// what is painted into a panel's list while it lives stands in its open drawer (Lists::drawer; one a panel)
class InDrawer
{
  public:
    explicit InDrawer(Lists& into, DrawerRuns Lists::*runs = &Lists::drawer) : o_(into), r_(into.*runs)
    {
        for (int L = 0; L < kLayers; ++L)
            r_.first[L] = o_.v[L].size();
    }
    ~InDrawer()
    {
        for (int L = 0; L < kLayers; ++L)
            r_.end[L] = o_.v[L].size();
    }
    InDrawer(const InDrawer&) = delete;
    InDrawer& operator=(const InDrawer&) = delete;

  private:
    Lists& o_;
    DrawerRuns& r_;
};

struct P
{
    float x = 0, y = 0;
};

// ---- the look (PX4, the base; houses: unit 3)
enum Fam : int
{
    kFamFrame = 0, // the situation's frame colours
    kFamShield,
    kFamHull,
    kFamHostile,
    kFamGroup,
    kFamIce,
    kFamKeyGrey,
    kFamOwn1,     // (own 1-4: a part's own look puts its own colours in them; no colour of theirs but own 2's)
    kFamRed,      // own 2: the red of a supply or weapon that is out (the middle's)
    kFamOwn3,
    kFamOwn4,
    kFamThrottle, // the arch's inner meter (holo_fx.h kUnit18)
    kFamCalm,     // the house's calm frame in every situation (the arch's rim: arch.house.rim)
    kFamTrim,     // the house's trim (its ornaments outside the panels)
    kFamPower,    // the weapon energy (hud2_kit.h kPower: the arch's optional energy band's colour, reticle_view.cpp bP.rgb)
    kFamPaint,    // the house's second material (its ornaments painted on the trim: Pirates' oxide patches); a house that names none: the base's frame blue
    kFams,
    // plain colours (no gradient)
    kColBlack = -1,
    kColWhite = -2,
    kColTint = -3,
    kColDark = -4,
    kColGround = -6, // Dark Mode's plain ground (Look::groundRgb)
    kColGlow = -5, //the words' and icons' glow when Look::glow is set (else they glow in the frame family, kFamFrame)
};
// the families' names in every file of data (the houses', the looks')
inline constexpr const char* kFamNames[kFams] = {"frame", "shield", "hull", "hostile", "group", "ice", "keygrey", "own1", "red", "own3", "own4",
                                                 "throttle", "calm", "trim", "power", "paint"};
// WHERE A PANEL STANDS (h2_elements.h PanelSideAt: the one rule, from its box) says which version of its look's outline it
// wears (the maintainer, 10 Dec 2026 05:53): the one meant for the screen's left edge, its reflection at the right edge, the
// generic one - the same on both sides - anywhere else
enum PanelSide : int
{
    kSideGeneric = 0,
    kSideLeft,
    kSideRight,
};
// A LOOK'S FORM as data (h2_house.h: read from the house's file; the patterns plan slice 5): its panels' outlines, its
// small one (`chip`: the tooltip's plate; never a key chip, the controller's button in every house, Painter::Chip), and the ornaments round
// a panel - one set of parameters for every look, no house in code. Lengths in u.
// A corner (top-left, top-right, bottom-right, bottom-left): square; cut `dx` along its horizontal edge and `dy` along its
// vertical one (one of them 0: one point on the other edge - a trapezoid's top); rounded (radius dx, held to half the
// box's least side; Form::roundN segments); stepped (a square notch dx deep); a spur (the point thrown out: dx back along
// the top edge, ox out past the side, oy up over the top, dy down the side: the cutlass's hook)
enum CornerKind : int
{
    kCornerSquare = 0,
    kCornerCut,
    kCornerRound,
    kCornerStep,
    kCornerSpur,
};
struct Corner
{
    int kind = kCornerSquare;
    float dx = 0, dy = 0, ox = 0, oy = 0;
};
// a curve along the top or bottom edge (every point of that edge and its two corners moved by it; s 0 .. 1 across the box):
// arch -amp (1 - (2s - 1)^2) (the segmental arch); rise -amp s^pow (the eave rising to the right); eaves
// -amp |2s - 1|^pow (rising to both ends: the gate's beam); crown -amp (1 - t^2), t from 0 at
// s = 0.5^(1/pow) to 1 at each end (a rampant arch; pow 1: the arch); belly +amp sin(pi (1 - s)^pow) (a belly under the foot, deepest left of the middle; pow 1: in it);
// `n` points between the corners
enum EdgeCurve : int
{
    kCurveNone = 0,
    kCurveArch,
    kCurveRise,
    kCurveBelly,
    kCurveEaves,
    kCurveCrown,
};
// The outline: points clockwise from the top-left corner's point on the top edge (PX4's CutBox order); a raised tab on the
// top edge (tabHalf of the width each side of tabAt of it, held between the corners; tabRise up and as far along); a point on each side (sideOut out
// past it, sideHalf above and below the middle, held clear of the side's corners); under smallH u of height (0: never) the
// small corners
struct OutlineForm
{
    Corner c[4];
    int topCurve = kCurveNone, topN = 0, botCurve = kCurveNone, botN = 0;
    float topAmp = 0, topPow = 2, botAmp = 0, botPow = 1;
    float tabHalf = 0, tabRise = 0, tabAt = 0.5f;
    float sideOut = 0, sideHalf = 0;
    int roundN = 5;
    float smallH = 0;
    Corner smallC[4]; // (not `small`: a Windows header's macro)
};
// An ornament (drawn round each panel in its house's trim or another family): a line (open), a ring (closed), a fill (a
// convex shape), a circle (a ring of `seg` points, radius r, round p[0]), a disc (the same filled), a rail (the panel's
// own outline grown by r, a ring, its round corners in at most `seg` segments and its curves in `seg` points), a lens (a fill between p[0] -> p[1] and a bulge of r to its left, sin(pi s)^pow).
// A point: its anchor on the box (0 left / top, 1 the middle, 2 right / bottom) + f x the box's width / height + a u, then
// + the copy's step, then + p u (the order of the sums is the drawing's: a point given as an offset from a copy's corner
// lands where the hand-written code put it, to the bit); `curve` 1 / 2: the outline's top / bottom curve at that x added.
// Copies: `rep`, or (repEvery > 0) from the width: max(repMin, round or floor((W - repSub u) / repEvery u)) + repPlus;
// each copy i moved by i x (dx u, dy u, df of the width, dfy of the height; spread: df = 1 / (copies - 1)) and its
// strength by i x dv. `both`: each copy a second time, reflected about the box's middle. Shown on panels at least minH u tall
// and minW u wide, in the situations of `sits` (a bit per Sit; 0: every one).
enum OrnKind : int
{
    kOrnOff = 0,
    kOrnLine,
    kOrnRing,
    kOrnFill,
    kOrnCircle,
    kOrnDisc,
    kOrnRail,
    kOrnLens,
};
struct OrnPt
{
    int ax = 0, ay = 0, curve = 0;
    float fx = 0, ux = 0, fy = 0, uy = 0, px = 0, py = 0;
};
struct Orn
{
    int kind = kOrnOff, fam = 0, n = 0, seg = 12, rep = 1, repMin = 0, repPlus = 0, repRound = 1, spread = 0, sits = 0, both = 0;
    float w = 1, v = 1, r = 0, pow = 1, minH = 0, minW = 0;
    float repDx = 0, repDy = 0, repDf = 0, repDfy = 0, repDv = 0, repEvery = 0, repSub = 0;
    static constexpr int kPts = 6;
    OrnPt p[kPts];
};
// one version of a panel: its outline, its ornaments, how far they reach outside it (u: left, top, right, bottom)
struct PanelForm
{
    static constexpr int kOrns = 8;
    OutlineForm panel;
    Orn orn[kOrns];
    int orns = 0;
    float reach[4] = {0, 0, 0, 0};
};
struct HouseForm
{
    PanelForm left, generic; // (the right edge's: the left one reflected, Painter::Outline)
    OutlineForm chip;
    uint64_t key = 0; // its contents', for the blocks drawn with it (its reader sets it)
};
// the base's (PX4's cut box, no ornament)
const HouseForm& BaseForm();
// the outline of a form over a box at unit u (pure: the painter's Outline and Chip, the house files' tests)
std::vector<P> OutlineOf(const OutlineForm& f, float x0, float y0, float x1, float y1, float u);
// an ornament's points for copy `i` of a panel's box (`f` the panel's form, for a point on its curve); its strength in `v`
std::vector<P> OrnPoints(const Orn& o, const OutlineForm& f, int i, float x0, float y0, float x1, float y1, float u, float& v);
// how many copies an ornament draws on a box
int OrnCopies(const Orn& o, float x0, float x1, float u);
// points reflected about the middle of x0..x1, their order reversed (a ring keeps its winding)
std::vector<P> MirrorX(std::vector<P> pts, float x0, float x1);
// an ornament's every shape on a panel's box in a situation (none: not shown there), each with its strength
struct OrnShape
{
    std::vector<P> pts;
    float v = 0;
};
std::vector<OrnShape> OrnShapes(const Orn& o, const OutlineForm& f, int sit, float x0, float y0, float x1, float y1, float u);
// whether a version is its own reflection, on a wide and on a small box, in every situation; `why` names the part that is not
inline constexpr int kSitBits = 16; // (`sits` holds no more: h2_house.h Sit)
bool Symmetric(const PanelForm& f, std::string& why);
// A game asset's kind (Painter::Pic): which of Look::pic's sets converts it into HoloHUD. An icon or an outline (equipment,
// warning art, the own ship) is converted fully (edges at full light, fill on a ramp in wide scan rows, a bloom: OW 4 Dec
// 20:51 "Adopt it"); a portrait (a talking head) by the same conversion, softer (OW 4 Dec 23:15 "Softer
// HoloHUD": the full one turns a face harsh, lane_scratch\unit4h\pictures\p5_pic_comm_arch_before_after.png; B2's light
// head, OW 5 Dec 06:43 "Medium"); a picture in its own colours (the conservative comm head, C1's: OW 5 Dec 06:43 "only the
// outline of the comm panel gets a HoloHUD treatment, so that the original colors and the background behind the 3D
// talking head stay intact") by the plain set, PlainLook: as the game gives it
enum PicKind : int
{
    kPicAsset = 0,
    kPicPortrait,
    kPicOwn,
    kPicKinds
};
// (The five voices of the type scheme, Voice: h2_typefaces.h, the scheme's reader, included above.)
// The type roles HUD 2's panels set words in (tools\bench\type_scheme.tsv `role` rows, by name). A role - what a text is and
// where it stands - chooses its voice: its weight and its slant (Italic = Body slanted, in every house's style rows); the
// house chooses only the face (Look::type). The maintainer, 4 Dec 18:50: "italics, bold and other modifiers on the font would
// be context-sensitive, fitting the content and placement". The voices are data (Look::role, defaults the file's own, held
// equal by h2_paint_test); a host may hand others (the bench reads the file: flbench core, --role to try one)
enum Role : int
{
    kRoleCardName = 0,
    kRoleCardClass,
    kRoleCardFaction,
    kRoleStatus,
    kRoleCardRange,
    kRoleCardRate,
    kRoleMeterLabel,
    kRoleMeterFigure,
    kRolePanelTitle,
    kRoleListRow,
    kRoleListHeld,
    kRoleGroupDigit,
    kRoleGunRow,
    kRoleAmmo,
    kRoleSupplyLabel,
    kRoleSupplyCount,
    kRoleTabName,  // the contact list's filter tabs' names (h2_panels_list.cpp ListTabs)
    kRoleIconName, // the name under a button's picture (h2_iconcell.h IconCell; the maintainer, 12 Dec 19:22)
    kRoles
};
// (The tables by role below are unbounded, each asserted a row per role: a bound array would take a short list and fill
// the rest with 0 - a null name, the base's voice, no smallest of its own - and say nothing.)
// each role's name in the file (its `role` row's second cell)
constexpr const char* kRoleNames[] = {
    "Target card: name",         "Target card: class line",   "Target card: faction", "Status / warning word",
    "Target card: range",        "Target card: closing rate", "Target card: meter label", "Target card: meter figure",
    "Panel title",               "List row, normal",          "List row, the current target (card 7)", "Weapon-group digit",
    "Gun row / launcher name",   "Ammunition count",          "Supply label",         "Supply count",
    "Filter tab name",           "Icon name"};
static_assert(std::size(kRoleNames) == kRoles, "h2::kRoleNames: one name per Role");
// each role's own smallest size (u; RoleAs gives it the painter: Painter::SetLeast). 0: none of its own - the elements' floor
// (kSmallest u) and the text floor hold (Painter::Px, OW 1278). The filter tabs' names: their asked size, 13 u, under both
// where the five must fit (the maintainer, 12 Dec 21:16, the names at 800 x 600: "All names, smaller"; h2_panels_list.cpp TabNamePx).
// The names under the buttons' pictures: 13 u, their size (his 12 Dec 22:42 "A: short, small"; h2_iconcell.h IconCellLook)
constexpr float kRoleLeastU[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 13, 13};
static_assert(std::size(kRoleLeastU) == kRoles, "h2::kRoleLeastU: one smallest size per Role");
// THE LEGIBILITY GUARD: no role's own smallest under kRoleLeastMinU, 12 u (a proposal, 12 Dec 2026, for the maintainer to
// confirm): 12/17 of the smallest text (h2_elements.h kSmallest 17 u, the size the 14 px text floor is set for). At the unit
// that puts that text on the floor (14/17 px a u) 12 u is 9.9 px - the 10 px em of the smallest names drawn so far, the
// filter tabs' in the widest house's face at 800 x 600 (Bretonia's, capitals 7 px). The px on a screen follow its unit as
// every size does (800 x 600: u 0.64, 12 u 7.6 px); this bounds how far a role may go under the smallest text, not the
// unit. A role that needs less asks the maintainer, and this line says his word
constexpr float kRoleLeastMinU = 12;
constexpr bool RoleLeastsLegible()
{
    for (float least : kRoleLeastU)
        if (least != 0 && !(least >= kRoleLeastMinU))
            return false;
    return true;
}
static_assert(RoleLeastsLegible(), "h2::kRoleLeastU: a role's own smallest is 0 (none) or at least kRoleLeastMinU");
// each role's voice by default (Look::role; the file's own, tools\bench\type_scheme.tsv, held equal by h2_paint_test)
constexpr int kRoleVoices[] = {kLoud, kQuiet, kBody, kLoud, kBody, kItalic, kQuiet, kBody, kQuiet, kBody, kLoud, kLoud, kBody, kWide, kQuiet, kLoud, kLoud, kQuiet};
static_assert(std::size(kRoleVoices) == kRoles, "h2::kRoleVoices: one voice per Role");
// (a table by role as the Look's member holds it: the member's type takes kRoles rows, so a table of another length does
// not compile either)
template <typename T, size_t N>
constexpr std::array<T, N> RoleRow(const T (&rows)[N])
{
    std::array<T, N> out{};
    for (size_t i = 0; i < N; ++i)
        out[i] = rows[i];
    return out;
}
// How a game's mark (a warning's, the own ship's; an item's picture: ItemPic below) is converted into HoloHUD (Look::pic, one
// set per PicKind; no other switch): the defaults are a mark's (OW 4 Dec 20:51 "Adopt it", decided weap.icons.holo). The mask (Atlas::PictureUv, baked once per picture and mask set):
// its light l (0..1, PictureUv's measure) becomes max(edge x |Sobel(l)|, l ^ ramp x (lit | dim by scan row)), then the dark
// keyline is that dilated. The draw (Painter::Pic): a glow under it, the keyline, the ink in its family's colour some way
// to white, and an added copy of its light, a little larger (the bloom). Today's plain portrait (before OW 4 Dec 23:15):
// edge 0, ramp 1, lit 1, dim 1, glow 3 u x 0.3, keyline 1, white 1, bloom 0.
// A picture the HOST renders anew each frame (the comm head of the chosen looks C1 and B2, h2_comm.h: no pixels to convert,
// one draw of its own) takes the part of its kind's set its vertices carry (Painter::HostInk, HostRows): the ink (`white`)
// and the scan rows (`lit`, `dim`, `rows`); plain leaves it as it was. Edge, ramp and keyline need its pixels, the bloom a
// second draw of the host's texture (one draw more), and the glow is not neutral at plain (3 u x 0.3): none of them reach it
struct PicLook
{
    float edge = 0.6f;              // the outline: the light's Sobel gradient x edge, at most full light (0: none)
    float ramp = 0.55f;             // the fill: the light ^ ramp (1: as it is; below 1 the dim parts lifted)
    float lit = 0.62f, dim = 0.30f; // the fill's share in the lit and the dim scan rows (equal: no rows)
    int rows = 12;                  // the scan rows' height: the picture's size / rows texels, at least 2
    float glowU = 5, glow = 0.7f;   // the glow under it: its blur (u) and strength (x Look::wordGlow; 0: none)
    float keyline = 0.6f;           // the dark keyline's strength (x Look::stroke x strokeMin)
    float white = 0.3f;             // the ink: its family's colour, this x Look::glyMix of the way to white
    float bloom = 0.40f;            // the added copy of its light in its family's colour: its alpha (0: none)
    float bloomScale = 1.12f;       // and its size over the picture's
};
static_assert(sizeof(PicLook) == 11 * 4, "h2::PicLook: eleven 4-byte fields, no padding");
// the portrait's set: the icon's conversion, softer (OW 4 Dec 23:15 "Softer HoloHUD"; medium of three contenders, his pick
// for B2, OW 5 Dec 06:43 "Medium"): fine scan rows (the picture's
// 1/48: about 3 px a row at 1080 lines in the comm's 120 u box), the fill hardly ramped, a faint outline, a faint bloom of
// the face's own size
constexpr PicLook PortraitLook()
{
    PicLook k;
    k.edge = 0.25f, k.ramp = 0.80f, k.lit = 1.0f, k.dim = 0.78f, k.rows = 48;
    k.glowU = 4, k.glow = 0.5f, k.keyline = 0.85f, k.white = 0.7f, k.bloom = 0.18f, k.bloomScale = 1.0f;
    return k;
}
// the plain set: no conversion - today's plain portrait (above), a host's picture in its own colours as it is (kPicOwn's)
constexpr PicLook PlainLook()
{
    PicLook k;
    k.edge = 0, k.ramp = 1, k.lit = 1, k.dim = 1, k.rows = 12;
    k.glowU = 3, k.glow = 0.3f, k.keyline = 1, k.white = 1, k.bloom = 0, k.bloomScale = 1;
    return k;
}
// How an item's own picture is shown (a good, a piece of equipment, a supply: Painter::Item): in its own colours, a thin line
// in its family's colour round it, a dark edge outside that (the maintainer, OW 10 Dec 17:58, "Outline"). Its numbers are the
// looks file's alone (modules\hud\data\looks\items.tsv, h2_itemlook.h): none read, no picture is drawn
struct ItemPic
{
    float ramp = 0;             // its colours' brightness ^ ramp (below 1 the dim parts lifted); 0: none read
    float line = 0, key = 0;    // how wide the line and the dark edge outside it are: shares of the picture's side
    float least = 0;            // the line is never thinner than this, px
    float white = 0;            // the line's way from its family's colour to white (x Look::glyMix)
    float glowU = 0, glow = 0;  // the glow under it: its blur (u) and strength (x Look::wordGlow)
};
static_assert(sizeof(ItemPic) == 7 * 4, "h2::ItemPic: seven 4-byte fields, no padding");
struct Look
{
    // the families' gradient ends (holo_panel.cpp kStates / FamilyOf; a button's colour is none of them: core\ui\glyphs.h's,
    // h2_buttons.h ButtonRgb); [0] the situation's frame; own 1, 3 and 4 the frame blue until a part's look fills them
    uint32_t fam[kFams][2] = {
        {0x1E78FF, 0x4E70FF}, {0x5888EC, 0x6490E8}, {0xC84248, 0xD6484C}, {0xFF4080, 0xFF4696}, {0xFFE240, 0xFFCE2C}, {0xE2F0FF, 0xE2F0FF},
        {0xCED8E8, 0xD3DCEA}, {0x1E78FF, 0x4E70FF}, {0xD84830, 0xDC5A45}, {0x1E78FF, 0x4E70FF}, {0x1E78FF, 0x4E70FF}, {0x8FB2DA, 0x8FB2DA},
        {0x1E78FF, 0x4E70FF}, {0x1E78FF, 0x4E70FF}, {0xE8D25C, 0xE8D25C}, {0x1E78FF, 0x4E70FF}};
    uint32_t white = 0xE8F4FF, tint = 0xFF968A, dark = 0x0A0C1A, sep = 0x0C0F27;
    float bodyDim = 0.16f, gap = 0.28f, gapCells = 0.60f, second = 0.5f, cornerHot = 0.5f, topLit = 1.25f, emitter = 1.0f, falloff = 0.55f;
    float under = 0.5f, wordGlow = 0.20f, stroke = 0.46f, strokeMin = 0.5f, strokeU = 2.0f, chipFill = 0.20f, chipDim = 0.30f, glyMix = 0.50f;
    // (tabGap: a status word's two lines each this far (u, whole pixels) from its letters' ink - r10's tablet: 5 px above
    // the capitals, 6 below the baseline at 1080 lines)
    float tabGap = 5.5f, cellBed = 0.55f, cellTop = 0.9f, markHot = 0.75f;
    // the words' and icons' glow ends (kColGlow; {0, 0}: in the frame family, as before). A whole-HUD look sets them to the
    // house's calm so that a change of the situation's colour leaves every word as it was (h2_hudlook.h; [P])
    uint32_t glow[2] = {0, 0};
    // the player ship's cruise colour (0xRRGGBB, h2_hudlook.h CruiseToneOf; 0 none): the arch's rim cycles between it and
    // the alarm red while cruise is disrupted (h2_arch.cpp). Set by the whole-HUD look (HudTint); in the keys of the kinds
    // that draw it alone (h2_kinds.h KindFns::ship)
    uint32_t cruise = 0;
    // the red the rim cycles the cruise colour against: the alarm red, or a darker red when the cruise colour is too close to
    // it to read as a cycle (h2_hudlook.h DisruptPartner); 0: the alarm red
    uint32_t cruiseAlarm = 0;
    // the house's parts (h2_house.h): its form (the panels' outlines, its ornaments: the house's row's, null the base's,
    // BaseForm; the key chips PX4's cut chip in every house), the situation drawn (an ornament may show in some only), the
    // frame's strength, the card bars' slant (u)
    const HouseForm* form = nullptr;
    int sit = 0;
    float frameK = 1.0f, cellSlant = 0;
    // DARK MODE (h2_sight.h Suit sets these; a house cannot): the glass's lines x raster; the arch's rim at rest x lines; a black ground
    // this solid in place of the dim (0: none); every outline, ornament and rule ONE THIN LINE at this share of its colour, no light round
    // it (edge; 0: the neon), the grey key signs' quiet too; a panel's title in this colour (0: as its words)
    float raster = 1, lines = 1, ground = 0, edge = 0;
    uint32_t groundRgb = 0, titleRgb = 0;
    uint32_t good = 0, bad = 0; // a page's better and worse in a colour-blind preset (h2_sight.h); 0: the kit's green and red
    // THE PLAYER'S GLOW (Given::glow; OW 2360): what glows round a shape, a line, a word or a picture takes its strength times this,
    // wherever it is painted; 1 the one balance (kGlow below), 0 none. What a state is told by stays at every value: bodies, lines, the
    // panels' raster, the events' flashes (a hit, a break: Hit effects). Set by the frame alone; in every block's key with the look
    float glowK = 1;
    // 1: every controller button in its maker's colour (Painter::Face); 0: none (FrameIn::faceColours; an int, not a bool:
    // the blocks' keys hash the look's bytes, so it has no padding)
    int faceColours = 1;
    // each type role's voice (Role; kRoleNames' rows of tools\bench\type_scheme.tsv; the defaults kRoleVoices')
    std::array<int, kRoles> role = RoleRow(kRoleVoices);
    // its type: the scheme's key (tools\bench\type_scheme.tsv: the host maps a voice to a face), "" the base
    char type[8] = {};
    // the wash-out guard (h2_wash.h; method kWashOff: none)
    Wash wash;
    // each PicKind's conversion into HoloHUD (PicLook above)
    PicLook pic[kPicKinds] = {PicLook(), PortraitLook(), PlainLook()};
    // the items' pictures (ItemPic above): the host's, from the looks file
    ItemPic item;
};
const Look& BaseLook();
// THE GLOW, ONE TABLE (the maintainer, OW 2366: "a balanced take on glow across the entire HUD and UI all around, edge-to-edge"): how
// strongly each KIND of thing lights what is round it, the same in flight and docked, on every page and panel. Its measure: the light 3 px
// off a thing against the thing's own light (both at 1920x1080). Times the player's setting (Look::glowK)
struct GlowTable
{
    // a line - a panel's outline, a button's, a row's rim, a tab's bar, a mark: its 6 u and its 30 u glow (shares of its own light), for a
    // line lineOf u wide; a thinner one, which has less light to give, gets more by the root of how much thinner it is
    float lineNear = 3.6f, lineWide = 2.8f, lineOf = 2.8f;
    // A LIGHT IS DEEPER IN ITS COLOUR THAN WHAT IT COMES FROM (the maintainer, 23 Dec 2026, "B, the bolder one"): so much of the white in it is
    // taken out, and what it loses by that its strength gains, and its root as much again, so where several add up they stay the
    // house's colour and the HUD is as light as before. A red or a yellow has no white to lose and stays what it is. `core`, `top`: a panel's line
    // and its lit top edge are this far from their colour to white, `panel`: what they lost by that its glow has more
    float deep = 0.7f, panel = 1.35f, core = 0.35f, top = 0.45f;
    // a mark over the open view (a bracket, an arrow): its share of a line's near glow - several short lines light the same few px
    float mark = 0.75f;
    // a plain bar that says where one is (a tab's under its own word, a list's): its share of a line's glow - it is a solid block of light
    float bar = 0.6f;
    // a key sign (a key, a pad's button): its share of a line's near glow, and how soft it is (u) - short, and no wider at More: the
    // weapons' keys stand in a column 8 px apart, and with a line's reach their lights added up to one white slab (a live fight, 20 Dec)
    // (never whole light beside the line: there it was a second, hard white line)
    float key = 0.4f, keySoft = 2.6f;
    // a house's ornament beside a panel's outline (Liberty's corner brackets): its share of a line's glow - it stands IN the outline's
    // light, and at a whole share the two made a white ball of every corner in an alarm (seen in a live fight, 20 Dec)
    float orn = 0.1f;
    // a lit cell of any meter or bar: beside its edge, and past it (Painter::CellLight says how far, by the cell's height); lowCell: of
    // the near one, a cell's under 8 u high - the target list's, whose two lines stand 1 px apart
    // (`lowWide` u: how soft such a line's wide light is; `lowOut`: its share out toward the name over it and the one under it, which its light
    // lay on in its own red: held close to its line)
    float cellNear = 2.0f, cellWide = 1.5f, lowCell = 1.1f, lowWide = 4.0f, lowOut = 0.55f;
    // ... of a shield's or a hull's meter, wherever it stands (the arch, a target's bars, the lists), so many times that: "Hull and Shield
    // meters as a whole could glow a bit more" (the maintainer, 21 Dec 2026, OW 2642). The gaps between two keep their own (`cross`)
    float meter = 1.5f;
    // a word: its light has its letters' own shape, `wordReach` u past them (x Look::wordGlow, the house's); a picture's, of its own
    // strength (Look::icon, ItemPic)
    // (a window's word, SceneType::reads, has none: it is read, not glanced at, and stands on its plate)
    // NO WORD HAS A GROUND OF ITS OWN, light or dark: a box under each left the glass patched, darker wherever no word stood (the maintainer,
    // 23 Dec 2026: "the dark background you gave text ... isn't very subtle"). In a panel, whose lights lie on it, a word's dark edge along its
    // strokes is `wordDark` times what it is over the open view: the light parts round the letters and nowhere else
    float word = 0.48f, wordReach = 3, wordDark = 3.2f, pic = 1.8f;
    // THE LIGHT CROSSES OVER (the maintainer, OW 2392: "allow _some_ glow even in the spaces you deliberately avoid to maintain
    // readability"; OW 2398: every gap at least the arch's shimmer, a step stronger at More): no space beside a light is kept black.
    // `cross`, one number for every one of them: the light that stands in a gap - between the arch's two bands and any shield's and hull's
    // line, between two cells of a row, between two rows of a list (Painter::Cross, with More's step in it). `bandSide`: what each cell of
    // the arch gives toward its other band for that: its neighbours' light adds to it there. Part of the light is taken back over the arch's
    // plate (`plateGround`) and inside a key sign (`keyGround`; both x the player's glow)
    // `edgeLift`, `groundLift`: a list row's edge toward white and its ground toward its edge with the player's glow, so it still stands
    // out of the light in that gap
    float cross = 0.53f, bandSide = 0.4f, edgeLift = 0.5f, groundLift = 0.1f, plateGround = 0.18f, keyGround = 0.27f;
    // more than the balance also reaches farther: at the player's double so much (Painter::GlowWide)
    float wide = 1.5f;
};
inline constexpr GlowTable kGlow;
// the alarm red, HUD 2's one ("One alarm red", OW 9 Dec 04:28): every warning, the arch's rim heat and SHIELDS DOWN, the
// panels' flash, the hit arc. The value his approved frames drew the arch, SHIELDS DOWN, the flash and the hit arc with
// (255,64,36), as the old arch (holo_fx.h kAlarm17); the situations' damage frame (h2_house.cpp kSitEnds) is no warning
constexpr uint32_t kAlarmRed = 0xFF4024;
inline uint32_t Argb(uint32_t rgb, float a)
{
    const float c = a < 0 ? 0 : a > 1 ? 1 : a == a ? a : 0; // (not a number: 0, the cast below defined; Painter::Vx fails the point)
    return static_cast<uint32_t>(c * 255.0f + 0.5f) << 24 | (rgb & 0xFFFFFF);
}
// what is painted DIMMED: a colour's own alpha at `k` of itself (0 .. 1, held to it), half a step up as Argb's; the second, every
// vertex of `l` from each layer's `from` on (none given: all)
inline uint32_t ScaleAlpha(uint32_t argb, float k)
{
    const float c = k < 0 ? 0 : k > 1 ? 1 : k == k ? k : 0;
    return static_cast<uint32_t>(static_cast<float>(argb >> 24) * c + 0.5f) << 24 | (argb & 0xFFFFFF);
}
// `rgb` with `deep` of the white in it taken out, its strongest part as strong (kGlow.deep)
inline uint32_t DeepRgb(uint32_t rgb, float deep)
{
    const float f[3] = {static_cast<float>((rgb >> 16) & 0xFF), static_cast<float>((rgb >> 8) & 0xFF), static_cast<float>(rgb & 0xFF)};
    const float most = std::max({f[0], f[1], f[2]}), white = deep * std::min({f[0], f[1], f[2]});
    uint32_t o = 0;
    for (int k = 0; k < 3 && most > white; ++k)
        o |= static_cast<uint32_t>((f[k] - white) * most / (most - white) + 0.5f) << (16 - 8 * k);
    return most > white ? o : rgb & 0xFFFFFFu;
}
inline void ScaleAlpha(Lists& l, float k, const size_t* from = nullptr)
{
    for (int L = 0; k < 1 && L < kLayers; ++L)
        for (size_t i = from ? from[L] : 0; i < l.v[L].size(); ++i)
            l.v[L][i].col = ScaleAlpha(l.v[L][i].col, k);
}
uint32_t Mix(uint32_t a, uint32_t b, float t);

// ---- the type the atlas holds: one face at the sizes asked (the host rasterises; the bench: fontraster, the game: render)
struct FontSource
{
    void* ctx = nullptr;
    // the base face's Body (the game's label face, as the old kit asks it)
    bool (*raster)(void* ctx, int px, render::Raster& out) = nullptr;
    // a voice of a type (Look::type, "" the base's; the host maps it to a face: the bench by tools\bench\type_scheme.tsv);
    // null, or false (the face not found, GDI substituting): the base face's Body draws it and the frame's report says so
    bool (*voice)(void* ctx, const char* type, int voice, int px, render::Raster& out) = nullptr;
    // the type's one size scale: Body's capitals as a share of the base Body's (type.scheme.size: LI 1.01); null or <= 0: 1
    float (*share)(void* ctx, const char* type) = nullptr;
    // the letters past the faces' Western ones that `words` need of a voice (its base Body: type "", kBody), and those made before
    // for it (`words` empty: those alone; core\game\fontcache.h Letters); null, or false: none, a plain letter or "?" stands
    bool (*letters)(void* ctx, const char* type, int voice, int px, const std::vector<std::wstring>& words, letters::Set& out) = nullptr;
};
// The em size a type draws a size asked of the painter in (already on the painter's floor): the type's scale `k`
// (Atlas::TypeScale), then the 14 px text floor again (the maintainer, OW 1278: "Floor after house" - no house's text under
// 14 px; = h2_elements.h kTextFloorPx, asserted in h2_frame.cpp). The base (k 1) is never under it: Painter::Px.
// `floorPx`: a role's own smallest in its place (kRoleLeastU, Painter::SetLeast)
constexpr float kTypeFloorPx = 14.0f;
// THE SCENE'S TYPE (HUDSPACE, 17 Dec 2026): the words' floor, the px a gap's least stands for and the one base's scale, set by
// the frame on every painter it makes before anything is measured or painted (h2_frame.cpp Build, Frame::scene_; a painter
// made from another, With, takes its own): the text table's in every scene (h2_elements.h FlightTextAt, h2_onebase.h; docked and
// in a menu too since 19 Dec: OW 2172). A value the painter carries, no state of the module's (module_lint: the bench core holds
// no mutable static); as it stands here: a painter of no frame's (a tool's, a test's)
struct SceneType
{
    // A BUTTON'S SIGN on this screen (px): how high every key and pad button stands, one for a HUD size (core\game\signsize.h), the frame's - the same on
    // what keeps its size, hudSize 1. Its group follows it (the maintainer, 23 Dec 2026, 07:26: "a respective size change with the other elements
    // they're a part of"): the letters in it and the word beside it are one size (Painter::LabelPx: 1 to kChipOverLetters), at Normal the body's own,
    // and what else belongs to it - its picture, its count, the gaps - is measured in its unit (Painter::GroupU). Longer reading (a weapon's name, a
    // tutorial, a setting) keeps its own size. No other size can be asked of the painter; what only looks like a sign says so (OwnChipH)
    float sign = signsize::Of(1);
    float floorPx = kTypeFloorPx;
    float leastK = 1;
    bool flight = false; // (the table's letters are the frame's: true on every frame)
    OneBase base;    // the one base's scale on this screen (h2_onebase.h; h2_elements.h FlightText::s)
    int hudSize = 1; // (Given::hudSize: 0 Small, 1 Normal, 2 Large: the text table's, PenBaseEm)
    // a window's words (a menu, a docked page), which are read, not glanced at (ReadingAs): they have no light (GlowTable::
    // word) and their larger sizes have the small ones' px between letters too (PenTrack) - the maintainer, 21 Dec 2026, in the menus at
    // 3840x2160: "text appears to be a bit blurry or just a bit too glowy ... too Bold in font?"
    bool reads = false;
};
// THE FLIGHT'S 1080 TEXT TABLE (the maintainer, 18 Dec 02:55, OW 2088-2090: "designer B FULL"; layoutways\designer\base1080.md
// section 1 (B)): a 1080 size made the table's. Small and Normal: the key words (13 and under) to the smallest, the captions
// under it to the caption size, the rest as they are - Small 16 / 16 (body 18), Normal 17 / 18 (body 21). Large: 17 at least,
// the rest as asked (its unit 27 / 24 makes the body 27: h2_elements.cpp, one factor a size). What keeps its size (the arch,
// the sphere, the marks) draws Normal's words at every size (its painter's hudSize 1: Frame's paint). No fixture steps a size
// down on any screen: every screen draws these x s
inline int PenBaseEm(const SceneType& st, int em)
{
    if (st.hudSize == 2)
        return std::max(17, em);
    const int key = st.hudSize == 0 ? 16 : 17, caption = st.hudSize == 0 ? 16 : 18;
    return em <= 13 ? key : em < caption ? caption : em;
}
// (and one base px more between letters for a base size under 29, none for the others; in a window under 40: the face leaves 1.4 px between
// two letters of a card's words, 31 and 35 px high, against 2.4 at 27)
inline int PenTrack(const SceneType& st, int baseEm) { return st.flight && baseEm < (st.reads ? 40 : 29) ? 1 : 0; }
// WHERE A WORD'S LETTERS STAND on a screen `s` times the base (Painter::Word, InkCols): one letter after the other, each by the ones before it
// alone, so a running number that gains a figure moves none it had. A letter stands by the advance of the face it is drawn in; how far that
// leaves it from its place in the base's word x s is taken up by half with each letter, not at once: at the base's pens x s the two faces'
// roundings doubled at 3840x2160 and letters touched. A figure's cell is the base's x s exactly; a gap between two words keeps three quarters
// of the face's own; and no letter comes nearer to the one before it than a pixel off its ink, or than the face itself sets the two, as far as
// that puts it no more than kPenOver px (the screen's; x s over the base) past its place: where the base is set too tight for it, as a small
// screen's, its width counts more, and every letter of the line gives a little, no two of them all of it. At the base each stands as the base's own
constexpr float kPenOver = 4;
struct PenLetter
{
    int own = 0, base = 0;   // its advance in the face it is drawn in, in the base's (px of each)
    int ink0 = 0, ink1 = 0;  // its ink from its pen, in the face it is drawn in (ink1 <= ink0: none)
    bool digit = false;      // (centred in its cell: its ink is not at its pen)
};
struct PenWalk
{
    float s = 1, track = 0; // px between two letters, the base's
    float own = 0, base = 0, lead = 0;
    int at = 0;
    PenLetter last;
    // its pen, whole px from the word's; the walk goes on past it
    int Put(const PenLetter& c)
    {
        int x = static_cast<int>(lroundf(own + lead)), least = x;
        const bool blank = c.ink1 <= c.ink0, after = last.ink1 <= last.ink0; // (a gap between words; the letter after one)
        if (blank || after)
            least = at + last.own - (after ? last.own / 4 : 0);
        else if (!last.digit && !c.digit)
            least = std::min(at + std::min(last.own, last.ink1 - c.ink0 + 1), static_cast<int>(floorf(base + kPenOver * std::max(1.0f, s))));
        if (x < least)
            lead += static_cast<float>(least - x), x = least;
        const float cell = s * (static_cast<float>(c.base) + track), apart = s * track;
        own += static_cast<float>(c.own), base += cell;
        lead += c.digit ? cell - static_cast<float>(c.own) : apart + (base - own - lead - apart) / 2;
        return last = c, at = x;
    }
};
// the frame's second line, u inside the edge (Painter::PanelOutline): 5 u in flight and on the docked windows alike (Fix 2,
// OW 2071; the docked windows' the same, OW 2134 - one value for every frame)
constexpr float kSecondLineU = 5;
inline int TypeEm(float px, float k, float floorPx = kTypeFloorPx)
{
    const float em = px * k;
    return static_cast<int>(lroundf(em < floorPx ? floorPx : em));
}
// A picture the host hands in (the install's item pictures): n x n, top-down 0xAARRGGBB.
struct Picture
{
    int n = 0;
    std::vector<uint32_t> argb;
    float lit = 1; // the part of its side its drawing covers (the rest an empty border: h2_gauge.h AlertPicture)
    uint64_t key = 0; // what it holds (h2_pictures.h PictureList::Put): under one id another key is another picture
    uint32_t of = 0;  // an archetype's outline: whose it is (h2_pictures.h ShapeId)
    bool asIs = false; // made for the place it stands in, its own light and all: shown as it is (ItemPic::ramp lifts the others)
    // it has colours of its own (h2_gauge.h AlertPicture: its texels' colour, their light as alpha): a sign drawn from it keeps them (AlertMark)
    bool hued = false;
    // its model's material takes the colour its control's draw adds (a ui_ material: dacom.ini [MaterialMap] `name = ^ui_.* = HUDIconMaterial`,
    // docs\game\hud.md "Which materials take the holder's colour"; h2_picread.h ModelIcon): a sign drawn from it wears that colour (AlertMark)
    bool tinted = false;
};
// Each texel of a source spread over the disc of radius r: a letter's dark stroke, a mark's keyline, what lies under an item's
// picture. Its buffers kept for their capacity (a glyph placed in play allocates only when larger than every one before it)
class DiscSpread
{
  public:
    std::vector<float> most; // W x H, the last Run's
    void Run(const float* src, int w, int h, int off, int r, int W, int H);

  private:
    struct Tap
    {
        int dx, dy;
        float w;
    };
    std::vector<Tap> disc_; // in 9 runs by the direction the tap spreads to: run d is disc_[at_[d], at_[d + 1])
    size_t at_[10] = {};
    int r_ = -1;
};
// An item's picture as the texture holds it (h2_itemlook.h): m x m texels of its own colours and of what lies under them
struct ItemTile
{
    int id = 0, m = 0;
    uint64_t form = 0; // the picture and the cut it was made by
    std::vector<uint32_t> own, under;
    bool asked = true; // since the texture was last cleared
};

// The renderer's one texture (2048 wide): the white block, the profiles (two to a row band, the first kProfileRows rows),
// then shelves across the whole width: the glyphs placed on first use (each glyph's coverage beside its dilated copy, the
// stroke) and the pictures. Kept across frames; `Version` +1 whenever its texels change (the host uploads it again);
// `Height` grows by doubling (1024 first, 4096 at most), which moves every v: a pass that grew it is painted again
// (h2_frame). Content-keyed: the same asks in the same order, the same texels.
class Atlas
{
  public:
    static constexpr int kW = 2048;
    static constexpr int kProfileTexels = 1024; // a profile's stations across (its range)
    static constexpr size_t kProfilesMost = 256; // (a profile's numbers take few values, never a clock's; full: ClearProfiles)
    static constexpr int kProfileRows = 8 + 3 * static_cast<int>(kProfilesMost) / 2;
    struct Glyph
    {
        int x = 0, y = 0, w = 0, h = 0;  // the core's padded box (texels; x y once placed)
        int sx = 0;                      // the stroke copy's x (same y, w, h)
        int ox = 0, oy = 0, advance = 0; // the box from the pen at the line's top
        int src = -1;                    // its glyph in the face's raster
        bool placed = false;
    };
    struct Font
    {
        int px = 0, stroke = 0, ascent = 0, lineHeight = 0, digitAdvance = 0;
        char type[8] = {}; // the type and voice asked (FontSource::voice; "" and kBody: the base face's raster)
        int voice = 0;
        bool fallback = false; // the voice's face could not be made: the base face's Body drew it
        std::vector<Glyph> flat; // U+0000..U+00FF, what stands for a letter not made yet (kBlank ..), then the letters made by use (`more`)
        std::vector<uint8_t> has;
        render::Raster raster; // the face's coverage, kept: a glyph is placed in the atlas when first drawn
        bool ok = false;
        // (a base face's) the em its words are drawn with on a screen `s` times the base, `track` px between two letters: Painter::DrawnFace
        struct DrawnAt
        {
            float s = 0;
            int track = 0, px = 0;
        };
        mutable std::vector<DrawnAt> drawn;
        // THE LETTERS MADE BY USE (h2_glyphs.cpp): those a text asked for past `has`, each as the face it is drawn in has it
        // (core\game\letters.h). `more`: a character and face (Key), its place in `flat`; `faces`: which faces hold a character. Both
        // sorted; a font that met none has none
        static constexpr unsigned kBlank = 256, kBlankSquare = 257, kNothing = 258, kMade = 259;
        static uint32_t Key(wchar_t c, unsigned char face) { return static_cast<uint32_t>(face) << 16 | c; }
        std::vector<std::pair<uint32_t, unsigned>> more;
        mutable std::vector<uint32_t> used; // when each was last looked up (Atlas::turn_), by its place after kMade
        std::vector<letters::Holds> faces;
        std::vector<std::wstring> refused; // (words no maker answered: asked once)
        size_t rasterOwn = 0;               // the raster's own glyphs and rows, before those
        int rowsOwn = 0, x = 0, y = 0, h = 0; // (its rows; the shelf the next letter's coverage goes on)
        // a character's place in `flat`: its own, else what stands in for it (core\game\glyphset.h, the one table: the game's
        // names hold typographic quotes and dashes - "O'Steen" drew "O?STEEN", 9 Dec clip A). A font that is ok holds '?'
        unsigned Letter(wchar_t c) const
        {
            return glyphset::Resolve(c, [this](wchar_t ch) { return static_cast<size_t>(ch) < has.size() && has[ch] != 0; });
        }
    };
    // THE LETTERS OF A TEXT in a face: letter i is at `flat`[run[i]] (RunOf). A Western text's are the face's own (Font::Letter);
    // of any other each word's are taken from the one face that holds the word (letters.h FacesOf)
    class Run
    {
      public:
        unsigned operator[](size_t i) const { return at_.empty() ? f_->Letter((*s_)[i]) : at_[i]; }

      private:
        friend class Atlas;
        const Font* f_ = nullptr;
        const std::wstring* s_ = nullptr;
        std::vector<unsigned> at_;
    };
    // (`s` outlives it.) A letter not made yet is asked for - of the letters' worker (`laterLetters`), one job a frame for all of them
    // (SendLetters), waited for where the host allows it (`holdLetters`: a frame the looks worker makes); with none it is made here -
    // and a blank or its plain letter stands meanwhile, counted in `waits`. LettersBack, at a frame's start, takes in what came: true,
    // and who painted while it waited (`waits` moved) paints again
    Run RunOf(Font& f, const std::wstring& s, const FontSource& src);
    void SendLetters();
    bool LettersBack();
    unsigned long long waits = 0;
    bool (*laterLetters)(std::function<void()> job) = nullptr;
    bool (*holdLetters)(const std::atomic<bool>& done) = nullptr;
    // a face keeps so many; one more at a frame's start, and those looked up longest ago go, down to half (the letters of the frame
    // before stay whatever their number; the texels painted stay). `lettersDropped`: how often
    static constexpr size_t kLettersMost = 4096;
    static constexpr size_t kLettersAhead = 512; // of those kept from before, a face starts with the last ones met
    unsigned lettersMade = 0, lettersDropped = 0;
    // a glyph of the face to draw, by its place in `flat` (placed now if it was not); null: no room
    const Glyph* Use(Font& f, unsigned at);
    // its advance (tabular for a digit `c`); no placing
    int Advance(const Font& f, wchar_t c, unsigned at) const;
    // a word's width asked of every frame, kept by what it was measured with - its faces (`f`, and `base` the one base's, null: none), the scale
    // and the letters' spacing (Painter::WidthKept)
    struct WidthOf
    {
        const Font *f = nullptr, *base = nullptr;
        float k = 0;
        int track = 0, id = 0;
        float w = 0;
    };
    std::vector<WidthOf> widths; // (gone with the faces: Clear)
    mutable unsigned long long lookups = 0; // glyph lookups (Use and Advance), for the performance bar
    using ProfileFn = float (*)(float o, const float* k);
    // a profile: f(o, k) for o in [o0, o1] (px) and its ends' values a pixel on, at kProfileTexels stations; -1 when it does not fit or is malformed. A
    // fade (px, 0 none) rolls it off to exactly 0 at that end (a smoothstep over that length: Painter::Roll)
    int Profile(uint64_t key, float o0, float o1, ProfileFn f, const float* k, float fade0 = 0, float fade1 = 0);
    float ProfileU(int row, float o) const; // the texture coordinate of offset o along its row (clamped to the range)
    float ProfileV(int row) const;
    float WhiteU() const { return 2.5f / kW; }
    float WhiteV() const { return 2.5f / static_cast<float>(H_ ? H_ : 1); }
    // the face at `px` with its stroke copy dilated `stroke` px, rasterised once by the source; null when it cannot
    // (the pointer stays valid until Clear). A voice of a type (FontSource::voice) whose face cannot be made falls back to
    // the base face's Body (Font::fallback; Fallbacks lists it)
    Font* FontAt(int px, int stroke, const FontSource& src, const char* type = "", int voice = 0);
    const std::deque<Font>& Faces() const { return fonts_; } // those rasterised so far
    // the type's size factor for its voices: its share (FontSource::share) x the base Body's capital height over the
    // type Body's (both at 64 px; the scheme's one size scale), 1 for the base or a face not made; kept per type
    float TypeScale(const FontSource& src, const char* type);
    // the voices that fell back to the base face ("LI Loud" ...)
    std::vector<std::string> Fallbacks() const;
    // the smallest em it holds a face at (px): the smallest word measured or drawn since Clear; 0: none
    int SmallestEm() const;
    // a game's mark (a warning's, the own ship) placed once by its id, ADAPTED (the maintainer, OW 1273: "the HoloHUD is supposed
    // to adapt in-game assets to HoloHUD design language"): never its own colours - its light (the brightest channel x its alpha, the 8-bit
    // pictures having none) above its ground (the upper quartile of the light round its border), over the 98th percentile of
    // that, faded out over its outer eighth, converted into HoloHUD by the set `form` (PicLook's mask: its edges the
    // outline, its fill on a ramp in scan rows; the default an icon's), is the mask's alpha, beside the mask's dilated copy
    // (its dark keyline, as a glyph's stroke); placed once per id and mask set (the same picture under another set placed
    // apart); the uv boxes (u0 v0 u1 v1) of both; false when not given or it does not fit
    bool PictureUv(int id, const Picture* pic, float uv[4], float strokeUv[4] = nullptr, const PicLook& form = PicLook());
    // an item's picture to be drawn `size` px square, placed once by its id and what it becomes: its own colours (`uv`) beside
    // what lies under them (`under`: the line white, the dark edge outside it black), both `grow` x the picture's size (room for
    // the line and the edge); false: not given, no look read, it does not fit (NoRoom), or it is still being made. Its tile is
    // made by the host's worker where the host hands one (FrameIn::laterItems, the frame's to set), and only copied in here
    bool ItemUv(int id, const Picture* pic, float size, const ItemPic& look, float uv[4], float under[4], float& grow);
    bool (*later)(std::function<void()> job) = nullptr;
    // the tiles the worker has made since the last call, from here on ItemUv's; how many it ever made of an id, for the key
    // of a block that shows it (h2_frame.cpp, once a frame: what it answers does not change within one)
    void ItemsBack();
    int ItemsMade(int id) const;
    // the pictures (an item's, a mark) asked since the last Clear that found no room: their places stay empty. They may fill
    // the texture down to kPicRows only: what lies under is for the letters of whatever is shown next
    const std::vector<int>& NoRoom() const { return noRoom_; }
    static constexpr int kPicRows = 4096 - 512;
    // a meter cell's pattern tile (h2_pattern.h PatternTile: the equipment's picture laid in one cell, w x h coverage 0..1,
    // row 0 the band's outer edge) placed once by its key, beside its knock-out copy (1 - clear x the coverage: what the lit
    // body keeps under it); the uv boxes of both on their first and last texels' centres, each tile with a margin of half
    // its size round it that holds no pattern (coverage 0, the knock-out 1): a cell up to twice the tile's size samples
    // nothing outside its own tile, its corners' coordinates never clamped (kPatternMargin). PatternUv: the tile placed
    // before under that key; PatternPlace: placed now (false: malformed or no room)
    bool PatternUv(uint64_t key, float uv[4], float knock[4]) const;
    static constexpr float kPatternMargin = 0.5f; // (the margin, a share of the tile's size; the painter's coordinates stay within it)
    bool PatternPlace(uint64_t key, int w, int h, const std::vector<float>& cov, float clear, float uv[4], float knock[4]);
    // A tile with FACES (the throttle meter's: the engine's looks by its state, h2_arch.cpp EnginePattern): each face its
    // coverage and its colour (0xRRGGBB a texel; empty: white), all kept, the face `shown` in the atlas; PatternShow writes
    // another face into the same box - its texels only (the box uploaded again), every vertex where it was. `cellW`: the
    // margin's measure (a tile spanning several cells along keeps half a CELL's margin, kPatternMargin x cellW). PatternShow:
    // true when it wrote (another face than the one shown); false: no such tile or face, or that face already shown
    struct PatternFace
    {
        std::vector<float> cov;
        std::vector<uint32_t> rgb;
        std::vector<uint32_t> knockRgb; // the knock-out's colour (the lit body's rows take it; empty: white; its margin the
                                        // nearest edge's)
        std::vector<float> dark;        // the knock-out's own dark share, no light added (a house's raster, h2_pattern.h
                                        // PatternRaster: the body keeps 1 - dark of what the pattern leaves it; empty: none;
                                        // its margin none)
    };
    bool PatternPlace(uint64_t key, int w, int h, const std::vector<PatternFace>& faces, int shown, float clear, int cellW, float uv[4], float knock[4]);
    bool PatternShow(uint64_t key, int face);
    // the tile's pattern moved `px` texels toward its first column, each cell's part round in itself with the period `turn` (a cell's
    // length: what leaves a cell at one end comes in at its other); the coverage alone, its colours stay, the texels written again in
    // their box, no vertex sent. True when it wrote; false: no such tile, or it stands there
    bool PatternSlide(uint64_t key, int px, int turn);
    // a sheet: w x h coverages 0..1 (white, row by row) placed once by its key, a shape baked so it is drawn by few quads (a
    // panel's scan rows: Painter::Raster; the arch's bursts and its break's catch: h2_arch.cpp) - no margin: its maker keeps
    // its edge texels what a sample past them should read. `box`: its texels x0 y0 x1 y1. SheetAt: one placed before;
    // SheetPlace: placed now (false: malformed or no room)
    bool SheetAt(uint64_t key, int box[4]) const;
    bool SheetPlace(uint64_t key, int w, int h, const std::vector<float>& cov, int box[4]);
    // ... with a colour a texel (w x h 0xAARRGGBB: a model's cell, its light the texel's grey, h2_modelcell.h)
    bool SheetPlace(uint64_t key, int w, int h, const std::vector<uint32_t>& argb, int box[4]);
    // ... whose texels change in place (the target's wire view, which turns): `argb`, as large as the sheet, written into its
    // box - its texels alone are sent again, every vertex stays - unless the sheet shows `of` already (0: as placed); null:
    // cleared. True: written; false: shown already, no such sheet, or another size
    bool SheetShow(uint64_t key, uint64_t of, const std::vector<uint32_t>* argb);
    void Begin(); // the white block and the first rows (a painter makes it so; idempotent)
    void Clear();
    // a profile asked since the last ClearProfiles found no room; and the profiles let go, their room free (the glyphs, the
    // pictures and the patterns stay): who holds a row paints again (h2_frame.cpp)
    bool ProfilesFull() const { return full_; }
    // a glyph, picture, pattern or sheet asked since the last Clear found no room at the greatest height (every look a
    // flight wears leaves its faces' glyphs here: a sixth ship's found none): who draws from it clears it and paints again
    bool Full() const { return out_; }
    void ClearProfiles();
    const std::vector<uint32_t>& Texels() const { return argb_; }
    int Height() const { return H_; }
    int Filled() const { return shelfY_ + shelfH_; } // (the rows in use: what is left before the next doubling)
    uint32_t Version() const { return version_; }
    // the texels written since version `since` (a host's copy of that version): the bounding boxes x0 y0 x1 y1 (ends
    // exclusive; empty when none) of those in the line profiles' rows at the top and of those below them (one box over both
    // would be the whole height for a line and a letter made together); false when it cannot say (made or grown since, or
    // `since` before its last kChanges writes): the host copies the whole texture
    bool ChangedSince(uint32_t since, int boxes[2][4]) const;
    static constexpr size_t kChanges = 256;
    float Uf(float texelX) const { return texelX / kW; }
    float Vf(float texelY) const { return texelY / static_cast<float>(H_ ? H_ : 1); }
    size_t Profiles() const { return rows_.size(); }

  private:
    struct Row
    {
        uint64_t key = 0;
        int x = 0, y = 0;
        float o0 = 0, o1 = 0;
    };
    struct Pic
    {
        int id = 0, x = 0, y = 0, n = 0; // the mask at x + 1, its keyline at x + n + 3 (each padded 1 texel)
        uint64_t form = 0;               // what it was made by, hashed (PicLook's edge .. rows; ItemUv: the ramp, the two widths)
    };
    void PairUv(const Pic& p, float uv[4], float* second) const; // (the boxes of the two copies; `second` null: not asked)
    std::vector<Row> rows_;
    bool full_ = false, out_ = false; // (ProfilesFull, Full)
    std::deque<Font> fonts_;
    std::vector<std::pair<std::string, float>> scales_; // TypeScale's, per type
    std::vector<Pic> pics_;
    // the items' tiles, kept beside the texture: cleared when full, it is filled again from them (Clear lets go those not asked
    // since the one before); those the worker has; how many it made, by id
    struct TileAsked;
    std::vector<ItemTile> tiles_;
    std::vector<std::shared_ptr<TileAsked>> tilesAsked_;
    // the letters asked for: this frame's, by face, and the job that makes the last ones (one at a time)
    struct WordsOf;
    struct LettersAsked;
    std::shared_ptr<LettersAsked> wants_, lettersAsked_;
    mutable std::vector<const letters::Holds*> holds_; // (WordAt's, kept for their room)
    mutable std::vector<unsigned char> face_;
    static Glyph BoxOf(const render::RasterGlyph& g, int src, int pad); // a raster's glyph as the atlas will have it
    const unsigned* MadeAt(const Font& f, wchar_t c, unsigned char face) const;
    bool WordAt(const Font& f, const std::wstring& s, size_t a, size_t b, unsigned* at) const;
    uint32_t turn_ = 1; // (the frame: LettersBack's count)
    void Ask(Font& f, const std::wstring& word, const FontSource& src);
    void MakeHere(Font& f);
    bool TakeAsked(bool start);
    bool RoomFor(Font& f, size_t coming, bool start);
    void TakeLetters(Font& f, const letters::Set& made, const std::vector<std::wstring>* asked, bool start);
    void PutLetter(Font& f, uint32_t key, const Glyph* was, const render::Glyph& box, const uint8_t* coverage, uint32_t used);
    std::vector<std::pair<int, int>> tilesMade_;
    std::vector<int> noRoom_;
    bool PlacePic(int id, int w, int h, int& x, int& y); // (Place above kPicRows; no room: in noRoom_)
    struct PatTile
    {
        uint64_t key = 0;
        int x = 0, y = 0, w = 0, h = 0; // the coverage at x + mx, y + my, its knock-out w + 2 mx further along
        int mx = 0, my = 0;             // the margins (kPatternMargin)
        int shown = 0;                  // the face in the atlas
        int part = 0, slid = 0;         // a cell's part of it along, and how far each stands moved (PatternSlide)
        std::vector<uint8_t> still;     // ... the coverage and its knock-out where nothing has moved (kept from the first move on)
        std::vector<std::vector<uint32_t>> faces; // (more than one face: each one's box texels, row by row; else none kept)
    };
    std::vector<PatTile> pats_;
    struct SheetBox
    {
        uint64_t key = 0;
        int x = 0, y = 0, w = 0, h = 0;
        uint64_t of = 0; // (SheetShow: what it shows; 0: what it was placed with)
    };
    std::vector<SheetBox> sheets_;
    void PatUv(const PatTile& t, float uv[4], float knock[4]) const;
    std::vector<uint32_t> argb_;
    int H_ = 0, shelfX_ = 0, shelfY_ = 0, shelfH_ = 0;
    uint32_t version_ = 0;
    struct Change
    {
        uint32_t version = 0;
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    };
    // the writes after version base_, one a version, the last kChanges: a ring (a write allocates nothing - a deque of
    // these allocated on every write: the fight frames' allocations, plan_050 row P)
    Change changes_[kChanges] = {};
    size_t changeAt_ = 0, changeN_ = 0; // the oldest's place, the count
    uint32_t base_ = 0;
    std::vector<float> src_;
    DiscSpread dil_; // (the dark stroke)
    void Wrote(int x0, int y0, int x1, int y1); // a new version: these texels written
    void Remade();                              // a new version: every texel (made, grown or cleared)
    bool Grow(int rows);
    bool Place(int w, int h, int& x, int& y);
};

// ---- the painter: one element's parts into its lists
struct Element
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0; // its box (the gradient runs across it, the frame's light falls down it)
};
// A meter's cell pattern (the patterns plan's slice 2; h2_pattern.h): the equipment's picture, baked once into the atlas at
// the cell's size (Atlas::PatternPlace), laid into each cell the painter draws inside the scope (PatternAs; CellOf): a lit
// cell gets a textured copy of its parts, added in the pattern's colour (its kept lit overlay: the meter's lit run and its
// partial cell carry it, no draw of its own), and, with `knockOut`, its body's rows keep only 1 - clear of their light
// under the pattern (laid over: the tone not washed out by the body under it); a hollow cell the faint copy (`unlit`).
// The texture coordinates come from the cell's own place on the band's circle, flat in the cell: along its tangent at its
// middle angle (on either side running outward from the crown, as the meter lights), centred on the cell; across its
// radius there, between the band's edges. A linear map of the screen, so the copy's few triangles and the body's rows
// sample the same place whatever their shapes (a curved map interpolated over a long triangle drifts by pixels); a cell
// spans a few degrees, so the flat tile is within a pixel of the arc; the cell's outline clips it exactly. A straight bar
// has no frame here yet (the target card's bars: the plan's question Q3).
// A house's lit arch cell as an OUTLINE (personas_r4's cells, the maintainer's "Fix the things that need fixing", OW 5 Dec
// 17:27): its body DARK and flat (one fill in the dress row's body colour - the meter's own where it has none - times its
// light, shadeIn at the band's inner edge to shadeOut at its outer, plus its own bodyLight, laid OVER what lies under it at
// bodyAlpha (CellRim::over: the bed, the empty cell and the glass's scan rows under it never tint it); no scan rows: personas_r4 arch2.py:465
// paint's body, the lit cell's colour x the shade x 1.12, the rows' 0.74 .. 0.94 x 1.12 = 0.83 .. 1.05), a bright
// rim inside its outline (rimPx at 1080, toward white by rimWhite, rimAlpha strong) and, with a glow, the rim's light fading
// inward (glowPx, glowAlpha); no halo, flare or lit top edge (the filled cell's: their light read the cell as a solid
// block). The pattern's copy and knock-out as on a plain cell (the motif inside: personas_r4's inner lines are the
// equipment's picture - its calm frames drew look A, kioncanring - laid by the house's dress). Cells locked to their
// neighbour share one hairline (CellShape::rimK). Set by the arch for its dressed bands only (Painter::SetRim; RimAs).
// The direction a cell's glows run along: its SOURCE's own orientation, handed as data (his word, 9 Dec: the VFX "inherit
// the angles of what they're blooming from", never one hard-coded direction). A straight source: its axis (x, y; (1, 0) a
// row laid left to right, the default). A curved one (`round`): the tangent round its centre (x, y) at each cell, its
// "up" away from the centre (the arch's bands). The flare runs along it; the lit top edge and the hollow cell's base line
// are its up and down sides.
struct GlowDir
{
    bool round = false;
    float x = 1, y = 0;
};
struct CellRim
{
    float px = 1.6f, white = 0.30f, alpha = 0.85f; // the rim: width (px at 1080), toward white, strength
    float glowPx = 0, glowAlpha = 0;               // its light inward (px at 1080; 0: none)
    float shadeIn = 0.62f, shadeOut = 0.95f;       // the body's light at the band's inner and outer edge (x its colour)
    uint32_t bodyRgb = 0;                          // the body's colour, 0xRRGGBB (0: the meter's own)
    float bodyAlpha = 1;                           // its strength over the glass
    bool over = false;                             // the body LAID OVER what lies under it (the bed, the hollow cell, the glass's
                                                   // light) at bodyAlpha, as the dress row says (arch_dress.h Row::bodyAlpha) and
                                                   // the approved personas_r4 frames show it (their script, outside the repo, lays
                                                   // the lit colour over): a black cover under the lit cell (Painter::CellCover,
                                                   // copied into the meter's slot), the body added over it; false: the body light
                                                   // added to what lies under (HUD 2's own cells)
    float bodyLight = 0;                           // the body's own light added over it, in its colour unshaded (Row::bodyLight)
    bool rows = false;                             // the body in the raster's fine lines (HUD 2's own cells; false: flat, the houses')
    uint32_t lightRgb = 0;                         // its glow's colour (Painter::CellLight; 0: the meter's own)
    bool lightIn = false;                          // ... mostly away from the other band, whose hue it would turn: toward the circle's centre (the hull's), else away from it
    float cx = 0, cy = 0, rIn = 0, rOut = 0;       // the band's circle (the shade by the radius)
    float hollow = 1.0f, hollowPx = 1.6f;          // a hollow cell's line, the same all round (a plain cell's: 0.42, 1 px, a brighter foot)
};
struct CellPattern
{
    float cx = 0, cy = 0;          // the band's circle's centre
    float rIn = 0, rOut = 0;       // its inner and outer edge (row 0 of the tile the outer)
    float len = 0;                 // a cell's length along on its middle line (px): the tile's length
    float uv[4] = {}, knock[4] = {}; // the tile's and its knock-out's uv boxes (Atlas::PatternUv)
    uint64_t tile = 0;             // ... its key there and a cell's length in its texels (Atlas::PatternSlide)
    int turn = 0;
    uint32_t lit = 0, unlit = 0;   // the copy's colour in a lit and in a hollow cell, 0xAARRGGBB (alpha 0: no copy)
    bool knockOut = false;         // the lit body's rows sample the knock-out
    bool over = false;             // a lit cell's copy is laid over the cells and their light in its own colour (Meter: the ink layer), not light added in them
    float tol = 0.35f;             // the copy's outline simplified while no point moves more than this (px)
    // a tile spanning `along` cells (the throttle meter's ramp along the meter, slice 3): a cell takes its own part of it, by
    // its middle angle's place between a0 and a1 (the angles, from the crown's line, of the meter's cells' inner and outer
    // ends: the first part the crown's); 1: one cell's tile, every cell the whole of it
    int along = 1;
    float a0 = 0, a1 = 0;
    bool straight = false; // a straight bar's cell (h2_barlook.h): upright on the screen in the middle of its own box, no circle (cx, cy not read)
    bool fit = false; // the one tile as large as each cell, in its middle (a row whose cells grow: a small one shows the whole figure, not its middle)
    const CellRim* side = nullptr; // a plain cell's light leaves as this one's (CellRim::lightIn, lightRgb, its circle; null: all round)
};
struct ButtonFace; // (h2_buttons.h)
struct ButtonRow;  // (h2_buttons.h)
class Painter
{
  public:
    // `floor` the elements' smallest step (px, kSmallest u): no chip and no word is sized under it; a word also never under
    // kTypeFloorPx
    // `b` the screen's H / 1080 (the raster's period follows the screen, r10: 3 px at 1080, 2 at 768; 0: from u, as before)
    Painter(Lists& out, Atlas& atlas, const FontSource& fonts, const Look& look, float u, float floor, float b = 0);
    // (it keeps a reference: a look made in the call would be gone at the first stroke)
    Painter(Lists&, Atlas&, const FontSource&, const Look&&, float, float, float = 0) = delete;
    Painter With(Lists&, const Look&&) const = delete;
    Painter With(const Look&&) const = delete;
    float U() const { return u_; }
    // the element drawn into (its gradient and falloff)
    void Into(const Element& e) { el_ = e; }
    // a box with its top-left and bottom-right corners cut by c u
    std::vector<P> CutBox(float x0, float y0, float x1, float y1, float c = 14) const;
    // a panel: its body (dimmed scene), raster, frame (neon band, white core, dark under), second line, hot corners, emitter
    void Panel(const std::vector<P>& pts);
    void Body(const std::vector<P>& pts, float dim); // (its first part alone: what is under an outline, darkened)
    // Panel's parts: its outline (the neon band, the second line, the hot corners) and its emitter (the top bar)
    void PanelOutline(const std::vector<P>& pts);
    void PanelEmitter(const std::vector<P>& pts);
    // Dark Mode's one thin line inside a closed outline (Look::edge), `v` of it
    void EdgeLine(const std::vector<P>& pts, int fam, float v = 1);
    // a line's, a rule's strength and its light in Dark Mode: Look::edge, none; else as asked
    float Quiet(float v) const { return k_.edge > 0 ? k_.edge : v; }
    float QuietGlow(float v) const { return k_.edge > 0 ? 0.0f : v; }
    // a panel's title: in Dark Mode in the look's own colour (Look::titleRgb), whole, else as any word
    float Title(float x, float y, const std::wstring& s, float px, const char* anchor, float tier)
    {
        return k_.titleRgb ? WordIn(k_.titleRgb, false, x, y, s, px, anchor, 1) : Word(x, y, s, px, anchor, tier);
    }
    // the look's panel in the box and its ornaments outside it (Look::form), in the version of the place it stands at (Stand)
    // (`step`: an outline with steps, a drawer's with its panel's: h2_drawer.h; its ornaments round `box`, the panel without the drawer)
    void HousePanel(float x0, float y0, float x1, float y1, const DrawerStep* step = nullptr, const DrawerBox* box = nullptr);
    std::vector<P> Outline(float x0, float y0, float x1, float y1) const;
    // a word's outer end x moved in (`dir` +1: rightward, -1: leftward) until its ink column on rows y0..y1 keeps `in` px
    // from every edge of a closed outline (by the true distance to each edge: a cut corner moves it in by its slant)
    float KeepIn(const std::vector<P>& outline, float x, float y0, float y1, float in, int dir) const;
    // how far that version's ornaments reach outside a panel (px): left, top, right, bottom
    float Reach(int side) const
    {
        if (side_ == kSideRight && (side == 0 || side == 2)) // (reflected: its left reach on the right)
            side = 2 - side;
        return side >= 0 && side < 4 ? FormHere().reach[side] * u_ : 0;
    }
    // where the panels drawn from now on stand (PanelSide): set per element by the frame, per panel by a kind that places
    // several. The key chips are the controller's buttons, the same everywhere (OW 5 Dec 18:49)
    void Stand(PanelSide s) { side_ = s; }
    PanelSide Side() const { return side_; }
    const Look& LookOf() const { return k_; }
    // (the player's glow, Look::glowK: for a glow painted outside the painter's own shapes; an event's light: never under the balance)
    float GlowK() const { return event_ ? std::max(1.0f, k_.glowK) : k_.glowK; }
    // ... of a light that lies over or between marks and cells: above 1 by its root (their neighbours' lights add up there: bright bars in
    // the gaps, a house's cells white, a wash over the names beside them)
    float GlowNear() const { return GlowK() > 1 ? sqrtf(GlowK()) : GlowK(); }
    // ... how far it reaches, of what it does at the balance
    float GlowWide() const { return 1 + (kGlow.wide - 1) * std::max(0.0f, std::min(1.0f, k_.glowK - 1)); }
    // the family the words' and icons' glow is in: kColGlow where the look sets Look::glow, else the frame's
    int GlowFam() const { return k_.glow[0] || k_.glow[1] ? kColGlow : kFamFrame; }
    // the voice the words are set in (Word, Width, LineHeight, Fit); returns the one it replaces
    int SetVoice(int v)
    {
        const int was = voice_;
        voice_ = v >= 0 && v < kVoices ? v : kBody;
        return was;
    }
    int VoiceOf() const { return voice_; }
    // the words' stress (Word; a game text's, h2_window.h WinStyle), in any voice: `bold` the letters once more kBoldOfEm of their em to the right (at
    // least 1 px: the ink wider, its left edge kept, as GDI thickens a face that has no bold), `under` a line under the whole word, its blanks too.
    // Neither changes a width (Width)
    void SetStress(bool bold, bool under) { bold_ = bold, under_ = under; }
    Atlas& AtlasOf() { return at_; } // (the texture it draws from: a kind places its own tiles, a cell pattern's)
    // the cell pattern CellOf lays into its cells (CellPattern; null: none); returns the one it replaces
    const CellPattern* SetPattern(const CellPattern* p)
    {
        const CellPattern* was = pat_;
        pat_ = p;
        return was;
    }
    bool PatternIsOver() const { return pat_ && pat_->over; } // (CellPattern::over: its caller lays it, PatternOver)
    bool PatternIsStraight() const { return pat_ && pat_->straight; }
    // the set pattern's lit copy alone over a cell, at `alpha` of its light (no body, no rim: a light laid over the copy the
    // cell drew, h2_arch.cpp's grain lift); nothing without a pattern
    void PatternOver(const std::vector<std::vector<P>>& parts, const std::vector<P>& outline, std::vector<V>& into, float alpha)
    {
        const size_t from = into.size();
        if (pat_)
            PatCopy(parts, outline.size() >= 3 ? outline : parts.empty() ? outline : parts[0], true, into, alpha);
        CutHole(into, from);
    }
    // a lit cell's body laid over what lies under it (CellRim::over): the meter lays CellCover's black under the lit cells, in
    // the bed layer of its slot (under the adding cells' layer), at the body's own strength, so the added body reads as laid over
    bool CellCovers() const { return rim_ && rim_->over; }
    void CellCover(const std::vector<std::vector<P>>& parts, std::vector<V>& into, float alpha)
    {
        if (!CellCovers())
            return;
        const size_t from = into.size();
        for (const std::vector<P>& q : parts)
            Fill(q, kColBlack, 0, alpha * std::max(0.0f, std::min(1.0f, rim_->bodyAlpha)), into);
        CutHole(into, from);
    }
    // the outline form CellOf draws its lit cells in (CellRim; null: the filled cell); returns the one it replaces
    const CellRim* SetRim(const CellRim* r)
    {
        const CellRim* was = rim_;
        rim_ = r;
        return was;
    }
    // the least size a word is set at in place of the floors (px; 0: the floors, Px): the current type role's own smallest
    // (kRoleLeastU, set by RoleAs); returns the one it replaces
    float SetLeast(float px)
    {
        const float was = least_;
        least_ = px;
        return was;
    }
    // the direction the cells' glows run along (GlowDir); returns the one it replaces
    GlowDir SetGlowDir(const GlowDir& a)
    {
        const GlowDir was = along_;
        along_ = a;
        return was;
    }
    // a round hole no cell's light enters (r 0: none): the cells a painter and those made With it draw (CellOf, CellBed,
    // PatternOver, CellGlow) end on it, cut clean; what else a caller paints as a cell's it cuts itself (CutHole: `into` from
    // `from` on, its triangles cut at the hole's edge, what lies inside left out). Returns the one it replaces
    struct Hole
    {
        float x = 0, y = 0, r = 0;
    };
    Hole SetHole(const Hole& h)
    {
        const Hole was = hole_;
        hole_ = h;
        return was;
    }
    // WORDS ALONG A CIRCLE (`on`; off: level, on whole pixels): a word placed at a point of a circle round (cx, cy) runs along
    // it - each letter upright on the circle's tangent at its own middle, its advance measured along the circle at the
    // capitals' middle height, the word's glow with it - so it keeps its distance from anything concentric. Every word, width
    // and ink measure inside the scope (ArcAs) is this one's: its letters are rasterised finer (kArcFine) and not set on whole
    // pixels, so its widths are a little other than the level word's. Returns the one it replaces
    struct Arc
    {
        bool on = false;
        float cx = 0, cy = 0;
    };
    Arc SetArc(const Arc& a)
    {
        const Arc was = arc_;
        arc_ = a;
        return was;
    }
    const Arc& ArcOf() const { return arc_; }
    void CutHole(std::vector<V>& into, size_t from = 0) const;
    void CutHole(Lists& l) const
    {
        for (std::vector<V>& v : l.v)
            CutHole(v);
    }
    // an open neon line `w` u wide in a family (`v` its strength)
    void Line(const std::vector<P>& pts, float w, int fam, float v);
    // the same with its glows scaled (0: none, a plain line) and its white core's strength (Line's: 0.5)
    void Line(const std::vector<P>& pts, float w, int fam, float v, float glow, float core);
    // a closed neon line round a convex ring, `w` u wide
    void Ring(const std::vector<P>& pts, float w, int fam, float v, float glow = 1);
    // a painter like this one drawing into other lists (a moving part's template)
    Painter With(Lists& out) const
    {
        Painter p(out, at_, src_, k_, u_, floor_, b_);
        p.voice_ = voice_, p.side_ = side_, p.hole_ = hole_, p.arc_ = arc_, p.up_ = this, p.scene_ = scene_, p.groundMost = groundMost;
        return p;
    }
    // ... with another look (the caller's, alive while the painter draws: a part with colours of its own)
    Painter With(Lists& out, const Look& look) const
    {
        Painter p(out, at_, src_, look, u_, floor_, b_);
        p.voice_ = voice_, p.side_ = side_, p.hole_ = hole_, p.arc_ = arc_, p.up_ = this, p.scene_ = scene_, p.groundMost = groundMost;
        return p;
    }
    // THE SCENE'S TYPE it draws in (SceneType: the frame sets it on every painter it makes; a painter made from this one takes
    // it) and what it gives: the one base (h2_onebase.h: s, the base's whole px), the words' floor, the frame's second line
    void SetScene(const SceneType& s) { scene_ = s; }
    const SceneType& Scene() const { return scene_; }
    const OneBase& Base() const { return scene_.base; }
    float TypeFloorPx() const { return scene_.floorPx; }
    float SecondLineU() const { return kSecondLineU; }
    // ... into this one's own lists and element (a part in the same block with a colour of its own)
    Painter With(const Look& look) const
    {
        Painter p = With(o_, look);
        p.el_ = el_;
        return p;
    }
    // a cell (convex): lit (filled, glows, flare, a lit top edge) or hollow (faint fill, outline, base line), into `into`
    // (the painter's cells, or a range's own list); `alpha` scales it (a range's partial cell)
    void Cell(const std::vector<P>& pts, int fam, bool lit, std::vector<V>& into, float alpha = 1);
    // a lit cell for a mark a few pixels wide (the cursor block's gun marks, its chip): Cell's raster body and its lit top
    // edge, its halo cut to `reach` u (Cell's 6 u and 22 u halo and its sideways flare, round a mark smaller than they are,
    // run the marks together into one white blot: the bench, 6 Dec 2026)
    void SmallCell(const std::vector<P>& pts, int fam, std::vector<V>& into, float alpha = 1);
    // how far a lit cell's halo (its 6 u x 0.40 glow) stays bright outside its body (u): 3.4 u lit over the chrome by 0.35
    // at 1920 x 1080 (flbench core --insets' light level, the card's bars, PANELPAD 5 Dec 2026); the panels' spacing keeps
    // a meter's cells that far inside the content's ends (h2_panels_card.cpp)
    static constexpr float kCellLight = 3.5f;
    // a cell of convex parts round one outline (a house's arch cell: a chevron is two): each part filled as a cell, the
    // hollow form's outline drawn once along the whole outline (one part: Cell). `rimK`: a lit outline cell's (CellRim)
    // edges, one a number (outline[i] -> outline[i + 1]): 0 an edge its neighbour draws (h2_kinds.h CellShape::rimK)
    void CellOf(const std::vector<std::vector<P>>& parts, const std::vector<P>& outline, int fam, bool lit, std::vector<V>& into, float alpha = 1,
                const std::vector<float>* rimK = nullptr);
    void CellBed(const std::vector<P>& pts);
    void Mark(float x, float y, float s, bool hollow = false); // a hostile triangle pointing right
    void Ink(const std::vector<P>& pts, float a = 1);           // white-hot
    void InkLine(const std::vector<P>& pts, float w, float a = 1);
    void Fill(const std::vector<P>& pts, int fam, float mixWhite, float a, std::vector<V>& into); // a plain convex fill
    // a plain line `w` px wide along an open path, its middle `c` px to the path's left, both edges smooth at any slope (a
    // profile row across it, the neon band's own edge: one row a width, the same texture as Fill - no draw more), into `into`
    // (`of`: Strip's)
    void SoftLine(const std::vector<P>& pts, float c, float w, int fam, float mixWhite, float a, std::vector<V>& into, std::vector<uint16_t>* of = nullptr);
    // a band laid rung by rung between two edges (a ribbon in the world as the screen shows it): the light across it is the
    // profile f(o, k), o -1 at `a` to 1 at `b` (f null: flat; a join's rung: oa .. ob), each end its own colour and, where the
    // band wears a sheet that lies along it (LightPlace::along), its place there
    struct Rung
    {
        P a, b;
        uint32_t ca = 0, cb = 0;
        float ua = 0, ub = 0;
        float oa = -1, ob = 1;
    };
    void Band(const std::vector<Rung>& rungs, const char* name, Atlas::ProfileFn f, std::initializer_list<float> k, std::vector<V>& into);
    // a key chip (a cut box in the glyph's family, its letter); returns its width
    float Chip(float x, float y, const std::wstring& s, int fam);
    // a key chip in its button's own shape (h2_buttons.h: one cap, or a chord's caps side by side 4 u apart), SignH()
    // tall and each cap its measured w / h wide, filled and lit as Chip; its word or mark inside, the word beside the cap
    // when it does not fit (never shrunk, the shape never stretched); never the house's form, never mirrored; a row with
    // no measured outline: Chip's box with the family's word. Returns its width; `draw` false: only measured (the one size
    // every chip's row and measure uses). Each cap's light, mark and word in its maker's colour (h2_buttons.h ButtonRgb;
    // Look::faceColours 0: none), a button with none and every key in the key grey
    float Face(float x, float y, const ButtonFace& f, bool draw = true);
    // where Face sets cap `r`'s word (w x hh px, its top at y): true and its middle `wx` px from the cap's left when the
    // letters' own ink (InkRows, InkCols: as Word sets them) clears the outline by the neon's band and a pixel; false: beside
    bool FaceWord(const ButtonRow& r, float w, float hh, float y, const std::wstring& s, float px, float& wx, float* off = nullptr);
    // Word's "mm" y (from a cap's top, hh px tall) and x (from a box's left, w px wide) that centre the word's real ink on it
    float FaceWordY(const std::wstring& s, float px, float hh);
    float FaceWordX(const std::wstring& s, float px, float w);
    // a D-pad's outline in a pad family's own shape (h2_buttons.h; the DualSense's four keys), its cross `span` px across,
    // centred, a line `w` u wide (the pad sub-panel's middle mark); false: no row for the family (nothing drawn)
    bool PadMark(float cx, float cy, float span, int family, float w, int fam, float a);
    // a weapon group's number on its round plate, the plate's middle at (cx, cy) (the maintainer, 23 Dec 2026: "All round"): the group in hand the filled
    // yellow with its digit dark, another its outline and its digit in the group's colour
    void GroupMark(float cx, float cy, int group, bool held, float tier = 1);
    // a part of a circle's line, `share` 0..1 of it clockwise from twelve o'clock, its outer edge `r` px round (cx, cy) (whole px), `wide` px: baked once a
    // size in the atlas (its edges soft over a px; `soft`: one more px of it all round, faint - what lies under it), then two triangles, five at most for
    // a part of it. False: no room in the atlas
    bool Dial(float cx, float cy, float r, float wide, float share, int fam, float mixWhite, float a, std::vector<V>& into, bool soft = false);
    // a sign is kChipOverLetters of its letters' size (from 1.21 up a mouse button's outline widens by a seventh to a half to keep its name clear
    // of its round corner; at 1.12 too); kSignU: its height in its group's unit (GroupU), so a word of 17 of them is the size of its letters
    static constexpr float kChipOverLetters = 1.45f, kChipWord = 1.18f, kSignU = 17 * kChipOverLetters;
    float SignH() const { return scene_.sign; }
    float LabelPx() const { return scene_.sign / kChipOverLetters; } // the letters in a sign, and the word beside it
    float GroupU() const { return scene_.sign / kSignU; }            // the unit of what belongs to a sign, whatever unit its panel has
    float KeyW(const std::wstring& s) { return Width(s, Px(LabelPx())) + 16 * u_; }   // Chip's width
    // a ring round a group's plate (what a weapon's reload fills; RingR its outer radius), a sign high; the plate's width: inside the ring's rim and a
    // dark line within that
    float RingR() const { return floorf(SignH()) / 2; }
    float GroupW() const { return 2 * (RingR() - std::max(2.0f, roundf(2.6f * GroupU())) - 1); }
    // WHAT ONLY LOOKS LIKE A SIGN: the crosshair's group digit (h2_middle.cpp) and the buttons inside the drawing of the controller (h2_padpic.cpp),
    // each a part of its own picture, sized by it. How high round letters of `px`: closed round a word that stands on the text floor, down to
    // kChipWord of the word's em (seen at 800 x 600, 9 Dec 2026)
    float OwnChipH(float px) const { return std::max(std::max(px, least_ > 0 ? least_ : floor_) * kChipOverLetters, Px(px) * kChipWord); }
    float OwnFace(float x, float y, const ButtonFace& f, float px, bool draw) { return FaceAt(x, y, f, OwnChipH(px), px, draw); }
    // how far a key chip's neon (Chip's Neon, its 6 u glow) stays bright outside its box (u): 2.2 u lit over the chrome by
    // 0.7 at 1920 x 1080 (flbench core --insets' core level, PANELPAD 5 Dec 2026), its whole u; the panels' spacing counts
    // it as the chip's ink (h2_panels_list.cpp, h2_panels_weapons.cpp); the group chip is filled, no neon
    static constexpr float kChipLight = 2;
    // a status word between its two tint lines, each as far from its letters' ink (Look::tabGap); returns its advance.
    // `above`: the foot of the ink standing over it (the card: the name's), the gaps shrinking together to stay nearer the
    // word than that ink; NaN: none
    // `fam`: its lines' family and its word's (kColTint: the tint, as every status word; a family: that family half way to
    // white - the data-unknown stand-in's neutral key grey, h2_standin.h)
    float Status(float x, float y, const std::wstring& s, float px, bool right, float above = NAN, int fam = kColTint);
    // a convex shape filled with the look's scan rows (the panels' raster: lit rows at `lit`, the dark row between at lit x
    // Look::gap) in a family mixed toward white, into `into` (the data-unknown stand-in's ghost)
    void Ghost(const std::vector<P>& pts, int fam, float mixWhite, float lit, std::vector<V>& into) { Rows(pts, fam, mixWhite, lit, k_.gap, into); }
    // a lit cell's own glow again at `a`
    // (of a cell of several convex parts its one light: its parts' own would lie over each other's bodies and the next cells')
    void CellGlow(const std::vector<std::vector<P>>& parts, int fam, float a, std::vector<V>& into)
    {
        const size_t from = into.size();
        std::vector<P> all;
        for (const std::vector<P>& p : parts)
            all.insert(all.end(), p.begin(), p.end());
        CellLight(all, fam, a, into);
        CutHole(into, from);
    }
    // ... as an event's flash: the events' light stands at every value of the player's glow, at None as at the balance (Look::glowK)
    void EventGlow(const std::vector<std::vector<P>>& parts, int fam, float a, std::vector<V>& into)
    {
        event_ = true;
        CellGlow(parts, fam, a, into);
        event_ = false;
    }
    // the painter's words stand in a panel (`in`: its outline was drawn in an earlier paint; `chrome`: the painter that draws it in this
    // one): a word over the open view has no panel's light round it to part (kGlow.wordDark)
    void StandInPanel(bool in, const Painter* chrome) { inPanel_ = in, chrome_ = chrome; }
    bool InPanel() const
    {
        for (const Painter* q = this; q; q = q->up_)
            if (q->inPanel_ || q->boxes > 0 || (q->chrome_ && q->chrome_->boxes > 0))
                return true;
        return false;
    }
    // how the lit cells painted next light: kLightRow a straight row as one thing (RowLight); kLightEach each its own share of the row's, for
    // a meter that keeps its cells' vertices apart and draws the lit ones alone (h2_panels.cpp Meter); kLightNone not at all (RowGlow
    // lays it). Returns the one it replaces
    enum { kLightRow, kLightEach, kLightNone };
    int SetCellLight(int how)
    {
        const int was = cellLight_;
        cellLight_ = how;
        return was;
    }
    // the light that stands in a gap between two lit things (kGlow.cross), a step more at More; 0 without a glow
    float Cross() const { return std::min(1.0f, kGlow.cross * GlowNear()); }
    // the cells painted now stand in a straight row (its light one: RowLight), and the way it runs
    bool CellsJoin() const { return !along_.round && !rim_ && !(pat_ && pat_->side) && !(hole_.r > 0); }
    GlowDir CellsAlong() const { return along_; }
    // a straight row's light alone: `lit` of its cells, the last by its share (a row whose cells lie in several lists)
    void RowGlow(const std::vector<std::vector<P>>& cells, float lit, int fam, std::vector<V>& into)
    {
        for (size_t i = 0; i < cells.size() && static_cast<float>(i) < lit; ++i)
            CellLight(cells[i], fam, std::min(1.0f, lit - static_cast<float>(i)), into);
    }
    void EventRowGlow(const std::vector<std::vector<P>>& cells, float lit, int fam, std::vector<V>& into) // (a flash's: as EventGlow)
    {
        event_ = true;
        RowGlow(cells, lit, fam, into);
        event_ = false;
    }
    // (small symbols over the open view, the launchers at the cursor: less light, or it fills them)
    Look CalmGlow() const
    {
        Look k = k_;
        k.glowK *= 0.4f;
        return k;
    }
    // A LINE'S GLOW ALONE, of a line (or a ring) from `lo` to `hi` px of `pts` (Neon's and every thin line's: kGlow's). `share`: how much
    // of it (1: the table's); `wide` false: without its 30 u one (a mark a few px long over the open view); `fall`: Neon's; `outer`: a ring's
    // light outward, of its light inward (a list's plates: Painter::Cross of it in the gap between two)
    void LineGlow(const std::vector<P>& pts, bool closed, float lo, float hi, int fam, float v, std::vector<V>& into, float share = 1, bool wide = true,
                  bool fall = false, float outer = 1, bool inward = true);
    // the status tablet's measures: its lines reach kStatusOver u past the word's ends; StatusReach the px its lines stand
    // over its capital and under its baseline (their gap, whole pixels, and the line's width; no ink above to shrink it)
    static constexpr float kStatusOver = 7;
    // (whole pixels of the one base, h2_onebase.h: x s in flight; s 1 off it, the screen's own as before)
    float StatusGap() const { return scene_.base.RoundLeast(k_.tabGap * u_, 1); }
    float StatusLine() const { return scene_.base.RoundLeast(1.4f * u_ * 2, 1) / 2; }
    float StatusReach() const { return StatusGap() + StatusLine(); }
    // the columns a word's letters ink at a size in the current voice, from its pen's start as Word sets it (tabular
    // digits; the glyphs' columns at half coverage or more, like InkRows); false: no font, or no letter inks. A slanted
    // face's last letter can ink past the word's advance (Width): a word set by its right end moves in by that much. `drawn`: from the
    // pens they have on this screen (where a word is set); else the base's x s (what is decided by it is decided alike on every screen)
    bool InkCols(const std::wstring& s, float px, float& left, float& right, bool drawn = false);
    // the rows a word's letters ink at a size in the current voice, from its line's top (its glyphs' rows at half
    // coverage or more as the face rasterised them: what the eye sees; nothing placed in the atlas); false: no font, or no
    // letter inks. `drawn`: as they stand on this screen, not the one base's x s (a small screen's letters stand up to 2 px lower)
    bool InkRows(const std::wstring& s, float px, float& top, float& bottom, bool drawn = false);
    // a word: anchor "la" "ra" "ma" "lm" "rm" "mm" (left / right / middle, at its line's top or middle), `tier` 1 / 0.86 /
    // 0.75; `tone` 0 ice white, 1 dark (no stroke, no glow), 2 the tint, 10 + a family: that family half way to white
    // (a chip's letter). Into `words` (its stroke, its glow): the
    // painter's lists, or another (the live words). Digits are tabular. Returns its width.
    float Word(float x, float y, const std::wstring& s, float px, const char* anchor, float tier = 1, int tone = 0, Lists* into = nullptr,
               bool glow = true);
    // a word as Word's tone 0 but its letters in `rgb` (0xRRGGBB; a name in its standing's colour, h2_model.h NameRgb),
    // `lift` true: that colour half way to the look's white (Word's family tone, Look::glyMix); its stroke and glow as ever
    float WordIn(uint32_t rgb, bool lift, float x, float y, const std::wstring& s, float px, const char* anchor, float tier = 1,
                 Lists* into = nullptr);
    float Width(const std::wstring& s, float px);
    // what `make` measures in this voice at `px` (the word `id` stands for), measured once and kept: asked again it looks no letter up
    float WidthKept(int id, float px, float (*make)(Painter&, float));
    void Ready(const std::wstring& s, float px); // its letters placed in the texture, nothing drawn (a row not in view yet)
    float LineHeight(float px);
    std::wstring Fit(const std::wstring& s, float px, float room); // cut with "..." to fit `room` px
    // a word's size: never under the floors (FloorPx), or in a role with its own smallest (kRoleLeastU) never under that
    float Px(float px) const { return std::max(px, least_ > 0 ? least_ : FloorPx()); }
    // the floors every word stands on, a role's own smallest aside: the elements' smallest step and the text floor
    float FloorPx() const { return std::max(floor_, scene_.floorPx); }
    // an item's own picture centred at (cx, cy), `size` px square (its line and its dark edge stand round that), by Look::item:
    // its own colours, the line in family `fam`. ReadyItem: placed in the texture, nothing drawn (a row not in view yet).
    // False: Atlas::ItemUv's reasons. Both in h2_itemlook.cpp
    bool Item(int id, const Picture* pic, float cx, float cy, float size, int fam = kFamFrame);
    // ... darkened toward its foot: its own colours whole down to y0, times `dark` (0 black to 1 whole) from y1 on, from the one to the
    // other between, with no line round it (a picture's strip under the words over it: WinCard::picForm)
    bool ItemFoot(int id, const Picture* pic, float cx, float cy, float size, float y0, float y1, float dark);
    bool ReadyItem(int id, const Picture* pic, float size);
    // a game's mark (id) centred at (cx, cy), `size` px square, in the HoloHUD language - the one rule for every one HUD 2
    // shows (warning art, the own ship, a comm portrait; an item's picture: Item above): its shape converted by its
    // kind's set (Look::pic[kind], PicLook: Atlas::PictureUv's mask) in family `fam`, a dark keyline under it, a bloom of
    // its own light and a glow round it; false: not given (or a kind out of range). `rgb`: its colour in place of the family's
    // (a contact's standing: WordIn's rule)
    bool Pic(int id, const Picture* pic, float cx, float cy, float size, int fam = kFamFrame, int kind = kPicAsset, const uint32_t* rgb = nullptr);
    // a host-rendered picture (PicLook's note) by its kind's set: its scan rows for a picture `size` px tall - bands of
    // whole raster periods on the screen's grid (about size / rows px: no beat with the raster's own rows), lit and dim
    // alternating (none when lit = dim); false: a kind out of range or a number not finite
    struct HostRows
    {
        float lit = 1, dim = 1, band = 0; // band: its height (px), 0 no rows
        float At(float y) const { return band > 0 && static_cast<int64_t>(floorf(y / band)) % 2 ? dim : lit; }
    };
    bool HostRowsOf(int kind, float size, HostRows& out) const;
    // and its ink at x in family `fam`: `own` a picture in its own colours (white leaves them as they are: the way from the
    // family's colour to plain white is the set's `white`), else a light form (Pic's ink: white x Look::glyMix of the way
    // to Look::white). A kind out of range: white
    uint32_t HostInk(int kind, int fam, float x, bool own) const;
    // ---- the comm panel's parts (h2_comm.cpp)
    // the body's raster rows alone (Panel's own), so a body can be drawn without its frame; `sides` false: each row one
    // quad at the body's inner light (the brighter sides left out: a third of the vertices); `light` of the panels' light
    void Raster(const std::vector<P>& pts, bool sides = true, float light = 1);
    // one quad in a family's colour (the white texel): alpha `aFrom` on the edge a0-a1, `aTo` on b0-b1 (a light fan)
    void Fan(P a0, P a1, P b0, P b1, int fam, float aFrom, float aTo, std::vector<V>& into);
    // a bar of light across a part at `at`, `h` its half-width vector across: alpha `a` inside, its sides fading to 0 over
    // kRollShare of the half-width (at least 3u) centred on the part's edges, falling to 0 at `back` (its trail) and at
    // `front` (the trail in four pieces, the front in one: 15 quads; the rolloff, Roll: no hard edge - the stand-in's sweep)
    void Glint(P back, P at, P front, P h, int fam, float a, std::vector<V>& into);
    // a quad of a texture the host owns (uv 0..1 of its picture: never copied into the atlas), into an element's host list
    void TexQuad(const P q[4], const uint32_t argb[4], const float uv[8], std::vector<V>& into) { Quad(into, q, argb, uv); }
    int RowPeriod() const { return Period(); } // the raster's period (px)
    uint32_t Col(int fam, float x) const;
    Lists& Out() { return o_; }
    // what failed while painting (a non-finite point, a font the source could not make, the atlas full): the element
    // fails alone (its lists dropped by h2_frame)
    bool ok = true;
    std::string why;
    // a colour of the situation was asked (Col of kFamFrame or kFamCalm): set by Col, never cleared by the painter. h2_frame
    // clears it before a words block or a live word is made and keys that block on the situation's colours only when set
    // (fails closed: a word that inks in the frame's colour is made again when it changes; the hudlook lane, 9 Dec 2026)
    mutable bool usedSit = false;
    mutable int outlines = 0;     // lit outlines drawn (a panel's, a chip's, a button face's): the whole-HUD looks' count
    mutable int boxes = 0;        // of them the panels' and boxes' outlines (Painter::PanelOutline, the comm ring)
    mutable int cuts = 0;         // words it cut to their room, "..." at their end (Fit): said in the frame's report, none wanted
    // keycaps drawn (Chip's, Face's: a key's name, a mouse button's, or - worst - a pad button's, "DL"): a pad's frame must have
    // none (OW 2573: a pad button is its icon; OW 2456: a sign is what the hand presses; tools\bench\flight\draw.cpp Judged fails
    // a pad's scene with one)
    mutable int padWords = 0;
    // how high the signs it drew stand (keys, pad buttons, the yellow digits; px; 0: none): one height, the frame's sign (Judged)
    struct SignSpan
    {
        float lo = 0, hi = 0;
        void Take(float h) { lo = lo > 0 ? std::min(lo, h) : h, hi = std::max(hi, h); }
    };
    mutable SignSpan signs;
    const Painter* up_ = nullptr; // the painter this one was made from (With): its usedSit is set too (a copy lives in its scope)
    // THE SHEET THE FRAME'S COLOUR COMES FROM (h2_light.h; LitAs): set, what is painted into this painter's own light layers in
    // the frame family is painted white and wears it - its colour of the moment, a hit's red, every moving light - so no
    // change of them makes a block again (Col asks no situation's colour then). The frame sets an element's own on its
    // kept-block painter; a painter made from it (With: a moving part's template, the warning box's alarm painter) has none
    int sheet = -1, sheetKind = kLightLine;
    // the light inside a panel's outline - its raster (Panel: Raster's `light`), its second line (PanelOutline, x
    // Look::second) and the emitter's light falling from the top edge (PanelEmitter, 7 u down, 9 u blur): 1 for every
    // panel; less for a plate lower than those lights' falls from its top and foot edges (the raster's 3 x 12 u), where
    // they meet over the whole body under the words (a notice's one-row plate, h2_edges.cpp BodyNotice)
    float bodyLight = 1;
    // Panel draws its frame alone, no dark and no raster: something of the game's stands in front of its ground and behind its
    // frame, the ground under that being whoever draws under the game's own (a page's free pane: h2_window.h WinPane::ground)
    bool frameOnly = false;
    // the most a panel's body hides of the scene behind it (Body; Dark Mode's black included): 1 as ever, kRunsOnGround under a page the
    // game runs on behind (h2_window.h Window::runsOn); a painter made from this one (With) takes it
    float groundMost = 1;
    // the light ON a panel's edges that reaches past its outline - the emitter's white band on the top edge and its flare
    // sideways past the corners (PanelEmitter), the corners' hot strokes and glow (PanelOutline): 1 for every panel; less
    // for a plate that should read calm (a notice's, h2_edges.cpp BodyNotice; the maintainer 19 Dec, OW 2233: "The glow
    // effect on those plates is kind of overkill")
    float edgeLight = 1;
    // the outline's own light - its band, its glows and its fringe (PanelOutline's Neon): 1 for every panel; less for a plate
    // whose words must stay its brightest thing (a notice's, h2_edges.cpp BodyNotice; the maintainer 19 Dec, OW 2234: "Make
    // sure the text inside isn't overshadowed by the glow")
    float rimLight = 1;

  private:
    SceneType scene_; // (SetScene)
    // a part painted into `into`: painted white (Col) and wearing the sheet, when it is in the frame family and the light
    // layer (never the cells: a meter's partial cell is a copy of its kept cell's vertices, h2_panels.cpp)
    bool Wears(int fam, const std::vector<V>& into) const { return sheet >= 0 && fam == kFamFrame && !white_ && &into == &o_.v[kLLight]; }
    struct Worn
    {
        Painter& p;
        size_t at = 0;
        bool on;
        Worn(Painter& painter, int fam, const std::vector<V>& into) : p(painter), at(into.size()), on(p.Wears(fam, into))
        {
            p.white_ = p.white_ || on;
        }
        ~Worn()
        {
            if (on)
                p.o_.Wear(kLLight, at, p.sheet, p.sheetKind), p.white_ = false;
        }
        Worn(const Worn&) = delete;
        Worn& operator=(const Worn&) = delete;
    };
    bool white_ = false;
    void AsksSit() const; // (usedSit, here and up the painters this one was made from)
    // one cap of a Face as Face placed it (its box; its word's middle `wx` px from its left, `inside` it or beside it; the
    // size asked): drawn in the key grey's colours, its word in `tone` (Word's)
    struct CapBox
    {
        float x, y, w, h, wx;
        bool inside;
        float asked;
    };
    float FaceAt(float x, float y, const ButtonFace& f, float hh, float asked, bool draw);
    void Signed(float h) const;
    void FaceCap(const ButtonRow& r, const std::wstring& s, const CapBox& b, int tone);
    Lists& o_;
    Atlas& at_;
    FontSource src_;
    const Look& k_;
    float u_, floor_, b_;
    float least_ = 0; // (SetLeast)
    bool event_ = false; // (EventGlow)
    int voice_ = kBody;
    bool bold_ = false, under_ = false;
    bool inkOn_ = false; // (WordIn's colour for the one word it sets)
    uint32_t ink_ = 0;
    const CellPattern* pat_ = nullptr;
    const CellRim* rim_ = nullptr;
    GlowDir along_;
    Hole hole_;
    Arc arc_;
    // a cell's frame by along_: its middle, the direction along its source and its up (away from a round source's centre)
    void FrameOfCell(const std::vector<P>& pts, P& mid, P& t, P& up) const;
    // its side's two ends: the points within a quarter of its height of its top (up > 0) or foot (up < 0), first and last along t
    void SideOf(const std::vector<P>& pts, bool top, P& a, P& b, P* upOut = nullptr) const;
    PanelSide side_ = kSideGeneric;
    const PanelForm& FormHere() const // (its look's version where it stands)
    {
        const HouseForm& f = k_.form ? *k_.form : BaseForm();
        return side_ == kSideGeneric ? f.generic : f.left;
    }
    Element el_;
    // a cell's flat frame on the band's circle: the radial (u) and along (w) directions at its middle angle (its outline's
    // range), `sg` the side (along runs outward from the crown); the texture a plain linear map of the screen in it
    struct PatFrame
    {
        float sg = 1, ux = 0, uy = -1, wx = 1, wy = 0;
        float at = 0; // (a tile along several cells: this cell's part, CellPattern::along)
        float mid = 0, size = 1; // (one tile for cells of several sizes, CellPattern::fit: this one's middle radius, its height of the tile's)
        float cx = 0, cy = 0;    // (the circle's centre; a straight cell's: its box's middle)
    };
    PatFrame PatFrameOf(const std::vector<P>& outline) const;
    // the pattern's texture coordinates at (x, y) in a cell's frame (CellPattern)
    void PatUvAt(float x, float y, const PatFrame& f, const float box[4], float& u, float& v) const;
    void PatKnock(std::vector<V>& into, size_t from, const PatFrame& f); // the lit body's rows from `from` on: the knock-out
    void PatCopy(const std::vector<std::vector<P>>& parts, const std::vector<P>& outline, bool lit, std::vector<V>& into, float alpha);
    void CellParts(const std::vector<std::vector<P>>& parts, const std::vector<P>& outline, int fam, bool lit, std::vector<V>& into, float alpha,
                   const std::vector<float>* rimK); // (CellOf's cell)
    void RimCell(const std::vector<std::vector<P>>& parts, const std::vector<P>& outline, int fam, std::vector<V>& into, float alpha,
                 const std::vector<float>* rimK); // (a lit cell, CellRim)
    // the face of the voice at the asked size (floored, the type's scale) and what a texel of it is of a pixel: 1 level; along
    // a circle under kArcFine px em half, the face twice as large - a small letter turned a few degrees and sampled between its
    // texels goes soft, one of twice its pixels keeps its edges
    struct TypeAt
    {
        Atlas::Font* f = nullptr;
        float k = 1;
        float light = 1; // (a small label's: kSmallLabelLight)
    };
    // SMALL LABELS (OW 1131, "Yes, the rule"): in a house's type a quiet word whose capitals stand under 12 px takes the medium cut
    // (the house's Body) in place of the thin one, and less light for it: thin strokes break up at that size, and it stays quiet
    static constexpr float kSmallLabelCap = 12, kSmallLabelLight = 0.8f, kCapOfEm = 0.75f; // (the size scale's capitals: Agency FB Bold's)
    // (measured 12 Dec on the plate's words, SHIELDS DOWN over fight.txt, base and BR: the letters' mean gradient doubled
    // over not, at an em of about 14 / 26 / 35 / 52 px (800x600 / 1920x1080 / 2560x1440 / 3840x2160): +2.7..3.8 %,
    // +2.3..5.1 %, +1.3..2.9 %, +0.7..0.8 %; 40 px em: where the gain falls under 1 %, and the larger face is not paid for)
    static constexpr int kArcFine = 40;
    TypeAt TypeFor(float asked);
    // THE ONE BASE's words (OW 2074-2080): in flight, a level word in the base's face, the screen's s = H / 1080 (else 0); and
    // the face 1920x1080 draws `asked` with (its em and stroke at the base's unit u / s; the text table's, PenBaseEm). Word
    // draws each letter in the face at that em x s, or a step under it where its letters would touch (DrawnFace), placed by PenWalk; Width is the base's x s
    float PenScale() const;
    TypeAt FloorType(float asked, float s);
    Atlas::Font* DrawnFace(const Atlas::Font& base, float s);
    // (when letters stand apart: at most this share of a sentence's neighbours touch, and the mean gap is a px and this share of the em; when they
    // run together: more than kTouchBad of them touch; no face is made smaller than kApartFloor px for it; ink the eye sees in a gap: coverage)
    static constexpr float kTouchMost = 0.03f, kTouchBad = 0.05f, kGapOfEm = 1 / 17.0f;
    static constexpr int kApartFloor = 9, kInkSeen = 96;
    struct Neighbours
    {
        float gap = 0, touch = 0;
    };
    static Neighbours Apart(const Atlas::Font& base, const Atlas::Font& drawn, float s, int track);
    static PenLetter LetterOf(const Atlas::Font& drawn, const Atlas::Glyph& g, wchar_t c, int baseAdvance);
    void Fail(const std::string& w);
    float Falloff(float y) const;
    int Prof(const char* name, Atlas::ProfileFn f, std::initializer_list<float> k, float o0, float o1, float fade0 = 0, float fade1 = 0);
    // THE ROLLOFF (one rule for every light HUD 2 draws, in every look; the maintainer, OW 5 Dec 18:49: "glow, bloom etc don't
    // just "cut off". They all need a fully transparent rolloff"): every glow's profile reaches exactly 0 inside its own reach
    // (a light reaching `reach` px past where it starts to fall fades to 0 over the outer kRollShare of it: Atlas::Profile), an
    // open line's glow runs on past its ends to 0 (Strip's `ends`), a light quad's edges fade to 0 across it (the lit cell's
    // flare); a ring, or a line that closes on its first point, glows round its convex hull (its notches' strips would turn over
    // into hard wedges), its inner reach unfaded where the middle holds it (the strips meet there)
    static constexpr float kRollShare = 0.4f;
    static float Roll(float reach) { return reach > 0 ? kRollShare * reach : 0.0f; }
    // a strip along a convex ring (closed; offsets outward positive) or a polyline (offsets to the left), from offset o0 to
    // o1 on profile `row`, coloured by `fam` (mixed toward white), its alpha x the falloff to the power `fall` (0 none);
    // `ends` > 0: a polyline's light run on that far past each end to 0 (a glow's, the rolloff: its own reach); `of`: which of
    // `pts` each vertex laid into `into` stands by, one for one (Lists::of)
    void Strip(const std::vector<P>& pts, bool closed, int row, float o0, float o1, int fam, float mixWhite, float alpha, int fall,
               std::vector<V>& into, float ends = 0, std::vector<uint16_t>* of = nullptr);
    // (`glow`: the share of kGlow's line it glows with)
    void Neon(const std::vector<P>& pts, bool closed, float lo, float hi, int fam, float v, float core, float glow, float k, bool fall);
    void LineGlows(float lo, float hi, float share, float& b1, float& b2) const; // (kGlow's line for one so wide, the player's setting in it)
    // Neon's glow alone (its 6 u and 30 u glows, the same reach and profile; no dark under, band or core) round a key chip in
    // its button's shape, its band `lo`..`hi` px from the convex hull of the outline's points `all` (Strip's rings must be
    // convex; nor can a glow follow a notch a few px across: the true outline is stroked glow-less, Face, PadMark). Outside:
    // on the hull grown 1 px with round corners (a mitre at a sharp corner runs a glow reaching ~37 u out as a ray); inside:
    // on the hull moved in, its soonest folding edges cut away (a strip reaching in past a corner's radius folds and draws
    // twice: a star at every rounded corner), the two meeting on one line (h2_buttons.h ButtonGlowRing, ButtonCore)
    void ButtonGlow(const std::vector<P>& all, float lo, float hi, int fam, float v, float k);
    void KeyDark(std::vector<P> part, const Element& b); // (the dark under a key's word, over every light)
    void Halo(const std::vector<P>& pts, float s1, float g1, float s2, float g2, int fam, float a, std::vector<V>& into);
    void SideLight(const CellRim& k, float least, std::vector<V>& into, size_t from) const; // (the light from `from` on, `least` of it toward the other band)
    void CellLight(const std::vector<P>& pts, int fam, float a, std::vector<V>& into); // (every lit cell's glow: kGlow's cell)
    // a straight row's one light (RowLight: the next cell of it joins): its cells, its ends along the row, where it lies in its list
    struct RowCell
    {
        std::vector<P> pts;
        float l, r, a;
    };
    struct RowLit
    {
        const std::vector<V>* into = nullptr;
        std::vector<std::pair<size_t, size_t>> runs; // where its light stands in it (first, count)
        int fam = 0;
        float d0 = 0, d1 = 0, l = 0, r = 0, x = 0, y = 0; // (x, y: its first vertex, so a list emptied or moved since is told)
        std::vector<RowCell> cells;
    };
    RowLit row_;
    int cellLight_ = kLightRow;
    // THE LIGHT LAID WHILE THIS STANDS is made deeper in its colour at its end (kGlow.deep), once: a scope inside another leaves it to that one.
    // `on` false: left as it is (a light that lies over another meter)
    struct Deepened
    {
        Painter& p;
        std::vector<V>& l;
        const size_t from;
        const bool mine;
        Deepened(Painter& q, std::vector<V>& into, bool on = true) : p(q), l(into), from(into.size()), mine(on && !q.deepening_) { p.deepening_ = p.deepening_ || on; }
        ~Deepened();
        Deepened(const Deepened&) = delete;
        Deepened& operator=(const Deepened&) = delete;
    };
    bool deepening_ = false; // (Deepened)
    bool inPanel_ = false; // (StandInPanel)
    const Painter* chrome_ = nullptr;
    void RowLight(const std::vector<P>& pts, const P& t, const P& up, float d0, float d1, float near, float g1, float s2, float g2, int fam, float a,
                  std::vector<V>& into);
    int HollowLine(const std::vector<P>& whole, float& a, float b); // (a hollow cell's line inside its outline: its profile, `a` its inner reach)
    void Rows(const std::vector<P>& pts, int fam, float mixWhite, float lit, float gapK, std::vector<V>& into);
    void SoftBox(float x0, float y0, float x1, float y1, float s, int fam, float a, std::vector<V>& into);
    float Inner(const std::vector<P>& pts) const; // how far inside a ring a strip may reach
    int Period() const;
    void Quad(std::vector<V>& l, const P* p, const uint32_t* argb, const float* uv);
    V Vx(float x, float y, uint32_t argb, float u, float v);
};
// a role's voice for the words set inside a scope, the one before it back at its end (the roles: tools\bench\type_scheme.tsv
// `role` rows - measure and draw a word in the same scope, so its width is its voice's)
struct VoiceAs
{
    Painter& p;
    int was;
    VoiceAs(Painter& painter, int v) : p(painter), was(painter.SetVoice(v)) {}
    ~VoiceAs() { p.SetVoice(was); }
    VoiceAs(const VoiceAs&) = delete;
    VoiceAs& operator=(const VoiceAs&) = delete;
};
// the stress of the words set inside a scope (Painter::SetStress), none again at its end
struct StressAs
{
    Painter& p;
    StressAs(Painter& painter, bool bold, bool under) : p(painter) { p.SetStress(bold, under); }
    ~StressAs() { p.SetStress(false, false); }
    StressAs(const StressAs&) = delete;
    StressAs& operator=(const StressAs&) = delete;
};
// a cell pattern for the cells painted inside a scope (Painter::SetPattern), the one before it back at its end
struct PatternAs
{
    Painter& p;
    const CellPattern* was;
    PatternAs(Painter& painter, const CellPattern* pat) : p(painter), was(painter.SetPattern(pat)) {}
    ~PatternAs() { p.SetPattern(was); }
    PatternAs(const PatternAs&) = delete;
    PatternAs& operator=(const PatternAs&) = delete;
};
// the outline form for the cells painted inside a scope (Painter::SetRim), the one before it back at its end
struct RimAs
{
    Painter& p;
    const CellRim* was;
    RimAs(Painter& painter, const CellRim* r) : p(painter), was(painter.SetRim(r)) {}
    ~RimAs() { p.SetRim(was); }
    RimAs(const RimAs&) = delete;
    RimAs& operator=(const RimAs&) = delete;
};
// the light map's sheet and kind for what is painted inside a scope (Painter::sheet), the ones before them back at its end
struct LitAs
{
    Painter& p;
    int wasSheet, wasKind;
    LitAs(Painter& painter, int sheet, int kind) : p(painter), wasSheet(painter.sheet), wasKind(painter.sheetKind) { p.sheet = sheet, p.sheetKind = kind; }
    ~LitAs() { p.sheet = wasSheet, p.sheetKind = wasKind; }
    LitAs(const LitAs&) = delete;
    LitAs& operator=(const LitAs&) = delete;
};
// the hole the cells painted inside a scope end on (Painter::SetHole), the one before it back at its end
struct HoleAs
{
    Painter& p;
    Painter::Hole was;
    HoleAs(Painter& painter, const Painter::Hole& h) : p(painter), was(painter.SetHole(h)) {}
    ~HoleAs() { p.SetHole(was); }
    HoleAs(const HoleAs&) = delete;
    HoleAs& operator=(const HoleAs&) = delete;
};
// the circle the words set inside a scope run along (Painter::SetArc), the one before it back at its end
struct ArcAs
{
    Painter& p;
    Painter::Arc was;
    ArcAs(Painter& painter, float cx, float cy) : p(painter), was(painter.SetArc({true, cx, cy})) {}
    ~ArcAs() { p.SetArc(was); }
    ArcAs(const ArcAs&) = delete;
    ArcAs& operator=(const ArcAs&) = delete;
};
// the direction of the cells' glows painted inside a scope (Painter::SetGlowDir), the one before it back at its end
struct GlowDirAs
{
    Painter& p;
    GlowDir was;
    GlowDirAs(Painter& painter, const GlowDir& a) : p(painter), was(painter.SetGlowDir(a)) {}
    ~GlowDirAs() { p.SetGlowDir(was); }
    GlowDirAs(const GlowDirAs&) = delete;
    GlowDirAs& operator=(const GlowDirAs&) = delete;
};
// a type role's own smallest size (kRoleLeastU) alone, the voice left as it is, for what is set inside a scope (a key chip
// beside the role's words: their size, its own voice)
struct LeastAs
{
    Painter& p;
    float was;
    LeastAs(Painter& painter, int role) : p(painter), was(painter.SetLeast(role >= 0 && role < kRoles && kRoleLeastU[role] > 0 ? std::max(kRoleLeastU[role] * painter.U(), painter.Scene().flight ? painter.TypeFloorPx() * kRoleLeastU[role] / 17.0f : 0.0f) : 0)) {}
    ~LeastAs() { p.SetLeast(was); }
    LeastAs(const LeastAs&) = delete;
    LeastAs& operator=(const LeastAs&) = delete;
};
// the words set inside a scope are a window's (SceneType::reads); a painter made from this one there takes it along (Painter::With)
struct ReadingAs
{
    Painter& p;
    SceneType was;
    ReadingAs(Painter& painter) : p(painter), was(painter.Scene())
    {
        SceneType st = was;
        st.reads = true, p.SetScene(st);
    }
    ~ReadingAs() { p.SetScene(was); }
    ReadingAs(const ReadingAs&) = delete;
    ReadingAs& operator=(const ReadingAs&) = delete;
};
// a type role's voice (Look::role) and its own smallest size for the words set inside a scope
struct RoleAs : VoiceAs
{
    LeastAs least;
    RoleAs(Painter& painter, int role)
        : VoiceAs(painter, role >= 0 && role < kRoles ? painter.LookOf().role[role] : static_cast<int>(kBody)), least(painter, role)
    {
    }
};
} // namespace h2
