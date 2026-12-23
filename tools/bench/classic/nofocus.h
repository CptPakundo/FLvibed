// No bench draw takes the maintainer's foreground (audit 348_, 22 Nov 2026: while a loop of classic draws ran, each a new flbench
// process with a hidden 1x1 device window, one of them took the foreground about every 1.5 s and the maintainer could not type; the
// asker, named by lock 3: dxwrapper.dll, the install's d3d8 chain, which strips the window's WS_EX_TOOLWINDOW and activates it).
// The locks, outermost first:
//   1. the process: `flbench classic ...` runs itself again as a child that is no descendant of the foreground process: it is
//      created by WMI (Win32_Process.Create, so by the WMI provider host), which holds no foreground right to pass on
//      (SetForegroundWindow's rule: a process started by the foreground process may take the foreground). Detached (no
//      console, no window), suspended until it is in a job that closes it with its parent; its output comes back through
//      two named pipes, its exit code is the parent's. RunDetached(). A child that cannot be started so: nothing is drawn.
//      (LockSetForegroundWindow cannot help: only the foreground process may call it.)
//   2. the window: WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, WS_DISABLED, off screen, never shown, WM_MOUSEACTIVATE eaten;
//   3. a thread CBT hook refuses HCBT_ACTIVATE and HCBT_SETFOCUS for the drawing thread's windows, whoever asks; each refusal
//      is counted and its caller's module named once on stderr ("flbench: refused an activation ...").
//   Opt-in (FLBENCH_PRIVATE_DESKTOP=1): the child is started on the private desktop WinSta0\flbench_private instead and each
//      device entry moves its thread there. Plain Direct3D 9 makes no device there (a 0x0 display mode; 348_), so it is off
//      by default; Direct3D 9Ex does.
// tests\game\bench_nofocus.ps1 proves it: a watcher on the maintainer's desktop across hundreds of draws of both device paths.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wbemidl.h>

#include <fcntl.h>
#include <io.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

namespace classic
{
namespace nofocus
{
inline const wchar_t* DesktopName() { return L"flbench_private"; }
inline const wchar_t* ChildMark() { return L"FLBENCH_NOFOCUS_CHILD"; } // "private", or "detached <pipe base>"

inline std::wstring Env(const wchar_t* name)
{
    wchar_t b[512] = {};
    const DWORD n = GetEnvironmentVariableW(name, b, 512);
    return n && n < 512 ? b : L"";
}
inline bool PrivateOptIn() { return Env(L"FLBENCH_PRIVATE_DESKTOP") == L"1"; }

inline std::wstring ObjectName(HANDLE h)
{
    wchar_t b[256] = {};
    DWORD n = 0;
    if (!h || !GetUserObjectInformationW(h, UOI_NAME, b, sizeof b - sizeof b[0], &n))
        return L"";
    return b;
}

// the calling thread's desktop (a thread that made no window yet has its process's startup desktop)
inline std::wstring ThreadDesktop() { return ObjectName(GetThreadDesktop(GetCurrentThreadId())); }
inline bool OnPrivateDesktop() { return ThreadDesktop() == DesktopName(); }

// the private desktop of this process's window station; nullptr with the error in `why`
inline HDESK Desktop(std::string& why)
{
    HDESK d = CreateDesktopW(DesktopName(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!d)
    {
        char b[96];
        sprintf_s(b, "CreateDesktop flbench_private refused (error %lu)", GetLastError());
        why = b;
    }
    return d;
}

// Opt-in: the calling thread onto the private desktop before a device entry loads a graphics DLL (a no-op by default)
inline bool EnterPrivateDesktop(std::string& why)
{
    if (!PrivateOptIn() || OnPrivateDesktop())
        return true;
    static HDESK desk = nullptr; // (one handle for the process: the desktop lives as long as it)
    if (!desk && !(desk = Desktop(why)))
        return false;
    if (!SetThreadDesktop(desk))
    {
        char b[160];
        sprintf_s(b, "this thread cannot move to the private desktop (SetThreadDesktop error %lu: it owns a window or a hook)", GetLastError());
        why = b;
        return false;
    }
    return OnPrivateDesktop() || (why = "the thread is not on the private desktop after SetThreadDesktop", false);
}

// ---- lock 1

inline bool IsChild() { return !Env(ChildMark()).empty(); }

// in the detached child: stdout / stderr to the parent's pipes (before anything is printed)
inline void AttachPipes()
{
    const std::wstring m = Env(ChildMark());
    if (m.rfind(L"detached ", 0) != 0)
        return;
    const std::wstring base = m.substr(9);
    const wchar_t* tails[2] = {L"_out", L"_err"};
    const DWORD ids[2] = {STD_OUTPUT_HANDLE, STD_ERROR_HANDLE};
    FILE* streams[2] = {stdout, stderr};
    for (int i = 0; i < 2; ++i)
    {
        HANDLE h = CreateFileW((base + tails[i]).c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        SetStdHandle(ids[i], h);
        // a detached process's stdout / stderr start with no descriptor (-2): give each one (NUL), then point it at the pipe
        FILE* f = nullptr;
        _wfreopen_s(&f, L"NUL", L"w", streams[i]);
        const int fd = _open_osfhandle(reinterpret_cast<intptr_t>(h), _O_WRONLY | _O_TEXT);
        if (fd >= 0 && _fileno(streams[i]) >= 0)
        {
            _dup2(fd, _fileno(streams[i]));
            _close(fd);
            setvbuf(streams[i], nullptr, i ? _IONBF : _IOFBF, i ? 0 : 1 << 14);
        }
    }
}

struct Pump
{
    HANDLE pipe, to;
};
inline DWORD WINAPI PumpThread(void* p)
{
    const Pump* q = static_cast<const Pump*>(p);
    if (!ConnectNamedPipe(q->pipe, nullptr) && GetLastError() != ERROR_PIPE_CONNECTED)
        return 1;
    char b[4096];
    DWORD n = 0, w = 0;
    while (ReadFile(q->pipe, b, sizeof b, &n, nullptr) && n)
        if (q->to && q->to != INVALID_HANDLE_VALUE)
            WriteFile(q->to, b, n, &w, nullptr);
    return 0;
}

template <typename T> void Release(T*& p)
{
    if (p)
        p->Release();
    p = nullptr;
}

// ---- a draw that fails is named (28 Nov 2026: three proof pictures were never drawn and nothing said why. 09:57:42, VAN
// 1280x800 hud2docked's third warm draw: std::bad_alloc in the page's JSON while Windows said "Your system is low on virtual
// memory" and two other processes (a unit test, a renderer) aborted the same second: the machine's commit was spent, the
// process held 74 MB; 17:50:42-52, VAN 3840x2160 docked0 frames 16-20: the device or its read-back refused, its message
// filtered out of check.txt. The crash dump named the first; these lines name the next one without a dump)

// The machine's memory as Windows counts it: commit free of its limit, physical free, this process's address space free
inline std::string MemoryNote()
{
    MEMORYSTATUSEX m = {};
    m.dwLength = sizeof m;
    if (!GlobalMemoryStatusEx(&m))
        return "memory: not read";
    char b[200];
    sprintf_s(b, "memory: commit %llu MB free of %llu MB, physical %llu MB free, this process's address space %llu MB free",
              m.ullAvailPageFile >> 20, m.ullTotalPageFile >> 20, m.ullAvailPhys >> 20, m.ullAvailVirtual >> 20);
    return b;
}

// a line on stderr with no allocation (a crash's filter runs on a broken heap)
inline void SayRaw(const char* s)
{
    DWORD w = 0;
    const HANDLE h = GetStdHandle(STD_ERROR_HANDLE);
    if (h && h != INVALID_HANDLE_VALUE)
        WriteFile(h, s, static_cast<DWORD>(strlen(s)), &w, nullptr);
}

inline LPTOP_LEVEL_EXCEPTION_FILTER& PriorFilter()
{
    static LPTOP_LEVEL_EXCEPTION_FILTER f = nullptr;
    return f;
}
// An exception no code caught (an access violation, a C++ exception on another thread): its code, where (module + offset)
// and the memory, on stderr, then the filter before it (the C runtime's: terminate, abort) and the system's own handling
// (Windows Error Reporting's dump; the exit code stays the exception's)
inline LONG WINAPI CrashFilter(EXCEPTION_POINTERS* ep)
{
    static volatile LONG once = 0;
    if (InterlockedExchange(&once, 1))
        return PriorFilter() ? PriorFilter()(ep) : EXCEPTION_CONTINUE_SEARCH;
    const DWORD code = ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionCode : 0;
    void* at = ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionAddress : nullptr;
    char mod[MAX_PATH] = "(no module)";
    HMODULE m = nullptr;
    uintptr_t off = reinterpret_cast<uintptr_t>(at);
    if (at && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                 static_cast<LPCSTR>(at), &m) && m)
    {
        GetModuleFileNameA(m, mod, MAX_PATH);
        off -= reinterpret_cast<uintptr_t>(m);
    }
    char b[MAX_PATH + 400];
    sprintf_s(b, "flbench: CRASHED: exception 0x%08lX at %s+0x%llX (nothing drawn); %s\n", code, mod,
              static_cast<unsigned long long>(off), MemoryNote().c_str());
    SayRaw(b);
    return PriorFilter() ? PriorFilter()(ep) : EXCEPTION_CONTINUE_SEARCH;
}
inline void NameCrashes() { PriorFilter() = SetUnhandledExceptionFilter(CrashFilter); }

// The exit code of a process an exception ended (an NTSTATUS error: 0xC0000005 an access violation, 0xC0000409 a fast fail,
// which is also how abort() ends a process), named for the parent's stderr; "" for a code the program returned
inline std::string ExitCrashName(DWORD code)
{
    if (code < 0xC0000000ul)
        return "";
    char b[400];
    sprintf_s(b, "flbench: the drawing process ended by exception 0x%08lX%s (nothing drawn; a crash, its dump in Windows Error "
                 "Reporting's folders); %s\n",
              code, code == 0xC0000005ul ? " (access violation)" : code == 0xC0000409ul ? " (fast fail: abort, a stack check or an invalid parameter)" : "",
              MemoryNote().c_str());
    return b;
}

// Win32_Process.Create: the command line in `dir`, detached and suspended, with this process's environment plus `mark`.
// The new process id, or 0 with the reason in `why`.
inline DWORD WmiCreate(const std::wstring& line, const std::wstring& dir, const std::wstring& mark, std::string& why)
{
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    CoInitializeSecurity(nullptr, -1, nullptr, nullptr, RPC_C_AUTHN_LEVEL_DEFAULT, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE, nullptr);
    IWbemLocator* loc = nullptr;
    IWbemServices* svc = nullptr;
    IWbemClassObject *procClass = nullptr, *inDef = nullptr, *in = nullptr, *startClass = nullptr, *start = nullptr, *out = nullptr;
    DWORD pid = 0;
    HRESULT hr = CoCreateInstance(__uuidof(WbemLocator), nullptr, CLSCTX_INPROC_SERVER, __uuidof(IWbemLocator), reinterpret_cast<void**>(&loc));
    BSTR ns = SysAllocString(L"ROOT\\CIMV2"), cls = SysAllocString(L"Win32_Process"), method = SysAllocString(L"Create"),
         startName = SysAllocString(L"Win32_ProcessStartup");
    if (SUCCEEDED(hr))
        hr = loc->ConnectServer(ns, nullptr, nullptr, nullptr, 0, nullptr, nullptr, &svc);
    if (SUCCEEDED(hr))
        hr = CoSetProxyBlanket(svc, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE);
    if (SUCCEEDED(hr))
        hr = svc->GetObject(cls, 0, nullptr, &procClass, nullptr);
    if (SUCCEEDED(hr))
        hr = procClass->GetMethod(method, 0, &inDef, nullptr);
    if (SUCCEEDED(hr))
        hr = inDef->SpawnInstance(0, &in);
    if (SUCCEEDED(hr))
        hr = svc->GetObject(startName, 0, nullptr, &startClass, nullptr);
    if (SUCCEEDED(hr))
        hr = startClass->SpawnInstance(0, &start);
    if (SUCCEEDED(hr))
    {
        VARIANT v;
        VariantInit(&v);
        v.vt = VT_I4, v.lVal = 4 /* CREATE_SUSPENDED */ | 8 /* DETACHED_PROCESS */;
        start->Put(L"CreateFlags", 0, &v, 0);
        v.lVal = SW_HIDE;
        start->Put(L"ShowWindow", 0, &v, 0);
        // this process's environment (WMI would give the user's default one), the child's mark added
        std::vector<std::wstring> env;
        if (wchar_t* block = GetEnvironmentStringsW())
        {
            for (const wchar_t* p = block; *p; p += wcslen(p) + 1)
                if (*p != L'=' && _wcsnicmp(p, L"FLBENCH_NOFOCUS_CHILD=", 22))
                    env.push_back(p);
            FreeEnvironmentStringsW(block);
        }
        env.push_back(std::wstring(ChildMark()) + L"=" + mark);
        SAFEARRAY* sa = SafeArrayCreateVector(VT_BSTR, 0, static_cast<ULONG>(env.size()));
        for (LONG i = 0; sa && i < static_cast<LONG>(env.size()); ++i)
        {
            BSTR s = SysAllocString(env[i].c_str());
            SafeArrayPutElement(sa, &i, s);
            SysFreeString(s);
        }
        VARIANT e;
        VariantInit(&e);
        e.vt = VT_ARRAY | VT_BSTR, e.parray = sa;
        hr = start->Put(L"EnvironmentVariables", 0, &e, 0);
        VariantClear(&e);
        VARIANT s;
        VariantInit(&s);
        s.vt = VT_UNKNOWN, s.punkVal = start;
        start->AddRef();
        if (SUCCEEDED(hr))
            hr = in->Put(L"ProcessStartupInformation", 0, &s, 0);
        VariantClear(&s);
        VARIANT c;
        VariantInit(&c);
        c.vt = VT_BSTR, c.bstrVal = SysAllocString(line.c_str());
        if (SUCCEEDED(hr))
            hr = in->Put(L"CommandLine", 0, &c, 0);
        VariantClear(&c);
        c.vt = VT_BSTR, c.bstrVal = SysAllocString(dir.c_str());
        if (SUCCEEDED(hr))
            hr = in->Put(L"CurrentDirectory", 0, &c, 0);
        VariantClear(&c);
    }
    if (SUCCEEDED(hr))
        hr = svc->ExecMethod(cls, method, 0, nullptr, in, &out, nullptr);
    if (SUCCEEDED(hr) && out)
    {
        VARIANT r, p;
        VariantInit(&r), VariantInit(&p);
        out->Get(L"ReturnValue", 0, &r, nullptr, nullptr);
        out->Get(L"ProcessId", 0, &p, nullptr, nullptr);
        if (r.vt == VT_I4 && r.lVal == 0 && p.vt == VT_I4)
            pid = static_cast<DWORD>(p.lVal);
        else
        {
            char b[96];
            sprintf_s(b, "Win32_Process.Create returned %ld", r.vt == VT_I4 ? r.lVal : -1L);
            why = b;
        }
        VariantClear(&r), VariantClear(&p);
    }
    else if (FAILED(hr))
    {
        char b[96];
        sprintf_s(b, "WMI refused (0x%08lX)", static_cast<unsigned long>(hr));
        why = b;
    }
    Release(out), Release(start), Release(startClass), Release(in), Release(inDef), Release(procClass), Release(svc), Release(loc);
    SysFreeString(ns), SysFreeString(cls), SysFreeString(method), SysFreeString(startName);
    if (SUCCEEDED(co))
        CoUninitialize();
    return pid;
}

// Lock 1: this command line again, as a child no foreground process started; its exit code. 1 (nothing drawn) when it cannot be.
inline int RunDetached()
{
    wchar_t dirBuf[MAX_PATH * 2] = {};
    GetCurrentDirectoryW(MAX_PATH * 2, dirBuf);
    wchar_t base[96];
    swprintf_s(base, L"\\\\.\\pipe\\flbench_%lu_%llu", GetCurrentProcessId(), static_cast<unsigned long long>(GetTickCount64()));
    HANDLE pipes[2] = {};
    Pump pumps[2] = {};
    HANDLE threads[2] = {};
    const wchar_t* tails[2] = {L"_out", L"_err"};
    const DWORD ids[2] = {STD_OUTPUT_HANDLE, STD_ERROR_HANDLE};
    fflush(stdout), fflush(stderr);
    for (int i = 0; i < 2; ++i)
    {
        pipes[i] = CreateNamedPipeW((std::wstring(base) + tails[i]).c_str(), PIPE_ACCESS_INBOUND | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                    PIPE_TYPE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 0, 1 << 16, 0, nullptr);
        if (pipes[i] == INVALID_HANDLE_VALUE)
            return fprintf(stderr, "flbench: refused: no pipe for the detached draw (error %lu): nothing drawn\n", GetLastError()), 1;
        pumps[i] = {pipes[i], GetStdHandle(ids[i])};
        threads[i] = CreateThread(nullptr, 0, PumpThread, &pumps[i], 0, nullptr);
    }
    std::string why;
    const DWORD pid = WmiCreate(GetCommandLineW(), dirBuf, std::wstring(L"detached ") + base, why);
    HANDLE proc = pid ? OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_QUOTA | PROCESS_TERMINATE |
                                        PROCESS_SUSPEND_RESUME, FALSE, pid)
                      : nullptr;
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    bool held = false;
    if (proc && job)
    {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {};
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        held = SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li) && AssignProcessToJobObject(job, proc);
    }
    using ResumeFn = LONG(NTAPI*)(HANDLE);
    const auto resume = reinterpret_cast<ResumeFn>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtResumeProcess"));
    int code = 1;
    std::string crashed;
    if (!proc || !held || !resume || resume(proc) < 0)
    {
        if (proc)
            TerminateProcess(proc, 1);
        fprintf(stderr, "flbench: refused: the draw could not start detached from the foreground (%s): nothing drawn\n",
                !pid ? why.c_str() : !proc ? "no handle to it" : !held ? "no job to hold it" : "not resumed");
    }
    else
    {
        WaitForSingleObject(proc, INFINITE);
        DWORD c = 1;
        GetExitCodeProcess(proc, &c);
        code = static_cast<int>(c);
        crashed = ExitCrashName(c);
    }
    // the pipes drain when the child's ends close; a child that never connected leaves its pump waiting: cut it
    if (WaitForMultipleObjects(2, threads, TRUE, 3000) != WAIT_OBJECT_0)
        for (HANDLE p : pipes)
            CancelIoEx(p, nullptr), DisconnectNamedPipe(p);
    for (int i = 0; i < 2; ++i)
    {
        WaitForSingleObject(threads[i], 1000);
        CloseHandle(threads[i]);
        CloseHandle(pipes[i]);
    }
    if (proc)
        CloseHandle(proc);
    if (job)
        CloseHandle(job);
    if (!crashed.empty()) // (after the child's own lines: its CRASHED line, when its filter ran, comes first)
        fputs(crashed.c_str(), stderr);
    return code;
}

// Opt-in variant of lock 1: the child on the private desktop (lpDesktop), its std handles inherited
inline int RunOnPrivateDesktop()
{
    std::string why;
    HDESK desk = Desktop(why);
    if (!desk)
        return fprintf(stderr, "flbench: refused: %s: nothing drawn\n", why.c_str()), 1;
    std::wstring station = ObjectName(GetProcessWindowStation());
    std::wstring where = (station.empty() ? std::wstring(L"WinSta0") : station) + L"\\" + DesktopName();
    wchar_t exe[MAX_PATH * 2] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH * 2);
    std::wstring line = GetCommandLineW();
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    si.lpDesktop = &where[0];
    si.dwFlags = STARTF_USESTDHANDLES;
    HANDLE* std3[3] = {&si.hStdInput, &si.hStdOutput, &si.hStdError};
    const DWORD ids[3] = {STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, STD_ERROR_HANDLE};
    for (int i = 0; i < 3; ++i)
    {
        HANDLE h = GetStdHandle(ids[i]);
        if (h && h != INVALID_HANDLE_VALUE)
            SetHandleInformation(h, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
        *std3[i] = h;
    }
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (job)
    {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {};
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
    }
    SetEnvironmentVariableW(ChildMark(), L"private");
    PROCESS_INFORMATION pi = {};
    const BOOL ok = CreateProcessW(exe, &line[0], nullptr, nullptr, TRUE, CREATE_SUSPENDED, nullptr, nullptr, &si, &pi);
    SetEnvironmentVariableW(ChildMark(), nullptr);
    DWORD code = 1;
    if (!ok)
        fprintf(stderr, "flbench: refused: cannot start the draw on the private desktop (CreateProcess error %lu)\n", GetLastError());
    else
    {
        if (job)
            AssignProcessToJobObject(job, pi.hProcess);
        ResumeThread(pi.hThread);
        WaitForSingleObject(pi.hProcess, INFINITE);
        GetExitCodeProcess(pi.hProcess, &code);
        fputs(ExitCrashName(code).c_str(), stderr);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    if (job)
        CloseHandle(job);
    CloseDesktop(desk);
    return static_cast<int>(code);
}

// classic::Main's first step: the parent starts the child and returns its exit code (true); the child goes on (false)
inline bool Relaunch(int& code)
{
    if (IsChild())
    {
        AttachPipes();
        NameCrashes();
        if (Env(ChildMark()) == L"private" && !OnPrivateDesktop())
        {
            fprintf(stderr, "flbench: refused: started for the private desktop but on \"%ls\": nothing drawn\n", ThreadDesktop().c_str());
            code = 1;
            return true;
        }
        return false;
    }
    code = PrivateOptIn() ? RunOnPrivateDesktop() : RunDetached();
    return true;
}

// ---- locks 2 and 3

inline long& Refused()
{
    static long n = 0;
    return n;
}

// the first module outside user32 / win32u / ntdll / kernel* / this program on the stack: the one that asked
inline void NameCaller(const char* what)
{
    void* frames[48] = {};
    const USHORT n = RtlCaptureStackBackTrace(2, 48, frames, nullptr);
    const HMODULE self = GetModuleHandleA(nullptr);
    char found[MAX_PATH] = "(unknown)";
    for (USHORT i = 0; i < n; ++i)
    {
        HMODULE m = nullptr;
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                static_cast<LPCSTR>(frames[i]), &m) || !m || m == self)
            continue;
        char path[MAX_PATH] = {};
        GetModuleFileNameA(m, path, MAX_PATH);
        const char* b = strrchr(path, '\\');
        b = b ? b + 1 : path;
        if (!_stricmp(b, "user32.dll") || !_stricmp(b, "win32u.dll") || !_stricmp(b, "ntdll.dll") || !_strnicmp(b, "kernel", 6))
            continue;
        strncpy_s(found, b, _TRUNCATE);
        break;
    }
    fprintf(stderr, "flbench: refused an %s of the hidden device window (asked by %s)\n", what, found);
}

inline LRESULT CALLBACK Cbt(int code, WPARAM wp, LPARAM lp)
{
    if (code == HCBT_ACTIVATE || code == HCBT_SETFOCUS)
    {
        if (++Refused() <= 1)
            NameCaller(code == HCBT_ACTIVATE ? "activation" : "focus");
        return 1; // nonzero: the window is not activated / given the focus
    }
    return CallNextHookEx(nullptr, code, wp, lp);
}

inline void Guard()
{
    static HHOOK hook = nullptr;
    if (!hook)
        hook = SetWindowsHookExA(WH_CBT, Cbt, nullptr, GetCurrentThreadId());
}

inline LRESULT CALLBACK Proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_MOUSEACTIVATE)
        return MA_NOACTIVATEANDEAT;
    return DefWindowProcA(w, m, wp, lp);
}

// the device window: one per class name and process; never shown, never activatable (nullptr, reason on stderr, when the
// private desktop is asked for and this thread cannot be moved there: the device is then refused, nothing drawn)
inline HWND HiddenWindow(const char* className)
{
    std::string why;
    if (!EnterPrivateDesktop(why))
        return fprintf(stderr, "flbench: refused the device window: %s\n", why.c_str()), nullptr;
    Guard();
    WNDCLASSA wc = {};
    wc.lpfnWndProc = Proc;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = className;
    RegisterClassA(&wc);
    return CreateWindowExA(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, className, "", WS_POPUP | WS_DISABLED, -32000, -32000, 1, 1,
                           nullptr, nullptr, wc.hInstance, nullptr);
}
} // namespace nofocus
} // namespace classic
