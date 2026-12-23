// What the arch's rule book (h2_archnews.h) draws: the ship in the circle (the hull: its fill from the top down, its outline's news,
// its picture torn), the circle round it (the shield), a row's warning and its full-again, the torn row's sparks. Each light that only
// grows or fades is a slot's (Slot::light): a beat sends nothing again.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include "h2_archrim.h"
#include "h2_archsheet.h"
#include "h2_life.h"

#include <vector>

namespace h2
{
// the ship's picture in two sheets at the size it is drawn (a texel a pixel, past kMost of them `each` px): its outline, its body inside
// it; the rows its drawing covers. ok false: none (no picture, or no room in the atlas)
struct ShipSheets
{
    static constexpr int kMost = 192; // (texels: the screens up to 4600 px high)
    bool ok = false;
    uint64_t key = 0; // (the sheets' in the atlas: the picture's and the size's)
    int px = 0, y0 = 0, y1 = 0;
    float each = 1;
    bool Make(Atlas& at, const Picture& pic, int lit); // `lit`: its drawing's size (px)
};
void PaintShip(Ctx& c, const ShipSheets& s, const RimAt& at, const ShipNow& n, const LifeNow* life);
void PaintCircle(Ctx& c, const RimAt& at, const ShipNow& n);
// a row's news: its warning (`low`: its first `lit` cells a side hot, the whole row washed red), full again (`full`: the row in ice over
// dark blue). `cells`: each half from the crown out (empty: the row is not drawn); null while its slots stand as they are
struct RowNews
{
    int id = 0, lit = 0;
    float low = 0, full = 0;
};
template <class Cells> void PaintRow(Ctx& c, const RimAt& at, const RowNews& r, Cells cells);
void PaintRowCells(Ctx& c, const RimAt& at, Lists& l, const RowNews& r, bool full, const std::vector<CellShape>& cells);
uint64_t RowKey(const Ctx& c, const RimAt& at, const RowNews& r, bool full);
// the stumps' sparks (StumpAt), `end` the row's half length (radians from the crown)
void PaintSparks(Ctx& c, const RimAt& at, const RimNow& n, float end);

template <class Cells> void PaintRow(Ctx& c, const RimAt& at, const RowNews& r, Cells cells)
{
    for (const bool full : {false, true})
    {
        const float light = full ? r.full : r.low;
        Lists* l = c.Own(RowKey(c, at, r, full), light);
        if (l && light > 0)
            PaintRowCells(c, at, *l, r, full, cells());
    }
}
} // namespace h2
