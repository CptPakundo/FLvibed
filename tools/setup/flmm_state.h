// FL Mod Manager's state in a game folder, read and never written (docs\research\flmm.md: FLMM 2.0e, read from its code).
// Host-free: Windows and the standard library only, so the HUD Bench (tools\bench\classic\install.cpp, through
// classic_all.cpp) and FLvibed's setup (tools\setup\setup.cpp) build the same file. Wide paths throughout (the setup is a
// UNICODE program; the bench converts).
//
// What it reads, each from where FLMM keeps it (flmm.md section 2):
//   - <game>\flmmbak\<mod>\        one folder per active mod: the originals the mod replaced, under their game path
//   - <game>\flmmbak\<mod>\File.lst every game file the mod wrote or renamed (FUN_0042d600: a plain line is game-relative;
//                                  '*' the saves' SinglePlayer folder, '#' / '+' other base folders, a tab a rename)
//   - <game>\EXE\flmm*.dll         the resource DLLs FLMM generates, and their "DLL = ... ;added by FLMM" lines in
//                                  EXE\freelancer.ini [Resources]
//   - HKLM\Software\Freelancer Mod Manager (32-bit view; read only, if present): FLDir, the options, Activated\Order
// and what a file says of the options in force: a hard-linked file (more than one name: FLMM's "linking", the mod's own
// copy and the game's are one file), a read-only one (FLMM's "make modified files read-only").
// Every disagreement between the folder and the registry, a missing file list, a listed file gone, is said in plain words
// in State::problems: the reader never fails silently.
#pragma once

#include <map>
#include <string>
#include <vector>

namespace flmm
{
// FLMM's registry key as read (HKLM\Software\Freelancer Mod Manager, the 32-bit view: WOW6432Node on 64-bit Windows)
struct Registry
{
    bool present = false;
    std::wstring where;                          // the key's path as read ("" when absent)
    std::wstring flDir;                          // FLDir: the game folder FLMM manages ("" = the retail key's AppPath)
    std::map<std::wstring, unsigned long> flags; // the DWORD values (MakeFilesReadOnly, EnableLinking, MoveSavedGames, ...)
    std::vector<std::wstring> order;             // Activated\Order (REG_MULTI_SZ): the activation order
    std::map<std::wstring, std::wstring> activated; // Activated\<mod> = its chosen options ("o:i,...")
    std::wstring error;                          // a read that failed, said plainly
};
// The machine's key (read only). Not present: Registry::present false, no error.
Registry ReadRegistry();

// One line of a mod's File.lst
struct FileEntry
{
    std::wstring line;     // as written
    std::wstring path;     // game-relative (plain lines only; "" for the other kinds)
    wchar_t kind = L' ';   // ' ' a game file, '*' the saves' folder, '#' / '+' another base folder, '\t' a rename
    bool inGame = false;   // the game folder holds it now
    bool backup = false;   // flmmbak\<mod>\<path> holds the original it replaced
    bool readOnly = false; // the game's file is read-only
    unsigned long links = 0;          // its number of names (1 a plain file; more: hard-linked)
    std::vector<std::wstring> others; // its other names (hard links), at most 4
    bool lastWriter = false;          // this mod is the last active one to write it: the game shows this mod's file
};

struct Mod
{
    std::wstring name;        // the flmmbak folder's name = the mod's folder in FLMM's mods\ (= the registry's value name)
    bool record = false;      // flmmbak\<name>\ exists
    bool fileList = false;    // flmmbak\<name>\File.lst exists
    bool inRegistry = false;  // listed in Activated (value or Order)
    std::wstring options;     // its chosen options (Activated\<name>), "" when unknown
    std::vector<FileEntry> files;
    int backups = 0;          // files under flmmbak\<name>\ besides File.lst and the folder markers
    int shown = 0;            // files the game shows from this mod now (lastWriter and inGame)
    int hardLinked = 0, readOnly = 0, missing = 0, outside = 0;
    std::wstring modFolder;   // FLMM's own copy of the mod (found through a hard link's other name), "" when not known
    std::wstring title;       // its script's <header name="..."> (from modFolder\script.xml), "" when not known
};

struct State
{
    bool any = false;            // FLMM has left a trace here (flmmbak\, a generated DLL, or the registry names this folder)
    bool backupFolder = false;   // <game>\flmmbak\ exists (FLMM's records; it can be empty)
    std::vector<Mod> mods;       // in activation order (State::orderHow says how it was known)
    std::wstring orderHow;
    Registry reg;
    bool regThisFolder = false;  // the registry's FLDir is this folder
    std::vector<std::wstring> generated;   // EXE\flmm*.dll files
    std::vector<std::wstring> resourceLines; // [Resources] lines marked ";added by FLMM"
    std::vector<std::wstring> problems;    // plain words: what does not add up
    std::vector<std::wstring> notes;       // plain words: options in force, links, read-only files
};

// Reads the state of gameRoot (the folder that holds EXE\Freelancer.exe). reg: the registry as read (ReadRegistry()), or a
// stand-in (the unit tests); nullptr = read the machine's.
State Read(const std::wstring& gameRoot, const Registry* reg = nullptr);

// "Frontierspace 1.75.6, Other mod" style: the active mods in order (their script titles where known, else their names)
std::wstring ModsLine(const State& s);

// UTF-16 <-> UTF-8 (for callers that keep narrow strings)
std::string Utf8(const std::wstring& w);
std::wstring FromUtf8(const std::string& s);
} // namespace flmm
