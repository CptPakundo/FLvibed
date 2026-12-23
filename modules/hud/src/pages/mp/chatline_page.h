// FLvibed - the chat line's look in HUD 2 (audit 185_ U5; the maintainer's card 5, 18 Nov 2026, sheet 5, answers C and D): one plate at the
// bottom left, in flight and docked, single player (the console's line) and multiplayer: the recipient as a chip in the game's own word,
// the text with its caret, the count against the game's limit, and on the keyboard the keys' row (ENTER sends, TAB changes the
// recipient - multiplayer only -, ESC closes); on the pad no keys' row (the on-screen keyboard shows its own prompts). The line itself
// stays the game's CTID, parked off the screen (its shell modules\hud\src\chatline.cpp): every key reaches it through the game's path.
//
// Over a page or the map (the maintainer, 18 Nov 2026: "move it where there are fewer obstacles that pose an overlap risk"; the pages keep
// their size) the line stands in the prompt lane: the layout sweep's items of every page and the map (tests\unit\pages_sweep_test.cpp,
// navmap_sweep_test.cpp, 15 sizes x 3 HUD sizes x pad / mouse) leave no place for the sheet's plate on all of them, and one band free on
// all: from under the pages' lowest content (0.889 H, repair's rows; the map's legend 0.895 H) to the lane's foot. On the pad the lane
// shows the on-screen keyboard's prompts (it owns the pad while the line is open); on the keyboard the line shares the lane with the
// page's and the map's mouse hints (the maintainer, 18 Nov 2026: "Keep the hints, find room"; core\game\promptfit.h Share, LaneSpan below).
#pragma once
#include "../page_view.h"

#include <algorithm>

namespace chatlinepage
{
constexpr float kLaneRowH = 0.053f; // the plate's height in the lane (of H): its top under the map's legend (0.895 H) and the pages' rows
// The plate's place (pixels) on a W x H screen. Not `lane`: the sheet's (1280x800: 38..726 x 660..746), by the height as HUD 2's panels
// size, shorter on the pad (no keys' row). `lane`: one row in the prompt lane, its foot on the lane's (`laneBottomH`, of H), from the
// deck's side margin (`side`, of W); on the keyboard as wide as the page between the margins (its keys at its right end), on the pad
// the sheet's width at most and no further than the screen's middle (the on-screen keyboard's prompts stand at the right).
struct Place
{
    float x0, y0, x1, y1;
};
inline Place PlaceOf(float W, float H, bool pad, bool lane, float side, float laneBottomH)
{
    Place p;
    if (!lane)
    {
        p.x0 = 0.0475f * H, p.x1 = p.x0 + 0.86f * H, p.y1 = H - 0.0675f * H;
        p.y0 = p.y1 - (pad ? 0.0700f : 0.1075f) * H;
        return p;
    }
    p.x0 = side * W, p.y1 = laneBottomH * H, p.y0 = p.y1 - kLaneRowH * H;
    p.x1 = pad ? p.x0 + std::min(0.86f * H, 0.5f * W - p.x0 - 0.01f * H) : W - side * W;
    return p;
}
// The keyboard's line beside a page's or the map's mouse hints (audit 185_ U5 STATE 6; the maintainer, 18 Nov 2026: "Keep the hints, find
// room"): the same row from `x0` to `x1` (core\game\promptfit.h Share's plan: the line at the lane's right end, the hints in the rest).
inline Place LaneSpan(float x0, float x1, float H, float laneBottomH)
{
    return {x0, laneBottomH * H - kLaneRowH * H, x1, laneBottomH * H};
}
// The plate's width in the lane (pixels) for model = mpchat::LineModel: the recipient's chip, the text's room, the count at the limit
// and, on the keyboard, its keys with their words (the text 0.25 H) or (`words` false) as keycaps alone (the text at its least, 0.06 H:
// chatline_view.cpp kTextRoom / kTextRoomLeast). `least` (Share step 5, the narrowest screens; with `words` false): no count and the
// recipient's chip at its least width (kChipLeast, its word cut to fit).
float Need(const void* model, float H, bool pad, bool words, bool least = false);
// The view (chatline_view.cpp): model = mpchat::LineModel; `in.pad` drops the keys; the plate stands in in.x0..x1 x in.top..bottom (the
// shell's PlaceOf / LaneSpan); `in.laneTaken`: the lane's form (one row, the keys at its right end; in.share.words false: keycaps
// alone; in.share.least: at its least). out.used = the plate's height.
void View(const page::ViewIn& in, const void* model, page::PageState& st, page::ViewOut& out);
} // namespace chatlinepage
