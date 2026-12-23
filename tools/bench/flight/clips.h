// `flbench core`'s runs of frames: the stand-in's clip, a timeline's clip, a game trace replayed. Each builds its frames in turn on
// one frame (its blocks and carries kept, as the game builds them) and writes them into a folder. 0, else the command's exit
// code and `why`; `report` gets its lines.
#pragma once
#include "draw.h"

#include <climits>
#include <string>
#include <vector>

namespace flight
{
// where a clip goes: --film <file.mp4>, 60 pictures a second (../film.h), and, only when a folder is named, a PNG a frame into it.
// Its .tsv (a line a frame) stands in the folder, else beside the film
struct ClipTo
{
    std::string folder, film;
};
// --standin-clip <s>[,<fps>] --film <file.mp4> | --standin-out <folder> [--standin-hide <from>,<to>]
struct StandClip
{
    float secs = 0, fps = 30;
    float hide0 = -1, hide1 = -1; // seconds after the edge with nothing standing (a faked calm hide), then shown again
    ClipTo out;
};
int StandInClip(const Scene& s, const Host& host, const Drawn& d, const Behind& behind, const StandClip& c, std::string& report, std::string& why);

// --middle-clip <timeline.tsv> --film <file.mp4> | --middle-out <folder>
int TimelineClip(const Scene& s, const Host& host, const Drawn& d, const Behind& behind, const std::string& file, const ClipTo& out, std::string& report,
                 std::string& why);

// --replay <trace_models.txt>: a game trace's frames (`hud2 core trace <n> models`: each model after its `# frame <k>` line, at its
// own size)
int ReadReplay(const std::string& file, std::vector<h2::Model>& frames, std::string& why);
struct Replay
{
    std::vector<int> png;       // --replay-png: these frames' pictures also written
    int from = 0, to = INT_MAX; // --replay-frames: only these pictured (every one still built)
    bool named = false;         // only the frames of `png` are pictured (--dock-page with shots; the rest still built)
    bool black = false;         // --replay-black: on black, not the colour field
    // --replay-over <folder>: the recorded game's own pictures of the same frames (f0000.png ..: `plate <k> on`, then `shot` a frame),
    // the HUD drawn over each into --out under the same name: one recorded fight under any look
    std::string over;
    bool refill = false; // --replay-refill: the check of the rules alone (ReplayRefill), no picture
};
int ReplayPictures(const std::vector<h2::Model>& frames, const Host& host, const Replay& r, const std::string& out, std::string& why);
// --replay-refill: the bench's model fill held to the game's own frames. Each frame of the trace with the facts of HUD 2's
// rules (h2_rules.h: the situation, the good, each warning's time held) taken back to what the game's fill leaves, filled again
// by the one call the game and every bench scene make, frame by frame on one carry, and each fact held to the frame's own: a
// differing fact fails (5), the first ten named. A trace from the HUD's start (`set hud_style 0`, the trace asked, `set hud_style 2`):
// the game's carries start there too. `report` gets the counts.
int ReplayRefill(const std::vector<h2::Model>& frames, std::string& report, std::string& why);
} // namespace flight
