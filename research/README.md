# research\ (local, git-ignored except this file and experience\legs\legs.tsv)

Big local data the work reads; nothing here ships or is needed to build. Grouped under a few headings; a new folder goes
under the heading it belongs to and gets its line here. The lists name the main contents, not every file.

- `game\`: the game's own files and what was extracted from them. `Vanilla`: the Freelancer 1.1 install and ISO and the
  HD Edition 0.7.1 installer. `vanilla_text`: the game's data files (INI) extracted. `strings`: the game's resource strings
  (`resources.tsv`). `story`: the mission scripts as text, one file per mission. `disasm`: disassembly listings and export
  tables of the game's binaries. `symbols`: the release builds' symbol files per version. `thn_work`: cutscene (THN)
  decoding and durations. `BonusDVD`: the game's bonus DVD assets.
- `ghidra\`: the disassembler, its projects and the binaries it reads (`tools\research\ghidra\README.md`). It belongs under
  `game\` but stays here while its server runs from it (the server holds the folder open).
- `third_party\`: other mods' releases (flathack, FLMM, REM, STRATOSPHERE, Frontierspace).
- `repos\`: cloned reference repositories (FLHook, Freelancer-Decomp, the upstream HD Edition, ...).
- `videos\`: the reference footage (the maintainer's playthrough, the speedruns, PvP), its catalogue and captions;
  `CombatTest.mp4` one combat test recording.
- `evidence\`: captures and notes behind the research docs (community mods, decomp, FLUF, ...), and: `bench` recorded event
  traces of autopilot and bench runs; `mockups` HTML HUD mock-ups and their frames; `downloads` files kept for one issue
  (e.g. a reporter's video); `win7_test` the Windows 7 test build and its notes; `meta` small records (the first full
  session handoff of 18 Oct 2026, the HD Edition uninstall-entry backup `.reg`, generated tables); `subtitles` the FLSubs
  archives the subtitle research inspected.
- `experience\`: the test loop's run history: runs, nets, bench proofs, legs, screenshots (written by the tools; never
  edited by hand). `experience\lanes_notes.zip` and `lane_scratch_notes.zip`: scratch files kept from removed lanes, one
  folder per lane (`experience\lanes\<lane>\verified\` stays loose: `lane.ps1` reads those markers).
- `saves\`: save files: fixtures, per-leg starts, all-missions sets, copies from instances; `scenes\` the scene saves
  (`scenes_skip_dock\` three later variants of SaveS466-468).
- `tools\`: research-only helpers: the Python environment (`tools\ocr\.venv`, a junction to the local apps folder),
  adoxa's tools, probes and analysis scripts.
- `stash_patches` (appears when needed): `tools\test\lane.ps1 remove` writes a removed lane's commits and uncommitted
  work there; once the lane's branch is kept, the folder is redundant. The leftovers of 25 Nov 2026 are on the branch
  `parked/stash-patches`.
