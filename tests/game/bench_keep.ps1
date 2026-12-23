# Keep equals a hand edit, byte for byte (audit 321_ section 6, unit B6; tools\bench\keep.py). In two copies of the files
# Keep touches (docs\data\UI_SPEC.json, core\ui_meta.h and its generator tools\research\ui_meta.py; a constant's source for a tune case),
# under ..\.flvibed\work\ (the local state): one gets the change by Keep, the other by hand (the number's text replaced where a person finds it, then
# tools\research\ui_meta.py run, as UI_SPEC.json's own instructions say); then every file is compared byte for byte. Also: every name
# `flbench layout-names` lists is found by Keep at a token holding the table's value (the walk is the generator's), and a
# name that is not there is refused. No game, nothing outside that folder written.
#   tests\game\bench_keep.ps1 [-Name standard.combat.loadout.h] [-Value 0.12] [-Json]
# Exit 0 equal; 4 a difference or a name not found; 5 the run could not run.
param([string]$Name = 'standard.combat.loadout.h', [string]$Value = '0.12', [string]$Tune = '', [switch]$Json)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$py = Join-Path $root 'research\tools\ocr\.venv\Scripts\python.exe'
$exe = Join-Path $root 'build\bench\flbench.exe'
$keep = Join-Path $root 'tools\bench\keep.py'
if (-not (Test-Path $py) -or -not (Test-Path $exe)) { Write-Output 'bench_keep: no Python venv or no bench build'; exit 5 }
$work = Join-Path $(if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path (Split-Path $root -Parent) '.flvibed' }) "work\keep_$PID"   # (the local state)
$checks = [ordered]@{}
$code = 0
function Copy-Tree([string]$to) {
    foreach ($f in 'docs\data\UI_SPEC.json', 'core\ui_meta.h', 'tools\research\ui_meta.py') {
        New-Item -ItemType Directory -Force (Split-Path (Join-Path $to $f)) | Out-Null
        Copy-Item (Join-Path $root $f) (Join-Path $to $f)
    }
}
function Same([string]$a, [string]$b, [string[]]$files) {
    foreach ($f in $files) {
        if ((Get-FileHash (Join-Path $a $f)).Hash -ne (Get-FileHash (Join-Path $b $f)).Hash) { return "$f differs" }
    }
    return ''
}
try {
    # 1. every listed name is found, at the table's value; an unknown one is refused
    $names = @(& $exe layout-names | Where-Object { $_ -match '^(\S+) = (\S+)$' } | ForEach-Object { , @($Matches[1], $Matches[2]) })
    $res = (& $py -I $keep --dry --json @($names | ForEach-Object { "$($_[0])=$($_[1])" })) -join "`n" | ConvertFrom-Json
    $bad = @()
    if (-not $res.ok) { $bad += "refused: $($res.error)" }
    else { for ($i = 0; $i -lt $names.Count; $i++) { if ([double]$res.changes[$i].was -ne [double]$names[$i][1]) { $bad += "$($names[$i][0]): spec $($res.changes[$i].was), table $($names[$i][1])" } } }
    if ($res.diff) { $bad += 'the same values gave a diff' }
    $checks['names'] = if ($bad.Count) { "FAIL $($bad.Count): $($bad | Select-Object -First 3)" } else { "ok: $($names.Count) names found at their values, no diff" }
    $r2 = (& $py -I $keep --dry --json 'standard.combat.nothere.h=1') -join "`n" | ConvertFrom-Json
    $checks['unknown'] = if (-not $r2.ok -and $LASTEXITCODE -eq 1) { "ok: refused ($($r2.error))" } else { 'FAIL: an unknown name was taken' }

    # 2. a layout number: Keep against the hand edit
    Copy-Tree "$work\keep"; Copy-Tree "$work\hand"
    $r = (& $py -I $keep --root "$work\keep" --json "$Name=$Value") -join "`n" | ConvertFrom-Json
    if (-not $r.ok) { $checks['layout'] = "FAIL: keep: $($r.error)" }
    else {
        # by hand: in the preset's own part of hud2_presets, the context's element of that id, the key's number
        $p = $Name.Split('.')
        $spec = Join-Path "$work\hand" 'docs\data\UI_SPEC.json'
        $t = [IO.File]::ReadAllText($spec)
        $at = $t.IndexOf("`"hud2_presets`"")
        $at = $t.IndexOf("`"id`": `"$($p[0])`"", $at)
        $at = $t.IndexOf("`"$($p[1])`": {", $at)
        $re = [regex]('"id": "' + [regex]::Escape($p[2]) + '",(?:\r?\n[^\r\n{}]*?)*?\r?\n(\s*)"' + [regex]::Escape($p[3]) + '": ([-0-9.eE]+)')
        $m = $re.Match($t, $at)
        if ($at -lt 0 -or -not $m.Success) { $checks['layout'] = "FAIL: the hand edit did not find $Name" }
        else {
            $g = $m.Groups[2]
            $t = $t.Substring(0, $g.Index) + $Value + $t.Substring($g.Index + $g.Length)
            [IO.File]::WriteAllBytes($spec, [Text.Encoding]::UTF8.GetBytes($t))
            & $py -I (Join-Path "$work\hand" 'tools\research\ui_meta.py') | Out-Null
            $d = Same "$work\keep" "$work\hand" @('docs\data\UI_SPEC.json', 'core\ui_meta.h')
            $changedMeta = (Get-FileHash "$work\keep\core\ui_meta.h").Hash -ne (Get-FileHash (Join-Path $root 'core\ui_meta.h')).Hash
            $checks['layout'] = if ($d) { "FAIL: $d" } elseif (-not $changedMeta) { 'FAIL: ui_meta.h did not change' } else { "ok: $Name $($r.changes[0].was) -> $($r.changes[0].now): UI_SPEC.json and ui_meta.h byte for byte the hand edit's" }
            # Undo keep (the window's, audit 344_ unit 4): the old value kept back the same way gives the files as they were
            $u = (& $py -I $keep --root "$work\keep" --json "$Name=$($r.changes[0].was)") -join "`n" | ConvertFrom-Json
            $orig = Join-Path $work 'orig'; Copy-Tree $orig
            $du = Same "$work\keep" $orig @('docs\data\UI_SPEC.json')
            # (ui_meta.h: the generator writes LF line ends, git's checkout may hold CRLF; git counts the two as the same text)
            $lf = { param($p) [IO.File]::ReadAllText($p).Replace("`r`n", "`n") }
            if (-not $du -and (& $lf "$work\keep\core\ui_meta.h") -ne (& $lf "$orig\core\ui_meta.h")) { $du = 'core\ui_meta.h differs (line ends aside)' }
            $checks['undo'] = if (-not $u.ok) { "FAIL: undo keep: $($u.error)" } elseif ($du) { "FAIL: after Undo keep $du from the original" } else { "ok: Undo keep ($Name back to $($r.changes[0].was)) gives UI_SPEC.json byte for byte and ui_meta.h's text as they were" }
        }
    }
    # 3. a constant (FLV_TUNE_F at its line), when one is named: -Tune 'tune.<name>@<file>:<line>=<value>'
    if ($Tune) {
        if ($Tune -notmatch '^(tune\.[^@]+)@([^:]+):(\d+)=(.+)$') { $checks['tune'] = 'FAIL: -Tune tune.<name>@<file>:<line>=<value>' }
        else {
            $cname = $Matches[1].Substring(5).Split(':')[-1]; $rel = $Matches[2]; $line = [int]$Matches[3]; $val = $Matches[4]
            foreach ($side in 'keep', 'hand') { New-Item -ItemType Directory -Force (Split-Path "$work\$side\$rel") | Out-Null; Copy-Item (Join-Path $root $rel) "$work\$side\$rel" }
            $r = (& $py -I $keep --root "$work\keep" --json $Tune) -join "`n" | ConvertFrom-Json
            $lines = [IO.File]::ReadAllText("$work\hand\$rel")
            $starts = @(0) + @([regex]::Matches($lines, "`n") | ForEach-Object { $_.Index + 1 })
            $seg = $lines.Substring($starts[$line - 1], $(if ($line -lt $starts.Count) { $starts[$line] } else { $lines.Length }) - $starts[$line - 1])
            $mm = [regex]::Match($seg, 'FLV_TUNE_F\(\s*' + [regex]::Escape($cname) + '\s*,\s*([-+0-9.eE]+)(f?)\s*\)')
            if (-not $r.ok -or -not $mm.Success) { $checks['tune'] = "FAIL: keep $($r.error); hand found $($mm.Success)" }
            else {
                $g = $mm.Groups[1]; $abs = $starts[$line - 1] + $g.Index
                $lines = $lines.Substring(0, $abs) + $val + $lines.Substring($abs + $g.Length)
                [IO.File]::WriteAllBytes("$work\hand\$rel", [Text.Encoding]::UTF8.GetBytes($lines))
                $d = Same "$work\keep" "$work\hand" @($rel)
                $checks['tune'] = if ($d) { "FAIL: $d" } else { "ok: $cname $($r.changes[0].was) -> $($r.changes[0].now) at $rel line $line, byte for byte the hand edit's" }
            }
        }
    }
}
catch { $checks['run'] = "FAIL: $_"; $code = 5 }
finally { if (Test-Path $work) { Remove-Item -Recurse -Force $work } }
if (-not $code -and @($checks.Values | Where-Object { $_ -like 'FAIL*' }).Count) { $code = 4 }
if ($Json) { [pscustomobject]@{ checks = $checks; exit = $code } | ConvertTo-Json -Compress }
else { foreach ($k in $checks.Keys) { Write-Output "bench_keep: $k $($checks[$k])" }; Write-Output "bench_keep: $(if ($code) { 'FAIL' } else { 'PASS' })" }
exit $code
