// The LB layer on the pad (plan_050 unit 11; the rules: core\ui\lbmod.h; the maintainer, OW 1232 23a: "holding LB
// becomes the new modifier button which, when held, allows the player to do actions that previously required the action
// wheel (now it'll be LB + a button on the controller)"; its actions on any button and itself movable: OW 2108-2110).
// The modifier is whatever button the live table gives the action wheel, tap or hold (LB held as built; ACE has none: no
// layer). It is the layer's while HUD 2's flight HUD carries the hints (lbmod::ChordSetNow), the pad is the device, the
// ship in flight and no flight modal open (contenders.md 1.3.8-9); else the action wheel's. What the layer's buttons do is a
// table of the layout, run by the one dispatcher (presets.h Input says whose a press is). This file says whether the
// layer runs, what it offers (the hints HUD 2 draws, after the layout's hold time), whether an action can apply now (it does
// nothing else, never the plain bind: 1.3.5), and the shoulders.
// The shoulders (his design, 9 Dec 04:21): the modifier + the button with the missiles on its tap and the torpedoes on its
// hold (RB as built), either order within lbmod::kShoulderSec, are the torpedoes; that button alone, tapped, the missiles;
// held, the cruise disruptor, the torpedoes when none is mounted. No such button, or the layer has binds of its own on it: none.
#pragma once
#include "common.h"
#include "ui/bindings.h"
#include "ui/glyphs.h"
#include "ui/lbmod.h"

#include <istream>
#include <string>

namespace lbpad
{
// Once per frame before the dispatch (controller_flight.cpp ReadPadFrame), with the pad's buttons as the press gate leaves
// them. The partner's press is kept from the dispatch in `down` until lbmod::kShoulderSec has passed without the modifier
// (a tap shorter than that: a frame down, then up), and while both are the torpedoes.
void Update(float dt, bool down[glyphs::kAllCount], const bindings::Layout& layout);
// the layer runs now: its button is no action wheel (the caller opens none)
bool On();
// its table as it runs (lbmod::LayerNow), none of it while the layer does not; Held: its button is down, and which one
const presets::Table& Table();
bool Held(glyphs::Id& modifier);
// Could the action do anything now, by its own needs (lbmod::ActRow)? One rule for a press of either table: the dispatch waits for no hold that could not
// (presets::Input::can), and Begins refuses the press that could not. An action the layer's rows do not know: yes
inline bool MayAct(presets::Action a, const lbmod::Facts& f)
{
    const lbmod::ActRow* r = lbmod::RowOf(a);
    return !r || lbmod::Ready(*r, f);
}
bool CanAct(presets::Action a); // ... with this frame's facts
const lbmod::Facts& FactsNow(); // ... read once a frame, by whoever asks first (the layer, the wheel, or a press where none runs)
// A press in the layer begins: said, and the hints go. False: it cannot apply now, and nothing runs.
bool Begins(presets::Action a);
// The modifier and the partner together: the torpedoes, until the partner comes up
bool Together();
// The modifier's last press did something (either of these): the caller drops that press, its release opens nothing
bool Spent();
// the partner while the layer runs, COUNT none: its hold is the cruise disruptor's, the torpedoes' when none is mounted
glyphs::Id Partner();
bool DisruptorMounted();
// the device switched, the mode changed: the layer drops at once
void Cancel();
// the publish (core\ui\lbmod.h view.offer): the offer this frame; false when the modifier is off
bool Publish(lbmod::Offer& out);
// Debug: lb state
std::string Command(std::istream& in);
} // namespace lbpad
