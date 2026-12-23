# The dock queue's countdown (GitHub 96 steps 3-5) recorded at a busy gate: the ship put -Dist metres from the gate (HDE's
# console `pos`, a test aid), held until an NPC holds the gate (a docking entry on it: `dockq`), then the game's dock
# maneuver (USER_MANEUVER_DOCK): our request queues behind the holder. Each leg is labelled AFTER it from its recording, by
# the holders at our request (the first queued refresh's `H` rows, made in the game's own frame - the harness's view of
# the lists races the request): `convoy` several ships on the terminal, or one whose formation reads it in one (a
# follower whose leader exists, a leader with followers); `alone` one ship the formation memory saw in a formation (a
# follower left alone, its leader gone); `unseen` one ship whose entry appeared before the memory watched or whose
# formation was unread then; `lone` one ship seen apart from any formation. While holding, a wanted `lone` leg waits for
# one docking entry the memory read 'n' (dockq `seen=n`). -Want lone legs, -Convoy / -Alone of the others (-Any: whatever
# holds it). Each queued leg's reads go through the recorder (`hudinfo etarec`: our own leg, the holders and their probes
# (`P`: hull, avoidance, the nearest ship), the forecast before the answer (`p`), the dock answers (`D`), the wait, the
# grant, the jump) into -RecDir\queue_<n>.tsv, replayed offline by tests\unit\arrival_replay_test.cpp (FLV_ETA_DIR=<RecDir>);
# `dockq watch on` logs every list change and the holders' distances (their hpmount's too) in the module log. A leg that
# was not queued leaves no file. Up to -Loads fresh loads.
# -Survey: no docking; at each jump gate of the save's system whose name matches -Gate (default every gate), -SurveySec s
# held -Dist m off it, the new docking entries on it counted by the formation memory's verdict (n / f / u / r) and shiparch
# id: the lone-holder yield of a gate (an entry present when the watch began reads 'u': not counted).
# Usage (PowerShell tool, through tools\test\nets.ps1): tests\game\dock_queue.ps1 -Instance <n> [-Gate California]
#   [-Dist 1800] [-Loads 8] [-Want 3] [-Convoy 0] [-Alone 0] [-HoldSec 70] [-RecDir scratch\dockqueue] [-Any] [-NoStart]
#   [-Save <file or name>] [-Survey [-SurveySec 240]]
param([Parameter(Mandatory)][string]$Instance, [string]$Save = 'SaveC703.fl', [string]$Gate = 'California', [double]$Dist = 1800,
      [int]$Loads = 8, [int]$Want = 3, [int]$Convoy = 0, [int]$Alone = 0, [double]$HoldSec = 70, [double]$MaxSec = 120,
      [string]$RecDir = 'scratch\dockqueue', [switch]$Any, [switch]$NoStart, [switch]$Survey, [double]$SurveySec = 240)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$recDir = if ([IO.Path]::IsPathRooted($RecDir)) { $RecDir } else { Join-Path $root $RecDir }
New-Item -ItemType Directory -Force $recDir | Out-Null
$env:FLVIBED_INSTANCE = "$Instance"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
$inv = [Globalization.CultureInfo]::InvariantCulture
if (-not $NoStart) { & (Join-Path $root 'tools\test\deploy.ps1') -Background -Release -NoBuild -Instance $Instance -Save $Save | Select-Object -Last 1 }
$saveName = Split-Path $Save -Leaf
$queued = 0; $legs = 0
$need = @{ lone = $Want; convoy = $Convoy; alone = $Alone }  # the legs still wanted, by kind
$summary = [Collections.Generic.List[string]]::new()
$left = { if ($Any) { $queued -lt ($Want + $Convoy + $Alone) } else { ($need.Values | Measure-Object -Sum).Sum -gt 0 } }
$num = { param($s) [double]::Parse($s, $inv) }

# the ship put $Dist m off gate $g (its contact), toward where it was
function Move-NearGate($g) {
    $null = Set-FLTarget $g.Id; $p = Get-FLTargetPos; $x = Get-FLPilot; $d = Get-FLDistance $x.Pos $p
    $at = 0..2 | ForEach-Object { $p[$_] + ($x.Pos[$_] - $p[$_]) / $d * $Dist }
    Send-FLConsole ([string]::Format($inv, 'pos {0:F0}, {1:F0}, {2:F0}', $at[0], $at[1], $at[2]))
    $null = Wait-FLUntil { $q = Get-FLPilot; $q -and (Get-FLDistance $q.Pos $at) -lt 300 } 'the ship put near the gate' 10
    $null = Set-FLTarget $g.Id
    $x
}
# the docking entries on gate $id in a `dockq` reply: ship, seen, arch
function Get-GateEntries([string]$r, $id) {
    @([regex]::Matches($r, "(?m)^\s*docking ship=(\d+) target=$id .*?seen=(\S)(?: arch=(0x[0-9A-F]+))?") | ForEach-Object {
        [pscustomobject]@{ Ship = $_.Groups[1].Value; Seen = $_.Groups[2].Value; Arch = $_.Groups[3].Value } })
}
# a leg's kind from its recording: the first queued refresh's holders (`H` rows of the refresh whose `Q` row is first)
function Get-LegKind([string]$file) {
    $hs = @(); $first = $null; $gaps = @(); $lastQ = -1.0; $pred = 0; $flash = 0; $firstQ = -1.0; $arch = @{}
    foreach ($l in [IO.File]::ReadLines($file)) {
        $c = $l -split "`t"
        switch -CaseSensitive ($c[0]) {
            'F' { $hs = @() }
            'H' { $hs += , $c }
            'P' { if ($c.Count -gt 5) { $arch[$c[3]] = $c[5] } }
            'p' { if ($c.Count -gt 9 -and $c[9] -eq '1') { $pred++ } }
            'S' { if ($firstQ -lt 0 -and $c.Count -gt 4 -and (& $num $c[4]) -ge 0) { $flash++ } }
            'Q' {
                $t = & $num $c[1]
                if ($lastQ -ge 0) { $gaps += $t - $lastQ }
                $lastQ = $t
                if (-not $first) { $first = $hs; $firstQ = $t }
            }
        }
    }
    $kind = 'none'; $holder = ''; $why = ''
    if ($first) {
        if ($first.Count -ge 2) { $kind = 'convoy'; $holder = ($first | ForEach-Object { $_[3] }) -join ',' }
        elseif ($first.Count -eq 1) {
            $h = $first[0]; $holder = $h[3]; $why = if ($h.Count -gt 21) { $h[21] } else { '' }
            $follower = $h[11] -eq '1'; $followers = [int]$h[20]
            $kind = if ($followers -gt 0) { 'convoy' }
                    elseif ($follower -and $why -match 'seen in a formation') { 'alone' }
                    elseif ($follower -and $why -match 'appeared before|unread when|not in the formation memory') { 'unseen' }
                    elseif ($follower) { 'convoy' }  # its own read: a follower whose leader is there
                    elseif ($followers -eq 0) { 'lone' } else { 'unseen' }
        }
    }
    $sorted = @($gaps | Sort-Object)
    [pscustomobject]@{ Kind = $kind; Holder = $holder; Why = $why; Arch = ($holder -split ',' | ForEach-Object { $arch[$_] }) -join ','
        GapMed = if ($sorted.Count) { $sorted[[int][Math]::Floor($sorted.Count / 2)] } else { -1 }
        GapMax = if ($sorted.Count) { $sorted[-1] } else { -1 }; Foretold = $pred; Flash = $flash }
}

try {
    # godmode is typed in space (in the menus it throws) and read at a load: the save, godmode, the save again
    $null = Load-FLSave $saveName; Enable-FLGodmode; $null = Load-FLSave $saveName
    "$(Send-FL 'set hud_style 2')"; "$(Send-FL 'set hud_fade 0')"
    "watch: $(Send-FL 'dockq watch on')"
    if ($Survey) {
        $x0 = Get-FLPilot; "survey: system $($x0.System)"
        $gates = @(Get-FLContacts -All | Where-Object { $_.Type -match 'jumpgate' -and $_.Name -match $Gate } | Sort-Object Name)
        if (-not $gates) { throw "survey: no jump gate matching '$Gate'" }
        foreach ($g in $gates) {
            $null = Load-FLSave $saveName   # (each gate from a fresh load: the same start)
            $null = Move-NearGate $g
            $seen = @{}; $t0 = Get-Date; $looks = 0
            while (((Get-Date) - $t0).TotalSeconds -lt $SurveySec) {
                $r = "$(Send-FL 'dockq')"; $looks++
                $es = Get-GateEntries $r $g.Id
                foreach ($e in $es) {
                    if (-not $seen.ContainsKey($e.Ship)) { $seen[$e.Ship] = [pscustomobject]@{ Seen = $e.Seen; Arch = $e.Arch; With = [Math]::Max(0, $es.Count - 1); Look = $looks } }
                }
                Start-Sleep -Milliseconds 500
            }
            $new = @($seen.Values | Where-Object { $_.Look -gt 1 })   # (present at the first look: before the watch)
            $by = $new | Group-Object Seen | ForEach-Object { "$($_.Name)=$($_.Count)" }
            $lone = @($new | Where-Object { $_.Seen -eq 'n' -and $_.With -eq 0 }).Count
            $line = "survey $($g.Name) ($($g.Id)): $SurveySec s, $($new.Count) new docking entries ($($by -join ' ')), lone (n, alone on the gate at its first look) $lone; archs n: $((@($new | Where-Object { $_.Seen -eq 'n' } | ForEach-Object Arch) | Group-Object | ForEach-Object { "$($_.Name)x$($_.Count)" }) -join ' ')"
            $line; $summary.Add($line)
        }
        $summary
        return
    }
    for ($k = 1; $k -le $Loads -and (& $left); $k++) {
        $null = Load-FLSave $saveName
        $null = Send-FL 'dockq watch on'   # (re-armed each load: its line cap counts from here)
        $g = @(Get-FLContacts -All | Where-Object { $_.Type -match 'jumpgate' -and $_.Name -match [regex]::Escape($Gate) } | Sort-Object Distance)[0]
        if (-not $g) { "load ${k}: no $Gate gate"; continue }
        $x = Move-NearGate $g
        # an NPC holding the gate (its docking entry, not ours), of a kind still wanted: one entry read 'n' for a lone
        # leg, several for a convoy, one read 'f' for an alone one (the final label is the recording's, at our request)
        $t0 = Get-Date; $held = $false
        while (((Get-Date) - $t0).TotalSeconds -lt $HoldSec) {
            $r = "$(Send-FL 'dockq')"
            $es = Get-GateEntries $r $g.Id
            $guess = if ($es.Count -ge 2) { 'convoy' } elseif ($es.Count -eq 1 -and $es[0].Seen -eq 'n') { 'lone' } elseif ($es.Count -eq 1 -and $es[0].Seen -eq 'f') { 'alone' } else { '' }
            if ($es.Count -ge 1 -and $r -notmatch '\(us\)' -and ($Any -or ($guess -and $need[$guess] -gt 0))) { $held = $true; break }
            Start-Sleep -Milliseconds 200
        }
        if (-not $held) { "load ${k}: no NPC held the gate in $HoldSec s as wanted ($(($need.GetEnumerator() | ForEach-Object { "$($_.Key) $($_.Value)" }) -join ', '))"; continue }
        $legs++
        "load ${k}: leg $legs held as $guess (entries $(($es | ForEach-Object { "$($_.Ship) seen=$($_.Seen) arch=$($_.Arch)" }) -join '; '))"
        $file = Join-Path $recDir ("queue_{0}.tsv" -f $legs)
        $rr = "$(Send-FL "hudinfo etarec $file")"; if ($rr -notmatch 'recording') { throw "the recorder: $rr" }
        "load ${k}: the gate held after $([Math]::Round(((Get-Date) - $t0).TotalSeconds, 1)) s: $($r -replace "`n", ' / ')"
        $sys0 = $x.System
        $null = Start-FLManeuver USER_MANEUVER_DOCK dock
        $t1 = Get-Date; $wasQ = $false; $granted = $false; $jin = $false; $n = 0; $words = 0; $nums = 0
        while (((Get-Date) - $t1).TotalSeconds -lt $MaxSec) {
            if (($n++ % 10) -eq 0) { $null = Close-FLBlocker }
            $h = "$(Send-FL 'hudinfo')"; $s = "$(Send-FL 'hud2 state')"; $q = Get-FLPilot
            $qd = [regex]::Match($h, 'dock state (\d+) queue'); $qw = [regex]::Match($h, 'queue wait=(\S+) bound=(\S+) age=(\S+) shown=(\d) why=(.*)')
            $eta = [regex]::Match($s, "eta='([^']*)' eta_s=(\S+) eta_raw=(\S+)")
            $isQ = $qd.Success -and $qd.Groups[1].Value -eq '2'
            $te = [Math]::Round(((Get-Date) - $t1).TotalSeconds, 2)
            if ($isQ) {
                if (-not $wasQ) { "load ${k}: QUEUED at $te s: $(("$(Send-FL 'dockq')") -replace "`n", ' / ')" }
                $wasQ = $true
                if ($eta.Groups[1].Value -match 'QUEUED') { $words++ } elseif ($eta.Success -and $eta.Groups[2].Value -ne '-1') { $nums++ }
                if (($n % 5) -eq 0) { "  $te s: eta '$($eta.Groups[1].Value)' eta_s $($eta.Groups[2].Value) raw $($eta.Groups[3].Value) | wait $($qw.Groups[1].Value) bound $($qw.Groups[2].Value) shown $($qw.Groups[4].Value) why $($qw.Groups[5].Value)" }
            } elseif ($wasQ -and -not $granted) { $granted = $true; "load ${k}: granted at $te s (eta '$($eta.Groups[1].Value)' eta_s $($eta.Groups[2].Value))" }
            if ($q -and $q.System -ne $sys0 -and $q.Jumping) { $jin = $true }
            if ($q -and $jin -and -not $q.Jumping) { break } # the jump-in has ended
            Start-Sleep -Milliseconds 100
        }
        $null = Send-FL 'hudinfo etarec end'
        if ($wasQ) {
            $lk = Get-LegKind $file
            $queued++; if ($need.ContainsKey($lk.Kind) -and $need[$lk.Kind] -gt 0) { $need[$lk.Kind]-- }
            $line = "leg $legs $($lk.Kind) queued (held as $guess): holder $($lk.Holder) arch $($lk.Arch); $nums refreshes sampled with a number, $words with the words; refresh gap median $([Math]::Round($lk.GapMed, 3)) max $([Math]::Round($lk.GapMax, 3)) s; foretold $($lk.Foretold) refreshes, $($lk.Flash) numbers shown before the answer; jump-in ended $jin; $file$(if ($lk.Why) { " | why: $($lk.Why)" })"
            "load ${k}: $line"; $summary.Add($line)
        }
        else { "load ${k}: not queued (granted at once): $file removed"; Remove-Item -LiteralPath $file -ErrorAction SilentlyContinue }
    }
} catch { "stopped: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))" }
finally {
    Get-FLGameProcess | Stop-Process -Force -ErrorAction SilentlyContinue
    # the instance's module log (the watch lines) kept beside the recordings: a gate pool instance is restored after the
    # run (the round-2 judge lost its logs so, 30 Nov 2026)
    try {
        $ml = Join-Path (Get-FLInstallDir) 'EXE\FLController.log'
        if (Test-Path -LiteralPath $ml) { Copy-Item -LiteralPath $ml (Join-Path $recDir 'module.log') -Force; "module log: $(Join-Path $recDir 'module.log')" }
        else { "module log: none at $ml" }
    } catch { "module log: not copied ($($_.Exception.Message))" }
}
if ($Survey) { exit 0 }
$summary
"queued legs: $queued of $legs held legs; recordings: $recDir"
if ($queued -lt 1) { exit 1 }
