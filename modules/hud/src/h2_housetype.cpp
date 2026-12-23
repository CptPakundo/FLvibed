// HUD 2's house typefaces in the game (h2_housetype.h): the shipped files read, checked and loaded once.
#include "h2_housetype.h"

#include "clock.h"
#include "game/fontsource.h"
#include "game/gamefont.h"
#include "game/letters.h"
#include "log.h"

#include <mutex>

namespace h2housetype
{
namespace
{
std::wstring Wide(const std::string& s, UINT cp)
{
    if (s.empty())
        return std::wstring();
    const int n = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n > 0 ? n : 0), L'\0');
    if (n > 0)
        MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, s.c_str(), static_cast<int>(s.size()), &w[0], n);
    return w;
}
// a whole file (at most `cap` bytes); false: missing, unreadable or larger
bool ReadAll(const std::wstring& path, std::string& out, DWORD cap)
{
    out.clear();
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    LARGE_INTEGER size = {};
    bool ok = GetFileSizeEx(h, &size) && size.QuadPart <= cap;
    if (ok && size.QuadPart > 0)
    {
        out.resize(static_cast<size_t>(size.QuadPart));
        DWORD got = 0;
        ok = ReadFile(h, &out[0], static_cast<DWORD>(out.size()), &got, nullptr) && got == out.size();
    }
    CloseHandle(h);
    return ok;
}

struct State
{
    std::once_flag once;
    h2::TypeScheme scheme;
    std::vector<std::string> usable; // the type keys whose five faces are loaded and answered
};
State g;

void Load()
{
    const flclock::CostTimer took;
    const std::wstring dir = Wide(DllDir(), CP_ACP) + L"FLvibed\\typefaces\\";
    std::string listText, schemeText, why;
    std::vector<h2::TypefaceFile> list;
    if (!ReadAll(dir + L"typefaces.tsv", listText, 1u << 20) || !ReadAll(dir + L"type_scheme.tsv", schemeText, 1u << 20))
    {
        Log("hud2 house types: no EXE\\FLvibed\\typefaces\\typefaces.tsv or type_scheme.tsv: no house face loaded, every house draws the base face");
        return;
    }
    if (!h2::TypefaceListRead(listText, "typefaces.tsv", list, why) || !h2::TypeSchemeRead(schemeText, "type_scheme.tsv", g.scheme, why))
    {
        g.scheme = h2::TypeScheme();
        Log("hud2 house types: refused (%s): no house face loaded, every house draws the base face", why.c_str());
        return;
    }
    // each listed file whose bytes are its row's, loaded for this process only; the families it brings, and those of the files
    // not loaded (a family several files share - a regular and its italic - counts only when every one of them loaded)
    std::vector<std::string> families, lost;
    std::string notLoaded;
    int loaded = 0;
    unsigned long long bytes = 0;
    for (const h2::TypefaceFile& f : list)
    {
        const std::wstring path = dir + Wide(f.file, CP_UTF8);
        std::string data;
        const char* no = nullptr;
        if (path.size() == dir.size() || !ReadAll(path, data, 64u << 20))
            no = "missing";
        else if (data.size() != f.bytes || fontsrc::Sha256Hex(data.data(), data.size()) != f.sha256)
            no = "not the listed file (size or SHA-256)";
        else if (AddFontResourceExW(path.c_str(), FR_PRIVATE, nullptr) <= 0)
            no = "refused by Windows";
        if (no)
        {
            notLoaded += (notLoaded.empty() ? "" : "; ") + f.file + " " + no;
            lost.insert(lost.end(), f.families.begin(), f.families.end());
            continue;
        }
        ++loaded, bytes += data.size();
        families.insert(families.end(), f.families.begin(), f.families.end());
    }
    // a type counts when each voice's face came from a loaded file and GDI answers it by that name
    const std::unique_ptr<fontsrc::Env> pc = fontsrc::PcEnv();
    std::string usableSaid, unusable;
    for (const h2::TypeFaction& t : g.scheme.factions)
    {
        if (t.key == "BASE")
            continue;
        std::string missing;
        for (int v = 0; v < h2::kVoices && missing.empty(); ++v)
        {
            const std::string& face = t.v[v].face;
            if (std::find(families.begin(), families.end(), face) == families.end())
                missing = face + " (no loaded file)";
            else if (std::find(lost.begin(), lost.end(), face) != lost.end())
                missing = face + " (a file of it not loaded)";
            else if (!pc || !pc->Visible(Wide(face, CP_UTF8)))
                missing = face + " (GDI does not answer it)";
        }
        if (!missing.empty())
        {
            unusable += (unusable.empty() ? "" : "; ") + t.key + ": " + missing;
            continue;
        }
        g.usable.push_back(t.key);
        usableSaid += (usableSaid.empty() ? "" : " ") + t.key;
    }
    Log("hud2 house types: %d of %u font files loaded privately (%llu KB) in %.0f ms; types %s%s%s%s%s", loaded,
        static_cast<unsigned>(list.size()), bytes / 1024, took.Ms(),
        usableSaid.empty() ? "none" : usableSaid.c_str(), notLoaded.empty() ? "" : "; not loaded: ", notLoaded.c_str(),
        unusable.empty() ? "" : "; drawn in the base face: ", unusable.c_str());
}
} // namespace

const h2::TypeFaction* Type(const char* key)
{
    std::call_once(g.once, Load); // (by whichever thread asks first - the HUD's worker, h2_game.cpp Making; read only after it)
    if (!key || !key[0])
        return nullptr;
    for (const std::string& k : g.usable)
        if (k == key)
            return h2::TypeFactionOf(g.scheme, k);
    return nullptr;
}

// the types for the letters another face lacks (the scheme's `letters` and `barred` rows)
std::vector<letters::Type> ScriptFaces()
{
    std::call_once(g.once, Load);
    std::vector<letters::Type> out;
    for (const h2::TypeLetters& l : g.scheme.letters)
        if (const h2::TypeFaction* t = Type(l.key.c_str()))
            out.push_back(h2::LettersOf(g.scheme.letters, l, [&](int v) { return letters::Face{Wide(t->v[v].face, CP_UTF8), t->v[v].weight, t->v[v].italic, {}, {}}; }));
    return out;
}
const bool g_scripts = (letters::SetScripts(&ScriptFaces), true);

std::wstring FaceW(const h2::TypeStyle& s) { return Wide(s.face, CP_UTF8); }
hud2kit::TypeVoice KitFace(const char* key)
{
    if (const h2::TypeFaction* t = Type(key))
        return {FaceW(t->v[h2::kBody]), t->v[h2::kBody].weight, t->v[h2::kBody].italic};
    return {gamefont::LabelFace(), gamefont::LabelWeight(), false};
}
} // namespace h2housetype
