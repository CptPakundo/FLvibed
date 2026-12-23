// Every box of the game's that asks or says something, drawn by HUD 2 (docs\design\hud2_skin.md 6.2): the game's box stands, asks and
// answers as ever, out of sight (pages\page.h Park::Sight), and the window kit's pop-up stands for it. What each box says and where its
// focus starts is one row (h2_askfill.h kRows); this is its game side: which box stands, its words, its answers given by the game's own
// buttons. In flight, docked and in the menus, whichever pass draws HUD 2 there (hud2.cpp CorePass, DockPass, SubsPass). Fails
// closed: while HUD 2 cannot draw it - the HUD hidden, its frame down, the box's words not read, or
// asked for and not drawn (kMissS) - the game's own box is seen again and answers by itself.
#pragma once
#include "h2/h2_model.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace h2ask
{
// A box stands out of sight that this frame has to draw
bool Due();
// ... or one stands that is the game's own to show (not taken, or given back): it has the presses, by the controller and the game
bool Left();
// The cargo demand stands, drawn by HUD 2 or by the game
bool Demand();
// The frame about to be drawn: the box that stands now put into `m` after its other windows, or taken out of it
void Frame(h2::Model& m, bool pad);
// ... and drawn: what of it stands on the screen (h2_game.h WindowBox). `hot`: over a flight that runs on, its answers' click boxes are the
// game's own (hud2_click.h), so a press on one fires no gun
void Drawn(bool hot);
// Each frame: the pad and the mouse on it
void Update(float dt, bool pad);
// Its plate stands on the screen with its answers on it; on its first two frames too, so the pad's prompt bar does not show for them
bool Stands();
// ... drawn, and its click box is the skin's (skinchip.h), not the flight HUD's
bool Holds();
// ... what it takes of the screen (px): its plate, or all of it where nothing runs on under it; false: it does not stand
bool Plate(float rect[4]);
// The mouse is on it: the arrow shows there, not the flight's crosshair (hud2.cpp Render, skinover.cpp)
bool Over(float x, float y);
// The answer `i` (the first at the left) clicked: a press of the game's own button. False: none stands, it came only now or under a held
// button (h2_ask.cpp Give: the one rule of every way in), or its button is not shown
bool Click(int i);
// The controller's A, B and X (of three answers: h2_askfill.h Third, the story's LATER) pressed this frame, handed in while HUD 2 stands for a box (drawn yet or not, for kMissS), so no press of the
// pad's goes past Give to a box nobody saw. Whose the pad is then: core\ui\views.h QuestionPad; none for a box left to the game
int Pad(bool accept, bool back, bool third);
// A raw key: the arrows, Enter, Esc. True: it was the box's, the game never sees it
bool Key(int vk, bool down);
// ---- a question of FLvibed's own, in the same box with the same presses: no window of the game's stands for it. One at a time; a box of
// the game's that opens over it is answered first, then it stands again. It is answered once: that answer's `does` runs (null: nothing),
// after the question is gone, so it may ask the next. One HUD 2 does not draw in kMissS is answered as Esc would (fails closed),
// but one with a single answer, which only tells something, is not read then (h2_askfill.h EscAnswersUndrawn)
struct Choice
{
    std::wstring word; // a verb, in capitals
    std::function<void()> does;
};
struct Own
{
    std::string id;              // the asker's name for it
    std::wstring title, line;    // one line each; "" no second one
    std::vector<Choice> answers; // the first at the left, at most four (h2_askfill.h kAnswersMost)
    int first = -1, esc = -1;    // the one the focus starts on, the one Esc and B give; -1 the last (CANCEL)
    bool risk = false;           // something can be lost: the amber line
    float seconds = 0;           // it waits so long, counted on the box, then Esc's answer is given; 0 for ever
    // how many: `most` over 1 shows the number (`manyWord` "QUANTITY", `ofWord` "OF") with its meter; up and down, + and -, the wheel change
    // it between 1 and `most`, left and right move the focus. The answer's `does` reads it
    std::shared_ptr<int> many;
    int most = 0;
    std::wstring manyWord, ofWord;
};
// False: not asked - HUD 2 cannot draw one now, another of ours stands, or no answer is given with it
bool Ask(Own q);
// The wheel turned over the page a question stands on, by `down` notches towards the player: its number (Own::many)
void Turn(int down);
// The asker's page closed under it: gone, no answer given
void Withdraw(const std::string& id);
// One of ours has the presses ("" any): what stands under it keeps its own pad claim
bool OwnStands(const std::string& id = "");
// The on-screen keyboard is open over the box's field (a server's password): it has the pad, as over a menu's own field
bool Typing();
// What lies under a question, with its own reader of the buttons: nothing is its own while one stands or comes up over it, nor on the frame
// one was answered and the two after (the press that did it, read by the question first, reaches the page a frame later through the
// controller), and what was held then only once it was let go
inline bool Asks() { return Stands() || OwnStands(); }
struct Under
{
    static constexpr int kLate = 3;
    int late = 0;
    uint32_t held = 0; // of these bits none is the page's yet
    // `now`: the buttons held. False: the frame's input is the question's
    bool Free(bool asks, uint32_t now)
    {
        const bool mine = !asks && late == 0;
        late = asks ? kLate : mine ? 0 : late - 1, held = mine ? held & now : now;
        return mine;
    }
};
// What stands, for the test surface (`uiskin ask`); `test` (TEST ONLY): nodraw = HUD 2 can draw no box, undrawn = it can and draws none,
// draw = as it is
std::string Status(const std::string& test = "");
} // namespace h2ask
