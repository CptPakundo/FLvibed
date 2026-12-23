// STEAMPAD (21 Dec 2026): out-of-game proof of `pad_steam_direct`. The host's SDL backend (modules\controller\src\host\sdlpad.cpp)
// compiled plain, as gyro_probe.cpp does, with SDL's virtual joystick driver standing in for a Steam Controller (2026,
// "Triton"): vendor 0x28DE, product 0x1302, all 26 gamepad buttons and 2 sensors (gyro, accelerometer).
// What it proves, and what it cannot:
//  - SDL types a virtual device by its USB ids (SDL_GetGamepadTypeFromGUID -> controller_list.h), so the Triton ids reach
//    SDL_GAMEPAD_TYPE_STEAM and padbackend::VendorForType gives the Steam glyph family. SDL's Triton MAPPING string
//    (gamepad.c, hidapi only) does not apply to a virtual device: its mapping comes from the descriptor
//    (SDL_virtualjoystick.c VIRTUAL_JoystickGetGamepadMapping), here the full 26-button set in SDL's order, which is the
//    same button -> role table the real Triton mapping gives (the paddles, MISC1-6). So this proves OUR reader and filter,
//    not Valve's HID report parsing.
//  1. steam off (start mode kSdlStartNative, as with `pad_steam_direct` 0): a Triton is never opened, a DualSense beside it is.
//  2. steam on (kSdlStartSteam): Steam's virtual pad (0x11FF) and a Deck's (0x1205) are never opened, even listed first; the
//     Triton is, type Steam, ids as sent.
//  3. each extra button (paddles, grips, stick touch, QAM) reaches PadState.buttons on its own bit (kXiButtonForSdl).
//  4. the gyro reaches sdlpad::Motion exactly, GyroRoll turns it into the roll.
//  5. the pad gone: not connected; the backend stopped: zero.
#define FLV_SDL3 1
#include "pre.h"
#include "log.h"
#include <cstdarg>
#include <cmath>
void Log(const char* fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    printf("  log: ");
    vprintf(fmt, a);
    va_end(a);
    printf("\n");
}
#include "controller/src/shm.h"
namespace shm
{
ShmBlock* Get() { return nullptr; } // (no harness block: the test-pad ring stays off)
} // namespace shm
#include "dimouse.h"
namespace dimouse
{
void NoteMotion(bool) {}
void MaskInjectedButton(int, bool) {}
} // namespace dimouse
#include "controller/src/host/sdlpad.cpp"

static int g_fail;
static Uint64 g_stamp;
#define EXPECT(c) ((c) ? (void)0 : (void)(++g_fail, printf("  FAIL: %s (line %d)\n", #c, __LINE__)))

static int g_mode = padbackend::kSdlStartNative; // what Frames asks of the backend (only the first call, the start, reads it)

static SDL_JoystickID Attach(const char* name, Uint16 vid, Uint16 pid, bool sensors)
{
    static const SDL_VirtualJoystickSensorDesc sens[2] = {{SDL_SENSOR_GYRO, 250.0f}, {SDL_SENSOR_ACCEL, 250.0f}};
    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    d.vendor_id = vid;
    d.product_id = pid;
    d.naxes = SDL_GAMEPAD_AXIS_COUNT;
    d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    d.nsensors = sensors ? 2 : 0;
    d.sensors = sensors ? sens : nullptr;
    d.name = name;
    return SDL_AttachVirtualJoystick(&d);
}
static SdlPadState Frames(int n)
{
    SdlPadState s = {};
    for (int i = 0; i < n; ++i)
    {
        sdlpad::Pad(g_mode, &s);
        Sleep(5);
    }
    return s;
}
static SdlPadMotion Motion()
{
    SdlPadMotion m = {};
    sdlpad::Motion(&m);
    return m;
}
static void Start(int mode)
{
    SdlPadState s = {};
    g_mode = mode;
    int st = sdlpad::Pad(mode, &s);
    for (int i = 0; st == padbackend::kSdlStarting && i < 5000; ++i)
        Sleep(1), st = sdlpad::Pad(mode, &s);
    printf("backend started in mode %d: status %d (running = %d), SDL_Init %.1f ms\n", mode, st, padbackend::kSdlRunning, s.initMs);
    EXPECT(st == padbackend::kSdlRunning);
}

int main()
{
    // (no real pad of this machine: SDL's HIDAPI stays off, as in a test game; the virtual ones are all there is)
    SetEnvironmentVariableA("FLVIBED_BACKGROUND", "1");

    // 1. pad_steam_direct off: the native start (the PlayStation / Nintendo fallback's) leaves a Triton alone
    printf("-- 1. steam off (mode %d)\n", padbackend::kSdlStartNative);
    Start(padbackend::kSdlStartNative);
    SDL_JoystickID triton = Attach("Virtual Steam Controller (2026)", 0x28DE, 0x1302, true);
    EXPECT(triton != 0);
    SdlPadState s = Frames(40);
    printf("triton alone, steam off: gamepads listed %d, connected %d\n", s.count, s.connected);
    EXPECT(s.count == 1 && s.connected == 0);
    const SDL_JoystickID ps = Attach("Virtual DualSense", 0x054C, 0x0CE6, true);
    s = Frames(40);
    printf("dualsense beside it, steam off: gamepads listed %d, connected %d, %04X:%04X type %d '%s'\n", s.count, s.connected, s.vendor, s.product, s.type, s.name);
    EXPECT(s.count == 2 && s.connected == 1 && s.vendor == padbackend::kVendorSony && s.type == padbackend::kTypePs5);
    SDL_DetachVirtualJoystick(ps);
    SDL_DetachVirtualJoystick(triton);
    Frames(20);
    sdlpad::Pad(0, &s);
    Sleep(100);

    // 2. pad_steam_direct on: only the Triton, never Steam's virtual pad or the Deck's
    printf("-- 2. steam on (mode %d)\n", padbackend::kSdlStartSteam);
    Start(padbackend::kSdlStartSteam);
    const SDL_JoystickID virt = Attach("Virtual Steam Input pad", 0x28DE, 0x11FF, false);
    const SDL_JoystickID deck = Attach("Virtual Steam Deck", 0x28DE, 0x1205, true);
    s = Frames(40);
    printf("steam's virtual pad and a Deck, steam on: gamepads listed %d, connected %d (type %d, %04X:%04X)\n", s.count, s.connected, s.type, s.vendor, s.product);
    EXPECT(virt && deck && s.count == 2 && s.connected == 0);
    triton = Attach("Virtual Steam Controller (2026)", 0x28DE, 0x1302, true);
    s = Frames(40);
    printf("triton listed last, steam on: gamepads listed %d, connected %d, %04X:%04X type %d (Steam = %d) '%s'\n", s.count, s.connected, s.vendor, s.product,
           s.type, padbackend::kTypeSteam, s.name);
    EXPECT(s.count == 3 && s.connected == 1 && s.vendor == 0x28DE && s.product == 0x1302);
    EXPECT(s.type == padbackend::kTypeSteam && padbackend::VendorForType(s.type, s.vendor) == padbackend::kVendorValve);
    printf("  SteamTriton(%04X, %04X) = %d (SDL's own four ids)\n", s.vendor, s.product, padbackend::SteamTriton(s.vendor, s.product));
    EXPECT(padbackend::SteamTriton(s.vendor, s.product));

    // 3. the extra buttons: the paddles, QAM, stick touch and grips, each on its own bit; the touchpad has none (a PlayStation pad's View)
    SDL_Joystick* joy = triton ? SDL_OpenJoystick(triton) : nullptr;
    EXPECT(joy != nullptr);
    static const struct
    {
        int sdl;
        const char* what;
    } kExtra[] = {{SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1, "R4 (right paddle 1)"}, {SDL_GAMEPAD_BUTTON_LEFT_PADDLE1, "L4 (left paddle 1)"},
                  {SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2, "R5 (right paddle 2)"}, {SDL_GAMEPAD_BUTTON_LEFT_PADDLE2, "L5 (left paddle 2)"},
                  {SDL_GAMEPAD_BUTTON_MISC1, "QAM (misc 1)"},                {SDL_GAMEPAD_BUTTON_MISC2, "right trackpad (misc 2)"},
                  {SDL_GAMEPAD_BUTTON_MISC3, "left stick touch (misc 3)"},   {SDL_GAMEPAD_BUTTON_MISC4, "right stick touch (misc 4)"},
                  {SDL_GAMEPAD_BUTTON_MISC5, "left grip (misc 5)"},          {SDL_GAMEPAD_BUTTON_MISC6, "right grip (misc 6)"}};
    for (const auto& e : kExtra)
    {
        SDL_SetJoystickVirtualButton(joy, e.sdl, true);
        s = Frames(8);
        const unsigned want = padbackend::kXiButtonForSdl[e.sdl];
        printf("  %-28s buttons 0x%08X (want 0x%08X, in kExtraButtons %d)\n", e.what, s.buttons, want, (want & padbackend::kExtraButtons) != 0);
        EXPECT(want != 0 && (want & padbackend::kExtraButtons) == want && s.buttons == want);
        SDL_SetJoystickVirtualButton(joy, e.sdl, false);
        s = Frames(8);
        EXPECT(s.buttons == 0);
    }
    SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_SOUTH, true); // (a plain button beside them still reads: A = XInput 0x1000)
    SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_MISC5, true);
    s = Frames(8);
    printf("  A + left grip                buttons 0x%08X (want 0x%08X)\n", s.buttons, 0x1000u | padbackend::kXiButtonForSdl[SDL_GAMEPAD_BUTTON_MISC5]);
    EXPECT(s.buttons == (0x1000u | padbackend::kXiButtonForSdl[SDL_GAMEPAD_BUTTON_MISC5]));
    SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_SOUTH, false);
    SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_MISC5, false);
    Frames(8);

    // 4. the gyro: found, enabled by the reader, the sent rates read back; the roll rate becomes the roll
    SdlPadMotion m = Motion();
    printf("gyro before data: gyro %d\n", m.gyro);
    EXPECT(m.gyro == 1);
    for (const float deg : {0.0f, 2.0f, 62.0f, 120.0f, -62.0f})
    {
        const float rad = deg / 57.2957795f;
        const float data[3] = {0.25f, -0.5f, rad};
        bool sent = false;
        for (int i = 0; i < 4; ++i)
        {
            sent = SDL_SendJoystickVirtualSensorData(joy, SDL_SENSOR_GYRO, ++g_stamp * 4000000ull, data, 3);
            Frames(3);
        }
        m = Motion();
        const float roll = padbackend::GyroRoll(m.g[2]);
        printf("  roll %7.1f deg/s: sent %d, read gyro %d g %.4f %.4f %.4f rad/s, GyroRoll %.4f\n", deg, sent, m.gyro, m.g[0], m.g[1], m.g[2], roll);
        EXPECT(sent && m.gyro == 1 && m.g[0] == 0.25f && m.g[1] == -0.5f && m.g[2] == rad);
        EXPECT(deg == 0.0f || deg == 2.0f ? roll == 0.0f : (deg > 0 ? roll < 0.0f : roll > 0.0f));
    }

    // 5. the pad gone, then the backend stopped
    SDL_CloseJoystick(joy);
    SDL_DetachVirtualJoystick(triton);
    s = Frames(30);
    printf("triton detached: gamepads listed %d, connected %d\n", s.count, s.connected);
    EXPECT(s.connected == 0);
    m = Motion();
    EXPECT(m.gyro == 0 && m.g[2] == 0);
    SDL_DetachVirtualJoystick(virt);
    SDL_DetachVirtualJoystick(deck);
    sdlpad::Pad(0, &s);
    Sleep(50);
    printf("%s (%d failed)\n", g_fail ? "FAIL" : "PASS", g_fail);
    return g_fail ? 1 : 0;
}
