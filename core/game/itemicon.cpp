// An item's own picture (itemicon.h).
#include "itemicon.h"
#include "utf.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace itemicon
{
// What is ground in a picture (of 255, and shares)
constexpr int kStep = 8;    // the ground runs on by steps of light under this; enclosed, it is this near to what it runs between
constexpr int kShadow = 28; // the ground's shadow: what is next to it and darker than this
constexpr int kOdd = 12;    // a texel this far off the middle of its two neighbours is drawing, not ground
constexpr int kEven = 6;    // under one such in six: an even surface
constexpr int kHole = 64;   // enclosed ground is a 64th of the picture or more
constexpr int kCrumb = 25;  // a piece under a 25th of the largest is none of the thing
constexpr int kLeast = 16;  // a thing under a 16th of the picture: nothing was found

// The thing a picture shows, 1 a texel. A rendered picture stands on an even ground, so its border is even: one whose border
// is not is a photograph, a thing whole. The ground is what is reached from the border by small steps of light, with the
// shadow beside it; and what it runs on through behind the thing, enclosed by it (a ring's hole): even itself and near the
// line between the ground on both sides of it, left and right or above and below.
static std::vector<uint8_t> Thing(const std::vector<uint32_t>& px, int w, int h)
{
    const size_t n = static_cast<size_t>(w) * h;
    const std::vector<uint8_t> whole(n, 1);
    std::vector<std::array<int, 3>> rgb(n); // (as seen: with its alpha)
    std::vector<int> lum(n);
    for (size_t i = 0; i < n; ++i)
    {
        const int a = static_cast<int>(px[i] >> 24);
        rgb[i] = {static_cast<int>((px[i] >> 16) & 0xFF) * a / 255, static_cast<int>((px[i] >> 8) & 0xFF) * a / 255, static_cast<int>(px[i] & 0xFF) * a / 255};
        lum[i] = *std::max_element(rgb[i].begin(), rgb[i].end());
    }
    // how even a surface is: its texels asked against their two neighbours along a row (step 1) or a column (step w)
    int odd = 0, asked = 0;
    const auto ask = [&](size_t i, size_t step) {
        int off = 0;
        for (int c = 0; c < 3; ++c)
            off = std::max(off, abs(2 * rgb[i][c] - rgb[i - step][c] - rgb[i + step][c]));
        ++asked, odd += off >= kOdd;
    };
    for (int x = 1; x + 1 < w; ++x)
        ask(static_cast<size_t>(x), 1), ask(n - static_cast<size_t>(x) - 1, 1);
    for (int y = 1; y + 1 < h; ++y)
        ask(static_cast<size_t>(y) * w, static_cast<size_t>(w)), ask(static_cast<size_t>(y) * w + w - 1, static_cast<size_t>(w));
    if (odd * kEven >= asked)
        return whole;
    std::vector<int> todo;
    auto flood = [&](auto&& take) { // take(from, to): the neighbour `to` joins (and marks itself)
        while (!todo.empty())
        {
            const int at = todo.back(), x = at % w, y = at / w;
            todo.pop_back();
            const int to[4] = {x > 0 ? at - 1 : -1, x + 1 < w ? at + 1 : -1, y > 0 ? at - w : -1, y + 1 < h ? at + w : -1};
            for (const int t : to)
                if (t >= 0 && take(static_cast<size_t>(at), static_cast<size_t>(t)))
                    todo.push_back(t);
        }
    };
    std::vector<uint8_t> thing(n, 1);
    for (int i = 0; i < static_cast<int>(n); ++i)
        if (i % w == 0 || i % w == w - 1 || i < w || i >= static_cast<int>(n) - w)
            thing[static_cast<size_t>(i)] = 0, todo.push_back(i);
    const auto steps = [&](size_t from, size_t to) { return thing[to] && abs(lum[to] - lum[from]) < kStep ? (thing[to] = 0, true) : false; };
    flood(steps);
    // what may be ground behind the thing: near the line between the ground's nearest texels on both sides of it
    std::vector<uint8_t> behind(n, 0);
    const auto between = [&](size_t first, size_t step, int count) {
        int last = -1;
        for (int at = 0; at < count; ++at)
        {
            const size_t b = first + static_cast<size_t>(at) * step;
            if (thing[b])
                continue;
            const size_t a = first + static_cast<size_t>(std::max(last, 0)) * step;
            for (int k = last + 1; last >= 0 && k < at; ++k)
            {
                const size_t i = first + static_cast<size_t>(k) * step;
                float off = 0;
                for (int c = 0; c < 3; ++c)
                    off = std::max(off, std::fabs(rgb[i][c] - rgb[a][c] - static_cast<float>((rgb[b][c] - rgb[a][c]) * (k - last)) / static_cast<float>(at - last)));
                if (off < kStep && px[i] >> 24)
                    behind[i] = 1;
            }
            last = at;
        }
    };
    for (int y = 0; y < h; ++y)
        between(static_cast<size_t>(y) * w, 1, w);
    for (int x = 0; x < w; ++x)
        between(static_cast<size_t>(x), static_cast<size_t>(w), h);
    std::vector<int> seeds, hole;
    for (int i = 0; i < static_cast<int>(n); ++i)
        if (behind[static_cast<size_t>(i)] == 1)
        {
            const uint8_t mark = 2; // (in this piece; 3: in one looked at before)
            hole.assign(1, i), todo.push_back(i), behind[static_cast<size_t>(i)] = mark;
            flood([&](size_t, size_t to) { return behind[to] == 1 ? (behind[to] = mark, hole.push_back(static_cast<int>(to)), true) : false; });
            odd = asked = 0;
            for (const int at : hole)
            {
                const size_t t = static_cast<size_t>(at);
                if (at % w > 0 && at % w + 1 < w && behind[t - 1] == mark && behind[t + 1] == mark)
                    ask(t, 1);
                if (at >= w && at + w < static_cast<int>(n) && behind[t - w] == mark && behind[t + w] == mark)
                    ask(t, static_cast<size_t>(w));
            }
            for (const int at : hole)
                behind[static_cast<size_t>(at)] = 3;
            if (hole.size() * kHole >= n && odd * kEven < asked)
                seeds.insert(seeds.end(), hole.begin(), hole.end());
        }
    for (const int at : seeds)
        thing[static_cast<size_t>(at)] = 0;
    todo = seeds;
    flood(steps);
    for (int i = 0; i < static_cast<int>(n); ++i)
        if (!thing[static_cast<size_t>(i)])
            todo.push_back(i);
    flood([&](size_t, size_t to) { return thing[to] && lum[to] < kShadow ? (thing[to] = 0, true) : false; });
    // (its pieces, numbered from 1)
    std::vector<int> piece(n, 0), size(1, 0);
    for (int i = 0; i < static_cast<int>(n); ++i)
        if (thing[static_cast<size_t>(i)] && !piece[static_cast<size_t>(i)])
        {
            const int id = static_cast<int>(size.size());
            size.push_back(1), piece[static_cast<size_t>(i)] = id, todo.push_back(i);
            flood([&](size_t, size_t to) { return thing[to] && !piece[to] ? (piece[to] = id, ++size.back(), true) : false; });
        }
    const int most = *std::max_element(size.begin(), size.end());
    size_t left = 0;
    for (size_t i = 0; i < n; ++i)
        if (thing[i] && size[static_cast<size_t>(piece[i])] * kCrumb < most)
            thing[i] = 0;
        else
            left += thing[i];
    return left * kLeast < n ? whole : thing;
}

// Room round the picture, its colours carried two texels out
static void Surround(Square& s)
{
    const int in = s.n, room = RoomOf(in), n = in + 2 * room;
    std::vector<uint32_t> px(static_cast<size_t>(n) * n, 0);
    for (int y = 0; y < in; ++y)
        std::copy_n(s.argb.begin() + static_cast<ptrdiff_t>(y) * in, in, px.begin() + static_cast<ptrdiff_t>(y + room) * n + room);
    std::vector<uint8_t> has(px.size());
    for (size_t i = 0; i < px.size(); ++i)
        has[i] = px[i] >> 24 ? 1 : 0;
    for (int pass = 0; pass < 2; ++pass) // (the mean of the neighbours that have a colour; its alpha stays 0)
    {
        const std::vector<uint8_t> had = has;
        for (int y = 1; y + 1 < n; ++y)
            for (int x = 1; x + 1 < n; ++x)
            {
                const size_t i = static_cast<size_t>(y) * n + x;
                uint32_t r = 0, g = 0, b = 0, k = 0;
                for (int dy = -1; dy <= 1 && !had[i]; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                        if (const size_t j = i + static_cast<size_t>(static_cast<ptrdiff_t>(dy) * n + dx); had[j])
                            r += (px[j] >> 16) & 0xFF, g += (px[j] >> 8) & 0xFF, b += px[j] & 0xFF, ++k;
                if (k)
                    px[i] = (r / k) << 16 | (g / k) << 8 | b / k, has[i] = 1;
            }
    }
    s.inner = in, s.n = n, s.argb = std::move(px);
}

// A picture over kMost a side brought down to it: each texel the mean of the part of the picture it covers, the colours by
// their alpha (one that is seen through says nothing of its colour)
static void Shrink(std::vector<uint32_t>& px, int& w, int& h)
{
    const int from[2] = {w, h}, most = std::max(w, h);
    const int to[2] = {std::max(2, w * kMost / most), std::max(2, h * kMost / most)};
    struct Run
    {
        int first;
        std::vector<float> share;
    };
    std::vector<Run> part[2]; // (what a column, a row of the small one covers of the large one's)
    for (int k = 0; k < 2; ++k)
        for (int i = 0; i < to[k]; ++i)
        {
            const double a = static_cast<double>(i) * from[k] / to[k], b = static_cast<double>(i + 1) * from[k] / to[k];
            Run r{static_cast<int>(a), {}};
            for (int at = r.first; at < from[k] && at < b; ++at)
                r.share.push_back(static_cast<float>(std::min(b, at + 1.0) - std::max(a, static_cast<double>(at))));
            part[k].push_back(std::move(r));
        }
    std::vector<uint32_t> out;
    out.reserve(static_cast<size_t>(to[0]) * to[1]);
    for (const Run& y : part[1])
        for (const Run& x : part[0])
        {
            float all = 0, sum[4] = {};
            for (size_t j = 0; j < y.share.size(); ++j)
                for (size_t i = 0; i < x.share.size(); ++i)
                {
                    const uint32_t p = px[(y.first + j) * static_cast<size_t>(w) + x.first + i];
                    const float share = y.share[j] * x.share[i], a = share * static_cast<float>(p >> 24);
                    all += share, sum[3] += a;
                    for (int c = 0; c < 3; ++c)
                        sum[c] += a * static_cast<float>((p >> (8 * c)) & 0xFF);
                }
            uint32_t p = static_cast<uint32_t>(sum[3] / all + 0.5f) << 24;
            for (int c = 0; c < 3 && sum[3] > 0; ++c)
                p |= static_cast<uint32_t>(sum[c] / sum[3] + 0.5f) << (8 * c);
            out.push_back(p);
        }
    px = std::move(out), w = to[0], h = to[1];
}

bool Make(const std::vector<uint8_t>& file, Square& out)
{
    out = Square();
    const std::vector<utf::Leaf> leaves = utf::LeavesOf(file);
    const utf::Leaf* image = utf::ModelTexture(leaves);
    int w = 0, h = 0;
    std::vector<uint32_t> px;
    if (!image)
        return out.said = leaves.empty() ? "is missing or not a model file" : "holds no texture", false;
    if (utf::ImageSides(image->data, w, h) && (w > kAbsurd || h > kAbsurd))
        return out.said = "holds a texture of " + std::to_string(w) + "x" + std::to_string(h) + ": over " + std::to_string(kAbsurd) + " px a side is not read", false;
    if (!utf::DecodeImage(image->data, w, h, px) || w < 2 || h < 2)
        return out.said = "holds a texture that is not a TGA or a DDS this reads", false;
    const int fileW = w, fileH = h;
    if (std::max(w, h) > kMost)
        Shrink(px, w, h);
    // the box of the thing itself, what lies off it nothing
    const std::vector<uint8_t> thing = Thing(px, w, h);
    int ox0 = w, ox1 = -1, oy0 = h, oy1 = -1;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (thing[static_cast<size_t>(y) * w + x])
                ox0 = std::min(ox0, x), ox1 = std::max(ox1, x + 1), oy0 = std::min(oy0, y), oy1 = std::max(oy1, y + 1);
    const int side = std::min(std::min(w, h), static_cast<int>(std::ceil(std::max(ox1 - ox0, oy1 - oy0) * 1.08f)));
    const int x0 = std::min(w - side, std::max(0, static_cast<int>(std::lround((ox0 + ox1 - side) / 2.0f))));
    const int y0 = std::min(h - side, std::max(0, static_cast<int>(std::lround((oy0 + oy1 - side) / 2.0f))));
    std::vector<int> hist(256, 0);
    out.n = side, out.argb.resize(static_cast<size_t>(side) * side);
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x)
        {
            const size_t at = static_cast<size_t>(y0 + y) * w + x0 + x;
            const uint32_t p = thing[at] ? px[at] : 0, a = p >> 24;
            out.argb[static_cast<size_t>(y) * side + x] = p;
            ++hist[std::max((p >> 16) & 0xFF, std::max((p >> 8) & 0xFF, p & 0xFF)) * a / 255];
        }
    int p98 = 255, seen = 0;
    for (int v = 255; v >= 0; --v)
        if ((seen += hist[static_cast<size_t>(v)]) * 50 >= side * side)
        {
            p98 = v;
            break;
        }
    const float gain = std::min(2.5f, std::max(1.0f, 0.95f * 255.0f / std::max(1, p98)));
    for (uint32_t& p : out.argb)
    {
        auto up = [&](uint32_t c) { return std::min(255u, static_cast<uint32_t>(c * gain + 0.5f)); };
        p = (p & 0xFF000000u) | (up((p >> 16) & 0xFF) << 16) | (up((p >> 8) & 0xFF) << 8) | up(p & 0xFF);
    }
    Surround(out);
    char b[160];
    snprintf(b, sizeof b, " %dx%d%s, the square %d px from %d,%d, lifted x %.2f", fileW, fileH, w == fileW && h == fileH ? "" : " (scaled down)", side, x0, y0, gain);
    out.said = "texture " + image->path + b;
    return true;
}
} // namespace itemicon
