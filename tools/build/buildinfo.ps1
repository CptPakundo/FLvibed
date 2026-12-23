# buildinfo.ps1 - what a build was built from: the stamp tools\build\buildlock.ps1 writes after a build, and the check that a
# build is the one the tree describes now (27 Nov 2026: a capture DLL built before main's c50b215e, which logs render state 181,
# turned a whole HD Edition prove walk into level-2 failures, "rs181=0/game dead"; flbench prove checked only that it existed).
# Dot-sourced (it runs nothing at load): tools\build\buildlock.ps1 (the writer), tools\bench\classic\prove_game.ps1 (the check
# of the capture DLL); self-test tools\build\buildinfo_selftest.ps1.
#
# build\<config>\build_info.txt, line 1 = "<HEAD>[+dirty] src:<hash8|clean> <target> <time>" (29 Oct 2026; read as it is by
# nets.ps1's preflight, deploy.ps1, flleg.ps1, the engine walks): dirty / the hash cover only the build's inputs (their uncommitted
# changes and new files). The targets with an output named below add line 2, "output <file> sha256:<hex>": the built file's bytes,
# so a file built outside buildlock.ps1, or a half-failed build, does not pass for the stamped one (by content, not by time).
#
# The inputs of each stamped target. mptest: the sources build.cmd :mptest compiles and every file they include by a quoted
# #include (flmptest.cpp -> flmptest_wire.h, flmptest_classicref.h -> ..\..\bench\classic\d9probe.h, flmptest_richref.h;
# flmplaunch.cpp none); the self-test fails when a quoted include falls outside this list.
function Get-FLBuildInputs([string]$Target) {
    switch ($Target.ToLowerInvariant()) {
        'mptest' { return @('tools/test/mptest/*.cpp', 'tools/test/mptest/*.h', 'tools/bench/classic/d9probe.h', 'build.cmd') }
        'bench' { return @('core', 'modules/*/src/*', 'build.cmd', 'tools/bench') }   # (the design bench: its own sources too)
        default { return @('core', 'modules/*/src/*', 'build.cmd') }
    }
}
function Get-FLBuildConfig([string]$Target) {
    switch ($Target.ToLowerInvariant()) { 'release' { 'release' } 'bench' { 'bench' } 'mptest' { 'mptest' } default { 'dev' } }
}
function Get-FLBuildOutput([string]$Target) {
    switch ($Target.ToLowerInvariant()) { 'mptest' { 'flmptest.dll' } default { '' } }
}
# HEAD and the inputs' uncommitted state: @{ Sha = <short HEAD>; Src = 'clean' | <hash8> } (Sha '' when git cannot read the checkout)
function Get-FLBuildSource([string]$Root, [string[]]$Paths) {
    $sha = "$(git -C $Root rev-parse --short HEAD 2>$null)".Trim()
    $untracked = @(git -C $Root ls-files -o --exclude-standard -- @Paths 2>$null)
    # (a new file by its name and its bytes: an edit of an untracked source after the build changes the hash too)
    $new = foreach ($u in $untracked) {
        $p = Join-Path $Root $u
        $h = if (Test-Path -LiteralPath $p -PathType Leaf) { (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash } else { '-' }
        "$u $h"
    }
    $changes = "$(git -C $Root diff HEAD -- @Paths 2>$null | Out-String)$($new -join "`n")"
    $src = 'clean'
    if ($changes.Trim()) {
        $hash = [Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes($changes))
        $src = ([BitConverter]::ToString($hash) -replace '-', '').Substring(0, 8).ToLower()
    }
    @{ Sha = $sha; Src = $src }
}
function Write-FLBuildInfo([string]$Root, [string]$Target) {
    $s = Get-FLBuildSource $Root (Get-FLBuildInputs $Target)
    $sha = $s.Sha + $(if ($s.Src -ne 'clean') { '+dirty' } else { '' })
    $dir = Join-Path $Root "build\$(Get-FLBuildConfig $Target)"
    $lines = @("$sha src:$($s.Src) $Target $(Get-Date -Format s)")
    $out = Get-FLBuildOutput $Target
    if ($out) {
        $f = Join-Path $dir $out
        $lines += if (Test-Path -LiteralPath $f -PathType Leaf) { "output $out sha256:$((Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash.ToLower())" } else { "output $out missing" }
    }
    Set-Content (Join-Path $dir 'build_info.txt') $lines
}
# '' when build\<config>\ holds what the tree describes now; else why not (each reason ends with the build to run). Current means:
# the stamp is there and reads, names this target, its output's bytes are the stamped ones (targets with an output), the inputs did
# not change between the stamped commit and HEAD, and their uncommitted state is the stamped one. Anything git cannot answer fails.
function Test-FLBuildCurrent([string]$Root, [string]$Target) {
    $cfg = Get-FLBuildConfig $Target
    $dir = Join-Path $Root "build\$cfg"
    $fix = "run tools\build\buildlock.ps1 $Target in $Root"
    $info = Join-Path $dir 'build_info.txt'
    $out = Get-FLBuildOutput $Target
    if ($out -and -not (Test-Path -LiteralPath (Join-Path $dir $out) -PathType Leaf)) { return "no build\$cfg\${out}: $fix" }
    if (-not (Test-Path -LiteralPath $info)) { return "build\$cfg has no build_info.txt (built before its stamp existed, or not through buildlock.ps1): $fix" }
    $lines = @(Get-Content -LiteralPath $info)
    $m = [regex]::Match("$($lines[0])".Trim(), '^([0-9a-f]{4,40})(\+dirty)? src:(clean|[0-9a-f]{8}) (\S+) ')
    if (-not $m.Success) { return "build\$cfg\build_info.txt does not read ('$($lines[0])'): $fix" }
    if ($m.Groups[4].Value -ine $Target) { return "build\$cfg was stamped by a $($m.Groups[4].Value) build, not $Target`: $fix" }
    $bsha = $m.Groups[1].Value; $bsrc = $m.Groups[3].Value
    if ($out) {
        $want = @($lines | Where-Object { $_ -match "^output $([regex]::Escape($out)) sha256:([0-9a-f]{64})$" } | ForEach-Object { $Matches[1] })
        if ($want.Count -ne 1) { return "build\$cfg\build_info.txt records no hash of $out`: $fix" }
        $have = (Get-FileHash -LiteralPath (Join-Path $dir $out) -Algorithm SHA256).Hash.ToLower()
        if ($have -ne $want[0]) { return "build\$cfg\$out is not the file its stamp records (built or copied outside buildlock.ps1): $fix" }
    }
    $paths = Get-FLBuildInputs $Target
    & git -C $Root diff --quiet $bsha HEAD -- @paths 2>$null; $dc = $LASTEXITCODE
    if ($dc -eq 1) { return "build\$cfg is stale: built from $bsha, and its inputs ($($paths -join ', ')) changed between it and HEAD: $fix" }
    if ($dc -ne 0) { return "build\$cfg's commit $bsha cannot be compared with HEAD (git diff exit $dc): $fix" }
    $now = Get-FLBuildSource $Root $paths
    if (-not $now.Sha) { return "git cannot read $Root`: $fix" }
    if ($now.Src -ne $bsrc) { return "build\$cfg is stale: built with the inputs' uncommitted state src:$bsrc, they are src:$($now.Src) now: $fix" }
    ''
}
