// FLvibed - the gamepad backend's pure pieces (docs\design\controller.md U29). `pad_backend` 0 = XInput
// (the default: gamepad.cpp's device layer with the test pads of shm.h v2; PlayStation and Switch pads by SDL beside it, below), 1 = SDL3 3.4.18, compiled
// statically into the controller host and run on a host thread of its own (modules\controller\src\host\sdlpad.*, HostApi v33).
// Header only and free of system headers: the host includes it (and static_asserts the mirrored SDL values below against
// SDL's own enums), the logic includes it, and tests\unit\pad_backend_test.cpp tests it host-free.
#pragma once

namespace padbackend
{
// The SDL backend's state as the host reports it (SdlPadState::status, the return of HostApi::SdlPad).
constexpr int kSdlFailed = -1;  // SDL_Init failed (SdlPadState::error): XInput reads the pad until pad_backend goes 0 and 1 again
constexpr int kSdlOff = 0;      // not started (pad_backend 0) or stopped
constexpr int kSdlStarting = 1; // the host's thread runs SDL_Init (3-5 ms with DirectInput off, 30 Oct 2026; 115-126 ms
                                // with SDL's defaults, DirectInput's enumeration): XInput reads meanwhile
constexpr int kSdlRunning = 2;  // SDL reads the pad

// SDL3 3.4.18's SDL_GamepadType values (SDL_gamepad.h) - mirrored, checked against SDL's enum in sdlpad.cpp.
enum SdlType : int
{
    kTypeUnknown = 0,
    kTypeStandard,
    kTypeXbox360,
    kTypeXboxOne,
    kTypePs3,
    kTypePs4,
    kTypePs5,
    kTypeSwitchPro,
    kTypeJoyconLeft,
    kTypeJoyconRight,
    kTypeJoyconPair,
    kTypeGameCube,
    kTypeSteam,
    kTypeCount
};

constexpr unsigned kVendorMicrosoft = 0x045E, kVendorSony = 0x054C, kVendorNintendo = 0x057E, kVendorValve = 0x28DE;

// The vendor id the glyph family is chosen by (glyphs::Update's `vendor`: Sony = PlayStation, Nintendo = Nintendo, Valve =
// Steam, else Xbox) for a pad SDL names: SDL's type first (it knows a DualSense behind any vendor id, a Switch layout, a Steam
// controller: SDL_GAMEPAD_TYPE_STEAM is a real Valve pad, never Steam's virtual one, which SDL types as an Xbox pad), then
// the pad's own vendor id for the generic types, else Microsoft - the Xbox layout is the generic one.
inline unsigned VendorForType(int type, unsigned vendor)
{
    switch (type)
    {
    case kTypePs3:
    case kTypePs4:
    case kTypePs5: return kVendorSony;
    case kTypeSwitchPro:
    case kTypeJoyconLeft:
    case kTypeJoyconRight:
    case kTypeJoyconPair:
    case kTypeGameCube: return kVendorNintendo;
    case kTypeXbox360:
    case kTypeXboxOne: return kVendorMicrosoft;
    case kTypeSteam: return kVendorValve; // (was Microsoft: a Steam Controller read by SDL showed Xbox prompts)
    default: return vendor == kVendorSony || vendor == kVendorNintendo ? vendor : kVendorMicrosoft;
    }
}

// SDL's positional buttons (SDL_GamepadButton SOUTH .. DPAD_RIGHT = 0 .. 14) -> the XInput bits (XINPUT_GAMEPAD_*, the
// XInput ABI's values) every FLvibed reader uses: south = A wherever the label says B or cross (FLvibed's glyphs are
// positional too). The guide button has no XInput bit (Windows' Game Bar owns it): 0. The extra
// buttons (the paddles, the misc ones) take the bits above XInput's and the triggers' (16, 17), in glyphs::Id's order
// (RP1 .. M6: gamepad.h kButtonBit); the touchpad's click is a PlayStation pad's View (below), no button of its own.
constexpr unsigned kExtraButtons = 0x0FFC0000;
constexpr int kSdlButtons = 26;
constexpr unsigned kXiButtonForSdl[kSdlButtons] = {
    0x1000, // SOUTH          XINPUT_GAMEPAD_A
    0x2000, // EAST           B
    0x4000, // WEST           X
    0x8000, // NORTH          Y
    0x0020, // BACK           BACK (View)
    0,      // GUIDE          -
    0x0010, // START          START (Menu)
    0x0040, // LEFT_STICK     LEFT_THUMB
    0x0080, // RIGHT_STICK    RIGHT_THUMB
    0x0100, // LEFT_SHOULDER  LEFT_SHOULDER
    0x0200, // RIGHT_SHOULDER RIGHT_SHOULDER
    0x0001, // DPAD_UP
    0x0002, // DPAD_DOWN
    0x0004, // DPAD_LEFT
    0x0008, // DPAD_RIGHT
    1u << 22, // MISC1          M1
    1u << 18, // RIGHT_PADDLE1  RP1
    1u << 19, // LEFT_PADDLE1   LP1
    1u << 20, // RIGHT_PADDLE2  RP2
    1u << 21, // LEFT_PADDLE2   LP2
    0,        // TOUCHPAD       -
    1u << 23, // MISC2          M2
    1u << 24, // MISC3          M3
    1u << 25, // MISC4          M4
    1u << 26, // MISC5          M5
    1u << 27, // MISC6          M6
};

// A PlayStation pad's View is the touchpad's click, not Create / Share (the maintainer, 7 Nov 2026: "on DualSense you don't pick the share button as the View
// button ... a click on the touchpad is the 'view' button"; the DualShock 4 the same): its SDL_GAMEPAD_BUTTON_TOUCHPAD (20) gives XInput's BACK, and SDL's BACK
// (Create / Share) gives nothing.
constexpr int kSdlTouchpad = 20; // SDL_GAMEPAD_BUTTON_TOUCHPAD
inline bool TouchpadIsView(int sdlType) { return sdlType == kTypePs4 || sdlType == kTypePs5; }

// The gyro's roll (`gyro_roll`, OW 2567): SDL's roll rate (SDL_SENSOR_GYRO values[2], rad/s, SDL_sensor.h:117) as the ship's
// roll, -1..1. Nothing under the deadzone (4 deg/s: a hand held still, PROPOSAL, unmeasured - the gyro is on from the start,
// OW 2572, so this carries the weight), then linear to full at 120 deg/s (PROPOSAL, unmeasured). The sign: USER_Z_ROTATE's
// way (SetRoll's +) rolls the ship right, SDL's + is the pad turned left like a wheel, so it is negated (seen in game, HD
// Edition, 21 Dec 2026: tests\game\gyro_roll.ps1); a NaN gives 0.
constexpr float kGyroRollDeadDeg = 4.0f, kGyroRollFullDeg = 120.0f;
// One gyro axis, -1..1: the deadzone, then linear to full at kGyroRollFullDeg / (sensitivity / 100) (`gyro_sensitivity`, percent;
// 100 = 120 deg/s, 200 = 60 deg/s; under 1 counts as 1).
inline float GyroAxis(float radPerSecond, int sensitivity = 100)
{
    if (!(radPerSecond == radPerSecond))
        return 0.0f;
    const float deg = radPerSecond * 57.2957795f, mag = deg < 0 ? -deg : deg;
    const float full = kGyroRollFullDeg * 100.0f / static_cast<float>(sensitivity < 1 ? 1 : sensitivity);
    if (mag <= kGyroRollDeadDeg)
        return 0.0f;
    if (full <= kGyroRollDeadDeg)
        return deg < 0 ? -1.0f : 1.0f;
    const float t = (mag - kGyroRollDeadDeg) / (full - kGyroRollDeadDeg);
    const float v = t > 1.0f ? 1.0f : t;
    return deg < 0 ? -v : v;
}
inline float GyroRoll(float radPerSecond) { return -GyroAxis(radPerSecond, 100); }

// A gyro at rest reads an offset (a few deg/s is common), and above the deadzone it would roll the ship for ever (review of 21 Dec 2026). The rest offset is learnt
// per axis: when all three axes have stayed within kGyroRestBandDeg of their own mean for kGyroRestHoldS, that mean is the offset - but only up to
// kGyroRestMaxDeg (8: a steady 10 deg/s turn for a second is no rest, it would roll the ship back after); a steady turn of 4 to 8 deg/s for a second can be learnt as rest. It is taken off before the deadzone (GyroAxis). A sample older than kGyroStaleMs
// (a stopped sensor, a pad that sleeps) counts as zero. Fed once per read by the host (sdlpad.cpp ReadMotion); pure: tests\unit\pad_backend_test.cpp.
constexpr float kGyroStaleMs = 250.0f, kGyroRestBandDeg = 1.5f, kGyroRestHoldS = 1.0f, kGyroRestMaxDeg = 8.0f;
class GyroRest
{
  public:
    // `g`: the raw rates (rad/s); `dt`: seconds since the last read; `ageMs`: the age of the newest sensor sample.
    void Feed(const float g[3], float dt, float ageMs)
    {
        fresh_ = ageMs <= kGyroStaleMs && g[0] == g[0] && g[1] == g[1] && g[2] == g[2];
        if (!fresh_ || !(dt >= 0) || dt > kGyroStaleMs * 0.001f) // (a gap in the reads: the window starts over)
        {
            n_ = 0;
            return;
        }
        if (n_ == 0)
            return Start(g);
        const float band = kGyroRestBandDeg / 57.2957795f, most = kGyroRestMaxDeg / 57.2957795f;
        ++n_, t_ += dt;
        bool within = true, slow = true; // (not `small`: windows.h defines it)
        for (int a = 0; a < 3; ++a)
        {
            sum_[a] += g[a];
            lo_[a] = g[a] < lo_[a] ? g[a] : lo_[a];
            hi_[a] = g[a] > hi_[a] ? g[a] : hi_[a];
            const float mean = sum_[a] / static_cast<float>(n_);
            within = within && hi_[a] - mean <= band && mean - lo_[a] <= band;
            slow = slow && mean <= most && mean >= -most;
        }
        if (!within)
            return Start(g);
        if (t_ >= kGyroRestHoldS)
        {
            for (int a = 0; a < 3 && slow; ++a)
                off_[a] = sum_[a] / static_cast<float>(n_);
            Start(g);
        }
    }
    // The rates a ship is turned by: the offset off, zero for a stale sample.
    void Apply(const float g[3], float out[3]) const
    {
        for (int a = 0; a < 3; ++a)
            out[a] = fresh_ ? g[a] - off_[a] : 0.0f;
    }
    float Offset(int a) const { return off_[a]; }
    void Reset() { *this = GyroRest(); }

  private:
    void Start(const float g[3])
    {
        for (int a = 0; a < 3; ++a)
            sum_[a] = lo_[a] = hi_[a] = g[a];
        n_ = 1, t_ = 0;
    }
    float off_[3] = {}, sum_[3] = {}, lo_[3] = {}, hi_[3] = {}, t_ = 0;
    int n_ = 0;
    bool fresh_ = false;
};

// The gyro's three axes, each given a job (`gyro_roll`, `gyro_pitch`, `gyro_yaw`: the axis SDL names; OW 2567: roll by
// default, the others the player's): nothing, the ship's pitch, its yaw, or its roll. SDL's axes (SDL_sensor.h:108-124, a pad
// held in front of you, + counter-clockwise seen from the axis' + end): values[0] + = the far edge up, values[1] + = the pad
// turned left, values[2] + = the pad turned left like a wheel. Each axis is first read the way its own job reads it: pitch
// + = the far edge up = the steering stick's y + (pushed up; `invert_y` applies to both alike, PadAimRaw), yaw + = turned
// right = the stick's x + (so values[1] negated), roll as GyroRoll. That signed value goes to whatever job the axis has, then
// the job's flipped twin (4..6: pitch, yaw, roll the other way; one picker per axis, so no invert rows of their own) flips
// it. Two axes on one job add, the sum clamped to -1..1.
enum GyroJob : int
{
    kGyroNone = 0,
    kGyroPitch = 1,
    kGyroYaw = 2,
    kGyroRoll = 3,
    kGyroFlipped = 3, // + this: the same job the other way (4 pitch, 5 yaw, 6 roll flipped)
    kGyroJobs = 7
};
struct GyroOut
{
    float roll = 0, x = 0, y = 0; // roll: + = USER_Z_ROTATE's way (SetRoll); x, y: added to the steering stick
};
inline GyroOut GyroMix(const float g[3], const int job[3], int sensitivity)
{
    GyroOut o;
    static const float kOwnSign[3] = {1.0f, -1.0f, -1.0f}; // (+ is a turn left, flat or as a wheel; the stick's x + and SetRoll's + are right)
    for (int a = 0; a < 3; ++a)
    {
        const bool flipped = job[a] > kGyroFlipped && job[a] < kGyroJobs;
        const float v = GyroAxis(g[a], sensitivity) * kOwnSign[a] * (flipped ? -1.0f : 1.0f);
        if (v == 0)
            continue;
        switch (flipped ? job[a] - kGyroFlipped : job[a])
        {
        case kGyroPitch: o.y += v; break;
        case kGyroYaw: o.x += v; break;
        case kGyroRoll: o.roll += v; break;
        default: break;
        }
    }
    const auto clamp = [](float& f) { f = f > 1.0f ? 1.0f : f < -1.0f ? -1.0f : f; };
    clamp(o.roll), clamp(o.x), clamp(o.y);
    return o;
}

// SDL's stick axis -> XInput's: SDL's +y is down, XInput's up; -32768 (SDL full up) has no positive twin and clamps.
inline int StickX(int sdl) { return sdl < -32768 ? -32768 : sdl > 32767 ? 32767 : sdl; }
inline int StickY(int sdl)
{
    const int v = -StickX(sdl);
    return v > 32767 ? 32767 : v;
}
// SDL's trigger 0..32767 -> XInput's 0..255 (rounded; 32767 = 255).
inline int Trigger(int sdl) { return sdl <= 0 ? 0 : sdl >= 32767 ? 255 : (sdl * 255 + 16383) / 32767; }

// ---- The SDL virtual test pads (tools\test\research.md T36 slice 2, 30 Oct 2026; TEST ONLY: the host's debug
// `sdlpad`, modules\controller\src\host\sdlpad.cpp; shm.h v3). SDL's own virtual joystick driver (SDL_AttachVirtualJoystick) with a
// real pad's USB ids, so SDL names the type exactly as it does for the real pad (proven out of the game:
// research\evidence\sdl3\vpad.c) and the test pad takes the whole SDL path in the game: the type -> the glyph family,
// buttons, axes, triggers, hot-plug, and what the game sends to the device (rumble, trigger rumble, effects) read back.
struct TestPadKind
{
    const char* name;         // the harness's word: `sdlpad attach <name>`
    const char* sdlName;      // the device name SDL reports
    unsigned vendor, product; // the real pad's USB ids
    int touchpads;
    int type;           // the SdlType SDL names for these ids (a different one is reported by the attach)
    const char* family; // the glyph family it must select (glyphs::FamilyName; padhud `glyphs family=`)
};
constexpr int kTestPadKinds = 3;
constexpr TestPadKind kTestPads[kTestPadKinds] = {
    {"xbox", "FLvibed test pad (Xbox Series)", 0x045E, 0x0B12, 0, kTypeXboxOne, "xbox"},
    {"ps5", "FLvibed test pad (DualSense)", 0x054C, 0x0CE6, 1, kTypePs5, "playstation"},
    {"switchpro", "FLvibed test pad (Switch Pro)", 0x057E, 0x2009, 0, kTypeSwitchPro, "nintendo"},
};
constexpr int kTestPadSlots = 4; // shm.h v3 sdlSlot[]

// The kind by its harness word (`xbox`, `ps5`, `switchpro`; exact, lower case), -1 none.
inline int TestPadKindOf(const char* word)
{
    for (int k = 0; word && k < kTestPadKinds; ++k)
    {
        const char *a = word, *b = kTestPads[k].name;
        while (*a && *a == *b)
            ++a, ++b;
        if (!*a && !*b)
            return k;
    }
    return -1;
}

// The XInput form the harness writes (shm.h v3) -> the raw axis values the virtual device is set to, so the value read
// back through SDL's gamepad layer and StickX / StickY / Trigger above is the value written (tests\unit\pad_backend_test.cpp).
// Sticks: SDL's gamepad axis is the raw axis (XInput's -32768 up has no SDL twin: it reads back as 32767 up). Triggers:
// SDL's virtual gamepad maps each trigger from a full raw axis (-32768 at rest .. 32767) onto 0..32767 (SDL3 3.4.18
// SDL_virtualjoystick.c: the triggers rest at SDL_JOYSTICK_AXIS_MIN, mapping "a4" / "a5"; SDL_gamepad.c's
// normalisation), so 0..255 goes to -32768 + 257 x value.
inline int SdlStickY(int xi)
{
    const int v = -xi;
    return v > 32767 ? 32767 : v < -32768 ? -32768 : v;
}
inline int SdlTriggerRaw(int xi) { return xi <= 0 ? -32768 : xi >= 255 ? 32767 : -32768 + 257 * xi; }
// SDL's gamepad value for a raw trigger axis (SDL_gamepad.c's float normalisation, mirrored for the unit test)
inline int SdlTriggerFromRaw(int raw)
{
    const float n = static_cast<float>(raw + 32768) / 65535;
    return static_cast<int>(n * 32767);
}
// SDL button b (0 .. kSdlButtons - 1) is down for XInput bits `xi` (the guide has no bit: never down).
inline bool SdlButtonDown(int b, unsigned xi) { return b >= 0 && b < kSdlButtons && (xi & kXiButtonForSdl[b]) != 0; }

// Which test pad the backend reads: while one is attached, the newest (the largest attach order; 0 = slot empty) - a
// real pad is ignored meanwhile, as the device-layer test pads make XInput ignore it. -1: none attached (SDL's first pad).
inline int NewestTestPad(const unsigned order[], int n)
{
    int best = -1;
    for (int i = 0; i < n; ++i)
        if (order[i] && (best < 0 || order[i] > order[best]))
            best = i;
    return best;
}

// ---- Native first (the maintainer, 6 Nov 2026): a PlayStation or Switch pad is read by itself, with no setting. XInput does not see them, so with
// pad_backend 0 SDL reads any such pad in the HID list, whether or not XInput answers. A mapper (Steam Input, DS4Windows) may present that same pad as
// an XInput pad, and no identity tells that pad from a real Xbox pad, but behaviour does: it moves only when the physical pad moves (Hands, below).
// `pad_sdl_fallback` = 0 is the player asking for the mapper: XInput alone. A Steam Deck or Steam Controller is no candidate: Steam Input is its native
// route. A player with no such pad never starts SDL.
constexpr float kFallbackSettle = 2.0f; // seconds the pad stays in the HID list before SDL starts: a plug-in that flaps starts nothing
constexpr float kHidRescan = 2.0f;      // seconds between looks at the HID list
constexpr float kFallbackEmpty = 10.0f; // seconds SDL may run and find no pad (a DualShock 3, an empty dongle), then it stops...
constexpr float kFallbackRest = 60.0f;  // ...and rests this long: a keyboard player does not pay for a pad SDL cannot read
constexpr float kMirrorGrace = 0.15f;   // seconds after the physical pad's last input in which XInput cannot take over: a mirror's release lags
constexpr float kTakeOver = 0.08f;      // seconds XInput must hold input alone before it is the pad: a mirror that leads its pad never gets there
constexpr unsigned kInjectGraceMs = 150;   // a mapper's output this long after the pad's last input is that input
constexpr unsigned kInjectWaitMs = 10;     // how long an injected event waits for the pad's report: the mapper may have read it first
constexpr unsigned kVendorXbox = 0x045E;

// The pad's own deadzones decide: a resting stick that drifts inside them is at rest, on either reader, so drift neither holds a mirror off nor lets it through.
inline bool HasInput(unsigned buttons, int lx, int ly, int rx, int ry, int lt, int rt, float stickDeadzone, float triggerThreshold)
{
    const auto off = [stickDeadzone](int x, int y) {
        const float fx = x / 32767.0f, fy = y / 32767.0f;
        return fx * fx + fy * fy > stickDeadzone * stickDeadzone;
    };
    return (buttons & (0xFFFF | kExtraButtons)) != 0 || off(lx, ly) || off(rx, ry) || lt / 255.0f > triggerThreshold || rt / 255.0f > triggerThreshold;
}

// Which reader the player's hands are on, once per frame while SDL runs beside XInput. The physical pad's input is the pad's at once. XInput takes over only
// by input of its own, with the physical pad at rest: a mirror never does, so one press acts once, and a real Xbox pad beside it works. Both at rest: the last
// one stays, so the prompts and the rumble do not move.
class Hands
{
  public:
    bool OnSdl(bool sdlPad, bool sdlInput, bool xinputPad, bool xinputInput, float dt)
    {
        quiet_ = sdlPad && sdlInput ? 0 : quiet_ + dt;
        alone_ = xinputPad && xinputInput ? alone_ + dt : 0;
        if (sdlPad && sdlInput)
            sdl_ = true;
        else if (alone_ >= kTakeOver && quiet_ >= kMirrorGrace)
            sdl_ = false;
        if (!sdlPad)
            sdl_ = false;
        else if (!xinputPad)
            sdl_ = true;
        return sdl_;
    }

  private:
    bool sdl_ = true;
    float quiet_ = kMirrorGrace, alone_ = 0;
};

// A mapper's keys and mouse (Steam's desktop layout): input the system marks injected, arriving while the pad read by SDL has input or just had it, is that
// press again, so it is dropped and the pad acts once. Any other injected input, and all real input, passes. `sincePadMs`: time since the pad's last input.
inline bool DropInjected(bool filtering, bool injected, unsigned sincePadMs) { return filtering && injected && sincePadMs < kInjectGraceMs; }

// SdlPadFilter's `on` (flags since kLogicApiVersion 6): which low-level hooks the host installs. The keyboard hook comes with the filter; the mouse hook only with
// `pad_mapper_mouse` 1: nothing needs the WH_MOUSE_LL hook unless a mapper also sends mouse input for the pad, so by default it is not installed (one hook less
// in the system's mouse chain) and a mapper's mouse input is not filtered (RE_NOTES.md "Gotchas").
constexpr int kFilterKeys = 1, kFilterMouse = 2;
inline int FilterFlags(bool on, bool mapperMouse) { return on ? kFilterKeys | (mapperMouse ? kFilterMouse : 0) : 0; }

// One entry of the HID list. `xinputPath`: the device path carries "IG_", the mark of a pad XInput reads itself. Sony and Nintendo's ids only:
// SDL reads those through HIDAPI, and with DirectInput off (sdlpad.cpp) it would read no other joystick, so it would run for nothing.
inline bool HidCandidate(unsigned vendor, unsigned usagePage, unsigned usage, bool xinputPath)
{
    return usagePage == 1 && (usage == 4 || usage == 5) && !xinputPath && (vendor == kVendorSony || vendor == kVendorNintendo);
}

// The Steam Controller (2026, "Triton") by its USB ids: exactly the four SDL 3.4.18 names one (controller_list.h: SDL_IsJoystickSteamTriton, which the
// library does not export): 0x28DE:0x1302 the pad, 0x1303 its Bluetooth LE form, 0x1304 / 0x1305 the two dongles. Never the Steam Deck's own pad (0x1205), the
// 2015 Steam Controller (0x1102 ...) or Steam's virtual Xbox pad (0x11FF): SDL types all of those as Steam too, so the type is no test.
inline bool SteamTriton(unsigned vendor, unsigned product) { return vendor == kVendorValve && product >= 0x1302 && product <= 0x1305; }

// SDL's `on` for a native start: `pad_sdl_fallback`'s pads (PlayStation, Nintendo), `pad_steam_direct`'s (default off: a Triton), or both. A setting that is
// off opens none of its pads, whatever the other says.
constexpr int kSdlStartNative = 2;
constexpr int kSdlStartSteamOnly = 4;
constexpr int kSdlStartSteam = 6;
inline bool StartTakesPlay(int on) { return on == kSdlStartNative || on == kSdlStartSteam; }
inline bool StartTakesSteam(int on) { return on == kSdlStartSteamOnly || on == kSdlStartSteam; }
inline bool StartIsNative(int on) { return StartTakesPlay(on) || StartTakesSteam(on); }

// Which pad a native-only start opens (host sdlpad.cpp OpenFirst): `play` a PlayStation or Nintendo pad, `steam` a Triton - nothing else: an Xbox pad is
// XInput's, and Steam's virtual pad (the same pad again, through its layout) is none of them. Outside a native-only start, any pad.
inline bool NativeOpens(bool nativeOnly, bool play, bool steam, unsigned vendor, unsigned product)
{
    if (!nativeOnly)
        return true;
    return (play && (vendor == kVendorSony || vendor == kVendorNintendo)) || (steam && SteamTriton(vendor, product));
}

// One device of the HID list, as a mask: what the native route has to read there. A Triton counts only when `pad_steam_direct` is on (off: it is no candidate
// at all, the pad stays Steam Input's as today). Any usage page: the Triton's interfaces are Valve's own, not a gamepad usage.
constexpr int kSeenPlay = 1, kSeenSteam = 2;
inline int HidSeen(bool steamOn, unsigned vendor, unsigned product, unsigned usagePage, unsigned usage, bool xinputPath)
{
    return (HidCandidate(vendor, usagePage, usage, xinputPath) ? kSeenPlay : 0) | (steamOn && SteamTriton(vendor, product) ? kSeenSteam : 0);
}
// Whether the native route is wanted: `fallbackOn` = `pad_sdl_fallback`, `steamOn` = `pad_steam_direct`; a setting that is off sees none of its pads.
inline bool NativeWanted(bool fallbackOn, bool steamOn, int seen) { return ((seen & kSeenPlay) != 0 && fallbackOn) || ((seen & kSeenSteam) != 0 && steamOn); }
// The start mode the native route runs in for the settings now (a running start with another mode is redone).
inline int NativeStartMode(bool fallbackOn, bool steamOn) { return !steamOn ? kSdlStartNative : fallbackOn ? kSdlStartSteam : kSdlStartSteamOnly; }

class Fallback
{
  public:
    // Once per frame with pad_backend 0. True: SDL runs. `enabled`: `pad_sdl_fallback`. Anything against it starts the wait over. `sdlEmpty`: SDL runs and
    // reads no pad, as when Steam hides the pad from a game it started: then XInput's pad, Steam's virtual one, is the pad.
    bool Want(bool enabled, bool hostHas, bool candidate, bool sdlEmpty, float dt)
    {
        if (rest_ > 0)
            rest_ -= dt;
        if (!enabled || !hostHas || !candidate || rest_ > 0)
        {
            waited_ = empty_ = 0;
            return false;
        }
        if (waited_ < kFallbackSettle)
            waited_ += dt;
        empty_ = sdlEmpty ? empty_ + dt : 0;
        if (empty_ >= kFallbackEmpty)
        {
            waited_ = empty_ = 0;
            rest_ = kFallbackRest;
            return false;
        }
        return waited_ >= kFallbackSettle;
    }

    bool Rested() const { return rest_ > 0; } // SDL ran kFallbackEmpty and read no pad: it rests (the fails-closed line is said once)

  private:
    float waited_ = 0, empty_ = 0, rest_ = 0;
};

// ---- Impulse Triggers (modules\controller\docs\HAPTICS.md 6): XInput has no field for the trigger motors, so an Xbox pad stays XInput's to read and SDL, started in its own
// mode with SDL's WGI driver, sends all four motors. XInputSetState stays silent then: the two would fight over the same pad. It fails closed to XInput's two motors: no WGI
// (Windows 7), no pad found, two gamepads listed (nothing cheap names the XInput slot), Wine (trigger rumble through it could cost the plain rumble), a Sony or Nintendo pad
// beside it (the fallback owns SDL, and hints apply at SDL's start).
constexpr int kSdlStartImpulse = 3;      // HostApi SdlPad's `on`
constexpr float kImpulseLook = 0.5f;     // seconds between looks: the output needs no read a frame
constexpr float kImpulseEmpty = 10.0f;   // seconds SDL may run and find no such pad, then it stops until the pad comes back

// One entry of the HID list: an Xbox pad XInput reads ("IG_"). A Steam virtual pad has Valve's id, a third party's its own: only Microsoft's own go this way.
inline bool XboxHid(unsigned vendor, unsigned usagePage, unsigned usage, bool xinputPath)
{
    return usagePage == 1 && (usage == 4 || usage == 5) && xinputPath && vendor == kVendorXbox;
}

class ImpulseRoute
{
  public:
    // Once per look. `running`: SDL holds such a pad, alone. True: SDL runs for the output.
    bool Want(bool triggersOn, bool hostHas, bool xboxPad, bool fallback, bool wine, bool test, bool running, bool sdlUp, float dt)
    {
        if (!xboxPad)
            gaveUp_ = false; // the pad left: it may come back through a working route
        if (!triggersOn || !hostHas || !xboxPad || fallback || wine || test || gaveUp_)
        {
            empty_ = 0;
            return false;
        }
        empty_ = sdlUp && !running ? empty_ + dt : 0;
        if (empty_ >= kImpulseEmpty)
        {
            gaveUp_ = true, empty_ = 0;
            return false;
        }
        return true;
    }
    void GiveUp() { gaveUp_ = true; }

  private:
    float empty_ = 0;
    bool gaveUp_ = false;
};

// Keep the SDL backend running: pad_backend 1 on a host that has it (v33+) - also while the device-layer test pads are on,
// so a test that plugs them does not restart SDL each time - or the fallback's word.
inline bool WantSdl(int padBackend, bool hostHas, bool fallback = false) { return (padBackend == 1 || fallback) && hostHas; }
// Read the pad from SDL this frame: WantSdl, SDL running, and with pad_backend 1 the device-layer test pads off (they are the XInput layer the
// harness drives: shm.h v2; SDL's own virtual test pads, above, take the SDL path). Otherwise XInput reads it - while SDL starts, after
// it failed (fails closed to the default), without the host's SDL3 backend. The fallback reads beside them: Hands decides, and they are how a test shows it.
inline bool ReadFromSdl(int padBackend, bool hostHas, bool devActive, int sdlStatus, bool fallback = false)
{
    return WantSdl(padBackend, hostHas, fallback) && (fallback || !devActive) && sdlStatus == kSdlRunning;
}
} // namespace padbackend
