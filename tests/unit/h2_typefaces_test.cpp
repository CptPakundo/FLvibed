// modules\hud\src\h2\h2_typefaces.h (the house typefaces shipped with the mod, the maintainer's card 9 Dec 2026): the real
// type scheme (tools\bench\type_scheme.tsv) reads whole, 13 types of five voices each; the real list
// (modules\hud\data\typefaces\typefaces.tsv) reads whole, every listed file is there with its size and SHA-256 and its
// licence beside it, and every face a house voice names comes from a listed file (so the game can load each house whole);
// the readers refuse a bad row of either file with its line (nothing half read).
#include "../../modules/hud/src/h2/h2_typefaces.h"
#include "game/fontsource.h"

#include "test.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>

namespace
{
bool ReadText(const std::string& path, std::string& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}
} // namespace

void Test_h2_typefaces()
{
    using namespace h2;
    const std::string root = g_test.fixtures + "\\..\\..\\..\\", folder = root + "modules\\hud\\data\\typefaces\\";
    std::string text, why;

    // ---- the real scheme
    TypeScheme s;
    CHECK(ReadText(root + "tools\\bench\\type_scheme.tsv", text));
    CHECK(TypeSchemeRead(text, "type_scheme.tsv", s, why));
    CHECK(why.empty());
    CHECK(s.factions.size() == 13);
    const TypeFaction* li = TypeFactionOf(s, "LI");
    CHECK(li && li->share == 101 && li->v[kBody].face == "Big Shoulders SemiBold" && li->v[kItalic].italic);
    const TypeFaction* br = TypeFactionOf(s, "BR");
    CHECK(br && br->v[kLoud].face == "Cabin" && br->v[kLoud].weight == 700 && !br->v[kLoud].italic);
    CHECK(TypeFactionOf(s, "BASE") && !TypeFactionOf(s, "XX"));
    // (the role rows too: the bench's sheets and roles read the same reader; 29 until 12 Dec, then "Filter tab name" (32008b60f)
    // and "Icon name" (f1f287bd8))
    CHECK(s.roles.size() == 31 && s.roles[0].name == "Target card: name" && s.roles[0].voice == kLoud && !s.roles[0].caps &&
          s.roles[0].px == 31 && s.roles[0].line == "card_top");

    // ---- the real list: every file there, its size and hash; its licence beside it
    std::vector<TypefaceFile> list;
    CHECK(ReadText(folder + "typefaces.tsv", text));
    CHECK(TypefaceListRead(text, "typefaces.tsv", list, why));
    CHECK(list.size() == 38);
    std::vector<std::string> families;
    for (const TypefaceFile& f : list)
    {
        std::string bytes, lic;
        const bool there = ReadText(folder + f.file, bytes);
        CHECK(there);
        CHECK(bytes.size() == f.bytes);
        CHECK(fontsrc::Sha256Hex(bytes.data(), bytes.size()) == f.sha256);
        CHECK(ReadText(folder + f.licence, lic) && lic.size() > 1000);
        if (!there || bytes.size() != f.bytes)
            fprintf(stderr, "  typefaces.tsv: %s\n", f.file.c_str());
        families.insert(families.end(), f.families.begin(), f.families.end());
    }
    // every house voice's face is a family of a listed file (BASE: the game's own Agency FB, not shipped)
    for (const TypeFaction& t : s.factions)
        for (int v = 0; v < kVoices && t.key != "BASE"; ++v)
        {
            const bool shipped = std::find(families.begin(), families.end(), t.v[v].face) != families.end();
            CHECK(shipped);
            if (!shipped)
                fprintf(stderr, "  %s voice %d: %s not in typefaces.tsv\n", t.key.c_str(), v, t.v[v].face.c_str());
        }

    // ---- refusals: the whole file, with its line
    const std::string head = "faction\tLI\tLIBERTY\tBig Shoulders\t101\n";
    std::string five;
    for (const char* v : {"Body", "Quiet", "Loud", "Italic", "Wide"})
        five += std::string("style\tLI\t") + v + "\tBig Shoulders\t400\t0\tlog\n";
    CHECK(TypeSchemeRead(head + five, "t", s, why) && s.factions.size() == 1);
    CHECK(!TypeSchemeRead(head + five.substr(five.find('\n') + 1), "t", s, why) && why.find("has no Body") != std::string::npos &&
          s.factions.empty());
    CHECK(!TypeSchemeRead(head + five + "style\tKU\tBody\tX\t400\t0\tlog\n", "t", s, why) && why.find("t: line 7:") == 0);
    CHECK(!TypeSchemeRead(head + five + five.substr(0, five.find('\n') + 1), "t", s, why) &&
          why.find("the same line as line 2") != std::string::npos);
    CHECK(!TypeSchemeRead("faction\tLI\tL\tB\t5\n" + five, "t", s, why));
    CHECK(!TypeSchemeRead(head + "style\tLI\tBody\tABCDEFGHIJKLMNOPQRSTUVWXYZ0123456\t400\t0\tlog\n", "t", s, why) &&
          why.find("31") != std::string::npos);
    CHECK(!TypeSchemeRead(head + five + "colour\tx\n", "t", s, why));
    // (the look files' cells: a weight is a whole number, italic 0 | 1 | off | on; a draft row is the bench's looks' alone)
    CHECK(!TypeSchemeRead(head + "style\tLI\tBody\tBig Shoulders\t400.5\t0\tlog\n" + five.substr(five.find('\n') + 1), "t", s, why) &&
          why.find("t: line 2: style: weight") == 0);
    CHECK(TypeSchemeRead(head + "style\tLI\tBody\tBig Shoulders\t400\ton\tlog\n" + five.substr(five.find('\n') + 1), "t", s, why) &&
          s.factions[0].v[kBody].italic);
    CHECK(!TypeSchemeRead(head + five + "draft\tmine\n", "t", s, why) && why.find("t: line 7: a draft row") == 0);
    CHECK(!TypeSchemeRead("", "t", s, why));
    const std::string hash(64, 'a'), row = "a.ttf\t10\t" + hash + "\tA; A Bold\tOFL.txt\thttps://x\n";
    CHECK(TypefaceListRead("# c\n" + row, "l", list, why) && list.size() == 1 && list[0].families.size() == 2 && list[0].bytes == 10);
    CHECK(!TypefaceListRead(row + row, "l", list, why) && why.find("the same line as line 1") != std::string::npos && list.empty());
    CHECK(!TypefaceListRead("..\\a.ttf\t10\t" + hash + "\tA\tOFL.txt\tx\n", "l", list, why));
    CHECK(!TypefaceListRead("a.ttf\t10\t" + std::string(64, 'G') + "\tA\tOFL.txt\tx\n", "l", list, why));
    CHECK(!TypefaceListRead("a.ttf\tten\t" + hash + "\tA\tOFL.txt\tx\n", "l", list, why));
    CHECK(!TypefaceListRead("a.ttf\t10\t" + hash + "\tA\tOFL.txt\n", "l", list, why));
    CHECK(!TypefaceListRead("# only a comment\n", "l", list, why));
}
