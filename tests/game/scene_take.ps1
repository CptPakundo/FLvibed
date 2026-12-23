# The walks' scene takes for the design bench (bench U4, audit 306_; dot-sourced by the walks after flctl.ps1 and fldata.ps1).
# A gate walk (tests\game\base_pages.ps1, tests\game\nn_pages.ps1) takes one scene of the standing HUD 2 page at every state it records
# (`page scene take`, modules\hud\src\pages\page_record.cpp): the page's view as the bench draws it again (flpage/0 + its list,
# fldl/0), its head naming its origin - the game's build and source state, the exe's size and hash, the schema ids, the time
# (the game's), and the walk, its step, its run, the game target and the save (the walk's). The library (git-ignored: the game's
# names and text, never committed):
#   research\experience\bench\scenes\<target>\<walk>\<size>\<size>_<form>_<step>.flpage.json + .fldl.json   the latest take of each state
#   research\experience\bench\scenes\<target>\<walk>\index\<run>.tsv   one line per state the run visited: its group (the walk's
#     unit, a page or a place), the step, the stem, the result (written, none <page>: no HUD 2 view stands, skipped: the keyboard
#     lane shared with the chat line, failed <why>, not drawn: no view drew in 60 frames) and the take's milliseconds
# The target is the install's (its exe's size in docs\compatibility.tsv, the table compat_table.ps1 writes); an exe the table does
# not know is its own target, unknown-<bytes>: scenes of one install never stand beside another's. tools\bench\scene_check.py
# checks the library; `flbench pages <library>` replays it.
#   Start-FLScenes -Walk <w> -Run <run folder name> [-Root <folder>]   once per run, before the first take (no game needed)
#   Request-FLScene <size> <form> <group> <step> <save> [<surface>]   at a state, after its reading: asks the game for the next frame's scene
#                                                       (<surface>: a named one beside the page, `page=`: nnstrip, the NeuroNet strip)
#   Complete-FLScene                                    after the state's frame grab: the answer, into the index (waits at most
#                                                       60 frames for a take still pending; the grab usually covers it)
#   Stop-FLScenes                                       the run's summary line (counts and the takes' own time)
$script:FLScene = $null

function Get-FLSceneTarget {
    # the install's game target by its exe's size (docs\compatibility.tsv exe_bytes -> target)
    $exe = Join-Path (Get-FLInstallDir) 'EXE\Freelancer.exe'
    if (-not (Test-Path -LiteralPath $exe)) { return 'unknown-noexe' }
    $bytes = (Get-Item -LiteralPath $exe).Length
    $tsv = Join-Path (Split-Path (Split-Path $PSScriptRoot)) 'docs\compatibility.tsv'
    $head = $null
    foreach ($l in (Get-Content -LiteralPath $tsv)) {
        if ($l.StartsWith('#')) { continue }
        $c = $l -split "`t"
        if (-not $head) { $head = $c; continue }
        $row = @{}; for ($i = 0; $i -lt $head.Count -and $i -lt $c.Count; $i++) { $row[$head[$i]] = $c[$i] }
        if ($row['exe_bytes'] -eq "$bytes" -and $row['target']) { return $row['target'] }
    }
    "unknown-$bytes"
}

function Start-FLScenes([string]$Walk, [string]$Run, [string]$Root = '') {
    $repo = Split-Path (Split-Path $PSScriptRoot)
    if (-not $Root) { $Root = Join-Path $repo 'research\experience\bench\scenes' }
    elseif (-not [IO.Path]::IsPathRooted($Root)) { $Root = Join-Path $repo $Root }   # (the game makes the folders: never relative to its own)
    $target = Get-FLSceneTarget
    $lib = Join-Path (Join-Path $Root $target) $Walk
    $null = New-Item -ItemType Directory -Force -Path (Join-Path $lib 'index')
    $index = Join-Path $lib "index\$Run.tsv"
    Set-Content -LiteralPath $index -Value "group`tstep`tstem`tresult`tms" -Encoding UTF8
    $script:FLScene = @{ Walk = $Walk; Run = $Run; Target = $target; Lib = $lib; Index = $index; Stems = @{}; Pending = $null
                         Counts = [ordered]@{ written = 0; none = 0; skipped = 0; failed = 0; 'not drawn' = 0 }; Ms = 0.0 }
    "scenes: $target $Walk -> $lib (run $Run)"
}

function Request-FLScene([string]$Size, [string]$Form, [string]$Group, [string]$Step, [string]$Save, [string]$Surface = '') {
    $s = $script:FLScene
    if (-not $s) { return }
    if ($s.Pending) { Complete-FLScene }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $stem = ("{0}_{1}_{2}" -f $Size, $Form, $Step) -replace '[^\w.-]+', '_'
    if ($s.Stems.ContainsKey($stem)) { $n = 2; while ($s.Stems.ContainsKey("${stem}_$n")) { $n++ }; $stem = "${stem}_$n" }   # (a state the walk visits again)
    $s.Stems[$stem] = 1
    $key = "$Size|$Form|$Step" -replace '\s+', '_'
    $sv = if ($Save) { $Save -replace '\s+', '_' } else { '-' }
    $folder = Join-Path $s.Lib $Size
    $cmd = 'page scene take "' + $folder + '" ' + "$stem walk=$($s.Walk) step=$key run=$($s.Run) target=$($s.Target) save=$sv recorded=$([DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ssZ', [Globalization.CultureInfo]::InvariantCulture))"
    if ($Surface) { $cmd += " page=$Surface" }   # (a surface beside the page, taken only when named: the NeuroNet strip)
    $a = "$(Send-FL $cmd)".Trim()
    $p = @{ Group = $Group; Step = $key; Stem = $stem; Sw = $sw }
    if ($a -match '^page scene take: no view \((.*)\)$') { $p.Result = "none $($Matches[1])" }
    elseif ($a -notmatch '^page scene: take ') { $p.Result = "failed $a" }
    $s.Pending = $p
    $sw.Stop()
}

function Complete-FLScene {
    $s = $script:FLScene
    if (-not $s -or -not $s.Pending) { return }
    $p = $s.Pending; $s.Pending = $null
    $p.Sw.Start()
    if (-not $p.Result) {
        $r = ''
        for ($i = 0; $i -lt 30; $i++) {
            $m = [regex]::Match("$(Send-FL 'page scene')", ' take=(\S+) .* error=(.*)$')
            $r = if ($m.Success) { $m.Groups[1].Value } else { 'unreadable' }
            if ($r -ne 'pending') { break }
            $null = Wait-FLFramesPassed 2
        }
        $p.Result = switch ($r) {
            'written' { 'written' } 'skipped' { 'skipped' } 'failed' { "failed $($m.Groups[2].Value)" }
            'pending' { $null = Send-FL 'page scene off'; 'not drawn' } default { "failed $r" }
        }
    }
    $p.Sw.Stop()
    $ms = $p.Sw.Elapsed.TotalMilliseconds; $s.Ms += $ms
    $c = ($p.Result -split ' ')[0]; if ($p.Result -eq 'not drawn') { $c = 'not drawn' }
    $s.Counts[$c]++
    Add-Content -LiteralPath $s.Index -Value ("{0}`t{1}`t{2}`t{3}`t{4:n0}" -f $p.Group, $p.Step, $p.Stem, $p.Result, $ms) -Encoding UTF8
}

function Stop-FLScenes {
    $s = $script:FLScene
    if (-not $s) { return '' }
    Complete-FLScene
    $script:FLScene = $null
    "scenes: " + (($s.Counts.GetEnumerator() | ForEach-Object { "$($_.Value) $($_.Key)" }) -join ', ') + (", the takes' own time {0:n1} s -> {1}" -f ($s.Ms / 1000), $s.Index)
}
