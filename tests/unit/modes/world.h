// The mode model's world (mode tests U3, audit 157B): the game's facts as a small reference model, the events that change
// them, and their names. Nothing here is FLvibed's code: tests\unit\modes\chain.h runs the real pure rules over these facts, and
// tests\unit\modes_test.cpp (random walks) and tests\unit\modes_regress_test.cpp (named sequences) drive both.
// The facts are the ones the rules read (core\game\modeflow.h Facts, the door's load frames, HUD 2's frame, the pad's
// device rule, the options page, the NeuroNet tabs). Where the game's own behaviour is not known it is kept simple and
// says so: such a step is a model choice, not a game fact.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace modes
{
enum class Cam : int
{
    Flight,   // the flight camera, or any other that is neither a cutscene nor the docking (the base's: 0)
    Cutscene, // a launch, a jump, a mission's scene (exe::CamCutscene)
    Docking,  // the docking (exe::CamDocking): it outlasts the entry into the base by ~2 s (issue 12)
    Death,    // the death camera
};

// The events of 157B, with idea 3 of bundle 3 (sleep / resume, a pad lost and back, a device reset, focus).
enum class Ev : int
{
    Tick,        // a frame of a = 1..250 ms
    Launch,      // docked -> space, under the launch's cutscene camera
    Dock,        // in space: the docking camera; again under it: on the base (the camera still the docking's)
    Jump,        // in space: a jump / lane's cutscene camera
    CamEnd,      // the cutscene or docking camera ends
    OpenNN,      // the game opens a NeuroNet window (tab a), in flight or docked
    Bumper,      // the pad's bumper steps the open window's tab (a: 0 left, 1 right)
    CloseNN,     // the window closes
    CargoDemand, // the cargo demand's box over the flight comes or goes (the game's arrow, flight by FlightViewOnly)
    Cutscene,    // a mission's in-flight cutscene starts
    RoomTalk,    // a room's scene (a talk in the bar) starts or ends
    Death,       // the death camera
    LoadGame,    // a game load: its load frames (a % 5 + 7), then docked (a & 1) or in space; a & 2: hud_style flips at the 3rd load frame
    Pause,       // the game's pause toggles
    Style,       // hud_style: a & 1 -> 2 (HUD 2), else 0 (classic)
    PadPress,    // a pad button (bit a & 3) goes down
    PadRelease,  // that button goes up
    KeyPress,    // a key goes down (and stays down until AllUp / focus loss)
    MouseMove,   // the mouse moves
    AllUp,       // every key, mouse button and pad button up
    Mp,          // multiplayer: a & 1 join (onto a base, a load), else leave (to the menu)
    Options,     // the options page opens or closes
    ShowAdv,     // Show all settings flips: a & 1 by the settings bus (its generation moves), else by the registry alone
    Autopilot,   // the player presses the autopilot's toggle
    Fault,       // the HUD module is given back (a & 1: loaded again)
    Reward,      // the game pays (a + 1) * 500 credits
    Sleep,       // the machine sleeps: 5 s * 2^(a % 13), at most 8 h; one frame after it
    PadLost,     // the pad drops (battery): its buttons read up
    PadBack,     // the pad returns
    DeviceReset, // the graphics device resets at another size (a: one of four)
    FocusLost,   // the game window loses focus (the OS drops the held keys)
    FocusBack,
    InvFilter,   // INVENTORY's filter (a % 4)
    Count
};

inline const char* Name(Ev e)
{
    static const char* const names[] = {"Tick",     "Launch",    "Dock",       "Jump",      "CamEnd",   "OpenNN",   "Bumper",
                                        "CloseNN",  "CargoDemand", "Cutscene", "RoomTalk",  "Death",    "LoadGame", "Pause",
                                        "Style",    "PadPress",  "PadRelease", "KeyPress",  "MouseMove", "AllUp",   "Mp",
                                        "Options",  "ShowAdv",   "Autopilot",  "Fault",     "Reward",   "Sleep",    "PadLost",
                                        "PadBack",  "DeviceReset", "FocusLost", "FocusBack", "InvFilter"};
    static_assert(sizeof(names) / sizeof(names[0]) == static_cast<int>(Ev::Count), "a name per event");
    const int i = static_cast<int>(e);
    return i >= 0 && i < static_cast<int>(Ev::Count) ? names[i] : "?";
}

struct Event
{
    Ev e = Ev::Tick;
    int a = 16;
};

inline std::string Describe(const std::vector<Event>& seq)
{
    std::string s;
    for (const Event& v : seq)
        s += (s.empty() ? "" : ", ") + std::string(Name(v.e)) + "(" + std::to_string(v.a) + ")";
    return s;
}

// The NeuroNet tabs' commands as nntabs.h numbers them (kept here so the world needs no FLvibed header).
constexpr int kTabCmds[] = {0x67, 0x63, 0x66, 0x65, 0x6A, 0x68, 0x69}; // LOG MAP INVENTORY STATUS INFO | CHAT GROUP (MP only)

struct World
{
    // ---- the game's facts
    bool docked = false, ship = false; // the menu at the start
    Cam cam = Cam::Flight;
    bool nnOpen = false;
    int nnCmd = 0;             // the open window's command
    bool cargoDemand = false;  // a box over the flight under the arrow
    bool roomScene = false;    // docked: a room's scene
    bool paused = false;
    bool mp = false;
    unsigned loads = 0;        // the game's load count (core GameLoads)
    int loadId = 0;            // the world's own count of loads, the reference for "one load"
    long long balance = 0;     // the player's credits
    long long rewardTotal = 0; // every true payout so far (the reference for I7)
    int hudStyle = 2;          // hud_style
    bool hudModule = true;     // the HUD module runs
    bool optionsPage = false;
    bool showAdvanced = false;
    unsigned settingsGen = 0;  // the settings bus's generation
    int invFilter = 0;
    int screenW = 1280, screenH = 800;
    bool focus = true;
    // ---- devices
    bool padConnected = true;
    unsigned padHeld = 0;      // pad buttons down, bits
    bool keyHeld = false;      // a key down
    unsigned mouseHeld = 0;
    // ---- this frame's edges (cleared after the frame)
    bool keyEdge = false, mouseMove = false, apPress = false;
    int bumper = 0; // -1 / +1: a bumper step this frame
    // ---- time
    uint64_t tick = 1000; // ms; the chain sees its low 32 bits (GetTickCount, which wraps)
    int dtMs = 16;        // this frame's length

    // A window can be open here: on a base, or in flight under the flight camera.
    bool WindowPlace() const { return docked || (ship && cam == Cam::Flight); }
    bool InSpace() const { return ship && !docked; }
    // The game's answer to a NeuroNet command sent by FLvibed (nnwin Tap): the open tab toggles shut, another opens, where a window can
    // be. (A model choice: the game's answer outside such a place is not modelled; the chain's I4 flags the send itself.)
    void Command(int cmd)
    {
        if (!WindowPlace())
            return;
        if (nnOpen && nnCmd == cmd)
            nnOpen = false, nnCmd = 0;
        else
            nnOpen = true, nnCmd = cmd;
    }
    void ToMenu()
    {
        docked = ship = false, cam = Cam::Flight, nnOpen = false, nnCmd = 0, cargoDemand = false, roomScene = false, paused = false;
    }
};

// One event's change of the facts, before its frame. A load's frames are the walker's (Run in chain.h), not here.
inline void Apply(World& w, const Event& v)
{
    w.dtMs = 16;
    switch (v.e)
    {
    case Ev::Tick: w.dtMs = v.a < 1 ? 1 : v.a > 250 ? 250 : v.a; break;
    case Ev::Launch:
        if (w.docked)
            w.docked = false, w.ship = true, w.cam = Cam::Cutscene, w.roomScene = false, w.nnOpen = false, w.nnCmd = 0;
        break;
    case Ev::Dock:
        if (w.InSpace() && w.cam == Cam::Flight)
            w.cam = Cam::Docking, w.nnOpen = false, w.nnCmd = 0, w.cargoDemand = false;
        else if (w.InSpace() && w.cam == Cam::Docking)
            w.docked = true; // the camera stays the docking's for its last shots
        break;
    case Ev::Jump:
    case Ev::Cutscene:
        if (w.InSpace() && w.cam != Cam::Death)
            w.cam = Cam::Cutscene, w.nnOpen = false, w.nnCmd = 0, w.cargoDemand = false;
        break;
    case Ev::CamEnd:
        if (w.cam != Cam::Death)
            w.cam = Cam::Flight;
        break;
    case Ev::OpenNN:
        if (w.WindowPlace())
        {
            const int n = w.mp ? 7 : 5;
            w.nnOpen = true, w.nnCmd = kTabCmds[(v.a % n + n) % n];
        }
        break;
    case Ev::Bumper: w.bumper = v.a & 1 ? 1 : -1; break;
    case Ev::CloseNN: w.nnOpen = false, w.nnCmd = 0; break;
    case Ev::CargoDemand:
        if (w.InSpace() && w.cam == Cam::Flight)
            w.cargoDemand = !w.cargoDemand;
        break;
    case Ev::RoomTalk:
        if (w.docked)
            w.roomScene = !w.roomScene;
        break;
    case Ev::Death:
        if (w.InSpace())
            w.cam = Cam::Death, w.nnOpen = false, w.nnCmd = 0, w.cargoDemand = false;
        break;
    case Ev::LoadGame: break; // (the walker: Load in chain.h)
    case Ev::Pause: w.paused = !w.paused; break;
    case Ev::Style: w.hudStyle = v.a & 1 ? 2 : 0; break;
    case Ev::PadPress:
        if (w.padConnected)
            w.padHeld |= 1u << (v.a & 3);
        break;
    case Ev::PadRelease: w.padHeld &= ~(1u << (v.a & 3)); break;
    case Ev::KeyPress:
        if (w.focus)
            w.keyEdge = true, w.keyHeld = true;
        break;
    case Ev::MouseMove:
        if (w.focus)
            w.mouseMove = true;
        break;
    case Ev::AllUp: w.keyHeld = false, w.mouseHeld = 0, w.padHeld = 0; break;
    case Ev::Mp: break; // (the walker: a join is a load)
    case Ev::Options: w.optionsPage = !w.optionsPage; break;
    case Ev::ShowAdv:
        w.showAdvanced = !w.showAdvanced;
        if (v.a & 1)
            ++w.settingsGen;
        break;
    case Ev::Autopilot: w.apPress = true; break;
    case Ev::Fault: w.hudModule = (v.a & 1) != 0; break;
    case Ev::Reward:
    {
        const long long r = (static_cast<long long>(v.a % 64) + 1) * 500;
        w.balance += r, w.rewardTotal += r;
        break;
    }
    case Ev::Sleep:
    {
        const long long ms = 5000LL << ((v.a % 13 + 13) % 13);
        w.dtMs = static_cast<int>(ms < 8LL * 3600 * 1000 ? ms : 8LL * 3600 * 1000);
        break;
    }
    case Ev::PadLost: w.padConnected = false, w.padHeld = 0; break;
    case Ev::PadBack: w.padConnected = true; break;
    case Ev::DeviceReset:
    {
        static const int sizes[4][2] = {{1280, 800}, {1920, 1080}, {3840, 2160}, {800, 600}};
        const int i = (v.a % 4 + 4) % 4;
        w.screenW = sizes[i][0], w.screenH = sizes[i][1];
        break;
    }
    case Ev::FocusLost: w.focus = false, w.keyHeld = false, w.mouseHeld = 0; break;
    case Ev::FocusBack: w.focus = true; break;
    case Ev::InvFilter: w.invFilter = (v.a % 4 + 4) % 4; break;
    case Ev::Count: break;
    }
}
} // namespace modes
