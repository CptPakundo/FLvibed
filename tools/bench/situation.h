// FLvibed design bench - HUD 2's input made from nothing (the maintainer, 27 Nov 2026: "the bench makes up the ship's
// situation itself (shield, targets, speed...) and runs HUD 2's own drawing code on it"). A situation is one of the game's own
// debug states (`hud2 sim <name>`: modules\hud\src\hud2_simfill.h, the fill the game's Simulate runs) with the frame's inputs a
// game in flight would give it: in space, the pad as the input, the preset's own bindings, the settings at their defaults,
// hud_size Normal resolved at the height drawn. The made set (madeset.h, `flbench made`) runs its cases through it. Pure
// (tests\unit\bench_situation_test.cpp): no file, no font, no game. The flight HUD drawn from nothing is `flbench core`.
#pragma once
#include "../../modules/hud/src/hud2_frame.h"
#include "../../modules/hud/src/hud2_sim.h"
#include "../../modules/hud/src/hud2_simfill.h"
#include "../../core/game/hudsize.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace benchsit
{
struct Situation
{
    const char* sim; // the game's debug state it fills (hud2_sim.h kNames)
    bool combat;     // the fight rule's flag the game reads live (hud2_data.cpp g_combat: hostiles near); a fill that sets it wins
};

// The settings at their defaults (uiopt / hudrows' initial values are the settings' defaults), the pad family Xbox,
// hud_size Normal resolved at the height H as the game's frame resolves it (core\game\hudsize.h; Automatic is the
// machine's answer, Normal a desktop's).
inline hud2::PartsIn DefaultParts(int H)
{
    hud2::PartsIn p;
    p.size.deck = false;
    p.size.baseK = hudsize::BaseK(hudsize::Normal, static_cast<float>(H));
    p.size.floorH = hudsize::FloorH(hudsize::Normal, static_cast<float>(H));
    return p;
}

// The frame's and the pass's inputs, as core's frame and hud2.cpp Update / Render would give them in flight: in space,
// the pad the input (the context line in the pad's form: no keymap is made up), the preset's effective bindings, HUD 2
// wanted as hud_style says, the cursor at the centre, nothing over the HUD.
inline void MakeInputs(const Situation& s, int W, int H, const hud2::PartsIn& parts, hud2::FrameIn& in, hud2::DrawIn& draw)
{
    in = hud2::FrameIn();
    in.dt = 1.0f / 60;
    in.ctx.space = true;
    in.ctx.pad = true;
    in.ctx.table = presets::Effective(parts.opt.padPreset, parts.opt.weaponGroups);
    in.parts = parts;
    in.want = parts.opt.hudStyle != 0;
    in.built = true;
    in.combat = s.combat;
    in.screenW = W, in.screenH = H;
    in.mouseX = W / 2, in.mouseY = H / 2;
    draw = hud2::DrawIn();
    draw.parts = parts;
    draw.combat = s.combat;
}

// One frame's model refresh, at `t` seconds of a run (the game: hud2.cpp Update between StepStart and Step - Simulate every
// frame, the state's wake, what the frame reads after it). `st.sim` is the caller's (the situation's sim, as the game's
// `hud2 sim` sets it). `h` the fill's host (hud2_simfill.h Hooks; madeset.h's: the pad's or the keyboard's form).
template <class Hooks>
void FillFrameWith(Hooks& h, const Situation& s, double t, int W, int H, hud2::FrameIn& in, hud2::FrameState& st)
{
    h.combat = s.combat;
    h.W = st.L.W > 0 ? st.L.W : static_cast<float>(W), h.H = st.L.H > 0 ? st.L.H : static_cast<float>(H);
    hud2::SimFill(st.m, s.sim, h);
    st.wakeTrig |= hud2sim::Wake(s.sim);
    in.built = true, in.combat = h.combat;
    in.targetId = st.m.target ? st.m.targetId : 0;
    // the frame's reticle facts as the game's ReticleFrame makes them of this model (hud2_simfill.h ReticleOf), flying with no
    // ship read (its archetypes, capacities and counts unknown) and a fresh carry each frame: no event (a fall, a use, a
    // shot) is made. The threat facts stay unread (not flying): a situation has no objects round the ship.
    reticlerules::HudIn ri;
    hud2::ReticleOf(st.m, ri);
    ri.flying = true, ri.now = t;
    reticlerules::Carry carry;
    reticlerules::Step(carry, ri, reticlerules::Mounts(), in.reticle);
}

// `flbench sheet` (sheet.cpp): looks x arch states x sizes as one labelled sheet cropped to the arch, and the motion
// states as clips (ffmpeg on PATH, else their frames and a contact strip), every picture drawn by `flbench core`
int SheetMain(int argc, char** argv, const std::string& root);
// `flbench motifs --install <game folder> [--picture <png or bmp>]... [--cells <L>x<H>x<stroke>,...] [--lean <k>]`
// (situation.cpp): the rules for a picture nobody has seen (core\game\screens\motif_trace.h Trace::form, Lay), run over
// every picture the install's shield generators and ships give the arch's cells, and over each picture file named: one
// line a picture (its trace, its form with the measures), then one a cell size (the cell's inside in px and its least
// stroke: what is drawn there - shapes, along the cell, the glow and why - with the legibility measures).
int MotifsMain(int argc, char** argv);
} // namespace benchsit
