# Where things stand, and the roadmap

## Start here
1. FLvibed is one DLL for Freelancer (1.1 and HD Edition). 0.5.0 is made for 1.1 and HD Edition 0.8 (OW:2313). Start: `AGENTS.md`;
   `CONTRIBUTING.md` sections 1-5 (words: section 4). OW:n = line n of `docs\OWNER_WORDS.md` (private), the maintainer's own words.
2. The goals: the maintainer's own text, `docs\design\goals.md`; how the work is done: `docs\design\working_goals.md`; the plan and
   the scope decisions: `docs\design\plan_050.md`.
3. **The one page to go on from (what is open, in which order, how): `..\.flvibed\lane_scratch\RESUME.md`.**
4. Last public release 0.4.8. Releases and anything public: the maintainer's word alone (`CONTRIBUTING.md` section 8).

A finished item is deleted from this page.

## 0.5.0 today (23 Dec 2026)
- Everything planned is built and joined: the light and glass alike on every renderer, the tutorial boxes, every alphabet, one size for every button sign,
  the drawers' and the speakers' soft fades, the reload rings, a target's parts on the pad, the game's text styles, the faction look's row.
- The final build (a92addc18, 23 Dec 20:10): the whole test, `testubsan` and a flight on both HUDs clean; not public. The classic HUD was flown whole that day and its faults cured by rules both HUDs share.
- The navigation line keeps its approved place behind and over the camera; its lean with the camera (their word of 23 Dec 15:42) is open: `navway.h` Hang says why.
- No beta label for now (their word of 22 Dec). What a player gets: `CHANGELOG.md`; what waits to be told or asked: the card queue.
- Left out, said in the players' pages: joining and right-to-left text, other layouts of the pad's keyboard.

## Next, in this order
1. The package of the final build, then into the maintainer's own game (their word of 22 Dec: each tested build).
2. On the same build: `buildlock.ps1 testasan`, `export_check.ps1`, `round_trip.ps1` as scripted. All before anything is public.
3. The package anew (`..\.flvibed\lane_scratch\publish.md` holds the order and the hashes), the feature page with new pictures, the replies' pictures.
4. What the maintainer finds in their game; their answers to the card queue.
5. "Publish" on their word: `..\.flvibed\lane_scratch\publish.md`.

## After 0.5.0
- The rest of the fix list; the rows of `docs\STOPGAPS.md`; then an unforgiving prune and refactor (OW 6 Dec 03:28), the older HUD 2's
  code first (kept only as the bench's replay library).
- Other mods and tools (`docs\compatibility\README.md`; `docs\design\plan_050.md` section F); the rebuilt game (the Freelancer-Decomp
  fork, OW:2354), a trial first: `..\.flvibed\lane_scratch\decomp_fork\target.md`.
- The bench's plan (`docs\design\bench_takeover_gaps.md`).

## Open bugs on GitHub
Open: 96 95 94 90 88 86 81 66 64 60 54 53 51 40 3. Fixed by 0.5.0: 95 94; built, closing recommended: 88 86 66 64 60 53 40 (86 is their own to judge); partly: 96 54 51; open: 90 81 3.
A reply to each is drafted and waits for the maintainer and the release: `..\.flvibed\lane_scratch\issue_replies\`.

## Never tried by anyone
A real controller on this build, a real mouse wheel, a server, exclusive fullscreen, a real Alt-Tab, dealers' own voices (test games are silent), the turret helper, a gun put on a chosen hardpoint.

## Open questions to the maintainer
`..\.flvibed\lane_scratch\card_queue_2026-12-05.md` (asked only as cards, when they are there).

## Test facts
`set hud_fade 0` first; free play SaveC701 (docked), SaveC702, SaveC706; a fight SaveG004; `tools\test\README.md` section 6. Test copies of
HD Edition 0.8: instances 68 and its clones 70 to 85; original 1.1: `vanilla11c`.
