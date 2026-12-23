// Linked only into build\testubsan\fltest.exe (build.cmd testubsan; offline unit C2).
// The UndefinedBehaviorSanitizer is built in trap mode (no runtime library: clang-cl ships none for 32-bit), so a check that fails
// executes a trap instruction and the process dies with STATUS_ILLEGAL_INSTRUCTION and no message. This handler runs first: it
// prints which check failed (the kind is encoded in the trap instruction) and the source line and the callers from the PDB, then
// ends the process with a nonzero code (0x0BAD = 2989). The kind and the function are exact; the LINE is the nearest debug line of
// the trap's code, which clang puts at the end of the function, so it can be another statement's: to find the check, list the source's
// checks of that kind in LLVM IR (clang-cl ... /clang:-S /clang:-emit-llvm: `call void @llvm.ubsantrap(i8 <kind>)`, its !dbg chain
// gives the source lines). An exception nobody handles is reported the same way. Nothing here is part of the shipped DLL.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>
#include <string.h>

#pragma comment(lib, "dbghelp.lib")

namespace {

// One address: the inline frames first (the innermost is clang's trap-reason pseudo function), then the function itself.
void PrintFrame(HANDLE proc, DWORD64 addr) {
    char buf[sizeof(SYMBOL_INFO) + 512];
    SYMBOL_INFO* sym = reinterpret_cast<SYMBOL_INFO*>(buf);
    DWORD inlines = SymAddrIncludeInlineTrace(proc, addr);
    DWORD ctx = 0, idx = 0;
    if (inlines) SymQueryInlineTrace(proc, addr, 0, addr, addr, &ctx, &idx);
    for (DWORD i = 0; i <= inlines; ++i) {
        bool inl = i < inlines;
        memset(buf, 0, sizeof(buf));
        sym->SizeOfStruct = sizeof(SYMBOL_INFO);
        sym->MaxNameLen = 500;
        DWORD64 disp = 0;
        BOOL ok = inl ? SymFromInlineContext(proc, addr, ctx + i, &disp, sym) : SymFromAddr(proc, addr, &disp, sym);
        IMAGEHLP_LINE64 line = {};
        line.SizeOfStruct = sizeof(line);
        DWORD ldisp = 0;
        BOOL lok = inl ? SymGetLineFromInlineContext(proc, addr, ctx + i, 0, &ldisp, &line) : SymGetLineFromAddr64(proc, addr, &ldisp, &line);
        fprintf(stderr, "  %s%s  %s:%lu\n", inl ? "(inlined) " : "", ok ? sym->Name : "?", lok ? line.FileName : "?",
                lok ? (unsigned long)line.LineNumber : 0ul);
    }
}

// A trap (a failed check) or any other crash nobody caught: where, and who called.
LONG WINAPI Report(EXCEPTION_POINTERS* ep) {
    fflush(stdout);
    HANDLE proc = GetCurrentProcess();
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(proc, nullptr, TRUE);
    if (ep->ExceptionRecord->ExceptionCode == EXCEPTION_ILLEGAL_INSTRUCTION)
        fprintf(stderr, "\nUBSAN TRAP (STATUS_ILLEGAL_INSTRUCTION): an undefined-behaviour check failed at %p\n", ep->ExceptionRecord->ExceptionAddress);
    else
        fprintf(stderr, "\nUBSAN RUN CRASHED (exception %08lX): not a failed check, an unhandled fault at %p (access kind %lu, address %p)\n",
                (unsigned long)ep->ExceptionRecord->ExceptionCode, ep->ExceptionRecord->ExceptionAddress,
                (unsigned long)ep->ExceptionRecord->ExceptionInformation[0], (void*)ep->ExceptionRecord->ExceptionInformation[1]);
    PrintFrame(proc, (DWORD64)(uintptr_t)ep->ExceptionRecord->ExceptionAddress);
    fprintf(stderr, "  (rva 0x%lx: llvm-objdump -d --start-address=<0x400000 + rva - 0x40> build\\testubsan\\fltest.exe)\n",
            (unsigned long)((uintptr_t)ep->ExceptionRecord->ExceptionAddress - (uintptr_t)GetModuleHandleA(nullptr)));
    // clang encodes the failed check's kind in the trap itself: `ud1 kind(%eax), %eax` = 0F B9 40 <kind> (clang's SanitizerHandlers.def order)
    const unsigned char* at = static_cast<const unsigned char*>(ep->ExceptionRecord->ExceptionAddress);
    // (kind 0 has no displacement byte: 0F B9 00)
    if (ep->ExceptionRecord->ExceptionCode == EXCEPTION_ILLEGAL_INSTRUCTION && at[0] == 0x0F && at[1] == 0xB9 && (at[2] == 0x40 || at[2] == 0x00)) {
        static const char* const kKind[] = {"signed add overflow", "__builtin_unreachable reached", "cfi", "divide overflow", "dynamic type", "FLOAT TO INT CONVERSION OVERFLOW",
            "function type mismatch", "implicit conversion", "invalid builtin argument", "invalid objc cast", "LOAD OF AN INVALID BOOL / ENUM VALUE", "missing return in a value function",
            "signed multiply overflow", "signed negate overflow", "null passed to a nonnull argument", "null returned from a nonnull function", "nullability arg", "nullability return",
            "ARRAY INDEX OUT OF BOUNDS", "POINTER ARITHMETIC OVERFLOW (or null +/- offset)", "SHIFT OUT OF RANGE", "signed subtract overflow",
            "NULL / MISALIGNED POINTER / OBJECT SIZE", "alignment assumption", "variable-length array size <= 0"};
        const unsigned k = at[2] == 0x40 ? at[3] : 0;
        fprintf(stderr, "  check kind %u: %s\n", k, k < sizeof(kKind) / sizeof(kKind[0]) ? kKind[k] : "unknown");
    }
#ifdef _M_IX86
    CONTEXT c = *ep->ContextRecord;
    STACKFRAME64 f = {};
    f.AddrPC.Offset = c.Eip; f.AddrPC.Mode = AddrModeFlat;
    f.AddrFrame.Offset = c.Ebp; f.AddrFrame.Mode = AddrModeFlat;
    f.AddrStack.Offset = c.Esp; f.AddrStack.Mode = AddrModeFlat;
    fprintf(stderr, "callers:\n");
    for (int n = 0; n < 12 && StackWalk64(IMAGE_FILE_MACHINE_I386, proc, GetCurrentThread(), &f, &c, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr); ++n)
        if (n > 0 && f.AddrPC.Offset) PrintFrame(proc, f.AddrPC.Offset - 1);
#endif
    fflush(stderr);
    TerminateProcess(proc, 0x0BAD);
    return EXCEPTION_CONTINUE_SEARCH;
}

// First chance, but only for the trap: the tests probe bad memory on purpose behind __try, so an access violation is not ours to judge here.
LONG WINAPI OnException(EXCEPTION_POINTERS* ep) {
    return ep->ExceptionRecord->ExceptionCode == EXCEPTION_ILLEGAL_INSTRUCTION ? Report(ep) : EXCEPTION_CONTINUE_SEARCH;
}

struct Install {
    Install() {
        setvbuf(stdout, nullptr, _IONBF, 0);  // a crash must not take the tests' buffered output with it
        AddVectoredExceptionHandler(1, OnException);
        SetUnhandledExceptionFilter(Report);
    }
} g_install;

}  // namespace
