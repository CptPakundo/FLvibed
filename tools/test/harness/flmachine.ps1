# What the rest of the machine costs, in cores, and a wait for it to calm: the one mechanism every recorder of times uses
# (17 Nov 2026, audit 172_ idea 1; lifted out of tools\build\fingerprint.ps1, where it first guarded the perf fingerprint).
# Why: issue 96's legs were recorded beside up to four other games and ran 1.7-3.6 s long, as large as the 0.5 s bar. A
# timing taken beside other load is noise; the recorder must know it and say so, never store it as a measurement.
# Dot-source it (flctl.ps1 does). It never stops another process (the maintainer's RPCS3 runs share this PC): it waits and reports.
#   Start-FLMachineSample / Stop-FLMachineSample $s    the other processes' cores over the span (everything but this
#                                                     script and this instance's game), their busiest process by name
#   Wait-FLMachineQuiet -Minutes <n> [-QuietCores <c>]  $true once two samples of 5 s in a row stay at or under the limit;
#                                                     $false after -Minutes (the last busy reading: $script:FLMachineLastBusy)
#   Format-FLLoad $m                                  'machine=2.1c' for a record's detail column
#   Test-FLNoisy $text [-QuietCores <c>]              $true when a record's text carries machine=<cores> above the limit
# $FLQuietCores, 3.0: a quiet sample read 1.8-2.7 cores, a busy one 4.5-11 (5 Nov 2026).
$script:FLQuietCores = 3.0
if (-not ('FLVMachine' -as [type])) {
    Add-Type @'
using System.Runtime.InteropServices;
public static class FLVMachine {
    [DllImport("kernel32.dll")] static extern bool GetSystemTimes(out long idle, out long kernel, out long user);
    public static double BusySeconds() { long i, k, u; GetSystemTimes(out i, out k, out u); return (k + u - i) / 1e7; }
}
'@
}

# CPU seconds of this instance's game and of this script: what a span's own work is.
function Get-FLOwnCpu {
    $game = 0.0
    if (Get-Command Get-FLGameProcess -ErrorAction SilentlyContinue) {
        $game = [double]@(Get-FLGameProcess | ForEach-Object { $_.TotalProcessorTime.TotalSeconds } | Measure-Object -Sum)[0].Sum
    }
    $game + [Diagnostics.Process]::GetCurrentProcess().TotalProcessorTime.TotalSeconds
}

function Start-FLMachineSample {
    $procs = @{}
    foreach ($p in Get-Process) { if ($null -ne $p.CPU) { $procs[$p.Id] = [double]$p.CPU } }
    [pscustomobject]@{ clock = [Diagnostics.Stopwatch]::StartNew(); busy = [FLVMachine]::BusySeconds(); own = Get-FLOwnCpu; procs = $procs }
}

# The rest of the machine since the sample started, in cores, and its busiest process (by name, to read, never to decide on).
function Stop-FLMachineSample($s) {
    $sec = [Math]::Max(0.001, $s.clock.Elapsed.TotalSeconds)
    $cores = ([FLVMachine]::BusySeconds() - $s.busy - ((Get-FLOwnCpu) - $s.own)) / $sec
    $skip = @($PID)
    if (Get-Command Get-FLGameProcess -ErrorAction SilentlyContinue) { $skip += @(Get-FLGameProcess | ForEach-Object Id) }
    $top = Get-Process | Where-Object { $null -ne $_.CPU -and $skip -notcontains $_.Id } |
        Sort-Object { $_.CPU - [double]$s.procs[$_.Id] } -Descending | Select-Object -First 1
    [pscustomobject]@{ cores = [Math]::Max([double]0, [double]$cores); seconds = $sec
        top = '{0} {1:N2}' -f $top.ProcessName, (($top.CPU - [double]$s.procs[$top.Id]) / $sec) }
}

# True once the rest of the machine stayed under the limit for two samples in a row; false after -Minutes.
function Wait-FLMachineQuiet([double]$Minutes = 10, [double]$QuietCores = $script:FLQuietCores, [int]$SampleSec = 5) {
    $until = (Get-Date).AddMinutes($Minutes); $calm = 0
    while ((Get-Date) -lt $until) {
        $s = Start-FLMachineSample
        Start-Sleep -Seconds $SampleSec
        $m = Stop-FLMachineSample $s
        if ($m.cores -le $QuietCores) { if (++$calm -ge 2) { return $true } }
        else { $calm = 0; $script:FLMachineLastBusy = '{0:N2} cores (top: {1})' -f $m.cores, $m.top }
    }
    $false
}

function Format-FLLoad($m) { 'machine={0:N1}c' -f $m.cores }

# A record stamped by Format-FLLoad above the limit is noise, never a timing: the offline readers skip it.
function Test-FLNoisy([string]$Text, [double]$QuietCores = $script:FLQuietCores) {
    $m = [regex]::Match($Text, 'machine=([\d.]+)c')
    $m.Success -and [double]::Parse($m.Groups[1].Value, [Globalization.CultureInfo]::InvariantCulture) -gt $QuietCores
}
