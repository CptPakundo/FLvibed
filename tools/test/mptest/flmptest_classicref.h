// flmptest_classicref.h - TEST-ONLY, part of flmptest.dll (included inside flmptest.cpp's unnamed namespace, after its Log
// and Detour). 5. The classic HUD's reference capture (Freelancer.exe processes with FLVIBED_CLASSICREF = an output folder;
// audit 326_ / 328_ unit C1, the native bench's drawer). Never in a player install, never on without the variable.
//
// What the native bench's drawer (tools\bench\classic\) is proven against: the game's own interface pass over a FLAT
// backdrop, read back before ReShade (the back buffer before Present, not the window), with every draw call the pass made
// and every control record it drew from.
// - At load: a detour on the mesh holder's loader 0x59EC80 (`MeshLoad`, bool thiscall(holder, file, res2, keep), ret 0Ch;
//   core\flexe.h; checked bytes 6A FF 68 before the patch) records which model file each holder loaded, so the control dump
//   names its models (HD Edition's plugins may swap a file: the record says what really loaded). Then <out>\addr.txt names
//   Arm's address for FLvibed's `call` verb.
// - Arm(colour A, colour B, frames, 0) (cdecl, called through FLvibed's `call`): installs two chained detours, after
//   FLvibed's own (their first instruction is FLvibed's E9 jump, relocated into the trampoline; the original bytes are
//   accepted too): the cursor pass 0x41F150 (`CursorUpdate`); and the UI pass `UiRender` 0x59E300 inside itself, at 0x59E30A
//   (after its entry's hooks: HUD 2's under layer is not part of the capture, audit 335_ UiMidHook). Then for `frames`
//   frames, alternating A and B (0x00RRGGBB): at the UI pass's entry the whole back buffer is cleared to the colour (the 3D
//   scene replaced) and the device's four draw slots (70-73) log every call; at the cursor pass's entry (the UI pass done,
//   before FLvibed's overlays and before the game's cursor) the logging stops and the frame is written:
//     frame_<n>.bmp        the back buffer (resolved by CopyRects into system memory), 32-bit top-down
//     frame_<n>.draws.txt  one line per draw call: kind, counts, FVF, every logged render / stage state, the world, view,
//                          projection and texture transforms, viewport, material, lights, textures (by content hash,
//                          each one's level 0 dumped once as tex_<hash>.bin) and the vertices and indices it drew; before
//                          each 3D view's wire draw a `view` line (the section "the 3D views' wire")
//     frame_<n>.ui.txt     every control of the list 0x67DBE8: record fields, its first 0x100 bytes, the holders inside it
//                          with their model files (the bytes to +0x4C8: `r`, `r2`, `r3`); the UI camera 0x67DBF8 (0xC0 bytes)
//     frame_<n>.probe.txt  only with FLVIBED_CLASSICREF_PROBE: the Direct3D 9 states and the read-back pixels after every
//                          draw and up to the Present (the section "the probe")
//   FLVIBED_CLASSICREF_SYNC set: the back buffer resolved after every logged draw (the section "the probe": the card's
//   resolve of the HD Editions' multisampled surface then follows the calls alone)
//   Then the device's slots are put back. Arm's fourth argument, flags: bit 0 (audit 341_, unit C6: HUD 2 drawn through the
//   native drawer) keeps the logging on through the cursor pass itself - FLvibed's overlays (HUD 2's flight pass, the pad's
//   layer, the subtitles) and the game's cursor - and writes the frame when that pass returns, so the capture holds the game's
//   interface and HUD 2's over pass after it, in the game's order. HUD 2's under pass is not in it: drawn at the UI pass's
//   entry, before 0x59E30A, and cleared by the clear there (the bench matches such a frame by the over pass alone: 326_
//   "PROOFS 3", hud2_native.cpp). Bit 1 (326_ "HUD 2 MENUS"): the clear and the logging start at the UI pass's entry 0x59E300
//   instead (a detour chained after FLvibed's there), so HUD 2's under pass - the skin's glass and plates over the menus and
//   windows - is in the capture too (UiEntryHook; the HUD 2 menu walks set it, the classic proofs never). Bit 2 (plan_050 unit
//   18): in flight the clear and the logging start at WorldUpdate's HUD flushes 0x54B114, before UiRender, so the target's
//   bracket, the off-screen arrows and the lead crosses (queued in the UI update) are in the frame (HudFlushHook; the classic
//   flight walks set it).
//   Throughout the session <out>\library.txt logs Shading's material library (every load and deletion, with the mesh loader's
//   asks and the game's SwappedMaterial texture swaps; "frame <n>" marks each frame written): see "the session's material
//   library" and SwapHook below. <out>\wire.txt logs every build of the 3D views' wire (the ship / target panels): each part's
//   instance, names, equipment and the transform it was built with (the section "the 3D views' wire cache build").
//   The game state is otherwise untouched (no write but the clear and the slots).
//   The text's layout and paint calls go into the draw log too (`textbox`, `textpaint`, `numpaint` lines: the section
//   "the text" below; audit 334_, unit C2).
// The device is read from DALib's pipeline (the IAT slot 0x5C6DE0 -> the pipeline object, its device at +0x130: FindDevice),
// taken when its vtable lies in d3d8.dll / dxwrapper.dll, never called to check it (a reference taken and given back deletes
// HUD 2's state block under HD Edition's dxwrapper: FindDevice). Not there: Arm fails (closed), logged.
// FLVIBED_CLASSICREF_PROBE (audit 326_ "HD DARKENING"): the per-draw probe, the section "the probe" below.
#include "../../bench/classic/d9probe.h"
namespace classicref
{
constexpr u32 FourCC(char a, char b, char c, char d)
{
    return static_cast<u32>(static_cast<BYTE>(a)) | (static_cast<u32>(static_cast<BYTE>(b)) << 8) |
           (static_cast<u32>(static_cast<BYTE>(c)) << 16) | (static_cast<u32>(static_cast<BYTE>(d)) << 24);
}
#define MAKEFOURCC FourCC
std::string g_out;
std::map<uintptr_t, std::string> g_holders; // holder address -> "file|res2"

using MeshLoadFn = bool(__thiscall*)(void*, const char*, const char*, char);
MeshLoadFn g_meshLoad = nullptr;

std::set<std::string> g_loaded;
// Every model file the loader was asked for, first asks only, in order (<out>\loads.txt): the game's material and texture
// libraries are global and keyed by name, so a name two files define resolves to the file loaded first (audit 328_)
void RecordHolder(void* holder, const char* file, const char* res2)
{
    std::string s = file ? file : "";
    s += "|";
    s += res2 ? res2 : "";
    g_holders[reinterpret_cast<uintptr_t>(holder)] = s;
    if (file && g_loaded.insert(file).second)
        if (FILE* f = fopen((g_out + "\\loads.txt").c_str(), "ab"))
            fprintf(f, "%s\n", file), fclose(f);
}
// Every engine instance the loader made (the holder's +4 after the load) -> "file|res2": the control dump's `i` line
std::map<u32, std::string> g_instances;
void RecordInstance(u32 instance, const char* file, const char* res2)
{
    if (instance && instance != 0xFFFFFFFFu)
        g_instances[instance] = std::string(file ? file : "") + "|" + (res2 ? res2 : "");
}
// ---------------------------------------------------------------- the session's material library (audit 328_ C1b)
// Shading.dll's material library is one per game, keyed by DACOM's CRC of the material's name. Its load_library (0x6ECC890 at
// Shading's base 0x6EB0000, stdcall(this, IFileSystem*, unsigned long* group), ret 0Ch) keeps a name already held - the
// later file's definition joins the held one's group list - and makes the rest; DeleteGroup (0x6ECCCF0, stdcall(this, group),
// ret 8) erases a name when its last group goes (Ghidra, 22 Nov 2026). So which file's definition a model draws with is decided
// by the loads AND the deletions before it. <out>\library.txt logs both, in order with the mesh loader's asks:
//   ask <n> <holder> <file>              0x59EC80 asked for a model (every ask, not the first only)
//   load <n> group=<g> file=<f> [<name>=<slot material before>/<after> ...]   a material library loaded (inside the ask)
//   delete <n> group=<g> [<name>=<before>/<after> ...]
// The names watched: FLVIBED_CLASSICREF_WATCH (comma list; "Material #21" when unset).
using LibLoadFn = int(__stdcall*)(void*, void*, unsigned long*);
using LibDeleteFn = int(__stdcall*)(void*, int);
using FindCrcFn = int*(__thiscall*)(void*, unsigned long*);
using CrcFn = unsigned long(__cdecl*)(const char*);
LibLoadFn g_libLoad = nullptr;
LibDeleteFn g_libDelete = nullptr;
FindCrcFn g_findCrc = nullptr;
std::vector<std::pair<std::string, unsigned long>> g_watch;
const char* g_asking = nullptr; // the file 0x59EC80 is loading now
unsigned g_seq = 0;

// The material a name's slot holds now (0 none); SEH-only helper (no C++ objects)
uintptr_t SlotMaterial(void* lib, unsigned long crc)
{
    __try
    {
        int* slot = g_findCrc(lib, &crc);
        return slot ? static_cast<uintptr_t>(slot[1]) : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 1; // unreadable
    }
}
std::vector<uintptr_t> WatchNow(void* lib)
{
    std::vector<uintptr_t> v;
    for (const auto& w : g_watch)
        v.push_back(SlotMaterial(lib, w.second));
    return v;
}
std::string WatchLine(const std::vector<uintptr_t>& before, const std::vector<uintptr_t>& after)
{
    std::string s;
    char b[64];
    for (size_t i = 0; i < g_watch.size(); ++i)
    {
        sprintf_s(b, "=%08X/%08X", static_cast<unsigned>(before[i]), static_cast<unsigned>(after[i]));
        s += " [" + g_watch[i].first + "]" + b;
    }
    return s;
}
void LibLog(const std::string& line)
{
    if (FILE* f = fopen((g_out + "\\library.txt").c_str(), "ab"))
        fprintf(f, "%s\n", line.c_str()), fclose(f);
}
int __stdcall LibLoadHook(void* lib, void* fs, unsigned long* group)
{
    const auto before = WatchNow(lib);
    const int r = g_libLoad(lib, fs, group);
    char b[96];
    sprintf_s(b, "load %u group=%ld r=%d file=", ++g_seq, group ? static_cast<long>(*group) : -2L, r);
    LibLog(b + std::string(g_asking ? g_asking : "?") + WatchLine(before, WatchNow(lib)));
    return r;
}
int __stdcall LibDeleteHook(void* lib, int group)
{
    const auto before = WatchNow(lib);
    const int r = g_libDelete(lib, group);
    char b[64];
    sprintf_s(b, "delete %u group=%d r=%d", ++g_seq, group, r);
    LibLog(b + WatchLine(before, WatchNow(lib)));
    return r;
}
// Hooks the library's two slots in each of its four vtables, once, when Shading.dll is there (the first mesh ask: Shading
// loads after this DLL). Every slot is checked first; one unexpected value and nothing is hooked (logged).
void HookLibrary()
{
    static bool tried = false;
    if (tried)
        return;
    tried = true;
    const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleA("shading.dll"));
    HMODULE dacom = GetModuleHandleA("dacom.dll");
    auto crc = dacom ? reinterpret_cast<CrcFn>(GetProcAddress(dacom, "?GetCRC32@DACOM_CRC@@YAKPBD@Z")) : nullptr;
    if (!base || !crc)
    {
        LibLog("library: not hooked (no Shading.dll or DACOM_CRC::GetCRC32)");
        return;
    }
    const uintptr_t load = base + 0x1C890, del = base + 0x1CCF0;
    static const uintptr_t vts[] = {0x22CB0, 0x22D88, 0x22EA0, 0x22F88};
    for (uintptr_t v : vts)
        if (*reinterpret_cast<uintptr_t*>(base + v) != load || *reinterpret_cast<uintptr_t*>(base + v + 8) != del)
        {
            LibLog("library: not hooked (Shading.dll's vtables are not the 0.7.1 / 1.1 ones)");
            return;
        }
    g_libLoad = reinterpret_cast<LibLoadFn>(load);
    g_libDelete = reinterpret_cast<LibDeleteFn>(del);
    g_findCrc = reinterpret_cast<FindCrcFn>(base + 0x1C4E0);
    std::string names = getenv("FLVIBED_CLASSICREF_WATCH") ? getenv("FLVIBED_CLASSICREF_WATCH") : "Material #21";
    for (size_t at = 0; at <= names.size();)
    {
        size_t comma = names.find(',', at);
        if (comma == std::string::npos)
            comma = names.size();
        const std::string n = names.substr(at, comma - at);
        if (!n.empty())
            g_watch.push_back({n, crc(n.c_str())});
        at = comma + 1;
    }
    for (uintptr_t v : vts)
    {
        auto slot = reinterpret_cast<uintptr_t*>(base + v);
        DWORD old;
        VirtualProtect(slot, 12, PAGE_READWRITE, &old);
        slot[0] = reinterpret_cast<uintptr_t>(&LibLoadHook);
        slot[2] = reinterpret_cast<uintptr_t>(&LibDeleteHook);
        VirtualProtect(slot, 12, old, &old);
    }
    char b[96];
    sprintf_s(b, "library: hooked (Shading.dll at 0x%08X), %zu name(s) watched", static_cast<unsigned>(base), g_watch.size());
    LibLog(b);
}

void AskLog(void* holder, const char* file)
{
    HookLibrary();
    char b[64];
    sprintf_s(b, "ask %u %08X ", ++g_seq, static_cast<unsigned>(reinterpret_cast<uintptr_t>(holder)));
    LibLog(b + std::string(file ? file : "?"));
}

bool __fastcall MeshLoadHook(void* holder, void*, const char* file, const char* res2, char keep)
{
    AskLog(holder, file);
    const char* outer = g_asking;
    g_asking = file;
    const bool ok = g_meshLoad(holder, file, res2, keep);
    g_asking = outer;
    __try
    {
        RecordHolder(holder, file, res2);
        if (ok)
            RecordInstance(*reinterpret_cast<const u32*>(static_cast<const BYTE*>(holder) + 4), file, res2);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return ok;
}

// The game's SwappedMaterial (Freelancer.exe 0x42D4F0, "SwappedMaterial.cpp": thiscall(this, texture, file), ret 8; this+0 the
// material's name): loads `texture` from `file` into the texture library and writes it as the material's Dt_name. The mission
// and news vendors' video screens (0x48D140 / 0x4A5580, material MV_vidmaterial, MissionVendor.txm) are its only callers, so a
// model file alone does not say their texture. Logged in library.txt, in order with the loads:
//   swap <n> material=<name>|texture=<name>|file=<path relative to DATA>
using SwapFn = void(__thiscall*)(void*, const char*, const char*);
SwapFn g_swap = nullptr;
// The material's name a SwappedMaterial holds (SEH-only helper: no C++ objects)
void SwapName(void* self, char* out, size_t n)
{
    out[0] = '?', out[1] = 0;
    __try
    {
        if (const char* s = *static_cast<const char* const*>(self))
            strncpy_s(out, n, s, _TRUNCATE);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        out[0] = '?', out[1] = 0;
    }
}
void __fastcall SwapHook(void* self, void*, const char* texture, const char* file)
{
    char mat[260], b[32];
    SwapName(self, mat, sizeof mat);
    sprintf_s(b, "swap %u material=", ++g_seq);
    LibLog(b + std::string(mat) + "|texture=" + (texture ? texture : "?") + "|file=" + (file ? file : "?"));
    g_swap(self, texture, file);
}

// A trampoline for a function whose first `n` bytes are moved: E9 rel32 (relocated) or position-free bytes, then a jump back.
void* Trampoline(BYTE* fn, int n)
{
    auto t = static_cast<BYTE*>(VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!t)
        return nullptr;
    memcpy(t, fn, n);
    if (fn[0] == 0xE9 && n == 5)
        *reinterpret_cast<int*>(t + 1) = static_cast<int>(fn + 5 + *reinterpret_cast<int*>(fn + 1) - (t + 5));
    t[n] = 0xE9;
    *reinterpret_cast<int*>(t + n + 1) = static_cast<int>(fn + n - (t + n + 5));
    return t;
}

// Detour `fn` (a Freelancer.exe address) whose entry is either FLvibed's E9 or the original bytes `orig` (n of them).
void* Chain(uintptr_t addr, const BYTE* orig, int n, void* to, const char* what)
{
    auto fn = reinterpret_cast<BYTE*>(addr);
    int take = 0;
    const bool chained = fn[0] == 0xE9;
    if (chained)
        take = 5;
    else if (!memcmp(fn, orig, n))
        take = n;
    if (!take)
    {
        Log("classicref: %s at 0x%08X: unexpected bytes %02X %02X %02X %02X %02X - not hooked", what,
            static_cast<unsigned>(addr), fn[0], fn[1], fn[2], fn[3], fn[4]);
        return nullptr;
    }
    void* t = Trampoline(fn, take);
    if (!t)
        return nullptr;
    DWORD old;
    VirtualProtect(fn, take, PAGE_EXECUTE_READWRITE, &old);
    fn[0] = 0xE9;
    *reinterpret_cast<int*>(fn + 1) = static_cast<int>(static_cast<BYTE*>(to) - fn - 5);
    for (int i = 5; i < take; ++i)
        fn[i] = 0x90;
    VirtualProtect(fn, take, old, &old);
    FlushInstructionCache(GetCurrentProcess(), fn, take);
    Log("classicref: %s at 0x%08X hooked (%s)", what, static_cast<unsigned>(addr),
        chained ? "after the jump already there" : "original bytes");
    return t;
}

// ---------------------------------------------------------------- the device (raw vtable calls: no d3d8.h in the SDK)
void* g_dev = nullptr;
template <typename R, typename... A> R V(void* obj, int slot, A... a)
{
    using F = R(__stdcall*)(void*, A...);
    return reinterpret_cast<F>((*static_cast<void***>(obj))[slot])(obj, a...);
}
void Rel(void* o)
{
    if (o)
        V<ULONG>(o, 2);
}

bool InModule(const void* p, HMODULE m)
{
    if (!m)
        return false;
    auto base = reinterpret_cast<const BYTE*>(m);
    auto nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
    return p >= base && p < base + nt->OptionalHeader.SizeOfImage;
}

// The object the dword at `a` points to, when its vtable lies in d3d8.dll / dxwrapper.dll (else null). Read only: no call
// on it, so no reference taken and given back (see FindDevice)
void* DeviceAt(uintptr_t a, const HMODULE* mods)
{
    __try
    {
        void* obj = *reinterpret_cast<void**>(a);
        if (!obj)
            return nullptr;
        void* vt = *static_cast<void**>(obj);
        if (InModule(vt, mods[0]) || InModule(vt, mods[1]))
            return obj;
        // a vtable copied to the heap (vanilla 1.1 on the system's Direct3D 8: flbench prove, 23 Nov 2026): the device when its
        // first methods (QueryInterface, AddRef, Release) are the code of d3d8.dll / dxwrapper.dll
        void* const* fn = static_cast<void* const*>(vt);
        for (int m = 0; m < 2; ++m)
            if (mods[m] && InModule(fn[0], mods[m]) && InModule(fn[1], mods[m]) && InModule(fn[2], mods[m]))
                return obj;
        return nullptr;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return nullptr;
}

uintptr_t PipelineObject()
{
    __try
    {
        return **reinterpret_cast<uintptr_t**>(0x5C6DE0); // IAT slot -> DALib's variable -> the pipeline object
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}

// The game's device: DALib's FDirectX8 keeps it at +0x130 (decomp src\RP8\RP8.h:653 `Device_`, its IDirect3D8 at +0x12C),
// taken when its vtable lies in d3d8.dll / dxwrapper.dll, else none (Arm fails closed).
// Never QueryInterface / AddRef / Release on it (audit 335_ "E2 part 2"): HD Edition's dxwrapper (1.3.7700.25, d3d8to9's
// device Release at dxwrapper+0x12CE60) reads the device's references before each Release and, when they exceed its own
// state blocks + pixel shaders by exactly one (the app's last reference, it assumes), deletes every state block and
// shader first. Its state blocks hold no reference there (measured: 2 references = the game's + the search's QI, 1 state
// block = HUD 2's), so the old search's QI + Release deleted HUD 2's state block, whose next Capture used freed memory: the
// walks' "exception in the hud module" at dxwrapper+0x13AEF.
void* FindDevice()
{
    HMODULE mods[2] = {GetModuleHandleA("d3d8.dll"), GetModuleHandleA("dxwrapper.dll")};
    const uintptr_t pipe = PipelineObject();
    if (!pipe)
        return nullptr;
    void* dev = DeviceAt(pipe + 0x130, mods);
    Log("classicref: pipeline %08X, device %p (+0x130)", static_cast<unsigned>(pipe), dev);
    if (!dev) // what is there instead, named (flbench prove on vanilla 1.1, 23 Nov 2026: refused with the system's d3d8)
    {
        __try
        {
            void* obj = *reinterpret_cast<void**>(pipe + 0x130);
            void* vt = obj ? *static_cast<void**>(obj) : nullptr;
            HMODULE m = nullptr;
            char name[MAX_PATH] = "?";
            if (vt && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCSTR>(vt), &m) && m)
                GetModuleFileNameA(m, name, sizeof name);
            void* f0 = vt ? *static_cast<void**>(vt) : nullptr;
            char fname[MAX_PATH] = "?";
            HMODULE fm = nullptr;
            if (f0 && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCSTR>(f0), &fm) && fm)
                GetModuleFileNameA(fm, fname, sizeof fname);
            Log("classicref: +0x130 holds %p, its vtable %p in %s, its first method %p in %s (accepted: d3d8.dll %p, dxwrapper.dll %p)",
                obj, vt, name, f0, fname, static_cast<void*>(mods[0]), static_cast<void*>(mods[1]));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            Log("classicref: +0x130 unreadable");
        }
    }
    return dev;
}

// ---------------------------------------------------------------- the capture state
int g_left = 0, g_frame = 0;
int g_uiSkip = 0; // [0x67DCF0] at the UI pass's entry: > 0 = the pass draws nothing this frame (core\flexe.h UiRenderSkip, 335_)
u32 g_mip0 = 0;   // [0x610860] at the UI pass's entry: the stage-0 mip filter 0x424F30 sets every frame (a variable: 335_)
u32 g_col[2] = {};
bool g_logging = false, g_uiRan = false;
bool g_throughOverlays = false; // Arm's flags bit 0 (341_): the cursor pass logged too
int g_lastDraw = -1;            // the draw log's number of the last logged draw (the probe's lines name it)
bool g_fromEntry = false;       // Arm's flags bit 1 (326_ "HUD 2 MENUS"): cleared and logged from the UI pass's entry
bool g_fromHud = false;         // Arm's flags bit 2 (plan_050 unit 18, hole 4): cleared and logged from flight's HUD flushes
bool g_enteredEarly = false;    // this frame's clear made at the entry (UiMidHook's then makes none)
std::string g_log;
void WireMark(int frame); // (the section "the 3D views' wire cache build": wire.txt's frame marks)
std::string g_pendParts; // `part` lines of calls made before this frame's logging began (the indicators queue in the UI update);
                         // with flags bit 2 also the `line`, `textbox`, `textpaint` and `numpaint` lines of that time, in call order
bool g_lineHooked = false; // the line batches' add 0x5A2A40 hooked: the frame's header says ` lines=logged`
std::set<std::string> g_texDumped;
std::map<void*, std::string> g_texHash; // per capture frame: texture pointer -> hash (textures can be replaced between frames)
void** g_vt = nullptr;
void* g_orig[4] = {};
using UiFn = void(__cdecl*)();
UiFn g_uiTramp = nullptr, g_cursorTramp = nullptr, g_uiEntryTramp = nullptr;

std::string Hex(const void* p, size_t n)
{
    static const char* d = "0123456789abcdef";
    std::string s;
    s.reserve(n * 2);
    auto b = static_cast<const BYTE*>(p);
    for (size_t i = 0; i < n; ++i)
        s += d[b[i] >> 4], s += d[b[i] & 15];
    return s;
}
u64 Fnv(const BYTE* p, size_t n, u64 h = 1469598103934665603ull)
{
    for (size_t i = 0; i < n; ++i)
        h = (h ^ p[i]) * 1099511628211ull;
    return h;
}
void Add(const char* fmt, ...)
{
    char b[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    g_log += b;
}
void AddFloats(const char* key, const float* f, int n)
{
    Add(" %s=", key);
    for (int i = 0; i < n; ++i)
        Add(i ? ",%.9g" : "%.9g", f[i]);
}

// Bytes per pixel of the uncompressed Direct3D 8 formats an interface texture uses; 0 = not known here (the texture is named,
// never read with a guessed size: a 1-byte format read as 2 ran past the locked rows, the fault was caught with the level still
// locked and HUD 2's next lock of its own atlas failed - the walk's "exception in the hud module", audit 335_)
u32 BytesPerPixel(u32 fmt)
{
    switch (fmt)
    {
    case 20: return 3;                                            // R8G8B8
    case 21: case 22: case 31: case 32: case 33: return 4;        // A8R8G8B8, X8R8G8B8, A2B10G10R10, A8B8G8R8, X8B8G8R8
    case 23: case 24: case 25: case 26: case 30: case 51: return 2; // R5G6B5, X1R5G5B5, A1R5G5B5, A4R4G4B4, X4R4G4B4, A8L8
    case 28: case 41: case 50: return 1;                          // A8, P8, L8
    default: return 0;
    }
}
// The rows of a locked level into `dst` (rows x rowBytes); false on a fault (SEH only: no C++ object here)
bool CopyRows(BYTE* dst, const BYTE* src, int pitch, u32 rowBytes, u32 rows)
{
    __try
    {
        for (u32 y = 0; y < rows; ++y)
            memcpy(dst + static_cast<size_t>(y) * rowBytes, src + static_cast<size_t>(y) * pitch, rowBytes);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
// A texture's identity: its level 0's bytes (FNV-1a 64 over the rows as stored), dumped once per run as tex_<hash>.bin
// (u32 width, height, D3DFORMAT, levels, then the rows packed).
void TexIdRead(void* tex, std::string& id)
{
    {
        const DWORD type = V<DWORD>(tex, 10); // GetType: 3 texture
        if (type == 3)
        {
            const DWORD levels = V<DWORD>(tex, 13);
            u32 desc[8] = {}; // D3DSURFACE_DESC: Format, Type, Usage, Pool, Size, MultiSampleType, Width, Height
            V<HRESULT>(tex, 14, 0u, static_cast<void*>(desc));
            const u32 fmt = desc[0], w = desc[6], h = desc[7];
            const bool dxt = fmt == MAKEFOURCC('D', 'X', 'T', '1') || fmt == MAKEFOURCC('D', 'X', 'T', '2') ||
                             fmt == MAKEFOURCC('D', 'X', 'T', '3') || fmt == MAKEFOURCC('D', 'X', 'T', '4') ||
                             fmt == MAKEFOURCC('D', 'X', 'T', '5');
            // every level, rows packed (the id hashes level 0 alone)
            std::vector<BYTE> packed;
            size_t level0 = 0;
            for (DWORD l = 0; l < levels; ++l)
            {
                const u32 lw = (std::max)(1u, w >> l), lh = (std::max)(1u, h >> l);
                const u32 rows = dxt ? (lh + 3) / 4 : lh;
                const u32 bpp = BytesPerPixel(fmt);
                if (!dxt && !bpp)
                {
                    id = "format" + std::to_string(fmt);
                    return;
                }
                u32 rowBytes = dxt ? ((lw + 3) / 4) * (fmt == MAKEFOURCC('D', 'X', 'T', '1') ? 8 : 16) : lw * bpp;
                struct
                {
                    int pitch;
                    BYTE* bits;
                } lr = {};
                if (FAILED(V<HRESULT>(tex, 16, l, static_cast<void*>(&lr), static_cast<const RECT*>(nullptr), 0x10u)))
                {
                    if (l == 0)
                    {
                        id = "nolock";
                        return;
                    }
                    break;
                }
                if (lr.pitch > 0 && rowBytes > static_cast<u32>(lr.pitch))
                    rowBytes = static_cast<u32>(lr.pitch); // (never past a row)
                const size_t at = packed.size();
                packed.resize(at + static_cast<size_t>(rows) * rowBytes);
                const bool ok = lr.bits && lr.pitch > 0 && CopyRows(packed.data() + at, lr.bits, lr.pitch, rowBytes, rows);
                V<HRESULT>(tex, 17, l); // (always unlocked: a level left locked breaks its owner's next lock)
                if (!ok)
                {
                    id = "unreadable";
                    return;
                }
                if (l == 0)
                    level0 = packed.size();
            }
            char b[64];
            sprintf_s(b, "%016llx", static_cast<unsigned long long>(Fnv(packed.data(), level0)));
            id = b;
            char info[96];
            sprintf_s(info, ":%ux%u:f%u:l%u", w, h, fmt, levels);
            if (!g_texDumped.count(id))
            {
                g_texDumped.insert(id);
                if (FILE* f = fopen((g_out + "\\tex_" + id + ".bin").c_str(), "wb"))
                {
                    const u32 hdr[4] = {w, h, fmt, levels};
                    fwrite(hdr, 4, 4, f);
                    fwrite(packed.data(), 1, packed.size(), f);
                    fclose(f);
                }
            }
            id += info;
        }
        else
            id = "type" + std::to_string(type);
    }
}
bool TexIdSafe(void* tex, std::string& id)
{
    __try
    {
        TexIdRead(tex, id);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
std::string TexId(void* tex)
{
    if (!tex)
        return "0";
    auto it = g_texHash.find(tex);
    if (it != g_texHash.end())
        return it->second;
    std::string id = "?";
    if (!TexIdSafe(tex, id))
        id = "fault";
    g_texHash[tex] = id;
    return id;
}

const int kRs[] = {7,   8,   9,   14,  15,  16,  19,  20,  22,  23,  24,  25,  26,  27,  28,  29,  34,  35,  47, 52,
                   60,  128, 136, 137, 139, 140, 141, 142, 143, 145, 146, 147, 148, 151, 152, 161, 162, 168, 171,
                   181 /* ADAPTIVETESS_Y: dxwrapper's 'SSAA' (transparency supersampling), HUD 2's kit 0 */};
const int kTss[] = {1, 2, 3, 4, 5, 6, 11, 13, 14, 15, 16, 17, 18, 19, 20, 21, 24, 25, 26, 27, 28};

// Everything the device holds for this draw, then the vertices (as stored, hex per vertex) and indices
void LogState(void* dev, const char* kind, DWORD prim, DWORD a, DWORD b, DWORD c, DWORD d)
{
    static int n = 0;
    g_lastDraw = n;
    Add("draw %d %s prim=%u a=%u b=%u c=%u d=%u", n++, kind, prim, a, b, c, d);
    DWORD fvf = 0, ps = 0;
    V<HRESULT>(dev, 77, &fvf);
    V<HRESULT>(dev, 89, &ps);
    Add(" fvf=0x%X ps=%u rs=", fvf, ps);
    for (int s : kRs)
    {
        DWORD v = 0;
        V<HRESULT>(dev, 51, static_cast<DWORD>(s), &v);
        Add("%d:%X,", s, v);
    }
    for (DWORD st = 0; st < 4; ++st)
    {
        Add(" tss%u=", st);
        DWORD op = 0;
        for (int t : kTss)
        {
            DWORD v = 0;
            V<HRESULT>(dev, 62, st, static_cast<DWORD>(t), &v);
            if (t == 1)
                op = v;
            Add("%d:%X,", t, v);
        }
        void* tex = nullptr;
        V<HRESULT>(dev, 60, st, &tex);
        Add(" tex%u=%s", st, TexId(tex).c_str());
        Rel(tex);
        float m[16];
        V<HRESULT>(dev, 38, static_cast<DWORD>(16 + st), m);
        char k[8];
        sprintf_s(k, "tt%u", st);
        AddFloats(k, m, 16);
        if (op == 1) // D3DTOP_DISABLE: later stages do not count
            break;
    }
    float m[16];
    V<HRESULT>(dev, 38, 256u, m), AddFloats("world", m, 16);
    V<HRESULT>(dev, 38, 2u, m), AddFloats("view", m, 16);
    V<HRESULT>(dev, 38, 3u, m), AddFloats("proj", m, 16);
    struct
    {
        DWORD x, y, w, h;
        float zn, zf;
    } vp = {};
    V<HRESULT>(dev, 41, static_cast<void*>(&vp));
    Add(" vp=%u,%u,%u,%u,%.6g,%.6g", vp.x, vp.y, vp.w, vp.h, vp.zn, vp.zf);
    float mat[17];
    V<HRESULT>(dev, 43, static_cast<void*>(mat)), AddFloats("mat", mat, 17);
    // every enabled light by its index: Direct3D takes any index (8 active at once, not indices 0-7), and the game's
    // pipeline (rp8.dll FUN_06d2d032: LightEnable with the light record's own index at +8) is not bound to 0-7: the ship
    // dealer's second visit lit its ship with a white key light that no index 0-7 held (326_ "PROOFS 3"). An index never
    // set answers INVALIDCALL; read as far as kLightIndices.
    constexpr DWORD kLightIndices = 256;
    for (DWORD i = 0; i < kLightIndices; ++i)
    {
        BOOL on = FALSE;
        if (FAILED(V<HRESULT>(dev, 47, i, &on)))
            continue;
        if (on)
        {
            float l[26];
            V<HRESULT>(dev, 45, i, static_cast<void*>(l));
            char k[8];
            sprintf_s(k, "light%u", i);
            AddFloats(k, l, 26);
        }
    }
}

void LogVerts(const BYTE* v, UINT stride, UINT count)
{
    Add(" stride=%u verts=", stride);
    for (UINT i = 0; i < count && i < 65536; ++i) // (HUD 2's text layers hold up to ~20 000 vertices: 341_)
        Add("%s%s", i ? "," : "", Hex(v + static_cast<size_t>(i) * stride, stride).c_str());
}
void LogIdx(const BYTE* p, bool i32, UINT count)
{
    Add(" idx=");
    for (UINT i = 0; i < count && i < 196608; ++i)
        Add("%s%u", i ? "," : "", i32 ? reinterpret_cast<const u32*>(p)[i] : reinterpret_cast<const WORD*>(p)[i]);
}
UINT IdxCount(DWORD prim, DWORD prims)
{
    switch (prim)
    {
    case 1: return prims;         // point list
    case 2: return prims * 2;     // line list
    case 3: return prims + 1;     // line strip
    case 4: return prims * 3;     // triangle list
    default: return prims + 2;    // strip / fan
    }
}

// The stream's vertices [first, first + count) and the index buffer's [start, start + n)
void LogBuffers(void* dev, UINT first, UINT count, bool indexed, UINT start, UINT n)
{
    void* vb = nullptr;
    UINT stride = 0;
    V<HRESULT>(dev, 84, 0u, &vb, &stride);
    if (vb && stride)
    {
        BYTE* p = nullptr;
        if (SUCCEEDED(V<HRESULT>(vb, 11, first * stride, count * stride, &p, 0x10u)) && p)
        {
            LogVerts(p, stride, count);
            V<HRESULT>(vb, 12);
        }
        else
            Add(" verts=nolock");
    }
    Rel(vb);
    if (!indexed)
        return;
    void* ib = nullptr;
    UINT base = 0;
    V<HRESULT>(dev, 86, &ib, &base);
    Add(" base=%u", base);
    if (ib)
    {
        u32 desc[5] = {}; // Format, Type, Usage, Pool, Size
        V<HRESULT>(ib, 13, static_cast<void*>(desc));
        const bool i32 = desc[0] == 102; // D3DFMT_INDEX32
        BYTE* p = nullptr;
        if (SUCCEEDED(V<HRESULT>(ib, 11, start * (i32 ? 4u : 2u), n * (i32 ? 4u : 2u), &p, 0x10u)) && p)
        {
            LogIdx(p, i32, n);
            V<HRESULT>(ib, 12);
        }
        else
            Add(" idx=nolock");
    }
    Rel(ib);
}

void ProbeAfterDraw(); // (the probe, below: nothing unless FLVIBED_CLASSICREF_PROBE is set)
using DpFn = HRESULT(__stdcall*)(void*, DWORD, UINT, UINT);
using DipFn = HRESULT(__stdcall*)(void*, DWORD, UINT, UINT, UINT, UINT);
using DpUpFn = HRESULT(__stdcall*)(void*, DWORD, UINT, const void*, UINT);
using DipUpFn = HRESULT(__stdcall*)(void*, DWORD, UINT, UINT, UINT, const void*, DWORD, const void*, UINT);

HRESULT __stdcall DpHook(void* dev, DWORD prim, UINT start, UINT prims)
{
    if (g_logging)
    {
        __try
        {
            LogState(dev, "DP", prim, start, prims, 0, 0);
            LogBuffers(dev, start, IdxCount(prim, prims), false, 0, 0);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            Add(" FAULT");
        }
        Add("\n");
    }
    const bool logged = g_logging;
    const HRESULT hr = reinterpret_cast<DpFn>(g_orig[0])(dev, prim, start, prims);
    if (logged)
        ProbeAfterDraw();
    return hr;
}
HRESULT __stdcall DipHook(void* dev, DWORD prim, UINT minIndex, UINT numVerts, UINT startIndex, UINT prims)
{
    if (g_logging)
    {
        __try
        {
            LogState(dev, "DIP", prim, minIndex, numVerts, startIndex, prims);
            void* ib = nullptr;
            UINT base = 0;
            V<HRESULT>(dev, 86, &ib, &base);
            Rel(ib);
            LogBuffers(dev, base + minIndex, numVerts, true, startIndex, IdxCount(prim, prims));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            Add(" FAULT");
        }
        Add("\n");
    }
    const bool logged = g_logging;
    const HRESULT hr = reinterpret_cast<DipFn>(g_orig[1])(dev, prim, minIndex, numVerts, startIndex, prims);
    if (logged)
        ProbeAfterDraw();
    return hr;
}
HRESULT __stdcall DpUpHook(void* dev, DWORD prim, UINT prims, const void* data, UINT stride)
{
    if (g_logging)
    {
        __try
        {
            LogState(dev, "DPUP", prim, prims, stride, 0, 0);
            LogVerts(static_cast<const BYTE*>(data), stride, IdxCount(prim, prims));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            Add(" FAULT");
        }
        Add("\n");
    }
    const bool logged = g_logging;
    const HRESULT hr = reinterpret_cast<DpUpFn>(g_orig[2])(dev, prim, prims, data, stride);
    if (logged)
        ProbeAfterDraw();
    return hr;
}
HRESULT __stdcall DipUpHook(void* dev, DWORD prim, UINT minIndex, UINT numVerts, UINT prims, const void* idx, DWORD fmt,
                            const void* data, UINT stride)
{
    if (g_logging)
    {
        __try
        {
            LogState(dev, "DIPUP", prim, minIndex, numVerts, prims, fmt);
            LogVerts(static_cast<const BYTE*>(data), stride, minIndex + numVerts);
            LogIdx(static_cast<const BYTE*>(idx), fmt == 102, IdxCount(prim, prims));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            Add(" FAULT");
        }
        Add("\n");
    }
    const bool logged = g_logging;
    const HRESULT hr = reinterpret_cast<DipUpFn>(g_orig[3])(dev, prim, minIndex, numVerts, prims, idx, fmt, data, stride);
    if (logged)
        ProbeAfterDraw();
    return hr;
}

// CopyRects (slot 28) into a DEFAULT-pool surface while logging: FLvibed's resolve of the multisampled back buffer before HUD 2's
// text layers (core\game\render.cpp ResolveBackBuffer; the HD darkening), logged as a `resolve` line between the draws so the
// bench sends it at the same place (hud2_native.cpp). The capture's own read-backs go to system memory: not logged.
using CopyRectsFn = HRESULT(__stdcall*)(void*, void*, const RECT*, UINT, void*, const POINT*);
void* g_origCopyRects = nullptr;
HRESULT __stdcall CopyRectsHook(void* dev, void* src, const RECT* rects, UINT n, void* dst, const POINT* pts)
{
    if (g_logging && dst)
    {
        u32 desc[8] = {}; // D3DSURFACE_DESC (d3d8): Format, Type, Usage, Pool, Size, MultiSampleType, Width, Height
        if (SUCCEEDED(V<HRESULT>(dst, 8, static_cast<void*>(desc))) && desc[3] == 0 /*D3DPOOL_DEFAULT*/)
            Add("resolve copyrects %ux%u format %u multisample %u rects %u\n", desc[6], desc[7], desc[0], desc[5], n);
    }
    return reinterpret_cast<CopyRectsFn>(g_origCopyRects)(dev, src, rects, n, dst, pts);
}

void PatchSlots(bool on)
{
    if (!g_vt)
        return;
    {
        DWORD o;
        VirtualProtect(g_vt + 28, 4, PAGE_EXECUTE_READWRITE, &o);
        if (on && g_vt[28] != reinterpret_cast<void*>(CopyRectsHook))
            g_origCopyRects = g_vt[28], g_vt[28] = reinterpret_cast<void*>(CopyRectsHook);
        else if (!on && g_vt[28] == reinterpret_cast<void*>(CopyRectsHook))
            g_vt[28] = g_origCopyRects;
        VirtualProtect(g_vt + 28, 4, o, &o);
    }
    static void* const hooks[4] = {reinterpret_cast<void*>(DpHook), reinterpret_cast<void*>(DipHook),
                                   reinterpret_cast<void*>(DpUpHook), reinterpret_cast<void*>(DipUpHook)};
    DWORD old;
    VirtualProtect(g_vt + 70, 16, PAGE_EXECUTE_READWRITE, &old);
    for (int i = 0; i < 4; ++i)
    {
        if (on)
        {
            g_orig[i] = g_vt[70 + i];
            g_vt[70 + i] = hooks[i];
        }
        else if (g_vt[70 + i] == hooks[i])
            g_vt[70 + i] = g_orig[i];
    }
    VirtualProtect(g_vt + 70, 16, old, &old);
}

// ---------------------------------------------------------------- the probe (audit 326_ "HD DARKENING")
// FLVIBED_CLASSICREF_PROBE set (to "x0,y0,x1,y1[;...]", inclusive pixel rectangles, or empty): every captured frame also writes
// frame_<n>.probe.txt, the same lines as the bench's chain drawer writes with FLBENCH_PROBE (tools\bench\classic\d9probe.h):
// the Direct3D 9 device under the game's d3d8 one (found without a reference taken on the d3d8 device), its creation flags,
// surfaces and present parameters, its states at the pass's start and their changes after every logged draw; and the back
// buffer read back (as Grab) after every logged draw, at the frame's write, after the cursor pass, before the game's Present
// and after it, those rectangles' pixels written. So a pixel the game's frame holds otherwise than every replay of its calls
// shows when it changed: at its own draw (a state, or the card), between the logged draws (an unlogged call), or after them.
// A read-back resolves the multisampled surface, and the card resolves its blocks later otherwise for it (measured: 326_
// "HD DARKENING"), so FLVIBED_CLASSICREF_PROBE_AT (a comma list of point prefixes: entry, cursor-in, draw, write, cursor-out,
// present, after-present) limits the pixel reads to those points; the states are read at every point (a Get changes nothing).
std::vector<d9probe::Rect> g_probeRects;
std::vector<std::string> g_probeAt;
bool g_probeOn = false;
FILE* g_probeF = nullptr;
void* g_d9 = nullptr;
std::string g_d9path;
d9probe::State g_d9prev;
bool g_presentHooked = false;
void* g_origPresent = nullptr;

bool ReadBack(void* dev, std::vector<u32>& px, u32& w, u32& h)
{
    void* bb = nullptr;
    if (FAILED(V<HRESULT>(dev, 16, 0u, 0u, &bb)) || !bb)
        return false;
    u32 desc[8] = {};
    V<HRESULT>(bb, 8, static_cast<void*>(desc));
    w = desc[6], h = desc[7];
    bool ok = false;
    void* sys = nullptr;
    if (SUCCEEDED(V<HRESULT>(dev, 27, static_cast<UINT>(w), static_cast<UINT>(h), desc[0], &sys)) && sys)
    {
        struct
        {
            int pitch;
            BYTE* bits;
        } lr = {};
        if (SUCCEEDED(V<HRESULT>(dev, 28, bb, static_cast<const RECT*>(nullptr), 0u, sys, static_cast<const POINT*>(nullptr))) &&
            SUCCEEDED(V<HRESULT>(sys, 9, static_cast<void*>(&lr), static_cast<const RECT*>(nullptr), 0x10u)))
        {
            px.resize(static_cast<size_t>(w) * h);
            for (u32 y = 0; y < h; ++y)
                memcpy(&px[static_cast<size_t>(y) * w], lr.bits + static_cast<size_t>(y) * lr.pitch, w * 4);
            V<HRESULT>(sys, 10);
            ok = true;
        }
        Rel(sys);
    }
    Rel(bb);
    return ok;
}
void ProbeAt(const char* where)
{
    if (!g_probeF || !g_dev)
        return;
    if (g_d9)
        d9probe::WriteStates(g_probeF, where, d9probe::Read(g_d9), g_d9prev);
    std::vector<u32> px;
    u32 w = 0, h = 0;
    bool read = g_probeAt.empty(); // FLVIBED_CLASSICREF_PROBE_AT: the points read back (a read-back resolves the surface
    for (const std::string& p : g_probeAt) // and can change how the card resolves it later: see "the probe" above)
        read = read || !strncmp(where, p.c_str(), p.size());
    if (!g_probeRects.empty() && read)
    {
        if (ReadBack(g_dev, px, w, h))
            d9probe::WritePixels(g_probeF, where, g_probeRects, reinterpret_cast<const DWORD*>(px.data()), static_cast<int>(w),
                                 static_cast<int>(h));
        else
            fprintf(g_probeF, "px %s read-back failed\n", where);
    }
}
// FLVIBED_CLASSICREF_SYNC (audit 326_ "HD DARKENING"): the back buffer resolved into system memory after every logged draw
// (CopyRects, as the probe's read-back; nothing kept). On the HD Editions' multisampled back buffer the card resolves a block
// of HUD 2's small text one of two ways by the surface's state when the draw arrives, not by the calls: one read-back just
// before the "CLOSE" prompt's draw gave the bench's value there, without it the game's frame was 3-8 levels darker
// (0.7.1 1024x768 repair). With it the frame is the one the calls decide, as the bench draws them. The surface is made once per
// frame and given back at the frame's write (as Grab's)
bool g_sync = false;
void* g_syncSurface = nullptr;
u32 g_syncW = 0, g_syncH = 0;
void SyncRelease()
{
    if (g_syncSurface)
        Rel(g_syncSurface), g_syncSurface = nullptr;
}
void SyncRead()
{
    void* bb = nullptr;
    if (FAILED(V<HRESULT>(g_dev, 16, 0u, 0u, &bb)) || !bb)
        return;
    u32 desc[8] = {};
    V<HRESULT>(bb, 8, static_cast<void*>(desc));
    if (g_syncSurface && (g_syncW != desc[6] || g_syncH != desc[7]))
        SyncRelease();
    if (!g_syncSurface &&
        SUCCEEDED(V<HRESULT>(g_dev, 27, static_cast<UINT>(desc[6]), static_cast<UINT>(desc[7]), desc[0], &g_syncSurface)))
        g_syncW = desc[6], g_syncH = desc[7];
    if (g_syncSurface)
        V<HRESULT>(g_dev, 28, bb, static_cast<const RECT*>(nullptr), 0u, g_syncSurface, static_cast<const POINT*>(nullptr));
    Rel(bb);
}
void ProbeAfterDraw()
{
    if (g_probeF)
    {
        char where[24];
        sprintf_s(where, "draw%d", g_lastDraw);
        ProbeAt(where);
    }
    if (g_sync && g_dev)
        SyncRead();
}
void ProbeClose()
{
    if (g_probeF)
        fclose(g_probeF), g_probeF = nullptr;
}
// At the pass's start (after the clear): the frame's probe file, the chain and the device described, every state, the pixels
void ProbeStart()
{
    if (!g_probeOn)
        return;
    ProbeClose();
    const std::string path = g_out + "\\frame_" + std::to_string(g_frame) + ".probe.txt";
    if (fopen_s(&g_probeF, path.c_str(), "wb") || !g_probeF)
        return void(g_probeF = nullptr);
    fprintf(g_probeF, "d9chain %s\n", g_d9path.c_str());
    if (g_d9)
        d9probe::WriteDevice(g_probeF, g_d9);
    g_d9prev = d9probe::State{};
    ProbeAt("entry");
}
using PresentFn = HRESULT(__stdcall*)(void*, const RECT*, const RECT*, HWND, const void*);
HRESULT __stdcall PresentHook(void* dev, const RECT* a, const RECT* b, HWND w, const void* r)
{
    const bool probing = g_probeF != nullptr && !g_logging;
    if (probing)
        ProbeAt("present");
    const HRESULT hr = reinterpret_cast<PresentFn>(g_origPresent)(dev, a, b, w, r);
    if (probing)
    {
        ProbeAt("after-present");
        ProbeClose();
    }
    return hr;
}
void HookPresent()
{
    if (g_presentHooked || !g_vt)
        return;
    DWORD old;
    VirtualProtect(g_vt + 15, 4, PAGE_EXECUTE_READWRITE, &old);
    g_origPresent = g_vt[15];
    g_vt[15] = reinterpret_cast<void*>(PresentHook);
    VirtualProtect(g_vt + 15, 4, old, &old);
    g_presentHooked = true;
    Log("classicref: probe on (%zu rectangles), Present hooked; Direct3D 9 chain: %s", g_probeRects.size(), g_d9path.c_str());
}

// ---------------------------------------------------------------- the frame's files
void WriteBmp(const std::string& path, const u32* px, int w, int h)
{
    FILE* f = fopen(path.c_str(), "wb");
    if (!f)
        return;
    BITMAPFILEHEADER fh = {};
    BITMAPINFOHEADER ih = {};
    ih.biSize = sizeof ih, ih.biWidth = w, ih.biHeight = -h, ih.biPlanes = 1, ih.biBitCount = 32;
    ih.biCompression = BI_RGB, ih.biSizeImage = static_cast<DWORD>(w) * h * 4;
    fh.bfType = 0x4D42, fh.bfOffBits = sizeof fh + sizeof ih, fh.bfSize = fh.bfOffBits + ih.biSizeImage;
    fwrite(&fh, sizeof fh, 1, f);
    fwrite(&ih, sizeof ih, 1, f);
    fwrite(px, 4, static_cast<size_t>(w) * h, f);
    fclose(f);
}

std::string Grab(void* dev)
{
    void* bb = nullptr;
    if (FAILED(V<HRESULT>(dev, 16, 0u, 0u, &bb)) || !bb)
        return "no back buffer";
    u32 desc[8] = {};
    V<HRESULT>(bb, 8, static_cast<void*>(desc));
    char info[160];
    sprintf_s(info, "backbuffer %ux%u format %u multisample %u", desc[6], desc[7], desc[0], desc[5]);
    std::string r = info;
    void* sys = nullptr;
    if (SUCCEEDED(V<HRESULT>(dev, 27, static_cast<UINT>(desc[6]), static_cast<UINT>(desc[7]), desc[0], &sys)) && sys)
    {
        if (SUCCEEDED(V<HRESULT>(dev, 28, bb, static_cast<const RECT*>(nullptr), 0u, sys, static_cast<const POINT*>(nullptr))))
        {
            struct
            {
                int pitch;
                BYTE* bits;
            } lr = {};
            if (SUCCEEDED(V<HRESULT>(sys, 9, static_cast<void*>(&lr), static_cast<const RECT*>(nullptr), 0x10u)))
            {
                std::vector<u32> px(static_cast<size_t>(desc[6]) * desc[7]);
                for (u32 y = 0; y < desc[7]; ++y)
                    memcpy(&px[static_cast<size_t>(y) * desc[6]], lr.bits + static_cast<size_t>(y) * lr.pitch, desc[6] * 4);
                V<HRESULT>(sys, 10);
                WriteBmp(g_out + "\\frame_" + std::to_string(g_frame) + ".bmp", px.data(), desc[6], desc[7]);
            }
            else
                r += " (lock failed)";
        }
        else
            r += " (CopyRects failed)";
        Rel(sys);
    }
    else
        r += " (no system surface)";
    Rel(bb);
    return r;
}

// Up to n bytes from p, as far as they read (SEH only: no C++ object here)
size_t SafeCopy(BYTE* dst, const BYTE* p, size_t n)
{
    size_t i = 0;
    __try
    {
        for (; i < n; ++i)
            dst[i] = p[i];
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return i;
}
// One control's lines: B1's record, the capture's own r / r2 / h / e / x lines
bool ReadHolder(const BYTE* holder, u32& inst, float* tint); // (the interface's mesh draw, below)
bool ReadPose(u32 inst, float* t);
void DumpControl(FILE* f, u32 ctl)
{
    const BYTE* c = reinterpret_cast<const BYTE*>(ctl);
    char name[33] = {};
    memcpy(name, c + 0x18, 32);
    auto F = [&](int off) { return *reinterpret_cast<const float*>(c + off); };
    auto U = [&](int off) { return *reinterpret_cast<const u32*>(c + off); };
    // drawn = state bit 1 here and on every parent (B1's rule)
    bool drawn = true;
    for (u32 p = ctl, guard2 = 0; p && guard2 < 64; ++guard2, p = *reinterpret_cast<const u32*>(p + 4))
        drawn = drawn && (*reinterpret_cast<const u32*>(p + 0x6C) & 2) != 0;
    // B1's record line (audit 323_, core\game\uitrace.h in lane bench-b1): + ctl parent vt state drawn art layer
    // hint x0 y0 x1 y1 pos box m0..m11 tbox name; the rectangle and the rich text's box not read here (? / 0)
    fprintf(f, "+ %08X %08X %08X %02X %d %08X %X %X ? ? ? ? %.9g,%.9g,%.9g %.9g,%.9g,%.9g "
               "%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g 0,0,0,0 %s\n",
            ctl, U(4), U(0), U(0x6C) & 0xFF, drawn ? 1 : 0, U(0x84), U(0x70), U(0xCC), F(0xA8), F(0xAC), F(0xB0), F(0xB4), F(0xB8),
            F(0xBC), F(0x3C), F(0x40), F(0x44), F(0x48), F(0x4C), F(0x50), F(0x54), F(0x58), F(0x5C), F(0x60), F(0x64), F(0x68), name);
    // this capture's own lines: the control's first 0x100 bytes, and the holders that lie in it with their files
    fprintf(f, "r %08X %s\n", ctl, Hex(c, 0x100).c_str());
    // its bytes 0x100..0x440 (audit 335_: the image control's draw 0x588770 reads +0x344 .. +0x418), as far as they read
    {
        BYTE more[0x340];
        const size_t n = SafeCopy(more, c + 0x100, sizeof more);
        fprintf(f, "r2 %08X %s\n", ctl, Hex(more, n).c_str());
    }
    // its bytes 0x440..0x4C8 (the 3D views, 5 Dec 2026: the panels' owner = the control - 0x38, so this carries the owner's
    // fields ViewSetViewport 0x4E70E0 reads to +0x4C4 - the rectangle +0x4B4 .. +0x4C4 - as raw bytes), as far as they read
    {
        BYTE more[0x88];
        const size_t n = SafeCopy(more, c + 0x440, sizeof more);
        fprintf(f, "r3 %08X %s\n", ctl, Hex(more, n).c_str());
    }
    // the player status window's standings (audit 326_ "GAPS"): a control whose class draw (vt+0x34) is NN_PlayerInfo's 0x4A8200
    // fills its reputation bars from the table at [+0x410] ({faction id, standing float} pairs, +0x41C of them, the rows shown
    // from +0x420), which the record's bytes only point to: `standings <ctl> <count> <the pairs' bytes>` (as far as they read)
    {
        u32 slot = 0;
        if (SafeCopy(reinterpret_cast<BYTE*>(&slot), reinterpret_cast<const BYTE*>(static_cast<uintptr_t>(U(0) + 0x34)), 4) == 4 &&
            slot == 0x4A8200)
        {
            const int count = static_cast<int>(U(0x41C));
            static BYTE table[4096 * 8];
            const size_t n = count > 0 && count <= 4096 && U(0x410)
                                 ? SafeCopy(table, reinterpret_cast<const BYTE*>(static_cast<uintptr_t>(U(0x410))), static_cast<size_t>(count) * 8)
                                 : 0;
            fprintf(f, "standings %08X %d %s\n", ctl, count, Hex(table, n).c_str());
        }
    }
    for (const auto& h : g_holders)
        if (h.first >= ctl && h.first < ctl + 0x1000)
        {
            fprintf(f, "h %08X +%X %s\n", ctl, static_cast<unsigned>(h.first - ctl), h.second.c_str());
            // a holder other than the control's own mesh (+0x80): its instance (+4), colour (+0x14 .. +0x24) and the pose the
            // engine holds for it (plan_050 unit 18, hole 2: HUD_DamageIndicator's four arcs at +0x32C .. +0x3B0 are drawn
            // through the Renderer straight (0x4D65F0), so no `meshdraw` line carries their rotation):
            //   hi <ctl> +<off> <inst> <tint 5> <pos 3> <ori 9>
            u32 inst = 0xFFFFFFFFu;
            float tint[5] = {}, t[12] = {};
            if (h.first != static_cast<uintptr_t>(ctl) + 0x80 && ReadHolder(reinterpret_cast<const BYTE*>(h.first), inst, tint) &&
                inst != 0xFFFFFFFFu && inst && ReadPose(inst, t))
                fprintf(f, "hi %08X +%X %08X %.9g,%.9g,%.9g,%.9g,%.9g %.9g,%.9g,%.9g %.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g\n", ctl,
                        static_cast<unsigned>(h.first - ctl), inst, tint[0], tint[1], tint[2], tint[3], tint[4], t[9], t[10], t[11], t[0],
                        t[1], t[2], t[3], t[4], t[5], t[6], t[7], t[8]);
        }
    // the model of the instance the control draws (+0x84), by the instance (g_instances): a holder can be handed another
    // holder's instance without a load (the mount toggle: its +0x80 loaded unmount.3db, its +0x84 is a mount.3db instance in
    // the equipment window's first frame; 335_ "E2 part 3"), so the holder's last load does not always name it
    if (auto in = g_instances.find(U(0x84)); U(0x84) != 0xFFFFFFFFu && in != g_instances.end())
        fprintf(f, "i %08X %08X %s\n", ctl, U(0x84), in->second.c_str());
    // the pose the engine holds for the control's mesh instance (+0x84) as the frame draws it (audit 335_, unit E2): what
    // every class's position / orientation setter finally handed over (the base 0x5A0880 / 0x5A0950 pass +0x60 (+ +0xA8 when
    // +0x2F4 bit 0) and +0x3C; the icon button, image, text and ToolTip classes have their own), read back through DALib's
    // IEngine (the import 0x5C6D90 -> the exported pointer): slot 40 (vt+0xA0) GetInstanceTransform, 12 floats, the 3 x 3
    // (rows) then the position - the game's own read of an interface mesh's pose (0x45DA50 copies these 12 floats from a
    // control's +0x84 and hands them back through vt+0x9C; decomp src\include\engine\engbase.h IEngine slots 39 / 40)
    // Asked only for a control whose mesh holder (+0x80) the loader 0x59EC80 filled (so +0x84 is that holder's engine
    // instance): other classes use +0x84 for other things, and the engine takes a handle as given
    if (U(0x84) != 0xFFFFFFFFu && U(0x84) && g_holders.count(static_cast<uintptr_t>(ctl) + 0x80))
        if (void* eng = *reinterpret_cast<void**>(*reinterpret_cast<const u32*>(0x5C6D90)))
        {
            void* inst = reinterpret_cast<void*>(static_cast<uintptr_t>(U(0x84)));
            if (const float* t = V<float*>(eng, 40, inst))
                fprintf(f, "e %08X %08X %.9g,%.9g,%.9g %.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g\n", ctl, U(0x84), t[9], t[10], t[11],
                        t[0], t[1], t[2], t[3], t[4], t[5], t[6], t[7], t[8]);
            // the instance's extent as the image control's draw asks it (0x588770: vt+0x88 (inst, 0, &radius, &centre), the
            // scale it draws at = +0x418 / radius)
            float radius = 0, centre[3] = {};
            V<long>(eng, 34, inst, 0ul, &radius, centre);
            fprintf(f, "x %08X %.9g %.9g,%.9g,%.9g\n", ctl, radius, centre[0], centre[1], centre[2]);
        }
}
// Every control of the list 0x67DBE8 and, under each, its children depth first (+0xC first child, +8 next sibling: the tree
// FlControl's setters walk), each once in that order (audit 335_: the docked windows' rows, icons and texts are children)
void DumpUiRead(FILE* f)
{
    fprintf(f, "uitrace 2 qpcfreq=0 screen=?\nF %d 0 0\nuiskip %d\nmip0 %u\n", g_frame, g_uiSkip, g_mip0);
    // the option table's entries the icon button's draw 0x55AF90 asks first (its getter 0x5792B0, core\flexe.h GameOption): any
    // of them 0 and no icon button draws, its children neither (audit 335_ "E2 part 2")
    using OptionFn = int(__cdecl*)(int);
    const auto option = reinterpret_cast<OptionFn>(0x5792B0);
    // (0xA: NN_PlayerInfo's draw 0x4A8200 asks it first and draws nothing, its window neither, while it is 0; 326_ "GAPS")
    for (const int i : {6, 9, 0x14, 0xA})
        fprintf(f, "option %d %d\n", i, option(i));
    const u32 head = *reinterpret_cast<u32*>(0x67DBE8);
    u32 node = *reinterpret_cast<u32*>(head + 4);
    int guard = 0, count = 0;
    std::vector<u32> stack, kids;
    std::set<u32> seen; // (the list holds children too: each control once, at its first place)
    while (node && node != head && guard++ < 20000)
    {
        if (const u32 root = *reinterpret_cast<u32*>(node + 8))
        {
            stack.assign(1, root);
            while (!stack.empty() && count++ < 20000)
            {
                const u32 ctl = stack.back();
                stack.pop_back();
                if (!seen.insert(ctl).second)
                    continue;
                DumpControl(f, ctl);
                kids.clear();
                for (u32 k = *reinterpret_cast<const u32*>(ctl + 0xC); k && kids.size() < 4096; k = *reinterpret_cast<const u32*>(k + 8))
                    kids.push_back(k);
                stack.insert(stack.end(), kids.rbegin(), kids.rend());
            }
        }
        node = *reinterpret_cast<u32*>(node + 4);
    }
    fprintf(f, "camera %s\n", Hex(reinterpret_cast<const void*>(0x67DBF8), 0xC0).c_str());
    // the fonts.ini table as the game holds it at this frame (audit 335_): `font <nickname> <fixed_height>` per entry of the list
    // at [0x61651C] (an entry at node + 8: nickname + 8, fixed_height + 0xD0; core\flexe.h FontList). What a plugin or FLvibed
    // (its game text size, modules\hud\src\extras\gametext.cpp) wrote there is what the next fit realises, not fonts.ini's value
    const u32 fhead = *reinterpret_cast<const u32*>(0x61651C);
    u32 fnode = fhead ? *reinterpret_cast<const u32*>(fhead) : 0;
    for (int g2 = 0; fnode && fnode != fhead && g2 < 256; ++g2, fnode = *reinterpret_cast<const u32*>(fnode))
    {
        char nick[64] = {};
        memcpy(nick, reinterpret_cast<const void*>(fnode + 16), sizeof nick - 1);
        fprintf(f, "font %s %.9g\n", nick, *reinterpret_cast<const float*>(fnode + 8 + 0xD0));
    }
}
void DumpUi(FILE* f)
{
    __try
    {
        DumpUiRead(f);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        fprintf(f, "FAULT\n");
    }
}

// The pass's start (audit 335_): inside the game's UiRender itself, at 0x59E30A where it reads [0x67DCF0] (`mov eax, [0x67DCF0]`,
// 5 position-free bytes, after its stack set-up), so after whatever a hook at its entry drew first - FLvibed's HUD 2 draws its
// under layer there (core\host\router.cpp UiRenderHook) - and before the game's own drawing: the capture is the game's pass alone
// and never reads the state of HUD 2's draws. (Before E2 it hooked the entry 0x59E300 and logged HUD 2's under layer too.)
void __cdecl UiEnter();
void __cdecl UiEnterMid()
{
    if (g_enteredEarly) // (flags bit 1 or 2: this frame was cleared and is logged from the pass's entry or the HUD flushes already)
    {
        if (g_logging)
            Add("uipass\n"); // (the line before the game's own pass: what precedes it is the entry's or the HUD flushes' draws)
        return void(g_enteredEarly = false);
    }
    UiEnter();
}
// flags bit 1 (326_ "HUD 2 MENUS"): the frame cleared and logged from the UI pass's entry 0x59E300, before FLvibed's hook there
// (chained after it: its E9 relocated) - so HUD 2's under pass (the skin's glass and plates over the menus and windows, the pages'
// under layer, the 3D views' backings) is in the capture, drawn over the flat backdrop in the game's order. The classic proofs
// never set it (their capture is the game's pass alone, UiMidHook's).
void __cdecl UiEntryHook()
{
    if (g_fromEntry && g_left > 0 && !g_logging)
    {
        UiEnter();
        g_enteredEarly = g_uiRan;
    }
    g_uiEntryTramp();
}
// flags bit 2 (plan_050 unit 18, hole 4; read 4 Dec 2026): in flight the HUD's indicator parts are not drawn inside UiRender.
// The UI update (0x59E080, from FrameUpdate) runs the indicators' slot 6 0x4EC450, whose target draw 0x4EF030 queues the
// bracket's corners (and the off-screen arrows) through HudDrawPart 0x559900 into the batch [0x679A28]; WorldUpdate then, after
// the game camera's scene (0x54B111), flushes the line batches (0x54B114 CALL 0x5A2A20: the lead crosses' lines), the parts
// (0x54B119 CALL 0x559C20) and a text batch (0x54B11E CALL 0x417F10), and only then calls UiRender (0x54B123). A clear at
// 0x59E30A wiped all of those. With the bit the frame is cleared and logged from 0x54B114 (a hook replacing that call, which
// the hook makes itself), so the HUD's flushes are in the frame, drawn over the backdrop in the game's order; the frame's header
// says `from=hudflush`. Elsewhere (docked, menus: no WorldUpdate) the frame starts at 0x59E30A as before.
bool g_inHudFlush = false, g_hudFlushHooked = false;
void __cdecl HudFlushEnter()
{
    if (g_fromHud && g_left > 0 && !g_logging)
    {
        g_inHudFlush = true;
        UiEnter();
        g_inHudFlush = false;
        g_enteredEarly = g_uiRan;
    }
}
__declspec(naked) void HudFlushHook()
{
    __asm {
        pushad
        pushfd
        call HudFlushEnter
        popfd
        popad
        mov eax, 0x5A2A20
        call eax
        push 0x54B119
        ret
    }
}
bool HookHudFlush()
{
    BYTE* at = reinterpret_cast<BYTE*>(0x54B114);
    int32_t rel = 0;
    memcpy(&rel, at + 1, 4);
    if (at[0] != 0xE8 || reinterpret_cast<uintptr_t>(at) + 5 + rel != 0x5A2A20)
        return Log("classicref: WorldUpdate's 0x54B114 is not CALL 0x5A2A20 (the HUD flushes not hooked)"), false;
    DWORD old;
    VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old);
    at[0] = 0xE9;
    rel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&HudFlushHook) - (reinterpret_cast<uintptr_t>(at) + 5));
    memcpy(at + 1, &rel, 4);
    VirtualProtect(at, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, 5);
    Log("classicref: WorldUpdate's HUD flushes hooked at 0x54B114");
    return true;
}
__declspec(naked) void UiMidHook()
{
    __asm {
        pushad
        pushfd
        call UiEnterMid
        popfd
        popad
        mov eax, dword ptr ds:[0x67DCF0]
        push 0x59E30F
        ret
    }
}
bool HookUiMid()
{
    BYTE* at = reinterpret_cast<BYTE*>(0x59E30A);
    static const BYTE want[] = {0xA1, 0xF0, 0xDC, 0x67, 0x00};
    if (memcmp(at, want, sizeof want))
        return Log("classicref: UiRender's 0x59E30A holds other bytes (not hooked)"), false;
    DWORD old;
    VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old);
    at[0] = 0xE9;
    const int32_t rel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(&UiMidHook) - (reinterpret_cast<uintptr_t>(at) + 5));
    memcpy(at + 1, &rel, 4);
    VirtualProtect(at, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, 5);
    Log("classicref: UiRender hooked at 0x59E30A (after its entry's hooks)");
    return true;
}
void __cdecl UiEnter()
{
    g_uiRan = false;
    if (g_left > 0 && g_dev)
    {
        __try
        {
            g_uiSkip = *reinterpret_cast<const int*>(0x67DCF0);
            g_mip0 = *reinterpret_cast<const u32*>(0x610860);
            struct
            {
                DWORD x, y, w, h;
                float zn, zf;
            } vp = {}, full = {};
            V<HRESULT>(g_dev, 41, static_cast<void*>(&vp));
            void* bb = nullptr;
            u32 desc[8] = {};
            if (SUCCEEDED(V<HRESULT>(g_dev, 16, 0u, 0u, &bb)) && bb)
            {
                V<HRESULT>(bb, 8, static_cast<void*>(desc));
                Rel(bb);
            }
            full = {0, 0, desc[6], desc[7], 0.0f, 1.0f};
            V<HRESULT>(g_dev, 40, static_cast<void*>(&full));
            V<HRESULT>(g_dev, 36, 0u, static_cast<const void*>(nullptr), 1u /*TARGET*/, g_col[g_frame & 1], 1.0f, 0u);
            V<HRESULT>(g_dev, 40, static_cast<void*>(&vp));
            g_log.clear();
            g_texHash.clear();
            Add("frame %d colour %06X viewport-at-entry %u,%u,%u,%u,%.6g,%.6g%s%s\n", g_frame, g_col[g_frame & 1], vp.x, vp.y,
                vp.w, vp.h, vp.zn, vp.zf, g_inHudFlush ? " from=hudflush" : "", g_lineHooked ? " lines=logged" : "");
            g_log += g_pendParts; // (the part calls queued since the last frame: drawn by this frame's flushes)
            g_pendParts.clear();
            PatchSlots(true);
            g_logging = true;
            g_uiRan = true;
            ProbeStart();
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            Log("classicref: fault at the UI pass's entry");
            g_left = 0;
        }
    }
}

void WriteFrame();
void __cdecl CursorHook()
{
    // flags bit 0: the cursor pass logged too (FLvibed's overlays inside it), the frame written after it
    if (g_logging && g_throughOverlays)
    {
        ProbeAt("cursor-in");
        g_cursorTramp();
        WriteFrame();
        return;
    }
    const bool wrote = g_logging;
    WriteFrame();
    g_cursorTramp();
    if (wrote)
        ProbeAt("cursor-out");
}

void WriteFrame()
{
    if (g_logging)
    {
        g_logging = false;
        PatchSlots(false);
        SyncRelease();
        if (g_uiRan)
        {
            ProbeAt("write");
            const std::string grab = Grab(g_dev);
            const std::string base = g_out + "\\frame_" + std::to_string(g_frame);
            if (FILE* f = fopen((base + ".draws.txt").c_str(), "wb"))
            {
                fprintf(f, "%s\n", grab.c_str());
                fwrite(g_log.data(), 1, g_log.size(), f);
                fclose(f);
            }
            if (FILE* f = fopen((base + ".ui.txt").c_str(), "wb"))
            {
                DumpUi(f);
                fclose(f);
            }
            Log("classicref: frame %d written (%s)", g_frame, grab.c_str());
            LibLog("frame " + std::to_string(g_frame)); // the library's state at this frame: every line above
            WireMark(g_frame); // (wire.txt: the builds above it are the ones this frame's view lines drew)
            ++g_frame;
            --g_left;
            g_pendParts.clear(); // (calls from here on are the next frame's)
            if (g_left == 0)
                if (FILE* f = fopen((g_out + "\\done.txt").c_str(), "wb"))
                    fprintf(f, "frames %d\n", g_frame), fclose(f);
        }
    }
}

// ---------------------------------------------------------------- the text (audit 326_ C2, 334_)
// While a frame is logged, each text the pass lays out and paints is written into the draw log in call order, so the bench's
// native text can be judged against the game's own inputs (what string, which font, which box) and its own pages:
//   textbox  at Font::String's children draw 0x4143C0 (thiscall ECX = the draw origin {x, y, width, height, h-align,
//            v-align}; args the string holder, then two trims): the box, the holder's text, its font (nickname, fixed
//            height, realised lfHeight and tmHeight), the multi-line flag and line cap, the pass's tint [0x616674]
//   textpaint after a FontString line's paint 0x412E50 (thiscall, args origin*, trim left, trim right): the origin, the
//            line, its font, its size, shadow colour (+0x24) and flag (+0x28), and its page grid (+0x14: page size, offset,
//            drawn part)
//   numpaint after a NumberString's paint 0x4137A0: the origin, the glyph bytes (+0x08..+0x0C), its font (+0x14), shadow
//            colour (+0x1C) and flag (+0x20)
// Every read is guarded (a fault skips the line); nothing is written to the game.
using DrawChildrenFn = void(__thiscall*)(void*, void*, void*, void*);
using TextPaintFn = void(__thiscall*)(void*, const float*, float, float);
DrawChildrenFn g_drawChildren = nullptr;
TextPaintFn g_textPaint = nullptr, g_numPaint = nullptr;

void AddWide(const char* key, const wchar_t* s)
{
    Add(" %s=", key);
    for (int i = 0; s && s[i] && i < 1024; ++i)
        Add("%04x", static_cast<unsigned>(s[i]));
}
void AddFont(const BYTE* font)
{
    if (!font)
        return Add(" font=none");
    char name[65] = {};
    memcpy(name, font + 8, 64);
    for (char& c : name)
        if (c == ' ')
            c = '_';
    Add(" font=%s fixed=%.9g lfh=%d tmh=%d face=%.31s", name[0] ? name : "?", *reinterpret_cast<const float*>(font + 0xD0),
        *reinterpret_cast<const int*>(font + 0x11C), *reinterpret_cast<const int*>(font + 0x120),
        reinterpret_cast<const char*>(font + 0xF8));
}
void LogTextBox(const float* o, const BYTE* str, float a, float b)
{
    __try
    {
        Add("textbox box=%.9g,%.9g,%.9g,%.9g align=%u,%u trims=%.9g,%.9g ml=%u max=%d tint=%08X", o[0], o[1], o[2], o[3],
            reinterpret_cast<const u32*>(o)[4], reinterpret_cast<const u32*>(o)[5], a, b, str[0x30], *reinterpret_cast<const int*>(str + 8),
            *reinterpret_cast<const u32*>(0x616674));
        AddFont(*reinterpret_cast<BYTE* const*>(str + 0x1C));
        AddWide("text", *reinterpret_cast<wchar_t* const*>(str));
        Add("\n");
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        Add(" FAULT\n");
    }
}
void LogTextPaint(const BYTE* self, const float* o, float a, float b)
{
    __try
    {
        Add("textpaint origin=%.9g,%.9g trims=%.9g,%.9g size=%d,%d colour=%08X shadow=%u tint=%08X", o[0], o[1], a, b,
            *reinterpret_cast<const int*>(self + 0x18), *reinterpret_cast<const int*>(self + 0x1C), *reinterpret_cast<const u32*>(self + 0x24),
            self[0x28], *reinterpret_cast<const u32*>(0x616674));
        AddFont(*reinterpret_cast<BYTE* const*>(self + 0xC));
        Add(" pages=");
        int n = 0;
        for (const BYTE* row = *reinterpret_cast<BYTE* const*>(self + 0x14); row && n < 64; row = *reinterpret_cast<BYTE* const*>(row + 0x24))
            for (const BYTE* pg = row; pg && n < 64; pg = *reinterpret_cast<BYTE* const*>(pg + 0x20), ++n)
                Add("%s%ux%u:%d,%d:%ux%u", n ? ";" : "", *reinterpret_cast<const u32*>(pg + 4), *reinterpret_cast<const u32*>(pg + 8),
                    *reinterpret_cast<const int*>(pg + 0x10), *reinterpret_cast<const int*>(pg + 0x14), *reinterpret_cast<const u32*>(pg + 0x18),
                    *reinterpret_cast<const u32*>(pg + 0x1C));
        AddWide("text", *reinterpret_cast<wchar_t* const*>(self + 4));
        Add("\n");
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        Add(" FAULT\n");
    }
}
void LogNumPaint(const BYTE* self, const float* o)
{
    __try
    {
        Add("numpaint origin=%.9g,%.9g colour=%08X shadow=%u tint=%08X", o[0], o[1], *reinterpret_cast<const u32*>(self + 0x1C), self[0x20],
            *reinterpret_cast<const u32*>(0x616674));
        AddFont(*reinterpret_cast<BYTE* const*>(self + 0x14));
        Add(" glyphs=");
        const BYTE* g0 = *reinterpret_cast<BYTE* const*>(self + 8);
        const BYTE* g1 = *reinterpret_cast<BYTE* const*>(self + 0xC);
        for (const BYTE* g = g0; g && g < g1 && g - g0 < 256; ++g)
            Add("%02x", *g);
        Add("\n");
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        Add(" FAULT\n");
    }
}
// With flags bit 2, a call made before the frame's logging began (the UI update: the indicators' names and distances, the line
// batches' adds, queued for WorldUpdate's flushes 0x54B114..0x54B11E, which this frame draws first) is logged too, into
// g_pendParts, its line ending ` pre` (UiEnter puts g_pendParts at the head of the frame's log)
bool PreLog()
{
    return !g_logging && g_fromHud && g_left > 0 && g_pendParts.size() < (1u << 20);
}
void PreDone(size_t at) // (after the line was written into the swapped buffer from `at`: its end marked, the buffers back)
{
    if (g_log.size() > at && g_log.back() == '\n')
    {
        g_log.pop_back();
        g_log += " pre\n";
    }
    g_log.swap(g_pendParts);
}
void __fastcall DrawChildrenHook(void* origin, void*, void* str, void* a, void* b)
{
    const bool pre = PreLog();
    if ((g_logging || pre) && str)
    {
        float fa = 0, fb = 0;
        memcpy(&fa, &a, 4), memcpy(&fb, &b, 4);
        if (pre)
            g_log.swap(g_pendParts);
        const size_t at = g_log.size();
        LogTextBox(static_cast<const float*>(origin), static_cast<const BYTE*>(str), fa, fb);
        if (pre)
            PreDone(at);
    }
    g_drawChildren(origin, str, a, b);
}
void __fastcall TextPaintHook(void* self, void*, const float* origin, float a, float b)
{
    g_textPaint(self, origin, a, b);
    const bool pre = PreLog();
    if ((g_logging || pre) && self && origin)
    {
        if (pre)
            g_log.swap(g_pendParts);
        const size_t at = g_log.size();
        LogTextPaint(static_cast<const BYTE*>(self), origin, a, b);
        if (pre)
            PreDone(at);
    }
}
void __fastcall NumPaintHook(void* self, void*, const float* origin, float a, float b)
{
    g_numPaint(self, origin, a, b);
    const bool pre = PreLog();
    if ((g_logging || pre) && self && origin)
    {
        if (pre)
            g_log.swap(g_pendParts);
        const size_t at = g_log.size();
        LogNumPaint(static_cast<const BYTE*>(self), origin);
        if (pre)
            PreDone(at);
    }
}

// ---------------------------------------------------------------- the interface's mesh draw (audit 335_ "E2 part 4")
// 0x59EFA0: thiscall(holder, camera, char, float scale, flags), ret 10h; the icon button's 0x559AA0 and the image control's
// 0x588770 call it with the control's mesh holder (+0x80), whose +4 is the engine instance drawn and +0x14 .. +0x24 the colour
// a HUDIconMaterial takes (the instance's user data). Logged as the draw sees them, before the device calls it makes:
//   meshdraw holder=<h> inst=<i> tint=<5 floats> pos=<3> ori=<9> model=<file>|<res2>
// because a control's records are read after the pass (the cursor pass) and the window's first frame hands the mount toggle
// another instance after its draw (the equipment window: the draw holds mount.3db's, the records unmount.3db's).
using MeshDrawFn = void(__thiscall*)(void*, void*, int, float, u32);
MeshDrawFn g_meshDraw = nullptr;
bool ReadHolder(const BYTE* holder, u32& inst, float* tint)
{
    __try
    {
        inst = *reinterpret_cast<const u32*>(holder + 4);
        memcpy(tint, holder + 0x14, 5 * sizeof(float));
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
bool ReadPose(u32 inst, float* t)
{
    __try
    {
        void* eng = *reinterpret_cast<void**>(*reinterpret_cast<const u32*>(0x5C6D90));
        const float* p = eng ? V<float*>(eng, 40, reinterpret_cast<void*>(static_cast<uintptr_t>(inst))) : nullptr;
        if (!p)
            return false;
        memcpy(t, p, 12 * sizeof(float));
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
void LogMeshDraw(const BYTE* holder)
{
    u32 inst = 0xFFFFFFFFu;
    float tint[5] = {}, t[12] = {};
    if (!ReadHolder(holder, inst, tint))
        return Add("meshdraw holder=%08X inst=? (unreadable)\n", static_cast<unsigned>(reinterpret_cast<uintptr_t>(holder)));
    Add("meshdraw holder=%08X inst=%08X", static_cast<unsigned>(reinterpret_cast<uintptr_t>(holder)), inst);
    AddFloats("tint", tint, 5);
    if (inst != 0xFFFFFFFFu && ReadPose(inst, t))
        Add(" pos=%.9g,%.9g,%.9g", t[9], t[10], t[11]), AddFloats("ori", t, 9);
    auto in = g_instances.find(inst);
    Add(" model=%s\n", in != g_instances.end() ? in->second.c_str() : "?");
}
void __fastcall MeshDrawHook(void* holder, void*, void* camera, int b, float scale, u32 flags)
{
    if (g_logging && holder)
        LogMeshDraw(static_cast<const BYTE*>(holder));
    g_meshDraw(holder, camera, b, scale, flags);
}

// ---------------------------------------------------------------- the gauges and the indicator parts (plan_050 unit 18)
// HUD_Core's draw 0x4D56D0 fills its three bars through 0x4D5410 (stdcall(float y, u32 colour, float fraction), RET 0Ch; read
// 4 Dec 2026): y in a 768-line screen's rows, the colour ARGB, the share filled - the ship's state, which no record holds.
// Logged in call order, before the device call it makes:   gauge y=<g> colour=<ARGB> fraction=<g>
// HudDrawPart 0x559900 (cdecl(part record, const Vector* pos, const u8* colour RGBA, float scale, int corner, float angle), the
// target indicators' brackets and arrows; the icon button's 0x559AA0 calls it too) from any caller but the icon button's:
//   part from=<return address> rec=<record> pos=<3> colour=<RGBA bytes> scale=<g> corner=<n> angle=<g> cell=<u,v,size>
//        sheet=<texture> recscale=<g>[ pre]
// ` pre`: called before the frame's logging began (the indicators queue in the UI update; WorldUpdate's flush draws them: flags
// bit 2 above), so drawn by this frame's flush - frame_verb.cpp "The indicator parts" draws them from the records.
using GaugeFn = void(__stdcall*)(float, u32, float);
GaugeFn g_gauge = nullptr;
void __stdcall GaugeHook(float y, u32 colour, float fraction)
{
    if (g_logging)
        Add("gauge y=%.9g colour=%08X fraction=%.9g\n", y, colour, fraction);
    g_gauge(y, colour, fraction);
}
using PartFn = bool(__cdecl*)(u32, const float*, const BYTE*, float, int, float);
PartFn g_part = nullptr;
bool __cdecl PartHook(u32 rec, const float* pos, const BYTE* colour, float scale, int corner, float f)
{
    const uintptr_t from = reinterpret_cast<uintptr_t>(_ReturnAddress());
    // (a call before the frame's logging began - the indicators' queue in the UI update - goes into g_pendParts, which the
    // frame's start puts at the head of its log; " pre" marks it)
    if ((g_logging || (g_left > 0 && g_pendParts.size() < (1u << 18))) && !(from >= 0x559AA0 && from < 0x559C00))
    {
        const bool pre = !g_logging;
        if (pre)
            g_log.swap(g_pendParts);
        float p[3] = {}, r[5] = {};
        BYTE c[4] = {};
        __try
        {
            if (pos)
                memcpy(p, pos, sizeof p);
            if (colour)
                memcpy(c, colour, sizeof c);
            if (rec)
                memcpy(r, reinterpret_cast<const void*>(rec + 0x10), sizeof r);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
        }
        Add("part from=%08X rec=%08X", static_cast<unsigned>(from), rec);
        AddFloats("pos", p, 3);
        Add(" colour=%02X%02X%02X%02X scale=%.9g corner=%d angle=%.9g", c[0], c[1], c[2], c[3], scale, corner, f);
        // the record's +0x10 u, +0x14 v, +0x18 the cell's size, +0x1C the sheet, +0x20 its scale (frame_verb.cpp "The flat icons")
        u32 sheet = 0;
        memcpy(&sheet, &r[3], 4);
        Add(" cell=%.9g,%.9g,%.9g sheet=%08X recscale=%.9g%s\n", r[0], r[1], r[2], sheet, r[4], pre ? " pre" : "");
        if (pre)
            g_log.swap(g_pendParts);
    }
    return g_part(rec, pos, colour, scale, corner, f);
}
// The line batches (plan_050 unit 18, the lead cross row; read 4 Dec 2026): 0x5A2A40 (thiscall ECX = the batch; args const
// Vector* a, const Vector* b, u32 centre colour, u32 edge colour, float half-width; RET 14h) adds one line as two quads (frame_verb.cpp
// "The line batches"). 0x5A2940 is its cdecl wrapper into the batch 0x67DD68, called by the contacts' boxes 0x4EADA0 (from
// 0x4EBF70), the lead crosses 0x4F2070 and the waypoint 0x4EBDE0; 0x5A3420 (a vtable method) adds into 0x67DD90. Each call:
//   line batch=<ECX> from=<return address; through the wrapper, the wrapper's caller's> a=<3> b=<3> centre=<ARGB> edge=<ARGB>
//        w=<g>[ pre]
// ` pre` with flags bit 2 only (PreLog): queued in the UI update, flushed by WorldUpdate's 0x54B114 (0x5A2A20: 0x67DD90, then 0x67DD68)
using LineFn = void(__thiscall*)(void*, const float*, const float*, u32, u32, float);
LineFn g_line = nullptr;
void ReadVec3(const float* s, float* d)
{
    __try
    {
        if (s)
            memcpy(d, s, 12);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
}
void __fastcall LineHook(void* batch, void*, const float* a, const float* b, u32 centre, u32 edge, float w)
{
    const bool pre = PreLog();
    if (g_logging || pre)
    {
        const u32* ret = static_cast<const u32*>(_AddressOfReturnAddress());
        u32 from = ret[0];
        if (from >= 0x5A2940 && from < 0x5A2964) // (the wrapper pushed its five arguments; its own return address sits above them)
            from = ret[6];
        float p[3] = {}, q[3] = {};
        ReadVec3(a, p), ReadVec3(b, q);
        if (pre)
            g_log.swap(g_pendParts);
        const size_t at = g_log.size();
        Add("line batch=%08X from=%08X", static_cast<unsigned>(reinterpret_cast<uintptr_t>(batch)), from);
        AddFloats("a", p, 3);
        AddFloats("b", q, 3);
        Add(" centre=%08X edge=%08X w=%.9g\n", centre, edge, w);
        if (pre)
            PreDone(at);
    }
    g_line(batch, a, b, centre, edge, w);
}
// The GL layer's glEnd (plan_050 unit 18, the docked windows' draws; read 5 Dec 2026): 0x421690 (cdecl, no arguments; the
// exe's cmn\OpenGL.cpp emulation, research\repos\Freelancer-Decomp ... win3d_immediate.h "Win3DEnd") draws the vertices begun
// since glBegin as FVF 0x142 DrawPrimitiveUP / DrawIndexedPrimitiveUP by the mode at 0x616888 (2 lines, 3 strip, 4 triangles,
// 5 strip, 6 / 9 fan, 7 loop = a strip and a closing line: two draws, 8 quads), only when its vertex count 0x6168A8 is not 0.
// One line per such call, before the draws it makes (so before its one or two `draw` lines):
//   gl from=<return address: the caller's site> mode=<n> n=<vertices> ni=<indices 0x6168B4> idx=<0x6168AC: indexed>
using GlEndFn = void(__cdecl*)();
GlEndFn g_glEnd = nullptr;
void __cdecl GlEndHook()
{
    if (g_logging)
    {
        const u32 n = *reinterpret_cast<const u32*>(0x6168A8);
        if (n)
            Add("gl from=%08X mode=%u n=%u ni=%u idx=%u\n", static_cast<unsigned>(reinterpret_cast<uintptr_t>(_ReturnAddress())),
                *reinterpret_cast<const u32*>(0x616888), n, *reinterpret_cast<const u32*>(0x6168B4), *reinterpret_cast<const BYTE*>(0x6168AC));
    }
    g_glEnd();
}

// ---------------------------------------------------------------- the 3D views' wire (the ship / target panels, 5 Dec 2026)
// ViewDrawObject 0x406510 (core\flexe.h ViewDrawObject; read 5 Dec 2026: SUB ESP,0F4h .. RET 8): thiscall(scene = owner +
// 0x3A0, camera = owner + 0x3B8, const Transform* pose), called by TargetViewDraw 0x4E3C90 and HD Edition's HudStatus.dll (the
// owner = the panel control - 0x38). The scene is the watched object's wire as parts of 0x1C bytes ([scene] the array, [scene+4]
// the count, [scene+0xC] the vertices in all): +0 vertices, +4 their array (16 bytes each: x, y, z, ARGB), +8 indices, +0xC their
// array, +0x10 the engine part, +0x14 its colour, +0x19 drawn (ViewPrepare 0x4E7070: 0x4059D0 clears +0x19 of parts 1..,
// 0x4E6CB0 colours each equipment / armour group's part by its health through 0x405A00). It copies the drawn parts' vertices
// into one buffer, in order, and draws one line list (fvf 0x42); with the pipeline's state 7 set the world is 3DMathEngine's
// MulTransform(camera vt[0x40](), pose) (slot 0x1C), else the world is the pose and the view the camera's. Logged before the
// draw it makes (the draw log's next number), so the bench can build the wire from the model and these facts:
//   view <draw#> owner=<o> ctl=<o+0x38> from=<the caller: module+offset> opt12=<GameOption(12)> state7=<the pipeline's>
//        radius=<o+0x388> centre=<o+0x38C, 3> obj=<the watched CObject> flags=<its +0x4C> arch=<archetype id> nick=<nickname>
//        pose=<the pose argument, 9 + 3> objxf=<the object's +8, 9 + 3> player=<o+0x28's CObject> playerxf=<its +8, 9 + 3>
//        camxf=<o+0x3BC: the 12 floats ViewSetViewport 0x4E70E0 wrote> viewxf=<camera vt[0x40]()'s 12 floats>
//        parts=<count>:<vertices> part=<i>:<engine part>:<ARGB>:<drawn>:<vertices>:<indices> ... own=<o+0x380 .. +0x4C8, hex>
// The archetype through Common.dll's exports (CObject::get_archetype, Root::get_id); its nickname (Root +0xC) written only when
// CreateID gives the id back, else `?`. A fault while reading ends the line with ` FAULT` (the draw goes on).
// Checked in game 5 Dec 2026 (flight walks at 1280 x 800 on throw-away copies; HD Edition 0.7.1 and upstream: 18 wire draws
// each, all exact): the draw's world = MulTransform(viewxf, pose) in x86math's x87 order at 24-bit precision, as row vectors
// times diag(1, 1, -1, 1), bit for bit; viewxf = camxf's R^T and -TransposeTransform(R, t) (the camera's vt[0x40] 0x40F390),
// bit for bit; the vertex colours = the drawn parts' colours in order. arch resolves through the install's ini (bh_elite,
// li_fighter); the nickname read never passed the check there (`?`). Vanilla 1.1's walk draws no wire (no `view` line).
using ViewDrawFn = void(__thiscall*)(void*, void*, const float*);
ViewDrawFn g_viewDraw = nullptr;
struct ViewApi
{
    const void*(__fastcall* arch)(const void* obj, void* edx) = nullptr; // CObject::get_archetype
    u32(__fastcall* archId)(const void* arch, void* edx) = nullptr;      // Archetype::Root::get_id
    u32(__cdecl* createId)(const char* nickname) = nullptr;              // CreateID
};
ViewApi g_viewApi;
// A CObject of a watch holder (the panels' +0x398 / +0x28 hold one at +8), null when none (the game's own test: 0, 8, -4 none)
const BYTE* WatchedObject(u32 holder)
{
    if (!holder || holder == 8 || holder == 0xFFFFFFFCu)
        return nullptr;
    return *reinterpret_cast<const BYTE* const*>(static_cast<uintptr_t>(holder) + 8);
}
void LogViewRead(const BYTE* scene, void* cam, const float* pose, uintptr_t from)
{
    const BYTE* o = scene - 0x3A0;
    auto F = [&](int off) { return reinterpret_cast<const float*>(o + off); };
    auto U = [&](int off) { return *reinterpret_cast<const u32*>(o + off); };
    char mod[MAX_PATH] = "?";
    HMODULE m = nullptr;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCSTR>(from), &m) && m)
        GetModuleFileNameA(m, mod, MAX_PATH);
    const char* leaf = strrchr(mod, '\\');
    using OptionFn = int(__cdecl*)(int);
    long state7 = -1;
    if (void* pipe = *reinterpret_cast<void**>(*reinterpret_cast<const u32*>(0x5C6DE0)))
        V<long>(pipe, 6, 7ul, &state7); // (vt+0x18: the pipeline's state read the draw makes next)
    Add("view %d owner=%08X ctl=%08X from=%s+0x%X opt12=%d state7=%ld radius=%.9g", g_lastDraw + 1,
        static_cast<unsigned>(reinterpret_cast<uintptr_t>(o)), static_cast<unsigned>(reinterpret_cast<uintptr_t>(o) + 0x38),
        leaf ? leaf + 1 : mod, static_cast<unsigned>(from - reinterpret_cast<uintptr_t>(m)), reinterpret_cast<OptionFn>(0x5792B0)(0xC),
        state7, *F(0x388));
    AddFloats("centre", F(0x38C), 3);
    const BYTE* obj = WatchedObject(U(0x398));
    Add(" obj=%08X flags=%08X", static_cast<unsigned>(reinterpret_cast<uintptr_t>(obj)),
        obj ? *reinterpret_cast<const u32*>(obj + 0x4C) : 0u);
    const void* arch = obj && g_viewApi.arch ? g_viewApi.arch(obj, nullptr) : nullptr;
    const u32 id = arch && g_viewApi.archId ? g_viewApi.archId(arch, nullptr) : 0;
    const char* nick = arch ? *reinterpret_cast<const char* const*>(static_cast<const BYTE*>(arch) + 0xC) : nullptr;
    const bool named = nick && g_viewApi.createId && strnlen(nick, 64) < 64 && g_viewApi.createId(nick) == id;
    Add(" arch=%08X nick=%s", id, named ? nick : "?");
    AddFloats("pose", pose, 12);
    if (obj)
        AddFloats("objxf", reinterpret_cast<const float*>(obj + 8), 12);
    const BYTE* player = WatchedObject(U(0x28));
    Add(" player=%08X", static_cast<unsigned>(reinterpret_cast<uintptr_t>(player)));
    if (player)
        AddFloats("playerxf", reinterpret_cast<const float*>(player + 8), 12);
    AddFloats("camxf", F(0x3BC), 12);
    if (const float* view = V<const float*>(cam, 16)) // (vt+0x40: the camera's view, what the draw asks next)
        AddFloats("viewxf", view, 12);
    const BYTE* parts = *reinterpret_cast<const BYTE* const*>(scene);
    const int count = *reinterpret_cast<const int*>(scene + 4);
    Add(" parts=%d:%d", count, *reinterpret_cast<const int*>(scene + 0xC));
    for (int i = 0; parts && i < count && i < 4096; ++i)
    {
        const BYTE* p = parts + i * 0x1C;
        Add(" part=%d:%u:%08X:%u:%d:%d", i, *reinterpret_cast<const u32*>(p + 0x10), *reinterpret_cast<const u32*>(p + 0x14), p[0x19],
            *reinterpret_cast<const int*>(p), *reinterpret_cast<const int*>(p + 8));
    }
    Add(" own=%s\n", Hex(o + 0x380, 0x148).c_str());
}
void LogView(const BYTE* scene, void* cam, const float* pose, uintptr_t from)
{
    const size_t at = g_log.size();
    __try
    {
        LogViewRead(scene, cam, pose, from);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        if (g_log.size() > at && g_log.back() == '\n')
            g_log.pop_back();
        g_log += " FAULT\n";
    }
}
void __fastcall ViewDrawHook(void* scene, void*, void* cam, const float* pose)
{
    if (g_logging && scene && cam && pose)
        LogView(static_cast<const BYTE*>(scene), cam, pose, reinterpret_cast<uintptr_t>(_ReturnAddress()));
    g_viewDraw(scene, cam, pose);
}

// ---------------------------------------------------------------- the 3D views' wire cache build (5 Dec 2026, wirecap2)
// The scene ViewDrawObject draws is built once per watched object (the vtable method 0x4E6270 when the object changes, before
// any captured frame), so these hooks go on at Start, for the whole session, into <out>\wire.txt (read 5 Dec 2026):
// - ViewWireBuild 0x405B10 (core\flexe.h; MOV EAX,FS:[0] .. RET 8): bool thiscall(scene = owner + 0x3A0, root engine instance,
//   ARGB). It saves the root's transform (Engine vt+0xA0), sets the root to identity (vt+0x9C, vt+0x6C), counts the root and every
//   instance under it (vt+0xD8 GetRelatedInstance(root, 0, cursor): depth first, EngBase 0x66224D0), makes that many parts of 0x1C,
//   then per instance in that order: +0x10 the instance, +0x14 the ARGB, the transform vt+0xA0 gives NOW (root-relative: copied
//   by 0x406880, 12 floats), Engine vt+0x78 QueryInstance "1.11_IVMeshWire" -> ViewWirePart 0x405FB0, else "1.11_IMesh" ->
//   ViewMeshPart 0x406200 (both void thiscall(part, interface, const float* transform), ret 8; their only caller), else nothing
//   (0 vertices); then the root's transform back. ViewWirePart: the interface's vt+0x14 the VMeshData header, vt+0xC the
//   VWireData (+8 voff, +0xA vertices, +0xC indices, +0x10 the indices), each vertex through the math engine's vt+0x28 with the
//   transform. So the transform each part was built with exists only inside the build: logged by the part hooks.
// The engine's names (EngBase, read 5 Dec 2026): vt+0x68 GetInstanceName (0x6622530: the part record [inst+0xE8], none when
// [inst+0xC] is 0), vt+0x40 GetArchetypeName (0x6621850: the handle's name, Common names a model's archetype by its file path),
// vt+0xD4 GetInstanceParent (0x66224B0: [inst+0x10]); [inst+8] the instance's archetype (vt+0x64 0x66218A0 returns it after an
// AddRef: read raw here, no reference taken), [inst+0xC] the compound's. The watched object's equipment as ViewPrepare's 0x4E6EC0
// walks it (flags & 0x103 == 0x103, CEquipManager +0xE4, traverser 0x1FE0, each CEquip's vt+0x84 its root instance).
// wire.txt (values with a space have it as '*'; `-` none):
//   build <b> cache=<scene> owner=<scene-0x3A0> from=<caller module+offset> root=<instance> argb=<colour> cw=<x87 control word>
//         obj=<watched CObject> arch=<its archetype id> rootpart=<root's instance name> rootarch=<root's archetype name>
//   equip <b> <k> inst=<root instance> id=<CEquip +8> type=<+0x14> arch=<archetype id> hp=<hardpoint, CExternalEquip only>
//   part <b> <i> path=wire|mesh inst=<h> parent=<h> eq=<k or -> name=<instance name> arch=<[inst+8]'s name> carch=<[inst+0xC]'s>
//        xf=<the transform the part was built with, 12 floats: 3 x 3 rows then the position> nv=<vertices> ni=<indices>
//        argb=<part +0x14> [wire=<VWireData's first 16 bytes, hex> vmesh=<VMeshData's first 16 bytes, hex>]   (in build order)
//   end <b> r=<result> parts=<count>:<vertices>:<indices> p=<i>:<instance>:<vertices>:<indices>:<path w|m|->  ...
//   frame <n>   (a capture frame written: the builds above it are the ones its view lines drew)
// A fault while reading ends the line with ` FAULT` (the build goes on).
// Checked in game 5 Dec 2026 (flight walks at 1280 x 800 on throw-away copies, HD Edition 0.7.1 and upstream; evidence
// research\experience\bench\wirecap2_2026-12-05): two builds per walk (ship bh_elite 36 parts, target li_fighter 24), from
// 0x4E6270, before the frames; every part of the 36 wire draws joined (instance and counts) and rebuilt bit for bit from the model
// file and the logged transform (1012 parts with a wire, hull and equipment): the model file is carch (a compound's part) else
// arch (a lone .3db), DATA-relative as logged; its VWireData is the one whose first 16 bytes are wire=; each first-used vertex
// through TransformXform at the logged x87 precision (cw 027F: 53-bit, round to nearest; 24-bit misses), stored as a float. The
// mesh path never ran; 92 parts had neither interface (0 vertices: the CM / mine droppers' roots and the HpMount equipment).
using WireBuildFn = u32(__thiscall*)(void*, u32, u32);
using WirePartFn = void(__thiscall*)(void*, void*, const float*);
WireBuildFn g_wireBuild = nullptr;
WirePartFn g_wirePartWire = nullptr, g_wirePartMesh = nullptr;
unsigned g_wireSeq = 0;            // the builds so far
const BYTE* g_wireCache = nullptr; // the scene being built (null outside a build)
char g_wirePath[4096];             // per part of the build: 'w', 'm' or 0
char g_wl[8192];
size_t g_wn = 0;
struct WireEquip
{
    u32 inst;
    int k;
};
WireEquip g_wireEq[128];
int g_wireEqN = 0;
struct EngName
{
    const char* text;
    u32 crc;
};
struct CacheStr
{
    const char* text;
};
struct WireApi
{
    void*(__fastcall* traverser)(void*, void*, int) = nullptr;          // CEquipTraverser::CEquipTraverser(int)
    void*(__fastcall* traverse)(void*, void*, void*) = nullptr;         // CEquipManager::Traverse
    const void*(__fastcall* equipArch)(const void*, void*) = nullptr;   // CEquip::EquipArch
    void*(__cdecl* extCast)(void*) = nullptr;                           // CExternalEquip::cast
    CacheStr*(__fastcall* hpName)(const void*, void*, CacheStr*) = nullptr; // CExternalEquip::GetParentHPName
    bool tried = false;
};
WireApi g_wireApi;
void WireApiFind()
{
    if (g_wireApi.tried)
        return;
    g_wireApi.tried = true;
    if (HMODULE c = GetModuleHandleA("common.dll"))
    {
        g_wireApi.traverser = reinterpret_cast<decltype(g_wireApi.traverser)>(GetProcAddress(c, "??0CEquipTraverser@@QAE@H@Z"));
        g_wireApi.traverse = reinterpret_cast<decltype(g_wireApi.traverse)>(GetProcAddress(c, "?Traverse@CEquipManager@@QAEPAVCEquip@@AAVCEquipTraverser@@@Z"));
        g_wireApi.equipArch = reinterpret_cast<decltype(g_wireApi.equipArch)>(GetProcAddress(c, "?EquipArch@CEquip@@QBEPBUEquipment@Archetype@@XZ"));
        g_wireApi.extCast = reinterpret_cast<decltype(g_wireApi.extCast)>(GetProcAddress(c, "?cast@CExternalEquip@@SAPAV1@PAVCEquip@@@Z"));
        g_wireApi.hpName = reinterpret_cast<decltype(g_wireApi.hpName)>(GetProcAddress(c, "?GetParentHPName@CExternalEquip@@UBE?AUCacheString@@XZ"));
        // (the view line's archetype readers, set again by Arm: the builds come before it)
        g_viewApi.arch = reinterpret_cast<decltype(g_viewApi.arch)>(GetProcAddress(c, "?get_archetype@CObject@@QBEPAURoot@Archetype@@XZ"));
        g_viewApi.archId = reinterpret_cast<decltype(g_viewApi.archId)>(GetProcAddress(c, "?get_id@Root@Archetype@@QBEIXZ"));
    }
}
void WireAdd(const char* fmt, ...)
{
    if (g_wn >= sizeof g_wl - 1)
        return;
    va_list ap;
    va_start(ap, fmt);
    const int r = vsnprintf(g_wl + g_wn, sizeof g_wl - g_wn, fmt, ap);
    va_end(ap);
    g_wn = r < 0 ? sizeof g_wl - 1 : (std::min)(g_wn + static_cast<size_t>(r), sizeof g_wl - 1);
}
void WireFlush(bool fault)
{
    if (fault)
        WireAdd(" FAULT");
    if (FILE* f = fopen((g_out + "\\wire.txt").c_str(), "ab"))
        fprintf(f, "%s\n", g_wl), fclose(f);
    g_wn = 0, g_wl[0] = 0;
}
void* WireEngine()
{
    return *reinterpret_cast<void**>(*reinterpret_cast<const uintptr_t*>(0x5C6D90)); // (the import slot: Engine, **slot)
}
// A name into the line, spaces as '*', at most 260 characters; `-` when none or unreadable (SEH-only helpers: no C++ objects)
void WireText(const char* s)
{
    char b[264];
    size_t n = 0;
    __try
    {
        for (; s && n < 260 && s[n]; ++n)
            b[n] = s[n] == ' ' ? '*' : (static_cast<BYTE>(s[n]) < 0x20 || static_cast<BYTE>(s[n]) > 0x7E ? '?' : s[n]);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        n = 0;
    }
    b[n] = 0;
    WireAdd("%s", n ? b : "-");
}
const char* WireInstName(void* eng, u32 inst)
{
    __try
    {
        EngName n = {};
        return V<EngName*>(eng, 26, &n, inst)->text; // vt+0x68 GetInstanceName(out, instance)
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return nullptr;
    }
}
const char* WireArchName(void* eng, u32 handle)
{
    __try
    {
        EngName n = {};
        return V<EngName*>(eng, 16, &n, handle)->text; // vt+0x40 GetArchetypeName(out, handle)
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return nullptr;
    }
}
u32 WireField(u32 inst, int off)
{
    __try
    {
        return inst && inst != 0xFFFFFFFFu ? *reinterpret_cast<const u32*>(static_cast<uintptr_t>(inst) + off) : 0;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}
u32 WireParent(void* eng, u32 inst)
{
    __try
    {
        return V<u32>(eng, 53, inst); // vt+0xD4 GetInstanceParent
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0xFFFFFFFFu;
    }
}
unsigned short WireControlWord()
{
    unsigned short cw = 0;
    __asm fnstcw cw
    return cw;
}
// The equipment: one `equip` line each (written as it is read), the list kept for the parts' eq=
void WireEquipRead(const BYTE* obj, unsigned b)
{
    if (!obj || (*reinterpret_cast<const u32*>(obj + 0x4C) & 0x103) != 0x103 || !g_wireApi.traverser || !g_wireApi.traverse)
        return;
    alignas(8) unsigned char trav[32] = {};
    g_wireApi.traverser(trav, nullptr, 0x1FE0);
    void* mgr = const_cast<BYTE*>(obj) + 0xE4;
    for (void* e = g_wireApi.traverse(mgr, nullptr, trav); e && g_wireEqN < 128; e = g_wireApi.traverse(mgr, nullptr, trav))
    {
        const BYTE* q = static_cast<const BYTE*>(e);
        using RootFn = u32(__thiscall*)(void*);
        const u32 inst = reinterpret_cast<RootFn>((*static_cast<void***>(e))[0x84 / 4])(e);
        const int k = g_wireEqN;
        g_wireEq[g_wireEqN++] = {inst, k};
        const void* arch = g_wireApi.equipArch ? g_wireApi.equipArch(e, nullptr) : nullptr;
        WireAdd("equip %u %d inst=%08X id=%u type=%08X arch=%08X hp=", b, k, inst, *reinterpret_cast<const unsigned short*>(q + 8),
                *reinterpret_cast<const u32*>(q + 0x14), arch && g_viewApi.archId ? g_viewApi.archId(arch, nullptr) : 0u);
        CacheStr hp = {};
        if (void* ext = g_wireApi.extCast ? g_wireApi.extCast(e) : nullptr)
            if (g_wireApi.hpName)
                g_wireApi.hpName(ext, nullptr, &hp);
        WireText(hp.text);
        WireFlush(false);
    }
}
void WireBuildRead(const BYTE* cache, u32 root, u32 argb, uintptr_t from, unsigned b)
{
    char mod[MAX_PATH] = "?";
    HMODULE m = nullptr;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCSTR>(from), &m) && m)
        GetModuleFileNameA(m, mod, MAX_PATH);
    const char* leaf = strrchr(mod, '\\');
    void* eng = WireEngine();
    const BYTE* owner = cache - 0x3A0;
    WireAdd("build %u cache=%08X owner=%08X from=%s+0x%X root=%08X argb=%08X cw=%04X", b,
            static_cast<unsigned>(reinterpret_cast<uintptr_t>(cache)), static_cast<unsigned>(reinterpret_cast<uintptr_t>(owner)),
            leaf ? leaf + 1 : mod, static_cast<unsigned>(from - reinterpret_cast<uintptr_t>(m)), root, argb, WireControlWord());
    const BYTE* obj = WatchedObject(*reinterpret_cast<const u32*>(owner + 0x398));
    const void* arch = obj && g_viewApi.arch ? g_viewApi.arch(obj, nullptr) : nullptr;
    WireAdd(" obj=%08X arch=%08X rootpart=", static_cast<unsigned>(reinterpret_cast<uintptr_t>(obj)),
            arch && g_viewApi.archId ? g_viewApi.archId(arch, nullptr) : 0u);
    WireText(WireInstName(eng, root));
    WireAdd(" rootarch=");
    WireText(WireArchName(eng, WireField(root, 8)));
    WireFlush(false);
    WireEquipRead(obj, b);
}
void WireBuildLog(const BYTE* cache, u32 root, u32 argb, uintptr_t from, unsigned b)
{
    __try
    {
        WireBuildRead(cache, root, argb, from, b);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        WireFlush(true);
    }
}
void WirePartRead(const BYTE* part, void* iface, const float* xf, char path)
{
    void* eng = WireEngine();
    const BYTE* parts = g_wireCache ? *reinterpret_cast<const BYTE* const*>(g_wireCache) : nullptr;
    const int i = parts ? static_cast<int>((part - parts) / 0x1C) : -1;
    if (i >= 0 && i < static_cast<int>(sizeof g_wirePath))
        g_wirePath[i] = path;
    const u32 inst = *reinterpret_cast<const u32*>(part + 0x10);
    int eq = -1;
    for (u32 at = inst, n = 0; eq < 0 && at && at != 0xFFFFFFFFu && n < 64; at = WireParent(eng, at), ++n)
        for (int k = 0; k < g_wireEqN; ++k)
            if (g_wireEq[k].inst == at)
                eq = k;
    WireAdd("part %u %d path=%s inst=%08X parent=%08X eq=", g_wireSeq, i, path == 'w' ? "wire" : "mesh", inst, WireParent(eng, inst));
    if (eq < 0)
        WireAdd("-");
    else
        WireAdd("%d", eq);
    WireAdd(" name=");
    WireText(WireInstName(eng, inst));
    WireAdd(" arch=");
    WireText(WireArchName(eng, WireField(inst, 8)));
    WireAdd(" carch=");
    WireText(WireArchName(eng, WireField(inst, 0xC)));
    WireAdd(" xf=");
    for (int k = 0; k < 12; ++k)
        WireAdd(k ? ",%.9g" : "%.9g", xf[k]);
    WireAdd(" nv=%d ni=%d argb=%08X", *reinterpret_cast<const int*>(part), *reinterpret_cast<const int*>(part + 8),
            *reinterpret_cast<const u32*>(part + 0x14));
    if (path == 'w')
    {
        using GetFn = const BYTE*(__thiscall*)(void*);
        const BYTE* wire = reinterpret_cast<GetFn>((*static_cast<void***>(iface))[0xC / 4])(iface);
        const BYTE* mesh = reinterpret_cast<GetFn>((*static_cast<void***>(iface))[0x14 / 4])(iface);
        static const char* d = "0123456789abcdef";
        WireAdd(" wire=");
        for (int k = 0; wire && k < 16; ++k)
            WireAdd("%c%c", d[wire[k] >> 4], d[wire[k] & 15]);
        WireAdd(" vmesh=");
        for (int k = 0; mesh && k < 16; ++k)
            WireAdd("%c%c", d[mesh[k] >> 4], d[mesh[k] & 15]);
    }
}
void WirePartLog(const BYTE* part, void* iface, const float* xf, char path)
{
    __try
    {
        WirePartRead(part, iface, xf, path);
        WireFlush(false);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        WireFlush(true);
    }
}
void WireEndRead(const BYTE* cache, u32 r, unsigned b)
{
    const BYTE* parts = *reinterpret_cast<const BYTE* const*>(cache);
    const int count = *reinterpret_cast<const int*>(cache + 4);
    WireAdd("end %u r=%u parts=%d:%d:%d", b, r & 0xFF, count, *reinterpret_cast<const int*>(cache + 0xC),
            *reinterpret_cast<const int*>(cache + 8));
    for (int i = 0; parts && i < count && i < static_cast<int>(sizeof g_wirePath); ++i)
    {
        const BYTE* p = parts + i * 0x1C;
        WireAdd(" p=%d:%08X:%d:%d:%c", i, *reinterpret_cast<const u32*>(p + 0x10), *reinterpret_cast<const int*>(p),
                *reinterpret_cast<const int*>(p + 8), g_wirePath[i] ? g_wirePath[i] : '-');
    }
}
void WireEndLog(const BYTE* cache, u32 r, unsigned b)
{
    __try
    {
        WireEndRead(cache, r, b);
        WireFlush(false);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        WireFlush(true);
    }
}
u32 __fastcall WireBuildHook(void* cache, void*, u32 root, u32 argb)
{
    const uintptr_t from = reinterpret_cast<uintptr_t>(_ReturnAddress());
    WireApiFind();
    const unsigned b = ++g_wireSeq;
    g_wireEqN = 0;
    memset(g_wirePath, 0, sizeof g_wirePath);
    const bool log = cache && root != 0xFFFFFFFFu; // (the build's own test: -1 builds nothing)
    if (log)
        WireBuildLog(static_cast<const BYTE*>(cache), root, argb, from, b);
    const BYTE* outer = g_wireCache;
    g_wireCache = static_cast<const BYTE*>(cache);
    const u32 r = g_wireBuild(cache, root, argb);
    g_wireCache = outer;
    if (log)
        WireEndLog(static_cast<const BYTE*>(cache), r, b);
    return r;
}
void __fastcall WirePartWireHook(void* part, void*, void* iface, const float* xf)
{
    g_wirePartWire(part, iface, xf);
    if (part && iface && xf)
        WirePartLog(static_cast<const BYTE*>(part), iface, xf, 'w');
}
void __fastcall WirePartMeshHook(void* part, void*, void* iface, const float* xf)
{
    g_wirePartMesh(part, iface, xf);
    if (part && iface && xf)
        WirePartLog(static_cast<const BYTE*>(part), iface, xf, 'm');
}
void WireMark(int frame)
{
    if (!g_wireBuild)
        return;
    WireAdd("frame %d", frame);
    WireFlush(false);
}
// At Start: the three, position-free first bytes (or a jump already there); not fatal (no wire.txt, logged)
void HookWireBuild()
{
    static const BYTE build[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00}; // MOV EAX,FS:[0]
    static const BYTE wire[] = {0x83, 0xEC, 0x1C, 0x55, 0x56, 0x57};  // SUB ESP,1Ch / PUSH EBP / PUSH ESI / PUSH EDI
    static const BYTE mesh[] = {0x53, 0x8B, 0x5C, 0x24, 0x08};        // PUSH EBX / MOV EBX,[ESP+8]
    g_wirePartWire = reinterpret_cast<WirePartFn>(Chain(0x405FB0, wire, 6, reinterpret_cast<void*>(WirePartWireHook), "ViewWirePart"));
    g_wirePartMesh = reinterpret_cast<WirePartFn>(Chain(0x406200, mesh, 5, reinterpret_cast<void*>(WirePartMeshHook), "ViewMeshPart"));
    if (g_wirePartWire && g_wirePartMesh) // (the build hooked only with both parts: a part line never missing silently)
        g_wireBuild = reinterpret_cast<WireBuildFn>(Chain(0x405B10, build, 6, reinterpret_cast<void*>(WireBuildHook), "ViewWireBuild"));
    Log("classicref: the wire cache's build %s", g_wireBuild ? "hooked (wire.txt)" : "NOT hooked: no wire.txt");
}

// ---------------------------------------------------------------- the rich text (audit 339_ C2b): its own file
#include "flmptest_richref.h"

extern "C" __declspec(dllexport) int __cdecl ClassicRefArm(u32 colA, u32 colB, u32 frames, u32 flags)
{
    if (g_left > 0)
        return -4; // a capture is running: armed once at a time
    g_throughOverlays = (flags & 1) != 0;
    if (!g_dev)
        g_dev = FindDevice();
    if (!g_dev)
        return -1;
    g_vt = *static_cast<void***>(g_dev);
    if (!g_uiTramp)
    {
        static const BYTE cur[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00};
        if (!HookUiMid())
            return -2;
        g_uiTramp = reinterpret_cast<UiFn>(&UiMidHook); // (marks it done: the next Arm hooks nothing again)
        g_cursorTramp = reinterpret_cast<UiFn>(Chain(0x41F150, cur, 6, reinterpret_cast<void*>(CursorHook), "CursorUpdate"));
        if (!g_cursorTramp)
            return -2;
        // the text's three (334_): position-free first bytes (SUB ESP / PUSH / MOV), or a jump already there
        static const BYTE children[] = {0x83, 0xEC, 0x18, 0x53, 0x8B, 0x5C, 0x24, 0x20};
        static const BYTE paint[] = {0x81, 0xEC, 0xF0, 0x00, 0x00, 0x00};
        static const BYTE num[] = {0x81, 0xEC, 0xA4, 0x00, 0x00, 0x00};
        g_drawChildren = reinterpret_cast<DrawChildrenFn>(Chain(0x4143C0, children, 8, reinterpret_cast<void*>(DrawChildrenHook), "FontStringDrawChildren"));
        g_textPaint = reinterpret_cast<TextPaintFn>(Chain(0x412E50, paint, 6, reinterpret_cast<void*>(TextPaintHook), "FontStringPaint"));
        g_numPaint = reinterpret_cast<TextPaintFn>(Chain(0x4137A0, num, 6, reinterpret_cast<void*>(NumPaintHook), "NumberStringPaint"));
        if (!g_drawChildren || !g_textPaint || !g_numPaint)
            return -3;
        // the mesh draw (E2 part 4): MOV AL,[ESP+8] / SUB ESP,30h, position-free (not fatal: the frames go on without the
        // meshdraw lines and the drawer reads the records as before, logged)
        static const BYTE mesh[] = {0x8A, 0x44, 0x24, 0x08, 0x83, 0xEC, 0x30};
        g_meshDraw = reinterpret_cast<MeshDrawFn>(Chain(0x59EFA0, mesh, 7, reinterpret_cast<void*>(MeshDrawHook), "MeshDraw"));
        // the gauges' fill (PUSH -1 / PUSH imm32, position-free) and HudDrawPart (SUB ESP,28h / PUSH EBX / MOV EBX,[ESP+30h]);
        // not fatal: without them the frames have no `gauge` / `part` lines and the bench names the bars as not recorded
        static const BYTE gauge[] = {0x6A, 0xFF, 0x68, 0x98, 0xE0, 0x5B, 0x00};
        static const BYTE part[] = {0x83, 0xEC, 0x28, 0x53, 0x8B, 0x5C, 0x24, 0x30};
        g_gauge = reinterpret_cast<GaugeFn>(Chain(0x4D5410, gauge, 7, reinterpret_cast<void*>(GaugeHook), "GaugeFill"));
        g_part = reinterpret_cast<PartFn>(Chain(0x559900, part, 8, reinterpret_cast<void*>(PartHook), "HudDrawPart"));
        // the line batches' add (SUB ESP,18h / PUSH EBX / PUSH EBP / PUSH ESI / MOV ESI,ECX); not fatal: without it the frames have
        // no `line` lines (and no ` lines=logged` in their header) and the bench keeps the game's line draws
        static const BYTE line[] = {0x83, 0xEC, 0x18, 0x53, 0x55, 0x56, 0x8B, 0xF1};
        g_line = reinterpret_cast<LineFn>(Chain(0x5A2A40, line, 8, reinterpret_cast<void*>(LineHook), "LineAdd"));
        g_lineHooked = g_line != nullptr;
        // the GL layer's glEnd (MOV EAX,2004h, position-free; then a CALL); not fatal: without it the frames have no `gl` lines and
        // the bench keeps the game's GL draws
        static const BYTE glEnd[] = {0xB8, 0x04, 0x20, 0x00, 0x00};
        g_glEnd = reinterpret_cast<GlEndFn>(Chain(0x421690, glEnd, 5, reinterpret_cast<void*>(GlEndHook), "GlEnd"));
        // the 3D views' wire (SUB ESP,0F4h, position-free); not fatal: without it the frames have no `view` lines
        if (HMODULE common = GetModuleHandleA("common.dll"))
        {
            g_viewApi.arch = reinterpret_cast<decltype(g_viewApi.arch)>(GetProcAddress(common, "?get_archetype@CObject@@QBEPAURoot@Archetype@@XZ"));
            g_viewApi.archId = reinterpret_cast<decltype(g_viewApi.archId)>(GetProcAddress(common, "?get_id@Root@Archetype@@QBEIXZ"));
            g_viewApi.createId = reinterpret_cast<decltype(g_viewApi.createId)>(GetProcAddress(common, "?CreateID@@YAIPBD@Z"));
        }
        static const BYTE view[] = {0x81, 0xEC, 0xF4, 0x00, 0x00, 0x00};
        g_viewDraw = reinterpret_cast<ViewDrawFn>(Chain(0x406510, view, 6, reinterpret_cast<void*>(ViewDrawHook), "ViewDrawObject"));
        if (!RichHook()) // (not fatal: the frames go on without the rich text's lines, logged)
            Log("classicref: the rich text's draw not hooked: no richtext lines");
    }
    if (g_probeOn && !g_presentHooked)
    {
        const d9probe::Found found = d9probe::Find(g_dev);
        g_d9 = found.device, g_d9path = found.path;
        HookPresent();
    }
    if ((flags & 2) && !g_uiEntryTramp)
    {
        // the UI pass's entry (flags bit 1): MOV EAX,1008h (position-free; the __chkstk call after it is not), or FLvibed's E9
        static const BYTE entry[] = {0xB8, 0x08, 0x10, 0x00, 0x00};
        g_uiEntryTramp = reinterpret_cast<UiFn>(Chain(0x59E300, entry, 5, reinterpret_cast<void*>(UiEntryHook), "UiRender entry"));
        if (!g_uiEntryTramp)
            return -2;
    }
    if ((flags & 4) && !g_hudFlushHooked)
        g_hudFlushHooked = HookHudFlush(); // (not fatal: without it the frames start at 0x59E30A, logged)
    g_fromEntry = (flags & 2) != 0, g_fromHud = (flags & 4) != 0, g_enteredEarly = false;
    g_pendParts.clear();
    g_col[0] = colA, g_col[1] = colB;
    g_left = static_cast<int>(frames);
    Log("classicref: armed, %u frames, colours %06X / %06X, device %p", frames, colA, colB, g_dev);
    return 0;
}

// While the capture is on: every access violation's place, first chance (the module and offset, the address read or written),
// at most 64 - what a module's own guard catches leaves no address in its log (audit 335_: the hud module's faults in the walk)
LONG CALLBACK FirstChance(EXCEPTION_POINTERS* ep)
{
    static LONG count = 0;
    if (ep && ep->ExceptionRecord && ep->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION)
    {
        const EXCEPTION_RECORD* r = ep->ExceptionRecord;
        HMODULE m = nullptr, self = nullptr;
        char name[MAX_PATH] = "?";
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               static_cast<LPCSTR>(r->ExceptionAddress), &m) && m)
            GetModuleFileNameA(m, name, MAX_PATH);
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCSTR>(&FirstChance), &self);
        if (m == self || InterlockedIncrement(&count) > 64) // (this DLL's own probes, the device search's above all, are expected)
            return EXCEPTION_CONTINUE_SEARCH;
        const char* leaf = strrchr(name, '\\');
        const uintptr_t at = reinterpret_cast<uintptr_t>(r->ExceptionAddress);
        Log("classicref: access violation at %p (%s+0x%X), %s %p; esp %08X: %08X %08X %08X %08X", r->ExceptionAddress, leaf ? leaf + 1 : name,
            static_cast<unsigned>(at - reinterpret_cast<uintptr_t>(m)), r->NumberParameters > 1 && r->ExceptionInformation[0] ? "writing" : "reading",
            reinterpret_cast<void*>(r->NumberParameters > 1 ? r->ExceptionInformation[1] : 0), static_cast<unsigned>(ep->ContextRecord->Esp),
            reinterpret_cast<const u32*>(ep->ContextRecord->Esp)[0], reinterpret_cast<const u32*>(ep->ContextRecord->Esp)[1],
            reinterpret_cast<const u32*>(ep->ContextRecord->Esp)[2], reinterpret_cast<const u32*>(ep->ContextRecord->Esp)[3]);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

void Start(const char* out)
{
    g_out = out;
    g_sync = getenv("FLVIBED_CLASSICREF_SYNC") != nullptr;
    if (g_sync)
        Log("classicref: the back buffer resolved after every logged draw (FLVIBED_CLASSICREF_SYNC)");
    if (const char* probe = getenv("FLVIBED_CLASSICREF_PROBE"))
    {
        g_probeOn = true, g_probeRects = d9probe::ParseRects(probe);
        for (const char* s = getenv("FLVIBED_CLASSICREF_PROBE_AT"); s && *s;)
        {
            const char* e = strchr(s, ',');
            const std::string p = e ? std::string(s, e) : std::string(s);
            if (!p.empty())
                g_probeAt.push_back(p);
            s = e ? e + 1 : nullptr;
        }
    }
    AddVectoredExceptionHandler(1, FirstChance);
    CreateDirectoryA(g_out.c_str(), nullptr);
    auto fn = reinterpret_cast<BYTE*>(0x59EC80);
    static const BYTE want[] = {0x6A, 0xFF, 0x68};
    if (!memcmp(fn, want, 3))
    {
        g_meshLoad = reinterpret_cast<MeshLoadFn>(Trampoline(fn, 7));
        Detour(fn, reinterpret_cast<void*>(MeshLoadHook));
        DWORD old;
        VirtualProtect(fn + 5, 2, PAGE_EXECUTE_READWRITE, &old);
        fn[5] = fn[6] = 0x90;
        VirtualProtect(fn + 5, 2, old, &old);
    }
    // SwappedMaterial 0x42D4F0: SUB ESP,0Ch / PUSH ESI / MOV ESI,ECX (6 position-free bytes) checked before the patch
    auto sw = reinterpret_cast<BYTE*>(0x42D4F0);
    static const BYTE swWant[] = {0x83, 0xEC, 0x0C, 0x56, 0x8B, 0xF1};
    if (!memcmp(sw, swWant, sizeof swWant))
    {
        g_swap = reinterpret_cast<SwapFn>(Trampoline(sw, 6));
        Detour(sw, reinterpret_cast<void*>(SwapHook));
        DWORD old;
        VirtualProtect(sw + 5, 1, PAGE_EXECUTE_READWRITE, &old);
        sw[5] = 0x90;
        VirtualProtect(sw + 5, 1, old, &old);
    }
    HookWireBuild();
    if (FILE* f = fopen((g_out + "\\addr.txt").c_str(), "wb"))
    {
        fprintf(f, "arm 0x%08X\nmeshload %s\nswap %s\n", static_cast<unsigned>(reinterpret_cast<uintptr_t>(&ClassicRefArm)),
                g_meshLoad ? "hooked" : "NOT HOOKED", g_swap ? "hooked" : "NOT HOOKED");
        fclose(f);
    }
    Log("classicref: on, out %s, meshload %s, swap %s", g_out.c_str(), g_meshLoad ? "hooked" : "NOT HOOKED (unexpected bytes)",
        g_swap ? "hooked" : "NOT HOOKED (unexpected bytes)");
}
} // namespace classicref
