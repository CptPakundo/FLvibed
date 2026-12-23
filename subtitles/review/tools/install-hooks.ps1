# Installs FLvibed's local pre-commit hook (hooks are not versioned) with the subtitle review step chained after the
# privacy guard:
#   pre-commit.privacy - the privacy guard (refuses e-mail addresses, the dev user name, user-profile paths). An
#                        existing local guard (the old pre-commit) is kept as it is and only renamed; without one it
#                        is generated here.
#   pre-commit         - runs pre-commit.privacy, then the regrowth guard (tools/lean.ps1 -Staged), then the doc link check on
#                        the staged documents' added lines (tools/build/docrefs.py --staged), then the tagged-debug-probe
#                        check on the staged lines outside .md / .txt, then, when a review product is staged
#                        (subtitles/review/FLSubtitles/data/subtitles.tsv | movies.tsv | mixes.tsv | word_times.tsv) or one of the
#                        published copies in modules/subtitles/data:
#                          1. re-aligns the word timings when the review subtitles.tsv is staged
#                             (FLSubtitles/aligner/align_words.py, incremental) and stages word_times.tsv;
#                          2. publishes the review products into modules/subtitles/data (tools/publish.ps1) and stages them,
#                             so the commit carries the review change and its published copy together.
#                        In a `git commit -- <paths>` commit the hook cannot stage extra files: it writes them and
#                        refuses the commit; commit again with those paths added.
# The guard's exceptions (the maintainer, 9 Dec 2026, "Allow those five"): the files of tools/build/privacy_allow.tsv as
# the commit stages it, each left out of the check only while its staged bytes have the listed SHA-256 (no list in the
# index, or no sha256sum: no exception). An existing guard gets the exception block once, its own words kept.
# The project's own public addresses (the maintainer, 24 Dec 2026, "Allow these two"): the list's rows `address <tab> <address>`, only of
# the forms github.com/<account>/<project> and <account>.github.io/<project>. The address alone is taken out of a line before it is
# checked: the same name anywhere else in that line is still refused.
# Run once per clone (idempotent). -ExtraWords: more personal words for a generated guard (e.g. a mail provider),
# never written to the repository. -SelfTest: the guard (generated and upgraded) in a temporary repository: a listed file
# with its exact bytes passes; the same file edited, the same bytes at another path and another file with an e-mail are
# refused; installs nothing.
param([string[]]$ExtraWords = @(), [switch]$SelfTest)
$ErrorActionPreference = 'Stop'
$repo = (git -C $PSScriptRoot rev-parse --show-toplevel).Trim()
$hooks = (git -C $repo rev-parse --path-format=absolute --git-path hooks).Trim() # (a lane's worktree shares the main checkout's)
$lf = { param($s) $s.Replace("`r`n", "`n") }
$marker = '# FLvibed pre-commit chain (subtitles/review/tools/install-hooks.ps1)'
$pre = Join-Path $hooks 'pre-commit'
$guard = Join-Path $hooks 'pre-commit.privacy'

$allowMark = '# exceptions: tools/build/privacy_allow.tsv'
$allowBlock = @'
# exceptions: tools/build/privacy_allow.tsv (as staged) names files whose exact bytes (SHA-256) may carry an address
set -- .
tab=$(printf '\t')
if command -v sha256sum >/dev/null 2>&1 && list=$(git show :tools/build/privacy_allow.tsv 2>/dev/null); then
  while IFS="$tab" read -r p h rest; do
    case "$p" in ''|'#'*) continue ;; esac
    s=$(git show ":$p" 2>/dev/null | sha256sum | cut -d' ' -f1)
    [ -n "$h" ] && [ "$s" = "$h" ] && set -- "$@" ":(exclude,literal)$p"
  done <<EOF
$list
EOF
fi
'@
$diffOld = 'hits=$(git diff --cached -U0 --no-color | grep'
$diffNew = 'hits=$(git diff --cached -U0 --no-color -- "$@" | grep'
$addrMark = '# addresses: tools/build/privacy_allow.tsv'
$addrBlock = @'
# addresses: tools/build/privacy_allow.tsv (as staged), rows "address": the project's own public pages, each taken out of a line before the check
strip='s/^//'
for a in $(git show :tools/build/privacy_allow.tsv 2>/dev/null | tr -d '\r' | sed -n "s/^address$(printf '\t')//p"); do
  printf '%s\n' "$a" | grep -q -E '^(github[.]com/[A-Za-z0-9-]+|[a-z0-9-]+[.]github[.]io)/[A-Za-z0-9_-]+$' || continue
  a=$(printf '%s' "$a" | sed 's/[.]/[.]/g')
  strip="$strip;s#(^|[^A-Za-z0-9._-])$a([^A-Za-z0-9_-]|\$)#\1\2#g"
done
'@
$plusOld = "grep '^+' | grep -v '^+++' \"
$plusNew = "grep '^+' | grep -v '^+++' | sed -E `"`$strip`" \"
$template = @'
#!/bin/sh
# Privacy guard (local only): refuse commits whose added lines contain personal details:
# e-mail addresses, the dev machine's user name, or Windows user-profile paths.
# Allowed addresses: the neutral repo identity and the Claude co-author trailer.
hits=$(git diff --cached -U0 --no-color | grep '^+' | grep -v '^+++' \
  | grep -i -E 'PERSONAL|[A-Za-z]:.Users.|[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+[.][A-Za-z]{2,}' \
  | grep -v -E 'noreply@anthropic[.]com|dev@flcontroller[.]invalid|dev@flsubtitles[.]invalid|dev@flvibed[.]invalid')
if [ -n "$hits" ]; then
  echo "pre-commit: personal details (e-mail / user name / user path) in staged changes:" >&2
  echo "$hits" | head -20 >&2
  exit 1
fi
exit 0
'@
# a guard's text with the exception block (once; a guard whose diff line is not the known one is refused: merge by hand)
function Add-GuardAllow([string]$text) {
    $text = & $lf $text
    if ($text.Contains($allowMark)) { return $text }
    $at = $text.IndexOf($diffOld)
    if ($at -lt 0 -or $text.IndexOf($diffOld, $at + 1) -ge 0) { throw "the privacy guard's diff line is not the known one: add the exception block by hand" }
    return $text.Substring(0, $at) + (& $lf $allowBlock) + "`n" + $diffNew + $text.Substring($at + $diffOld.Length)
}
# the same for the project's own addresses (after Add-GuardAllow: it stands before the known diff line)
function Add-GuardAddress([string]$text) {
    if ($text.Contains($addrMark)) { return $text }
    $at = $text.IndexOf($diffNew)
    if ($at -lt 0 -or -not $text.Contains($plusOld)) { throw "the privacy guard's diff line is not the known one: add the address block by hand" }
    return ($text.Substring(0, $at) + (& $lf $addrBlock) + "`n" + $text.Substring($at)).Replace($plusOld, $plusNew)
}
function Write-Atomic([string]$path, [string]$text) {
    $tmp = "$path.new"
    [IO.File]::WriteAllText($tmp, $text)
    Move-Item -LiteralPath $tmp -Destination $path -Force
}

if ($SelfTest) {
    $sh = Join-Path (Split-Path (Split-Path (Get-Command git).Source)) 'bin\sh.exe'
    if (-not (Test-Path $sh)) { $sh = 'sh' }
    $t = Join-Path ([IO.Path]::GetTempPath()) ("flv_guard_" + [guid]::NewGuid().ToString('N').Substring(0, 8))
    $fails = 0
    try {
        $null = New-Item -ItemType Directory -Path $t
        git -C $t init -q; git -C $t config user.email dev@flvibed.invalid; git -C $t config user.name t; git -C $t config core.autocrlf false
        $list = Join-Path $repo 'tools\build\privacy_allow.tsv'
        $row = (Get-Content -LiteralPath $list | Where-Object { $_ -and -not $_.StartsWith('#') } | Select-Object -First 1).Split("`t")
        $real = Join-Path $repo $row[0]
        if (-not (Test-Path -LiteralPath $real)) { throw "the list's first file $($row[0]) is not in this checkout" }
        $null = New-Item -ItemType Directory -Force -Path (Join-Path $t 'tools\build'), (Split-Path (Join-Path $t $row[0]))
        Copy-Item -LiteralPath $list -Destination (Join-Path $t 'tools\build\privacy_allow.tsv')
        $bytes = [IO.File]::ReadAllBytes($real)
        # generated: as a new clone gets it; upgraded: a guard of the old text (no block) given the block, as an existing clone
        $old = "#!/bin/sh`n# an older guard`n" + (& $lf $template.Replace('PERSONAL', 'zz-no-word')).Substring(10)
        $who = ((Get-Content -LiteralPath $list | Where-Object { $_ -like "address`tgithub.com/*" } | Select-Object -First 1) -split '/')[1]
        $old = $old.Replace('zz-no-word', $who.ToLower())
        $guards = @{ generated = (Add-GuardAddress (Add-GuardAllow $template.Replace('PERSONAL', $who.ToLower()))); upgraded = (Add-GuardAddress (Add-GuardAllow $old)) }
        if ((Add-GuardAddress (Add-GuardAllow $guards['upgraded'])) -ne $guards['upgraded']) { "FAIL: a second upgrade changed the guard"; $fails++ }
        $mail = 'someone' + [char]64 + 'example.org'
        $say = { param($x) [Text.Encoding]::ASCII.GetBytes("$x`n") }
        $cases = @(
            @{ name = 'both public addresses'; path = 'a.md'; data = (& $say "see https://github.com/$who/FLvibed/issues, https://$($who.ToLower()).github.io/FLvibed/ and (github.com/$who/FLvibed)"); pass = $true },
            @{ name = 'the name beside the address'; path = 'a.md'; data = (& $say "https://github.com/$who/FLvibed by $who"); pass = $false },
            @{ name = 'another project of the account'; path = 'a.md'; data = (& $say "https://github.com/$who/other"); pass = $false },
            @{ name = 'a longer project name'; path = 'a.md'; data = (& $say "https://github.com/$who/FLvibed-private"); pass = $false },
            @{ name = 'a longer host'; path = 'a.md'; data = (& $say "https://x.$($who.ToLower()).github.io/FLvibed"); pass = $false },
            @{ name = 'an e-mail beside the address'; path = 'a.md'; data = (& $say "https://github.com/$who/FLvibed $mail"); pass = $false },
            @{ name = 'the listed file, its exact bytes'; path = $row[0]; data = $bytes; pass = $true },
            @{ name = 'the listed file with one byte changed'; path = $row[0]; data = ($bytes + [byte]0x0A); pass = $false },
            @{ name = 'the same bytes at another path'; path = 'other/OFL_copy.txt'; data = $bytes; pass = $false },
            @{ name = 'another file with an e-mail'; path = 'notes.txt'; data = [Text.Encoding]::ASCII.GetBytes("mail $mail`n"); pass = $false },
            @{ name = 'the listed file beside another file with an e-mail'; path = $row[0]; data = $bytes; extra = $true; pass = $false })
        foreach ($k in 'generated', 'upgraded') {
            $gp = Join-Path $t "guard_$k.sh"
            [IO.File]::WriteAllText($gp, $guards[$k])
            foreach ($c in $cases) {
                git -C $t rm -q -r --cached . 2>$null | Out-Null
                git -C $t add tools/build/privacy_allow.tsv
                $f = Join-Path $t $c.path
                $null = New-Item -ItemType Directory -Force -Path (Split-Path $f)
                [IO.File]::WriteAllBytes($f, $c.data)
                git -C $t add -- $c.path
                if ($c.extra) { [IO.File]::WriteAllText((Join-Path $t 'notes.txt'), "mail $mail`n"); git -C $t add notes.txt }
                Push-Location $t
                try { $said = (& $sh $gp 2>&1 | Out-String).Trim(); $ok = $LASTEXITCODE -eq 0 } finally { Pop-Location }
                Remove-Item -LiteralPath $f -Force
                if ($c.extra) { Remove-Item -LiteralPath (Join-Path $t 'notes.txt') -Force }
                # (a refusal counts only as the guard's own: its message, not a shell error)
                $v = if ($ok -eq $c.pass -and ($ok -or $said -match 'personal details')) { 'ok  ' } else { $fails++; 'FAIL' }
                "$v $k guard: $($c.name): $(if ($ok) { 'passed' } else { 'refused' })$(if ($v -eq 'FAIL' -and $said) { " ($said)" })"
            }
        }
    } finally {
        if (Test-Path -LiteralPath $t) {
            foreach ($x in [IO.Directory]::GetFiles($t, '*', 'AllDirectories')) { [IO.File]::SetAttributes($x, 'Normal') } # (git's objects are read-only)
            [IO.Directory]::Delete($t, $true)
        }
    }
    if ($fails) { "install-hooks selftest: $fails FAILED"; exit 1 }
    "install-hooks selftest: all hold"
    exit 0
}

if ((Test-Path $pre) -and -not (Select-String -Path $pre -SimpleMatch $marker -Quiet)) {
    if (Test-Path $guard) { throw "both $pre (not ours) and $guard exist; merge them by hand" }
    Move-Item $pre $guard
    "kept the existing pre-commit as pre-commit.privacy"
}
if (-not (Test-Path $guard)) {
    # The personal words are filled in at install time, so this script holds no personal data: this machine's user
    # name, -ExtraWords and the mail provider of the global git identity.
    $words = @($env:USERNAME.ToLower()) + $ExtraWords
    $mail = (git config --global user.email 2>$null)
    if ($mail -match '@([^.]+)\.') { $words += $Matches[1].ToLower() }
    $personal = ($words | Where-Object { $_ } | ForEach-Object { $_.ToLower() -replace '[^a-z0-9._-]', '' } |
        Select-Object -Unique) -join '|'
    Write-Atomic $guard (Add-GuardAddress (Add-GuardAllow $template.Replace('PERSONAL', $personal)))
    "generated pre-commit.privacy"
} else {
    $had = [IO.File]::ReadAllText($guard)
    $up = Add-GuardAddress (Add-GuardAllow $had)
    if ($up -ne (& $lf $had)) { Write-Atomic $guard $up; "pre-commit.privacy: the exception blocks added (tools/build/privacy_allow.tsv)" }
}

$chain = @'
#!/bin/sh
MARKER
# 1. the privacy guard (local, not versioned)
"$(dirname "$0")/pre-commit.privacy" "$@" || exit 1

# 1b. the regrowth guard (CONTRIBUTING.md "The regrowth guard"; skipped in a checkout that has none yet, such as an older lane)
ps=pwsh; command -v pwsh >/dev/null 2>&1 || ps=powershell
if [ -f tools/lean.ps1 ]; then
  "$ps" -NoProfile -ExecutionPolicy Bypass -File tools/lean.ps1 -Staged >&2 || exit 1
fi

# 1c. the doc link check (tools/build/docrefs.py --staged): only the lines the commit adds to staged .md files; a reference
# that was already broken is the full run's report, never a refusal here. The repository's Python, else one on PATH
if [ -f tools/build/docrefs.py ] && git diff --cached --name-only | grep -q '[.]md$'; then
  py=research/tools/ocr/.venv/Scripts/python.exe
  [ -x "$py" ] || py=$(command -v python3 || command -v python)
  if [ -n "$py" ]; then
    "$py" -I tools/build/docrefs.py --staged >&2 || { echo "pre-commit: a staged document names a path that is not there (above)" >&2; exit 1; }
  else
    echo "pre-commit: no Python found, the doc link check was skipped" >&2
  fi
fi

# 1d. no tagged debug probe: a temporary probe line carries the tag (an opening bracket, DEBUG-, a name) so it is found
# and removed before the commit; an
# added line with the tag outside .md / .txt refuses (the pattern is split in two so this file carries no tag itself)
tag='\[DEBU''G-'
probes=$(git diff --cached -U0 --no-color -- . ':(exclude)*.md' ':(exclude)*.txt' | grep -E "^\+.*$tag" | grep -v '^+++')
if [ -n "$probes" ]; then
  echo "pre-commit: a tagged debug probe in the staged lines (remove it, or its tag if it stays):" >&2
  echo "$probes" | head -10 >&2
  exit 1
fi

# 2. the subtitle review products (subtitles/review/CLAUDE.md "Publishing")
R=subtitles/review/FLSubtitles
staged=$(git diff --cached --name-only)
echo "$staged" | grep -q -E "^($R/data/(subtitles|movies|mixes|word_times)|modules/subtitles/data/(subtitles|movies|mixes|word_times))[.]tsv$" || exit 0
# a `git commit -- <paths>` commit runs on a temporary index: files the hook writes cannot be staged into it
partial=0
case "$GIT_INDEX_FILE" in *next-index*) partial=1 ;; esac
# changed subtitle text: its word timings are aligned again (user, 22 Oct 2026: "anything that was changed would need
# to have its forced alignment re-run"; incremental) and committed with it
if echo "$staged" | grep -q -E "^$R/data/subtitles[.]tsv$"; then
  py=$R/aligner/.venv/Scripts/python.exe
  if [ ! -x "$py" ]; then
    echo "pre-commit: subtitles.tsv changed but the aligner is not set up (cd $R/aligner; uv sync)" >&2
    exit 1
  fi
  log=$R/out/align_words.log
  mkdir -p $R/out
  if "$py" -I $R/aligner/align_words.py > "$log" 2>&1; then
    grep -E '^[0-9]+ lines|^done' "$log" >&2
  else
    echo "pre-commit: word alignment FAILED (see $log)" >&2
    exit 1
  fi
  if [ $partial = 1 ]; then
    if ! git diff --quiet -- $R/data/word_times.tsv; then
      echo "pre-commit: word_times.tsv was re-aligned; commit again with $R/data/word_times.tsv in the paths" >&2
      exit 1
    fi
  else
    git add $R/data/word_times.tsv
  fi
fi
ps=pwsh; command -v pwsh >/dev/null 2>&1 || ps=powershell
if [ $partial = 1 ]; then
  "$ps" -NoProfile -ExecutionPolicy Bypass -File subtitles/review/tools/publish.ps1 -NoStage -Quiet >&2
  rc=$?
  if [ $rc = 2 ]; then echo "pre-commit: commit again with modules/subtitles/data/subtitles.tsv movies.tsv mixes.tsv word_times.tsv in the paths" >&2; exit 1; fi
  [ $rc = 0 ] || { echo "pre-commit: publishing the subtitle data FAILED" >&2; exit 1; }
else
  "$ps" -NoProfile -ExecutionPolicy Bypass -File subtitles/review/tools/publish.ps1 -Quiet >&2 \
    || { echo "pre-commit: publishing the subtitle data FAILED" >&2; exit 1; }
fi
exit 0
'@
[IO.File]::WriteAllText($pre, (& $lf $chain.Replace('MARKER', $marker)))
"installed pre-commit (privacy guard, regrowth guard, doc link check, debug-probe check, subtitle review step) in $hooks"
