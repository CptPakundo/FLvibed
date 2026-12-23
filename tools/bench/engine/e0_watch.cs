// The silent engine probe's watcher (bench unit E0, audit 326_; tools\bench\engine\e0_probe.ps1 compiles it with Add-Type).
// Starts the engine suspended, hooks every window event of its process before its first instruction runs (an out-of-context
// WinEvent hook: create / show / hide of each window, the foreground), then lets it run and samples, every 20 ms, what the
// maintainer's screen could show: a visible top-level window of the engine, the engine as the foreground window, and every audio
// session of the engine on every active output with its peak level. While the bench holds the engine it also asks Windows
// whether the engine's window is "not responding" (IsHungAppWindow).
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

public static class E0Watch
{
    // ---------------------------------------------------------------- process start
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct STARTUPINFO { public int cb; public string r, d, t; public int x, y, w, h, cx, cy, fill, flags; public short show, r2; public IntPtr r3, i, o, e; }
    [StructLayout(LayoutKind.Sequential)] struct PROCESS_INFORMATION { public IntPtr hp, ht; public int pid, tid; }
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool CreateProcess(string app, string cmd, IntPtr pa, IntPtr ta, bool inherit, int flags, IntPtr env, string dir,
                                     ref STARTUPINFO si, out PROCESS_INFORMATION pi);
    [DllImport("kernel32.dll")] static extern int ResumeThread(IntPtr h);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll")] static extern uint WaitForSingleObject(IntPtr h, uint ms);
    [DllImport("kernel32.dll")] static extern bool GetExitCodeProcess(IntPtr h, out uint code);
    [DllImport("kernel32.dll")] static extern bool TerminateProcess(IntPtr h, uint code);

    const int CREATE_SUSPENDED = 4, CREATE_NO_WINDOW = 0x08000000;
    static IntPtr s_process = IntPtr.Zero;
    public static int Pid;
    public static readonly Stopwatch Clock = new Stopwatch();

    // Under `flbench prove` (FLBENCH_PROVE_JOB names its job, tools\bench\classic\install.cpp RunHeld): the new process, still
    // suspended, joins that job, so killing flbench ends it too. Needed: a process this (packaged, WindowsApps) pwsh starts that is
    // not pwsh is in no job of its parent's (seen 23 Nov 2026, tests\game\bench_prove_tree.ps1: pwsh children were held, ping.exe was
    // not). A job named but not joined: the process is ended and the start refused (fails closed).
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr OpenJobObject(int access, bool inherit, string name);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool AssignProcessToJobObject(IntPtr job, IntPtr process);
    static void HoldInProveJob(PROCESS_INFORMATION pi)
    {
        string name = Environment.GetEnvironmentVariable("FLBENCH_PROVE_JOB");
        if (string.IsNullOrEmpty(name)) return;
        IntPtr job = OpenJobObject(0x0001 /* JOB_OBJECT_ASSIGN_PROCESS */, false, name);
        int err = Marshal.GetLastWin32Error();
        bool held = job != IntPtr.Zero && AssignProcessToJobObject(job, pi.hp);
        if (!held && job != IntPtr.Zero) err = Marshal.GetLastWin32Error();
        if (job != IntPtr.Zero) CloseHandle(job);
        if (held) return;
        TerminateProcess(pi.hp, 1); CloseHandle(pi.hp); CloseHandle(pi.ht);
        throw new InvalidOperationException("the process could not join flbench prove's job " + name + " (error " + err + "): ended, not started");
    }

    // A plain process with no window (the bench stand-in the engine binds to): its pid.
    public static int StartNoWindow(string exe, string args)
    {
        var si = new STARTUPINFO(); si.cb = Marshal.SizeOf(si);
        PROCESS_INFORMATION pi;
        if (!CreateProcess(exe, "\"" + exe + "\" " + args, IntPtr.Zero, IntPtr.Zero, false, CREATE_NO_WINDOW | CREATE_SUSPENDED, IntPtr.Zero, null, ref si, out pi))
            throw new System.ComponentModel.Win32Exception();
        HoldInProveJob(pi);
        ResumeThread(pi.ht);
        CloseHandle(pi.hp); CloseHandle(pi.ht);
        return pi.pid;
    }

    // The engine: suspended, its first window asked hidden (STARTF_USESHOWWINDOW, SW_HIDE), hooked, then resumed.
    public static int StartEngine(string exe, string dir)
    {
        var si = new STARTUPINFO(); si.cb = Marshal.SizeOf(si); si.flags = 1; si.show = 0;
        PROCESS_INFORMATION pi;
        Clock.Restart();
        if (!CreateProcess(exe, null, IntPtr.Zero, IntPtr.Zero, false, CREATE_SUSPENDED, IntPtr.Zero, dir, ref si, out pi))
            throw new System.ComponentModel.Win32Exception();
        HoldInProveJob(pi);
        s_process = pi.hp; Pid = pi.pid;
        StartWatching();
        ResumeThread(pi.ht); CloseHandle(pi.ht);
        Note("resumed");
        return pi.pid;
    }

    public static bool Exited(out uint code) { code = 0; if (WaitForSingleObject(s_process, 0) != 0) return false; GetExitCodeProcess(s_process, out code); return true; }
    public static bool WaitExit(int ms, out uint code) { code = 0; if (WaitForSingleObject(s_process, (uint)ms) != 0) return false; GetExitCodeProcess(s_process, out code); return true; }
    public static void Kill() { if (s_process != IntPtr.Zero) TerminateProcess(s_process, 1); }

    // ---------------------------------------------------------------- the record
    static readonly List<string> s_log = new List<string>();
    static readonly object s_lock = new object();
    public static void Note(string s) { lock (s_lock) s_log.Add(string.Format("{0,9:F3} {1}", Clock.Elapsed.TotalSeconds, s)); }
    public static string[] TakeLog() { lock (s_lock) return s_log.ToArray(); }
    // violations: what the maintainer's screen or speakers could have got
    public static int TopLevelShows, VisibleSamples, ForegroundSamples, ForegroundEvents, LoudSamples;
    public static int Samples, AudioSessionsSeen, AudioSamples;
    public static float MaxPeak;
    public static int HungSamples, HungChecks;
    public static volatile bool CheckHung;
    public static IntPtr GameWindow = IntPtr.Zero;

    // ---------------------------------------------------------------- window events
    delegate void WinEventProc(IntPtr hook, uint ev, IntPtr hwnd, int obj, int child, uint thread, uint time);
    [DllImport("user32.dll")] static extern IntPtr SetWinEventHook(uint min, uint max, IntPtr mod, WinEventProc proc, int pid, int tid, uint flags);
    [DllImport("user32.dll")] static extern bool UnhookWinEvent(IntPtr h);
    [DllImport("user32.dll")] static extern int GetMessage(out MSG m, IntPtr h, uint a, uint b);
    [DllImport("user32.dll")] static extern bool PostThreadMessage(uint tid, uint msg, IntPtr w, IntPtr l);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [StructLayout(LayoutKind.Sequential)] struct MSG { public IntPtr h; public uint m; public IntPtr w, l; public uint t; public int x, y; }
    [DllImport("user32.dll")] static extern IntPtr GetAncestor(IntPtr h, uint flags);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] static extern int GetWindowLong(IntPtr h, int i);
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out int pid);
    delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc f, IntPtr l);
    [DllImport("user32.dll")] static extern bool IsHungAppWindow(IntPtr h);

    static WinEventProc s_proc; // kept alive
    static uint s_hookThread;
    static Thread s_events, s_sampler;
    static volatile bool s_stop;

    static string ClassOf(IntPtr h) { var s = new StringBuilder(64); GetClassName(h, s, 64); return s.ToString(); }

    static void OnEvent(IntPtr hook, uint ev, IntPtr h, int obj, int child, uint thread, uint time)
    {
        if (obj != 0 || child != 0 || h == IntPtr.Zero) return; // OBJID_WINDOW, the window itself
        bool top = GetAncestor(h, 2) == h; // GA_ROOT
        string name = ev == 3 ? "FOREGROUND" : ev == 0x8000 ? "create" : ev == 0x8001 ? "destroy" : ev == 0x8002 ? "SHOW" : ev == 0x8003 ? "hide" : ev.ToString("X");
        if (ev == 3) ForegroundEvents++;
        if (ev == 0x8002 && top) TopLevelShows++;
        if (ev == 0x8001 && !top) return; // child destroys: noise
        Note(string.Format("event {0} {1} {2:X} class={3} visible={4}", name, top ? "top-level" : "child", h.ToInt64(), ClassOf(h), IsWindowVisible(h) ? 1 : 0));
    }

    static void StartWatching()
    {
        var ready = new ManualResetEvent(false);
        s_events = new Thread(() =>
        {
            s_hookThread = GetCurrentThreadId();
            s_proc = OnEvent;
            IntPtr a = SetWinEventHook(3, 3, IntPtr.Zero, s_proc, Pid, 0, 0);            // EVENT_SYSTEM_FOREGROUND
            IntPtr b = SetWinEventHook(0x8000, 0x8003, IntPtr.Zero, s_proc, Pid, 0, 0);  // OBJECT_CREATE .. OBJECT_HIDE
            Note(string.Format("window event hooks {0}", a != IntPtr.Zero && b != IntPtr.Zero ? "on" : "FAILED"));
            ready.Set();
            MSG m;
            while (GetMessage(out m, IntPtr.Zero, 0, 0) > 0) { }
            UnhookWinEvent(a); UnhookWinEvent(b);
        });
        s_events.IsBackground = true;
        s_events.SetApartmentState(ApartmentState.STA);
        s_events.Start();
        ready.WaitOne();
        s_sampler = new Thread(Sample);
        s_sampler.IsBackground = true;
        s_sampler.SetApartmentState(ApartmentState.MTA);
        s_sampler.Start();
    }

    public static void Stop()
    {
        s_stop = true;
        if (s_sampler != null) s_sampler.Join(2000);
        PostThreadMessage(s_hookThread, 0x12, IntPtr.Zero, IntPtr.Zero); // WM_QUIT
        if (s_events != null) s_events.Join(2000);
    }

    static void Sample()
    {
        AudioMeter meter = null;
        try { meter = new AudioMeter(); } catch (Exception e) { Note("audio meter: not available (" + e.Message + ")"); }
        bool wasVisible = false, wasFore = false;
        while (!s_stop)
        {
            Samples++;
            bool visible = false;
            EnumWindows((h, l) => { int p; GetWindowThreadProcessId(h, out p); if (p == Pid && IsWindowVisible(h)) visible = true; return true; }, IntPtr.Zero);
            int fp; GetWindowThreadProcessId(GetForegroundWindow(), out fp);
            bool fore = fp == Pid;
            if (visible) VisibleSamples++;
            if (fore) ForegroundSamples++;
            if (visible != wasVisible) Note("sample: a top-level window of the engine is " + (visible ? "VISIBLE" : "hidden again"));
            if (fore != wasFore) Note("sample: the engine is " + (fore ? "THE FOREGROUND" : "no longer the foreground"));
            wasVisible = visible; wasFore = fore;
            if (meter != null)
            {
                try
                {
                    int sessions; float peak = meter.PeakOf(Pid, out sessions);
                    if (sessions > 0) { AudioSamples++; if (sessions > AudioSessionsSeen) { AudioSessionsSeen = sessions; Note("audio: " + sessions + " session(s) of the engine"); } }
                    if (peak > MaxPeak) MaxPeak = peak;
                    if (peak > 0) LoudSamples++;
                }
                catch (Exception e) { Note("audio meter: " + e.Message); meter = null; }
            }
            if (CheckHung && GameWindow != IntPtr.Zero) { HungChecks++; if (IsHungAppWindow(GameWindow)) HungSamples++; }
            Thread.Sleep(20);
        }
    }

    // ---------------------------------------------------------------- audio: every session of the engine on every active output
    [ComImport, Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")] class MMDeviceEnumeratorCo { }
    [ComImport, Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IMMDeviceEnumerator
    {
        int EnumAudioEndpoints(int flow, int mask, out IMMDeviceCollection devices);
        int GetDefaultAudioEndpoint(int flow, int role, out IMMDevice device);
    }
    [ComImport, Guid("0BD7A1BE-7A1A-44DB-8397-CC5392387B5E"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IMMDeviceCollection { int GetCount(out int n); int Item(int i, out IMMDevice d); }
    [ComImport, Guid("D666063F-1587-4E43-81F1-B948E807363F"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IMMDevice { int Activate(ref Guid iid, int ctx, IntPtr p, [MarshalAs(UnmanagedType.IUnknown)] out object o); }
    [ComImport, Guid("77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IAudioSessionManager2
    {
        int GetAudioSessionControl(IntPtr guid, int flags, out IntPtr c);
        int GetSimpleAudioVolume(IntPtr guid, int flags, out IntPtr v);
        int GetSessionEnumerator(out IAudioSessionEnumerator e);
    }
    [ComImport, Guid("E2F5BB11-0570-40CA-ACDD-3AA01277DEE8"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IAudioSessionEnumerator { int GetCount(out int n); int GetSession(int i, [MarshalAs(UnmanagedType.IUnknown)] out object s); }
    [ComImport, Guid("BFB7FF88-7239-4FC9-8FA2-07C950BE9C6D"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IAudioSessionControl2
    {
        int GetState(out int s); int GetDisplayName(out IntPtr n); int SetDisplayName(string n, IntPtr g); int GetIconPath(out IntPtr p);
        int SetIconPath(string p, IntPtr g); int GetGroupingParam(out Guid g); int SetGroupingParam(ref Guid g, IntPtr c);
        int RegisterAudioSessionNotification(IntPtr n); int UnregisterAudioSessionNotification(IntPtr n);
        int GetSessionIdentifier(out IntPtr s); int GetSessionInstanceIdentifier(out IntPtr s); int GetProcessId(out int pid);
    }
    [ComImport, Guid("C02216F6-8C67-4B5B-9D00-D008E73E0064"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IAudioMeterInformation { int GetPeakValue(out float peak); }

    class AudioMeter
    {
        readonly List<IAudioSessionManager2> managers = new List<IAudioSessionManager2>();
        public AudioMeter()
        {
            var en = (IMMDeviceEnumerator)new MMDeviceEnumeratorCo();
            IMMDeviceCollection devs; Marshal.ThrowExceptionForHR(en.EnumAudioEndpoints(0, 1, out devs)); // eRender, ACTIVE
            int n; devs.GetCount(out n);
            var iid = typeof(IAudioSessionManager2).GUID;
            for (int i = 0; i < n; i++)
            {
                IMMDevice d; object o;
                if (devs.Item(i, out d) == 0 && d.Activate(ref iid, 23, IntPtr.Zero, out o) == 0) managers.Add((IAudioSessionManager2)o);
            }
            Note("audio meter: " + managers.Count + " active output(s)");
        }
        // the loudest peak of the process's sessions now (0..1), and how many sessions it has
        public float PeakOf(int pid, out int sessions)
        {
            float max = 0; sessions = 0;
            foreach (var m in managers)
            {
                IAudioSessionEnumerator e; if (m.GetSessionEnumerator(out e) != 0) continue;
                int n; e.GetCount(out n);
                for (int i = 0; i < n; i++)
                {
                    object s; if (e.GetSession(i, out s) != 0) continue;
                    var c2 = s as IAudioSessionControl2; int p;
                    if (c2 == null || c2.GetProcessId(out p) != 0 || p != pid) continue;
                    sessions++;
                    var meter = s as IAudioMeterInformation; float peak;
                    if (meter != null && meter.GetPeakValue(out peak) == 0 && peak > max) max = peak;
                }
            }
            return max;
        }
    }
}
