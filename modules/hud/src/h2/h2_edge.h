// HUD 2's edge arrow placement (plan_050 unit 9): the ONE rule the maintainer approved as v9 ("Put it in, slower swap",
// OW 5 Dec 06:28), moved here from the bench (tools\bench\h2core.cpp, where it was a stand-in for a question) so the game
// and the bench place the arrow by the same code. His words: OW 4 Dec 21:31-21:33 it rides the screen edge and detours
// round each HUD element's outline, never on one, never jumping; 22:55 "Seek the nearest edge gap"; 5 Dec 04:43 it turns
// the way the target turns; 5 Dec 05:4x it never compacts: "It must keep its size and show the name of the target at all
// times. If that means it can't fit in small gaps - so be it"; 21:18 "a set amount of parameters and toggles".
// - the FORM, one size only: chevrons (PX4's three, px4_panels.cpp:907-974; their count, size and step the look's) turned to
//   the target's exact bearing about their centre (the anchor), the name and range beside them, upright, on the left or the
//   right. A change of side moves the label, whole, ROUND the chevrons over labelFlipEase (ArrowKit::LabelAt), so it never
//   crosses them. Each side has a footprint at rest and a RAIL (BuildEdgeRail): the line its anchor follows AS SEEN FROM THE
//   SCREEN'S MIDDLE - along each line from the middle, the farthest place that footprint reaches before it first meets the
//   screen's inset or a keep-out (grown by the gap, its corners rounded); neighbouring lines' places joined by a radial step;
// - ON THE EDGE: a rail point whose footprint lies at the screen's inset. A GAP: one stretch of a side's rail on the edge, at
//   least as long along the edge as the form is tall;
// - the HALF of the screen the bearing belongs to (EdgeHalf: changed only hysteresisPx past the middle): the arrow stands on it,
//   never on the other half, however near a free place there. The caller holds it, one per arrow, and hands it in;
// - per frame the GOAL: the bearing's place on the screen edge; the nearest gap to it along the edge on that half, its label
//   toward the screen's middle, at its place nearest the bearing. No gap in reach: the arrow HUGS the HUD's outline on the
//   bearing's line from the middle;
// - the MOVE (Glide): over the lines from the middle between the arrow's and the goal's in turn, at most glideSpeed, of it at
//   most inOutSpeed in or out, never stepping back over a line (it turns only toward its goal, or holds);
// - never on an element (fails closed): the drawn form fits where the arrow stands every frame, else it holds;
// - ALWAYS ONE: where the rule has no place - its rail is still being made, the outlines moved onto the arrow, no point of the
//   rail fits - the arrow stands without a rail (StandEdgeArrow), the same form; nowhere free on the whole screen: no arrow.
// The keep-outs are the caller's data: the outlines of the elements shown (h2_frame.cpp Place: ElementOut::others), the
// arch's disc; the rails are made again only when they change (the caller keys them: EdgeRailsKey; KeptRail).
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_paint.h"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace h2
{
struct EdgeBox
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
// a box the arrow keeps clear of (px); a circle: its disc inside its box (the arch)
struct KeepOut
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool circle = false;
    float cx = 0, cy = 0, r = 0;
    std::string id;
};
// the rule's parameters (v9; px at 1080 unless said)
struct EdgeArrowRule
{
    float insetB = 26;           // the footprint's outer side from the screen edge on a straight stretch, b (px4_panels.cpp's edge arrow)
    float marginU = 12;          // the footprint's least distance from any screen edge (x H / 1080; the number of hud_sizes.tsv's edge_u row)
    float gapH = 0.008f;         // the footprint's least clearance from a keep-out, x H (hud_sizes.tsv's gap_h row)
    float cornerRadius = 16;     // every turn of a rail rounded; at most 3.41 gaps
    float seekPx = 400;          // the farthest along the screen edge it seeks a gap from its bearing
    float glideSpeed = 1500;     // the arrow's top speed, px a second
    float labelFlipEase = 0.32f; // the label's way round to the other side, seconds (OW 5 Dec 06:28 "slower swap")
    float hysteresisPx = 40;     // a change of gap, or of the label's side past the screen's middle, waits this much
    float inOutSpeed = 600;      // the most the arrow's distance from the screen's middle changes, px a second
    float inOutSlope = 1;        // the steepest its way runs in or out, px toward or from the middle per px along the edge
    float gridPx = 2;            // the free region's cell (px at 1080: the rails' resolution)
};
// how far in from every edge of the screen the arrow's footprint stands, px (b: the screen's H / 1080); the target's block no less (h2_travel.cpp)
inline float EdgeInset(const EdgeArrowRule& r, float b, float H) { return std::fmax(r.insetB * b, r.marginU * H / 1080); }
struct EdgeRail
{
    std::vector<P> pts;     // the closed path of the footprint's centre, px, clockwise about the screen's middle
    std::vector<float> ray; // each point's line from the middle: its place on the screen edge (EdgePlace), px; never falling
    std::vector<float> rr;  // per line from the middle (one a px of the screen edge): the rail's distance from the middle
    std::vector<float> cum; // arc length at each point
    float len = 0, fw = 0, fh = 0;
    float top = 0;   // its points' least y, px: no place on it (RailAt: between two points) stands higher
    // the blocked bottom's place (contenders.md 1.4), found once as it is made: the lowest of its points on each side edge
    // ([0] the left, [1] the right: those within 3 px of the side's outermost point); lowOn false: none there (no points)
    P low[2] = {};
    bool lowOn[2] = {false, false};
    std::string why; // empty: made
    // that place on side `side` (> 0 the right, else the left); false: the rail never reaches it (the rule's own place stands)
    bool LowestOnSide(int side, P& out) const
    {
        const int s = side > 0 ? 1 : 0;
        if (lowOn[s])
            out = low[s];
        return lowOn[s];
    }
};
// the arrow's one form: n chevrons about the anchor (half: their circle's radius); the label, the hostile mark's room then the
// name and the range at px, beside them at place lp: 0 left of the chevrons, 1 right, between: on its way round them
struct ArrowKit
{
    float u = 1, sz = 0, step = 15, depth = 0, half = 0, px = 0;
    int chevrons = 3;
    float lineW = 3.2f, fade = 0.3f; // a chevron's line (u) and each next one's fall in light
    float markU = 19, clearU = 8;    // the hostile mark's room before the name, the label's room off the chevrons' circle (u)
    float rangeTier = 1;             // the range's size against the name's
    std::wstring name, range;
    bool named = false;              // the name in `nameRgb` (the one name colour rule, h2_model.h NameRgb); false: the look's white
    uint32_t nameRgb = 0;
    std::wstring rangeRoom;         // the widest range the footprint holds room for (so the rails stay as the range changes)
    Painter* meas = nullptr;         // (a painter for measuring words only)
    // its sizes from u, the chevrons' size and count (sz in u)
    void Set(float uu, int n, float szU, float stepU);
    float Width(const std::wstring& s, float at) const { return s.empty() || !meas ? 0 : meas->Width(s, at); }
    float RangeW() const { return std::fmax(Width(range, px * rangeTier), Width(rangeRoom, px * rangeTier)); }
    float LabelWidth() const { return Width(name, px) + RangeW() + (name.empty() || (range.empty() && rangeRoom.empty()) ? 0 : Width(L"  ", px)); }
    float MarkRoom() const { return markU * u; }
    float Clear() const { return half + clearU * u; }
    P LabelAt(float lp, float sw) const;
    EdgeBox Foot(float lp, float sw) const;
};
struct EdgeArrowRails
{
    EdgeRail rail[2];                     // per label side (0 left, 1 right)
    EdgeBox foot[2];
    std::vector<float> place[2];          // per rail point on the edge: its place on the screen edge, px; -1 off the edge
    std::vector<std::vector<int>> gapPts; // each gap's points on its side's rail
    std::vector<int> gapSide;             // each gap's label side (0 left, 1 right)
    float L = 0;                          // the screen edge's length round, px
};
struct EdgeArrowState
{
    bool init = false;
    P at{0, 0};       // the anchor
    float lp = 1;     // the label's place drawn (0 left of the chevrons, 1 right; between: on its way round them)
    float sw = 1;     // the way round them (+1 below, -1 above)
    int gap = -2;     // the gap sought (-1 hugging the outline, -2 none yet)
};
// a gap sought (SeekGap): which (-1 none in reach), its point nearest the bearing's place, how far along the edge that is (px;
// the gap in use counted hysteresisPx nearer)
struct GapSought
{
    int gap = -1, at = -1;
    float d = 0;
};
// (what one frame's step works out, the frame's own: a measure of it for a report is the reader's to take, never the game's each frame)
struct EdgeArrowOut
{
    bool ok = false;
    int side = 1, gap = -1;       // the goal: its label side and gap (-1 hugging the outline)
    float target = 0;             // the goal's arc position on its rail
    float seek = 0;               // the goal's distance along the screen edge from the bearing's place, px
    float travel = 0, edge = 0;   // this frame's move; the drawn footprint's distance from the screen edge
    float toGoal = 0;             // the anchor's distance from the goal, px
    bool waited = false;          // the label's slide or the move waited (or was cut) so the form fits
    float lp = 1, sw = 1;
};

// a place on the screen edge (clockwise from the top-left corner: the top 0..W, the right W..W+H, the bottom, the left), px
P EdgePoint(float p, float W, float H);
// where the line from the screen's middle along (dx, dy) meets the screen's edge: its place along the edge, px
float EdgePlace(float W, float H, float dx, float dy);
// the half of the screen a bearing belongs to (+1 right, -1 left) by the x where its line meets the screen's edge; the half
// in use (`held`; 0 none) kept until that is `hold` px past the middle
int EdgeHalf(float edgeX, float W, int held, float hold);
// that half for a bearing (degrees clockwise from up), held by the rule's own hysteresisPx
int BearingHalf(const EdgeArrowRule& r, float bearing, float W, float H, int held);
// whether x stands on that half, or no farther over the middle than the bearing's own edgeX (while the half is held)
bool OnHalf(float x, int half, float edgeX, float W);
// from place c to place a along the screen edge (L round), signed, in (-L/2, L/2]
float EdgeFrom(float a, float c, float L);
// fmodf(x, L) to the bit, without its cost where x is in reach already: x itself while |x| < L, x - L while L <= x < 2L
// (exact: Sterbenz), else fmodf. Every wrap of a place round the edge or along a rail (the CRT's fmodf took some 500 cycles,
// three for each gap point SeekGap weighs and each step of the top edge's search: the arrow's step 1.2-3.1 M cycles a frame
// with the target off the screen, 0.19-0.43 M with this; measured 12 Dec, the world's own frames replayed)
inline float EdgeMod(float x, float L) { return fabsf(x) < L ? x : x >= L && x < 2 * L ? x - L : fmodf(x, L); }
// a place on the screen edge as a bearing seen from the middle, degrees clockwise from up
float EdgeBearing(float p, float W, float H);
// the point of a rail at arc position s
P RailAt(const EdgeRail& R, float s);
// a footprint (about its anchor at `at`) off the screen or on a keep-out
bool FootHits(const EdgeBox& f, P at, float W, float H, const std::vector<KeepOut>& keep);
// a footprint's distance from the nearest screen edge, its anchor at `at`
float FootEdge(const EdgeBox& f, P at, float W, float H);
// the rail for one footprint; b the screen's H / 1080 (the inset's unit)
EdgeRail BuildEdgeRail(const EdgeArrowRule& r, float W, float H, float b, const EdgeBox& ft, const std::vector<KeepOut>& keep);
// both sides' rails and the gaps; `foot`: the form's footprint at rest with its label left and right (EdgeFeet)
struct EdgeFeet
{
    EdgeBox at[2];
    explicit EdgeFeet(const ArrowKit& kit) : at{kit.Foot(0, 1), kit.Foot(1, 1)} {}
};
EdgeArrowRails BuildEdgeArrowRails(const EdgeArrowRule& r, const EdgeFeet& foot, float W, float H, float b, const std::vector<KeepOut>& keep);
// A rail (EdgeRail, EdgeArrowRails) and the key of what it was made from (0: none yet, nothing stands on it). Want: brought to
// the key `want`; true when another rail than before stands. A rail takes some 35 ms, so where the host hands a worker
// (FrameIn::later) it is made there, one at a time, the old one standing until it is back and the newest key asked next; no
// worker (the bench, a frame the worker itself makes): made at once. `make` runs on the worker: it holds copies only
template <class T> struct KeptRail
{
    T rail;
    uint64_t key = 0;
    template <class Make> bool Want(uint64_t want, bool (*later)(std::function<void()>), Make make)
    {
        bool other = false;
        if (asked_ && asked_->done)
            rail = std::move(asked_->rail), key = asked_->key, asked_.reset(), other = true;
        if (key == want || (later && asked_))
            return other;
        if (later)
        {
            auto a = std::make_shared<Asked>();
            a->key = want;
            if (later([a, make] { a->rail = make(), a->done = true; }))
                return asked_ = std::move(a), other;
        }
        asked_.reset(), rail = make(), key = want;
        return true;
    }

  private:
    struct Asked
    {
        uint64_t key = 0;
        T rail;
        std::atomic<bool> done{false}; // set last: until then only the worker touches the rail
    };
    std::shared_ptr<Asked> asked_;
};
// the gap nearest to a place along the screen edge on that half, its label toward the middle, within seekPx; `inUse`: the gap
// the arrow has (-1 none), hysteresisPx nearer, the reach that much longer. sideOnly: of the half's side edge only
GapSought SeekGap(const EdgeArrowRule& r, const EdgeArrowRails& rails, int half, float place, int inUse, bool sideOnly, float W, float H);
// where a rail meets the line from the middle through screen-edge place p (its arc position), the nearest to `near`
float RailOnRay(const EdgeRail& R, float p, P near, float W, float H);
// one frame of the rule: `bearing` degrees clockwise from up, `half` the half of the screen held for it (BearingHalf), dt
// seconds (the caller holds it to a frame's, 1/30 s at most)
EdgeArrowOut PlaceEdgeArrow(const EdgeArrowRule& r, const EdgeArrowRails& rails, const ArrowKit& kit, float bearing, int half, float dt, float W, float H,
                            const std::vector<KeepOut>& keep, EdgeArrowState& st);
// the arrow as it stands: its anchor, its label's place round the chevrons (ArrowKit::LabelAt)
struct EdgeStand
{
    P at{};
    float lp = 1, sw = 1;
};
// THE ARROW WITH NO RAIL to go by, its whole form: the free place nearest the bearing's along the screen's edge on that half (the
// top edge's: the label under the chevrons; a side's: toward the middle; never the bottom edge), then the same ever farther in.
// `was`, where it stood the frame before (null: nowhere), is kept while it is free on that half and no other place is twice
// hysteresisPx nearer; it glides toward that one where the way is free, so it stands still or glides and never flickers
// between two. False: no free place on the screen
bool StandEdgeArrow(const EdgeArrowRule& r, const ArrowKit& kit, float bearing, int half, float dt, float W, float H, float b,
                    const std::vector<KeepOut>& keep, const EdgeStand* was, EdgeStand& out);
// the chevrons' lines (each a, the tip, c) about the anchor turned to the bearing
std::vector<std::vector<P>> ChevronLines(const ArrowKit& kit, P at, float bearing);
// the least distance from the chevrons' drawn lines to a box, px; at most 0: the label is on them
float ChevronGap(const ArrowKit& kit, P at, float bearing, const EdgeBox& b);
// the arrow drawn in family `fam` (the hostile mark when `hostile`): the chevrons about the anchor turned to the bearing,
// the label at place lp round them; `box` what it covers, `label` the label's box
void DrawEdgeArrow(Painter& p, const ArrowKit& kit, P at, float bearing, float lp, float sw, int fam, bool hostile, EdgeBox& box, EdgeBox& label);
// what the rails are made from, as a key (equal: the rails kept)
uint64_t EdgeRailsKey(const EdgeArrowRule& r, const ArrowKit& kit, float W, float H, float b, const std::vector<KeepOut>& keep);
} // namespace h2
