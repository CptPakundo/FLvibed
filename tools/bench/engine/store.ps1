# store.ps1 - the native bench's store of drawn answers (audit 326_ section 4.1, unit E2, 335_): a frame's records filed under a key
# of what decides its picture, so a frame asked before is drawn with no engine running, and a stored picture is given at once.
#   store.ps1 put -Run <proof walk folder>       file every captured frame's records (no picture, no draw call: the control tree
#                                                with the engine's poses, the text calls, the material library up to the frame)
#   store.ps1 draw -Key <key> [-Install <game>]  the frame's picture: the stored one at once, else drawn from the stored records
#                                                (`flbench classic frame --records-only`, no engine) and stored
#   store.ps1 replay -Run <walk folder> [-Install <game>]   every frame of a recorded walk drawn from the store, no engine (the
#                                                walk's frames by their keys; what is not stored is named)
#   store.ps1 list                               the keys and what each holds
# The key (326_ 4.1: game target, FLvibed build, state, time, size): SHA-256 (first 16 hex digits) of
#   target  the install's Freelancer.exe and EXE\dacom.ini (their SHA-256: the exe, its plugins' list and the render pipeline)
#   build   the FLvibed build the engine ran (build_info.txt's first line, as e1_walk.ps1 logs it in run.log)
#   state   the walk's state: its save and its transition (SaveC701 / SaveC7BP and the walk's tag)
#   time    the frame after the transition's begin mark (the walk is stepped at a fixed 1/60 s: the time is the frame)
#   size    the picture's W x H
# The store lives in research\experience\bench\store\<key>\ (private, git-ignored): key.txt (the fields), frame_0.ui.txt,
# frame_0.draws.txt (the backbuffer line, the frame line and the text calls only), library.txt (up to the frame), loads.txt,
# and native.png once drawn (a native.bmp of an older drawer is drawn anew) (with native.drawer.txt, the drawer that drew it: given as stored only to the same drawer). Exit: 0 done, 1 an error, 4 a frame not stored (replay names it).
param([Parameter(Mandatory, Position = 0)][ValidateSet('put', 'draw', 'replay', 'list')][string]$Verb, [string]$Run = '', [string]$Key = '',
      [string]$Install = '')
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$store = Join-Path $root 'research\experience\bench\store'
$bench = Join-Path $root 'build\bench\flbench.exe'
New-Item -ItemType Directory -Force $store | Out-Null
function Sha([string]$path) { if (Test-Path -LiteralPath $path) { (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash } else { 'none' } }
function KeyOf($fields) {
    $s = ($fields.GetEnumerator() | Sort-Object Name | ForEach-Object { "$($_.Name)=$($_.Value)" }) -join '|'
    $b = [Security.Cryptography.SHA256]::Create().ComputeHash([Text.Encoding]::UTF8.GetBytes($s))
    -join ($b[0..7] | ForEach-Object { $_.ToString('x2') })
}
# A walk's fixed fields from its run.log: the install (the instance's game folder), the build, the size
function RunFields([string]$run) {
    $log = Get-Content -LiteralPath (Join-Path $run 'run.log')
    $inst = [regex]::Match(($log -join "`n"), 'instance (\S+) size (\d+x\d+)')
    $build = [regex]::Match(($log -join "`n"), 'release build deployed: (.+)').Groups[1].Value.Trim()
    $game = Join-Path $root "Install\instances\$($inst.Groups[1].Value)\Freelancer HD Edition"
    [pscustomobject]@{ install = $game; build = ($build -replace ' \d{4}-\d\d-\d\dT\S+$', ''); size = $inst.Groups[2].Value
        target = "$(Sha (Join-Path $game 'EXE\Freelancer.exe')).$(Sha (Join-Path $game 'EXE\dacom.ini'))" }
}
function FrameKey($rf, [string]$tag, [int]$off) {
    $state = if ($tag -in 'open_ships2', 'open_final') { "SaveC7BP $tag" } else { "SaveC701 $tag" }
    KeyOf ([ordered]@{ target = $rf.target; build = $rf.build; state = $state; time = $off; size = $rf.size })
}
function Rows([string]$run) {
    @(Get-Content -LiteralPath (Join-Path $run 'captures.tsv') | ForEach-Object { $c = $_ -split "`t"; [pscustomobject]@{ n = [int]$c[0]; tag = $c[1]; off = [int]$c[2] } })
}

switch ($Verb) {
    'put' {
        $rf = RunFields $Run
        $cap = Join-Path $Run 'capture'
        $lib = @(Get-Content -LiteralPath (Join-Path $cap 'library.txt'))
        $n = 0
        foreach ($r in (Rows $Run)) {
            $k = FrameKey $rf $r.tag $r.off
            $d = Join-Path $store $k
            New-Item -ItemType Directory -Force $d | Out-Null
            Set-Content -LiteralPath (Join-Path $d 'key.txt') @("target $($rf.target)", "build $($rf.build)", "state $($r.tag)", "time $($r.off)",
                "size $($rf.size)", "from $Run frame $($r.n)", "install $($rf.install)")
            Copy-Item -LiteralPath (Join-Path $cap "frame_$($r.n).ui.txt") (Join-Path $d 'frame_0.ui.txt') -Force
            # the draw log's records only: the back buffer, the frame's colour line, the text calls (no draw call)
            $keep = Get-Content -LiteralPath (Join-Path $cap "frame_$($r.n).draws.txt") | Where-Object { $_ -match '^(backbuffer |frame \d+ colour |textbox |textpaint |numpaint )' }
            Set-Content -LiteralPath (Join-Path $d 'frame_0.draws.txt') ($keep -replace '^frame \d+ colour', 'frame 0 colour')
            # the material library up to this frame, its frame mark renumbered 0
            $cut = [Array]::IndexOf($lib, "frame $($r.n)")
            if ($cut -lt 0) { throw "library.txt has no 'frame $($r.n)'" }
            Set-Content -LiteralPath (Join-Path $d 'library.txt') (@($lib[0..($cut - 1)] | Where-Object { $_ -notmatch '^frame \d+$' }) + 'frame 0')
            Copy-Item -LiteralPath (Join-Path $cap 'loads.txt') (Join-Path $d 'loads.txt') -Force
            foreach ($old in 'native.png', 'native.bmp') { [IO.File]::Delete((Join-Path $d $old)) }   # (a picture drawn from older records of the same key)
            $n++
        }
        "store: $n frames of $Run filed (target $($rf.target.Substring(0, 12)).., build $($rf.build), size $($rf.size))"
    }
    'draw' {
        $d = Join-Path $store $Key
        if (-not (Test-Path -LiteralPath (Join-Path $d 'key.txt'))) { "not stored: $Key"; exit 4 }
        $pic = Join-Path $d 'native.png'
        # a stored picture stands for the drawer that drew it (native.drawer.txt: flbench.exe's SHA-256): a changed drawer draws anew
        $drawer = Sha $bench
        $by = Join-Path $d 'native.drawer.txt'
        if ((Test-Path -LiteralPath $pic) -and (Test-Path -LiteralPath $by) -and ((Get-Content -LiteralPath $by -Raw).Trim() -eq $drawer)) {
            "stored: $pic"; exit 0
        }
        if (-not $Install) { $Install = (@(Get-Content -LiteralPath (Join-Path $d 'key.txt')) -match '^install ' -replace '^install ', '') -join '' }
        $t = [Diagnostics.Stopwatch]::StartNew()
        $o = & $bench classic frame --install $Install --cap $d --frame 0 --out (Join-Path $d 'drawn.png') --records-only 2>&1
        if ($LASTEXITCODE -gt 4) { "draw failed: $($o -join ' ')"; exit 1 }
        Move-Item -LiteralPath (Join-Path $d 'drawn.png.native.png') $pic -Force
        [IO.File]::Delete((Join-Path $d 'native.bmp'))
        Set-Content -LiteralPath $by $drawer -Encoding ascii
        "drawn from the records in $([math]::Round($t.Elapsed.TotalSeconds, 2)) s: $pic"
    }
    'replay' {
        $rf = RunFields $Run
        if (-not $Install) { $Install = $rf.install }
        $t = [Diagnostics.Stopwatch]::StartNew()
        $drawn = 0; $stored = 0; $missing = 0
        foreach ($r in (Rows $Run)) {
            $k = FrameKey $rf $r.tag $r.off
            $o = & $PSCommandPath draw -Key $k -Install $Install
            if ($LASTEXITCODE -eq 4) { $missing++; "not stored: $($r.tag) +$($r.off) ($k)" } elseif ("$o" -match '^stored') { $stored++ } else { $drawn++ }
        }
        "replay of $Run from the store, no engine: $drawn drawn, $stored given as stored, $missing not stored; $([math]::Round($t.Elapsed.TotalSeconds, 1)) s"
        if ($missing) { exit 4 }
    }
    'list' {
        Get-ChildItem -LiteralPath $store -Directory | ForEach-Object {
            $k = @(Get-Content -LiteralPath (Join-Path $_.FullName 'key.txt') -ErrorAction SilentlyContinue)
            function Field([string]$name) { (@($k -match "^$name ") -replace "^$name ", '') -join ' ' }   # (one line each: -match on an array is an array)
            "{0}  {1} +{2} {3} {4}" -f $_.Name, (Field 'state'), (Field 'time'), (Field 'size'),
                $(if ((Test-Path -LiteralPath (Join-Path $_.FullName 'native.png')) -or (Test-Path -LiteralPath (Join-Path $_.FullName 'native.bmp'))) { 'drawn' } else { 'records' })
        }
    }
}
