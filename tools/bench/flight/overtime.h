// The flight HUD held to the rules over time (sequence.h: T1 too short, T3 a jump with no event, T4 never settles; T5, how fast a
// thing flashes, told with no limit) and to its cues, for the decisions' check (decisions.cpp): every stored scene with nothing but
// its clock moving, and the clips of the folder's clips.tsv. No picture.
// WHAT IT SEES: each element's box and its press boxes (a list's rows, a page's tabs and buttons), shown or not, and that one shown
// comes to its whole light (stuck_dim; not one asleep in calm, nor the share the whole HUD's coming or a window over it takes). Not
// a part that moves inside a box it fills, nor the marks of an element whose box is the whole screen: a still's checks have those.
// A CUE is a light that must come and go by itself: so many times in so many seconds, in a place inside its element's box.
#pragma once
#include "draw.h"

#include "../h2timeline.h"

#include <string>
#include <vector>

namespace flight
{
// `<name> <element> x0,y0,x1,y1 red|light <from>-<to> <times>`: the place in shares of the element's box, the seconds of the clip,
// the fewest times it must light up there: a proof that the cue is there, never a limit on its rate. `light`: how bright the place
// is; `red`: how much redder than anything else
struct Cue
{
    std::string name, element;
    float box[4] = {0, 0, 1, 1};
    bool red = false;
    double from = 0, to = 0;
    int least = 1;
};
bool ReadCue(const std::string& text, Cue& cue, std::string& why);

// what one run of frames came to: what is wrong, the cues' lines, its dearest frame
struct Played
{
    std::string problems, told, cost;
    size_t frames = 0, sent = 0; // (the most sent by one frame after the first second: kSettled)
};
// A FRAME'S BUILD TIME (ms): the quickest of a run's frames is never slower. No speed goal (HUD 2's is a small part of it, read in the game): what only work that
// grows out of hand comes to on any PC, busy or not - the navigation line to a waypoint 60 km off took 900 ms, and no count of what a frame sends told it
constexpr double kBuildMostMs = 10;
constexpr float kHeldS = 3.5f, kHeldFps = 30; // a scene held: past the settle window (sequence.h settleSec) and a second on
// the scene's frames over `line` (no key: the scene held) at W x H. 0, else flbench core's exit code and `why`. `dim`: a made-up
// fault, this element held at a twentieth of its light (DimSelfTest)
int Play(const Scene& s, const Host& host, const benchtimeline::Timeline& line, int W, int H, const std::vector<Cue>& cues, Played& out, std::string& why,
         const char* dim = nullptr);
// stuck_dim's own proof: the scene held with its arch dim fails by that rule, and as it is it does not. Empty, else what went wrong
std::string DimSelfTest(const Scene& s, const Host& host, int W, int H);
} // namespace flight
