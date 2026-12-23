# The interface family (NeuroNet / FlControl): controls, messages, menu screens

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *UI*: The banner's pump · Objective banner · Fonts · The game's text is not ASCII, and the faces differ · Flight HUD top centre · The flight HUD's roots and hiding them · What a hidden root loses · The alerts · The nav map's labels · Six top-level controls hold the whole flight HUD · The state byte · The contact list lays out its children only when the... · The 3D views belong to the panels' owners, not to a child · The views on vanilla 1.1 · The hover help · A background game computes no hover · The NeuroNet windows are inside NN_MainButton · The NeuroNet's window manager · The cruise line · The arrival / zone line · The control list is a ring with a sentinel head · Targetable_Objects' children are the HUD's alert icons · A trade lane ring's name on the target panel / contact list · The NeuroNet box's owner · "Unknown ..." names · Not the game's · The arrival line's house and HDE's plugins · The target view needs the target panel shown once per target · The option table and HD Edition's HUDless · The option table · HUDless.dll
- *Room buttons ignored*
- *The NeuroNet windows by their own calls*: InvSelected 0x47E790 · Mounting is a dock's · The map's marks without a size of their own · StatusFactionCard 0x4A8E80 · GamePaused
- *Screens: the NeuroNet text, verified in game*: The log's store and text · The job board's store · The news' store · The reveal · The ACCEPT button · HUD 2's borrowed board · The bar's offer dialog · The mission message box · Not run
- *Menu screens on the pad*: Load / save lists · The save lists at HUD 2's text size · The save lists' dates · The save lists' cut names · Save description · Chat · Text entry · The confirmation NN_Confirm · The multiplayer LAN / INTERNET prompt · The multiplayer character create · The multiplayer chat log and the CHAT / GROUP tabs · The chat line's recipient and the CHAT window in HUD 2 · The keyboard on the quit and confirm boxes · The Options screen's rows · The game's arrow on the pad · The session's mode per save · Speedrun mode · The mission message box · One box for every popup · The game's stale-button bug, fixed by FLvibed

## UI (NeuroNet / FlControl family)
| Address | Meaning |
|---|---|
| 0x67DBE8 | flat linked list of ALL controls: node {+0 prev?, +4 next, +8 FlControl*} |
| FlControl | +0 vtable, +4 parent, +8 next sibling, +0xC first child, +0x14 name len, +0x18 name[32], +0x3C 3x3 matrix, +0x6C state (bits0\|1 visible, bit3 enabled), +0xA8 pos (Vector, relative to parent), +0xB4 box half extents (hit size), +0xCC hint ids, +0xD0 mesh path (char[0x100], under DATA) |
| 0x67DBF8 | UI camera: +4 3x3 rotation (identity), +0x68/+0x6C pixel center, +0x70/+0x74 half width / height, +0x78/+0x7C scale (±2800 at 2160p), +0x98 fov x (deg), +0x9C fov y, +0xA0 aspect, +0xA4 near (0.1). pixel = center + scale × (pos.xy / −pos.z). Built at 0x59D5A0 with fov 27.216 (push 0x41D9BA5E into 0x40F8C0: +0x78 = half width / tan(fov), +0x7C = −(half height / (tan(fov) / aspect))). **Vanilla 1.1 fits the interface to the width, HD Edition to the height** (17 Nov 2026, SaveC701 docked at 1280x800, `peekf 0x67DC60 8`): vanilla +0x98 27.216, +0xA0 1.6, scale 1244.45 (the 4:3 frame 960 px tall, its top and bottom 80 px cut: the game's room bar above the screen at a dealer, the Options screen's MAIN MENU under it); HDE scale 1037.04 (frame = 800). FLvibed's plates round the game's controls follow it: `core\ui\uiscale.h`. **HD Edition's fit is JFLP's, at run time** (read 18 Nov 2026 in adoxa's `jflp.c`, jflp.dll 1.27 source, `research\tools\adoxa\jflpsrc\`; HDE's exe file still holds `68 5E BA D9 41` at file 0x19D5FC): its `Resolution()` (hooked at 0x424AD4) writes the immediate at 0x59D5FD = atan(ratio / 2 / (4/3 / 2 / tan 27.216)) on every change of ratio, the gauges' width double 0x5D7E58 = 4/3 / 8 / ratio, and points about 35 reads of the screen's width (`[0x610850]`: fonts 0x412E8B, 0x415C26 .. 0x41739D, mouse 0x41D9C3 / 0x41FB6A / 0x41FBDE / 0x41FDB7 / 0x41FE23, nav map 0x499A3B, contact-list clip 0x4D34FA / 0x4D37D6, crosshair 0x4F211F / 0x4F2141, ticker 0x4A5CBC) at a DWORD holding H x 4/3. FLUF's `WidescreenSupport.cpp` writes the same 0x59D5FD. Vanilla 1.1 has neither. **The angle comes back at every entry to space** (read 18 Nov 2026, seen in game on vanilla 1.1 the same day): 0x54AB40 calls 0x549830 (ECX = 0x678B98), which reads cameras.ini and hands `[WinCamera]`'s values to the UI camera's vt+0x4C = 0x40F5F0 (`fovx` x 0.5 -> +0x98, then the scales); JFLP / FLUF answer that read (0x40F617, the `atof` call) with the fitted angle. 0x40F8C0 (thiscall(camera, fov x)) sets the angle and the scales from the camera's rectangle; SetupScreen re-rects the UI camera through 0x59DCC0 -> CamSetRect, keeping +0x98. FLvibed's fit for vanilla: `modules\display\src\interfacefit.*`, `docs\game\engine.md` "The interface's fit" |
| 0x4BDD40 | camera: pixel → direction (this=camera, out, x, y) ; ray normalized by 0x41A390 |
| 0x67DBCC | current mouse ray (normalized Vector) |
| 0x59DD80 | `FlControl* __cdecl HitTest(const Vector* ray)` — topmost visible+enabled control, uses each control's vt[0x10](ray) and priority vt[0x6C]. Prologue `sub esp,8; mov eax,[0067DBE8]` (8 bytes) |
| 0x67DCD8 | hovered control (vt[0x3C] enter, vt[0x38] hover, vt[0x40] leave with the ray); 0x59DAA0 returns it |
| 0x59E080 | per-frame UI update (computes hover); 0x59E300 UI render (FLUF hook) |
| Neural Net hull / engine warnings | (verified in code 19 Oct 2026) the player ship's hull damage handler (0x545FBA..0x546038) plays NNVoice `hull_breach_imminent` ("HULL BREACH IMMINENT", id at 0x678B50, via 0x489E80) once when the relative hull (CSimple::get_relative_health) drops below the float at 0x5DFB40 (0.2; exe::HullCriticalFrac), flag ship +0x154 set; the flag clears when the hull is back at or above it. `engine_critical` (0x678B4C) plays when a damaged collision group of the player ship (CArchGroup type bits 0x3F00) drops low (0x545A15). Both are subtitled in the NN column (danger severity) |
| NPC names | (verified 20 Oct 2026) a ship's pilot name is its reputation's name record: Common.dll `Reputation::Vibe::GetName(rep, FmtStr& name, FmtStr& short, const u16*& cached)`; when nothing is cached Freelancer.exe 0x41D440 formats `name` with **0x41C970** `int thiscall(const FmtStr*, wchar_t* out, int maxChars) ret 8` (exe::FmtStrFormat: loads the template string - 16163 "%s0 %s1" - and fills in the values) into 24 characters (0x41D516 `push 18h`) and caches it with SetName: a long name stays cut at 23 in the cache and everywhere that reads it ("Rookie Robert Washingto"). The FmtStr may hold it whole, without a prefix the cache may carry ("Escort 1 ", "Transport DSE "), and its template runs on past the name ("%s0 %s1 %s2 %d0": a call sign, " Black 17" or " 0"). **An encounter's pilot has no name there (seen in game 6 Nov 2026, `repnames`):** the record reads "Rogues Raiders Silver 12" while the cache reads "Rookie Thomas Carmichae": rank, first and last name stand only in the cached text. FLvibed finishes the last word from faction_prop.ini's `lastname` pools when one surname alone fits: `core\game\namecut.h`. NPC names come from faction_prop.ini `firstname_male` / `lastname` string-id ranges (FmtStr::append_string x2). FLvibed: space::RepName, spawner names its ships the same way |
| HUD_DamageIndicator | **the HUD's hit-direction arcs** (verified 19 Oct 2026): instance [0x674A10]; 4 arcs, intensity floats at +0x38C, +0x3B8, +0x3E4, +0x410 (+0x410 = the right arc, seen in game; each covers ~90 deg), cap 1.0, fade over ~1 s. Inputs: 0x4D6F10 thiscall(source point) - ahead of the ship = no arc, roughly straight behind = +0.35 on all four, else +0.7 on the arc toward it; fed by 0x4D6CD0 (from 0x545ED0, vtable slot 0x1A4 of the player's ship class 0x5DFD6C: a round hit; source = hit point + 1000 x the round's velocity backwards) and 0x4D6F00 (from 0x5363F2: an explosion within its radius of the player, its centre). 0x4D6D40 thiscall(point): contact hits (0x545E90, slot 0x1A0: collision physics 0x525480). So the arcs only show off-screen sources; FLvibed hooks 0x4D6F10 / 0x4D6D40 for the exact point (exe::DmgIndSource / DmgIndContact). **Not every input is damage** (25 Oct 2026, HUD 2 FIX2, instance 5, SaveC705 vs Rogues): source reports (kind 1) came with no hull or shield change within 0.5 s (3 in one fight; the explosion path 0x4D6F00 feeds the indicator for any blast within its radius), so HUD 2's hit flash pairs a report with a hull / shield drop |
| 0x59E300 | **UI pass** (verified 19 Oct 2026): returns at once while [0x67DCF0] > 0; sets the UI camera 0x67DBF8, draws every visible control of 0x67DBE8 (sorted by +0x70 layer / +0x68 depth, vt[0x34] draw) - the whole space HUD included - then 0x417F10, 0x563AF0 and the cursor 0x41F150. Called by each state's frame after its 3D scene; in space 0x54B0C2..0x54B123: camera (state +0xBA0) update, BeginScene check 0x424F30, the world draw (0x4EC400, camera vt[0x78]), then 0x59E300. Its entry = between the 3D scene and the HUD (FLvibed's under-HUD draw point) |
| 0x59DA10 | `FindControl(const char* name)` |
| 0x59DB20 | CreateControl(name, type, a3, a4) (FLUF); 0x5A0C90 etc. create button/text/... (FLUF AbstractVanillaInterface). **Refusing a window here (returning 0) is unsafe:** PageOptions::Create 0x573650 uses the result with no null check (decompiled 18 Dec 2026, not run); an observer only, see `docs\game\windows.md` "Where each window is made (the doors)" |
| vtables | 0x5E15F4 NN icon button, 0x5E622C text button, 0x5E614C MMOk button, 0x5E476C text, 0x5E4F24 title text, 0x5E4D7C static image, 0x5CB584 NavBar, 0x5D462C NN_Pause, 0x5D24F4 mission message |
| front end | 0x5E2844 main-menu button (static objects 0x67B804/0x67B8F4/0x67B9E4/0x67BAD4/0x67BBC4 = New/Load/MP/Options/Exit; root 0x67B780): translation +0x60, rect (w,h) at +0xB4 spanning right/down. 0x5E5AF4 front text button, 0x5E58D4 label, 0x5E5CB4 list column (rows internal), 0x67AE10 load-game root |
- Names seen: base nav bar `ButtonControl1..5` (top row: services/launch), `RoomControl1..n`,
  NeuroNet buttons `NNNavmapButtonRoot`, `NNInventoryButtonRoot`, `NNMissionLogButtonRoot`,
  `NNPlayerInfoButtonRoot`, `NNHelpButtonRoot`; tutorial popup `NeuroNetMissionMessage` with
  `MMOkButton` (the exe also names `MMYesButton`, `MMNoButton`, `MMLaterButton`: pub::Player::PopUpDialog's `buttons`
  bits 0x1 YES / 0x2 NO / 0x4 LATER / 0x8 OK; the story's tutorial boxes are 0x8; verified 26 Oct 2026 in M01 on
  vanilla 1.1 and HDE 0.7.1: `uiclick` on MMOkButton closes the box in space and space-ui. With the pad flying, the
  cursor is the crosshair, so the box does not switch the mode to space-ui: find it by its buttons, not by the mode); pause menu `NN_Pause` with `PauseButtonBox0..4`; save dialog `LoadSave_*`.
- Space HUD controls (hit-testable): ManeuverButton0-3, ManeuverCruiseButton, contact list icons +
  filters, TargetScan/Comm, NextEnemyButton, HudRepair/UseBattery/Loot buttons, HudWeaponGroupButton ×3.
- Lists: in-game load/save list column vt 0x5E5F9C, front end 0x5E5CB4. A double click (two clicks within
  GetDoubleClickTime) on a row loads it. Lists do not react to arrow keys. Hit rows as fractions of the
  render height H: front end row 0.0318·H, first row hit center 0.5H − 0.2593H; in game row 0.0290·H, first
  0.5H − 0.2391H (hit cells sit half a row above the drawn text).
- Base launch: planets have a sub-button (RoomControl under the Launch Pad room icon) that only appears
  when the story allows launching.
- **The banner's pump (decompiled 7 Nov 2026; the tab gap seen in game):** `exe::ObjectiveBannerPump` 0x4BC990 (per frame from
  0x45C8C0) creates MissionObjectiveWindow (vt 0x5D5A8C, init 0x4BB270 plays ui_new_story_star, id 0xF of 0x6149E8) while no
  banner stands (0x672400), an objective is queued (0x672328 / count 0x67232C), no NN window is open (NNManager +0x3A8,
  0x45A470) and no dealer / repair / news / job board window. An NN window opening early aborts the banner (+0x338) without
  popping its entry, so the pump made it again in every tab step's gap frame (issue 43: released 0.4.5 popped it on all six
  steps). MissionLogMoveTo / FromNNWindow (vt 0x5D5DD4 / 0x5D5EAC) are side effects of the banner's death / birth
  (0x4BB1E0 / 0x4BB270), silent. FLvibed's detour stays quiet while an NN window or a HUD 2 page stands and 0.4 s after.
- **Objective banner (19 Oct 2026, in game):** the HUD's typed objective text at the top centre ("FLY TO RESEARCH
  STATION WILLARD", 0.17-0.225 H) is the text control **"MissionObjectiveText"** (vt 0x5E4F24), created at 0x4BB270
  through the text-control factory 0x5A0E30 with the fonts.ini nickname "MissionObjective" (Agency FB, 0.06 H) and
  stored at +0x33C of its owner. It exists (visible, `uiclick::FindVisible`) only while the banner shows: ~4 s after a
  load, longer in flight as it types; it also comes on each objective step and with USER_DISPLAY_LAST_OBJECTIVE (0x6E).
  Standing, its window's address is at 0x672400 (`exe::ObjectiveBanner`); its visible update 0x4BB390 times and deletes it, so it is
  hidden by state bit 1 alone: gone on its own after about 2 s, the next one made as usual (held world, SaveS006, 9 Dec 2026).
  **What shows it (disassembled 23 Dec 2026):** a new objective; the player's key (0x6E -> 0x45CAE0 -> 0x4B9B40, only while one stands, the
  queue is empty and no banner shows); every 180 s without a new one the mission itself, not the interface (Content.dll
  `FMissionObject::UpdateObjectiveTimer` 0x6F1B4F0 sends the objectives again); and two lines that are no objectives: GAME SAVED (id 1890), a new
  level (id 979). The pump's one caller is the NeuroNet box's update (0x45C8C0), which stops while `hudvis` hides the box in flight: seen in game, a
  queued objective waited there for the whole flight; `hudvis.cpp StepNeuralNet` calls it instead. A showing is a new window or its fade-in byte +0x331 set again (constructor 0x4BD170): `hudinfo::Banner`.
  The other user of the font, 0x48EE82, is the nav map's "MissionBriefingText". (A memory scan found the uppercase
  text only in the shared wide scratch buffer 0x66DC60 and short-lived heap copies.)
- **Fonts:** `DATA\FONTS\fonts.ini` [FontFiles] lists the game's font files (AGENCYB / AGENCYR / ARIALUNI.TTF);
  [TrueType] nicknames map faces and heights (fraction of the screen height): HUD and labels Agency FB (HudSmall
  0.029 in HD Edition, 0.030 in vanilla 1.1, ItemName 0.035, MissionObjective 0.06), body text Arial Unicode MS (ListText / ToolTip 0.03).
- **The game's text is not ASCII, and the faces differ** (read 6 Nov 2026 from the string tables of HDE 0.7.1 and GDI's glyph indices): U+2019 stands in 1343 strings,
  the guns Death's Hand, Gaia's Savior, Rowlett's Revenge and Thor's Hammer among them; also U+2013 / 2014 / 2018 / 201C / 201D / 2022 / 2026, German, French and
  Spanish letters, U+2007, U+200A, U+2074. Agency FB holds Latin-1, those marks and ten letters of Latin Extended-A; no arrows, no superscripts, no Cyrillic. Arial Unicode MS
  holds all of it. GDI's `TextOutW` draws some of what Agency FB lacks from another font (arrows, CJK) and its empty box for the rest (U+010D, U+0416, U+2011). `core\game\glyphset.h`.
- **Flight HUD top centre (HDE 0.7.1, 16:9, measured on 4K frames):** the maneuver bar ends 0.086 H; a small box
  hangs under its left end to 0.153 H.

### The flight HUD's roots and hiding them
*HUD 2's switch; verified 25 Oct 2026, HDE 0.7.1; code `modules\hud\src\hudvis.*`.*
- **What a hidden root loses (5 Nov 2026; decompiled, the rows marked in game):** 0x59E080 calls a top-level control's visible update vt[0x2C] with state bit 0 set, its
  hidden update vt[0x30] with it clear, and never reads bit 1; the UI pass draws only with bit 1. A modal short-circuits the loop: under one, the other roots get no update, classic too.
  `hudvis` clears both bits, `uiskin` bit 1 alone, so a window the skin hides keeps its update. **The contact list is built in its DRAW** (0x4D24B0 calls 0x4D0490 every 3.0 s in vanilla 1.1, every 1.5 s in HD Edition - the float at 0x5D7964, `exe::ContactListEvery` - or when dirty; decompiled 23 Dec 2026, its sort 0x4D4340 / 0x4D4820: nearest first, by the distance to the surface; the formation list of panel mode 2 unsorted; window + 0x400 the filter, 0 important, 1 ships, 2 solars, 3 loot, 4 all; HUD 2's target list and the pad's picker show its order, `core\game\contactlist.h`) and
  `USER_NEXT_TARGET` / `USER_PREV_TARGET` walk it (0x4D3E30): **in game, under HUD 2 they did nothing** (`down->0`) until `hudvis` built the list itself (`exe::ContactListBuild`, thiscall on window - 0x38, P11e2; the keys walk from the current target, so with none they do nothing on classic too); clearing bit 1 alone does not bring them back. The objective banner ends at 4 s under HUD 2 and classic alike, after a load. A ring targeted at 15 km stays in both; after a kill "no target" in both.
  Table: the HUD 2 inputs record 4 (private).
- **The alerts:** `MissileAlert`, `TrailAlert`, `RadiationAlert`, `LagAlert` are children of `Targetable_Objects` (constructor 0x4E8FE0; update 0x4EC450). In game: `RadiationAlert` stands at about 0.77 W, 0.11 H at 16:9, draws over the nav map, the pause and the death dialog, and toggles on under the pause.
- **The nav map's labels** (5 Nov 2026, in game): 0x499C20 places them, in views 0 and 1, at (x / +0x4A8) x 0.2, (z / +0x4AC) x 0.18, constants that do not follow the box +0x418 / +0x41C; writing those fields x 0.468 / box makes them follow. +0x4A8 is rewritten on a return from the universe view (112000 in New York). The map is a new object at every open. `+0x84 = -1` takes its frame off, bit 1 of the windows at +0xBB8 / +0xBBC their art. White in the Political map is the game's "neutral".
  The filter ALL is not the union of FRIENDLY and HOSTILE (11 Nov 2026, the game's own map, `navskin native on` + `navnew off`, New York): Political ALL drew large white zones, FRIENDLY one green zone; Patrols ALL drew white paths, FRIENDLY green paths elsewhere. FLvibed's map drew the same sets (issue 61; the report's Hamburg, where Patrols ALL drew nothing, was not reached). Confirmed with FLvibed's HUD module off (`-Modules subtitles,controller,hud=0`). The Legend (layer 4) draws its swatches and icons in the box's units, fixed on the screen, and its words as the window's own text, which moves with the window: with the module off every word stands beside its swatch; windowtext's 0.05 H drop of the map window put each word a row below its swatch.
  The zones' draw (15 Nov 2026, decompiled; issue 61): 0x49DCC0 (layers 1, 2, 3, 5) calls the builder 0x49C740 (`exe::NavMapZoneBuild`, returns a flag in al) and draws one triangle list with blending on: vertices +0xEE0 (x, y, z, D3DCOLOR; 16 bytes) count +0xEE8, 16-bit indices +0xEE4 count +0xEEC, at most 6000 vertices (0x49D98E). Each zone's colour is the palette's by the averaged group feeling (0x45A650: below -0.6 hostile, 0.6 and above friendly, else neutral white FF FF FF FF), packed with its alpha at 0x49D963 and written to every vertex at 0x49D9CF; layers 1 and 2 skip the alpha scale. The palette is shared with the HUD (contact list, indicators). The filter (`exe::NavMapZoneFilter` 0x6720A4, set by the handler 0x493680 at 0x493E55 / 0x493ECE / 0x493F42) is tested by the build at 0x49CD3B on that same averaged feeling: 0 (the ALL button +0xC5C) keeps only the neutral zones, 1 (+0xC60) only hostile (<= -0.6), 2 (+0xC64) only friendly (>= 0.6), any other value every zone; so the game's ALL is "neutral only", not the union (decompiled 15 Nov 2026; in game, instance 11, SaveC706: FriendlyFilter wrote 2, HostileFilter 1, and HUD 2's ALL drew the green Newark zone over the white that the game's ALL leaves out). HUD 2's map builds ALL with the filter at 3 (every zone, each in its own colour), puts the neutral triangles first so friendly and hostile lie over them, and outlines the edges only one triangle has in each zone's colour (`uihooks::InstallMapZones`, navnew DrawZoneEdges); the classic HUD keeps the game's draw. Why ALL reads as a white blob: the inhabited zones list police plus many trading houses (e.g. HDE li01.ini Zone_Li01_001_Planet_Li01_01: li_p_grp, gd_bh_grp and a dozen co_* groups), so their averaged feeling lands in the neutral band and the game fills them opaque white (alpha 0xFF) over the few friendly and hostile ones; HUD 2 sets the neutral vertices' alpha to 0x30 (political) / 0x90 (patrol), the colours staying the palette's (in game 15 Nov 2026, instance 11, SaveC706: New York's two large zones grey, the green Newark zone and the red and green patrol paths read over them; New York shows no hostile political zone at that save).
  A zone's factions (decompiled 15 Nov 2026, issue 61): the build's zone loop (0x49CC94-0x49CD00) takes the zone object (its esp + 0x1180) and sums, for i below vt[0x64]() (an int), the i-th faction from vt[0x68](i, u32* group, float* weight) (bool) weighted by Common's `Reputation::Vibe::GetGroupFeelingsTowards(const int& vibe, const u32& group, float& f)` (cdecl, 0 = ok; through the import 0x5C63BC at 0x49CCC5), vibe = 0x4C4670's result (the player's, esp + 0xF4); f = sum(weight x f) / sum(weight), 0 / 1 when none. It then calls the palette 0x45A650 (`exe::NavMapPalette`, cdecl(u32* colour, float f): f <= -0.6 hostile [0x679BA8], >= 0.6 friendly [0x679BAC], else neutral [0x679B84]; its bytes are R, G, B, A in memory, packed into the vertex's A R G B at 0x49D963; in game at SaveC706: green 3B BF 1D, white, red BF 1D 1D) once per zone it draws (0x49CE39, colour = esp + 0x38) and appends the zone's vertices after it, so +0xEE8 at that call is the zone's first vertex. HUD 2's map hooks that palette call to read the zone's MIX (weights summed by the player's relation to each faction, `core\game\zonemix.h`): one-relation zones keep a solid tint (neutral faint), mixed zones are filled in the dominant relation's colour and outlined in it; on the political layer's ALL the fill is HUD 2's influence cells instead: hexagons laid over the zone, each coloured by who the spawn simulator (the game's own encounter spawning, run on the mods' data in the running install) finds operating there, the neutral zone fill left out under them (`uihooks::InstallMapZones`). In game 15 Nov 2026 (instance 11, SaveC706): 9 of New York's 10 political zones are mixed (e.g. 0.64 friendly / 0.36 neutral, 0.25 friendly / 0.75 hostile); none of its 49 patrol paths is (each lists one faction).
  Which zones the layers draw, and what a zone's factions are (15 Nov 2026, decompiled 0x49CBD2-0x49CC6C and measured in game, New York at SaveC706, issue 61): political (layer 1) = zones with vt[0x64]() > 0 and vt[0x70]() false, patrol (layer 2) = those with vt[0x70]() true (the ini's path zones, `path_label`); both only when the map's byte +0x87E is set or bit 1 of the zone's flags (0x4C4DA0 by the zone's id vt[4](), or vt[0x80]()) is (read as "discovered", not tested). The zone's id is CreateID(nickname). The faction list is the zone's ENCOUNTER table flattened: every `faction = group, share` line of every `encounter =` of the ini zone, in file order (10 political and 49 patrol zones compared with li01.ini: no difference), so the average ignores each encounter's chance and the zone's density; the group id is the 16-bit faction hash (table of 0x1021 built high bit first, h = (h >> 8) ^ T[(h ^ c) & 0xFF] from 0xFFFF over the lower-case nickname; li_p_grp = 0x83AF). These are population zones, mixed and overlapping (pop_type Background under trade lanes under base clusters), not per-faction territories: New York's two big zones are `zone_li01_pop_ambient_nw` (fc_lr_grp 0.75, li_p_grp 0.25) and `_ne` (fc_lr_grp 1, gd_bh_grp 1).
  The Legend's icons are one textured quad (11 Nov 2026, read and measured): 0x4926D0 builds `Interface\NeuroNet\NavMap\NewNavMap\NAV_legend.3db` once into +0xC20 (handle -1 until then), places it at +0x81C (0, 0, -0.71) by DALib's `IEngine` vt[0x8C], and scales its orientation (vt[0xA0] read, vt[0x9C] write, vt[0x6C] update) x 1.175 and y 1.5 (0x493184); the map's camera +0xC80 draws it, square per pixel (focal 1019.87 px both axes at 4K), in the game's square box (0.468 x 0.468) and viewport (1048 x 1049 px). The quad is 0.3119 x 0.2759 half across (VMeshRef) and its 1024 x 1024 texture holds square icons (swatches 56 x 56 texels, column at u 0.156), so every swatch stood 0.886 as wide as tall: measured 0.87-0.91 in the game with the HUD module off at 3840x2160, 1280x800, 1600x1200 and 2560x1080, the same at each aspect. FLvibed's map sets the quad's x scale to y x 0.2759 / 0.3119 and moves it so the column stays (navnew SquareLegend).
- **Six top-level controls (parent 0) hold the whole flight HUD:** `HUD_Maneuvers` (the maneuver bar, the cruise box,
  FLvibed's autopilot button), `NN_MainButton` (the NeuroNet box), `HUD_Target` (the target panel), `HUD_ContactList`
  (the contact list and its filters), `HUD_Status` (the status / weapon panel, nanobots, batteries, the weapon groups),
  `HUD_Core` (the gauges). A seventh, `HUD_CruiseProgress`, draws the cruise line under the reticle. Not under them (kept
  by HUD 2): the comm window (vt 0x5D764C, unnamed), `HUD_Waypoint`, `Targetable_Objects` (the indicators, vt 0x5D9454),
  `HUD_DamageIndicator`, `MsgWin` (chat), the scanner window `NN_Scanner` (top-level, opened by USER_SCAN_CARGO).
- **The state byte (+0x6C):** bit 1 = drawn and hit-testable; bit 0 alone does nothing visible (clearing only bit 0
  keeps the control drawn; bit 1 alone hides and disables it); bit 3 = enabled. A parent's cleared bits hide its whole
  subtree (the panels draw their children: the base panel draw 0x4E7890 walks +0xC / +0x8 and calls each visible child's
  vt[0x34]). **The game re-shows `HUD_Maneuvers`, `HUD_ContactList` and `HUD_CruiseProgress` every frame** (their bits
  were set again each frame: measured rewrites = frames); the target, status, NeuroNet and gauge roots stay as written.
- **The contact list lays out its children only when the target panel's mode changes** (19 Nov 2026, the form label fix; HDE
  0.7.1 disassembly, matches Freelancer-Decomp `hud_contact_list.cpp` Render / UpdateInactive): its render 0x4D0170 shows
  the root every frame and keeps the last mode at window + 0x40C (0x4D01B0); mode 0 shows the five filter buttons and
  hides `FormationTitle` ("FORMATION", window + 0x410), mode 2 (the target panel's FormationList) the reverse; the game's
  own hide (mode not 0 / 2) writes -1 there (0x4D018A). Its update while inactive 0x4D3DD0 shows the root with EVERY child
  (0x5A0C30(0) at 0x4D3E08). In game (instance 5, SaveC706sky): under HUD 2's hide `FormationTitle` read state 0B (shown)
  from the first frame, and a live switch to classic showed "FORMATION" over the buttons; `hudvis` Restore now writes the
  -1 as the game's hide does. Both show the list only in mode 0 or 2, and `HUD_Target::GetMode` 0x4E5470 says 3 until the
  target panel's opening slide is done (owner +0x4D0 set, +0x37C clear); that needs the panel's own update, so with the panel
  hidden from a load on, the game never shows the list (bench world, 20 Dec 2026): `hudvis` builds the rows whenever it does not draw.
- **The 3D views belong to the panels' owners, not to a child:** the panel control is the owner's sub-object at +0x38;
  the base draw calls the owner's vt[0x38] right after drawing its background child (+0x494, when +0x498 is set). Target:
  `exe::TargetViewDraw` 0x4E3C90 (needs the target +0x398 and +0x648 == 1); the player's ship: HDE's `HudStatus.dll`
  replaces the status owner's slot (vanilla's is the empty stub 0x401E90). **Called directly on the owner while its panel
  is hidden, a view draws alone** (no panel art). Its rectangle = owner +0x4B4 (centre x, y, z = -1 in UI camera space)
  and +0x4C0 / +0x4C4 (half extents, 0.11 natively), read at every draw: 0x4E70E0 projects the rectangle and sets the view
  camera's viewport (+0x3B8) - shifted by -0.0125 x the screen width (48 px at 3840, its argument), so a requested centre is
  moved right by that. Writing the fields moves and scales the view live; put back, the panels draw as before. The view's
  object fills ~45 % of the rectangle. (Moving the background child's +0xA8 or zeroing its matrix +0x3C changes nothing:
  the panels' images are placed when the HUD is built.)
- **The views on vanilla 1.1 (FIX-VIEWS, 25 Oct 2026, instance vanilla11b + HDE instance 4):** the target view draws only
  while the target owner's **view mode +0x648 == 1** (setter 0x4E5460 thiscall(int), getter 0x4E5470); the game sets 1
  only when the player picks a target in the contact list (0x4CFE76, through the global target owner 0x674B04); the
  constructors write 0 - on vanilla the mode stayed 0 (targets from keys / FLvibed), so TargetViewDraw returned at once
  (HDE's was 1). +0x648 / +0x534 (the selected subtarget) / +0x594.. are the target class's own fields (its constructor
  0x4E08xx; the status class 0x4DA1xx shares only the base 0x4E6020). The base (both panels): +0x398 watch holder (the
  status owner's = the player's ship, object id 10, on vanilla too), +0x3A0 scene, +0x3B8 view camera, +0x4B4 rectangle.
  HDE's HudStatus.dll's view (its vt[0x38] replacement, 0x5D85F4) = option 10 (0x5792B0), RenderGetInt(0xBA2 viewport),
  ViewSetViewport 0x4E70E0(maintainer, 1, -0.0125f), ViewPrepare 0x4E7070 (scene + parts coloured by health, 0x4E6CB0),
  (holder - 8)->vt[0x10]() = the engine object, ViewDrawObject 0x406510(owner + 0x3A0, owner + 0x3B8, object),
  RenderSetCamera(UI camera 0x67DBF8), RenderSetViewport 0x421620(x, y, w, h, file, line). The same calls draw the ship
  on vanilla (the status panel's camera is placed by the game there too). Options 10 = 1, 11 = 1, 12 = 0 on
  vanilla 1.1, as on HDE.
- **The hover help (ToolTip):** one instance, global 0x67244C (ctor 0x4BD690, vt 0x5D5F7C, the top-level `ToolTip`);
  its update 0x4BE2B0 -> 0x4BDDA0 runs from the UI update 0x59E080 every frame (before the UI pass) and starts the box
  after the cursor rests on a control; its hide 0x4BE390 = state bit 1 off + its showing flag +0x159 = 0 (called by the
  rooms, menus, the target panel 0x4E4B04 ...). With no hover the update itself clears a poked state bit the next frame.
  **The hit test shows the hover help:** 0x59DD80 is no pure read. It asks each control through vt[0x10], and over a control
  with help that leaves the ToolTip and the Rollover shown (state bit 1) until the update clears them the next frame. Measured
  4 Nov 2026 at 1280x800, a resting cursor on the job board: one frame of both every 266 ms while FLvibed tested 4 times a second,
  none once the test put them back (`ui::HitTest`, `QuietHelp`). Which control's vt[0x10] does it was not read.
  `QuietHelp` leaves help that was already up, so with the pad's hidden cursor on another control the game's hover and the test rewrite the one ToolTip ("Kill Ships"
  and "Accept Job." swapped, 6 Nov 2026). **Under a HUD 2 page the game's window still takes the hover:** STATUS keeps
  NN_PlayerInfo's controls where the game laid them out; the cursor moved by the device layer (`mouse <x> <y>`) to the page's REPUTATION heading showed the help
  "FRIENDLY" of `PlayerInfoFactionFrame5` under the page's row 6 (instance 9, SaveC701, 14 Nov 2026). The skin hides the game's help while a page stands (`uiskin.cpp`). `ui::HideHoverHelp` takes it down before the UI draws in a pad window with the arrow hidden; rooms keep it, there it is the name card.
- **In flight the ToolTip has two feeds** (read in code, 17 Dec 2026; not seen in a game): the HUD's own controls by the hit test, only where the game shows them; and
  0x4EC450 for the object under the pointer, its hot mark or off-screen arrow - not while a control is hovered, the pick is blocked (0x45A740), mouse flight
  holds it (0x4C7270, 0x4C7C60), or the object is cloaked or out of radar range. Its text (0x4E8100): faction or kind, then the name ("Rogues - Ken Norris";
  "Police Base", a line break, "Fort Bush"). No Rollover for these. The box is placed at the mouse once each time it comes up: 0x4BDEA0
  applies the same id again only while +0x158 (shown at the last update) is 0. HUD 2's read: `h2_reads.cpp` HelpUnder.
- **The hover help's fields (read in Ghidra and in game 11 Nov 2026, instance 9, SaveC701, 1280x800 and 4K; GitHub issues 71, 75):** a control's vt[0x10] under the hit
  test passes one help record to both helpers: 0x4BE370 -> 0x4BDEA0 (the ToolTip) and 0x4B62B0 -> 0x4B5CA0 (the **Rollover**, global 0x672288, ctor 0x4B6630, vt
  0x5D5454 `exe::VtRollover`). Both draw (0x4BDFE0, 0x4B5720) while **state bits 0 and 1** are set, their options are on ("The option table")
  and no letterbox stands (0x41A3E0: 0x6166B0 > 0); **the text is the control's text object at +0x7C** (vt[0x70] 0x5A1CB0 = `this + 0x7C`
  -> 0x415860, which copies into a buffer whose wchar_t* is the object's first word); the place is +0x60, projected. **+0x159 is not "showing":** the update
  0x4BDDA0 sets it while a mouse button is down over the help (0x4BDE87) and 0x4BDEA0 then keeps the same help hidden: it is the click's dismissal, 0 for
  every ordinary hover; **+0x104 read 0** with a box on screen (`skinover`'s Shadow read tested both and never read once until 0.4.6). The ToolTip
  stays up while something re-shows it each frame (+0x164 "asked this frame", cleared by the update), appears after the cursor rested +0x168 = 0.25 s
  (+0x160) and switches at once while +0x15C (0.25 s after it last showed) runs. The Rollover keeps its own clocks (+0x164 hold, +0x17C 0.5 s, +0x180
  rest) and **places itself at a fixed spot** (x from +0x184 / +0x188 by 0x5B0880, y 0.385 at z -1: the top left, 111, 1 at 1280x800). What each shows:
  a room button: the ToolTip its hint IDS ("Bar"), the Rollover the hotspot's long hint ("The Bar is the place to hear the latest news, ..." - the box
  of issue 71, which drew under HUD 2's character card); a NeuroNet box button: "Neural Net Log (F5)" and "Mission objectives and personal log
  entries."; a pause menu button: the ToolTip alone. **The nav map's hover is the ToolTip** ("Planet Manhattan"; the Rollover stays hidden, state 0x08), placed
  by the game on its own map's size: on FLvibed's grown map (`navnew`) it stood away from the hovered place (issue 75's "Alsterfeld").
- **Where a control's help texts come from (Ghidra 11 Nov 2026, read in game the same day, instance 9, SaveC701; GitHub issue 71):** the hit test's vt[0x10]
  (the base 0x5A0340, also the icon button's) calls vt[0x88] while the control has a hint IDS (+0xCC) and state bits 0 and 1. The icon button's vt[0x88] 0x55BDE0
  hands both helpers one record: [0] = [1] = +0xCC, [0x11] = the command +0x34C (the base's 0x5A0530: [0] the control, [1] +0xCC, no command). **The ToolTip**
  (0x4BD880) shows IDS [1] and, while `exe::CommandKey` 0x577DD0 finds a key bound to the command, " (" + `exe::CommandKeyText` 0x577F50 + ")": "Neural Net Log
  (F5)". **The Rollover** (0x4B5CA0) looks [1] up in its own map at **+0x150** (std::map: head +0x154, nil +0x158; node +0 left, +8 right, +0xC hint IDS, +0x10
  the long hint's IDS; lower bound 0x432240, then the key itself) and shows that IDS: 1057 -> 2057 "Mission objectives and personal log entries.", 6506 (Bar) ->
  2306, 1319 (Commodity Trader) -> 2305, 6501 (Launch Pad) -> 2301, 1321 (Ship Dealer) -> 2307, 6502 (News) -> 2302. Each shows only while its UI option is on
  (`exe::UiOptionFind` 0x5B36B0, value float at +0x14 >= 0.999: "enable_tooltips", "enable_rollover"). **The NeuroNet box's buttons** are icon buttons under
  NN_MainButton carrying the tab's command: NNMissionLogButtonRoot +0xCC 1057, +0x34C 0x67. HUD 2's words (`nnstrip`) stand elsewhere than these hidden buttons,
  so the game's hover there names whatever button lies under the word (issue 71: "Neural Net Log (F5)" on INVENTORY at 4K); `skinover::WordHelp` reads a word's
  own control this way instead.
- **A background game computes no hover:** the UI update 0x59E080 asks the hit test with the cursor ray at 0x67DBCC, which the mouse's motion messages write
  (0x59D2A5 / 0x59D540); an unfocused window gets none, so `HoveredControl` stays 0 and no help starts whatever `mouse x y` does. The test aid `uiskin hover
  <x> <y>` asks the hit test at that pixel each frame after the update and before the UI pass and leaves what it shows (`ui::HitTest(x, y, false)`): the
  help's own rest timer, text and placing then run as on a real hover.
- **The NeuroNet windows are inside NN_MainButton:** the nav map `NeuroNetNavMap` (vt 0x5D2F84) is a child of the switch
  button `NNNavmapButton` (likewise inventory / log / player info / help under `NN<name>Button`); a window is open while
  its switch button shows (bit 1; the `...ButtonRoot` icons are the box's buttons). Hiding the root hides an open window.
  **A shown switch button with no window draws its own icon** (decompiled 21 Nov 2026): the box's draw 0x45CA00 draws
  the open window's switch (+0x3A8) as its children only (0x59E6E0) unless the slide +0x330 runs, skips the closing one (+0x50C)
  only while the slide +0x350 runs (0x45CA80), and
  draws every other child with bit 1 by its own vt[0x34]: a switch button is built with the same mesh as its `...ButtonRoot`
  (0x45B8F0: `NN_Map.3db` for both) at the same place, so on the classic HUD a stray shown switch lies exactly over the box's
  icon, and under HUD 2 (the root kept for a window, its art hidden) it stood alone: the nav map's or the log's icon above the
  target card. The box's slides (+0x330, +0x350; 0x45D5A0 clears the closing switch's bits and +0x50C) step only in its visible
  update 0x45C8C0. **A close runs two slides of the slide time each** (in game 21 Nov 2026, instance 9, slides at 3 s with
  `nnstrip slide 3`, frames `FLvibed-lane-classicicon\scratch\runs\r9_slow`): first +0x350 runs (its byte +0x368 set) while the
  window's background (a `ScaledBackground` of the window's own .cmp built at +0x508 by 0x45D770) shrinks toward the screen centre
  (that control is a **child of NN_MainButton** - the factory 0x5A0DB0 called with ECX = the box, 0x45D8BE - named `ScaledBackground`,
  so the box's draw 0x45CA00 draws it with its other children by bit 1; built anew for every slide, the open's too, deleted when the
  next is built and at the slide's end 0x45D5A0 / 0x45CEF0 / 0x45DC60; read in game 21 Nov 2026, instance 13: parent = the box,
  state 0B through the close's first slide, gone after; the classic shrink fix; docked the same box and the same slides, the manager's
  pointer 0x66D3F0 = the box: state 6B / 0B, drawn after each docked close);
  then +0x350 has ended but +0x50C still holds the switch, which is shown and flies back from the centre to its place in the box,
  drawn by its own icon (the skip above no longer holds); then +0x50C and the switch's bits clear. On the classic HUD that is the icon
  returning into the box; under HUD 2 it was a lone classic icon after every window close (hudvis.cpp HideClosingIcon). An open
  also runs +0x350 (byte +0x368 set for the slide time with +0x3A8 already holding the switch). **The room bar has a slide of
  its own** (decompiled 21 Nov 2026): the job board, the news, the ship dealer and repair (hotspot kinds 3, 2, 7, 0xC)
  open through 0x4424F0 (FindControl("NavBar"), its hotspot list +0x380), which builds a child `ScaledBackground` of the NavBar
  at +0x3E8 by 0x441EA0 (factory 0x5A0DB0 with ECX = the bar; NEWS_background.cmp, INV_biginforcard_center.cmp, repair_bakgrnd.cmp)
  and grows it from the centre (0x55E360) while the bar's transitions +0x32C / +0x34C run; the commodity and equipment dealers
  open through the NeuroNet box instead (+0x3A8 = NNInventoryButton, read in game). Read in game (instance 14, SaveC701): the
  child's parent is the NavBar and its name exact (HUD 2 hides it by its draw bit: uiskin.cpp HideBarSlideBackground). **A freed control's address is soon another control's:** a load from the pause menu in
  flight frees the whole HUD and builds the new one in the same blocks (in game 21 Nov 2026, instance 9, SaveC702: the new
  `NNMissionLogButton` at the address FLvibed's `FLvibedAutopilotButton` had, the new `NNPlayerInfoButton` at the old map's
  `NavMapUniverseButton`'s), so a remembered control pointer that is still in the control list (0x67DBE8) may be the game's
  next control: check its parent and name too (`core\host\uibtn_rules.h`).
- **The NeuroNet's window manager** (`exe::NNManager`; decompiled 6 Nov 2026, not verified in game; code `core\game\nnwin.*`): its key handler 0x45CAE0 is
  the sub-object at +0x32C, so its "+0x7C" is the manager's **+0x3A8, the open window**, and **+0x3AC holds that window's command** (0x63 map, 0x65 status, 0x66
  inventory, 0x67 log, 0x68 chat, 0x69 group, 0x6A help). A window asked for while another is open waits at **+0x524, its command at +0x528**, for the close's
  callback 0x45D5A0. Seven-entry tables at +0x3B8 (switch buttons) and +0x3D4 (Roots), indexed map 0, inventory 1, log 2, status 3, help 4, chat 5, group 6;
  the chat and group slots are 0 in single player. **Each slide's 0.30 s is a float in .rdata, `exe::NNSlideTime` 0x5CEA10**, read by the manager alone at its
  four slide sites (0x45CDBE, 0x45D10E, 0x45D277, 0x45D68C): no immediate, so no code patch and no hook on 0x55E120 is needed (a hook there would also miss
  the close's 0x55E590). 0x5A0300 / 0x5A0320 (vt[0x80] / vt[0x84] of every window class) set and clear the modal byte +0x2D0; the manager's open and switch
  do not call them, so a NeuroNet window is not modal by that road.
  In game (11 Nov 2026, instance 9, SaveC706, fpscap 60, frames grabbed): in space, between two windows (the old one's slide-out, the waiting one's open:
  about 0.6 s) and on a first open from flight until its window stands, **no window root is shown and the cursor stays the flight cross**, so a mode read
  from the roots and the arrow says flight; only the manager's open / waiting command (`nnwin::OpenCommand`) knows a window is on its way. HUD 2 takes
  that as a window (`modules\hud\src\hud2_entry.cpp` Flight). The pad does too since 21 Nov 2026 (`nntabs::TakesPadFromFlight`, `controller.cpp`
  Mode::Space): in game (instance 16, SaveC706, HDE 0.7.1 release build), INVENTORY tapped from flight: the hudvis "NNInventoryButton is
  open" line about 0.7 s before the mode reads space-ui; after the slide (`busy=0` in `nnwin`) the mode still read flight for up to about 0.1 s more
  (`bases.md`), and a D-pad right pressed then was the flight's mine drop ("pad DR mine tap",
  mine01_mark01_ammo 3 -> 2 once the world ran again: 1 of 1 such presses on main; 0 of 5 with the fix, plain flight still dropped one).
- **The cruise line:** `HUD_CruiseProgress` (vt 0x5D7EBC, its text built by 0x4D5DB0) draws its text child `CruiseProgressText` itself
  (0x4D5EB0): while the engine charges "%s - %d%%" with IDS 1413 "CRUISE ENGINE CHARGING - WEAPONS OFFLINE", while the
  charge clock is negative (disrupted) "%s - %d" with IDS 1615 "Cruise Disrupted" and the seconds left (ceil).
- **The arrival / zone line:** `NN_ArrivalText` (vtable 0x5CE85C, created per showing by CreateControl, its pointer at
  `exe::ArrivalText` 0x66D398; child text `ArrivalText` +0x32C, fonts "PageHeader"): "%s System." (IDS 1373), "%s System,
  %s Space." (1374, the house from the system's strid_name 196609.. by the table 0x45B1A0: 1249 LIBERTY, 1250 BRETONIA,
  1252 RHEINLAND, 1251 KUSARI), "%s, %s System." (1372), and the zone entries ("Entered the Jersey Debris Field." / "Left
  the ..."). The game shows the child after a delay (bits |= 3) and deletes the control when the line has run; it waits
  while a comm window shows; the objective banner's code (0x4BC990) waits while the child is shown (bit 1) - hide the
  parent, not the child.
- **The control list is a ring with a sentinel head** (two walkers that did not know it lapped it to their count cap
  until 29 Oct 2026): `head = [exe::UiControls]`, the first node `[head + 4]`, each next
  `[node + 4]`, stop on `node == head`; the head's own +8 is not a control.
- **More top-level controls (25 Oct 2026, instance 5, SaveC705, debug `hud2 tree roots`):** `MsgWin` (chat, vt 0x5CFFC4), `CTID` (the chat
  input, top-level, vt 0x5CFEC4, state bit 1 while open), `ToolTip` (by the cursor: on the pad
  the aim point, so it sat on the reticle), `Rollover` (both above),
  `HUD_Waypoint` (vt 0x5D96CC), `Targetable_Objects` (vt 0x5D9454), `HUD_DamageIndicator` (vt 0x5D804C; **re-shown by the
  game every frame**, like HUD_Maneuvers), the comm window (vt 0x5D764C, unnamed), `NN_GroupControl`, `BriefingParentWindow`,
  `LoadingProgressBar`. Each hides by its state byte as the panel roots do.
- **`Targetable_Objects`' children are the HUD's alert icons:** `ReticleRangeText`, `MissileAlert` (the red missile in a
  ring at (0.224, 0.213, -0.6) UI camera space - the classic target panel's top-left corner; it blinks while a missile homes
  on the player: the game sets its visible bit on and off), `TrailAlert` (-0.224, 0.213), `RadiationAlert` (0.224, 0.177),
  `LagAlert` (-0.224, 0.177). Whether the zone still bites is the byte 0x674C08 (`exe::RadiationZone`, set from the zone word's bit 0x40000 and ship +0x218 = 0, cleared
  by 0x4F52F3 when the ship goes; 0x4F5340 reads it for the blink at 0x4EC63C: the control's own bit says only this blink tick). The alerts are image controls (`exe::VtImage`; factory 0x5A0DB0 with the class name `StaticControl`, art `Interface\hud\HUD_radiationalert.3db`): their vt[0x14] is 0x5896B0 (`exe::ImageSetPosition`), not the base setter, and keeps the asked position at +0x2E0. The art stands at +0x60 plus the offset the constructor stores at +0xA8 (init 0x588540; scale at +0xB4): read in game, an alert's +0x60 and +0x2E0 are all zero, so its whole place, depth included, is in +0xA8. (0x5A3950 is the same shape for the buttons.) Clearing `MissileAlert`'s bits 0|1 every frame (before the UI pass) hides it alone; the
  brackets, their name / distance label ("Fort Bush 1341-M") and bars are the parent's own draw (no child controls).
- **A trade lane ring's name on the target panel / contact list** `[game]` ("Colorado Jump Gate->Fort Bush"; verified
  against the classic HUD 25 Oct 2026, HDE 0.7.1; the builder read in the disassembly): built by 0x4E8D30 (called from the name builder at 0x4E884A for an object of type bit 7) - it
  walks the ring's links (+0x1D8, +0x1DC: prev / next) to both ends of the lane, takes each end's
  `CSolar::get_tradelane_space_name` (the system file's `tradelane_space_name`, only on the end rings) and joins them with
  "->", ordered by the side of the ring's plane the viewer is on (the end on the viewer's side first). The panel's first
  line then reads "<faction> Trade Lane Ring". `hudinfo::LaneName` reproduces it from the system file and the lane links.
- **The NeuroNet box's owner** keeps its buttons at +0x370..+0x3A4 (built at 0x45BC8D..: `NNMissionLogButton` +0x378,
  `NNMissionLogButtonRoot` +0x394), copied to +0x3B8..+0x3EC; the "new information" flash was not located (open).
- **"Unknown ..." names:** `exe::ObjectUnknown` 0x4D4C70 `bool cdecl(CSimple*)` = a solar (class 0x303) neither visited
  (CSolar::GetVisitValue bit 0) nor in the player's visit list (0x4C4DA0); the target panel (0x4E4094), the contact list
  (0x4D360A) and the indicators (0x4ECB73) then name it by `exe::ObjectUnknownIds` 0x4D4D50 (type bits +0xE0): IDS 1184
  Unknown Moon, 1185 Planet, 1186 Sun, 1187 Unknown, 1188 Jump Gate, 1189 Trade Lane Ring, 1190 Station, 1191 Object.
  SaveC705: both New York gates read "Unknown Jump Gate" (the classic panel too); Fort Bush its name.
- **Not the game's:** the red boxed "SHIELD FAILED" / "HULL BREACH" lines in flight are the subtitles module's Neural Net
  column (danger style), not a native control.
- **The arrival line's house and HDE's plugins** (verified 25 Oct 2026, instance 5): 0x45AFF0 picks the house by the
  system's strid_name - 196609 (lea at 0x45B020, cmp 0x17, the byte table 0x45B1A0 = `exe::ArrivalHouse`: 0 Liberty
  1249, 1 Bretonia 1250, 2 Rheinland 1252, 3 Kusari 1251, 4 none -> "%s System." 1373). **HDE's Territory.dll (Jason
  Hood) detours 0x45B020** (a JMP there in game) and words the line from `DATA\UNIVERSE\Territory.ini` ([Systems]:
  `format = %s System, Border Worlds.` + `systems = Bw01-10, St02c`; its [Houses] is commented out in 0.7.1). **The zone
  lines ("Entered / Left the Jersey Debris Field.") are HDE's Zone.dll** ("Entered %Zv1." / "Left %Zv1.", its own
  string resources, FmtStr::append_zone_id; `Zone.dll upper` in dacom.ini), typed through the same NN_ArrivalText. A
  line that comes while another runs reuses the control (0x45B490 -> 0x45AFF0 on it); a new control may land at the old
  one's address, and its text child's bits are not cleared for a reused line: neither the pointer nor the child is an
  event (HUD 2 words the lines from its own readings). At a load / launch into space the line is 0x45AE90 / 0x45B1C0's
  "%s, %s System." (1372).
- **The target view needs the target panel shown once per target** (verified 25 Oct 2026): the maintainer's +0x398 (the
  watched object: pointer + 8 -> the CSimple, its id +0xB0) is set by the panel's own frame while it is shown; a target
  chosen while the panel is hidden left the view on the old object (nothing drawn for a fighter at 2 km). Showing the
  root's bits from the frame update until the UI pass hides it again (one frame, nothing drawn) builds it: HUD 2 did so while
  its card drew this view; it draws its own now. The view draws nothing over a pass that wrote the back buffer's **alpha** before it (a
  backing drawn with COLORWRITEENABLE 0xF: the target view vanished, the ship view stayed; 0x7 = fine). The view draws
  only its object (no background, nothing of the rectangle outside it: a rectangle 2x the window let a long ship run
  past the card). **0x4D4C70 reads "unknown" for a route waypoint** from our call, while the target panel shows
  "Waypoint" (the HUD's targetable entry decides first): `hudinfo::DisplayName` skips the test for type bit 9.
  A trade lane ring's classic panel names it by its lane ("Planet Manhattan->Fort Bush"); `DisplayName` gives "Trade
  Lane Ring" (open).

### The option table and HD Edition's HUDless
*Read 17 Nov 2026, HDE 0.7.1; code `core\game\fl.h` GameOption, `modules\hud\src\hud2_entry.cpp` UnderBegin.*
- **The option table** 0x679BE8: dwords read only through the getter 0x5792B0 `int cdecl(int i)` (`exe::GameOption`; 0 for
  i >= 0x46). Its only reference is `mov eax,[eax*4+679BE8h]` at 0x5792B9: a search for an entry's address finds nothing.
- Readers by index (direct `push i` before the call, 211 calls in all): **10** (0x0A) 11 sites (0x4C93EA, 0x4D24E7, 0x4D56F8,
  0x4D5ECC, 0x4D660A, 0x4D8645, 0x4EC483, 0x4F4C6A, 0x518470, 0x51B275, 0x51DAC3): the game's HUD drawn; **9** 6 sites, among
  them the UI control draw 0x59F521 (meaning on vanilla not established); **14** (0x0E) one site, CursorUpdate 0x41F350:
  0 skips the cursor's draw (with option **6** at 0x41F33E before it); **6** also the ToolTip's draw 0x4BDFE0 and the Rollover's 0x4B5720,
  **19** (0x13) the ToolTip's alone: 0 = not drawn; **22** 0x596456; 0x17 the steering's Y inversion (`fl::GameInvertY`).
- **HUDless.dll** (Jason Hood; HDE ships its own build, 4,608 B, source `research\repos\HUDless_edit\HUDless.c`) hides the HUD
  by these entries alone: a modifier + MINIMIZE HUD (or OPEN LOG docked) steps 1. options 9, 10, 22 (0x679C0C, 0x679C10,
  0x679C40) = 0, 2. option 14 (0x679C20) = 0 too, 3. all four = 1. HUD 2 draws before the game's checks, so it follows
  option 10 itself (`hud2_entry.cpp` UnderBegin), and the skin's cursor option 14.
- **Filled anew at each start** from the constant table 0x6143B8 by 0x5621A0 (called once, 0x5B31DD; Freelancer-Decomp
  `startup_config.cpp`); no code that saves it found (the object 0x679BC0's other users are the display-mode functions), so a
  written 0 lasts only for the session. FLvibed's `hud_hidden` writes 9, 10, 14, 22 too (`core\game\hudhold.h`).
- Seen on the bench 19 Dec 2026 (SaveC706, the four at 0): the chat window ("MsgWin") and the comm window (`LowEndCommButton`'s
  top-level control, two separate ones) still draw, so `hud_hidden` hides both for the game's UI pass.
- Seen in game 17 Nov 2026 (HDE 0.7.1, instance 4, SaveC706 loaded, `peek 0x679C0C`): options 9 / 10 / 14 / 22 read
  **2** / 1 / 1 / 1 after the load (so option 9 is not a plain flag; HUDless's restore writes 1); writing HUDless's bytes with
  `poke` hid the classic HUD's panels at once and brought them back on 1 (frames: `build\package\issue-frames\hudless\`).

## Room buttons ignored
*Solved 18 Oct 2026; code core\game\room.cpp uiclick::Click.*
- Room buttons (RoomControlN / ButtonControlN, icon button class vt 0x5E15F4, mouse handler 0x55B950) end in the
  NavBar's message handler (NavBar vt[0xA8] = 0x43EE80, `ret 0Ch`: msg, control id, 0). It acts on message **0x26**
  only: gates UiBusy 0x67DCC8, NavBar +0x32C+0x18 / +0x34C+0x18, RoomInfo +0x1338 (all swallow the click), then the
  hotspot record by control (list +0x380, node +0x20) and a dispatch by record type (+0x38: 5 / 7 / 8 room change;
  others 0x440AC0, e.g. Launch, type 4 -> 0x440F94: equipment check 0x4422B0, ship 0x67337C, window "NavBar").
- The icon button's mouse handler sends **0x27** to the owner when the button's byte +0x330 has bit 0x80 (a mode
  that the hover logic sets and clears), else runs the button's action vt[0xB4] = 0x55A660 (a command at +0x34C, or
  0x26 to the owner). FLvibed's click copied that choice without a real hover: the bit could be set (Bar in a fresh
  session, Launch after a few loads) and every room button was ignored, for the rest of the session in the worst
  case. Fix: icon buttons run their action vt[0xB4] directly (signed `exe::IconButtonActivate`): 30/30 load+launch
  cycles (failed by the 3rd before), Bar / Cityscape / NN buttons work.

## The NeuroNet windows by their own calls
*7 Nov 2026.*
Read in Ghidra, used in game (instance 7, background); the research is `docs\game\windows.md`, the use `docs\design\neuronet.md`.
- **InvSelected 0x47E790** answers the EquipDesc of the row at +0x3A4 under the filter at +0x32C: asking row by row lists a whole filter (verified in game). **InvSelectRow 0x47E0E0**, **InvSetFilter 0x47F240**, **InvMount 0x47F720** (thiscall(EquipDesc*, mounted)). Filters: 0 weapons, 1 ammo, 2 external, 3 internal, 4 commodities (the hint words verified).
- **Mounting is a dock's** (GitHub issue 79, read from the window dumps and seen in game 11 Nov 2026, commit b2c75339): the game's own inventory window hides its mount toggles `EquipToggle1..5` in space (state 0x0A / 0x5A; docked 0x2B / 0x7B), and **InvMount 0x47F720 itself has no docked test**: a caller must make it (FLvibed's INVENTORY page: `nnpage.cpp` Mountable, the player docked). Before that, A unmounted a gun in flight. Details: `docs\game\windows.md` section 2.
- **The map's marks without a size of their own** (records of type 2 ship, 3, 4; 0x496600, read and driven 7 Nov 2026): their size is record +0x3C, divided by max(1, Z / 2) in view 2 and then scaled like the world, so a grown map grows them; other records take +0xF48 instead. **The status window's data** is the in-process server's answer to the draw's once-a-second vt+0x124: with `FrameUpdate`'s gates shut it never comes (seen in game: numbers blank, the pairs at +0x410 empty).
- **StatusFactionCard 0x4A8E80** thiscall(index) opens a faction's card; the status pairs sit at +0x410. The game's five standings come from 0x45A6E0 (thresholds -0.6, -0.2, 0.2, 0.6).
- **GamePaused**, by return address: 13 callers. Answering true to the world's update and the frame update only stops the world while the window stays open (the game's own pause closes it); verified in game, contacts freeze and resume.

## Screens: the NeuroNet text, verified in game
*Audit 81_, 12 Nov 2026.*
The mission log (NeuroNetStoryStar), the job board (NN_MissionVendor) and the news (NN_News) were reproduced with no window
by the test verb `nnprobe` (`core\game\neuronet_probe.cpp`, behind the test switch) and compared with the game's windows on
copies of SaveC701 (Manhattan), single player, HDE 0.7.1 release build, with HUD 2 and with the classic HUD (run
`research\experience\runs\nnprobe_20261112\`; the reads: the audit's notes 81a, 81b and
81c, its results 81, outside the repository). **Verified in game** unless marked [dis] (read in the disassembly).
Multiplayer: not run (every action stays on the game's button there).
- **The log's store and text.** `MissionLog` [0x672334] is a circular std::list's sentinel, the count at +4; node +0
  next (newest first), +8 the entry's FmtStr, whose values are string ids (resolved when added, 0x4BA5A0), so it is
  formatted with `LogFormat` 0x4BA860 cdecl(FmtStr*, out, max, allowM), never with FmtStrFormat. Text starting with '*'
  is a LOG-tab entry (shown without the '*'), the rest MISSION; an entry with no ':' gets IDS 1596 "PERSONAL ENTRY:\n"
  (LOG) or 1574 "OBJECTIVE:\n" (MISSION; 987 for death mode's first entry [dis]); "\n\n" between entries; 1039 only when
  the list is empty [dis]. Both tabs composed so equal the window's rich text (`StoryStarHistoryText`, its display list
  at control +0x488 through BinaryRDLWriter) word for word, the title (`StoryStarTitle`) is 1552 in single player. The
  window opens on LOG while `RouteList` is empty, not in death mode and in single player, else on MISSION (both seen). It
  rebuilds when [MissionLog + 4] differs from its +0x338 (seen: 17 -> 8 after an acceptance, the window open). The
  current objective's highlight (style 0x3D0A, `wcscmp` of the two texts formatted without %M) [dis]: not reached.
- **The job board's store.** RoomInfoOwner's map (+0x24 its head; node key +0xC, value +0x10, the record at value +4) is
  walked by key: `BaseRecord` on an id not in it reads address 4. The offers list is the record itself: {+4 head},
  nodes {+0 next, +8 MissionVendorProperties*}, null-terminated, complete when record +0x14 is set; the window copies it
  in this order (+0x394, stride 0x60, count +0x398, first visible +0x370, selected +0x378). Properties: +0 key, +8 a
  per-load serial and +0xC the vendor kind 2 (MissionResponse's two arguments), +0x10 type, FmtStrs +0x14 destination,
  +0x2C title, +0x44 full text (difficulty and reward inside), +0x5C reward; values are hashes: FmtStrFormat. The rows'
  and the detail's texts equal the window's controls (`MissionVendorSummaryDest|Title|RewardN`,
  `MissionVendorMission{Dest,Title,Reward,FullText}`); the reward is 1857 "TBD" for 0, else 1842 "$ %d0" with thousands
  commas. **The offers are drawn anew at every load of a save**, inside one game process too (11, 10, 9, 12 offers; new
  keys; the serial back to 1).
- **The news' store.** Record +0x18 is the news list (same node shape, complete +0x2C); the window orders it in four
  passes (byte +9 set, dword +0xC == 1, byte +8 set, the rest) [dis; on SaveC701 all fall in the last pass]: rows
  (`NewsHeadlineHeadlineN`, 5), the story's headline (`NewsStoryHeadline`) and text (`NewsStoryText`) equal FmtStrFormat
  of +0x28 / +0x40. The keys are renumbered at each load; the stories are the same.
- **The reveal (RevealText 0x459950).** The board reveals its row's +0x14, +0x2C, +0x44 and the news its story's +0x28,
  +0x40 **when the window opens (the preselected first row) and at each selection**; scrolling reveals nothing. The
  change to `VisitMap` is exactly the game's knowledge map's (`KnowledgeMap` [0x66D334], by ids number: the FmtStr's own
  ids, `s` values and the ids_name of `B` / `S` / `Z` / `F` values; each entry {id, flags} ORed in where a flag is
  missing): opening the board, selecting a row natively and calling RevealText directly on the same texts gave the
  predicted ids and flags every time (zones 33, factions 65), and a repeat changes nothing. Guards for a direct call:
  KnowledgeMap non-null (it is 0 in the menus and loading: the call then does nothing), every `B` / `S` value a known
  base / system and every `!` value non-null (Universe::get_base / get_system's result is used untested [dis]). HDE's
  news texts have no knowledge-map entry (news.ini's 768 ids, none among knowledgemap.ini's 2,283 keys), so a news reveal
  changes nothing with HDE's data.
- **The ACCEPT button** sends IServer MissionResponse(+8, +0xC, true, OwnClientId) and nothing else: its callback +0x33C
  is 0 at every opening; the window's only gates are a selected row and a board with offers (with no selection the
  button sends nothing: no answer comes). "Already have a mission" (IDS 1840) and the empty-board reasons are the
  server's. **The answer is not synchronous**: `MissionAcceptRecv` 0x4379B0 (stdcall(u32, packet, size), the receive
  table's entry; MissionVendorAcceptance +8 accepted, +0xC the reason) runs 2 frames after the request, for the direct
  call and the button alike. Accepted: the offer leaves the mirror, the log loses its MISSION entries and gains the job's
  text, the open board closes itself (0x48D440); refused: the board shows 1839 "Mission Rejected", the heads cleared, the
  reason as its text, the selection -1. With no board open the answer is dropped by the board's code (0x48D4A0) and the
  rest happens the same.
- **HUD 2's borrowed board** (basepage) picks row 0 once per opening (13 Nov 2026; until then whenever the selection was
  below 0, which hid the refusal's reason at once and revealed row 0 again): after a refusal the selection stays -1 and the
  reason stays shown, as on the classic HUD, until a row is picked (the D-pad from -1 starts at row 0).
- **The bar's offer dialog** (17 Nov 2026, phase 2 U0, the NeuroNet plan; `nnprobe offer` / `nnprobe popup` watch the setter
  `exe::OfferDialogSet` 0x4A6630 and chain the server interface's MissionResponse / PopUpDialog; SaveC701 at Manhattan's bar,
  release build, HUD 2, 1280x800 and 4K; run `research\experience\runs\nn0_u0\`): talking to a bar character calls the
  setter with (mode, the FmtStr, layout 0, callback 0x4559B0, cookie = the sequence) for MISSION (0), BRIBE (1) and RUMOR (2).
  Its FmtStr through FmtStrFormat equals OfferDialogOfferText's text for the mission offers and the bribe; a **rumour's** FmtStr
  formats to an infocard's XML (`<RDL><PUSH/><TEXT>...</TEXT><PARA/><POP/></RDL>`), which the dialog parses (0x57E2C0): its
  TEXT runs equal the shown text - a page must parse the XML as the game does, not show FmtStrFormat's output. The reveal
  happens inside the setter for every mode but BRIBE and equals the knowledge map's prediction (a mission offer: +28402=65,
  one with a zone +2338309836=33; a rumour and a bribe: nothing). **The answer**: the callback sends MissionResponse
  (seq +0xCC, seq +0xD0, accept, OwnClientId) on every answer, the close of a rumour and a declined bribe included (accept 0,
  from 0x455AA2; accept 1 from 0x455A39); the dialog's own ACCEPT clicked in place and clicked on the dialog parked off the
  screen (x + 4 by its own position setter, as HUD 2's pages park) sent the same arguments for their sequences.
  INFO: mode 3 (layout 0, callback 0x4559B0, "I'll upload all of the info on ... for N credits"); its ACCEPT sends
  MissionResponse(seq +0xCC, +0xD0, 1, client), then the same sequence opens mode 4 (layout 1, callback 0x455B10, "The
  information has been uploaded ..."); both texts equal the shown, neither's FmtStr predicted or made a visit-map change
  (so whether mode 4 reveals - 81b's "noReveal" against 81c's "layout" reading of arg 3 - stays open: nothing to reveal).
  **An offer the player cannot pay** (22 Dec 2026): the dialog is the same, ACCEPT shown and not greyed (0x4A6630 sets each button's shown bits by
  the mode alone, no cash read). Whether the player can pay is asked before the talk, as the giver's scripts are chosen (content.dll
  BuildOfferScripts 0x6F01600: InspectCash against the price, a bribe's and an information's alike); after ACCEPT the giver refuses aloud,
  nothing is charged and no mode 4 follows (information for 300 credits with 0: MissionResponse accept 1, "... I don't run a charity.").
- **The mission message box** (same run): pub::Player::PopUpDialog (server.dll, opened by the probe as a script opens it)
  shows the caption at `exe::MissionMessageCaption` 0x671F80 and the text at 0x671F98 (both FmtStrs), the buttons' bits at
  `exe::MissionMessageButtons` 0x671F7C (7 showed MMYes / MMNo / MMLater, 8 MMOk); the answer is IServer vt+0x128
  PopUpDialog(client, bit): YES sent 1 (from 0x48B005), OK sent 8 (from 0x48B0F9), M01's "Basics of Combat" tutorial box
  (Save7798) OK sent 8. A cargo demand (0x48A180, `uiskin cargodemand` with a `spawn`ed fighter at 400 m, SaveC706) wrote
  its text to 0x671F98 ("Hand over your <good>(<count>) or I'll open fire!") but no box was found 10 s later (not explained).
- **Not run**: the cargo demand's box and answers, death mode, the objective highlight, the 21660 entry swap, an empty
  board, multiplayer.

## Menu screens on the pad (saves, loads, text entry, speedrun mode)

What the game's menu screens are made of and how FLvibed drives them natively from a pad (D-MENUS, 25 Oct 2026;
engine facts in `docs\game\README.md` "Main menu, load screens, pause menu"; code `modules\controller\src\impl\padmenus.cpp`,
`newgame.cpp`, `osk.cpp`, `livesplit.cpp`, `runtimer.cpp`).

- **Load / save lists** `[game]`: a row is selected natively through the list's own fields (the hovered row +0x7C, the
  selected row +0x8AC / the in-game screen's +0xE88) and loaded through `menu::Load` (the game's load-by-index); the
  virtual mouse cannot click out of focus, so the pad's single A on a row is a native select + load. Delete = a press of X
  into the game's DELETE / `LoadSave_Delete` button, which asks in `NN_Confirm`. In game the row is selected by the window's
  own notify `vt[0x5C](0xF001, 0, row)` (load and save mode): it enables DELETE (+0x5D6); a write of +0xE88 alone left DELETE
  grey and X did nothing `[game, 15 Nov 2026, the second triage round A]` (`docs\game\README.md` "In-game load/save screen").
- **The save lists at HUD 2's text size** `[game, 15 Nov 2026, the second triage round B]`: the game draws a fixed 20 rows (16 when saving)
  at the font's line height, so the larger text ran the last rows past the panel; HUD 2 shows the rows that fit, trims the
  hover to them and keeps the game's scroll bar reaching every save (`modules\hud\src\skinlists.cpp`; facts
  `docs\game\README.md` "The save lists' rows"). The classic HUD keeps the game's 20.
- **The save lists' dates** `[game, 21 Nov 2026, the save dates fix]`: the dates' box has a fixed width and the game cuts what passes
  it (at 1280x800 the last digit at 100 %, the minutes at 125 %, on HD Edition and 1.1). Under HUD 2 the dates' box grows left to
  its widest date (measured with its own font, at whatever text size) and the names end a space before it; the names are cut
  there by the game's own cut. Front and in-game lists alike; the classic HUD keeps the game's boxes (the maintainer, card 14).
- **The save lists' cut names** `[game, 21 Nov 2026, the save dots fix]`: under HUD 2 a name its box cuts ends with "..." a space before
  the dates instead (the maintainer's card answer "End with ..."): the row's drawn text is rewritten through the row's own setter, measured
  with the column's font, and given back when HUD 2 leaves the open list. Safe because the game never reads a row's text back for
  anything but the draw: both windows keep each save's name in their own records (`docs\game\README.md` "The save lists' rows").
- **Save description** `[game]`: the game's edit (`LoadSave_Edit2`, 30 characters) receives text through the game's own
  WM_CHAR path, so FLvibed pre-fills "<location> - <date>" (the base's name from universe.ini `strid_name`, "Planet " dropped
  when the limit cuts it) and the on-screen keyboard types into it; Y opens the keyboard, A clicks SAVE GAME.
- **Chat** `[game]`: `CTID` is the edit itself; the mode stays `space`; the keyboard's Menu sends Enter.
- **Text entry** `[game, 17 Nov 2026, the menus plan]`: every key of the on-screen keyboard is a press of the text entry page
  (`core\game\screens\text_*`): only while a text edit holds the keyboard focus (its vt[0xC8] the game's character handler), and
  only what a keyboard sends through `exe::WinKey`, so console.dll's line editing and history and FLSharp's copy / paste stay in the
  path (seen: console's Home / Delete / End and Ctrl+Backspace, its chat history after the keyboard's SEND; facts:
  `docs\game\README.md` "Text edits, which control takes typed text").
- **The confirmation `NN_Confirm`** `[game, 25 Oct 2026, PADFIX]`: a child of `NN_Pause` (the quit question) - the pause
  boxes stay visible behind it, so a screen detector keyed on the pause menu reads it as the pause menu; it is known by
  `Confirm_delBtnYes` / `Confirm_delBtnNo` (both hit-testable, Yes left, No right). The pad: focus on NO first, A = the
  focused answer's own button (natively: the free cursor's click does not land out of focus), B = `Confirm_delBtnNo`;
  YES on the quit question goes to the main menu (`mode docked -> menu`), NO back to the pause menu.
  Being a child, its answers share the pause menu's top-level window, so the D-pad's modal filter by root kept the pause boxes
  in reach: Up / Down from the question walked onto RESUME, SAVE ... (6 of 11 stops, `[game + FLvibed, 14 Nov 2026]`, instance 9,
  SaveC701, 1280x800, the virtual pad). `padmenus::OutsideModalBox` keeps the walk inside the question's own window (the
  answers' parent): 0 of 11 at 1280x800 and 3840x2160; Up / Down now stay on the focused answer.
  The first focus on NO could be lost `[FLvibed, 21 Nov 2026, the quit focus fix]`: two focus owners drive the game's cursor. The generic
  auto-focus (`controller_menus.cpp` UpdateUiNav) snaps onto a new window's affirmative button (YES here) and lets its target go
  after a 120 ms hold (summed frame times); padmenus snaps to NO 250 ms (wall clock) after it sees the question. The virtual
  mouse moves the cursor only when the game next reads the mouse (`core\host\dimouse.cpp` ResolveTarget), and padmenus runs
  before UpdateUiNav in the frame, so when NO's snap landed in the frame where YES's hold ran out, the release cleared NO's
  target before any read: the cursor stayed on YES and the lane read "A QUIT ANYWAY" (menu_pages, 21 Nov 2026 10:09 and 21:12,
  YES to NO 132-133 ms; the repro probe, the question opened at once after Options closed, 40 fps: 3 of 40). On the quit
  question it needs the question to open within about 150 ms of the pause menu (its root still new to the auto-focus), which a
  pad cannot do by hand; but the same race hits every padmenus first focus that follows a generic snap: with the game held to
  one busy core (frames about 250 ms) the pause menu's RESUME was lost in 10 of 211 openings (the cursor left on the middle
  box) and the Options page's first focus 6 times. Fixed: a padmenus snap (`padmenus::FocusSnaps`) cancels the generic hold
  without a release and counts the windows as seen (`ui: focus left to the menus' snap` in FLController.log, with "its release
  would have dropped the menus' target" when it would have).
- **The multiplayer LAN / INTERNET prompt** `[game, 30 Oct 2026, found by the focus crawler]`: `PromptYes` (LAN),
  `PromptNo` (INTERNET), `PromptExit` run as a modal loop but do NOT take the game's keyboard focus (`exe::KeyFocus`), so
  the D-pad's modal test (`ui::ModalRoot`) misses it and the main menu's buttons behind it stayed D-pad targets - the
  focus walked off the prompt (A then did nothing). `padmenus::ModalRoot` names the prompt's window as the modal one.
  The game's EXIT confirmation (`ExitButtonBox0` / `1`) opens on a B / Escape on the main menu.
- **The multiplayer character create** `[game, 18 Nov 2026, the multiplayer plan]`: the name edit `CharacterName` takes at most 23
  characters (the edit's own maximum; a 24-unit buffer with its terminator); CREATE (`SelectShip`) shows only with a name; an empty
  name does nothing; a name in use answers with the game's NN_Error (IDS 0x738) and the screen stays; there is no account count on
  this screen (five characters: the character select's NEW CHARACTER goes off). While any modal dialog stands ([0x67DCCC]) the game's
  UI update runs that dialog alone (`docs\game\README.md` "The multiplayer character create, its fields").
- **The multiplayer chat log and the CHAT / GROUP tabs** `[game, 18 Nov 2026, the multiplayer plan + rework]`: the CHAT window's history is the
  game's own store of lines (127 on HDE, 32 on vanilla 1.1), written by seven writers, not only by received chat: the red "New player:"
  / "Departing player:" lines, the own affiliation's changes, group events (an invitation, a join, a death: the group window's handler
  composes a line for each), trade requests. On HDE's FLHook server a player's own line comes back as a server line "Name: text"; the CHAT
  and GROUP tabs exist in multiplayer only and send nothing to the server (`docs\game\README.md` "The chat log's store and its writers,
  the CHAT and GROUP tabs").
- **The chat line's recipient and the CHAT window in HUD 2** `[game + FLvibed, 18 Nov 2026, the multiplayer plan]`: the game's chat line
  changes its recipient by Up / Down (with HDE's console.dll only on a line that is not a '/' or '.' command); its walk can land on the
  console, which FLvibed's Tab / Shift+Tab step past (multiplayer only). The CHAT window's rows pick the recipient (the game's own
  handler); HUD 2's CHAT page selects through them. In HUD 2 the game's chat box stands off the screen while HUD 2 draws the line at the
  bottom left; every key still goes to the game's line (`docs\game\README.md` "The chat line's recipient, the CHAT window's rows").
  The line opens over every page (CHAT, STATUS, INVENTORY, INFO, LOG, the docked dealers, the job board, the news) and the map, docked
  and in flight: there it stands in the prompt lane, one row (the maintainer, 18 Nov 2026: "move it where there are fewer obstacles"; the
  pages keep their size). The layout sweep's items showed no place for the sheet's plate free on every page, and one band free on all:
  under the pages' lowest content (0.889 H, repair's rows; the map's legend 0.895 H) to the lane's foot. On the keyboard it shares the
  lane with the page's and the map's mouse hints (the maintainer, 18 Nov 2026: "Keep the hints, find room"; the multiplayer plan STATE 6): the line
  at the right end (left of the strip's CLOSE on the NeuroNet), the hints where they stand, closed up, or a row up where the page's
  content leaves room; the line's keys as keycaps alone before that, and on the narrowest screens (4:3, 5:4) the line at its least
  after it: no count, the recipient's chip at its least width (STATE 7; `core\game\promptfit.h` Share). On the pad the on-screen keyboard
  has every button while the line is open (`modules\controller\src\impl\padmenus.cpp`: it owns the input), so the lane shows its
  prompts and the map's pad lines close up (none of their presses works then). The game's CHAT window is no screen of the pad's own
  (`padbases.cpp` Detect: the room's), so over it the room's pad prompts kept their 4 s contextual timer; HUD 2's CHAT page has its own
  prompts on that same room screen, and the room's timer counts the room's own words only (`promptbar.cpp` DrawFrame), so closing the
  page brings no room prompts back over the next window (GROUP), as with the game's window (the multiplayer plan STATE 10).
- **The keyboard on the quit and confirm boxes** `[game + FLvibed, 14 Nov 2026]`: the game ignores the arrow keys on `NN_Exit` and `NN_Confirm`; Escape on
  the quit question leaves the pause menu too (`docs\game\README.md` "Keys on NN_Exit and NN_Confirm"). Under HUD 2 the arrows move the focus,
  Enter takes it and Escape answers NO (`modules\hud\src\h2_ask.cpp`).
- **The Options screen's rows** `[game, 30 Oct 2026]`: a page's rows (`opt_toggle N`, `opt_scroll N`) come up ~1.5-3 s
  after the screen opens; the 54-px sliders are found by the hit-test probe only (`uiitems` depth 0) and can be missed by
  its grid - the game's hit test at the cursor (`hit x y`) finds them.
- **The game's arrow on the pad** `[FLvibed, 25 Oct 2026, PADFIX]`: on the main menu, load, save, pause, confirm and death
  screens as in bases, the arrow hides while the pad drives the focus (a D-pad / bumper press, or `pad_cursor 0`) and
  shows on a stick move (`pad_cursor` > 0), through the host's `SetCursorHidden` (HostApi v20); keyboard and mouse - or
  any frame the pad layer does not run - show it again (`padbases::Overlay`). `bases` reports `arrowHidden` / `menuScreen`.
  HUD 2's docked pages follow the same rule (19 Dec 2026, OW 2268; the log and STATUS in flight and the death's log too): the stick
  moves the cursor, A is its click; the D-pad or a shoulder hides it and A is the row in hand's. The stick walks only while a hardpoint
  is being chosen. `pad_cursor 1`: on the bar alone (its people stand in the room), never on a page over a room. LB / RB there: the bar
  steps rooms, the log and STATUS the Neural Net's windows (a press while two of them slide is held and sent after it: the bar's page
  stays down for the slide, else it took the press as a room's), a dealer its item classes, a room's submenu (repair, job board, news) nothing.
- **The session's mode per save** (NORMAL / ASSISTED / SPEEDRUN) `[FLvibed]`: never in a game file - `EXE\FLvibed\saves.ini`
  maps save file names to the mode (+ the speedrun clock and checkpoint index); every save the game writes during a
  session is tagged (folder change notification), the loaded save's line sets the session; the load screens draw the tag.
- **Speedrun mode** `[FLvibed]`: the clock (game time, menus excluded), the split detector over `docs\data\checkpoints.tsv`,
  LiveSplit Server over TCP and the `FLvibedSplits` struct: `..\livesplit\README.md`.

### The mission message box (popups, the cargo demand)
- **One box for every popup** `[game]` 17 Nov 2026: OK, YES / NO / LATER (pub::Player::PopUpDialog; the story's are all OK:
  every Act_PopUpDialog in DATA\MISSIONS is CLOSE) and the cargo demand's DROP CARGO / CANCEL. Answers are the game's own
  buttons; the server gets 1 YES, 2 NO, 4 LATER, 8 OK.
- **The game's stale-button bug, fixed by FLvibed** `[game]` 17 Nov 2026 (`docs\game\README.md` "The mission message
  box's stale buttons"): the box never cleared its button fields, so an OK after a YES / NO / LATER box answered YES (24 / 24
  docked, instance 4, without the fix), and after a cargo demand could have jettisoned or closed unanswered. Same code in
  vanilla 1.1. FLvibed zeroes the fields before the box is built (`core\host\fixes.cpp`): 0 / 24 with the fix, the story's OK
  box unchanged (5 / 5 OK before and after). A test may now expect the button it pressed.
