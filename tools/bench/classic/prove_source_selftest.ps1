# prove_source_selftest.ps1 - self-test of prove_source.ps1 (flbench prove's "the source stood still" check) on a made-up
# install in a temp folder. Starts no game, touches no install.
#   tools\bench\classic\prove_source_selftest.ps1          exit 0 = PASS, 1 = FAIL
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'prove_source.ps1')
$script:bad = 0; $script:n = 0
function Check([bool]$ok, [string]$what, [string]$detail = '') {
    $script:n++
    if ($ok) { "ok   $what" } else { $script:bad++; "FAIL $what$(if ($detail) { "`n       $detail" })" }
}
$root = Join-Path ([IO.Path]::GetTempPath()) ('prove_source_selftest_' + [Guid]::NewGuid().ToString('N').Substring(0, 8))
$ini = Join-Path $root 'EXE\ReShade.ini'; $ini2 = Join-Path $root 'EXE\ReShade2.ini'
$dll = Join-Path $root 'EXE\d3d9.dll'; $far = Join-Path $root 'DATA\ReShade.ini'   # (same name, not the EXE folder's: by time)
$iniText = "[GENERAL]`r`nPresetPath=C:\x\EXE\ReShadePreset.ini`r`n[OVERLAY]`r`nShowFPS=2`r`n"
function Set-Old([string]$p) { [IO.File]::SetLastWriteTimeUtc($p, [datetime]::new(2026, 11, 1, 0, 0, 0, [DateTimeKind]::Utc)) }
function Reset-Tree {
    if (Test-Path -LiteralPath $root) { [IO.Directory]::Delete($root, $true) }
    New-Item -ItemType Directory -Force (Join-Path $root 'EXE'), (Join-Path $root 'DATA') | Out-Null
    [IO.File]::WriteAllText($ini, $iniText); [IO.File]::WriteAllText($ini2, $iniText.Replace('2', '1'))
    [IO.File]::WriteAllBytes($dll, [byte[]](1..64)); [IO.File]::WriteAllText($far, $iniText)
    foreach ($p in $ini, $ini2, $dll, $far) { Set-Old $p }
}
function Get-Diff([scriptblock]$change) {
    Reset-Tree
    $before = @(Get-FLProveSourceList $root)
    & $change
    $after = @(Get-FLProveSourceList $root)
    @(Compare-FLProveSourceList $before $after)
}
try {
    $d = Get-Diff { }
    Check ($d.Count -eq 0) 'nothing changed: the source stands' ($d -join '; ')

    # the case it exists for: another game rewrites both ini files with the same bytes (the time moves)
    $d = Get-Diff { [IO.File]::WriteAllText($ini, $iniText); [IO.File]::WriteAllText($ini2, $iniText.Replace('2', '1')); [IO.File]::SetLastWriteTimeUtc($ini, [datetime]::UtcNow); [IO.File]::SetLastWriteTimeUtc($ini2, [datetime]::UtcNow) }
    Check ($d.Count -eq 0) 'ReShade.ini / ReShade2.ini rewritten with the same content: the source stands' ($d -join '; ')

    # still fails closed: a content change of the same size (ShowFPS=2 -> 3), in either file, with or without a time change
    $d = Get-Diff { [IO.File]::WriteAllText($ini, $iniText.Replace('ShowFPS=2', 'ShowFPS=3')); Set-Old $ini }
    Check ($d.Count -eq 2 -and ($d -join ' ') -match 'ReShade\.ini\|\d+\|sha256:') 'ReShade.ini changed at the same size and time: SOURCE CHANGED' ($d -join '; ')
    $d = Get-Diff { [IO.File]::WriteAllText($ini2, $iniText.Replace('C:\x', 'C:\y')) }
    Check ($d.Count -eq 2 -and ($d -join ' ') -match 'ReShade2\.ini') 'ReShade2.ini PresetPath changed: SOURCE CHANGED' ($d -join '; ')
    $d = @(Get-Diff { [IO.File]::Delete($ini) })   # (@(): one line comes back from a function as a bare string)
    Check ($d.Count -eq 1 -and $d[0] -like '<= \EXE\ReShade.ini|*') 'ReShade.ini deleted: SOURCE CHANGED' ($d -join '; ')

    # still fails closed: an ini held by a writer past the retries is never read as unchanged, and the listing does not throw
    $d = Get-Diff {
        $script:held = [IO.File]::Open($ini, [IO.FileMode]::Open, [IO.FileAccess]::ReadWrite, [IO.FileShare]::None)
    }
    try { $listed = @(Get-FLProveSourceList $root) } finally { $script:held.Dispose() }
    $line = @($listed | Where-Object { $_ -like '\EXE\ReShade.ini|*' })
    Check ($d.Count -eq 2 -and $line.Count -eq 1 -and $line[0] -match '\|unreadable:[0-9a-f]{32}$') 'ReShade.ini unreadable: SOURCE CHANGED, no throw' (($d + $line) -join '; ')

    # never weakened for any other file: its time alone still counts
    $d = Get-Diff { [IO.File]::SetLastWriteTimeUtc($dll, [datetime]::UtcNow) }
    Check ($d.Count -eq 2 -and ($d -join ' ') -match 'd3d9\.dll') 'EXE\d3d9.dll touched (time only): SOURCE CHANGED' ($d -join '; ')
    $d = Get-Diff { [IO.File]::SetLastWriteTimeUtc($far, [datetime]::UtcNow) }
    Check ($d.Count -eq 2 -and ($d -join ' ') -match 'DATA\\ReShade\.ini') 'DATA\ReShade.ini (not the EXE folder''s) touched: SOURCE CHANGED' ($d -join '; ')
    $d = @(Get-Diff { [IO.File]::WriteAllText((Join-Path $root 'EXE\ReShade3.ini'), $iniText) })
    Check ($d.Count -eq 1 -and $d[0] -like '=> \EXE\ReShade3.ini|*') 'a new file: SOURCE CHANGED' ($d -join '; ')
} finally {
    if (Test-Path -LiteralPath $root) { [IO.Directory]::Delete($root, $true) }
}
"$($script:n) checks, $($script:bad) failed: $(if ($script:bad) { 'FAIL' } else { 'PASS' })"
exit $(if ($script:bad) { 1 } else { 0 })
