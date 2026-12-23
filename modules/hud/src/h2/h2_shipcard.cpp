// A ship's own model as a card's picture (h2_shipcard.h).
#include "h2_shipcard.h"

#include "h2_modelcell.h"

#include <algorithm>
#include <cmath>

namespace h2
{
namespace
{
constexpr Eye kView = {225, 22, 0};              // from behind its left side, a little above it
constexpr float kMostWide = 0.82f, kMostHigh = 0.80f; // the most of the shown part it takes
constexpr float kLight = 1.75f;                  // its light (a mark's is made for 20 px)
constexpr float kTint[3] = {0.80f, 0.82f, 1.15f}; // red, green, blue
constexpr float kTop[3] = {14, 13, 34}, kFoot[3] = {30, 28, 80}, kLine[3] = {104, 99, 214};
constexpr float kLineU = 1.3f / 442;             // the line round it, a share of its width
constexpr int kClear = 4;                        // texels round it that no drawing reads past (h2_itemlook.cpp CutOf)
constexpr float kLess = 0.7f;                    // a model too heavy at this size is drawn smaller, then up

// the cell's texel at a place in it, between its four neighbours: its grey and its alpha
void Texel(const Cell& c, float x, float y, float& grey, float& a)
{
    const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(x0), fy = y - static_cast<float>(y0);
    grey = a = 0;
    for (int j = 0; j < 4; ++j)
    {
        const int px = x0 + j % 2, py = y0 + j / 2;
        if (px < 0 || py < 0 || px >= c.w || py >= c.h)
            continue;
        const uint32_t t = c.argb[static_cast<size_t>(py) * c.w + px];
        const float part = (j % 2 ? fx : 1 - fx) * (j / 2 ? fy : 1 - fy), ta = static_cast<float>(t >> 24) / 255;
        a += part * ta, grey += part * ta * static_cast<float>(t & 0xFF);
    }
    grey = a > 0 ? grey / a : 0;
}
} // namespace

bool ShipCard(const shipshape::Model& m, int side, Picture& out)
{
    const int n = std::clamp(side, 16, kShipCardMost), high = n * 3 / 4, top = (n - high) / 2;
    const CellModel cm = CellModelOf(m, true);
    Cell c;
    if (!CellOf(cm, kView, static_cast<float>(n), c) || !(c.size.x > 0 && c.size.y > 0))
        return false;
    float px = static_cast<float>(n) * std::min(kMostWide * static_cast<float>(n) / c.size.x, kMostHigh *static_cast<float>(high) / c.size.y), up = 1;
    for (int tries = 0;; ++tries)
    {
        if (!CellOf(cm, kView, px / up, c))
            return false;
        if (BakeCell(cm, kView, c))
            break;
        if (tries == 8)
            return false;
        up /= kLess;
    }
    out = Picture(), out.asIs = true;
    out.n = n + 2 * kClear, out.lit = static_cast<float>(n) / static_cast<float>(out.n);
    out.argb.assign(static_cast<size_t>(out.n) * out.n, 0xFF000000u);
    const int line = std::max(1, static_cast<int>(std::lround(kLineU * static_cast<float>(n))));
    const float midX = static_cast<float>(n) / 2, midY = static_cast<float>(top) + static_cast<float>(high) / 2;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
        {
            const bool edge = x < line || x >= n - line || (y >= top && y < top + line) || (y < top + high && y >= top + high - line);
            const float v = std::clamp(static_cast<float>(y - top) / static_cast<float>(high), 0.0f, 1.0f);
            float grey = 0, a = 0;
            if (!edge)
                Texel(c, (static_cast<float>(x) + 0.5f - midX) / up + static_cast<float>(c.w) / 2 - 0.5f, (static_cast<float>(y) + 0.5f - midY) / up + static_cast<float>(c.h) / 2 - 0.5f, grey, a);
            uint32_t t = 0xFF;
            for (int k = 0; k < 3; ++k)
            {
                const float ground = edge ? kLine[k] : kTop[k] + (kFoot[k] - kTop[k]) * v;
                const float ink = std::min(255.0f, grey * kLight * kTint[k]);
                t = t << 8 | static_cast<uint32_t>(std::lround(ground * (1 - a) + ink * a));
            }
            out.argb[static_cast<size_t>(y + kClear) * out.n + x + kClear] = t;
        }
    return true;
}
} // namespace h2
