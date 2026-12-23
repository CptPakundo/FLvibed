# gatepool.ps1 - the gate pool (audit 292_ P2, 297_; 21 Nov 2026), dot-sourced by tools\test\nets.ps1 (lends), tools\test\deploy.ps1 and
# tools\test\fldata.ps1 (admit a pool instance only to the checkout that holds its lease) and tools\test\lane.ps1 (never reserves one).
# Why: a lane's gate ran every group in turn on the lane's ONE instance (70-83 clock-minutes); main's gate ran three games.
# The pool: numbered instances kept for gate runs, never a lane's reservation and never the maintainer's (1 / 2 / 3 / 6 / 7 / 22 /
# v11nightly; flsweep -Parallel uses 31-40, the multiplayer tests 21 and 5). A run takes one for its whole length by a LEASE: the
# file pool<n>.lock in the shared slot folder (<FLvibed>\.git\flvibed_slots, beside the four game slots), held open by the run's
# nets.ps1 process with the holder's checkout written inside; Windows frees it when that process ends, however it ends. nets.ps1
# takes a lease only together with a game slot, under the slot mutex, so the pool never adds a game beyond the four-game cap.
# Byte for byte: before the run the instance's index (every folder and file: size, write time, link count, the file's identity,
# a SHA-256 of each file of its own) and a copy of its own files go to Install\gate_pool\<n>\; after the run every file is put
# back (an own file copied back, a hard link to the test install linked again, a new file removed: logs and recordings first
# kept as evidence in research\experience\gate_pool\), then the whole tree is checked against the index. A run that died
# (state "lent" with no lease held) is restored by the next lease before anything else; a restore that does not check out
# marks the instance "broken" and no lease takes it again (fails closed) until a person has looked (state.txt says how).
$script:FLGatePool = @('41', '42', '43', '44')
# never lent, whatever -Pool says (the maintainer's: tools\test\fldata.ps1 $FLOwnerInstances, tools\test\lane.ps1 $NeverInstances)
$script:FLGateNever = @('1', '2', '3', '6', '7', '22', 'v11nightly')
# Tools' own instances, never a lane's or the pool's: 45 the world tool's (tools\bench\world_mcp.js: route 1's worlds for the AI
# helpers, the maintainer's yes of 9 Dec 2026), its worlds made from whichever checkout's tool runs (main's when installed)
$script:FLToolInstances = [ordered]@{ '45' = 'the world tool (tools\bench\world_mcp.js)' }
# A lane's reservation always wins (21 Nov 2026, the verifier of 297_: main's lane.ps1, older than the pool, registered lane
# nodamage on 41; the pool lent 41 to a train twice while that lane ran a game there, and the two runs broke each other): every
# lease reads the lane registry (..\.flvibed\lanes.json) and skips a number a lane holds, named in the run's log.

# the lane registry's reservations: instance -> lane name. A missing file = no lane; a file that does not read throws (fails closed)
function Get-FLGateReserved([string]$RegistryFile) {
    $r = @{}
    if (-not $RegistryFile -or -not (Test-Path -LiteralPath $RegistryFile)) { return $r }
    $j = try { Get-Content -LiteralPath $RegistryFile -Raw | ConvertFrom-Json } catch { throw "the lane registry $RegistryFile does not read ($($_.Exception.Message)): no pool instance is lent until it does" }
    foreach ($l in @($j.lanes | Where-Object { $_ })) {
        $n = "$($l.instance)".Trim(); if (-not $n -or $n -eq 'pool') { continue }
        $k = if ($n -match '^\d{1,9}$') { "$([int]$n)" } else { $n }
        $r[$k] = "$($l.name)"
    }
    $r
}
# why a -Pool list may not be lent ('' = it may): never the maintainer's instances, never a number a lane reserves; outside a test's own
# -PoolRoot only the real pool's numbers (41-44)
function Get-FLGatePoolListRefusal([string[]]$Names, [string]$RegistryFile, [bool]$FakeRoot) {
    $res = Get-FLGateReserved $RegistryFile
    foreach ($x in $Names) {
        $k = if ("$x" -match '^\s*\d{1,9}\s*$') { "$([int]$x)" } else { "$x".Trim() }
        if ($script:FLGateNever -contains $k) { return "-Pool ${x}: the maintainer's instance ($($script:FLGateNever -join ', ')): never lent" }
        if ($res.ContainsKey($k)) { return "-Pool ${x}: lane $($res[$k]) reserves it (${RegistryFile}): never lent" }
        if (-not $FakeRoot -and $script:FLGatePool -notcontains $k) { return "-Pool ${x}: not a gate pool instance ($($script:FLGatePool -join ', ')); another list only with a test's own -PoolRoot" }
    }
    ''
}

# n as the pool names it ('041' = '41'), or '' when it is no pool instance
function Get-FLGatePoolName([string]$N, [string[]]$Pool = $script:FLGatePool) {
    $k = if ("$N" -match '^\s*\d{1,9}\s*$') { "$([int]$N)" } else { "$N".Trim() }
    if ($Pool -contains $k) { $k } else { '' }
}
# the shared slot folder of the repository a checkout belongs to (every lane is a worktree of it), as nets.ps1 computes it
function Get-FLGateLeaseDir([string]$CheckoutRoot) {
    $c = "$(& git -C $CheckoutRoot rev-parse --path-format=absolute --git-common-dir 2>$null)".Trim()
    if ($LASTEXITCODE -eq 0 -and $c) { Join-Path ([IO.Path]::GetFullPath($c)) 'flvibed_slots' } else { Join-Path ([IO.Path]::GetTempPath()) 'flvibed_slots' }
}
# who holds pool instance n's lease: '' = nobody (free), else the holder's checkout ('?' when held but unreadable)
function Get-FLGateLeaseHolder([string]$N, [string]$LeaseDir) {
    $p = Join-Path $LeaseDir "pool$N.lock"
    if (-not (Test-Path -LiteralPath $p)) { return '' }
    try { $h = [IO.File]::Open($p, 'Open', 'ReadWrite', 'Read'); $h.Close(); return '' } catch { }
    try { $r = [IO.File]::Open($p, 'Open', 'Read', 'ReadWrite'); $sr = [IO.StreamReader]::new($r); $t = $sr.ReadToEnd(); $sr.Close(); if ($t.Trim()) { $t.Trim() } else { '?' } } catch { '?' }
}
# why checkout $CheckoutRoot may not use pool instance n now ('' = it holds the lease); for deploy.ps1 and Get-FLInstanceRefusal
function Get-FLGateLeaseRefusal([string]$N, [string]$CheckoutRoot, [string]$LeaseDir = '') {
    if (-not $LeaseDir) { $LeaseDir = Get-FLGateLeaseDir $CheckoutRoot }
    $holder = Get-FLGateLeaseHolder $N $LeaseDir
    $here = [IO.Path]::GetFullPath($CheckoutRoot).TrimEnd('\')
    if (-not $holder) { return "instance $N is the gate pool's (tools\test\gatepool.ps1): only a run of tools\test\nets.ps1 that holds its lease uses it, and none does now (run the nets through nets.ps1 with -Instance {I} and no -Instance of your own)" }
    if ($holder -eq '?' -or [IO.Path]::GetFullPath($holder).TrimEnd('\') -ine $here) { return "instance $N is lent to $holder by the gate pool (tools\test\gatepool.ps1): not this checkout's ($here)" }
    ''
}

# nets.ps1, inside the slot mutex: the first pool instance that is free (no lease held, not broken, not the maintainer's, reserved by no
# lane in $RegistryFile, no game of it running from any checkout) leased to $Holder: @{ N; Handle } (keep the handle open for the
# run), or $null when none is. $script:FLGateSkipped: the numbers a lane reserves, "n (lane x)", for the run's log.
$script:FLGateSkipped = @()
function Enter-FLGateLease([string]$LeaseDir, [string]$Holder, [string]$StoreRoot, [string[]]$Pool = $script:FLGatePool, [string]$RegistryFile = '') {
    $null = [IO.Directory]::CreateDirectory($LeaseDir)
    $res = Get-FLGateReserved $RegistryFile   # (throws on an unreadable registry: nothing is lent)
    $script:FLGateSkipped = @()
    $games = @(Get-Process Freelancer -ErrorAction SilentlyContinue | ForEach-Object { $_.Path } | Where-Object { $_ })
    foreach ($n in $Pool) {
        if ($script:FLGateNever -contains "$n") { continue }
        if ($res.ContainsKey("$n")) { $script:FLGateSkipped += "$n (lane $($res["$n"]))"; continue }
        if ((Get-FLGateState (Join-Path $StoreRoot $n)) -like 'broken*') { continue }
        if (@($games | Where-Object { $_ -match ('\\Install\\instances\\' + [regex]::Escape($n) + '\\') }).Count) { continue }
        $p = Join-Path $LeaseDir "pool$n.lock"
        $h = try { [IO.File]::Open($p, 'OpenOrCreate', 'ReadWrite', 'Read') } catch { $null }
        if (-not $h) { continue }
        $h.SetLength(0); $b = [Text.Encoding]::UTF8.GetBytes($Holder); $h.Write($b, 0, $b.Length); $h.Flush()
        return [pscustomobject]@{ N = $n; Handle = $h }
    }
    $null
}
# one line per pool instance: its lease holder and its state (lane.ps1 status)
function Get-FLGatePoolStatus([string]$LeaseDir, [string]$StoreRoot, [string[]]$Pool = $script:FLGatePool, [string]$RegistryFile = '') {
    $res = try { Get-FLGateReserved $RegistryFile } catch { @{} }
    foreach ($n in $Pool) {
        $h = Get-FLGateLeaseHolder $n $LeaseDir; $s = Get-FLGateState (Join-Path $StoreRoot $n)
        "pool instance ${n}: " + $(if ($h) { "lent to $h" } else { 'free' }) + $(if ($s) { "; state $($s -replace "`t", ' ')" } else { '; never lent' }) +
            $(if ($res.ContainsKey("$n")) { "; RESERVED by lane $($res["$n"]): never lent while it is (remove or move that lane)" } else { '' })
    }
}
# the end of a run on a lent instance: a game a net left is closed; one that ended by itself in the meantime is no error (21 Nov
# 2026, the verifier of 297_: Stop-Process on a game that had just exited threw "Cannot find a process", turned a passing run into
# exit 1 and left the instance lent). -> what happened, for the log
function Stop-FLGateGame($Proc) {
    if (-not $Proc) { return 'no game' }
    try { if ($Proc.HasExited) { return "pid $($Proc.Id) had ended by itself" } } catch { return 'the game had ended by itself' }
    Stop-Process -Id $Proc.Id -Force -ErrorAction SilentlyContinue
    try { $null = $Proc.WaitForExit(30000) } catch { }
    $gone = try { $Proc.HasExited } catch { $true }
    if ($gone) { "pid $($Proc.Id) closed" } else { throw "the game pid $($Proc.Id) on the lent instance does not end" }
}

# ---------------------------------------------------------------- the instance's files: index, copy, put back
# (compiled on first use only: deploy.ps1, fldata.ps1 and lane.ps1 load this file for the lease test alone, and a C# compile at
# every harness load cost seconds a start; the selftest's slot-wait case lost its margin to it)
function Initialize-FLGateFs {
    if ('FLGateFs' -as [type]) { return }
    Add-Type -TypeDefinition @'
using System;
using System.IO;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;
public static class FLGateFs {
  [StructLayout(LayoutKind.Sequential)] struct Info { public uint attr, c1, c2, a1, a2, w1, w2, vol, sizeHi, sizeLo, links, idxHi, idxLo; }
  [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
  static extern SafeFileHandle CreateFileW(string name, uint access, uint share, IntPtr sec, uint disp, uint flags, IntPtr tmpl);
  [DllImport("kernel32.dll", SetLastError = true)] static extern bool GetFileInformationByHandle(SafeFileHandle h, out Info info);
  [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)] static extern bool CreateHardLinkW(string link, string target, IntPtr sec);
  static string L(string p) { return p.StartsWith(@"\\?\") ? p : @"\\?\" + p; }
  // the file's identity (volume + file index: equal for every hard link of one file) and its link count
  public static string Id(string path, out uint links) {
    using (var h = CreateFileW(L(path), 0x80, 7, IntPtr.Zero, 3, 0x02000000 | 0x00200000, IntPtr.Zero)) {
      if (h.IsInvalid) throw new IOException("cannot open " + path + " (error " + Marshal.GetLastWin32Error() + ")");
      Info i;
      if (!GetFileInformationByHandle(h, out i)) throw new IOException("cannot read " + path + " (error " + Marshal.GetLastWin32Error() + ")");
      links = i.links;
      return i.vol.ToString("X8") + ":" + i.idxHi.ToString("X8") + i.idxLo.ToString("X8");
    }
  }
  public static void HardLink(string link, string target) {
    if (!CreateHardLinkW(L(link), L(target), IntPtr.Zero)) throw new IOException("cannot link " + link + " -> " + target + " (error " + Marshal.GetLastWin32Error() + ")");
  }
  // every folder and file below root: "rel \t D|F \t length \t write time (UTC ticks) \t links \t identity"; a reparse point throws
  public static List<string> Walk(string root) {
    var list = new List<string>(); var st = new Stack<string>(); st.Push(root);
    var opt = new EnumerationOptions { RecurseSubdirectories = false, AttributesToSkip = 0, IgnoreInaccessible = false };
    while (st.Count > 0) {
      string d = st.Pop();
      foreach (var e in new DirectoryInfo(d).EnumerateFileSystemInfos("*", opt)) {
        if ((e.Attributes & FileAttributes.ReparsePoint) != 0) throw new IOException("a reparse point inside the instance: " + e.FullName);
        string rel = e.FullName.Substring(root.Length + 1);
        if (e is DirectoryInfo) { list.Add(rel + "\tD\t0\t0\t0\t"); st.Push(e.FullName); }
        else { var f = (FileInfo)e; uint links; string id = Id(f.FullName, out links); list.Add(rel + "\tF\t" + f.Length + "\t" + f.LastWriteTimeUtc.Ticks + "\t" + links + "\t" + id); }
      }
    }
    return list;
  }
}
'@
}
function Get-FLGateSha([string]$Path) {
    $s = [IO.File]::Open($Path, 'Open', 'Read', 'ReadWrite')
    try { [BitConverter]::ToString([Security.Cryptography.SHA256]::HashData($s)) -replace '-', '' } finally { $s.Dispose() }
}
function Get-FLGateWalk([string]$Root) {   # rel -> @{ Kind; Len; Time; Links; Id }
    Initialize-FLGateFs
    $m = [Collections.Generic.Dictionary[string, object]]::new([StringComparer]::OrdinalIgnoreCase)
    if (-not (Test-Path -LiteralPath $Root)) { return , $m }
    foreach ($l in [FLGateFs]::Walk(([IO.Path]::GetFullPath($Root).TrimEnd('\')))) {
        $f = $l -split "`t"
        $m[$f[0]] = [pscustomobject]@{ Kind = $f[1]; Len = [long]$f[2]; Time = [long]$f[3]; Links = [int]$f[4]; Id = $f[5] }
    }
    , $m
}
# Before the index: every file under the lent instance's EXE\ that is still a hard link of the test install, but the game's own
# programs (.exe / .dll), becomes the instance's own copy, the same bytes and time. A game, ReShade or a harness step that writes such
# a file in place would write THROUGH the link into the install and every other instance (21 Nov 2026, the first real pool run:
# EXE\FLvibed.build.txt, which deploy wrote in place - the stamp the exit watcher's -Build reads, deploy.ps1:489; the preflight reads
# the checkout's build\<cfg>\build_info.txt, nets.ps1:166 -; ReShade.ini, gls_workaround.txt and EXE\FLvibed\*.tsv are linked the same way;
# outside the pool, tools\test\fldata.ps1 Split-FLInstanceOwnLinks gives a lane's instance its own copies of what a game or a tool writes).
# Only link identity changes; the restore then puts back these own copies byte for byte. -> the number of files split off
function Split-FLGateLinks([string]$ExeDir) {
    if (-not (Test-Path -LiteralPath $ExeDir)) { return 0 }
    Initialize-FLGateFs
    $n = 0
    foreach ($l in [FLGateFs]::Walk(([IO.Path]::GetFullPath($ExeDir).TrimEnd('\')))) {
        $f = $l -split "`t"
        if ($f[1] -ne 'F' -or [int]$f[4] -le 1 -or $f[0] -match '\.(exe|dll)$') { continue }
        $p = Join-Path $ExeDir $f[0]; $tmp = "$p.gatepool_split"
        [IO.File]::Copy($p, $tmp, $true); [IO.File]::Delete($p); [IO.File]::Move($tmp, $p); $n++
    }
    $n
}
# The exit watcher (tools\test\flexitwatch.ps1, started by deploy.ps1 for every game, detached) appends its line to
# <instance>\...\EXE\logs\game_exits.log a moment AFTER the game ends. A game closed just before a restore (Stop-FLGateGame) left
# that line to land during or after the restore: the check then found "extra logs\game_exits.log", or the file appeared after the
# restore and the next lease took it for a difference (30 Nov 2026: pool 43 broken so). So the restore first waits for every
# watcher whose command line names a file under $Root to end (it ends by itself once its game is gone). A watcher that does not
# end means its game still lives: throws (fails closed, the restore does not run). -> the number of watchers waited for
function Wait-FLGateExitWatchers([string]$Root, [int]$TimeoutSec = 30) {
    $prefix = [IO.Path]::GetFullPath($Root).TrimEnd('\') + '\'
    $sw = [Diagnostics.Stopwatch]::StartNew(); $seen = @{}
    while ($true) {
        $live = @(Get-CimInstance Win32_Process -Filter "Name = 'pwsh.exe' OR Name = 'powershell.exe'" -ErrorAction Stop |
            Where-Object { $_.CommandLine -and $_.CommandLine.IndexOf('flexitwatch.ps1', [StringComparison]::OrdinalIgnoreCase) -ge 0 -and $_.CommandLine.IndexOf($prefix, [StringComparison]::OrdinalIgnoreCase) -ge 0 })
        foreach ($l in $live) { $seen[$l.ProcessId] = 1 }
        if (-not $live.Count) { return $seen.Count }
        if ($sw.Elapsed.TotalSeconds -gt $TimeoutSec) { throw "the exit watcher(s) of a game on $Root still run after $TimeoutSec s (pid $(($live | ForEach-Object ProcessId) -join ', ')): a game still lives there; not restored" }
        Start-Sleep -Milliseconds 100
    }
}
function Set-FLGateState([string]$Store, [string]$State) {
    $null = [IO.Directory]::CreateDirectory($Store)
    [IO.File]::WriteAllText((Join-Path $Store 'state.txt'), "$State`t$(Get-Date -Format s)`n")
}
function Get-FLGateState([string]$Store) {
    $p = Join-Path $Store 'state.txt'
    if (-not (Test-Path -LiteralPath $p)) { return '' }
    "$(Get-Content -LiteralPath $p -TotalCount 1)".Trim()
}
function Clear-FLGateFolder([string]$Dir) {   # our own store folder: plain files only (no reparse point: Walk throws first)
    if (-not (Test-Path -LiteralPath $Dir)) { return }
    Initialize-FLGateFs
    $null = [FLGateFs]::Walk(([IO.Path]::GetFullPath($Dir).TrimEnd('\')))
    foreach ($f in [IO.Directory]::EnumerateFiles($Dir, '*', [IO.SearchOption]::AllDirectories)) { [IO.File]::SetAttributes($f, [IO.FileAttributes]::Normal) }
    [IO.Directory]::Delete($Dir, $true)
}
# Before a run: the index of $Root (Install\instances\<n>) and a copy of every file of its own (link count 1) into $Store.
function Save-FLGateInstance([string]$Root, [string]$Store, [string]$Holder) {
    Set-FLGateState $Store 'snapshotting'
    $own = Join-Path $Store 'own'; Clear-FLGateFolder $own
    $w = Get-FLGateWalk $Root
    $lines = [Collections.Generic.List[string]]::new(); $bytes = [long]0; $n = 0
    foreach ($rel in $w.Keys) {
        $e = $w[$rel]; $sha = ''
        if ($e.Kind -eq 'F' -and $e.Links -le 1) {
            $src = Join-Path $Root $rel; $dst = Join-Path $own $rel
            $null = [IO.Directory]::CreateDirectory((Split-Path $dst -Parent)); [IO.File]::Copy($src, $dst, $true)
            $sha = Get-FLGateSha $dst; $bytes += $e.Len; $n++
        }
        $lines.Add("$($e.Kind)`t$rel`t$($e.Len)`t$($e.Time)`t$($e.Links)`t$($e.Id)`t$sha")
    }
    [IO.File]::WriteAllLines((Join-Path $Store 'index.tsv'), $lines)
    Set-FLGateState $Store "lent`t$Holder"
    "$($w.Count) entries, $n own files ($([math]::Round($bytes / 1MB, 1)) MB) copied"
}
# After a run: puts $Root back as the index says, keeps the run's new and changed files (but SAVE\) in $Evidence, then checks the
# whole tree. $InstallRoot: the test install's folder above `Freelancer HD Edition` (a hard link in the instance points into it).
# -> @{ Ok; Detail }; Ok = $false marks the instance broken.
function Restore-FLGateInstance([string]$Root, [string]$Store, [string]$InstallRoot, [string]$Evidence) {
    $res = [pscustomobject]@{ Ok = $false; Detail = '' }
    try {
        $ix = Join-Path $Store 'index.tsv'
        if (-not (Test-Path -LiteralPath $ix)) { throw "no index ($ix)" }
        $null = Wait-FLGateExitWatchers $Root   # before the first walk: a late game_exits.log line must be in it (and kept as evidence)
        $want = [Collections.Generic.Dictionary[string, object]]::new([StringComparer]::OrdinalIgnoreCase)
        foreach ($l in [IO.File]::ReadAllLines($ix)) {
            if (-not $l) { continue }
            $f = $l -split "`t"
            $want[$f[1]] = [pscustomobject]@{ Kind = $f[0]; Len = [long]$f[2]; Time = [long]$f[3]; Links = [int]$f[4]; Id = $f[5]; Sha = $f[6] }
        }
        $own = Join-Path $Store 'own'
        $now = Get-FLGateWalk $Root
        $kept = 0; $removed = 0; $copied = 0; $linked = 0
        # 1. the run's new or changed files, as evidence (not SAVE\: the saves a net writes are its fixtures)
        foreach ($rel in $now.Keys) {
            $e = $now[$rel]; if ($e.Kind -ne 'F') { continue }
            $w = if ($want.ContainsKey($rel)) { $want[$rel] } else { $null }
            if ($w -and $w.Kind -eq 'F' -and $w.Len -eq $e.Len -and $w.Time -eq $e.Time -and ($w.Links -le 1 -or $w.Id -eq $e.Id)) { continue }
            if ($rel -match '(^|\\)SAVE\\') { continue }
            if ($Evidence) { $dst = Join-Path $Evidence $rel; $null = [IO.Directory]::CreateDirectory((Split-Path $dst -Parent)); [IO.File]::Copy((Join-Path $Root $rel), $dst, $true); $kept++ }
        }
        # 2. what the index does not hold goes (files first, then folders deepest first)
        foreach ($rel in @($now.Keys | Where-Object { $now[$_].Kind -eq 'F' -and -not ($want.ContainsKey($_) -and $want[$_].Kind -eq 'F') })) {
            $p = Join-Path $Root $rel; [IO.File]::SetAttributes($p, [IO.FileAttributes]::Normal); [IO.File]::Delete($p); $removed++
        }
        foreach ($rel in @($now.Keys | Where-Object { $now[$_].Kind -eq 'D' -and -not ($want.ContainsKey($_) -and $want[$_].Kind -eq 'D') } | Sort-Object { $_.Length } -Descending)) {
            [IO.Directory]::Delete((Join-Path $Root $rel), $false); $removed++
        }
        # 3. what the index holds comes back as it was
        foreach ($rel in @($want.Keys | Where-Object { $want[$_].Kind -eq 'D' } | Sort-Object { $_.Length })) { $null = [IO.Directory]::CreateDirectory((Join-Path $Root $rel)) }
        foreach ($rel in @($want.Keys | Where-Object { $want[$_].Kind -eq 'F' })) {
            $w = $want[$rel]; $p = Join-Path $Root $rel
            $e = if ($now.ContainsKey($rel) -and $now[$rel].Kind -eq 'F') { $now[$rel] } else { $null }
            if ($w.Links -gt 1) {
                if ($e -and $e.Id -eq $w.Id) {
                    if ($e.Len -ne $w.Len -or $e.Time -ne $w.Time) { throw "$rel is a hard link into the test install and was written THROUGH it (size / time changed): the install's own file changed too; not restorable here" }
                    continue
                }
                $t = Join-Path $InstallRoot $rel; $tl = [uint32]0
                if (-not (Test-Path -LiteralPath $t)) { throw "$rel was a hard link of $t, which is gone" }
                if ([FLGateFs]::Id($t, [ref]$tl) -ne $w.Id) { throw "$rel was a hard link of $t, which is another file now (replaced in the install)" }
                if ($e) { [IO.File]::SetAttributes($p, [IO.FileAttributes]::Normal); [IO.File]::Delete($p) }
                [FLGateFs]::HardLink($p, $t); $linked++
            } else {
                if ($e -and $e.Links -le 1 -and $e.Len -eq $w.Len -and $e.Time -eq $w.Time -and (Get-FLGateSha $p) -eq $w.Sha) { continue }
                if ($e) { [IO.File]::SetAttributes($p, [IO.FileAttributes]::Normal); [IO.File]::Delete($p) }
                [IO.File]::Copy((Join-Path $own $rel), $p, $false); $copied++
            }
        }
        # 4. the check: the same paths, every own file's bytes (SHA-256) and time, every link the same file as before
        $after = Get-FLGateWalk $Root; $bad = [Collections.Generic.List[string]]::new()
        foreach ($rel in $after.Keys) { if (-not $want.ContainsKey($rel)) { $bad.Add("extra $rel") } }
        foreach ($rel in $want.Keys) {
            $w = $want[$rel]
            if (-not $after.ContainsKey($rel)) { $bad.Add("missing $rel"); continue }
            $a = $after[$rel]
            if ($a.Kind -ne $w.Kind) { $bad.Add("kind $rel"); continue }
            if ($w.Kind -ne 'F') { continue }
            if ($a.Len -ne $w.Len -or $a.Time -ne $w.Time) { $bad.Add("size/time $rel"); continue }
            if ($w.Links -gt 1) { if ($a.Id -ne $w.Id) { $bad.Add("link $rel") } }
            elseif ($a.Links -gt 1 -or (Get-FLGateSha (Join-Path $Root $rel)) -ne $w.Sha) { $bad.Add("bytes $rel") }
        }
        if ($bad.Count) { throw "the check after the restore found $($bad.Count) difference(s): $(($bad | Select-Object -First 5) -join '; ')" }
        $res.Ok = $true
        $res.Detail = "restored byte for byte and checked: $($want.Count) entries; $copied copied back, $linked linked again, $removed removed" + $(if ($kept) { "; $kept new or changed file(s) kept in $Evidence" } else { '' })
    } catch { $res.Detail = "$($_.Exception.Message)" }
    if ($res.Ok) { Set-FLGateState $Store 'restored' } else { Set-FLGateState $Store "broken`t$($res.Detail) (look at the instance; when it is right again, delete $(Join-Path $Store 'state.txt') and the next lease indexes it afresh)" }
    $res
}
