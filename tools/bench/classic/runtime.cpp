// What of an install is in operation when its game runs (runtime.h says what and from where). Files read, nothing written,
// nothing loaded or run.
#include "runtime.h"
#include "install.h" // (DacomLibraries: dacom.ini [Libraries] with its @includes)

#include <set>
#include <sstream>

namespace classic
{
namespace
{
// (prefixed: classic_all.cpp compiles every classic source in one translation unit)
std::string RtLower(std::string s)
{
    for (char& c : s)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string RtTrim(std::string s)
{
    s.erase(0, s.find_first_not_of(" \t"));
    const size_t e = s.find_last_not_of(" \t\r\n");
    s.erase(e == std::string::npos ? 0 : e + 1);
    return s;
}
bool RtFile(const std::string& p)
{
    const DWORD a = GetFileAttributesW(Wide(p).c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
bool RtDir(const std::string& p)
{
    const DWORD a = GetFileAttributesW(Wide(p).c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}
std::string RtText(const std::string& p)
{
    std::ifstream f(Wide(p), std::ios::binary);
    return f ? std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()) : std::string();
}
const std::vector<u8>& RtBytes(const std::string& p)
{
    static std::map<std::string, std::vector<u8>> cache;
    auto it = cache.find(RtLower(p));
    if (it != cache.end())
        return it->second;
    std::ifstream f(Wide(p), std::ios::binary);
    std::vector<u8> b = f ? std::vector<u8>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()) : std::vector<u8>();
    return cache[RtLower(p)] = std::move(b);
}
// a file's bytes in lower case, for finding a DLL name in it (cached: one pass per file and process)
const std::string& RtLowerText(const std::string& p)
{
    static std::map<std::string, std::string> cache;
    auto it = cache.find(RtLower(p));
    if (it != cache.end())
        return it->second;
    const std::vector<u8>& b = RtBytes(p);
    std::string low(b.begin(), b.end());
    for (char& c : low)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return cache[RtLower(p)] = std::move(low);
}
bool RtAbsolute(const std::string& p) { return !p.empty() && (p[0] == '\\' || p[0] == '/' || (p.size() > 1 && p[1] == ':')); }
// "EXE\..\dlls\bin\x.dll" as "dlls\bin\x.dll" (a path said, not a path changed)
std::string RtNormal(const std::string& p)
{
    if (p.rfind("\\\\", 0) == 0)
        return p; // (a network path: said as written)
    std::vector<std::string> parts;
    std::stringstream ss(p);
    std::string s;
    while (std::getline(ss, s, '\\'))
        if (s == "..")
        {
            if (!parts.empty() && parts.back() != ".." && !(parts.size() == 1 && parts[0].size() == 2 && parts[0][1] == ':'))
                parts.pop_back();
            else
                parts.push_back(s);
        }
        else if (s != "." && !(s.empty() && !parts.empty()))
            parts.push_back(s);
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i)
        out += (i ? "\\" : "") + parts[i];
    return out;
}
std::string RtParent(const std::string& p)
{
    const size_t s = p.find_last_of("\\/");
    return s == std::string::npos ? p : p.substr(0, s);
}
// one ini file as sections of trimmed lines, comments (';') cut
struct RtLine
{
    std::string section, text;
};
std::vector<RtLine> RtIni(const std::string& path)
{
    std::vector<RtLine> out;
    std::stringstream in(RtText(path));
    std::string line, section;
    while (std::getline(in, line))
    {
        const std::string t = RtTrim(line.substr(0, line.find(';')));
        if (t.empty())
            continue;
        if (t[0] == '[')
        {
            section = RtLower(RtTrim(t.substr(1, t.find(']') - 1)));
            continue;
        }
        out.push_back({section, t});
    }
    return out;
}
std::string RtKey(const std::string& t) { return RtLower(RtTrim(t.substr(0, t.find('=')))); }
std::string RtValue(const std::string& t) { return t.find('=') == std::string::npos ? "" : RtTrim(t.substr(t.find('=') + 1)); }

// ---- a PE file's imports (the DLL names its import table lists; delay loads are not needed to load)
u32 RtU32(const std::vector<u8>& b, size_t at) { return at + 4 <= b.size() ? b[at] | b[at + 1] << 8 | b[at + 2] << 16 | static_cast<u32>(b[at + 3]) << 24 : 0; }
u16 RtU16(const std::vector<u8>& b, size_t at) { return at + 2 <= b.size() ? static_cast<u16>(b[at] | b[at + 1] << 8) : 0; }
// the file position of an RVA (headers: the same; else through the section table); SIZE_MAX outside the file's data
size_t RtFileAt(const std::vector<u8>& b, u32 rva)
{
    if (b.size() < 0x40 || b[0] != 'M' || b[1] != 'Z')
        return SIZE_MAX;
    const u32 pe = RtU32(b, 0x3C);
    if (pe + 24 > b.size() || RtU32(b, pe) != 0x00004550)
        return SIZE_MAX;
    const u16 sections = RtU16(b, pe + 6), optSize = RtU16(b, pe + 20);
    const u32 headers = RtU32(b, pe + 24 + 60); // SizeOfHeaders (the same offset in PE32 and PE32+)
    if (rva < headers)
        return rva < b.size() ? rva : SIZE_MAX;
    for (u16 i = 0; i < sections; ++i)
    {
        const size_t s = pe + 24 + optSize + static_cast<size_t>(i) * 40;
        const u32 vsize = RtU32(b, s + 8), vaddr = RtU32(b, s + 12), rawSize = RtU32(b, s + 16), rawPtr = RtU32(b, s + 20);
        if (rva >= vaddr && rva < vaddr + (std::max)(vsize, rawSize))
            return rva - vaddr < rawSize && rawPtr + (rva - vaddr) < b.size() ? rawPtr + (rva - vaddr) : SIZE_MAX;
    }
    return SIZE_MAX;
}
std::vector<std::string> RtImports(const std::vector<u8>& b, bool& pe)
{
    std::vector<std::string> out;
    pe = false;
    if (b.size() < 0x40 || b[0] != 'M' || b[1] != 'Z')
        return out;
    const u32 at = RtU32(b, 0x3C);
    if (at + 24 > b.size() || RtU32(b, at) != 0x00004550)
        return out;
    pe = true;
    const size_t opt = at + 24;
    const u16 magic = RtU16(b, opt);
    const size_t dirs = opt + (magic == 0x20b ? 112 : 96);
    const u32 rva = RtU32(b, dirs + 8); // directory 1: the imports
    if (!rva)
        return out;
    size_t d = RtFileAt(b, rva);
    for (int n = 0; d != SIZE_MAX && d + 20 <= b.size() && n < 512; ++n, d += 20)
    {
        const u32 nameRva = RtU32(b, d + 12);
        if (!nameRva && !RtU32(b, d) && !RtU32(b, d + 16))
            break;
        const size_t s = RtFileAt(b, nameRva);
        if (s == SIZE_MAX)
            continue;
        std::string name;
        for (size_t i = s; i < b.size() && b[i] && name.size() < 260; ++i)
            name += static_cast<char>(b[i]);
        out.push_back(name);
    }
    return out;
}
std::string RtSystemDir()
{
    char d[MAX_PATH] = {};
    // the game is a 32-bit program: on 64-bit Windows its System32 is SysWOW64
    if (!GetSystemWow64DirectoryA(d, MAX_PATH))
        GetSystemDirectoryA(d, MAX_PATH);
    return d;
}
const std::set<std::string>& RtKnownDlls()
{
    // the DLLs Windows always takes from its own folder (HKLM\SYSTEM\...\Session Manager\KnownDLLs; read only)
    static std::set<std::string> known;
    static bool read = false;
    if (read)
        return known;
    read = true;
    HKEY k = nullptr;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Session Manager\\KnownDLLs", 0, KEY_READ, &k) == ERROR_SUCCESS)
    {
        for (DWORD i = 0;; ++i)
        {
            char name[256], data[260];
            DWORD nl = 256, dl = 260, type = 0;
            const LONG q = RegEnumValueA(k, i, name, &nl, nullptr, &type, reinterpret_cast<BYTE*>(data), &dl);
            if (q == ERROR_NO_MORE_ITEMS)
                break;
            if (q == ERROR_SUCCESS && type == REG_SZ)
                known.insert(RtLower(std::string(data, strnlen(data, dl))));
        }
        RegCloseKey(k);
    }
    return known;
}
// where Windows finds a DLL a module needs (the standard order for a program: the program's folder, the system folder, the
// Windows folder, the working folder (EXE when started normally), PATH); "" not found
std::string RtFindNeed(const std::string& exeDir, const std::string& name)
{
    const std::string n = RtLower(name);
    if (n.rfind("api-ms-", 0) == 0 || n.rfind("ext-ms-", 0) == 0)
        return "(a Windows API set)";
    std::vector<std::string> dirs = {exeDir, RtSystemDir()};
    char w[MAX_PATH] = {};
    if (GetWindowsDirectoryA(w, MAX_PATH))
        dirs.push_back(w);
    if (const char* path = getenv("PATH"))
    {
        std::stringstream ss(path);
        std::string d;
        while (std::getline(ss, d, ';'))
            if (!d.empty())
                dirs.push_back(d);
    }
    for (const std::string& d : dirs)
        if (RtFile(d + "\\" + name))
            return d + "\\" + name;
    return "";
}
// a found DLL: loads when every DLL its import table needs is found; else the first missing one, said
bool RtNeedsFound(const std::string& exeDir, const std::string& file, std::string& why)
{
    bool pe = false;
    const std::vector<std::string> needs = RtImports(RtBytes(file), pe);
    if (!pe)
        return why = "not a program library (no PE header)", false;
    for (const std::string& n : needs)
        if (RtFindNeed(exeDir, n).empty())
        {
            why = "it needs " + n + ", which is neither beside the exe nor in Windows' folders";
            if (RtFile(RtParent(file) + "\\" + n))
                why += " (one lies beside the DLL itself, where Windows does not look for what a DLL needs)";
            return false;
        }
    return true;
}

// DACOM's search folder (engine-dacom.md section 3): DllPath absolute as is; relative from the exe's folder, ".\" segments
// skipped, each "..\" one folder up; empty: SearchPath's own order
std::string RtDllPath(const std::string& root, std::string& how)
{
    const std::string exeDir = root + "\\EXE";
    std::string dllPath, ignore;
    bool any = false;
    for (const RtLine& l : RtIni(exeDir + "\\dacom.ini"))
        if (l.section == "dacom")
        {
            if (RtKey(l.text) == "dllpath" && !any)
                dllPath = RtValue(l.text), any = true;
            else if (RtKey(l.text) == "ignoredacomenv")
                ignore = RtValue(l.text);
        }
    // IgnoreDACOMEnv: "true..." or a non-zero number not starting with "false" ignores the environment's DACOM
    const std::string il = RtLower(ignore);
    const bool ignored = il.rfind("true", 0) == 0 || (il.rfind("false", 0) != 0 && atoi(il.c_str()) != 0);
    std::string env;
    if (const char* e = getenv("DACOM"))
        env = e;
    std::string dir;
    if (!any || dllPath.empty())
        dir = exeDir, how = "no DllPath in dacom.ini [DACOM]: SearchPath's own order (the exe's folder first)";
    else if (RtAbsolute(dllPath))
        dir = dllPath, how = "dacom.ini [DACOM] DllPath = " + dllPath;
    else
    {
        std::string rest = dllPath, base = exeDir;
        for (;;)
        {
            if (rest.rfind(".\\", 0) == 0 || rest.rfind("./", 0) == 0)
                rest = rest.substr(2);
            else if (rest.rfind("..\\", 0) == 0 || rest.rfind("../", 0) == 0)
                rest = rest.substr(3), base = RtParent(base);
            else
                break;
        }
        if (!rest.empty() && rest[0] == '.')
            how = "dacom.ini [DACOM] DllPath = " + dllPath + ": a form the game's reader never gets past (it hangs at start: engine-dacom.md)";
        else
            how = "dacom.ini [DACOM] DllPath = " + dllPath;
        dir = rest.empty() ? base : base + "\\" + rest;
    }
    if (!env.empty())
        how += ignored ? "; the DACOM environment variable is set here but IgnoreDACOMEnv ignores it"
                       : "; the DACOM environment variable is set here (" + env + ") and dacom.ini does not ignore it: a game started from this "
                         "environment searches there instead";
    return dir;
}

Runtime Compute(const std::string& root)
{
    Runtime rt;
    const std::string exeDir = root + "\\EXE";
    rt.dllPath = RtDllPath(root, rt.dllPathHow);
    // ---- dacom.ini [Libraries] (with its @includes beside it: install.cpp DacomLibraries)
    for (const DacomLibrary& l : DacomLibraries(root))
    {
        if (l.include)
            continue;
        RunDll d;
        d.name = l.file, d.args = l.args, d.route = "dacom.ini [Libraries]" + (RtLower(l.from) == "dacom.ini" ? std::string() : " (through " + l.from + ")");
        d.when = "at start";
        const std::string at = RtAbsolute(l.file) ? l.file : rt.dllPath + "\\" + l.file;
        if (RtFile(at))
        {
            d.path = at;
            std::string why;
            d.loads = RtNeedsFound(exeDir, at, why);
            d.why = d.loads ? "found on DACOM's path" : "found, but does not load: " + why;
        }
        else
        {
            d.why = "not found where DACOM looks (" + rt.dllPath + "): the game skips it (its error log: \"AddLibrary: unable to find dll\")";
            // the same name elsewhere in the install, said (DACOM never looks there)
            for (const char* other : {"DLLS\\BIN", "EXE", "DLLS"})
                if (RtFile(root + "\\" + other + "\\" + l.file) && RtLower(root + "\\" + other) != RtLower(rt.dllPath))
                    d.why += "; there is one in " + std::string(other) + ", where DACOM does not look";
        }
        rt.plugins.push_back(d);
    }
    // ---- freelancer.ini [Initial SP DLLs] / [Initial MP DLLs]: Server.dll's controllers (server.md), loaded at each game load;
    // `path` before relative names; Content.dll is the game's own
    const std::vector<RtLine> fl = RtIni(exeDir + "\\freelancer.ini");
    for (const char* sec : {"initial sp dlls", "initial mp dlls"})
    {
        const bool sp = std::string(sec) == "initial sp dlls";
        std::string path;
        for (const RtLine& l : fl)
            if (l.section == sec)
            {
                const std::string k = RtKey(l.text);
                if (k == "path")
                {
                    path = RtValue(l.text);
                    continue;
                }
                if (k != "dll")
                    continue;
                std::string v = RtValue(l.text);
                const std::string file = RtTrim(v.substr(0, v.find(',')));
                if (RtLower(file) == "content.dll")
                    continue;
                RunDll d;
                d.name = file, d.args = v.find(',') == std::string::npos ? "" : RtTrim(v.substr(v.find(',') + 1));
                d.route = sp ? "freelancer.ini [Initial SP DLLs]" : "freelancer.ini [Initial MP DLLs]";
                d.when = sp ? "at each single-player game load (Server.dll: LoadLibrary, then its CreateInstance)"
                            : "only when this game runs a multiplayer server (not in single player)";
                // a relative path from the working folder (EXE when the game is started normally)
                const std::string dir = path.empty() ? exeDir : RtAbsolute(path) ? path : exeDir + "\\" + path;
                const std::string at = RtAbsolute(file) ? file : dir + "\\" + file;
                std::string found = RtFile(at) ? at : "";
                if (found.empty() && path.empty())
                    found = RtFindNeed(exeDir, file);
                if (!found.empty())
                {
                    d.path = RtNormal(found);
                    std::string why;
                    d.loads = RtNeedsFound(exeDir, found, why);
                    d.why = d.loads ? "found" + (path.empty() ? std::string() : " (path = " + path + ")") : "found, but does not load: " + why;
                }
                else
                    d.why = "not found (" + at + "): Server.dll skips it";
                rt.plugins.push_back(d);
            }
    }
    // ---- [Resources]: slot 0 resources.dll, then each DLL line in order; LoadLibrary by name (the exe's folder first)
    {
        std::vector<std::string> names = {"resources.dll"};
        for (const RtLine& l : fl)
            if (l.section == "resources" && RtKey(l.text) == "dll")
                names.push_back(RtValue(l.text));
        for (size_t i = 0; i < names.size(); ++i)
        {
            RunDll d;
            d.name = names[i], d.slot = static_cast<int>(i), d.route = i ? "freelancer.ini [Resources]" : "the exe itself (resources.dll)";
            d.when = "at start";
            const std::string at = RtFindNeed(exeDir, names[i]);
            d.path = at, d.loads = !at.empty();
            d.why = d.loads ? "slot " + std::to_string(i) + " (ids " + std::to_string(i * 65536) + " up)"
                            : "slot " + std::to_string(i) + ": the DLL is missing; the game keeps the slot, its texts are not found";
            rt.resources.push_back(d);
        }
    }
    // ---- DLLs beside the exe with a system DLL's name: loaded in place of the system's when a module the game loads asks for
    // that name (its import table, or the name in its bytes: a LoadLibrary by name) and Windows does not pin it (KnownDLLs)
    {
        std::vector<std::string> modules = {exeDir + "\\Freelancer.exe"};
        std::set<std::string> seen = {RtLower(modules[0])};
        for (const RunDll& d : rt.plugins)
            if (d.loads && seen.insert(RtLower(d.path)).second)
                modules.push_back(d.path);
        for (size_t i = 0; i < modules.size() && modules.size() < 256; ++i) // (their imports found beside the exe, in turn)
        {
            bool pe = false;
            for (const std::string& n : RtImports(RtBytes(modules[i]), pe))
                if (RtFile(exeDir + "\\" + n) && seen.insert(RtLower(exeDir + "\\" + n)).second)
                    modules.push_back(exeDir + "\\" + n);
        }
        const std::string sys = RtSystemDir();
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA((exeDir + "\\*.dll").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE)
        {
            do
            {
                const std::string n = fd.cFileName, nl = RtLower(n);
                if (!RtFile(sys + "\\" + n))
                    continue;
                RunDll d;
                d.name = n, d.path = exeDir + "\\" + n, d.route = "beside the exe, with the name of Windows' own " + n;
                d.when = "at start";
                std::string asker;
                for (const std::string& m : modules) // (an import first: the surer answer)
                {
                    bool pe = false;
                    for (const std::string& imp : RtImports(RtBytes(m), pe))
                        if (RtLower(imp) == nl && asker.empty())
                            asker = m.substr(m.find_last_of('\\') + 1) + " imports it";
                }
                for (size_t i = 0; i < modules.size() && asker.empty(); ++i)
                    if (RtLowerText(modules[i]).find(nl) != std::string::npos)
                        asker = modules[i].substr(modules[i].find_last_of('\\') + 1) + " names it (loaded by name)";
                if (RtKnownDlls().count(nl))
                    d.why = "Windows always uses its own " + n + " (a KnownDLL): this one is not loaded";
                else if (asker.empty())
                    d.why = "nothing the game loads asks for " + n + ": not loaded (another plugin may load it)";
                else
                    d.loads = true, d.why = "loaded in place of Windows' own: " + asker;
                rt.proxies.push_back(d);
            } while (FindNextFileA(h, &fd));
            FindClose(h);
        }
    }
    // ---- FLPatch: EXE\patches.ini, read in its DllMain (it opens "patches.ini" from the working folder: EXE when started normally)
    for (const RunDll& d : rt.plugins)
        if (d.loads && RtLower(d.name.substr(d.name.find_last_of("\\/") + 1)) == "flpatch.dll")
            rt.flpatch = true;
    if (rt.flpatch)
    {
        rt.patches = ParsePatches(RtText(exeDir + "\\patches.ini"), &rt.patchProblems);
        for (const PatchRow& p : rt.patches)
            ++(RtLower(p.module) == "freelancer.exe" ? rt.patchExe : rt.patchOther);
    }
    // ---- the user-data folder (Common.dll GetUserDataPath: My Games\Freelancer; flplusplus moves it: save_in_directory =
    // EXE\..\SAVE, else save_folder_name under My Games: docs\game "GetUserDataPath") and PerfOptions.ini
    {
        bool flpp = false;
        for (const RunDll& d : rt.plugins)
            flpp = flpp || (d.loads && RtLower(d.name) == "flplusplus.dll");
        std::string folderName = "Freelancer";
        bool inDir = false;
        if (flpp)
            for (const RtLine& l : RtIni(exeDir + "\\flplusplus.ini"))
                if (l.section == "flplusplus")
                {
                    if (RtKey(l.text) == "save_in_directory")
                        inDir = RtLower(RtValue(l.text)) == "true";
                    else if (RtKey(l.text) == "save_folder_name" && !RtValue(l.text).empty())
                        folderName = RtValue(l.text);
                }
        // this user's Documents folder as Windows keeps it (HKCU ...\Explorer\User Shell Folders "Personal", read only; the shell
        // headers stay out of classic_all.cpp's one translation unit)
        std::string docs;
        HKEY k = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\User Shell Folders", 0, KEY_READ, &k) == ERROR_SUCCESS)
        {
            wchar_t v[MAX_PATH * 2] = {}, e[MAX_PATH * 2] = {};
            DWORD size = sizeof v - sizeof(wchar_t), type = 0;
            if (RegQueryValueExW(k, L"Personal", nullptr, &type, reinterpret_cast<BYTE*>(v), &size) == ERROR_SUCCESS &&
                ExpandEnvironmentStringsW(v, e, MAX_PATH * 2))
            {
                char b[MAX_PATH * 4] = {};
                WideCharToMultiByte(CP_UTF8, 0, e, -1, b, sizeof b - 1, nullptr, nullptr);
                docs = b;
            }
            RegCloseKey(k);
        }
        if (docs.empty())
            if (const char* up = getenv("USERPROFILE"))
                docs = std::string(up) + "\\Documents";
        if (inDir)
            rt.userData = root + "\\SAVE", rt.userDataHow = "flplusplus.ini save_in_directory = true: the install's SAVE folder";
        else
            rt.userData = docs + "\\My Games\\" + folderName,
            rt.userDataHow = flpp ? "flplusplus.ini save_folder_name = " + folderName + ": My Games\\" + folderName + " in this user's Documents"
                                  : "the game's own: My Games\\Freelancer in this user's Documents";
        const std::string perf = rt.userData + "\\PerfOptions.ini";
        for (const RtLine& l : RtIni(perf))
            if (l.section == "display" && RtKey(l.text) == "size")
                rt.perfSize = RtValue(l.text);
        rt.perfHow = rt.perfSize.empty() ? (RtFile(perf) ? perf + " has no [Display] size" : "no " + perf + ": the game writes it at its first start")
                                         : "the game starts at " + rt.perfSize + " (" + perf + " [Display] size; a launcher may write it before the start)";
    }
    // ---- run-time text overlays: FLRocket's FLClientHook (docs\research\flathack.md 2.1), on by its environment variables
    for (const RunDll& d : rt.plugins)
        if (RtLower(d.name).rfind("flclienthook", 0) == 0)
        {
            const char* on = getenv("FLCLIENTHOOK_RESOURCE_OVERLAY");
            const char* at = getenv("FLCLIENTHOOK_OVERLAY_PATH");
            rt.lines.push_back(d.name + (d.loads ? " loads" : " is listed but does not load") +
                               ": its text overlay (overlay.json) replaces resource texts while the game runs, only when its launcher sets "
                               "FLCLIENTHOOK_RESOURCE_OVERLAY=1 (here: " + std::string(on ? on : "not set") + "; FLCLIENTHOOK_OVERLAY_PATH " +
                               (at ? at : "not set") + "). The bench's own text lookup reads the resource DLLs as they are on disk; a capture holds the overlaid texts");
        }
    for (const char* f : {"\\overlay.json", "\\EXE\\overlay.json"})
        if (RtFile(root + f))
            rt.lines.push_back(std::string("a text overlay file is here (") + (f + 1) + "): it applies only through the plugin that reads it");
    return rt;
}
} // namespace

std::vector<PatchRow> ParsePatches(const std::string& text, std::vector<std::string>* problems)
{
    std::vector<PatchRow> out;
    std::stringstream in(text);
    std::string line, section, module, type = "h";
    u32 offset = 0;
    bool haveOffset = false;
    int n = 0;
    while (std::getline(in, line))
    {
        ++n;
        const std::string t = RtTrim(line.substr(0, line.find(';')));
        if (t.empty())
            continue;
        if (t[0] == '[')
        {
            section = RtLower(RtTrim(t.substr(1, t.find(']') - 1)));
            module.clear(), type = "h", offset = 0, haveOffset = false; // (each [Patch] starts afresh: its locals)
            continue;
        }
        if (section != "patch")
            continue;
        const std::string k = RtKey(t), v = RtValue(t);
        if (k == "module")
            module = v;
        else if (k == "offset")
            offset = static_cast<u32>(strtoul(v.c_str(), nullptr, 16)), haveOffset = true;
        else if (k == "type")
            type = v.empty() ? "h" : RtLower(v.substr(0, 1));
        else if (k == "value")
        {
            if (module.empty() || !haveOffset || offset == 0)
            {
                if (problems)
                    problems->push_back("patches.ini line " + std::to_string(n) + ": no " + (module.empty() ? "module" : "offset") + ": FLPatch skips it");
                continue;
            }
            PatchRow r;
            r.module = module, r.type = std::string("hibfd").find(type) == std::string::npos ? "h" : type, r.offset = offset, r.line = n;
            // a module named without its extension: GetModuleHandleA adds ".dll" (FLPatch's README: "common" is fine)
            if (r.module.find('.') == std::string::npos)
                r.module += ".dll";
            if (RtLower(r.module) == "dalib.dll")
                r.offset += 0xC00; // (FLPatch adds it to the module handle: main.cpp "Wtf?")
            auto put = [&](const void* p, size_t size) { r.bytes.assign(static_cast<const u8*>(p), static_cast<const u8*>(p) + size); };
            if (r.type == "i")
            {
                const int x = atoi(v.c_str());
                put(&x, 4);
            }
            else if (r.type == "b")
            {
                const char x = static_cast<char>(atoi(v.c_str()));
                put(&x, 1);
            }
            else if (r.type == "f")
            {
                const float x = static_cast<float>(atof(v.c_str()));
                put(&x, 4);
            }
            else if (r.type == "d")
            {
                const double x = static_cast<double>(static_cast<float>(atof(v.c_str()))); // (read as a float: its README)
                put(&x, 8);
            }
            else // hex: every two hex digits a byte, anything else skipped (utils.cpp StringToHex)
            {
                std::string pair;
                for (char c : v)
                    if (isxdigit(static_cast<unsigned char>(c)) && (pair += c).size() == 2)
                        r.bytes.push_back(static_cast<u8>(strtoul(pair.c_str(), nullptr, 16))), pair.clear();
            }
            out.push_back(r);
        }
    }
    return out;
}

int ApplyExeRows(const std::vector<PatchRow>& rows, std::vector<u8>& exe, int* skipped)
{
    int applied = 0, skip = 0;
    for (const PatchRow& r : rows)
    {
        if (RtLower(r.module) != "freelancer.exe")
            continue;
        const size_t at = RtFileAt(exe, r.offset);
        const size_t end = r.bytes.empty() ? at : RtFileAt(exe, r.offset + static_cast<u32>(r.bytes.size()) - 1);
        if (at == SIZE_MAX || end == SIZE_MAX || end != at + r.bytes.size() - (r.bytes.empty() ? 0 : 1))
        {
            ++skip;
            continue;
        }
        memcpy(&exe[at], r.bytes.data(), r.bytes.size());
        ++applied;
    }
    if (skipped)
        *skipped = skip;
    return applied;
}

const Runtime& ReadRuntime(const std::string& root)
{
    // cached per folder and per state of the files it is read from (a long-running server sees an edit)
    static std::map<std::string, std::pair<std::string, Runtime>> cache;
    std::string stamp;
    for (const char* f : {"\\EXE\\dacom.ini", "\\EXE\\freelancer.ini", "\\EXE\\patches.ini", "\\EXE\\flplusplus.ini"})
    {
        WIN32_FILE_ATTRIBUTE_DATA a = {};
        if (GetFileAttributesExW(Wide(root + f).c_str(), GetFileExInfoStandard, &a))
            stamp += std::to_string(a.ftLastWriteTime.dwLowDateTime) + "." + std::to_string(a.nFileSizeLow) + ";";
        else
            stamp += "-;";
    }
    auto& slot = cache[RtLower(root)];
    if (slot.first != stamp || slot.first.empty())
        slot = {stamp, Compute(root)};
    return slot.second;
}

bool PluginLoads(const std::string& root, const char* dll, std::string* how)
{
    for (const RunDll& d : ReadRuntime(root).plugins)
    {
        const std::string base = RtLower(d.name.substr(d.name.find_last_of("\\/") == std::string::npos ? 0 : d.name.find_last_of("\\/") + 1));
        if (base == dll && d.loads)
        {
            if (how)
                *how = d.route + ", " + d.when;
            return true;
        }
    }
    return false;
}
} // namespace classic
