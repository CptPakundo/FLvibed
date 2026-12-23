# Names the FLvibed.dll addresses of a crash recorder block (EXE\FLvibed_crash.log, core\host\crashlog.cpp) from the filed
# symbols of the build that wrote it: research\game\symbols\<version>\ in the main checkout (git-ignored, private: the symbols
# hold build paths; tools\build\package.ps1 files each release's FLvibed.dll, .pdb, .map and build_info.txt there). Plain text,
# no debugger: the linker's .map gives every function's address.
# Which build: a block from 0.5.0 on prints "FLvibed <version> image stamp 0x<link stamp>" (the DLL's PE header stamp, the
# .map's "Timestamp is"); an older block only "build <date> <time>" (crashlog.cpp's __DATE__ __TIME__), a string that is
# inside its DLL, so the folder whose FLvibed.dll holds it is the build. No folder matches: the block is printed unchanged
# with the reason, never named from another build (fails closed). A dev build has no filed symbols.
# A folder may hold uncertain.tsv (rva_start, rva_end, name, object): ranges where its symbols come from a rebuild whose code
# differs from the shipped DLL (0.4.7 and 0.4.8, filed after the fact: their README.txt). A name there is marked "unsure".
# Usage (PowerShell): tools\build\crashsym.ps1 <crash log> [-Symbols <folder of symbol folders>] [-Last <n blocks, 0 = all>]
param([Parameter(Mandatory)][string]$Log, [string]$Symbols = '', [int]$Last = 0)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (-not $Symbols) {
    # the main checkout's (a lane is a worktree of it; its own research\ has no symbols)
    $common = "$(git -C $root rev-parse --path-format=absolute --git-common-dir 2>$null)"
    $main = if ($common) { Split-Path ([IO.Path]::GetFullPath($common)) -Parent } else { $root }
    $Symbols = Join-Path $main 'research\game\symbols'
}
if (-not (Test-Path -LiteralPath $Log)) { throw "no crash log at $Log" }

function Get-PeStamp([byte[]]$b) {
    if ($b.Length -lt 0x40 -or $b[0] -ne 0x4D -or $b[1] -ne 0x5A) { return $null }
    $pe = [BitConverter]::ToUInt32($b, 0x3C)
    if ($pe + 12 -gt $b.Length -or [BitConverter]::ToUInt32($b, $pe) -ne 0x4550) { return $null }
    [BitConverter]::ToUInt32($b, $pe + 8)
}

# every symbol folder: the shipped DLL's bytes and stamp; the map and the uncertain ranges are read when a block needs them
$folders = @(foreach ($d in @(Get-ChildItem -LiteralPath $Symbols -Directory -ErrorAction SilentlyContinue)) {
    $dll = Join-Path $d.FullName 'FLvibed.dll'; $map = Join-Path $d.FullName 'FLvibed.map'
    if (-not (Test-Path $dll) -or -not (Test-Path $map)) { continue }
    $bytes = [IO.File]::ReadAllBytes($dll)
    # (Latin-1: one char per byte, so the ASCII build string is found as text)
    [pscustomobject]@{ Name = $d.Name; Dir = $d.FullName; Map = $map; Text = [Text.Encoding]::Latin1.GetString($bytes); Stamp = (Get-PeStamp $bytes); Syms = $null; Unsure = $null }
})

function Find-Folder([string]$block) {
    $m = [regex]::Match($block, 'image stamp 0x([0-9A-Fa-f]{8})')
    if ($m.Success) {
        $stamp = [Convert]::ToUInt32($m.Groups[1].Value, 16)
        $f = @($folders | Where-Object { $_.Stamp -eq $stamp })
        if ($f.Count -eq 1) { return $f[0] }
        return "no filed symbols for image stamp $($m.Groups[1].Value)$(if ($f.Count -gt 1) { ' (more than one folder has it)' })"
    }
    $m = [regex]::Match($block, '(?m)^build (\w{3} [ \d]\d \d{4} \d\d:\d\d:\d\d) \((release|dev)\)')
    if (-not $m.Success) { return 'the block names no build (no "image stamp", no "build <date> <time>")' }
    if ($m.Groups[2].Value -eq 'dev') { return 'a dev build: no symbols are filed for dev builds' }
    $f = @($folders | Where-Object { $_.Text.Contains($m.Groups[1].Value) })
    if ($f.Count -eq 1) { return $f[0] }
    "no filed symbols for the build of $($m.Groups[1].Value)$(if ($f.Count -gt 1) { ' (more than one folder has it)' })"
}

function Read-Symbols($f) {
    if ($f.Syms) { return }
    # " 0001:0008a980       ?Name@@...  1008b980 f i object.obj": the third column is the address with the preferred base
    $text = [IO.File]::ReadAllText($f.Map)
    $base = [Convert]::ToUInt32(([regex]::Match($text, 'Preferred load address is ([0-9a-fA-F]+)')).Groups[1].Value, 16)
    $list = [Collections.Generic.List[object]]::new()
    $codeFrom = $null
    foreach ($m in [regex]::Matches($text, '(?m)^ 0001:([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(?:f\s+)?(?:i\s+)?(\S+)\s*$')) {
        $va = [Convert]::ToUInt32($m.Groups[3].Value, 16)
        if ($va -lt $base) { continue }
        $rva = [uint32]($va - $base)
        if ($null -eq $codeFrom) { $codeFrom = $rva - [Convert]::ToUInt32($m.Groups[1].Value, 16) } # (the section's own RVA)
        $list.Add([pscustomobject]@{ Rva = $rva; Name = $m.Groups[2].Value; Obj = $m.Groups[4].Value })
    }
    $f.Syms = @($list | Sort-Object Rva)
    # the code section's end from the map's segment table (" 0001:00000000 000a1234H .text$mn  CODE"): an address past it
    # (a data address in "read of FLvibed.dll+0x...") is no function - 165_ advisory B
    $codeLen = 0
    foreach ($m in [regex]::Matches($text, '(?m)^ 0001:([0-9a-f]{8}) ([0-9a-f]{8})H\s+\S+\s+CODE')) {
        $end = [Convert]::ToUInt32($m.Groups[1].Value, 16) + [Convert]::ToUInt32($m.Groups[2].Value, 16)
        if ($end -gt $codeLen) { $codeLen = $end }
    }
    $f | Add-Member -Force CodeFrom $codeFrom
    $f | Add-Member -Force CodeTo $(if ($codeLen -and $null -ne $codeFrom) { $codeFrom + $codeLen } else { $null })
    $f.Unsure = @()
    $u = Join-Path $f.Dir 'uncertain.tsv'
    if (Test-Path $u) {
        $f.Unsure = @(Get-Content $u | Where-Object { $_ -and -not $_.StartsWith('#') } | ForEach-Object {
            $c = $_ -split "`t"; [pscustomobject]@{ From = [Convert]::ToUInt32($c[0], 16); To = [Convert]::ToUInt32($c[1], 16) } })
    }
}

function Get-Name($f, [uint32]$rva) {
    if ($null -ne $f.CodeTo -and ($rva -lt $f.CodeFrom -or $rva -ge $f.CodeTo)) { return '(outside the code section: data or a header, no function)' }
    $s = $f.Syms; $lo = 0; $hi = $s.Count - 1; $at = -1
    while ($lo -le $hi) { $mid = [int](($lo + $hi) / 2); if ($s[$mid].Rva -le $rva) { $at = $mid; $lo = $mid + 1 } else { $hi = $mid - 1 } }
    if ($at -lt 0) { return '(before the first function)' }
    $e = $s[$at]
    $unsure = @($f.Unsure | Where-Object { $rva -ge $_.From -and $rva -lt $_.To }).Count -gt 0
    "$($e.Name)+0x$('{0:X}' -f ($rva - $e.Rva)) ($($e.Obj))$(if ($unsure) { ' [unsure: the rebuild differs here; the object is likely right]' })"
}

$text = [IO.File]::ReadAllText((Resolve-Path -LiteralPath $Log))
# (a header anywhere starts a block: a block whose last line never finished - a test start killed while writing its
# "minidump:" line - has the next header on that same line, and was glued to it - 165_ advisory C)
$blocks = @($text -split '(?===== FLvibed crash recorder:)' | Where-Object { $_ -match '^==== FLvibed crash recorder:' })
if (-not $blocks.Count) { throw "no crash recorder block in $Log" }
if ($Last -gt 0) { $blocks = @($blocks | Select-Object -Last $Last) }
foreach ($b in $blocks) {
    $f = Find-Folder $b
    if ($f -is [string]) { "(crashsym: $f; the block unchanged)"; $b.TrimEnd(); ''; continue }
    Read-Symbols $f
    "(crashsym: symbols of $($f.Name))"
    foreach ($line in ($b.TrimEnd() -split "`r?`n")) {
        $names = foreach ($m in [regex]::Matches($line, 'FLvibed\.dll\+0x([0-9A-Fa-f]{1,8})')) { Get-Name $f ([Convert]::ToUInt32($m.Groups[1].Value, 16)) }
        if ($names) { "$line   = $($names -join '; ')" } else { $line }
    }
    ''
}
