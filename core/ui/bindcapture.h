// FLvibed - the capture of a button for a bind (docs\design\controller.md U33): the pad as it is, read frame by frame, to one
// place of a layout. Pure: the page hands in the raw pad (uikit::Input::Extra) and draws what the state says. The count
// starts only when every button is up and both sticks rest, so the press that opened the capture never binds itself;
// the first button (or stick) to count stops it, and is taken when it is let go, so it does nothing else on the page.
#pragma once
#include "common.h"
#include "ui/uikit.h"

#include <array>

namespace bindcapture
{
enum class Kind : int
{
    Button,   // any of the buttons and triggers
    Stick,    // an axis: either stick
    Throttle, // an axis: either stick, or RT (the two triggers as one lever)
    Any,      // a button, a trigger or a stick (the hand-back: moving a stick gives it too)
};
enum class State : int
{
    Off,
    Settling, // waiting for every button up and both sticks at rest
    Counting, // Left() runs
    Held,     // one counts: Button() says which; waiting for it to be let go
    Taken,    // Button() is the answer
    Ended,    // nothing changed: the time ran out, or the pad went
};
constexpr float kTrigger = 0.5f, kTriggerSec = 0.1f; // a trigger counts once past this for so long (a worn one never binds itself)
constexpr float kStick = 0.6f, kStickSec = 0.2f;     // a stick, the same (the page's own deflection: device_view.cpp Poll)
constexpr float kRest = 0.3f;                        // under this a stick is let go

class Capture
{
  public:
    void Start(Kind kind, float seconds)
    {
        *this = Capture();
        kind_ = kind, left_ = seconds, settle_ = seconds, state_ = State::Settling;
    }
    void Cancel() { *this = Capture(); } // (Esc, a click outside)
    State Now() const { return state_; }
    glyphs::Id Button() const { return btn_; }
    float Left() const { return left_; } // what the page shows; stands still but while Counting

    void Update(float dt, const uikit::Input::PadExtra& pad)
    {
        if (state_ == State::Off || state_ == State::Taken || state_ == State::Ended)
            return;
        if (!pad.connected) // (everything reads up then: never an answer)
        {
            state_ = State::Ended, btn_ = glyphs::COUNT;
            return;
        }
        if (state_ == State::Held)
        {
            if (!Down(pad, btn_, kRest))
                state_ = State::Taken;
            return;
        }
        if (state_ == State::Settling)
        {
            bool rest = true;
            for (int b = 0; b < glyphs::kAllCount; ++b)
                rest = rest && !Down(pad, static_cast<glyphs::Id>(b), kRest);
            if (rest)
                state_ = State::Counting;
            else if ((settle_ -= dt) <= 0) // (a button that never comes up must not hold the page)
                state_ = State::Ended;
            return;
        }
        for (int b = 0; b < glyphs::kAllCount; ++b)
        {
            const glyphs::Id id = static_cast<glyphs::Id>(b);
            if (!Asked(id))
                continue;
            const float need = Stick(id) ? kStickSec : Trigger(id) ? kTriggerSec : 0;
            if (!Down(pad, id, kStick))
            {
                for_[b] = -1;
                continue;
            }
            for_[b] = for_[b] < 0 ? 0 : for_[b] + dt; // (from the frame after it was first seen: one long frame proves nothing)
            if (for_[b] >= need)
            {
                state_ = State::Held, btn_ = id;
                return;
            }
        }
        if ((left_ -= dt) <= 0)
            left_ = 0, state_ = State::Ended;
    }

  private:
    static bool Stick(glyphs::Id b) { return b == glyphs::LS || b == glyphs::RS; }
    static bool Trigger(glyphs::Id b) { return b == glyphs::LT || b == glyphs::RT; }
    bool Asked(glyphs::Id b) const { return kind_ == Kind::Any || (kind_ == Kind::Button ? !Stick(b) : Stick(b) || (kind_ == Kind::Throttle && b == glyphs::RT)); }
    static bool Down(const uikit::Input::PadExtra& p, glyphs::Id b, float stick)
    {
        if (Trigger(b))
            return (b == glyphs::LT ? p.lt : p.rt) > kTrigger;
        if (!Stick(b))
            return p.down[b];
        const float x = b == glyphs::LS ? p.lx : p.rx, y = b == glyphs::LS ? p.ly : p.ry;
        return x * x + y * y > stick * stick;
    }

    State state_ = State::Off;
    Kind kind_ = Kind::Button;
    glyphs::Id btn_ = glyphs::COUNT;
    float left_ = 0, settle_ = 0;
    // seconds each has counted (-1: not down)
    std::array<float, glyphs::kAllCount> for_ = [] {
        std::array<float, glyphs::kAllCount> a{};
        a.fill(-1);
        return a;
    }();
};
} // namespace bindcapture
