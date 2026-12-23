// FLvibed - the player's field of view (setting `fov`), pure: what the host writes into the flight cameras
// (modules\display\src\fov.cpp) and what the options page shows of it (core\game\fov.cpp). Unit test tests\unit\fov_test.cpp.
//
// The setting is the game's own unit: the full angle across a 4:3 picture, as cameras.ini holds it (70 = the game's own =
// nothing written). Every flight view's tangent grows by tan(fov / 2) / tan(35), so cameras that differ in the game's data keep
// their relation. The angle it grows from is the one found in the camera, already fitted to the screen by whoever fits this
// install (FLvibed's view fit, HD Edition's JFLP, or nobody): no formula here knows the screen.
#pragma once
#include <algorithm>
#include <cmath>

namespace fovrules
{
constexpr float kGames = 70.0f;       // the game's own
constexpr float kMin = 60.0f, kStep = 5.0f;
constexpr float kMax = 120.0f;        // the top where the cap allows the most (4:3)
constexpr float kCapHalf = 60.0f;     // the widest half-angle across the player's screen; a screen already past it keeps its own
constexpr float kTolerance = 0.01f;   // degrees: the camera holds what was asked
constexpr double kRad = 3.14159265358979323846 / 180.0;

inline bool Angle(float half) { return half > 0.0f && half < 90.0f; }

// The factor of the tangents: 1 at the game's own.
inline double Factor(float fov) { return fov == kGames ? 1.0 : std::tan(fov * 0.5 * kRad) / std::tan(kGames * 0.5 * kRad); }

// The half-angle of a camera whose own is `base`. The game's own setting, or no angle: `base` itself, bit for bit.
inline float Half(float base, float fov)
{
    return fov == kGames || !Angle(base) ? base : static_cast<float>(std::atan(std::tan(base * kRad) * Factor(fov)) / kRad);
}

// The highest setting this screen takes, `chase` being the chase camera's own half-angle: the last step within
// max(60 degrees, its own angle). Never below the game's own.
inline float Highest(float chase)
{
    const float cap = std::max(kCapHalf, chase) + 1e-3f;
    float best = kGames;
    for (float f = kGames + kStep; f <= kMax && Angle(chase) && Half(chase, f) <= cap; f += kStep)
        best = f;
    return best;
}

// The setting as it acts on this screen (a file from another screen may hold more): the saved value stays.
inline float Acting(float fov, float chase)
{
    return std::isfinite(fov) ? std::min(std::max(fov, kMin), Highest(chase)) : kGames;
}

// The camera took the angle asked of it; otherwise another mod answered the game's read with its own.
inline bool Took(float asked, float found) { return std::fabs(asked - found) <= kTolerance; }

// The whole angle across the player's screen, in degrees, as the options page says it.
inline int Shown(float half) { return static_cast<int>(std::lround(2.0 * half)); }

// What the Display module says of the flown cameras: the one test of it (modules\display\src\fov.cpp Cameras), asked through
// hostcalls::Table::FlightCameras.
enum class Cams
{
    Off,    // the module is off, or FLvibed's hook or layout check of the cameras failed: nothing can be written
    Unread, // cameras.ini not read yet (the main menu before the first flight): the entry to space reads it, the setting with it
    Ours,   // read, and the cameras hold what is asked of them
    Others  // another mod answered a camera's angle with its own
};
constexpr const char* kCamsNames[] = {"off", "unread", "ours", "another mod's"}; // (as `winmode fov` says them)
// Never told from an angle: 35 is both what a camera is built with and 4:3's own.
inline Cams StateOf(bool hooked, bool read, bool refused)
{
    return !hooked ? Cams::Off : refused ? Cams::Others : read ? Cams::Ours : Cams::Unread;
}
// The setting does something here.
inline bool Free(Cams c) { return c == Cams::Ours || c == Cams::Unread; }
// The chase camera's own half-angle: the one told, else (unread) 4:3's height kept on this screen, as both fitters do.
inline float Own(float told, int w, int h)
{
    return Angle(told) ? told
                       : static_cast<float>(std::atan(std::tan(kGames * 0.5 * kRad) * std::max(1.0, h > 0 ? w * 0.75 / h : 1.0)) / kRad);
}
} // namespace fovrules
