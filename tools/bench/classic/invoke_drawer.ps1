# invoke_drawer.ps1 - dot-sourced by the judges (frame_check.ps1, hud2_check.ps1), which set $bench (build\bench\flbench.exe).
# Invoke-Drawer <flbench arguments>: one drawer run, its stdout and stderr lines; run once more after 5 s when it ended with
# no answer of its own: 5 (the device, its read-back or the picture refused), 7 (an exception: out of memory) or a crash's
# NTSTATUS. Why (28 Nov 2026): VAN 1280x800 hud2docked's third warm picture and VAN 3840x2160 docked0 frames 16-20 were never
# drawn; at 09:57:42 Windows said "Your system is low on virtual memory" and the drawer aborted on a std::bad_alloc beside a
# unit test and a renderer (its dump: Windows Error Reporting's CrashDumps\flbench.exe.56712.dmp); under a job's memory cap
# the same drawer aborts (bad_alloc), has its device refused (D3DERR_NOTAVAILABLE, exit 5) or crashes in the card's driver
# (nvd3dum.dll), by how much memory it is refused (nofocus.h "a draw that fails"). The second try's lines follow the first
# try's, named ("flbench drawer retried after exit <n>: <its last lines>"), so the judge's log keeps the failure.
# 0, 1 (refused: an argument or the capture), 4 (drawn, not equal) and 6 (no record of the frame) are the drawer's own
# answers: never run again. $LASTEXITCODE is the last run's.
function Invoke-Drawer([string[]]$DrawArgs) {
    $o = @(& $bench @DrawArgs 2>&1 | ForEach-Object { "$_" })
    $x = $LASTEXITCODE
    if ($x -in 0, 1, 4, 6) { $global:LASTEXITCODE = $x; return $o }
    $first = "flbench drawer retried after exit ${x}: $(($o | Select-Object -Last 2) -join ' / ')"
    Start-Sleep -Seconds 5
    $o = @($first) + @(& $bench @DrawArgs 2>&1 | ForEach-Object { "$_" })
    $global:LASTEXITCODE = $LASTEXITCODE
    $o
}
