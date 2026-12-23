# Audio: voices and dialogue

Verified facts about how Freelancer works (the game's code and data), with their citations. Index and conventions: `docs\game\README.md`.

**Where is what** (the sections, then the headings and bold lead-ins inside each; search the page for a name):
- *Voices and dialogue audio*: Neural Net voice · The Neural Net queue's step · No dialogue text ships with the game · Voice banks · Story sounds · Speaker gate · Dispatcher · Event gate

## Voices and dialogue audio
- **Neural Net voice (verified in game 17 Oct 2026):** voice `NNVoice` (string 0x5D24A8) resolved once at 0x489DE0
  (id cached at 0x671F5C, Voice* at 0x671F70). Lines go through a queue object at 0x671F50 (list head +4, count +8,
  max 4, a msg already queued is skipped): enqueue `0x489E80 cdecl(msg id, 0)`; player 0x489A80 thiscall(entry)
  (entry +0 msg, +8 sound handle): gate 0x41A3E0 (float 0x6166B0 > [0x5C7474] blocks), loads the sound if needed
  (0x553660 / 0x553590), `Voice vt[5]` GetSound, starts it with 0x4285F0, which calls PlayArchetype 0x428680 from
  0x42862E. A line whose sound is not loaded yet can be dropped (first request). 57 call sites queue fixed ids from
  globals filled by CreateID at startup: launch checks (must_have_mounted_*), dealers (mounted,
  loaded_into_cargo_hold, insufficient_cargo_space, not_enough_money, ship_purchase_complete, repair_complete),
  cargo_jettisoned, cancelled, trade lane disrupted, scanning_cargo, incoming missile/torpedo, objective_reached,
  danger / warning / sun corona / atmosphere, equipment destroyed, shield states, repair droids,
  target_out_of_range, waiting_to_dock, nnv_dock_too_far, click_on_characters_and_buttons. Room changes queue none.
- **The Neural Net queue's step (exe::NNPump 0x489E00; verified in game 4 Nov 2026):** the head line ended = drop it and
  play the next. Its one caller is 0x45C8C0, which does not run in flight while FLvibed hides the NeuroNet box: under
  HUD 2 one line in four played, the classic HUD three in four; each later line waited until the box opened. A queued
  line on an empty queue starts at once, so only the second and later ones showed the fault. FLvibed steps the queue itself
  while it hides the box (hudvis.cpp), except in a cutscene, where 0x489A80 plays nothing and the line would be lost.
  There is no native text for these lines: FLvibed's subtitles are their only text.
- **The game's own pause and the music (decompiled, and seen in game 22 Dec 2026):** the pause count's first +1 (0x42D6F0) calls 0x428550, which asks every
  source of the playing list to pause (vt +0x68), its last -1 0x428580 (+0x6C). A streamed source's (0x42A3A0, 0x42A3E0) does nothing for the background music,
  the one at [0x667CB0] (`SetClientBackgroundMusic` 0x4288E0): so the music plays on under a pause, and the ambience, the engines and the voices stand.
  FLvibed's pause under the map and the Neural Net asks the same call of the same list, but for the interface's own sounds: the music plays on there too.

Data facts verified by parsing the HDE files. The Freelancer.exe addresses are from static disassembly
only (not traced in game yet).
- **No dialogue text ships with the game**: the resource DLLs (string tables + RT_HTML infocards) hold
  news, rumors (infocards in MiscText), offers, objectives and logs, but no transcripts of voiced lines.
  Mission scripts and .thn files only reference line ids.
- `CreateID` (Common.dll, nickname hash): lowercase the string; `h = (h >> 8) ^ T[(u8)h ^ c]` with the
  CRC table of polynomial `0xA001 << 14`; then byte-swap h and return `(h >> 2) | 0x80000000`.
- **Voice banks**: `freelancer.ini [Data] voices = ...` → `DATA\AUDIO\voices_*.ini`: `[Voice] nickname`
  (or `extend` = add lines to an existing voice), then `[Sound] msg = <line id>`, `attenuation`, optional
  `duration`, `priority`. Audio file = `DATA\AUDIO\<voice nickname>.utf`. UTF root children are named
  `0x%08X` = CreateID(msg), and each leaf is a complete RIFF WAVE (format 0x55 = MP3, mono, 11025/22050 Hz).
  All 24,002 msg entries of HDE 0.7.1 resolve. 114 banks, 26,769 clips, ~758 min.
- UTF file: "UTF " magic, +8 node block offset, +24 string block offset, +36 data block offset. Node
  (44 bytes): +0 next sibling, +4 name offset, +8 flags (0x10 dir, 0x80 leaf), +16 first child (dir) or
  data offset (leaf), +24 data size.
- **Story sounds** (cutscenes, room scenes): `DATA\AUDIO\story_sounds.ini` `[Sound] nickname, type = voice,
  file = Audio\Dialogue\<speaker>\<nickname>.wav` (MP3 in WAV, ~52 min). A `.thn` SOUND entity has
  `template_name = <nickname>`, and an event `{ t, START_SOUND, { "<entity>" }, { duration = d } }`.
- Line ids name the speaker: `DX_M01_0100_KING` (mission comm), `dx_s006x_0002_King` (story scene s006x),
  `GCS_ML_*` (base speech fragments), `gcs_*` / `rms_*` (space chatter fragments; `+`/`-` suffix =
  intonation variant). Mission `[Dialog] Line = <from>, <to>, <msg>`; `Act_EtherComm = <voice>,
  <name ids>, <to>, <msg>, -1, <head>, <body>[, <comm costume>]`.
- Space and base chatter is built from fragments (faction, formation designation, number, base, system,
  commodity).
- Fragment ↔ game object: `msg_id_prefix = <prefix>` in system INIs (systems: `gcs_refer_system_Li01`),
  mbases.ini (bases: `gcs_refer_base_Li01_01_Base`, name = universe.ini [Base] strid_name of the same
  nickname), faction_prop.ini (`gcs_refer_faction_li_lsf`, names = initialworld.ini [Group]
  ids_name / ids_short_name of `affiliation`), goods.ini (`gcs_gen_commodity_boron`, name = the
  equipment entry of the same nickname) and shiparch.ini. Several goods reuse another good's prefix
  (commodity_vips and commodity_prisoners both use `gcs_gen_commodity_boron`). Msg ids append
  suffixes: `-`/`+`, `_base-`, `_short`.
- Formation designations ("Alpha 3-7"): `gcs_refer_formationdesig_N` speaks string 197808 + N − 1
  (Alpha, Beta, …, Omega, Red, …, Yellow, Matsu, …, Yanagi; 29 in all, `permutation_count =
  gcs_refer_formationdesig, 29` in voice_properties.ini). faction_prop.ini `formation_desig = first,
  last` string ids picks each faction's range. Ids sometimes zero-padded (`_07`).
- GCS variant counts: voice_properties.ini `permutation_count = <msg base>, N`.
- Bases name their "run by" fragment: universe.ini [Base] `BGCS_base_run_by = W02bF35` (base speech
  `GCS_ML_W02bF35` = "Run by …").
- Some lines exist twice: e.g. `DX_M01_1525_KING` is a bank entry (king.utf) and a story sound in
  DIALOGUE\MISSION13.
- Scene mixes: gf_sounds.ini `mix_s002xe` … `mix_s072d` (19 files, up to 3.4 min) carry whole room
  scenes as one track.

| Address (Freelancer.exe) | Meaning (static) |
|---|---|
| 0x430B00 | load a voices INI (called from the [Data] loader at 0x5B0DA3, key string "voices" 0x5E6A68) |
| 0x667E18 | voice registry (std::map voice id → Voice; head node ptr 0x667E1C, size 0x667E28) |
| 0x430AB0 | `Voice* __cdecl FindVoice(u32 voiceId)` (null if unknown). Callers: 0x457200, 0x489DF1, 0x4CAE5B, 0x4CDF56, 0x4CE015, 0x4CE20A, 0x4CE560, 0x553597, 0x554D64 |
| Voice vt[5] (+0x14) | `Sound* GetSound(u32 msgId)` (null if the voice has no such line); the returned object's vt[14] (+0x38) gives an int used as a maximum (priority?) |
| 0x4CDF40 | iterates a comm record: voice id +0x3C, msg ids from +0x44, count +0x84 (likely the client-side comm = fragment list) |
| 0x4571C0 | GCS variant pick: the msg name's trailing `_N` → random variant `rand()*N >> 15`, then CreateID + FindVoice + GetSound |

**Dialogue playback, verified in game (FLSubtitles, 17 Oct 2026, HDE 0.7.1):**

| Address (Freelancer.exe) | Meaning |
|---|---|
| 0x4CE000 | comm received by the client comm player: `thiscall(player, ?, CommRecord*)`, ret 8 (the record is the **2nd** argument). Record: +0 sender obj id, +4 receiver obj id, +0x3C voice id, +0x44 msg ids (u32[16]), +0x84 count. Called when the comm starts playing (the intro's Freeport 7 lines arrived 5–12 s apart, matching the clips); covers mission comms, ATC and NPC chatter (one call per assembled message). Prologue `83 EC 34 53 55` (5). **+0x88 PermutationIds** (17 Nov 2026, static read, not seen in game): an IDS of an order string; the only reader, the comm voice player 0x4CAE10 (`004CAEBF mov eax,[edi+0x88]`), queues the clips as `ids[perm[i]]` (audio only; decomp `hud_comm.cpp:498-584`); chatter sends IDS 19001-19012, all identity ("0, 1, ..."), mission comms 0 with one piece: in 1.1 the record order is the spoken order (`docs\design\hud2.md` S3) |
| comm player state | (18 Oct 2026, verified in game) The comm player ("RadioReceiver", factory 0x4CD2E0: 0x5B8 bytes, ctor 0x4CD350, vtable 0x5D764C; update method 0x4CD9D0 = vt[11]) is `this` of 0x4CE000 (the host captures it). **+0x460 byte = a comm is playing** (set when one starts, cleared by the update when 0x4CBC40 reports the current one finished; stays 1 across back-to-back lines of a conversation); +0x45C current comm's priority; +0x454 the pending-comm queue (0x4CDE50 pops the next). Debug `commplaying`, `commstate` |
| 0x428680 | `u8 __cdecl PlayArchetype(SoundArchetype*, flags*, handle* out, int)`: every sound archetype started, at the moment it starts; nonzero = started. The archetype's nickname id (CreateID) is at **+4**. Callers: 0x4CB18D first piece of a comm, 0x4CC020 each following piece (real per-piece start times), 0x4575A5 THN SOUND entity start (cutscenes, room and bar scenes, scene mixes). Prologue `53 8B 5C 24 08` (5) |
| 0x42AE40 | `SoundArchetype* __cdecl FindArchetype(const ID_String* id)` (story_sounds.ini / sounds INIs, loader 0x42B030, archetype ctor 0x42B7B0 with base vtable 0x5CA604) |
| 0x4570A0 | THN SOUND entity: resolves `$BGCS_Base_Name` / `$BGCS_Base_Run_By` and `VoiceProfile_*` lines via FindVoice + Voice vt[5] GetSound (return 0x457216) just before starting them; 0x457081 = `CreateID(template_name)` + FindArchetype for story sounds and `mix_*` |
| Voice vt[5] callers | 0x5535B3 / 0x431546 preload a mission's lines when it loads; 0x554D7B releases them; 0x4CDF7D, 0x4CE231, 0x4CB020, 0x4CE58F = comm path; 0x457216 = room scene |
| 0x431012 | voices INI loader: CreateID of every msg at startup |
| 0x46A150 | `void __cdecl ChatPrint(int, const void* rdl, u32 size)`: adds Freelancer rich text (RDL nodes {u32 type, u32 len, payload}: 1 TRA {u32 attrs (0xBBGGRR00 colour, bits 1 bold 2 italic 4 underline), u32 mask}, 2 text (UTF-16, NUL), 6 style u16, e.g. 0x5C12 dialog) to the chat log, also in single player (technique from ChaosMod) |
- New game opening (Freeport 7) plays as `mode=cutscene` with camera 0x6792F8 and mission comms; the landing at
  Manhattan is the scene mix `mix_s002xe`; the "PERSONAL ENTRY" texts are DisplayMissionMessage, no voice.
- Room scenes (bar conversations) are letterboxed but run with camera 0 (base), not the cutscene camera.
- server.dll (in process in single player): `?GetRep@SpaceObj@pub@@YAHIAAH@Z`, `?GetAffiliation@Reputation@pub@@YAHABHAAI@Z`,
  `?GetShortGroupName@Reputation@pub@@YAHABIAAI@Z` (string id → "Police", "DSE", "Gateway"),
  `?GetAttitude@Reputation@pub@@YAHABH0AAM@Z` (attitude of a sender towards the player's rep) work from the client.
- Flight HUD geometry (HDE, Advanced Widescreen HUD, 3840x2160; scales with the height, anchored to the corners):
  bottom-left panels end 0.613 H from the left, bottom-right ones start 0.564 H from the right, both 0.30 H tall;
  throttle bar 0.044 H; maneuver bar at the top centre down to 0.155 H; the chat log grows upwards from 0.30 H on
  the left; system name / objective texts type at the top left (~0.21 H).
- Front end: Escape on the main menu opens the Exit dialog (`ExitButtonBox0` = Yes, `ExitButtonBox1` = No); Escape
  skips the startup movies, Space does not. The rumour/offer window in bars: `OfferDialogCloseButton` /
  `OfferDialogClose2Button`. Bar character hover cursors: `talk_story` (story star), `talk_rumor`, `talk_bribe`,
  `talk_blowoff`, `talk_mission`.
- Load lists sort by `[Player] tstamp` read when the game starts; changing a save's tstamp later does not reorder
  the list until a restart.

**Chatter grammar (Content.dll, HDE, static disassembly via dumpbin, not traced in game).** NPC radio chatter
is built server-side in Content.dll: about 70 builder functions (0x06ED6DD0–0x06EE6C30 at the HDE load
address 0x06EA0000) each append msg ids in a fixed order to one comm and send it. The full table, one
template per builder, is `docs\data\chatter_grammar.tsv` (header explains the columns). Helpers:

| Address (Content.dll) | Meaning (static) |
|---|---|
| 0x06EB5770 | append a msg id to the comm being built (ids come from `pub::GetNicknameId`, Server.dll import at [0x06FB3684]; Common.dll `CreateID` is [0x06FB3000]) |
| 0x06F937C0 | generic `vector<T*>` insert (also queues line objects into a conversation) |
| 0x06EEAF10 | variant: `"<base>_%02d<suffix>"`, random N within the voice's `permutation_count` |
| 0x06EEB210 | ship name part: 0 = `gcs_dhail_mbid_trader(s)/patrol(lers)` + `_leg`/`_ill`, 1 = `gcs_refer_formationdesig_%02d`, 2/3 = the numbers (`gcs_misc_number_%d`, `-` when it ends the sentence) |
| 0x06ED6800 | send the built comm |

Example, an NPC docking request (0x06ED6DD0): `gcs_misc_thisis+`, the speaker's faction `_short`
(`gcs_refer_faction_player_short` for the player), designation, number, `gcs_misc_dash`, number,
`gcs_misc_to`, the base's `msg_id_prefix` + `-`, `gcs_dockrequest_request_0N+`, then
`gcs_dockrequest_todock-`/`tomoor-`/`toland-` by the dock type ("This is Liberty Navy Alpha 1-2 to Planet
Manhattan. I'm requesting to dock."). `_p`/`_s` msg variants are the plural ("we") / singular ("I") forms.

**Chatter triggers (Content.dll, HDE, static disassembly, not traced in game).** Per-builder conditions are
in the `trigger` column of `chatter_grammar.tsv`; the machinery that applies to all of them:
- Each builder is the constructor of a 0x30-byte line object (vt[1] = "built OK"; +0x28 = string id
  19000 + number of pieces, the "Comm STRIDS" ordering table in the resources). A conversation object
  queues its lines; the chatter manager (global object 0x06FD1C08, controller id at 0x06FD1C74,
  heartbeat 1 s) keeps the running conversations.
- **Speaker gate** (every builder): the speaker's voice (`pub::SpaceObj::GetVoiceID`) must have the role
  bits in `voices_*.ini [mVoiceProp] Voice = ..., supports_roles = ...` (parser 0x06FA692C, test 0x06FA6E30 = all bits set):
  combat_lev_1 0x4000, combat_lev_2 0x4, combat_lev_3 0xC004 (= both + 0x8000), scan 0x8, hail_hailee 0x10,
  hail_dock 0x20, dockrequest_dock 0x40, dockrequest_docker 0x80, behavior 0x100, misc_chatter 0x200,
  fidget 0x400, combat_dock 0x800, random_mission_ship 0x1000, mission_commission 0x2000. HDE voices: 17
  full pilot voices (dockrequest_docker, scan, combat_lev_3, hail_hailee, misc_chatter, fidget,
  random_mission_ship), 12 combat_lev_2, 12 combat_lev_1, 3 base voices (hail_dock, dockrequest_dock,
  combat_dock). A missing role (or a missing line) drops the line and the rest of its conversation.
- Every builder also has `if (rand()/32768 != 0) skip` (e.g. 0x06ED6E95): always 0, so it never blocks.
  Real 50/50 choices use `(rand()*2) >> 15`.
- **Dispatcher** 0x06EE8D70 (`this` = 0x06FD1C08) takes an event whose vt[0] returns the kind 1-25 and
  creates the conversation: k1 0x06EE2000 dock hail, k2 0x06EE6E60 docking, k3 0x06EE8880 launch,
  k5 0x06EE4CD0 player hail, k6-16 0x06EE2C20 combat, k17-24 0x06EE55F0 scan, k25 0x06EE7B00 fidget.
- **Event gate** 0x06EEBD10(kind, mgr, A, B), record 0x06EEB920 (last 10 per kind): global switch
  0x06FCE368 = !clamp (mission `Act_GCSClamp = true` / mission ini `gcs_clamp` silences all chatter); an
  NPC that is not owned by the global controller 0x06FD0E64 (inferred: mission-scripted ships) only
  passes kinds 6, 7, 8, 10, 11, 13-16; kinds 1-4 need A (0x06F73A40) and pass at once when B is the
  player (so bases always answer the player); otherwise a same-kind
  event recorded within 10 km (distance² < 1e8) of A (or B) and younger than the kind's cooldown blocks
  it, then `rand()/32768 < probability`. Hardcoded config 0x06F5CDA0: cooldown k2 12 s, k25 30 s,
  k6 6 s, k8 6 s, k7 0 s, k9-11 and k13-16 3 s, all others 15 s (k1, k3, k12); probability k6 0.05,
  k7 0.4, others 1. The dispatcher gates k1-3; the manager's message handler gates k6-16 and the fidget
  timer k25; k5 and the scan kinds have no cooldown.
- Shared conditions: "NPC" = found in Content's per-system ship list (0x06F73990); the player's ship is
  never in it (and trent_voice has no supports_roles), so the player never speaks chatter. Formation: list from 0x06F66220 (formation id at
  ship+0x154), leader = its first member; "follower" = ship+0x14C set and +0x154 != -1. The leader of a
  formation does the full exchange only when its **ship id % 5 == 0** (deterministic per ship);
  otherwise each ship just says its own line. Job type = ship+0x178 → vt[0x28]: 2 trader, 3 and 4
  patrol (3 = waypoint patrol, has a waypoint count via vt[0x4C]); job vt[0x34] = target (^dest).

| Kind | Source (static) |
|---|---|
| k1 dock hail | manager message 0x2D (a ship comes near a base, inferred; sets a 30 s timer); ambient NPC, not a follower |
| k2 docking | docking request handler 0x06F6E110 (response r of 0x06F6D820, posted unless r = 5), queue re-check 0x06F6E9D0 (r = 4, "now cleared" flag), trade lane handler 0x06F6FCB0 (r = 4, then `pub::SpaceObj::LaneResponse`). Base answer by r: 0 responsehostile, 1 none, 2 denied/nofit, 3 standby/delayed, 4 granted (then `pub::SpaceObj::Dock`). Target type (`GetType`): 0x40 jump gate / 0x800 jump hole → convoy gate lines, 0x80 trade lane ring → tradelanestart, 0x400 airlock → none, else base docking |
| k3 launch | launch handlers 0x06F5D690 / 0x06F607E0 |
| k5 player hail | manager message 0x1F (0x06EE9900; inferred to be the player's hail) |
| k6 hit | engine message 0x0D: damage > 0, cause 2-5 or 7, victim hull (`GetRelativeHealth`) < 1.0 |
| k7 destroyed | engine messages 0x38 (destroyed ship) and 0x39 with field +0x10 = 1 (killer) |
| k8 in sights | `ContentCallback::ship_in_sights_event` → message 0x100E |
| k9 / k11 / k10 | `ContentCallback::combat_state_notification` (0x06F34090) → message 0x1001: type 0 → k9 engage, 1 (too far) / 2 (too tough) → k11, 3 / 4 → k10 combat over (3 = followers say rejoiningform) |
| k12 help | 0x06F70580: an NPC within 5 km joins a fight on another NPC's side (sets its attitude) → message 0x1003 |
| k13 drift | `ContentCallback::combat_drift_event` → message 0x1002 |
| k14 flee | `ContentCallback::request_flee_destination` (0x06F34CE0) → message 0x1004 with the FleeReason: 0 tough, 2 damaged, 3 noweapons, else other |
| k15 friendly fire | player-damage handler 0x06F6FF90 → message 0x1005 (first field 0) |
| k16 new leader | formation leader replaced (0x06F5E680) → message 0x1009 |
| k17-24 scan | scan state machine 0x06F0CBC0 / 0x06F0DA00: 17 announce and 18 nothing found only with faction_prop `scan_announce = true`; 19 order drop (scan_for_cargo good found); 20 NPC complied (comply + happy, player: happy); 21 NPC refused (`AI::get_scan_response` 1/2); 22 angry; 23 silent; 24 loot destroyed |
| k25 fidget | manager timer (message 0x20, 0x06EEA890): each 1 s heartbeat a 1/120 roll, an ambient formation leader (not in combat) within 2.5 km of a player; topic roll r: < 1/30 rumor, < 0.2 status (whatstatus + every wingman's saystatus, or the waypoint question), else simple / cargo talk |

Thresholds: taking_damage_worst when hull < 0.49, inflicting_damage_worst when the target's hull < 0.33;
saystatus damagelarge < 0.30, medium < 0.75, small < 1.0, else none; base hails are hostile at attitude
≤ -0.6; dock type 1 berth (todock / clear_berth), 3-5 moor (tomoor / clear_moor), 6 docking ring (toland /
clear_ring, no number), 2 none; docking numbers above 20 are read digit by digit (0x06EEB590).
Needs an in-game trace: what engine messages 0x2D, 0x38, 0x39, 0x0D and 0x1F are exactly, the maintainer of
controller 0x06FD0E64, the NPC predicates vt[1]/vt[2], job types 3 vs 4, how queued lines are timed.

**Base and bar speech (data files, HDE).** Room conversations are Lua 3.2 bytecode scenes in
`DATA\Scripts\GCS\GCS_{FM,ML}{Sit,Stand}_<code>_NN[_MP].thn` (637 files); each SOUND entity names
`VoiceProfile_<msg>`. A `$`-prefixed msg is a placeholder Freelancer.exe resolves per base
(error text "No BGCS_base_run_by specified for base %s, cannot resolve voice profile message %s"); the
voice banks also hold a default clip under the placeholder name. Scenes that join two pieces into one
sentence: W02aF `$BGCS_Base_Name` (= `GCS_ML_W02aF_<base>`, "Welcome to Harris") + `$BGCS_Base_Run_By`
(= `GCS_ML_<universe.ini BGCS_base_run_by>`, e.g. W02bF37 "run by LWB", W02bF35 "a Liberty Planet");
A03aG `$BGCS_Faction_Rebuff_ML/FM` (= `GCS_ML_A03aG_<faction>_grp`, "The Corsairs don't") then scene
A04aG (`GCS_ML_A04aGNN`, "waste any time hunting down people who cross them."); D06aG `GCS_ML_D06aG00`
("Oh, well, I work") + `$BGCS_My_Faction_ML/FM` (= `GCS_ML_D06aG_<faction>_grp`, "for the Corsairs").
Trent's bar replies are `$BGCS_Trent_<code>P0N_<variant>` (voice trent_voice).
