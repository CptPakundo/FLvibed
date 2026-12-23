# Backup: everything a disk failure would lose, to another drive. Local-only git with no remote is one disk failure away
# from losing everything (audit, 21 Oct 2026); a backup is not a push. Three parts, each restorable on its own:
#   1. <Name>_<stamp>.bundle  the whole repository (all branches and tags, full history) plus every stash: each entry of
#      the stash reflog rides along as refs/stashes/<n> (temporary refs, removed again after the bundle). Restore:
#      git clone <bundle> <folder>; the stashes: git -C <folder> fetch <bundle> "refs/stashes/*:refs/stashes/*", then
#      git stash apply refs/stashes/<n>.
#   2. local_<stamp>.zip      what lives outside git and exists once: the local state folder (..\.flvibed\ or
#      $env:FLVIBED_STATE_DIR, without its throw-away work\), research\saves\, the environment's CLAUDE.md, the assistant's
#      memory folder of this environment (under the user profile, found from the environment folder's path), each stash
#      as a readable patch (stashes\), and manifest.txt. Restore: unzip and copy each folder back.
#   3. archives\<path>        the packed zips that are the only copy of their content (the video catalogue's clips and
#      thumbnails, the removed lanes' notes): mirrored one to one (copied when missing or changed), never rotated: a 2 GB
#      set ten times over would buy nothing.
# The releases' symbols go along as zips, written once. -Keep keeps the newest bundles and local zips. -DryRun lists what
# would be written and writes nothing. Run from anywhere (paths resolve from this script's location).
# Destination (no machine path in the repository): -Dest, else $env:FLVIBED_BACKUP_DIR, else the first line of the
# local, git-ignored file .backup_dir in the repository root. -ShowDest prints the resolved folder and stops
# (drift_check.ps1 reads it).
param(
    [string]$Dest = '',
    [int]$Keep = 10,
    [switch]$ShowDest,
    [switch]$DryRun
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path $PSScriptRoot -Parent)             # FLvibed
$env_ = Split-Path -Parent $root                     # the environment folder
if (-not $Dest) { $Dest = $env:FLVIBED_BACKUP_DIR }
$local = Join-Path $root '.backup_dir'
if (-not $Dest -and (Test-Path $local)) { $Dest = (Get-Content $local -TotalCount 1).Trim() }
if ($ShowDest) { return $Dest }
if (-not $Dest) { throw "no backup folder: pass -Dest, set FLVIBED_BACKUP_DIR or write it into $local" }
if (-not $DryRun -and -not (Test-Path $Dest)) { New-Item -ItemType Directory -Path $Dest | Out-Null }
$stamp = Get-Date -Format 'yyyy-MM-dd_HHmm'

# --- 1. the bundle, with every stash as a ref -------------------------------------------------------------------------
$stashes = @(& git -C $root stash list --format='%H%x09%gd%x09%gs')
if ($LASTEXITCODE -ne 0) { throw 'git stash list failed' }
$file = Join-Path $Dest "FLvibed_$stamp.bundle"
if ($DryRun) {
    Write-Output "FLvibed: DRY RUN, would write $file (all refs + $($stashes.Count) stashes as refs/stashes/<n>)"
} else {
    $made = @()
    try {
        for ($i = 0; $i -lt $stashes.Count; $i++) {
            $sha = ($stashes[$i] -split "`t")[0]
            & git -C $root update-ref "refs/stashes/$i" $sha
            if ($LASTEXITCODE -ne 0) { throw "update-ref refs/stashes/$i failed" }
            $made += "refs/stashes/$i"
        }
        & git -C $root bundle create $file --all 2>&1 | Out-Null
        if ($LASTEXITCODE -ne 0) { throw 'git bundle failed' }
    } finally {
        foreach ($m in $made) { & git -C $root update-ref -d $m 2>&1 | Out-Null }
    }
    & git -C $root bundle verify $file 2>&1 | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "bundle verify failed: $file" }
    $inBundle = @(& git -C $root bundle list-heads $file | Where-Object { $_ -match ' refs/stashes/' }).Count
    if ($inBundle -ne $stashes.Count) { throw "bundle holds $inBundle of $($stashes.Count) stashes: $file" }
    $size = [math]::Round((Get-Item $file).Length / 1MB, 1)
    $head = (& git -C $root log -1 --format='%h %s').Trim()
    Write-Output "FLvibed: $file ($size MB, $($stashes.Count) stashes) at $head"
    Get-ChildItem $Dest -Filter 'FLvibed_*.bundle' | Sort-Object LastWriteTime -Descending |
        Select-Object -Skip $Keep | Remove-Item -Force
}

# --- 2. the local zip -------------------------------------------------------------------------------------------------
$state = if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path $env_ '.flvibed' }
# the assistant keeps one memory folder per working folder, named by the folder's path with every other character a '-'
$memory = Join-Path $env:USERPROFILE ('.claude\projects\' + ($env_ -replace '[^A-Za-z0-9]', '-') + '\memory')
$sources = @(
    @{ Entry = 'flvibed_state'; Path = $state; Skip = '^work(\\|$)' }
    @{ Entry = 'saves'; Path = (Join-Path $root 'research\saves'); Skip = '' }
    @{ Entry = 'memory'; Path = $memory; Skip = '' }
    @{ Entry = 'CLAUDE.md'; Path = (Join-Path $env_ 'CLAUDE.md'); Skip = '' }
)
$zip = Join-Path $Dest "local_$stamp.zip"
$manifest = [System.Collections.Generic.List[string]]::new()
$manifest.Add("FLvibed local backup $stamp; environment $env_")
if ($DryRun) {
    foreach ($s in $sources) {
        $n = if (Test-Path -LiteralPath $s.Path -PathType Leaf) { 1 } elseif (Test-Path -LiteralPath $s.Path) { @(Get-ChildItem -LiteralPath $s.Path -Recurse -File -Force).Count } else { 0 }
        Write-Output "local: DRY RUN, $($s.Entry): $n files from $($s.Path)"
    }
    Write-Output "local: DRY RUN, would write $zip (+ $($stashes.Count) stash patches)"
} else {
    Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
    $z = [System.IO.Compression.ZipFile]::Open($zip, [System.IO.Compression.ZipArchiveMode]::Create)
    $count = 0
    try {
        $put = {
            param($entryName, $srcPath)
            $e = $z.CreateEntry($entryName, [System.IO.Compression.CompressionLevel]::Optimal)
            $e.LastWriteTime = (Get-Item -LiteralPath $srcPath -Force).LastWriteTime
            # ReadWrite share: a log another tool holds open is still read, never skipped
            $in = [System.IO.File]::Open($srcPath, 'Open', 'Read', 'ReadWrite')
            $out = $e.Open()
            try { $in.CopyTo($out) } finally { $out.Dispose(); $in.Dispose() }
        }
        foreach ($s in $sources) {
            if (-not (Test-Path -LiteralPath $s.Path)) { $manifest.Add("missing: $($s.Entry) <- $($s.Path)"); Write-Warning "local: no $($s.Entry) at $($s.Path)"; continue }
            if (Test-Path -LiteralPath $s.Path -PathType Leaf) { & $put $s.Entry $s.Path; $count++; $manifest.Add("$($s.Entry) <- $($s.Path) (1 file)"); continue }
            $base = (Resolve-Path -LiteralPath $s.Path).ProviderPath.TrimEnd('\')
            $n = 0
            foreach ($f in @(Get-ChildItem -LiteralPath $base -Recurse -File -Force)) {
                $rel = $f.FullName.Substring($base.Length + 1)
                if ($s.Skip -and $rel -match $s.Skip) { continue }
                & $put ("$($s.Entry)/" + ($rel -replace '\\', '/')) $f.FullName
                $n++
            }
            $count += $n
            $manifest.Add("$($s.Entry) <- $($s.Path) ($n files)")
        }
        for ($i = 0; $i -lt $stashes.Count; $i++) {
            $p = $stashes[$i] -split "`t"
            $patch = (& git -C $root stash show -p --include-untracked --binary $p[1] 2>$null) -join "`n"
            if ($LASTEXITCODE -ne 0) { throw "git stash show failed for $($p[1])" }
            $e = $z.CreateEntry(('stashes/stash_{0:D2}.patch' -f $i))
            $w = [System.IO.StreamWriter]::new($e.Open())
            try { $w.Write("# $($p[1]) $($p[0]): $($p[2])`n# in the bundle as refs/stashes/$i`n$patch`n") } finally { $w.Dispose() }
            $manifest.Add(('stashes/stash_{0:D2}.patch' -f $i) + " <- $($p[1]) $($p[0]) $($p[2])")
        }
        $e = $z.CreateEntry('manifest.txt')
        $w = [System.IO.StreamWriter]::new($e.Open())
        try { $w.Write(($manifest -join "`r`n") + "`r`n") } finally { $w.Dispose() }
    } catch {
        $z.Dispose(); $z = $null
        Remove-Item -LiteralPath $zip -Force -ErrorAction SilentlyContinue
        throw
    } finally {
        if ($z) { $z.Dispose() }
    }
    # read it back: a zip that does not open is no backup
    $check = [System.IO.Compression.ZipFile]::OpenRead($zip)
    $entries = $check.Entries.Count; $check.Dispose()
    if ($entries -ne $count + $stashes.Count + 1) { throw "local zip holds $entries entries, expected $($count + $stashes.Count + 1): $zip" }
    Write-Output "local: $zip ($([math]::Round((Get-Item $zip).Length / 1MB, 1)) MB, $count files, $($stashes.Count) stash patches)"
    Get-ChildItem $Dest -Filter 'local_*.zip' | Sort-Object LastWriteTime -Descending |
        Select-Object -Skip $Keep | Remove-Item -Force
}

# --- 3. the single-copy archives, mirrored ----------------------------------------------------------------------------
$archives = @('research\videos\catalogue\clips', 'research\videos\catalogue\thumbs', 'research\experience')
$copied = 0; $same = 0; $bytes = 0
foreach ($a in $archives) {
    foreach ($f in @(Get-ChildItem -LiteralPath (Join-Path $root $a) -Filter '*.zip' -File -ErrorAction SilentlyContinue)) {
        $to = Join-Path $Dest (Join-Path 'archives' (Join-Path $a $f.Name))
        $t = Get-Item -LiteralPath $to -ErrorAction SilentlyContinue
        if ($t -and $t.Length -eq $f.Length -and $t.LastWriteTimeUtc -eq $f.LastWriteTimeUtc) { $same++; continue }
        if ($DryRun) { Write-Output "archives: DRY RUN, would copy $($f.FullName)"; $copied++; continue }
        New-Item -ItemType Directory -Force -Path (Split-Path $to) | Out-Null
        Copy-Item -LiteralPath $f.FullName -Destination $to -Force
        if ((Get-Item -LiteralPath $to).Length -ne $f.Length) { throw "archive copy is short: $to" }
        $copied++; $bytes += $f.Length
    }
}
Write-Output "archives: $copied copied ($([math]::Round($bytes / 1MB, 1)) MB), $same unchanged, in $(Join-Path $Dest 'archives')"

# the releases' symbols (research\game\symbols\<version>\, git-ignored: tools\build\package.ps1 files them, tools\build\crashsym.ps1 reads
# them): one zip per folder and DLL, written once and never pruned (a lost one cannot be rebuilt exactly)
foreach ($s in @(Get-ChildItem -LiteralPath (Join-Path $root 'research\game\symbols') -Directory -ErrorAction SilentlyContinue)) {
    $sdll = Join-Path $s.FullName 'FLvibed.dll'
    if (-not (Test-Path $sdll)) { continue }
    $szip = Join-Path $Dest "symbols_$($s.Name)_$((Get-FileHash $sdll -Algorithm SHA256).Hash.Substring(0, 8).ToLower()).zip"
    if (Test-Path $szip) { continue }
    if ($DryRun) { Write-Output "symbols: DRY RUN, would write $szip"; continue }
    Compress-Archive -Path (Join-Path $s.FullName '*') -DestinationPath $szip -CompressionLevel Optimal
    Write-Output "symbols: $szip ($([math]::Round((Get-Item $szip).Length / 1MB, 1)) MB)"
}
