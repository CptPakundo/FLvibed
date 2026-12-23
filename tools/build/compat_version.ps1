# How far behind a compatibility row's last real start is, BY VERSION, not by days (audit 164_ bundle 15 idea 4, 17 Nov 2026).
# A day count says "0 d ago" for a start of 0.4.8 even when 0.4.9 was built since; the count of releases between the version a
# game last ran FLvibed as and the current one does not age that way. Dot-sourced by compat_table.ps1 (the table's `status`) and
# package.ps1 (the behind-rows it prints before packaging); run alone with -Check for the comparison's own cases (exit 0 / 1).
# Version source: core\version.h (the current one) and CHANGELOG.md's "## <version> ..." headings (the versions that exist).
# "n releases behind" counts changelog versions v with started < v <= current, so the unreleased section of the current version
# counts (0.4.8 -> 0.4.9 is 1). A started version the changelog does not list is still ordered numerically (it is only never counted).
param([switch]$Check)

# a sortable key for "0.4.5.8", "0.3.5rc", "0.2.7a": four numbers, then the suffix's rank (rc before the release, a letter after it)
function ConvertTo-VersionKey([string]$VersionText) {
    $m = [regex]::Match($VersionText.Trim(), '^(\d+(?:\.\d+)*)([A-Za-z]*)$')
    if (-not $m.Success) { return $null }
    $nums = @($m.Groups[1].Value.Split('.') | ForEach-Object { [int]$_ })
    while ($nums.Count -lt 4) { $nums += 0 }
    $suffix = $m.Groups[2].Value.ToLower()
    $rank = if (-not $suffix) { 1 } elseif ($suffix -match '^(rc|beta|alpha|pre)') { 0 } else { 2 }
    return ($nums[0..3] + $rank)
}
# -1 / 0 / 1, or $null when either text is not a version
function Compare-FlvVersion([string]$A, [string]$B) {
    $ka = ConvertTo-VersionKey $A; $kb = ConvertTo-VersionKey $B
    if ($null -eq $ka -or $null -eq $kb) { return $null }
    for ($i = 0; $i -lt $ka.Count; $i++) { if ($ka[$i] -ne $kb[$i]) { return $(if ($ka[$i] -lt $kb[$i]) { -1 } else { 1 }) } }
    return 0
}
# the versions CHANGELOG.md has a "## <version>" heading for (unreleased ones too)
function Get-ChangelogVersions([string]$ChangelogText) {
    @([regex]::Matches($ChangelogText, '(?m)^##[ \t]+(\S+)') | ForEach-Object { $_.Groups[1].Value } | Where-Object { $null -ne (ConvertTo-VersionKey $_) })
}
# whole releases between the started version and the current one; $null when it cannot be said (no start, unreadable version)
function Get-VersionsBehind([string]$Started, [string]$Current, [string[]]$Listed) {
    $c = Compare-FlvVersion $Started $Current
    if ($null -eq $c) { return $null }
    if ($c -ge 0) { return 0 }
    return @($Listed | Where-Object { (Compare-FlvVersion $Started $_) -lt 0 -and (Compare-FlvVersion $_ $Current) -le 0 } | Select-Object -Unique).Count
}
# the sentence a row carries; never "ok"
function Format-VersionsBehind([string]$Started, [string]$Current, [string[]]$Listed) {
    if ($Started -eq '-' -or -not $Started) { return 'never started' }
    $n = Get-VersionsBehind $Started $Current $Listed
    if ($null -eq $n) { return "last started on $Started; current ${Current}: cannot compare" }
    if ($n -eq 0) { return "last started on $Started; current ${Current}: up to date" }
    "last started on $Started; current ${Current}: $n release$(if ($n -ne 1) { 's' }) behind"
}
function Get-CurrentVersion([string]$Root) {
    ([regex]::Match([IO.File]::ReadAllText((Join-Path $Root 'core\version.h')), '#define FLV_VERSION "([^"]+)"')).Groups[1].Value
}

if ($Check) {
    $bad = 0
    $log = "## 0.4.9 (unreleased)`nx`n## 0.4.8 (15 Nov)`n## 0.4.7 (15 Nov)`n## 0.4.5.8 (8 Nov)`n## 0.4.0 (7 Nov)`n## 0.3.5rc (test)`n## 0.3.0 - 5 Nov`n## 0.2.7a - 4 Nov`n## 0.2.7 - 4 Nov`n### 0.9.9`n## notes"
    $list = Get-ChangelogVersions $log
    $cases = @(
        @('0.4.8', '0.4.9', 1), @('0.4.9', '0.4.9', 0), @('0.5.0', '0.4.9', 0), @('0.4.7', '0.4.9', 2), @('0.4.0', '0.4.9', 4),
        @('0.4.5', '0.4.8', 3),        # 0.4.5 is not listed; 0.4.5.8, 0.4.7 and 0.4.8 are newer
        @('0.3.5rc', '0.3.5rc', 0), @('0.3.0', '0.3.5rc', 1), @('0.2.7', '0.2.7a', 1), @('0.2.7a', '0.3.0', 1),
        @('0.4.10', '0.4.9', 0),       # numeric, not text order
        @('-', '0.4.9', $null), @('junk', '0.4.9', $null), @('0.4.8', '', $null))
    foreach ($k in $cases) {
        $got = Get-VersionsBehind $k[0] $k[1] $list
        if ($got -ne $k[2] -or (($null -eq $got) -ne ($null -eq $k[2]))) { "FAIL Get-VersionsBehind '$($k[0])' -> '$($k[1])': expected $($k[2]), got $got"; $bad++ }
    }
    if ($list.Count -ne 9) { "FAIL Get-ChangelogVersions: expected 9 versions (### and prose headings skipped), got $($list.Count)"; $bad++ }
    foreach ($k in @(@('0.4.8', '0.4.9', 'last started on 0.4.8; current 0.4.9: 1 release behind'),
                     @('0.4.0', '0.4.9', 'last started on 0.4.0; current 0.4.9: 4 releases behind'),
                     @('0.4.9', '0.4.9', 'last started on 0.4.9; current 0.4.9: up to date'),
                     @('-', '0.4.9', 'never started'))) {
        $got = Format-VersionsBehind $k[0] $k[1] $list
        if ($got -ne $k[2]) { "FAIL Format-VersionsBehind '$($k[0])': expected '$($k[2])', got '$got'"; $bad++ }
    }
    if ($bad) { "compat_version: $bad case(s) FAILED" } else { "compat_version: all cases pass" }
    exit $(if ($bad) { 1 } else { 0 })
}
