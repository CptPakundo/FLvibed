// The speaker's head: its two forms, their numbers and what each makes of a texel (drawn by h2_comm.h). Apart from h2_comm.h so
// that the bench's device check (tools\bench\classic\headgpu8.cpp: the game's device against this) reads no header of the painter.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include <algorithm>
#include <cstdint>

namespace h2
{
enum HeadForm : int
{
    kHeadGame = 0,
    kHeadLight,
    kHeadForms
};
constexpr const char* kHeadFormNames[kHeadForms] = {"game", "light"};
struct HeadLook
{
    int form = kHeadGame;
    float u = 120;      // its side where there is room: framed, its outline in it ...
    float lightU = 150; // ... and the free bust's
    // the light form's: the row between two scan rows (one a raster period) at (1 - gap) of its light; the share of it fading
    // out at its foot and at each side; the emitter's strength and its fan's alpha; the seconds its rows arrive in from the
    // top; its light x gain, clamped at 1; the share of its silhouette dimmed where it is dark
    float gap = 0.45f, fade = 0.22f, emitter = 1, cone = 0.18f, openS = 0.25f, gain = 2.2f, core = 0.7f;
    bool Light() const { return form == kHeadLight; }
    float Side() const { return Light() ? lightU : u; }
};
// a texel of the picture as drawn (0xAARRGGBB, not premultiplied) in the form the look asks: the colours times the alpha; or,
// with L = max(r, g, b) x gain clamped at 1, the light a x L in every channel and the alpha a x (core + (1 - core) x L).
// The bench's head is made by it; the game's device makes the same (core\game\render_picture.cpp): `flbench classic headgpu`
// holds the two together
inline uint32_t HeadTexel(const HeadLook& k, uint32_t argb)
{
    auto part = [&](int shift) { return static_cast<float>((argb >> shift) & 0xFF) / 255.0f; };
    auto one = [](float v) { return std::max(0.0f, std::min(1.0f, v)); };
    auto byte = [&](float v) { return static_cast<uint32_t>(one(v) * 255.0f + 0.5f); };
    const float a = part(24), r = part(16), g = part(8), b = part(0);
    if (!k.Light())
        return (argb & 0xFF000000u) | byte(r * a) << 16 | byte(g * a) << 8 | byte(b * a);
    const float light = one(k.gain * std::max({r, g, b}));
    return byte(a * (k.core + (1 - k.core) * light)) << 24 | byte(a * light) * 0x010101u;
}
} // namespace h2
