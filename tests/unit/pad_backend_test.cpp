// The gamepad backend's pure pieces (modules\controller\src\pad_backend.h): which backend reads the pad,
// SDL's gamepad type -> the glyph family's vendor, SDL's positional buttons -> XInput's bits, SDL's axes -> XInput's.
#include "../../modules/controller/src/pad_backend.h"

#include <cmath> // NAN

#include "test.h"

void Test_pad_backend()
{
    using namespace padbackend;

    // the backend: SDL only with pad_backend 1, a host that has it, no device-layer test pads, and SDL running
    CHECK(!WantSdl(0, true) && !WantSdl(1, false) && WantSdl(1, true));
    // the fallback: a PlayStation or Switch pad with no setting, never over an XInput pad
    CHECK(WantSdl(0, true, true) && !WantSdl(0, false, true));
    CHECK(ReadFromSdl(0, true, false, kSdlRunning, true) && ReadFromSdl(0, true, true, kSdlRunning, true)); // the fallback reads beside the test pads
    CHECK(!ReadFromSdl(1, true, true, kSdlRunning));                                                        // pad_backend 1 leaves them the pad
    CHECK(!ReadFromSdl(0, true, false, kSdlStarting, true));
    CHECK(HidCandidate(kVendorSony, 1, 5, false) && HidCandidate(kVendorNintendo, 1, 4, false));
    CHECK(!HidCandidate(kVendorSony, 1, 5, true));      // XInput reads this one itself
    CHECK(!HidCandidate(kVendorMicrosoft, 1, 5, false)); // an Xbox pad, and every other joystick: SDL would read nothing
    CHECK(!HidCandidate(0x044F, 1, 4, false));
    CHECK(!HidCandidate(kVendorSony, 1, 2, false));      // a mouse of theirs, a headset's page
    CHECK(!HidCandidate(kVendorSony, 12, 5, false));
    // pad_steam_direct: SDL's own four Triton ids and no other Valve pad (SDL types the Deck, the 2015 pad and Steam's virtual pad as Steam too)
    CHECK(SteamTriton(kVendorValve, 0x1302) && SteamTriton(kVendorValve, 0x1303) && SteamTriton(kVendorValve, 0x1304) && SteamTriton(kVendorValve, 0x1305));
    CHECK(!SteamTriton(kVendorValve, 0x1205) && !SteamTriton(kVendorValve, 0x1102) && !SteamTriton(kVendorValve, 0x11FF) && !SteamTriton(kVendorValve, 0x1301) &&
          !SteamTriton(kVendorValve, 0x1306) && !SteamTriton(kVendorSony, 0x1302) && !SteamTriton(0, 0));
    // the start modes: the fallback's native start stays 2; only the Steam bit's start takes a Triton; the impulse start (3) is neither
    CHECK(kSdlStartNative == 2 && StartIsNative(kSdlStartNative) && StartIsNative(kSdlStartSteam) && !StartIsNative(1) && !StartIsNative(kSdlStartImpulse) && !StartIsNative(0));
    CHECK(StartTakesSteam(kSdlStartSteam) && !StartTakesSteam(kSdlStartNative) && !StartTakesSteam(kSdlStartImpulse));
    CHECK(NativeStartMode(true, false) == kSdlStartNative && NativeStartMode(true, true) == kSdlStartSteam && NativeStartMode(false, true) == kSdlStartSteamOnly);
    CHECK(StartIsNative(kSdlStartSteamOnly) && StartTakesSteam(kSdlStartSteamOnly) && !StartTakesPlay(kSdlStartSteamOnly) && StartTakesPlay(kSdlStartNative) &&
          StartTakesPlay(kSdlStartSteam) && !StartTakesPlay(1) && !StartTakesPlay(kSdlStartImpulse) && kSdlStartSteamOnly != kSdlStartImpulse);
    // which pad a native start opens: Sony and Nintendo with pad_sdl_fallback, a Triton with pad_steam_direct, never Steam's virtual pad, the Deck or an Xbox pad
    CHECK(NativeOpens(true, true, false, kVendorSony, 0x0CE6) && NativeOpens(true, true, true, kVendorNintendo, 0x2009));
    CHECK(!NativeOpens(true, true, false, kVendorValve, 0x1302) && NativeOpens(true, true, true, kVendorValve, 0x1302) && NativeOpens(true, true, true, kVendorValve, 0x1305));
    CHECK(!NativeOpens(true, true, true, kVendorValve, 0x11FF) && !NativeOpens(true, true, true, kVendorValve, 0x1205) && !NativeOpens(true, true, true, kVendorValve, 0x1102));
    CHECK(!NativeOpens(true, true, true, kVendorMicrosoft, 0x0B12));
    // (the fallback off beside a Steam Controller read directly: the PlayStation and Switch pads stay the mapper's)
    CHECK(!NativeOpens(true, false, true, kVendorSony, 0x0CE6) && !NativeOpens(true, false, true, kVendorNintendo, 0x2009) && NativeOpens(true, false, true, kVendorValve, 0x1302));
    CHECK(NativeOpens(false, false, false, kVendorMicrosoft, 0x0B12) && NativeOpens(false, false, false, kVendorValve, 0x11FF)); // pad_backend 1: the first pad SDL lists
    // the HID list: a Triton is seen only with the setting, on any usage page; a PlayStation pad as before
    CHECK(HidSeen(true, kVendorValve, 0x1302, 0xFF00, 1, false) == kSeenSteam && HidSeen(true, kVendorValve, 0x1304, 1, 5, false) == kSeenSteam);
    CHECK(HidSeen(false, kVendorValve, 0x1302, 0xFF00, 1, false) == 0 && HidSeen(false, kVendorValve, 0x1302, 1, 5, false) == 0);
    CHECK(HidSeen(true, kVendorValve, 0x11FF, 1, 5, true) == 0 && HidSeen(true, kVendorValve, 0x1205, 1, 5, false) == 0);
    CHECK(HidSeen(true, kVendorSony, 0x0CE6, 1, 5, false) == kSeenPlay && HidSeen(true, kVendorSony, 0x0CE6, 1, 5, true) == 0);
    // wanted: each setting sees only its own pads; with both off nothing starts SDL
    CHECK(NativeWanted(true, false, kSeenPlay) && !NativeWanted(false, true, kSeenPlay) && NativeWanted(false, true, kSeenSteam) && !NativeWanted(true, false, kSeenSteam));
    CHECK(!NativeWanted(false, false, kSeenPlay | kSeenSteam) && NativeWanted(true, true, kSeenSteam) && !NativeWanted(true, true, 0));
    {
        Fallback f;
        const float dt = 0.5f;
        CHECK(!f.Want(true, true, true, false, dt)); // the wait: a plug-in that flaps starts nothing
        CHECK(!f.Want(true, true, true, false, dt));
        CHECK(!f.Want(true, true, true, false, dt));
        CHECK(f.Want(true, true, true, false, dt));
        CHECK(f.Want(true, true, true, false, dt));   // and it stays
        CHECK(!f.Want(true, true, false, false, dt)); // unplugged
        CHECK(!f.Want(true, true, true, false, dt));  // back: the wait again
        for (int i = 0; i < 20; ++i)
        {
            CHECK(!f.Want(false, true, true, false, dt)); // pad_sdl_fallback 0: the player asked for the mapper
            CHECK(!f.Want(true, false, true, false, dt)); // an older host
            CHECK(!f.Want(true, true, false, false, dt)); // no such pad: an Xbox or keyboard player, a Deck, never start SDL
        }
        // SDL that finds no pad stops and rests, then tries again: Steam hiding the pad from a game it started, so its virtual pad is the pad
        Fallback g;
        for (int i = 0; i < 4; ++i)
            g.Want(true, true, true, false, dt);
        CHECK(g.Want(true, true, true, false, dt));
        for (int i = 0; i < 19; ++i)
            CHECK(g.Want(true, true, true, true, dt));
        CHECK(!g.Want(true, true, true, true, dt));
        for (int i = 0; i < 119; ++i)
            CHECK(!g.Want(true, true, true, false, dt));
        for (int i = 0; i < 4; ++i)
            g.Want(true, true, true, false, dt);
        CHECK(g.Want(true, true, true, false, dt));
    }
    {
        // HasInput: the pad's own deadzones
        const int edge = static_cast<int>(0.24f * 32767);
        CHECK(!HasInput(0, 0, 0, 0, 0, 0, 0, 0.24f, 0.12f));
        CHECK(!HasInput(0, edge - 200, 0, 0, 0, 0, 0, 0.24f, 0.12f)); // drift inside the deadzone is rest
        CHECK(HasInput(0, edge + 200, 0, 0, 0, 0, 0, 0.24f, 0.12f));
        CHECK(!HasInput(0, 0, 0, 0, 0, 30, 0, 0.24f, 0.12f) && HasInput(0, 0, 0, 0, 0, 31, 0, 0.24f, 0.12f));
        CHECK(HasInput(0x1000, 0, 0, 0, 0, 0, 0, 0.24f, 0.12f));
        // Hands: frames of 10 ms
        const float dt = 0.01f;
        Hands h;
        CHECK(h.OnSdl(true, false, false, false, dt));   // the physical pad alone is the pad
        CHECK(h.OnSdl(true, true, true, true, dt));      // a press and its mirror: the physical pad, once
        for (int i = 0; i < 5; ++i)                      // released, the mirror lags 50 ms: no flip
            CHECK(h.OnSdl(true, false, true, true, dt));
        for (int i = 0; i < 100; ++i)                    // both at rest: it stays
            CHECK(h.OnSdl(true, false, true, false, dt));
        for (int i = 0; i < 3; ++i)                      // a mirror that leads by 30 ms never takes over
            CHECK(h.OnSdl(true, false, true, true, dt));
        CHECK(h.OnSdl(true, true, true, true, dt));
        for (int i = 0; i < 20; ++i)                     // the pad at rest: quiet starts over
            h.OnSdl(true, false, true, false, dt);
        bool over = false;                               // a real Xbox pad beside it: its own input, held
        for (int i = 0; i < 12; ++i)
            over = !h.OnSdl(true, false, true, true, dt);
        CHECK(over);
        for (int i = 0; i < 100; ++i)                    // and it stays while both rest: the prompts do not flip
            CHECK(!h.OnSdl(true, false, true, false, dt));
        CHECK(h.OnSdl(true, true, true, false, dt));     // the physical pad's press takes it back at once
        CHECK(!h.OnSdl(false, false, true, false, dt));  // SDL finds no pad: XInput's is the pad
        CHECK(h.OnSdl(true, false, false, false, dt));   // XInput's pad gone: SDL's
        // the injected rule
        CHECK(DropInjected(true, true, 0) && DropInjected(true, true, kInjectGraceMs - 1));
        CHECK(!DropInjected(true, true, kInjectGraceMs)); // another tool's key with the pad at rest passes
        CHECK(!DropInjected(true, false, 0));             // a real key or mouse is never touched
        CHECK(!DropInjected(false, true, 0));             // no pad in hand, or the game behind
        CHECK(FilterFlags(true, false) == kFilterKeys);    // the default: the keyboard hook alone
        CHECK(FilterFlags(true, true) == (kFilterKeys | kFilterMouse) && FilterFlags(false, true) == 0);
    }
    CHECK(!ReadFromSdl(0, true, false, kSdlRunning)); // the default: XInput whatever the host does
    CHECK(ReadFromSdl(1, true, false, kSdlRunning));
    CHECK(!ReadFromSdl(1, false, false, kSdlRunning)); // an older host
    CHECK(!ReadFromSdl(1, true, true, kSdlRunning));   // the device-layer test pads are the XInput layer the tests drive
    CHECK(!ReadFromSdl(1, true, false, kSdlStarting)); // XInput while SDL_Init runs
    CHECK(!ReadFromSdl(1, true, false, kSdlFailed));   // fails closed to XInput
    CHECK(!ReadFromSdl(1, true, false, kSdlOff));
    CHECK(!ReadFromSdl(2, true, false, kSdlRunning)); // out of range (the registry clamps; never SDL by accident)

    // the glyph family's vendor from SDL's type (glyphs::Update: Sony -> PlayStation, Nintendo -> Nintendo, Valve -> Steam, else Xbox)
    CHECK(VendorForType(kTypeSteam, 0x28DE) == kVendorValve && VendorForType(kTypeSteam, 0) == kVendorValve);
    CHECK(VendorForType(kTypePs5, 0) == kVendorSony && VendorForType(kTypePs4, 0x1234) == kVendorSony &&
          VendorForType(kTypePs3, kVendorMicrosoft) == kVendorSony);
    CHECK(VendorForType(kTypeSwitchPro, 0) == kVendorNintendo && VendorForType(kTypeJoyconPair, 0) == kVendorNintendo &&
          VendorForType(kTypeJoyconLeft, 0) == kVendorNintendo && VendorForType(kTypeJoyconRight, 0) == kVendorNintendo &&
          VendorForType(kTypeGameCube, 0) == kVendorNintendo);
    CHECK(VendorForType(kTypeXboxOne, kVendorSony) == kVendorMicrosoft && VendorForType(kTypeXbox360, 0) == kVendorMicrosoft);
    // generic types: the pad's own vendor when it names a family, else the Xbox layout
    CHECK(VendorForType(kTypeStandard, kVendorSony) == kVendorSony && VendorForType(kTypeUnknown, kVendorNintendo) == kVendorNintendo);
    CHECK(VendorForType(kTypeStandard, 0x2DC8) == kVendorMicrosoft && VendorForType(kTypeUnknown, 0) == kVendorMicrosoft &&
          VendorForType(99, 0) == kVendorMicrosoft);

    // the buttons: positional (south = A), each XInput bit once, the guide without one
    unsigned all = 0;
    int mapped = 0;
    for (int b = 0; b < kSdlButtons; ++b)
    {
        const unsigned x = kXiButtonForSdl[b];
        CHECK((all & x) == 0);
        all |= x;
        mapped += x != 0;
    }
    CHECK(mapped == 24 && all == (0xF3FFu | kExtraButtons)); // every XINPUT_GAMEPAD_* bit (0x0400 / 0x0800 are not XInput buttons), then the ten extra
    CHECK(kXiButtonForSdl[16] == 1u << 18 && kXiButtonForSdl[17] == 1u << 19 && kXiButtonForSdl[15] == 1u << 22 && kXiButtonForSdl[20] == 0); // right paddle 1, left paddle 1, misc 1; the touchpad none
    CHECK(HasInput(1u << 27, 0, 0, 0, 0, 0, 0, 0.2f, 0.1f) && !HasInput(3u << 16, 0, 0, 0, 0, 0, 0, 0.2f, 0.1f)); // (an extra button is input)
    CHECK(kXiButtonForSdl[0] == 0x1000 && kXiButtonForSdl[1] == 0x2000 && kXiButtonForSdl[2] == 0x4000 &&
          kXiButtonForSdl[3] == 0x8000);                             // south A, east B, west X, north Y
    CHECK(kXiButtonForSdl[4] == 0x0020 && kXiButtonForSdl[6] == 0x0010); // back = View, start = Menu
    CHECK(kXiButtonForSdl[5] == 0);                                  // guide
    CHECK(kXiButtonForSdl[11] == 0x0001 && kXiButtonForSdl[14] == 0x0008); // D-pad up .. right

    // the axes: SDL's +y down -> XInput's +y up; the ends clamp; the triggers 0..32767 -> 0..255
    CHECK(StickX(0) == 0 && StickX(-32768) == -32768 && StickX(32767) == 32767 && StickX(40000) == 32767);
    CHECK(StickY(-32768) == 32767 && StickY(32767) == -32767 && StickY(0) == 0 && StickY(-16384) == 16384);
    CHECK(Trigger(0) == 0 && Trigger(-5) == 0 && Trigger(32767) == 255 && Trigger(16384) == 128 && Trigger(64) == 0 &&
          Trigger(129) == 1);

    // Impulse Triggers: Microsoft's own pad XInput reads; a Steam virtual pad, a Sony pad or a pad that is not XInput's are not it
    CHECK(XboxHid(kVendorXbox, 1, 5, true));
    CHECK(!XboxHid(0x28DE, 1, 5, true) && !XboxHid(kVendorSony, 1, 5, true) && !XboxHid(kVendorXbox, 1, 5, false) && !XboxHid(kVendorXbox, 1, 6, true));
    // the route: on only with everything for it, closed by each thing against it
    {
        const float dt = kImpulseLook;
        ImpulseRoute r;
        CHECK(r.Want(true, true, true, false, false, false, false, false, dt));
        CHECK(!r.Want(false, true, true, false, false, false, false, false, dt)); // `trigger_effects` off
        CHECK(!r.Want(true, false, true, false, false, false, false, false, dt)); // an older host
        CHECK(!r.Want(true, true, false, false, false, false, false, false, dt)); // no Xbox pad
        CHECK(!r.Want(true, true, true, true, false, false, false, false, dt));   // the fallback owns SDL
        CHECK(!r.Want(true, true, true, false, true, false, false, false, dt));   // Wine
        CHECK(!r.Want(true, true, true, false, false, true, false, false, dt));   // a test: never the machine's own pad
        // SDL up and no pad found (Windows 7, two pads): it gives up after kImpulseEmpty, and stays away until the pad comes back
        ImpulseRoute e;
        int looks = 0;
        while (e.Want(true, true, true, false, false, false, false, true, dt) && looks < 1000)
            ++looks;
        CHECK(looks == static_cast<int>(kImpulseEmpty / dt) - 1);
        CHECK(!e.Want(true, true, true, false, false, false, true, true, dt));
        CHECK(!e.Want(true, true, false, false, false, false, false, false, dt)); // the pad left
        CHECK(e.Want(true, true, true, false, false, false, false, false, dt));   // and came back
        // a pad found keeps it
        ImpulseRoute k;
        for (int i = 0; i < 100; ++i)
            CHECK(k.Want(true, true, true, false, false, false, true, true, dt));
    }
    // a PlayStation pad's View is its touchpad's click (7 Nov 2026), every other pad's SDL BACK
    CHECK(TouchpadIsView(kTypePs5) && TouchpadIsView(kTypePs4));
    CHECK(!TouchpadIsView(kTypeXboxOne) && !TouchpadIsView(kTypeSwitchPro) && !TouchpadIsView(kTypePs3));

    // the gyro (STEAMPAD, 21 Dec 2026): the deadzone, the line to full, the sensitivity, NaN
    {
        const float d = 1 / 57.2957795f; // one deg/s in rad/s
        CHECK(GyroAxis(0) == 0 && GyroAxis(3.9f * d) == 0 && GyroAxis(-4 * d) == 0 && GyroAxis(NAN) == 0);
        CHECK(GyroAxis(62 * d) > 0.499f && GyroAxis(62 * d) < 0.501f && GyroAxis(-62 * d) < -0.499f);
        CHECK(GyroAxis(120 * d) > 0.999f && GyroAxis(500 * d) == 1 && GyroAxis(-500 * d) == -1);
        CHECK(GyroAxis(60 * d, 200) > 0.999f && GyroAxis(240 * d, 50) > 0.999f && GyroAxis(239 * d, 50) < 1);
        CHECK(GyroAxis(30 * d, 0) == GyroAxis(30 * d, 1) && GyroRoll(62 * d) == -GyroAxis(62 * d, 100));
        // the default: the roll axis rolls, the others nothing
        const int def[3] = {kGyroNone, kGyroNone, kGyroRoll};
        const float g[3] = {62 * d, 62 * d, 62 * d};
        GyroOut o = GyroMix(g, def, 100);
        CHECK(o.x == 0 && o.y == 0 && o.roll < -0.499f && o.roll > -0.501f);
        const int flipped[3] = {kGyroPitch + kGyroFlipped, kGyroNone, kGyroRoll + kGyroFlipped};
        o = GyroMix(g, flipped, 100);
        CHECK(o.roll > 0.499f && o.y < -0.499f && o.x == 0);
        const int bad[3] = {-1, kGyroJobs, 99};
        o = GyroMix(g, bad, 100);
        CHECK(o.roll == 0 && o.x == 0 && o.y == 0);
        // pitch: the far edge up = the stick up; yaw: values[1] + (a turn left) = the stick left
        const int steer[3] = {kGyroPitch, kGyroYaw, kGyroNone};
        o = GyroMix(g, steer, 100);
        CHECK(o.y > 0.499f && o.x < -0.499f && o.roll == 0);
        // two axes on one job add and clamp
        const int both[3] = {kGyroRoll, kGyroNone, kGyroRoll + kGyroFlipped};
        const float fast[3] = {500 * d, 0, 500 * d};
        CHECK(GyroMix(fast, both, 100).roll == 1);
        const float nan3[3] = {NAN, NAN, NAN};
        o = GyroMix(nan3, def, 100);
        CHECK(o.roll == 0 && o.x == 0 && o.y == 0);
    }
    // the gyro's rest offset: learnt after 1 s within 1.5 deg/s of the mean, up to 8 deg/s; a sample older than 250 ms is zero
    {
        const float d = 1.0f / 57.2957795f;
        const auto feed = [&](GyroRest& r, float x, float y, float z, float seconds, float ageMs = 4.0f) {
            const float g[3] = {x * d, y * d, z * d};
            for (float t = 0; t < seconds; t += 0.016f)
                r.Feed(g, 0.016f, ageMs);
        };
        const auto roll = [&](const GyroRest& r, float x, float y, float z) { // the roll the ship gets for these raw rates (deg/s)
            const float g[3] = {x * d, y * d, z * d};
            float out[3];
            r.Apply(g, out);
            return GyroAxis(out[2]);
        };
        // a drifting pad at rest (6 deg/s on the roll axis, a little noise on the others) gives 0 once learnt, and not before
        GyroRest r;
        feed(r, 1.0f, -2.0f, 6.0f, 0.5f);
        CHECK(roll(r, 1.0f, -2.0f, 6.0f) > 0.0f); // (0.5 s: not yet)
        feed(r, 1.0f, -2.0f, 6.0f, 1.5f);
        CHECK(roll(r, 1.0f, -2.0f, 6.0f) == 0.0f && r.Offset(2) > 5.99f * d && r.Offset(2) < 6.01f * d);
        // a turn of 62 deg/s on top of that offset still gives a half (68 raw - 6 learnt = 62)
        feed(r, 1.0f, -2.0f, 68.0f, 0.1f);
        CHECK(roll(r, 1.0f, -2.0f, 68.0f) > 0.499f && roll(r, 1.0f, -2.0f, 68.0f) < 0.501f);
        CHECK(r.Offset(2) < 6.01f * d); // (the turn is no rest: nothing learnt from it)
        // a slow steady turn of 20 deg/s is not learnt away: above the 8 deg/s cap, it keeps turning the ship; nor is a steady 10 deg/s, held for 3 s
        GyroRest slow;
        feed(slow, 0, 0, 20.0f, 5.0f);
        CHECK(slow.Offset(2) == 0.0f && roll(slow, 0, 0, 20.0f) > 0.13f && roll(slow, 0, 0, 20.0f) < 0.14f);
        GyroRest ten;
        feed(ten, 0, 0, 10.0f, 3.0f);
        CHECK(ten.Offset(2) == 0.0f && roll(ten, 0, 0, 10.0f) > 0.05f);
        GyroRest drift6; // 6 deg/s of drift is learnt
        feed(drift6, 0, 0, 6.0f, 2.0f);
        CHECK(drift6.Offset(2) > 5.99f * d && drift6.Offset(2) < 6.01f * d && roll(drift6, 0, 0, 6.0f) == 0.0f);
        // a turn of one axis, even a slow one, is no rest for the other two: nothing is learnt while any axis moves
        GyroRest moving;
        for (int i = 0; i < 200; ++i)
        {
            const float g[3] = {0.0f, 0.0f, (i % 2 ? 10.0f : 2.0f) * d};
            moving.Feed(g, 0.016f, 4.0f);
        }
        CHECK(moving.Offset(2) == 0.0f);
        // a stopped sensor (the newest sample older than 250 ms) gives 0 whatever the last value was, and learns nothing
        GyroRest stale;
        feed(stale, 0, 0, 90.0f, 0.5f, 300.0f);
        CHECK(roll(stale, 0, 0, 90.0f) == 0.0f && stale.Offset(2) == 0.0f);
        feed(stale, 0, 0, 90.0f, 0.5f, 100.0f); // (alive again)
        CHECK(roll(stale, 0, 0, 90.0f) == 1.0f || roll(stale, 0, 0, 90.0f) > 0.7f);
        // a gap in the reads (the host's thread idled) starts the window over
        GyroRest gap;
        const float g6[3] = {0, 0, 6.0f * d};
        gap.Feed(g6, 0.016f, 4.0f);
        gap.Feed(g6, 0.9f, 4.0f);
        gap.Feed(g6, 0.9f, 4.0f);
        CHECK(gap.Offset(2) == 0.0f);
        // a NaN sample is stale; Reset forgets the offset
        const float nan3[3] = {NAN, 0, 0};
        r.Feed(nan3, 0.016f, 4.0f);
        float out[3];
        r.Apply(nan3, out);
        CHECK(out[0] == 0 && out[1] == 0 && out[2] == 0);
        r.Reset();
        CHECK(r.Offset(2) == 0.0f);
    }
}
