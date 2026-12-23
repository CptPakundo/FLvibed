// HUD 2's action boundary (HUD2CORE; design.md section 3): facts come in through the model, actions go out through here.
// The renderer turns input (a pointer press, a pad command) into actions with the elements' hit boxes; an action names its
// subject by a fact id (a contact's id), never by a screen row, so a frame that moved its rows cannot aim it at another
// ship. The adapter performs it - in the game "target this" is space::SetTarget(id) (core\game\space.h, unit 5), on the
// bench the bench adapter's model changes - and answers done or refused, with why (an id no longer in the model: stale).
// Docked pages' actions (units 14-16) will be rows of core\game\screens\action.h's runner behind the same kinds.
// Part of HUD 2's game-free core (tools\test\module_lint.py BENCH_CORE): no game header, no mutable static.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace h2
{
enum class ActionKind : uint8_t
{
    None = 0,
    Target, // make the subject (a contact's id) the player's target
    Window, // a piece of a window (h2_window.h WinSubject): its adapter knows what a press on it does
    Maneuver, // order the subject (Maneuver::op) as the game's own bar's button does
    Filter,   // the contact list's filter (subject: h2_model.h ListFilter): the mouse's tabs and the pad's LB filter chord alike
    NnWindow, // open one of the Neural Net's windows (subject: h2_edges_model.h NnWindow::tab), as the game's own button does
    Arrow,    // make what an arrow at the screen's edge points at (the subject's id) the target, as a press on the game's own does (0x4F10A9)
    Panel,    // close a panel to its title bar, or open it again (subject: its place in core\ui\hudparts.h kParts); the mouse's alone
    Goal,     // a piece of the autopilot's goal panel (subject: h2_lb.h GoalPiece); the mouse's alone, the panel's module does it (goals.cpp)
};
inline const char* ActionName(ActionKind k)
{
    switch (k)
    {
    case ActionKind::Target: return "target";
    case ActionKind::Window: return "window";
    case ActionKind::Maneuver: return "maneuver";
    case ActionKind::Filter: return "filter";
    case ActionKind::NnWindow: return "nn window";
    case ActionKind::Arrow: return "arrow";
    case ActionKind::Panel: return "panel";
    case ActionKind::Goal: return "goal";
    default: return "none";
    }
}

struct Action
{
    ActionKind kind = ActionKind::None;
    uint32_t subject = 0; // a fact id (Contact::id)
    int arg = 0;
    uint32_t seq = 0;     // the renderer's running number
    std::string from;     // the element that made it (its row id, for the report)
};

// Input as facts the host hands in for one frame: pointer presses (screen px) and pad commands.
enum class PadCommand : uint8_t
{
    None = 0,
    Select, // the focused row's action
    Up,     // the focus to the previous focusable box (h2_input.h)
    Down,   // the focus to the next
};
struct Press
{
    float x = 0, y = 0;
};
struct InputEvents
{
    std::vector<Press> presses;
    std::vector<PadCommand> pad;
};
// The pad's focus (h2_input.h Route moves it; the host keeps it and hands it to the next frame, FrameIn::focus, so the
// focused box draws its mark: the list's SELECTED)
struct Focus
{
    std::string element; // the focused box's element (row id); empty: none yet
    uint32_t subject = 0;
    uint32_t seq = 0; // the pad's running number for the actions it makes
};

enum class Answer : uint8_t
{
    Done = 0,
    Refused,
};
struct Outcome
{
    Answer answer = Answer::Refused;
    std::string why; // refused: why ("stale: no contact 7")
};
} // namespace h2
