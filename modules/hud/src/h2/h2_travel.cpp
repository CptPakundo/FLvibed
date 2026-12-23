// HUD 2's target and travel marks as a kind (h2_travel.h): the look's file reader, measure (what stands where this
// frame, the edge arrow's rails and its rule's step, carried across frames on the given's clock), keys, paint.
// No kept block (every part moves with the world): each part painted into a live slot of its own, in a fixed order - the
// marks on the objects in view (h2_marks.cpp), the small arrows, the target's stack, the edge arrow - each made again only
// when what it shows changes (its key).
#include "h2_travel.h"

#include "h2_barlook.h"
#include "h2_kinds.h"
#include "h2_lookfile.h"
#include "h2_marks.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

namespace h2
{
namespace
{
constexpr float kPi = 3.14159265f;
float Clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
using namespace travelkit; // (its strokes and colours: h2_marks.cpp)
std::vector<P> Ring(P c, float rx, float ry, int n)
{
    std::vector<P> o;
    for (int i = 0; i < n; ++i)
        o.push_back({c.x + rx * cosf(2 * kPi * i / n), c.y + ry * sinf(2 * kPi * i / n)});
    return o;
}

// whether a bearing (degrees from up) meets the bottom edge from the screen's middle
bool MeetsBottom(float bearing, float W, float H)
{
    const float a = bearing * 3.14159265f / 180, pl = EdgePlace(W, H, sinf(a), -cosf(a));
    return pl >= W + H && pl <= 2 * W + H;
}
// the half of the screen the target's bearing belongs to, one held for every edge: on the bottom edge until it is
// bottomHold degrees past straight down (that side's lowest free place is its place), elsewhere as the edge rule holds it
int HalfOf(const TravelLook& k, float bearing, float edgeX, float W, float H, int held)
{
    return MeetsBottom(bearing, W, H) ? EdgeHalf(edgeX, W, held, H / 2 * tanf(k.bottomHold * 3.14159265f / 180)) : BearingHalf(k.rule, bearing, W, H, held);
}
// ---- THE RINGS ROUND THE HELD TARGET, the setting target_rings (Given::targetRings; default off: the approved bars under the
// bracket). The maintainer, OW 877: the ring "needs to encompass the entire target ship with some internal overhead, and I
// think it could be a bit thinner. Also, it might be a bit too wasteful on screen space, so I think we're going to relegate
// this to be an alternate option"; OW 1993: "Shield and hull as a ring around the target, as a choice instead of the bars";
// OW 2509 (21 Dec): "Two rings, each deplete symmetrically from top to bottom. The rings are a setting alternative to the
// current default bars." Two thin rings, the hull's inside the shield's; a ring empties from its top down both sides alike,
// what is left standing at its foot. They stand in the bracket's place (the ship's sphere on the screen + the bracket's pad +
// kRingIn), four ticks at their diagonals in the standing's colour; their cells are the bars' own (CellBed, CellOf /
// SmallCell, the target's equipment's pattern over them)
constexpr float kRingIn = 3, kRingW = 4, kRingWFloor = 4, kRingGap = 2.5f, kRingGapFloor = 2, kRingCell = 9, kRingTick = 7; // (u; px)
bool Rings(const Model& m) { return m.given.targetRings; }
struct RingAt
{
    float r0 = 0, w = 0, gap = 0, out = 0; // the inner ring's inner radius, a ring's width, between two, its reach with the ticks (px)
};
RingAt RingOf(float s, float u)
{
    RingAt a;
    a.r0 = roundf(s + kRingIn * u), a.w = roundf(Len(kRingW, kRingWFloor, u)), a.gap = roundf(Len(kRingGap, kRingGapFloor, u));
    a.out = a.r0 + 2 * a.w + a.gap + (kRingTick + 2) * u * 0.7071f;
    return a;
}
// the cells of an arc from a0 to a1 (rad from up, clockwise; a1 < a0: the other way round, its first cell at a0), `cut` px between two
std::vector<std::vector<P>> ArcCells(float cx, float cy, float r0, float r1, float a0, float a1, int n, float cut)
{
    std::vector<std::vector<P>> out;
    const float step = (a1 - a0) / std::max(1, n), half = cut / (r0 + r1); // (the cut's half angle at the middle radius)
    auto at = [&](float r, float a) { return P{cx + r * sinf(a), cy - r * cosf(a)}; };
    for (int i = 0; i < n; ++i)
    {
        const float b0 = a0 + step * i, b1 = a0 + step * (i + 1), lo = std::min(b0, b1) + half, hi = std::max(b0, b1) - half;
        out.push_back({at(r1, lo), at(r1, hi), at(r0, hi), at(r0, lo)}); // (its outer edge first: a small cell's lit edge)
    }
    return out;
}
float BearingTo(P at, float W, float H) { return fmodf(atan2f(at.x - W / 2, -(at.y - H / 2)) * 180 / 3.14159265f + 360, 360); }

struct WayDraw
{
    int kind = 0, fam = kFamIce;
    bool on = false;    // on the screen: its diamond; else its arrow
    bool under = false; // its diamond in the target's bracket: the range alone, under it
    float x = 0, y = 0; // px
    float bearing = 0;  // degrees clockwise from up
    std::wstring name, range;
    uint32_t id = 0;
    double came = -1e300;         // since when it is marked so (s): it comes over kCross
    bool words = true;            // its words have a place (on the screen)
    float shown = 1;              // ... their light, eased (0 .. 1)
    float aside = 0, asideTo = 0, down = 0, downTo = 0; // ... and how far that is off the one over its diamond (px), as drawn and where it goes
    float light = 1;              // (a hostile's, by its distance)
    float heat = 0;               // (an arrow's for who fires on the player: the hottest it stands for, h2_marks.h HeatOf)
    int count = 1;                // the hostiles in its direction, one arrow for them
    P home{};                     // where it would stand with nothing in its way: what says who is in one direction
    std::vector<std::pair<float, uint32_t>> of; // what an arrow stands for: each object's range and id, the nearest first
    uint32_t pick = 0;            // ... and which of them a click on it makes the target (0: a point in space, none)
    bool speaks = false;          // (one of them) speaks on the comm now
    std::wstring Words() const { return name + (name.empty() || range.empty() ? L"" : L"  ") + range; }
};
// a way's light as it comes, `t` the clock
float ComesAt(const WayDraw& d, double t, const LifeNow* life) { return life && life->still ? 1.0f : FadeLight(static_cast<float>(std::min(1.0, (t - d.came) / kCross))); }
float LeftAt(double since, double t) { return 1 - FadeLight(static_cast<float>(std::min(1.0, (t - since) / kCross))); }
// how much of its way is left to a mark that has come, or gone, since `since`: how far on it is when it turns round
double Rest(double since, double t) { return std::max(0.0, kCross - (t - since)); }
struct TravelCarry
{
    bool primed = false;
    double lastT = 0;
    float k = 1; // the unit (px a u)
    uint64_t lookKey = 0;
    // the target's stack
    bool stack = false;
    int apBy = 0; // our autopilot fights the target (Target::apFocus): 1 the player's order, 2 its own choice, 0 not
    float tx = 0, ty = 0, s = 0;
    float shown = 1; // its bracket's light: dim where a window over the flight stands (the trade's buttons are read), as the panels are (h2_frame.h LightUnder)
    int fam = kFamFrame;
    // the target while it fires on the player (h2_marks.h HeatOf, one rule for every mark of it): whether the fight says if it
    // fires (its bracket's corners then stand in the lit marks' block, slot 4) and its heat
    bool tgFires = false;
    float tgHeat = 0;
    std::wstring name, range;
    bool shieldOk = false, hullOk = false, shieldDown = false;
    float shield = 0, hull = 0;
    // the edge arrow
    bool arrow = false, hostile = false;
    float bearing = 0, drawBearing = 0, seekBearing = 0;
    int half = 0;        // the half of the screen the target is on, held (HalfOf: +1 right, -1 left; 0 no arrow)
    bool bottom = false; // its bearing meets the blocked bottom: that side's lowest free place
    EdgeBox arrowBox;
    ArrowKit kit;
    // the v9 rule's rails and state; the top edge's rail (the words under the chevrons)
    KeptRail<EdgeArrowRails> rails;
    EdgeArrowState ast;
    KeptRail<EdgeRail> under;
    int mode = -1;           // its edge rule: 0 the v9 rule's sides, 1 the top's words under, 2 with no rail (StandEdgeArrow); -1 no arrow
    P at{};                  // the anchor drawn (px)
    float lp = 1, sw = 1;    // the label's place round the chevrons
    double fadeT = -1e9;     // the last jump (a new edge rule or side): faded in from it
    float arrowA = 1;
    EdgeArrowOut aout;
    double arrowT = -1e9;
    std::vector<KeepOut> keep;  // the panels' outlines (the rails')
    std::vector<MarkFire> fire; // the marks of who fires on the player: each one's heat (h2_marks.h FireMarks)
    std::vector<KeepOut> marks; // the moving marks' outlines (unit 8's block): the placing tests only
    // the stack's block (its words over its bars) as it stands (px; blockDx, blockDy: how far off its place over or under the bracket,
    // baseY from the bracket's middle, on its way from one place to the next), which side of the bracket (StackSide), whose; how dark its
    // ground is over the crosshair's rows
    float bx0 = 0, by0 = 0, blockW = 0, blockH = 0, blockDx = 0, blockDy = 0, baseY = 0, plate = 0;
    int side = kStackNone;
    StackAt place;                      // (where PlaceStack put it: the next frame's `was`; the block is there, or on its way)
    uint32_t stackId = 0;
    double stackT = -1e300;             // since when (s), and its light as it comes
    float stackA = 1;
    bool ringOver = false;              // (the rings, the setting, lie on the crosshair's rows)
    bool speaks = false;                // (the target, on the comm)
    int speakTo = 0;                    // (its arcs' side of its bracket: ArcSide)
    uint64_t nameKey = 0, rangeKey = 0; // (the words as measured: what they were measured for, their widths, px; the range's its form's)
    float nameW = 0, rangeW = 0;
    // the small arrows' rails (a kind's own footprint: its arrow and its words under it)
    KeptRail<EdgeRail> wayRail[kWayKinds]; // (not `small`: a macro of the Windows headers, rpcndr.h)
    EdgeBox smallFoot[kWayKinds];
    std::vector<WayDraw> ways, waysWere; // (the last frame's: where their words were on their way aside)
    NavAt line; // the navigation line as navline draws it (its entry a keep-out; the waypoint's arrow dropped while it is drawn)
    bool targetWay = false; // the target is also a waypoint (its colour the waypoint's)
    std::vector<MarkDraw> spots; // the marks on the objects in view
    uint64_t keys[7] = {}; // (6: what leaves)
    // WHAT LEAVES, each where it stood last, going over kCross: the waypoints' marks no more there, and the last target's own as they were painted
    struct Left
    {
        WayDraw way;
        double since = 0;
    };
    std::vector<Left> waysLeft;
    double stackLeftT = -1e300;
    uint32_t stackLeftN = 0;
    bool stackLeaves = false; // (this frame: PaintTravel takes its slots as they are)
    // (the keys: 4: the lit marks' block - the wedges of those the fight says fire or not, h2_marks.h; 5: the target's block)
    std::string said;
};
TravelCarry& State(ElementOut& e)
{
    if (!e.kindState)
        e.kindState = std::make_shared<TravelCarry>();
    return *static_cast<TravelCarry*>(e.kindState.get());
}

// ---- the file's rows (h2_lookfile.h)
namespace lf = lookfile;
constexpr const char* kColourNames[kTFamCount] = {"frame",        "ice",           "hostile", "group", "shield", "hull",
                                                  "game_friendly", "game_hostile", "game_neutral", "game_waypoint", "power", "calm",
                                                  "white",        "travel",        "good",    "damage", "paint"};
constexpr const char* kEndNames[kWayEnds] = {"none", "square", "ring", "diamond", "head", "head_diamond"};
constexpr const char* kWordNames[kWayWordsForms] = {"none", "range", "name", "name_range", "name_over_range"};
constexpr const char* kKindNames[kWayKinds] = {"waypoint", "objective", "loot", "player", "hostile", "mission"};
constexpr float kChevronsMost = 12; // an arrow's chevrons: past that it reads as a bar
constexpr float kSpeedPx = 20000;   // px at 1080 a second: across a 16:9 screen in a tenth of a second, a jump to the eye
constexpr float kNavM = 20;         // m, half widths: the navigation line's cross-section (a trade lane's ring is about 100 m wide)
constexpr float kNavStepM = 100;    // m: what repeats along it
// a kind's small arrow: <kind>.<field>
constexpr lf::Field<WayArrowLook> kArrowSets[] = {
    lf::Number<&WayArrowLook::n>("n", "", 0, kChevronsMost),
    lf::Number<&WayArrowLook::max>("max", "", 0, lf::kRows), // (arrows at once, each with its row of words)
    lf::Word<&WayArrowLook::end>("end", kEndNames),
    lf::Word<&WayArrowLook::words>("words", kWordNames),
    lf::Number<&WayArrowLook::size>("size", "u", 0, lf::kSize),
    lf::Number<&WayArrowLook::sizeFloor>("size_floor", "px", 0, lf::kFloorPx),
    lf::Number<&WayArrowLook::line>("line", "u", 0, lf::kSize),
    lf::Number<&WayArrowLook::lineFloor>("line_floor", "px", 0, lf::kFloorPx),
    lf::Number<&WayArrowLook::step>("step", "u", 0, lf::kSize),
    lf::Number<&WayArrowLook::endSize>("end_size", "u", 0, lf::kSize),
    lf::Number<&WayArrowLook::endFloor>("end_floor", "px", 0, lf::kFloorPx),
    lf::Number<&WayArrowLook::headLen>("head_len", "u", 0, lf::kSize),
    lf::Number<&WayArrowLook::headWid>("head_wid", "u", 0, lf::kSize),
    lf::Number<&WayArrowLook::headFloorL>("head_floor_l", "px", 0, lf::kFloorPx),
    lf::Number<&WayArrowLook::headFloorW>("head_floor_w", "px", 0, lf::kFloorPx),
    lf::Number<&WayArrowLook::alpha>("alpha", "", 0, 1),
};
constexpr lf::Field<TravelLook> kSets[] = {
    // the target's stack
    lf::Number<&TravelLook::bracketMin>("bracket_min", "u", 4, lf::kWide),
    lf::Number<&TravelLook::bracketPad>("bracket_pad", "u", -lf::kSize, lf::kSize),
    lf::Number<&TravelLook::bracketMax>("bracket_max", "u", 8, lf::kWide),
    lf::Number<&TravelLook::arm>("arm", "", 0.05f, 1), // (a share of the half size)
    lf::Number<&TravelLook::lineW>("line_w", "u", 0.5f, lf::kThick),
    lf::Number<&TravelLook::lineA>("line_a", "", 0, 1),
    lf::Number<&TravelLook::namePx>("name_px", "u", 6, lf::kSize),
    lf::Number<&TravelLook::rangePx>("range_px", "u", 6, lf::kSize),
    lf::Number<&TravelLook::rangeTier>("range_tier", "", 0.5f, 1), // (a light, half at least: a word to read)
    lf::Number<&TravelLook::wordGap>("word_gap", "u", 0, lf::kSize),
    lf::Number<&TravelLook::barMinW>("bar_min_w", "u", 8, lf::kWide),
    lf::Number<&TravelLook::barMaxW>("bar_max_w", "u", 8, lf::kWide),
    lf::Number<&TravelLook::barH>("bar_h", "u", 1, lf::kThick),
    lf::Number<&TravelLook::barHFloor>("bar_h_floor", "px", 1, lf::kFloorPx),
    lf::Number<&TravelLook::barGap>("bar_gap", "u", 0, lf::kSize),
    lf::Number<&TravelLook::barGapFloor>("bar_gap_floor", "px", 0, lf::kFloorPx),
    lf::Number<&TravelLook::barTop>("bar_top", "u", 0, lf::kSize),
    lf::Number<&TravelLook::barCell>("bar_cell", "u", 0, lf::kSize),
    lf::Number<&TravelLook::barCells>("bar_cells", "", 1, lf::kCells),
    lf::Number<&TravelLook::barCut>("bar_cut", "u", 0, lf::kThick),
    lf::Number<&TravelLook::barCutFloor>("bar_cut_floor", "px", 0, lf::kFloorPx),
    lf::Number<&TravelLook::barPlain>("bar_plain", "px", 0, lf::kFloorPx),
    lf::Word<&TravelLook::famHostile>("fam_hostile", kColourNames),
    lf::Word<&TravelLook::famNeutral>("fam_neutral", kColourNames),
    lf::Word<&TravelLook::famFriendly>("fam_friendly", kColourNames),
    // the edge arrow and its rule (h2_edge.h)
    lf::Number<&TravelLook::chevrons>("chevrons", "", 1, kChevronsMost),
    lf::Number<&TravelLook::chevSize>("chev_size", "u", 4, lf::kSize),
    lf::Number<&TravelLook::chevStep>("chev_step", "u", 0, lf::kSize),
    lf::Number<&TravelLook::chevW>("chev_w", "u", 0.5f, lf::kThick),
    lf::Number<&TravelLook::chevFade>("chev_fade", "", 0, 1),
    lf::Number<&TravelLook::arrowPx>("arrow_px", "u", 6, lf::kSize),
    lf::Number<&TravelLook::arrowRangeTier>("arrow_range_tier", "", 0.5f, 1),
    lf::Number<&TravelLook::bottomHold>("bottom_hold", "deg", 0, 60), // (past straight down: 90 is the screen's side)
    lf::Number<&TravelLook::flipFade>("flip_fade", "s", 0, lf::kEaseS),
    lf::Number<&TravelLook::rule, &EdgeArrowRule::insetB>("inset_b", "px", 0, lf::kSize),
    lf::Number<&TravelLook::rule, &EdgeArrowRule::marginU>("margin_u", "px", 0, lf::kSize),
    lf::Number<&TravelLook::rule, &EdgeArrowRule::gapH>("gap_h", "x H", 0.001f, 0.1f), // (a share of the screen's height; never 0: the arrow on an outline)
    lf::Number<&TravelLook::rule, &EdgeArrowRule::cornerRadius>("corner_radius", "px", 0, lf::kSize),
    lf::Number<&TravelLook::rule, &EdgeArrowRule::seekPx>("seek_px", "px", 0, lf::kWide),
    lf::Number<&TravelLook::rule, &EdgeArrowRule::glideSpeed>("glide_speed", "px/s", 10, kSpeedPx),
    lf::Number<&TravelLook::rule, &EdgeArrowRule::labelFlipEase>("label_flip_s", "s", 0, lf::kEaseS),
    lf::Number<&TravelLook::rule, &EdgeArrowRule::hysteresisPx>("hysteresis_px", "px", 0, 400), // (over the middle: under half a 4:3 screen, 720)
    lf::Number<&TravelLook::rule, &EdgeArrowRule::inOutSpeed>("in_out_speed", "px/s", 10, kSpeedPx),
    lf::Number<&TravelLook::rule, &EdgeArrowRule::inOutSlope>("in_out_slope", "", 0.05f, 20), // (20: 87 degrees, as good as straight in)
    lf::Number<&TravelLook::rule, &EdgeArrowRule::gridPx>("grid_px", "px", 1, 8), // (the way's grain: 8 is under the gap kept to a panel)
    // the navigation line
    lf::Flag<&TravelLook::nav, &NavLook::on>("nav_line"),
    lf::Number<&TravelLook::nav, &NavLook::above>("nav_above", "x radius", 0, 20),
    lf::Number<&TravelLook::nav, &NavLook::behind>("nav_behind", "x radius", -20, 20), // (both past the chase camera; less than 0: in front of it)
    lf::Number<&TravelLook::nav, &NavLook::startM>("nav_start", "m", 0, kNavStepM),
    lf::Number<&TravelLook::nav, &NavLook::glide>("nav_glide", "s", 0.05f, lf::kEaseS),
    lf::Number<&TravelLook::nav, &NavLook::shimmer>("nav_shimmer", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::half>("nav_half", "m", 0.1f, kNavM),
    lf::Number<&TravelLook::nav, &NavLook::lift>("nav_lift", "m", 0, kNavM),
    lf::Number<&TravelLook::nav, &NavLook::minW>("nav_min_w", "px", 1, lf::kSize),
    lf::Number<&TravelLook::nav, &NavLook::light>("nav_light", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::bed>("nav_bed", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::halo>("nav_halo", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::haloW>("nav_halo_w", "x half", 0, kNavM),
    lf::Number<&TravelLook::nav, &NavLook::haloPx>("nav_halo_px", "px", 0, lf::kSize),
    lf::Number<&TravelLook::nav, &NavLook::under>("nav_under", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::underW>("nav_under_w", "x half", 0, kNavM),
    lf::Number<&TravelLook::nav, &NavLook::scan>("nav_scan", "m", 0.5f, kNavStepM), // (its rows' light divides by it)
    lf::Number<&TravelLook::nav, &NavLook::scanK>("nav_scan_k", "", 0, 0.5f),
    lf::Number<&TravelLook::nav, &NavLook::glass>("nav_glass", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::edge>("nav_edge", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::edgeW>("nav_edge_w", "m", 0, kNavM),
    lf::Number<&TravelLook::nav, &NavLook::edgeMin>("nav_edge_min", "px", 0.5f, lf::kThick),
    lf::Number<&TravelLook::nav, &NavLook::edgeMax>("nav_edge_max", "px", 0.5f, lf::kThick),
    lf::Number<&TravelLook::nav, &NavLook::edgeWhite>("nav_edge_white", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::edgeGlow>("nav_edge_glow", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::core>("nav_core", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::coreW>("nav_core_w", "m", 0, kNavM),
    lf::Number<&TravelLook::nav, &NavLook::coreMin>("nav_core_min", "px", 0.5f, lf::kThick),
    lf::Number<&TravelLook::nav, &NavLook::coreMax>("nav_core_max", "px", 0.5f, lf::kThick),
    lf::Number<&TravelLook::nav, &NavLook::chev>("nav_chev", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::chevW>("nav_chev_w", "x half", 0, kNavM),
    lf::Number<&TravelLook::nav, &NavLook::chevWhite>("nav_chev_white", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::chevGap>("nav_chev_gap", "m", 1, kNavStepM), // (1 at least: their light divides by it)
    lf::Number<&TravelLook::nav, &NavLook::chevLen>("nav_chev_len", "m", 0, kNavStepM),
    lf::Number<&TravelLook::nav, &NavLook::chevThick>("nav_chev_thick", "m", 0, kNavStepM),
    lf::Number<&TravelLook::nav, &NavLook::chevFar>("nav_chev_far", "m", 0, 700), // (its light's fine part ends there: h2_navline.cpp kNearM)
    lf::Number<&TravelLook::nav, &NavLook::flow>("nav_flow", "/s", 0, 10),
    lf::Number<&TravelLook::nav, &NavLook::flowPace>("nav_flow_pace", "/s", 0, 10), // (ten chevrons a second and over: a blur)
    lf::Number<&TravelLook::nav, &NavLook::breath>("nav_breath", "", 0, 0.5f),
    lf::Number<&TravelLook::nav, &NavLook::breathS>("nav_breath_s", "s", 1, lf::kEaseS * 6), // (a breath, no flash)
    lf::Number<&TravelLook::nav, &NavLook::nearM>("nav_near", "m", 0, 100000),
    lf::Number<&TravelLook::nav, &NavLook::nearOver>("nav_near_over", "m", 1, 100000),
    lf::Number<&TravelLook::nav, &NavLook::nearLight>("nav_near_light", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::nearIce>("nav_near_ice", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::rail>("nav_rail", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::middle>("nav_middle", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::middlePx>("nav_middle_px", "px", 0, lf::kWide),
    lf::Number<&TravelLook::nav, &NavLook::middleOver>("nav_middle_over", "px", 1, lf::kWide),
    lf::Number<&TravelLook::nav, &NavLook::markPx>("nav_mark_px", "px", 0, lf::kSize),
    lf::Flag<&TravelLook::nav, &NavLook::anchored>("nav_anchored"), // (default true: h2_navline.h NavLook::anchored; read by nothing, STOPGAPS 17 Dec)
    lf::Number<&TravelLook::nav, &NavLook::lag>("nav_lag", "s", 0.05f, lf::kEaseS),
    lf::Number<&TravelLook::nav, &NavLook::past>("nav_past", "", 0, 1),
    lf::Number<&TravelLook::nav, &NavLook::pastM>("nav_past_m", "m", 10, 30000),
    lf::Number<&TravelLook::nav, &NavLook::bend>("nav_bend", "m", 20, 2000),
    lf::Number<&TravelLook::nav, &NavLook::bendPer>("nav_bend_per", "", 0, 20),
    lf::Number<&TravelLook::nav, &NavLook::driftFrom>("nav_drift_from", "m", 1, 400), // (past the relay's 400 m: none)
    lf::Number<&TravelLook::nav, &NavLook::driftS>("nav_drift_s", "s", 0.1f, 30),
    lf::Number<&TravelLook::nav, &NavLook::driftMost>("nav_drift_most", "m/s", 0, 1000),
    // the waypoint, loot and player marks
    lf::Word<&TravelLook::famWaypoint>("fam_waypoint", kColourNames),
    lf::Word<&TravelLook::famLoot>("fam_loot", kColourNames),
    lf::Word<&TravelLook::famPlayerHostile>("fam_player_hostile", kColourNames),
    lf::Word<&TravelLook::famPlayerFriendly>("fam_player_friendly", kColourNames),
    lf::Word<&TravelLook::famPlayerNeutral>("fam_player_neutral", kColourNames),
    lf::Number<&TravelLook::wayPx>("way_px", "u", 6, lf::kSize),
    lf::Number<&TravelLook::wayUnder>("way_under", "u", 0, lf::kSize),
    lf::Number<&TravelLook::wayMark>("way_mark", "u", 0, lf::kSize),
    lf::Number<&TravelLook::wayMarkFloor>("way_mark_floor", "px", 0, lf::kFloorPx),
    lf::Number<&TravelLook::lootRange>("loot_range", "m", 0, 100000), // (100 km: 20 times the approved look's)
    lf::Number<&TravelLook::hostileFull>("hostile_full", "m", 0, 100000),
    lf::Number<&TravelLook::hostileGone>("hostile_gone", "m", 0, 100000),
    // the marks on the objects in view
    lf::Number<&TravelLook::mark, &MarkLook::body>("mark_body", "", 0.1f, 1),
    lf::Number<&TravelLook::mark, &MarkLook::least>("mark_least", "u", 4, lf::kSize),
    lf::Number<&TravelLook::mark, &MarkLook::pad>("mark_pad", "u", 0, lf::kSize),
    lf::Number<&TravelLook::mark, &MarkLook::lootMin>("mark_loot_min", "u", 2, lf::kSize),
    lf::Number<&TravelLook::mark, &MarkLook::lootMax>("mark_loot_max", "u", 2, lf::kSize),
    lf::Number<&TravelLook::mark, &MarkLook::arm>("mark_arm", "", 0.05f, 1),
    lf::Number<&TravelLook::mark, &MarkLook::armMost>("mark_arm_most", "u", 2, lf::kSize),
    lf::Number<&TravelLook::mark, &MarkLook::line>("mark_line", "u", 0.5f, lf::kThick),
    lf::Number<&TravelLook::mark, &MarkLook::lineFloor>("mark_line_floor", "px", 0, lf::kFloorPx),
    lf::Number<&TravelLook::mark, &MarkLook::light>("mark_light", "", 0, 1),
    lf::Number<&TravelLook::mark, &MarkLook::full>("mark_full", "m", 0, 100000),
    lf::Number<&TravelLook::mark, &MarkLook::gone>("mark_gone", "m", 0, 100000),
    lf::Number<&TravelLook::mark, &MarkLook::loot>("mark_loot", "", 0, 1),
    lf::Number<&TravelLook::mark, &MarkLook::kept>("mark_kept", "", 0, 1),
    lf::Number<&TravelLook::mark, &MarkLook::sign>("mark_sign", "u", 1, lf::kSize),
    // a hostile's mark while it fires on the player: a shot's flash (MarkLook::fireFlash)
    lf::Above<&TravelLook::mark, &MarkLook::fireFlash>("mark_fire_flash", "s", 0, lf::kEaseS),
};
constexpr lf::Words kKinds(kKindNames);
bool ReadSet(TravelLook& k, const lf::Cells& c, std::string& why)
{
    const size_t dot = c[2].find('.');
    if (dot == std::string::npos)
        return lf::Set(kSets, k, c, 2, why);
    int kind = 0;
    if (!kKinds.Of(c[2].substr(0, dot), kind))
        return why = c[2] + ": its kind is not " + kKinds.All(), false;
    if (!lf::Set(kArrowSets, k.way[kind], {c[2].substr(dot + 1), c[3]}, 0, why))
        return why = c[2].substr(0, dot + 1) + why, false;
    return true;
}
constexpr lf::Row<TravelLook> kLookRows[] = {{"set", "set key name value", 4, 4, 3, ReadSet}};

// a mark's colour: the game's own (approved 03:40 9 Dec) - a waypoint the waypoint colour, loot white, a player its attitude's
int WayColour(const TravelLook& k, const Way& w)
{
    const int kind = w.kind.v, att = w.att.Has() ? w.att.v : kNeutral;
    if (kind == kWayLoot)
        return ColourOf(k.famLoot);
    if (kind == kWayPlayer && w.mate.Has() && w.mate.v) // (one of the player's group: the group's own colour before the standing, as
        return travelkit::kSlotGroup;                    // the game's own test, mpgroup.h ShipInGroup; OW 1228, 2449)
    if (kind == kWayPlayer)
        return ColourOf(att == kHostile ? k.famPlayerHostile : att == kFriendly ? k.famPlayerFriendly : k.famPlayerNeutral);
    if (kind == kWayHostile || kind == kWayMission)
        return ColourOf(att == kHostile ? k.famHostile : att == kFriendly ? k.famFriendly : k.famNeutral);
    return ColourOf(k.famWaypoint);
}
// a small arrow's words' box (w x h px) and its arrow's reach from its anchor (px); `nameW`: the widest name it carries, whole (px)
void WayBox(Painter& p, const TravelLook& k, int kind, float u, float nameW, float& reach, float& ww, float& wh)
{
    const WayArrowLook& a = k.way[kind];
    const float s = Len(a.size, a.sizeFloor, u), hl = Len(a.headLen, a.headFloorL, u), hw = Len(a.headWid, a.headFloorW, u);
    reach = std::max({a.n > 0 ? s + (a.n - 1) * a.step * u * 0.5f : 0.0f, a.end >= kEndHead ? std::max(hl, hw) * 0.6f : Len(a.endSize, a.endFloor, u)});
    const float px = k.wayPx * u, rangeW = p.Width(DistWidest(p, px), px), lh = 1.2f * px;
    switch (a.words)
    {
    case kWordsRange: ww = rangeW, wh = lh; break;
    case kWordsName: ww = nameW, wh = lh; break;
    case kWordsNameRange: ww = nameW + p.Width(L"  ", px) + rangeW, wh = lh; break;
    case kWordsNameOverRange: ww = std::max(nameW, rangeW), wh = 2 * lh; break;
    default: ww = wh = 0; break;
    }
}
} // namespace

TravelLook::TravelLook()
{
    rule.seekPx = 1500; // (the nearest free place along the edge, however far: never hugging an outline in the middle)
    WayArrowLook& wp = way[kWayWaypoint];
    wp.n = 0, wp.end = kEndHead, wp.words = kWordsNameRange;
    WayArrowLook& ob = way[kWayObjective];
    ob = wp, ob.end = kEndHeadDiamond, ob.endSize = 12, ob.endFloor = 10;
    WayArrowLook& lo = way[kWayLoot];
    lo.n = 1, lo.size = 12, lo.line = 2.4f, lo.end = kEndSquare, lo.endSize = 8, lo.endFloor = 7, lo.words = kWordsNone, lo.alpha = 0.7f, lo.max = 3;
    WayArrowLook& pl = way[kWayPlayer];
    pl.n = 2, pl.size = 18, pl.sizeFloor = 16, pl.line = 3, pl.lineFloor = 2.5f, pl.step = 12, pl.end = kEndNone, pl.words = kWordsName, pl.max = 4;
    // a hostile's: the one bare head, its number under it when it stands for more than one; the mission's: the objective's form,
    // in its own standing's colour, with its range
    WayArrowLook& ho = way[kWayHostile];
    ho.n = 0, ho.end = kEndHead, ho.headLen = 24, ho.headWid = 14, ho.headFloorL = 16, ho.headFloorW = 10, ho.words = kWordsName, ho.alpha = 0.85f, ho.max = 12;
    WayArrowLook& mi = way[kWayMission];
    mi = ob, mi.headLen = 24, mi.headWid = 14, mi.headFloorL = 16, mi.headFloorW = 10, mi.words = kWordsRange;
}

uint32_t WaypointRgb(const TravelLook& k, const GameColours& g, const Look& look)
{
    Look own = look;
    Palette(own, g);
    const int c = ColourOf(k.famWaypoint);
    return c >= 0 && c < kFams ? own.fam[c][0] : look.white;
}

uint64_t TravelLookKey(const TravelLook& k)
{
    Hash h;
    lf::Stamp(h, kSets, k);
    for (const WayArrowLook& a : k.way)
        lf::Stamp(h, kArrowSets, a);
    return h.h;
}

// ---- the file
bool ReadLook(const std::string& text, const std::string& key, TravelLook& out, std::string& why, Drafts drafts)
{
    return lf::Read(text, key, kLookRows, out, why, drafts);
}

// ---- measure: what stands where
namespace
{
constexpr float kAsideS = 0.08f; // s: the time a waypoint's words, and the target's block, take to go aside (an exponential's)
constexpr float kStackWordGap = 10, kStackPlate = 4; // u: between the target's name and its range; its ground's margin round its block
// the target's bars as they stand: their width, a row's height, the step from one to the next, their rows' whole height with the gap to
// the words over them (px)
struct StackRows
{
    float w = 0, h = 0, step = 0, bars = 0;
};
StackRows RowsOf(const TravelLook& k, float u, const TravelCarry& st, bool ring)
{
    StackRows r;
    r.w = roundf(std::max(k.barMinW * u, std::min(k.barMaxW * u, 2 * st.s))), r.h = roundf(Len(k.barH, k.barHFloor, u));
    r.step = r.h + roundf(Len(k.barGap, k.barGapFloor, u));
    const int rows = ring ? 0 : (st.shieldOk ? 1 : 0) + (st.hullOk ? 1 : 0);
    r.bars = rows ? k.wordGap * u + (rows - 1) * r.step + r.h : 0;
    return r;
}
// a selected target that speaks: where its two arcs come from at its bracket (its upper corner; the rings' middle), on side `to`, their
// size and how far they reach (px; h2_marks.cpp SoundArcs: the outer one at 1.6 of their size); `box`: all they cover
enum ArcSide : int
{
    kArcsNone = 0,
    kArcsRight,
    kArcsLeft,
    kArcsUnder,
    kArcsOver,
    kArcSides
};
constexpr float kArcsBearing[kArcSides] = {0, 90, 270, 180, 0}; // (degrees from up)
constexpr float kArcsReach = 1.6f;
struct ArcsAt
{
    P at{};
    float size = 0, reach = 0;
    EdgeBox box;
};
ArcsAt ArcsOf(const TravelLook& k, const TravelCarry& st, float u, bool ring, int side)
{
    const RingAt ra = RingOf(st.s, u);
    ArcsAt q;
    q.size = 1.25f * k.mark.sign * u, q.reach = kArcsReach * q.size + std::max(1.5f, k.lineW * u) / 2;
    const float half = ring ? ra.r0 + 2 * ra.w + ra.gap : st.s, h = 0.6f * q.reach; // (h: two fifths of a circle, h2_marks.cpp SoundArcs)
    if (side == kArcsRight || side == kArcsLeft)
    {
        const float to = side == kArcsRight ? 1.0f : -1.0f;
        q.at = {st.tx + to * half, ring ? st.ty : st.ty - st.s + q.size};
        q.box = {std::min(q.at.x, q.at.x + to * q.reach), q.at.y - h, std::max(q.at.x, q.at.x + to * q.reach), q.at.y + h};
    }
    else
    {
        const float to = side == kArcsUnder ? 1.0f : -1.0f;
        q.at = {st.tx, st.ty + to * half};
        q.box = {q.at.x - h, std::min(q.at.y, q.at.y + to * q.reach), q.at.x + h, std::max(q.at.y, q.at.y + to * q.reach)};
    }
    return q;
}
} // namespace

Size MeasureTravel(const Model& m, const Row&, ElementOut& e, const FrameIn& in, Painter& p, float u, float b, float W, float H, int)
{
    Size sz;
    if (!in.travel)
    {
        sz.none = "no travel look handed in (the shipped looks\\travel.tsv; bench --travel)", sz.need = "travel";
        return sz;
    }
    const TravelLook& k = *in.travel;
    TravelCarry& st = State(e);
    const double t = m.given.t;
    if (st.primed && t < st.lastT) // (the clock went back: a new scene, a replay - start over)
        st = TravelCarry();
    const bool motion = e.life->moves; // (the light's moment, h2_life.h)
    st.k = u;
    st.lookKey = TravelLookKey(k);
    st.said.clear();
    char buf[480];
    const Aim& a = m.aim;
    const Target& tg = m.target;
    const bool hasTarget = tg.id.Has() || tg.name.Has();
    const int att = tg.attitude.Has() ? tg.attitude.v : kNeutral;
    st.hostile = att == kHostile;
    // its colour, the game's own: by its attitude; a target that is also a waypoint (the player's or the objective's record
    // stands on it: Target::waypoint, the host's one derivation) the waypoint colour (approved 03:40 9 Dec: "a unique color
    // for something is also a waypoint")
    st.targetWay = tg.waypoint.Has() && tg.waypoint.v;
    st.fam = ColourOf(st.targetWay ? k.famWaypoint : att == kHostile ? k.famHostile : att == kFriendly ? k.famFriendly : k.famNeutral);
    // ---- the keep-outs: the outlines of the elements shown before it (the panels' boxes, the arch's disc)
    // (the panels' outlines make the rails; the moving marks' - unit 8's block - only the placing tests: a rail made again
    // each frame the block moves would cost the frame)
    st.keep.clear(), st.marks.clear();
    for (const ElementOut::Other& o : e.others)
    {
        KeepOut q;
        q.x0 = o.x0, q.y0 = o.y0, q.x1 = o.x1, q.y1 = o.y1, q.circle = o.circle, q.cx = o.cx, q.cy = o.cy, q.r = o.r;
        (o.mark ? st.marks : st.keep).push_back(q);
    }
    std::vector<KeepOut> windows;
    for (const OverWindow& o : m.given.over) // (a window over the flight: its words are read, so none of these go on it. No rail round it:
    {                                        // it may take the screen's middle, and the arrow then has the edge still, with fewer words)
        KeepOut q;
        q.x0 = o.x0 * W, q.y0 = o.y0 * H, q.x1 = o.x1 * W, q.y1 = o.y1 * H;
        if (q.x1 > q.x0 && q.y1 > q.y0)
            st.marks.push_back(q), windows.push_back(q);
    }
    // ---- the target's words: its whole name, or its list row's (the contact of its id: the list's own short form)
    std::wstring name = tg.name.Has() ? tg.name.v : std::wstring();
    if (tg.id.Has())
        for (const Contact& c : m.contacts)
            if (c.id.Has() && c.id.v == tg.id.v && c.name.Has() && !c.name.v.empty())
                name = c.name.v;
    // ---- the target's stack (on the screen)
    const bool wasStack = st.stack, wasArrow = st.arrow;
    const uint32_t wasId = st.stackId;
    const float wasX = st.tx, wasY = st.ty, wasS = st.s;
    const uint64_t wasName = st.nameKey;
    st.speaks = tg.speaks.Has() && tg.speaks.v;
    st.stack = hasTarget && a.tx.Has() && a.ty.Has() && std::isfinite(a.tx.v) && std::isfinite(a.ty.v);
    const float np = k.namePx * u, rp = k.rangePx * u; // (its words' sizes)
    if (const uint64_t key = TrimKey(Hash().S(name).F(np), p, u, in); st.nameKey != key) // (measured when it changes)
    {
        st.nameKey = key;
        st.name = Upper(name);
        st.nameW = st.name.empty() ? 0.0f : p.Width(st.name, np);
    }
    bool own = false; // (one colour for both its places, the stack and the edge arrow: the list's and the card's)
    st.kit.named = NameRgb(m, tg.attitude, tg.name, st.kit.nameRgb, own);
    st.range = tg.range.Has() && std::isfinite(tg.range.v) ? Dist(std::max(0.0f, tg.range.v)) : std::wstring();
    st.shieldOk = tg.shield.Has(), st.hullOk = tg.hull.Has();
    st.shield = st.shieldOk ? Clamp01(tg.shield.v) : 0, st.hull = st.hullOk ? Clamp01(tg.hull.v) : 0;
    st.shieldDown = st.shieldOk && st.shield <= 0.001f;
    st.apBy = tg.apFocus.Has() && (tg.apFocus.v == 1 || tg.apFocus.v == 2) ? tg.apFocus.v : 0;
    if (st.stack)
    {
        st.tx = a.tx.v * W, st.ty = a.ty.v * H;
        const float r = a.tr.Has() && std::isfinite(a.tr.v) ? a.tr.v * H : 0;
        st.s = std::max(k.bracketMin * u, std::min(k.bracketMax * u, r + k.bracketPad * u));
        st.shown = LightUnder(m.given, st.tx - st.s, st.ty - st.s, st.tx + st.s, st.ty + st.s, st.shown, t - st.lastT, !wasStack || !st.primed || e.life->still);
        // its block: the words in one row (the range's room by its form, every figure an 8, so the name stands still as it counts), the
        // bars under them; the rings, the setting, stand on the target as the bracket does, the words alone over their reach
        std::wstring form = st.range;
        for (wchar_t& c : form)
            c = c >= L'0' && c <= L'9' ? L'8' : c;
        if (const uint64_t key = TrimKey(Hash().S(form).F(rp), p, u, in); st.rangeKey != key)
            st.rangeKey = key, st.rangeW = form.empty() ? 0.0f : p.Width(form, rp);
        const bool ring = Rings(m);
        const StackRows box = RowsOf(k, u, st, ring);
        const float words = st.nameW + st.rangeW + (st.nameW > 0 && st.rangeW > 0 ? kStackWordGap * u : 0);
        st.blockW = std::max(words, box.bars > 0 ? box.w : 0.0f), st.blockH = (words > 0 ? std::max(p.LineHeight(np), p.LineHeight(rp)) : 0) + box.bars;
        std::vector<KeepOut> firm = st.keep; // (the panels and a window over the flight; the crosshair's rows are neither)
        firm.insert(firm.end(), windows.begin(), windows.end());
        StackAsk ask;
        ask.x = st.tx, ask.y = st.ty, ask.half = ring ? RingOf(st.s, u).out : st.s, ask.w = st.blockW, ask.h = st.blockH, ask.gap = (ring ? k.wordGap : k.barTop) * u;
        ask.off = k.rule.gapH * H, ask.back = 12 * u, ask.W = W, ask.H = H;
        ask.edge = EdgeInset(k.rule, b, H); // (as far in as the edge arrow stands: its last letter whole)
        const uint32_t id = tg.id.Has() ? tg.id.v : 0;
        // (the one it was: by its id; none known, by its name, no farther from where it was than the bracket is wide)
        const bool same = wasStack && st.side != kStackNone && st.stackId == id && (id || (st.nameKey == wasName && hypotf(st.tx - wasX, st.ty - wasY) <= 2 * std::max(st.s, wasS)));
        const StackAt at = st.place = PlaceStack(ask, firm, same ? st.place : StackAt());
        const float dx = at.x0 - st.tx, dy = at.y0 - st.ty, dt = static_cast<float>(t - st.lastT);
        const float left = same && motion && st.primed && at.side != kStackNone ? expf(-dt / kAsideS) : 0.0f; // (a new place: it glides there)
        const float outward = -(ask.half + ask.gap + ask.h); // (on its side it goes with the bracket's size at once: only a new place glides)
        const float baseX = -ask.w / 2, baseY = at.side == kStackUnder ? ask.half + ask.gap : outward;
        if (at.side != st.side && same)
            st.blockDy += st.baseY - baseY;
        // (on its way it lies on no panel either: there it goes on at once, to the first free place of that way)
        const float offX = st.blockDx - (dx - baseX), offY = st.blockDy - (dy - baseY);
        for (int step = left > 0 ? 16 : 0; step >= 0; --step)
        {
            const float share = left * static_cast<float>(step) / 16;
            st.blockDx = (dx - baseX) + offX * share, st.blockDy = (dy - baseY) + offY * share;
            st.bx0 = roundf(st.tx + baseX + st.blockDx), st.by0 = roundf(st.ty + baseY + st.blockDy);
            if (ClearOf({st.bx0, st.by0, st.bx0 + ask.w, st.by0 + ask.h}, firm, 0, ask.edge, W, H))
                break;
        }
        st.baseY = baseY;
        if (!st.primed)
            st.stackT = -1e300;
        else if (!wasStack || st.stackId != id)
            st.stackT = t;
        st.side = st.blockH > 0 ? at.side : static_cast<int>(kStackNone), st.stackId = id;
        // the crosshair's rows (unit 8's block) under it: it stands on a ground of its own over them (h2_frame.h kPassAtop)
        const float pad = kStackPlate * u;
        auto onRows = [&](const EdgeBox& q) {
            return std::any_of(e.others.begin(), e.others.end(), [&](const ElementOut::Other& o) { return o.mark && q.x0 < o.x1 && q.x1 > o.x0 && q.y0 < o.y1 && q.y1 > o.y0; });
        };
        // ... as where it lies on its bracket (or the rings) at the top of a target that fills the screen
        const bool crossed = st.side != kStackNone && (OnBracket(ask, st.bx0, st.by0) || onRows({st.bx0 - pad, st.by0 - pad, st.bx0 + st.blockW + pad, st.by0 + st.blockH + pad}));
        const EdgeBox round{st.tx - ask.half, st.ty - ask.half, st.tx + ask.half, st.ty + ask.half}; // (the rings: they are its bars, and with
        st.ringOver = ring && onRows(round) && ClearOf(round, firm, 0, -2 * ask.half, W, H);          // one on a panel they go under it)
        const float want = crossed ? 1.0f : 0.0f;
        st.plate = !same || !motion ? want : want + (st.plate - want) * expf(-dt / kAsideS);
        if ((!crossed && st.plate < 0.03f) || st.side == kStackNone) // (only on its way out: at 500 frames a second a frame's step in is less)
            st.plate = 0;
        // it speaks: its arcs at the bracket's right; where an outline, the screen's edge or the block has it, at its left, under it, over
        // it - the side they have kept while it is free; none free: none drawn, never over a panel or a word
        auto free = [&](int side) {
            const EdgeBox box = ArcsOf(k, st, u, ring, side).box;
            return ClearOf(box, firm, 0, 0, W, H) && (st.side == kStackNone || box.x1 <= st.bx0 || box.x0 >= st.bx0 + st.blockW || box.y1 <= st.by0 || box.y0 >= st.by0 + st.blockH);
        };
        if (!st.speaks || !same || (st.speakTo && !free(st.speakTo)))
            st.speakTo = kArcsNone;
        for (int side = kArcsRight; side < kArcSides && st.speaks && !st.speakTo; ++side)
            if (free(side))
                st.speakTo = side;
    }
    else
        st.side = kStackNone, st.plate = 0, st.ringOver = false;
    // ---- the navigation line (drawn by its own element, navline: here for its entry's keep-out and the waypoint arrow's fallback)
    st.line = NavLineAt(m, k.nav, b, W, H);
    // the line's entry at the screen's top is a keep-out for every arrow (contenders.md 1.4: 2 x the ribbon's width there,
    // as deep as the arrow's track): stepped to 16 px so a drifting entry does not remake the rails every frame
    if (st.line.drawn && st.line.top)
    {
        const float half = 2 * 2 * st.line.half, x = roundf(st.line.x / 16) * 16;
        KeepOut q;
        q.x0 = x - roundf(half / 16 + 1) * 16, q.x1 = x + roundf(half / 16 + 1) * 16, q.y0 = -8, q.y1 = roundf((k.rule.insetB + 2 * k.chevSize) * u / 16 + 1) * 16;
        st.keep.push_back(q);
    }
    // ---- the edge arrow (off the screen): the rails for this footprint and these outlines, then the rule's step
    if (hasTarget && !st.stack && a.ta.Has() && std::isfinite(a.ta.v))
    {
        st.bearing = fmodf(a.ta.v + 90 + 720, 360); // (the model's 0 right clockwise; the rule's from up)
        st.drawBearing = st.bearing; // (always at the target itself: approved 03:09 9 Dec)
        ArrowKit& kit = st.kit;
        kit.Set(u, k.chevrons, k.chevSize, k.chevStep);
        kit.lineW = std::max(2.5f / u, k.chevW), kit.fade = k.chevFade, kit.px = k.arrowPx * u, kit.rangeTier = k.arrowRangeTier;
        kit.meas = &p;
        const std::wstring full = Upper(name), widest = DistWidest(p, kit.px);
        if (t != st.arrowT) // (one step a clock value: a frame drawn again while the clock stands moves nothing)
        {
            const float dt = st.arrowT < -1e8 ? 0.0f : static_cast<float>(std::min(1.0 / 30, std::max(0.0, t - st.arrowT)));
            const float step = motion ? dt : 1.0f / 30;
            std::vector<KeepOut> all = st.keep; // (the placing test: the panels and the moving marks)
            all.insert(all.end(), st.marks.begin(), st.marks.end());
            // whether the bearing meets the blocked bottom or the top edge (the words under the chevrons), and its half (held)
            const float ar = st.bearing * kPi / 180, place = EdgePlace(W, H, sinf(ar), -cosf(ar)), edgeX = EdgePoint(place, W, H).x;
            const bool bottom = MeetsBottom(st.bearing, W, H), top = !bottom && place >= 0 && place <= W;
            const int half = HalfOf(k, st.bearing, edgeX, W, H, st.half);
            // the target gone over to the other half: over a free middle the arrow goes on with the bearing; where its place
            // there is a LEAP away (the middle or the bottom not free) it starts over on that side, faded in. On a free middle
            // the half changes `hold` past it and the arrow stands within `hold` of the bearing's place: twice that is no glide
            const float hold = k.rule.hysteresisPx * H / 1080, leap = 2 * hold;
            const bool crossed = st.half != 0 && half != st.half;
            bool across = false;
            st.half = half;
            // ONE FORM, chevrons + name + range (OW 1328: "It must keep its size and show the name of the target at all times"), by the
            // first of three that has a place for it: the top edge's (mode 1), the side rule (mode 0), and where neither has - a
            // rail still being made, the panels moved onto it, no point of a rail free - with no rail, meanwhile (mode 2)
            int mode = -1;
            P at{};
            float lp = 1, sw = 1;
            EdgeArrowOut out;
            kit.name = full, kit.range = st.range, kit.rangeRoom = widest;
            const EdgeStand was{st.at, st.lp, st.sw};
            const uint64_t rk = EdgeRailsKey(k.rule, kit, W, H, b, st.keep);
            if (st.rails.Want(rk, in.later, [=, rule = k.rule, foot = EdgeFeet(kit), keep = st.keep] { return BuildEdgeArrowRails(rule, foot, W, H, b, keep); }))
                st.ast.init = false, st.ast.gap = -2;
            if (st.mode != 0) // (a change of edge rule: starts over there, faded in; from where it stands without a rail it glides on)
                st.ast.init = false;
            if (st.mode == 2 && !crossed)
                st.ast = {true, st.at, st.lp, st.sw, -2};
            P onTop{}; // the top edge's place
            bool found = false;
            // (the top edge: the words under the chevrons, so the box is as wide as the words: a rail of its own)
            if (top)
            {
                const EdgeBox fu = kit.Foot(0.5f, 1);
                Hash h;
                h.F(W).F(H).F(b).F(roundf(fu.x0)).F(roundf(fu.y0)).F(roundf(fu.x1)).F(roundf(fu.y1)).F(k.rule.gapH).F(k.rule.insetB).F(k.rule.marginU);
                for (const KeepOut& q : st.keep)
                    h.I(q.circle).F(roundf(q.x0)).F(roundf(q.y0)).F(roundf(q.x1)).F(roundf(q.y1)).F(roundf(q.r));
                (void)st.under.Want(h.h, in.later, [=, rule = k.rule, keep = st.keep] { return BuildEdgeRail(rule, W, H, b, fu, keep); });
                const EdgeRail& R = st.under.rail;
                if (st.under.key && R.why.empty() && !R.pts.empty())
                {
                    // the nearest free point along the rail ON the top edge (at the inset: the arrow seeks the screen's
                    // edge, approved 03:09 9 Dec), within seekPx and on the target's half; a gap the side rule
                    // has in reach on that half's side edge, nearer to the bearing, goes first (the edge in use held)
                    const float s0 = RailOnRay(R, place, EdgePoint(place, W, H), W, H);
                    const float inset = EdgeInset(k.rule, b, H), tol = 3 * H / 1080;
                    const GapSought down = SeekGap(k.rule, st.rails.rail, half, place, st.ast.init ? st.ast.gap : -1, true, W, H);
                    // (no point of the rail reaches the top edge's band - the top all panels, as 1920 x 1080 with a
                    // target: no step can find one; the margin over RailAt's rounding between two points)
                    const bool reaches = R.top + fu.y0 <= inset + tol + 0.01f;
                    for (float d = 0; reaches && !found && d <= k.rule.seekPx * H / 1080; d += 4)
                        for (const float sg : {1.0f, -1.0f})
                        {
                            float s = EdgeMod(s0 + sg * d, R.len);
                            if (s < 0)
                                s += R.len;
                            const P q = RailAt(R, s);
                            if (q.y + fu.y0 <= inset + tol && OnHalf(q.x, half, edgeX, W) && !FootHits(fu, q, W, H, all))
                            {
                                found = true, onTop = q;
                                break;
                            }
                            if (d == 0)
                                break;
                        }
                    const float off = found ? fabsf(EdgeFrom(EdgePlace(W, H, onTop.x - W / 2, onTop.y - H / 2), place, 2 * (W + H))) : 0;
                    if (found && (down.gap < 0 || off <= std::max(hold, down.d + (st.mode == 1 ? hold : 0))))
                        mode = 1;
                }
                // (no place on the top, or one on the side nearer: the side rule's, below: down the target's side past the panel)
            }
            if (mode < 0 && st.rails.key && (!top || st.under.key)) // (the top's rail still being made: not the side's place first)
            {
                // the blocked bottom: the rule seeks the side edge's lowest free place instead (the bearing toward it)
                float seek = st.bearing;
                P low;
                if (bottom && st.rails.rail.rail[half > 0 ? 0 : 1].LowestOnSide(half, low)) // (the label toward the middle)
                    seek = BearingTo(low, W, H);
                out = PlaceEdgeArrow(k.rule, st.rails.rail, kit, seek, half, step, W, H, all, st.ast);
                if (out.ok && crossed && out.toGoal > leap)
                    across = true, st.ast.init = false, out = PlaceEdgeArrow(k.rule, st.rails.rail, kit, seek, half, step, W, H, all, st.ast);
                if (out.ok)
                    mode = 0, at = st.ast.at, lp = out.lp, sw = out.sw, st.seekBearing = seek;
                else if (found) // (a moving mark on the side's place: the top's, though farther)
                    mode = 1;
            }
            if (mode == 1)
                at = onTop, lp = 0.5f, sw = 1;
            if (EdgeStand to; mode < 0 && StandEdgeArrow(k.rule, kit, st.bearing, half, step, W, H, b, all, st.arrow ? &was : nullptr, to))
                mode = 2, at = to.at, lp = to.lp, sw = to.sw;
            // the top's own glide (the rule's speed); a jump (a new edge rule, a leap to the other half): faded in afresh. To or from its
            // stand without a rail it goes on where it was, or jumps
            const float moved = hypotf(at.x - was.at.x, at.y - was.at.y), most = k.rule.glideSpeed * (H / 1080) * step;
            across = across || (mode == 1 && crossed && moved > leap);
            const bool on = (mode == 2 || st.mode == 2) && (mode == 1 ? was.lp == lp && moved <= leap : moved <= most + 1);
            const bool jump = !st.arrow || across || (mode == st.mode ? mode == 2 && moved > most + 1 : !on);
            if (mode == 1 && !jump && moved > most)
                at = {was.at.x + (at.x - was.at.x) * most / moved, was.at.y + (at.y - was.at.y) * most / moved};
            if (mode >= 0 && jump && st.primed) // (its first showing and a jump while shown: faded in)
                st.fadeT = t;
            st.bottom = bottom, st.mode = mode, st.aout = out;
            st.arrow = mode >= 0;
            if (st.arrow)
            {
                st.at = at, st.lp = lp, st.sw = sw;
                const EdgeBox f = kit.Foot(lp, sw); // (its box: a keep-out for the small arrows placed after it, 1.4's order)
                st.arrowBox = {at.x + f.x0, at.y + f.y0, at.x + f.x1, at.y + f.y1};
            }
            st.arrowT = t;
        }
        if (st.stackT == t)
            st.fadeT = t; // (another target's)
        st.arrowA = !motion ? 1.0f : Clamp01(static_cast<float>(t - st.fadeT) / std::max(0.01f, k.flipFade));
        kit.meas = nullptr;
    }
    else
    {
        st.ast.init = false;
        st.arrowT = -1e9, st.half = 0, st.bottom = false, st.arrow = false, st.mode = -1;
    }
    // ---- the small arrows' rails: one a kind present off the screen, of its own footprint (its arrow, its words under it)
    {
        bool want[kWayKinds] = {};
        float nameW[kWayKinds] = {}; // (the widest name of each kind, whole; loot writes none)
        for (const Way& w : m.travel.ways)
            if (w.kind.Has() && w.kind.v >= 0 && w.kind.v < kWayKinds && w.ang.Has() && !(w.x.Has() && w.y.Has()))
            {
                want[w.kind.v] = true;
                if (w.kind.v == kWayHostile)
                    nameW[kWayHostile] = p.Width(L"x9", k.wayPx * u); // (their number's room)
                if (w.name.Has() && k.way[w.kind.v].words >= kWordsName)
                    nameW[w.kind.v] = std::max(nameW[w.kind.v], p.Width(Upper(w.name.v), k.wayPx * u));
            }
        for (int kind = 0; kind < kWayKinds; ++kind)
        {
            if (!want[kind])
                continue;
            float reach = 0, ww = 0, wh = 0;
            WayBox(p, k, kind, u, nameW[kind], reach, ww, wh);
            const float hw = std::max(reach, ww / 2), foot = reach + (wh > 0 ? 3 * u + wh : 0);
            st.smallFoot[kind] = {-hw, -reach, hw, foot};
            Hash h;
            h.F(W).F(H).F(b).F(roundf(hw)).F(roundf(reach)).F(roundf(foot)).F(k.rule.gapH).F(k.rule.gridPx).F(k.rule.insetB).F(k.rule.marginU).F(k.rule.cornerRadius);
            for (const KeepOut& q : st.keep)
                h.I(q.circle).F(roundf(q.x0)).F(roundf(q.y0)).F(roundf(q.x1)).F(roundf(q.y1)).F(roundf(q.r));
            (void)st.wayRail[kind].Want(h.h, in.later, [=, rule = k.rule, box = st.smallFoot[kind], keep = st.keep] { return BuildEdgeRail(rule, W, H, b, box, keep); });
        }
    }
    // A WAYPOINT'S WORDS NEVER LIE OVER OTHER WORDS - a panel's, a window's over the flight, the crosshair's rows, the target's block or its
    // edge arrow, the words of a waypoint before it: where one of those has their place over the diamond they take the nearest free one, along
    // that row, the row under the diamond, or right over or under the target's block. The one they have is kept while it is clear and no other
    // is much nearer. They glide there (kAsideS) by a way that is clear too, else they are there at once; with none they fade out, the
    // diamond alone under the panel (OW 1019), and in again
    const std::vector<WayDraw>& before = st.waysWere;
    std::swap(st.ways, st.waysWere);
    std::vector<KeepOut> others = st.keep; // (what they keep clear of)
    others.insert(others.end(), st.marks.begin(), st.marks.end());
    auto taken = [&](float x0, float y0, float x1, float y1) {
        KeepOut q;
        q.x0 = x0, q.y0 = y0, q.x1 = x1, q.y1 = y1, others.push_back(q);
    };
    const bool blocked = st.stack && st.side != kStackNone;
    if (blocked)
        taken(st.bx0, st.by0, st.bx0 + st.blockW, st.by0 + st.blockH);
    if (st.arrow)
        taken(st.arrowBox.x0, st.arrowBox.y0, st.arrowBox.x1, st.arrowBox.y1);
    auto aside = [&](WayDraw& d) {
        if (d.name.empty() && d.range.empty())
            return;
        const WayDraw* was = nullptr;
        for (const WayDraw& w : before)
            if (w.on && !w.under && w.kind == d.kind && w.id == d.id && st.primed && t >= st.lastT)
                was = &w;
        const float px = k.wayPx * u, g = k.rule.gapH * H, row = 2 * (Len(k.wayMark, k.wayMarkFloor, u) / 2 + 4 * u + 0.6f * px), over = d.y - row / 2, half = p.Width(d.Words(), px) / 2;
        const float spare = g / 2; // (what is clear where they stand, or pass: their letters' dark edge; a new place has the whole gap)
        auto box = [&](float to, float down) { return EdgeBox{d.x + to - half, over + down - 0.6f * px, d.x + to + half, over + down + 0.6f * px}; };
        auto clear = [&](float to, float down, float gap) { return ClearOf(box(to, down), others, gap, 0, W, H); };
        if (!clear(0, 0, was && (was->asideTo != 0 || was->downTo != 0) ? g : spare)) // (back over it only with the gap to spare)
        {
            const float reach = half + g + 8 * u + (blocked ? st.blockW : 0.0f);
            const float rows[] = {0, row, blocked ? st.by0 - g - 0.61f * px - over : 0, blocked ? st.by0 + st.blockH + g + 0.61f * px - over : 0};
            d.words = false;
            for (float by = 0; by <= reach + row && !d.words; by += 4) // (the way in all, along the row and to it)
                for (const float down : rows)
                    for (const float to : {by - fabsf(down), fabsf(down) - by})
                        if (!d.words && by >= fabsf(down) && fabsf(to) <= reach && clear(to, down, g))
                            d.words = true, d.asideTo = to, d.downTo = down;
            if (was && was->words && clear(was->asideTo, was->downTo, spare) &&
                (!d.words || fabsf(was->asideTo) + fabsf(was->downTo) <= fabsf(d.asideTo) + fabsf(d.downTo) + 12 * u))
                d.words = true, d.asideTo = was->asideTo, d.downTo = was->downTo;
        }
        const float left = was && motion ? expf(-static_cast<float>(t - st.lastT) / kAsideS) : 0.0f, to = d.words ? 1.0f : 0.0f;
        d.shown = was ? to + (was->shown - to) * left : to;
        if (d.shown < 0.03f && !d.words)
            d.shown = 0;
        if (!d.words) // (it fades where it was)
        {
            if (was)
                d.aside = was->aside, d.down = was->down;
            return;
        }
        const bool from = was && was->shown > 0;
        for (int step = from && left > 0 ? 16 : 0; step >= 0; --step) // (on its way it lies on nothing either: there it goes on at once, as the target's block)
        {
            const float share = left * static_cast<float>(step) / 16;
            d.aside = d.asideTo + (from ? (was->aside - d.asideTo) * share : 0.0f), d.down = d.downTo + (from ? (was->down - d.downTo) * share : 0.0f);
            if (clear(d.aside, d.down, spare))
                break;
        }
        const EdgeBox q = box(d.asideTo, d.downTo);
        taken(q.x0, q.y0, q.x1, q.y1);
    };
    // ---- the marks on the objects in view (h2_marks.h)
    const bool sensed = in.sense != nullptr; // (the sensor cue draws: its subject is its own)
    st.spots = MeasureMarks(m, k, sensed, W, H, u);
    // (a hostile's while it fires on the player: each shot's flash, its wedges in a block of their own)
    FireMarks(m, k.mark, st.fire, st.primed && t >= st.lastT ? static_cast<float>(t - st.lastT) : 0.0f, motion, st.spots);
    st.tgHeat = tg.id.Has() ? HeatOf(st.fire, tg.id.v, &st.tgFires) : (st.tgFires = false, 0.0f);
    st.tgFires = st.tgFires && st.shown >= 1; // (dimmed under a window: in its own slot, whose light it is)
    st.keys[0] = MarksKey(st.spots);
    {
        Hash h; // (the lit block: the marks' wedges, and the target's bracket while the fight says if it fires)
        h.I(static_cast<int64_t>(MarksKey(st.spots, true))).I(st.stack && st.tgFires);
        if (st.stack && st.tgFires)
            h.F(roundf(st.tx)).F(roundf(st.ty)).F(roundf(st.s)).I(st.fam).I(lroundf(st.tgHeat * 16));
        st.keys[4] = h.h;
    }
    // ---- the waypoints, the mission's, hostiles, players and loot (each kind's nearest, up to its count)
    st.ways.clear();
    int shownKind[kWayKinds] = {};
    std::vector<const Way*> order;
    for (const Way& w : m.travel.ways)
        if (w.kind.Has() && w.kind.v >= 0 && w.kind.v < kWayKinds)
            order.push_back(&w);
    std::stable_sort(order.begin(), order.end(), [](const Way* x, const Way* y) {
        // (contenders.md 1.4's order on one stretch: the waypoint's, the mission's, hostiles, players, loot; the nearest first
        // in a kind)
        static constexpr int kOrder[kWayKinds] = {0, 1, 5, 4, 3, 2};
        if (kOrder[x->kind.v] != kOrder[y->kind.v])
            return kOrder[x->kind.v] < kOrder[y->kind.v];
        return (x->range.Has() ? x->range.v : 1e30f) < (y->range.Has() ? y->range.v : 1e30f);
    });
    int drawnArrows = 0, noRoom = 0;
    bool targetSmall = false; // (the target's small arrow placed: its pointer while its edge arrow has none)
    std::vector<KeepOut> placed = st.keep; // (the outlines, the moving marks, then the target's arrow, then each arrow placed)
    placed.insert(placed.end(), st.marks.begin(), st.marks.end());
    if (st.stack) // (the target's bracket, with its words and bars)
    {
        const float g = k.rule.gapH * H;
        KeepOut q;
        q.x0 = st.tx - st.s - g, q.x1 = st.tx + st.s + g, q.y0 = st.ty - st.s - g, q.y1 = st.ty + st.s + g;
        placed.push_back(q);
        if (st.side != kStackNone)
        {
            q.x0 = st.bx0 - g, q.x1 = st.bx0 + st.blockW + g, q.y0 = st.by0 - g, q.y1 = st.by0 + st.blockH + g;
            placed.push_back(q);
        }
    }
    if (st.arrow)
    {
        const float g = k.rule.gapH * H;
        KeepOut q;
        q.x0 = st.arrowBox.x0 - g, q.y0 = st.arrowBox.y0 - g, q.x1 = st.arrowBox.x1 + g, q.y1 = st.arrowBox.y1 + g;
        placed.push_back(q);
    }
    // where along its kind's rail an object at `ang` has its arrow, before any other is in its way (px along the rail)
    auto railAt = [&](const EdgeRail& rail, float bearing) {
        float seek = bearing;
        // (the blocked bottom: the side edge's lowest free place, as the target's arrow)
        if (MeetsBottom(bearing, W, H))
        {
            P low;
            if (rail.LowestOnSide(BearingHalf(k.rule, bearing, W, H, 0), low))
                seek = BearingTo(low, W, H);
        }
        const float ar = seek * kPi / 180;
        const float place = EdgePlace(W, H, sinf(ar), -cosf(ar));
        return RailOnRay(rail, place, EdgePoint(place, W, H), W, H);
    };
    bool targetFoe = false; // the target, a hostile off the screen: where its small arrow would stand, its range
    P targetAt{};
    float targetRange = 0;
    const float foeWide = st.smallFoot[kWayHostile].x1 - st.smallFoot[kWayHostile].x0; // (an arrow's own width: nearer than that is one direction)
    for (const Way* w : order)
    {
        const int kind = w->kind.v;
        const bool waypoint = kind == kWayWaypoint || kind == kWayObjective;
        if ((shownKind[kind] >= k.way[kind].max && kind != kWayHostile) || (kind == kWayLoot && w->range.Has() && w->range.v > k.lootRange))
            continue;
        // (a hostile's fades out with its distance; the one the sensor cue shows has the cue's chevron, with its name)
        const float light = kind != kWayHostile || !w->range.Has() ? 1.0f : Clamp01((k.hostileGone - w->range.v) / std::max(1.0f, k.hostileGone - k.hostileFull));
        if (light < 0.02f || (kind == kWayHostile && sensed && w->id.Has() && m.sense.id.Has() && w->id.v == m.sense.id.v))
            continue;
        WayDraw d;
        d.kind = kind, d.fam = WayColour(k, *w), d.light = light, d.speaks = w->speaks.Has() && w->speaks.v;
        if (w->range.Has() && std::isfinite(w->range.v))
            d.range = Dist(std::max(0.0f, w->range.v));
        if (w->name.Has())
            d.name = Upper(w->name.v);
        if (w->x.Has() && w->y.Has() && std::isfinite(w->x.v) && std::isfinite(w->y.v))
        {
            if (!waypoint) // (on the screen: its mark, h2_marks.h)
                continue;
            d.on = true, d.x = w->x.v * W, d.y = w->y.v * H;
            // the same bearing as the target (contenders.md 1.5 [P]): inside its bracket grown wayUnder, the range alone, under
            const float gb = st.s + k.wayUnder * u;
            d.under = st.stack && fabsf(d.x - st.tx) < gb && fabsf(d.y - st.ty) < gb;
            // the target itself: its bracket writes its distance (while its words found room): not a second time under the diamond
            if (d.under && st.side != kStackNone && !st.range.empty() && IsTarget(m, w->id))
                d.range.clear();
            d.id = w->id.Has() ? w->id.v : 0;
            if (!d.under)
                aside(d);
        }
        else if (w->ang.Has() && std::isfinite(w->ang.v))
        {
            if (const EdgeRail& foes = st.wayRail[kWayHostile].rail; kind == kWayHostile && IsTarget(m, w->id) && w->range.Has() && foes.why.empty() && !foes.pts.empty())
                targetFoe = true, targetRange = w->range.v, targetAt = RailAt(foes, railAt(foes, fmodf(w->ang.v + 90 + 720, 360)));
            // the target itself: its edge arrow, when placed, is its one pointer (h2_model.h IsTarget)
            if (st.arrow && IsTarget(m, w->id))
                continue;
            // the line's waypoint off the screen: its arrowhead only while no line is drawn (the line's fallback, OW 1228 4b)
            if (st.line.drawn && m.travel.lineKind.Has() && kind == m.travel.lineKind.v)
                continue;
            const EdgeRail& rail = st.wayRail[kind].rail; // (still being made: empty)
            if (!rail.why.empty() || rail.pts.empty())
            {
                ++noRoom;
                continue;
            }
            d.bearing = fmodf(w->ang.v + 90 + 720, 360);
            const float s0 = railAt(rail, d.bearing);
            if (w->id.Has() && w->id.v)
                d.of.push_back({w->range.Has() ? w->range.v : 1e30f, w->id.v});
            // (the hostiles in one direction: the nearest one's arrow, with their number)
            if (kind == kWayHostile)
            {
                d.home = RailAt(rail, s0);
                const auto same = std::find_if(st.ways.begin(), st.ways.end(), [&](const WayDraw& o) { return o.kind == kind && hypotf(o.home.x - d.home.x, o.home.y - d.home.y) < foeWide; });
                if (same != st.ways.end())
                {
                    same->name = L"x" + std::to_wstring(++same->count), same->speaks = same->speaks || d.speaks, same->of.insert(same->of.end(), d.of.begin(), d.of.end());
                    continue;
                }
                if (shownKind[kind] >= k.way[kind].max) // (no more arrows; those that stand still count who is in their direction)
                    continue;
            }
            // the nearest place along its rail clear of the outlines and of every arrow placed before it (each placed box a
            // keep-out for the next: contenders.md 1.4); none: not drawn (fails closed)
            bool found = false;
            P at{};
            const float stepPx = 4;
            for (float dd = 0; !found && dd <= rail.len / 2; dd += stepPx)
                for (const float sgn : {1.0f, -1.0f})
                {
                    float s = EdgeMod(s0 + sgn * dd, rail.len);
                    if (s < 0)
                        s += rail.len;
                    const P q = RailAt(rail, s);
                    if (!FootHits(st.smallFoot[kind], q, W, H, placed))
                    {
                        at = q, found = true;
                        break;
                    }
                    if (dd == 0)
                        break;
                }
            // (no room: this way's object has no pointer of travel's - for the target, whose edge arrow found no room either,
            // none at all here: nothing stands on top of the panels. Travel then names it to no element after it (pointsAt),
            // so the sense cue's chevron, its subject the target, still points; said: "NO ROOM not drawn")
            if (!found)
            {
                ++noRoom;
                continue;
            }
            targetSmall = targetSmall || IsTarget(m, w->id);
            d.x = at.x, d.y = at.y;
            {
                const float g = k.rule.gapH * H;
                KeepOut q;
                q.x0 = at.x + st.smallFoot[kind].x0 - g, q.y0 = at.y + st.smallFoot[kind].y0 - g, q.x1 = at.x + st.smallFoot[kind].x1 + g, q.y1 = at.y + st.smallFoot[kind].y1 + g;
                placed.push_back(q);
            }
            ++drawnArrows;
        }
        else
            continue;
        ++shownKind[kind];
        if (d.kind != kWayHostile) // (the hostiles' arrows stand for whoever is there: their light is by their distance)
        {
            const auto was = std::find_if(before.begin(), before.end(), [&](const WayDraw& o) { return o.kind == d.kind && o.id == d.id && o.on == d.on; });
            const auto left = std::find_if(st.waysLeft.begin(), st.waysLeft.end(), [&](const TravelCarry::Left& l) { return l.way.kind == d.kind && l.way.id == d.id && l.way.on == d.on; });
            d.came = was != before.end() ? was->came : left != st.waysLeft.end() ? t - Rest(left->since, t) : st.primed ? t : -1e300; // (one that was going turns round)
        }
        st.ways.push_back(d);
    }
    // what a click on an arrow picks: the nearest of those it stands for; with the target in the same direction, the next one farther
    // than it, after the farthest the nearest again: click by click through all of them
    for (WayDraw& d : st.ways)
        if (!d.on && !d.of.empty())
        {
            for (const auto& one : d.of) // (one rule for every mark of who fires on the player: an arrow its hottest's heat)
                d.heat = std::max(d.heat, HeatOf(st.fire, one.second));
            d.pick = d.of.front().second;
            if (d.kind == kWayHostile && targetFoe && hypotf(d.home.x - targetAt.x, d.home.y - targetAt.y) < foeWide)
                for (const auto& [range, id] : d.of)
                    if (range > targetRange)
                    {
                        d.pick = id;
                        break;
                    }
        }
    // (a diamond on a panel goes under it, its words there or not)
    const float dia = Len(k.wayMark, k.wayMarkFloor, u) / 2;
    e.onPanel = std::any_of(st.ways.begin(), st.ways.end(), [&](const WayDraw& d) { return d.on && !ClearOf({d.x - dia, d.y - dia, d.x + dia, d.y + dia}, st.keep, 0, -2 * (W + H), W, H); });
    // what travel points at off the screen for the elements after it (ElementOut::pointed): the target, by its edge arrow or,
    // that one unplaced, by its small arrow (a sense chevron on the same object yields to either)
    e.pointsAt = (st.arrow || targetSmall) && tg.id.Has() ? tg.id.v : 0;
    // ---- the parts' keys (the slots: the marks' above, small arrows, stack, edge arrow)
    {
        Hash h;
        h.I(2);
        // (what is no more there, or is marked another way)
        const bool goes = !e.life->still && st.primed && t >= st.lastT && t - st.lastT < 1;
        const auto stands = [&](const WayDraw& o) { return std::any_of(st.ways.begin(), st.ways.end(), [&](const WayDraw& d) { return d.kind == o.kind && d.id == o.id && d.on == o.on; }); };
        for (const WayDraw& o : before)
            if (goes && o.kind != kWayHostile && !stands(o))
                st.waysLeft.push_back({o, t - Rest(o.came, t)}); // (from the light it had)
        st.waysLeft.erase(std::remove_if(st.waysLeft.begin(), st.waysLeft.end(), [&](const TravelCarry::Left& l) { return !goes || t - l.since >= kCross || stands(l.way); }), st.waysLeft.end());
        for (const TravelCarry::Left& l : st.waysLeft)
            h.I(l.way.kind).I(l.way.id).F(roundf(LeftAt(l.since, t) * 32));
        st.stackLeaves = goes && ((wasStack && (!st.stack || st.stackId != wasId)) || (wasArrow && (!st.arrow || st.stackId != wasId)));
        if (st.stackLeaves)
            st.stackLeftT = t, ++st.stackLeftN;
        st.keys[6] = goes && t - st.stackLeftT < kCross ? Hash().I(st.stackLeftN).F(roundf(LeftAt(st.stackLeftT, t) * 64)).h : 0;
        for (const WayDraw& d : st.ways)
            h.I(d.kind).I(d.fam).I(d.on).I(d.under).F(roundf(d.x)).F(roundf(d.y)).F(roundf(d.bearing * 4)).F(roundf(d.shown * 32)).F(roundf(ComesAt(d, t, e.life) * 32)).F(roundf(d.aside)).F(roundf(d.down)).F(roundf(d.light * 32)).I(d.speaks).I(d.pick).I(lroundf(d.heat * 16)).S(d.name).S(d.range);
        st.keys[1] = h.h;
    }
    {
        Hash h;
        h.I(3).I(st.stack).I(Rings(m));
        if (st.stack)
            h.I(st.tgFires).F(roundf(st.tx)).F(roundf(st.ty)).F(roundf(st.s)).I(st.fam).I(st.kit.named).I(st.kit.nameRgb).S(st.name).S(st.range).I(st.shieldOk).I(st.hullOk).I(st.shieldDown).F(roundf(st.shield * 2560))
                .F(roundf(st.hull * 2560)).F(st.bx0).F(st.by0).F(roundf(st.blockW)).I(st.side).I(st.plate > 0).F(roundf(st.plate * 32)).I(st.speakTo).I(st.apBy)
                .I(static_cast<int64_t>(BarKey(in, 0, tg.shieldKey))).I(static_cast<int64_t>(BarKey(in, 1, tg.hullKey)));
        st.keys[2] = h.h; // (one key for both: the block moves with its bracket, and both show its bars or rings)
        st.keys[5] = h.I(5).h;
    }
    {
        Hash h;
        h.I(4).I(st.arrow);
        if (st.arrow)
            h.I(st.speaks).F(roundf(st.at.x)).F(roundf(st.at.y)).F(roundf(st.drawBearing * 4)).F(roundf(st.lp * 256)).F(st.sw).I(st.fam).I(st.kit.named).I(st.kit.nameRgb).S(st.kit.name).S(st.kit.range).F(roundf(st.arrowA * 64)).I(lroundf(st.tgHeat * 16));
        st.keys[3] = h.h;
    }
    // ---- the report
    snprintf(buf, sizeof buf, "travel: u %.3f px (%.2f px at this screen's Normal 1080 equivalent); ", u, u * 1080 / H);
    st.said = buf;
    if (st.stack)
        snprintf(buf, sizeof buf, "the target's stack at %.0f,%.0f, bracket %.0f px across, name%s, range%s, bars: shield %s, hull %s; ", st.tx, st.ty, 2 * st.s,
                 st.name.empty() ? " unknown" : "", st.range.empty() ? " unknown" : "", st.shieldOk ? (st.shieldDown ? "DOWN" : "shown") : "not drawn (unknown)",
                 st.hullOk ? (hud2bars::Low(false, st.hull) ? "LOW" : "shown") : "not drawn (unknown)");
    if (st.stack)
    {
        st.said += buf;
        static constexpr const char* kSides[] = {"NOT DRAWN (no room clear of the outlines)", "above the bracket", "UNDER the bracket", "at the nearest free place"};
        snprintf(buf, sizeof buf, "its block (name and range, bars) %s, %.0f,%.0f %.0f x %.0f px (moved %.0f px sideways)%s%s; ", kSides[st.side], st.bx0, st.by0, st.blockW, st.blockH,
                 st.bx0 + st.blockW / 2 - st.tx, st.plate > 0 ? ", on a ground of its own" : "", !st.speaks ? "" : st.speakTo ? ", speaking" : ", speaking (its arcs find no room)");
    }
    else if (st.arrow)
        snprintf(buf, sizeof buf, "the edge arrow at %.0f,%.0f bearing %.0f deg from up (drawn %.0f%s), chevrons + name + range, %s, %zu keep-outs + %zu marks, light %.2f; ",
                 st.at.x, st.at.y, st.bearing, st.drawBearing, !st.bottom ? "" : st.half > 0 ? "; the blocked bottom: the RIGHT edge's lowest free place" : "; the blocked bottom: the LEFT edge's lowest free place",
                 st.mode == 2 ? (!st.rails.key ? "WITH NO RAIL: one is being made" : "WITH NO RAIL: no point of it fits") : st.mode == 1 ? "the top edge: words UNDER the chevrons" : st.aout.gap >= 0 ? (st.lp >= 0.5f ? "in an edge gap, label right" : "in an edge gap, label left") : "HUGGING the outline",
                 st.keep.size(), st.marks.size(), st.arrowA);
    else if (hasTarget && a.ta.Has())
        snprintf(buf, sizeof buf, "the edge arrow NOT drawn (no free place on the screen); ");
    else
        snprintf(buf, sizeof buf, "no target on or off the screen; ");
    st.said += buf;
    snprintf(buf, sizeof buf, "%zu objects marked in view (of %zu); ", st.spots.size(), m.travel.spots.size());
    st.said += buf;
    snprintf(buf, sizeof buf, "nav line %s (navline draws it)%s; %zu marks and arrows (%d arrows%s)",
             st.line.drawn ? "shown" : k.nav.on ? "none in the picture" : "off (the look)",
             st.targetWay ? "; the target is also a waypoint: the waypoint colour" : "", st.ways.size(), drawnArrows,
             noRoom ? ", some with NO ROOM not drawn" : "");
    st.said += buf;
    st.stackA = e.life->still ? 1.0f : FadeLight(static_cast<float>(std::min(1.0, (t - st.stackT) / kCross)));
    st.primed = true, st.lastT = t;
    sz.w = W, sz.h = H, sz.rows = 0;
    return sz;
}

void KeysTravel(const Model&, const ElementOut& e, Hash& kept, Hash&, Hash& live)
{
    const TravelCarry* st = static_cast<const TravelCarry*>(e.kindState.get());
    if (!st)
        return;
    kept.I(static_cast<int64_t>(st->lookKey)).F(st->k);
    for (uint64_t x : st->keys)
        live.I(static_cast<int64_t>(x));
}

namespace
{
// a small arrow at its anchor pointing along `bearing` (degrees from up), its words under it
void DrawWay(Painter& q, const TravelLook& k, const WayDraw& d, float u, Lists& l)
{
    const WayArrowLook& a = k.way[d.kind];
    const float ar = d.bearing * kPi / 180, dx = sinf(ar), dy = -cosf(ar), nx = -dy, ny = dx;
    const float s = Len(a.size, a.sizeFloor, u), lw = Len(a.line, a.lineFloor, u), al = a.alpha * d.light;
    float inner = 0; // (how far back from the anchor the arrow's inner end lies)
    if (a.end == kEndHead || a.end == kEndHeadDiamond)
    {
        const float hl = Len(a.headLen, a.headFloorL, u), hw = Len(a.headWid, a.headFloorW, u);
        const P tip{d.x + dx * hl * 0.55f, d.y + dy * hl * 0.55f}, bk{d.x - dx * hl * 0.45f, d.y - dy * hl * 0.45f};
        const std::vector<P> tri = {tip, {bk.x + nx * hw / 2, bk.y + ny * hw / 2}, {bk.x - nx * hw / 2, bk.y - ny * hw / 2}};
        q.Fill(tri, d.fam, 0.15f, 0.85f * al, l.v[kLInk]);
        Stroke(q, tri, true, std::max(1.0f, 1.2f * u), d.fam, al, l);
        inner = hl * 0.45f;
        if (a.end == kEndHeadDiamond)
        {
            const float r = Len(a.endSize, a.endFloor, u) / 2;
            const P c{d.x - dx * (inner + r + 2 * u), d.y - dy * (inner + r + 2 * u)};
            Stroke(q, {{c.x + dx * r, c.y + dy * r}, {c.x + nx * r, c.y + ny * r}, {c.x - dx * r, c.y - dy * r}, {c.x - nx * r, c.y - ny * r}}, true, std::max(1.0f, 1.4f * u), d.fam, al,
                   l);
            inner += 2 * r + 2 * u;
        }
    }
    else
    {
        const float depth = 0.6f * s, total = (a.n > 0 ? (a.n - 1) * a.step * u + depth : 0);
        const P tip0{d.x + dx * total / 2, d.y + dy * total / 2};
        for (int i = 0; i < a.n; ++i)
        {
            const P t{tip0.x - dx * i * a.step * u, tip0.y - dy * i * a.step * u};
            const P bk{t.x - dx * depth, t.y - dy * depth};
            Stroke(q, {{bk.x + nx * s, bk.y + ny * s}, t, {bk.x - nx * s, bk.y - ny * s}}, false, lw, d.fam, al * std::max(0.3f, 1 - 0.25f * i), l);
        }
        inner = total / 2;
        if (a.end != kEndNone)
        {
            const float r = Len(a.endSize, a.endFloor, u) / 2;
            const P c{d.x - dx * (inner + r + 2 * u), d.y - dy * (inner + r + 2 * u)};
            if (a.end == kEndRing)
                Stroke(q, Ring(c, r, r, 16), true, lw * 0.8f, d.fam, al, l);
            else if (a.end == kEndDiamond)
                Stroke(q, {{c.x + dx * r, c.y + dy * r}, {c.x + nx * r, c.y + ny * r}, {c.x - dx * r, c.y - dy * r}, {c.x - nx * r, c.y - ny * r}}, true, lw * 0.8f, d.fam, al, l);
            else
            {
                const std::vector<P> sq = {{c.x - r, c.y - r}, {c.x + r, c.y - r}, {c.x + r, c.y + r}, {c.x - r, c.y + r}};
                q.Fill(sq, d.fam, 0.2f, 0.6f * al, l.v[kLInk]);
                Stroke(q, sq, true, std::max(1.0f, lw * 0.6f), d.fam, al, l);
            }
        }
    }
    if (d.speaks) // (behind it, toward the middle)
        SoundArcs(q, {d.x - dx * (inner + 2 * u), d.y - dy * (inner + 2 * u)}, k.mark.sign * u, d.bearing + 180, k.mark.line * u, d.fam, al, l);
    // the words under the arrow (the rail's footprint holds them)
    float reach = 0, ww = 0, wh = 0;
    WayBox(q, k, d.kind, u, 0, reach, ww, wh); // (its reach alone)
    const float px = k.wayPx * u, y0 = d.y + reach + 3 * u;
    switch (a.words)
    {
    case kWordsRange:
        q.Word(d.x, y0, d.range, px, "ma", 0.86f);
        break;
    case kWordsName:
        q.Word(d.x, y0, d.name, px, "ma");
        break;
    case kWordsNameRange:
        q.Word(d.x, y0, d.name + (d.name.empty() || d.range.empty() ? L"" : L"  ") + d.range, px, "ma");
        break;
    case kWordsNameOverRange:
        q.Word(d.x, y0, d.name, px, "ma");
        q.Word(d.x, y0 + 1.2f * px, d.range, px * 0.86f, "ma", 0.86f);
        break;
    default:
        break;
    }
}
} // namespace

void PaintTravel(Ctx& c)
{
    if (!c.in.travel || !c.e.kindState)
        return;
    const TravelLook& k = *c.in.travel;
    TravelCarry& st = *static_cast<TravelCarry*>(c.e.kindState.get());
    const float W = c.W, H = c.H, u = st.k;
    if (c.chrome)
    {
        c.e.pending.clear();
        c.e.pending.push_back("the small arrows' words always under the arrow; the waypoint's diamond and words on the screen are no keep-out");
        c.e.pending.push_back("the edge arrow's label in two rows (name over range): one row; a fade-OUT at a jump (it fades in afresh only)");
        c.e.pending.push_back("the leader tick");
    }
    c.e.drew.erase(std::remove_if(c.e.drew.begin(), c.e.drew.end(), [](const std::string& s) { return s.rfind("travel:", 0) == 0; }), c.e.drew.end());
    c.e.drew.push_back(st.said);
    Look lk = c.p.LookOf();
    Palette(lk, c.m.travel.colours);
    auto slot = [&](int i) -> Lists* {
        Hash h;
        if (st.stackLeaves && (i == 2 || i == 3 || i == 5) && c.e.slotsUsed < c.e.slots.size()) // (the last target's, before it is another's)
        {
            const Lists& was = c.e.slots[c.e.slotsUsed].v;
            Lists& left = c.e.left;
            if (i == 2)
                left.Clear(), left.sheet = was.sheet;
            for (LitSpan s : was.lit)
                s.first += left.v[s.layer].size(), left.lit.push_back(s);
            for (int L = 0; L < kLayers; ++L)
                left.v[L].insert(left.v[L].end(), was.v[L].begin(), was.v[L].end());
        }
        h.I(0x7A0 + i).I(static_cast<int64_t>(st.keys[i])).I(static_cast<int64_t>(c.lookKey));
        return c.Own(h.h, i == 2 ? st.shown * st.stackA : i == 5 ? st.stackA : 1.0f);
    };
    // ---- 1 the marks on the objects in view (the navigation line: its own element, h2_navline.cpp)
    if (Lists* l = slot(0))
    {
        Painter q = c.p.With(*l, lk);
        q.Into({0, 0, W, H});
        PaintMarks(q, k, st.spots, u, *l);
        if (!q.ok)
            c.p.ok = false, c.p.why = q.why;
    }
    // ONE RULE FOR EVERY MARK OF WHO FIRES ON THE PLAYER (h2_marks.h HeatOf): drawn in the colour of its heat (its family's colour
    // in a look of its own, as the marks' wedges: h2_marks.cpp PaintMarks)
    auto heated = [](Painter& q, int fam, float heat, const auto& draw) {
        heat = roundf(heat * 16) / 16;
        if (heat <= 0 || fam < 0 || fam >= kFams)
            return draw(q);
        Look one = q.LookOf();
        one.fam[fam][0] = one.fam[fam][1] = HeatRgb(one.fam[fam][0], heat);
        Painter hq = q.With(one);
        draw(hq);
        if (!hq.ok)
            q.ok = false, q.why = hq.why;
    };
    // the target's bracket, its four corners
    auto corners = [&](Painter& q, Lists& l) {
        const float x = st.tx, y = st.ty, s = st.s, arm = std::max(2.0f, k.arm * s), lw = std::max(1.5f, k.lineW * u);
        const bool ring = Rings(c.m);
        const RingAt ra = RingOf(s, u);
        for (const P d : {P{-1, -1}, P{1, -1}, P{1, 1}, P{-1, 1}})
        {
            if (ring) // (the ring: a tick at each diagonal outside it, in the standing's colour, pointing at the target)
            {
                const float r1 = ra.out, r0 = r1 - kRingTick * u * 0.7071f;
                Stroke(q, {{x + d.x * r0 * 0.7071f, y + d.y * r0 * 0.7071f}, {x + d.x * r1 * 0.7071f, y + d.y * r1 * 0.7071f}}, false, lw, st.fam, k.lineA, l);
                continue;
            }
            const P cn{x + d.x * s, y + d.y * s};
            Stroke(q, {{cn.x, cn.y - d.y * arm}, cn, {cn.x - d.x * arm, cn.y}}, false, lw, st.fam, k.lineA, l);
        }
    };
    if (Lists* l = slot(4)) // (the wedges of those the fight says fire or not, the target's bracket then: a shot's flash remakes these alone)
    {
        Painter q = c.p.With(*l, lk);
        q.Into({0, 0, W, H});
        PaintMarks(q, k, st.spots, u, *l, true);
        if (st.stack && st.tgFires)
            heated(q, st.fam, st.tgHeat, [&](Painter& hq) { corners(hq, *l); });
        if (!q.ok)
            c.p.ok = false, c.p.why = q.why;
    }
    // ---- 2 the small arrows and the waypoint's diamond (route open, mission filled; its words in one row above it)
    for (const WayDraw& d : st.ways)
        if (d.pick)
        {
            const EdgeBox& f = st.smallFoot[d.kind];
            c.e.hits.push_back({d.x + f.x0, d.y + f.y0, d.x + f.x1, d.y + f.y1, ActionKind::Arrow, d.pick});
        }
    if (Lists* l = slot(1))
    {
        Painter q = c.p.With(*l, lk);
        q.Into({0, 0, W, H});
        const auto way = [&](const WayDraw& d, float lit) {
            struct Coming // (one just marked: up to its light; one that leaves: down)
            {
                Lists& l;
                const float light;
                size_t from[kLayers];
                Coming(Lists& o, float a) : l(o), light(a)
                {
                    for (int L = 0; L < kLayers; ++L)
                        from[L] = o.v[L].size();
                }
                ~Coming()
                {
                    if (light < 1)
                        ScaleAlpha(l, light, from);
                }
            } const coming(*l, lit);
            if (!d.on)
            {
                heated(q, d.fam, d.heat, [&](Painter& hq) { DrawWay(hq, k, d, u, *l); });
                return;
            }
            const float r = Len(k.wayMark, k.wayMarkFloor, u) / 2;
            const std::vector<P> dia = {{d.x, d.y - r}, {d.x + r, d.y}, {d.x, d.y + r}, {d.x - r, d.y}};
            if (d.kind == kWayObjective)
                q.Fill(dia, d.fam, 0.2f, 0.8f, l->v[kLInk]);
            Stroke(q, dia, true, std::max(1.0f, 1.6f * u), d.fam, 1, *l);
            if (d.under)
            {
                if (!d.range.empty())
                    q.Word(d.x, d.y + r + 4 * u + 0.6f * k.wayPx * u, d.range, k.wayPx * u, "mm", 0.86f);
                return;
            }
            if (const std::wstring words = d.Words(); d.shown > 0 && !words.empty())
            {
                size_t from[kLayers];
                for (int L = 0; L < kLayers; ++L)
                    from[L] = l->v[L].size();
                q.Word(d.x + d.aside, d.y + d.down - r - 4 * u - 0.6f * k.wayPx * u, words, k.wayPx * u, "mm");
                if (d.shown < 1)
                    ScaleAlpha(*l, d.shown, from);
            }
        };
        for (const TravelCarry::Left& o : st.waysLeft)
            way(o.way, LeftAt(o.since, st.lastT) * ComesAt(o.way, o.since, c.e.life));
        for (const WayDraw& d : st.ways)
            way(d, ComesAt(d, st.lastT, c.e.life));
        if (!q.ok)
            c.p.ok = false, c.p.why = q.why;
    }
    // the target's meters, bars or rings (OW 1227 3b: every target; the arch's cells; under barPlain px the lit top edge only)
    const bool ring = Rings(c.m); // (the bars' form: the rings round the target, the corners' ticks in `corners`)
    const RingAt ra = RingOf(st.s, u);
    const float cut = std::max(k.barCutFloor, roundf(k.barCut * u));
    auto lay = [&](Painter& q, Lists& l, const std::vector<std::vector<P>>& cells, bool plain, float value, int fam, bool hollow, int band, const Fact<uint32_t>& arch) {
        const int n = static_cast<int>(cells.size());
        CellPattern pat; // (the target's own equipment's, as its card's: h2_barlook.h)
        const bool worn = !cells.empty() && BarPattern(c, band, arch, cells[0], "the marked target", pat);
        PatternAs as(q, worn ? &pat : nullptr);
        const float lit = hollow ? 0 : value * n;
        const int whole = std::min(n, static_cast<int>(floorf(lit)));
        const float part = floorf((lit - whole) * 64) / 64;
        for (int i = 0; i < n; ++i)
        {
            const std::vector<P>& cl = cells[static_cast<size_t>(i)];
            q.CellBed(cl);
            q.CellOf({cl}, cl, fam, false, l.v[kLLight]);
            const float aa = i < whole ? 1.0f : i == whole ? part : 0.0f;
            if (aa <= 0)
                continue;
            if (plain)
                q.SmallCell(cl, fam, l.v[kLCells], aa);
            else
                q.CellOf({cl}, cl, fam, true, l.v[kLCells], aa);
            q.PatternOver({cl}, cl, l.v[kLInk], aa);
        }
    };
    // a band's cells in the order they light (0 the shield's, 1 the hull's): a ring's in its two halves, each from the foot up, so it
    // empties from the top down both sides alike, the hull's inside the shield's; a straight bar's in one, under the block's words
    const float np = k.namePx * u, rp = k.rangePx * u, high = std::max(c.p.LineHeight(np), c.p.LineHeight(rp));
    const StackRows box = RowsOf(k, u, st, ring);
    const bool words = st.side != kStackNone && !(st.name.empty() && st.range.empty());
    const float barsY = roundf(st.by0 + (words ? high : 0) + (box.bars > 0 ? k.wordGap * u : 0)), slant = c.p.LookOf().cellSlant * u;
    const bool shows[2] = {st.stack && (ring || st.side != kStackNone) && st.shieldOk, st.stack && (ring || st.side != kStackNone) && st.hullOk}; // (a block with no room clear of the outlines: none)
    auto cellsOf = [&](int band) {
        std::vector<std::vector<std::vector<P>>> rows;
        if (ring)
        {
            const float r = ra.r0 + (band == 0 && st.hullOk ? ra.w + ra.gap : 0); // (no hull read: the shield's in its place)
            const int n = std::max(6, std::min(20, static_cast<int>(roundf(kPi * r / (kRingCell * u))))); // (a half's)
            for (const float to : {0.0f, 2 * kPi}) // (the right half up to the top, then the left)
                rows.push_back(ArcCells(st.tx, st.ty, r, r + ra.w, kPi, to, n, cut));
            return rows;
        }
        const float x0 = roundf(st.bx0 + st.blockW / 2 - box.w / 2);
        const int n = k.barCell > 0 ? std::max(2, static_cast<int>(roundf(box.w / (k.barCell * u)))) : k.barCells;
        rows.push_back(BarCells(x0, barsY + (band && st.shieldOk ? box.step : 0), x0 + box.w, box.h, n, cut, slant));
        return rows;
    };
    auto meters = [&](Painter& q, Lists& l) {
        const bool plain = (ring ? ra.w : box.h) < k.barPlain;
        for (const int band : {1, 0})
            if (shows[band])
                for (const auto& cells : cellsOf(band))
                    band ? lay(q, l, cells, plain, st.hull, kFamHull, false, 1, c.m.target.hullKey) : lay(q, l, cells, plain, st.shield, kFamShield, st.shieldDown, 0, c.m.target.shieldKey);
    };
    // ... and each one's beat while it is low (h2_kinds.h LowSlot), over them where they stand
    auto beats = [&](bool apart, bool atop) {
        for (int band = 0; band < 2; ++band)
        {
            const uint64_t bar = shows[band] ? LowKey(c.m.target.id.Has() ? c.m.target.id.v : 0, band == 1, kLowTarget) : 0;
            Hash h;
            h.I(0x7B0 + band).I(static_cast<int64_t>(st.keys[5])).I(static_cast<int64_t>(c.lookKey));
            Lists* const red = LowSlot(c, h.h, bar);
            c.e.slots[c.e.slotsUsed - 1].apart = apart, c.e.slots[c.e.slotsUsed - 1].atop = atop;
            if (red)
                for (const auto& cells : cellsOf(band))
                    LowPaint(c, *red, cells, (band ? st.hull : st.shield) * static_cast<float>(cells.size()), band ? kFamHull : kFamShield);
        }
    };
    // ---- 3 the target's bracket and what stands at it: the autopilot's mark, the arcs while it speaks, the rings
    Lists* const at3 = slot(2);
    if (st.stack && st.ringOver) // (the rings are its bars: over the crosshair's rows as the block below)
        c.e.slots[c.e.slotsUsed - 1].apart = c.e.slots[c.e.slotsUsed - 1].atop = true;
    if (Lists* l = at3)
    {
        Painter q = c.p.With(*l, lk);
        q.Into({0, 0, W, H});
        if (st.stack)
        {
            const float x = st.tx, y = st.ty, s = st.s, arm = std::max(2.0f, k.arm * s), lw = std::max(1.5f, k.lineW * u);
            if (!st.tgFires) // (else in the lit block, slot 4)
                corners(q, *l);
            // THE AUTOPILOT'S MARK (OW 1873: "the HUD marking the target and showing whether it's your order or the autopilot's own
            // choice"): a second corner inside each of the bracket's, the bracket's own line - whole for the player's order, a dot
            // at each corner's point for the autopilot's own pick (a shape, not a colour: the bracket keeps the target's)
            if (st.apBy)
            {
                const float in = std::max(2 * lw, 0.22f * arm + lw), arm2 = std::max(2.0f, 0.55f * arm);
                for (const P d : {P{-1, -1}, P{1, -1}, P{1, 1}, P{-1, 1}})
                {
                    const P cn{x + d.x * (s - in), y + d.y * (s - in)};
                    if (st.apBy == 1)
                        Stroke(q, {{cn.x, cn.y - d.y * arm2}, cn, {cn.x - d.x * arm2, cn.y}}, false, lw, st.fam, k.lineA, *l);
                    else
                    {
                        const float r = std::max(1.0f, 0.75f * lw);
                        q.Fill({{cn.x - r, cn.y - r}, {cn.x + r, cn.y - r}, {cn.x + r, cn.y + r}, {cn.x - r, cn.y + r}}, st.fam, 0.2f, k.lineA, l->v[kLInk]);
                    }
                }
            }
            // it speaks on the comm: the marks' two arcs beside the bracket, by its upper corner; beside the rings
            if (st.speakTo)
            {
                const ArcsAt a = ArcsOf(k, st, u, ring, st.speakTo);
                SoundArcs(q, a.at, a.size, kArcsBearing[st.speakTo], lw, st.fam, k.lineA, *l);
            }
            if (ring)
                meters(q, *l);
        }
        if (!q.ok)
            c.p.ok = false, c.p.why = q.why;
    }
    if (ring)
        beats(st.ringOver, st.ringOver);
    // ---- 4 the target's block: the name with the range at its right, the bars under them. A mark apart (Slot::apart): it is clear of the
    // panels, so none of the marks above takes it under one with it, and it stays over the crosshair's rows
    Lists* const at4 = slot(5);
    if (Slot& sl = c.e.slots[c.e.slotsUsed - 1]; st.stack && st.side != kStackNone)
        sl.apart = true, sl.atop = st.plate > 0;
    if (Lists* l = at4)
    {
        Painter q = c.p.With(*l, lk);
        q.Into({0, 0, W, H});
        if (st.stack)
        {
            // (over the crosshair's rows: a ground of its own, a body of the wash-out pass, so what lies under it is not seen through it)
            const float bx = st.bx0, mid = bx + st.blockW / 2;
            const float by = st.by0;
            if (st.plate > 0)
            {
                const float o = kStackPlate * u;
                // (so dark for a device that gives the wash-out pass no copy of the scene: there it alone keeps the rows from showing through)
                q.Fill({{bx - o, by - o}, {bx + st.blockW + o, by - o}, {bx + st.blockW + o, by + st.blockH + o}, {bx - o, by + st.blockH + o}}, kColDark, 0, 0.8f * st.plate, l->v[kLDim]);
            }
            // the words at the top: the name, the range at its right (OW 2634)
            if (words)
            {
                float top = 0, nameFoot = 0, rangeFoot = 0; // (both sizes on one baseline: their figures' feet)
                const bool feet = q.InkRows(L"0", np, top, nameFoot) && q.InkRows(L"0", rp, top, rangeFoot);
                const float ny = by, ry = by + (feet ? roundf(nameFoot - rangeFoot) : (q.LineHeight(np) - q.LineHeight(rp)) / 2);
                float wx = mid - (st.nameW + st.rangeW + (st.nameW > 0 && st.rangeW > 0 ? kStackWordGap * u : 0)) / 2;
                if (!st.name.empty())
                {
                    st.kit.named ? q.WordIn(st.kit.nameRgb, false, wx, ny, st.name, np, "la") : q.Word(wx, ny, st.name, np, "la");
                    wx += st.nameW + kStackWordGap * u;
                }
                if (!st.range.empty())
                    q.Word(wx, ry, st.range, rp, "la", k.rangeTier);
            }
            if (!ring) // the bars under them, straight
                meters(q, *l);
        }
        if (!q.ok)
            c.p.ok = false, c.p.why = q.why;
    }
    if (!ring)
        beats(st.stack && st.side != kStackNone, st.stack && st.side != kStackNone && st.plate > 0);
    // ---- 5 the edge arrow (the approved v9 form: h2_edge.h DrawEdgeArrow), its chevrons at the look's directions
    if (Lists* l = slot(3))
    {
        Painter q = c.p.With(*l, lk);
        q.Into({0, 0, W, H});
        if (st.arrow)
        {
            st.kit.meas = &q;
            EdgeBox box, lb;
            size_t from[kLayers];
            for (int L = 0; L < kLayers; ++L)
                from[L] = l->v[L].size();
            heated(q, st.fam, st.tgHeat, [&](Painter& hq) {
                st.kit.meas = &hq;
                DrawEdgeArrow(hq, st.kit, st.at, st.drawBearing, st.lp, st.sw, st.fam, st.hostile, box, lb);
            });
            if (st.speaks) // (at its words' far end from the chevrons - their side of them, ArrowKit::LabelAt; no words: at the chevrons' -
            {              // and so far in that they reach no farther than the rail's clearance, k.rule.gapH: never on an outline)
                const float to = st.lp >= 0.5f ? 1.0f : -1.0f, size = 0.7f * k.mark.sign * u, line = k.mark.line * u;
                const float in = std::max(0.0f, kArcsReach * size + line / 2 + 1 - k.rule.gapH * H);
                const EdgeBox& at = st.kit.name.empty() && st.kit.range.empty() ? box : lb;
                SoundArcs(q, {(to > 0 ? at.x1 : at.x0) - to * in, (at.y0 + at.y1) / 2}, size, 90 * to, line, st.fam, k.lineA, *l);
            }
            st.kit.meas = nullptr;
            ScaleAlpha(*l, st.arrowA, from); // (faded in after a jump: a new edge rule or side)
        }
        if (!q.ok)
            c.p.ok = false, c.p.why = q.why;
    }
    // ---- 6 the last target's marks as they were, going
    const float left = st.keys[6] ? LeftAt(st.stackLeftT, st.lastT) : 0.0f;
    if (Lists* l = c.Own(left > 0 ? Hash().I(0x7A6).I(st.stackLeftN).h : 1, left); l && left > 0)
        *l = c.e.left;
    st.stackLeaves = false;
}

} // namespace h2
