// An item's own picture from the install, as HUD 2 hands it to its painter (the maintainer, 2 Dec: "iconography from the
// game files. This is something that could also change with mods"): a good's item_icon is a flat model
// (DATA\EQUIPMENT\MODELS\COMMODITIES\NN_ICONS\*.3db, docs\game\engine.md), its material's texture the picture the game's
// dealer lists show. Decoded from the model file's bytes and cut to the square holding the thing itself, off the lit ground
// and the shadow it was rendered on (a HUD's small icon showed them as smudges) and off what of them it encloses (a ring's
// hole); a photograph, which has no ground, whole. In its own colours with its alpha (none off
// the thing), lifted so its brightest parts are near white (its 98th percentile to 0.95, x 2.5 at most). Round it lies room
// for what the painter draws outside the thing (h2_itemlook.h), its colours carried two texels out of it (a texel half in it
// is drawn in its colour, not in the dark of nothing). Pure: no file opened, no game call. Read through
// modules\hud\src\h2_picread.h Item, by the game and the bench alike, on a worker.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace itemicon
{
// The most texels a side the HUD is given: the largest of the game's own pictures (its commodities' photographs), and more
// than it draws one at on 2160 lines (a dealer card's, 69 u of a page whose 620 u the screen holds: 240 px). A larger file's
// is scaled down to it before anything else is done with it. One over kAbsurd a side is no list's picture: refused undecoded
constexpr int kMost = 256, kAbsurd = 2048;
// the room round a picture `side` texels a side, each way; and the side of the largest with it
constexpr int RoomOf(int side) { return side / 6 + 2; }
constexpr int kMostWhole = kMost + 2 * RoomOf(kMost);

struct Square
{
    int n = 0;                  // its side, px, the room round the picture with it (0: not read, why in `said`)
    int inner = 0;              // the picture's own side, in its middle
    std::vector<uint32_t> argb; // top-down 0xAARRGGBB, the colours not multiplied by the alpha
    std::string said;           // what was read, or why not
};
bool Make(const std::vector<uint8_t>& file, Square& out);
} // namespace itemicon
