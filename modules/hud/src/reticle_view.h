// The holographic reticle's arch (GitHub 86) as a pure builder, at round 19m without the strikes (tag proto-arch-19m, the
// approved look: lane halo's proto86.cpp default path, docs\design\hud2.md "Shield break" / "Hit flashes"; the maintainer
// on 19n, 28 Nov: "Remove them [the strikes] from shields down"), with round 19p's battery supercharge (tag proto-arch-19p,
// whose proto86.cpp is lane halo's tip 74ff0872's; the maintainer approved 19p as built, 28 Nov): the frame's facts (reticle_model.h),
// the flown ship's looks (core\game\screens\reticle_look.h), the screen and the arch's size, the text measures and the
// settings' copies and the host's clock in; a draw list out (triangles in holo_kit.h's lists, texts for HUD 2's kit) with
// the arch's outline for the layout.
// It reads no game, no device, no file and no clock, so the game, the design bench and the unit tests
// (tests\unit\reticle_view_test.cpp) build the same list; `tools\test\module_lint.py` holds it to that (BENCH_CORE).
// What it draws: dark glass with a rim that runs onto the screen's bottom edge; the ship circle at the crown (its shield
// ring; the ship's own outline is the caller's, at Geometry::hubX / hubY: hud2kit::ShipIcon draws from a bake the bench has
// not got); the shield band outside and the hull band inside, each with its own cells (the last one skewed onto the bottom
// edge, the first hugging the ship circle), 1.5 x thick with the crown raised by the crown solve; the inner meter (the
// throttle's cells, the afterburner's or the cruise charge's on top); the quarter ticks; one curved plate over the crown
// (SHIELD 23% | 61% HULL, SHIELDS DOWN when failed); the speed row on four fixed places with its unit, the throttle number
// and the state word (at 800 px high and under the row moved right by the solve); the flash language on the rim (a hit's
// alarm stroke and its bloom by the hit's share, a restore's ice, the failed shield's 3 Hz beat and its recharge's blue);
// the shield's break (the radial arc that flies off the rim, the white-hot catch, the row's cells bursting away in arcs
// concentric with the arch, all flashing blue / red at 6 Hz and fading together over 1 s); and a shield battery's
// supercharge of the whole shield meter (round 19p, tag proto-arch-19p; ChargeAt below).
// Not here (holes, named): the effects' pattern pictures in the game (a texture kind the kit has not got: the burst cells
// are drawn as plain light in the effect's tone; the bench draws the shield's with Settings::pictures, List::pictures;
// the hull's embers not at all), the ship's outline in the circle, the destroyed generator's fate (GONE), the
// weapon energy's look, the round-20 experiments.
// Coordinates are the kit's: the screen's edges at 0 and W, 0 and H. Nothing of the arch lies under the screen's bottom edge
// H but the break's arc, which the screen cuts.
#pragma once
#include "common.h"
#include "arch_dress.h"
#include "game/screens/reticle_look.h"
#include "holo_fx.h"
#include "holo_kit.h"
#include "game/screens/reticle_model.h"
#include "ui/hud2_kit.h"

#include <string>
#include <vector>

namespace reticleview
{
// (inline: a constant handed to std::max by reference is not kept in the DLL while nothing calls the builder)
inline constexpr int kCellsShield = 10, kCellsHull = 10, kCellsLeast = 3, kCellsMost = 16;
inline constexpr float kEdgeLeast = 0.25f;
inline constexpr int kPer = 5;  // stations to a cell
inline constexpr int kRun = 49; // the weapon energy band's stations a side (one unbroken run)
inline constexpr float kFitLeast = 0.70f; // the least the arch shrinks to between HUD 2's bottom panels
inline constexpr float kFitMost = 1.6f;   // the most it grows to make room for the row's words (h2_arch12.h, the ladder's step 3)

// The kit's text measures at this screen's text size (hud2kit::TextWidth / TextInk with no outline; the bench and the game
// pass the kit's, the unit test its own). The crown solve and the row read them; null: the solve's defaults (a digit's ink
// 0.66 of its size, the widest digit 0.469) and no row move (fails closed, as the prototype with no text size).
struct Metrics
{
    float (*width)(const std::wstring& s, float size, float track) = nullptr;
    bool (*ink)(const std::wstring& s, float size, float& top, float& bottom) = nullptr; // relative to the text's middle line
    std::wstring unit = L"m/s";                                                           // the game's speed unit (its text 1760)
};
// The screen and the arch's size: `fit` 1 its full size, less where the bottom panels leave less room (FitPanels).
struct Size
{
    float W = 0, H = 0;
    float fit = 1;
    const Metrics* text = nullptr;
};
// Copies of the settings the builder reads.
struct Settings
{
    int numbers = 0;         // hud_numbers: 0 when low or just hit, 1 always, 2 never (the plate's values: 0 dims a quiet one)
    bool energyBand = false; // the weapon energy as a third band on the arch
    int motion = 0;          // skin_motion: 0 full, 1 fades only, 2 none
    bool pictures = false;   // the effects' pattern pictures in List::pictures (the bench's; the game leaves it off: no texture kind yet)
    // the arch's dress (arch_dress.h: a personality's cells, the equipment's motifs, the hold under fire), the host's,
    // alive while Build runs; null: today's arch, its code path unchanged
    const archdress::Dress* dress = nullptr;
};
// The host's clock (seconds; any origin, rising).
struct Clock
{
    double now = 0;
};

// One meter's solved band, its stations on both halves (0 the left, 1 the right).
struct Band
{
    int cells = 0, want = 0;
    float off = 0, width = 0;     // its middle off the path, and its width (pixels)
    holo::EdgeBand edge;
    float cellPx = 0;             // one cell's drawn length on its middle line
    float xIn = 0, xOut = 0;      // where its inner and outer edges meet the bottom edge, right half
    std::vector<holo::Station> st[2];
    bool Solved() const { return cells >= 1 && width > 1; } // (it has cells to draw or to measure by)
};
// The crown solve's result and the row's move (holofx::SolveCrown, Crown18 / Move18).
struct Crown
{
    bool ok = false;
    float T = 1, add = 0, sz = 0;    // the cells' thickness, the crown's raise (px), the speed's size (px)
    int tries = 0;
    float gapHub = 0, gapMeter = 0, spare = 0;
    float szOld = 0;                 // round 16's speed size (the floor)
    float base = 0, cap = 0.66f, slotK = 0.469f, labPx = 0, labCap = 0, wordW = 0; // the row's measures used
    float rowShift = 0;              // the row moved right (px, whole); 0 none
    float need = 0, roomR = 0, clrD = 999, clrU = 999, clrW = 999; // the move's test at the result
    bool moveAsked = false, moveOk = false;
};
// The arch's geometry at one size: a function of Size, the energy band and the move held before, kept in the State.
struct Geometry
{
    bool ok = false;
    std::string why;
    float W = 0, H = 0, fit = 0;
    bool energyBand = false;
    float cx = 0, cy = 0, R = 0;  // the path: an arc of the circle round (cx, cy), the middle of the gap between the bands
    float thEdge = 0, len = 0;    // the angle from the crown at which the path meets the screen's bottom, its length there
    float edgeY = 0;              // the row every band ends on: the last pixel row's lower edge, H - 0.5
    float gap = 0, pad = 0, rimW = 0;
    float out = 0, inn = 0;       // the outermost band's outer edge and the hull band's inner edge, off the path
    Band shield, hull, energy;
    std::vector<holo::Station> run[2];
    bool fewer = false;
    float rimX = 0;               // where the glass's rim meets the bottom edge, right half
    float meterLow = 0;           // the inner meter's lower edge under the crown at rest
    float crownY = 0;             // the glass's top at the crown (its outer edge)
    float halfAtEdge = 0;
    float rOuter = 0;             // the glass's outer circle (round cx, cy): the outline the layout keeps off
    // the ship circle (0.0315 H) and its keep
    float hubX = 0, hubY = 0, hubR = 0, keep = 0;
    // the inner meter: its cells a side, its width, its middle off the path and its stations
    int meterN = 0;
    float meterW = 0, meterOff = 0, meterA0 = 0, meterA1 = 0, meterPx = 0;
    std::vector<holo::Station> meter[2];
    float meterEndX = 0, meterEndY = 0; // its outer end's inner-edge point (x from the middle)
    Crown crown;
};
// Solves the arch at `size` (`movePrefer`: the row's move held at this screen, 0 none): false (and `why`) when a band does
// not come down to the bottom edge or fits no cell count.
bool Solve(const Size& size, bool energyBand, Geometry& g, float movePrefer = 0);
// A rim line `w` px wide as drawn: never under 1.5 px (the one floor of the old arch's rim and HUD 2's: its look's rim_px).
// The solve's own (Geometry::rimW, the old arch's and a hit's stroke on HUD 2's): RimLine(kRimW x H).
float RimLine(float w);
float RimLineSolved(float H);
// The arch's size between HUD 2's bottom panels (each x0 y0 x1 y1): the largest at which its outline - its circle over the
// bottom row and that row between its ends - keeps 0.012 H from each panel's rectangle (`rects`: nPanel x 4 floats, at most
// two read), never under kFitLeast (14 halvings); no panel: 1.
float FitPanels(float W, float H, const float* rects, int nPanel, bool energyBand);
// The older rule (the room each side of the screen's middle; 0 unknown: full size), kept for the callers that know only it.
float FitBetweenPanels(float W, float H, float freeHalf, bool energyBand);

// A text for HUD 2's kit (hud2kit::Text: `size` the em, vertically centred on y), or along a circle (arc: hud2kit::TextArc
// round (x, y), radius r, at `angle` radians from the top).
struct Text
{
    std::wstring s;
    float x = 0, y = 0, size = 0;
    uint32_t argb = 0;
    hud2kit::Align align = hud2kit::Left;
    float track = 0;
    bool plate = false;           // on a dark plate of the HUD's glass (the drawing pass measures it)
    float r = 0, angle = 0;       // r > 0: along the circle
    const char* tag = "";
};
// The draw list: `dark` drawn first with ordinary blending, `light` after it added to the picture (holo::Sink), `over`
// after both with ordinary blending (the plate's glass, the ship circle's ring, the break's hot arch), then the texts.
struct List
{
    std::vector<holo::Vtx> dark, light, over;
    std::vector<Text> texts;
    unsigned tris = 0;
    // Where each part's drawing begins in the three lists (the kit's Mark for HUD 2's own lists): its name ("glass", "bands",
    // "meter", "bursts", "surge", "fall", "rim", "hot", "charge", "hub", "plate") and the lists' sizes then; a part runs to the
    // next mark, and one marked again (each half's bands and meter) is all its runs. Drawing ignores them; the design bench's timelines tell the arch's parts by them (tools\bench\timeline.cpp).
    struct Cut
    {
        const char* part = "";
        size_t dark = 0, light = 0, over = 0;
    };
    std::vector<Cut> cuts;
    // (Settings::pictures, with a look) the effects' pattern pictures, a tile of the look each (reticlelook::Look::tiles):
    // triangles whose u, v run over the tile (1 = one tile; it repeats), its pixels a mask - brightest channel x alpha over
    // the tile's brightest (lane halo's proto86 PatternImage) - times the vertex colour, added after `light`, before `over`.
    // The shield band's still grain in its lit cells (lit up by a hit) and its bursts' cells and thrown pictures; with
    // them, those bursts leave their plain stand-in out of `light`. Empty with pictures off: the other lists as before.
    struct Pictured
    {
        int tile = -1;
        std::vector<holo::Vtx> tris;
        // laid over, not only added: where the picture lights by a (its mask x alpha), a x `clear` of what lies under is
        // taken away first (0: added, as light) - a tone added onto the band's blue body reads as their sum, not as the tone
        float clear = 0;
        // its mask times this, capped at 1 (the still grain's own entry: a soft picture - smoke, a flare - reads as a shape;
        // the bursts keep theirs at 1 in a second entry of the same tile)
        float gain = 1;
        // (a dress's motif) the mask's soft rest left out: (mask - floor) / (1 - floor), before the gain; 0 none
        float floor = 0;
    };
    std::vector<Pictured> pictures;
};

// One live burst on a band (a hit's lost cells, the break's two waves): its age from `at`, strength, length, where the fill
// ended before it, the sweep from the crown out, its seed; `brk` its light the break's shared fade.
struct Burst
{
    double at = -1e9;
    float amp = 0, secs = 0.6f, from = 0, sweep = 0;
    int seed = 0;
    bool brk = false;
    bool Live(double now) const { return amp > 0 && now - at < secs + sweep; }
};
inline constexpr int kBursts = 16;

// What the builder carries from frame to frame (the caller's).
struct State
{
    bool flying = false;
    double last = -1;             // the clock of the last frame (-1: none)
    holo::Appear appear;
    holo::Ghost ghostS, ghostH, ghostP;
    float numS = 0, numH = 0;     // the values' plate light (0 quiet .. 1 shown)
    float prevShield = -1, prevHull = -1;
    bool prevDown = false;
    double hitS = -1e9, hitH = -1e9; // when each value last fell (the clock)
    // the rim under fire (RimHit): the share lost while it is warm, leaking away (kRimLossS); its strength at the last hit,
    // 0 weak .. 1 strong (what the leaked loss still holds keeps a weak hit in a strong hit's fade from ending it sooner)
    float rimLoss = 0, rimK = 0;
    int seed = 0;                 // counts the events (each hit, each break): the recorded chance's seed
    // the flash language (holofx: the outline's light, the hull's heat, the empty band's edge, the failed shield's beat)
    holofx::Outline17 outline;
    holofx::Heat17 hullHeat;
    holofx::DownEdge17 downEdge;
    holofx::Blink19h blink;
    float downA = 1;
    double hullAt = -1e9;
    float flashS = 0, flashH = 0; // the bands' own hit swells, 0..1 (fall over 0.3 s)
    // the break: its frame (the clock); the shield's fall (the arc); the bursts on each band
    double brkAt = -1e9, dropAt = -1e9;
    int marked = 0, finalOwn = 0; // at the last break: the bursts put in the shared fade, of them the final hit's own
    Burst burstS[kBursts], burstH[kBursts];
    // a shield battery's supercharge (19o / 19p): its frame (the clock; while it waits on a down shield, each frame), the
    // meter's values from / to (0..1; from 0 when the shield was down), the front's run (s), its own seed, whether it began
    // on a down shield and how long its clock has waited for the shield up (s); the last rise of 1 % or more in one frame
    // that a use may pair (its clock, the shield down in the frame before it)
    double chargeAt = -1e9;
    float chargeFrom = 0, chargeTo = 0, chargeRun = 0.5f, chargeWait = 0;
    int chargeSeed = 0;
    bool chargeDown = false;
    double riseAt = -1e9;
    bool riseDown = false;
    float wordA = 0;              // the row's state word: its light (in and out over 0.15 s), its last words while it fades
    std::wstring wordLabel, wordValue;
    uint32_t wordRgb = 0;
    float movePrefer = 0;         // the row's move held at this screen
    // The geometry and the move it was solved with (Solve's movePrefer: Build moves movePrefer on after the solve). A record
    // holds only its key (W, H, fit, energyBand) and geoMove (hud2_state_io.h): a geometry read so, geoSet with nothing
    // solved (not ok, no `why`), is solved again with geoMove at the next Build (Owed).
    Geometry geo;
    bool geoSet = false;
    float geoMove = 0;
};
// A geometry read from a record and not solved again yet (Build solves it with its own move before anything else).
inline bool Owed(const State& st) { return st.geoSet && !st.geo.ok && st.geo.why.empty(); }

// What a frame gives back.
struct MotifSaid
{
    char drawn[8] = "", why[12] = "", fail[12] = "";
    float lenPx = 0, heightPx = 0, side = 0, stroke = 0, kept = 0, merged = 0, opening = 0;
    int copies = 0;
};
struct Out
{
    List list;
    bool drawn = false;
    float speedY = 0, speedSize = 0; // the speed's digits: their middle line and size (0: none)
    float wordX = 0, wordSize = 0;   // the state word's right end and size
    float markX0 = 0, markX1 = 0;    // the throttle number's ends
    // readbacks (the prototype's `stat` / `f19g`): each band's lit share of its drawn area, the break's age, its fade, its
    // flash
    float areaS = 0, areaH = 0, brkAge = 99, env = 0, flash = -1;
    // a battery's supercharge (the prototype's f19g o_ / p_ values): its age (99 none), the front's run, the values from /
    // to, the value the band is lit to while the front runs (-1 not running), the surge x its strength (p_env x p_k; 0
    // none), the discharges drawn this frame, whether it began on a down shield
    float chargeAge = 99, chargeRun = 0, chargeFrom = 0, chargeTo = 0, chargeFront = -1, surge = 0;
    int chargeDrawn = 0;
    bool chargeDown = false;
    float plate[4] = {};             // the plate's box
    // (a dress's traced motifs, shield [0] and hull [1]) the cells each was drawn in, and of them those with a shape drawn:
    // fewer drawn than cells names an empty motif at this size
    int motifCells[2] = {}, motifDrawn[2] = {};
    // ... and what each drew in its first cell (motiftrace::Lay's answer there, for the bench's report): "shapes" / "along" /
    // "glow" (why: "blob", "illegible" with the failed measure, "noise", "flat"), the cell's inside in px, the measures
    MotifSaid motifSaid[2];
    // The list kept from frame to frame (lane archmesh). `reuse`, the caller's, set before Build (the
    // unit test's alone now) and kept by it: when everything this frame's drawing reads equals the last frame's (its key: the
    // values, the state after the step, the clock's effects still running, the geometry's solve, the look's and the text
    // measures' identity), Build keeps the last frame's lists, cuts and readbacks and makes only the texts again (the speed
    // changes them alone); a dress (Settings::dress) is never kept. `kept` says this frame's lists are the last one's;
    // `version` numbers the lists made anew while `reuse` holds, carried through every frame (reuse off and on again never
    // gives a number twice; a retained buffer uploads on a new number - a fresh Out starts again at 0: give its buffer back).
    // Off: nothing kept, every list made as before.
    bool reuse = false;
    bool kept = false;
    uint32_t version = 0;
    std::vector<unsigned char> key; // (Build's: the last drawn frame's key)
};

// The state at rest for this model: what a long run of frames with this model reaches.
void Settle(State& st, const reticlemodel::Model& m, const Settings& set, const Clock& clock);
// One frame. `fade` 0..1 is HUD 2's own fade of its centre this frame. `look` may be null (the plain bands in HUD 2's
// colours). Fails closed: nothing drawn while not flying, with the hull unknown, a screen under 100 pixels high, or a
// geometry that does not solve.
void Build(const reticlemodel::Model& m, const reticlelook::Look* look, const Size& size, const Settings& set, const Clock& clock,
           float fade, State& st, Out& out);
// The rim under fire (OW 4 Dec 19:16 "A slow transition from hot to calm once we stopped taking hits"; 19:37 "The heat can
// cooldown faster if the hits we took were weak, and slower if the hits we took were strong"), pure shapes Build uses:
// RimStrength: a lost share (shield + hull, holofx::HitShare) as 0 weak .. 1 strong, through the arch's one hit curve
// (holofx::HitStrength: weak at 0.25 % and under, strong from 10.6 %). RimHeatAt: the heat 1 .. 0 at `since` seconds after
// the last hit - held for 0.5 s (weak) .. 1.5 s (strong), then calm over 1.5 s .. 4 s, easing out ((1-x)^2; kRimHotWeakS ..
// kRimCoolStrongS). RimHit: a frame's lost share into State::rimLoss / rimK (before the hit clocks move).
float RimStrength(float share);
float RimHeatAt(float since, float strength);
void RimHit(State& st, double now, float share);

// ---- the break's parts as named pieces (reticle_view_test reads them)
// The break's timing at `age` s from its frame: the shared fade and the flash (-1 none).
struct BreakTime
{
    float env = 0, flash = -1;
};
BreakTime BreakAt(float age, int motion);
// ---- a shield battery's supercharge (rounds 19o + 19p, tag proto-arch-19p: brk19o 1, brk19p 1; the maintainer approved
// 19p, 28 Nov). A use (reticlemodel::Model::uses, kind 0) on a shield that is up fires it: the band's fill held back to a
// front that runs from the old value to the new (eased out), the whole meter surging (the band's glow and body, its lit
// cells washed ice-white with two crests, a halo, both rims, two waves out along the radius), the front white-hot with
// discharges crackling over the lit band, then the surge settling in three damped pulses over 1.2 s. A use on a down
// shield fills from 0 and its clock waits for the shield up (2 s at most). Nothing under HUD motion.
// The front's run for a charge from `from` to `to` (0..1): 0.5 s for half a meter, by the share gained, 0.4 .. 1.5 x.
float ChargeRun(float from, float to);
// Its timing at `age` s of a run `run` s long: the value the front has reached, the discharges' light (up in 0.04 s, held
// while the front runs, out over 0.75 x the run), the surge (a strike 1.3 in the first 0.06 s falling to 1 by 0.25 s, held
// while the front runs, then three damped pulses out over `settle`; 0 after) and its strength `k` (the surge drawn is
// surge x k).
struct ChargeTime
{
    float front = 0, crackle = 0, surge = 0, k = 0, settle = 0;
};
ChargeTime ChargeAt(float age, float run, float from, float to);
// The recharge blue the supercharge is drawn in (round 16's rule, holofx::RechargeGlow18 against the shield band as drawn
// with this look; null: the plain band's).
uint32_t ChargeBlue(const reticlelook::Look* look);
// A burst cell's thrown picture (the hit's fizzle, PatternCells' "picture thrown out of the band"): its frame for cell `i`
// of a band's stations (o0..o1 across) - its middle, its two axes (along the band and across it, turned `turn` x 2) and
// half lengths (`grow` x the cell, x 1.45 for the soft edge), flown `flyOut` px off the band and `flyAlong` px along it,
// kept over `floorY` by its reach. A hit's burst; the break's on the shield band is BurstArc's.
struct CellQuad
{
    float cx = 0, cy = 0, ax = 0, ay = 0, bx = 0, by = 0, ha = 0, hw = 0;
    bool ok = false;
};
CellQuad BurstCell(const holo::Station* st, int per, int i, float o0, float o1, float grow, float turn, float flyOut, float flyAlong,
                   float floorY, float reachK);
// A break's burst cell on the shield band laid round the arch's own centre (round 19m, tag proto-arch-19m PatternCells
// `brk19m`): along the band by angle, across it by radius, never turned, so its arcs are concentric with the arch and bow
// as its rim does. One picture over the cell, 1.5 x 19l's length along and 0.6 x its depth (the 1.45 soft edge kept);
// its inner side on the band's free edge `o1` (re, `so` the outward sign), thrown out 5 x `flyOut` along the radius and
// `flyAlong` px round it; each echo (g 1.4, 1.9) a further step of its own depth out (the rings run outward, not nested).
// The floor: moved round the circle toward the crown until the largest echo (`gTop`) is over `floorY`; one that cannot
// be is not drawn (ok false).
struct CellArc
{
    float cx = 0, cy = 0;     // the arch's centre
    float th = 0;             // the picture's middle angle from the crown (radians, + to the right)
    float re = 0, so = 1;     // the free edge's radius at the cell, the outward sign
    float ha = 0, hw = 0;     // half length along (px of arc at its middle) and half depth across, at g 1
    float out = 0, step = 0;  // the throw out along the radius (px), each echo's further step (of its own depth)
    bool ok = false;
    float Mid(float g) const; // the middle radius of the pass grown g
    void At(float g, float a, float w, float& x, float& y) const; // its point at a -1..1 along, w -1..1 across (outward)
};
CellArc BurstArc(const holo::Station* st, int per, int i, float o0, float o1, float cx, float cy, float grow, float flyOut, float flyAlong,
                 float floorY, float gTop);
float BurstArcStep(); // (CellArc::step: every cell's)
} // namespace reticleview
