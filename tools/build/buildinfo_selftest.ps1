# buildinfo_selftest.ps1 - self-test of buildinfo.ps1 (the build stamp and its freshness check; flbench prove refuses a capture
# DLL that is not current by it) on a made-up checkout in a temp git repository. Builds nothing, starts no game.
#   1. a current mptest build passes; a stale one is refused: a source edited (uncommitted, committed, a new untracked header), the
#      DLL's bytes not the stamped ones, no stamp, a stamp of another target, a stamp naming no commit; a change outside the inputs
#      (mptest.ps1) leaves it current; a +dirty build stays current while its tree stands
#   2. this checkout: every file flmptest.cpp / flmplaunch.cpp reach by a quoted #include is one of mptest's inputs
#   3. tools\bench\classic\prove_game.ps1 runs the check before its copies and refuses on its answer
#   tools\build\buildinfo_selftest.ps1          exit 0 = PASS, 1 = FAIL
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'buildinfo.ps1')
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$script:bad = 0; $script:n = 0
function Check([bool]$ok, [string]$what, [string]$detail = '') {
    $script:n++
    if ($ok) { "ok   $what" } else { $script:bad++; "FAIL $what$(if ($detail) { "`n       $detail" })" }
}
$root = Join-Path ([IO.Path]::GetTempPath()) ('buildinfo_selftest_' + [Guid]::NewGuid().ToString('N').Substring(0, 8))
function G { $null = & git -C $root -c user.name=selftest -c user.email=selftest@invalid @args 2>&1; if ($LASTEXITCODE) { throw "git $args failed" } }
function Put([string]$rel, [string]$text) { $p = Join-Path $root $rel; New-Item -ItemType Directory -Force (Split-Path $p) | Out-Null; [IO.File]::WriteAllText($p, $text) }
$dll = Join-Path $root 'build\mptest\flmptest.dll'
function Build([string]$bytes = 'dll v1') { Put 'build\mptest\flmptest.dll' $bytes; Write-FLBuildInfo $root 'mptest' }
try {
    New-Item -ItemType Directory -Force $root | Out-Null
    G init -q
    Put 'build.cmd' "rem build`r`n"; Put 'tools\test\mptest\flmptest.cpp' "#include `"flmptest_wire.h`"`r`n"; Put 'tools\test\mptest\flmptest_wire.h' "// wire`r`n"
    Put 'tools\test\mptest\mptest.ps1' "# driver`r`n"; Put 'tools\bench\classic\d9probe.h' "// probe`r`n"; Put 'core\x.h' "// core`r`n"
    Put '.gitignore' "build/`r`n"
    G add -A; G commit -q -m one

    # ---- current
    Build
    $w = Test-FLBuildCurrent $root 'mptest'
    Check ($w -eq '') 'built through the stamp at HEAD: current' $w
    $l = @(Get-Content -LiteralPath (Join-Path $root 'build\mptest\build_info.txt'))
    Check ($l[0] -match '^[0-9a-f]+ src:clean mptest \d{4}-' -and $l[1] -match '^output flmptest\.dll sha256:[0-9a-f]{64}$') 'the stamp: line 1 in the old form, line 2 the output''s hash' ($l -join ' | ')
    Put 'tools\test\mptest\mptest.ps1' "# driver changed`r`n"; Put 'core\x.h' "// core changed`r`n"
    $w = Test-FLBuildCurrent $root 'mptest'
    Check ($w -eq '') 'a change outside its inputs (mptest.ps1, core): still current' $w
    G checkout -q -- .

    # ---- stale
    Put 'tools\bench\classic\d9probe.h' "// probe v2`r`n"
    $w = Test-FLBuildCurrent $root 'mptest'
    Check ($w -match 'stale.*uncommitted' -and $w -match 'buildlock\.ps1 mptest') 'an input edited, not committed: refused, naming the build to run' $w
    G commit -q -am two
    $w = Test-FLBuildCurrent $root 'mptest'
    Check ($w -match 'stale: built from [0-9a-f]+, and its inputs' -and $w -match 'buildlock\.ps1 mptest') 'an input changed by a commit after the build: refused' $w
    Build
    $w = Test-FLBuildCurrent $root 'mptest'
    Check ($w -eq '') 'built again: current' $w
    Put 'tools\test\mptest\flmptest_new.h' "// new`r`n"
    $w = Test-FLBuildCurrent $root 'mptest'
    Check ($w -match 'stale') 'a new untracked header among the inputs: refused' $w
    [IO.File]::Delete((Join-Path $root 'tools\test\mptest\flmptest_new.h'))
    [IO.File]::WriteAllText($dll, 'dll v0 (an older build copied in)')
    $w = Test-FLBuildCurrent $root 'mptest'
    Check ($w -match 'not the file its stamp records') 'the DLL''s bytes are not the stamped ones: refused' $w

    # ---- a +dirty build stays current while its tree stands, and not after
    Put 'tools\test\mptest\flmptest.cpp' "#include `"flmptest_wire.h`"`r`n// work`r`n"
    Build 'dll dirty'
    $w = Test-FLBuildCurrent $root 'mptest'
    Check ($w -eq '' -and (Get-Content -LiteralPath (Join-Path $root 'build\mptest\build_info.txt') -TotalCount 1) -match '\+dirty src:[0-9a-f]{8} ') 'a +dirty build of the tree as it stands: current' $w
    Put 'tools\test\mptest\flmptest.cpp' "#include `"flmptest_wire.h`"`r`n// more work`r`n"
    $w = Test-FLBuildCurrent $root 'mptest'
    Check ($w -match 'stale.*src:') 'the same file edited again after the +dirty build: refused' $w
    G checkout -q -- .
    Build

    # ---- no stamp, the wrong stamp, a stamp of no commit
    $info = Join-Path $root 'build\mptest\build_info.txt'
    [IO.File]::Delete($info)
    $w = Test-FLBuildCurrent $root 'mptest'
    Check ($w -match 'has no build_info\.txt' -and $w -match 'buildlock\.ps1 mptest') 'no stamp (a DLL built before stamps): refused' $w
    Build
    $h = [IO.File]::ReadAllText($info)
    [IO.File]::WriteAllText($info, ($h -replace ' mptest ', ' release '))
    $w = Test-FLBuildCurrent $root 'mptest'
    Check ($w -match 'stamped by a release build') 'a stamp of another target: refused' $w
    [IO.File]::WriteAllText($info, ($h -replace '^[0-9a-f]+', 'deadbeef'))
    $w = Test-FLBuildCurrent $root 'mptest'
    Check ($w -match 'cannot be compared') 'a stamp naming no commit of the checkout: refused' $w
    [IO.File]::WriteAllText($info, "garbage`r`n")
    $w = Test-FLBuildCurrent $root 'mptest'
    Check ($w -match 'does not read') 'a stamp that does not read: refused' $w
    [IO.File]::Delete($dll)
    $w = Test-FLBuildCurrent $root 'mptest'
    Check ($w -match 'no build\\mptest\\flmptest\.dll') 'no DLL: refused' $w
} finally {
    if (Test-Path -LiteralPath $root) { Get-ChildItem -LiteralPath $root -Recurse -Force | ForEach-Object { $_.Attributes = 'Normal' }; [IO.Directory]::Delete($root, $true) }
}

# ---- 2. this checkout: mptest's inputs hold every file its sources include
$inputs = @(git -C $repo ls-files -- @(Get-FLBuildInputs 'mptest') | ForEach-Object { $_.ToLowerInvariant() })
$seen = @{}; $todo = [Collections.Generic.Queue[string]]::new()
foreach ($s in 'tools/test/mptest/flmptest.cpp', 'tools/test/mptest/flmplaunch.cpp') { $todo.Enqueue($s) }
$outside = @()
while ($todo.Count) {
    $f = $todo.Dequeue(); if ($seen[$f]) { continue }; $seen[$f] = $true
    if ($inputs -notcontains $f.ToLowerInvariant()) { $outside += $f }
    $p = Join-Path $repo $f
    if (-not (Test-Path -LiteralPath $p)) { $outside += "$f (missing)"; continue }
    foreach ($m in Select-String -LiteralPath $p -Pattern '^\s*#\s*include\s+"([^"]+)"') {
        $full = [IO.Path]::GetFullPath((Join-Path (Split-Path $p) $m.Matches[0].Groups[1].Value))
        $todo.Enqueue([IO.Path]::GetRelativePath($repo, $full).Replace('\', '/'))
    }
}
Check ($outside.Count -eq 0 -and $seen.Count -ge 5) "mptest's inputs hold all $($seen.Count) files its sources reach by quoted #include" ($outside -join ', ')

# ---- 3. prove_game.ps1 refuses on the check, before its copies
$pg = Get-Content -Raw -LiteralPath (Join-Path $repo 'tools\bench\classic\prove_game.ps1')
$at = $pg.IndexOf("Test-FLBuildCurrent `$repo 'mptest'"); $copies = $pg.IndexOf('# ---- the source')
Check ($at -gt 0 -and $at -lt $copies -and $pg -match "(?m)^if \(\`$why\) \{ L `"FAILED: the capture DLL is not current: \`$why`"; exit 1 \}") 'prove_game.ps1 checks the capture DLL before the copies and exits 1 on a refusal'

"buildinfo selftest: $($script:n - $script:bad) of $($script:n) passed"
if ($script:bad) { exit 1 } else { exit 0 }
