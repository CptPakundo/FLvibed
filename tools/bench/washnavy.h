// The wash-out guard over a copy of the scene (h2_wash.h NavyK, the method kWashNavy) on one pixel of that copy, as its eight
// fixed-function stages compute it: shared by flbench core's emulation (flight\raster.cpp kTriNavy) and the probe that draws
// the same stages on a real Direct3D 8 device and compares (classic\lumgpu8.cpp). Each stage in floats, clamped 0..1
// (Direct3D 9-class hardware); the copy's texels and the constants 8-bit, as the device holds them. Bench-only.
#pragma once
#include <cstdint>

namespace washnavy
{
inline float Sat(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
// DOTPRODUCT3(a, the vertex colour)
inline float Dot(const float a[3], const h2::NavyK& k)
{
    float dot = 0;
    for (int i = 0; i < 3; ++i)
        dot += (a[i] - 0.5f) * (((k.rgb >> (16 - 8 * i)) & 0xFF) / 255.0f - 0.5f);
    return Sat(4.0f * dot);
}
// t: the copy's texel (0..255: 8-bit, or a float between two); `left`, `right`: those kNavySide beside it; k: NavyKOf(the navy).
// out: the pixel drawn (0..1). Returns how far it is led on: 0 = the pixel stays what it was (the device writes the copy's own value back).
template <typename T> float Pixel(const T (&t)[3], const T (&left)[3], const T (&right)[3], const h2::NavyK& k, float (&out)[3])
{
    const float A = (k.tf >> 24) / 255.0f;
    float p[3], navy[3];
    for (int i = 0; i < 3; ++i)
        p[i] = Sat(A + t[i] / 255.0f * Sat((left[i] + right[i]) / 255.0f)); // stages 0 SELECTARG1(left), 1 ADD(right), 2 MULTIPLYADD(tfactor alpha, texture, current)
    const float u = Dot(p, k);                                            // stage 3 DOTPRODUCT3
    const float light = 1 - (1 - u) * (1 - u);                            // stage 4 ADDSMOOTH(current, current)
    for (int i = 0; i < 3; ++i)
        navy[i] = light * ((k.tf >> (16 - 8 * i)) & 0xFF) / 255.0f;       // stage 5 MODULATE(tfactor, current), in TEMP
    const float b = 1 - (1 - light) * (1 - light);                        // stage 6 ADDSMOOTH(current, current)
    for (int i = 0; i < 3; ++i)                                           // stage 7 LERP(current, temp, texture)
        out[i] = b * navy[i] + (1 - b) * t[i] / 255.0f;
    return b;
}
// kNavySide in whole pixels of a screen H high, as render_blocks.cpp lays it
inline int Side(int H) { return static_cast<int>(h2::kNavySide * static_cast<float>(H) + 0.5f); }
} // namespace washnavy
