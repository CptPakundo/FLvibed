// HUD 2's subtitles (the maintainer, 12 Dec 2026: 17:15 "Subtitles are a thing of their own - they can come without a background
// box or with one. The default is with no background box at all. ... we can still use the HoloHUD design language for them in
// terms of how they're rendered and how they look"; 18:06 "Yes, build it" on the design study's clip; 19:00 "With the new HUD"):
// the element `subs` (kElSubs, h2_elements.cpp) draws Model::subs - the lines the Subtitles module laid out, at its places and
// size (core\ui\subsbox.h; the game's fill h2_subsfill.h) - in HUD 2's look: the role ListRow's voice (the spoken line's,
// h2_edges_talk.cpp SayIn), the look's white and its stroke and glow, the speaker's "Name:" in their colour, the light coming
// by TalkIn and going by TalkOut (h2_comm.h: the spoken line's motion); bare by default, in the house's panel with the box
// setting. The bench's design study draws with the same function (tools\bench\flight\subtitle_study.cpp): one drawer.
// The spoken word (the module's word pop, its timing: SubRow::lit) brightens, never grows (OW 13 Dec 00:29 "Brighten only").
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_life.h"
#include "h2_model.h"
#include "h2_paint.h"

namespace h2
{
// a spoken word at full light: its letters this share of the way to pure white, the light behind it this strong, reaching this
// share of the text's size past its ends (twice that over and under its middle)
constexpr float kSubLitWhite = 0.5f, kSubLitGlow = 0.45f, kSubLitReach = 0.35f;
// ... its light full out to this share of its radii (SoftOval's core), drawn with this many sides; with the motion off lit plainly
// while its strength is at least kSubLitPlain (LifeNow::still: nothing fades)
constexpr float kSubLitCore = 0.4f, kSubLitPlain = 0.5f;
constexpr int kSubLitSides = 16;
// a line's light now: up by TalkIn while it stands, down by TalkOut from when it began to go (0: not drawn)
float SubLight(const SubLine& l, const LifeNow& life);
// a spoken word's light now, in sixteenths: the module's strength, times the flashes' share (Hit effects Soft half, Off none:
// LifeNow::fx, the rule for every flash of the HUD); with the motion off lit plainly while spoken (nothing fades)
float SubWordLight(const SubLit& w, const LifeNow& life);
// one line drawn by `p` at the light `a` (0..1), `u` the panels' unit: its rows centred on l.x, each at its own middle; with
// `box` the house's panel round the block (the spoken line's inset over and under it, 0.6 of the text's size at the sides),
// at the line's light; its spoken words brightened by `life` (SubWordLight)
void PaintSubLine(Painter& p, const SubLine& l, float a, float u, bool box, const LifeNow& life);
} // namespace h2
