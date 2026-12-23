r"""parts_judge_selftest.py - the tests of parts_judge.py (run: python -I parts_judge.py --selftest; tests\game\bench_level1.ps1
runs it). No game, no flbench: a frame made here - a pass record with a font set (its white block, glyphs A and B) and the icon
atlas, the HUD 2 draws in the capture's draw-line format, the pictures - judged by classic_compare.py (the whole `hud2`
element, as hud2_check.ps1 does) and by parts_judge.py. Exit 0 every case as expected, 1 not (each failure printed)."""
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
W = H = 320
FW, FH = 256, 64  # the font atlas
GLYPHS = {"A": (8, 2, 8, 12), "B": (20, 2, 8, 12)}  # texel box x, y, w, h
BACK, CHROME, INK, NAVY55 = 0xF0060716, 0xFF82C9F3, 0xFFE2F0FC, 0x8C060614


def quad(x0, y0, x1, y1, colour, u0, v0, u1, v1):
    return [(x0, y0, colour, u0, v0), (x1, y0, colour, u1, v0), (x1, y1, colour, u1, v1),
            (x0, y0, colour, u0, v0), (x1, y1, colour, u1, v1), (x0, y1, colour, u0, v1)]


def white(x0, y0, x1, y1, colour):
    return quad(x0, y0, x1, y1, colour, 2 / FW, 2 / FH, 2 / FW, 2 / FH)


def glyph(ch, x, y, colour):
    gx, gy, gw, gh = GLYPHS[ch]
    return quad(x, y, x + gw + 2, y + gh + 2, colour, (gx - 1) / FW, (gy - 1) / FH, (gx + gw + 1) / FW, (gy + gh + 1) / FH)


def text(s, x, y, colour, outline=True):
    """TextDraw's order: the four navy runs, then the ink (a space: the pen moves on, no quad)"""
    def run(dx, dy, c):
        out, pen = [], x + dx
        for ch in s:
            if ch != " ":
                out += glyph(ch, pen, y + dy, c)
            pen += 9 if ch != " " else 6
        return out
    v = []
    if outline:
        for dx, dy in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            v += run(dx, dy, NAVY55)
    return v + run(0, 0, colour)


def icon(cell, x, y, colour):
    col, row = cell % 8, cell // 8
    return quad(x, y, x + 16, y + 16, colour, col * 64 / 512, row * 64 / 256, (col + 1) * 64 / 512, (row + 1) * 64 / 256)


def vbytes(vs):
    return b"".join(struct.pack("<4fI2f", x, y, 0.0, 1.0, c, u, v) for x, y, c, u, v in vs)


def font_tex():
    lines = "".join(f"\n  U+{ord(c):04X} adv=9 w={b[2]} h={b[3]} ox=0 oy=0 uv={b[0] / FW},{b[1] / FH},{(b[0] + b[2]) / FW},"
                    f"{(b[1] + b[3]) / FH}" for c, b in GLYPHS.items())
    return {"set": "Test-12-700", "font": True, "w": FW, "h": FH, "face": "Test", "px": 12, "weight": 700,
            "print": f"font Test px=12 weight=700 atlas={FW}x{FH} white={2 / FW},{2 / FH} glyphs=3\n  U+0020 adv=4 w=0 h=0 ox=0 "
                     f"oy=0 uv=0,0,0,0" + lines}


def scene():
    """the draws in order: (pass, layer, texture, vertices)"""
    shapes = (white(30, 100, 70, 101, CHROME) +                                   # a 1 px line (40 px)
              white(100, 100, 140, 120, CHROME) +                                 # a fill
              white(200, 50, 211, 51, CHROME) + white(205, 45, 206, 56, CHROME))  # a cross of two lines
    return [(0, 0, font_tex(), white(-0.5, -0.5, W - 0.5, H - 0.5, BACK)),
            (1, 0, font_tex(), shapes),
            (1, 2, {"set": "icons-64", "font": False, "w": 512, "h": 256}, icon(1, 250, 250, CHROME)),
            (1, 3, font_tex(), text("AB", 40, 200, INK) + text("A B", 150, 200, INK, outline=False))]


def paint(draws):
    """a picture of the draws: every triangle filled with its colour over black (alpha ignored: a picture, not a render)"""
    im = Image.new("RGB", (W, H), (0, 0, 0))
    dr = ImageDraw.Draw(im)
    for _, _, _, vs in draws:
        for k in range(0, len(vs), 3):
            t = vs[k:k + 3]
            c = t[0][2]
            dr.polygon([(v[0] - 0.5, v[1] - 0.5) for v in t], fill=((c >> 16) & 255, (c >> 8) & 255, c & 255))
    return np.array(im)


def make(folder, draws, native=None, mask_box=None, extra_draw=None, replay_game=False):
    r"""a walk folder with one frame f0_menu+1: capture\frame_0, rec_0\*.flpass.json, check\ (hud2_check.ps1's files)"""
    if os.path.exists(folder):
        shutil.rmtree(folder)
    cap, rec, chk = (os.path.join(folder, n) for n in ("capture", "rec_0", "check"))
    for d in (cap, rec, chk):
        os.makedirs(d)
    with open(os.path.join(folder, "captures.tsv"), "w") as f:
        f.write("0\tmenu\t1\t100\n")
    game = paint(draws)
    Image.fromarray(game).save(os.path.join(cap, "frame_0.png"))
    passes = {}
    for p, layer, tex, vs in draws:
        passes.setdefault(p, []).append({"layer": layer, "count": len(vs), "verts": vbytes(vs).hex(), "tex": tex})
    for p, layers in passes.items():
        with open(os.path.join(rec, f"menu_{W}x{H}_f0_p{p}.flpass.json"), "w", encoding="utf-8") as f:
            json.dump({"schema": "flpass/0", "kind": "kit", "pass": p, "sw": W, "sh": H, "layers": layers}, f)
    tag = "f0_menu+1"
    nat = paint(draws) if native is None else native(game.copy())
    base = os.path.join(chk, f"native_{tag}.bmp")
    Image.fromarray(nat).save(os.path.join(chk, f"native_{tag}.png"))
    for n in (f"native_cold_{tag}.png", f"native_warm_{tag}_1.png", f"replay_{tag}.png", f"spread_{tag}_1.png"):
        # (replay_game: the replays of the game's own calls are the game's picture, as when the bench's builder alone errs)
        Image.fromarray(game if replay_game and n.startswith(("replay", "spread")) else nat).save(os.path.join(chk, n))
    lines, mine = [], []
    for k, (_, _, _, vs) in enumerate(draws + ([extra_draw] if extra_draw else [])):
        hexes = ",".join(vbytes([v]).hex() for v in vs)
        lines.append(f"draw {k} DPUP prim=4 a={len(vs) // 3} b=28 c=0 d=0 fvf=0x144 stride=28 verts={hexes}")
        mine.append(k)
    with open(base + ".draws.txt", "w") as f:
        f.write("\n".join(lines) + "\n")
    with open(base + ".elements.txt", "w") as f:
        f.write("element hud2 draws " + " ".join(map(str, mine)) + "\n")
    oth = np.zeros((H, W, 3), np.uint8)
    oth[:] = (255, 0, 255)
    if mask_box:
        x0, y0, x1, y1 = mask_box
        oth[y0:y1, x0:x1] = (10, 10, 10)
    Image.fromarray(oth).save(base + ".others.png")
    return folder, chk, tag


def whole(chk, tag):
    """classic_compare.py on the whole `hud2` element, as hud2_check.ps1 runs it (writes judged_<tag>.png)"""
    base = os.path.join(chk, f"native_{tag}.bmp")
    r = subprocess.run([sys.executable, "-I", os.path.join(HERE, "classic_compare.py"), "--ref",
                        os.path.join(os.path.dirname(chk), "capture", "frame_0.png"), "--bench", base, "--draws",
                        base + ".draws.txt", "--elements", base + ".elements.txt", "--others", base + ".others.png",
                        "--spread", ",".join(os.path.join(chk, n) for n in (f"native_{tag}.png", f"native_cold_{tag}.png",
                                                                             f"native_warm_{tag}_1.png", f"replay_{tag}.png",
                                                                             f"spread_{tag}_1.png")),
                        "--out", os.path.join(chk, "sheets"), "--tag", tag, "--write-cmp", os.path.join(chk, f"judged_{tag}.png")],
                       capture_output=True, text=True)
    return r.returncode, r.stdout


def parts(folder):
    r = subprocess.run([sys.executable, "-I", os.path.join(HERE, "parts_judge.py"), "--run", folder, "--sheets"],
                       capture_output=True, text=True)
    out = open(os.path.join(folder, "check", "parts.txt"), encoding="utf-8").read() if os.path.exists(
        os.path.join(folder, "check", "parts.txt")) else ""
    return r.returncode, out + r.stdout + r.stderr


def main():
    fails = []

    def expect(name, cond, detail=""):
        print(f"{'ok  ' if cond else 'FAIL'} {name}")
        if not cond:
            fails.append(name)
            print("     " + detail.replace("\n", "\n     ")[:3000])

    tmp = tempfile.mkdtemp(prefix="parts_judge_selftest_")
    try:
        draws = scene()
        # 1. the same picture: every part passes, each named from the lists
        f, chk, tag = make(os.path.join(tmp, "same"), draws)
        wc, wout = whole(chk, tag)
        pc, pout = parts(f)
        expect("same: the whole element passes", wc == 0, wout)
        expect("same: every part passes", pc == 0 and "\nMISS " not in pout and "PASS 7," in pout and "-> PROVEN" in pout, pout)
        expect("same: the parts named from the lists",
               all(s in pout for s in ("shape line box 30,100-70,101", "shape fill box 100,100-140,120",
                                       "shape lines box 200,45-211,56", "text 'AB'", "text 'A B'", "icon Map.64",
                                       "7 parts (4 shapes, 2 texts, 1 icons)")), pout)
        expect("same: a text's outline runs and its ink are one part", pout.count("text 'AB'") == 1 and "#060614" not in pout, pout)

        # 2. the 1 px line missing in the bench's picture: the whole element still passes (every line pixel is an edge
        # pixel, 40 of the 0.05 % allowed of ~100 000) - the hole this judge closes - and the part is a MISS, named
        def no_line(a):
            a[100, 30:70] = (6, 7, 22)
            return a
        f, chk, tag = make(os.path.join(tmp, "noline"), draws, native=no_line)
        wc, wout = whole(chk, tag)
        pc, pout = parts(f)
        expect("noline: the whole element passes (the hole)", wc == 0, wout)
        expect("noline: the line's part is a MISS naming it and its pixels",
               pc == 4 and "MISS f0_menu+1 p2 shape line box 30,100-70,101" in pout and "(30,100) game (130, 201, 243) bench (6, 7, 22)" in pout
               and "-> NOT PROVEN" in pout, pout)
        expect("noline: a sheet of the missed part", os.path.exists(os.path.join(chk, "parts_sheets", f"{tag}_p2.png")))
        expect("noline: the other parts still pass", pout.count("\nPASS ") + pout.startswith("PASS ") == 6, pout)

        # 2b. the line missing from the bench's builder only (the replays of the game's calls keep it: hud2_check.ps1 counts
        # the replays among the spread pictures): the whole element passes, its differences counted as the card's spread
        # (under 1 % of ~100 000 px), and the line's part misses (its spread is all of it)
        def no_line_both_rows(a):
            a[100:102, 29:71] = (6, 7, 22)
            return a
        f, chk, tag = make(os.path.join(tmp, "builder"), draws, native=no_line_both_rows, replay_game=True)
        wc, wout = whole(chk, tag)
        pc, pout = parts(f)
        expect("builder: the whole element passes (the spread hole)", wc == 0 and "the card's spread" in wout, wout)
        expect("builder: the line's part is a MISS, its spread named",
               pc == 4 and "MISS f0_menu+1 p2 shape line" in pout and "is over 1 % of the part" in pout and " spread game " in pout, pout)

        # 2c. the halo: the game's line one row wider than the rasteriser's cover (the device's own coverage), the bench's
        # builder without that row (the replays keep it): those pixels are the backing's, under its wide allowance, so they
        # count against the line within 1 px too, and the line misses, named
        def game_row(a):
            a[101, 30:70] = (130, 201, 243)  # (the cover's rows are 99 and 100)
            return a
        f, chk, tag = make(os.path.join(tmp, "halo"), draws, native=lambda a: paint(draws), replay_game=True)
        g = game_row(np.array(Image.open(os.path.join(f, "capture", "frame_0.png")).convert("RGB")))
        Image.fromarray(g).save(os.path.join(f, "capture", "frame_0.png"))
        for n in (f"replay_{tag}.png", f"spread_{tag}_1.png"):
            Image.fromarray(g).save(os.path.join(chk, n))
        wc, wout = whole(chk, tag)
        pc, pout = parts(f)
        expect("halo: the whole element passes", wc == 0, wout)
        expect("halo: the line misses by its halo", pc == 4 and "MISS f0_menu+1 p2 shape line" in pout and "(30,101)" in pout, pout)

        # 3. a miss the card's second reference explains (a chunk picture gives the game's value): PASS-RESOLVES
        def dot(a):
            a[110, 120] = (0, 0, 0)
            return a
        f, chk, tag = make(os.path.join(tmp, "resolve"), draws, native=dot)
        Image.fromarray(paint(draws)).save(os.path.join(chk, f"native_chunk_{tag}_1.png"))
        whole(chk, tag)
        pc, pout = parts(f)
        expect("resolve: the fill passes by the card's resolves", pc == 0 and "PASS-RESOLVES f0_menu+1 p3 shape fill" in pout, pout)

        # 3b. the card's spread over 1 % of a small part (the cold picture shades 6 of the text's pixels otherwise) fails the first
        # rule; every pixel is a bench picture's value: PASS by the second reference, the spread named
        f, chk, tag = make(os.path.join(tmp, "spread"), draws)
        cold = paint(draws)
        cold[205, 152:158] = (0, 0, 0)
        Image.fromarray(cold).save(os.path.join(chk, f"native_cold_{tag}.png"))
        whole(chk, tag)
        pc, pout = parts(f)
        expect("spread: a small part's wide spread passes by the second reference, named",
               pc == 0 and "PASS-RESOLVES f0_menu+1 p7 text 'A B'" in pout and "(over 1 % of the part)" in pout, pout)

        # 4. the icon under the game's own draws: NOT JUDGED, counted, not a miss
        f, chk, tag = make(os.path.join(tmp, "masked"), draws, mask_box=(244, 244, 272, 272))
        whole(chk, tag)
        pc, pout = parts(f)
        expect("masked: the icon is NOT JUDGED and the frame proven",
               pc == 0 and "NOT JUDGED f0_menu+1 p" in pout and "icon Map.64" in pout and "NOT JUDGED 1" in pout and
               "all under the game's own draws (masked)" in pout, pout)

        # 5. fail closed: a triangle in no box, a draw in no pass, the pixels not the element's
        stray = [(5, 5, CHROME, 100 / FW, 40 / FH)] * 6
        f, chk, tag = make(os.path.join(tmp, "stray"), draws)
        whole(chk, tag)
        with open(os.path.join(f, "rec_0", f"menu_{W}x{H}_f0_p1.flpass.json"), encoding="utf-8") as fh:
            d = json.load(fh)
        d["layers"][0]["verts"] = vbytes(draws[1][3][:-6] + stray).hex()
        with open(os.path.join(f, "rec_0", f"menu_{W}x{H}_f0_p1.flpass.json"), "w", encoding="utf-8") as fh:
            json.dump(d, fh)
        base = os.path.join(chk, f"native_{tag}.bmp.draws.txt")
        ls = open(base).read().splitlines()
        ls[1] = ls[1].split(" verts=")[0] + " verts=" + ",".join(vbytes([v]).hex() for v in draws[1][3][:-6] + stray)
        open(base, "w").write("\n".join(ls) + "\n")
        pc, pout = parts(f)
        expect("stray: a triangle in no box cannot be judged", pc == 6 and "CANNOT JUDGE" in pout and "no glyph box or white block" in pout, pout)

        f, chk, tag = make(os.path.join(tmp, "nopass"), draws, extra_draw=(1, 0, font_tex(), white(5, 5, 9, 9, INK)))
        whole(chk, tag)
        pc, pout = parts(f)
        expect("nopass: a HUD 2 draw in no pass layer cannot be judged", pc == 6 and "is in no recorded pass layer" in pout, pout)

        f, chk, tag = make(os.path.join(tmp, "pixels"), draws)
        whole(chk, tag)
        j = np.array(Image.open(os.path.join(chk, f"judged_{tag}.png")))
        j[0:4, 0:4] = 0
        Image.fromarray(j).save(os.path.join(chk, f"judged_{tag}.png"))
        pc, pout = parts(f)
        expect("pixels: parts that are not the element's pixels cannot be judged", pc == 6 and "not the hud2 element's" in pout, pout)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print(f"parts_judge selftest: {'PASS' if not fails else 'FAIL (' + ', '.join(fails) + ')'}")
    return 0 if not fails else 1


if __name__ == "__main__":
    sys.exit(main())
