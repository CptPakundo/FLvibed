# lean.ps1 - the regrowth guard (the cleanup of 25 Nov 2026: "as condensed, as organized and as hierarchal as possible. The
# fewest duplicated, the leanest archiving"; CONTRIBUTING.md "The regrowth guard"). No game, no build; seconds.
#
#   tools\lean.ps1                 report every finding in the tree (exit 0; -Strict: exit 1 on any finding)
#   tools\lean.ps1 -Staged         the git pre-commit hook: findings the staged change ADDS refuse the commit (exit 1);
#                                  findings already in the tree are listed as OLD and let through
#   tools\lean.ps1 -Only a,b       only the named checks
#   tools\lean.ps1 -SelfTest       the guard's own test on a throw-away repository (exit 0 when every case holds)
#
# The checks (each finding is printed as `NEW <check> <path>: <what>` or `OLD <check> <path>: <what>`):
#   topdirs   every tracked top-level folder is in the tree map of CONTRIBUTING.md section 3 (an allowlist; dot-folders exempt);
#             in a main checkout every folder on disk at the top too, and every folder in research\ by its heading in
#             research\README.md (`name\`)
#   tools     every file under tools\ is named in tools\README.md (its path below tools\, or a folder of it that is not one of
#             the groups build\ test\ research\ setup\); under tools\bench\ every file by its own name, in tools\README.md or
#             in a README.md of its folder or a parent folder up to tools\bench\
#   diary     no dated diary heading (`## 22 Nov ...`, `=== 2026-11-22 ...`) in a tracked .md
#   narrative no session narrative in a tracked .md: a whole line in italics carrying a date (but one that starts with
#             "Verified" / "Measured" / "Checked" ...), a date followed by "we" / "I" / "the driver" / "a session" / "the agent",
#             "round N", "agent report" / "worker hand-back"; a date on a fact ("verified 25 Oct 2026") is not narrative
#   size      a cap for every tracked .md: docs\STATE.md 8 KB, docs\game\** and docs\data\** 80 KB, the rest (designs,
#             compatibility, module docs, tools READMEs, CONTRIBUTING.md) 40 KB; a file already over its cap is refused only
#             when the change makes it larger: a line added, or more than 64 bytes net (an in-place fix passes); a change
#             that pushes a file over its cap is refused
#   budget    every folder holding a tracked .md (docs\**, the modules, tools\**, tests\**, the root's own files as '.') has a
#             total-size and a file-count budget for its own .md files (the table below: today's numbers and a small margin), so
#             splitting a full page does not dodge its cap; a new such folder needs its row here (the maintainer's word)
#   images    no image over 300 KB added to git (generated frames live outside the repository)
#   bmp       no new BMP writer in code (frames are written as PNG / JPEG): a call or definition of a writer (WriteBmp(,
#             SaveBmp( ...), a header written (bfType = 0x4D42), ImageFormat Bmp, D3DXIFF_BMP; readers are not flagged
# README.md, a page for players, has no size cap. CHANGELOG.md and docs\OWNER_WORDS.md are exempt from diary, narrative, size and budget (dated by design).
# diary, narrative and bmp refuse a commit that raises a file's count (an edit of a line already there is not new).
# A git error stops the guard (exit 2): it never reports a clean tree it could not read.
param([switch]$Staged, [switch]$Strict, [string[]]$Only, [switch]$SelfTest, [string]$Root)
$ErrorActionPreference = 'Stop'
$root = if ($Root) { $Root } else { Split-Path $PSScriptRoot -Parent }

# every .md folder's budget: folder = @(files, KB) for its own .md files ('.' = the root's files; 25 Nov 2026: count + 1, size
# + 5 % or + 4 KB, the larger). Raising a number is the maintainer's decision (CONTRIBUTING.md "The regrowth guard"), never a
# session's own. 25 Nov 2026, one home for designs (the maintainer's card): the design halves of the module docs and the design
# notes moved into docs/design; their budgets moved with them. docs/design: 10 % headroom over its 460 KB / 20 files of that day
# (the maintainer's fix pass, 25 Nov 2026), so the next design edit does not need a raise
$budgets = @{
    '.'                                = @(5, 200)   # README.md has no limit of its own (the maintainer, 22 Dec 2026: "Player-facing documents are allowed the room back")
    'docs'                             = @(3, 21)
    'docs/compatibility'               = @(11, 428)
    'docs/data'                        = @(6, 209)
    'docs/data/livesplit'              = @(2, 13)
    'docs/design'                      = @(24, 540)   # 24 files and 540 KB: the maintainer's cards, 4 Dec 2026 (working_goals.md, plan_050.md)
    'docs/game'                        = @(21, 1024)  # 1 MB: the maintainer's card, 9 Dec 2026 ("Raise the limit"; the per-file cap stays)
    'docs/game/missions'               = @(18, 774)
    'docs/game/speedrun'               = @(5, 218)
    'docs/game/speedrun/runners'       = @(10, 149)
    'docs/game/world'                  = @(14, 391)
    'modules/autopilot'                = @(3, 8)
    'modules/autopilot/docs'           = @(1, 6)
    'modules/controller'               = @(3, 10)
    'modules/controller/docs'          = @(5, 50)
    'modules/controller/docs/research' = @(2, 22)
    'modules/display'                  = @(3, 7)
    'modules/hud'                      = @(3, 12)
    'modules/hud/docs'                 = @(4, 44)
    'modules/movies'                   = @(3, 7)
    'modules/npc'                      = @(3, 6)
    'modules/speedrun'                 = @(3, 6)
    'modules/subtitles'                = @(3, 13)
    'modules/subtitles/docs'           = @(3, 27)
    'research'                         = @(2, 7)
    'server/flhook'                    = @(2, 7)
    'subtitles/review'                 = @(2, 5)
    'subtitles/review/docs'            = @(4, 111)
    'tests/game/hud040'                = @(2, 9)
    'tests/manual'                     = @(6, 38)
    'tools'                            = @(2, 22)
    'tools/ai'                         = @(3, 36)
    'tools/ai/agents'                  = @(5, 22)
    'tools/ai/briefs'                  = @(4, 14)
    'tools/ai/rules'                   = @(3, 9)
    'tools/ai/skills/build-and-test'   = @(2, 8)
    'tools/ai/skills/module-cut'       = @(2, 10)
    'tools/ai/skills/new-exe-symbol'   = @(2, 7)
    'tools/ai/skills/web-research'     = @(2, 15)   # the maintainer's card "web-research skill", 28 Nov 2026
    'tools/bench'                      = @(3, 59)
    'tools/research/ghidra'            = @(2, 15)
    'tools/test'                       = @(3, 56)
    'tools/test/harness'               = @(2, 15)
    'tools/test/harness/mousegain'     = @(2, 6)
    'tools/test/mptest'                = @(2, 14)
}
$exempt = @('CHANGELOG.md', 'docs/OWNER_WORDS.md')

if ($SelfTest) {
    # a throw-away repository: a baseline commit with findings that stand (OLD), then a staged change with new ones
    $t = Join-Path ([IO.Path]::GetTempPath()) ("lean_selftest_" + [guid]::NewGuid().ToString('N').Substring(0, 8))
    $fails = 0
    function Check([bool]$Ok, [string]$What, [string]$Got) {
        if ($Ok) { "ok   $What" } else { "FAIL $What"; if ($Got) { $Got -split "`n" | ForEach-Object { "       $_" } }; $script:fails++ }
    }
    function Put([string]$Rel, [string]$Text) {
        $p = Join-Path $t $Rel; [void][IO.Directory]::CreateDirectory((Split-Path $p -Parent)); [IO.File]::WriteAllText($p, $Text)
    }
    $env:GIT_AUTHOR_NAME = $env:GIT_COMMITTER_NAME = 'lean selftest'; $env:GIT_AUTHOR_EMAIL = $env:GIT_COMMITTER_EMAIL = 'selftest'
    function TG { $o = & git.exe -C $t -c core.autocrlf=false @args 2>&1; if ($LASTEXITCODE -ne 0) { throw "git $args : $o" } }
    function Lean([string[]]$A) { $o = & pwsh -NoProfile -File $PSCommandPath -Root $t @A 2>&1 | Out-String; return @{ Code = $LASTEXITCODE; Out = $o } }
    try {
        [void][IO.Directory]::CreateDirectory($t)
        $r = & pwsh -NoProfile -File $PSCommandPath -Root $t 2>&1 | Out-String
        Check ($LASTEXITCODE -eq 2 -and $r -match 'git failed') 'a folder git cannot read stops the guard (exit 2), no clean report' $r
        TG init -q -b main
        Put 'CONTRIBUTING.md' "# c`n## 3. Map`n| ``docs\`` | d |`n| ``tools\`` | t |`n| ``core\`` | c |`n## 4. Next`n"
        Put 'tools/README.md' "| ``lean.ps1`` | x |`n| ``bench/`` | the bench |`n"
        Put 'tools/lean.ps1' '#'
        Put 'tools/bench/README.md' "the bench: ``serve.cpp``.`n"
        Put 'tools/bench/serve.cpp' '//'
        Put 'docs/design/old.md' ("# old`n*The maintainer, 2 Nov 2026: `"go`".*`nreticle round 14 was kept.`n" + ('x' * 41000))
        Put 'docs/game/fact.md' "# fact`nThe value is 3 (verified 25 Oct 2026).`n"
        Put 'docs/design/fix.md' ("# fix`nthe flag is ``..\.claude\no_games.flag```n" + ('y' * 41000) + "`n")
        Put 'docs/design/near.md' ("# near`n" + ('z' * 40900) + "`n")
        Put 'core/grab.cpp' "bool WriteBmp(const char* p);`nvoid A() { WriteBmp(`"a`"); }`n"
        Put 'CHANGELOG.md' "## 25 Nov 2026`n*25 Nov 2026*`n"
        TG add -A; TG commit -q -m base
        $r = Lean @()
        Check ($r.Code -eq 0 -and $r.Out -match 'OLD size docs/design/old.md' -and $r.Out -match 'OLD narrative docs/design/old.md: 2 ' -and $r.Out -match 'OLD bmp core/grab.cpp:1:' -and $r.Out -match 'OLD bmp core/grab.cpp:2:' -and $r.Out -notmatch 'CHANGELOG') 'report: what stands is OLD, exit 0; CHANGELOG exempt' $r.Out
        # the staged change
        Put 'docs/design/old.md' ("# old`n*The maintainer, 2 Nov 2026: `"go`".*`nreticle round 14 was kept.`n" + ('x' * 41000) + "`nmore`n")
        Put 'docs/game/fact.md' "# fact`nThe value is 3 (verified 25 Oct 2026).`nThe cap is 4, measured 3 Nov 2026.`n*Verified in game 4 Nov 2026, HDE 0.7.1.*`n"
        Put 'docs/design/fix.md' ("# fix`nthe flag is ``..\.flvibed\no_games.flag```n" + ('y' * 41000) + "`n")
        Put 'docs/design/near.md' ("# near`n" + ('z' * 40900) + "`nanother line that pushes it over the cap`n" + ('w' * 400) + "`n")
        Put 'docs/game/story.md' "# story`n*14 Nov 2026.*`nOn 14 Nov we moved the panel.`nThe worker's report said so.`n"
        Put 'docs/newtopic/a.md' "# a`n"
        Put 'core/grab.cpp' "bool WriteBmp(const char* p);`nvoid A() { WriteBmp(`"a`"); }`nvoid B() { ReadBmp(`"a`"); }`nvoid C() { SaveFrameBmp(`"b`"); }`n"
        Put 'core/hdr.cpp' "void H(BITMAPFILEHEADER& fh) { fh.bfType = 0x4D42; }`nbool R(BITMAPFILEHEADER& fh) { return fh.bfType == 0x4D42; }`n"
        Put 'tools/bench/kit.cpp' '//'
        Put 'tools/bench/serve.h' '//'
        Put 'tools/bench/README.md' "the bench: ``serve.cpp``, ``serve.h``.`n"
        TG add -A
        $r = Lean @('-Staged')
        $o = $r.Out
        Check ($r.Code -eq 1) 'the staged change is refused (exit 1)' $o
        Check ($o -match 'NEW size docs/design/old.md') 'a file over its cap that grows: NEW' $o
        Check ($o -notmatch 'NEW size docs/design/fix.md') 'a file over its cap fixed in place (a path one byte longer, no line added): not new' $o
        Check ($o -match 'NEW size docs/design/near.md') 'a change that pushes a file over its cap: NEW' $o
        Check ($o -notmatch 'NEW narrative docs/game/fact.md') 'verification dates on facts (inline, an italic "Verified" line): no finding' $o
        Check (@([regex]::Matches($o, 'NEW narrative docs/game/story.md')).Count -eq 3) 'an italic date line, "on 14 Nov we", "the worker''s report": three NEW' $o
        Check ($o -notmatch 'NEW narrative docs/design/old.md') 'narrative already there, the file edited elsewhere: not new' $o
        Check ($o -match 'NEW budget docs/newtopic/' -and $o -notmatch 'NEW budget docs/design') 'a new docs folder without a budget: NEW; an old one: not' $o
        Check ($o -match 'NEW bmp core/grab.cpp:4' -and $o -notmatch 'core/grab.cpp:3' -and $o -match 'NEW bmp core/hdr.cpp:1' -and $o -notmatch 'core/hdr.cpp:2') 'a new writer call and a written header: NEW; readers (ReadBmp, bfType ==): nothing' $o
        Check ($o -match 'NEW tools tools/bench/kit.cpp' -and $o -notmatch 'tools/bench/serve.h') 'a bench file named nowhere: NEW; one named in its folder''s README: ok' $o
        Check ($o -notmatch '(NEW|OLD) topdirs')'the mapped folders on disk: no topdirs finding' $o
        [void][IO.Directory]::CreateDirectory((Join-Path $t 'scratch'))
        $r = Lean @('-Staged')
        Check ($r.Code -eq 1 -and $r.Out -match 'NEW topdirs scratch/: a local folder not in the tree map') 'an untracked folder on disk the map does not name (a tool''s scratch\): NEW' $r.Out
        [IO.Directory]::Delete((Join-Path $t 'scratch'))
        TG commit -q -m next
        # renames: a page over its cap and an image over 300 KB moved as they are are not new (their old paths' head copies)
        $img = [byte[]]::new(310KB); for ($i = 0; $i -lt $img.Length; $i++) { $img[$i] = [byte](($i * 7919) % 251) }
        [void][IO.Directory]::CreateDirectory((Join-Path $t 'docs/design')); [IO.File]::WriteAllBytes((Join-Path $t 'docs/design/big.png'), $img)
        Put 'docs/design/crlf.md' ((1..500 | ForEach-Object { 'c' * 80 }) -join "`n")   # (40,499 bytes as LF, 40,998 with CRLF)
        TG add -A; TG commit -q -m images
        TG mv docs/design/old.md docs/design/old2.md; TG mv docs/design/big.png docs/design/big2.png
        $r = Lean @('-Staged')
        Check ($r.Code -eq 0 -and $r.Out -notmatch 'NEW size docs/design/old2.md' -and $r.Out -notmatch 'NEW images') 'a pure rename of a page over its cap and of a big image: not new (exit 0)' $r.Out
        TG commit -q -m renames
        # the report counts blob sizes: a page under its cap as git stores it (LF) is not over it for its CRLF copy on disk
        [IO.File]::WriteAllText((Join-Path $t 'docs/design/crlf.md'), ((1..500 | ForEach-Object { 'c' * 80 }) -join "`r`n"))
        $r = Lean @('-Only', 'size')
        Check ($r.Out -notmatch 'size docs/design/crlf.md' -and $r.Out -match 'OLD size docs/design/old2.md') 'report: a CRLF copy on disk of a page under its cap (as a blob) is no finding' $r.Out
        # the research\ folders on disk: each under a heading of research\README.md
        Put 'CONTRIBUTING.md' "# c`n## 3. Map`n| ``docs\`` | d |`n| ``tools\`` | t |`n| ``core\`` | c |`n| ``research\`` | r |`n## 4. Next`n"
        Put 'research/README.md' "# research`n- ``game\``: the game's files`n"
        [void][IO.Directory]::CreateDirectory((Join-Path $t 'research/game')); [void][IO.Directory]::CreateDirectory((Join-Path $t 'research/loose'))
        TG add -A; TG commit -q -m research
        $r = Lean @('-Only', 'topdirs')
        Check ($r.Code -eq 1 -and $r.Out -match 'NEW topdirs research/loose/' -and $r.Out -notmatch 'research/game/') 'a folder in research\ under no heading of its README: NEW; one under its heading: none' $r.Out
        [IO.Directory]::Delete((Join-Path $t 'research/loose'))
        # budgets beyond docs\: a tools folder over its file count, a new .md folder with no row
        foreach ($i in 1..4) { Put "tools/test/n$i.md" "# n$i`n" }
        Put 'tools/newdir/a.md' "# a`n"
        TG add -A
        $r = Lean @('-Staged', '-Only', 'budget')
        Check ($r.Code -eq 1 -and $r.Out -match 'NEW budget tools/test/: over its budget' -and $r.Out -match 'NEW budget tools/newdir/: a folder of .md files with no budget') 'budgets beyond docs\: a tools folder over its count, a new .md folder without a row: NEW' $r.Out
    } catch { Check $false "the selftest ran: $($_.Exception.Message)" '' }
    finally { if (Test-Path -LiteralPath $t) { Get-ChildItem -LiteralPath $t -Recurse -Force -File | ForEach-Object { $_.Attributes = 'Normal' }; [IO.Directory]::Delete($t, $true) } }
    if ($fails) { "lean selftest: FAIL ($fails)"; exit 1 }
    'lean selftest: ok'; exit 0
}

$checks = 'topdirs', 'tools', 'diary', 'narrative', 'size', 'budget', 'images', 'bmp'
if ($Only) { $checks = @($Only | ForEach-Object { $_ -split ',' } | Where-Object { $_ }) }
# fail closed: a git error ends the run (exit 2), never an empty list read as a clean tree
function Invoke-RepoGit {
    $o = & git.exe -C $root @args 2>&1
    if ($LASTEXITCODE -ne 0) { throw "git failed (git $($args -join ' ')): $(($o | Select-Object -First 3) -join ' ')" }
    $o | ForEach-Object { "$_" }
}
Set-Alias -Name Git -Value Invoke-RepoGit -Scope Script   # (a function named Git would call itself: names are case-insensitive)
$found = New-Object System.Collections.Generic.List[string]
function Add-Finding([bool]$New, [string]$Check, [string]$Path, [string]$What) {
    $found.Add($(if ($New) { 'NEW' } else { 'OLD' }) + " $Check ${Path}: $What")
}
try {
    # the tree as it would be committed: the index with -Staged, the working tree's tracked files by hand
    $files = @(Git ls-files)
    if (-not $files.Count) { throw 'git failed: no tracked files' }
    $headSize = @{}
    foreach ($l in @(Git ls-tree -r -l HEAD)) { if ($l -match '^\S+ blob \S+\s+(\d+)\t(.*)$') { $headSize[$Matches[2]] = [long]$Matches[1] } }
    $curSize = @{}
    if ($Staged) {
        $oid = @{}
        foreach ($l in @(Git ls-files -s)) { if ($l -match '^\d+ (\S+) \d\t(.*)$') { $oid[$Matches[2]] = $Matches[1] } }
        $ids = @($oid.Values | Sort-Object -Unique)
        $sz = @{}
        if ($ids.Count) {
            $o = $ids | & git.exe -C $root cat-file --batch-check 2>&1
            if ($LASTEXITCODE -ne 0) { throw "git failed (cat-file --batch-check): $o" }
            foreach ($l in $o) { if ("$l" -match '^(\S+) \S+ (\d+)$') { $sz[$Matches[1]] = [long]$Matches[2] } }
        }
        foreach ($k in $oid.Keys) { $curSize[$k] = $sz[$oid[$k]] }
    }
    # blob sizes in both modes (the staged blob; in a report the working tree's size as git stores it, below)
    function Size-Of([string]$Path) { if ($curSize.ContainsKey($Path)) { return $curSize[$Path] } else { return -1 } }
    $added = @{}; $changed = @{}; $renamedFrom = @{}
    if ($Staged) {
        foreach ($l in @(Git diff --cached --name-status -M --diff-filter=ACMR)) {
            $p = $l -split "`t"; $path = $p[-1]
            $changed[$path] = $true
            if ($p[0] -match '^[ACR]') { $added[$path] = $true }
            if ($p[0] -match '^R' -and $p.Count -ge 3) { $renamedFrom[$path] = $p[1] }   # (a rename: the old path's head copy is its past)
        }
    } else {
        # the working tree's sizes as git would store them: the index blob's for a file the working tree leaves as it is; for an
        # edited one the disk size, less one byte per CRLF when the index keeps LF (core.autocrlf); never the CRLF disk size
        $oid = @{}
        foreach ($l in @(Git ls-files -s)) { if ($l -match '^\d+ (\S+) \d\t(.*)$') { $oid[$Matches[2]] = $Matches[1] } }
        $ids = @($oid.Values | Sort-Object -Unique)
        $sz = @{}
        if ($ids.Count) {
            $o = $ids | & git.exe -C $root cat-file --batch-check 2>&1
            if ($LASTEXITCODE -ne 0) { throw "git failed (cat-file --batch-check): $o" }
            foreach ($l in $o) { if ("$l" -match '^(\S+) \S+ (\d+)$') { $sz[$Matches[1]] = [long]$Matches[2] } }
        }
        $edited = @{}; foreach ($l in @(Git diff --name-only)) { $edited[$l] = $true }
        $eol = @{}; foreach ($l in @(Git ls-files --eol)) { $a = $l -split "`t", 2; if ($a.Count -eq 2 -and $a[0] -match '^i/(\S*)') { $eol[$a[1]] = $Matches[1] } }
        foreach ($k in $oid.Keys) {
            $f = Join-Path $root $k
            if (-not $edited[$k] -and $sz.ContainsKey($oid[$k])) { $curSize[$k] = $sz[$oid[$k]]; continue }
            if (-not [IO.File]::Exists($f)) { $curSize[$k] = -1; continue }
            $n = [long](Get-Item -LiteralPath $f).Length
            if ($eol[$k] -in 'lf', 'none', '' -and $n -lt 16MB) { $n -= [regex]::Matches([IO.File]::ReadAllText($f), "`r`n").Count }
            $curSize[$k] = $n
        }
    }
    # a renamed file's head copy (its own path's, else the path it was renamed from)
    function Head-Path([string]$Path) { if (-not $headSize.ContainsKey($Path) -and $renamedFrom.ContainsKey($Path)) { return $renamedFrom[$Path] }; return $Path }
    function Read-Text([string]$Path) {
        if ($Staged -and $changed[$Path]) { return ((Git show ":$Path") -join "`n") }
        # unchanged in the commit (or not staged at all): the disk copy; a file the commit leaves in place while the working
        # tree has removed it (`git commit -- <paths>` beside a staged deletion) is read from the index
        $f = Join-Path $root $Path
        if (Test-Path -LiteralPath $f) { return [IO.File]::ReadAllText($f) }
        if ($Staged) { return ((Git show ":$Path") -join "`n") }
        return ''
    }
    function Read-Head([string]$Path) { $h = Head-Path $Path; if ($headSize.ContainsKey($h)) { return ((Git show "HEAD:$h") -join "`n") } else { return '' } }
    # lines the staged change adds, per file, with their line numbers in the new copy
    $addedLines = @{}
    if ($Staged) {
        $cur = $null; $n = 0
        foreach ($l in @(Git diff --cached -U0 --no-color -M)) {
            if ($l -match '^\+\+\+ b/(.*)$') { $cur = $Matches[1]; $addedLines[$cur] = New-Object System.Collections.Generic.List[object]; continue }
            if ($l -match '^@@ -\S+ \+(\d+)') { $n = [int]$Matches[1]; continue }
            if ($cur -and $l.StartsWith('+') -and -not $l.StartsWith('+++')) { $addedLines[$cur].Add(@($n, $l.Substring(1))); $n++ }
        }
    }
    # a per-line check: OLD = the file's count; NEW = the added lines that match, when the commit raises the count
    function Test-Lines([string]$Check, [string]$Rx, [string[]]$Set, [string]$What, [switch]$PerLine) {
        $opt = [Text.RegularExpressions.RegexOptions]'Multiline, IgnoreCase'
        foreach ($f in $Set) {
            $text = Read-Text $f
            $hits = @([regex]::Matches($text, $Rx, $opt))
            $newHits = @()
            if ($Staged -and $addedLines.ContainsKey($f)) {
                $headN = @([regex]::Matches((Read-Head $f), $Rx, $opt)).Count
                if ($hits.Count -gt $headN) { $newHits = @($addedLines[$f] | Where-Object { [regex]::IsMatch($_[1], $Rx, $opt) }) }
            }
            foreach ($h in $newHits) { Add-Finding $true $Check "${f}:$($h[0])" "$What '$(($h[1].Trim()) -replace '^(.{120}).+$', '$1...')'" }
            $oldN = $hits.Count - $newHits.Count
            if ($oldN -le 0) { continue }
            if ($PerLine) {
                $nl = @(0); for ($i = 0; $i -lt $text.Length; $i++) { if ($text[$i] -eq "`n") { $nl += $i + 1 } }
                foreach ($m in $hits) {
                    $ln = 0; while ($ln + 1 -lt $nl.Count -and $nl[$ln + 1] -le $m.Index) { $ln++ }
                    $line = ($text.Substring($nl[$ln]) -split "`n", 2)[0].Trim()
                    if (@($newHits | Where-Object { $_[0] -eq $ln + 1 }).Count) { continue }
                    Add-Finding $false $Check "${f}:$($ln + 1)" "$What '$($line -replace '^(.{120}).+$', '$1...')'"
                }
            } else { Add-Finding $false $Check $f "$oldN $What(s)" }
        }
    }
    $mds = @($files | Where-Object { $_ -like '*.md' -and $exempt -notcontains $_ })

    if ($checks -contains 'topdirs') {
        $map = Read-Text 'CONTRIBUTING.md'
        $sec = [regex]::Match($map, '(?ms)^## 3\..*?(?=^## )').Value
        $allowed = @{}
        foreach ($m in [regex]::Matches($sec, '(?m)^\|\s*`([^`]+)`')) { $allowed[(($m.Groups[1].Value -replace '\\', '/') -split '/')[0]] = $true }
        foreach ($m in [regex]::Matches($sec, '`([A-Za-z0-9_.-]+)[/\\][^`]*`')) { $allowed[$m.Groups[1].Value] = $true }
        $tops = @($files | Where-Object { $_ -match '/' } | ForEach-Object { ($_ -split '/')[0] } | Sort-Object -Unique)
        $headTops = @{}
        foreach ($p in $headSize.Keys) { if ($p -match '^([^/]+)/') { $headTops[$Matches[1]] = $true } }
        foreach ($t in $tops) {
            if ($t.StartsWith('.') -or $allowed[$t]) { continue }
            Add-Finding ($Staged -and -not $headTops[$t]) 'topdirs' "$t/" 'a top-level folder not in the tree map (CONTRIBUTING.md section 3)'
        }
        # on disk too, in a main checkout (its .git a folder; a lane keeps its own scratch\): a local-only folder the map does not
        # name (a tool's throw-away output belongs in the local state, ..\.flvibed\) is refused while it stands
        if (Test-Path -LiteralPath (Join-Path $root '.git') -PathType Container) {
            $trackedTops = @{}; foreach ($t in $tops) { $trackedTops[$t] = $true }
            foreach ($d in @(Get-ChildItem -LiteralPath $root -Directory -Force)) {
                if ($d.Name.StartsWith('.') -or $allowed[$d.Name] -or $trackedTops[$d.Name]) { continue }
                Add-Finding $true 'topdirs' "$($d.Name)/" 'a local folder not in the tree map (CONTRIBUTING.md section 3; throw-away output goes to ..\.flvibed\)'
            }
            # research\ (local, git-ignored): a folder in it stands under one of research\README.md's headings (a list item
            # "- `name\`: ..."), so the big local data does not regrow as loose folders
            $rd = Join-Path $root 'research'
            if ([IO.Directory]::Exists($rd) -and $files -contains 'research/README.md') {
                $heads = @{}
                foreach ($m in [regex]::Matches((Read-Text 'research/README.md'), '(?m)^\s*[-*]\s+`([A-Za-z0-9_. -]+?)\\?`')) { $heads[$m.Groups[1].Value] = $true }
                foreach ($d in @(Get-ChildItem -LiteralPath $rd -Directory -Force)) {
                    if ($heads[$d.Name]) { continue }
                    Add-Finding $true 'topdirs' "research/$($d.Name)/" 'a local folder in research\ under no heading of research\README.md (put it under its heading, or give it its line there)'
                }
            }
        }
    }

    if ($checks -contains 'tools') {
        $readme = (Read-Text 'tools/README.md') -replace '\\', '/'
        $groups = 'build', 'test', 'research', 'setup'
        $benchReadmes = @{}
        foreach ($f in @($files | Where-Object { $_ -like 'tools/*' -and $_ -ne 'tools/README.md' })) {
            $rel = $f.Substring(6)
            $parts = $rel -split '/'
            $ok = $readme.Contains($rel)
            if ($parts[0] -eq 'bench' -and $parts.Count -gt 1) {
                # the bench: every file by its own name, in this table or a README.md of its folder or a parent up to bench\
                $name = '(?<![\w-])' + [regex]::Escape($parts[-1]) + '(?!\w)'
                if (-not $ok) { $ok = [regex]::IsMatch($readme, $name) }
                for ($i = $parts.Count - 1; -not $ok -and $i -ge 1; $i--) {
                    $rd = 'tools/' + (($parts[0..($i - 1)]) -join '/') + '/README.md'
                    if (-not $benchReadmes.ContainsKey($rd)) { $benchReadmes[$rd] = $(if ($files -contains $rd) { Read-Text $rd } else { '' }) }
                    if ($rd -ne $f) { $ok = [regex]::IsMatch($benchReadmes[$rd], $name) }
                    if ($rd -eq $f) { $ok = $true }
                }
            } else {
                for ($i = 1; -not $ok -and $i -lt $parts.Count; $i++) {
                    $dir = ($parts[0..($i - 1)] -join '/')
                    if ($i -eq 1 -and $groups -contains $dir) { continue }
                    if ($readme.Contains($dir + '/')) { $ok = $true }
                }
            }
            if (-not $ok) { Add-Finding ($Staged -and $added[$f]) 'tools' $f 'no row in tools/README.md (a bench file: named in tools/README.md or its folder''s README.md)' }
        }
    }

    $mon = '(Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec)[a-z]*'
    if ($checks -contains 'diary') {
        Test-Lines 'diary' "^(#{1,6}|={3,})[ \t]*(\S+[ \t]+)?\(?(\d{1,2}(-\d{1,2})?[ \t]+$mon\b|\d{4}-\d{2}-\d{2}|$mon[ \t]+\d{1,2}\b)" $mds 'dated heading'
    }

    if ($checks -contains 'narrative') {
        $date = "(\d{1,2}(-\d{1,2})?[ \t]+$mon\b([ \t]+\d{4})?|\d{4}-\d{2}-\d{2})"
        $verify = '(Verified|Re-?verified|Measured|Checked|Confirmed|Tested|Re-?read|Read|Seen|Reproduced|Sources?)\b'
        $n1 = "^[ \t]*(\*{1,2}|_{1,2})(?![ \t]*$verify)[^*_\r\n]*\b$date[^*_\r\n]*(\*{1,2}|_{1,2})[.:]?[ \t]*\r?$"
        $n2 = "(?<!(verified|measured|checked|confirmed|tested|seen)[ \t]+(on[ \t]+|in[ \t]+game[ \t]+)?)\b$date[,:)]?[ \t]+(we|I|the driver|the lead|(a|the|this)[ \t]+(session|agent|worker|subagent))\b"
        $n3 = '\brounds?[ \t]+\d+(?![.\d])\b'
        $n4 = "\b(agent|worker|subagent|driver)('s)?[ \t]+(report|hand-?back)s?\b"
        Test-Lines 'narrative' "($n1)|($n2)|($n3)|($n4)" $mds 'session narrative'
    }

    function Cap-Of([string]$Path) {
        if ($Path -eq 'docs/STATE.md') { return 8KB }
        if ($Path -eq 'README.md') { return 1MB }   # a page for players
        if ($Path -like 'docs/game/*' -or $Path -like 'docs/data/*') { return 80KB }
        return 40KB
    }
    # an in-place fix of a file already over its cap (a word or a path changed, no line added) is not growth: up to $slack
    # bytes net; more, or any added line, is (so a stream of small commits cannot refill a page line by line)
    $slack = 64
    function Line-Count([string]$Text) { return ([regex]::Matches($Text, "`n")).Count }
    if ($checks -contains 'size') {
        foreach ($f in $mds) {
            $cap = Cap-Of $f
            $now = Size-Of $f
            if ($now -le $cap) { continue }
            $h = Head-Path $f
            $was = if ($headSize.ContainsKey($h)) { $headSize[$h] } else { -1 }
            $new = $false
            if ($Staged -and $changed[$f]) {
                if ($was -le $cap) { $new = $true }   # the commit pushes it over its cap (or adds it over)
                elseif ($now -gt $was) { $new = ($now - $was -gt $slack) -or ((Line-Count (Read-Text $f)) -gt (Line-Count (Read-Head $f))) }
            }
            Add-Finding $new 'size' $f ("{0:N1} KB over its cap of {1} KB{2}" -f ($now / 1KB), ($cap / 1KB), $(if ($was -gt $cap -and -not $new) { ' (already over: report only until it shrinks; an in-place fix passes)' } else { '' }))
        }
    }

    if ($checks -contains 'budget') {
        # every folder holding a tracked .md (the root's own files are the folder '.')
        $dirOf = { param($f) if ($f.Contains('/')) { $f.Substring(0, $f.LastIndexOf('/')) } else { '.' } }
        $now = @{}; $was = @{}
        foreach ($f in $mds) { $d = & $dirOf $f; if (-not $now[$d]) { $now[$d] = @(0, 0L) }; $now[$d][0]++; $now[$d][1] += [Math]::Max(0, (Size-Of $f)) }
        foreach ($f in @($headSize.Keys | Where-Object { $_ -like '*.md' -and $exempt -notcontains $_ })) { $d = & $dirOf $f; if (-not $was[$d]) { $was[$d] = @(0, 0L) }; $was[$d][0]++; $was[$d][1] += $headSize[$f] }
        $touched = @{}; foreach ($p in $changed.Keys) { $touched[(& $dirOf $p)] = $true }
        foreach ($d in @($now.Keys | Sort-Object)) {
            $n = $now[$d]; $w = if ($was[$d]) { $was[$d] } else { @(0, 0L) }
            if (-not $budgets.ContainsKey($d)) {
                Add-Finding ($Staged -and $touched[$d] -and $w[0] -eq 0) 'budget' "$d/" "a folder of .md files with no budget ($($n[0]) files, $([Math]::Ceiling($n[1] / 1KB)) KB): a new folder gets its row in tools\lean.ps1 only on the maintainer's word"
                continue
            }
            $b = $budgets[$d]
            $over = @()
            if ($n[0] -gt $b[0]) { $over += "$($n[0]) files, budget $($b[0])" }
            if ($n[1] -gt $b[1] * 1KB) { $over += "$([Math]::Ceiling($n[1] / 1KB)) KB, budget $($b[1]) KB" }
            if (-not $over.Count) { continue }
            $grew = $n[0] -gt $w[0] -or $n[1] -gt $w[1] + $slack
            Add-Finding ($Staged -and $touched[$d] -and $grew) 'budget' "$d/" ("over its budget: " + ($over -join '; ') + ' (condense, or move to a folder with room)')
        }
    }

    if ($checks -contains 'images') {
        foreach ($f in @($files | Where-Object { $_ -match '\.(png|jpe?g|gif|bmp|webp|tga|dds|tiff?)$' })) {
            $s = Size-Of $f
            # (a renamed image is new only when it grew: its old path's head size is its past)
            $h = Head-Path $f
            $isNew = $Staged -and $added[$f] -and -not ($h -ne $f -and $headSize.ContainsKey($h) -and $s -le $headSize[$h])
            if ($s -gt 300KB) { Add-Finding $isNew 'images' $f ("{0:N0} KB image (cap 300 KB for a new one)" -f ($s / 1KB)) }
        }
    }

    if ($checks -contains 'bmp') {
        # writers only: a writer's call or definition, a BMP header being written, an encoder asked for BMP (readers pass)
        $rx = '\b(Write|Save|Dump|Store)\w*Bmp\w*\s*\(|\bbfType\s*=(?!=)\s*0x4D42|BITMAPFILEHEADER\s+\w+\s*=\s*\{\s*0x4D42|ImageFormat(\]::|\.)Bmp\b|D3DXIFF_BMP|\.save\([^)\r\n]*\.bmp\b|format\s*=\s*[''"]BMP'
        $code = @($files | Where-Object { $_ -match '^(core|modules|tools|tests|server)/' -and $_ -match '\.(cpp|h|hpp|c|cs|ps1|py|js)$' -and $_ -ne 'tools/lean.ps1' })
        if ($Staged) { $code = @($code | Where-Object { $changed[$_] }) }
        Test-Lines 'bmp' $rx $code 'a BMP writer' -PerLine
    }
} catch {
    "lean: $($_.Exception.Message)"
    'lean: stopped: the guard could not read the repository (fail closed: nothing is reported clean)'
    exit 2
}

$newN = @($found | Where-Object { $_ -like 'NEW *' }).Count
$oldN = $found.Count - $newN
# with -Staged only what the commit touches is listed (the rest of the tree: run it by hand)
$found | Where-Object { -not $Staged -or $_ -like 'NEW *' -or $changed[((($_ -split ' ', 3)[2] -split ': ', 2)[0] -replace ':\d+$', '' -replace '/$', '')] } | ForEach-Object { $_ }
"lean: $newN new, $oldN already in the tree ($($checks -join ', '))"
if ($newN -gt 0) {
    if ($Staged) { 'lean: the commit adds what the regrowth guard refuses (CONTRIBUTING.md "The regrowth guard"); fix it, or commit with --no-verify only on the maintainer''s word' }
    exit 1
}
if ($Strict -and $oldN -gt 0) { exit 1 }
exit 0
