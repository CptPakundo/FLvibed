// What of an install is in operation when its game runs (audit 326_ "FLMM-modded installs"; the maintainer, 23 Nov 2026: "the
// bench should preview the way a current game install behaves in actuality"). Each answer read from the install's files the
// way the game reads them, with its source:
//   - the plugins, by the route the game loads them on: dacom.ini [Libraries] through DACOM's DllPath (Freelancer-Decomp
//     docs\ini\engine-dacom.md sections 3-4: SearchPathA(DllPath, name), no other folder), freelancer.ini [Initial SP DLLs] /
//     [Initial MP DLLs] with their `path` (docs\ini\server.md: loaded by Server.dll at each game load, LoadLibrary then
//     CreateInstance), and a found DLL whose own imports cannot be found does not load either;
//   - freelancer.ini [Resources]: the slots in order (0 resources.dll, then each DLL line; a failed load keeps its slot:
//     docs\ini\client-ui-config.md:344);
//   - DLLs beside the exe that carry a system DLL's name (a wrapper or proxy): loaded in place of the system's only when a
//     module the game loads asks for that name and Windows does not pin it (KnownDLLs);
//   - FLPatch's EXE\patches.ini (research\repos\FLPatch\src\main.cpp: module base + offset, written in its DllMain);
//   - the settings the game starts with (PerfOptions.ini in the user-data folder flplusplus points to);
//   - run-time text overlays (FLRocket's FLClientHook and its overlay.json, docs\research\flathack.md 2.1).
// The silent engine runs the install's own exe, so it meets all of these as the game does; the native drawer reads the exe
// and data itself and applies what is said here (the FLPatch rows of Freelancer.exe: model.cpp ExeDword).
#pragma once
#include "cmd.h"

#include <string>
#include <vector>

namespace classic
{
// One DLL the game may load, on one route
struct RunDll
{
    std::string name, args;     // as listed (args: the rest of the line)
    std::string route;          // "dacom.ini [Libraries]", "freelancer.ini [Initial SP DLLs]", ...
    std::string path;           // where the game finds it ("" not found)
    bool loads = false;         // found, and its imports found
    std::string when;           // "at start", "at each single-player game load", ...
    std::string why;            // plain words: how it was found, or why it does not load
    int slot = -1;              // [Resources]: its slot (ids >> 16)
};

// One [Patch] row of EXE\patches.ini as FLPatch reads it
struct PatchRow
{
    std::string module, type; // type: h, i, b, f, d (FLPatch's GetPatchType: the first letter)
    u32 offset = 0;
    std::vector<u8> bytes;    // what FLPatch writes
    int line = 0;
};
// FLPatch's reading of patches.ini (src\main.cpp LoadPatches): [Patch] sections; module / offset (hex) / type set the row,
// each `value` writes with the current ones (a module named "dalib.dll" gets +0xC00: its "Wtf?" line); a row with no module
// or offset is skipped. `problems` gets each skipped row in plain words.
std::vector<PatchRow> ParsePatches(const std::string& text, std::vector<std::string>* problems);
// The rows of Freelancer.exe applied to a copy of its file as the loaded image has them: offset = RVA (the exe is never
// relocated: FLPatch's module handle is its image base); each row's file position from the section table. Returns the rows
// applied; rows outside the file's data (an uninitialised section) are counted in `skipped`.
int ApplyExeRows(const std::vector<PatchRow>& rows, std::vector<u8>& exeFile, int* skipped);

struct Runtime
{
    std::string dllPath, dllPathHow;          // DACOM's search folder and how it was found
    std::vector<RunDll> plugins;              // dacom.ini, then [Initial SP DLLs], then [Initial MP DLLs]
    std::vector<RunDll> resources;            // [Resources], slot order (resources.dll first)
    std::vector<RunDll> proxies;              // EXE DLLs with a system DLL's name
    bool flpatch = false;                     // FLPatch.dll loads
    std::vector<PatchRow> patches;            // EXE\patches.ini's rows (read when FLPatch loads)
    int patchExe = 0, patchOther = 0;
    std::vector<std::string> patchProblems;
    std::string userData, userDataHow;        // the folder the game keeps its settings and saves in
    std::string perfSize, perfHow;            // PerfOptions.ini [Display] size
    std::vector<std::string> lines;           // other facts in operation (overlays, environment), plain words
};
// The install's run-time picture (cached per folder for this process)
const Runtime& ReadRuntime(const std::string& root);
// True when the game loads `dll` (lower case, e.g. "hudshift.dll") on some route; `how` says which and when
bool PluginLoads(const std::string& root, const char* dll, std::string* how = nullptr);
} // namespace classic
