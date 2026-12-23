// core\game\screens\offer_model.h (pure; phase 2 NeuroNet U1's first step): the offer dialog's A / B answers against padbases.cpp's
// Screen::Offer code before the move, written out here as Old. A difference is a change of behaviour.
#include "test.h"

#include "../../core/game/screens/offer_model.h"

#include <algorithm>
#include <cstring>
#include <cwchar>

namespace
{
struct Old
{
    const wchar_t *wordA, *wordB;
    const char *clickA, *clickB;
    bool decision;
};
// padbases.cpp Prompts / UpdateWindow (Screen::Offer) before the move.
Old Before(bool accept)
{
    if (!accept)
        return {L"OK", L"CLOSE", "OfferDialogClose2Button", "OfferDialogClose2Button", false};
    return {L"ACCEPT", L"DECLINE", "OfferDialogAcceptButton", "OfferDialogDeclineButton", true};
}
} // namespace

void Test_offer_rules()
{
    for (int i = 0; i < 2; ++i)
    {
        const bool accept = i == 1;
        const Old o = Before(accept);
        const offerscreen::Press a = offerscreen::PressA(accept), b = offerscreen::PressB(accept);
        CHECK(wcscmp(o.wordA, a.word) == 0 && wcscmp(o.wordB, b.word) == 0);
        CHECK(strcmp(o.clickA, a.button) == 0 && strcmp(o.clickB, b.button) == 0);
        CHECK(o.decision == offerscreen::Decision(accept));
    }
    CHECK(offerscreen::PressA(true).answer == offerscreen::Answer::Accept);
    CHECK(offerscreen::PressB(true).answer == offerscreen::Answer::Decline);
    CHECK(offerscreen::PressA(false).answer == offerscreen::Answer::Close && offerscreen::PressB(false).answer == offerscreen::Answer::Close);
}
