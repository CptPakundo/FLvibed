// FLvibed - the autopilot's modes: the HUD names them, so they are core's, and the Autopilot module may be off.
#pragma once

namespace apmode
{
enum class Mode
{
    Off,
    Goto,      // fly to the target (or a point) with the game's goto
    Dock,      // dock / land / lane / jump with the target
    Follow,    // stay with a ship at a distance (pub::AI follow)
    Formation, // join the target's formation
    Face,      // turn to face the target and hold
    Escort,    // follow a friendly ship, fight what threatens it or the player, then rejoin
    Combat,    // fight the target, then (engage rules) the next hostile
    Travel, // the fastest way to a destination (or along the waypoint list): lanes, gates, fast dock (core\game\route)
    Hold,   // fly to a point (default: where the ship is) and keep station there until stopped
    Shoot,  // shoot named points of a target (a depot's cargo pods) from firing range, tractor what they drop
    Gunner, // the player flies: the guns and the countermeasures alone, on the hostile the player selects
};

// What it is doing, before the target's name, on every screen that says so.
inline const wchar_t* Verb(Mode m)
{
    switch (m)
    {
    case Mode::Off: return L"";
    case Mode::Goto: return L"GOTO"; // (the game's own word, the one standard's: OW 2440)
    case Mode::Dock: return L"DOCK AT";
    case Mode::Follow: return L"FOLLOW";
    case Mode::Formation: return L"FORMATION WITH";
    case Mode::Face: return L"FACE";
    case Mode::Escort: return L"ESCORT";
    case Mode::Combat: return L"FIGHT";
    case Mode::Travel: return L"TRAVEL TO";
    case Mode::Hold: return L"HOLD";
    case Mode::Shoot: return L"SHOOT";
    case Mode::Gunner: return L"GUNS ON";
    }
    return L"";
}

// What the order verb would do with an object now, for its hint on every device: the word (null: nothing) and the mode it is, for the
// picture (Off: none of its own).
struct OrderHint
{
    const wchar_t* word = nullptr;
    Mode does = Mode::Off;
};
} // namespace apmode
