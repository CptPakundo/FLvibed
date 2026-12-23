// FLvibed design bench - edit by hand on the picture (audit 321_ section 6, unit B6: "drag and resize").
//
// Which numbers move a panel, measured: the recorded state is drawn as asked (its settings, layout numbers, constants,
// size), each drawn item of the kit's recorder grouped into its panel by its tag's first word (hud2kit::RecordTag:
// "loadout", "ring.shield" -> "ring", "target.card" -> "target"); then every layout number of the preset in force and every
// live constant (core\ui\tune.h) is drawn once more a step away, and each panel's box compared: a number that moves an
// edge of a panel is listed under it with how far each edge moves per unit. The design's "recorded reads" (321_ m7:
// which numbers each item read) by trial: no instrumented code, no rasterising; a number read but clamped in this state
// moves nothing and is not listed (it cannot move the panel here). A drag (a panel moved, or one of its edges) is then
// answered by the numbers whose rates fit it best; the result is a layout number or a constant like a typed one, kept by
// Keep.
#pragma once
#include "replay.h"

#include <string>
#include <utility>
#include <vector>

namespace benchedit
{
// A draw's asked tunes: "tune.<name>@<file>:<line>" = value (core\core_api.h Tunes).
using Tunes = std::vector<std::pair<std::string, float>>;

// The panels of one draw: tag's first word -> the union of its items' boxes (items at least 1 % opaque).
struct Panel
{
    std::string name;
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    int items = 0;
};
std::vector<Panel> PanelsOf(const std::vector<hud2kit::Drawn>& items);

struct Rate
{
    std::string name; // a layout number's name or a constant's tune id
    float value = 0, step = 0;
    float d[4] = {};  // px each edge (x0, y0, x1, y1) moves per unit of the number, raising it a step
    float dm[4] = {}; // the same lowering it a step (a number may be clamped on one side: the loadout's height in
                      // pad_combat moves the panel when lowered only)
};
struct PanelReads
{
    Panel box;
    std::vector<Rate> numbers;
};
struct ReadsOut
{
    bool ok = false;
    std::string error, preset;
    int w = 0, h = 0, tried = 0, failed = 0;
    long long ms = 0;
    std::vector<PanelReads> panels;
};
// Measures one state's reads (above). `root`: the FLvibed folder (the constants' files are named from it).
ReadsOut Measure(const hud2state::StateDoc& doc, const benchreplay::Overrides& ov, const Tunes& tunes, const std::string& root);
// {"ok", "w", "h", "preset", "tried", "failed", "ms", "panels": [{"panel", "box", "items", "numbers": [{"name", "value",
// "step", "d"}]}], "notes"} or {"ok": false, "error"}
std::string ReadsJson(const ReadsOut& r);

// A drag on the picture: `panel` moved (edge "move") or one edge of it ("left", "top", "right", "bottom") by dx, dy px.
// `now(name, fallback)` gives a number's value in the draw the drag started from. Out: one number, or two when one alone
// leaves more than half of the move undone (a diagonal move by an x and a y number), each with its value before and
// after (rounded as a person types: 0.001 for a fraction of the screen, 1 for a count). False and the reason when no
// number moves the panel that way here.
struct Change
{
    std::string name;
    float was = 0, now = 0;
};
bool Drag(const ReadsOut& r, const std::string& panel, const std::string& edge, float dx, float dy,
          float (*now)(const std::string& name, float fallback, void* ctx), void* ctx, std::vector<Change>& out, std::string& why);
std::string Typed(float v, float step); // the value as the window and Keep write it
// Drag, then the one number it changes corrected by drawing it (up to four draws of the items, no rasterising) until the
// panel's edge moves by the drag within half a pixel or 3 %: a rate is a straight line, the layout is not (a clamp, a
// minimum). The draw it starts from is `ov` / `tunes` (the window's ask when the drag began).
bool DragMeasured(const hud2state::StateDoc& doc, const benchreplay::Overrides& ov, const Tunes& tunes, const std::string& root,
                  const ReadsOut& r, const std::string& panel, const std::string& edge, float dx, float dy,
                  float (*now)(const std::string& name, float fallback, void* ctx), void* ctx, std::vector<Change>& out, std::string& why);
} // namespace benchedit
