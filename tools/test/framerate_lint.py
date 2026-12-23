r"""Frame-rate lint (audit 164 bundle 9 idea 1a): code whose result depends on how many frames run in a second.

Players run at 30-60 fps (vsync, a Steam Deck, an old PC); the test games run uncapped (150-190 fps). A share applied once
a frame (`x += (want - x) * 0.2f`), a decay once a frame (`x *= 0.9f`) or a count of frames used as a time
(`frames > 30`) gives a different result in seconds at each rate. This lists every such site in core\ and modules\ and
needs each to be marked once in framerate_marks.tsv:

  time       frame-rate dependent: a debt (fixing it changes behaviour at some rate: its own decision, class B)
  handshake  counts frames on purpose (a frame-to-frame protocol, "the next frame", a settle of N frames)
  event      runs once per event, not per frame (a hit, a click, a load): no rate in it
  other      not a per-frame share or count (a score, a constant table); the note says what

A ratchet: an unmarked site fails (exit 1), so no new one comes in unseen; a mark that matches nothing is stale and fails
too (the file stays true). Marks match by file and the line's trimmed text, so moving a line keeps its mark.

  research\\tools\\ocr\\.venv\\Scripts\\python.exe -I tools\\test\\framerate_lint.py [--list] [--selftest]
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MARKS = os.path.join(ROOT, "tools", "test", "framerate_marks.tsv")
KINDS = ("time", "handshake", "event", "other")

# a share of the way to a target: x += (want - x) * k (k a literal under 1)
SHARE = re.compile(r"([A-Za-z_][\w.\[\]>-]*)\s*\+=\s*\(([^;]*?)-\s*\1\s*\)\s*\*\s*(0?\.\d+)f?\b")
# a decay once a frame: x *= 0.9f
DECAY = re.compile(r"[A-Za-z_][\w.\[\]>-]*\s*\*=\s*0?\.\d+f?\s*;")
# a frame count against a number: frames >= 30, g_frameSerial - start > 2, 30 < frames
# (a number from 1 up: a compare with 0 is "any frame yet", no rate; frameW / frameH / framed are sizes, not counts)
COUNT = re.compile(r"\b(?!frame[WH]\b|framed\b)\w*[fF]rames?\w*\b(\s*[-+]\s*[\w.\[\]>-]+)?\s*(>=|<=|==|!=|>|<)\s*[1-9]\d*(?![.\w])"
                   r"|\b[1-9]\d*\s*(>=|<=|>|<)\s*\w*[fF]rames?\w*\b|\+\s*[1-9]\d*\s*(<|<=)\s*\w*[fF]rame\w*\b")


def scan_text(text):
    """(kind, trimmed line) per hit in one file's text."""
    hits = []
    for line in text.splitlines():
        code = line.split("//", 1)[0]
        if not code.strip():
            continue
        if SHARE.search(code):
            hits.append(("share", line.strip()))
        elif DECAY.search(code):
            hits.append(("decay", line.strip()))
        elif COUNT.search(code) and "kFrames" not in code:
            hits.append(("count", line.strip()))
    return hits


def scan():
    out = []
    for top in ("core", "modules"):
        for d, _, files in os.walk(os.path.join(ROOT, top)):
            for f in sorted(files):
                if not f.endswith((".cpp", ".h")):
                    continue
                p = os.path.join(d, f)
                rel = os.path.relpath(p, ROOT)
                with open(p, encoding="utf-8", errors="replace") as fh:
                    for kind, text in scan_text(fh.read()):
                        out.append((rel, kind, text))
    return out


def read_marks():
    marks = {}
    if not os.path.exists(MARKS):
        return marks
    with open(MARKS, encoding="utf-8") as fh:
        for n, line in enumerate(fh, 1):
            line = line.rstrip("\n")
            if not line or line.startswith("#") or line.startswith("file\t"):
                continue
            parts = line.split("\t")
            if len(parts) < 4 or parts[2] not in KINDS:
                raise SystemExit(f"framerate_marks.tsv:{n}: needs file, text, a kind of {KINDS}, a note")
            marks[(parts[0], parts[1])] = (parts[2], parts[3])
    return marks


def selftest():
    hits = scan_text(
        "p.centre[i] += (want[i] - p.centre[i]) * 0.2f; // x\n"
        "g.fade *= 0.9f;\n"
        "if (g_frames - g_start > 2) {}\n"
        "if (30 < frameCount) {}\n"
        "x += (a - b) * 0.2f;\n"           # not self-relative: no hit
        "x += (want - x) * dt * 4.0f;\n"   # time-based: no hit (dt, and the factor over 1)
        "// a += (b - a) * 0.5f;\n"        # comment: no hit
        "if (frames >= kFrames) {}\n"      # a named constant: no hit
    )
    kinds = [k for k, _ in hits]
    assert kinds == ["share", "decay", "count", "count"], hits
    print("framerate_lint selftest: PASS")
    return 0


def main(argv):
    if "--selftest" in argv:
        return selftest()
    hits = scan()
    marks = read_marks()
    seen = set()
    unmarked = []
    for rel, kind, text in hits:
        key = (rel, text)
        seen.add(key)
        if key not in marks:
            unmarked.append((rel, kind, text))
        elif "--list" in argv:
            print(f"{marks[key][0]:9} {rel}: {text}  -- {marks[key][1]}")
    stale = [k for k in marks if k not in seen]
    counts = {}
    for k, (kind, _) in marks.items():
        if k in seen:
            counts[kind] = counts.get(kind, 0) + 1
    for rel, kind, text in unmarked:
        print(f"UNMARKED {kind}: {rel}: {text}")
    for rel, text in stale:
        print(f"STALE mark (matches nothing): {rel}: {text}")
    print("framerate_lint: %d sites; marked %s; %d unmarked, %d stale" % (
        len(hits), ", ".join(f"{k} {counts.get(k, 0)}" for k in KINDS), len(unmarked), len(stale)))
    return 1 if unmarked or stale else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
