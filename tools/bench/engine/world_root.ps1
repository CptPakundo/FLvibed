# Where the bench's throw-away output goes (worlds\ world_nets\ world_gate\ scenes\): a main checkout's (its .git a folder, as
# tools\lean.ps1 topdirs tells one) is the project's local state beside it, ..\.flvibed\ (a scratch\ in it would refuse every
# commit); a lane's, or an exported copy's, its own scratch\. One rule, two twins: this file for the scripts (world.ps1,
# world_nets.ps1, press_drive.ps1, tools\test\harness\flworld.ps1 and world_gate.ps1), classic\install.cpp ScratchRoot for flbench.
function Get-FLScratchRoot([Parameter(Mandatory)][string]$Repo) {
    $Repo = [IO.Path]::GetFullPath($Repo).TrimEnd('\')
    if ([IO.Directory]::Exists((Join-Path $Repo '.git'))) { Join-Path (Split-Path $Repo -Parent) '.flvibed' } else { Join-Path $Repo 'scratch' }
}
