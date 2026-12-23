// core\workerguard.h (audit 318_): a fault in a guarded build is caught and described on the thread it ran on, a build that
// runs through answers true and leaves the fault empty, a callable with captures runs, a planted fault is a real one, and the
// plant's list matches whole names only.
#include "test.h"

#include "common.h"
#include "workerguard.h"

namespace
{
int g_ran = 0;
void Faults(void*)
{
    ++g_ran;
    *reinterpret_cast<volatile int*>(0x10) = 1;
}
DWORD WINAPI OnAThread(void* out)
{
    workerguard::Fault f;
    const bool ok = workerguard::Run("test", Faults, nullptr, f);
    *static_cast<DWORD*>(out) = ok ? 0 : f.code;
    return 0;
}
} // namespace

void Test_workerguard()
{
    workerguard::Fault f;
    CHECK(!workerguard::Run("test", Faults, nullptr, f));
    CHECK(g_ran == 1 && f.code == EXCEPTION_ACCESS_VIOLATION && f.at != nullptr);
    CHECK(workerguard::Text(f).find("code C0000005 at ") == 0);

    int sum = 0;
    workerguard::Fault none;
    CHECK(workerguard::Call("test", [&sum] { sum += 2; }, none));
    CHECK(sum == 2 && none.code == 0 && none.at == nullptr);

    // on a thread of its own (a worker's case): the thread ends normally, the code handed back
    DWORD code = 0;
    if (HANDLE t = CreateThread(nullptr, 0, OnAThread, &code, 0, nullptr))
    {
        WaitForSingleObject(t, 10000);
        CloseHandle(t);
    }
    CHECK(code == EXCEPTION_ACCESS_VIOLATION);

    // the plant: whole names only, the test's list before the environment's; a planted fault is caught like any other
    CHECK(workerguard::Names("hitlook,flicons", "flicons") && workerguard::Names("hitlook", "hitlook"));
    CHECK(!workerguard::Names("hitlooks", "hitlook") && !workerguard::Names("", "hitlook") && !workerguard::Names("a,b", "ab"));
    workerguard::g_plantForTest = "test";
    workerguard::Fault planted;
    sum = 0;
    CHECK(!workerguard::Call("test", [&sum] { sum = 1; }, planted));
    CHECK(sum == 0 && planted.code == EXCEPTION_ACCESS_VIOLATION);
    workerguard::Fault other;
    CHECK(workerguard::Call("other", [&sum] { sum = 1; }, other) && sum == 1);
    workerguard::g_plantForTest = nullptr;
}
