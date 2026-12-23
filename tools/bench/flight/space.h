// THE SCREEN SPACE GATE of `flbench core` (the maintainer: "Screen space is sacred", "be considerate of its other elements",
// docs\OWNER_WORDS.md 1172-1173): what the flight HUD's shown parts cover of the screen together, held under a limit, and no
// panel over another (OW 2530), no part over the subtitles' block, the typing block or the notice. Judged in every flight scene by draw.h Judged, so by the
// single command and by --decisions (lane.ps1 verify) alike.
#pragma once
#include "../../../modules/hud/src/h2/h2_frame.h"

#include <algorithm>
#include <string>

namespace flight
{
// THE CEILINGS: a share of the screen for what the flight shows (kStates), a HUD size (given.hud_size: Small, Normal, Large) and a shape of screen. Each
// is the MEASURE of the fullest stored scene of its kind (scenes.tsv), rounded up to the next whole percent (the maintainer, OW 2570: "the nearest
// integer that is greater or equal to the size with the scope"), and no more: a frame past its own fails. What has one of its own, by their words: the
// threat scope while it stands open in the contact list's panel (OW 2566), LB held, every panel's drawer open (OW 2579), the Steam Deck's 1280x800
// (OW 2802); three targets at the least at Large and pilots' names whole (OW 2785, 2789, 2794); who speaks over the mouse's own panels (23 Dec 2026: no
// scene had judged it). RAISED on 23 Dec 2026 for the one size of a button's sign, its word and picture with it (06:52: "If this means increasing HUD
// size limits due to some panels increasing in size, so be it."; 08:01: "C"), at 1920x1080 from, Small / Normal / Large:
//   nothing of that kind 16.1 / 18.9 / 26.0; the scope 20 / 23 / 29; LB held 20 / 24 / 32; both 23 / 28 / 36
enum State : int
{
    kAtRest,     // the fullest: the weapon groups' editor with ten guns, the fight with the mouse's own panels
    kScopeOpen,
    kSpoken,     // ... with a line spoken to the player
    kSpokenScope,
    kLbHeld,     // ... someone speaking too (OW 2578)
    kLbScope,
    kStates
};
constexpr const char* kStateSaid[kStates] = {"", " with the threat scope open", " while someone speaks", " with the threat scope open while someone speaks", " with LB held", " with LB held and the threat scope open"};
struct Shape
{
    int W, H;
};
constexpr Shape kShapes[] = {{1920, 1080}, {1280, 800}, {800, 600}, {1280, 1024}};
constexpr int kMostPc[kStates][3][4] = {
    {{18, 20, 23, 25}, {21, 23, 27, 29}, {31, 34, 40, 43}},
    {{22, 24, 29, 31}, {25, 28, 33, 36}, {34, 37, 45, 48}},
    {{19, 21, 25, 27}, {23, 26, 30, 33}, {32, 35, 42, 45}},
    {{24, 26, 32, 33}, {27, 31, 36, 39}, {36, 39, 48, 50}},
    {{23, 25, 28, 30}, {26, 28, 32, 35}, {36, 39, 44, 46}},
    {{26, 29, 33, 35}, {30, 32, 37, 40}, {40, 43, 50, 52}},
};
// WHOSE CEILING A SCREEN TAKES: its own, or that of a screen of its shape which draws the base itself. Every larger one shows that picture x s
// (h2_onebase.h), so it covers the same share: 3840x2160's is 1920x1080's. A figure measured under the base is its own screen's alone (800x600's arch
// is a little smaller: another 4:3 screen covers up to 0.3 points more): any other screen is judged by the strictest, in squares of the screen's
// height - the HUD is sized by it
constexpr bool SameShape(const Shape& c, int W, int H) { return (c.W == W && c.H == H) || (c.W * H == W * c.H && c.H >= h2::kOneBaseH && H >= c.H); }
inline double Ceiling(State state, int hudSize, int W, int H)
{
    const int(&row)[4] = kMostPc[state][std::min(2, std::max(0, hudSize))];
    double least = 1e9;
    for (int i = 0; i < 4; ++i)
    {
        if (SameShape(kShapes[i], W, H))
            return row[i] / 100.0;
        least = std::min(least, row[i] / 100.0 * kShapes[i].W / kShapes[i].H);
    }
    return least * H / W;
}
struct Space
{
    bool judged = false; // (a flight's frame; a docked page is a window, not the HUD)
    double share = 0;    // what the parts cover together, of the screen (0..1)
    double limit = 0;    // ... and the most they may at this size
    State state = {};    // whose ceiling that is
    std::string line;    // the report's
};
// THE TARGET'S WORDS - its block over the bracket, its edge arrow's name and range - and those of every mark beside them (the travel kind), as drawn: each
// letter whole on the screen and on no outline that stands, a panel's or one that a mark of the whole screen draws for itself (the LB layer's
// chips, the goals). What breaks that goes into `problems`; a line for the report
std::string WordsOf(const h2::Frame& fr, int W, int H, std::string& problems);
// The frame's share and crossings; what breaks a rule goes into `problems`.
Space SpaceOf(const h2::Frame& fr, const h2::Model& m, int W, int H, std::string& problems);
} // namespace flight
