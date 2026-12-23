// HUD 2's house typefaces as data (h2_typefaces.h): the type scheme's one reader and the shipped files' list.
#include "h2_typefaces.h"

#include "h2_lookfile.h"

#include <cstdio>
#include <cstdlib>

namespace h2
{
namespace
{
// UTF-16 units of a UTF-8 text; -1 not UTF-8
int Utf16Units(const std::string& s)
{
    int n = 0;
    for (size_t i = 0; i < s.size();)
    {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const int more = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
        if (more < 0 || i + more >= s.size() + (more ? 0 : 1))
            return -1;
        for (int k = 1; k <= more; ++k)
            if ((static_cast<unsigned char>(s[i + k]) >> 6) != 2)
                return -1;
        n += more == 3 ? 2 : 1;
        i += static_cast<size_t>(more) + 1;
    }
    return n;
}
bool Hex64(const std::string& s)
{
    if (s.size() != 64)
        return false;
    for (char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
            return false;
    return true;
}

// ---- the scheme's cells by their rules (h2_lookfile.h)
constexpr lookfile::Rule VoiceRule()
{
    lookfile::Rule r;
    r.name = "voice", r.words = lookfile::Words(kVoiceNames);
    return r;
}
constexpr lookfile::Field<TypeFaction> kShare = lookfile::Number<&TypeFaction::share>("share", "%", 10, 300); // (Body's capitals: a whole per cent of the base's)
constexpr lookfile::Field<TypeStyle> kWeight = lookfile::Number<&TypeStyle::weight>("weight", "", 100, 900); // (lfWeight)
constexpr lookfile::Field<TypeStyle> kItalic = lookfile::Flag<&TypeStyle::italic>("italic");
constexpr lookfile::Field<TypeRole> kRoleCells[] = {
    lookfile::Word<&TypeRole::voice>("voice", lookfile::Words(kVoiceNames)),
    lookfile::Flag<&TypeRole::caps>("caps"),
    lookfile::Text<&TypeRole::example>("example"),
    lookfile::Number<&TypeRole::px>("px", "px", 4, 200),  // (the em at 1920 x 1080)
    lookfile::Number<&TypeRole::dim>("dim", "", 0, 1),    // (its brightness)
};
constexpr lookfile::Field<TypeRole> kRoom = lookfile::Number<&TypeRole::room>("room", "u", 0, lookfile::kWide); // (0: not checked)

TypeFaction* FactionOf(TypeScheme& s, const std::string& key)
{
    for (TypeFaction& f : s.factions)
        if (f.key == key)
            return &f;
    return nullptr;
}
bool FactionRow(TypeScheme& s, const lookfile::Cells& c, std::string& why)
{
    if (c[1].empty())
        return why = "a faction's key is empty", false;
    TypeFaction f;
    f.key = c[1], f.name = c[2], f.family = c[3];
    if (!lookfile::Put(kShare, f, c[4], why))
        return false;
    s.factions.push_back(f);
    return true;
}
bool StyleRow(TypeScheme& s, const lookfile::Cells& c, std::string& why)
{
    TypeFaction* f = FactionOf(s, c[1]);
    if (!f)
        return why = "no faction " + c[1] + " above it", false;
    int v = 0;
    if (!lookfile::ReadWhole(VoiceRule(), c[2], v, why))
        return false;
    TypeStyle st;
    const int units = Utf16Units(c[3]);
    if (units < 1 || units > 31)
        return why = "the face is not UTF-8, or empty, or longer than GDI's 31 characters", false;
    st.face = c[3], st.log = c[6];
    if (!lookfile::Put(kWeight, st, c[4], why) || !lookfile::Put(kItalic, st, c[5], why))
        return false;
    f->v[v] = st, f->has[v] = true;
    return true;
}
bool RoleRow(TypeScheme& s, const lookfile::Cells& c, std::string& why)
{
    TypeRole r;
    if (c[1].empty() || c[7].empty())
        return why = "an empty name or line (a role's line: '-' none)", false;
    r.name = c[1], r.line = c[7];
    if (!lookfile::Place(kRoleCells, r, c, 2, why) || !lookfile::Put(kRoom, r, c[8], why))
        return false;
    if (r.example.empty())
        return why = "an empty example ('-' too: a role shows one)", false;
    s.roles.push_back(r);
    return true;
}
bool LettersRow(TypeScheme& s, const lookfile::Cells& c, std::string& why)
{
    if (!FactionOf(s, c[1]))
        return why = "no faction " + c[1] + " above it", false;
    TypeLetters l;
    l.key = c[1], l.barred = c[0] == "barred";
    for (size_t at = 0; at < c[2].size(); at += 10) // (each "xxxx-xxxx", a space between two)
    {
        unsigned a = 0, b = 0;
        char end = 0;
        const std::string r = c[2].substr(at, 10);
        if (r.size() < 9 || sscanf_s(r.c_str(), "%4x-%4x%c", &a, &b, &end, 1u) < 2 || (end && end != ' ') || r[4] != '-' || a < 0x0100 || b < a)
            return why = "the letters are ranges of four-digit hexadecimal numbers from 0100 on (0370-03FF 1F00-1FFF)", false;
        l.ranges.push_back({static_cast<wchar_t>(a), static_cast<wchar_t>(b)});
    }
    if (l.ranges.empty())
        return why = "no range of letters", false;
    s.letters.push_back(l);
    return true;
}
// the rows: two lines are the same by a faction's key, a style's faction and voice, a role's name
constexpr lookfile::Row<TypeScheme> kRows[] = {
    {"faction", "faction key name family share", 5, 5, 2, FactionRow},
    {"style", "style faction voice face weight italic log", 7, 7, 3, StyleRow},
    {"role", "role name voice caps example px dim line room", 9, 9, 2, RoleRow},
    {"letters", "letters faction ranges", 3, 3, 2, LettersRow},
    {"barred", "barred faction ranges", 3, 3, 2, LettersRow},
};
// one line into the scheme (h2_lookfile.h ReadLine's steps, with no looks: the scheme is one)
bool SchemeLine(const lookfile::Line& l, lookfile::Seen& seen, TypeScheme& s, std::string& why)
{
    std::string names;
    for (const lookfile::Row<TypeScheme>& r : kRows)
    {
        if (l.c[0] != r.name)
        {
            names += std::string(names.empty() ? "" : " | ") + r.name;
            continue;
        }
        if (l.c.size() < r.least || l.c.size() > r.most)
            return why = std::string("the row is: ") + r.form, false;
        if (!seen.First(l, r.id, why))
            return false;
        if (!r.read(s, l.c, why))
            return why = l.c[0] + ": " + why, false;
        return true;
    }
    return why = "a row is " + names + ", not " + l.c[0], false;
}
} // namespace

bool TypeSchemeRead(const std::string& text, const std::string& from, TypeScheme& out, std::string& why)
{
    out = TypeScheme();
    TypeScheme s;
    std::vector<lookfile::Line> lines = lookfile::Lines(text);
    std::string draft;
    if (!lookfile::Over(lines, kRows, Drafts::Refused, draft, why)) // (a draft row: refused, the scheme takes none)
        return why = from + ": " + why, false;
    lookfile::Seen seen;
    for (const lookfile::Line& l : lines)
        if (std::string w; !SchemeLine(l, seen, s, w))
            return why = from + ": " + lookfile::Where(l) + ": " + w, false;
    if (s.factions.empty())
        return why = from + ": no faction", false;
    for (const TypeFaction& f : s.factions)
        for (int v = 0; v < kVoices; ++v)
            if (!f.has[v])
                return why = from + ": faction " + f.key + " has no " + kVoiceNames[v] + " style", false;
    out = s;
    return true;
}

const TypeFaction* TypeFactionOf(const TypeScheme& s, const std::string& key)
{
    for (const TypeFaction& f : s.factions)
        if (f.key == key)
            return &f;
    return nullptr;
}

bool TypefaceListRead(const std::string& text, const std::string& from, std::vector<TypefaceFile>& out, std::string& why)
{
    out.clear();
    std::vector<TypefaceFile> list;
    lookfile::Seen seen; // (a file twice: its name, the first cell)
    for (const lookfile::Line& l : lookfile::Lines(text))
    {
        const lookfile::Cells& c = l.c;
        const std::string where = from + ": " + lookfile::Where(l) + ": ";
        // the size: an exact whole number of bytes (not through a float: lookfile::ReadWhole is exact to 2^24 only)
        char* end = nullptr;
        const double n = c.size() > 1 && !c[1].empty() ? std::strtod(c[1].c_str(), &end) : 0;
        if (c.size() != 6 || c[0].empty() || c[0].find_first_of("\\/:") != std::string::npos || c[0] == "." || c[0] == ".." || !end ||
            *end || !(n >= 1 && n <= 64.0 * 1024 * 1024) || n != static_cast<double>(static_cast<uint32_t>(n)) || !Hex64(c[2]) ||
            c[3].empty() || c[4].empty() || c[4].find_first_of("\\/:") != std::string::npos)
            return why = where + "a row is: file (no folder), bytes (a whole number), sha256 (64 lower-case hex), families ('; '), licence, source", false;
        if (std::string w; !seen.First(l, 1, w))
            return why = where + c[0] + ": " + w, false;
        TypefaceFile f;
        f.file = c[0], f.bytes = static_cast<uint32_t>(n), f.sha256 = c[2], f.licence = c[4];
        for (size_t p = 0;;)
        {
            const size_t q = c[3].find("; ", p);
            const std::string fam = c[3].substr(p, q == std::string::npos ? std::string::npos : q - p);
            if (fam.empty())
                return why = where + "an empty family", false;
            f.families.push_back(fam);
            if (q == std::string::npos)
                break;
            p = q + 2;
        }
        list.push_back(f);
    }
    if (list.empty())
        return why = from + ": no font file listed", false;
    out = list;
    return true;
}
} // namespace h2
