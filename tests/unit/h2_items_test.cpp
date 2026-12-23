// The items' own pictures: the reader (core\game\itemicon.h: a large file's scaled down before its thing is sought, an absurd one
// refused undecoded) and their tiles (modules\hud\src\h2\h2_itemlook.cpp: made by the host's worker where it hands one, copied into
// the texture once made; kept over a clearing; counted where there is no room). Made-up files only.
#include "../../core/game/itemicon.h"
#include "../../modules/hud/src/h2/h2_itemlook.h"

#include "test.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <vector>

namespace
{
void Put32(std::vector<uint8_t>& b, uint32_t v)
{
    for (int i = 0; i < 4; ++i)
        b.push_back(static_cast<uint8_t>(v >> (8 * i)));
}
// a model file with one texture (utf_test.cpp's layout): \Texture library\t\MIP0
std::vector<uint8_t> File(const std::vector<uint8_t>& texture)
{
    const char names[] = "\0Texture library\0t\0MIP0";
    const uint32_t node = 44, nodes = 56, strings = nodes + 4 * node, data = strings + sizeof names;
    const uint32_t rows[4][4] = {{0, 0x10, node, 0}, {1, 0x10, 2 * node, 0}, {17, 0x10, 3 * node, 0}, {19, 0x80, 0, static_cast<uint32_t>(texture.size())}};
    std::vector<uint8_t> b = {'U', 'T', 'F', ' '};
    for (const uint32_t v : {0x101u, nodes, 4 * node, 0u, node, strings, static_cast<uint32_t>(sizeof names), static_cast<uint32_t>(sizeof names), data})
        Put32(b, v);
    b.resize(nodes);
    for (const uint32_t(&r)[4] : rows)
    {
        for (const uint32_t v : {0u, r[0], r[1], 0u, r[2], 0u, r[3]})
            Put32(b, v);
        b.resize(b.size() + node - 28);
    }
    b.insert(b.end(), names, names + sizeof names);
    b.insert(b.end(), texture.begin(), texture.end());
    return b;
}
// a light square, a quarter to three quarters of an even dark ground, as a 24-bit TGA
std::vector<uint8_t> Box(int n)
{
    std::vector<uint8_t> t(18, 0);
    t[2] = 2, t[12] = static_cast<uint8_t>(n), t[13] = static_cast<uint8_t>(n >> 8), t[14] = t[12], t[15] = t[13], t[16] = 24, t[17] = 0x20;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            t.insert(t.end(), 3, 4 * x >= n && 4 * x < 3 * n && 4 * y >= n && 4 * y < 3 * n ? uint8_t(200) : uint8_t(10));
    return t;
}
h2::Picture PictureOf(const itemicon::Square& s, uint64_t key)
{
    h2::Picture p;
    p.n = s.n, p.lit = static_cast<float>(s.inner) / static_cast<float>(s.n), p.argb = s.argb, p.key = key;
    return p;
}
std::vector<std::function<void()>> g_jobs; // (the test's worker: its jobs, run when the test says)
bool Later(std::function<void()> job)
{
    g_jobs.push_back(std::move(job));
    return true;
}
} // namespace

void Test_h2_items()
{
    // a large file's picture is brought to the cap before its thing is sought: the same share of it as a small one's
    itemicon::Square small, large;
    CHECK(itemicon::Make(File(Box(64)), small) && itemicon::Make(File(Box(1024)), large));
    CHECK(small.inner == 35 && large.inner >= 4 * 34 && large.inner <= 4 * 36 && large.n <= itemicon::kMostWhole);
    CHECK(large.said.find("1024x1024 (scaled down)") != std::string::npos);
    // one over kAbsurd a side: refused by what its header claims, its sides in the reason
    std::vector<uint8_t> dds(200, 0);
    memcpy(dds.data(), "DDS ", 4), dds[13] = dds[17] = 0x10; // (4096 x 4096)
    itemicon::Square none;
    CHECK(!itemicon::Make(File(dds), none) && none.said.find("4096x4096") != std::string::npos);

    h2::ItemPic look;
    look.ramp = 0.85f, look.line = 0.035f, look.key = 0.03f, look.least = 1;
    const h2::Picture pic = PictureOf(small, 7);
    float uv[4], under[4], grow = 0;
    // no worker: made at once. A worker: asked once, nothing until its job is done and taken in, then the same texels
    h2::Atlas here, there;
    CHECK(here.ItemUv(1000, &pic, 40, look, uv, under, grow) && grow > 1 && here.ItemsMade(1000) == 0);
    g_jobs.clear(), there.later = Later;
    CHECK(!there.ItemUv(1000, &pic, 40, look, uv, under, grow) && !there.ItemUv(1000, &pic, 40, look, uv, under, grow) && g_jobs.size() == 1);
    there.ItemsBack();
    CHECK(there.ItemsMade(1000) == 0 && there.NoRoom().empty());
    g_jobs[0]();
    CHECK(!there.ItemUv(1000, &pic, 40, look, uv, under, grow)); // (made, not taken in yet: nothing changes within a frame)
    there.ItemsBack();
    CHECK(there.ItemsMade(1000) == 1 && there.ItemUv(1000, &pic, 40, look, uv, under, grow) && here.Texels() == there.Texels());
    // cleared: filled again from the tile kept, the worker not asked; not asked for since, it is let go at the next
    there.Clear();
    CHECK(there.ItemUv(1000, &pic, 40, look, uv, under, grow) && g_jobs.size() == 1);
    there.Clear(), there.Clear();
    CHECK(!there.ItemUv(1000, &pic, 40, look, uv, under, grow) && g_jobs.size() == 2);

    // what lies under, for a picture of soft texels, against every texel asked of every other: the line white, the edge black
    {
        h2::Picture soft = pic;
        const int n = soft.n, in = small.inner, left = (n - in) / 2;
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x)
            {
                const bool inside = x >= left && x < left + in && y >= left && y < left + in;
                soft.argb[static_cast<size_t>(y) * n + x] = inside ? static_cast<uint32_t>((x * 37 + y * 91) % 256) << 24 | 0x808080 : 0;
            }
        h2::Atlas a;
        CHECK(a.ItemUv(1, &soft, 40, look, uv, under, grow));
        const int line = 1, reach = 2, m = in + 2 * (reach + 1), cut = left - reach - 1;
        CHECK(static_cast<int>(lroundf(grow * static_cast<float>(in))) == m);
        const int ux = static_cast<int>(lroundf(under[0] * h2::Atlas::kW)), uy = static_cast<int>(lroundf(under[1] * static_cast<float>(a.Height())));
        int wrong = 0;
        for (int y = 0; y < m; ++y)
            for (int x = 0; x < m; ++x)
            {
                float edge = 0, white = 0;
                for (int sy = 0; sy < m; ++sy)
                    for (int sx = 0; sx < m; ++sx)
                    {
                        const float o = static_cast<float>(soft.argb[static_cast<size_t>(sy + cut) * n + sx + cut] >> 24);
                        const float d = sqrtf(static_cast<float>((sx - x) * (sx - x) + (sy - y) * (sy - y)));
                        edge = std::max(edge, std::min(1.0f, std::max(0.0f, static_cast<float>(reach) + 0.5f - d)) * o);
                        white = std::max(white, std::min(1.0f, std::max(0.0f, static_cast<float>(line) + 0.5f - d)) * o);
                    }
                const uint32_t want = static_cast<uint32_t>(edge + 0.5f) << 24 | static_cast<uint32_t>(white + 0.5f) * 0x010101u;
                wrong += a.Texels()[static_cast<size_t>(uy + y) * h2::Atlas::kW + ux + x] != want;
            }
        CHECK(wrong == 0);
    }

    // more than the texture holds: each one without room named once, and rows left for the letters
    {
        const h2::Picture big = PictureOf(large, 9);
        h2::Atlas a;
        int placed = 0;
        for (int id = 1000; id < 1200; ++id)
            placed += a.ItemUv(id, &big, 40, look, uv, under, grow) ? 1 : 0;
        CHECK(placed > 20 && placed + static_cast<int>(a.NoRoom().size()) == 200 && !a.Full() && a.Filled() <= h2::Atlas::kPicRows);
        CHECK(!a.ItemUv(1199, &big, 40, look, uv, under, grow) && placed + static_cast<int>(a.NoRoom().size()) == 200);
        a.Clear();
        CHECK(a.NoRoom().empty() && a.ItemUv(1199, &big, 40, look, uv, under, grow));
    }
}
