// FLvibed - the early stage (early.h): which library lines DACOM reads, which file an open gets, and the whole start at the list's end.
#include "all.h"

#include "chosen.h"
#include "game/choices/table.h"
#include "early.h"
#include "fldll.h"
#include "wholefile.h"

namespace early
{
// The log opens with the start: lines said before wait here.
static std::vector<std::string>* g_waiting = new std::vector<std::string>();
static SRWLOCK g_sayLock = SRWLOCK_INIT;

void Say(const std::string& line)
{
    AcquireSRWLockExclusive(&g_sayLock);
    const bool waits = g_waiting != nullptr;
    if (waits)
        g_waiting->push_back(line);
    ReleaseSRWLockExclusive(&g_sayLock);
    if (!waits)
        Log("%s", line.c_str());
}

static bool g_stood = false; // the early stage ran in this start

// A load given up is unloaded, its statics with it: what is left of it is a variable of this process's environment, its value the
// process's id (a program the game starts inherits the variable, not the id).
static constexpr const char* kRefused = "FLVIBED_EARLY_REFUSED";
bool Refused()
{
    char id[16] = {};
    return GetEnvironmentVariableA(kRefused, id, sizeof(id)) && strtoul(id, nullptr, 10) == GetCurrentProcessId();
}

void Report()
{
    chosen::Begin(false); // (the early stage had none)
    chosen::Register();
    const choices::View& v = chosen::View();
    if (v.Any() || !v.refused.empty())
        Say("choices: " + std::to_string(v.files.size()) + " file(s), " + std::to_string(v.lines.size()) + " library line(s), " +
            std::to_string(v.bytes.size()) + " place(s) in libraries" +
            (v.refused.empty() ? "" : "; " + std::to_string(v.refused.size()) + " row(s) refused, the first: " + v.refused[0]));
    if (const std::string picked = chosen::Line(); !picked.empty())
        Say("choices: " + picked);
    if (Refused())
        Say("early stage: REFUSED at FLvibed's first line: DACOM.dll is not the one known, or another mod reads its list; started at the last "
            "line, without the choices that need the first");
    else if (v.Any() && !g_stood)
        Say("choices: FLvibed.dll does not stand first in dacom.ini [Libraries]: the library lines, and the files the plugins read as they load, "
            "are as installed (FLvibed's setup puts the line back)");
    AcquireSRWLockExclusive(&g_sayLock);
    const std::vector<std::string>* lines = g_waiting;
    g_waiting = nullptr;
    ReleaseSRWLockExclusive(&g_sayLock);
    if (lines)
        for (const std::string& l : *lines)
            Log("%s", l.c_str());
    delete lines;
}

// ------------------------------------------------------------------ the file opens
// Each route asks the one function (choices::FileFor). Reads only; a file that cannot be opened in the other's place leaves the
// game its own. Every route is an import of one game library, so a hook another mod has there runs after this one.
static void SayOpen(const char* route, const char* name, const std::string& other)
{
    static std::set<std::string>* said = new std::set<std::string>(); // (each pair once: some files are opened at every room)
    const std::string line = std::string("view: ") + route + " " + name + " -> " + other;
    AcquireSRWLockExclusive(&g_sayLock);
    const bool first = said->insert(line).second;
    ReleaseSRWLockExclusive(&g_sayLock);
    if (first)
        Say(line);
}

// FLvibed's own look at a file as it is installed: the hooks below let this thread through, each thread its own pass.
static thread_local bool g_plain = false;
bool ReadWhole(const std::string& path, std::string& bytes)
{
    const bool before = g_plain;
    g_plain = true;
    std::ifstream in(path, std::ios::binary);
    std::stringstream text;
    const bool ok = in && (text << in.rdbuf());
    g_plain = before;
    if (ok)
        bytes = text.str();
    return ok;
}

typedef HANDLE(WINAPI* CreateFileAFn)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
enum { kCommonDll, kReadFileDll };
static CreateFileAFn g_createFile[2] = {};
template <int N> static HANDLE WINAPI CreateFileAHook(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD how, DWORD flags, HANDLE t)
{
    if (name && how == OPEN_EXISTING && !(access & (GENERIC_WRITE | GENERIC_ALL | DELETE | FILE_WRITE_DATA | FILE_APPEND_DATA)))
    {
        const std::string other = chosen::FileFor(name);
        if (!other.empty())
        {
            const HANDLE h = g_createFile[N](other.c_str(), access, share, sa, how, flags, t);
            if (h != INVALID_HANDLE_VALUE)
                return SayOpen(N == kCommonDll ? "Common" : "ReadFile", name, other), h;
        }
    }
    return g_createFile[N](name, access, share, sa, how, flags, t);
}

// ReShade (HD Edition's d3d9.dll) opens its preset through its import of CreateFileW. It writes the preset it read too (a change
// in its own overlay), so its writes go to the other file as well: the mod's own stays as it was.
// dgVoodoo's library is packed, its imports made by hand, and DxWrapper reads its file inside its own load: only kernel32's own way on
// to kernelbase sees those opens, and everyone else's with them. So that route stands only with a row for one of the two files and
// looks at their names alone.
typedef HANDLE(WINAPI* CreateFileWFn)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
enum { kReShade, kKernel32 };
static CreateFileWFn g_createFileW[2] = {};
static constexpr const char* kWrapperFiles[] = {"dgvoodoo.conf", "dxwrapper.ini"};
template <class C> static bool WrapperFile(const C* name)
{
    size_t n = 0;
    while (name && name[n])
        ++n;
    for (const char* const file : kWrapperFiles)
    {
        const size_t len = strlen(file);
        size_t i = 0;
        while (n >= len && i < len && (name[n - len + i] | 0x20) == (file[i] | 0x20))
            ++i;
        if (i == len)
            return true;
    }
    return false;
}
bool RendererFile(const char* name) { return WrapperFile(name); }
template <int N> static HANDLE WINAPI CreateFileWHook(LPCWSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD how, DWORD flags, HANDLE t)
{
    if constexpr (N == kKernel32)
        if (!WrapperFile(name) || g_plain)
            return g_createFileW[N](name, access, share, sa, how, flags, t);
    char narrow[MAX_PATH] = {};
    BOOL lost = FALSE;
    if (name && WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, name, -1, narrow, MAX_PATH, nullptr, &lost) && !lost)
    {
        const std::string other = chosen::FileFor(narrow);
        wchar_t wide[MAX_PATH] = {};
        if (!other.empty() && MultiByteToWideChar(CP_ACP, 0, other.c_str(), -1, wide, MAX_PATH))
        {
            const HANDLE h = g_createFileW[N](wide, access, share, sa, how, flags, t);
            if (h != INVALID_HANDLE_VALUE)
                return SayOpen(N == kReShade ? "ReShade" : "kernel32", narrow, other), h;
        }
    }
    return g_createFileW[N](name, access, share, sa, how, flags, t);
}
static CreateFileAFn g_kernelFileA = nullptr;
static HANDLE WINAPI KernelFileAHook(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD how, DWORD flags, HANDLE t)
{
    if (WrapperFile(name))
    {
        const std::string other = chosen::FileFor(name);
        const HANDLE h = other.empty() ? INVALID_HANDLE_VALUE : g_kernelFileA(other.c_str(), access, share, sa, how, flags, t);
        if (h != INVALID_HANDLE_VALUE)
            return SayOpen("kernel32", name, other), h;
    }
    return g_kernelFileA(name, access, share, sa, how, flags, t);
}

// Server.dll opens newplayer.fl itself (0x6D5380D, 0x6D53853): its own C runtime's fopen.
typedef void*(__cdecl* FopenFn)(const char*, const char*);
static FopenFn g_fopen = nullptr;
static void* __cdecl FopenHook(const char* name, const char* mode)
{
    if (name && mode && mode[0] == 'r' && !strchr(mode, '+'))
    {
        const std::string other = chosen::FileFor(name);
        if (!other.empty())
            if (void* f = g_fopen(other.c_str(), mode))
                return SayOpen("Server", name, other), f;
    }
    return g_fopen(name, mode);
}

// Freelancer.exe's LoadLibraryA: the resource DLLs of freelancer.ini [Resources] (a name alone is the EXE folder's).
typedef HMODULE(WINAPI* LoadLibraryAFn)(LPCSTR);
static LoadLibraryAFn g_loadLibrary = nullptr;
static HMODULE WINAPI LoadLibraryAHook(LPCSTR name)
{
    if (name && *name)
    {
        const std::string other = chosen::FileFor(strpbrk(name, "\\/:") ? name : (chosen::View().root + "EXE\\" + name).c_str());
        if (!other.empty())
            if (const HMODULE m = g_loadLibrary(other.c_str()))
                return SayOpen("exe", name, other), m;
    }
    const HMODULE m = g_loadLibrary(name);
    Opens(true); // (Server.dll comes with the main menu's login: docs\game\menus.md)
    return m;
}

static void Route(const char* module, const char* dll, const char* function, void* hook, void** orig)
{
    const HMODULE m = GetModuleHandleA(module);
    if (!m || *orig)
        return; // (not loaded yet: asked again at the start; hooked already)
    *orig = hk::ImportSlot(m, dll, function) ? *hk::ImportSlot(m, dll, function) : nullptr;
    if (!*orig || !hk::PatchImport(m, dll, function, hook))
    {
        *orig = nullptr;
        Say(std::string("view: ") + (module ? module : "Freelancer.exe") + "'s " + function + " import NOT hooked: its files as installed");
    }
}

void Opens(bool apply)
{
    if (!apply || chosen::View().files.empty())
        return;
    const auto at = [](auto& f) { return reinterpret_cast<void**>(&f); };
    Route("common.dll", "KERNEL32.dll", "CreateFileA", reinterpret_cast<void*>(&CreateFileAHook<kCommonDll>), at(g_createFile[kCommonDll]));
    Route("ReadFile.dll", "KERNEL32.dll", "CreateFileA", reinterpret_cast<void*>(&CreateFileAHook<kReadFileDll>), at(g_createFile[kReadFileDll]));
    Route("server.dll", "MSVCRT.dll", "fopen", reinterpret_cast<void*>(&FopenHook), at(g_fopen));
    for (const char* const name : {"d3d9.dll", "dxgi.dll"}) // (ReShade stands in for one of them; Windows' own has nothing of the game's to open)
        if (const HMODULE m = GetModuleHandleA(name))
            if (GetProcAddress(m, "ReShadeRegisterAddon"))
                Route(name, "KERNEL32.dll", "CreateFileW", reinterpret_cast<void*>(&CreateFileWHook<kReShade>), at(g_createFileW[kReShade]));
    if (std::any_of(std::begin(kWrapperFiles), std::end(kWrapperFiles), [](const char* f) { return chosen::View().files.count(std::string("exe\\") + f) != 0; }))
    {
        constexpr const char* kFileApi = "api-ms-win-core-file-l1-1-0.dll";
        Route("kernel32.dll", kFileApi, "CreateFileW", reinterpret_cast<void*>(&CreateFileWHook<kKernel32>), at(g_createFileW[kKernel32]));
        Route("kernel32.dll", kFileApi, "CreateFileA", reinterpret_cast<void*>(&KernelFileAHook), at(g_kernelFileA));
    }
    Route(nullptr, "KERNEL32.dll", "LoadLibraryA", reinterpret_cast<void*>(&LoadLibraryAHook), at(g_loadLibrary));
}

// An offset in a module's file, where it stands in memory; 0 outside its sections' file bytes.
static uintptr_t Loaded(HMODULE m, u32 at, size_t size)
{
    const u8* base = reinterpret_cast<const u8*>(m);
    const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++s)
    {
        const u32 n = std::min<u32>(s->SizeOfRawData, s->Misc.VirtualSize);
        if (at >= s->PointerToRawData && at - s->PointerToRawData < n && size <= n - (at - s->PointerToRawData))
            return reinterpret_cast<uintptr_t>(m) + s->VirtualAddress + (at - s->PointerToRawData);
    }
    return 0;
}

static uintptr_t Where(const choices::ByteRule& r)
{
    const HMODULE m = GetModuleHandleA(r.module.c_str());
    return m ? Loaded(m, r.at, r.was.size()) : 0;
}

// The choices that are bytes: a choice's go in together or not at all, so a library of another build, or one another mod patched, is
// left as it is. Asked again after a change: what no longer stands in the view is put back first.
void Bytes()
{
    static std::vector<choices::ByteRule>* const set = new std::vector<choices::ByteRule>();
    const std::vector<choices::ByteRule>& rules = chosen::View().bytes;
    const auto same = [](const choices::ByteRule& a, const choices::ByteRule& b) { return a.module == b.module && a.at == b.at && a.was == b.was && a.now == b.now; };
    for (size_t i = set->size(); i-- > 0;)
    {
        const choices::ByteRule r = (*set)[i];
        if (std::any_of(rules.begin(), rules.end(), [&](const choices::ByteRule& o) { return same(o, r); }))
            continue;
        const uintptr_t p = Where(r);
        const bool ours = p && memcmp(reinterpret_cast<const void*>(p), r.now.data(), r.now.size()) == 0;
        Say("choices: " + r.group + ": " + r.module + (ours && hk::Write(p, r.was.data(), r.was.size()) ? " as installed again" : " NOT put back: changed by another mod since"));
        set->erase(set->begin() + static_cast<ptrdiff_t>(i));
    }
    std::map<std::string, std::string> groups; // "" = every place of it fits
    const auto fresh = [&](const choices::ByteRule& r) { return std::none_of(set->begin(), set->end(), [&](const choices::ByteRule& o) { return same(o, r); }); };
    for (const choices::ByteRule& r : rules)
    {
        std::string& why = groups[r.group];
        const uintptr_t p = Where(r);
        if (why.empty() && fresh(r) && (!p || memcmp(reinterpret_cast<const void*>(p), r.was.data(), r.was.size()) != 0))
        {
            char at[16];
            sprintf_s(at, "0x%X", r.at);
            why = r.module + (p ? std::string(" does not hold the bytes expected at ") + at : " is not loaded");
        }
    }
    for (const auto& [group, why] : groups)
    {
        int n = 0, failed = 0;
        for (const choices::ByteRule& r : rules)
            if (r.group == group && why.empty() && fresh(r))
                hk::Write(Where(r),r.now.data(), r.now.size()) ? (set->push_back(r), ++n) : ++failed;
        if (n || failed || !why.empty())
            Say("choices: " + group + (why.empty() ? ": " + std::to_string(n) + " place(s) set in memory" : " left as installed: " + why) +
                (failed ? ", " + std::to_string(failed) + " FAILED" : ""));
    }
}

// resources.dll is loaded by WinMain before DACOM's list: its place in the game's list of string modules is given to the other one.
// (The window's own icon and dialogs stay the first file's.) At the whole start, the symbols resolved.
void Strings()
{
    const std::string other = chosen::FileFor((chosen::View().root + "EXE\\resources.dll").c_str());
    HMODULE** list = reinterpret_cast<HMODULE**>(exe::IdsModules.get());
    if (other.empty() || !list || !list[0] || list[1] <= list[0] || list[0][0] != GetModuleHandleA("resources.dll"))
        return;
    if (const HMODULE m = LoadLibraryA(other.c_str()))
    {
        list[0][0] = m;
        SayOpen("the string modules", "resources.dll", other);
    }
}

// WinMain read freelancer.ini before DACOM's list, so its startup movies are put where that read put them (its reader 0x5621A0: the first
// three lines of [Startup]), as the file handed out now has them; the game plays them after this. One whose file is not there is left out:
// Movie.dll cannot start it.
void Movies()
{
    const std::string other = chosen::FileFor((chosen::View().root + "EXE\\freelancer.ini").c_str());
    std::string bytes;
    if (other.empty() || !exe::StartupMovies.ok() || !exe::StartupDataPath.ok() || !ReadWhole(other, bytes))
        return;
    struct Path // (a length and its text: three in a row)
    {
        int length;
        char text[0x104];
    };
    static_assert(sizeof(Path) == 0x108);
    constexpr int kMovies = 3;
    Path list[kMovies] = {};
    int n = 0;
    bool in = false;
    size_t from = 0, to = 0;
    std::string said;
    for (const std::string& line : choices::Lines(bytes).text)
    {
        const std::string t = choices::Plain(line);
        if (!t.empty() && t[0] == '[')
            in = choices::Lower(t).rfind("[startup]", 0) == 0;
        else if (in && n < kMovies && choices::ValueAt(line, "movie_file", from, to))
        {
            const std::string movie = line.substr(from, to - from), path = std::string(&Mem<char>(exe::StartupDataPath)) + "\\" + movie;
            const bool there = GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES || !chosen::FileFor(path.c_str()).empty();
            said += (said.empty() ? "" : ", ") + movie + (there ? "" : " (no such file, left out)");
            if (there && !movie.empty() && movie.size() < sizeof(Path::text))
            {
                list[n].length = static_cast<int>(movie.size());
                memcpy(list[n++].text, movie.c_str(), movie.size() + 1);
            }
        }
    }
    memcpy(&Mem<char>(exe::StartupMovies) - offsetof(Path, text), list, sizeof(list));
    Say("choices: the startup movies: " + (said.empty() ? "none" : said));
}

// ------------------------------------------------------------------ the list
typedef int(__stdcall* ReadLineFn)(void* parser, void* section, int index, char* buffer, unsigned size);
static ReadLineFn g_readLine = nullptr;
static void** g_vtable = nullptr;
static const void* g_firstReturn = nullptr; // the loop's two calls, by where they return to
static const void* g_nextReturn = nullptr;
static void (*g_start)() = nullptr;
static bool g_lines = false;                 // the choices are asked: the lines, the libraries loaded first
static int g_index = -1;                     // the list's own next line (-1: not asked yet)
static std::vector<std::string> g_after;     // lines to answer before it
static std::vector<std::string> g_given;     // every line DACOM was given, as it was given

const std::vector<std::string>& Given() { return g_given; }

bool AtListStart() { return GetModuleHandleA(dll::kDacom) && !GetModuleHandleA("rp8.dll") && !Refused(); }

bool GiveUpThisLoad()
{
    if (GetModuleHandleA("EngBase.dll")) // (every list has it, before any plugin: this line is the last one, no other comes)
    {
        Say("early stage: REFUSED: DACOM.dll is not the one known, or another mod reads its list; RP8.dll is not loaded at FLvibed's last line; started all the same");
        return false;
    }
    char id[16];
    sprintf_s(id, "%lu", GetCurrentProcessId());
    return SetEnvironmentVariableA(kRefused, id) && Refused(); // (not remembered: the next load would be given up too, so this one starts)
}

typedef LONG(NTAPI* LockFn)(ULONG, ULONG*, ULONG_PTR*);
typedef LONG(NTAPI* UnlockFn)(ULONG, ULONG_PTR);
LoaderLock::LoaderLock()
{
    const auto lock = reinterpret_cast<LockFn>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "LdrLockLoaderLock"));
    m_held = lock && lock(0, nullptr, &m_cookie) >= 0;
}
LoaderLock::~LoaderLock()
{
    const auto unlock = reinterpret_cast<UnlockFn>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "LdrUnlockLoaderLock"));
    if (m_held && unlock)
        unlock(0, m_cookie);
}

// The threads FLvibed makes in its start first run when the whole start is over, as they do under DllMain's loader lock (which a
// start outside DllMain must not hold: a library loaded in it can then wait for ever on another thread's load).
typedef HANDLE(WINAPI* CreateThreadFn)(LPSECURITY_ATTRIBUTES, SIZE_T, LPTHREAD_START_ROUTINE, LPVOID, DWORD, LPDWORD);
static CreateThreadFn g_createThread = nullptr;
static std::vector<HANDLE>* g_heldThreads = nullptr; // null: none is held any more
static SRWLOCK g_threadLock = SRWLOCK_INIT;
static HANDLE WINAPI CreateThreadHook(LPSECURITY_ATTRIBUTES sa, SIZE_T stack, LPTHREAD_START_ROUTINE run, LPVOID arg, DWORD flags, LPDWORD id)
{
    AcquireSRWLockExclusive(&g_threadLock);
    const bool hold = g_heldThreads && !(flags & CREATE_SUSPENDED);
    const HANDLE t = g_createThread(sa, stack, run, arg, hold ? flags | CREATE_SUSPENDED : flags, id);
    const DWORD error = GetLastError();
    HANDLE own = nullptr; // (the maker may close its handle at once)
    if (t && hold)
    {
        if (DuplicateHandle(GetCurrentProcess(), t, GetCurrentProcess(), &own, 0, FALSE, DUPLICATE_SAME_ACCESS))
            g_heldThreads->push_back(own);
        else
            ResumeThread(t);
    }
    ReleaseSRWLockExclusive(&g_threadLock);
    SetLastError(error);
    return t;
}

static void RunStart()
{
    HMODULE self = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCSTR>(&RunStart), &self);
    void** slot = hk::ImportSlot(self, "KERNEL32.dll", "CreateThread");
    g_createThread = slot ? reinterpret_cast<CreateThreadFn>(*slot) : nullptr;
    std::vector<HANDLE> held;
    g_heldThreads = &held;
    const bool hooked = g_createThread && hk::PatchImport(self, "KERNEL32.dll", "CreateThread", reinterpret_cast<void*>(&CreateThreadHook));
    Say(std::string("early stage: the list is read, the whole start runs; its threads ") + (hooked ? "wait for its end" : "do NOT wait for its end"));
    g_start();
    AcquireSRWLockExclusive(&g_threadLock);
    g_heldThreads = nullptr;
    ReleaseSRWLockExclusive(&g_threadLock);
    if (hooked && *slot == reinterpret_cast<void*>(&CreateThreadHook)) // (another's hook put over it stays, and calls this one)
        hk::PatchImport(self, "KERNEL32.dll", "CreateThread", reinterpret_cast<void*>(g_createThread));
    for (const HANDLE t : held)
        ResumeThread(t), CloseHandle(t);
    Say("early stage: the start is over, " + std::to_string(held.size()) + " thread(s) let go");
}

// A library of the list that can stand at one address only (HD Edition's console.dll: no relocations, 0x06110000): FLvibed, loaded
// before it, takes 13 MB, and what comes after may then lie on its place. Each such place is reserved at the first line read and
// given back as its line is answered.
struct Place
{
    std::string library;
    void* at;
};
static std::vector<Place> g_places;

// Where the library a line names is found (DACOM's AddLibrary searches the same way), "" = nowhere.
static std::string Found(const std::string& line)
{
    const std::string library = choices::LibraryOf(line);
    char path[MAX_PATH] = {};
    const DWORD n = library.empty() ? 0 : SearchPathA(nullptr, library.c_str(), ".dll", MAX_PATH, path, nullptr);
    return n && n < MAX_PATH ? path : "";
}

static void KeepPlace(const std::string& line)
{
    const std::string library = choices::LibraryOf(line), path = Found(line);
    if (path.empty())
        return;
    std::ifstream in(path, std::ios::binary);
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS32 nt{};
    if (!in.read(reinterpret_cast<char*>(&dos), sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE || !in.seekg(dos.e_lfanew) ||
        !in.read(reinterpret_cast<char*>(&nt), sizeof(nt)) || nt.Signature != IMAGE_NT_SIGNATURE ||
        !(nt.FileHeader.Characteristics & IMAGE_FILE_RELOCS_STRIPPED) || GetModuleHandleA(library.c_str()))
        return;
    void* const want = reinterpret_cast<void*>(static_cast<uintptr_t>(nt.OptionalHeader.ImageBase));
    void* const got = VirtualAlloc(want, nt.OptionalHeader.SizeOfImage, MEM_RESERVE, PAGE_NOACCESS);
    char at[16];
    sprintf_s(at, "0x%p", want);
    Say("early stage: " + library + " fits at " + at + " alone: " + (got ? "its place kept" : "ALREADY TAKEN, it will not load"));
    if (got)
        g_places.push_back({library, got});
}

// `library` is loaded next ("" = all that are left).
static void GivePlace(const std::string& library)
{
    for (size_t i = g_places.size(); i-- > 0;)
        if (library.empty() || g_places[i].library == library)
        {
            VirtualFree(g_places[i].at, 0, MEM_RELEASE);
            g_places.erase(g_places.begin() + static_cast<ptrdiff_t>(i));
        }
}

// The renderer (and what it draws through) as chosen: Windows gives a library that needs `d3d8.dll` the one of that base name
// already loaded, so the chosen one goes first and the install's own is never touched. A copy under the name asked for, made
// from the install and made again when the install's changed. Outside DllMain, before RP8.dll's line.
static void Loads()
{
    const std::string root = chosen::View().root;
    if (!chosen::View().loads.empty() && !GetEnvironmentVariableA("RESHADE_BASE_PATH_OVERRIDE", nullptr, 0))
        SetEnvironmentVariableA("RESHADE_BASE_PATH_OVERRIDE", (root + "EXE").c_str()); // (its ini, preset and shaders stay where they are)
    for (const choices::LoadRule& r : chosen::View().loads)
    {
        std::string path, why, bytes, have;
        if (GetModuleHandleA(r.name.c_str()))
            why = "one of that name is loaded already";
        else if (r.source.empty())
        {
            char dir[MAX_PATH] = {};
            path = GetSystemDirectoryA(dir, MAX_PATH) ? std::string(dir) + "\\" + r.name : "";
        }
        else if (!ReadWhole(root + r.source, bytes) || bytes.empty())
            why = "no " + r.source;
        else
        {
            path = root + choices::LentPath(r.source, r.name);
            if (!ReadWhole(path, have) || have != bytes)
                wholefile::Write(wholefile::Wide(path), bytes, why, wholefile::kForDisk);
        }
        const HMODULE m = why.empty() && !path.empty() ? LoadLibraryA(path.c_str()) : nullptr;
        if (why.empty() && !m)
            why = path + " does not load (error " + std::to_string(GetLastError()) + ")";
        Say("choices: " + r.name + (m ? " is " + path : " as installed: " + why));
    }
}

static int Answer(char* buffer, unsigned size, const std::string& line)
{
    strncpy_s(buffer, size, line.c_str(), _TRUNCATE);
    g_given.push_back(buffer);
    return static_cast<int>(strlen(buffer));
}

static int __stdcall ReadLineHook(void* parser, void* section, int index, char* buffer, unsigned size)
{
    const void* ret = _ReturnAddress();
    if ((ret != g_firstReturn && ret != g_nextReturn) || !buffer || !size)
        return g_readLine(parser, section, index, buffer, size);
    if (!g_after.empty())
    {
        const std::string line = g_after.front();
        g_after.erase(g_after.begin());
        return Answer(buffer, size, line);
    }
    if (g_index < 0)
    {
        g_index = index; // (FLvibed's own line was the one before)
        for (int i = index; i < index + 1000 && g_readLine(parser, section, i, buffer, size); ++i)
            KeepPlace(buffer);
        if (g_lines)
            Loads();
    }
    const int n = g_readLine(parser, section, g_index, buffer, size);
    GivePlace(n ? choices::LibraryOf(buffer) : "");
    if (!n)
    {
        // the end of the list, reached once: DACOM's table as it was, then the start
        hk::UnpatchVtable(g_vtable, dll::kParserReadLine, reinterpret_cast<void*>(&ReadLineHook), reinterpret_cast<void*>(g_readLine));
        if (const auto start = g_start)
            RunStart(), g_start = nullptr;
        return 0;
    }
    ++g_index;
    if (!g_lines)
        return g_given.push_back(buffer), n;
    const std::string was = buffer, now = choices::LineFor(chosen::View(), was, g_after);
    for (size_t i = g_after.size(); i-- > 0;)
    {
        const bool there = !Found(g_after[i]).empty();
        Say("choices: after " + choices::LibraryOf(was) + " comes " + g_after[i] + (there ? "" : ": no such file, left out"));
        if (!there)
            g_after.erase(g_after.begin() + static_cast<ptrdiff_t>(i));
    }
    if (now == was)
        return g_given.push_back(was), n;
    if (now[0] != ';' && Found(now).empty())
        return g_given.push_back(was), Say("choices: " + was + " stays: no file for " + now), n;
    Say("choices: " + was + " -> " + (now[0] == ';' ? "left out" : now));
    return Answer(buffer, size, now);
}

bool Begin(bool apply, void (*start)())
{
    const uintptr_t first = hk::FindInModule(dll::kDacom, dll::kLibrariesFirst, dll::kLibrariesFirstReturn);
    const uintptr_t next = hk::FindInModule(dll::kDacom, dll::kLibrariesNext, dll::kLibrariesNextReturn);
    const uintptr_t vtable = hk::FindModuleData(dll::kDacom, dll::kParserVtable, dll::kParserVtableAt);
    const uintptr_t code = hk::FindInModule(dll::kDacom, dll::kReadLineCode, 0);
    if (!first || !next || !vtable || !code || !start)
        return false;
    g_vtable = reinterpret_cast<void**>(vtable);
    if (reinterpret_cast<uintptr_t>(g_vtable[dll::kParserReadLine]) != code)
        return false; // (another mod's hook there: the list is its)
    g_readLine = reinterpret_cast<ReadLineFn>(code);
    g_firstReturn = reinterpret_cast<const void*>(first);
    g_nextReturn = reinterpret_cast<const void*>(next);
    g_start = start;
    if (!hk::PatchVtable(g_vtable, dll::kParserReadLine, reinterpret_cast<void*>(&ReadLineHook)))
        return false;
    g_stood = true;
    g_given = {"FLvibed.dll"}; // (its own line, the first, read before this)
    if (apply)
        chosen::Begin(true);
    g_lines = apply && chosen::View().Any();
    Say("early stage: FLvibed.dll stands first in [Libraries]; its start waits for the list's end");
    Opens(apply);
    return true;
}
} // namespace early
