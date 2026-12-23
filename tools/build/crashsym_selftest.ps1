# Self-test of tools\build\crashsym.ps1 on a made-up symbols folder (a few hundred bytes of PE header, a three-function map): a
# block is named by its image stamp, an old block by its build string, an address in uncertain.tsv is marked unsure, and a
# block of an unknown build or a dev build is printed unchanged. Game-free, seconds. Exit 0 = pass.
$ErrorActionPreference = 'Stop'
$tmp = Join-Path ([IO.Path]::GetTempPath()) "crashsym_selftest_$PID"
$fail = 0
function Check([bool]$ok, [string]$what) { if ($ok) { "ok   $what" } else { "FAIL $what"; $script:fail++ } }
try {
    $sym = Join-Path $tmp 'symbols\9.9.9'
    New-Item -ItemType Directory -Force $sym | Out-Null
    $b = [byte[]]::new(0x200)
    $b[0] = 0x4D; $b[1] = 0x5A; $b[0x3C] = 0x80; $b[0x80] = 0x50; $b[0x81] = 0x45
    [BitConverter]::GetBytes([uint32]0x6AFBCF08).CopyTo($b, 0x88)
    [Text.Encoding]::ASCII.GetBytes('Nov 15 2026 20:39:52').CopyTo($b, 0x100)
    [IO.File]::WriteAllBytes((Join-Path $sym 'FLvibed.dll'), $b)
    @(
        ' FLvibed', '', ' Timestamp is 6afbcf08 (Sun Nov 15 20:40:00 2026)', '', ' Preferred load address is 10000000', '',
        ' Start         Length     Name                   Class', ' 0001:00000000 00000300H .text$mn                CODE',
        ' 0002:00000000 00000100H .rdata                  DATA', '',
        '  Address         Publics by Value              Rva+Base       Lib:Object', '',
        ' 0001:00000000       ?First@@YAXXZ              10001000 f   a.obj',
        ' 0001:00000100       ?Second@@YAXXZ             10001100 f i b.obj',
        ' 0001:00000200       ?Third@@YAXXZ              10001200 f   c.obj'
    ) | Set-Content (Join-Path $sym 'FLvibed.map')
    "# rva_start`trva_end`tname`tobject", "00001200`t00001300`t?Third@@YAXXZ`tc.obj" | Set-Content (Join-Path $sym 'uncertain.tsv')
    $log = Join-Path $tmp 'FLvibed_crash.log'
    @(
        '==== FLvibed crash recorder: unhandled exception, 2026-11-17 10:00:00.000 pid 1',
        'build Nov 17 2026 09:00:00 (release), FLvibed 9.9.9 image stamp 0x6AFBCF08, FLvibed.dll at 0x0BAD0000',
        'code 0xC0000005 (access violation) at FLvibed.dll+0x00001104, read of 0x00000000 (not in a module)',
        '==== FLvibed crash recorder: unhandled exception, 2026-11-17 10:00:01.000 pid 2',
        'build Nov 15 2026 20:39:52 (release), FLvibed.dll at 0x0BAD0000',
        'code 0xC0000005 (access violation) at FLvibed.dll+0x00001210',
        'minidump: ==== FLvibed crash recorder: unhandled exception, 2026-11-17 10:00:02.000 pid 3', # (a line never finished)
        'build Nov 17 2026 09:00:00 (release), FLvibed 9.9.9 image stamp 0x12345678, FLvibed.dll at 0x0BAD0000',
        'code 0xC0000005 (access violation) at FLvibed.dll+0x00001104',
        '==== FLvibed crash recorder: unhandled exception, 2026-11-17 10:00:03.000 pid 4',
        'build Nov 17 2026 09:00:00 (dev), FLvibed.dll at 0x0BAD0000',
        'code 0xC0000005 (access violation) at FLvibed.dll+0x00001104',
        '==== FLvibed crash recorder: unhandled exception, 2026-11-17 10:00:04.000 pid 5',
        'build Nov 17 2026 09:00:00 (release), FLvibed 9.9.9 image stamp 0x6AFBCF08, FLvibed.dll at 0x0BAD0000',
        'code 0xC0000005 (access violation) at FLvibed.dll+0x00001104, read of FLvibed.dll+0x00619CC0'
    ) | Set-Content $log
    $o = (& (Join-Path $PSScriptRoot 'crashsym.ps1') $log -Symbols (Join-Path $tmp 'symbols')) -join "`n"
    $blocks = $o -split '(?m)^(?=\(crashsym: )' | Where-Object { $_ }
    Check ($blocks.Count -eq 5) 'five blocks out (a header after an unfinished line starts its own block)'
    Check ($blocks[4] -match '= \?Second@@YAXXZ\+0x4 \(b\.obj\); \(outside the code section') 'a data address: outside the code, no function'
    Check ($blocks[0] -match 'symbols of 9\.9\.9' -and $blocks[0] -match '(?m)= \?Second@@YAXXZ\+0x4 \(b\.obj\)$' -and $blocks[0] -notmatch 'unsure') 'by image stamp: Second+0x4'
    Check ($blocks[1] -match 'symbols of 9\.9\.9' -and $blocks[1] -match '= \?Third@@YAXXZ\+0x10 \(c\.obj\) \[unsure') 'by build string: Third+0x10, unsure'
    Check ($blocks[2] -match 'no filed symbols for image stamp 12345678' -and $blocks[2] -notmatch '= \?') 'unknown stamp: unchanged'
    Check ($blocks[3] -match 'a dev build' -and $blocks[3] -notmatch '= \?') 'dev build: unchanged'
} finally {
    Remove-Item -LiteralPath $tmp -Recurse -Force -ErrorAction SilentlyContinue
}
if ($fail) { "crashsym_selftest: $fail FAILED"; exit 1 }
'crashsym_selftest: all passed'
exit 0
