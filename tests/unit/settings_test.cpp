// The settings registry's parsing (core\settings.h Apply): numbers, clamping, and failing closed on what does not parse
// (a hand-edited ini: "nan", "inf", "1e10" into an unclamped int, a word) - the setting then keeps its value.
#include <windows.h>

#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <string>

#include "settings.h"

#include "test.h"

// ---- a changed default has its carry (bundle 12 idea 5, 17 Nov 2026). A saved ini holds every key, defaults included, so a
// default changed after a release reaches no player with a file unless a carry row says so (settings.h Carry); one such
// change in the release history (font, 0.4.6) was carried by hand only after a player noticed. docs\SETTINGS.md (generated:
// every default, and the carry rows under "Carried defaults") against tests\unit\fixtures\settings_release_defaults.tsv (the
// defaults at the last release, tools\build\settings_table.ps1 -ReleaseDefaults): each changed default needs a carry row from the
// release's default to the new one, or a no-carry line with its reason in the fixture.
namespace
{
std::string Trimmed(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t`");
    return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(" \t`") - a + 1);
}

// A markdown table row's cells (a "\|" stays inside its cell).
std::vector<std::string> Cells(const std::string& line)
{
    std::vector<std::string> out;
    std::string cell;
    for (size_t i = 0; i < line.size(); ++i)
        if (line[i] == '|' && (i == 0 || line[i - 1] != '\\'))
            out.push_back(Trimmed(cell)), cell.clear();
        else
            cell += line[i];
    out.push_back(Trimmed(cell));
    if (!out.empty())
        out.erase(out.begin()); // (before the first '|')
    return out;
}

// Two defaults as the files hold them: numbers by value ("90" = "90.0"), true / on = 1, false / off = 0, words without case.
bool SameDefault(std::string a, std::string b)
{
    for (std::string* s : {&a, &b})
    {
        for (char& c : *s)
            c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        if (*s == "true" || *s == "on")
            *s = "1";
        else if (*s == "false" || *s == "off")
            *s = "0";
    }
    char *ea = nullptr, *eb = nullptr;
    const double x = strtod(a.c_str(), &ea), y = strtod(b.c_str(), &eb);
    if (!a.empty() && !b.empty() && *ea == 0 && *eb == 0)
        return x == y;
    return a == b;
}

std::vector<std::string> CarryProblems(const std::vector<std::string>& doc, const std::vector<std::string>& fixture)
{
    struct Carried
    {
        std::string id, oldValue, newValue;
    };
    std::vector<std::pair<std::string, std::string>> now; // "Section.key" -> default
    std::vector<Carried> carried;
    std::string section;
    bool carryTable = false;
    for (const std::string& l : doc)
    {
        if (l.rfind("## ", 0) == 0)
        {
            const size_t a = l.find('['), b = l.find(']');
            section = l.rfind("## [", 0) == 0 && b != std::string::npos ? l.substr(a + 1, b - a - 1) : "";
            carryTable = l == "## Carried defaults";
            continue;
        }
        if (l.rfind("| ", 0) != 0 || l.rfind("|---", 0) == 0)
            continue;
        const std::vector<std::string> c = Cells(l);
        if (!section.empty() && c.size() >= 4 && c[0] != "Setting")
            now.push_back({section + "." + c[0], c[3]});
        else if (carryTable && c.size() >= 5 && c[0] != "Section")
            carried.push_back({c[0] + "." + c[1], c[3], c[4]});
    }
    std::vector<std::string> out;
    for (const std::string& f : fixture)
    {
        if (f.empty() || f[0] == '#' || f.rfind("no-carry\t", 0) == 0)
            continue;
        const size_t t1 = f.find('\t'), t2 = t1 == std::string::npos ? t1 : f.find('\t', t1 + 1);
        if (t2 == std::string::npos)
        {
            out.push_back("fixture line without three fields: " + f);
            continue;
        }
        const std::string id = f.substr(0, t1) + "." + f.substr(t1 + 1, t2 - t1 - 1), was = f.substr(t2 + 1);
        for (const auto& n : now)
        {
            if (n.first != id || SameDefault(n.second, was))
                continue;
            bool ok = false;
            for (const Carried& c : carried)
                ok = ok || (c.id == id && SameDefault(c.oldValue, was) && SameDefault(c.newValue, n.second));
            for (const std::string& g : fixture) // no-carry<TAB>section<TAB>key<TAB>new default<TAB>reason
                if (g.rfind("no-carry\t", 0) == 0)
                {
                    std::vector<std::string> p(1);
                    for (char ch : g)
                        if (ch == '\t')
                            p.push_back("");
                        else
                            p.back() += ch;
                    ok = ok || (p.size() >= 5 && p[1] + "." + p[2] == id && SameDefault(p[3], n.second) && !Trimmed(p[4]).empty());
                }
            if (!ok)
                out.push_back(id + ": default " + was + " at the last release, " + n.second +
                              " now - a carry row (settings.h Carry) or a no-carry line in tests\\unit\\fixtures\\settings_release_defaults.tsv");
        }
    }
    return out;
}
} // namespace

void Test_settings()
{
    bool b = false;
    int i = 7, u = 3;
    float f = 0.5f;
    const settings::Def defs[] = {
        {"b", settings::Bool, &b, 0, 1, ""},
        {"i", settings::Int, &i, 0, 10, ""},
        {"u", settings::Int, &u, 0, 0, ""}, // unclamped
        {"f", settings::Float, &f, 0.1f, 2, ""},
    };
    const settings::Def &db = defs[0], &di = defs[1], &du = defs[2], &df = defs[3];
    // numbers as before: "1", "0.5", truncation, clamping
    CHECK(settings::Apply(db, "1") && b);
    CHECK(settings::Apply(db, "0") && !b);
    CHECK(settings::Apply(di, "4.9") && i == 4);
    CHECK(settings::Apply(di, "99") && i == 10);
    CHECK(settings::Apply(df, "5") && f == 2.0f);
    CHECK(settings::Apply(df, " 1.5 ") && f == 1.5f);
    CHECK(settings::Apply(di, "3 ; a note") && i == 3); // a hand-edited ini line
    // words for bools
    CHECK(settings::Apply(db, "true") && b);
    CHECK(settings::Apply(db, "OFF") && !b);
    // fails closed: the value stays
    CHECK(!settings::Apply(df, "nan") && f == 1.5f);
    CHECK(!settings::Apply(df, "inf") && f == 1.5f);
    CHECK(!settings::Apply(di, "abc") && i == 3);
    CHECK(!settings::Apply(di, "") && i == 3);
    CHECK(!settings::Apply(di, "2x") && i == 3);
    CHECK(!settings::Apply(db, "maybe") && !b);
    // an unclamped int never goes through an undefined float -> int conversion
    CHECK(settings::Apply(du, "1e10") && u == 2147483647);
    CHECK(settings::Apply(du, "-1e10") && u == -2147483647);

    // Check: what Apply would make of a value, the live value untouched (the log's check of a hand-edited ini)
    {
        i = 3, f = 1.5f, b = false;
        std::string as;
        CHECK(settings::Check(di, "4") == settings::Ok && i == 3);
        CHECK(settings::Check(di, "99", &as) == settings::Clamped && as == "10" && i == 3);
        CHECK(settings::Check(di, "-1", &as) == settings::Clamped && as == "0");
        CHECK(settings::Check(di, "abc") == settings::Bad && i == 3);
        CHECK(settings::Check(du, "1e10") == settings::Ok); // unclamped: no range to leave
        CHECK(settings::Check(df, "0.1") == settings::Ok);  // its min 0.1f, compared as a float
        CHECK(settings::Check(df, "5", &as) == settings::Clamped && as == "2" && f == 1.5f);
        CHECK(settings::Check(df, "1e300", &as) == settings::Clamped && as == "2");
        CHECK(settings::Check(df, "nan") == settings::Bad);
        CHECK(settings::Check(db, "maybe") == settings::Bad && settings::Check(db, "on") == settings::Ok && !b);
        CHECK(settings::Check(di, "3 ; a note") == settings::Ok);
    }

    // carried defaults (settings::Carried; the subtitles' font row of 0.4.6, issue 82): a file below the row's revision
    // that holds the old default reads as the new one; another value, a current file and another key stay
    const settings::Carry carry[] = {{1, "font", "0", "2"}};
    CHECK(settings::Carried(carry, 1, 0, "font", "0") == "2"); // pre-0.4.6 file (no settings_rev) with 0 -> 2
    CHECK(settings::Carried(carry, 1, 0, "font", "1") == "1"); // pre-0.4.6 file with Segoe UI -> kept
    CHECK(settings::Carried(carry, 1, 1, "font", "0") == "0"); // current file: 0 was picked -> kept
    CHECK(settings::Carried(carry, 1, 0, "size", "0") == "0"); // another key
    // no file: Load reads no key, so the struct's default (2) stands
    int font = 2;
    const settings::Def fontDef[] = {{"font", settings::Int, &font, 0, 2, ""}};
    settings::Load("Subtitles", "Z:\\no\\such\\dir\\FLSubtitles.ini", fontDef, 1, carry, 1);
    CHECK(font == 2);
    // a file carried is rewritten at once (the new value and the revision), so a value set by hand after it stays; a row this
    // reader does not register is rewritten too (one reader of one row must not leave another row's old default behind)
    {
        const std::string ini = TempPath("settings_carry.ini");
        const settings::Carry two[] = {{1, "font", "0", "2"}, {1, "size", "0", "5"}};
        int got = -1;
        const settings::Def one[] = {{"font", settings::Int, &got, 0, 2, ""}};
        auto key = [&](const char* k) {
            char b[64] = {};
            GetPrivateProfileStringA("Subtitles", k, "", b, sizeof(b), ini.c_str());
            return std::string(b);
        };
        CHECK(WriteTextFile(ini, "[Subtitles]\nfont = 0\nsize = 0\n"));
        settings::Load("Subtitles", ini, one, 1, two, 2);
        CHECK(got == 2 && key("font") == "2" && key("size") == "5" && key(settings::kRevKey) == "1");
        CHECK(WriteTextFile(ini, "[Subtitles]\nfont = 0\nsettings_rev = 1\n")); // (set by hand after the carry)
        settings::Load("Subtitles", ini, one, 1, two, 2);
        CHECK(got == 0 && key("font") == "0");
        CHECK(WriteTextFile(ini, "[Subtitles]\nfont = 1\n")); // (nothing to carry: the revision alone, so a 0 set by hand later stays)
        settings::Load("Subtitles", ini, one, 1, two, 2);
        CHECK(got == 1 && key("font") == "1" && key(settings::kRevKey) == "1");
        DeleteFileA(ini.c_str());
    }

    // settings merged into one (settings::Merge; chat_layout_narrow / chat_layout_wide -> chat_layout, OW 4 Dec 21:39
    // "Migrate silently"): the least of the old keys' values when the file lacks the new key; nothing when it has it
    {
        std::string v;
        const std::string both[] = {"1", "1"}, mixed[] = {"1", "0"}, one[] = {"0"}, junk[] = {"x", "1"};
        CHECK(settings::MergedValue(false, both, 2, v) && v == "1");   // the defaults
        CHECK(settings::MergedValue(false, mixed, 2, v) && v == "0");  // a 0 chosen in either stays
        CHECK(settings::MergedValue(false, one, 1, v) && v == "0");    // one old key alone
        CHECK(settings::MergedValue(false, junk, 2, v) && v == "1");   // a value that does not parse is no vote
        CHECK(!settings::MergedValue(true, mixed, 2, v));              // the file holds the new key: as written
        CHECK(!settings::MergedValue(false, nullptr, 0, v));           // no old key: the default stands
        // on a file: an old file migrates once (the new key written, the old keys dropped), and a later change survives
        const std::string ini = g_test.temp + "\\settings_merge.ini"; // (the run's own folder: runs side by side never share it)
        DeleteFileA(ini.c_str());
        WritePrivateProfileStringA("Subtitles", "chat_layout_narrow", "0", ini.c_str());
        WritePrivateProfileStringA("Subtitles", "chat_layout_wide", "1", ini.c_str());
        int layout = 1;
        const settings::Def defs[] = {{"chat_layout", settings::Int, &layout, 0, 1, ""}};
        const settings::Merge merge[] = {{"chat_layout", {"chat_layout_narrow", "chat_layout_wide"}}};
        settings::Load("Subtitles", ini, defs, 1), settings::ApplyMerges("Subtitles", ini, defs, 1, merge, 1);
        char buf[16] = {};
        CHECK(layout == 0 && GetPrivateProfileIntA("Subtitles", "chat_layout", -1, ini.c_str()) == 0);
        CHECK(GetPrivateProfileStringA("Subtitles", "chat_layout_narrow", "", buf, sizeof(buf), ini.c_str()) == 0 &&
              GetPrivateProfileStringA("Subtitles", "chat_layout_wide", "", buf, sizeof(buf), ini.c_str()) == 0);
        layout = 1, settings::Save("Subtitles", ini, defs, 1); // the player changes it back
        layout = 0, settings::Load("Subtitles", ini, defs, 1), settings::ApplyMerges("Subtitles", ini, defs, 1, merge, 1);
        CHECK(layout == 1);
        DeleteFileA(ini.c_str());
        // a retired switch whose values mean others (the autopilot's auto_fire -> role: off = it flies, you shoot = 1; on = the default 0)
        const settings::Merge role[] = {{"role", {"auto_fire"}, {"1", "0"}}};
        for (const char* was : {"0", "1", "false", "true"})
        {
            const bool off = *was == '0' || *was == 'f';
            CHECK(settings::MergedValue(false, std::vector<std::string>{was}.data(), 1, v, role[0].as) && v == (off ? "1" : "0"));
            WritePrivateProfileStringA("Autopilot", "auto_fire", was, ini.c_str());
            int does = 0;
            const settings::Def def[] = {{"role", settings::Int, &does, 0, 2, ""}};
            settings::Load("Autopilot", ini, def, 1), settings::ApplyMerges("Autopilot", ini, def, 1, role, 1);
            CHECK(does == (off ? 1 : 0));
            CHECK(GetPrivateProfileStringA("Autopilot", "auto_fire", "", buf, sizeof(buf), ini.c_str()) == 0);
            DeleteFileA(ini.c_str());
        }
    }

    // a changed default has its carry (CarryProblems): the rule on made-up files, then on the repository's own
    {
        const std::vector<std::string> doc = {"## [Subtitles] - EXE\\FLSubtitles.ini [Subtitles] (3 keys)", "",
                                              "| Setting | Type | Range | Default | Where in the game | What it does |",
                                              "|---|---|---|---|---|---|",
                                              "| `font` | int | 0 .. 2 | 2 | SUBTITLES > TEXT > Font | the face \\| a pipe |",
                                              "| `enabled` | bool | 0 \\| 1 | true | SUBTITLES > Subtitles | on |",
                                              "| `stack_fit` | float | 0.5f .. 1 | 0.7 | file only | shrink |", "",
                                              "## Carried defaults", "", "| Section | Setting | Before revision | Old default | Read as |",
                                              "|---|---|---|---|---|"};
        const std::vector<std::string> release = {"# the defaults", "Subtitles\tfont\t0", "Subtitles\tenabled\t1",
                                                  "Subtitles\tstack_fit\t0.70", "Subtitles\tgone\t5"};
        std::vector<std::string> p = CarryProblems(doc, release);
        CHECK(p.size() == 1 && p[0].find("Subtitles.font: default 0 at the last release, 2 now") == 0); // true = 1, 0.7 = 0.70
        std::vector<std::string> carriedDoc = doc;
        carriedDoc.push_back("| Subtitles | `font` | 1 | 0 | 2 |");
        CHECK(CarryProblems(carriedDoc, release).empty());
        carriedDoc.back() = "| Subtitles | `font` | 1 | 1 | 2 |"; // a carry from another value does not count
        CHECK(CarryProblems(carriedDoc, release).size() == 1);
        std::vector<std::string> noCarry = release;
        noCarry.push_back("no-carry\tSubtitles\tfont\t2\tthe old face stays readable");
        CHECK(CarryProblems(doc, noCarry).empty());
        noCarry.back() = "no-carry\tSubtitles\tfont\t2\t"; // a no-carry line needs its reason
        CHECK(CarryProblems(doc, noCarry).size() == 1);

        const std::vector<std::string> realDoc = ReadLines(g_test.fixtures + "\\..\\..\\..\\docs\\data\\SETTINGS.md");
        const std::vector<std::string> realRelease = ReadLines(g_test.fixtures + "\\settings_release_defaults.tsv");
        CHECK(realDoc.size() > 300 && realRelease.size() > 300);
        p = CarryProblems(realDoc, realRelease);
        for (const std::string& line : p)
            fprintf(stderr, "settings: a changed default without its carry: %s\n", line.c_str());
        CHECK(p.empty());
    }
}
