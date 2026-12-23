// HD Edition's installer choices over an install made of strings (core\game\choices\table.h): each kind of part read, changed and, from
// the changed side, changed back to the same bytes; what does not fit one value is unknown and left alone.
#include "test.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "game/choices/rows.h"
#include "game/choices/table.h"
#include "game/choices/trial.h"

namespace
{
using namespace choices;
typedef std::map<std::string, std::string> Files; // lower case

Install Of(const Files& f)
{
    Install in;
    in.exists = [&f](const std::string& p) {
        const std::string low = Lower(p);
        return std::any_of(f.begin(), f.end(), [&](const auto& e) { return e.first == low || e.first.rfind(low + "\\", 0) == 0; });
    };
    in.read = [&f](const std::string& p, std::string& out) {
        const auto it = f.find(Lower(p));
        return it != f.end() && (out = it->second, true);
    };
    in.place = [](const std::string& name, Place& out) { return name == "Gate" && (out = {"a.dll", "01 02 ?? 04", 2}, true); };
    return in;
}

const char* const kTable = R"(
choice draw | Draw | start trial | wrap | which library draws
value wrap | Wrapper
value other | Other
value none | None
load d3d8.dll | EXE\d3d8_wrap.dll | EXE\d3d8_other.dll | -
take EXE\o.conf | - | EXE\o_new.conf | -

choice fx | Effects | start | off | effects
value off | Off
value on | On
load {draw=wrap} d3d9.dll | - | EXE\fx32.dll
load {draw=other} dxgi.dll | - | EXE\fx32.dll

choice depth | Depth | start | 1 | a value whose file hangs on the renderer
value 1 | 1x
value 2 | 2x
key! {draw=wrap} EXE\w.ini # Depth | 1 | 2
key! {draw=other} EXE\o.conf # Depth | one | two

choice wide | Wide | start | off | wide
value off | Off
value on | On
key DATA\h.ini # position | 10, -0.5 | 10, 0.25

choice dark | Dark | start | off | dark
value off | Off
value on | On
swap DATA\I\ # b.cmp, OBJ | | _dark
swap [wide,dark] DATA\I\ # a.cmp | | _dark | _wide | _wide_dark

choice trail | Trail | room | on | trail
value off | Off
value on | On
key DATA\e.ini # trail | *_playtrail | *_trail

choice voices | Voices | start | on | voices
value off | Off
value on | On
add DATA\v.ini # voice = m1 | - | voice = m1a ^ voice = m1b

choice extra | Extra | now | off | an extra
value off | Off
value on | On
plugin | - | x.dll
bytes Gate | 03 | AA
text DATA\o.ini | ;option = 5 ^ ;more | option = 5 ^ more
raw EXE\b.bin # 2 | 00 | 08
item EXE\p.ini # List | - | Glow
)";

Files Made()
{
    return {{"exe\\d3d8.dll", "W"}, // the wrapper, renamed into its place
            {"exe\\d3d8_other.dll", "O"},
            {"exe\\o_new.conf", "Depth = one ; note\r\n"},
            {"exe\\d3d9.dll", "FX"}, // fx32.dll, renamed
            {"exe\\w.ini", "[x]\r\n  Depth      = 1\r\n"},
            {"data\\h.ini", "position = 10,  -0.5\t\t; words\r\nposition = 11, 1\r\n"},
            {"data\\i\\a.cmp", "a"}, {"data\\i\\a_dark.cmp", "ad"}, {"data\\i\\a_wide.cmp", "aw"}, {"data\\i\\a_wide_dark.cmp", "awd"},
            {"data\\i\\b.cmp", "b"}, {"data\\i\\b_dark.cmp", "bd"}, {"data\\i\\obj\\1", ""}, {"data\\i\\obj_dark\\1", ""},
            {"data\\e.ini", "trail = li_playtrail\r\ntrail = br_playtrail ; x\r\ntrail = other\r\n"},
            {"data\\v.ini", "voice = m1\r\nvoice = m2\r\nvoice = m1\r\n"},
            {"exe\\dacom.ini", "[Libraries]\r\na.dll one\r\n;x.dll upper\r\nb.dll\r\n[System]\r\nx.dll\r\n"},
            {"exe\\x.dll", ""},
            {"exe\\a.dll", std::string("\x01\x02\x03\x04", 4)},
            {"data\\o.ini", "a\r\n;option = 5\r\n;more\r\nb"},
            {"exe\\b.bin", std::string("\x01\x02\x00\x04", 4)},
            {"exe\\p.ini", "List=Deband@d\r\nSorting=Glow@g,Deband@d\r\n"}};
}
} // namespace

// The rows as they ship, over an install that has the files of one of them only.
static Row RealRow(const char* id, int pick, const Files& f, Result* out = nullptr)
{
    static const std::vector<Choice> all = ParseRows(RowsText());
    std::vector<int> picks(all.size(), kInstalled);
    const int c = IndexOf(all, id);
    CHECK(c >= 0);
    picks[static_cast<size_t>(c)] = pick;
    const Result r = Derive(all, picks, Of(f));
    if (out)
        *out = r;
    return r.rows[static_cast<size_t>(c)];
}

// The startup movies: played, commented out by HD Edition's setup, both ways back, a list of another mod's, files gone.
static void StartupMovies()
{
    const std::string played = "[Startup]\r\nmovie_file = movies\\A.wmv\r\nmovie_file = movies\\B.wmv\r\n\r\n[Data]\r\n",
                      skipped = "[Startup]\r\n;movie_file = movies\\A.wmv\r\n;movie_file = movies\\B.wmv\r\n\r\n[Data]\r\n";
    Files f = {{"exe\\freelancer.ini", played}, {"data\\movies\\a.wmv", ""}, {"data\\movies\\b.wmv", ""}};
    Result r;
    Row row = RealRow("startup_movies", kInstalled, f, &r);
    CHECK(row.installed == 0 && row.Offered() && row.lacks == Row::Lacks::Nothing && !r.view.Any());
    row = RealRow("startup_movies", 1, f, &r);
    CHECK(row.running == 1 && r.texts.at("EXE\\freelancer.ini") == skipped);
    f["exe\\freelancer.ini"] = skipped;
    row = RealRow("startup_movies", 0, f, &r);
    CHECK(row.installed == 1 && row.running == 0 && r.texts.at("EXE\\freelancer.ini") == played);
    // one file gone: said while they play; all gone: they cannot, and the row stands to say so
    f.erase("data\\movies\\b.wmv");
    CHECK(RealRow("startup_movies", 0, f).lacks == Row::Lacks::Some && RealRow("startup_movies", kInstalled, f).lacks == Row::Lacks::Nothing);
    f.erase("data\\movies\\a.wmv");
    row = RealRow("startup_movies", 0, f, &r);
    CHECK(row.refused && row.running == 1 && row.lacks == Row::Lacks::All && row.Offered() && !r.view.Any());
    // some played, some not (HD Edition 0.7.1): no one value, both can be had
    f = {{"exe\\freelancer.ini", "movie_file = movies\\A.wmv\r\n;movie_file = movies\\B.wmv\r\n"}, {"data\\movies\\a.wmv", ""}, {"data\\movies\\b.wmv", ""}};
    row = RealRow("startup_movies", 0, f, &r);
    CHECK(row.installed == kUnknown && row.Offered() && r.texts.at("EXE\\freelancer.ini") == "movie_file = movies\\A.wmv\r\nmovie_file = movies\\B.wmv\r\n");
}

// A place by its name: rows.h kPlaces, or the one that stands in core\flexe.h with the code's own symbols.
static const NamedPlace* NamedOne(const std::string& name)
{
    static const NamedPlace start = {"DisplayStart", "Freelancer.exe", 12, "89 7C 24 60 89 7C 24 5C C6 44 24 79 ?? E8"};
    for (const NamedPlace& n : kPlaces)
        if (name == n.name)
            return &n;
    return name == start.name ? &start : nullptr;
}

// The exe's five places of the display mode and of the pause out of focus, each inside its signature.
static std::string Exe(const char* start, const char* style, const char* inactive, const char* story)
{
    std::string out;
    const auto put = [&out](const char* place, const char* bytes) {
        const NamedPlace* const p = NamedOne(place);
        std::string code;
        for (const std::string& b : Split(p->sig, " "))
            code += static_cast<char>(b == "??" ? 0x11 : HexBytes(b)[0]);
        const std::vector<u8> put_ = HexBytes(bytes);
        memcpy(&code[static_cast<size_t>(p->off)], put_.data(), put_.size());
        out += code;
    };
    put("DisplayStart", start), put("DisplayNewWindow", style), put("DisplayStyle", style), put("PauseInactive", inactive), put("PauseStory", story);
    return out;
}
static const char *const kActive = "83 FF 01 0F 94 C2", *const kAlways = "BA 01 00 00 00 90";

// The display mode and the pause out of focus, each from each install to each pick: what is handed out, and what is FLvibed's own doing.
static void DisplayMode()
{
    std::string bad;
    const std::vector<Choice> all = ParseRows(RowsText(), &bad);
    CHECK(bad.empty());
    const size_t mode = static_cast<size_t>(IndexOf(all, "display_mode")), pause = static_cast<size_t>(IndexOf(all, "run_in_background"));
    const auto run = [&](const std::string& exe, bool hde, int m, int b, bool module = true) {
        Files f = {{"exe\\freelancer.exe", exe}, {"exe\\reshadepreset.ini", "Techniques=Colourfulness@c\r\nSorting=Colourfulness@c,Tonemap@t\r\n"}, {"exe\\d3d9.dll", ""}, {"exe\\d3d8.dll", ""}};
        for (const char* const other : {"exe\\d3d8_dgvoodoo_new.dll", "exe\\d3d8_dgvoodoo_old.dll", "exe\\d3d8_legacy.dll"})
            f[other] = "";
        if (hde)
            f["exe\\hderesources.dll"] = "";
        else
            f.erase("exe\\d3d8.dll"), f.erase("exe\\d3d9.dll");
        Install in = Of(f);
        in.place = [](const std::string& name, Place& out) {
            const NamedPlace* const p = NamedOne(name);
            return p && (out = {p->module, p->sig, p->off}, true);
        };
        in.module = [module](const std::string& name) { return name == "display" && module; };
        std::vector<int> picks(all.size(), kInstalled);
        picks[mode] = m, picks[pause] = b;
        return Derive(all, picks, in);
    };
    const auto written = [](const Result& r, const std::vector<u8>& now) { return std::any_of(r.view.bytes.begin(), r.view.bytes.end(), [&](const ByteRule& b) { return b.now == now; }); };
    const std::string full = Exe("01", "CA 02", kActive, "74"), window = Exe("00", "CA 02", kActive, "74"), bare = Exe("00", "00 00", kActive, "74");

    // read, and left alone
    int k = 0;
    for (const std::string& exe : {full, window, bare})
    {
        const Result r = run(exe, true, kInstalled, kInstalled);
        CHECK(r.rows[mode].installed == k && r.rows[mode].running == k && r.rows[mode].Offered() && r.rows[pause].installed == 0 && !r.view.Any() && r.view.ours.empty());
        ++k;
    }
    // a window made fullscreen and back: HD Edition's own bytes; its tone mapping goes with the window
    Result r = run(bare, true, 0, kInstalled);
    CHECK(r.view.bytes.size() == 3 && written(r, {1}) && written(r, {0xCA, 0x02}) && r.view.ours.empty());
    r = run(bare, true, 1, kInstalled);
    CHECK(r.view.bytes.size() == 2 && written(r, {0xCA, 0x02}));
    r = run(full, true, 1, kInstalled);
    CHECK(r.view.bytes.size() == 1 && written(r, {0}) && r.texts.at("EXE\\ReShadePreset.ini").rfind("Techniques=Colourfulness@c,Tonemap@t\r\n", 0) == 0);
    // borderless where the install is not: FLvibed's own; without its module it is not to be had
    r = run(full, true, 2, kInstalled);
    CHECK(r.rows[mode].running == 2 && r.view.bytes.empty() && r.view.ours.count("borderless"));
    r = run(full, true, 2, kInstalled, false);
    CHECK(r.rows[mode].refused && r.rows[mode].running == 0 && r.rows[mode].Offered() && !r.view.Any());
    // the original game stands on it until the player picks; its own fullscreen is a pick like any other
    r = run(full, false, kInstalled, kInstalled);
    CHECK(r.rows[mode].installed == 0 && r.rows[mode].usual == 2 && r.rows[mode].running == 2 && r.view.ours.count("borderless") && !r.view.Any());
    r = run(full, false, 0, kInstalled);
    CHECK(r.rows[mode].running == 0 && r.view.ours.empty() && !r.view.Any());
    CHECK(run(full, false, kInstalled, kInstalled, false).rows[mode].running == 0);

    // kept running by the setup, in either way: read, put back, and followed over a change of the display mode
    const std::string fullOn = Exe("01", "CA 02", kActive, "EB"), windowOn = Exe("00", "CA 02", kAlways, "74");
    for (const std::string& exe : {fullOn, windowOn})
    {
        CHECK(run(exe, true, kInstalled, kInstalled).rows[pause].installed == 1 && !run(exe, true, kInstalled, kInstalled).view.Any());
        r = run(exe, true, kInstalled, 0);
        CHECK(r.rows[pause].running == 0 && r.view.bytes.size() == 1 && (written(r, {0x74}) || written(r, {0x83, 0xFF, 0x01, 0x0F, 0x94, 0xC2})) && r.view.ours.empty());
    }
    r = run(windowOn, true, 0, kInstalled);
    CHECK(r.rows[pause].running == 1 && written(r, {0x83, 0xFF, 0x01, 0x0F, 0x94, 0xC2}) && r.view.ours.count("keep_running"));
    // switched on: FLvibed's own
    r = run(window, true, kInstalled, 1);
    CHECK(r.rows[pause].running == 1 && r.view.bytes.empty() && r.view.ours.count("keep_running"));
}

// The small text's heights with the font's name kept, and the older dgVoodoo's refresh rate from whatever its file holds.
static void SmallRows()
{
    const auto fonts = [](const char* map, const char* small_, const char* normal) {
        std::string out;
        for (const auto& [name, height] : {std::pair<const char*, const char*>{"HudSmall", small_}, {"Normal", normal}, {"NavMap1600", map}})
            out += std::string("[TrueType]\nnickname = ") + name + "\nfont = Agency FB Cyrillic\nfixed_height = " + height + "\n";
        return out;
    };
    const std::string sets[] = {fonts("0.015", "0.03", "0.035"), fonts("0.025", "0.03", "0.035"), fonts("0.025", "0.029", "0.029"), fonts("0.025", "0.02", "0.02"), fonts("0.025", "0.024", "0.024")};
    Result r;
    for (int from = 0; from < 5; ++from)
        for (int to = 0; to < 5; ++to)
        {
            const Row row = RealRow("small_text", to, {{"data\\fonts\\fonts.ini", sets[from]}}, &r);
            CHECK(row.installed == from && row.running == to && (from == to ? r.texts.empty() : r.texts.at("DATA\\FONTS\\fonts.ini") == sets[to]));
        }

    static const std::vector<Choice> all = ParseRows(RowsText());
    std::vector<int> picks(all.size(), kInstalled);
    std::string conf(0x90, '\0');
    conf[0x6E] = '\x11', conf[0x6F] = 1; // (273 Hz: no value of the row)
    const Files f = {{"exe\\d3d8.dll", ""}, {"exe\\d3d8_dxwrapper.dll", ""}, {"exe\\d3d8_dgvoodoo_new.dll", ""}, {"exe\\d3d8_legacy.dll", ""}, {"exe\\dgvoodoo_new.conf", ""}, {"exe\\dgvoodoo.conf", conf}};
    const size_t rate = static_cast<size_t>(IndexOf(all, "refresh_rate"));
    const Row as = Derive(all, picks, Of(f)).rows[rate];
    CHECK(as.installed == kUnknown && as.Offered());
    picks[rate] = all[rate].ValueOf("280");
    r = Derive(all, picks, Of(f));
    std::string want = conf;
    want[0x6E] = '\x18', want[0x6F] = 1;
    CHECK(r.rows[rate].running == picks[rate] && r.texts.at("EXE\\dgVoodoo.conf") == want);
    picks[rate] = kInstalled, picks[0] = all[0].ValueOf("dxwrapper"); // (another renderer: nothing to set)
    CHECK(!Derive(all, picks, Of(f)).rows[rate].Offered());
}

// More pilot voices as HD Edition's setup writes them (mod_options.iss Process_PitchVariations: text replaced in the whole file, one after the
// other), the two factions with one Liberty woman's voice and the three without the other among them; and off again.
static void Voices()
{
    const std::string v = "voice = pilot_f_";
    std::string shipped;
    for (const char* const f : {"mil_m01,mil_m02,leg_m01,leg_f01,leg_f01a", "leg_m01,leg_f01", "leg_m01,leg_f01a", "ill_m01,ill_m02"})
    {
        shipped += "[FactionProps]\r\nnpc_ship = x\r\n";
        for (const std::string& one : Split(f, ","))
            shipped += v + one + "\r\n";
        shipped += "mc_costume = mc_li\r\n";
    }
    std::string setup = shipped;
    const auto put = [&](const std::string& from, const std::string& to) {
        for (size_t at = 0; (at = setup.find(from, at)) != std::string::npos; at += to.size())
            setup.replace(at, from.size(), to);
    };
    const auto lines = [&](std::initializer_list<const char*> names) {
        std::string out;
        for (const char* const n : names)
            out += (out.empty() ? "" : "\r\n") + v + n;
        return out;
    };
    put(v + "mil_m01", lines({"mil_m01", "mil_m01a", "mil_m01b"})), put(v + "mil_m02", lines({"mil_m02", "mil_m02a", "mil_m02b"}));
    put(v + "leg_f01a", lines({"leg_f01a", "leg_f01b"})), put(v + "leg_m01", lines({"leg_m01", "leg_m01b"}));
    put(v + "ill_m01", lines({"ill_m01", "ill_m01b"})), put(v + "ill_m02", lines({"ill_m02", "ill_m02a", "ill_m02b"}));
    put(v + "leg_f01\r\nmc_costume", lines({"leg_f01", "leg_f01a", "leg_f01b"}) + "\r\nmc_costume");
    put(v + "leg_m01b\r\n" + v + "leg_f01a", lines({"leg_m01b", "leg_f01", "leg_f01a"}));
    Result r;
    Row row = RealRow("voices", kInstalled, {{"data\\missions\\faction_prop.ini", shipped}}, &r);
    CHECK(row.installed == 0 && row.Offered() && !r.view.Any());
    row = RealRow("voices", 1, {{"data\\missions\\faction_prop.ini", shipped}}, &r);
    CHECK(row.running == 1 && r.texts.at("DATA\\MISSIONS\\faction_prop.ini") == setup);
    // from the setup's file: as it stands; and off, where the two lines of the last two steps cannot be told from the shipped ones and stay
    row = RealRow("voices", kInstalled, {{"data\\missions\\faction_prop.ini", setup}}, &r);
    CHECK(row.installed == 1 && !r.view.Any());
    row = RealRow("voices", 0, {{"data\\missions\\faction_prop.ini", setup}}, &r);
    const std::string& off = r.texts.at("DATA\\MISSIONS\\faction_prop.ini");
    CHECK(row.running == 0 && off.find("01b") == std::string::npos && Lines(off).text.size() == Lines(shipped).text.size() + 2);
}

// ReShade switched on and the display mode changed in one visit: the player's word on the picture takes the display mode back alone, a start
// that failed both; what neither was about (no trial) stays in any case.
static void WaysBack()
{
    const std::vector<Choice> all = ParseRows(RowsText());
    const auto at = [&](const char* id) { return static_cast<size_t>(IndexOf(all, id)); };
    const size_t shade = at("reshade"), mode = at("display_mode"), draws = at("renderer"), movies = at("startup_movies");
    const InForce always = [](size_t) { return true; };
    std::vector<int> picks(all.size(), kInstalled);
    picks[draws] = all[draws].ValueOf("plain");
    const std::string before = TrialText(all, picks, kAsSetUp, always); // (a renderer kept earlier)
    CHECK(before == "renderer=plain");
    picks[shade] = 1, picks[mode] = 0, picks[movies] = 0;
    const std::string now = TrialText(all, picks, before, always);
    CHECK(now == "renderer=plain,reshade=on,display_mode=fullscreen");

    const std::vector<size_t> asked = AskedOf(all, before, now, always);
    CHECK(asked == std::vector<size_t>{mode} && InWords(all, asked, now) == "Display mode: Fullscreen" && InWords(all, asked, before) == "Display mode: as installed");
    std::vector<int> word = picks;
    TakeBack(all, asked, before, word);
    CHECK(word[mode] == kInstalled && word[shade] == 1 && word[draws] == picks[draws] && word[movies] == 0);
    // (what is left never ran like this: another try against the last good start, with nothing to ask)
    const std::string rest = TrialText(all, word, before, always);
    CHECK(rest == "renderer=plain,reshade=on" && rest != before && AskedOf(all, before, rest, always).empty());

    std::vector<int> failed = picks;
    TakeTrial(all, before, always, failed);
    CHECK(failed[mode] == kInstalled && failed[shade] == kInstalled && failed[draws] == picks[draws] && failed[movies] == 0);

    // a start too late for the libraries: their picks wait, are not asked about and not taken back
    const InForce late = [&](size_t c) { return c != draws && c != shade; };
    CHECK(TrialText(all, picks, before, late) == "renderer=plain,display_mode=fullscreen");
    CHECK(AskedOf(all, kAsSetUp, now, late) == std::vector<size_t>{mode} && InWords(all, kAsSetUp) == "the installed settings");
    failed = picks;
    TakeTrial(all, kAsSetUp, late, failed);
    CHECK(failed[mode] == kInstalled && failed[shade] == 1 && failed[draws] == picks[draws]);
}

void Test_choices_table()
{
    StartupMovies();
    WaysBack();
    Voices();
    SmallRows();
    DisplayMode();
    std::string bad;
    const std::vector<Choice> all = ParseRows(kTable, &bad);
    CHECK(bad.empty() && all.size() == 8);
    const Files f = Made();
    const auto at = [&](const char* id) { return static_cast<size_t>(IndexOf(all, id)); };
    std::vector<int> picks(all.size(), kInstalled);

    // as installed: every state known, nothing handed out
    const Result none = Derive(all, picks, Of(f));
    const int want[] = {0, 1, 0, 0, 0, 0, 0, 0};
    for (size_t i = 0; i < all.size(); ++i)
        CHECK(none.rows[i].installed == want[i] && none.rows[i].Offered());
    CHECK(!none.view.Any() && none.texts.empty());

    // one value each
    picks[at("depth")] = 1, picks[at("wide")] = 1, picks[at("dark")] = 1, picks[at("trail")] = 1, picks[at("voices")] = 1, picks[at("extra")] = 1;
    const Result r = Derive(all, picks, Of(f));
    CHECK(r.texts.at("EXE\\w.ini") == "[x]\r\n  Depth      = 2\r\n");
    CHECK(r.texts.at("DATA\\h.ini") == "position = 10, 0.25\t\t; words\r\nposition = 11, 1\r\n");
    CHECK(r.texts.at("DATA\\e.ini") == "trail = li_trail\r\ntrail = br_trail ; x\r\ntrail = other\r\n");
    CHECK(r.texts.at("DATA\\v.ini") == "voice = m1\r\nvoice = m1a\r\nvoice = m1b\r\nvoice = m2\r\nvoice = m1\r\nvoice = m1a\r\nvoice = m1b\r\n");
    CHECK(r.texts.at("DATA\\o.ini") == "a\r\noption = 5\r\nmore\r\nb");
    CHECK(r.texts.at("EXE\\b.bin") == std::string("\x01\x02\x08\x04", 4));
    CHECK(r.texts.at("EXE\\p.ini") == "List=Deband@d,Glow@g\r\nSorting=Glow@g,Deband@d\r\n");
    CHECK(r.view.files.at("data\\i\\a.cmp") == "DATA\\I\\a_wide_dark.cmp" && r.view.files.at("data\\i\\b.cmp") == "DATA\\I\\b_dark.cmp");
    CHECK(r.view.files.at("data\\i\\obj") == "DATA\\I\\OBJ_dark" && r.view.files.at("exe\\w.ini") == "EXE\\FLvibed\\view\\EXE\\w.ini");
    CHECK(r.view.lines.size() == 1 && r.view.lines[0].kind == LineRule::After && r.view.lines[0].library == "a.dll" && r.view.lines[0].line == "x.dll upper");
    CHECK(r.view.bytes.size() == 1 && r.view.bytes[0].at == 2 && r.view.bytes[0].was[0] == 3 && r.view.bytes[0].now[0] == 0xAA && r.view.loads.empty());
    View v = r.view;
    v.root = "C:\\G\\";
    CHECK(Other(v, "c:\\g\\data\\I\\Obj\\Two.cmp") == "C:\\G\\DATA\\I\\OBJ_dark\\Two.cmp");

    // the other way: the install as the installer leaves it with those values, "off" gives the old bytes again
    Files on = f;
    for (const auto& [path, bytes] : r.texts)
        on[Lower(path)] = bytes;
    on["exe\\a.dll"] = std::string("\x01\x02\xAA\x04", 4);
    on["exe\\dacom.ini"] = "[Libraries]\r\na.dll one\r\nx.dll upper\r\nb.dll\r\n";
    on.erase("data\\i\\b_dark.cmp"), on.erase("data\\i\\obj_dark\\1"), on.erase("data\\i\\a_wide_dark.cmp");
    on["data\\i\\b_vanilla.cmp"] = "b", on["data\\i\\obj_vanilla\\1"] = "", on["data\\i\\a_vanilla.cmp"] = "a";
    const Result back = Derive(all, {0, 1, 0, 0, 0, 0, 0, 0}, Of(on));
    for (size_t i = 2; i < all.size(); ++i)
        CHECK(back.rows[i].installed == 1 && back.rows[i].running == 0 && !back.rows[i].refused);
    for (const auto& [path, bytes] : r.texts)
    {
        // (a value is written in the table's own words: the two blanks the file had in "10,  -0.5" come back as one, the same to the game)
        const std::string was = path == "DATA\\h.ini" ? "position = 10, -0.5\t\t; words\r\nposition = 11, 1\r\n" : f.at(Lower(path));
        if (back.texts.at(path) != was)
            fprintf(stderr, "choices_table: %s back: [%s] was [%s]\n", path.c_str(), back.texts.at(path).c_str(), was.c_str());
        CHECK(back.texts.at(path) == was);
    }
    CHECK(back.view.files.at("data\\i\\a.cmp") == "DATA\\I\\a_vanilla.cmp" && back.view.lines[0].kind == LineRule::Off);
    CHECK(back.view.bytes[0].was[0] == 0xAA && back.view.bytes[0].now[0] == 3);
    // only one of two that share a file: the wide one without the dark one
    const Result one = Derive(all, {-1, -1, -1, -1, 0, -1, -1, -1}, Of(on));
    CHECK(one.view.files.at("data\\i\\a.cmp") == "DATA\\I\\a_wide.cmp");

    // another renderer: its library under the name asked for, the effects' library lent from where the installer put it, the old place
    // given back to Windows; a value hanging on the renderer is read from the new one's file
    picks.assign(all.size(), kInstalled);
    picks[0] = 1, picks[at("depth")] = 1;
    const Result o = Derive(all, picks, Of(f));
    CHECK(o.view.loads.size() == 3 && o.view.loads[0].name == "d3d8.dll" && o.view.loads[0].source == "EXE\\d3d8_other.dll");
    CHECK(o.view.loads[1].name == "d3d9.dll" && o.view.loads[1].source.empty() && o.view.loads[2].name == "dxgi.dll" && o.view.loads[2].source == "EXE\\d3d9.dll");
    CHECK(o.texts.at("EXE\\o.conf") == "Depth = two ; note\r\n" && o.sources.at("EXE\\o.conf") == "EXE\\o_new.conf" && !o.texts.count("EXE\\w.ini"));
    picks[0] = 2, picks[at("depth")] = 1;
    const Result p = Derive(all, picks, Of(f)); // (nothing of "none" knows a depth: the pick waits)
    CHECK(p.view.loads[0].name == "d3d8.dll" && p.view.loads[0].source.empty() && p.rows[at("depth")].refused && p.texts.empty());

    // what a mod changed: unknown, and left alone
    Files mod = f;
    mod["data\\i\\b_vanilla.cmp"] = "?";
    mod["data\\h.ini"] = "position = 12, 1\r\n";
    const Result m = Derive(all, std::vector<int>(all.size(), kInstalled), Of(mod));
    CHECK(m.rows[at("dark")].installed == kUnknown && m.rows[at("wide")].installed == kUnknown && !m.rows[at("wide")].Offered() && !m.view.Any());
    // an install without any of it
    const Result bare = Derive(all, {1, 1, 1, 1, 1, 1, 1, 1}, Of(Files()));
    CHECK(!bare.view.Any() && std::none_of(bare.rows.begin(), bare.rows.end(), [](const Row& x) { return x.Offered(); }));

    // a derived copy its own program wrote in since: built on, the picks set in it again
    Install kept = Of(f);
    kept.kept = [](const std::string& path, std::string& out) { return Lower(path) == "exe\\p.ini" && (out = "List=Glow@g,Mine@m\r\nSorting=Glow@g\r\n", true); };
    picks.assign(all.size(), kInstalled), picks[at("extra")] = 1;
    CHECK(Derive(all, picks, kept).texts.at("EXE\\p.ini") == "List=Mine@m,Glow@g\r\nSorting=Glow@g\r\n");

    // the product's own table: every row is one, every place is found by name, every default is a value
    std::vector<Head> heads;
    const std::vector<Choice> rows = ParseRows(RowsText(), &bad, &heads);
    CHECK(bad.empty() && rows.size() > 30);
    CHECK(heads.size() == 11 && heads[0].page == "performance" && heads[0].name == "DISPLAY" && heads[1].name == "GRAPHICS");
    const Choice& mode = rows[static_cast<size_t>(IndexOf(rows, "display_mode"))];
    CHECK(mode.head == 0 && mode.trial && mode.asks && mode.undo && mode.does == "display" && mode.deed == "borderless");
    CHECK(mode.wasFile == "EXE\\FLController.ini" && mode.wasSection == "Controller" && mode.wasKey == "borderless" && mode.wasValues.size() == 2);
    CHECK(mode.wasValues[0].second == kInstalled && mode.wasValues[1].first == "2" && mode.wasValues[1].second == 2);
    for (const char* const wrong : {"was x.ini # S key | 1=none", "was x.ini # S | 1=a", "does display"})
    {
        std::string line;
        (void)ParseRows(std::string("choice c | C | now | a | help\nvalue a | A\n") + wrong + "\n", &line);
        CHECK(line == wrong);
    }
    for (const Choice& c : rows)
    {
        CHECK(c.ValueOf(c.standard) >= 0 && !c.parts.empty() && c.values.size() > 1 && c.help.size() < 200 && c.head >= 0);
        CHECK((c.trial || !c.asks) && (c.asks || !c.undo));
        for (const Part& part : c.parts)
            if (part.kind == Part::Bytes)
            {
                CHECK(part.target.rfind("DealerLevelGate", 0) == 0 || NamedOne(part.target));
                for (const std::string& b : part.patterns)
                    CHECK(b == "n/a" || HexBytes(b).size() == HexBytes(part.patterns[0]).size());
            }
    }
}
