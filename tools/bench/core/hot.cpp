// FLvibed design bench - a saved source redrawn in seconds (hot.h).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "hot.h"

#include "core_api.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <map>
#include <set>

namespace benchhot
{
namespace
{
using Clock = std::chrono::steady_clock;

std::string g_root, g_bench, g_why;
bool g_armed = false;
// the recipe build.cmd wrote (and a promotion writes again: Promote)
std::string g_cflags, g_libs;
std::vector<std::string> g_globs;         // the folders whose every .cpp is in the library (relative; a new one joins)
std::vector<std::string> g_srcs;          // the core library's sources (relative)
std::map<std::string, std::string> g_obj; // source -> the object in use (the build's, or a reload's); "" none yet: compiled at the next build
std::wstring g_env;                       // the compiler's environment block
// what each side is built from (lower-case full paths under the root)
std::map<std::string, std::set<std::string>> g_coreDeps; // source -> its own path and every header it includes
std::map<std::string, std::set<std::string>> g_progDeps; // program object -> the same
std::map<std::string, FILETIME> g_seen;                  // every watched file's last write
std::vector<HANDLE> g_watch;
std::set<std::string> g_watchDirs;
std::vector<std::string> g_removed; // sources that left the library since the build (a file of a glob folder deleted)
bool g_relink = false;              // one did: the library is linked again without it

// the step in flight
enum class Kind { None, Hot, Full };
Kind g_kind = Kind::None;
HANDLE g_proc = nullptr;
std::string g_dir, g_log, g_state = "idle", g_message, g_logTail, g_aside;
std::vector<std::string> g_changed, g_building, g_pendingFiles;
bool g_pending = false, g_pendingFull = false, g_restart = false, g_waitPicture = false;
Clock::time_point g_lastChange, g_buildStart;
long long g_saveMs = 0;        // the save's time (the newest changed file's last write, ms since 1601)
long long g_buildMs = 0, g_loadMs = 0, g_readyMs = 0, g_pictureMs = 0; // the last reload's: build, load, save->ready, save->picture
int g_count = 0;

std::string Lower(std::string s)
{
    for (char& c : s)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}
long long NowMs1601()
{
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    return static_cast<long long>((static_cast<unsigned long long>(ft.dwHighDateTime) << 32 | ft.dwLowDateTime) / 10000);
}
long long Ms1601(const FILETIME& ft) { return static_cast<long long>((static_cast<unsigned long long>(ft.dwHighDateTime) << 32 | ft.dwLowDateTime) / 10000); }
bool Stat(const std::string& path, FILETIME& ft)
{
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &d))
        return false;
    ft = d.ftLastWriteTime;
    return true;
}
bool ReadAll(const std::string& path, std::string& out)
{
    FILE* f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    char b[65536];
    out.clear();
    for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;)
        out.append(b, n);
    fclose(f);
    return true;
}
std::string Rel(const std::string& lowerFull) { return lowerFull.size() > g_root.size() ? lowerFull.substr(g_root.size()) : lowerFull; }
std::string FileName(const std::string& s) { return s.substr(s.find_last_of('\\') + 1); }
std::string Stem(const std::string& s)
{
    const std::string f = FileName(s);
    return f.substr(0, f.rfind('.'));
}
std::string CoreObj(const std::string& s) { return "build\\bench\\core\\obj\\" + Stem(s) + ".obj"; }
bool Has(const std::vector<std::string>& v, const std::string& s)
{
    for (const std::string& x : v)
        if (Lower(x) == Lower(s))
            return true;
    return false;
}

// a /sourceDependencies file: its "Source" and "Includes", the ones under the root, lower-case
bool ReadDeps(const std::string& file, std::string& source, std::set<std::string>& out)
{
    std::string t;
    if (!ReadAll(file, t))
        return false;
    const std::string lroot = Lower(g_root);
    size_t at = 0;
    bool inIncludes = false;
    while ((at = t.find('"', at)) != std::string::npos)
    {
        const size_t end = t.find('"', at + 1);
        if (end == std::string::npos)
            break;
        std::string s = t.substr(at + 1, end - at - 1);
        at = end + 1;
        if (s == "Includes")
        {
            inIncludes = true;
            continue;
        }
        if (s == "ImportedModules")
            inIncludes = false;
        std::string path;
        for (size_t i = 0; i < s.size(); ++i)
            path += s[i] == '\\' && i + 1 < s.size() && s[i + 1] == '\\' ? (++i, '\\') : s[i];
        path = Lower(path);
        if (path.rfind(lroot, 0) != 0)
            continue;
        if (!inIncludes && source.empty() && path.size() > 4 && path.substr(path.size() - 4) == ".cpp")
            source = path, out.insert(path);
        else if (inIncludes)
            out.insert(path);
    }
    return !source.empty();
}

void WatchDir(const std::string& d, bool below = false)
{
    if (!g_watchDirs.insert(Lower(d)).second)
        return;
    HANDLE h = FindFirstChangeNotificationA(d.c_str(), below ? TRUE : FALSE, FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME | (below ? FILE_NOTIFY_CHANGE_DIR_NAME : 0));
    if (h != INVALID_HANDLE_VALUE)
        g_watch.push_back(h);
}

// The HUD's data the server's pictures read at each draw, no build (the live editor, WP2 step 3): the shipped looks and the
// drafts over them (tools\bench\drafts\<name>\). A save there draws again: the window's next picture is the save's
constexpr const char* kDataDirs[] = {"modules\\hud\\data\\looks", "tools\\bench\\drafts"};
bool IsData(const std::string& lowerFull)
{
    for (const char* d : kDataDirs)
    {
        const std::string p = Lower(g_root + d) + "\\";
        if (lowerFull.compare(0, p.size(), p) == 0)
            return true;
    }
    return false;
}
int g_data = 0; // the data saves drawn again since the start (/api/hot "data": the window redraws when it moves)
// the data folders' .tsv files (a draft's folder one level down) into g_seen; `first`: only listed. Else a new one is a change
// (its write in `newest`), one that is gone leaves the list (a change too, now)
void ScanData(long long& newest, bool first)
{
    std::set<std::string> now;
    for (const char* d : kDataDirs)
    {
        const std::string dir = Lower(g_root + d) + "\\";
        std::vector<std::string> folders = {dir};
        WIN32_FIND_DATAA fd;
        if (HANDLE h = FindFirstFileA((dir + "*").c_str(), &fd); h != INVALID_HANDLE_VALUE)
        {
            do
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.')
                    folders.push_back(dir + Lower(fd.cFileName) + "\\");
            while (FindNextFileA(h, &fd));
            FindClose(h);
        }
        for (const std::string& f : folders)
            if (HANDLE h = FindFirstFileA((f + "*.tsv").c_str(), &fd); h != INVALID_HANDLE_VALUE)
            {
                do
                    if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                        now.insert(f + Lower(fd.cFileName));
                while (FindNextFileA(h, &fd));
                FindClose(h);
            }
    }
    for (const std::string& f : now)
        if (FILETIME ft; !g_seen.count(f) && Stat(f, ft))
        {
            g_seen[f] = ft;
            if (!first)
                g_pendingFiles.push_back(f), newest = std::max(newest, Ms1601(ft));
        }
    for (auto it = g_seen.begin(); !first && it != g_seen.end();)
        if (IsData(it->first) && !now.count(it->first))
            g_pendingFiles.push_back(it->first), newest = std::max(newest, NowMs1601()), it = g_seen.erase(it);
        else
            ++it;
}
void Watch(const std::string& lowerPath, bool dirs)
{
    FILETIME ft;
    if (!g_seen.count(lowerPath) && Stat(lowerPath, ft))
        g_seen[lowerPath] = ft;
    if (dirs)
        WatchDir(lowerPath.substr(0, lowerPath.find_last_of('\\')));
}

// The glob folders against the sources: a .cpp there the library does not have joins it (no object yet: compiled at the
// next build), one the library has that is gone leaves it (the library linked again without it). True when either happened.
bool ScanGlobs(long long& newest)
{
    bool changed = false;
    for (const std::string& dir : g_globs)
    {
        std::vector<std::string> names;
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA((g_root + dir + "\\*.cpp").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE)
        {
            do
            {
                const std::string n = fd.cFileName;
                // (the extension exactly: the pattern also meets a short name's, e.g. a backup "x.cpp~")
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && n.size() > 4 && Lower(n.substr(n.size() - 4)) == ".cpp")
                    names.push_back(n);
            } while (FindNextFileA(h, &fd));
            FindClose(h);
        }
        for (const std::string& n : names)
        {
            const std::string s = dir + "\\" + n;
            if (Has(g_srcs, s))
                continue;
            g_srcs.push_back(s), g_obj[s] = "", changed = true;
            g_removed.erase(std::remove_if(g_removed.begin(), g_removed.end(), [&](const std::string& r) { return Lower(r) == Lower(s); }), g_removed.end());
            FILETIME ft;
            if (Stat(g_root + s, ft))
                newest = std::max(newest, Ms1601(ft)), Watch(Lower(g_root + s), false);
        }
        for (size_t i = 0; i < g_srcs.size();)
        {
            const std::string s = g_srcs[i];
            const std::string l = Lower(s), ld = Lower(dir) + "\\";
            if (l.rfind(ld, 0) == 0 && l.find('\\', ld.size()) == std::string::npos && !Has(names, FileName(s)))
            {
                g_srcs.erase(g_srcs.begin() + static_cast<long>(i));
                g_obj.erase(s), g_coreDeps.erase(s), g_seen.erase(Lower(g_root + s));
                g_removed.push_back(s), g_relink = true, changed = true;
                newest = std::max(newest, NowMs1601());
                continue;
            }
            ++i;
        }
    }
    return changed;
}

std::string Tail(const std::string& path, int lines)
{
    std::string t;
    if (!ReadAll(path, t))
        return "";
    // the compiler's error lines first (they say what to fix), then the end
    std::string errors;
    size_t at = 0;
    int n = 0;
    while (at < t.size() && n < 12)
    {
        size_t nl = t.find('\n', at);
        if (nl == std::string::npos)
            nl = t.size();
        const std::string line = t.substr(at, nl - at);
        if (line.find(" error ") != std::string::npos || line.find("fatal error") != std::string::npos || line.find(": error") != std::string::npos)
            errors += line + "\n", ++n;
        at = nl + 1;
    }
    size_t from = t.size();
    for (int i = 0; i <= lines && from > 0; ++i)
        from = t.rfind('\n', from - 1) == std::string::npos ? 0 : t.rfind('\n', from - 1);
    return errors.empty() ? t.substr(from) : errors;
}

// The builds a save starts run above normal priority, every process of them (a job: cmd.exe's cl and link too - a child gets
// NORMAL whatever its parent's class otherwise). A unit build beside the bench (`buildlock.ps1 test`: one cl per core) took the
// CPU from a reload's compile and stretched a 1.7 s build to 7-21 s (audit 339_ FINISH, job 2: `tests\game\bench_hot.ps1` rounds
// sampled beside it); the maintainer is waiting on this one.
HANDLE BuildJob()
{
    static HANDLE job = nullptr;
    if (job)
        return job;
    job = CreateJobObjectA(nullptr, nullptr);
    if (!job)
        return nullptr;
    JOBOBJECT_BASIC_LIMIT_INFORMATION li = {};
    li.LimitFlags = JOB_OBJECT_LIMIT_PRIORITY_CLASS;
    li.PriorityClass = ABOVE_NORMAL_PRIORITY_CLASS;
    if (!SetInformationJobObject(job, JobObjectBasicLimitInformation, &li, sizeof li))
        CloseHandle(job), job = nullptr;
    return job;
}

bool Run(const std::string& cmd, const std::string& log, bool compilerEnv)
{
    SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, TRUE};
    HANDLE out = CreateFileA(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out == INVALID_HANDLE_VALUE)
        return g_message = "cannot write " + log, false;
    STARTUPINFOA si = {};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = si.hStdError = out;
    si.hStdInput = nullptr;
    PROCESS_INFORMATION pi = {};
    std::string line = cmd;
    const BOOL ok = CreateProcessA(nullptr, &line[0], nullptr, nullptr, TRUE,
                                   CREATE_NO_WINDOW | CREATE_SUSPENDED | (compilerEnv ? CREATE_UNICODE_ENVIRONMENT : 0),
                                   compilerEnv ? const_cast<wchar_t*>(g_env.c_str()) : nullptr, g_root.c_str(), &si, &pi);
    CloseHandle(out);
    if (!ok)
        return g_message = "cannot start: " + cmd.substr(0, 80) + " (error " + std::to_string(GetLastError()) + ")", false;
    // (in the job before it runs, so what it starts is in it too; no job: the build runs at its normal priority)
    if (HANDLE job = BuildJob())
        AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    g_proc = pi.hProcess;
    return true;
}

std::string ProgramDir()
{
    char p[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, p, MAX_PATH);
    std::string s = p;
    return s.substr(0, s.find_last_of("\\/") + 1);
}

// One build of the library at a time per build folder, across processes (a server's promotion, `flbench hot`, a command's
// refresh before its first draw): a named mutex (Windows: the owner may take it again)
class Lock
{
    HANDLE m_ = nullptr;
    bool held_ = false;

public:
    Lock()
    {
        unsigned long long h = 1469598103934665603ull;
        for (unsigned char c : Lower(g_bench))
            h = (h ^ c) * 1099511628211ull;
        char name[64];
        snprintf(name, sizeof name, "Local\\flbench_hot_%016llx", h);
        m_ = CreateMutexA(nullptr, FALSE, name);
        if (m_)
        {
            const DWORD w = WaitForSingleObject(m_, 300000);
            held_ = w == WAIT_OBJECT_0 || w == WAIT_ABANDONED;
        }
    }
    ~Lock()
    {
        if (held_)
            ReleaseMutex(m_);
        if (m_)
            CloseHandle(m_);
    }
    bool Held() const { return held_; }
};

// a whole-bench build that failed: the program and library moved aside go back where the next start finds them (when the
// build left none of its own there)
void PutBack()
{
    if (g_aside.empty())
        return;
    for (const char* f : {"flbench.exe", "flbench_hud2.dll"})
        if (GetFileAttributesA((g_bench + f).c_str()) == INVALID_FILE_ATTRIBUTES)
            CopyFileA((g_aside + "\\" + f).c_str(), (g_bench + f).c_str(), TRUE); // (a copy: the running image stays where it is)
    g_aside.clear();
}

void StartFull()
{
    g_kind = Kind::Full, g_state = "building all", g_message.clear(), g_logTail.clear();
    g_buildStart = Clock::now();
    // the running program and its library stay open while build.cmd writes new ones: moved aside first (Windows lets a
    // running image be renamed; the loader keeps it by its name in memory), so the link can write flbench.exe again
    if (Lower(ProgramDir()) == Lower(g_bench))
    {
        const std::string aside = g_aside = g_bench + "hot\\running_" + std::to_string(GetCurrentProcessId()) + "_" + std::to_string(++g_count);
        CreateDirectoryA((g_bench + "hot").c_str(), nullptr);
        CreateDirectoryA(aside.c_str(), nullptr);
        for (const char* f : {"flbench.exe", "flbench_hud2.dll"})
            if (!MoveFileExA((g_bench + f).c_str(), (aside + "\\" + f).c_str(), MOVEFILE_REPLACE_EXISTING))
            {
                g_state = "failed", g_message = std::string("cannot move the running ") + f + " aside (error " + std::to_string(GetLastError()) + ")";
                g_kind = Kind::None;
                return;
            }
    }
    g_log = g_bench + "hot\\full_" + std::to_string(GetCurrentProcessId()) + ".log";
    // (PowerShell 7: buildlock.ps1 needs it; Windows PowerShell 5 only when there is none)
    const std::string args = " -NoProfile -ExecutionPolicy Bypass -File \"" + g_root + "tools\\build\\buildlock.ps1\" bench";
    if (!Run("pwsh.exe" + args, g_log, false) && !Run("powershell.exe" + args, g_log, false))
        g_state = "failed", g_kind = Kind::None, PutBack();
}

// Compiles `srcs` again (with every source that has no object yet) into build\bench\hot\<pid>_<n>\, their headers listed in
// its deps\, and links the library there from them and every other source's object in use. No source to compile (one left
// the library): the link alone.
void StartHot(std::vector<std::string> srcs)
{
    g_kind = Kind::None, g_message.clear(), g_logTail.clear();
    for (const std::string& s : g_srcs)
        if (g_obj[s].empty() && !Has(srcs, s))
            srcs.push_back(s);
    // two sources of one name would write one object: refused (the full build's folder holds one object per name too)
    std::map<std::string, std::string> stems;
    for (const std::string& s : g_srcs)
        if (!stems.emplace(Lower(Stem(s)), s).second)
        {
            g_state = "failed", g_message = "two sources of the library have one name: " + stems[Lower(Stem(s))] + " and " + s + " (rename one)";
            return;
        }
    g_kind = Kind::Hot, g_state = "building", g_building = srcs;
    g_buildStart = Clock::now();
    // (paths relative to the root, which the compiler runs in: none of them has a space, so none needs quotes)
    g_dir = "build\\bench\\hot\\" + std::to_string(GetCurrentProcessId()) + "_" + std::to_string(++g_count) + "\\";
    CreateDirectoryA((g_bench + "hot").c_str(), nullptr);
    CreateDirectoryA((g_root + g_dir).c_str(), nullptr);
    CreateDirectoryA((g_root + g_dir + "deps").c_str(), nullptr);
    std::string objs;
    for (const std::string& s : g_srcs)
        objs += " " + (Has(srcs, s) ? g_dir + Stem(s) + ".obj" : g_obj[s]);
    // A reload carries no debug information (no /Zi: no PDB server, which every other build's cl shares and the link waited
    // on beside a unit build, audit 339_ FINISH, job 2; the link /DEBUG:NONE): writing the library's PDB was 0.6 of a 1.7 s
    // reticle_view.cpp reload's 2.3 s (U-G, 29 Nov 2026: link /DEBUG 680 ms, /DEBUG:NONE 80 ms). /OPT:NOREF /OPT:NOICF are
    // /DEBUG's own defaults, so the library is linked as the full build's is but for its symbols; a fault in a reloaded
    // library is named by address only (the full build's library has its PDB).
    // (the full build's objects carry theirs in the object, /Z7, since benchinc 9 Dec 2026: stripped the same way)
    std::string flags = g_cflags;
    for (const char* dbg : {" /Zi", " /Z7"})
        for (size_t at = flags.find(dbg); at != std::string::npos; at = flags.find(dbg, at))
            flags.erase(at, 4);
    std::string cmd = "cmd.exe /d /c \"";
    if (!srcs.empty())
    {
        cmd += "cl " + flags + " /c /Fo:" + g_dir + " /sourceDependencies " + g_dir + "deps";
        for (const std::string& s : srcs)
            cmd += " " + s;
        cmd += " && ";
    }
    cmd += "link /nologo /DLL /DEBUG:NONE /OPT:NOREF /OPT:NOICF /INCREMENTAL:NO /OUT:" + g_dir + "flbench_hud2.dll" + objs +
           " build\\bench\\flbench.lib " + g_libs + "\"";
    g_log = g_root + g_dir + "build.log";
    if (!Run(cmd, g_log, true))
        g_state = "failed", g_kind = Kind::None;
}

// A hot build that compiled: each compiled source's headers as the compiler listed them now (a header it newly includes is
// watched from now on, a new folder too)
void TakeDeps()
{
    for (const std::string& s : g_building)
    {
        std::string source;
        std::set<std::string> deps;
        if (!ReadDeps(g_root + g_dir + "deps\\" + FileName(s) + ".json", source, deps))
            continue;
        g_coreDeps[s] = deps;
        for (const std::string& f : deps)
            Watch(f, g_armed);
    }
}

// The reload that loaded, made the bench's own: its objects and their header lists into build\bench\core\ (the next
// reload links them, the next server reads them), the library at build\bench\flbench_hud2.dll (the one there moved aside
// first: a program running may have it loaded), the recipe with the sources it has now. So a command started after it
// (`flbench core` of a unit, the next server) draws with what was saved, never with the last whole build's.
bool Promote(std::string& why)
{
    Lock lock;
    if (!lock.Held())
        return why = "another build of this bench's library held its lock for 5 minutes", false;
    for (const std::string& s : g_building)
    {
        if (!CopyFileA((g_root + g_dir + Stem(s) + ".obj").c_str(), (g_root + CoreObj(s)).c_str(), FALSE))
            return why = "cannot copy " + Stem(s) + ".obj into build\\bench\\core\\obj (error " + std::to_string(GetLastError()) + ")", false;
        CopyFileA((g_root + g_dir + "deps\\" + FileName(s) + ".json").c_str(), (g_bench + "core\\deps\\" + FileName(s) + ".json").c_str(), FALSE);
        g_obj[s] = CoreObj(s);
    }
    for (const std::string& s : g_removed)
        if (!Has(g_srcs, s))
            DeleteFileA((g_root + CoreObj(s)).c_str()), DeleteFileA((g_bench + "core\\deps\\" + FileName(s) + ".json").c_str());
    g_removed.clear();
    const std::string old = g_bench + "hot\\old\\";
    CreateDirectoryA((g_bench + "hot").c_str(), nullptr);
    CreateDirectoryA(old.c_str(), nullptr);
    const std::string tag = std::to_string(GetCurrentProcessId()) + "_" + std::to_string(NowMs1601());
    for (const char* f : {"flbench_hud2.dll", "flbench_hud2.pdb"})
        if (GetFileAttributesA((g_bench + f).c_str()) != INVALID_FILE_ATTRIBUTES &&
            !MoveFileExA((g_bench + f).c_str(), (old + tag + "_" + f).c_str(), MOVEFILE_REPLACE_EXISTING))
            return why = std::string("cannot move build\\bench\\") + f + " aside (error " + std::to_string(GetLastError()) + ")", false;
    if (!CopyFileA((g_root + g_dir + "flbench_hud2.dll").c_str(), (g_bench + "flbench_hud2.dll").c_str(), FALSE))
        return why = "cannot copy the library to build\\bench (error " + std::to_string(GetLastError()) + ")", false;
    std::string recipe = "cflags " + g_cflags + "\r\nlibs " + g_libs + "\r\n";
    for (const std::string& g : g_globs)
        recipe += "glob " + g + "\r\n";
    for (const std::string& s : g_srcs)
        recipe += "src " + s + "\r\n";
    const std::string tmp = g_bench + "core\\recipe.txt.new";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f)
        return why = "cannot write " + tmp, false;
    const bool wrote = fwrite(recipe.data(), 1, recipe.size(), f) == recipe.size();
    fclose(f);
    if (!wrote || !MoveFileExA(tmp.c_str(), (g_bench + "core\\recipe.txt").c_str(), MOVEFILE_REPLACE_EXISTING))
        return why = "cannot write build\\bench\\core\\recipe.txt", false;
    g_relink = false;
    return true;
}

// the files changed since last seen (and the newest one's time)
std::vector<std::string> Changed(long long& newest)
{
    std::vector<std::string> out;
    for (auto& f : g_seen)
    {
        FILETIME ft;
        if (!Stat(f.first, ft))
            continue; // (an editor's save in two steps: seen again on its next write)
        if (CompareFileTime(&ft, &f.second) != 0)
        {
            f.second = ft;
            out.push_back(f.first);
            newest = std::max(newest, Ms1601(ft));
        }
    }
    return out;
}

// The library's sources whose object is older than a file it is built from (or that have none), and of those files the
// ones the program is built from too and that are newer than the program (`shared`: only the whole bench can take them).
std::vector<std::string> Stale(std::vector<std::string>& shared, long long& newest)
{
    std::vector<std::string> out;
    FILETIME prog = {};
    const bool haveProg = Stat(g_bench + "flbench.exe", prog);
    for (const std::string& s : g_srcs)
    {
        FILETIME obj = {};
        const bool noObj = g_obj[s].empty() || !Stat(g_root + g_obj[s], obj);
        const auto deps = g_coreDeps.find(s);
        bool stale = noObj || deps == g_coreDeps.end();
        if (deps != g_coreDeps.end())
            for (const std::string& f : deps->second)
            {
                FILETIME ft;
                if (!Stat(f, ft)) // (a header gone: the compiler says so)
                {
                    stale = true;
                    continue;
                }
                if (!noObj && CompareFileTime(&ft, &obj) <= 0)
                    continue;
                stale = true, newest = std::max(newest, Ms1601(ft));
                bool inProg = false;
                for (const auto& p : g_progDeps)
                    inProg = inProg || p.second.count(f);
                if (inProg && (!haveProg || CompareFileTime(&ft, &prog) > 0) && !Has(shared, Rel(f)))
                    shared.push_back(Rel(f));
            }
        else
        {
            FILETIME ft;
            if (Stat(g_root + s, ft))
                newest = std::max(newest, Ms1601(ft));
        }
        if (stale)
            out.push_back(s);
    }
    return out;
}

void Begin()
{
    g_pending = false;
    g_changed = g_pendingFiles;
    g_pendingFiles.clear();
    bool full = g_pendingFull;
    g_pendingFull = false;
    std::vector<std::string> srcs;
    for (const std::string& f : g_changed)
    {
        for (const auto& p : g_progDeps)
            if (p.second.count(f))
                full = true;
        for (const auto& c : g_coreDeps)
            if (c.second.count(f) && !Has(srcs, c.first))
                srcs.push_back(c.first);
    }
    bool fresh = false; // (a source with no object yet: a new one)
    for (const std::string& s : g_srcs)
        fresh = fresh || g_obj[s].empty();
    bool data = false; // (a look or a draft saved: the next picture reads it, the window draws again)
    for (const std::string& f : g_changed)
        data = data || IsData(f);
    if (data)
        ++g_data;
    if (full)
        StartFull();
    else if (!srcs.empty() || fresh || g_relink)
        StartHot(srcs);
    else if (data)
    {
        g_state = "ready", g_message = "a look saved: drawn again, nothing to build";
        g_buildMs = g_loadMs = 0, g_readyMs = g_saveMs ? NowMs1601() - g_saveMs : 0;
        g_pictureMs = 0, g_waitPicture = g_saveMs != 0;
    }
    else if (!g_changed.empty())
        g_state = "idle", g_message = "saved, read by neither side: nothing to build";
    else
        StartHot(g_srcs); // (asked for: every source again)
}

bool g_refreshed = false;
int g_refreshCode = 0;
std::string g_refreshSaid;
} // namespace

// build\bench\hot\'s folders of servers that ended (<pid>_<n>, running_<pid>_<n>: a library and its PDB each, about 13 MB),
// and the libraries a promotion moved aside that no program holds any more (hot\old\)
void Sweep()
{
    const std::string hot = g_bench + "hot\\";
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((hot + "*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do
    {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.')
            continue;
        const std::string name = fd.cFileName;
        const bool old = Lower(name) == "old";
        const DWORD pid = old ? 0 : strtoul(name.c_str() + (name.rfind("running_", 0) == 0 ? 8 : 0), nullptr, 10);
        if (!old && (!pid || pid == GetCurrentProcessId()))
            continue;
        if (HANDLE p = old ? nullptr : OpenProcess(SYNCHRONIZE, FALSE, pid))
        {
            const bool alive = WaitForSingleObject(p, 0) == WAIT_TIMEOUT;
            CloseHandle(p);
            if (alive)
                continue;
        }
        WIN32_FIND_DATAA f;
        HANDLE g = FindFirstFileA((hot + name + "\\*").c_str(), &f);
        if (g != INVALID_HANDLE_VALUE)
        {
            do
                if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                    DeleteFileA((hot + name + "\\" + f.cFileName).c_str()); // (one a program still has loaded stays: tried again next time)
                else if (f.cFileName[0] != '.') // (a reload's deps\)
                {
                    const std::string sub = hot + name + "\\" + f.cFileName + "\\";
                    WIN32_FIND_DATAA e;
                    HANDLE k = FindFirstFileA((sub + "*").c_str(), &e);
                    if (k != INVALID_HANDLE_VALUE)
                    {
                        do
                            if (!(e.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                                DeleteFileA((sub + e.cFileName).c_str());
                        while (FindNextFileA(k, &e));
                        FindClose(k);
                    }
                    RemoveDirectoryA(sub.c_str());
                }
            while (FindNextFileA(g, &f));
            FindClose(g);
        }
        if (!old)
            RemoveDirectoryA((hot + name).c_str());
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

namespace
{
// The recipe, the compiler's environment and both sides' header lists read (again: what a promotion wrote), the glob
// folders scanned; `watch`: the files and their folders watched for saves.
bool Load(const std::string& root, bool watch, std::string& why)
{
    for (HANDLE h : g_watch)
        FindCloseChangeNotification(h);
    g_watch.clear(), g_watchDirs.clear(), g_seen.clear();
    g_cflags.clear(), g_libs.clear(), g_globs.clear(), g_srcs.clear(), g_obj.clear(), g_env.clear(), g_coreDeps.clear(), g_progDeps.clear();
    g_removed.clear(), g_relink = false, g_armed = false;
    g_root = root;
    std::replace(g_root.begin(), g_root.end(), '/', '\\'); // (one form: the header lists hold '\' paths; a '/' root named every source stale)
    if (!g_root.empty() && g_root.back() != '\\')
        g_root += '\\';
    g_bench = g_root + "build\\bench\\";
    std::string recipe, env;
    if (!ReadAll(g_bench + "core\\recipe.txt", recipe) || !ReadAll(g_bench + "core\\env.txt", env))
        return why = g_why = "no build\\bench\\core\\recipe.txt (a bench built before B6: build it again)", false;
    size_t at = 0;
    while (at < recipe.size())
    {
        size_t nl = recipe.find('\n', at);
        if (nl == std::string::npos)
            nl = recipe.size();
        std::string line = recipe.substr(at, nl - at);
        at = nl + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
            line.pop_back();
        if (line.rfind("cflags ", 0) == 0)
            g_cflags = line.substr(7);
        else if (line.rfind("libs ", 0) == 0)
            g_libs = line.substr(5);
        else if (line.rfind("glob ", 0) == 0)
            g_globs.push_back(line.substr(5));
        else if (line.rfind("src ", 0) == 0 && !Has(g_srcs, line.substr(4)))
            g_srcs.push_back(line.substr(4));
    }
    if (g_cflags.empty() || g_srcs.empty())
        return why = g_why = "build\\bench\\core\\recipe.txt has no cflags or no sources", false;
    // the environment block: env.txt's KEY=VALUE lines (the console's code page, as build.cmd wrote them: the names cl and link
    // need and no other)
    for (at = 0; at < env.size();)
    {
        size_t nl = env.find('\n', at);
        if (nl == std::string::npos)
            nl = env.size();
        std::string line = env.substr(at, nl - at);
        at = nl + 1;
        while (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.find('=') == std::string::npos || line[0] == '=')
            continue;
        const int n = MultiByteToWideChar(CP_OEMCP, 0, line.c_str(), static_cast<int>(line.size()), nullptr, 0);
        std::wstring w(static_cast<size_t>(n), L'\0');
        MultiByteToWideChar(CP_OEMCP, 0, line.c_str(), static_cast<int>(line.size()), &w[0], n);
        g_env += w;
        g_env += L'\0';
    }
    g_env += L'\0';
    // what each side is built from
    for (int side = 0; side < 2; ++side)
    {
        const std::string dir = g_bench + (side ? "obj\\deps\\" : "core\\deps\\");
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA((dir + "*.json").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE)
            return why = g_why = "no dependency lists in " + dir, false;
        do
        {
            std::string source;
            std::set<std::string> deps;
            if (!ReadDeps(dir + fd.cFileName, source, deps))
                continue;
            if (side)
                g_progDeps[Rel(source)] = deps;
            else
                for (const std::string& s : g_srcs)
                    if (Lower(g_root + s) == source)
                        g_coreDeps[s] = deps;
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    // a source of the recipe that is gone (a glob folder's file deleted since): out of the library at the next link; one with
    // no header list or no object (a list that did not read): compiled at the next build
    for (size_t i = 0; i < g_srcs.size();)
    {
        const std::string s = g_srcs[i];
        if (GetFileAttributesA((g_root + s).c_str()) == INVALID_FILE_ATTRIBUTES)
        {
            g_srcs.erase(g_srcs.begin() + static_cast<long>(i)), g_coreDeps.erase(s);
            g_removed.push_back(s), g_relink = true;
            continue;
        }
        g_obj[s] = g_coreDeps.count(s) && GetFileAttributesA((g_root + CoreObj(s)).c_str()) != INVALID_FILE_ATTRIBUTES ? CoreObj(s) : "";
        ++i;
    }
    // the library itself gone or older than an object it is linked from (a promotion stopped between its objects and its
    // library): linked again, never drawn stale behind fresh objects
    FILETIME dll = {};
    const bool haveDll = Stat(g_bench + "flbench_hud2.dll", dll);
    for (const std::string& s : g_srcs)
    {
        FILETIME obj;
        if (!g_obj[s].empty() && Stat(g_root + g_obj[s], obj) && (!haveDll || CompareFileTime(&obj, &dll) > 0))
            g_relink = true;
    }
    long long newest = 0;
    ScanGlobs(newest);
    for (int side = 0; side < 2; ++side)
        for (const auto& e : side ? g_progDeps : g_coreDeps)
            for (const std::string& f : e.second)
                Watch(f, watch);
    if (watch)
    {
        for (const std::string& g : g_globs)
            WatchDir(Lower(g_root + g));
        CreateDirectoryA((g_root + kDataDirs[1]).c_str(), nullptr); // (the drafts' folder, made when none: watched from the start)
        for (const char* d : kDataDirs) // (the looks and the drafts: data, read at each picture; WP2 step 3)
            WatchDir(Lower(g_root + d), true);
        ScanData(newest, true);
    }
    return true;
}

// a build started by StartHot, waited for (a command's refresh, `flbench hot`): its exit code
DWORD Wait()
{
    if (!g_proc)
        return 1;
    WaitForSingleObject(g_proc, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(g_proc, &code);
    CloseHandle(g_proc);
    g_proc = nullptr;
    g_kind = Kind::None;
    g_buildMs = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - g_buildStart).count();
    return code;
}
} // namespace

bool Arm(const std::string& root, std::string& why)
{
    if (!Load(root, true, why))
        return false;
    Sweep();
    g_armed = true;
    // saved while no server watched (a refresh that failed, or none ran): built at the first step
    // (a source's own path is in its header list: Begin takes it to that source; a shared file to the whole bench)
    std::vector<std::string> shared;
    long long newest = 0;
    const std::vector<std::string> stale = Stale(shared, newest);
    if (!stale.empty() || g_relink)
    {
        for (const std::string& s : stale)
            g_pendingFiles.push_back(Lower(g_root + s));
        for (const std::string& s : shared)
            g_pendingFiles.push_back(Lower(g_root + s));
        g_pending = true, g_lastChange = Clock::now() - std::chrono::seconds(1), g_saveMs = newest;
    }
    return true;
}

int Refresh(const std::string& root, std::string& said)
{
    if (g_refreshed)
        return said = g_refreshSaid, g_refreshCode;
    g_refreshed = true;
    auto done = [&](int code, const std::string& s) { return g_refreshCode = code, said = g_refreshSaid = s, code; };
    std::string why;
    g_bench = root + (root.empty() || root.back() == '\\' ? "" : "\\") + "build\\bench\\";
    Lock lock; // (the whole check: a second command waits, then finds the library fresh)
    if (!lock.Held())
        return done(5, "another build of this bench's HUD library held its lock for 5 minutes");
    if (!Load(root, false, why))
        return done(0, ""); // (no recipe: a bench built before reloads; nothing to compare)
    std::vector<std::string> shared;
    long long newest = 0;
    std::vector<std::string> stale = Stale(shared, newest);
    if (stale.empty() && !g_relink)
        return done(0, "");
    if (!shared.empty())
    {
        std::string list;
        for (const std::string& s : shared)
            list += (list.empty() ? "" : ", ") + s;
        return done(3, "saved since the bench was built, and the bench program is built from it too: " + list +
                           " - the whole bench must be built again (tools\\build\\buildlock.ps1 bench)");
    }
    Sweep(); // (the build folders of commands and servers that ended)
    StartHot(stale);
    if (g_kind != Kind::Hot)
        return done(5, "the HUD code's build did not start: " + g_message);
    const DWORD code = Wait();
    if (code != 0)
        return done(5, "the HUD code did not build (" + std::to_string(g_building.size()) + " sources):\n" + Tail(g_log, 25));
    TakeDeps();
    const auto t0 = Clock::now();
    if (!benchcore::Use(g_root + g_dir + "flbench_hud2.dll", why))
        return done(why.find("structs differ") != std::string::npos ? 3 : 5, why);
    g_loadMs = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t0).count();
    if (!Promote(why))
        return done(5, "built and loaded, but not made the bench's library: " + why);
    g_readyMs = newest ? NowMs1601() - newest : 0;
    return done(1, std::to_string(g_building.size()) + " source(s) built and linked in " + std::to_string(g_buildMs) + " ms, loaded and checked in " +
                       std::to_string(g_loadMs) + " ms (save to ready " + std::to_string(g_readyMs) + " ms): build\\bench\\flbench_hud2.dll is the new library");
}

int Main(int argc, char** argv)
{
    bool check = false;
    for (int i = 2; i < argc; ++i)
        if (std::string(argv[i]) == "--check")
            check = true;
        else
            return fprintf(stderr, "usage: flbench hot [--check]\n"), 1;
    std::string root = ProgramDir(); // build\bench\ -> the FLvibed folder
    root = root.substr(0, root.size() - 1);
    root = root.substr(0, root.find_last_of("\\/"));
    root = root.substr(0, root.find_last_of("\\/") + 1);
    if (check)
    {
        std::string why;
        g_bench = root + "build\\bench\\";
        if (!Load(root, false, why))
            return fprintf(stderr, "flbench hot: %s\n", why.c_str()), 5;
        std::vector<std::string> shared;
        long long newest = 0;
        const std::vector<std::string> stale = Stale(shared, newest);
        for (const std::string& s : stale)
            printf("stale %s\n", s.c_str());
        for (const std::string& s : g_removed)
            printf("removed %s\n", s.c_str());
        for (const std::string& s : shared)
            printf("shared %s (the program is built from it too: the whole bench)\n", s.c_str());
        printf("flbench hot: %zu source(s) of %zu to build again%s\n", stale.size(), g_srcs.size(), g_relink ? ", the library to link again" : "");
        return stale.empty() && !g_relink ? 0 : shared.empty() ? 1 : 3;
    }
    std::string said;
    const int code = Refresh(root, said);
    if (code == 0)
        printf("flbench hot: HUD 2's library is up to date with its sources\n");
    else if (code == 1)
        printf("flbench hot: %s\n", said.c_str());
    else
        fprintf(stderr, "flbench hot: %s\n", said.c_str());
    return code <= 1 ? 0 : code;
}

bool Armed() { return g_armed; }
bool WantsRestart() { return g_restart; }
void Request(bool full)
{
    g_pending = true, g_pendingFull = g_pendingFull || full;
    g_lastChange = Clock::now() - std::chrono::seconds(1);
    if (!g_armed)
        g_message = g_why;
}

void PictureDone()
{
    if (!g_waitPicture)
        return;
    g_waitPicture = false;
    g_pictureMs = NowMs1601() - g_saveMs;
}

bool Poll()
{
    if (!g_armed)
        return false;
    bool notified = false;
    for (HANDLE h : g_watch)
        if (WaitForSingleObject(h, 0) == WAIT_OBJECT_0)
            notified = true, FindNextChangeNotification(h);
    if (notified)
    {
        long long newest = 0;
        for (const std::string& f : Changed(newest))
            if (std::find(g_pendingFiles.begin(), g_pendingFiles.end(), f) == g_pendingFiles.end())
                g_pendingFiles.push_back(f);
        ScanGlobs(newest); // (a new element file joins, a deleted one leaves)
        ScanData(newest, false); // (a new draft file, or one gone)
        if (newest)
            g_pending = true, g_lastChange = Clock::now(), g_saveMs = newest;
    }
    if (g_proc)
    {
        if (WaitForSingleObject(g_proc, 0) != WAIT_OBJECT_0)
            return false;
        DWORD code = 1;
        GetExitCodeProcess(g_proc, &code);
        CloseHandle(g_proc);
        g_proc = nullptr;
        const Kind kind = g_kind;
        g_kind = Kind::None;
        g_buildMs = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - g_buildStart).count();
        if (kind == Kind::Full && GetFileAttributesA((g_bench + "flbench.exe").c_str()) == INVALID_FILE_ATTRIBUTES)
            code = code ? code : 1; // (no program written: not a build, whatever the script said)
        if (code != 0)
        {
            if (kind == Kind::Full)
                PutBack();
            g_state = "failed", g_logTail = Tail(g_log, 25);
            g_message = kind == Kind::Full ? "the bench did not build: the window keeps the program it has" : "the HUD code did not build: the picture is the last good build's";
            return false;
        }
        if (kind == Kind::Full)
        {
            g_state = "restarting", g_message = "built: the bench starts again on the new program", g_restart = true;
            return false;
        }
        TakeDeps();
        const auto t0 = Clock::now();
        std::string why;
        if (!benchcore::Use(g_root + g_dir + "flbench_hud2.dll", why))
        {
            // a library on other structs: the program must be built again too
            g_message = why;
            if (why.find("structs differ") != std::string::npos)
            {
                g_pendingFiles = g_changed, g_pending = true, g_pendingFull = true;
                g_lastChange = Clock::now() - std::chrono::seconds(1);
            }
            else
                g_state = "failed";
            return false;
        }
        g_loadMs = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t0).count();
        for (const std::string& s : g_building)
            g_obj[s] = g_dir + Stem(s) + ".obj";
        g_readyMs = g_saveMs ? NowMs1601() - g_saveMs : 0;
        g_pictureMs = 0, g_waitPicture = g_saveMs != 0;
        g_state = "ready", g_message = "reloaded";
        // (made the bench's library for the commands started after it; the reload stands whatever this says)
        if (!Promote(why))
            g_message = "reloaded; not made build\\bench's library: " + why;
        return true;
    }
    // a save settles (an editor may write a file in several steps) before its build starts
    if (g_pending && Clock::now() - g_lastChange > std::chrono::milliseconds(120))
        Begin();
    return false;
}

std::string StatusJson()
{
    benchcore::Current(); // (the core in use named, loaded at the first ask if nothing drew yet)
    auto q = [](const std::string& s)
    {
        std::string o = "\"";
        for (unsigned char c : s)
            if (c == '"' || c == '\\')
                o += '\\', o += static_cast<char>(c);
            else if (c == '\n')
                o += "\\n";
            else if (c >= 0x20)
                o += static_cast<char>(c);
        return o + "\"";
    };
    std::string changed = "[";
    for (size_t i = 0; i < g_changed.size(); ++i)
        changed += (i ? ", " : "") + q(Rel(g_changed[i]));
    changed += "]";
    return "{\"armed\": " + std::string(g_armed ? "true" : "false") + ", \"why\": " + q(g_armed ? "" : g_why) + ", \"pid\": " +
           std::to_string(GetCurrentProcessId()) + ", \"gen\": " + std::to_string(benchcore::Generation()) + ", \"data\": " + std::to_string(g_data) + ", \"state\": " + q(g_state) +
           ", \"core\": " + q(benchcore::CurrentPath()) + ", \"changed\": " + changed + ", \"message\": " + q(g_message) + ", \"log\": " + q(g_logTail) +
           ", \"build_ms\": " + std::to_string(g_buildMs) + ", \"load_ms\": " + std::to_string(g_loadMs) + ", \"save_to_ready_ms\": " +
           std::to_string(g_readyMs) + ", \"save_to_picture_ms\": " + std::to_string(g_pictureMs) + ", \"pending\": " + (g_pending || g_proc ? "true" : "false") + "}";
}
} // namespace benchhot
