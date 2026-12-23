# The window and the command line give the same result (audit 321_ section 6, unit B6: "agent parity"). No game.
#  1. The description: every request the window's scripts make (tools\bench\web\*.js) and every one the server answers
#     (serve.cpp Handle) has its row in tools\bench\actions.tsv, and every row a command (`flbench do <action>`, or for
#     the window's own views the command its row names).
#  2. The answers: `flbench serve` is started and each sample request below is made to it as the window makes it (HTTP),
#     then the same by `flbench do`; the two answers must be equal byte for byte but for the times and the server's own
#     counters ("ms", "pid", "atlas", the reload times).
#  3. -Window: the window itself in a hidden browser (headless Chrome or Edge, a profile of its own, deleted after;
#     tools\bench\web\drive_window.js over the browser's debugging port): the handles turned on, the loadout's top edge
#     dragged 24 px down with the pointer; the layout number the window then holds must be the one `flbench do drag` gives
#     for the same drag. Design (the arch, web\bench_design.js): the place's picture for a set of pickers and a knob must be
#     `flbench do arch`'s for the same lines, byte for byte, and a save of reticle_view.cpp must draw it again.
#   tests\game\bench_parity.ps1 [-Window] [-Json]
# Exit 0 all equal; 4 a difference or a missing row; 5 the run could not run.
param([switch]$Window, [switch]$Json, [string]$Rec = 'pad_combat_1280x800_f0')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$exe = Join-Path $root 'build\bench\flbench.exe'
if (-not (Test-Path $exe)) { Write-Output 'bench_parity: no bench build'; exit 5 }
$checks = [ordered]@{}
$code = 0

# ---- 1. the description
$rows = @(Get-Content (Join-Path $root 'tools\bench\actions.tsv') | Where-Object { $_ -and -not $_.StartsWith('#') } | ForEach-Object { , ($_ -split "`t") } | Where-Object { $_[0] -ne 'action' })
$paths = @{}; foreach ($r in $rows) { if ($r[2] -like '/api/*') { $paths[$r[2]] = $r[0] } }
$serve = [IO.File]::ReadAllText((Join-Path $root 'tools\bench\serve.cpp'))
$served = @([regex]::Matches($serve, 'path == "(/api/[a-z]+)"') | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique)
$asked = @(Get-ChildItem (Join-Path $root 'tools\bench\web') -Filter '*.js' | ForEach-Object { [regex]::Matches([IO.File]::ReadAllText($_.FullName), "['``](/api/[a-z]+)") } | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique)
$missing = @(($served + $asked) | Sort-Object -Unique | Where-Object { -not $paths.ContainsKey($_) })
$noCli = @($rows | Where-Object { $_.Count -lt 7 -or -not $_[2] })
$checks['description'] = if ($missing.Count -or $noCli.Count) { "FAIL: no row for $($missing -join ', ')$(if ($noCli.Count) { "; rows without a command: $($noCli | ForEach-Object { $_[0] })" })" }
                         else { "ok: $($rows.Count) actions; the server's $($served.Count) requests and the window's $($asked.Count) all described" }

# ---- 2. the answers
$dir = Join-Path $root 'build\bench\hot_test'
New-Item -ItemType Directory -Force $dir | Out-Null
$portfile = Join-Path $dir "parity_$PID.txt"
$server = Start-Process -FilePath $exe -ArgumentList "serve --parent $PID --portfile `"$portfile`"" -NoNewWindow -PassThru `
    -RedirectStandardOutput (Join-Path $dir "parity_$PID.log") -RedirectStandardError (Join-Path $dir "parity_$PID.err")
$deadline = (Get-Date).AddSeconds(30)
while (-not (Test-Path $portfile) -and -not $server.HasExited -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 50 }
if (-not (Test-Path $portfile)) { Write-Output 'bench_parity: the server did not start'; exit 5 }
$base = "http://127.0.0.1:$((Get-Content $portfile -Raw).Trim())"
# (a POST is taken from the server's own page alone: its key, serve.cpp Serve)
$own = @{ Origin = $base; 'X-Bench-Key' = [regex]::Match((Invoke-WebRequest -UseBasicParsing "$base/").Content, 'name="bench-key" content="(\w+)"').Groups[1].Value }
# (the server ends when no window has pinged it within three minutes of its start, or for 15 s after: this run stands in for
# the window until the hidden one opens - the samples, the planted look and the browser's start take minutes on a busy PC)
$pinger = Start-ThreadJob -ArgumentList "$base/api/ping" -ScriptBlock { param($u) while ($true) { try { Invoke-WebRequest -UseBasicParsing $u -TimeoutSec 5 | Out-Null } catch {}; Start-Sleep -Seconds 3 } }
function Norm([string]$s) { ($s -replace '"(ms|pid|atlas|build_ms|load_ms|save_to_ready_ms|save_to_picture_ms|time)": \d+', '"$1": 0').TrimEnd() }
$variantFile = Join-Path $root 'research\experience\bench\variants\parity_test.variant.txt'
try {
    $recs = (Invoke-WebRequest -UseBasicParsing "$base/api/records").Content | ConvertFrom-Json
    $rel = @($recs | Where-Object { $_.rel -like "*\$Rec.flstate.json" } | Sort-Object runTime -Descending | ForEach-Object rel)[0]
    if (-not $rel) { throw "no recorded state $Rec" }
    $tune = @(& $exe tune-names | Where-Object { $_ -like 'tune.kLoadPadX@*' } | ForEach-Object { ($_ -split ' = ')[0] })[0]
    $ask = "rec $rel`n"
    $askChanged = "rec $rel`nset hud_scale=130`nlayout standard.combat.loadout.h=0.12`n$(if ($tune) { "layout $tune=0.03`n" })"
    # a page scene (B5's Pages section): the inventory at 1280x800 when the library has it, else the first scene
    $scenes = @((Invoke-WebRequest -UseBasicParsing "$base/api/scenes").Content | ConvertFrom-Json | ForEach-Object { $_[0] })
    $scene = @($scenes | Where-Object { $_ -like '*1280x800*inventory*' }) + $scenes | Select-Object -First 1
    $samples = @(
        @{ a = 'about' }, @{ a = 'records' }, @{ a = 'layout' }, @{ a = 'settings'; q = @{ rec = $rel } }, @{ a = 'variants' }, @{ a = 'seqs' },
        @{ a = 'fields'; q = @{ rec = $rel } }, @{ a = 'gens' }, @{ a = 'scenes' },
        @{ a = 'draw'; b = $ask }, @{ a = 'draw'; b = $askChanged; n = 'draw (a setting, a layout number, a constant)' },
        @{ a = 'draw'; b = "rec $rel`nsize 1920x1080`n"; n = 'draw (another size)' },
        @{ a = 'reads'; b = $ask }, @{ a = 'drag'; q = [ordered]@{ panel = 'loadout'; edge = 'top'; dx = '0'; dy = '24' }; b = $ask },
        @{ a = 'drag'; q = [ordered]@{ panel = 'loadout'; edge = 'move'; dx = '-30'; dy = '0' }; b = $ask; n = 'drag (a way nothing moves it: refused)' },
        @{ a = 'keep'; b = $askChanged; n = 'keep (the diff only)' },
        @{ a = 'save'; q = @{ name = 'parity_test' }; b = $askChanged }, @{ a = 'variant'; q = @{ name = 'parity_test' } },
        @{ a = 'hot' }
    ) + @(if ($scene) { @{ a = 'page'; q = @{ scene = $scene } }, @{ a = 'press'; q = [ordered]@{ scene = $scene; keys = 'down down a' }; n = 'press (the scene pressed by its page''s own input)' },
                        @{ a = 'press'; q = [ordered]@{ scene = $scene; keys = 'down jump' }; n = 'press (not an input: refused)' },
                        @{ a = 'press'; q = [ordered]@{ scene = $scene; keys = 'click#0 hover:1:1' }; n = 'press (the mouse: a box clicked, a hover on none)' } })
    if (-not $scene) { $checks['page'] = 'not compared: the scene library is empty' }
    # a watcher's run as a sequence (audit 344_ unit 3, watch_view.h): its report and a frame's picture (bytes)
    $watch = @((Invoke-WebRequest -UseBasicParsing "$base/api/seqs").Content | ConvertFrom-Json | Where-Object { $_.kind -eq 'watch' -and $_.name -ne '*' -and $_.findings -gt 0 }) | Select-Object -First 1
    $watchK = -1
    if ($watch) {
        $samples += @{ a = 'seq'; b = $watch.rel; n = "seq (a watcher's transition)" }
        $wr = ((Invoke-WebRequest -UseBasicParsing "$base/api/seq" -Method Post -Headers $own -Body $watch.rel).Content | ConvertFrom-Json).report
        for ($i = 0; $i -lt $wr.per_frame.Count -and $watchK -lt 0; $i++) { if ($wr.per_frame[$i].pic) { $watchK = $i } }
    } else { $checks['watch'] = 'not compared: no watcher run with findings under research\experience\bench\watch' }
    # Review (audit 344_ unit 6): the list (flbench review --json is the same answer), one run's things, one kept look
    $samples += @{ a = 'review' }, @{ a = 'games' }, @{ a = 'gameadd'; q = @{ folder = (Join-Path $root 'tools') }; n = 'gameadd (not a game: refused, nothing written)' },
                @{ a = 'usegame'; q = @{ folder = (Join-Path $root 'tools') }; n = 'usegame (not a game: refused)' }
    # the game's own HUD (346_ "FINISH"): the captures, one frame drawn by the classic drawer (the server draws, the command finds
    # it kept: the same answer), a capture that is not there refused; the picture's PNG bytes below
    $classics = ((Invoke-WebRequest -UseBasicParsing "$base/api/classics").Content | ConvertFrom-Json).captures
    $classicCap = @($classics | Where-Object { $_.group -eq 'moment' -and -not $_.underHud2 -and $_.size -eq '1280x800' }) + @($classics) | Select-Object -First 1
    $samples += @{ a = 'classics' }, @{ a = 'classic'; q = [ordered]@{ cap = 'research\no\such\capture'; frame = '0' }; n = 'classic (no such capture: refused)' }
    if ($classicCap) { $samples += @{ a = 'classic'; q = [ordered]@{ cap = $classicCap.rel; frame = '0' }; n = "classic ($($classicCap.rel) frame 0)" } }
    else { $checks['classic'] = 'not compared: no capture of the game''s own HUD on this PC' }
    # `flbench installs` and the State tab for the game's own HUD (346_ "FINISH 2"): the games identified; one frame's state by
    # part; that frame drawn with a part hidden and a text changed (the server draws, the command finds it kept), a bad edit refused
    $samples += @{ a = 'installs' }, @{ a = 'archopts' }
    $editCap = $null; $editText = ''
    foreach ($c in @($classics | Where-Object { $_.group -eq 'moment' -and -not $_.underHud2 -and $_.size -eq '1280x800' })) {
        $st = (Invoke-WebRequest -UseBasicParsing "$base/api/classicstate?cap=$([uri]::EscapeDataString($c.rel))&frame=0").Content | ConvertFrom-Json
        $t = @($st.texts | Where-Object { $_.kind -eq 'text' -and $_.text }) | Select-Object -First 1
        $p = @($st.parts | Where-Object { $_.model -and $_.depth -eq 0 }) | Select-Object -First 1
        if ($t -and $p) { $editCap = $c; $editText = "hide $($p.i)`ntext $($t.i) $($t.text) and a longer name"; break }
    }
    if ($editCap) {
        $samples += @{ a = 'classicstate'; q = [ordered]@{ cap = $editCap.rel; frame = '0' }; n = "classicstate ($($editCap.rel) frame 0)" },
                    @{ a = 'classic'; q = [ordered]@{ cap = $editCap.rel; frame = '0'; edit = $editText }; n = 'classic (a part hidden, a text changed)' },
                    @{ a = 'classic'; q = [ordered]@{ cap = $editCap.rel; frame = '0'; edit = 'text 999 no such box' }; n = 'classic (an edit of no text box: refused)' }
    } else { $checks['classic state'] = 'not compared: no moment of the game''s own HUD at 1280x800 with a text it can change' }
    $reviewRuns = ((Invoke-WebRequest -UseBasicParsing "$base/api/review").Content | ConvertFrom-Json).runs
    $watchRun = @($reviewRuns | Where-Object { $_.kind -eq 'watch' -and $_.things -gt 0 }) | Select-Object -First 1
    if ($watchRun) { $samples += @{ a = 'reviewrun'; q = @{ id = $watchRun.id }; n = "reviewrun (a watcher's run)" } }
    # (a kept look: a moment of the recording the sweep's baseline names, flbench looks' set)
    $looksFolder = ([regex]::Match((Get-Content (Join-Path $root 'tools\bench\sweep_baseline.tsv') -Raw), '(?m)^# records: (.+?)\s*$')).Groups[1].Value
    $lookRec = if ($looksFolder) { "$looksFolder\$Rec.flstate.json" } else { $null }
    # (first of all: a list's font sets are named in the order the program met them, so a draw at another size before it renames
    # them in the server and not in the fresh command)
    if ($lookRec -and (Test-Path (Join-Path $root ('research\experience\bench\looks\' + ($lookRec -replace '[\\/:]', '~') + '.fldl.json')))) { $samples = @(@{ a = 'look'; q = @{ rec = $lookRec } }) + $samples }
    $bad = 0; $lines = @()
    foreach ($s in $samples) {
        $row = $rows | Where-Object { $_[0] -eq $s.a } | Select-Object -First 1
        $qs = if ($s.q) { '?' + (($s.q.GetEnumerator() | ForEach-Object { "$($_.Key)=$([uri]::EscapeDataString($_.Value))" }) -join '&') } else { '' }
        $http = if ($row[1] -eq 'POST') { (Invoke-WebRequest -UseBasicParsing "$base$($row[2])$qs" -Method Post -Headers $own -Body $s.b -TimeoutSec 120).Content }
                else { (Invoke-WebRequest -UseBasicParsing "$base$($row[2])$qs" -TimeoutSec 120).Content }
        if ($s.a -eq 'save') { Remove-Item $variantFile -ErrorAction SilentlyContinue }
        $args2 = @('do', $s.a) + @(if ($s.q) { $s.q.GetEnumerator() | ForEach-Object { "$($_.Key)=$($_.Value)" } })
        $bodyFile = Join-Path $dir "parity_body_$PID.txt"
        if ($null -ne $s.b) { [IO.File]::WriteAllText($bodyFile, $s.b); $args2 += @('--body', $bodyFile) }
        $outFile = Join-Path $dir "parity_out_$PID.txt"
        & $exe @args2 --out $outFile | Out-Null
        $cli = [IO.File]::ReadAllText($outFile)
        $same = (Norm $http) -eq (Norm $cli)
        $name = if ($s.n) { $s.n } else { $s.a }
        $lines += "$(if ($same) { 'same' } else { 'DIFFERS' }) $name ($($http.Length) bytes)"
        if (-not $same) {
            $bad++
            [IO.File]::WriteAllText((Join-Path $dir "parity_$($s.a)_http.txt"), (Norm $http)); [IO.File]::WriteAllText((Join-Path $dir "parity_$($s.a)_cli.txt"), (Norm $cli))
        }
    }
    # the picture of a watcher's frame: the same PNG bytes from the window's request and from the command
    if ($watchK -ge 0) {
        $tmpImg = Join-Path $dir "parity_img_$PID.png"
        Invoke-WebRequest -UseBasicParsing "$base/api/seqimg?seq=$([uri]::EscapeDataString($watch.rel))&k=$watchK" -OutFile $tmpImg
        $cliImg = Join-Path $dir "parity_imgcli_$PID.png"
        & $exe do seqimg "seq=$($watch.rel)" "k=$watchK" --out $cliImg | Out-Null
        $same = (Test-Path $cliImg) -and (Get-FileHash $tmpImg).Hash -eq (Get-FileHash $cliImg).Hash
        $lines += "$(if ($same) { 'same' } else { 'DIFFERS' }) seqimg (frame $watchK, $((Get-Item $tmpImg).Length) bytes)"
        if (-not $same) { $bad++ }
        Remove-Item $tmpImg, $cliImg -ErrorAction SilentlyContinue
    }
    if ($classicCap) {
        foreach ($which in 'native', 'game') {
            $tmpImg = Join-Path $dir "parity_cimg_$PID.png"; $cliImg = Join-Path $dir "parity_cimgcli_$PID.png"
            Invoke-WebRequest -UseBasicParsing "$base/api/classicimg?cap=$([uri]::EscapeDataString($classicCap.rel))&frame=0&which=$which" -OutFile $tmpImg
            & $exe do classicimg "cap=$($classicCap.rel)" frame=0 "which=$which" --out $cliImg | Out-Null
            $same = (Test-Path $cliImg) -and (Get-FileHash $tmpImg).Hash -eq (Get-FileHash $cliImg).Hash
            $lines += "$(if ($same) { 'same' } else { 'DIFFERS' }) classicimg $which ($((Get-Item $tmpImg).Length) bytes)"
            if (-not $same) { $bad++ }
            Remove-Item $tmpImg, $cliImg -ErrorAction SilentlyContinue
        }
    }
    if ($editCap) {
        # the edited picture's PNG bytes, the window's request and the command's; and the drawer's report says what the edit did
        $tmpImg = Join-Path $dir "parity_eimg_$PID.png"; $cliImg = Join-Path $dir "parity_eimgcli_$PID.png"
        Invoke-WebRequest -UseBasicParsing "$base/api/classicimg?cap=$([uri]::EscapeDataString($editCap.rel))&frame=0&which=native&edit=$([uri]::EscapeDataString($editText))" -OutFile $tmpImg
        & $exe do classicimg "cap=$($editCap.rel)" frame=0 which=native "edit=$editText" --out $cliImg | Out-Null
        $same = (Test-Path $cliImg) -and (Get-FileHash $tmpImg).Hash -eq (Get-FileHash $cliImg).Hash
        $plainImg = Join-Path $dir "parity_pimg_$PID.png"
        Invoke-WebRequest -UseBasicParsing "$base/api/classic?cap=$([uri]::EscapeDataString($editCap.rel))&frame=0" | Out-Null
        Invoke-WebRequest -UseBasicParsing "$base/api/classicimg?cap=$([uri]::EscapeDataString($editCap.rel))&frame=0&which=native" -OutFile $plainImg
        $differs = (Get-FileHash $tmpImg).Hash -ne (Get-FileHash $plainImg).Hash
        $lines += "$(if ($same) { 'same' } else { 'DIFFERS' }) classicimg edited ($((Get-Item $tmpImg).Length) bytes; $(if ($differs) { 'another picture than as recorded' } else { 'THE SAME PICTURE AS RECORDED' }))"
        if (-not $same -or -not $differs) { $bad++ }
        Remove-Item $tmpImg, $cliImg, $plainImg -ErrorAction SilentlyContinue
        $er = (& $exe do classic "cap=$($editCap.rel)" frame=0 "edit=$editText" | Out-String) | ConvertFrom-Json
        $checks['classic state'] = if (-not $er.ok -or -not $er.edited) { "FAIL: the edited frame: $($er.error)" }
            elseif (-not ($er.report -match 'hidden by the edit') -or -not ($er.report -match '^edited: 1 parts hidden, 1 texts changed')) { "FAIL: the drawer's report does not say the edit: $(@($er.report -match 'edited|hidden') -join '; ')" }
            else { "ok: $($editCap.rel) frame 0 with '$($editText -replace "`n", ' / ')': $(@($er.report -match '^edited:|left out with') -join '; ')" }
    }
    # the arch's picture (the Design place, the bench studio's U0): the window's request and the command's, the same PNG bytes and
    # the same report but for its times (last: a draw at another size renames the font sets of the draws after it)
    # (and the same in another situation, look and house)
    foreach ($archCase in @(@{ n = 'arch'; b = "situation fight`nsize 1280x800`nbattery 0.3`n" }, @{ n = 'arch with a look and a house'; b = "situation calm`nsize 1280x800`nbreak 0.3`nlook C`nhouse LI`n" })) {
    $archBody = $archCase.b
    $tmpImg = Join-Path $dir "parity_arch_$PID.png"; $cliImg = Join-Path $dir "parity_archcli_$PID.png"; $bodyFile = Join-Path $dir "parity_body_$PID.txt"
    $ar = Invoke-WebRequest -UseBasicParsing "$base/api/arch" -Method Post -Headers $own -Body $archBody -OutFile $tmpImg -PassThru -TimeoutSec 120
    [IO.File]::WriteAllText($bodyFile, $archBody)
    & $exe do arch --body $bodyFile --out $cliImg | Out-Null
    # (but for the times, the memo's "kept" words and the picture's own path)
    $repTimes = { param($t) ((($t -replace '\d+ ms', 'N ms') -replace ' \(kept: [^)]*\)', '') -replace ', \d kept: [^)]*', '' -replace '(?m)^-> .*$', '').TrimEnd() }
    $httpRep = [uri]::UnescapeDataString([string]$ar.Headers['X-Bench-Report'])
    $cliRep = if (Test-Path "$cliImg.report.txt") { [IO.File]::ReadAllText("$cliImg.report.txt") } else { '' }
    $same = (Test-Path $cliImg) -and (Get-FileHash $tmpImg).Hash -eq (Get-FileHash $cliImg).Hash
    $httpN = & $repTimes $httpRep; $cliN = & $repTimes $cliRep
    $repSame = $httpRep -and $httpN -eq $cliN
    $lines += "$(if ($same -and $repSame) { 'same' } else { 'DIFFERS' }) $($archCase.n) ($((Get-Item $tmpImg).Length) bytes; report $(if ($repSame) { 'the same' } else { 'DIFFERS' }))"
    if (-not $same -or -not $repSame) { $bad++; Copy-Item $tmpImg (Join-Path $dir 'parity_arch_http.png'); [IO.File]::WriteAllText((Join-Path $dir 'parity_arch_http.txt'), $httpRep); [IO.File]::WriteAllText((Join-Path $dir 'parity_arch_cli.txt'), $cliRep) }
    Remove-Item $tmpImg, $cliImg, "$cliImg.report.txt" -ErrorAction SilentlyContinue
    }
    # the command's own verb: `flbench installs` is `flbench do installs`, byte for byte
    $iv = Join-Path $dir "parity_iv_$PID.txt"; $id = Join-Path $dir "parity_id_$PID.txt"
    & $exe installs > $iv; & $exe do installs --out $id | Out-Null
    $ivSame = [IO.File]::ReadAllText($iv).TrimEnd() -eq [IO.File]::ReadAllText($id).TrimEnd()
    $lines += "$(if ($ivSame) { 'same' } else { 'DIFFERS' }) flbench installs = flbench do installs"
    if (-not $ivSame) { $bad++ }
    Remove-Item $iv, $id -ErrorAction SilentlyContinue
    $checks['answers'] = if ($bad) { "FAIL: $bad of $($samples.Count) differ ($($lines -match 'DIFFERS' -join '; ')); the pairs in $dir" } else { "ok: $($samples.Count) requests, the window's and the command's answers equal: $($lines -join '; ')" }
    $checks['not compared'] = 'ping, bye (the window being there), rebuild (starts a build), seq of a timeline or clip / seqframe (flbench seq --json --frames is its command and runs the same timeline.cpp), the VIEW rows (no request), looks / accept / lookdecide (each writes: the window does them below, against a planted look and a thing put back after)'

    # ---- 3. the window itself
    if ($Window) {
        $node = (Get-Command node -ErrorAction SilentlyContinue).Source
        $browser = @("$env:ProgramFiles\Google\Chrome\Application\chrome.exe", "${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
        if (-not $node -or -not $browser) { $checks['window'] = "FAIL: no node or no Chrome / Edge for the hidden window" }
        else {
            # units 6-8 (audit 344_): a look that changed unasked, planted: the kept look of $lookRec drawn with the loadout 0.03 lower
            # and kept with that number, then `flbench looks` names it; put back after (the kept files, the run's result files,
            # known.tsv byte for byte)
            $knownFile = Join-Path $root 'tools\bench\known.tsv'
            $knownWas = if (Test-Path $knownFile) { [IO.File]::ReadAllBytes($knownFile) } else { $null }
            $lookBase = Join-Path $root ('research\experience\bench\looks\' + ($lookRec -replace '[\\/:]', '~'))
            $lookWas = @{}; foreach ($x in '.fldl.json', '.layout.txt') { if (Test-Path "$lookBase$x") { $lookWas[$x] = [IO.File]::ReadAllBytes("$lookBase$x") } }
            # (every kept look, put back after whatever the window did: the planted one is the only look it may keep, but a run
            # with other looks changed unasked once kept the first of them - four of 22 Nov lost so, 30 Nov)
            $keptDir = Join-Path $root 'research\experience\bench\looks'
            $keptAll = @{}; if (Test-Path $keptDir) { Get-ChildItem $keptDir -File | ForEach-Object { $keptAll[$_.FullName] = [IO.File]::ReadAllBytes($_.FullName) } }
            $resultsDir = Join-Path $root 'research\experience\bench\results'
            $resultsBefore = @(if (Test-Path $resultsDir) { Get-ChildItem $resultsDir -File | ForEach-Object Name })
            $planted = $false
            if ($lookWas.Count -eq 2) {
                $layText = [Text.Encoding]::UTF8.GetString($lookWas['.layout.txt'])
                $m = [regex]::Match($layText, '(?m)^standard\.combat\.loadout\.h = ([0-9.]+)')
                if ($m.Success) {
                    $other = '{0:0.###}' -f ([double]$m.Groups[1].Value - 0.03) # (lower: a taller loadout is not read at this size)
                    $d = (& $exe do draw --body-text "rec $lookRec`nlayout standard.combat.loadout.h=$other`n" | Out-String)
                    $a = $d.IndexOf('"after": ');
                    if ($a -gt 0) {
                        [IO.File]::WriteAllText("$lookBase.fldl.json", $d.Substring($a + 9, $d.LastIndexOf('}') - $a - 9))
                        [IO.File]::WriteAllText("$lookBase.layout.txt", $layText.Replace($m.Value, "standard.combat.loadout.h = $other"))
                        & $exe looks | Out-Null
                        $planted = $true
                    }
                }
            }
            # (the first start's check chooses the game open now: research\experience\bench\game.txt is put back as it was after)
            $gameTxt = Join-Path $root 'research\experience\bench\game.txt'
            $gameTxtWas = if (Test-Path $gameTxt) { [IO.File]::ReadAllBytes($gameTxt) } else { $null }
            $env:BENCH_OLD_REC = @($recs | Where-Object { $_.rel -like 'research\experience\bench\record\rc047_run1\1280x800\kbm_alertlistpad_1280x800_f0.flstate.json' } | ForEach-Object rel)[0]
            $env:BENCH_PLANTED_REC = if ($planted) { $lookRec } else { '' }
            try { $out = & $node (Join-Path $root 'tools\bench\web\drive_window.js') $browser $base $rel (Join-Path $(if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path (Split-Path $root -Parent) '.flvibed' }) "work\window_$PID") $(if ($watch) { $watch.rel } else { '' }) 2>&1 | Out-String }
            finally {
                foreach ($x in $lookWas.Keys) { [IO.File]::WriteAllBytes("$lookBase$x", $lookWas[$x]) }
                $keptBack = @(foreach ($f in $keptAll.Keys) { if (-not (Test-Path $f) -or [Convert]::ToBase64String([IO.File]::ReadAllBytes($f)) -ne [Convert]::ToBase64String($keptAll[$f])) { [IO.File]::WriteAllBytes($f, $keptAll[$f]); Split-Path $f -Leaf } })
                $keptBack = @($keptBack | Where-Object { $_ -notlike "$(Split-Path $lookBase -Leaf).*" }) # (the planted one is put back by design)
                Remove-Item Env:\BENCH_PLANTED_REC -ErrorAction SilentlyContinue
                if (Test-Path $resultsDir) { Get-ChildItem $resultsDir -File | Where-Object { $resultsBefore -notcontains $_.Name -and $_.Name -like 'looks_*' } | Remove-Item }
                $knownNow = if (Test-Path $knownFile) { [IO.File]::ReadAllBytes($knownFile) } else { $null }
                $knownSame = ($null -eq $knownWas -and $null -eq $knownNow) -or ($knownWas -and $knownNow -and [Convert]::ToBase64String($knownWas) -eq [Convert]::ToBase64String($knownNow))
                if ($null -eq $knownWas) { Remove-Item $knownFile -ErrorAction SilentlyContinue } else { [IO.File]::WriteAllBytes($knownFile, $knownWas) }
                Remove-Item Env:\BENCH_OLD_REC -ErrorAction SilentlyContinue
                $gameTxtMade = Test-Path $gameTxt
                if ($null -eq $gameTxtWas) { Remove-Item $gameTxt -ErrorAction SilentlyContinue } else { [IO.File]::WriteAllBytes($gameTxt, $gameTxtWas) }
            }
            $w = $null; try { $w = ($out.Trim() -split "`n")[-1] | ConvertFrom-Json } catch {}
            # the command asked for the drag the window last sent (the pointer's own px: the browser rounds its positions)
            $s = if ($w -and $w.sent) { $w.sent } else { [pscustomobject]@{ panel = 'loadout'; edge = 'top'; dx = '0'; dy = '24' } }
            $cli = (& $exe do drag "panel=$($s.panel)" "edge=$($s.edge)" "dx=$($s.dx)" "dy=$($s.dy)" --body-text $ask | Out-String) | ConvertFrom-Json
            $want = if ($cli.ok) { "$($cli.changes[0].name)=$($cli.changes[0].now)" } else { "refused" }
            $checks['window'] = if (-not $w -or -not $w.ok) { "FAIL: the window run (after waiting for $(if ($w) { $w.after } else { '?' })): $($out.Trim())" }
                                elseif ([math]::Abs([double]$s.dy - 24) -gt 2 -or [math]::Abs([double]$s.dx) -gt 2) { "FAIL: the pointer moved 24 picture px down, the window sent dx $($s.dx) dy $($s.dy): the picture moved under the pointer during the drag" }
                                elseif ($w.lay -ne $want) { "FAIL: the window holds $($w.lay) after its drag ($($s.edge) dx $($s.dx) dy $($s.dy)), the command gives $want" }
                                else { "ok: the window's pointer drag ($($s.panel)'s $($s.edge) edge, dx $($s.dx) dy $($s.dy) px) holds $($w.lay), the command's answer for it; handles drawn: $($w.panels); picture $($w.shot)" }
            # the frame and the picture area (audit 344_ units 1 and 2, 346_): the names from tools\bench\names.json, every
            # stamp with its word, the long column gone, Compare finding the drag's place, All sizes stamping every size
            $f = if ($w -and $w.ok) { $w.frame } else { $null }
            $names = Get-Content (Join-Path $root 'tools\bench\names.json') -Raw | ConvertFrom-Json
            $checks['frame'] = if (-not $f) { 'FAIL: the window run gave no frame' }
                elseif ($f.title -ne $names.app -or $f.app -ne $names.app) { "FAIL: the window is named '$($f.title)' / '$($f.app)', names.json says '$($names.app)'" }
                elseif ($f.places -ne ($names.places -join ',')) { "FAIL: the places are '$($f.places)'" }
                elseif ($f.tabs -ne 'Findings,Change,State') { "FAIL: the tabs are '$($f.tabs)'" }
                elseif ($f.column) { 'FAIL: the long left column (#controls) is still there' }
                elseif ($f.badStamps) { "FAIL: $($f.badStamps) trust stamp(s) without their word" }
                elseif ($f.stamp -ne $names.stamps.preview.word) { "FAIL: the picture with the drag's change is stamped '$($f.stamp)', not $($names.stamps.preview.word)" }
                elseif ($f.compare -notmatch 'What differs from before your changes.*x \d+ to \d+') { "FAIL: Compare found no place that differs: '$($f.compare)'" }
                elseif ($f.sizes -notmatch '^\d+ sizes, preview$') { "FAIL: All sizes: '$($f.sizes)'" }
                else { "ok: '$($f.title)', places $($f.places), tabs $($f.tabs), stamp '$($f.stamp)', verdict '$($f.verdict)'; Compare: '$($f.compare)' ($($f.compareStamps)); All sizes: $($f.sizes)" }
            # Change and Keep (audit 344_ unit 4): the lines shown first, the plain words, one step of Ctrl Z, no arrow without Handles
            $k = if ($w -and $w.ok) { $w.keep } else { $null }
            $checks['keep sheet'] = if (-not $k) { 'FAIL: the window run gave no Keep check' }
                elseif ($k.sheet.files -lt 1 -or $k.sheet.del -lt 1 -or $k.sheet.ins -lt 1) { "FAIL: the Keep sheet shows no lines to write ($($k.sheet | ConvertTo-Json -Compress))" }
                elseif (-not $k.sheet.foot) { 'FAIL: the Keep sheet has no Keep / variant / Back buttons' }
                elseif (-not $k.arrowNoHandles) { 'FAIL: an arrow key changed the HUD with Handles off' }
                elseif ($k.twoChanges -ne 2 -or -not $k.ctrlZOneStep) { "FAIL: Ctrl Z did not undo exactly one step ($($k.twoChanges) changes; after: $($k.afterCtrlZ))" }
                else { "ok: '$($k.sheet.h)', $($k.sheet.files) file(s), $($k.sheet.del) line(s) struck and $($k.sheet.ins) written; '$($k.sheet.plain.Trim())'; an arrow with Handles off changed nothing; Ctrl Z undid one of two changes" }
            # the time strip (audit 344_ unit 3)
            $sp = if ($w -and $w.ok) { $w.strip } else { $null }
            $checks['strip'] = if (-not $watch) { 'not checked: no watcher run with findings' }
                elseif (-not $sp) { 'FAIL: the window run gave no strip check' }
                elseif ($sp.marks -lt 1 -or @($sp.lanes).Count -lt 2) { "FAIL: the strip has $($sp.marks) marks and lanes '$($sp.lanes -join ', ')'" }
                elseif (-not $sp.sorted -or $sp.list -ne ((1..$sp.findings) -join ' ')) { "FAIL: the findings are not numbered in time order ('$($sp.list)')" }
                elseif ($sp.nSel -ne 0 -or $sp.nK -lt $sp.firstFrom) { "FAIL: N went to finding $($sp.nSel + 1) at frame $($sp.nK), the first is at $($sp.firstFrom)" }
                elseif (@($sp.trio).Count -ne 3 -or $sp.trio[0] -notmatch '^Before' -or $sp.trio[1] -notmatch '^Flagged' -or $sp.trio[2] -notmatch '^After') { "FAIL: Compare's frames: $($sp.trio -join ' | ')" }
                else { "ok: $($watch.rel.Split('|')[-1]): $($sp.frames) frames, $($sp.findings) findings numbered $($sp.list), $($sp.marks) marks in the lanes '$($sp.lanes -join ', ')'; N went to finding 1 (frame $($sp.nK)); Compare: $($sp.trio -join ' | ')" }
            # units 6, 7 and 8 (audit 344_; 346_ "UNITS 5-8")
            $mo = if ($w -and $w.ok) { $w.more } else { $null }
            $kk = if ($mo) { $mo.keys } else { $null }
            $checks['single keys'] = if (-not $kk) { 'FAIL: the window run gave no keys check' }
                elseif (-not $kk.offStays) { 'FAIL: S acted with the single-letter keys switched off' }
                elseif (-not $kk.oldKeyStays -or $kk.newKey -ne 'compare/side') { "FAIL: S changed to W: S still acted ($(-not $kk.oldKeyStays)) or W gave '$($kk.newKey)'" }
                elseif (-not $kk.outsideStays) { 'FAIL: a letter acted outside the picture area' }
                elseif (-not $kk.tabOnlyFocus) { 'FAIL: Tab changed a number' }
                else { "ok: off switch holds, a changed key (S to W) acts and the old one does not, no letter outside the picture area, Tab only focus; the Keys sheet: $($kk.sheet)" }
            $cm = if ($mo) { $mo.cmd } else { $null }
            $actionNames = @($rows | ForEach-Object { $_[0] })
            $badCmd = @(if ($cm) { $cm.all | Where-Object { $_[3] -match ' do ([a-z]+)' -and $actionNames -notcontains $Matches[1] } | ForEach-Object { "$($_[1]): $($_[3])" } })
            $checks['find or do anything'] = if (-not $cm) { 'FAIL: the window run gave no Ctrl K check' }
                elseif (-not $cm.opened) { 'FAIL: Ctrl K did not open Find or do anything with the focus in it' }
                elseif ($cm.enter -ne 'compare/side' -or -not $cm.closed) { "FAIL: 'side by side' and Enter gave '$($cm.enter)' (closed: $($cm.closed))" }
                elseif ($badCmd.Count) { "FAIL: commands naming no action of actions.tsv: $($badCmd -join '; ')" }
                elseif (-not ($cm.all | Where-Object { $_[0] -eq 'Moment' -and $_[3] -like '*do draw --body-text "rec *' -and $_[4] -like '*#rec=*' })) { 'FAIL: no moment with its command and link' }
                elseif (-not $mo.linkRec -or $mo.linkOpens -ne [uri]::UnescapeDataString([regex]::Match($mo.linkRec, 'rec=([^&]+)').Groups[1].Value)) { "FAIL: the moment's link $($mo.linkRec) opened '$($mo.linkOpens)'" }
                else { "ok: Ctrl K opens it, 'side by side' + Enter does it; $(@($cm.all).Count) entries, every command an action of actions.tsv; a moment's link opens it ($($mo.linkRec))" }
            $rv = if ($mo) { $mo.review } else { $null }
            $cliReview = (& $exe review --json | Out-String) | ConvertFrom-Json
            $checks['review'] = if (-not $rv) { 'FAIL: the window run gave no Review check' }
                elseif ($rv.list.runs -ne $rv.list.api.runs -or [string]$rv.list.badge -ne $(if ($rv.list.api.waiting) { [string]$rv.list.api.waiting } else { '' })) { "FAIL: the window lists $($rv.list.runs) runs and the count '$($rv.list.badge)', its /api/review $($rv.list.api.runs) and $($rv.list.api.waiting)" }
                elseif (@($cliReview.runs).Count -lt 1) { 'FAIL: flbench review --json lists no run' }
                elseif ($rv.accept -is [string] -or $rv.accept.asked -notmatch 'reason' -or -not $rv.accept.decided -or $rv.accept.words -notmatch '1 of \d+ decided' -or -not $rv.accept.undone) { "FAIL: Accept as known: $($rv.accept | ConvertTo-Json -Compress)" }
                elseif (-not $knownSame) { 'FAIL: tools\bench\known.tsv is not byte for byte as before after Accept and Undo' }
                elseif (-not $rv.jMoves) { 'FAIL: J did not move to the next run' }
                elseif (@($keptBack).Count) { "FAIL: the window changed $(@($keptBack).Count) kept look file(s) besides the planted one (put back): $(@($keptBack)[0..3] -join ', ')" }
                elseif (-not $planted) { "not checked: the changed look (no kept look of $lookRec to plant into: flbench looks keeps them); the list and Accept: ok" }
                elseif ($rv.look -is [string] -or $rv.look.cause -notmatch 'standard\.combat\.loadout\.h' -or -not $rv.look.back -or $rv.look.pictures -ne 2 -or -not $rv.look.kept) { "FAIL: the changed look: $($rv.look | ConvertTo-Json -Compress)" }
                else { "ok: $($rv.list.runs) runs, count '$($rv.list.badge)' as flbench review --json; Accept asked '$($rv.accept.asked)', then '$($rv.accept.words.Trim())', Undo put known.tsv back byte for byte; J moves; the planted look: '$($rv.look.where.Trim())', $($rv.look.cause.Trim()), both pictures, Put the old look back offered, kept" }
            $gm = if ($mo) { $mo.games } else { $null }
            $cliGames = (& $exe do games | Out-String) | ConvertFrom-Json
            $checks['game picker'] = if (-not $gm) { 'FAIL: the window run gave no picker check' }
                elseif ($gm.shown -ne @($cliGames.games).Count -or $gm.shown -lt 1) { "FAIL: the picker shows $($gm.shown) games, flbench do games $(@($cliGames.games).Count)" }
                elseif (-not @($gm.list | Where-Object { $_[4] })) { 'FAIL: no game is marked as the one open now' }
                elseif (-not $gm.hud2) { "FAIL: HUD 2's card has no picture" }
                elseif ($gm.refused -notmatch 'not a Freelancer install') { "FAIL: a folder that is no game: '$($gm.refused)'" }
                else { "ok: $($gm.shown) games ($(@($gm.list | ForEach-Object { "$($_[0]) $(if ($_[3]) { 'proven' } else { 'not proven' })$(if ($_[4]) { ', open now' })" }) -join '; ')), HUD 2's picture drawn, C:\Windows refused ('$($gm.refused.Substring(0, [Math]::Min(60, $gm.refused.Length)))')" }
            # `flbench installs` in the window (346_ "FINISH 2"): each game's identification as the command gives it, every build known
            # and every proof set listed
            $cliInst = (& $exe installs | Out-String) | ConvertFrom-Json
            $idWant = @($cliInst.games | ForEach-Object { "$($_.folder)|$($_.exeSha1)|$($_.build)|$($_.proofState)|$($_.key)" }) -join "`n"
            $idHave = @(if ($gm) { $gm.ids | ForEach-Object { $_ -join '|' } }) -join "`n"
            $checks['installs'] = if (-not $gm -or $null -eq $gm.ids) { 'FAIL: the window run gave no identification' }
                elseif ($idHave -ne $idWant) { "FAIL: the picker holds other identifications than flbench installs: '$idHave' / '$idWant'" }
                elseif ($gm.knownShown -ne @($cliInst.known).Count -or $gm.proofsShown -ne @($cliInst.proofs).Count) { "FAIL: the picker lists $($gm.knownShown) builds known and $($gm.proofsShown) proof sets, flbench installs $(@($cliInst.known).Count) and $(@($cliInst.proofs).Count)" }
                elseif (@($gm.identShown).Count -ne @($cliInst.games | Where-Object { $_.worst -lt 3 }).Count) { "FAIL: $(@($gm.identShown).Count) game rows say their build, $(@($cliInst.games | Where-Object { $_.worst -lt 3 }).Count) games are drawable" }
                else { "ok: $(@($cliInst.games).Count) games identified as flbench installs gives them ($(@($gm.identShown) -join '; ')); $($gm.knownShown) builds known, $($gm.proofsShown) proof sets ($(@($cliInst.proofs | ForEach-Object { $_.state }) -join ', '))" }
            # the game's own HUD in the window (346_ "FINISH")
            $cl = if ($mo) { $mo.classic } else { $null }
            # the right column for the game's own HUD (346_ "FINISH 2"): its own verdict, Findings, Change and State by part; HUD 2's
            # sections stand aside; an edit makes a Preview whose picture is the command's for the same edit; HUD 2's again after
            $rr = if ($cl) { $cl.right } else { $null }
            $checks['right column'] = if (-not $rr) { 'FAIL: the window run gave no right column check' }
                elseif (-not $rr.picked) { 'not checked: no moment of the game''s own HUD at 1280x800 with a text it can change' }
                elseif ($rr.before.report -notmatch 'The game.s own HUD of' -or $rr.before.truth -notmatch 'No check runs on the game.s own HUD') { "FAIL: Findings describe '$($rr.before.report.Substring(0, [Math]::Min(80, $rr.before.report.Length)))'" }
                elseif ($rr.before.hud2StateShown -or -not $rr.before.stateShown -or $rr.before.changeMainShown -or -not $rr.before.keepDisabled) { "FAIL: HUD 2's sections show beside the game's own HUD: $($rr.before | ConvertTo-Json -Compress -Depth 3)" }
                elseif ($rr.before.parts -ne $rr.before.st.parts -or $rr.before.texts -ne $rr.before.st.editable) { "FAIL: the State tab shows $($rr.before.parts) parts and $($rr.before.texts) texts, the frame has $($rr.before.st.parts) and $($rr.before.st.editable)" }
                elseif ($rr.edited.failed -or @($rr.edited.stampKeys) -notcontains 'preview' -or $rr.editedRight.verdict -notmatch 'preview of your change . 2 changes') { "FAIL: the edited picture: stamps $($rr.edited.stampKeys -join ','), verdict '$($rr.editedRight.verdict)' ($($rr.edited.failed))" }
                elseif ($rr.editedRight.edit -ne "hide $($rr.picked.part.i)`ntext $($rr.picked.text.i) $($rr.picked.text.text) and a longer name") { "FAIL: the window's edit is '$($rr.editedRight.edit)'" }
                elseif ($editCap -and $editCap.rel -eq $rr.picked.rel -and $rr.edited.info.id -ne $er.id) { "FAIL: the window's edited picture is $($rr.edited.info.id), the command's for the same edit $($er.id)" }
                elseif ($rr.reset.info.edited -or $rr.change -notmatch 'drawn by the game itself') { "FAIL: back as recorded: edited $($rr.reset.info.edited); Change: '$($rr.change)'" }
                elseif (-not $cl.hud2Right -or -not $cl.hud2Right.hud2StateShown -or $cl.hud2Right.stateShown -or $cl.hud2Right.keepDisabled) { "FAIL: with HUD 2 shown again the right column is not HUD 2's: $($cl.hud2Right | ConvertTo-Json -Compress -Depth 3)" }
                else { "ok: '$($rr.before.verdict)'; Findings '$($rr.before.report.Substring(0, [Math]::Min(70, $rr.before.report.Length)))...'; State by part: $($rr.before.parts) parts of $($rr.before.st.controls) records, $($rr.before.texts) texts to change; $($rr.picked.part.name) hidden and '$($rr.picked.text.text)' changed: '$($rr.editedRight.verdict)', stamped preview, the command's picture $(if ($editCap -and $editCap.rel -eq $rr.picked.rel) { "($($er.id))" } else { '(not compared: another moment)' }); as recorded again; Change: '$($rr.change.Substring(0, [Math]::Min(60, $rr.change.Length)))...'; HUD 2's column back with HUD 2" }
            $stOk = { param($v, $n) $v -and -not $v.failed -and @($v.stampKeys).Count -eq $n -and -not (@($v.stampKeys) | Where-Object { $_ -notin 'proven', 'not_proven', 'preview' }) -and
                      @($v.stampKeys | Where-Object { $_ -in 'proven', 'not_proven' }).Count -ge 1 }
            # (HUD 2 with the drag's change is a Preview; the game's own HUD is Proven or Not proven, never a Preview)
            $checks['game''s own HUD'] = if (-not $cl) { 'FAIL: the window run gave no check of the game''s own HUD' }
                elseif ($gm.classicCard -like 'FAILED*' -or $gm.classicCard -notmatch 'Proven|Not proven') { "FAIL: the picker's card of the game's own HUD: '$($gm.classicCard)'" }
                elseif (-not (& $stOk $cl.one 1) -or @($cl.one.figs) -join ',' -ne 'C') { "FAIL: the sentence's 'the game's own HUD' shows $(@($cl.one.figs) -join ',') stamped '$($cl.one.stamps)' ($($cl.one.failed))" }
                elseif ($cl.one.info.proven -ne ($cl.one.stampKeys[0] -eq 'proven')) { "FAIL: the stamp says $($cl.one.stampKeys[0]), the proof store $($cl.one.info.proven)" }
                elseif (-not (& $stOk $cl.side 2) -or $cl.partners -ne 'hud2,gameframe') { "FAIL: Compare beside HUD 2: $($cl.side | ConvertTo-Json -Compress) (partners $($cl.partners))" }
                elseif (-not $cl.frame -or $cl.frame.failed -or $cl.diff -notmatch 'differ') { "FAIL: beside the game's own frame / what differs: $($cl.frame | ConvertTo-Json -Compress) '$($cl.diff)'" }
                elseif ($cl.walks -lt 1 -or -not $cl.walk -or $cl.walk.failed -or $cl.walk.caption -notmatch 'frame 101 of') { "FAIL: an engine walk's frame: $($cl.walk | ConvertTo-Json -Compress)" }
                elseif (-not $cl.size -or $cl.size.failed -or $cl.size.info.h -ne 1080 -or $cl.size.note -notmatch 'moved from 1 280 × 800|moved from 1280 × 800') { "FAIL: another screen size: $($cl.size | ConvertTo-Json -Compress)" }
                elseif (-not (& $stOk $cl.hud2 2)) { "FAIL: HUD 2 with the game's own HUD as its partner: $($cl.hud2 | ConvertTo-Json -Compress)" }
                else { "ok: $($cl.caps) captures ($($cl.walks) engine walks) listed; picker card '$($gm.classicCard)'; shown alone '$($cl.one.caption)' [$($cl.one.stamps)] (not built: $($cl.one.info.notBuilt), drawn in $($cl.one.info.w)x$($cl.one.info.h)); beside HUD 2 [$($cl.side.stamps)]; beside the game's frame, what differs: '$($cl.diff.Substring(0, [Math]::Min(80, $cl.diff.Length)))'; walk '$($cl.walk.caption)'; at 1920x1080 ($($cl.size.info.w)x$($cl.size.info.h), moved); HUD 2 with it as partner [$($cl.hud2.stamps)]" }
            $fs = if ($mo) { $mo.first } else { $null }
            $checks['first start'] = if (-not $fs) { 'FAIL: the window run gave no first-start check' }
                elseif ($fs.skipped) { "not checked: $($fs.skipped)" }
                elseif ($fs.opened -notmatch 'First start') { "FAIL: a first start did not open the picker ('$($fs.opened)')" }
                elseif (-not $fs.work -or -not $fs.chosen -or -not $gameTxtMade) { "FAIL: Open the workbench did not remember the game (chosen $($fs.chosen), game.txt $gameTxtMade)" }
                elseif ($fs.hud -ne 'game/game' -or $fs.again -ne 'work/game/game') { "FAIL: the HUD chosen is not remembered: $($fs.hud), the next start $($fs.again)" }
                else { "ok: the picker opened ('$($fs.opened.Substring(0, [Math]::Min(60, $fs.opened.Length)))'), Open the workbench wrote game.txt (put back after) and the HUD chosen; the next start opened the workbench on the game's own HUD" }
            $sv = if ($mo) { $mo.states } else { $null }
            $checks['states'] = if (-not $sv) { 'FAIL: the window run gave no states check' }
                elseif ($sv.nomatch -notmatch 'No moment matches .torpedoe.*Did you mean Torpedo') { "FAIL: a search with no result: '$($sv.nomatch)'" }
                elseif ($sv.stopped -notmatch 'stopped at frame 141.*not count as a pass') { "FAIL: the engine stopped: '$($sv.stopped)'" }
                elseif ($sv.first -notmatch 'Not proven for Freelancer 1\.1') { "FAIL: the first time with a game: '$($sv.first)'" }
                elseif ($sv.nogame -notmatch 'No game found') { "FAIL: no game: '$($sv.nogame)'" }
                elseif ($null -ne $sv.oldrec -and $sv.oldrec -notmatch 'Not proven.*recorded before') { "FAIL: an old recording: '$($sv.oldrec)'" }
                elseif ($sv.build -notmatch 'did not build.*error' -or -not $sv.dim) { "FAIL: a save that does not build: '$($sv.build)' (dimmed: $($sv.dim))" }
                elseif ($sv.cleared -ne 'cleared') { 'FAIL: the failed build did not clear after the file was put back' }
                else { "ok: no match ('$($sv.nomatch.Substring(0, [Math]::Min(60, $sv.nomatch.Length)))'), an old recording (real: rc047_run1), a save that did not build (real: a planted line, the picture dimmed, cleared after; the build of the file put back showed $(if ($sv.building) { "its progress: '$($sv.progress)'" } else { 'no progress: it took under 0.3 s' })); planted answers: the engine stopped, the first time with a game, no game" }
            # Design (the bench studio's U0): the arch drawn when the place opens, stamped Not proven (never Proven); the pickers and a
            # knob give the command's own picture for the window's lines, byte for byte; a save of reticle_view.cpp draws it again
            $dz = if ($mo) { $mo.design } else { $null }
            $dCli = Join-Path $dir "parity_designcli_$PID.png"
            $dSame = $false; $dSavedSame = $false
            if ($dz -and $dz.png -and (Test-Path $dz.png)) {
                [IO.File]::WriteAllText((Join-Path $dir "parity_body_$PID.txt"), $dz.picked.body)
                & $exe do arch --body (Join-Path $dir "parity_body_$PID.txt") --out $dCli | Out-Null
                $dSame = (Test-Path $dCli) -and (Get-FileHash $dz.png).Hash -eq (Get-FileHash $dCli).Hash
                $dSavedSame = $dz.savedPng -and (Test-Path $dz.savedPng) -and (Get-FileHash $dz.savedPng).Hash -eq (Get-FileHash $dz.png).Hash
            }
            $checks['design'] = if (-not $dz) { 'FAIL: the window run gave no Design check' }
                elseif ($dz.first.failed -or $dz.first.w -ne 1280 -or $dz.first.stamp -ne 'not_proven') { "FAIL: the place's first picture: $($dz.first | ConvertTo-Json -Compress)" }
                elseif ($dz.picked.failed -or $dz.picked.w -ne 1024 -or $dz.picked.stamp -ne 'not_proven') { "FAIL: the picked picture: $($dz.picked | ConvertTo-Json -Compress)" }
                elseif (-not $dSame) { "FAIL: the window's picture for '$($dz.picked.body -replace "`n", ' / ')' is not the command's (flbench do arch)" }
                elseif ($dz.saved.failed -or -not $dz.saved.same -or -not $dSavedSame) { "FAIL: after a save of reticle_view.cpp: $($dz.saved | ConvertTo-Json -Compress) (the same picture: $dSavedSame)" }
                else { "ok: opened on '$($dz.first.body.Trim() -replace "`n", ' / ')' ($($dz.first.w) px, stamp Not proven, $($dz.first.knobs) knobs); '$($dz.picked.body.Trim() -replace "`n", ' / ')' = flbench do arch byte for byte; a save of reticle_view.cpp drew it again (the same bytes)" }
            Remove-Item $dCli, "$dCli.report.txt" -ErrorAction SilentlyContinue
            foreach ($f in @($dz.png, $dz.savedPng)) { if ($f) { Remove-Item $f -ErrorAction SilentlyContinue } }
            $ct = if ($mo) { $mo.contrast } else { $null }
            $cfail = @(if ($ct) { foreach ($th in 'dark', 'light') { foreach ($v in $ct.$th.PSObject.Properties) { if ($v.Value.failCount -or $v.Value.ring -lt 3) { "$th $($v.Name): $($v.Value.failCount) text(s) under ($($v.Value.fails -join '; ')), focus ring $($v.Value.ring):1" } } } })
            $checks['contrast'] = if (-not $ct) { 'FAIL: the window run gave no contrast measure' }
                elseif ($cfail.Count) { "FAIL: $($cfail -join ' | ')" }
                else { 'ok: ' + (@(foreach ($th in 'dark', 'light') { "$th " + (@($ct.$th.PSObject.Properties | ForEach-Object { "$($_.Name) $($_.Value.texts) texts min $($_.Value.min):1" }) -join ', ') + " (focus ring >= $(@($ct.$th.PSObject.Properties | ForEach-Object { $_.Value.ring } | Measure-Object -Minimum).Minimum):1)" }) -join '; ') }
            $tb = if ($mo) { $mo.tab } else { $null }
            $checks['keyboard reach'] = if (-not $tb) { 'FAIL: the window run gave no Tab check' }
                elseif ($tb.reached -lt $tb.controls) { "FAIL: Tab reached $($tb.reached) of $($tb.controls) controls; not: $($tb.missed -join ', ')" }
                elseif ($tb.order -notmatch '^top > library > picture > right') { "FAIL: the focus order is '$($tb.order)'" }
                else { "ok: Tab reached all $($tb.controls) visible controls of the workbench, in the order $($tb.order)" }
        }
    }
}
catch { $checks['run'] = "FAIL: $_"; $code = 5 }
finally {
    Remove-Item $variantFile -ErrorAction SilentlyContinue
    if ($pinger) { Stop-Job $pinger; Remove-Job $pinger -Force }
    try { Invoke-WebRequest -UseBasicParsing "$base/api/bye" -Method Post -Headers $own | Out-Null } catch {}
    if (-not $server.WaitForExit(6000)) { $server.Kill() }
    Remove-Item $portfile, (Join-Path $dir "parity_body_$PID.txt") -ErrorAction SilentlyContinue
}
if (-not $code -and @($checks.Values | Where-Object { $_ -like 'FAIL*' }).Count) { $code = 4 }
if ($Json) { [pscustomobject]@{ checks = $checks; exit = $code } | ConvertTo-Json -Compress }
else { foreach ($k in $checks.Keys) { Write-Output "bench_parity: $k $($checks[$k])" }; Write-Output "bench_parity: $(if ($code) { 'FAIL' } else { 'PASS' })" }
exit $code
