// FLvibed - the game's boxes that ask or say something, how the player answers them, pure: one row a box (kRows) - which it is, the answer
// the focus starts on and the one that changes nothing (Esc, the pad's B). One rule for both HUDs: HUD 2's own box (modules\hud\src\
// h2_askfill.h, its words and its look) and the game's own box with the pad (modules\controller\src\impl\padmenus.cpp). A new kind of box
// is one row here; what a class of the game's calls its controls is one row in dialog_screen.cpp. tests\unit\h2_gamefill_test.cpp
#pragma once
#include "offer_model.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace questionrules
{
enum Box : int
{
    kQuit,      // NN_Confirm, the game's text 1883
    kDelete,    // ... 1884, with the save's name
    kOverwrite, // ... 1798
    kLeave,     // ... 1899, multiplayer's pause menu
    kAsks,      // any other of NN_Confirm (the map's abort, a mod's): the game's own words
    kExitMenu,  // NN_Exit, text 1830, from the main menu
    kExitGame,  // ... in a game (Alt-F4): the same box, told by the screen behind it
    kExits,     // any other text of it
    kPassword,  // NN_Prompt with its field: a locked server's password (the game's one box to type in, 0x473F70 from 0x5721A8 alone)
    kPrompt,    // ... LAN or INTERNET and its X
    kError,     // NN_Error
    kWait,      // the "please wait" box: no button, its words name Esc, which stays the game's
    kMission,   // the mission message box: OK, or YES, NO, LATER
    kDemand,    // ... in its drop-cargo form
    kOffer,     // the bar's offer dialog: a mission, a bribe, an info (ACCEPT, DECLINE), a rumour, an info's answer (CLOSE)
    kBoxes,
    kOwn = kBoxes // a question of FLvibed's own (h2_ask.h Own): no box of the game's, so no row below
};
constexpr int kLast = -1, kOfferRule = -2; // the last answer it shows; the one offer_model.h's PressA and PressB name
enum When : int
{
    kEver = 0,
    kInMenu,   // the main menu stands behind it
    kWithField // it has a field to type in
};
struct BoxRow
{
    int box;
    const char* family;  // its window's (core\ui\winplates.cpp kFamilies); of a family's rows the first that fits
    const wchar_t* text; // the game's text it is told by, "%s" in it a save's name (the box keeps no question id; a text that is
                         // not the English one - a mod, another language - is the family's last row); null: any
    int when;
    int first;           // the focus starts on the answer that loses nothing
    int esc;             // Esc and B: the one that changes nothing
};
inline constexpr BoxRow kRows[kBoxes] = {
    {kQuit, "confirm", L"QUIT TO MAIN MENU", kEver, 1, 1},
    {kDelete, "confirm", L"ARE YOU SURE YOU WANT TO DELETE %s?", kEver, 1, 1},
    {kOverwrite, "confirm", L"Do you want to overwrite the existing savegame?", kEver, 1, 1},
    {kLeave, "confirm", L"Do you want to leave this server and choose another?", kEver, 1, 1},
    {kAsks, "confirm", nullptr, kEver, kLast, kLast},
    {kExitMenu, "exit", L"EXIT GAME?", kInMenu, 0, 1}, // (nothing is at risk)
    {kExitGame, "exit", L"EXIT GAME?", kEver, 1, 1},
    {kExits, "exit", nullptr, kEver, kLast, kLast},
    {kPassword, "prompt", nullptr, kWithField, 0, 1},
    {kPrompt, "prompt", nullptr, kEver, 0, kLast},
    {kError, "error", nullptr, kEver, kLast, kLast},
    {kWait, "netop", nullptr, kEver, kLast, kLast},
    {kMission, "popup", nullptr, kEver, kLast, kLast},
    {kDemand, "popup.drop", nullptr, kEver, kLast, kLast}, // (the maintainer, 19 Dec 2026: "Enter cancels")
    {kOffer, "offer", nullptr, kEver, kOfferRule, kOfferRule}, // (the player came to be asked)
};
inline const BoxRow& RowOf(int box) { return kRows[std::clamp(box, 0, kBoxes - 1)]; }

// Which row the box of this family is, by its text and what stands with it; -1 none. `name` takes the save's name out of a text that has one
inline int BoxOf(const std::string& family, const std::wstring& text, bool field, bool menuBehind, std::wstring* name = nullptr)
{
    for (const BoxRow& b : kRows)
    {
        if (family != b.family || (b.when == kInMenu && !menuBehind) || (b.when == kWithField && !field))
            continue;
        if (!b.text)
            return b.box;
        const std::wstring_view is = b.text;
        const size_t at = is.find(L"%s"), tail = at == std::wstring_view::npos ? 0 : is.size() - at - 2;
        if (at == std::wstring_view::npos ? text == is
                                          : text.size() > is.size() - 2 && text.compare(0, at, is.substr(0, at)) == 0 && text.compare(text.size() - tail, tail, is.substr(at + 2)) == 0)
        {
            if (name && at != std::wstring_view::npos)
                *name = text.substr(at, text.size() - at - tail);
            return b.box;
        }
    }
    return -1;
}

// The answers' places among the buttons it shows, in the order they stand: the focus's first and the one that changes nothing; -1 it shows none
struct Hands
{
    int first = -1, esc = -1;
};
inline Hands HandsOf(int box, const std::vector<const char*>& buttons)
{
    const int n = static_cast<int>(buttons.size());
    const auto button = [&](const char* id) {
        const auto a = std::find_if(buttons.begin(), buttons.end(), [&](const char* o) { return !strcmp(o, id); });
        return a == buttons.end() ? -1 : static_cast<int>(a - buttons.begin());
    };
    const auto at = [&](int i, const offerscreen::Press& offer) {
        const int by = i == kOfferRule ? button(offer.button) : -1;
        return !n ? -1 : by >= 0 ? by : i < 0 ? n - 1 : std::min(i, n - 1);
    };
    const bool accept = button(offerscreen::kAcceptButton) >= 0;
    return {at(RowOf(box).first, offerscreen::PressA(accept)), at(RowOf(box).esc, offerscreen::PressB(accept))};
}
// Of three answers the one between, X's wherever the hand is (KEEP, REVERT, CANCEL: A, X, B); -1: the box has no such one
inline int Third(size_t answers, int esc) { return answers == 3 && esc == 2 ? 1 : -1; }
// Over a flight that runs on (kMission, kDemand) the D-pad is the ship's, so no focus moves and each answer has a pad button of its own: A the
// first (OK, YES, DROP CARGO), B the one that changes nothing (LATER where there is one, CANCEL), X the one between (NO). One answer: A and B
struct PadHands
{
    int a = -1, b = -1, x = -1;
};
inline PadHands PadHandsOf(int box, const std::vector<const char*>& buttons)
{
    const int b = HandsOf(box, buttons).esc;
    return {buttons.empty() ? -1 : 0, b, Third(buttons.size(), b)};
}
} // namespace questionrules