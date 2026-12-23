# Self-test of tools\test\lane.ps1's path matching (no lane, no game, no registry touched): a lane's processes are matched by
# a path BOUNDARY, never by prefix. Written 13 Nov 2026 after `lane.ps1 remove fixes` was refused for the game of lane
# fixes3 (..\FLvibed-lane-fixes3 starts with ..\FLvibed-lane-fixes).
# How: two fake lane folders x and x3 in the temp folder; a copy of ping.exe runs from x3 with x3's path on its command
# line; lane.ps1's own functions (taken from its AST, the script itself is not run) must see it for x3 and not for x.
# Usage (PowerShell tool): tools\test\lane_selftest.ps1     exit 0 = PASS, 1 = FAIL.
$ErrorActionPreference = 'Stop'
Remove-Item Env:FLVIBED_STATE_DIR -ErrorAction SilentlyContinue   # (the throw-away environments' own .flvibed\, never the real local state)
$lane =Join-Path $PSScriptRoot 'lane.ps1'
$tokens = $null; $errors = $null
$ast = [Management.Automation.Language.Parser]::ParseFile($lane, [ref]$tokens, [ref]$errors)
if ($errors.Count) { Write-Host "FAIL: lane.ps1 does not parse: $($errors[0].Message)"; exit 1 }
$want = 'Get-UncheckedFixes', 'Get-Ancestors', 'Get-LaneProcesses', 'Test-InFolder', 'Test-CommandLineInFolder', 'Get-Marker', 'Test-BuildInput', 'Copy-MarkerToTip', 'Format-Holder', 'Test-ReaderProcess', 'Stop-Readers', 'Get-FileHolders', 'Remove-FreshCheck', 'Get-ReparsePoints', 'New-WalkOptions', 'Full', 'Resolve-KeepScratch', 'Test-TransientFile', 'Read-ReachOutput', 'Get-UnmappedRefusal', 'Read-ShortCheckLog', 'Test-Waiver', 'Test-EqualSwapDiff', 'GitIn', 'Test-RebaseEqual', 'Test-SameButHunkHeaders', 'Get-PatchKey', 'Find-CarriedMarker', 'Get-SnapHelper', 'Get-Snapshot', 'Get-MissingFiles', 'Get-BuildMutexName', 'Test-BuildRunning', 'Find-Waiver', 'Test-ShippedEqual', 'Get-ShippedPaths', 'Test-OwnMarker', 'Get-PathPatches', 'Save-WaiverRecord', 'Test-OutputEqual', 'Test-CompiledPath', 'Get-NetOutputs', 'Get-MaskedPeHash', 'Test-DllInput', 'Get-OwedRule', 'Get-OwedLedger', 'Get-OwedLock', 'Add-OwedLine', 'Remove-OwedLines', 'StateDir', 'Test-FeaturesFirst', 'Get-MarkerNeed', 'Get-VerifyPlan', 'Get-ProofPaths', 'Get-PathOverlap', 'Test-FileFree', 'Save-LaneCommits', 'Get-EsExe', 'Invoke-Es', 'Sync-EsIndex', 'Get-EsLists', 'Get-EsSnapshot', 'Get-TargetLists', 'Get-TreeBytes'
# (lane.ps1's unit-build lock list, a script variable Test-BuildRunning reads)
$ulAst = $ast.Find({ param($n) $n -is [Management.Automation.Language.AssignmentStatementAst] -and "$($n.Left)" -eq '$UnitLockTargets' }, $false)
if ($ulAst) { . ([scriptblock]::Create($ulAst.Extent.Text)) }
foreach ($fn in $ast.FindAll({ param($n) $n -is [Management.Automation.Language.FunctionDefinitionAst] }, $true)) {
    if ($want -contains $fn.Name) { . ([scriptblock]::Create($fn.Extent.Text)) }
}
$fails = 0
function Check([string]$what, [bool]$ok) { Write-Host ("  {0}  {1}" -f $(if ($ok) { 'ok  ' } else { 'FAIL' }), $what); if (-not $ok) { $script:fails++ } }

$base = Join-Path ([IO.Path]::GetTempPath()) ("lane_selftest_" + [Guid]::NewGuid().ToString('N').Substring(0, 8))
$x = Join-Path $base 'FLvibed-lane-x'; $x3 = Join-Path $base 'FLvibed-lane-x3'
$null = [IO.Directory]::CreateDirectory($x); $null = [IO.Directory]::CreateDirectory($x3)
$exe = Join-Path $x3 'ping.exe'
[IO.File]::Copy((Join-Path $env:SystemRoot 'System32\PING.EXE'), $exe)
$p = Start-Process -FilePath $exe -ArgumentList '-n 60 127.0.0.1' -WindowStyle Hidden -PassThru
try {
    $t = [Diagnostics.Stopwatch]::StartNew()
    while (-not (Get-CimInstance Win32_Process -Filter "ProcessId=$($p.Id)") -and $t.Elapsed.TotalSeconds -lt 10) { Start-Sleep -Milliseconds 100 }
    Write-Host "lane.ps1 path matching (process pid $($p.Id) runs from $x3):"
    $inX3 = @(Get-LaneProcesses $x3 | Where-Object { $_.ProcessId -eq $p.Id })
    $inX = @(Get-LaneProcesses $x | Where-Object { $_.ProcessId -eq $p.Id })
    Check 'lane x3 sees the process run from x3' ($inX3.Count -eq 1)
    Check 'lane x does NOT see the process run from x3 (prefix of its folder)' ($inX.Count -eq 0)
    if (Get-Command Test-InFolder -ErrorAction SilentlyContinue) {
        Check 'Test-InFolder: x3\a.exe is in x3' (Test-InFolder "$x3\a.exe" $x3)
        Check 'Test-InFolder: x3 itself is in x3' (Test-InFolder $x3 $x3)
        Check 'Test-InFolder: x3\a.exe is not in x' (-not (Test-InFolder "$x3\a.exe" $x))
        Check 'Test-InFolder: case-insensitive' (Test-InFolder "$($x.ToUpperInvariant())\B" $x)
        Check 'Resolve-KeepScratch: a relative path lands under the given root, not the caller folder' ((Resolve-KeepScratch 'scratch\kept' $x) -eq (Join-Path $x 'scratch\kept'))
        Check 'Resolve-KeepScratch: an absolute path stays' ((Resolve-KeepScratch "$x3\k\" $x) -eq "$x3\k")
        Check 'Test-CommandLineInFolder: "x\tools\a.ps1" -k' (Test-CommandLineInFolder "pwsh -File `"$x\tools\a.ps1`" -k" $x)
        Check 'Test-CommandLineInFolder: x at the end' (Test-CommandLineInFolder "git -C $x" $x)
        Check 'Test-CommandLineInFolder: "x" quoted' (Test-CommandLineInFolder "git -C `"$x`" status" $x)
        Check 'Test-CommandLineInFolder: not x3\...' (-not (Test-CommandLineInFolder "`"$x3\ping.exe`" -n 60" $x))
        Check 'Test-CommandLineInFolder: not x-old' (-not (Test-CommandLineInFolder "cmd /c dir `"$x-old`"" $x))
        Check 'Test-CommandLineInFolder: x3 seen after an x-prefixed miss' (Test-CommandLineInFolder "a ${x3}b b `"$x3\c`"" $x3)
    } else { Check 'lane.ps1 defines Test-InFolder and Test-CommandLineInFolder' $false }
    # a sync that brings in no build input keeps the verify marker (14 Nov 2026)
    Write-Host 'lane.ps1 marker kept over a sync with no build input:'
    if ((Get-Command Test-BuildInput -ErrorAction SilentlyContinue) -and (Get-Command Copy-MarkerToTip -ErrorAction SilentlyContinue)) {
        foreach ($f in 'tools/test/README.md', 'docs\game\missions\M01.md', 'CHANGELOG.md', 'tests/game/base_pages.ps1', 'tools/test/nets.ps1', 'tools/ai/hooks/a.py', 'docs/STATE.md') {
            Check "not a build input: $f" (-not (Test-BuildInput $f))
        }
        foreach ($f in 'core/flvibed.cpp', 'modules/hud/src/a.h', 'tests/unit/hud_test.cpp', 'tools/build/buildlock.ps1', 'tools/test/lane.ps1', 'tools/test/module_lint.py', 'tools/test/hud_zones.tsv', 'docs/module_map.tsv', 'build.cmd', 'tools/setup/x.ps1') {
            Check "a build input: $f" (Test-BuildInput $f)
        }
        $wt = Join-Path $base 'wt'; $null = [IO.Directory]::CreateDirectory((Join-Path $wt '.lane\verified'))
        $old = 'a' * 40; $new = 'b' * 40; $tip = 'c' * 40
        $m = [ordered]@{ lane = 'x'; commit = $old; main = 'd' * 40; ok = $true; checks = @([ordered]@{ name = 'unit'; ran_by = 'lane.ps1'; exit = 0 }) }
        [IO.File]::WriteAllText((Get-Marker $wt $old), ($m | ConvertTo-Json -Depth 5))
        $r = Copy-MarkerToTip $wt $old $new $tip @('docs/A.md', 'tests/game/x.ps1')
        Check 'docs and net scripts only: a message is returned' ([bool]$r)
        $nm = if (Test-Path (Get-Marker $wt $new)) { Get-Content (Get-Marker $wt $new) -Raw | ConvertFrom-Json } else { $null }
        Check 'the new marker names the new tip, main, the old tip, and keeps the checks' ($nm -and $nm.commit -eq $new -and $nm.main -eq $tip -and $nm.carried_from -eq $old -and $nm.ok -and $nm.checks[0].name -eq 'unit')
        $r2 = Copy-MarkerToTip $wt $old ('e' * 40) $tip @('docs/A.md', 'core/x.cpp')
        Check 'a build input brought in: no marker, no message' (-not $r2 -and -not (Test-Path (Get-Marker $wt ('e' * 40))))
        $r3 = Copy-MarkerToTip $wt ('f' * 40) ('1' * 40) $tip @('docs/A.md')
        Check 'an unverified old tip: nothing carried' (-not $r3 -and -not (Test-Path (Get-Marker $wt ('1' * 40))))
    } else { Check 'lane.ps1 defines Test-BuildInput and Copy-MarkerToTip' $false }
    # holders and -KillReaders (unit 152B, 17 Nov 2026): a tail.exe on a file of the lane is named and ended, a ping is not
    Write-Host 'lane.ps1 holders and readers:'
    $fh = Get-Command Get-FileHolders, Stop-Readers, Test-ReaderProcess, Format-Holder -ErrorAction SilentlyContinue
    if (@($fh).Count -eq 4) {
        $log = Join-Path $x 'scratch.log'; [IO.File]::WriteAllText($log, "line`n")
        $tailExe = @("$env:ProgramFiles\Git\usr\bin\tail.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
        if ($tailExe) {
            $tp = Start-Process -FilePath $tailExe -ArgumentList @('-f', "`"$log`"") -WindowStyle Hidden -PassThru
            $tw = [Diagnostics.Stopwatch]::StartNew()
            while (-not (Get-CimInstance Win32_Process -Filter "ProcessId=$($tp.Id)") -and $tw.Elapsed.TotalSeconds -lt 10) { Start-Sleep -Milliseconds 100 }
            $tproc = Get-CimInstance Win32_Process -Filter "ProcessId=$($tp.Id)"
            Check 'Test-ReaderProcess: tail.exe is a reader' (Test-ReaderProcess $tproc)
            Check 'Format-Holder names pid and the command line' ((Format-Holder $tproc) -match "pid $($tp.Id): .*scratch\.log")
            $hs = @(Get-FileHolders @($log))
            Check 'Get-FileHolders finds the tail holding the file (Restart Manager)' (@($hs | Where-Object { $_.ProcessId -eq $tp.Id }).Count -eq 1)
            $pproc = Get-CimInstance Win32_Process -Filter "ProcessId=$($p.Id)"
            Check 'Test-ReaderProcess: a ping copy is not a reader' (-not (Test-ReaderProcess $pproc))
            $ended = @(Stop-Readers @($pproc, $tproc))
            Check 'Stop-Readers ends the tail only' ($ended.Count -eq 1 -and $ended[0] -match "pid $($tp.Id)" -and $tp.WaitForExit(5000) -and -not $p.HasExited)
        } else { Write-Host '  (no Git tail.exe here: reader checks skipped)' }
        $fake = [pscustomobject]@{ Name = 'java.exe'; ProcessId = 1; CommandLine = 'java -jar ghidra.jar'; ExecutablePath = 'C:\ghidra\jre\bin\java.exe' }
        Check 'Test-ReaderProcess: never Ghidra / java' (-not (Test-ReaderProcess $fake))
        $fake2 = [pscustomobject]@{ Name = 'tail.exe'; ProcessId = 2; CommandLine = 'tail -f C:\RPCS3\log.txt'; ExecutablePath = 'C:\RPCS3\tail.exe' }
        Check 'Test-ReaderProcess: never anything of RPCS3' (-not (Test-ReaderProcess $fake2))
        $fake3 = [pscustomobject]@{ Name = 'pwsh.exe'; ProcessId = 3; CommandLine = 'pwsh -Command Get-Content x.log -Wait -Tail 5'; ExecutablePath = 'C:\p\pwsh.exe' }
        Check 'Test-ReaderProcess: a Get-Content -Wait shell is a reader' (Test-ReaderProcess $fake3)
    } else { Check 'lane.ps1 defines the holder functions' $false }
    # the fresh check's removal (audit 172_ idea 2): junctions out first, the target untouched, a foreign folder refused
    Write-Host 'lane.ps1 fresh check removal:'
    if (Get-Command Remove-FreshCheck -ErrorAction SilentlyContinue) {
        $fr = Join-Path $x '.lane\fresh_abcdef12'; $tgt = Join-Path $base 'shared_target'
        $null = [IO.Directory]::CreateDirectory((Join-Path $fr 'research')); $null = [IO.Directory]::CreateDirectory($tgt)
        [IO.File]::WriteAllText((Join-Path $tgt 'keep.txt'), 'x')
        $null = New-Item -ItemType Junction -Path (Join-Path $fr 'research\tools') -Target $tgt
        $ro = Join-Path $fr '.git\objects'; $null = [IO.Directory]::CreateDirectory($ro)
        [IO.File]::WriteAllText((Join-Path $ro 'ro.pack'), 'x'); [IO.File]::SetAttributes((Join-Path $ro 'ro.pack'), [IO.FileAttributes]::ReadOnly)
        Remove-FreshCheck $fr $x
        Check 'Remove-FreshCheck: the folder is gone (read-only git files too)' (-not (Test-Path -LiteralPath $fr))
        Check 'Remove-FreshCheck: the junction target is untouched' (Test-Path -LiteralPath (Join-Path $tgt 'keep.txt'))
        $other = Join-Path $x 'scratch\fresh_abcdef12'; $null = [IO.Directory]::CreateDirectory($other)
        $refused = try { Remove-FreshCheck $other $x; $false } catch { $true }
        Check 'Remove-FreshCheck: refuses a folder outside .lane' ($refused -and (Test-Path -LiteralPath $other))
        $other2 = Join-Path $x '.lane\verified'; $null = [IO.Directory]::CreateDirectory($other2)
        $refused2 = try { Remove-FreshCheck $other2 $x; $false } catch { $true }
        Check 'Remove-FreshCheck: refuses a .lane folder not named fresh_<sha>' ($refused2 -and (Test-Path -LiteralPath $other2))
    } else { Check 'lane.ps1 defines Remove-FreshCheck' $false }
    # the verifier's change list and the backlog check have selftests of their own (python); the verb is wired
    Write-Host 'lane.ps1 changes verb and its python tools:'
    $src0 = Get-Content -LiteralPath $lane -Raw
    Check "lane.ps1 dispatches 'changes' to Show-Changes" ($src0 -match "'changes'\s*\{\s*Show-Changes\s*\}")
    $venvPy = Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'research\tools\ocr\.venv\Scripts\python.exe'
    if (Test-Path -LiteralPath $venvPy) {
        foreach ($t in @('changes.py')) {
            $o = @(& $venvPy -I (Join-Path $PSScriptRoot $t) --selftest 2>&1)
            Check "$t --selftest passes" ($LASTEXITCODE -eq 0 -and "$($o[-1])" -eq 'PASS')
        }
    } else { Write-Host '  (no python venv here: the python selftests are skipped)' }
    # the instance named in the brief and in status (text only)
    Write-Host 'lane.ps1 instance line:'
    $src = Get-Content -LiteralPath $lane -Raw
    Check 'Write-Usage prints "INSTANCE n: use only -Instance n"' ($src -match 'INSTANCE \$\{inst\}: use only -Instance \$inst')
    Check 'status prints INSTANCE n (use only -Instance n)' ($src -match 'INSTANCE \$\(\$L\.Reg\.instance\) \(use only -Instance')

    Write-Host 'Assert-Instance (the instances a lane may reserve; 19 Nov 2026: never the maintainer''s 1 / 2 / 3 / 6 / 7 / 22 / v11nightly):'
    $neverAst = $ast.Find({ param($n) $n -is [Management.Automation.Language.AssignmentStatementAst] -and $n.Left.Extent.Text -eq '$NeverInstances' }, $true)
    $assertAst = $ast.Find({ param($n) $n -is [Management.Automation.Language.FunctionDefinitionAst] -and $n.Name -eq 'Assert-Instance' }, $true)
    if ($neverAst -and $assertAst) {
        . ([scriptblock]::Create($neverAst.Extent.Text))
        function Fail([string]$s) { throw "REFUSED: $s" }          # (lane.ps1's Fail exits the script)
        . (Join-Path $PSScriptRoot 'gatepool.ps1')                 # (Assert-Instance refuses the pool's instances: Get-FLGatePoolName)
        . ([scriptblock]::Create($assertAst.Extent.Text))
        function Refused([string]$n) { try { Assert-Instance $n; '' } catch { "$($_.Exception.Message)" } }
        foreach ($n in '1', '2', '3', '6', '06', '7', '22', 'v11nightly') { Check "refused: lane instance '$n'" ((Refused $n) -match 'never to be used') }
        foreach ($n in '4', '9', '21') { Check "ok: lane instance $n" ((Refused $n) -eq '') }
    } else { Check 'lane.ps1 defines $NeverInstances and Assert-Instance' $false }

    Write-Host 'verify advisory "fix commits without a test change":'
    if (Get-Command Get-UncheckedFixes -ErrorAction SilentlyContinue) {
        $cs = @(
            @{ Id = 'a1'; Message = 'HUD 2: fix the map cursor (issue 91)'; Files = @('modules/hud/src/hud2_map.cpp') },
            @{ Id = 'b2'; Message = 'Fix the cursor'; Files = @('modules/hud/src/hud2_map.cpp', 'tests/hud2_test.cpp') },
            @{ Id = 'c3'; Message = "Fix the cursor`n`nNo-check: needs a real mouse"; Files = @('core/host/input.cpp') },
            @{ Id = 'd4'; Message = 'docs: fix a typo'; Files = @('docs/TESTING.md') },
            @{ Id = 'e5'; Message = 'HUD 2: new strip'; Files = @('modules/hud/src/strip.cpp') },
            @{ Id = 'f6'; Message = 'route: #96 arrival'; Files = @('core/game/route.h') }
        )
        $got = @(Get-UncheckedFixes $cs)
        Check 'names a C++ fix with no tests\ file (a1, f6), not one with a test, a No-check line, docs only or no fix word' (($got -join ',') -eq 'a1,f6')
    } else { Check 'lane.ps1 defines Get-UncheckedFixes' $false }

    Write-Host 'the lean checks (27 Nov 2026): what verify builds, the proof-pair hint, merge''s disjoint test:'
    if ((Get-Command Get-VerifyPlan -ErrorAction SilentlyContinue) -and (Get-Command Get-ProofPaths -ErrorAction SilentlyContinue) -and (Get-Command Get-PathOverlap -ErrorAction SilentlyContinue)) {
        $vp = Get-VerifyPlan @('docs/design/hud2.md', 'tools/test/README.md', 'tests/game/nn_pages.ps1')
        Check 'documents and test scripts only: nothing built, no unit tests' (-not $vp.Unit -and -not $vp.Release -and -not $vp.Bench)
        $vp = Get-VerifyPlan @('modules/controller/src/wave_synth.h')
        Check 'a module source: unit tests, the release DLL and the bench (its reach holds bench_level1)' ($vp.Unit -and $vp.Release -and $vp.Bench)
        $vp = Get-VerifyPlan @('modules/hud/src/hud2_parts.cpp')
        Check 'a HUD 2 source: unit tests, release and bench' ($vp.Unit -and $vp.Release -and $vp.Bench)
        $vp = Get-VerifyPlan @('tools/bench/sweep.cpp', 'tests/unit/bench/x_test.cpp')
        Check 'bench only: unit tests and the bench, no release DLL' ($vp.Unit -and -not $vp.Release -and $vp.Bench)
        $vp = Get-VerifyPlan @('tests/unit/fixtures/hud2core/fight.txt')
        Check 'a stored flight HUD model: the unit tests and the bench (the decisions judge it)' ($vp.Unit -and -not $vp.Release -and $vp.Bench)
        $vp = Get-VerifyPlan @('tests/unit/flhash_test.cpp')
        Check 'a unit test only: the unit tests alone' ($vp.Unit -and -not $vp.Release -and -not $vp.Bench)
        $vp = Get-VerifyPlan @('tools/build/buildlock.ps1')
        Check 'the build tools: everything (fails closed)' ($vp.Unit -and $vp.Release -and $vp.Bench)
        $vp = Get-VerifyPlan @('docs/data/legs_reference.tsv')
        Check 'a data table (unsure): unit tests and the release DLL (fails closed)' ($vp.Unit -and $vp.Release)
        Check 'proof pair: the kit''s device layer, the font raster, the bench''s drawers, the capture' ((@(Get-ProofPaths @('core/ui/hud2_kit_d3d8.cpp', 'core/game/fontraster.cpp', 'tools/bench/classic/drawer8.cpp', 'tools/test/mptest/flmptest_classicref.h')).Count -eq 4))
        Check 'proof pair: not for the kit''s portable core, a page, a document' (-not @(Get-ProofPaths @('core/ui/hud2_kit.cpp', 'modules/hud/src/pages/x.cpp', 'docs/game/rendering.md')).Count)
        Check 'overlap: none for disjoint lists; a shared file (case and slashes ignored) named' (-not @(Get-PathOverlap @('core/a.cpp') @('docs/b.md')).Count -and (@(Get-PathOverlap @('Core/A.cpp', 'x.md') @('core\a.cpp')) -join ',') -eq 'core\a.cpp')
        $mergeAst2 = $ast.Find({ param($n) $n -is [Management.Automation.Language.FunctionDefinitionAst] -and $n.Name -eq 'Merge-Lane' }, $true)
        Check 'merge tries the disjoint rebase only when main is not an ancestor of the tip' ($mergeAst2 -and $mergeAst2.Extent.Text -match '(?s)merge-base --is-ancestor \$MainBranch \$tip\s+if \(\$script:GitCode\) \{.*Invoke-DisjointRebase')
    } else { Check 'lane.ps1 defines Get-VerifyPlan, Get-ProofPaths and Get-PathOverlap' $false }

    Write-Host 'remove: files other tests delete themselves are not counted against the link removal (22 Nov 2026):'
    if (Get-Command Test-TransientFile -ErrorAction SilentlyContinue) {
        $m = 'C:\x\FLvibed'
        $yes = "$m\Install\instances\41\Freelancer HD Edition\EXE\grab\f000123.bmp", "$m\research\experience\shots\2026-11-22_010203\20261122_010205.jpg", "$m\research\experience\shots\sampler24.stop"
        $no = "$m\Install\instances\41\Freelancer HD Edition\EXE\grab\times.txt", "$m\Install\instances\41\Freelancer HD Edition\EXE\FLvibed.ini", "$m\Install\Freelancer HD Edition\EXE\grab\f000123.bmp.keep",
              "$m\Install\instances\41\Freelancer HD Edition\SAVE\SaveC706.fl", "$m\research\experience\runs\pad_page_moves\a.jpg", "$m\research\saves\x.fl", "$m\Install\Freelancer HD Edition\EXE\Freelancer.exe"
        Check "transient: the grabber's EXE\grab\f*.bmp of an instance, the sampler's shots\ frames and stop file" (@($yes | Where-Object { Test-TransientFile $_ }).Count -eq $yes.Count)
        Check 'not transient: grab\times.txt, an instance''s ini or save, run evidence, saves, the install''s own files' (-not @($no | Where-Object { Test-TransientFile $_ }).Count)
        $src = Get-Content -LiteralPath $lane -Raw
        Check 'remove counts only the files Test-TransientFile does not name (and still names both kinds)' ($src -match '\$real = @\(\$missing \| Where-Object \{ -not \(Test-TransientFile' -and $src -match '\$lost \+= \$real\.Count' -and $src -match 'if \(\$lost -gt 20 -or')
    } else { Check 'lane.ps1 defines Test-TransientFile' $false }

    # the interim merge rule (tools\test\README.md section 3, 22 Nov 2026): point 4, an unmapped path stops merge and train (it was
    # the full gate); point 2, the subject nets at 1280x800 only (the map's VerifySwap); point 5, verify runs no net
    # the merge gate of 3 Dec 2026 (the maintainer: "Build + bench, nets batched"): the missing subject game nets are owed (ledger rows
    # written before main moves), the missing game-free (bench) nets still refuse; no flag or DLL-input condition any more
    Write-Host 'the merge gate of 3 Dec 2026 (bench nets at merge, game nets owed):'
    if (Get-Command Get-OwedRule -ErrorAction SilentlyContinue) {
        $r = Get-OwedRule @('nn_pages', 'info_compare')
        Check 'only game nets missing: all owed, nothing left to refuse' ($r -and ($r.Owed -join ',') -eq 'nn_pages,info_compare' -and -not @($r.Rest).Count)
        $r = Get-OwedRule @('nn_pages', 'bench_level1')
        Check 'a bench net missing too: both owed (4 Dec 2026), nothing left to refuse' ($r -and ($r.Owed -join ',') -eq 'nn_pages,bench_level1' -and -not @($r.Rest).Count)
        Check 'nothing missing: the rule does not apply' ($null -eq (Get-OwedRule @()))
        $r = Get-OwedRule @('bench_level1')
        Check 'only a bench net missing: owed, not refused' ($r -and ($r.Owed -join ',') -eq 'bench_level1' -and -not @($r.Rest).Count)
        $src0 = Get-Content -LiteralPath $lane -Raw
        Check 'merge and the train write the owed rows (Add-OwedLine) BEFORE main moves, and take them back when it fails' (([regex]::Matches($src0, 'Add-OwedLine \$')).Count -eq 2 -and $src0 -match '(?s)Add-OwedLine \$Name.*merge --ff-only --quiet \$tip.*Remove-OwedLines \$tip' -and $src0 -match '(?s)Add-OwedLine \$l\.Name.*merge --ff-only --quiet \$tip.*Remove-OwedLines \$a')
        # the ledger itself, in a throw-away state folder: one row per net, the merge's base kept; the take-back removes that commit's rows only
        $ost = Join-Path ([IO.Path]::GetTempPath()) ("lane_selftest_owed_" + [Guid]::NewGuid().ToString('N').Substring(0, 8)); $null = [IO.Directory]::CreateDirectory($ost)
        $env:FLVIBED_STATE_DIR = $ost
        try {
            Add-OwedLine 'la' ('1' * 40) ('0' * 40) @('nn_pages', 'info_compare'); Add-OwedLine 'lb' ('2' * 40) ('1' * 40) @('nn_pages')
            $rows = @([IO.File]::ReadAllLines((Get-OwedLedger)))
            Check 'the ledger: a header, one row per owed net (time, lane, commit, base, net)' ($rows.Count -eq 4 -and $rows[0] -eq "time`tlane`tcommit`tbase`tnet" -and ((($rows[1] -split "`t")[1..4]) -join ',') -eq "la,$('1' * 40),$('0' * 40),nn_pages")
            Remove-OwedLines ('1' * 40); $rows = @([IO.File]::ReadAllLines((Get-OwedLedger)))
            Check 'the take-back removes the failed merge''s rows only' ($rows.Count -eq 2 -and $rows[1] -match "`tlb`t")
            Check 'the ledger is in the state folder (nets_owed.tsv)' ((Get-OwedLedger) -eq (Join-Path $ost 'nets_owed.tsv'))
        } finally { Remove-Item Env:FLVIBED_STATE_DIR -ErrorAction SilentlyContinue; [IO.Directory]::Delete($ost, $true) }
        Check 'Test-DllInput: core / modules src / build.cmd / tools\build\sdl3 yes; modules docs, tools, tests no' ((Test-DllInput 'core/a.h') -and (Test-DllInput 'modules/hud/src/a.cpp') -and (Test-DllInput 'build.cmd') -and (Test-DllInput 'tools/build/sdl3/x') -and -not (Test-DllInput 'modules/hud/docs/a.md') -and -not (Test-DllInput 'tools/test/deploy.ps1') -and -not (Test-DllInput 'tests/a_test.cpp'))
        $mergeAst = $ast.Find({ param($n) $n -is [Management.Automation.Language.FunctionDefinitionAst] -and $n.Name -eq 'Merge-Lane' }, $true)
        $mt = if ($mergeAst) { $mergeAst.Extent.Text } else { '' }
        Check 'merge applies the rule before any waiver, never under -Wide, and writes its record first' ($mt -match '(?s)Get-OwedRule.*Find-Waiver' -and $mt -match "the merge gate of 3 Dec 2026" -and $mt -match '-not \$Wide -and \$cov\.Missing\.Count' -and $mt -match '-BenchOnly')
    } else { Check 'Get-OwedRule is in lane.ps1' $false }
    Write-Host 'the interim merge rule (an unmapped path stops the merge; the subject pages at 1280x800; verify runs no net):'
    if ((Get-Command Read-ReachOutput -ErrorAction SilentlyContinue) -and (Get-Command Get-UnmappedRefusal -ErrorAction SilentlyContinue)) {
        $ok = @('[06:00:00] REACH WIDE: unit_tests', '[06:00:00] REACH VERIFY: unit_tests, analyze', '[06:00:00] REACH UNMAPPED: none')
        $r = Read-ReachOutput $ok 0 'REACH VERIFY'
        Check 'Read-ReachOutput: the set, no unmapped path' (-not $r.Error -and ($r.Set -join ',') -eq 'analyze,unit_tests' -and -not $r.Unmapped.Count)
        $r = Read-ReachOutput @('[06:00:00] REACH VERIFY: unit_tests', '[06:00:00] REACH UNMAPPED: newdir/a.cpp, newdir/b.h') 0 'REACH VERIFY'
        Check 'Read-ReachOutput: two unmapped paths' (-not $r.Error -and ($r.Unmapped -join ',') -eq 'newdir/a.cpp,newdir/b.h')
        Check 'Read-ReachOutput: no UNMAPPED line = an error (fails closed)' ((Read-ReachOutput @('[06:00:00] REACH VERIFY: unit_tests') 0 'REACH VERIFY').Error -match 'no REACH UNMAPPED line')
        Check 'Read-ReachOutput: a non-zero exit = an error' ((Read-ReachOutput $ok 1 'REACH VERIFY').Error -match 'exit 1')
        Check 'Get-UnmappedRefusal: nothing unmapped = no refusal' ((Get-UnmappedRefusal 'x' @()) -eq '')
        Check 'Get-UnmappedRefusal: an unmapped path = a refusal naming it and the map' ((Get-UnmappedRefusal 'x' @('newdir/a.cpp')) -match 'newdir/a\.cpp.*nets_reach\.psd1')
        $src = Get-Content -LiteralPath $lane -Raw
        Check 'merge refuses an unmapped path (before the nets), train both ways (-Wide and not)' (([regex]::Matches($src, 'Get-UnmappedRefusal \$Name \$cov\.Unmapped; if \(\$um\) \{ Fail \$um \}')).Count -eq 1 -and ([regex]::Matches($src, 'Get-UnmappedRefusal \$n \$cov\.Unmapped; if \(\$um\) \{ Fail "\$um; no train" \}')).Count -eq 2)
        $verifyAst = $ast.Find({ param($n) $n -is [Management.Automation.Language.FunctionDefinitionAst] -and $n.Name -eq 'Test-Lane' }, $true)
        Check 'verify (Test-Lane) runs no net (nets.ps1 is not called from it)' ($verifyAst -and $verifyAst.Extent.Text -notmatch 'nets\.ps1')
        Check 'verify runs the clock and wait lints and the decisions; what a marker must hold stands in Get-MarkerNeed alone: merge, train, a carried marker, a shipped-equal tip''s own marker read it' ($verifyAst -and $verifyAst.Extent.Text -match "name = 'clock_lint'" -and $verifyAst.Extent.Text -match "name = 'wait_lint'" -and $verifyAst.Extent.Text -match "(?s)\`$out = @\(& \(Join-Path \`$Here 'tests\\game\\bench_decisions\.ps1'\) -Root \`$L\.Path\)\s+& \`$note 'decisions' \`$LASTEXITCODE " -and ([regex]::Matches($src, "'module_lint', 'clock_lint', 'wait_lint'")).Count -eq 1 -and ([regex]::Matches($src, '@\(Get-MarkerNeed')).Count -eq 4)
        Check 'Get-MarkerNeed: the decisions and the lints in both modes; the unit tests, or features first the bench' (((Get-MarkerNeed $false) -join ',') -eq 'unit,release,decisions,module_lint,clock_lint,wait_lint' -and ((Get-MarkerNeed $true) -join ',') -eq 'release,bench,decisions,module_lint,clock_lint,wait_lint')
        # (other programs in the bench's place, the last exit code 0 before each: only exit 0 with the line of the scenes judged passes)
        $decisionsPs = Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'tests\game\bench_decisions.ps1'
        $cmdExe = Join-Path $env:SystemRoot 'System32\cmd.exe'; $notExe = Join-Path $base 'no_program.exe'; [IO.File]::WriteAllText($notExe, 'no program')
        $dr = foreach ($q in @($cmdExe, 'echo decisions: 26 scenes judged in 52 frames, 9.0 s'), @($cmdExe, 'echo decisions: 0 scenes judged in 0 frames, 0.0 s'), @($cmdExe, 'echo calm 1920x1080: ok'),
                              @($cmdExe, 'echo decisions: 26 scenes judged in 52 frames, 9.0 s& exit 5'), @((Join-Path $base 'gone.exe'), 'x'), @($notExe, 'x')) {
            $global:LASTEXITCODE = 0; $null = & $decisionsPs -Exe $q[0] -Arguments '/c', $q[1]; $LASTEXITCODE
        }
        Check 'the decisions pass only with exit 0 and their closing line: no scene, no line, no program, one that does not start = 97; its own failure = its code' (($dr -join ',') -eq '0,97,97,5,97,97')
        Check 'verify runs no fresh clone (the lean checks, 27 Nov 2026), and no marker check needs one' ($verifyAst -and $verifyAst.Extent.Text -notmatch 'FreshCheck' -and $src -notmatch "'unit', 'fresh', 'release', 'module_lint'")
        # end to end on the real map, by -Files (no git, no game): what merge reads from nets.ps1 -Reach
        $netsPs = Join-Path $PSScriptRoot 'nets.ps1'; $root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent; $pw = (Get-Process -Id $PID).Path
        function ReachOf([string]$files, [switch]$Plan) {
            $a = @('-NoProfile', '-NonInteractive', '-File', $netsPs, '-Lane', $root, '-Changed', '-Files', $files, '-Verify', '-Out', (Join-Path $base 'reach.log')) + $(if ($Plan) { @('-Plan', '-NoLooseCheck') } else { @('-Reach') })
            $o = @(& $pw @a 2>&1 | ForEach-Object { "$_" }); [pscustomobject]@{ Out = $o; Code = $LASTEXITCODE }
        }
        $q = ReachOf 'brand_new_folder/x.cpp'
        $r = Read-ReachOutput $q.Out $q.Code 'REACH VERIFY'
        Check 'nets.ps1 -Reach: an unmapped path is named, and merge would refuse it' (-not $r.Error -and ($r.Unmapped -join ',') -eq 'brand_new_folder/x.cpp' -and (Get-UnmappedRefusal 'x' $r.Unmapped))
        $q = ReachOf 'brand_new_folder/x.cpp' -Plan
        Check 'nets.ps1 -Changed -Verify: an unmapped path is a STOP (exit 1), not the full gate' ($q.Code -eq 1 -and ($q.Out -join "`n") -match 'STOP: unmapped path' -and ($q.Out -join "`n") -cnotmatch 'FULL GATE')
        $q = ReachOf 'modules/hud/src/uiskin.cpp'
        $r = Read-ReachOutput $q.Out $q.Code 'REACH VERIFY'
        Check 'nets.ps1 -Reach -Verify: HUD 2''s skin judges the pages at 1280x800 (base_hd), not at 4K (base_4k)' (-not $r.Error -and $r.Set -contains 'base_hd' -and $r.Set -notcontains 'base_4k' -and -not $r.Unmapped.Count)
        $q = ReachOf 'docs/TESTING.md'
        $r = Read-ReachOutput $q.Out $q.Code 'REACH VERIFY'
        Check 'nets.ps1 -Reach: a document reaches no net and is mapped' (-not $r.Error -and -not $r.Set.Count -and -not $r.Unmapped.Count)
        $q = ReachOf 'tools/bench/sweep.cpp'
        $r = Read-ReachOutput $q.Out $q.Code 'REACH VERIFY'
        Check 'nets.ps1 -Reach -Verify: the lean checks leave out the unit tests, the sanitizers and /analyze (NotPerChange); the bench net stays' (-not $r.Error -and ($r.Set -join ',') -eq 'bench_level1')
    } else { Check 'lane.ps1 defines Read-ReachOutput and Get-UnmappedRefusal' $false }

    # the waiver (tools\test\README.md section 3 point 7, 22 Nov 2026): missing subject nets of a provably inert change, a short check instead
    Write-Host 'the waiver (point 7: missing subject nets of an inert change; a short check that passed instead):'
    if ((Get-Command Read-ShortCheckLog -ErrorAction SilentlyContinue) -and (Get-Command Test-Waiver -ErrorAction SilentlyContinue)) {
        $tipA = 'a' * 40; $tipB = 'b' * 40; $tipC = 'c' * 40
        $good = @('[07:36:11] RUN: tests\game\info_compare.ps1 -Instance 14 ;; tests\game\pad_page_moves.ps1 -Instance 14',
                  '[07:36:12] PREFLIGHT ok (0.3 s): tree clean at aaaaaaaa; release build aaaaaaaa = HEAD''s build inputs; reach map x',
                  '[07:36:12] START tests\game\info_compare.ps1 -Instance 14', '[07:41:00] END   tests\game\info_compare.ps1 -Instance 14  exit=0  4.8 min',
                  '[07:41:01] START tests\game\pad_page_moves.ps1 -Instance 14', '[07:42:00] END   tests\game\pad_page_moves.ps1 -Instance 14  exit=0  1.0 min',
                  '[07:42:00] NETS DONE: 2 ran, 0 with a non-zero exit or missing; log x')
        $r = Read-ShortCheckLog $good
        Check 'Read-ShortCheckLog: a passing run, its commit and its nets' (-not $r.Error -and $r.Commit8 -eq 'aaaaaaaa' -and $r.Ran -eq 2 -and $r.Starts.Count -eq 2)
        Check 'Read-ShortCheckLog: a FLAKE is no pass' ((Read-ShortCheckLog ($good + '[07:43:00] FLAKE NET: tests\x.ps1')).Error -match 'no pass')
        Check 'Read-ShortCheckLog: -AllowDirty (PREFLIGHT OVERRIDDEN) does not count' ([bool](Read-ShortCheckLog (@($good[0], '[07:36:12] PREFLIGHT OVERRIDDEN by -AllowDirty (0.3 s): 1 reason(s) above') + $good[2..6])).Error)
        Check 'Read-ShortCheckLog: a net with exit 1 fails it' ([bool](Read-ShortCheckLog ($good[0..2] + '[07:41:00] END   tests\game\info_compare.ps1 -Instance 14  exit=1  4.8 min' + $good[4..6])).Error)
        Check 'Read-ShortCheckLog: a run that did not end fails it' ((Read-ShortCheckLog $good[0..5]).Error -match 'NETS DONE')
        $wd = Join-Path $base 'waiver'; $null = [IO.Directory]::CreateDirectory($wd)
        $logF = Join-Path $wd 'nets_short.log'; [IO.File]::WriteAllLines($logF, $good)
        $evF = Join-Path $wd 'offpath.txt'; [IO.File]::WriteAllText($evF, 'cmp; jle; ret')
        function W([scriptblock]$change) {
            $w = [pscustomobject]@{ waiver = 1; lane = 'x'; tip = $tipA; waived = @('base_hd', 'info_compare'); reason = 'a test aid in the frame code, inert unless armed'
                                    inert_proof = [pscustomobject]@{ checked = 'the compiled off path: two compares and a return'; evidence = @($evF) }
                                    short_check = [pscustomobject]@{ commit = $tipA; log = $logF; nets = @('tests\game\info_compare.ps1 -Instance 14') }
                                    decided_by = 'the driver'; owner_word = 'Prove it''s inert, short check' }
            if ($change) { & $change $w }
            $w
        }
        # a is the tip, b is a rebase of it (equal), c is other work
        $same = { param($sha) if ($sha -eq $tipA -or $sha -eq $tipB) { '' } else { 'range-diff: 0 of 2 commit(s) equal' } }
        $set = @('unit_tests', 'base_hd', 'info_compare'); $miss = @('base_hd', 'info_compare')
        function TW($w, [string]$tip = $tipA) { Test-Waiver $w 'x' $tip $set $miss $same @($wd) }
        $r = TW (W)
        Check 'Test-Waiver: a whole waiver stands, printed with its reason, proof and short check' (-not $r.Error -and ($r.Lines -join "`n") -match 'WAIVER \(inert\) for x' -and ($r.Lines -join "`n") -match 'short check instead: tests\\game\\info_compare' -and $r.Log -eq $logF)
        Check 'Test-Waiver: a waiver for a tip this one equals but for a rebase stands' (-not (TW (W { param($w) $w.tip = $tipB })).Error)
        Check 'Test-Waiver: a waiver for another tip is refused' ((TW (W { param($w) $w.tip = $tipC })).Error -match 'another tip')
        Check 'Test-Waiver: another lane''s waiver is refused' ((TW (W { param($w) $w.lane = 'y' })).Error -match "lane 'y'")
        Check 'Test-Waiver: a short check on another tip is refused' ((TW (W { param($w) $w.short_check.commit = $tipC })).Error -match 'short check ran on another tip')
        Check 'Test-Waiver: no reason = refused' ((TW (W { param($w) $w.reason = '' })).Error -match 'reason')
        Check 'Test-Waiver: no inert proof = refused' ((TW (W { param($w) $w.inert_proof = $null })).Error -match 'inert_proof')
        Check 'Test-Waiver: an evidence path that does not exist = refused' ((TW (W { param($w) $w.inert_proof.evidence = @("$wd\gone.txt") })).Error -match 'does not exist')
        Check 'Test-Waiver: no short check = refused' ((TW (W { param($w) $w.short_check = $null })).Error -match 'short_check')
        Check 'Test-Waiver: no decider = refused' ((TW (W { param($w) $w.decided_by = ' ' })).Error -match 'decided_by')
        Check 'Test-Waiver: a missing subject net left out = refused' ((TW (W { param($w) $w.waived = @('base_hd') })).Error -match 'leaves out.*info_compare')
        Check 'Test-Waiver: a net that is no subject net = refused' ((TW (W { param($w) $w.waived = @('base_hd', 'info_compare', 'menu_pages') })).Error -match 'menu_pages, not a subject net')
        Check 'Test-Waiver: never the marker, the lints or an unmapped path' ((TW (W { param($w) $w.waived = @('base_hd', 'info_compare', 'clock_lint') })).Error -match 'never stands for' -and (TW (W { param($w) $w.waived = @('base_hd', 'info_compare', 'unmapped') })).Error -match 'never stands for')
        Check 'Test-Waiver: a net the log did not run = refused' ((TW (W { param($w) $w.short_check.nets = @('tests\game\menu_pages.ps1 -Mode check -Instance 14') })).Error -match 'did not run')
        $failF = Join-Path $wd 'nets_fail.log'; [IO.File]::WriteAllLines($failF, ($good[0..2] + '[07:41:00] END   tests\game\info_compare.ps1 -Instance 14  exit=1  4.8 min' + $good[4..5] + '[07:42:00] NETS DONE: 2 ran, 1 with a non-zero exit or missing; log x' + '[07:50:00] FAILED NET: tests\game\info_compare.ps1 -Instance {I}'))
        Check 'Test-Waiver: a short check that failed = refused' ((TW (W { param($w) $w.short_check.log = $failF })).Error -match 'did not pass')
        $gfF = Join-Path $wd 'nets_gamefree.log'; [IO.File]::WriteAllLines($gfF, @($good[1], '[07:36:12] START tools\build\buildlock.ps1 test', '[07:40:00] END   tools\build\buildlock.ps1 test  exit=0  4 min', '[07:40:00] NETS DONE: 1 ran, 0 with a non-zero exit or missing; log x'))
        Check 'Test-Waiver: a short check with no game net = refused' ((TW (W { param($w) $w.short_check.log = $gfF; $w.short_check.nets = @('tools\build\buildlock.ps1 test') })).Error -match 'no game net')
        Check 'Test-Waiver: a log on another commit than short_check.commit = refused' ((TW (W { param($w) $w.short_check.commit = $tipB })).Error -match 'ran on aaaaaaaa')
        $src = Get-Content -LiteralPath $lane -Raw
        Check 'merge takes a waiver only for missing subject nets and never under -Wide; it writes the record before the merge' ($src -match '\$wv = if \(\$cov\.Missing\.Count -and -not \$Wide\) \{ Find-Waiver' -and $src -match 'if \(\$wv -and \$wv\.Error\) \{ Fail' -and $src.IndexOf('Save-WaiverRecord $wv $Name') -lt $src.IndexOf('$o = GitIn $Main merge --ff-only --quiet $tip') -and $src.IndexOf('Save-WaiverRecord $wv $Name') -gt 0)
        Check 'train takes a waiver per lane as merge does and records it' ($src -match '\$wv = if \(\$cov\.Missing\.Count\) \{ Find-Waiver \$L\.Path \$n \$tip' -and $src -match 'Save-WaiverRecord \$l\.Waiver')

        # the second kind, equal-swap (the maintainer, 22 Nov 2026: "Prove equal, short check"): only listed swaps or named ignored paths / lines
        Write-Host 'the equal-swap waiver (point 7: every changed line a listed swap; merge reads the diff again):'
        $swaps = @([pscustomobject]@{ old = 'GetTickCount64()'; new = 'flclock::WallMs64()' }, [pscustomobject]@{ old = 'GetTickCount()'; new = 'flclock::WallMs()' })
        $ign = @([pscustomobject]@{ path = 'core/clockhost.cpp'; why = 'the virtual clock itself, inert unless the test switch' }, [pscustomobject]@{ line = '^#include "clock\.h"$'; why = 'the header the swapped calls live in' })
        $hd = { param($p) "diff --git a/$p b/$p"; "index 1111111..2222222 100644"; "--- a/$p"; "+++ b/$p" }
        $dGood = @(& $hd 'core/a.cpp') + @('@@ -3,0 +4 @@', '+#include "clock.h"', '@@ -10,2 +11,2 @@', '-    const u32 now = GetTickCount();', '-    if (GetTickCount64() - g_at < 250)', '+    const u32 now = flclock::WallMs();', '+    if (flclock::WallMs64() - g_at < 250)') +
                 @('diff --git a/core/clockhost.cpp b/core/clockhost.cpp', 'new file mode 100644', 'index 0000000..3333333', '--- /dev/null', '+++ b/core/clockhost.cpp', '@@ -0,0 +1,2 @@', '+int x = 1;', '+void Frame() {}')
        $r = Test-EqualSwapDiff $dGood $swaps $ign
        Check 'Test-EqualSwapDiff: swaps, an ignored include and an ignored new file pass, each counted' (-not $r.Error -and ($r.Lines -join "`n") -match 'GetTickCount\(\) -> flclock::WallMs\(\): 1 line' -and ($r.Lines -join "`n") -match 'ignored path core/clockhost\.cpp: core/clockhost\.cpp' -and ($r.Lines -join "`n") -match '"clock\\\.h"\$: 1 line')
        $r = Test-EqualSwapDiff ($dGood[0..8] + '-    g_x = 1;' + $dGood[9..10] + '+    g_x = 2;') $swaps $ign
        Check 'Test-EqualSwapDiff: a changed line beside the swaps is a finding' ($r.Error -match 'no listed swap' -and $r.Error -match 'g_x = 1')
        $r = Test-EqualSwapDiff ($dGood[0..10] + '+    Danger();') $swaps $ign
        Check 'Test-EqualSwapDiff: an added line with no removed one is a finding' ($r.Error -match 'not one for one')
        $r = Test-EqualSwapDiff ($dGood[0..6] + '-    a = GetTickCount();' + '+    a = flclock::WallMs() + 1;') $swaps $ign
        Check 'Test-EqualSwapDiff: a swap with anything more on the line is a finding' ($r.Error -match 'no listed swap')
        $r = Test-EqualSwapDiff (@(& $hd 'core/b.cpp') + '@@ -1 +1 @@' + '-    MyGetTickCount();' + '+    Myflclock::WallMs();') $swaps @()
        Check 'Test-EqualSwapDiff: a swap needs an identifier boundary (MyGetTickCount is not GetTickCount)' ($r.Error -match 'no listed swap')
        $r = Test-EqualSwapDiff (@(& $hd 'core/b.cpp') + '@@ -1,2 +1,3 @@' + '-    t = GetTickCount(); // old note' + '-    // a note' + '+    t = flclock::WallMs(); // the stamps below are flclock''s too' + '+    // a new note' + '+    // and another') $swaps @()
        Check 'Test-EqualSwapDiff: C++ comments are no change (a trailing one, comment-only lines)' (-not $r.Error -and ($r.Lines -join "`n") -match 'only a // comment or blank: 3')
        $r = Test-EqualSwapDiff (@(& $hd 'core/b.cpp') + '@@ -1 +1 @@' + '-    Log("a//b", GetTickCount());' + '+    Log("a//c", flclock::WallMs());') $swaps @()
        Check 'Test-EqualSwapDiff: a // inside a string is no comment' ($r.Error -match 'no listed swap')
        $r = Test-EqualSwapDiff (@(& $hd 'core/b.h') + '@@ -1 +1 @@' + '-#define T GetTickCount() // x \' + '+#define T flclock::WallMs() // y \') $swaps @()
        Check 'Test-EqualSwapDiff: a comment ending in \ (it continues the line) is compared' ($r.Error -match 'no listed swap')
        $r = Test-EqualSwapDiff (@(& $hd 'tools/b.py') + '@@ -1 +1 @@' + '-    t = GetTickCount() // 2' + '+    t = flclock::WallMs() // 3') $swaps @()
        Check 'Test-EqualSwapDiff: outside C / C++ a // is code' ($r.Error -match 'no listed swap')
        $chain = @([pscustomobject]@{ old = 'A()'; new = 'B()' }, [pscustomobject]@{ old = 'B()'; new = 'C()' })
        $r = Test-EqualSwapDiff (@(& $hd 'core/b.cpp') + '@@ -1 +1 @@' + '-    x = A();' + '+    x = C();') $chain @()
        Check 'Test-EqualSwapDiff: one pass: A -> B and B -> C never make A -> C' ($r.Error -match 'no listed swap')
        $r = Test-EqualSwapDiff (@('diff --git a/core/n.cpp b/core/n.cpp', 'new file mode 100644', 'index 0000000..3333333', '--- /dev/null', '+++ b/core/n.cpp', '@@ -0,0 +1 @@', '+int y = 2;')) $swaps @()
        Check 'Test-EqualSwapDiff: a new file no ignored path names is a finding' ($r.Error -match 'not one for one|added')
        $r = Test-EqualSwapDiff (@('diff --git a/data/x.bin b/data/x.bin', 'index 1111111..2222222 100644', 'Binary files a/data/x.bin and b/data/x.bin differ')) $swaps @()
        Check 'Test-EqualSwapDiff: a binary change is a finding' ($r.Error -match 'binary')
        Check 'Test-EqualSwapDiff: a loose line pattern (^.*$) is refused' ((Test-EqualSwapDiff $dGood $swaps @([pscustomobject]@{ line = '^.*$'; why = 'everything, which must never pass' })).Error -match 'too loose')
        Check 'Test-EqualSwapDiff: an unanchored line pattern is refused' ((Test-EqualSwapDiff $dGood $swaps @([pscustomobject]@{ line = 'include'; why = 'unanchored, which must never pass' })).Error -match 'not anchored')
        Check 'Test-EqualSwapDiff: an ignored entry with no why is refused' ((Test-EqualSwapDiff $dGood $swaps @([pscustomobject]@{ path = 'core/x.cpp'; why = 'short' })).Error -match 'why')
        Check 'Test-EqualSwapDiff: no swap listed is refused' ((Test-EqualSwapDiff $dGood @() $ign).Error -match 'lists no swap')
        $testF = Join-Path $wd 'clock_test.cpp'; [IO.File]::WriteAllText($testF, 'void Test_clock_equal() {}')
        $scF = Join-Path $wd 'swapcheck.txt'; [IO.File]::WriteAllText($scF, 'PASSED')
        function WS([scriptblock]$change) {
            $w = W { param($w) $w | Add-Member -NotePropertyName kind -NotePropertyValue 'equal-swap'
                     $w | Add-Member -NotePropertyName swaps -NotePropertyValue @([pscustomobject]@{ old = 'GetTickCount64()'; new = 'flclock::WallMs64()'; proof = [pscustomobject]@{ test = "$testF Test_clock_equal"; checks = 'the same value, units and type as the old call' } },
                                             [pscustomobject]@{ old = 'GetTickCount()'; new = 'flclock::WallMs()'; proof = [pscustomobject]@{ test = "$testF Test_clock_equal"; checks = 'the low half of the same count: the 32-bit wrap' } })
                     $w | Add-Member -NotePropertyName ignored -NotePropertyValue $ign
                     $w | Add-Member -NotePropertyName swap_check -NotePropertyValue ([pscustomobject]@{ log = $scF }) }
            if ($change) { & $change $w }
            $w
        }
        function TS($w, $diff) { Test-Waiver $w 'x' $tipA $set $miss $same @($wd) ({ $diff }.GetNewClosure()) }
        $r = TS (WS) $dGood
        Check 'Test-Waiver equal-swap: a whole one stands; merge prints its swap table and the diff read again' (-not $r.Error -and ($r.Lines -join "`n") -match 'WAIVER \(equal-swap\)' -and ($r.Lines -join "`n") -match 'equal-swap table' -and ($r.Lines -join "`n") -match 'swap check: 2 file')
        Check 'Test-Waiver equal-swap: a diff with any other change refuses it' ((TS (WS) ($dGood[0..10] + '+    Danger();')).Error -match 'not only the listed swaps')
        Check 'Test-Waiver equal-swap: no diff given = refused (fails closed)' ((Test-Waiver (WS) 'x' $tipA $set $miss $same @($wd)).Error -match 'needs the diff')
        Check 'Test-Waiver equal-swap: a swap with no proof test file = refused' ((TS (WS { param($w) $w.swaps[0].proof.test = "$wd\gone_test.cpp" }) $dGood).Error -match 'proof.test')
        Check 'Test-Waiver equal-swap: a swap with no checks = refused' ((TS (WS { param($w) $w.swaps[1].proof.checks = '' }) $dGood).Error -match 'proof.checks')
        Check 'Test-Waiver equal-swap: no swap check report = refused' ((TS (WS { param($w) $w.swap_check.log = "$wd\gone.txt" }) $dGood).Error -match 'swap_check.log')
        Check 'Test-Waiver: an unknown kind = refused' ((TS (WS { param($w) $w.kind = 'trust-me' }) $dGood).Error -match "'kind' must be")
        Check 'merge and train check an equal-swap waiver against the lane''s diff from main / the fork' ($src -match 'Find-Waiver \$L\.Path \$Name \$tip \$cov\.Set \$cov\.Missing \$against' -and $src -match '\$against = \$mainTip   #' -and $src -match 'Find-Waiver \$L\.Path \$n \$tip \$cov\.Set \$cov\.Missing \$fork' -and $src -match '\$diffOf = \{ Get-SwapDiff \$Wt \$Base \$Tip \}')
    } else { Check 'lane.ps1 defines Read-ShortCheckLog and Test-Waiver' $false }

    # a rebase that only moved hunk headers (22 Nov 2026, lane benchu4: range-diff "!" for README.md's "@@" lines alone) is the same
    # work; a changed added line or a changed context line is not. A real repository in the temp folder: main, a lane of two commits,
    # main edited above the lane's hunks (a new heading: the "@@" function context changes, no line of the patches does).
    Write-Host 'rebase equality: range-diff "!" for moved hunk headers only = the same work:'
    if ((Get-Command Test-RebaseEqual -ErrorAction SilentlyContinue) -and (Get-Command Test-SameButHunkHeaders -ErrorAction SilentlyContinue) -and (Get-Command GitIn -ErrorAction SilentlyContinue)) {
        $MainBranch = 'main'
        $g = Join-Path $base 'rebase_repo'; $null = [IO.Directory]::CreateDirectory($g)
        function G { $o = GitIn $g @args; if ($script:GitCode) { throw "git $($args -join ' ') failed: $($o -join ' ')" }; $o }
        $null = G init -q -b main; $null = G config user.name lane_selftest; $null = G config user.email dev@flvibed.invalid; $null = G config commit.gpgsign false
        $doc = Join-Path $g 'doc.md'
        $lines = @('Intro') + @(1..30 | ForEach-Object { "- item $_" })
        [IO.File]::WriteAllLines($doc, $lines); $null = G add doc.md; $null = G commit -q -m base
        $base0 = @(G rev-parse HEAD)[0]
        $null = G checkout -q -b lane
        $l1 = $lines.Clone(); $l1[16] = '- item 16 changed'; [IO.File]::WriteAllLines($doc, $l1); $null = G commit -q -am 'lane one'
        $l2 = $l1.Clone(); $l2[26] = '- item 26 changed'; [IO.File]::WriteAllLines($doc, $l2); $null = G commit -q -am 'lane two'
        $oldTip = @(G rev-parse HEAD)[0]
        $null = G checkout -q main
        $m1 = @($lines[0..4]) + 'Second' + @($lines[5..30]); [IO.File]::WriteAllLines($doc, $m1); $null = G commit -q -am 'main: a heading above'
        $null = G checkout -q -b lane_rebased $oldTip; $null = G rebase -q main
        $newTip = @(G rev-parse HEAD)[0]
        $rd = @(G range-diff --no-color "$base0..$oldTip" "main..$newTip")
        Check 'the setup: range-diff marks the rebased commits "!" (headers only)' (@($rd | Where-Object { $_ -match '^\s*\d+:\s+[0-9a-f]+\s+!\s+\d+:' }).Count -eq 2)
        Check 'Test-RebaseEqual: header-only "!" = equal' ((Test-RebaseEqual $g $oldTip $newTip) -eq '')
        # the same rebase, but the second commit adds another line: not equal
        $null = G checkout -q -b lane_other main
        $null = G cherry-pick (@(G rev-parse "$oldTip~1")[0])
        $o2 = [IO.File]::ReadAllLines($doc); $o2[27] = '- item 26 changed differently'; [IO.File]::WriteAllLines($doc, $o2); $null = G commit -q -am 'lane two'
        $r = Test-RebaseEqual $g $oldTip (@(G rev-parse HEAD)[0])
        Check 'Test-RebaseEqual: a changed added line = not equal, named' ($r -match 'commit 2 .*patch differs beyond the hunk headers')
        # a main edit inside the lane's context lines (3 lines around a hunk): not equal (the context is compared too)
        $null = G checkout -q -b main_ctx $base0
        $c1 = $lines.Clone(); $c1[14] = '- item 14 edited on main'; [IO.File]::WriteAllLines($doc, $c1); $null = G commit -q -am 'main: a context line'
        $null = G checkout -q -b lane_ctx $oldTip; $null = G rebase -q main_ctx
        $MainBranch = 'main_ctx'
        $r = Test-RebaseEqual $g $oldTip (@(G rev-parse HEAD)[0])
        Check 'Test-RebaseEqual: a changed context line = not equal' ($r -match 'patch differs beyond the hunk headers')
        Check 'Get-PatchKey: drops "index" lines, cuts "@@" lines, keeps "+@@" / " index" content lines' ((@(Get-PatchKey @('index 1a2b..3c4d 100644', '@@ -1,3 +1,4 @@ Intro', '+@@ x', ' index 12..34')) -join '|') -eq '@@|+@@ x| index 12..34')
    } else { Check 'lane.ps1 defines Test-RebaseEqual, Test-SameButHunkHeaders and GitIn' $false }

    # a waiver over a bench-only conflict resolution (22 Nov 2026, audit 333_ W2: E1, B6 and a sequences merge each re-ran the game
    # short check after a rebase resolved a both-sides conflict in tools\bench\*): a real repository; the lane changes core\a.cpp
    # (shipped) and tools\bench\b.cpp (bench only), main edits b.cpp's same line, the rebase keeps both sides. The waiver of the old
    # tip stands for the new one (shipped-equal, with the new tip's own marker); a change in core\a.cpp, no marker or a carried one: refused.
    Write-Host 'waiver over a bench-only conflict resolution (shipped-equal):'
    if (@('Find-Waiver', 'Test-ShippedEqual', 'Get-ShippedPaths', 'Test-OwnMarker', 'Get-PathPatches', 'Save-WaiverRecord') | Where-Object { -not (Get-Command $_ -ErrorAction SilentlyContinue) }) { Check 'lane.ps1 defines Find-Waiver, Test-ShippedEqual, Get-ShippedPaths, Test-OwnMarker, Get-PathPatches, Save-WaiverRecord' $false }
    else {
        $MainBranch = 'main'; $Main = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent; $EnvDir = Join-Path $base 'env'
        $s = Join-Path $base 'shipped_repo'; $null = [IO.Directory]::CreateDirectory($s)
        function S { $o = GitIn $s @args; if ($script:GitCode) { throw "git $($args -join ' ') failed: $($o -join ' ')" }; $o }
        function PutS([string]$rel, [string[]]$lines) { $p = Join-Path $s $rel; $null = [IO.Directory]::CreateDirectory((Split-Path $p -Parent)); [IO.File]::WriteAllLines($p, $lines) }
        $null = S init -q -b main; $null = S config user.name lane_selftest; $null = S config user.email dev@flvibed.invalid; $null = S config commit.gpgsign false; $null = S config core.autocrlf false
        $ten = @(1..10 | ForEach-Object { "line $_;" })
        PutS 'core/a.cpp' $ten; PutS 'tools/bench/b.cpp' $ten; $null = [IO.Directory]::CreateDirectory((Join-Path $s 'tools\test'))
        [IO.File]::Copy((Join-Path $PSScriptRoot 'nets_reach.psd1'), (Join-Path $s 'tools\test\nets_reach.psd1'))
        $null = S add -A; $null = S commit -q -m base
        $null = S checkout -q -b lane
        $a1 = $ten.Clone(); $a1[2] = 'line 3 the lane;'; PutS 'core/a.cpp' $a1
        $b1 = $ten.Clone(); $b1[4] = 'line 5 the lane;'; PutS 'tools/bench/b.cpp' $b1
        $null = S commit -q -am 'lane: a shipped change and a bench change'
        $oldS = @(S rev-parse HEAD)[0]
        $null = S checkout -q main
        $bm = $ten.Clone(); $bm[4] = 'line 5 main;'; PutS 'tools/bench/b.cpp' $bm; $null = S commit -q -am 'main: the same bench line'
        # the rebase with the conflict resolved keeping both sides (cherry-pick, then the resolution committed with the old message)
        function Pick([string]$branch, [string[]]$aLines) {
            $null = S checkout -q -b $branch main
            $null = GitIn $s cherry-pick $oldS
            $bb = $ten.Clone(); $bb[4] = 'line 5 main;'; $bb = @($bb[0..4]) + 'line 5 the lane;' + @($bb[5..9]); PutS 'tools/bench/b.cpp' $bb
            PutS 'core/a.cpp' $aLines
            $null = S add -A; $null = S commit -q -C $oldS
            @(S rev-parse HEAD)[0]
        }
        $newS = Pick 'lane_bench' $a1
        $a2 = $a1.Clone(); $a2[7] = 'line 8 also changed;'
        $newX = Pick 'lane_shipped' $a2
        $null = S checkout -q $newS
        Check 'the setup: the conflict resolution makes the tips not rebase-equal' ([bool](Test-RebaseEqual $s $oldS $newS))
        $shipFake = { param($p) [pscustomobject]@{ Error = ''; Shipped = @($p | Where-Object { $_ -like 'core/*' } | ForEach-Object { "${_}: a build input" }) } }
        $r = Test-ShippedEqual $s $oldS $newS $shipFake
        Check 'Test-ShippedEqual: only tools/bench/b.cpp differs = equal, named in the rule' (-not $r.Error -and (@($r.Differ) -join ',') -eq 'tools/bench/b.cpp' -and $r.Rule -match '^shipped-equal: .*only tools/bench/b.cpp differs')
        $r = Test-ShippedEqual $s $oldS $newX $shipFake
        Check 'Test-ShippedEqual: core/a.cpp differs too = refused, named' ($r.Error -match "shipped \(DLL-input\) path's diff differs: core/a.cpp")
        $r = Test-ShippedEqual $s $oldS $newS { param($p) [pscustomobject]@{ Error = 'nets.ps1 failed'; Shipped = @() } }
        Check 'Test-ShippedEqual: a classification that fails = refused (fails closed)' ($r.Error -match 'could not be classified')
        Check 'Test-ShippedEqual: a commit git lacks = refused' ((Test-ShippedEqual $s ('e' * 40) $newS $shipFake).Error -match 'gone')
        # the real classification (nets.ps1 -Files -Reach with this lane's map, copied into the repository)
        $sp = Get-ShippedPaths $s @('tools/bench/b.cpp', 'core/a.cpp', 'tests/game/info_compare.ps1', 'zz_unmapped/q.qq')
        $shipT = @($sp.Shipped) -join ' | '
        Check 'Get-ShippedPaths: a bench file is not shipped; a build input, a game net''s script and an unmapped path are' (-not $sp.Error -and $shipT -notmatch 'tools/bench' -and $shipT -match 'core/a.cpp: a build input' -and $shipT -match 'tests/game/info_compare.ps1: reaches the game net\(s\) info_compare' -and $shipT -match 'zz_unmapped/q.qq: unmapped' -and @($sp.Shipped).Count -eq 3)
        # Find-Waiver end to end: the waiver and its short check on the old tip, the new tip's marker
        $wvd = Join-Path $s '.lane\waivers'; $null = [IO.Directory]::CreateDirectory($wvd); $null = [IO.Directory]::CreateDirectory((Join-Path $s '.lane\verified'))
        $slog = Join-Path $base 'shipped_short.log'
        [IO.File]::WriteAllLines($slog, @(($good[0]), ($good[1] -replace 'aaaaaaaa', $oldS.Substring(0, 8))) + $good[2..6])
        $sev = Join-Path $base 'shipped_ev.txt'; [IO.File]::WriteAllText($sev, 'the off path')
        $wj = [ordered]@{ waiver = 1; lane = 'x'; tip = $oldS; waived = @('info_compare'); reason = 'a test aid in the frame code, inert unless armed'
                          inert_proof = [ordered]@{ checked = 'the compiled off path: two compares and a return'; evidence = @($sev) }
                          short_check = [ordered]@{ commit = $oldS; log = $slog; nets = @('tests\game\info_compare.ps1 -Instance 14') }; decided_by = 'the driver' }
        [IO.File]::WriteAllText((Join-Path $wvd 'w.json'), ($wj | ConvertTo-Json -Depth 5))
        $okC = @('unit', 'fresh', 'release', 'decisions', 'module_lint', 'clock_lint', 'wait_lint' | ForEach-Object { [ordered]@{ name = $_; ran_by = 'lane.ps1'; exit = 0 } })
        function MarkS([string]$c, [hashtable]$extra = @{}) { $h = [ordered]@{ commit = $c; ok = $true; checks = $okC }; foreach ($k in $extra.Keys) { $h[$k] = $extra[$k] }; [IO.File]::WriteAllText((Get-Marker $s $c), ($h | ConvertTo-Json -Depth 5)) }
        $r = Find-Waiver $s 'x' $newS @('unit_tests', 'info_compare') @('info_compare') 'main'
        Check 'Find-Waiver: no verify marker of the new tip = refused' ($r.Error -match 'not shipped-equal either: this tip has no verify marker of its own')
        MarkS $newS @{ carried_from = $oldS }
        $r = Find-Waiver $s 'x' $newS @('unit_tests', 'info_compare') @('info_compare') 'main'
        Check 'Find-Waiver: a carried marker is not its own = refused' ($r.Error -match 'carried from')
        MarkS $newS
        $r = Find-Waiver $s 'x' $newS @('unit_tests', 'info_compare') @('info_compare') 'main'
        Check 'Find-Waiver: a bench-only conflict resolution keeps the waiver, the tip rule printed' (-not $r.Error -and ($r.Lines -join "`n") -match 'tip rule \(the waiver''s tip [0-9a-f]{8} -> this tip [0-9a-f]{8}\): shipped-equal: .*tools/bench/b.cpp.*own verify marker passes')
        $rec = Save-WaiverRecord $r 'x' $newS 'self-test'
        Check 'the merge record says which rule applied' ([IO.File]::ReadAllText((Join-Path $rec 'merge.txt')) -match 'tip rule .*shipped-equal')
        Check 'the merge record is in the local state (<environment>\.flvibed\lane_waivers\)' ($rec.StartsWith((Join-Path $EnvDir '.flvibed\lane_waivers\'), [StringComparison]::OrdinalIgnoreCase))
        $r = Find-Waiver $s 'x' $newS @('unit_tests', 'info_compare', 'unit_asan') @('info_compare', 'unit_asan') 'main'
        Check 'Find-Waiver: a game-free subject net missing on the new tip = refused, -GameFreeOnly named' ($r.Error -match 'leaves out.*unit_asan.*-GameFreeOnly')
        MarkS $newX
        $null = S checkout -q $newX
        $r = Find-Waiver $s 'x' $newX @('unit_tests', 'info_compare') @('info_compare') 'main'
        Check 'Find-Waiver: a shipped file changed in the rebase = refused (the waiver redone)' ($r.Error -match "for another tip.*shipped \(DLL-input\) path's diff differs: core/a.cpp: a build input")
        MarkS $oldS; $null = S checkout -q $oldS
        $r = Find-Waiver $s 'x' $oldS @('unit_tests', 'info_compare') @('info_compare') 'main'
        Check 'Find-Waiver: on its own tip the rule says so' (-not $r.Error -and ($r.Lines -join "`n") -match 'tip rule .*: this very tip')
    }

    # a nets record over a comment-only conflict resolution (output-equal, audit 333_ W3; lane bench-e2 22 Nov 2026: a header
    # comment in tools\test\mptest\flmptest_classicref.h kept from both sides). A temporary repository: the lane changes core/a.cpp and a
    # comment of tools/test/mptest/x.h, main edits the same comment line, the rebase keeps both. The builder is faked: an output is the
    # hash of every source's lines with their // comments cut (what a compiler keeps), of the tip and of the tip with the restored
    # paths. Then Get-NetOutputs on the real map and Get-MaskedPeHash on a real PE32 file (SysWOW64\PING.EXE).
    Write-Host 'nets record over a comment-only conflict resolution (output-equal):'
    if (@('Test-OutputEqual', 'Test-CompiledPath', 'Get-NetOutputs', 'Get-MaskedPeHash', 'Get-PathPatches', 'Test-OwnMarker') | Where-Object { -not (Get-Command $_ -ErrorAction SilentlyContinue) }) { Check 'lane.ps1 defines Test-OutputEqual, Test-CompiledPath, Get-NetOutputs, Get-MaskedPeHash' $false }
    else {
        $MainBranch = 'main'
        $o2 = Join-Path $base 'outeq_repo'; $null = [IO.Directory]::CreateDirectory($o2)
        function O { $o = GitIn $o2 @args; if ($script:GitCode) { throw "git $($args -join ' ') failed: $($o -join ' ')" }; $o }
        function PutO([string]$rel, [string[]]$lines) { $p = Join-Path $o2 $rel; $null = [IO.Directory]::CreateDirectory((Split-Path $p -Parent)); [IO.File]::WriteAllLines($p, $lines) }
        $null = O init -q -b main; $null = O config user.name lane_selftest; $null = O config user.email dev@flvibed.invalid; $null = O config commit.gpgsign false; $null = O config core.autocrlf false
        $ten = @(1..10 | ForEach-Object { "int v$_ = $_;" }); $hdr = @('// the header', '// what it logs', 'int k = 1;', 'int j = 2;')
        PutO 'core/a.cpp' $ten; PutO 'tools/test/mptest/x.h' $hdr; PutO 'tools/run.ps1' @('one', 'two')
        $null = O add -A; $null = O commit -q -m base
        $null = O checkout -q -b lane
        $a1 = $ten.Clone(); $a1[2] = 'int v3 = 33;'; PutO 'core/a.cpp' $a1
        $h1 = $hdr.Clone(); $h1[1] = '// what it logs, and the swaps'; PutO 'tools/test/mptest/x.h' $h1
        $null = O commit -q -am 'lane: code and a header comment'
        $oldO = @(O rev-parse HEAD)[0]
        $null = O checkout -q main
        $hm = $hdr.Clone(); $hm[1] = '// what it logs, and the flags'; PutO 'tools/test/mptest/x.h' $hm; $null = O commit -q -am 'main: the same comment line'
        function PickO([string]$branch, [string[]]$hLines, [string[]]$runLines = @()) {
            $null = O checkout -q -b $branch main
            $null = GitIn $o2 cherry-pick $oldO
            PutO 'core/a.cpp' $a1; PutO 'tools/test/mptest/x.h' $hLines
            if ($runLines.Count) { PutO 'tools/run.ps1' $runLines }
            $null = O add -A; $null = O commit -q -C $oldO
            @(O rev-parse HEAD)[0]
        }
        $hBoth = @($hm[0], $hm[1], '// and the swaps') + $hdr[2..3]
        $newC = PickO 'lane_comment' $hBoth
        $hCode = $hBoth.Clone(); $hCode[3] = 'int k = 7;'
        $newK = PickO 'lane_code' $hCode
        $newP = PickO 'lane_script' $hBoth @('one', 'three')
        $null = O checkout -q $newC
        Check 'the setup: the comment resolution makes the tips not rebase-equal' ([bool](Test-RebaseEqual $o2 $oldO $newC))
        $null = [IO.Directory]::CreateDirectory((Join-Path $o2 '.lane\verified'))
        $okO = @('unit', 'fresh', 'release', 'decisions', 'module_lint', 'clock_lint', 'wait_lint' | ForEach-Object { [ordered]@{ name = $_; ran_by = 'lane.ps1'; exit = 0 } })
        function MarkO([string]$c) { [IO.File]::WriteAllText((Get-Marker $o2 $c), ([ordered]@{ commit = $c; ok = $true; checks = $okO } | ConvertTo-Json -Depth 5)) }
        # the fake compiler: per source, its lines without // comments; B takes the restored paths from their commits ('' = gone)
        $fakeBuild = {
            param($t, $restore, $nets)
            function Compiled([hashtable]$take) {
                $parts = foreach ($p in @(GitIn $o2 ls-tree -r --name-only $t | Where-Object { $_ -match '\.(cpp|h)$' } | Sort-Object)) {
                    $from = if ($take.ContainsKey($p)) { $take[$p] } else { $t }
                    if ($from) { "$p`n" + ((@(GitIn $o2 show "${from}:$p") | ForEach-Object { ($_ -replace '//.*$', '').TrimEnd() } | Where-Object { $_ }) -join "`n") }
                }
                ([BitConverter]::ToString([Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes(($parts -join "`n")))) -replace '-', '')
            }
            [pscustomobject]@{ Error = ''; Hashes = @{ A = @{ 'build\test\fltest.exe' = (Compiled @{}) }; B = @{ 'build\test\fltest.exe' = (Compiled $restore) } } }
        }
        $r = Test-OutputEqual $o2 $oldO $newC @('unit_tests') $fakeBuild
        Check 'Test-OutputEqual: no verify marker of the new tip = refused' ($r.Error -match 'this tip has no verify marker of its own')
        MarkO $newC; MarkO $newK; MarkO $newP
        $r = Test-OutputEqual $o2 $oldO $newC @('unit_tests') $fakeBuild
        Check 'Test-OutputEqual: a comment-only resolution = equal, the rule names x.h, both tips and the outputs' (-not $r.Error -and (@($r.Differ) -join ',') -eq 'tools/test/mptest/x.h' -and $r.Rule -match "^output-equal: the nets record of $($oldO.Substring(0, 8)) stands for $($newC.Substring(0, 8)): only tools/test/mptest/x.h differs .*build\\test\\fltest.exe.*own verify marker passes")
        $r = Test-OutputEqual $o2 $oldO $newK @('unit_tests') $fakeBuild
        Check 'Test-OutputEqual: a resolution that changes code = refused (an output differs)' ($r.Error -match 'a build output differs: build\\test\\fltest.exe')
        $r = Test-OutputEqual $o2 $oldO $newP @('unit_tests') $fakeBuild
        Check 'Test-OutputEqual: a script the nets read differs = refused' ($r.Error -match 'a path the nets read as it is differs: tools/run.ps1')
        $r = Test-OutputEqual $o2 $oldO $newC @('unit_tests') { param($t, $restore, $nets) [pscustomobject]@{ Error = 'the build A test failed'; Hashes = @{} } }
        Check 'Test-OutputEqual: a build that fails = refused (fails closed)' ($r.Error -match 'could not be compared: the build A test failed')
        $r = Test-OutputEqual $o2 $oldO $newC @('unit_tests') { param($t, $restore, $nets) [pscustomobject]@{ Error = ''; Hashes = @{ A = @{ 'f.exe' = 'aa'; 'g.dll' = 'bb' }; B = @{ 'f.exe' = 'aa' } } } }
        Check 'Test-OutputEqual: an output in one build only = refused' ($r.Error -match 'a build output differs: g.dll')
        Check 'Test-OutputEqual: a commit git lacks = refused' ((Test-OutputEqual $o2 ('e' * 40) $newC @('unit_tests') $fakeBuild).Error -match 'gone')
        [IO.File]::WriteAllText((Get-Marker $o2 $newC), ([ordered]@{ commit = $newC; ok = $true; checks = $okO; carried_from = $oldO } | ConvertTo-Json -Depth 5))
        Check 'Test-OutputEqual: a carried marker is not its own = refused' ((Test-OutputEqual $o2 $oldO $newC @('unit_tests') $fakeBuild).Error -match 'carried from')
        Check 'Test-CompiledPath: .h / .cpp yes, .ps1 / .psd1 / build.cmd no' ((Test-CompiledPath 'a/b.h') -and (Test-CompiledPath 'x\y.CPP') -and -not (Test-CompiledPath 'tools/test/nets_reach.psd1') -and -not (Test-CompiledPath 'build.cmd') -and -not (Test-CompiledPath 't.ps1'))
        # the outputs each net loads, by the real map
        $rm = @((Join-Path $PSScriptRoot 'nets_reach.psd1'))
        $no = Get-NetOutputs @('unit_tests', 'unit_asan', 'unit_ubsan', 'bench_level1') $rm
        Check 'Get-NetOutputs: the unit nets and the bench net = their builds' (-not $no.Error -and ($no.Targets -join ',') -eq 'test,testasan,testubsan,bench')
        $no = Get-NetOutputs @('info_compare') $rm
        Check 'Get-NetOutputs: a game net = the dev, release and multiplayer test DLLs' (-not $no.Error -and ($no.Targets -join ',') -eq 'dev,release,mptest')
        Check 'Get-NetOutputs: a net with no known outputs (analyze) = refused' ((Get-NetOutputs @('analyze') $rm).Error -match 'no known build outputs')
        Check 'Get-NetOutputs: a net not in the map = refused' ((Get-NetOutputs @('zz_none') $rm).Error -match 'not in')
        # the masked hash on a real PE32 file: a stamp changed = the same, a code byte changed = another, the clone's name masked
        $pe = Join-Path $base 'pe_a.exe'; [IO.File]::Copy((Join-Path $env:SystemRoot 'SysWOW64\PING.EXE'), $pe)
        $pb = [IO.File]::ReadAllBytes($pe); $h0 = Get-MaskedPeHash $pe
        $peOff = [BitConverter]::ToInt32($pb, 0x3C)
        $s1 = $pb.Clone(); $s1[$peOff + 8] = $s1[$peOff + 8] -bxor 0xFF; $s1[$peOff + 24 + 64] = $s1[$peOff + 24 + 64] -bxor 0x55
        $pe1 = Join-Path $base 'pe_b.exe'; [IO.File]::WriteAllBytes($pe1, $s1)
        Check 'Get-MaskedPeHash: another link stamp and checksum = the same hash' ((Get-MaskedPeHash $pe1) -eq $h0)
        $s2 = $pb.Clone(); $s2[$s2.Length - 600] = $s2[$s2.Length - 600] -bxor 0x01
        $pe2 = Join-Path $base 'pe_c.exe'; [IO.File]::WriteAllBytes($pe2, $s2)
        Check 'Get-MaskedPeHash: one other byte = another hash' ((Get-MaskedPeHash $pe2) -ne $h0)
        $at = $pb.Length - 400
        $s3 = $pb.Clone(); $n3 = [Text.Encoding]::ASCII.GetBytes('x\fresh_aaaaaaaa\y'); [Array]::Copy($n3, 0, $s3, $at, $n3.Length)
        $s4 = $pb.Clone(); $n4 = [Text.Encoding]::ASCII.GetBytes('x\FRESH_bbbbbbbb\y'); [Array]::Copy($n4, 0, $s4, $at, $n4.Length)
        $pe3 = Join-Path $base 'pe_d.exe'; [IO.File]::WriteAllBytes($pe3, $s3); $pe4 = Join-Path $base 'pe_e.exe'; [IO.File]::WriteAllBytes($pe4, $s4)
        Check 'Get-MaskedPeHash: the two clones'' folder names masked = the same hash; unmasked = not' ((Get-MaskedPeHash $pe3 @('fresh_aaaaaaaa')) -eq (Get-MaskedPeHash $pe4 @('fresh_bbbbbbbb')) -and (Get-MaskedPeHash $pe3) -ne (Get-MaskedPeHash $pe4))
        $pe64 = Join-Path $env:SystemRoot 'System32\PING.EXE'
        Check 'Get-MaskedPeHash: a file that is no PE32 = throws' ($(try { $null = Get-MaskedPeHash $pe64; $false } catch { $true }) -and $(try { $null = Get-MaskedPeHash (Join-Path $PSScriptRoot 'lane.ps1'); $false } catch { $true }))
    }

    # the build lock's names (22 Nov 2026, audit 333_ W1): a verify's fresh clone (<lane>\.lane\fresh_<8 hex>, a plain clone) locks
    # itself only, any other plain folder keeps the machine-wide name; the unit builds take a lock each; lane.ps1 sees every one held
    Write-Host 'build lock names (the fresh clone''s own lock, the unit builds'' own locks):'
    if ((Get-Command Get-BuildMutexName -ErrorAction SilentlyContinue) -and (Get-Command Test-BuildRunning -ErrorAction SilentlyContinue)) {
        $blSrc = Join-Path $PSScriptRoot '..\build\buildlock.ps1'
        $fr = Join-Path $base 'FLvibed-lane-q\.lane\fresh_0123abcd'; $pl = Join-Path $base 'plain_copy'; $nf = Join-Path $base 'FLvibed-lane-q\.lane\fresh_0123abcz'
        foreach ($d in $fr, $pl, $nf) { $null = [IO.Directory]::CreateDirectory((Join-Path $d 'tools\build')); [IO.File]::Copy($blSrc, (Join-Path $d 'tools\build\buildlock.ps1')) }
        $pwshExe = (Get-Process -Id $PID).Path
        function LockOf([string]$dir, [string]$target) { "$(& $pwshExe -NoProfile -NonInteractive -File (Join-Path $dir 'tools\build\buildlock.ps1') $target -MutexName)".Trim() }
        $frName = LockOf $fr 'dev'
        Check 'a fresh clone folder (.lane\fresh_<8 hex>, no git) locks itself: the name lane.ps1 computes for it' ($frName -eq (Get-BuildMutexName $fr) -and $frName -ne 'Global\FLvibedBuild') $frName
        Check 'any other plain folder keeps the machine-wide lock (main''s)' ((LockOf $pl 'release') -eq 'Global\FLvibedBuild' -and (LockOf $nf 'dev') -eq 'Global\FLvibedBuild')
        Check 'the unit builds take their own: <checkout>_test / _testasan / _testubsan; release, analyze, bench the checkout''s' ((LockOf $fr 'test') -eq "${frName}_test" -and (LockOf $fr 'testasan') -eq "${frName}_testasan" -and (LockOf $pl 'testubsan') -eq 'Global\FLvibedBuild_testubsan' -and (LockOf $fr 'analyze') -eq $frName -and (LockOf $fr 'bench') -eq $frName)
        $tk = $null; $er = $null
        $blAst = [Management.Automation.Language.Parser]::ParseFile($blSrc, [ref]$tk, [ref]$er)
        $blList = $blAst.Find({ param($n) $n -is [Management.Automation.Language.AssignmentStatementAst] -and "$($n.Left)" -eq '$UnitLockTargets' }, $false)
        Check 'buildlock.ps1 and lane.ps1 name the same unit-build locks' ($blList -and $ulAst -and "$($blList.Right)" -eq "$($ulAst.Right)") "$($blList.Right) / $($ulAst.Right)"
        # (held by another process: a mutex is re-entrant, so this thread would take its own again)
        $ready = Join-Path $base 'mutex_ready'; $stop = Join-Path $base 'mutex_stop'
        $holder = Start-Process -FilePath $pwshExe -WindowStyle Hidden -PassThru -ArgumentList @('-NoProfile', '-NonInteractive', '-Command',
            "`$m = [Threading.Mutex]::new(`$false, '$(Get-BuildMutexName $fr)_testasan'); `$null = `$m.WaitOne(); [IO.File]::WriteAllText('$ready', 'x'); `$t = [Diagnostics.Stopwatch]::StartNew(); while (-not (Test-Path '$stop') -and `$t.Elapsed.TotalSeconds -lt 60) { Start-Sleep -Milliseconds 100 }; `$m.ReleaseMutex()")
        $sw = [Diagnostics.Stopwatch]::StartNew(); while (-not (Test-Path $ready) -and $sw.Elapsed.TotalSeconds -lt 30) { Start-Sleep -Milliseconds 100 }
        try { Check 'Test-BuildRunning: a unit-build lock held by another process = a build runs' ((Test-Path $ready) -and (Test-BuildRunning $fr)) }
        finally { [IO.File]::WriteAllText($stop, 'x'); $null = $holder.WaitForExit(20000) }
        Check 'Test-BuildRunning: none held = none runs' (-not (Test-BuildRunning $fr))
    } else { Check 'lane.ps1 defines Get-BuildMutexName and Test-BuildRunning' $false }

    # a verified tree carried to the tip (22 Nov 2026, audit 333_ W1): a marker of any commit whose tree differs from the tip's in no
    # build input stands for the tip (the lane's own, or main's tip's from the lane that merged it); otherwise nothing is carried
    Write-Host 'verified marker carried from a tree that differs in no build input:'
    if ((Get-Command Find-CarriedMarker -ErrorAction SilentlyContinue) -and (Get-Command GitIn -ErrorAction SilentlyContinue)) {
        $EnvDir = Join-Path $base 'env'; $Main = Join-Path $EnvDir 'FLvibed'
        $cg = Join-Path $EnvDir 'FLvibed-lane-c'; $null = [IO.Directory]::CreateDirectory($cg); $null = [IO.Directory]::CreateDirectory($Main)
        function C { $o = GitIn $cg @args; if ($script:GitCode) { throw "git $($args -join ' ') failed: $($o -join ' ')" }; $o }
        $null = C init -q -b main; $null = C config user.name lane_selftest; $null = C config user.email dev@flvibed.invalid; $null = C config commit.gpgsign false
        function Put([string]$rel, [string]$text) { $p = Join-Path $cg $rel; $null = [IO.Directory]::CreateDirectory((Split-Path $p -Parent)); [IO.File]::WriteAllText($p, $text) }
        function Tip { @(C rev-parse HEAD)[0] }
        Put '.gitignore' ".lane/`n"; Put 'core/a.cpp' 'int a;'; Put 'docs/X.md' 'x'; $null = C add -A; $null = C commit -q -m base
        $x = Tip
        $okChecks = @('unit', 'fresh', 'release', 'decisions', 'module_lint', 'clock_lint', 'wait_lint' | ForEach-Object { [ordered]@{ name = $_; ran_by = 'lane.ps1'; exit = 0 } })
        function MarkerAt([string]$dir, [string]$c, $checks = $okChecks, [string]$commit = $c) {
            $null = [IO.Directory]::CreateDirectory($dir)
            [IO.File]::WriteAllText((Join-Path $dir "$c.json"), ([ordered]@{ lane = 'c'; commit = $commit; ok = $true; checks = $checks } | ConvertTo-Json -Depth 5))
        }
        MarkerAt (Join-Path $cg '.lane\verified') $x
        Put 'docs/X.md' 'y'; Put 'tests/game/net.ps1' '#'; $null = C add -A; $null = C commit -q -m docs
        $t1 = Tip
        $r = Find-CarriedMarker $cg $t1 ('0' * 40)
        $cm = if (Test-Path (Get-Marker $cg $t1)) { Get-Content (Get-Marker $cg $t1) -Raw | ConvertFrom-Json } else { $null }
        Check 'docs and a net script on top of a verified tree: carried, naming the verified commit' ($r -match 'carried to the tip' -and $cm -and $cm.commit -eq $t1 -and $cm.carried_from -eq $x -and $cm.checks.Count -eq $okChecks.Count) $r
        Put 'core/a.cpp' 'int b;'; $null = C add -A; $null = C commit -q -m cpp
        $t2 = Tip
        Check 'a build input differs from every verified tree: nothing carried' (-not (Find-CarriedMarker $cg $t2 ('0' * 40)) -and -not (Test-Path (Get-Marker $cg $t2)))
        # main's tip, verified in another lane (its marker there), and this lane's diff on it docs only
        $null = C branch -q side $t2; $null = C checkout -q side; Put 'docs/X.md' 'z'; $null = C add -A; $null = C commit -q -m 'docs on main tip'
        $t3 = Tip
        MarkerAt (Join-Path $EnvDir 'FLvibed-lane-other\.lane\verified') $t2
        $r = Find-CarriedMarker $cg $t3 $t2
        Check 'main''s tip verified in the lane that merged it + docs here: carried from main''s tip' ($r -match 'carried to the tip' -and (Get-Content (Get-Marker $cg $t3) -Raw | ConvertFrom-Json).carried_from -eq $t2) $r
        # the same from a removed lane's kept folder; a failed check, a marker naming another commit: not counted
        Put 'docs/X.md' 'w'; $null = C add -A; $null = C commit -q -m 'docs 2'; $t4 = Tip
        [IO.File]::Delete((Join-Path $EnvDir "FLvibed-lane-other\.lane\verified\$t2.json"))
        # (this lane's own markers out, the carried one of t3 too: t4 is t3 + docs, so it would count; only main's tip's remain)
        foreach ($f in [IO.Directory]::GetFiles((Join-Path $cg '.lane\verified'))) { [IO.File]::Delete($f) }
        $bad = @('unit', 'release', 'decisions', 'module_lint', 'clock_lint', 'wait_lint' | ForEach-Object { [ordered]@{ name = $_; ran_by = 'lane.ps1'; exit = $(if ($_ -eq 'release') { 1 } else { 0 }) } })
        MarkerAt (Join-Path $Main 'research\experience\lanes\other_1\verified') $t2 $bad
        MarkerAt (Join-Path $Main 'research\experience\lanes\other_2\verified') $t2 $okChecks ('9' * 40)
        Check 'a marker with a failed check, or naming another commit: not counted' (-not (Find-CarriedMarker $cg $t4 $t2) -and -not (Test-Path (Get-Marker $cg $t4)))
        MarkerAt (Join-Path $Main 'research\experience\lanes\other_3\verified') $t2
        $r = Find-CarriedMarker $cg $t4 $t2
        Check 'main''s tip''s marker kept in research\experience\lanes\ by a removal: carried' ($r -match 'carried to the tip') $r
        Put 'core/a.cpp' 'int c;'; $null = C add -A; $null = C commit -q -m 'cpp 2'; $t5 = Tip
        MarkerAt (Join-Path $Main 'research\experience\lanes\other_4\verified') ('8' * 40)
        Check 'a marker of a commit git does not have: not counted (and no error); nothing else fits: nothing carried' (-not (Find-CarriedMarker $cg $t5 ('8' * 40)) -and -not (Test-Path (Get-Marker $cg $t5)))
    } else { Check 'lane.ps1 defines Find-CarriedMarker' $false }

    # remove -Abandon keeps a lane holding a merge commit (5 Dec 2026, lane holoprox: 65 commits, 64 patches, the removal stopped):
    # a patch per commit that is no merge, and a bundle that gives the branch back exactly, merge and all
    Write-Host 'remove -Abandon''s patches and bundle (a lane holding a merge):'
    if (Get-Command Save-LaneCommits -ErrorAction SilentlyContinue) {
        $bg = Join-Path $base 'bundle_repo'; $null = [IO.Directory]::CreateDirectory($bg)
        function B { $o = GitIn $bg @args; if ($script:GitCode) { throw "git $($args -join ' ') failed: $($o -join ' ')" }; $o }
        function PutB([string]$rel, [string]$text) { [IO.File]::WriteAllText((Join-Path $bg $rel), $text) }
        $null = B init -q -b main; $null = B config user.name lane_selftest; $null = B config user.email dev@flvibed.invalid; $null = B config commit.gpgsign false
        PutB 'a.txt' 'a'; $null = B add -A; $null = B commit -q -m base
        $null = B checkout -q -b side; PutB 's.txt' 's'; $null = B add -A; $null = B commit -q -m side1
        $null = B checkout -q main; $null = B checkout -q -b lane/m; PutB 'l.txt' 'l1'; $null = B add -A; $null = B commit -q -m lane1
        $null = B merge -q --no-ff --no-edit side; PutB 'l.txt' 'l2'; $null = B add -A; $null = B commit -q -m lane2
        $null = B checkout -q main
        $tipM = @(B rev-parse lane/m)[0]
        $all = @(B log --oneline main..lane/m).Count
        $stB = Join-Path $base 'stash_m'; $null = [IO.Directory]::CreateDirectory($stB)
        $e = Save-LaneCommits $bg $stB 'lane/m' 'main'
        $np = @(Get-ChildItem -LiteralPath $stB -Filter '*.patch').Count
        Check 'a merge in the range: the commits outnumber the patches (the 5 Dec stop)' ($all -eq 4 -and $np -eq 3) "$all commits, $np patches"
        Check 'Save-LaneCommits: kept (a patch per commit that is no merge, a verified bundle)' ($e -eq '' -and (Test-Path -LiteralPath (Join-Path $stB 'branch.bundle'))) $e
        $null = B branch -D lane/m
        $null = B fetch -q (Join-Path $stB 'branch.bundle') 'lane/m:lane/m'
        Check 'the bundle gives the deleted branch back at its tip, the merge with it' ((@(B rev-parse lane/m)[0] -eq $tipM) -and (@(B rev-list --merges main..lane/m).Count -eq 1))
        $stB2 = Join-Path $base 'stash_m2'; $null = [IO.Directory]::CreateDirectory($stB2); PutB 'stray.patch' 'x'; [IO.File]::Copy((Join-Path $bg 'stray.patch'), (Join-Path $stB2 '9999-stray.patch'))
        $e2 = Save-LaneCommits $bg $stB2 'lane/m' 'main'
        Check 'a patch count that does not fit: refused' ($e2 -match 'holds 4 patch') $e2
        $e3 = Save-LaneCommits $bg (Join-Path $base 'stash_m3') 'lane/nope' 'main'
        Check 'a branch that is not there: refused' ([bool]$e3) $e3
    } else { Check 'lane.ps1 defines Save-LaneCommits' $false }

    # remove's proof that no link target lost a file, compiled (22 Nov 2026, audit 333_ W1): the same set and the same missing list
    # as the script loop; a reparse point inside is not entered
    Write-Host 'remove''s link-target snapshot (compiled = the script loop):'
    if ((Get-Command Get-Snapshot -ErrorAction SilentlyContinue) -and (Get-Command Get-MissingFiles -ErrorAction SilentlyContinue)) {
        $st = Join-Path $base 'snap'; $out = Join-Path $base 'snap_outside'
        foreach ($rel in 'a.txt', 'Sub\B.txt', 'Sub\deep\c.bin', '.hidden') { $sp = Join-Path $st $rel; $null = [IO.Directory]::CreateDirectory((Split-Path $sp -Parent)); [IO.File]::WriteAllText($sp, 'x') }
        [IO.File]::SetAttributes((Join-Path $st '.hidden'), [IO.FileAttributes]::Hidden)
        $null = [IO.Directory]::CreateDirectory($out); [IO.File]::WriteAllText((Join-Path $out 'behind_link.txt'), 'x')
        $null = New-Item -ItemType Junction -Path (Join-Path $st 'link') -Target $out
        Check 'the compiled walk is used' ([bool](Get-SnapHelper))
        $s1 = Get-Snapshot $st; $s2 = Get-Snapshot $st -Script
        Check 'the same files both ways (4, a hidden one too, none behind the junction)' ($s1.Count -eq 4 -and $s1.SetEquals($s2) -and -not @($s1 | Where-Object { $_ -match 'behind_link' }).Count) (($s1 | Sort-Object) -join ', ')
        [IO.File]::Delete((Join-Path $st 'Sub\deep\c.bin')); [IO.File]::WriteAllText((Join-Path $st 'new.txt'), 'x')
        $after = Get-Snapshot $st
        $m1 = @(Get-MissingFiles $s1 $after); $m2 = @(Get-MissingFiles $s1 $after -Script)
        Check 'a file gone is missing both ways (a new file is not); the names case-insensitive' (($m1 -join ',') -eq '\Sub\deep\c.bin' -and ($m2 -join ',') -eq '\Sub\deep\c.bin' -and $after.Contains('\SUB\B.TXT')) "$($m1 -join ',') / $($m2 -join ',')"
        # the same lists from the Everything index (5 Dec 2026: es.exe, the walk the fallback)
        Write-Host 'remove''s link-target lists from the Everything index (es.exe; the walk the fallback):'
        $script:EsExe = $null; $env:FLVIBED_ES_EXE = ''
        if (-not (Get-Command Get-TargetLists -ErrorAction SilentlyContinue)) { Check 'lane.ps1 defines Get-TargetLists, Get-EsLists, Sync-EsIndex' $false }
        elseif (-not (Get-EsExe)) { Write-Host '  skip  no es.exe on this machine: the index checks not run (remove walks)' }
        elseif (-not ($ev = Invoke-Es @('-get-everything-version') 10000) -or $ev.Code) { Write-Host '  skip  Everything does not answer es.exe: the index checks not run (remove walks)' }
        else {
            $synced = Sync-EsIndex $base
            Check 'Sync-EsIndex: the index catches up with a file written now' $synced
            $ix = Get-EsSnapshot $st
            Check 'cross-check: the index''s list of a small folder = the walk''s (a hidden file in, nothing behind the junction)' ($null -ne $ix -and $ix.SetEquals((Get-Snapshot $st))) "$(if ($ix) { ($ix | Sort-Object) -join ', ' } else { 'no list' })"
            # an index list naming files the disk no longer has (an index behind a delete): refused, the target walked
            $ghost = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase); foreach ($x0 in (Get-Snapshot $st)) { $null = $ghost.Add($x0) }
            $okDisk = [FLvibedLaneEsList]::OnDisk($st, $ghost, 256); $null = $ghost.Add('\gone_meanwhile.txt')
            Check 'an index list is spot-checked on the disk: a listed file that is gone refuses it' ($okDisk -and -not [FLvibedLaneEsList]::OnDisk($st, $ghost, 256))
            # the ordering the sync relies on: files deleted just before it are gone from the index once it returns (three rounds)
            $big = Join-Path $base 'snap_big'; $null = [IO.Directory]::CreateDirectory((Join-Path $big 'd'))
            for ($i = 0; $i -lt 300; $i++) { [IO.File]::WriteAllText((Join-Path $big "d\f$i.txt"), 'x') }
            $rounds = @(); $prev = $null
            foreach ($k in 0..2) {
                $ok1 = Sync-EsIndex $base; $b4 = Get-EsSnapshot $big
                for ($i = $k * 100; $i -lt ($k + 1) * 100; $i++) { [IO.File]::Delete((Join-Path $big "d\f$i.txt")) }
                $ok2 = Sync-EsIndex $base; $af = Get-EsSnapshot $big
                $rounds += "round ${k}: sync $ok1/$ok2, $(if ($b4) { $b4.Count } else { 'none' }) -> $(if ($af) { $af.Count } else { 'none' }), missing $(if ($b4 -and $af) { @(Get-MissingFiles $b4 $af).Count } else { '?' })"
            }
            $okR = @($rounds | Where-Object { $_ -match 'sync True/True, \d+ -> \d+, missing 100$' }).Count -eq 3
            Check 'a delete just before the sync is in the index after it: 100 missing each round' $okR
            if (-not $okR) { Write-Host "        $($rounds -join '; ')" }
            $sz = Join-Path $big 's'; $null = [IO.Directory]::CreateDirectory($sz); foreach ($i in 1..3) { [IO.File]::WriteAllText((Join-Path $sz "s$i.bin"), ('y' * 100)) }
            $null = Sync-EsIndex $base
            # several targets in one export (their common parent), one of them inside another: each its own list, = the walk's
            $three = @($st, (Join-Path $big 'd'), $sz, $big)
            $tl = Get-TargetLists $three $three
            $same = @($three | Where-Object { $tl.How[$_] -eq 'index' -and $tl.Sets[$_].SetEquals((Get-Snapshot $_)) })
            Check 'Get-TargetLists: four folders (one inside another) from one export, each = its walk' ($same.Count -eq 4) "$(($three | ForEach-Object { "$($tl.How[$_]) $($tl.Sets[$_].Count)" }) -join '; ')"
            $tl = Get-TargetLists $three @($st)
            Check 'Get-TargetLists: a folder not offered to the index is walked' ($tl.How[$st] -eq 'index' -and $tl.How[$sz] -eq 'walk' -and $tl.Sets[$sz].Count -eq 3)
            $r = Invoke-Es @('-get-total-size', '/a-d', '-path', $sz)
            Check 'Get-TreeBytes = the files'' bytes, and the index says the same' ((Get-TreeBytes $sz) -eq 300 -and $r.Out -eq '300') "$($r.Out)"
        }
        # no es.exe, or an es.exe that fails: the walk, the same list
        $env:FLVIBED_ES_EXE = 'none'; $script:EsExe = $null
        $fb = Get-TargetLists @($st) @($st)
        Check 'no es.exe: Sync-EsIndex false, the list walked and the same' (-not (Sync-EsIndex $base) -and $fb.How[$st] -eq 'walk' -and $fb.Sets[$st].SetEquals((Get-Snapshot $st)))
        $env:FLVIBED_ES_EXE = Join-Path $env:SystemRoot 'System32\PING.EXE'; $script:EsExe = $null   # (exits 1 on es.exe's arguments)
        $fb = Get-TargetLists @($st) @($st)
        Check 'an es.exe that fails: Sync-EsIndex false, Get-EsSnapshot none, the list walked' (-not (Sync-EsIndex $base) -and $null -eq (Get-EsSnapshot $st) -and $fb.How[$st] -eq 'walk' -and $fb.Sets[$st].SetEquals((Get-Snapshot $st)))
        $env:FLVIBED_ES_EXE = ''; $script:EsExe = $null
        Check 'remove takes both lists through Get-TargetLists, syncing the index before each' ((Get-Content -LiteralPath $lane -Raw) -match '(?s)Sync-EsIndex \$near\)\s*\r?\n\s*\$tl = Get-TargetLists .*?Sync-EsIndex \$near\)\s*\r?\n\s*\$al = Get-TargetLists')
        [IO.Directory]::Delete((Join-Path $st 'link'), $false)
    } else { Check 'lane.ps1 defines Get-Snapshot and Get-MissingFiles' $false }

    # remove's open check (5 Dec 2026, unit LANEGO: a write open, no virus scan of every file): every holder still refuses it
    Write-Host 'remove''s open check (Test-FileFree):'
    if (Get-Command Test-FileFree -ErrorAction SilentlyContinue) {
        $ff = Join-Path $base 'free'; $null = [IO.Directory]::CreateDirectory($ff)
        $fp = @{}; foreach ($k in 'free', 'ro', 'reader', 'readerAll', 'writerAll') { $fp[$k] = Join-Path $ff "$k.txt"; [IO.File]::WriteAllText($fp[$k], 'x') }
        [IO.File]::SetAttributes($fp.ro, [IO.FileAttributes]::ReadOnly)
        Check 'a file nobody holds is free' (Test-FileFree $fp.free)
        Check 'a read-only file nobody holds is free' (Test-FileFree $fp.ro)
        # (its own ping: the one above has ended by now)
        $img = Join-Path $ff 'ping.exe'; [IO.File]::Copy((Join-Path $env:SystemRoot 'System32\PING.EXE'), $img)
        $pi = Start-Process -FilePath $img -ArgumentList '-n 30 127.0.0.1' -WindowStyle Hidden -PassThru
        try {
            $t = [Diagnostics.Stopwatch]::StartNew()
            while (-not (Get-CimInstance Win32_Process -Filter "ProcessId=$($pi.Id)") -and $t.Elapsed.TotalSeconds -lt 10) { Start-Sleep -Milliseconds 100 }
            Check 'a running program''s image is held' (-not $pi.HasExited -and -not (Test-FileFree $img))
        } finally { if (-not $pi.HasExited) { Stop-Process -Id $pi.Id -Force }; $pi.WaitForExit(5000) | Out-Null }
        Check 'its image is free once the program has ended' (Test-FileFree $img)
        $h = @([IO.File]::Open($fp.reader, 'Open', 'Read', 'Read'), [IO.File]::Open($fp.readerAll, 'Open', 'Read', 'ReadWrite, Delete'), [IO.File]::Open($fp.writerAll, 'Open', 'ReadWrite', 'ReadWrite, Delete'), [IO.File]::Open($fp.ro, 'Open', 'Read', 'Read'))
        try {
            Check 'a reader (share Read) holds it' (-not (Test-FileFree $fp.reader))
            Check 'a reader sharing everything holds it' (-not (Test-FileFree $fp.readerAll))
            Check 'a writer sharing everything holds it' (-not (Test-FileFree $fp.writerAll))
            Check 'a read-only file with a reader is held' (-not (Test-FileFree $fp.ro))
        } finally { foreach ($x0 in $h) { $x0.Dispose() } }
        Check 'free again once the handles are closed' ((Test-FileFree $fp.reader) -and (Test-FileFree $fp.writerAll))
    } else { Check 'lane.ps1 defines Test-FileFree' $false }
} finally {
    if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }
    $p.WaitForExit(5000) | Out-Null
    # (git writes its object files read-only: the rebase check's repository)
    foreach ($f in [IO.Directory]::EnumerateFiles($base, '*', [IO.SearchOption]::AllDirectories)) { [IO.File]::SetAttributes($f, [IO.FileAttributes]::Normal) }
    [IO.Directory]::Delete($base, $true)
}
if ($fails) { Write-Host "FAIL: $fails check(s)"; exit 1 }
Write-Host 'PASS'
exit 0
