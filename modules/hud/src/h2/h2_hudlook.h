// HUD 2's whole-HUD look: the frame's colour of the moment, as the maintainer decided it in the colour review of 9 Dec 2026
// (docs\OWNER_WORDS.md, cards 1 and 2 of 11:14 and 11:23; lane_scratch\hudlang\contenders.md sections 2-3 R1-R5):
// - a threat with no fight (a hostile near or targeted, a missile, the shields down: the situation rule's danger,
//   h2_situation.h) turns the panels' frames AND the arch's rim orange together ("Orange for every threat"); a fight the
//   fight's red; the warning itself is the alarm red (the edges' look, h2_edges.h);
// - the arch's rim wears the situation's colour with every panel ("Same as every panel");
// - each hit flashes the panels briefly, body and outline; only the arch holds the heat, longer after strong hits ("Panels
//   flash, arch holds": the rim's own approved clock, h2_arch.cpp RimWake, OW 1285 / 1290 / 1303; the panels' flash the colour
//   model's time, flashHold then flashOut);
// - back to calm at once ("At once, no hold": the rule holds no danger); the colours cross the screen as waves, up and down
//   (10 Dec 21:32, h2_life.h);
// - while cruise is disrupted the arch's rim cycles quickly between the colour of the player ship's own cruise-engine effect
//   and the alarm red (his design, card 2: "a quick cycle flash between the ship's cruise engines VFX and red. Contextual, and
//   still acts as an alarm. The warning is alarm red as usual."): disruptHz cycles a second, drawn in the rim's own slot
//   (h2_arch.cpp), the colour from CruiseToneOf.
// The game and the bench hand it in always (FrameIn::hud): decided, so it has no file and no switch.
// THE COST (the maintainer's rule of 3 Dec: fewest draws, static chrome in the GPU's buffers, only changed words sent again):
// the frame's colour is the situation's, set into the frame's look AFTER the house and the situation (HudTint). What glows in
// it is painted white and takes it from the light map (h2_light.h, its writer h2_life.h): a situation's colour, a hit's red
// and every moving light cost a few kilobytes of texels, no vertex and no draw. Every block is keyed on the situation's
// colours only when its painter asked for one (h2_frame.cpp; Painter::usedSit): ink and lines outside the light layers.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_house.h"
#include "h2_paint.h"

#include <string>
#include <vector>

namespace h2
{
struct Model;
struct Patterns;

// the look's numbers
constexpr float kHudFlashHold = 0.5f, kHudFlashOut = 1.0f; // a hit's flash on the panels (s; the colour model's, [P])
constexpr float kHudDisruptHz = 2.0f;                     // the rim's cycles a second while cruise is disrupted ([P]: an alarm,
                                                          // not a strobe - each colour held 0.2 s with 0.05 s eases)
// The cruise colour when no engine effect gives one (no engine mounted, the looks worker has not answered yet, the effect
// gives no light): the house's own travel colour (the situation "travel"'s frame: the colour model's cyan for moving fast,
// docs\design\hud2_presets.md "Colour model"), set by HudTint. Not the arch finish's DISRUPTED magenta (OW 1234): that is the
// word's and the run-down's (h2_arch12.cpp), which keep it.

struct HudLook
{
    float flashHold = kHudFlashHold, flashOut = kHudFlashOut;
    float disruptHz = kHudDisruptHz;
};

// what a frame carries to the next: the hits' clock (reticle_view.cpp RimHit's: the recent loss, its strength, the last
// hit's moment) and the situation the frames wear
struct HudClock
{
    double t = -1e300, lastHit = -1e300;
    int sit = -1; // the situation the frames wear (-1: none yet)
    float loss = 0, k = 0;
};
// what HudTint drew (the report's line)
struct HudNow
{
    int sit = 0;         // the situation whose colour the frames wear
    float panelHeat = 0; // the panels' hit flash (1 .. 0): how far their light stands toward the alarm red (h2_life.h)
    float since = -1;    // seconds since the last hit (-1: none)
};
// the frame's colours of the moment into `k` (a look made by LookFor for the given's house and situation): the frame family
// the panels' colour, kFamCalm the arch rim's (the situation's, both: the rim's own heat is the arch's, h2_arch.cpp),
// Look::glow the house's calm; the panels' flash into `now` (panelHeat: laid into their light, h2_life.h).
// `sitEnds`: each situation's frame ends in this house (LookFor's). `cruise`: the ship's cruise colour (CruiseToneOf; 0 none:
// the house's travel colour) into Look::cruise.
void HudTint(const HudLook& h, const Model& m, const uint32_t (&sitEnds)[kSits][2], uint32_t cruise, HudClock& c, Look& k, HudNow* now);
// the red the panels flash toward (h2_paint.h kAlarmRed)
uint32_t HudFlashRgb();
// the look's bytes for a block's key
uint64_t HudLookKey(const HudLook& h);

// The rim's mix while cruise is disrupted, `since` s after the disruption began: 1 the alarm red .. 0 the cruise colour,
// starting red (the onset's red flash, "if it flashes red, that's for ... getting disrupted", OW 623); each cycle holds each
// colour 40 % of the cycle and eases 10 % between (a flash, not a blink); quantised to eighths (the rim's slot re-made a few times a cycle,
// never every frame). < 0: none (no disruption, `since` < 0, or hz 0).
float DisruptMix(float hz, float since);
// The player ship's cruise colour (0xRRGGBB) from the meters' patterns (h2_pattern.h: the engine's cruise effect,
// trail_effect_player else flame_effect, read from its .ale at the cruise state - docs\game\combat.md "From a ship's own
// entries to its effects' .ale files"): the cruise state's ramp if lit, else the charge state's, else the flame at full
// throttle; of the ramp the most saturated of its five colours (the head may be lifted toward white by the readability
// rules). None: `fallback`. `from` (optional): which step gave it, a literal.
uint32_t CruiseToneOf(const Patterns* p, uint32_t fallback, const char** from = nullptr);
// The red a cruise colour cycles against while disrupted: `alarm`, or `alarm` at half its brightness when the two are too
// close to read as a cycle - hues under kDisruptHueGap degrees apart AND their lightness (Rec. 709 luma of the 8-bit values,
// 0..1) under kDisruptLumaGap apart (C706's cruise pink #FF8DBB against kAlarmRed: 32 degrees, 0.26 - too close; C702's
// yellow #FFEF3A: 47 degrees - apart)
constexpr float kDisruptHueGap = 45.0f, kDisruptLumaGap = 0.35f;
uint32_t DisruptPartner(uint32_t cruise, uint32_t alarm);
} // namespace h2
