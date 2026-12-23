// The install picker's back end and the proof's plan (audit 326_ unit E4; install.cpp says the verbs). Any Freelancer folder:
// what it is and what the bench can draw of it, every answer read from that folder's own files, nothing assumed of HD Edition.
#pragma once
#include "cmd.h"

#include <string>
#include <vector>

namespace classic
{
// One [Libraries] line of EXE\dacom.ini (and of the files it @includes, beside it)
struct DacomLibrary
{
    std::string file, args, from;
    bool exists = false;
    bool include = false; // an @include line (file = the included ini)
};
std::vector<DacomLibrary> DacomLibraries(const std::string& root);

// One edit of an HD Edition patch list (FLDOCS\BinaryEdits.patch: "<file> <sha1>. Base: ..." blocks, then
// "OFFSET: Type original -> new = what. ~author"; a leading '#' marks an edit the installer applies as an option)
struct PatchEdit
{
    std::string file, type, original, replaced, what;
    u32 offset = 0; // in the file
    bool optional = false;
};
std::vector<PatchEdit> ReadPatchDoc(const std::string& text, const std::string& onlyFile);
// "applied", "original" or "other": the file's bytes at the edit's offset
std::string PatchState(const std::vector<u8>& file, const PatchEdit& e);

// A mod package the bench knows (tools\bench\mod_places.tsv): an FL Mod Manager package (a folder with script.xml), its
// title (<header name="...">) and the files FLMM would copy into a game (docs\research\flmm.md section 3: all but readme.txt,
// readme.html, installinfo.txt, the *.xml files and the Extras / Options / Update folders), relative and lower case, with sizes
struct ModPackage
{
    std::string folder, title;
    std::vector<std::pair<std::string, unsigned long long>> files;
};
ModPackage ReadPackage(const std::string& folder);
const std::vector<ModPackage>& KnownPackages(); // (read once per process)
// More packages for this process: a package folder, or a folder of them (FL Mod Manager's mods\: `flbench install --packages`)
void AddPackagePlace(const std::string& folder);
// A game folder against a package, file for file: the same (size; under EXE and DLLS the bytes too), other, missing.
// `holds`: none missing and at most 1 in 20 other (a player's own edits, a tool's added line): the package's files are here.
struct PackageMatch
{
    int same = 0, differ = 0, missing = 0;
    std::vector<std::string> differs, missings; // (the first 12 of each)
    bool holds = false;
};
PackageMatch MatchPackage(const std::string& root, const ModPackage& p);

struct InstallReport
{
    std::string root, product, version, exeSha1, chainKind, key;
    // the identification (`flbench installs`): the exe's FileVersion, the build tools\bench\installs.tsv names for its SHA-1
    // ("" a build the bench has not seen) and where that table saw it, the proof's line and what the install key was made of
    std::string exeVersion, known, knownSeen, proofLine, keyMade;
    std::vector<std::string> lines, plugins, patches;
    // what runs with it: the mods in it in order ("" none found: modsLine) and how they were found; each mod in plain words; what
    // does not add up about them; every DLL the game would load that does not load (name, route: why); what is in operation
    // when the game runs (runtime.h: the plugins that load, wrappers, FLPatch's rows, the settings it starts with, overlays)
    std::string modsLine, modsHow;
    std::vector<std::string> mods, modProblems, notLoaded, running;
    struct Cap
    {
        std::string what;
        int level = 0; // 0 drawn natively, 1 in part, 2 not drawn
        std::string how;
    };
    std::vector<Cap> caps;
    int worst = 0; // the worst level; 3 not an install
    bool proven = false;
};
InstallReport ReadInstall(const std::string& root);

std::string Sha1Hex(const std::vector<u8>& data);
// The file's FileVersion (and its FileDescription / ProductName) from its version resource; "" when it has none
std::string FileVersionOf(const std::string& path, std::string* description);
// The repository's folder (the one holding build\bench\flbench.exe two levels down)
std::string FlvibedRoot();
// Where the bench's throw-away output goes (worlds\, scenes\ ...): a main checkout's (its .git a folder, as tools\lean.ps1
// topdirs tells one) is the project's local state beside it, ..\.flvibed\; a lane's, or an exported copy's, its own scratch\ (the
// scripts' twin: tools\bench\engine\world_root.ps1). Made when missing; no trailing backslash
std::string ScratchRoot();
// The maintainer's no-games flag (..\.flvibed\no_games.flag above the repository, and FLVIBED_STATE_DIR's too when set): true with
// its path while it exists or cannot be checked
bool NoGamesFlag(std::string& where);
// The install's key: a SHA-1 (16 hex digits) over what decides its picture; `made` lists the parts
std::string InstallKey(const std::string& root, std::string& made);
// <repository>\research\experience\bench\proof\<key>
std::string ProofDir(const std::string& key);
// True when the store holds a proof set for this install and machine (its verdict.txt's first line PROVEN); `line` says which
bool ProofStatus(const std::string& root, std::string& key, std::string& line, std::string* made = nullptr);

int InstallMain(int argc, char** argv); // flbench install
int ProveMain(int argc, char** argv);   // flbench prove
} // namespace classic
