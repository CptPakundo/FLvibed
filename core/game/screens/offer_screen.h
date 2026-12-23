// FLvibed - who stands behind the bar's offer dialog (the game's ScriptSequence_OfferDialog). Its words and its answers are read and pressed
// as every question box's (dialog_screen.h): each answer a click on the game's own button, whose handler 0x4A6590 ends in the game's
// MissionResponse with the game's multiplayer gate.
#pragma once
#include "common.h"
#include "offer_model.h"

namespace offerscreen
{
// Read afresh; all empty: no one talks to the player.
Giver Who();
} // namespace offerscreen
