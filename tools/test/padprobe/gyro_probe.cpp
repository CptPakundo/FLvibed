// STEAMPAD b5 (21 Dec 2026): out-of-game proof of the gyro read and GyroRoll. The host's SDL backend
// (modules\controller\src\host\sdlpad.cpp) compiled plain, as research\evidence\sdl3\slice1_probe.cpp did (30 Oct 2026), with
// SDL's virtual joystick driver: a DualSense (054C:0CE6) with a gyro sensor, an Xbox Series pad (045E:0B12) without one.
// Checks: the gyro is found and enabled by ReadMotion, SDL_SendJoystickVirtualSensorData reaches sdlpad::Motion exactly,
// GyroRoll maps the roll rate (values[2], SDL_sensor.h:115-117) through the deadzone, a pad without a gyro and a detached
// pad read gyro = 0 with zero rates.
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
static Uint64 g_stamp; // (the samples' own times, 4 ms apart as at 250 Hz)
#define EXPECT(c) ((c) ? (void)0 : (void)(++g_fail, printf("  FAIL: %s (line %d)\n", #c, __LINE__)))

static SDL_JoystickID Attach(const char* name, Uint16 vid, Uint16 pid, bool gyro)
{
    static const SDL_VirtualJoystickSensorDesc sensors[1] = {{SDL_SENSOR_GYRO, 250.0f}};
    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    d.vendor_id = vid;
    d.product_id = pid;
    d.naxes = SDL_GAMEPAD_AXIS_COUNT;
    d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    d.nsensors = gyro ? 1 : 0;
    d.sensors = gyro ? sensors : nullptr;
    d.name = name;
    return SDL_AttachVirtualJoystick(&d);
}
static void Frames(int n)
{
    SdlPadState s = {};
    for (int i = 0; i < n; ++i)
    {
        sdlpad::Pad(1, &s);
        Sleep(5);
    }
}
static SdlPadMotion Motion()
{
    SdlPadMotion m = {};
    sdlpad::Motion(&m);
    return m;
}

int main()
{
    SdlPadState s = {};
    int st = sdlpad::Pad(1, &s);
    for (int i = 0; st == padbackend::kSdlStarting && i < 5000; ++i)
        Sleep(1), st = sdlpad::Pad(1, &s);
    printf("backend status %d (running = %d), SDL_Init %.1f ms\n", st, padbackend::kSdlRunning, s.initMs);
    EXPECT(st == padbackend::kSdlRunning);

    // 1. a pad with no gyro: gyro 0, rates 0
    const SDL_JoystickID xbox = Attach("Virtual Xbox Series pad", 0x045E, 0x0B12, false);
    Frames(20);
    SdlPadMotion m = Motion();
    printf("xbox (no sensor): id %u gyro %d g %.3f %.3f %.3f\n", static_cast<unsigned>(xbox), m.gyro, m.g[0], m.g[1], m.g[2]);
    EXPECT(xbox && m.gyro == 0 && m.g[0] == 0 && m.g[1] == 0 && m.g[2] == 0);
    SDL_DetachVirtualJoystick(xbox);
    Frames(20);

    // 2. a DualSense with a gyro: found, enabled by the reader, the sent rates read back
    const SDL_JoystickID ps = Attach("Virtual DualSense", 0x054C, 0x0CE6, true);
    SDL_Joystick* joy = ps ? SDL_OpenJoystick(ps) : nullptr;
    EXPECT(ps && joy);
    Frames(20);
    m = Motion();
    printf("dualsense (gyro): id %u, before data: gyro %d g %.3f %.3f %.3f\n", static_cast<unsigned>(ps), m.gyro, m.g[0], m.g[1], m.g[2]);
    EXPECT(m.gyro == 1);
    // roll rates in deg/s -> rad/s, sent as SDL's values[2]; pitch and yaw carry their own marks
    const float rolls[] = {0.0f, 2.0f, 4.0f, 4.5f, 30.0f, 62.0f, 120.0f, 200.0f, -62.0f, -200.0f};
    for (const float deg : rolls)
    {
        const float rad = deg / 57.2957795f;
        const float data[3] = {0.25f, -0.5f, rad};
        bool sent = false;
        for (int i = 0; i < 4; ++i) // (one sample per pass, as a pad streams them)
        {
            sent = SDL_SendJoystickVirtualSensorData(joy, SDL_SENSOR_GYRO, ++g_stamp * 4000000ull, data, 3);
            Frames(3);
        }
        m = Motion();
        const float roll = padbackend::GyroRoll(m.g[2]);
        const float want = std::fabs(deg) <= padbackend::kGyroRollDeadDeg
                               ? 0.0f
                               : (deg < 0 ? 1.0f : -1.0f) * std::fmin(1.0f, (std::fabs(deg) - padbackend::kGyroRollDeadDeg) /
                                                                                (padbackend::kGyroRollFullDeg - padbackend::kGyroRollDeadDeg));
        printf("  roll %7.1f deg/s: sent %d, read gyro %d g %.4f %.4f %.4f rad/s, GyroRoll %.4f (want %.4f)\n", deg, sent, m.gyro,
               m.g[0], m.g[1], m.g[2], roll, want);
        EXPECT(sent && m.gyro == 1 && m.g[0] == 0.25f && m.g[1] == -0.5f && m.g[2] == rad && std::fabs(roll - want) < 1e-5f);
    }
    EXPECT(padbackend::GyroRoll(NAN) == 0.0f);

    // 3. the pad gone: no gyro, no stale rate (a stale read would roll on)
    SDL_CloseJoystick(joy);
    SDL_DetachVirtualJoystick(ps);
    Frames(20);
    m = Motion();
    printf("detached: gyro %d g %.3f %.3f %.3f\n", m.gyro, m.g[0], m.g[1], m.g[2]);
    EXPECT(m.gyro == 0 && m.g[2] == 0);

    // 4. the backend stopped: zero as well
    sdlpad::Pad(0, &s);
    Sleep(50);
    m = Motion();
    EXPECT(m.gyro == 0 && m.g[2] == 0);
    printf("%s (%d failed)\n", g_fail ? "FAIL" : "PASS", g_fail);
    return g_fail ? 1 : 0;
}
