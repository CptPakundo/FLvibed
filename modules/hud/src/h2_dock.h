// HUD 2's docked pages in the game (plan_050 unit 13; they stand while HUD 2 does; the TEST verb `hud2 core dock off` keeps them off for a session): the
// commodity market and the equipment dealer from the client's own data (core\game\dealers.h), with no dealer window open,
// handed to the renderer as the description h2_dockfill.h makes of them. A page opens in the place of the dealer's window,
// whatever pressed for that (the room's hotspot by the mouse, the pad, a key: core\host\uihooks.h SetDoor, its row h2_dockfacts.h Spec), and closes by
// its CLOSE, with the room or at a scene; a window of the game's over it (the Neural Net, the pause menu) hides it meanwhile. It
// wears the house of the faction that owns the base, in flight the flown ship's as the flight HUD does (h2_game.h HouseFill).
#pragma once
#include "h2/h2_model.h"
#include "h2/h2_paint.h"
#include "game/render.h" // Image

#include <istream>
#include <string>

namespace h2dock
{
// a page is to stand now: one open, docked, no window of the game's over it and no scene playing
bool Wanted();
// ... as this frame's update found it: it has the pad, the keys and the mouse
bool Shown();
// ... with windows over the middle of the screen (every page but the bar's, whose rooms and people stand at the edges)
bool OverScene();
// The CHAT page stands and shows the line typed in, so no other view of it is drawn (chatline.cpp)
bool Types();
// A window of the Neural Net's is on its way and no page stands yet: the game's window slides out or in (about 0.6 s: opened, or between two
// tabs) and its page comes at the end of it. The page's head - the place, the tabs, the next one lit - stands for that time, and nothing of the
// older look (the maintainer, 20 Dec 2026, OW 2428: "remnants of the old HUD 2 here and there ... These need to go"). Never past 2 s of
// the wall's time and 2 s of the game's, whichever is later, nor past 10 s of the wall's (h2_dock.cpp kSlideMs): then nothing of ours
// stands over the game's window (Owns)
bool Slides();
// The full-screen map as it comes and goes (skin_rules.h MapCome), 0..1 eased: its ground under the game's UI, and the same ground over the
// game's map until its page has come. MapUnseen: the game's own window of it is on its way (its slide, the frame before our page): not drawn
float MapGround();
float MapVeil();
bool MapUnseen();
// The game's full-screen map is our page's to dress, whether that stands yet, stands, or has just gone. False: HUD 2's pages are off or cannot
// draw, or this map's page never came to its first frame: the older map's prompts are the way out then
bool HasMap();
// The picture of what the game drew under a page that closes (skin_rules.h LastPicture): Picture takes it when a close waits for it, after the game's
// UI and before our pages; PictureNow, while it goes with its page: its place (px) and light, null: none
void Picture(void* device);
const render::Image* PictureNow(float (&at)[4], float& light);
// HUD 2's pages are on (the new flight HUD's door, in flight and docked): the older docked look - the strip and card, the room's words
// and plates, the Neural Net windows' older skin and scrim, the older map's words - is never drawn, whatever the frame (a slide's
// timing, a frame between two pages, a fast screen): HUD 2's own take stands, its page, its head, or nothing of ours (the maintainer,
// 21 Dec 2026, OW 2469: "You know we can replace it with our new HUD's take, right?")
bool Owns();
// ... and nothing of ours stands to the player's use: HUD 2's windows cannot draw (stood down, faulted), the room's page given up here
// (closed after its fault: no page until the room is left, Close's barClosed), or no page nor head of ours has stood for longer than a
// slide's bound (10 s; any other case). The game's own room bar, launch and Neural Net buttons stand then, the way out (uiskin
// HideWordIcons); on every other frame they are hidden
bool GaveUp();
// once a frame, from HUD 2's update: the facts when they changed, the presses since the last, what they ask for done
void Update(float dt, bool pad);
// What the hand is on, for who shows it on the ship (the dealers' camera, h2_dockcam.h Ask): its hardpoint and the thing
struct Shown3d
{
    std::string hardpoint; // as the ship's file names it, lower case; "" none (the hold, a thing with no place): the whole ship
    u32 item = 0;          // what would stand there and does not yet (its archetype): drawn pale; 0 none, or it stands there now
    bool placing = false;  // a place is being chosen: `breath` is the phase of what glows in the list (h2_window.h PlacingBreath, 0 .. 1;
    float breath = 0.5f;   // 0.5 where nothing may move), so the pale one breathes with it
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0; // what the folded card leaves free for it, px, as last drawn; empty: the card stands whole
    int notches = 0;       // the wheel over that this frame, up (nearer) positive: the page has it and does nothing with it
};
// False: no page, or nothing with a place in hand. `t`: the model's clock (Given::t); `moves`: the HUD may move
bool HandOnShip(double t, bool moves, Shown3d& out);
// The page's windows and its house into `m` (its given filled: scene, size, clock). False: none, nothing of `m` is changed
bool Fill(h2::Model& m, bool pad, int family);
// The page drawn, in the docked overlay's place. `fill`: the host's fill of `m` this frame (h2_reads.h CoreFrame, which calls
// Fill above). False: not drawn (`why`), the old overlay stays
bool Pass(void* device, void (*fill)(), h2::Model& m, std::string& why);
// The game's ship dealer window stands and its page is drawn here: the older page over it (basepage.cpp) draws nothing. False where HUD 2
// cannot draw it, or did not come to a first frame over this window: that page draws as before
bool TakesShips();
// The page over the game's nav map stands: the marks under its panels are drawn before it (navskin.h DrawCanvas, clear of MapPanels), a press
// on a panel is not the map's (OnMapCard), and the wheel off the panels is the map's (MapNotches: this frame's, up positive, taken by the ask)
bool OverMap();
// The page stands in flight and the game runs on behind it (nothing pauses it: a server's, nn_pause off, the autopilot flying): its grounds,
// the map's full-screen one too, hide no more than h2::kRunsOnGround of the game (OW 2455). Read each frame from Update's pause rule
bool RunsOn();
bool OnMapCard(float x, float y);
// The mouse is on one of the page's own panels, as last read: what stands under it is said there
bool OnPanel();
// A talk in the bar begins: its page still stands and names the person, the game has let go of its hover (h2_dockhand.h BarHand::Talks)
bool TalkBegins();
int MapNotches();
int MapPanels(float (*out)[4], int max); // x0, y0, x1, y1, px
// The pad's frame while it is shown (core\ui\views.h PagePad): the buttons that are the page's
unsigned PagePad(unsigned pressed, unsigned held);
// A raw key: true: it was the page's, the game never sees it
bool Key(int vk, bool down);
// The page closed, the dealers' windows the game's own again (until the next Update)
void GiveBack();
// `hud2 core dock [status | on | off | filter <0..3> | row <theirs|yours> <n> | where <part> <at> <index> | find <side> <id> |
// wheel <notches>]` (the last three a check's mouse): TEST ONLY. The pages stand with HUD 2 by themselves (Update); `off`
// keeps them off for the session, `on` gives them back (with the classic HUD there is none either way: hud2.cpp DockStands)
std::string Command(std::istream& in);
} // namespace h2dock
