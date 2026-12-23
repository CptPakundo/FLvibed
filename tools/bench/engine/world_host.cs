// Route 1's world (R1-2, tools\bench\engine\world.ps1 compiles it with Add-Type): a world's folder made of hard links (DATA, the
// install's read-only bulk) and the start of the install's own Freelancer.exe there, suspended, its first window asked hidden, put in
// flbench's job (FLBENCH_WORLD_JOB: killing flbench ends every world) before its first instruction, then resumed.
using System;
using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;

public static class WorldHost
{
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct STARTUPINFO { public int cb; public string r, d, t; public int x, y, w, h, cx, cy, fill, flags; public short show, r2; public IntPtr r3, i, o, e; }
    [StructLayout(LayoutKind.Sequential)] struct PROCESS_INFORMATION { public IntPtr hp, ht; public int pid, tid; }
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern bool CreateProcess(string app, string cmd, IntPtr pa, IntPtr ta, bool inherit, int flags, IntPtr env, string dir,
                                     ref STARTUPINFO si, out PROCESS_INFORMATION pi);
    [DllImport("kernel32.dll")] static extern int ResumeThread(IntPtr h);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll")] static extern bool TerminateProcess(IntPtr h, uint code);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern IntPtr OpenJobObject(int access, bool inherit, string name);
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool AssignProcessToJobObject(IntPtr job, IntPtr process);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)] static extern bool CreateHardLink(string link, string target, IntPtr sa);
    const int CREATE_SUSPENDED = 4;

    // The world's process: hidden (STARTF_USESHOWWINDOW, SW_HIDE), in the job `job` names (no job, or not joined: ended, refused).
    public static int Start(string exe, string dir, string job)
    {
        if (string.IsNullOrEmpty(job)) throw new InvalidOperationException("no flbench job named (FLBENCH_WORLD_JOB): a world is started only by flbench");
        var si = new STARTUPINFO(); si.cb = Marshal.SizeOf(si); si.flags = 1; si.show = 0;
        PROCESS_INFORMATION pi;
        if (!CreateProcess(exe, null, IntPtr.Zero, IntPtr.Zero, false, CREATE_SUSPENDED, IntPtr.Zero, dir, ref si, out pi))
            throw new System.ComponentModel.Win32Exception();
        IntPtr j = OpenJobObject(0x0001 /* JOB_OBJECT_ASSIGN_PROCESS */, false, job);
        int err = Marshal.GetLastWin32Error();
        bool held = j != IntPtr.Zero && AssignProcessToJobObject(j, pi.hp);
        if (!held && j != IntPtr.Zero) err = Marshal.GetLastWin32Error();
        if (j != IntPtr.Zero) CloseHandle(j);
        if (!held)
        {
            TerminateProcess(pi.hp, 1); CloseHandle(pi.hp); CloseHandle(pi.ht);
            throw new InvalidOperationException("the world could not join flbench's job " + job + " (error " + err + "): ended, not started");
        }
        ResumeThread(pi.ht);
        CloseHandle(pi.ht); CloseHandle(pi.hp);
        return pi.pid;
    }

    [StructLayout(LayoutKind.Sequential)]
    struct BY_HANDLE_FILE_INFORMATION { public uint attr; public long c, a, w; public uint vol, sizeHi, sizeLo, links, idHi, idLo; }
    [DllImport("kernel32.dll", SetLastError = true)] static extern bool GetFileInformationByHandle(Microsoft.Win32.SafeHandles.SafeFileHandle h, out BY_HANDLE_FILE_INFORMATION i);
    static uint Links(string f)
    {
        using (var s = new FileStream(f, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete))
        {
            BY_HANDLE_FILE_INFORMATION i;
            if (!GetFileInformationByHandle(s.SafeFileHandle, out i)) throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(), "file information " + f);
            return i.links;
        }
    }

    // Every file of `src` linked under `dst` (folders made); a link already there is kept. The files under `copyDir` (a folder of
    // `src`, e.g. "FONTS") are copied instead, a link left there by an older make replaced: a font file the world loads is then its
    // own, so no other process that has the install's font loaded (every copy of the install links the same file, and Windows
    // refuses to delete a name of a file another process holds) keeps the world's folder from being deleted. The count of links made.
    public static int LinkTree(string src, string dst, string copyDir)
    {
        int n = 0;
        string copyPrefix = string.IsNullOrEmpty(copyDir) ? null : copyDir.Trim('\\') + "\\";
        foreach (string f in Directory.EnumerateFiles(src, "*", SearchOption.AllDirectories))
        {
            string rel = f.Substring(src.Length).TrimStart('\\');
            string to = Path.Combine(dst, rel);
            if (copyPrefix != null && rel.StartsWith(copyPrefix, StringComparison.OrdinalIgnoreCase))
            {
                if (File.Exists(to) && Links(to) > 1) File.Delete(to);   // (an older make's link: this name only, the install's file stays)
                if (!File.Exists(to))
                {
                    Directory.CreateDirectory(Path.GetDirectoryName(to));
                    File.Copy(f, to);
                    File.SetLastWriteTimeUtc(to, File.GetLastWriteTimeUtc(f));
                }
                continue;
            }
            if (File.Exists(to)) continue;
            Directory.CreateDirectory(Path.GetDirectoryName(to));
            if (!CreateHardLink(to, f, IntPtr.Zero)) throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error(), "hard link " + to);
            n++;
        }
        return n;
    }

    // One line per file: relative path, size, last write (UTC ticks): the listing compared before and after a world's run.
    public static string[] List(string root)
    {
        var o = new List<string>();
        foreach (string f in Directory.EnumerateFiles(root, "*", SearchOption.AllDirectories))
        {
            var i = new FileInfo(f);
            o.Add(f.Substring(root.Length).TrimStart('\\') + "\t" + i.Length + "\t" + i.LastWriteTimeUtc.Ticks);
        }
        o.Sort(StringComparer.OrdinalIgnoreCase);
        return o.ToArray();
    }
}
