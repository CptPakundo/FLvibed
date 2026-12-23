# The player's round trip with the real Setups and the real game (audit 164_ bundle 13 idea 1, 17 Nov 2026). Every
# other setup test (tools\setup\test_setup.ps1) runs on folders whose Freelancer.exe is two bytes, so the game never
# starts there; the new-player net (tests\game\new_player.ps1) starts the real game but from the zip, on a clean copy only.
# This runs what every existing player does at a release, on a THROWAWAY copy of the clean HD Edition 0.7.1 test install:
#   A. the previous release's own Setup installs (default 0.4.8: build\package\FLvibed-<From>-Setup.exe, found in this
#      checkout or the main one; never downloaded); the game starts (background, muted, never fullscreen) to the main
#      menu, the first-start card opens and B closes it, a save is loaded and the game saves (FLvibed tags it in
#      EXE\FLvibed\saves.ini); the log: no refused symbol, 0 unresolved, no error line, no crash note
#   B. this checkout's Setup (build\setup\FLvibed-Setup.exe) updates over it: the player's settings files and save tags
#      are byte-identical after the Setup, the DLL is this build's; the game starts (with the first-start card once when
#      -From is older than 0.5.0, else without), loads A's save, saves; settings: when -From is older than 0.5.0, each settings file (FLvibed.ini, FLController.ini,
#      FLSubtitles.ini) that stood before B stands beside it as <name>.before-0.5.0, byte-identical, and the fresh file
#      exists (core\settings_reset.h); from 0.5.0 on, no settings reset (every key line of FLController.ini / FLvibed.ini
#      before is still there); the log
#   C. the previous release's Setup again over it (the downgrade a player does to go back): the DLL is the old one, the
#      settings kept; the game starts with no card, loads B's save (written by this build); the log
#   D. this checkout's Setup again, then the installed uninstaller (EXE\FLvibed\Uninstall FLvibed.exe /uninstall /quiet,
#      the settings removed): EXE's file list equals the one before A, dacom.ini byte-identical, the installed-apps entry
#      gone; what is new in SAVE\ is listed (the game's own saves stay, as the README says); no hard-linked file of the
#      test install was written through
# The throwaway copy (default <checkout>\scratch\round_trip_game): EXE\ and SAVE\ copied (EXE without FLvibed's files and
# logs, dacom.ini without its FLvibed.dll line; SAVE with PerfOptions.ini, UserKeyMap.ini and the one save -Save), the
# rest hard-linked (DATA, DLLS: never written by the game). Deleted at the end unless -Keep.
# REFUSES (exit 1, nothing touched) a -Work path inside any Install\instances\ (lanes share Install through a junction:
# an uninstall there would damage other lanes), the test install itself, or C:\Games (the maintainer's games), also through a
# junction on the way; a -Work folder that exists without this tool's marker; a -Channel that tests\game\new_player.ps1's
# instance guard refuses (Get-FLInstanceRefusal: the channel number is the debug channel's, Local\FLControllerShm_<n>).
# Usage (PowerShell tool): tools\setup\round_trip.ps1 -Channel <your lane's instance> [-From 0.4.8] [-FromSetup <exe>]
#   [-Save Save0e2b.fl] [-Work <folder>] [-Keep]       tools\setup\round_trip.ps1 -SelfTest   (the path guard only, no game)
# Evidence: the main checkout's research\experience\runs\round_trip\<stamp>\ (report.txt, the logs, frames, file lists).
param([string]$Channel = '', [string]$From = '0.4.8', [string]$FromSetup = '', [string]$NewSetup = '', [string]$Save = 'Save0e2b.fl',
      [string]$Work = '', [switch]$Keep, [switch]$SelfTest)
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$common = "$(git -C $root rev-parse --path-format=absolute --git-common-dir 2>$null)"
$mainRoot = if ($common) { Split-Path ([IO.Path]::GetFullPath($common)) -Parent } else { $root }
$rtState = if ($env:FLVIBED_STATE_DIR) { $env:FLVIBED_STATE_DIR } else { Join-Path (Split-Path $mainRoot -Parent) '.flvibed' }   # (CONTRIBUTING.md "Local state")

# ---------------------------------------------------------------- the path guard
# '' when the throwaway may live at $Path, else why not. Checked on the full path and on every junction / link on the way
# (resolved to its target): a path under a lane's Install junction is the main install's instances.
function Get-RoundTripRefusal([string]$Path) {
    if (-not $Path) { return 'no path' }
    $full = [IO.Path]::GetFullPath($Path).TrimEnd('\')
    $why = { param($p)
        $q = $p.TrimEnd('\') + '\'
        if ($q -match '(?i)^[A-Z]:\\Games\\') { return "$p is under C:\Games (the maintainer's games)" }
        if ($q -match '(?i)\\Install\\instances\\') { return "$p is inside Install\instances (shared by every lane through the Install junction)" }
        if ($q -match '(?i)\\Install\\Freelancer HD Edition\\') { return "$p is inside the test install (Install\Freelancer HD Edition)" }
        if ($q -match '(?i)^[A-Z]:\\$') { return "$p is a drive root" }
        ''
    }
    $w = & $why $full; if ($w) { return $w }
    # every existing ancestor that is a junction or a link: its target with the rest of the path
    $cur = $full
    while ($cur -and $cur.Length -gt 3) {
        $it = Get-Item -LiteralPath $cur -Force -ErrorAction SilentlyContinue
        if ($it -and $it.LinkType -in 'Junction', 'SymbolicLink') {
            $t = "$(@($it.Target)[0])"
            if (-not [IO.Path]::IsPathRooted($t)) { $t = Join-Path (Split-Path $cur -Parent) $t }
            $w = & $why ($t.TrimEnd('\') + $full.Substring($cur.Length))
            if ($w) { return "through the link $cur -> $t`: $w" }
        }
        $cur = Split-Path $cur -Parent
    }
    ''
}
if ($SelfTest) {
    $bad = 0
    $cases = @(
        @('C:\Games\Freelancer HD Edition', $true), @('c:\games\x', $true), @('C:\', $true),
        @((Join-Path $root 'Install\instances\16\Freelancer HD Edition'), $true), @((Join-Path $mainRoot 'Install\instances\9'), $true),
        @((Join-Path $root 'Install\Freelancer HD Edition'), $true), @((Join-Path $root 'Install\instances\..\instances\4'), $true),
        @((Join-Path $rtState 'work\round_trip_game'), $false), @((Join-Path $env:TEMP 'rt_game'), $false))
    # a junction to Install\instances on the way is refused too (a lane's Install junction is one)
    $j = Join-Path $env:TEMP "rt_selftest_$PID"
    $inst = Join-Path $mainRoot 'Install\instances'
    if (Test-Path -LiteralPath $inst) { $null = New-Item -ItemType Junction -Path $j -Target $inst; $cases += , @((Join-Path $j '16\game'), $true) }
    try {
        foreach ($c in $cases) {
            $r = Get-RoundTripRefusal $c[0]
            $ok = [bool]$r -eq $c[1]
            "{0,-4} {1} -> {2}" -f $(if ($ok) { 'ok' } else { 'FAIL' }), $c[0], $(if ($r) { "refused: $r" } else { 'allowed' })
            if (-not $ok) { $bad++ }
        }
    } finally { if (Test-Path -LiteralPath $j) { [IO.Directory]::Delete($j) } }
    if ($bad) { "round_trip selftest: FAIL ($bad)"; exit 1 } else { 'round_trip selftest: PASS'; exit 0 }
}

# the no-games mode (tools\test\nogames.ps1): the round trip starts the game; -SelfTest above starts none and still runs
. (Join-Path $root 'tools\test\nogames.ps1'); Assert-FLGamesAllowed 'tools\setup\round_trip.ps1'
if (-not $Work) { $Work = Join-Path $rtState 'work\round_trip_game' }
$Work = [IO.Path]::GetFullPath($Work)
$why = Get-RoundTripRefusal $Work
if ($why) { "round_trip: REFUSED, nothing touched: $why"; exit 1 }
$marker = '.flvibed_round_trip'
if ((Test-Path -LiteralPath $Work) -and -not (Test-Path -LiteralPath (Join-Path $Work $marker))) { "round_trip: REFUSED, nothing touched: $Work exists and is not this tool's folder (no $marker)"; exit 1 }
if (-not $Channel) { 'round_trip: REFUSED: -Channel <n> (your lane''s instance number: the game''s debug channel)'; exit 1 }
$env:FLVIBED_INSTANCE = "$Channel"
. (Join-Path $root 'tools\test\harness\flctl.ps1')
. (Join-Path $root 'tools\test\harness\flsub.ps1')
$refusal = Get-FLInstanceRefusal -Instance $Channel -CheckoutRoot $root
if ($refusal) { "round_trip: REFUSED, nothing touched: $refusal"; exit 1 }
if (-not $NewSetup) { $NewSetup = Join-Path $root 'build\setup\FLvibed-Setup.exe' }
if (-not $FromSetup) {
    $FromSetup = @((Join-Path $root "build\package\FLvibed-$From-Setup.exe"), (Join-Path $mainRoot "build\package\FLvibed-$From-Setup.exe")) |
        Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
}
if (-not $FromSetup -or -not (Test-Path -LiteralPath $FromSetup)) { throw "no FLvibed-$From-Setup.exe in build\package of this checkout or the main one (-FromSetup <exe>; never downloaded)" }
if (-not (Test-Path -LiteralPath $NewSetup)) { throw "no $NewSetup (buildlock.ps1 release, then buildlock.ps1 setup)" }
$fromVer = (Get-Item -LiteralPath $FromSetup).VersionInfo.ProductVersion
$newDll = Join-Path $root 'build\release\FLvibed.dll'
$src = Join-Path $mainRoot 'Install\Freelancer HD Edition'
if (-not (Test-Path -LiteralPath (Join-Path $src 'EXE\Freelancer.exe'))) { throw "no test install at $src" }
$srcSave = Join-Path $src "SAVE\Accts\SinglePlayer\$Save"
if (-not (Test-Path -LiteralPath $srcSave)) { throw "no save $Save in the test install's SAVE\Accts\SinglePlayer" }

# The harness reads the game's folder from Get-FLInstallDir: here, the throwaway copy (this script's scope only)
function Get-FLInstallDir { $Work }
$script:FLInstallDir = $Work
$exe = Join-Path $Work 'EXE'

$stamp = Get-Date -Format yyyyMMdd_HHmmss
$dir = Join-Path $mainRoot "research\experience\runs\round_trip\$stamp"
New-Item -ItemType Directory -Force $dir | Out-Null
$report = Join-Path $dir 'report.txt'
# (to the host, not the pipeline: Play returns the save's name, and a pipeline line would join it)
function Say([string]$s) { Write-Host $s; Add-Content -LiteralPath $report $s }
$bad = [Collections.Generic.List[string]]::new()
function Check($ok, [string]$what) { $ok = [bool]@($ok | Where-Object { $_ }).Count; Say ("{0,-4} {1}" -f $(if ($ok) { 'ok' } else { 'FAIL' }), $what); if (-not $ok) { $bad.Add($what) } }
function Info([string]$s) { Say "info $s" }
function Shot([string]$name) { try { $null = Save-FLShot -Name $name -Dir $dir; Info "frame $name" } catch { Info "frame $name not taken: $_" } }
function EntryKeys { @(Get-ChildItem 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall' -ErrorAction SilentlyContinue | Where-Object { $_.PSChildName -like 'FLvibed-*' }) }
function MyEntry { @(EntryKeys | Where-Object { "$((Get-ItemProperty -LiteralPath $_.PSPath -ErrorAction SilentlyContinue).QuietUninstallString)" -like "*$Work*" }) }
function RunSetup([string]$setupExe, [string[]]$argv) {
    $p = Start-Process -FilePath $setupExe -ArgumentList $argv -PassThru -WindowStyle Hidden; $p.WaitForExit(); $p.ExitCode
}
function Rel([string]$base, $items) { @($items | ForEach-Object { $_.FullName.Substring($base.Length + 1) } | Sort-Object) }
function Snapshot([string]$sub) {
    $b = Join-Path $Work $sub; $h = [ordered]@{}
    foreach ($f in Get-ChildItem -LiteralPath $b -Recurse -File -Force | Sort-Object FullName) { $h[$f.FullName.Substring($b.Length + 1)] = (Get-FileHash -LiteralPath $f.FullName).Hash }
    $h
}
function Stop-Game {
    $p = Get-FLGameProcess
    if ($p) { $p | Stop-Process -Force -ErrorAction SilentlyContinue; $p | Wait-Process -Timeout 20 -ErrorAction SilentlyContinue }
    # the DLL stays locked a moment after the process ends
    $dll = Join-Path $exe 'FLvibed.dll'; $sw = [Diagnostics.Stopwatch]::StartNew()
    while ((Test-Path -LiteralPath $dll) -and $sw.Elapsed.TotalSeconds -lt 20) { try { [IO.File]::Open($dll, 'Open', 'ReadWrite', 'None').Dispose(); break } catch { Start-Sleep -Milliseconds 200 } }
}
if (-not ('FLVRoundTrip' -as [type])) {
    Add-Type @'
using System; using System.Runtime.InteropServices; using System.Text;
public static class FLVRoundTrip {
  [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct STARTUPINFO {
    public int cb; public string r, d, t; public int x, y, w, h, cx, cy, fill, flags; public short show, r2;
    public IntPtr r3, i, o, e; }
  [StructLayout(LayoutKind.Sequential)] struct PROCESS_INFORMATION { public IntPtr hp, ht; public int pid, tid; }
  [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool CreateProcess(
    string app, string cmd, IntPtr pa, IntPtr ta, bool inherit, int flags, IntPtr env, string dir,
    ref STARTUPINFO si, out PROCESS_INFORMATION pi);
  [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
  // the first window shown inactive (SW_SHOWNOACTIVATE): the game does not take the focus (tools\test\deploy.ps1's start)
  public static int StartInactive(string exe, string dir) {
    var si = new STARTUPINFO(); si.cb = Marshal.SizeOf(si); si.flags = 1; si.show = 4;
    PROCESS_INFORMATION pi;
    if (!CreateProcess(exe, null, IntPtr.Zero, IntPtr.Zero, false, 0, IntPtr.Zero, dir, ref si, out pi))
      throw new System.ComponentModel.Win32Exception();
    CloseHandle(pi.hp); CloseHandle(pi.ht); return pi.pid;
  }
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr p, EnumProc f, IntPtr l);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  public static bool MoviePlaying(IntPtr game) {
    bool found = false;
    EnumChildWindows(game, (h, l) => { var s = new StringBuilder(64); GetClassName(h, s, 64);
      if (s.ToString() == "VideoRenderer") { found = true; return false; } return true; }, IntPtr.Zero);
    return found;
  }
}
'@
}
# A background test start as deploy.ps1 -Background makes it (FLVIBED_BACKGROUND: no focus, muted; FLVIBED_TEST: the
# debug channel), refused unless FLvibed will load (else loud and in front) and the window mode is not fullscreen.
# The first start with FLvibed listed only through the game's include (EXE\FL_DevOnlyLibs.ini, Get-FLLoadRoute 'include': B's) is
# the one whose loading is not proven yet (the maintainer's "Auto-close", 30 Nov 2026): it waits while a game of the maintainer's
# runs, and is killed at once when FLvibed's debug channel is not up within 5 s (no FLvibed: the window in front and loud).
$script:IncludeProven = $false
# Freelancer.exe processes that are no test copy: not the throwaway, not a numbered test instance (the maintainer's numbers count
# as theirs: fldata.ps1 FLOwnerInstances), not the gate pool's
function Get-OwnerGames {
    @(Get-CimInstance Win32_Process -Filter "Name='Freelancer.exe'" -ErrorAction SilentlyContinue | Where-Object {
        $p = "$($_.ExecutablePath)"
        $inst = if ($p -match '(?i)\\Install\\instances\\([^\\]+)\\') { $Matches[1] } else { '' }
        -not ($p -and ($p.StartsWith($Work + '\', [StringComparison]::OrdinalIgnoreCase) -or $p -match '(?i)\\Install\\gate_pool\\' -or
                       ($inst -and $script:FLOwnerInstances -notcontains $inst)))
    })
}
function Confirm-IncludeStart($p) {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.ElapsedMilliseconds -lt 5000) {
        $p.Refresh()
        if ($p.HasExited) { throw "the first start through EXE\FL_DevOnlyLibs.ini: the game exited (exit code $($p.ExitCode))" }
        $up = ''
        try { if ("$(Send-FL 'ping' 250)" -eq 'pong') { $up = 'answered ping' } } catch { }
        if (-not $up) { try { $h = Get-FLView; try { if ($h.View.ReadUInt32(0) -eq 0x54434C46) { $up = 'its channel open' } } finally { $h.View.Dispose(); $h.Map.Dispose() } } catch { } }
        if ($up) { $script:IncludeProven = $true; Info ("the first start through EXE\FL_DevOnlyLibs.ini: FLvibed loaded ({0} after {1:N1} s)" -f $up, $sw.Elapsed.TotalSeconds); return }
        Start-Sleep -Milliseconds 100
    }
    Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
    throw 'the first start through EXE\FL_DevOnlyLibs.ini: FLvibed''s debug channel not up within 5 s - the game was killed (FLvibed did not load through the include)'
}
function Start-Game {
    Assert-FLWillLoad $exe
    Assert-FLNoFullscreen $exe
    if (Get-FLGameProcess) { throw 'a game of the throwaway copy already runs' }
    $guard = -not $script:IncludeProven -and (Get-FLLoadRoute $exe) -eq 'include'
    if ($guard) {
        $sw = [Diagnostics.Stopwatch]::StartNew(); $said = $false
        while (($og = Get-OwnerGames).Count) {
            if (-not $said) { Info "the first start through the include waits: a game of the maintainer's runs ($($og[0].ExecutablePath))"; $said = $true }
            if ($sw.Elapsed.TotalMinutes -gt 60) { throw "the first start through the include: a game of the maintainer's ran for 60 min ($($og[0].ExecutablePath)): not started" }
            Start-Sleep -Seconds 5
        }
    }
    $env:FLVIBED_BACKGROUND = '1'; $env:FLVIBED_TEST = '1'
    try { $p = Get-Process -Id ([FLVRoundTrip]::StartInactive((Join-Path $exe 'Freelancer.exe'), $exe)) }
    finally { Remove-Item Env:FLVIBED_BACKGROUND; Remove-Item Env:FLVIBED_TEST -ErrorAction SilentlyContinue }
    if ($guard) { Confirm-IncludeStart $p }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 300) {
        $p.Refresh()
        if ($p.HasExited) { throw "the game exited during its start (exit code $($p.ExitCode))" }
        try { if ("$(Send-FL 'uiitems' 500)" -match '(?m)^FrontButton') { return [int]$sw.Elapsed.TotalSeconds } } catch { }
        if ($p.MainWindowHandle -ne [IntPtr]::Zero -and [FLVRoundTrip]::MoviePlaying($p.MainWindowHandle)) { try { $null = Send-FLS 'movieskip' 1000 } catch { } }
        Start-Sleep -Milliseconds 200
    }
    throw 'the game did not reach the main menu in 300 s'
}
function Card { try { "$(Send-FL 'ui state')" } catch { '' } }
function Test-Log([string]$when) {
    $log = Join-Path $exe 'FLController.log'
    if (-not (Test-Path $log)) { Check $false "$when`: FLController.log written"; return }
    $lines = @(Get-Content $log)
    $refused = @($lines | Where-Object { $_ -match 'calls and reads refused|signature .*: refused' })
    Check (-not $refused.Count) "$when`: no refused symbol or signature ($($refused.Count)$(if ($refused.Count) { ': ' + $refused[0] }))"
    $sym = @($lines | Where-Object { $_ -match 'Freelancer\.exe symbols: .* (\d+) unresolved' })
    Check ($sym.Count -and @($sym | Where-Object { $_ -notmatch ' 0 unresolved' }).Count -eq 0) "$when`: every Freelancer.exe symbol resolved ($(if ($sym.Count) { $sym[-1].Trim() } else { 'no symbols line' }))"
    # (the focus guard's lines belong to the background start, FLVIBED_BACKGROUND, which a player's game never has: listed, not counted)
    $focus = @($lines | Where-Object { $_ -match '(?i)focus guard:.*\b(error|failed)\b' })
    if ($focus.Count) { Info "$when`: background start's focus guard: $($focus.Count) line(s), e.g. $($focus[0].Trim())" }
    $err = @($lines | Where-Object { $_ -match '(?i)\b(error|exception|failed)\b' -and $_ -notmatch '(?i)\(0 (failed|errors?)\)|\b0 (failed|errors?)\b' -and $focus -notcontains $_ })
    Check (-not $err.Count) "$when`: no error line ($($err.Count)$(if ($err.Count) { ': ' + (($err | Select-Object -First 2) -join ' | ') }))"
    Check (-not (Test-Path (Join-Path $exe 'FLvibed_crash.log'))) "$when`: no crash note (FLvibed_crash.log)"
    Copy-Item $log (Join-Path $dir "FLController_$when.log") -Force
}
# One play: start to the main menu, the first-start card as expected, load $load, a native save; returns the new save's name
function Play([string]$when, [string]$load, [bool]$expectCard) {
    $dllNow = Join-Path $exe 'FLvibed.dll'
    Say "--- play $when (FLvibed.dll $((Get-Item $dllNow).VersionInfo.ProductVersion), sha256 $((Get-FileHash $dllNow).Hash.Substring(0, 12).ToLower()))"
    $s = Start-Game
    Check $true "$when`: the main menu after $s s"
    $seen = $false; $readable = $false
    $until = (Get-Date).AddSeconds(8)
    while ((Get-Date) -lt $until -and -not $seen) { $c = Card; if ($c -match 'card=') { $readable = $true }; if ($c -match 'card=1') { $seen = $true } else { Start-Sleep -Milliseconds 400 } }
    if (-not $readable) { Info "$when`: the first-start card's state is not readable (ui state: '$(Card)')" }
    if ($expectCard) {
        Check ($seen -or -not $readable) "$when`: the first-start card opens (a new install, or once after an update from before 0.5.0)"
        if ($seen) { $null = Send-FL 'ui press b'; $null = Wait-FLUntil { if ((Card) -match 'open=0') { $true } } 'the card closed by B' 10 }
    } else { Check (-not $seen) "$when`: no first-start card (an existing install)" }
    Shot "${when}_menu"
    $mode = Load-FLSave $load
    Check ($mode -eq 'docked') "$when`: $load loaded ($mode)"
    $saveDir = Get-FLSaveDir
    $before = (Get-Date).AddSeconds(-1)
    $r = "$(Send-FL 'save')"
    $st = @{ f = $null }
    $null = Wait-FLUntil { $st.f = Get-ChildItem $saveDir -Filter 'Save*.fl' | Where-Object { $_.LastWriteTime -ge $before } | Sort-Object LastWriteTime -Descending | Select-Object -First 1; [bool]$st.f } 'the save file' 15
    Check ($r -match 'result=0' -and $st.f) "$when`: the game saves ($r -> $($st.f.Name))"
    Shot "${when}_saved"
    $tags = Join-Path $exe 'FLvibed\saves.ini'
    $null = Wait-FLUntil { (Test-Path $tags) -and (Get-Content -Raw $tags) -match [regex]::Escape($st.f.Name) } 'the save''s tag' 10
    Check ((Test-Path $tags) -and (Get-Content -Raw $tags) -match [regex]::Escape($st.f.Name)) "$when`: FLvibed\saves.ini tags $($st.f.Name)"
    Test-Log $when
    Stop-Game
    $st.f.Name
}
function KeyLines([string]$f) { if (Test-Path $f) { @(Get-Content $f | Where-Object { $_ -match '^\s*[A-Za-z_][\w.]*\s*=' } | ForEach-Object { $_.Trim() }) } else { @() } }

$settings = 'FLvibed.ini', 'FLController.ini', 'FLSubtitles.ini', 'FLvibed\saves.ini'
$linked = @()
try {
    # ------------------------------------------------------------ the throwaway clean copy
    if (Test-Path -LiteralPath $Work) { Remove-Item -LiteralPath $Work -Recurse -Force }
    New-Item -ItemType Directory -Force $Work | Out-Null
    New-Item -ItemType File (Join-Path $Work $marker) | Out-Null
    # FLvibed's own files, its logs and the harness's in the test install's EXE: not part of a clean HD Edition
    $notGame = '^(FLvibed|FLController|FLSubtitles|FLMotion)|^logs\\|^FL[^\\]*\.run\d*\.dll$|\.bak$|^newplayer_'
    foreach ($f in Get-ChildItem -LiteralPath $src -Recurse -File -Force) {
        $rel = $f.FullName.Substring($src.Length + 1)
        if ($rel -match '^SCREENSHOTS\\') { continue }
        if ($rel -match '^SAVE\\' -and $rel -notin 'SAVE\PerfOptions.ini', 'SAVE\UserKeyMap.ini', "SAVE\Accts\SinglePlayer\$Save") { continue }
        if ($rel -match '^EXE\\' -and $rel.Substring(4) -match $notGame) { continue }
        $to = Join-Path $Work $rel
        $null = New-Item -ItemType Directory -Force (Split-Path $to -Parent)
        if ($rel -match '^(EXE|SAVE)\\') { Copy-Item -LiteralPath $f.FullName $to }
        else { $null = New-Item -ItemType HardLink -Path $to -Target $f.FullName; $linked += $rel }
    }
    $null = New-Item -ItemType Directory -Force (Join-Path $Work 'SCREENSHOTS')
    $d = [IO.File]::ReadAllText((Join-Path $exe 'dacom.ini'))
    [IO.File]::WriteAllText((Join-Path $exe 'dacom.ini'), (($d -split "(?<=`n)" | Where-Object { $_ -notmatch '^\s*FLvibed\.dll\s*\r?\n?$' }) -join ''))
    if (Test-Path (Join-Path $exe 'FL_DevOnlyLibs.ini')) { [IO.File]::Delete((Join-Path $exe 'FL_DevOnlyLibs.ini')) }   # a setup's include file: not HD Edition's
    if ((Get-FLUserDataDir $Work) -ne (Join-Path $Work 'SAVE')) { throw "the copy's flplusplus.ini does not keep the saves in its SAVE folder: refused (the game would write to Documents)" }
    $linkStamp = @{}; foreach ($r in $linked) { $i = Get-Item -LiteralPath (Join-Path $Work $r); $linkStamp[$r] = "$($i.LastWriteTimeUtc.Ticks):$($i.Length)" }
    $exe0 = Snapshot 'EXE'; $save0 = Snapshot 'SAVE'
    $dacom0 = [IO.File]::ReadAllBytes((Join-Path $exe 'dacom.ini'))
    $entries0 = (EntryKeys).Count
    Say "round trip ${stamp}: throwaway $Work ($($exe0.Count) EXE files copied, $($linked.Count) files hard-linked); from $From ($FromSetup, $fromVer) to this build ($NewSetup, $((Get-Item $newDll).VersionInfo.ProductVersion), $((Get-Content (Join-Path $root 'build\release\build_info.txt') -TotalCount 1)))"
    Check (-not (Test-Path (Join-Path $exe 'FLvibed.dll')) -and -not (@([IO.File]::ReadAllLines((Join-Path $exe 'dacom.ini'))) -match '^\s*FLvibed\.dll')) 'the copy is clean: no FLvibed.dll, dacom.ini without its line'

    # ------------------------------------------------------------ A. the previous release installs, a player plays
    Say "=== A. install $From with its own Setup"
    Check ((RunSetup $FromSetup @('/install', "`"$Work`"", '/quiet', '/log', "`"$dir\A_install.log`"")) -eq 0) "A: $From Setup /install exits 0"
    Check ((Get-Item (Join-Path $exe 'FLvibed.dll')).VersionInfo.ProductVersion -eq $fromVer) "A: FLvibed.dll is $fromVer"
    Check ((MyEntry).Count -eq 1) 'A: one installed-apps entry for this folder'
    $saveA = Play 'A' $Save $true

    # ------------------------------------------------------------ B. this build updates over it
    Say "=== B. update with this build's Setup"
    $setBefore = @{}; foreach ($n in $settings) { $p = Join-Path $exe $n; $setBefore[$n] = if (Test-Path $p) { (Get-FileHash $p).Hash } else { '' } }
    $keysBefore = @{}; foreach ($n in 'FLvibed.ini', 'FLController.ini') { $keysBefore[$n] = KeyLines (Join-Path $exe $n) }
    Info "B: settings files before the update: $(($settings | Where-Object { $setBefore[$_] }) -join ', ')"
    Check ((RunSetup $NewSetup @('/install', "`"$Work`"", '/quiet', '/log', "`"$dir\B_install.log`"")) -eq 0) 'B: this Setup /install (update) exits 0'
    Check ((Get-FileHash (Join-Path $exe 'FLvibed.dll')).Hash -eq (Get-FileHash $newDll).Hash) 'B: FLvibed.dll is this build (byte-identical to build\release)'
    foreach ($n in $settings) { $p = Join-Path $exe $n; Check ($setBefore[$n] -eq $(if (Test-Path $p) { (Get-FileHash $p).Hash } else { '' })) "B: $n untouched by the update" }
    Check ((MyEntry).Count -eq 1) 'B: still one installed-apps entry'
    # the include route (docs\MOD_COMPATIBILITY.md "FLvibed with FLMM"): the update moves A's last dacom.ini line into the
    # game's own include and lists FLvibed first in [Libraries] (setup.cpp DacomPlace); nothing else of dacom.ini changes
    $incFile = Join-Path $exe 'FL_DevOnlyLibs.ini'
    Check ((Test-Path $incFile) -and (@([IO.File]::ReadAllLines($incFile)) -match '^\s*FLvibed\.dll\s*$').Count -eq 1) 'B: FLvibed listed once in EXE\FL_DevOnlyLibs.ini'
    $latin = [Text.Encoding]::GetEncoding(28591); $dacomB = $latin.GetString([IO.File]::ReadAllBytes((Join-Path $exe 'dacom.ini')))
    $firstLine = [regex]'(?im)(^[ \t]*\[Libraries\][^\n]*\n(?:[ \t]*(?:;[^\n]*)?\r?\n)*)[ \t]*FLvibed\.dll[ \t]*\r?\n'
    Check ([regex]::Matches($dacomB, '(?im)^[ \t]*FLvibed\.dll').Count -eq 1 -and $firstLine.IsMatch($dacomB)) 'B: FLvibed listed once in dacom.ini, first in [Libraries]'
    Check ($firstLine.Replace($dacomB, '$1', 1) -ceq $latin.GetString($dacom0)) 'B: nothing else of dacom.ini changed'
    # an update from before 0.5.0 shows the first-start card once (CHANGELOG 0.5.0 "The flash warning, once for upgraders")
    $saveB = Play 'B' $saveA ([version]$From -lt [version]'0.5.0')
    if ([version]$From -lt [version]'0.5.0') {
        # 0.5.0's one-time settings reset (core\settings_reset.h): each settings file that stood before B stands beside it
        # as <name>.before-0.5.0, byte-identical, and the fresh file exists
        foreach ($n in 'FLvibed.ini', 'FLController.ini', 'FLSubtitles.ini') {
            if (-not $setBefore[$n]) { continue }
            $bak = Join-Path $exe "$n.before-0.5.0"
            Check ((Test-Path $bak) -and (Get-FileHash $bak).Hash -eq $setBefore[$n]) "B: settings reset: $n stands beside it as $n.before-0.5.0, byte-identical to before the update"
            Check (Test-Path (Join-Path $exe $n)) "B: settings reset: a fresh $n exists"
        }
    } else {
        foreach ($n in 'FLvibed.ini', 'FLController.ini') {
            $now = KeyLines (Join-Path $exe $n)
            $lost = @($keysBefore[$n] | Where-Object { $now -notcontains $_ })
            Check (-not $lost.Count) "B: no settings reset: every key line of $n before the update is still there$(if ($lost.Count) { " (changed: $($lost -join '; '))" })"
        }
    }
    Check ((Get-Content -Raw (Join-Path $exe 'FLvibed\saves.ini')) -match [regex]::Escape($saveA)) "B: A's save tag ($saveA) kept"

    # ------------------------------------------------------------ C. back to the previous release (the downgrade)
    Say "=== C. downgrade with $From's Setup"
    $setBefore = @{}; foreach ($n in $settings) { $p = Join-Path $exe $n; $setBefore[$n] = if (Test-Path $p) { (Get-FileHash $p).Hash } else { '' } }
    Check ((RunSetup $FromSetup @('/install', "`"$Work`"", '/quiet', '/log', "`"$dir\C_install.log`"")) -eq 0) "C: $From Setup /install over the newer one exits 0"
    Check ((Get-Item (Join-Path $exe 'FLvibed.dll')).VersionInfo.ProductVersion -eq $fromVer -and (Get-FileHash (Join-Path $exe 'FLvibed.dll')).Hash -ne (Get-FileHash $newDll).Hash) "C: FLvibed.dll is $fromVer's again"
    foreach ($n in $settings) { $p = Join-Path $exe $n; Check ($setBefore[$n] -eq $(if (Test-Path $p) { (Get-FileHash $p).Hash } else { '' })) "C: $n untouched by the downgrade" }
    # the older Setup knows no include: FLvibed is listed twice now (dacom.ini and the include), and C's game start
    # proves DACOM loads it once (a second LoadLibrary of a loaded DLL runs no second start)
    Info "C: FLvibed listed in dacom.ini $(@([IO.File]::ReadAllLines((Join-Path $exe 'dacom.ini')) -match '^\s*FLvibed\.dll').Count) time(s), in FL_DevOnlyLibs.ini $(if (Test-Path $incFile) { @([IO.File]::ReadAllLines($incFile) -match '^\s*FLvibed\.dll').Count } else { 0 })"
    $saveC = Play 'C' $saveB $false
    Check ((Get-Content -Raw (Join-Path $exe 'FLvibed\saves.ini')) -match [regex]::Escape($saveB)) "C: B's save tag ($saveB) kept"

    # ------------------------------------------------------------ D. this build again, then its uninstaller
    Say "=== D. this build again, then the installed uninstaller"
    Check ((RunSetup $NewSetup @('/install', "`"$Work`"", '/quiet', '/log', "`"$dir\D_install.log`"")) -eq 0) 'D: this Setup /install exits 0'
    $un = Join-Path $exe 'FLvibed\Uninstall FLvibed.exe'
    Check ((Get-FileHash $un).Hash -eq (Get-FileHash $NewSetup).Hash) 'D: the installed uninstaller is this build''s Setup'
    Get-ChildItem -LiteralPath $exe -Recurse -File -Force | ForEach-Object { $_.FullName.Substring($exe.Length + 1) } | Sort-Object | Set-Content (Join-Path $dir 'D_exe_installed.txt')
    $p = Start-Process -FilePath $un -ArgumentList '/uninstall', "`"$Work`"", '/quiet', '/log', "`"$dir\D_uninstall.log`"" -PassThru -WindowStyle Hidden; $p.WaitForExit()
    Check ($p.ExitCode -eq 0) 'D: the installed uninstaller /uninstall /quiet exits 0 (settings removed)'
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ((Test-Path -LiteralPath (Join-Path $exe 'FLvibed')) -and $sw.Elapsed.TotalSeconds -lt 20) { Start-Sleep -Milliseconds 250 }
    Check (-not (Test-Path -LiteralPath (Join-Path $exe 'FLvibed'))) 'D: the uninstaller and its folder are gone'
    $exe1 = Snapshot 'EXE'; $save1 = Snapshot 'SAVE'
    $left = @($exe1.Keys | Where-Object { -not $exe0.Contains($_) })
    $gone = @($exe0.Keys | Where-Object { -not $exe1.Contains($_) })
    $changed = @($exe0.Keys | Where-Object { $exe1.Contains($_) -and $exe0[$_] -ne $exe1[$_] })
    Check (-not $left.Count) "D: nothing left in EXE$(if ($left.Count) { ': ' + ($left -join ', ') })"
    Check (-not $gone.Count) "D: no game file removed$(if ($gone.Count) { ': ' + ($gone -join ', ') })"
    Check ([Linq.Enumerable]::SequenceEqual([IO.File]::ReadAllBytes((Join-Path $exe 'dacom.ini')), $dacom0)) 'D: dacom.ini byte-identical to before A'
    # (HD Edition's own plugins rewrite their logs and notes whenever the game runs - dxwrapper-freelancer.log, ReShade.log,
    # gls_workaround*.txt, 17 Nov 2026 run 20261117_131816: listed, not counted; any other changed file is)
    $changedOther = @($changed | Where-Object { $_ -ne 'dacom.ini' })
    $gameWrites = @($changedOther | Where-Object { $_ -match '\.(log|txt)$' })
    if ($gameWrites.Count) { Info "D: rewritten by the game's own plugins while it ran (they were there before A): $($gameWrites -join ', ')" }
    $changedOther = @($changedOther | Where-Object { $gameWrites -notcontains $_ })
    Check (-not $changedOther.Count) "D: no other EXE file changed (logs and notes the game rewrites aside)$(if ($changedOther.Count) { ': ' + ($changedOther -join ', ') })"
    Check ((EntryKeys).Count -eq $entries0 -and -not (MyEntry).Count) 'D: the installed-apps entry is gone'
    $saveNew = @($save1.Keys | Where-Object { -not $save0.Contains($_) })
    $saveChanged = @($save0.Keys | Where-Object { $save1.Contains($_) -and $save0[$_] -ne $save1[$_] })
    $ownSaves = @($saveNew | Where-Object { $_ -match '^Accts\\SinglePlayer\\[^\\]+\.fl$' })
    Info "D: SAVE\ after: new $($saveNew.Count) ($($saveNew -join ', ')), changed $($saveChanged.Count) ($($saveChanged -join ', ')): the game's own saves and options stay, as the README says"
    $foreign = @($saveNew | Where-Object { $ownSaves -notcontains $_ })
    Check (-not $foreign.Count) "D: nothing of FLvibed's in SAVE\ (only the game's own saves are new)$(if ($foreign.Count) { ': ' + ($foreign -join ', ') })"
    $through = @($linked | Where-Object { $i = Get-Item -LiteralPath (Join-Path $Work $_); "$($i.LastWriteTimeUtc.Ticks):$($i.Length)" -ne $linkStamp[$_] })
    Check (-not $through.Count) "the test install's hard-linked files were not written ($($linked.Count) checked$(if ($through.Count) { '; written: ' + ($through -join ', ') }))"
} catch {
    Check $false "the run stopped: $_ (line $($_.InvocationInfo.ScriptLineNumber))"
} finally {
    Stop-Game
    # a run stopped mid-way: the installed FLvibed out again (its own uninstaller), so the entry does not stay registered
    $u = Join-Path $exe 'FLvibed\Uninstall FLvibed.exe'
    if (Test-Path -LiteralPath $u) { $null = RunSetup $NewSetup @('/uninstall', "`"$Work`"", '/quiet'); Info 'cleanup: uninstalled what a stopped run left' }
    if (-not $Keep -and (Test-Path -LiteralPath (Join-Path $Work $marker))) {
        # hard links: deleting the copy's names leaves the test install's files alone
        Remove-Item -LiteralPath $Work -Recurse -Force -ErrorAction SilentlyContinue
        if (Test-Path -LiteralPath $Work) { Info "cleanup: $Work not fully removed" } else { Info "cleanup: $Work removed" }
    }
}
Say "evidence: $dir"
if ($bad.Count) { Say "round_trip: FAIL ($($bad.Count)): $($bad -join '; ')"; exit 1 }
Say 'round_trip: PASS'
