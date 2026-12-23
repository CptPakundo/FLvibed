// HUD 2's house typefaces as data (the maintainer's card of 9 Dec 2026, "Ship them with the mod"): the two files the game reads
// from EXE\FLvibed\typefaces\ (h2_housetype.cpp, the host) - the type scheme (tools\bench\type_scheme.tsv: each house's
// face, weight and slant per voice and its one size share, and the type roles) and the list of the shipped font files
// (modules\hud\data\typefaces\typefaces.tsv: each file's size, SHA-256 and the GDI families it holds). ONE reader of the
// scheme for the game and the bench (tools\bench\typescheme.h LoadTable, `flbench type` and HUD 2's library on the bench),
// on the look files' pieces (h2_lookfile.h: the lines, a row's form, the same line twice, a cell by its rule, the line
// named). Both readers are strict: one row they cannot read refuses the whole file with its line (nothing drawn from half a
// table); the host then draws the base face.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static. Light: the bench
// program includes it (no header of the painter).
#pragma once
#include "game/letters.h" // (a type as the maker of letters takes it: LettersOf)

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace h2
{
// The five voices of the type scheme (house.card.scheme, personas_r4\type\README.md section 1): Body (names and ranges in
// flow), Quiet (class line, titles, labels), Loud (the card's name, the held row, status words, counts), Italic (the closing
// rate, motion), Wide (headline numbers)
enum Voice : int
{
    kBody = 0,
    kQuiet,
    kLoud,
    kItalic,
    kWide,
    kVoices
};
// the voices' words in the scheme's rows, by Voice
inline constexpr const char* kVoiceNames[kVoices] = {"Body", "Quiet", "Loud", "Italic", "Wide"};

// one voice of a type: GDI's face name (UTF-8 in the file; 31 UTF-16 units at most, as LOGFONT holds it), lfWeight, the
// italic flag; `log` the label of its line in personas_r4\type\logs\gdi_fit_r4*.txt (the bench's `flbench type fit`)
struct TypeStyle
{
    std::string face;
    int weight = 400;
    bool italic = false;
    std::string log;
};
// a type (the scheme's faction row): its key (a house's type: h2_house.h HouseRow::type), name, family, Body's capitals as a
// per cent of the base's (FontSource::share) and its five voices (Voice order: Body Quiet Loud Italic Wide), each given
struct TypeFaction
{
    std::string key, name, family;
    int share = 100;
    TypeStyle v[kVoices];
    bool has[kVoices] = {};
};
// a type role (a role row: SCHEME.md 2's roles and the notice row): its name, voice, set in capitals, an example; `px` the em
// at 1920 x 1080 in r4.py's PX4 scene, `dim` its brightness there; `line` the mock-up line it shares ("-" none) and `room`
// that line's width in u at 1080 lines (0: not checked). The game reads its roles' voices from h2_paint.h's table (held
// equal to these rows by h2_paint_test); the bench sets its type sheets and the library's roles by them.
struct TypeRole
{
    std::string name;
    int voice = kBody;
    bool caps = false;
    std::wstring example;
    float px = 0, dim = 1;
    std::string line;
    float room = 0;
};
// a letters row: a type whose faces draw the letters another face lacks (core\game\letters.h), and which it gives, as ranges with both
// ends (what it draws itself is all it has); a barred row: letters of a type never used, not in its own words either
struct TypeLetters
{
    std::string key;
    bool barred = false;
    std::vector<std::pair<wchar_t, wchar_t>> ranges;
};
struct TypeScheme
{
    std::vector<TypeFaction> factions; // BASE (the game's own label face) included, as the file has it
    std::vector<TypeRole> roles;       // in the file's order
    std::vector<TypeLetters> letters;  // in the order asked (the barred rows among them)
};
// The scheme's rows (faction, style, role, letters, barred); every faction has its five voices. `from` names the file in `why`. False: `out`
// empty, `why` the first bad line ("<from>: line <n>: ..."), or what the whole lacks.
bool TypeSchemeRead(const std::string& text, const std::string& from, TypeScheme& out, std::string& why);
// the faction of a key; null none
const TypeFaction* TypeFactionOf(const TypeScheme& s, const std::string& key);

// a letters or barred row of the type scheme as the maker of letters takes it: `face(voice)` the host's face of a voice. The
// flowing voices stand in; the wide one is a headline's, named so that what is barred is barred in it too
template <class FaceOf> letters::Type LettersOf(const std::vector<TypeLetters>& rows, const TypeLetters& row, FaceOf&& face)
{
    letters::Type o;
    for (const TypeLetters& r : rows)
        if (r.key == row.key && r.barred)
            o.barred.insert(o.barred.end(), r.ranges.begin(), r.ranges.end());
    for (const int v : {kBody, kQuiet, kLoud, kItalic, kWide})
    {
        letters::Face f = face(v);
        o.names.push_back(f.name);
        if (!row.barred && v != kWide)
            f.gives = row.ranges, o.faces.push_back(std::move(f));
    }
    return o;
}
// one shipped font file: its name (no folder), size, SHA-256 (lower-case hex), the GDI families it holds, its licence file
struct TypefaceFile
{
    std::string file;
    uint32_t bytes = 0;
    std::string sha256;
    std::vector<std::string> families;
    std::string licence;
};
// typefaces.tsv's rows (file, bytes, sha256, families joined by "; ", licence, source). A file name with a folder in it, a
// size not a whole number, a hash not 64 hex digits or a file twice refuses the list, the line named.
bool TypefaceListRead(const std::string& text, const std::string& from, std::vector<TypefaceFile>& out, std::string& why);
} // namespace h2
