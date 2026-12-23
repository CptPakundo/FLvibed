r"""classic_compare.py - the pixel check of the native bench's classic-HUD drawer (audit 326_ section 4 level 3; 328_).

For one reference frame (tools\\bench\\classic\\classic_ref.ps1: the game's interface over a flat backdrop, read back before
ReShade) and the bench's picture of the same frame (flbench classic draw / replay), per ELEMENT (a control's art: the capture's
draws `flbench classic draw` matched it to, <bench>.elements.txt):
  region   the pixels the element's own triangles cover (the capture's vertices through its own transforms)
  masked   the pixels any OTHER draw of the capture covers, grown by 2 px (text, icons, other panels): not this element's, named
  edge     region pixels within 1 px of the region's border or of a border between two of its draws: the anti-aliased edges,
           their own exception class (326_ 4: "edge pixels are their own exception class, named")
  spread   (--spread) pixels where the same calls drawn again on the same device path differ by more than 2 among
           themselves, and (--alone) pixels no other draw touches whose value still changes when the other draws are left
           out: the card's own spread (audit 328_ C1b), counted, not judged; wider than 1 % of the element and the element is
           not proven
Pass (326_ 4, the fuzzy rule web reftests use): no channel off by more than 2 in the interior, and at most 0.05 % of the
element's compared pixels above 2 counting the edges; every exceeding pixel is listed by class. A failing element is
"not proven", never rounded up.
Writes <out>\<tag>_<element>.png (reference | bench | difference x8, the masked pixels dimmed blue) and prints one line per
element; exit 0 every element passes, 4 one fails, 1 an error.

  python -I classic_compare.py --ref <frame_n.bmp> --bench <bench.bmp> --draws <frame_n.draws.txt> --elements <bench.elements.txt>
                               --out <folder> [--tag <name>] [--full]
--full: also the whole frame (a replay of every draw: the drawer and wrapper table alone), no mask.
--others <bmp> [--backdrop FF00FF]: the mask from the other draws replayed alone (exact coverage, alpha-tested pixels left
out) instead of their triangles.
--nomask: nothing masked: the bench picture is the whole frame with only the element's draws made natively and every other
draw the capture's own call replayed (a composite: flbench classic text), so the pixels under and around the element are
the same calls in both (text sits on panels: a mask of the other draws would hide all of it; audit 334_).
--own <bmp>: the element's draws replayed alone over the backdrop (flbench classic replay --only <mine> --clear FF00FF): the
pass rule is judged on the pixels the element itself writes (alpha-tested texels left out); the region's other pixels show
the art under it and are reported as their own class ("under"), not judged.
"""
import argparse
import os
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw


def parse_draws(path):
    out = []
    for line in open(path, encoding="latin-1"):
        if not line.startswith("draw "):
            continue
        t = line.split()
        d = {"n": int(t[1]), "kind": t[2]}
        for tok in t[3:]:
            if "=" in tok:
                k, v = tok.split("=", 1)
                d[k] = v
        out.append(d)
    return out


def mat(s):
    return np.array([float(x) for x in s.split(",")], dtype=np.float64).reshape(4, 4)


def tris(d, W, H):
    """the draw's triangles (or line segments) in screen pixels"""
    if "verts" not in d or d["verts"] in ("", "nolock"):
        return [], []
    fvf = int(d["fvf"], 16)
    raw = [bytes.fromhex(h) for h in d["verts"].split(",")]
    if fvf & 0xE == 4:  # pretransformed
        pts = np.array([struct.unpack("<2f", r[:8]) for r in raw])
    else:
        v = np.array([list(struct.unpack("<3f", r[:12])) + [1.0] for r in raw])
        P = v @ mat(d["world"]) @ mat(d["view"]) @ mat(d["proj"])
        vp = [float(x) for x in d["vp"].split(",")]
        x = (P[:, 0] / P[:, 3] + 1) / 2 * vp[2] + vp[0]
        y = (1 - P[:, 1] / P[:, 3]) / 2 * vp[3] + vp[1]
        pts = np.stack([x, y], 1)
    prim = int(d["prim"])
    a = int(d.get("a", 0))
    if "idx" in d and d["idx"] not in ("", "nolock"):
        idx = [int(i) - (a if d["kind"] == "DIP" else 0) for i in d["idx"].split(",")]
    else:
        idx = list(range(len(pts)))
    T, L = [], []
    if prim == 4:
        T = [idx[i:i + 3] for i in range(0, len(idx) - 2, 3)]
    elif prim == 5:
        T = [idx[i:i + 3] for i in range(len(idx) - 2)]
    elif prim == 6:
        T = [[idx[0], idx[i], idx[i + 1]] for i in range(1, len(idx) - 1)]
    elif prim == 2:
        L = [idx[i:i + 2] for i in range(0, len(idx) - 1, 2)]
    elif prim == 3:
        L = [idx[i:i + 2] for i in range(len(idx) - 1)]
    ok = lambda k: all(0 <= j < len(pts) for j in k)
    return [[tuple(pts[j]) for j in t] for t in T if ok(t)], [[tuple(pts[j]) for j in s] for s in L if ok(s)]


def cover(draws, W, H):
    im = Image.new("L", (W, H), 0)
    dr = ImageDraw.Draw(im)
    for d in draws:
        T, L = tris(d, W, H)
        for t in T:
            dr.polygon([(x - 0.5, y - 0.5) for x, y in t], fill=255)
        for s in L:
            dr.line([(x - 0.5, y - 0.5) for x, y in s], fill=255, width=1)
    return np.array(im) > 0


def grow(m, r):
    out = m.copy()
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            out |= np.roll(np.roll(m, dy, 0), dx, 1)
    return out


def shrink(m, r):
    return ~grow(~m, r)


def frame_path(path):
    """The frame a name stands for: the file, else its .png / .bmp twin (the bench writes PNG; older runs and the game's
    capture wrote BMP: framestore.cpp)."""
    if not os.path.exists(path):
        stem, ext = os.path.splitext(path)
        twin = stem + {".bmp": ".png", ".png": ".bmp"}.get(ext.lower(), ext)
        if os.path.exists(twin):
            return twin
    return path


def rgb(path):
    return np.array(Image.open(frame_path(path)).convert("RGB"), dtype=np.int16)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--ref", required=True)
    ap.add_argument("--bench", required=True)
    ap.add_argument("--draws", required=True)
    ap.add_argument("--elements")
    ap.add_argument("--out", required=True)
    ap.add_argument("--tag", default="")
    ap.add_argument("--full", action="store_true")
    ap.add_argument("--others", help="the capture's other draws replayed alone (the mask)")
    ap.add_argument("--nomask", action="store_true", help="a composite: no pixel masked")
    ap.add_argument("--own", help="the element's draws replayed alone (its own pixels)")
    ap.add_argument("--backdrop", default="FF00FF", help="the --others picture's backdrop, RRGGBB")
    ap.add_argument("--spread", default="", help="the same calls drawn again, comma list: the pixels where these pictures differ "
                    "by more than 2 among themselves are the card's run-to-run spread, a named class (audit 328_ C1b)")
    ap.add_argument("--alone", default="", help="the elements' own game draws replayed alone (no other draw): inside an element, "
                    "a pixel no other draw touches (the mask) that still differs from the first --spread picture by more than 2 "
                    "depends on the draws before it, not on its own: the card's spread too (328_ C1b)")
    ap.add_argument("--write-cmp", default="", help="write the pixels judged (every element's, white on black) to this PNG: the "
                    "region a second judge (resolve_states.py --mask) holds to the same pixels (audit 326_ \"PROOFS 4\")")
    a = ap.parse_args()
    ref, bench = rgb(a.ref), rgb(a.bench)
    if ref.shape != bench.shape:
        print(f"ERROR sizes differ: {ref.shape} / {bench.shape}")
        return 1
    H, W = ref.shape[:2]
    draws = parse_draws(a.draws)
    os.makedirs(a.out, exist_ok=True)
    diff = np.abs(ref - bench).max(2)
    # the card's spread: one picture of the repeated draws against each other one (the same calls on the same device path
    # do not give the same pixels every run on edges under multisampling and transparency supersampling: 328_ C1b)
    spread = np.zeros((H, W), bool)
    reps = [rgb(p) for p in a.spread.split(",") if p]
    for r in reps[1:]:
        spread |= np.abs(reps[0] - r).max(2) > 2
    history = np.zeros((H, W), bool)
    if a.alone and reps:
        history = np.abs(reps[0] - rgb(a.alone)).max(2) > 2
    fails = 0
    if a.full:
        n = W * H
        over = int((diff > 2).sum())
        over_s = int(((diff > 2) & ~spread).sum())
        print(f"FULL {a.tag}: {n} px, max {int(diff.max())}, over 2: {over} ({100.0 * over / n:.4f} %), "
              f"{over_s} outside the card's spread ({int(spread.sum())} px over 2 between {len(reps)} repeated draws), mean {diff.mean():.4f}")
    elements = []
    if a.elements:
        for line in open(a.elements):
            # `element <control> draws <i>..`: a control's name may hold spaces (the Options screen's "big box")
            head, sep, tail = line.rstrip("\n").partition(" draws")
            if sep and head.startswith("element "):
                elements.append((head[len("element "):].replace(" ", "_"), [int(x) for x in tail.split()]))
    judged = np.zeros((H, W), bool)
    for name, mine in elements:
        own = [draws[i] for i in mine]  # (positions in the frame's list: the capture numbers draws across frames)
        others = [d for i, d in enumerate(draws) if i not in set(mine)]
        region = cover(own, W, H)
        if a.nomask:
            masked = np.zeros_like(region)
        elif a.others:
            # the other draws alone, replayed over a backdrop no art uses (flbench classic replay --except <mine> --clear
            # FF00FF): every pixel they touch, grown by 1 px
            oth = rgb(a.others)
            bd = np.array([int(a.backdrop[i:i + 2], 16) for i in (0, 2, 4)])
            masked = grow((oth != bd).any(2), 1) & region
        else:
            masked = grow(cover(others, W, H), 2) & region
        # edges: the region's border and the borders between its own draws
        edge = region & ~shrink(region, 1)
        for d in own:
            c = cover([d], W, H)
            edge |= region & grow(c, 1) & ~shrink(c, 1)
        cmp = region & ~masked
        if a.own:
            bd = np.array([int(a.backdrop[i:i + 2], 16) for i in (0, 2, 4)])
            drawn = (rgb(a.own) != bd).any(2)
            under = cmp & ~drawn
            nu = int(under.sum())
            if nu:
                print(f"UNDER {a.tag} {name}: {nu} px of the art under its transparent texels (not judged here): exact "
                      f"{100.0 * int((diff[under] == 0).sum()) / nu:.2f} %, max {int(diff[under].max())}, over 2: {int((diff[under] > 2).sum())}")
            cmp = cmp & drawn
        n = int(cmp.sum())
        judged |= cmp
        if n == 0:
            print(f"NOT PROVEN {a.tag} {name}: no pixel left to compare (all masked)")
            fails += 1
            continue
        # the card's spread is its own class: not judged, counted; wider than 1 % of the element and nothing is judged
        sp = cmp & (spread | history)
        interior = cmp & ~edge & ~sp
        over_i = int((diff[interior] > 2).sum())
        over_e = int((diff[cmp & edge & ~sp] > 2).sum())
        over = over_i + over_e
        over_s = int((diff[sp] > 2).sum())
        mx_i = int(diff[interior].max()) if interior.any() else 0
        mx_e = int(diff[cmp & edge].max()) if (cmp & edge).any() else 0
        ok = over_i == 0 and over <= 0.0005 * n and int(sp.sum()) <= 0.01 * n
        fails += 0 if ok else 1
        exact = int((diff[cmp] == 0).sum())
        print(f"{'PASS' if ok else 'NOT PROVEN'} {a.tag} {name}: {n} px compared ({int(masked.sum())} masked: other draws), "
              f"exact {100.0 * exact / n:.2f} %, interior max {mx_i} over 2: {over_i}; edge max {mx_e} over 2: {over_e} "
              f"({100.0 * over / n:.4f} % of the element); the card's spread {int(sp.sum())} px, {over_s} of them over 2")
        # the sheet: reference | bench | difference x8 over the element's box, masked pixels dimmed blue
        ys, xs = np.nonzero(region)
        y0, y1, x0, x1 = max(0, ys.min() - 4), min(H, ys.max() + 5), max(0, xs.min() - 4), min(W, xs.max() + 5)
        crop = lambda im: im[y0:y1, x0:x1]
        dimg = np.clip(np.repeat(crop(diff)[:, :, None], 3, 2) * 8, 0, 255)
        mk = crop(masked)
        dimg[mk] = dimg[mk] // 2 + np.array([0, 30, 90])
        sheet = np.concatenate([crop(ref), crop(bench), dimg], 1).astype(np.uint8)
        scale = max(1, 600 // max(1, sheet.shape[0]))
        img = Image.fromarray(sheet)
        if scale > 1:
            img = img.resize((img.width * scale, img.height * scale), Image.NEAREST)
        img.save(os.path.join(a.out, f"{a.tag}_{name}.png"))
    if a.write_cmp:
        Image.fromarray((judged * 255).astype(np.uint8)).save(a.write_cmp)
    return 4 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
