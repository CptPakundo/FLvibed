# The docked windows as HUD 2 pages

Every docked window is a page of HUD 2 (`modules\hud\src\h2_dock*`): the room with its bar and its people, the commodity, equipment and ship dealers, repair, BEST PRICES, JOB BOARD and NEWS, the Neural Net's pages (`neuronet.md`), the map (`map.md`). What was asked for: "Decisions" below.

**The older pages** (`modules\hud\src\basepage.*`, `pages\dealers\`, `nnpage.*`; the room words of `nnstrip::DrawRoom`) stand only where HUD 2's own cannot be drawn: an opaque page
with the game's window off the screen doing the work. `base_pages` 0 (default 1; row in `core\ui\hud_rows.h`) turns them off: the game's windows with the skin. Every read fails closed to that.
## HUD 2's own docked pages: how they are built

- A page stands in the place of a game window that never opens. The doors: the one call each window opens through, hooked
  (`core\host\uihooks.cpp` kDoorRows). Every function the window had, by the game's own call; what copies a game rule is listed in
  `docs\STOPGAPS.md`. One reader of the texture files (`core\game\utf.h`).
- Sizes (OW:2117, 2153, 2172): the text is the flight HUD's table; every page's panels are sized by what they hold, one rule for all (the
  sizing rule, `h2\h2_window.h` WinPaneBy; the pages' panes as data, `h2_dockfacts.h`). Width from characters of the face, height from
  the lines of the content's usual range, counted once when the page's facts are first known (`Facts::listed`): no row, filter or tab moves
  a panel. A list is never shorter than what stands beside it, the group stands in the middle (OW:2163), too long scrolls; on a small
  screen the numbers give way first, then lines of text, then rows. The LOG's panes name a second arrangement (`WinBroad`), its place card
  beside the entry, where the screen holds it.
- A tab row of words alone (JOB BOARD / NEWS, MISSION / LOG, the standings) is its list's head: the title's size, one line. The NEWS's
  ticker is the last line of the story's card. A refused job's card keeps the job's words and terms under the refusal.
- The trader's BEST PRICES (right stick click, I; the lead's form, 19 Dec 2026, not yet the maintainer's word): the bases known to the
  player for the good in hand, the dealer's or yours, in the place of the list the hand is not on, so it follows the walk and no panel moves for it: who pays most
  and where it is cheapest to buy first, the rest by price, what the two bring each and for a full hold at its foot. The right stick and
  the wheel walk it. The rule of its rows is the game's trade route window's (`docs\game\bases.md` NN_CommodityByBase).
- The JOB BOARD and the NEWS are two tabs of one list where the room has both doors (LB / RB, a click; OW 2251-2256), each with its count.
  A job's row: its kind and difficulty, then who asks and where (the system without its word "System").
- The ship dealer's class stands before the refusal on every row of its list, or on none (`WinRow::lead`).
- A row never cuts a name, nor a carted thing's place: that row alone takes a line more (`h2_winkit.h` RowsSay).
- On a narrow or low screen a pane gives up what it names (`WinPane`: least, leastW, ofLeast, heading): the ship dealer keeps its three columns with
  all nine numbers and the ship's words down to 800x600 Large, its ship's room narrower; a dealer's middle card gives width before the lists.
- Nothing is held to buy or accept (OW:2358): the press asks in the question box, CONFIRM or CANCEL (`h2_ask.h` Own, `pagerun.h` Asks).
- Health is said one way (`h2_dockfill_shared.h` HealthCell): the number and a bar, on the repair page's rows and on a damaged thing's at the
  equipment dealer's. The repair page has the dealer's card beside its list; the hull's is the ship's, its armour when whole.

## Facts learned

The windows' own facts are in `docs\game\bases.md` "The docked pages". What the design stands on beside them:

- HD Edition's base infocards already list ships and commodities: INFO adds what the card lacks.
- Locked goods (issue 56, Manhattan): the dealer lists them after the goods the player may buy, not hidden. ErrorHelp names the need but never the player's own value, and another reason comes first (a ship with no free hardpoint shows that one for a level-locked gun): the card adds "NEEDS ... · YOU: ..." under it.
- The room's words cover the art and do not hide it: `+0x84` on the room buttons is unsafe, the buttons are made anew per room (a kept entry would write to freed memory on restore). So no game write at all, and the classic HUD needs no restore.
- Clicks come through the click box (`FLvibedHud2Hot`, top level; over the NavBar in the game's hit test), which rides on the room standing (docked, no modal or scene, its words read: `nnstrip.cpp` g_roomStands), not on the words fitting. A real mouse is not tried.
- A room's word is its hotspot's label; an action's is the game's hint (`baseinfo::HintText`), read once per label.
- The current room is `winplates::CurrentRoomKey` from `baseinfo::RoomKey`: the client's location controller first (`docs\game\README.md` "The current room"), the in-process server's answer where it has none.
- Not tried: a real mouse and pad, a server, a mod's room with more words than the bar holds, a final stage where the player cannot pay or items do not fit.
## Decisions
The maintainer's standing decisions on the docked pages (the latest word wins).

- The docked windows become HUD 2 pages at the space HUD's level, every vanilla function kept, keyboard and mouse and pad
  alike; the order: empty hardpoints and compare, more on INFO, then the rooms (7 Nov 2026, for 0.4.5).
- Dealers are built on the inventory page; news and the job board in line with it without blocking out the room; the bar
  refined (7 Nov 2026).
- The game's item images in every row and in the dealer's middle ("text only can be a bit opaque") (7 Nov 2026).
- The game's own windows keep doing the work off screen; the page only presents and drives them.
- One rule for every list's entries, on every page, menu and question box (OW 2348; `h2_winparts.cpp` `WinPlateOf`,
  `looks\windows.tsv` `cell_*`, `hand_*`; held by `tools\bench\flight\plates.cpp`): each its own plate, in whole pixels: a dark gap of
  4 px of a 1080 screen (2 at least), an edge of 1.3 (1 at least) at 3 to 1 against it, the ground 1.25 to 1, letters clear of the edge.
  The one in hand (OW 2823, `h2_winkit.h` `InHand`, menus and the pad's keys too): its neighbours' ground, a gold edge, gold light round it and inward from it (C2, OW 2858), a gold name, a bar at its left; a word with a colour of its own keeps it. No room: fewer rows, never smaller gaps. The LOG's entries stand whole, in up to three lines.
- The dealers' page on the new HUD (`modules\hud\src\h2\h2_window.h`): a picked entry's corner filled, an empty hardpoint a socket that says what fits it, the action and its price large at the middle
  panel's foot, your credits and what is left over them; VS on the compared gun, an arrow for better or worse; then the
  other docked screens. The list in hand grows by 10 percent, the other shrinks and dims, mildly (17 Dec 2026).
  The motion costs up to 1.5 ms a frame for 0.18 s at each change of side (measured on the bench).
- The player chooses where a thing goes (OW 2014, 2015, 2024, 2025; `h2_dockplace.h`, `h2_dockhand.h`). A (ADD TO CART; your
  own: MOVE) opens SELECT HARDPOINT in YOUR SHIP's place: the hardpoints that take it, named by where they stand, then the hold;
  walked as any list; A, Enter or a click on the one in hand confirms, B, Esc or a click beside leaves. The hand starts where the
  game would mount it, a mounted thing's on the hold. What stood there goes to the hold; no room for it: greyed, with why. One free
  hardpoint opens it too. X is SELL, in the cart REMOVE; Y, CHECKOUT, asks once. Ruled out: a button stepping through hardpoints,
  a pop-up or panel for the mode, hold or double-tap shortcuts.
- What is being placed breathes in its list: a soft fill, 2.4 s, never dark, still with motion reduced (`h2_window.h` `PlacingBreath`,
  one phase, also for the gun on the ship).
- For a thing with a place on the ship the middle panel folds and the ship shows in full light (OW 2003); RS click, I or a click on
  it opens it until the hand moves on. One height for every thing.
