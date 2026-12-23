// The equipment dealer's hardpoint camera in the game (OW 1747 and 17 Dec 2026 17:54; the setting dock_camera, default on, OW 18 Dec): the room's own
// camera flies to the hardpoint in hand, round the player's ship and never through it (the rules: core\game\dockcam.h) and clear of
// the room's walls (h2_dockroom.h; where the spring's straight way is not clear, a way planned round the ship and flown whole,
// dockcam.h PlanWay: never a still, a fade or a cut; no picture cuts a wall or a floor open: the near plane's box is kept clear,
// dockcam.h Uncut, the last word on every pose written), the item there glows in
// its wire, the one considered for it stands there see-through in its own paint, in place of what is mounted there, and the player
// turns and zooms the view by hand. Whoever shows the dealer says what is in hand, each frame (Feed); a frame that says nothing gives the
// camera back. The dealers' page feeds it (h2_dockdealer.cpp FeedCamera, h2_dockinput.cpp ReadIns: Feed, TakeTriggers, Turning); the test word below
// stands in where no page does.
// What is the game's is read fresh every frame (core\game\roomship.h). Written are the camera's pose, its near plane (the game's, never
// deeper than 0.3 m while the camera is ours, dockcam.h kNearMost: a pad's 10 m one would cut a near hardpoint away; the game's own
// given back with the home pose, and in every other way our hold ends, also while the game's own move runs: h2_dockcam.cpp GiveNear,
// so no later take finds ours as the room's) and, from our update to the room's
// draw, the height of the joint of the one mounted item a considered one stands in for (then put back as it was); the considered item
// is an engine instance of our own, drawn by us.
// GIVEN BACK: the page closes, a window of the game's opens over it, or nothing can be shown: the camera flies home as it came;
// the game flies it itself (opening the dealer, a CHANGE VIEW: its own 2 s move, straight from where the camera is, its view widening,
// its near plane moving; its step re-reads its start each frame, so a pose written to the camera is not the one drawn): in any room
// with the player's ship (the ship and the walls read ahead, before any page) every such move is flown by us through its own fields
// (core\game\roomship.h SteerMove, EndMove): on its own straight way where that cuts nothing open, else on a way round the ship
// (dockcam.h PlanWay), and it lands on its own goal and runs its own end; our hold ending any way, it flies on straight from there in
// its own time (fails open); switched off in it: the same. Switched off in a
// flight: home as well. Put home in one step: another ship in the same room, a fault of ours. Let go at once, nothing written: the
// room gone, a scene, another hand on the camera (only the near plane is put back, where ours is still in it).
#pragma once
#include "game/dockcam.h"

#include <istream>
#include <string>

namespace h2dockcam
{
struct Ask
{
    std::string hardpoint;    // as the ship's file names it (dealers.h Desc::hp), any case; empty: an item with no place (the whole ship)
    unsigned item = 0;        // the considered item (its archetype); what is mounted there gives way to it in the picture; 0 none
    float paint = -1;         // how much of what is in hand shows, 0 .. 1, any frame's own (a breathing: nothing flies for it): the considered
                              // item's own paint, a mounted one's glow. Under 0: as it rests (0.66; 1)
    dockcam::Window window;   // the room freed for the ship, px: the hardpoint stands in its middle
    int notches = 0;          // the wheel's over `window`, up (nearer) positive: the page has it, the wheel has one reader
    bool hand = true;         // false: the player's hand is the page's (its card opened whole scrolls with the right stick): the stick
                              // and the right button turn nothing, a turn under way is let go and the view springs back
};
// The page's, before Update, every frame it has a hardpoint in hand
void Feed(const Ask& a);
// Once a frame from HUD 2's update. The right stick and the right mouse button (pressed over the window) are read here
void Update(float dt, bool pad);
// Over the room just drawn, under the game's interface: the considered item and the wire
void Under(void* device);
// The right mouse button is turning the view: the page leaves it alone
bool Turning();
// The pad's sticks as a docked page reads them (the ship dealer's too: shiptrade_page.cpp): the pad's own state, its dead zone
// taken; out: lx ly rx ry. Not the flight's view of them (views::PadSticks), which hides a stick held from a frame the flight did
// not have the pad: docked, every one (core\press_gate.h)
void Sticks(float out[4]);
// The triggers zoom while the right stick turns the view and are the page's while it rests (the maintainer, 17 Dec 2026 18:48). The
// page calls this once a frame before it acts on them: how far each is pressed (0 where the page's own threshold says it is
// not), and what it may act on comes back. A press stays with who had it when it began, until that trigger is let go
void TakeTriggers(bool pad, float& lt, float& rt);
// HUD 2 leaves, the logic reloads: the camera at home, every engine object of ours freed
void GiveBack();
// `hud2 core cam [status | points | on <hardpoint|-> [item=<nickname>] [paint=<0..1>] [win=<x0>,<y0>,<x1>,<y1>] | off | stick <x> <y> |
// hold <0|1> | blind <0|1> | straight <0|1> | drag <dx> <dy> | wheel <n> | trigger <lt> <rt> | places | things | path [clear]]`: TEST ONLY,
// the page's stand-in (a page that feeds wins over `on`'s ask; the hand's words still count; `straight 1`: the game's moves left to
// fly themselves, the old way, judged the same); the recorder behind `path` runs only under it: a row a frame, stage (3: the game's
// move) dt eye at, the share of the near plane's box the room and the ship cut, the nearest wall, a wall before the aimed point (1),
// the hand's turn tilt zoom, the eye through a wall since the frame before (1), the eye from the ship's middle, the ship's reach toward
// it, the game's move flown by us (1 its own way, 2 round the ship), a view change under way (1), the pose moved since the frame
// before (1; 0 the same to the last bit; 2 that frame not traced), the m between the pose asked of the game's move and the one it then
// had (-1 none asked)
std::string Command(std::istream& in);
} // namespace h2dockcam
