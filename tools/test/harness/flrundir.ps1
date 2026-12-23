# New-FLRunDir: the one way a harness test makes its run folder (17 Nov 2026, audit 156_: two nets started in the same second on
# different instances wrote ONE folder named by the second, and both verdicts were garbled).
#   $dir = New-FLRunDir -Parent <runs\x> [-Format yyyyMMdd_HHmmss] [-Suffix _tag] [-Instance 9]
# The name is the readable stamp (+ Suffix) as before. The folder is CLAIMED atomically (Win32 CreateDirectory fails when it exists,
# unlike New-Item -Force / Directory.CreateDirectory); on a collision the name gets "_i<Instance>", then "_i<Instance>_2", "_3" ...
# The first claimant keeps the plain name, so every existing pattern (<stamp>) still holds for a lone run.
#
# Two faults fixed on 17 Nov 2026 (toolfix; nets_selftest case 6, six parallel claims, failed about 1 run in 10 with "win32 error 0"):
#  - The error code of the failed claim was read in PowerShell (Marshal.GetLastWin32Error after the P/Invoke returned): the runtime's own
#    calls between the two (a parallel thread's type loading, JIT) overwrote it, so a collision (183) read as 0 and threw. The claim and the
#    error read are now one C# method, with nothing between them.
#  - The helper type was checked and added without a lock: two runspaces of one process could both see it missing and the second
#    Add-Type failed. The add is now under a named mutex and re-checks inside it.
# A name that cannot be created but exists (any code: a racing claimant, or access denied while it is being made) counts as taken, never as an error.
if (-not ('FLv.FLRunDirClaim' -as [type])) {
    $addLock = New-Object System.Threading.Mutex($false, 'Local\FLvibedRunDirAddType')
    try {
        try { $null = $addLock.WaitOne() } catch [System.Threading.AbandonedMutexException] { }   # the holder died: the lock is ours
        if (-not ('FLv.FLRunDirClaim' -as [type])) {
            Add-Type -Namespace FLv -Name FLRunDirClaim -MemberDefinition @'
[System.Runtime.InteropServices.DllImport("kernel32.dll", SetLastError = true, CharSet = System.Runtime.InteropServices.CharSet.Unicode)]
static extern bool CreateDirectoryW(string path, System.IntPtr sa);
// 0 = this call created the folder; otherwise the Win32 error of the failed claim (183 = it already exists), read at once
public static int Claim(string path) {
    if (CreateDirectoryW(path, System.IntPtr.Zero)) return 0;
    return System.Runtime.InteropServices.Marshal.GetLastWin32Error();
}
'@
        }
    } finally { $addLock.ReleaseMutex(); $addLock.Dispose() }
}
function New-FLRunDir([Parameter(Mandatory)][string]$Parent, [string]$Format = 'yyyyMMdd_HHmmss', [string]$Suffix = '', [string]$Instance = $env:FLVIBED_INSTANCE, [datetime]$At = (Get-Date)) {
    $null = [IO.Directory]::CreateDirectory($Parent)
    $stamp = $At.ToString($Format) + $Suffix
    $tag = if ($Instance) { "${stamp}_i$Instance" } else { "${stamp}_x" }
    $cands = @($stamp, $tag) + @(2..99 | ForEach-Object { "${tag}_$_" })
    foreach ($n in $cands) {
        $p = Join-Path $Parent $n
        $err = 0
        for ($try = 0; $try -lt 5; $try++) {
            $err = [FLv.FLRunDirClaim]::Claim($p)
            if ($err -eq 0) { return $p }
            if ($err -eq 183 -or [IO.Directory]::Exists($p)) { break }   # taken: next name
            Start-Sleep -Milliseconds 20                                 # neither created nor existing: transient, ask again
        }
        if ($err -ne 183 -and -not [IO.Directory]::Exists($p)) { throw "cannot create run folder ${p}: win32 error $err" }
    }
    throw "no free run folder name under $Parent for $stamp"
}
