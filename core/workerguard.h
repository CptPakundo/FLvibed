// A background worker's build under a structured fault guard: a fault in it (a reader over a file it did not expect, a bug)
// ends that build, not the game. The worker then hands over "no result" and the game's thread says so once in the log; what
// the player sees is the worker's own not-ready answer, for the session. Header only, in core (the HUD module's workers use
// it too). A fault on the game's thread is the module guard's (core\game\modslots.h); a worker thread has no such frame
// above it, so without this a fault there ends the process.
#pragma once
#include "common.h"

#include <cstdio>
#include <type_traits>

namespace workerguard
{
// What ended a guarded build: the exception's code and address (0 / null: it ran through).
struct Fault
{
    DWORD code = 0;
    const void* at = nullptr;
};

// Test only (the test switch, FLVIBED_TEST=1): FLVIBED_WORKER_FAULT=<name>[,<name>...] in the game's environment plants a
// real fault (a write to address 0x10) at the start of each named worker's guarded build, so the fallback can be proven in
// game. Names: hitlook, flicons, rounds, mapcells, influence, npcicons, navline. Never set on a player's machine; unset, nothing.
// The unit tests plant the same way through this (set before the worker starts; null: the environment's).
inline const char* g_plantForTest = nullptr;
// `list` names `name` ("a,b,c")?
inline bool Names(const std::string& list, const char* name)
{
    return !list.empty() && ("," + list + ",").find("," + std::string(name) + ",") != std::string::npos;
}
inline bool Planted(const char* name)
{
    if (g_plantForTest)
        return Names(g_plantForTest, name);
    return TestSwitch() && Names(EnvVar("FLVIBED_WORKER_FAULT"), name);
}

// The planted fault, a call of its own: clang-cl (the UBSan unit build) catches in a __try only what a called function
// raises, not a faulting instruction in the __try body itself (MSVC catches both).
__declspec(noinline) inline void PlantedFault() { *reinterpret_cast<volatile int*>(0x10) = 1; }

inline int Take(const EXCEPTION_POINTERS* ep, Fault& f)
{
    f.code = ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionCode : 0xFFFFFFFFu;
    f.at = ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionAddress : nullptr;
    return EXCEPTION_EXECUTE_HANDLER;
}

// Runs fn(ctx) on the calling thread; false when it faulted (`f` then says how). The objects of the frames it leaves are not
// destroyed (/EHsc): a faulted build's memory is left as it is, never freed or read again.
inline bool Run(const char* name, void (*fn)(void*), void* ctx, Fault& f)
{
    const bool plant = Planted(name);
    void (*volatile build)(void*) = fn; // (never inlined into the __try body: as PlantedFault)
    __try
    {
        if (plant)
            PlantedFault();
        build(ctx);
        return true;
    }
    __except (Take(GetExceptionInformation(), f))
    {
        return false;
    }
}

// The same for a callable (a lambda with captures).
template <class F> bool Call(const char* name, F&& body, Fault& f)
{
    using Body = std::remove_reference_t<F>;
    return Run(name, [](void* p) { (*static_cast<Body*>(p))(); }, const_cast<void*>(static_cast<const void*>(&body)), f);
}

// "code C0000005 at FLvibed.dll+0x1234" for the log line.
inline std::string Text(const Fault& f)
{
    char b[MAX_PATH + 64];
    HMODULE m = nullptr;
    char path[MAX_PATH] = {};
    if (f.at && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                   static_cast<LPCSTR>(f.at), &m) &&
        GetModuleFileNameA(m, path, MAX_PATH))
    {
        const char* base = strrchr(path, '\\');
        sprintf_s(b, "code %08lX at %s+0x%lX", f.code, base ? base + 1 : path,
                  static_cast<unsigned long>(reinterpret_cast<uintptr_t>(f.at) - reinterpret_cast<uintptr_t>(m)));
    }
    else
        sprintf_s(b, "code %08lX at %p", f.code, f.at);
    return b;
}
} // namespace workerguard
