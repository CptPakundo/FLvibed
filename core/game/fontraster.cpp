// The font half of the overlay renderer with no device: GDI rasterising, atlas packing, glyph lookup (fontraster.h).
#include "fontraster.h"

#include "glyphset.h"
#include "log.h"

#include <vector>

namespace render
{
namespace
{
// One rasterised character before packing: its glyph (u0 / v0 not yet set) and its inked box's coverage.
struct Cell
{
    wchar_t c;
    Glyph g;
    std::vector<u8> a;
};

// Whether the face selected into `dc` asks for letters with no smoothing at `px`: its own 'gasp' table's range (the first
// whose last size is at or past px) without the grey bit. No table: smoothed, as GDI draws it.
bool AsksUnsmoothed(HDC dc, int px)
{
    constexpr DWORD kGasp = 0x70736167; // 'gasp'
    constexpr unsigned kGrey = 2;       // (the range's "smooth" bit)
    unsigned char t[4 + 4 * 32] = {};
    DWORD n = GetFontData(dc, kGasp, 0, nullptr, 0);
    if (n == GDI_ERROR || n < 4 || GetFontData(dc, kGasp, 0, t, std::min<DWORD>(n, sizeof t)) == GDI_ERROR)
        return false;
    n = std::min<DWORD>(n, sizeof t);
    auto u16 = [&](size_t at) { return static_cast<unsigned>(t[at] << 8 | t[at + 1]); };
    const unsigned ranges = u16(2);
    for (unsigned i = 0; i < ranges && 8 + 4 * i <= n; ++i)
        if (static_cast<unsigned>(px) <= u16(4 + 4 * i))
            return !(u16(6 + 4 * i) & kGrey);
    return false;
}
// SMALL LETTERS SMOOTHED (fontraster.h `smoothSmall`): the face drawn `kAcross` times wider at the same height - GDI then
// fits its rows to the pixels as ever and its columns to a grid that much finer - and each pixel the mean of its `kAcross`
// columns; a letter's left edge on a pixel, its advance the design's, rounded, with room kept after its ink (Across).
constexpr int kAcross = 16;
constexpr int kDesignEm = 2048; // (the em the design's own widths are read at: no grid fit left to see)
struct Wide
{
    HDC design = nullptr; // the face at kDesignEm
    HFONT font = nullptr, designFont = nullptr;
    bool madeBold = false; // GDI makes the weight itself (the face's file is lighter): each letter drawn again a pixel on
    ~Wide()
    {
        if (design)
            DeleteDC(design);
        for (HFONT f : {font, designFont})
            if (f)
                DeleteObject(f);
    }
};
HFONT FaceFont(const wchar_t* face, int px, int width, int weight, bool italic)
{
    return CreateFontW(-px, width, 0, 0, weight, italic ? TRUE : 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
}
bool MakeWide(Wide& w, const wchar_t* face, int px, int weight, bool italic)
{
    w.design = CreateCompatibleDC(nullptr), w.designFont = FaceFont(face, kDesignEm, 0, weight, italic);
    TEXTMETRICW tm = {};
    if (!w.design || !w.designFont || !SelectObject(w.design, w.designFont) || !GetTextMetricsW(w.design, &tm) || tm.tmAveCharWidth <= 0)
        return false;
    constexpr DWORD kOs2 = 0x322F534F; // 'OS/2'
    unsigned char os2[6] = {};         // (its usWeightClass at byte 4)
    if (GetFontData(w.design, kOs2, 0, os2, sizeof os2) == sizeof os2)
        w.madeBold = weight >= FW_SEMIBOLD && (os2[4] << 8 | os2[5]) < FW_SEMIBOLD;
    w.font = FaceFont(face, px, MulDiv(tm.tmAveCharWidth, px * kAcross, kDesignEm), weight, italic);
    return w.font != nullptr;
}
// a letter's wide drawing (red channel, `cellW` x kAcross columns, its pen at `pad` pixels) made its smoothed cell in place:
// the first `cellW` columns of each row. `design`: its advance in fine columns. Returns its advance in pixels: the design's
// less the left edge's move, and at least half a pixel clear after the ink (the face's own fit leaves a whole one; the
// design's alone, rounded, let the Ts of "BATT" touch). A slanted letter keeps the design's: its ink leans over the next.
int Across(u32* bits, int cellW, int cellH, int pad, int design, bool madeBold, bool italic)
{
    const int wide = cellW * kAcross;
    int first = wide, end = 0, lo = wide, hi = 0; // (over half covered; any ink at all: a letter is a tenth of its cell)
    for (int y = 0; y < cellH; ++y)
    {
        const u32* from = bits + static_cast<size_t>(y) * wide;
        int l = 0, r = wide;
        while (l < r && !(from[l] & 0xFF))
            ++l;
        while (r > l && !(from[r - 1] & 0xFF))
            --r;
        if (l == r)
            continue;
        lo = std::min(lo, l), hi = std::max(hi, r);
        while (l < r && (from[l] & 0xFF) < 128)
            ++l;
        while (r > l && (from[r - 1] & 0xFF) < 128)
            --r;
        if (l < r)
            first = std::min(first, l), end = std::max(end, r);
    }
    // (its left edge down to its pixel, as the face's own fit sets it: to the nearest, a digit's 0.7 px of room went to 1 and
    // the narrow 1's 0.4 to 0, so "13" read "1 3"; an edge a hair before a pixel counts as on it)
    const int shift = first < wide ? (first + kAcross / 8) / kAcross * kAcross - first : 0;
    std::vector<int> row(static_cast<size_t>(cellW));
    const int x0 = std::max(0, (lo + shift) / kAcross - 1), x1 = std::min(cellW, (hi + shift) / kAcross + 2 + (madeBold ? 1 : 0)); // (the pixels it reaches)
    for (int y = 0; y < cellH; ++y)
    {
        const u32* from = bits + static_cast<size_t>(y) * wide;
        auto at = [&](int x) { return x >= 0 && x < wide ? static_cast<int>(from[x] & 0xFF) : 0; };
        for (int x = x0; x < x1; ++x)
        {
            int sum = 0;
            for (int k = 0; k < kAcross; ++k)
            {
                const int c = x * kAcross + k - shift;
                sum += madeBold ? std::max(at(c), at(c - kAcross)) : at(c);
            }
            row[x] = (sum + kAcross / 2) / kAcross;
        }
        for (int x = 0; x < cellW; ++x)
            bits[y * cellW + x] = static_cast<u32>(row[x]);
    }
    const int bold = madeBold ? 1 : 0, advance = (design + shift + kAcross / 2) / kAcross + bold; // (GDI's made bold is a pixel wider too)
    const int clear = end + shift - pad * kAcross + kAcross / 2;                                   // (the ink's end and half a pixel)
    return italic || !end ? advance : std::max(advance, (clear + kAcross - 1) / kAcross + bold);
}

// The face's metrics into `out` and its characters' cells (RasterizeFont's first half).
bool Cells(Raster& out, std::vector<Cell>& rs, const wchar_t* face, int px, int weight, const std::wstring& chars, bool italic, bool smoothSmall)
{
    out = Raster();
    rs.clear();
    if (px < 4)
        return false;
    HDC dc = CreateCompatibleDC(nullptr);
    HFONT hf = FaceFont(face, px, 0, weight, italic);
    if (!dc || !hf)
    {
        if (dc)
            DeleteDC(dc);
        return false;
    }
    TEXTMETRICW tm = {};
    HGDIOBJ oldFont = SelectObject(dc, hf);
    // GDI substitutes a missing face silently: refuse it, so the caller can fall back on purpose
    wchar_t got[LF_FACESIZE] = {};
    GetTextFaceW(dc, LF_FACESIZE, got);
    if (_wcsicmp(got, face) != 0)
    {
        Log("render: font %ls not available (GDI gave %ls)", face, got);
        SelectObject(dc, oldFont);
        DeleteObject(hf);
        DeleteDC(dc);
        return false;
    }
    GetTextMetricsW(dc, &tm);
    out.ascent = tm.tmAscent;
    out.lineHeight = tm.tmHeight;
    OUTLINETEXTMETRICW otm = {};
    otm.otmSize = sizeof(otm);
    if (GetOutlineTextMetricsW(dc, sizeof(otm), &otm)) // (the fixed part only: no strings asked for)
        out.underPos = otm.otmsUnderscorePosition, out.underSize = static_cast<int>(otm.otmsUnderscoreSize);
    out.metrics = true;

    Wide wide;
    const bool wants = smoothSmall && AsksUnsmoothed(dc, px), smoothed = wants && MakeWide(wide, face, px, weight, italic);
    out.standIn = wants && !smoothed;
    static bool s_saidWide = false;
    if (out.standIn && !s_saidWide)
        s_saidWide = true, Log("render: font %ls %d px: GDI gave no wide font, its small letters drawn unsmoothed", face, px);
    if (smoothed)
        SelectObject(dc, wide.font);
    const int across = smoothed ? kAcross : 1;

    // One glyph cell, rendered white on black; coverage = red channel.
    const int pad = px, cellW = px * 4, cellH = tm.tmHeight + 4;
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = cellW * across;
    bi.bmiHeader.biHeight = -cellH;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp || !bits) // GDI out of resources (or a huge px): no font rather than a write through null
    {
        Log("render: font %ls: no glyph bitmap (CreateDIBSection failed, px %d)", face, px);
        if (bmp)
            DeleteObject(bmp);
        SelectObject(dc, oldFont);
        DeleteObject(hf);
        DeleteDC(dc);
        return false;
    }
    HGDIOBJ oldBmp = SelectObject(dc, bmp);
    SetTextColor(dc, RGB(255, 255, 255));
    SetBkColor(dc, RGB(0, 0, 0));
    SetBkMode(dc, OPAQUE);

    std::wstring set = chars;
    set += L'?';
    // The box the face draws for a character neither it nor GDI's fallback holds (U+FFFF: no font's): such a character
    // stays out of the atlas, so GlyphFor gives its stand-in. A character the face lacks but GDI found elsewhere stays.
    const size_t cellBytes = static_cast<size_t>(cellW) * across * cellH * 4;
    const wchar_t noChar = 0xFFFF;
    memset(bits, 0, cellBytes);
    TextOutW(dc, pad * across, 0, &noChar, 1);
    GdiFlush();
    const std::vector<u8> box(static_cast<const u8*>(bits), static_cast<const u8*>(bits) + cellBytes);
    std::vector<WORD> index(set.size());
    const bool indexed = GetGlyphIndicesW(dc, set.c_str(), static_cast<int>(set.size()), index.data(),
                                          GGI_MARK_NONEXISTING_GLYPHS) == set.size();
    for (size_t i = 0; i < set.size(); ++i)
    {
        const wchar_t c = set[i];
        bool dup = false;
        for (const Cell& r : rs)
            dup |= r.c == c;
        if (dup)
            continue;
        memset(bits, 0, cellBytes);
        TextOutW(dc, pad * across, 0, &c, 1);
        GdiFlush();
        if (indexed && index[i] == 0xFFFF && c != L'?' && memcmp(bits, box.data(), cellBytes) == 0)
            continue;
        SIZE sz = {};
        GetTextExtentPoint32W(smoothed ? wide.design : dc, &c, 1, &sz);
        if (smoothed)
            sz.cx = Across(static_cast<u32*>(bits), cellW, cellH, pad, MulDiv(sz.cx, px * kAcross, kDesignEm), wide.madeBold, italic);
        int x0 = cellW, y0 = cellH, x1 = -1, y1 = -1;
        const u32* px32 = static_cast<const u32*>(bits);
        for (int y = 0; y < cellH; ++y)
            for (int x = 0; x < cellW; ++x)
                if (px32[y * cellW + x] & 0xFF)
                {
                    x0 = std::min(x0, x), x1 = std::max(x1, x);
                    y0 = std::min(y0, y), y1 = std::max(y1, y);
                }
        Cell r;
        r.c = c;
        r.g = {};
        r.g.advance = sz.cx;
        if (x1 >= x0)
        {
            r.g.w = x1 - x0 + 1;
            r.g.h = y1 - y0 + 1;
            r.g.ox = x0 - pad;
            r.g.oy = y0;
            r.a.resize(static_cast<size_t>(r.g.w) * r.g.h);
            for (int y = 0; y < r.g.h; ++y)
                for (int x = 0; x < r.g.w; ++x)
                    r.a[y * r.g.w + x] = static_cast<u8>(px32[(y0 + y) * cellW + x0 + x] & 0xFF);
        }
        rs.push_back(std::move(r));
    }
    SelectObject(dc, oldBmp);
    SelectObject(dc, oldFont);
    DeleteObject(bmp);
    DeleteObject(hf);
    DeleteDC(dc);
    return true;
}

// Shelf packing; a 4x4 white block first (solid boxes use it: the texture's, render::BuildFont). Every box has a 0 texel
// on each side (the first shelf starts at row 1, every later shelf at column 1): HUD 2's kit pads each glyph quad by one
// texel (hud2_kit.cpp Glyphs), which must sample 0 there, not the box's own ink through CLAMP. The parts' cells are packed
// one part after the other into one atlas (`atlas` gets its size and coverage); part i's glyphs go to outs[i] (RasterizeFaces;
// RasterizeFont is the one part, its atlas its own).
bool Pack(std::vector<Cell>* parts[], Raster* outs[], size_t n, Raster& atlas, int px)
{
    const int texW = px > 100 ? 4096 : px > 40 ? 2048 : 1024;
    int x = 6, y = 1, rowH = 4;
    for (size_t p = 0; p < n; ++p)
        for (Cell& r : *parts[p])
        {
            if (x + r.g.w + 2 > texW)
                x = 1, y += rowH + 2, rowH = 0;
            r.g.u0 = static_cast<float>(x); // pixel coordinates for now
            r.g.v0 = static_cast<float>(y);
            x += r.g.w + 2;
            rowH = std::max(rowH, r.g.h);
        }
    int texH = 64;
    while (texH < y + rowH + 2)
        texH *= 2;
    if (texH > 4096)
    {
        Log("render: font %d px does not fit the atlas", px);
        return false;
    }

    atlas.texW = texW, atlas.texH = texH;
    atlas.coverage.assign(static_cast<size_t>(texW) * texH, 0);
    for (size_t p = 0; p < n; ++p)
    {
        Raster& out = *outs[p];
        out.texW = texW, out.texH = texH;
        out.glyphs.reserve(parts[p]->size());
        for (Cell& r : *parts[p])
        {
            const int gx = static_cast<int>(r.g.u0), gy = static_cast<int>(r.g.v0);
            for (int yy = 0; yy < r.g.h; ++yy)
                for (int xx = 0; xx < r.g.w; ++xx)
                    atlas.coverage[static_cast<size_t>(gy + yy) * texW + gx + xx] = r.a[yy * r.g.w + xx];
            r.g.u0 = gx / static_cast<float>(texW);
            r.g.v0 = gy / static_cast<float>(texH);
            r.g.u1 = (gx + r.g.w) / static_cast<float>(texW);
            r.g.v1 = (gy + r.g.h) / static_cast<float>(texH);
            out.glyphs.push_back({r.c, r.g, gx, gy});
        }
    }
    return true;
}
} // namespace

bool RasterizeFont(Raster& out, const wchar_t* face, int px, int weight, const std::wstring& chars, bool italic, bool smoothSmall)
{
    std::vector<Cell> rs;
    if (!Cells(out, rs, face, px, weight, chars, italic, smoothSmall))
        return false;
    std::vector<Cell>* parts[1] = {&rs};
    Raster* outs[1] = {&out};
    return Pack(parts, outs, 1, out, px);
}

bool RasterizeFaces(std::vector<Raster>& outs, Raster& atlas, const FaceAsk* asks, size_t n, const std::wstring& chars)
{
    outs.assign(n, Raster());
    atlas = Raster();
    if (!n)
        return false;
    std::vector<std::vector<Cell>> cells(n);
    std::vector<std::vector<Cell>*> parts(n);
    std::vector<Raster*> to(n);
    int px = 0;
    for (size_t i = 0; i < n; ++i)
    {
        // (not smoothed at small sizes: the second HUD's kit draws from here; fontraster.h `smoothSmall` says what ends it)
        if (!Cells(outs[i], cells[i], asks[i].face, asks[i].px, asks[i].weight, chars, asks[i].italic, false))
            return false;
        parts[i] = &cells[i], to[i] = &outs[i], px = std::max(px, asks[i].px);
    }
    return Pack(parts.data(), to.data(), n, atlas, px);
}

static unsigned long long g_mapFinds = 0;
unsigned long long GlyphMapFinds() { return g_mapFinds; }

const Glyph* GlyphFor(const Font& f, wchar_t c)
{
    // the flat table (Font::flat): a character of the map in U+0000..U+00FF, the table built from this map; anything else -
    // not in the map, past the range, a map changed since - goes the old way below (its stand-in, the unmet list)
    const unsigned code = static_cast<unsigned>(c);
    if (code < kFlatGlyphs && f.flatOf != 0 && f.flatOf == f.glyphs.size() && f.flatHas[code])
        return &f.flat[code];
    ++g_mapFinds;
    const auto own = f.glyphs.find(c);
    if (own != f.glyphs.end())
        return &own->second;
    if (f.glyphs.empty())
        return nullptr;
    bool asked = f.asks.find(c) != std::wstring::npos;
    if (!asked && c >= 32 && f.chars.find(c) == std::wstring::npos)
        f.asks += c, asked = true;
    if (f.grows && asked && c >= 0x7F && !glyphset::Nearest(c)) // (it is on its way: its room, no "?")
        return glyphset::Square(c) ? &f.blankSquare : &f.blank;
    const wchar_t drawn = glyphset::Resolve(c, [&](wchar_t ch) { return f.glyphs.count(ch) != 0; });
    return drawn ? &f.glyphs.find(drawn)->second : nullptr;
}

// (moved here from render.cpp's BuildFont and FontDump unchanged, bench B2: the bench writes the same image and print)
void AtlasArgb(const Raster& r, u32* dst, size_t pitchPx)
{
    for (int row = 0; row < r.texH; ++row)
        memset(dst + static_cast<size_t>(row) * pitchPx, 0, static_cast<size_t>(r.texW) * 4);
    for (int yy = 0; yy < 4; ++yy)
        for (int xx = 0; xx < 4; ++xx)
            dst[static_cast<size_t>(yy) * pitchPx + xx] = 0xFFFFFFFF;
    // each glyph's box white with its coverage as alpha (the rest of the atlas 0)
    for (const RasterGlyph& g : r.glyphs)
        for (int yy = 0; yy < g.g.h; ++yy)
        {
            u32* d = dst + static_cast<size_t>(g.y + yy) * pitchPx + g.x;
            const u8* a = &r.coverage[static_cast<size_t>(g.y + yy) * r.texW + g.x];
            for (int xx = 0; xx < g.g.w; ++xx)
                d[xx] = (static_cast<u32>(a[xx]) << 24) | 0x00FFFFFF;
        }
}

void FillFont(Font& font, Raster& r)
{
    for (const RasterGlyph& g : r.glyphs)
        font.glyphs[g.c] = g.g;
    // the flat table from the whole map as it now stands (fontraster.h Font::flat)
    font.flat.assign(kFlatGlyphs, Glyph{});
    font.flatHas.assign(kFlatGlyphs, 0);
    for (const auto& g : font.glyphs)
        if (static_cast<unsigned>(g.first) < kFlatGlyphs)
            font.flat[g.first] = g.second, font.flatHas[g.first] = 1;
    font.flatOf = font.glyphs.size();
    font.coverage = std::move(r.coverage); // CPU copy for the software target
    font.texW = r.texW;
    font.texH = r.texH;
    font.underPos = r.underPos, font.underSize = r.underSize;
    font.whiteU = 2.0f / r.texW;
    font.whiteV = 2.0f / r.texH;
    // ... and what it grows by (letters.h Into): from the first row no box of its own is on
    font.own = font.chars.size(), font.asks.clear(), font.sent = 0;
    font.letterRow = 1;
    for (const RasterGlyph& g : r.glyphs)
        font.letterRow = std::max(font.letterRow, g.y + g.g.h + 2);
    font.shelfX = 1, font.shelfY = font.letterRow, font.shelfH = 0;
    const auto n = font.glyphs.find(L'n');
    font.blank = font.blankSquare = Glyph{};
    font.blank.advance = n != font.glyphs.end() ? n->second.advance : font.px / 2, font.blankSquare.advance = font.ascent;
}

unsigned long long Fnv(const void* p, size_t n, unsigned long long h)
{
    const u8* b = static_cast<const u8*>(p);
    for (size_t i = 0; i < n; ++i)
        h = (h ^ b[i]) * 1099511628211ull;
    return h;
}

std::string FontPrint(const Font& f, unsigned long long texHash)
{
    std::string face;
    for (wchar_t c : f.face)
        face += c == L' ' ? '_' : c < 128 ? static_cast<char>(c) : '?';
    char b[320];
    snprintf(b, sizeof b, "font %s px=%d weight=%d%s ascent=%d line=%d atlas=%dx%d white=%.9g,%.9g glyphs=%zu cov=%016llx tex=%016llx\n",
             face.c_str(), f.px, f.weight, f.italic ? " italic=1" : "", f.ascent, f.lineHeight, f.texW, f.texH, f.whiteU, f.whiteV, f.glyphs.size(),
             Fnv(f.coverage.data(), f.coverage.size()), texHash);
    std::string block = b;
    std::vector<wchar_t> cs;
    for (const auto& g : f.glyphs)
        cs.push_back(g.first);
    std::sort(cs.begin(), cs.end());
    for (wchar_t c : cs)
    {
        const Glyph& g = f.glyphs.at(c);
        snprintf(b, sizeof b, "  U+%04X adv=%d w=%d h=%d ox=%d oy=%d uv=%.9g,%.9g,%.9g,%.9g\n", static_cast<unsigned>(c),
                 g.advance, g.w, g.h, g.ox, g.oy, g.u0, g.v0, g.u1, g.v1);
        block += b;
    }
    return block;
}

int TextWidth(const Font& font, const std::wstring& s)
{
    int w = 0;
    for (wchar_t c : s)
        if (const Glyph* g = GlyphFor(font, c))
            w += g->advance;
    return w;
}
} // namespace render
