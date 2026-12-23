// How the skin's chips, tabs and section labels look, drawn through core\ui\hud2_kit: chiplook.h (the click box: skinchip.cpp).
#include "chiplook.h"

#include "ui/hud2_kit.h"

#include <algorithm>

namespace skinchip
{
using namespace hud2kit;

static float Rim() { return 1.5f; }

void Chip(const navlayout::Rect& r, const std::wstring& word, float size, Look look)
{
    const float h = r.H();
    const float c = h * 0.2f;
    const bool focus = look == Look::Focus;
    const u32 text = look == Look::Disabled ? kDim : look == Look::Current ? kActive : kInk;
    Plate(r.x0, r.y0, r.x1, r.y1, c, kTL | kBR, focus ? 0.0f : 0.70f, kChrome, look == Look::Disabled ? 0.20f : look == Look::Hover ? 0.85f : 0.45f);
    if (focus)
    {
        // the one focus style: the block, its edges, the bar outside the left edge; the word in INK (R9)
        const float e = std::max(1.0f, h * 0.04f), g = h * 0.16f, bw = h * 0.10f;
        hud2kit::Rect(r.x0, r.y0, r.W(), h, Argb(kActive, 0.32f));
        hud2kit::Rect(r.x0, r.y0, r.W(), e, Argb(kActive, 0.85f));
        hud2kit::Rect(r.x0, r.y1 - e, r.W(), e, Argb(kActive, 0.85f));
        hud2kit::Rect(r.x0 - g - bw, r.y0, bw, h, Argb(kActive, 1));
    }
    if (look == Look::Current)
        Line(r.x0 + h * 0.25f, r.y1 - h * 0.09f, r.x1 - h * 0.25f, r.y1 - h * 0.09f, std::max(Rim(), h * 0.05f), Argb(kActive, 1));
    TextFit((r.x0 + r.x1) / 2, (r.y0 + r.y1) / 2, word, size, r.W() - h * 0.3f, Argb(text, 1), Center);
}

void Tab(const navlayout::Rect& r, const std::wstring& word, float size, bool open, bool hover)
{
    const u32 c = open ? kActive : hover ? kInk : kChrome;
    const float cx = (r.x0 + r.x1) / 2, cy = (r.y0 + r.y1) / 2;
    const float w = Text(cx, cy, word, size, Argb(c, 1), Center);
    if (open)
    {
        const float y = r.y1 - r.H() * 0.10f;
        Line(cx - w / 2, y, cx + w / 2, y, std::max(Rim(), r.H() * 0.06f), Argb(kActive, 1));
    }
}

void Section(float x, float y, const std::wstring& word) { Text(x, y, word, TextFloor(), Argb(kChrome, 1)); }
} // namespace skinchip
