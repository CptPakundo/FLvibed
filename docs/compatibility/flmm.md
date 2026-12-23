# FL Mod Manager (FLMM) 2.0e: how it works, and what it means for FLvibed

Read offline on 23 Nov 2026. Nothing was run: no FLMM, no installer, no game, nothing pointed at an install. Sources: the
innoextract output of the 2.0e installer (`research\third_party\flmm_2.0e\files\app\`), the exe's strings, a Ghidra
analysis of `FLModManager.exe` in a throw-away project (decompiled functions kept in
`research\third_party\flmm_2.0e\analysis\dump.c`, with the script and string list beside it; addresses below are the exe's
virtual addresses, image base 0x400000), the Frontierspace 1.75.6 package (`research\third_party\frontierspace_1.75.6\`),
and the forum pages listed at the end. **[unverified]** marks what was not read in the code or the data.
Related: `docs\compatibility\stratosphere.md` (the tool that packages Frontierspace; it reads FLMM's backup layout).

## Summary
- **What it is.** A Windows GUI that turns a folder of files plus an optional `script.xml` into changes to the game folder,
  and undoes them. Activating a mod copies the mod's files over the game, moving each file it replaces into
  `<game>\flmmbak\<mod>\` first. Its script then edits ini files in place (search and replace on text), adds resource DLLs to
  `freelancer.ini`, and can patch bytes in the exe and the main DLLs. Deactivating deletes every file the mod wrote and
  moves the backups back. Its state lives in `HKLM\Software\Freelancer Mod Manager` plus the `flmmbak` folder.
- **2.0e is adoxa's (Jason Hood's) rewrite of the 1.x line** by Matthew "IGx89" Lieder and Kevin "Crazy" Köllner. The exe
  says "Freelancer Mod Manager v2.00" and was built on 31 Dec 2012. The installer is a third-party Inno Setup wrapper.
  The help files it ships are the old 1.5 ones from 2009 and say nothing about the 2.0 features.
- **What it means for FLvibed.** FLvibed survives beside it but can silently drop out. Frontierspace ships its own
  `EXE\dacom.ini`, so activating it removes FLvibed's line. FLvibed then just does not load: it fails safe, but the player
  is not told why. Deactivating Frontierspace brings back whatever `dacom.ini` the game had before. FLMM never deletes or
  edits FLvibed's own files, because they are not in its file list.
- **Recommendation.** Do not ship FLvibed as an FLMM package for now. Make the setup and the docs FLMM-aware: detect
  `flmmbak\`, tell the player in plain words, and keep the setup's in-place write. For the HUD bench, treat the game folder
  as it stands as the install. Base plus mod can be rebuilt from `flmmbak` if ever needed.

## 1. Versions, authors, files
| Item | Fact | Source |
|---|---|---|
| 1.x line | 0.3 to 1.31 (stable, the version most mods require), 1.4 beta 1-4, 1.5 beta 1 (mod updater). Authors Matthew "IGx89" Lieder, Kevin "Crazy" Köllner | `files\app\readme.txt` (history); Crossfire's guides require 1.31 (`docs\compatibility\crossfire.md:89, 94`) |
| 2.0 line | adoxa's rewrite (VS2010, MFC). Builds posted on The Starport from 30 Mar 2012 to 31 Dec 2012: v2, "v2d", standalone. The "2.0e" installer was built by a clan (ACME) in Mar 2013. adoxa in 2015: "hasn't looked at it since". He stated "v2 is the only version I'm going to support" (Dec 2012) | Starport posts 52089, 54116, 55250, 54988 |
| The exe | `FLModManager.exe` 1,587,200 bytes, dated 31 Dec 2012 (matches adoxa's 2012-12-31 build). Wide string "Freelancer Mod Manager v2.00" (file offset 0x17f730). Manifest version 2.0.0.0, `asInvoker`, dpiAware. Statically linked MFC; ZipArchive (zip), LZMA (7z); a `.rar.flmod` string; libcurl for the updater | `analysis\strings.txt` (0x182fac manifest, 0x0e0374-0x0e0398 archive kinds, 0x0e50c4 libcurl) |
| The installer | Inno Setup 5.4.2, "Freelancer Mod Manager 2.0e", 20 languages, 9 files + empty `mods\`. No registry entries are visible (innoextract 1.9 does not list them) **[unverified]** | `innoextract --info / -l` |
| `template.dll` | 464 bytes: an empty PE with only a `.rsrc` section. It is the blank that FLMM fills with generated strings and infocards (`flmm*.dll`) | xxd of the file; adoxa 2012-06-01 "new template.dll" (post 54116) |
| `XCrashReport.exe`, `dbghelp.dll` | Crash reporting; `unicows.dll` the Win9x Unicode layer | file names |
| Help files | `Howto.html` (2009-02-26) and `FAQ.html` (2009-03-01) document 1.5. adoxa's 2.0 notes (`tags.txt`, attached on the forum in 2012) are not in this installer | file metadata; post 52089 |
| Source code | Not published. adoxa 2012-03-30: "will be released to the Forge once I finish it". The exe still links to `http://forge.the-starport.net/projects/flmm/` (0x0e17b4); no release of the source was found | post 52089 |

## 2. Where it keeps its state
- **Registry** (`FUN_0040bf70`, the start-up function, `dump.c` lines 2744-3198). Key `HKLM\Software\Freelancer Mod Manager`.
  On 64-bit Windows a 32-bit program's `HKLM\Software` lands in `WOW6432Node` (Windows' rule, from memory). The key holds:
  - Values: `ShowSplash`, `CloseFLMM`, `MakeFilesReadOnly`, `MoveSavedGames`, `EnableSaveRestore`, `EnableModCaching`,
    `EnableLinking`, `AutoCheckforUpdates`, `UseNewListserver`, `FLDir`, `User#2SGfolder`, `User#3SGfolder` and four colours.
  - Subkey `Activated`: one value per active mod holding its chosen options (`%d:%d`, 0x0e4d54), and the multistring
    `Order`, the activation order.
  - If the key cannot be created, FLMM stops: "Possibly you're on a limited NT account that doesn't have permission to
    access HKLM?" (0x0e0ab0). With an `asInvoker` manifest Windows does not redirect the write, so on Vista and later FLMM
    must run as administrator. That follows from Windows' rules (from memory); the modding guides say the same
    (search result for Crossfire's guide, the page itself refused the fetch).
- **The game folder** (`FUN_0040bf70`, `dump.c` lines 3053-3172 and 3236-3270):
  - It is `FLDir` from the key if set. Otherwise it is `AppPath` from `HKLM\Software\Microsoft\Microsoft Games\Freelancer\1.0`,
    then `...\Freelancer Trial\1.0` (the retail installer's key), else the player picks it.
  - It is accepted only when `EXE\ebueula.dll` exists. HD Edition 0.7.1 has that file (`Install\Freelancer HD Edition\EXE\ebueula.dll`).
  - It then tries `CreateHardLinkA("linktest", EXE\freelancer.ini)`. If that fails (another drive, not NTFS), hard linking is
    switched off ("Linking has been disabled.").
  - Whether the HD Edition installer writes `AppPath` is not known **[unverified]** (not in `research\repos\freelancer-hd-edition`).
- **The mods folder**: `<FLMM folder>\mods\<ModName>\`, one folder per mod. Hidden files and folders are ignored
  (adoxa, post 54116). The archive formats `.zip.flmod`, `.7z.flmod` and `.flmod` unpack into it; `installinfo.txt` gives a
  yes / no notice on install.
- **The backups**: `<game>\flmmbak\<mod>\`. It holds the original of every file the mod replaced, under its game path, plus
  `File.lst`, the list of every game file the mod wrote or renamed (`FUN_0042d600`, 0x42d640 / 0x42d6e9 "\File.lst";
  adoxa 2012-03-31 "Backups are created off the main Freelancer folder, as flmmbak\modname", post 52089). This replaces 1.x's
  `<file>.flmmbak` files beside each original. FLMM refuses a mod that itself contains `*.flmmbak` files (0x0e4628). A
  folder FLMM created gets an `autodeletefolder.flmmbak` marker, so the folder is removed on undo (`FUN_00408cc0` at 0x408ed8, `FUN_00410c60` at `dump.c` line 992).
- **Generated resource DLLs**: `EXE\flmm*.dll`, made from `template.dll` (cleared by "Restore backups": `FUN_00410c60`,
  `dump.c` line 957). Forum reading (2010, 1.x): the file is `flmm1.dll`, listed last in `[Resources]`, ids from about 655361
  (post 2659).
- **Saved games**: with "Move saved games", saves made while a non-savesafe mod is active go to
  `My Games\Freelancer\Accts\SinglePlayer\<mod-names>\` (FAQ, `analysis\faq.txt` lines 139-155). In 2.0 `savesafe` defaults
  to true (adoxa, post 54116), so most mods no longer move saves. Mods can also edit `SinglePlayer\Restart.fl`
  (0x0e4fe0; "An existing Restart.fl file is required", 0x0e1020). The game writes that file anew from
  `EXE\newplayer.fl` at every start (seen in worlds on 1.1 and HD Edition 0.8, 20 Dec 2026), so such an edit does not last; a read-only one
  stays, and NEW GAME then does nothing (0.8). FLvibed's part: `core\host\chosen.cpp` MakeStart.
- **Cache**: `DATA\cache\<mod>\`. With caching on, these large files are left in place when the mod is deactivated
  (`Howto` lines 737-746). Only `copyfile` may target it (0x0e3c80).

## 3. How a mod is laid out
A mod folder can hold three kinds of things:
- **Files to copy.** Everything in the folder is mirrored into the game folder under the same path (`DATA\`, `DLLS\`, `EXE\` ...),
  except these: `readme.txt`, `readme.html`, `installinfo.txt`, `*.xml`, and the folders `Extras`, `Options` and `Update`
  (`FUN_0042e9d0`, `dump.c` lines 12280-12480; Extras and Options: adoxa 2012-06-01). A mod with no `script.xml` and no file
  under DATA, DLLS or EXE is refused as "empty" (0x0e4768). `.htm` files are copied only on a script's word (readme 1.4b1).
- **Resource DLLs in the mod's root folder** (`*.dll`, `FUN_0041e600`, `dump.c` lines 8302-8383). Each gets a line
  `DLL = <name> ;added by FLMM. DO NOT EDIT` in `EXE\freelancer.ini [Resources]`. A DLL that replaces an existing one
  (`content.dll`) is just overwritten (Howto lines 152-157).
- **`script.xml`**, plus every other `*.xml` in the folder, appended to it (Howto line 163). Order of work: whole-file copies
  and `freelancer.ini` first, then the scripted edits (readme 1.21). The forum (2009) says the extra xml files run in name
  order, not reliably (post 1216).

### 3.1 The script: every element and attribute found
Taken from the parser's own messages (`analysis\strings.txt` 0x0e3814-0x0e4594, `FUN_0041e600`) and checked against Howto.
The format is "XML-like". Per Howto line 607 the 1.x parser wanted one tag per line; Frontierspace follows that.

| Element | Attributes | Meaning |
|---|---|---|
| `<script>` | | the root (required) |
| `<header>` | `name` (required), `savesafe` (default true in 2.0), `exclusive` (no other mod may be active) | the mod's identity |
| `<scriptversion>` | | the oldest FLMM version needed (required). "script only works with FLMM v%.2f or newer" |
| `<author>`, `<description>` | | required; `<modurl>`, `<modversion>`, `<modupdateurl>` optional (the updater) |
| `<options default="o:i,...">` / `<option id name savesafe>` / `<item id name>` | `checked`, `value`, `source` on items; ids default to the previous one + 1 | the choice dialog. In 2.0: an option with no items is a checkbox (0 / 1); a negative id is a label; values can be substituted with the `OPTION` macro (adoxa 2012-12-18, post 54116; strings "OPTION", "invalid value number") **[macro syntax unverified]** |
| `<stringdata name [data]>`, `<xmldata name>` | | named texts for the macros `GENERATESTRRES(...)` / `GENERATEXMLRES(...)`, written as `ids_name = 0 ;GENERATESTRRES("x")`: FLMM builds `flmm*.dll` and puts the real ids in |
| `<data file method ...>` | `file` (game-relative path), `method`, `options="o:i,..."`, `ignoreErrors`, `newFile`, `numTimes`, `group`, `start`, `after`, `sourcefile`, `scanfile`, `newfilename` | one operation on one file |
| `<section [numInstances]>` | | the section to find: its header line `[Name]` **plus** key lines that identify it. In 2.0 the header line is required |
| `<dest>`, `<source>` | | the text to find and the text to put |

**Methods** (0x0e3b58-0x0e3c40): `copyfile`, `renamefile`, `append` / `fileappend` (in 2.0 `append` means the end of the
file), `replace` / `filereplace`, `transform` / `filetransform`, `insert` / `fileinsert`, `sectionappend`,
`sectionreplace`, `multisectionreplace`, `sectiontransform`, `sectioninsert`, `sectiondelete`, `sectionmodify` (key-wise:
replace the value or add the key), `hexedit`. In 2.0 `renamefile` without `newfilename` moves the file into the backup,
which hides it from the game (adoxa 2012-06-01). The transform / insert / multisection methods are 2.0's: only their
error messages were read **[their exact semantics unverified]**.

**`hexedit`** (the byte patch format; apply code in `FUN_00424f10`, `dump.c` lines 4736-5005, read from the decompile):
- It takes one `<source>`. Each line is `<offset> <value> <value> ...`, split on space, tab, `=`, `,` and `:`.
- The offset is hexadecimal and is a **file offset** (`strtoul(...,16)` then `CFile::Seek`).
- Each value is written in turn:
  - bare hex digit pairs (`8B4C24` = 3 bytes);
  - a decimal number with a type suffix: `b` byte (-128..255), `w` word (-32768..65535; read from the strings, the branch
    was not followed), `i` int32, `f` float, `d` double;
  - `"text"` raw bytes; `L"text"` UTF-16.
- Before patching, the target is checked:
  - `Freelancer.exe` must have the dword 0x5C732CA1 at file offset 0x1000. If not, it "is the trial version" or "protected
    (or compressed)".
  - `common.dll`, `content.dll`, `server.dll`, `dalib.dll` and `remoteclient.dll` must hold `ver1254` at 0x1B1052, 0x140052,
    0xBD052, 0xA052 and 0x48052 ("is not v1.1"). Other files are not checked.
  - Checked here: HD Edition 0.7.1's and Frontierspace's exe and DLLs all pass (bytes read with xxd; 23 Nov 2026).
- The original is backed up like any other modified file, so a deactivation restores it.

### 3.2 Frontierspace 1.75.6 as the example
- **Header** (`Script.xml:1-114`):
  - name "FrontierSpace V1.75.6", `scriptversion` 1.3, author "Mace (original); stratobrick & team (current)".
  - Three options, all savesafe: starting faction (10 items), costume (25), money (9); `default="1:0"`.
- **Body**: 53 `<data>` elements, all `method="sectionreplace"` with an `options` value. They target three spellings of two
  files: `data\missions\M13\m13.ini` (28, the start trigger `bse_initialize_init_li01`) and `Data\Characters\costumes.ini`
  (25) (`Script.xml:117` onwards; counts by a tag scan). Both files are shipped whole by the mod, so the script edits the
  mod's own copies after they land.
- **The files**:

  | Folder | Files | Size |
  |---|---|---|
  | `DATA` | 6,309 | 862 MB |
  | `EXE` | 52 | 15 MB |
  | `DLLS` | 4 | 2 MB |
  | `JFLP` | 8 | 1 MB |

  `JFLP` is copied into the game folder as a folder of its own.
- **`EXE`** holds:
  - its own `Freelancer.exe` (the HDE 0.6 base, `docs\compatibility\README.md:35`), `Common.dll`, `Server.dll`, `DALib.dll`,
    `RemoteClient.dll`;
  - 30-odd plugins;
  - a full `dacom.ini` (`[Libraries]` with FLPatch, jflp, HudShift ... HudStatus) and a full `freelancer.ini` (its own
    `[Resources]` with `frontier.dll`).
- **No `hexedit`**: its exe patches go through FLPatch at run time from `EXE\patches.ini`. "Converted several hexes to
  direct hexes because of FLPatch limitations" (`Updates.txt`, 1.75.5.16) means some bytes are already changed in the
  shipped exe.
- So in practice FLMM is a file-overlay installer with an option dialog for this mod.

## 4. Activation, deactivation, conflicts
- **Activation** (log strings 0x0e0ef8-0x0e1210):
  1. A test pass first ("This was only the test run, so no files were changed", 0x0e0d72). Every search must find its target
     and every file must exist, or nothing is touched.
  2. Then the real pass. For each file it writes, an existing original is moved (not copied) to `flmmbak\<mod>\<path>`
     ("failed to create backup (move '%s' to '%s')", 0x0e4888).
  3. The mod's file is copied (`SHCopyFile`) or, with linking on, hard-linked.
  4. The scripted edits are applied to the files now in place.
  5. Each touched path goes into `File.lst`. With "Make modified files read-only", the edited ini files are set read-only
     while the mod is active (FAQ lines 157-164).
  6. "Ensure new listserver" rewrites `[ListServer] hostname = gun.fllistserver.com` in `freelancer.ini` on every
     activation (`FUN_00418fd0`, 0x0e23a8).
- **Deactivation** (`FUN_0042d600`, `dump.c` lines 2276-2640):
  - It reads `File.lst`. For each line it **deletes the game's file, whatever it now contains**, then moves the backup (if
    any) back.
  - File.lst prefixes: `#`, `*` and `+` select other base folders (`*` = the saves' `SinglePlayer` folder); a tab separates a
    renamed file's two names **[exact meanings of `#` / `+` unverified]**.
  - A missing backup gives "unable to restore ... doesn't exist" in the test pass.
  - There is no comparison of contents. Any change made to a mod-written file after activation (by the player, another tool,
    or FLvibed's setup) is lost on deactivation.
- **Several mods**: they stack in `Activated\Order`.
  - A mod that writes a file another active mod wrote is reported as a conflict before activation: "FLMM has determined
    that this mod conflicts with the following mods", with a "do you still wish" path (`FUN_0040e890`, 0x40f35a).
  - Deactivating a mod first deactivates the later mods that touch the same files ("Because other mods modify the same
    files, the following mods will also be deactivated", `FUN_0040d0b0`, 0x40d60c). Backups thus unwind in order.
  - `exclusive` mods allow no other mod.
- **Restore backups** (Tools menu, `FUN_00410c60` / `FUN_00412940`): the recovery path. It walks every
  `flmmbak\<mod>\File.lst`, deletes, restores, and removes the marked folders, `flmmbak` and `EXE\flmm*.dll`. It refuses
  while a window of class "Freelancer" or the FLServer window exists. "Renamed files may not have been restored" if a
  File.lst is missing.
- **At game start**: FLMM does nothing inside the game. It is not a launcher or a loader, and `template.dll` is a resource
  blank, not a plugin.
  - The menu "Launch Freelancer / FLServer" runs `EXE\Freelancer.exe` / `flserver.exe` (0x0e13c8).
  - Command lines: `/toggle=<mod>`, `/activateandlaunch=` (`/al`), `/als`, `/ald`, `/alsd` (the `d` forms deactivate all mods
    when the game exits), and options as `mod[1:2,2:2]` (FAQ lines 221-250).
  - It refuses to activate while Freelancer runs (0x0e0f2c).
- **Updater** (1.5 onwards, `Update\versions.txt`, 0x0e5090-0x0e53fc): it downloads the changed files of a mod from its
  `modupdateurl`, compared by CRC. It "won't delete deleted files" (FAQ line 219).

## 5. Limits and risks
1. **Manual edits are wiped.** Deactivation deletes the file it wrote whatever it now holds (section 4). With hard links on,
   an edit to the game's copy is also an edit to the mod's own file in `mods\` (adoxa 2012-12-17, post 54116): the mod
   folder itself drifts.
2. **The backups are the only way back.** Deleting `flmmbak`, moving the game folder, or a second FLMM install pointed at
   the same game (different registry state) breaks undo. FAQ: "DO NOT ever delete them manually ... it WILL cause big
   problems". A patched game reinstalled by another tool (an HDE update over an active mod) leaves backups that put old
   files back.
3. **Text search edits are fragile.** `sectionreplace` / `filereplace` need the exact `dest` text, so a base that differs
   (HDE against vanilla, another mod first) fails the test pass. Fail-closed, good. But `ignoreErrors` turns that off per
   element. Run order across several xml files was unreliable in 1.x (post 1216). A second edit on the same section ran
   before the first in v2 (post 54134).
4. **Resource ids.** The generated `flmm*.dll` ids depend on the slot order of `[Resources]`. A later change to that order
   shifts every generated id, so names and infocards go wrong (post 2659). It also adds a non-resource DLL found in a mod's
   root to `[Resources]`.
5. **Rights and platform.** It writes `HKLM` and the game folder, so it needs administrator rights for a game under
   `Program Files`. The 2.0 builds were "can't guarantee" on 64-bit (adoxa, post 51102); the standalone build needs XP SP2
   or later.
6. **Not undone**: files the updater fetched; saves moved into per-mod folders; the cache unless cleared; anything another
   program writes beside (not over) the mod's files. Those stay, which is good for FLvibed's files.
7. **No source**, the last build is 2012, no maintainer (adoxa 2015). A bug is permanent.

## 6. What it means for FLvibed
FLvibed's setup adds one line, `FLvibed.dll`, to `EXE\dacom.ini [Libraries]`. It backs the file up once, to
`EXE\FLvibed\dacom.ini.before-flvibed`, and writes it in place with `CreateFileW(CREATE_ALWAYS)`, which keeps a hard link
(`tools\setup\setup.cpp:6-10, 267-277, 332-360, 534-546`). How the setup and FLMM meet, step by step:

| Situation | What happens (read from both codes, not run) |
|---|---|
| FLvibed installed, then Frontierspace activated | The mod's `EXE\dacom.ini` replaces the game's. The one with FLvibed's line goes to `flmmbak\FrontierSpace...\EXE\dacom.ini`. **FLvibed no longer loads**: fails safe, silent. `FLvibed.dll` and `EXE\FLvibed\` stay. The exe is Frontierspace's (HDE 0.6 base; all `core\flexe.h` symbols hold, `docs\compatibility\README.md:35`) |
| Then FLvibed's setup run again | The line goes into the active (mod's) dacom.ini: FLvibed loads with Frontierspace (as flown on 6 Nov, `docs\compatibility\README.md:34-46`). With FLMM's hard links on, the line also lands in `mods\FrontierSpace...\EXE\dacom.ini`. If "read-only" applies to that file, the setup's write fails with an error: fails closed **[whether read-only covers copied files unverified]** |
| Then Frontierspace deactivated | Its dacom.ini is deleted and the backup comes back: the base game with FLvibed's line. Consistent |
| FLvibed uninstalled while Frontierspace is active | The line comes out of the active dacom.ini and FLvibed's files are deleted. But the base dacom.ini in `flmmbak` still lists `FLvibed.dll`. After a later deactivation the base game lists a DLL that is not there. The game skips it: DACOM logs "unable to find dll" and goes on (retail DACOM.dll 0x065B2EB0 and the decomp, read 23 Nov 2026: `docs\game\README.md` "Plugin loading") |
| FLvibed installed while Frontierspace is active, never before | Deactivation deletes the dacom.ini with the line and restores the base one without it. FLvibed's files stay but nothing loads them: fails safe, silent |
| `EXE\FLvibed.ini`, `FLController.ini`, `FLSubtitles.ini`, logs, `EXE\FLvibed\` | Not in any File.lst, so FLMM never deletes or restores them. "Restore backups" leaves them too |

What the setup does about each of these since 23 Nov 2026 (the saved copies, hard links, read-only, the line put back,
and the parked include route): `docs\compatibility\README.md` "FLvibed with FLMM". The proposals below are superseded by it.

- **Should FLvibed ship as an FLMM package?** Not now.
  - A package could hold `EXE\FLvibed.dll` and its data, plus a `sectionappend` on `exe\dacom.ini` `[Libraries]` with
    `FLvibed.dll`. But Frontierspace replaces `dacom.ini` whole, so the two conflict on that file. FLMM would warn, demand
    FLvibed be activated last, and deactivate it whenever Frontierspace is deactivated.
  - Settings would be at risk: any settings file shipped in the package (`FLvibed.ini`) is deleted on deactivation, and
    with hard links the player's settings writes go into the mod folder.
  - It would also add a second install route to test, for a manager with no maintainer.
  - The setup already does the job in one line and stays agnostic (`third_party_mod_support` direction).
- **Small, general steps for the setup and docs** (proposals, not made):
  - The setup notices `<game>\flmmbak\` and says plainly: "An FL Mod Manager mod is active. If you activate or deactivate a
    mod that replaces `dacom.ini`, run FLvibed's setup again."
  - On uninstall it may offer to take the line out of the `flmmbak\*\EXE\dacom.ini` backups too. That edits FLMM's state,
    so it is the maintainer's call.
  - Record an FLMM entry in `docs\compatibility\README.md` beside the Frontierspace one.
- **The HUD bench** (an install = base plus active mods):
  - An FLMM-managed game folder *is* the composed install while mods are active. The bench can open it as it stands
    (`EXE\freelancer.ini`, `dacom.ini`, `DATA\`), with no FLMM logic.
  - The base can be rebuilt if wanted: take the folder, delete each File.lst path, then put each `flmmbak\<mod>\` file
    back, newest mod first by `Activated\Order`. This is the same "base + overlays" reader `stratosphere.md` section 6 step
    2 proposes, with `flmmbak` as one of its readers.
  - Composing a mod that is *not* active would need FLMM's script engine. For Frontierspace that means only
    `sectionreplace` with the option defaults (section 3.2); in general, the full method list (section 3.1). Not worth it
    unless the maintainer wants inactive mods previewed.
  - The bench should read files only. The HKLM key is not needed: the file list and backups live in the game folder.

## 7. Open questions (for the maintainer, plain words)
1. When you play Frontierspace, do you turn on FLMM's "hard link" option, or "make modified files read-only"? Both change
   what happens when FLvibed's setup touches the game's `dacom.ini` after the mod is on.
2. Should FLvibed's setup warn about an active FL Mod Manager mod, and on uninstall also clean FLvibed's line out of FLMM's
   saved originals (that means editing FLMM's own backup files)?
3. Do you want the HUD bench to preview a mod that is not switched on yet (more work: it means copying FLMM's editing
   rules), or is "open the game folder as it is now" enough?

## 8. Not verified
- (Answered 23 Nov 2026: a `dacom.ini` line for a missing `FLvibed.dll` is skipped; section 6.)
- The exact meaning of File.lst's `#` / `+` prefixes.
- The semantics of the 2.0-only methods (`transform`, `insert`, `multisectionreplace`, `sectiontransform`,
  `sectioninsert`) and of the `group`, `start`, `after` attributes; the `OPTION` macro syntax. adoxa's `tags.txt` would
  answer these, but it was not found online.
- Whether "read-only" also covers whole-file copies.
- Whether the HD Edition installer writes the `AppPath` key.
- Whether the installer writes registry entries.
- Nothing was run: every behaviour above is read from the code, the docs or the forum.

## Sources
- `research\third_party\flmm_2.0e\files\app\readme.txt`, `Howto.html`, `FAQ.html` (text copies `analysis\howto.txt`,
  `faq.txt`, with line numbers as cited); `analysis\strings.txt` (file offsets); `analysis\dump.c` (Ghidra 12.1.4 decompile,
  new project in the session scratchpad, script `analysis\DumpByStrings.java`)
- `research\third_party\frontierspace_1.75.6\Script.xml`, `Updates.txt`, `EXE\dacom.ini`, `EXE\freelancer.ini`, `EXE\patches.ini`
- `tools\setup\setup.cpp`; `docs\compatibility\README.md:34-46`; `docs\compatibility\stratosphere.md` sections 1.6, 6
- [Starport: FLMM -> Open-Source? (posts 15-34)](https://the-starport.com/forums/post/52089)
- [Starport: same thread, 2012-03-31 / 04-01](https://the-starport.com/forums/post/51102)
- [Starport: same thread, posts 21-40](https://the-starport.com/forums/post/54116)
- [Starport: same thread, page 2](https://the-starport.com/forums/post/54134?page=2)
- [Starport: same thread, 2012-12 to 2015-07 (2.0e installer)](https://the-starport.com/forums/post/55250?page=2)
- [Starport: FLMM v1.44 help (adoxa on v2)](https://the-starport.com/forums/post/54988)
- [Starport: How many commands can FLMM process?](https://the-starport.com/forums/post/31246)
- [Starport: One script to run them all](https://the-starport.com/forums/post/1216)
- [Starport: custom DLLs and FLMM-generated ids](https://the-starport.com/forums/post/2659)
- [copeps.fr: Frontierspace guide (no install steps)](https://copeps.fr/actualites/frontierspace-freelancer-mod/)
- Refused or failed: adoxa's site (expired certificate), web.archive.org, Softpedia and ModDB (403).
