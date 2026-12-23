# Base and NeuroNet windows: control names, window art and readers

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *Base windows and NeuroNet windows: control names*: Mission offer · Job board · News · Commodity trader / equipment dealer · Two rungs of Agency FB can differ in weight, not only size · The game's text size is its font's, and can change live · Ship dealer · NeuroNet windows docked · Nav map · The nav map's zoom and its mouse · The nav map's selection · What the map's buttons and lanes say · The map's camera · Physical input and flight · The nav map's labels and records · The pad's HUD hit suppression and the NeuroNet windows · Control placement, the frame transform · The game's hover out of focus · Room character hover
- *Extended HUD 2: window art and events*: Two families of window art · Text colour · The NavBar re-shows its frame / tab every frame · Hit boxes vs drawn frames · Learning that windows opened / closed without polling · The open slide and +0x84
- *Extended HUD 2 readers*: The strip's values · Hint IDS · A pending purchase · Gun archetypes · The ship dealer · A dealer's two scroll bars · The ship dealer's final stage · Room characters' name card · The ToolTip's re-placement by the hover code, and moving it · A list row's "selected" flag · Player Status' faction names are not coloured through +0x348 · The front-end load screen's controls have no projected... · Attitude by the card's faction line · Job board · Read from the window work of 6 Nov 2026 · A text control's lines are drawn from one point · Text controls have no extents
- *Where each window is made (the doors)*: 0x59DB20, the one place every window is made by name · Early or late door · Other makers of the manager's windows · Not covered
- *NeuroNet windows: what each really is*: 0. Common · 1. LOG = NeuroNetStoryStar · 2. INVENTORY = NN_Inventory · 3. STATUS = NN_PlayerInfo · 4. INFO = NN_Help, "Current Information" · 5. CHAT = ChatControl, GROUP = NN_GroupControl:... · 6. NeuroNet pause, all decompiled, nothing run · 7. Hard to replace with HUD 2 drawing · 8. Known bugs and gaps

## Base windows and NeuroNet windows: control names
*Verified in game 25 Oct 2026, HDE 0.7.1, Manhattan, 4K; the pad screens of modules\controller\src\impl\padbases.cpp.*
Every window is a root control named after its class; a window is open when its root is visible (`visible <name>`).
- **Mission offer** (a bar character's job, a story offer): root `ScriptSequence_OfferDialog` (class NN_OfferDialog),
  `OfferDialogAcceptButton` / `OfferDialogDeclineButton` (text buttons, centres 1593 / 2187 x 1539, half 189 x 81 at
  4K), `OfferDialogCloseButton` (icon, 2781 x 567), `OfferDialogOfferText`, `OfferDialogTitle`. While it is up the
  NavBar is busy (`ui-flag 67DCC8`); the room's talk scene before it reads `busy: scene`.
- **Job board** `NN_MissionVendor` (the bar's IDS_HOTSPOT_MISSIONVENDOR, behaviour 3): five rows
  `MissionVendorSummaryBox0..4` (text buttons, 1537 x 594 + 115 i, half 458 x 58) with `MissionVendorIconFrame0..4`
  (957 x same y), per row `...SummaryDest / Title / Reward / Icon N`; the list's scroll bar
  `MissionVendorSummaryScroll` (vt 0x5E55AC; Manhattan: range 0..9, one unit = one row; **not in the D-pad navigation's
  item set** - the pad code scrolls it natively on the edge rows), `MissionVendorAcceptButton` (2612 x 1121, half 249 x
  49), `MissionVendorCloseButton` (3012 x 416), the chosen job's `MissionVendorMissionTitle / Dest / Reward / Reject` and
  `MissionVendorMissionFullText`. Clicking a row (uiclick::Click) selects it: the description follows.
  **The description is a RichTextWin** (`exe::VtText`, built in the window's init 0x48B6E0 at window +0x438; `NewsStoryText`
  is built the same way, decompiled): +0x348..0x354 its pixel rect (ints: left, top, right, bottom), +0x358 / +0x35C the box's
  width / height, **+0x380 the laid out text's height in pixels**, +0x3F0 its `UIScroll` (0 while the text fits). Read in
  game 4 Nov 2026 at 1280x800: box 255,504..1002,691, width 747, height 187, five lines = 110 (22 px a line), +0x3F0 0. Past
  the box the game adds its own scroll bar right of it (decompiled, not seen in game). **Never set text on it through vt[0xA8]
  message 0x1D:** tried 4 Nov 2026 (`TextSetProperty`, raw wchar_t*) and the game ended at once, past a `__try`, no log line.
  The game's own way (0x48CCE0: 0x57E2C0 or 0x57DB50 to parse, 0x57B370 clear, 0x57B3E0 append, 0x5798B0 scroll to 0) is unsigned.
- **News** `NN_News` (IDS_HOTSPOT_NEWSVENDOR, behaviour 2): `NewsHeadlineBox0..3` + `NewsHeadlineIconFrame0..3`
  (the same geometry as the job rows), `NewsHeadlineHeadline0..3`, `NewsStoryHeadline / Text / Icon`, `NewsTicker`,
  `NewsCloseButton` (3025 x 405). No scroll bar (four headlines).
- **Commodity trader / equipment dealer** (one window class `NN_Dealer`, vt 0x5D192C, plus the player's side
  `NN_Inventory`, vt 0x5D0EEC; in space it also jettisons, verified 7 Nov 2026 on SaveC706: `JettisonButton` (the bin icon by the credits, hint 3014, shown
  only while the selected item can go - an ammo row did, a mounted weapon did not) opens a panel in the same window, `Inv_Jettison_Title` "Jettison How
  Many?", `JettisonQuantitySlider` (a scroll bar, vt 0x5E55AC, as the dealers' `QuantitySlider`: 1..the count, `uiclick::Scroll` steps it and the text
  follows), `JettisonQuantityText` / `JettisonQuantityEdit`, `JettisonCancelButton` / `JettisonAcceptButton` (hints 1593 / 1594, visible only while the panel
  is up); accepting 3 of 20 Starkiller torpedoes left 17): the lists' rows `ItemButton1..5` / `ItemView01..05` (both windows use the names: `#2`
  = the second visible one, the player's), per row `ItemMesh N`, `ItemName0N`, `ItemPrice0N`, `ItemGoodDeal0N`
  (the price mark), the player's rows `ItemQuantity0N`, `EquipToggle N` (vt 0x5E1764 ToggleButtonControl: the mount
  checkbox), `ItemDamage N`, `CargoMissionText N`; `Inventory_Scroll`, `Inventory_Close` (3240 x 459); the transfer
  panel once a row is selected: `BuySellTradeButton` (3365 x 1412, half 300 x 58), `BuyText` / `BuyArrow`,
  `TransferItemButton / View / Mesh / Name / Quantity / Price / GoodDeal`, `QuantityPrompt`, `QuantitySlider` (1944 x
  999, half 324 x 27), `QuantityText`, `QuantityPrice`, `QuantityTotal` ("Quantity: / Price: / Total:" lines),
  `QuantityEdit` (vt 0x5E501C, a text field), `PlusMinus`; the headers `PlayerTitle`, `PlayerCash`, `WelcomeText /
  Line / Help`, `Full_Cargobar`, `CargoLabel`, `InfoCard_Info` (the infocard), `ShipView_Info`; the equipment
  dealer's filters `Filter_Weapons / _Ammo / _Equipment / _CargoBay` (icon buttons, children of the NN_Inventory side); the inventory window shows `Filter_Commodity` as well, in flight too.
  **Which filters a window builds, and their words** (HDE 0.7.1 disassembly, NN_Inventory's build 0x478100; Freelancer-Decomp
  `nn_inventory.cpp` Slot45 agrees): beside a dealer by its mode +0x978 (0x4781D7): 1 commodity = no filter at all, 3 equipment =
  the four without `Filter_Commodity`, 2 the ship dealer's final stage = all five; the player's own window all five when it has a
  ship. Their hints (the controls' +0xCC ids, pushed at 0x478B17..0x478D5D): `Filter_Weapons` 8501 "Weapons", `Filter_Ammo` 8522
  "Ammunition", `Filter_Equipment` 8514 "External Equipment", `Filter_CargoBay` 8513 "Internal Equipment", `Filter_Commodity`
  0x2138 = 8504 "Commodities" (`research\game\strings\resources.tsv`). A word read off a dealer that lacks the control is no word
  (HUD 2's dealer page: the tab label fix tablabel).
  A window's side for any control: walk the parent chain to `NN_Dealer` (the dealer's) or `NN_Inventory` (the
  player's). The text controls (vt 0x5E4F24) keep their string behind +0x334 (the text object's +0 is the wide pointer, reallocated at every set; vt[0xA8] message 0x1F returns it, decompiled, not read in game; +0x338 is a render object): the pad's quantity line reads the slider (position = the quantity, range top - 1 = what fits),
  not the game's price text.
- **Two rungs of Agency FB can differ in weight, not only size:** at 800 lines ItemName 0.035 and SubHeader 0.0385 draw one row at a median stem of 1 and 2 px (ink 556 and 1122 px); at 4K about 3 and 4 px. Read from frames, GitHub issue 22; not read whether it is hinting or a real weight.
- **The game's text size is its font's, and can change live** (verified in game 4 Nov 2026, 1280x800, a dealer open): a text
  control's text object (+0x334) holds its font entry at +0x1C; the entry's float +0xD0 is `fixed_height` from `DATA\FONTS\fonts.ini`
  (read: ItemName 0.035, Normal 0.029). Writing +0xD0 and calling 0x4180C0 (void cdecl: bumps the font epoch 0x6105B0 and flushes
  the caches; SetupScreen's own call on a resolution change) re-rasterised every text of that font at once, the open window
  included, and writing it back undid it; the game ran on through both. A font is shared: ItemName and Normal reach far past the
  dealer (Normal ~15 windows, decompiled). The size arg of the factory 0x5A0E30 is read by nobody; no vt[0xA8] id sets size or font.
  Vanilla 1.1 ships `fonts.ini` and `rich_fonts.ini` as binary BINI (HD Edition as text; the same fonts, its HudSmall, Normal and NavMap1600 heights its own: `docs\game\hud.md` "The flight HUD's text sizes"):
  read raw they parse as nothing, so FLvibed decodes them first (`core\game\fontscale.h` Text).
  RichTextWin has its own table, reached otherwise (verified in game 4 Nov - 5 Nov 2026): 32 entries in Common.dll, pixels at a
  768-line reference from `rich_fonts.ini`, set by the exports `?SetStandardFont@@YAXHABUFontDesc@TextRenderContext@@@Z` and
  `?ReinitializeRichTextFonts@@YAXXZ`; 0x4180C0 does not reach it. vt[0xB4] 0x57B320 `exe::RichLayout` re-lays +0x380 only; **the two
  dirty bytes +0x400 / +0x401 make the draw (0x57AB10) re-lay and redraw open text at the table's size**, its scroll bar coming and going
  with it (verified in game 5 Nov 2026). 0x579CC0 `exe::RichSetSize` (thiscall, width, height) resizes a rich box live and re-wraps it;
  a rich box's position is vt[0xA8] 6 (the delta from +0x47C). The setter also sets the scroll bar's (+0x3F0) pose from the box's width: on
  the NeuroNet's boxes that lands the bar one box width too far right (read in game 5 Nov 2026; the dealer's wide box is right); the bar keeps a copy of its pose at +0x3DC (0x595F90).
  The box makes and drops its own bar in 0x57A680 (the draw's re-lay, under the dirty byte +0x400) only when its byte +0x407 is set: text taller than the box
  (+0x380 > +0x35C) and no bar -> 0x579AA0 makes one; text that fits -> the bar's `vt[0](1)`, +0x3F0 = 0; then the range 0..max(box, text) (0x595D60). A bar so
  made stands where the game puts it, not where the size setter would: the ship dealer's description bar 24 px right of the setter's place (decompiled and
  read in game 13 Nov 2026, a fix batch; windowtext's stand-down drops the bar the same way so the game makes it again). **A scroll bar's position**
  (vt 0x5E55AC, its property setter 0x597350, property 6) is an offset kept at +0x41C..+0x424 and added to its base (the place less the old offset),
  then copied to +0x3DC: a move written as "the place +0xA8 plus a delta" (nnpage_kit.h PlaceAt) swings it back and forth and settles it elsewhere
  (the news's bar, every frame 22 Nov 2026: x -1, 2292, 306, 2024 ... px, ~1228 after 30 frames; decompiled and traced). **A rich text
  before its first draw** has no pixel box (+0x348..+0x35C 0): the draw (0x57AB10, through 0x579E90) makes it from the box's place +0x60 through the
  UI camera, so `ui::Project` of +0x60 and of +0x60 + (1, 0, 0) gives the same corner and pixels per unit (1280x800, the job board's text: 255.1,
  504.5 and 692.28 projected; 255, 504 and 691.67 / 692.78 drawn; read in game 22 Nov 2026). **One text's font changes live, the game's own way** (0x58A110, verified in
  game 5 Nov 2026): the text object's +0x1C, each laid out line's `vt[8](font)`, +0x28 = 0: the lines keep the font themselves. The object:
  +0 text, +0x10 / +0x14 the lines (8 bytes each), +0x20 / +0x24 the extents in pixels, +0x28 the layout's epoch (0x6105B0; 0 = lay out
  again), +0x2C the wrap width in pixels, +0x30 wrap on. The control: +0x32C / +0x330 width and height, +0x358 align. The text field
  (vt 0x5E501C `exe::VtTextEdit`) takes the same. **A dealer's controls are new at every opening, often at the old addresses.** The font list walk holds
  (21 of 21 by nickname at entry + 8). Dealer fonts (0x480D10, 0x478100,
  decompiled): ItemName0N / ItemPrice0N / ItemQuantity0N / TransferItem* = ItemName; Quantity* / WelcomeHelp / CargoLabel =
  Normal; WelcomeText / PlayerCash = SubHeader; five rows in a hard-coded loop, pitch 0.068.
- **Ship dealer** `NN_ShipTrader` (vt 0x5D593C; IDS_HOTSPOT_SHIPDEALER, behaviour 7): the offered ships
  `ShipTraderShipNameFrame0..2` (2907 x 797 + 148 i, half 300 x 74) + `ShipTraderShipNameIconFrame0..2` (2511 x),
  per ship `ShipTraderShipName / Class / Price / Mesh N`; the player's `ShipTraderCurrentShip / Frame / Name / Class /
  Price / Mesh / Text`; `ShipTraderCancelButton` (3237 x 450). Clicking a ship row selects it: the middle panel shows
  the 3D view `ShipTrader3DShip`, `ShipTraderViewName / Class`, the infocard `ShipInfoCard_Facts / Stats / Values`;
  the buy button is `ShipTraderBuyButton` (with `ShipTraderBuytext`; Freelancer.exe's string table) - it did not
  appear on SaveC701 (rank 0: "You must be level 1 to purchase this"), unverified in game.
- **NeuroNet windows docked:** mission log = root `NeuroNetStoryStar` with the tabs `MissionButton` (1454 x 1394) /
  `LogButton` (2359 x 1394) (text buttons), `StoryStarHistoryText`, `ScrollV_1`, `StoryStarCloseButton` (2816 x 388);
  player status = `NN_PlayerInfo`: `PlayerInfoFactionFrame0..5` (text buttons: the faction rows) with `...Name N`,
  `PlayerInfoUnfriendlyBar N` / `PlayerInfofriendlyBar N`, `FactionInfoCard`, `PlayerInfoScroll`,
  `PlayerInfoHeading0..12` / `PlayerInfoStat0..12` (the statistics, in the same window: no REPUTATION / STATS tabs;
  hidden while a faction's card stands, but the game goes on writing them there: Total Time counted 00:36:35 -> 00:36:40
  in 5 s read through `uiclick::Find`, docked, SaveC701, 11 Nov 2026, issue 73),
  `PlayerInfoCloseButton` (2816 x 365); the window's title `PlayerInfoMainTitle` (a title text, vt 0x5E4F24, IDS 931) stands over
  the faction card's top: with the card up, its STATUS showed at the card's top left at 4K, and went with the control alone (its
  visible bit cleared by hand, 11 Nov 2026, docked, SaveC701; the card's own heading, the faction's name, stayed); help = `NN_Help` with `PlayerInfoText`, `ScrollV_2` and **a close button also
  named `PlayerInfoCloseButton`** (2798 x 368). `USER_INVENTORY` opens `NN_Inventory` while docked too (verified in game
  5 Nov 2026, SaveC701; an older line here said it opens nothing).
- **Nav map** (verified in game 25 Oct 2026, SaveC702, 4K): the root is **`NeuroNetNavMap`** (class NN_NavMap, vt
  0x5D2F84), **under the HUD's NeuroNet root `NN_MainButton`** - so are the inventory, log, status and help windows:
  "a window over the HUD's roots" does not see them (the mode detector reads their roots by name). Visible in the
  system view: `NavMapUniverseButton` (2604 x 842, half 34), `NavMapLabelButton` (2691), the filters
  `NavMapPhysicalFilter` (2924) / `PoliticalFilter` (3011) / `PatrolFilter` (3099) / `mineableFilter` (3187) /
  `LegendFilter` (3274) / `BaseListFilter` (3362), `NavMapCloseButton` (3590 x 842); the universe view shows
  `NavMapShipButton` (back to the ship's system) instead of the universe button; `NavMapSystemName`, the grid
  `NavMapGridLetterA..H` / `NavMapGridNumber1..8`, the base list `NavMapBaseText0..14` / `NavMapBaseSystemText0..14` +
  `NavMapBaseListScroll`, `NavMapInfoCard / InfoText / InfoTitle`, `NavMapLeftWindow` / `NavMapRightWindow`; the hit test over the map's canvas answers the root, named `NeuroNetNavMap` in game (its class `NN_NavMap`; read 7 Nov 2026 with `hit`), and the selected point is the root's `+0x90C`, a Vector ("The nav map's zoom and pan"). **Not
  FlControls while nothing is selected**: the zoom (`NavMapInZoom` / `NavMapOutZoom`, see the zoom below),
  `NavMapSetWaypointButton`, `NavMapClearWaypointButton`, `NavMapClearAllWaypointsButton`,
  `NavMapBestPathButton`, `NavMapSelectObjectButton`, `NavMapJumpGateButton` (the string table also has
  `NavMapContinueButton` (the mission briefing's), `NavMapCloseInfocardButton`, `NavMapAllFilter / MissionFilter /
  FriendlyFilter / HostileFilter`, `NavMapMissionObjective1..3` + `...Scroll`, `NavMapAbortMissionButton` + `...Yes /
  NoButton`). The map's objects are drawn by the map (hotspots `NAV_*`: `NAV_addwaypoint`, `NAV_zoomin`,
  `NAV_universebutton` ...), not FlControls. The pad's route: `space::PlotBestPath` to a chosen object fills the
  waypoint list the way the map's own best path does (Fort Bush -> Colorado gate: 3 entries), and the autopilot's
  travel flies it.
- **The nav map's zoom and its mouse (verified in game 4 Nov 2026, SaveC706 / SaveC701, 4K):** the view is at +0x7D0: 0
  universe, 1 system, 2 sector; it changes after the zoom's animation. The zoom buttons are made at 0x48F5D0 / 0x48F6AC
  (+0x8E0 in, +0x8E4 out) and shown only in the popup of a selection, by 0x49EA50 (the left click's selection): the out
  button in view 2, the in button else; a click runs 0x4943E1, which zooms what the selection +0x90C holds. Out of a
  system there is no out button: `NavMapUniverseButton`. The map's mouse handler vt[0x4C] = `exe::NavMapMouse` 0x497D30
  (thiscall(this, const int ev[2]), ret 4) takes ev[0] -1 and ev[1] 1 for the selection, and reads the game's cursor
  (`exe::MouseX` / `MouseY`) against the map's rectangle (+0x424..+0x434): called natively it selects under the
  cursor, focus or not (`uiclick::MapClick`). ev[1] 3, the double click, opens the card of the object there, else of the zone (0x497E25), as the
  INFO button does (0x493924). From decompiled code, not verified in game: ev[0] -2 is taken alike; ev[1] 2 in view 2 arms a drag
  (+0x7D4, the start at +0x7D8 / +0x7DC).
- **The nav map's zoom and pan (decompiled 7 Nov 2026; driven and read in frames on instance 7 the same day, SaveC706, 4K):** the transform is continuous, only the buttons are steps. Z = +0x3F8 and C = +0x46C / +0x470 (box units; positive C moves the map right and up) place everything in view 2: `exe::NavMapPlaceObjects` 0x496600 puts a record at x = C Z - W Z / 2 + n W Z around the box's centre (n = 0..1 across the map), its size divided by max(1, Z / 2); `exe::NavMapPlaceMeshes` 0x4963D0 (thiscall(this, int view, float alpha), **ret 8**: the decompiler shows one argument) scales the sector background +0x37C by Z x 0.1163 or the system's +0x354 by Z x 1.5; 0x492410 turns the cursor into a world point by Z and C in view 2 and ignores them in views 0 and 1, so a click selects right at any Z (verified: A and X at Z = 3). The game's zoom 0x49F1A0 runs Z from whatever it finds to **8.6** (its target distance is +0x4A8 x 0.11627907, and Z = +0x4A8 / distance) in 1.5 s. View 2 has a native mouse drag: 0x497D30 arms it on ev[1] 2 (+0x7D4, the start +0x7D8 / +0x7DC), the frame function 0x494920 moves C at 0x4957E4 while the left button stays down, clamped to half the box whatever Z is, past the map's edge. The draw 0x4926D0 shows the system's background when view is 1 or +0x4A4 is 1 (view not 0), the sector's when view is 2 or +0x4A4 is 2: view 2 with +0x4A4 = 1 draws both, the sector's on top with its alpha: FLvibed's cross-fade. The sector's background far below Z = 8.6 is a mesh of fine lines; the system's holds up to about Z = 3. 0x49FBF0 places the grid's texts by window messages 1 (1 hides) and 6 (position), with a fixed 8.6 and offsets 0.027 / -0.0115 in view 2: `core\game\navview_rules.h` uses the live Z. Labels in view 2 lose the view-1 "*" prefix and its overlap rule. **The universe does not scale:** 0x496600 runs each frame there and reads Z, but its background +0x3A4 has no placement call and the hit test ignores Z. **The root's +0x90C is a Vector** (the selected point, x y z scaled by +0xF48; 0x497D30, the zoom handler), not a record pointer: why "+0x90C" held one float for two selections in the same place, and why `navnew`'s SelectedRecord never finds one (0x496D40(+0x90C) finds the record, the game's own way).
- **The nav map's selection** (read in game and in the code, 7 Nov 2026, New York, SaveC706): the click 0x49EA50 opens a popup whose buttons depend on what it hit (0x496D40: the first record within radius x 1.05). An object (record type 0 or 1, the byte at [esp+0x11]): `NavMapInfo`, `NavMapSelectObjectButton`, `NavMapBestPathButton`, a zoom button, **no** `NavMapSetWaypointButton`. A miss (empty space, or an object too small to hit: rings, r 300): Set Waypoint, Best Path, a zoom button. With a plotted route (RouteList 0x672950 has entries, 0x4C58E0) Set Waypoint and Best Path are both hidden. A zoom button (`NavMapInZoom` in views 0 / 1, `NavMapOutZoom` in view 2) stands in every popup, and 0x49F0E0 hides them all, so it is the one sign that a selection stands. 0x494920 closes the popup (0x49F0E0) when +0x92C is set and the cursor has moved from the anchor +0x918 (squared distance over 0.005, UI units); holding +0x92C at 0 keeps it. **0x496600 clamps each record's position to +/- +0x4A8, +0x4AC and writes it back**: a small scale for one call squashes the map for that opening (seen after a hot reload: every far object at 67124).
- **What the map's buttons and lanes say** (read in game 7 Nov 2026, SaveC706): `NavMapShipButton` hidden at the first open, but after Sirius and back it stands with `NavMapUniverseButton` over the ship's own system: never a sign of which system shows. That is +0x7E0 vt[0] against the player's system (0x49EA50's own compare). All 78 New York rings pass `exe::ObjectUnknown` as known although no ring has a `visit` line in `li01.ini` (HDE = vanilla) or the save, and Norfolk Shipyard has none either, so a ring's lane name (0x4E8D30) can name a place the player has not found. 52 of the map's 65 named records have +0x48 clear, yet the lanes are drawn whole; what draws them and whether it reads a ring's visit is not known.
- **Who hears a click on the map, and when the waypoint buttons stand** (code and `hit` in game, 22 Dec 2026, 3840x2160, SaveC706 / SaveC701): the UI's event handler 0x59D140 gives a click to the one control the hit test 0x59DD80 finds, else to nobody. The map's own box there (vt[0x10] = 0x492270) keeps its first size, 1253..2587 x 318..1575 pixels, however far FLvibed grows its viewport (+0x424..+0x434, which its mouse handler 0x497D30 asks); `NavMapBaseListScroll` (about 2370..2430 x 540..1440) and the 45-pixel switch `NNNavmapButton` answer inside it though nothing draws them. `NavMapClearAllWaypointsButton` stands whenever the player's list has an entry and no objectives stand in its place (+0xBCC), with a selection or none, in Sirius too (0x4972ED). In Sirius (view 0) 0x49EA50 hides Set Waypoint and Best Path in every popup (0x49EFFF), and opens none beside the systems.
- **The map's camera** (measured 7 Nov 2026): +0xC80 vt[0x34], stdcall(this, float* x, y, z, const float* in), projects a box point to pixels: within 5 px of the sun at Z 4. Lanes follow Z and C only in view 2.
- **Physical input and flight** (read in the code, W and Tab tried in game 7 Nov 2026): a NeuroNet window takes the mouse from steering, not the keys: bound keys still reach HandleKey, and `IsCmdHeld` 0x5784A0 polls keys and mouse buttons. A physical event has `KeyCurVk` set, `fl::FireCommand` clears it.
- **The nav map's labels and records** (decompiled 6 Nov 2026, not verified in game; 0x4999D0, 0x499C20): a record is labelled when its type (+0x00) is 0, its
  name ids (+0x4C) are not 0, its byte +0x48 is set and its flags (+0x04) hold 2 (first pass), 0xC40 (second) or 0x200101 (third): those three passes are the
  game's rank, and +0x48 is what keeps a hidden object off the map. Not in layers 4, 6, 7 (`exe::NavMapMode`). A mark's place, in units of the box's half size,
  y down: view 1, (x / +0x4A8, z / +0x4AC); view 2, Z (x / +0x4A8 + Cx / Hx) and Z (z / +0x4AC - Cy / Hy), with Z = +0x3F8, C = +0x46C, H = half of +0x418. A label's
  "*" prefix is byte +0x80.
- **The pad's HUD hit suppression and the NeuroNet windows:** the windows and the NeuroNet box's buttons all hang under
  the HUD root NN_MainButton, so `SetHudHitSuppression` over the HUD's roots took them from the cursor too: the game's
  hit test answered 0 for the box's five buttons and the map, in flight with the pad or the autopilot (issue 2, verified
  4 Nov 2026, `hit <x> <y>`). A map click is a hit-test click: nothing could be selected, so the zoom never showed.
- **ToggleButtonControl (vt 0x5E1764: the player's `EquipToggle N` mount boxes, the Options screen's `opt_toggle N`;
  verified in game 25 Oct 2026, `uiclick::Click`):** its mouse handler vt[0x4C] = **0x55CD20** `exe::ToggleButtonClick`
  picks the click sound by the state (+0x3A0: 0 -> the std::string +0x3A4 / sound id +0x3C4, 1 -> +0x3B4 / +0x3C8) into
  +0x360 / +0x374 and hands over to the icon button handler 0x55B950, whose release runs the control's action vt[0xB4] =
  **0x55CC90** `exe::ToggleButtonActivate`: the command +0x34C through 0x5763B0 when set, else msg 0x26 (id, 0) to the
  owner window (parent vt[8]), then the state +0x3A0 flips and the owner gets msg 0x30 (id, the new state). The
  equipment dealer acts on the 0x26: the row's item is unmounted / mounted (server `equipment`: HpWeapon01 -> BAY and
  back) and **the inventory list re-sorts at once** - mounted items first, then the empty hardpoint rows (Mine,
  Countermeasure: `ItemView N` without an `EquipToggle N`), then the unmounted ones - so the row under the focus shows
  another item after each toggle. A purchased weapon with a free hardpoint is mounted by the purchase itself (the
  Lavablade went to HpWeapon03 on buying).
- **Control placement, the frame transform (verified in game 25 Oct 2026, `ui::Collect`):** the 4x3 matrix at +0x3C
  (3x3 at +0x3C, translation at +0x60) is the control's parent frame. The window classes (NN_Dealer, NN_Inventory, the
  other NeuroNet windows) place themselves absolutely - NN_Dealer / NN_Inventory at (-0.644, 0.330, -1.288) at 4K 16:9,
  their own +0xA8 stays 0 and their parent is the unrelated icon button `NNInventoryButton` (+0xA8 (0, -0.075, -1.25))
  - and stamp that frame into every child, so a child's world position = its frame x its own +0xA8, NOT the parents'
  +0xA8 chain (which put the player's rows at the screen centre and the dealer's off screen). Controls under the plain
  roots (the HUD, the NeuroNet buttons) have a zero frame and the chain holds. Each dealer row: +0xA8 (1.084, -0.131)
  dealer side / (0.248, -0.131) player side, box half (0.138, 0.034) -> 300 x 74 px, 148 px row pitch; the toggles at
  x 0.047, 0.021 above the row; `Filter_*` (0.226, -0.463); `Inventory_Close` (1.251, -0.040); `BuySellTradeButton`
  (0.645, -0.073). `NNInventoryButton` itself is a 40 px invisible hit-testable button that lands under the player's
  second row; the game's hit test gives the row there, so `ui::CollectAll` drops tree items whose centre the hit test
  gives to another control.
- **The game's hover out of focus:** with the game in the background the hovered-control pointer (0x67DCD8) is not
  recomputed when the virtual cursor moves (it stayed on `MissionVendorSummaryBox4` with the cursor on
  `MissionVendorIconFrame4`); the hit test (`ui::HitTest` = 0x59DD80 with the cursor's ray) answers for any position.
  Code that needs "the control under the cursor" uses the hit test.
- **Room character hover** (`room::Hover`): the hovered flag +0x2F8 stays set (re-asserted twice a second) and the
  game shows the character's name card ("Liberty Police, Inc. / Detective Kim Bailey") and the `talk_*` cursor - the
  game's own highlight follows a native hover.

## Extended HUD 2: window art and events
*25 Oct 2026, HDE 0.7.1.*
Sources: the FEASIBILITY probe (`research\evidence\controller_ui\hud2x_feasibility.md`, trees `hud2x_trees.md`, frames
`research\experience\runs\hud2x_probe_2026-10-25\`), the CAPTURE track's layers (`research\experience\runs\
hud2x_layers_2026-10-25\README.md`, `*_rects.json`), the HOST-X track's disassembly and counter test (instance 4, below).
- **Two families of window art**, both removable with every native text, list, button, 3D view and hit box kept:
  1. **Art children**: static image controls (`exe::VtImage` 0x5E4D7C, draw 0x588770) - `ManeuverFrame` / `ManeuverTab`
     (NavBar), `NNBackground`, the job board's / news' Background + Headlines / Story / Video frames, `PauseFrame` +
     `Pause_BlackPlane`, `LoadSave_*`, `OfferDialogBackground`, `OptionsBox` ... Hide by clearing **bit 1 only** of +0x6C
     (bit 0 stays: `uiclick::FindVisible` and the harness still see them; leaves, so nothing else hides).
  2. **Self-drawn art**: the window (or button) draws its own mesh. `exe::WindowBaseDraw` (0x5A0760, the NeuroNet window
     base draw) draws the mesh instance at **+0x80 while its handle +0x84 != -1** (0x420D60), tinted by the shared global
     0x679BB4 (87 C3 E0 C0), then the children (0x59E5C0 = the FlControl base's draw, vtable slot +0x34) - so +0x84 = -1
     removes only that art. Classes: NN_Inventory (INV_biginforcard.cmp = all four dealer panels; NN_Dealer has none),
     NN_ShipTrader, NN_PlayerInfo / NeuroNetStoryStar / NN_Help (CHAR_infowindow.cmp), NeuroNetNavMap
     (navmap_background.cmp; its side windows are art children), the save screen's FRONT_button frames. The draw slot
     (+0x34 of the vtable) is WindowBaseDraw itself only for NN_Help; NN_Inventory / NN_Dealer 0x479700, NavBar 0x43E6C0,
     NN_Pause 0x488960, NN_ShipTrader 0x4B9260, NeuroNetNavMap 0x4926D0, NeuroNetStoryStar 0x4BC940, NN_PlayerInfo
     0x4A8200 call or jump into it (exe 0.7.1, read 25 Oct 2026). Trust +0x84 only on the listed classes (by vtable,
     `exe::Vt*`): on the main-menu buttons +0x84 is no handle (0x7FFF). The game did not rewrite +0x84 while a window
     lived; windows are created per open and destroyed on close.
- **Text colour**: TextControl (`exe::VtTitleText` 0x5E4F24, draw 0x58A7F0) keeps its colour at **+0x348, bytes R G B A**
  (default 0xFFE0C387 = #87C3E0); a field write recolours it and the game kept it across a row refill. Not on the rich
  text (`exe::VtText` 0x5E476C: +0x348 holds 0x370, its colours are markup) nor on text buttons (0x5E614C, the native
  selection yellow). Recolouring the art (+0x348 / +0x410 / +0x414 on a static image) has no visible effect: the look is
  the texture, and the tints are shared globals.
- **The NavBar re-shows its frame / tab every frame**: `ManeuverFrame` / `ManeuverTab` (and its buttons) get bit 1 back
  within a frame, in a plain room too (the layers' finding; the feasibility probe had seen it only with a window open):
  re-clear them each frame from the under-HUD pass (one compare + byte write each), as the flight HUD's roots are. The NN
  box's children and every other art child / +0x84 stay as written. The main menu re-creates its `bImg` frames each
  time it shows (new addresses).
- **Hit boxes vs drawn frames**: a control's hit box (+0xB4 halves around +0xA8) is not where its art draws: the pause
  buttons' drawn frame sits **~0.027 H below** the hit box (from the layered captures' rects vs pixel regions,
  `pause_docked_rects.json`; `modules\hud\docs\UI_HUD2_SKIN.md` 2.1). Window roots and static images have no usable projected rect
  (`ui::ControlRect` gives the frame origin with a zero or bogus half): take an art's extents from fixed fractions of H
  per class (measured once), the content's from the content controls' rects.
- **Learning that windows opened / closed without polling (the UI generation)**:
  - **Add**: `exe::UiControlAdd` 0x59DBF0, `void cdecl(FlControl*)`: appends to the flat control list (`exe::UiControls`,
    list object {count, head, tail} at 0x67DBE4); every control class's Init calls it right after SetParent (0x59DD00)
    and then clears the deleted bit 2 of +0x6C (e.g. 0x4B506F, 0x5815B4, 0x59A4E4; ~20 call sites). CreateControl
    0x59DB20 (the class-name factory FLUF hooks) does not add. 0x59DB20 sees every window made by name but is an observer,
    not a place to refuse one (a caller with no null check): "Where each window is made (the doors)" on this page.
  - **Remove**: `exe::UiControlRemove` 0x59DC00, `bool cdecl(FlControl*)`: sets bit 2 of +0x6C (already set: returns 1 at
    once), clears the hovered / focus globals (0x67DCDC, 0x67DCE0, `exe::HoveredControl`), detaches from the parent and
    moves the list node to the pending list (0x67DBD8; the UI update purges it, 0x59E1E1..). The FlControl destructors
    call it (0x59FAFF, 0x59FB46, 0x59FBC2: one call per destructor level, so ~3 calls per control - the later ones return
    at once) as do ~20 class destructors. Game shutdown's clear-all 0x59D6D0 inlines the same (not hooked). The base
    constructor 0x59F860 / destructor keep a live-control count at 0x67DCD4 (not used).
  - **Other plugins**: HDE's **HudFacility.dll** (adoxa) puts a JMP at 0x59DC09 inside UiControlRemove (the
    not-deleted branch) - the signature wildcards it and FLvibed's entry detour steals 0x59DC00-06 only; **FLSharp.dll**
    patches NN_ShipTrader's operator new size at 0x4B9739 (0x448 -> 0x454), so `exe::VtShipTrader`'s factory signature
    wildcards the size. Both seen in game 25 Oct 2026.
  - **The counter**: the host detours both (chained `hk::Detour`, gated together; one increment each, nothing
    else); `UiGeneration()` = 1 + adds + removes, 0 = unavailable. Host debug `uigen` (the controller channel, answered by the
    host: `uigen <gen> adds <n> removes <n>`). Measured on instance 4, SaveC701 (Manhattan), dev build: calm Cityscape 300 frames and
    calm Bar 300 frames **unchanged**; a room change by the NavBar (Cityscape -> Bar, Bar -> Trader) **unchanged** (the
    bar and its buttons are kept and relabelled); job board open +48 adds in one burst ~0.6 s after the click (the
    room's walk-up first), then still for 300 frames while open; closed +141 removes (+3 a few frames later); pause +16
    adds, resume +48 removes; the commodity dealer +129 adds (+3 removes) ~2 s after the hotspot click, still for 300
    frames, closed +387 removes; launch to space then calm flight 400 frames **unchanged**. So: no per-frame churn in calm
    rooms or flight; a window = one burst. The logic compares once per frame and resolves windows only when it moved.
- **The open slide and +0x84** (25 Oct 2026, instance 3, code `uiskin.cpp` Repose): a FlControl's pose setters (vtable +0x14 position, +0x1C orientation; the base implementations 0x5A0880 / 0x5A0950, which the base class also calls on every child with the parent's values) store the pose at +0x60 / +0x3C and hand it to the engine only while +0x84 holds a mesh handle. A window whose art was hidden (+0x84 = -1) during its open slide keeps the mesh at its first pose: restoring +0x84 alone leaves the art blank (off screen) until the window reopens; calling the two setters again with the stored values (children included) brings it back at once.
  **The setters are signed** (`core\flexe.h` block "Extended HUD 2", 25 Oct 2026; found at their v1.1 addresses in HDE 0.7.1 and the current HDE repository's exe): `ControlSetPosition` 0x5A0880 and `ControlSetOrientation` 0x5A0950 (both `void __thiscall(FlControl*, const float*)`, `ret 4`), plus the two position overrides that call the base first - `InventorySetPosition` 0x47FBB0 (NN_Inventory and NN_Dealer, vt 0x5D0EEC / 0x5D192C: the base, then the partner window at +0x360 through its own vt[0x14] with the same position, so the dealers' panel pair moves as one) and `NavMapSetPosition` 0x4948A0 (the base, then the position plus a fixed offset at +0x3C8). The vt[0x14] / vt[0x1C] of the other signed window classes (from the exe's vtables): base on NavBar, pause, save / load, Options, maneuvers, job board, news, ship dealer, repair, confirm, mission log, help, Player Status, offer, NeuroNet box; own overrides on the icon button (0x55B4A0 / 0x55B5C0: offsets by vt[0xA4], not a base call), the main-menu family and ToolTip (0x4B5020 / 0x4B5040), the texts (0x57B0A0, 0x58AE70), the image (0x5896B0). Repose calls a slot only when it holds one of the signed setters (else no repose for that control, logged once).

## Extended HUD 2 readers
*Verified in game 25 Oct 2026, HDE 0.7.1, docked at Manhattan, 4K.*
- **The strip's values:** base = `pub::GetBaseStridName(strid, base)` (exe::PlayerBase) -> "Planet Manhattan"; system as
  in "HUD 2 readers" but from exe::PlayerSystem (hudinfo's reads the ship: "" docked); ship = `pub::Player::GetShipID` ->
  shipname ("Starflier" = ge_fighter); hold = Archetype::Ship +0x100 (hold_size 20 for ge_fighter, shiparch.ini) minus
  `pub::Player::GetRemainingHoldSize`; credits = InspectCash. **The room:** `pub::Player::GetLocation` ->
  `pub::GetLocationNickname` = the base's nickname + "_" + the room ("Li01_01_ShipDealer"); that suffix equals the label
  of the NavBar hotspot record that switches to the room, and **that room button's hint IDS (+0xCC) is the game's own
  room name**: ButtonControl1..5 at Manhattan = 6501 "Launch Pad" (Cityscape), 6506 "Bar", 1319 "Commodity Trader",
  1320 "Equipment Dealer", 1321 "Ship Dealer"; RoomControl1 in the bar 6502 "News".
- **Hint IDS:** FlControl property message 3 (0x5A13C0's jump table at 0x5A1638 -> 0x5A15A9) stores it at **+0xCC**; it is
  the tooltip text the game shows on hover and stays readable while the control is visible.
- **The price marks (`ItemGoodDeal0N`, static images, only in the commodity trader: created when the dealer's kind
  +0x978 = 1):** the row fill (0x47CEFF..0x47D03A) compares the base's price (0x438060 on the base's market entry) with the
  good's GoodInfo and sets both the mesh (table 0x611A4C: 0 green circle, 1 red circle, 2 yellow circle, 3 green square,
  4 red square, 5 yellow square, `Interface\NeuroNet\Inventory\INV_*.3db`) and the hint: **dealer's list** (+0x360 = 0)
  price <= GoodInfo +0x5C -> IDS 1047 "This is rated a good buy price on this base." (green), < +0x60 -> 1049 (yellow),
  else 1048 (red); **the player's list** (+0x360 = the dealer) price >= +0x64 -> 1050 (green), <= +0x68 -> 1051 (red), else
  1052 (yellow). Manhattan: Boron $155 / Consumer Goods $66 / Luxury $180 green (1047), Food Rations $50 yellow (1049),
  H-Fuel $360 red (1048) - read back from +0xCC, matching the squares on screen.
- **A pending purchase:** NN_Dealer (vt 0x5D192C) +0x360 = 0, +0x3A4 the selected row (>= 0), NN_Inventory's +0x3A4 = -1
  (its +0x360 points at the dealer), `BuySellTradeButton` visible. `QuantitySlider` only for goods bought in numbers
  (range +0x3C0 = 1 .. +0x3C4 = n + 1, position +0x3C8 = the quantity: Consumer Goods 1..21 with 20 free); **single
  equipment (a gun) shows no slider**, the quantity is 1. The unit price = `pub::Market::GetPrice(base, good)` (Consumer
  Goods 66, Lavablade Mk II 860 = the panels' Price / Total); the good id is the equipment archetype id (same nickname);
  Archetype::Equipment **volume +0x5C** (Common.dll's reader at 0x62F438F: commodities 1, guns 0).
- **Gun archetypes (Archetype::Gun, class-checked by its exported vtable):** refire_delay +0x90, muzzle_velocity +0x94,
  the projectile's id +0x98 (CELauncher's ctor 0x62992B0 looks it up), **hp_gun_type a vector of u32 at +0xC0 (begin) /
  +0xC4 (end)** (Justice Mk I = {15}; class 2 guns another value: a class 2 hardpoint takes both, so "same type" alone
  misses the obvious comparison - the compare falls back to the first mounted gun of the same kind); Munition hull_damage
  +0x80, explosion id +0x24, lifetime +0x70, seeker +0x90 (2 = LOCK). Lavablade Mk II: 122.4 per shot, 2.00 / s, 600 m =
  the infocard's "Hull Damage Per Shot 122, Refire Rate 2.00, Range 600m"; Justice Mk I 16.3, 8.33 / s, 600 m. The
  mounted guns docked come from the server's equipment list (the EnumerateCargo walk of "Equipment dealer" above).
- **The ship dealer (NN_ShipTrader, vt 0x5D593C):** +0x3CC offered ships (3), **+0x3D0 the selected one** (-1 none; a row's
  click sends 0x26 to the window, whose handler 0x4B85F0 calls 0x4B8A00, which writes +0x3D0 first, before the click returns: decompiled 22 Nov 2026,
  the page's read right after the click shows it),
  +0x3A8[i] its price (7600 / 17020 / 9170 = the list), **+0x3A4 = credits + the current ship's trade-in as the game counts
  it** (506750 with 500000 credits: 6750 = the hull's $4,800 shown in the panel plus its equipment), +0x3FC[i] the refusal
  (1 = level: "You must be level %d to purchase this." IDS 1563 with **+0x408[i] the level**: Patriot 1, Startracker 4,
  Rhino 1 on SaveC701; 2 = IDS 458782 "You must have a reputation of at least %d%% with the base owners ..."), else
  price > +0x3A4 -> IDS 1178 on `ErrorHelp` (+0x3A0); no refusal -> `ShipTraderBuyButton`. Sites 0x4B8F23 / 0x4B8F55 /
  0x4B904F. The 0.65 at +0x3F8 is unexplained. **+0x3FC read 1, 1, 1 or 0, 0, 0 across openings of one game on one save** (seen at 4K with the pad awake, 6 Nov 2026;
  why it changes: not read). **The double-click shortcut:** `TextButtonClick` 0x5A4380's press writes +0x388 bit 1 (set for a double click, clear for a single one) and its release
  reads it: clear runs the action vt[0xB4] (0x5A3E50: the command at +0x38C, else message 0x26), set sends 0x27, then 0x26 if that returned 0. The factory 0x5A4E10 never clears the
  bit, so a button with no press yet holds what the heap held (seen: D4, AE, CE, 16, 74, 8E). In `NN_ShipTrader` 0x4B85F0 0x27 on a row whose price is within +0x3A4 and whose +0x3FC is 0
  closes the window and goes to the final stage (0x4421A0, its only caller 0x4B88E2; the other way there is 0x26 from the buy button, with no refusal check). Forced by poke at 1280x800
  and seen at 4K: a plain click of `ShipTraderShipNameIconFrame2` with the bit set and +0x3FC 0 lands on the final stage. Of the 20 window handlers this page names, only this one handles 0x27.
- **A dealer's two scroll bars (GitHub issue 36):** `NN_Dealer` and its partner each find their own child `Inventory_Scroll` in the shared setup 0x47B410 (site 0x47B42E, kept at +0x3D0), and each keeps its own list position +0x3C4, written only from its own bar (0x3E at 0x4822A0 and 0x479D10). Nothing in those handlers ties the two (decompiled; in game 6 Nov 2026 each bar moved alone at the commodity and equipment dealers, both lists overflowing, at 4K and 1280x800). A bar is hidden while its list fits (`hidden en` / `shown en` in `research\evidence\controller_ui\hud2x_trees.md`), so `FindVisible("Inventory_Scroll")` returns the first bar shown, and which that is depends on the lists, not on the focus. `Inventory_Scroll#2` counts shown bars only: read `SideOf`, not the number. The pad: `padbases.cpp` ListBar.
- **The ship dealer's final stage (GitHub issue 34):** no window of its own: `NN_Dealer` with its partner, in mode +0x978 = 2, opened by 0x4421A0 through 0x477BF0 / 0x477AB0(2, ...). **Seen in game (6 Nov 2026, 4K, SaveC701; `research\experience\runs\p11g_worktree\issue22\p11g_4k_2\3840x2160\`, the frame and `walk.log`):** the title "Cargo Transfer", the text "This is the final stage of trading ships", the player's INVENTORY left, DEALER and SHIP PRICE right, BUY SHIP under the middle panel; the controls are the equipment dealer's (the five `Filter_*`, `ItemView0N`, `EquipToggleN`, `Inventory_Close`) plus `ContinueButton` and `BackToShipDealer`, and the pad reads `screen=equipment`. **From decompiled code, not verified in game:**
  - `NN_Dealer`'s builder 0x480D10 makes `ContinueButton` (+0x9E0, a wire button; hint IDS 816 "Complete the purchase of this ship.") and `ContinueText` (+0x9E4) only in mode 2, and `BackToShipDealer` (+0x9EC), `ShipDealerShipPrice` (+0x9F0), `ShipBuyProblem` (+0x9E8) only with a ship (`PlayerShipArch` 0x4C3E10 not 0). On open, 0x47ADE0 (0xEF01) calls 0x482040: the caption becomes IDS 1121 BUY SHIP, the transfer panel's words IDS 1162 TRANSFER, +0x98C 0.
  - **BUY SHIP stands only while the player can pay:** the update 0x47FEF0 works out the price less the trade-in (+0x9FC), less what went to the dealer's side, plus what came back, against the credits (0x4C4CE0). Seen in game: the button gone at too few credits, and back once a transfer covers the sum. Short of it, the button and caption get property 1 = 1 (`ControlSetProperty` 0x5A13C0: +0x6C bits 0 and 1 cleared, so `FindVisible` no longer finds them), and `ShipBuyProblem` says IDS 1584 "You need %s more credits to purchase the ship." So the first stage's budget (+0x3A4, trade-in with the equipment: $6,750 on a $4,800 Starflier) can pass a ship the final stage holds back until enough is sold. Measured in game (6 Nov 2026, Starflier for a Rhino offered at 9170): +0x9FC is an integer, 4800, and the purchase charged 9170 - 4800 = 4370 exactly; +0x9F8 read 7900 at that moment, so it is not the offer's price, though the decompiled sum reads it (what it holds: unread).
  - **The purchase:** `ContinueButton`'s 0x26 at 0x4822A0: no ship: the window closes; +0x98C 0: 0x483AE0 checks the same sum, sets the ship, the equipment and the credits, and otherwise queues a Neural Net line. `BackToShipDealer`'s 0x26 closes and reopens the ship dealer (0x442200(7)). `BuySellTradeButton` in mode 2 moves the selected item between the two lists, which is the trade-in; nothing is sold until the purchase.
  - **So the pad's way (0.4.0):** `padbases.cpp` ShipFinal. Before it no pad input reached `ContinueButton`: the name is in no version of the pad's code, and A has been the dealer's own since the first one, on a row the trade, elsewhere `IsWindowControl`, which lacked it. `uiclick::Click` never differed for it: the double-click bit (above) is read by `NN_ShipTrader`'s rows, and `NN_Dealer` has no 0x27 case, so both of that fix's paths came to the same 0x26 (read from the code, not run).
- **Room characters' name card:** while hovered (+0x2F8) the per-frame code (0x4449D0, site 0x444BE8) shows the wide string
  at **+0x2FC**, lines separated by '\n': faction, [role,] name ("Liberty Population / Manhattan Bartender / Bob
  Swaffar", "Liberty Police, Inc. / Detective Kim Bailey"); the player's own character in the room is "Trent" (one line,
  no affiliation). The card is the top-level control **`ToolTip`** (vt 0x5D5F7C): its position projects to the card's
  top-left corner (739, 1022 at 4K = the drawn box's corner; its extents are garbage). **That position is the ToolTip's
  frame translation: +0x3C frame, translation at +0x60 (x, y, z in UI camera space, z < 0)** - measured 25 Oct 2026 at
  4K (VERIFY, instance 8): (-0.0846, 0.0686, -1) projects to 1682, 886, the native box's corner 1684, 889. **+0xA8 is not
  a position in this class** (+0xAC holds 0.625): `ui::ControlRect`, which adds +0xA8 as other controls keep their
  position there, put Kim Bailey's card at y -864 (off the top of the screen). Read +0x60 for the ToolTip
  (`core\ui\gamecard.cpp` TipCorner).
- **The ToolTip's re-placement by the hover code, and moving it** (read and verified 25 Oct 2026, instance 3, SaveC701,
  3840x2160 and 1280x800; code `core\ui\gamecard.cpp` NativeCard): while hovered, the character's per-frame code (0x444C09) passes the box's top-left minus 30 px (x, y -
  30, converted to UI camera space with z = -[0x67DC9C]) and the text to 0x4BE370 -> 0x4BDEA0, which re-places the card
  (0x4BD880 -> 0x4BDA70: clamps it inside the screen, then vt[0x14] = 0x4B5020) **only when the text (+0xF4) or the passed
  position (+0x13C / +0x140, z +0x144) changed** - with the room camera's sway that is every 0.5-1.3 s, so a single write
  of +0x60 is undone then. **Its draw (0x4BDFE0) projects +0x60 itself every frame** (0x4BE0B2 -> 0x417730) and sizes the
  box from **+0xB4 / +0xB8, the text's extents in pixels** (written by the draw from 0x414570; the drawn box measured 114 x
  66 px at 4K for +0xB4 110 / +0xB8 63, "Trent"), shown while +0x6C bit 2 is set (cleared on hover end: 0x4BE390). So a
  write of +0x60 after the frame update and before the UI pass (OnRenderUnderHud) **holds every frame**: 8 shots over 4 s
  of sway all drew the card at the written place, the game's own +0x13C kept updating. Two characters can claim the hover
  (+0x2F8: the pad focus's and the cursor's); the one that placed the card last is the one whose box matches +0x13C.
  The injected DirectInput cursor does not pick a character in a background window (no hover); the game's hover slot
  (`room::Hover`, slot 10) does.
- **A list row's "selected" flag** (text buttons, vt 0x5E614C: `MissionVendorSummaryBoxN`, `NewsHeadlineBoxN`, the
  dealers' `ItemView0N`): **+0x35C bit 0x10** (0x60 -> 0x70 on the row the game selects, 0x70 -> 0x60 on the one it
  leaves; +0x384 bit 2 moves with it; the job board window's +0x378 / +0x44C hold the selected row's index). Measured 25 Oct
  2026, instance 3, SaveC701, by native clicks and a diff of the rows and windows; `uiskin.cpp` SelectionFor.
- **Player Status' faction names are not coloured through +0x348**: every `PlayerInfoFactionNameN` reads 87 C3 E0 FF
  (the default) while the game draws them white / green (SaveC705, 25 Oct 2026) - the attitude colour is applied
  elsewhere (not found); a recolour of the hostile names via +0x348 has no effect.
- **The front-end load screen's controls have no projected extents**: `ui::ControlRect` of `CharSelDesc` gives the list's
  first row's top-left (1560, 510 at 4K) with half 0, `LoadCharacter` a point that is not its centre (1732, 982). [+0x2F4]+0x10 holds four ints
  (729, 968, 296, 494 for Elaine Frazer) that the card's placement starts from - not the card's rectangle itself.
  **Conversation partner:** +0x36C = 1 on the giver *and* on Trent while a talk runs (take the one with an affiliation).
- **Attitude by the card's faction line:** initialworld.ini [Group] ids_name -> nickname -> `pub::Reputation::
  GetReputationGroup`, the player's rep (`pub::Player::GetRep`, 1) and `pub::Reputation::GetReputation(rep, group,
  feel)`: li_n_grp 0.91, li_p_grp 0.65, fc_lr_grp -0.65 (friendly >= 0.6, hostile <= -0.6). **Names are not unique:**
  "Liberty Navy" is both li_n_grp and fc_ln_grp (0.91 / -0.65): such a name counts only when all its groups agree.
- **Job board:** the type word is the hint IDS of `MissionVendorIconFrameN` / `SummaryBoxN` and of the detail's
  `MissionVendorIcon` (13050 "Kill Ships", 13052 "Assassinate"); "Difficulty : n" and "Reward : n" are lines of the detail
  text itself (and of the offer dialog's `OfferDialogOfferText`) - no separate field read.
- **Read from the window work of 6 Nov 2026 (frames and numbers, 1280x800 and 4K):** the text object's +0x24 leaves a blank line out (the welcome text: 156 for seven lines of 26); a line's vt[0x18] gives its size, height second. A room button's +0x333 reads lit on no button; the current room's button is the hotspot whose label equals the room's nickname, as the builder 0x43F2E0 compares it. After a room change a RoomControl of the room before stands for about 0.6 s. A room's actions (RoomControl) do not always stand under the current room's button: on a station's landing deck (DECK the bar's leftmost word) the game centres its three action icons under the bar's middle, about 0.26 H from DECK (Shockwave's 1280x800 frame, 7 Nov 2026). A dealer sets `ErrorHelp` shown again every frame, so clearing state bit 1 does not hide it (the ship dealer's does stay hidden); its position is left alone. An icon button's vt[0x14] does not take the +0x60 position back: the ship dealer's X went 1000 px left; the position property (vt[0xA8] 6, local position +0xA8) moves a button and its hit box. The dealers' slide pauses on its way; the close X's final column is 0.611 H right of the screen's middle at both sizes. Log and Info open at their head: probed, +0x364 (a rich text's pixel scroll, with +0x360 across; 0x5798B0 sets both, the text's origin and the bar) reads 0, +0x408 (its vertical alignment: 0 by the scroll, 1 top, 2 middle, 3 foot) 0. What read as a clipped first line in the walks was tests\game\ship_buy_pad.ps1's own stick push: one step of the pad's scroll. A rich box draws into a bitmap of its own (+0x3E0 x +0x3E4, 1024 x 512 here) and clips there.
- **A text control's lines are drawn from one point (0x4143C0, read 6 Nov 2026):** line i at that point's y + i x the line height, so a control's y is its text's top. Each line goes through 0x4142F0 with a mode from the control's +0x358 (values 1 and 2 are treated apart there; which is centre and which right not read). So a text's left depends on that mode and only its top is safe to use without it.
- **Text controls (vt 0x5E4F24) have no extents:** ui::ControlRect gives their box's top-left point (the anchor), e.g.
  `MissionVendorMissionReward`, `OfferDialogTitle`; the art `OfferDialogBackground` has none either.

## Where each window is made (the doors)
Standing: decompiled 18 Dec 2026 (Ghidra, HDE 0.7.1), nothing seen in game: each door still needs its one confirmation in game.
A door = the function a window's opening passes through, where a hook can see or refuse it. **Both versions:** every door
below sits at the **same address in HDE 0.7.1 and the decrypted vanilla 1.1 exe** (`Install\instances\vanilla11`, MD5
920ED9BD...) and in the upstream HDE exe; each signature (masked per whole instruction: rel32 and absolute addresses `??`;
the shortest unique prefix from the entry) hits **once** in all three (18 Dec 2026, a byte scan of each file). Proof by a
second path, independent of Ghidra: each window's class-name string, its references in `.text` and the 0x59DB20 calls
after them give the same create sites in both exes, and the direct callers (E8 scan) of 0x59DB20, OnButtonClicked, OpenService,
RoomControlNotifyControllers, OpenPanel, RunCommand, StoryStarOnMissionMessage, SetForceMissionLog and 0x471F30 are the same
call sites in both.
The first 96 bytes of every door are byte-identical in the two exes. Of the 1,321 ranges (merged across gaps under 16 bytes) where the two `.text`
sections differ, three touch the functions named here, none a door's entry or a create site: **EnterMenuState** 0x5745D9
(17 bytes) and 0x574890 (a pushed constant: HDE 0x70017, vanilla 0x4F7), **TypeSelect::Slot23** 0x566C2B (HDE `jmp`,
vanilla `jne`), and the chat set-up 0x4691D1 (a pushed 0x7F vs 0x20: the chat lines, `docs\compatibility\flathack.md`). Convention below: the exe's names (`core\flexe.h`,
the Ghidra map); "traced" = decompiled along the whole path; "likely" = one link read only by name or by a byte scan.
- **0x59DB20, the one place every window is made by name** (`WinControl* cdecl(const char* name, const char* className,
  parent, int)`; 89 call sites in both exes): walks the factory list at [0x67DCEC] (node +0xC the class name), calls the
  matching factory's vt[0] and returns the window or 0. Signature (12): `53 55 8B 6C 24 10 33 DB 56 33 C0 3B`.
  **Warning: an observer, not a door.** Returning 0 there is not safe for every caller: **PageOptions::Create 0x573650**
  (the front end's options page) dereferences the result with no null check (`call 0x59DB20; mov edx,[eax]; ...;
  call [edx+8]`, the same bytes in both exes), so refusing `NN_Preferences` there dereferences a null pointer (read, not run). Only that one
  caller is proven unsafe; the other 88 were not each checked, so none is known safe. Use it to see "window X is being
  made" (a backstop that a caller-level door caught every case), refuse only at the doors below.

| Window(s) | Door: address (HDE 0.7.1 = vanilla 1.1), convention | Signature (unique in both) | Callers, ways in | Confidence |
|---|---|---|---|---|
| Six NavBar services (news 2, job board 3, trader 5, ship dealer 7, equipment 8, repair 0xC: the button's type +0x30) | **NavBar::OnButtonClicked 0x440AC0** `thiscall(NavBar*, FNavBarButton*)`; a second click on an open one (bOpen) closes it | 12 `83 EC 38 53 55 56 8B E9 57 C6 85 D4` | NavBarMessage 0x43EE80 (a room button's message 0x26: "Room buttons ignored"), NavBarOpenButton 0x442200 `cdecl(int type)`, itself twice; direct calls (refs.tsv, not decompiled) from CharacterClicked 0x441C70, the room transition 0x441700, ScriptDone 0x441C40 | traced (the last three: likely) |
| Repair, ship dealer (and the slide of news / job board) | **NavBar::OpenService 0x4400D0** `thiscall(NavBar*, FNavBarButton*)`, kinds 2, 3, 7, 0xC; refuses while a NavBar transition runs (then queued) | 12 `53 56 8B D9 57 8D BB 2C 03 00 00 8B` | 10 call sites: OnButtonClicked (8), NavBar::Update 0x43E700 (2: the queued open) | traced for repair / ship dealer; likely the only way for news / job board (below) |
| `NN_Repair`, `NN_ShipTrader` (born) | **NavBar::OnScaleFinished 0x440560** (virtual, slot 0x5CB568), after the button's 0.3 s slide and the background's scale: creates at 0x4407D2 / 0x440856 | 12 `83 EC 10 53 55 56 8B F1 8B 86 A0 00` | the NavBar's scaler only | traced |
| `NN_News`, `NN_MissionVendor` | **RoomControlNotifyControllers 0x44D240** `thiscall(room, -1, 3, kind)` -> **NewsVendorButton::Activate 0x44D4E0** (creates at 0x44D536) / **MissionVendorButton::Activate 0x44D5E0** (0x44D5EE) | 12 `53 55 8B 6C 24 14 83 FD FF 57 8B D9`; 18 `57 68 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B F8 83 C4 04 85 FF`; 22 `6A 00 6A 00 68 ?? ?? ?? ?? 68 ?? ?? ?? ?? E8 ?? ?? ?? ?? 6A 01 E8` | 0x44D240 from OnScaleFinished (kinds 2 / 3, when FUN_00438C00() != 0) and twice from OnButtonClicked (its default case, and a room-switch branch at 0x440B89 that notifies with no OpenService); the Activates only from 0x44D240 (vtable slots 0x5CC098 / 0x5CC0A8) | traced; open: whether a news / job board button can carry the room-switch byte (+1) |
| NeuroNet manager: nav map 0x63, status 0x65, inventory 0x66, log 0x67, chat 0x68, group 0x69, help 0x6A | **NN_MainButton::OpenPanel 0x45CCF0** `thiscall(mgr, WinControl* button, int cmd)` -> slide -> NN_MainButton::OnScaleFinished **0x45D210** (virtual, 0x5CEA18) creates by name at 0x45D3FF | 12 `83 EC 0C 55 56 8B F1 8B 86 24 05 00`; 12 `83 EC 0C 53 55 56 8B F1 8B 86 BC 01` | OpenPanel from NN_MainButton::OnEvent **0x45CAE0** (virtual 0x5CEA30; 12 `55 8B 6C 24 08 83 FD 67 56 57 8B F1`; commands 0x63, 0x65..0x6B) and from OnMoveFinished 0x45D5A0 (a queued open: OpenPanel sees it twice). Keys, the NN buttons and the game's own commands meet in RunCommand 0x5763B0 -> HandleKey 0x576410 (`docs\game\input.md`); that HandleKey reaches 0x45CAE0 through the handler at 0x5CEA30 is likely (its registration not read) | traced |
| Death / mission failed (the log in its death mode) | **StoryStarOnMissionMessage 0x4B9C60**: `SetForceMissionLog(1)` 0x45DCC0, then `RunCommand(0x67, 0)` at 0x4B9F5A -> OnEvent -> OpenPanel(0x67) -> NeuroNetStoryStar::Create 0x4BB810, which reads GetForceMissionLog 0x45DCD0 and builds `LoadAutosaveButton` (its only reference, 0x4BBA24) / `MainMenuButton` / `LoadSavegameButton` | 30 `64 A1 00 00 00 00 6A FF 68 ?? ?? ?? ?? 50 64 89 25 00 00 00 00 83 EC 18 53 56 8B 74 24 34` | NnExitPostShipLostMessage 0x471E80, IClientImpl::SendServerSetMissionMessage 0x5A5BA0. In multiplayer with a captured window it sets the flag and returns without the command | traced |
| `NeuroNetMissionMessage` (popup box) | **NnMissionMessagePopUp 0x48A380** `cdecl` (create 0x48A40C); the cargo demand **CargoDemandOpen 0x48A180** (create 0x48A2EF, `exe::CargoDemandOpen`) | 14 `8B 44 24 04 53 8B 1D ?? ?? ?? ?? 57 50 B9` | SendCommonPopUpDialog 0x53C3F0 (pub::Player::PopUpDialog's vtable slot); CargoDemandOpen from the IClient slot 0x53DB40. The builder MissionMessageBuild 0x48A4C0 sees every box but runs inside its construction: an observer | traced |
| `NN_Preferences` (options) | in game: **NN_Pause DoAction 0x4A7210** `thiscall(NN_Pause*, int code)`, code 4 (create 0x4A743F; deletes the pause window first); front end: **PageOptions::Create 0x573650** (create 0x573677; vt+0x24 of 0x5E2FBC, from EnterMenuState state 10) | 12 `8B 44 24 04 81 EC 04 08 00 00 85 C0`; 16 `8B 44 24 04 56 6A 00 50 8B F1 E8 ?? ?? ?? ?? 6A` | DoAction from NN_Pause's OnEvent 0x4A7070 and PauseMessage 0x4A7130 | traced |
| Front end screens (main menu 1, server select 5, account 6, character select 9, options 10) | **EnterMenuState 0x5743A0** `thiscall(menu FSM, int state)` | 24 `64 A1 00 00 00 00 6A FF 68 ?? ?? ?? ?? 50 64 89 25 00 00 00 00 81 EC 40` | its only caller FUN_00573EB0 (virtual, no direct caller); states other than 1 and 10 read from the page objects each sets | likely |
| `NN_Exit` ("EXIT GAME?") | **0x471F30** `cdecl()`, returns if one exists | 21 `83 EC 0C 56 68 ?? ?? ?? ?? E8 ?? ?? ?? ?? 83 C4 04 85 C0 75 59` | TypeSelect::Slot23 0x566BD0, TypeSelect::OnEvent 0x566FC0, ClientWndProc 0x5B2570, WinMain 0x5B2F50 | traced |
| `NN_Confirm` | **SaveGame 0x487550** (overwrite), **0x4889E0** (pause quit, load / save), **NnConfirmOpenFormatted 0x488A80** (front end) | 12 `81 EC 14 0A 00 00 55 8B E9 8B 85 88`; 12 `83 EC 14 8B 44 24 1C 56 89 44 24 04`; 18 `B8 14 10 00 00 E8 ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 68 00` | the save screen 0x486CA0; DoAction 0x4A7210 and 0x486CA0; Slot23 0x569670 / 0x56C360 | traced |
| `NN_Error` | **0x473C00**, **0x473CB0**, **NnErrorRunModalMessage 0x473E00** | 21 `83 EC 0C 56 68 ?? ?? ?? ?? E8 ?? ?? ?? ?? 83 C4 04 85 C0 75 7C`; 12 `55 8B EC 83 E4 F8 83 EC 18 53 56 68`; 12 `55 8B EC 83 E4 F8 81 EC 18 08 00 00` | RefreshSaveList 0x4877F0; eight front-end / multiplayer sites (0x561560, 0x561790, 0x569670, 0x56C360, 0x573010, 0x5A8770, 0x5A8840, FrameUpdate 0x5B2890); ClientAssertHandler 0x5B0B00 | traced |
| `NN_Prompt` | **NnPromptRunTextEntry 0x473F70**, **NnPromptRunYesNo 0x4740F0** (no direct caller), **NnPromptRunChoice 0x474260** | 23 `55 8B EC 83 E4 F8 83 EC 2C 53 56 57 68 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B`; 12 `55 8B EC 83 E4 F8 83 EC 28 53 56 68`; 23 `55 8B EC 83 E4 F8 83 EC 2C 53 56 57 68 ?? ?? ?? ?? E8 ?? ?? ?? ?? 33` | ConnectToServer 0x572100; -; Slot23 0x566BD0 (Multiplayer) | traced |
| Load / save | **OpenNnLoadSave 0x488970** `cdecl(mode)` (not in `core\flexe.h`) | 21 `83 EC 0C 56 68 ?? ?? ?? ?? E8 ?? ?? ?? ?? 83 C4 04 85 C0 75 54` | DoAction 0x4A7210; the death dialog's LoadAutosave 0x4BC830 and SetProperty 0x4BC110 | traced |
Already signed in `core\flexe.h` and rechecked on the three exes the same day (one hit each, same address): OpenPauseMenu
0x4A75C0 (`NN_Pause`; caller the key dispatcher 0x5B2440 only), OpenDealer 0x477AB0, CargoDemandOpen 0x48A180,
MissionMessageBuild 0x48A4C0, RunCommand 0x5763B0, HandleKey 0x576410. Since: `exe::NavBarOpenService` 0x4400D0 (`sigtool gen`'s
28-byte cut) and `exe::NNOpenPanel` 0x45CCF0 (`check --scan` 453 of 453 right on HDE 0.7.1, hde_upstream, the HD Edition repository's exe,
vanilla11, vanilla11c, vanilla_mp, vanilla11_fluf, frontierspace, fsflsharp), detoured with
OpenDealer as `core\host\uihooks.cpp` kDoorRows, the one door table
HUD 2's docked pages stand in at (`h2_dockfacts.h` Spec); refused there, no bOpen or slide is set (the decompile above).
- **Early or late door.** Activate and the two OnScaleFinished run after the NavBar's or the manager's own slide has run
  and set its open state: refusing there leaves a NavBar or manager that believes a window is open. A refusing door is
  OpenService / OnButtonClicked (NavBar) or OpenPanel (manager).
- **Other makers of the manager's windows:** `NeuroNetNavMap` also by MissionBriefing::Update (create 0x43D45C, the
  briefing's map), `NN_GroupControl` by the chat set-up FUN_004690C0 (0x4698BB), `NN_Inventory` by OpenDealer (0x477AFC, on the Neural Net's panel 0x66,
  the dealer's partner list). `ChatControl` and the other three are made only at 0x45D3FF.
- **Not covered:** a plugin that builds a window through its own factory call (not 0x59DB20) passes no door; FLSharp.dll
  and HudStatus.dll were not searched. The button type +0x30 above is FNavBarButton's; how it relates to the hotspot
  record's type +0x38 of "Room buttons ignored" (5 / 7 / 8 room change there) was not read.

## NeuroNet windows: what each really is
*Read-only research, 7 Nov 2026, no game run.*
Paths relative to FLvibed. Standing: G verified in game (doc), D dump, X decompiled (Ghidra, Freelancer.exe HDE 0.7.1, not run), C FLvibed code, U unverified.
RE = docs\game\README.md; dumps = research\evidence\controller_ui\hud2x_dumps\nn_nn_*_space.dumpui.txt.

### 0. Common
- Manager command to root name (X, NNWindowClose 0x45CFxx and 0x45D210): 0x63 NeuroNetNavMap, 0x65 NN_PlayerInfo, 0x66 NN_Inventory, 0x67 NeuroNetStoryStar, 0x68 ChatControl, 0x69 NN_GroupControl, 0x6A NN_Help. Open window = manager +0x3A8, command +0x3AC (RE:1145, core\game\nnwin.h). Chat/Group slots are 0 in single player.
- Windows are rebuilt at each open (the HUD 2 inputs record, private, line 106, G). Each sits under a hidden NN<name>Button under NN_MainButton (RE:1142, G). Art: CHAR_infowindow.cmp for log/status/info, INV_biginforcard.cmp for inventory (RE:1518).
- Control kinds by vtable (dumps): 0x5E15F4 icon button, 0x5E614C / 0x5E622C text or wire button, 0x5E4F24 text, 0x5E476C rich text, 0x5E4D7C static image, 0x5E55AC scroll bar, 0x5E1764 toggle, 0x5E1924 bar (ItemDamage; CargoBarControl, `exe::VtBar`: +0x330 of how much, +0x334 how much, floats; decompiled), 0x5E4BCC ship view, 0x5E501C edit field.
- The NN key handler 0x45CAE0 returns 0 (refuses open / close / switch) while the pause count 0x667D54 > 0 (X: 0x45CAE0 and 0x45A740 call 0x42D730).
- Every open of the seven passes NN_MainButton::OpenPanel 0x45CCF0 (X, 18 Dec 2026; the same address in vanilla 1.1); they are created by name at 0x45D3FF only, except the briefing's nav map, the chat set-up's group window and the dealer's inventory: "Where each window is made (the doors)" on this page.

### 1. LOG = NeuroNetStoryStar (vt 0x5D5B74; init 0x4BB810)
- Tree (dumps nn_neuronetstorystar_space; X init): StoryStarCloseButton (icon, hint 1033), StoryStarTitle (text, IDS 0x610 "NEURAL NET LOG - EDISON TRENT" in SP, 0x62F in MP), StoryStarHistoryText (rich text 0x5E476C) with child ScrollV_n, MissionButton / LogButton (wire text buttons, hints 803 / 804) with MissionText / LogText (IDS 1576 MISSION, 1577 LOG). Death mode (same class, hud2x_inventory.md:304) adds LoadAutosaveButton, LoadSavegameButton, MainMenuButton and their texts.
- Tabs (X 0x4BBFB0, 0x4BC2A0): byte +0x37C. 0 = LOG tab: entries whose text starts with an asterisk, prefix IDS 1596 "PERSONAL ENTRY:". 1 = MISSION tab: other entries, prefix IDS 1574 "OBJECTIVE:", the entry equal to a ClientObjective(i) gets another style (0x3D0A); empty list: IDS 1039 "No Mission Information". It opens on LOG when RouteList (0x672328) is empty (SP, not death), else MISSION (meaning of RouteList: unverified).
- DATA: global list head 0x672334, count 0x672338; node +8 is a FmtStr (X 0x4BA2A0 adds, 0x4BA0F0 saves). Text of a node = exe 0x4BA860 (FmtStr to wchar; a sibling of exe::FmtStrFormat 0x41C970, not the same). Entries are saved to the server with PackMissionLogData (server vt+0x130). Objectives: exe::ClientObjective 0x4C4FF0, count 0x4C4FB0 (RE:2260; reader hudinfo::ObjectiveLine, core\host\events.cpp).
- FLvibed reader without the control: none for the log list. It could walk 0x672334 and format node+8 with 0x4BA860 (neither is in flexe.h; no signature). Not established: node layout beyond +8 (node[3] == 0x723 and 0x549C are special ids), entry cap. Probe: sigtool the two globals, dump formatted entries.
- Actions: MissionButton / LogButton (click by name; pad padbases.cpp:1535-1541, D-pad L/R when the strip stands), StoryStarCloseButton, ScrollV_n. No per-entry select.
- Skin today: plate "log" (core\ui\winplates.cpp:258), window grown 0.15 H (windowtext.cpp:164; UI_HUD2_SKIN.md:586), row 40 done. Pad prompts padbases.cpp:725-731.
- Hard to replace: the rich-text box and its scroll; the text itself is readable, so a HUD 2 list is easy once the reader exists.

### 2. INVENTORY = NN_Inventory (vt 0x5D0EEC; init 0x47B3E0; message handler 0x479D10 shared with the dealer family)
- Tree (dumps nn_nn_inventory_space): Inventory_Close, PlayerTitle, PlayerCash; rows 1..5: ItemButton N, ItemView0N (row hit box), ItemMesh N (3D icon), ItemName0N, ItemQuantity0N, EquipToggle N (toggle, hint 1062), ItemDamage N (bar), ItemPrice0N (hidden), CargoMissionText N; InfoCard_Info (rich) + ScrollV_n; Inventory_Scroll; Filter_Weapons 8501, Filter_Ammo 8522, Filter_Equipment 8514, Filter_CargoBay 8513, Filter_Commodity 8504; TradeRouteButton (hint 980, opens NN_CommodityByBase, X 0x479D10) with TradeRouteText; Full_Cargobar / Empty_Cargobar / SelectedCargobar, CargoLabel; ShipView_Control (3D ship view, hidden in the dump); Infocard_Title; JettisonButton (hint 3014), Inv_Jettison_Title, JettisonQuantitySlider / Text / Edit, JettisonCancelButton (1593) / JettisonAcceptButton (1594) (jettison verified in game, RE:1381).
- The cargo scan NN_Scanner (vt 0x5D561C) has the same controls (game world, SaveC705, 21 Dec 2026): opened and closed by USER_SCAN_CARGO, the flight goes on, its first filter is the commodities. The filter that is on: +0x330 bit 0x40 of its icon button; the row in hand: +0x35C bit 0x10 of its ItemButton N; with none in hand the card is the ship's own ("SHIP INFOCARD"). Inventory_Scroll's range is all the rows there are, not the last place its top can have.
- Modes: five filters (window +0x32C category 0..4; last choice kept in 0x671CE4, X 0x47F240); inline jettison panel. The Filter_* to category map and the class to category table (0x47E460) are not established.
- DATA: window copy EquipDescList at +0x34C (head +0x350), selected row +0x3A4, selected EquipDesc ptr +0x4F4 (X 0x47E790). FLvibed source: exe::PlayerEquipList 0x672964 (client list; node +8 EquipDesc: +2 id, +4 archetype, +8 hardpoint, +0xC mounted, +0x10 health, +0x14 count; core\flexe.h:237). Existing readers: baseinfo::Equipment() gives arch, count, mounted, hardpoint (core\game\baseinfo.cpp:755-783; health not read, it is node+0x18); hudinfo::EquipName(arch) (hudinfo.h:34); hold: baseinfo::Cargo, ClientHoldUsed, ClientHoldLeft (baseinfo.cpp:321-345, 549); credits: hudinfo::Credits() (hudinfo.cpp:1297); price: the base-market reader in baseinfo.cpp (docked only).
- Actions (X 0x479D10, 0x47F720): mount / unmount = click EquipToggle N, ToggleButtonActivate 0x55CC90 (flexe.h:356) sends the window a message, which calls 0x47F720 (set_equipped / set_hardpoint on the client copy, QueueNN sound, server notify 0x4C6A50; docked equipment dealer 0x4C4540). Jettison accept: the player IObj sub-object vtable slot 0x38 (equipment id u16, count, client id 0x673344) on the selected unmounted item. COMPARE exists only in the dealer (baseinfo::CompareSelected, baseinfo.h:86; docked), not in NN_Inventory. **Mounting is a dock's**: in space the window keeps its EquipToggle N controls hidden (state 0x0A / 0x5A in nn_nn_inventory_space, 0x2B / 0x7B docked in nn_nn_inventory_docked, the dumps' `st`), so a player cannot mount or unmount in flight; FLvibed's page calls 0x47F720 directly and so tests docked itself (nnpage.cpp Mountable, issue 79: before that, A unmounted a gun in flight). All of these are buttons pressable by name through the click route (padbases ClickName): JettisonButton, JettisonAcceptButton, JettisonCancelButton, Filter_*, EquipToggleN, ItemView0N, TradeRouteButton, Inventory_Close.
- Today: plate "inventory" FocusPair (winplates.cpp:254), kInventoryRows (windowtext.cpp:134), g_inventoryFrame. Pad: D-pad ITEM, A USE / MOUNT, X FILTER (equipment dealer only), Y JETTISON, RS INFO, LS click mount box (padbases.cpp:743-760, 1459, 1505). That is the classic HUD's window; on HUD 2 its own INVENTORY page stands in its place (`h2_dockinv.cpp`), COMPARE included.
- Hard to replace: ItemMesh 3D icons and ShipView_Control; the infocard rich text and scroll; the toggle logic (use the game click).

### 3. STATUS = NN_PlayerInfo (vt 0x5D4794; factory 0x4A9100, init 0x4A78C0, draw 0x4A8200, message 0x4A80E0)
- One page, no tabs (RE:1428). Tree (dumps nn_nn_playerinfo_space): PlayerInfoCloseButton, PlayerInfoMainTitle (IDS 931 PLAYER STATUS), PlayerInfoTitle (1586 REPUTATION), PlayerStatsTitle (1600 STATS); six rows PlayerInfoFactionFrame0..5 (wire button; hint 1588 FRIENDLY, 1589 NEUTRAL, 0x636 for hostile), PlayerInfoFactionName N, PlayerInfoUnfriendlyBar N / PlayerInfofriendlyBar N (images), PlayerInfoScroll; 13 pairs PlayerInfoHeading0..12 / PlayerInfoStat0..12; FactionInfoCard (rich, hidden until a row is clicked); NavMapCloseInfocardButton + NavMapCloseInfocardText (hint 811).
- Headings in order (X init + research\game\strings\resources.tsv): 1565 Current Level, 1566 Current Worth, 1567 Next Level Requirement (hidden in MP), 1611 Total Missions, 1601 Total Kills, 1606 Total Time, 1607 Systems Visited, 1608 Bases Visited, 1609 Jump Holes Found, 1610 Fighters, 1612 Freighters, 1613 Transports, 1614 Battleships Killed.
- DATA: faction list = vector of 8-byte pairs {reputation id u32, float -1..1} at window +0x410 (end +0x414, +0x41C visible count, +0x420 scroll offset) (X 0x4A8200). Name = Common.dll Reputation::get_name(id); card = Reputation::get_info_card(id) (X 0x4A8E80); the player group id Reputation::get_id("li_p_grp") (X 0x4A9100). Once a second the draw calls server vt+0x124 (0x67ECD0, client 0x673344), probably the refresh (unverified). The producer of +0x410 and of the stat strings was not found. Save-file origin of the stats: [mPlayer] ship_type_killed, sys_visited, base_visited, holes_visited, total_time_played, rm_* ; total_cash_earned always 0 (research\repos\KnowledgeBase\docs\file-structures\fl.md:43-67; FLUF story_enhancements StoryEnhancements.cpp:110-125).
- No FLvibed reader of rank, worth, kills, stats or the rep list exists (searched core, modules). Candidates: the open window +0x410 pairs and the PlayerInfoStat text controls (string behind +0x334, RE:1397); or Common.dll Reputation::* (not worked out).
- Actions (names): PlayerInfoFactionFrameN shows the card; NavMapCloseInfocardButton hides it; PlayerInfoCloseButton; PlayerInfoScroll. Pad: D-pad FACTION, A SELECT, RS SCROLL, B CLOSE (padbases.cpp:733-737).
- Today: plate "playerinfo" (winplates.cpp:261), kPlayerTexts (windowtext.cpp:135), "skinned, text open" (UI_HUD2_SKIN.md:153).
- Hard to replace: the faction card (rich text); the bars are drawn by raw pipeline calls in the draw (X 0x4A8200); list scrolled by PlayerInfoScroll.

### 4. INFO = NN_Help (vt 0x5D0ACC; init 0x474B90; message 0x475400), "Current Information" (IDS 905; button hint 1392)
- Tree (dumps nn_nn_help_space): PlayerInfoCloseButton (same name as the status window), PlayerInfoTitle, PlayerInfoText (rich 0x5E476C) + ScrollV_n. No sub-tabs.
- Content is not help (X 0x474B90): (a) if the player had a target when it opened (flag 0x66DC58, id 0x66DC54 from CShip::get_target) the target infocard (0x4754A0); (b) else a header with the system name (system name IDS + 0x561) plus the system infocard (0x4A1B50) and zone infocards (table 0x66DC0C, 0x14-byte entries), built as RDL into PlayerInfoText with 0x57E2C0 / 0x57DA40 (IDS to infocard). The zone branch was not read in full.
- FLvibed readers: none for infocard text; system name hudinfo::SystemName (hudinfo.h:38). Calling 0x57DA40 is unverified.
- Actions: close and scroll only. Pad A SELECT (nothing to select), RS SCROLL, B CLOSE (padbases.cpp:740). Skin: plate "help" (winplates.cpp:264), grown (windowtext.cpp:166). Hard to replace: RDL rich text.

### 5. CHAT = ChatControl (0x68), GROUP = NN_GroupControl (0x69): multiplayer; no dump of ChatControl exists
- ChatControl (X init 0x4670C0, art Interface\NeuroNet\Chat\CHAT_background.cmp): HistoryDisplay (MsgWin vt 0x5CFFC4, the chat log), BtnCCClose, BroadcastList and PrivateList (UIScrollTable), BroadcastTitle / HistoryTitle / PrivateTitle, ChatBackground; typed line ChatTextInputDisplay (0x46A3C0). Channels IDS 7030-7035: system, local, group. Lines arrive at exe::ChatFlush 0x46A150 (flexe.h:110; RDL nodes), an existing hook point to read them.
- NN_GroupControl (vt 0x5CF124) exists hidden in SP (dumps root 1, box 0.256 x 0.199): RequestDisplay (rich), BtnAccept / BtnDecline / BtnLeave (text buttons, hints 7040 / 7041 / 7042), BtnClose, AttentionTitle (IDS 7044, Trade and Group Offers). It shows an offer / invite, no member list, but holds the members (+0x340: `docs\game\multiplayer.md` "Players and the group"). Skin row 51 native dialog (UI_HUD2_SKIN.md:165).
- All of section 5 is unverified in game.

### 6. NeuroNet pause (docs\design\map.md "Rules", Pause), all decompiled, nothing run
- FrameUpdate 0x5B2890: Timing::UpdateGlobalTime(dt) only when not paused; UI update 0x59E080 always; the server connection object [0x67ECD0] vt+0x2C() and vt+0x30(dt) only when not paused (vt+0x30 = the server ElapseTime is unverified; RE:92 says Server.dll ElapseTime takes the frame dt 0x667D40).
- Space world update 0x54B000: GamePaused gate 1 wraps object updates 0x541380 (vt 0x174 per object), AnimDB::Update, PhySys::Update, beams 0x540BD0, collisions 0x52FC20, tradelane 0x5135B0, GameOption 0x18 block (0x538390, 0x537C30), docking state 0x54B230, vt+0x6C of the object at this+0xBA0, StarSys update 0x554EB0, texture / matanim 0x41B2E0. Gate 2 wraps 0x541580 (remote physics, MP only). Not gated: UiRender 0x59E300 and the UI, MouseSteer 0x4C7CB0 (its inner 0x4C8680 is gated), loading 0x54A940, render. The HUD block 0x412360 is skipped when 0x42D730.
- Other GamePaused (0x42D740) callers (13 in all): 0x4BB390, 0x4BB680, 0x4BC990 (mission-message / banner UI), 0x4C8680, 0x4CD9D0, 0x4D0490, 0x4F8A20, 0x4F9C20, 0x544D70, 0x558C10, 0x58B060 (text typing), 0x5B2890. FLvibed also calls it: core\game\coreframe.cpp:324,366,481,497,512; modules\controller\src\impl\controller.cpp:146,211; modules\hud\src\hud2.cpp:720; hudvis.cpp:1009-1015.
- The game pause 0x42D6F0(bool): count 0x667D54 +-1; at 0 to 1 in SP also 0x428550 (vt+0x68 on each entry of list 0x667C70 = the sound instances; 0x428040 is the per-frame sound update, runs always); resume 0x428580 (vt+0x6C). The NN manager refuses commands while count > 0 (section 0), which is why the pause blocks or closes the NN window.
- Workable: yes, it looks workable without touching 0x667D54: hook GamePaused 0x42D740 (cdecl bool, 27 bytes, flexe.h:70) and answer true by return address only to the world callers (0x54B000 x2, 0x5B2890 x2, 0x558C10, 0x544D70, 0x4CD9D0, 0x4D0490, 0x4F8A20, 0x4F9C20, 0x4C8680) and false to the UI ones (0x4BB390, 0x4BB680, 0x4BC990, 0x58B060). The NN manager reads 0x42D730, a different function, left alone. FLvibed own fl::GamePaused calls go through the same detour and need a defined answer (decide: the real count, so its autopilot keeps flying, or the hooked one).
- Keeps running: UI, sounds (voices, engine, ambient; call 0x428550 / 0x428580 for a sound pause), dt (the game dt runs through a pause, RE:91), anything on wall time: server clock (pub::GetTime), Timing::read damage stamps, audio-gated comm triggers (docs\design\hud2.md T2 line). If the 0x5B2890 gates are included the in-process server stops (Cnd_Timer, mission scripts, NPC AI, shields use dt); if left out the server runs on while the client world stands still: desync risk (unverified). Docking, undock and tradelane freeze mid-sequence (0x54B230, 0x5135B0). MP unaffected (GamePaused is false there).
- Probe: hook, open a window, read an NPC position and a script event over 10 s, run debug timing (RE:92), check sounds and autopilot.

### 7. Hard to replace with HUD 2 drawing
ShipView_Control and ItemMesh N (3D; hit boxes stay the game), rich-text cards (InfoCard_Info, FactionInfoCard, PlayerInfoText: RDL with own scroll bars), game-scrolled lists (Inventory_Scroll, PlayerInfoScroll, ScrollV_n: drive by scroll name). The log is readable from its list (easy).

### 8. Known bugs and gaps
Duplicate names (PlayerInfoCloseButton in status and info; ScrollV_n numbered per session; hud2x_inventory.md:350-353); a close is dropped during slides (RE:1310; padbases holds B); first click after a close may do nothing (hud2x_inventory.md:254); issue 30. (HUD 2 opens its own pages in these windows' place: `modules\hud\src\h2_dock*.cpp`.)
Not established: producer of status data and stats strings; log node layout; INFO zone branch; ChatControl / group member list in MP; Filter to category map.
