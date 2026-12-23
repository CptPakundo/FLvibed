# Ghidra for FLvibed, headless (tools\research\ghidra\README.md): the project research\ghidra\project\FLvibed.gpr holds
# read-only copies of the test install's Freelancer.exe and game DLLs (research\ghidra\bin_hde071), analysed, the
# exe seeded with core\flexe.h's symbols (FLvibedSeed.java). Everything Ghidra is in research\ghidra\ (git-ignored).
#   -Import [-Files a,b]  copy the binaries from the test install (read-only), import + analyse what is not in the
#                         project yet (all, or -Files), seed Freelancer.exe. Stops the MCP server first (one owner of
#                         the project at a time) and leaves it stopped.
#   -Seed                 re-run the flexe.h seed and docs\game\README.md's notes (FLvibedNotes.java) on Freelancer.exe
#                         (after new symbols / doc facts); stops the server first.
#   -Vtables [-Files]     create the functions only vtables point at (FLvibedVtables.java; analysis misses them), all
#                         imported programs or -Files; -Import runs it on what it imported. Stops the server first.
#   -Serve                start the headless MCP server (loopback 8089; mcp_launch.js --server-only)
#   -Stop                 stop it
#   -Status               what is installed, imported and running
#   -Check                the project's seed is today's core\flexe.h (drift_check's `ghidra` line); exit 1 when stale
#   -Map [-Files a]       the map (README "The map"): the name and layout tables rebuilt from Freelancer-Decomp
#                         (map_decomp.js, map_layouts.js: committed copies in map\) and from HaydnTrigg / Liberty
#                         (map_ext.js; fetched read-only into research\ghidra\ext\ when missing; tables in
#                         research\ghidra\map\, never committed), then applied to every program (FLvibedMap.java) in one
#                         headless run; per-program logs in research\ghidra\logs\map\. Stops the server first.
#   -Export [-ExportTo d] every program (or -Files) dumped to text for grep without the lock (FLvibedExport.java):
#                         research\ghidra\export\current\<program>\ by default; `node gq.js cov` prints its coverage table.
#                         Read-only on the project; stops the server first.
# Usage (PowerShell): tools\research\ghidra\ghidra.ps1 -Import | -Seed | -Export | -Serve | -Stop | -Status
param([switch]$Import, [string[]]$Files = @(), [switch]$Seed, [switch]$Vtables, [switch]$Serve, [switch]$Stop, [switch]$Status,
      [switch]$Check, [switch]$Export, [string]$ExportTo = '', [switch]$Map)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent (Split-Path $PSScriptRoot -Parent))
$g = Join-Path $root 'research\ghidra'
if (-not (Test-Path $g)) { # a lane (git worktree) has no research\ghidra of its own: the main checkout's project is the one
    $common = "$(git -C $root rev-parse --path-format=absolute --git-common-dir 2>$null)"
    if ($common) { $g = Join-Path (Split-Path $common -Parent) 'research\ghidra' }
}
$bin = Join-Path $g 'bin_hde071'
$logs = Join-Path $g 'logs'
$exeDir = Join-Path $root 'Install\Freelancer HD Edition\EXE'
$dllDir = Join-Path $root 'Install\Freelancer HD Edition\DLLS\bin'
$games = @('Freelancer.exe', 'Common.dll', 'Content.dll', 'Server.dll', 'DACOM.dll', 'DALib.dll', 'System.dll',
    'rendcomp.dll', 'RemoteClient.dll', 'RemoteServer.dll', 'EngBase.dll', 'SoundManager.dll', 'Alchemy.dll',
    'THORN.dll', 'Deformable2.dll', 'FLMaterials.dll', 'x86math.dll', 'ximage.dll',
    # the render pipeline, the material animation and three HD Edition plugins that touch the interface (bench P0,
    # 22 Nov 2026: docs\game\rendering.md)
    'rp8.dll', 'Shading.dll', 'FLSharp.dll', 'HudStatus.dll', 'HudWeaponGroups.dll')

function Get-GhidraHome { (Get-ChildItem (Join-Path $g 'ghidra_12.1.4') -Directory)[0].FullName }
function Get-ServerProcess {
    # by its command line, or - when Windows does not give it (empty for the server mcp_launch.js starts detached, so
    # -Seed / -Stop missed it and the seed failed "Unable to lock project", 30 Oct 2026) - as the maintainer
    # of the server's loopback port 8089 whose java.exe lives under research\ghidra
    $byCmd = @(Get-CimInstance Win32_Process -Filter "Name='java.exe'" |
               Where-Object { $_.CommandLine -like '*GhidraMCPHeadlessServer*' -and $_.CommandLine -like "*$g*" })
    $byPort = @(Get-NetTCPConnection -LocalPort 8089 -State Listen -ErrorAction SilentlyContinue | ForEach-Object {
                   Get-CimInstance Win32_Process -Filter "ProcessId=$($_.OwningProcess)" } |
                Where-Object { $_.Name -eq 'java.exe' -and "$($_.ExecutablePath)" -like "$g\*" })
    @($byCmd + $byPort) | Sort-Object ProcessId -Unique
}
function Stop-Server {
    foreach ($p in @(Get-ServerProcess)) { Stop-Process -Id $p.ProcessId -Force; "stopped the MCP server (pid $($p.ProcessId))" }
    # a project lock no process holds (a server that died without closing the project; Ghidra never clears it: every
    # headless run failed "Unable to lock project", 30 Oct 2026, H17) is moved aside - the move fails while a process
    # still has it open, which leaves a live lock alone
    $proj = Join-Path $g 'project'
    if (-not @(Get-ServerProcess).Count) {
        $stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
        foreach ($f in 'FLvibed.lock', 'FLvibed.lock~') {
            $p = Join-Path $proj $f
            if (Test-Path -LiteralPath $p) {
                try { [IO.File]::Move($p, "$p.stale_$stamp"); "moved a stale project lock aside: $f" } catch { "project lock $f is held: left alone" }
            }
        }
    }
}
function Invoke-Headless([string[]]$HeadlessArgs, [string]$Name) {
    $env:JAVA_HOME = (Get-ChildItem (Join-Path $g 'jdk21') -Directory)[0].FullName
    $ah = Join-Path (Get-GhidraHome) 'support\analyzeHeadless.bat'
    $null = New-Item -ItemType Directory -Force $logs
    $out = Join-Path $logs "$Name.out"
    $t = Measure-Command { & $ah (Join-Path $g 'project') FLvibed @HeadlessArgs -log (Join-Path $logs "$Name.log") -scriptlog (Join-Path $logs "$Name.script.log") *> $out }
    if ($LASTEXITCODE -ne 0) { throw "analyzeHeadless $Name failed (exit $LASTEXITCODE): $out" }
    "$Name done in $([int]$t.TotalSeconds) s"
}
function Update-SeedTsv {
    $tsv = Join-Path $g 'flexe.tsv'
    node (Join-Path $PSScriptRoot 'flexe_tsv.js') $tsv
    if ($LASTEXITCODE -ne 0) { throw 'flexe_tsv.js failed' }
    $tsv
}
function Update-NotesTsv { # the game facts' addresses, docs\game\*.md (FLvibedNotes.java)
    $tsv = Join-Path $g 're_notes.tsv'
    node (Join-Path $PSScriptRoot 're_notes.js') $tsv
    if ($LASTEXITCODE -ne 0) { throw 're_notes.js failed' }
    $tsv
}
function Get-Imported {
    $idx = Join-Path $g 'project\FLvibed.rep\idata\~index.dat'
    if (-not (Test-Path $idx)) { return @() }
    # the index lists each file as "  <id>:<name>:<file id>"
    @(Get-Content $idx | ForEach-Object { if ($_ -match '^\s+[0-9a-f]+:([^:]+):') { $Matches[1] } })
}

if ($Import) {
    Stop-Server
    $null = New-Item -ItemType Directory -Force $bin
    foreach ($f in $games) {
        $dst = Join-Path $bin $f
        if (Test-Path $dst) { continue }
        $src = @((Join-Path $exeDir $f), (Join-Path $dllDir $f)) | Where-Object { Test-Path $_ } | Select-Object -First 1
        if (-not $src) { Write-Warning "$f not in the test install"; continue }
        Copy-Item -LiteralPath $src $dst
        (Get-Item $dst).IsReadOnly = $true
    }
    $want = if ($Files) { $Files } else { $games }
    $have = Get-Imported
    $todo = @($want | Where-Object { $have -notcontains $_ -and (Test-Path (Join-Path $bin $_)) })
    if (-not $todo) { 'everything imported already'; return }
    $tsv = Update-SeedTsv
    $notes = Update-NotesTsv
    $paths = $todo | ForEach-Object { Join-Path $bin $_ }
    Invoke-Headless (@('-import') + $paths + @('-postScript', 'FLvibedSeed.java', $tsv, '-postScript', 'FLvibedNotes.java', $notes,
        '-scriptPath', $PSScriptRoot, '-max-cpu', '8')) "import_$(Get-Date -Format yyyyMMdd_HHmm)"
    $Vtables = $true; $Files = $todo
}
if ($Seed) {
    Stop-Server
    $tsv = Update-SeedTsv
    $notes = Update-NotesTsv
    Invoke-Headless @('-process', 'Freelancer.exe', '-noanalysis', '-postScript', 'FLvibedSeed.java', $tsv,
        '-postScript', 'FLvibedNotes.java', $notes, '-scriptPath', $PSScriptRoot) "seed_$(Get-Date -Format yyyyMMdd_HHmm)"
}
if ($Vtables) {
    Stop-Server
    $want = if ($Files) { $Files } else { Get-Imported }
    foreach ($f in $want) {
        Invoke-Headless @('-process', $f, '-noanalysis', '-postScript', 'FLvibedVtables.java', '-scriptPath', $PSScriptRoot) "vtables_$($f -replace '\W', '_')"
    }
    foreach ($f in $want) {
        $l = Join-Path $logs "vtables_$($f -replace '\W', '_').script.log"
        if (Test-Path $l) { (Select-String -LiteralPath $l -Pattern 'FLvibedVtables: ' | Select-Object -Last 1).Line -replace '^.*FLvibedVtables: ', '' }
    }
}
function Update-MapTables { # the map's tables (README "The map"); returns the folder FLvibedMap.java reads
    $mapDir = Join-Path $g 'map'
    $null = New-Item -ItemType Directory -Force $mapDir
    $decomp = Join-Path (Split-Path $g -Parent) 'repos\Freelancer-Decomp'
    if (-not (Test-Path $decomp)) { $decomp = Join-Path $root 'research\repos\Freelancer-Decomp' }
    if (Test-Path $decomp) {
        node (Join-Path $PSScriptRoot 'map_decomp.js') $decomp $bin (Join-Path $mapDir 'decomp.tsv') (Join-Path $mapDir 'decomp_data.tsv'); if ($LASTEXITCODE -ne 0) { throw 'map_decomp.js failed' }
        node (Join-Path $PSScriptRoot 'map_layouts.js') $decomp (Join-Path $mapDir 'layouts.tsv'); if ($LASTEXITCODE -ne 0) { throw 'map_layouts.js failed' }
        $null = New-Item -ItemType Directory -Force (Join-Path $PSScriptRoot 'map')
        Copy-Item (Join-Path $mapDir 'decomp.tsv'), (Join-Path $mapDir 'decomp_data.tsv'), (Join-Path $mapDir 'layouts.tsv') (Join-Path $PSScriptRoot 'map')
    } else { # no clone: the committed tables
        Copy-Item (Join-Path $PSScriptRoot 'map\decomp.tsv'), (Join-Path $PSScriptRoot 'map\decomp_data.tsv'), (Join-Path $PSScriptRoot 'map\layouts.tsv') $mapDir
    }
    # the SDKs' layouts, vftables and prototypes (map_sdk.ps1: the compilers' reports, made once - under the build lock -
    # or again after the SDK clones change: delete map\sdk), then the tables from them (map_sdk.js; never committed).
    # Its lines go to the host: in this function's output they became -Map's script arguments ("cl was unexpected", 5 Dec 2026)
    $sdkOut = Join-Path $mapDir 'sdk'
    if (-not (Test-Path (Join-Path $sdkOut 'FLSDK\cl_layout.txt'))) { & (Join-Path $PSScriptRoot 'map_sdk.ps1') -Out $sdkOut | Out-Host }
    if (Test-Path (Join-Path $sdkOut 'FLSDK\cl_layout.txt')) {
        node (Join-Path $PSScriptRoot 'map_sdk.js') $sdkOut $mapDir; if ($LASTEXITCODE -ne 0) { throw 'map_sdk.js failed' }
    }
    # HaydnTrigg/Freelancer splits and HaydnTrigg/Liberty AlternateNames at pinned commits (public, read-only GETs)
    $ext = Join-Path $g 'ext'
    $hs = Join-Path $ext 'haydn\splits'; $lb = Join-Path $ext 'liberty'
    $null = New-Item -ItemType Directory -Force $hs, $lb
    $hRaw = 'https://raw.githubusercontent.com/HaydnTrigg/Freelancer/2de8a16fca9d04a7d8df5e15833d6eba621924bc/config/052103_release_1149_Ipatch_ver1254/splits'
    foreach ($f in 'Alchemy.dll', 'Common.dll', 'Content.dll', 'DALib.dll', 'Freelancer.exe', 'RemoteClient.dll', 'Server.dll', 'dacom.dll',
                   'deformable2.dll', 'engbase.dll', 'flmaterials.dll', 'rendcomp.dll', 'rp8.dll', 'shading.dll', 'soundmanager.dll',
                   'system.dll', 'thorn.dll', 'x86math.dll', 'ximage.dll', 'remoteserver.dll') {
        $p = Join-Path $hs "$f.json"
        if (-not (Test-Path $p)) { Invoke-WebRequest -UseBasicParsing "$hRaw/$f.json" -OutFile $p }
    }
    $lRaw = 'https://raw.githubusercontent.com/HaydnTrigg/Liberty/ba743be1c4525c144184b674e5370796592ff5b6/Code'
    foreach ($m in 'Alchemy', 'Common', 'Content', 'DALib', 'Deformable2', 'EngBase', 'FLMaterials', 'FreeLancer', 'RP8', 'RemoteClient',
                   'RemoteServer', 'RendComp', 'Server', 'Shading', 'THORN', 'ximage') {
        $p = Join-Path $lb "$m.Code0.cpp"
        if (-not (Test-Path $p)) { Invoke-WebRequest -UseBasicParsing "$lRaw/$m/Export/AlternateNames/Code0.cpp" -OutFile $p }
    }
    node (Join-Path $PSScriptRoot 'map_ext.js') $bin $hs $lb (Join-Path $mapDir 'haydn.tsv') (Join-Path $mapDir 'liberty.tsv')
    if ($LASTEXITCODE -ne 0) { throw 'map_ext.js failed' }
    $mapDir
}
if ($Map) {
    Stop-Server
    $mapDir = Update-MapTables
    $mapLogs = Join-Path $logs 'map'
    if ($Files.Count -gt 1) { throw '-Map takes one -Files entry or none (all programs)' }
    $procArgs = if ($Files) { @('-process', $Files[0]) } else { @('-process') }
    Invoke-Headless (@($procArgs) + @('-noanalysis', '-postScript', 'FLvibedMap.java', $mapDir, $mapLogs, '-scriptPath', $PSScriptRoot)) "map_$(Get-Date -Format yyyyMMdd_HHmm)"
    "map logs: $mapLogs"
}
if ($Export) {
    Stop-Server
    $dst = if ($ExportTo) { $ExportTo } else { Join-Path $g 'export\current' }
    $null = New-Item -ItemType Directory -Force $dst
    # one headless run over all the programs: no other session's server can take the lock between them
    if ($Files.Count -gt 1) { throw '-Export takes one -Files entry or none (all programs)' }
    $procArgs = if ($Files) { @('-process', $Files[0]) } else { @('-process') }
    Invoke-Headless (@($procArgs) + @('-noanalysis', '-readOnly', '-postScript', 'FLvibedExport.java', $dst, '-scriptPath', $PSScriptRoot)) "export_$(Get-Date -Format yyyyMMdd_HHmm)"
    "exported to $dst"
}
if ($Stop) { Stop-Server }
if ($Serve) {
    node (Join-Path $PSScriptRoot 'mcp_launch.js') --server-only
    if ($LASTEXITCODE -ne 0) { throw 'the MCP server did not start (research\ghidra\logs\server.log)' }
}
if ($Check) {
    $tsv = Join-Path $g 'flexe.tsv' # written by the last seed (Update-SeedTsv)
    if (-not (Test-Path (Join-Path $g 'project\FLvibed.gpr'))) { 'ghidra: not set up (optional; tools\research\ghidra\README.md)'; exit 0 }
    $now = (node (Join-Path $PSScriptRoot 'flexe_tsv.js') 2>$null) -join "`n"
    $seeded = if (Test-Path $tsv) { (Get-Content $tsv) -join "`n" } else { '' }
    $n = @($now -split "`n" | Where-Object { $_ }).Count
    if ($now -ne $seeded) { "ghidra: the project's seed is older than core\flexe.h ($n symbols now): tools\research\ghidra\ghidra.ps1 -Seed"; exit 1 }
    $notesTsv = Join-Path $g 're_notes.tsv'
    $notesNow = (node (Join-Path $PSScriptRoot 're_notes.js') 2>$null) -join "`n"
    $notesThen = if (Test-Path $notesTsv) { (Get-Content $notesTsv -Encoding utf8) -join "`n" } else { '' }
    if ($notesNow -ne $notesThen) { "ghidra: the game facts (docs\game) changed since their notes went into the project: tools\research\ghidra\ghidra.ps1 -Seed"; exit 1 }
    "ghidra: seeded with today's flexe.h ($n symbols) and the game facts (docs\game), $(@(Get-Imported).Count) programs"
    exit 0
}
if ($Status) {
    "ghidra:   $(if (Test-Path (Join-Path $g 'ghidra_12.1.4')) { Get-GhidraHome } else { 'not installed' })"
    "imported: $((Get-Imported) -join ', ')"
    $p = @(Get-ServerProcess)
    "server:   $(if ($p) { "running (pid $($p.ProcessId -join ', '))" } else { 'not running' })"
}
