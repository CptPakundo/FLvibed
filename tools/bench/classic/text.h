// The native bench's text (audit 326_ unit C2; 334_): the game's own text recipe run natively through the same GDI calls,
// from the chosen install's fonts.ini and fonts, turned into drawer commands (cmd.h). Read in HD Edition 0.7.1's
// Freelancer.exe through the disassembler (tools\research\ghidra\gq.js); Freelancer-Decomp (font_imp.cpp, font_atlas.cpp,
// font_string.cpp) was the reading aid, no code is taken from it. The facts: docs\game\hud.md "The interface's text".
//   - A font (fonts.ini [TrueType]: nickname, face, fixed_height) is a LOGFONTA (weight 400, DEFAULT_CHARSET, OUT_TT_PRECIS,
//     ANTIALIASED_QUALITY) whose pixel height is fitted per screen (0x415A80 / 0x416110 / 0x416F50): the width of the
//     sentence "In the beginning the Earth was without form and void." at height round(fixed x 600), times 0.00125, is the
//     target share; the height round(fixed x H) is stepped by 1 until the sentence's width over the screen's width meets it.
//     jflp.dll (when dacom.ini loads it) makes the font code read the width H x 4 / 3 (adoxa's jflp.c ADDR_FONT*).
//   - A string is measured with GetTextExtentPointW (0x415F60) and drawn by ExtTextOutW (ETO_OPAQUE, white on black) into
//     one shared GDI bitmap of cap x cap (0x412670: cap = the exe's immediate at 0x412674, 256), read back as 16-bit 5-5-5 by
//     GetDIBits, and copied into A1R5G5B5 pages with the top bit set on every pixel that is not black (0x4127D0); a string
//     larger than the cap is cut into a grid of pages (each page a power of two: x > 64 starts at 128).
//   - Painted (0x412E50) as one screen quad per page at floor(origin) + the page's offset - 0.5, with a shadow quad first,
//     offset by 2 px when the font code's width is above 800 (else 1), coloured the string's shadow colour; the text quad
//     coloured the pass's tint. Clipped on x to the screen (or the caller's trims) and on y to the screen (0x404670).
#pragma once
#include "cmd.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace classic
{
struct FontDef // fonts.ini [TrueType]
{
    std::string nick, face;
    float fixedHeight = 0;
};

// What the font code reads of the screen: the back buffer and the width its fit and shadow use
struct TextScreen
{
    int w = 0, h = 0;
    int fontWidth = 0; // [0x610850] as the font code reads it: the width, or jflp's H x 4 / 3
    std::string how;
};

struct FontSet
{
    std::string root;
    std::vector<FontDef> defs; // in the file's order (the game's list: the first nickname wins)
    std::vector<std::string> registered; // [FontFiles] added for this process (FR_PRIVATE), as flplusplus.dll does
    int cap = 0;              // the GDI scratch's side (Freelancer.exe 0x412674)
    std::string how, error;
};
// The install's DATA\FONTS\fonts.ini (freelancer.ini [Data] fonts) and its [FontFiles] when a plugin the install loads
// registers them (flplusplus.dll in dacom.ini [Libraries]); the scratch's cap from the install's exe. False with `error`.
bool OpenFonts(const std::string& root, FontSet& out);
// The screen the font code sees for a back buffer of w x h on this install
TextScreen TextScreenOf(const std::string& root, int w, int h);
const FontDef* FindFont(const FontSet& fs, const std::string& nick);

// One fonts.ini font realised for one screen, as the game's font object does it (Init's fit, then GDI's metrics)
class GameFont
{
public:
    GameFont(const FontDef& def, const TextScreen& screen);
    ~GameFont();
    GameFont(const GameFont&) = delete;
    GameFont& operator=(const GameFont&) = delete;
    bool ok() const { return font_ != nullptr; }
    int height() const { return realized_; }     // the realised lfHeight
    int lineHeight() const;                       // TEXTMETRIC tmHeight
    int delta() const { return delta_; }          // the fit's step from round(fixed x H)
    void* hfont() const { return font_; } // the HFONT
    // GetTextExtentPointW of the font's own DC (0x415F60): {w, h}; 0 x 0 for an empty string
    void Measure(const std::wstring& s, int& w, int& h) const;
    // GetCharWidthW of one character (0x416DC0: the word wrap's advance)
    float Advance(wchar_t c) const;
    // How many characters fit in `width` px, each GetCharWidthW'd (0x4172B0: the single-line layout's test)
    int Probe(int width, const std::wstring& s) const;

private:
    bool Realize(int height);
    double Ratio(const wchar_t* s, int width);
    unsigned char lf_[60] = {}; // LOGFONTA
    void* dc_ = nullptr;   // HDC
    void* font_ = nullptr; // HFONT
    int realized_ = 0, tmHeight_ = 0, delta_ = 0;
};

// One page of a string's image: its place in the string, the part drawn, the texture (A1R5G5B5, D3DFMT 25)
struct TextPage
{
    int srcX = 0, srcY = 0, usedW = 0, usedH = 0;
    std::shared_ptr<Texture> tex;
};
struct TextImage
{
    int w = 0, h = 0; // the measured extent
    std::vector<std::vector<TextPage>> rows;
    std::string error;
};

// The shared GDI scratch (0x412670): one per process, cap x cap
class TextScratch
{
public:
    explicit TextScratch(int cap);
    ~TextScratch();
    TextScratch(const TextScratch&) = delete;
    TextScratch& operator=(const TextScratch&) = delete;
    // The string's pages (0x4127D0 as Paint asks it: no power-of-two check on the whole string; each page fresh from the
    // pool, so its size is the tile's rounded up: the game may reuse a larger page, see 334_). False with `img.error`.
    // pow2Check: the path the number faces take (0x4127D0 with 0): the extent rounded to powers of two must fit the cap
    // (else nothing), one page of that size
    bool Rasterize(const GameFont& f, const std::wstring& s, TextImage& img, bool pow2Check = false);
    int cap() const { return cap_; }

private:
    int cap_ = 0;
    void* dc_ = nullptr;  // HDC
    void* bmp_ = nullptr; // HBITMAP
    void* prev_ = nullptr;
    unsigned char* block_ = nullptr; // BITMAPINFOHEADER then the bits, one allocation as the game's
};

// A FontString's paint (0x412E50): its pages as screen quads, shadow first. `tint` and `shadowColour` are the vertex colours
// as the device gets them (D3DCOLOR); origin in pixels as the caller passes it; trims 0 = the screen.
struct TextPaint
{
    float x = 0, y = 0;
    u32 tint = 0xFFFFFFFF, shadowColour = 0xFF080808;
    bool shadow = true;
    float trimLeft = 0, trimRight = 0;
    int blend = 2; // the run's blend (0x4042C0): 0 off, 1 ONE / ONE, 2 SRCALPHA / INVSRCALPHA
    std::string tag;
};
// A Font::String's layout in its box (0x4143C0 with 0x4155C0, 0x418180 and 0x4142F0): the lines it paints and where.
// box = {x, y, width, height}; hAlign / vAlign 1 centre, 2 right / bottom, else left / top; multiLine wraps at the box's
// width (truncated to an integer) by each character's GetCharWidthW, cutting at spaces, keeping at most maxLines lines;
// a single line is the whole text when at least one character fits the width.
struct TextLine
{
    std::wstring text;
    float x = 0, y = 0; // the origin the line's paint gets
    int w = 0, h = 0;
};
std::vector<TextLine> LayoutText(const GameFont& f, const std::wstring& text, const float box[4], unsigned hAlign, unsigned vAlign,
                                 bool multiLine, int maxLines);

void PaintText(const TextImage& img, const TextPaint& p, const TextScreen& screen, const std::map<int, u32>& installRs,
               u32 stage0Mip, std::vector<DrawCmd>& out);

// A font's number face (0x413710, 0x414070): the strip "-.0123456789MK%/" drawn once as a string page, each glyph's advance
// (GetCharWidthW) and its span of the strip. A NumberString (0x414DB0) is its printf output mapped byte by byte to the
// strip's glyphs (an unknown byte is glyph 0, '-'); it is painted glyph by glyph (0x4137A0), all number strings of a face in
// one batch of quads on the strip's page.
struct NumberFace
{
    TextImage strip;
    int adv[17] = {};
    float u0[17] = {}, u1[17] = {}, v1 = 0;
    std::string error;
};
bool BuildNumberFace(TextScratch& scratch, const GameFont& f, NumberFace& face);
std::vector<u8> NumberGlyphs(const std::string& printed);
std::wstring NumberText(const std::vector<u8>& glyphs);
// The string's quads appended to `batch` (a fresh batch gets the face's page and the text pass's states)
void PaintNumber(const NumberFace& face, const std::vector<u8>& glyphs, const TextPaint& p, const TextScreen& screen,
                 const std::map<int, u32>& installRs, u32 stage0Mip, DrawCmd& batch);

// FNV-1a 64 of a page's drawn part (usedW x usedH, rows packed): the identity a string's pixels are checked by whatever the
// page's size (the game's pool may hand a larger page whose rest holds an older string)
std::string UsedHash(const Texture& t, int usedW, int usedH);
} // namespace classic
