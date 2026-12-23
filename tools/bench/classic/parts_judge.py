r"""parts_judge.py - HUD 2's code-drawn parts judged one by one (gap list unit 5, 28 Nov 2026).

hud2_check.ps1 judges HUD 2's draws in a frame as ONE element (`element hud2`: classic_compare.py): at most 0.05 % of its
pixels may be over 2 on the edges. With the backing quad that element is most of the screen (717 506 px at 1024x768), so
about 358 edge pixels may miss, and every pixel of a line one or two pixels wide is an edge pixel (within 1 px of its draw's
border): a whole frame line, scroll bar or underline could be missing and the frame still pass. This judge splits the same
pixels into the kit's own parts and holds each part to the rule on its own pixel count.

A PART is read from the draw lists, never guessed: each HUD 2 draw of the frame (`<native>.elements.txt`, its vertices in
`<native>.draws.txt`) is the kit pass layer whose vertices are the same bytes (`rec_<n>\` or `rec_<moment>\*.flpass.json`,
`hud2 bench passes`; hud2_native.cpp MatchPasses), and each triangle is named by the box its texture coordinates fall in, the
rule of the kit's list writer (core\ui\hud2_kit_fldl.cpp NameOf): a font's 4 x 4 white block = a SHAPE (plates, frames, lines,
bars, arcs, rings, underlines: drawn by code from the white texel), a glyph box (the set's print, `U+XXXX ... uv=`) = TEXT
(placed by code from the atlas), an icon cell = an ICON (the game's flat icon art; judged as well, named apart). A triangle
in no box, or a draw no layer holds, and the frame cannot be judged (exit 6), never skipped.
Triangles are grouped in the order the kit wrote them (one call's primitives are consecutive, core\ui\hud2_kit.cpp):
  shape  consecutive white triangles of one colour whose boxes touch (within 1 px): a rect, a line, a plate's fill, its rim
  text   consecutive glyph quads of one colour along one line (the pen only moves right; a step back or another colour ends a
         run); runs of the same characters whose boxes overlap are one text (Text's four navy outline runs and its ink)
  icon   one icon cell's triangles, consecutive, of one colour
Each pixel belongs to the last part drawn over it (the topmost: the same rasteriser as classic_compare.py `cover`), and the
pixels judged are exactly the `hud2` element's (its `judged_<tag>.png`; checked, else exit 6).
Per part, classic_compare.py's rule on the part's own pixels: no interior pixel over 2, at most 0.05 % of the part's pixels
over 2 counting its edges (within 1 px of another part or of nothing), the card's spread (the bench's pictures of the frame
differing among themselves by more than 2: native, cold, warm, replay, spread) a counted class, wider than 1 % of the part and
it is not proven. A part that fails is held to the second reference, the card's two resolves (resolve_states.py over the
native, warm and chunk pictures, every pixel of the part, its spread pixels too): a part with no pixel left is PASS by the
card's resolves, named (hud2_check.ps1 proves the whole element so).
Verdicts, one line per part: PASS, PASS-RESOLVES, NOT JUDGED (off the screen - a sliding panel -, every pixel under the game's
own draws, or under a later part: counted and named, neither passed nor missed; level 2 still held its vertices), MISS (its box, the pixels over 2 with the game's, the bench's and the replay's values).

  python -I parts_judge.py --run <walk folder> [--check <folder>] [--tag <frame tag>] [--out <file>] [--sheets]
  python -I parts_judge.py --selftest
--run: the engine walk (its captures.tsv, capture\, rec_*\); --check: hud2_check.ps1's -Out (default <run>\check); --tag: one
frame (f<n>_<moment>+<k>), else every frame of captures.tsv; --out: the verdict lines, one per part and a PARTS line per frame
(default <check>\parts.txt, written anew); --sheets: a sheet per missed part (<check>\parts_sheets\: game | bench | difference
x8). hud2_check.ps1 -Passes runs it per frame (again after the chunk pictures when a part missed) into <check>\parts.txt.
Exit 0 every part of every frame proven or not judged; 4 a part missed; 6 cannot judge (a draw or triangle the lists do not
name, the pixels differ from the element's); 1 an error.
"""
import argparse
import importlib.util
import json
import os
import re
import struct
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
KIT_STRIDE = 28  # hud2kit::Vertex: x, y, z, rhw, colour, u, v (core\ui\hud2_kit_backend.h)
NAVY = 0x060614  # hud2kit::kNavy: Text's outline colour (core\ui\hud2_kit.h)


class CannotJudge(Exception):
    pass


def _load(name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(HERE, name + ".py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def frame_path(p):
    """the file, else its .png / .bmp twin (the bench writes PNG; older runs BMP)"""
    if not os.path.exists(p):
        stem, ext = os.path.splitext(p)
        twin = stem + {".bmp": ".png", ".png": ".bmp"}.get(ext.lower(), ext)
        if os.path.exists(twin):
            return twin
    return p


def rgb(p):
    return np.array(Image.open(frame_path(p)).convert("RGB"), dtype=np.int16)


def grow(m, r):
    o = m.copy()
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            o |= np.roll(np.roll(m, dy, 0), dx, 1)
    return o


def icon_names():
    """kIconNames from core\\game\\flicons.h (the lists' icon:<name>.<cell>), in the enum's order"""
    p = os.path.join(ROOT, "core", "game", "flicons.h")
    try:
        text = open(p, encoding="utf-8").read()
    except OSError:
        return []
    m = re.search(r"kIconNames\[Count\]\s*=\s*\{(.*?)\};", text, re.S)
    return re.findall(r'"([^"]+)"', m.group(1)) if m else []


# ---------------------------------------------------------------- the textures: the kit's own descriptions
class Tex:
    """a pass layer's texture as the list writer names its boxes: a font set (its white block, its glyph boxes from the print)
    or an icon atlas (its cells)"""

    def __init__(self, t):
        self.font = bool(t.get("font"))
        self.w, self.h = int(t.get("w", 0)), int(t.get("h", 0))
        self.set = t.get("set", "")
        self.glyphs = []  # (char, x, y, w, h) in texels
        self.cell = 0
        if self.font:
            for m in re.finditer(r"U\+([0-9A-Fa-f]{4,6}) adv=\S+ w=(\d+) h=(\d+) \S+ \S+ uv=([-\d.e]+),([-\d.e]+),([-\d.e]+),([-\d.e]+)",
                                 t.get("print", "")):
                w, h = int(m.group(2)), int(m.group(3))
                if w <= 0 or h <= 0:
                    continue
                u0, v0 = float(m.group(4)) * self.w, float(m.group(5)) * self.h
                self.glyphs.append((chr(int(m.group(1), 16)), u0, v0, float(w), float(h)))
            if not self.glyphs:
                raise CannotJudge(f"the font set {self.set} names no glyph box in its print")
        else:
            m = re.match(r"icons-(\d+)$", self.set)
            if not m:
                raise CannotJudge(f"a texture the lists do not describe: {self.set!r}")
            self.cell = int(m.group(1))

    def name(self, tri):
        """(class, name) of a triangle [(x, y, colour, u, v) * 3]: hud2_kit_fldl.cpp NameOf's rule"""
        cu = sum(v[3] for v in tri) * self.w / 3.0
        cv = sum(v[4] for v in tri) * self.h / 3.0
        eps = 0.01

        def inside(x, y, bx, by, bw, bh):
            return bx - eps <= x <= bx + bw + eps and by - eps <= y <= by + bh + eps

        def corners(bx, by, bw, bh):
            return all(inside(v[3] * self.w, v[4] * self.h, bx, by, bw, bh) for v in tri)

        if self.font:
            if inside(cu, cv, 0, 0, 4, 4):
                if not corners(0, 0, 4, 4):
                    raise CannotJudge(f"a triangle of {self.set} reaches out of the white block")
                return "shape", "white"
            hit = [g for g in self.glyphs if inside(cu, cv, g[1] - 1, g[2] - 1, g[3] + 2, g[4] + 2)]
            if len(hit) != 1:
                raise CannotJudge(f"a triangle of {self.set} at texel ({cu:.2f}, {cv:.2f}) falls in "
                                  f"{'no glyph box or white block' if not hit else 'two boxes'}")
            g = hit[0]
            if not corners(g[1] - 1, g[2] - 1, g[3] + 2, g[4] + 2):
                raise CannotJudge(f"a triangle of {self.set} reaches past the box of U+{ord(g[0]):04X}")
            return "text", g[0]
        col, row = int(cu // self.cell), int(cv // self.cell)
        if not corners(col * self.cell, row * self.cell, self.cell, self.cell):
            raise CannotJudge(f"a triangle of {self.set} reaches past its icon cell")
        cols = max(1, self.w // self.cell)
        names = icon_names()
        i = row * cols + col
        return "icon", (names[i] if i < len(names) else f"cell{i}") + f".{self.cell}"


# ---------------------------------------------------------------- the frame's HUD 2 draws and their passes
def kit_draws(draws_path, elements_path):
    """[(position in the composed list, vertex bytes)] of the frame's HUD 2 draws (`element hud2 draws ...`)"""
    lines = [ln for ln in open(draws_path, encoding="latin-1") if ln.startswith("draw ")]
    mine = []
    for ln in open(elements_path, encoding="latin-1"):
        head, sep, tail = ln.rstrip("\n").partition(" draws")
        if sep and head.startswith("element "):
            mine += [int(x) for x in tail.split()]
    if not mine:
        raise CannotJudge(f"no HUD 2 draw in {elements_path}")
    out = []
    for i in mine:
        if i >= len(lines):
            raise CannotJudge(f"HUD 2 draw {i} is not in {draws_path}")
        m = re.search(r" fvf=0x144 stride=(\d+) verts=([0-9a-f,]+)", lines[i])
        if not m or int(m.group(1)) != KIT_STRIDE:
            raise CannotJudge(f"HUD 2 draw {i} is not in the kit's vertex format")
        out.append((i, bytes.fromhex(m.group(2).replace(",", ""))))
    return out


def pass_layers(rec):
    """every layer of the recorded passes: (file, layer, vertex bytes, Tex or the reason it cannot be described)"""
    if not os.path.isdir(rec):
        raise CannotJudge(f"no pass records at {rec}")
    out = []
    for n in sorted(os.listdir(rec)):
        if not n.endswith(".flpass.json"):
            continue
        d = json.load(open(os.path.join(rec, n), encoding="utf-8"))
        for ly in d.get("layers", []):
            try:
                tex = Tex(ly.get("tex", {}))
            except CannotJudge as e:
                tex = str(e)
            out.append((n, ly.get("layer"), bytes.fromhex(ly.get("verts", "")), tex))
    if not out:
        raise CannotJudge(f"no pass (*.flpass.json) at {rec}")
    return out


def triangles(b):
    vs = [struct.unpack_from("<4fI2f", b, k) for k in range(0, len(b), KIT_STRIDE)]
    return [[(v[0], v[1], v[4], v[5], v[6]) for v in vs[k:k + 3]] for k in range(0, len(vs) - 2, 3)]


def box(tri):
    xs, ys = [v[0] for v in tri], [v[1] for v in tri]
    return min(xs), min(ys), max(xs), max(ys)


def touch(a, b, gap):
    return a[0] <= b[2] + gap and b[0] <= a[2] + gap and a[1] <= b[3] + gap and b[1] <= a[3] + gap


def union(a, b):
    return min(a[0], b[0]), min(a[1], b[1]), max(a[2], b[2]), max(a[3], b[3])


class Part:
    def __init__(self, cls, colour, draw, layer):
        self.cls, self.colour, self.draw, self.layer = cls, colour, draw, layer
        self.tris, self.box, self.chars, self.thin = [], None, [], True
        self.inked = cls != "text" or (colour & 0xFFFFFF) != NAVY  # (a text's outline runs wait for its ink)

    def add(self, tri, ch=None):
        b = box(tri)
        self.tris.append(tri)
        self.box = b if self.box is None else union(self.box, b)
        if ch is not None:
            self.chars.append((b, ch))

    def text(self):
        """the run's characters, a space where two glyph quads (padded, so letters meet or overlap) leave a gap wider than
        8 % of the quad's height (a space's advance; for the name only, never judged)"""
        s, last = "", None
        for b, ch in self.chars:
            if last is not None and b[0] - last[2] > 0.08 * (b[3] - b[1]):
                s += " "
            s, last = s + ch, b
        return s

    def describe(self):
        x0, y0, x1, y1 = self.box
        where = f"box {x0:.0f},{y0:.0f}-{x1:.0f},{y1:.0f}"
        a, c = self.colour >> 24, self.colour & 0xFFFFFF
        if self.cls == "text":
            return f"text '{self.text()}' {where} #{c:06X}/{a}"
        if self.cls == "icon":
            return f"icon {self.chars[0][1] if self.chars else '?'} {where} #{c:06X}/{a}"
        # (its pieces all 3 px or thinner: lines, a cross of two, or a frame of more; else a fill: a rect, a plate, a bar)
        kind = ("fill" if not self.thin else "line" if len(self.tris) <= 2 else "lines" if len(self.tris) <= 4 else "frame")
        return f"shape {kind} {where} #{c:06X}/{a}"


def parts_of(draws, layers):
    """the frame's parts in drawing order: every HUD 2 draw matched to its pass layer by its bytes, each triangle named"""
    parts, used = [], set()
    for pos, b in draws:
        hit = [k for k, ly in enumerate(layers) if k not in used and ly[2] == b]
        if not hit:
            raise CannotJudge(f"HUD 2 draw {pos} ({len(b) // KIT_STRIDE} vertices) is in no recorded pass layer")
        k = hit[0]
        used.add(k)
        fname, li, _, tex = layers[k]
        if isinstance(tex, str):
            raise CannotJudge(f"{fname} layer {li}: {tex}")
        cur = None
        runs = []
        for tri in triangles(b):
            cls, nm = tex.name(tri)
            colour = tri[0][2]
            bx = box(tri)
            if cls == "shape":
                same = cur is not None and cur.cls == "shape" and cur.colour == colour and touch(cur.box, bx, 1.0)
            elif cls == "text":
                # a run: one colour, the pen only moving right along one line (the quad's top and foot overlap the run's)
                last = cur.chars[-1][0] if cur is not None and cur.chars else None
                # (and no wider gap than two quad heights: two keycaps' names far apart on one row are two texts)
                same = (cur is not None and cur.cls == "text" and cur.colour == colour and last is not None and
                        bx[0] >= last[0] - 0.01 and bx[1] < last[3] and bx[3] > last[1] and
                        bx[0] - last[2] <= 2 * (bx[3] - bx[1]))
                # (a glyph quad is two triangles: the second of a quad continues its run whatever the rule)
                same = same or (cur is not None and cur.cls == "text" and cur.colour == colour and len(cur.tris) % 2 == 1)
            else:
                same = cur is not None and cur.cls == "icon" and cur.colour == colour and cur.chars and cur.chars[-1][1] == nm
            if not same:
                cur = Part(cls, colour, pos, li)
                runs.append(cur)
            if cls == "shape":
                w, h = bx[2] - bx[0], bx[3] - bx[1]
                cur.thin = cur.thin and min(w, h) <= 3
                cur.add(tri)
            elif cls == "text":
                if len(cur.tris) % 2 == 0:
                    cur.add(tri, nm)
                else:
                    cur.tris.append(tri)
                    cur.box = union(cur.box, bx)
                    cur.chars[-1] = (union(cur.chars[-1][0], bx), cur.chars[-1][1])
            else:
                cur.add(tri, nm)
        # one text (TextDraw: its outline's four navy runs, then its ink, then a bold run's second ink): navy runs whose boxes
        # overlap gather until the ink run that overlaps them; after the ink only a run of the same characters (the bold
        # smear) joins. The text is named by its ink.
        merged = []
        for r in runs:
            p = merged[-1] if merged else None
            if p is not None and r.cls == "text" and p.cls == "text" and touch(p.box, r.box, 0):
                p_navy, r_navy = (p.colour & 0xFFFFFF) == NAVY, (r.colour & 0xFFFFFF) == NAVY
                if (p_navy and not p.inked) or (not r_navy and r.text() == p.text()):
                    p.tris += r.tris
                    p.box = union(p.box, r.box)
                    if not r_navy and not p.inked:
                        p.colour, p.chars, p.inked = r.colour, r.chars, True
                    continue
            merged.append(r)
        parts += merged
    return parts


def cover_labels(parts, w, h):
    """each pixel's part (1-based; 0 none): the last part drawn over it, as classic_compare.py `cover` rasterises"""
    im = Image.new("I", (w, h), 0)
    dr = ImageDraw.Draw(im)
    for i, p in enumerate(parts, 1):
        for t in p.tris:
            dr.polygon([(v[0] - 0.5, v[1] - 0.5) for v in t], fill=i)
    return np.array(im, dtype=np.int32)


# ---------------------------------------------------------------- one frame
def judge_frame(game_p, check, tag, rec, out_lines, sheets=False):
    """0 every part proven or not judged; 4 a part missed; raises CannotJudge"""
    native_p = os.path.join(check, f"native_{tag}.bmp")
    for need in (native_p, native_p + ".draws.txt", native_p + ".elements.txt", game_p):
        if not os.path.exists(frame_path(need)):
            raise CannotJudge(f"missing {need}")
    game, nat = rgb(game_p), rgb(native_p)
    if game.shape != nat.shape:
        raise CannotJudge("the game's frame and the bench's picture differ in size")
    H, W = game.shape[:2]
    parts = parts_of(kit_draws(native_p + ".draws.txt", native_p + ".elements.txt"), pass_layers(rec))
    labels = cover_labels(parts, W, H)
    others_p = native_p + ".others.bmp"
    if not os.path.exists(frame_path(others_p)):
        raise CannotJudge(f"missing {others_p} (the other draws' mask)")
    masked = grow((rgb(others_p) != np.array([255, 0, 255])).any(2), 1)
    cmp = (labels > 0) & ~masked
    judged_p = os.path.join(check, f"judged_{tag}.png")
    if os.path.exists(judged_p):
        el = np.array(Image.open(judged_p).convert("L")) > 127
        if el.shape != cmp.shape or (el != cmp).any():
            raise CannotJudge(f"the parts' pixels are not the hud2 element's ({int((el != cmp).sum())} px differ from {judged_p})")
    else:
        raise CannotJudge(f"missing {judged_p} (the hud2 element's pixels)")
    # the card's spread: the bench's pictures of the frame against the native one (hud2_check.ps1's list)
    names = sorted(os.listdir(check))

    def pics(prefix):
        return [os.path.join(check, n) for n in names if n.startswith(prefix) and n[-4:] in (".png", ".bmp") and ".bmp." not in n]

    spread_list = ([os.path.join(check, f"native_cold_{tag}.bmp")] + pics(f"native_warm_{tag}_") +
                   [os.path.join(check, f"replay_{tag}.bmp")] + pics(f"spread_{tag}_"))
    spread = np.zeros((H, W), bool)
    for p in spread_list:
        if os.path.exists(frame_path(p)):
            spread |= np.abs(nat - rgb(p)).max(2) > 2
    diff = np.abs(game - nat).max(2)
    over = diff > 2
    # edges: a pixel with another part (or none) in its 3 x 3
    edge = np.zeros((H, W), bool)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            if dy or dx:
                edge |= np.roll(np.roll(labels, dy, 0), dx, 1) != labels
    K = len(parts) + 1
    L = labels

    def count(m):
        return np.bincount(L[m], minlength=K)

    n = count(cmp)
    owned = np.bincount(L.ravel(), minlength=K)  # (before the game's draws are masked)
    sp = count(cmp & spread)
    oi = count(cmp & ~edge & ~spread & over)
    oe = count(cmp & edge & ~spread & over)
    exact = count(cmp & (diff == 0))
    mx = np.zeros(K, np.int64)
    np.maximum.at(mx, L[cmp], diff[cmp])
    # the halo: a judged pixel within 1 px of a part but another's (the rasteriser gives a line one row, the device two: the
    # second row's miss would fall to the part under it, the backing's wide allowance) counts against that part too, each
    # (pixel, part) pair once, as an edge pixel; its spread and its resolves likewise
    judgeable = ~masked

    def halo(m):
        ys, xs = np.nonzero(m & judgeable)
        if not len(ys):
            return np.zeros(K, np.int64)
        keys = []
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                if dy or dx:
                    lab = L[np.clip(ys + dy, 0, H - 1), np.clip(xs + dx, 0, W - 1)]
                    sel = (lab > 0) & (lab != L[ys, xs])
                    keys.append((ys[sel].astype(np.int64) * W + xs[sel]) * K + lab[sel])
        u = np.unique(np.concatenate(keys))
        return np.bincount((u % K).astype(np.int64), minlength=K)

    ho = halo(over & ~spread)
    hs = halo(over & spread)  # (the halo's spread counted where it differs from the game: a ring of equal pixels is no case)
    oe, sp = oe + ho, sp + hs
    ok = (oi == 0) & (oe + oi <= 0.0005 * n) & (sp <= 0.01 * n)
    failing = [i for i in range(1, K) if n[i] and not ok[i]]
    left = None
    if failing:
        rs = _load("resolve_states")
        refs = [native_p] + pics(f"native_warm_{tag}_") + pics(f"native_chunk_{tag}_")
        _, _, _, left = rs.judge(game.astype(np.float32), (rgb(p).astype(np.float32) for p in refs if os.path.exists(frame_path(p))))
        left_n = count(cmp & left) + halo(left)
    replay_p = os.path.join(check, f"replay_{tag}.bmp")
    replay = rgb(replay_p) if os.path.exists(frame_path(replay_p)) else None
    tally = dict.fromkeys(("PASS", "PASS-RESOLVES", "NOT JUDGED", "MISS"), 0)
    for i, p in enumerate(parts, 1):
        name = f"{tag} p{i} {p.describe()}"
        if not n[i]:
            v = "NOT JUDGED"
            x0, y0, x1, y1 = p.box
            why = ("off the screen" if x1 < 0 or y1 < 0 or x0 >= W or y0 >= H else
                   f"its {owned[i]} px all under the game's own draws (masked)" if owned[i] else
                   "every pixel under a later part")
            out_lines.append(f"NOT JUDGED {name}: no pixel of its own to judge: {why}")
        elif ok[i]:
            v = "PASS"
            out_lines.append(f"PASS {name}: {n[i]} px, exact {100.0 * exact[i] / n[i]:.2f} %, max {mx[i]}, edge over 2 {oe[i]}, "
                             f"the card's spread {sp[i]}")
        elif left is not None and left_n[i] == 0:
            # (every pixel of the part, its spread pixels too, given by a bench picture of the frame or one of the card's two
            # resolves: as hud2_check.ps1 proves the whole element by them, whatever failed the first rule)
            v = "PASS-RESOLVES"
            out_lines.append(f"PASS-RESOLVES {name}: {n[i]} px, over 2 outside the spread: interior {oi[i]} edge {oe[i]}; the card's "
                             f"spread {sp[i]} px{' (over 1 % of the part)' if sp[i] > 0.01 * n[i] else ''}; every pixel a bench "
                             f"picture's value or the card's two resolves (resolve_states.py)")
        else:
            v = "MISS"
            # (the pixels over 2 outside the spread first, then the spread's: a part whose every miss the spread holds names them)
            mine = grow(L == i, 1) & judgeable  # (its own pixels and its halo)
            bad = mine & over & ~spread
            if not bad.any():
                bad = mine & over
            ys, xs = np.nonzero(bad)
            pix = []
            for y, x in list(zip(ys.tolist(), xs.tolist()))[:6]:
                r = f" replay {tuple(int(c) for c in replay[y, x])}" if replay is not None else ""
                pix.append(f"({x},{y}){' spread' if spread[y, x] else ''} game {tuple(int(c) for c in game[y, x])} bench "
                           f"{tuple(int(c) for c in nat[y, x])}{r}")
            why = (f"the card's spread {sp[i]} px is over 1 % of the part" if sp[i] > 0.01 * n[i] else
                   f"over 2: interior {oi[i]}, edge {oe[i]} (allowed {int(0.0005 * n[i])})")
            left_s = f", left by the card's resolves {left_n[i]}" if left is not None else ""
            out_lines.append(f"MISS {name}: {n[i]} px, {why}{left_s}, max {mx[i]}; pixels " + "; ".join(pix))
            if sheets and len(ys):
                os.makedirs(os.path.join(check, "parts_sheets"), exist_ok=True)
                y0, y1 = max(0, ys.min() - 8), min(H, ys.max() + 9)
                x0, x1 = max(0, xs.min() - 8), min(W, xs.max() + 9)
                d8 = np.clip(np.repeat(diff[y0:y1, x0:x1, None], 3, 2) * 8, 0, 255)
                sheet = np.concatenate([game[y0:y1, x0:x1], nat[y0:y1, x0:x1], d8], 1).astype(np.uint8)
                img = Image.fromarray(sheet)
                s = max(1, 300 // max(1, sheet.shape[0]))
                img.resize((img.width * s, img.height * s), Image.NEAREST).save(
                    os.path.join(check, "parts_sheets", f"{tag}_p{i}.png"))
        tally[v] += 1
    summary = (f"PARTS {tag}: {len(parts)} parts ({sum(p.cls == 'shape' for p in parts)} shapes, "
               f"{sum(p.cls == 'text' for p in parts)} texts, {sum(p.cls == 'icon' for p in parts)} icons), "
               + ", ".join(f"{k} {v}" for k, v in tally.items()) + f" -> {'NOT PROVEN' if tally['MISS'] else 'PROVEN'}")
    out_lines.append(summary)
    return 4 if tally["MISS"] else 0, summary


def frames_of(run):
    out = []
    for ln in open(os.path.join(run, "captures.tsv"), encoding="latin-1"):
        c = ln.rstrip("\n").split("\t")
        if len(c) < 3:
            continue
        rec = os.path.join(run, f"rec_{c[0]}")
        if not os.path.isdir(rec):
            rec = os.path.join(run, f"rec_{c[1]}")
        out.append((f"f{c[0]}_{c[1]}+{c[2]}", os.path.join(run, "capture", f"frame_{c[0]}.bmp"), rec))
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--run")
    ap.add_argument("--check", default="")
    ap.add_argument("--tag", default="")
    ap.add_argument("--out", default="")
    ap.add_argument("--sheets", action="store_true")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv[1:])
    if a.selftest:
        return _load("parts_judge_selftest").main()
    if not a.run:
        ap.print_usage()
        return 1
    check = a.check or os.path.join(a.run, "check")
    frames = [f for f in frames_of(a.run) if not a.tag or f[0] == a.tag]
    if not frames:
        print(f"parts_judge: no frame {a.tag or ''} in {a.run}\\captures.tsv")
        return 1
    out = a.out or os.path.join(check, "parts.txt")
    worst = 0
    lines = []
    for tag, game_p, rec in frames:
        try:
            code, summary = judge_frame(game_p, check, tag, rec, lines, a.sheets)
        except CannotJudge as e:
            code, summary = 6, f"PARTS {tag}: CANNOT JUDGE: {e}"
            lines.append(summary)
        print(summary, flush=True)
        worst = max(worst, code)
    with open(out, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    return worst


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv))
    except (OSError, ValueError) as e:
        print(f"parts_judge: {e}", file=sys.stderr)
        sys.exit(1)
