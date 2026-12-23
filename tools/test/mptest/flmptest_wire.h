// flmptest_wire.h - TEST-ONLY, part of flmptest.dll (included inside flmptest.cpp's unnamed namespace, after its Log and
// Detour). 4. The wire tap (Freelancer.exe processes with FLVIBED_WIRETAP set; audit 185_ U0).
// What a multiplayer client asks of the server, one line per call, for the multiplayer screens' net (tests\game\mp_pages.ps1):
// every request goes through the two interfaces Freelancer.exe keeps at [0x67ECD0] (IServer) and [0x67ECD4] (IChatServer),
// which 0x5A8080 fills from RemoteServer.dll (multiplayer) or Server.dll (single player) at 0x5A8129 / 0x5A8133, the only
// writers of a non-null value (0x5A80CA, 0x5A8813, 0x5A8908 clear them; research\game\disasm\Freelancer.asm). A detour on the
// next instruction (0x5A8138 `mov eax,[0x67ECD0]`, 5 bytes, checked before the patch) swaps each object's vtable pointer for
// a copy whose every slot is a thunk: the call is logged, then goes on to the game's own function with the stack as the
// caller made it (nothing is called, changed or sent by the tap). Only RemoteServer.dll's objects are tapped: single
// player stays untouched (FLvibed's own Server.dll slot hooks keep working there).
// A line: "wire <iface> +0x<slot> bytes=<n> ret=<eax> args=<dwords> [p<i>=<hex>]": n = the bytes the function took off the
// stack (measured: the stack pointer after its return), so args shows exactly its arguments; a readable pointer argument
// shows its first 48 bytes as they were at the call, SubmitChat (chat +0x0) its whole message (size = argument 2, up
// to 512 bytes). Nested calls (a slot calling another slot) are not logged; a slot called more than kQuiet times is
// counted only from then on (a line at each power of two): what a frame sends without a screen's action.
namespace wire
{
constexpr int kQuiet = 40;
constexpr int kArgs = 8;
constexpr int kPeek = 48;
constexpr int kChatMax = 512;

struct Slot
{
    void* target;
    const char* iface;
    unsigned offset;
    long calls;
};

struct Frame
{
    Slot* slot;
    DWORD ret;
    DWORD espEntry;
    DWORD args[kArgs];
    int peekLen[kArgs];
    BYTE peek[kArgs][kPeek];
    int chatLen;
    BYTE chat[kChatMax];
};

CRITICAL_SECTION g_cs;
FILE* g_file = nullptr;
DWORD g_t0 = 0;
thread_local int t_depth = 0;
thread_local Frame t_frame;

void Line(const char* text)
{
    EnterCriticalSection(&g_cs);
    if (g_file)
    {
        fprintf(g_file, "%lu t=%lu %s\n", GetCurrentProcessId(), GetTickCount() - g_t0, text);
        fflush(g_file);
    }
    LeaveCriticalSection(&g_cs);
}

// how many bytes from p can be read now (0 = none): committed, readable, not a guard page, up to `want`
int Readable(DWORD p, int want)
{
    if (p < 0x10000)
        return 0;
    MEMORY_BASIC_INFORMATION mb;
    if (!VirtualQuery(reinterpret_cast<void*>(p), &mb, sizeof mb) || mb.State != MEM_COMMIT)
        return 0;
    const DWORD ok = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                     PAGE_EXECUTE_WRITECOPY;
    if (!(mb.Protect & ok) || (mb.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
        return 0;
    DWORD end = reinterpret_cast<DWORD>(mb.BaseAddress) + static_cast<DWORD>(mb.RegionSize);
    DWORD left = end - p;
    return static_cast<int>(left < static_cast<DWORD>(want) ? left : static_cast<DWORD>(want));
}

void Hex(std::string& out, const BYTE* p, int n)
{
    static const char kDigits[] = "0123456789abcdef";
    for (int i = 0; i < n; ++i)
    {
        out += kDigits[p[i] >> 4];
        out += kDigits[p[i] & 15];
    }
}

// frame[0] = the Slot the thunk pushed, frame[1] = the caller's return address, frame[2..] = the arguments.
// Returns the game's function; for a logged call the return address is pointed at Post (the caller's kept in t_frame).
void Post();
void* __cdecl TapEnter(DWORD* frame)
{
    Slot* s = reinterpret_cast<Slot*>(frame[0]);
    if (t_depth > 0)
        return s->target;
    long n = InterlockedIncrement(&s->calls);
    if (n > kQuiet)
    {
        if ((n & (n - 1)) == 0)
        {
            char line[128];
            snprintf(line, sizeof line, "wire %s +0x%x quiet: %ld calls so far", s->iface, s->offset, n);
            Line(line);
        }
        return s->target;
    }
    Frame& f = t_frame;
    f.slot = s;
    f.ret = frame[1];
    f.espEntry = reinterpret_cast<DWORD>(frame + 1);
    for (int i = 0; i < kArgs; ++i)
    {
        f.args[i] = frame[2 + i];
        f.peekLen[i] = Readable(f.args[i], kPeek);
        if (f.peekLen[i])
            memcpy(f.peek[i], reinterpret_cast<void*>(f.args[i]), f.peekLen[i]);
    }
    f.chatLen = 0;
    if (s->offset == 0 && !strcmp(s->iface, "chat") && f.args[1] > 0)
    {
        int want = f.args[1] < static_cast<DWORD>(kChatMax) ? static_cast<int>(f.args[1]) : kChatMax;
        f.chatLen = Readable(f.args[2], want);
        if (f.chatLen)
            memcpy(f.chat, reinterpret_cast<void*>(f.args[2]), f.chatLen);
    }
    t_depth = 1;
    frame[1] = reinterpret_cast<DWORD>(&Post);
    return s->target;
}

// After the game's function returned to Post: espAfter is the stack pointer its return left, so its argument bytes are
// espAfter - (espEntry + 4). Returns the caller's own return address.
DWORD __cdecl TapLeave(DWORD result, DWORD espAfter)
{
    Frame& f = t_frame;
    t_depth = 0;
    int bytes = static_cast<int>(espAfter - (f.espEntry + 4));
    int count = bytes / 4;
    if (count < 0 || count > kArgs)
        count = kArgs;
    std::string line;
    char head[160];
    snprintf(head, sizeof head, "wire %s +0x%x bytes=%d ret=%08lx args=", f.slot->iface, f.slot->offset, bytes, result);
    line = head;
    for (int i = 0; i < count; ++i)
    {
        char a[16];
        snprintf(a, sizeof a, "%s%08lx", i ? "," : "", f.args[i]);
        line += a;
    }
    for (int i = 0; i < count; ++i)
        if (f.peekLen[i])
        {
            char p[16];
            snprintf(p, sizeof p, " p%d=", i);
            line += p;
            Hex(line, f.peek[i], f.peekLen[i]);
        }
    if (f.chatLen)
    {
        line += " message=";
        Hex(line, f.chat, f.chatLen);
    }
    Line(line.c_str());
    return f.ret;
}

// The common thunk: [esp] = the Slot, [esp+4] = the caller's return address. TapEnter's answer replaces the Slot and `ret`
// jumps to it with every register (ecx = this) and the stack as the caller left them.
__declspec(naked) void Common()
{
    __asm {
        pushad
        lea eax, [esp + 32]
        push eax
        call TapEnter
        add esp, 4
        mov [esp + 32], eax
        popad
        ret
    }
}

// Where a logged call returns: eax / edx (the result) and every other register kept for the caller.
__declspec(naked) void Post()
{
    __asm {
        push 0
        pushad
        lea ecx, [esp + 36]
        push ecx
        push eax
        call TapLeave
        add esp, 8
        mov [esp + 32], eax
        popad
        ret
    }
}

// A slot already ours: one of the tap's thunks (push imm32; jmp Common). Read from the slot's own bytes: the thunks of
// separate taps are separate allocations, so an address range between them would also take in a DLL loaded between
// (seen: RemoteServer.dll reloaded at a new base on the second connect, its chat object then skipped).
bool IsOurs(void* p)
{
    BYTE* b = static_cast<BYTE*>(p);
    if (Readable(reinterpret_cast<DWORD>(b), 10) < 10 || b[0] != 0x68 || b[5] != 0xE9)
        return false;
    return b + 10 + *reinterpret_cast<int*>(b + 6) == reinterpret_cast<BYTE*>(&Common);
}

HMODULE ModuleOf(void* p)
{
    HMODULE m = nullptr;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       static_cast<const char*>(p), &m);
    return m;
}

bool IsCode(void* p, HMODULE module)
{
    MEMORY_BASIC_INFORMATION mb;
    if (!p || !VirtualQuery(p, &mb, sizeof mb) || mb.State != MEM_COMMIT)
        return false;
    if (!(mb.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
        return false;
    return ModuleOf(p) == module;
}

bool g_pointersOnly = false; // FLVIBED_WIRETAP=pointers: each fill of the two pointers is logged, no vtable is swapped

void Tap(void* object, const char* iface)
{
    char line[512];
    void** vt = object ? *static_cast<void***>(object) : nullptr;
    HMODULE module = vt ? ModuleOf(vt[0]) : nullptr;
    char path[MAX_PATH] = "";
    if (module)
        GetModuleFileNameA(module, path, MAX_PATH);
    const char* name = strrchr(path, '\\') ? strrchr(path, '\\') + 1 : path;
    // every fill, whatever follows: the object, its vtable, the module its first slot lives in
    snprintf(line, sizeof line, "wire set %s: object=%p vtable=%p first slot in %s%s", iface, object, static_cast<void*>(vt),
             vt && IsOurs(vt[0]) ? "the tap (already tapped)" : (*name ? name : "-"), g_pointersOnly ? " (pointers only)" : "");
    Line(line);
    if (!vt || g_pointersOnly || IsOurs(vt[0]))
        return;
    if (_stricmp(name, "RemoteServer.dll"))
    {
        snprintf(line, sizeof line, "wire %s: not tapped (%s, not RemoteServer.dll)", iface, name);
        Line(line);
        return;
    }
    int count = 0;
    while (count < 256 && IsCode(vt[count], module))
        ++count;
    // the copy keeps the entry before the table (the class's type information, for a dynamic_cast)
    auto copy = static_cast<void**>(VirtualAlloc(nullptr, (count + 1) * sizeof(void*), MEM_COMMIT, PAGE_READWRITE));
    auto slots = static_cast<Slot*>(VirtualAlloc(nullptr, count * sizeof(Slot), MEM_COMMIT, PAGE_READWRITE));
    auto code = static_cast<BYTE*>(VirtualAlloc(nullptr, count * 10, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!copy || !slots || !code)
    {
        snprintf(line, sizeof line, "wire %s: NOT tapped (no memory)", iface);
        Line(line);
        return;
    }
    copy[0] = vt[-1];
    for (int i = 0; i < count; ++i)
    {
        slots[i] = Slot{vt[i], iface, static_cast<unsigned>(i * 4), 0};
        BYTE* t = code + i * 10;
        t[0] = 0x68; // push imm32 (the Slot)
        *reinterpret_cast<Slot**>(t + 1) = &slots[i];
        t[5] = 0xE9; // jmp Common
        *reinterpret_cast<int*>(t + 6) = static_cast<int>(reinterpret_cast<BYTE*>(&Common) - (t + 10));
        copy[i + 1] = t;
    }
    DWORD old;
    VirtualProtect(code, count * 10, PAGE_EXECUTE_READ, &old);
    FlushInstructionCache(GetCurrentProcess(), code, count * 10);
    *static_cast<void***>(object) = copy + 1;
    snprintf(line, sizeof line, "wire %s: tapped, %d slots of %s (test-only: logged, then the game's own function)", iface,
             count, name);
    Line(line);
}

void __cdecl OnServerSet()
{
    Tap(*reinterpret_cast<void**>(0x67ECD0), "server");
    Tap(*reinterpret_cast<void**>(0x67ECD4), "chat");
}

// At 0x5A8138, after both stores: the tap, then the instruction the detour replaced, then on at 0x5A813D.
__declspec(naked) void ServerSet()
{
    __asm {
        pushad
        call OnServerSet
        popad
        mov eax, dword ptr ds:[0x67ECD0]
        push 0x5A813D
        ret
    }
}

void Start(const std::string& root, const char* mode)
{
    InitializeCriticalSection(&g_cs);
    g_t0 = GetTickCount();
    g_file = fopen((root + "\\wire.log").c_str(), "a");
    BYTE* at = reinterpret_cast<BYTE*>(0x5A8138);
    static const BYTE kWant[5] = {0xA1, 0xD0, 0xEC, 0x67, 0x00}; // mov eax, [0x67ECD0]
    if (!g_file)
    {
        Log("wire tap: wire.log cannot be opened: NOT tapped");
        return;
    }
    if (Readable(reinterpret_cast<DWORD>(at), 5) < 5 || memcmp(at, kWant, 5))
    {
        Log("wire tap: Freelancer.exe 0x5A8138 is not the expected mov eax,[0x67ECD0]: NOT tapped");
        Line("wire: NOT tapped (0x5A8138 differs)");
        return;
    }
    g_pointersOnly = !_stricmp(mode, "pointers");
    Detour(at, reinterpret_cast<void*>(&ServerSet));
    Log(g_pointersOnly ? "wire tap on (FLVIBED_WIRETAP=pointers): each fill of the server pointers -> wire.log, nothing swapped"
                       : "wire tap on (FLVIBED_WIRETAP): every IServer / IChatServer call of RemoteServer.dll's objects -> wire.log");
    Line(g_pointersOnly ? "wire: on (pointers only)" : "wire: on");
}
} // namespace wire
