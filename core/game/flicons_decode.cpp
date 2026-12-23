// Decodes the game's flat icon sheets into flicons' two atlases of white-on-alpha cells, on the CPU (flicons_decode.h).
#include "flicons_decode.h"

#include "game/choices/choices.h"
#include "utf.h"

#include <fstream>
#include <set>

namespace flicons
{
// The cells by meaning (tools\uimock\hud2.py ICON; the sheets' grids: Montage64 4 x 4 of 256 px, Montage32 8 x 8 of
// 128 px, HUD_targetingelement in 256 px pieces).
struct Cell
{
    int sheet; // 0 Montage64, 1 Montage32, 2 HUD_targetingelement
    int x, y, size;
};
static const Cell kCells[Count] = {
    {0, 0 * 256, 0 * 256, 256}, // Cruise
    {0, 1 * 256, 0 * 256, 256}, // Map
    {0, 0 * 256, 1 * 256, 256}, // Free
    {0, 2 * 256, 1 * 256, 256}, // Goto
    {0, 0 * 256, 2 * 256, 256}, // Dock
    {0, 2 * 256, 2 * 256, 256}, // Formation
    {0, 0 * 256, 3 * 256, 256}, // Comms
    {0, 3 * 256, 3 * 256, 256}, // Player
    {1, 0 * 128, 6 * 128, 128}, // Fighter
    {1, 7 * 128, 4 * 128, 128}, // Enemy
    {1, 7 * 128, 6 * 128, 128}, // Station
    {1, 0 * 128, 7 * 128, 128}, // JumpGate
    {1, 5 * 128, 6 * 128, 128}, // Lane
    {1, 2 * 128, 6 * 128, 128}, // Waypoint
    {1, 7 * 128, 7 * 128, 128}, // Planet
    {1, 1 * 128, 7 * 128, 128}, // Transport
    {1, 4 * 128, 4 * 128, 128}, // Tractor
    {1, 7 * 128, 5 * 128, 128}, // Important
    {1, 0 * 128, 4 * 128, 128}, // Info
    {1, 5 * 128, 4 * 128, 128}, // Next
    {1, 4 * 128, 6 * 128, 128}, // Star
    {1, 4 * 128, 7 * 128, 128}, // Mine
    {1, 6 * 128, 6 * 128, 128}, // Group
    {1, 5 * 128, 7 * 128, 128}, // Loot
    {1, 2 * 128, 5 * 128, 128}, // List
    {2, 0, 768, 256},           // Bracket
    {2, 0, 256, 256},           // Arrow
    {2, 256, 256, 256},         // Lead
};
static const char* const kSheets[3] = {"montage64", "montage32", "hud_targetingelement"};

// (o < size first: in the 32-bit game an offset near 4 GB plus 4 wraps to a small number - tests\unit\fuzz_readers_test.cpp)
static u32 U32(const std::vector<u8>& b, size_t o)
{
    u32 v = 0;
    if (o < b.size() && b.size() - o >= 4)
        memcpy(&v, &b[o], 4);
    return v;
}

// The MIP0 leaves of the three sheets, by a walk of the UTF tree (only those copied: the file is 18 MB). A broken file
// (a node reached twice: a cycle; more nodes than a real one has) is refused whole, with the reason in `refused`.
static bool FindSheets(const std::vector<u8>& b, std::vector<u8> out[3], const char*& refused)
{
    if (b.size() < 56 || memcmp(b.data(), "UTF ", 4) != 0)
        return false;
    const u32 nodeOff = U32(b, 8), strOff = U32(b, 24), dataOff = U32(b, 36);
    // A name is only compared with the sheets' names and "mip0" (all under 32 characters): read at most 64. Uncapped,
    // a broken file's directory that was its own next sibling, named by a 20 KB run of bytes, pushed 200000 copies of
    // that name until bad_alloc - a crash on the worker thread (fixture tests\unit\fixtures\fuzz\flicons\dir_cycle_long_name.bin).
    auto name = [&](u32 o)
    {
        std::string s;
        for (size_t i = strOff + o; i < b.size() && b[i] && s.size() < 64; ++i)
            s += static_cast<char>(tolower(b[i]));
        return s;
    };
    struct Item
    {
        u32 rel;
        int sheet; // the directory's sheet (kSheets index), -1 for any other
    };
    // A UTF file is a tree: every node is reached once. The nodes of 44 bytes cannot outnumber the file's bytes / 44
    // (the 18 MB HDE sheet file has a few hundred), so the walk is bounded by both.
    const size_t maxNodes = b.size() / 44 + 1;
    std::set<size_t> seen;
    std::vector<Item> stack = {{0, -1}};
    while (!stack.empty())
    {
        const Item it = stack.back();
        stack.pop_back();
        for (u32 rel = it.rel;;)
        {
            const size_t n = nodeOff + rel;
            if (n >= b.size() || b.size() - n < 28) // (no 32-bit wrap of n + 28)
                break;
            if (!seen.insert(n).second)
            {
                refused = "its UTF tree has a cycle (a node reached twice)";
                return false;
            }
            if (seen.size() > maxNodes)
            {
                refused = "its UTF tree has more nodes than the file can hold";
                return false;
            }
            const std::string nm = name(U32(b, n + 4));
            if (U32(b, n + 8) & 0x10)
            {
                int sheet = -1;
                for (int s = 0; s < 3; ++s)
                    if (nm == kSheets[s])
                        sheet = s;
                stack.push_back({U32(b, n + 16), sheet});
            }
            else if (nm == "mip0")
                for (int s = 0; s < 3; ++s)
                    if (it.sheet == s)
                    {
                        const size_t data = dataOff + U32(b, n + 16), size = U32(b, n + 24);
                        if (data <= b.size() && size <= b.size() - data) // (no 32-bit wrap of data + size: fixture
                                                                          // fuzz\flicons\leaf_size_wrap.bin)
                            out[s].assign(b.begin() + data, b.begin() + data + size);
                    }
            const u32 next = U32(b, n);
            if (!next)
                break;
            rel = next;
        }
    }
    return !out[0].empty() || !out[1].empty() || !out[2].empty();
}

// One sheet cell resampled into an atlas cell: white, alpha = coverage; on the icon sheets a dark pixel counts as none
// (their thin dark outlines: the mock-up's luminance cut at 30), the targeting element is alpha only. The cell grid is
// in fractions of the sheet (`k` = the sheet's size / 1024: HDE's sheets are 1024, vanilla's 256 - the same grid, the
// same meanings, verified 25 Oct 2026): box-filtered down when the sheet's cell is larger than the atlas cell, sampled
// bilinearly up when smaller.
static u32 Coverage(u32 p, bool lumaCut)
{
    u32 a = p >> 24;
    if (lumaCut && (((p >> 16) & 0xFF) * 299 + ((p >> 8) & 0xFF) * 587 + (p & 0xFF) * 114) / 1000 <= 30)
        a = 0;
    return a;
}

static void Blit(const std::vector<u32>& src, int sw, int sh, const Cell& c, bool lumaCut, std::vector<u32>& dst,
                 int dw, int dx, int dy, int cell, float k)
{
    const int cx = static_cast<int>(c.x * k + 0.5f), cy = static_cast<int>(c.y * k + 0.5f),
              cs = static_cast<int>(c.size * k + 0.5f);
    if (cs < 2 || cx + cs > sw || cy + cs > sh)
        return;
    const int f = cs / cell;
    for (int y = 0; y < cell; ++y)
        for (int x = 0; x < cell; ++x)
        {
            u32 a = 0;
            if (f >= 1) // down: the mean over the f x f source pixels
            {
                u32 sum = 0;
                for (int yy = 0; yy < f; ++yy)
                    for (int xx = 0; xx < f; ++xx)
                        sum += Coverage(src[static_cast<size_t>(cy + y * f + yy) * sw + cx + x * f + xx], lumaCut);
                a = sum / (f * f);
            }
            else // up: bilinear between the four nearest source pixels (inside the cell)
            {
                const float fx = std::min(std::max((x + 0.5f) * cs / cell - 0.5f, 0.0f), cs - 1.001f);
                const float fy = std::min(std::max((y + 0.5f) * cs / cell - 0.5f, 0.0f), cs - 1.001f);
                const int x0 = static_cast<int>(fx), y0 = static_cast<int>(fy);
                const float tx = fx - x0, ty = fy - y0;
                auto at = [&](int xx, int yy)
                { return static_cast<float>(Coverage(src[static_cast<size_t>(cy + yy) * sw + cx + xx], lumaCut)); };
                const float v = (at(x0, y0) * (1 - tx) + at(x0 + 1, y0) * tx) * (1 - ty) +
                                (at(x0, y0 + 1) * (1 - tx) + at(x0 + 1, y0 + 1) * tx) * ty;
                a = static_cast<u32>(v + 0.5f);
            }
            dst[static_cast<size_t>(dy + y) * dw + dx + x] = a ? (a << 24) | 0xFFFFFF : 0;
        }
}

static bool Decode(const std::vector<u8>& d, int& w, int& h, std::vector<u32>& px)
{
    return utf::DecodeTga(d, w, h, px) || utf::DecodeDds(d, w, h, px);
}

bool DecodeAtlas(const std::vector<u8>& b, Atlas& out)
{
    std::vector<u8> leaf[3];
    out.refused = nullptr;
    if (!FindSheets(b, leaf, out.refused))
        return false;
    std::vector<u32> big(static_cast<size_t>(kBigW) * kBigH, 0), smallPx(static_cast<size_t>(kSmallW) * kSmallH, 0);
    int got = 0, sheetPx = 0;
    for (int s = 0; s < 3; ++s)
    {
        int w = 0, h = 0;
        std::vector<u32> px;
        if (leaf[s].empty() || !Decode(leaf[s], w, h, px))
            continue;
        // the grids are fractions of the (square) sheet: the cell boxes scale with it (HDE 1024, vanilla 256)
        if (w != h || w < 128 || (w & (w - 1)) != 0)
            continue;
        const float k = w / 1024.0f;
        for (int i = 0; i < Count; ++i)
            if (kCells[i].sheet == s)
            {
                const int col = i % kCols, row = i / kCols;
                Blit(px, w, h, kCells[i], s != 2, big, kBigW, col * kBig, row * kBig, kBig, k);
                Blit(px, w, h, kCells[i], s != 2, smallPx, kSmallW, col * kSmall, row * kSmall, kSmall, k);
                ++got;
            }
        sheetPx = std::max(sheetPx, w);
    }
    if (!got)
        return false;
    out.bigPx.swap(big);
    out.smallPx.swap(smallPx);
    out.sheetPx = sheetPx;
    return true;
}

bool ReadAtlas(const std::wstring& path, Atlas& out)
{
    std::ifstream in(choices::FileOr(path), std::ios::binary);
    if (!in)
        return false;
    const std::vector<u8> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return DecodeAtlas(b, out);
}
} // namespace flicons
