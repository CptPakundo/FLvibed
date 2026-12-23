// The arch's DRESS (the bench studio plan's U2, 30 Nov 2026): what a personality and the flown ship's equipment change in
// HUD 2's arch (reticle_view.h), as DATA - the axes the arch mock-ups vary (build\package\centre_rnd\phase2\holo_rnd:
// the Houses' and the families' cells drawn anew, personas_r2 / r3, their equipment looks and the under-fire hold), so
// one builder draws any of them from a file and a designer changes one value and sees it in seconds.
// No dress (null) is today's arch, its code path unchanged; a dress changes only the parts it names. The builder reads
// no file: the host parses one (arch_dress_read.h) and hands the result in (reticleview::Settings::dress).
// Units: a cell's outline is in its own frame - `a` along the arch, -0.5 .. 0.5 of the cell's PITCH (its angle step,
// the cut between cells included), + away from the crown; `v` across, in half-widths of HUD 2's own band from its middle,
// + outward (so -1 / +1 are the band's inner / outer edges; a dressed cell may stand outside them). Lengths named `..Px`
// are pixels at 1080 lines (scaled by H / 1080), never under the floors the builder keeps.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace archdress
{
// The equipment's pattern picture in a cell (the GAME's own tile of the flown ship's effect, reticlelook::Look::tiles),
// placed and lit as the mock-ups drew it.
struct Motif
{
    std::string tex;      // the texture's name this entry is for ("" the row's default)
    int count = 1;        // copies along each cell (0: continuous along the row, one tile every `pitchPx`)
    float size = 1.6f;    // a copy's square side, in band half-widths
    float a = 0, v = 0;   // its centre in the cell's frame (count > 1: the copies spread +- `spread` round a)
    float spread = 0.22f; // (count > 1) the outermost copies' centres, +- this of the pitch from `a`
    float pitchPx = 24;   // (count 0) one tile's length along the row
    float alpha = 0.85f;  // its strength over the cell (the mock-ups' pk)
    float white = 0.30f;  // its colour: the effect's tone leaning this far to white
    float gain = 2.0f;    // the tile's mask times this, capped at 1 (a soft picture reads as a shape)
    float floor = 0;      // the mask's soft rest left out first: (mask - floor) / (1 - floor) (a glow's haze off, its lines crisp)
    float clear = 1.0f;   // laid over: this much of what lies under it taken away where it lights (0: added light)
    float unlit = 0.10f;  // in an unlit cell, this share of its strength (the mock-ups' faint pattern on empty cells)
    // TRACED (lane archtone round 4, "trace and redraw"): the picture's pattern drawn as shapes (its Tile::trace,
    // core\game\screens\motif_trace.h) - crisp lines and filled outlines at any size, one per cell, its placement and
    // size from the cell (count, size, a, v, spread, pitchPx, gain, floor and clear do not apply; `copies` below lays
    // compact shapes by copySize, a, copyV and spread), by motiftrace::Lay's
    // rules for any picture: a shapeless blob, light with no shape (flat, noise) and shapes that do not read at the
    // cell's size draw a soft glowing oval over the cell; a long shape lies along the cell; the rest are small marks. A
    // blank picture draws no motif: the cell keeps its tone's rim and glow. A picture traced as a
    // MATERIAL (a smoke card) draws as an untraced entry - its picture, with this entry's count, size, gain... - unless
    // `material` (its puffs measured from each install's own card differ per install and drew as a hard splat, lane
    // archtone round 2: no dress key).
    bool trace = false;
    bool material = false;
    // a traced picture's COPIES as the house lays them (the HoloHUD's, h2_pattern.h PatternTile; the old builder keeps one
    // a cell): 0 motiftrace::Lay's own count; n > 0 a picture traced as compact shapes drawn n times a cell, each its square
    // `copySize` half-heights of the cell's own (its radial extent) high, at `a` +- `spread` of the row's pitch and
    // `copyV` half-heights outward of the cell's middle, `stretch` times as long along the cell as across (personas_r4
    // arch2.py pattern 'ring': two rings a shield cell at +- 0.22 of the pitch, one oval 1.45 wide a hull cell); their own
    // keys, so the picture path's size and v (a material's) stay. A picture Lay draws otherwise (a glow, along) keeps Lay's
    // way. `lean`: the copies' own lean (px along per px outward from the cell's middle, + away from the crown) over the
    // row's (a shape whose lean is in its outline - the families' dagger and claw, warped in fam arch2.py redraw - has none)
    int copies = 0;
    float copySize = 1.6f, copyV = 0.0f, stretch = 1.0f, lean = 0.0f;
    // each copy `nest` times about its own middle, each one nestStep of its size smaller, its strokes as wide (personas_r4
    // arch2.py pattern 'ring': rings every 8 px about the cell's middle, the silhouette cutting them into curved strokes)
    int nest = 1;
    float nestStep = 0.5f;
    // `taper`: a copy narrower along toward the rim and wider toward the ship, by this share at its outer and inner edge
    // (linear about its middle; personas_r4's claw, its pattern drawn into the claw's tapering silhouette)
    float taper = 0.0f;
    // `warp`: the copies laid in the PLAIN cell (the row's pitch long, the band's height high, as an unshaped cell lays
    // them) and that cell warped into the cell's own silhouette, row by row: its sides onto the silhouette's sides there,
    // its outer and inner edge onto the silhouette's top and foot, the band's middle kept (personas_r4 arch2.py redraw:
    // sx = u / w hw, sy = y / bh hh - the capture's rings drawn into the claw, curving along its edges); no lean of its own
    bool warp = false;
    // how much of the lit body's light the HoloHUD's pattern takes away under it (h2_pattern.h BandMotif; < 0 unset: all of
    // it); its own key, so `alpha`, `white` and `clear` stay the old builder's (it reads the same files)
    float holoClear = -1;
    // the HoloHUD's copies (h2_pattern.h PatternTile; < 0 unset: Lay's own width, whole light): `holoStrokePx` every stroke
    // of the copies this wide (pixels at 1080 lines and under, scaled with the screen above, as minStrokePx; its width along
    // the stroke kept in proportion) - the drawings' 1-px rings (personas_r4 arch2.py pattern 'ring', Corsairs' claws, the
    // Order's keystones); `holoShapeLight` the share of the pattern's light the copies' shapes take, the raster dots'
    // rasterLift untouched (the Order's faint rings over its bright dots, OR_calm_1920). The old builder reads neither
    float holoStrokePx = -1, holoShapeLight = -1;
    float holoSoft = 0.95f; // how strong the HoloHUD's soft glow stands (a shapeless picture: wide, so at a shape's light it hides its cell)
    // the house's RASTER through the lit cells (the HoloHUD's; personas_r4 fam.py's rasters, `cellras` their depth): dark
    // lines every `rasterPx` (pixels at 1080 lines, scaled with the screen) `rasterOffPx` wide, taking `rasterDark` of the
    // lit body's light - no light added (h2_pattern.h PatternRaster, laid into the knock-out). 0 none, 1 columns (screen-
    // upright lines: Border Worlds' louvres), 2 rows (lines across: Blood Dragons' ribs), 3 both (a grid), 4 DOTS (the
    // Order's dot matrix, fam.py ra_dots: the grid's lines, and in each lattice cell a dot of the pattern's own light,
    // `rasterLift` strong, laid into the copy; its edges soft over a 1080-line pixel scaled with the screen, so the dots
    // keep the drawing's softness at every size)
    int raster = 0;
    float rasterPx = 3.0f, rasterOffPx = 1.0f, rasterDark = 0.0f, rasterLift = 0.0f;
    float minStrokePx = 2.0f; // a stroke's least width, pixels at 1080 lines and under (2 drawn keeps the measured ink
                              // width - the pixels at half strength or more - at 1.5 or more on short strokes); above
                              // 1080 lines scaled with the screen (H / 1080), as the cell is: 3840 x 2160 draws 4
    float contrastMin = 3.0f; // the motif's colour against the lit body under it: WCAG ratio at least this (else whiter,
                              // then a dark keyline under it)
    // another of the install's pictures drawn for this one (data, not tuning: the texture's name and its library,
    // DATA-relative); not found: the effect's own picture, said in the host's report
    std::string drawTex, drawLib;
    int drawTile = -1;        // (the host's: drawTex's index in the look it hands the builder; -1 none)
};

// A material mark on every cell of a row (a lace knot, a gold edge, a copper edge, a patch): one CONVEX outline in the cell's
// units (a concave mark is several, sharing their ends), laid over the cell at `alpha` in `rgb` where the cell is lit and in
// rgb x `unlit` where it is not (the approved personas_r4 frames: BD's lace 0.37-0.45 of its gold on an unlit scale, 0.9-1.0
// on a lit one, under one cover of 0.85)
struct Mark
{
    std::vector<float> outline; // a0 v0 a1 v1 ... (3 points or more)
    uint32_t rgb = 0xFFFFFF;
    float alpha = 0;
    float unlit = 1;            // its colour's light on an unlit cell (1: as lit)
};
// A mark in its cell's frame in pixels (Pt: x along, y across from the band's middle), before the row's lean: both arches'
// (reticle_view.cpp DressRow, h2\h2_arch.cpp DressCells). `flip` the cell mirrored, `pitch` and `gs` its length along and the
// share of it left by the cut, `vk` its v scale, `hw` the band's half width.
template <typename Pt> std::vector<Pt> MarkAt(const Mark& m, bool flip, float pitch, float gs, float vk, float hw)
{
    std::vector<Pt> o;
    for (size_t j = 0; j + 1 < m.outline.size(); j += 2)
        o.push_back({(flip ? -m.outline[j] : m.outline[j]) * pitch * gs, m.outline[j + 1] * vk * hw});
    return o;
}

// One row of cells tied to a meter: HUD 2's shield or hull band drawn anew, or an extra row (Liberty's service bars).
struct Row
{
    int meter = 0;                 // 0 the shield, 1 the hull
    bool extra = false;            // an extra row (its own place: `v` counted on the meter's band; HUD 2's band still drawn)
    int from = 0;                  // the first cell index drawn (an extra row: Liberty's bars from the fifth cell)
    std::vector<std::vector<float>> shapes; // outlines, a0 v0 a1 v1 ...; cell i takes shapes[i % n] (alternation)
    std::vector<int> mirror;       // per shape: 1 = mirrored along (a -> -a) on odd cells (keystones turned in turn)
    float lean = 0;                // pixels along per pixel across from `pivotPx` (+ away from the crown)
    float pivotPx = 0;             // the lean's pivot, across from the PATH (the gap's middle between the shield and hull bands)
    bool pivotBand = false;        // ... or from the row's band: its middle + pivotV half-widths (+ pivotPx)
    float pivotV = 0;
    bool leanAbs = false;          // the lean by the distance from the pivot (both sides lean the same way: chevrons)
    float vScale0 = 1, vScaleStep = 0; // the outline's v times vScale0 + vScaleStep x the cell's index (cells growing outward)
    float vMin = -4, vMax = 4;     // ... then held inside these (the envelope; growPx raises vMax where cells may grow)
    float growPx = 0;              // the envelope's top (vMax) rises this much where the cells may grow (a taller cell follows)
    float growFromDeg = 13;        // ... from none this far from the crown (the plate's reach, FOOTPRINT_RULE.md 3) ...
    float growDeg = 4;             // ... to full this many degrees further
    float gapPx = -1;              // the cut between cells (pixels; < 0: HUD 2's own, kCellGap)
    bool hub = true;               // the first cell cut where the ship circle crosses the band
    bool align = false;            // the cells placed on the SHIELD band's angles (one shape across both rows per cell
                                   // number: Liberty's arrowheads); off: the meter's own band's
    // the lit cell's body
    uint32_t bodyRgb = 0;          // 0: the meter's own colour (shield blue / hull red)
    float bodyAlpha = 0.90f;       // laid over the glass (not added light)
    float shadeIn = 0.83f, shadeOut = 1.05f; // the body's light at its inner and outer edge (the mock-ups' 0.74 .. 0.94 x 1.12)
    float bodyLight = 0.10f;       // added light over the body (the holographic glow of a lit cell)
    // the unlit cell
    uint32_t unlitRgb = 0x0E1230;  // its body (the mock-ups' SEP x 1.15)
    float unlitAlpha = 0.85f;
    uint32_t outlineRgb = 0;       // its outline (0: the meter's colour)
    float outlineAlpha = 0.55f;
    // the cell's own rim (outline of a lit cell) and its inner glow, in the equipment's tone (no look: the body's colour)
    float rimPx = 1.5f;
    float rimWhite = 0.30f;
    float rimAlpha = 1.0f;
    float glowPx = 4.5f, glowAlpha = 0.30f;
    // the equipment's pattern pictures: `motifs[0]` the default, others by texture name
    std::vector<Motif> motifs;
    // the cells' material marks (Mark; none: empty): both arches lay them in the cell's frame as its outline (HUD 2's:
    // h2_arch.cpp DressCells, h2_panels.cpp Meter; the HoloHUD's: reticle_view.cpp, until its stand-down)
    std::vector<Mark> marks;
};

// Under fire the equipment's tone is kept and a lit shield cell reads blue by an EDGE BAND inside its outline (the r3
// card, 29 Nov: the Houses' wide band).
struct Hold
{
    int gate = 0;                  // 0 "tone": by how far the tone has left blue (today's); 1 "fire": every look while hit
    float bandPx = 3.0f;           // its width inside the cell's rim
    float alpha = 0.85f;
    uint32_t rgb = 0x5E8CEA;       // (94, 140, 234)
    float edgeWhite = 0.30f;       // the cell's rim to the band's blue leaning this far to white
    float lumMin = 0.75f;          // the band never darker than this share of its blue
    float holdS = 0.8f, fadeS = 0.4f;
    // the lit shield body under fire, as the mock-ups' capture drew it (its own under-fire colour: (159, 47, 111)): that
    // share of it while the hold lasts (0: HUD 2's body stays)
    uint32_t body = 0;
    float bodyShare = 0;
};

struct Dress
{
    std::string name, file;
    uint64_t textKey = 0;          // the read text's hash (Read): in the arch's key, so a file changed under the same name draws anew
    uint32_t glassRim = 0;        // the glass's rim line in calm (0: HUD 2's); a failed shield's red is never recoloured
    // the field under the rows: the glass inside the hull row (the ship circle cut out) in the house's material, laid over at
    // fieldAlpha under the cells (the approved frames' wash on the arch's unlit body: personas_r4 BD_calm_1920's red lacquer
    // field); a fixed paint, never lit by the arch's life (a hit does not heat it). 0: none, HUD 2's dark glass
    uint32_t field = 0;
    float fieldAlpha = 0;
    std::vector<Row> rows;
    bool holdSet = false;
    Hold hold;
    float breathAmp = 0, breathS = 4; // the dressed cells' light breathing by +- amp over breathS (0: still)
    const Row* RowOf(int meter) const
    {
        for (const Row& r : rows)
            if (r.meter == meter && !r.extra)
                return &r;
        return nullptr;
    }
};
} // namespace archdress
