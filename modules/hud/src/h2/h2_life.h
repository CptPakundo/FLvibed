// HUD 2's life: the light and colour every element of the flight HUD stands in this moment, written from the clock into its
// sheet of the light map (h2_light.h: the one mechanism; this is its writer for the panels). The motion approved on 10 Dec
// (OW 1674-1681: "Calm life, Danger and combat shows, Autopilot colours, Green, cyan, violet"), made stronger and given one
// rule for the colours' sweeps the same evening (his words at 21:32):
// - HOW STRONG AND HOW FAST: a sliding scale by how hectic the flight is (his words of 11 Dec 00:36; h2_hectic.h has the number and
//   says what counts). Strength: kForces, five places on the scale and all between them; "Stronger in fights" (11 Dec 03:36):
//   from a calm cruise up only what moves grows more, what stands with the motion off stays. Tempo: one clock of the life's own,
//   run faster or slower; a wave moves on by the pace of the moment. Colour is the situation's alone.
// - CALM LIFE, under every situation: each element breathes on its own phase, a soft swell of light climbs it, a band of light
//   goes down the whole HUD, a glint slides along its lines, its two end colours slide into each other and back.
// - ONE SWEEP RULE: "If a situation gets more intense, I want the color sweep to start from the center of the screen and move
//   outwards. If something about the situation de-escalates, have the color sweep start from the screen edges, and move
//   inwards." One wave over the whole screen, every panel lit by it where it stands: a white edge, the new colour behind it
//   and a glow trailing after. How intense each situation is: h2_life.cpp kShows' level (the colour model's own order,
//   combat over danger over watched over travel); our autopilot's wheel coming on is a step up, the player taking over one
//   down. What is no step goes by good or bad: a hit's red comes from the centre, a good event's green from the edges.
//   A change back within a second is a plain fade (the colour model's rule: no front back and forth at a limit's edge).
//   Several can be under way at once, each over the one before.
// - THE AUTOPILOT: the whole colour wheel on each element, the same on all of them (OW 1089), turning; a share of it stays under
//   a situation's colour. Only our own autopilot's (his answer of 21:32), never the game's Goto, Dock or Formation:
//   Situation::autopilot is views::ApActive.
// - SOMETHING GOOD: green, held, eased out; under fire only round the ship.
// - A HIT: the alarm red over all of it (h2_hudlook.h HudNow::panelHeat), its light with it.
// Words never move with it: they stand in other layers. REDUCED MOTION (Given::motion): 1, colours fade plainly, the scale
// moves the light alone, over half its range, and nothing else moves; 2, colours change at once and the scale is still.
// A FLASH OR A SWEEP OF AN ELEMENT'S OWN is to take its motion and its strength from the frame's moment (ElementOut::life)
// alone: its fade LifeNow::Flash, whether it may move at all LifeNow::moves, how strong it is LifeForce::flash, each with the
// motion setting already in it. The list's rows' flashes and a newcomer's light (list and sphere) do. Every other element
// takes whether it may move (moves, still) from the moment too (12 Dec): the talk's and the head's fades (h2_comm.cpp
// TalkOut / HeadLight / HeadRows; the game's fill keeps a closed window's head for kTalkOutS, the elements hide one whose light
// is 0), the goal, the crosshair block, travel, the warnings' beat (h2_gauge.cpp BeatLight), the sphere's hits and fire, the
// stand-ins, Frame::Fade; some still at a strength of their own (the sphere's hit and launch, its side arcs, the talk's fade).
// The setting's reads: LifeStep, and the weapons panel's damage (h2_damage.h through h2_panels_weapons.cpp: its turns keep off the
// scale by its builder's choice, 12 Dec).
// The rim and any other part of a shape of its own takes the same colour where it stands: LifeLight, point by point. What is
// painted outside the light layers in the situation's colour (pictures, words) has it for its whole element: LifeEnds.
// Damage breaks it up: LifeNow::glitch.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_archnews.h"
#include "h2_house.h"
#include "h2_light.h"

#include <cstdint>

namespace h2
{
struct Model;

// what the frames wear: the situation, and whether our autopilot flies
struct LifeWear
{
    int sit = kSitCalm;
    bool ap = false;
    bool operator==(const LifeWear& o) const { return sit == o.sit && ap == o.ap; }
};
constexpr int kLifeWorn = 4; // how many changes can be under way at once, with the one they stand on (more: the oldest jumps)
// what a frame carries to the next: what is worn, the oldest still seen first, each with the moment it came (over the one
// before it); when the autopilot, the last good event and the red of a hit came
struct LifeCarry
{
    struct Step
    {
        LifeWear wear;
        double at = -1e300;
        float way = 0;                  // how far it has come, 0..1: moved on each frame by the pace of that moment
        bool plain = false, out = true; // a fade everywhere at once; a front from the centre, else from the edges
    };
    double t = -1e300, apAt = -1e300, goodAt = -1e300, redAt = -1e300;
    double life = 0;   // the life's own clock (s), run faster the more hectic it is: every period is of this one, so none jumps
    float goodWay = 1; // the good event's wave, as Step::way
    Step worn[kLifeWorn];
    int n = 0; // (0: no frame yet)
    LifeWear before; // the one worn before the newest
    bool red = false;
    // the glitching: the recent loss, and the part of it since the last hit; the last hit (how strong, when), the last great blow (how
    // strong, how long, when), how many of both; what was there last frame
    hud2bars::BandHits hullHits, shieldHits;
    float loss = 0, lost = 0, hit = 0, blow = 0, blowS = 1, shield = -1, hull = -1;
    double hitAt = -1e300, blowAt = -1e300, goneAt = -1e300;
    int tears = 0, gone = -1;
    bool generator = false, down = false; // (the generator destroyed; the shield down)
    ArchBeat arch; // the arch's one beat (h2_archnews.h)
};
// a situation's field this moment: its two ends, how far they have slid, its lines' and bodies' light
struct LifeField
{
    Light from, to;
    float slide = 0; // the ends mixed toward each other's place (0..1)
    float sway = 0;  // the gradient moved along (1: from one end to the other)
    float lines = 1, glass = 1;
    bool ap = false, calm = true; // the wheel on it: whole on a calm one, a share of it on any other
};
// a wave over the screen: how far it has come (0..1), from the centre or from the edges, its edge's white (under 1: plainer)
struct LifeFront
{
    float at = 1, edge = 1;
    bool plain = false, out = true;
};
// how strong it all is at one place of the scale (h2_life.cpp kForces; lengths in the panels' unit). Floats only: it is mixed
// number by number. A line in full colour cannot get brighter, only whiter: a swell that is to be seen on it whitens it (shine),
// a breath is seen going down
struct LifeForce
{
    float light, tempo, pace;                   // the light over it all; the life's clock and the waves, against their own times
    float breath;                               // each element's own breath: its share of the light
    float swell, swellW, shine;                 // the swell climbing it: its light, its width, its white
    float dim, body;                            // the bodies' light between two swells, how much more than a line's they swell
    float band, bandW;                          // the band down the whole HUD
    float glint, glintW;                        // the glint: its light, its width
    float slide;                                // calm: its ends into each other
    float edgeW, edgeLines, edgeGlass;          // a wave's edge: its width (of the way), how much more light on lines, bodies
    float trail, trailLines, trailGlass;        // the glow after it: its length, its light
    float bodyMost;                             // the most light a body takes, so the words on it are read
    float sway, windUp;                         // the colours' travel in a situation, and behind its front
    float goodK, hitLines, hitGlass, flash;     // a good event's share; a hit's light beside its red; an element's own flash
};
// a flash of an element's own: whole for `hold` s, eased out until `back` s
struct FlashForm
{
    float hold, back;
};
// A BEAT'S OR A BLINK'S LIGHT AT THE FLASHES' SHARE (LifeNow::fx; OW 1814): `v` its light now, `steady` what stands with the
// flashes off (its motion setting's steady form): Full v as approved, Soft halfway, Off steady. A colour's: Mix(steady, v, fx)
inline float FlashShare(float steady, float v, float fx) { return fx >= 1 ? v : fx > 0 ? steady + fx * (v - steady) : steady; }
struct LifeNow;
// EVERY OTHER SHIP'S LOW SHIELD AND HULL BARS, by the own ship's rule (hud2_bars.h LowBar), a ship's two on one beat as the arch's rows:
// stepped once a frame from the model, so a ship's bars beat alike in the target's card, over the target and in the list, and looking
// away and back starts nothing anew. Whose a bar is: a ship's (LowKey), or one of the panels' own (kLowTarget: a target with no id;
// kLowProtected: the protected ship's hull)
constexpr uint64_t kLowTarget = uint64_t{1} << 40, kLowProtected = uint64_t{1} << 41 | 1;
inline uint64_t LowKey(uint32_t ship, bool hull, uint64_t none = 0) { return ship ? uint64_t{ship} << 1 | (hull ? 1 : 0) : none ? none | (hull ? 1 : 0) : 0; }
struct LowBars
{
    static constexpr int kMost = 64;
    void Step(const Model& m, const LifeNow& life);
    bool Low(uint64_t bar) const { return Of(bar) != nullptr; } // (with something left to beat in)
    float Light(uint64_t bar) const;

  private:
    struct One
    {
        uint64_t ship = 0; // (LowKey with no hull in it; 0: free)
        double seen = -1e300;
        hud2bars::LowBar at[2]; // (the shield's, the hull's)
        hud2bars::BandHits hits[2];
        hud2bars::LowBeat beat;
        float rate = 0;
    } who[kMost]; // (the ones with a low bar alone)
    double t = -1e300;
    bool flies = false, still = false, atOnce = false;
    float fx = 1;
    const One* Of(uint64_t bar) const;
    void Ship(uint64_t shield, float shieldShare, float hullShare, float dt); // (its shield's key; a share under 0: not known now)
};
// the frame's moment, the same for every element
struct LifeNow
{
    float W = 1, H = 1; // the screen
    double life = 0;    // LifeCarry::life
    float scale = 0;    // where on the scale it stands, and how strong that is
    LifeForce force{};
    bool moves = false; // anything may move (the motion is on): the calm life, a sweep, a kick
    bool still = false; // nothing even fades (the motion is off)
    double before = -1e300; // the clock of the frame right before this one, however long that took (none: it took another's place, none was drawn for a
                            // while, or it stands at once: Frame::Arrive, Rested, AtOnce). A carry that did not look at that moment has nothing to compare with
    LifeHabit own;      // the look's own calm motion as much as it counts now: whole up to a calm cruise, none from a fight on
    float edge = 0;     // Dark Mode: the share its one line stands at (h2_paint.h Look::edge), which a hit brings whole; 0: none
    // THE FLASHES' SHARE: the setting Hit effects (Given::flashes, read here alone: LifeStep; OW 1814 "Yes, calm the HUD
    // too"): 1 Full, as approved; 0.5 Soft, every flash at half its light; 0 Off, none - what stands without them stays. Every
    // flash of the HUD takes it from here: Flash below, the panels' hit red (heat), the list's rows, the threat display's hit
    // and launch, the arch's break, alarm and heat (h2_archrim.h RimFx). The motion settings do not change with it
    float fx = 1;
    // a flash's light `age` s after it came (under 0: none), 1 .. 0, times fx; with the motion off a plain light for half its time
    float Flash(float age, const FlashForm& f) const
    {
        if (!(age >= 0) || age >= f.back)
            return 0;
        if (still)
            return (age < f.back / 2 ? 0.7f : 0.0f) * fx;
        const float x = age > f.hold ? (age - f.hold) / (f.back - f.hold) : 0.0f;
        return (1 - x * x * (3 - 2 * x)) * fx;
    }
    int n = 1;          // what is worn: worn[0], and worn[i] coming in over it
    struct Worn
    {
        LifeWear wear;
        LifeField field;
        LifeFront front;
    } worn[kLifeWorn];
    float wheelTurn = 0, wheelSat = 0; // the autopilot's wheel: its turn, its strength of colour
    float good = 0;                    // something good: its share, its front, how far it keeps to the ship
    LifeFront goodFront;
    float goodNear = 0;
    LifeField goodField;
    float heat = 0; // a hit's flash: how far toward `alarm`, and its front
    LifeFront heatFront;
    Light alarm;
    // THE GLITCHING (OW 903, 1088, 1679 "Between the two", 1739): how broken the HUD's picture is, 0 whole, 1 the fire's most, up to
    // 1.5 a blow's. Under heavy fire each hit tears every panel for two pictures, as strong as what was lost of late, and it stands
    // whole again before the next: it can be read, and it stops with the last hit (OW 1095). More, and for longer, as the shield
    // breaks, a weapon or the shield generator is destroyed: never more than three torn pictures in a row. Full motion alone, at the
    // flashes' share. In each picture (`tick`: a number of its own) strips of a panel slip sideways, its outline with them, red and
    // blue beside their words; the panel's place never (h2_grow.cpp Frame::Grow). Its light is crossed by a dark and a bright line and
    // at times drops (WriteLife). Never the crosshair and the block under it (LifeBox::whole)
    float glitch = 0;
    bool blow = false;  // ... a great loss' (the shield's break, a weapon, the generator), not the fire's: the arch tears too
    bool drops = false; // ... the light of some drops in this picture
    int tick = 0, picture = 0; // (`picture`: how many came before it of this hit or blow)
    float weaponFlash = 0; // the weapons box's white as a weapon of it is destroyed (OW 1739)
    double weaponAt = -1e300;       // ... when that was (the model's clock)
    const ArchBeat* arch = nullptr; // the arch's beat in this frame: its low rows, its full ones, SHIELDS DOWN's blink
    float Chance(int id, int k) const; // a number 0..1 of this picture's own, for the element `id`
};
// an element's box (px), u the panels' unit, `phase` its own place in the calm life (any whole number), `even` how far its
// lines' light is evened toward full, their colour kept: no wave whitens them (h2_elements.h ElementDef::even)
struct LifeBox
{
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0, u = 1;
    int phase = 0;
    float even = 0;
    float flash = 0; // white over all of it (LifeNow::weaponFlash, the weapons box's alone)
    float wheel = 0; // the autopilot's wheel on it whatever the ship does, this many times across it (the goals' panel: OW 1289)
    bool whole = false; // the glitching leaves it alone (the crosshair and its block: the aim is never in doubt)
    // ONE LIGHT OVER A PANEL AND ITS DRAWER (OW 2610, 2611 "our one behavior"): the box is the panel as it is drawn now, its drawer
    // with it, on its way too; the element is `own` of it (px), where its sheet lies, lit as that place of the whole
    bool part = false;
    float own[4] = {};
};
// the moment from the model's clock, situation, autopilot and good event; `ends`: each situation's two frame colours in this
// house; `heat`, `alarm`: a hit's flash; `hectic`: how hectic the flight is, 0..1 (h2_hectic.h Hectic::now); `edges`: how long and how
// fast a new warning's outline beats (the arch's beat goes with its plate's; none: there is no such beat); `own`: the look's own calm
// motion (h2_house.h HabitFor)
struct EdgesLook;
void LifeStep(const Model& m, const uint32_t (&ends)[kSits][2], float heat, uint32_t alarm, float hectic, LifeCarry& c, LifeNow& now, const EdgesLook* edges = nullptr,
              const LifeHabit& own = LifeHabit(), float edge = 0);
// the light at n points of an element (a multiple of 4; every array that long), planar: what its lines, its body and its own
// colours (grey) take
struct LifeOut
{
    float *line[3], *glass[3], *own;
};
void LifeLight(const LifeNow& now, const LifeBox& box, const float* x, const float* y, int n, const LifeOut& out);
// the situation's two colours for what an element paints outside the light layers (pictures, words): as the waves stand at
// its middle, in quarters of the way (so at most that often painted again). `ends` as LifeStep's
void LifeEnds(const LifeNow& now, const uint32_t (&ends)[kSits][2], const LifeBox& box, uint32_t (&out)[2]);
// the element's sheet (id) for this moment; false: the map has no room for it
bool WriteLife(LightMap& map, int id, const LifeBox& box, const LifeNow& now);
// the fringe beside its outlines (h2_paint.cpp PanelOutline), its sheet `id`: kLightLine the strip left of a line, paler,
// kLightGlass the one right of it; red and blue while the autopilot flies; its light swells every 5 s of the life's clock
bool WriteFringe(LightMap& map, int id, const LifeBox& box, const LifeNow& now);
} // namespace h2
