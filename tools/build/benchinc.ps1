# The design bench's incremental build (9 Dec 2026: every bench build compiled all ~110 objects, 62-112 s, and every lane paid
# that after each sync). build.cmd bench calls this inside the compiler's environment; it compiles a source only when its
# object is not proven current, links only when an input of the link changed, and lane.ps1 seeds a lane's build folder from
# main's objects (-Seed). Windows PowerShell 5.1 (build.cmd's `powershell`): no ternaries, no HashData.
#
# What proves an object current: its stamp (<obj folder>\stamps\<stem>.stamp), written only after the compiler succeeded:
#   src   the source (relative to the root)
#   key   SHA-256 of the compile flags, the compiler version (VCToolsVersion) and INCLUDE (the toolset's and the SDK's headers)
#   obj   the object's SHA-256, size and last write (a write of the object by anyone else, e.g. the fast reload's promotion
#         of a /Zi-less object into build\bench\core\obj, changes its hash: compiled again)
#   dep   the SHA-256 of the source and of every file under the root it includes (the compiler's /sourceDependencies list)
# An object is current only when every one of those matches the tree now (content hashes: never a timestamp alone; the
# object's size + last write only spare re-hashing an object this script itself recorded). Anything missing (stamp, object,
# dependency list, a header) = compiled again. A stamp is deleted before its source compiles and written only after cl
# exited 0; a source no longer in the list loses its object, list and stamp. Headers outside the root (the toolset, the SDK)
# are covered by the key's version and INCLUDE, not hashed one by one.
# The objects carry their debug information (/Z7, no shared compiler PDB) and __FILE__ relative to the root (/d1trimfile:
# the bench's tune ids and their write-back into source lines, core_proxy.cpp Tunes, read __FILE__), so an object compiled
# in main is the same object in a lane: that is what makes -Seed possible.
# The links: flbench.def (exports.ps1) when any object changed; flbench.exe and flbench_hud2.dll each when its link stamp
# (the hashes of its inputs and of the output itself) differs: a failed link, or an output another tool replaced (the fast
# reload's promotion of the library), links again.
# Last, the fast reload's view is kept true: it judges by last-write times (hot.cpp Stale), so an object proven current but
# older than a file it is built from (a checkout rewrote the file with the same content, a seeded object) is touched, then
# the program and the library if older than what they are linked from.
#
#   benchinc.ps1 -Root <root> -CoreList <file> -CoreFlags <flags> -ProgList <file> -ProgFlags <flags> -Libs <libs>
#   benchinc.ps1 -Seed -From <main root> -Root <lane root>     (lane.ps1 new / sync: main's objects whose stamp holds in the lane)
param(
    [Parameter(Mandatory)][string]$Root,
    [string]$CoreList, [string]$CoreFlags, [string]$ProgList, [string]$ProgFlags, [string]$Libs,
    [switch]$Seed, [string]$From,
    [switch]$Plan   # what a build would compile and why; changes nothing (no compile, no link, no file written or deleted)
)
$ErrorActionPreference = 'Stop'
# Fails closed on a wrong folder (9 Dec 2026: a relative root resolved against the caller's folder wrote into main): -Root and
# -From are full paths of checkouts (a build.cmd in each); the source lists are read relative to -Root.
foreach ($r in @($Root) + @(if ($Seed) { $From })) {
    if (-not $r -or -not [IO.Path]::IsPathRooted($r) -or -not [IO.File]::Exists((Join-Path $r 'build.cmd'))) { "benchinc: '$r' is not the full path of a checkout (no build.cmd there): refused"; exit 1 }
}
$Root = [IO.Path]::GetFullPath($Root).TrimEnd('\')
if (-not $Seed) {
    foreach ($n in 'CoreList', 'ProgList') {
        $v = Get-Variable $n -ValueOnly
        if (-not $v) { "benchinc: -$n is missing"; exit 1 }
        if (-not [IO.Path]::IsPathRooted($v)) { Set-Variable $n (Join-Path $Root $v) }
    }
}
$script:sha = [Security.Cryptography.SHA256]::Create()
$script:hashes = @{}   # full lower-case path -> hash (one read per file per run)

function Hex([byte[]]$b) { ([BitConverter]::ToString($b) -replace '-', '').ToLowerInvariant() }
function Get-TextHash([string]$s) { Hex $script:sha.ComputeHash([Text.Encoding]::UTF8.GetBytes($s)) }
function Get-FileHashHex([string]$path) {
    $k = $path.ToLowerInvariant()
    if ($script:hashes.ContainsKey($k)) { return $script:hashes[$k] }
    $h = ''
    if ([IO.File]::Exists($path)) {
        $fs = [IO.File]::Open($path, 'Open', 'Read', 'ReadWrite, Delete')
        try { $h = Hex $script:sha.ComputeHash($fs) } finally { $fs.Dispose() }
    }
    $script:hashes[$k] = $h
    $h
}
function Stem([string]$src) { [IO.Path]::GetFileNameWithoutExtension($src) }

# a stamp file -> @{ Src; Key; ObjHash; ObjSize; ObjTime; Deps = ordered rel -> hash }, $null when unreadable
function Read-Stamp([string]$file) {
    if (-not [IO.File]::Exists($file)) { return $null }
    $s = @{ Src = ''; Key = ''; ObjHash = ''; ObjSize = -1L; ObjTime = -1L; Deps = [ordered]@{} }
    $lines = [IO.File]::ReadAllLines($file)
    if (-not $lines.Count -or $lines[0] -ne 'benchinc 1') { return $null }
    foreach ($l in $lines) {
        $p = $l.Split(' ', 2)
        if ($p.Count -lt 2) { continue }
        switch ($p[0]) {
            'src' { $s.Src = $p[1] }
            'key' { $s.Key = $p[1] }
            'obj' { $q = $p[1].Split(' '); if ($q.Count -eq 3) { $s.ObjHash = $q[0]; $s.ObjSize = [long]$q[1]; $s.ObjTime = [long]$q[2] } }
            'dep' { $q = $p[1].Split(' ', 2); if ($q.Count -eq 2) { $s.Deps[$q[1]] = $q[0] } }
        }
    }
    if (-not $s.Src -or -not $s.Key -or -not $s.ObjHash -or -not $s.Deps.Count) { return $null }
    $s
}
function Write-Stamp([string]$file, $s) {
    $lines = New-Object Collections.Generic.List[string]
    $lines.Add('benchinc 1'); $lines.Add("src $($s.Src)"); $lines.Add("key $($s.Key)"); $lines.Add("obj $($s.ObjHash) $($s.ObjSize) $($s.ObjTime)")
    foreach ($d in $s.Deps.Keys) { $lines.Add("dep $($s.Deps[$d]) $d") }
    $tmp = "$file.new"
    [IO.File]::WriteAllLines($tmp, [string[]]$lines)
    if ([IO.File]::Exists($file)) { [IO.File]::Delete($file) }
    [IO.File]::Move($tmp, $file)
}
function Remove-IfThere([string]$f) { if ([IO.File]::Exists($f)) { [IO.File]::Delete($f) } }

# The files under $base a /sourceDependencies list names (its Source and Includes), relative and lower-case; $null when
# the list is missing or names no source.
function Read-DepList([string]$json, [string]$base) {
    if (-not [IO.File]::Exists($json)) { return $null }
    $d = ([IO.File]::ReadAllText($json) | ConvertFrom-Json).Data
    if (-not $d -or -not $d.Source) { return $null }
    $lb = $base.ToLowerInvariant() + '\'
    $out = New-Object Collections.Generic.List[string]
    foreach ($p in @($d.Source) + @($d.Includes)) {
        if (-not $p) { continue }
        $full = [IO.Path]::GetFullPath([string]$p).ToLowerInvariant()
        if ($full.StartsWith($lb) -and -not $out.Contains($full.Substring($lb.Length))) { $out.Add($full.Substring($lb.Length)) }
    }
    , $out
}

# Does the stamp hold for the tree at $base and the object $obj? (key $null: not compared; -Strict: the object's hash always
# read). On a pass with only the object's last write changed, the stamp is brought up to date by the caller (.Touched).
function Test-Stamp($s, [string]$base, [string]$src, $key, [string]$obj, [switch]$Strict) {
    if (-not $s) { return 'no stamp' }
    if ($s.Src -ine $src) { return "stamp of another source ($($s.Src))" }
    if ($null -ne $key -and $s.Key -ne $key) { return 'flags or toolset changed' }
    if (-not [IO.File]::Exists($obj)) { return 'no object' }
    $fi = New-Object IO.FileInfo $obj
    if ($Strict -or $fi.Length -ne $s.ObjSize -or $fi.LastWriteTimeUtc.Ticks -ne $s.ObjTime) {
        if ((Get-FileHashHex $obj) -ne $s.ObjHash) { return 'object rewritten by something else' }
        $s.ObjSize = $fi.Length; $s.ObjTime = $fi.LastWriteTimeUtc.Ticks; $s.Touched = $true
    }
    if (-not $s.Deps.Contains($src.ToLowerInvariant())) { return 'stamp lacks its source' }
    foreach ($d in $s.Deps.Keys) {
        if ((Get-FileHashHex (Join-Path $base $d)) -ne $s.Deps[$d]) { return "$d changed" }
    }
    $null
}

function Read-SourceList([string]$file) {
    @([IO.File]::ReadAllLines($file) | ForEach-Object { $_.Trim() } | Where-Object { $_ })
}

# ---------------------------------------------------------------- seed
if ($Seed) {
    $From = [IO.Path]::GetFullPath($From).TrimEnd('\')
    if ($From -ieq $Root) { "benchinc seed: the source and the lane are one folder: nothing to do"; exit 0 }
    $seeded = 0; $kept = 0; $skipped = 0
    foreach ($side in 'build\bench\obj', 'build\bench\core\obj') {
        $mStamps = Join-Path $From "$side\stamps"
        if (-not [IO.Directory]::Exists($mStamps)) { continue }
        $lObj = Join-Path $Root $side
        $lDeps = Join-Path (Split-Path $lObj -Parent) 'deps'
        if ($side -eq 'build\bench\obj') { $lDeps = Join-Path $lObj 'deps' }
        $mDeps = $lDeps.Replace($Root, $From)
        foreach ($d in $lObj, $lDeps, (Join-Path $lObj 'stamps')) { $null = [IO.Directory]::CreateDirectory($d) }
        $lFrom = ($From.ToLowerInvariant() + '\').Replace('\', '\\')
        $lTo = ($Root.ToLowerInvariant() + '\').Replace('\', '\\')
        foreach ($f in [IO.Directory]::GetFiles($mStamps, '*.stamp')) {
            $stem = [IO.Path]::GetFileNameWithoutExtension($f)
            $m = Read-Stamp $f
            if (-not $m) { $skipped++; continue }
            $lStampFile = Join-Path $lObj "stamps\$stem.stamp"
            $lo = Join-Path $lObj "$stem.obj"
            $l = Read-Stamp $lStampFile
            if ($l -and -not (Test-Stamp $l $Root $l.Src $null $lo)) { $kept++; continue }   # the lane's own object holds
            # main's stamp against the lane's files (the object itself checked against the stamp below, after the copy)
            $why = $null
            foreach ($d in $m.Deps.Keys) { if ((Get-FileHashHex (Join-Path $Root $d)) -ne $m.Deps[$d]) { $why = $d; break } }
            if ($why) { $skipped++; continue }
            $mo = Join-Path $From "$side\$stem.obj"
            $mj = Join-Path $mDeps ([IO.Path]::GetFileName($m.Src) + '.json')
            if (-not [IO.File]::Exists($mo) -or -not [IO.File]::Exists($mj)) { $skipped++; continue }
            Remove-IfThere $lStampFile
            $tmp = "$lo.seed"
            [IO.File]::Copy($mo, $tmp, $true)
            if ((Get-FileHashHex $tmp) -ne $m.ObjHash) { Remove-IfThere $tmp; $skipped++; continue }   # main rewrote it meanwhile
            $json = [IO.File]::ReadAllText($mj)
            $json = [Text.RegularExpressions.Regex]::Replace($json, [Text.RegularExpressions.Regex]::Escape($lFrom), $lTo.Replace('$', '$$'), 'IgnoreCase')
            [IO.File]::WriteAllText((Join-Path $lDeps ([IO.Path]::GetFileName($m.Src) + '.json')), $json)
            Remove-IfThere $lo
            [IO.File]::Move($tmp, $lo)
            $fi = New-Object IO.FileInfo $lo
            $m.ObjSize = $fi.Length; $m.ObjTime = $fi.LastWriteTimeUtc.Ticks
            Write-Stamp $lStampFile $m
            # its external symbols as exports.ps1 cached them (named by the object's hash: the same object, the same list)
            $sym = Join-Path $From "build\bench\symbols\$stem.$($m.ObjHash).sym"
            if ([IO.File]::Exists($sym)) {
                $null = [IO.Directory]::CreateDirectory((Join-Path $Root 'build\bench\symbols'))
                [IO.File]::Copy($sym, (Join-Path $Root "build\bench\symbols\$stem.$($m.ObjHash).sym"), $true)
            }
            $seeded++
        }
    }
    "benchinc seed: $seeded object(s) taken from $From, $kept of the lane's own kept, $skipped differ or were not usable"
    exit 0
}

# ---------------------------------------------------------------- build
$sw = [Diagnostics.Stopwatch]::StartNew()
$bench = Join-Path $Root 'build\bench'
$trim = "/d1trimfile:$Root\\"   # (the doubled backslash: cl's own parsing would take \" as a quote)
$keyBase = "$env:VCToolsVersion|$env:INCLUDE"
$sides = @(
    @{ Name = 'library'; Obj = "$bench\core\obj"; Deps = "$bench\core\deps"; Rel = 'build\bench\core\obj'; Flags = $CoreFlags; Srcs = (Read-SourceList $CoreList) },
    @{ Name = 'program'; Obj = "$bench\obj"; Deps = "$bench\obj\deps"; Rel = 'build\bench\obj'; Flags = $ProgFlags; Srcs = (Read-SourceList $ProgList) }
)
$anyCompiled = $false
foreach ($sd in $sides) {
    foreach ($d in $sd.Obj, $sd.Deps, "$($sd.Obj)\stamps") { $null = [IO.Directory]::CreateDirectory($d) }
    $key = Get-TextHash "$($sd.Flags) $trim|$keyBase".Replace($Root, '<root>')
    $stems = @{}
    foreach ($s in $sd.Srcs) {
        $st = (Stem $s).ToLowerInvariant()
        if ($stems.ContainsKey($st)) { "benchinc: two sources of the $($sd.Name) have one name: $($stems[$st]) and $s (one object each: rename one)"; exit 1 }
        $stems[$st] = $s
    }
    # what is no longer built: its object, list and stamp go (the link takes the listed objects only, but the fast reload
    # and exports.ps1 read the folders)
    if (-not $Plan) { foreach ($f in [IO.Directory]::GetFiles($sd.Obj, '*.obj')) {
        $st = [IO.Path]::GetFileNameWithoutExtension($f).ToLowerInvariant()
        if (-not $stems.ContainsKey($st)) { Remove-IfThere $f; Remove-IfThere "$($sd.Obj)\stamps\$st.stamp"; "benchinc: $st.obj removed (its source left the build)" }
    }
    $names = @{}; foreach ($s in $sd.Srcs) { $names[[IO.Path]::GetFileName($s).ToLowerInvariant() + '.json'] = 1 }
    foreach ($f in [IO.Directory]::GetFiles($sd.Deps, '*.json')) { if (-not $names.ContainsKey([IO.Path]::GetFileName($f).ToLowerInvariant())) { Remove-IfThere $f } }
    foreach ($f in [IO.Directory]::GetFiles("$($sd.Obj)\stamps", '*.stamp')) { if (-not $stems.ContainsKey([IO.Path]::GetFileNameWithoutExtension($f).ToLowerInvariant())) { Remove-IfThere $f } }
    } # (-not $Plan)
    # the plan
    $todo = New-Object Collections.Generic.List[string]
    $sd.Stamps = @{}
    foreach ($s in $sd.Srcs) {
        $st = (Stem $s).ToLowerInvariant()
        $obj = "$($sd.Obj)\$st.obj"
        $stampFile = "$($sd.Obj)\stamps\$st.stamp"
        $json = "$($sd.Deps)\$([IO.Path]::GetFileName($s)).json"
        $stamp = Read-Stamp $stampFile
        $why = Test-Stamp $stamp $Root $s $key $obj
        if (-not $why -and -not [IO.File]::Exists($json)) { $why = 'no dependency list' }
        if ($why) {
            $todo.Add($s)
            if ($Plan) { "benchinc plan: $s ($why)"; continue }
            Remove-IfThere $stampFile; Remove-IfThere $obj; Remove-IfThere $json
            if ($stamp) { "benchinc: $s ($why)" }
        } else {
            if ($stamp.Touched -and -not $Plan) { Write-Stamp $stampFile $stamp }
            $sd.Stamps[$st] = $stamp
        }
    }
    $sd.Todo = $todo
    if ($Plan) { "benchinc plan: the $($sd.Name): $($todo.Count) of $($sd.Srcs.Count) to compile"; continue }
    # stale compiler PDBs of the /Zi builds before this one
    foreach ($p in "$($sd.Obj)\vc140.pdb", "$($sd.Obj)\vc140.idb", "$($sd.Obj)\flbench_hud2_obj.pdb") { Remove-IfThere $p }
}
$planMs = $sw.ElapsedMilliseconds
if ($Plan) { exit 0 }

# Both sides compile at once (each cl with /MP): the program's bench.cpp, one translation unit of 45 included sources, is
# the long pole alone (about 40-50 s), so the library's sources compile beside it instead of before it. Each side's
# compiler output goes to its own log, shown when both are done.
$start = [DateTime]::UtcNow.AddSeconds(-2)
$t0 = $sw.ElapsedMilliseconds
$running = @()
foreach ($sd in $sides) {
    if (-not $sd.Todo.Count) { continue }
    $anyCompiled = $true
    $rsp = "$bench\$($sd.Name)_cl.rsp"
    $sd.Log = "$bench\$($sd.Name)_cl.log"
    $lines = @("$($sd.Flags) `"$trim`" /c /Fo:$($sd.Rel)\ /sourceDependencies $($sd.Deps.Substring($Root.Length + 1))") + @($sd.Todo)
    [IO.File]::WriteAllLines($rsp, [string[]]$lines)
    "benchinc: compiling $($sd.Todo.Count) of the $($sd.Name)'s $($sd.Srcs.Count) sources"
    $psi = New-Object Diagnostics.ProcessStartInfo 'cmd.exe', "/d /s /c `"cl `"@$rsp`" > `"$($sd.Log)`" 2>&1`""
    $psi.WorkingDirectory = $Root; $psi.UseShellExecute = $false
    $sd.Proc = [Diagnostics.Process]::Start($psi)
    $running += $sd
}
$failed = @()
foreach ($sd in $running) {
    $sd.Proc.WaitForExit()
    if ([IO.File]::Exists($sd.Log)) { [IO.File]::ReadAllLines($sd.Log) | Where-Object { $_ -and $_ -notmatch '^\S+\.cpp$' } }
    if ($sd.Proc.ExitCode -ne 0) { $failed += "the $($sd.Name) did not compile (exit $($sd.Proc.ExitCode))" }
}
if ($failed.Count) { foreach ($f in $failed) { "benchinc: $f" }; exit 1 }
if ($running.Count) { "benchinc: compiled in $([int](($sw.ElapsedMilliseconds - $t0) / 1000)) s" }
foreach ($sd in $running) {
    $key = Get-TextHash "$($sd.Flags) $trim|$keyBase".Replace($Root, '<root>')
    foreach ($s in $sd.Todo) {
        $st = (Stem $s).ToLowerInvariant()
        $obj = "$($sd.Obj)\$st.obj"
        $deps = Read-DepList "$($sd.Deps)\$([IO.Path]::GetFileName($s)).json" $Root
        if (-not [IO.File]::Exists($obj) -or $null -eq $deps -or -not $deps.Contains($s.ToLowerInvariant())) { "benchinc: $s compiled but left no object or dependency list"; exit 1 }
        $stamp = @{ Src = $s; Key = $key; Deps = [ordered]@{} }
        $late = $null
        foreach ($d in $deps) {
            $p = Join-Path $Root $d
            if ([IO.File]::Exists($p) -and [IO.File]::GetLastWriteTimeUtc($p) -gt $start) { $late = $d }
            $script:hashes.Remove($p.ToLowerInvariant())
            $stamp.Deps[$d] = Get-FileHashHex $p
        }
        $fi = New-Object IO.FileInfo $obj
        $script:hashes.Remove($obj.ToLowerInvariant())
        $stamp.ObjHash = Get-FileHashHex $obj; $stamp.ObjSize = $fi.Length; $stamp.ObjTime = $fi.LastWriteTimeUtc.Ticks
        # a file saved while it compiled: which version the object holds is unknown; no stamp (compiled again next time)
        if ($late) { "benchinc: $late was saved during the build: $s compiles again next time"; continue }
        Write-Stamp "$($sd.Obj)\stamps\$st.stamp" $stamp
        $sd.Stamps[$st] = $stamp
    }
}

# The objects of each side in the order of the source list (explicit: never a stray *.obj), with their hashes
function Get-ObjState($sd) {
    $o = New-Object Collections.Generic.List[string]; $h = New-Object Text.StringBuilder
    foreach ($s in $sd.Srcs) {
        $st = (Stem $s).ToLowerInvariant()
        $o.Add("$($sd.Rel)\$st.obj")
        $hash = if ($sd.Stamps.ContainsKey($st)) { $sd.Stamps[$st].ObjHash } else { Get-FileHashHex "$($sd.Obj)\$st.obj" }
        [void]$h.Append("$st $hash`n")
    }
    @{ Objs = $o; Text = $h.ToString() }
}
function Test-LinkStamp([string]$stampFile, [string]$inputs, [string[]]$outs) {
    if (-not [IO.File]::Exists($stampFile)) { return $false }
    $want = $inputs
    foreach ($o in $outs) { $want += "out $(Get-FileHashHex $o)`n" }
    [IO.File]::ReadAllText($stampFile) -eq $want
}
function Write-LinkStamp([string]$stampFile, [string]$inputs, [string[]]$outs) {
    $t = $inputs
    foreach ($o in $outs) { $script:hashes.Remove($o.ToLowerInvariant()); $t += "out $(Get-FileHashHex $o)`n" }
    [IO.File]::WriteAllText($stampFile, $t)
}
function Invoke-Link([string]$what, [string]$rspName, [string[]]$lines) {
    $rsp = "$bench\$rspName"
    [IO.File]::WriteAllLines($rsp, $lines)
    $t0 = $sw.ElapsedMilliseconds
    Push-Location $Root
    try { & $script:linker "@$rsp" } finally { Pop-Location }
    if ($LASTEXITCODE -ne 0) { "benchinc: the $what did not link (exit $LASTEXITCODE)"; exit 1 }
    "benchinc: the $what linked in $([int](($sw.ElapsedMilliseconds - $t0) / 1000)) s"
}
$core = Get-ObjState $sides[0]; $prog = Get-ObjState $sides[1]
# The 64-bit-hosted linker for x86 (9 Dec 2026: the program's link ran the 32-bit linker out of heap; its own restart on the
# 64-bit one then failed, LNK1201 on flbench.pdb, in 4 of 5 builds under load); the PATH's link only when the toolset has none.
$script:linker = Join-Path $env:VCToolsInstallDir 'bin\HostX64\x86\link.exe'
if (-not $env:VCToolsInstallDir -or -not [IO.File]::Exists($script:linker)) { $script:linker = 'link' }

# flbench.def: what the library takes from the program (both sides' objects)
$def = "$bench\flbench.def"; $defStamp = "$bench\flbench.def.stamp"
$defIn = "def`n$($core.Text)$($prog.Text)"
if (-not (Test-LinkStamp $defStamp $defIn @($def))) {
    Remove-IfThere $defStamp
    $t0 = $sw.ElapsedMilliseconds
    & (Join-Path $Root 'tools\bench\core\exports.ps1') -Core "$bench\core\obj" -Program "$bench\obj" -Out $def -Cache "$bench\symbols"
    if ($LASTEXITCODE -ne 0) { exit 1 }
    "benchinc: flbench.def written in $([int](($sw.ElapsedMilliseconds - $t0) / 1000)) s"
    Write-LinkStamp $defStamp $defIn @($def)
}
$libsLine = $Libs
$exe = "$bench\flbench.exe"; $exeStamp = "$bench\flbench.exe.stamp"
$exeArgs = @('/nologo /DEBUG /OUT:build\bench\flbench.exe /PDB:build\bench\flbench.pdb /DEF:build\bench\flbench.def') + @($prog.Objs) + @($libsLine)
$exeIn = "exe $($exeArgs -join ' ')`ndef $(Get-FileHashHex $def)`n$($prog.Text)"
$linkedExe = $false
if (-not (Test-LinkStamp $exeStamp $exeIn @($exe, "$bench\flbench.lib"))) {
    Remove-IfThere $exeStamp
    Invoke-Link 'program' 'link_exe.rsp' $exeArgs
    Write-LinkStamp $exeStamp $exeIn @($exe, "$bench\flbench.lib")
    $linkedExe = $true
}
$dll = "$bench\flbench_hud2.dll"; $dllStamp = "$bench\flbench_hud2.dll.stamp"
$dllArgs = @('/nologo /DLL /DEBUG /OUT:build\bench\flbench_hud2.dll /PDB:build\bench\flbench_hud2.pdb') + @($core.Objs) + @('build\bench\flbench.lib', $libsLine)
$dllIn = "dll $($dllArgs -join ' ')`nlib $(Get-FileHashHex "$bench\flbench.lib")`n$($core.Text)"
$linkedDll = $false
if (-not (Test-LinkStamp $dllStamp $dllIn @($dll))) {
    Remove-IfThere $dllStamp
    Invoke-Link 'library' 'link_dll.rsp' $dllArgs
    Write-LinkStamp $dllStamp $dllIn @($dll)
    $linkedDll = $true
}

# The fast reload's view (hot.cpp: an object older than a file it is built from is stale; the program older than such a
# file, or the library older than an object, too): what this run proved current is made no older than its inputs.
$touched = 0
$now = [DateTime]::UtcNow
$newestProg = [DateTime]::MinValue; $newestCoreObj = [DateTime]::MinValue
foreach ($sd in $sides) {
    foreach ($st in $sd.Stamps.Keys) {
        $s = $sd.Stamps[$st]
        $obj = "$($sd.Obj)\$st.obj"
        $ot = [IO.File]::GetLastWriteTimeUtc($obj)
        $newest = [DateTime]::MinValue
        foreach ($d in $s.Deps.Keys) { $t = [IO.File]::GetLastWriteTimeUtc((Join-Path $Root $d)); if ($t -gt $newest) { $newest = $t } }
        if ($ot -lt $newest) {
            [IO.File]::SetLastWriteTimeUtc($obj, $now); $ot = $now; $touched++
            $s.ObjTime = $now.Ticks
            Write-Stamp "$($sd.Obj)\stamps\$st.stamp" $s
        }
        if ($sd.Name -eq 'program') { if ($newest -gt $newestProg) { $newestProg = $newest }; if ($ot -gt $newestProg) { $newestProg = $ot } }
        elseif ($ot -gt $newestCoreObj) { $newestCoreObj = $ot }
    }
}
if ([IO.File]::GetLastWriteTimeUtc($exe) -lt $newestProg) { [IO.File]::SetLastWriteTimeUtc($exe, [DateTime]::UtcNow) }
if ([IO.File]::GetLastWriteTimeUtc($dll) -lt $newestCoreObj -or [IO.File]::GetLastWriteTimeUtc($dll) -lt [IO.File]::GetLastWriteTimeUtc($exe)) { [IO.File]::SetLastWriteTimeUtc($dll, [DateTime]::UtcNow) }

$nc = $sides[0].Todo.Count; $np = $sides[1].Todo.Count
"benchinc: compiled $nc of $($sides[0].Srcs.Count) library and $np of $($sides[1].Srcs.Count) program sources; linked: $(if ($linkedExe) { 'program' } else { '-' }) $(if ($linkedDll) { 'library' } else { '-' }); $touched object(s) touched for the fast reload; plan $planMs ms, all $([int]($sw.ElapsedMilliseconds / 1000)) s"
exit 0
