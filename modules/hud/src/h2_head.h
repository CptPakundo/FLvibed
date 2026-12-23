// The head of who speaks to the player, for HUD 2's own drawing of it (h2\h2_comm.h): the game draws its live head into a
// texture of ours (core\game\commwin.h DrawHead inside core\game\render_picture.h), so nothing of the game's comm window is
// on the screen - the window itself is hidden whole (hud2.cpp kCarried "comm") and goes on ticking its voice and its head.
// Nothing is made, drawn or kept up to date while nobody speaks. Game thread only.
// The game's own draw, and no model of ours, because he chose it: C1, its head and its plate (decided.tsv comm.look.*).
#pragma once
#include "h2/h2_comm.h"
#include "h2/h2_model.h"

#include <string>

namespace h2head
{
// The head's facts in `m.comm`: it stands while the game's window shows a live head and, the game closing that with the
// voice, fades away as it last was (h2_comm.h HeadLight) whether its words still stand or not; `on` false: none.
void Fill(h2::Model& m, bool on);
// The head `px` pixels square in the look's form, as a texture for the frame about to be drawn (inside the game's scene);
// null and `why`: none; null and no `why`: one fading away whose picture is gone (no fault).
// `whose`: who it is of (h2_frame.h ElementOut::whose): another one's is made in the place of the one asked for longest ago, so the
// ones on their way out are kept as they were.
void* Draw(void* device, int px, const h2::HeadLook& k, uint64_t whose, std::string& why);
// ... as it was last made (null: no picture of this one is kept): a head on its way out keeps the face it had, whoever the game's window
// shows by then.
void* Last(uint64_t whose);
// Nobody speaks any more (the flight is over, a load): no head fades into the next flight.
void Forget();
// Its textures given back (HUD 2 leaving).
void GiveBack();
// One line for `hud2 core status`: the head's state, what it cost.
std::string Status();
} // namespace h2head
