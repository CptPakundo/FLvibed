"""Two runs of tools/bench/engine/e3_flight.ps1 compared, scene by scene: does the engine step the same flight twice?

  e3_agree.py <run A> <run B> [--scenes target_cruise,drainhit,noshield]

Per scene, with no judging again:
  - the reticle's facts (reticle.tsv): every column of every frame; the stamp `t` as time since the trace's first frame
    (each run's virtual clock starts at that run's real clock: the origin differs, the steps do not);
  - HUD 2's recorded frames (clip/): each frame's display list (the drawn passes: layers, vertices, textures, marks,
    hotspots) as JSON with its record's name, build and hashes left out; a list that differs names its first differing key;
  - the engine's report (engine.txt): per frame the draw calls' kinds, primitives and counts (textures are addresses, an
    allocation's place, so not compared), and the frames' count;
  - the watcher's findings (findings.tsv): the keys (flbench watch --agree does the same with its intermittent rule);
  - the world (world.txt, the fight scenes: the player's ship and every contact as the game holds them): the first frame that
    differs.
Exit 0 every compared part agrees, 5 a part differs, 6 a part is missing in a run.
"""
import argparse
import hashlib
import json
import os
import re
import sys


def rows(path):
    with open(path, encoding="latin-1") as f:
        head = f.readline().rstrip("\n").split("\t")
        return head, [l.rstrip("\n").split("\t") for l in f]


def reticle(a, b):
    ha, ra = rows(a)
    hb, rb = rows(b)
    if ha != hb:
        return "the columns differ"
    if len(ra) != len(rb):
        return "%d frames against %d" % (len(ra), len(rb))
    ti = ha.index("t")
    t0a, t0b = float(ra[0][ti]), float(rb[0][ti])
    for i, (x, y) in enumerate(zip(ra, rb)):
        if abs((float(x[ti]) - t0a) - (float(y[ti]) - t0b)) > 1e-3:
            return "frame %d: t since the first frame %.4f against %.4f" % (i + 1, float(x[ti]) - t0a, float(y[ti]) - t0b)
        for c, (u, v) in enumerate(zip(x, y)):
            if c != ti and u != v:
                return "frame %d column %s: %s against %s" % (i + 1, ha[c], u[:60], v[:60])
    return None


SKIP = {"build", "record", "file", "hash", "inputs", "state", "variant"}


def strip(o):
    if isinstance(o, dict):
        return {k: strip(v) for k, v in o.items() if k not in SKIP}
    if isinstance(o, list):
        return [strip(v) for v in o]
    return o


def first_diff(x, y, path=""):
    if type(x) != type(y):
        return path or "/"
    if isinstance(x, dict):
        for k in sorted(set(x) | set(y)):
            if k not in x or k not in y:
                return path + "." + k
            d = first_diff(x[k], y[k], path + "." + k)
            if d:
                return d
        return None
    if isinstance(x, list):
        if len(x) != len(y):
            return path + " (length %d / %d)" % (len(x), len(y))
        for i, (u, v) in enumerate(zip(x, y)):
            d = first_diff(u, v, "%s[%d]" % (path, i))
            if d:
                return d
        return None
    return None if x == y else path


def lists(dirA, dirB):
    def index(d):
        out = {}
        for n in os.listdir(d):
            if n.endswith(".fldl.json"):
                k = int(n.rsplit("_f", 1)[1].split(".")[0])
                out[k] = os.path.join(d, n)
        return out
    ia, ib = index(dirA), index(dirB)
    if len(ia) != len(ib):
        return 0, len(ia), "%d lists against %d" % (len(ia), len(ib))
    same, first = 0, None
    for k in sorted(ia):
        if k not in ib:
            return same, len(ia), "frame %d only in A" % k
        with open(ia[k], encoding="utf-8") as f:
            x = strip(json.load(f))
        with open(ib[k], encoding="utf-8") as f:
            y = strip(json.load(f))
        d = first_diff(x, y)
        if d is None:
            same += 1
        elif first is None:
            first = "frame %d: %s" % (k, d)
    return same, len(ia), first


def calls(path):
    """Each frame's whole call list (the report's deltas applied), each call (kind, phase, primitive, count, fvf, proj22, caller):
    the texture is an address, and so are the deltas (a call is listed when its texture's address changed), so neither compares."""
    frames, last = [], []
    with open(path, encoding="latin-1") as f:
        for l in f:
            p = l.split()
            if not p:
                continue
            if p[0] == "D":
                if p[1] != "=":
                    n = int(p[1])
                    last = (last + [None] * n)[:n]  # (a new list: the frames before keep theirs)
                frames.append(last)
            elif p[0] == "d" and frames:
                last[int(p[1])] = (p[2], p[3], p[4], p[5], p[7], p[8], p[9])
    return frames


def report(a, b):
    fa, fb = calls(a), calls(b)
    if len(fa) != len(fb):
        return "%d frames against %d" % (len(fa), len(fb))
    for i, (x, y) in enumerate(zip(fa, fb)):
        if x != y:
            j = next((k for k in range(min(len(x), len(y))) if x[k] != y[k]), min(len(x), len(y)))
            return "frame %d: %d calls against %d, first differing call %d" % (i + 1, len(x), len(y), j)
    return None


def world(a, b):
    """The world as the game held it (world.txt: the player's ship and every contact at the walk's frames): the first frame
    whose lines differ, and the first differing line."""
    def lines(p):  # (the random state's address is a heap block's: not compared)
        with open(p, encoding="latin-1") as f:
            return [re.sub(r" at=0x[0-9A-F]+", "", l) for l in f.read().splitlines()]
    la, lb = lines(a), lines(b)
    at = "?"
    for x, y in zip(la, lb):
        if x.startswith("== "):
            at = x[3:]
        if x != y:
            return "%s: %s against %s" % (at, x[:90], y[:90])
    return None if len(la) == len(lb) else "%d lines against %d" % (len(la), len(lb))


def phases(a, b):
    """The engine report's calls split by the frame's phase: in how many frames each phase differs (0 the world before the
    UI pass, 1 the UI pass, 2 after it)."""
    fa, fb = calls(a), calls(b)
    n = [0, 0, 0]
    for x, y in zip(fa, fb):
        for ph in range(3):
            if [c for c in x if c and c[1] == str(ph)] != [c for c in y if c and c[1] == str(ph)]:
                n[ph] += 1
    return "frames differing by phase: world %d, UI pass %d, after %d (of %d)" % (n[0], n[1], n[2], min(len(fa), len(fb)))


def findings(a, b):
    def keys(p):
        with open(p, encoding="utf-8") as f:
            return sorted("\t".join(l.rstrip("\n").split("\t")[:3]) for l in list(f)[1:] if l.strip())
    ka, kb = keys(a), keys(b)
    return None if ka == kb else "%s against %s" % (ka, kb)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("a")
    ap.add_argument("b")
    ap.add_argument("--scenes", default="target_cruise,drainhit,noshield")
    o = ap.parse_args()
    code = 0
    for sc in o.scenes.split(","):
        da, db = os.path.join(o.a, sc), os.path.join(o.b, sc)
        if not os.path.isdir(da) or not os.path.isdir(db):
            print("%s: MISSING in a run" % sc)
            code = max(code, 6)
            continue
        parts = []
        for name, fn in (("world.txt", world), ("reticle.tsv", reticle), ("engine.txt", report), ("findings.tsv", findings)):
            pa, pb = os.path.join(da, name), os.path.join(db, name)
            if os.path.exists(pa) and os.path.exists(pb):
                r = fn(pa, pb)
                parts.append((name, r))
                if name == "engine.txt" and r is not None:
                    print("%s engine.txt: %s" % (sc, phases(pa, pb)))
            elif os.path.exists(pa) or os.path.exists(pb):
                parts.append((name, "only in one run"))
        ca, cb = os.path.join(da, "clip"), os.path.join(db, "clip")
        if os.path.isdir(ca) and os.path.isdir(cb):
            same, n, first = lists(ca, cb)
            parts.append(("clip", None if same == n and not first else "%d of %d lists equal; first: %s" % (same, n, first)))
        for name, r in parts:
            print("%s %s: %s" % (sc, name, "AGREE" if r is None else "DIFFER: " + r))
            if r is not None:
                code = max(code, 5)
    print("e3 agree: %s" % ("the runs agree" if code == 0 else "DIFFER" if code == 5 else "MISSING"))
    return code


if __name__ == "__main__":
    sys.exit(main())
