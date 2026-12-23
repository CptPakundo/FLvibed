// HUD 2's new renderer (HUD2CORE; design.md sections 2-4): the model in, a plan of draws out, held across frames.
// Each shown element (h2_elements.h's rows, placed by their order and give-way steps) owns a kept block - its chrome, made
// again only when what it was made from changes (its key) - a words block - what it says that changes seldom (a kind's
// KindFns::words: the card's name rows, the list's header and rows), made again only when its own key changes, so a target switch
// leaves the chrome as it was - and live slots, one per value word, each made again only when
// its own text or place changes; a meter's lit cells are a range of its kept block (drawn, not rewritten), its partial
// cell a slot. An element fails alone: a painter that reports a failure (a non-finite point, a font, the atlas full) or a
// row named in `fail` drops that element's blocks and says why; the others draw. Hit boxes turn a press into an action
// (h2_actions.h) naming its subject by fact id.
// The plan is dry: the draws a back end would make (per layer, the kept blocks' runs merged where they touch, one draw for
// the live slots), and the cost against design.md's bar: vertices sent, block bytes written, the frame's list growths,
// glyph lookups, draws, the kept total and the area covered. The Direct3D 8 back end is unit 5's; the bench rasterises the
// plan (tools\bench\flight\raster.h).
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_actions.h"
#include "h2_elements.h"
#include "h2_paint.h"
#include "h2_hectic.h"
#include "h2_hudlook.h"
#include "h2_life.h"
#include "h2_newcomer.h"
#include "h2_pictures.h"
#include "h2_standin.h"

#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace reticleview
{
struct Geometry; // (reticle_view.h: the arch's solved geometry)
}
namespace archdress
{
struct Dress; // (arch_dress.h: a house's arch cells)
struct Motif; // (arch_dress.h: a band's pattern values)
}

namespace h2
{
struct HitBox
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    ActionKind kind = ActionKind::None;
    uint32_t subject = 0;
};
// Where a slot's vertices stand: (x, y) -> (xx x + xy y + x0, yx x + yy y + y0). None: painted where they stand
struct Pose
{
    float xx = 1, xy = 0, yx = 0, yy = 1, x0 = 0, y0 = 0;
    static Pose At(P p, float scale = 1) { return {scale, 0, 0, scale, p.x, p.y}; }
    // a shape painted round 0, 0 pointing along x: its point at `p`, pointing along `to` (one long), scaled along and across
    static Pose Turn(P p, P to, float along = 1, float across = 1) { return {to.x * along, -to.y * across, to.y * along, to.x * across, p.x, p.y}; }
    P Of(float x, float y) const { return {xx * x + xy * y + x0, yx * x + yy * y + y0}; }
    bool operator==(const Pose& o) const { return xx == o.xx && xy == o.xy && yx == o.yx && yy == o.yy && x0 == o.x0 && y0 == o.y0; }
};
// How a panel's outline is drawn off the box it was placed and painted at while it grows, shrinks or moves (h2_grow.h): px, whole
struct GrowBy
{
    float dx = 0, dy = 0; // its left and top edge
    float ex = 0, ey = 0; // its right edge and foot
    float x1 = 0, y1 = 0; // its placed box's right edge and foot: an outline that reaches them is the panel's own
    float corner = 0;     // this far in from an edge an outline keeps its shape
    // what is painted in it (the one part a live word is made again for)
    struct Held
    {
        struct Band // from `y` (px, as painted) to the next one's: so far down, and cut there (drawn px)
        {
            float y = 1e30f, dy = 0, y0 = -1e30f, y1 = 1e30f;
            float dx = 0; // ... so far across, over `mx`: a strip of it torn (h2_life.h LifeNow::glitch)
        };
        static constexpr int kBands = 16;
        float mx = 0;                  // across
        float col = 1e30f, cx = 0;     // ... but what stands right of `col` (px, as painted: Framed::column) so far, with the right edge
        float colHead = 1e30f, colY = -1e30f; // (over colY right of colHead: Framed::headColumn)
        float x0 = -1e30f, x1 = 1e30f; // it ends there: the drawn outline's inner side where it is the smaller
        float soft = 0;                // under its first band's upper cut its light comes up over so many px (Framed::soft)
        float split = 0;               // torn: how far its strips' red and blue stand to either side (px)
        Band band[kBands];             // the first from the top on: what is over its rows (Lists::rows)
        Held() { band[0].y = -1e30f; }
        int At(float y) const
        {
            int k = 0;
            while (k + 1 < kBands && y >= band[k + 1].y)
                ++k;
            return k;
        }
        bool Cuts() const { return x0 > -1e29f || x1 < 1e29f || band[0].y0 > -1e29f || band[0].y1 < 1e29f || band[1].y < 1e29f; }
        bool Torn() const { return band[1].dx != 0; } // (Tear's strips: a still panel's alone, the first of them its second band)
        bool On() const { return mx != 0 || (col < 1e29f && cx != 0) || band[0].dy != 0 || Cuts(); }
        // what stands with the row at `y` whole, wherever it reaches (a name's leaving lines: Slot::row): that row's band alone, uncut
        Held Row(float y) const
        {
            Held o = *this;
            for (int k = 1; k < kBands; ++k)
                o.band[k] = {};
            o.band[0] = {-1e30f, band[At(y)].dy};
            return o;
        }
        bool Rides(float x, float y) const { return x >= (y < colY ? colHead : col); } // (what stands at x, y goes with the right edge)
        float Across(float x, float y) const { return Rides(x, y) ? cx : mx; }        // ... so far across
        bool operator==(const Held& o) const { return !memcmp(this, &o, sizeof o); } // (floats alone)
    } held;
    bool On() const { return dx != 0 || dy != 0 || ex != 0 || ey != 0 || held.On(); }
    bool operator==(const GrowBy& o) const { return !memcmp(this, &o, sizeof o); }
};
// a live word (or a partial cell): its own little block
struct Slot
{
    uint64_t key = 0;
    float at[4] = {};    // its element's placed box when it was made: made again in another (Ctx::Own; not in `key`: h2_sphere.cpp finds it by that)
    Lists v;
    bool made = false;   // made this frame
    bool moved = false;  // its pose another this frame (or it changed places with another slot: Ctx::Own)
    float light = 1;     // drawn at this share of its light: what only beats brighter and darker is painted once (Ctx::Own)
    uint64_t lowBar = 0; // a low bar's beat (h2_kinds.h LowSlot): whose bar it is, from which each frame gives `light`; 0: none
    float fade = 1;      // ... and at its element's (ElementOut::light)
    Pose pose;           // drawn standing there: what only moves, turns or grows is painted once (Ctx::Own)
    GrowBy::Held by;     // ... and with its panel, off the place it was painted at while that grows (Frame::Grow)
    Lists stood;         // `v` at its pose and `by` (either set), and `dimmed` that (or `v`) at its light (under 1): Frame::Plan's, by Settle
    Lists dimmed;
    bool posed = false, stale = true; // a pose is set; `stood` is not this content's at this pose
    float dimmedAt = 1;  // the light `dimmed` is at (1: none of this content)
    std::vector<V> wash; // its part of the wash-out pass's list (Frame::WashList; empty with Look::wash's method off)
    bool sit = true;     // its word asked for a situation's colour when made (Painter::usedSit): keyed on them (true until seen)
    // A MARK OF A SCREEN KIND WITH A PASS OF ITS OWN (DrawPass): it lies on no panel (its measure sees to that), so its element's others
    // go under one without it. `atop`: it lies on the marks of an element placed before it and is drawn after them. Its kind says both
    // after each Ctx::Own (which clears them); Frame::Passes says `pass`, every slot's: its element's, or its own
    bool apart = false, atop = false;
    int pass = 0;
    float row = NAN; // it goes with the row its panel paints at this height, whole (GrowBy::Held::Row; cleared by Ctx::Own); NAN: as it stands
    const Lists& Stood() const { return posed || by.On() ? stood : v; }
    void Grow(const GrowBy::Held& held)
    {
        const GrowBy::Held to = std::isnan(row) || held.Torn() ? held : held.Row(row);
        if (!(by == to))
            by = to, stale = moved = true, dimmedAt = 1;
    }
    // what it counts as sent this frame (Cost::sent, Frame::Made): its vertices made again, or 1, its pose alone
    size_t Sent() const { return made ? v.Count() : moved ? 1 : 0; }
    // what a back end sends (every frame, whole: the live lists): its vertices at its pose, their alpha at its light, so the
    // live lists stay one draw a layer whatever moves and beats in them
    const Lists& Shown() const { return light * fade < 1 ? dimmed : Stood(); }
    // ... a light as its vertices take it: in 256ths, held to 0 .. 1
    static float Dimmed(float light) { return static_cast<float>(static_cast<int>(std::max(0.0f, std::min(1.0f, light)) * 256 + 0.5f)) / 256; }
    void Settle();
    // its content made again, for `key` (0: none): the one way `v` changes, so nothing made of the old content stays
    Lists& Remake(uint64_t key);
};
// a run of an element's kept list drawn this frame (a meter's lit range); none in a layer: the whole list
struct Span
{
    int layer = 0;
    size_t first = 0, count = 0;
};
// A kept SUB-BLOCK of an element (a list's row, a card's body: h2_kinds.h Kept): what its maker painted once at (0, 0),
// kept by its key, and this frame's copy of it moved and cut at a box - what the buffers hold. A move (a scroll) paints
// nothing and looks up no glyph; it sends the copy again
struct Sub
{
    uint64_t key = 0, at = 0; // what it was painted from; where its copy lies and is cut
    Lists form, v;            // painted at (0, 0); the copy
    uint32_t seen = 0;        // the element's paint it was last drawn in (ElementOut::subSeen)
    bool used = false, made = false, moved = false; // this frame: drawn; painted; its copy made again
};
// The panels of a page along the screen's top edge (the place card, the rooms' tabs): each one's outline (px), and which of Model::windows
// it is. What who speaks hangs from, or stands between (Frame::Place)
struct TopPanel
{
    int window = 0;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
struct TopPanels
{
    uint64_t key = 0;
    std::vector<TopPanel> at;
};
// A panel's growing and shrinking (h2_grow.h; Frame::Grow): where its outline is drawn, and what it painted while what is drawn of it
// stands in its element's own lists
struct Growth
{
    bool has = false;                 // it is on the screen
    float to[4] = {}, now[4] = {};    // the box it was painted at (left, top, right, foot: px), and its outline's edges on their way there
    float size[2] = {}, asked[2] = {}, was[2] = {}; // its width and height; what its measure asked this frame (Place), and the last
    double opened[2] = {-1e300, -1e300};            // when its measure last asked for more than the frame before (GrowHolds)
    bool middle = false;              // (Framed::middle)
    bool fromRight = false;           // (Framed::fromRight)
    bool fromTop = false;             // (Framed::fromTop)
    bool fromFoot = false;            // (Framed::fromFoot)
    float hung = 0;                   // the last frame's ElementOut::down, in `now` and `to`: how far down round who speaks it was painted
    bool shut = false;                // its drawer is back in it (ElementOut::shuts)
    bool holds = false;              // it keeps a size no longer asked for, or stands where it does for one that does (Place)
    struct RowWay                     // a row of it (Lists::rows) on its way: where it is drawn, where it goes, and where it was painted
    {
        uint64_t id = 0;
        float now = 0, to = 0, at = 0, speed = 0;
        bool under = false; // it stands with the panel's foot and comes out from under its head (Framed::head)
        int over = 0;       // it changed places with others: drawn over every row of a smaller one until it stands (h2_grow.cpp RowsGo)
    };
    std::vector<RowWay> rows, rowsWere; // this frame's from the top down; the last one's
    std::vector<uint64_t> order;        // the order they go to now: on its way to the painted one a row at a time (RowsGo) ...
    float turnIn = 0;                   // ... the next in so long (s)
    float shell[4] = {}, shellTo[4] = {}, shellV[4] = {}; // the outline's edges without its drawer (ElementOut::slide), on their way; `now` is these and how far that is out
    // WHAT STOOD IN ITS DRAWER as it was last painted, on its way out (h2_grow.h KeepDrawer): the drawer shuts, or holds something else now - who
    // speaks, his words and his face each by themselves. `at`: the box it was painted at, `from`: what its light is a share of
    struct Gone
    {
        Lists lists;
        std::vector<V> host;
        float at[4] = {}, from = 1;
        bool turns = false; // (ElementOut::turns as the other came)
        uint64_t is = 0; // (what it is: ElementOut::holds, ElementOut::whose)
        int tex = 0;     // (whose picture `host` shows as it goes)
        void Clear() { lists.Clear(), host.clear(), is = 0; }
        size_t Count() const { return lists.Count() + host.size(); }
    } drawer, face, spare, spareFace; // (`spare`: kept before each paint, taken when that paint holds something else)
    uint64_t shows[2] = {};           // what its drawer and its face were as last painted
    float cross = 1, crossFace = 1;   // how far what it holds now has come in the other's place: the course's time, 0..1
    float lit[6] = {1, 1, 1, 0, 0, 1}; // the lights the lists below were made at: its drawer's; what it holds and its face as they come; what stood there and the face before as they go; its words block's
    struct Said
    {
        uint64_t is = 0;
        Lists lists;
        float at[4] = {}, from = 1; // (Gone::from)
        void Clear() { is = 0, lists.Clear(); }
    } wordsWere, wordsGone;           // its words block as last painted, and another's on its way out (ElementOut::says)
    float crossWords = 1;
    float hides = 0;                  // how much of a drawer that opens downward is still under its edge (px)
    GrowBy by;                       // this frame's
    uint32_t seen = 0;                // the paint the lists below were made of (ElementOut::subSeen)
    bool out = false, saidOut = false, wasOut = false, wasSaid = false; // the lists below (`words` apart) are what it painted; the last frame's were
    Lists kept, words, beat;
    std::vector<V> host;
    size_t hostDrawn = 0, hostGone = 0;
    size_t wordsAt[kLayers] = {};
    std::vector<Span> regions, spans;
    std::vector<HitBox> hits;
};
// the colours of the target's wire view (h2_wire.h ToneOf says which a part wears)
enum WireTone : uint8_t
{
    kWireWhole,   // the hull
    kWireQuarter, // a part that lost a quarter of itself
    kWireHalf,    // ... a half
    kWireMounted, // what is mounted on it
    kWireGun,     // ... a gun its pilot fires
    kWireChosen,  // the part the player chose, in its own picture over the view (TARGETINFO's contender: WireShot::chosen)
    kWireTones
};
// a live ship's picture an element shows (h2_shipcell.h): which object, where it stands (CellUse), its side on the screen (px). The rest
// of what is asked for it - how it is turned, its side's colour, what it lost - is the model's, read each frame (ShipsAsked); a
// sphere mark's turn and moments are the sphere's own (its eye, its lives' flashes: h2_threatmark.cpp Seat), so it says them here
struct ShipSeat
{
    uint32_t id = 0;
    int use = 0, px = 0;
    float turn[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}, lamp[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // (a mark's: ShipAsk::turn, lamp)
    float came = 0, hit = 0, launch = 0;                                                 // (a mark's: ShipAsk's)
    float tall = 0;                                                                      // (the own ship's: ShipAsk's)
};
// the view as the card stands: what its host makes one by; n 0: none shown
struct WireLook
{
    int n = 0;                      // its side (px)
    float line = 1;                 // a line's width (px)
    float low = 1, wide = 1;        // a beating part, as the warnings' outlines (h2_gauge.h): its steady light, its brighter copy's width (px)
    uint32_t tone[kWireTones] = {}; // by WireTone
    uint32_t light = 0;             // the soft light round the whole ones' lines (a hurt part's is its own colour)
    float glow = 1;                 // that light's strength (h2_paint.h Look::glowK)
    // THE PART CAMERA (TARGETINFO, OW 2506 / 2512; a bench switch: h2_panels_card.cpp kPartCam): the mounted thing the view
    // stands on (Target::mounts' index; -1: the target whole, as ever), the one it comes from, and how far on its way (0..1);
    // `camFill`: the part's half size as a share of the view's side there ("just enough so that the part is centered and the
    // corners are visible with some overhead beyond")
    int camTo = -1, camFrom = -1;
    float camMove = 1, camFill = 0.22f;
};
struct ElementOut
{
    const Row* row = nullptr; // its row as placed (the frame's own, by the layout): valid while the frame is
    const Newcomers* newcomers = nullptr; // (the frame's own, with its row: who is a new hostile, h2_newcomer.h)
    const LowBars* lows = nullptr;        // (... and the beat of other ships' low bars, h2_kinds.h LowSlot)
    const LifeNow* life = nullptr;        // (... and the light's moment, h2_life.h: a flash or a sweep of its own takes motion and strength here)
    uint64_t edgesLookKey = 0;            // (... and the edges look's stamp, h2_edges.h EdgesLookKey: made once a frame by Build, not by each edge row)
    bool shown = false;
    // what an element whose home is on this one stands on (`up`: there is one; Place): its box while it shows; where the calm
    // layer hides it and the pointer can bring it back, the place it keeps there, shown or not (h2_sense.h, ITS PLACE IS KEPT)
    struct Base
    {
        bool up = false;
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        bool kept = false; // calm's: it stands still, whatever the element's own box does
    } base;
    // what stands on it stands on its own box: that goes with its glide, and stands where it does for a size it keeps (h2_grow.h)
    bool Carries() const { return shown && base.up && !base.kept; }
    // the list alone: its form is the living cue's one row, bare (h2_sense.h CueRow), at the foot of its place (asked of its
    // measure by Place, or the measure's own word) - and the form it had when last shown, at the frame's start (a change of
    // form fades in as a new panel: Fade)
    bool bare = false, wasBare = false;
    bool top = false;                     // it covers every element that is not (a pop-up: its kind's measure says so; kPassTop)
    int pass = 1;                         // its draws' pass this frame (DrawPass; Frame::Passes)
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0; // its box
    float wFrom = 0;                     // the width its row's w gave it (px; 0: it measures its own): h2_kinds.h Size::wFrom
    PanelSide side = kSideGeneric;        // where that stands (h2_elements.h PanelSideAt): the outline it is measured and drawn in
    // how it comes and goes (h2_elements.h FadeRow; Frame::Fade, after it is painted): its light this frame, 0..1 - every list
    // of it at that share - and `fade` that light's clock. `leaving`: no longer shown, its last picture fading out where it
    // stood (`stood`); placing, the report and the input know it as not shown
    float light = 1, fade = 0;
    bool leaving = false;
    // one with an entrance of its own (no FadeRow): dark while it waits for an outline on its way out of its place (Fade);
    // and whether it was shown the frame before (it came)
    bool waits = false, wasHere = false;
    float stood[4] = {};
    bool turned = false;    // a window's last page, moved here as another took its place (Frame::Turn): it goes, quickly
    bool sendAgain = false; // (... this frame: its blocks are another row's now)
    bool turnsIn = false;   // ... and one that took a page's place: it comes once that one is nearly gone
    float scrimLight = -1;  // a window's darkened scene (Lists::scrim) at this light, the frame's one (Fade); under 0: at its own
    float over1 = 1; // what another program's window over it leaves of that light, eased (Given::over; uiease::Under), and `share`, the
    float share = 1; // factor in `light` of that and the flight HUD's coming (Given::fade): Frame::Under, its one writer
    bool off = false;    // the player turned it off (Given::partsOff): placed, its base kept, never shown (Build)
    bool closed = false; // ... closed it to its title bar (Given::partsClosed): its box is that bar, its base the whole panel's place
    bool Drawn() const { return ok && (shown || leaving) && light > 0; }
    bool Guarded() const { return Drawn() && light >= 1 && !stand.all; } // (in the wash-out pass: never while it fades)
    int rows = 0;                         // a list's rows shown
    bool circle = false;                  // its outline for placing: a circle (cx, cy, r), else its box
    float cx = 0, cy = 0, r = 0, over = 0, overW = 0; // (over, overW: h2_kinds.h Size::over)
    std::string gave;                    // why it gave way or is not shown
    const char* need = nullptr;           // not shown for a look the host did not hand in (h2_kinds.h Size::need); null: no such
    bool allUnknown = false;              // every fact it reads unknown: not shown (its facts named in `unknown` once), or shown
                                          // for its data-unknown stand-in's life (StandIn::room bump: `stand.all`)
    bool hovered = false;                 // in calm the pointer stood over its place as last placed (h2_sense.h THE REVEAL)
    bool noneKnown = false;              // every fact it reads unknown this frame (Place, before its measure): no word of
                                          // it measured for the trim (h2_panels_kit.h:its row's whole width), no text set
    bool ok = true;                       // false: failed alone (why)
    std::string why;
    uint64_t keyKept = 0, keyLive = 0, keyWords = 0;
    bool lettersWait = false; // a text of it was painted with a letter not made yet (h2_paint.h Atlas::RunOf): painted again when it comes
    bool fresh = false;      // its kept block made this frame
    bool freshWords = false; // its words block made this frame
    bool owed = false, owedWords = false; // ... made, and not drawn since (Cost::sent counts each when it is sent)
    Painter::SignSpan signsKept, signsWords; // how high the signs in its blocks stand (Painter::signs)
    int outlinesKept = 0, outlinesWords = 0; // lit outlines its blocks drew when made (Painter::outlines)
    int boxesKept = 0;                       // of them its panels' and boxes' (Painter::boxes)
    int cutsKept = 0, cutsWords = 0;         // words cut to their room when its blocks were made (Painter::cuts)
    int padWordsKept = 0, padWordsWords = 0; // keycaps naming pad buttons its blocks drew when made (Painter::padWords: none on a pad)
    // its words block, its kept block asked for a situation's colour when made (Painter::usedSit): its key holds the
    // situation's colours (true until a block is seen not to: fails closed). A panel's chrome asks none: it wears the light
    // map's (h2_light.h), so a change of them makes nothing again
    bool wordsSit = true, keptSit = true;
    bool liveSit = true; // (likewise its live slots and its sub-blocks, at its last paint: in its live key)
    double area = 0;         // screens its drawn triangles cover (FrameIn::area)
    Lists kept;
    // its words block (none for a kind without KindFns::words), drawn in each layer where its kind painted it into the kept
    // block's list (wordsAt: Ctx::Words; the kept list's end when not said) - the kept list's part before, the words, the
    // part after, end to end in the layer's buffer (Plan, Buffers, ElementPieces, h2_blocks.h Make): one run, the order the
    // kind painted; the facts each block drew as unknown and its parts' gaps, the words block's first (`unknown` and `gaps`
    // below: the two together, as the kind painted them)
    Lists words;
    size_t wordsAt[kLayers] = {};
    // what beats for a new warning (h2_gauge.h BeatLine: an outline's brighter, thicker copy, its light alone), made with its
    // kept block and drawn after every element's and stand-in's lists at the shared beat's light (Frame::beatLight_): every
    // frame's light its own, nothing sent
    Lists beat;
    std::vector<std::string> unknownOf[2];
    std::vector<UnknownPart> gapsOf[2];
    std::vector<Slot> slots;
    size_t slotsUsed = 0;
    std::vector<Sub> subs; // its kept sub-blocks, drawn after its kept and words lists in each layer (Plan, Buffers, h2_blocks.h)
    uint32_t subSeen = 0;  // its paints' count (the sub-block longest out of sight is the first made over)
    std::vector<Span> regions; // the parts of its kept lists drawn only as their spans say (its meters' lit overlays)
    std::vector<Span> spans;   // this frame's lit runs inside its regions
    // its meters (h2_kinds.h Meter): their cells' starts in its kept cells list (n + 1 each: the last its end)
    struct MeterAt
    {
        int id = 0;
        size_t at = 0; // its first start in `cells`
        int n = 0;     // its cells (both halves)
        bool mirror = false, known = false;
        bool over = false; // a pattern laid over them: n + 1 starts more, in the ink layer
        bool cover = false; // their bodies laid over (Painter::CellCovers): n + 1 starts more, first, into `covers`
        std::vector<V> covers; // the black covers under them, never drawn as they stand: the lit ones copied into the meter's slot
        // (a straight bar's pattern likewise, CellPattern::straight: a few quads a bar. As a range of the kept ink, the unlit cells
        // behind the lit ones cut that layer's run: a draw more a bar)
        bool overIn = false;
        std::vector<V> overs;
        // the cells' marks at their lit colour (CellShape::marks), from the crown out as the covers, n + 1 starts in `markAt`:
        // the lit ones copied into the slot's ink over the unlit marks of the kept block (empty: no marks)
        std::vector<V> marks;
        std::vector<size_t> markAt;
        // a straight row's cells, for its one light (Painter::RowGlow), laid in the slot for as many as are lit; empty: each cell's its own
        std::vector<std::vector<P>> glows;
        GlowDir along;
        int fam = 0;
    };
    std::vector<MeterAt> meters;
    std::vector<size_t> cells;
    std::vector<Lists> parts; // moving parts' templates (h2_kinds.h PartTemplate)
    uint32_t partsMade = 0;   // their making's count (in a copy's key: a template made again - a new colour - copies again)
    std::shared_ptr<void> kindState; // what its kind solved for this screen (the arch's geometry), and the key it was solved for
    uint64_t kindKey = 0;
    // a meter pattern with faces it drew (Atlas::PatternShow; the arch's throttle: the engine's look by its state, shown again
    // on each paint and the state in its live key, KeysArch); 0: none
    uint64_t patternBox = 0;
    std::vector<HitBox> hits;
    std::vector<std::string> unknown; // the facts it drew as unknown (its row's form)
    std::vector<std::string> pending; // what it does not draw yet
    // the unit it is laid out and painted at this frame (Place) and Normal's: the text's size, Normal's own for what is no text
    // (ElementDef::sized), a smaller text's where its content needs it (h2_frame.cpp Place)
    float u = 0, uN = 0;
    // a home on the middle of the top edge: the free span there and the height over the clear centre (px; Place, before its
    // measure; 0 for the other homes; roomW at a row's second place: its panel's width; Home::Under: its parent's, and roomH
    // from its parent's foot down to the first outline in its column, the layout's keep over that; at a top corner, of what
    // leaves rather than stand in the clear centre: roomW the room beside that) and the
    // element its marks go to when they leave (its row's parent; null: none)
    float roomW = 0, roomH = 0;
    float underX = 0, underY = 0; // (Home::Under: its left edge at its row's width, its parent's foot; px, before its measure)
    bool atEdge = false; // (ElementDef::drawerDown: out of the screen's own top edge, no panel over it)
    float hangsW = 0; // (ElementDef::drawerDown: the width of the panel it hangs from, px; 0: from the screen's edge, or that one is too narrow for it)
    float joins = 0; // (... and how far over that outline's foot it begins, px: joined to that panel, whose outline goes round it, ElementOut::down, and in its light)
    float hangsY = 0; // (... and where that panel's outline ends, its drawer shut, px)
    const char* hangsFrom = nullptr; // (... and that panel's id: the two overlap by design, coming, standing and leaving: one that leaves keeps it, Place; null: the screen's edge)
    // ITS DRAWER ON ITS WAY OUT AND BACK (Frame::Slides), a panel's own (LB's, the weapon groups', the scan's) or the element itself (who speaks): the
    // course's time (0..1) and its light. By edge (left, top, right, foot: px): how far the drawer takes the outline past its panel's own - `to`
    // now, `deep` on its way there from `was` -, how much of that is in the box as placed and painted, and how much is out this moment
    struct Slide
    {
        float way = 0, light = 0, ease = 1;
        float was[4] = {}, to[4] = {}, deep[4] = {}, placed[4] = {}, out[4] = {};
    } slide;
    bool turns = false; // ... what it held goes first, then this comes (who speaks: another line); else the two cross
    bool faceTurns = false, faceInPlace = false; // (so its picture alone; its texels are written in place, so nothing of the last one is left to go: a wire view)
    uint64_t says = 0;  // whose words its words block says (the target card's: 0 not said): another's cross with them
    uint64_t holds = 0, whose = 0; // what stands in its open drawer, and whose head, as painted (0: not said): another crosses with it (Growth::Gone)
    float gap = 0; // the room its look keeps from what it stands under or slides off (px; its last measure's Size::gap)
    float keeps = 0; // the room kept free under it for what hangs there (px; its last measure's Size::keeps)
    float drawer = 0; // its open drawer's width in its box (px; its last measure's Size::drawer)
    // where that drawer has room beside the arch (h2_drawer.h): the arch's rim with the panels' room round it and the width of what stands on
    // this panel (Place, before its measure); where it stands then, and how far its left side and its top have to go back while it shuts, its
    // outline as it was (px; the measure's)
    DrawerRim rim;
    float perch = 0;
    // the most a bottom corner's fixture may be high: under the panel in the corner over it at its tallest and what stands on this one at its (px;
    // KindFns::tall; 0: no end)
    float high = 0;
    DrawerSeat seat;
    float shuts[2] = {};
    float down = 0; // who speaks hangs from it (ElementDef::drawerDown): so much further down its outline goes, round that drawer as far as it is out (px; 0: shut). Its place stays its box
                    // (y1), its painted outline and its light have this too (h2_grow.cpp GrowBox, Frame::LifeOf)
    float reach[4] = {}; // its ornaments' room in its box, outside its outline (px: left, top, right, foot; its last measure's Size::reach)
    // its kind's word, set by its measure: the pointer is on it, so at the top centre it stands where it stood while that
    // stays clear of the panels beside it (Place), its buttons never moving away from under the pointer (the maneuver row,
    // h2_edges.cpp MeasureEdges, which also holds its width then)
    bool held = false;
    // a row with a second place (Row::second): whether it stands there, what it shows (its kind's measure: a key a thing,
    // the same while that thing stands), how far up it slid from that place and how tall its panel stands (Row::panel; px);
    // and the four as it was last on the screen, at the frame's start (the hold)
    bool second = false, wasSecond = false;
    float lift = 0, wasLift = 0, beside = 0, wasBeside = 0;
    std::vector<uint64_t> shows, showed;
    const ElementOut* goesTo = nullptr;
    const ElementOut* restsOn = nullptr; // whose outline gave it its place: the one it stands on or beside, else the one it slid off (Place)
    // how far it slid from its home this frame giving way (px, Place) and off whose outline, when every pass slid off that one
    // alone (null: none, or more than one) - the box gate's arch rule (tools\bench\h2core.cpp BoxGate: risen off the arch by
    // what the arch's outline needs at that screen, the one rule for every aspect)
    // (with the hold's lift, ElementOut::lift: how far it stands up from its home, the lift held off what it slid off then)
    float slid = 0;
    const ElementOut *slidOff = nullptr, *wasSlidOff = nullptr;
    Growth grow;                         // (its box above is where it is placed and painted; its outline is drawn at that and `grow.by`)
    bool announce = false;           // the Neural Net panel announces the new objective this frame (Frame::Announce)
    bool lineHead = false;           // the spoken line, placed before this one, stands with the speaker's head in it (h2_edges.h HeadInLine)
    bool noRoom = false;             // not shown: it gave way to another outline or the screen's edge (Place)
    bool wasShown = false, wasHidden = false; // (shown / hidden whole at the frame's start: Place's edges, whatever its passes)
    std::vector<std::string> drew;    // what it drew beyond its own chrome, said (the arch: each band's pattern)
    std::vector<UnknownPart> gaps;    // the parts it could not draw, where they would stand (its chrome's: Ctx::UnknownAt)
    // (an element of the whole screen, Home::Screen: the outlines of the elements of the other bands shown before it - the
    // arch, the panels - for its own marks to keep clear of; Place fills it)
    struct Other
    {
        bool circle = false;
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0, cx = 0, cy = 0, r = 0;
        bool mark = false; // a moving mark's outline (ElementOut::marks), not a panel's
        const Row* row = nullptr; // whose outline (the LB modifier's hints stand at their elements: h2_lb.cpp)
        float over = 0, overW = 0; // the room over a circle's crown its own panel takes, shown or not (h2_kinds.h Size::over)
        float reach[4] = {};       // its ornaments' room in its box (ElementOut::reach)
    };
    std::vector<Other> others;
    // a screen kind's own marks' outlines (its measure sets them: the middle's block), keep-outs for the screen elements
    // measured after it in ANY band (its own box is the whole screen, so others would get nothing from it)
    std::vector<Other> marks;
    // ONE POINTER AN OBJECT OFF THE SCREEN (12 Dec 23:10): the object a screen kind's edge arrow points at this frame (its
    // measure sets it: travel's target, by its edge arrow or its small arrow; 0 none), and the ones the screen elements placed
    // before it point at (Place fills it): an element points at none of those again. So the one that yields is placed after
    // the one it yields to: ElementDef::after, held when the layout file is read
    uint32_t pointsAt = 0;
    // a mark of it drawn as a line alone lies on a panel (travel: a waypoint's diamond): under the panels with it (Frame::MeetsPanel, which reads
    // inks and words, and cannot tell a line in the light's layer from its glow)
    bool onPanel = false;
    std::vector<uint32_t> pointed;
    // the list's bare row stands this frame (placed before it: Place fills it): the sensor cue's words are there, its mark at the
    // object says none (OW 1609 "a bracket and a bare list row"; one distance an object, OW 1944)
    bool rowSays = false;
    StandLifeState stand;            // its data-unknown stand-in (h2_standin.h; nothing without FrameIn::standIn)
    // a texture the host owns (h2_pictures.h kHostHead, kHostShips: the speaker's head, h2_comm.h; the live ships'), never copied into
    // the atlas: its quads, part of the kept block, drawn as one draw of their own after layer `hostLayer`, the texture and their colours
    // premultiplied (ONE / INVSRCALPHA)
    std::vector<V> host;
    int hostTex = 0, hostLayer = -1;
    size_t hostGone = 0; // the last so many of `host`: the head before this one, on its way out (kHostHeadGone)
    // its host quads are drawn: while it is shown, and with its panel on its way out: the speaker's head, and the live ships (a ship's cell
    // keeps its place for half a second after it was last asked for, h2_shipcell.cpp kGone, longer than any panel takes to go)
    bool HostDrawn() const { return hostTex && Drawn(); }
    WireLook wire; // (the card's: the host's ask, h2_wire.h)
    std::vector<ShipSeat> seats; // the live ships it shows (h2_shipcell.h ShipsAsked), set at each of its paints
    size_t hostDrawn = 0; // its first hostDrawn vertices drawn this frame (the opening: a prefix, nothing rewritten)
    Lists left;           // what a kind of marks keeps of an earlier paint as it goes (travel: the last target's); gone when the atlas is made anew
    std::vector<V> wash;  // its kept and words blocks' part of the wash-out pass's list (Frame::WashList), made for their keys' washKey
    uint64_t washKey = 0;
    uint32_t washMade = 0; // moves on whenever `wash` is made again (a back end's stamp: h2_blocks.h)
};
// An element's layer `L` in its paint order: its kept list's part before its words block, the words block, the kept list's
// part after (ElementOut::wordsAt); each piece its first vertex and its count (none: 0), and the lists it is part of, from
// where (what the light map's coordinates are asked of: LightMap::Uv)
struct Piece
{
    const V* v = nullptr;
    size_t n = 0;
    const Lists* of = nullptr;
    size_t from = 0;
    int element = -1; // its place in Frame::els (Frame::Buffers says it)
};
inline void ElementPieces(const ElementOut& e, int L, Piece out[3])
{
    const std::vector<V>&k = e.kept.v[L], &w = e.words.v[L];
    const size_t at = e.wordsAt[L] < k.size() ? e.wordsAt[L] : k.size();
    out[0] = {k.data(), at, &e.kept, 0}, out[1] = {w.data(), w.size(), &e.words, 0}, out[2] = {k.data() + at, k.size() - at, &e.kept, at};
}
struct Cost
{
    size_t subsMade = 0, subsMoved = 0; // kept sub-blocks painted; of the others, copies made again (moved or cut elsewhere)
    size_t sent = 0;       // vertices written this frame (kept blocks made, slots made; a slot only moved: 1, its pose)
    size_t blockBytes = 0; // bytes written to kept blocks
    size_t grows = 0;      // the frame's own lists grown (a stand-in for allocations; the bench counts its operator new)
    size_t lookups = 0;    // glyph lookups
    size_t draws = 0;
    size_t coats = 0;      // of the draws, the light map's further coats (a light past LightMap::kOneCoat: h2_light.h)
    size_t lightBytes = 0; // the light map's texel bytes changed this frame: all that a moving light sends
    size_t kept = 0;       // vertices held (kept blocks and slots)
    double area = 0;       // screens covered by the drawn triangles (FrameIn::area)
    int atlasRepaint = 0;  // passes painted again, by these causes:
    bool atlasGrew = false;       // the atlas grew
    bool profilesEmptied = false; // the line profiles were full: let go, the frame's own made again
    bool profilesOver = false;    // and the frame's own do not fit either: an element lacking one is not drawn
    bool atlasCleared = false;    // the atlas itself was full (the looks worn before): emptied, the frame's own made again
    bool atlasOver = false;       // and the frame's own do not fit either
    size_t picsOut = 0;           // the pictures without room in it, each one's place empty (Frame::PicsOut names them)
};
// The bar a frame's Cost is held to (plan_050 unit 2), ONE place: tests\unit\h2_frame_test.cpp, h2_comm_test.cpp,
// h2_standin_test.cpp and flbench core --cost (tools\bench\h2core.cpp) read it. draws 22: OW 5 Dec 04:36 "22 steps, fix
// re-sending" (the wash-out guard then drew twice; since 10 Dec once, its fallback twice; the fight's 1,500 kept). draws 23: OW 5 Dec 20:4x "Allow the
// extra step (Recommended)" (a list row's fire mark in a slot of its own: one live draw more while a contact fires; the
// stand-in A over the fight fixture 23).
struct CostBar
{
    static constexpr size_t draws = 23;
    static constexpr size_t kept = 40000;
    static constexpr size_t unchangedSent = 40;
    static constexpr size_t oneNumberSent = 100, oneNumberLookups = 8;
    static constexpr size_t fightSent = 1500, fightLookups = 100;
};
// A docked page's (plan_050 unit 13): CostBar's draws, kept and unchangedSent as they are, and what one press may send. The
// row in hand one step on: a fight frame's. A list one row on: its rows stand elsewhere, so they are sent again - one list
// of the page's two, with the card between them: a quarter of what a frame may keep, once a press (bench: dockcase.h Steps)
struct PageBar
{
    static constexpr size_t handSent = CostBar::fightSent;
    static constexpr size_t scrollSent = CostBar::kept / 4;
};
// A frame while a panel grows, shrinks or moves (h2_grow.h; about 0.3 s a change): the most one sent, 6,773 vertices (the Neural Net's line
// coming, fight+middle+edges+large at 3440x1440; flbench core --cost, tools\bench\growcase.h), and a tenth over it. Not held to it: the
// frame a panel is first drawn in, the whole of it sent once, glide or none (the target's card: 8,516 in that scene, 8,078 in fight+edges at
// 1920x1080, where the same change without a glide sent 10,043 in its one frame)
struct GrowBar
{
    static constexpr size_t sent = 7500;
};
// THE PASSES of a frame's draws, one after the other: a pass is drawn when every layer of the one before it is, its own layers in
// their order (a pass costs a draw a layer, so one stands only where something in it lies on another's)
enum DrawPass : int
{
    kPassUnder = 0, // a mark in the world that lies on a panel (Frame::MeetsPanel), with no pop-up standing
    kPassHud,       // the HUD
    // ONE PANEL OVER ANOTHER (the maintainer, 21 Dec 2026, OW 2578: "we'd simply need to deal with a potential case of multiple
    // transparencies due to a panel drawing over another panel of ours"): who speaks (ElementDef::overDrawers) where it lies on a
    // panel, and the target's block where it lies on the crosshair's rows (Slot::atop; OW 2634). Before its layers the wash-out
    // pass is drawn once more, of its bodies alone and over the same copy of the scene: that writes the scene anew under them, so
    // the panel stands on the scene and never on what the panels under it drew - one panel's dark, one panel's words. While it fades (no guard, ElementOut::Guarded), and on a device that gives no copy, it lies
    // over them as it is
    kPassAtop,
    kPassTop, // a pop-up (ElementOut::top), over all of it; what lies in its clear room is not drawn (h2_winplace.cpp CoverOf)
    kPasses
};
struct Draw
{
    int layer = 0, element = -1; // element -1: the live slots of every element
    size_t first = 0, count = 0; // in the layer's kept buffer (the elements' kept lists in order), or its live buffer
    int tex = 0; // 0 the atlas; else the host's picture by id: the element's host list (never merged; premultiplied)
    // the wash-out pass (h2_wash.h Wash): first in the plan, Frame::WashList()'s vertices, drawn by the method Look::wash
    // names (the game's h2_blocks.h, the bench's flight\raster.cpp); and a part of them again before kPassAtop.
    bool wash = false;
    // the back end scales the draw's alpha by it, so a light that changes sends nothing again: the data-unknown stand-in's
    // (h2_standin.h), the new warnings' beat (ElementOut::beat), a panel coming or going; and in every draw but the wash-out pass
    // the frame's own (Given::opacity, Frame::Opacity). A host's picture is premultiplied: its colour by it too
    float light = 1;
    int coat = 0; // the light map's coat it reads (a LightLayer's draw: h2_light.h)
    int pass = kPassHud; // (the plan is in the passes' order; a `wash` draw: before that pass's layers, the frame's own in kPassUnder)
};
struct Patterns; // (h2_pattern.h)
struct BarLooks; // (h2_barlook.h)
struct HouseSet; // (h2_house.h)
struct MiddleLook; // (h2_middle.h)
struct TravelLook; // (h2_travel.h)
struct LbLook;     // (h2_lb.h)
struct EdgesLook;  // (h2_edges.h)
struct ArchFinLook; // (h2_arch12.h)
struct SenseLook;  // (h2_sense.h)
struct SphereLook; // (h2_sphere.h)
struct WinLook;    // (h2_winlook.h)
class ModelPics;   // (h2_modelpics.h)
struct WireShot;   // (h2_wire.h)
struct ShipPics;   // (h2_shipcell.h)
struct DamageLook; // (h2_damage.h)
struct FrameIn
{
    const FontSource* fonts = nullptr;
    // the base look (BaseLook, or the host's tuning of it): the frame draws it dressed by the given's house and situation
    // (h2_house.h LookFor)
    const Look* look = nullptr;
    // the arch's geometry for a screen: the host's solve of the approved arch (the game and the unit tests:
    // reticleview::Solve; the bench: its library's, through the arch's Build); null: the arch fails alone
    bool (*archSolve)(float W, float H, reticleview::Geometry& out) = nullptr;
    // the houses the host read (h2_house.h HouseAdd: one file a house; the bench's tools\bench\houses\, the game's
    // EXE\FLvibed\houses\); null: none, a house asked draws the base and says so
    const HouseSet* houses = nullptr;
    // the house's arch dress (its cells' outlines: arch_dress.h; the host reads the file the house's row names,
    // HouseRow::dress); null: HUD 2's own cells
    const archdress::Dress* dress = nullptr;
    std::vector<std::string> fail;            // rows to fail on purpose (`flbench core --fail`)
    // the install's pictures by id: the host's one list (h2_pictures.h PictureList::All, its slots saying whose id is whose);
    // an id not given draws its word, its drawn shape or a hole, said
    const std::vector<std::pair<int, Picture>>* pictures = nullptr;
    // what takes ms and the frame can do a moment without (the edge arrows' rails, h2_edge.h KeptRail) handed to the host's
    // worker: run there once, its result taken by a later frame; false: not run. Null (the bench; a frame the worker itself
    // makes; a worker that does not answer): made in the frame
    bool (*later)(std::function<void()> job) = nullptr;
    // the same for the items' tiles (h2_itemlook.h), set whatever the worker's state: one not made is a place left empty,
    // never made on the game's thread. Null (the bench; a frame the worker itself makes): made in the frame
    bool (*laterItems)(std::function<void()> job) = nullptr;
    // the letters past the Western ones a text asks for (h2_paint.h Atlas::RunOf), of a worker of their own; `holdLetters`: a frame made
    // off the game's thread waits for them a little (true: done). Null (the bench): made in the frame
    bool (*laterLetters)(std::function<void()> job) = nullptr;
    bool (*holdLetters)(const std::atomic<bool>& done) = nullptr;
    bool area = false;                        // count the area (a pass over every drawn triangle)
    // the pad's focus as the host keeps it (h2_input.h Route): the focused box draws its mark (the list's SELECTED: a hollow
    // triangle and a thin line under the row); null or empty: none (no pad command yet)
    const Focus* focus = nullptr;
    // the data-unknown stand-in's numbers (h2_standin.h; null or style off: none)
    const StandIn* dataUnknown = nullptr;
    // the meters' patterns from the ship's equipment (h2_pattern.h; null: none). The arch's shield and hull bands draw theirs (the patterns plan's slice
    // 2, at rest: h2_arch.cpp BandPattern), its throttle meter the engine's by the engine's state (slice 3: EnginePattern);
    // a meter whose chain broke draws plain, as with none
    const Patterns* patterns = nullptr;
    // ... and every other ship's, by its hull's and its shield generator's archetypes (h2_barlook.h: the target's, the list's rows',
    // the protected ship's bars); null: none, those bars plain
    const BarLooks* barLooks = nullptr;
    // a meter's pattern values in place of the frame's own (archdress::Motif; [0] the shield, [1] the hull, [2] the throttle:
    // the bench's --motif tries; null: the bands' h2_pattern.h BandMotif, the throttle's BaseMotif)
    const archdress::Motif* patternMotif[3] = {};
    // the key chips in their buttons' own shapes (h2_buttons.h; the game and flbench core: always; false: plain chips)
    bool buttons = false;
    // ... and in their maker's colours (h2_buttons.h ButtonRgb); false: the player turned them off (the setting glyph_look)
    bool faceColours = true;
    // where every element stands (h2_elements.h Layout: modules\hud\data\looks\layout.tsv; the game's h2_game.cpp Looks, the
    // bench's --layout); null: no frame (Build refuses: there is no second copy of the places in code)
    const Layout* layout = nullptr;
    // THE PARTS' LOOKS, each a file of modules\hud\data\looks (the game: h2_game.cpp Looks; the
    // bench: a switch a file); null: the part is not shown. The middle of the screen (h2_middle.h: the cursor, the crosshair
    // block, the lead marks)
    const MiddleLook* middle = nullptr;
    // target and travel (h2_travel.h: the target's stack, the edge arrow, the navigation line, the small arrows, the hit flash)
    const TravelLook* travel = nullptr;
    // the pad's LB layer (h2_lb.h: the modifier's chords, ENEMIES NEARBY, the target picker, the autopilot goal panel)
    const LbLook* lb = nullptr;
    // the top left and the edges (h2_edges.h: the Neural Net panel, the warnings, the notices, the prompts, the
    // own ship's tag, the tooltip, who is talking)
    const EdgesLook* edges = nullptr;
    // the docked pages, the menus and the pop-ups (h2_winlook.h: the sizes, the panes' widths, the dimmed scene behind them)
    const WinLook* windows = nullptr;
    // the arch's finish (h2_arch12.h: the row's state slot, cruise seconds and DISRUPTED, the meter by the engine's state, the
    // end flash, the energy band option); null: the arch without it. With a look, the arch is solved by archSolveAt: at a size
    // `fit` (over 1: the arch making room for the row's words, contenders.md 1.3 step 3) and with the third band (R1); null: the arch's
    // own solve, the room not made and R1's band not drawn, said
    const ArchFinLook* archFin = nullptr;
    bool (*archSolveAt)(float W, float H, float fit, bool band, reticleview::Geometry& out) = nullptr;
    // the whole-HUD look (h2_hudlook.h: the frame's colour of the moment as the maintainer decided it on 9 Dec, the words'
    // glow); null: the house's colours alone
    const HudLook* hud = nullptr;
    // the player ship's cruise colour (0xRRGGBB, h2_hudlook.h CruiseToneOf from its engine's cruise effect; the host's, read
    // off the game thread); 0: from `patterns` when handed in, else the house's travel colour
    uint32_t cruiseTone = 0;
    // the "entered sensor range" cue's look (h2_sense.h: the bare list row and the bracket, decided 9 Dec); null: no cue
    const SenseLook* sense = nullptr;
    // the threat sphere's look (h2_sphere.h); null: no sphere (and none without `edges`, whose beat its warnings take)
    const SphereLook* sphere = nullptr;
    // the game's HUD frame number while the world pass's return draws the sphere's hoops (h2_sphere.cpp SphereWorld; 0: it
    // never does - no hook, the bench -: the frame solves and draws all of it), and whether it drew them in this frame: the frame then draws them at no light
    uint32_t frameNo = 0;
    bool hoopsInWorld = false;
    // the threats' own models as pictures (h2_modelpics.h: the host's one store, whose worker bakes what is asked of it; only in a
    // frame built by the store's own thread); null: none
    ModelPics* models = nullptr;
    // the target card's wire view (h2_wire.h): whether it is shown, and the last one the host made - as ElementOut::wire asks,
    // for a later frame (null: none yet; the card keeps its room)
    bool wires = false;
    const WireShot* wire = nullptr;
    // the live ships' pictures where the host had them after the last frame (h2_shipcell.h ShipPics; the game's part ships):
    // an element that shows one draws it from there, else what it drew without; null: none (the bench; a frame the worker makes)
    const ShipPics* ships = nullptr;
    // how a part that takes damage looks (h2_damage.h: the weapons' rows, the pad's droppers); null: no movement, no lines
    const DamageLook* damage = nullptr;
};
// one of the install's pictures the host handed in (FrameIn::pictures), by its id; null: none of it
inline const Picture* PictureOf(const FrameIn& in, int id)
{
    if (in.pictures && id > 0)
        for (const auto& p : *in.pictures)
            if (p.first == id && p.second.n > 0)
                return &p.second;
    return nullptr;
}
// what an element says of itself once (ElementOut::drew), however often it is painted: a button's picture not there
inline void SayOnce(std::vector<std::string>& drew, const std::string& said)
{
    if (drew.size() < 16 && std::find(drew.begin(), drew.end(), said) == drew.end())
        drew.push_back(said);
}
// a button's picture by the path its model names (h2_pictures.h kPicIcon, Picture::of = IconKey) and its id; null: none given
inline const Picture* IconPicture(const FrameIn& in, const std::string& path, int& id)
{
    id = 0;
    if (!in.pictures || path.empty())
        return nullptr;
    const uint32_t key = IconKey(path);
    for (const auto& p : *in.pictures)
        if (p.first >= kPicIcon.first && p.first <= kPicIcon.last && p.second.of == key && p.second.n > 0)
            return id = p.first, &p.second;
    return nullptr;
}
inline const Picture* IconPicture(const FrameIn& in, const Fact<std::string>& path, int& id) { return IconPicture(in, path.Has() ? path.v : std::string(), id); }
// a contact's icon and its id: its own outline from above, else its kind's mark (h2_pictures.h kPicShape); null: neither given
inline const Picture* IconOf(const FrameIn& in, const Contact& c, int& id)
{
    if (in.pictures && c.arch.Has() && c.arch.v)
        for (const auto& p : *in.pictures)
            if (p.first >= kPicShape.first + kShapeMarks && p.first <= kPicShape.last && p.second.of == c.arch.v && p.second.n > 0)
                return id = p.first, &p.second;
    id = c.kind.Has() && c.kind.v >= 0 && c.kind.v < kThingKinds ? PicId(kPicShape, c.kind.v) : 0;
    return PictureOf(in, id);
}
// a share as its word ("64%"), 0..100
inline std::wstring Pct(float v) { return std::to_wstring(static_cast<int>(std::max(0.0f, std::min(1.0f, v)) * 100 + 0.5f)) + L"%"; }
// The context a kind paints in (h2_panels_*.cpp, h2_arch.cpp)
struct Ctx
{
    const Model& m;
    ElementOut& e;
    Painter& p;
    bool chrome;      // its kept block is being made (else: only its live slots and ranges)
    float u, b, W, H; // the panels' unit, the mock-up's (H / 1080), the screen
    const FrameIn& in;
    Cost& cost;
    LightMap& light;      // the frame's light map: a kind's own sheets opened and written here every frame (h2_light.h; kLightArc + n)
    uint64_t lookKey = 0; // the look's (house, situation) hash: in every live word's key
    int block = 1;        // the block whose unknowns and gaps these are: 0 the words block, 1 the kept block
    Painter* w = nullptr; // its words block's painter while that block is being made (KindFns::words), else null
    // its words block's place in its paint order, called there whether or not the block is made this frame (with the
    // chrome: ElementOut::wordsAt, each layer's kept list as long as it is now), and the context it is painted in (with
    // `w`): its unknowns and gaps the words block's
    Ctx Words() const
    {
        for (int L = 0; L < kLayers && chrome; ++L)
            e.wordsAt[L] = e.kept.v[L].size();
        Ctx c{m, e, w ? *w : p, true, u, b, W, H, in, cost, light, lookKey, 0, nullptr};
        c.wordKey = wordKey;
        std::copy(std::begin(hidden), std::end(hidden), std::begin(c.hidden));
        return c;
    }
    // the look's hash without the situation's colours (the frame family, the rim's, Look::sit): a live word's key when its
    // painter asked for none of them (Slot::sit)
    uint64_t wordKey = 0;
    // what covers this element wholly, x0 y0 x1 y1 (none: all 0): a pop-up's panel over a page (h2_winplace.cpp CoverOf). A kept
    // sub-block wholly inside it is not drawn (h2_kinds.h Kept): it would not be seen, and a page's rows behind a pop-up at 4K
    // are thousands of vertices
    float hidden[4] = {0, 0, 0, 0};
    // a panel the kind places itself (its element's box is the whole screen): in the outline of where that panel stands
    void PlacedPanel(float x0, float y0, float x1, float y1);
    // a live word: drawn into its slot when its text or place changed since the slot was made
    void Live(float x, float y, const std::wstring& s, float px, const char* anchor, float tier = 1, int tone = 0);
    // a slot for vertices the kind writes itself (a partial cell): its lists, cleared; `key` unchanged: null (keep it);
    // `light`: Slot::light this frame, never in the key; the element's placed box is asked beside it (no maker need name it)
    Lists* Own(uint64_t key, float light = 1);
    // ... painted round 0, 0 and standing at `pose` (Slot::pose), never in the key; slots of one element whose order changes
    // change places with what they hold
    Lists* Own(uint64_t key, float light, const Pose& pose);
    // an unknown fact: named in the report, not drawn (Row::reads)
    void Unknown(const char* fact);
    // the same, and where its part would stand (with the chrome: the data-unknown stand-in's input, h2_standin.h)
    void UnknownAt(const char* fact, const UnknownPart& part);
};

class Frame
{
  public:
    // one frame: place, make what changed, plan; false (and why) when the given is refused (nothing drawn)
    bool Build(const Model& m, const FrameIn& in, std::string& why);
    // the frame stands as Build would make it but for what the facts changed: its size, layout, house, situation and ship's
    // looks are the ones last built. False: Build makes (nearly) every block again, tens of ms - the game's host has its
    // worker do that (h2_game.cpp Making)
    bool MadeFor(const Model& m, const FrameIn& in) const;
    // a press at (x, y): the action of the topmost hit box under it; false: none, or another program's window takes it there
    bool Press(float x, float y, Action& out);
    // a window over the HUD takes the press at (x, y) (px; h2_model.h TakenAt, the windows of the last Build); a box, where no
    // point is known (the pad): its middle
    bool TakenAt(float x, float y) const { return !over_.empty() && h2::TakenAt(over_, x / W_, y / H_); } // (any: Build has its screen)
    bool Taken(const HitBox& h) const { return TakenAt((h.x0 + h.x1) / 2, (h.y0 + h.y1) / 2); }
    std::vector<ElementOut> els;
    std::vector<Draw> plan;
    Cost cost;
    Atlas atlas;
    const ModelPics* models = nullptr; // FrameIn::models of the last Build: the texture of the layer kLModel (its Sheet)
    float U() const { return u_; }
    const SceneType& Type() const { return scene_; } // (what its painters draw in: SceneType)
    float Opacity() const { return opacity_; } // the factor every draw of this frame's plan has in its light (Given::opacity)
    const ElementOut* Find(const char* id) const;
    std::string Report() const;
    std::string PicsOut() const; // the pictures the atlas has no room for, by id; "" none
    // what this frame made, the parts of `cost.sent`: "<id>" a kept block, "<id>.words" a words block, "<id>~<vertices>" its
    // live slots; "-" nothing (`hud2 core trace`, flbench core --cost)
    std::string Made() const;
    // the layer's buffers as a back end would hold them (the bench's rasteriser): each shown element's pieces in its paint
    // order (ElementPieces), then the stand-ins', then the beats; the live slots
    void Buffers(int layer, std::vector<Piece>& kept, std::vector<Piece>& live) const;
    void AtOnce() { fadeT_ = -1e300; } // the next frame as the first: every element as it stands (Grow, Fade)
    // the next frame's windows come, though the frame stands at once (the game: a frame that takes another's place) - but those that stood in that
    // one (`stood`, its Pages): the HUD's size, the screen or the house changed under them, no page did
    void Arrive(std::vector<std::string> stood = {}) { arrives_ = true, stood_ = std::move(stood); }
    // ... and those of a frame that was not built for a second (a room's scene played): its page comes, it does not stand there at once. `stood`:
    // its windows were drawn in the host's frame before this one, so the game itself stood still for that second (a stall, the player at
    // another program) and the page never went: it stands on
    void Rested(double t, bool stood)
    {
        if (!stood && !arrives_ && fadeT_ > -1e299 && t - fadeT_ >= 1)
            Arrive();
    }
    const std::vector<std::string>& Pages() const { return pages_; }
    bool WindowsLeft() const;          // a window stands or is on its way out as built last (the host builds on until none is)
    const LightMap& LightOf() const { return light_; } // the light the LightLayers are drawn through (h2_light.h)
    // before this frame's first Build: the textures' texels another made for the same screen, layout and house (MadeFor), its
    // atlas and its light map, so a card that holds them is sent only what differs
    void TakeAhead(Frame& other) { std::swap(atlas, other.atlas), std::swap(light_, other.light_); }

    const Look& LookNow() const { return look_; } // the look this frame drew (its house and situation)
    const SceneType& SceneNow() const { return scene_; } // the scene's type it drew in (a painter of its own: Painter::SetScene)
    const HudNow& HudNowOf() const { return hudNow_; } // the whole-HUD look's colours of the moment (FrameIn::hud)
    void ResetHudClock() { hudClock_ = HudClock(), hudNow_ = HudNow(), lifeClock_ = LifeCarry(), newcomers_ = Newcomers(), hectic_ = Hectic(), lows_ = LowBars(), fadeT_ = -1e300; } // TEST ONLY: nothing remembered
    const Hectic& HecticOf() const { return hectic_; }
    // the wash-out pass's vertices (empty: none): the kept blocks' part, then the live slots' (h2_frame.cpp WashPass)
    const std::vector<V>& WashList() const { return wash_; }

    // the room every two outlines keep (px, Between) and 1 base px past it, x s: what an element that slid off another stands
    // clear of it by (Place; the box gate's arch rule)
    float OutlineRoom() const { return Between() + H_ / kOneBaseH; }

    Frame() = default;
    Frame(const Frame&) = delete; // (its elements point at its own rows)
    Frame& operator=(const Frame&) = delete;

  private:
    float u_ = 0, uN_ = 0, W_ = 0, H_ = 0; // (the unit of the text, Normal's: h2_elements.h LiftU)
    TopPanels heads_; // (the page's, while someone speaks: Place)
    float uK_ = 0;    // (the unit of what keeps its size, ElementDef::sized: h2_elements.h KeptU)
    FlightText text_; // (the flight table's sizes this frame, said in the report; docked: none)
    SceneType scene_; // (the scene's type every painter of this frame draws in: Painter::SetScene; h2_paint.h SceneType)
    // two outlines' room (px): in flight the gap system's `between` at the text in force (h2_elements.h Gaps), else kExtentGap
    float Between() const { return text_.em > 0 ? GapsAt(u_, text_.leastK, text_.s).between : kExtentGap * uN_; }
    Look look_, waveLook_;      // the look; an element's while a change of the situation's colours reaches it (h2_life.h LifeEnds)
    uint64_t setup_ = 0;        // what it was last built for (MadeFor)
    uint64_t lookKey_ = 0;
    uint64_t lookShipKey_ = 0;  // the ship's own looks: beside the look in the keys of the kinds that draw them (KindFns::ship)
    uint64_t lookWordsKey_ = 0; // the look's hash without the situation's colours (Ctx::wordKey)
    uint64_t overLook_ = 0;     // the look (lookKey_) whose own glyphs did not fit the atlas as it was last emptied (Cost::atlasOver)
    uint64_t overPics_ = 0;     // ... and the windows' pictures, hashed, that did not all (Atlas::NoRoom)
    void ClearAtlas() { atlas.Clear(), overLook_ = overPics_ = 0; }
    HudClock hudClock_;         // the whole-HUD look's hits' clock (h2_hudlook.h; FrameIn::hud)
    HudNow hudNow_;
    LifeCarry lifeClock_;       // the light's life: what came when (h2_life.h), and this frame's moment
    LifeNow lifeNow_;
    LowBars lows_;
    Newcomers newcomers_;
    Hectic hectic_;
    float beatLight_ = 1;       // the warnings' one beat this frame (h2_gauge.h BeatLight): ElementOut::beat's draw light
    LightMap light_;
    // A CHANGE OF PAGES, one rule for every window (the maintainer, 21 Dec 2026: "lacks, well, a transition animation"): one that stands before
    // and after stands on, wherever it is in the list; a page whose window another takes goes on fading in a free window's row, and the one
    // that comes waits for it. Its presses are the new page's from its first frame (its boxes are laid as it stands)
    void Turn(const Model& m);
    std::vector<std::string> pages_; // the windows of the last Build: Window::id and shows
    float scrim_ = 0;                // the darkened scene's one light: a change of pages leaves it as it is
    bool arrives_ = false;           // (Arrive)
    std::vector<std::string> stood_; // (... its `stood`)
    void Fade(const Model& m); // each panel's light as it comes, goes, falls asleep and wakes (ElementOut::light)
    void Under(const Model& m, double dt, bool still); // ... and what the flight HUD's coming and another program's window leave of it
    std::vector<OverWindow> over_; // (Given::over of the last Build: TakenAt)
    float opacity_ = 1;            // (Opacity)
    double fadeT_ = -1e300;    // its last frame's clock (none yet: every panel stands as it is)
    void Slides(double dt); // each drawer on its way out and back, `dt` s on (h2_grow.cpp)
    void Grow(const Model& m, double dt); // each panel on its way to another size or place, `dt` s on (h2_grow.cpp)
    void GrowBack();                      // ... and what it painted back in its lists, before they are painted again
    LifeBox LifeOf(const ElementOut& e) const;
    void Life(); // each shown element's light of the moment into its sheet (h2_life.h; Row::sheet)
    std::string lookSaid_;
    std::string lookHouse_; // the given's house lookSaid_ was made for (a house with no row draws the base: no new key, said again)
    std::vector<Row> rows_; // the element rows as the layout handed in places them (FrameIn::layout, h2_elements.h Layout)
    // Place's which-rows-read-a-known-fact, one a row (sized by the row count, kept between frames: no allocation a frame)
    std::vector<const Row*> asked_;
    std::unique_ptr<bool[]> known_;
    size_t knownN_ = 0;
    uint64_t layout_ = 0; // the stamp of the layout rows_ were placed by (Layout::stamp)
    uint32_t seq_ = 0;
    std::string lastGiven_;
    std::vector<V> wash_, washNew_, washLive_, washCover_;
    std::vector<uint64_t> washId_, washIdNew_, washIdLive_;  // whose each part is (WashPass), ascending
    std::vector<size_t> washSeg_, washSegNew_, washSegLive_; // wash_'s parts in order (their sizes): the kept parts, then the live
    void WashPass();
    void AskKnown(const Model& m); // which rows read a known fact (known_), asked once a frame
    // A frame places its elements in two passes (h2_frame.cpp). The PANELS take room from one another, so they may be placed
    // again (Announce: Rewind, then Place), any number of times. The MARKS (Home::Screen) take none: they keep clear
    // of the panels and may move on by the clock (the edge arrow's glide), so they are placed once, when the panels stand
    enum class Pass
    {
        Panels,
        Marks,
    };
    void Place(const Model& m, const FrameIn& in, Painter& text, Pass pass); // (`text`: a measure at the text's unit)
    int cascade_ = 0; // the stand-ins started this frame, in the order of placing
    // a new objective whose bare line does not stand: placed again, the Neural Net panel announcing it (h2_frame.cpp)
    void Announce(const Model& m, const FrameIn& in, Painter& measure);
    bool announce_ = false; // (this frame's: every placing after it keeps it)
    // the frame's start back (start_), before it is placed again
    void Rewind();
    // each element's state at the frame's start that Place changes (its stand-in's edge, its blocks' keys): a pass of
    // Announce, or Place's own once a kept size is in a panel's way, places from it again (Build keeps it before the first Place)
    struct StartState
    {
        bool wanted = false, live = false;
        double t0 = 0, last = 0;
        float delay = 0;
        uint64_t standKey = 0, keyKept = 0, keyLive = 0, keyWords = 0;
    };
    std::vector<StartState> start_;
    void Plan(const FrameIn& in);
    bool MeetsPanel(const ElementOut& mark) const; // (its marks apart, Slot::apart, aside)
    void Passes(); // each element's pass this frame and its slots' (ElementOut::pass, Slot::pass): Plan's
    void Stand(const Model& m, const FrameIn& in);
    // the stand-in's life for an element at its place in the order (h2_standin.h): started on its show edge
    void StandEdge(ElementOut& e, bool wants, const Model& m, const FrameIn& in);
    bool StandRunning(const ElementOut& e, const Model& m, const FrameIn& in) const;
};
// the bench adapter's performer: "target this" sets the model's target from the contact with that id; an id no longer in
// the model is refused as stale
Outcome Perform(Model& m, const Action& a);
// whether a fact's path (the model's fields, "a.b[3].c") stands under one of a row's `reads` (prefixes, comma-separated;
// "[]" any index): one of them a whole prefix of it; `below`: or the path a prefix of one, ending on a field's edge (a fact
// below the path can stand under it: the known-facts walk goes into that part of the model only then)
bool ReadsReach(const char* reads, const char* path, bool below);
// WHAT A WINDOW OVER THE HUD (Given::over) LEAVES OF A PART: its light on its way from `now`, `dt` s on - dimmed where one meets the box (px), none
// wholly under a solid one, whole when free; `still`: there at once. The one rule: every element's (Frame::Under) and a mark's at a point (h2_travel.cpp)
float LightUnder(const Given& g, float x0, float y0, float x1, float y1, float now, double dt, bool still);
} // namespace h2
