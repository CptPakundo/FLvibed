// The holographic reticle's own reads of the game (GitHub 86): what HUD 2's model does not read, once a frame in flight.
// The rest of the facts come from HUD 2's frame (reticle_rules.h HudIn); the rules make the model (reticle_model.h).
#pragma once
#include "reticle_rules.h"

namespace reticlescreen
{
// The player ship's gun-class weapons in its own order (space::PlayerWeapons, the frame's memo), its mine and
// countermeasure droppers (space::PlayerDroppers) and the engine and thruster mounted (ai::MountedArch). False, with
// `out.ok` false and nothing listed, when not in space; an engine or thruster that cannot be read stays 0.
bool Read(reticlerules::Mounts& out);
} // namespace reticlescreen
