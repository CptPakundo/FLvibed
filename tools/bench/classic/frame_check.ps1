# frame_check.ps1 - the proof of the native bench's whole frames (audit 326_ unit E2, 335_): every frame a proof walk captured
# (tools\bench\engine\e1_walk.ps1 -CaptureFrom) drawn by `flbench classic frame` from its records alone and as the proof
# composite, the game's own calls replayed through the same chain (the second draw history), and frame_compare.py's verdict per
# element and frame. No game: it reads the run folder only.
#   tools\bench\classic\frame_check.ps1 -Run <proof walk folder> -Install <the game folder the walk ran> [-Plan <the walk the
#       plan came from: its findings label the frames>] [-Frames 3,17] [-Device chain|d3d9] [-Sheets flagged|all|none]
# Writes <Run>\check\: check.txt (one block per frame: the frame verb's summary, the compare's FRAME line and every element not
# proven), f<n>.* (the pictures and reports), sheets\<n>_<transition>_<offset>.png (game | records alone | composite |
# difference x8) for the frames E1's judge flagged (-Sheets flagged, the default) or every frame. Exit 0 every element of every
# frame proven, 4 not, 1 an error.
# Second runs (frame_compare.py; 326_ "PROOFS 2"): a frame not proven by its first draws is drawn again (composite and replay,
# each by a new process; -SecondDraws times at most, default 4, stopping once proven) and judged against them all; -Ref2 <another walk of the same install and size> adds that walk's game frame
# of the same moment (the same transition and offset in its captures.tsv) as a reference. -Check <folder>: where the results go
# (default <Run>\check), so a run can be judged again beside its first judgement.
param([Parameter(Mandatory)][string]$Run, [Parameter(Mandatory)][string]$Install, [string]$Plan = '', [int[]]$Frames = @(),
      [ValidateSet('chain', 'd3d9')][string]$Device = 'chain', [ValidateSet('flagged', 'all', 'none')][string]$Sheets = 'flagged',
      [string]$Check = '', [string]$Ref2 = '', [ValidateRange(0, 8)][int]$SecondDraws = 4)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$bench = Join-Path $root 'build\bench\flbench.exe'
$python = Join-Path $root 'research\tools\ocr\.venv\Scripts\python.exe'
$cmp = Join-Path $PSScriptRoot 'frame_compare.py'
$cap = Join-Path $Run 'capture'
$out = if ($Check) { $Check } else { Join-Path $Run 'check' }
# the second walk's frames by moment (transition + offset): its frame number
$ref2At = @{}
if ($Ref2 -and (Test-Path -LiteralPath (Join-Path $Ref2 'captures.tsv'))) {
    foreach ($l in Get-Content -LiteralPath (Join-Path $Ref2 'captures.tsv')) { $c = $l -split "`t"; if ($c.Count -ge 3) { $ref2At["$($c[1])+$([int]$c[2])"] = [int]$c[0] } }
}
# fails closed: a -Ref2 without its frames is refused, never judged on one reference in silence (the store's upkeep strips the
# frames of a proof's earlier runs once nothing in them was written for an hour: framestore.cpp; name the current runs\ walk
# or a walk outside proof\)
if ($Ref2 -and (-not $ref2At.Count -or -not @(Get-ChildItem -LiteralPath (Join-Path $Ref2 'capture') -Filter 'frame_*' -File -ErrorAction SilentlyContinue | Where-Object { $_.Extension -in '.bmp', '.png' }).Count)) {
    throw "frame_check: -Ref2 $Ref2 has no captures.tsv or no frames in capture\ (an earlier proof run's frames are removed by the store's upkeep)"
}
$ref2Missing = 0
New-Item -ItemType Directory -Force $out, (Join-Path $out 'sheets') | Out-Null
$log = Join-Path $out 'check.txt'
Set-Content -LiteralPath $log "frame_check $(Get-Date -Format s): run $Run, install $Install, device $Device"
$dev = @()
if ($Device -eq 'chain') {
    $exe = Join-Path $Install 'EXE'
    if (Test-Path -LiteralPath (Join-Path $exe 'd3d8.dll')) {
        $chain = Join-Path $out 'chain'
        New-Item -ItemType Directory -Force $chain | Out-Null
        Get-ChildItem -LiteralPath $exe -File | Where-Object { $_.Name -match '^(d3d8\.dll|d3d9\.dll|dxwrapper\.(dll|ini)|ReShade.*\.ini|dacom\.ini)$' } |
            Copy-Item -Destination $chain -Force
        $dev = @('--chain', $chain)
    } else { $dev = @('--chain', 'system') }
}
# the card's two resolves (docs\game\rendering.md "The card's two resolves") exist only where the chain multisamples: the
# install's dxwrapper with AntiAliasing on (the HD Editions); elsewhere no frame is excused by them
$wini = if ($dev.Count -eq 2 -and $dev[1] -ne 'system') { Join-Path $dev[1] 'dxwrapper.ini' } else { '' }
$resolves = $wini -and (Test-Path -LiteralPath $wini) -and ((Get-Content -LiteralPath $wini) -match '^\s*AntiAliasing\s*=\s*1\b')
# the frames E1's judge flagged, by transition and frame after its begin mark (the plan's run: its trace and findings)
$flag = @{}
if ($Plan) {
    $begin = @{}; $f = 0
    foreach ($l in [IO.File]::ReadLines((Join-Path $Plan 'uitrace.txt'))) {
        if ($l.StartsWith('F ')) { $f = [int]($l.Split(' ')[1]) } elseif ($l -match '^M begin (\S+)') { $begin[$Matches[1]] = $f }
    }
    foreach ($r in (Import-Csv -LiteralPath (Join-Path $Plan 'findings.tsv') -Delimiter "`t")) {
        if ($begin.ContainsKey($r.transition)) { $flag["$($r.transition)+$([int]$r.picture - $begin[$r.transition])"] += @("$($r.rule) $($r.control)") }
    }
}
. (Join-Path $PSScriptRoot 'invoke_drawer.ps1') # Invoke-Drawer: a drawer that ended with no answer of its own drawn once more
$rows = @(Get-Content -LiteralPath (Join-Path $Run 'captures.tsv') | ForEach-Object { $c = $_ -split "`t"; [pscustomobject]@{ n = [int]$c[0]; tag = $c[1]; off = [int]$c[2] } })
# (by its count: `if ($Frames)` read -Frames 0, an array of one 0, as false and judged every frame: 5 Dec 2026)
if ($Frames.Count) { $rows = @($rows | Where-Object { $Frames -contains $_.n }) }
$bad = 0; $proven = 0; $t0 = Get-Date
foreach ($r in $rows) {
    $n = $r.n; $key = "$($r.tag)+$($r.off)"
    $why = if ($flag.ContainsKey($key)) { 'E1 flagged: ' + ($flag[$key] -join '; ') } else { '' }
    # (the bench's pictures are PNG; the game's frame_<n>.bmp may be packed as .png: the judges take either, framestore.cpp)
    $f = Join-Path $out "f$n.png"
    $fo = Invoke-Drawer (@('classic', 'frame', '--install', $Install, '--cap', $cap, '--frame', $n, '--out', $f) + $dev)
    $fx = $LASTEXITCODE
    $ro = Invoke-Drawer (@('classic', 'replay', '--cap', $cap, '--frame', $n, '--out', (Join-Path $out "replay_$n.png")) + $dev)
    # (a drawer that failed is named in check.txt with its own error line: 28 Nov 2026, VAN 3840x2160 docked0 frames 16-20 had
    # no picture and no cause, the verb's stderr filtered out)
    $fo = @($fo) + @($ro | Where-Object { $_ -match '^flbench drawer retried' })
    if ($LASTEXITCODE -ne 0) { $fo = @($fo) + "flbench classic replay exit ${LASTEXITCODE}: $(($ro | Select-Object -Last 2) -join ' / ')" }
    $sheet = if ($Sheets -eq 'all' -or ($Sheets -eq 'flagged' -and $why)) { @('--sheet', (Join-Path $out ("sheets\{0}_{1}_{2}.png" -f $n, $r.tag, $r.off))) } else { @() }
    $more = @()
    if ($ref2At.ContainsKey($key)) {
        $g2 = Join-Path $Ref2 ("capture\frame_{0}.bmp" -f $ref2At[$key])
        if (-not (Test-Path -LiteralPath $g2)) { $g2 = [IO.Path]::ChangeExtension($g2, '.png') }
        if (Test-Path -LiteralPath $g2) { $more += @('--ref2', $g2) } else { $ref2Missing++ }
    }
    $c = & $python -I $cmp --ref (Join-Path $cap "frame_$n.bmp") --composite $f --native "$f.native.bmp" --replay (Join-Path $out "replay_$n.png") `
        --draws (Join-Path $cap "frame_$n.draws.txt") --elements "$f.elements.txt" --report "$f.report.txt" --tag "#$n $key" @more @sheet 2>&1
    $cx = $LASTEXITCODE
    # the second draws: the composite and the replay again, each by a new process, up to $SecondDraws times while not proven
    for ($k = 2; $cx -eq 4 -and $k -le $SecondDraws + 1; $k++) {
        $f2 = Join-Path $out "f${n}_$k.png"
        $r2 = Join-Path $out "replay_${n}_$k.png"
        $fo = @($fo) + @(Invoke-Drawer (@('classic', 'frame', '--install', $Install, '--cap', $cap, '--frame', $n, '--out', $f2) + $dev) | Where-Object { $_ -match '^flbench drawer retried' })
        $fo = @($fo) + @(Invoke-Drawer (@('classic', 'replay', '--cap', $cap, '--frame', $n, '--out', $r2) + $dev) | Where-Object { $_ -match '^flbench drawer retried' })
        if (-not ((Test-Path -LiteralPath $f2) -and (Test-Path -LiteralPath $r2))) { break }
        $more += @('--composite2', $f2, '--replay2', $r2)
        $c = & $python -I $cmp --ref (Join-Path $cap "frame_$n.bmp") --composite $f --native "$f.native.bmp" --replay (Join-Path $out "replay_$n.png") `
            --draws (Join-Path $cap "frame_$n.draws.txt") --elements "$f.elements.txt" --report "$f.report.txt" --tag "#$n $key" @more @sheet 2>&1
        $cx = $LASTEXITCODE
    }
    # the second reference (326_ "PROOFS 4", as hud2_check.ps1's since PROOFS 2): on a multisampling chain, the card's two
    # resolves of an 8x4 block (resolve_states.py) over the composites drawn so far and as many drawn one triangle a call
    # (FLBENCH_CHUNK=1), on the pixels of the elements not proven (frame_compare.py --write-judged); nothing left there: every
    # miss is the card's resolve, the frame proven by it, named so
    # an element with no pixel left to judge (all under left-out draws: frame_compare.py's FRAME line counts them) is not proven
    # by anything here: the resolves judge only misses, and it has none to judge (fails closed: an empty mask proves nothing)
    # a 3D view's wire replayed with its facts present (frame_compare.py REPLAYED_NOT_PROVEN) is not proven by the resolves either
    $unjudged = 0; foreach ($l in $c) {
        if ("$l" -match '^FRAME .*elements with no pixel left: (\d+)') { $unjudged = [int]$Matches[1] }
        if ("$l" -match '^FRAME .*3D views replayed with their facts: (\d+)') { $unjudged += [int]$Matches[1] }
        if ("$l" -match '^FRAME .*records cut short: (\d+)') { $unjudged += [int]$Matches[1] }   # (the capture's walk of the controls faulted)
    }
    if ($cx -eq 4 -and $resolves) {
        $judged = Join-Path $out "judged_$n.png"
        $null = & $python -I $cmp --ref (Join-Path $cap "frame_$n.bmp") --composite $f --native "$f.native.bmp" --replay (Join-Path $out "replay_$n.png") `
            --draws (Join-Path $cap "frame_$n.draws.txt") --elements "$f.elements.txt" --report "$f.report.txt" --tag "#$n $key" @more --write-judged $judged 2>&1
        $env:FLBENCH_CHUNK = '1'
        $chunks = @(for ($k = 1; $k -le 3; $k++) {
            $ck = Join-Path $out "f${n}_chunk_$k.png"
            $null = Invoke-Drawer (@('classic', 'frame', '--install', $Install, '--cap', $cap, '--frame', $n, '--out', $ck) + $dev)
            $ck
        })
        Remove-Item Env:FLBENCH_CHUNK
        $pics = @($f) + @(for ($k = 2; $k -le $SecondDraws + 1; $k++) { Join-Path $out "f${n}_$k.png" }) + $chunks | Where-Object { Test-Path -LiteralPath $_ }
        if (Test-Path -LiteralPath $judged) {
            $rs = & $python -I (Join-Path $PSScriptRoot 'resolve_states.py') (Join-Path $cap "frame_$n.bmp") @pics --mask $judged 2>&1
            $rx = $LASTEXITCODE
            $c = @($c) + "RESOLVES #$n $key`: $(($rs | Select-Object -Last 1)) -> $(if ($rx -eq 0 -and $unjudged) { "the misses settled, but NOT PROVEN: $unjudged element(s) with no pixel left to judge, 3D view(s) replayed with their facts or records cut short" } elseif ($rx -eq 0) { 'PROVEN by the card''s two resolves' } else { 'NOT PROVEN' })"
            if ($rx -eq 0 -and -not $unjudged) { $cx = 0 }
        }
    }
    # the frame verb's own verdict: 0 or 4 (a level-2 or text difference, a 3D view's wire not built: judged above by the pixels
    # and frame_compare.py) drew the pictures judged; any other exit (1 an argument or file error, 5 the device refused) drew none
    # of this run, so a picture an earlier run left in -Check is never judged as this one's (fails closed)
    if ($fx -ne 0 -and $fx -ne 4) { $c = @($c) + "NOT PROVEN #$n ${key}: the frame verb exit $fx (no picture of this run)"; $cx = 4 }
    if ($cx -eq 0) { $proven++ } else { $bad++ }
    Add-Content -LiteralPath $log ("--- #{0} {1}{2} (frame verb exit {3})" -f $n, $key, $(if ($why) { " [$why]" } else { '' }), $fx)
    Add-Content -LiteralPath $log (($fo | Where-Object { "$_" -match '^(controls drawn|composite:|records alone|text from|fonts:|session: material|flbench)' }) -join "`n")
    Add-Content -LiteralPath $log ($c -join "`n")
}
$s = "frames {0}: {1} with every element proven, {2} not; {3:N0} s" -f $rows.Count, $proven, $bad, ((Get-Date) - $t0).TotalSeconds
if ($ref2Missing) { $s += "; WARNING: $ref2Missing frame(s) judged without their -Ref2 frame (missing in $Ref2\capture)" }
Add-Content -LiteralPath $log $s
# the game's frames, judged, packed as lossless PNG (the BMP goes only when the PNG reads back the same: framestore.cpp)
$packed = @(& $bench store pack $cap 2>&1 | ForEach-Object { "$_" }); if ($packed.Count) { Add-Content -LiteralPath $log $packed }
$s
exit $(if ($bad) { 4 } else { 0 })
