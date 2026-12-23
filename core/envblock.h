// FLvibed - the log's ENVIRONMENT lines (164_ idea 3, 17 Nov 2026): what a bug report needs to know about the player's set-up,
// in one place at the top of the log, so the log answers the bug form by itself. Two parts: at start (the mod's version, the
// exe, Windows or Wine, the settings changed from their default; the dacom plugins are router.cpp LogPlugins' lines, listed
// once there) and at the first frame (the screen size,
// the window mode, which Direct3D DLLs run and from where; the settings files' lines that were not read as written). Nothing private: no path, no machine or user name; a setting's
// value is printed only when it is a short plain word or number. The pure half is here (tests\unit\envblock_test.cpp); the host
// gathers the facts (core\host\router.cpp LogEnvironment, core\game\coreframe.cpp LogDisplayEnvironment).
#pragma once
#include "settings.h"
#include "ui_meta.h"

#include <string>
#include <vector>

namespace envblock
{
// A value the log may print: a short plain word or number; anything else (a path, text a player typed) as "<text>".
inline std::string Plain(const std::string& v)
{
    if (v.size() > 24)
        return "<text>";
    for (char c : v)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '-' || c == '+' ||
              c == '_' || c == ' ' || c == ','))
            return "<text>";
    return v;
}

// A path's last part (the file name alone).
inline std::string BaseName(const std::string& path)
{
    const size_t cut = path.find_last_of("\\/");
    return cut == std::string::npos ? path : path.substr(cut + 1);
}

// Whether `path` lies in `folder` (no case; '/' = '\'; a trailing slash on either side or none).
inline bool InFolder(const std::string& path, const std::string& folder)
{
    std::string f = folder;
    while (!f.empty() && (f.back() == '\\' || f.back() == '/'))
        f.pop_back();
    if (f.empty() || path.size() <= f.size() || (path[f.size()] != '\\' && path[f.size()] != '/'))
        return false;
    for (size_t i = 0; i < f.size(); ++i)
    {
        char a = path[i], b = f[i];
        a = a == '/' ? '\\' : (a >= 'A' && a <= 'Z' ? static_cast<char>(a - 'A' + 'a') : a);
        b = b == '/' ? '\\' : (b >= 'A' && b <= 'Z' ? static_cast<char>(b - 'A' + 'a') : b);
        if (a != b)
            return false;
    }
    return true;
}

// Two registry strings for the same setting: numbers by value ("100" = "100.0"), words without case.
inline bool Same(const std::string& a, const std::string& b)
{
    char* ea = nullptr;
    char* eb = nullptr;
    const double x = strtod(a.c_str(), &ea), y = strtod(b.c_str(), &eb);
    if (!a.empty() && !b.empty() && *ea == 0 && *eb == 0)
        return x == y;
    return _stricmp(a.c_str(), b.c_str()) == 0;
}

// The player-facing settings (the options page's rows, core\ui_meta.h) whose ini value differs from the default, as
// "key=value"; `read(section, key)` gives the ini's value, "" when the key is not there (= the default). Each registry
// key once; key bindings and buttons are left out (the bindings have their own lines in the log).
template <class Read> std::vector<std::string> ChangedSettings(Read read)
{
    std::vector<std::string> out, seen;
    for (const uimeta::Tab& t : uimeta::kTabs)
        for (int s = 0; s < t.count; ++s)
            for (int r = 0; r < t.sections[s].count; ++r)
            {
                const uimeta::Row& row = t.sections[s].rows[r];
                if (!row.regKey || !row.def || !*row.regKey ||
                    (row.kind != uimeta::Toggle && row.kind != uimeta::Picker && row.kind != uimeta::Slider))
                    continue;
                const std::string id = std::string(row.section) + "." + row.regKey;
                bool dup = false;
                for (const std::string& d : seen)
                    dup = dup || d == id;
                if (dup)
                    continue;
                seen.push_back(id);
                const std::string v = read(row.section, row.regKey);
                if (!v.empty() && !Same(v, row.def))
                    out.push_back(std::string(row.regKey) + "=" + Plain(v));
            }
    return out;
}

// A list as "a, b, c" (or `none`), cut to about `room` characters with "... (+N)".
inline std::string Joined(const std::vector<std::string>& items, const char* none, size_t room = 900)
{
    if (items.empty())
        return none;
    std::string s;
    for (size_t i = 0; i < items.size(); ++i)
    {
        if (s.size() + items[i].size() > room)
            return s + ", ... (+" + std::to_string(items.size() - i) + ")";
        s += (i ? ", " : "") + items[i];
    }
    return s;
}

// The start part's facts, gathered by the host.
struct StartFacts
{
    std::string version;          // FLV_VERSION
    std::string exe;              // the exe's file name
    unsigned exeStamp = 0;        // its PE link stamp (tells the HD Edition's exe from the 1.1 one)
    std::string wine;             // wine_get_version(), "" = Windows itself
    std::string wineHost;         // wine_get_host_version()'s system name ("Linux", "Darwin"), "" = unknown
    bool steam = false;           // started by Steam (SteamAppId set; under Wine that is Proton)
    std::vector<std::string> changed;  // ChangedSettings()
};

inline std::vector<std::string> StartLines(const StartFacts& f)
{
    char stamp[16];
    snprintf(stamp, sizeof(stamp), "0x%08X", f.exeStamp);
    std::vector<std::string> out;
    out.push_back("environment: FLvibed " + Plain(f.version) + ", exe " + Plain(f.exe) + " stamp " + stamp);
    std::string sys = f.wine.empty() ? std::string("system: Windows") : "system: Wine " + Plain(f.wine);
    if (!f.wine.empty() && !f.wineHost.empty())
        sys += " on " + Plain(f.wineHost);
    if (f.steam)
        sys += f.wine.empty() ? ", started by Steam" : ", started by Steam (Proton)";
    out.push_back("environment: " + sys);
    out.push_back("environment: settings changed from the default: " + Joined(f.changed, "none"));
    return out;
}

// ---- a hand-edited settings file (bundle 12 idea 1, 17 Nov 2026): the loaders read only the keys they know and drop every
// failure (settings::Load asks the file per known key; Apply's "does not parse" and its clamp say nothing), and the next save
// rewrites the file from the known keys, so a misspelt key, a word where a number goes or a value out of range vanished
// without a word. At the first frame, with every module's rows on the settings bus, the host reads each section's lines
// (core\host\router.cpp LogSettingsCheck) and logs what was not read as written.

// Settings that were removed (keys gone from docs\SETTINGS.md, diffed across the release commits; each was in a release
// before): an older or hand-edited file may still hold them. `release` = the first release without it.
struct Retired
{
    const char* key;
    const char* release;
};
inline constexpr Retired kRetired[] = {
    {"autopilot_pad", "0.2.0"},  {"extend", "0.2.0"},         {"extend_jink", "0.2.0"},      {"extend_max", "0.2.0"},
    {"extend_patience", "0.2.0"}, {"extend_quiet", "0.2.0"},  {"motion_trace", "0.2.0"},     {"repair_hull_at", "0.2.0"},
    {"repair_shield_at", "0.2.0"}, {"deck_mode", "0.4.0"},    {"movie_intro", "0.4.6"},      {"base_pages", "0.4.7"},
    {"skin_native", "0.4.7"},     {"ui_style", "0.4.7"},      {"chat_layout_narrow", "0.5.0"}, {"chat_layout_wide", "0.5.0"},
    {"auto_fire", "0.5.0"},       {"hud_preset", "0.5.0"},   {"hud_scale", "0.5.0"},
    {"hud_threats", "0.5.0"},     {"hud_alerts", "0.5.0"},
};

// Keys of a section that are read but are no registry row: true = read as written (`bad` = a known word key with a word
// it does not take). The file's revision (settings_rev, core\settings.h Carry), the autopilot's personality overrides
// (p.<field>) and its two word keys (autopilot_settings.cpp ApplySetting), the host's pump switch (core\host\fixes.cpp).
inline bool ReadElsewhere(const char* section, const std::string& key, const std::string& value, bool& bad)
{
    bad = false;
    if (_stricmp(key.c_str(), "settings_rev") == 0)
        return true;
    if (_stricmp(section, "Autopilot") == 0)
    {
        if (key.rfind("p.", 0) == 0)
            return true;
        if (key == "consumables")
            return bad = value != "needed" && value != "never", true;
        if (key == "knowledge" && (value == "all" || value == "exposed"))
            return true;
    }
    return _stricmp(section, "Controller") == 0 && key == "pump_no_block";
}

// The problems in one section's lines (as GetPrivateProfileSection gives them: "key=value", comments and blank lines
// included), one log line each: a key that is no setting (retired: since which release), a line with no '=', a value that
// does not parse (kept: the setting's value now) or that is out of range (read as: the clamped value). `find(key)` = the
// registry row or null. `complete` = every row of the section is registered (its module is on): only then is an
// unknown key reported; otherwise only the registered rows' values are checked.
template <class Find>
void ConfigLines(const char* file, const char* section, const std::vector<std::string>& lines, Find find, bool complete,
                 std::vector<std::string>& out)
{
    const std::string head = std::string("config: ") + file + " [" + section + "] ";
    const auto trim = [](std::string s) {
        const size_t a = s.find_first_not_of(" \t\r\n");
        if (a == std::string::npos)
            return std::string();
        return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
    };
    for (const std::string& raw : lines)
    {
        const std::string line = trim(raw);
        if (line.empty() || line[0] == ';' || line[0] == '#')
            continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos)
        {
            if (complete)
                out.push_back(head + "\"" + Plain(line) + "\" has no = sign: not read");
            continue;
        }
        const std::string key = trim(line.substr(0, eq));
        std::string value = trim(line.substr(eq + 1));
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"') // (the ini reader drops the quotes)
            value = value.substr(1, value.size() - 2);
        bool bad = false;
        if (ReadElsewhere(section, key, value, bad))
        {
            if (bad)
                out.push_back(head + Plain(key) + " = " + Plain(value) + ": not a value it takes");
            continue;
        }
        const settings::Def* d = find(key);
        if (!d)
        {
            if (!complete)
                continue;
            std::string l = head + Plain(key) + " is not a setting";
            for (const Retired& r : kRetired)
                if (_stricmp(key.c_str(), r.key) == 0)
                    l += std::string(" (retired in ") + r.release + ")";
            out.push_back(l);
            continue;
        }
        std::string readAs;
        const settings::Verdict v = settings::Check(*d, value, &readAs);
        if (v == settings::Bad)
            out.push_back(head + Plain(key) + " = " + Plain(value) + ": not a value it takes, kept " + Plain(settings::Value(*d)));
        else if (v == settings::Clamped)
            out.push_back(head + Plain(key) + " = " + Plain(value) + ": outside its range, read as " + Plain(readAs));
    }
}

// The log's part of them: at most `cap` lines, then one with the rest's count; and the environment line with the total.
inline std::vector<std::string> ConfigLog(const std::vector<std::string>& problems, size_t cap = 20)
{
    std::vector<std::string> out(problems.begin(), problems.begin() + (problems.size() < cap ? problems.size() : cap));
    if (problems.size() > cap)
        out.push_back("config: ... and " + std::to_string(problems.size() - cap) + " more lines like these");
    out.push_back("environment: settings file lines not read as written: " +
                  (problems.empty() ? std::string("none") : std::to_string(problems.size()) + " (the config: lines above)"));
    return out;
}

// ---- the file-only settings a player changed (bundle 12 idea 4, 17 Nov 2026): the start's "settings changed from the default"
// line knows only the options page's rows (core\ui_meta.h, read from the files at the DLL's load); the settings with no row,
// set by hand in the files, are listed at the first frame from the settings bus, which has every module's rows and defaults
// by then. A bug report from a player who tuned [Autopilot] by hand then carries the lines that explain it.
struct RowValue
{
    std::string section, key; // the bus section and the registry key
    std::string value, def;   // the value now and the registered default (settings::Value's form)
};

// The rows with no options-page row whose value differs from the default, as "key=value" (each key once).
inline std::vector<std::string> FileOnlyChanged(const std::vector<RowValue>& rows)
{
    std::vector<std::string> out;
    for (const RowValue& r : rows)
        if (!uimeta::FindRegistryRow(r.section.c_str(), r.key.c_str()) && !Same(r.value, r.def))
        {
            const std::string item = r.key + "=" + Plain(r.value);
            bool dup = false;
            for (const std::string& o : out)
                dup = dup || o == item;
            if (!dup)
                out.push_back(item);
        }
    return out;
}

// Its environment line: at most `cap` of them, then "... (+N)".
inline std::string FileOnlyLine(const std::vector<std::string>& items, size_t cap = 20)
{
    std::string s = "environment: file-only settings changed from the default: ";
    if (items.empty())
        return s + "none";
    for (size_t i = 0; i < items.size() && i < cap; ++i)
        s += (i ? ", " : "") + items[i];
    if (items.size() > cap)
        s += ", ... (+" + std::to_string(items.size() - cap) + ")";
    return s;
}

// The first frame's facts.
struct DisplayFacts
{
    int width = 0, height = 0;          // the game's screen size
    bool window = false;                // the game window was found
    bool caption = false;               // it has a title bar (WS_CAPTION)
    bool coversMonitor = false;         // it covers its whole monitor
    std::vector<std::string> d3d;       // the Direct3D DLLs loaded, "name (game folder)" / "name (system)"
};

inline const char* WindowMode(const DisplayFacts& f)
{
    if (!f.window)
        return "unknown";
    if (f.caption)
        return "windowed";
    return f.coversMonitor ? "borderless or full screen" : "borderless, smaller than the monitor";
}

inline std::string DisplayLine(const DisplayFacts& f)
{
    return "environment: display " + std::to_string(f.width) + "x" + std::to_string(f.height) + ", " + WindowMode(f) +
           "; Direct3D: " + Joined(f.d3d, "none loaded");
}
} // namespace envblock
