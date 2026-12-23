# The bench's frames on disk and the store's upkeep (tools\bench\classic\framestore.cpp). No game, nothing outside ..\.flvibed\work\.
# In a made-up store under ..\.flvibed\work\ (the local state; FLBENCH_STORE), with frames as the game's capture writes them (32-bit BMP, alpha 0) and
# with a varied alpha:
#   roundtrip  every frame written as PNG reads back to the very same pixels (flbench store roundtrip), and PIL reads the same
#   pack       `flbench store pack` replaces each BMP by its PNG, the pixels the same, the text beside it untouched
#   earlier    a proof's earlier runs (runs_x, trial1_runs, a walk's _beside attempt) lose their frames, keep their text; the
#              current runs\ and a _sync set keep theirs
#   expiry     proof frames older than FLBENCH_PROOF_DAYS go; younger ones stay
#   cap        over FLBENCH_STORE_CAP_GB the oldest disposable folder's frames go first; an engine capture (a reference) never,
#              nor the newest proof
#   records    over the cap a level 1 run's lists and space tables go before any picture, the oldest run first; its reports
#              and a run in use stay
#   slim       `flbench store slim` (the earlier runs' migration): an equal record's list and a passing check's tables go, the
#              rest and every report stay; without --apply nothing goes
#   in use     an earlier run written in the last hour keeps its frames; a folder written in the last ten minutes is not packed
#   part       a crash's .part older than an hour goes; a fresh one stays
#   long       a pack and an upkeep in a 200-character folder end 0 and say what they packed
#   twin      a frame asked for by its .bmp name is read from the .png (classic_compare.py's frame_path)
#   tests\game\bench_store.ps1
# Exit 0 pass; 4 a check failed (named); 5 the run could not run.
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$exe = Join-Path $root 'build\bench\flbench.exe'
$py = Join-Path $root 'research\tools\ocr\.venv\Scripts\python.exe'
if (-not (Test-Path -LiteralPath $exe) -or -not (Test-Path -LiteralPath $py)) { 'bench_store: no bench build or no Python venv'; exit 5 }
$work = Join-Path $(if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path (Split-Path $root -Parent) '.flvibed' }) "work\bench_store_$PID"   # (the local state)
$fail = [Collections.Generic.List[string]]::new()
function Check([string]$name, [bool]$ok) { if ($ok) { "PASS $name" } else { "FAIL $name"; $fail.Add($name) } }
# a 32-bit top-down BMP of w x h: a gradient, alpha `a` (-1: varied)
function New-Bmp([string]$path, [int]$w, [int]$h, [int]$a, [datetime]$time) {
    New-Item -ItemType Directory -Force (Split-Path $path) | Out-Null
    $px = [byte[]]::new($w * $h * 4)
    for ($i = 0; $i -lt $w * $h; $i++) {
        $px[4 * $i] = [byte]($i % 251); $px[4 * $i + 1] = [byte](($i / $w) % 256); $px[4 * $i + 2] = [byte](($i * 7) % 256)
        $px[4 * $i + 3] = if ($a -ge 0) { [byte]$a } else { [byte](($i * 13) % 256) }
    }
    $ms = [IO.MemoryStream]::new(); $bw = [IO.BinaryWriter]::new($ms)
    $bw.Write([uint16]0x4D42); $bw.Write([uint32](54 + $px.Length)); $bw.Write([uint32]0); $bw.Write([uint32]54)
    $bw.Write([uint32]40); $bw.Write([int32]$w); $bw.Write([int32](-$h)); $bw.Write([uint16]1); $bw.Write([uint16]32)
    $bw.Write([uint32]0); $bw.Write([uint32]$px.Length); $bw.Write([int32]0); $bw.Write([int32]0); $bw.Write([uint32]0); $bw.Write([uint32]0)
    $bw.Write($px); $bw.Flush()
    [IO.File]::WriteAllBytes($path, $ms.ToArray())
    (Get-Item -LiteralPath $path).LastWriteTime = $time
}
function New-Text([string]$path, [datetime]$time) {
    New-Item -ItemType Directory -Force (Split-Path $path) | Out-Null
    Set-Content -LiteralPath $path 'PROVEN' -Encoding ascii
    (Get-Item -LiteralPath $path).LastWriteTime = $time
}
$saved = @{}; foreach ($n in 'FLBENCH_STORE', 'FLBENCH_STORE_CAP_GB', 'FLBENCH_PROOF_DAYS', 'FLBENCH_PACK_SECONDS') { $saved[$n] = [Environment]::GetEnvironmentVariable($n) }
try {
    $store = Join-Path $work 'store'
    $now = Get-Date
    # ---- roundtrip and PIL
    $rt = Join-Path $work 'rt'
    New-Bmp (Join-Path $rt 'black.bmp') 64 40 0 $now
    New-Bmp (Join-Path $rt 'opaque.bmp') 64 40 255 $now
    New-Bmp (Join-Path $rt 'varied.bmp') 64 40 -1 $now
    foreach ($n in 'black', 'opaque', 'varied') {
        $o = & $exe store roundtrip (Join-Path $rt "$n.bmp") 2>&1
        Check "roundtrip $n ($o)" ($LASTEXITCODE -eq 0 -and "$o" -match '^SAME')
    }
    $pil = & $py -I -c @"
import sys, numpy as np
from PIL import Image
for n in ('black', 'opaque', 'varied'):
    a = np.array(Image.open(sys.argv[1] + '/' + n + '.bmp').convert('RGB')); b = np.array(Image.open(sys.argv[1] + '/' + n + '.bmp.roundtrip.png').convert('RGB'))
    print(n, bool((a == b).all()))
"@ $rt 2>&1
    Check "PIL reads the PNG's colours as the BMP's ($($pil -join '; '))" (@($pil | Where-Object { $_ -match ' True$' }).Count -eq 3)

    # ---- the store
    $old = $now.AddDays(-20); $young = $now.AddDays(-2)
    $key = Join-Path $store 'proof\0123456789abcdef'
    New-Bmp (Join-Path $key 'runs\1280x800_flight\capture\frame_0.bmp') 64 40 0 $young
    New-Bmp (Join-Path $key 'runs\1280x800_flight_beside\capture\frame_0.bmp') 64 40 0 $young
    New-Bmp (Join-Path $key 'runs\1280x800_flight_sync\capture\frame_0.bmp') 64 40 0 $young
    New-Bmp (Join-Path $key 'runs_menus2\1280x800_flight\capture\frame_0.bmp') 64 40 0 $young
    New-Bmp (Join-Path $key 'trial1_runs\1280x800_flight\capture\frame_0.bmp') 64 40 0 $young
    New-Text (Join-Path $key 'trial1_runs\1280x800_flight\check\check.txt') $young
    New-Text (Join-Path $key 'trial1_verdict.txt') $young
    $key2 = Join-Path $store 'proof\fedcba9876543210'
    New-Bmp (Join-Path $key2 'runs\1024x768_fight\capture\frame_0.bmp') 64 40 0 $old
    New-Text (Join-Path $key2 'verdict.txt') $old
    New-Bmp (Join-Path $store 'engine\e2_x\proof2_1280x800\capture\frame_0.bmp') 64 40 0 $old
    New-Bmp (Join-Path $store 'engine\e2_x\proof2_1280x800\check\f0.bmp') 64 40 0 $old.AddDays(1)
    New-Bmp (Join-Path $store 'engine\e2_y\walk\check\f0.bmp') 64 40 0 $young
    # in use: a rejudge folder written a moment ago (its judge still runs); a walk's capture whose last frame is new
    New-Bmp (Join-Path $key 'rejudge2\1280x800_flight\capture\frame_0.bmp') 64 40 0 $now
    New-Bmp (Join-Path $store 'engine\e2_z\walk\capture\frame_0.bmp') 64 40 0 $now.AddMinutes(-15)
    New-Bmp (Join-Path $store 'engine\e2_z\walk\capture\frame_1.bmp') 64 40 0 $now
    # a crash's half-written frame (two hours old) and one being written now
    New-Text (Join-Path $store 'watch\grab\frame_9.png.part') $now.AddHours(-2)
    New-Text (Join-Path $store 'engine\e2_z\walk\capture\frame_2.png.part') $now
    $env:FLBENCH_STORE = $store; $env:FLBENCH_PROOF_DAYS = '14'; $env:FLBENCH_STORE_CAP_GB = '100'; $env:FLBENCH_PACK_SECONDS = '0'
    $up = @(& $exe store upkeep 2>&1 | ForEach-Object { "$_" })
    $up | ForEach-Object { "  $_" }
    function Has([string]$rel) { Test-Path -LiteralPath (Join-Path $store $rel) }
    function Frame([string]$rel) { (Has $rel) -or (Has ([IO.Path]::ChangeExtension($rel, '.png'))) }
    $k = 'proof\0123456789abcdef'
    Check 'earlier: runs_menus2 lost its frames' (-not (Frame "$k\runs_menus2\1280x800_flight\capture\frame_0.bmp"))
    Check 'earlier: trial1_runs lost its frames' (-not (Frame "$k\trial1_runs\1280x800_flight\capture\frame_0.bmp"))
    Check 'earlier: a walk''s _beside attempt lost its frames' (-not (Frame "$k\runs\1280x800_flight_beside\capture\frame_0.bmp"))
    Check 'earlier: the text stays' ((Has "$k\trial1_runs\1280x800_flight\check\check.txt") -and (Has "$k\trial1_verdict.txt"))
    Check 'earlier: the current runs\ and the _sync set keep their frames' ((Frame "$k\runs\1280x800_flight\capture\frame_0.bmp") -and (Frame "$k\runs\1280x800_flight_sync\capture\frame_0.bmp"))
    Check 'expiry: a proof older than 14 days lost its frames, kept its verdict' (-not (Frame 'proof\fedcba9876543210\runs\1024x768_fight\capture\frame_0.bmp') -and (Has 'proof\fedcba9876543210\verdict.txt'))
    Check 'upkeep says what it removed' (@($up | Where-Object { $_ -match 'removed proof\\' }).Count -ge 4)
    # (the upkeep packed every BMP older than ten minutes: FLBENCH_PACK_SECONDS=0 is no time limit)
    $cap = Join-Path $store 'engine\e2_x\proof2_1280x800\capture'
    Check 'pack: the upkeep packed the engine capture' ((Test-Path -LiteralPath (Join-Path $cap 'frame_0.png')) -and -not (Test-Path -LiteralPath (Join-Path $cap 'frame_0.bmp')))
    Check 'in use: a rejudge folder written a moment ago keeps its frames' (Frame "$k\rejudge2\1280x800_flight\capture\frame_0.bmp")
    Check 'in use: a capture still being written is not packed (its 15-minute-old BMP stays a BMP)' (Has 'engine\e2_z\walk\capture\frame_0.bmp')
    Check 'part: a stale .part went, a fresh one stays' (-not (Has 'watch\grab\frame_9.png.part') -and (Has 'engine\e2_z\walk\capture\frame_2.png.part'))
    # ---- the cap, in a store of its own (each BMP 10,294 bytes; the cap runs before the packing): 5 frames, a cap of 30 KB:
    # the oldest disposable folder (an engine walk's check) goes first, then the next oldest (a proof's runs); the newest check
    # and the engine capture (a reference, the oldest of all) stay
    $s2 = Join-Path $work 'store2'
    New-Bmp (Join-Path $s2 'engine\e2_x\walk\capture\frame_0.bmp') 64 40 0 $now.AddDays(-30)
    New-Bmp (Join-Path $s2 'engine\e2_x\walk\check\f0.bmp') 64 40 0 $now.AddDays(-9)
    New-Bmp (Join-Path $s2 'proof\0123456789abcdef\runs\1280x800_flight\capture\frame_0.bmp') 64 40 0 $now.AddDays(-5)
    New-Bmp (Join-Path $s2 'proof\0123456789abcdef\runs\1280x800_flight\capture\frame_1.bmp') 64 40 0 $now.AddDays(-5)
    New-Bmp (Join-Path $s2 'engine\e2_y\walk\check\f0.bmp') 64 40 0 $now.AddDays(-1)
    New-Bmp (Join-Path $s2 'proof\2222222222222222\runs\1280x800_flight\capture\frame_0.bmp') 8 8 0 $now.AddHours(-12)   # (the newest proof: 310 bytes)
    $env:FLBENCH_STORE = $s2; $env:FLBENCH_STORE_CAP_GB = '0.00003'
    $up2 = @(& $exe store upkeep 2>&1 | ForEach-Object { "$_" })
    $up2 | ForEach-Object { "  $_" }
    function Has2([string]$rel) { (Test-Path -LiteralPath (Join-Path $s2 $rel)) -or (Test-Path -LiteralPath (Join-Path $s2 ([IO.Path]::ChangeExtension($rel, '.png')))) }
    Check 'cap: the oldest disposable folder went first' (-not (Has2 'engine\e2_x\walk\check\f0.bmp'))
    Check 'cap: then the proof run, oldest frame first, until under the cap' (-not (Has2 'proof\0123456789abcdef\runs\1280x800_flight\capture\frame_0.bmp'))
    Check 'cap: the newest check and the reference capture stay' ((Has2 'engine\e2_y\walk\check\f0.bmp') -and (Has2 'engine\e2_x\walk\capture\frame_0.bmp'))
    Check 'cap: said so' (@($up2 | Where-Object { $_ -match 'over the cap' }).Count -ge 2)
    # ---- the cap never takes the newest proof: over the cap with only a reference and that proof left, both stay
    $s3 = Join-Path $work 'store3'
    New-Bmp (Join-Path $s3 'engine\e2_x\walk\capture\frame_0.bmp') 64 40 0 $now.AddDays(-30)
    New-Bmp (Join-Path $s3 'proof\1111111111111111\runs\1280x800_flight\capture\frame_0.bmp') 64 40 0 $now.AddDays(-2)
    $env:FLBENCH_STORE = $s3; $env:FLBENCH_STORE_CAP_GB = '0.00001'
    $up3 = @(& $exe store upkeep 2>&1 | ForEach-Object { "$_" })
    $up3 | ForEach-Object { "  $_" }
    $p3 = Join-Path $s3 'proof\1111111111111111\runs\1280x800_flight\capture'
    Check 'cap: the newest proof keeps its frames, STILL OVER said' (((Test-Path -LiteralPath (Join-Path $p3 'frame_0.bmp')) -or (Test-Path -LiteralPath (Join-Path $p3 'frame_0.png'))) -and @($up3 | Where-Object { $_ -match 'STILL OVER' }).Count -ge 1)
    # ---- records before pictures (STORESLIM, 3 Dec 2026): over the cap a level 1 run's records (its lists, its space tables) go
    # before any picture, the oldest run first; its reports and a run in use stay; a picture older than the records stays
    $s4 = Join-Path $work 'store4'
    New-Bmp (Join-Path $s4 'proof\3333333333333333\runs\1280x800_flight\capture\frame_0.bmp') 64 40 0 $now.AddDays(-9)
    New-Bmp (Join-Path $s4 'proof\4444444444444444\runs\1280x800_flight\capture\frame_0.bmp') 8 8 0 $now.AddDays(-8)   # (the newest proof)
    New-Bmp (Join-Path $s4 'level1\20261101_000000\ud_run1\pad_x_f0.bench.fldl.json') 64 40 0 $now.AddDays(-7)   # (10,294 bytes each)
    New-Bmp (Join-Path $s4 'level1\20261101_000000\space_1280x800.tsv') 64 40 0 $now.AddDays(-7)
    New-Text (Join-Path $s4 'level1\20261101_000000\ud_run1\level1.txt') $now.AddDays(-7)
    New-Text (Join-Path $s4 'level1\20261101_000000\space.txt') $now.AddDays(-7)
    New-Bmp (Join-Path $s4 'level1\20261102_000000\ud_run1\pad_x_f0.bench.fldl.json') 64 40 0 $now.AddDays(-6)
    New-Bmp (Join-Path $s4 'level1\20261102_000000\space_1280x800.tsv') 64 40 0 $now.AddDays(-6)
    New-Bmp (Join-Path $s4 'level1\20261203_000000\space_1280x800.tsv') 64 40 0 $now   # (a run in use)
    # 6 x 10,294 bytes + 310 + 2 x 8: a cap of 40 KB is met by the oldest run's records and the next run's table (its folder
    # before its fixture's)
    $env:FLBENCH_STORE = $s4; $env:FLBENCH_STORE_CAP_GB = '0.00004'
    $up4 = @(& $exe store upkeep 2>&1 | ForEach-Object { "$_" })
    $up4 | ForEach-Object { "  $_" }
    function Has4([string]$rel) { (Test-Path -LiteralPath (Join-Path $s4 $rel)) -or (Test-Path -LiteralPath (Join-Path $s4 ([IO.Path]::ChangeExtension($rel, '.png')))) }
    Check 'records first: the oldest run''s list and table went, then the next run''s table, until under the cap' (-not (Has4 'level1\20261101_000000\ud_run1\pad_x_f0.bench.fldl.json') -and
        -not (Has4 'level1\20261101_000000\space_1280x800.tsv') -and -not (Has4 'level1\20261102_000000\space_1280x800.tsv') -and
        (Has4 'level1\20261102_000000\ud_run1\pad_x_f0.bench.fldl.json'))
    Check 'records first: the pictures stay, older than the records though they are' (Has4 'proof\3333333333333333\runs\1280x800_flight\capture\frame_0.bmp')
    Check 'records first: the runs'' reports and a run in use stay' ((Has4 'level1\20261101_000000\ud_run1\level1.txt') -and (Has4 'level1\20261101_000000\space.txt') -and
        (Has4 'level1\20261203_000000\space_1280x800.tsv'))
    Check 'records first: said so' (@($up4 | Where-Object { $_ -match 'records go before pictures' }).Count -ge 2)
    # ---- store slim (the migration of the runs written before): an equal-bit-for-bit record's list and a passing check's tables
    # go; a differing record's list, a failing check's tables, a report too new to judge, and every report stay; without --apply nothing goes
    $s5 = Join-Path $work 'store5'
    $r1 = Join-Path $s5 'level1\20261101_000000'; $r2 = Join-Path $s5 'level1\20261102_000000'; $r3 = Join-Path $s5 'level1\20261103_000000'
    foreach ($r in $r1, $r2, $r3) {
        foreach ($n in 'ud_run1\pad_a_f0.bench.fldl.json', 'ud_run1\pad_b_f0.bench.fldl.json', 'space_1280x800.tsv') { New-Text (Join-Path $r $n) $old }
        New-Item -ItemType Directory -Force (Join-Path $r 'ud_run1') | Out-Null
        Set-Content -LiteralPath (Join-Path $r 'ud_run1\level1.txt') "# private`r`nEQUAL pad_a_f0.flstate.json (bit for bit)`r`nDIFFERS pad_b_f0.flstate.json`r`nflbench replay: 2 records" -Encoding ascii
    }
    Set-Content -LiteralPath (Join-Path $r1 'space.txt') "KNOWN`tx`r`nspace_check: 2736 states, 0 findings, 40 known crossings owed (KNOWN: each a failure to fix, not a pass), 8 designed, 0 records failed" -Encoding ascii
    Set-Content -LiteralPath (Join-Path $r2 'space.txt') "GREW`tx`r`nspace_check: 2736 states, 1 findings, 40 known crossings owed (KNOWN: each a failure to fix, not a pass), 8 designed, 0 records failed" -Encoding ascii
    Set-Content -LiteralPath (Join-Path $r3 'space.txt') "space_check: 2736 states, 0 findings, 40 known crossings owed (KNOWN: each a failure to fix, not a pass), 8 designed, 0 records failed" -Encoding ascii
    foreach ($r in $r1, $r2) { foreach ($n in 'space.txt', 'ud_run1\level1.txt') { (Get-Item -LiteralPath (Join-Path $r $n)).LastWriteTime = $old } }
    $dry = @(& $exe store slim (Join-Path $s5 'level1') 2>&1 | ForEach-Object { "$_" })
    Check "slim without --apply removes nothing ($dry)" ((Test-Path -LiteralPath (Join-Path $r1 'ud_run1\pad_a_f0.bench.fldl.json')) -and (Test-Path -LiteralPath (Join-Path $r1 'space_1280x800.tsv')) -and
        "$dry" -match '2 lists to remove')
    $sl = @(& $exe store slim (Join-Path $s5 'level1') --apply 2>&1 | ForEach-Object { "$_" }); $slx = $LASTEXITCODE
    $sl | ForEach-Object { "  $_" }
    Check "slim: the equal lists went, the differing ones stay (exit $slx)" ($slx -eq 0 -and -not (Test-Path -LiteralPath (Join-Path $r1 'ud_run1\pad_a_f0.bench.fldl.json')) -and
        -not (Test-Path -LiteralPath (Join-Path $r2 'ud_run1\pad_a_f0.bench.fldl.json')) -and (Test-Path -LiteralPath (Join-Path $r1 'ud_run1\pad_b_f0.bench.fldl.json')) -and
        (Test-Path -LiteralPath (Join-Path $r2 'ud_run1\pad_b_f0.bench.fldl.json')))
    Check 'slim: a passing check''s tables went, a failing one''s stay' (-not (Test-Path -LiteralPath (Join-Path $r1 'space_1280x800.tsv')) -and (Test-Path -LiteralPath (Join-Path $r2 'space_1280x800.tsv')))
    Check 'slim: a run whose reports are new is left whole; every report stays' ((Test-Path -LiteralPath (Join-Path $r3 'space_1280x800.tsv')) -and
        (Test-Path -LiteralPath (Join-Path $r3 'ud_run1\pad_a_f0.bench.fldl.json')) -and (Test-Path -LiteralPath (Join-Path $r1 'space.txt')) -and (Test-Path -LiteralPath (Join-Path $r1 'ud_run1\level1.txt')))
    $env:FLBENCH_STORE = $store
    $fresh = Join-Path $work 'fresh'
    New-Bmp (Join-Path $fresh 'frame_0.bmp') 64 40 0 $now
    New-Bmp (Join-Path $fresh 'frame_1.bmp') 64 40 -1 $now
    New-Text (Join-Path $fresh 'frame_0.draws.txt') $now
    Copy-Item -LiteralPath (Join-Path $fresh 'frame_1.bmp') (Join-Path $work 'frame_1_copy.bmp')
    $p = & $exe store pack $fresh 2>&1
    $same = & $exe store roundtrip (Join-Path $fresh 'frame_1.png') (Join-Path $work 'again.png') 2>&1
    $cmp = & $py -I -c @"
import sys, numpy as np
from PIL import Image
raw = open(sys.argv[1], 'rb').read()  # (PIL reads a 32-bit BMP as RGB: its bytes, BGRA top-down, read here)
a = np.frombuffer(raw[54:], np.uint8).reshape(40, 64, 4)[..., [2, 1, 0, 3]]
b = np.array(Image.open(sys.argv[2]).convert('RGBA'))
print(bool((a == b).all()))
"@ (Join-Path $work 'frame_1_copy.bmp') (Join-Path $fresh 'frame_1.png') 2>&1
    Check "pack: a whole folder, BMPs gone, text kept ($p)" ((Test-Path -LiteralPath (Join-Path $fresh 'frame_0.png')) -and (Test-Path -LiteralPath (Join-Path $fresh 'frame_1.png')) -and
        -not (Test-Path -LiteralPath (Join-Path $fresh 'frame_0.bmp')) -and (Test-Path -LiteralPath (Join-Path $fresh 'frame_0.draws.txt')))
    Check "pack: the varied alpha kept, PIL agrees on all four channels ($cmp)" ("$cmp" -eq 'True' -and "$same" -match '^SAME')
    # ---- a long folder: the pack's message once ended the process (a 200-byte buffer: 0xC0000409, 27 Nov 2026); a folder
    # of 200 characters packed, and a store of 200 characters kept (the message's length, not the time budget, decides)
    $long = Join-Path $work 'long'
    while ($long.Length -lt 200) { $long = Join-Path $long 'a_folder_name_as_deep_as_a_proof_run' }
    $long = $long.Substring(0, 200).TrimEnd('\')
    New-Bmp (Join-Path $long 'pack\frame_0.bmp') 64 40 0 $now
    $pl = @(& $exe store pack (Join-Path $long 'pack') 2>&1 | ForEach-Object { "$_" }); $plx = $LASTEXITCODE
    Check "long folder: store pack ends 0 and says so (exit $plx)" ($plx -eq 0 -and @($pl | Where-Object { $_ -match '^flbench store: packed 1 BMP' }).Count -eq 1)
    New-Bmp (Join-Path $long 'watch\grab\frame_0.bmp') 64 40 0 $now.AddHours(-2)
    $env:FLBENCH_STORE = $long; $env:FLBENCH_PACK_SECONDS = '0'; $env:FLBENCH_STORE_CAP_GB = '100'
    $ul = @(& $exe store upkeep 2>&1 | ForEach-Object { "$_" }); $ulx = $LASTEXITCODE
    Check "long folder: the store's upkeep ends 0 and says what it packed (exit $ulx)" ($ulx -eq 0 -and @($ul | Where-Object { $_ -match 'packed 1 BMP' }).Count -eq 1)
    $env:FLBENCH_STORE = $store; $env:FLBENCH_PACK_SECONDS = '0'
    # ---- the twin rule in the Python judges
    $tw = & $py -I -c @"
import sys
sys.path.insert(0, sys.argv[1])
from classic_compare import frame_path, rgb
print(frame_path(sys.argv[2]).endswith('.png'), rgb(sys.argv[2]).shape)
"@ (Join-Path $root 'tools\bench\classic') (Join-Path $fresh 'frame_0.bmp') 2>&1
    Check "twin: frame_0.bmp read from frame_0.png ($tw)" ("$tw" -match '^True \(40, 64, 3\)')
} catch { "bench_store: $($_.Exception.Message)"; $fail.Add('the run') }
finally {
    foreach ($n in $saved.Keys) { [Environment]::SetEnvironmentVariable($n, $saved[$n]) }
    if (Test-Path -LiteralPath $work) { [IO.Directory]::Delete($work, $true) }
}
if ($fail.Count) { "bench_store: $($fail.Count) failed"; exit 4 }
'bench_store: pass'
exit 0
