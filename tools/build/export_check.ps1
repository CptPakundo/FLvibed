# The published set builds and passes on its own (bundle 8 idea 2; GitHub checks, decided 25 Nov 2026 "Both"): what a stranger
# clones is `git archive` of the exported commit (.gitattributes export-ignore applied), so a test or build input that lives only
# in an export-ignored or git-ignored file fails out there and nowhere here. This extracts that archive into a throw-away folder
# under the system temp folder (flvibed_export_<stamp>), makes it a one-commit git repository (as a clone of the public repository
# is: the doc tools read `git ls-files`), then in the copy:
#   1. SDL3: this checkout's built cache (build\sdl3\<version>) when there is one; else, or with -FetchSdl3, the copy's own
#      tools\build\sdl3\fetch_sdl3.ps1 (the pinned zip, SHA-256 checked; this checkout's zip is lent when present) and build.cmd
#      builds it, as on a fresh clone (CONTRIBUTING.md section 2);
#   2. `build.cmd test` (with no test install: the data tests skip, as for a contributor) and `build.cmd release`, each through
#      the copy's own tools\build\buildlock.ps1; fltest's summary must say 0 failures;
#   3. the doc checks that hold on the published set: tools\build\private_check.py --head-only, tools\lean.ps1 (report),
#      tools\build\docrefs.py (a count only, see below; unless -NoCompare, docrefs.py --export in this checkout judges);
#   4. unless -NoCompare: the copy's release against this checkout's build\release: the same program - every object, library member and
#      the linker's work, the code's size within what a folder's name does to the folding (tools\build\same_code.py) -, and the size
#      of every other PE section of the two DLLs (the bytes differ by the compile time stamp and __DATE__ / __TIME__, so not by hash).
# Exit 0 = every check passed; 1 otherwise. The same script runs on GitHub (.github/workflows/check.yml, with -NoCompare on the
# public checkout) and here as a release step (CONTRIBUTING.md section 8, after tools\build\package.ps1).
# Usage (PowerShell 7): tools\build\export_check.ps1 [-Ref HEAD] [-Keep] [-NoCompare] [-FetchSdl3] [-Python <python.exe>]
#   -Keep leaves the copy for a look; -Python: default the project's research\tools\ocr\.venv, else `python` on PATH
param([string]$Ref = 'HEAD', [switch]$Keep, [switch]$NoCompare, [switch]$FetchSdl3, [string]$Python = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$commit = "$(git -C $root rev-parse --short $Ref)"
if (-not $commit) { throw "no commit $Ref" }
$dest = Join-Path ([IO.Path]::GetTempPath()) ("flvibed_export_{0:yyyyMMdd_HHmmss}" -f (Get-Date))
New-Item -ItemType Directory -Force -Path $dest | Out-Null
$bad = [Collections.Generic.List[string]]::new()
function Check([bool]$ok, [string]$what) { "{0,-4} {1}" -f $(if ($ok) { 'ok' } else { 'FAIL' }), $what; if (-not $ok) { $bad.Add($what) } }

if (-not $Python) {
    $venv = Join-Path $root 'research\tools\ocr\.venv\Scripts\python.exe'
    $Python = if (Test-Path -LiteralPath $venv) { $venv } else { "$((Get-Command python -ErrorAction SilentlyContinue).Source)" }
}

function Get-Sections([string]$dll) {
    $b = [IO.File]::ReadAllBytes($dll)
    $pe = [BitConverter]::ToInt32($b, 0x3C)
    $n = [BitConverter]::ToUInt16($b, $pe + 6)
    $opt = [BitConverter]::ToUInt16($b, $pe + 20)
    $s = $pe + 24 + $opt
    (0..($n - 1) | ForEach-Object {
        $o = $s + 40 * $_
        '{0}={1}' -f [Text.Encoding]::ASCII.GetString($b, $o, 8).TrimEnd([char]0), [BitConverter]::ToUInt32($b, $o + 8)
    }) -join ' '
}
# docrefs.py's broken references (file:line token lines) and its count line, from one tree
function Get-DocRefs([string]$tree) {
    $o = & $Python -I (Join-Path $tree 'tools\build\docrefs.py') 2>&1 | Out-String -Stream
    $n = [regex]::Match(($o -join "`n"), 'doc references: (\d+) broken').Groups[1].Value
    [pscustomobject]@{ Count = $(if ($n) { [int]$n } else { -1 }); Lines = @($o | Where-Object { $_ -match '^\S+:\d+\s' }) }
}

try {
    # the archive, as GitHub's would be (tar is in Windows 10 and later)
    $tar = Join-Path $dest 'export.tar'
    git -C $root archive --format=tar -o $tar $commit
    if ($LASTEXITCODE) { throw 'git archive failed' }
    tar -xf $tar -C $dest
    if ($LASTEXITCODE) { throw 'tar could not extract the archive' }
    Remove-Item -LiteralPath $tar
    $files = @(Get-ChildItem -LiteralPath $dest -Recurse -File).Count
    "archive of $commit : $files files in $dest"
    Check (-not (Test-Path -LiteralPath (Join-Path $dest 'CLAUDE.md'))) 'export-ignore applied (no CLAUDE.md in the copy)'
    # a one-commit repository, as a clone of the public repository is (no hooks, its own identity, nothing pushed anywhere)
    $g = @('-C', $dest, '-c', 'user.name=export_check', '-c', 'user.email=dev@flvibed.invalid', '-c', 'core.autocrlf=false')
    git @g init -q -b main; git @g add -A -f; git @g commit -q --no-verify -m "export of $commit"
    Check ($LASTEXITCODE -eq 0) 'the copy committed as a one-commit repository'

    # SDL3: the version build.cmd names
    $ver = [regex]::Match((Get-Content -LiteralPath (Join-Path $dest 'build.cmd') -Raw), '(?m)^set SDL3_VER=(\S+)').Groups[1].Value
    $cache = Join-Path $root "build\sdl3\$ver"
    if (-not $FetchSdl3 -and (Test-Path -LiteralPath $cache)) {
        New-Item -ItemType Directory -Force -Path (Join-Path $dest 'build\sdl3') | Out-Null
        Copy-Item -LiteralPath $cache -Destination (Join-Path $dest "build\sdl3\$ver") -Recurse
        "     SDL3 $ver : this checkout's built cache"
    } else {
        $zip = Join-Path $root "research\repos\SDL3-$ver\SDL3-$ver.zip"
        if (Test-Path -LiteralPath $zip) {
            # lent, not trusted: the copy's fetch_sdl3.ps1 checks it against its pin like a download
            New-Item -ItemType Directory -Force -Path (Join-Path $dest "research\repos\SDL3-$ver") | Out-Null
            Copy-Item -LiteralPath $zip -Destination (Join-Path $dest "research\repos\SDL3-$ver\")
        }
        $o = & (Join-Path $dest 'tools\build\sdl3\fetch_sdl3.ps1') -Version $ver *>&1 | Out-String -Stream
        $code = $LASTEXITCODE
        $o | Select-Object -Last 3 | ForEach-Object { "     $_" }
        Check ($code -eq 0) "fetch_sdl3.ps1 $ver in the copy (exit $code; build.cmd builds it)"
    }

    $lock = Join-Path $dest 'tools\build\buildlock.ps1'
    foreach ($target in 'test', 'release') {
        # no test install for the copy: FLVIBED_INSTALL cleared, so the data tests skip as on a contributor's PC
        # (the tests run whatever the local state says: FLVIBED_RUN_UNIT, build.cmd :unitrun)
        $saved = $env:FLVIBED_INSTALL; $env:FLVIBED_INSTALL = ''; $savedRun = $env:FLVIBED_RUN_UNIT; $env:FLVIBED_RUN_UNIT = '1'
        try { $o = & $lock $target *>&1 | Out-String -Stream } finally { $env:FLVIBED_INSTALL = $saved; $env:FLVIBED_RUN_UNIT = $savedRun }
        $code = $LASTEXITCODE
        $o | Where-Object { $_ -match 'FAIL|NOT RUN|error|failures|build: exit|SKIP' } | Select-Object -Last 40 | ForEach-Object { "     $_" }
        Check ($code -eq 0) "build.cmd $target in the copy (exit $code)"
        if ($target -eq 'test' -and $code -eq 0) {
            # buildlock.ps1 shows a passing run's warnings only: the summary and the skips come from one more run (about 15 s)
            $saved = $env:FLVIBED_INSTALL; $env:FLVIBED_INSTALL = ''; $env:FLVIBED_SWEEP_BUILTIN = '1'
            try { $o = & (Join-Path $dest 'build\test\fltest.exe') 2>&1 | Out-String -Stream; $code = $LASTEXITCODE }
            finally { $env:FLVIBED_INSTALL = $saved; Remove-Item Env:FLVIBED_SWEEP_BUILTIN -ErrorAction SilentlyContinue }
            $priv = @($o | Where-Object { $_ -match 'not in the published set' })
            $priv | ForEach-Object { "     $($_.Trim() -replace [regex]::Escape($dest), '<copy>')" }
            $sum = @($o | Where-Object { $_ -match '\d+ tests, .*checks' }) | Select-Object -Last 1
            Check ($code -eq 0 -and [bool]$sum -and $sum -match '\b0 failures') "fltest in the copy: $(if ($sum) { $sum.Trim() } else { 'no summary line' }) ($($priv.Count) of the skips: a private fixture)"
        }
    }

    # the doc checks, on the published set
    if (-not $Python -or -not (Test-Path -LiteralPath $Python)) {
        Check $false 'a Python for the doc checks (-Python, the project''s venv or python on PATH)'
    } else {
        $o = & $Python -I (Join-Path $dest 'tools\build\private_check.py') --head-only 2>&1 | Out-String -Stream
        $code = $LASTEXITCODE
        $o | Select-Object -Last 5 | ForEach-Object { "     $_" }
        Check ($code -eq 0) "private_check.py --head-only in the copy (exit $code)"
        $o = & (Join-Path $dest 'tools\lean.ps1') *>&1 | Out-String -Stream
        $code = $LASTEXITCODE
        $o | Select-Object -Last 2 | ForEach-Object { "     $_" }
        Check ($code -eq 0) "lean.ps1 in the copy (exit $code)"
        # docrefs in the copy runs and counts, but does not judge: the docs name local-only material on purpose (research\,
        # build\, scratch\, ..\.flvibed\, ..\.claude\, the export-ignored files "not in the public copy"), which a clone does not have (25 Nov
        # 2026: 593 there against 50 here); the judging check is docrefs.py --export in the development checkout (below)
        $theirs = Get-DocRefs $dest
        Check ($theirs.Count -ge 0) "docrefs.py in the copy ran: $($theirs.Count) references to files the copy lacks (report only)"
        if (-not $NoCompare) {
            $o = & $Python -I (Join-Path $root 'tools\build\docrefs.py') --export 2>&1 | Out-String -Stream
            $code = $LASTEXITCODE
            $o | Select-Object -Last 5 | ForEach-Object { "     $_" }
            Check ($code -eq 0) "docrefs.py --export here (exit $code)"
        }
    }

    if (-not $NoCompare) {
        $mine = Join-Path $root 'build\release\FLvibed.dll'
        $theirs = Join-Path $dest 'build\release\FLvibed.dll'
        if ((Test-Path -LiteralPath $mine) -and (Test-Path -LiteralPath $theirs)) {
            # the program: every object, library member and the linker's own work (why not .text's size alone: same_code.py's head)
            foreach ($tree in $root, $dest) {
                $o = & (Join-Path $tree 'tools\build\buildlock.ps1') relink *>&1 | Out-String -Stream
                Check ($LASTEXITCODE -eq 0) "build.cmd relink in $(if ($tree -eq $root) { 'this checkout' } else { 'the copy' }) ($($o | Select-Object -Last 1))"
            }
            if ($Python -and (Test-Path -LiteralPath $Python)) {
                $o = & $Python -I (Join-Path $root 'tools\build\same_code.py') $root $dest 2>&1 | Out-String -Stream
                $code = $LASTEXITCODE
                $o | Select-Object -Last 21 | ForEach-Object { "     $_" }
                Check ($code -eq 0) "the same program in the copy's release (same_code.py, exit $code)"
            }
            # the other sections must match exactly; .rdata holds the PDB's full path (/DEBUG) and .reloc follows its
            # layout, so those two may differ by the length of the folder names (here vs the temp copy): at most 64 bytes
            $a = Get-Sections $mine; $b = Get-Sections $theirs
            "     sections here   $a"
            "     sections export $b"
            $ha = @{}; foreach ($kv in $a -split ' ') { $k, $v = $kv -split '='; $ha[$k] = [long]$v }
            $hb = @{}; foreach ($kv in $b -split ' ') { $k, $v = $kv -split '='; $hb[$k] = [long]$v }
            $names = @($ha.Keys + $hb.Keys | Sort-Object -Unique)
            $exact = @($names | Where-Object { $_ -notin '.text', '.rdata', '.reloc' -and $ha[$_] -ne $hb[$_] })
            $loose = @($names | Where-Object { $_ -in '.rdata', '.reloc' -and [math]::Abs($ha[$_] - $hb[$_]) -gt 64 })
            Check ($exact.Count -eq 0) "data and resource sections equal$(if ($exact) { ': differ ' + ($exact -join ', ') })"
            Check ($loose.Count -eq 0) ".rdata / .reloc within the PDB path's length$(if ($loose) { ': differ ' + ($loose -join ', ') })"
            $info = Join-Path $root 'build\release\build_info.txt'
            if (Test-Path -LiteralPath $info) { "     this checkout's release: $((Get-Content -LiteralPath $info -TotalCount 1))" }
        } else {
            Check $false "both release DLLs present (here: $(Test-Path -LiteralPath $mine), export: $(Test-Path -LiteralPath $theirs))"
        }
    }
} finally {
    if (-not $Keep) { Remove-Item -LiteralPath $dest -Recurse -Force -ErrorAction SilentlyContinue }
}
if ($bad.Count) { "export check $commit FAILED: $($bad -join '; ')"; exit 1 }
"export check $commit passed"
exit 0   # said, not left to the last tool's code (docrefs.py in the copy ends 1 on its report: the GitHub job read that)
