"""What a player could notice in a diff (audit 172_ idea 3, 17 Nov 2026): a machine-made list for the verifier of a unit.

Why: lane apeta passed verification on 17 Nov with an unasked behaviour change (the rush's ahead-ETA counted only ships
within 600 m); the verifier noted it and did not fail it, because nothing put it in front of him. This reads the diff of the
non-test sources and lists, per file, what changes behaviour or text a player can meet:

  SETTING     a settings key added, removed or its row changed ({"key", Type, ...}); a default (`= <literal>;`) changed
  NUMBER      a numeric literal that differs between the removed and the added lines of a hunk (the 600 is one line)
  COMPARE     a new comparison against a numeric literal (`< 600.f`, `>= 2`)
  STRING      a string literal with words added or removed outside log calls (player-facing text)
  SYMBOL      a new hook or Freelancer.exe symbol (core\\flexe.h line, Detour / Install call)

Advisory: the list is noise-capped (40 lines in all, 6 per file; the rest is counted), the rule for the verdict is exact: the
verifier marks every line "asked in the brief" or "unasked", and an unasked one fails the unit (briefs\\verifier.md).

--since <commit> (audit 164_ bundle 13 idea 2, 17 Nov 2026): the notes a release owes. Every commit since <commit> (the last
release's, e.g. 2555f02c for 0.4.8) on its own, grouped by module, uncapped, each line with its commit; log text counts here
too (LOG: a log string added or removed - "shipped log text: name it in the next notes"). --out <file> writes it as
Markdown (docs\\RELEASE_<next>_owed.md); the driver turns it into CHANGELOG.md's section once. A floor, not the whole: a
changed condition without a literal is not listed.

Usage (OCR venv python, -I): tools\\test\\changes.py [<base> [<tip>]] [--repo <checkout>]     default: main..HEAD of the checkout
       tools\\test\\changes.py --since <commit> [<tip>] [--out <file>] [--repo <checkout>]
       tools\\test\\changes.py --selftest
"""
import os
import re
import subprocess
import sys

TOTAL_CAP = 40
FILE_CAP = 6
SRC_EXT = ('.cpp', '.h', '.hpp', '.inl', '.tsv', '.ini', '.json')
# not a player's: tests, docs, the tools, the review tool, generated tables the build makes
SKIP = re.compile(r'^(tests/|docs/|tools/|subtitles/review/|research/|runs/|\.|build)|\.md$|_test\.cpp$|/tests?/')
LOGCALL = re.compile(r'\b(LOG\w*|Log\w*|log::\w+|printf|fprintf|OutputDebugString\w*|assert|FLV_ASSERT|static_assert)\s*\(')
NUM = re.compile(r'(?<![\w.])-?(?:\d+\.\d*|\.\d+|\d+)(?:[eE][-+]?\d+)?[fFuUlL]*(?![\w.])')
STR = re.compile(r'L?"((?:[^"\\]|\\.)*)"')
SETTING_ROW = re.compile(r'^\s*\{\s*"([a-z0-9_]+)"\s*,\s*(Bool|Float|Int|Hex|String|Vec3)\b')
DEFAULT = re.compile(r'^\s*(?:static\s+|constexpr\s+|const\s+)*(?:bool|int|float|double|unsigned|uint\d+_t|DWORD)\s+(\w+)\s*=\s*(-?[\d.]+(?:[eE][-+]?\d+)?[fFuUlL]*|true|false)\s*;')   # (a literal only: a local's `= expr;` is no default)
COMPARE = re.compile(r'[<>]=?\s*-?\(?(?:\d+\.\d*|\.\d+|\d+)[fF]?\b|\b(?:\d+\.\d*|\d+)[fF]?\s*[<>]=?')
HOOK = re.compile(r'\b(hk::Detour|Detour\s*\(|hook::Install|InstallHook|MH_CreateHook|Patch\w*\s*\()')


def git(repo, *args):
    r = subprocess.run(['git', '-C', repo, *args], capture_output=True, text=True, encoding='utf-8', errors='replace')
    return r.stdout


def literals(line):
    """The numeric literals of a code line, strings and a trailing // comment left out."""
    code = STR.sub('""', line.split('//')[0])
    return [n.rstrip('fFuUlL').rstrip('.') or '0' for n in NUM.findall(code)]


def words_of(line):
    return [s for s in STR.findall(line) if len(re.findall(r'[A-Za-z]{3,}', s)) >= 1 and ' ' in s.strip()]


def classify(path, removed, added, logs=False):
    """-> [(category, text)] for one hunk's removed and added lines (logs: also LOG, the log calls' text)."""
    out = []
    if logs:
        lw_added = [w for l in added if LOGCALL.search(l) for w in words_of(l)]
        lw_removed = [w for l in removed if LOGCALL.search(l) for w in words_of(l)]
        out += [('LOG', f'+ "{w[:80]}"') for w in lw_added if w not in lw_removed]
        out += [('LOG', f'- "{w[:80]}"') for w in lw_removed if w not in lw_added]
    for l in added + removed:
        m = SETTING_ROW.match(l)
        if m:
            side = 'new' if l in added and l not in removed else 'removed' if l in removed and l not in added else 'row changed'
            out.append(('SETTING', f'{m.group(1)} ({side})'))
    for l in added:
        m = DEFAULT.match(l)
        if m:
            old = [DEFAULT.match(r) for r in removed]
            old = [o for o in old if o and o.group(1) == m.group(1)]
            if old and old[0].group(2).strip() != m.group(2).strip():
                out.append(('SETTING', f'default {m.group(1)}: {old[0].group(2).strip()} -> {m.group(2).strip()}'))
    # numeric literals that differ between the removed and the added lines (a hunk's pairs, in order)
    rl = sorted(n for l in removed if not LOGCALL.search(l) for n in literals(l))
    al = sorted(n for l in added if not LOGCALL.search(l) for n in literals(l))
    if removed and added and rl != al:
        gone = list(rl)
        new = []
        for n in al:
            if n in gone:
                gone.remove(n)
            else:
                new.append(n)
        if gone or new:
            out.append(('NUMBER', f"{', '.join(gone) or '-'} -> {', '.join(new) or '-'}  @ {added[0].strip()[:90]}"))
    def compares(l):
        return [re.sub(r'\s+', '', c).replace('(', '') for c in COMPARE.findall(STR.sub('""', l.split('//')[0]))]
    old_cmp = {c for r in removed if not LOGCALL.search(r) for c in compares(r)}
    for l in added:
        new = [c for c in compares(l) if c not in old_cmp]
        if new and not LOGCALL.search(l):
            out.append(('COMPARE', f"{' '.join(new)}  @ {l.strip()[:100]}"))
    ws_added = [w for l in added if not LOGCALL.search(l) for w in words_of(l)]
    ws_removed = [w for l in removed if not LOGCALL.search(l) for w in words_of(l)]
    for w in ws_added:
        if w not in ws_removed:
            out.append(('STRING', f'+ "{w[:80]}"'))
    for w in ws_removed:
        if w not in ws_added:
            out.append(('STRING', f'- "{w[:80]}"'))
    if path.replace('\\', '/').endswith('core/flexe.h'):
        for l in added:
            if l.strip() and not l.strip().startswith('//') and l not in removed:
                out.append(('SYMBOL', l.strip()[:110]))
    else:
        for l in added:
            if HOOK.search(l) and not l.strip().startswith('//') and l not in removed:
                out.append(('SYMBOL', l.strip()[:110]))
    seen, uniq = set(), []
    for c in out:
        if c not in seen:
            seen.add(c)
            uniq.append(c)
    return uniq


def parse_diff(text):
    """-> {path: [(removed lines, added lines)]} of a `git diff -U0` text, one entry per hunk."""
    files, path, rem, add = {}, None, [], []

    def flush():
        if path is not None and (rem or add):
            files.setdefault(path, []).append((list(rem), list(add)))
        rem.clear()
        add.clear()
    for line in text.splitlines():
        if line.startswith('diff --git '):
            flush()
            path = None
        elif line.startswith('+++ '):
            path = line[6:] if line.startswith('+++ b/') else None
        elif line.startswith('@@'):
            flush()
        elif path is not None and line.startswith('+') and not line.startswith('+++'):
            add.append(line[1:])
        elif path is not None and line.startswith('-') and not line.startswith('---'):
            rem.append(line[1:])
    flush()
    return files


def report(files):
    lines, counted = [], 0
    for path in sorted(files):
        if SKIP.search(path) or not path.lower().endswith(SRC_EXT):
            continue
        items = []
        for rem, add in files[path]:
            items += classify(path, rem, add)
        if not items:
            continue
        for cat, text in items[:FILE_CAP]:
            lines.append(f'  {path}: {cat} {text}')
        if len(items) > FILE_CAP:
            lines.append(f'  {path}: ... {len(items) - FILE_CAP} more')
    shown = lines[:TOTAL_CAP]
    counted = len(lines) - len(shown)
    return shown, counted


def module_of(path):
    """The module a source file ships in: modules/<name>/... -> name, core/... -> core, else its top folder."""
    p = path.replace('\\', '/').split('/')
    if p[0] == 'modules' and len(p) > 2:
        return p[1]
    return p[0] if len(p) > 1 else '(top)'


def owed(files, commit, subject, groups):
    """Adds one commit's player-noticeable lines to groups {module: [(commit, subject, [lines])]} (uncapped)."""
    per = {}
    for path in sorted(files):
        if SKIP.search(path) or not path.lower().endswith(SRC_EXT):
            continue
        for rem, add in files[path]:
            for cat, text in classify(path, rem, add, logs=True):
                line = f'{path}: {cat} {text}'
                if line not in per.setdefault(module_of(path), []):
                    per[module_of(path)].append(line)
    for mod, lines in per.items():
        groups.setdefault(mod, []).append((commit, subject, lines))


def since(repo, base, tip):
    """-> (Markdown text, number of commits): every non-merge commit base..tip, oldest first, grouped by module."""
    revs = [l for l in git(repo, 'rev-list', '--reverse', '--no-merges', f'{base}..{tip}').split() if l]
    groups = {}
    for c in revs:
        subject = git(repo, 'log', '-1', '--format=%s', c).strip()
        text = git(repo, 'diff', '-U0', '--no-color', '--no-ext-diff', f'{c}^', c)
        owed(parse_diff(text), c[:8], subject, groups)
    out = [f'# Notes owed since {base[:8]} ({len(revs)} commits to {tip[:8] if tip != "HEAD" else git(repo, "rev-parse", "--short=8", "HEAD").strip()})', '',
           'Made by `tools\\test\\changes.py --since` (a floor, not the whole: a changed condition without a literal is not listed;',
           'tests, docs and tools are skipped). Each line: what a player could notice, or log text a player sends in a bug',
           'report. The driver turns this into CHANGELOG.md\'s section once; a line that is not for players is dropped there.', '']
    if not groups:
        out.append('Nothing found in the non-test sources.')
    for mod in sorted(groups):
        out += [f'## {mod}', '']
        for commit, subject, lines in groups[mod]:
            out.append(f'- {commit} {subject}')
            out += [f'  - {l}' for l in lines]
        out.append('')
    return '\n'.join(out).rstrip() + '\n', len(revs)


def selftest():
    fails = 0

    def check(what, ok):
        nonlocal fails
        print(('  ok    ' if ok else '  FAIL  ') + what)
        fails += (not ok)
    diff = '\n'.join([
        'diff --git a/modules/autopilot/src/autopilot_dock.cpp b/modules/autopilot/src/autopilot_dock.cpp',
        '--- a/modules/autopilot/src/autopilot_dock.cpp', '+++ b/modules/autopilot/src/autopilot_dock.cpp', '@@ -120,1 +120,1 @@',
        '-        if (c.dist < 2000.f) ahead = std::min(ahead, now[c.id].eta);',
        '+        if (c.dist < 600.f) ahead = std::min(ahead, now[c.id].eta);',
        '@@ -300,0 +301,2 @@',
        '+    if (g.speed > 45.f) hold = true;', '+    Log("dock hold %d", 3);',
        'diff --git a/core/settings_x.h b/core/settings_x.h', '--- a/core/settings_x.h', '+++ b/core/settings_x.h', '@@ -1,1 +1,2 @@',
        '+    {"queue_wait", Bool, &g_set.queueWait, 0, 0, "wait"},',
        'diff --git a/modules/hud/src/hud_text.cpp b/modules/hud/src/hud_text.cpp', '--- a/modules/hud/src/hud_text.cpp',
        '+++ b/modules/hud/src/hud_text.cpp', '@@ -5,1 +5,1 @@',
        '-    Draw(L"Cruise charging");', '+    Draw(L"Cruise charge ready");',
        'diff --git a/tests/x_test.cpp b/tests/x_test.cpp', '--- a/tests/x_test.cpp', '+++ b/tests/x_test.cpp', '@@ -1,0 +1,1 @@', '+    if (a < 99.f) {}',
        'diff --git a/docs/A.md b/docs/A.md', '--- a/docs/A.md', '+++ b/docs/A.md', '@@ -1,1 +1,1 @@', '-x 5', '+x 6', ''])
    shown, more = report(parse_diff(diff))
    text = '\n'.join(shown)
    check('the 600 change is one NUMBER line naming 2000 -> 600', 'NUMBER 2000 -> 600' in text)
    check('the new cut is a COMPARE too', 'COMPARE <600.f' in text)
    check('a new comparison is listed', 'COMPARE >45.f' in text)
    check('a log line is not', 'dock hold' not in text)
    check('a new settings key is listed', 'SETTING queue_wait (new)' in text)
    check('a changed player string is listed both ways', '- "Cruise charging"' in text and '+ "Cruise charge ready"' in text)
    check('tests and docs are skipped', 'x_test' not in text and 'A.md' not in text)
    check('nothing counted beyond the cap', more == 0)
    # --since: grouped by module, log text counted, uncapped
    groups = {}
    owed(parse_diff(diff), 'abcdef12', 'a subject', groups)
    check('--since groups by module (autopilot, core, hud)', sorted(groups) == ['autopilot', 'core', 'hud'])
    check('--since lists log text as LOG', any('LOG + "dock hold %d"' in l for _, _, ls in groups['autopilot'] for l in ls))
    check('--since skips tests and docs', 'tests' not in groups and 'docs' not in groups)
    check('module_of: core and a module', module_of('core/host/crashlog.cpp') == 'core' and module_of('modules/movies/src/x.cpp') == 'movies')
    print('PASS' if not fails else f'FAIL: {fails}')
    return 1 if fails else 0


def main(argv):
    if '--selftest' in argv:
        return selftest()
    repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    if '--repo' in argv:
        i = argv.index('--repo')
        repo = argv[i + 1]
        del argv[i:i + 2]
    out_file = None
    if '--out' in argv:
        i = argv.index('--out')
        out_file = argv[i + 1]
        del argv[i:i + 2]
    if '--since' in argv:
        i = argv.index('--since')
        if i + 1 >= len(argv):
            print('--since <commit>: the last release\'s commit (docs\\RELEASE_<version>.md names it)')
            return 2
        base = argv[i + 1]
        del argv[i:i + 2]
        pos = [a for a in argv if not a.startswith('--')]
        text, n = since(repo, base, pos[0] if pos else 'HEAD')
        if out_file:
            with open(out_file, 'w', encoding='utf-8', newline='\n') as f:
                f.write(text)
            print(f'notes owed since {base[:8]}: {n} commits -> {out_file}')
        else:
            sys.stdout.write(text)
        return 0
    pos = [a for a in argv if not a.startswith('--')]
    tip = pos[1] if len(pos) > 1 else 'HEAD'
    base = pos[0] if pos else (git(repo, 'merge-base', 'main', tip).strip() or 'main')
    text = git(repo, 'diff', '-U0', '--no-color', '--no-ext-diff', base, tip)
    shown, more = report(parse_diff(text))
    print(f'changes a player could notice, {base[:8]}..{tip[:8]} (advisory; mark each "asked in the brief" or "unasked": an unasked one fails the unit):')
    if not shown:
        print('  none found in the non-test sources')
    for l in shown:
        print(l)
    if more:
        print(f'  ... {more} more line(s) not shown (cap {TOTAL_CAP}): read the diff of those files')
    return 0


if __name__ == '__main__':
    # commit subjects carry non-ASCII (an emoji in one); the console's code page (cp1252) cannot print them and -I
    # ignores PYTHONIOENCODING, so stdout is UTF-8 here, a character it still cannot write replaced
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    sys.exit(main(sys.argv[1:]))
