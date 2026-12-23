// FLvibed - the mission message box's answers, pure (phase 2 NeuroNet U2a: the game's NeuroNetMissionMessage, exe::VtMissionMessage,
// docs\game\menus.md). One box serves the story's popups (pub::Player::PopUpDialog: OK, or YES / NO / LATER; M01's tutorial
// boxes are OK alone) and a cargo demand's drop-cargo form (DROP CARGO / CANCEL). What the player can answer is told by the buttons
// it shows; every answer is a click on the game's own button, whose handler (0x48AF30) ends in the server's PopUpDialog (IServer
// vt+0x128, never called directly) and clears UiBusy. Used by the pad (modules\controller\src\impl\padmenus.cpp Screen::Popup) and by
// HUD 2's question box (modules\hud\src\h2_ask.cpp). No game include: tests\unit\missionbox_rules_test.cpp holds it against the code
// before the move. The drop-cargo form's reads (Drop, below; U2b) are filled by missionbox_screen.cpp.
#pragma once

#include <cstring>
#include <string>

namespace missionbox
{
// The box's answer buttons (their names in the game's window), one bit each in a "shown" mask.
enum Button : int
{
    Ok,
    Yes,
    No,
    Later,
    DropCargo,
    DropCancel,
    kButtons,
};
constexpr const char* kButtonName[kButtons] = {"MMOkButton", "MMYesButton", "MMNoButton", "MMLaterButton", "DropCargoButton", "DCCancelButton"};
// ... and the pad's prompt of each on the classic HUD. (Which button of the pad gives which: question_rules.h PadHandsOf)
constexpr const wchar_t* kButtonWord[kButtons] = {L"OK", L"YES", L"NO", L"LATER", L"DROP CARGO", L"CANCEL"};
constexpr unsigned Bit(Button b) { return 1u << b; }
// The button's name, null for -1.
constexpr const char* Name(int b) { return b >= 0 && b < kButtons ? kButtonName[b] : nullptr; }

// The game's bug fix (core\host\fixes.cpp, exe::MissionMessageBuild; docs\game\menus.md "The mission message box's stale
// buttons"): the box (0x36C bytes, made fresh for every box by 0x48B1C0) never clears its control fields +0x330..+0x35F; the
// builder (0x48A4C0) writes only the controls this box has, and the button handler (0x48AF30) compares the pressed control with
// +0x340 DROP CARGO, +0x348 CANCEL, +0x350 YES, +0x354 NO, +0x358 LATER, then +0x330 / +0x35C OK, first match wins. A field left
// from the heap block's last box can equal this box's OK: OK then answers YES (or jettisons, or closes unsent). Zeroed before the
// builder runs, every field is 0 unless this box made its control. +0x360 (the box's mode) is the builder's first write, kept out.
constexpr unsigned kControlsFirst = 0x330, kControlsEnd = 0x360;
// The handler's order (0x48AF30, read 17 Nov 2026): the field offset whose control matches first, 0 none. The test holds the fix
// against it.
constexpr unsigned kHandlerOrder[] = {0x340, 0x348, 0x350, 0x354, 0x358, 0x330, 0x35C};
inline void ClearControls(unsigned char* box) { std::memset(box + kControlsFirst, 0, kControlsEnd - kControlsFirst); }

// The drop-cargo form's reads (a cargo demand: missionboxscreen::ReadDrop), as the game's box holds them; drawn by
// HUD 2's question box (modules\hud\src\h2_ask.cpp). The box closes by itself kDropSeconds after it opened: its update (0x48ADF0) adds each
// frame's time to the float at +kDropElapsedAt and closes past 20.0, as CANCEL does (it sends nothing; the ship gone, out of reach or
// turned enemy puts 20 there at once).
constexpr float kDropSeconds = 20.0f;
constexpr unsigned kDropElapsedAt = 0x364;
struct Drop
{
    float elapsed = -1;                  // the seconds it has stood (below 0: not read)
    std::wstring text;                   // the demand ("Hand over your Nanobots(15) or I'll open fire!")
    std::wstring title;                  // the demanding ship's name ("" none)
    std::wstring acceptText, cancelText; // the buttons' own words (DROP CARGO, CANCEL)
};
} // namespace missionbox
