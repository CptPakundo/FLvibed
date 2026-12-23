# hud2_check.ps1 - HUD 2 drawn natively against the game's frames (audit 326_ unit C6, results 341_): per size and frame of a
# capture made by hud2_ref.ps1, the native picture (flbench classic hud2: the frame's record - or, docked, the page's scene - found
# by its vertices among the frame's draws, replayed by the bench, its passes drawn as the game's kit submits them, level 2 against
# the game's calls, the capture's other calls replayed around them in the game's order; it writes the composed draw list and the
# mask of every other draw beside the picture), the card's spread (the game's calls replayed -SpreadRuns more times, and the
# native picture drawn cold: a pixel the card shades otherwise on a texture's first use is its history, 341_), then the pixel
# check of the element `hud2` (classic_compare.py: 326_ section 4's rule, the edges and the card's spread their own classes, as
# classic_check.ps1) against the game's frame, the whole frame against it, and the cold native picture against the replay of the
# game's own calls (the builder alone). No game.
#   tools\bench\classic\hud2_check.ps1 -Cap <capture folder: the one holding 1280x800\ ...> -Install <game folder>
#     [-Sizes 1280x800,1920x1080,3840x2160] [-Frames 0,1,2,3] [-Out <folder>] [-Device chain|d3d9] [-SpreadRuns 3] [-WarmRuns 3]
#     [-Docked]
# -Docked: the capture is hud2_ref.ps1 -Docked's (rec\ holds the page's scenes).
# -Passes: the records are the draw kit's passes (`hud2 bench passes`, e3_flight.ps1's menu scenes: 326_ "HUD 2 MENUS"), each
# layer found among the frame's draws by its bytes, every kit-format draw of the frame held by one (else cannot judge).
# -Run <engine walk folder> instead of -Cap (326_ "PROOFS 2"): the frames of its captures.tsv from <Run>\capture\, the records
# per frame rec_<n>\ (e1_walk.ps1 -Hud2Pages, with -Docked) or per moment rec_<moment>\ (e3_flight.ps1 -Hud hud2 -Capture). Exit 0 every element proven and every HUD 2 draw
# equal at level 2; 4 not; 1 an error.
# With -Run -Passes each frame's HUD 2 pixels are judged part by part as well (parts_judge.py: the kit's shapes, texts and icons
# the pass records name, each on its own pixel count; <Out>\parts.txt, the misses' sheets in <Out>\parts_sheets\): a frame is
# proven only when its element and every part are (a part's miss, or parts that cannot be judged, fail it).
param([string]$Cap = '', [Parameter(Mandatory)][string]$Install, [string]$Run = '', [string[]]$Sizes = @('1280x800', '1920x1080', '3840x2160'),
      [int[]]$Frames = @(0, 1, 2, 3), [string]$Out = '', [ValidateSet('chain', 'd3d9')][string]$Device = 'chain', [int]$SpreadRuns = 3,
      [int]$WarmRuns = 3, [switch]$Docked, [switch]$Passes)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) -Parent
$bench = Join-Path $root 'build\bench\flbench.exe'
$python = Join-Path $root 'research\tools\ocr\.venv\Scripts\python.exe'
$cmp = Join-Path $PSScriptRoot 'classic_compare.py'
. (Join-Path $PSScriptRoot 'invoke_drawer.ps1') # Invoke-Drawer: a drawer that ended with no answer of its own drawn once more
# (a drawer's retry named in check.txt: its first try's exit and last lines)
function Write-Retried($lines, [string]$what) { foreach ($l in @($lines | Where-Object { "$_" -match '^flbench drawer retried' })) { Add-Content -LiteralPath $log "$what`: $l" } }
if (-not $Cap -and -not $Run) { throw 'hud2_check: -Cap <hud2_ref capture> or -Run <engine walk> needed' }
if (-not $Out) { $Out = Join-Path $(if ($Run) { $Run } else { $Cap }) 'check_hud2' }
New-Item -ItemType Directory -Force $Out | Out-Null
$log = Join-Path $Out 'check.txt'
Set-Content -LiteralPath $log "hud2_check $(Get-Date -Format s): capture $Cap, install $Install, device $Device"
$parts = Join-Path $PSScriptRoot 'parts_judge.py'
$partsTxt = Join-Path $Out 'parts.txt'   # (-Passes: every part's verdict, frame by frame)
if ($Passes -and $Run) { Set-Content -LiteralPath $partsTxt "parts_judge.py per frame $(Get-Date -Format s): $Run" }
$dev = @()
if ($Device -eq 'chain') {
    $exe = Join-Path $Install 'EXE'
    if (Test-Path -LiteralPath (Join-Path $exe 'd3d8.dll')) {
        $chain = Join-Path $Out 'chain'
        New-Item -ItemType Directory -Force $chain | Out-Null
        Get-ChildItem -LiteralPath $exe -File | Where-Object { $_.Name -match '^(d3d8\.dll|d3d9\.dll|dxwrapper\.(dll|ini)|ReShade.*\.ini|dacom\.ini)$' } |
            Copy-Item -Destination $chain -Force
        $dev = @('--chain', $chain)
    } else { $dev = @('--chain', 'system') }
    Add-Content -LiteralPath $log "chain: $($dev[1])"
}
$fail = 0
# the frames: hud2_ref.ps1's (per size <Cap>\<size>\, its records rec\), or with -Run an engine walk's (e3_flight.ps1 -Hud hud2
# -Capture: <Run>\capture\ and per moment its records rec_<moment>\, the rows of <Run>\captures.tsv)
$jobs = @()
if ($Run) {
    foreach ($l in Get-Content -LiteralPath (Join-Path $Run 'captures.tsv')) {
        $c = $l -split "`t"
        # (the records: per frame rec_<n>\ - e1_walk.ps1 -Hud2Pages - else per moment rec_<moment>\ - e3_flight.ps1)
        $rec = Join-Path $Run "rec_$($c[0])"; if (-not (Test-Path -LiteralPath $rec)) { $rec = Join-Path $Run "rec_$($c[1])" }
        $jobs += [pscustomobject]@{ dir = (Join-Path $Run 'capture'); rec = $rec; f = [int]$c[0]; tag = "f$($c[0])_$($c[1])+$($c[2])" }
    }
} else {
    foreach ($s in $Sizes) { foreach ($f in $Frames) { $jobs += [pscustomobject]@{ dir = (Join-Path $Cap $s); rec = (Join-Path (Join-Path $Cap $s) 'rec'); f = $f; tag = "${s}_f$f" } } }
}
$proven = 0
foreach ($j in $jobs) {
    $dir = $j.dir
    $src = if ($Docked) { @('--scenes', $j.rec) } elseif ($Passes) { @('--passes', $j.rec) } else { @('--records', $j.rec) }
    foreach ($f in @($j.f)) {   # (one frame: a loop so `continue` skips to the next)
        $tag = $j.tag
        $native = Join-Path $Out "native_$tag.bmp"
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $r = Invoke-Drawer (@('classic', 'hud2', '--install', $Install) + $src + @('--cap', $dir, '--frame', $f, '--out', $native) + $dev)
        $code = $LASTEXITCODE
        $ms = $sw.ElapsedMilliseconds
        Add-Content -LiteralPath $log "=== $tag (native exit $code, $ms ms)"
        Add-Content -LiteralPath $log $r
        "$tag native exit $code ($ms ms): $(($r | Select-String '^(level 2|NO |FAILED)').Line)"
        if ($code -ne 0) { $fail++; continue }
        $el = "$native.elements.txt"
        $draws = "$native.draws.txt"    # the composed list (the game's lines, the split and native draws), numbered as $el
        $others = "$native.others.bmp" # every other draw alone over FF00FF: the mask
        $cold = Join-Path $Out "native_cold_$tag.bmp"
        Write-Retried (Invoke-Drawer (@('classic', 'hud2', '--install', $Install) + $src + @('--cap', $dir, '--frame', $f, '--out', $cold, '--cold') + $dev)) "cold of $tag"
        $replay = Join-Path $Out "replay_$tag.bmp"
        Write-Retried (Invoke-Drawer (@('classic', 'replay', '--cap', $dir, '--frame', $f, '--out', $replay) + $dev)) "replay of $tag"
        $reps = @($replay)
        for ($k = 1; $k -le $SpreadRuns; $k++) {
            $rk = Join-Path $Out "spread_${tag}_$k.bmp"
            Write-Retried (Invoke-Drawer (@('classic', 'replay', '--cap', $dir, '--frame', $f, '--out', $rk) + $dev)) "spread $k of $tag"
            $reps += $rk
        }
        $ref = Join-Path $dir "frame_$f.bmp"
        # the game judged with the warm and the cold native picture and the replays among the spread pictures (classic_compare.py
        # --spread: counted, not judged; wider than 1 % of the element and it is not proven)
        # and the warm native picture drawn -WarmRuns more times: the card's run-to-run spread of the very picture judged (341_:
        # 1-9 pixels over 2 between runs of the same warm picture at 1280x800)
        $warms = @(for ($k = 1; $k -le $WarmRuns; $k++) {
            $wk = Join-Path $Out "native_warm_${tag}_$k.bmp"
            $wr = Invoke-Drawer (@('classic', 'hud2', '--install', $Install) + $src + @('--cap', $dir, '--frame', $f, '--out', $wk) + $dev)
            $wx = $LASTEXITCODE
            Write-Retried $wr "warm $k of $tag"
            $global:LASTEXITCODE = $wx
            if ($LASTEXITCODE -ne 0) { Add-Content -LiteralPath $log "warm $k of $tag`: native exit ${LASTEXITCODE}: $(($wr | Select-Object -Last 3) -join ' / ')" }
            $wk
        })
        # a spread picture the drawer did not write is left out, named (28 Nov 2026: VAN 1280x800 f6_open_ships2's third warm
        # picture was never written, and classic_compare.py stopped on the missing file before judging the frame); fewer spread
        # pictures only narrow the card's spread, never widen what passes
        $spreadGame = (@($native, $cold) + $warms + $reps | Where-Object {
            $there = (Test-Path -LiteralPath $_) -or (Test-Path -LiteralPath ([IO.Path]::ChangeExtension($_, '.png')))
            if (-not $there) { Add-Content -LiteralPath $log "spread picture not drawn, left out: $_" }
            $there }) -join ','
        # docked, the view sits on the shell's own plates (the same draws' other vertices): nothing masked, a composite as
        # classic\text_check.ps1 judges the text (every other draw the capture's own call replayed in both pictures)
        # (@(...) round the if: a one-item array out of an if is unrolled to its string, and a string splatted is its letters)
        $mask = @(if ($Docked) { '--nomask' } else { '--others', $others })
        $judged = Join-Path $Out "judged_$tag.png" # (the pixels the element check judged: the second reference holds to them)
        # (@(...): one line out of a native command is a string, and `+=` on a string glued the RESOLVES line onto it in check.txt)
        $c = @(& $python -I $cmp --ref $ref --bench $native --draws $draws --elements $el @mask --spread $spreadGame --out (Join-Path $Out 'sheets') --tag $tag --write-cmp $judged 2>&1)
        $cx = $LASTEXITCODE
        # the kit's parts one by one (gap list unit 5, parts_judge.py): the same pixels split into the shapes, texts and icons the
        # pass records name, each held to the rule on its own pixel count (a 1 px frame line is all edge pixels: inside the whole
        # element's 0.05 % it could miss whole). -Passes walks only: their records describe every layer's texture.
        $px = 0; $pp = @(); $partsOne = Join-Path $Out "parts_$tag.txt"
        $judgeParts = { $script:pp = @(& $python -I $parts --run $Run --check $Out --tag $tag --out $partsOne --sheets 2>&1); $script:px = $LASTEXITCODE }
        if ($Passes -and $Run) { & $judgeParts }
        if ($cx -ne 0 -or $px -eq 4) {
            # the second reference (326_ "PROOFS 2"): the card's two resolves of an 8x4 block (resolve_states.py, 341_ C6d) over
            # the bench's pictures of this frame and as many again drawn one triangle a call (FLBENCH_CHUNK=1: more blocks the
            # other way); nothing left: every miss is the card's resolve, and the frame is proven by it, named so. On the pixels the
            # element check judged (--mask, 326_ "PROOFS 4"): a miss outside them is another draw's - the overlays' panels, the
            # capture's own calls replayed - which the element rule never judged either (it failed HD frames whose element had
            # only a few resolve pixels: 0.7.1 1280x800 fight frame 3, 4 px in the element, 2064 px left over the whole frame)
            $env:FLBENCH_CHUNK = '1'
            $chunks = @(for ($k = 1; $k -le $WarmRuns; $k++) {
                $ck = Join-Path $Out "native_chunk_${tag}_$k.bmp"
                Write-Retried (Invoke-Drawer (@('classic', 'hud2', '--install', $Install) + $src + @('--cap', $dir, '--frame', $f, '--out', $ck) + $dev)) "chunk $k of $tag"
                $ck
            })
            Remove-Item Env:FLBENCH_CHUNK
            if ($cx -ne 0) {
                $within = @(if (Test-Path -LiteralPath $judged) { '--mask', $judged })
                $rs = & $python -I (Join-Path $PSScriptRoot 'resolve_states.py') $ref (@($native) + $warms + $chunks | Where-Object { (Test-Path -LiteralPath $_) -or (Test-Path -LiteralPath ([IO.Path]::ChangeExtension($_, '.png'))) }) @within 2>&1
                $rx = $LASTEXITCODE
                $c += "RESOLVES $tag`: $(($rs | Select-Object -Last 1)) -> $(if ($rx -eq 0) { 'PROVEN by the card''s two resolves' } else { 'NOT PROVEN' })"
                if ($rx -eq 0) { $cx = 0 }
            }
            if ($px -eq 4) { & $judgeParts } # (again with the chunk pictures: the parts' second reference reads them too)
        }
        if ($Passes -and $Run) {
            if (Test-Path -LiteralPath $partsOne) { Add-Content -LiteralPath $partsTxt (Get-Content -LiteralPath $partsOne); Remove-Item -LiteralPath $partsOne }
            $c += ($pp | Where-Object { "$_" -match '^PARTS ' })
            if ($px -ne 0 -and $cx -eq 0) { $cx = $px } # (a part missed, or the parts cannot be judged: the frame is not proven)
        }
        if ($cx -ne 0) { $fail++ } else { $proven++ }
        $c2 = @(& $python -I $cmp --ref $ref --bench $native --draws $draws --spread $spreadGame --out (Join-Path $Out 'sheets') --tag "$tag whole" --full 2>&1)
        # the builder alone: the cold native picture against the replay of the game's own calls (the same device path, the same
        # first use of each texture)
        $c3 = @(& $python -I $cmp --ref $replay --bench $cold --draws $draws --elements $el @mask --spread ($reps -join ',') --out (Join-Path $Out 'sheets_builder') --tag "$tag builder" 2>&1)
        Add-Content -LiteralPath $log ($c + $c2 + $c3)
        $c; $c2; $c3
    }
}
"hud2_check: $(if ($fail) { "$fail checks not proven" } else { 'every frame proven' }) -> $log"
# (the line prove_game.ps1 reads, as frame_check.ps1 writes it: frames judged, frames with every element proven)
Add-Content -LiteralPath $log ("frames {0}: {1} with every element proven, {2} not" -f $jobs.Count, $proven, ($jobs.Count - $proven))
# the game's frames, judged, packed as lossless PNG (the BMP goes only when the PNG reads back the same: framestore.cpp)
foreach ($d in @($jobs | ForEach-Object dir | Select-Object -Unique)) { $packed = @(& $bench store pack $d 2>&1 | ForEach-Object { "$_" }); if ($packed.Count) { Add-Content -LiteralPath $log $packed } }
exit $(if ($fail) { 4 } else { 0 })
