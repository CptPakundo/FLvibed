# classic_check.ps1 - the classic-HUD drawer's proof against a reference capture (audit 326_ C1; 328_): per size and frame, the
# native drawing (flbench classic draw: its level-2 check against the game's calls), the mask of every other draw (the
# capture's other calls replayed alone over FF00FF), the pixel check per element (classic_compare.py), and the replay of the
# whole frame (the drawer and the wrapper table alone). No game. Output: <Out>\ (pictures, sheets, check.txt).
#   tools\bench\classic\classic_check.ps1 -Cap <capture folder: the one holding 1280x800\ ...> -Install <game folder>
#     [-Sizes 1280x800,1920x1080,3840x2160] [-Frames 0,1,2,3] [-Out <folder>] [-Controls NNBackground,ManeuverFrame,ManeuverTab]
#     [-Device chain|d3d9] [-SpreadRuns 3]
# -SpreadRuns: the replay drawn that many times more; pixels where the repeats differ by more than 2 are the card's run-to-run
# spread, their own class in the pixel check (classic_compare.py --spread).
# -Device chain (the default; audit 328_ C1b): every picture is drawn through the install's own Direct3D 8 chain - a copy of its
# EXE folder's d3d8.dll, dxwrapper.dll / .ini, d3d9.dll, ReShade*.ini and dacom.ini in <Out>\chain (the bench never writes into
# the install), or the system's d3d8.dll when the install has none (vanilla 1.1). -Device d3d9: the drawer's own Direct3D 9
# device and wrapper table (C1's path).
param([Parameter(Mandatory)][string]$Cap, [Parameter(Mandatory)][string]$Install, [string[]]$Sizes = @('1280x800', '1920x1080', '3840x2160'),
      [int[]]$Frames = @(0, 1, 2, 3), [string]$Out = '', [string]$Controls = 'NNBackground,ManeuverFrame,ManeuverTab',
      [ValidateSet('chain', 'd3d9')][string]$Device = 'chain', [int]$SpreadRuns = 3)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) -Parent
$bench = Join-Path $root 'build\bench\flbench.exe'
$python = Join-Path $root 'research\tools\ocr\.venv\Scripts\python.exe'
$cmp = Join-Path $PSScriptRoot 'classic_compare.py'
if (-not $Out) { $Out = Join-Path $Cap 'check' }
New-Item -ItemType Directory -Force $Out | Out-Null
$log = Join-Path $Out 'check.txt'
Set-Content -LiteralPath $log "classic_check $(Get-Date -Format s): capture $Cap, install $Install, device $Device"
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
foreach ($s in $Sizes) {
    $dir = Join-Path $Cap $s
    foreach ($f in $Frames) {
        $tag = "${s}_f$f"
        $native = Join-Path $Out "native_$tag.bmp"
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $r = & $bench classic draw --install $Install --cap $dir --frame $f --controls $Controls --out $native @dev 2>&1
        $code = $LASTEXITCODE
        $ms = $sw.ElapsedMilliseconds
        Add-Content -LiteralPath $log "=== $tag (native draw exit $code, $ms ms)"
        Add-Content -LiteralPath $log ($r | Where-Object { $_ -notmatch 'L2 .*: EQUAL$' })
        "$tag native exit $code ($ms ms): $(($r | Select-String 'level 2:').Line)"
        if ($code -ne 0) { $fail++ }
        $el = "$native.elements.txt"
        $mine = @(Get-Content -LiteralPath $el | ForEach-Object { ($_ -split ' ') | Select-Object -Skip 3 }) -join ','
        $others = Join-Path $Out "others_$tag.bmp"
        $null = & $bench classic replay --cap $dir --frame $f --except $mine --clear FF00FF --out $others @dev
        $replay = Join-Path $Out "replay_$tag.bmp"
        $null = & $bench classic replay --cap $dir --frame $f --out $replay @dev
        # the card's spread: the same calls drawn $SpreadRuns times more (classic_compare.py --spread; 328_ C1b)
        $reps = @($replay)
        for ($k = 1; $k -le $SpreadRuns; $k++) {
            $rk = Join-Path $Out "spread_${tag}_$k.bmp"
            $null = & $bench classic replay --cap $dir --frame $f --out $rk @dev
            $reps += $rk
        }
        $spread = $reps -join ','
        # the elements' own game draws alone (every other draw left out): what a pixel owes to the draws before it
        $n = @(Get-Content -LiteralPath (Join-Path $dir "frame_$f.draws.txt") | Where-Object { $_ -match '^draw ' }).Count
        $own = @($mine -split ',' | Where-Object { $_ } | ForEach-Object { [int]$_ })
        $notMine = @(0..($n - 1) | Where-Object { $_ -notin $own }) -join ','
        $alone = Join-Path $Out "alone_$tag.bmp"
        $null = & $bench classic replay --cap $dir --frame $f --except $notMine --out $alone @dev
        $c = & $python -I $cmp --ref (Join-Path $dir "frame_$f.bmp") --bench $native --draws (Join-Path $dir "frame_$f.draws.txt") --elements $el --others $others --spread $spread --alone $alone --out (Join-Path $Out 'sheets') --tag $tag 2>&1
        if ($LASTEXITCODE -ne 0) { $fail++ }
        $c2 = & $python -I $cmp --ref (Join-Path $dir "frame_$f.bmp") --bench $replay --draws (Join-Path $dir "frame_$f.draws.txt") --spread $spread --out (Join-Path $Out 'sheets') --tag "$tag replay" --full 2>&1
        # the builder alone: the native drawing against the drawer's replay of the game's own calls (the same device path)
        $c3 = & $python -I $cmp --ref $replay --bench $native --draws (Join-Path $dir "frame_$f.draws.txt") --elements $el --others $others --spread $spread --alone $alone --out (Join-Path $Out 'sheets_builder') --tag "$tag builder" 2>&1
        Add-Content -LiteralPath $log ($c + $c2 + $c3)
        $c; $c2; $c3
    }
}
"classic_check: $(if ($fail) { "$fail checks not proven" } else { 'every element proven' }) -> $log"
exit $(if ($fail) { 4 } else { 0 })
