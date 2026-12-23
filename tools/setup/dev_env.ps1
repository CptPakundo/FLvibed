# Makes or repairs the project's Python environments from their tracked lock files, in the per-user folder outside the
# tree (%LOCALAPPDATA%\FLvibed\env\<name>, or $env:FLVIBED_ENV_DIR\<name>), and links each one's old path in the tree to it
# with a junction, so every command that names the old path keeps working (CONTRIBUTING.md section 3 "Local apps").
#   ocr           research\tools\ocr\.venv                    from tools\setup\ocr_env\uv.lock (the project's interpreter)
#   subs-asr      subtitles\review\FLSubtitles\asr\.venv      from that folder's uv.lock
#   subs-aligner  subtitles\review\FLSubtitles\aligner\.venv  from that folder's uv.lock
# Needs uv (https://docs.astral.sh/uv/; it fetches the pinned Python itself). The torch wheels are large (several GB).
#   dev_env.ps1            make what is missing, sync what drifted from its lock, make or repair the junctions
#   dev_env.ps1 -Check     report each environment (ok / missing / drifted / not linked) and change nothing; exit 1 if
#                          any is not ok
#   dev_env.ps1 -Only ocr  one environment
# An old path that is a real folder (an environment made in place) is reported and left alone: move or delete it first.
param(
    [switch]$Check,
    [ValidateSet('ocr', 'subs-asr', 'subs-aligner')][string[]]$Only = @()
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path $PSScriptRoot -Parent)             # FLvibed
$base = if ($env:FLVIBED_ENV_DIR) { $env:FLVIBED_ENV_DIR } else { Join-Path $env:LOCALAPPDATA 'FLvibed\env' }
$envs = @(
    @{ Name = 'ocr'; Project = 'tools\setup\ocr_env'; Link = 'research\tools\ocr\.venv' }
    @{ Name = 'subs-asr'; Project = 'subtitles\review\FLSubtitles\asr'; Link = 'subtitles\review\FLSubtitles\asr\.venv' }
    @{ Name = 'subs-aligner'; Project = 'subtitles\review\FLSubtitles\aligner'; Link = 'subtitles\review\FLSubtitles\aligner\.venv' }
)
if ($Only.Count) { $envs = @($envs | Where-Object { $Only -contains $_.Name }) }
$uv = Get-Command uv -ErrorAction SilentlyContinue
if (-not $uv) { Write-Output 'uv: not found on PATH (install it: https://docs.astral.sh/uv/getting-started/installation/)'; exit 1 }

# runs uv sync for one environment; -DryRun returns $true when nothing would change
function Invoke-DevEnvSync([hashtable]$e, [string]$target, [switch]$DryRun) {
    $old = $env:UV_PROJECT_ENVIRONMENT
    $env:UV_PROJECT_ENVIRONMENT = $target
    try {
        $a = @('sync', '--locked', '--project', (Join-Path $root $e.Project))
        if ($DryRun) { $a += '--dry-run' }
        $out = (& $uv.Source @a 2>&1 | ForEach-Object { "$_" })
        $code = $LASTEXITCODE
    } finally { $env:UV_PROJECT_ENVIRONMENT = $old }
    if ($DryRun) { return ($code -eq 0 -and ($out -match 'Would make no changes')) }
    if ($code -ne 0) { $out | Write-Host; throw "uv sync failed for $($e.Name)" }
    return $true
}

$bad = 0
foreach ($e in $envs) {
    $target = Join-Path $base $e.Name
    $link = Join-Path $root $e.Link
    $lock = Join-Path $root (Join-Path $e.Project 'uv.lock')
    if (-not (Test-Path -LiteralPath $lock)) { Write-Output "$($e.Name): no lock file at $lock"; $bad++; continue }
    $py = Join-Path $target 'Scripts\python.exe'
    $item = Get-Item -LiteralPath $link -Force -ErrorAction SilentlyContinue
    $linkState = if (-not $item) { 'none' }
        elseif ($item.LinkType -eq 'Junction' -and ([string]$item.Target).TrimEnd('\') -ieq $target.TrimEnd('\')) { 'ok' }
        elseif ($item.LinkType) { 'wrong' }
        else { 'folder' }
    $envState = if (-not (Test-Path -LiteralPath $py)) { 'missing' } elseif (Invoke-DevEnvSync $e $target -DryRun) { 'ok' } else { 'drifted' }
    if ($Check) {
        $why = @()
        if ($envState -ne 'ok') { $why += "environment $envState ($target)" }
        if ($linkState -ne 'ok') { $why += "link $linkState ($link)" }
        if ($why.Count) { $bad++; Write-Output "$($e.Name): NOT OK: $($why -join '; ')" } else { Write-Output "$($e.Name): ok ($link -> $target)" }
        continue
    }
    if ($linkState -eq 'folder') { Write-Output "$($e.Name): $link is a real folder, left alone (move or delete it, then run again)"; $bad++; continue }
    if ($envState -ne 'ok') {
        New-Item -ItemType Directory -Force -Path $base | Out-Null
        Write-Output "$($e.Name): $envState, syncing $target from $lock"
        $null = Invoke-DevEnvSync $e $target
    }
    if ($linkState -ne 'ok') {
        if ($linkState -eq 'wrong') { [System.IO.Directory]::Delete($link) }   # removes the junction only, never its target
        New-Item -ItemType Directory -Force -Path (Split-Path $link) | Out-Null
        New-Item -ItemType Junction -Path $link -Target $target | Out-Null
        Write-Output "$($e.Name): linked $link -> $target"
    }
    Write-Output "$($e.Name): ok"
}
if ($bad) { exit 1 }
