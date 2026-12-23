# The three targets drawn by the native bench with no game (audit 326_ unit E4): for HD Edition 0.7.1 (the test install), the
# upstream HD Edition (instance hde_upstream) and vanilla (research\game\Vanilla, its encrypted exe's code from the decrypted copy of
# the same build), each: the install report (`flbench install`), the proof plan (`flbench prove --plan-only`), the flight HUD and
# one docked screen drawn natively from HD Edition's recorded frames moved to that install (`flbench classic frame --from`),
# each picture labelled NOT PROVEN until a proof set exists. Then the rebase's own check: a 1280x800 frame drawn at 1920x1080 against
# the frame recorded at 1920x1080 (both records-only), flight and docked. Reads only; writes only under -Out.
#   tools\bench\classic\install_check.ps1 [-Out <folder>]
param(
    [string]$Out = ''
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot\..\..\..").Path
$fb = "$repo\build\bench\flbench.exe"
if (-not (Test-Path $fb)) { throw "no $fb (tools\build\buildlock.ps1 bench)" }
if (-not $Out) { $Out = "$repo\research\experience\runs\bench_e4\$(Get-Date -Format yyyy-MM-dd_HHmm)" }
New-Item -ItemType Directory -Force $Out | Out-Null
$hde = "$repo\Install\Freelancer HD Edition"
$targets = @(
    @{ Name = 'hde071'; Root = $hde; Chain = "$hde\EXE"; Extra = @() },
    @{ Name = 'upstream'; Root = "$repo\Install\instances\hde_upstream\Freelancer HD Edition"; Chain = "$repo\Install\instances\hde_upstream\Freelancer HD Edition\EXE"; Extra = @() },
    @{ Name = 'vanilla'; Root = "$repo\research\game\Vanilla\Freelancer"; Chain = 'system'; Extra = @('--code-exe', "$repo\research\experience\runs\disc_install_2026-10-26\decrypted_exe\Freelancer.exe") }
)
# the recorded frames (HD Edition 0.7.1, classic HUD): flight (audit 334_ C2's capture, frame 0) and docked (339_ C2b's cap3,
# Manhattan, the job board open, frame 0; E2's proof walks ran under HUD 2, whose game pass shows little of a classic screen)
$flight = "$repo\research\experience\runs\classic_ref\2026-11-22_c2\capture"
$docked = "$repo\research\experience\runs\classic_ref\2026-11-22_c2b\cap3"
$lines = @()
foreach ($t in $targets) {
    $n = $t.Name
    & $fb install $t.Root @($t.Extra) --out "$Out\install_$n.txt" | Out-Null
    $lines += "install ${n}: exit $LASTEXITCODE ($(Select-String -Path "$Out\install_$n.txt" -Pattern '^verdict' | ForEach-Object { $_.Line }))"
    & $fb prove $t.Root @($t.Extra) --plan-only > "$Out\prove_$n.txt" 2>&1
    $lines += "prove ${n} --plan-only: exit $LASTEXITCODE"
    foreach ($s in @(@{ K = 'flight'; Cap = "$flight\1280x800"; F = 0 }, @{ K = 'docked'; Cap = "$docked\1280x800"; F = 0 })) {
        $o = "$Out\$($s.K)_$n.bmp"
        & $fb classic frame --install $t.Root @($t.Extra) --cap $s.Cap --frame $s.F --chain $t.Chain --from $hde --out $o > "$o.log" 2>&1
        $code = $LASTEXITCODE
        $r = Get-Content "$o.report.txt"
        $label = $r[0].Substring(0, [Math]::Min(40, $r[0].Length))
        $moved = [string]($r | Select-String '^rebase:' | Select-Object -First 1)
        $drawn = [string]($r | Select-String '^controls drawn' | Select-Object -First 1)
        $lines += ('{0} {1}: exit {2}; {3}...; {4}; {5}' -f $s.K, $n, $code, $label, ($moved -split ' \(')[0], ($drawn -split ';')[0])
    }
}
# the rebase's own check against recorded frames of another size (HD Edition with itself)
foreach ($s in @(@{ K = 'flight'; Small = "$flight\1280x800"; Big = "$flight\1920x1080"; F = 0 }, @{ K = 'docked'; Small = "$docked\1280x800"; Big = "$docked\1920x1080"; F = 0 })) {
    & $fb classic frame --install $hde --cap $s.Big --frame $s.F --chain "$hde\EXE" --records-only --out "$Out\self_$($s.K)_recorded1080.bmp" > $null 2>&1
    & $fb classic frame --install $hde --cap $s.Small --frame $s.F --chain "$hde\EXE" --from $hde --size 1920x1080 --out "$Out\self_$($s.K)_moved1080.bmp" > $null 2>&1
    $lines += "self check $($s.K): drawn from 1280x800 at 1920x1080 against the 1920x1080 record: see self_$($s.K)_*.native.bmp"
}
$lines | Set-Content "$Out\summary.txt"
$lines
"out: $Out"
