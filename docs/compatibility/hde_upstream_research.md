# The upstream HD Edition as a test install: switch now or later?
Status: current
Checked against: FLvibed 3c9c1390 (6 Nov 2026, short form: 23 watched-path commits: the module split P0-P11e (moves, comments, map rows) and docs; 40fe028e MOD_COMPATIBILITY reads against the code; 228 / 228 on the upstream exe; second install still not built (M7); decision unchanged)
Watch: docs/compatibility/README.md, docs/compatibility/README.md, tools/setup/install-hde.ps1, tools/test/README.md, core/flexe.h, docs/game/engine.md
Evidence: the two installs' `EXE` folders compared file by file; `build\sigtool\sigtool.exe check` on both exes; the clone's git history since the 0.7.1 tag; GitHub milestones and releases of FLHDE/freelancer-hd-edition and -installer
Sources: [file] docs\compatibility\README.md (the project's own list of what changed, 17 Oct 2026); [file] the clone and the install; [api] GitHub; `flsharp.md`

## What it means for FLvibed

Signature counts before today's (`docs\compatibility\README.md` sections 3 and 4): on the exe of `935a9c7` (pulled 17 Nov 2026) 348 + 2 by signature, 0 unresolved; 13 symbols re-cut on 25 Oct 2026 to code identical in 0.7.1's exe and vanilla 1.1's.

*Check-up 30 Oct 2026 ~23:30 (short form + HDE re-fetched, HEAD 5eb7bcb; 7 watched-path commits bf4d1d1..5eb7bcb):*
**The v0.8 milestone has a due date.** It is due 19 Dec 2026 (5 open / 8 closed, the same five as below; `starport.md`
section 10). Work is on `feature/new-solar-textures` (pushed 30 Oct); main's last commit is 25 Aug 2026. M8's switch
of the primary waits for the release itself; the milestone's due date is about seven weeks away. **The maintainer deferred M7, the second install (30 Oct 2026),
"until the mod is closer to feature complete".** At v0.8 the primary is re-installed from the release installer
(Plan step 7); M7's sweeps then run against v0.8 itself rather than a repository state. The upstream exe's patching
is now read in full:
- FLStaticPatch runs in HDE's CI on every push to main (`.github/workflows/update.yml`, over FLHDE/OriginalFLBinaries).
- `BinaryEdits.patch` has 79 active offset lines in 9 file blocks (exe and 8 DLLs).
- A bad patch fails the job before anything is committed, so a published upstream exe is always the whole patch set
  (`starport.md` section 10).
The 7 commits are harness and process lines (save fitness, the launch check, the save checkpoint kind) with no
effect on the decision.
*Check-up 29 Oct 2026 ~07:15 (short form, HEAD 067bf32; 3 watched-path commits 7518008..067bf32):* no effect on the
decision. Point 1 is firmer: after ca2ef92 no signature holds alignment padding as literals, so a later HDE exe that
differs only there (NOPs, leftover bytes) no longer breaks one by that difference - 211 / 211 on the upstream exe and 0.7.1's
(`research\evidence\discovery\sigcheck_067bf32.txt`), and `drift_check`'s new "signatures" line checks the test
install's exe on every run. `tools\test\README.md` gained the build lock and the run-judge hand-off (07294d8, 373634a): process,
nothing about the second install.
*Check-up 29 Oct 2026 (whole set, HEAD 7518008; 9 watched-path commits 77d8655..7518008):* **211 / 211 statically** on
the upstream exe, 0.7.1's, Discovery's and vanilla 1.1's (`research\evidence\discovery\sigcheck_7518008.txt`); the
decision below is unchanged. New ground for both HDE targets: **multiplayer**, verified on HDE 0.7.1's FLServer + HDE's
FLHook (`docs\design\multiplayer.md`), with the server plugin `flvibed_server.dll` built against FLHDE/FLHook 8829534
(`server\flhook\README.md`). The upstream repository's `EXE\FLHook.dll` is byte-identical to 0.7.1's (MD5 2cd3618a...,
checked 29 Oct 2026), so the plugin's FLHook is the same on both targets today. The LAN list fix (0689c29) stays out on
both HDE exes (adoxa's 13 bytes already there, `FLDOCS\BinaryEdits.patch` 103). `pump_no_block` (e89b007) sits beside
FLSharp 0.9.2's `QuitMessageFix` on the message pump (`flsharp.md`, U4 h) - one more item for the second install's sweep
(M7).
*Check-up 26 Oct 2026 (step 3 short form, HEAD e5c02cc; 14 watched-path commits 855745b..e5c02cc):* **202 / 202
statically** on the upstream exe, 0.7.1's, Discovery's and vanilla 1.1's (`research\evidence\discovery\sigcheck_e5c02cc.txt`).
FLvibed's borderless window (90a8b7f, `docs\game\engine.md` "Window mode path") stays out under HDE's DxWrapper /
d3d8to9 (`auto`), so the decision below is unchanged; the Reset fix e145662 (the comm portrait's back-buffer readback
only on the system's own D3D8) applies to both HDE installs alike (the same wrapper). Nothing contradicted.

**Decision (user, 21 Oct 2026): HDE 0.7.1 stays the primary test install and the benchmark baseline; the upstream
combination becomes a second, separate install for compatibility sweeps; the primary switches when HDE publishes
its next release (v0.8), which is when players move.** The reasons:

1. **The hooks are not the issue.** `sigtool check` resolves all 114 `flexe.h` symbols on the upstream exe at their
   1.1 addresses, and all 114 again in search mode. The upstream exe's ~25 byte edits (FLStaticPatch, plus the
   large-address-aware flag) sit nowhere near FLvibed's hook sites (`docs\compatibility\README.md`). Nothing about the exe forces
   a move.
   *Check-up 25 Oct 2026 (abf84ac):* the count is stale - `flexe.h` has **151 symbols** now, 24 of them from the UI
   build (the Options screen NN_Preferences, the pause menu, the maneuver bar, the control factories and classes, the
   cursor-shown flag; dd5bce6, 28dd009). `sigtool check` on the upstream exe must be re-run for them before this point is
   cited again, and the new NN_Preferences hooks live in the screen FLSharp 0.9.2's resolution patches live in
   (`flsharp.md`, U4) - both are items for the second install's sweep (M7). The conclusion (no exe reason to move) is
   unchanged in kind: entry detours and factory calls at 1.1 addresses FLStaticPatch does not touch, to be confirmed.
   *Check-up 25 Oct 2026 (073a665):* **confirmed statically.** `flexe.h` has 159 symbols (HUD 2 added 8); the 151 the
   evidence script parses (`research\evidence\discovery\sigcheck.py` over a joined copy, `flexe_join.py`; output
   `sigcheck_073a665.txt`) all match their bytes on the upstream exe and on 0.7.1's - the 24 UI-build and the 8 HUD 2
   symbols included. Still open for the second install: the in-process `sigtool check` with FLSharp 0.9.2 loaded (it
   patches call sites at run time) and the 8 entries the script cannot parse (IDEAS C6). HUD 2's other neighbours are
   unchanged between the targets: Territory.dll, Zone.dll and HudShift.dll are byte-identical in both `EXE` folders (its
   place line reads Territory.ini's formats and Zone.dll's zone edges); HUDless.dll differs (same 4,608 bytes, another
   hash) - its toggle beside HUD 2's root hiding is a sweep item (`flsharp.md`, IDEAS U4).
   *Check-up 25 Oct 2026 (855745b):* **195 / 195 statically** on the upstream exe, 0.7.1's and Discovery's
   (`sigcheck_855745b.txt`; every entry parses now), and by `sigtool check --scan --shift 16 --hooked` in da1363f on
   0.7.1, the upstream exe and vanilla 1.1. The project now has a third exe: vanilla 1.1 with a decrypted exe runs FLvibed
   (0d0bcb7; `docs\compatibility\README.md`), so "1.1 addresses" is tested on an unpatched build too. HUD 2 no longer leans on
   HDE's HudStatus.dll for the own-ship view (65cd6dd: the game's own panel view routines, six new symbols), one
   neighbour less that could differ between the targets. Still open: the in-process check with FLSharp 0.9.2 loaded (C6).
2. **What the switch would cost is the test baseline, not the code.** The autopilot's numbers, runbooks and sweep
   fixtures are measured on 0.7.1: the dock planner's timings (upstream removes Common.dll's maximum docking
   initiation distance, 0.7.1 multiplies it by 5), the M06 runbook (upstream disables goto during the Hovis race),
   M08 / M11 trigger changes (fixtures loaded into changed scripts), the window-mode byte sites the display matrix
   instances patch (upstream patches the exe differently), the mouse layer (upstream drops the Windowed Mode Mouse
   Fix `dinput8.dll` and lets FLSharp 0.9.2's cursor and Acquire hooks take over), the comm caption the subtitle
   speaker names sit beside (story NPC affiliation removed). Every one of these is a re-measure, and the campaign
   benchmark would restart from a different baseline mid-way.
   *Check-up 22 Oct 2026 (309f618):* the M06 item is weaker now - the race is flown by ring passes in cruise without
   goto (3f06367, `flrace.ps1`; IDEAS A8), so upstream's goto disable no longer touches our race flight (the rest of
   the M06 leg still uses goto / travel). The dock item is stronger: the autopilot now hands docks over to the game's
   own dock maneuver (636f9ef, ee2579a, GameDocksUs), the code whose initiation distance differs between the targets.
   *Check-up 24 Oct 2026 (1defa3f):* stronger again. The 0.7.1 baseline is now the speedrun benchmark itself - story
   checkpoints, par and fail limits per checkpoint (`docs\data\checkpoints.tsv`, `docs\data\SPLITS.md`), checkpoint saves for
   segment practice, ~200 judged M12 legs - and the speedrun preset's `ring_request` (a planet ring requested at p2 at
   full speed, landing 0.03 s after the request) is a dock timing that upstream's removed maximum docking initiation
   distance could change. A mid-way switch would invalidate the splits' history; the v0.8 rule is right.
3. **What the switch would gain now is available more cheaply as a second install.** The real gains are compatibility
   facts: FLSharp 0.9.2 (`flsharp.md`), TargetScreen's dynamic target view next to the HUD work, the split resource
   DLLs, the LAA exe. All of them are answered by a sweep against a second install (the signature check, the mouse
   layer, the subtitles' caption comparison, the display matrix), without touching the baseline. `CONTRIBUTING.md` section 9
   names both the release and the latest upstream as compatibility targets.
4. **Players are on 0.7.1 and will move on a release, not on a commit.** HDE's cadence: 0.6 (Aug 2022), 0.7 (Jun
   2025), 0.7.1 (Jul 2025); 153 commits since, no changelog section for them, the v0.8 milestone at 8 closed / 5 open
   (the open ones: reputation softlocks, nebula and station textures, pilot voices, a licence), no date
   on the milestone (21 Oct 2026; superseded below). Switching the primary at that release aligns
   the benchmark baseline with what players run and costs the re-measure once.
   *30 Oct 2026:* now scheduled: milestone due 19 Dec 2026 (`starport.md` section 10).
5. **An upstream install is not a download away.** No installer exists for the repository state; the installer repo
   documents the build (clone, 7-Zip the mod files under 2.05 GB, compile `setup.iss` with Inno Setup, which is not on
   this machine). `tools\setup\install-hde.ps1` then drives that installer unattended with the project's options. The test
   tooling knows one install root plus hard-linked mirrors (`Install\instances\<n>`), so a second root needs a
   parameter or a second checkout of the tooling's root (IDEAS M7).

## Findings
*21 Oct 2026.*

### What differs between the 0.7.1 install and the upstream clone
| Area | 0.7.1 install | Upstream (7c6186e) |
|---|---|---|
| `Freelancer.exe` | 2,519,552 B, installer-patched (window mode bytes) | 2,523,648 B, FLStaticPatch `FLDOCS\BinaryEdits.patch`: ~25 code edits, a data table at 0x666B8C-0x667068, LAA flag, 4 KB appended; sigtool 114/114 both ways |
| `Common.dll`, `Server.dll`, `engbase.dll`, `FLServer.exe` | 0.7.1 bytes | same sizes, patched (dock initiation distance removed, planets spin, speed test skipped, call sign fix, empty_cube_frequency, animation crash fix) |
| FLSharp | 0.8.0 (17 features) | 0.9.2 + Aug 2026 rebuild (43 features) |
| flplusplus | 359,936 B | 377,856 B, new ini keys |
| console | 89,088 B | 103,424 B (more commands) |
| Plugins added | - | TargetScreen.dll, VersionText.dll, LightingBugFix.dll (off), cyrillic_chat.dll, ReShade32.dll, d3d8_dxwrapper.dll, `*_tsr.dll` split resource DLLs, hderesources.dll |
| Plugins removed | `dinput8.dll` (Windowed Mode Mouse Fix) present | removed Aug 2026 (FLSharp cursor_fix / mouse_warp_fix instead) |
| `dacom.ini` | installer adds libcurl, gls_workaround, HudFacility / HudWeaponGroups / HudTarget / HudStatus (an installer option), FLvibed.dll (ours) | TargetScreen.dll, VersionText.dll; the Hud*.dll files still ship for the installer option |
| DATA | tag 0.7.1 | 110 files, +210 / -71 lines: UNIVERSE 37, SOLAR 35, SHIPS 11, SCRIPTS 7, MISSIONS 7 (M06, M08, M10, M11, M12, M13 as in `docs\compatibility\README.md`), INTERFACE 6, EQUIPMENT 4 |
| ReShade / dxwrapper | 0.7.1 versions | updated |
| Commits | - | 153 (Jul 2025-Aug 2026: 29 in Aug 2025, 25 in Apr 2026, 19 in Jul 2026, 18 in Aug 2026) |

### Release outlook
- Releases: 0.4.1, 0.5 (Jan 2022), 0.6 (Aug 2022), 0.7 (14 Jun 2025), 0.7.1 (15 Jul 2025); installer v0.7.1-1 on
  25 Aug 2025. Milestones: v0.8 open (8 closed, 5 open), v1.0 open (6 closed, 12 open), Backlog (26 closed, 62 open).
  97 open issues and PRs. Last push 30 Aug 2026 (repository), 22 Aug 2026 (installer: an M13 OpenSP warning, "general
  fixes"). No announced date (21 Oct 2026; superseded below).
  *30 Oct 2026 (re-fetched):* v0.8 is due 19 Dec 2026 (milestone updated 30 Oct; the same 5 open / 8 closed: #337,
  #285, #280, #116, #90), with no release since 0.7.1. v1.0 has 12 open / 6 closed; Backlog 62 / 26. Pushed 30 Oct 2026
  on `feature/new-solar-textures`; main's last commit 25 Aug 2026; wiki edited 27 and 30 Oct.
  (`research\evidence\community_2026-10-30\hde_milestones.json`)

### Plan for the second install
*Adopted 21 Oct 2026; in order.*
1. **Build the upstream installer** (one-off, repeatable): install Inno Setup 6 (not on this machine; a download,
   the user's OK), `git pull` the clone only when the user asks, 7-Zip `DATA`, `EXE` and the other mod files from the
   clone into `freelancer-hd-edition.7z` under 2.05 GB (LZMA2), compile `setup.iss` from a clone of
   FLHDE/freelancer-hd-edition-installer. Record the clone commit in the installer's name.
2. **Install it** with `tools\setup\install-hde.ps1` (the same unattended options as the primary) into a new root, e.g.
   `Install\Freelancer HD Edition (upstream)\`; the tool's side-effect clean-up applies unchanged.
3. **Teach the tooling a second root**: one parameter (or environment variable) read by `deploy.ps1`, `flctl.ps1`,
   `flsweep.ps1` and the instance mirrors, defaulting to the primary; `fldata.ps1` paths follow it.
4. **Its own data**: `tools\research\kbgen.ps1` tables fingerprinted for that install (kept apart from the primary's);
   fixtures copied only where the mission scripts are unchanged (not M08, M11; M06 only outside the race).
5. **The sweeps that matter**, as sections that name the root: signatures (`release-build` section), the mouse layer
   without `dinput8.dll` (pad cursor, fire-select, handback), the subtitle caption comparison (story NPC affiliation
   removed; FLSharp pilot-name fix), the display matrix (window-mode bytes under FLStaticPatch: `docs\game\engine.md`),
   docking from far away (no distance limit), the M06 race without goto, TargetScreen beside the HUD work.
6. **Write back**: `docs\compatibility\README.md` gets the FLSharp 0.8 -> 0.9.2 entry and each sweep's result;
   `docs\compatibility\README.md` the plugin differences; IDEAS C6, U4, U5, S6, M1 close from these sweeps.
7. **At HDE v0.8**: re-run `install-hde.ps1` with the release installer into the primary root, regenerate the kb
   tables, re-measure the runbooks and the campaign benchmark once, retire the upstream root or point it at the next
   clone state.

### What a second install needs
- Build the installer from the clone (7-Zip is on this machine, Inno Setup is not) or overlay the clone's DATA and
  EXE over a vanilla install by hand (the wiki's "simple installation"); `tools\setup\install-hde.ps1` already knows the
  unattended options.
- A second install root in the tooling (deploy, flctl, flsweep assume `Install\Freelancer HD Edition` plus mirrors),
  or a second checkout of FLvibed pointing at it.
- Regenerate the knowledge base tables for that install (`tools\research\kbgen.ps1`, fingerprinted), and keep its fixtures
  apart (M08 / M11 scripts changed).
- Then the sweeps that matter: the signature section, the mouse layer (pad cursor, fire-select, handback) without
  the dinput8 fix, the subtitle caption comparison (story NPC affiliation), the display matrix (the exe's window-mode
  bytes under FLStaticPatch), docking from far away (no distance limit), the M06 race without goto.

## HD Edition's dxwrapper: the yield in the clock and message calls

Read 3 Dec 2026 (unit GLASSWAIT) from HD Edition 0.7.1's `EXE\dxwrapper.dll` 1.3.7700.25 (`dumpbin /disasm` and `/imports`
of instance 23's copy; the API names decoded from the file's strings at VA 0x1074EA14..0x1074EAE8) and measured in game
the same day. Addresses are the DLL's VAs (preferred base 0x10000000).

### What it does `[data]`
- **11 APIs are inline-hooked.** The install routine 0x100A5DC0 (called from 0x1008CEA1 and 0x1008D857) takes each with
  LoadLibraryA(module), hooks it (0x1005D640: a jump at the API's entry to a stub, the original kept in a trampoline slot),
  then FreeLibrary. Every stub calls 0x100A5D00 and then jumps to the real call:

  | Stub | Module | API |
  |---|---|---|
  | 0x100A6050 / 0x100A6060 | user32 | GetMessageA / GetMessageW |
  | 0x100A6070 | kernel32 | GetTickCount (no prologue: call, then jmp [0x107CF268]) |
  | 0x100A6080 / 0x100A6090 | user32 | MsgWaitForMultipleObjects / MsgWaitForMultipleObjectsEx |
  | 0x100A60A0 / 0x100A60B0 | user32 | PeekMessageA / PeekMessageW |
  | 0x100A60C0 | kernel32 | SignalObjectAndWait |
  | 0x100A60D0 | winmm | timeGetTime (no prologue) |
  | 0x100A60E0 / 0x100A60F0 | kernel32 | WaitForSingleObjectEx / WaitForMultipleObjectsEx |

- **The yield, 0x100A5D00.** A per-thread block from TLS (fs:[2Ch], index [0x10793788]); +0x100 holds the cycle count of
  the thread's last yield. It reads QueryThreadCycleTime(GetCurrentThread()) and, once the thread has used **3,000,000
  cycles** since that stamp (`cmp ecx,2DC6C0h` at 0x100A5D86), calls **Sleep(0)** (0x100A5D90, through the Sleep import
  slot 0x101BC4C4) and re-stamps.
- Not hooked: GetTickCount64 and QueryPerformanceCounter (their entries keep the plain `8B FF 55 8B EC` in game), nor
  Sleep (not in the routine's list).
- The game reaches these calls on its own every frame: Freelancer.exe imports PeekMessageA, GetMessageA, timeGetTime;
  Common.dll GetTickCount, PeekMessageA, MsgWaitForMultipleObjects, timeGetTime; ReShade's d3d9.dll GetTickCount, the
  waits and the message calls.

### What it means for timing `[game]`
- On a busy machine Sleep(0) gives the core away: whichever hooked call comes first after ~0.7 ms of the game thread's CPU
  (3 M cycles at the 4.1-4.5 GHz measured) shows a wait of 0.1 to 50 ms while its thread time stays ~5 us. On an idle
  machine it should return at once (Sleep(0) with nothing else ready; not measured here `[assumed]`). A scope in `perf cpu` or the HUD 2 profile that calls one of these APIs can carry that wait:
  compare its wall time with its thread time before calling it the scope's cost (the nav map's "glass pass" wait of
  3 Dec 2026 was this, at mapcells::Frame's GetTickCount).
- The game itself takes 2-3 such yields a frame (callers d3d9.dll, Common.dll, KERNELBASE, Freelancer.exe), whatever
  FLvibed does.
- **FLvibed's raw GetTickCount calls added yields, not just moved them.** With the nav map open, mapcells' calls made
  ~1.1-1.3 yields a frame; read through GetTickCount64 instead, the frame had 24-31 % fewer yields (0.86-0.94 a frame;
  fewer in 137 of 138 paired 64-frame blocks; only ~0.2-0.3 a frame reappeared in the game's own calls) and was faster in
  97 of 138 pairs, by 2.5-9 % of the frame's wall time (a machine at 30-31.8 of 32 cores busy with 1-3 other games: shares
  only, the milliseconds depend on the load). With the map closed: no measurable change. Hence the game thread's wall reads
  go through `flclock::WallMs` (core\clock.h, GetTickCount64), never the raw GetTickCount; with that build (FLvibed
  3102c7f5e) FLvibed's own yields with the map open were 0.04-0.06 a frame (four 30 s windows, docked and in space).
  core\game\coreframe.cpp and modules\hud\src\hud2_data.cpp still had raw reads on 3 Dec 2026 (3 each).
  Instance 23, SaveC701, release build plus a measurement-only patch that counts dxwrapper's Sleep(0) through its import
  slot with the caller's module: `research\experience\runs\glasswait\gwab_20261203_075541_main` (the A/B; the patch and
  script beside it) and `gwab_20261203_083251_check` (the committed build).
- Not checked: dgVoodoo and the vanilla Direct3D 8 chain (no dxwrapper there: no such yield expected `[assumed]`), and the
  upstream HD Edition's dxwrapper 1.9.
