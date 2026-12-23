# The periodic drift / regression check (the maintainer, 24 Oct 2026: "add a periodic check for
# drifts and regressions, so that your continuous testing and changes doesn't just loop infinitely without meaningful
# improvements"). One line per check, OK or ATTENTION, then the progress review of the target leg(s):
#   decisions   tools\test\decision_check.ps1 - the objective mode's script-goal decisions over every mission unchanged
#   kb          tools\research\kbgen.ps1 -Check - the generated kb tables match the install
#   replay      tools\research\splits.py replay - no good archived run fails the checkpoint limits (GOOD RUNS FAILED: 0)
#   settings    every `ap set` key the code accepts is documented in modules\autopilot\docs\AUTOPILOT.md
#   settings-doc docs\SETTINGS.md matches a fresh generation from the registries (tools\build\settings_table.ps1 -Check)
#   ui-meta     core\ui_meta.h matches a fresh generation from docs\data\UI_SPEC.json (tools\research\ui_meta.py --check)
#   (spec-copy, docs\spec\ against a fresh export of the UI mock-up, went with the mock-up on 25 Nov 2026; docs\spec\
#   stays as its last export)
#   checkpoints modules\speedrun\src\checkpoints_gen.h matches docs\checkpoints.tsv (tools\build\checkpoints_gen.py --check)
#   subtitle-review the review tool's unit tests (subtitles\review\FLSubtitles\asr\tests\run_tests.py, ~1 s: fit rules,
#               sentence joining vs the C++ JoinPieces fixtures, takes, saves, the publish copy rule)
#   tools       every script in tools\ is listed in tools\README.md
#   doc-refs    every backticked repository path in the tracked .md files exists (tools\build\docrefs.py)
#   doc-export  no public doc names an export-ignored file (tools\build\docrefs.py --export): tools\build\package.ps1 stops on it
#   private     the export of HEAD and the index holds nothing of the design bench's private material (its private
#               folders, recorded states and lists, atlases, the private marker: tools\build\private_check.py); package.ps1 stops on it
#   readme      the public front page reads as finished text: no empty bullet or doubled phrase, the New in heading and
#               release links name core\version.h's version (tools\build\readme_check.py); package.ps1 stops on it
#   modules     every source has one owner, in its owner's folder, and no include crosses a module (tools\test\module_lint.py --enforce)
#   clock       no new direct clock read outside core\clock.h, the baseline only shrinks (tools\test\clock_lint.py)
#   waits       every wait with no timeout in core\ and modules\ is marked with where it runs (tools\test\wait_lint.py)
#   paths       no tracked script names a repository path that is not there (tools\test\path_check.py): a move's silent skip
#   doc-graph   every tracked .md is referred to by another doc (tools\research\docindex.py --orphans; the maps excepted)
#   handoff     HANDOFF.txt under 8,000 characters
#   bytes       no control character (BS, BEL, FF, ESC ...: an eaten backslash of "\bundle", "\texts", "\arrival") in the audit
#               folder's .md files, HANDOFF.txt and docs\ (the 17 Nov 2026 damage, audit 172_; tools\test\drift_selftest.ps1)
#   ideas       no docs\research\IDEAS.md row a commit names (`Idea: <ID>` trailer) still reads open (tools\research\ideas_check.py --named)
#   claude-env  the optional assistant layer is installed as versioned and its hook tests pass (skipped where the
#               layer is absent: a public clone)
#   nogames     every process start under tools\ and tests\ is listed and every game start path carries the no-games check
#               (tools\test\nogames_selftest.ps1 -CoverageOnly; the refusal runs: the same script without the switch)
#   ghidra     the Ghidra project's seed is today's core\flexe.h (tools\research\ghidra\ghidra.ps1 -Check; OK when not set up)
#   testlint    every harness call of the test scripts resolves (tools\test\test_lint.ps1)
#   win7        the built release DLL, setup and server plugin import nothing Windows 7 lacks (tools\build\win7_check.ps1)
#   git         nothing uncommitted (else: a change not committed after it was finished)
#   backup      the newest bundle in the backup folder (tools\build\backup.ps1 -ShowDest) is under 4 h old
#   research    dead Watch lines and headers grown a '; before:' chain (tools\research\research_check.ps1); the count of notes with
#               watched changes since their check-up is information only (12 Nov 2026: re-checked when work touches them)
#   saves       no new run from an unfit checkpoint save after its verdict (docs\missions\scene_saves.tsv fit / fit_date,
#               the runs by the save's file name in research\experience\legs\legs.tsv; tools\test\README.md section 8):
#               ATTENTION for runs started since the previous review (else the last 24 h) - the slip is seen once and
#               the next review clears it, so it never stops the line for good; older ones and the count of unverified
#               leg-checkpoint saves are information
#   overrides   guard-ok overrides per rule in ..\.claude\guard_fires.tsv over the last 24 h, or since the previous review
#               when that is longer ago (a re-run never shrinks the window), the hook tests' sessions left out (ids
#               'test...', 't<digit>...', empty); 3+ of one rule = ATTENTION (an eroding rule: fix the cause or prune the
#               rule)
#   leg-bests   docs\LEGS.md's best full legs match legs.tsv by splits.py full_pass_row (splits.py bestcheck)
#   splits-table  docs\SPLITS.md shows full passes when legs.tsv holds some (splits.py tablecheck; the blank table of 6 Nov)
#   reader-fixtures  the legs.tsv readers classify tools\test\fixtures\reader_rows.tsv as expected (tools\test\reader_fixtures.py)
#   progress    tools\research\splits.py progress <leg>: NO PROGRESS / UNRELIABLE flags
# Each check runs isolated: one that throws (a missing tool, a failed child script) reports "<check> ERROR <message>"
# (counted) and the review goes on, so a broken check never skips the stop-the-line ones.
# After the checks it writes ..\.flvibed\drift_last.txt (the local state, CONTRIBUTING.md "Local state") - the one machine-written record of the
# last review.
# Tab-separated lines: "time <UTC ISO>", one "<check> OK|ATTENTION|ERROR <detail>" per check ("progress:<leg>" per
# target leg), "legs <list>", "result <summary>", "secs <run time>". A review stopped by an error outside the checks
# writes "result INCOMPLETE: <error>", which the guard treats as no review.
# Usage (PowerShell): tools\test\drift_check.ps1 [-Leg M12[,M04]] [-Since 'YYYY-MM-DD HH:MM']   exit 1 when any check needs attention
param([string[]]$Leg = @(), [string]$Since = '')
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$here = Split-Path $PSScriptRoot -Parent   # tools\
$py = Join-Path $root 'research\tools\ocr\.venv\Scripts\python.exe'
$envClaude = Join-Path (Split-Path $root -Parent) '.claude'   # (the AI layer's own folder: its guard_fires.tsv, read when it exists)
$stateDir = if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path (Split-Path $root -Parent) '.flvibed' }   # (CONTRIBUTING.md "Local state")
$driftLast = if ($env:FLV_DRIFT_LAST) { $env:FLV_DRIFT_LAST } else { $null = [IO.Directory]::CreateDirectory($stateDir); Join-Path $stateDir 'drift_last.txt' }   # (tests)
$t0 = Get-Date
$bad = 0
$rows = [System.Collections.Generic.List[string]]::new()
# $state: a word other than OK / ATTENTION (ERROR: the check could not run; counted only when -not $ok)
function Report([string]$name, [bool]$ok, [string]$detail, [string]$state = '', [string]$key = '') {
    $script:bad += [int](-not $ok)
    $s = if ($state) { $state } elseif ($ok) { 'OK' } else { 'ATTENTION' }
    $script:rows.Add("$(if ($key) { $key } else { $name })`t$s`t$($detail -replace '[\t\r\n]+', ' ')")
    "{0,-10} {1,-9} {2}" -f $name, $s, $detail
}
# "<path>:<line>" of every line that holds a control character other than TAB, CR, LF (0x00-0x08, 0x0B, 0x0C, 0x0E-0x1F),
# a lone CR (one not ending the line: "\r" eaten, 160_:89 "research<CR>epos"), or a TAB inside a path (no space between it
# and a \ or /: "\t" eaten, "bench<TAB>exts.tsv"); a TAB as indent or between words or table cells is not damage (172_ VERIFY 4)
function Find-ControlBytes([string[]]$Paths) {
    $rx = [regex]'[\x00-\x08\x0B\x0C\x0E-\x1F]|\r(?=[^\n])|[\\/][^ \t\r\n]*\t[^ \t\r\n]|[^ \t\r\n]\t[^ \t\r\n]*[\\/]'
    foreach ($p in $Paths) {
        $t = [Text.Encoding]::Latin1.GetString([IO.File]::ReadAllBytes($p))
        if (-not $rx.IsMatch($t)) { continue }
        $n = 0
        foreach ($l in $t.Split("`n")) { ++$n; if ($rx.IsMatch($l)) { "${p}:$n" } }
    }
}
# one isolated check: an error inside it is that check's ERROR row (counted), never the end of the review
function Invoke-Check([string]$name, [scriptblock]$body, [string]$key = '') {
    try { & $body } catch { Report $name $false "check failed: $($_.Exception.Message)" 'ERROR' $key }
}
# A private file of a public clone (12 Nov 2026, the public set: "tool-read files stay ... so contributors can run the
# tools"): git does not track the path here AND .gitattributes marks it export-ignore - the published export leaves it
# out. In the development repository every such file is tracked, so a missing one still counts as missing there.
function Test-FLPrivatePath([string]$rel) {
    $p = $rel -replace '\\', '/'
    $null = git -C $root ls-files --error-unmatch -- $p 2>$null
    if ($LASTEXITCODE -eq 0) { return $false }
    $ga = Join-Path $root '.gitattributes'
    if (-not (Test-Path $ga)) { return $false }
    foreach ($l in Get-Content $ga) {
        if ($l -notmatch '^\s*([^#\s]\S*)\s.*(?<![-!\w])export-ignore\b') { continue }
        $pat = $Matches[1].Trim('/')
        # a pattern with a slash is anchored at the root (a folder pattern covers what is under it); one without matches
        # any path segment, as git's attribute patterns do
        if ($pat.Contains('/')) { if ($p -like $pat -or $p.StartsWith("$pat/")) { return $true } }
        elseif (@($p -split '/' | Where-Object { $_ -like $pat }).Count) { return $true }
    }
    $false
}
# the previous review's time (the overrides and saves windows)
$prevReview = $null
if (Test-Path $driftLast) {
    $tl = Get-Content $driftLast -TotalCount 3 | Where-Object { $_ -match "^time`t(.+)$" } | Select-Object -First 1
    $pv = [DateTimeOffset]::MinValue
    if ($tl -and [DateTimeOffset]::TryParse(($tl -split "`t")[1], [Globalization.CultureInfo]::InvariantCulture,
            [Globalization.DateTimeStyles]::AssumeUniversal, [ref]$pv)) { $prevReview = $pv }
}
$legs = @($Leg | ForEach-Object { $_ -split ',' } | Where-Object { $_ })
$done = $false
$abort = ''
Push-Location $root
try {
    Invoke-Check 'decisions' {
        $d = @(& (Join-Path $here 'test\decision_check.ps1') 2>&1 | ForEach-Object { "$_" })
        Report 'decisions' ($LASTEXITCODE -eq 0 -and ($d -join ' ') -match 'unchanged') ($d | Select-Object -First 1)
    }
    Invoke-Check 'kb' {
        $k = @(& (Join-Path $here 'research\kbgen.ps1') -Check 2>&1 | ForEach-Object { "$_" })
        Report 'kb' (($k -join ' ') -match 'current') ($k | Select-Object -Last 1)
    }
    Invoke-Check 'replay' {
        $r = "$(& $py -I (Join-Path $here 'research\splits.py') replay 2>&1 | Select-String 'GOOD RUNS FAILED')"
        Report 'replay' ($r -match 'GOOD RUNS FAILED: 0') $r.Trim()
    }
    Invoke-Check 'settings' {
        # the registry rows `{"name", Type, ...` (core\settings.h) plus the two hand-written word keys `k == "..."`
        $keys = Select-String -Path (Join-Path $root 'modules\autopilot\src\autopilot_settings.cpp') -Pattern '(?:\{"|k == ")([a-z_0-9.]+)"(?:, (?:Bool|Int|Float|Hex|String|Vec3)\b|\))' -AllMatches |
                ForEach-Object { $_.Matches } | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique
        $doc = Get-Content (Join-Path $root 'modules\autopilot\docs\AUTOPILOT.md') -Raw
        $miss = @($keys | Where-Object { $doc -notmatch "\b$([regex]::Escape($_))\b" })
        Report 'settings' ($miss.Count -eq 0) "$($keys.Count) keys$(if ($miss) { '; undocumented: ' + ($miss -join ', ') })"
    }
    Invoke-Check 'settings-doc' {
        $sd = @(& (Join-Path $here 'build\settings_table.ps1') -Check 2>&1 | ForEach-Object { "$_" })
        Report 'settings-doc' ($LASTEXITCODE -eq 0) ($sd | Select-Object -Last 1)
    }
    Invoke-Check 'ui-meta' {
        $um = "$(& $py -I (Join-Path $here 'research\ui_meta.py') --check 2>&1 | Select-Object -Last 1)"
        Report 'ui-meta' ($LASTEXITCODE -eq 0) $um.Trim()
    }
    Invoke-Check 'signatures' {
        # the signature table (core\flexe.h, as last built into sigtool): every symbol found by signature alone in the test
        # install's exe, none with padding bytes as literals (docs\game\engine.md "Signatures"; 28 had them until 29 Oct 2026),
        # none over a detour's first 10 bytes (sigtool HOOK-OVERLAP: the logic resolves after the host's detours, 30 Oct 2026)
        $sig = Join-Path $root 'build\sigtool\sigtool.exe'
        $tExe = Join-Path $root 'Install\Freelancer HD Edition\EXE\Freelancer.exe'
        if ((Test-Path $sig) -and (Test-Path $tExe)) {
            $so = @(& $sig check $tExe --scan 2>&1 | ForEach-Object { "$_" })
            $sx = (Get-Item $sig).LastWriteTime -lt (Get-Item (Join-Path $root 'core\flexe.h')).LastWriteTime
            Report 'signatures' ($LASTEXITCODE -eq 0 -and -not $sx) ("$(($so | Select-String 'expected addresses') -replace 'expected addresses: ', '')" +
                "; $(($so | Select-String 'across padding')); $(($so | Select-String 'detour''s first bytes'))$(if ($sx) { '; sigtool older than flexe.h: build.cmd sigtool' })")
        } else { Report 'signatures' $false 'sigtool or the test install missing (build.cmd sigtool)' }
    }
    Invoke-Check 'checkpoints' {
        $cg = "$(& $py -I (Join-Path $here 'build\checkpoints_gen.py') --check 2>&1 | Select-Object -Last 1)"
        Report 'checkpoints' ($LASTEXITCODE -eq 0) $cg.Trim()
    }
    Invoke-Check 'subtitle-review' {
        $srt = @(& $py -I (Join-Path $root 'subtitles\review\FLSubtitles\asr\tests\run_tests.py') 2>&1 | ForEach-Object { "$_" })
        $srtLast = "$($srt | Where-Object { $_ -match '^(Ran |OK|FAILED)' } | Select-Object -Last 2)"
        Report 'subtitle-review' ($LASTEXITCODE -eq 0) $srtLast.Trim()
    }
    Invoke-Check 'doc-refs' {
        $dr = "$(& $py -I (Join-Path $here 'build\docrefs.py') 2>&1 | Select-Object -Last 1)"
        Report 'doc-refs' ($LASTEXITCODE -eq 0) $dr.Trim()
    }
    Invoke-Check 'doc-export' {
        # tools\build\package.ps1 stops on this: seen here, it is not found on release day
        $de = "$(& $py -I (Join-Path $here 'build\docrefs.py') --export 2>&1 | Select-Object -Last 1)"
        Report 'doc-export' ($LASTEXITCODE -eq 0) $de.Trim()
    }
    Invoke-Check 'private' {
        # the design bench's guard (audit 71b section 6): seen here, a staged private file is not found on release day
        $pv = @(& $py -I (Join-Path $here 'build\private_check.py') 2>&1 | ForEach-Object { "$_" })
        Report 'private' ($LASTEXITCODE -eq 0) (($pv | Select-Object -Last 1) + $(if ($pv.Count -gt 1) { '; ' + (($pv | Select-Object -First 3) -join '; ') }))
    }
    Invoke-Check 'modules' {
        $ml = "$(& $py -I (Join-Path $here 'test\module_lint.py') --enforce 2>&1 | Select-Object -Last 1)"
        Report 'modules' ($LASTEXITCODE -eq 0) $ml.Trim()
    }
    Invoke-Check 'clock' {
        $cl = "$(& $py -I (Join-Path $here 'test\clock_lint.py') 2>&1 | Select-Object -Last 1)"
        Report 'clock' ($LASTEXITCODE -eq 0) $cl.Trim()
    }
    Invoke-Check 'waits' {
        $wl = "$(& $py -I (Join-Path $here 'test\wait_lint.py') 2>&1 | Select-Object -Last 1)"
        Report 'waits' ($LASTEXITCODE -eq 0) $wl.Trim()
    }
    Invoke-Check 'readme' {
        # 0.4.7 and 0.4.8 shipped 32 empty bullets on the front page (a0243a87): seen here, not on GitHub
        $rc = "$(& $py -I (Join-Path $here 'build\readme_check.py') 2>&1 | Select-Object -Last 1)"
        Report 'readme' ($LASTEXITCODE -eq 0) $rc.Trim()
    }
    Invoke-Check 'paths' {
        $pc = "$(& $py -I (Join-Path $here 'test\path_check.py') 2>&1 | Select-Object -Last 1)"
        Report 'paths' ($LASTEXITCODE -eq 0) $pc.Trim()
    }
    Invoke-Check 'doc-graph' {
        $dg = "$(& $py -I (Join-Path $here 'research\docindex.py') --orphans 2>&1 | Select-Object -Last 1)"
        Report 'doc-graph' ($LASTEXITCODE -eq 0) $dg.Trim()
    }
    Invoke-Check 'tools' {
        # every file under tools\ has its row in tools\README.md (the regrowth guard's check, tools\lean.ps1)
        $lo = @(& (Join-Path $here 'lean.ps1') -Only tools 2>&1 | ForEach-Object { "$_" })
        Report 'tools' (-not ($lo -match '^(NEW|OLD) ')) ($lo | Select-Object -Last 1)
    }
    Invoke-Check 'handoff' {
        $hs = (Get-Item (Join-Path $root 'docs\STATE.md') -ErrorAction Stop).Length
        Report 'handoff' ($hs -le 8192) "docs\STATE.md $hs bytes"
    }
    Invoke-Check 'bytes' {
        # a path written through a string that read "\b", "\t", "\a" as escapes leaves control characters in a hand-over document
        # (17 Nov 2026, audit 172_: "164_ideas<BS>undle", "build<BS>ench<TAB>exts.tsv" in the driver's log and a card the maintainer reads)
        $paths = @(Get-ChildItem -Path (Join-Path $root 'docs') -Recurse -File -Include *.md, *.txt -ErrorAction SilentlyContinue)
        $hits = @(Find-ControlBytes @($paths | ForEach-Object FullName))
        Report 'bytes' ($hits.Count -eq 0) "$($paths.Count) documents$(if ($hits) { '; control characters (an eaten backslash?) at ' + (($hits | Select-Object -First 5) -join ', ') })"
    }
    Invoke-Check 'claude-env' {
        # the optional assistant layer: installed as versioned, and its hooks' own tests pass; a public clone has none
        if (-not (Test-Path -LiteralPath (Join-Path $here 'ai\install.ps1'))) {
            Report 'claude-env' $true 'skipped: no assistant layer in this checkout (a public clone)'
            return
        }
        $ce ="$(& (Join-Path $here 'ai\install.ps1') -Check 2>&1 | Select-Object -Last 1)"
        $ceOk = $LASTEXITCODE -eq 0
        $ht = @(& node (Join-Path $here 'ai\hooks\test_hooks.js') 2>&1 | ForEach-Object { "$_" })
        $htOk = $LASTEXITCODE -eq 0
        Report 'claude-env' ($ceOk -and $htOk) ("$($ce.Trim()); " + ((@($ht) | Where-Object { $_ -match 'cases:' }) -join ', '))
    }
    Invoke-Check 'nogames' {
        # the no-games mode (tools\test\nogames.ps1): every process start under tools\ and tests\ listed, every game start path checked
        $ng = @(& (Join-Path $here 'test\nogames_selftest.ps1') -CoverageOnly 2>&1 | ForEach-Object { "$_" })
        Report 'nogames' ($LASTEXITCODE -eq 0) ((@($ng | Where-Object { $_ -match '^FAIL' } | Select-Object -First 2) + @($ng | Select-Object -Last 1)) -join '; ')
    }
    Invoke-Check 'ghidra' {
        # the Ghidra project (tools\research\ghidra\README.md; optional): seeded with today's core\flexe.h
        $gh = "$(& (Join-Path $here 'research\ghidra\ghidra.ps1') -Check 2>&1 | Select-Object -Last 1)"
        Report 'ghidra' ($LASTEXITCODE -eq 0) $gh.Trim()
    }
    Invoke-Check 'testlint' {
        # a test script's harness calls resolve before a game is spent on it (tools\test\test_lint.ps1)
        $tl = @(& (Join-Path $here 'test\test_lint.ps1') 2>&1 | ForEach-Object { "$_" })
        Report 'testlint' ($LASTEXITCODE -eq 0) (($tl | Select-Object -First 2) -join ' ')
    }
    Invoke-Check 'win7' {
        # Windows 7: the built binaries import nothing the system lacks (tools\build\win7_check.ps1; OK when nothing is built)
        $w7 = @(& (Join-Path $here 'build\win7_check.ps1') 2>&1 | ForEach-Object { "$_" })
        Report 'win7' ($LASTEXITCODE -eq 0) (($w7 | Select-Object -First 2) -join ' ')
    }
    Invoke-Check 'git' {
        $dirty = @(git status --porcelain)
        if ($LASTEXITCODE -ne 0) { throw "git status exit $LASTEXITCODE" }
        Report 'git' ($dirty.Count -eq 0) "$($dirty.Count) uncommitted path(s)$(if ($dirty) { ': ' + (($dirty | Select-Object -First 4) -join '; ') })"
    }
    Invoke-Check 'backup' {
        $bkDir = & (Join-Path $here 'build\backup.ps1') -ShowDest
        $bk = if ($bkDir) { Get-ChildItem $bkDir -Filter 'FLvibed_*.bundle' -ErrorAction SilentlyContinue |
              Sort-Object LastWriteTime -Descending | Select-Object -First 1 }
        $age = if ($bk) { [math]::Round(((Get-Date) - $bk.LastWriteTime).TotalHours, 1) } else { 999 }
        Report 'backup' ($age -lt 4) "newest $(if ($bk) { $bk.Name } else { 'none' }), $age h old"
    }
    Invoke-Check 'research' {
        $rc = @(& (Join-Path $here 'research\research_check.ps1') *>&1 | ForEach-Object { "$_" }) # (it writes with Write-Host)
        $stale = @($rc | Where-Object { $_ -match 'watched paths changed in' }).Count
        $chain = @($rc | Where-Object { $_ -match '^\s+HEADER CHAIN:' }).Count # (the flag line itself, not a listed commit subject)
        $deadWatch = @($rc | Where-Object { $_ -match '^\s+WATCH DEAD:' }).Count
        # (notes with watched changes are information, not a failure, since 12 Nov 2026: the maintainer lifted the "never
        # stale" order - a note is re-checked when work touches its area. A broken Watch line or a header chain still is)
        Report 'research' ($chain -eq 0 -and $deadWatch -eq 0) "$stale research note(s) with watched changes since their check-up (information: re-checked when work touches them), $deadWatch dead Watch line(s), $chain header(s) with a '; before:' chain (tools\research\research_check.ps1)"
    }
    Invoke-Check 'saves' {
        # a run counts when it started (its legs.tsv end time - secs - boot) over 2 min after the verdict: not the run that
        # judged it; ATTENTION only for the ones started since the previous review (else the last 24 h), so the line clears
        $win = if ($prevReview) { $prevReview.LocalDateTime } else { (Get-Date).AddHours(-24) }
        $sv = @(Import-Csv (Join-Path $root 'docs\data\scene_saves.tsv') -Delimiter "`t" | Where-Object { $_.source -eq 'leg-checkpoint' })
        $lh = Join-Path $root 'research\experience\legs\legs.tsv'
        $runs = if (Test-Path $lh) { @(Import-Csv $lh -Delimiter "`t") } else { @() }
        $unfit = @($sv | Where-Object { $_.fit -eq 'unfit' })
        $since = @(foreach ($u in $unfit) {
            $v = [datetime]::MinValue
            $starts = @(if ([datetime]::TryParse("$($u.fit_date)", [ref]$v)) {
                foreach ($x in @($runs | Where-Object { $_.save -eq $u.name -and $_.date })) {
                    $end = [datetime]::MinValue; $rs = 0; $rb = 0
                    if (-not [datetime]::TryParse("$($x.date)", [ref]$end)) { continue }
                    [void][int]::TryParse("$($x.secs)", [ref]$rs); [void][int]::TryParse("$($x.boot)", [ref]$rb)
                    $st = $end.AddSeconds(-($rs + $rb))
                    if ($st -gt $v.AddMinutes(2)) { $st }
                } })
            [pscustomobject]@{ save = "$($u.mission) $($u.step) $($u.name)"; n = $starts.Count
                new = @($starts | Where-Object { $_ -gt $win }).Count }
        })
        $new = @($since | Where-Object { $_.new -gt 0 })
        $old = @($since | Where-Object { $_.n -gt $_.new })
        $unv = @($sv | Where-Object { $_.fit -notin 'fit', 'unfit' }).Count
        Report 'saves' ($new.Count -eq 0) ("$($unfit.Count) unfit checkpoint save(s)" +
            $(if ($new) { "; run from after the verdict since $($win.ToString('yyyy-MM-dd HH:mm')): " +
                (($new | ForEach-Object { "$($_.save) $($_.new)x" }) -join ', ') + ' (their verdicts do not count)' } else { '' }) +
            $(if ($old) { '; earlier (seen): ' + (($old | ForEach-Object { "$($_.save) $($_.n - $_.new)x" }) -join ', ') } else { '' }) +
            "; $unv unverified (their first run judges them)")
    }
    Invoke-Check 'leg-bests' {
        # docs\LEGS.md's best full legs = legs.tsv's by the one definition (splits.py full_pass_row;
        # a stop-at run was taken for a leg's best twice, 78752d8 / d9f445a)
        $o = @(& $py -I (Join-Path $root 'tools\research\splits.py') bestcheck 2>&1 | ForEach-Object { "$_" })
        Report 'leg-bests' ($LASTEXITCODE -eq 0) ($o -join ' ')
    }
    Invoke-Check 'splits-table' {
        # docs\SPLITS.md (public) not blank while legs.tsv holds full passes (6-17 Nov 2026 it showed 0 for every leg: made
        # in a lane with no run folders; audit 171_)
        $o = @(& $py -I (Join-Path $root 'tools\research\splits.py') tablecheck 2>&1 | ForEach-Object { "$_" })
        Report 'splits-table' ($LASTEXITCODE -eq 0) ($o -join ' ')
    }
    Invoke-Check 'reader-fixtures' {
        # the legs.tsv readers against tools\test\fixtures\reader_rows.tsv (audit D5, 31 Oct 2026: ~9 harness bugs from
        # readers misreading the data): splits.py's row classes + legtable.js / flgate.ps1 still holding its three tests
        $o = @(& $py -I (Join-Path $root 'tools\test\reader_fixtures.py') 2>&1 | ForEach-Object { "$_" })
        Report 'reader-fixtures' ($LASTEXITCODE -eq 0) ($o -join ' ')
    }
    Invoke-Check 'ratchets' {
        # numbers that may only get better unless a commit raises them with a reason (IDEAS T13; 30 Oct
        # 2026): docs\data\ratchets.tsv. ATTENTION when a value grew more than its max_growth over the row, a note when it
        # shrank 5 %+ (tighten the row). release_dll_bytes = build\release\FLvibed.dll as last built; doc_bytes:<path> =
        # that file's size (path from FLvibed\; IDEAS T13's doc size budgets: the always-loaded maps, 30 Oct 2026).
        $rt = Join-Path $root 'docs\data\ratchets.tsv'
        $msgs = @(); $okAll = $true
        foreach ($r in @(Import-Csv $rt -Delimiter "`t")) {
            $now = switch -Regex ($r.name) {
                '^release_dll_bytes$' { $f = Join-Path $root 'build\release\FLvibed.dll'; if (Test-Path $f) { (Get-Item $f).Length } else { $null } }
                '^doc_bytes:(.+)$' { $f = Join-Path $root $Matches[1]; if (Test-Path $f) { (Get-Item $f).Length } else { $null } }
                default { $null }
            }
            if ($null -eq $now) {
                # a doc that moved would disarm its row in silence; the DLL is simply not built yet; a public clone has
                # no private files (Test-FLPrivatePath: untracked here and export-ignored), so their rows are skipped
                if ($r.name -match '^doc_bytes:(.+)$' -and (Test-FLPrivatePath $Matches[1])) { $msgs += "$($Matches[1]): not in this tree (a private file)" }
                elseif ($r.name -like 'doc_bytes:*') { $okAll = $false; $msgs += "$($r.name): no such file, fix the row" } else { $msgs += "$($r.name): not measured" }
                continue
            }
            $lim = [double]$r.value * (1 + [double]$r.max_growth)
            $pct = 100.0 * ($now - [double]$r.value) / [double]$r.value
            if ($now -gt $lim) { $okAll = $false; $msgs += ("{0} {1:N0} = {2:+0.0;-0.0} % over the ratchet {3:N0} (limit +{4:P0}): bring it back or raise the row with a reason" -f $r.name, $now, $pct, [double]$r.value, [double]$r.max_growth) }
            elseif ($pct -le -5) { $msgs += ("{0} {1:N0} ({2:0.0} %): tighten the row" -f $r.name, $now, $pct) }
            else { $msgs += ("{0} {1:N0} ({2:+0.0;-0.0} %)" -f $r.name, $now, $pct) }
        }
        Report 'ratchets' $okAll (($msgs -join '; ') + ' (docs\data\ratchets.tsv)')
    }
    Invoke-Check 'overrides' {
        # guard-ok overrides per rule over the last 24 h, or since the previous review when that is longer ago (a re-run
        # never shrinks the window and wipes the signal), the hook tests' sessions left out
        $gf = Join-Path $envClaude 'guard_fires.tsv'
        $day = [DateTimeOffset]::UtcNow.AddHours(-24)
        $from = if ($prevReview -and $prevReview -lt $day) { $prevReview } else { $day }
        $ov = @(if (Test-Path $gf) { Get-Content $gf | ForEach-Object {
            $f = $_ -split "`t"
            $ft = [DateTimeOffset]::MinValue
            if ($f.Count -ge 4 -and $f[3] -eq 'override' -and $f[1] -and $f[1] -notmatch '^(test|t\d)' -and
                [DateTimeOffset]::TryParse($f[0], [Globalization.CultureInfo]::InvariantCulture,
                    [Globalization.DateTimeStyles]::AssumeUniversal, [ref]$ft) -and $ft -gt $from) {
                [pscustomobject]@{ rule = $f[2]; recent = [bool]($prevReview -and $ft -gt $prevReview) } } } })
        $og = @($ov | Group-Object rule | Sort-Object Count -Descending)
        $eroded = @($og | Where-Object { $_.Count -ge 3 })
        Report 'overrides' ($eroded.Count -eq 0) ("since $($from.ToUniversalTime().ToString('yyyy-MM-dd HH:mm')) UTC " +
            "($(if ($from -eq $day) { 'the last 24 h' } else { 'the previous review' })): " +
            $(if ($og) { ($og | ForEach-Object { $nr = @($_.Group | Where-Object recent).Count
                "$($_.Name) $($_.Count)$(if ($prevReview) { " ($nr since the previous review)" })" }) -join ', ' } else { 'none' }) +
            $(if ($eroded) { '; 3+ of one rule: fix the cause or prune the rule' } else { '' }))
    }
    foreach ($l in $legs) {
        Invoke-Check 'progress' {
            $pa = @('progress', $l) + $(if ($Since) { @('--since', $Since) } else { @() })
            $p = @(& $py -I (Join-Path $here 'research\splits.py') @pa 2>&1 | ForEach-Object { "$_" })
            $last = "$($p | Select-Object -Last 1)".Trim()
            $unrel = @($p | Select-Object -Last 4 | Where-Object { $_ -match 'UNRELIABLE' }).Count
            Report "progress" ($last -notmatch 'NO PROGRESS' -and $unrel -eq 0) "${l}: $last$(if ($unrel) { "; $unrel of the last 3 sets UNRELIABLE" })" '' "progress:$l"
        } "progress:$l"
    }
    $done = $true
} catch { $abort = "$($_.Exception.Message)" }
finally { Pop-Location }
if (-not $done) { $bad++ }
$summary = if (-not $done) { "INCOMPLETE: $abort" } elseif ($bad) { "$bad check(s) need attention" } else { 'all checks OK' }
$summary
# the review's record for the guards (review-due, stop-the-line); an INCOMPLETE result counts there as no review
$secs = [math]::Round(((Get-Date) - $t0).TotalSeconds)
$text = (@("time`t$([DateTimeOffset]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ssZ'))") + $rows +
    @("legs`t$($legs -join ',')", "result`t$($summary -replace '[\t\r\n]+', ' ')", "secs`t$secs")) -join "`n"
try { [System.IO.File]::WriteAllText($driftLast, $text + "`n") } catch { "drift_last.txt not written: $($_.Exception.Message)" }
exit [int]($bad -gt 0)
