// What may lie under HUD 2 on the bench (the maintainer, 9 Dec 2026: stored pictures "only ... for reference on demand, but never to
// build from them by default"; of a game plate with HUD 2 drawn over it: "This is still 'take old picture, edit it and paste new stuff
// on top' territory"). A design picture is the game's own frame with HUD 2 drawn in it by the game (`flbench scene`, or `frame` on a
// live world: tools\bench\world.cpp), so `--backdrop` takes nothing: every picture is refused there, and one is drawn over only when
// named as a reference on demand, `--reference <png>`, which the taker's report says. Taken by `flbench core` (h2core.cpp).
// Header-only, bench-only.
#pragma once
#include <string>

namespace backdropgate
{
// The one rule for a taker's two arguments: "" when the picture may be drawn over, else why not. `line` gets the report's line.
inline std::string Check(const std::string& backdrop, const std::string& reference, std::string& path, std::string& line)
{
    if (!backdrop.empty())
        return "--backdrop takes no picture: a design picture is the game's own frame with HUD 2 drawn in it (flbench scene; `frame` on "
               "a live world, tools\\bench\\world.cpp), nothing is pasted over a plate or a stored picture; a stored picture only as a "
               "reference on demand: --reference <png>";
    if (!reference.empty())
    {
        path = reference;
        line = "backdrop: REFERENCE " + reference + " (a stored picture named on demand, not today's game: never a base)";
        return "";
    }
    return path.clear(), line.clear(), "";
}
} // namespace backdropgate
