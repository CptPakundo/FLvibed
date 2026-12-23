// FLvibed - the game's own difficulty option and its request to the single-player server (difficulty.h).
#include "game/difficulty.h"

#include "flexe.h"
#include "game/iserver.h"
#include "game/space.h"
#include "game/world_objects.h"
#include "hook.h"
#include "log.h"

namespace difficulty
{
using space::AccessViolation;

static const char kOption[] = "DIFFICULTY_SCALE";
constexpr int kSlot = 6; // its applied value among the options' shared floats (0x5B6260 writes it)

// Why nothing may be set or sent in this session; null = the game says single player.
static const char* NotSingle()
{
    const space::Session s = space::SessionKind();
    return s == space::Session::SinglePlayer  ? nullptr
           : s == space::Session::Multiplayer ? "multiplayer: the server has its own"
                                              : "the game does not say whether this is single player";
}

float Chosen() { return exe::PerfOptionSlot.ok() ? hk::Call<float(__cdecl*)(int)>(exe::PerfOptionSlot, kSlot) : -1.0f; }

// One value set as the Options screen sets it (0x4B1686-0x4B16B6): pending := v, vt[0](v); where the applied value differs,
// applied := v, vt[1](v). Then the options' file, as that screen writes it when it closes.
static bool SetOption(float v)
{
    __try
    {
        const u32 o = hk::Call<u32(__cdecl*)(const char*)>(exe::UiOptionFind, kOption);
        if (!o)
            return false;
        typedef void(__thiscall * Fn)(u32, float);
        void** vt = Mem<void**>(o);
        Mem<float>(o + 0x10) = v;
        reinterpret_cast<Fn>(vt[0])(o, v);
        if (Mem<float>(o + 0x14) != v)
        {
            Mem<float>(o + 0x14) = v;
            reinterpret_cast<Fn>(vt[1])(o, v);
        }
        hk::Call<void(__cdecl*)(const char*)>(exe::PerfOptionsWrite, "PerfOptions.ini");
        return true;
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        return false;
    }
}

bool Choose(int level, const char** why)
{
    const float scale = ScaleOf(level);
    *why = scale < 0 ? "no such level" : NotSingle();
    if (!*why && (!exe::UiOptionFind.ok() || !exe::PerfOptionSlot.ok() || !exe::PerfOptionsWrite.ok()))
        *why = "unresolved symbols";
    if (*why)
        return false;
    if (!SetOption(scale) || Chosen() != scale)
    {
        *why = "the game's option did not take it";
        return false;
    }
    const char* unsent = nullptr; // (no server yet: the login sends the option)
    Send(scale, &unsent);
    Log("difficulty: %.2f chosen%s%s", scale, unsent ? ", not sent now: " : ", sent", unsent ? unsent : "");
    return true;
}

// The login's own request (CLoginMgr::Login 0x5AA5FD-0x5AA63B; Freelancer-Decomp login_mgr.cpp:844-846), which the Options
// screen makes too when the value changes (0x4B16B9-0x4B16D0): IServer::ReqDifficultyScale(scale, own client). It goes through
// rpclocal.dll's proxy as a packet: the server holds it a frame or so later (Held).
float Send(float scale, const char** why)
{
    *why = NotSingle();
    if (!*why && (!exe::ServerIface.ok() || !exe::OwnClientId.ok()))
        *why = "unresolved symbols";
    if (*why)
        return -1.0f;
    *why = "no single-player server or client yet: the login sends it";
    __try
    {
        void* server = Mem<void*>(exe::ServerIface.get());
        const u32 client = Mem<u32>(exe::OwnClientId.get());
        if (!server || !client)
            return -1.0f;
        typedef void(__thiscall * Fn)(void*, float, u32);
        reinterpret_cast<Fn>((*reinterpret_cast<void***>(server))[iserver::kReqDifficultyScale / 4])(server, scale, client);
        *why = nullptr;
        return scale;
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        *why = "a fault calling the server";
        return -1.0f;
    }
}

// Server.dll's player record (PlayerData, 0x418 bytes, client id at +0x348, difficulty_scale at +0x3C4: Freelancer-Decomp
// common_server_playerdb.h:287, IServerImpl.cpp:2621), found as space_debug.cpp EquipmentList finds it
// (pub::Player::EnumerateCargo's own reads, checked first).
float Held()
{
    HMODULE srv = GetModuleHandleA("server.dll");
    const u8* f = srv ? reinterpret_cast<const u8*>(
                            GetProcAddress(srv, "?EnumerateCargo@Player@pub@@YAHABIAAUCargoEnumerator@2@@Z"))
                      : nullptr;
    if (!f || NotSingle() || !exe::OwnClientId.ok())
        return -1.0f;
    __try
    {
        if (memcmp(f + 0x11, "\x8B\x35", 2) || memcmp(f + 0x1E, "\x8B\x35", 2) || memcmp(f + 0x24, "\x69\xD2\x18\x04\x00\x00", 6) ||
            memcmp(f + 0x2A, "\x8B\xBC\x32\x48\x03\x00\x00", 7))
            return -1.0f;
        const u32 client = Mem<u32>(exe::OwnClientId.get());
        const u32 count = Mem<u32>(Mem<u32>(reinterpret_cast<u32>(f + 0x13)));
        const u32 arr = Mem<u32>(Mem<u32>(reinterpret_cast<u32>(f + 0x20)));
        const u32 rec = arr + (client - 1) * 0x418;
        if (!client || client - 1 >= count || !arr || Mem<u32>(rec + 0x348) != client)
            return -1.0f;
        return Mem<float>(rec + 0x3C4);
    }
    __except (AccessViolation(GetExceptionCode()))
    {
        return -1.0f;
    }
}
} // namespace difficulty
