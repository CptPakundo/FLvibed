# git.rem-freelancer.moe: the REM (Remnant Freelancer) mod's code host, and what it means for FLvibed
Status: current, except the renderer: on 11 Dec 2026 REM's 64-bit client replaced rp8.dll (Direct3D 8) with RPV.dll on
Vulkan only (REM-Mod new-rem-client `EXE\dacom.ini`, commit 2742ae95, issue 106), so the "RemGfx / D3D8 probe" below is
stale. REM's interface as of 17 Dec (dp units, four fixed HUD groups, 25 ideas, parity routes):
`..\.flvibed\lane_scratch\last_sets\hudspace\rem_report.md`; as of 18 Dec (windows, Classic / Modern switch,
client 0.5.4.3, launcher 2.2.19): `..\.flvibed\lane_scratch\remui\study.md`.
Checked against: FLvibed main (23 Nov 2026); `core\flexe.h`, `core\host\fixes.cpp`, `core\game\render.cpp`, `docs\design\modules.md`, `docs\compatibility\README.md`; REM client 0.5.2.1 and REM-Mod 3bf3bfe1 (23 Nov 2026)
Watch: core/flexe.h, core/hook.cpp, core/host/fixes.cpp, core/host/router.cpp, core/game/render.cpp, core/game/space_nav.cpp, docs/design/modules.md, docs/compatibility/README.md, server/flhook
Evidence: `research\third_party\rem_freelancer\` (the downloads table below; rem-essentials-pub a shallow clone of fbacb547; all git-ignored; read only, nothing run); `research\ghidra\project_rem\` (`rem_out\`, `rem_scripts\`); the address map `rem_freelancer_map.tsv` beside this page; `build\sigtool\sigtool.exe check` on REM 0.4.9.3's exe; `research\experience\rem_resolver_2026-11-23\`
Sources: [api] https://git.rem-freelancer.moe/api/v1/repos/search (pages 1-2), `/orgs`, `/users/search`, each repository's `/commits`, `/contents`, `/releases`; GitHub API `repos/Jeider/Freelancer-Decomp` and `repos/FreelancerDecomp/Freelancer-Decomp` (commits, compare, readme, pulls, forks); [web] https://rem-freelancer.moe/, https://guide.rem-freelancer.moe/ (ten pages), https://dwn.rem-freelancer.moe/version.ini, `/patches/0.5.2.1/hashes.ini`, `/launcher_updates/releases.win.json`; [file] REM-Mod `AGENTS.md`, `BUILD_INFO.txt`, `EXE/dacom.ini`, `EXE/freelancer.ini`, `EXE/rem.ini`, `EXE/remui/*.rml`, `EXE/REM/Lua/luastart.lua`, `CHANGELOG.md`; the binaries' PE headers, tables and strings

## What it means for FLvibed (summary)

- The site hosts **6 public repositories** (more exist but are private: REM-Client, rem-server, Lua-Scripts are named in
  REM-Mod's `AGENTS.md` and commit messages, none is listed). The org is `REM-Freelancer`; users Cadacious, Darklighter,
  DrGreen, NekuraMew, Xandros and **flathack** (16 of the last 50 REM-Mod commits; his own GitHub is
  `docs\compatibility\flathack.md`'s subject, not repeated here).
- **REM's 64-bit client cannot run today's FLvibed.** Since 25 Oct 2026 (the first PE32+ `Freelancer.exe` in REM-Mod's
  history, commit 5cc3dd70) REM ships a rebuilt **64-bit** client ("Recreated from scratch: a 64-bit C++ engine with its
  own Vulkan render engine", rem-freelancer.moe; `BUILD_INFO.txt`: "REM-Client full client package (64-bit) ...
  Release|x64"), in public test until REM's "Release 1" (guide `client.html`). FLvibed is a 32-bit DLL hooking Freelancer
  1.1 addresses (`core\flexe.h`): a 32-bit DLL cannot load into a 64-bit process, and none of its addresses exist there.
  The door itself is still open: REM's 64-bit `dacom.dll` keeps the retail `[Libraries]` loader (part "The 64-bit
  engine"), so a **64-bit** FLvibed.dll listed there would be loaded; REM's shipped `dacom.ini` lists only engine DLLs.
  The support design for the maintainer's order of 23 Nov 2026 is the last part of this page.
- **REM's server is not FLHook.** "Our own multithreaded server core replaces flserver.exe" (rem-freelancer.moe):
  `server\flhook\flvibed_server.dll` (FLHook plugin API 4.0) has nothing to load into.
- The one public piece of code that touches the game the way FLvibed does is **rem-essentials** (the 32-bit plugin REM
  used before the rebuild): a repackaging of FLSharp and flplusplus code plus a version guard. Every address it patches
  is either already handled beside FLSharp (`docs\compatibility\README.md` line 41, `docs\compatibility\flsharp.md`) or not one
  FLvibed hooks. Its game facts are a subset of what `docs\game\README.md` already has.
- **Licences:** no repository on the site declares one (`"licenses":[]` on all 6), and the site's footer says "The REM
  client, REM server, launcher and tools are closed-source software (c) 2026 REM-Freelancer, all rights reserved."
  Nothing there may be copied into GPL-3.0 FLvibed; reading it as a reference is fine.
- Recommendation (replaced 23 Nov 2026 by the maintainer's order to support REM, 64-bit engine included): part "Support
  design (maintainer, 23 Nov 2026)" below. rem-essentials stays a cross-check of FLSharp addresses only.
- Resolving by name works across REM's daily rebuilds (`tools\build\sigtool\remresolve.py`, 17 builds over 30 days): every
  export FLvibed binds and all 43 RTTI vtables in every build, 80 of the 254 code symbols trusted and stable; the shared host-free code builds and passes its unit tests on x64 (parked until games are allowed): part "The resolver and the x64 work", the last on this page, with the maintainer's REM decisions of 23 Nov.

## The repositories (six below; 7 public on 18 Dec)

| Repository | Maintainer | Last commit | Licence | Language | Releases | Relevant? |
|---|---|---|---|---|---|---|
| `REM-Freelancer/REM-Mod` | org | 23 Nov 2026 (branch `new-rem-client`) | none declared; site: all rights reserved | data + binaries (API reports "Pascal", a misdetection of game files) | `has_releases` true, 0 releases listed | yes: the mod itself |
| `REM-Freelancer/rem-essentials-pub` | org | 11 Aug 2026 (fbacb547, 2 commits) | none declared (contains MIT FLSharp and BSD-3 flplusplus code, `CREDITS.md`) | C++ | 0 | yes: the only hook code |
| `REM-Freelancer/REM-Pub-File-Storage` | org | 6 Nov 2026 | none | - | 0 | no: two zip uploads (`SW-WT_1-67.zip` 291 MB, `multiuniverse_113b_145.zip` 378 KB); contents not opened |
| `REM-Freelancer/LancerEdit-Model-Utility-Plugin` | org (author Darklighter) | 4 Oct 2025 | none | Python | 0 | no: a Blender 4.5 add-on that renames objects / mesh data for LancerEdit model export (`LancerEditUtility.py` `bl_info`) |
| `flathack/ALE-Reader-Writer` | flathack | 6 Nov 2026 | none | Python | 0 | marginal: one-file reader / writer for Alchemy `.ale` effect files ("made for AI agents"; README: 2776 `.ale` files of four mods round-trip byte for byte). Relates to `docs\compatibility\flathack.md` |
| `flathack/REM-Server-Omarchy-Plugin` | flathack | 15 Nov 2026 | none | Python, QML | 0 | no: a Linux (Omarchy / Quickshell) bar widget that starts and stops a local REM server through its web API (README, German). Relates to `docs\compatibility\flathack.md` |

Since this table (18 Dec): a seventh public repository, `REM-Freelancer/STORY-ARC` (26 Nov 2026), not read here.

No repository here is the same as one in `research\repos\`. rem-essentials vendors copies of two that are:
`third_party\flsharp\` (an older FLSharp snapshot: it has `temp_fixes.cpp` `InitFlightControlsFix` and lacks
`camera.cpp`, `flight_controls.cpp`, `light_limit.cpp`, `maneuver_frame.cpp`, `player_lights.cpp`, `equip_stats.cpp`
that `research\repos\FLSharp` at f58ed01 has; most shared files differ) and `third_party\flplusplus\` (differs from
`research\repos\flplusplus` at e7a8593: `diff -rq` lists changed files).

## REM-Mod

**What it is.** The playable REM mod: game data (`DATA\`), the client binaries built from the private REM-Client repo,
mod runtime data (`EXE\REM\`: Lua, audio, fonts), RmlUi interface documents (`EXE\remui\`), PBR materials for the
"RemGfx" renderer (`MATERIALS\`), and Python art generators (`tools\`) (`AGENTS.md` "Layout"). The working branch is
`new-rem-client`; `main` (last commit 26 Oct 2026) and `REM-SP` (29 Aug 2026) are the older 32-bit layout. Created
6 Dec 2024; 26 open issues, none about controllers or subtitles (issue list read 23 Nov 2026).

**Two generations, read from the branches:**
- `main` / `REM-SP` (32-bit, HD Edition-based): `CHANGELOG.md` is HDE's ("inherited from Freelancer HD Edition",
  `AGENTS.md` "Gotchas"; its first entry is HDE v0.6, 27 Aug 2022). `EXE\dacom.ini` [Libraries] loads HDE's usual
  plugin set (jflp, DelayDisplay, HudShift, MP3codec, MPRep, numeric, ranks, storyfactions, Territory, TurretZoom,
  MultiIntro, WheelScroll, Zone, HUDless, HudFacility, HudTarget, HudStatus, NoNavMap) plus `rem-essentials.dll`,
  `moors.dll`, `Autoconnect.dll`, `shipclass.dll`, `console.dll`, `engclass.dll` and **`REM-Client.dll`** (a plugin
  then, 1.35 MB, closed; its strings: "Install Client Hooks", ImGui with an OpenGL 3 back end, `opengl32.dll`). The
  folder also holds `dinput8.dll` (145 KB, 2009, joystick strings), `opengl32.dll` (4.4 MB, 2026, OpenGL / Vulkan and
  `XINPUT9_1_0.dll` strings), `FLAR.dll` (2.2 MB, an OpenGL renderer with its own shaders, `..\FLARData\shader\`), ReShade
  and a 2.2 MB x86 `Freelancer.exe` (PE timestamp 2003, a patched 1.1 exe, not byte-identical to HDE 0.7.1's). Which of
  these replace Direct3D 8 in that layout: not verified. **FLvibed's address check resolves all 410 symbols on that exe**
  (`build\sigtool\sigtool.exe check`, 23 Nov 2026: 405 at the 1.1 address, 5 found by signature, 0 unresolved, the same
  result as on HDE 0.7.1's exe).
- `new-rem-client` (64-bit rebuild, since about 8 Nov 2026: commits "New REM client: REM-Client ..., 64-bit"):
  `BUILD_INFO.txt` lists the full package (`Freelancer.exe`, `common.dll`, `server.dll`, `rp8.dll`, `alchemy.dll`, ...
  all "Release|x64, VC143 CRT") and incremental updates with their validation. `dacom.ini` [RenderPipeline]
  `Backend = vulkan`; [Libraries] only the engine DLLs. The FLSharp / flplusplus fixes were "rewritten as C++ in the
  rebuilt modules" (`EXE\THIRD_PARTY_NOTICES.md`), and the adoxa / HDE plugins became switches in `EXE\rem.ini`
  (`numeric_damage` "adoxa Numeric Damage", `delay_display` "M0tah DelayDisplay", `zone_messages` "adoxa Zone",
  `wheel_scroll`, `chat_widescreen_shift` "adoxa HudShift", `modern_ui`, `hud_scale`, `ui_theme`, `colorblind_mode`).
  New data keys exist only for this client (`BUILD_INFO.txt`: `[SystemInfo] tradelane_speed`, a gate hardpoint
  `HpPortalRim`, `gate_tunnel.ini warp_style`).

**HDE / vanilla awareness.** The 64-bit client reads vanilla-format data (`freelancer.ini` [Initial SP DLLs] keeps
`Content.dll` and the stock sections) but is neither vanilla nor HDE code. **It derives from Freelancer Decomp through
Jeider's fork** (corrected 23 Nov 2026): `BUILD_INFO.txt`'s "upstream a977073" is commit a9770735f6 "Train and Lancer
effect" (8 Nov 2026, author Jeider) of `Jeider/Freelancer-Decomp` (GitHub API `repos/Jeider/Freelancer-Decomp/commits`;
description "Nomad Legacy Engine, base on Freelancer-Decomp"), a fork of `FreelancerDecomp/Freelancer-Decomp`; it is not
on the upstream's master (compare API: diverged, merge base 2444568). That fork builds 32-bit only (its README: "Everything
builds as 32-bit (`Win32`)"; `src/Freelancer.sln` at a977073 has only `Win32` configurations), so the **64-bit port is
REM's own, in the private REM-Client repository**: every REM engine binary is PE32+ x64 with a `REM-Client\bin64\*.pdb`
debug path (part "The 64-bit engine" below).

**Game facts.** None public in reverse-engineering form (the binaries themselves are now read: part "The 64-bit
engine"): the REM-Client docs (`docs/rem/essentials.md`,
`docs/rem/ui-modern.md`, `docs/rem/sectors.md`, cited in REM-Mod files) are in the private repository. `FLDOCS\` holds
the game's original documents (`BinaryEdits.txt`, the manual). `BUILD_INFO.txt`'s change notes are behaviour notes of
their rebuild (for example "the commodity trader sells equipment in the hold ... at the used price health x
ftol(price x 0.3 + 0.4999990), as the equipment dealer does"); a claim about the original game drawn from them would
need our own read of the 1.1 code first.

**Design reference only.** REM's modern flight HUD ("HUD on the cockpit's displays, status and 3D scanner as
holograms", commit 61d7f002, 15 Nov 2026; `hud_scale`, `hud_opacity`, a HUD editor per `rem.ini`) is a fellow
HUD-replacement effort; screenshots on the site or its YouTube channel could be looked at for HUD 2 ideas, nothing more
(closed source). REM has a Classic / Modern interface switch (its guide; the string table); HUD 2's pages fit REM's Classic mode (a proposal, not a decision). HUD 2's arch is inspired by REM's HUD: the maintainer saw a screenshot of it on a Freelancer modding Discord
server before any REM study (OW 2066-2069, 18 Dec 2026); credit REM for it wherever the arch is described.

## rem-essentials (rem-essentials-pub)

**What it does.** One plugin DLL loaded through `dacom.ini` [Libraries] (and `dacomsrv.ini` for server fixes;
`docs\configuration.md` "Manual installation"), configured by `EXE\rem-essentials.ini` (one switch per fix,
`[rem-essentials]`; flplusplus parameters in `[flplusplus]`). Features are registered by name with a side (Client /
Server / Always) and a compiled default (`src\main.cpp:20-75`), then read from the ini (`src\main.cpp:77-78`).
51 features: 34 from FLSharp (`better_updates` ... `pilot_names_fix`, `src\main.cpp:20-52`), 16 from flplusplus
(`timestamped_logs` ... `confine_cursor`, `src\main.cpp:60-75`), and one that is REM's own:
`jump_destination_waypoint_fix` (`src\main.cpp:54`).

**How it hooks.** Plain fixed-address patches with no byte check before writing: `rem::Patch` = `VirtualProtect` +
`memcpy` (`src\rem\patch.cpp:7-17`), `Hook(address, fn, length)` and `Trampoline`. The only guard is a version check:
`common.dll` and `server.dll` product build must be above 1223 (1.0), otherwise no patch and a message box
(`src\rem\version_guard.cpp:13`, `65`, `79-97`). That is the FLSharp pattern (`research\repos\FLSharp\src\main.cpp`
`CheckDllVersions`); it does not tell vanilla 1.1 from HDE.

**Addresses, and FLvibed's position at each** (Freelancer.exe unless a module is named):

| rem-essentials | Address | FLvibed |
|---|---|---|
| `cursor_visibility_fix` (default on): hook of the cursor-shown read in CursorUpdate | 0x41F30A, 5 bytes (`src\features\mouse.cpp:97-98`) | Same spot as FLSharp's `cursor_fix`. FLvibed's `CursorShown` / `CurrentCursor` are anchored on the setter / getter, clear of it (`core\flexe.h:371-374`; `docs\compatibility\README.md` line 41). Whether the pad cursor's hide works through this hook: not flown (same open point as for FLSharp) |
| `cursor_border_flicker_fix` (off): hook 0x420335 (19 bytes), byte patch 0x41EA9B | `mouse.cpp:103-107` | not used by FLvibed (grep of `core`, `modules`: none) |
| `mouse_warp_fix` (off): 0x41F7D1 byte, hook 0x41F7D3 (DirectInput Acquire) | `mouse.cpp:112-116` | not hooked by FLvibed; FLvibed reads the mouse at 0x616840 / 0x616844, which this fix writes (`mouse.cpp:9-17`, `72-73`); those are the same globals FLSharp writes (`docs\compatibility\flsharp.md`) |
| `quit_message_fix` (on): trampoline of the message pump's entry | 0x5B0B60, 5 bytes (`src\features\quit_message.cpp:24-25`) | FLvibed patches the exe's `GetMessageA` import, not the entry (`core\host\fixes.cpp:96-108`): different layers, as with FLSharp's identical fix (`docs\compatibility\flsharp.md` "Findings", 0.9.1 notes) |
| `jump_destination_waypoint_fix` (on): on jump tunnel entry, removes waypoints up to the one at the destination gate | hook 0x5037E1; calls 0x4C46A0 (entry i) and 0x4C46E0 (remove one) (`src\features\jump_waypoint.cpp:16-18`, `30-45`, `61-63`) | FLvibed calls the same 0x4C46E0 (`exe::RemoveWaypoint`, `core\game\space_nav.cpp:121-126`; `docs\game\README.md` 874-879) but does not hook 0x5037E1. No byte clash; a logical meeting point: both may remove route entries around a jump. Not in FLSharp f58ed01 (grep of `research\repos\FLSharp`) |
| `alchemy_crash_fix`: alchemy.dll +0x6FDD and +0x778D loops | `src\features\alchemy_crash.cpp:52-63` | FLvibed does not touch alchemy.dll; same as FLSharp `src\alchemy_crash.cpp:48-49` |
| `ship_buy_kick_fix` (server): server.dll +0x6FEEB call, +0x33000 | `src\features\ship_buy_kick.cpp:92-126` | FLvibed's FLHook plugin does not touch it; same as FLSharp `src\cheat_detection.cpp:87-99` |
| flplusplus features (saves path, screenshots, detail scaling, start location, ...) | `third_party\flplusplus\src\offsets.h:3-66` | HDE 0.7.1 already loads its own flplusplus (`docs\compatibility\README.md` lines 48-52); same meeting points |

**Read data used by these fixes** (all already in `docs\game\README.md` / `docs\game\engine.md`): mouse x / y
0x616840 / 0x616844, window width / height 0x679BC8 / 0x679BCC, cursor-shown flag 0x6107DC, main window HWND 0x67ECA0
(`mouse.cpp:9-37`). One not in our RE doc: the fullscreen flag `*(DWORD*)0x679BE5 & 1` (`mouse.cpp:39-43`; also
flplusplus `offsets.h:32`; FLvibed mentions it only in `docs\compatibility\flsharp.md`). Also `GoodInfo` layout pieces:
type at +0x4C (0 commodity, 2 hull, 3 ship), ship id +0x54, hull id +0x90, three equip-desc lists after it
(`include\rem\fl_types.h`), resolved through `common.dll` `?find_by_id@GoodList@@YAPBUGoodInfo@@I@Z`
(`ship_buy_kick.cpp:94`). Comparison: our RE doc covers the cursor / window / waypoint rows in more depth (for
example the waypoint array 0x672978, 24-byte entries, count 0x673374, at most 99: `docs\game\README.md` 874-879);
rem-essentials adds no fact we lack except the fullscreen flag and the GoodInfo offsets, both unverified by us.

**Can both run together?** On paper, yes, on an HDE-style 32-bit install: every meeting point is one FLvibed already
meets beside FLSharp, and FLvibed's signature-verified addresses fail closed where a plugin patched first
(`docs\compatibility\README.md` lines 52-56). Two caveats: (1) rem-essentials beside HDE's own FLSharp and flplusplus
would patch the same bytes twice (a problem of that combination, not FLvibed's; REM's `main` dacom.ini loads
rem-essentials and no FLSharp.dll / flplusplus.dll line appears in its [Libraries] list, read above); (2) the ini
default `cursor_visibility_fix = true` means the 0x41F30A hook is on wherever rem-essentials is. Not flown.

**Licence.** No licence file of its own: all rights reserved by default (the site footer says the same of REM's
tools). Its FLSharp parts are MIT and its flplusplus parts BSD-3 (`CREDITS.md`); FLvibed should take those from the
originals (`research\repos\FLSharp`, `research\repos\flplusplus`), never from this repository.

## Compatibility per tool (summary)

| Tool | Clash with FLvibed | Run together | FLvibed / bench use | Licence vs GPL-3.0 |
|---|---|---|---|---|
| REM 64-bit client (REM-Mod `new-rem-client`) | total for today's DLL: 64-bit process, every address moved; the `[Libraries]` loader is there for a 64-bit build | not today; see the support design | design reference (its RmlUi HUD); its binaries as a research target (new Ghidra project) | closed source: no reuse |
| REM server (private) | not FLHook: FLvibed's server plugin cannot load | no | none | closed source |
| REM 32-bit (`main`, `REM-SP`, until Oct 2026) | HDE plugin set + rem-essentials + closed `REM-Client.dll` (hooks unknown), FLAR / opengl32 wrappers; all 410 FLvibed addresses resolve on its exe | possibly; not flown | near-term target (d) | closed source (REM-Client.dll) |
| rem-essentials | meeting points at 0x41F30A, 0x5B0B60 (other layer), 0x4C46E0 (shared call), 0x616840/44 (shared globals): all known from FLSharp | yes on paper | reference only (cross-check of FLSharp / flplusplus addresses) | no licence: not reusable; use the MIT / BSD originals |
| ALE-Reader-Writer | none (offline tool) | n/a | maybe a bench or research tool for `.ale` files, if FLvibed ever edits effects | no licence: not reusable |
| LancerEdit plugin, Omarchy plugin, file storage | none | n/a | none | no licence |

The ranked recommendation of the first study, its open questions and its "not verified" list are replaced by the
support design below (the maintainer's order of 23 Nov 2026). Still true from it: rem-essentials is a reference only (the
fullscreen flag 0x679BE5 and the GoodInfo offsets could be confirmed in the disassembly if a feature needs them); the
file storage, the LancerEdit and Omarchy plugins are of no use to FLvibed (the storage's two zips, read 23 Nov 2026: a
Star Wars total-conversion's `DATA` (SW-WT 1.67, 4,372 files) and the Delphi source of the old MultiUniverse 1.1.3b
plugin).

## The downloads
*23 Nov 2026; all git-ignored under `research\third_party\rem_freelancer\`, nothing run.*

| What | Folder | Size | Pinned / checked |
|---|---|---|---|
| REM-Mod, full clone, all 9 branches; `new-rem-client` checked out at 3bf3bfe1 (23 Nov 2026 02:51, "REM-Client e981ffe4"), `main` as a worktree at 19414a4a ("Patch 0.4.9.3", 26 Oct 2026) | `REM-Mod\git_2026-11-23\`, `REM-Mod\main_19414a4\` | `.git` 6.4 GB, work tree 11 GB (API size 8.1 GB) | commit ids |
| The current client patch 0.5.2.1 (22 Nov 2026): `Freelancer.exe`, `rp8.dll`, `BUILD_INFO.txt`, its `hashes.ini`; the 0.5.2.0 `hashes.ini` (11,640 files); `version.ini` (0.1.0 to 0.5.2.1, launcher 2.2.13) | `REM-Client-patch\0.5.2.1\`, `REM-Client-patch\hashes_0.5.2.0.ini` | 12.5 MB | CRC32 = `hashes.ini` (`Freelancer.exe` eedf6c88). The 5.7 GB `full.zip` of 0.5.2.0 was not fetched: its binaries are in the git clone |
| The launcher's installer `REM-Setup.exe` (10 Nov 2026) and its unpacked .NET single-file bundle | `REM-Setup\2026-11-10\` | 106 MB | no checksum published |
| The launcher itself, `RemLauncher-2.2.13-full.nupkg` (Velopack), unpacked (648 files) | `REM-Launcher\2.2.13\` | 230 MB | SHA-256 = `launcher_updates/releases.win.json` |
| REM-Pub-File-Storage at 379aa3c3: its two zips, packed (unzip one to read it) | `REM-Pub-File-Storage\` | 553 MB | commit id |
| The guide (`guide.rem-freelancer.moe`: index, client, launcher, interface, faq, commands, getting-started, navmap, racing, missions) and the site's index | `guide\2026-11-23\` | 160 KB | date |

No REM server binary is published (rem-server is private, REM-Mod `AGENTS.md`), so none was downloaded. Ghidra:
a new project `research\ghidra\project_rem\REM.gpr` (never FLvibed's) holds HDE 0.7.1's `Freelancer.exe`, REM
0.5.2.1's and git 3bf3bfe's `Freelancer.exe` and git 3bf3bfe's `common.dll`, analysed headless; read-only copies in
`research\ghidra\bin_rem_x64\`, the scripts in `research\ghidra\rem_scripts\` (`ExportFuncs.java`: every function's
strings, calls, imports, constants; `DumpDecomp.java`), their output in `research\ghidra\rem_out\`.

## The 64-bit engine
*Read statically, 23 Nov 2026.*

**What it is.** Freelancer Decomp's C++ source (through Jeider's fork, above) ported by REM to x64 and extended: the
retail module set rebuilt as PE32+ x64 with VS 2022 (`BUILD_INFO.txt`), new `rem_dlss.dll`, `nvngx_dlss.dll`,
`amd_fidelityfx_vk.dll`, `remres.dll`. Still x86: the resource-only DLLs, `debuglib.dll`, `ebueula.dll`, `unicows.dll`,
`dw15.exe` and `movie.dll`, which a 64-bit process cannot load (how movies play: not verified).

**The C++ interface survived.** Undecorated (`undname`), `Freelancer.exe` exports the same 69 symbols as 1.1 and
`common.dll` 3,514 of 1.1's 3,859. **Of the 298 1.1 exports FLvibed binds by name, 290 exist in REM with the same
signature and 8 with changed types** (float returns became double, `bool` became `unsigned char`, `unsigned short`
became `wchar_t`); the mangled name carries the types, so a 1.1-typed lookup fails closed instead of calling with the
wrong ABI. **RTTI**: REM's exe keeps it (1,589 class vtables), 1.1's has none: 43 of the 48 `core\flexe.h` vtables have
their decomp class among REM's RTTI names, so a vtable is found by its type name in any REM build.

**Every address moves daily.** REM-Mod rebuilt the x64 exe 177 times between 25 Oct and 23 Nov 2026 (launcher 0.5.0.0
to 0.5.2.1); between 0.5.2.1 and the next day's build 1,971 of 1,998 recognisable functions moved, and every `flexe.h`
symbol found in both. **An address table per build is not maintainable**, and byte signatures would have to wildcard
every RIP-relative displacement: a 64-bit FLvibed resolves by names (exports, RTTI, strings: the resolver below). The
first address map (`rem_freelancer_map.tsv` beside this page, matched from HDE 0.7.1's exe; 373 of 410 symbols cited by
address in the decomp) seeds the resolver; its "weak" rows are guesses.

**Loading and scripting.** `dacom.dll` keeps the retail `[Libraries]` loader (`FCOManager::AddLibrary`, the decomp's
`src\dacom\dacom.cpp` 1296-1333), which is how FLvibed loads today: a 64-bit DLL there runs its `DllMain`. **No general
scripting**: the exe reads a few known Lua calls from `EXE\REM\Lua\` (`rem.AddInfoCard(` ...); the interface is **RmlUi**
(65 documents in `EXE\remui\`, `hud.rml` the modern HUD, data models bound from C++, no scripts): documents and styles are
data, new behaviour needs C++ in REM-Client. No plugin API or event bus.

**Renderer, input, audio, display.** `rp8.dll` is RemGfx: a Direct3D 8 device emulated on Vulkan 1.3 (ray tracing, DLSS /
FSR, Reflex); FLvibed draws through `IDirect3DDevice8` by vtable index (`core\game\render.cpp`), so whether RemGfx's device
matches is the first probe. Input: DirectInput8 and user32 only, no gamepad ("controller support is planned", REM's FAQ; still absent in the 18 Dec code at 699f2279;
key commands `USER_REM_*`). Audio: vanilla's voice tables plus REM's. Display: REM already does what FLvibed's display
module does (`rem.ini` `better_resolutions`, `run_in_background`, borderless, `dpi_aware`, `confine_cursor`).

**Data, server, launcher.** Text ini in the vanilla format; the story missions M01A-M13 and their voices remain, plus REM's
arcs; single player runs; physics differ (a floating origin, faster jumps and lanes). rem-server is closed, with its own
protocol; "everything that changes gameplay [is] FIXED in the code" (`rem.ini`). The launcher patches by `hashes.ini` CRC32
lists that include `dacom.ini` (an update that ships it drops a `[Libraries]` line), and its Repair deletes the whole EXE
folder (`RemLauncher.Core.dll` strings).

## Support design
*The maintainer, 23 Nov 2026.*

**The routes.**

| Route | What it takes | Cost | Risk | Gains |
|---|---|---|---|---|
| (a) A 64-bit FLvibed hooking REM's exe | an x64 build of the whole DLL; an x64 detour engine (RIP-relative relocation, 14-byte jumps); every game struct offset again (pointers are 8 bytes: 655 `Mem<>` reads and about 1,240 `+0x..` offsets in `core\game` / `modules`); the 416 `__thiscall` / `__fastcall` call sites to the x64 ABI; the one `__asm`; symbols resolved by name at run time (exports 290 / 298, RTTI 43 / 48 vtables, strings), byte signatures only as the last resort; a probe of RemGfx's D3D8 device | very high: months; most of `core\` touched | high: REM changes daily (every address moves); hooks in an online game whose team counts client changes as cheating; the launcher's update / Repair removes the install | everything FLvibed does, without REM's work; fails closed per symbol |
| (b) A plugin interface in REM | REM adds a versioned C interface: frame and UI-draw callbacks (or an RmlUi document slot), the comm line / voice event with its ids, an input poll and command injection, read-only game state (player ship, target, objectives), a plugin folder the launcher leaves alone, a stated multiplayer policy | low for FLvibed (one platform back end); REM's to build | depends on REM's will and priorities | stable across REM builds; the cleanest fit for subtitles and the controller |
| (c) Contributing to REM upstream | REM is closed, all rights reserved; FLvibed is GPL-3.0: REM cannot take FLvibed code into a closed client unless the maintainer licenses that code to them; data and designs can be offered (subtitle lines and timings, the controller binding design, HUD findings) | low to medium | licence and credit terms; REM's will | REM players get controller support (REM: "planned") and subtitles natively |
| (d) The 32-bit REM layout (`main`, 0.4.9.3) | one flown test: FLvibed in that `dacom.ini` beside rem-essentials, REM-Client.dll, FLAR / opengl32 / dinput8 / ReShade | low: addresses already resolve (410 / 410) | REM replaces it with Release 1; REM-Client.dll's hooks and the renderer chain are unknown | near-term REM support for those still on it; little future |
| (e) A target layer with a per-build resolver and an offline check (recommended with b) | FLvibed's game access through one platform interface per target; for REM 64-bit a resolver by names and a game-free "address check" run on each REM patch (fetch `hashes.ini`, the changed exe, resolve offline, report), like `sigtool check` today | medium (the layer), then per module | low: game-free, reversible | makes (a) or (b) a back end rather than a fork; the same layer serves Freelancer Decomp builds (flathack's, Jeider's) |

**Recommended:** (e) now, game-free; ask REM for (b) and offer (c) for data and designs (both need the maintainer's word);
(d) as one test when games are allowed; (a) only for what (b) does not get, starting with subtitles.

**Per module on REM 64-bit** (what it needs; the 1.1 hooks in `core\flexe.h`, their REM state in the map):
- **Controller**: input injection (`HandleKey`, `IsCmdHeld`, `MouseSteer`: not found statically), the UI hit test and
  the pad screens, drawing. REM's modern windows are RmlUi documents FLvibed's screen code does not know: pad navigation
  there is RmlUi's own (its keyboard navigation) and belongs in REM. Biggest player value (REM has no pad support);
  biggest cost under (a); the best case for (b) / (c).
- **Subtitles**: the comm line and the voice lookup (`Comm` likely at RVA 0x49F050; `FindVoice` not found), a text
  draw path. FLvibed's lines cover vanilla's voices only; REM's own (mission 14, arcs) have none. Smallest useful (a);
  a natural (b) / (c) as data.
- **Display**: not needed: REM does borderless, background running and DPI itself (`rem.ini`).
- **HUD / HUD 2**: REM has its own modern HUD (`hud.rml`, a HUD editor, `hud_scale`) beside the classic one; HUD 2 would
  be a third HUD; low priority. The bench needs nothing for REM; REM's documents are design references only.
- **Movies**: REM's `movie.dll` is x86 in a 64-bit process: how REM plays movies is unknown; nothing to design until a
  run shows it.
- **Autopilot, NPC, speedrun**: single player still exists and keeps M01-M13, but REM's physics and lanes differ
  (floating origin, faster drives); in multiplayer an autopilot is a bot on a server that polices clients: only with
  REM's explicit consent. Speedrun: single player only, low priority.
- **Server plugin**: nothing loads into rem-server; out of scope unless REM offers a server interface.

**What FLvibed's architecture must change** (for (e), then any 64-bit back end):
1. A platform layer under `core\` (`core\platform\`, a target per build: Freelancer 1.1 x86 (HDE, vanilla, REM 32-bit),
   REM x64, later Decomp builds), so `core\game\` asks the target for a service ("the comm line event", "the player's
   ship") instead of calling `exe::` symbols and offsets directly.
2. `core\flexe.h` split in two: the symbol list (names, meaning, types) stays one; the resolution becomes per target
   (the x86 signature table as today; for REM x64 a resolver by export name, RTTI type name and string anchor, failing
   closed per symbol).
3. 64-bit-clean code: a second build configuration (`buildlock.ps1` target), pointer-size-free game struct views, the
   detour engine for x64, no `__thiscall` in shared code.
4. The draw back end already has its seam (`hud2_kit_backend.h`): a RemGfx probe first; an RmlUi route only through (b).
5. Install: a 64-bit FLvibed must survive REM's launcher (a `[Libraries]` line it may overwrite, a Repair that deletes
   EXE): only REM can solve this cleanly (b).

**Needs the maintainer's word.** Contacting the REM team (their Discord, an issue on git.rem-freelancer.moe) and anything
public; whether FLvibed's code or data may be offered to a closed-source project, and on what terms; whether REM work
targets multiplayer at all (their anti-cheat stance); installing and running REM (the launcher is an installer that
writes outside the game folder and needs an account for multiplayer).

**Must wait for games.** Everything in game: FLvibed in the REM 32-bit layout; on REM 64-bit, whether RemGfx's D3D8
device serves FLvibed's drawing, how movies play, whether the comm / voice hooks fire as in 1.1, and any
single-player run. Each needs a REM install, which itself needs the maintainer's word.

## Not verified

- Every in-game statement: no game was run (no-games flag); all of the above is from the binaries, data and web pages.
- The address map beyond the four functions read in the decompiler; the "weak" rows are guesses.
- What REM 32-bit's `REM-Client.dll`, `dinput8.dll`, `opengl32.dll` and `FLAR.dll` hook or replace.
- Whether RemGfx's device implements the `IDirect3DDevice8` methods FLvibed calls; how REM's x86 `movie.dll` is used.
- Whether the launcher removes files it does not know (seen: Repair deletes EXE, patches delete listed files).
- rem-server: nothing of it is public.

## The resolver and the x64 work (where it stands)

Offline only: no game, no REM program run. **The maintainer's REM decisions (23 Nov 2026)**: target **both** REM 32-bit and
64-bit ("vanilla FL is 32-bit anyway"); the maintainer contacts the REM team, so an interface from them is a bonus, not
planned around; "keep all features and modules as natively compatible as possible with as few conflicts as possible";
REM gets its own instance later, only on the maintainer's word.

### The resolver: `tools\build\sigtool\remresolve.py`

One standard-library Python file beside sigtool. It reads an x64 PE image as data and finds a symbol by what a rebuild
keeps, never by address or bytes: functions from `.pdata` (cold fragments folded in, leaf functions as call targets),
each function's **tokens** (the strings and imports its RIP-relative operands reach), its calls in code order, and RTTI
(type descriptors, object locators, every vftable and its slots).

- **Recipes**: `vt:<class>@<offset>`, `slot:<class>@<offset>#<i>`, `tok:[...]` (the one function using all these strings
  / imports), `call(<recipe>)#k`, `caller(<recipe>)`, `export:<name>`. `learn` derives a symbol's recipes from a build where
  its address is known (the seed); `resolve` runs them on any build and gives an address only when every recipe that found
  something agrees: a conflict or an ambiguity gives **no address** (fail closed). Confidence: certain, likely, weak.
- **Seeds**: the map's REM columns (`rem_freelancer_map.tsv`), 1.1 vtable slots of classes REM names by RTTI (same length,
  inherited or own on both sides, else refused as an override), and **twin pairs** (`remresolve.py pair`): a 1.1 function
  and its REM twin by a unique string or two constants, by vtable slot, or by call correspondence inside paired neighbours
  (to a fixed point); a REM function under a quarter of the 1.1 size, or a call pair missing most of the 1.1 strings, is
  refused. "Common" pairs (the one function every twin of three callers calls) are leads only, never anchors.
- **The per-patch check**: `remresolve.py drift --recipes <tsv> --last <verified exe> <new exe>` labels each symbol LOST,
  WEAKER, DRIFT (size doubled or halved, or under a third of its strings kept), gained, stronger or same; exit 1 on any
  capital label, so a new REM build's table is not used until a reading confirms those symbols (about 16 s).
- Checks: `tools\build\sigtool\remresolve_selftest.py` (synthetic PE32+ images: moved functions, fragments, leaves,
  imports, nested RTTI; ambiguity, contradiction and a 32-bit image give no address; the pairs and the drift labels; 40
  pass).

**Measured** over 17 x64 `Freelancer.exe` builds of REM-Mod's `new-rem-client` (3dbb1f50 of 25 Oct to 3bf3bfe1 of 23 Nov
2026, one every two days, plus the 0.5.2.1 patch exe) and their `common.dll` / `server.dll`:

| What | Result |
|---|---|
| Exports FLvibed binds (`expmatch.py`) | `common.dll` 209 / 209, `server.dll` 80 / 80 in every DLL build |
| `flexe.h` vtables of classes REM names by RTTI | 43 / 43 in every build, certain (5 `flexe.h` vtables have no REM class) |
| Twin pairs on 3bf3bfe1 | 770 (231 unique, 236 slot, 303 call and common), 84 refused; holdout: 52 of 52 hidden unique pairs found again by the call step |
| Code symbols trusted (likely, read, slot or pair) and stable (no conflict, no drift from the first build that has them) | **80 of 254** (66 in every build; 49 whole functions); subtitles 11 of 25, HUD 13 of 47, display 6 of 10, controller 2 of 17, autopilot 0 of 4 |
| Read in the decompiler, both sides | 16 trusted symbols, all right; of 6 weak map seeds read, 5 wrong: **a weak seed is a guess**, never trusted |
| Drift check on real builds | 642b1435 and 0.5.2.1 -> 3bf3bfe1: nothing lost, weaker or drifted; 8b11373d -> 3bf3bfe1 refuses on `SelectWaypoint` (the wrong weak seed) |

The subtitles' symbols not trusted yet: `FindVoice` (a `std::map` find: no strings, no pair), `PlayArch` (drifts once),
`HudDrawPart` / `GetPlayerIObj` (weak), `ChatFlush`, `QueueNN`, `MainMenuButtonClick`, `IsPlayerInCutscene`,
`ControlSetProperty` and the return-address rows (`RetSceneSound`, `RetCommNext`, `RetComm1`, `RetMissionPreload1/2`),
which want an in-function anchor (the return address after the k-th call to a resolved callee). Not built yet: globals
by RIP-relative reference ("the n-th data reference of a found function"), Freelancer Decomp's vtable slot names as seeds.

### The x64 unit build and the platform layer

- `build.cmd test64` (`tools\build\buildlock.ps1 test64`): the unit-test set built by MSVC 14.44's x64 tools into
  `build\test64\fltest.exe`: 195 tests, 0 failures, 5 skipped. **Parked in lane `remx64`** (verified, its game-free subject
  nets passed on 43a6b12a): it touches DLL inputs (`build.cmd`, the pins), so `lane.ps1 merge` holds it until games are
  allowed (`..\.flvibed\no_games.flag`), although the x86 DLL it builds is the same. Not in `lane.ps1 verify` (60 s warm).
- Size pins per architecture (`core\fields.h` `FLV_ARCH_SIZE(x86, x64)`: 58 pins in `model_fields.h`, `hud2_state_io.h`,
  `page_scene.h`, every x86 value unchanged). The 32-bit-only tests skip on x64 through `tests\unit\test.h` `Need32Bit`
  (`fluf_hooks`, `fluf_probe`, `orig_image`, `memstat`, `iserver`); `wave_synth` pins its checksum per architecture (the
  x86 and x64 runtimes' `sinf` / `expf` differ in the last bit: 9 of 24,000 samples quantise differently).
- The release sources on x64: 28 errors beyond the pins (x86 register names in `CONTEXT` in `core\host\crashlog.cpp` and
  `core\game\debugverbs.cpp`; the one `__asm`, the subtitles' naked `HudDrawPart` hook) and many address-size warnings.
  **The compiler does not measure the game work**: 1,826 `exe::` uses in 165 files, 655 `Mem<>` reads, 87 hook installs
  and every x86 struct offset compile on x64 and are wrong there at run time.
- **The platform layer**: (1) the host-free code is 64-bit clean but for the pins (done in the parked lane); (2) a
  per-architecture register dump; (3) an x64 hook engine (14-byte jumps, RIP-relative relocation), the subtitles' `__asm`
  hook through it; (4) game access per target: x86 `flexe.h` and its signatures as today, x64 a table from `remresolve`
  (made offline per REM patch, keyed by the exe's CRC, or the recipes run in process at start) and per-target struct
  views. (1) and (2) are mechanical, (3) and (4) the project.

### Order of work

Subtitles first on REM x64 (the smallest footprint; REM has none), then the controller (REM has no pad support; its RmlUi
windows need their own navigation), HUD / display as the support design above.
1. **REM 32-bit**: nothing to build offline (410 / 410 resolve with today's sigtool); the first in-game REM target once
   REM has its own instance.
2. **Game-free, next**: the resolver's next seeds (globals, in-function anchors, the decomp's slots), aimed at the
   subtitles' and the controller's symbols; the drift check beside `sigtool check` for each REM patch.
3. **Game-free, then**: the platform layer's seams in `core\` (one symbol list, resolution per target) with no change for
   the 32-bit targets; the x64 hook engine with its own game-free tests.
4. **Needs the maintainer's word**: REM's instance; contact with the REM team; multiplayer scope on REM's server.
5. **Needs games**: REM 32-bit beside rem-essentials; on x64 whether RemGfx's D3D8 device serves FLvibed's drawing, whether
   the resolved hooks fire as in 1.1, how movies play.

**Not verified.** No resolved address was used in a running game; of the 80 trusted symbols 16 were read in the
decompiler, the rest rest on their seeds' evidence and build-to-build agreement; the x64 unit build covers the host-free
code only.
