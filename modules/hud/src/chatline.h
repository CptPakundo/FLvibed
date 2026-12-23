// FLvibed - the chat line's shell in HUD 2 (audit 185_ U5): while the game's chat line CTID is open and drawn, its own box stands off the
// screen (moved by its own position property before the UI pass, put back when HUD 2 leaves) and HUD 2 draws the line's view
// (pages\mp\chatline_*) at the bottom left over the game's UI; the line keeps the text, the caret and every key (Enter sends through its
// own handler, Escape closes, console.dll's history and FLSharp's paste stay). Tab and Shift+Tab step the recipient by the game's own
// Up / Down functions (core\game\screens\mpchat_screen.cpp CycleRecipient), multiplayer only; in single player Tab stays the game's.
#pragma once
#include "pages/page_view.h"

#include <string>

namespace chatline
{
// Under the game's UI pass: the line's box parked while it is open.
void Under();
// Over the game's UI (the strip's pass, before the dialogs): the line's view; `pad` the pad owns the input (no keys' row).
void Draw(void* device, bool pad);
// HUD 2 draws the line this frame (it is open and its box parked).
bool Open();
// The line stands in the prompt lane this frame (open over a page, whose shell set the lane's floor: winplates::g_pageFloor, or over
// the full-screen map: navskin::FullShown). The audit 185_ U5 STATE 5's choice from the layout sweep's data: chatline_page.h.
bool TakesLane();
// No page and no map stands: the line is HUD 2's own, outside the lane - on the pad at the top of the typing block (core\ui\typeblock.h),
// on the keyboard the comm feed's band's last row (hud2::ChatLinePlace). The pad's keyboard asks it.
bool Block();
// The keyboard's lane shared with the open line (audit 185_ U5 STATE 6: "Keep the hints, find room"): what a page's or the map's
// shell hands its view (page_view.h ViewIn::share; `on` false while the line is closed or the pad owns the input) for the row from
// `left` to `right` (pixels, the lane's right limit: on the NeuroNet the strip's CLOSE's left); the view's plan back by SetPlan, the
// line drawn there this frame (Under forgets it).
page::ViewIn::LaneShare Share(float left, float right, bool pad);
void SetPlan(const page::ViewOut::LinePlan& plan, float right);
// A raw key: Tab / Shift+Tab on the open line in multiplayer; true: taken (its key-up too), the game never sees it.
bool Key(int vk, bool down);
// HUD 2 leaves (Leave, Shutdown, Fault): the line's box back where the game put it.
void GiveBack();
std::string Status();
} // namespace chatline
