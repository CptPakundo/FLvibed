# The map's SDK source (README "The map"): the class layouts, virtual tables and method prototypes the modding SDKs'
# headers declare, read by the compilers themselves rather than a parser of ours:
#   cl /d1reportAllClassLayout (MSVC 14.44, x86: the ABI the game was built for: offsets, sizes, vftable slots) and
#   clang (--target=i686-pc-windows-msvc: the same MS layout, with each member's type; its JSON AST gives every method's
#   MSVC-decorated name, so the demangler can type a function from it).
# One translation unit per SDK includes all its game headers; a header whose include chain is missing (boost, ImGui, ...)
# is left out by name; the SDKs' own errors (two definitions of one struct, a type used before its header) taint only the
# records whose lines hold an error (map_sdk.js drops them and what embeds them). The compiles run inside the checkout's
# build lock (tools\build\buildlock.ps1's mutex for the `dev` target: this script runs no build of FLvibed, but the
# compiler is the same toolchain and machine the lock serialises).
# Output (never committed: the SDKs carry no licence or the AGPL): <out>\<sdk>\{all.cpp, cl_layout.txt, clang_layout.txt,
# clang.err, methods.tsv, records.tsv} and, from map_sdk.js, <out>\..\sdk_layouts.tsv, sdk_vtables.tsv, sdk_methods.tsv,
# sdk_vs_decomp.tsv.
# Usage (PowerShell): tools\research\ghidra\map_sdk.ps1 [-Repos <research\repos>] [-Out <research\ghidra\map\sdk>]
param([string]$Repos = '', [string]$Out = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent (Split-Path $PSScriptRoot -Parent))
$main = $root
if (-not (Test-Path (Join-Path $root 'research\ghidra'))) { # a lane: the main checkout's research folders
    $common = "$(git -C $root rev-parse --path-format=absolute --git-common-dir 2>$null)"
    if ($common) { $main = Split-Path $common -Parent }
}
if (-not $Repos) { $Repos = Join-Path $main 'research\repos' }
if (-not $Out) { $Out = Join-Path $main 'research\ghidra\map\sdk' }
$vs = 'C:\Program Files\Microsoft Visual Studio\18\Community'
$clang = "$vs\VC\Tools\Llvm\x64\bin\clang.exe"
foreach ($p in "$vs\VC\Auxiliary\Build\vcvarsall.bat", $clang) { if (-not (Test-Path $p)) { throw "map_sdk: missing $p" } }
$stub = Join-Path $Out 'stub'
$null = New-Item -ItemType Directory -Force (Join-Path $stub 'Utils')
# FLSDK's CliGun.hpp includes FLUF's HelperMacros.hpp (boost): only its cast macros are needed for the layouts
Set-Content -Encoding utf8 (Join-Path $stub 'Utils\HelperMacros.hpp') @('#pragma once', '#include <format>', '#include <tuple>',
    '#define RC(type, cast) reinterpret_cast<type>(cast)', '#define SC(type, cast) static_cast<type>(cast)', '#define F(...) std::format(__VA_ARGS__)')
# FLUF's vanilla interface controls include <Fluf.hpp>, whose chain needs reflect-cpp and boost (not cloned): a stand-in with
# the FLCore part only, searched first (FLUF's own quoted includes still find the real one)
$null = New-Item -ItemType Directory -Force (Join-Path $stub 'fluf')
Set-Content -Encoding utf8 (Join-Path $stub 'fluf\Fluf.hpp') @('#pragma once', '#include "ImportFluf.hpp"', '#include <FLCore/FLCoreDefs.hpp>',
    '#include <FLCore/FLCoreServer.h>', '#include <Utils/TemplateHelpers.hpp>', '#include <functional>', '#include <string>')

# each SDK: its include folders, the headers (relative to the first folder), the ones that go first (definitions others use)
$sdks = [ordered]@{
    FLSDK     = @{ inc = @("$Repos\FLSDK\include"); glob = 'FLCore'; first = @('FLCore/FLCoreDefs.hpp', 'FLCore/FLCoreServer.h', 'FLCore/Common/Universe/Exclusion.hpp') }
    FLHookSDK = @{ inc = @("$Repos\FLHookSDK\include"); glob = 'FLCore'; first = @('FLCore/FLCoreDefs.hpp', 'FLCore/FLCoreServer.h', 'FLCore/Common/Universe/Exclusion.hpp') }
    # FLUF's own game structures (the vanilla interface controls, the CObject / CliEquip vtables) over FLSDK's FLCore
    FLUF      = @{ inc = @("$Repos\FLUF\FLUF\Include", "$Repos\FLSDK\include"); pre = @("$stub\fluf"); glob = 'Client\UI\Vanilla', 'Common\Internal'; first = @() }
}
$lockName = & (Join-Path $root 'tools\build\buildlock.ps1') dev -MutexName
# the compilers' environment is this process's only while the compiles run (ghidra.ps1 -Map calls this script inside its
# own process, and the headless run after it needs no vcvars PATH)
$envSaved = @{}; foreach ($v in 'PATH', 'INCLUDE', 'LIB', 'LIBPATH') { $envSaved[$v] = [Environment]::GetEnvironmentVariable($v) }
$envText = cmd /c "`"$vs\VC\Auxiliary\Build\vcvarsall.bat`" x86 -vcvars_ver=14.44 >nul 2>nul && set"
foreach ($l in $envText) { if ($l -match '^(PATH|INCLUDE|LIB|LIBPATH)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2]) } }
$defs = @('-DWIN32', '-D_WINDOWS', '-DNOMINMAX', '-D_USE_MATH_DEFINES')
$mutex = New-Object System.Threading.Mutex($false, $lockName)
try { $null = $mutex.WaitOne() } catch [System.Threading.AbandonedMutexException] { }
$sw = [Diagnostics.Stopwatch]::StartNew()
try {
    foreach ($name in $sdks.Keys) {
        $s = $sdks[$name]
        $inc0 = $s.inc[0]
        if (-not (Test-Path $inc0)) { "map_sdk: $name not cloned ($inc0): skipped"; continue }
        $dir = Join-Path $Out $name
        $null = New-Item -ItemType Directory -Force $dir
        # the SDKs' relative includes that are off by a folder (LootCrate.hpp's '../../FLCoreDefs.hpp') resolve from these
        $incs = @($s.pre | Where-Object { $_ }) + @($s.inc) + @("$inc0\FLCore\Common\Archetype", "$inc0\FLCore\Common", $stub)
        $hs = @(foreach ($gl in $s.glob) {
                Get-ChildItem -Recurse -File (Join-Path $inc0 $gl) -Include *.h, *.hpp | ForEach-Object { $_.FullName.Substring($inc0.Length + 1) -replace '\\', '/' } }) | Sort-Object
        $hs = @($s.first | Where-Object { Test-Path (Join-Path $inc0 $_) }) + @($hs | Where-Object { $s.first -notcontains $_ })
        $tu = Join-Path $dir 'all.cpp'
        $dropped = @()
        $cflags = @('--target=i686-pc-windows-msvc', '-fms-compatibility', '-fms-extensions', '-fms-compatibility-version=19.44', '-std=c++23',
            '-fsyntax-only', '-ferror-limit=0', '-Wno-everything') + $defs + ($incs | ForEach-Object { "-I$_" })
        # a header whose include chain cannot be found stops a compiler: leave it out, by the line all.cpp includes it on
        for ($round = 0; $round -lt 200; $round++) {
            Set-Content -Encoding utf8 $tu ($hs | ForEach-Object { "#include `"$_`"" })
            $err = & $clang @cflags $tu 2>&1 | Out-String
            $m = [regex]::Match($err, "(?:In file included from [^\r\n]*all\.cpp:(\d+):[^\r\n]*[\r\n]+(?:In file included from [^\r\n]*[\r\n]+)*[^\r\n]*|[^\r\n]*all\.cpp:(\d+):\d+:) fatal error: ([^\r\n]*)")
            if (-not $m.Success) { break }
            $ln = [int]$(if ($m.Groups[1].Success) { $m.Groups[1].Value } else { $m.Groups[2].Value })
            $dropped += "$($hs[$ln - 1]) ($($m.Groups[3].Value))"
            $hs = @($hs | Select-Object -Index (@(0..($hs.Count - 1)) | Where-Object { $_ -ne $ln - 1 }))
        }
        Set-Content -Encoding utf8 (Join-Path $dir 'dropped.txt') $dropped
        $err | Set-Content -Encoding utf8 (Join-Path $dir 'clang.err')
        & $clang @cflags -Xclang -fdump-record-layouts-complete $tu 2>$null | Set-Content -Encoding utf8 (Join-Path $dir 'clang_layout.txt')
        # the JSON AST (1-2 GB) streams through map_sdk_ast.js: methods with their decorated names, records with their lines
        & $clang @cflags -Xclang -ast-dump=json $tu 2>$null | node (Join-Path $PSScriptRoot 'map_sdk_ast.js') $dir
        if ($LASTEXITCODE -ne 0) { throw "map_sdk_ast.js failed for $name" }
        $clIncs = $incs | ForEach-Object { "/I$_" }
        Push-Location $dir
        try { & cl.exe /nologo /c /std:c++latest /EHsc @($defs -replace '^-', '/') @clIncs /d1reportAllClassLayout /Foall.obj all.cpp *> cl_layout.txt } finally { Pop-Location }
        "map_sdk: $name $($hs.Count) headers ($($dropped.Count) left out), cl exit $LASTEXITCODE"
    }
} finally {
    $mutex.ReleaseMutex(); $mutex.Dispose()
    foreach ($v in $envSaved.Keys) { [Environment]::SetEnvironmentVariable($v, $envSaved[$v]) }
}
"map_sdk: compiles done in $([int]$sw.Elapsed.TotalSeconds) s (lock $lockName)"
