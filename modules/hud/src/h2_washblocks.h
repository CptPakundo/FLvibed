// HUD 2's wash-out guard as the device back end takes it (h2_blocks.h's WashBlends, moved verbatim, hotcore 9 Dec 2026): the
// bench's device probe of it (tools\bench\classic\lumgpu8.cpp, in the bench program) reads this and h2\h2_wash.h alone, no
// header of the renderer's frame, so a save of one reloads the bench's HUD library instead of building the whole bench.
// h2_blocks.h includes it; nothing else changed.
// Pure (no game header, no mutable static).
#pragma once
#include "h2/h2_wash.h"
#include "game/render_blocks.h"

namespace h2blocks
{
// A Wash's alpha test reference (8-bit, as the device compares it and the bench's flight\raster.cpp), its fallback's ceiling and its
// guard's numbers as the back end's (the list left as it is; tools\bench\classic\lumgpu8.cpp draws its own through this)
inline void WashBlends(const h2::Wash& w, renderblocks::Wash& out)
{
    out.ref = w.ref <= 0 ? 0u : w.ref >= 1 ? 255u : static_cast<uint32_t>(w.ref * 255.0f + 0.5f);
    out.fallback = h2::WashDrawn(w) != h2::kWashOff, out.ceiling = w.ceiling & 0xFFFFFFu;
    // (over a copy of the scene: the host hands the copy in, Over::copy; without one the fallback above)
    const h2::NavyK k = h2::WashDrawn(w) == h2::kWashNavy ? h2::NavyKOf(w.colour) : h2::NavyK();
    out.over.factor = k.tf, out.over.weights = k.rgb, out.over.side = h2::kNavySide;
}
} // namespace h2blocks
