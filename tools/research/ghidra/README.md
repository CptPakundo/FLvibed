# Ghidra for FLvibed (headless, with an MCP bridge)

Decompilation, cross-references and searches on demand over the game's own code, instead of grepping the static
listings in `research\game\disasm\`. Set up 29 Oct 2026 (the maintainer approved the downloads that day). Everything Ghidra is
local and git-ignored in `research\ghidra\`; the scripts that drive it are here.

| What | Where (`research\ghidra\`) |
|---|---|
| Ghidra 12.1.4 (NSA release zip, SHA-256 checked against the release notes) | `ghidra_12.1.4\ghidra_12.1.4_PUBLIC\` (zip in `dl_ghidra_12.1.4\`) |
| JDK 21 (Temurin 21.0.12.1+1 zip, SHA-256 checked against Adoptium's API) | `jdk21\` (zip in `dl_jdk21\`) |
| GhidraMCP 7.0.0 (bethington/ghidra-mcp: the extension jar, built for exactly 12.1.4, holds the headless server) + its Python bridge wheel | `dl_ghidramcp_7.0.0\` (jar unpacked in `x\`), bridge in `bridge_venv\` (uv, Python 3.12) |
| Read-only copies of the test install's binaries (HDE 0.7.1): `Freelancer.exe` + 17 game DLLs, and since 22 Nov 2026 rp8.dll, Shading.dll and the plugins FLSharp.dll, HudStatus.dll, HudWeaponGroups.dll (`docs\game\rendering.md`) | `bin_hde071\` (never an install itself) |
| The Ghidra project: all 23 analysed; Freelancer.exe seeded with `core\flexe.h` | `project\FLvibed.gpr` |
| Server log, import / seed logs, the bearer token (`.token`) | `logs\`, `.token` |
| The map's tables, the fetched outside sources, the text export | the folders map, ext and export |

## Scripts (here)
| File | What |
|---|---|
| `ghidra.ps1` | `-Import` (copy the binaries, import + analyse what is missing, seed, vtable pass), `-Seed` (re-seed after new flexe.h symbols), `-Vtables`, `-Serve`, `-Stop`, `-Status`, `-Check` (the seed is today's flexe.h: drift_check's `ghidra` line), `-Map` (the map, below), `-Export` (the text dump). One owner of the project at a time: the import / seed / vtable / map / export runs stop the server first. Run from a lane, it uses the main checkout's `research\ghidra\`. |
| `flexe_tsv.js` | `core\flexe.h` -> `research\ghidra\flexe.tsv` (the seed's input; fails when it parses fewer entries than there are `X(` lines) |
| `FLvibedSeed.java` | resolves every flexe.h symbol the way `core\hook.cpp` does (the v1.1 address with its signature verified, else a unique scan), labels it, names the function, writes the flexe.h comment as a plate comment. 29 Oct 2026: 211 / 211 at the v1.1 address in HDE 0.7.1's exe. |
| `re_notes.js` + `FLvibedNotes.java` | `docs\game\README.md` into the listing: every Freelancer.exe address it mentions (634 on 29 Oct 2026) gets the doc's lines as a comment - at a function's entry in the plate comment, so a decompile shows the verified facts; the tables' function names are applied where Ghidra had none. Part of `-Seed` (re-run after doc edits; `-Check` notices a changed doc). |
| `FLvibedVtables.java` | creates the functions only a vtable points at (analysis misses them: Common.dll's LaneAction update was one). 29 Oct: ~6,200 over the 18 programs (Freelancer.exe +1,200, Common.dll +464, Alchemy.dll +2,034). A vtable here is also any code-referenced run of two or more code pointers in data, so a few of these may be jump / callback tables rather than classes - harmless for reading, but a function that decompiles to nonsense may be one. |
| `mcp_launch.js` | the MCP server an assistant's MCP client starts (`.mcp.json` from the private assistant settings): starts the headless server when it does not answer (loopback 127.0.0.1:8089, the token, file access limited to `research\ghidra\`), then runs the bridge on stdio with program selectors required |
| `gq.js` | the same server from a shell: `node tools\research\ghidra\gq.js <program> dec|asm|callers|xto|xfrom|find|str|ins|mem|mkfn|name|note ...` (header) - for the `game-facts` agent (shell only) and sessions started before the MCP registration; `gq.js cov [export] [before]`: the map's coverage per program from the text export, no server |
| `map_decomp.js`, `map_layouts.js`, `map_ext.js`, `FLvibedMap.java`, `map\` | the map (below): name and layout tables from Freelancer-Decomp (committed in `map\`), HaydnTrigg / Liberty (local only), applied by `ghidra.ps1 -Map` |
| `map_check.js` | a name table against the text export: per module and source, rows at a function entry / inside one / on none, agreement with names the project has; `--list` the disagreements, `--sample N` names beside flexe.h / docs\game ones; `--gaps` the gap functions against the function list's sizes |
| `map_sdk.ps1`, `map_sdk_ast.js`, `map_sdk.js` | the SDKs (FLSDK, FLHookSDK, FLUF's game headers) read by the compilers: `cl /d1reportAllClassLayout` (offsets, sizes, vftable slots) and clang for i686-pc-windows-msvc (member types; its JSON AST streamed for every method's decorated name), under the checkout's build lock; its tables (sdk_layouts, sdk_vtables, sdk_methods, sdk_vs_decomp, sdk_left_out, in the local map folder) are never committed (no licence / AGPL) |
| `FLvibedExport.java` | `ghidra.ps1 -Export`: every program as text (`research\ghidra\export\current\<program>\`: functions, refs, strings, labels, types, summary) for grep without the server or the lock |

## The map (names, layouts, functions from outside sources)
`ghidra.ps1 -Map` rebuilds the tables and applies them to every program in one headless run (the lock for its minutes; logs
`research\ghidra\logs\map\<program>.map.tsv`: anchors, conflicts, skips). Re-run after `-Import`; `-Seed` / FLvibedNotes may
follow at any time (a docs\game name replaces a map name; flexe.h always wins).
| Source | Gives | Standing |
|---|---|---|
| Freelancer-Decomp (`research\repos`, public domain) | `map\decomp.tsv`: the function each source file defines or declares under the address its own comment cites (first address of the comment right above it or of the body's first comment; two names for one address = skipped; FLServer, RP9, rpclocal ... left out: no binary here, and FLServer.exe shares the exe's base); `map\layouts.tsv`: members with a stated retail offset (`// +0x9e0`), fail-closed per struct | AI-made reading of retail 1.1; names are leads, tag `MAP_DECOMP` |
| HaydnTrigg/Freelancer splits (IDA, pinned commit, no licence: not committed) | every function's address and size; IDA's non-default names | gap functions `MAP_GAP_HAYDN`; names `MAP_HAYDN` |
| HaydnTrigg/Liberty AlternateNames Code0 (GPL-3.0: not committed) | mangled name -> address | `MAP_LIBERTY` |
| Freelancer-Decomp data labels | `map\decomp_data.tsv`: a namespace-scope variable or static member under the `DAT_` / `PTR_` address its comment cites (not one inside a function: shared constants), with its declared type | labels + plate `map: decomp`; the type only over undefined bytes |
| FLSDK / FLHookSDK / FLUF (no licence / AGPL: not committed) | layouts, vftables (each slot's decorated name), prototypes | a vftable whose slot count equals the SDK's and whose exported slot names agree ("data"; pure slots and folded stubs, one body under several names, left out) names and types its default-named or map-named slots (`MAP_SDK`); the SDK's methods in another order (CShip slots 40-49) keep the binary's order, the SDK's in the `_vtbl` comments; a layout's standing: code (new(size), `this` its result, before the constructor) / data (vftable) / guess; a binary that disagrees stops it (logged with the site); a guess never displaces a Decomp layout |
Rules: a source is applied to a binary only when its addresses land on that binary's function entries (>= 50 %, <= 15 %
inside a function; the preferred bases overlap, so the source file names the binary); a name only replaces Ghidra's
default one (exports, flexe.h, docs\game win; disagreements logged); mangled names go through the demangler (prototypes);
a Decomp method whose code reads ECX first becomes `__thiscall` in its class, so `this` takes the class's layout. Every
name carries its source in a tag and a `map: <source> <where>` plate line. Rollback: the project copy taken before the
first run (project_before_m0_20261205 beside the project, local only), and before the SDK / data-label steps
(project_before_m0b_20261205; its export `export\before_m0b`).

## Use
- **MCP** (sessions started after 29 Oct 2026 ~12:30): the `ghidra` server's tools (`get_functions` with
  `fields=decompiled_code`, `get_xrefs_to`, `find_functions`, `search_strings`, ...; 75 listed at first (67 of the default groups + 8 bridge tools), the rest by
  `search_tools` / `load_tool_group`). Always pass `program=` (Freelancer.exe, Common.dll, ...): the bridge refuses
  calls without it.
- **Shell**: `node tools\research\ghidra\gq.js common dec rva:0x619D0` (an RVA is added to the program's base), `gq.js exe dec
  0x5B2890`, `gq.js common find tradelane`, `gq.js exe xto 0x67DCF0`.
- Code with no function yet: `gq.js <program> mkfn <addr> [name]` (writes the research project only).
- Names learned: `gq.js <program> name <fn> <new>` / `note <addr> <text>` - the project keeps them; the facts go
  into `docs\game\README.md` with standing "from decompiled code, not verified in game" until a probe confirms them.

## Standing of what it says
Decompiled code is a reading of the binary, not of the game at run time: it ranks below "verified in game" and game
data, above inference (a private session agent). Ghidra's types and names for unnamed code are guesses;
vtable calls (`(**(code **)(*p + 0x150))()`) need the class to read them - the exports (`CShip::...`) and flexe.h's
names are the anchors.

## Rebuild from nothing
`tools\research\ghidra\ghidra.ps1 -Import` (needs the three downloads unpacked as above; ~6 min for the first 18 on this machine:
Freelancer.exe 64 s of analysis; the five added 22 Nov 2026 took 170 s). Ghidra and the extension must match exactly
(the extension's `extension.properties` says `version=12.1.4`); a new GhidraMCP release may need a new Ghidra.

## Ghidra + an MCP bridge: the game's binaries decompiled on demand
Status: current
Checked against: FLvibed 3c9c1390 (6 Nov 2026, short form: 33 watched-path commits: the module split P0-P11e (moves, comments, map rows); flexe.h 228, FREELANCER_RE grew, so the seed is behind both (`ghidra.ps1 -Seed` not run: outside this round); tools/research/ghidra README paths only; the benchmark claims stand)
Watch: core/flexe.h, core/fldll.h, docs/game/README.md, tools/research/ghidra
Evidence: research\ghidra\ (the install, the project, logs; git-ignored); the benchmark's transcript is the session's (29 Oct 2026)
Sources: https://github.com/bethington/ghidra-mcp (v7.0.0 release, README), https://github.com/NationalSecurityAgency/ghidra (12.1.4 release), Adoptium API (Temurin 21); LaurieWired/GhidraMCP was the fallback, not needed

### What it means for FLvibed (rules, each with the observation behind it)
- **Use it for "what does this do / who calls it / who writes this field"**: the query shell and the MCP server answer in
  seconds what the static listing needed manual reading for. One benchmark backs this (three open questions, all answered;
  below), plus later single uses (the frame timer, the proximity fuse, missiles in flight): a strong pattern, not a
  measured rate.
- **A decompiled answer is recorded as such**: in `docs\game\README.md` with "from decompiled code, not verified in game"
  and the probe that would verify it, until one does (the frame timer was read here, then confirmed in game).
- **Re-seed after flexe.h or the game-facts index gains a Freelancer.exe address** (`ghidra.ps1 -Seed`; drift_check's
  `ghidra` line calls it due): the seed copies their names and the doc's lines into the project, and a decompile is only as
  well named as the last seed.
- **A data symbol inside a function that gets a detour is generated after the detour's code symbol** (sigtool
  HOOK-OVERLAP), so the two signatures never overlap.
- **A stale lock does not block the project**: Windows gives no command line for the detached server, so `ghidra.ps1` finds
  it by its loopback port and moves aside a lock no process holds (the seed was once blocked by the session's own server).

### Set-up (tools\research\ghidra\README.md has the operating detail)
- Ghidra 12.1.4 + Temurin JDK 21.0.12.1 + GhidraMCP 7.0.0 (the extension declares `version=12.1.4`: an exact match is
  required). The release jar already contains `com.xebyte.headless.GhidraMCPHeadlessServer` (the README says to build
  it with Maven's headless profile; not needed). The bridge (Python, `bridge-mcp-ghidra`) installs from the release
  wheel with uv into a local venv. Loopback only, bearer token, file access limited to `research\ghidra\`, program
  selectors required (the bridge refuses a call without `program=`, so concurrent sessions cannot act on the wrong
  binary).
- Import + analysis: Freelancer.exe 64 s of analysis (79 s with the import), all 18 ~6 min, 8 cores.
- **Analysis misses vtable-only code**: the first benchmark function (Common.dll's LaneAction update, RVA 0x619D0) had
  no function. `FLvibedVtables.java` creates the functions behind every vftable symbol and every code-referenced run
  of code pointers in data: ~6,200 over the 18 (Freelancer.exe +1,200, Common.dll +464, Alchemy.dll +2,034).
- MCP handshake through an assistant's MCP client (stdio, `node tools\research\ghidra\mcp_launch.js`): 3.8 s from a running
  server, 75 tools listed at the handshake (67 of the `listing,function,program` groups + 8 bridge tools; lazy loading), the flexe.h names and comments come through.

### A benchmark of the query shell (29 Oct 2026; one assistant session with gq.js; ~10 min, 86 tool calls)
Three questions earlier sessions had left open (docs\game\README.md now holds the answers, each "from decompiled code,
not verified in game", with the probe that would verify it):
1. **The lane ride and a running cruise charge**: a negative result no listing grep gives - no LaneAction code (start,
   update, end) touches the CEEngine; the charge clock (`CEEngine::Update`) ignores the control exclusion; only
   `CEEngine::Activate(false)` calls EngageCruise in Common.dll. Left open: three end-of-ride calls into the exe.
2. **The current base room**: the location controller 0x668708's field map (+0x34 base, +0x38 room id, +0x3C, +0x40
   RoomData with the nickname at +0xC), its setter / clearer. Spot-checked by hand (the setter writes +0x38..+0x40;
   RoomInfo's signature reads +0x38).
3. **Accept / back**: the command ids (CANCEL 0x0F, ENTER 0x11, NO 0x12, YES 0x13), the per-screen handler
   registration (0x5760D0, ~50 constructors), the untaken-CANCEL fallback, the pause menu's and offer dialog's
   handlers. Conclusion: no single game-side accept / back; `confirm_button` stays a pad-side remap.
Verdict: worth it. The agent said itself which answers needed Ghidra (all three); it marked the unresolved parts
instead of guessing. Cost: the agent's ~150 k tokens; the static-listing route had not answered any of the three.
