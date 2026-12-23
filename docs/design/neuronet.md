# The NeuroNet windows as full screens

**The maintainer, 7 Nov 2026:** "overhaul all other neural net screens with the same standard" as the nav map. What each window is in the game: `docs\game\windows.md`. The map: `map.md`. How HUD 2's pages are built, sized and walked: `base_rooms.md` "HUD 2's own docked pages".

## The tabs

Each is a page of HUD 2 (`modules\hud\src\h2_dock*.cpp`), docked and in flight; the game's window never opens, its stores and calls do the work.

| Tab | The game's window | The page |
|---|---|---|
| LOG | NeuroNetStoryStar | The journal's two tabs (MISSION / LOG), the live objective's place, where the player is; a death's log with its buttons (`h2_docklog.cpp`) |
| MAP | NeuroNetNavMap | `map.md`; the one page that stands with the game's window, grown over the screen (`h2_dockmap.cpp`) |
| INVENTORY | NN_Inventory | What the player has, their ship and its figures; MOUNT and UNMOUNT docked, JETTISON in space after a question of how many, COMPARE, BEST PRICES (`h2_dockinv.cpp`) |
| STATUS | NN_PlayerInfo | Rank, worth, the next level, the game's other numbers; every faction on one list with its standing, the card of the one in hand always up (`h2_dockstatus.cpp`) |
| INFO | NN_Help | Not help: the target's or the system's card. In space who flies in this system, the places found, the ships near, the zone's or the target's words; docked who keeps an office, what the base sells, its card (`h2_dockinfo.cpp`) |
| CHAT, GROUP | ChatControl, NN_GroupControl (multiplayer) | The log, the line typed, the channels and players; the group, what waits for an answer, everyone on the server (`h2_dockchat.cpp`, `h2_dockgroup.cpp`). Never tried on a server |

The older pages (`modules\hud\src\nnpage.*`, `pages\neuronet\`: an opaque page over the game's open window, with a hole where the game's text is wanted) stand only where HUD 2's own cannot be drawn.

## INFO: how its text is composed

The composition calls the game's own appenders (an infocard 0x57DA40, a string 0x57E2C0, the market 0x476080) into a RenderDisplayList the mod owns, in the order the
window's builders call them (0x474B90: docked, the base's header, card, market, companion card; in space, system, sector and the
zone the ship is in; 0x4754A0: a target's card), and reads it back through Common.dll's BinaryRDLWriter: the lines are the game's
by construction (`docs\game\README.md` "The INFO page's composers"). When: at the page's open and when the ship takes a new
target while it is up (the game's rule: a cleared target keeps the card). The market's lists stand in HUD 2's own grid (the maintainer, 12 Nov 2026:
"aligned, price column"): every item's name at one indent under its heading, the prices right-aligned in one column; the items' words and order stay
the game's. The card's styles as the game draws them (audit decision 56; `docs\game\README.md` "Rich text"): italic as GDI's synthesized
oblique, underline, bold as GDI's synthesized emboldening ("Synthetic emphasis", 13 Nov 2026), and the card's own colour where it sets one, else
the colour by role. `tests\game\info_compare.ps1` compares the older page with the window's own text, line by line.

## Rules

- From the research (7 Nov 2026, 37 pages read): a single item's jettison asks once more by a press, never a hold (XAG 115: a hold may never be the only path for a destructive action); tabs never shift (Cyberpunk's moving tabs break spatial memory); a row of lead in lists; the band in words and place, not colour alone; more than one way through a long list (filter, sort, page; XAG 112); scrolling never only on the right stick; a contextual side panel that follows the focus and stays, not tooltips (Microsoft: tooltips are wrong on a TV); text entry by the pad's own keyboard. For the LOG tab's new-information mark (not built): a marker rolls up from row to group to tab, clearing the last child clears its parents in the same frame, the state is saved, one action clears a page (Battlefield 6's failures; Everspace 2's mark-all).
- **The pause and the server:** the status window's numbers and factions are the in-process server's answer, and the pause stops that server: the world runs on until the answer is in (about a second on that tab), then stops.
- A dealer's or a job board's frame has no NeuroNet strip; the classic HUD keeps the game's own windows.
## Pause
*7 Nov 2026.*

`core\host\input.cpp` `GamePausedHook` answers true to the world's, `FrameUpdate`'s and the comm's updates only (by return address), so they stop while the window stays open (the game's own pause would close it); `SoundFrame` stops all sounds but the interface's: dialogue goes on from mid-word, its words on `flclock::SpeechSec`. `nn_pause` 0: no pause. Only in single player, in space, not under the autopilot. Seen in game: contacts; dialogue, on the MAP alone (21 Dec 2026). Not tried: multiplayer.

## The talking ship computer and NPCs (later; the study of 21-29 Oct 2026)
Can Freelancer have SkyrimNet-style LLM NPCs? Yes, and the game carries more of it than expected, but not in process and not now (Efficacy at the cost of Efficiency and, in process, Robustness: an optional module after the autopilot, the controller UI and the subtitles). Why:
- **Every output exists natively:** the comm system takes a voice id, message ids, a costume and a caption and shows the talking head (`pub::SpaceObj::SendComm`, in process in single player, on the server in multiplayer, so injected speech is single-player or server-side); voice lines are a profile plus a UTF of plain RIFF WAVE, so a generated line can go the same path; heads talk by a generic per-voice script, not phoneme lip sync (no visemes needed); text reaches the chat window, the subtitle panels, `PopUpDialog` and the Neural Net. Freeform talk yields to mission comms by the game's own inbox rules (16 slots, priorities, conflict cut-offs), shown where the subtitles' side chat already puts non-story lines.
- **Actions are the autopilot's surface** (`pub::AI` directives, `pub::SpaceObj`, cash, cargo, reputation), eligibility from the same state; a confirmation before any trade, cash or reputation action (ImmersiveAI's click for consequences).
- **World knowledge is the game's own, scoped:** news, rumours, bar offers, infocards, `faction_prop.ini`, `mbases.ini` rosters, the story text; tools over it rather than dumps. Persistent named NPCs are missing outside the ~30 story characters: identity is ours to define (base + role, ship nickname).
- **The shape:** a 64-bit sidecar (STT, TTS, embeddings, the LLM client, memory) over a named pipe; the DLL only reads state, injects comms and text and executes directives (the exe is 32-bit and not large-address aware on the test install; "one DLL" stays true for players who do not enable it). Latency is engineered (proactive transcription, sentence-streamed TTS, pre-warmed eligibility: Mantella, SkyrimNet, COVAS:NEXT); small local models are viable for narrow jobs, never for the autopilot.
- **First product: a talking ship computer**, not NPC dialogue: COVAS:NEXT (Elite Dangerous, MIT) reads the event stream, speaks unprompted only on events marked React, keeps the rest as context, acts through commands (FLvibed would act natively); one voice, no identity problem, HUD 2's alert cards as its display (N10). **Voice commands need no model:** push-to-talk, local STT, an intent grammar over the maneuver bar and directives (BeyondATC's structured design; N11), a pad feature.
- **The legal line:** Freelancer is under the Microsoft Game Content Usage Rules; new lines for the named cast and above all cloned actors' voices are the risk (Take-Two had GTA's Sentient Streets removed); generic pilots, bartenders and a ship computer with a stock synthetic voice are not. Open references with usable licences: COVAS:NEXT (MIT), Mantella (AGPL-3), CHIM (GPL-3), ImmersiveAI (Unlicense); SkyrimNet is closed, only its design transfers (decision prompts before dialogue prompts, silence allowed, templated live context, first-person memories with decay, condition-scoped knowledge, model routing by job).
## Open ideas

The live rows of the former research backlog (`docs/design/hud2.md` in git before 25 Nov 2026: the full text, sources and history of each id), shortened; the status in brackets.

- **N1** Dynamic NPC speech through the game's comm system: `pub::SpaceObj::SendComm` with a synthetic voice profile whose UTF (or a custom `IFileSystem`) holds a generated WAV per line; the head animation is a generic per-voice talk ... (later (theoretical); 24 Oct 2026: a piece verified - SendComm's line ...)
- **N2** Text-only NPC chat as the minimum viable step: chat input (`CTID`) or a pad push-to-talk -> LLM with faction / system / mission context -> chat window and subtitle panel; mission comms keep priority by the game's own inbox rules (later; 25 Oct 2026 (abf84ac): the pad's text entry exists - the own ...)
- **N3** Dialogue UI for it inside the controller-first UI work (`controller.md`): a pad-friendly entry and reply panel; `PopUpDialog` and the offer windows as native fallbacks (later; 25 Oct 2026 (abf84ac): the building blocks exist - the shared ...)
- **N4** An action registry with eligibility, cooldowns and an LLM-facing schema over what FLvibed already calls: `pub::AI` directives, `SpaceObj` create / destroy / dock / launch, `Player` AdjustCash / AddCargo / RemoveCargo ... (later; the surface grew on 22 Oct: native commodity buy / sell at the ...)
- **N5** World knowledge from the game's own scoped data: news, rumours, bar offers, infocards, `faction_prop.ini`, the story TSV, the world-lore pages (private) and `docs\game`, with conditions over system / base / faction / mission ... (later)
- **N6** Persistent identities for generic NPCs (base + role, ship nickname + designation) and generated bios from `mbases.ini` / `faction_prop.ini`; story characters from the subtitle data (later; a building block exists since 22 Oct 2026: the room character ...)
- **N7** Architecture: a 64-bit sidecar process (STT, TTS, embeddings, LLM client, memory store) over a named pipe; the in-game module only reads state, injects comms / text and executes directives. The 32-bit, non-LAA exe rules out ... (later (design decision recorded))
- **N8** Voice input (push-to-talk, local Whisper in the sidecar) as a controller feature; action eligibility pre-warmed during transcription, replies streamed sentence by sentence to TTS (later)
- **N10** A talking Neural Net before talking NPCs: an event-driven ship computer on the COVAS:NEXT model (React / Known / Hidden tier per event type over the host's event log; speaks unprompted only on React events; acts through the ... (later; 25 Oct 2026 (073a665): a display surface exists - HUD 2 shows ...)
- **N11** Voice commands without a model: push-to-talk, local STT, an intent grammar over the maneuver bar and the directives (dock, launch, formation, goto, target), the BeyondATC-style structured design; a controller feature that needs ... (later (controller-first UI candidate))

## Decisions
The maintainer's standing decisions on the NeuroNet pages (the latest word wins).

- Every NeuroNet screen is brought to the standard of the nav map (7 Nov 2026).
- No single page feels worse or less useful than its vanilla counterpart; no tons of blank space (7 Nov 2026).
- Aligned columns, a price column, in HUD 2's own grid (12 Nov 2026).
- Emphasis in the game's rich text as synthetic emphasis (GDI's oblique / bold of the page's own face), widths unchanged
  (12-13 Nov 2026, audit decision 56).
- A prompt only where it does something (the SCROLL prompt only while the text is longer than the page) (12 Nov 2026).
- The map's selection card opens beside the click on the mouse, "as quick as the original" (7 Nov 2026).
