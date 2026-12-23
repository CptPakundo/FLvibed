// FLvibed - input (the module split plan: core): injection (the game's held commands, the mouse-flight steering; the virtual mouse is
// its other half, dimouse.cpp), installed when a module that injects is on; and the raw keys and the UI hit test, always.
#include "all.h"
#include "clock.h"
#include "fldll.h"
#include "game/input_rules.h"
#include "game/pause_sound.h"

#include <cmath>

#include "input.h"
#include "rollhalves.h"

namespace input
{
static bool g_held[fl::CMD_COUNT];

void SetHeld(int cmd, bool held)
{
    if (cmd > 0 && cmd < fl::CMD_COUNT)
        g_held[cmd] = held;
}
void ClearAllHeld() { memset(g_held, 0, sizeof(g_held)); }

typedef bool(__cdecl* IsCmdHeldFn)(int cmd);
static IsCmdHeldFn g_origIsCmdHeld = nullptr;

// Asked for each frame, so it ends by itself with the window or a reloaded logic.
static DWORD g_flightLock = 0;
void SetFlightLock() { g_flightLock = flclock::WallMs(); }
bool FlightLocked() { return g_flightLock && flclock::WallMs() - g_flightLock < 250; }

// The NeuroNet pause (docs\NEURONET_PLAN.md): the game's pause count makes its window manager refuse every command, which closes the window, so the count stays and GamePaused
// answers yes only to what stops the world: the space update (gates 0x19 and 0x163 in), FrameUpdate (0xA and 0xB9 in: the clock, the in-process server) and the comm's
// update (who speaks and who waits to: a mission's dialogue ran on under the map, the maintainer, 21 Dec 2026).
typedef bool(__cdecl* GamePausedFn)();
static GamePausedFn g_origGamePaused = nullptr;
static DWORD g_worldPause = 0;
void SetWorldPause() { g_worldPause = flclock::WallMs(); }
// A command under the pause (a route asked for: the pad's destination list, the map's own Best Path button, the autopilot; a press or click on a page: a jettison, a
// mount) is answered by the in-process server, and the pause stopped it: the request was lost, no route came even after the map closed (Shockwave, 7 Nov 2026). The world
// stays paused (the maintainer: an exception "for strictly commands the pause might otherwise break"): for a few frames after a command FrameUpdate runs with no time in it
// (router.cpp: dt 0), so its gate at 0xB9 may open - the state's update hands the server dt 0, it takes the request and moves nothing - while the clock's gate (0xA) and
// the space update stay shut.
static int g_commandFrames = 0;
static bool g_commandNow = false; // this frame's FrameUpdate is a command's
void WorldCommand() { g_commandFrames = 5; }
bool TakeCommandFrame()
{
    g_commandNow = g_commandFrames > 0 && g_worldPause && flclock::WallMs() - g_worldPause < 250;
    if (g_commandFrames > 0)
        --g_commandFrames;
    return g_commandNow;
}
// The objective banner between two NeuroNet tabs (issue 43): an NN window aborts the banner without popping its objective, and the pump makes it again in any
// frame with no NN window open - the gap of a tab step - with its ui_new_story_star sound (exe::ObjectiveBannerPump, decompiled). Quiet while an NN window
// stands (the manager's +0x3A8, the pump's own test 0x45A470) or its transition runs (+0x330 / +0x350, as room::NNWindowBusy), and 0.4 s after: a tab
// step's gap falls inside, the queued objective shows once the player is back on the HUD. The same under a page of HUD 2's, which stands in such a
// window's place with none open (uihooks::BannerWaits).
typedef void(__cdecl* PumpFn)();
static PumpFn g_origPump = nullptr;
static ULONGLONG g_bannerQuietUntil = 0;
static bool NeuroNetActive()
{
    if (!exe::NNManager.ok() || !exe::TransitionRunning.ok())
        return false;
    __try
    {
        const u32 mgr = Mem<u32>(exe::NNManager);
        return mgr && (Mem<u32>(mgr + 0x3A8) || Mem<u8>(mgr + 0x330 + 0x18) || Mem<u8>(mgr + 0x350 + 0x18));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
static void __cdecl BannerPumpHook()
{
    const ULONGLONG now = flclock::WallMs64();
    if (NeuroNetActive() || uihooks::BannerWaits())
        g_bannerQuietUntil = now + 400;
    if (now < g_bannerQuietUntil)
        return;
    g_origPump();
}

typedef void(__cdecl* PlotFn)(const float*, const float*, u32, u32);
static PlotFn g_origPlot = nullptr;
static void __cdecl PlotHook(const float* from, const float* to, u32 object, u32 system)
{
    WorldCommand();
    g_origPlot(from, to, object, system);
}
static bool __cdecl GamePausedHook()
{
    const bool paused = g_origGamePaused();
    if (paused || !g_worldPause || flclock::WallMs() - g_worldPause >= gameclock::kWorldPauseHoldMs) // (the logic's world clock reads the same hold)
        return paused;
    const uintptr_t from = reinterpret_cast<uintptr_t>(_ReturnAddress());
    if (g_commandNow && from - exe::FrameUpdate.get() >= 0x40 && from - exe::FrameUpdate.get() < 0xC0) // (the state's gate, on a frame with no time)
        return false;
    return from - exe::WorldUpdate.get() < 0x200 || from - exe::FrameUpdate.get() < 0xC0 || (fl::VoicesCanStand() && from - exe::CommUpdate.get() < 0x100);
}

// The sounds stand with the world (game\pause_sound.h): the voice that speaks stops mid-word and goes on from there, and with the comm's own update held
// (GamePausedHook) no line that waits begins and the mission hears of none that ended. The interface's own sounds go on: the window that opened still slides.
static pausesound::Hold g_sounds;
static bool UiSound(u32 archetype)
{
    for (u32 at = static_cast<u32>(exe::UiSounds.get()); at < exe::UiSoundsEnd.get(); at += 4)
        if (Mem<u32>(at) == archetype)
            return true;
    return false;
}
static int PauseSounds()
{
    int n = 0;
    __try
    {
        const u32 head = Mem<u32>(exe::PlayingSounds);
        for (u32 node = head ? Mem<u32>(head) : 0, next = 0; node && node != head; node = next)
        {
            next = Mem<u32>(node);
            const u32 source = Mem<u32>(node + 8);
            if (UiSound(Mem<u32>(source + 0x18)))
                continue;
            reinterpret_cast<void(__thiscall*)(u32)>(Mem<u32>(Mem<u32>(source) + 0x68))(source);
            ++n;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return -1;
    }
    return n;
}
void SoundFrame()
{
    if (!g_origGamePaused || !fl::VoicesCanStand())
        return;
    const bool hold = g_worldPause && flclock::WallMs() - g_worldPause < gameclock::kWorldPauseHoldMs;
    const pausesound::Act act = pausesound::Step(g_sounds, hold, g_origGamePaused());
    if (act == pausesound::kPause)
    {
        static bool faultSaid = false;
        if (const int n = PauseSounds(); n >= 0)
            Log("NeuroNet pause: the world, the comm and %d sounds stand", n);
        else if (!faultSaid)
            faultSaid = true, Log("NeuroNet pause: FAULT while the sounds were being stopped (swallowed, said once): the world and the comm stand, some sounds may play on");
    }
    else if (act == pausesound::kResume)
    {
        hk::Call<void(__cdecl*)()>(exe::ResumeSounds);
        Log("NeuroNet pause: over, the sounds go on");
    }
}

static bool __cdecl IsCmdHeldHook(int cmd)
{
    if (cmd > 0 && cmd < fl::CMD_COUNT && g_held[cmd])
        return true;
    if (fl::FlightCommand(cmd) && FlightLocked()) // (the game polls the bound keys and mouse buttons here: the left button that clicks the map also fired the guns, the maintainer, 7 Nov 2026)
        return false;
    return g_origIsCmdHeld(cmd);
}

typedef void(__cdecl* SteerFn)();
static SteerFn g_origSteer = nullptr;
static bool g_hudSuppress = false; // the HUD's roots are out of the hit test (SetHudHitSuppression)
static bool g_steerUnderWindow = false; // SetSteerLift: the autopilot flies and a window or a menu has the cursor
static bool g_steerAutopilot = false;   // SetSteerLift: the autopilot flies, so the rear view is the player's view and not a lock, and the cursor steers nothing
static bool g_steerActive = false;
static float g_steerX = 0, g_steerY = 0;
static int g_steerStopCalls = 0; // SteerStop: zero calls still to send

void SetSteer(bool active, float x, float y)
{
    g_steerActive = active;
    g_steerX = Clampf(x, -1, 1);
    g_steerY = Clampf(y, -1, 1);
    g_steerStopCalls = 0;
}

void SetSteerLift(bool underWindow, bool autopilot)
{
    g_steerUnderWindow = underWindow;
    g_steerAutopilot = autopilot;
}

void SteerStop()
{
    if (!g_steerActive)
        return;
    g_steerX = g_steerY = 0;
    g_steerStopCalls = 3;
}

// ------------------------------------------------------------------ v60: the player's roll, into the game's own
// (roll_facts.md 5-6, .flvibed\lane_scratch\steampad; read in the disassembly and the decomp, flown on the HD Edition 21 Dec
// 2026: tests\game\gyro_roll.ps1).
// The game rolls by its key roll: KeyRollPos / KeyRollNeg (USER_Z_ROTATE / UNROTATE's floats) are summed by the HUD camera and
// sent as z to update_current_behavior_direction, and MouseSteer hands that call the z of MouseSteerRoll's imm32 (0.0f; the
// HD Edition's jflp.dll writes the key roll there). That call counts any non-zero x, y or z as the player steering (Common
// 0x62D3690 -> [this+0x150]), so a roll is steering by the game's own rule, and a zero vector afterwards levels the ship
// again as it does after any steering (no timer here). With the level lock on (get_camera_level_status) the game's bank
// replaces z with its own roll toward the up reference, which the call copies from submit_camera_up's value while steering and
// uses at once; so the ship's up turned about its nose by the roll asked is submitted right before the call (the camera
// submits its own earlier in the frame). The player's own roll keys (a mod's, theirs) get the same, whoever steers: rolling
// is steering (OW 2575); where the game's keys or mouse steer, its last call is made once more with that up (RollAgain).
// Where the game takes no steering (the autopilot flying, turret and rear view, a lane) nothing is written.
static float g_roll = 0;          // SetRoll: -1..1, + = USER_Z_ROTATE's way
static int g_rollFresh = 0;       // MouseSteer calls the last SetRoll still counts for (a logic that stops sending lets go by itself)
static DWORD g_rollAt = 0;        // ... and when it came: one from before a dock or a respawn, where no MouseSteer runs, counts for none
constexpr DWORD kRollHoldMs = 250;
static bool g_rollKeys = false;   // our roll stands in the key floats (written back to 0 once when it ends)
constexpr float kRollLeadRad = 0.6f; // the up's lead at full roll (PROPOSAL, unmeasured: the bank turns at the ship's own rate toward it)

static void RollKeys(float roll);

void SetRoll(float roll)
{
    g_roll = roll != roll ? 0.0f : Clampf(roll, -1, 1);
    g_rollFresh = 2, g_rollAt = flclock::WallMs();
    if (g_roll == 0)
        RollKeys(0); // (a let-go clears our key halves at once: the logic's unload too)
}

// Once per MouseSteer call: the roll asked now, 0 when the logic has not said it for two calls
static float RollNow()
{
    if (g_rollFresh <= 0 || flclock::WallMs() - g_rollAt > kRollHoldMs)
        return 0.0f;
    --g_rollFresh;
    return g_roll;
}

// The game's key roll halves (the HUD camera sends them at its next update): our part is ADDED to the player's, and when ours
// ends the player's part alone stands (rollhalves.h: the game writes a half on a key's press and release, so what we wrote is
// remembered). Review of 21 Dec 2026: writing the halves over a held key and zeroing them on the way back made the player
// press the key again.
static rollhalves::Half g_halfPos, g_halfNeg;
static void RollKeys(float roll)
{
    if (!exe::KeyRollPos.ok() || !exe::KeyRollNeg.ok())
        return;
    if (roll == 0 && !g_rollKeys)
        return;
    Mem<float>(exe::KeyRollPos) = g_halfPos.Put(Mem<float>(exe::KeyRollPos), roll > 0 ? roll : 0.0f, true);
    Mem<float>(exe::KeyRollNeg) = g_halfNeg.Put(Mem<float>(exe::KeyRollNeg), roll < 0 ? roll : 0.0f, false);
    g_rollKeys = roll != 0;
}

// The player's own roll keys now, + = USER_Z_ROTATE's way: the halves' player parts (ours not in them)
static float PlayerRollKeys()
{
    if (!exe::KeyRollPos.ok() || !exe::KeyRollNeg.ok())
        return 0.0f;
    const float pos = g_halfPos.Player(Mem<float>(exe::KeyRollPos)), neg = g_halfNeg.Player(Mem<float>(exe::KeyRollNeg));
    return Clampf((pos > 0.0f ? pos : 0.0f) + (neg < 0.0f ? neg : 0.0f), -1, 1);
}

typedef void(__thiscall* VectorFn)(void* manager, const float* v);
typedef bool(__thiscall* LevelStatusFn)(void* manager);
typedef void*(__thiscall* BehaviourFn)(void* eqobj);
constexpr u32 kLastDirection = 0x124; // IBehaviorManager: the x, y, z update_current_behavior_direction was last given (Common 0x62D3AC2)
// The up reference the level lock should bank toward for the behaviour's roll z, submitted; `again`: then the game's last direction
// given once more with that z, if it steers now (get_user_turning_input_state). False: off the lock or unread, nothing done
static bool SubmitRollUp(float z, bool again)
{
    static VectorFn submit = nullptr, direction = nullptr;
    static LevelStatusFn level = nullptr, turning = nullptr;
    static BehaviourFn behaviour = nullptr;
    static bool looked = false;
    if (!looked)
    {
        looked = true;
        if (const HMODULE common = GetModuleHandleA(dll::kCommon))
        {
            submit = reinterpret_cast<VectorFn>(GetProcAddress(common, "?submit_camera_up@IBehaviorManager@@QAEXABVVector@@@Z"));
            direction = reinterpret_cast<VectorFn>(GetProcAddress(common, "?update_current_behavior_direction@IBehaviorManager@@QAEXABVVector@@@Z"));
            level = reinterpret_cast<LevelStatusFn>(GetProcAddress(common, "?get_camera_level_status@IBehaviorManager@@QAE_NXZ"));
            turning = reinterpret_cast<LevelStatusFn>(GetProcAddress(common, "?get_user_turning_input_state@IBehaviorManager@@QAE_NXZ"));
            behaviour = reinterpret_cast<BehaviourFn>(GetProcAddress(common, "?get_behavior_interface@CEqObj@@QAEPAVIBehaviorManager@@XZ"));
        }
    }
    if (!submit || !direction || !level || !turning || !behaviour || !exe::GetPlayerIObj.ok())
        return false;
    __try
    {
        void* iobj = hk::Call<void*(__cdecl*)()>(exe::GetPlayerIObj);
        const auto cobject = iobj ? dll::ObjCobject.get<dll::ObjCobjectFn>(iobj) : nullptr;
        const auto orient = iobj ? dll::ObjGetOrientation.get<dll::ObjRefFn>(iobj) : nullptr;
        void* ship = cobject ? cobject(iobj) : nullptr;
        void* manager = ship ? behaviour(ship) : nullptr;
        const float* m = orient ? orient(iobj) : nullptr; // row-major 3x3: columns right, up, back
        if (!manager || !m || !level(manager) || (again && !turning(manager)))
            return false;
        // the ship's up turned about its back axis (+z, the way a + z torque turns it - I: the z of the behaviour's axis is the
        // roll throttle, decomp FaceBehavior.cpp:479-496) by the lead: cos a up - sin a right. `z` is the behaviour's z, not SetRoll's
        const float a = z * kRollLeadRad, c = cosf(a), s = sinf(a);
        const float up[3] = {c * m[1] - s * m[0], c * m[4] - s * m[3], c * m[7] - s * m[6]};
        submit(manager, up);
        if (again)
        {
            const float* last = reinterpret_cast<const float*>(reinterpret_cast<uintptr_t>(manager) + kLastDirection);
            const float v[3] = {last[0], last[1], z};
            if (fabsf(v[0]) <= 1 && fabsf(v[1]) <= 1) // (the game clamps both: anything else is no direction)
                direction(manager, v);
        }
        return true;
    }
    __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) // (a bad pointer only; anything else reaches the crash log)
    {
        return false;
    }
}

// Freelancer steers towards the cursor (relative to the screen center) while mouse flight is
// on. For the pad we feed the stick direction to that same code for the duration of the call,
// so every game rule (trade lanes, autopilot, cutscenes, open windows) still applies, and the
// real cursor stays free for aiming.
static void __cdecl SteerHook()
{
    const float roll = RollNow();
    if (!g_steerActive)
    {
        RollKeys(0); // (FLvibed not steering: no roll of ours; the player's own roll keys stay theirs)
        if (!FlightLocked() && !g_steerAutopilot)
        {
            const float keys = PlayerRollKeys();
            g_origSteer();
            if (keys != 0)
                SubmitRollUp(-keys, true);
            return;
        }
        // under a full-screen window the mouse is the window's, and while the autopilot flies by the game's own maneuver the cursor is the player's to look and
        // aim with: it reads as the screen's centre for this call, so mouse flight steers nowhere (the maintainer, 7 Nov 2026) and the game's own rules still
        // run; skipping the call would keep the last direction
        const int x = Mem<int>(exe::MouseX), y = Mem<int>(exe::MouseY);
        Mem<int>(exe::MouseX) = static_cast<int>(fl::ScreenWidth() * 0.5f), Mem<int>(exe::MouseY) = static_cast<int>(fl::ScreenHeight() * 0.5f);
        g_origSteer();
        Mem<int>(exe::MouseX) = x, Mem<int>(exe::MouseY) = y;
        return;
    }
    const int savedX = Mem<int>(exe::MouseX), savedY = Mem<int>(exe::MouseY);
    const u8 savedToggle = Mem<u8>(exe::MouseFlightToggle);
    // Engage timer / engaged flag: the steering only applies once the timer passes 0.25 s, and
    // other code (HUD "MOUSE FLIGHT" label, cursor) treats a timer >= 0.25 as "mouse flight
    // on". Pretend it is engaged for this call only, then restore the player's real state.
    const float savedTimer = Mem<float>(exe::MouseFlightTimer);
    const u8 savedEngaged = Mem<u8>(exe::MouseFlightEngaged);
    const float halfW = fl::ScreenWidth() * 0.5f, halfH = fl::ScreenHeight() * 0.5f;
    Mem<int>(exe::MouseX) = static_cast<int>(lroundf(halfW + g_steerX * halfW));
    Mem<int>(exe::MouseY) = static_cast<int>(lroundf(halfH - g_steerY * halfH));
    Mem<u8>(exe::MouseFlightToggle) = 1;
    Mem<float>(exe::MouseFlightTimer) = 1.0f;
    // A hovered control refuses steering that is not engaged yet (0x4C7D62): the autopilot flying under a NeuroNet window, where the
    // cursor rests on the window, would never turn. Only then: a locked ship (a lane, a cutscene) with the flag set would be disengaged
    // again by the game on every frame, and plain flight stays as it was. The suppression alone does not say it: a menu that is no NeuroNet
    // window, the pause menu in multiplayer, keeps it on.
    if ((!g_hudSuppress || g_steerUnderWindow) && exe::HoveredControl.ok() && Mem<uintptr_t>(exe::HoveredControl))
        Mem<u8>(exe::MouseFlightEngaged) = 1;
    // Turret view locks the steering (exe::PlayerFlightState +0x5B9: the steering call skips the behaviour update): the
    // player's view, not the ship's. While FLvibed steers (the autopilot flying, the maintainer 28 Oct 2026: it keeps full
    // control in turret view) the lock is lifted for this call only - the camera stays the turret's.
    // The rear view (+0x5BA) stops the same update: the autopilot flies on through it, the player's own flight keeps the game's rule.
    u8* turretLock = nullptr;
    u8* rearLock = nullptr;
    u8 savedLock = 0, savedRear = 0;
    if (exe::PlayerFlightState.ok())
        if (const uintptr_t st = Mem<uintptr_t>(exe::PlayerFlightState))
        {
            turretLock = reinterpret_cast<u8*>(st + 0x5B9);
            savedLock = *turretLock;
            *turretLock = 0;
            if (g_steerAutopilot)
            {
                rearLock = reinterpret_cast<u8*>(st + 0x5BA);
                savedRear = *rearLock;
                *rearLock = 0;
            }
        }
    // the roll (SetRoll above): the player's own steering only, never the autopilot's or a turret view's lifted lock
    const bool rearView = turretLock && turretLock[1] != 0; // (+0x5BA: lifted above only for the autopilot, which never rolls here)
    const bool rolling = roll != 0 && !g_steerAutopilot && !savedLock && !rearView && exe::MouseSteerRoll.ok();
    RollKeys(rolling ? roll : 0.0f);
    u32 savedRollImm = 0;
    // (the player's roll keys count where no roll of ours stands: the pad's sticks, a mod's keys)
    const bool mayRoll = !g_steerAutopilot && !savedLock && !rearView;
    const float asked = rolling ? Clampf(roll + PlayerRollKeys(), -1, 1) : mayRoll ? PlayerRollKeys() : 0.0f; // (a held roll key and the gyro add)
    const bool write = asked != 0 && exe::MouseSteerRoll.ok();
    if (write)
    {
        const uintptr_t imm = exe::MouseSteerRoll.get() + 4;
        savedRollImm = Mem<u32>(imm);
        // the behaviour's z on the key path's sign: HudCameraUpdate negates all three before 0x4C78D0 (FCHS at 0x51D776,
        // 0x51D780, 0x51D78A; read in Ghidra 21 Dec 2026), which passes them on unchanged; so USER_Z_ROTATE's +1 is z = -1 there
        const float z = -asked;
        hk::Write(imm, &z, 4);
        SubmitRollUp(z, false);
    }
    g_origSteer();
    if (write)
        hk::Write(exe::MouseSteerRoll.get() + 4, &savedRollImm, 4);
    if (turretLock)
        *turretLock = savedLock;
    if (rearLock)
        *rearLock = savedRear;
    Mem<int>(exe::MouseX) = savedX;
    Mem<int>(exe::MouseY) = savedY;
    Mem<u8>(exe::MouseFlightToggle) = savedToggle;
    Mem<float>(exe::MouseFlightTimer) = savedTimer;
    Mem<u8>(exe::MouseFlightEngaged) = savedEngaged;
    if (g_steerStopCalls > 0 && --g_steerStopCalls == 0)
        g_steerActive = false;
}

// ------------------------------------------------------------------ v18: raw keys (exe::WinKey) -> the logic
// The game's keyboard message handler sees every WM_KEYDOWN / UP / SYSKEYDOWN / UP before the game acts. A key is the
// player's unless it carries FLvibed's own mark (input_rules.h kOwnKeyMark), whichever mod handed it on: FLvibed's own injected
// keys (fl::SendKey calls the same entry from the logic DLL) and commands (IsCmdHeld, HandleKey) never count, so
// LastRealKeyTick is the input-device service's keyboard half and OnRawKey sees no key FLvibed sent. `textField` = the
// keyboard focus (exe::KeyFocus, the handler object a window or a text edit registers) belongs to a live control (a text
// edit's handler sits at its +0x498 - the chat's CTID, a save description), so letters are typing, not commands.
typedef bool(__cdecl* WinKeyFn)(UINT msg, WPARAM wParam, LPARAM lParam);
static WinKeyFn g_origWinKey = nullptr;
static u32 g_lastRealKeyTick = 0;
static u32 g_rawKeysSeen = 0, g_rawKeysSwallowed = 0, g_injectedKeysSeen = 0;
constexpr u32 kTextEditHandler = 0x498; // the text edit's key handler object inside the control (0x57C750)

static bool ControlInList(u32 ctl)
{
    if (!ctl || !exe::UiControls.ok())
        return false;
    __try
    {
        const u32 head = Mem<u32>(exe::UiControls);
        u32 node = head ? Mem<u32>(head + 4) : 0;
        for (int guard = 0; node && node != head && guard < 8000; ++guard, node = Mem<u32>(node + 4))
            if (Mem<u32>(node + 8) == ctl)
                return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return false;
}

static bool TextFieldFocused()
{
    if (!exe::KeyFocus.ok())
        return false;
    const u32 focus = Mem<u32>(exe::KeyFocus);
    if (!focus || focus < kTextEditHandler)
        return false;
    // a window's handler sits at window + 0x32C, a text edit's at edit + 0x498: the latter's owner is a live control
    const u32 edit = focus - kTextEditHandler;
    if (!ControlInList(edit))
        return false;
    static u32 loggedVt = 0;
    if (!loggedVt)
    {
        __try
        {
            loggedVt = Mem<u32>(edit);
            Log("raw keys: a text edit %08X (vtable %08X) has the keyboard focus", edit, loggedVt);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
        }
    }
    return true;
}


static bool __cdecl WinKeyHook(UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg >= WM_KEYDOWN && msg <= WM_SYSKEYUP)
    {
        const bool down = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;
        const bool up = msg == WM_KEYUP || msg == WM_SYSKEYUP;
        hk::NoteCaller(_ReturnAddress()); // (FLUF wrapped this after FLvibed: the hook moves to its handler next frame)
        if (!inputrules::IsOwnKey(static_cast<long>(lParam)))
        {
            ++g_rawKeysSeen;
            if (down)
                g_lastRealKeyTick = flclock::WallMs();
            if ((down || up) && router::RawKeysWanted() && router::RawKey(static_cast<int>(wParam), down, TextFieldFocused()))
            {
                ++g_rawKeysSwallowed;
                return true; // the logic took it: the game never sees this key
            }
        }
        else
            ++g_injectedKeysSeen;
    }
    return g_origWinKey(msg, wParam, static_cast<LPARAM>(inputrules::WithoutKeyMark(static_cast<long>(lParam))));
}

u32 LastRealKeyTick() { return g_lastRealKeyTick; }

std::string RawKeyStatus()
{
    char keys[160];
    sprintf_s(keys, "raw keys: real=%u swallowed=%u injected=%u lastRealTick=%u textField=%d\n", g_rawKeysSeen,
              g_rawKeysSwallowed, g_injectedKeysSeen, g_lastRealKeyTick, TextFieldFocused());
    return keys;
}

// ------------------------------------------------------------------ HUD hit-test suppression
typedef uintptr_t(__cdecl* HitTestFn)(const float* ray);
static HitTestFn g_origHitTest = nullptr;
static uintptr_t g_hudRoots[64];
static int g_hudRootCount = 0;

void SetHudHitSuppression(bool on, const uintptr_t* roots, int count)
{
    g_hudRootCount = 0;
    for (int i = 0; roots && i < count && i < 64; ++i)
        g_hudRoots[g_hudRootCount++] = roots[i];
    g_hudSuppress = on && g_hudRootCount > 0;
}

static bool UnderHudRoot(uintptr_t ctl)
{
    __try
    {
        // FlControl +4 = parent; walk up to the top-level window.
        for (int guard = 0; ctl && guard < 64; ++guard)
        {
            for (int i = 0; i < g_hudRootCount; ++i)
                if (g_hudRoots[i] == ctl)
                    return true;
            ctl = *reinterpret_cast<uintptr_t*>(ctl + 4);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return false;
}

static uintptr_t __cdecl HitTestHook(const float* ray)
{
    const uintptr_t ctl = g_origHitTest(ray);
    if (ctl && g_hudSuppress && UnderHudRoot(ctl))
        return 0;
    return ctl;
}

void InstallKeys()
{
    // WinKey: sub esp,14h; mov edx,[esp+18h] (7 bytes): the player's raw keys (LastRealKeyTick, OnRawKey)
    g_origWinKey = static_cast<WinKeyFn>(hk::Detour(exe::WinKey, WinKeyHook, 7, "raw keys (the autopilot key, the page)"));
    // HitTest: sub esp,8; mov eax,ds:[0067DBE8] (8 bytes, no relative addressing)
    g_origHitTest = static_cast<HitTestFn>(hk::Detour(exe::HitTest, HitTestHook, 8, "HUD hit suppression"));
}

void Install()
{
    // IsCmdHeld: mov ecx, ds:[0067C258] (6 bytes)
    g_origIsCmdHeld = static_cast<IsCmdHeldFn>(hk::Detour(exe::IsCmdHeld, IsCmdHeldHook, 6, "held pad commands"));
    if (exe::WorldUpdate.ok() && exe::FrameUpdate.ok())
    {
        g_origGamePaused = static_cast<GamePausedFn>(hk::Detour(exe::GamePaused, GamePausedHook, 6, "NeuroNet pause"));
        // PlotBestPath: sub esp,80h (6 bytes)
        if (g_origGamePaused && exe::PlotBestPath.ok())
            g_origPlot = static_cast<PlotFn>(hk::Detour(exe::PlotBestPath, PlotHook, 6, "a route under the NeuroNet pause"));
    }
    // ObjectiveBannerPump: mov eax, fs:[0] (6 bytes, no relative addressing)
    if (exe::ObjectiveBannerPump.ok())
        g_origPump = static_cast<PumpFn>(hk::Detour(exe::ObjectiveBannerPump, BannerPumpHook, 6, "no objective banner between NeuroNet tabs"));
    // MouseSteer: sub esp,18h; push ebx; push esi (5 bytes). The override writes the mouse-flight globals.
    if (exe::MouseX.ok() && exe::MouseY.ok() && exe::MouseFlightToggle.ok() && exe::MouseFlightTimer.ok() &&
        exe::MouseFlightEngaged.ok())
        g_origSteer = static_cast<SteerFn>(hk::Detour(exe::MouseSteer, SteerHook, 5, "pad steering"));
    else
        Log("Hook MouseSteer NOT installed: mouse-flight globals unresolved - pad steering off");
}
} // namespace input
