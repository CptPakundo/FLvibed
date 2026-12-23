# The HD Edition installer's options against FLvibed (audit 164_ bundle 15 idea 2, 17 Nov 2026). No game; seconds.
# The test install is ONE combination of the installer's options; players have others. This reads the installer's own option
# code (research\repos\freelancer-hd-edition-installer\mod_options.iss: every Process_* routine, its helpers followed with their
# arguments; never modified) and writes ..\docs\HDE_OPTIONS.tsv:
#   kind exe   one row per Freelancer.exe byte patch group (the routine + the condition it sits under): the bytes are written into
#              a COPY of the exe (scratch\hde_options\, never an install), the address check run on the copy (sigtool check:
#              right / wrong / unresolved of core\flexe.h), and every patched byte compared with the bytes each symbol stands on
#              (sigtool check --spans: the signature windows, a detour's first 10 bytes, a data symbol's global): `hits` names the
#              symbols a patch lands on, and whether on bytes the signature requires or only on its "??" wildcards (cut
#              that way on purpose: the address still resolves either way). Done for two exes: the test install's (HD Edition 0.7.1) and instance hde_upstream's
#              (the installer source's own version). `in_071` / `in_upstream`: the exe already holds those bytes (that install
#              was made with the option).
#   kind file  one row per option routine and file it renames, edits, copies, deletes or hex-edits (dacom.ini rows name the
#              plugins switched): `flvibed_reads` = the DLL sources (core\, modules\*\src\) that name the file (or plugin), by grep;
#              '-' = FLvibed never names it.
# Plus kind all: every exe patch of every routine at once (conflicting writes: the later routine's, as the installer runs them).
# Usage (PowerShell tool): tools\setup\hde_options.ps1 [-Installer <installer clone>] [-Print]     builds the sigtool when it is missing
# Exit 1 when a patch lands on bytes a signature requires or on a data symbol's global, or a patched copy loses an address
# (the table says which); 0 otherwise.
param([string]$Installer = '', [string]$Out = '', [switch]$Print)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
if (-not $Installer) { $Installer = Join-Path $root 'research\repos\freelancer-hd-edition-installer' }
if (-not $Out) { $Out = Join-Path $root 'docs\data\HDE_OPTIONS.tsv' }
$iss = Join-Path $Installer 'mod_options.iss'
if (-not (Test-Path -LiteralPath $iss)) { throw "no installer option code at $iss" }
$sig = Join-Path $root 'build\sigtool\sigtool.exe'
if (-not (Test-Path -LiteralPath $sig)) { & (Join-Path $PSScriptRoot '..\build\buildlock.ps1') sigtool | Select-Object -Last 1 }
if (-not (Test-Path -LiteralPath $sig)) { throw "no sigtool at $sig" }
$exes = [ordered]@{
    '071'      = Join-Path $root 'Install\Freelancer HD Edition\EXE\Freelancer.exe'
    'upstream' = Join-Path $root 'Install\instances\hde_upstream\Freelancer HD Edition\EXE\Freelancer.exe'
}
foreach ($k in @($exes.Keys)) { if (-not (Test-Path -LiteralPath $exes[$k])) { Write-Host "no $k exe at $($exes[$k]): its columns read 'no exe'"; $exes[$k] = $null } }
$scratch = Join-Path $(if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path (Split-Path $root -Parent) '.flvibed' }) 'work\hde_options'   # (the local state)
New-Item -ItemType Directory -Force $scratch | Out-Null
$instRev = "$(git -C $Installer log -1 --format='%h %cs' 2>$null)"

# ------------------------------------------------------------------ the option code, read as the installer runs it
# (Inno Setup Pascal: full-line and trailing // comments dropped outside strings; one entry per procedure / function)
function Strip-Comments([string]$line) {
    $q = $false
    for ($i = 0; $i -lt $line.Length - 1; $i++) {
        if ($line[$i] -eq "'") { $q = -not $q }
        elseif (-not $q -and $line[$i] -eq '/' -and $line[$i + 1] -eq '/') { return $line.Substring(0, $i) }
    }
    $line
}
$lines = @(Get-Content -LiteralPath $iss | ForEach-Object { Strip-Comments $_ })
$procs = [ordered]@{}
$cur = $null
foreach ($l in $lines) {
    $m = [regex]::Match($l, '^(?:procedure|function)\s+(\w+)\s*(?:\(([^)]*)\))?')
    if ($m.Success) {
        $params = @()
        if ($m.Groups[2].Value) {
            foreach ($grp in ($m.Groups[2].Value -split ';')) { $names = ($grp -split ':')[0]; $params += @($names -split ',' | ForEach-Object { $_.Trim() } | Where-Object { $_ }) }
        }
        $cur = [pscustomobject]@{ Name = $m.Groups[1].Value; Params = $params; Lines = [Collections.Generic.List[string]]::new() }
        $procs[$cur.Name] = $cur; continue
    }
    if ($cur) { $cur.Lines.Add($l) }
}
# the order Process_* run in (setup.iss), so "all" applies conflicting writes as the installer does
$order = @(Get-Content -LiteralPath (Join-Path $Installer 'setup.iss') | ForEach-Object { [regex]::Match($_, '^\s*(Process_\w+)\(\);').Groups[1].Value } | Where-Object { $_ })

# the calls named $name in $text: each its argument texts (top level commas; parentheses and quotes respected) and offset
function Get-Calls([string]$text, [string]$name) {
    $res = @()
    foreach ($m in [regex]::Matches($text, '\b' + [regex]::Escape($name) + '\s*\(')) {
        $i = $m.Index + $m.Length; $depth = 1; $q = $false; $av = @(); $buf = [Text.StringBuilder]::new()
        while ($i -lt $text.Length -and $depth -gt 0) {
            $c = $text[$i]
            if ($c -eq "'") { $q = -not $q }
            if (-not $q) {
                if ($c -eq '(') { $depth++ } elseif ($c -eq ')') { $depth--; if ($depth -eq 0) { break } }
                elseif ($c -eq ',' -and $depth -eq 1) { $av += $buf.ToString().Trim(); [void]$buf.Clear(); $i++; continue }
            }
            [void]$buf.Append($c); $i++
        }
        $av += $buf.ToString().Trim()
        $res += [pscustomobject]@{ Index = $m.Index; Args = $av }
    }
    $res
}
# a path / string expression: 'lit' + Var + ExpandConstant('...') + GetOptionsPath('X'); {app}\ dropped (paths are the install's)
function Resolve-Expr([string]$e, $vars) {
    $parts = @(); $q = $false; $buf = [Text.StringBuilder]::new(); $depth = 0
    foreach ($c in $e.ToCharArray()) {
        if ($c -eq "'") { $q = -not $q }
        if (-not $q) { if ($c -eq '(') { $depth++ } elseif ($c -eq ')') { $depth-- } elseif ($c -eq '+' -and $depth -eq 0) { $parts += $buf.ToString().Trim(); [void]$buf.Clear(); continue } }
        [void]$buf.Append($c)
    }
    $parts += $buf.ToString().Trim()
    $s = ''
    foreach ($p in $parts) {
        if ($p -match "^'(.*)'$") { $s += $Matches[1] }
        elseif ($p -match "^ExpandConstant\('(.*)'\)$") { $s += $Matches[1] }
        elseif ($p -match "^GetOptionsPath\('(\w+)'\)$") { $s += "{userdocs}\My Games\Freelancer\$($Matches[1]).ini" }
        elseif ($p -match '^\w+$' -and $vars.Contains($p)) { $s += $vars[$p] }
        elseif ($p -match '^#') { }
        else { $s += "<$p>" }
    }
    ($s -replace '^\{app\}\\', '' -replace '\{userdocs\}', 'Documents')
}
# the condition a line sits under: the nearest "if ... then" above it in the routine (an "else" passed on the way: "not (...)"),
# else the routine's own early exit ("if not X then exit")
function Get-Condition($lines, [int]$at) {
    $neg = $false; $guard = ''
    for ($k = $at; $k -ge 0; $k--) {
        $l = $lines[$k]
        if ($l -match '^\s*else\s*(begin)?\s*$') { $neg = $true; continue }
        $m = [regex]::Match($l, '^\s*(?:else\s+)?if\s+(.+?)\s+then\b(.*)$')
        if (-not $m.Success) { continue }
        $rest = $m.Groups[2].Value
        if ($m.Groups[1].Value -match 'WriteHexToFile') { continue }   # (the write's own success: not an option)
        $next = if ($k + 1 -lt $lines.Count) { $lines[$k + 1] } else { '' }
        $exitsBefore = $rest -match '^\s*begin\s*$' -and @($lines[($k + 1)..([Math]::Max($k + 1, $at - 1))] | Where-Object { $_ -match '^\s*exit\b' }).Count
        if ($rest -match '^\s*exit' -or ($rest -match '^\s*$' -and $next -match '^\s*exit\b') -or $exitsBefore) {
            # an early exit: the routine's own guard ("if not X then exit": the rest runs when X)
            $guard = ($m.Groups[1].Value.Trim() -replace '^not\s+', '' -replace '^\((.*)\)$', '$1'); continue
        }
        $c = $m.Groups[1].Value.Trim()
        $c = if ($neg) { "not ($c)" } else { $c }
        return $(if ($guard) { "$guard; $c" } else { $c })
    }
    if ($guard) { $guard } else { 'always' }
}
# every effect of one routine (and of the helpers it calls, with their arguments resolved), as rows
function Get-Effects([string]$name, $argVals, [string]$outerCond, [int]$depth) {
    $p = $procs[$name]; $vars = [ordered]@{}
    for ($i = 0; $i -lt $p.Params.Count; $i++) { if ($i -lt @($argVals).Count) { $vars[$p.Params[$i]] = $argVals[$i] } }
    $text = ($p.Lines -join "`n")
    $lineAt = { param($idx) ($text.Substring(0, $idx) -split "`n").Count - 1 }
    $effects = @()
    # assignments, in order (a later one overrides: the routines assign once)
    foreach ($l in $p.Lines) {
        $m = [regex]::Match($l, '^\s*(\w+)\s*:=\s*(.+?);?\s*$')
        if ($m.Success -and $m.Groups[2].Value -match "ExpandConstant|GetOptionsPath|^'|\+") { $vars[$m.Groups[1].Value] = Resolve-Expr $m.Groups[2].Value $vars }
    }
    $cond = { param($idx) $c = Get-Condition $p.Lines (& $lineAt $idx); if ($outerCond -and $outerCond -ne 'always') { if ($c -eq 'always') { $outerCond } else { "$outerCond; $c" } } else { $c } }
    foreach ($c in Get-Calls $text 'WriteHexToFile') {
        $f = Resolve-Expr $c.Args[0] $vars
        $off = if ($c.Args[1] -match '^\$([0-9A-Fa-f]+)$') { [Convert]::ToInt32($Matches[1], 16) } elseif ($vars.Contains($c.Args[1])) { $null } else { $null }
        if ($null -eq $off) { foreach ($l in $p.Lines) { $m = [regex]::Match($l, '^\s*' + [regex]::Escape($c.Args[1]) + '\s*:=\s*\$([0-9A-Fa-f]+)'); if ($m.Success) { $off = [Convert]::ToInt32($m.Groups[1].Value, 16) } } }
        $hex = if ($c.Args[2] -match "^'([0-9A-Fa-f]+)'$") { $Matches[1] } else { "<$($c.Args[2])>" }
        $effects += [pscustomobject]@{ Op = 'hex'; File = $f; Offset = $off; Hex = $hex; Cond = & $cond $c.Index; Detail = '' }
    }
    foreach ($c in Get-Calls $text 'FileReplaceString') {
        $f = Resolve-Expr $c.Args[0] $vars
        $dlls = @([regex]::Matches(($c.Args[1..($c.Args.Count - 1)] -join ' '), '[\w-]+\.dll') | ForEach-Object Value | Select-Object -Unique)
        $effects += [pscustomobject]@{ Op = 'edit'; File = $f; Offset = $null; Hex = ''; Cond = & $cond $c.Index; Detail = ($dlls -join ' ') }
    }
    $renames = @(Get-Calls $text 'RenameFileSafe' | ForEach-Object { [pscustomobject]@{ From = (Resolve-Expr $_.Args[0] $vars); To = (Resolve-Expr $_.Args[1] $vars); Index = $_.Index } })
    # a rename whose source is another rename's target is the original moved aside (A -> A_vanilla, then A_new -> A): the live
    # name the game reads afterwards is the other rename's target, so the aside copy is not listed
    $dests = @($renames | ForEach-Object { $_.To })
    foreach ($r in $renames) {
        if ($dests -contains $r.From) { continue }
        $aside = @($renames | Where-Object { $_.From -eq $r.To } | ForEach-Object { [IO.Path]::GetFileName($_.To) })[0]
        $effects += [pscustomobject]@{ Op = 'rename'; File = $r.To; Offset = $null; Hex = ''; Cond = & $cond $r.Index
                                       Detail = "from $([IO.Path]::GetFileName($r.From))" + $(if ($aside) { "; aside $aside" } else { '' }) }
    }
    foreach ($c in Get-Calls $text 'SetIniString') { $effects += [pscustomobject]@{ Op = 'edit'; File = (Resolve-Expr $c.Args[3] $vars); Offset = $null; Hex = ''; Cond = & $cond $c.Index; Detail = '' } }
    foreach ($c in Get-Calls $text 'CopyFile') { $effects += [pscustomobject]@{ Op = 'copy'; File = (Resolve-Expr $c.Args[1] $vars); Offset = $null; Hex = ''; Cond = & $cond $c.Index; Detail = '' } }
    foreach ($c in Get-Calls $text 'DeleteFile') { $effects += [pscustomobject]@{ Op = 'delete'; File = (Resolve-Expr $c.Args[0] $vars); Offset = $null; Hex = ''; Cond = & $cond $c.Index; Detail = '' } }
    if ($depth -lt 3) {
        foreach ($h in @($procs.Keys | Where-Object { $_ -notmatch '^Process_' -and $_ -ne 'GetOptionsPath' -and $_ -ne $name })) {
            foreach ($c in Get-Calls $text $h) {
                if ($text.Substring([Math]::Max(0, $c.Index - 10), [Math]::Min(10, $c.Index)) -match '(procedure|function)\s*$') { continue }
                $vals = @($c.Args | ForEach-Object { Resolve-Expr $_ $vars })
                $effects += @(Get-Effects $h $vals (& $cond $c.Index) ($depth + 1))
            }
        }
    }
    $effects
}

$effects = @()
foreach ($n in $order) { if ($procs.Contains($n)) { $effects += @(Get-Effects $n @() '' 0 | ForEach-Object { $_ | Add-Member -NotePropertyName Option -NotePropertyValue $n -PassThru }) } }

# ------------------------------------------------------------------ the exe patches against the address table
function Get-Sections([byte[]]$b) {
    $pe = [BitConverter]::ToInt32($b, 0x3C); $n = [BitConverter]::ToUInt16($b, $pe + 6); $opt = [BitConverter]::ToUInt16($b, $pe + 20)
    $base = [BitConverter]::ToUInt32($b, $pe + 24 + 28); $t = $pe + 24 + $opt
    $secs = for ($i = 0; $i -lt $n; $i++) { $o = $t + 40 * $i; [pscustomobject]@{ Va = [BitConverter]::ToUInt32($b, $o + 12); VSize = [BitConverter]::ToUInt32($b, $o + 8); Raw = [BitConverter]::ToUInt32($b, $o + 20); RawSize = [BitConverter]::ToUInt32($b, $o + 16) } }
    [pscustomobject]@{ Base = $base; Secs = $secs }
}
function To-Va($pe, [int]$off) { foreach ($s in $pe.Secs) { if ($off -ge $s.Raw -and $off -lt $s.Raw + $s.RawSize) { return $pe.Base + $s.Va + ($off - $s.Raw) } }; $null }
function Hex-Bytes([string]$h) { [byte[]]@(for ($i = 0; $i -lt $h.Length; $i += 2) { [Convert]::ToByte($h.Substring($i, 2), 16) }) }
function Sig-Count([string]$file) { $o = (& $sig check $file 2>&1 | Out-String); $m = [regex]::Match($o, 'expected addresses: (\d+) right, (\d+) wrong, (\d+) unresolved'); if ($m.Success) { "$($m.Groups[1].Value)/$($m.Groups[2].Value)/$($m.Groups[3].Value)" } else { 'no result' } }

$refExe = @($exes.Values | Where-Object { $_ })[0]
if (-not $refExe) { throw 'neither exe found' }
# (each span with its signature's bytes: "??" = any byte, so a patch there is one the signature was cut to allow - e.g.
# WindowedStyle's push imm32, the window style the display option writes and FLvibed reads on purpose - not a broken one)
$spans = @(& $sig check $refExe --spans | ForEach-Object {
    $m = [regex]::Match($_, '^SPAN (\S+) (sig|data) 0x([0-9A-F]+) (\d+)\s*(.*)$')
    if ($m.Success) { [pscustomobject]@{ Name = $m.Groups[1].Value; Kind = $m.Groups[2].Value; Va = [Convert]::ToInt64($m.Groups[3].Value, 16); Len = [int]$m.Groups[4].Value
                                         Sig = @($m.Groups[5].Value -split '\s+' | Where-Object { $_ }) } } })
if (-not $spans.Count) { throw 'sigtool printed no spans (an old sigtool? tools\build\buildlock.ps1 sigtool)' }
$bytes = @{}; $pes = @{}; $base = @{}
foreach ($k in $exes.Keys) { if ($exes[$k]) { $bytes[$k] = [IO.File]::ReadAllBytes($exes[$k]); $pes[$k] = Get-Sections $bytes[$k]; $base[$k] = Sig-Count $exes[$k] } }

$exeHex = @($effects | Where-Object { $_.Op -eq 'hex' -and [IO.Path]::GetFileName($_.File) -ieq 'Freelancer.exe' })
$rows = [Collections.Generic.List[object]]::new()
$bad = 0
function Test-Group([string]$label, [string]$when, $patches) {
    $pe = $pes[@($pes.Keys)[0]]
    $hits = @(); $where = @(); $script:literal = 0
    foreach ($x in $patches) {
        $len = if ($x.Hex -match '^[0-9A-Fa-f]+$') { $x.Hex.Length / 2 } else { 1 }
        $va = To-Va $pe $x.Offset
        $where += '0x{0:X6}={1} (VA {2})' -f $x.Offset, $x.Hex, $(if ($va) { '0x{0:X6}' -f $va } else { 'outside the image' })
        if ($va) {
            foreach ($s in @($spans | Where-Object { $va -lt $_.Va + $_.Len -and $_.Va -lt $va + $len })) {
                if ($s.Kind -eq 'data') { $hits += "$($s.Name) (the global it reads)"; $script:literal++; continue }
                $lit = $false
                for ($b = [Math]::Max($va, $s.Va); $b -lt [Math]::Min($va + $len, $s.Va + $s.Len); $b++) {
                    $i = [int]($b - $s.Va); if ($i -ge $s.Sig.Count -or $s.Sig[$i] -ne '??') { $lit = $true }
                }
                if ($lit) { $script:literal++ }
                $hits += "$($s.Name) ($(if ($lit) { 'signature bytes' } else { 'only its wildcard bytes' }))"
            }
        }
    }
    $r = [ordered]@{ kind = $label; option = $patches[0].Option; when = $when; target = 'EXE\Freelancer.exe'; change = ($where -join ', '); hits = $(if ($hits) { ($hits | Select-Object -Unique) -join ', ' } else { '-' }) }
    foreach ($k in $exes.Keys) {
        if (-not $exes[$k]) { $r["sigtool_$k"] = 'no exe'; $r["in_$k"] = 'no exe'; continue }
        $copy = [byte[]]$bytes[$k].Clone(); $already = $true
        foreach ($x in $patches) {
            if ($x.Hex -notmatch '^[0-9A-Fa-f]+$') { $already = $false; continue }
            $hb = Hex-Bytes $x.Hex
            for ($i = 0; $i -lt $hb.Length; $i++) { if ($copy[$x.Offset + $i] -ne $hb[$i]) { $already = $false }; $copy[$x.Offset + $i] = $hb[$i] }
        }
        $f = Join-Path $scratch ("{0}_{1}.exe" -f $k, ($label + '_' + $patches[0].Option + '_' + $rows.Count))
        [IO.File]::WriteAllBytes($f, $copy)
        $r["sigtool_$k"] = Sig-Count $f
        Remove-Item -LiteralPath $f
        $r["in_$k"] = if ($already) { 'yes' } else { 'no' }
    }
    $r.flvibed_reads = '-'
    $o = [pscustomobject]$r
    if ($script:literal -or @($exes.Keys | Where-Object { $exes[$_] -and $o."sigtool_$_" -ne $base[$_] }).Count) { $script:bad++ }
    $rows.Add($o)
}
foreach ($g in ($exeHex | Group-Object Option, Cond)) { Test-Group 'exe' $g.Group[0].Cond @($g.Group) }
if ($exeHex.Count) { Test-Group 'all' 'every exe patch of every option at once' @($exeHex | Where-Object { $_.Hex -match '^[0-9A-Fa-f]+$' }) ; $rows[$rows.Count - 1].option = '(all)' }

# ------------------------------------------------------------------ the files each option touches, and whether FLvibed names them
$src = @(Get-ChildItem -LiteralPath (Join-Path $root 'core') -Recurse -File -Include *.cpp, *.h) +
       @(Get-ChildItem -LiteralPath (Join-Path $root 'modules') -Recurse -File -Include *.cpp, *.h | Where-Object { $_.FullName -match '\\src\\' })
$texts = @{}; foreach ($f in $src) { $texts[$f.FullName.Substring($root.Length + 1)] = (Get-Content -LiteralPath $f.FullName -Raw).ToLowerInvariant() }
$readCache = @{}
function Get-Readers([string]$needle) {
    $n = $needle.ToLowerInvariant()
    if (-not $readCache.ContainsKey($n)) {
        $hit = @($texts.Keys | Where-Object { $texts[$_].Contains($n) } | Sort-Object)
        $readCache[$n] = if (-not $hit.Count) { '-' } elseif ($hit.Count -le 3) { $hit -join ' ' } else { (($hit | Select-Object -First 3) -join ' ') + " (+$($hit.Count - 3))" }
    }
    $readCache[$n]
}
foreach ($g in ($effects | Where-Object { -not ($_.Op -eq 'hex' -and [IO.Path]::GetFileName($_.File) -ieq 'Freelancer.exe') } | Group-Object Option, File)) {
    $e = $g.Group[0]; $leaf = [IO.Path]::GetFileName($e.File)
    # (the plugins an edit of dacom.ini / freelancer.ini switches: the DLL names in its replace strings)
    $dlls = @($g.Group | Where-Object { $_.Op -eq 'edit' } | ForEach-Object { $_.Detail -split ' ' } | Where-Object { $_ -match '\.dll$' } | ForEach-Object { $_.TrimStart(';') } | Select-Object -Unique)
    # (a folder's bare name - OBJECTS, ICONS - is a common word: searched with its parent folder, as a C string spells it)
    $leafReads = if ($leaf -match '\.') { Get-Readers $leaf } else {
        $par = [IO.Path]::GetFileName([IO.Path]::GetDirectoryName($e.File))
        $a = Get-Readers "$par\\$leaf"; $b = Get-Readers "$par/$leaf"; if ($a -ne '-') { $a } else { $b }
    }
    $reads = @("$leaf`: $leafReads") + @($dlls | ForEach-Object { "$_`: $(Get-Readers $_)" })
    $hexes = @($g.Group | Where-Object { $_.Op -eq 'hex' })
    $r = [ordered]@{
        kind = 'file'; option = $e.Option; when = (@($g.Group.Cond | Select-Object -Unique) -join ' | '); target = $e.File
        change = ((@($g.Group.Op | Select-Object -Unique) -join '+') + $(if ($dlls) { ' (plugins ' + ($dlls -join ' ') + ')' } else { '' }) +
                  $(if ($hexes) { ' ' + (@($hexes | ForEach-Object { '0x{0:X}={1}' -f $_.Offset, $_.Hex }) -join ', ') } else { '' }) +
                  $(@($g.Group | Where-Object { $_.Op -eq 'rename' } | ForEach-Object { " ($($_.Detail))" } | Select-Object -Unique) -join ''))
        hits = '-'; sigtool_071 = '-'; in_071 = '-'; sigtool_upstream = '-'; in_upstream = '-'; flvibed_reads = ($reads -join '; ')
    }
    # a rename's state in each install: done when the original's aside copy (<name>_vanilla...) exists, or for a rename with no
    # aside (one file activated: d3d8_dxwrapper.dll -> d3d8.dll) when its source is gone and the live name exists (the installer
    # renames, never copies); edits and hex edits of other files are not read back here
    $ren = @($g.Group | Where-Object { $_.Op -eq 'rename' })
    if ($ren.Count -eq 1) {
        $m = [regex]::Match($ren[0].Detail, '^from ([^;]+)(?:; aside (.+))?$')
        foreach ($k in $exes.Keys) {
            if (-not $exes[$k]) { $r["in_$k"] = 'no exe'; continue }
            $inst = Split-Path (Split-Path $exes[$k] -Parent) -Parent
            $dir = Split-Path (Join-Path $inst $e.File) -Parent
            $r["in_$k"] = if ($m.Groups[2].Success) { if (Test-Path -LiteralPath (Join-Path $dir $m.Groups[2].Value)) { 'yes' } else { 'no' } }
                          elseif (-not (Test-Path -LiteralPath (Join-Path $dir $m.Groups[1].Value)) -and (Test-Path -LiteralPath (Join-Path $inst $e.File))) { 'yes' } else { 'no' }
        }
    }
    $rows.Add([pscustomobject]$r)
}

$head = "# generated by tools\setup\hde_options.ps1 on $(Get-Date -Format yyyy-MM-dd) from the installer source $instRev (mod_options.iss); sigtool base = right/wrong/unresolved of the unpatched exe: 071 $($base['071']), upstream $($base['upstream']); hits = core\flexe.h symbols whose bytes a patch lands on; flvibed_reads = DLL sources naming the file"
$cols = 'kind', 'option', 'when', 'target', 'change', 'hits', 'sigtool_071', 'in_071', 'sigtool_upstream', 'in_upstream', 'flvibed_reads'
$tsv = @($head, ($cols -join "`t")) + @($rows | ForEach-Object { $r = $_; ($cols | ForEach-Object { "$($r.$_)" -replace "[`t`r`n]", ' ' }) -join "`t" })
[IO.File]::WriteAllLines($Out, $tsv)
if ($Print) { $rows | Where-Object { $_.kind -ne 'file' } | Format-Table option, when, change, hits, sigtool_071, in_071, sigtool_upstream, in_upstream -AutoSize -Wrap | Out-String -Width 250 }
$exeRows = @($rows | Where-Object { $_.kind -eq 'exe' })
$read = @($rows | Where-Object { $_.kind -eq 'file' -and ($_.flvibed_reads -split '; ' | Where-Object { $_ -notmatch ': -$' }).Count })
"$Out : $($exeRows.Count) exe patch groups ($bad on a symbol's required bytes or losing an address), $(@($rows | Where-Object kind -eq 'file').Count) option file rows ($($read.Count) name a file or plugin FLvibed's sources name)"
if ($bad) { exit 1 }
