// The letters' own worker (letterworker.h).
#include "letterworker.h"

#include "clock.h"
#include "log.h"
#include "workerguard.h"

#include <windows.h>

#include <deque>
#include <utility>

namespace letterworker
{
namespace
{
SRWLOCK g_lock = SRWLOCK_INIT;
CONDITION_VARIABLE g_wake = CONDITION_VARIABLE_INIT;
std::deque<std::function<void()>> g_jobs;
HANDLE g_thread = nullptr;
unsigned g_life = 0; // (a thread told to end and one started after it are two)
bool g_faulted = false;
workerguard::Fault g_fault;
struct Start
{
    HMODULE self = nullptr;
    unsigned life = 0;
};

DWORD WINAPI Worker(LPVOID p)
{
    const Start start = *static_cast<Start*>(p);
    delete static_cast<Start*>(p);
    for (;;)
    {
        std::function<void()> job;
        AcquireSRWLockExclusive(&g_lock);
        while (g_life == start.life && g_jobs.empty())
            SleepConditionVariableSRW(&g_wake, &g_lock, INFINITE, 0);
        const bool end = g_life != start.life;
        if (!end)
            job = std::move(g_jobs.front()), g_jobs.pop_front();
        ReleaseSRWLockExclusive(&g_lock);
        if (end)
            break;
        if (!workerguard::Call("letters", job, g_fault))
        {
            Log("letters: the worker faulted (%s): no new letter is made this session", workerguard::Text(g_fault).c_str());
            AcquireSRWLockExclusive(&g_lock);
            g_faulted = true, g_jobs.clear();
            ReleaseSRWLockExclusive(&g_lock);
            break;
        }
    }
    // (it held its own module: a logic unloaded meanwhile is freed only now, after its last instruction ran)
    FreeLibraryAndExitThread(start.self, 0);
}
thread_local long long g_until = 0; // (Allow's, flclock::CostTicks)
} // namespace

bool Run(std::function<void()> job)
{
    AcquireSRWLockExclusive(&g_lock);
    bool ok = !g_faulted;
    if (ok && !g_thread)
    {
        Start* s = new Start;
        s->life = g_life;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCSTR>(&Worker), &s->self))
            g_thread = CreateThread(nullptr, 0, Worker, s, 0, nullptr);
        if (!g_thread)
        {
            if (s->self)
                FreeLibrary(s->self);
            delete s, ok = false;
        }
    }
    if (ok)
        g_jobs.push_back(std::move(job));
    ReleaseSRWLockExclusive(&g_lock);
    if (ok)
        WakeConditionVariable(&g_wake);
    return ok;
}

void Allow(unsigned ms) { g_until = flclock::CostTicks() + flclock::CostTicksPerSec() * ms / 1000; }
bool Hold(const std::atomic<bool>& done)
{
    while (!done && flclock::CostTicks() < g_until)
        Sleep(1);
    return done;
}

void Stop()
{
    AcquireSRWLockExclusive(&g_lock);
    ++g_life, g_jobs.clear();
    const HANDLE t = std::exchange(g_thread, nullptr);
    ReleaseSRWLockExclusive(&g_lock);
    if (!t)
        return;
    WakeAllConditionVariable(&g_wake);
    WaitForSingleObject(t, 3000); // (one that Windows keeps longer ends by itself, its module held till then)
    CloseHandle(t);
}
} // namespace letterworker
