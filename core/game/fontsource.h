// FLvibed - one font-sourcing service for HUD 2: any face by its family name, found where the maintainer ordered it (4 Dec 2026,
// docs\OWNER_WORDS.md: "We're not shipping a font file on our own with the mod, but we can deftly source it, by prioritization"):
//   1. a Freelancer install on the PC: the running install's DATA\FONTS first (source GameFiles), then every other install this PC
//      knows (OtherInstall): HD Edition's installer entry and the original game's key (as tools\setup\setup.cpp FindGames), Steam's
//      library folders and GOG Galaxy's game keys; a folder counts only with EXE\Freelancer.exe and DATA\FONTS in it;
//   2. the PC: the family installed in Windows, machine-wide or per user (Windows), then the font files Windows has not registered
//      for every program: the per-user folder %LOCALAPPDATA%\Microsoft\Windows\Fonts and Office's cloud fonts
//      %LOCALAPPDATA%\Microsoft\FontCache\<n>\CloudFonts (PcFile);
//   3. (his "somewhat gray") HD Edition's GitHub copy (HdeGithub), 4. (his "even grayer") font.download's copy (FontDownload):
//      only when the setting allows them, fetched on a worker thread (never the game's), each file pinned by its size and SHA-256,
//      kept in FLvibed's own data folder (EXE\FLvibed\fonts\) and checked again on every load: a file that does not match is not
//      used and the log says so. A fetched file is used from the next start (this one has already drawn with its fallback).
// A file is matched by the family names inside it (its 'name' table, ids 1 and 16), never by its file name, and is loaded for this
// process only (AddFontResourceEx FR_PRIVATE), never copied: the game's own mechanism (gamefont.h). Every file of the first source
// that has the family is loaded (a regular and a bold file make one family). Nothing found: Source None and the reason; the caller
// draws with its fallback face and says which (gamefont's log line).
//
// Wired into the game through gamefont's sourcing hook (gamefont.h SetSourcer, set by fontsource.cpp itself): asked for every face
// that did not appear with the running install's own font files. At `hud_font_source` (core\ui\shared_rows.h) 1 to 3 its answer is
// final, in the order above: the running install, the other installs, then Windows and the PC, then the downloads (another
// Freelancer install's file outranks the same face installed in Windows). At 0, the default, it answers "off" and gamefont resolves
// exactly as before the hook (the game's files, Windows, the fallback); nothing here runs but one read of the setting's line in
// FLController.ini at the first resolve: no registry read, no folder scan, no thread, no font loaded.
// The level is read from the file itself the first time a face is resolved (Level), not taken from the settings' load: a module that
// builds its fonts before the core logic has loaded its rows (the subtitles' logic starts at the host's start, the core's at the
// first frame) sees the player's value too. It then holds for the logic's life ("read at start").
//
// The house typefaces (tools\bench\type_scheme.tsv; all SIL OFL 1.1) are not sourced here: the mod ships them (the maintainer's card
// of 9 Dec 2026), loaded by modules\hud\src\h2_housetype.cpp from EXE\FLvibed\typefaces\; none is pinned for download.
// The pure parts (the chain, the name table, SHA-256, the pins) take an Env: the game's reads the PC (fontsource.cpp RealEnv), the
// unit test (tests\unit\fontsource_test.cpp) hands its own.
#pragma once
#include "common.h"

#include <memory>
#include <string>
#include <vector>

namespace fontsrc
{
// hud_font_source: 0 off (gamefont as before), 1 the installs and the PC, 2 also HD Edition's GitHub copy, 3 (default: the
// maintainer's whole order, 18 Dec 2026) also font.download's copy. The settings' value; what the chain uses is Level's (the next start).
inline int g_hudFontSource = 3;

// The level the chain uses this logic's life: read once, at the first face resolved, from EXE\FLController.ini [Controller]
// (ReadLevel), then held (a later change of the setting counts from the next start).
int Level();
// hud_font_source as `ini` holds it, by the setting's own row (its parse and its clamp to 0..3); g_hudFontSource's value when the file
// has no such line or the line does not parse; "" reads no file. Writes nothing (the settings' value stays as their load left it).
int ReadLevel(const std::string& ini);
// Sets the held level (-1: none held, the next Level reads the file again): the unit tests and the probe.
void LatchLevel(int level);

enum Source : int
{
    None = 0,
    GameFiles = 1,    // the running install's DATA\FONTS
    Windows = 2,      // installed in Windows (machine-wide or for this user)
    OtherInstall = 3, // another Freelancer install's DATA\FONTS
    PcFile = 4,       // a font file on the PC Windows has not registered (per-user folder, Office's cloud fonts)
    HdeGithub = 5,    // HD Edition's GitHub copy, pinned
    FontDownload = 6, // font.download's copy, pinned
};
const char* SourceName(int source);

// One file that may be fetched: its family, file name in the store, where from (https only) and what it must be.
struct Pin
{
    const wchar_t* family;
    const wchar_t* file;
    int source; // HdeGithub or FontDownload
    const wchar_t* host;
    const wchar_t* path;
    u32 size;
    const char* sha256; // lower-case hex
};
// The download list (fontsource.cpp kPins): Agency FB's regular and bold from HD Edition's GitHub at a fixed commit; none from
// font.download (no file of it has been pinned: its page gives no fixed file to hash); none for the house typefaces (shipped).
const Pin* Pins(size_t& count);

// The PC as the chain sees it. Paths are full; a folder ends in a backslash.
struct Env
{
    virtual ~Env() = default;
    // The FONTS folders of Freelancer installs: [0] the running install's (from its DATA folder), then the others (none twice).
    virtual std::vector<std::wstring> InstallFontDirs(const std::wstring& dataDir) = 0;
    // Folders of font files Windows has not registered for every program (per-user, Office's cloud fonts).
    virtual std::vector<std::wstring> PcFontDirs() = 0;
    // The font files in a folder (.ttf, .otf, .ttc).
    virtual std::vector<std::wstring> FontFiles(const std::wstring& dir) = 0;
    // `size` bytes at `offset` of a file (fewer at its end); false when it cannot be read.
    virtual bool Read(const std::wstring& file, u32 offset, u32 size, std::vector<u8>& out) = 0;
    // Windows' GDI has the family (installed, or loaded by this process).
    virtual bool Visible(const std::wstring& family) = 0;
    // Loads a file for this process only; false when Windows refused it.
    virtual bool LoadPrivate(const std::wstring& file) = 0;
    // FLvibed's own folder for fetched files ("" none).
    virtual std::wstring StoreDir() = 0;
    // Queues a fetch of `pin` into `dest` on the worker; false when it cannot start.
    virtual bool StartFetch(const Pin& pin, const std::wstring& dest) = 0;
};

struct Result
{
    int source = None;
    std::vector<std::wstring> files; // the files loaded for it (none for Windows)
    std::string why;                 // what each step found, for the log
};
// The chain for one family; `level` as g_hudFontSource (<= 0: nothing is asked of `env`).
Result Find(const std::wstring& family, const std::wstring& dataDir, int level, Env& env);

// The family names in a font file (TrueType, OpenType, a collection's every font): name ids 1 and 16, Windows' and Unicode's
// UTF-16 records and Mac Roman ones. Empty when it is not a font file or a bound fails (fails closed).
std::vector<std::wstring> FamilyNames(Env& env, const std::wstring& file);
// A fetched or stored file is `pin`'s: its size and SHA-256 equal (why: what differed).
bool Matches(const Pin& pin, const std::vector<u8>& bytes, std::string& why);
// SHA-256 (FIPS 180-4) as lower-case hex.
std::string Sha256Hex(const void* data, size_t size);

// The PC's own Env (registry, Steam's libraries, the folders, GDI), as SourceFace uses it: the probe (fltest -fontprobe) wraps it.
std::unique_ptr<Env> PcEnv();
// The game's (gamefont's hook): the chain with the PC's own Env at Level(), logged; its Source (None: nothing found, the fallback).
// gamefont::kSourcerOff while the level is 0: gamefont then keeps its own answer.
int SourceFace(const std::wstring& dataDir, const std::wstring& family);
// Joins the fetch worker (the logic's stop; idempotent).
void Stop();
} // namespace fontsrc
