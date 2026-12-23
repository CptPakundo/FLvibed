"""The public front page check: README.md must read as finished text.

Born of commit a0243a87 (15 Nov 2026): 32 bullet headlines ending in a colon with no text, one with a doubled phrase,
and no heading above them, replaced the finished "New in 0.4.7" block. The export carried them to GitHub's front page
with 0.4.7 and 0.4.8, right under the first picture. Nothing checked the page's prose.

Rules (one line per refusal: file:line rule text):
  empty-bullet   a list item that is only a bold headline ("- **Words:**", "- **Words**") with no text after it
  doubled        a phrase of 2 to 6 words written twice in a row ("only real rows only real rows")
  empty-section  a heading followed by another heading of the same or a higher level, with nothing between
  new-in         the first "New in <version>" heading names core\\version.h's FLV_VERSION, and one exists
  release-link   every releases/download/v<x> and releases/tag/v<x> link names that version too
Code blocks (```) are skipped. Exit 1 on any refusal. --selftest plants each kind and proves the rule fires, and that
the clean text passes. Run: research\\tools\\ocr\\.venv\\Scripts\\python.exe -I tools\\build\\readme_check.py [--file F]
tools\\build\\package.ps1 stops on it; tools\\test\\drift_check.ps1 runs it as "readme".
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

BULLET_ONLY_BOLD = re.compile(r'^\s*[-*+]\s+(?:\S+\s+)?\*\*[^*]+\*\*\s*$')
DOUBLED = re.compile(r'\b((?:[A-Za-z\']+\s+){1,5}[A-Za-z\']+)\s+\1\b', re.IGNORECASE)
HEADING = re.compile(r'^(#{1,6})\s+(.*\S)\s*$')
NEW_IN = re.compile(r'New in (\d+\.\d+\.\d+)')
RELEASE_LINK = re.compile(r'releases/(?:download|tag)/v(\d+\.\d+\.\d+)')


def read_version(root):
    text = (root / 'core' / 'version.h').read_text(encoding='utf-8', errors='replace')
    m = re.search(r'#define FLV_VERSION "([^"]+)"', text)
    return m.group(1) if m else None


def check_text(text, version, name='README.md'):
    out = []
    lines = text.splitlines()
    in_code = False
    last_heading = None  # (level, line number) of a heading with nothing after it yet
    new_in_seen = None
    for i, raw in enumerate(lines, 1):
        line = raw.rstrip()
        if line.lstrip().startswith('```'):
            in_code = not in_code
            last_heading = None
            continue
        if in_code:
            continue
        h = HEADING.match(line)
        if h:
            level = len(h.group(1))
            if last_heading and level <= last_heading[0]:
                out.append(f'{name}:{last_heading[1]} empty-section the heading has no text before the next one')
            last_heading = (level, i)
            m = NEW_IN.search(h.group(2))
            if m and new_in_seen is None:
                new_in_seen = (m.group(1), i)
            continue
        if line.strip():
            last_heading = None
        if BULLET_ONLY_BOLD.match(line):
            out.append(f'{name}:{i} empty-bullet {line.strip()[:80]}')
        # prose only: link targets and tags hold repeats that are not words
        prose = re.sub(r'\([^)]*\)|<[^>]*>|`[^`]*`', ' ', line)
        d = DOUBLED.search(prose)
        if d:
            out.append(f'{name}:{i} doubled "{d.group(0)[:60]}"')
        if version:
            for m in RELEASE_LINK.finditer(line):
                if m.group(1) != version:
                    out.append(f'{name}:{i} release-link v{m.group(1)}, core\\version.h says {version}')
    if version:
        if new_in_seen is None:
            out.append(f'{name}:0 new-in no "New in {version}" heading')
        elif new_in_seen[0] != version:
            out.append(f'{name}:{new_in_seen[1]} new-in "New in {new_in_seen[0]}", core\\version.h says {version}')
    return out


def selftest():
    good = ('# T\n\nIntro.\n\n## New in 1.2.3\n\n- **A fix:** it works now.\n- 🚀 **Icons,** on the panel.\n\n'
            '[dl](../../releases/download/v1.2.3/x.exe)\n\n```\n- **code**\n## a\n## b\n```\n')
    cases = {
        'empty-bullet': good + '- **A crash leaves a note:**\n',
        'doubled': good + 'The page shows only real rows only real rows.\n',
        'empty-section': good + '## One\n## Two\n\ntext\n',
        'new-in': good.replace('New in 1.2.3', 'New in 1.2.2'),
        'release-link': good + '[tag](../../releases/tag/v1.2.2)\n',
    }
    fails = 0
    got = check_text(good, '1.2.3')
    if got:
        print('selftest FAIL clean text refused:', got)
        fails += 1
    for rule, text in cases.items():
        got = check_text(text, '1.2.3')
        if not any(f' {rule} ' in g + ' ' for g in got):
            print(f'selftest FAIL {rule} did not fire: {got}')
            fails += 1
    if not any(' new-in ' in g + ' ' for g in check_text(good.replace('New in', 'Newer than'), '1.2.3')):
        print('selftest FAIL a missing New in heading passed')
        fails += 1
    # the broken page of a0243a87 itself, in short
    broken = good + '- **A crash leaves a note:**\n- **The options page shows only real rows only real rows:**\n'
    if len(check_text(broken, '1.2.3')) < 3:
        print('selftest FAIL the a0243a87 shape passed')
        fails += 1
    print('readme_check selftest: ' + ('PASS' if not fails else f'FAIL ({fails})'))
    return 1 if fails else 0


def main(argv):
    if '--selftest' in argv:
        return selftest()
    path = ROOT / 'README.md'
    if '--file' in argv:
        path = Path(argv[argv.index('--file') + 1])
    version = read_version(ROOT)
    if not version:
        print('readme_check: FAIL FLV_VERSION not found in core\\version.h')
        return 1
    out = check_text(path.read_text(encoding='utf-8'), version, path.name)
    for line in out:
        print(line)
    print(f'readme_check: {"OK" if not out else "FAIL"} {path.name} ({len(out)} refusal(s), version {version})')
    return 1 if out else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
