// HUD 2's arch finish (plan_050 unit 12; lane_scratch\unit12): the row's state slot with its words, the cruise seconds and
// DISRUPTED, the inner meter true to the engines' state, the end flash, the energy band option - as one LOOK of data, handed
// in by the host (FrameIn::archFin: the game's shipped file modules\hud\data\looks\arch.tsv,
// h2_game.cpp Looks; the bench's `flbench core --arch12 <tsv>`); none handed in, the arch draws without it.
//
// The decided rules are code (his words; docs\OWNER_WORDS.md):
// - the slot: the place where AFTERBURNER, ENGINE KILL and REVERSE THRUST show carries the cruise seconds and DISRUPTED too
//   (1234); when none of them shows, THROTTLE n% stands there (1244: "THROTTLE n%, and I insist we use ENGINE KILL"), so the
//   speed and its unit keep their side (1234's symmetry); KILL -> ENGINE KILL, BOOST -> AFTERBURNER n%, REV -> REVERSE
//   THRUST, each wrapped into two small rows when the slot's room is short (1232 12c);
// - cruise: CRUISE while charging with its seconds ("2.1s"), DISRUPTED in the hostile colour with whole seconds, the meter
//   running down in that colour (1234 "Accept, add end flash"); the end flash a sweep along the meter (1245 "F1, meter
//   sweep"), when cruise is reached and when the block ends;
// - the meter true to the engines (555 "afterburner true to the game; blue engines: real blue"; decided.tsv
//   arch.pattern.afterburner): the inner meter shows the engine state's own value (the afterburner's fuel, the cruise
//   charge, cruise full, the disruption's run-down) in the state's family, the engine's own pattern face over it when the
//   patterns are handed (h2_arch.cpp EnginePattern: the effects' ramps read from the install);
// - the energy band, the player's option (1229 6 "arch optional"; 1245: as present as the hull and shield bands): a third
//   band of the arch's cells in the POWER family, lit by the weapon energy.
// What is data (modules\hud\data\looks\arch.tsv; h2_lookfile.h): the slot's place (row left, row right, on the
// rim), its sizes and room, every state's word, colour and value, the meter's family per state, the flash's time and width,
// the energy band on or off. Lengths: px at 1920 x 1080, times H / 1080, never under their floors.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_elements.h"
#include "h2_lookfile.h"
#include "h2_model.h"
#include "h2_paint.h"

#include <string>
#include <vector>

namespace h2
{
enum ArchSlotPlace : int
{
    kSlotRowLeft = 0, // left of the speed, its right edge where the throttle number stood (1234: "Same place ...")
    kSlotRowRight,    // right of the speed's unit
    kSlotRim,         // a tag on the arch's outer rim, right of the crown (rim_deg)
};
// what follows a state's word
enum ArchSlotValue : int
{
    kValNone = 0,
    kValThrottle, // the throttle, n%
    kValFuel,     // the afterburner's fuel, n%
    kValTenths,   // the seconds left, one decimal and "s" (2.1s)
    kValWhole,    // the seconds left, whole and rounded up (5)
};
// the meter's value in a state
enum ArchMeterSource : int
{
    kSrcThrottle = 0, // the throttle's share (reverse: its size)
    kSrcFuel,         // the afterburner's fuel
    kSrcCharge,       // the cruise charge
    kSrcFull,         // all lit
    kSrcRunDown,      // the disruption's wait left (fin.disrupt)
    kSrcEmpty,        // none lit
};
struct ArchSlotState
{
    std::wstring word; // its words (a space: where it wraps into two rows)
    int fam = 5;       // its family (h2_paint.h kFam*: ice)
    int value = kValNone;
    int meterSrc = kSrcThrottle;
    int meterFam = 11; // the meter's family (kFamThrottle)
};
struct ArchFinLook
{
    std::string key, note;
    int place = kSlotRowLeft;
    float rimDeg = 34;      // kSlotRim: the tag's start on the outer rim, degrees right of the crown
    float wordPx = 0;       // the word's size, px at 1080 (0: the row's throttle number's size, the solve's)
    float wordFloor = 9;
    float valueK = 1;       // the value's size over the word's
    float gapPx = 5;        // between the word and its value (px at 1080)
    float roomPx = 150, roomFloor = 70; // the room off the row's left (px at 1080; kSlotRowLeft's: the arch's own, SlotRoomOf)
    float wrapK = 0.82f;    // the two rows' size over one row's
    float rowGapK = 0.12f;  // the gap between the two rows, a share of their size
    float sideGapPx = 8;    // kSlotRowRight: its left edge from the unit's end (px at 1080)
    float tier = 1;         // the words' light
    ArchSlotState st[kEngines];
    bool meterOn = true;    // the inner meter takes the state's own value and family (false: the throttle, as before)
    // the end flash (1245 F1: a sweep of light along the meter from the crown out, both halves; then the whole meter
    // brightened by settleK, easing to rest over settleS)
    bool flashCruise = true, flashBlock = true;
    float flashS = 0.5f;    // its run (s)
    float flashLen = 0.35f; // the lit stretch, a share of a half
    float flashAlpha = 1;
    int flashFam = 5;       // ice
    float settleS = 0, settleK = 0;
    // the energy band (the arch option): a third band of the arch's cells OUTSIDE the rim (R2: the rim stays on the shield
    // band's outer edge), on the shield band's own cell boundaries (its cells a side), bandK of the shield band's width high,
    // bandGapK of it off the rim; a cell less than half on the screen is not drawn
    // bandRim 1 (R1): the band the arch's own solve makes with the third band (reticle_view.cpp Solve energyBand: its
    // width 0.010 H, the rim outside it); 2 (R2): this band, bandK of the shield band's width high, bandGapK of the gap
    // between two bands outside the rim
    bool energy = false;
    int bandRim = 2;
    float bandK = 0.75f, bandGapK = 1;
    // ---- unit 12's contenders, card 1 (lane_scratch\unit12\contenders.md 1.3): the slot's FIGURE at the speed's size at the
    // throttle number's place, the word at the unit's size right-aligned to the figure's left end (figGap of the figure's
    // size between); a figure-less state's word ends at the figure's right end. The ladder, per screen over ALL seven states:
    // one row; two rows (the first word over the rest, the upper row in the wedge left of the meter); else the arch must make
    // room (not built: the frame draws two rows and its report says how far short). Every text at least floorPx.
    // floorPx on a screen of floorLines and under, floorDeckPx up to floorDeckLines (OW 1278: 13 px "Floor after house" at
    // 600 lines, the Deck's 16 px up to 800), none above. figK: the figure's size against the speed's (contender C: 1.25); wordAtFloor: the word at the floor's size.
    // blinkS (contender B): in the block, the outermost lit cell out for blinkS after each whole second (0: none)
    bool ladder = false;
    float figGap = 0.3f;
    float floorPx = 13, floorDeckPx = 16, floorLines = 600, floorDeckLines = 800;
    float figK = 1;
    bool wordAtFloor = false;
    float blinkS = 0;
    // the item LOST word in the slot (a lost thruster or engine; contenders.md 1.7): first in the order for lostS seconds,
    // "<NAME> LOST" in lostFam, cut at the slot's room (the one cut allowed); an unnamed loss its kind's word [P]
    float lostS = 10;
    int lostFam = 2; // hull (the nearest family to DAMAGE (253,62,34): no DAMAGE family in h2_paint.h)
    // the ship circle's rim's light, of the arch's rim's: its light x this, its reach x the root
    float circleGlow = 1;
    // the glass under the arch: how dark it is, and its own light, of the panels' (Painter::Raster: 1 theirs, 0 none)
    static constexpr float kGlass = 0.39f;
    float glass = kGlass, glassLight = 0;
    // the rim line's width (px at 1080; its floor reticle_view.h RimLine's). Every look gives it (ReadLook refuses one
    // without: -1 here). His "Wider rim line" (12 Dec 18:44) widened the rim, outward: its gap to the cells is the old one
    // (h2_arch.cpp ReachOf), the ship circle's line is as thick (his 12 Dec 21:25 "B: both"), the recharge's stroke swells
    // from it (his 12 Dec 20:56); a hit's stroke stands on the solve's line as before (RimLineSolved, kRimW)
    float rimPx = -1;
    ArchFinLook(); // the states' decided words and colours
};
// the rim line's width on a screen `H` lines high (px)
float ArchRimLine(const ArchFinLook& k, float H);
// the look `key` (empty: the first, the one worn) of its file's text (modules\hud\data\looks\arch.tsv; h2_lookfile.h); false
// (and why, with the line) on anything it does not read
bool ReadLook(const std::string& text, const std::string& key, ArchFinLook& out, std::string& why, Drafts drafts = Drafts::Refused);
uint64_t ArchFinLookKey(const ArchFinLook& k);

// ---- the arch's own hooks (h2_arch.cpp calls them only with a look handed in)
// what carries from frame to frame (in the arch's kind state)
struct ArchFinCarry
{
    int engineWas = -1;      // last paint's engine state
    double flashAt = -1e9;   // the end flash's start (the given's clock)
    bool primed = false;
    // CRUISE ENDS (OW 1056 "a 'cruise ends' slow-down cue: Yes, on the arch's speed"): cruise left for anything but a
    // disruption (that has its own cycle), the speed at that moment; the speed last seen falling and when
    double slowAt = -1e9, fellAt = -1e9;
    float slowFrom = 0, speedWas = -1;
    bool slowing = false;
};
// the slowing cue's light on the arch's speed now: 1 at cruise's end, falling with the speed toward the speed it fell to (its share
// of the cruise speed it left), out over kSlowOut once it no longer falls (or kSlowMost after the end at most); 0 none
inline constexpr float kSlowOut = 0.4f, kSlowMost = 10, kSlowLeast = 0.3f;
float ArchFinSlow(const ArchFinCarry& c, const Model& m);
// the meter's value and family by the engine's state (false: the look leaves the meter as before)
// (`fx`: the flashes' share, h2_life.h LifeNow::fx - the blink's dark part at it, none at 0: the meter held steady)
bool ArchFinMeter(const ArchFinLook& k, const Model& m, Fact<float>& value, int& fam, int half = 0, float fx = 1);
bool ArchFinMeterOf(const ArchFinLook& k, const Model& m, Fact<float>& value, int& fam); // (no blink)
bool ArchFinBlink(const ArchFinLook& k, const Model& m, float fx = 1); // (contender B: the block's whole-second blink now)
// the end flash's age at `t` (< 0: none running)
float ArchFinFlashAge(const ArchFinLook& k, const ArchFinCarry& c, double t);
// the state's slot words as they show: the word's rows (one or two) and the value
struct SlotWords
{
    std::wstring row[2], value;
    const wchar_t* widest = L""; // the widest figure its value shows: the fit is by it, so it stands still while the value runs
    bool known = false;          // the engine's state read
    bool lost = false;  // an item's LOST word (row[0] its name's first word, row[1] the rest and LOST)
    int fam = 5;
};
SlotWords ArchSlotWords(const ArchFinLook& k, const Model& m);
// the arch's keys with the look: the chrome's (the look, the states' families the meter's cells were made in) and the live
// ones (the slot's words, the flash's step)
void ArchFinKeys(const ArchFinLook& k, const ArchFinCarry& c, const Model& m, Hash& kept, Hash& live, float fx = 1);
// the carry's step on a paint: the engine's state edges start the end flash (cruise reached; the block's end), a light run
// along the cells: only with all motion (`motion` h2_archrim.h RimMotion's 0)
void ArchFinStep(const ArchFinLook& k, ArchFinCarry& c, const Model& m, int motion);
} // namespace h2

namespace reticleview
{
struct Geometry;
}
namespace h2
{
struct Ctx;
// the slot's words and the end flash, painted at the end of the arch's paint after ArchFinStep (`row`: the speed row's
// places as the arch drew them - the throttle number's right edge, the unit's left, the speed's size, the unit's size, the
// unit's middle line; `meterCells`: the inner meter's cells, each half from the crown out, while a flash runs, else null)
struct ArchRow
{
    float wordRight = 0, unitX = 0, sz = 0, lab = 0, y = 0, yFig = 0; // (y: the unit's middle line; yFig: the figure's)
    float x0 = 0, x1 = 0; // the speed's four places, their ends
};
// the room the slot's words need of the row (no ladder; all seven states at their widest figure, at the text floor's size):
// how far the whole row moves right - no further than its speed stays under the meter and its unit inside the hull band
// (OW 4 Dec: "then throttle percentage and speed can go right, so that overall we have symmetry maintained") - and what is
// still short then (the arch grows: "Make room anyway", 27 Nov)
struct ArchRoom
{
    float move = 0, shortPx = 0;
};
ArchRoom ArchRowRoom(Painter& p, const reticleview::Geometry& g, const ArchRow& row, const ArchFinLook& k, float H);
void ArchFinPaint(Ctx& c, const reticleview::Geometry& g, const ArchRow& row, const ArchFinLook& k, ArchFinCarry& carry,
                  const std::vector<std::vector<P>>* meterCells);
// the slot's fit at one arch (contenders.md 1.3, all seven states): the sizes, the room on the row and in the wedge left of
// the meter, each state's needs (one row; two rows: upper / lower) and the step taken (1 one row, 2 two rows, 3 short)
struct ArchFit
{
    float floor = 0, fig = 0, unit = 0, gap = 0, yUp = 0, xrUp = 0, roomRow = 0, roomUp = 0, shortPx = 0;
    float need1[kEngines] = {}, needUp[kEngines] = {}, needLow[kEngines] = {};
    int step = 3;
    std::string table;
};
ArchFit ArchFinFit(Painter& p, const reticleview::Geometry& g, const ArchRow& row, const ArchFinLook& k, float H, bool table);
// the energy band's cells (R2: outside the rim, on the shield band's boundaries), each half from the crown out; empty: off.
// `lift`: how far the house's dressed cells reach past the shield band (h2_arch.cpp Dress): the band stands off them
std::vector<std::vector<P>> ArchFinBandCells(const ArchFinLook& k, const reticleview::Geometry& g, float lift);
// how far the band reaches past the arch's outer circle (px; 0 off), `lift` as above: the arch's outline grows by it (the
// layout keeps the panels off it)
float ArchFinBandReach(const ArchFinLook& k, const reticleview::Geometry& g, float lift);
// the inner meter's lit run in a state's family, a live slot over the throttle's kept cells (their value left 0 by the
// caller): a state change re-sends only these cells
void ArchFinMeterLight(Ctx& c, const std::vector<std::vector<P>>& cells, const Fact<float>& v, int fam);
} // namespace h2
