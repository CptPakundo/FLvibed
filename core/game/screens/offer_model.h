// FLvibed - the bar's offer dialog's answers, pure (the game's ScriptSequence_OfferDialog, exe::VtOfferDialog, docs\game\ui.md "Screens:
// the NeuroNet text"). One dialog serves five modes (the setter exe::OfferDialogSet: 0 a mission, 1 a bribe, 2 a rumour, 3 an info, 4 an
// info's answer); what the player can answer is told by the buttons it shows: ACCEPT and DECLINE (a mission, a bribe, an info) or CLOSE
// alone (a rumour, an info's answer). The pad's one rule for it: where HUD 2 draws it as one of its question boxes (modules\hud\src\h2_ask.cpp,
// h2_askfill.h Offers) and where the game's own dialog is seen (modules\controller\src\impl\padbases.cpp Screen::Offer). No game include:
// tests\unit\offer_rules_test.cpp holds it.
#pragma once
#include <string>

namespace offerscreen
{
// The dialog's answer buttons (their names in the game's window).
constexpr const char* kAcceptButton = "OfferDialogAcceptButton";
constexpr const char* kDeclineButton = "OfferDialogDeclineButton";
constexpr const char* kCloseButton = "OfferDialogClose2Button"; // (the rumour's and the info answer's CLOSE; the X is OfferDialogCloseButton)

enum class Answer : int
{
    Accept,
    Decline,
    Close,
};

// What a press answers: with ACCEPT shown A accepts and B declines (a decision); without it both close.
struct Press
{
    Answer answer;
    const char* button;   // the game's button the press clicks
    const wchar_t* word;  // the prompt's word
};
constexpr Press PressA(bool acceptShown)
{
    return acceptShown ? Press{Answer::Accept, kAcceptButton, L"ACCEPT"} : Press{Answer::Close, kCloseButton, L"OK"};
}
constexpr Press PressB(bool acceptShown)
{
    return acceptShown ? Press{Answer::Decline, kDeclineButton, L"DECLINE"} : Press{Answer::Close, kCloseButton, L"CLOSE"};
}
// A decision stands (the prompt bar marks it so) while ACCEPT is shown.
constexpr bool Decision(bool acceptShown) { return acceptShown; }

// Who makes the offer: the room character talking to the player (a story person's card may name no faction).
struct Giver
{
    std::wstring faction, name; // as the game's name card says them; "" none read
    int attitude = -2;          // -1 hostile, 0 neutral, 1 friendly, -2 unknown
};
} // namespace offerscreen
