// The bench's side of the silent engine's channel (audit 326_ unit E1, 332_; core\host\engine.cpp): the debug channel of one
// game instance kept open (FLvibed's shared memory "Local\FLControllerShm_<n>", the layout of modules\controller\src\shm.h as
// tools\test\harness\flctl.core.ps1 writes it), each command followed by the engine's wake event so the held engine answers at once,
// and a step that returns when the engine has come to rest at its hold again (its idle event): no polling, no sleep of a fixed
// length, no state read mid-frame. The same mutex as Send-FL serialises it with every other client of the channel.
// Add-Type -Path engine_client.cs; $c = [EngineClient]::new(<instance>, <engine pid>)
using System;
using System.IO.MemoryMappedFiles;
using System.Text;
using System.Threading;

public sealed class EngineClient : IDisposable
{
    const uint Magic = 0x54434C46;
    readonly MemoryMappedFile _map;
    readonly MemoryMappedViewAccessor _v;
    readonly Mutex _mx;
    readonly EventWaitHandle _wake, _idle;
    readonly System.Diagnostics.Process _engine;
    readonly byte[] _buf = new byte[61440];
    public int Commands, Steps;
    public double CommandMs, StepMs; // the time spent in each (the bench's measure of the channel)

    public EngineClient(string instance, int enginePid)   // (a number, or a prepared folder's name: vanilla11, proof_<key>)
    {
        string chan = "Local\\FLControllerShm_" + instance;
        _map = MemoryMappedFile.OpenExisting(chan);
        _v = _map.CreateViewAccessor();
        if (_v.ReadUInt32(0) != Magic) throw new InvalidOperationException("the channel's magic is wrong");
        _mx = new Mutex(false, "Local\\FLvibedCmd_FLControllerShm_" + instance);
        _wake = EventWaitHandle.OpenExisting("Local\\FLvibedEngineWake_" + enginePid);
        _idle = EventWaitHandle.OpenExisting("Local\\FLvibedEngineIdle_" + enginePid);
        _engine = System.Diagnostics.Process.GetProcessById(enginePid);
    }

    void Alive()
    {
        if (_engine.HasExited) throw new InvalidOperationException(string.Format("the engine exited (code 0x{0:X8})", _engine.ExitCode));
    }

    // One command and its reply. Throws TimeoutException when the engine does not answer in `timeoutMs` (never a silent wait).
    public string Send(string command, int timeoutMs = 5000)
    {
        var sw = System.Diagnostics.Stopwatch.StartNew();
        bool owned = false;
        try { owned = _mx.WaitOne(timeoutMs + 1000); } catch (AbandonedMutexException) { owned = true; }
        try
        {
            byte[] b = Encoding.ASCII.GetBytes(command + "\0");
            _v.WriteArray(48, b, 0, Math.Min(b.Length, 1023));
            uint seq = _v.ReadUInt32(40) + 1;
            _v.Write(40, seq);
            _wake.Set();
            int spins = 0;
            while (_v.ReadUInt32(44) != seq)
            {
                if (sw.ElapsedMilliseconds > timeoutMs) { Alive(); throw new TimeoutException("no answer to '" + command + "' in " + timeoutMs + " ms"); }
                if (++spins < 200) Thread.SpinWait(50); else { Thread.Sleep(1); if ((spins & 63) == 0) { Alive(); _wake.Set(); } }
            }
            _v.ReadArray(1072, _buf, 0, _buf.Length);
            int len = Array.IndexOf(_buf, (byte)0);
            if (len < 0) len = _buf.Length;
            return Encoding.UTF8.GetString(_buf, 0, len);
        }
        finally
        {
            if (owned) _mx.ReleaseMutex();
            Commands++;
            CommandMs += sw.Elapsed.TotalMilliseconds;
        }
    }

    // `engine rest`: at rest with every step asked so far run (core\host\engine_hold.h Done); `target` 0 = only at rest
    static uint Field(string s, string key)
    {
        var m = System.Text.RegularExpressions.Regex.Match(s, "\\b" + key + "=(\\d+)");
        if (!m.Success) throw new InvalidOperationException("no " + key + "= in '" + s.Trim() + "'");
        return uint.Parse(m.Groups[1].Value);
    }
    public uint Stepped, Target; // the engine's ended stepped frames at the last rest; the last step's target
    public int EarlyWakes;       // idle wakes that were not yet the step's end (an earlier arrival: E1's verifier, finding F1)
    // waitFirst: the frames asked run now, so the first look waits for the engine's wake (a look sent mid-frame is answered only
    // at the next rest, and its reply's wait costs a timer tick)
    void WaitRest(uint target, string what, int timeoutMs, System.Diagnostics.Stopwatch sw, bool waitFirst = false)
    {
        bool woke = waitFirst && _idle.WaitOne(Math.Min(timeoutMs, 250));
        while (true)
        {
            string r = Send("engine rest", timeoutMs);
            if (!r.StartsWith("rest ")) throw new InvalidOperationException("engine rest: " + r);
            Stepped = Field(r, "stepped");
            if (Field(r, "held") == 1 && Field(r, "idle") == 1 && Stepped >= target) return;
            if (woke) EarlyWakes++;
            Alive();
            if (sw.ElapsedMilliseconds > timeoutMs) throw new TimeoutException("the engine did not come to rest at its hold in " + timeoutMs + " ms (" + what + "; " + r.Trim() + ")");
            woke = _idle.WaitOne(250);
        }
    }

    // `engine hold`, then the wait until the engine rests at its hold (a state read, a report's start, a step then begin whole).
    public string Hold(int timeoutMs = 30000)
    {
        var sw = System.Diagnostics.Stopwatch.StartNew();
        string r = Send("engine hold", timeoutMs);
        if (!r.StartsWith("engine: held")) throw new InvalidOperationException("engine hold: " + r);
        WaitRest(0, "after hold", timeoutMs, sw);
        return r;
    }

    // `engine step n`, then the wait until the engine rests at its hold again with every frame of it run: the reply's target
    // reached (`engine rest`), the idle event only the wake; an earlier arrival's wake ends nothing.
    public string Step(int frames, int timeoutMs = 30000)
    {
        var sw = System.Diagnostics.Stopwatch.StartNew();
        _idle.Reset();
        string r = Send("engine step " + frames, timeoutMs);
        if (!r.StartsWith("engine: ")) throw new InvalidOperationException("engine step: " + r);
        Target = Field(r, "target");
        WaitRest(Target, frames + " step(s) to stepped=" + Target, timeoutMs, sw, true);
        Steps += frames;
        StepMs += sw.Elapsed.TotalMilliseconds;
        return r;
    }

    // The virtual pad (Set-FLPad's fields): buttons, sticks and triggers at rest, then the "pad on" flag; PadOff = Clear-FLPad
    public void Pad(uint mask)
    {
        _v.Write(16, mask);
        for (int o = 20; o <= 36; o += 4) _v.Write(o, 0u);
        _v.Write(12, 1u);
    }
    public void PadOff()
    {
        for (int o = 16; o <= 36; o += 4) _v.Write(o, 0u);
        _v.Write(12, 0u);
    }

    public void Dispose()
    {
        try { PadOff(); } catch { }
        _v.Dispose(); _map.Dispose(); _mx.Dispose(); _wake.Dispose(); _idle.Dispose();
    }
}
