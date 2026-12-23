"""The two-reference rule (audit 328_ C1b, 341_ C6 / C6b) over hud2_check.ps1's folders: is every pixel where HUD 2's native
picture misses the game's frame the card's own spread?

A failing pixel: the game's frame against the warm native picture over 2 (any channel), outside the bench's spread of that
very frame (its repeated, cold and replayed pictures: any of them over 2 from the native) and, in flight, outside every other
draw's mask (the pad layer and the game's views, grown by 1). A failing pixel is the card's spread when a second reference
shows the card shading the same draws two ways; the first class that holds:
  run          another capture (an independent game run) with the same bench picture round the pixel (every native pixel of
               a 5x5 window within 2) shows the game more than 2 away from this frame's game value
  frame        the same between two frames of one run
  bench_twin   another frame (any run, the same size) draws exactly the same calls at the pixel - every triangle whose box
               touches the 3x3 round it, byte for byte, with every state, texture and transform its draw line logs, in the
               same order, over the same backdrop - and one of the bench's pictures of that frame gives this frame's game
               value (within 2): the card makes the game's value from these very draws in another history (C1b: identical
               draws, two values), so the bench's picture here is one of the card's states, not a drawer error (C6b)
Not proven (named, never passed):
  runs_agree   twins in other runs exist and all agree with this game value; no bench picture of the same draws gives it
  replay       the bench's replay of the game's own calls misses the game here too (the pixel is not the native builder's)
  bench        twins of this frame only, agreeing with it
  none         no twin at all
With --noaa <folder> (native pictures drawn through a copy of the chain with AntiAliasing = 0, named as the natives): each
failing pixel is also counted as `msaa` when the multisampled native and the no-AA native differ there by more than 2 (the
card's multisampling decides the pixel).
usage: two_ref.py <runs root> <group>=<cap>[:<check folder>],<cap>... [--docked=<group>] [--noaa=<cap>:<folder>] [--sizes a,b]
       [--frames <cap>:<size>:<f>,...]   (only these frames are judged; every frame of the group is still a reference)
Exit 0: every judged frame proven; 4: not; 1: an error."""
import hashlib
import os
import re
import struct
import sys

import numpy as np
from PIL import Image


def found(p):
    """The frame a name stands for: the file, else its .png / .bmp twin (the bench writes PNG, older runs wrote BMP)."""
    if not os.path.exists(p):
        stem, ext = os.path.splitext(p)
        twin = stem + {".bmp": ".png", ".png": ".bmp"}.get(ext.lower(), ext)
        if os.path.exists(twin):
            return twin
    return p


def rgb(p):
    return np.array(Image.open(found(p)).convert("RGB"), dtype=np.int16)


def grow(m, r):
    o = m.copy()
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            o |= np.roll(np.roll(m, dy, 0), dx, 1)
    return o


class Draws:
    """A capture frame's draw list: the pre-transformed triangles in a 32 px grid, the rest as one frame-wide signature"""

    def __init__(self, path):
        self.clear = ""
        self.tris = []  # (draw order, state key, triangle bytes, x0, y0, x1, y1)
        rest = hashlib.sha1()
        order = 0
        with open(path, encoding="latin-1") as f:
            for line in f:
                if line.startswith("frame "):
                    m = re.search(r"colour ([0-9A-Fa-f]+)", line)
                    self.clear = m.group(1) if m else ""
                    continue
                if not line.startswith("draw "):
                    continue
                order += 1
                m = re.search(r" stride=(\d+) verts=([0-9a-f,]+)", line)
                s = line.find(" fvf=")
                state = line[s:m.start()] if m and s >= 0 else line
                if not m or " fvf=0x144 " not in line or " idx=" in line:
                    rest.update(line[s:].encode() if s >= 0 else line.encode())  # 3D and indexed draws: the whole line
                    continue
                vs = m.group(2).split(",")
                for k in range(len(vs) // 3):
                    tri = vs[3 * k:3 * k + 3]
                    xy = [struct.unpack_from("<2f", bytes.fromhex(h)) for h in tri]
                    xs, ys = [p[0] for p in xy], [p[1] for p in xy]
                    self.tris.append((order, state, ",".join(tri), min(xs), min(ys), max(xs), max(ys)))
        self.rest = rest.hexdigest()
        self.grid = {}
        for i, t in enumerate(self.tris):
            for gy in range(int(t[4]) // 32 - 1, int(t[6]) // 32 + 2):
                for gx in range(int(t[3]) // 32 - 1, int(t[5]) // 32 + 2):
                    self.grid.setdefault((gx, gy), []).append(i)

    def key(self, y, x):
        """the draws at pixel (y, x): every triangle whose box touches the 3x3 round it, in draw order, with its state"""
        h = hashlib.sha1((self.clear + "|" + self.rest).encode())
        for i in sorted(set(self.grid.get((x // 32, y // 32), []))):
            o, state, tri, x0, y0, x1, y1 = self.tris[i]
            if x1 >= x - 1.5 and x0 <= x + 1.5 and y1 >= y - 1.5 and y0 <= y + 1.5:
                h.update(state.encode() + b"#" + tri.encode() + b";")
        return h.hexdigest()


def main(argv):
    root = argv[1]
    opts = dict(a[2:].split("=", 1) for a in argv[2:] if a.startswith("--") and "=" in a)
    groups = [a for a in argv[2:] if "=" in a and not a.startswith("--")]
    docked = {a[len("--docked="):] for a in argv[2:] if a.startswith("--docked=")}
    noaa = dict(a[len("--noaa="):].split(":", 1) for a in argv[2:] if a.startswith("--noaa="))  # cap -> folder (repeatable)
    sizes = opts.get("sizes", "1280x800,1920x1080,3840x2160").split(",")
    only = set(tuple(x.split(":")) for x in opts["frames"].split(",")) if "frames" in opts else None
    total_frames = total_proven = 0
    for grp in groups:
        name, caps = grp.split("=", 1)
        caps = [c.split(":") if ":" in c else [c, "check_final"] for c in caps.split(",")]
        gt = {}
        for size in sizes:
            F = {}
            for cap, chk in caps:
                ck = os.path.join(root, cap, chk)
                for f in range(4):
                    p = os.path.join(ck, f"native_{size}_f{f}.bmp")
                    if not os.path.exists(found(p)):
                        continue
                    tag = f"{size}_f{f}"
                    # (each picture once, as PNG or as an older run's BMP; ".bmp" inside a name is part of it, not its type)
                    names = sorted(n for n in os.listdir(ck) if n[-4:] in (".bmp", ".png") and ".bmp." not in n and (
                        n.startswith(f"native_warm_{tag}_") or n[:-4] == f"native_cold_{tag}" or n[:-4] == f"replay_{tag}" or
                        n.startswith(f"spread_{tag}_")))
                    F[(cap, f)] = dict(game=rgb(os.path.join(root, cap, size, f"frame_{f}.bmp")), nat=rgb(p), ck=ck, tag=tag,
                                       reps=[rgb(os.path.join(ck, n)) for n in names],
                                       draws=Draws(os.path.join(root, cap, size, f"frame_{f}.draws.txt")))
            for (cap, f), d in F.items():
                if only is not None and (cap, size, str(f)) not in only:
                    continue
                game, nat, tag = d["game"], d["nat"], d["tag"]
                spread = np.zeros(game.shape[:2], bool)
                for r in d["reps"]:
                    spread |= np.abs(nat - r).max(2) > 2
                if name in docked:
                    masked = np.zeros_like(spread)
                else:
                    masked = grow((rgb(os.path.join(d["ck"], f"native_{tag}.bmp.others.bmp")) != np.array([255, 0, 255])).any(2), 1)
                ys, xs = np.nonzero((np.abs(game - nat).max(2) > 2) & ~spread & ~masked)
                na = None
                if cap in noaa and os.path.exists(found(os.path.join(root, cap, noaa[cap], f"native_{tag}.bmp"))):
                    na = rgb(os.path.join(root, cap, noaa[cap], f"native_{tag}.bmp"))
                replay = rgb(os.path.join(d["ck"], f"replay_{tag}.bmp"))
                c = dict.fromkeys(("run", "frame", "bench_twin", "runs_agree", "replay", "bench", "none"), 0)
                msaa = 0
                for y, x in zip(ys.tolist(), xs.tolist()):
                    win = (slice(max(0, y - 2), y + 3), slice(max(0, x - 2), x + 3))
                    found = set()
                    for (cap2, g), d2 in F.items():
                        if (cap2, g) == (cap, f) or np.abs(nat[win] - d2["nat"][win]).max() > 2:
                            continue
                        same = np.abs(game[y, x] - d2["game"][y, x]).max() <= 2
                        found.add(("agree" if same else "diff") + ("_run" if cap2 != cap else ""))
                    if na is not None and np.abs(nat[y, x] - na[y, x]).max() > 2:
                        msaa += 1
                    if "diff_run" in found:
                        c["run"] += 1
                        continue
                    if "diff" in found:
                        c["frame"] += 1
                        continue
                    key = d["draws"].key(y, x)
                    twin = False
                    for k2, d2 in F.items():
                        if k2 == (cap, f) or d2["draws"].key(y, x) != key:
                            continue
                        if any(np.abs(p[y, x] - game[y, x]).max() <= 2 for p in [d2["nat"]] + d2["reps"]):
                            twin = True
                            break
                    if twin:
                        c["bench_twin"] += 1
                    elif "agree_run" in found:
                        c["runs_agree"] += 1
                    elif np.abs(game[y, x] - replay[y, x]).max() > 2:
                        c["replay"] += 1
                    elif found:
                        c["bench"] += 1
                    else:
                        c["none"] += 1
                ok = c["runs_agree"] + c["replay"] + c["bench"] + c["none"] == 0
                extra = f", decided by the card's multisampling {msaa}" if na is not None else ""
                print(f"{name} {cap} {tag}: {len(ys)} failing -> across runs {c['run']}, across frames {c['frame']}, same draws "
                      f"shaded so in another bench picture {c['bench_twin']}; not proven: two runs agree {c['runs_agree']}, "
                      f"replay misses too {c['replay']}, bench off {c['bench']}, no twin {c['none']}{extra}: "
                      f"{'PASS (all the card spread by a second reference)' if ok else 'NOT PROVEN'}", flush=True)
                gt["frames"] = gt.get("frames", 0) + 1
                gt["proven"] = gt.get("proven", 0) + (1 if ok else 0)
                for k in c:
                    gt[k] = gt.get(k, 0) + c[k]
                total_frames += 1
                total_proven += 1 if ok else 0
        print(f"== {name}: {gt}", flush=True)
    print(f"== all: {total_proven} of {total_frames} frames proven")
    return 0 if total_proven == total_frames else 4


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv))
    except (OSError, ValueError) as e:
        print(f"two_ref: {e}", file=sys.stderr)
        sys.exit(1)
