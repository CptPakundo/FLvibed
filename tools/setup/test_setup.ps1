# Tests FLvibed Setup (build\setup\FLvibed-Setup.exe) on throwaway game folders: copies of the test installs' real
# dacom.ini files (HD Edition and vanilla, FLvibed's line taken out first; FLvibed is listed in their own include
# EXE\FL_DevOnlyLibs.ini, and by the dacom.ini line in a copy without that include) beside a stand-in Freelancer.exe;
# FL Mod Manager's switch-on / switch-off moves done by hand (link and read-only options, stacked mods). Runs the
# setup's command line (/quiet): install, update, uninstall keeping / removing the settings, the uninstaller removing
# itself, a running game, a wrong folder, a dacom.ini without [Libraries]. Never touches a real install; the per-user
# "installed apps" entries it creates are removed by the uninstalls it runs (and checked). PowerShell tool:
#   tools\setup\test_setup.ps1 [-Work <folder>]   (default: build\setup\test)
param([string]$Work)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$setup = Join-Path $root 'build\setup\FLvibed-Setup.exe'
if (-not (Test-Path $setup)) { throw 'build\setup\FLvibed-Setup.exe missing: build.cmd release, then build.cmd setup' }
$defaultWork = Join-Path $root 'build\setup\test'
if (-not $Work) { $Work = $defaultWork }
# only the default folder or one this test made (its marker file) is ever wiped: a real install passed by mistake is refused
$marker = '.flvibed_setup_test'
if (Test-Path $Work) {
    if ($Work -ne $defaultWork -and -not (Test-Path (Join-Path $Work $marker))) { throw "$Work exists and is not this test's folder (no $marker): refused" }
    Remove-Item $Work -Recurse -Force
}
New-Item -ItemType Directory -Force $Work | Out-Null
New-Item -ItemType File (Join-Path $Work $marker) | Out-Null

$script:fails = 0
function Check([bool]$ok, [string]$what) {
    if ($ok) { "  ok   $what" } else { "  FAIL $what"; $script:fails++ }
}
function Run([string[]]$argv) {
    $p = Start-Process $setup -ArgumentList $argv -PassThru -WindowStyle Hidden; $p.WaitForExit()
    return $p.ExitCode
}
function EntryKeys { @(Get-ChildItem 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall' -ErrorAction SilentlyContinue | Where-Object { $_.PSChildName -like 'FLvibed-*' }) }
function NewGame([string]$name, [string]$dacomFrom) {
    $g = Join-Path $Work $name
    New-Item -ItemType Directory -Force (Join-Path $g 'EXE') | Out-Null
    [IO.File]::WriteAllBytes((Join-Path $g 'EXE\Freelancer.exe'), [byte[]](0x4D, 0x5A))
    $lines = [IO.File]::ReadAllText($dacomFrom) -split "(?<=`n)" | Where-Object { $_ -notmatch '^\s*FLvibed\.dll\s*\r?\n?$' }
    [IO.File]::WriteAllText((Join-Path $g 'EXE\dacom.ini'), ($lines -join ''))
    return $g
}
$payload = 'FLvibed.dll', 'FLvibed.ini', 'FLSubtitles\subtitles.tsv', 'FLSubtitles\movies.tsv', 'FLSubtitles\mixes.tsv', 'FLSubtitles\movie_frames.tsv',
    'FLSubtitles\speaker_colors.tsv', 'FLSubtitles\word_times.tsv', 'FLvibed\autopilot.3db', 'FLvibed\Uninstall FLvibed.exe'
$payload += 'FLvibed\houses\CO.json', 'FLvibed\houses\dresses\corsairs_claws_traced.json'   # (HUD 2's houses: one house and its dress)
# the house typefaces: every file of their folder and the type scheme (build.cmd setup lists them from the folder)
$typefaces = @(Get-ChildItem -LiteralPath (Join-Path $root 'modules\hud\data\typefaces') -File) + @(Get-Item -LiteralPath (Join-Path $root 'tools\bench\type_scheme.tsv'))
$looks = @(Get-ChildItem -LiteralPath (Join-Path $root 'modules\hud\data\looks') -File)   # (the flight HUD's looks, listed the same way)
$entriesBefore = (EntryKeys).Count

$sources = @{
    'hde' = Join-Path $root 'Install\Freelancer HD Edition\EXE\dacom.ini'
    'vanilla' = Join-Path $root 'Install\instances\vanilla11\Freelancer\EXE\dacom.ini'
}
$sources['hde_noinclude'] = $sources['hde']
# FLvibed's LAST line (where it starts without the early stage), counted; its first one, right under [Libraries], is Same-ButFirst's
function Count-Line([string]$p) {
    if (-not (Test-Path -LiteralPath $p)) { return 0 }
    $l = @([IO.File]::ReadAllLines($p)); @(for ($k = 0; $k -lt $l.Count; $k++) { if ($l[$k].Trim() -ieq 'FLvibed.dll' -and -not ($k -gt 0 -and $l[$k - 1].Trim() -ieq '[Libraries]')) { $k } }).Count
}
# the file is $b with FLvibed.dll as the first line of [Libraries] and nothing else changed
function Same-ButFirst([string]$a, [byte[]]$b) {
    [IO.File]::ReadAllText($a) -ceq [regex]::new('(?mi)^(\[Libraries\][ \t]*(\r?\n))').Replace([Text.Encoding]::UTF8.GetString($b), '$1FLvibed.dll$2', 1)
}
function Same([string]$a, [byte[]]$b) { [Linq.Enumerable]::SequenceEqual([IO.File]::ReadAllBytes($a), $b) }
function DropInclude([string]$p) {   # a dacom.ini without the game's include line (the setup then writes the dacom.ini line)
    [IO.File]::WriteAllText($p, (([IO.File]::ReadAllText($p) -split "(?<=`n)" | Where-Object { $_ -notmatch '^\s*@include\s+FL_DevOnlyLibs\.ini' }) -join ''))
}
foreach ($kind in 'hde', 'vanilla', 'hde_noinclude') {
    if (-not (Test-Path $sources[$kind])) { "skip $kind (no $($sources[$kind]))"; continue }
    "== $kind"
    $g = NewGame "game_$kind" $sources[$kind]
    if ($kind -like '*_noinclude') { DropInclude "$g\EXE\dacom.ini" }
    $exe = Join-Path $g 'EXE'
    $orig = [IO.File]::ReadAllBytes("$exe\dacom.ini")

    Check ((Run '/install', "`"$g`"", '/quiet', '/log', "`"$Work\$kind-install.log`"") -eq 0) 'install exits 0'
    foreach ($f in $payload) { Check (Test-Path "$exe\$f") "installed $f" }
    $tfBad = @($typefaces | Where-Object { $p = "$exe\FLvibed\typefaces\$($_.Name)"; -not (Test-Path -LiteralPath $p) -or (Get-FileHash -LiteralPath $p).Hash -ne (Get-FileHash -LiteralPath $_.FullName).Hash })
    Check ($tfBad.Count -eq 0) "installed the $($typefaces.Count) house typeface files byte for byte$(if ($tfBad) { ' (not: ' + ($tfBad.Name -join ', ') + ')' })"
    $lkBad = @($looks | Where-Object { $p = "$exe\FLvibed\looks\$($_.Name)"; -not (Test-Path -LiteralPath $p) -or (Get-FileHash -LiteralPath $p).Hash -ne (Get-FileHash -LiteralPath $_.FullName).Hash })
    Check ($looks.Count -gt 0 -and $lkBad.Count -eq 0) "installed the $($looks.Count) flight HUD looks byte for byte$(if ($lkBad) { ' (not: ' + ($lkBad.Name -join ', ') + ')' })"
    $dll = Get-Item "$exe\FLvibed.dll"
    Check ($dll.VersionInfo.ProductVersion -eq (Get-Item (Join-Path $root 'build\release\FLvibed.dll')).VersionInfo.ProductVersion) 'FLvibed.dll is the release build''s version'
    Check ((Get-FileHash "$exe\FLvibed.dll").Hash -eq (Get-FileHash (Join-Path $root 'build\release\FLvibed.dll')).Hash) 'FLvibed.dll is byte-identical to the release build'
    $inc = "$exe\FL_DevOnlyLibs.ini"
    if ($kind -notlike '*_noinclude') {
        # the game's own include: dacom.ini ends [Libraries] with "@include FL_DevOnlyLibs.ini" (no file shipped)
        Check ((Count-Line $inc) -eq 1) 'FLvibed.dll listed once in EXE\FL_DevOnlyLibs.ini (dacom.ini''s own include)'
        Check (([IO.File]::ReadAllText($inc)) -match '^; FLvibed''s setup') 'the include file opens with a comment saying what it is'
        Check (Same-ButFirst "$exe\dacom.ini" $orig) 'dacom.ini: FLvibed.dll first in [Libraries], nothing else changed'
    } else {
        $d = [IO.File]::ReadAllLines("$exe\dacom.ini")
        Check (-not (Test-Path $inc)) 'no include in dacom.ini: no FL_DevOnlyLibs.ini written'
        Check (@($d | Where-Object { $_.Trim() -ieq 'FLvibed.dll' }).Count -eq 2) 'dacom.ini lists FLvibed.dll twice: first and last'
        $lib = [Array]::FindIndex($d, [Predicate[string]]{ param($l) $l.Trim() -ieq '[Libraries]' })
        Check ($d[$lib + 1].Trim() -ieq 'FLvibed.dll') 'the first line stands right under [Libraries]'
        $ours = [Array]::FindLastIndex($d, [Predicate[string]]{ param($l) $l.Trim() -ieq 'FLvibed.dll' })
        $next = $lib + 1; while ($next -lt $d.Count -and -not $d[$next].Trim().StartsWith('[')) { $next++ }
        Check ($ours -gt $lib -and $ours -lt $next) 'the line is inside [Libraries]'
        $after = @($d[($ours + 1)..($next - 1)] | Where-Object { $_.Trim() -ne '' -and -not $_.Trim().StartsWith(';') })
        Check ($after.Count -eq 0) 'the line comes after the plugins already listed'
        Check ((Get-Item "$exe\dacom.ini").Length -eq $orig.Length + 2 * ('FLvibed.dll'.Length + 2)) 'dacom.ini grew by exactly two lines'
    }
    Check ([IO.File]::ReadAllBytes("$exe\FLvibed\dacom.ini.before-flvibed").Length -eq $orig.Length) 'dacom.ini backed up'
    Check ((EntryKeys).Count -eq $entriesBefore + 1) 'installed-apps entry created'

    # update: the player's settings stay, the line is not doubled
    Add-Content "$exe\FLvibed.ini" '; my setting'
    'x' | Set-Content "$exe\FLController.ini"
    Check ((Run '/install', "`"$g`"", '/quiet') -eq 0) 'update exits 0'
    Check ((Get-Content "$exe\FLvibed.ini" -Raw) -match 'my setting') 'update keeps FLvibed.ini'
    Check ((Count-Line "$exe\dacom.ini") + (Count-Line $inc) -eq 1) 'update does not double the line'
    Check ((EntryKeys).Count -eq $entriesBefore + 1) 'update keeps one entry'

    # uninstall, keeping the settings
    'saves' | Set-Content "$exe\FLvibed\saves.ini"
    'ranges' | Set-Content "$exe\FLvibed\ranges.tsv"
    'backup' | Set-Content "$exe\FLController.ini.before-0.2.0"
    'backup' | Set-Content "$exe\FLSubtitles.ini.before-0.5.0"
    'log' | Set-Content "$exe\FLController.log"
    'log' | Set-Content "$exe\FLvibed_npc_stalls.log"
    'log' | Set-Content "$exe\FLvibed_crash.log"
    'picks' | Set-Content "$exe\FLvibed\choices.ini"
    foreach ($d in 'view\DATA\MISSIONS\M01A', 'renderer\d3d8_legacy') { New-Item -ItemType Directory -Force "$exe\FLvibed\$d" | Out-Null; 'copy' | Set-Content "$exe\FLvibed\$d\a.ini" }
    New-Item -ItemType Directory -Force "$exe\FLvibed_fontcache" | Out-Null; 'letters' | Set-Content "$exe\FLvibed_fontcache\0536f5e0c4baed26.bin"
    Check ((Run '/uninstall', "`"$g`"", '/keepsettings', '/quiet', '/log', "`"$Work\$kind-uninstall.log`"") -eq 0) 'uninstall (keep settings) exits 0'
    Check ([Linq.Enumerable]::SequenceEqual([IO.File]::ReadAllBytes("$exe\dacom.ini"), $orig)) 'dacom.ini byte-identical to before'
    foreach ($f in 'FLvibed.dll', 'FLSubtitles', 'FLvibed\autopilot.3db', 'FLvibed\typefaces', 'FLvibed\looks', 'FLvibed\view', 'FLvibed\renderer', 'FLvibed_fontcache', 'FLvibed\Uninstall FLvibed.exe', 'FLController.log', 'FLvibed_npc_stalls.log', 'FLvibed_crash.log') { Check (-not (Test-Path "$exe\$f")) "removed $f" }
    Check (-not (Test-Path "$exe\FLvibed\houses")) 'removed FLvibed\houses'
    foreach ($f in 'FLvibed.ini', 'FLController.ini', 'FLvibed\saves.ini', 'FLvibed\choices.ini', 'FLvibed\ranges.tsv', 'FLController.ini.before-0.2.0', 'FLSubtitles.ini.before-0.5.0') { Check (Test-Path "$exe\$f") "kept $f" }
    Check ((EntryKeys).Count -eq $entriesBefore) 'installed-apps entry removed'

    # install again, then uninstall from the installed uninstaller (removes itself), settings removed
    Check ((Run '/install', "`"$g`"", '/quiet') -eq 0) 'reinstall exits 0'
    $p = Start-Process "$exe\FLvibed\Uninstall FLvibed.exe" -ArgumentList '/uninstall', "`"$g`"", '/quiet' -PassThru -WindowStyle Hidden; $p.WaitForExit()
    Check ($p.ExitCode -eq 0) 'the installed uninstaller exits 0'
    $deadline = (Get-Date).AddSeconds(15)
    while ((Test-Path "$exe\FLvibed") -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 250 }
    Check (-not (Test-Path "$exe\FLvibed")) 'the uninstaller and its folder are gone'
    $left = @(Get-ChildItem $exe -Recurse -File | ForEach-Object { $_.FullName.Substring($exe.Length + 1) } | Sort-Object)
    Check (($left -join ',') -eq 'dacom.ini,Freelancer.exe') "only the game's files remain ($($left -join ', '))"
    Check ([Linq.Enumerable]::SequenceEqual([IO.File]::ReadAllBytes("$exe\dacom.ini"), $orig)) 'dacom.ini byte-identical to before (again)'
    Check ((EntryKeys).Count -eq $entriesBefore) 'no entry left'
}

"== edge cases"
$g = NewGame 'game_running' $sources['hde']
Copy-Item "$env:SystemRoot\System32\timeout.exe" "$g\EXE\Freelancer.exe" -Force
$run = Start-Process "$g\EXE\Freelancer.exe" -ArgumentList '/t', '30', '/nobreak' -PassThru -WindowStyle Hidden
Start-Sleep -Milliseconds 500
Check ((Run '/install', "`"$g`"", '/quiet') -eq 3) 'a running game refuses the install (exit 3)'
Check (-not (Test-Path "$g\EXE\FLvibed.dll")) 'nothing installed while the game runs'
Stop-Process -Id $run.Id -Force -ErrorAction SilentlyContinue
Check ((Run '/install', "`"$Work`"", '/quiet') -eq 4) 'a folder without the game is refused (exit 4)'
# one folder, two paths (player install test 26 Oct 2026): installed by the real path, a game started through a
# junction, uninstalled through the junction - the running game is seen, the installed-apps entry goes
$g = NewGame 'game_twopaths' $sources['hde']
$j = Join-Path $Work 'game_twopaths_link'
New-Item -ItemType Junction -Path $j -Target $g | Out-Null
Check ((Run '/install', "`"$g`"", '/quiet') -eq 0) 'install by the real path'
Check ((EntryKeys).Count -eq $entriesBefore + 1) 'one entry'
Copy-Item "$env:SystemRoot\System32\timeout.exe" "$g\EXE\Freelancer.exe" -Force
$run = Start-Process "$j\EXE\Freelancer.exe" -ArgumentList '/t', '30', '/nobreak' -PassThru -WindowStyle Hidden
Start-Sleep -Milliseconds 500
Check ((Run '/uninstall', "`"$g`"", '/quiet') -eq 3) 'a game started through the junction is seen by the real path (exit 3)'
Stop-Process -Id $run.Id -Force -ErrorAction SilentlyContinue; Start-Sleep -Milliseconds 300
Check ((Run '/uninstall', "`"$j`"", '/quiet') -eq 0) 'uninstall through the junction'
Check ((EntryKeys).Count -eq $entriesBefore) 'the entry is gone though installed by the other path'
Check (-not (Test-Path "$g\EXE\FLvibed.dll")) 'the files are gone'
[IO.Directory]::Delete($j)   # the junction only, not its target

# a DLL still locked for a moment after the game closed: the uninstall waits for it (another process holds the file)
$g = NewGame 'game_locked' $sources['hde']
Check ((Run '/install', "`"$g`"", '/quiet') -eq 0) 'install (lock test)'
$dllPath = "$g\EXE\FLvibed.dll"
$holder = Start-Process powershell -ArgumentList '-NoProfile', '-Command', "`$f = [IO.File]::Open('$dllPath', 'Open', 'Read', 'Read'); Start-Sleep -Seconds 2; `$f.Close()" -PassThru -WindowStyle Hidden
Start-Sleep -Milliseconds 700
Check ((Run '/uninstall', "`"$g`"", '/quiet') -eq 0) 'uninstall while the DLL is held for 2 s more (waits, exit 0)'
Check (-not (Test-Path $dllPath)) 'FLvibed.dll deleted once released'
$holder.WaitForExit()

# a dacom.ini that stays locked, the game's own include there: installed all the same, started by the include's line alone, and said
$g = NewGame 'game_dacomlocked' $sources['hde']
$di = "$g\EXE\dacom.ini"; $orig = [IO.File]::ReadAllBytes($di)
$held = [IO.File]::Open($di, 'Open', 'Read', 'Read')
try { Check ((Run '/install', "`"$g`"", '/quiet', '/log', "`"$Work\dacomlocked.log`"") -eq 0) 'install while dacom.ini is held (exit 0)' } finally { $held.Close() }
Check ((Same $di $orig) -and (Count-Line "$g\EXE\FL_DevOnlyLibs.ini") -eq 1) 'dacom.ini as it was, FLvibed.dll listed in the include'
Check ([IO.File]::ReadAllText("$Work\dacomlocked.log") -match 'WARNING dacom\.ini not written') 'the log says the first line is missing'
Check ((Run '/install', "`"$g`"", '/quiet') -eq 0 -and (Same-ButFirst $di $orig)) 'the next run writes the first line'
Check ((Run '/uninstall', "`"$g`"", '/quiet') -eq 0 -and (Same $di $orig)) 'uninstall gives the very bytes back'

# Program Files: the game's settings and logs land in the player's VirtualStore copy of EXE\ (disc install test,
# 26 Oct 2026); the uninstall cleans them there too (settings kept on request)
foreach ($keep in $false, $true) {
    $g = NewGame "game_vstore_$keep" $sources['hde']
    Check ((Run '/install', "`"$g`"", '/quiet') -eq 0) "install (VirtualStore, keep settings $keep)"
    $vs = Join-Path $env:LOCALAPPDATA ('VirtualStore\' + (Join-Path (Resolve-Path $g).Path 'EXE').Substring(3))
    New-Item -ItemType Directory -Force (Join-Path $vs 'FLvibed') | Out-Null
    foreach ($f in 'FLController.ini', 'FLSubtitles.ini', 'FLController.log', 'FLSubtitles.log', 'FLvibed\saves.ini') { 'x' | Set-Content (Join-Path $vs $f) }
    $a = @('/uninstall', "`"$g`"", '/quiet'); if ($keep) { $a += '/keepsettings' }
    Check ((Run $a) -eq 0) "uninstall (VirtualStore, keep settings $keep)"
    Check (-not (Test-Path (Join-Path $vs 'FLController.log')) -and -not (Test-Path (Join-Path $vs 'FLSubtitles.log'))) 'VirtualStore logs removed'
    $kept = (Test-Path (Join-Path $vs 'FLController.ini')) -and (Test-Path (Join-Path $vs 'FLvibed\saves.ini'))
    if ($keep) { Check $kept 'VirtualStore settings kept on request' } else { Check (-not $kept -and -not (Test-Path (Join-Path $vs 'FLSubtitles.ini'))) 'VirtualStore settings removed' }
    $vsSuffix = (Resolve-Path $Work).Path.Substring(3)
    if (-not $vsSuffix) { throw 'the work folder is a drive root: refusing to clear the VirtualStore' }
    $vsRoot = Join-Path $env:LOCALAPPDATA ('VirtualStore\' + $vsSuffix)
    if (Test-Path $vsRoot) { [IO.Directory]::Delete($vsRoot, $true) }   # the test's own VirtualStore files only
}

# a line the player wrote by hand (".\FLvibed.dll ; mine") is FLvibed's own: no second line, and the uninstall takes it out
if (Test-Path $sources['hde']) {
    $g = NewGame 'game_handline' $sources['hde']
    $di = "$g\EXE\dacom.ini"
    $t = [IO.File]::ReadAllText($di)
    $k = $t.IndexOf("[Libraries]`r`n")
    if ($k -ge 0) {
        [IO.File]::WriteAllText($di, $t.Insert($k + "[Libraries]`r`n".Length, ".\FLvibed.dll ; mine`r`n"))
        Check ((Run '/install', "`"$g`"", '/quiet') -eq 0) 'install over a hand-written .\FLvibed.dll line'
        $inc = "$g\EXE\FL_DevOnlyLibs.ini"
        Check ((Same-ButFirst $di ([Text.Encoding]::UTF8.GetBytes($t))) -and (Count-Line $inc) -eq 1) 'the hand-written line becomes the setup''s own: first in dacom.ini, last in the include, nothing else changed'
        Check ((Run '/uninstall', "`"$g`"", '/quiet') -eq 0) 'uninstall after it'
        Check (@([IO.File]::ReadAllLines($di) | Where-Object { $_ -match 'FLvibed\.dll' }).Count -eq 0 -and -not (Test-Path $inc)) 'FLvibed is listed nowhere'
    } else { "skip game_handline (no CRLF [Libraries] line)" }
}

# FL Mod Manager (docs\MOD_COMPATIBILITY.md "FLvibed with FLMM"), its moves done by hand the way FLMM 2.0e does them
# (docs\research\flmm.md section 4): switching a mod on moves the game's file into flmmbak\<mod>\<path>, then copies or
# hard-links the mod's own; switching it off deletes the game's file and moves the saved one back
"== FL Mod Manager"
# a mod's own dacom.ini: the game's without FLvibed, one plugin more; -NoInclude: without the game's include line too
# (a mod whose list does not read FL_DevOnlyLibs.ini: the setup then falls back to the dacom.ini line)
function ModDacom([string]$from, [string]$plugin, [switch]$NoInclude) {
    $t = ([IO.File]::ReadAllText($from) -split "(?<=`n)" | Where-Object { $_ -notmatch '^\s*FLvibed\.dll\s*\r?\n?$' -and -not ($NoInclude -and $_ -match '^\s*@include\s+FL_DevOnlyLibs\.ini') }) -join ''
    $k = $t.IndexOf("[Libraries]`r`n"); if ($k -lt 0) { throw 'no CRLF [Libraries] line' }
    return [Text.Encoding]::ASCII.GetBytes($t.Insert($k + "[Libraries]`r`n".Length, "$plugin`r`n"))
}
function SwitchOn([string]$g, [string]$mod, [byte[]]$dacom, [switch]$Link) {
    $bak = Join-Path $g "flmmbak\$mod\EXE"; New-Item -ItemType Directory -Force $bak | Out-Null
    Move-Item -LiteralPath "$g\EXE\dacom.ini" -Destination "$bak\dacom.ini"
    [IO.File]::WriteAllText((Join-Path $g "flmmbak\$mod\File.lst"), "EXE\dacom.ini`r`n")
    $own = Join-Path $Work "mods\$mod\EXE\dacom.ini"; New-Item -ItemType Directory -Force (Split-Path $own) | Out-Null
    [IO.File]::WriteAllBytes($own, $dacom)
    if ($Link) { New-Item -ItemType HardLink -Path "$g\EXE\dacom.ini" -Target $own | Out-Null } else { Copy-Item -LiteralPath $own "$g\EXE\dacom.ini" }
    return $own
}
function SwitchOff([string]$g, [string]$mod) {
    $p = "$g\EXE\dacom.ini"; (Get-Item -LiteralPath $p).IsReadOnly = $false; [IO.File]::Delete($p)
    Move-Item -LiteralPath (Join-Path $g "flmmbak\$mod\EXE\dacom.ini") -Destination $p
    [IO.Directory]::Delete((Join-Path $g "flmmbak\$mod"), $true)
    if (-not (Get-ChildItem (Join-Path $g 'flmmbak') -Force)) { [IO.Directory]::Delete((Join-Path $g 'flmmbak')) }
}
if (Test-Path $sources['hde']) {
    # 0. FLvibed first, then a mod with its own dacom.ini that keeps the game's include (as Frontierspace's does),
    #    switched on with FLMM's link and read-only options: FLvibed stays listed with no setup run
    $g = NewGame 'game_flmm_keeps' $sources['hde']
    $di = "$g\EXE\dacom.ini"; $base0 = [IO.File]::ReadAllBytes($di); $inc = "$g\EXE\FL_DevOnlyLibs.ini"
    Check ((Run '/install', "`"$g`"", '/quiet') -eq 0) 'FLMM 0: install before any mod'
    $modBytes = ModDacom $sources['hde'] 'ModPlugin.dll'
    $own = SwitchOn $g 'Keeps Mod' $modBytes -Link
    (Get-Item -LiteralPath $di).IsReadOnly = $true
    Check ((Count-Line $inc) -eq 1 -and ([IO.File]::ReadAllText($di) -match '(?m)^@include FL_DevOnlyLibs\.ini')) 'FLMM 0: with the mod on, its dacom.ini still reads the include that lists FLvibed'
    Check ((Run '/install', "`"$g`"", '/quiet', '/log', "`"$Work\flmm0-reinstall.log`"") -eq 0) 'FLMM 0: setup run again exits 0'
    Check (-not ([IO.File]::ReadAllText("$Work\flmm0-reinstall.log") -match 'listed again')) 'FLMM 0: nothing was missing'
    Check ((Same $own $modBytes) -and (Same-ButFirst $di $modBytes) -and (Same-ButFirst "$g\flmmbak\Keeps Mod\EXE\dacom.ini" $base0)) 'FLMM 0: the mod''s copy untouched; the game''s and the saved copy have the first line alone'
    SwitchOff $g 'Keeps Mod'
    Check ((Same-ButFirst $di $base0) -and (Count-Line $inc) -eq 1) 'FLMM 0: switched off: the original dacom.ini, FLvibed still listed'
    Check ((Run '/uninstall', "`"$g`"", '/quiet') -eq 0 -and (Same $di $base0) -and -not (Test-Path $inc)) 'FLMM 0: uninstall: dacom.ini as before, the include file gone'

    # 1. FLvibed first, then a mod whose own dacom.ini does not read the include, switched on with FLMM's link and
    #    read-only options; the setup run again; the mod switched off; FLvibed uninstalled
    $g = NewGame 'game_flmm_link' $sources['hde']
    $di = "$g\EXE\dacom.ini"; $base0 = [IO.File]::ReadAllBytes($di); $inc = "$g\EXE\FL_DevOnlyLibs.ini"
    Check ((Run '/install', "`"$g`"", '/quiet') -eq 0) 'FLMM 1: install before any mod'
    $modBytes = ModDacom $sources['hde'] 'ModPlugin.dll' -NoInclude
    $own = SwitchOn $g 'Link Mod' $modBytes -Link
    (Get-Item -LiteralPath $di).IsReadOnly = $true   # one file under two names: the mod's copy is read-only too
    Check ((Count-Line $di) -eq 0) 'FLMM 1: the mod''s dacom.ini lists no FLvibed and reads no include (precondition)'
    Check ((Run '/install', "`"$g`"", '/quiet', '/log', "`"$Work\flmm1-reinstall.log`"") -eq 0) 'FLMM 1: setup run again exits 0'
    $log = [IO.File]::ReadAllText("$Work\flmm1-reinstall.log")
    Check ($log -match 'listed again') 'FLMM 1: the setup says the line was gone and is back'
    Check ((Count-Line $di) -eq 1) 'FLMM 1: the game''s dacom.ini lists FLvibed once'
    Check (Same $own $modBytes) 'FLMM 1: the mod''s own (hard-linked) dacom.ini is byte-identical: not written through'
    Check ((Get-Item -LiteralPath $own).IsReadOnly) 'FLMM 1: the mod''s own copy is still read-only'
    Check ((Get-Item -LiteralPath $di).IsReadOnly) 'FLMM 1: the game''s dacom.ini is read-only again'
    Check ($log -match 'kept apart' -and $log -match 'read-only') 'FLMM 1: the log names the hard link and the read-only file'
    Check (Same-ButFirst "$g\flmmbak\Link Mod\EXE\dacom.ini" $base0) 'FLMM 1: the saved copy (it reads the include) has the first line alone'
    Check (-not (Get-ChildItem -LiteralPath "$g\EXE" -Force -Filter '*.tmp')) 'FLMM 1: no temporary file left'
    SwitchOff $g 'Link Mod'
    Check ((Same-ButFirst $di $base0) -and (Count-Line $inc) -eq 1) 'FLMM 1: switched off: the original dacom.ini, FLvibed listed through the include'
    Check ((Run '/uninstall', "`"$g`"", '/quiet') -eq 0) 'FLMM 1: uninstall'
    Check ((Same $di $base0) -and -not (Test-Path $inc)) 'FLMM 1: dacom.ini byte-identical to before FLvibed, the include file gone'

    # 2. two mods with their own dacom.ini on, then FLvibed installed; a saved copy with no [Libraries] and one held
    #    open by another program beside them; one mod off; FLvibed uninstalled with the other still on; that one off
    #    (Mod A's list does not read the include, Mod B's does)
    $g = NewGame 'game_flmm_stack' $sources['hde']
    $di = "$g\EXE\dacom.ini"; $base0 = [IO.File]::ReadAllBytes($di); $inc = "$g\EXE\FL_DevOnlyLibs.ini"
    $aBytes = ModDacom $sources['hde'] 'ModA.dll' -NoInclude; $bBytes = ModDacom $sources['hde'] 'ModB.dll'
    $null = SwitchOn $g 'Mod A' $aBytes
    $null = SwitchOn $g 'Mod B' $bBytes
    New-Item -ItemType Directory -Force "$g\flmmbak\Odd Mod\EXE" | Out-Null
    $odd = [Text.Encoding]::ASCII.GetBytes("[DACOM]`r`nIgnoreDACOMEnv = true`r`n"); [IO.File]::WriteAllBytes("$g\flmmbak\Odd Mod\EXE\dacom.ini", $odd)
    New-Item -ItemType Directory -Force "$g\flmmbak\Held Mod\EXE" | Out-Null
    [IO.File]::WriteAllBytes("$g\flmmbak\Held Mod\EXE\dacom.ini", $base0)
    $held = [IO.File]::Open("$g\flmmbak\Held Mod\EXE\dacom.ini", 'Open', 'Read', 'None')
    try { $code = Run '/install', "`"$g`"", '/quiet', '/log', "`"$Work\flmm2-install.log`"" } finally { $held.Close() }
    Check ($code -eq 0) 'FLMM 2: install with two mods on exits 0 (a copy it cannot write is a warning)'
    $log = [IO.File]::ReadAllText("$Work\flmm2-install.log")
    Check ((Same-ButFirst $di $bBytes) -and (Count-Line $inc) -eq 1) 'FLMM 2: the game''s (Mod B''s) dacom.ini has the first line alone, FLvibed listed in the include it reads'
    Check ((Count-Line "$g\flmmbak\Mod B\EXE\dacom.ini") -eq 1) 'FLMM 2: the saved copy that reads no include (Mod A''s) lists FLvibed'
    Check (Same-ButFirst "$g\flmmbak\Mod A\EXE\dacom.ini" $base0) 'FLMM 2: the saved copy that reads the include (the original) has the first line alone'
    Check (Same "$g\flmmbak\Odd Mod\EXE\dacom.ini" $odd) 'FLMM 2: a saved copy without [Libraries] is left alone'
    Check ($log -match 'WARNING could not update FL Mod Manager''s copy .*Held Mod') 'FLMM 2: a copy held open is a warning in the log'
    Check (Same "$g\flmmbak\Held Mod\EXE\dacom.ini" $base0) 'FLMM 2: the held copy is untouched'
    [IO.Directory]::Delete("$g\flmmbak\Odd Mod", $true); [IO.Directory]::Delete("$g\flmmbak\Held Mod", $true)
    SwitchOff $g 'Mod B'
    Check ((Count-Line $di) -eq 1) 'FLMM 2: Mod B off: Mod A''s dacom.ini is back, with FLvibed'
    Check ((Run '/uninstall', "`"$g`"", '/quiet', '/log', "`"$Work\flmm2-uninstall.log`"") -eq 0) 'FLMM 2: uninstall with Mod A on'
    Check (Same $di $aBytes) 'FLMM 2: the game''s dacom.ini is Mod A''s, byte for byte'
    Check (Same "$g\flmmbak\Mod A\EXE\dacom.ini" $base0) 'FLMM 2: the saved copy is the original, byte for byte'
    SwitchOff $g 'Mod A'
    Check ((Same $di $base0) -and -not (Test-Path $inc)) 'FLMM 2: Mod A off: dacom.ini byte-identical to before FLvibed and the mods, no include file'

    # 4. the activation order (FLMM's file lists' times, read by tools\setup\flmm_state.*): FLvibed, Mod A on, the setup
    #    run again, Mod B on; both saved copies then hold the line, and the mod that took it away is the later one, B
    #    (a walk by folder name would name A)
    #    (a game without the include: its lists take the dacom.ini line, so the saved copies hold it)
    $g = NewGame 'game_flmm_order' $sources['hde']
    DropInclude "$g\EXE\dacom.ini"
    $di = "$g\EXE\dacom.ini"; $base0 = [IO.File]::ReadAllBytes($di)
    Check ((Run '/install', "`"$g`"", '/quiet') -eq 0) 'FLMM 4: install'
    $aBytes = ModDacom $sources['hde'] 'ModA.dll' -NoInclude; $bBytes = ModDacom $sources['hde'] 'ModB.dll' -NoInclude
    $null = SwitchOn $g 'Mod A' $aBytes
    Check ((Run '/install', "`"$g`"", '/quiet') -eq 0) 'FLMM 4: setup run again with Mod A on'
    $null = SwitchOn $g 'Mod B' $bBytes
    (Get-Item -LiteralPath "$g\flmmbak\Mod A\File.lst").LastWriteTime = (Get-Date).AddMinutes(-10)
    Check ((Count-Line "$g\flmmbak\Mod A\EXE\dacom.ini") -eq 1 -and (Count-Line "$g\flmmbak\Mod B\EXE\dacom.ini") -eq 1) 'FLMM 4: both saved copies hold the line (precondition)'
    Check ((Run '/install', "`"$g`"", '/quiet', '/log', "`"$Work\flmm4.log`"") -eq 0) 'FLMM 4: setup run again with Mod B on'
    $log = [IO.File]::ReadAllText("$Work\flmm4.log")
    Check ($log -match 'order: read from the times') 'FLMM 4: the order is read from the file lists'' times'
    Check ($log -match 'listed again \(its line was gone; taken away by switching on Mod B\)') 'FLMM 4: the mod named is Mod B, the later one'
    Check ($log -match 'Mod B wrote EXE\\dacom\.ini \(the game''s now\)') 'FLMM 4: the log names the mod whose dacom.ini the game shows'
    SwitchOff $g 'Mod B'; SwitchOff $g 'Mod A'
    Check ((Count-Line $di) -eq 1) 'FLMM 4: both off: FLvibed still listed'
    Check ((Run '/uninstall', "`"$g`"", '/quiet') -eq 0 -and (Same $di $base0)) 'FLMM 4: uninstall leaves dacom.ini as before'

    # 5. what the file lists say: one names dacom.ini as "\exe\DACOM.INI" with no saved copy (the game had none before
    #    it; nothing to write), one saved copy no file list names (written all the same, as FLMM puts it back)
    $g = NewGame 'game_flmm_lists' $sources['hde']
    DropInclude "$g\EXE\dacom.ini"   # without the include, so the unlisted saved copy needs the dacom.ini line
    $di = "$g\EXE\dacom.ini"; $base0 = [IO.File]::ReadAllBytes($di)
    New-Item -ItemType Directory -Force "$g\flmmbak\New List" | Out-Null
    [IO.File]::WriteAllText("$g\flmmbak\New List\File.lst", "\exe\DACOM.INI`r`n")
    New-Item -ItemType Directory -Force "$g\flmmbak\Unlisted\EXE" | Out-Null
    [IO.File]::WriteAllText("$g\flmmbak\Unlisted\File.lst", "DATA\x.ini`r`n")
    [IO.File]::WriteAllBytes("$g\flmmbak\Unlisted\EXE\dacom.ini", $base0)
    Check ((Run '/install', "`"$g`"", '/quiet', '/log', "`"$Work\flmm5.log`"") -eq 0) 'FLMM 5: install exits 0'
    $log = [IO.File]::ReadAllText("$Work\flmm5.log")
    Check ($log -match 'New List wrote EXE\\dacom\.ini.*no saved copy') 'FLMM 5: a listed dacom.ini with no saved copy is named'
    Check ($log -match 'Unlisted holds a saved dacom\.ini its file list does not name') 'FLMM 5: an unlisted saved copy is named'
    Check ((Count-Line "$g\flmmbak\Unlisted\EXE\dacom.ini") -eq 1) 'FLMM 5: the unlisted saved copy lists FLvibed'
    Check (-not (Test-Path "$g\flmmbak\New List\EXE")) 'FLMM 5: no saved copy is made up'
    Check ($log -match 'FL Mod Manager \(as read\): .*DATA\\x\.ini') 'FLMM 5: the reader''s problems reach the log'
    Check ((Run '/uninstall', "`"$g`"", '/quiet') -eq 0 -and (Same $di $base0) -and (Same "$g\flmmbak\Unlisted\EXE\dacom.ini" $base0)) 'FLMM 5: uninstall gives both back byte for byte'

    # 3. a copy-back with no FLMM (a mod tool that puts an older dacom.ini back, as STRATOSPHERE's play test can): one
    #    that keeps the include changes nothing; one without it loses FLvibed until the setup runs again
    $g = NewGame 'game_copyback' $sources['hde']
    $di = "$g\EXE\dacom.ini"; $base0 = [IO.File]::ReadAllBytes($di); $inc = "$g\EXE\FL_DevOnlyLibs.ini"
    Check ((Run '/install', "`"$g`"", '/quiet') -eq 0) 'copy-back: install'
    [IO.File]::WriteAllBytes($di, $base0)
    Check ((Count-Line $inc) -eq 1) 'copy-back: an older dacom.ini with the include put back: FLvibed still listed'
    DropInclude $di
    Check ((Run '/install', "`"$g`"", '/quiet', '/log', "`"$Work\copyback.log`"") -eq 0) 'copy-back: one without the include, setup run again'
    Check ((Count-Line $di) -eq 1 -and ([IO.File]::ReadAllText("$Work\copyback.log") -match 'listed again')) 'copy-back: FLvibed is back in dacom.ini, and the log says so'
    Check ((Run '/uninstall', "`"$g`"", '/quiet') -eq 0 -and [IO.File]::ReadAllText($di) -notmatch '(?mi)^\s*FLvibed\.dll' -and -not (Test-Path $inc)) 'copy-back: uninstall: FLvibed listed nowhere'

    # 6. an earlier FLvibed's dacom.ini line (every release before the include route): the update moves it
    $g = NewGame 'game_earlier' $sources['hde']
    $di = "$g\EXE\dacom.ini"; $base0 = [IO.File]::ReadAllBytes($di); $inc = "$g\EXE\FL_DevOnlyLibs.ini"
    $t = [IO.File]::ReadAllText($di); $k = $t.IndexOf("@include FL_DevOnlyLibs.ini`r`n")
    if ($k -ge 0) {
        [IO.File]::WriteAllText($di, $t.Insert($k + "@include FL_DevOnlyLibs.ini`r`n".Length, "FLvibed.dll`r`n"))   # as 0.4.x wrote it
        [IO.File]::WriteAllBytes("$g\EXE\FLvibed.dll", [byte[]](0x4D, 0x5A))
        Check ((Run '/install', "`"$g`"", '/quiet', '/log', "`"$Work\earlier.log`"") -eq 0) 'earlier line: update exits 0'
        Check ((Same-ButFirst $di $base0) -and (Count-Line $inc) -eq 1) 'earlier line: out of dacom.ini (the original with the first line alone), into the include'
        Check (-not ([IO.File]::ReadAllText("$Work\earlier.log") -match 'listed again')) 'earlier line: not reported as missing'
        Check ((Run '/uninstall', "`"$g`"", '/quiet') -eq 0 -and (Same $di $base0) -and -not (Test-Path $inc)) 'earlier line: uninstall'
    } else { "skip game_earlier (no CRLF include line)" }

    # 7. the include file already there: with DLL lines of the player's own it is extended and given back byte for byte;
    #    with a section header in it (which would move [Libraries] lines elsewhere) the dacom.ini line is used instead
    $g = NewGame 'game_incfile' $sources['hde']
    $di = "$g\EXE\dacom.ini"; $base0 = [IO.File]::ReadAllBytes($di); $inc = "$g\EXE\FL_DevOnlyLibs.ini"
    $mine = [Text.Encoding]::ASCII.GetBytes("; my dev plugins`r`nMyDev.dll`r`n"); [IO.File]::WriteAllBytes($inc, $mine)
    Check ((Run '/install', "`"$g`"", '/quiet') -eq 0 -and (Count-Line $inc) -eq 1 -and (Same-ButFirst $di $base0)) 'include file with the player''s lines: FLvibed added there'
    Check ([IO.File]::ReadAllText($inc).StartsWith("; my dev plugins`r`nMyDev.dll`r`n")) 'the player''s lines stay first, as they were'
    Check ((Run '/uninstall', "`"$g`"", '/quiet') -eq 0 -and (Same $inc $mine) -and (Same $di $base0)) 'uninstall: the include file byte-identical to the player''s'
    $sect = [Text.Encoding]::ASCII.GetBytes("[Other]`r`nx = 1`r`n"); [IO.File]::WriteAllBytes($inc, $sect)
    Check ((Run '/install', "`"$g`"", '/quiet') -eq 0 -and (Same $inc $sect) -and (Count-Line $di) -eq 1) 'include file with a section: left alone, the dacom.ini line used'
    Check ((Run '/uninstall', "`"$g`"", '/quiet') -eq 0 -and (Same $di $base0) -and (Same $inc $sect)) 'and uninstalled: both as before'
    [IO.File]::Delete($inc)
    # an include that is not the last [Libraries] entry (a plugin after it would then load after FLvibed): the dacom.ini line
    $t = [IO.File]::ReadAllText($di); $k = $t.IndexOf("@include FL_DevOnlyLibs.ini`r`n")
    if ($k -ge 0) {
        [IO.File]::WriteAllText($di, $t.Insert($k + "@include FL_DevOnlyLibs.ini`r`n".Length, "Later.dll`r`n")); $later = [IO.File]::ReadAllBytes($di)
        Check ((Run '/install', "`"$g`"", '/quiet') -eq 0 -and (Count-Line $di) -eq 1 -and -not (Test-Path $inc)) 'include not last in [Libraries]: the dacom.ini line used'
        Check ((Run '/uninstall', "`"$g`"", '/quiet') -eq 0 -and (Same $di $later)) 'and uninstalled'
    }
} else { "skip FL Mod Manager (no $($sources['hde']))" }

# the backup of dacom.ini cannot be written (a folder stands under its name): dacom.ini is not edited, the log says why
$g = NewGame 'game_nobackup' $sources['hde']
$di = "$g\EXE\dacom.ini"; DropInclude $di; $base0 = [IO.File]::ReadAllBytes($di); $bk = "$g\EXE\FLvibed\dacom.ini.before-flvibed"
New-Item -ItemType Directory -Force $bk | Out-Null; [IO.File]::WriteAllText("$bk\in the way", 'x')
Check ((Run '/install', "`"$g`"", '/quiet', '/log', "`"$Work\nobackup.log`"") -eq 1) 'no backup possible: the install fails (exit 1)'
Check (Same $di $base0) 'no backup possible: dacom.ini byte-identical'
Check (-not (Test-Path "$g\EXE\FLvibed.dll")) 'no backup possible: nothing installed'
Check ([IO.File]::ReadAllText("$Work\nobackup.log") -match 'FAILED back up dacom\.ini .*before-flvibed: \S') 'no backup possible: the log names the backup and the reason'
[IO.Directory]::Delete($bk, $true)
Check ((Run '/install', "`"$g`"", '/quiet') -eq 0 -and (Same $bk $base0) -and (Count-Line $di) -eq 1) 'the way clear: backed up, then installed'
Check ((Run '/uninstall', "`"$g`"", '/quiet') -eq 0 -and (Same $di $base0)) 'and uninstalled: dacom.ini as before'

$g = NewGame 'game_nolib' $sources['hde']
Set-Content "$g\EXE\dacom.ini" "[DACOM]`r`nIgnoreDACOMEnv = true`r`n"
Check ((Run '/install', "`"$g`"", '/quiet') -eq 1) 'a dacom.ini without [Libraries] fails (exit 1)'
Check ((Run '/uninstall', "`"$g`"", '/quiet') -eq 0) 'and uninstalls cleanly after that'
Check ((EntryKeys).Count -eq $entriesBefore) 'no entry left at the end'

if ($script:fails) { "$($script:fails) FAILED"; exit 1 } else { 'all passed' }
