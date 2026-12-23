// FLvibed design bench - the type scheme's table (plan U4: tools\bench\type_scheme.tsv) and the private faces, moved verbatim
// out of typeroles.cpp (hotcore, 9 Dec 2026) so HUD 2's reloadable library (flight\host.cpp: `flbench core`'s type roles)
// compiles them as well without the rest of typeroles.cpp (which leans on bench.cpp's translation unit). Each translation unit
// that includes it has its own copy (an unnamed namespace, as before): typeroles.cpp in the program, flight\host.cpp in the library.
// The file is read by the game's own reader (h2_typefaces.cpp TypeSchemeRead, WP2 step 3b, 12 Dec 2026: compiled into the program
// too, build.cmd BENCH_PROG); the table here is its rows in the bench's terms.
#pragma once
#include "../../core/ui/hud2_kit.h"
#include "../../modules/hud/src/h2/h2_typefaces.h" // (the scheme's one reader, the game's: LoadTable; a light header, no painter)

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace benchtype
{
static_assert(h2::kVoices == hud2kit::kVoices && h2::kBody == hud2kit::kBody && h2::kQuiet == hud2kit::kQuiet && h2::kLoud == hud2kit::kLoud &&
                  h2::kItalic == hud2kit::kItalic && h2::kWide == hud2kit::kWide,
              "the scheme's voices (h2_typefaces.h) are the kit's, in its order");
namespace
{
// One style: GDI's family name (31 characters at most, as the round's probe asked it), lfWeight, the italic flag; `log` = the
// label of its line in personas_r4\type\logs\gdi_fit_r4.txt (the Nomads': gdi_fit_r4_nomads.txt), the line it must equal.
struct Style
{
    std::wstring face;
    int weight = 400;
    bool italic = false;
    std::string log;
};
// A faction: its key, name, family, the share of the base's capital height its Body gets (r4.py ST share: the one size
// scale) and its styles by the kit's voice (hud2kit::Voice: Body, Quiet, Loud, Italic, Wide)
struct Faction
{
    std::string key, name, family;
    int share = 100;
    Style v[hud2kit::kVoices];
    bool has[hud2kit::kVoices] = {};
};
// A role (SCHEME.md 2's roles and the notice row, as r4.py ROLES writes them): the voice, set in capitals, the name, the
// example; `px` = the em at 1920 x 1080 in r4.py's PX4 scene, `dim` its brightness there; `line` the mock-up line it shares and
// `room` that line's width in u at 1080 lines (0 = not checked).
struct Role
{
    std::string name;
    int voice = hud2kit::kBody;
    bool caps = false;
    std::wstring example;
    float px = 0, dim = 1;
    std::string line;
    float room = 0;
};
struct Table
{
    std::vector<Faction> factions;
    std::vector<Role> roles;
    float smallest = 0; // the least role px (the ladder's smallest, at 1080 lines)
    std::vector<h2::TypeLetters> letters; // (h2_typefaces.h TypeScheme::letters)
};

const Style& StyleOf(const Faction& f, int voice) { return f.v[voice >= 0 && voice < hud2kit::kVoices ? voice : hud2kit::kBody]; }
const char* VoiceName(int v) { return v >= 0 && v < hud2kit::kVoices ? h2::kVoiceNames[v] : "?"; } // (the scheme's words: h2_typefaces.h)
int VoiceOf(const std::string& s)
{
    for (int v = 0; v < hud2kit::kVoices; ++v)
        if (s == VoiceName(v))
            return v;
    return -1;
}
std::wstring Wide(const std::string& s)
{
    if (s.empty())
        return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n > 0 ? n : 0), L'\0');
    if (n > 0)
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(), static_cast<int>(s.size()), &w[0], n);
    return w;
}
// The table from its file, read by the game's one reader (h2_typefaces.h TypeSchemeRead: every row read or the whole refused
// with the first bad line, nothing drawn from half a table; every faction with its five styles), in the bench's own terms (the
// faces as GDI's wide names); and at least one role (the sheets and the ladder's smallest are set by them).
bool LoadTable(const std::string& path, Table& t, std::string& why)
{
    t = Table();
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") || !f)
        return why = "cannot read " + path, false;
    std::string text;
    char buf[8192];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        text.append(buf, n);
    fclose(f);
    h2::TypeScheme s;
    if (!h2::TypeSchemeRead(text, path, s, why))
        return false;
    if (s.roles.empty())
        return why = path + ": no role", false;
    for (const h2::TypeFaction& x : s.factions)
    {
        Faction g;
        g.key = x.key, g.name = x.name, g.family = x.family, g.share = x.share;
        for (int v = 0; v < hud2kit::kVoices; ++v)
            g.v[v] = {Wide(x.v[v].face), x.v[v].weight, x.v[v].italic, x.v[v].log}, g.has[v] = x.has[v];
        t.factions.push_back(g);
    }
    for (const h2::TypeRole& x : s.roles)
    {
        Role r;
        r.name = x.name, r.voice = x.voice, r.caps = x.caps, r.example = x.example, r.px = x.px, r.dim = x.dim, r.line = x.line;
        r.room = x.room;
        t.roles.push_back(r);
    }
    t.letters = s.letters, t.smallest = t.roles[0].px;
    for (const Role& r : t.roles)
        t.smallest = std::min(t.smallest, r.px);
    return true;
}

// The private folder's faces: every .ttf under it (sub-folders too, as the round's probe loaded them), this process only.
int LoadFaces(const std::string& folder, std::string& why)
{
    std::error_code ec;
    if (!std::filesystem::is_directory(folder, ec))
        return why = "no font folder " + folder + "", -1;
    int n = 0;
    for (auto it = std::filesystem::recursive_directory_iterator(folder, ec); !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
    {
        if (!it->is_regular_file(ec))
            continue;
        std::wstring p = it->path().wstring(), ext = it->path().extension().wstring();
        for (wchar_t& c : ext)
            c = static_cast<wchar_t>(towlower(c));
        if (ext == L".ttf" && AddFontResourceExW(p.c_str(), FR_PRIVATE, nullptr) > 0)
            ++n;
    }
    if (!n)
        return why = "no .ttf in " + folder, -1;
    return n;
}
} // namespace
} // namespace benchtype
