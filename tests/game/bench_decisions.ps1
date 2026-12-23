# The decisions check, no game: every stored scene of the flight HUD (tests\unit\fixtures\hud2core\scenes.tsv) drawn as the game
# draws it, each frame judged against what was decided on (tools\bench\decided\; tools\bench\flight\decisions.cpp). lane.ps1 verify
# runs it on every lane; nets_reach.psd1 names it as the net `decisions`.
#   tests\game\bench_decisions.ps1 [-Root <checkout>]   (its build\bench\flbench.exe, its scenes, its install; default: this one)
# Exit 0 = every scene judged and nothing found; 5 = a frame contradicts a decided row or lacks what its scene must show, named;
# 97 = not judged: no program, one that did not start, or exit 0 without its closing line of at least one scene judged; any other =
# the program's own refusal. Its errors are printed last (the line a marker and the screen keep).
# -Exe / -Arguments: another program in the bench's place (tools\test\lane_selftest.ps1).
param([string]$Root = (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent), [string]$Exe = '', [string[]]$Arguments = @())
if (-not $Exe) { $Exe = Join-Path $Root 'build\bench\flbench.exe' }
if (-not $Arguments.Count) {
    # (1280x1024: the 5:4 screens' own size, OW 2078; the HUD covers the largest share of the screen there. 3840x2160: the maintainer's screen. 1280x800: the Steam Deck's, OW 2802)
    $Arguments = @('core', '--decisions', (Join-Path $Root 'tests\unit\fixtures\hud2core'), '--install', (Join-Path $Root 'Install\Freelancer HD Edition'), '--size', '1920x1080', '--size', '1280x1024', '--size', '800x600', '--size', '3840x2160', '--size', '1280x800')
}
if (-not (Test-Path -LiteralPath $Exe -PathType Leaf)) { Write-Output "not judged: $Exe is not there (tools\build\buildlock.ps1 bench)"; exit 97 }
$global:LASTEXITCODE = $null   # (a program that does not start leaves the last one's)
try { $ErrorActionPreference = 'Continue'; $out = @(& $Exe @Arguments 2>&1 | ForEach-Object { "$_" }) } catch { $out = @("$_") }
$code = $global:LASTEXITCODE
$out = @($out | Where-Object { $_ -notlike 'flbench core: *' }) + @($out | Where-Object { $_ -like 'flbench core: *' })
if ($null -eq $code) { $code = 97; $out += 'not judged: the program did not start' }
elseif ($code -eq 0 -and -not @($out | Where-Object { $_ -match '^decisions: [1-9]\d* scenes judged in [1-9]\d* frames' }).Count) { $code = 97; $out += 'not judged: exit 0 without its line of the scenes judged' }
$out
exit $code
