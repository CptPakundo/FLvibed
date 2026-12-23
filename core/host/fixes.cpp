// FLvibed - the game fixes that belong to no feature (the module split plan: core): the LAN list, the message pump, the mission message box's stale
// buttons.
#include "all.h"

#include "chosen.h"
#include "fixes.h"

#include "game/screens/missionbox_model.h"
#include "safemem.h"
#include "settings_bus.h"

extern "C" const SettingsBus* flv_settings_bus();

namespace fixes
{
// The multiplayer LAN list, IPv4 hosts only (ship it, never over another version of the fix):
// vanilla 1.1 lists a local server by its IPv6 link-local address and the connect fails. HD Edition's exe and FLUF's
// client patch skip an entry whose address is not IPv4 (exe::LanHostFilter, docs\game\multiplayer.md "The LAN list and
// IPv6"); FLvibed writes the same 13 bytes only where vanilla 1.1's own bytes are - any other content (that fix, another
// mod's) is left as it is.
static void LanListIpv4()
{
    static const u8 vanilla[13] = {0x51, 0x8D, 0x4C, 0x24, 0x20, 0x51, 0x8D, 0x8C, 0x24, 0xC8, 0x00, 0x00, 0x00};
    static const u8 fixed[13] = {0x40, 0x74, 0x63, 0x48, 0x51, 0x8D, 0x54, 0xE4, 0x20, 0x52, 0x83, 0xE9, 0x08};
    if (!exe::LanHostFilter.ok())
    {
        Log("LAN list: the site is not this game's (signature) - left alone");
        return;
    }
    u8* at = reinterpret_cast<u8*>(exe::LanHostFilter.get());
    if (memcmp(at, fixed, 13) == 0)
    {
        Log("LAN list: IPv4 only already (HD Edition's exe or another mod's fix) - left alone");
        return;
    }
    if (memcmp(at, vanilla, 13) != 0)
    {
        Log("LAN list: another patch at the site - left alone");
        return;
    }
    DWORD old = 0;
    if (!VirtualProtect(at, 13, PAGE_EXECUTE_READWRITE, &old))
        return;
    memcpy(at, fixed, 13);
    VirtualProtect(at, 13, old, &old);
    FlushInstructionCache(GetCurrentProcess(), at, 13);
    Log("LAN list: IPv4 hosts only (vanilla's list fixed as HD Edition's)");
}

// The message pump's GetMessage (`pump_no_block`, installed with the game hooks): a message that is there is taken at
// once (by the previous pointer when another plugin hooked the import, else PeekMessage PM_REMOVE - never a wait); none
// within 2 ms = WM_NULL (no window: DispatchMessage does nothing), so the pump returns and the frame runs. WM_QUIT
// still ends the loop (GetMessage's 0).
typedef BOOL(WINAPI* GetMessageFn)(LPMSG, HWND, UINT, UINT);
static GetMessageFn g_origGetMessage = nullptr;
static volatile LONG g_pumpEmpty = 0;

static bool g_noBlock = true; // `pump_no_block`

// The game's normal exit: WM_QUIT (its window closed: EXIT GAME, Alt+F4) ends the pump and WinMain's loop after it, on the game's
// thread with everything still there. What the player kept and a file had not taken is tried once more (core\settings_owed.h).
static void LastSave()
{
    const SettingsBus* bus = flv_settings_bus();
    if (!bus->OwedSection(0))
        return;
    __try
    {
        Log("settings: the game ends, owed writes -> %s", bus->SaveOwed([](const char* line) { Log("%s", line); }) ? "ok" : "not written");
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        Log("settings: the last save faulted");
    }
}

static BOOL TakeMessage(LPMSG msg, HWND wnd, UINT lo, UINT hi);
static BOOL WINAPI GetMessageHook(LPMSG msg, HWND wnd, UINT lo, UINT hi)
{
    const BOOL more = g_noBlock ? TakeMessage(msg, wnd, lo, hi) : g_origGetMessage(msg, wnd, lo, hi);
    static bool ended = false;
    if (!more && !ended)
        ended = true, LastSave(), chosen::Ended();
    return more;
}

static BOOL TakeMessage(LPMSG msg, HWND wnd, UINT lo, UINT hi)
{
    static const GetMessageFn real =
        reinterpret_cast<GetMessageFn>(GetProcAddress(GetModuleHandleA("user32.dll"), "GetMessageA"));
    for (int pass = 0; pass < 2; ++pass)
    {
        if (g_origGetMessage != real) // another plugin's hook first: hand it the call once a message is there
        {
            if (PeekMessageA(msg, wnd, lo, hi, PM_NOREMOVE))
                return g_origGetMessage(msg, wnd, lo, hi);
        }
        else if (PeekMessageA(msg, wnd, lo, hi, PM_REMOVE))
            return msg->message != WM_QUIT;
        if (pass == 0)
            MsgWaitForMultipleObjectsEx(0, nullptr, 2, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    }
    ZeroMemory(msg, sizeof(*msg));
    msg->message = WM_NULL;
    const LONG n = InterlockedIncrement(&g_pumpEmpty);
    if ((n & (n - 1)) == 0) // 1, 2, 4, 8 ...: the pump would have waited here
        Log("message pump: nothing to take after a peek (%ld times) - not waited", n);
    return TRUE;
}

// The mission message box's stale buttons (core\game\screens\missionbox_model.h ClearControls; docs\game\world\bretonia_part2.md "The
// mission message box's stale buttons"): the box's control fields are zeroed before its builder runs, so an OK press is never
// taken for a previous box's YES, DROP CARGO or CANCEL. Every box that worked before gets the same fields.
typedef bool(__fastcall* MissionMessageBuildFn)(void* box, void* edx, u32 a, u32 b);
static MissionMessageBuildFn g_origBuild = nullptr;

static bool __fastcall MissionMessageBuildHook(void* box, void* edx, u32 a, u32 b)
{
    if (box)
        missionbox::ClearControls(static_cast<unsigned char*>(box));
    return g_origBuild(box, edx, a, b);
}

// A save whose ship is not installed (a mod's, the mod gone). At the main menu the server reads every save (Server.dll 0x6D47120): it
// asks for the ship and, finding none, has Common.dll make the list of that ship's unharmed parts all the same, twice - a read through
// a null ship: the original 1.1 ended there at every start, before its menu, for one such save (docs\game\menus.md). No ship has no
// parts: the list stays as the server cleared it, and the save is read as HD Edition shows it.
typedef bool(__fastcall* PartsListFn)(const void* ship, void* edx, void* list);
static PartsListFn g_origParts = nullptr;

static bool __fastcall PartsListHook(const void* ship, void* edx, void* list)
{
    if (ship)
        return g_origParts(ship, edx, list);
    static bool said = false;
    if (!said)
        said = true, Log("saves: a ship that is not installed, its parts asked for: none (a saved game of another mod's?)");
    return false;
}

// LOAD of such a save ends both games, and so does selecting it in the window opened in a game (0x487CB0 reads the ship's name through
// null). So the game's own windows list it, name no ship and take no LOAD, as with no save selected; DELETE stands. HUD 2's pages ask
// the same of it themselves (h2_savetext.h Loads).
typedef const void*(__cdecl* GetShipFn)(u32); // Archetype::GetShip
static GetShipFn g_getShip = nullptr;
constexpr u32 kSaveShip = 0x230; // of a save's record: its ship (core\game\screens\savelist.cpp)

static u32 Word(u32 at)
{
    u32 v = 0;
    return at && safemem::Read(at, &v, 4) ? v : 0;
}
static bool ShipLost(u32 record)
{
    const u32 ship = record ? Word(record + kSaveShip) : 0;
    __try
    {
        return ship && g_getShip && !g_getShip(ship);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        static bool said = false;
        if (!said)
            said = true, Log("saves: a fault while a save's ship (%08X) was looked up: it counts as installed", ship);
        return false;
    }
}
static void NotLoaded(u32 record)
{
    char file[64] = {};
    (void)safemem::Read(record, file, sizeof file - 1);
    Log("saves: %s is not loaded: its ship is not installed", file);
}

// ---- in a game (NN_LoadSave): its entries +0x344..+0x348, 0x24 bytes each, the record first
typedef void(__fastcall* SaveRowFn)(void* window, void* edx, int row);
static SaveRowFn g_origSelect = nullptr, g_origLoadRow = nullptr;

static u32 RecordOf(const void* window, int row)
{
    const u32 w = static_cast<u32>(reinterpret_cast<uintptr_t>(window)), first = Word(w + 0x344), end = Word(w + 0x348);
    return first && row >= 0 && row < static_cast<int>((end - first) / 0x24) ? Word(first + static_cast<u32>(row) * 0x24) : 0;
}
static void __fastcall SelectHook(void* window, void* edx, int row)
{
    const u32 record = RecordOf(window, row), at = record + kSaveShip;
    if (!ShipLost(record))
        return g_origSelect(window, edx, row);
    const u32 ship = Word(at);
    if (!safemem::WriteAs<u32>(at, 0)) // (no ship: the window has an empty line for it)
        return;
    g_origSelect(window, edx, row);
    (void)safemem::WriteAs<u32>(at, ship);
    u8* const w = static_cast<u8*>(window);
    w[0x5D5] = 0; // LOAD off, as 0x487CB0 has it for no row: its byte 0, its word greyed
    void* const word = *reinterpret_cast<void**>(w + 0x5C4);
    if (!word)
        return;
    reinterpret_cast<u32(__thiscall*)(void*, u32, u32, u32)>((*static_cast<void***>(word))[0xA8 / 4])(word, 2, 1, 0);
}
static void __fastcall LoadRowHook(void* window, void* edx, int row) // (the button, a double click, the pad's A)
{
    if (const u32 record = RecordOf(window, row); ShipLost(record))
        return NotLoaded(record);
    g_origLoadRow(window, edx, row);
}

// ---- a death's LOAD AUTOSAVE, the other way to exe::LoadGame: the load window in its place, as the game does with no autosave (0x4BC830)
typedef void(__cdecl* LoadGameFn)(const char* file, bool skipAutosave);
static LoadGameFn g_origLoadGame = nullptr;

static void __cdecl LoadGameHook(const char* file, bool skipAutosave)
{
    const u32 first = file ? Word(static_cast<u32>(exe::SaveList.get())) : 0;
    char name[64] = {}, own[64] = {};
    (void)safemem::Read(reinterpret_cast<uintptr_t>(file), name, sizeof name - 1);
    u32 at = first;
    for (int n = 0; at && (at != first || !n) && n < 4096; at = Word(at), ++n)
        if (const u32 record = Word(at + 8); record && safemem::Read(record, own, sizeof own - 1) && !_stricmp(own, name))
        {
            if (!ShipLost(record))
                break;
            NotLoaded(record);
            hk::Call<void(__cdecl*)(int)>(exe::OpenNnLoadSave, 3);
            return;
        }
    g_origLoadGame(file, skipAutosave);
}

// ---- the main menu's load screen: its list +0xD8 (the selected row +0x8AC, the records +0x8C), LoadCharacter +0xC8 (taking
// a press +0x498), the delete question standing +0x318, leaving +0x110
typedef u32(__fastcall* FrontMsgFn)(void* screen, void* edx, u32 msg, u32 a, u32 b);
static FrontMsgFn g_origFront = nullptr;

static u32 FrontRecord(const void* screen)
{
    const u32 list = Word(static_cast<u32>(reinterpret_cast<uintptr_t>(screen)) + 0xD8), row = list ? Word(list + 0x8AC) : ~0u;
    return row < 256 && row < Word(list + 0x8A4) ? Word(list + 0x8C + 4 * row) : 0;
}
static u32 __fastcall FrontHook(void* screen, void* edx, u32 msg, u32 a, u32 b)
{
    if (msg == 0xF002 || (msg == 0x3004 && a == 0x3003)) // (a double click, LOAD)
        if (const u32 record = FrontRecord(screen); ShipLost(record))
            return NotLoaded(record), 1;
    const u32 r = g_origFront(screen, edx, msg, a, b);
    if (msg != 0xF001 && msg != 0x3004 && msg != 0x3006)
        return r;
    const u8* const s = static_cast<const u8*>(screen);
    if (u8* const load = *reinterpret_cast<u8* const*>(s + 0xC8); load && !s[0x110] && !s[0x318] && ShipLost(FrontRecord(screen)))
        load[0x498] = 0; // (as the screen opens, no row selected yet; it stays in sight: the screen is found by it, menu.cpp)
    return r;
}

static void LostShip()
{
    static const u8 own[] = {0x83, 0xEC, 0x08, 0x53, 0x55, 0x56, 0x57}; // sub esp,8; push ebx, ebp, esi, edi (the same in 1.1 and HD Edition)
    const char* const what = "a save whose ship is not installed";
    const HMODULE common = GetModuleHandleA("common.dll");
    if (!common)
        return Log("saves: Common.dll is not here: %s ends the game", what);
    const FARPROC at = GetProcAddress(common,
        "?get_undamaged_collision_group_list@EqObj@Archetype@@QBE_NAAV?$list@UCollisionGroupDesc@@V?$allocator@UCollisionGroupDesc@@@std@@@std@@@Z");
    if (!at || (memcmp(reinterpret_cast<const void*>(at), own, sizeof own) != 0 && *reinterpret_cast<const u8*>(at) != 0xE9))
        Log("saves: Common.dll's list of a ship's parts is not the one known - left alone");
    else
        g_origParts = reinterpret_cast<PartsListFn>(hk::Detour(reinterpret_cast<uintptr_t>(at), reinterpret_cast<void*>(PartsListHook), 5,
            "get_undamaged_collision_group_list", what));
    g_getShip = reinterpret_cast<GetShipFn>(GetProcAddress(common, "?GetShip@Archetype@@YAPAUShip@1@I@Z"));
    if (!g_getShip)
        return Log("saves: Common.dll has no GetShip: LOAD of %s ends the game", what);
    // SelectSave: sub esp,800h (6 bytes); LoadSaveIndex: push esi; mov esi,ecx; mov eax,[esi+344h] (9); LoadGame: mov eax,[esp+4]; cmp byte [eax],0 (7)
    g_origSelect = static_cast<SaveRowFn>(hk::Detour(exe::SelectSave, reinterpret_cast<void*>(SelectHook), 6, what));
    g_origLoadRow = static_cast<SaveRowFn>(hk::Detour(exe::LoadSaveIndex, reinterpret_cast<void*>(LoadRowHook), 9, what));
    if (exe::SaveList.ok() && exe::OpenNnLoadSave.ok())
        g_origLoadGame = static_cast<LoadGameFn>(hk::Detour(exe::LoadGame, reinterpret_cast<void*>(LoadGameHook), 7, what));
    if (exe::VtLoadScreen.ok())
        g_origFront = reinterpret_cast<FrontMsgFn>(hk::PatchVtable(reinterpret_cast<void**>(exe::VtLoadScreen.get()), 0x5C / 4, reinterpret_cast<void*>(FrontHook)));
}

void AllLoaded()
{
    hk::Owner own(router::CoreOwner());
    waypointhook::Install();
    dealerhook::Install();
    itemcardhook::Install();
}

void Install()
{
    LanListIpv4();
    LostShip();
    // MissionMessageBuild: mov eax,fs:[0] (6 bytes). A symbol that does not verify leaves the game's box as it is.
    g_origBuild = static_cast<MissionMessageBuildFn>(
        hk::Detour(exe::MissionMessageBuild, reinterpret_cast<void*>(MissionMessageBuildHook), 6, "the mission message box's stale buttons"));
    // The game's message pump (0x5B0B60) peeks the queue (PeekMessage, PM_NOREMOVE) and then takes the message with the
    // blocking GetMessage (0x5B0BA2); a peeked message that GetMessage cannot retrieve (one Windows generates on demand
    // and then drops, or one consumed in between) leaves the main thread waiting there until any message comes - no frame
    // meanwhile (gate mpb6, 28 Oct 2026, instance 1 in M07: frozen with the main thread at Freelancer.exe+0x1B0BA4 in
    // win32u, the window not hung; the 4 m 40 s M05 freeze of 21 Oct and the 152 s M02 stall of gate mpb2 resumed by
    // themselves). `pump_no_block` (default 1): GetMessage never waits - nothing retrievable within 2 ms = a WM_NULL
    // (dispatched to no window), the pump returns and the frame runs; the count is logged.
    // At 0 the hook only sees the game's end (LastSave).
    g_noBlock = GetPrivateProfileIntA("Controller", "pump_no_block", 1, (DllDir() + "FLController.ini").c_str()) != 0;
    g_origGetMessage = reinterpret_cast<GetMessageFn>(
        hk::PatchImport(GetModuleHandleA(nullptr), "user32.dll", "GetMessageA", GetMessageHook));
    Log("message pump: GetMessageA import %s", !g_origGetMessage ? "NOT FOUND" : g_noBlock ? "hooked (never blocks)" : "hooked (blocks as the game's: pump_no_block = 0)");
}
} // namespace fixes
