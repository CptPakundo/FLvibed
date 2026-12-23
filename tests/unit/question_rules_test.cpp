// How the player answers the game's boxes (core\game\screens\question_rules.h), the one rule HUD 2's box and the pad on the game's own box ask.
// 23 Dec 2026: on the classic HUD the main menu's EXIT GAME? knew no B, and its focus had no rule at all. Which text is which box, and HUD 2's
// words for each: h2_gamefill_test.cpp.
#include "game/screens/question_rules.h"

#include "test.h"

using namespace questionrules;

void Test_question_rules()
{
    for (int i = 0; i < kBoxes; ++i)
        CHECK(kRows[i].box == i);
    // every box of two answers: B is the last one, whatever its text or its language says, and the focus never starts where something is lost
    const std::vector<const char*> yesNo = {"yes", "no"};
    for (const int box : {kQuit, kDelete, kOverwrite, kLeave, kAsks, kExitMenu, kExitGame, kExits})
    {
        const Hands h = HandsOf(box, yesNo);
        CHECK(h.esc == 1 && h.first == (box == kExitMenu ? 0 : 1)); // (from the main menu nothing is at risk: EXIT)
    }
    CHECK(HandsOf(kPrompt, {"lan", "internet", "x"}).first == 0 && HandsOf(kPrompt, {"lan", "internet", "x"}).esc == 2);
    CHECK(HandsOf(kError, {"ok"}).first == 0 && HandsOf(kError, {"ok"}).esc == 0); // (one answer: A and B both)
    CHECK(HandsOf(kWait, {}).first == -1 && HandsOf(kWait, {}).esc == -1);
    const std::vector<const char*> offer = {offerscreen::kAcceptButton, offerscreen::kDeclineButton};
    CHECK(HandsOf(kOffer, offer).first == 0 && HandsOf(kOffer, offer).esc == 1);
    // over a flight, each answer by a pad button of its own: nothing final by B while the box can wait (it was NO beside LATER), none of them out of reach
    const auto is = [](const PadHands& h, int a, int b, int x) { return h.a == a && h.b == b && h.x == x; };
    CHECK(is(PadHandsOf(kMission, {"MMYesButton", "MMNoButton", "MMLaterButton"}), 0, 2, 1));
    CHECK(is(PadHandsOf(kMission, {"MMYesButton", "MMNoButton"}), 0, 1, -1) && is(PadHandsOf(kMission, {"MMYesButton", "MMLaterButton"}), 0, 1, -1));
    CHECK(is(PadHandsOf(kDemand, {"DropCargoButton", "DCCancelButton"}), 0, 1, -1));
    CHECK(is(PadHandsOf(kMission, {"MMOkButton"}), 0, 0, -1) && is(PadHandsOf(kMission, {}), -1, -1, -1));
}