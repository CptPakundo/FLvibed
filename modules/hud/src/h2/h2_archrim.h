// THE ARCH'S RIM, awake: what it remembers from frame to frame (RimWake), what it draws now (RimNow), and its light - the line,
// the strokes over it, the ship circle's rim - as an emitter in the colour of the moment. Its clock is also the
// bands' under fire (their bursts, values just lost, the battery's supercharge), which h2_arch.cpp draws.
// Approved on the arch: OW 4 Dec 19:16 "A slow transition from hot to calm once we stopped taking hits", 19:37 the cool-down
// by the hits' strength, 21:08 "Approve"; the flash language's strokes, round 17 C2; the failed shield's beat and the
// recharge's blue from the crown out, 19h: the old arch's figures (reticle_view.cpp kFlWide, kFlBloomR, kRimLossS, kLossStep,
// the restore's; holo_fx.h Outline17, Blink19h, kIce17), one table so a look may carry its own.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_archnews.h"
#include "h2_kinds.h"

#include "../reticle_view.h"

#include <vector>

namespace h2
{
struct RimWakeLook
{
    float wide = 3.0f;           // kFlWide: the alarm stroke's width over its line's (RimAt::stroke), at the alarm's full width
    float lossS = 2.0f;          // kRimLossS: the loss the rim's strength counts leaks away over this (e-folding)
    float lossStep = 0.002f;     // kLossStep: a fall under this is no hit
    uint32_t alarm = kAlarmRed;
    // THE RIM AS AN EMITTER (the approved look's light over the arch, one for every look: r10 holo10.py Arch10.dress9;
    // measured on its pictures at 1920 x 1080): a glow in its own colour, outward from the stroke e-folding every glowFall x
    // H, rolled off to 0 at glowReach x H, and inward to 0 over glowIn x H (the light stands outside the rim), its strength
    // for the line and for the alarm's stroke at its full bloom; the stroke itself burning hot - its colour hotGain x as
    // bright, hotPale of the way to white - hotEven of the way at its ends, hotKnee of it hotAt of the way out from the
    // crown, all of it at the crown
    float glowReach = 0.062f, glowFall = 0.0097f, glowIn = 0.0095f, glowLine = 0.35f, glowAlarm = 1.0f;
    float glowCalm = 1.0f; // (the rim's standing line alone, at every other line's balance, h2_paint.h kGlow: OW 2366; its events and the ship circle keep theirs)
    float hotEven = 0.27f, hotKnee = 0.36f, hotAt = 0.28f, hotGain = 4.0f, hotPale = 0.35f;
    // the restore (Outline17 light 2: the shield or hull coming back): its stroke inside the rim's outer edge, wider by
    // (0.3 + 0.7 x its strength) of the rim line at its swell, in the ice; its glow 0.6 x its strength
    float restoreBloom = 0.6f;
    uint32_t ice = holofx::kIce17, iceBloom = 0x2A5CFF;
    float frontMix = 0.9f; // the recharge's front on the rim: the ice over the rim's colour (BackFront19h's peak)
    // the shield's break (19j-19n: kBrkLen, kBrkHold, kBrkPow, kFlashHz, kDropReach, kDropAlpha): one fade over `brkLen` s
    // (held `brkHold` of it, then (1 - u) ^ brkPow), the flash between the alarm red and the shield's colour at `flashHz`;
    // the white-hot catch on the shield's cells, a sheet from the rim out `dropReach` x H (eased) at `dropAlpha` with its
    // front line (0.0028 H, at least 1.5 px), and the whole shield arch hot for the break's first two pictures
    float brkLen = 1.0f, brkHold = 0.25f, brkPow = 1.0f, flashHz = 6.0f, dropReach = 0.15f, dropAlpha = 0.60f, dropLine = 0.0028f;
    // with motion 1 (RimMotion) the sheet stands at `dropStill` of its reach in the same fade, in the break's own colour, no beat,
    // no catch, no front line, no hot pictures; with 2 no break is drawn (reticle_view.cpp "fall": the old arch's reduced motion)
    float dropStill = 0.6f;
    uint32_t hotWhite = holofx::kWordsHot19h;
    float hotA[2] = {0.85f, 0.45f};
    // the catch as holo::Lit draws it (holo_kit.h Look rimW, rimWhite, bodyAlpha): each shield cell's body at catchBody of
    // the catch's light, its rims catchRim x H wide (1 px at least) at the full light, leaning catchRimWhite to white
    float catchBody = 0.46f, catchRim = 0.0016f, catchRimWhite = 0.60f;
    // the break's bursts with the shield's pattern (reticle_view.cpp PicOut, DrawBursts with pictures; proto86 19m): the
    // effect's own picture over each thrown picture (one tile over its whole length) and on the lost cells, their light
    // picLight x (the picture's lit share, at most 1) over the plain stand-in's: kPictureLight
    float picLight = 0.22f;
    // the failed shield's band (proto86 fl_down: bS.rgb the alarm red, bS.alpha the down edge's beat; holo_kit.h Hollow,
    // Look hollowAlpha / hollowFill, rimW x 0.8): its empty cells' outlines and faint fill in the alarm red at the beat; the
    // value lost at the break a dark red block edged in it (fl_c2 rule 3: lostFillRgb 0x642225, lostFill 1)
    float downHollow = 0.55f, downFill = 0.07f, downRim = 0.8f * 0.0016f;
    uint32_t lostBlock = 0x642225;
    // the bands' bursts (proto86 PatMove / PatternCells through reticle_view.cpp kPat*, kBurstCap, kWave*, kCellAlpha x
    // kPictureLight): a hit's strength by the share lost (capped), least .. most along the curve plus the top's x share^4;
    // its length; how far back from the fill's end it reaches; the thrown picture's turn, growth and light; the break's two
    // waves (the second 0.75 x, `waveLate` s later, each sweeping out from the crown); the cells' light
    float patLeast = 0.3f, patMost = 2.2f, patCurve = 0.5f, patTop = 1.2f, patBurstS = 0.6f, patReach = 1.6f, patTurn = 1.4f, patOut = 1.5f;
    float patOutA = 1.0f, burstCap = 0.25f, waveAmp = 2.0f, waveSweep = 0.08f, waveLate = 0.07f, cellLight = 0.85f * 0.22f, arcLight = 0.8f;
    // the bands under fire (kToneBand*, kHitSwellS, kHullSwell): a look's lit shield cells read blue by an edge band from a
    // shield hit (held, then out), its strength by how far the tone has left blue; the hull band's glow swelling by a hull
    // hit's strength; a value just lost, at a hit as at the break, held as the dark red block above
    float toneBand = 0.85f, toneBandPx = 3.0f, toneHoldS = 0.8f, toneFadeS = 0.4f, swellS = 0.30f, hullSwell = 1.2f;
    uint32_t toneBlue = 0x5E8CEA;
    // a shield hit's sparkle in the lit cells runs to the spark's red as the shield falls from sparkFrom to sparkFull (proto86
    // fl_sh_run: FF3388, 50 to 25 %, mixed over the cell's body, not added), falling with the grain's lift below
    uint32_t sparkRed = 0xFF3388;
    float sparkFrom = 0.50f, sparkFull = 0.25f, sparkDark = 0.35f; // (sparkDark: its red that far to black, a body's light)
    // a shield hit lights the shield cells' grain (their pattern's copy) up by grainLift, falling to none in grainLiftS
    // (reticle_view.cpp kGrainLift / kGrainLiftS, proto86 sh_lift / sh_lift_s; its light 1 at most)
    float grainLift = 2.2f, grainLiftS = 0.5f;
    // the ship circle's rim (his word, 10 Dec: "I'd like the rim of the circle to also have its own glow"): the arch's rim's
    // own light, its glow this share of the arch's size (outward x the root of its own light, RimAt::hubGlow; inward, over the
    // ship, never more)
    float hubGlow = 0.5f;
    // the lit cells' slabs (kSlabDeep, kSlabAlpha, kSlabDark): a copy at half the colour, dropped this much (H; 2 px at least)
    float slabDeep = 0.005f, slabAlpha = 0.85f, slabDark = 0.50f;
    // a shield battery's supercharge (reticle_view.cpp kChargeLen / kChargeLight / kChargeDensity / kSurgeK / kSurgeSettle,
    // kChargePair, kChargeRise; reticle_rules.h kUseWindow, kBatteryRise): the front's run for half a meter of charge, its
    // light, the discharges a cell, the surge's strength and its settle after the front lands; a rise of 1 % or more paired
    // with a fall in the batteries aboard within 0.6 s
    float chargeLen = 0.5f, chargeLight = 1.0f, chargeDensity = 1.0f, surgeK = 1.35f, surgeSettle = 1.2f, chargePair = 0.6f, chargeRise = 0.01f;
    // the recharge blue (reticle_view.cpp RechargeBlue: the band as drawn - glass 0.39, the fill, its rims - judged by
    // holofx::RechargeGlow18) and the glass's own colour
    float glassAlpha = 0.39f, toneBody = 0.55f, toneRimWhite = 0.15f, rimWhite = 0.42f;
    // WHAT THE SHIP DOES, on the rim (OW 1678, the approved clips' figures): the afterburner's kick - the whole rim in the flame's own
    // colour, up in kickUp, back in kickBack; the cruise charging - dashes a shield cell apart running from the crown to the
    // ends, dashFrom cells a second at an empty charge to dashTo at a full one; cruise reached - a white run crown to ends in
    // runS, held on the lower ends and out in endS; the charge called off - the lower ends in the alarm red, held offHold,
    // out in offBack (a disruption has its own cycle: RimNow::dis); the hull low - a red run in beatRun, from beatLeast (just low)
    // to 1 (nothing left), begun on a beat of the hull's row (h2_archnews.h ArchBeat), beatEvery s or more apart
    float kickUp = 0.08f, kickBack = 0.333f, kickGlow = 1.2f, dashFrom = 1, dashTo = 3, dashLong = 0.45f, dashA = 0.85f;
    float runS = 0.3f, runLong = 0.45f, endFrom = 0.55f, endS = 0.4f, offHold = 0.125f, offBack = 0.3f;
    // (the circle's own double beat of 10 Dec is the ship's now, in it: h2_archnews.h ShipNow::fill - the circle is the shield)
    float beatEvery = 1, beatRun = 0.4f, beatLeast = 0.45f;
    // something new (OW 623 "flash the arch outline white, maybe it's when it fades in or when something new happens"): held, out;
    // only while nothing bad is on the rim
    float newHold = 0.10f, newBack = 0.55f, newGlow = 0.9f;
    uint32_t newRgb = 0xE2F0FF;
    // the ship circle's line where its shield is not (h2_archship.cpp draws the shield's part over it), of the line's light
    float ringEmpty = 0.22f;
    // THE SHIELD GENERATOR DESTROYED (OW 897, 903): the rim unstable between the alarm red, amber and dark for genWild s, a
    // new picture every genStep (three full changes a second at most), then the red with one amber glitch every genEvery; the
    // shield's row dead at genRow of the failed band's light, trying to return in amber at each glitch
    float genWild = 3, genStep = 1.0f / 6, genEvery = 2.4f, genDark = 0.25f, genRow = 0.35f;
    // the hull's embers: the first under emberFrom of it, all of them at emberAll; each lives emberS and more, rises emberUp hull bands
    static constexpr int kEmbers = 8;
    float emberFrom = 0.6f, emberAll = 0.15f, emberS = 1.1f, emberUp = 3.2f;
};
inline constexpr RimWakeLook kRimWake;

// what the rim carries from frame to frame (reticle_view.cpp State: the outline, the hit clocks, the rim's strength, the
// failed shield's beat and the hull's own heat that holds it)
struct RimWake
{
    holofx::Outline17 o;
    holofx::Blink19h blink;
    holofx::Heat17 hullHeat;
    double t = 0, hitAt = -1e9, hullAt = -1e9, brkAt = -1e9;
    reticleview::Burst burst[2][reticleview::kBursts]; // the shield band's, the hull band's
    int seed = 0;
    holo::Ghost ghost[2];        // the shield's and the hull's value just lost
    holofx::DownEdge17 downEdge; // the failed shield's edge beat (its band)
    double hitS = -1e9;          // the last shield hit (the tone's edge band)
    float flashH = 0, downA = 1; // the hull band's glow swell; the down edge's light
    // a battery's use (reticle_rules.h's pairing: the shield's rise and the count's fall) and its supercharge (State's)
    double roseAt = -1e9, fellAt = -1e9, riseAt = -1e9, chargeAt = -1e9;
    float useFrom = 0, useTo = 0, chargeFrom = 0, chargeTo = 0, chargeRun = 0, chargeWait = 0;
    int chargeSeed = 0, prevBat = -1;
    bool riseDown = false, chargeDown = false;
    float loss = 0, k = 0, prevS = -1, prevH = -1;
    bool prevDown = false, primed = false, hasShield = false, down = false;
    // a cruise disruption (Fin::disrupt known): its onset, and the whole-HUD look's cycle rate (h2_hudlook.h DisruptMix; 0
    // none: no look handed in)
    double disAt = -1e9;
    bool dis = false;
    float disHz = 0;
    int motion = 0; // the player's motion setting at the last step (RimMotion)
    float fx = 1;   // the flashes' share at the last step (RimFx)
    // what the ship does: the engine's last state, when the burner lit, cruise was reached, a charge was called off, the hull
    // went low; the charge's dashes' way so far (cells); the generator's loss (its age; < 0: none)
    int engine = -1;
    double kickAt = -1e9, cruiseAt = -1e9, offAt = -1e9, lowAt = -1e9;
    float dash = 0, hull = 1, gen = -1;
    bool low = false;
    double runAt = -1e9, newAt = -1e9; // the hull's red run started; something new came
    bool beatOn = false;               // the hull's warning was lit at the last step
    // ANY METER FILLED BACK (OW 623 "It can also flash blue when a meter is filled back"): the afterburner's fuel and the weapon
    // energy, each once under h2_archnews.h kFullFrom since it was last whole (shield and hull: their own restore above)
    bool fuelUnder = false, powerUnder = false;
};
// the outline's restore for a meter filled back that is neither shield nor hull: weaker, as their warnings are (OW 2356)
inline constexpr float kRefillRestore = 0.45f;
// what the rim draws now: its heat (0 calm .. 1 the alarm red); the stroke's light (Outline17::Light: 1 the alarm, 2 the
// restore), its width level, alpha and bloom; the failed shield (the rim in the alarm red at the beat's level) and the
// recharge's age (the blue back from the crown out; < 0 none)
struct RimNow
{
    float heat = 0, width = 0, alarmA = 0, bloomP = 0, rS = 0, restore = 0, level = 1, back = -1;
    float drop = -1; // the break's age while its fade runs (< 0 none)
    bool bursts = false; // a band's burst live (or waiting: the break's second wave)
    float ghost[2] = {0, 0}, toneFire = 0, flashH = 0, downA = 1, on = 0; // (the bands under fire; the words' beat)
    float lift = 0; // (the shield grain's hit lift, 1 at the hit .. 0)
    // a battery's supercharge while it runs (charging): its age, run, from and to, the front (a share of the meter), the
    // surge (its envelope x its strength), the crackle's envelope and the strength
    bool charging = false;
    float chAge = 0, chRun = 0, chFrom = 0, chTo = 0, front = 0, surgeE = 0, crackle = 0, chK = 0;
    int chSeed = 0;
    int light = 0;
    bool failed = false, beat = false;
    float dis = -1; // the cruise disruption's cycle: 1 the alarm red .. 0 the ship's cruise colour (< 0 none)
    int motion = 0; // RimWake::motion: 1, 2 the recharge's blue comes back on the whole rim at once, no front
    float fx = 1;   // RimWake::fx: the hits' lights above already at it; the break's light (PaintBreak) and its flash's tone take it
    // what the ship does (kRimWake), each a light at the flashes' share, 0 none: the kick; cruise reached on the lower ends; the
    // charge called off there; something new (the whole rim white: OW 623). The runs' way from the crown, a share
    // of the half arc (< 0 none), and the heartbeat's strength; the dashes' way within a cell (< 0 none)
    float kick = 0, ends = 0, off = 0, news = 0, beatK = 0, run = -1, beatRun = -1, dash = -1;
    // the generator destroyed (`gen`): the rim's light, amber or the alarm red, and the row's try to return (0 none); its age (< 0
    // none), with all motion and the flashes alone: the waves, the stumps' sparks (h2_archnews.h)
    bool gen = false, genAmber = false;
    float genTry = 0, genAge = -1;
    // the hull's damage in stages (OW 561 "embers larger and fire-coloured"): how many embers rise off its broken ends (kRimWake
    // emberFrom, emberAll; 0: none), the hull; the frame's clock: they rise by it, the stumps spark by it
    int embers = 0;
    float hull = 1;
    double at = 0;
};
// the rim's step to the model's clock (reticle_view.cpp Build "the values and their events", RimHit; once a clock time: the
// keys and the paint read it again unchanged): a shield or hull fall fires the outline's alarm (the shield's own fall a BREAK,
// a fall under the meters' on-line full) and warms the rim by the recent loss; a gain fires its restore (the shield back up 1,
// a gain of 1 % or reaching full 0.6, the hull mended 0.6 - 1 from under the on-line); the failed shield's beat steps (a hull
// hit holds it steady while the hull's heat is up). `motion` RimMotion's: 0 all; 1 the alarm eases in (no width snap, no
// spark), the beats steady, no bursts, no supercharge; 2 as 1, no stroke, the ghosts and the recharge's blue at once
// `gen`: seconds since the shield generator was destroyed (< 0: it was not; GeneratorGone)
// `beat`: the arch's one beat (h2_archnews.h ArchBeat, through LifeNow::arch): the hull's warning starts the red run, SHIELDS DOWN
// blinks on it; none: the run every beatEvery, the blink's own clock. `fresh`: something new came (a flight begun, the arch back
// from its rest, a new objective: RimWake::newAt)
void RimStep(RimWake& w, const Own& o, double t, bool down, bool disrupted, int motion, float fx, float gen = -1, const ArchBeat* beat = nullptr, bool fresh = false);
// THE ARCH'S FLASHES: the flashes' share (h2_life.h LifeNow::fx, the setting Hit effects) as the frame's light carries it; none
// handed: 0 (fails calm, as RimMotion fails still). Below 1 RimNowOf gives the hits' lights at it - the rim's heat, the
// alarm's stroke, the tone's band, the grain's lift, the hull's swell - and at 0 none of them, no break and no bursts: what
// stands without them (the failed shield's beat, the ghosts, a recharge, a supercharge, the disruption) stays
float RimFx(const LifeNow* life);
// THE ARCH'S MOTION: the player's motion setting (skin_motion) as the frame's light carries it (h2_life.h LifeNow: moves,
// still; the one place it is read), as the old arch's motion (reticle_view.cpp): 0 all moves, 1 fades only, 2 nothing moves;
// none handed: 2 (fails still)
int RimMotion(const LifeNow* life);
RimNow RimNowOf(const RimWake& w);
float BurstEnvOf(float age, float secs); // a burst's light at `age` s of `secs` (reticle_view.cpp BurstEnv)
// the rim's part of the element's live key: whatever its slots draw
void RimKeys(Hash& l, const RimNow& n);

// where the rim stands: the arch's solve, its outer edge off the solve's path (round every band: the energy band, a house's
// cells), the ship circle's line (px wide: the rim line's) and its glow's light (ArchFinLook::circleGlow), and the radius that holds everything
// drawn round the arch
struct RimAt
{
    const reticleview::Geometry* g = nullptr;
    float off = 0, hubPx = 0, hubGlow = 1, all = 0;
    float stroke = 0; // the line a hit's stroke stands on (px; reticle_view.h RimLineSolved, kRimW x H)
    bool in = false;  // it has come in over the hull's row (the shield generator destroyed): it ends at the ship circle
    bool ring = false; // the circle's line is the shield's level (h2_archship.cpp PaintCircle): the rim's lights on it are its glow and a faint line
    Hash Key(const Ctx& c, int id) const; // a slot's key for what stands still
    // the angle where a radius meets the glass's lower edge
    float End(float r) const;
};
// its sheets in the atlas, made with the chrome; false: no room
bool RimSheets(Atlas& at);
// the rim: the house's calm light (arch.house.rim), toward the alarm red by the heat after hits; the failed shield's rim in
// the alarm red at its beat's level, the recharge's blue back from the crown out with the ice on its front; the alarm's or
// the restore's stroke over it, all round the arch like the rim; both glow outward and burn toward white at the crown
// (kRimWake "the rim as an emitter"). Each its own slot, keyed by what it draws, so each is sent again only when it changes
void PaintRim(Ctx& c, const RimAt& at, const RimNow& n);
// the rim's sheets for the arch's other painters (h2_archship.cpp): a stroke across (its half light kStrokeHalfAt of the way out to
// either edge) and an ember; false: no room
inline constexpr float kStrokeHalfAt = 0.575f;
bool RimStrokeSheet(Atlas& at, int box[4]);
bool RimEmberSheet(Atlas& at, int box[4]);
uint32_t RimHot(uint32_t rgb); // a stroke's colour burning as the ship circle's line does

// ---- sheets of light laid along an arc (the rim's, and the bands' moving lights: h2_archsheet.h)
// a sheet (texels `box`, row 0 its outer edge) from s0 to s1 of its length (-1 .. 1) in one quad - p: outer s0, outer s1,
// inner s1, inner s0 - at the light `a`, into a layer that adds: a light over 1 (copies baked in one sheet) takes a second
// coat
void SheetQuad(Painter& q, const int box[4], float s0, float s1, const P p[4], int fam, float a, std::vector<V>& into);
// the same with the light `a` at s0's corners and `a1` at s1's, the quad's own blend between (SheetQuad: a1 = a)
void SheetQuadRamp(Painter& q, const int box[4], float s0, float s1, const P p[4], int fam, float a, float a1, std::vector<V>& into);
// an arc of half `turn` radians (its radius `r` at most) in as few straight steps as keep within `off` px of it - a hard
// edge's or a soft light's - their corners half a step's sagitta out (ArcOut x the radius: a chord leaves the arc by as
// much each way)
inline constexpr float kOffHard = 0.35f, kOffSoft = 0.75f;
inline constexpr float kOffThrown = 3.0f / 1080; // (x H: a picture in flight, a tenth of H deep and more, soft to every side)
inline constexpr float kOffLine = 0.07f / 1080;  // (x H: the rim, a thin bright line: no corner to see)
inline constexpr float kOffAlarm = 0.12f / 1080; // (x H: the alarm's and the restore's stroke, wider and made again every frame it swells: an eighth of a px)
int ArcSteps(float turn, float r, float off);
float ArcOut(float turn, int steps);
// a sheet laid along an arc round (cx, cy): its middle at the angle `t`, half `len` px long measured along the arc at every
// radius from r0 (inner) to r1 - or, `turn` > 0, half `turn` radians at each; `off`: ArcSteps'; its part from `from` to `to`
// of its length; `feather` > 0: an end cut short of the sheet's own (from > -1, to < 1) fades out over that much of its
// length (no hard edge where nothing goes on from it)
void ArcSheet(Painter& q, const int box[4], float cx, float cy, float t, float len, float turn, float r0, float r1, int fam, float a, std::vector<V>& into,
              float off = kOffSoft, float from = -1, float to = 1, float feather = 0);
} // namespace h2
