#pragma once
// The settings reset of a release that changes defaults: every FLvibed setting back to the current defaults when that
// release first starts (0.2.0: HUD 2 became the default everywhere; 0.5.0, the maintainer, OW 2464: "0.5.0 is a
// significant enough change that I figure it's worth resetting FLvibed settings to default on first launch"). Run by
// core\flvibed.cpp before any module reads its settings: if EXE\FLvibed.ini's [FLvibed] settings_version is below kVersion,
// FLvibed.ini, FLController.ini and FLSubtitles.ini are moved aside whole as <name>.before-<release> (a backup of that name
// stays: the next one is <name>.2.before-<release>; nothing is lost, OW 2148, 2342) and the stamp is written into a fresh
// FLvibed.ini; the modules then write their self-documenting ini files with the current defaults, as on a first install.
// The game's own settings and key bindings (its SAVE folder), the saves, the button layouts' own files (FLBindings<n>.ini,
// core\ui\bindings.cpp: the layout row itself is reset to FREELANCER), the per-save modes and the speedrun bests (EXE\FLvibed\) stay. The fresh FLvibed.ini keeps the old one's first_card
// (the first-start card and its flash warning are shown once, OW 1088: a reset is no reason to show it again) and, where a
// file was moved aside, reset_told 0: the main menu says once where the old files are (core\ui\options_page.cpp,
// ToldWords) and writes 1.
// The setup's new installs and the harness write the stamp with their FLvibed.ini (tools\setup\setup.cpp,
// tools\test\deploy.ps1), so the reset runs only for settings from an older release. The zip ships no FLvibed.ini: merged
// by hand it would take the player's stamp away and reset current settings. A later release that must reset again
// raises kVersion and kBackupSuffix together (and the two writers' stamp); the setup's uninstall knows every suffix
// (setup.cpp DeleteSettings).
// Every file below kVersion is reset, so nothing reads a file from before 0.5.0: the old values' moves (0.3.5 to 0.4.9's
// MoveValues), the HUD parts' offs (hud_rows.h CarryOffs) and the merged keys of those releases went with this reset (OW 2139).
// Only macros, constants and inline functions (no state, no log: no log is open yet when core\flvibed.cpp runs them), so the header also
// works inside the build's namespaces. `why`: what could not be written, for the caller to say.

#include "iniwrite.h"

namespace settings_reset
{
constexpr int kVersion = 3;                            // FLvibed.ini [FLvibed] settings_version (2: 0.2.0 to 0.4.x)
constexpr const char* kBackupSuffix = ".before-0.5.0"; // the moved-aside files' suffix (0.2.0's were .before-0.2.0)
constexpr const char* kFiles[] = {"FLvibed.ini", "FLController.ini", "FLSubtitles.ini"};

// One key of FLvibed.ini's [FLvibed], written at once.
inline bool Stamp(const char* ini, const char* key, int value, std::string& why)
{
    iniwrite::Edit edit(ini);
    edit.Set("FLvibed", key, std::to_string(value));
    return edit.Write(wholefile::kNoWait, why);
}

// A file moved aside under the first free name: <name>.before-<release>, then <name>.2.before-<release> ... (one that is there is
// the player's, never written over). `to`: that name.
inline bool MoveAside(const std::string& from, std::string& to)
{
    DWORD error = ERROR_ALREADY_EXISTS;
    for (int i = 1; i < 100 && (error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS); ++i)
    {
        to = from + (i > 1 ? "." + std::to_string(i) : "") + kBackupSuffix;
        if (MoveFileExA(from.c_str(), to.c_str(), 0))
            return true;
        error = GetLastError();
    }
    SetLastError(error);
    return false;
}

// The files are of this release: Run leaves them where they are.
inline bool Current(const char* dir)
{
    return GetPrivateProfileIntA("FLvibed", "settings_version", 0, (std::string(dir) + "FLvibed.ini").c_str()) >= kVersion;
}

// dir = the game's EXE folder with its trailing backslash. Returns the number of files moved aside, or -1 when the
// stamp is current (nothing done). All of it or nothing: where a file cannot be moved or the stamp not written, every file goes
// back to its place, `why` says it, and the next start tries again (that start reads the old files as they are).
inline int Run(const char* dir, std::string& why)
{
    const std::string base = dir, ini = base + "FLvibed.ini";
    if (Current(dir))
        return -1;
    const int card = static_cast<int>(GetPrivateProfileIntA("FLvibed", "first_card", 0, ini.c_str())); // (kept: CardStamp)
    std::vector<std::pair<std::string, std::string>> moved; // from, to
    bool ok = true;
    for (const char* name : kFiles)
    {
        const std::string from = base + name;
        std::string to;
        if (!ok || GetFileAttributesA(from.c_str()) == INVALID_FILE_ATTRIBUTES)
            continue;
        if (MoveAside(from, to))
            moved.push_back({from, to});
        else
            why = from + " not moved aside (error " + std::to_string(GetLastError()) + ")", ok = false;
    }
    if (ok)
    {
        iniwrite::Edit edit(ini);
        edit.Set("FLvibed", "settings_version", std::to_string(kVersion));
        if (card > 0)
            edit.Set("FLvibed", "first_card", std::to_string(card));
        if (!moved.empty())
            edit.Set("FLvibed", "reset_told", "0");
        if (edit.Write(wholefile::kNoWait, why))
            return static_cast<int>(moved.size());
    }
    for (const auto& m : moved)
        MoveFileExA(m.second.c_str(), m.first.c_str(), 0);
    return 0;
}
inline int Run(const char* dir)
{
    std::string why;
    return Run(dir, why);
}

// The word of a reset, once (Run wrote reset_told 0): what the main menu says, "" nothing to say. Stamped 1 as it is said.
inline std::string ToldWords(const char* dir)
{
    char ini[MAX_PATH];
    if (sprintf_s(ini, "%sFLvibed.ini", dir) < 0 || GetPrivateProfileIntA("FLvibed", "reset_told", 1, ini) != 0)
        return "";
    return std::string("FLvibed 0.5.0 has set its own settings back to their defaults, once. Your old ones are kept in the game's EXE folder, "
                       "in the files ending in ") + kBackupSuffix + ". Your button layouts, the game's own options, key bindings and saves are as they were.";
}
inline bool StampTold(const char* dir, std::string& why)
{
    char ini[MAX_PATH];
    return sprintf_s(ini, "%sFLvibed.ini", dir) < 0 || Stamp(ini, "reset_told", 1, why);
}

// The first-start card (docs\design\settings.md 5a) shows once to every player, a fresh install or an upgrade: it carries the flash warning
// (OW 1074; OW 1088, 29 Nov 2026: "Show the warning once"). One rule: `first_card` in [FLvibed] of FLvibed.ini below 2 shows it, and it is stamped
// 2 as it stands on the screen (core\ui\options_kit.h CardTaken). None: never shown. 1: an older release's stamp, from before the warning. The test starts write 2
// (tools\test\deploy.ps1). A reset keeps it (Run).
constexpr int kCardWithWarning = 2;
inline int CardStamp(const char* dir)
{
    char ini[MAX_PATH];
    return sprintf_s(ini, "%sFLvibed.ini", dir) >= 0 ? static_cast<int>(GetPrivateProfileIntA("FLvibed", "first_card", 0, ini)) : kCardWithWarning;
}
constexpr bool CardShowsFor(int stamp) { return stamp < kCardWithWarning; }
// False: not written (`why`), the card shows at the next start too.
inline bool StampCardSeen(const char* dir, std::string& why)
{
    char ini[MAX_PATH];
    return sprintf_s(ini, "%sFLvibed.ini", dir) < 0 || Stamp(ini, "first_card", kCardWithWarning, why);
}
} // namespace settings_reset
