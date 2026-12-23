# text_check.ps1 - the native text's proof against a reference capture (audit 326_ C2; 334_): per size and frame, the text judge
# (flbench classic text: each logged layout, line page and number batch against the game's, byte for byte and at level 2;
# the frame drawn again with the game's text draws replaced by the native ones), the replay of the game's own calls, and the
# pixel check of the text (classic_compare.py --nomask: the frame is a composite, every other draw the game's own call)
# against the replay (the text builder alone, its whole quads) and against the game's frame (the pixels the text itself writes;
# the art under its transparent texels reported apart). No game. Output: <Out>\ (pictures, sheets, check.txt).
#   tools\bench\classic\text_check.ps1 -Cap <capture folder: the one holding 1280x800\ ...>[,<another>] -Install <game folder>
#     [-Sizes 1280x800,1920x1080,3840x2160] [-Frames 0,1,2,3] [-Out <folder>] [-Device chain|d3d9]
# (each capture folder's sizes that exist are checked; the distinct-texture tally spans them all)
# -Device chain (the default, as classic_check.ps1; audit 328_ C1b): the composite and the replay drawn through the install's own
# Direct3D 8 chain (a copy of its d3d8.dll, dxwrapper, d3d9.dll and inis in <Out>\chain); d3d9: the drawer's own device. The
# builder's pair (composite against replay) goes through a second copy with dxwrapper's forced multisampling off (<Out>\chain_builder:
# 8x MSAA's resolve varies run to run, audit 339_ FINISH); the compare with the game's frame keeps the install's chain.
# -Verb rich (audit 339_ C2b): the same check for the rich text (flbench classic rich: rich fonts, styles, layouts, the surface's
# tiles byte for byte and at level 2; a capture of tools\bench\classic\rich_ref.ps1).
param([Parameter(Mandatory)][string[]]$Cap, [Parameter(Mandatory)][string]$Install, [string[]]$Sizes = @('1280x800', '1920x1080', '3840x2160'),
      [int[]]$Frames = @(0, 1, 2, 3), [string]$Out = '', [ValidateSet('chain', 'd3d9')][string]$Device = 'chain',
      [ValidateSet('text', 'rich')][string]$Verb = 'text')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) -Parent
$bench = Join-Path $root 'build\bench\flbench.exe'
$python = Join-Path $root 'research\tools\ocr\.venv\Scripts\python.exe'
$cmp = Join-Path $PSScriptRoot 'classic_compare.py'
if (-not $Out) { $Out = Join-Path $Cap[0] "${Verb}_check" }
New-Item -ItemType Directory -Force $Out | Out-Null
$log = Join-Path $Out 'check.txt'
Set-Content -LiteralPath $log "text_check $(Get-Date -Format s): verb $Verb, capture $Cap, install $Install, device $Device"
$summary = if ($Verb -eq 'rich') { '^rich texts' } else { '^layouts' }
$dev = @()
$devB = $null
if ($Device -eq 'chain') {
    $exe = Join-Path $Install 'EXE'
    if (Test-Path -LiteralPath (Join-Path $exe 'd3d8.dll')) {
        $chain = Join-Path $Out 'chain'
        New-Item -ItemType Directory -Force $chain | Out-Null
        Get-ChildItem -LiteralPath $exe -File | Where-Object { $_.Name -match '^(d3d8\.dll|d3d9\.dll|dxwrapper\.(dll|ini)|ReShade.*\.ini|dacom\.ini)$' } |
            Copy-Item -Destination $chain -Force
        $dev = @('--chain', $chain)
        # the builder's pair (the composite against the replay: the same commands but the text's) through a second copy with
        # the wrapper's forced multisampling off: HDE's dxwrapper.ini AntiAliasing = 1 makes it 8x, whose resolve varies from run
        # to run on this card (audit 339_ FINISH: 77-656 px by 1-2 and once 4 px by up to 21 between identical renders; with
        # AntiAliasing = 0, four renders bit-identical) - noise in a check of the text's quads. The game compare keeps the
        # install's chain as it is.
        $ini = Join-Path $chain 'dxwrapper.ini'
        if (Test-Path -LiteralPath $ini) {
            $chainB = Join-Path $Out 'chain_builder'
            New-Item -ItemType Directory -Force $chainB | Out-Null
            Get-ChildItem -LiteralPath $chain -File | Where-Object { $_.Name -notmatch '\.log$' } | Copy-Item -Destination $chainB -Force
            $t = [IO.File]::ReadAllText((Join-Path $chainB 'dxwrapper.ini'))
            [IO.File]::WriteAllText((Join-Path $chainB 'dxwrapper.ini'), ($t -replace '(?m)^(\s*AntiAliasing\s*=\s*)\d+', '${1}0'))
            $devB = @('--chain', $chainB)
        }
    } else { $dev = @('--chain', 'system') }
    Add-Content -LiteralPath $log "chain: $($dev[1])$(if ($devB) { "; the builder's pair: $($devB[1]) (AntiAliasing = 0)" })"
}
if (-not $devB) { $devB = $dev }
$fail = 0
$equalPages = @{} # the distinct string textures made byte for byte (their drawn part's hash)
foreach ($cf in $Cap) { foreach ($s in $Sizes) {
    $dir = Join-Path $cf $s
    if (-not (Test-Path -LiteralPath $dir)) { continue }
    foreach ($f in $Frames) {
        # (several captures: each one's files named apart - two captures' 3840x2160_f0 overwrote each other's pictures before)
        $tag = if ($Cap.Count -gt 1) { "$(Split-Path $cf -Leaf)_${s}_f$f" } else { "${s}_f$f" }
        if (-not (Test-Path -LiteralPath (Join-Path $dir "frame_$f.draws.txt"))) { continue }
        $native = Join-Path $Out "${Verb}_$tag.bmp"
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $r = & $bench classic $Verb --install $Install --cap $dir --frame $f --out $native @dev 2>&1
        $code = $LASTEXITCODE
        $ms = $sw.ElapsedMilliseconds
        Add-Content -LiteralPath $log "=== $tag ($Verb judge exit $code, $ms ms)"
        Add-Content -LiteralPath $log $r
        "$tag $Verb exit $code ($ms ms): $(($r | Select-String $summary).Line)"
        if ($code -ne 0) { $fail++ }
        foreach ($l in ($r | Where-Object { "$_" -match 'BYTE-EQUAL' })) { foreach ($m in [regex]::Matches("$l", '#([0-9a-f]{16})')) { $equalPages[$m.Groups[1].Value] = 1 } }
        $replay = Join-Path $Out "replay_$tag.bmp"
        $null = & $bench classic replay --cap $dir --frame $f --out $replay @devB
        # the builder's composite: the same verb through the builder's chain (its own picture when that chain is another)
        $nativeB = $native
        if ("$devB" -ne "$dev") {
            $nativeB = Join-Path $Out "${Verb}_builder_$tag.bmp"
            $null = & $bench classic $Verb --install $Install --cap $dir --frame $f --out $nativeB @devB 2>&1
        }
        $el = "$native.elements.txt"
        $draws = Join-Path $dir "frame_$f.draws.txt"
        # the text's own pixels: its draws alone (the game's calls) over a backdrop no art uses
        $mine = ((Get-Content -LiteralPath $el -Raw) -replace '^element .*? draws\s*', '').Trim() -replace '\s+', ','
        $own = Join-Path $Out "own_$tag.bmp"
        $null = & $bench classic replay --cap $dir --frame $f --only $mine --clear FF00FF --out $own @dev
        # the builder alone: the composite against the drawer's replay of the game's own calls (the same device path), the
        # whole text quads
        $c1 = & $python -I $cmp --ref $replay --bench $nativeB --draws $draws --elements $el --nomask --out (Join-Path $Out 'sheets_builder') --tag "$tag builder" 2>&1
        if ($LASTEXITCODE -ne 0) { $fail++ }
        # against the game's frame: every pixel the text writes judged; the art under its transparent texels is the drawer's
        # (audit 328_ C1b: within 2 through the install's chain), reported as "under"
        $c2 = & $python -I $cmp --ref (Join-Path $dir "frame_$f.bmp") --bench $native --draws $draws --elements $el --nomask --own $own --out (Join-Path $Out 'sheets') --tag "$tag game" 2>&1
        if ($LASTEXITCODE -ne 0) { $fail++ }
        # (no PASS line: nothing was compared - an empty element list - which proves nothing)
        if (-not ($c1 | Where-Object { "$_" -match '^PASS' }) -or -not ($c2 | Where-Object { "$_" -match '^PASS' })) { $fail++; $c2 = @($c2) + 'NOT PROVEN: no element compared' }
        Add-Content -LiteralPath $log ($c1 + $c2)
        $c1; $c2
    }
} }
$tally = "distinct string textures made byte for byte: $($equalPages.Count)"
Add-Content -LiteralPath $log $tally
$tally
"text_check: $(if ($fail) { "$fail checks not proven" } else { 'the text proven at every size and frame (its own pixels against the game, its quads against the replay)' }) -> $log"
exit $(if ($fail) { 4 } else { 0 })
