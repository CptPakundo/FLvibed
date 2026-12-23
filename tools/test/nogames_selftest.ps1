# nogames_selftest.ps1 - the no-games mode's own check (tools\test\nogames.ps1; the maintainer, 22 Nov 2026). Starts no game, ever.
#   1. Coverage: every tracked script or program under tools\ and tests\ (the Claude harness aside: its hook has its own test,
#      tools\ai\hooks\test_hooks.js "guard no-games") that holds a process-start primitive is in one of three lists below: a
#      START PATH (it starts a game process; it must carry the check), a HELPER whose every caller is a start path, or OTHER (what
#      it starts instead, named). A new file with a primitive, a listed file that is gone, a start path without its check, and a
#      line that starts Freelancer.exe / FLServer.exe outside a start path (unless it is a named stand-in) all fail.
#   2. Every start path refuses while a flag exists (the refusal names the flag's words) and passes without one, by the test
#      switch FLVIBED_NOGAMES_TEST (nogames.ps1's header: the dry run ends the process at the check, before anything starts).
#      The real flag, when present, refuses as well (no switch). No game process appears during the run.
#   tools\test\nogames_selftest.ps1 [-CoverageOnly]          exit 0 = PASS
param([switch]$CoverageOnly)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$script:bad = 0; $script:n = 0
function Check([bool]$ok, [string]$what, [string]$detail = '') {
    $script:n++
    if ($ok) { "ok   $what" } else { $script:bad++; "FAIL $what$(if ($detail) { "`n       $detail" })" }
}

# ---------------------------------------------------------------- 1. coverage
# START PATHS: file -> the check it must carry
$startPaths = [ordered]@{
    'tools/test/deploy.ps1'                    = 'Assert-FLGamesAllowed'      # Freelancer.exe (StartInactive / Start-Process); every harness, test, bench and gate start goes through it
    'tools/bench/engine/e0_probe.ps1'  = 'Assert-FLGamesAllowed'      # the engine (E0Watch::StartEngine)
    'tools/bench/engine/e1_walk.ps1'   = 'Assert-FLGamesAllowed'
    'tools/bench/engine/e3_flight.ps1' = 'Assert-FLGamesAllowed'
    'tools/bench/engine/b9_faults.ps1' = 'Assert-FLGamesAllowed'      # the fault watch's runner (E0Watch::StartEngine)
    'tools/bench/classic/prove_game.ps1' = 'Assert-FLGamesAllowed'    # flbench prove's game half: the copies, the engine walks (each again through its own check)
    'tools/setup/round_trip.ps1'          = 'Assert-FLGamesAllowed'      # the installed game (FLVRoundTrip::StartInactive)
    'tools/test/mptest/mptest.ps1'             = 'Assert-FLGamesAllowed'      # FLServer.exe through flmplaunch.exe (Start-FLMpServer); clients through deploy.ps1
    'tools/test/mptest/flmplaunch.cpp'         = 'NoGamesFlag()'              # the launcher itself (CreateProcessA of its argument)
    'tools/test/nets.ps1'                      = 'Stop-ForNoGames'            # the game nets (their starts go through deploy.ps1 again)
    'tools/test/smoke.ps1'                     = 'Assert-FLGamesAllowed'      # the smoke test (its purpose smoke-test): nets.ps1 and deploy.ps1 check again below it
    'tools/bench/engine/world.ps1'             = 'Assert-FLGamesAllowed'      # route 1's world (purpose route1_world; WorldHost::Start), run by flbench world only
    'tools/bench/engine/live_model.ps1'        = 'Assert-FLGamesAllowed'      # the held hidden copy behind flbench live (E0Watch::StartEngine; its check is at line 58, before any start)
    'tools/bench/engine/press_drive.ps1'       = 'Assert-FLGamesAllowed'      # the press driver's held game (E0Watch::StartEngine; its check before any start); with -World it starts nothing (route 1's world, flbench world's drive verb: parent and pid checked)
}
# HELPERS: file -> the call whose every caller must be a start path
$helpers = [ordered]@{ 'tools/bench/engine/e0_watch.cs' = '::StartEngine('; 'tools/bench/engine/world_host.cs' = 'WorldHost]::Start(' }
# OTHER: file -> what it starts (no game)
$other = [ordered]@{
    'tests/game/bench_hot.ps1' = 'flbench (the bench server)'; 'tests/game/bench_parity.ps1' = 'flbench serve'; 'tests/unit/main.cpp' = 'the unit test exe itself (child cases)'
    'tools/test/changes.py' = 'git'; 'tools/research/docindex.py' = 'git'; 'tools/build/docrefs.py' = 'git'; 'tools/test/map_paths.py' = 'git'
    'tools/test/module_lint.py' = 'git'; 'tools/test/move_check.py' = 'git'; 'tools/test/path_check.py' = 'git'; 'tools/build/private_check.py' = 'git'
    'tools/test/flexitwatch_selftest.ps1' = 'pwsh and a copy of ping.exe standing in for the game'; 'tools/test/flshots.ps1' = 'ffmpeg (the screenshot sampler)'
    'tools/research/ghidra/mcp_launch.js' = 'the Ghidra MCP server'; 'tools/test/harness/flmachine_selftest.ps1' = 'pwsh CPU burners'
    'tools/test/harness/flsweep.ps1' = 'pwsh sweep workers (each starts its game through deploy.ps1)'; 'tools/test/harness/mousegain/raw_selfcheck.ps1' = 'pwsh (the recorder)'
    'tools/bench/app/bench_app.ps1' = 'the browser and flbench serve'; 'tools/bench/backdrop.py' = 'ffprobe / ffmpeg'; 'tools/bench/core/hot.cpp' = 'the compiler (hot reload)'
    'tools/bench/classic/install.cpp' = 'pwsh: flbench prove''s game half, tools/bench/classic/prove_game.ps1 (a start path: its check decides)'
    'tests/game/bench_press.ps1' = 'flbench serve (the presses go to it)'; 'tests/game/bench_decisions.ps1' = 'flbench core --decisions (the bench, no game)';'tests/game/hud_sizes_pass.py' = 'flbench core (the bench, no game)'
    'tools/bench/live.h' = 'pwsh: tools/bench/engine/live_model.ps1 (a start path: its check decides)'
    'tools/bench/rules.h' = 'pwsh via benchlive::Spawn: the live script (tools/bench/engine/live_model.ps1 or press_drive.ps1, start paths: their check decides)'
    'tools/bench/situation.cpp' = 'ffmpeg (the video encode)'
    'tools/build/benchinc.ps1' = 'the compiler'
    'tools/bench/world_mcp.js' = 'flbench world (route 1: its start goes through world.ps1, whose check decides)'
    'tools/bench/looklive.cpp' = 'flbench itself again: its world host and calls (route 1: its start goes through world.ps1, whose check decides)'
    'tools/bench/world/world.cpp' = 'flworld itself again, held (run / fan): hosts the install''s Common, Server and Content DLLs, starts no Freelancer.exe'
    'tools/bench/world.cpp' = 'pwsh: route 1''s world script, tools/bench/engine/world.ps1 (a start path: its check decides); its drive verb, press_drive.ps1 -World (on a started world: no start)'
    'tools/bench/engine/world_nets.ps1' = 'flbench world (route 1: its start goes through world.ps1, whose check decides)'
    'tests/game/fit_checkout.py' = 'flbench world --call (a started world''s verbs; a start goes through world.ps1, whose check decides)'
    'tools/bench/engine/dockcam_sweep.py' = 'flbench world --call (the same)'; 'tools/test/harness/hud_hang.ps1' = 'flbench world --host and its calls (the same)'
    'tools/bench/engine/caption_clip.py' = 'ffmpeg'; 'tools/bench/film.cpp' = 'ffmpeg'
    'tools/bench/files.cpp' = 'icacls.exe, cmd mklink and flbench itself (the file-writing proofs)'
    'tools/bench/web/drive_places.js' = 'a headless browser, taskkill on its own'
    'tools/bench/classic/nofocus.h' = 'flbench itself again, detached (WMI Win32_Process.Create; CreateProcessW on the private desktop)'
    'tests/game/bench_prove_tree.ps1' = 'flbench prove --tree-test (its stand-in tree, no game)'; 'tests/game/bench_prove_tree_child.ps1' = 'pwsh walks and a waiting ping.exe standing in for the game'
    'tests/game/bench_nofocus.ps1' = 'flbench serve and flbench classic draws (the focus watcher)'; 'tools/bench/web/shoot_window.js' = 'a headless browser'
    'tools/bench/keep.py' = 'python (ui_meta.py)'; 'tools/bench/classic/parts_judge_selftest.py' = 'python (classic_compare.py, parts_judge.py on a made frame)'
'tools/bench/scene_check.py' = 'git, flbench, pwsh (nets.ps1 -Plan / its own selftest)'
    'tools/bench/serve.cpp' = 'keep.py'; 'tools/bench/test_replayer.js' = 'node / flbench'; 'tools/bench/web/drive_window.js' = 'the browser'
    'tools/setup/install-hde.ps1' = 'the HDE installer, reg.exe'; 'tools/test/lane.ps1' = 'pwsh (its own background steps)'
    'tools/test/lane_selftest.ps1' = 'ping.exe, tail.exe, pwsh stand-ins'; 'tools/research/legtable.js' = 'git'; 'tools/build/logo/make_logo.py' = 'a headless browser'
    'tools/test/nets_selftest.ps1' = 'pwsh, cmd, ping.exe (and a ping copy named Freelancer.exe: a stand-in)'
    'tools/setup/setup.cpp' = 'itself elevated (runas), the uninstaller'; 'tools/setup/test_setup.ps1' = 'the setup exe and a timeout.exe copy named Freelancer.exe (a stand-in)'
    'tools/research/spawnsim/validate.py' = 'the spawn simulator'; 'tools/test/train_selftest.ps1' = 'pwsh'; 'tools/build/ubsan/compile.ps1' = 'the compiler'
}
# lines that name a game exe beside a start word outside a start path, read and found to start no game: the stand-ins (copies of
# system tools, renamed) and a reader
$standIns = @{
    'tools/test/nets_selftest.ps1' = 'a ping.exe copy named Freelancer.exe'; 'tools/setup/test_setup.ps1' = 'a timeout.exe copy named Freelancer.exe'
    'tools/test/flexitwatch_selftest.ps1' = 'a ping.exe copy'; 'tools/test/fldata.ps1' = 'reads the exe''s bytes (& $rd: a byte reader), Set-FLInstanceDisplay'
}

$prim = 'Start-Process|\bsaps\b|CreateProcess[AW]?\s*\(|ShellExecute(Ex)?[AW]?\s*\(|Process\]::Start|ProcessStartInfo|subprocess\.|child_process|\bspawn(Sync)?\(|execFile|StartInactive\(|StartEngine\(|WinExec\(|Invoke-Item|os\.system|os\.startfile|_popen|\bsystem\('
# (this file aside: its lists and stand-in scripts name every primitive and start path; it starts none, and no game)
$files = @(& git -C $root ls-files -- tools tests | Where-Object { $_ -notmatch '^tools/ai/' -and $_ -ne 'tools/test/nogames_selftest.ps1' -and $_ -match '\.(ps1|psm1|cs|js|py|cpp|h|cmd|bat|sh)$' })
Check ($LASTEXITCODE -eq 0 -and $files.Count -gt 100) "git lists the tracked tools and tests ($($files.Count) files)"
$text = @{}
foreach ($f in $files) { $p = Join-Path $root $f; if (Test-Path -LiteralPath $p) { $text[$f] = [IO.File]::ReadAllText($p) } }
$withPrim = @($files | Where-Object { $text[$_] -and $text[$_] -match $prim })
foreach ($f in $withPrim) {
    if ($startPaths.Contains($f)) { Check ($text[$f].Contains($startPaths[$f])) "start path $f carries its check ($($startPaths[$f]))" }
    elseif ($helpers.Contains($f)) {
        $tok = $helpers[$f]
        $callers = @($files | Where-Object { $_ -ne $f -and $text[$_] -and $text[$_].Contains($tok) })
        $loose = @($callers | Where-Object { -not $startPaths.Contains($_) })
        Check ($callers.Count -and -not $loose.Count) "helper $f ($tok): every caller is a checked start path ($($callers -join ', '))" "not a start path: $($loose -join ', ')"
    }
    elseif (-not $other.Contains($f)) { Check $false "a process-start primitive in $f, in no list: add it as a START PATH (with the check) or as OTHER (what it starts)" }
}
Check ($withPrim.Count -ge 40) "$($withPrim.Count) files hold a process-start primitive, every one listed"
foreach ($f in @($startPaths.Keys) + @($helpers.Keys) + @($other.Keys)) { if (-not $text.ContainsKey($f)) { Check $false "listed file $f is gone (or untracked): update the list" } }
# a line naming the game's exe beside a start (the call operator on it, Start-Process, CreateProcess, the launchers)
$exeStart = '(?i)(Freelancer|FLServer)\.exe.*(&\s*[$"''(]|Start-Process|StartInactive|StartEngine|CreateProcess|Process\]::Start|flmplaunch)|(&\s*[$"''(]|Start-Process|StartInactive|StartEngine|CreateProcess|Process\]::Start).*(Freelancer|FLServer)\.exe'
$exeLines = foreach ($f in $files) {
    if (-not $text[$f]) { continue }
    $i = 0
    foreach ($l in ($text[$f] -split "`n")) { $i++; if ($l -notmatch '^\s*(#|//|rem\b)' -and $l -match $exeStart) { [pscustomobject]@{ F = $f; L = $i; T = $l.Trim() } } }
}
$loose = @($exeLines | Where-Object { -not $startPaths.Contains($_.F) -and -not $standIns.ContainsKey($_.F) })
# every start path carries its check, whether or not it holds a primitive itself (mptest.ps1 runs the launcher by the call operator)
foreach ($f in $startPaths.Keys) { if ($text[$f] -and $withPrim -notcontains $f) { Check ($text[$f].Contains($startPaths[$f])) "start path $f carries its check ($($startPaths[$f]))" } }
Check (-not $loose.Count) "every line that starts Freelancer.exe / FLServer.exe is in a checked start path or a named stand-in ($(@($exeLines).Count) lines)" (($loose | Select-Object -First 5 | ForEach-Object { "$($_.F):$($_.L) $($_.T)" }) -join "`n       ")
if ($CoverageOnly) { "nogames selftest: $(if ($bad) { "FAIL ($bad of $n)" } else { "PASS ($n checks, coverage only)" })"; exit [int][bool]$bad }

# ---------------------------------------------------------------- 2. refusal and dry run
$games = { @(Get-Process -Name Freelancer, FLServer -ErrorAction SilentlyContinue | ForEach-Object Id) }
$before = & $games
$tmp = Join-Path ([IO.Path]::GetTempPath()) "flv_nogames_$PID"
$null = [IO.Directory]::CreateDirectory($tmp)
$on = Join-Path $tmp 'on.flag'; [IO.File]::WriteAllText($on, "TEST FLAG: the selftest's words`n")
$off = Join-Path $tmp 'absent.flag'
$pw = (Get-Process -Id $PID).Path
$q = { param($s) "'" + ($s -replace "'", "''") + "'" }
$cases = [ordered]@{
    'deploy.ps1'            = "& $(& $q (Join-Path $root 'tools\test\deploy.ps1')) -Background -NoBuild -Release -Instance 19"
    'e0_probe.ps1'          = "& $(& $q (Join-Path $root 'tools\bench\engine\e0_probe.ps1')) -Instance 19"
    'e1_walk.ps1'           = "& $(& $q (Join-Path $root 'tools\bench\engine\e1_walk.ps1')) -Instance 19"
    'e3_flight.ps1'         = "& $(& $q (Join-Path $root 'tools\bench\engine\e3_flight.ps1')) -Instance 19"
    'b9_faults.ps1'         = "& $(& $q (Join-Path $root 'tools\bench\engine\b9_faults.ps1')) -Instance 19 -Scenario hold"
    'round_trip.ps1'        = "& $(& $q (Join-Path $root 'tools\setup\round_trip.ps1')) -Channel 19"
    'mptest Start-FLMpServer' = ". $(& $q (Join-Path $root 'tools\test\mptest\mptest.ps1')); Start-FLMpServer"
    'prove_game.ps1'        = "& $(& $q (Join-Path $root 'tools\bench\classic\prove_game.ps1')) -Folder x -Key 0123456789abcdef -Store $(& $q (Join-Path $tmp 'store'))"
    'smoke.ps1'             = "& $(& $q (Join-Path $root 'tools\test\smoke.ps1'))"
    'world.ps1'             = "& $(& $q (Join-Path $root 'tools\bench\engine\world.ps1')) -Op start -World w19_0"
}
# the scoped exception (the maintainer, 23 Nov 2026: "Yes, start proofs"): test flags with an EXCEPTION line
$exOn = Join-Path $tmp 'except.flag'
[IO.File]::WriteAllText($exOn, "TEST FLAG: the selftest's words`nEXCEPTION flbench-prove, bench-takeover: the selftest, 23 Nov 2026: `"Yes, start proofs`"`n")
$exTake = Join-Path $tmp 'except_take.flag'
[IO.File]::WriteAllText($exTake, "TEST FLAG: the selftest's words`nEXCEPTION bench-takeover: the selftest, 23 Nov 2026: `"Yes, start proofs`"`n")
$exBad = Join-Path $tmp 'except_bad.flag'
[IO.File]::WriteAllText($exBad, "TEST FLAG: the selftest's words`nEXCEPTION flbench-prove, bench-takeover: the maintainer said yes`n")
# nets.ps1 starts no game itself: with a flag it stops a game net before its preflight; without one (the switch) it goes on, and
# the net (a script that does not exist, so the preflight ends the run at once) would meet its start path's own check
$netsCmd = "& $(& $q (Join-Path $root 'tools\test\nets.ps1')) -Lane $(& $q $root) -Run 'tests\game\nogames_absent.ps1 -Instance 19' -Out $(& $q (Join-Path $tmp 'nets.log'))"
function Invoke-Case([string]$cmd, [string]$flag) {
    $old = $env:FLVIBED_NOGAMES_TEST
    try {
        if ($flag) { $env:FLVIBED_NOGAMES_TEST = $flag } else { Remove-Item Env:FLVIBED_NOGAMES_TEST -ErrorAction SilentlyContinue }
        $out = (& $pw -NoProfile -NonInteractive -Command $cmd 2>&1 | Out-String)
        [pscustomobject]@{ Code = $LASTEXITCODE; Out = $out }
    } finally { if ($null -eq $old) { Remove-Item Env:FLVIBED_NOGAMES_TEST -ErrorAction SilentlyContinue } else { $env:FLVIBED_NOGAMES_TEST = $old } }
}
$short = { param($s) (($s -replace '\s+', ' ').Trim() | ForEach-Object { $_.Substring(0, [Math]::Min(300, $_.Length)) }) }
try {
    foreach ($k in $cases.Keys) {
        $r = Invoke-Case $cases[$k] $on
        Check ($r.Code -ne 0 -and $r.Out -match 'REFUSED \(no-games mode\)' -and $r.Out -match 'TEST FLAG') "$k refuses while a flag exists (exit $($r.Code), the flag's words in the refusal)" (& $short $r.Out)
        $r = Invoke-Case $cases[$k] $off
        Check ($r.Code -eq 0 -and $r.Out -match 'NOGAMES ALLOWED \(dry run\)') "$k passes without a flag (dry run: ended at the check, nothing started)" (& $short $r.Out)
    }
    # ---- the scoped exception: one rule for the flag's line (nogames.ps1 here, guard.js in test_hooks.js: the same lines)
    . (Join-Path $root 'tools\test\nogames.ps1')
    foreach ($t in @(@('EXCEPTION flbench-prove, bench-takeover: the maintainer, 23 Nov 2026: "Yes, start proofs"', 'flbench-prove,bench-takeover'),
                     @('EXCEPTION flbench-prove: the maintainer said yes', ''), @('EXCEPTION flbench-prove: "Yes, start proofs"', ''),
                     @('EXCEPTION deploy, flbench-prove: the maintainer, 23 Nov 2026: "Yes, start proofs"', 'flbench-prove'),
                     @('  EXCEPTION everything: the maintainer, 23 Nov 2026: "Yes"', ''), @('NO GAME INSTANCES until the bench is fully built.', ''))) {
        $got = (Get-FLNoGamesExceptions $t[0]) -join ','
        Check ($got -eq $t[1]) "the exception line '$($t[0])' grants '$($t[1])'" "got '$got'"
    }
    # the ancestor test: PowerShell running the script as its own -File, nothing else
    $sf = Join-Path $root 'tools\test\smoke.ps1'
    foreach ($t in @(@('pwsh.exe', "`"C:\Program Files\PowerShell\7\pwsh.exe`" -NoProfile -File `"$sf`"", $true),
                     @('powershell.exe', "powershell -nop -ExecutionPolicy Bypass -File `"$sf`"", $true),
                     @('pwsh.exe', "pwsh -NoLogo `"$sf`"", $true),
                     @('pwsh.exe', "pwsh -Command `"& 'deploy.ps1' -Instance 5; #`" -File `"$sf`"", $false),
                     @('pwsh.exe', "pwsh -c x -File `"$sf`"", $false),
                     @('pwsh.exe', "pwsh -File `"$(Join-Path $root 'tools\test\deploy.ps1')`" -File `"$sf`"", $false),
                     @('cmd.exe', "cmd /c pwsh -File `"$sf`"", $false),
                     @('pwsh.exe', "pwsh -Unknown -File `"$sf`"", $false))) {
        Check ((Test-FLScriptHost $t[0] $t[1] $sf) -eq $t[2]) "the ancestor test: $($t[0]) '$($t[1] -replace [regex]::Escape($root), '<co>')' -> $($t[2])" ''
    }
    # every other start path still refuses with the exception granted (none of them is a purpose's script)
    foreach ($k in $cases.Keys) {
        $r = Invoke-Case $cases[$k] $exOn
        Check ($r.Code -ne 0 -and $r.Out -match 'REFUSED \(no-games mode\)' -and $r.Out -match 'admits only: flbench-prove, bench-takeover') "$k refuses with the exception granted (run by hand, not by its purpose)" (& $short $r.Out)
    }
    # the takeover's path: a stand-in checkout whose tools\bench\takeover.ps1 makes the one check (the real script is not built)
    $co = Join-Path $tmp 'co'
    $null = [IO.Directory]::CreateDirectory((Join-Path $co 'tools\bench')); $null = [IO.Directory]::CreateDirectory((Join-Path $co 'tools\test'))
    Copy-Item -LiteralPath (Join-Path $root 'tools\test\nogames.ps1') (Join-Path $co 'tools\test\nogames.ps1')
    [IO.File]::WriteAllText((Join-Path $co 'tools\bench\takeover.ps1'), ". (Join-Path `$PSScriptRoot '..\test\nogames.ps1'); Assert-FLGamesAllowed 'the takeover stand-in'`n")
    [IO.File]::WriteAllText((Join-Path $co 'tools\bench\other.ps1'), ". (Join-Path `$PSScriptRoot '..\test\nogames.ps1'); Assert-FLGamesAllowed 'another script'`n")
    $take = "& $(& $q (Join-Path $co 'tools\bench\takeover.ps1'))"
    $r = Invoke-Case $take $exOn
    Check ($r.Code -eq 0 -and $r.Out -match 'NOGAMES ALLOWED \(dry run, exception bench-takeover\)') 'the takeover script passes with the bench-takeover exception (dry run)' (& $short $r.Out)
    $r = Invoke-Case $take $on
    Check ($r.Code -ne 0 -and $r.Out -match 'REFUSED \(no-games mode\)') 'the takeover script refuses with no exception' (& $short $r.Out)
    $r = Invoke-Case $take $exBad
    Check ($r.Code -ne 0 -and $r.Out -match 'REFUSED \(no-games mode\)') 'the takeover script refuses when the exception line has no quoted word with its date' (& $short $r.Out)
    # the smoke test's purpose (the maintainer, 25 Nov 2026): granted by its own line only; its check is its first statement
    $exSmoke = Join-Path $tmp 'except_smoke.flag'
    [IO.File]::WriteAllText($exSmoke, "TEST FLAG: the selftest's words`nEXCEPTION smoke-test: the selftest, 25 Nov 2026: `"Allow one smoke test`"`n")
    $r = Invoke-Case $cases['smoke.ps1'] $exSmoke
    Check ($r.Code -eq 0 -and $r.Out -match 'NOGAMES ALLOWED \(dry run, exception smoke-test\)') 'smoke.ps1 passes with the smoke-test exception (dry run: nothing built or started)' (& $short $r.Out)
    $r = Invoke-Case $take $exSmoke
    Check ($r.Code -ne 0 -and $r.Out -match 'REFUSED \(no-games mode\)') 'the takeover script refuses with only the smoke-test exception' (& $short $r.Out)
    $r = Invoke-Case "& $(& $q (Join-Path $co 'tools\bench\other.ps1'))" $exOn
    Check ($r.Code -ne 0 -and $r.Out -match 'REFUSED \(no-games mode\)') 'another script beside it refuses with the exception granted' (& $short $r.Out)
    # flbench prove end to end: flbench.exe (detached) starts prove_game.ps1, whose check passes only by the flbench-prove exception
    $fb = Join-Path $root 'build\bench\flbench.exe'
    $inst = Join-Path $root 'Install\Freelancer HD Edition'
    if ((Test-Path -LiteralPath $fb) -and (Test-Path -LiteralPath (Join-Path $inst 'EXE\Freelancer.exe'))) {
        $prove = "& $(& $q $fb) prove $(& $q $inst); exit `$LASTEXITCODE"
        $r = Invoke-Case $prove $exOn
        Check ($r.Code -eq 0 -and $r.Out -match 'NOGAMES ALLOWED \(dry run, exception flbench-prove\): flbench prove') 'flbench prove passes with the flbench-prove exception (dry run: ended at the check, nothing copied or started)' (& $short $r.Out)
        $r = Invoke-Case $prove $exTake
        Check ($r.Code -eq 7 -and $r.Out -match 'REFUSED \(no-games mode\)') 'flbench prove refuses (exit 7) when the exception grants only the takeover' (& $short $r.Out)
        $r = Invoke-Case $prove $on
        Check ($r.Code -eq 7 -and $r.Out -match 'REFUSED \(no-games mode\)' -and $r.Out -match 'TEST FLAG') 'flbench prove refuses (exit 7) with no exception' (& $short $r.Out)
        $r = Invoke-Case $prove $exBad
        Check ($r.Code -eq 7 -and $r.Out -match 'REFUSED \(no-games mode\)') 'flbench prove refuses (exit 7) with an exception line lacking its date and words' (& $short $r.Out)
    } else { "skip flbench prove end to end: no $fb (tools\build\buildlock.ps1 bench) or no test install" }
    # route 1's world end to end (the maintainer, 5 Dec 2026, "This is route 1"): flbench world starts world.ps1, whose check passes only
    # by the route1_world exception; the same script by hand refuses with that exception; no other purpose admits it
    if (Test-Path -LiteralPath $fb) {
        $exWorld = Join-Path $tmp 'except_world.flag'
        [IO.File]::WriteAllText($exWorld, "TEST FLAG: the selftest's words`nEXCEPTION route1_world: the selftest, 5 Dec 2026: `"This is route 1`"`n")
        $ws = Join-Path $tmp 'world.txt'; [IO.File]::WriteAllText($ws, "start 0`n")
        $world = "& $(& $q $fb) world $(& $q $ws) --instance 19; exit `$LASTEXITCODE"
        $r = Invoke-Case $world $exWorld
        Check ($r.Out -match 'NOGAMES ALLOWED \(dry run, exception route1_world\): tools\\bench\\engine\\world.ps1 -Op start') 'flbench world passes with the route1_world exception (dry run: ended at the check, nothing started)' (& $short $r.Out)
        $r = Invoke-Case $world $exOn
        Check ($r.Code -eq 7 -and $r.Out -match 'REFUSED \(no-games mode\)') 'flbench world refuses (exit 7) when the exception grants only flbench-prove and the takeover' (& $short $r.Out)
        $r = Invoke-Case $world $on
        Check ($r.Code -eq 7 -and $r.Out -match 'REFUSED \(no-games mode\)' -and $r.Out -match 'TEST FLAG') 'flbench world refuses (exit 7) with no exception' (& $short $r.Out)
        $r = Invoke-Case $cases['world.ps1'] $exWorld
        Check ($r.Code -ne 0 -and $r.Out -match 'REFUSED \(no-games mode\)' -and $r.Out -match 'admits only: route1_world') 'world.ps1 by hand refuses with the route1_world exception (not started by flbench)' (& $short $r.Out)
        foreach ($k in 'deploy.ps1', 'e1_walk.ps1', 'e3_flight.ps1', 'prove_game.ps1') {
            $r = Invoke-Case $cases[$k] $exWorld
            Check ($r.Code -ne 0 -and $r.Out -match 'REFUSED \(no-games mode\)') "$k refuses with only the route1_world exception" (& $short $r.Out)
        }
    } else { "skip flbench world end to end: no $fb (tools\build\buildlock.ps1 bench)" }
    $r = Invoke-Case $netsCmd $on
    Check ($r.Code -ne 0 -and $r.Out -match 'STOP \(no-games mode\)' -and $r.Out -match 'TEST FLAG' -and $r.Out -notmatch 'PREFLIGHT') 'nets.ps1 stops a game net before its preflight while a flag exists' (& $short $r.Out)
    $r = Invoke-Case $netsCmd $off
    Check ($r.Out -match 'NOGAMES ALLOWED \(test switch, no flag\)' -and $r.Out -notmatch 'no-games mode' -and $r.Out -match 'PREFLIGHT') 'nets.ps1 lets the game net on to its preflight without a flag' (& $short $r.Out)
    $r = Invoke-Case "& $(& $q (Join-Path $root 'tools\test\nets.ps1')) -Lane $(& $q $root) -Run 'tests\game\nogames_absent.ps1 -Mode check' -Out $(& $q (Join-Path $tmp 'nets2.log'))" $on
    Check ($r.Out -notmatch 'no-games mode' -and $r.Out -match 'PREFLIGHT') 'nets.ps1 runs a game-free net (no instance) with the flag' (& $short $r.Out)
    # game-free work beside it goes on with the flag: round_trip's own path selftest
    $r = Invoke-Case "& $(& $q (Join-Path $root 'tools\setup\round_trip.ps1')) -SelfTest" $on
    Check ($r.Code -eq 0 -and $r.Out -match 'round_trip selftest: PASS') 'round_trip.ps1 -SelfTest (starts no game) still runs with the flag' (& $short $r.Out)
    # where the flag is looked for (the local state, CONTRIBUTING.md "Local state"): <environment>\.flvibed\, or FLVIBED_STATE_DIR
    $oldState = $env:FLVIBED_STATE_DIR
    try {
        Remove-Item Env:FLVIBED_STATE_DIR -ErrorAction SilentlyContinue
        $p = Get-FLNoGamesFlagPath
        Check ($p -like '*\.flvibed\no_games.flag') 'the flag is looked for in <environment>\.flvibed\ (no FLVIBED_STATE_DIR)' $p
        $env:FLVIBED_STATE_DIR = Join-Path $tmp 'state'
        $all = Get-FLNoGamesFlagPaths
        Check ($all.Count -eq 2 -and $all[0] -eq (Join-Path $tmp 'state\no_games.flag') -and $all[1] -like '*\.flvibed\no_games.flag') 'FLVIBED_STATE_DIR adds a place for the flag and keeps the real one' ($all -join ' | ')
        $null = [IO.Directory]::CreateDirectory((Join-Path $tmp 'state')); [IO.File]::WriteAllText((Join-Path $tmp 'state\no_games.flag'), 'x')
        $p = Get-FLNoGamesFlagPath
        Check ($p -eq (Join-Path $tmp 'state\no_games.flag')) 'a flag in FLVIBED_STATE_DIR counts' $p
        [IO.File]::Delete((Join-Path $tmp 'state\no_games.flag'))
    } finally { if ($null -eq $oldState) { Remove-Item Env:FLVIBED_STATE_DIR -ErrorAction SilentlyContinue } else { $env:FLVIBED_STATE_DIR = $oldState } }
    # the real flag, no test switch: the same refusal with the maintainer's words
    $real = Get-FLNoGamesFlagPath
    if (Test-Path -LiteralPath $real) {
        $r = Invoke-Case $cases['deploy.ps1'] ''
        # (the words are the flag's own first line, whatever the maintainer last wrote there; an empty flag gets the default words)
        $flagWords = (([IO.File]::ReadAllText($real) -split "`n")[0] -replace '\s+', ' ').Trim()
        # (compared on letters and digits only: the error display wraps the text with " | " between its lines)
        $wantWords = $(if ($flagWords) { $flagWords } else { 'until the bench is fully built' }) -replace '[^A-Za-z0-9]', ''
        $wantWords = $wantWords.Substring(0, [Math]::Min(30, $wantWords.Length))
        $outOne = $r.Out -replace '[^A-Za-z0-9]', ''
        Check ($r.Code -ne 0 -and $r.Out -match 'REFUSED \(no-games mode\)' -and $outOne.Contains($wantWords)) 'deploy.ps1 refuses under the real flag, with the maintainer''s words' (& $short $r.Out)
        $fl = Join-Path $root 'build\mptest\flmplaunch.exe'
        if (Test-Path -LiteralPath $fl) {
            $o = (& $fl 'x.dll' $tmp 'x.exe' 2>&1 | Out-String)
            Check ($LASTEXITCODE -eq 3 -and $o -match 'REFUSED \(no-games mode\)') 'flmplaunch.exe refuses under the real flag (exit 3)' (& $short $o)
        } else { "skip flmplaunch.exe: not built here (tools\build\buildlock.ps1 mptest)" }
    } else { "skip the real-flag cases: $real does not exist" }
} finally { [IO.Directory]::Delete($tmp, $true) }
$after = & $games
$new = @($after | Where-Object { $before -notcontains $_ })
Check (-not $new.Count) "no game process appeared during the run ($(@($before).Count) before, $(@($after).Count) after)" "new: $($new -join ', ')"
"nogames selftest: $(if ($bad) { "FAIL ($bad of $n)" } else { "PASS ($n checks)" })"
exit [int][bool]$bad
