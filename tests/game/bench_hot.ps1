# The bench's save-to-picture time (audit 321_ section 6, unit B6; tools\bench\core\hot.h): starts `flbench serve`, draws a
# recorded state, saves a change to one of HUD 2's sources, waits for the server's reload, draws again and measures the time
# from the save to the picture; then puts the file back byte for byte, waits for the reload and checks the picture is the
# first one again. No game.
#   - by default a file only the core library is built from (the loadout's row inset in hud2_parts.cpp): the core is
#     compiled again and reloaded in the running server;
#   - -Full: a file the bench program reads too (the ship panel's height in hud2_layout.h): the whole bench is built again
#     and the server ends with 75; this script then starts the new program on the same port, as the window's launcher
#     (app\bench_app.ps1) does, and measures to its first picture.
#   - -Arch: the holographic reticle's arch (U-G): a knob of its builder (the rim's width in reticle_geometry.h, a core-only
#     source since U-G) and the server's arch picture (/api/arch: flbench core's picture of the fight at 1280x800);
#     the picture's bytes compared. -Budget <ms>: the median save to picture must be at most this too (U-G's pass mark 2500).
#   - -Live <case>: HUD 2's new renderer (modules\hud\src\h2\: the h2 kit, panels, painter) and the Live place's picture of a
#     made-up case (/api/livecase: tests\unit\fixtures\hud2core\<case>.txt), compared by its key (hotcore, 9 Dec 2026).
#     -NewFile <path> -NewText <text>: a source file made in the same save (a new element file), removed again at the
#     restore (the reload without it).
#   tests\game\bench_hot.ps1 [-Full | -Arch [-ArchLines 'situation calm;size 1280x800;look C'] | -Live <case>]
#                            [-Rec pad_combat_1280x800_f0] [-File <source>] [-Find <regex>] [-Replace <text>]
#                            [-NewFile <source> -NewText <text>] [-Rounds 3] [-Budget <ms>] [-Json]
# Exit 0: every round reloaded, the changed picture differs and the restored one equals the first (and the median within
# -Budget); 4: one did not; 5: the run could not run (no bench, the server did not start, the edit's text not found).
param(
    [switch]$Full,
    [switch]$Arch,
    [string]$Live = '',
    [string]$NewFile = '',
    [string]$NewText = '',
    [int]$Budget = 0,
    [string]$Rec = 'pad_combat_1280x800_f0',
    [string]$File = '',
    [string]$Find = '',
    [string]$Replace = '',
    [int]$Rounds = 0,
    [string]$ArchLines = 'situation fight;size 1280x800', # (-Arch: the picture's body lines, ';' between them: /api/archopts)
    [switch]$Json
)
$ErrorActionPreference = 'Stop'
if (@($Full, $Arch, [bool]$Live | Where-Object { $_ }).Count -gt 1) { Write-Output 'bench_hot: one of -Full, -Arch, -Live'; exit 5 }
if ([bool]$NewFile -ne [bool]$NewText) { Write-Output 'bench_hot: -NewFile and -NewText together'; exit 5 }
if (-not $File) { $File = if ($Full) { 'modules\hud\src\hud2_layout.h' } elseif ($Arch) { 'modules\hud\src\reticle_geometry.h' } else { 'modules\hud\src\hud2_parts.cpp' } }
if (-not $Find) { $Find = if ($Full) { '(FLV_TUNE_F\(kShipH, )0\.15f' } elseif ($Arch) { '(FLV_TUNE_F\(kRimW, )0\.0018f' } else { '(FLV_TUNE_F\(kLoadPadX, )0\.018f' } }
if (-not $Replace) { $Replace = if ($Full) { '${1}0.12f' } elseif ($Arch) { '${1}0.0040f' } else { '${1}0.030f' } } # (the ship panel moves when lowered: raised, it is clamped in pad_combat)
if (-not $Rounds) { $Rounds = if ($Full) { 1 } else { 3 } }
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$exe = Join-Path $root 'build\bench\flbench.exe'
if (-not (Test-Path $exe) -or -not (Test-Path (Join-Path $root 'build\bench\core\recipe.txt'))) { Write-Output "bench_hot: no bench with reloads (tools\build\buildlock.ps1 bench)"; exit 5 }
$path = Join-Path $root $File
$orig = [IO.File]::ReadAllBytes($path)
$text = [Text.Encoding]::UTF8.GetString($orig)
if ($text -notmatch $Find) { Write-Output "bench_hot: '$Find' not in $File"; exit 5 }
$changed = [Text.Encoding]::UTF8.GetBytes(($text -replace $Find, $Replace))
$newPath = if ($NewFile) { Join-Path $root $NewFile } else { '' }
if ($newPath -and (Test-Path -LiteralPath $newPath)) { Write-Output "bench_hot: $NewFile exists already (the run makes it and removes it)"; exit 5 }

$dir = Join-Path $root 'build\bench\hot_test'
New-Item -ItemType Directory -Force $dir | Out-Null
$portfile = Join-Path $dir "port_$PID.txt"
$script:server = $null
$script:base = ''
function Start-Bench([string]$port) {
    if (Test-Path $portfile) { [IO.File]::Delete($portfile) }
    $a = "serve --parent $PID --portfile `"$portfile`"" + $(if ($port) { " --port $port" } else { '' })
    $p = Start-Process -FilePath $exe -ArgumentList $a -NoNewWindow -PassThru -RedirectStandardOutput (Join-Path $dir "server_$PID.log") -RedirectStandardError (Join-Path $dir "server_$PID.err")
    $null = $p.Handle
    $until = (Get-Date).AddSeconds(30)
    while (-not (Test-Path $portfile) -and -not $p.HasExited -and (Get-Date) -lt $until) { Start-Sleep -Milliseconds 25 }
    if (-not (Test-Path $portfile)) { throw 'the server did not start' }
    $script:server = $p
    $script:base = "http://127.0.0.1:$((Get-Content $portfile -Raw).Trim())"
    # (a POST is taken from the server's own page alone: its key, made at each start, serve.cpp Serve)
    $script:own = @{ Origin = $script:base; 'X-Bench-Key' = [regex]::Match((Get-Api '/'), 'name="bench-key" content="(\w+)"').Groups[1].Value }
}
function Get-Api([string]$p) { (Invoke-WebRequest -UseBasicParsing -Uri "$script:base$p" -TimeoutSec 60).Content }
function Post-Api([string]$p, [string]$b) { (Invoke-WebRequest -UseBasicParsing -Uri "$script:base$p" -Method Post -Headers $script:own -Body $b -TimeoutSec 60).Content }
# (a draw's pictures without its time, its atlas counter and the program's build stamp: a whole-bench build stamps anew)
function Get-Picture([string]$rel) {
    if ($Live) { # (the Live place's picture of the case: its PNG's key, the answer whole when it was not drawn)
        $c = Get-Api "/api/livecase?name=$Live"
        if ($c -match '"picture": \{"drawn": true, "key": "([0-9a-f]+)"') { return $Matches[1] }
        return $c
    }
    if ($Arch) { # (the arch's PNG, its bytes as text)
        $c = (Invoke-WebRequest -UseBasicParsing -Uri "$script:base/api/arch" -Method Post -Headers $script:own -Body ((($ArchLines -split ';') -join "`n") + "`n") -TimeoutSec 60).Content
        if ($c -is [string]) { throw "the arch picture: $c" }
        return [Convert]::ToBase64String($c)
    }
    (Post-Api '/api/draw' "rec $rel`n") -replace '"(ms|atlas)": \d+', '"$1": 0' -replace '"bench": "[^"]*"', '"bench": ""'
}
# until the reload is in: the core's (state ready, a newer generation), or the whole bench's (the server ends with 75 and
# the new program is started on the same port)
function Wait-Reload([int]$gen) {
    $until = (Get-Date).AddSeconds(240)
    while ((Get-Date) -lt $until) {
        if ($script:server.HasExited) {
            if ($script:server.ExitCode -ne 75) { return [pscustomobject]@{ state = "the server ended with $($script:server.ExitCode)" } }
            Start-Bench ($script:base -replace '.*:', '')
            return [pscustomobject]@{ state = 'ready'; restarted = $true; build_ms = 0; load_ms = 0; save_to_picture_ms = 0 }
        }
        $h = $null
        try { $h = Get-Api '/api/hot' | ConvertFrom-Json } catch { Start-Sleep -Milliseconds 100; continue }
        if ($h.gen -gt $gen -and $h.state -eq 'ready') { return $h }
        if ($h.state -eq 'failed') { return $h }
        Start-Sleep -Milliseconds 25
    }
    return $null
}
$code = 0
$rows = @()
try {
    Start-Bench ''
    $hot = Get-Api '/api/hot' | ConvertFrom-Json
    if (-not $hot.armed) { Write-Output "bench_hot: reloads are off: $($hot.why)"; $code = 5; return }
    $rel = ''
    if (-not $Live) {
        $recs = Get-Api '/api/records' | ConvertFrom-Json
        $rel = @($recs | Where-Object { $_.rel -like "*\$Rec.flstate.json" } | Sort-Object runTime -Descending | ForEach-Object rel)[0]
        if (-not $rel) { Write-Output "bench_hot: no recorded state $Rec"; $code = 5; return }
    }
    $first = Get-Picture $rel
    if ($Live -and $first -notmatch '^[0-9a-f]+$') { Write-Output "bench_hot: the case $Live was not drawn: $($first.Substring(0, [Math]::Min(300, $first.Length)))"; $code = 5; return }
    for ($i = 1; $i -le $Rounds; $i++) {
        $gen = (Get-Api '/api/hot' | ConvertFrom-Json).gen
        if ($newPath) { [IO.File]::WriteAllText($newPath, $NewText) }
        [IO.File]::WriteAllBytes($path, $changed)
        $saved = (Get-Item $path).LastWriteTimeUtc
        $h = Wait-Reload $gen
        if (-not $h -or $h.state -ne 'ready') { Write-Output "bench_hot: round $i did not reload: $($h.state) $($h.message) $($h.log)"; $code = 4; break }
        $pic = Get-Picture $rel
        $ms = [int]((Get-Date).ToUniversalTime() - $saved).TotalMilliseconds
        $srv = (Get-Api '/api/hot' | ConvertFrom-Json)
        $differs = $pic -ne $first
        [IO.File]::WriteAllBytes($path, $orig)
        if ($newPath) { [IO.File]::Delete($newPath) }
        $h2 = Wait-Reload $srv.gen
        $back = if ($h2 -and $h2.state -eq 'ready') { (Get-Picture $rel) -eq $first } else { $false }
        $how = if ($h.restarted) { 'the whole bench built, the server started again' } else { "build $($srv.build_ms) ms, load $($srv.load_ms) ms, server's save to picture $($srv.save_to_picture_ms) ms" }
        $rows += [pscustomobject]@{ round = $i; save_to_picture_ms = $ms; how = $how; changed_picture = $differs; restored_equal = $back }
        if (-not $Json) { Write-Output ("round {0}: save to picture {1} ms ({2}); changed {3}; restored equal {4}" -f $i, $ms, $how, $differs, $back) }
        if (-not $differs -or -not $back) { $code = 4 }
    }
}
catch { Write-Output "bench_hot: $_"; $code = 5 }
finally {
    # (byte for byte, whatever happened; not written again when it is: a new write time is a save the server would build)
    if (-not [Linq.Enumerable]::SequenceEqual([byte[]][IO.File]::ReadAllBytes($path), [byte[]]$orig)) { [IO.File]::WriteAllBytes($path, $orig) }
    if ($newPath -and (Test-Path -LiteralPath $newPath)) { [IO.File]::Delete($newPath) }
    if ($script:server -and -not $script:server.HasExited) {
        try { Post-Api '/api/bye' '' | Out-Null } catch {}
        if (-not $script:server.WaitForExit(6000)) { $script:server.Kill() }
    }
    if (Test-Path $portfile) { [IO.File]::Delete($portfile) }
}
if ($rows.Count) {
    $med = @($rows.save_to_picture_ms | Sort-Object)[[int][Math]::Floor(($rows.Count - 1) / 2)]
    if ($Budget -gt 0 -and $med -gt $Budget -and -not $code) { $code = 4; if (-not $Json) { Write-Output "bench_hot: the median $med ms is over the budget $Budget ms" } }
    if ($Json) { [pscustomobject]@{ rounds = $rows; save_to_picture_ms = $med; exit = $code } | ConvertTo-Json -Depth 4 -Compress }
    else { Write-Output "bench_hot: median save to picture $med ms over $($rows.Count) rounds ($File$(if ($Full) { ', the whole bench' })); $(if ($code) { 'FAIL' } else { 'PASS' })" }
}
exit $code
