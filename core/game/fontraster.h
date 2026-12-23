// FLvibed - the font half of core\game\render that needs no Direct3D device: the glyph and font types, the rasteriser
// (a face drawn by Windows' GDI at an exact pixel size, each character's inked box packed into one atlas of coverage
// bytes) and the glyph lookup. render::BuildFont rasterises here and uploads the atlas as a texture; a program with no
// game and no device (the design bench, docs\design\bench.md) rasterises the same
// way and gets the same boxes, advances and coverage. Split out of render.cpp unchanged (bench B1a, 12 Nov 2026).
#pragma once
#include "common.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace render
{
struct Glyph
{
    float u0, v0, u1, v1; // atlas coordinates
    int w, h;             // bitmap size in pixels
    int ox, oy;           // bitmap offset from the pen position (oy from the line top)
    int advance;
};

struct Font
{
    std::wstring face;
    int px = 0; // em height in pixels
    int weight = 0;
    bool italic = false; // asked of GDI with the italic flag (RasterizeFont): its italic file, else its own slant
    int ascent = 0, lineHeight = 0;
    // The face's underline (its outline metrics, as GDI draws lfUnderline): the rule's offset above the baseline in pixels
    // (negative: below) and its thickness; 0 / 0 when the face gave none (the kit then takes 1/8 and 1/16 of the em).
    int underPos = 0, underSize = 0;
    std::unordered_map<wchar_t, Glyph> glyphs;
    void* texture = nullptr; // IDirect3DTexture8 (managed pool: survives Reset)
    int texW = 0, texH = 0;
    float whiteU = 0, whiteV = 0; // a fully covered texel, for solid boxes
    std::vector<u8> coverage;     // CPU copy of the atlas alpha (software target)
    std::wstring chars;           // the characters it was built from, in their order (the atlas's packing follows it): the
                                  // design bench's pass recorder names them so the bench builds the same atlas
    // The glyphs of U+0000..U+00FF by code, copies of `glyphs`' (FillFont builds them from the whole map): GlyphFor's answer
    // with no map find for the Latin text that is nearly all of it. Read only while flatOf == glyphs.size() != 0, so a map
    // changed after FillFont (cleared, a glyph added) is read the old way; flatHas[c] = c is in the map.
    std::vector<Glyph> flat;
    std::vector<u8> flatHas;
    size_t flatOf = 0;
    // A FONT GROWS by the letters a text asks of it past those it was built with (letters.h Into): `asks` them, each once, as GlyphFor
    // met them, the first `sent` handed on; put on shelves from the row `letterRow` on, in `chars` after its `own`. `grown`: how often
    // any came (a width measured before is void). `grows`: somebody brings them (render.h TakeLetters) - one not here yet is a blank
    mutable std::wstring asks;
    size_t sent = 0, own = 0;
    int letterRow = 0, shelfX = 0, shelfY = 0, shelfH = 0;
    u32 grown = 0, build = 0; // (`build`: render.cpp's count of builds, this one's)
    void* device = nullptr;   // the device its texture is on
    bool grows = false;
    Glyph blank{}, blankSquare{};
};
constexpr unsigned kFlatGlyphs = 256; // Font::flat's codes: U+0000..U+00FF (glyphset::Base's ASCII and Latin-1)

// One rasterised font, before any texture: what render::BuildFont uploads.
struct RasterGlyph
{
    wchar_t c;
    Glyph g;  // its UVs final (in the texW x texH atlas)
    int x, y; // its box's top-left texel in the atlas
};
struct Raster
{
    bool metrics = false; // the face resolved: ascent and lineHeight are set (also when a later step failed)
    bool standIn = false; // smoothSmall asked and GDI gave no wide font: the unsmoothed letters in its place, for this run only
    int ascent = 0, lineHeight = 0;
    int underPos = 0, underSize = 0; // Font's: set with the metrics where the face has outline metrics
    int texW = 0, texH = 0;
    std::vector<RasterGlyph> glyphs; // in the order rasterised (the characters' order, '?' last, each once)
    std::vector<u8> coverage;        // texW x texH: each glyph's coverage at its box; 0 elsewhere (the 4 x 4 white block
                                     // at (0, 0) that the texture carries is not in it)
};

// Rasterises `chars` (plus '?') of `face` at `px` (the em) and `weight`, ANTIALIASED_QUALITY, coverage from the red
// channel of white on black; shelf-packs the inked boxes into an atlas 1024 / 2048 / 4096 wide (by px) after a 6-texel
// gap for the white block, 2 texels between boxes, 1 above the first shelf and before every later one (HUD 2 pads each
// glyph quad by one 0 texel: hud2_kit.cpp Glyphs). A character neither the face nor GDI's fallback holds (it draws the
// face's empty box) is left out, so GlyphFor gives its stand-in. False (logged) when GDI substitutes another face, a
// glyph bitmap cannot be made, or the atlas would pass 4096 tall. `italic`: the face asked with GDI's italic flag (its
// italic file when one answers the name, else GDI's own slant of the upright, measured 18.6-18.9 degrees: the design
// bench's type roles, U4); the game asks none (false: the call is the one it always was).
// `smoothSmall`: at the sizes where the face's own table ('gasp') asks for letters with no smoothing - Agency FB's 9 to 16
// px: GDI draws them black or white and squeezes each onto whole columns, so at 14 px N's slope fell between its two posts
// and read as H ("HAHO", "MIHE": seen live 9 Dec 2026) - the letters are drawn smoothed, their rows on the pixels as ever,
// their columns measured 16 times finer. At every other size, and for a face that asks for smoothing (all the houses'),
// nothing differs. HUD 2's renderer asks it (fontcache.h); the draw kit's windows (hud2_kit.cpp) keep the letters they were
// approved with until that renderer draws them: the flag goes then, smoothed the only way (docs\STOPGAPS.md, `smoothSmall`).
bool RasterizeFont(Raster& out, const wchar_t* face, int px, int weight, const std::wstring& chars, bool italic = false, bool smoothSmall = false);
// Several faces in ONE atlas (the design bench's type roles: a faction's five styles drawn from one texture, so HUD 2's
// text stays one layer per size): each ask rasterised as RasterizeFont would, the cells packed one face after the other
// (the atlas's width by the largest px); outs[i] = ask i's metrics and glyphs (UVs into the shared atlas, its texW / texH),
// `atlas` the shared coverage and size. False when any face fails (as RasterizeFont) or the whole does not fit.
struct FaceAsk
{
    const wchar_t* face;
    int px, weight;
    bool italic;
};
bool RasterizeFaces(std::vector<Raster>& outs, Raster& atlas, const FaceAsk* asks, size_t n, const std::wstring& chars);

// The atlas image render::BuildFont uploads (A8R8G8B8, rows `pitchPx` pixels apart): 0 everywhere, the 4 x 4 white
// block at (0, 0), each glyph's box white with its coverage as alpha. A program with no device keeps the same image.
void AtlasArgb(const Raster& r, u32* dst, size_t pitchPx);
// The font's glyph table, atlas size, white texel and coverage copy from `r` (its coverage moved out).
void FillFont(Font& font, Raster& r);
// FNV-1a 64 over bytes (the fingerprints' hashes).
unsigned long long Fnv(const void* p, size_t n, unsigned long long h = 1469598103934665603ull);
// One font's fingerprint block, the format of `hud2 fontdump` (render::FontDump): a line of the face, px, weight, metrics,
// atlas size, white texel, glyph count, the coverage's hash and `texHash` (the atlas image's), then one line per glyph
// (advance, box, offset, atlas UVs) in code point order. Equal blocks = the same raster.
std::string FontPrint(const Font& f, unsigned long long texHash);

int TextWidth(const Font& font, const std::wstring& s);
// The glyph drawn for `c`: its own; else, asked for (Font::asks), a blank where the font grows, or glyphset::Resolve's stand-in; nullptr
// when the font holds neither.
const Glyph* GlyphFor(const Font& font, wchar_t c);
// GlyphFor's finds in a font's glyph map since the start (its own character's; a stand-in's search not counted): a measure
// for the draw kit's status, one plain counter (GlyphFor runs on the drawing thread).
unsigned long long GlyphMapFinds();
} // namespace render
