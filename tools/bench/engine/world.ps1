# Route 1's world (plan 3 unit R1-2, variant A; the maintainer, 5 Dec 2026: "This is route 1: The bench makes full use of an existing
# game install."): the ONE path by which the bench runs the install's own Freelancer.exe as a world - hidden, silent, held and
# stepped by flbench, never played at 1x. Run only by `flbench world` (build\bench\flbench.exe, tools\bench\world.cpp): the no-games
# check (tools\test\nogames.ps1, purpose route1_world) and this script's own parent check both refuse a run by hand.
#
#   world.ps1 -Op make  -Instance <n> -Worlds <N> [-Dev] deploy the checkout's release build to instance <n> (no start), then make or
#                                                         refresh worlds w<n>_0 .. w<n>_<N-1> (each worlds\<name>\ of world_root.ps1's folder);
#                                                         -Dev: the dev build (FLvibed.dll + FLvibedLogic.dll: the logic, HUD 2 with
#                                                         it, reloads in the running world, world.cpp `hot`)
#   world.ps1 -Op start -World <name> -BenchPid <pid> [-Render 0|1] [-NullDevice] [-Sound 0|1]
#                                                         start that world (prints "world <name> pid <p>"); bound to flbench's process;
#                                                         -Early 0: FLvibed.dll last in its dacom.ini alone, not first too;
#                                                         -TestMod 1: build\mptest\flmptest.dll loaded as one more mod's plug-in;
#                                                         -Picks "renderer:plain,filter:8": HD Edition's choices picked ('-': none);
#                                                         -NullDevice (render 0 only): Direct3D 8's device is core\host\nulldev.cpp's (no
#                                                         GPU work); -Sound 0: SoundStreamer and SoundManager left out of its dacom.ini
#   world.ps1 -Op check -World <name>                     the world's writes: DATA (hard links into the instance) unchanged, every
#                                                         file written lies in the world's SAVE\ or EXE\, nothing in the user's
#                                                         My Games\Freelancer; prints "check <name> ok" or "check <name> FAILED: ..."
#   world.ps1 -Op e1 -Instance <n> -BenchPid <pid> -Out <dir> [-Render 0|1]
#                                                         the stored E1 docked walk (e1_walk.ps1) on instance <n> through this path
#
# A world's folder (made once, refreshed at each make): DATA\ hard links into the instance's (5.4 GB: never copied; the listing at
# make is compared at check, a changed file fails the world; DATA\FONTS\ copied, not linked: a loaded font holds its file, and every
# copy of the install links the same one), DLLS\ and EXE\ copies (the deployed FLvibed.dll with them), SAVE\ a copy.
# Its freelancer.ini starts no movie ([Startup] movie_file lines commented out). The game's registry writes are answered in the
# process and recorded in <world>\registry_writes.txt (core\host\engine.cpp, FLVIBED_WORLD_DIR). The engine's variables: FLVIBED_TEST,
# FLVIBED_BACKGROUND (silent), FLVIBED_ENGINE (hidden, held), FLVIBED_ENGINE_PARENT (flbench: it ends, the world ends),
# FLVIBED_INSTANCE (the world's name: its debug channels), FLVIBED_ENGINE_RENDER (0: no draws, clears, presents).
#   world.ps1 -Op make -Instance <n> -Worlds <N> -Install <name> -First <k>
#                                                         worlds w<n>_<k> .. from a prepared install ($prepared below: hde08, the
#                                                         default, hde_upstream, vanilla11; `instance`: the instance's own install;
#                                                         never written: copied and linked as above), the
#                                                         checkout's build as deployed to instance <n> over its EXE (-Dev: the dev
#                                                         build), each save and each FLvibed setting of <n>'s it has none of; the
#                                                         world's install.txt names it (start reads it)
param([Parameter(Mandatory)][ValidateSet('make', 'start', 'check', 'e1')][string]$Op, [string]$Instance = '', [int]$Worlds = 1,
      [string]$World = '', [int]$BenchPid = 0, [ValidateSet(0, 1)][int]$Render = 0, [ValidateSet(0, 1)][int]$Sound = 1,
      [switch]$NullDevice, [string]$Out = '', [switch]$Dev, [string]$Size = '', [string]$Modules = '', [string]$SetValues = '',
      [string]$Install = '', [int]$First = 0, [ValidateSet(0, 1)][int]$Early = 1, [ValidateSet(0, 1)][int]$TestMod = 0,[ValidatePattern('^(-|[a-z0-9_:,]*)$')][string]$Picks = '')
# the prepared installs a world may be made from (Install\instances\<name>: HD Edition 0.8, its upstream build of 3 Dec, the original 1.1,
# Frontierspace: the one modded install 0.5.0 is tried with)
$prepared = 'hde08', 'hde_upstream', 'vanilla11', 'frontierspace'
# nothing asked: HD Edition 0.8 (OW:2313); -Install instance: the numbered instance's own install, as worlds were made before 19 Dec 2026
if (-not $Install) { $Install = 'hde08' } elseif ($Install -ceq 'instance') { $Install = '' }
if ($Install -and $prepared -cnotcontains $Install) { throw "-Install ${Install}: not one of instance, $($prepared -join ', ')" }
if ($Size -and $Size -notmatch '^\d{3,4}x\d{3,4}$') { throw "-Size <w>x<h>, got '$Size'" }
# -Modules (start only): the world's FLvibed.ini [Modules] lines, '|'-joined ("subtitles = 1|controller = 1|hud = 1"); -SetValues: start
# values over the instance's FLController.ini ("hud_style=0,..."), as deploy.ps1 -Set. Both: a net's restart (tools\bench\world.cpp Restart, asked by flworld.ps1 Restart-FLWorld)
if ($Modules -and $Modules -notmatch '^[a-z]+ = \d+(\|[a-z]+ = \d+)*$') { throw "-Modules 'name = n|...', got '$Modules'" }
if ($SetValues -and $SetValues -notmatch '^\w+=[^,=]+(,\w+=[^,=]+)*$') { throw "-SetValues 'key=value,...', got '$SetValues'" }
if ($NullDevice -and $Render) { throw 'a null device draws nothing: -NullDevice only with -Render 0' }
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
. (Join-Path $PSScriptRoot 'world_root.ps1')
$worldRoot = Join-Path (Get-FLScratchRoot $repo) 'worlds'

# Run by this checkout's flbench only (fails closed: no process list, another parent, a reused id)
function Assert-FromBench {
    $me = Get-CimInstance Win32_Process -Filter "ProcessId = $PID" -ErrorAction Stop
    $par = Get-CimInstance Win32_Process -Filter "ProcessId = $($me.ParentProcessId)" -ErrorAction Stop
    $want = Join-Path $repo 'build\bench\flbench.exe'
    if (-not $par -or -not $par.ExecutablePath -or [IO.Path]::GetFullPath($par.ExecutablePath) -ine $want -or $par.CreationDate -gt $me.CreationDate) {
        throw "REFUSED: world.ps1 runs only under $want (flbench world); its parent is $(if ($par) { $par.ExecutablePath } else { 'gone' })"
    }
    if ($BenchPid -and $par.ProcessId -ne $BenchPid) { throw "REFUSED: -BenchPid $BenchPid is not the parent flbench ($($par.ProcessId))" }
}
. (Join-Path $repo 'tools\test\nogames.ps1')
# the start's no-games check first (the selftest's dry run ends here), then the parent check for every operation
if ($Op -in 'start', 'e1') { Assert-FLGamesAllowed "tools\bench\engine\world.ps1 -Op $Op$(if ($World) { " -World $World" })$(if ($Instance) { " -Instance $Instance" }) (route 1 world)" }
Assert-FromBench
Add-Type -Path (Join-Path $PSScriptRoot 'world_host.cs')

function Get-WorldDir([string]$name) {
    if ($name -cnotmatch '^w\d{1,2}_\d{1,2}$') { throw "not a world name: '$name' (w<instance>_<k>)" }
    Join-Path $worldRoot $name
}
function Get-InstanceDir([string]$n) {
    if ($n -notmatch '^\d{1,2}$' -or [int]$n -lt 4 -or @(6, 7, 22) -contains [int]$n -or ([int]$n -ge 41 -and [int]$n -le 44)) { throw "instance '$n': a lane's numbered test instance only" }
    Join-Path $repo "Install\instances\$n\Freelancer HD Edition"
}

switch ($Op) {
    'make' {
        $src = Get-InstanceDir $Instance
        $inst = $src   # (the deployed instance: the release's files come from its EXE)
        if ($Install) { $src = Join-Path $repo "Install\instances\$Install\Freelancer HD Edition" }
        if ($First -lt 0 -or $First + $Worlds -gt 64) { throw "-First $First -Worlds ${Worlds}: worlds 0..63 only" }
        if (@(Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($worldRoot, [StringComparison]::OrdinalIgnoreCase) }).Count) { throw 'a world runs: make refreshes no running world' }
        # (deploy makes a numbered instance's mirror on its first use: the world tool's own instance, tools\bench\world_mcp.js)
        $dep = & (Join-Path $repo 'tools\test\deploy.ps1') -Release:(-not $Dev) -NoBuild -NoStart -Instance $Instance 2>&1 | ForEach-Object { "$_" }
        "deploy ($(if ($Dev) { 'dev' } else { 'release' })): $(($dep | Select-Object -Last 1))"
        if (-not (Test-Path -LiteralPath (Join-Path $src 'EXE\Freelancer.exe'))) { throw "no install at $src (deploy: $($dep -join ' | '))" }
        for ($k = $First; $k -lt $First + $Worlds; $k++) {
            $name = "w${Instance}_$k"
            $wd = Join-Path (Get-WorldDir $name) 'Freelancer HD Edition'
            $t = [Diagnostics.Stopwatch]::StartNew()
            New-Item -ItemType Directory -Force $wd | Out-Null
            # made from another install before: its DATA goes first, or the two would mix (LinkTree only adds; links, so the install keeps its files)
            $named = Join-Path (Get-WorldDir $name) 'install.txt'
            $was = if (Test-Path -LiteralPath $named) { [IO.File]::ReadAllText($named).Trim() } else { '' }
            if ($was -cne $Install -and (Test-Path -LiteralPath (Join-Path $wd 'DATA'))) { [IO.Directory]::Delete((Join-Path $wd 'DATA'), $true) }
            foreach ($d in 'EXE', 'DLLS', 'SAVE') {
                $null = & robocopy (Join-Path $src $d) (Join-Path $wd $d) /MIR /COPY:DAT /DCOPY:T /XJ /R:2 /W:1 /MT:8 /NFL /NDL /NJH /NJS /NP /XD (Join-Path $src 'EXE\logs')
                if ($LASTEXITCODE -ge 8) { throw "robocopy $d to $wd failed (exit $LASTEXITCODE)" }
            }
            $sp = Join-Path $wd 'SAVE\Accts\SinglePlayer'
            if ($Install) {
                # another install: this checkout's build as deploy put it in the instance (the DLL, the dev build's logic, its stamp, its
                # ini, its data files; a release world holds no logic DLL: world.cpp IsDevWorld)
                $ie = Join-Path $inst 'EXE'; $we = Join-Path $wd 'EXE'
                foreach ($f in @('FLvibed.dll', 'FLvibed.build.txt', 'FLvibed.ini') + $(if ($Dev) { 'FLvibedLogic.dll' })) { [IO.File]::Copy((Join-Path $ie $f), (Join-Path $we $f), $true) }
                if (-not $Dev) { [IO.File]::Delete((Join-Path $we 'FLvibedLogic.dll')) }
                foreach ($f in 'FLController.ini', 'FLSubtitles.ini') { if (-not (Test-Path -LiteralPath (Join-Path $we $f)) -and (Test-Path -LiteralPath (Join-Path $ie $f))) { [IO.File]::Copy((Join-Path $ie $f), (Join-Path $we $f)) } }
                foreach ($d in 'FLvibed', 'FLSubtitles') {
                    $null = & robocopy (Join-Path $ie $d) (Join-Path $we $d) /MIR /COPY:DAT /R:2 /W:1 /NFL /NDL /NJH /NJS /NP
                    if ($LASTEXITCODE -ge 8) { throw "robocopy $d to $we failed (exit $LASTEXITCODE)" }
                }
                if (-not ([IO.File]::ReadAllText((Join-Path $we 'dacom.ini')) -match '(?mi)^\s*FLvibed\.dll\b')) { throw "$Install's dacom.ini does not load FLvibed.dll: not made" }
                foreach ($f in [IO.Directory]::GetFiles((Join-Path $inst 'SAVE\Accts\SinglePlayer'), '*.fl')) {
                    $to = Join-Path $sp ([IO.Path]::GetFileName($f))
                    if (-not (Test-Path -LiteralPath $to)) { [IO.File]::Copy($f, $to) }
                }
                [IO.File]::WriteAllText($named, $Install)
            } elseif (Test-Path -LiteralPath $named) { [IO.File]::Delete($named) }
            # SaveC7BP: SaveC701 at rank 10 (tests\game\final_buy.ps1's derived save: the ship dealer sells it a ship)
            $tx = [regex]::Replace([IO.File]::ReadAllText((Join-Path $sp 'SaveC701.fl')), '(?m)^rank = \d+', 'rank = 10')
            [IO.File]::WriteAllText((Join-Path $sp 'SaveC7BP.fl'), $tx, [Text.Encoding]::ASCII)
            $links = [WorldHost]::LinkTree((Join-Path $src 'DATA'), (Join-Path $wd 'DATA'), 'FONTS')
            # no movie at the start (the game's own [Startup] list, commented out)
            $ini = Join-Path $wd 'EXE\freelancer.ini'
            $tx = [IO.File]::ReadAllText($ini)
            $tx = [regex]::Replace($tx, '(?m)^(\s*movie_file\s*=)', ';$1')
            [IO.File]::WriteAllText($ini, $tx, [Text.Encoding]::ASCII)
            # FLvibed writes its own files into EXE\ (logs, the ini); the user data stays in SAVE\ (flplusplus save_in_directory)
            $pp = Join-Path $wd 'EXE\flplusplus.ini'
            if (-not ((Get-Content -LiteralPath $pp -Raw) -match '(?m)^\s*save_in_directory\s*=\s*true')) { throw "$pp does not save in the game folder: the world would write the user's My Games" }
            [IO.File]::WriteAllLines((Join-Path (Get-WorldDir $name) 'data_list.txt'), [WorldHost]::List((Join-Path $wd 'DATA')))
            Remove-Item -LiteralPath (Join-Path (Get-WorldDir $name) 'registry_writes.txt') -ErrorAction SilentlyContinue
            "world $name made in $([math]::Round($t.Elapsed.TotalSeconds, 1)) s: $wd (DATA links new $links)$(if ($Install) { " from $Install" })"
        }
    }
    'start' {
        $wdir = Get-WorldDir $World
        $wd = Join-Path $wdir 'Freelancer HD Edition'
        $exe = Join-Path $wd 'EXE\Freelancer.exe'
        if (-not (Test-Path -LiteralPath $exe)) { throw "world $World is not made (flbench world make)" }
        if (@(Get-Process Freelancer -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path -ieq $exe }).Count) { throw "world $World runs already" }
        # the sound libraries (R1-3): the world's dacom.ini from the instance's, SoundStreamer / SoundManager left out of [Libraries]
        # and [System] with -Sound 0 (DALib's Sound and Streamer then stay null, as on a PC with no sound device)
        $src = Get-InstanceDir ($World -replace '^w(\d+)_\d+$', '$1')
        $inst = $src
        $named = Join-Path $wdir 'install.txt'
        if (Test-Path -LiteralPath $named) {
            $n = [IO.File]::ReadAllText($named).Trim()
            if ($prepared -cnotcontains $n) { throw "world $World names an install not admitted: '$n'" }
            $src = Join-Path $repo "Install\instances\$n\Freelancer HD Edition"
        }
        # FLvibed's own settings: the prepared install's when it has them, else the instance's (hde08 holds none of FLvibed's files)
        function Get-OwnIni([string]$f) { foreach ($d in $src, $inst) { $p = Join-Path $d "EXE\$f"; if (Test-Path -LiteralPath $p) { return $p } } }
        $dacom = [IO.File]::ReadAllText((Join-Path $src 'EXE\dacom.ini'))
        if (-not $Sound) {
            $n = [regex]::Matches($dacom, '(?mi)^\s*(SoundStreamer|SoundManager)(\.dll)?\s*(;.*)?$').Count
            if ($n -ne 4) { throw "the instance's dacom.ini lists the sound libraries $n time(s), not 4 ([Libraries] and [System]): left as it is, not started" }
            $dacom = [regex]::Replace($dacom, '(?mi)^(\s*(SoundStreamer|SoundManager)(\.dll)?\s*(;.*)?)$', ';$1')
        }
        # FLvibed's line first in [Libraries] too, as its setup writes it (the early stage, core\host\early.h); -Early 0: the last line alone
        # (the install's own first line out before it: a deployed instance has both, deploy.ps1)
        $dacom = [regex]::Replace($dacom, '(?mi)^([ \t]*\[Libraries\][^\r\n]*\r?\n)(?:[ \t]*FLvibed\.dll[ \t]*\r?\n)+', '$1')
        if ($Early) {
            $head = [regex]::Match($dacom, '(?mi)^[ \t]*\[Libraries\][^\r\n]*\r?\n')
            if (-not $head.Success) { throw "no [Libraries] in $src\EXE\dacom.ini" }
            $dacom = $dacom.Insert($head.Index + $head.Length, "FLvibed.dll`r`n")
        }
        # the test DLL as one more mod's plug-in, before FLvibed's last line (-TestMod 1); without it the world loads none, whatever its install lists
        $dacom = [regex]::Replace($dacom, '(?mi)^[ \t]*flmptest\.dll[^\r\n]*\r?\n', '')
        if ($TestMod) {
            $dll = Join-Path $repo 'build\mptest\flmptest.dll'
            if (-not (Test-Path -LiteralPath $dll)) { throw "no $dll (tools\build\buildlock.ps1 mptest)" }
            [IO.File]::Copy($dll, (Join-Path $wd 'EXE\flmptest.dll'), $true)
            $last = [regex]::Matches($dacom, '(?mi)^[ \t]*FLvibed\.dll\b')
            if (-not $last.Count) { throw 'no FLvibed.dll line in the dacom.ini: the test DLL has no place' }
            $dacom = $dacom.Insert($last[$last.Count - 1].Index, "flmptest.dll`r`n")
        }
        [IO.File]::WriteAllText((Join-Path $wd 'EXE\dacom.ini'), $dacom, [Text.Encoding]::ASCII)
        # HD Edition's choices as a player picked them (core\host\chosen.cpp reads the file); '-': none; not given: as the world has them
        if ($Picks) {
            $file = Join-Path $wd 'EXE\FLvibed\choices.ini'
            if ($Picks -eq '-') { if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file -Force } }
            else { [IO.File]::WriteAllText($file, "[Choices]`r`n" + ((($Picks -split ',') -replace ':', '=') -join "`r`n") + "`r`n") }
        }
        # the display size: the world's own PerfOptions.ini (a copy, never the instance's), read by the game at its start: -Size, else
        # the instance's file again (a start with a size leaves it in the world's copy; the next start without one is the instance's size)
        $perf = Join-Path $wd 'SAVE\PerfOptions.ini'
        if ($Size) {
            . (Join-Path $repo 'tools\test\fldata.ps1')   # (Set-FLPerfSizeText)
            $new = Set-FLPerfSizeText ([IO.File]::ReadAllText($perf)) ($Size -split 'x')[0] ($Size -split 'x')[1]
            if ($null -eq $new) { throw "no [Display] size in $perf" }
            [IO.File]::WriteAllText($perf, $new)
        } elseif (Test-Path -LiteralPath (Join-Path $src 'SAVE\PerfOptions.ini')) {
            Copy-Item -LiteralPath (Join-Path $src 'SAVE\PerfOptions.ini') -Destination $perf -Force
        }
        # the module set (-Modules): the world's FLvibed.ini [Modules] block, the rest of the file as it is
        if ($Modules) {
            $ini = Join-Path $wd 'EXE\FLvibed.ini'
            $text = [IO.File]::ReadAllText($ini)
            $block = "[Modules]`r`n" + (($Modules -split '\|') -join "`r`n") + "`r`n"
            $m = [regex]::Match($text, '(?s)\[Modules\]\r?\n.*?(?=\r?\n\[|$)')
            if (-not $m.Success) { throw "no [Modules] in $ini" }
            $text = $text.Substring(0, $m.Index) + $block.TrimEnd() + $text.Substring($m.Index + $m.Length)
            [IO.File]::WriteAllText($ini, $text)
        } else {
            # (no -Modules: the instance's file again, as make deployed it; a restart's set stays with that restart only)
            Copy-Item -LiteralPath (Get-OwnIni 'FLvibed.ini') -Destination (Join-Path $wd 'EXE\FLvibed.ini') -Force
        }
        # the first-start card counts as seen, as deploy.ps1 writes it: a prepared install's own file may be older and would stall the world on it
        $ini = Join-Path $wd 'EXE\FLvibed.ini'
        [IO.File]::WriteAllText($ini, [regex]::Replace([IO.File]::ReadAllText($ini), '(?m)^([ \t]*first_card[ \t]*=)[ \t]*[01]\b', '$1 2'))
        # the controller's start values: the instance's FLController.ini again, then -SetValues over it in [Controller] (deploy.ps1 -Set's rule)
        $fc = Join-Path $wd 'EXE\FLController.ini'
        if ($own = Get-OwnIni 'FLController.ini') { Copy-Item -LiteralPath $own -Destination $fc -Force }
        # a world never fetches a font: hud_font_source 1 (the installs and the PC, no download; not 0, which a file below settings_rev 1
        # reads as 3) unless -SetValues names a level (the product's default is 3, OW 18 Dec 2026; deploy.ps1 pins the instance's file
        # the same way, this covers the prepared installs too)
        $sv = if ($SetValues -match '(^|,)hud_font_source=') { $SetValues } else { 'hud_font_source=1' + $(if ($SetValues) { ",$SetValues" } else { '' }) }
        if ($sv) {
            $text = if (Test-Path -LiteralPath $fc) { [IO.File]::ReadAllText($fc) } else { '' }
            if ($text -notmatch '(?m)^\[Controller\][ \t]*(?=\r*$)') { $text = $text.TrimEnd() + $(if ($text.Trim()) { "`r`n" } else { '' }) + "[Controller]`r`n" }
            foreach ($kv in ($sv -split ',')) {
                $k, $v = $kv -split '=', 2; $line = "$($k.Trim()) = $($v.Trim())"
                $rx = "(?m)^[ \t]*$([regex]::Escape($k.Trim()))[ \t]*=[^\r\n]*"
                $head = [regex]::Match($text, '(?m)^\[Controller\][ \t]*(?=\r*$)') # (its line end stays the rest's: deploy.ps1 Pin-IniKey)
                $rest = $text.Substring($head.Index + $head.Length); $next = [regex]::Match($rest, '(?m)^\[')
                $body = if ($next.Success) { $rest.Substring(0, $next.Index) } else { $rest }
                $body = if ($body -match $rx) { $body -ireplace $rx, $line.Replace('$', '$$') } else { "`r`n$line" + $body }
                $text = $text.Substring(0, $head.Index + $head.Length) + $body + $(if ($next.Success) { $rest.Substring($next.Index) } else { '' })
            }
            [IO.File]::WriteAllText($fc, $text)
        }
        # the start as made (flworld.ps1's restart starts the world the same way, the size, modules and values it asks over it)
        [IO.File]::WriteAllText((Join-Path $wdir 'start.json'), (@{ BenchPid = $BenchPid; Render = $Render; Sound = $Sound; NullDevice = [bool]$NullDevice; Size = $Size; Modules = $Modules; SetValues = $SetValues } | ConvertTo-Json -Compress))
        [IO.File]::WriteAllLines((Join-Path $wdir 'before_list.txt'), [WorldHost]::List($wd))
        $vars = @{ FLVIBED_TEST = '1'; FLVIBED_BACKGROUND = '1'; FLVIBED_ENGINE = '1'; FLVIBED_ENGINE_PARENT = "$BenchPid"; FLVIBED_INSTANCE = $World
                   FLVIBED_WORLD_DIR = $wdir; FLVIBED_ENGINE_RENDER = "$Render"; FLVIBED_ENGINE_NULLDEV = "$(if ($NullDevice) { 1 } else { 0 })" }
        foreach ($v in $vars.Keys) { Set-Item "Env:$v" $vars[$v] }
        try { $p = [WorldHost]::Start($exe, (Join-Path $wd 'EXE'), $env:FLBENCH_WORLD_JOB) }
        finally { foreach ($v in $vars.Keys) { Remove-Item "Env:$v" -ErrorAction SilentlyContinue } }
        "world $World pid $p (device $(if ($NullDevice) { 'null' } else { 'real' }), sound $(if ($Sound) { 'loaded' } else { 'not loaded' }))"
    }
    'check' {
        $wdir = Get-WorldDir $World
        $wd = Join-Path $wdir 'Freelancer HD Edition'
        $bad = [Collections.Generic.List[string]]::new()
        $now = [WorldHost]::List((Join-Path $wd 'DATA'))
        $was = [IO.File]::ReadAllLines((Join-Path $wdir 'data_list.txt'))
        if (($now -join "`n") -ne ($was -join "`n")) { $bad.Add("DATA changed ($(@(Compare-Object $was $now).Count) lines differ)") }
        $before = @{}; foreach ($l in [IO.File]::ReadAllLines((Join-Path $wdir 'before_list.txt'))) { $before[$l.Split("`t")[0]] = $l }
        $written = @(foreach ($l in [WorldHost]::List($wd)) { $f = $l.Split("`t")[0]; if ($before[$f] -ne $l) { $f } })
        $outside = @($written | Where-Object { $_ -notmatch '^(SAVE|EXE)\\' })
        if ($outside) { $bad.Add("written outside SAVE\ and EXE\: $($outside -join ', ')") }
        $mg = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\Freelancer'
        $since = (Get-Item -LiteralPath (Join-Path $wdir 'before_list.txt')).LastWriteTimeUtc
        $user = @(if (Test-Path -LiteralPath $mg) { Get-ChildItem -LiteralPath $mg -Recurse -File -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTimeUtc -gt $since } | ForEach-Object FullName })
        if ($user) { $bad.Add("the user's My Games written since the start: $($user -join ', ')") }
        $reg = Join-Path $wdir 'registry_writes.txt'
        $regN = if (Test-Path -LiteralPath $reg) { @(Get-Content -LiteralPath $reg).Count } else { 0 }
        $w = "written in the world: $($written.Count) file(s) ($((@($written | Select-Object -First 8)) -join ', ')); registry writes answered in the process: $regN"
        if ($bad.Count) { "check $World FAILED: $($bad -join '; '); $w" } else { "check $World ok: $w" }
    }
    'e1' {
        if (-not $Out) { throw '-Out <run folder> (the lane''s scratch: research\experience\bench is shared)' }
        $env:FLBENCH_PROVE_JOB = $env:FLBENCH_WORLD_JOB   # (e0_watch.cs puts the engine in flbench's job by that name)
        & (Join-Path $PSScriptRoot 'e1_walk.ps1') -Instance $Instance -Out $Out -NoRender:($Render -eq 0)
        exit $LASTEXITCODE
    }
}
