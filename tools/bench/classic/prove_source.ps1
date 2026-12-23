# prove_source.ps1 - flbench prove's check that the source install stood still during the run (dot-sourced by prove_game.ps1;
# its self-test tools\bench\classic\prove_source_selftest.ps1). Starts nothing, writes nothing.
#
# Every file of the source is listed as <path below the source>|<size>|<last write time, ticks>, as before, except the two files
# ReShade rewrites at every game's exit, which are listed by their content: <path>|<size>|sha256:<hash>.
#   Why (27 Nov 2026): EXE\ReShade.ini and EXE\ReShade2.ini of Install\Freelancer HD Edition are hard-linked into every numbered
#   instance, so any HD Edition game on the PC (other lanes run theirs beside a proof, by design) rewrites them: their time moved
#   and the proof read SOURCE CHANGED though their bytes stood (copies of 22 Nov in the unlinked instances 41 and 5 hold the same
#   bytes as the install's after a day of games: MD5 ca964cbe / 419f695e). Their content still counts: a real edit of either
#   file fails the proof as before. (The run itself reads only the copies made at its start: the games and the judges'
#   chain folders, frame_check.ps1 / hud2_check.ps1, take the copy's EXE folder. The game's captures are read back before
#   Present, so before ReShade, tools\test\mptest\flmptest_classicref.h; neither file is in the install key, install.cpp InstallKey.)
# A content file that cannot be read (held by a writer past the retries) is listed with a token no other listing repeats, so the
# run reads SOURCE CHANGED (fails closed) instead of stopping the proof's clean-up.
$script:FLProveByContent = @('\EXE\ReShade.ini', '\EXE\ReShade2.ini')   # (compared case-insensitively, below the source's root)

function Get-FLProveContentHash([string]$Path) {
    for ($t = 0; $t -lt 5; $t++) {
        try {
            $fs = [IO.File]::Open($Path, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete)
            try { return 'sha256:' + [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($fs)) } finally { $fs.Dispose() }
        } catch { Start-Sleep -Milliseconds 200 }
    }
    'unreadable:' + [Guid]::NewGuid().ToString('N')
}

# -> the sorted listing of $Root (the lines compared before and after the run)
function Get-FLProveSourceList([string]$Root) {
    $Root = $Root.TrimEnd('\')
    Get-ChildItem -LiteralPath $Root -Recurse -File -Force -ErrorAction SilentlyContinue | ForEach-Object {
        $rel = $_.FullName.Substring($Root.Length)
        $stamp = if ($rel -in $script:FLProveByContent) { Get-FLProveContentHash $_.FullName } else { $_.LastWriteTimeUtc.Ticks }
        '{0}|{1}|{2}' -f $rel, $_.Length, $stamp
    } | Sort-Object
}

# -> the differing lines ('=> line' after only, '<= line' before only); none = the source stood
function Compare-FLProveSourceList([object[]]$Before, [object[]]$After) {
    @(Compare-Object @($Before) @($After) | ForEach-Object { "$($_.SideIndicator) $($_.InputObject)" })
}
