// The two lists' item cards (itemcardhook.h).
#include "all.h"

#include "clock.h"
#include "game/itemcard_rules.h"

namespace itemcardhook
{
static u32 g_refresh = 0, g_end = 0;

// The player's list (ItemListRefresh) runs itself again when its row count changed, and that run shows the card. The game then goes on
// with the row it had found before and shows that one over it: go to the function's end instead, as every other way through it does.
static __declspec(naked) void Again()
{
    __asm {
        add esp, 4 // (the taken call's return address: the run finds its arguments as the game pushed them)
        call dword ptr [g_refresh]
        jmp dword ptr [g_end]
    }
}

typedef u32(__cdecl* Arch2GoodFn)(u32);
static Arch2GoodFn g_arch2good = nullptr; // Common.dll's
static itemcard::Slid g_slid;

static bool SoldOut(u32 good)
{
    const u32 base = Mem<u32>(exe::DockedBaseId);
    const u32 market = base ? hk::Call<u32(__thiscall*)(u32, u32)>(exe::MarketOf, static_cast<u32>(exe::RoomInfoOwner.get()), base) : 0;
    const u32 mgi = market ? hk::Call<u32(__thiscall*)(u32, u32)>(exe::MarketGood, market, good) : 0;
    return mgi && Mem<int>(mgi + 0x1C) <= 0;
}

static bool Hidden(u32 window, u32 arch)
{
    __try
    {
        const u32 partner = Mem<u32>(window + 0x974); // NN_Inventory
        if (!partner || !exe::VtInventory.is(Mem<u32>(partner)))
            return false;
        itemcard::Row r;
        r.bought = Mem<u32>(partner + 0x3BC);
        // (set by the purchase 0x47EAB0, cleared as the player's equipment comes changed: 0x47D2F0, 0x47FEF0)
        r.waits = Mem<u8>(partner + 0x3B9) || Mem<u8>(partner + 0x3C0) || Mem<u8>(partner + 0x3C1);
        if (r.waits && r.bought)
            r.good = g_arch2good(arch), r.index = Mem<int>(window + 0x3A4), r.soldOut = SoldOut(r.bought);
        return g_slid.Hides(r, flclock::WallMs64());
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
    {
        return false;
    }
}

static void __fastcall MarketCard(u32 window, void*, u32 arch, u32 ids)
{
    if (!Hidden(window, arch))
        hk::Call<void(__thiscall*)(u32, u32, u32)>(exe::ItemCard, window, arch, ids);
}

void Install()
{
    const char* const own = "the player's item card after the list changed";
    const char* const theirs = "the dealer's item card after a good sold out";
    g_refresh = static_cast<u32>(exe::ItemListRefresh.get()), g_end = static_cast<u32>(exe::ItemListEnd.get());
    if (!hk::Untouched(exe::ItemListRefresh) || !hk::Untouched(exe::ItemListEnd))
        Log("Item card: the player's list is another mod's (HD Edition's own cure?) or not known - %s: left alone", own);
    else
        hk::TakeCall(exe::ItemListAgainCall, exe::ItemListRefresh, reinterpret_cast<void*>(Again), own);

    g_arch2good = reinterpret_cast<Arch2GoodFn>(GetProcAddress(GetModuleHandleA("common.dll"), "?Arch2Good@@YAII@Z"));
    if (!hk::Untouched(exe::MarketListRefresh))
        Log("Item card: the dealer's list is another mod's (HD Edition's own cure?) or not known - %s: left alone", theirs);
    else if (!g_arch2good || !exe::DockedBaseId.ok() || !exe::MarketOf.ok() || !exe::MarketGood.ok() || !exe::RoomInfoOwner.ok() || !exe::VtInventory.ok())
        Log("Item card: the market cannot be read - %s: off", theirs);
    else
        hk::TakeCall(exe::MarketCardCall, exe::ItemCard, reinterpret_cast<void*>(MarketCard), theirs);
}
} // namespace itemcardhook
