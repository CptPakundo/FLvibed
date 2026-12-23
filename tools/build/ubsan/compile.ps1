# Parallel compile for build.cmd testubsan (offline unit C2): clang-cl has no /MP, and one clang-cl over ~100 sources takes about 3 minutes.
# Compiles every source of two list files with the same flags, N at a time (default 8: the machine is shared), one object each.
# Environment (set by build.cmd): UB_CC = clang-cl.exe, UB_FLAGS = the flags, UB_SHOW = 1 prints the compiler's warnings too.
# Usage (build.cmd runs it): compile.ps1 -Link <list of sources that make the exe> -Views <list of sources compiled only> -Out <obj dir>
#   -Rsp <response file written with the exe's objects>.   Exit code 0 = every source compiled.
param([Parameter(Mandatory)][string]$Link, [Parameter(Mandatory)][string]$Views, [Parameter(Mandatory)][string]$Out,
      [Parameter(Mandatory)][string]$Rsp, [int]$Jobs = 8)
$ErrorActionPreference = 'Stop'
$cc = $env:UB_CC
$flags = $env:UB_FLAGS
$show = $env:UB_SHOW -eq '1'
New-Item -ItemType Directory -Force $Out | Out-Null
$linkSrc = @(Get-Content $Link | Where-Object { $_.Trim() })
$viewSrc = @(Get-Content $Views | Where-Object { $_.Trim() })
$all = @(); foreach ($s in $linkSrc) { $all += , @($s, $true) }; foreach ($s in $viewSrc) { $all += , @($s, $false) }
$objs = @{}
foreach ($a in $all) {
    $stem = [IO.Path]::GetFileNameWithoutExtension($a[0])
    if ($objs.ContainsKey($stem)) { throw "two sources named $stem (the objects would clash): $($a[0]) and $($objs[$stem])" }
    $objs[$stem] = $a[0]
}
$running = New-Object System.Collections.ArrayList
$failed = 0
function Reap([bool]$all) {
    while ($running.Count -gt 0) {
        $done = $running | Where-Object { $_.P.HasExited } | Select-Object -First 1
        if (-not $done) { if (-not $all -and $running.Count -lt $Jobs) { return }; Start-Sleep -Milliseconds 50; continue }
        $running.Remove($done)
        $text = (Get-Content $done.Log -Raw -ErrorAction SilentlyContinue)
        if ($text) { $text = $text.Trim() }
        if ($done.P.ExitCode -ne 0) { $script:failed++; "FAILED: $($done.Src)"; $text }
        elseif ($show -and $text) { $text }
        if (-not $all -and $running.Count -lt $Jobs) { return }
    }
}
foreach ($a in $all) {
    $src = $a[0]
    $obj = Join-Path $Out ([IO.Path]::GetFileNameWithoutExtension($src) + '.obj')
    $log = [IO.Path]::ChangeExtension($obj, '.log')
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $env:ComSpec
    # the compiler's output goes to a file per source (a pipe fills when a flag such as -Wall floods warnings)
    $psi.Arguments = "/c `"`"$cc`" $flags /c /Fo`"$obj`" `"$src`" > `"$log`" 2>&1`""
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $p = [Diagnostics.Process]::Start($psi)
    [void]$running.Add([pscustomobject]@{ P = $p; Src = $src; Log = $log })
    while ($running.Count -ge $Jobs) { Reap $false }
}
Reap $true
if ($failed) { "$failed source(s) failed to compile"; exit 1 }
Set-Content -Path $Rsp -Value (@($linkSrc | ForEach-Object { Join-Path $Out ([IO.Path]::GetFileNameWithoutExtension($_) + '.obj') }))
exit 0
