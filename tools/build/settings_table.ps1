# The settings reference, generated from the code (core\settings.h registries): every row of the three modules' Def
# tables - name, type, range, default, help - into docs\SETTINGS.md, so the documentation of a setting lives once, in the
# row that declares it (checkup 24 Oct 2026; drift_check.ps1 "settings-doc" compares the file with a fresh generation).
# Defaults are read from the struct initialisers (`type field = value` in the module's headers / sources); a default the
# script cannot find is printed as `?` (fix the initialiser's form, not this script).
# Usage (PowerShell): tools\build\settings_table.ps1 [-Out <path>] [-Check] [-ReleaseDefaults]   -Check: exit 1 when docs\SETTINGS.md
#   is stale; -ReleaseDefaults: also write tests\unit\fixtures\settings_release_defaults.tsv, the defaults a player's saved file may
#   hold (run it at each release, after the version commit: the unit test `settings` then asks a carry row or a no-carry
#   line of every default changed after it; bundle 12 idea 5, 17 Nov 2026)
param([string]$Out = '', [switch]$Check, [switch]$ReleaseDefaults)
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (-not $Out) { $Out = Join-Path $root 'docs\data\SETTINGS.md' }

# module -> (registry source, ini section, the files that hold the struct initialisers, the two hand-written word keys)
$modules = @(
    @{ Name = 'Controller'; Ini = 'EXE\FLController.ini [Controller]'; Source = 'modules\controller\src\impl\controller_settings.cpp'
       # the cue headers first: their `bool on = true` is shield_cue's / reticle_cue's default, while controller_internal.h
       # holds other `on =` fields (the test bot's) that were read as theirs until 1 Nov 2026
       Defaults = @('core\ui\hud_rows.h', 'core\ui\shared_rows.h', 'core\game\coreframe.h', 'modules\controller\src\impl\controller_internal.h', 'modules\controller\src\impl\gamepad.h', 'core\ui\uiopt.h', 'core\game\modslots.h', 'core\game\fontsource.h')
       Extra = @() }
    @{ Name = 'Autopilot'; Ini = 'EXE\FLController.ini [Autopilot]'; Source = 'modules\autopilot\src\autopilot_settings.cpp'
       Defaults = @('modules\autopilot\src\autopilot_impl.h')
       Extra = @(
           @{ name = 'consumables'; type = 'word'; range = 'needed | never'; default = 'needed'; help = 'sets missiles, repair and countermeasures together (user, 18 Oct 2026)' },
           @{ name = 'p.<field>'; type = 'string'; range = '-'; default = '-'; help = 'a personality field of the [Pilot] by its ini name (e.g. p.trail_distance = 200)' }) }
    @{ Name = 'Subtitles'; Ini = 'EXE\FLSubtitles.ini [Subtitles]'; Source = 'modules\subtitles\src\impl\display.cpp'
       Defaults = @('modules\subtitles\src\impl\display.h')
       Extra = @() }
    # absent = it inherits (core\modules_rules.h): every row reads on until the row it follows is off
    @{ Name = 'Modules'; Ini = 'EXE\FLvibed.ini [Modules]'; Source = 'core\flvibed.cpp'; Defaults = @(); Fixed = 'on'
       Extra = @() }
)
$typeNames = @{ Bool = 'bool'; Int = 'int'; Float = 'float'; Hex = 'id'; String = 'string'; Vec3 = 'x, y, z' }
$row = [regex]'\{"(?<name>[a-z_0-9]+)",\s*(?:settings::)?(?<type>Bool|Int|Float|Hex|String|Vec3),\s*&(?<ptr>[^,]+),\s*(?<min>[-0-9.ef]+|kNoMax),\s*(?<max>[-0-9.ef]+|kNoMax),\s*(?<help>(?:"(?:[^"\\]|\\.)*"\s*)+)\}'

function Default($field, [string[]]$files) {
    # an array element's row (`&g_opt.gyroJob[2]`): the initialiser's list `int gyroJob[3] = {0, 0, 3};` read at that place
    $index = -1
    if ($field -match '^(?<n>\w+)\[(?<i>\d+)\]$') { $field = $Matches['n']; $index = [int]$Matches['i'] }
    foreach ($f in $files) {
        $t = Get-Content (Join-Path $root $f) -Raw
        foreach ($m in [regex]::Matches($t, "(?m)(?:^|[\s,;{])$([regex]::Escape($field))(?:\[\d\])?\s*=\s*(?<v>\{[^}]*\}|[^,;/]+)")) {
            # not inside a string literal or a comment on its line (a log format "self hull=%.3f ..." in controller.cpp
            # was once read as hull_cue's default)
            $ls = $t.LastIndexOf("`n", [Math]::Max(0, $m.Index)) + 1
            $pre = $t.Substring($ls, $m.Index - $ls + 1) -replace '\\.', ''
            if ($pre.Contains('//') -or (($pre.ToCharArray() | Where-Object { $_ -eq '"' }).Count % 2) -eq 1) { continue }
            $v = $m.Groups['v'].Value.Trim() -replace '\{|\}', '' -replace '\s+', ' ' -replace '(\d)f\b', '$1' -replace '^"(.*)"$', '$1'
            if ($index -ge 0) { # (one element of the list; a list too short for the place is read as "?" like any default it cannot find)
                $items = @($v -split ',' | ForEach-Object { $_.Trim() })
                if ($index -ge $items.Count) { continue }
                return $items[$index]
            }
            return $v
        }
    }
    return '?'
}
function Range($min, $max, $type) {
    if ($type -eq 'Bool') { return '0 \| 1' }  # (escaped: a bare pipe split the table row)
    if ($min -eq '0' -and $max -eq '0') { return '-' }
    $hi = if ($max -eq 'kNoMax') { 'no cap' } else { $max }
    return "$min .. $hi"
}

# Where each setting is in the game (bundle 12 idea 3, 17 Nov 2026): the options page's rows from core\ui_meta.h (generated
# from docs\data\UI_SPEC.json; it holds each row's bus section and registry key): "TAB > SECTION > Label", "(Show all)" for a row
# the page shows only with Show all settings (tier Player / Advanced), else "file only" (set by hand in the ini). The page
# speaks labels, the files keys: this column joins them, and drift_check's settings-doc keeps it current with ui_meta.h.
$meta = Get-Content (Join-Path $root 'core\ui_meta.h') -Raw
$tabs = @([regex]::Matches($meta, '\{"(?<id>\w+)", "(?<label>[^"]+)", (?:"[^"]*"|nullptr), kSections_\w+, \d+\}') | ForEach-Object { $_ })
$secOf = @{}
foreach ($t in $tabs) {
    $st = [regex]::Match($meta, "(?ms)inline constexpr Section kSections_$($t.Groups['id'].Value)\[\] = \{(?<b>.*?)\};")
    $i = 0
    foreach ($s in [regex]::Matches($st.Groups['b'].Value, '\{"(?<label>[^"]*)", (?<rows>kRows_\w+), \d+')) {
        $secOf[$s.Groups['rows'].Value] = [pscustomobject]@{ tab = $t.Groups['label'].Value; tabIndex = [array]::IndexOf($tabs, $t); index = $i; label = $s.Groups['label'].Value }
        $i++
    }
}
$pageRows = @()
foreach ($a in [regex]::Matches($meta, '(?ms)^inline constexpr Row (?<name>kRows_\w+)\[\] = \{\r?\n(?<b>.*?)\r?\n\};')) {
    $sec = $secOf[$a.Groups['name'].Value]
    if (-not $sec) { throw "core\ui_meta.h: $($a.Groups['name'].Value) is in no tab's section table" }
    $n = 0
    foreach ($r in [regex]::Matches($a.Groups['b'].Value, '(?m)^\s*\{"(?<key>[^"]*)", "(?<sec>[^"]*)", (?:"(?<reg>[^"]*)"|nullptr), (?<kind>\w+), "(?<label>(?:[^"\\]|\\.)*)", (?:\w+), (?<count>\d+),.*?, (?<tier>Simple|Player|Advanced), (?:Live|Load|Restart),')) {
        $n++
        if (-not $r.Groups['reg'].Success) { continue } # a button or a preset row: no setting behind it
        $pageRows += [pscustomobject]@{ order = $sec.tabIndex * 10000 + $sec.index * 100 + $n; tab = $sec.tab; section = $sec.label
                                         label = $r.Groups['label'].Value -replace '\\"', '"'; ini = $r.Groups['sec'].Value; key = $r.Groups['reg'].Value
                                         showAll = $r.Groups['tier'].Value -ne 'Simple'
                                         # a picker with fewer than two words: off the page (core\ui\options_rules.h OffersChoice)
                                         oneChoice = $r.Groups['kind'].Value -eq 'Picker' -and [int]$r.Groups['count'].Value -lt 2 }
    }
}
if ($pageRows.Count -lt 50) { throw "core\ui_meta.h: only $($pageRows.Count) rows with a setting read (its row form changed? fix the pattern here)" }
$pageRows = @($pageRows | Sort-Object order)
function Place($ini, $key) {
    $at = @($pageRows | Where-Object { $_.ini -eq $ini -and $_.key -eq $key } | ForEach-Object {
        ((@($_.tab, $_.section, $_.label) | Where-Object { $_ }) -join ' > ') + $(if ($_.oneChoice) { ' (hidden while it has one choice)' } elseif ($_.showAll) { ' (Show all)' } else { '' }) })
    if ($at.Count) { return ($at -join '; ') -replace '\|', '\|' }
    return 'file only'
}

$sb = New-Object Text.StringBuilder
$null = $sb.AppendLine('# FLvibed settings reference')
$null = $sb.AppendLine('')
$null = $sb.AppendLine('**Generated by `tools\build\settings_table.ps1` from the code (`core\settings.h` registries): edit a row''s help there, then regenerate.**')
$null = $sb.AppendLine('`set <name> <value>` / `ap set` change a value live, `config save` writes the ini. The why of each default: `docs\design\autopilot_behaviour.md`,')
$null = $sb.AppendLine('`modules\subtitles\docs\DISPLAY_PLAN.md`, `modules\hud\docs\HUD_CUES.md`. A saved ini holds every key, defaults included: a default')
$null = $sb.AppendLine('changed after the last release needs a carry row (`core\settings.h` `Carry`; "Carried defaults" at the end) or a no-carry line with')
$null = $sb.AppendLine('its reason in `tests\unit\fixtures\settings_release_defaults.tsv` (the unit test `settings`).')
$total = 0
$carried = @()
$defaultsOut = @()
foreach ($m in $modules) {
    $src = Get-Content (Join-Path $root $m.Source) -Raw
    # the HUD's rows are macros at their places in the table (core\ui\hud_rows.h): read as if written there
    $hudRows = Get-Content (Join-Path $root 'core\ui\hud_rows.h') -Raw
    $src = [regex]::Replace($src, '(?m)^\s*(FLV_HUD_ROWS_\w+)\s*$', { param($k) ([regex]::Match($hudRows, "(?ms)^#define $($k.Groups[1].Value) \\\r?\n(.*?)(?=\r?\n\r?\n)").Groups[1].Value -replace '\\(\r?\n)', '$1') })
    # the shared rows too (core\ui\shared_rows.h): a macro per row, its argument the value's place
    $sharedRows = Get-Content (Join-Path $root 'core\ui\shared_rows.h') -Raw
    $src = [regex]::Replace($src, '(?m)^\s*FLV_ROW_(\w+)(?:\(([^)]*)\))?\s*$', {
        param($k)
        $d = [regex]::Match($sharedRows, "(?m)^#define FLV_ROW_$($k.Groups[1].Value)(?:\((?<p>\w+)\))? \\\r?\n(?<b>(?:.*\\\r?\n)*.*)")
        if (-not $d.Success) { throw "no row FLV_ROW_$($k.Groups[1].Value) in core\ui\shared_rows.h" }
        $b = $d.Groups['b'].Value -replace '\\(\r?\n)', '$1'
        if ($d.Groups['p'].Value) { $b = $b -replace "\b$($d.Groups['p'].Value)\b(?=\)?[.,])", $k.Groups[2].Value }
        $b })
    $rows = @()
    foreach ($x in $row.Matches($src)) {
        # adjacent literals joined as the compiler joins them: only the outer quotes (and the whitespace outside them)
        # go; a space inside a literal stays (a Trim per piece once ate "keyboard " + "and mouse" to "keyboardand")
        $help = (($x.Groups['help'].Value -split '"\s*"' | ForEach-Object { $_ -replace '^\s*"', '' -replace '"\s*$', '' }) -join '') -replace '\\\\', '\' -replace '\\"', '"'
        $field = ($x.Groups['ptr'].Value -split '\.|->|::')[-1].Trim()
        $rows += [pscustomobject]@{ name = $x.Groups['name'].Value; type = $typeNames[$x.Groups['type'].Value]
                                     range = Range $x.Groups['min'].Value $x.Groups['max'].Value $x.Groups['type'].Value
                                     default = $(if ($m.Fixed) { $m.Fixed } else { Default $field $m.Defaults }); help = $help }
    }
    foreach ($e in $m.Extra) { $rows += [pscustomobject]$e }
    $total += $rows.Count
    foreach ($r in $rows) { $defaultsOut += "$($m.Name)`t$($r.name)`t$($r.default)" }
    # the section's carry rows (core\settings.h Carry: {before revision, key, old default, read as}); [Controller]'s stand with
    # the shared rows (core\ui\shared_rows.h kCarry: every load of the section reads them)
    $carrySrc = if ($m.Name -eq 'Controller') { $src + "`n" + $sharedRows } else { $src }
    foreach ($t in [regex]::Matches($carrySrc, '(?s)settings::Carry\s+\w+\[\]\s*=\s*\{(?<b>.*?)\};')) {
        foreach ($c in [regex]::Matches($t.Groups['b'].Value, '\{\s*(?<rev>\d+)\s*,\s*"(?<key>[^"]*)"\s*,\s*"(?<old>[^"]*)"\s*,\s*"(?<new>[^"]*)"\s*\}')) {
            $carried += "| $($m.Name) | ``$($c.Groups['key'].Value)`` | $($c.Groups['rev'].Value) | $($c.Groups['old'].Value) | $($c.Groups['new'].Value) |"
        }
    }
    $null = $sb.AppendLine('')
    $null = $sb.AppendLine("## [$($m.Name)] - $($m.Ini) ($($rows.Count) keys; source ``$($m.Source)``)")
    $null = $sb.AppendLine('')
    $null = $sb.AppendLine('| Setting | Type | Range | Default | Where in the game | What it does |')
    $null = $sb.AppendLine('|---|---|---|---|---|---|')
    foreach ($r in $rows) {
        $h = $r.help -replace '\|', '\|'
        $null = $sb.AppendLine("| ``$($r.name)`` | $($r.type) | $($r.range -replace '(?<!\\)\|', '\|') | $($r.default) | $(Place $m.Name $r.name) | $h |")
    }
}
# the options page in its own order: what a row's label is called in the files
$null = $sb.AppendLine('')
$null = $sb.AppendLine("## The options page, row by row ($($pageRows.Count) rows with a setting; from ``core\ui_meta.h``)")
$null = $sb.AppendLine('')
$null = $sb.AppendLine('Options, FLVIBED: each tab''s rows in the page''s order, with the setting each one writes. "Show all" rows appear once')
$null = $sb.AppendLine('"Show all settings" (MORE tab) is on; a "one choice" row (a picker with a single word) stays off the page until it has a')
$null = $sb.AppendLine('second. Every other setting above is "file only": set by hand in its ini file.')
$null = $sb.AppendLine('')
$null = $sb.AppendLine('| Tab | Section | Row | Setting | Shown |')
$null = $sb.AppendLine('|---|---|---|---|---|')
foreach ($p in $pageRows) {
    $null = $sb.AppendLine("| $($p.tab) | $(if ($p.section) { $p.section } else { '-' }) | $($p.label -replace '\|', '\|') | ``$($p.key)`` [$($p.ini)] | $(if ($p.oneChoice) { 'hidden: one choice' } elseif ($p.showAll) { 'Show all' } else { 'always' }) |")
}
# the carried defaults (read from the sections' sources): the unit test `settings` reads this table
$null = $sb.AppendLine('')
$null = $sb.AppendLine('## Carried defaults')
$null = $sb.AppendLine('')
$null = $sb.AppendLine('A file whose `settings_rev` is below "Before revision" and that holds the old default for the setting reads it as the new one.')
$null = $sb.AppendLine('')
$null = $sb.AppendLine('| Section | Setting | Before revision | Old default | Read as |')
$null = $sb.AppendLine('|---|---|---|---|---|')
foreach ($c in $carried) { $null = $sb.AppendLine($c) }
$text = $sb.ToString().Replace("`r`n", "`n")
if ($ReleaseDefaults) {
    $fx = Join-Path $root 'tests\unit\fixtures\settings_release_defaults.tsv'
    $ver = [regex]::Match((Get-Content (Join-Path $root 'core\version.h') -Raw), '#define FLV_VERSION "(?<v>[^"]+)"').Groups['v'].Value
    $head = @("# The settings' defaults at the release $ver (tools\build\settings_table.ps1 -ReleaseDefaults; section, key, default as",
              '# docs\data\SETTINGS.md prints it). A saved ini holds every default, so a default changed after this release reaches no',
              '# player with a file unless a carry row says so (core\settings.h Carry). The unit test `settings` asks, for every',
              '# default that differs from this file, a carry row in SETTINGS.md "Carried defaults" (old = this default, read as =',
              '# the new one) or a line here: no-carry<TAB>section<TAB>key<TAB>new default<TAB>why the old value may stay.',
              '# Rewritten at each release, which drops the no-carry lines: the new defaults are then the baseline.')
    [IO.File]::WriteAllText($fx, ((@($head) + $defaultsOut) -join "`n") + "`n", (New-Object Text.UTF8Encoding $false))
    "wrote $fx ($($defaultsOut.Count) defaults, release $ver)"
}
if ($Check) {
    $old = if (Test-Path $Out) { (Get-Content $Out -Raw).Replace("`r`n", "`n") } else { '' }
    if ($old -eq $text) { "settings doc current ($total keys)"; exit 0 }
    "settings doc STALE: regenerate with tools\build\settings_table.ps1 ($total keys)"; exit 1
}
[IO.File]::WriteAllText($Out, $text, (New-Object Text.UTF8Encoding $false))
"wrote $Out ($total keys)"
