// FLvibed - the rules world (bench R1-1, route 1): flworld.exe hosts a chosen install's own Common.dll, Server.dll and Content.dll
// with no Freelancer.exe and no window, and drives Server.dll the way the single-player client does, on a virtual clock. The
// game's rules answer (prices, cash, the item list, mounting) are the DLLs' own; what only the exe decides (the dealer window's
// refusals, its stock copy, which hardpoint a mount takes) is not here and is taken from the caller.
//
//   flworld run --install <dir> --world <dir> [--script golden|mount|poor|bench|diff] [--buys N] [--step <s>] [--save <file>]
//               [--expect <file>:<from>-<to>] [--expect2 <file>:<from>-<to>] [--dlls <dir>]
//   flworld fan --install <dir> --root <dir> [--n 8] [--buys N]      N worlds at once, one folder each (a job holds them)
//   flworld diff --install <dir> --root <dir> [--dlls <rebuild bin>] [--steps N] [--map <dir>]
//               route 1 (the install's DLLs) against route 2 (a rebuild's, R2-1): the same script on both, field by field
//
// --dlls (route 2, plan3 section 5): Common, Server, Content, DALib and DACOM come from a rebuild's folder (Freelancer-Decomp
// built), the data, the save and freelancer.ini stay the install's. The two sets never mix: a module the game names inside the
// install is taken from the rebuild's folder (Route), a resource-only one stays the install's, and an install module with code
// mapped in a route 2 world ends it (OnDllLoaded). The rebuild's runtime (ucrtbase, msvcp140, vcruntime140) is swept as
// VC6's is for the install, and its folder is in the before / after snapshot.
//
// The order (each step cited where it is made): S0 the job and the crash filter; S1 the DLLs loaded and their imports redirected
// (writes and the registry confined to the world folder, the clocks virtual); S2 DALib::Startup + OpenData, then the user data
// path must answer inside the world folder or nothing starts; S3 Server Startup through its vtable (each slot checked against
// its export), the client being this program's 126 thunks; S4 the single-player login and the save; S5 the dock; S6 the
// purchases. Everything that leaves the world folder is refused and logged (<world>\world.log); the install's EXE, DLLS\BIN
// and SAVE are compared before and after (SnapInstall): any change fails the run. No renderer is loaded (WriteWorldIni).
// (the shell's headers before common.h, which takes away the 16-bit `near` / `far` they still spell)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include <tlhelp32.h>

#include "common.h"
#include "clock_virtual.h"
#include "game/iserver.h"

#include "confine.h"
#include "diffrows.h"
#include "iclient_slots.h"

#include <intrin.h>

#include <cstdlib>

namespace
{
// ------------------------------------------------------------------------------------------------ the world's state
std::string gWorld;      // the world folder, full (UTF-8)
std::string gInstall;    // the install's root (EXE, DATA, DLLS beside each other)
std::string gExeDir;     // <install>\EXE: the working folder, as the game's own
std::string gDlls;       // where the game's DLLs come from: <install>\EXE (route 1) or a rebuild's folder (--dlls, route 2)
bool gRebuilt = false;   // route 2: no module of the install with code may run in this world
FILE* gLog = nullptr;    // <world>\world.log
const char* gStage = "start";
vclock::State gClock;
volatile LONG gRefused = 0, gRegDenied = 0, gBoxes = 0, gSpinAdvances = 0, gSleeps = 0, gThreadsMade = 0;
volatile LONG gClockReads = 0;
CRITICAL_SECTION gLogLock;

void Logf(const char* fmt, ...)
{
    if (!gLog)
        return;
    EnterCriticalSection(&gLogLock);
    va_list a;
    va_start(a, fmt);
    vfprintf(gLog, fmt, a);
    va_end(a);
    fputc('\n', gLog);
    fflush(gLog);
    LeaveCriticalSection(&gLogLock);
}

std::string Utf8(const wchar_t* w)
{
    if (!w)
        return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n - 1 : 0, '\0');
    if (n > 1)
        WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr);
    return s;
}
std::wstring Wide(const char* a, UINT cp)
{
    if (!a)
        return {};
    const int n = MultiByteToWideChar(cp, 0, a, -1, nullptr, 0);
    std::wstring s(n > 0 ? n - 1 : 0, L'\0');
    if (n > 1)
        MultiByteToWideChar(cp, 0, a, -1, &s[0], n);
    return s;
}
// A path made full against the working folder (the game's relative paths are the EXE folder's), UTF-8; "" when it cannot be.
std::string FullW(const wchar_t* p)
{
    if (!p || !*p)
        return {};
    wchar_t buf[2048];
    const DWORD n = GetFullPathNameW(p, 2048, buf, nullptr);
    return n && n < 2048 ? Utf8(buf) : std::string();
}
std::string FullA(const char* p) { return p ? FullW(Wide(p, CP_ACP).c_str()) : std::string(); }

// The module and offset of an address, "name+0xRVA".
std::string Where(const void* addr)
{
    HMODULE m = nullptr;
    char name[MAX_PATH] = "?";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<const char*>(addr), &m) &&
        m)
    {
        char full[MAX_PATH];
        if (GetModuleFileNameA(m, full, MAX_PATH))
        {
            const char* b = strrchr(full, '\\');
            strcpy_s(name, b ? b + 1 : full);
        }
    }
    char out[MAX_PATH + 32];
    sprintf_s(out, "%s+0x%X", name, static_cast<unsigned>(reinterpret_cast<uintptr_t>(addr) - reinterpret_cast<uintptr_t>(m)));
    return out;
}

// The first caller on the stack outside this program (a hook's game caller, for the log); "?" when the walk stops short.
std::string GameCaller()
{
    void* frames[12] = {};
    const USHORT n = CaptureStackBackTrace(1, 12, frames, nullptr);
    HMODULE self = GetModuleHandleW(nullptr);
    for (USHORT i = 0; i < n; ++i)
    {
        HMODULE m = nullptr;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               static_cast<const char*>(frames[i]), &m) &&
            m != self)
            return Where(frames[i]);
    }
    return "?";
}

// ------------------------------------------------------------------------------------------------ the real functions
struct Real
{
    decltype(&CreateFileA) createFileA;
    decltype(&CreateFileW) createFileW;
    decltype(&DeleteFileA) deleteFileA;
    decltype(&DeleteFileW) deleteFileW;
    decltype(&MoveFileA) moveFileA;
    decltype(&MoveFileW) moveFileW;
    decltype(&MoveFileExA) moveFileExA;
    decltype(&MoveFileExW) moveFileExW;
    decltype(&CopyFileA) copyFileA;
    decltype(&CopyFileW) copyFileW;
    decltype(&CreateDirectoryA) createDirectoryA;
    decltype(&CreateDirectoryW) createDirectoryW;
    decltype(&RemoveDirectoryA) removeDirectoryA;
    decltype(&RemoveDirectoryW) removeDirectoryW;
    decltype(&SetFileAttributesA) setFileAttributesA;
    decltype(&SetFileAttributesW) setFileAttributesW;
    decltype(&WritePrivateProfileStringA) writeProfileA;
    decltype(&WritePrivateProfileStringW) writeProfileW;
    decltype(&CreateFile2) createFile2;
    decltype(&CopyFile2) copyFile2;
    decltype(&LoadLibraryA) loadLibraryA;
    decltype(&LoadLibraryW) loadLibraryW;
    decltype(&LoadLibraryExA) loadLibraryExA;
    decltype(&LoadLibraryExW) loadLibraryExW;
    decltype(&GetProcAddress) getProcAddress;
    decltype(&CreateThread) createThread;
    decltype(&Sleep) sleep;
    decltype(&ExitProcess) exitProcess;
    decltype(&GetTickCount) getTickCount;
    decltype(&GetTickCount64) getTickCount64;
    decltype(&QueryPerformanceCounter) qpc;
    DWORD(WINAPI* timeGetTime)();
    HRESULT(WINAPI* shGetFolderPathA)(HWND, int, HANDLE, DWORD, LPSTR);
} R;

// ------------------------------------------------------------------------------------------------ the confinement
bool InWorld(const std::string& full) { return worldfs::Inside(full, gWorld); }

bool Refuse(const char* what, const std::string& path)
{
    InterlockedIncrement(&gRefused);
    Logf("REFUSED %s %s (stage %s, from %s)", what, path.c_str(), gStage, GameCaller().c_str());
    SetLastError(ERROR_ACCESS_DENIED);
    return false;
}
bool Allow(const char* what, const std::string& full)
{
    return InWorld(full) || Refuse(what, full.empty() ? std::string("(not a full path)") : full);
}

constexpr DWORD kWriteAccess = GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA | FILE_APPEND_DATA | FILE_WRITE_EA |
                               FILE_WRITE_ATTRIBUTES | DELETE | WRITE_DAC | WRITE_OWNER;
bool Writes(DWORD access, DWORD disposition, DWORD flags)
{
    return (access & kWriteAccess) || disposition != OPEN_EXISTING || (flags & FILE_FLAG_DELETE_ON_CLOSE);
}
// Reads the census keeps: the saves and the user data folder.
void NoteRead(const std::string& full)
{
    std::string l = full;
    for (char& c : l)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    if (l.find(".fl") + 3 == l.size() || l.find("accts") != std::string::npos || l.find("my games") != std::string::npos)
        Logf("read %s", full.c_str());
}

HANDLE WINAPI H_CreateFileA(LPCSTR n, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE t)
{
    const std::string full = FullA(n);
    if (Writes(acc, disp, fl) && !Allow("CreateFileA", full))
        return INVALID_HANDLE_VALUE;
    NoteRead(full);
    return R.createFileA(n, acc, share, sa, disp, fl, t);
}
HANDLE WINAPI H_CreateFileW(LPCWSTR n, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE t)
{
    const std::string full = FullW(n);
    if (Writes(acc, disp, fl) && !Allow("CreateFileW", full))
        return INVALID_HANDLE_VALUE;
    NoteRead(full);
    return R.createFileW(n, acc, share, sa, disp, fl, t);
}
BOOL WINAPI H_DeleteFileA(LPCSTR n) { return Allow("DeleteFileA", FullA(n)) && R.deleteFileA(n); }
BOOL WINAPI H_DeleteFileW(LPCWSTR n) { return Allow("DeleteFileW", FullW(n)) && R.deleteFileW(n); }
BOOL WINAPI H_MoveFileA(LPCSTR a, LPCSTR b) { return Allow("MoveFileA", FullA(a)) && Allow("MoveFileA", FullA(b)) && R.moveFileA(a, b); }
BOOL WINAPI H_MoveFileW(LPCWSTR a, LPCWSTR b) { return Allow("MoveFileW", FullW(a)) && Allow("MoveFileW", FullW(b)) && R.moveFileW(a, b); }
BOOL WINAPI H_MoveFileExA(LPCSTR a, LPCSTR b, DWORD f)
{
    return Allow("MoveFileExA", FullA(a)) && (!b || Allow("MoveFileExA", FullA(b))) && R.moveFileExA(a, b, f);
}
BOOL WINAPI H_MoveFileExW(LPCWSTR a, LPCWSTR b, DWORD f)
{
    return Allow("MoveFileExW", FullW(a)) && (!b || Allow("MoveFileExW", FullW(b))) && R.moveFileExW(a, b, f);
}
BOOL WINAPI H_CopyFileA(LPCSTR a, LPCSTR b, BOOL f) { return Allow("CopyFileA", FullA(b)) && R.copyFileA(a, b, f); }
BOOL WINAPI H_CopyFileW(LPCWSTR a, LPCWSTR b, BOOL f) { return Allow("CopyFileW", FullW(b)) && R.copyFileW(a, b, f); }
BOOL WINAPI H_CreateDirectoryA(LPCSTR n, LPSECURITY_ATTRIBUTES sa)
{
    return Allow("CreateDirectoryA", FullA(n)) && R.createDirectoryA(n, sa);
}
BOOL WINAPI H_CreateDirectoryW(LPCWSTR n, LPSECURITY_ATTRIBUTES sa)
{
    return Allow("CreateDirectoryW", FullW(n)) && R.createDirectoryW(n, sa);
}
BOOL WINAPI H_RemoveDirectoryA(LPCSTR n) { return Allow("RemoveDirectoryA", FullA(n)) && R.removeDirectoryA(n); }
BOOL WINAPI H_RemoveDirectoryW(LPCWSTR n) { return Allow("RemoveDirectoryW", FullW(n)) && R.removeDirectoryW(n); }
BOOL WINAPI H_SetFileAttributesA(LPCSTR n, DWORD a) { return Allow("SetFileAttributesA", FullA(n)) && R.setFileAttributesA(n, a); }
BOOL WINAPI H_SetFileAttributesW(LPCWSTR n, DWORD a) { return Allow("SetFileAttributesW", FullW(n)) && R.setFileAttributesW(n, a); }
// The VC14 runtime's own ways in (route 2's runtime imports them: msvcp140's std::filesystem, ucrtbase's system / _spawn):
// CreateFile2 and CopyFile2 as their older kin; no link and no process made at all (refused, counted, logged).
HANDLE WINAPI H_CreateFile2(LPCWSTR n, DWORD acc, DWORD share, DWORD disp, LPCREATEFILE2_EXTENDED_PARAMETERS p)
{
    const std::string full = FullW(n);
    if (Writes(acc, disp, p ? p->dwFileFlags : 0) && !Allow("CreateFile2", full))
        return INVALID_HANDLE_VALUE;
    NoteRead(full);
    return R.createFile2(n, acc, share, disp, p);
}
HRESULT WINAPI H_CopyFile2(PCWSTR a, PCWSTR b, COPYFILE2_EXTENDED_PARAMETERS* p)
{
    return Allow("CopyFile2", FullW(b)) ? R.copyFile2(a, b, p) : HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
}
BOOL WINAPI H_CreateHardLinkW(LPCWSTR n, LPCWSTR, LPSECURITY_ATTRIBUTES) { return Refuse("CreateHardLinkW", FullW(n)); }
BOOLEAN WINAPI H_CreateSymbolicLinkW(LPCWSTR n, LPCWSTR, DWORD) { return Refuse("CreateSymbolicLinkW", FullW(n)); }
BOOL WINAPI H_CreateProcessA(LPCSTR app, LPSTR cmd, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCSTR, LPSTARTUPINFOA, LPPROCESS_INFORMATION)
{
    Refuse("CreateProcessA", std::string(app ? app : "") + " " + (cmd ? cmd : ""));
    return FALSE;
}
BOOL WINAPI H_CreateProcessW(LPCWSTR app, LPWSTR cmd, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION)
{
    Refuse("CreateProcessW", Utf8(app) + " " + Utf8(cmd));
    return FALSE;
}
BOOL WINAPI H_WriteProfileA(LPCSTR app, LPCSTR key, LPCSTR s, LPCSTR file)
{
    return file && Allow("WritePrivateProfileStringA", FullA(file)) ? R.writeProfileA(app, key, s, file)
                                                                     : (file || Refuse("WritePrivateProfileStringA", "win.ini"), FALSE);
}
BOOL WINAPI H_WriteProfileW(LPCWSTR app, LPCWSTR key, LPCWSTR s, LPCWSTR file)
{
    return file && Allow("WritePrivateProfileStringW", FullW(file)) ? R.writeProfileW(app, key, s, file)
                                                                     : (file || Refuse("WritePrivateProfileStringW", "win.ini"), FALSE);
}

// The registry: every write is denied (the game's own key would be the player's real one).
LSTATUS Denied(const char* what)
{
    InterlockedIncrement(&gRegDenied);
    Logf("REGISTRY DENIED %s (stage %s, from %s)", what, gStage, GameCaller().c_str());
    return ERROR_ACCESS_DENIED;
}
LSTATUS WINAPI H_RegCreateKeyExA(HKEY, LPCSTR k, DWORD, LPSTR, DWORD, REGSAM, const LPSECURITY_ATTRIBUTES, PHKEY r, LPDWORD)
{
    if (r)
        *r = nullptr;
    Logf("  key %s", k ? k : "");
    return Denied("RegCreateKeyExA");
}
LSTATUS WINAPI H_RegCreateKeyExW(HKEY, LPCWSTR k, DWORD, LPWSTR, DWORD, REGSAM, const LPSECURITY_ATTRIBUTES, PHKEY r, LPDWORD)
{
    if (r)
        *r = nullptr;
    Logf("  key %s", Utf8(k).c_str());
    return Denied("RegCreateKeyExW");
}
LSTATUS WINAPI H_RegCreateKeyA(HKEY, LPCSTR, PHKEY r)
{
    if (r)
        *r = nullptr;
    return Denied("RegCreateKeyA");
}
LSTATUS WINAPI H_RegCreateKeyW(HKEY, LPCWSTR, PHKEY r)
{
    if (r)
        *r = nullptr;
    return Denied("RegCreateKeyW");
}
LSTATUS WINAPI H_RegSetValueExA(HKEY, LPCSTR, DWORD, DWORD, const BYTE*, DWORD) { return Denied("RegSetValueExA"); }
LSTATUS WINAPI H_RegSetValueExW(HKEY, LPCWSTR, DWORD, DWORD, const BYTE*, DWORD) { return Denied("RegSetValueExW"); }
LSTATUS WINAPI H_RegSetValueA(HKEY, LPCSTR, DWORD, LPCSTR, DWORD) { return Denied("RegSetValueA"); }
LSTATUS WINAPI H_RegSetValueW(HKEY, LPCWSTR, DWORD, LPCWSTR, DWORD) { return Denied("RegSetValueW"); }
LSTATUS WINAPI H_RegDeleteKeyA(HKEY, LPCSTR) { return Denied("RegDeleteKeyA"); }
LSTATUS WINAPI H_RegDeleteKeyW(HKEY, LPCWSTR) { return Denied("RegDeleteKeyW"); }
LSTATUS WINAPI H_RegDeleteValueA(HKEY, LPCSTR) { return Denied("RegDeleteValueA"); }
LSTATUS WINAPI H_RegDeleteValueW(HKEY, LPCWSTR) { return Denied("RegDeleteValueW"); }

// The special folders: each one a folder of the world's home (<world>\home\<name>).
std::string HomeFolder(int csidl)
{
    char name[32];
    switch (csidl & 0xFF)
    {
    case CSIDL_PERSONAL: strcpy_s(name, "Documents"); break;
    case CSIDL_LOCAL_APPDATA: strcpy_s(name, "LocalAppData"); break;
    case CSIDL_APPDATA: strcpy_s(name, "AppData"); break;
    case CSIDL_MYPICTURES: strcpy_s(name, "Pictures"); break;
    default: sprintf_s(name, "csidl_%02x", csidl & 0xFF); break;
    }
    const std::string p = gWorld + "\\home\\" + name;
    CreateDirectoryW(Wide((gWorld + "\\home").c_str(), CP_UTF8).c_str(), nullptr);
    CreateDirectoryW(Wide(p.c_str(), CP_UTF8).c_str(), nullptr);
    return p;
}
HRESULT WINAPI H_SHGetFolderPathA(HWND, int csidl, HANDLE, DWORD, LPSTR out)
{
    const std::string p = HomeFolder(csidl);
    const std::wstring w = Wide(p.c_str(), CP_UTF8);
    if (!out || !WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, out, MAX_PATH, nullptr, nullptr))
        return E_FAIL;
    Logf("SHGetFolderPathA(0x%X) -> %s (from %s)", csidl, p.c_str(), Where(_ReturnAddress()).c_str());
    return S_OK;
}
HRESULT WINAPI H_SHGetFolderPathW(HWND, int csidl, HANDLE, DWORD, LPWSTR out)
{
    const std::wstring w = Wide(HomeFolder(csidl).c_str(), CP_UTF8);
    if (!out || w.size() >= MAX_PATH)
        return E_FAIL;
    wcscpy_s(out, MAX_PATH, w.c_str());
    Logf("SHGetFolderPathW(0x%X) -> %s", csidl, Utf8(out).c_str());
    return S_OK;
}
BOOL WINAPI H_SHGetSpecialFolderPathA(HWND h, LPSTR out, int csidl, BOOL) { return SUCCEEDED(H_SHGetFolderPathA(h, csidl, nullptr, 0, out)); }
BOOL WINAPI H_SHGetSpecialFolderPathW(HWND h, LPWSTR out, int csidl, BOOL) { return SUCCEEDED(H_SHGetFolderPathW(h, csidl, nullptr, 0, out)); }
HRESULT WINAPI H_SHGetKnownFolderPath(const GUID&, DWORD, HANDLE, PWSTR* out)
{
    if (out)
        *out = nullptr;
    Refuse("SHGetKnownFolderPath", "(a known folder: not redirected)");
    return E_FAIL;
}

// The clocks: the virtual one once started. A thread that reads a stopped clock thousands of times is waiting on it: the
// spin guard moves time by a millisecond every 4096 reads between two steps (counted; zero in a clean run).
void ClockRead()
{
    if (InterlockedIncrement(&gClockReads) % 4096 == 0)
    {
        vclock::Advance(gClock, 1000000);
        InterlockedIncrement(&gSpinAdvances);
    }
}
DWORD WINAPI H_GetTickCount()
{
    if (!vclock::On(gClock))
        return R.getTickCount();
    ClockRead();
    return vclock::Ms(gClock);
}
ULONGLONG WINAPI H_GetTickCount64()
{
    if (!vclock::On(gClock))
        return R.getTickCount64();
    ClockRead();
    return vclock::Ms64(gClock);
}
DWORD WINAPI H_timeGetTime()
{
    if (!vclock::On(gClock))
        return R.timeGetTime();
    ClockRead();
    return vclock::Tgt(gClock);
}
BOOL WINAPI H_QueryPerformanceCounter(LARGE_INTEGER* c)
{
    if (!vclock::On(gClock))
        return R.qpc(c);
    ClockRead();
    if (!c)
        return FALSE;
    c->QuadPart = vclock::Qpc(gClock);
    return TRUE;
}
// The process's own file name, asked with no module (or this program's), is the install's Freelancer.exe: the DLLs find
// files beside the exe that way (Server's NewPlayer.fl: Freelancer-Decomp server_classes.cpp:3508-3512). A module of its
// own name keeps its real one. (Server's Startup loads its client from SStartupInfo.ModulePath, which is this program.)
std::string gStandInExe;
volatile LONG gExeNameAsked = 0;
DWORD WINAPI H_GetModuleFileNameA(HMODULE m, LPSTR out, DWORD size)
{
    if (m && m != GetModuleHandleW(nullptr))
        return GetModuleFileNameA(m, out, size);
    if (InterlockedIncrement(&gExeNameAsked) <= 20)
        Logf("GetModuleFileNameA(the exe) -> %s (from %s)", gStandInExe.c_str(), Where(_ReturnAddress()).c_str());
    const std::wstring w = Wide(gStandInExe.c_str(), CP_UTF8);
    const int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, out, static_cast<int>(size), nullptr, nullptr);
    if (n <= 0)
        return SetLastError(ERROR_INSUFFICIENT_BUFFER), size;
    return static_cast<DWORD>(n - 1);
}
DWORD WINAPI H_GetModuleFileNameW(HMODULE m, LPWSTR out, DWORD size)
{
    if (m && m != GetModuleHandleW(nullptr))
        return GetModuleFileNameW(m, out, size);
    if (InterlockedIncrement(&gExeNameAsked) <= 20)
        Logf("GetModuleFileNameW(the exe) -> %s (from %s)", gStandInExe.c_str(), Where(_ReturnAddress()).c_str());
    const std::wstring w = Wide(gStandInExe.c_str(), CP_UTF8);
    if (!out || w.size() >= size)
        return SetLastError(ERROR_INSUFFICIENT_BUFFER), size;
    wcscpy_s(out, size, w.c_str());
    return static_cast<DWORD>(w.size());
}
void WINAPI H_Sleep(DWORD ms)
{
    InterlockedIncrement(&gSleeps);
    R.sleep(ms);
}

// A PE image with no code to run: no entry point and no imports (a resource DLL). `n` bytes of its headers; false when they
// cannot be read whole (fails closed: treated as code).
bool NoCode(const u8* b, size_t n)
{
    if (n < sizeof(IMAGE_DOS_HEADER) || reinterpret_cast<const IMAGE_DOS_HEADER*>(b)->e_magic != IMAGE_DOS_SIGNATURE)
        return false;
    const LONG off = reinterpret_cast<const IMAGE_DOS_HEADER*>(b)->e_lfanew;
    if (off < 0 || static_cast<size_t>(off) + sizeof(IMAGE_NT_HEADERS32) > n)
        return false;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(b + off);
    return nt->Signature == IMAGE_NT_SIGNATURE && nt->OptionalHeader.AddressOfEntryPoint == 0 &&
           nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress == 0;
}
bool FileNoCode(const std::string& full)
{
    HANDLE h = R.createFileW(Wide(full.c_str(), CP_UTF8).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    u8 buf[4096];
    DWORD got = 0;
    const bool ok = ReadFile(h, buf, sizeof buf, &got, nullptr) != 0;
    CloseHandle(h);
    return ok && NoCode(buf, got);
}

// Route 2: a module the game names by a path inside the install is loaded from the rebuild's folder instead (the same file
// name); a resource-only one stays the install's (data, no code); one the rebuild lacks is refused (counted, logged). A bare
// name goes the search order, whose DLL folder is the rebuild's (SetDllDirectory); a data-file load stays as asked. Route 1:
// always as asked.
volatile LONG gRerouted = 0, gMixRefused = 0;
enum class Routed
{
    Asked,
    Rebuilt,
    Refused
};
Routed Route(const std::string& asked, DWORD flags, std::string& out)
{
    out = asked;
    if (!gRebuilt || asked.empty() ||
        (flags & (LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE)) ||
        asked.find_first_of("\\/:") == std::string::npos)
        return Routed::Asked;
    const std::string full = FullA(asked.c_str());
    if (!worldfs::Inside(full, gInstall) || FileNoCode(full))
        return Routed::Asked;
    const char* base = strrchr(full.c_str(), '\\');
    const std::string alt = gDlls + "\\" + (base ? base + 1 : full.c_str());
    if (GetFileAttributesW(Wide(alt.c_str(), CP_UTF8).c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        InterlockedIncrement(&gMixRefused);
        Logf("REFUSED LoadLibrary %s: an install module with code and none of that name in the rebuild (stage %s, from %s)", full.c_str(),
             gStage, GameCaller().c_str());
        return Routed::Refused;
    }
    InterlockedIncrement(&gRerouted);
    Logf("rerouted LoadLibrary %s -> %s (stage %s, from %s)", full.c_str(), alt.c_str(), gStage, GameCaller().c_str());
    out = alt;
    return Routed::Rebuilt;
}

void Sweep(const char* why);
HMODULE WINAPI H_LoadLibraryA(LPCSTR n)
{
    std::string p;
    const Routed r = n ? Route(n, 0, p) : Routed::Asked;
    if (r == Routed::Refused)
        return SetLastError(ERROR_MOD_NOT_FOUND), nullptr;
    HMODULE m = r == Routed::Rebuilt ? R.loadLibraryExA(p.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH) : R.loadLibraryA(n);
    Sweep(n);
    return m;
}
HMODULE WINAPI H_LoadLibraryW(LPCWSTR n)
{
    std::string p;
    const Routed r = n ? Route(Utf8(n), 0, p) : Routed::Asked;
    if (r == Routed::Refused)
        return SetLastError(ERROR_MOD_NOT_FOUND), nullptr;
    HMODULE m = r == Routed::Rebuilt ? R.loadLibraryExW(Wide(p.c_str(), CP_UTF8).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH) : R.loadLibraryW(n);
    Sweep(Utf8(n).c_str());
    return m;
}
HMODULE WINAPI H_LoadLibraryExA(LPCSTR n, HANDLE f, DWORD fl)
{
    std::string p;
    const Routed r = n ? Route(n, fl, p) : Routed::Asked;
    if (r == Routed::Refused)
        return SetLastError(ERROR_MOD_NOT_FOUND), nullptr;
    // (LOAD_WITH_ALTERED_SEARCH_PATH may not join the LOAD_LIBRARY_SEARCH_* flags, 0x100-0x1000)
    HMODULE m = r == Routed::Rebuilt ? R.loadLibraryExA(p.c_str(), f, (fl & 0xFF00) ? fl : fl | LOAD_WITH_ALTERED_SEARCH_PATH) : R.loadLibraryExA(n, f, fl);
    Sweep(n);
    return m;
}
HMODULE WINAPI H_LoadLibraryExW(LPCWSTR n, HANDLE f, DWORD fl)
{
    std::string p;
    const Routed r = n ? Route(Utf8(n), fl, p) : Routed::Asked;
    if (r == Routed::Refused)
        return SetLastError(ERROR_MOD_NOT_FOUND), nullptr;
    HMODULE m = r == Routed::Rebuilt ? R.loadLibraryExW(Wide(p.c_str(), CP_UTF8).c_str(), f, (fl & 0xFF00) ? fl : fl | LOAD_WITH_ALTERED_SEARCH_PATH)
                                     : R.loadLibraryExW(n, f, fl);
    Sweep(Utf8(n).c_str());
    return m;
}
FARPROC WINAPI H_GetProcAddress(HMODULE m, LPCSTR name);
HANDLE WINAPI H_CreateThread(LPSECURITY_ATTRIBUTES sa, SIZE_T st, LPTHREAD_START_ROUTINE fn, LPVOID p, DWORD fl, LPDWORD id)
{
    InterlockedIncrement(&gThreadsMade);
    Logf("CreateThread start=%s (stage %s, from %s)", Where(reinterpret_cast<const void*>(fn)).c_str(), gStage,
         Where(_ReturnAddress()).c_str());
    return R.createThread(sa, st, fn, p, fl, id);
}
int WINAPI H_MessageBoxA(HWND, LPCSTR text, LPCSTR caption, UINT type)
{
    InterlockedIncrement(&gBoxes);
    Logf("MESSAGEBOX [%s] %s (stage %s)", caption ? caption : "", text ? text : "", gStage);
    switch (type & 0xF)
    {
    case MB_ABORTRETRYIGNORE: return IDIGNORE;
    case MB_YESNO:
    case MB_YESNOCANCEL: return IDNO;
    case MB_RETRYCANCEL: return IDCANCEL;
    case MB_CANCELTRYCONTINUE: return IDCONTINUE;
    default: return IDOK;
    }
}
int WINAPI H_MessageBoxW(HWND h, LPCWSTR text, LPCWSTR caption, UINT type)
{
    return H_MessageBoxA(h, Utf8(text).c_str(), Utf8(caption).c_str(), type);
}
LONG WINAPI CrashFilter(EXCEPTION_POINTERS* e);
LPTOP_LEVEL_EXCEPTION_FILTER WINAPI H_SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER f)
{
    Logf("SetUnhandledExceptionFilter(%s) kept ours (stage %s)", Where(reinterpret_cast<const void*>(f)).c_str(), gStage);
    return CrashFilter;
}
void WINAPI H_ExitProcess(UINT code)
{
    Logf("ExitProcess(%u) by the game (stage %s, from %s)", code, gStage, Where(_ReturnAddress()).c_str());
    printf("EXIT by the game: code %u at stage %s\n", code, gStage);
    fflush(stdout);
    R.exitProcess(code);
}

struct Hook
{
    const char* name;
    void* fn;
};
const Hook kHooks[] = {
    {"CreateFileA", reinterpret_cast<void*>(H_CreateFileA)},
    {"CreateFileW", reinterpret_cast<void*>(H_CreateFileW)},
    {"DeleteFileA", reinterpret_cast<void*>(H_DeleteFileA)},
    {"DeleteFileW", reinterpret_cast<void*>(H_DeleteFileW)},
    {"MoveFileA", reinterpret_cast<void*>(H_MoveFileA)},
    {"MoveFileW", reinterpret_cast<void*>(H_MoveFileW)},
    {"MoveFileExA", reinterpret_cast<void*>(H_MoveFileExA)},
    {"MoveFileExW", reinterpret_cast<void*>(H_MoveFileExW)},
    {"CopyFileA", reinterpret_cast<void*>(H_CopyFileA)},
    {"CopyFileW", reinterpret_cast<void*>(H_CopyFileW)},
    {"CreateDirectoryA", reinterpret_cast<void*>(H_CreateDirectoryA)},
    {"CreateDirectoryW", reinterpret_cast<void*>(H_CreateDirectoryW)},
    {"RemoveDirectoryA", reinterpret_cast<void*>(H_RemoveDirectoryA)},
    {"RemoveDirectoryW", reinterpret_cast<void*>(H_RemoveDirectoryW)},
    {"SetFileAttributesA", reinterpret_cast<void*>(H_SetFileAttributesA)},
    {"SetFileAttributesW", reinterpret_cast<void*>(H_SetFileAttributesW)},
    {"CreateFile2", reinterpret_cast<void*>(H_CreateFile2)},
    {"CopyFile2", reinterpret_cast<void*>(H_CopyFile2)},
    {"CreateHardLinkW", reinterpret_cast<void*>(H_CreateHardLinkW)},
    {"CreateSymbolicLinkW", reinterpret_cast<void*>(H_CreateSymbolicLinkW)},
    {"CreateProcessA", reinterpret_cast<void*>(H_CreateProcessA)},
    {"CreateProcessW", reinterpret_cast<void*>(H_CreateProcessW)},
    {"WritePrivateProfileStringA", reinterpret_cast<void*>(H_WriteProfileA)},
    {"WritePrivateProfileStringW", reinterpret_cast<void*>(H_WriteProfileW)},
    {"RegCreateKeyExA", reinterpret_cast<void*>(H_RegCreateKeyExA)},
    {"RegCreateKeyExW", reinterpret_cast<void*>(H_RegCreateKeyExW)},
    {"RegCreateKeyA", reinterpret_cast<void*>(H_RegCreateKeyA)},
    {"RegCreateKeyW", reinterpret_cast<void*>(H_RegCreateKeyW)},
    {"RegSetValueExA", reinterpret_cast<void*>(H_RegSetValueExA)},
    {"RegSetValueExW", reinterpret_cast<void*>(H_RegSetValueExW)},
    {"RegSetValueA", reinterpret_cast<void*>(H_RegSetValueA)},
    {"RegSetValueW", reinterpret_cast<void*>(H_RegSetValueW)},
    {"RegDeleteKeyA", reinterpret_cast<void*>(H_RegDeleteKeyA)},
    {"RegDeleteKeyW", reinterpret_cast<void*>(H_RegDeleteKeyW)},
    {"RegDeleteValueA", reinterpret_cast<void*>(H_RegDeleteValueA)},
    {"RegDeleteValueW", reinterpret_cast<void*>(H_RegDeleteValueW)},
    {"SHGetFolderPathA", reinterpret_cast<void*>(H_SHGetFolderPathA)},
    {"SHGetFolderPathW", reinterpret_cast<void*>(H_SHGetFolderPathW)},
    {"SHGetSpecialFolderPathA", reinterpret_cast<void*>(H_SHGetSpecialFolderPathA)},
    {"SHGetSpecialFolderPathW", reinterpret_cast<void*>(H_SHGetSpecialFolderPathW)},
    {"SHGetKnownFolderPath", reinterpret_cast<void*>(H_SHGetKnownFolderPath)},
    {"GetTickCount", reinterpret_cast<void*>(H_GetTickCount)},
    {"GetTickCount64", reinterpret_cast<void*>(H_GetTickCount64)},
    {"timeGetTime", reinterpret_cast<void*>(H_timeGetTime)},
    {"QueryPerformanceCounter", reinterpret_cast<void*>(H_QueryPerformanceCounter)},
    {"Sleep", reinterpret_cast<void*>(H_Sleep)},
    {"GetModuleFileNameA", reinterpret_cast<void*>(H_GetModuleFileNameA)},
    {"GetModuleFileNameW", reinterpret_cast<void*>(H_GetModuleFileNameW)},
    {"LoadLibraryA", reinterpret_cast<void*>(H_LoadLibraryA)},
    {"LoadLibraryW", reinterpret_cast<void*>(H_LoadLibraryW)},
    {"LoadLibraryExA", reinterpret_cast<void*>(H_LoadLibraryExA)},
    {"LoadLibraryExW", reinterpret_cast<void*>(H_LoadLibraryExW)},
    {"GetProcAddress", reinterpret_cast<void*>(H_GetProcAddress)},
    {"CreateThread", reinterpret_cast<void*>(H_CreateThread)},
    {"MessageBoxA", reinterpret_cast<void*>(H_MessageBoxA)},
    {"MessageBoxW", reinterpret_cast<void*>(H_MessageBoxW)},
    {"SetUnhandledExceptionFilter", reinterpret_cast<void*>(H_SetUnhandledExceptionFilter)},
    {"ExitProcess", reinterpret_cast<void*>(H_ExitProcess)},
};
void* FindHook(const char* name)
{
    for (const Hook& h : kHooks)
        if (strcmp(h.name, name) == 0)
            return h.fn;
    return nullptr;
}
// A function the game asks for by name is the hook when there is one (an import table is not the only way in).
FARPROC WINAPI H_GetProcAddress(HMODULE m, LPCSTR name)
{
    FARPROC f = R.getProcAddress(m, name);
    if (f && reinterpret_cast<uintptr_t>(name) > 0xFFFF)
        if (void* h = FindHook(name))
        {
            Logf("GetProcAddress(%s) -> the hook (from %s)", name, Where(_ReturnAddress()).c_str());
            return reinterpret_cast<FARPROC>(h);
        }
    return f;
}

bool InitReal()
{
    HMODULE k = GetModuleHandleA("kernel32.dll");
    HMODULE w = LoadLibraryA("winmm.dll");
    HMODULE s = LoadLibraryA("shell32.dll");
    bool ok = k && w && s;
#define REAL(field, mod, name) ok = ((R.field = reinterpret_cast<decltype(R.field)>(GetProcAddress(mod, name))) != nullptr) && ok
    REAL(createFileA, k, "CreateFileA");
    REAL(createFileW, k, "CreateFileW");
    REAL(deleteFileA, k, "DeleteFileA");
    REAL(deleteFileW, k, "DeleteFileW");
    REAL(moveFileA, k, "MoveFileA");
    REAL(moveFileW, k, "MoveFileW");
    REAL(moveFileExA, k, "MoveFileExA");
    REAL(moveFileExW, k, "MoveFileExW");
    REAL(copyFileA, k, "CopyFileA");
    REAL(copyFileW, k, "CopyFileW");
    REAL(createDirectoryA, k, "CreateDirectoryA");
    REAL(createDirectoryW, k, "CreateDirectoryW");
    REAL(removeDirectoryA, k, "RemoveDirectoryA");
    REAL(removeDirectoryW, k, "RemoveDirectoryW");
    REAL(setFileAttributesA, k, "SetFileAttributesA");
    REAL(setFileAttributesW, k, "SetFileAttributesW");
    REAL(writeProfileA, k, "WritePrivateProfileStringA");
    REAL(writeProfileW, k, "WritePrivateProfileStringW");
    REAL(createFile2, k, "CreateFile2");
    REAL(copyFile2, k, "CopyFile2");
    REAL(loadLibraryA, k, "LoadLibraryA");
    REAL(loadLibraryW, k, "LoadLibraryW");
    REAL(loadLibraryExA, k, "LoadLibraryExA");
    REAL(loadLibraryExW, k, "LoadLibraryExW");
    REAL(getProcAddress, k, "GetProcAddress");
    REAL(createThread, k, "CreateThread");
    REAL(sleep, k, "Sleep");
    REAL(exitProcess, k, "ExitProcess");
    REAL(getTickCount, k, "GetTickCount");
    REAL(getTickCount64, k, "GetTickCount64");
    REAL(qpc, k, "QueryPerformanceCounter");
    REAL(timeGetTime, w, "timeGetTime");
    REAL(shGetFolderPathA, s, "SHGetFolderPathA");
#undef REAL
    return ok;
}

// ------------------------------------------------------------------------------------------------ the sweep and the census
struct ModInfo
{
    std::string name, path;
    uintptr_t base = 0, preferred = 0;
    u32 size = 0;
    bool swept = false;
    int patched = 0;
};
std::map<uintptr_t, ModInfo> gMods;
CRITICAL_SECTION gSweepLock;

int PatchImports(HMODULE m)
{
    auto* b = reinterpret_cast<u8*>(m);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS32*>(b + reinterpret_cast<IMAGE_DOS_HEADER*>(b)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress)
        return 0;
    int n = 0;
    for (auto* d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(b + dir.VirtualAddress); d->Name; ++d)
    {
        if (!d->OriginalFirstThunk)
        {
            Logf("  %s imports from %s without names: not swept", Where(m).c_str(), reinterpret_cast<const char*>(b + d->Name));
            continue;
        }
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA32*>(b + d->OriginalFirstThunk);
        auto* iat = reinterpret_cast<IMAGE_THUNK_DATA32*>(b + d->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++iat)
        {
            if (IMAGE_SNAP_BY_ORDINAL32(names->u1.Ordinal))
                continue;
            const char* fn = reinterpret_cast<const char*>(reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(b + names->u1.AddressOfData)->Name);
            void* h = FindHook(fn);
            if (!h || reinterpret_cast<void*>(static_cast<uintptr_t>(iat->u1.Function)) == h)
                continue;
            DWORD old = 0;
            if (VirtualProtect(&iat->u1.Function, sizeof(DWORD), PAGE_READWRITE, &old))
            {
                iat->u1.Function = static_cast<DWORD>(reinterpret_cast<uintptr_t>(h));
                VirtualProtect(&iat->u1.Function, sizeof(DWORD), old, &old);
                ++n;
            }
        }
    }
    return n;
}

bool UnderInstall(const std::string& path) { return worldfs::Inside(path, gInstall); }
// The game's modules and the runtime they write through: VC6's (msvcrt.dll, msvcp60.dll: fopen and its kin leave through
// msvcrt's own imports) for the install's; in route 2 the rebuild's folder and its runtime too (its api-ms-win-crt-* imports
// forward to ucrtbase.dll, whose own imports make the files; msvcp140, vcruntime140).
bool GameModule(const std::string& path, const std::string& low)
{
    return UnderInstall(path) || (gRebuilt && worldfs::Inside(path, gDlls)) || low == "msvcrt.dll" || low == "msvcp60.dll" ||
           (gRebuilt && (low == "ucrtbase.dll" || low == "msvcp140.dll" || low == "vcruntime140.dll"));
}

// Every module of the install, and the VC6 runtime they share, gets the hooks (GameModule); the system's own modules do not
// (named in the census as such).
void Sweep(const char* why)
{
    EnterCriticalSection(&gSweepLock);
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    MODULEENTRY32W me{sizeof me};
    for (BOOL ok = snap != INVALID_HANDLE_VALUE && Module32FirstW(snap, &me); ok; ok = Module32NextW(snap, &me))
    {
        const uintptr_t base = reinterpret_cast<uintptr_t>(me.modBaseAddr);
        if (reinterpret_cast<HMODULE>(base) == GetModuleHandleW(nullptr))
            continue;
        ModInfo& mi = gMods[base];
        const bool fresh = mi.base == 0;
        if (fresh)
        {
            mi.base = base, mi.size = me.modBaseSize, mi.name = Utf8(me.szModule), mi.path = Utf8(me.szExePath);
            auto* nt = reinterpret_cast<IMAGE_NT_HEADERS32*>(me.modBaseAddr + reinterpret_cast<IMAGE_DOS_HEADER*>(me.modBaseAddr)->e_lfanew);
            mi.preferred = nt->OptionalHeader.ImageBase;
            std::string low = mi.name;
            for (char& c : low)
                c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
            mi.swept = GameModule(mi.path, low);
        }
        if (mi.swept)
            mi.patched += PatchImports(reinterpret_cast<HMODULE>(base));
        if (fresh)
            Logf("module %-16s base=0x%08X pref=0x%08X%s size=0x%X %s (after %s) %s", mi.name.c_str(), static_cast<unsigned>(base),
                 static_cast<unsigned>(mi.preferred), mi.preferred != base ? " RELOCATED" : "", mi.size,
                 mi.swept ? "swept" : "system, not swept", why ? why : "", mi.path.c_str());
    }
    if (snap != INVALID_HANDLE_VALUE)
        CloseHandle(snap);
    LeaveCriticalSection(&gSweepLock);
}

// The loader's notification: a module of the install gets its imports redirected when it is mapped, before its entry point
// and static initializers run (Content.dll's read the data path in theirs; a sweep after LoadLibrary returns would be late).
struct UStr
{
    USHORT length, maximum;
    PWSTR buffer;
};
struct LdrLoaded
{
    ULONG flags;
    const UStr* fullName;
    const UStr* baseName;
    PVOID base;
    ULONG size;
};
typedef VOID(CALLBACK* LdrNotifyFn)(ULONG reason, const LdrLoaded* data, PVOID context);
typedef LONG(NTAPI* LdrRegisterDllNotificationFn)(ULONG, LdrNotifyFn, PVOID, PVOID*);
volatile LONG gEarly = 0;
const char* const kRuntime14[3] = {"ucrtbase.dll", "msvcp140.dll", "vcruntime140.dll"};
volatile LONG gRuntimePatched[3] = {}; // imports redirected in route 2's runtime at its mapping (the sweep's are in gMods)
VOID CALLBACK OnDllLoaded(ULONG reason, const LdrLoaded* d, PVOID)
{
    if (reason != 1 /* loaded */ || !d || !d->fullName || !d->baseName)
        return;
    const std::string path = Utf8(std::wstring(d->fullName->buffer, d->fullName->length / 2).c_str());
    std::string low = Utf8(std::wstring(d->baseName->buffer, d->baseName->length / 2).c_str());
    for (char& c : low)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    if (!GameModule(path, low))
        return;
    // route 2: an install module with code must never run beside the rebuild's (their layouts differ): the world ends here
    if (gRebuilt && UnderInstall(path) && !NoCode(static_cast<const u8*>(d->base), d->size))
    {
        printf("FAIL: the install's %s mapped in a route 2 world (stage %s): the two sets never mix\n", path.c_str(), gStage);
        fflush(stdout);
        Logf("MIXED %s mapped (stage %s): ended", path.c_str(), gStage);
        TerminateProcess(GetCurrentProcess(), 6);
    }
    const int n = PatchImports(static_cast<HMODULE>(d->base));
    for (int i = 0; i < 3; ++i)
        if (low == kRuntime14[i])
            InterlockedExchangeAdd(&gRuntimePatched[i], n);
    InterlockedIncrement(&gEarly);
    Logf("mapped %s: %d imports redirected before its entry point (stage %s)", low.c_str(), n, gStage);
}
bool WatchLoads()
{
    auto reg = reinterpret_cast<LdrRegisterDllNotificationFn>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "LdrRegisterDllNotification"));
    PVOID cookie = nullptr;
    return reg && reg(0, OnDllLoaded, nullptr, &cookie) == 0;
}

typedef LONG(NTAPI* NtQueryInformationThreadFn)(HANDLE, int, PVOID, ULONG, PULONG);
// The census of one stage: the modules (how many, how many swept) and the threads with where each one started.
void Census(const char* stage)
{
    Sweep(stage);
    int swept = 0;
    for (auto& kv : gMods)
        swept += kv.second.swept;
    auto ntq = reinterpret_cast<NtQueryInformationThreadFn>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationThread"));
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 te{sizeof te};
    std::string threads;
    int nThreads = 0;
    for (BOOL ok = snap != INVALID_HANDLE_VALUE && Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te))
    {
        if (te.th32OwnerProcessID != GetCurrentProcessId())
            continue;
        ++nThreads;
        void* start = nullptr;
        if (HANDLE h = OpenThread(THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID))
        {
            if (ntq)
                ntq(h, 9 /* ThreadQuerySetWin32StartAddress */, &start, sizeof start, nullptr);
            CloseHandle(h);
        }
        threads += " " + Where(start);
    }
    if (snap != INVALID_HANDLE_VALUE)
        CloseHandle(snap);
    printf("census %-14s modules=%u swept=%d threads=%d:%s\n", stage, static_cast<unsigned>(gMods.size()), swept, nThreads, threads.c_str());
    Logf("census %s modules=%u swept=%d threads=%d:%s", stage, static_cast<unsigned>(gMods.size()), swept, nThreads, threads.c_str());
}

LONG WINAPI CrashFilter(EXCEPTION_POINTERS* e)
{
    const EXCEPTION_RECORD* r = e->ExceptionRecord;
    char extra[64] = "";
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2)
        sprintf_s(extra, " (%s 0x%08X)", r->ExceptionInformation[0] ? "write" : "read", static_cast<unsigned>(r->ExceptionInformation[1]));
    printf("CRASH stage=%s code=0x%08X at %s%s\n", gStage, static_cast<unsigned>(r->ExceptionCode), Where(r->ExceptionAddress).c_str(), extra);
    fflush(stdout);
    Logf("CRASH stage=%s code=0x%08X at %s%s", gStage, static_cast<unsigned>(r->ExceptionCode), Where(r->ExceptionAddress).c_str(), extra);
    TerminateProcess(GetCurrentProcess(), 3);
    return EXCEPTION_EXECUTE_HANDLER;
}

// Every first-chance exception is logged (the first 200): the game's own handlers may swallow one the world caused.
volatile LONG gFirstChance = 0;
LONG WINAPI FirstChance(EXCEPTION_POINTERS* e)
{
    const EXCEPTION_RECORD* r = e->ExceptionRecord;
    if (r->ExceptionCode == 0x406D1388 /* a thread's name */ || r->ExceptionCode == DBG_PRINTEXCEPTION_C)
        return EXCEPTION_CONTINUE_SEARCH;
    if (InterlockedIncrement(&gFirstChance) <= 200)
    {
        char extra[64] = "";
        if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2)
            sprintf_s(extra, " (%s 0x%08X)", r->ExceptionInformation[0] ? "write" : "read", static_cast<unsigned>(r->ExceptionInformation[1]));
        Logf("first-chance 0x%08X at %s%s (stage %s)", static_cast<unsigned>(r->ExceptionCode), Where(r->ExceptionAddress).c_str(), extra, gStage);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

// ------------------------------------------------------------------------------------------------ the client (S3)
// Server.dll calls its client through a 126-slot vtable (iclient_slots.h); each slot is a thunk made here: push the slot,
// call Dispatch, drop the slot, return popping the slot's own argument dwords (`ret n`), slot 20 leaving 0.0 in ST0.
u32 gCalls[worldclient::kSlotCount + 1];
void* gClientVt[worldclient::kSlotCount];
void* gChatVt[1];
struct FakeObj
{
    void** vt;
};
FakeObj gClient{gClientVt}, gChat{gChatVt};
volatile LONG gLoginSeen = 0, gCharInfoSeen = 0, gSelectSeen = 0, gStartRoomSeen = 0;
u32 gLoginStatus = 0xFFFFFFFF, gStartBase = 0, gStartRoom = 0;
int gCashSeen = -1;
bool gLogEveryCall = false;
worlddiff::Trace gTrace; // the client calls of the verb running (the diff script's "client" field)
bool gTracing = false;

extern "C" u32 __cdecl Dispatch(u32 slot, u32 callerRet, u32 a0)
{
    const u32* a = &a0;
    using namespace worldclient;
    const unsigned dw = slot == kChatSlot ? 4 : kSlots[slot].dw;
    const u32 n = ++gCalls[slot];
    if (gTracing && slot != kUpdate && slot != kSendQSize && slot != kSendQBytes && slot != kLinkSaturation)
        gTrace.Add(slot == kChatSlot ? "Chat" : kSlots[slot].name);
    if (n <= 3 || gLogEveryCall)
    {
        char line[512];
        int k = sprintf_s(line, "iclient %s#%u from %s:", slot == kChatSlot ? "Chat" : kSlots[slot].name, n,
                          Where(reinterpret_cast<const void*>(static_cast<uintptr_t>(callerRet))).c_str());
        for (unsigned i = 0; i < dw && i < 12 && k > 0 && k < 480; ++i)
            k += sprintf_s(line + k, sizeof line - k, " %08X", a[i]);
        Logf("%s", line);
    }
    switch (slot)
    {
    case kStartup: return 1; // the session starts (the client's own answer, RPCLocal's slot 10)
    case kUpdate: return 1;
    case kSendQSize:
    case kSendQBytes: return 0;
    case kLoginResponse:
        gLoginStatus = *reinterpret_cast<const u8*>(static_cast<uintptr_t>(a[1]));
        InterlockedExchange(&gLoginSeen, 1);
        break;
    case kCharacterInfo: InterlockedExchange(&gCharInfoSeen, 1); break;
    case kCharSelectVerified: InterlockedExchange(&gSelectSeen, 1); break;
    case kSetStartRoom:
        gStartBase = a[1], gStartRoom = a[2];
        InterlockedExchange(&gStartRoomSeen, 1);
        break;
    case kSetCash: gCashSeen = static_cast<int>(a[1]); break;
    default: break;
    }
    return 0;
}

bool MakeClient()
{
    using namespace worldclient;
    auto* mem = static_cast<u8*>(VirtualAlloc(nullptr, 32 * (kSlotCount + 1), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!mem)
        return false;
    for (u32 i = 0; i <= kSlotCount; ++i)
    {
        u8* p = mem + 32 * i;
        const unsigned dw = i == kChatSlot ? 4 : kSlots[i].dw;
        p[0] = 0x68; // push imm32
        memcpy(p + 1, &i, 4);
        p[5] = 0xE8; // call rel32
        const i32 rel = static_cast<i32>(reinterpret_cast<uintptr_t>(&Dispatch) - reinterpret_cast<uintptr_t>(p + 10));
        memcpy(p + 6, &rel, 4);
        p[10] = 0x83, p[11] = 0xC4, p[12] = 0x04; // add esp, 4
        int k = 13;
        if (i == kLinkSaturation)
            p[k++] = 0xD9, p[k++] = 0xEE; // fldz
        if (dw)
        {
            const u16 bytes = static_cast<u16>(dw * 4);
            p[k++] = 0xC2;
            memcpy(p + k, &bytes, 2);
        }
        else
            p[k] = 0xC3;
        if (i == kChatSlot)
            gChatVt[0] = p;
        else
            gClientVt[i] = p;
    }
    DWORD old = 0;
    return VirtualProtect(mem, 32 * (kSlotCount + 1), PAGE_EXECUTE_READ, &old) &&
           FlushInstructionCache(GetCurrentProcess(), mem, 32 * (kSlotCount + 1));
}
} // namespace

// Server.dll's Startup does LoadLibraryA(SStartupInfo.ModulePath) and calls both of these with no null test
// (Freelancer-Decomp src\Server\IServerImpl.cpp:2790-2800, retail 0x06D43340): this program is that module.
extern "C" __declspec(dllexport) void* __cdecl GetClientInterface() { return &gClient; }
extern "C" __declspec(dllexport) void* __cdecl GetChatClientInterface() { return &gChat; }

namespace
{
// ------------------------------------------------------------------------------------------------ the game's DLLs
#pragma pack(push, 1)
struct SStartupInfo // Freelancer-Decomp src\include\common_server_types.h:49 (0x214 bytes)
{
    char modulePath[0x104];
    char iniPath[0x104];
    u32 maxPlayers;
    u32 port;
    u8 allowPvp, allowNewPlayers, pad[2];
};
struct SLoginInfo // common_server_types.h:92 (0xC8 bytes)
{
    wchar_t account[40];
    u8 unused[0x50];
    wchar_t password[16];
    u32 createFlag;
    u32 pad;
};
#pragma pack(pop)
static_assert(sizeof(SStartupInfo) == 0x214, "SStartupInfo");
static_assert(sizeof(SLoginInfo) == 0xC8, "SLoginInfo");
struct CharacterId
{
    char file[0x200];
};
struct GoodBuyInfo // {base, 0, good, count}: the exe's SendGoodBuy 0x438220 (core\flexe.h)
{
    u32 base, zero, good, count;
};

// pub::Player::EnumerateCargo's sink: one virtual, called (good id by reference, count, item id) for every item NOT mounted
// (Server.dll 0x06D54D20 walks the list and skips +0x14 set; Freelancer-Decomp server_pub.cpp:4347-4373, common_server.h:145).
// The same call on both routes: no layout of the player record is read through it.
struct Cargo
{
    u32 id, good;
    int count;
};
struct CargoSink
{
    std::vector<Cargo> out;
    virtual void notify_cargo(const unsigned& good, int count, unsigned short id) { out.push_back({id, good, count}); }
};

struct Game
{
    HMODULE dacom = nullptr, dalib = nullptr, common = nullptr, server = nullptr, content = nullptr;
    bool(__cdecl* daStartup)(HWND, const char*) = nullptr;
    void(__cdecl* daOpenData)(const char*) = nullptr;
    bool(__cdecl* getUserDataPath)(char*) = nullptr;
    void(__cdecl* updateGlobalTime)(double) = nullptr;
    bool(__cdecl* singlePlayer)() = nullptr;
    const char* const* cargoBayHp = nullptr; // EquipDesc::CARGO_BAY_HP_NAME, a CacheString {char*}
    void*(__cdecl* getServerInterface)() = nullptr;
    int(__cdecl* inspectCash)(const unsigned&, int&) = nullptr;
    int(__cdecl* remainingHold)(const unsigned&, float&) = nullptr;
    int(__cdecl* getBase)(const unsigned&, unsigned&) = nullptr;
    int(__cdecl* getSystem)(const unsigned&, unsigned&) = nullptr;
    int(__cdecl* getRank)(const unsigned&, int&) = nullptr;
    int(__cdecl* getPrice)(unsigned, unsigned, float&) = nullptr;
    int(__cdecl* enumerateCargo)(const unsigned&, CargoSink&) = nullptr;
    int(__cdecl* numForSale)(unsigned, int*) = nullptr;
    int(__cdecl* forSale)(unsigned, unsigned* const, int*) = nullptr;
    int(__cdecl* isCommodity)(const unsigned&, bool&) = nullptr;
    void*(__cdecl* getEquipment)(unsigned) = nullptr;
    unsigned(__cdecl* createId)(const char*) = nullptr;
    const u8* players = nullptr; // Server's PlayerDB `Players`
    void* srv = nullptr;         // IServer*
} G;
constexpr unsigned kClient = 1; // the single-player client id (docs\game\multiplayer.md:240, docs\game\hud.md:131)

template <class T> bool Need(HMODULE m, const char* name, T& out)
{
    out = reinterpret_cast<T>(R.getProcAddress(m, name));
    if (!out)
        printf("FAIL: export %s missing\n", name);
    return out != nullptr;
}

// IServer slots this program calls and their exports; iserver.h has the client requests, the rest are FLHookSDK
// FLCoreServer.h's order (Startup 0x24 .. ElapseTime 0x30, BaseEnter 0x8C, LocationEnter 0x94).
enum : u32
{
    kSrvStartup = 0x24,
    kSrvShutdown = 0x28,
    kSrvUpdate = 0x2C,
    kSrvElapse = 0x30,
    kSrvBaseEnter = 0x8C,
    kSrvLocationEnter = 0x94,
    kSrvBaseInfoRequest = 0x9C,
    kSrvLocationInfoRequest = 0xA0,
};
const iserver::SlotExport kMoreExports[] = {
    {kSrvStartup, "Startup", "?Startup@IServerImpl@@UAE_NABUSStartupInfo@@@Z"},
    {kSrvShutdown, "Shutdown", "?Shutdown@IServerImpl@@UAEXXZ"},
    {kSrvUpdate, "Update", "?Update@IServerImpl@@UAEHXZ"},
    {kSrvElapse, "ElapseTime", "?ElapseTime@IServerImpl@@UAEXM@Z"},
    {kSrvBaseEnter, "BaseEnter", "?BaseEnter@IServerImpl@@UAEXII@Z"},
    {kSrvLocationEnter, "LocationEnter", "?LocationEnter@IServerImpl@@UAEXII@Z"},
    {kSrvBaseInfoRequest, "BaseInfoRequest", "?BaseInfoRequest@IServerImpl@@UAEXII_N@Z"},
    {kSrvLocationInfoRequest, "LocationInfoRequest", "?LocationInfoRequest@IServerImpl@@UAEXII_N@Z"},
};
template <class F> F Slot(u32 off) { return reinterpret_cast<F>((*static_cast<void***>(G.srv))[off / 4]); }

void Row(const std::string& verb, const char* field, const std::string& value); // the diff script's rows (below)
// An export of `m` by its retail name; when route 2's module lacks that name, the one export of the same scope ("?Name@Class@@",
// another argument mangling) whose address is `at` (or, with no `at`, the first of that scope), its name in `alt`.
void* FindExport(HMODULE m, const char* mangled, void* at, std::string* alt)
{
    if (void* p = R.getProcAddress(m, mangled))
        return p;
    const char* scope = strstr(mangled, "@@");
    if (!gRebuilt || !m || mangled[0] != '?' || !scope)
        return nullptr;
    const std::string prefix(mangled, scope + 2 - mangled);
    auto* b = reinterpret_cast<const u8*>(m);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(b + reinterpret_cast<const IMAGE_DOS_HEADER*>(b)->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (!dir.VirtualAddress)
        return nullptr;
    const auto* ed = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(b + dir.VirtualAddress);
    const auto* names = reinterpret_cast<const DWORD*>(b + ed->AddressOfNames);
    const auto* ords = reinterpret_cast<const WORD*>(b + ed->AddressOfNameOrdinals);
    const auto* fns = reinterpret_cast<const DWORD*>(b + ed->AddressOfFunctions);
    for (DWORD i = 0; i < ed->NumberOfNames; ++i)
    {
        const char* n = reinterpret_cast<const char*>(b + names[i]);
        void* p = const_cast<u8*>(b + fns[ords[i]]);
        if (strncmp(n, prefix.c_str(), prefix.size()) == 0 && (!at || p == at))
        {
            if (alt)
                *alt = n;
            return p;
        }
    }
    return nullptr;
}

bool CheckSlots()
{
    void* vt = *static_cast<void**>(G.srv);
    void* want = R.getProcAddress(G.server, "??_7IServerImpl@@6BIServer@@@");
    if (vt != want)
        return printf("FAIL: the server object's vtable %p is not IServerImpl's export %p\n", vt, want), false;
    int n = 0;
    // each slot is its export; route 2 may export a slot under another mangling (a finding, its own row: the slot is still
    // the rebuild's function of that name and is called)
    auto one = [&](const iserver::SlotExport& e) {
        void* got = static_cast<void**>(vt)[e.offset / 4];
        std::string alt;
        void* exp = FindExport(G.server, e.mangled, got, &alt);
        Row("slots", e.method, !exp ? "(no export)" : alt.empty() ? "the retail name" : "exported as " + alt);
        if (!exp || got != exp)
        {
            printf("FAIL: IServer slot 0x%X %s = %p, its export %p\n", e.offset, e.method, got, exp);
            return false;
        }
        if (!alt.empty())
            printf("route 2: IServer slot 0x%X %s is exported as %s, not %s\n", e.offset, e.method, alt.c_str(), e.mangled);
        ++n;
        return true;
    };
    for (const auto& e : iserver::kExports)
        if (!one(e))
            return false;
    for (const auto& e : kMoreExports)
        if (!one(e))
            return false;
    printf("slots: %d IServer slots equal their exports\n", n);
    return true;
}

// ------------------------------------------------------------------------------------------------ the step and the reads
double gStepSec = 1.0 / 60.0;
u32 gSteps = 0;
// One frame of the single-player client: Timing::UpdateGlobalTime(dt), IServer Update, ElapseTime(dt)
// (Freelancer-Decomp src\freelancer\Client\client_frame_tick.cpp:195-235, server_connect.cpp TickLocalServer).
void Step()
{
    vclock::Step(gClock);
    InterlockedExchange(&gClockReads, 0);
    G.updateGlobalTime(gStepSec);
    Slot<int(__thiscall*)(void*)>(kSrvUpdate)(G.srv);
    Slot<void(__thiscall*)(void*, float)>(kSrvElapse)(G.srv, static_cast<float>(gStepSec));
    ++gSteps;
}
bool StepUntil(volatile LONG& flag, int maxSteps)
{
    for (int i = 0; i < maxSteps && !flag; ++i)
        Step();
    return flag != 0;
}

struct Item
{
    u32 id, arch;
    int count;
    float health;
    int mounted, mission;
    std::string hp;
};
// The player's equipment list as Server.dll keeps it: PlayerDB `Players` {slots, max}, slot (id - 1) x 0x418, valid when
// +0x348 is set, the list at +0x278 (a VC6 std::list: head at +4, a node {next, prev, EquipDesc}). Read off
// pub::Player::EnumerateCargo's own walk (Server.dll 0x06D54D20, HDE 0.7.1): node +0xA id, +0xC arch, +0x14 mounted,
// +0x1C count; EquipDesc's other fields as FLHookSDK's: +0x10 hardpoint (CacheString), +0x18 health, +0x20 mission.
// Read only: no STL object of the VC6 runtime is made, copied or freed here.
std::vector<Item> Items()
{
    std::vector<Item> out;
    const u8* slots = *reinterpret_cast<const u8* const*>(G.players);
    const u32 maxp = *reinterpret_cast<const u32*>(G.players + 4);
    if (!slots || kClient - 1 >= maxp)
        return out;
    const u8* slot = slots + (kClient - 1) * 0x418;
    if (!*reinterpret_cast<const u32*>(slot + 0x348))
        return out;
    const u8* head = *reinterpret_cast<const u8* const*>(slot + 0x278 + 4);
    int guard = 0;
    for (const u8* n = *reinterpret_cast<const u8* const*>(head); n && n != head && guard < 4096; n = *reinterpret_cast<const u8* const*>(n), ++guard)
    {
        Item it;
        it.id = *reinterpret_cast<const u16*>(n + 0xA);
        it.arch = *reinterpret_cast<const u32*>(n + 0xC);
        const char* hp = *reinterpret_cast<const char* const*>(n + 0x10);
        it.hp = hp ? hp : "";
        it.mounted = n[0x14] != 0;
        it.health = *reinterpret_cast<const float*>(n + 0x18);
        it.count = *reinterpret_cast<const int*>(n + 0x1C);
        it.mission = n[0x20] != 0;
        out.push_back(it);
    }
    return out;
}
std::string ItemLine(const Item& it)
{
    char b[256];
    sprintf_s(b, "  item id=%u arch=0x%08X count=%d health=%.4f mounted=%d mission=%d hp=%s", it.id, it.arch, it.count, it.health,
              it.mounted, it.mission, it.hp.c_str());
    return b;
}
struct State
{
    int cash = -1, rank = -1;
    float holdLeft = -1;
    unsigned base = 0, system = 0;
    std::vector<Item> items; // route 1 only: read at the install's offsets (route 2's record has its own layout)
    std::vector<Cargo> cargo;
    int rc[6] = {};
};
State Read()
{
    State s;
    s.rc[0] = G.inspectCash(kClient, s.cash);
    s.rc[1] = G.getRank(kClient, s.rank);
    s.rc[2] = G.remainingHold(kClient, s.holdLeft);
    s.rc[3] = G.getBase(kClient, s.base);
    s.rc[4] = G.getSystem(kClient, s.system);
    CargoSink sink;
    s.rc[5] = G.enumerateCargo(kClient, sink);
    s.cargo = sink.out;
    std::sort(s.cargo.begin(), s.cargo.end(), [](const Cargo& a, const Cargo& b) { return a.id < b.id; });
    if (!gRebuilt)
        s.items = Items();
    return s;
}
// The golden run's line, with what is not the DLLs' marked: level and standing are the exe's (the window's MGI and the
// client's reputation copy), the stock is the exe's own copy of the market (docs\game\bases.md:318: the window lowers it);
// the hold is printed as what is left (pub::Player::GetRemainingHoldSize), the golden's as used/capacity.
void Print(const char* tag, const State& s)
{
    printf("%s step=%u cash=%d rank=%d level=(exe) standing=(exe) hold_left=%.0f stock=(exe) base=0x%08x system=0x%08x\n", tag, gSteps,
           s.cash, s.rank, s.holdLeft, s.base, s.system);
    for (const Item& it : s.items)
        printf("%s\n", ItemLine(it).c_str());
    for (const Cargo& c : s.cargo)
        printf("  cargo id=%u good=0x%08X count=%d\n", c.id, c.good, c.count);
}
// Route 1: the export's cargo (EnumerateCargo) against the list read at the install's offsets, item by item (every unmounted
// item, its id, arch = good and count). true when they agree; route 2 has no list to hold it against.
bool CargoAgrees(const State& s)
{
    if (gRebuilt)
        return true;
    std::vector<Cargo> list;
    for (const Item& it : s.items)
        if (!it.mounted)
            list.push_back({it.id, it.arch, it.count});
    std::sort(list.begin(), list.end(), [](const Cargo& a, const Cargo& b) { return a.id < b.id; });
    bool same = list.size() == s.cargo.size();
    for (size_t i = 0; same && i < list.size(); ++i)
        same = list[i].id == s.cargo[i].id && list[i].good == s.cargo[i].good && list[i].count == s.cargo[i].count;
    if (!same)
        printf("DIFFER the cargo export (%u items) and the list at the install's offsets (%u unmounted)\n", static_cast<unsigned>(s.cargo.size()),
               static_cast<unsigned>(list.size()));
    return same;
}

// --expect <file>:<from>-<to>: the golden lines. The last "frame=" line in the range gives cash, rank and the hold; the
// "  item " lines after it are compared character for character with this program's own lines of the same id.
bool Expect(const std::string& spec, const State& s)
{
    const size_t colon = spec.rfind(':'), dash = spec.rfind('-');
    if (colon == std::string::npos || dash == std::string::npos || dash < colon)
        return printf("FAIL: --expect wants <file>:<from>-<to>\n"), false;
    const std::string file = spec.substr(0, colon);
    const int from = atoi(spec.c_str() + colon + 1), to = atoi(spec.c_str() + dash + 1);
    FILE* f = nullptr;
    if (fopen_s(&f, file.c_str(), "rb") || !f)
        return printf("FAIL: cannot read %s\n", file.c_str()), false;
    std::vector<std::string> lines;
    char buf[1024];
    for (int ln = 1; fgets(buf, sizeof buf, f); ++ln)
        if (ln >= from && ln <= to)
        {
            std::string l = buf;
            while (!l.empty() && (l.back() == '\n' || l.back() == '\r'))
                l.pop_back();
            lines.push_back(l);
        }
    fclose(f);
    size_t frame = std::string::npos;
    for (size_t i = 0; i < lines.size(); ++i)
        if (lines[i].compare(0, 6, "frame=") == 0)
            frame = i;
    if (frame == std::string::npos)
        return printf("FAIL: no frame= line in %s\n", spec.c_str()), false;
    int bad = 0, items = 0;
    const std::string& fl = lines[frame];
    const int cash = atoi(fl.c_str() + fl.find("cash=") + 5), rank = atoi(fl.c_str() + fl.find("rank=") + 5);
    const size_t h = fl.find("hold=");
    const int used = atoi(fl.c_str() + h + 5), cap = atoi(fl.c_str() + fl.find('/', h) + 1);
    if (s.cash != cash)
        ++bad, printf("  DIFFER cash: golden %d, world %d\n", cash, s.cash);
    if (s.rank != rank)
        ++bad, printf("  DIFFER rank: golden %d, world %d\n", rank, s.rank);
    if (static_cast<int>(s.holdLeft + 0.5f) != cap - used)
        ++bad, printf("  DIFFER hold: golden %d/%d (left %d), world left %.2f\n", used, cap, cap - used, s.holdLeft);
    for (size_t i = frame + 1; i < lines.size(); ++i)
    {
        if (lines[i].compare(0, 10, "  item id=") != 0)
            break;
        ++items;
        const u32 id = static_cast<u32>(atoi(lines[i].c_str() + 10));
        std::string mine = "(missing)";
        for (const Item& it : s.items)
            if (it.id == id)
                mine = ItemLine(it);
        if (mine != lines[i])
            ++bad, printf("  DIFFER item %u:\n    golden %s\n    world  %s\n", id, lines[i].c_str(), mine.c_str());
    }
    printf("%s %s: cash, rank, hold and %d item lines against the golden: %s\n", bad ? "DIFFER" : "EQUAL", spec.c_str(), items,
           bad ? "differ" : "equal");
    return bad == 0;
}

// ------------------------------------------------------------------------------------------------ the purchase (S6)
long long gQpf = 1;
long long Now()
{
    LARGE_INTEGER c;
    R.qpc(&c); // the real counter: the world's timing is wall time, its game time the virtual clock
    return c.QuadPart;
}
double Us(long long a, long long b) { return static_cast<double>(b - a) * 1e6 / static_cast<double>(gQpf); }

// A purchase as the dealer window makes it (docs\game\bases.md:318-322, Freelancer.exe 0x47EAB0): GFGoodBuy {base, 0, good,
// count}, ReqAddItem (the cargo bay's hardpoint, unmounted, as SendAddCargo 0x4C4230; or a hardpoint the CALLER names,
// mounted, as 0x4C41D0: the exe picks it with 0x585F20, which is not here), ReqChangeCash(-price x count). The price is the
// server's market (pub::Market::GetPrice). Nothing is refused here: the refusals are the window's (bases.md:333-345).
struct Buy
{
    int paid = 0;
    float price = 0;
    double us = 0;
    int rc = 0; // GetPrice's
};
Buy Purchase(u32 good, int count, const char* mountHp)
{
    Buy b;
    unsigned base = 0;
    G.getBase(kClient, base);
    const int pr = b.rc = G.getPrice(base, good, b.price);
    b.paid = static_cast<int>(b.price * static_cast<float>(count));
    const GoodBuyInfo info{base, 0, good, static_cast<u32>(count)};
    const char* hp = mountHp ? mountHp : *G.cargoBayHp;
    const long long t0 = Now();
    Slot<void(__thiscall*)(void*, const GoodBuyInfo&, unsigned)>(iserver::kGFGoodBuy)(G.srv, info, kClient);
    Slot<void(__thiscall*)(void*, unsigned, const char*, int, float, bool, unsigned)>(iserver::kReqAddItem)(G.srv, good, hp, count, 1.0f,
                                                                                                          mountHp != nullptr, kClient);
    Slot<void(__thiscall*)(void*, int, unsigned)>(iserver::kReqChangeCash)(G.srv, -b.paid, kClient);
    b.us = Us(t0, Now());
    Logf("buy good 0x%08X x%d at base 0x%08X: price %.2f (GetPrice %d) paid %d hp %s mounted %d, %.1f us", good, count, base, b.price, pr,
         b.paid, hp, mountHp != nullptr, b.us);
    return b;
}

// A sale as the dealer window makes it (docs\game\bases.md:325-332, Freelancer.exe 0x47EEA0): SendCashAdd(credit) =
// ReqChangeCash(+credit), SendGoodSell (flexe.h 0x438270) = GFGoodSell {base, good, count}, SendRemoveItem(id, count) =
// ReqRemoveItem. The credit is the full price: an item bought in the same opening of the window (or a commodity) sells at
// ftol(price x count) (bases.md:327-332); what the window would refuse (mission cargo, an engine) is the caller's to avoid.
struct GoodSellInfo
{
    u32 base, good, count;
};
struct Sale
{
    int credit = 0, rc = 0;
    float price = 0;
    double us = 0;
};
Sale SellItem(u32 good, u32 id, int count)
{
    Sale s;
    unsigned base = 0;
    G.getBase(kClient, base);
    s.rc = G.getPrice(base, good, s.price);
    s.credit = static_cast<int>(s.price * static_cast<float>(count));
    const GoodSellInfo info{base, good, static_cast<u32>(count)};
    const long long t0 = Now();
    Slot<void(__thiscall*)(void*, int, unsigned)>(iserver::kReqChangeCash)(G.srv, s.credit, kClient);
    Slot<void(__thiscall*)(void*, const GoodSellInfo&, unsigned)>(iserver::kGFGoodSell)(G.srv, info, kClient);
    Slot<void(__thiscall*)(void*, unsigned short, int, unsigned)>(iserver::kReqRemoveItem)(G.srv, static_cast<unsigned short>(id), count, kClient);
    s.us = Us(t0, Now());
    Logf("sell good 0x%08X id %u x%d at base 0x%08X: price %.2f (GetPrice %d) credit %d, %.1f us", good, id, count, base, s.price, s.rc, s.credit,
         s.us);
    return s;
}

struct Args
{
    std::string mode, install, world, root, script = "golden", save, expect, expect2, hp;
    std::string dlls, goodsIn, goodsOut, map; // route 2's folder; the diff script's goods lists (route 1 writes, route 2 reads)
    std::string spFrom;                       // keep only the [Initial SP DLLs] found in this folder (WriteFreelancerIni)
    int buys = 100, n = 8, steps = 600;
    u32 good = 0;
};
std::string DataPath(const std::string& ini);

// ------------------------------------------------------------------------------------------------ the diff script (R2-1)
// What each verb leaves behind, as rows for `flworld diff` (diffrows.h): the same verbs on route 1 and route 2, every value a
// DLL's own answer through its exports (no address, no wall time). Timings go out as "S\t" lines, never compared.
bool gDiffRows = false;
std::string Hex(u32 v)
{
    char b[16];
    sprintf_s(b, "0x%08X", v);
    return b;
}
std::string F2(float v)
{
    char b[48];
    sprintf_s(b, "%.2f", v);
    return b;
}
void Row(const std::string& verb, const char* field, const std::string& value)
{
    if (gDiffRows)
        printf("D\t%s\t%s\t%s\n", verb.c_str(), field, value.c_str());
}
std::string CargoText(const std::vector<Cargo>& c)
{
    std::string t;
    for (const Cargo& x : c)
        t += (t.empty() ? "" : " ") + std::to_string(x.id) + ":" + Hex(x.good) + "x" + std::to_string(x.count);
    return t.empty() ? "(empty)" : t;
}
void Rows(const std::string& verb, const State& s)
{
    Row(verb, "cash", std::to_string(s.cash));
    Row(verb, "rank", std::to_string(s.rank));
    Row(verb, "hold_left", F2(s.holdLeft));
    Row(verb, "base", Hex(s.base));
    Row(verb, "system", Hex(s.system));
    Row(verb, "cargo", CargoText(s.cargo));
    char rc[96];
    sprintf_s(rc, "%d %d %d %d %d %d", s.rc[0], s.rc[1], s.rc[2], s.rc[3], s.rc[4], s.rc[5]);
    Row(verb, "rc", rc);
}
std::string IdList(const std::vector<u32>& v)
{
    std::string t;
    for (u32 x : v)
        t += (t.empty() ? "" : " ") + Hex(x);
    return t.empty() ? "(none)" : t;
}

// pub::Market's goods for sale at a base (sorted), the count it gives first and the call's answer.
std::vector<u32> ForSale(u32 base, int& rc, int& num)
{
    num = 0;
    G.numForSale(base, &num);
    std::vector<u32> v(static_cast<size_t>(num > 0 ? num : 0) + 64, 0);
    int cap = static_cast<int>(v.size());
    rc = G.forSale(base, v.data(), &cap);
    v.resize(cap > 0 && cap <= static_cast<int>(v.size()) ? static_cast<size_t>(cap) : 0);
    std::sort(v.begin(), v.end());
    return v;
}

// The goods lists of route 1, by base, for route 2 to walk the same goods: "<base> <good> <good> ..." in hex, a line each.
std::map<u32, std::vector<u32>> ReadGoods(const std::string& path)
{
    std::map<u32, std::vector<u32>> m;
    FILE* f = nullptr;
    if (path.empty() || fopen_s(&f, path.c_str(), "rb") || !f)
        return m;
    char line[65536];
    while (fgets(line, sizeof line, f))
    {
        char* p = line;
        char* e = nullptr;
        const u32 base = static_cast<u32>(strtoul(p, &e, 16));
        if (e == p)
            continue;
        std::vector<u32>& v = m[base];
        for (p = e;;)
        {
            const u32 g = static_cast<u32>(strtoul(p, &e, 16));
            if (e == p)
                break;
            v.push_back(g), p = e;
        }
    }
    fclose(f);
    return m;
}
bool WriteGoods(const std::string& path, const std::map<u32, std::vector<u32>>& m)
{
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "wb") || !f)
        return false;
    for (const auto& kv : m)
    {
        fprintf(f, "%08X", kv.first);
        for (u32 g : kv.second)
            fprintf(f, " %08X", g);
        fprintf(f, "\n");
    }
    fclose(f);
    return true;
}

// The install's data files of one [Data] key of freelancer.ini (universe, markets), full, in their order.
std::vector<std::string> DataFiles(const char* key)
{
    std::vector<std::string> out;
    const std::string data = DataPath(gExeDir + "\\freelancer.ini");
    FILE* f = nullptr;
    if (data.empty() || fopen_s(&f, (gExeDir + "\\freelancer.ini").c_str(), "rb") || !f)
        return out;
    const std::string root = data.find(':') != std::string::npos ? data : gExeDir + "\\" + data;
    char line[1024];
    bool inData = false;
    while (fgets(line, sizeof line, f))
    {
        std::string l = line;
        const size_t c = l.find(';');
        if (c != std::string::npos)
            l.erase(c);
        l.erase(l.find_last_not_of("\r\n \t") + 1);
        l.erase(0, l.find_first_not_of(" \t"));
        if (!l.empty() && l[0] == '[')
        {
            inData = _stricmp(l.c_str(), "[Data]") == 0;
            continue;
        }
        const size_t eq = l.find('=');
        if (!inData || eq == std::string::npos)
            continue;
        std::string k = l.substr(0, eq), v = l.substr(eq + 1);
        k.erase(k.find_last_not_of(" \t") + 1);
        v.erase(0, v.find_first_not_of(" \t"));
        if (_stricmp(k.c_str(), key) == 0 && !v.empty())
            out.push_back(FullA((root + "\\" + v).c_str()));
    }
    fclose(f);
    return out;
}

// The goods a base's market data names ([BaseGood] base, MarketGood = nickname, level, rep, min, max, type, price): good
// id by the world's own CreateID, and the type (0 sold and bought, 1 bought only, 2 sold only: the values Server.dll's own
// filters test, .text:06D12EC4 / 06D12E24 as quoted in Freelancer-Decomp common_goods.h:1410-1433; read the same way by
// Common's BaseDataList::load_market_data, common_basedata.cpp:392-493). In the files' order.
std::vector<std::pair<u32, int>> MarketData(const std::string& baseNick)
{
    std::vector<std::pair<u32, int>> out;
    for (const std::string& file : DataFiles("markets"))
    {
        FILE* f = nullptr;
        if (fopen_s(&f, file.c_str(), "rb") || !f)
            continue;
        char line[1024];
        bool mine = false;
        while (fgets(line, sizeof line, f))
        {
            std::string l = line;
            const size_t c = l.find(';');
            if (c != std::string::npos)
                l.erase(c);
            l.erase(l.find_last_not_of("\r\n \t") + 1);
            l.erase(0, l.find_first_not_of(" \t"));
            if (!l.empty() && l[0] == '[')
            {
                mine = false;
                continue;
            }
            const size_t eq = l.find('=');
            if (eq == std::string::npos)
                continue;
            std::string k = l.substr(0, eq), v = l.substr(eq + 1);
            k.erase(k.find_last_not_of(" \t") + 1);
            v.erase(0, v.find_first_not_of(" \t"));
            if (_stricmp(k.c_str(), "base") == 0)
                mine = _stricmp(v.c_str(), baseNick.c_str()) == 0;
            else if (mine && _stricmp(k.c_str(), "MarketGood") == 0)
            {
                std::vector<std::string> p;
                for (size_t a = 0;;)
                {
                    const size_t b = v.find(',', a);
                    std::string s = v.substr(a, b == std::string::npos ? std::string::npos : b - a);
                    s.erase(0, s.find_first_not_of(" \t"));
                    s.erase(s.find_last_not_of(" \t") + 1);
                    p.push_back(s);
                    if (b == std::string::npos)
                        break;
                    a = b + 1;
                }
                if (p.size() >= 6 && !p[0].empty())
                    out.push_back({G.createId(p[0].c_str()), atoi(p[5].c_str())});
            }
        }
        fclose(f);
    }
    return out;
}

// The bases of a system, from the install's universe.ini ([Base] nickname, system), each id by the world's own CreateID.
std::vector<std::pair<std::string, u32>> SystemBases(u32 system, std::string& sysName)
{
    std::vector<std::pair<std::string, u32>> out;
    const std::vector<std::string> unis = DataFiles("universe");
    FILE* f = nullptr;
    if (unis.empty() || fopen_s(&f, unis[0].c_str(), "rb") || !f)
        return out;
    char line[1024];
    std::string nick, sys;
    bool inBase = false;
    auto flush = [&]() {
        if (inBase && !nick.empty() && !sys.empty() && G.createId(sys.c_str()) == system)
            out.push_back({nick, G.createId(nick.c_str())}), sysName = sys;
        nick.clear(), sys.clear();
    };
    while (fgets(line, sizeof line, f))
    {
        std::string l = line;
        l.erase(l.find_last_not_of("\r\n \t") + 1);
        l.erase(0, l.find_first_not_of(" \t"));
        if (!l.empty() && l[0] == '[')
        {
            flush();
            inBase = _stricmp(l.c_str(), "[Base]") == 0;
            continue;
        }
        const size_t eq = l.find('=');
        if (!inBase || eq == std::string::npos)
            continue;
        std::string k = l.substr(0, eq), v = l.substr(eq + 1);
        k.erase(k.find_last_not_of(" \t") + 1);
        const size_t c = v.find(';');
        if (c != std::string::npos)
            v.erase(c);
        v.erase(0, v.find_first_not_of(" \t"));
        v.erase(v.find_last_not_of(" \t") + 1);
        if (_stricmp(k.c_str(), "nickname") == 0)
            nick = v;
        else if (_stricmp(k.c_str(), "system") == 0)
            sys = v;
    }
    flush();
    fclose(f);
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    return out;
}

// The functions behind each verb, by their exports: for a divergence, `flworld diff` names them (route 1: the retail map's
// name at that address, research\ghidra\export\current; route 2: the rebuild's source line, from its PDB). "families" is the
// verb families they serve, a field's reader as "#<field>".
struct Fn
{
    const char* families;
    bool common; // Common.dll's (else Server.dll's)
    const char* mangled;
};
const Fn kFns[] = {
    {"start load", false, "?Startup@IServerImpl@@UAE_NABUSStartupInfo@@@Z"},
    {"start load", false, "?Login@IServerImpl@@UAEXABUSLoginInfo@@I@Z"},
    {"start load", false, "?CharacterSelect@IServerImpl@@UAEXABUCHARACTER_ID@@I@Z"},
    {"start load", false, "?BaseEnter@IServerImpl@@UAEXII@Z"},
    {"start load", false, "?BaseInfoRequest@IServerImpl@@UAEXII_N@Z"},
    {"load", false, "?LocationEnter@IServerImpl@@UAEXII@Z"},
    {"golden mount buy", false, "?GFGoodBuy@IServerImpl@@UAEXABUSGFGoodBuyInfo@@I@Z"},
    {"golden mount buy", false, "?ReqAddItem@IServerImpl@@UAEXIPBDHM_NI@Z"},
    {"golden mount buy sell", false, "?ReqChangeCash@IServerImpl@@UAEXHI@Z"},
    {"golden mount buy sell price #price", false, "?GetPrice@Market@pub@@YAHIIAAM@Z"},
    {"sell", false, "?GFGoodSell@IServerImpl@@UAEXABUSGFGoodSellInfo@@I@Z"},
    {"sell", false, "?ReqRemoveItem@IServerImpl@@UAEXGHI@Z"},
    {"steps", false, "?Update@IServerImpl@@UAEHXZ"},
    {"steps", false, "?ElapseTime@IServerImpl@@UAEXM@Z"},
    {"steps", true, "?UpdateGlobalTime@Timing@@YAXN@Z"},
    {"market price", false, "?GetCommoditiesForSale@Market@pub@@YAHIQAIPAH@Z"},
    {"market price", false, "?GetNumCommoditiesForSale@Market@pub@@YAHIPAH@Z"},
    {"skip", false, "?IsCommodity@pub@@YAHABIAA_N@Z"},
    {"skip", true, "?GetEquipment@Archetype@@YAPAUEquipment@1@I@Z"},
    {"bases", true, "?CreateID@@YAIPBD@Z"},
    {"#cash", false, "?InspectCash@Player@pub@@YAHABIAAH@Z"},
    {"#rank", false, "?GetRank@Player@pub@@YAHABIAAH@Z"},
    {"#hold_left", false, "?GetRemainingHoldSize@Player@pub@@YAHABIAAM@Z"},
    {"#base", false, "?GetBase@Player@pub@@YAHABIAAI@Z"},
    {"#system", false, "?GetSystem@Player@pub@@YAHABIAAI@Z"},
    {"#cargo", false, "?EnumerateCargo@Player@pub@@YAHABIAAUCargoEnumerator@2@@Z"},
};

// "F\t<mangled>\t<module>\t<rva>\t<source line or ->": each function of kFns where this world has it; route 2's source line
// from the rebuild's PDB beside its DLL (dbghelp, the system's, loaded here at the end of the run, read only).
typedef BOOL(WINAPI* SymInitializeFn)(HANDLE, PCSTR, BOOL);
typedef DWORD(WINAPI* SymSetOptionsFn)(DWORD);
typedef DWORD64(WINAPI* SymLoadModuleExFn)(HANDLE, HANDLE, PCSTR, PCSTR, DWORD64, DWORD, void*, DWORD);
struct LineInfo64 // IMAGEHLP_LINE64
{
    DWORD size;
    PVOID key;
    DWORD line;
    PCHAR file;
    DWORD64 address;
};
typedef BOOL(WINAPI* SymGetLineFromAddr64Fn)(HANDLE, DWORD64, PDWORD, LineInfo64*);
void PrintFunctions()
{
    SymGetLineFromAddr64Fn lineOf = nullptr;
    HANDLE me = GetCurrentProcess();
    if (gRebuilt)
        if (HMODULE dh = LoadLibraryW(L"dbghelp.dll"))
        {
            auto init = reinterpret_cast<SymInitializeFn>(GetProcAddress(dh, "SymInitialize"));
            auto opts = reinterpret_cast<SymSetOptionsFn>(GetProcAddress(dh, "SymSetOptions"));
            auto load = reinterpret_cast<SymLoadModuleExFn>(GetProcAddress(dh, "SymLoadModuleEx"));
            lineOf = reinterpret_cast<SymGetLineFromAddr64Fn>(GetProcAddress(dh, "SymGetLineFromAddr64"));
            if (init && opts && load && lineOf && init(me, gDlls.c_str(), FALSE))
            {
                opts(0x00000010 /* SYMOPT_LOAD_LINES */ | 0x00000200 /* SYMOPT_FAIL_CRITICAL_ERRORS */);
                for (HMODULE m : {G.server, G.common})
                {
                    char path[MAX_PATH];
                    GetModuleFileNameA(m, path, MAX_PATH);
                    load(me, nullptr, path, nullptr, reinterpret_cast<DWORD64>(m), 0, nullptr, 0);
                }
            }
            else
                lineOf = nullptr;
        }
    std::vector<Fn> all(std::begin(kFns), std::end(kFns));
    for (const auto& e : iserver::kExports) // every IServer slot (the "slots" rows)
        all.push_back({"slots", false, e.mangled});
    for (const auto& e : kMoreExports)
        all.push_back({"slots", false, e.mangled});
    for (const Fn& f : all)
    {
        HMODULE m = f.common ? G.common : G.server;
        void* p = FindExport(m, f.mangled, nullptr, nullptr);
        if (!p)
        {
            printf("F\t%s\t%s\t-\t-\n", f.mangled, f.common ? "common" : "server");
            continue;
        }
        std::string src = "-";
        LineInfo64 li{sizeof li};
        DWORD disp = 0;
        if (lineOf && lineOf(me, reinterpret_cast<DWORD64>(p), &disp, &li) && li.file)
            src = std::string(li.file) + ":" + std::to_string(li.line);
        printf("F\t%s\t%s\t0x%X\t%s\n", f.mangled, f.common ? "common" : "server",
               static_cast<unsigned>(reinterpret_cast<uintptr_t>(p) - reinterpret_cast<uintptr_t>(m)), src.c_str());
    }
}

// The script: SaveC701 is loaded and docked (the "start" and "load" rows); then the golden water + battery purchases, the
// golden mount, N steps docked, the docked base's market, every good it sells bought 1 and sold 1 (route 1's list; ships and
// anything that is neither a commodity nor equipment skipped, each named), and every base of the save's system priced.
int DiffScript(const Args& a, const State& s0)
{
    int fails = 0;
    double buyUs = 0, sellUs = 0, stepUs = 0;
    int buys = 0, sells = 0;
    const long long t0 = Now();
    auto verbState = [&](const std::string& verb) {
        Step(), Step();
        const State s = Read();
        Rows(verb, s);
        gTracing = false;
        Row(verb, "client", gTrace.Take());
        return s;
    };
    // the golden purchases (dealprobe_20261112_1955 s2_buy_direct.txt / s2_buy_direct_battery.txt) and the golden mount
    // (s3_window_buy_sell_same.txt: a Lavablade Mk I on HpWeapon03)
    struct G1
    {
        const char* verb;
        u32 good;
        const char* hp;
    };
    for (const G1& g : {G1{"golden:water", 0x96F89B89u, nullptr}, G1{"golden:battery", 0x9ABD100Au, nullptr}, G1{"mount:lavablade@HpWeapon03", 0x9FE255CAu, "HpWeapon03"}})
    {
        gTracing = true;
        const Buy b = Purchase(g.good, 1, g.hp);
        Row(g.verb, "price", F2(b.price) + " rc " + std::to_string(b.rc));
        Row(g.verb, "paid", std::to_string(b.paid));
        verbState(g.verb);
    }
    // N steps docked
    {
        const std::string verb = "steps:" + std::to_string(a.steps);
        gTracing = true;
        const long long t = Now();
        for (int i = 0; i < a.steps; ++i)
            Step();
        stepUs = a.steps ? Us(t, Now()) / a.steps : 0;
        const State s = Read();
        Rows(verb, s);
        gTracing = false;
        Row(verb, "client", gTrace.Take());
    }
    // the bases of the save's system, the docked base's market (the DLL's commodities for sale, and every good its market data
    // sells), then every base of the system priced: each good of its market data and of the DLL's list
    unsigned base = 0;
    G.getBase(kClient, base);
    std::map<u32, std::vector<u32>> mine, truth = ReadGoods(a.goodsIn); // key 0: the docked base's goods to buy and sell
    std::string sysName, baseNick;
    const auto bases = SystemBases(s0.system, sysName);
    {
        const std::string verb = "bases:" + Hex(s0.system);
        std::string t;
        for (const auto& b : bases)
        {
            t += (t.empty() ? "" : " ") + b.first + "=" + Hex(b.second);
            if (b.second == base)
                baseNick = b.first;
        }
        Row(verb, "system", sysName.empty() ? "(none found)" : sysName);
        Row(verb, "bases", t.empty() ? "(none)" : t);
    }
    {
        int rc = 0, num = 0;
        const std::vector<u32> forSale = ForSale(base, rc, num);
        std::vector<u32> sold;
        for (const auto& g : MarketData(baseNick))
            if (g.second == 0 || g.second == 2)
                sold.push_back(g.first);
        mine[0] = sold;
        const std::string verb = "market:" + (baseNick.empty() ? Hex(base) : baseNick);
        Row(verb, "rc", std::to_string(rc));
        Row(verb, "count", std::to_string(num));
        Row(verb, "commodities_for_sale", IdList(forSale));
        Row(verb, "data_sold", std::to_string(sold.size()) + ": " + IdList(sold));
    }
    for (const auto& b : bases)
    {
        int rc = 0, num = 0;
        std::vector<u32> goods = ForSale(b.second, rc, num);
        const std::string verb = "price:" + b.first;
        Row(verb, "rc", std::to_string(rc));
        Row(verb, "commodities_for_sale", IdList(goods));
        for (const auto& g : MarketData(b.first))
            goods.push_back(g.first);
        std::sort(goods.begin(), goods.end());
        goods.erase(std::unique(goods.begin(), goods.end()), goods.end());
        mine[b.second] = goods;
        for (u32 g : truth.count(b.second) ? truth[b.second] : goods)
        {
            float p = 0;
            const int prc = G.getPrice(b.second, g, p);
            Row(verb, Hex(g).c_str(), F2(p) + " rc " + std::to_string(prc));
        }
    }
    if (!a.goodsOut.empty() && !WriteGoods(a.goodsOut, mine))
        printf("FAIL: cannot write %s\n", a.goodsOut.c_str()), ++fails;
    // every good the docked base sells: bought 1, then sold 1 (route 1's list when given)
    const std::vector<u32>& goods = truth.count(0) ? truth[0] : mine[0];
    int skipped = 0;
    for (u32 g : goods)
    {
        bool commodity = false;
        const int crc = G.isCommodity(g, commodity);
        const bool equipment = G.getEquipment(g) != nullptr;
        if (!commodity && !equipment)
        {
            ++skipped;
            Row("skip:" + Hex(g), "kind", "neither a commodity nor equipment (a ship's package): not bought, rc " + std::to_string(crc));
            continue;
        }
        const State before = Read();
        const std::string bv = "buy:" + Hex(g);
        gTracing = true;
        const Buy b = Purchase(g, 1, nullptr);
        buyUs += b.us, ++buys;
        Row(bv, "kind", commodity ? "commodity" : "equipment");
        Row(bv, "price", F2(b.price) + " rc " + std::to_string(b.rc));
        const State s1 = verbState(bv);
        // the item the purchase made or grew: a cargo item of that good whose count is not what it was
        u32 id = 0;
        for (const Cargo& c : s1.cargo)
            if (c.good == g)
            {
                int was = 0;
                for (const Cargo& p : before.cargo)
                    if (p.id == c.id)
                        was = p.count;
                if (c.count != was)
                    id = c.id;
            }
        const std::string sv = "sell:" + Hex(g);
        if (!id)
        {
            Row(sv, "id", "(no item of the good after the purchase: not sold)");
            continue;
        }
        gTracing = true;
        const Sale s = SellItem(g, id, 1);
        sellUs += s.us, ++sells;
        Row(sv, "credit", std::to_string(s.credit) + " rc " + std::to_string(s.rc));
        const State s2 = verbState(sv);
        Row(sv, "back_to_before", s2.cash == before.cash && CargoText(s2.cargo) == CargoText(before.cargo) && F2(s2.holdLeft) == F2(before.holdLeft)
                                      ? "yes"
                                      : "no");
    }
    printf("diff script: %u goods at 0x%08X (%d skipped), %d bought and %d sold, %u bases of %s priced\n", static_cast<unsigned>(goods.size()), base,
           skipped, buys, sells, static_cast<unsigned>(bases.size()), sysName.c_str());
    printf("S\tbuy_us_mean\t%.1f\nS\tsell_us_mean\t%.1f\nS\tstep_us_mean\t%.1f\nS\tscript_ms\t%.0f\n", buys ? buyUs / buys : 0, sells ? sellUs / sells : 0,
           stepUs, Us(t0, Now()) / 1000);
    PrintFunctions();
    return fails;
}

// ------------------------------------------------------------------------------------------------ the proofs around the run
// The real Documents folder's "My Games\Freelancer" tree (names, sizes, times) and the game's registry key, before and after:
// the run must leave both as they were.
void ListTree(const std::wstring& dir, std::string& out, int depth)
{
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do
    {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L".."))
            continue;
        char b[96];
        sprintf_s(b, " %lu:%lu:%lu:%lu|", fd.nFileSizeLow, fd.ftLastWriteTime.dwHighDateTime, fd.ftLastWriteTime.dwLowDateTime, fd.dwFileAttributes);
        out += Utf8(fd.cFileName) + b;
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && depth < 6)
            ListTree(dir + L"\\" + fd.cFileName, out, depth + 1);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}
std::string RealDocuments(std::string* where)
{
    char docs[MAX_PATH] = "";
    if (FAILED(R.shGetFolderPathA(nullptr, CSIDL_PERSONAL, nullptr, 0, docs))) // the real one: this program's own import
        return "(no Documents folder)";
    const std::string p = std::string(docs) + "\\My Games\\Freelancer";
    if (where)
        *where = p;
    std::string out;
    ListTree(Wide(p.c_str(), CP_ACP), out, 0);
    return out;
}
std::string RegistryStamp()
{
    std::string out;
    const char* keys[] = {"Software\\Microsoft\\Microsoft Games\\Freelancer", "Software\\Microsoft\\Microsoft Games\\Freelancer\\1.0"};
    for (const char* k : keys)
        for (HKEY root : {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE})
        {
            HKEY h = nullptr;
            FILETIME ft{};
            DWORD values = 0;
            if (RegOpenKeyExA(root, k, 0, KEY_READ | KEY_WOW64_32KEY, &h) == ERROR_SUCCESS)
            {
                RegQueryInfoKeyA(h, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, &values, nullptr, nullptr, nullptr, &ft);
                RegCloseKey(h);
                char b[96];
                sprintf_s(b, "%s:%lu:%lu:%lu|", root == HKEY_CURRENT_USER ? "HKCU" : "HKLM", values, ft.dwHighDateTime, ft.dwLowDateTime);
                out += b;
            }
            else
                out += "absent|";
        }
    return out;
}

// The machine's load: the busy share of every core since the last call, and how many Freelancer.exe run.
struct Load
{
    ULONGLONG idle = 0, total = 0;
};
std::string LoadCheck(Load& l)
{
    FILETIME i, k, u;
    GetSystemTimes(&i, &k, &u);
    auto q = [](FILETIME f) { return (static_cast<ULONGLONG>(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
    const ULONGLONG idle = q(i), total = q(k) + q(u);
    char b[128];
    const double busy = l.total && total > l.total ? 100.0 * (1.0 - static_cast<double>(idle - l.idle) / static_cast<double>(total - l.total)) : -1;
    l.idle = idle, l.total = total;
    int fl = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W pe{sizeof pe};
    for (BOOL ok = snap != INVALID_HANDLE_VALUE && Process32FirstW(snap, &pe); ok; ok = Process32NextW(snap, &pe))
        fl += _wcsicmp(pe.szExeFile, L"Freelancer.exe") == 0;
    if (snap != INVALID_HANDLE_VALUE)
        CloseHandle(snap);
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    sprintf_s(b, "cpu_busy=%s%.0f%% cores=%lu freelancer.exe=%d", busy < 0 ? "(first)" : "", busy < 0 ? 0 : busy, si.dwNumberOfProcessors, fl);
    return b;
}

bool MakeDirs(const std::string& p)
{
    std::wstring w = Wide(p.c_str(), CP_UTF8);
    for (size_t i = 3; i <= w.size(); ++i)
        if (i == w.size() || w[i] == L'\\')
        {
            const std::wstring part = w.substr(0, i);
            if (!CreateDirectoryW(part.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
                return false;
        }
    return true;
}

// The world's DACOM ini: the install's server list (EXE\dacomsrv.ini, FLServer's own: Freelancer-Decomp src\FLServer\
// FLServer.cpp:555) without the server add-ons the brief names (FLHook.dll, FLSharp.dll) and without the renderer ([System]
// DirectX8 and rp8.dll, whose d3d8.dll is dxwrapper's in an HD Edition install, loading ReShade: worldfs::DropIniLine), each
// dropped line logged.
bool WriteWorldIni(const std::string& out)
{
    FILE* in = nullptr;
    FILE* o = nullptr;
    if (fopen_s(&in, (gExeDir + "\\dacomsrv.ini").c_str(), "rb") || !in)
        return printf("FAIL: no %s\\dacomsrv.ini\n", gExeDir.c_str()), false;
    if (fopen_s(&o, out.c_str(), "wb") || !o)
        return fclose(in), printf("FAIL: cannot write %s\n", out.c_str()), false;
    char line[1024];
    std::string section;
    while (fgets(line, sizeof line, in))
    {
        std::string l = line, low;
        for (char c : l)
            low += static_cast<char>(tolower(static_cast<unsigned char>(c)));
        const size_t s = low.find_first_not_of(" \t");
        if (s != std::string::npos && low[s] == '[')
        {
            const size_t e = low.find(']', s);
            section = e == std::string::npos ? std::string() : low.substr(s + 1, e - s - 1);
        }
        if (worldfs::DropIniLine(section, l))
        {
            l.erase(l.find_last_not_of("\r\n") + 1);
            printf("ini: dropped [%s] \"%s\"\n", section.c_str(), l.c_str());
            continue;
        }
        // DACOM reads DllPath against the ini's own folder: the world's ini names the install's EXE folder in full (route 2:
        // the rebuild's folder, the same library list)
        if (s != std::string::npos && low.compare(s, 7, "dllpath") == 0)
        {
            const std::string v = l.substr(l.find('=') + 1);
            const std::string full =
                gRebuilt ? gDlls
                         : FullA((gExeDir + "\\" + v.substr(v.find_first_not_of(" \t"), v.find_last_not_of(" \t\r\n") - v.find_first_not_of(" \t") + 1)).c_str());
            fprintf(o, "DllPath = %s\\\r\n", full.c_str());
            printf("ini: DllPath = %s\\\n", full.c_str());
            continue;
        }
        fputs(line, o);
    }
    fclose(in);
    fclose(o);
    return true;
}

// The world's freelancer.ini (Server's SStartupInfo.iniPath): the install's, without the [Initial SP DLLs] / [Initial MP DLLs]
// "DLL =" lines whose file is not in `keep` (an add-on the rebuild has no build of: HDE's callsign.dll is the install's code,
// which never runs beside the rebuild's; route 2 drops it, and `flworld diff` drops it on route 1 too, so both run the same
// controllers). Each dropped line printed. The relative paths stay the working folder's (the install's EXE), as before.
bool WriteFreelancerIni(const std::string& out, const std::string& keep)
{
    FILE* in = nullptr;
    FILE* o = nullptr;
    if (fopen_s(&in, (gExeDir + "\\freelancer.ini").c_str(), "rb") || !in)
        return printf("FAIL: no %s\\freelancer.ini\n", gExeDir.c_str()), false;
    if (fopen_s(&o, out.c_str(), "wb") || !o)
        return fclose(in), printf("FAIL: cannot write %s\n", out.c_str()), false;
    char line[2048];
    bool dlls = false;
    while (fgets(line, sizeof line, in))
    {
        std::string l = line;
        const size_t s = l.find_first_not_of(" \t");
        if (s != std::string::npos && l[s] == '[')
            dlls = _strnicmp(l.c_str() + s, "[Initial SP DLLs]", 17) == 0 || _strnicmp(l.c_str() + s, "[Initial MP DLLs]", 17) == 0;
        else if (dlls && s != std::string::npos && _strnicmp(l.c_str() + s, "DLL", 3) == 0)
        {
            const size_t eq = l.find('='), comma = l.find(',');
            if (eq != std::string::npos && comma != std::string::npos && comma > eq)
            {
                std::string name = l.substr(eq + 1, comma - eq - 1);
                name.erase(0, name.find_first_not_of(" \t"));
                name.erase(name.find_last_not_of(" \t") + 1);
                if (GetFileAttributesW(Wide((keep + "\\" + name).c_str(), CP_UTF8).c_str()) == INVALID_FILE_ATTRIBUTES)
                {
                    l.erase(l.find_last_not_of("\r\n") + 1);
                    printf("freelancer.ini: dropped \"%s\" (no %s in %s)\n", l.c_str(), name.c_str(), keep.c_str());
                    continue;
                }
            }
        }
        fputs(line, o);
    }
    fclose(in);
    fclose(o);
    return true;
}

// ------------------------------------------------------------------------------------------------ the install's snapshot
// Every file and folder below the install's EXE, DLLS\BIN and SAVE (worldfs::Snapshot), taken before a world starts and
// compared when it ends (Run around its DLLs, the starter around its world, the fan around its worlds): any change fails
// the run, whatever route wrote it. Each stamp is the file's own (GetFileAttributesExW), not the folder listing's copy,
// which NTFS refreshes only for the name a write went through (the instances' files are hard links of each other).
bool SnapDir(const std::wstring& dir, worldfs::Snapshot& s, int depth)
{
    WIN32_FIND_DATAW fd;
    HANDLE h = depth > 16 ? INVALID_HANDLE_VALUE
                          : FindFirstFileExW((dir + L"\\*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    bool ok = true;
    for (;;)
    {
        if (wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0)
        {
            const std::wstring p = dir + L"\\" + fd.cFileName;
            WIN32_FILE_ATTRIBUTE_DATA ad{};
            worldfs::Stamp st;
            st.path = Utf8(p.c_str());
            if (GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &ad))
            {
                const bool isDir = (ad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                st.mtime = (static_cast<unsigned long long>(ad.ftLastWriteTime.dwHighDateTime) << 32) | ad.ftLastWriteTime.dwLowDateTime;
                st.size = isDir ? 0 : (static_cast<unsigned long long>(ad.nFileSizeHigh) << 32) | ad.nFileSizeLow;
                if (isDir && !(ad.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
                    ok = SnapDir(p, s, depth + 1) && ok;
            }
            else
                ok = false;
            s.entries.push_back(st);
        }
        if (!FindNextFileW(h, &fd))
        {
            ok = GetLastError() == ERROR_NO_MORE_FILES && ok;
            break;
        }
    }
    FindClose(h);
    return ok;
}
// (route 2: the rebuild's folder `dlls` as well, whole)
worldfs::Snapshot SnapInstall(const std::string& install, const std::string& dlls = {})
{
    worldfs::Snapshot s;
    s.ok = !install.empty();
    std::vector<std::string> dirs;
    for (const char* sub : {"EXE", "DLLS\\BIN", "SAVE"})
        dirs.push_back(install + "\\" + sub);
    if (!dlls.empty() && !worldfs::Inside(dlls, install))
        dirs.push_back(dlls);
    for (const std::string& d : dirs)
    {
        // the folder itself too: a file made and removed again directly in it leaves only the folder's own stamp
        const std::wstring dir = Wide(d.c_str(), CP_UTF8);
        WIN32_FILE_ATTRIBUTE_DATA ad{};
        worldfs::Stamp st;
        st.path = d;
        if (GetFileAttributesExW(dir.c_str(), GetFileExInfoStandard, &ad) && (ad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
            st.mtime = (static_cast<unsigned long long>(ad.ftLastWriteTime.dwHighDateTime) << 32) | ad.ftLastWriteTime.dwLowDateTime;
        else
            s.ok = false;
        s.entries.push_back(st);
        s.ok = SnapDir(dir, s, 0) && s.ok;
    }
    return s;
}
// One line: "install <root> (EXE, DLLS\BIN, SAVE; N entries) <when>: untouched" or CHANGED and each change below it with the
// file's link count (a count above 1 is a file shared with other instances: a change may be another instance's game).
// true when untouched.
bool ReportInstall(const char* when, const std::string& install, const worldfs::Snapshot& before, const std::string& dlls = {})
{
    const worldfs::Snapshot after = SnapInstall(install, dlls);
    const std::vector<std::string> changes = worldfs::Changes(before, after);
    printf("install %s (EXE, DLLS\\BIN, SAVE%s; %u entries) %s: %s\n", install.c_str(),
           dlls.empty() || worldfs::Inside(dlls, install) ? "" : ", the rebuild's folder", static_cast<unsigned>(before.entries.size()), when,
           changes.empty() ? "untouched" : "CHANGED");
    Logf("install %s: %s (%u changes)", when, changes.empty() ? "untouched" : "CHANGED", static_cast<unsigned>(changes.size()));
    for (const std::string& c : changes)
    {
        DWORD links = 0;
        const size_t sp = c.find(' '), paren = c.find(" (");
        const std::string path = sp == std::string::npos ? std::string() : c.substr(sp + 1, paren == std::string::npos ? std::string::npos : paren - sp - 1);
        HANDLE f = path.empty() ? INVALID_HANDLE_VALUE
                                : CreateFileW(Wide(path.c_str(), CP_UTF8).c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                              OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
        BY_HANDLE_FILE_INFORMATION fi{};
        if (f != INVALID_HANDLE_VALUE)
        {
            if (GetFileInformationByHandle(f, &fi))
                links = fi.nNumberOfLinks;
            CloseHandle(f);
        }
        printf("  install %s, links %lu\n", c.c_str(), links);
        Logf("  install %s, links %lu", c.c_str(), links);
    }
    return changes.empty();
}

// [Freelancer] "data path" of the install's freelancer.ini (FLServer's ReadFreelancerIni, FLServer.cpp:763-778).
std::string DataPath(const std::string& ini)
{
    FILE* f = nullptr;
    if (fopen_s(&f, ini.c_str(), "rb") || !f)
        return {};
    char line[1024];
    bool inFl = false;
    std::string out;
    while (fgets(line, sizeof line, f) && out.empty())
    {
        std::string l = line;
        l.erase(l.find_last_not_of("\r\n \t") + 1);
        if (!l.empty() && l[0] == '[')
        {
            inFl = _stricmp(l.c_str(), "[Freelancer]") == 0;
            continue;
        }
        const size_t eq = l.find('=');
        if (!inFl || eq == std::string::npos)
            continue;
        std::string key = l.substr(0, eq);
        key.erase(key.find_last_not_of(" \t") + 1);
        if (_stricmp(key.c_str(), "data path") != 0)
            continue;
        std::string v = l.substr(eq + 1);
        const size_t c = v.find(';');
        if (c != std::string::npos)
            v.erase(c);
        v.erase(0, v.find_first_not_of(" \t"));
        v.erase(v.find_last_not_of(" \t") + 1);
        out = v;
    }
    fclose(f);
    return out;
}

std::string Arg(int argc, char** argv, const char* key, const char* def = "")
{
    for (int i = 2; i + 1 < argc; ++i)
        if (!strcmp(argv[i], key))
            return argv[i + 1];
    return def;
}

DWORD WINAPI Watchdog(LPVOID)
{
    for (;;)
    {
        const char* s = gStage;
        const u32 st = gSteps;
        R.sleep(120000);
        if (s == gStage && st == gSteps)
        {
            printf("HANG stage=%s: no progress in 120 s\n", gStage);
            fflush(stdout);
            Logf("HANG stage=%s", gStage);
            R.exitProcess(5);
        }
    }
}

// ------------------------------------------------------------------------------------------------ the held start (S0)
// Freelancer.exe's image (0x400000, 0x2CF000 bytes in HDE 0.7.1) cannot be reserved from main: by then the loader has put
// the process's heaps and mapped tables there. So a world is always started suspended, the range reserved NOACCESS from
// outside before its first instruction, then resumed (FLWORLD_HELD=1 tells it so); it joins `job` (killed with its starter).
constexpr uintptr_t kExeImage = 0x400000;
constexpr SIZE_T kExeImageSize = 0x2CF000;
bool SpawnHeld(std::string cmd, HANDLE out, HANDLE job, PROCESS_INFORMATION& pi)
{
    SetEnvironmentVariableA("FLWORLD_HELD", "1");
    STARTUPINFOA st{sizeof st};
    if (out)
    {
        st.dwFlags = STARTF_USESTDHANDLES;
        st.hStdOutput = st.hStdError = out;
        st.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    }
    const bool made = CreateProcessA(nullptr, &cmd[0], nullptr, nullptr, TRUE, CREATE_SUSPENDED | (out ? CREATE_NO_WINDOW : 0), nullptr,
                                     nullptr, &st, &pi) != 0;
    SetEnvironmentVariableA("FLWORLD_HELD", nullptr);
    if (!made)
        return printf("FAIL: the world did not start (error %lu)\n", GetLastError()), false;
    void* held = VirtualAllocEx(pi.hProcess, reinterpret_cast<void*>(kExeImage), kExeImageSize, MEM_RESERVE, PAGE_NOACCESS);
    if (held != reinterpret_cast<void*>(kExeImage) || (job && !AssignProcessToJobObject(job, pi.hProcess)))
    {
        printf("FAIL: the world's exe image not held (%p) or not in the job (error %lu): ended\n", held, GetLastError());
        TerminateProcess(pi.hProcess, 2);
        return false;
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    pi.hThread = nullptr;
    return true;
}
HANDLE KillJob()
{
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (job && !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li))
        CloseHandle(job), job = nullptr;
    return job;
}

// ------------------------------------------------------------------------------------------------ run: one world
int Run(const Args& a)
{
    Load load;
    printf("load at start: %s\n", LoadCheck(load).c_str());
    const long long tStart = Now();
    // S0: the paths, the log, the reservation of the exe's image, the crash filter
    gInstall = FullA(a.install.c_str());
    gWorld = FullA(a.world.c_str());
    gExeDir = gInstall + "\\EXE";
    gStandInExe = gExeDir + "\\Freelancer.exe";
    if (gInstall.empty() || gWorld.empty() || worldfs::Inside(gWorld, gInstall) || worldfs::Inside(gInstall, gWorld))
        return printf("FAIL: --install and --world must be full, separate folders\n"), 2;
    gDlls = a.dlls.empty() ? gExeDir : FullA(a.dlls.c_str());
    gRebuilt = !worldfs::Inside(gDlls, gInstall);
    if (gDlls.empty() || (gRebuilt && (worldfs::Inside(gDlls, gWorld) || worldfs::Inside(gWorld, gDlls))))
        return printf("FAIL: --dlls must be a full folder apart from the world\n"), 2;
    printf("route %d: the DLLs from %s\n", gRebuilt ? 2 : 1, gDlls.c_str());
    gDiffRows = a.script == "diff";
    // the install as found, before any of its DLLs loads (compared at the end: any change fails the run)
    const long long tSnap = Now();
    const worldfs::Snapshot installBefore = SnapInstall(gInstall, gRebuilt ? gDlls : std::string());
    printf("install snapshot: %u entries in %.0f ms%s\n", static_cast<unsigned>(installBefore.entries.size()), Us(tSnap, Now()) / 1000,
           installBefore.ok ? "" : " (NOT READ WHOLE: the run will fail)");
    if (!MakeDirs(gWorld + "\\home"))
        return printf("FAIL: cannot make %s\n", gWorld.c_str()), 2;
    if (fopen_s(&gLog, (gWorld + "\\world.log").c_str(), "wb") || !gLog)
        return printf("FAIL: no log\n"), 2;
    // Freelancer.exe's own image is held unmapped (SpawnHeld): a DLL that reaches for an exe address faults there, named by
    // the crash filter, instead of reading whatever else sits at that address.
    MEMORY_BASIC_INFORMATION mb{};
    if (!VirtualQuery(reinterpret_cast<void*>(kExeImage), &mb, sizeof mb) || mb.State != MEM_RESERVE || mb.AllocationBase != reinterpret_cast<void*>(kExeImage) ||
        mb.RegionSize < kExeImageSize)
        return printf("FAIL: the exe's image 0x%X is not held unmapped (start through `flworld run`, which holds it)\n", kExeImage), 2;
    SetUnhandledExceptionFilter(CrashFilter);
    AddVectoredExceptionHandler(1, FirstChance);
    CreateThread(nullptr, 0, Watchdog, nullptr, 0, nullptr);
    std::string docsPath;
    const std::string docsBefore = RealDocuments(&docsPath), regBefore = RegistryStamp();

    // the client's own checks: Server.dll will LoadLibraryA this program and call both exports
    char self[MAX_PATH];
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    if (LoadLibraryA(self) != GetModuleHandleA(nullptr) || !GetProcAddress(GetModuleHandleA(nullptr), "GetClientInterface") ||
        !GetProcAddress(GetModuleHandleA(nullptr), "GetChatClientInterface") || !MakeClient())
        return printf("FAIL: this program is not a client Server.dll can load (exports or thunks)\n"), 2;

    // the save: the world's own copy, where Server.dll looks for it (<user data>\Accts\SinglePlayer, S4)
    const std::string accts = gWorld + "\\home\\Documents\\My Games\\Freelancer\\Accts\\SinglePlayer";
    const std::string save = a.save.empty() ? gInstall + "\\SAVE\\Accts\\SinglePlayer\\SaveC701.fl" : FullA(a.save.c_str());
    const char* saveName = strrchr(save.c_str(), '\\') + 1;
    if (!MakeDirs(accts) || !CopyFileW(Wide(save.c_str(), CP_UTF8).c_str(), Wide((accts + "\\" + saveName).c_str(), CP_UTF8).c_str(), FALSE))
        return printf("FAIL: cannot copy the save %s\n", save.c_str()), 2;
    const std::string worldIni = gWorld + "\\dacom_world.ini";
    if (!WriteWorldIni(worldIni))
        return 2;

    // the virtual clock: fixed origins, so every world and every rerun reads the same times (srand(timeGetTime()) in
    // Server Startup, Freelancer-Decomp IServerImpl.cpp:211); the rate is the machine's own counter's
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    gQpf = f.QuadPart;
    if (!vclock::Start(gClock, gStepSec, 0x10000000ULL, 0x10000000u, 0x100000000LL, f.QuadPart))
        return printf("FAIL: the virtual clock refused step %f\n", gStepSec), 2;

    // S1: the DLLs, from the install, the working folder the game's own
    gStage = "load";
    if (!SetCurrentDirectoryA(gExeDir.c_str()))
        return printf("FAIL: no %s\n", gExeDir.c_str()), 2;
    SetDllDirectoryA(gDlls.c_str());
    if (!WatchLoads())
        return printf("FAIL: no loader notification: the DLLs would run unredirected\n"), 2;
    Sweep("start");
    auto load1 = [](const std::string& p) {
        HMODULE m = R.loadLibraryExA(p.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!m)
            printf("FAIL: LoadLibrary %s: error %lu\n", p.c_str(), GetLastError());
        return m;
    };
    G.dacom = load1(gDlls + "\\DACOM.dll");
    G.dalib = load1(gDlls + "\\DALib.dll");
    G.common = load1(gDlls + "\\Common.dll");
    G.server = load1(gDlls + "\\Server.dll");
    // Content.dll is not loaded here: its static initializers ask Server for the data path (pub::GetDataPath, Content.dll
    // 0x06F24280), which exists only after DALib::OpenData; Server loads it itself in Startup ([Initial SP DLLs], whose
    // path is the install's DLLS\BIN: route 2 takes the rebuild's Content.dll there, Route). The rebuilt Content.dll fails
    // its load the same way when loaded first (error 1114, decomp_build\loadtest.txt).
    if (!G.dacom || !G.dalib || !G.common || !G.server)
        return printf("FAIL: a DLL did not load (error %lu)\n", GetLastError()), 2;
    bool ok = Need(G.dalib, "?Startup@DALib@@YA_NPAUHWND__@@PBD@Z", G.daStartup) && Need(G.dalib, "?OpenData@DALib@@YAXPBD@Z", G.daOpenData) &&
              Need(G.common, "?GetUserDataPath@@YA_NQAD@Z", G.getUserDataPath) && Need(G.common, "?UpdateGlobalTime@Timing@@YAXN@Z", G.updateGlobalTime) &&
              Need(G.common, "?SinglePlayer@@YA_NXZ", G.singlePlayer) && Need(G.common, "?CARGO_BAY_HP_NAME@EquipDesc@@2UCacheString@@B", G.cargoBayHp) &&
              Need(G.server, "GetServerInterface", G.getServerInterface) && Need(G.server, "?InspectCash@Player@pub@@YAHABIAAH@Z", G.inspectCash) &&
              Need(G.server, "?GetRemainingHoldSize@Player@pub@@YAHABIAAM@Z", G.remainingHold) &&
              Need(G.server, "?GetBase@Player@pub@@YAHABIAAI@Z", G.getBase) && Need(G.server, "?GetSystem@Player@pub@@YAHABIAAI@Z", G.getSystem) &&
              Need(G.server, "?GetRank@Player@pub@@YAHABIAAH@Z", G.getRank) && Need(G.server, "?GetPrice@Market@pub@@YAHIIAAM@Z", G.getPrice) &&
              Need(G.server, "?Players@@3VPlayerDB@@A", G.players) &&
              Need(G.server, "?EnumerateCargo@Player@pub@@YAHABIAAUCargoEnumerator@2@@Z", G.enumerateCargo) &&
              Need(G.server, "?GetNumCommoditiesForSale@Market@pub@@YAHIPAH@Z", G.numForSale) &&
              Need(G.server, "?GetCommoditiesForSale@Market@pub@@YAHIQAIPAH@Z", G.forSale) &&
              Need(G.server, "?IsCommodity@pub@@YAHABIAA_N@Z", G.isCommodity) &&
              Need(G.common, "?GetEquipment@Archetype@@YAPAUEquipment@1@I@Z", G.getEquipment) && Need(G.common, "?CreateID@@YAIPBD@Z", G.createId);
    if (!ok)
        return 2;
    Census("loaded");

    // S2: DALib as FLServer starts it, then the user data path must be the world's, or nothing starts
    gStage = "dalib";
    const long long tDa = Now();
    if (!G.daStartup(nullptr, worldIni.c_str()))
        return printf("FAIL: DALib::Startup(%s) refused\n", worldIni.c_str()), 2;
    const std::string data = DataPath(gExeDir + "\\freelancer.ini");
    if (data.empty())
        return printf("FAIL: no [Freelancer] data path in freelancer.ini\n"), 2;
    G.daOpenData(data.c_str());
    Census("dalib");
    char udp[MAX_PATH * 2] = "";
    const bool udpOk = G.getUserDataPath(udp);
    const std::string udpFull = FullA(udp);
    printf("user data path: %s (%s)\n", udp, udpOk && InWorld(udpFull) ? "inside the world: confined" : "OUTSIDE");
    Row("start", "user_data_path", udpOk && InWorld(udpFull) ? "the world's" : "(outside)");
    if (!udpOk || !InWorld(udpFull))
        return printf("FAIL: GetUserDataPath is not the world's: nothing started\n"), 4;
    printf("single player: %d, cargo bay hardpoint \"%s\"\n", G.singlePlayer() ? 1 : 0, *G.cargoBayHp);
    Row("start", "single_player", G.singlePlayer() ? "1" : "0");
    Row("start", "cargo_bay_hp", *G.cargoBayHp ? *G.cargoBayHp : "(null)");

    // S3: Server Startup through its vtable, this program the client
    gStage = "startup";
    G.srv = G.getServerInterface();
    const bool slotsOk = G.srv && CheckSlots();
    Row("start", "server_slots", slotsOk ? "equal their exports" : "(differ)");
    if (!slotsOk)
        return 2;
    SStartupInfo si{};
    strcpy_s(si.modulePath, self);
    // the install's freelancer.ini; route 2 (or --sp-from) the world's copy with only the controller DLLs the rebuild has
    std::string iniPath = gExeDir + "\\freelancer.ini";
    const std::string spFrom = !a.spFrom.empty() ? FullA(a.spFrom.c_str()) : gRebuilt ? gDlls : std::string();
    if (!spFrom.empty())
    {
        iniPath = gWorld + "\\freelancer_world.ini";
        if (!WriteFreelancerIni(iniPath, spFrom))
            return 2;
    }
    strcpy_s(si.iniPath, iniPath.c_str());
    si.maxPlayers = 1, si.port = 0x36d9, si.allowPvp = 1, si.allowNewPlayers = 1; // the client's own (server_connect.cpp StartServer)
    const long long tSu = Now();
    const bool started = Slot<bool(__thiscall*)(void*, const SStartupInfo&)>(kSrvStartup)(G.srv, si);
    const long long tSu2 = Now();
    printf("startup: %s in %.0f ms (DALib %.0f ms)\n", started ? "true" : "FALSE", Us(tSu, tSu2) / 1000, Us(tDa, tSu) / 1000);
    Row("start", "startup", started ? "true" : "false");
    if (!started)
        return 2;
    G.content = GetModuleHandleA("content.dll");
    Row("start", "content", G.content ? "loaded" : "(not loaded)");
    if (!G.content)
        return printf("FAIL: Server did not load Content.dll\n"), 2;
    Census("started");

    // S4: the single-player login (Freelancer-Decomp src\freelancer\Client\login_mgr.cpp: Login 810-830, the difficulty 846,
    // CharacterInfoReq 868, CharacterSelect 1479), each answer awaited by stepping as WaitForServerResponse does
    gStage = "login";
    gTracing = gDiffRows; // the load's client calls, login to the dock (the diff script's "load" verb)
    for (int i = 0; i < 2; ++i)
        Step();
    SLoginInfo li{};
    wcscpy_s(li.account, L"SinglePlayer");
    Slot<void(__thiscall*)(void*, const SLoginInfo&, unsigned)>(iserver::kLogin)(G.srv, li, kClient);
    const bool loginCame = StepUntil(gLoginSeen, 600);
    Row("start", "login", loginCame ? std::to_string(gLoginStatus) : std::string("(no answer)"));
    if (!loginCame || gLoginStatus != 3)
        return printf("FAIL: login response %s, status %u (3 = in)\n", gLoginSeen ? "came" : "never came", gLoginStatus), 2;
    // the client's difficulty is its perf option slot 6 (login_mgr.cpp:845); 1.0 here: it scales damage only
    Slot<void(__thiscall*)(void*, float, unsigned)>(iserver::kReqDifficultyScale)(G.srv, 1.0f, kClient);
    Slot<void(__thiscall*)(void*, unsigned, bool)>(iserver::kCharacterInfoReq)(G.srv, kClient, false);
    const bool listCame = StepUntil(gCharInfoSeen, 600);
    Row("start", "character_list", listCame ? "came" : "(no answer)");
    if (!listCame)
        return printf("FAIL: no character list\n"), 2;
    CharacterId cid{};
    strcpy_s(cid.file, saveName); // the key is the save's file name (Freelancer-Decomp server_savegame.cpp:636-639)
    gStage = "select";
    Slot<void(__thiscall*)(void*, const CharacterId&, unsigned)>(iserver::kCharacterSelect)(G.srv, cid, kClient);
    const bool selected = StepUntil(gSelectSeen, 600);
    Row("start", "select", selected ? "verified" : "(no answer)");
    if (!selected)
        return printf("FAIL: the character was not selected (%s)\n", saveName), 2;
    // S5: the dock, as the client's location controller does it (Freelancer-Decomp src\freelancer\Client\menu_universe_base.cpp):
    // BaseEnter (1082-1088), the base's load asks BaseInfoRequest(base, true) (480-485), whose answer is the start room
    // (Server's BaseDB::base_info -> send_start_room, server_basedb.cpp:1032 / 617); then LocationEnter on that room (1212)
    // and the room's LocationInfoRequest(room, true) (409-412). The base is the server's own (pub::Player::GetBase).
    gStage = "dock";
    unsigned base = 0;
    G.getBase(kClient, base);
    Slot<void(__thiscall*)(void*, unsigned, unsigned)>(kSrvBaseEnter)(G.srv, base, kClient);
    Slot<void(__thiscall*)(void*, unsigned, unsigned, bool)>(kSrvBaseInfoRequest)(G.srv, base, kClient, true);
    StepUntil(gStartRoomSeen, 60);
    printf("selected %s: base 0x%08x, start room 0x%08x (sent for base 0x%08x)\n", saveName, base, gStartRoom, gStartBase);
    Row("start", "base", Hex(base));
    Row("start", "start_room", gStartRoomSeen ? Hex(gStartRoom) + " for " + Hex(gStartBase) : std::string("(no answer)"));
    if (!gStartRoomSeen || gStartBase != base)
        return printf("FAIL: no start room for the base\n"), 2;
    Slot<void(__thiscall*)(void*, unsigned, unsigned)>(kSrvLocationEnter)(G.srv, gStartRoom, kClient);
    Slot<void(__thiscall*)(void*, unsigned, unsigned, bool)>(kSrvLocationInfoRequest)(G.srv, gStartRoom, kClient, true);
    for (int i = 0; i < 2; ++i)
        Step();
    const long long tReady = Now();
    printf("ready: world up in %.0f ms (load to dock), steps %u\n", Us(tStart, tReady) / 1000, gSteps);
    Census("docked");

    // S6
    gStage = "script";
    int fails = 0;
    const State s0 = Read();
    Print("state", s0);
    if (!CargoAgrees(s0))
        ++fails;
    if (a.script == "diff")
    {
        Rows("load", s0);
        gTracing = false;
        Row("load", "client", gTrace.Take());
        printf("S\tworld_up_ms\t%.0f\n", Us(tStart, tReady) / 1000);
        fails += DiffScript(a, s0);
    }
    else if (a.script == "golden")
    {
        // dealprobe_20261112_1955: Water x1 (s2_buy_direct.txt:44-86), then on the same world a shield battery x1
        // (s2_buy_direct_battery.txt:50-91, whose state starts from the Water purchase)
        const Buy w = Purchase(0x96F89B89, 1, nullptr);
        Print("after", Read());
        Step(), Step();
        const State s1 = Read();
        Print("state", s1);
        printf("water: price %.2f paid %d in %.1f us\n", w.price, w.paid, w.us);
        if (!a.expect.empty() && !Expect(a.expect, s1))
            ++fails;
        const Buy bt = Purchase(0x9ABD100A, 1, nullptr);
        Step(), Step();
        const State s2 = Read();
        Print("state", s2);
        printf("battery: price %.2f paid %d in %.1f us\n", bt.price, bt.paid, bt.us);
        if (!a.expect2.empty() && !Expect(a.expect2, s2))
            ++fails;
    }
    else if (a.script == "mount")
    {
        // a mount: the hardpoint from the caller (the exe's 0x585F20 picks it in the game). The golden is the window's
        // purchase of a Lavablade Mk I mounted on HpWeapon03 (dealprobe_20261112_1955 s3_window_buy_sell_same.txt:35-55).
        const Buy m = Purchase(a.good, 1, a.hp.c_str());
        Step(), Step();
        const State s1 = Read();
        Print("state", s1);
        printf("mount: price %.2f paid %d in %.1f us\n", m.price, m.paid, m.us);
        if (!a.expect.empty() && !Expect(a.expect, s1))
            ++fails;
    }
    else if (a.script == "poor")
    {
        // the finding: the DLLs refuse nothing on cash. With 1 credit (ReqSetCash), a Water purchase still adds the item and
        // ReqChangeCash(-15) clamps the cash at 0 (Freelancer-Decomp server_classes.cpp:1637-1650); the "credits / price < 1"
        // refusal (reason 2, IDS 1151) is the window's, exe 0x4837A0 (docs\game\bases.md:333-345; dealprobe s4_credits.txt).
        Slot<void(__thiscall*)(void*, int, unsigned)>(iserver::kReqSetCash)(G.srv, 1, kClient);
        Step();
        Print("before", Read());
        const Buy w = Purchase(0x96F89B89, 1, nullptr);
        Step(), Step();
        const State s1 = Read();
        Print("after", s1);
        bool added = false;
        for (const Item& it : s1.items)
            added |= it.arch == 0x96F89B89u && !it.mounted;
        printf("poor: paid %d with 1 credit: cash %d, Water %s: the DLLs %s\n", w.paid, s1.cash, added ? "added" : "not added",
               added ? "refuse nothing (the refusal is the window's)" : "REFUSED");
    }
    else if (a.script == "bench")
    {
        // N purchases of Water x1 in a row, each followed by one step; the cash must fall by the price each time
        std::vector<double> us, stepUs;
        int paid = 0;
        for (int i = 0; i < a.buys; ++i)
        {
            const Buy b = Purchase(0x96F89B89, 1, nullptr);
            const long long t = Now();
            Step();
            stepUs.push_back(Us(t, Now()));
            us.push_back(b.us);
            paid += b.paid;
        }
        const State s1 = Read();
        std::sort(us.begin(), us.end());
        std::sort(stepUs.begin(), stepUs.end());
        double sum = 0, ssum = 0;
        for (double v : us)
            sum += v;
        for (double v : stepUs)
            ssum += v;
        const bool cashOk = s1.cash == s0.cash - paid;
        printf("RESULT buys=%d buy_us_mean=%.1f buy_us_p50=%.1f buy_us_max=%.1f step_us_mean=%.1f step_us_p50=%.1f cash %d -> %d (%s) "
               "world_ms=%.0f\n",
               a.buys, sum / us.size(), us[us.size() / 2], us.back(), ssum / stepUs.size(), stepUs[stepUs.size() / 2], s0.cash, s1.cash,
               cashOk ? "falls by the price each time" : "WRONG", Us(tStart, tReady) / 1000);
        if (!cashOk)
            ++fails;
    }
    gStage = "end";
    Census("end");

    // the proofs: nothing left the world (refusals, registry), the real Documents folder and the game's key as they were
    const bool docsSame = RealDocuments(nullptr) == docsBefore, regSame = RegistryStamp() == regBefore;
    printf("confinement: refused writes %ld, registry writes denied %ld, message boxes %ld, spin advances %ld, Sleep calls %ld, "
           "threads made %ld\n",
           gRefused, gRegDenied, gBoxes, gSpinAdvances, gSleeps, gThreadsMade);
    if (gRebuilt)
    {
        int swept = 0;
        std::string runtimes;
        for (auto& kv : gMods)
        {
            swept += kv.second.swept;
            std::string low = kv.second.name;
            for (char& c : low)
                c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
            for (int i = 0; i < 3; ++i)
                if (low == kRuntime14[i])
                    runtimes += " " + kv.second.name + "=" + std::to_string(kv.second.patched + gRuntimePatched[i]);
        }
        printf("route 2: %ld loads rerouted to the rebuild, %ld refused (an install module with code the rebuild lacks); %d modules swept; "
               "the runtime's imports redirected:%s\n",
               gRerouted, gMixRefused, swept, runtimes.empty() ? " (none loaded)" : runtimes.c_str());
    }
    printf("documents %s: %s; registry key: %s\n", docsPath.c_str(), docsSame ? "untouched" : "CHANGED", regSame ? "untouched" : "CHANGED");
    printf("iclient calls:");
    for (u32 i = 0; i <= worldclient::kSlotCount; ++i)
        if (gCalls[i])
            printf(" %s=%u", i == worldclient::kChatSlot ? "Chat" : worldclient::kSlots[i].name, gCalls[i]);
    printf("\n");
    // no write may leave the world: the hooks refuse what they see (counted above, named in world.log), the snapshot catches
    // any route they do not see
    if (!ReportInstall("after the run", gInstall, installBefore, gRebuilt ? gDlls : std::string()))
        ++fails;
    printf("load at end: %s (busy share over the run)\n", LoadCheck(load).c_str());
    if (!docsSame || !regSame)
        ++fails;
    printf("%s\n", fails ? "WORLD FAILED" : "WORLD OK");
    fflush(stdout);
    if (gLog)
        fflush(gLog);
    // no Shutdown and no DLL detach: the process ends here (the DLLs' own teardown is not part of a run; DACOM's detach
    // faulted at DACOM.dll+0x3DE4 when ExitProcess ran it, after a run that was otherwise whole)
    TerminateProcess(GetCurrentProcess(), fails ? 1 : 0);
    return fails ? 1 : 0;
}

// ------------------------------------------------------------------------------------------------ fan: N worlds at once
int Fan(const Args& a, const char* self)
{
    const std::string root = FullA(a.root.c_str());
    if (root.empty() || !MakeDirs(root))
        return printf("FAIL: --root\n"), 2;
    // the job: every world ends with this program (killed or not)
    HANDLE job = KillJob();
    if (!job)
        return printf("FAIL: no job (error %lu): nothing started\n", GetLastError()), 2;
    const std::string install = FullA(a.install.c_str());
    const worldfs::Snapshot installBefore = SnapInstall(install);
    Load load;
    LoadCheck(load);
    printf("fan: %d worlds, %d purchases each; load at start: %s\n", a.n, a.buys, LoadCheck(load).c_str());
    LoadCheck(load);
    std::vector<PROCESS_INFORMATION> kids(a.n);
    std::vector<HANDLE> outs(a.n);
    const long long t0 = Now();
    for (int i = 0; i < a.n; ++i)
    {
        const std::string w = root + "\\w" + std::to_string(i);
        MakeDirs(w);
        SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
        outs[i] = CreateFileA((w + "\\stdout.txt").c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, nullptr);
        const std::string cmd = "\"" + std::string(self) + "\" run --install \"" + a.install + "\" --world \"" + w +
                                "\" --script bench --buys " + std::to_string(a.buys);
        if (outs[i] == INVALID_HANDLE_VALUE || !SpawnHeld(cmd, outs[i], job, kids[i]))
            return printf("FAIL: world %d did not start\n", i), 2;
    }
    std::vector<HANDLE> hs;
    for (auto& k : kids)
        hs.push_back(k.hProcess);
    const DWORD wr = WaitForMultipleObjects(static_cast<DWORD>(hs.size()), hs.data(), TRUE, 600000);
    const double wall = Us(t0, Now()) / 1e6;
    const std::string loadEnd = LoadCheck(load);
    int ok = 0;
    double buySum = 0, stepSum = 0;
    int buyN = 0;
    for (int i = 0; i < a.n; ++i)
    {
        DWORD code = 99;
        GetExitCodeProcess(kids[i].hProcess, &code);
        CloseHandle(outs[i]);
        const std::string w = root + "\\w" + std::to_string(i);
        FILE* f = nullptr;
        std::string result = "(no RESULT line)", confine, docs, inst = "(no install line)";
        if (!fopen_s(&f, (w + "\\stdout.txt").c_str(), "rb") && f)
        {
            char line[2048];
            while (fgets(line, sizeof line, f))
            {
                std::string l = line;
                l.erase(l.find_last_not_of("\r\n") + 1);
                if (l.compare(0, 7, "RESULT ") == 0)
                    result = l;
                else if (l.compare(0, 12, "confinement:") == 0)
                    confine = l;
                else if (l.compare(0, 10, "documents ") == 0)
                    docs = l;
                else if (l.compare(0, 8, "install ") == 0 && l.find(" after the run: ") != std::string::npos)
                    inst = l;
            }
            fclose(f);
        }
        const size_t m = result.find("buy_us_mean="), s = result.find("step_us_mean=");
        if (m != std::string::npos && s != std::string::npos)
            buySum += atof(result.c_str() + m + 12), stepSum += atof(result.c_str() + s + 13), ++buyN;
        ok += code == 0;
        printf("world %d: exit %lu %s\n  %s\n  %s\n  %s\n", i, code, result.c_str(), confine.c_str(), docs.c_str(), inst.c_str());
    }
    const bool untouched = ReportInstall("around the fan", install, installBefore);
    printf("FAN %d worlds, %d ok, wall %.2f s (spawn to the last exit, each world: load, start, login, dock, %d purchases): "
           "%.2f worlds/s; purchase %.1f us mean (the three calls), step %.1f us mean; %s\n",
           a.n, ok, wall, a.buys, wall > 0 ? a.n / wall : 0, buyN ? buySum / buyN : 0, buyN ? stepSum / buyN : 0,
           wr == WAIT_TIMEOUT ? "TIMED OUT" : "all ended");
    printf("load at end: %s (busy share during the fan)\n", loadEnd.c_str());
    CloseHandle(job);
    return ok == a.n && untouched ? 0 : 1;
}

// ------------------------------------------------------------------------------------------------ diff: route 1 against route 2
// The diff script on the install's DLLs (route 1, the truth), then on the rebuild's (route 2; without --dlls the install again:
// the runner's own check, which must agree whole), one held world each under <root>\route1 and <root>\route2. Route 2 walks
// route 1's goods lists (<root>\goods.txt). Printed: the agreement per verb family, the first divergences with the functions
// behind them, each route's speed. A divergence is a finding about route 2, never a failure: the exit code is route 1's run
// and the install's snapshot.
struct SideRun
{
    std::string out, end;
    DWORD code = 99;
    double wallS = 0;
    std::map<std::string, std::string> speed;
    std::map<std::string, std::vector<std::string>> fns; // mangled -> module, rva, source line
};
bool RunSide(const std::string& cmd, const std::string& dir, HANDLE job, SideRun& s)
{
    if (!MakeDirs(dir))
        return printf("FAIL: cannot make %s\n", dir.c_str()), false;
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    const std::string outPath = dir + "\\stdout.txt";
    HANDLE out = CreateFileA(outPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, nullptr);
    PROCESS_INFORMATION pi{};
    const long long t0 = Now();
    if (out == INVALID_HANDLE_VALUE || !SpawnHeld(cmd, out, job, pi))
        return out != INVALID_HANDLE_VALUE && CloseHandle(out), false;
    if (WaitForSingleObject(pi.hProcess, 1200000) == WAIT_TIMEOUT)
        TerminateProcess(pi.hProcess, 7), s.end = "TIMED OUT after 1200 s";
    s.wallS = Us(t0, Now()) / 1e6;
    GetExitCodeProcess(pi.hProcess, &s.code);
    CloseHandle(pi.hProcess);
    CloseHandle(out);
    FILE* f = nullptr;
    if (fopen_s(&f, outPath.c_str(), "rb") || !f)
        return false;
    std::string text;
    char buf[65536];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        text.append(buf, n);
    fclose(f);
    s.out = text;
    size_t i = 0;
    while (i < text.size())
    {
        size_t e = text.find('\n', i);
        if (e == std::string::npos)
            e = text.size();
        std::string l = text.substr(i, e - i);
        i = e + 1;
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        std::vector<std::string> p;
        for (size_t a = 0;;)
        {
            const size_t b = l.find('\t', a);
            p.push_back(l.substr(a, b == std::string::npos ? std::string::npos : b - a));
            if (b == std::string::npos)
                break;
            a = b + 1;
        }
        if (p[0] == "S" && p.size() == 3)
            s.speed[p[1]] = p[2];
        else if (p[0] == "F" && p.size() == 5)
            s.fns[p[1]] = {p[2], p[3], p[4]};
        else if (s.end.empty() || s.end.compare(0, 9, "TIMED OUT") != 0)
            for (const char* k : {"CRASH", "HANG", "FAIL", "EXIT", "WORLD "})
                if (l.compare(0, strlen(k), k) == 0)
                    s.end = l;
    }
    return true;
}

// The retail map's function at an address: research\ghidra\export\current\<module>\functions.tsv (entry, name, ...) and its
// summary.tsv image_base; a module's table read once.
std::string MapName(const std::string& mapDir, const std::string& module, u32 rva)
{
    static std::map<std::string, std::pair<u32, std::map<u32, std::string>>> cache;
    auto it = cache.find(module);
    if (it == cache.end())
    {
        std::pair<u32, std::map<u32, std::string>> t{0, {}};
        const std::string dir = mapDir + "\\" + (module == "common" ? "Common.dll" : "Server.dll");
        char line[4096];
        FILE* f = nullptr;
        if (!fopen_s(&f, (dir + "\\summary.tsv").c_str(), "rb") && f)
        {
            while (fgets(line, sizeof line, f))
                if (!strncmp(line, "image_base\t", 11))
                    t.first = static_cast<u32>(strtoul(line + 11, nullptr, 10));
            fclose(f);
        }
        if (!fopen_s(&f, (dir + "\\functions.tsv").c_str(), "rb") && f)
        {
            while (fgets(line, sizeof line, f))
            {
                char* e = nullptr;
                const u32 at = static_cast<u32>(strtoul(line, &e, 16));
                if (e == line || *e != '\t')
                    continue;
                const char* n = e + 1;
                const char* tab = strchr(n, '\t');
                t.second[at] = tab ? std::string(n, tab - n) : std::string(n);
            }
            fclose(f);
        }
        it = cache.emplace(module, t).first;
    }
    if (!it->second.first)
        return "(no map)";
    char b[32];
    sprintf_s(b, " 0x%08X", it->second.first + rva);
    const auto f = it->second.second.find(it->second.first + rva);
    return (f == it->second.second.end() ? std::string("(not in the map)") : f->second) + b;
}

std::string Clip(const std::string& v, size_t n = 150) { return v.size() <= n ? v : v.substr(0, n) + "...(" + std::to_string(v.size()) + " chars)"; }

int Diff(const Args& a, const char* self)
{
    const std::string root = FullA(a.root.c_str()), install = FullA(a.install.c_str());
    const std::string dlls = a.dlls.empty() ? std::string() : FullA(a.dlls.c_str());
    if (root.empty() || install.empty() || !MakeDirs(root) || worldfs::Inside(root, install))
        return printf("FAIL: --root and --install must be full, separate folders\n"), 2;
    std::string mapDir = a.map;
    if (mapDir.empty())
    {
        std::string s = self;
        for (int up = 0; up < 3 && s.rfind('\\') != std::string::npos; ++up)
            s.erase(s.rfind('\\')); // <repo>\build\world\flworld.exe -> <repo>
        mapDir = s + "\\research\\ghidra\\export\\current";
    }
    HANDLE job = KillJob();
    if (!job)
        return printf("FAIL: no job: nothing started\n"), 2;
    const worldfs::Snapshot before = SnapInstall(install, dlls);
    Load load;
    LoadCheck(load);
    printf("diff: route 1 %s\\EXE, route 2 %s; load at start: %s\n", install.c_str(), dlls.empty() ? "(the install again: the runner's check)" : dlls.c_str(),
           LoadCheck(load).c_str());
    const std::string goods = root + "\\goods.txt";
    DeleteFileA(goods.c_str());
    // both routes run the same controllers: the SP DLLs of the rebuild's folder (--sp-from, or --dlls; the runner's check
    // against itself takes --sp-from to match a real diff's route 1)
    const std::string spFrom = !a.spFrom.empty() ? FullA(a.spFrom.c_str()) : dlls;
    const std::string base = "\"" + std::string(self) + "\" run --install \"" + install + "\" --script diff --steps " + std::to_string(a.steps) +
                             (a.save.empty() ? std::string() : " --save \"" + FullA(a.save.c_str()) + "\"") +
                             (spFrom.empty() ? std::string() : " --sp-from \"" + spFrom + "\"");
    SideRun r1, r2;
    const bool ran1 = RunSide(base + " --world \"" + root + "\\route1\" --goods-out \"" + goods + "\"", root + "\\route1", job, r1);
    const bool ran2 = RunSide(base + " --world \"" + root + "\\route2\" --goods-in \"" + goods + "\"" + (dlls.empty() ? std::string() : " --dlls \"" + dlls + "\""),
                              root + "\\route2", job, r2);
    const std::string loadEnd = LoadCheck(load);
    const std::vector<worlddiff::Row> t = worlddiff::Parse(r1.out), o = worlddiff::Parse(r2.out);
    const worlddiff::Result res = worlddiff::Compare(t, o);
    auto sp = [](const SideRun& s, const char* k) {
        const auto it = s.speed.find(k);
        return it == s.speed.end() ? std::string("-") : it->second;
    };
    for (int k = 1; k <= 2; ++k)
    {
        const SideRun& s = k == 1 ? r1 : r2;
        printf("route %d: exit %lu, %u rows, wall %.2f s (spawn to exit), world up %s ms, buy %s us, sell %s us, step %s us, script %s ms%s%s\n", k,
               s.code, static_cast<unsigned>((k == 1 ? t : o).size()), s.wallS, sp(s, "world_up_ms").c_str(), sp(s, "buy_us_mean").c_str(),
               sp(s, "sell_us_mean").c_str(), sp(s, "step_us_mean").c_str(), sp(s, "script_ms").c_str(), s.end.empty() ? "" : "; last: ",
               s.end.c_str());
    }
    printf("\nagreement per verb family (route 1 the truth; a row route 2 lacks is \"unreached\"):\n  %-8s %7s %7s %9s %7s\n", "family", "fields",
           "equal", "unreached", "agree");
    for (const auto& f : res.families)
        printf("  %-8s %7d %7d %9d %6.1f%%\n", f.family.c_str(), f.fields, f.equal, f.unreached, f.fields ? 100.0 * f.equal / f.fields : 0.0);
    printf("  %-8s %7d %7d %9s %6.1f%%\n", "all", res.fields, res.equal, "", res.fields ? 100.0 * res.equal / res.fields : 0.0);
    // the divergences: every one in <root>\diverged.tsv, the first 25 here, each new (family, field) with its functions
    FILE* dv = nullptr;
    if (!fopen_s(&dv, (root + "\\diverged.tsv").c_str(), "wb") && dv)
    {
        fprintf(dv, "verb\tfield\troute1\troute2\n");
        for (const auto& d : res.diverged)
            fprintf(dv, "%s\t%s\t%s\t%s\n", d.verb.c_str(), d.field.c_str(), d.truth.c_str(), d.other.c_str());
        fclose(dv);
    }
    printf("\n%u divergences (all in %s\\diverged.tsv)%s\n", static_cast<unsigned>(res.diverged.size()), root.c_str(),
           res.diverged.empty() ? "" : "; the first 25:");
    std::map<std::string, bool> named;
    for (size_t i = 0; i < res.diverged.size() && i < 25; ++i)
    {
        const auto& d = res.diverged[i];
        printf("  %s %s: route 1 \"%s\" | route 2 \"%s\"\n", d.verb.c_str(), d.field.c_str(), Clip(d.truth).c_str(), Clip(d.other).c_str());
        const std::string fam = worlddiff::Family(d.verb), key = fam + "/" + d.field;
        if (named[key])
            continue;
        named[key] = true;
        std::vector<Fn> behind;
        if (fam == "slots") // the slot's own function: "?<method>@IServerImpl@@..."
        {
            for (const auto* list : {&r1.fns, &r2.fns})
                for (const auto& kv : *list)
                    if (kv.first.compare(0, d.field.size() + 15, "?" + d.field + "@IServerImpl@@") == 0 &&
                        std::none_of(behind.begin(), behind.end(), [&](const Fn& x) { return kv.first == x.mangled; }))
                        behind.push_back({"slots", false, kv.first.c_str()});
        }
        else
            for (const Fn& fn : kFns)
            {
                const std::string fams = std::string(" ") + fn.families + " ";
                if (fams.find(" " + fam + " ") != std::string::npos || fams.find(" #" + d.field + " ") != std::string::npos)
                    behind.push_back(fn);
            }
        for (const Fn& fn : behind)
        {
            const auto f1 = r1.fns.find(fn.mangled), f2 = r2.fns.find(fn.mangled);
            const std::string retail = f1 == r1.fns.end() || f1->second[1] == "-"
                                           ? std::string("(not in route 1)")
                                           : MapName(mapDir, f1->second[0], static_cast<u32>(strtoul(f1->second[1].c_str(), nullptr, 16)));
            const std::string rebuilt = f2 == r2.fns.end() ? std::string("(route 2 did not get there)")
                                                           : f2->second[0] + "+" + f2->second[1] + " " + f2->second[2];
            printf("      behind: %s | rebuilt %s\n", retail.c_str(), rebuilt.c_str());
        }
    }
    const bool untouched = ReportInstall("around the diff", install, before, dlls);
    printf("load at end: %s (busy share during the diff)\n", loadEnd.c_str());
    CloseHandle(job);
    const bool ok1 = ran1 && r1.code == 0;
    printf("DIFF %s: route 1 %s, route 2 %s; agreement %.1f%% of %d fields\n", ok1 && untouched ? "DONE" : "FAILED",
           ok1 ? "ran whole" : "DID NOT RUN WHOLE (no truth)", ran2 && r2.code == 0 ? "ran whole" : "stopped short (a finding)",
           res.fields ? 100.0 * res.equal / res.fields : 0.0, res.fields);
    return ok1 && untouched ? 0 : 1;
}
} // namespace

int main(int argc, char** argv)
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    setvbuf(stdout, nullptr, _IONBF, 0);
    InitializeCriticalSection(&gLogLock);
    InitializeCriticalSection(&gSweepLock);
    if (!InitReal())
        return printf("FAIL: the real functions\n"), 2;
    LARGE_INTEGER qpf;
    QueryPerformanceFrequency(&qpf);
    gQpf = qpf.QuadPart;
    Args a;
    a.mode = argc > 1 ? argv[1] : "";
    a.install = Arg(argc, argv, "--install");
    a.world = Arg(argc, argv, "--world");
    a.root = Arg(argc, argv, "--root");
    a.script = Arg(argc, argv, "--script", "golden");
    a.save = Arg(argc, argv, "--save");
    a.expect = Arg(argc, argv, "--expect");
    a.expect2 = Arg(argc, argv, "--expect2");
    a.buys = atoi(Arg(argc, argv, "--buys", "100").c_str());
    a.n = atoi(Arg(argc, argv, "--n", "8").c_str());
    a.dlls = Arg(argc, argv, "--dlls");
    a.goodsIn = Arg(argc, argv, "--goods-in");
    a.goodsOut = Arg(argc, argv, "--goods-out");
    a.map = Arg(argc, argv, "--map");
    a.spFrom = Arg(argc, argv, "--sp-from");
    a.steps = atoi(Arg(argc, argv, "--steps", "600").c_str());
    // the mount: the good and the hardpoint are the caller's (the game's pick is the exe's 0x585F20); the default is the
    // golden mount's, a Lavablade Mk I (li_gun01_mark01, 0x9FE255CA) on HpWeapon03
    a.hp = Arg(argc, argv, "--hp", "HpWeapon03");
    a.good = static_cast<u32>(strtoul(Arg(argc, argv, "--good", "0x9FE255CA").c_str(), nullptr, 0));
    const std::string step = Arg(argc, argv, "--step");
    if (!step.empty())
        gStepSec = atof(step.c_str());
    if (a.buys < 1 || a.n < 1 || a.n > 64 || a.steps < 0 || a.steps > 1000000)
        return printf("--buys >= 1, --n 1..64, --steps 0..1000000\n"), 2;
    char self[MAX_PATH];
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    if (a.mode == "run" && !a.install.empty() && !a.world.empty())
    {
        if (EnvVar("FLWORLD_HELD") == "1")
        {
            const int rc = Run(a);
            fflush(stdout);
            TerminateProcess(GetCurrentProcess(), static_cast<UINT>(rc)); // (no DLL detach on a failure either)
            return rc;
        }
        // the starter: the same command line, held (SpawnHeld), its exit code passed on; the install compared around the
        // whole world as well, so a world that crashed or ended early is checked too
        const std::string install = FullA(a.install.c_str());
        const std::string dlls = a.dlls.empty() ? std::string() : FullA(a.dlls.c_str());
        const worldfs::Snapshot before = SnapInstall(install, dlls);
        HANDLE job = KillJob();
        PROCESS_INFORMATION pi{};
        if (!job || !SpawnHeld(GetCommandLineA(), nullptr, job, pi))
            return 2;
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD code = 2;
        GetExitCodeProcess(pi.hProcess, &code);
        if (!ReportInstall("around the world", install, before, dlls) && code == 0)
            code = 1, printf("WORLD FAILED (the install changed)\n");
        return static_cast<int>(code);
    }
    if (a.mode == "fan" && !a.install.empty() && !a.root.empty())
        return Fan(a, self);
    if (a.mode == "diff" && !a.install.empty() && !a.root.empty())
        return Diff(a, self);
    printf("usage: flworld run --install <dir> --world <dir> [--script golden|mount|poor|bench|diff] [--buys N] [--step s] [--save file]\n"
           "                   [--good 0x9FE255CA --hp HpWeapon03] (mount: the caller's good and hardpoint)\n"
           "                   [--expect <file>:<from>-<to>] [--expect2 <file>:<from>-<to>] [--dlls <rebuild bin>]\n"
           "                   [--steps N --goods-in <file> --goods-out <file>] (the diff script)\n"
           "       flworld fan --install <dir> --root <dir> [--n 8] [--buys N]\n"
           "       flworld diff --install <dir> --root <dir> [--dlls <rebuild bin>] [--steps 600] [--map <dir>] [--save <file>]\n");
    return 2;
}
