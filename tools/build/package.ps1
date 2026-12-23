# Builds the player package: build\package\FLvibed-<version>.zip (the release FLvibed.dll, the shipped data, the install
# notes, CHANGELOG.md and the licences), laid out as the game folder expects (EXE\...), and
# prints its SHA-256. The version comes from core\version.h. Run in the PowerShell tool: tools\build\package.ps1 [-NoBuild] [-CheckSize]
# Before it packs anything (audit 12 Nov 2026, report 12_): the host-free unit tests (buildlock test, also with -NoBuild)
# (a failure stops the package) and the release DLL's size against its row in docs\data\ratchets.tsv (release_dll_bytes, value
# x (1 + max_growth)), SHOWN only since 27 Nov 2026 (the owner: "Too many checks"). -CheckSize prints the size check alone (no
# build, no package) and exits 0 / 1.
# The changelog (audit 164_ bundle 13 idea 2, 17 Nov 2026): CHANGELOG.md must have a section "## <version> (...)" for
# core\version.h's version, and not one still marked unreleased (the draft that tools\test\changes.py --since feeds is finished
# once, at the release). Either missing refuses the package before anything is built. -CheckChangelog runs this check
# alone, with its cases, and exits 0 / 1.
param([switch]$NoBuild, [switch]$CheckSize, [switch]$CheckChangelog)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent

# '' when the changelog text has a finished section for $ver, else why not
function Test-Changelog([string]$text, [string]$ver) {
    $heads = @([regex]::Matches($text, '(?m)^##[ \t]+(\S+)([^\r\n]*)') | Where-Object { $_.Groups[1].Value -eq $ver })
    if (-not $heads.Count) { return "CHANGELOG.md has no section for $ver (a heading `"## $ver (<date>)`"): write the release's notes first (tools\test\changes.py --since <last release commit> lists what is owed)" }
    if ($heads[0].Groups[2].Value -match '(?i)unreleased|draft') { return "CHANGELOG.md's section for $ver is still marked unreleased ($($heads[0].Value.Trim())): finish it (the date in its heading) before packaging" }
    ''
}
if ($CheckChangelog) {
    $bad = 0
    foreach ($c in @(@("## 1.2.3 (1 Jan 2027)`nx", '1.2.3', $true), @("## 1.2.4 (unreleased)`nx`n## 1.2.3 (1 Jan)`n", '1.2.4', $false),
                    @("## 1.2.3 (1 Jan)`n", '1.2.4', $false), @("## 1.2.30 (1 Jan)`n", '1.2.3', $false), @("### 1.2.3`n", '1.2.3', $false))) {
        $ok = (-not (Test-Changelog $c[0] $c[1])) -eq $c[2]
        if (-not $ok) { "FAIL case: version $($c[1]) in '$($c[0] -replace "`n", ' / ')' expected $(if ($c[2]) { 'pass' } else { 'refusal' })"; $bad++ }
    }
    $v = ([regex]::Match((Get-Content (Join-Path $root 'core\version.h') -Raw), '#define FLV_VERSION "([^"]+)"')).Groups[1].Value
    $why = Test-Changelog ([IO.File]::ReadAllText((Join-Path $root 'CHANGELOG.md'))) $v
    if ($why) { "changelog REFUSED: $why"; $bad++ } else { "changelog OK: CHANGELOG.md has a finished section for $v" }
    exit $(if ($bad) { 1 } else { 0 })
}

function Test-DllSize([string]$dll) {
    $row = @(Import-Csv (Join-Path $root 'docs\data\ratchets.tsv') -Delimiter "`t") | Where-Object { $_.name -eq 'release_dll_bytes' } | Select-Object -First 1
    if (-not $row) { throw 'docs\data\ratchets.tsv has no release_dll_bytes row: the size check cannot run' }
    $size = (Get-Item $dll).Length
    $limit = [math]::Floor([double]$row.value * (1 + [double]$row.max_growth))
    $msg = '{0}: {1:N0} bytes; recorded {2:N0} (docs\data\ratchets.tsv, {3}), limit {4:N0} (+{5:P0}); {6:+0.0;-0.0} % over the record' -f
        $dll, $size, [double]$row.value, $row.date, $limit, [double]$row.max_growth, (100.0 * ($size - [double]$row.value) / [double]$row.value)
    [pscustomobject]@{ Ok = ($size -le $limit); Text = $msg }
}
if ($CheckSize) {
    $s = Test-DllSize (Join-Path $root 'build\release\FLvibed.dll')
    $(if ($s.Ok) { 'size OK: ' } else { 'size OVER THE LIMIT: ' }) + $s.Text
    exit $(if ($s.Ok) { 0 } else { 1 })
}

$version = ([regex]::Match((Get-Content (Join-Path $root 'core\version.h') -Raw), '#define FLV_VERSION "([^"]+)"')).Groups[1].Value
if (-not $version) { throw 'FLV_VERSION not found in core\version.h' }
$changelogWhy = Test-Changelog ([IO.File]::ReadAllText((Join-Path $root 'CHANGELOG.md'))) $version
if ($changelogWhy) { throw "no package: $changelogWhy" }
# Compatibility rows behind this version (audit 164_ bundle 15 idea 4): advisory, never refuses. Each row of docs\compatibility.tsv
# names the FLvibed version its install last started on; the release step runs the three targets (base, upstream, vanilla) first.
& (Join-Path $PSScriptRoot 'compat_version.ps1') -Check | Out-Null
if ($LASTEXITCODE) { throw 'tools\build\compat_version.ps1 -Check failed: the version comparison is wrong, no package' }
. (Join-Path $PSScriptRoot 'compat_version.ps1')
$compatTsv = Join-Path $root 'docs\compatibility.tsv'
if (Test-Path -LiteralPath $compatTsv) {
    $compatListed = Get-ChangelogVersions ([IO.File]::ReadAllText((Join-Path $root 'CHANGELOG.md')))
    $compatBehind = @(Get-Content -LiteralPath $compatTsv | Where-Object { $_ -and $_ -notmatch '^#' } | ConvertFrom-Csv -Delimiter "`t" |
        Where-Object { $_.flvibed -and $_.flvibed -ne '-' -and ((Get-VersionsBehind $_.flvibed $version $compatListed) -gt 0) })
    if ($compatBehind.Count) {
        "compatibility rows behind $version (advisory; docs\compatibility.tsv, regenerate with tools\build\compat_table.ps1):"
        foreach ($b in $compatBehind) {
            "  $($b.install) [$($b.target)$(if ($b.target -eq 'mod') { ', not a target' })]: $(Format-VersionsBehind $b.flvibed $version $compatListed)"
        }
    } else { "compatibility rows: none behind $version" }
}
# the public repository has no export-ignored file: its docs must not point at one
$exportCheck = & (Join-Path $root 'research\tools\ocr\.venv\Scripts\python.exe') -I (Join-Path $PSScriptRoot 'docrefs.py') --export
if ($LASTEXITCODE) { $exportCheck | Write-Host; throw 'public docs point at export-ignored files (tools\build\docrefs.py --export)' }
# nothing of the design bench's private material in the export: its private folders, recordings, atlases, the marker
$privateCheck = & (Join-Path $root 'research\tools\ocr\.venv\Scripts\python.exe') -I (Join-Path $PSScriptRoot 'private_check.py') --head-only
if ($LASTEXITCODE) { $privateCheck | Write-Host; throw 'the export would publish private bench files (tools\build\private_check.py)' }
# the public front page reads as finished text: no empty bullet, no doubled phrase, New in = this version (a0243a87)
$readmeCheck = & (Join-Path $root 'research\tools\ocr\.venv\Scripts\python.exe') -I (Join-Path $PSScriptRoot 'readme_check.py')
if ($LASTEXITCODE) { $readmeCheck | Write-Host; throw 'README.md is not finished text (tools\build\readme_check.py)' }
if (-not $NoBuild) {
    & (Join-Path $PSScriptRoot 'buildlock.ps1') release
    if ($LASTEXITCODE) { throw "release build failed ($LASTEXITCODE)" }
}
$dll = Join-Path $root 'build\release\FLvibed.dll'
$dllVersion = (Get-Item $dll).VersionInfo.ProductVersion
if ($dllVersion -ne $version) { throw "build\release\FLvibed.dll is version '$dllVersion', core\version.h says '$version': rebuild" }
$sz = Test-DllSize $dll
# (shown, never a stop since 27 Nov 2026: the owner, "Too many checks"; the row rose six times with no fix and no goal behind it)
"size$(if (-not $sz.Ok) { ' (over the reference, shown, not a check)' }): $($sz.Text)"
# the unit tests (build\test\fltest.exe, built and run by build.cmd test; its exit code is the tests'; the data tests
# are skipped, not failed, when no test install is found); always run, features first or not (FLVIBED_RUN_UNIT: build.cmd :unitrun)
$savedRun = $env:FLVIBED_RUN_UNIT; $env:FLVIBED_RUN_UNIT = '1'
try { & (Join-Path $PSScriptRoot 'buildlock.ps1') test } finally { $env:FLVIBED_RUN_UNIT = $savedRun }
if ($LASTEXITCODE) { throw "the unit tests failed (buildlock test exit $LASTEXITCODE): no package" }

$name = "FLvibed-$version"
$out = Join-Path $root 'build\package'
$stage = Join-Path $out $name
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Force (Join-Path $stage 'EXE\FLSubtitles'), (Join-Path $stage 'EXE\FLvibed'), (Join-Path $stage 'LICENSES') | Out-Null

Copy-Item $dll (Join-Path $stage 'EXE')
foreach ($f in 'subtitles.tsv', 'movies.tsv', 'mixes.tsv', 'movie_frames.tsv', 'speaker_colors.tsv', 'word_times.tsv') {
    Copy-Item (Join-Path $root "modules\subtitles\data\$f") (Join-Path $stage 'EXE\FLSubtitles')
}
Copy-Item (Join-Path $root 'modules\autopilot\data\autopilot.3db') (Join-Path $stage 'EXE\FLvibed')
# HUD 2's houses and the arch dress each names (deploy.ps1's copy; setup.rc embeds the same files: one missing there stops the package)
$rc = Get-Content -Raw (Join-Path $root 'tools\setup\setup.rc')
New-Item -ItemType Directory -Force (Join-Path $stage 'EXE\FLvibed\houses\dresses') | Out-Null
foreach ($h in Get-ChildItem (Join-Path $root 'tools\bench\houses') -Filter '*.json' -File) {
    $d = (Get-Content -Raw -LiteralPath $h.FullName | ConvertFrom-Json).dress
    foreach ($f in @("tools/bench/houses/$($h.Name)") + @(if ($d) { "tools/bench/dresses/$d" })) {
        if (-not $rc.Contains("`"$f`"")) { throw "setup.rc does not embed $f (add it and its kPayload row in setup.cpp): no package" }
    }
    Copy-Item -LiteralPath $h.FullName (Join-Path $stage 'EXE\FLvibed\houses') -ErrorAction Stop
    if ($d) { Copy-Item -LiteralPath (Join-Path $root "tools\bench\dresses\$d") (Join-Path $stage 'EXE\FLvibed\houses\dresses') -ErrorAction Stop }
}
# the house typefaces with their licences and list, and the type scheme (HUD 2 loads them: modules\hud\src\h2_housetype.h)
New-Item -ItemType Directory -Force (Join-Path $stage 'EXE\FLvibed\typefaces') | Out-Null
foreach ($t in @(Get-ChildItem -LiteralPath (Join-Path $root 'modules\hud\data\typefaces') -File) + @(Get-Item -LiteralPath (Join-Path $root 'tools\bench\type_scheme.tsv'))) { Copy-Item -LiteralPath $t.FullName -Destination (Join-Path $stage "EXE\FLvibed\typefaces\$($t.Name)") }
# the flight HUD's looks (modules\hud\src\h2_game.cpp Looks)
New-Item -ItemType Directory -Force (Join-Path $stage 'EXE\FLvibed\looks') | Out-Null
foreach ($l in Get-ChildItem -LiteralPath (Join-Path $root 'modules\hud\data\looks') -File) { Copy-Item -LiteralPath $l.FullName -Destination (Join-Path $stage 'EXE\FLvibed\looks') -ErrorAction Stop }
# No FLvibed.ini in the zip: merged by hand it would replace the player's, so its [Modules] rows and its settings stamp
# (core\settings_reset.h) would go, and the next start would reset every setting. The DLL writes the file at its first start.
Copy-Item (Join-Path $root 'CHANGELOG.md') $stage
# Linux (Wine / Proton): install, uninstall and the DualSense's Surround 4.0 profile (the maintainer, 7 Nov 2026: feature parity). LF line ends, whatever the checkout has
$sh = [IO.File]::ReadAllText((Join-Path $root 'tools\setup\linux\flvibed-linux.sh')) -replace "`r`n", "`n"
[IO.File]::WriteAllText((Join-Path $stage 'flvibed-linux.sh'), $sh, [Text.UTF8Encoding]::new($false))
Copy-Item (Join-Path $root 'LICENSES\*') (Join-Path $stage 'LICENSES')

$readme = @"
FLvibed $version - controller, subtitles and movies for Freelancer
=====================================================================

Native Xbox controller play with a controller-first interface, dialogue subtitles with speaker names, better movies
and the Advanced Autopilot (work in progress) for Freelancer: HD Edition 0.8 or the original Freelancer 1.1
(decrypted Freelancer.exe). One DLL; no game file is changed.

INSTALL
The easy way: run FLvibed-$version-Setup.exe from the same release page - it finds the game, installs, updates and
uninstalls (Windows Settings > Apps > FLvibed). By hand, with this zip:
1. Copy the EXE folder from this package into your Freelancer folder (the one that holds EXE\Freelancer.exe) and let
   it merge: FLvibed.dll, FLSubtitles\ and FLvibed\ land in EXE\. An update this way keeps your settings
   (0.5.0 resets FLvibed's own once; the old files stay as <name>.before-0.5.0).
2. Open EXE\dacom.ini in a text editor and add this line twice: right under [Libraries], and after the plugins already
   listed there (on the original game after .\flmaterials.dll). Without the first, some options are not offered.
       FLvibed.dll
3. Start the game. Settings: Options > FLVIBED.

LINUX (Wine, Proton)
Unpack this zip and run, in a terminal, from its folder:
    bash flvibed-linux.sh install "<the game folder in your Wine or Proton prefix>"
It does what Setup does on Windows (uninstall: bash flvibed-linux.sh uninstall "<game folder>" [--keep-settings]). With a
DualSense plugged in by USB it also sets the pad's speaker to four channels (Surround 4.0), which the waveform haptics
need, as the Sound panel step does on Windows; again after a replug: bash flvibed-linux.sh haptics

UNINSTALL
Remove every FLvibed.dll line from EXE\FL_DevOnlyLibs.ini and from EXE\dacom.ini (the Setup adds it to both; by hand you
added it to the second, twice), then delete EXE\FLvibed.dll, FLvibed.ini, FLController.ini,
FLSubtitles.ini, any *.before-0.2.0 and *.before-0.5.0 backups of them, FLController.log, FLSubtitles.log, FLvibed_npc_stalls.log, FLvibed_crash.log and the
folders EXE\FLSubtitles\ and EXE\FLvibed\. Saves stay valid.

NEEDS
Windows 10 or 11 (tested; Windows 7 SP1, 8 and 8.1 should work - checked; a tester's Windows 7 needed VxKex for 0.3.0) and your own copy
of the game. Controllers: Xbox pads through XInput; PlayStation and Switch pads are read natively (an option hands
them to Steam Input or a mapper instead); a Steam Deck stays on Steam Input. Keyboard and mouse work too. No other
mod, loader or runtime is needed.

MORE
What is new: CHANGELOG.md. Known limits, the
controls and every setting: the README on the project page and the Feature Tour
(https://cptpakundo.github.io/FLvibed/).

LICENCES AND CREDITS
Freelancer is (c) Microsoft. FLvibed uses game content under the Microsoft Game Content Usage Rules
(https://www.xbox.com/en-US/developers/rules); it is free, non-commercial and not endorsed by or affiliated with
Microsoft. This package contains no game files and no audio.
The subtitle data (EXE\FLSubtitles\*.tsv) is licensed GPL-3.0 (LICENSES\GPL-3.0.txt). It uses the work of FLSubs by
Lorash, Freelancer Subtitles by L@Zar0 and the Russian edition's editor (GPL-3.0), and the wedge009.net mission
transcripts (CC BY-SA 4.0) and the transcript sites they cite. Thanks to everyone who contributed.
FLvibed's code is licensed GPL-3.0 (LICENSES\GPL-3.0.txt), like the subtitle data.
HUD 2's house typefaces (EXE\FLvibed\typefaces\*.ttf) are their designers' unmodified files under the SIL Open Font License
1.1: each family's licence text and copyright notice is beside them (OFL_*.txt), typefaces.tsv names each file's source.
Made with AI ("vibe coded"): written by an AI (Claude, by Anthropic) under the maintainer's direction and tested in game.
No warranty.
"@
[IO.File]::WriteAllText((Join-Path $stage 'README.txt'), ($readme -replace "`r?`n", "`r`n"))

$zip = Join-Path $out "$name.zip"
if (Test-Path $zip) { Remove-Item $zip -Force }
# (not Compress-Archive: it stores no Unix mode bits, so the shipped flvibed-linux.sh was not executable after an unzip
# on Linux or a Steam Deck - the maintainer's public set, 12 Nov 2026. tools\build\zip_package.py writes the same layout with Unix
# modes, *.sh 0755, and checks them back from the written zip)
$zipCheck = & (Join-Path $root 'research\tools\ocr\.venv\Scripts\python.exe') -I (Join-Path $PSScriptRoot 'zip_package.py') $stage $zip
if ($LASTEXITCODE) { $zipCheck | Write-Host; throw 'the zip was not written with an executable flvibed-linux.sh (tools\build\zip_package.py)' }
$zipCheck
$hash = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
"$name.zip  $([math]::Round((Get-Item $zip).Length / 1MB, 2)) MB  sha256 $hash"

# The release's symbols (17 Nov 2026: 0.4.8's .pdb / .map were overwritten by the next release build, so a 0.4.8 crash log
# could not be read until a rebuild was filed): the packaged DLL, its .pdb, .map and build_info.txt into the main
# checkout's research\game\symbols\<version>\ (git-ignored and private: they hold build paths; tools\build\backup.ps1 copies them;
# tools\build\crashsym.ps1 reads them). A re-package of the same version with another DLL moves the older files aside.
$common = "$(git -C $root rev-parse --path-format=absolute --git-common-dir 2>$null)"
$mainRoot = if ($common) { Split-Path ([IO.Path]::GetFullPath($common)) -Parent } else { $root }
$symDir = Join-Path $mainRoot "research\game\symbols\$version"
$dllHash = (Get-FileHash $dll -Algorithm SHA256).Hash.ToLower()
$filed = Join-Path $symDir 'FLvibed.dll'
$filedHash = if (Test-Path $filed) { (Get-FileHash $filed -Algorithm SHA256).Hash.ToLower() } else { '' }
if ($filedHash -and $filedHash -ne $dllHash) {
    # The filed DLL is the released one (its hash in CHANGELOG.md, the release's "Release files" line): it stays where
    # crashsym finds it, and this build (a package run on a dev tip before core\version.h moves on) is filed as
    # <version>-<commit> (165_ advisory D).
    $notes = Join-Path $root 'CHANGELOG.md'
    if ((Test-Path $notes) -and (Get-Content -Raw $notes).ToLower().Contains($filedHash)) {
        $symDir = Join-Path $mainRoot "research\game\symbols\$version-$("$(git -C $root rev-parse --short=8 HEAD)".Trim())"
        "symbols: research\game\symbols\$version holds the released $version DLL; this build is filed apart"
    } else {
        $aside = Join-Path $mainRoot "research\game\symbols\$version-superseded-$(Get-Date -Format 'yyyyMMdd_HHmmss')"
        Move-Item -LiteralPath $symDir -Destination $aside
        "symbols: an older $version build moved aside to research\game\symbols\$(Split-Path $aside -Leaf)"
    }
}
New-Item -ItemType Directory -Force $symDir | Out-Null
foreach ($f in 'FLvibed.dll', 'FLvibed.pdb', 'FLvibed.map', 'build_info.txt') {
    $src = Join-Path $root "build\release\$f"
    if (-not (Test-Path $src)) { throw "build\release\$f is missing: the release's symbols cannot be filed" }
    Copy-Item $src $symDir -Force
}
"symbols: research\game\symbols\$(Split-Path $symDir -Leaf) (FLvibed.dll sha256 $dllHash)"

# the one-click installer / uninstaller (tools\setup), built from the same release DLL and data, beside the zip
& (Join-Path $PSScriptRoot 'buildlock.ps1') setup
if ($LASTEXITCODE) { throw "setup build failed ($LASTEXITCODE)" }
$setupExe = Join-Path $out "$name-Setup.exe"
Copy-Item (Join-Path $root 'build\setup\FLvibed-Setup.exe') $setupExe -Force
if ((Get-Item $setupExe).VersionInfo.ProductVersion -ne $version) { throw "the setup is not version $version" }
# Windows 7: no import the system lacks (an import of a newer function keeps the DLL from loading at all; 0.1.0's report)
& (Join-Path $PSScriptRoot 'win7_check.ps1') -Files $dll, $setupExe
if ($LASTEXITCODE) { throw 'win7_check: an import not verified for Windows 7 (above)' }
$setupHash = (Get-FileHash $setupExe -Algorithm SHA256).Hash.ToLower()
"$name-Setup.exe  $([math]::Round((Get-Item $setupExe).Length / 1MB, 2)) MB  sha256 $setupHash"
Get-ChildItem $stage -Recurse -File | ForEach-Object { $_.FullName.Substring($stage.Length + 1) }
