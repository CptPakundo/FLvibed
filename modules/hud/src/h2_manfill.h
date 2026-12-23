// The maneuver row's facts (h2\h2_edges_model.h Maneuver) from the game's own bar (core\game\maneuverbar.h) and the autopilot's
// button on it (core\ui\views.h BarState), each frame the keyboard and mouse fly; and a press on one of them. With a controller
// there is no row, as HUD 2 always had it. A bar that does not read is noted (h2_game.h kManRead) and the game's own comes back.
#pragma once
#include "h2/h2_model.h"
#include "hud2_impl.h"

namespace h2manfill
{
// `hover`: which of the row's boxes is under the game's pointer (the last frame's, in drawing order; none of them: any other)
void Fill(const hud2::Model& m, int hover, h2::Model& out);
// The picture of one of the row's maneuvers (ai.h OpType, or h2::kManAutopilot) for who shows it elsewhere, by the row's own rule:
// the game's of its bar, read once; the autopilot's where its button is on the bar. Unknown: the bar is not made yet
void Picture(int op, h2::Fact<std::string>& f);
// h2\h2_input.h PerformManeuver's press: the game's button, or the autopilot's own
bool Press(void* ctx, int op);
} // namespace h2manfill
