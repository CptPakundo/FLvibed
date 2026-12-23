# No bench draw takes the maintainer's foreground (audit 348_, 22 Nov 2026; tools\bench\classic\nofocus.h). No game.
# A watcher on this desktop (the maintainer's) runs beside a loop of draws, each a new `flbench classic replay` process as the
# check scripts make them, through both device paths (the drawer's own Direct3D 9; the install's Direct3D 8 chain copied by
# classic_check.ps1: d3d8.dll, dxwrapper, d3d9.dll, ReShade's ini). It stops on the first of:
#   - theft: the foreground window (polled every 15 ms, and every EVENT_SYSTEM_FOREGROUND by a WinEvent hook) belongs to
#     an flbench process;
#   - a drawer window (class flbench_classic_drawer / flbench_classic_drawer8) visible on this desktop;
#   - a drawer process whose parent is an flbench of this desktop's ordinary process tree (lock 1: the drawing child must be
#     started by WMI's provider host, no foreground process's descendant);
#   - a draw that fails, or a loop in which no drawer window was ever seen (the watch is then unproven, not passed).
# With FLBENCH_PRIVATE_DESKTOP=1 (nofocus.h's opt-in) a drawer window on this desktop at all fails, and the windows must be
# seen on the private desktop instead.
# The watcher's own detectors are proven first: a hidden probe window it must find on this desktop, the foreground's process
# name it must read.
# -Path serve: `flbench serve`'s in-process native picture instead (the window's Native view, /api/native: one /api/draw of
# the recorded state -Rec, then -Draws pictures; the server is not relaunched by design, so its parent is recorded, not judged).
# -Path classic: the window's picture of the game's own HUD (/api/classic, 346_ "FINISH"): `flbench serve` started from here,
# -Draws frames of the engine walk -Cap drawn through it (build\bench\classic_pictures emptied first, so each is a real draw);
# the server starts `flbench classic frame`, which relaunches itself through WMI, so every drawer's parent is judged (lock 1).
#   tests\game\bench_nofocus.ps1 [-Draws 200] [-Path both|d3d9|chain|serve|classic] [-Cap <capture size folder>] [-Chain <chain folder>] [-Out <folder>] [-Rec <state>]
# Exit 0 pass; 1 a theft, a visible window, a wrong parent or a failed draw; 5 the run could not run (no bench build, no capture).
param([int]$Draws = 200, [ValidateSet('both', 'd3d9', 'chain', 'serve', 'classic')][string]$Path = 'both', [string]$Cap = '', [string]$Chain = '', [string]$Out = '',
    [string]$Rec = 'pad_combat_1280x800_f0')
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$exe = Join-Path $root 'build\bench\flbench.exe'
$run = Join-Path $root 'research\experience\bench\engine\e2d_2026-11-22\proof6_1280x800' # a game capture with its chain copy
if (-not $Cap) { $Cap = Join-Path $run 'capture' }
if (-not $Chain) { $Chain = Join-Path $run 'check\chain' }
if (-not $Out) { $Out = Join-Path $root ('research\experience\bench\nofocus\' + (Get-Date -Format 'yyyyMMdd_HHmmss')) }
foreach ($need in $(if ($Path -in 'serve', 'classic') { @($exe) } else { @($exe, (Join-Path $Cap 'frame_0.draws.txt'), (Join-Path $Chain 'd3d8.dll')) })) {
    if (-not (Test-Path -LiteralPath $need)) { Write-Output "bench_nofocus: missing $need"; exit 5 }
}
$private = $env:FLBENCH_PRIVATE_DESKTOP -eq '1'
New-Item -ItemType Directory -Force $Out | Out-Null
$log = Join-Path $Out 'result.txt'
Set-Content -LiteralPath $log "bench_nofocus $(Get-Date -Format s): $Draws draws per path ($Path), capture $Cap, chain $Chain, private desktop $private"

Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
public static class NoFocusWatch
{
    delegate void WinEventProc(IntPtr hook, uint ev, IntPtr hwnd, int obj, int child, uint thread, uint time);
    delegate bool EnumProc(IntPtr hwnd, IntPtr lp);
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr FindWindowW(string cls, string name);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern IntPtr SetWinEventHook(uint min, uint max, IntPtr mod, WinEventProc p, uint pid, uint tid, uint flags);
    [DllImport("user32.dll")] static extern bool UnhookWinEvent(IntPtr h);
    [DllImport("user32.dll")] static extern int GetMessageW(out MSG m, IntPtr h, uint a, uint b);
    [DllImport("user32.dll")] static extern bool PostThreadMessageW(uint tid, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateDesktopW(string name, IntPtr dev, IntPtr mode, uint flags, uint access, IntPtr sa);
    [DllImport("user32.dll")] static extern bool EnumDesktopWindows(IntPtr desk, EnumProc p, IntPtr lp);
    [DllImport("user32.dll")] static extern bool CloseDesktop(IntPtr d);
    [DllImport("kernel32.dll")] static extern IntPtr OpenProcess(uint access, bool inherit, uint pid);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern bool QueryFullProcessImageNameW(IntPtr p, uint flags, StringBuilder s, ref int n);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("kernel32.dll")] static extern IntPtr CreateToolhelp32Snapshot(uint flags, uint pid);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern bool Process32FirstW(IntPtr s, ref PE32 e);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern bool Process32NextW(IntPtr s, ref PE32 e);
    [StructLayout(LayoutKind.Sequential)] struct MSG { public IntPtr h; public uint m; public IntPtr w, l; public uint t; public int x, y; }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct PE32 { public uint size, usage, pid; public IntPtr heap; public uint module, threads, parent; public int prio; public uint flags; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 260)] public string exe; }

    static readonly string[] Drawers = { "flbench_classic_drawer", "flbench_classic_drawer8" };
    static volatile bool stop;
    static Thread poller, events;
    static uint eventsTid;
    static WinEventProc keep; // (the hook's delegate, alive while hooked)
    static IntPtr privateDesk;
    static bool privateMode;
    static readonly HashSet<uint> checkedPids = new HashSet<uint>();
    public static volatile string Theft = null;
    public static volatile bool ProbeSeen;
    public static int Ticks, ForegroundEvents, Seen, PrivateSeen;
    public static readonly SortedSet<string> Parents = new SortedSet<string>();

    public static string ProcessName(uint pid)
    {
        IntPtr p = OpenProcess(0x1000 /* QUERY_LIMITED_INFORMATION */, false, pid);
        if (p == IntPtr.Zero) return "";
        var s = new StringBuilder(1024); int n = s.Capacity;
        string r = QueryFullProcessImageNameW(p, 0, s, ref n) ? System.IO.Path.GetFileName(s.ToString()) : "";
        CloseHandle(p);
        return r;
    }
    // the parent process id and the parent's image name (a snapshot: the parent may have exited, then its name is "")
    static string ParentOf(uint pid)
    {
        IntPtr s = CreateToolhelp32Snapshot(2 /* PROCESS */, 0);
        var e = new PE32(); e.size = (uint)Marshal.SizeOf(typeof(PE32));
        uint parent = 0; var names = new Dictionary<uint, string>();
        if (Process32FirstW(s, ref e)) do { names[e.pid] = e.exe; if (e.pid == pid) parent = e.parent; } while (Process32NextW(s, ref e));
        CloseHandle(s);
        string n; return names.TryGetValue(parent, out n) ? n : "(gone)";
    }
    public static string Describe(IntPtr w)
    {
        uint pid; GetWindowThreadProcessId(w, out pid);
        var c = new StringBuilder(256); GetClassNameW(w, c, 256);
        return string.Format("window 0x{0:X} class '{1}' pid {2} ({3}) visible {4}", w.ToInt64(), c, pid, ProcessName(pid), IsWindowVisible(w));
    }
    static void Fail(string what) { if (Theft == null) Theft = DateTime.Now.ToString("HH:mm:ss.fff") + " " + what; }
    static void Check(IntPtr w, string how)
    {
        if (w == IntPtr.Zero || Theft != null) return;
        uint pid; GetWindowThreadProcessId(w, out pid);
        if (ProcessName(pid).Equals("flbench.exe", StringComparison.OrdinalIgnoreCase)) Fail("THEFT (" + how + "): the foreground is " + Describe(w));
    }
    static void Drawer(IntPtr w)
    {
        uint pid; GetWindowThreadProcessId(w, out pid);
        Interlocked.Increment(ref Seen);
        if (privateMode) { Fail("ON THE MAINTAINER'S DESKTOP (private desktop asked): " + Describe(w)); return; }
        if (IsWindowVisible(w)) Fail("VISIBLE: " + Describe(w));
        lock (checkedPids)
        {
            if (!checkedPids.Add(pid)) return;
            string parent = ParentOf(pid);
            Parents.Add(parent);
            if (!inProcess && (parent.Equals("flbench.exe", StringComparison.OrdinalIgnoreCase) || parent.Equals("pwsh.exe", StringComparison.OrdinalIgnoreCase) ||
                parent.Equals("powershell.exe", StringComparison.OrdinalIgnoreCase)))
                Fail("STARTED IN THE FOREGROUND'S TREE (parent " + parent + "): " + Describe(w));
        }
    }
    public static string ForegroundName() { uint pid; GetWindowThreadProcessId(GetForegroundWindow(), out pid); return ProcessName(pid); }

    static bool inProcess;
    public static void Start(bool probeOnly, bool privateDesktop) { Start(probeOnly, privateDesktop, false); }
    // inServer: the drawer window is made inside `flbench serve` (no relaunch by design: locks 2 and 3 only), so its parent
    // is recorded, not judged
    public static void Start(bool probeOnly, bool privateDesktop, bool inServer)
    {
        inProcess = inServer;
        stop = false; Theft = null; ProbeSeen = false; Ticks = 0; ForegroundEvents = 0; Seen = 0; PrivateSeen = 0; privateMode = privateDesktop;
        lock (checkedPids) { checkedPids.Clear(); } Parents.Clear();
        privateDesk = privateDesktop ? CreateDesktopW("flbench_private", IntPtr.Zero, IntPtr.Zero, 0, 0x10000000 /* GENERIC_ALL */, IntPtr.Zero) : IntPtr.Zero;
        poller = new Thread(() => {
            EnumProc onPrivate = (h, lp) => {
                var c = new StringBuilder(256); GetClassNameW(h, c, 256);
                if (Array.IndexOf(Drawers, c.ToString()) >= 0) { Interlocked.Increment(ref PrivateSeen); return false; }
                return true;
            };
            while (!stop)
            {
                Check(GetForegroundWindow(), "poll");
                if (FindWindowW("flbench_nofocus_probe", null) != IntPtr.Zero) ProbeSeen = true;
                foreach (string k in Drawers) { IntPtr w = FindWindowW(k, null); if (w != IntPtr.Zero) Drawer(w); }
                if (privateDesk != IntPtr.Zero) EnumDesktopWindows(privateDesk, onPrivate, IntPtr.Zero);
                Interlocked.Increment(ref Ticks);
                Thread.Sleep(15);
            }
        });
        poller.IsBackground = true; poller.Start();
        if (probeOnly) return;
        var ready = new ManualResetEvent(false);
        events = new Thread(() => {
            eventsTid = GetCurrentThreadId();
            keep = (hook, ev, hwnd, obj, child, thread, time) => { Interlocked.Increment(ref ForegroundEvents); Check(hwnd, "foreground event"); };
            IntPtr hk = SetWinEventHook(3 /* EVENT_SYSTEM_FOREGROUND */, 3, IntPtr.Zero, keep, 0, 0, 0 /* OUTOFCONTEXT */);
            ready.Set();
            MSG m;
            while (GetMessageW(out m, IntPtr.Zero, 0, 0) > 0) { }
            UnhookWinEvent(hk);
        });
        events.IsBackground = true; events.Start();
        ready.WaitOne(5000);
    }
    public static void Stop()
    {
        stop = true;
        if (poller != null) poller.Join(2000);
        if (events != null) { PostThreadMessageW(eventsTid, 0x12 /* WM_QUIT */, IntPtr.Zero, IntPtr.Zero); events.Join(2000); }
        poller = null; events = null;
        if (privateDesk != IntPtr.Zero) { CloseDesktop(privateDesk); privateDesk = IntPtr.Zero; }
    }
}
public static class NoFocusProbe
{
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern ushort RegisterClassW(ref WNDCLASS c);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr CreateWindowExW(uint ex, string cls, string name, uint style, int x, int y, int w, int h, IntPtr parent, IntPtr menu, IntPtr inst, IntPtr param);
    [DllImport("user32.dll")] static extern bool DestroyWindow(IntPtr h);
    [DllImport("user32.dll")] static extern IntPtr DefWindowProcW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("kernel32.dll")] static extern IntPtr GetModuleHandleW(IntPtr n);
    delegate IntPtr WndProc(IntPtr h, uint m, IntPtr w, IntPtr l);
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] struct WNDCLASS { public uint style; public WndProc proc; public int c, w; public IntPtr inst, icon, cursor, bg; public string menu, name; }
    static WndProc keep = DefWindowProcW;
    // a hidden window of the watched probe class on this desktop: never shown, never activatable (WS_EX_NOACTIVATE, WS_DISABLED)
    public static IntPtr Make()
    {
        var c = new WNDCLASS { proc = keep, inst = GetModuleHandleW(IntPtr.Zero), name = "flbench_nofocus_probe" };
        RegisterClassW(ref c);
        return CreateWindowExW(0x08000080, "flbench_nofocus_probe", "", 0x88000000, -32000, -32000, 1, 1, IntPtr.Zero, IntPtr.Zero, c.inst, IntPtr.Zero);
    }
    public static void Drop(IntPtr h) { DestroyWindow(h); }
}
'@

$fail = 0
function Say([string]$s) { Write-Output $s; Add-Content -LiteralPath $log $s }

# ---- the watcher's detectors, proven before any draw
[NoFocusWatch]::Start($true, $false)
$probe = [NoFocusProbe]::Make()
$deadline = (Get-Date).AddSeconds(3)
while (-not [NoFocusWatch]::ProbeSeen -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 20 }
$seen = [NoFocusWatch]::ProbeSeen
[NoFocusProbe]::Drop($probe)
[NoFocusWatch]::Stop()
$fg = [NoFocusWatch]::ForegroundName()
if (-not $seen -or -not $fg) { Say "FAIL: the watcher's own detectors (probe window seen: $seen; the foreground's process read: '$fg')"; exit 5 }
Say "watcher proven: a hidden probe window on this desktop found; the foreground's process read ($fg)"

# ---- the window's native picture: `flbench serve` draws /api/native in its own process (no relaunch: locks 2 and 3 only),
# through a copy of the install's d3d8 chain; the server is started from here, a descendant of the foreground app as the
# window's launcher makes it, so only the window and the CBT hook stand between dxwrapper and the maintainer's focus
if ($Path -in 'serve', 'classic') {
    $dir = Join-Path $Out $Path
    New-Item -ItemType Directory -Force $dir | Out-Null
    $portfile = Join-Path $dir 'port.txt'
    $srv = $null; $why = ''; $done = 0
    $kept = Join-Path $root 'build\bench\classic_pictures'
    if ($Path -eq 'classic' -and (Test-Path $kept)) { Remove-Item -Recurse $kept } # (the kept pictures: each frame then a real draw)
    $capRel = if ($Cap.StartsWith($root)) { $Cap.Substring($root.Length).TrimStart('\') } else { $Cap }
    [NoFocusWatch]::Start($false, $private, $Path -eq 'serve')
    $sw = [Diagnostics.Stopwatch]::StartNew()
    try {
        $srv = Start-Process -FilePath $exe -ArgumentList "serve --parent $PID --portfile `"$portfile`"" -NoNewWindow -PassThru `
            -RedirectStandardOutput (Join-Path $dir 'server.log') -RedirectStandardError (Join-Path $dir 'server.err')
        $until = (Get-Date).AddSeconds(60)
        while (-not (Test-Path $portfile) -and -not $srv.HasExited -and (Get-Date) -lt $until) { Start-Sleep -Milliseconds 25 }
        if (-not (Test-Path $portfile)) { Say "bench_nofocus: the server did not start"; exit 5 }
        $base = "http://127.0.0.1:$((Get-Content $portfile -Raw).Trim())"
        # (a POST is taken from the server's own page alone: its key, serve.cpp Serve)
        $own = @{ Origin = $base; 'X-Bench-Key' = [regex]::Match((Invoke-WebRequest -UseBasicParsing "$base/").Content, 'name="bench-key" content="(\w+)"').Groups[1].Value }
        if ($Path -eq 'classic') {
            $frames = (((Invoke-WebRequest -UseBasicParsing -Uri "$base/api/classics" -TimeoutSec 60).Content | ConvertFrom-Json).captures | Where-Object { $_.rel -eq $capRel }).frames
            if (-not $frames) { Say "bench_nofocus: the server lists no capture $capRel"; exit 5 }
        }
        else {
            $recs = (Invoke-WebRequest -UseBasicParsing -Uri "$base/api/records" -TimeoutSec 60).Content | ConvertFrom-Json
            $rel = @($recs | Where-Object { $_.rel -like "*\$Rec.flstate.json" } | Sort-Object runTime -Descending | ForEach-Object rel)[0]
            if (-not $rel) { Say "bench_nofocus: no recorded state $Rec"; exit 5 }
            $d = (Invoke-WebRequest -UseBasicParsing -Uri "$base/api/draw" -Method Post -Headers $own -Body "rec $rel`n" -TimeoutSec 120).Content | ConvertFrom-Json
            if (-not $d.ok) { $why = "the server's draw failed: $($d.error)" }
        }
        for ($i = 1; $i -le $Draws -and -not $why; $i++) {
            if ($Path -eq 'classic') {
                # (frame i-1 of the walk, then its picture's PNG; the size cycles when there are more draws than frames, so none is kept)
                $sz = @('1280x800', '1920x1080', '1600x900', '1440x900', '1024x768')[[math]::Floor(($i - 1) / $frames) % 5]
                $c = (Invoke-WebRequest -UseBasicParsing -Uri "$base/api/classic?cap=$([uri]::EscapeDataString($capRel))&frame=$(($i - 1) % $frames)&size=$sz" -TimeoutSec 180).Content | ConvertFrom-Json
                if ([NoFocusWatch]::Theft) { $why = [NoFocusWatch]::Theft; break }
                if (-not $c.ok) { $why = "classic $i failed: $($c.error)"; break }
                $done++
                continue
            }
            $null = Invoke-WebRequest -UseBasicParsing -Uri "$base/api/ping" -TimeoutSec 30
            $png = Join-Path $dir 'native.png'
            $r = Invoke-WebRequest -UseBasicParsing -Uri "$base/api/native?which=after&bg=000000&n=$i" -OutFile $png -PassThru -TimeoutSec 120 -SkipHttpErrorCheck
            if ([NoFocusWatch]::Theft) { $why = [NoFocusWatch]::Theft; break }
            if ($r.StatusCode -ne 200) { $why = "native $i failed (HTTP $($r.StatusCode)): $(Get-Content $png -Raw)"; break }
            $done++
        }
    }
    finally {
        Start-Sleep -Milliseconds 100 # (one more watcher tick after the last draw)
        if (-not $why -and [NoFocusWatch]::Theft) { $why = [NoFocusWatch]::Theft }
        [NoFocusWatch]::Stop()
        if ($srv -and -not $srv.HasExited) {
            try { $null = Invoke-WebRequest -UseBasicParsing -Uri "$base/api/bye" -Method Post -Headers $own -TimeoutSec 5 } catch {}
            if (-not $srv.WaitForExit(6000)) { $srv.Kill() }
        }
    }
    $asked = @(Get-Content (Join-Path $dir 'server.err') -ErrorAction SilentlyContinue | Where-Object { $_ -match 'refused an' } | Select-Object -First 1)
    $line = "$Path : $done / $Draws $(if ($Path -eq 'classic') { "pictures of the game's own HUD ($capRel)" } else { 'native pictures' }) in $([int]$sw.Elapsed.TotalSeconds) s; watcher $([NoFocusWatch]::Ticks) polls, $([NoFocusWatch]::ForegroundEvents) foreground changes, drawer windows hidden on this desktop in $([NoFocusWatch]::Seen) polls, $(if ($Path -eq 'classic') { 'every drawer started by' } else { 'in a server started by' }) $([NoFocusWatch]::Parents -join ', ')"
    if ($asked) { $line += "; the CBT lock: $asked" }
    if ($why) { Say "FAIL $line`n  $why"; Say 'bench_nofocus: FAIL'; exit 1 }
    if ([NoFocusWatch]::Seen -eq 0) { Say "FAIL $line`n  no drawer window ever seen: the watch is unproven"; Say 'bench_nofocus: FAIL'; exit 1 }
    Say "ok   $line"
    Say 'bench_nofocus: pass'
    exit 0
}

# ---- the draws
$paths = if ($Path -eq 'both') { @('d3d9', 'chain') } else { @($Path) }
foreach ($p in $paths) {
    $bmp = Join-Path $Out "draw_$p.png"   # (the bench writes frames as PNG: a .bmp name is written as its .png twin, framestore.cpp)
    $dev = if ($p -eq 'chain') { @('--chain', $Chain) } else { @() }
    [NoFocusWatch]::Start($false, $private)
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $done = 0; $why = ''; $asked = ''
    for ($i = 1; $i -le $Draws; $i++) {
        if (Test-Path -LiteralPath $bmp) { [IO.File]::Delete($bmp) }
        $r = & $exe classic replay --cap $Cap --frame 0 --out $bmp @dev 2>&1
        $code = $LASTEXITCODE
        if (-not $asked) { $asked = (@($r) | Where-Object { "$_" -match 'refused an' } | Select-Object -First 1) }
        if ([NoFocusWatch]::Theft) { $why = [NoFocusWatch]::Theft; break }
        if ($code -ne 0 -or -not (Test-Path -LiteralPath $bmp)) { $why = "draw $i failed (exit $code): $(($r | Out-String).Trim())"; break }
        $done++
    }
    Start-Sleep -Milliseconds 100 # (one more watcher tick after the last draw)
    if (-not $why -and [NoFocusWatch]::Theft) { $why = [NoFocusWatch]::Theft }
    [NoFocusWatch]::Stop()
    $where = if ($private) { "on the private desktop in $([NoFocusWatch]::PrivateSeen) polls" } else { "hidden on this desktop in $([NoFocusWatch]::Seen) polls, started by $([NoFocusWatch]::Parents -join ', ')" }
    $line = "$p : $done / $Draws draws in $([int]$sw.Elapsed.TotalSeconds) s; watcher $([NoFocusWatch]::Ticks) polls, $([NoFocusWatch]::ForegroundEvents) foreground changes, drawer windows $where"
    if ($asked) { $line += "; the CBT lock: $asked" }
    if ($why) { Say "FAIL $line`n  $why"; $fail = 1; break }
    if (([NoFocusWatch]::Seen + [NoFocusWatch]::PrivateSeen) -eq 0) { Say "FAIL $line`n  no drawer window ever seen: the watch is unproven"; $fail = 1; break }
    Say "ok   $line"
}
Say $(if ($fail) { 'bench_nofocus: FAIL' } else { 'bench_nofocus: pass' })
exit $fail
