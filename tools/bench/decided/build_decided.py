# build_decided.py - the decisions table of the flight HUD: rows.txt -> decided.tsv (the bench reads decided.tsv).
#   research/tools/ocr/.venv/Scripts/python.exe -I tools/bench/decided/build_decided.py [--strict]
# rows.txt line: id|element|state|SRC:line|quote   (state: decided open gone reference coverage proposal).
# Every quote must be a verbatim substring of its cited line (OW = docs/OWNER_WORDS.md, the maintainer's words). Rerun
# whenever OWNER_WORDS.md grows or a row changes; exit 1 on any problem and then decided.tsv is NOT written. A source
# outside git (build/package/..., the lane scratch) is looked up in this tree, then in the main tree (the folder FLvibed
# beside a lane); not found: counted as unchecked, and --strict makes that a failure. Never edit decided.tsv by hand.
import io, os, sys
here = os.path.dirname(os.path.abspath(__file__))
repo = os.path.normpath(os.path.join(here, "..", "..", ".."))
parent = os.path.dirname(repo)
roots = [repo, os.path.join(parent, "FLvibed"), parent]   # parent: where the .flvibed folder lives (lane scratch rows)
HOLO = "build/package/centre_rnd/phase2/holo_rnd/"
LS = ".flvibed/lane_scratch/"
P = {
 "OW": "docs/OWNER_WORDS.md", "PRE": "docs/design/hud2_presets.md", "H2": "docs/design/hud2.md",
 "ST": "docs/STATE.md", "HF": "docs/design/hud2_flight.md", "HRT": "docs/design/hud2_reticle.md",
 "HS": "docs/design/hud2_skin.md",
 "COV": LS + "notes_coverage.md", "RC": LS + "reconcile_2026-12-04.md",
 "R10": HOLO + "r10/README_r10.md", "FAC": HOLO + "faction_rnd/README.md",
 "CARDS": HOLO + "personas_r4/CARDS.md", "D": "build/package/centre_rnd/phase2/DECISIONS_2026-11-28.md",
}
STATES = ("decided", "open", "gone", "reference", "coverage", "proposal")


def path_of(k):
    return HOLO + k[2:] if k.startswith("H/") else P[k]


def find(rel):
    for r in roots:
        f = os.path.join(r, rel)
        if os.path.isfile(f):
            return f
    return None


cache = {}


def lines(k):
    if k not in cache:
        f = find(path_of(k))
        cache[k] = None if f is None else io.open(f, encoding="utf-8").read().split("\n")
    return cache[k]


strict = "--strict" in sys.argv
rows_path, out_path = os.path.join(here, "rows.txt"), os.path.join(here, "decided.tsv")
out, bad, ids, unchecked = [], [], set(), 0
for n, raw in enumerate(io.open(rows_path, encoding="utf-8").read().split("\n"), 1):
    if not raw.strip():
        continue
    f = raw.split("|")
    if len(f) != 5:
        bad.append((n, "fields=%d" % len(f), raw[:80]))
        continue
    i, el, st, src, q = f
    if i in ids:
        bad.append((n, "dup id", i))
    ids.add(i)
    if st not in STATES:
        bad.append((n, "state", i))
    k, ln = src.split(":")
    L = lines(k)
    ln = int(ln)
    if L is None:
        unchecked += 1
    elif ln > len(L) or q not in L[ln - 1]:
        bad.append((n, "quote not on line", i + " " + src + " " + q))
    out.append("\t".join([i, el, st, path_of(k).replace("/", "\\") + ":" + str(ln), q]))
if strict and unchecked:
    bad.append((0, "unchecked", "%d rows cite a source not found" % unchecked))
if not bad:
    with io.open(out_path, "w", encoding="utf-8", newline="\n") as g:
        g.write("id\telement\tstate\tsource\tquote\n" + "\n".join(out) + "\n")
print(len(out), "rows;", len(bad), "problems;", unchecked, "unchecked (source not found)")
for b in bad:
    print(b)
sys.exit(1 if bad else 0)
