// A model drawn small: a threat's own model (a ship, a station, a weapons platform: core\game\shipshape.h reads the file) as a
// mark of some 18 to 50 px at its true attitude, for the threat sphere (OW 1655-1658: "the actual model of the threat object,
// be it solar or ship"; `flbench models` draws the sheet it is judged on: tools\bench\flight\models_sheet.cpp).
// One cell is the model seen along one line, baked once and drawn as one quad in the mark's colour: the texel's grey is the
// light (the quad's colour x it, so the dark edge is black under every colour), its alpha the shape. h2_modelpics.h holds a model's
// cells seen from all round, and draws them.
// How a mark this small says which way it points (an outline alone cannot: a ship seen from the front and from behind has the
// same one):
//   the light    lies along the ship: its nose bright, its tail dark, its back brighter than its belly, so a bright middle in a
//                dark body comes toward the eye and a dark one goes away;
//   the engines  are no part of the cell, drawn beside it where LightsOf says: a soft light at each while the tail can be seen, and
//                its trail fading out behind it. (A trail ended in a point read as a nose cone; a white light at the nose as an engine.)
// A solar has no nose: it is lit from above alone and has no engines (nothing is invented for it).
// Pure (BENCH_CORE): no game, no device, no clock; meant for a worker thread.
#pragma once
#include "game/shipshape.h"
#include "h2_paint.h"
#include "h2_sphere.h"

#include <cstdint>
#include <vector>

namespace h2
{
// a model's point (z back) as the eye sees it (x right, y down, z toward the eye): the axes' pictures once, then three
// products a point. Every picture of a model is made through it: the cells below, the target's wire lines (h2_wire.h)
struct Seen
{
    V3 ax, ay, az;
    explicit Seen(const Eye& e) : ax(SeenBy(e, {1, 0, 0})), ay(SeenBy(e, {0, 1, 0})), az(SeenBy(e, {0, 0, -1})) {}
    V3 At(const float p[3]) const
    {
        return {ax.x * p[0] + ay.x * p[1] + az.x * p[2], ax.y * p[0] + ay.y * p[1] + az.y * p[2], ax.z * p[0] + ay.z * p[1] + az.z * p[2]};
    }
};
// The model ready to be seen from any side: its box, its tail
struct CellModel
{
    const shipshape::Model* m = nullptr; // (the caller's, alive while this is used)
    float lo[3] = {}, hi[3] = {};
    float size = 0;      // the box's longest side
    float tail[3] = {};  // the middle of its hindmost points (a solar: its box's middle)
    float tailW = 0;     // the smaller side of their box
    bool ahead = false;  // it has a nose (a ship)
};
CellModel CellModelOf(const shipshape::Model& m, bool ship);

struct Cell
{
    int w = 0, h = 0;           // texels
    std::vector<uint32_t> argb; // grey x alpha
    P mid;                      // what of the model's frame as seen (m) stands in its middle
    P size;                     // the model in it (px)
    float px = 0, scale = 0;    // the mark's size; px a metre
};
// The cell of the model seen by `e` (h2_sphere.h Eye: the eye's yaw and pitch in the model's own frame), its longest side on the
// screen at most `px`: how large it is, nothing drawn yet; false: no triangle to draw
bool CellOf(const CellModel& cm, const Eye& e, float px, Cell& out);
// ... drawn in c.w x c.h (CellOf's, or another size a caller needs). False, nothing drawn: more work than kCellMost
bool BakeCell(const CellModel& cm, const Eye& e, Cell& c);
// What drawing it costs, in samples looked at: each triangle's box, and kTriWork for the triangle itself. Counted before any is drawn,
// so a mod's heaviest model costs its worker no more than the count. The most allowed is 50 ms here (2.2 ns a sample, 10 Dec 2026; a
// PC twenty times slower: half of archlook.h kStuckS); the heaviest of the installs' own needs a sixth of it at 2160 lines
// (`flbench models --every` says it)
constexpr double kTriWork = 16, kCellMost = 2e7;
double CellWork(const CellModel& cm, const Eye& e, const Cell& c);
int CellSide(float px); // a cell's side for so much of a model

// An engine in a view: where it stands from the cell's middle and how wide it is (px)
struct CellLight
{
    P at;
    float size = 0;
};
// A ship's engines as that cell shows them, two nearer than 4 px as one; a ship whose file names none: one at its tail's middle
void LightsOf(const CellModel& cm, const Eye& e, const Cell& cell, std::vector<CellLight>& out);

// The engines' textures, white, their shape the alpha: a round light fading to nothing at its edge; a trail, its root at the left,
// narrowing and faded to nothing at the right
void BakeLight(int n, std::vector<uint32_t>& argb);
void BakeTrail(int w, int h, std::vector<uint32_t>& argb);
} // namespace h2
