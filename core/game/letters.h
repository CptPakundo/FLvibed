// FLvibed - the letters a face lacks: which other face draws them (Cyrillic, Greek, Polish, Chinese ... in a face made for
// the West). A letter is made only once it is met, in the face itself where it holds it, else in the first of these that does:
//   1. the program's own faces for it (Scripts: those of HUD 2's shipped types that type_scheme.tsv's `letters` rows name, each for
//      its alphabets), of each type the one nearest in slant and in the thickness of its strokes;
//   2. the install's text face (gamefont::TextFace: Arial Unicode MS, the face the original HUD writes its lists in);
//   3. Windows' own, the one made for the PC's code page first (letters.cpp kWindows);
//   and what none of them holds is an empty box (kBox), never "?".
// It is drawn on the first face's own baseline, its capitals as tall as that face's.
// A WORD IS DRAWN IN ONE FACE: the first that holds every one of its letters (FacesOf), so a Polish word in a face with no "z with
// a dot" is not two faces mixed letter by letter; only a word no face holds whole is drawn from several.
// Who keeps them: core\game\fontcache.h Letters (memory and disk). Who asks: HUD 2's renderer (h2_paint.h Atlas::RunOf), and every
// font of the draw layer (core\game\render.h TakeLetters: the draw kit, the subtitles, the options, the pad's HUD), each of a worker of
// their own (letterworker.h). The first part is pure (tests\unit\letters_test.cpp).
#pragma once
#include "common.h"
#include "fontraster.h"
#include "glyphset.h"

#include <string>
#include <utility>
#include <vector>

namespace letters
{
constexpr u8 kOwn = 0, kBox = 0xFF; // Glyph::face: the face itself; no face at all
constexpr int kFacesMost = 32;      // (one bit each in a letter's `faces`)

// a letter of the Latin Extended-A block has a near one without its mark (glyphset::Nearest), which stands in until it is made
inline bool LatinA(wchar_t c) { return c >= 0x0100 && c <= 0x017F; }
// a character a face that lacks it must be given by another: no typographic mark that a plain one stands for
inline bool Beyond(wchar_t c) { return c >= 0x7F && (LatinA(c) || !glyphset::Nearest(c)); }
// one that shows nothing and takes no room (the marks of direction, the joiners, a pair's second half)
inline bool Silent(wchar_t c)
{
    return (c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F) || (c >= 0xDC00 && c <= 0xDFFF) ||
           (c >= 0xFE00 && c <= 0xFE0F) || c == 0xFEFF;
}
// part of a word (its letters are drawn in one face); figures and signs are not
inline bool InWord(wchar_t c)
{
    if (c < 0x80)
        return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z');
    if (c < 0x0100)
        return c == 0xAA || c == 0xB5 || c == 0xBA || (c >= 0xC0 && c != 0xD7 && c != 0xF7);
    if (glyphset::Nearest(c) && !LatinA(c))
        return false;
    return c <= 0x1FFF || Silent(c) || (c >= 0x2C00 && c <= 0x2DFF) || (c >= 0x2E80 && c <= 0x2FDF) || (c >= 0x3005 && c <= 0x3007) ||
           (c >= 0x3040 && c <= 0xD7FF) || (c >= 0xF900 && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFE) || (c >= 0xFF10 && c <= 0xFFDC);
}
// what is known of a character: which faces hold it (bit f: face f), of the first `asked` in their order - a face further on is opened
// only for a word none before it holds: Windows takes seconds to open all of them the first time (measured, 22 Dec 2026)
constexpr u8 kAllAsked = 0xFF;
struct Holds
{
    wchar_t c = 0;
    u8 asked = 0;
    u32 faces = 0;
};
// the alphabet of a letter, each letter for itself, a space before it (none: a script of thousands, or no letter past the Western ones): what a
// page that will be scrolled has placed ahead (h2_window.cpp PlaceWords)
inline std::wstring Alphabet(wchar_t c)
{
    constexpr wchar_t kAlphabets[][2] = {{0x0100, 0x017F}, {0x0386, 0x03CE}, {0x0400, 0x045F}};
    std::wstring o;
    for (const auto& a : kAlphabets)
        for (wchar_t x = a[0]; c >= a[0] && c <= a[1] && x <= a[1]; ++x)
            if (x != 0x0387 && x != 0x038B && x != 0x038D && x != 0x03A2) // (a sign, and the places given to no letter)
                o += L' ', o += x;
    return o;
}
// the face each letter of a word is drawn in: the first that holds them all, else each its own first. False: some of the faces that
// may hold them all have not been asked yet
inline bool FacesOf(const Holds* const* of, size_t n, u8* face)
{
    const auto first = [](u32 bits) {
        u8 f = 0;
        for (; bits && !(bits & 1); bits >>= 1)
            ++f;
        return bits ? f : kBox;
    };
    u32 all = ~0u;
    bool asked = true;
    for (size_t i = 0; i < n; ++i)
        all &= of[i]->faces, asked = asked && of[i]->asked == kAllAsked;
    for (size_t i = 0; i < n; ++i)
        face[i] = first(all ? all : of[i]->faces);
    return all || asked;
}

// a letter made: its box and offsets on the asked face's own line
struct Glyph
{
    wchar_t c = 0;
    u8 face = kOwn;
    render::Glyph g{}; // (no texture: its uvs 0)
    std::vector<u8> a; // g.w x g.h
};
struct Set
{
    std::vector<Holds> holds;  // each character once
    std::vector<Glyph> glyphs; // each character and face once (none for the face's own below U+0100: every raster has those)
    const Holds* Of(wchar_t c) const;
    const Glyph* Of(wchar_t c, u8 face) const;
    void Take(const Set& more); // what it lacks of it, and what is known better there
};

// ---- the faces themselves (GDI; any thread)
struct Face
{
    std::wstring name;
    int weight = 400;
    bool italic = false;
    // its letters that are never used, not even where it is the face asked itself (ranges with both ends)
    std::vector<std::pair<wchar_t, wchar_t>> barred;
    // ... and those it gives where it stands in for another (none: all it holds); what it draws itself is not limited by them
    std::vector<std::pair<wchar_t, wchar_t>> gives;
};
// one of the program's own types: its faces by weight, and every name it has (a headline's face among them: barred alike)
struct Type
{
    std::vector<Face> faces;
    std::vector<std::wstring> names;
    std::vector<std::pair<wchar_t, wchar_t>> barred;
};
using Scripts = std::vector<Type> (*)();
void SetScripts(Scripts s); // the program's own (1), asked when a letter is first missing; null: none
// what `words` need of the face at `px` beyond `have`, into `out`. False: GDI does not give the face
bool Make(const Face& own, int px, const std::vector<std::wstring>& words, const Set& have, Set& out);
// the faces that stand in for this one, as text: what was made with others is not theirs (fontcache.h's files)
std::string Faces(const Face& own);

// ---- into a font of the draw layer (fontraster.h Font), as it stands: no letter it has is made or moved again
constexpr size_t kFontMost = 4096; // the letters one keeps; past them it lets all go, and what is shown is asked for again
struct Grown
{
    std::vector<render::RasterGlyph> put; // what came, each box in the atlas
    bool taller = false;                  // the atlas is another size: every v is new
    bool emptied = false;                 // the letters it had are gone first: their rows (from Font::letterRow) are empty
};
// the letters of `asked` that `made` has (null: of all it has, the last kept ones: what a font starts with)
Grown Into(render::Font& f, const Set& made, const std::wstring* asked);
} // namespace letters
