# HUD 2's skin: the engine

The skin's internal reference: how a window is skinned, the gate, the seam audit, ownership, fail-closed rules, cost (section 2), closing the NeuroNet windows (6.8), the model slot (8), settings (9), checks (10). What each screen becomes and why (the rule, the language, every screen, the prompt lane, transitions, what stays the game's, the maintainer's decisions: sections 1, 3-7, 11) is the design, `docs\design\hud2_skin.md`, with the same section numbers. Code comments that cite sections of this page's earlier forms and of UI_HUD2_EXTENDED.md (merged here) refer to the development history.

## 2. The engine
Four layers in `modules\hud\src` on core's window registry (`core\ui\winplates.*`): `uiskin.*` (art, glass, scrim, focus),
`skinkit.*` / `skin_rules.h` (primitives and pure rules, `tests\unit\skin_rules_test.cpp`), the family shells (`skinmenu`,
`skinload`, `skinover`, `skinlists`), `uistrip.*` / `windowtext.*` (the docked strip, the character card, the
game's text by role).

### 2.1 How a window is skinned
- **Found on events:** the host raises a counter when the game adds or removes a control (HostApi v23 `UiGeneration`:
  chained detours on the control list's add 0x59DBF0 / remove 0x59DC00; debug `uigen`); no polling.
- **Art hidden two ways:** an art child by clearing state bit 1 only (bit 0 stops the window's update; `FindVisible` tests
  bit 0, so the harness still sees it); self-drawn art by the base draw's mesh handle `+0x84 = -1` (WindowBaseDraw 0x5A0760),
  after checking the draw slot against the signed base draw. What the game re-shows every frame (the NavBar's frame and tab)
  is re-cleared every frame. Classes differ (`.page` UIWinObject: bit 1; a static image: bit 1 or `+0x84`; a front text
  button: its own `+0x84`, since bit 1 kills its caption and `hit`).
- **Drawn:** glass, scrim and focus fill under the UI pass (`OnRenderUnderHud`), words, chips and cards over it
  (`OnRenderOverlay`); plates from the window's own control rectangles at open, padding in fractions of H. A dialog draws
  over the UI pass (`uiskin::DrawModal`), so every word on it is read and drawn by the skin.
- **Restored exactly:** every write remembered; a value restored only while it is still FLvibed's. The open slide passes the
  pose to the mesh only while `+0x84` holds a handle, so after a restore `Repose` calls the pose setters (vtable +0x14
  0x5A0880, +0x1C 0x5A0950) with the stored pose and the art comes back without a reopen.
- **Three tiers per window:** *Art* (art off, glass under, native content on top); *Layout* (native controls moved and sized
  through signed setters, plates follow: `windowtext`); *Shadow* (the skin draws the surface from the game's own state, the
  native control stays built and hit-testable with its drawn part off: dialog captions, tooltips, the map's panels).
- **Class rules** for what has no family: a `UIWinObject` art child hides and a front text button takes a chip on any page,
  so a page a mod added still gets the language. Keyed on class and name, never on geometry.
- Rejected: recolouring the art (the tint is a shared global); swapping a window's vtable (it broke the harness's lookup).

### 2.2 The gate: one registry row per root
`core\ui\hud2_roots.h` (`tests\unit\hud2_roots_test.cpp`): every flight root has a row: hide, keep, keep the root with its art gone, or
hidden with a home that says the same thing in HUD 2. **A root with no row stays visible and is logged:** a true deny would
blank the brackets' remainder, the banner and waypoints. Hides run at the UI pass's entry from the raw signal, on the very
first pass. Native art reached the screen by three paths, now closed: the first UI pass of space ran before the first hide
(the tester's one-frame flash on a load into space); a kept root drew its art (the NeuroNet box in space under a window
and ~600 ms into its close); the letterbox restored on purpose.

### 2.3 The seam audit
`uiskin seams` walks the control list on request and names every shown control whose art nobody hid or claimed; empty is
the claim "complete" makes, and tests fail on a non-empty list. In game the first sight of an unknown window logs one line
(`skin: native window <name> vt 0x...`). It does not rest on `uigen`: key capture and jettison do not move the counter.

### 2.4 Ownership
All of it is the HUD module (`module_lint --enforce`). The loading screen has no UI pass (0x578F70 skips 0x59E300), so it
has its own draw point, a HUD 2 hook installed at HUD 2's first selection (`docs\design\interfaces.md` "HUD 2's hooks"). The
pad's screens (`padmap`, `padmenus`, `padbases`) stay the controller's and read the skin's published rectangles through a
view, as the prompt lane does.

### 2.5 Fail closed
- One window fails, one window goes native: a read that fails, an unknown rectangle, a vtable or signature that does not
  match restores that window's writes at once, logs one line and leaves native art for the session. A plate never stands
  without its art hidden, nor art hidden without its plate.
- Each family's pass under its own SEH guard; a fault stops the family, then the module (`OnFault` gives back).
- **HDE:** its art variants (Dark, flat icons) are hidden alike; the installer can rename the font family and rewrite
  `fixed_height`, so faces and sizes are read from the game's tables, never literals. **JFLP, FLSharp** change the map's
  content: the skin calls the native paths, so both carry through. **Discovery, Crossfire:** signatures decide per symbol.
- **FLUF** (`docs\compatibility\README.md` FLUF; the maintainer, 26 Oct 2026: FLUF's windows always on top): its map replaces the native
  window, so the skin's map never opens; the docked overlay's parts each ease to 0.15 alpha while a FLUF window covers their
  last rectangles (`uistrip.cpp` Draw; `fluf_windows` counts every FLUF window); FLUF's windows are keep-outs for the lane;
  while a FLUF input window is open the pad drives it (cursor on LS, A / X mouse buttons, B Escape). No D3D8 device (FLUF's
  OpenGL or D3D11 back ends): no skin, everything native.

### 2.6 Cost
Flight unchanged; windows on the counter. Measured: Extended HUD 2 35-84 us per frame at 4K on skinned screens. Budget
150 us on a skinned screen, 300 us on the map. No per-frame walk of the control list; the audit only on request.

### 6.8 Closing the NeuroNet windows
The game's window manager drops a close while its open / close slide runs (~0.5 s), its own Escape included, on every
install (`docs\game\README.md` "The NeuroNet window manager's slides drop a close"). The pad's B on a NeuroNet window
(`padbases.cpp`) is held while the window slides (`room::NNWindowBusy`) and clicked natively the first frame after (at most
2 s, then dropped with an event); the entry focus waits while a close is held. `goto` answers `busy: nn-window` during a
slide. Escape stays the game's. In the close frame the skin draws no docked frame (`room::NNWindowClosing`).

## 8. The model slot: a 3D model on a page
A page that shows a ship's or an item's model asks `modelslot::Show(key, model)` each frame it should show (`src\modelslot.h`;
game facts `docs\game\README.md` "A model drawn with no game control"); no game window takes part.
- `key` = `modelslot::KeyOf("<page>", row)`; `model` the file under DATA (the archetype's `DA_archetype`); the rectangle in
  back-buffer pixels, the page's clip, yaw, pitch, spin (rad/s), `fill` (bounds radius over half the rectangle's smaller
  side: 0.6 fits a ship), rarely the field of view, renderer flags, ambient. Drawn at the next pass under the UI, so the
  page's text draws over it.
- `modelslot::StatusOf(key)`: anything but `Ready` means the page draws its flat fallback (icon or name); it never waits. A
  rectangle partly off the screen or the clip is not drawn.
- A key not asked for 0.5 s, or `Drop`ped, frees its holder; every holder is freed when the world changes (a load, a base or
  system change, a device Reset, another back-buffer size, a 0.25 s gap between passes), when HUD 2 gives back and at the
  module's stop. Up to 12 models; a 13th ask is refused.
- Limits: the bounds' radius undershoots a ship's reach (~1.4 x); some files load and draw nothing (br_railgun.cmp,
  ge_mine_dropper.3db), so such kinds keep their fallback beside the model; nn_icons models are flat cards: no spin.
- Testing: the `modelprobe` verb (up to 12 squares, the slot's counters); `perf cpu` names the pass `hud.modelslot`.
  Measured: an item card ~13 us a frame, a ship ~35 us, twelve cards 22-35 us. Pure half: `modelslot_rules.h`,
  `tests\unit\modelslot_test.cpp`.

## 9. Settings
`hud_style` (the master: classic or HUD 2), `hud_size`, `skin_motion` (0 full, 1 fades, 2 none), `window_text`,
`game_text_size`, `prompt_bar`, `fluf_windows` (`docs\data\SETTINGS.md`). Retired 13 Nov 2026 (decision 77, the maintainer's
"Retire now"): `ui_style`, `base_pages` and `skin_native`; the skin and the pages come with HUD 2. The one-window fall-back
for the session after a failed read stays.

## 10. Checks
`tests\unit\skin_rules_test.cpp`, `winfit_test.cpp`, `hud2_roots_test.cpp`, `promptfit_test.cpp`, `modelslot_test.cpp`; the
pages and map sweeps (`tests\unit\pages_sweep_test.cpp`, `navmap_sweep_test.cpp`); the bench draws the docked and NeuroNet pages
from recorded scenes (`tools\bench\README.md`). In game (when games are allowed): `uiskin seams` at every moment of 2.2 (launch,
dock, each load path, jump, room change, conversation and cutscene start and end, pause, each NeuroNet window, death,
mission failure, a popup, device Reset, Alt-Tab, classic to HUD 2 and back) at zero; frames at 4K, 1280x800, 21:9 and 4:3,
pad and K&M, with HUD 2 off unchanged. A full-frame `grab` during a load once killed the game's logic (out of memory):
grab regions.

**Open:** NN_Prompt's reader; the LOG tab's new-information mark; the server table's font; Alt-Tab, device Reset and mission
failure not yet walked against the gate; player trade and Mission Accepted not reached.
