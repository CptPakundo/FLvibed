# prove_game.ps1 - `flbench prove <folder>`'s game half (audit 326_ section 5 and "E4 22 Nov"; run and results: 326_ "PROOFS 23 Nov").
# Started by flbench.exe only (tools\bench\classic\install.cpp ProveMain, itself detached from the foreground: nofocus.h lock 1);
# while ..\.flvibed\no_games.flag stands its one check (tools\test\nogames.ps1) admits it only by the flag's flbench-prove exception
# (the maintainer, 23 Nov 2026: "Yes, start proofs") and only when flbench.exe started this script's process: run by hand it is refused.
#
# The proof set of one install, taken once per install (the key: flbench prove's, over what decides the picture and the card):
#   1. throw-away copies of the game folder, Install\instances\proof_<key>_<n> (one per game run at once, -Parallel, at most 2):
#      a full copy (no hard link into the install: the install is never written), the source's file list (size, time; the two ReShade ini
#      files any HD Edition game rewrites by their content: prove_source.ps1) checked unchanged at the end; the copy gets the bench's scene saves (SaveC701, SaveC706 of the test install) and the borderless
#      mode bytes (Set-FLInstanceDisplay; a hidden engine shows no window anyway)
#   2. per size (-Sizes, default the five of 326_ 5.2): two engine walks, each its own hidden, silent, held engine start
#      (tools\bench\engine: started suspended with its first window hidden, FLVIBED_BACKGROUND muted; never on the maintainer's
#      screen, never his focus): flight, e3_flight.ps1 -Hud classic -Scenes target_cruise -Capture (the classic HUD, four moments,
#      two backdrops each); docked, e1_walk.ps1 -CaptureFrom <plan walk> (the game's own UI pass: the capture clears the back
#      buffer inside it, after HUD 2's under layer, as in the E2 proofs, 335_: the NeuroNet closes, the dealers' opens and leaves, the ship dealer's final stage; the
#      walk runs at hud_style 2 because its page waits read HUD 2's docked pages)
#   3. the judges: frame_check.ps1 per walk (every frame drawn by `flbench classic frame` from its records through the install's
#      own chain, judged per element against the game's frame and the replay of the game's calls: the two-reference rule and the
#      card's spread, frame_compare.py; no channel off by more than 2, at most 0.05 % of an element's pixels)
#   4. <Store>\verdict.txt: PROVEN (every judged frame of every size and walk) or NOT PROVEN, then per size and walk the share
#      proven and each frame not proven with its elements; the renderer and the card from the plan. Then the copies are deleted
#      (-Keep keeps them).
# Exit 0 PROVEN, 4 not every picture proven, 7 refused (the no-games mode), 1 a failure (named).
# The walks (-Walks, default all; 326_ "PROOFS 2"), each its own engine start per size, into <Store>\runs\<size>_<walk>\:
#   flight      the classic HUD, e3_flight.ps1 target_cruise (still, the target, cruise, cruise off)
#   fight       the classic HUD, e3 drainhit (attackers' hits on the shield, the radiation zone's hull steps: every 150 frames)
#   noshield    the classic HUD, e3 noshield (the same with no shield: hull hits)
#   docked0     the classic docked windows at hud_style 0 (e1_walk.ps1 -HudStyle 0: the game's own dealer windows)
#   docked      the docked walk at hud_style 2 (the game's own UI pass under HUD 2's pages, as the first proofs)
#   hud2flight  HUD 2 in flight, e3 -Hud hud2 target_cruise; hud2fight: e3 -Hud hud2 drainhit (judged by hud2_check.ps1 -Run:
#               HUD 2's records drawn natively against the game's frame through the cursor pass)
#   hud2docked  HUD 2's docked pages: e1_walk.ps1 -Hud2Pages (each open's settled frame with its page's scenes), judged by
#               hud2_check.ps1 -Run -Docked
#   frontend0   the menus before a load at hud_style 0: e3 -Hud classic frontend (main menu, Options pages, load screen);
#               hud2frontend the same under HUD 2 (e3 -Hud hud2: each moment's kit passes, `hud2 bench passes`, judged by
#               hud2_check.ps1 -Run -Passes; 326_ "MENUS", "HUD 2 MENUS"; not in the default set)
#   windows0    SaveC706 in space at hud_style 0: e3 -Hud classic windows (NavMap, inventory, player status, Neural Net log,
#               help, the pause menu and its load / save / Options); hud2windows the same under HUD 2
#   saves0      the save and delete dialogs at hud_style 0: e3 -Hud classic saves (the front end's DELETE confirm, SaveC701 docked:
#               the save list, its end, SAVE's overwrite, DELETE's and MAIN MENU's confirms answered NO, the load list and its end;
#               the lists' rules in the walk's rules.txt); hud2saves the same under HUD 2 (not in the default set)
#   newgame0    NEW GAME at hud_style 0: e3 -Hud classic newgame (the main menu's NEW GAME, the intro movie skipped, the opening's
#               cutscene waited out, the first room as met: Manhattan's launch pad in its news scene, the newscaster's subtitle);
#               hud2newgame the same under HUD 2 (not in the default set)
param([Parameter(Mandatory)][string]$Folder, [Parameter(Mandatory)][string]$Key, [Parameter(Mandatory)][string]$Store,
      [string]$CodeExe = '', [string]$Sizes = '1024x768,1280x800,1920x1080,2560x1080,3840x2160', [switch]$Keep,
      [ValidateRange(1, 2)][int]$Parallel = 2, [string]$Plan = '', [int]$WalkLimitMin = 25, [string]$OnInstance = '',
      [string]$Walks = 'flight,fight,noshield,docked0,docked,hud2flight,hud2fight,hud2docked', [ValidateRange(1, 4)][int]$JudgeParallel = 3)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\..\test\nogames.ps1')
try { Assert-FLGamesAllowed "flbench prove $Folder (tools\bench\classic\prove_game.ps1)" }
catch { [Console]::Error.WriteLine("flbench prove: $($_.Exception.Message)"); exit 7 }
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
. (Join-Path $repo 'tools\test\fldata.ps1')
if ($Key -cnotmatch '^[0-9a-f]{16}$') { [Console]::Error.WriteLine("flbench prove: the key '$Key' is not 16 hex digits"); exit 1 }
New-Item -ItemType Directory -Force $Store | Out-Null
$log = Join-Path $Store 'prove.log'
function L([string]$s) { $l = '{0:yyyy-MM-dd HH:mm:ss} {1}' -f (Get-Date), $s; Add-Content -LiteralPath $log $l; [Console]::Out.WriteLine($l); [Console]::Out.Flush() }
$pw = (Get-Process -Id $PID).Path
# FLVIBED_CLASSICREF_SYNC in flbench prove's environment (it reaches the games): the capture resolves the back buffer after every
# logged draw (tools\test\mptest\flmptest_classicref.h "the probe"; audit 326_ "HD DARKENING"), so the frames hold what the calls
# decide, not the card's resolve of the surface's history. Its runs and verdict are kept beside the plain ones (`_sync`)
$syncTag = if ($env:FLVIBED_CLASSICREF_SYNC) { '_sync' } else { '' }
$sizeList = @($Sizes -split ',' | ForEach-Object { $_.Trim() } | Where-Object { $_ })
foreach ($s in $sizeList) { if ($s -notmatch '^\d{3,4}x\d{3,4}$') { L "FAILED: size '$s' is not WxH"; exit 1 } }
$walkList = @($Walks -split ',' | ForEach-Object { $_.Trim() } | Where-Object { $_ })
foreach ($w in $walkList) { if ($w -notin 'flight', 'fight', 'noshield', 'docked0', 'docked', 'hud2flight', 'hud2fight', 'hud2docked', 'frontend0', 'windows0', 'hud2frontend', 'hud2windows', 'saves0', 'hud2saves', 'newgame0', 'hud2newgame') { L "FAILED: no walk '$w'"; exit 1 } }
if (-not $Plan) { $Plan = Join-Path $repo 'research\experience\bench\engine\e1_2026-11-22\main_1' }   # (the E2 proofs' plan walk)
foreach ($f in 'uitrace.txt', 'findings.tsv') { if (-not (Test-Path -LiteralPath (Join-Path $Plan $f))) { L "FAILED: the plan walk $Plan has no $f"; exit 1 } }
foreach ($f in 'build\release\FLvibed.dll', 'build\mptest\flmptest.dll', 'build\bench\flbench.exe') {
    if (-not (Test-Path -LiteralPath (Join-Path $repo $f))) { L "FAILED: no $repo\$f (tools\build\buildlock.ps1 release / mptest / bench)"; exit 1 }
}
# the capture DLL must be the one the tree describes now, not one built before a source change (27 Nov 2026: a flmptest.dll older
# than main's c50b215e, which logs render state 181, failed a whole HD Edition walk at level 2, "rs181=0/game dead"): its stamp
# (tools\build\buildinfo.ps1, written by buildlock.ps1 mptest) against HEAD and the sources' uncommitted state, its bytes by hash
. (Join-Path $repo 'tools\build\buildinfo.ps1')
$why = Test-FLBuildCurrent $repo 'mptest'
if ($why) { L "FAILED: the capture DLL is not current: $why"; exit 1 }

# ---- the source: never the maintainer's instances, never a proof copy; its real folder (a prepared install's junction resolved)
$src = (Resolve-Path -LiteralPath $Folder).Path.TrimEnd('\')
$it = Get-Item -LiteralPath $src
if ($it.LinkType -in 'Junction', 'SymbolicLink') { $src = (Resolve-Path -LiteralPath (@($it.Target)[0])).Path.TrimEnd('\') }
$instRoot = [IO.Path]::GetFullPath((Join-Path $repo 'Install\instances')).TrimEnd('\')
if ($src -match ('^' + [regex]::Escape($instRoot) + '\\([^\\]+)\\')) {
    $n = $Matches[1]
    if ($n -match '^proof_') { L "FAILED: $src is a proof copy itself"; exit 1 }
    try { Assert-FLNotOwnerInstance $n } catch { L "FAILED: $($_.Exception.Message)"; exit 1 }
}
if (-not (Test-Path -LiteralPath (Join-Path $src 'EXE\Freelancer.exe'))) { L "FAILED: no EXE\Freelancer.exe in $src"; exit 1 }
$mainSaves = Join-Path $repo 'Install\Freelancer HD Edition\SAVE\Accts\SinglePlayer'
foreach ($s in 'SaveC701.fl', 'SaveC706.fl') { if (-not (Test-Path -LiteralPath (Join-Path $mainSaves $s))) { L "FAILED: no scene save $mainSaves\$s"; exit 1 } }
. (Join-Path $PSScriptRoot 'prove_source.ps1')
function Get-SourceList { Get-FLProveSourceList $src }
$srcBefore = @(Get-SourceList)
L "flbench prove: $src, key $Key, sizes $($sizeList -join ' '), $Parallel game(s) at once; store $Store; the source: $($srcBefore.Count) files listed"

$copies = @(1..$Parallel | ForEach-Object { "proof_${Key}_$_" })
# -OnInstance <n> (a lane's run by hand, never flbench prove's: a lane's -Store is its own folder, never the shared store): the walks
# on that numbered instance of the same install instead of throw-away copies, one game at a time; the instance is kept (each walk
# puts its player files back byte for byte). The proof_<key>_<n> copies are shared by every checkout and are not touched.
if ($OnInstance) {
    if ($OnInstance -notmatch '^\d{1,3}$' -or [int]$OnInstance -in 41..44) { L "FAILED: -OnInstance takes a lane's numbered instance (not the gate pool 41-44): '$OnInstance'"; exit 1 }
    try { Assert-FLNotOwnerInstance $OnInstance } catch { L "FAILED: $($_.Exception.Message)"; exit 1 }
    $copies = @($OnInstance); $Parallel = 1
}
function Copy-Dir([string]$name) { Join-Path $instRoot $name }
function Remove-Copy([string]$name) {
    $d = Copy-Dir $name
    if ($name -cnotmatch '^proof_[0-9a-f]{16}_\d$' -or -not $d.StartsWith($instRoot + '\proof_')) { throw "not a proof copy: $d" }
    if (Test-Path -LiteralPath $d) { Remove-Item -LiteralPath $d -Recurse -Force }
}
$exit = 0
$results = [ordered]@{}
try {
    # ------------------------------------------------------------ 1. the copies
    foreach ($c in $copies) {
        if (@(Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$(Copy-Dir $c)\*" }).Count) { throw "a game runs from $(Copy-Dir $c)" }
        if ($OnInstance) {
            $dst = Join-Path (Copy-Dir $c) 'Freelancer HD Edition'
            if (-not (Test-Path -LiteralPath (Join-Path $dst 'EXE\Freelancer.exe'))) { throw "no instance $c at $dst (deploy.ps1 -Instance $c makes it)" }
            $save = Join-Path (Get-FLUserDataDir $dst) 'Accts\SinglePlayer'
            foreach ($s in 'SaveC701.fl', 'SaveC706.fl') { if (-not (Test-Path -LiteralPath (Join-Path $save $s))) { throw "instance $c has no scene save $save\$s" } }
            L "instance $c`: $dst (walked in place, one game at a time); $(Set-FLInstanceDisplay $c 'borderless')"
            continue
        }
        Remove-Copy $c
        $dst = Join-Path (Copy-Dir $c) 'Freelancer HD Edition'
        $t = Get-Date
        $null = & robocopy $src $dst /E /COPY:DAT /DCOPY:T /XJ /R:2 /W:1 /MT:16 /NFL /NDL /NJH /NJS /NP /XD (Join-Path $src 'SCREENSHOTS') (Join-Path $src 'EXE\logs')
        if ($LASTEXITCODE -ge 8) { throw "robocopy of $src to $dst failed (exit $LASTEXITCODE)" }
        $save = Join-Path (Get-FLUserDataDir $dst) 'Accts\SinglePlayer'
        if (-not $save.StartsWith($dst, [StringComparison]::OrdinalIgnoreCase)) { throw "the copy's saves would go to $save (outside the copy): its flplusplus.ini has no save_in_directory = true" }
        New-Item -ItemType Directory -Force $save | Out-Null
        foreach ($s in 'SaveC701.fl', 'SaveC706.fl') { Copy-Item -LiteralPath (Join-Path $mainSaves $s) (Join-Path $save $s) -Force }
        L "copy $c`: $dst ($([math]::Round(((Get-Date) - $t).TotalSeconds)) s); $(Set-FLInstanceDisplay $c 'borderless')"
    }

    # ------------------------------------------------------------ 2. the walks, at most $Parallel at once, each on a free copy
    $jobs = [Collections.Generic.Queue[object]]::new()
    foreach ($s in $sizeList) { foreach ($k in $walkList) { $jobs.Enqueue([pscustomobject]@{ size = $s; kind = $k; out = (Join-Path $Store "runs\${s}_$k$syncTag") }) } }
    $free = [Collections.Generic.Queue[string]]::new(); foreach ($c in $copies) { $free.Enqueue($c) }
    $running = @()
    # an install whose exe lets one game run at a time (vanilla 1.1's single-instance mutex; HD Edition's has no name): a walk
    # whose engine ended at its start while another game of the install ran is walked again alone, and the rest one at a time
    $maxRun = $Parallel
    while ($jobs.Count -or $running.Count) {
        while ($jobs.Count -and $free.Count -and $running.Count -lt $maxRun) {
            $j = $jobs.Dequeue(); $c = $free.Dequeue()
            if (Test-Path -LiteralPath $j.out) { Remove-Item -LiteralPath $j.out -Recurse -Force }
            New-Item -ItemType Directory -Force $j.out | Out-Null
            $scene = @{ flight = 'target_cruise'; fight = 'drainhit'; noshield = 'noshield'; hud2flight = 'target_cruise'; hud2fight = 'drainhit'
                       frontend0 = 'frontend'; windows0 = 'windows'; hud2frontend = 'frontend'; hud2windows = 'windows'; saves0 = 'saves'; hud2saves = 'saves'
                       newgame0 = 'newgame'; hud2newgame = 'newgame' }[$j.kind]
            $a = if ($scene) {
                @('-NoProfile', '-NonInteractive', '-File', (Join-Path $repo 'tools\bench\engine\e3_flight.ps1'), '-Instance', $c,
                  '-Hud', $(if ($j.kind -like 'hud2*') { 'hud2' } else { 'classic' }), '-Scenes', $scene, '-Size', $j.size, '-Out', $j.out, '-NoJudge', '-Capture')
            } else {
                @('-NoProfile', '-NonInteractive', '-File', (Join-Path $repo 'tools\bench\engine\e1_walk.ps1'), '-Instance', $c, '-Size', $j.size,
                  '-CaptureFrom', $Plan, '-Out', $j.out, '-NoJudge', '-HudStyle', $(if ($j.kind -eq 'docked0') { '0' } else { '2' })) +
                  @(if ($j.kind -eq 'hud2docked') { '-Hud2Pages' })
            }
            $q = @($a | ForEach-Object { if ($_ -match '\s') { '"' + $_ + '"' } else { $_ } })
            $p = Start-Process -FilePath $pw -ArgumentList $q -NoNewWindow -PassThru -RedirectStandardOutput (Join-Path $j.out 'stdout.txt') -RedirectStandardError (Join-Path $j.out 'stderr.txt')
            $running += [pscustomobject]@{ job = $j; copy = $c; proc = $p; t0 = Get-Date; beside = [bool]$running.Count }
            L "walk $($j.size) $($j.kind) on $c`: pid $($p.Id)"
        }
        Start-Sleep -Milliseconds 1000   # (child processes: their exit is the event; checked once a second)
        foreach ($r in @($running)) {
            $late = ((Get-Date) - $r.t0).TotalMinutes -gt $WalkLimitMin
            if (-not $r.proc.HasExited -and -not $late) { continue }
            if (-not $r.proc.HasExited) { Stop-Process -Id $r.proc.Id -Force -ErrorAction SilentlyContinue; $r.proc.WaitForExit(30000) | Out-Null; L "walk $($r.job.size) $($r.job.kind): STOPPED after $WalkLimitMin min" }
            $code = $r.proc.ExitCode
            $n = @(Get-ChildItem -LiteralPath (Join-Path $r.job.out 'capture') -Filter 'frame_*' -File -ErrorAction SilentlyContinue | Where-Object { $_.Extension -in '.bmp', '.png' } | ForEach-Object BaseName | Sort-Object -Unique).Count   # (.bmp as captured or .png as packed)
            $rl = Join-Path $r.job.out 'run.log'
            # (or the engine lived on with no device of its own: on vanilla some starts get the D3D8 device wrapped by
            # apphelp.dll, so the capture is refused at its first moment (eax=0xFFFFFFFF); seen beside another game and alone,
            # one game at a time too (27 Nov, hud2frontend 1280x800): walked again once, whatever ran beside it)
            $atStart = $code -ne 0 -and -not $n -and (Test-Path -LiteralPath $rl) -and (Select-String -LiteralPath $rl -Pattern 'the engine exited at its start|the capture refused \(eax=0xFFFFFFFF\)' -Quiet)
            if ($atStart -and -not $r.job.PSObject.Properties['again']) {
                $maxRun = 1
                $r.job | Add-Member again $true
                Move-Item -LiteralPath $r.job.out ($r.job.out + '_beside') -Force -ErrorAction SilentlyContinue
                $jobs.Enqueue($r.job)
                L "walk $($r.job.size) $($r.job.kind): the engine ended at its start or had no device of its own: walked again alone; one game at a time from now ($($r.job.out)_beside)"
                $running = @($running | Where-Object { $_ -ne $r })
                $free.Enqueue($r.copy)
                continue
            }
            $results["$($r.job.size) $($r.job.kind)"] = [pscustomobject]@{ size = $r.job.size; kind = $r.job.kind; out = $r.job.out; walk = $code; frames = $n; copy = $r.copy; proven = 0; judged = 0; notes = @(); leftPx = 0; leftOver = 0; leftFrames = 0; unjudgedFrames = 0; unjudgedNames = @() }
            # the walk's rules (e3 saves: the save lists' fit and end, rules.txt; a FAIL there fails the walk, so the cell): counted into its notes
            foreach ($rf in @(Get-ChildItem -LiteralPath $r.job.out -Filter 'rules.txt' -Recurse -File -ErrorAction SilentlyContinue | Where-Object { $_.FullName -notmatch '\\snap\\' })) {
                $rl2 = @(Get-Content -LiteralPath $rf.FullName)
                $results["$($r.job.size) $($r.job.kind)"].notes += "rules ($($rf.FullName.Substring($r.job.out.Length + 1))): $(@($rl2 -match '^ok ').Count) ok, $(@($rl2 -match '^FAIL').Count) FAIL, $(@($rl2 -match '^info').Count) info"
                foreach ($x in @($rl2 -match '^(FAIL|info)')) { $results["$($r.job.size) $($r.job.kind)"].notes += "  $x" }
            }
            L ("walk {0} {1}: exit {2}, {3} frames captured, {4:N0} s ({5})" -f $r.job.size, $r.job.kind, $code, $n, ((Get-Date) - $r.t0).TotalSeconds, (Join-Path $r.job.out 'run.log'))
            $running = @($running | Where-Object { $_ -ne $r })
            $free.Enqueue($r.copy)
        }
    }

    # ------------------------------------------------------------ 3. the judges (no game), at most -JudgeParallel at once
    $judging = @()
    $todo = [Collections.Generic.Queue[object]]::new(); foreach ($r in $results.Values) { if ($r.frames -gt 0 -and (Test-Path -LiteralPath (Join-Path $r.out 'captures.tsv'))) { $todo.Enqueue($r) } }
    while ($todo.Count -or $judging.Count) {
        while ($todo.Count -and $judging.Count -lt $JudgeParallel) {
            $r = $todo.Dequeue()
            $inst = Join-Path (Copy-Dir $r.copy) 'Freelancer HD Edition'
            $a = if ($r.kind -like 'hud2*') {
                @('-NoProfile', '-NonInteractive', '-File', (Join-Path $PSScriptRoot 'hud2_check.ps1'), '-Run', $r.out, '-Install', $inst, '-Out', (Join-Path $r.out 'check'))
            } else { @('-NoProfile', '-NonInteractive', '-File', (Join-Path $PSScriptRoot 'frame_check.ps1'), '-Run', $r.out, '-Install', $inst, '-Sheets', 'flagged') }
            if ($r.kind -like 'docked*') { $a += @('-Plan', $Plan) }
            if ($r.kind -eq 'hud2docked') { $a += '-Docked' }
            if ($r.kind -in 'hud2frontend', 'hud2windows', 'hud2saves', 'hud2newgame') { $a += '-Passes' }   # (the kit's passes: 326_ "HUD 2 MENUS")
            $q = @($a | ForEach-Object { if ($_ -match '\s') { '"' + $_ + '"' } else { $_ } })
            $p = Start-Process -FilePath $pw -ArgumentList $q -NoNewWindow -PassThru -RedirectStandardOutput (Join-Path $r.out 'judge_stdout.txt') -RedirectStandardError (Join-Path $r.out 'judge_stderr.txt')
            $judging += [pscustomobject]@{ r = $r; proc = $p; t0 = Get-Date }
            L "judge $($r.size) $($r.kind): pid $($p.Id)"
        }
        Start-Sleep -Milliseconds 1000
        foreach ($x in @($judging)) {
            if (-not $x.proc.HasExited) { continue }
            $r = $x.r
            $chk = Join-Path $r.out 'check\check.txt'
            $last = if (Test-Path -LiteralPath $chk) { (Get-Content -LiteralPath $chk | Where-Object { $_ -match '^frames \d+: ' } | Select-Object -Last 1) } else { '' }
            if ($last -match '^frames (\d+): (\d+) with every element proven') { $r.judged = [int]$Matches[1]; $r.proven = [int]$Matches[2] }
            else { $r.notes += "the judge wrote no summary (exit $($x.proc.ExitCode), $chk)" }
            # each frame not proven, with what is off (frame_compare.py's lines after its FRAME line)
            if (Test-Path -LiteralPath $chk) {
                $bad = $false
                foreach ($l in Get-Content -LiteralPath $chk) {
                    if ($l -match '^(---|frames \d+:)') { $bad = $false }
                    elseif ($l -match '^FRAME (.*?): \d+ elements, (\d+) not proven') {
                        $notProven = [int]$Matches[2]
                        $bad = $notProven -gt 0; if ($bad) { $r.notes += $l }
                        # the one exclusion's count (frame_compare.py LEAVE_OUT): the pixels left out, owed, and the frames
                        # not proven only by elements with no pixel left; summed per walk into the verdict
                        if ($l -match 'LEFT OUT \(owed, LEAVE_OUT\): \d+ draws \(.*?\), (\d+) px of \d+ elements, (\d+) of them off by more than 2; elements with no pixel left: (\d+)') {
                            $r.leftPx += [int]$Matches[1]; $r.leftOver += [int]$Matches[2]; if ([int]$Matches[1]) { $r.leftFrames++ }
                            if ([int]$Matches[3] -and [int]$Matches[3] -eq $notProven) { $r.unjudgedFrames++ }
                        }
                    }
                    elseif ($bad -and $l.Trim()) {
                        $r.notes += "  $($l.Trim())"
                        if ($l -match '^\s*NOT PROVEN (\S+): no pixel left to judge') { $r.unjudgedNames += $Matches[1] }
                    }
                    elseif ($r.kind -like 'hud2*' -and $l -match '^=== (\S+)') { $at = $Matches[1] }
                    elseif ($r.kind -like 'hud2*' -and $l -match '^RESOLVES .*NOT PROVEN|DIFFERS|NO RECORD|NO game|NOT COVERED|NO PASS|NOT JUDGED') { $r.notes += "  $at $($l.Trim())" }
                }
            }
            L ("judge {0} {1}: {2} of {3} frames proven ({4:N0} s)" -f $r.size, $r.kind, $r.proven, $r.judged, ((Get-Date) - $x.t0).TotalSeconds)
            $judging = @($judging | Where-Object { $_ -ne $x })
        }
    }
} catch { L "FAILED: $($_.Exception.Message) $($_.ScriptStackTrace)"; $exit = 1 } finally {
    foreach ($r in @($running)) { if (-not $r.proc.HasExited) { Stop-Process -Id $r.proc.Id -Force -ErrorAction SilentlyContinue } }
    foreach ($x in @($judging)) { if (-not $x.proc.HasExited) { Stop-Process -Id $x.proc.Id -Force -ErrorAction SilentlyContinue } }
    $games = @(Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $p = $_.Path; $copies | Where-Object { $p -like "$(Copy-Dir $_)\*" } })
    foreach ($g in $games) { Stop-Process -Id $g.Id -Force -ErrorAction SilentlyContinue; L "stopped a game left on a copy: pid $($g.Id)" }
    $srcAfter = @(Get-SourceList)
    $diff = @(Compare-FLProveSourceList $srcBefore $srcAfter)
    if ($diff.Count) { L "SOURCE CHANGED during the run ($($diff.Count) lines; not by this run's games, which ran on the copies): $(($diff | Select-Object -First 8) -join '; ')"; $exit = 1 }
    else { L "the source: unchanged ($($srcAfter.Count) files, size and time; EXE\ReShade.ini and ReShade2.ini by content)" }
    if (-not $Keep -and -not $OnInstance) { foreach ($c in $copies) { for ($t = 0; $t -lt 3; $t++) { try { Remove-Copy $c; break } catch { Start-Sleep -Seconds 5 } }; if (Test-Path -LiteralPath (Copy-Dir $c)) { L "copy $c could not be deleted: $(Copy-Dir $c)" } else { L "copy $c deleted" } } }
}

# ------------------------------------------------------------ 4. the verdict
$planTxt = Join-Path $Store 'plan.txt'
$card = if (Test-Path -LiteralPath $planTxt) { (Get-Content -LiteralPath $planTxt | Where-Object { $_ -match 'display adapter|chain' } | Select-Object -First 3 | ForEach-Object { $_.Trim() }) -join '; ' } else { '' }
$all = @($results.Values)
$every = $exit -eq 0 -and $all.Count -eq $walkList.Count * $sizeList.Count -and -not @($all | Where-Object { $_.walk -ne 0 -or $_.judged -eq 0 -or $_.proven -ne $_.judged -or $_.judged -ne $_.frames }).Count
$v = [Collections.Generic.List[string]]::new()
$v.Add($(if ($every) { 'PROVEN' } else { 'NOT PROVEN' }))
$v.Add("install $src; key $Key; $(Get-Date -Format 'yyyy-MM-dd HH:mm'); flbench prove (tools\bench\classic\prove_game.ps1), checkout $repo at $((git -C $repo rev-parse --short=8 HEAD).Trim())$(if ($OnInstance) { "; walked on instance $OnInstance (-OnInstance), not on throw-away copies" })")
$v.Add("renderer and card: $card")
$v.Add("judged: frame_check.ps1 per walk (the two-reference rule and the card's spread, frame_compare.py: no channel off by more than 2, at most 0.05 % of an element's pixels); LEFT OUT of each element's judged pixels for now, owed and counted per walk below: the pixels of the replayed draws of a class frame_compare.py's LEAVE_OUT names (each frame's FRAME line names them) (the maintainer, 4 Dec 2026: `"Leave them out for now, but this must be fixed - the bench must render everything`")")
if ($syncTag) { $v.Add("the game's frames taken with the back buffer resolved after every logged draw (FLVIBED_CLASSICREF_SYNC: runs\<size>_<walk>_sync)") }
foreach ($s in $sizeList) {
    foreach ($k in $walkList) {
        $r = $results["$s $k"]
        if (-not $r) { $v.Add("$s $k`: not walked"); continue }
        $v.Add(("{0} {1}: {2} of {3} frames proven (walk exit {4}, {5} captured){6}" -f $s, $k, $r.proven, $r.judged, $r.walk, $r.frames, $(if ($r.judged -and $r.proven -eq $r.judged -and $r.walk -eq 0) { ' PROVEN' } else { '' })))
        if ($r.kind -notlike 'hud2*') {
            $v.Add("    LEFT OUT, owed: $($r.leftPx) px under left-out draws in $($r.leftFrames) of $($r.judged) frames, $($r.leftOver) of them off by more than 2; " +
                   "frames not proven only by an element with no pixel left to judge: $($r.unjudgedFrames)$(if ($r.unjudgedFrames) { ' (' + (($r.unjudgedNames | Sort-Object -Unique) -join ', ') + ')' })")
        }
        foreach ($n in $r.notes | Select-Object -First 40) { $v.Add("    $n") }
    }
}
# (a run of some walks only writes its own verdict beside the whole set's: verdict_<walks>.txt, so the HUD's verdict stands)
$vName = if (($walkList -join ',') -eq 'flight,fight,noshield,docked0,docked,hud2flight,hud2fight,hud2docked') { "verdict$syncTag.txt" } else { "verdict_$($walkList -join '+')$syncTag.txt" }
[IO.File]::WriteAllLines((Join-Path $Store $vName), $v)
L "verdict: $($v[0]) -> $(Join-Path $Store $vName)"
if ($exit) { exit $exit }
exit $(if ($every) { 0 } else { 4 })
