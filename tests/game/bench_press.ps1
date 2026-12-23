# The game nets' page rows judged by `flbench press` on the recorded scenes, no game (the bench takeover's press drive, gap list unit 11:
# docs\design\bench_takeover_gaps.md). Each row presses a scene of the shared library (research\experience\bench\scenes\base\nn_pages and
# base_pages, read only) with the page's own input and judges the page's state after it. The net row it stands for is named on each line.
# Each line's kind:
#   SCENE     the page's own code pressed from one recorded scene, its page fields equal to the walk's next recorded scene
#   RULE      the page's own code pressed, held to the net's rule (no recorded scene of the end)
#   FALLBACK  as RULE / SCENE, but the result names a bench copy of game code (a note with FALLBACK or "mirrored"): none is expected
#   REQUEST   only what the page sends the game (the net's check of the game's answer still needs the game)
#   GAME      (not counted) a row the bench cannot answer, and why
# A judged line that ran on a game read the scene answered for another focus carries STALE (the result's own note): its rule does not
# depend on that read (said on the line), else it would be GAME.
# The library is rewritten by the walks that record it: every expectation is read from the scenes themselves; a scene a row needs that
# is missing, or a press the bench refuses, is a failure ("cannot judge"), never a pass.
#   tests\game\bench_press.ps1 [-Sizes 1280x800,3840x2160] [-Out <folder>]   (build\bench\flbench.exe; -Out writes press_rows.txt there)
# Exit 0 every judged line PASS; 1 a line DIFFERS or a row cannot be judged; 5 no bench build or no scene library.
param([string[]]$Sizes = @('1280x800', '3840x2160'), [string]$Out = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$exe = Join-Path $root 'build\bench\flbench.exe'
if (-not (Test-Path -LiteralPath $exe)) { Write-Output 'bench_press: no bench build (tools\build\buildlock.ps1 bench)'; exit 5 }
$nn = 'research\experience\bench\scenes\base\nn_pages'
$bp = 'research\experience\bench\scenes\base\base_pages'
foreach ($d in $nn, $bp) { if (-not (Test-Path -LiteralPath (Join-Path $root $d))) { Write-Output "bench_press: no scene library at $d (recorded by nn_pages.ps1 / base_pages.ps1)"; exit 5 } }
Set-Location -LiteralPath $root
# The presses go to one `flbench serve` (/api/press: the same answer as `flbench press`, byte for byte: tests\game\bench_parity.ps1),
# a program start each would cost about a second a press
$work = Join-Path $root 'build\bench\hot_test'
New-Item -ItemType Directory -Force $work | Out-Null
$portfile = Join-Path $work "press_$PID.txt"
if (Test-Path -LiteralPath $portfile) { [IO.File]::Delete($portfile) }
$server = Start-Process -FilePath $exe -ArgumentList "serve --parent $PID --portfile `"$portfile`"" -NoNewWindow -PassThru `
    -RedirectStandardOutput (Join-Path $work "press_$PID.log") -RedirectStandardError (Join-Path $work "press_$PID.err")
$deadline = (Get-Date).AddSeconds(60)
while (-not (Test-Path -LiteralPath $portfile) -and -not $server.HasExited -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 50 }
if (-not (Test-Path -LiteralPath $portfile)) { Write-Output 'bench_press: the bench server did not start'; try { $server.Kill() } catch { }; exit 5 }
$base = "http://127.0.0.1:$((Get-Content -LiteralPath $portfile -Raw).Trim())"
# (the server ends when no window has pinged it for a while: this run stands in for the window)
$pinger = Start-ThreadJob -ArgumentList "$base/api/ping" -ScriptBlock { param($u) while ($true) { try { Invoke-WebRequest -UseBasicParsing $u -TimeoutSec 5 | Out-Null } catch {}; Start-Sleep -Seconds 3 } }
$script:tally = @{}; $script:lines = [Collections.Generic.List[string]]::new(); $script:fail = 0
function Say([string]$s) { Write-Output $s; $script:lines.Add($s) }
function P([string]$scene, [string]$keys, [string]$expect = '') {
    if (-not (Test-Path -LiteralPath (Join-Path $root $scene))) { throw "cannot judge: no scene $scene" }
    if ($expect -and -not (Test-Path -LiteralPath (Join-Path $root $expect))) { throw "cannot judge: no scene $expect" }
    $q = "scene=$([uri]::EscapeDataString($scene))&keys=$([uri]::EscapeDataString((@($keys -split ' ' | Where-Object { $_ }) -join ' ')))&expect=$([uri]::EscapeDataString($expect))"
    $j = (Invoke-WebRequest -UseBasicParsing "$base/api/press?$q" -TimeoutSec 120).Content | ConvertFrom-Json
    if (-not $j.ok) { throw "cannot judge: press $scene '$keys': $($j.error)" }
    $j
}
function F($fields, [string]$k) { ($fields.PSObject.Properties | Where-Object Name -eq $k).Value }
function Test-BenchCopy($j) { @($j.notes | Where-Object { $_ -match 'FALLBACK|mirrored' }).Count -gt 0 }
function K([string]$kind, $j) { if (Test-BenchCopy $j) { 'FALLBACK' } else { $kind } }
function Stale($j) { @($j.notes | Where-Object { $_ -like 'STALE:*' }).Count -gt 0 }
function Box([string]$scene, [int]$action, [int]$arg = -999) { # (the index of the scene's first box of that action [and arg]; -1 none)
    $h = @((Get-Content -LiteralPath (Join-Path $root $scene) -Raw | ConvertFrom-Json).out.hits)
    for ($i = 0; $i -lt $h.Count; $i++) { if ($h[$i].action -eq $action -and ($arg -eq -999 -or $h[$i].arg -eq $arg)) { return $i } }
    -1
}
function Boxes([string]$scene, [int]$action) { @((Get-Content -LiteralPath (Join-Path $root $scene) -Raw | ConvertFrom-Json).out.hits | Where-Object { $_.action -eq $action }) }
# $j: the press whose notes say STALE (and $why: why the rule does not hang on that read)
function Judge([string]$kind, [bool]$ok, [string]$what, $j = $null, [string]$why = '') {
    $v = if ($ok) { 'PASS' } else { 'DIFFER' }
    if (-not $ok) { $script:fail++ }
    $script:tally["$kind $v"] = 1 + [int]$script:tally["$kind $v"]
    $st = ''
    if ($j -and (Stale $j)) { $st = " STALE ($why)"; $script:tally['stale'] = 1 + [int]$script:tally['stale'] }
    Say ("{0,-8} {1,-6} {2}{3}" -f $kind, $v, $what, $st)
}
function Row([string]$name, [scriptblock]$body) { # a row that cannot be judged fails by name; the run goes on
    try { & $body } catch { $script:fail++; $script:tally['CANNOT 1'] = 1 + [int]$script:tally['CANNOT 1']; Say ("CANNOT   FAIL   {0}: {1}" -f $name, $_.Exception.Message) }
}

foreach ($sz in $Sizes) {
    foreach ($place in 'docked', 'space') {
        $pre = "$nn\$sz\${sz}_pad_${place}"
        Say "--- nn_pages $sz $place (pad form)"
        Row 'INVENTORY walk' {
            # nn_pages.ps1:350-358: the walk on filter 0 (the walk_end scene's), one row a press, stopped at the last; up back one
            $start = P "${pre}_inventory_filter0.flpage.json" ''
            $n = [int](F $start.before 'items')
            $j = P "${pre}_inventory_filter0.flpage.json" ((@('down') * ($n + 1)) -join ' ') "${pre}_inventory_walk_end.flpage.json"
            $seq = @($j.steps | ForEach-Object { [int](F $_.model 'sel') })
            $want = @(1..($n - 1)) + @($n - 1) * 2
            Judge 'SCENE' (($seq -join ',') -eq ($want -join ',')) "INVENTORY: D-pad down walks filter 0 one row a press and stops at the last ($($seq -join ' '); $n rows) [nn_pages.ps1:350]" $j 'the walk reads no game answer: rows and focus are the page model''s'
            $d = @($j.fields_differ | Where-Object { $_ -notmatch '^syncPending:' })
            Judge 'SCENE' ($d.Count -eq 0) "INVENTORY: the walk's end equals the game's walk_end scene on the page's fields (differ: $(@($j.fields_differ) -join '; '); syncPending is the game's selection sync) [nn_pages.ps1:350]" $j 'the fields compared are the page model''s'
            Say "                drawing against walk_end: $($j.verdict) (the card / compare block and the ship part are the scene's answers for row 0: stale; not judged)"
            $j = P "${pre}_inventory_filter0.flpage.json" (((@('down') * ($n + 1)) + 'up') -join ' ')
            Judge 'RULE' ([int](F $j.steps[-1].model 'sel') -eq $n - 2) "INVENTORY: D-pad up steps back one ($(F $j.steps[-1].model 'sel')) [nn_pages.ps1:358]" $j 'the focus is the page model''s'
        }
        Row 'INVENTORY filters' {
            # nn_pages.ps1:309-324, pad_toggles.ps1 inventory (HUD 2, hud_style 2): the page asks the game for the next / previous filter
            $start = P "${pre}_inventory_filter0.flpage.json" ''
            $f0 = [int](F $start.before 'filter')
            $r = @((P "${pre}_inventory_filter0.flpage.json" 'right').steps[0].sent); $l = @((P "${pre}_inventory_filter0.flpage.json" 'left').steps[0].sent)
            Judge 'REQUEST' ($r.Count -eq 1 -and $r[0].name -eq 'filter' -and $r[0].arg -eq (($f0 + 1) % 5) -and $l.Count -eq 1 -and $l[0].name -eq 'filter' -and $l[0].arg -eq (($f0 + 4) % 5)) "INVENTORY: D-pad right / left send filter $((($f0 + 1) % 5)) / $((($f0 + 4) % 5)) (the game's rows for it: not judged) [nn_pages.ps1:309, :324; pad_toggles.ps1 inventory]"
            $j = P "${pre}_inventory.flpage.json" ''
            Judge 'RULE' (@($j.prompts | Where-Object { $_ -eq 'DL+DR FILTER' }).Count -eq 1) "INVENTORY: the page's prompts name the filter on the D-pad's sides ($($j.prompts -join ' | ')) (the bar's drawing is the shell's: not judged) [pad_toggles.ps1 'the prompt bar says so']"
            # X is BEST PRICES under HUD 2 (inventory_page.cpp:87-88: the request; the game's window decides), its prompt only while the row's
            # trade stands (:59-60, model.trade): never a filter
            $x = @((P "${pre}_inventory.flpage.json" 'x').steps[0].sent)
            $trade = [bool](Get-Content -LiteralPath (Join-Path $root "${pre}_inventory.flpage.json") -Raw | ConvertFrom-Json).model.trade
            $px = @($j.prompts | Where-Object { $_ -eq 'X BEST PRICES' }).Count
            Judge 'RULE' ($x.Count -eq 1 -and $x[0].name -eq 'routes' -and $px -eq [int]$trade) "INVENTORY: X sends routes (BEST PRICES), never a filter ($(@($x | ForEach-Object { $_.name }) -join ',')); its prompt stands only with the row's trade (trade $trade, prompt $px) [pad_toggles.ps1 inventory: X steps the filters only in the classic window, hud_style 0]"
        }
        Row 'STATUS' {
            # nn_pages.ps1:426-448: the filters (X), the sort (Y), the page walk (D-pad right to the last, up back one)
            $st = P "${pre}_status.flpage.json" ''
            $shown = [int](F $st.before 'shown'); $reps = [int](F $st.before 'reps')
            $j = P "${pre}_status.flpage.json" 'x x x x'
            $per = @($j.steps | ForEach-Object { [int](F $_.model 'shown') })
            $sel0 = @($j.steps | Where-Object { (F $_.model 'sel') -ne '0' })
            Judge (K 'RULE' $j) ($sel0.Count -eq 0) "STATUS: each X puts the focus back on the first (sel per step: $(@($j.steps | ForEach-Object { F $_.model 'sel' }) -join ' ')) [nn_pages.ps1:430]"
            Judge (K 'RULE' $j) ($per[3] -eq $reps -and ($per[0] + $per[1] + $per[2]) -eq $per[3]) "STATUS: the filters part the factions: $($per[0]) + $($per[1]) + $($per[2]) = $($per[3]) of $reps [nn_pages.ps1:433]"
            $j1 = P "${pre}_status.flpage.json" 'x' "${pre}_status_enemies.flpage.json"
            $d = @($j1.fields_differ | Where-Object { $_ -notmatch '^(card|cardShown|cardName):' })
            Judge (K 'SCENE' $j1) ($d.Count -eq 0) "STATUS: one X equals the game's status_enemies scene on the page's fields (differ: $(@($j1.fields_differ) -join '; ')) [nn_pages.ps1:429]"
            Judge (K 'RULE' $j1) (@($j1.prompts | Where-Object { $_ -like 'X SHOW *' }).Count -eq 1) "STATUS: after X the prompt names the next filter ($($j1.prompts -join ' | ')) [nn_pages.ps1:429]"
            $j = P "${pre}_status.flpage.json" 'y'
            $y0 = @($st.prompts | Where-Object { $_ -like 'Y *' }); $y1 = @($j.prompts | Where-Object { $_ -like 'Y *' })
            Judge (K 'RULE' $j) ("$y0" -ne "$y1" -and [int](F $j.steps[0].model 'shown') -eq $shown) "STATUS: Y sorts the other way ('$y0' -> '$y1'), the same factions [nn_pages.ps1:439]"
            $k = [Math]::Ceiling($shown / 2) + 2
            $j = P "${pre}_status.flpage.json" ((@('x') * 4 + @('y') * 2 + @('right') * $k + 'up') -join ' ') "${pre}_status_walked.flpage.json"
            $seq = @($j.steps | Select-Object -Skip 6 | ForEach-Object { [int](F $_.model 'sel') })
            Judge (K 'RULE' $j) ($seq[-2] -eq $shown - 1 -and $seq[-3] -eq $shown - 1 -and $seq[-1] -eq $shown - 2) "STATUS: D-pad right pages to the last faction and stops, up steps back one ($($seq -join ' '); $shown shown) [nn_pages.ps1:444, :448]"
            $d = @($j.fields_differ | Where-Object { $_ -notmatch '^(card|cardShown|cardName):' })
            Judge (K 'SCENE' $j) ($d.Count -eq 0) "STATUS: the walk (X x4, Y x2, right x$k, up) equals the game's status_walked scene on the page's fields (differ: $(@($j.fields_differ) -join '; '); the card is the game's window) [nn_pages.ps1:444-448]"
        }
        Row 'LOG / INFO' {
            $a = @((P "${pre}_log.flpage.json" 'left').steps[0].sent); $b = @((P "${pre}_log.flpage.json" 'right').steps[0].sent)
            Judge 'REQUEST' ($a.Count -eq 1 -and $a[0].name -eq 'tab' -and $a[0].arg -eq 1 -and $b.Count -eq 1 -and $b[0].arg -eq 0) "LOG: D-pad left / right send tab 1 (MISSION) / tab 0 (JOURNAL) (the tab shown: the game's) [nn_pages.ps1 LOG]"
            $j = P "${pre}_info.flpage.json" 'y'
            Judge 'REQUEST' (@($j.steps[0].sent).Count -eq 1 -and $j.steps[0].sent[0].name -eq 'show_on_map') "INFO: Y sends show_on_map (the map: the game's) [nn_pages.ps1 INFO]"
        }

        # ---- the keyboard-and-mouse form: nn_pages' clicks through the page's own boxes and its Hit hook / the runner
        $kb = "$nn\$sz\${sz}_kbm_${place}"
        Say "--- nn_pages $sz $place (kbm form: clicks on the scene's boxes)"
        Row 'INVENTORY click' {
            $rows = Boxes "${kb}_inventory_filter0.flpage.json" 100
            if ($rows.Count -lt 1) { throw "cannot judge: no row box in ${kb}_inventory_filter0" }
            $last = $rows.Count - 1
            $mx = [Math]::Round(($rows[$last].x0 + $rows[$last].x1) / 2); $my = [Math]::Round(($rows[$last].y0 + $rows[$last].y1) / 2)
            $j = P "${kb}_inventory_filter0.flpage.json" "click:${mx}:${my}" "${kb}_inventory_row_click.flpage.json"
            $s0 = $j.steps[0]
            Judge (K 'RULE' $j) ([int](F $s0.model 'sel') -eq $last -and @($s0.sent).Count -eq 1 -and $s0.sent[0].name -eq 'select') "INVENTORY: a click at ${mx},${my} (row $last's box) focuses row $last and sends select ($($s0.mouse); sel $(F $s0.model 'sel')) [nn_pages.ps1:365-366]"
            $d = @($j.fields_differ | Where-Object { $_ -notmatch '^syncPending:' })
            Judge (K 'SCENE' $j) ($d.Count -eq 0) "INVENTORY: the click equals the game's inventory_row_click scene on the page's fields (differ: $(@($j.fields_differ) -join '; ')) [nn_pages.ps1:365-366]"
            Say "GAME              INVENTORY: then a click on the top row shown focuses row 'first' (nn_pages.ps1:370-371): its box is the redrawn view's (the window moved); the bench has the scene's boxes only (STALE): not judged"
            $ok = $true; $got = @()
            foreach ($f in 0..4) {
                $b = Box "${kb}_inventory_filter0.flpage.json" 2 $f
                if ($b -lt 0) { $ok = $false; $got += "no tab $f"; continue }
                $x = @((P "${kb}_inventory_filter0.flpage.json" "click#$b").steps[0].sent)
                $got += "$($x[0].name)($($x[0].arg))"; $ok = $ok -and $x.Count -eq 1 -and $x[0].name -eq 'filter' -and $x[0].arg -eq $f
            }
            Judge 'REQUEST' $ok "INVENTORY: the five filter tabs send filter 0..4 ($($got -join ' ')) (the game's rows for it: not judged) [nn_pages.ps1:309]"
            $b = Box "${kb}_inventory_filter0.flpage.json" 3
            if ($b -ge 0) {
                $x = @((P "${kb}_inventory_filter0.flpage.json" "click#$b").steps[0].sent)
                Judge 'REQUEST' ($x.Count -eq 1 -and $x[0].name -eq 'mount') "INVENTORY: the (UN)MOUNT chip sends mount (the loadout after: the game's) [nn_pages.ps1:385]"
            } else { Say "                no (UN)MOUNT chip in ${place}'s scene (in space nothing mounts: nn_pages.ps1:381-382)" }
        }
        Row 'STATUS clicks' {
            $chip = Box "${kb}_status.flpage.json" 101
            if ($chip -lt 0) { throw "cannot judge: no SHOW chip box in ${kb}_status" }
            $st = P "${kb}_status.flpage.json" ''
            $reps = [int](F $st.before 'reps')
            $j = P "${kb}_status.flpage.json" ((@("click#$chip") * 4) -join ' ')
            $per = @($j.steps | ForEach-Object { [int](F $_.model 'shown') }); $sels = @($j.steps | ForEach-Object { F $_.model 'sel' })
            Judge (K 'RULE' $j) (@($sels | Where-Object { $_ -ne '0' }).Count -eq 0 -and $per[3] -eq $reps -and ($per[0] + $per[1] + $per[2]) -eq $per[3]) "STATUS: the SHOW chip x4 parts the factions ($($per[0]) + $($per[1]) + $($per[2]) = $($per[3]) of $reps), the focus on the first each time [nn_pages.ps1:426-431]" $j "clicks 2-4 take the scene's chip box: its code (101, 0) does not depend on the box's place, which the game's redrawn view may move"
            $j1 = P "${kb}_status.flpage.json" "click#$chip" "${kb}_status_enemies.flpage.json"
            $d = @($j1.fields_differ | Where-Object { $_ -notmatch '^(card|cardShown|cardName):' })
            Judge (K 'SCENE' $j1) ($d.Count -eq 0) "STATUS: one click on SHOW equals the game's kbm status_enemies scene on the page's fields (differ: $(@($j1.fields_differ) -join '; ')) [nn_pages.ps1:426]"
            $rows = Boxes "${kb}_status.flpage.json" 100
            $k = $rows.Count - 1
            $j = P "${kb}_status.flpage.json" ((@("click#$chip") * 4 + "click#$(Box "${kb}_status.flpage.json" 100 $k)") -join ' ') "${kb}_status_walked.flpage.json"
            Judge (K 'RULE' $j) ([int](F $j.steps[-1].model 'sel') -eq $k) "STATUS: a click on faction row $k focuses it (sel $(F $j.steps[-1].model 'sel')) [nn_pages.ps1:453]" $j 'after four filters every faction is shown again as in the scene, so the scene''s row boxes stand where the game''s view drew them'
            $d = @($j.fields_differ | Where-Object { $_ -notmatch '^(card|cardShown|cardName):' })
            Judge (K 'SCENE' $j) ($d.Count -eq 0) "STATUS: SHOW x4 then the row click equals the game's kbm status_walked scene on the page's fields (differ: $(@($j.fields_differ) -join '; '); the card is the game's window) [nn_pages.ps1:453]" $j 'the end equals the game''s own recorded scene'
        }
        Row 'LOG tabs' {
            $a = @((P "${kb}_log.flpage.json" "click#$(Box "${kb}_log.flpage.json" 1 1)").steps[0].sent); $b = @((P "${kb}_log.flpage.json" "click#$(Box "${kb}_log.flpage.json" 1 0)").steps[0].sent)
            Judge 'REQUEST' ($a.Count -eq 1 -and $a[0].name -eq 'tab' -and $a[0].arg -eq 1 -and $b.Count -eq 1 -and $b[0].arg -eq 0) "LOG: the MISSION / JOURNAL tabs send tab 1 / tab 0 (the tab shown: the game's) [nn_pages.ps1:476]"
        }
        Say "GAME              INFO: SHOW ON MAP (nn_pages.ps1:463) is the shell's chip (nnpage.cpp:85, :366), not a box of the page's view: not judged"
        Say "GAME              the strip's words, CLOSE (nn_pages.ps1:497-539): the shell's boxes; which slot the game's cursor takes: the game's"
    }
    $pre = "$bp\$sz\${sz}_pad"
    Say "--- base_pages $sz (pad form): the news (pad_moves' news row), the board's sides, the dealer's card (state_fixes rscard)"
    Row 'NEWS' {
        $a = @((P "${pre}_news_open.flpage.json" 'rs_down').steps[0].sent); $b = @((P "${pre}_news_open.flpage.json" 'rs_up').steps[0].sent)
        $h = @((P "${pre}_news_open.flpage.json" 'rs_down@1').steps[0].sent | Where-Object { $_.name -eq 'step' })
        Judge 'REQUEST' ($a.Count -eq 1 -and $a[0].name -eq 'step' -and $a[0].arg -eq 1 -and $b[0].arg -eq -1 -and $h.Count -ge 2) "NEWS: RS down / up send step +1 / -1; held 1 s it repeats ($($h.Count) steps) (the list's move: the game's) [pad_page_moves.ps1:128]"
        if (Test-Path -LiteralPath (Join-Path $root "${pre}_news_text.flpage.json")) {
            $j = P "${pre}_news_open.flpage.json" 'right' "${pre}_news_text.flpage.json"
            Judge 'SCENE' (@($j.fields_differ).Count -eq 0) "NEWS: D-pad right takes the text side (side $(F $j.steps[0].model 'side')), equal to the game's news_text scene on the page's fields (differ: $(@($j.fields_differ) -join '; ')) [base_pages.ps1 news]"
        } else { Say "                no news_text scene at $sz" }
    }
    Row 'dealer card (rscard)' {
        # state_fixes.ps1 rscard: the right stick moves HUD 2's dealer page's card (market_page.cpp:158-166), clamped by its view (page_kit.h Card).
        # The net walks the equipment dealer to an item whose card overflows; the bench takes a scene whose own focus has one (a walk would
        # read the next item's card from the game: STALE), and judges the layout only where its drawing of that scene equals the game's.
        # (a card is laid out only under a focused row: with none the view stops before it, market_view.cpp:192-197, and nothing clamps it)
        $long = $null; $fit = $null
        foreach ($f in @(Get-ChildItem -LiteralPath (Join-Path $root "$bp\$sz") -Filter "${sz}_pad_*.flpage.json" | Where-Object { $_.Name -match '_pad_(final_.*|equipment_open|commodity_open|equipment_gun)\.flpage' } | Sort-Object { $_.Name -notmatch '_final_' }, Name)) {
            $rel = "$bp\$sz\$($f.Name)"
            $j = P $rel ''
            if ($j.verdict -notmatch 'EQUALS') { continue }
            $rowsOnSide = [int](F $j.before $(if ((F $j.before 'side') -eq '0') { 'yours' } else { 'theirs' }))
            if ($rowsOnSide -lt 1 -or (F $j.before 'buyStop') -ne '0') { continue }
            $lines = [int](F $j.before 'card.lines'); $room = [int](F $j.before 'card.room')
            if (-not $long -and $lines -gt $room) { $long = @{ rel = $rel; lines = $lines; room = $room } }
            if (-not $fit -and $lines -gt 0 -and $lines -le $room) { $fit = @{ rel = $rel; lines = $lines; room = $room } }
            if ($long -and $fit) { break }
        }
        if (-not $long) { Say "GAME              DEALER: no dealer scene at $sz whose own focus's card overflows and whose drawing equals the game's: RS on the card not judged here"; return }
        $j = P $long.rel 'rs_down@0.5 rs_up@1'
        $a = [int](F $j.before 'card.first'); $b = [int](F $j.steps[0].model 'card.first'); $c = [int](F $j.steps[1].model 'card.first')
        $n = Split-Path $long.rel -Leaf
        Judge (K 'RULE' $j) ($a -eq 0 -and $b -gt $a -and $b -le $long.lines - $long.room) "DEALER: RS down 0.5 s moves the card's text on and no further than its end ($a -> $b of $($long.lines - $long.room); $n, $($long.lines) lines, room $($long.room)) [state_fixes.ps1 rscard]" $j 'the card is the scene''s focus''s: RS moves no focus'
        Judge (K 'RULE' $j) ($c -lt $b) "DEALER: RS up 1 s brings it back ($a -> $b -> $c) [state_fixes.ps1 rscard]" $j 'the card is the scene''s focus''s'
        if ($fit) {
            $j = P $fit.rel 'rs_down@0.5'
            Judge (K 'RULE' $j) ([int](F $j.steps[0].model 'card.first') -eq 0) "DEALER: a card that fits does not move under RS ($(Split-Path $fit.rel -Leaf): $($fit.lines) lines, room $($fit.room), first $(F $j.steps[0].model 'card.first')) [state_fixes.ps1 rscard's fixture rule]" $j 'the card is the scene''s focus''s'
        }
    }
}
# The dealer page's fixes the maintainer chose (OW 2137-2138), on HUD 2's own page with no scene: its rules pressed from a shop in a
# file, each `expect` line judged on the page as described (tools\bench\dockpage.h; the lines: tests\unit\fixtures\dockpage_fixes_presses.tsv)
foreach ($sz in $Sizes) {
    Row "dealer page fixes $sz" {
        $out = Join-Path $work "dockfix_$PID"
        New-Item -ItemType Directory -Force $out | Out-Null
        $said = & $exe core --model 'tests\unit\fixtures\hud2core\dock_live_equipment.txt' --install 'Install\Freelancer HD Edition' --size $sz --out $out `
            --dock-page 'tests\unit\fixtures\dockpage_fixes_shop.tsv+tests\unit\fixtures\dockpage_fixes_presses.tsv' --replay-black 2>&1 | ForEach-Object { "$_" }
        $code = $LASTEXITCODE
        Remove-Item -LiteralPath $out -Recurse -Force -ErrorAction SilentlyContinue
        $miss = @($said | Where-Object { $_ -match 'expected' }) -join '; '
        Judge 'RULE' ($code -eq 0) "DEALER PAGE $($sz): one cart line at YOUR SHIP's foot with its count and CHECKOUT, CHECKOUT clicked checks out, a carted row white with its x1 chip, no row in the hand's yellow, the pointer lights a button only with the mouse in use, the checkout's credits was > after (OW 2137-2138; exit $code$(if ($miss) { ": $miss" }))"
    }
    # the bar's page on the same check (the lines: tests\unit\fixtures\dockpage_bar_presses.tsv)
    Row "bar page $sz" {
        $out = Join-Path $work "dockbar_$PID"
        New-Item -ItemType Directory -Force $out | Out-Null
        $said = & $exe core --model 'tests\unit\fixtures\hud2core\dock_live_equipment.txt' --install 'Install\Freelancer HD Edition' --size $sz --out $out `
            --dock-page 'tests\unit\fixtures\dockpage_bar_room.tsv+tests\unit\fixtures\dockpage_bar_presses.tsv' --replay-black 2>&1 | ForEach-Object { "$_" }
        $code = $LASTEXITCODE
        Remove-Item -LiteralPath $out -Recurse -Force -ErrorAction SilentlyContinue
        $miss = @($said | Where-Object { $_ -match 'expected' }) -join '; '
        Judge 'RULE' ($code -eq 0) "BAR PAGE $($sz): no one lit before a hover; the walk hovers each person in turn and the card names the one hovered with its standing and offer; A talks to the hovered one, never to the player's own; a row's click hovers it; the shoulders and a tab ask a room (exit $code$(if ($miss) { ": $miss" }))"
    }
}
Stop-Job $pinger -ErrorAction SilentlyContinue; Remove-Job $pinger -Force -ErrorAction SilentlyContinue
try { $server.Kill(); $server.WaitForExit(5000) | Out-Null } catch { }   # (it also ends with this process: --parent)
foreach ($f in "press_$PID.txt", "press_$PID.log", "press_$PID.err") { $p = Join-Path $work $f; if (Test-Path -LiteralPath $p) { try { [IO.File]::Delete($p) } catch { } } }
Say ("press rows: " + (($script:tally.GetEnumerator() | Sort-Object Name | ForEach-Object { "$($_.Name) $($_.Value)" }) -join ', '))
if ($Out) { New-Item -ItemType Directory -Force $Out | Out-Null; [IO.File]::WriteAllLines((Join-Path $Out 'press_rows.txt'), $script:lines) }
if ($script:fail) { Write-Output "bench_press: $($script:fail) line(s) DIFFER or cannot be judged"; exit 1 }
Write-Output 'bench_press: every judged line PASS'
exit 0
