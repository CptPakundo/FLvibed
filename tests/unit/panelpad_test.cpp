// Whose a pad button is under an open panel (core\ui\panelpad.h). 23 Dec 2026: with the weapon groups' editor open the D-pad's right
// dropped a mine beside the ship, and RT, LT, X, Y reached the flight too.
#include "ui/panelpad.h"

#include "test.h"

using panelpad::Owns;
using panelpad::Under;
using presets::Action;

void Test_panelpad()
{
    // under no panel does a press fire a launcher, drop anything or use a supply, whatever button a layout has it on
    static constexpr Action kSpends[] = {Action::Missile, Action::Torpedo, Action::CruiseDisruptor, Action::Mine, Action::Cm, Action::Nanobot, Action::Battery};
    for (const Action a : kSpends)
        for (int b = 0; b < glyphs::kAllCount; ++b)
            for (const auto slot : {&presets::Binding::tap, &presets::Binding::hold, &presets::Binding::dbl})
                for (const Under u : {Under::Flying, Under::Fighting})
                {
                    presets::Table t;
                    t.b[b].*slot = a;
                    CHECK(Owns(static_cast<glyphs::Id>(b), t, u));
                }
    for (const int preset : {presets::FREELANCER, presets::ACE})
        for (const int groups : {0, 1, 2})
        {
            const presets::Table t = presets::Effective(preset, groups);
            for (const glyphs::Id b : {glyphs::A, glyphs::B, glyphs::X, glyphs::Y, glyphs::LB, glyphs::RB, glyphs::DU, glyphs::DD, glyphs::DL, glyphs::DR})
                CHECK(Owns(b, t, Under::Flying) && Owns(b, t, Under::Fighting));
            CHECK(Owns(glyphs::L3, t, Under::Flying) && Owns(glyphs::R3, t, Under::Flying)); // (with two fire groups L3 is the boost: under a fight's panel it goes on)
            for (const glyphs::Id b : {glyphs::LS, glyphs::RS, glyphs::MENU, glyphs::VIEW}) // the ship is flown on, and the ways out stay
                CHECK(!Owns(b, t, Under::Flying) && !Owns(b, t, Under::Fighting));
        }
    // the triggers: guns and boost go on where a fight does, not in the editor of the guns
    const presets::Table f = presets::Effective(presets::FREELANCER, 1);
    for (const glyphs::Id b : {glyphs::LT, glyphs::RT})
        CHECK(Owns(b, f, Under::Flying) && !Owns(b, f, Under::Fighting));
    for (const Action a : {Action::RollLeft, Action::RollRight}) // a roll is flying, on a button that is no menu's
    {
        presets::Table r;
        r.b[glyphs::RP1].hold = a;
        CHECK(!Owns(glyphs::RP1, r, Under::Flying) && !Owns(glyphs::RP1, r, Under::Fighting));
    }
    // a throttle on a trigger is flying; a button with nothing on it is nobody's
    presets::Table t;
    t.b[glyphs::RT].tap = Action::Throttle;
    CHECK(!Owns(glyphs::RT, t, Under::Flying) && !Owns(glyphs::RP1, t, Under::Flying));
    t.b[glyphs::RT].hold = Action::Afterburner; // (... with the boost at full pull: the pull stays the throttle's, LeverPulls)
    CHECK(Owns(glyphs::RT, t, Under::Flying) && !Owns(glyphs::RT, t, Under::Fighting));
}