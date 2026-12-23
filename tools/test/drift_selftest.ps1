# Self-test of drift_check.ps1's `bytes` scanner (audit 172_ idea 6): Find-ControlBytes names the lines of a document that hold a
# control character an eaten backslash leaves ("\b" -> BS, "\a" -> BEL, "\t" -> TAB inside a path); TAB, CR and LF are not damage.
# The function is taken from the script's AST (the review itself is not run). No game.
# Usage (PowerShell tool): tools\test\drift_selftest.ps1     exit 0 = PASS, 1 = FAIL.
$ErrorActionPreference = 'Stop'
$script = Join-Path $PSScriptRoot 'drift_check.ps1'
$errors = $null
$ast = [Management.Automation.Language.Parser]::ParseFile($script, [ref]$null, [ref]$errors)
if ($errors.Count) { Write-Host "FAIL: drift_check.ps1 does not parse: $($errors[0].Message)"; exit 1 }
$fn = $ast.Find({ param($n) $n -is [Management.Automation.Language.FunctionDefinitionAst] -and $n.Name -eq 'Find-ControlBytes' }, $true)
if (-not $fn) { Write-Host 'FAIL: drift_check.ps1 defines no Find-ControlBytes'; exit 1 }
. ([scriptblock]::Create($fn.Extent.Text))
$fails = 0
function Check([string]$what, [bool]$ok) { Write-Host ("  {0}  {1}" -f $(if ($ok) { 'ok  ' } else { 'FAIL' }), $what); if (-not $ok) { $script:fails++ } }
$dir = Join-Path ([IO.Path]::GetTempPath()) ("drift_selftest_" + [Guid]::NewGuid().ToString('N').Substring(0, 8))
$null = [IO.Directory]::CreateDirectory($dir)
try {
    $clean = Join-Path $dir 'clean.md'; $bad = Join-Path $dir 'bad.md'
    [IO.File]::WriteAllText($clean, "# title`r`n| a`tb |`r`n`tindented`r`nplain text with C:\Work\build\bench\texts.tsv`r`n")
    # line 3 holds a BS (\b eaten), line 4 a form feed, line 5 a BEL (\a), line 6 an ESC
    [IO.File]::WriteAllText($bad, "ok line`ntwo`n164_ideas$([char]8)undle_1.md`nfeed$([char]12)`ncore\game$([char]7)rrival`nesc$([char]27)[0m`nlast`n")
    # (172_ VERIFY 4) a lone CR or a TAB inside a path, alone on its line: line 2 "\r" eaten, line 3 "\t" eaten after a \,
    # line 4 a TAB before a / in the same word; line 5 a TAB between words and line 6 a CRLF ending are not damage
    $lone = Join-Path $dir 'lone.md'
    [IO.File]::WriteAllText($lone, "ok`nsee research$([char]13)epos\freelancer-hd-edition`nC:\Work\build\bench$([char]9)exts.tsv`nfixtures$([char]9)eta/lr_a.tsv`nword$([char]9)word`r`nlast`r`n")
    $hits = @(Find-ControlBytes @($clean, $bad, $lone))
    Check 'lone CR inside a path on line 2' ($hits -contains "${lone}:2")
    Check 'TAB after a \ on line 3' ($hits -contains "${lone}:3")
    Check 'TAB before a / on line 4' ($hits -contains "${lone}:4")
    Check 'TAB between words, CRLF endings: not named' (-not ($hits -contains "${lone}:5") -and -not ($hits -contains "${lone}:6") -and -not ($hits -contains "${lone}:1"))
    $hits = @($hits | Where-Object { $_ -notlike "$lone*" })
    Check 'a clean document (TAB, CR, LF, backslashes) reports nothing' (-not ($hits | Where-Object { $_ -like "$clean*" }))
    Check 'BS on line 3' ($hits -contains "${bad}:3")
    Check 'FF on line 4' ($hits -contains "${bad}:4")
    Check 'BEL on line 5' ($hits -contains "${bad}:5")
    Check 'ESC on line 6' ($hits -contains "${bad}:6")
    Check 'no other line is named' ($hits.Count -eq 4)
} finally { [IO.Directory]::Delete($dir, $true) }
if ($fails) { Write-Host "FAIL: $fails check(s)"; exit 1 }
Write-Host 'PASS'
