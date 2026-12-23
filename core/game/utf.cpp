// Reader for Freelancer UTF files: lists their leaves and decodes the images inside (uncompressed TGA, DDS).
#include "utf.h"

#include "game/choices/choices.h"

#include <algorithm>
#include <cctype>
#include <fstream>

namespace utf
{
// (o < size first: in the 32-bit game an offset near 4 GB plus 4 wraps to a small number - tests\unit\fuzz_readers_test.cpp)
static u32 U32(const std::vector<u8>& b, size_t o)
{
    u32 v = 0;
    if (o < b.size() && b.size() - o >= 4)
        memcpy(&v, &b[o], 4);
    return v;
}

std::vector<Leaf> Leaves(const std::wstring& file)
{
    std::ifstream in(choices::FileOr(file), std::ios::binary);
    if (!in)
        return {};
    const std::vector<u8> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return LeavesOf(b);
}

std::vector<Leaf> LeavesOf(const std::vector<u8>& b) { return LeavesOf(b, std::string()); }

// THE ONE WALK of these files, whatever it reads from: `b` holds the index (the whole file, or its first bytes up to the end of its node and
// string blocks), `total` is the file's size (the leaves' bounds), `read` fetches a leaf's bytes (null: they are in `b`)
using ReadFn = std::function<bool(u64 at, size_t n, std::vector<u8>& out)>;
static std::vector<Leaf> Walk(const std::vector<u8>& b, u64 total, const std::string& within, const ReadFn* read);

std::vector<Leaf> LeavesOf(const std::vector<u8>& b, const std::string& within) { return Walk(b, b.size(), within, nullptr); }

std::vector<Leaf> LeavesOf(const Source& s, const std::string& within)
{
    std::vector<u8> head;
    if (!s.read || s.size < 56 || !s.read(0, 56, head) || head.size() < 56 || memcmp(head.data(), "UTF ", 4) != 0)
        return {};
    // the index's end: the node block (+8, its size +12) and the string block (+24, its size +28), whichever ends later
    const u64 end = std::max(static_cast<u64>(U32(head, 8)) + U32(head, 12), static_cast<u64>(U32(head, 24)) + U32(head, 28));
    constexpr u64 kMostIndex = 16u << 20;
    if (end > kMostIndex)
        return {};
    const u64 have = std::min(end, s.size);
    if (have > head.size() && !s.read(0, static_cast<size_t>(have), head))
        return {};
    return Walk(head, s.size, within, &s.read);
}

static std::vector<Leaf> Walk(const std::vector<u8>& b, u64 total, const std::string& within, const ReadFn* read)
{
    std::vector<Leaf> out;
    auto wanted = [&](const std::string& path)
    {
        if (within.empty())
            return true;
        std::string low = path;
        for (char& c : low)
            c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        return low.find(within) != std::string::npos;
    };
    if (b.size() < 56 || memcmp(b.data(), "UTF ", 4) != 0)
        return out;
    // Header: +8 node block offset, +24 string block offset, +36 data block offset. Node: +0 next sibling (relative),
    // +4 name (string offset), +8 flags (0x10 directory), +16 first child (directory) or data offset (leaf), +24 size.
    const u32 nodeOff = U32(b, 8), strOff = U32(b, 24), dataOff = U32(b, 36);
    auto name = [&](u32 o)
    {
        std::string s;
        for (size_t i = strOff + o; i < b.size() && b[i] && s.size() < 256; ++i)
            s += static_cast<char>(b[i]);
        return s;
    };
    // A broken file's directory that is its own child (a cycle) grew its path by a name per round until memory ran out
    // (tests\unit\fuzz_readers_test.cpp, fixture fuzz\utf\path_cycle.bin): names stop at 256 characters, a path deeper than
    // 512 characters is not followed (real paths: under 100).
    constexpr size_t kMaxPath = 512;
    size_t kept = 0; // the bytes the leaves hold so far
    // (at most twice the file and a megabyte; read by parts, at most kMostHeld: a hostile large library holds no more)
    constexpr u64 kMostHeld = 64u << 20;
    const u64 most = read ? std::min<u64>(2 * total + (1u << 20), kMostHeld) : 2 * total + (1u << 20);
    struct Item
    {
        u32 rel;
        std::string prefix;
    };
    std::vector<Item> stack = {{0, ""}};
    int guard = 0;
    while (!stack.empty() && ++guard < 100000)
    {
        Item it = stack.back();
        stack.pop_back();
        for (u32 rel = it.rel;;)
        {
            const size_t n = nodeOff + rel;
            if (n >= b.size() || b.size() - n < 28) // (no 32-bit wrap of n + 28)
                break;
            const std::string path = it.prefix + "\\" + name(U32(b, n + 4));
            if (U32(b, n + 8) & 0x10)
            {
                kept += path.size();
                if (kept > most)
                    return out;
                if (path.size() < kMaxPath)
                    stack.push_back({U32(b, n + 16), path});
            }
            else
            {
                const u64 data = static_cast<u64>(dataOff) + U32(b, n + 16), size = U32(b, n + 24);
                if (data <= total && size <= total - data && wanted(path)) // (64-bit: no wrap of data + size)
                {
                    // a sibling cycle listed one leaf 100000 times (gigabytes; fixture fuzz\utf\path_cycle.bin): a
                    // real file's leaves never add up to more than the file
                    kept += static_cast<size_t>(size) + path.size();
                    if (kept > most)
                        return out;
                    if (!read)
                        out.push_back({path, std::vector<u8>(b.begin() + static_cast<std::ptrdiff_t>(data), b.begin() + static_cast<std::ptrdiff_t>(data + size))});
                    else if (Leaf l{path, {}}; (*read)(data, static_cast<size_t>(size), l.data) && l.data.size() == size)
                        out.push_back(std::move(l));
                }
            }
            const u32 next = U32(b, n);
            if (!next || ++guard > 100000)
                break;
            rel = next;
        }
    }
    return out;
}

bool DecodeTga(const std::vector<u8>& d, int& w, int& h, std::vector<u32>& argb)
{
    if (d.size() < 18 || d[2] != 2 || d[1] != 0)
        return false;
    const int idLen = d[0], bpp = d[16];
    w = d[12] | (d[13] << 8);
    h = d[14] | (d[15] << 8);
    const bool topDown = (d[17] & 0x20) != 0;
    const bool x555 = bpp == 16 && (d[17] & 0x0F) == 0; // (X1R5G5B5: the descriptor says no bit of it is alpha)
    const int bytes = bpp / 8;
    if ((bpp != 24 && bpp != 32 && !x555) || w <= 0 || h <= 0 ||
        18ull + idLen + static_cast<unsigned long long>(w) * h * bytes > d.size()) // (64-bit: no 32-bit wrap)
        return false;
    argb.resize(static_cast<size_t>(w) * h);
    const u8* p = d.data() + 18 + idLen;
    for (int y = 0; y < h; ++y)
    {
        const int dy = topDown ? y : h - 1 - y;
        for (int x = 0; x < w; ++x, p += bytes)
        {
            const u32 v = p[0] | static_cast<u32>(p[1]) << 8;
            argb[static_cast<size_t>(dy) * w + x] = x555 ? 0xFF000000u | Widen5(v >> 10) << 16 | Widen5(v >> 5) << 8 | Widen5(v)
                                                         : (bytes == 4 ? static_cast<u32>(p[3]) << 24 : 0xFF000000u) | static_cast<u32>(p[2]) << 16 | v;
        }
    }
    return true;
}

bool DecodeTgaMapped(const std::vector<u8>& d, int& w, int& h, std::vector<u32>& argb)
{
    if (d.size() < 18 || d[1] != 1 || d[2] != 1 || d[16] != 8)
        return false;
    const size_t idLen = d[0], first = d[3] | (d[4] << 8), count = d[5] | (d[6] << 8), entry = d[7] / 8;
    w = d[12] | (d[13] << 8);
    h = d[14] | (d[15] << 8);
    const bool topDown = (d[17] & 0x20) != 0;
    const size_t pal = 18 + idLen, pix = pal + count * entry;
    if ((entry != 3 && entry != 4) || count == 0 || w <= 0 || h <= 0 || pix + static_cast<size_t>(w) * h > d.size())
        return false;
    argb.resize(static_cast<size_t>(w) * h);
    const u8* p = d.data() + pix;
    for (int y = 0; y < h; ++y)
    {
        const int dy = topDown ? y : h - 1 - y;
        for (int x = 0; x < w; ++x, ++p)
        {
            if (*p < first || *p - first >= count)
                return argb.clear(), false;
            const u8* c = d.data() + pal + (*p - first) * entry;
            argb[static_cast<size_t>(dy) * w + x] =
                (entry == 4 ? static_cast<u32>(c[3]) << 24 : 0xFF000000u) | (static_cast<u32>(c[2]) << 16) | (static_cast<u32>(c[1]) << 8) | c[0];
        }
    }
    return true;
}

static u32 Rgb565(u16 c)
{
    const u32 r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    return ((r * 255 / 31) << 16) | ((g * 255 / 63) << 8) | (b * 255 / 31);
}

// DDS with DXT1 / DXT3 / DXT5 (or 32-bit uncompressed) to top-down 0xAARRGGBB.
bool DecodeDds(const std::vector<u8>& d, int& w, int& h, std::vector<u32>& argb)
{
    if (d.size() < 128 || memcmp(d.data(), "DDS ", 4) != 0)
        return false;
    h = static_cast<int>(U32(d, 12)), w = static_cast<int>(U32(d, 16));
    const u32 pfFlags = U32(d, 80), fourcc = U32(d, 84), bits = U32(d, 88);
    if (w <= 0 || h <= 0 || w > 8192 || h > 8192)
        return false;
    // (the pixels are allocated only once the file holds them: a header claiming 8192 x 8192 cost 256 MB of the 32-bit
    // game's memory before the size check - tests\unit\fuzz_readers_test.cpp)
    const u8* p = d.data() + 128;
    const u8* end = d.data() + d.size();
    if (!(pfFlags & 4) && bits == 32) // uncompressed BGRA
    {
        if (static_cast<size_t>(end - p) / 4 < static_cast<size_t>(w) * h) // (sizes, not pointers past the end)
            return false;
        argb.assign(static_cast<size_t>(w) * h, 0);
        for (size_t i = 0; i < argb.size(); ++i, p += 4)
            argb[i] = (static_cast<u32>(p[3]) << 24) | (p[2] << 16) | (p[1] << 8) | p[0];
        return true;
    }
    int kind = 0;
    if (fourcc == (0x00545844u | (static_cast<u32>('1') << 24)))
        kind = 1;
    else if (fourcc == (0x00545844u | (static_cast<u32>('3') << 24)))
        kind = 3;
    else if (fourcc == (0x00545844u | (static_cast<u32>('5') << 24)))
        kind = 5;
    if (!kind)
        return false;
    const int bw = (w + 3) / 4, bh = (h + 3) / 4, blockBytes = kind == 1 ? 8 : 16;
    if (static_cast<size_t>(end - p) / blockBytes < static_cast<size_t>(bw) * bh)
        return false;
    argb.assign(static_cast<size_t>(w) * h, 0);
    for (int by = 0; by < bh; ++by)
        for (int bx = 0; bx < bw; ++bx, p += blockBytes)
        {
            u8 alpha[16];
            const u8* c = p;
            if (kind == 3)
            {
                for (int i = 0; i < 16; ++i)
                    alpha[i] = static_cast<u8>(((p[i / 2] >> ((i & 1) * 4)) & 0xF) * 17);
                c = p + 8;
            }
            else if (kind == 5)
            {
                u8 a[8] = {p[0], p[1]};
                if (a[0] > a[1])
                    for (int i = 1; i < 7; ++i)
                        a[i + 1] = static_cast<u8>(((7 - i) * a[0] + i * a[1]) / 7);
                else
                {
                    for (int i = 1; i < 5; ++i)
                        a[i + 1] = static_cast<u8>(((5 - i) * a[0] + i * a[1]) / 5);
                    a[6] = 0, a[7] = 255;
                }
                unsigned long long idx = 0;
                for (int i = 0; i < 6; ++i)
                    idx |= static_cast<unsigned long long>(p[2 + i]) << (8 * i);
                for (int i = 0; i < 16; ++i)
                    alpha[i] = a[(idx >> (3 * i)) & 7];
                c = p + 8;
            }
            else
                memset(alpha, 255, sizeof(alpha));
            const u16 c0 = static_cast<u16>(c[0] | (c[1] << 8)), c1 = static_cast<u16>(c[2] | (c[3] << 8));
            u32 col[4] = {Rgb565(c0), Rgb565(c1), 0, 0};
            auto mix = [](u32 x, u32 y, int wx, int wy, int div)
            {
                u32 o = 0;
                for (int s = 0; s < 24; s += 8)
                    o |= ((((x >> s) & 0xFF) * wx + ((y >> s) & 0xFF) * wy) / div) << s;
                return o;
            };
            bool punch = false;
            if (c0 > c1 || kind != 1)
                col[2] = mix(col[0], col[1], 2, 1, 3), col[3] = mix(col[0], col[1], 1, 2, 3);
            else
                col[2] = mix(col[0], col[1], 1, 1, 2), col[3] = 0, punch = true;
            const u32 idx = c[4] | (c[5] << 8) | (c[6] << 16) | (static_cast<u32>(c[7]) << 24);
            for (int i = 0; i < 16; ++i)
            {
                const int x = bx * 4 + (i & 3), y = by * 4 + (i >> 2);
                if (x >= w || y >= h)
                    continue;
                const u32 k = (idx >> (2 * i)) & 3;
                const u32 a = punch && k == 3 ? 0 : alpha[i];
                argb[static_cast<size_t>(y) * w + x] = (a << 24) | col[k];
            }
        }
    return true;
}

const Leaf* ModelTexture(const std::vector<Leaf>& leaves)
{
    auto low = [](std::string s) {
        for (char& c : s)
            c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        return s;
    };
    auto ends = [](const std::string& p, const std::string& s) { return p.size() >= s.size() && p.compare(p.size() - s.size(), s.size(), s) == 0; };
    std::string name;
    for (const Leaf& l : leaves)
        if (name.empty() && ends(low(l.path), "\\dt_name"))
            name = low(std::string(l.data.begin(), std::find(l.data.begin(), l.data.end(), static_cast<u8>(0))));
    const Leaf* first = nullptr;
    for (const Leaf& l : leaves)
    {
        const std::string p = low(l.path);
        if (p.find("\\texture library\\") == std::string::npos || !(ends(p, "\\mip0") || ends(p, "\\mips")))
            continue;
        if (!name.empty() && p.find("\\texture library\\" + name + "\\") != std::string::npos)
            return &l;
        if (!first)
            first = &l;
    }
    return first;
}

bool ImageSides(const std::vector<u8>& d, int& w, int& h)
{
    if (d.size() >= 128 && memcmp(d.data(), "DDS ", 4) == 0)
        return h = static_cast<int>(U32(d, 12)), w = static_cast<int>(U32(d, 16)), true;
    if (d.size() < 18)
        return false;
    return w = d[12] | (d[13] << 8), h = d[14] | (d[15] << 8), true;
}

bool DecodeImage(const std::vector<u8>& d, int& w, int& h, std::vector<u32>& argb)
{
    return DecodeTga(d, w, h, argb) || DecodeTgaMapped(d, w, h, argb) || DecodeDds(d, w, h, argb);
}
} // namespace utf
