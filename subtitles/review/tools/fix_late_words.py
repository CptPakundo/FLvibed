"""Pulls every word that starts after its voice clip ends back inside the clip (data/word_times.tsv).

Rule (maintainer, 18 Nov 2026, "fix automatically"): a word is late when its start is more than 50 ms past the clip's length
(subtitles.tsv `sec`, the same rule as tests/unit/subtitle_sweep_test.cpp). A late word moves to MIN_WORD (80 ms, the
aligner's step) before the next word's start, or before the clip's end if it is the last placed word; a word before it
that would then overlap moves too, so the order and the 80 ms minimum between starts hold. Ends follow: a word ends no
later than the next placed word's start. Nothing else changes (unplaced -1 words, other lines, other columns).
Rerunnable: a second run finds nothing late and writes nothing.

Run:  research\\tools\\ocr\\.venv\\Scripts\\python.exe -I subtitles\\review\\tools\\fix_late_words.py [--check]
--check only reports (exit 1 if any late word is left).
"""
import sys
from pathlib import Path

DATA = Path(__file__).resolve().parent.parent / "FLSubtitles" / "data"
MIN_WORD = 80  # ms
TOL = 50  # ms, the sweep test's rounding allowance


def clips():
    out = {}
    for ln in (DATA / "subtitles.tsv").read_text(encoding="utf-8").splitlines():
        if ln.startswith("#") or not ln:
            continue
        c = ln.split("\t")
        if len(c) >= 7 and c[0] != "id":
            try:
                out[(c[0], c[1])] = round(float(c[4]) * 1000)
            except ValueError:
                pass
    return out


def fix_row(starts, ends, clip):
    """Returns (starts, ends, changed). starts/ends: ints in ms, -1 = unplaced."""
    placed = [i for i, s in enumerate(starts) if s >= 0]
    if not placed or max(starts) <= clip + TOL:
        return starts, ends, False
    s, e = list(starts), list(ends)
    nxt = None  # new start of the next placed word, when it moved
    for i in reversed(placed):
        late = s[i] > clip + TOL
        bound = None
        if nxt is not None:
            bound = nxt - MIN_WORD
        elif late:
            bound = clip - MIN_WORD
        if bound is not None and s[i] > bound:
            s[i] = max(0, bound)
            nxt = s[i]
        else:
            nxt = None
    # ends: never past the next placed word's start (the last: the clip), never before the word's own start
    for k, i in enumerate(placed):
        if i >= len(e) or e[i] < 0:
            continue
        j = placed[k + 1] if k + 1 < len(placed) else None
        if s[i] == starts[i] and (j is None or s[j] == starts[j]):
            continue  # neither this word nor the next moved
        limit = clip if j is None else s[j]
        e[i] = max(s[i], min(e[i], limit))
    return s, e, s != starts


def main():
    check = "--check" in sys.argv
    clip_of = clips()
    path = DATA / "word_times.tsv"
    raw = path.read_text(encoding="utf-8")
    lines = raw.split("\n")
    head = None
    changed, left, biggest = [], 0, (0, "")
    for n, ln in enumerate(lines):
        if not ln or ln.startswith("#"):
            continue
        c = ln.split("\t")
        if head is None:
            head = c
            continue
        clip = clip_of.get((c[0], c[1]))
        if clip is None or len(c) < 6 or not c[5]:
            continue
        starts = [int(x) for x in c[5].split(",")]
        ends = [int(x) for x in c[7].split(",")] if len(c) > 7 and c[7] else []
        if max(starts) <= clip + TOL:
            continue
        left += 1
        if check:
            continue
        s, e, ch = fix_row(starts, ends, clip)
        if not ch:
            continue
        pull = max(a - b for a, b in zip(starts, s))
        if pull > biggest[0]:
            biggest = (pull, f"{c[0]} {c[1]}")
        c[5] = ",".join(map(str, s))
        if len(c) > 7 and ends:
            c[7] = ",".join(map(str, e))
        lines[n] = "\t".join(c)
        changed.append(f"{c[0]}\t{c[1]}\t{clip}\t{pull}")
    if check:
        print(f"{left} lines with a word past the clip")
        return 1 if left else 0
    if changed:
        path.write_text("\n".join(lines), encoding="utf-8", newline="")
    print(f"{len(changed)} lines changed; largest pull {biggest[0]} ms ({biggest[1]})")
    for r in changed:
        print("  " + r)
    return 0


if __name__ == "__main__":
    sys.exit(main())
