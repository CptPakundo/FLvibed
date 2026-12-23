// A texture's pattern as shapes (HUD 2's arch: the equipment's motif in a cell, lane archtone "trace and redraw"): the
// game's own picture - any install's, modded or not - read down to the lines and shapes that hold its light, so the arch
// can draw them crisp at any size (strokes and filled outlines, never the soft picture shrunk). One transform for every
// texture: the light (brightest channel x alpha, as reticle_look.cpp's Tile::light), its haze (the border's median) taken
// off, cropped to the box holding its light, resampled to a kGrid square. Then, by what the light is (measured, never by
// name): a MATERIAL (light spread over its area with no hole, not round about one centre, in many small blobs: a smoke
// card) keeps its own light as a field the bench can draw as small crisp puffs (Grain; the arch draws a material as its
// picture unless asked, archdress::Motif::material: the puffs differ per install); else its ridges (the Hessian's, traced
// into lines, with the light along them); where lines do not hold its light, its outlines (the
// smoothed light's level lines: a filled core and a soft halo). What it cannot draw it says (`fallback`): a blank picture,
// a flat one, noise. Installs holding different pictures under one name trace differently (HD Edition's smokecard is not
// the original's 64 px one): the class keeps their character alike, not their shapes. Then what the arch draws of it in
// a cell of a given size, by rules that need no data per picture (the maintainer's, 2 Dec 2026; Trace::form, Lay): a
// shapeless blob draws the soft glow; a long shape lies along the cell; a cornered loop keeps its corners; shapes that do
// not read at the cell's size draw the soft glow. Pure: no game, no file, no global state (BENCH_CORE).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace motiftrace
{
constexpr int kGrid = 64; // the analysis square's side, px

// One shape of the motif, in its square (0..1 both ways, y down: the picture's top first).
struct Element
{
    std::vector<float> pts; // x0 y0 x1 y1 ...
    std::vector<float> lum; // (strokes) the light along it at each point, 0..1 of its own brightest (a star's arms fade to
                            // their tips: drawn tapering); empty: even
    bool closed = false;    // a loop (the last point joins the first)
    bool filled = false;    // a filled outline (closed); else a stroke
    bool soft = false;      // (closed) a glow's halo: drawn as light fading from the middle out to it, never a stroke
    float width = 0;        // a stroke's width in the square's units (the ridge's own; the drawing keeps its floor)
    float length = 0;       // its length (a filled outline: its perimeter), square units
    float weight = 0;       // the share of the picture's light it explains (sorting: the most first)
    bool cornered = false;  // (a loop, a filled outline) it has corners and straight sides (Corners 3 or more, Straight
                            // kStraightMin or more: a hexagon, a rounded square - never a ring, an oval or a capsule): kept as
                            // its polygon (its vertices, straight between them), so its corners draw sharp at any size
    int sides = 0;          // (cornered) its straight sides
};

struct Trace
{
    bool done = false;           // traced (a Tile whose pixels were decoded)
    std::string fallback;        // "" drawn; else why not: "blank", "flat", "noise"
    std::string kind;            // "lines" (ridges hold its light), "shapes" (level lines: a core, a halo) or "material"
    std::vector<Element> elems;  // the most explaining first (a material: none; its field instead)
    float explained = 0;         // F: the share of its light within reach of a kept element (0..1; a material: 1)
    float box[4] = {0, 0, 1, 1}; // the crop in the picture's fractions: x0 y0 x1 y1
    // the material measures (every trace): `spread` the share of the square lit (its light at 0.25 or more), `asym` the light's
    // mean departure from its round profile about its centre (0 a round glow), `blobs` its separate small maxima
    float spread = 0, asym = 0;
    int blobs = 0;
    // (a material) its light, kGrid x kGrid (0..1), and the box of its inside (where its broad light holds half its peak),
    // in the square's fractions: x0 y0 x1 y1 - the part of it Grain draws
    std::vector<float> field;
    float inner[4] = {0, 0, 1, 1};
    // ---- its FORM (every traced picture that is no material; the rules for a picture nobody has seen, the maintainer's
    // 2 Dec: a shapeless blob draws the soft glow, a long shape lies along the cell, the rest are small marks):
    // "blob": its light is one lump with no arm, no hole and no corner - `lumpShare` kLumpMin or more (the largest
    //   connected part of its lit area, the light at kLumpLevel or more, as a share of all of it), `hullFill` kHullMin or
    //   more (that lump's area over its convex hull's: a disc and an oval 1, a ring, a star, a cross and a crescent far
    //   under), and its outline not cornered (`corners` under 3 or `straight` under kStraightMin);
    // "long": not a blob, `elong` kLongMin or more (its traced shapes' spread along their long axis over the spread across
    //   it: the square roots of their centre lines' and outlines' second moments about their middle - what is drawn, the
    //   haze about it left out; a ring, a star and a hexagon 1); `axis` the long axis' angle in the square (radians from x
    //   towards y); `elongLight` the same of the lit light itself (reported beside it);
    // "compact": the rest. "" a material or a fallback.
    std::string form;
    float lumpShare = 0, hullFill = 0, straight = 0, elong = 1, axis = 0, elongLight = 1;
    int corners = 0;
};
// The form's thresholds (each a shape's own geometry, none fitted to a picture's name):
constexpr float kLumpLevel = 0.15f;   // the light a traced line starts at (Make's ridges): what is lit for the lump
constexpr float kLumpMin = 0.9f;      // one lump: nine tenths of the lit area in one piece
constexpr float kHullMin = 0.85f;     // no arm, no hole: a ring whose hole is 15 % of it, a star, a cross (0.56) fall under
constexpr float kStraightMin = 0.15f; // a loop with sides: 0.15 of it straight (a hexagon's blurred outline 0.2 .. 0.5, a ring 0)
constexpr float kCornerTurn = 2.0f;   // a corner: the loop turning there at twice a circle's turn or more
constexpr float kLongMin = 1.5f;      // half as long again as wide: upright in a square it would be drawn a third smaller

// The motif of a picture (top-down 0xAARRGGBB, w x h). Never throws; a picture under 2 px or with no light: a fallback.
Trace Make(const uint32_t* argb, int w, int h);
// A material's puffs for a frame of cols x rows grain cells (its aspect cols : rows): the field's inside, resampled to that
// grid (an area mean), each cell less the mean of the 3 x 3 about it (its grain, the card's broad light off), stretched to
// its own 10th..90th percentiles and cut at `level`: filled outlines in the frame's
// fractions (0..1 both ways, y down), the largest first. Not a material, or a grid under 2 x 2: none.
std::vector<Element> Grain(const Trace& t, int cols, int rows, float level, bool mirror = false);
// How much of a loop runs straight: the share of it turning under a quarter of a circle's turn there (a circle and an
// oval 0 - an oval of 0.7 bends at least 0.6 of a circle's turn along its flattest part - a hexagon's sides about half,
// its corners take the rest); not a closed element: 0.
float Straight(const Element& e);
// A loop's corners: the bends between two of its straight sides where it turns at kCornerTurn times a circle's turn or
// more (a hexagon 6, a rounded square 4, a capsule and a bar 2 - their ends; an oval and a ring, with no straight side,
// 0); not a closed element: 0.
int Corners(const Element& e);

// ---- the motif laid into a cell, in pixels (pure: the arch draws exactly this, flbench motifs reports it) ----
// One shape as drawn: its points every 1.5 px or less, a stroke's half width at each.
struct Placed
{
    std::vector<float> pts;  // x y ...: px from the copy's middle, x along the cell, y down (the picture's)
    std::vector<float> half; // (a stroke) its half width at each point, px (an open one wider where the picture is brighter,
                             // its faint ends narrowing to points)
    bool closed = false, filled = false, soft = false;
    float width = 0;         // (a stroke) its width, px
    float core = 0;          // (soft: a glow's halo) where the fade starts, as a share of the way out from its middle
};
struct Layout
{
    // "shapes": `copies` of the picture's square (side `side`), upright, `pitch` apart along the cell;
    // "along": one copy over the cell's whole inside, its long axis along the cell, stretched to its length (along at least
    //   as much as across), leaning with the cell;
    // "glow": the soft glowing oval (`why`: "blob" a shapeless picture, "noise" / "flat" one with light and no shape, or
    //   "illegible": its shapes do not read at this size, `fail` naming the measure);
    // "": nothing (a blank picture, a material - the caller's -, or a cell under 3 px).
    std::string drawn, why, fail;
    int copies = 0;
    float pitch = 0, side = 0, stroke = 0;
    // the legibility measures at this size (pixels; kept for the report whatever was drawn):
    float kept = 0;    // the share of its traced light in shapes that can be drawn here (a stroke at least two strokes long,
                       // not merging into a shape drawn before it, within the ink's share of the cell): kKeptMin or more
    float merged = 0;  // the share of its strokes' length where another stroke's ink touches it while running its way, within
                       // 45 degrees and lying beside it (a fork closed up, lines side by side as one smudge; strokes
                       // crossing, meeting at an angle or end to end - a star's arms - are a junction and do not count):
                       // kMergedMax at most
    float opening = 0; // its tightest loop's inside, in strokes (4 x area / perimeter, less the stroke, over the stroke; no
                       // loop: 99): kOpenMin or more
    std::vector<Placed> els; // one copy's shapes, the first under the next
};
// Whether a picture's lines are too short for its strokes at a square of `sidePx` (a bolt and its many branches in an arch
// cell): their run - their mean length, each weighed by its own - under kLineRun strokes. Such strokes read as blobs whatever
// their width, so the picture itself, its light kept, draws there (h2_pattern.h PatternTile); a ring's or a hexagon's line runs
// all round it, 30 strokes and more.
constexpr float kLineRun = 8.0f;
bool ShortLines(const Trace& t, float sidePx, float strokePx);
constexpr float kKeptMin = 0.75f;  // three quarters of its light is drawn: what is left out is detail, not the figure
constexpr float kMergedMax = 0.25f; // no more than a quarter of its strokes fused side by side
constexpr float kOpenMin = 1.0f;    // a loop's hole at least as wide as its outline
// The motif in a cell whose inside is lenPx long and heightPx high, its sides leaning `lean` px along per px across
// (the shield row's 0.8), no stroke under minStrokePx. Its form decides (Trace::form): a blob the glow; long shapes along
// the cell; compact ones small marks, one to three a cell; then the legibility test - failed: the glow. A stroke is
// minStrokePx and 6 % of the square at least (a cornered loop's at most a quarter of its mean side, down to 0.75 of minStrokePx:
// its corners stay open), a quarter of the square at most.
Layout Lay(const Trace& t, float lenPx, float heightPx, float lean, float minStrokePx);
// One line for reports: "lines 7, F 0.82, compact (lump 0.98, hull 0.31, corners 6, straight 0.32, long 1.02)" /
// "material, blobs 19, spread 0.75" / "fallback noise".
std::string Summary(const Trace& t);
} // namespace motiftrace
