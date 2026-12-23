# grabgpu.ps1 - the subtitles' held comm portrait copied on the card (portrait_gpu; core\game\render_copy.cpp) proven on every
# renderer, game-free (flbench classic grabgpu, grabgpu8.cpp): the Reset after it, its picture against the source and against
# GrabRegion's read-back, the control (a read-back then a Reset). TEST-ONLY. The renderers: dxwrapper (HD
# Edition's default, ReShade + forced AA as shipped) / dgvoodoo_new / dgvoodoo_old / legacy: <Chains>\<name>\d3d8.dll; vanilla:
# the system's d3d8.dll (HDE's dacom.ini); fl11: the system's with Freelancer 1.1's DACOM.ini.
# Copies only: each chain folder is copied to <Out>\chains\<name> and run from there; the -Chains folder's hashes.sha256 (when
# it has one) checked before and after.
#   pwsh grabgpu.ps1 -Bench <lane>\build\bench\flbench.exe -Chains <chains folder> -Out <folder> [-Probes reset,compare,time]
#        [-Only a,b] [-Tol 1] [-TolOld 2] [-Frames 60]   (-TolOld: dgvoodoo_old's, dgVoodoo 2.54 truncates: gpuprobe finding 4)
param(
    [Parameter(Mandatory)][string]$Bench,
    [Parameter(Mandatory)][string]$Chains,
    [Parameter(Mandatory)][string]$Out,
    [string]$Probes = 'reset,compare,time',
    [string[]]$Only = @(),
    [int]$Tol = 1, [int]$TolOld = 2, [int]$Frames = 60
)
$ErrorActionPreference = 'Stop'
function Test-Hashes([string]$dir) {
    $file = Join-Path $dir 'hashes.sha256'
    if (-not (Test-Path -LiteralPath $file)) { return 'no hashes.sha256' }
    $bad = foreach ($line in Get-Content -LiteralPath $file) {
        if ($line -notmatch '^([0-9a-f]{64}) \*(.+)$') { continue }
        $p = Join-Path $dir $Matches[2]
        if (-not (Test-Path -LiteralPath $p) -or (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash.ToLowerInvariant() -ne $Matches[1]) { $Matches[2] }
    }
    if ($bad) { return 'CHANGED: ' + ($bad -join ', ') } else { return 'unchanged' }
}
"chains before: $(Test-Hashes $Chains)"
$copies = Join-Path $Out 'chains'
New-Item -ItemType Directory -Force $copies | Out-Null
foreach ($d in Get-ChildItem -LiteralPath $Chains -Directory) {
    Copy-Item -LiteralPath $d.FullName -Destination $copies -Recurse -Force
}
$renderers = [ordered]@{
    dxwrapper    = (Join-Path $copies 'dxwrapper')
    dgvoodoo_new = (Join-Path $copies 'dgvoodoo_new')
    dgvoodoo_old = (Join-Path $copies 'dgvoodoo_old')
    legacy       = (Join-Path $copies 'legacy')
    vanilla      = 'system'
    fl11         = 'system'
}
# the allow-list expected (core\game\render_copy.h Decide): open on Microsoft's Direct3D 8 and DxWrapper 1.3.7700.25, closed on both dgVoodoos
$expectOpen = @{ dxwrapper = $true; dgvoodoo_new = $false; dgvoodoo_old = $false; legacy = $true; vanilla = $true; fl11 = $true }
$start = Get-Date
$summary = foreach ($name in $renderers.Keys) {
    if ($Only.Count -and $Only -notcontains $name) { continue }
    $chain = $renderers[$name]
    $install = if ($name -eq 'fl11') { Join-Path $copies 'fl11_install' } elseif ($chain -eq 'system') { Join-Path $copies 'hde_install' } else { '' }
    $chainTol = if ($name -eq 'dgvoodoo_old') { $TolOld } else { $Tol }
    $a = @('classic', 'grabgpu', '--chain', $chain, '--probes', $Probes, '--out', $Out, '--name', $name, '--tol', $chainTol, '--frames', $Frames)
    if ($install) { $a += @('--install', $install) }
    if ($chain -ne 'system' -and -not (Test-Path -LiteralPath (Join-Path $chain 'd3d8.dll'))) {
        [pscustomobject]@{ renderer = $name; exit = 'MISSING'; seconds = 0; verdicts = 'no d3d8.dll in the chain folder' }; continue
    }
    $t0 = Get-Date
    & $Bench @a *> (Join-Path $Out "run_$name.log")
    $code = $LASTEXITCODE
    $file = Join-Path $Out "grabgpu_$name.txt"
    $v = if (Test-Path -LiteralPath $file) { (Select-String -LiteralPath $file -Pattern '^gate |^verdict |^control|^time|NO DEVICE|NOT RUN' | ForEach-Object Line) -join '; ' } else { 'no output' }
    $gate = if (Test-Path -LiteralPath $file) { [string](Select-String -LiteralPath $file -Pattern '^gate (open|closed)' | Select-Object -First 1 | ForEach-Object { $_.Matches[0].Groups[1].Value }) } else { '' }
    $asExpected = $gate -and (($gate -eq 'open') -eq $expectOpen[$name])
    [pscustomobject]@{ renderer = $name; exit = $code; gate = "$gate ($(if ($asExpected) { 'as expected' } else { 'NOT AS EXPECTED' }))"; seconds = [int]((Get-Date) - $t0).TotalSeconds; verdicts = $v }
}
$summary | Format-List | Out-String -Width 400 | Tee-Object -FilePath (Join-Path $Out 'summary.txt')
"chains after: $(Test-Hashes $Chains)" | Tee-Object -FilePath (Join-Path $Out 'summary.txt') -Append
"run length: $([int]((Get-Date) - $start).TotalSeconds) s" | Tee-Object -FilePath (Join-Path $Out 'summary.txt') -Append
