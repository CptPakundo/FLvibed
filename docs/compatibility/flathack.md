# flathack (FlatHack): FLAtlas tools, FLRocket, FLAtlas Server and the rest, against FLvibed
Status: current
Checked against: FLvibed 8a9e0218 (23 Nov 2026; working tree clean at check; first study 7a5295b9)
Watch: core/text.cpp, core/flexe.h, docs/design/multiplayer.md, server/flhook, docs/compatibility/README.md, modules/hud/src/hud2_data.cpp
Evidence: `research\third_party\flathack\` (git-ignored, 2.7 GB with the extracted copies): the releases in
`<repo>\<version>\` (archives 506 MB, each extracted beside it into `<archive>.x\`; every published `.sha256` matched,
FLRocket's hook packages against its signed catalog), shallow clones in `<repo>\repo\` and `Freelancer-Decomp\`. All read
statically (PE strings and imports, a PyInstaller table reader, marshal constants and `dis` of one module; nothing run).
The patched exe copies and the readers: the support design's 2.2 (scratch, not kept).
Sources: GitHub API (repository list, trees, READMEs, releases, CHANGELOGs, catalogs, one language file, forks, commit
lookups), git.rem-freelancer.moe API, the repositories' wikis and The Starport, fetched 23 Nov 2026; URLs below. Every
repository is read only. The first study cloned nothing; the support design below cloned every repository with content.

## What it means for FLvibed (first screen)

- **No tool of flathack's hooks the same Freelancer.exe code as FLvibed, as far as the published material shows.**
  Only one of them injects into the game: **FLRocket's client hook** (`FLClientHook.Native.dll`, a dacom
  `[Libraries]` plugin, like FLvibed). It IAT-patches the Windows resource APIs (`FindResourceExA`, `LoadResource`,
  `LockResource`, `SizeofResource`) to swap string tables and infocards for a translation. Both can load together
  (different mechanisms, no shared hook site found). **The one real clash:** FLvibed reads game text itself
  (`core\text.cpp:50` `LoadStringW`, `:64` `FindResourceW` on its own `LOAD_LIBRARY_AS_DATAFILE` handles), which
  that hook does not cover, so under FLRocket the game would show German names while FLvibed's HUD 2, pad menus and
  subtitle speaker names (26 sources use `text::Ids` / `InfoCard`) would show the mod's original text. Inferred from
  the DLL's strings and imports; **not verified in game.** FLRocket targets Crossfire and Freelancer Reforged only,
  not HD Edition or vanilla, so this matters only if FLvibed is run on those mods.
- **FLAtlas V2** (the editor) can byte-patch Freelancer.exe at "known offsets" (chat history lines, contact-list km
  switch, cruise speed display limit, trade-lane speed, nanobot HUD limit, NavMap label limit, base list tooltip) and
  swap translated resource DLLs at launch. **The nine offsets are now read** (support design 2.2): none touches a
  byte any of FLvibed's 410 signatures stands on, and a copy of HDE 0.7.1's and of the decrypted vanilla 1.1 exe with
  all nine changed still resolves 410 / 410 (`sigtool check --scan`). A trade-lane speed edit is already covered:
  the autopilot learns each lane's speed (`docs\compatibility\README.md:84`).
- **FLAtlas Server** is a replacement FLServer built from the Freelancer Decomp sources, **not FLHook**:
  `flvibed_server.dll` (`server\flhook\`) cannot load there. Its **login message (MOTD)**, server messages and
  repeating announcements are server chat lines, so a tag-only line `[flvibed autopilot=...]` there should give the
  same autopilot permission as HDE's FLHook greeting (`docs\design\multiplayer.md` "Server permission for the autopilot"): the cheapest way to support it,
  no code. The sender id and whether the line arrives whole are **not verified.** Its anti-cheat defaults (3000 m/s,
  60 shots/s, 500 requests/s) look clear of FLvibed's autopilot (inferred, not measured).
- Everything else (launcher, savegame editor, relocalizer, browser game, Godot port, raw decomp, site data) works on
  files outside the running game and does not clash with FLvibed. Nothing here relates to Stratosphere as far as
  these repositories show (no mention found).
- **Licences:** only the launcher, FL-Lingo, Freelancer-2D and the site are MIT, FLAtlas Server and the decomp fork
  Unlicense; all are GPL-3.0-compatible, but the launcher's, FL-Lingo's and the server's source is **not published**
  (the repositories hold READMEs and release binaries). FLAtlas V2, FLAtlas legacy, the savegame editor, FLRocket,
  freelancer-game-decomp and Open Skies carry no licence (all rights reserved): interoperate with their formats only,
  take no code.

Ideas for the backlog (not added to `IDEAS.md` in this round, see the hand-back): read game text through the game's
own string path (or honour FLRocket's `overlay.json`) so FLvibed's text follows any run-time translation; put the
autopilot tag in an FLAtlas Server MOTD in the first multiplayer test once games are allowed.

## 1. The repositories
*34 public, 23 Nov 2026; `gh api users/flathack/repos`.*

| Repository | Stars | Last push | Licence | Language | Release | Source in the repo? | Relevant |
|---|---|---|---|---|---|---|---|
| [FLAtlas-V2](https://github.com/flathack/FLAtlas-V2) | 3 | 31 Oct 2026 | none | (C++/Qt 6.8.3 per README) | v0.9.0 Beta, 31 Oct 2026, win-x64 53.7 MB, linux-x64 | no: README + `resources/languages/de.json` | yes |
| [FLAtlas](https://github.com/flathack/FLAtlas) | 3 | 27 May 2026 | none | Python | v0.7.5, 15 May 2026 (legacy) | no: README only | archive |
| [FL-Atlas-Launcher](https://github.com/flathack/FL-Atlas-Launcher) | 1 | 23 Aug 2026 | MIT | (Rust/Tauri per `latest.json`) | v1.0.2, 23 Aug 2026, win-x64 6.0 MB | no | yes |
| [FLAtlas---Save-Game-Editor](https://github.com/flathack/FLAtlas---Save-Game-Editor) | 0 | 29 Sep 2026 | none | - | v0.9.6, 29 Sep 2026, win-x64 64.7 MB | no ("Development happens privately") | yes |
| [FLAtlas-FL-Server](https://github.com/flathack/FLAtlas-FL-Server) | 0 | 21 Nov 2026 | Unlicense | (C++, from the decomp) | v0.2.0, 21 Nov 2026, win-x86 4.0 MB, linux (Wine) | no: README, CHANGELOG, CREDITS, RELEASING | yes |
| [FLRocket](https://github.com/flathack/FLRocket) | 0 | 5 Nov 2026 | none | (Rust/Tauri launcher; C++ hook) | v0.6.7, 1 Nov 2026, portable 4.4 MB, setup 9.5 MB | no: README, CHANGELOG, catalogs | yes |
| [FL-Lingo](https://github.com/flathack/FL-Lingo) | 1 | 27 May 2026 | MIT | (Python/PySide6 per wiki) | v0.3.0, 18 May 2026, win-x64 64 MB | no ("Source code archives are public placeholder archives") | yes |
| [Freelancer-Decomp](https://github.com/flathack/Freelancer-Decomp) | 0 | 4 Nov 2026 | Unlicense | C++ | - | fork of FreelancerDecomp/Freelancer-Decomp: 2 ahead (a README edit `0477519`, a merge `0d5fc5e`), 5 behind | base of the server |
| [freelancer-game-decomp](https://github.com/flathack/freelancer-game-decomp) | 0 | 14 Oct 2026 | none | Python | - | yes: raw Ghidra pipeline, 403 files | reference only |
| [Freelancer-Open-Skies](https://github.com/flathack/Freelancer-Open-Skies) | 1 | 4 Nov 2026 | none | - | - | no: one readme ("coming soon") | no (nothing to read) |
| [Freelancer-2D](https://github.com/flathack/Freelancer-2D) | 0 | 29 Aug 2026 | MIT | JavaScript | live page | yes | no (separate browser game) |
| [flathack.github.io](https://github.com/flathack/flathack.github.io) | 0 | 18 Nov 2026 | MIT | Python | site | yes | minor (per-mod data JSON) |

Unrelated (one line): AuthFlow, BrowserGames, bw-vault, Citrix-VDA-Upgrade-Automation, cursor-accent, the profile
repository `flathack`, NeoTS2 (a Sims 2 engine fork), nordsettings, Olook, OmaBridge, omarchy-agents-plus,
Omarchy-Clock, omarchy-OmaJD-Remote, omarchy-otp, Omarchy-PlexTales, omarchy-tunarchy, PKH-VKH-Rechner,
SimDynastie, syncforge, tkg-geldwerter-vorteil, yasb-tunarchy: desktop, Linux bar, Citrix, Sims 2 and German
finance tools.

## 2. Per tool

### 2.1 FLRocket (translation launcher) and its client hook - the only in-game component
- **What:** a launcher that starts Crossfire or Freelancer Reforged with a community translation (Crossfire de / fr,
  Reforged de / ru / cs), from a signed catalog (`translator-catalog.json` + `.sig`;
  [README.en.md](https://github.com/flathack/FLRocket/blob/main/README.en.md),
  [translator-catalog.json](https://github.com/flathack/FLRocket/blob/main/translator-catalog.json)). Mods are
  detected by files (Crossfire: `CFWidescreenfix.exe`, `CFUIChanger.exe`, `CFNoHud.exe`; Reforged: `InfoCards.dll` /
  `equipresources.dll`). No HD Edition or vanilla entry.
- **How it changes the install** ([CHANGELOG.md](https://github.com/flathack/FLRocket/blob/main/CHANGELOG.md)):
  registers its hook in `EXE\dacom.ini` (for Crossfire in `EXE\daSP.ini`, never `daMP.ini`; 0.5.0), backs up and
  restores files a "file patch" replaces (`direct-root` installs: audio, fonts), starts `EXE\Freelancer.exe -sp:su`
  for Crossfire (0.4.0), asks for administrator rights so the game inherits them (0.5.0); "Reset" removes the hook
  entries and restores the backups (0.3.0). How it edits `dacom.ini` beside other lines (FLvibed's own line) is not
  documented; 0.5.0 says it no longer rewrites a correct `dacom.ini`.
- **The hook DLL** (read statically from `FLRocket-crossfire-de-hook-v0.3.0.zip`: `FLClientHook.Native.dll` 858,967
  bytes, i386, MinGW-built (`libgcc_s_dw2-1.dll` named, `msvcrt.dll` imported); `overlay.json` 7,170,184 bytes):
  - Loader: dacom plugin, exports `CreateInstance` / `DestroyInstance` (the dacom library form FLvibed also uses).
  - Hooks: IAT entries of `FindResourceExA`, `LoadResource`, `LockResource`, `SizeofResource` (log strings
    "installed IAT hooks for FindResourceExA/LoadResource/LockResource/SizeofResource", "no matching IAT entries
    found for resource APIs"); a resource-probe thread. Which modules' import tables it patches is not visible in
    the strings; of HDE 0.7.1's EXE modules **only Freelancer.exe imports `FindResourceExA`** (with the other three;
    support design 2.1), so that IAT is its target (inferred). It does not hook `LoadStringW`, `FindResourceW` or any
    Freelancer.exe address.
  - Data: enabled by the environment variables `FLCLIENTHOOK_RESOURCE_OVERLAY=1` and `FLCLIENTHOOK_OVERLAY_PATH`;
    `overlay.json` = `{"version": 1, "rtString": [{"module": "equipresources.dll", "block": 63, "id": 1002, "text":
    "Javelin-Rakete"}, ...]}` plus RT_HTML entries (log string "loaded %u RT_STRING entries and %u RT_HTML entries").
- **Against FLvibed:** no shared hook site; both load as dacom libraries and can run together (not tested). The text
  gap above: FLvibed's `text::Ids` uses `LoadStringW` (`core\text.cpp:50`) and `text::InfoCard` `FindResourceW`
  (`:64`) on data-file handles of its own, neither through the hooked APIs, so FLvibed's labels stay in the mod's
  language while the game's are translated. FLvibed's subtitles are English data of their own and unaffected.
  Administrator launch: FLvibed's windows are children of the game window and inherit its level (no issue expected,
  not tested). Crossfire also has an anticheat and a launcher that rebuilds `EXE2` (`docs\compatibility\crossfire.md`),
  which FLRocket works around.
- **Support options:** (a) general: read strings through the game's own string lookup so any run-time translation
  (FLRocket, FLUF's / DSAce's `GetIDSString` hooks, `docs\compatibility\discovery.md:198`) reaches FLvibed; (b) narrow:
  read `overlay.json` when `FLCLIENTHOOK_RESOURCE_OVERLAY=1` (a documented, simple format). (a) fits the guiding
  principles better.
- **Licence:** none published: interoperate only.

### 2.2 FLAtlas V2 (modding suite) and FLAtlas legacy
- **What** ([README](https://github.com/flathack/FLAtlas-V2/blob/master/README.md)): a Qt desktop editor: mod
  manager, universe / system editors with 2D / 3D views, INI file editor, trade routes, IDS / infocard editor, NPC,
  faction and news editors, model viewer, equipment visualizer, audio manager, WAV converter, BINI converter,
  translator, plugin catalog (links only), field creator. Works on an existing install; Windows 10+ x64 or Arch.
- **What it writes** (from the UI strings in
  [resources/languages/de.json](https://github.com/flathack/FLAtlas-V2/blob/master/resources/languages/de.json), not
  from code): game INIs (with backups, e.g. "Backup von mbases.ini"), resource DLLs (`BeginUpdateResource` /
  `UpdateResource`; "Fixed infocard resources"), UTF audio ("Target UTF backups were created"), **Freelancer.exe at
  "Known Freelancer.exe Offsets"** (entries: Chat History Lines, Contact List km Switch, Cruise Speed Display Limit,
  Tradelane Speed "Hard-coded float32 value from the tradelane logic", Max Nanobots HUD Limit, NavMap Label Upper
  Limit, Base List Tooltip; with a backup), "EXE Versions" (saving the exe's version number, which a server matches),
  and launches the game "with %1 DLLs" or "with original DLLs" (translated resource DLLs). It imports FLRocket release
  ZIPs ("translated resource DLLs or overlay.json"). Mod manager activation method: not documented (wiki pages failed
  to load).
- **Against FLvibed:** no injection, no clash while the game runs. Exe offset patches: FLvibed's signature-verified
  addresses (`core\flexe.h`) fail closed when bytes differ, so the worst case is a FLvibed feature that turns itself
  off and logs it; there is no overlap (support design 2.2). Translated DLLs swapped on disk are read by FLvibed too (it loads the DLLs
  named in `freelancer.ini [Resources]`, `core\text.cpp:24`). The HUD bench could in principle read its system data,
  but FLvibed already reads the game's own INIs (`tools\research\flmeta.js`, core's reader): no need.
- **Licence:** none: interoperate only. The legacy Python FLAtlas is a release archive (README), same.

### 2.3 FLAtlas Server (dedicated server with a web console)
- **What** ([README](https://github.com/flathack/FLAtlas-FL-Server/blob/main/README.md),
  [CREDITS.md](https://github.com/flathack/FLAtlas-FL-Server/blob/main/CREDITS.md),
  [CHANGELOG.md](https://github.com/flathack/FLAtlas-FL-Server/blob/main/CHANGELOG.md)): a FLServer rebuilt from
  Freelancer Decomp (1.1, commit `0d5fc5e`) with new code (`src\FLService\`, `src\FLProbe\`, anti-cheat) and a web
  administration (`http://127.0.0.1:8080/`); several servers per PC, Windows service or Linux / Wine; over 60 chat
  commands "following FLHook", no FLHook code; game mechanics (bounties, duels, autobuy, storage, races, NPC spawns).
  It copies `resources.dll`, `dacomsrv.ini`, `mpnewcharacter.fl`, `newplayer.fl`, `freelancer.ini` from the game and
  reads `DATA\` and the resource DLLs; the test loads `remoteserver.dll`, `common.dll`, `dalib.dll`, `dacom.dll`.
  A per-server "game version" must match the clients' `Freelancer.exe`
  ([Multiple Servers and Mods](https://github.com/flathack/FLAtlas-FL-Server/wiki/Multiple-Servers-and-Mods),
  [Troubleshooting](https://github.com/flathack/FLAtlas-FL-Server/wiki/Troubleshooting)). HD Edition is not
  mentioned anywhere.
- **Against FLvibed:** runs outside the client, so no client clash. No FLHook, so `flvibed_server.dll` cannot run on
  it and a two-way hello would need its own protocol. The chat-tag route needs nothing new: the MOTD / server
  messages (512 characters max) / announcements ([Messages](https://github.com/flathack/FLAtlas-FL-Server/wiki/Messages))
  are server lines; FLvibed takes a tag-only server line (`docs\design\multiplayer.md` "Server permission for the autopilot", sender 0 or 0x10000 and up).
  Anti-cheat ([Anti-Cheat](https://github.com/flathack/FLAtlas-FL-Server/wiki/Anti-Cheat)): speed above 3000 m/s,
  invalid positions, more than 60 shots/s, 500 requests/s, "developer packets"; report-only recommended at first.
  Whether an HDE 0.7.1 client connects (version number, HDE's own server changes) is **not known**.
- **Licence:** Unlicense (GPL-compatible), but the source is not in the repository (only the decomp it builds on is).

### 2.4 FL Atlas Launcher
- **What** ([README](https://github.com/flathack/FL-Atlas-Launcher/blob/main/README.md),
  [HELP-EN](https://github.com/flathack/FL-Atlas-Launcher/wiki/HELP-EN)): several installs, multiplayer identity (MPID
  registry value) save / switch / remove, writes the chosen resolution into `PerfOptions.ini` before launch, "common
  Freelancer fixes and quality-of-life tweaks" (not documented; the v1.0.2 binary's strings name them: support design
  2.4), universe and trade-route views; Rust / Tauri (`latest.json`), signed update manifest.
- **Against FLvibed:** no injection. The resolution write is harmless (FLvibed works at any resolution, borderless
  being the main mode). The "fixes" do touch `dacom.ini` (HudShift, FLRocket's hook): support design 2.4.
- **Licence:** MIT, source not published.

### 2.5 FLAtlas Savegame Editor
- **What** ([README](https://github.com/flathack/FLAtlas---Save-Game-Editor/blob/main/README.md)): edits single-player
  `.fl` saves (credits, rank, system / base, faction, loadout, cargo, reputation, visited objects, locked gates),
  labels from vanilla, "Freelancer HD Edition" and modded installs; keeps encrypted `FLS1` saves encrypted; backups;
  refuses to write while Freelancer runs.
- **Against FLvibed:** offline; no clash. Possible use: hand-making scene saves for tests (`docs\game\missions\SAVES.md`),
  but FLvibed's harness already makes and reads its own; only a convenience for the maintainer.
- **Licence:** none: use the program, take no code.

### 2.6 FL-Lingo (relocaliser)
- **What** ([README](https://github.com/flathack/FL-Lingo/blob/master/README.md),
  [Help EN](https://github.com/flathack/FL-Lingo/wiki/Help-%E2%80%90-EN)): compares a modded install with a clean
  reference, reuses safe translations, exports mod-only text (JSON), writes translations back into the resource DLLs
  named in `freelancer.ini` (RT_STRING / RT_HTML, via LLVM resource tools, with backups), copies voice files.
- **Against FLvibed:** offline, writes DLLs on disk, which FLvibed then reads like the game: consistent text, no
  clash. Not relevant to the subtitles (FLvibed's subtitle text is its own English data).
- **Licence:** MIT, source not published.

### 2.7 Decomp repositories, Open Skies, Freelancer-2D, the site
- **Freelancer-Decomp fork:** nothing of its own beyond a README edit; FLvibed already follows the upstream
  (`research\repos\Freelancer-Decomp` at `70a0981`, 9 Nov 2026, newer than the fork's merge; `docs\game\references.md`).
  Cloned shallow to `research\third_party\flathack\Freelancer-Decomp\` (`0d5fc5e`, the commit FLAtlas Server names).
- **freelancer-game-decomp:** raw Ghidra output plus a verification pipeline, 21 of 8,021,343 code bytes matched
  ([README](https://github.com/flathack/freelancer-game-decomp/blob/main/README.md), 14 Oct 2026); already listed in
  `docs\compatibility\starport.md:135`. No use beyond the upstream decomp.
- **Freelancer: Open Skies:** a Godot 4 / C# engine port announced, no code published
  ([readme](https://github.com/flathack/Freelancer-Open-Skies/blob/main/readme.md)). Watch only.
- **Freelancer-2D:** a separate browser game ([README](https://github.com/flathack/Freelancer-2D/blob/main/README.md)).
- **flathack.github.io:** tool pages plus generated per-mod data (`data/equipment/vanilla.json`, `crossfire.json`,
  `discovery.json`, reputation, trade routes). FLvibed reads the installed game's data, so no use.

## 3. Ranked recommendation
1. **FLAtlas Server: support by the chat tag, no code** (an MOTD line `[flvibed autopilot=...]`), tested once games
   are allowed: connect an HDE 0.7.1 and a vanilla 1.1 client, check the line's sender and that FLvibed hides it.
2. **FLRocket: note the text gap; consider the general fix** (game text through the game's own string path) only
   if FLvibed is meant to run on Crossfire / Reforged; FLvibed's own `dacom.ini` line beside FLRocket's needs one
   install-and-reset check.
3. **FLAtlas V2's exe offsets:** done 23 Nov 2026 (support design 2.2): no FLvibed signature breaks.
4. Ignore: the launcher, savegame editor, FL-Lingo, the decomp repositories, Open Skies, Freelancer-2D, the site.
   (Superseded by the maintainer's order of 23 Nov 2026: the support design's order of work below.)

## 4. Questions for the maintainer (plain words)
- Should FLvibed's own on-screen names follow a translation that a launcher like FLRocket puts in at run time? Today
  they would stay in the mod's original language.
- Is FLAtlas Server a server you want FLvibed's autopilot rule to work with? It needs only a line in its welcome
  message, but one test with a game.
- Do you use FLAtlas V2's "known exe offsets" on your installs? (Answered without you: all nine were checked
  against FLvibed's hooks, none collides; support design 2.2.)

## 5. Not verified
- Anything in game: FLRocket beside FLvibed, FLAtlas Server with FLvibed clients, an HDE client on FLAtlas Server.
- Which modules FLRocket's IAT hooks patch (inferred: Freelancer.exe); how FLRocket and the launcher edit `dacom.ini`
  beside other lines.
- (Resolved 23 Nov 2026: the FLAtlas V2 exe offsets, support design 2.2; the launcher's fixes by name, 2.4.)
- Most wiki pages of these repositories failed to load (GitHub errors); the raw wiki pages that loaded are cited.

## Support design
*The maintainer, 23 Nov 2026.*

The maintainer, 23 Nov 2026: "I want to extend support to everything and anything that's relevant from both flathack's tools
and the REM mod." **"FLvibed supports a tool" means three things here:** (1) FLvibed loads and works beside it, and where
it cannot, it turns the affected feature off and logs it (fails closed); (2) FLvibed follows what the tool changes,
because it reads the value the game itself uses (a patched constant, a translated string, an edited INI); (3) where the
tool offers a surface (a server's chat lines or web API, a documented file format), FLvibed uses it. Everything below
was read statically on 23 Nov 2026; nothing downloaded was run, no game was started (the no-games flag).

### 0. What was downloaded (`research\third_party\flathack\`, git-ignored)
| Repository | Release(s) taken | Archive bytes | Checksum | Why only these |
|---|---|---|---|---|
| FLAtlas-V2 | v0.9.0 win-x64 | 53,722,730 | `.sha256` matched | latest; its offset table equals the legacy one (2.2) |
| FLAtlas (legacy) | v0.7.5 windows-x64 | 281,439,608 | none published for Windows | latest; Python, so its offset table is readable |
| FL-Atlas-Launcher | v1.0.2 win-x64 + `latest.json` | 5,999,973 | matched | latest |
| FLAtlas---Save-Game-Editor | v0.9.6 windows-x64 | 64,691,452 | matched | latest |
| FLAtlas-FL-Server | v0.2.0 win-x86 + linux-x86, v0.1.0 win-x86 | 3,999,131 / 3,993,585 / 3,945,841 | matched | both releases (two days apart) |
| FLRocket | v0.6.7 portable + setup; every hook package (Crossfire de 0.2.1 / 0.3.0, fr 0.2.1; Reforged de 0.1.14 / 0.2.0, ru 0.2.0 / 0.2.1, cs 0.2.3) and the font packages | 4,358,873 / 9,476,096; hooks 577 KB to 1.4 MB | `.sha256` matched; 8 of 12 packages match the signed catalog's pins, the other 4 are superseded versions | the hook DLL inside all 8 hook packages is one binary (858,967 bytes, SHA-256 `cfd1a51c...1af1`) |
| FL-Lingo | v0.3.0 windows-x64 | 63,949,075 | matched | latest |

Total 506,159,730 bytes of archives. Clones (depth 1, `<repo>\repo\`): FLAtlas-V2 `ee596f0`, FLAtlas `e668ac2`, launcher
`a63a65b`, editor `60aa46b`, server `4ca4b4e`, FLRocket `d66fc3b`, FL-Lingo `e88e163`, freelancer-game-decomp `bf555cd`,
Open-Skies `7685684`, Freelancer-2D `4078d64`, flathack.github.io `034e802`; from git.rem-freelancer.moe ALE-Reader-Writer
`e460cf2` and REM-Server-Omarchy-Plugin `3c65626`; and `Freelancer-Decomp\` at `0d5fc5e` (75 MB).
**Skipped:** older FLAtlas legacy builds (21 releases of 255-483 MB; superseded by V2), older editor / launcher /
FL-Lingo builds (nothing in their notes that matters to FLvibed), FLRocket's `crossfire-de-files` (231 MB: audio and
fonts, not text) and the 0.1.x `DE-Patch` archives (232-493 MB, the assembly patches the hook replaced), Linux builds
other than the server's. **Crossfire** (a launcher-installed multi-GB mod; `docs\compatibility\crossfire.md` already holds its
installer manifest and INIs) and **Freelancer Reforged** (no download page found: a web search finds only ModDB's
"Project Reforge", an HD Edition extension, not confirmed to be the same mod) were not downloaded.

### 2.1 FLRocket: FLvibed's text follows the overlay
- **Facts.** Of HDE 0.7.1's EXE modules only `Freelancer.exe` imports `FindResourceExA` (with `LoadResource`,
  `LockResource`, `SizeofResource`); `common.dll`, `dacom.dll`, `dalib.dll` import none of them, and `FLvibed.dll` imports
  `LoadStringW` / `FindResourceW` (static import read of the installed EXE folder). The game's own readers use that path:
  `GetIdsStringW` **0x434720** (cdecl(unused, ids, wchar_t* dest, int count): RT_STRING block (ids >> 4) + 1 through
  `FindResourceExA`, copies min(count - 1, length)), the module of an ids' high word **0x57D980**, the infocard (type
  0x17) reader **0x57D9C0** (cdecl(module, id, &data, &words)) (Freelancer-Decomp
  `src\freelancer\Client\ids_strings.cpp:25-126` at `70a0981`). So FLRocket's overlay reaches every string the game
  reads, and none that FLvibed reads.
- **Design (recommended, general):** `text::Ids` and `text::InfoCard` (`core\text.cpp:44-80`) call the game's readers
  when their signatures resolve and keep today's own reads as the fallback (fails closed). Then HUD 2, the pad menus and
  the subtitle speaker names show what the game shows: FLRocket's overlay, FL-Lingo's rewritten DLLs, a FLUF / DSAce
  string hook on these functions. Signatures from `sigtool gen` (HDE 0.7.1 and decrypted vanilla 1.1 both resolve; the
  bytes are identical): 0x434720 `53 55 56 8D 44 24 14 57 50 E8 ?? ?? ?? ?? 8B 5C 24 20 8B 6C 24 24 83 C4`, 0x57D9C0
  `8B 4C 24 08 8B 44 24 10 53 8B 5C 24 08 55 8B 6C 24 14 ?? ?? ?? ?? 51 6A`, 0x57D980 (window 7 bytes before)
  `5E 83 C4 08 C3 ?? ?? 56 8B 74 24 08 0F B7 4E 02 85 C9 7C 28 8B 15`. Cost: one small lane (three `core\flexe.h`
  symbols, `text.cpp`, a unit test of the fallback). Risk: low (plain resource reads; callers off the game thread to be
  checked). Visible change: only on a translated install. The narrow alternative (read `overlay.json` when
  `FLCLIENTHOOK_RESOURCE_OVERLAY=1`) is not needed once this exists.
- **FLvibed on Crossfire / Reforged, what breaks:** Crossfire's single player loads its plugins from `EXE\daSP.ini`, not
  `dacom.ini` (FLRocket CHANGELOG 0.5.0; FLRocket.exe strings "...hook in daSP.ini"), and the game runs from a
  launcher-built, hash-checked `EXE2\` with a module-enumerating anticheat (`docs\compatibility\crossfire.md:30-44`). FLvibed's
  installer writes only `dacom.ini`, so on Crossfire FLvibed would not load in single player (inferred). Work: the
  installer finds the plugin list the game really reads (`daSP.ini` where present); needs a Crossfire install to verify
  (the maintainer's word: a multi-GB download). Reforged: nothing known beyond FLRocket's detection files.
- **Must wait for games:** FLvibed's text under the overlay; FLvibed's line through FLRocket's start and Reset (running
  FLRocket or its hook = running a downloaded program: the maintainer's word).

### 2.2 FLAtlas V2 (and legacy): the exe patches against FLvibed's signatures
**The table** (legacy `fl_editor\mod_settings_runtime.py`, `KNOWN_EXE_OFFSETS`, lines 22-103, read from the PyInstaller
archive's marshalled code; V2's `FLAtlas.exe` holds the same nine offsets as a dword table at file 0xB1E578). They are
file offsets; in all three exes file offset = VA - 0x400000. The tradelane entry is found by the anchor `HpLeftLane\0`
minus 4 first, the fixed offset otherwise (legacy `resolve_exe_offset`).

| Key | VA | Section, type | FLAtlas default | HDE 0.7.1 and upstream | decrypted vanilla 1.1 | Read by (Ghidra xrefs) | FLvibed |
|---|---|---|---|---|---|---|---|
| chat_history_max_lines | 0x4691D1 | .text, int8 | 32 | 127 | 32 | ChatInit 0x4690C0 (`push 0x7F`, the capacity); The Starport: "0x691D1 ... default 0x20, signed byte, max 127" | reads the capacity (`core\game\screens\mpchat_model.h:42`, `docs\game\README.md:2969`): follows |
| contact_list_unit_switch | 0x4D2C02 | .text, int32 | 2000 | 2000 | 2000 | ContactListDraw 0x4D24B0 (`cmp ecx, 2000`) | HUD 2 switches m to km at 1000 m on its own (`modules\hud\src\hud2_data.cpp:48-55`): does not follow (optional fix below) |
| cruise_speed_display_limit | 0x5D7E80 | .rdata, float | 300 | 300 | 300 | 0x4D592B (FUN_004D56D0, the cruise / lane text) and 0x4F417F (BaseWatcher): a shared constant, the edit changes both | no read |
| tradelane_speed | 0x5DB7D8 | .rdata, float | 2500 | 2500 | 2500 | 0x513C43, 0x5483A8, 0x51656D | the lane law FLvibed reads is Common.dll's (`core\game\route.cpp:23-28`, `docs\game\README.md:900`) and the autopilot measures each ride: follows the real speed |
| scanner_range_solars | 0x612434 | .data, float | 2500 | 2500 | 2500 | ContactListBuild 0x4D05D7 / 0x4D05E9, 0x51CED2, 0x4EC676, 0x4EDF27 | FLvibed calls ContactListBuild (`modules\hud\src\hudvis.cpp:819`): follows |
| max_nanobots_hud_part2 | 0x4DE310 | .text, int32 | 999 | 999 | 999 | FUN_004DE2F0 (`cmp ecx, 999` clamp) | HUD 2 counts its own: unaffected |
| navmap_label_upper_limit | 0x5D3EF0 | .rdata, float | -0.198 | -0.198 | -0.198 | FUN_0049A1E0 | no read |
| bracket_size_multiplier | 0x5D8EE8 | .rdata, float | 10 | 10 | 10 | FUN_004EADA0, FUN_004ECFD0 | no read (the classic brackets follow; HUD 2 draws its own) |
| base_list_tooltip | 0x48F158 | .text, int32 | 967 | 967 | 967 | FUN_0048EBA0 (`push 967`) | no read |

- **Signature check (done, game-free):** `sigtool check --scan --spans` on a scratch copy of HDE 0.7.1's exe lists every
  byte FLvibed's 410 symbols stand on (410 signature spans, 156 data spans): **no patched byte falls in any span** (the
  nearest: ChatFlush 0x46A150, ContactListDraw's 24 bytes at 0x4D24B0). Copies of HDE 0.7.1's exe and of the decrypted
  vanilla 1.1 exe (`Install\instances\vanilla11`, MD5 920ED9BD...) with **all nine changed** (the int8 to 127, the others
  doubled) resolve **410 right, 0 wrong, 0 unresolved**, output identical to the unpatched copies. FLAtlas's defaults are
  vanilla 1.1's values (HDE already raised the chat lines to 127). The "EXE Versions" edit changes `.rsrc` only.
- **Following the edits (optional, small):** HUD 2's m / km switch could read the game's threshold (the `cmp ecx, imm32`
  at 0x4D2C00 as a data signature) instead of its own 1000 m; visible only on an edited exe, but it moves HUD 2's
  switch from 1000 to 2000 m on every install, so the maintainer's word first.
- **As an editor beside FLvibed:** FLAtlas edits INIs, resource DLLs and the exe on disk; FLvibed and the bench read the
  installed game's data at run time (`tools\research\flmeta.js`, `core\text.cpp:24`), so they follow with no work.
  `EXE\FLvibed.ini` is a plain INI its INI editor can open; a FLvibed page inside FLAtlas would be flathack's work
  (contact: the maintainer's word). No licence: interoperate only.
- **Must wait for games:** one patched value seen in game with FLvibed loaded (e.g. the scanner range: the contact list
  and FLvibed's threat list agree).

### 2.3 FLAtlas Server: the chat tag; no plugin surface
- **Facts** (v0.2.0 win-x86, 31 files): `bin\` holds Decomp-built `Common.dll`, `Content.dll`, `Server.dll`, `DALib.dll`,
  `dacom.dll`, `RemoteClient.dll` and more beside `FLAtlasServer.exe` (3,512,832 bytes) and `bin\probe\FreeLancer.exe`
  (861,696 bytes, the FLProbe test client). `FLAtlasServer.exe` imports `LoadLibraryExA` / `GetProcAddress` (for the game
  DLLs) and holds no "plugin" string at all: **no plugin surface** (static). Its lines are rich text (`BinaryRDLWriter`);
  the login message is `PlayerDB::GetMOTD`, shown at login and by `/motd`; direct messages "appear in the game's chat as
  a server message (at most 512 characters)" ([Messages](https://github.com/flathack/FLAtlas-FL-Server/wiki/Messages));
  a REST API on 127.0.0.1:8080 (`/api/motd`, `/api/announcements`, `/api/console`, `/api/status`; strings). Servers are
  listed only to clients whose `Freelancer.exe` version matches the server's "Game version"
  ([Multiple Servers and Mods](https://github.com/flathack/FLAtlas-FL-Server/wiki/Multiple-Servers-and-Mods)).
- **Design:** (1) **the tag line, no code:** `[flvibed autopilot=...]` alone as the MOTD (or an announcement) gives the
  server's rule (`docs\design\multiplayer.md` "Server permission for the autopilot"); open: the sender id (0 or 0x10000 and up counts) and whether a
  multi-line MOTD arrives as separate lines. (2) **A server-side FLvibed:** FLHook cannot load into a Decomp-built
  `Server.dll` (it patches the retail one) and there is no plugin loader, so `flvibed_server.dll` has no home; the ways
  are a plugin point or a native FLvibed hello in FLAtlas Server itself (flathack's code, Unlicense, source not
  published: contact needs the maintainer's word), or a sidecar on the web API (console commands only). (3) **Anti-cheat**
  ([Anti-Cheat](https://github.com/flathack/FLAtlas-FL-Server/wiki/Anti-Cheat)): above 3000 m/s (lanes 2500), more than
  60 shots/s, 500 requests/s, chat flood 20 per 10 s, "developer packets"; no module scan. FLvibed's autopilot flies
  through the game's own requests, so none should trip (not measured).
- **A Decomp-built client is out of reach:** `sigtool check --scan` on `probe\FreeLancer.exe`: **0 / 410 resolved**.
  FLvibed would turn every hooked feature off there (fails closed, as designed); supporting a Decomp-built client
  needs a separate binding layer, not signatures (REM too: 2.7).
- **Must wait for games:** an HDE 0.7.1 and a vanilla 1.1 client on FLAtlas Server: listed at all (version match), the
  MOTD tag taken and hidden, no anti-cheat report.

### 2.4 FL Atlas Launcher: its "common fixes", by name
- **Facts** (v1.0.2 `FL Atlas Launcher.exe` strings): MPID = `Software\Microsoft\Microsoft Games\Freelancer\1.0`
  `MPAccountName` (profiles saved / switched); the `PerfOptions.ini` resolution; per-install settings `hudshift_active`,
  `aspect_ratio`, `cruise_charge_time`, `cruise_disrupt_time`, `jump_timing_value`, `opensp_active` / `opensp_options`;
  a HudShift install owning four files (`EXE/dacom.ini`, `DATA/cameras.ini`, `EXE/HudShift.dll`,
  `DATA/INTERFACE/HudShift.ini`) with snapshots and backups; and FLRocket's hook start (the `FLCLIENTHOOK_*` variables,
  `daSP.ini` / `dacom.ini` `[Libraries]` line checks).
- **Against FLvibed's display module and the rest:** HudShift: FLvibed already reads the positions HudShift moves
  (`core\flexe.h:315-332` wildcards, `core\game\commwin.h:9`, the game's own hit test `core\game\aim.cpp:208`). Aspect
  (`cameras.ini`): the interface fit hooks the game's `cameras.ini` read and keeps the values it sets
  (`modules\display\src\interfacefit.cpp:163-174, 228-233`): follows. Cruise charge / disrupt times: read live from
  `EngineEquipConsts` (`core\game\hudinfo.cpp:58, 115`, `core\game\flight.cpp:457`): follows. Jump timing and OpenSP
  (an open single-player start): not examined against the autopilot's mission logic. MPID, resolution: no relation.
- **Must wait:** the launcher's `dacom.ini` rewrite beside FLvibed's line (a GUI program and a downloaded one: not now,
  and the maintainer's word).

### 2.5 Savegame editor
- .NET / Avalonia (`FLAtlas.SGE.*.dll`), offline, refuses to write while Freelancer runs (README). FLvibed writes nothing
  into `.fl` saves; it keys its records by the save's file name and watches the folder's write times
  (`core\game\session.cpp:166-180, 315-324`), so an edited save counts as changed. **Nothing to build.** Possible use:
  hand-made test saves for the maintainer (a convenience).

### 2.6 FL-Lingo and FLvibed's subtitles in other languages
- A PyInstaller (Python) build; it rewrites the resource DLLs on disk, which FLvibed reads like the game: names follow
  (more so with 2.1). FLvibed's subtitle text is its own transcript data (`modules\subtitles\data\subtitles.tsv`,
  authored in `subtitles\review\`), which no game DLL holds, so FL-Lingo cannot translate it; subtitles in another
  language would be FLvibed's own per-language data (a separate decision). Speaker names already come from game text.

### 2.7 Open Skies, the decomp projects and the REM relation (for `docs\compatibility\rem.md`)
- **Freelancer: Open Skies:** one commit (`7685684`, a readme): a Godot 4 / C# engine "in development, coming soon".
  FLvibed (a 32-bit hook DLL) cannot run in it; support would mean a port. Watch.
- **freelancer-game-decomp:** raw Ghidra output, 21 of 8,021,343 code bytes matched (README): no use.
- **Freelancer-Decomp fork:** FLAtlas Server's base; FLvibed follows the upstream already.
- **For the REM study (that page not edited here):** REM-Client's `BUILD_INFO.txt` "upstream a977073" **is a
  Freelancer-Decomp network commit**: `a9770735f6e8...` "Train and Lancer effect", Jeider, 8 Nov 2026, on the master of
  [Jeider/Freelancer-Decomp](https://github.com/Jeider/Freelancer-Decomp) ("Nomad Legacy Engine, base on
  Freelancer-Decomp", Unlicense; master `97d7ae0` of 21 Nov 2026 is 4 commits past it). GitHub serves it through the
  upstream's network (`gh api repos/FreelancerDecomp/Freelancer-Decomp/commits/a977073` answers; against `70a0981` it is
  "diverged": 23 commits of Jeider's since 18 Oct 2026 on the base `2444568`, among them HUD plugins, FL Plus Plus,
  FLSharp, adoxa plugins, shaders, physics, radar, avoidance). This corrects `rem_freelancer.md:77-79` ("returned no
  commit"). That fork's README says "Everything builds as 32-bit (`Win32`)", so REM's 64-bit build is further work on
  top (not verified). A Decomp-built client resolves 0 / 410 of FLvibed's signatures (2.3), whatever its bitness.
- **REM-Server-Omarchy-Plugin:** a Quickshell bar widget; REM's server has a web API on 127.0.0.1:8080 (`/api/status`
  with `connected`, `uptimeSeconds`; `/api/restart` with `delay`, `restart=0`, `message`; `controller.py:74, 117`).
  FLAtlas Server serves `/api/status` on the same port with a restart action, but its strings hold no `uptimeSeconds`:
  a shared admin layer is possible, not shown. No licence.

### 2.8 ALE-Reader-Writer, Freelancer-2D, the site
- **ALE-Reader-Writer:** one Python file (`ale.py`, 1,038 lines, standard library) that reads and writes Alchemy `.ale`
  files byte-exact (README: 2,776 files of four mods); no licence. FLvibed draws no Alchemy effects: no use today.
- **Freelancer-2D** (a browser game) and **flathack.github.io** (per-mod data JSON): FLvibed reads the installed game's
  data; no use.

### 3. Order of work
1. **Done now:** the exe-patch check (2.2), the hook's import target (2.1), the Decomp-client scan (2.3).
2. **Text through the game's readers** (2.1): one lane, game-free to build and unit-test; one in-game check later.
3. **The FLAtlas Server tag test** (2.3): once games are allowed; no code.
4. **HUD 2's m / km switch from the game's threshold** (2.2): small, on the maintainer's word (a visible change).
5. **Crossfire's `daSP.ini`** (2.1): needs a Crossfire install (the maintainer's word: the download).
6. **The FLRocket / launcher `dacom.ini` round trip** (2.1, 2.4): runs their programs (the maintainer's word).
7. **A server-side FLvibed on FLAtlas Server** and a FLvibed page in FLAtlas V2: need contact with flathack (the maintainer's word).
8. **Watch:** Open Skies, Decomp-built clients (Jeider's fork, REM): a binding layer would be its own project.

### 4. The maintainer's questions (plain words)
- May FLvibed's own on-screen names follow any translation the game shows (FLRocket, FL-Lingo)? The change is small and
  visible only on a translated game.
- Should HUD 2 switch from metres to kilometres where the game's own contact list does (2,000 m, or what FLAtlas set)
  instead of at 1,000 m?
- May the work download Crossfire (several GB) to make FLvibed load there, and run FLRocket and the launcher once on a
  test copy to see that FLvibed's line survives them?
- Should anyone contact flathack (a plugin point in FLAtlas Server, a FLvibed page in FLAtlas)?

### 5. Not verified (this part)
- Anything in game (the flag): every "must wait" above.
- That FLRocket's hook patches Freelancer.exe's import table (inferred from the imports); that `GetIdsStringW` is safe
  to call from every place `text::Ids` is called today.
- FLAtlas V2's code that applies the table (C++; only the table's values were matched) and whether V2 also uses the
  `HpLeftLane` anchor.
- The MOTD's sender id and line splitting; whether HDE 0.7.1's exe version passes FLAtlas Server's version match.
- Freelancer Reforged's identity and download; the jump timing and OpenSP fixes against the autopilot.
- REM's server sharing FLAtlas Server's admin layer; REM's 64-bit build's relation beyond the commit id.
