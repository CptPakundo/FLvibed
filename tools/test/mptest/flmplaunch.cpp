// flmplaunch.exe - TEST-ONLY launcher of the local multiplayer setup (tools\test\mptest\README.md); never shipped.
// FLServer.exe asks Common.dll for its data folder (GetUserDataPath) in its own start-up, before DACOM loads any
// [Libraries] entry of dacomsrv.ini - a plugin is too late (28 Oct 2026: an empty Documents\My Games\Freelancer
// appeared). So the launcher starts the program suspended, queues LoadLibraryA(flmptest.dll) as an APC on its main
// thread (it runs when the loader has mapped the static imports, before the program's entry point) and resumes it.
// Usage: flmplaunch.exe <dll> <working dir> <exe> [arguments...]; the program starts hidden; exit code 0 = started
// (prints the pid).
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>

// The no-games mode (tools\test\nogames.ps1; the maintainer, 22 Nov 2026): while <environment>\.flvibed\no_games.flag exists (the local
// state, CONTRIBUTING.md "Local state"; FLVIBED_STATE_DIR\no_games.flag as well when that is set) this launcher starts nothing. It lives at
// <checkout>\build\mptest\flmplaunch.exe: every folder above it is asked, as nogames.ps1 does. A flag it cannot check counts as
// there (fails closed).
static bool FlagAt(const std::string& f)
{
    if (GetFileAttributesA(f.c_str()) != INVALID_FILE_ATTRIBUTES)
        return true;
    const DWORD e = GetLastError();
    return e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND;
}

static bool NoGamesFlag()
{
    char state[MAX_PATH];
    const DWORD sn = GetEnvironmentVariableA("FLVIBED_STATE_DIR", state, MAX_PATH);
    if (sn >= MAX_PATH)
        return true;
    if (sn && FlagAt(std::string(state, sn) + "\\no_games.flag")) // (an added place: the real one below is asked as well)
        return true;
    char self[MAX_PATH];
    const DWORD n = GetModuleFileNameA(nullptr, self, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return true;
    std::string p(self, n);
    for (size_t cut = p.find_last_of("\\/"); cut != std::string::npos && cut > 2; cut = p.find_last_of("\\/"))
    {
        p.resize(cut);
        if (FlagAt(p + "\\.flvibed\\no_games.flag"))
            return true;
    }
    return false;
}

int main(int argc, char** argv)
{
    if (NoGamesFlag())
    {
        fprintf(stderr, "REFUSED (no-games mode): ..\\.flvibed\\no_games.flag exists: no game instance starts until the bench is fully built "
                        "(the maintainer, 22 Nov 2026); only the maintainer removes the flag\n");
        return 3;
    }
    if (argc < 4)
    {
        fprintf(stderr, "usage: flmplaunch <dll> <working dir> <exe> [args...]\n");
        return 2;
    }
    const char* dll = argv[1];
    std::string cmd = std::string("\"") + argv[3] + "\"";
    for (int i = 4; i < argc; ++i)
        cmd += std::string(" ") + argv[i];
    STARTUPINFOA si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessA(argv[3], &cmd[0], nullptr, nullptr, FALSE, CREATE_SUSPENDED, nullptr, argv[2], &si, &pi))
    {
        fprintf(stderr, "CreateProcess failed: %lu\n", GetLastError());
        return 1;
    }
    const size_t n = strlen(dll) + 1;
    void* remote = VirtualAllocEx(pi.hProcess, nullptr, n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    auto load = reinterpret_cast<PAPCFUNC>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "LoadLibraryA"));
    if (!remote || !WriteProcessMemory(pi.hProcess, remote, dll, n, nullptr) ||
        !QueueUserAPC(load, pi.hThread, reinterpret_cast<ULONG_PTR>(remote)))
    {
        fprintf(stderr, "injection failed: %lu\n", GetLastError());
        TerminateProcess(pi.hProcess, 1);
        return 1;
    }
    ResumeThread(pi.hThread);
    printf("%lu\n", pi.dwProcessId);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
