# logic_quick.ps1 - which of the logic DLL's sources to compile again (build.cmd implquick: the dev build's FLvibedLogic.dll from
# its changed sources only, so a HUD 2 edit reaches a running game in seconds: tools\bench\world.cpp `hot` / `frame`). Run by
# build.cmd inside the compiler's environment; it compiles nothing itself.
#   logic_quick.ps1 -Fresh <wrappers just written> -Wrap <the build's wrappers> -Obj <objects> -Rsp <file> -Dll <FLvibedLogic.dll>
# The wrappers build.cmd :wraplogic writes now (-Fresh) are set against the ones the last build compiled (-Wrap): a new or changed
# one is copied over (its object then older), one gone leaves with its object. A wrapper is stale when it has no object, no header
# list (the /sourceDependencies JSON of its last compile) or a file of that list (itself, every header) is newer than its object.
# The stale wrappers go into -Rsp (one quoted path a line, cl's response file). Exit 0: -Rsp written, link (it may be empty: a
# wrapper left, the link alone); 3: up to date (no compile, no link); 2: no base to build on (no DLL, no objects, no header lists:
# the whole logic, `impl`); 1: an error.
param([Parameter(Mandatory)][string]$Fresh, [Parameter(Mandatory)][string]$Wrap, [Parameter(Mandatory)][string]$Obj,
      [Parameter(Mandatory)][string]$Rsp, [Parameter(Mandatory)][string]$Dll)
$ErrorActionPreference = 'Stop'
try {
    $deps = Join-Path $Obj 'deps'
    if (-not (Test-Path -LiteralPath $Dll) -or -not (Test-Path -LiteralPath $deps) -or -not (Test-Path -LiteralPath $Wrap) -or
        -not @(Get-ChildItem -LiteralPath $Obj -Filter '*.obj').Count) {
        'logic_quick: no base (the dev build''s logic, its objects and header lists): the whole logic'
        exit 2
    }
    $now = @{}   # (not $fresh: PowerShell's names ignore case, it would be the parameter)
    foreach ($f in Get-ChildItem -LiteralPath $Fresh -File) { $now[$f.Name] = $f }
    $changed = 0; $left = 0
    foreach ($name in $now.Keys) {
        $dst = Join-Path $Wrap $name
        if (-not (Test-Path -LiteralPath $dst) -or [IO.File]::ReadAllText($now[$name].FullName) -cne [IO.File]::ReadAllText($dst)) {
            Copy-Item -LiteralPath $now[$name].FullName $dst -Force
            $changed++
        }
    }
    foreach ($f in Get-ChildItem -LiteralPath $Wrap -File) {
        if (-not $now.ContainsKey($f.Name)) {
            Remove-Item -LiteralPath $f.FullName -Force
            foreach ($p in (Join-Path $Obj ($f.BaseName + '.obj')), (Join-Path $deps ($f.Name + '.json'))) {
                if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force }
            }
            $left++
        }
    }
    # (each file's time once; a file gone counts as newer than every object. The JSON's paths by a pattern, not ConvertFrom-Json:
    # 300 lists of about 200 headers each took 11.7 s that way)
    $times = [Collections.Generic.Dictionary[string, long]]::new()
    $gone = [DateTime]::MaxValue.Ticks
    $stale = [Collections.Generic.List[string]]::new()
    $newestObj = 0L
    $pathRe = [regex]'"([a-zA-Z]:\\\\[^"]+)"'
    foreach ($w in Get-ChildItem -LiteralPath $Wrap -Filter '*.cpp' -File) {
        $o = Join-Path $Obj ($w.BaseName + '.obj')
        $j = Join-Path $deps ($w.Name + '.json')
        if (-not [IO.File]::Exists($o) -or -not [IO.File]::Exists($j)) { $stale.Add($w.FullName); continue }
        $ot = [IO.File]::GetLastWriteTimeUtc($o).Ticks
        if ($ot -gt $newestObj) { $newestObj = $ot }
        $old = $w.LastWriteTimeUtc.Ticks -gt $ot
        if (-not $old) {
            foreach ($m in $pathRe.Matches([IO.File]::ReadAllText($j))) {
                $p = $m.Groups[1].Value.Replace('\\', '\')
                $t = 0L
                if (-not $times.TryGetValue($p, [ref]$t)) {
                    $t = if ([IO.File]::Exists($p)) { [IO.File]::GetLastWriteTimeUtc($p).Ticks } else { $gone }
                    $times[$p] = $t
                }
                if ($t -gt $ot) { $old = $true; break }
            }
        }
        if ($old) { $stale.Add($w.FullName) }
    }
    [IO.File]::WriteAllLines($Rsp, [string[]]@($stale | ForEach-Object { '"' + $_ + '"' }))
    if (-not $stale.Count -and -not $left -and [IO.File]::GetLastWriteTimeUtc($Dll).Ticks -ge $newestObj) {
        'logic_quick: up to date'
        exit 3
    }
    "logic_quick: $($stale.Count) source(s) to compile ($(@($stale | ForEach-Object { [IO.Path]::GetFileNameWithoutExtension($_) }) -join ', ')); $changed wrapper(s) new or changed, $left gone"
    exit 0
} catch {
    "logic_quick: FAILED: $_"
    exit 1
}
