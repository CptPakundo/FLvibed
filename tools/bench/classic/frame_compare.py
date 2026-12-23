r"""frame_compare.py - one whole frame of the game's interface drawn natively (flbench classic frame, audit 335_ unit E2) against
the game's own frame (the proof walk's capture: the UI pass over a flat backdrop, read back before ReShade).

Inputs: the game's frame (--ref), the bench's composite (--composite: the game's draw list with every draw the bench made
natively in its place, the rest the game's own calls replayed), the records-alone picture (--native: the bench's draws only),
the replay of the game's own calls through the same chain (--replay: the second draw history), the capture's draw log and the
composite's elements.

The card's spread (audit 328_ C1b; the driver's rule for E2): a pixel where the game's frame and the replay of the game's own
calls already differ by more than 2 is the card's own spread - two independent draw histories disagree there - and is counted,
never judged. Every other pixel is judged.
  per element (a control's art, the text): the pixels its own draws cover and no left-out draw does; PASS when no interior
  pixel (1 px off the element's and its draws' borders) is off by more than 2 and at most 0.05 % of its judged pixels are,
  edges included (326_ section 4); none left to judge: NOT PROVEN. LEFT OUT (one exclusion, its data LEAVE_OUT below):
  a replayed draw whose class (holes_census.py classify, from --report's `replayed draw` lines) LEAVE_OUT names - which, why,
  the owed row - is not judged for now; its pixels counted on the FRAME line as owed (the maintainer, 4 Dec 2026: "Leave
  them out for now, but this must be fixed - the bench must render everything"); today only a 3D view's wire in a capture
  with no wire facts (view.unrecorded). A 3D view's wire replayed although the capture holds its facts (view.ship /
  view.target: the frame verb did not build it) is NOT PROVEN, whatever its pixels (REPLAYED_NOT_PROVEN)
  the frame: the composite against the game everywhere (outside the spread)
  the records alone: the native picture against the game where the bench's own draws cover and no replayed draw does (grown
  by 2 px): what the bench draws with no engine, judged where it draws
Second runs (326_ "PROOFS 2", the two-reference rule of two_ref.py's `run` class carried to whole frames), each optional and
repeatable:
  --ref2       the game's frame of another run at the same moment (another engine walk of the install): where the game itself
               moves between runs, a composite pixel within 2 of either run's game is the game's own spread, not a miss
  --composite2 / --replay2  the same composite / replay drawn again by another process: the card does not shade identical
               calls identically between processes under HD Edition's chain (measured 23 Nov 2026, 0.7.1 1280x800 frame 0: two
               draws of one composite 48 px over 2 apart, max 5; the game's frames of two runs at most 1 apart), so a pixel is
               off only when every draw of the composite is off from every reference
Counted on the FRAME line as "second runs settle N px" (the pixels off by the first draws alone that a second run settles).
Prints one FRAME line, then one line per element that is not proven; --sheet writes game | records alone | composite |
difference x8 (composite; spread pixels blue). Exit 0 all proven, 4 not, 1 an error.
"""
import argparse
import os
import re
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from classic_compare import cover, grow, parse_draws, rgb, shrink  # noqa: E402
from holes_census import classify, draw_lines, element_ranges  # noqa: E402

# THE ONE EXCLUSION from the judged pixels (the maintainer, 4 Dec 2026 19:28: "Leave them out for now, but this must be fixed - the
# bench must render everything"): a replayed draw (a game call the bench does not make) of a class below (holes_census.py classify)
# is left out of every element's judged pixels and counted as owed; every other replayed draw is judged as before (the composite
# replays it). class -> (why the bench does not draw it yet, the owed row of tools\bench\classic_holes.tsv). A row goes when the
# bench draws its class natively.
LEAVE_OUT = {
    "view.unrecorded": ("a 3D view's wire (ViewDrawObject 0x406510) in a capture with no wire facts (no wire.txt, no `view` line, "
                        "no build of its cache): the bench draws the wire from them (frame_verb.cpp \"The 3D views' wire\")", "3D views"),
}
# NOT PROVEN, never left out: a 3D view's wire replayed although its facts are present (the frame verb refused to build it, its
# report line says why): the bench must draw it
REPLAYED_NOT_PROVEN = ("view.ship", "view.target")


def leave_out_draws(draws, made, draws_path, elements_path, report_path, owed=None):
    """The replayed draws (not made natively) whose class (holes_census.py classify, from the frame verb's report line
    `replayed draw <i>: <kind>`) LEAVE_OUT names: their indices and a count per class. A replayed draw the report does not name
    is not left out (judged as before). `owed` (a list) gets (index, class) of each replayed draw of REPLAYED_NOT_PROVEN."""
    table = LEAVE_OUT
    lines, flush = draw_lines(draws_path)
    if len(lines) != len(draws):
        raise RuntimeError(f"{draws_path}: {len(lines)} draw lines read twice as {len(draws)}")
    ranges = element_ranges(elements_path)
    kinds = {}
    for l in open(report_path, encoding="utf-8", errors="replace"):
        m = re.match(r"^\s+replayed draw (\d+): (.*)$", l)
        if m:
            kinds[int(m.group(1))] = m.group(2)
    out, per = [], {}
    for i in range(len(draws)):
        if i in made or i not in kinds:
            continue
        c = classify(i, kinds[i], lines[i], ranges, flush)
        if c in table:
            out.append(i)
            per[c] = per.get(c, 0) + 1
        elif c in REPLAYED_NOT_PROVEN and owed is not None:
            owed.append((i, c))
    return out, ", ".join(f"{c} {n}" for c, n in sorted(per.items()))


def selftest():
    """--selftest (tests\\game\\bench_level1.ps1): a made frame, no game, no flbench: a miss under a replayed draw is left out and
    counted (proven), a miss elsewhere in the element is not proven, an element all under a replayed draw is not proven. Exit 0
    every case as expected, 1 not."""
    import contextlib
    import io
    import struct
    import tempfile
    W = H = 64

    def quad(x0, y0, x1, y1):
        pts = [(x0, y0), (x1, y0), (x1, y1), (x0, y0), (x1, y1), (x0, y1)]
        return ",".join(struct.pack("<2f", x, y).hex() for x, y in pts)

    def case(name, replayed_box, misses, want_exit, want_text, kind="transformed, untextured", note="", element="StatusBackground", head=""):
        with tempfile.TemporaryDirectory() as d:
            base = np.full((H, W, 3), 40, np.uint8)
            comp = base.copy()
            for x, y in misses:
                comp[y, x] = (200, 40, 40)
            for k, im in (("ref", base), ("replay", base), ("composite", comp), ("native", comp)):
                Image.fromarray(im).save(os.path.join(d, k + ".png"))
            with open(os.path.join(d, "draws.txt"), "w") as f:
                f.write(f"draw 0 DIP prim=4 a=0 fvf=0x104 verts={quad(8, 8, 40, 40)}\n")
                f.write(f"draw 1 DIP prim=4 a=0 fvf=0x104 verts={quad(*replayed_box)}\n")
            with open(os.path.join(d, "elements.txt"), "w") as f:
                f.write(f"element {element} draws 0\n")
            # (the frame verb's report: draw 1 replayed, of the kind given; after StatusBackground a transformed draw is view.ship,
            # view.unrecorded with the frame verb's note that no wire facts were there)
            with open(os.path.join(d, "report.txt"), "w") as f:
                f.write(head)
                f.write(f"  replayed draw 1: {kind}, texture 0{note}\n")
            argv = ["frame_compare.py"] + [x for k in ("ref", "composite", "native", "replay") for x in ("--" + k, os.path.join(d, k + ".png"))]
            argv += ["--draws", os.path.join(d, "draws.txt"), "--elements", os.path.join(d, "elements.txt"),
                     "--report", os.path.join(d, "report.txt"), "--tag", name]
            out, saved = io.StringIO(), sys.argv
            try:
                sys.argv = argv
                with contextlib.redirect_stdout(out):
                    code = main()
            finally:
                sys.argv = saved
            ok = code == want_exit and want_text in out.getvalue()
            print(f"{'ok' if ok else 'FAIL'} {name}: exit {code} (want {want_exit}), '{want_text}' {'found' if want_text in out.getvalue() else 'MISSING'}")
            if not ok:
                print(out.getvalue())
            return ok
    unrec = "; 3D view wire: no wire facts (no wire.txt (a capture before it))"
    res = [case("miss under a left-out draw (view.unrecorded)", (24, 24, 56, 56), [(30, 30)], 0,
                "1 draws (view.unrecorded 1), 289 px of 1 elements, 1 of them off", note=unrec),
           case("miss outside the left-out draw", (24, 24, 56, 56), [(16, 16), (30, 30)], 4, "NOT PROVEN StatusBackground:", note=unrec),
           case("element all under a left-out draw", (0, 0, 64, 64), [], 4, "elements with no pixel left: 1", note=unrec),
           case("miss under a replayed draw of a class the table does not name", (24, 24, 56, 56), [(30, 30)], 4, "0 draws (none)",
                kind="screen quads, textured"),
           case("a no-wire-facts note on a draw not after a panel background: not left out", (24, 24, 56, 56), [(30, 30)], 4,
                "0 draws (none)", note=unrec, element="HUD_Core"),
           case("a 3D view's wire replayed with its facts present (NOT BUILT): not proven, no pixel off", (24, 24, 56, 56), [], 4,
                "NOT PROVEN view.ship draw 1:", note="; 3D view wire: NOT BUILT (part 3 (Root): no VWireData with the logged header)"),
           case("a 3D view's wire replayed with no note (records present): not proven, never left out", (24, 24, 56, 56), [(30, 30)], 4,
                "3D views replayed with their facts: 1"),
           case("records cut short (the capture's walk of the controls faulted): not proven, no pixel off", (24, 24, 56, 56), [], 4,
                "records cut short: 1", kind="screen quads, textured",
                head="records cut short: the capture's walk of the controls faulted (a FAULT line in frame_0.ui.txt; 22 controls recorded before it)\n"),
           case("records whole: the same frame proven", (24, 24, 56, 56), [], 0, "records cut short: 0", kind="screen quads, textured")]
    # the census's GL layer classes (holes_census.py draw_lines + classify): a draw follows its `gl` line (a loop, mode 7: two
    # draws), only an fvf 0x142 draw takes it, an unknown site or a 0x142 draw with no line before it stays UNNAMED (fails closed)
    with tempfile.TemporaryDirectory() as d:
        p = os.path.join(d, "draws.txt")
        with open(p, "w") as f:
            f.write("frame 0 colour 000000\ngl from=004BE1B7 mode=8 n=4 ni=4 idx=1\ndraw 0 DIPUP prim=4 a=0 fvf=0x142\n"
                    "gl from=004BE1F5 mode=7 n=4 ni=0 idx=0\ndraw 1 DPUP prim=3 a=3 fvf=0x142\ndraw 2 DIPUP prim=2 a=0 fvf=0x142\n"
                    "draw 3 DIPUP prim=4 a=0 fvf=0x142\ngl from=00412345 mode=8 n=4 ni=4 idx=1\ndraw 4 DIPUP prim=4 a=0 fvf=0x142\n"
                    "gl from=004BE1B7 mode=8 n=4 ni=4 idx=1\ndraw 5 DIP prim=4 a=0 fvf=0x42\n")
        gl = {}
        lines, flush = draw_lines(p, gl)
        got = [classify(i, "screen quads, untextured" if i != 5 else "transformed, untextured", lines[i], [], flush, gl.get(i))
               for i in range(len(lines))]
        want = ["gl.tooltip", "gl.tooltip", "gl.tooltip", "UNNAMED", "UNNAMED", "UNNAMED"]
        ok = got == want
        print(f"{'ok' if ok else 'FAIL'} census gl lines: {got} (want {want})")
        res.append(ok)
    print(f"frame_compare selftest: {sum(res)} of {len(res)} as expected")
    return 0 if all(res) else 1


def main():
    if "--selftest" in sys.argv[1:]:
        return selftest()
    ap = argparse.ArgumentParser()
    for k in ("ref", "composite", "native", "replay", "draws", "elements", "report"):
        ap.add_argument("--" + k, required=True)
    for k in ("ref2", "composite2", "replay2"):
        ap.add_argument("--" + k, action="append", default=[])
    ap.add_argument("--sheet", default="")
    ap.add_argument("--tag", default="")
    ap.add_argument("--write-judged", default="", help="write the misses of the elements NOT proven (off from every reference by "
                    "more than 2; white on black) to this PNG: the pixels frame_check.ps1's second reference (resolve_states.py "
                    "--mask) judges (audit 326_ \"PROOFS 4\")")
    a = ap.parse_args()
    ref, comp, nat, rep = rgb(a.ref), rgb(a.composite), rgb(a.native), rgb(a.replay)
    refs2, comps2, reps2 = [rgb(p) for p in a.ref2], [rgb(p) for p in a.composite2], [rgb(p) for p in a.replay2]
    if not all(x.shape == ref.shape for x in [comp, nat, rep] + refs2 + comps2 + reps2):
        print(f"ERROR sizes differ: {[x.shape for x in [ref, comp, nat, rep] + refs2 + comps2 + reps2]}")
        return 1
    H, W = ref.shape[:2]
    draws = parse_draws(a.draws)
    spread = np.abs(ref - rep).max(2) > 2
    # a pixel is off only when it is off from BOTH references: the game's frame and the replay of the game's own calls (where
    # the two agree this is the game's frame; where they disagree, the card's spread, a pixel equal to either is not judged off)
    diff = np.minimum(np.abs(ref - comp).max(2), np.abs(rep - comp).max(2))
    # the second runs: every draw of the composite against every reference; the least
    first_over = diff > 2
    for c in [comp] + comps2:
        for r in [ref, rep] + refs2 + reps2:
            diff = np.minimum(diff, np.abs(r - c).max(2))
    for r in refs2 + reps2:
        spread |= np.abs(ref - r).max(2) > 2
    settled = int((first_over & (diff <= 2)).sum())
    elements = []
    for line in open(a.elements):
        # `element <control> draws <i>..`: a control's name may hold spaces (the Options screen's "big box", "opt_toggle 3")
        head, sep, tail = line.rstrip("\n").partition(" draws")
        if sep and head.startswith("element "):
            elements.append((head[len("element "):].replace(" ", "_"), [int(x) for x in tail.split() if int(x) < len(draws)]))
    made = set(i for _, mine in elements for i in mine)
    replayed = [d for i, d in enumerate(draws) if i not in made]
    replayed_cover = cover(replayed, W, H)
    # THE ONE EXCLUSION (LEAVE_OUT): the replayed draws of a class it names are left out of the judged pixels
    owed = []
    leave_out, why = leave_out_draws(draws, made, a.draws, a.elements, a.report, owed)
    left_cover = cover([draws[i] for i in leave_out], W, H)
    region_all = np.zeros((H, W), bool)
    unproven = np.zeros((H, W), bool)
    left_all = np.zeros((H, W), bool)
    fails, lines, left_els, unjudged = 0, [], 0, 0
    for name, mine in elements:
        if not mine:
            continue
        own = [draws[i] for i in mine]
        region = cover(own, W, H)
        if not region.any():
            continue
        region_all |= region
        edge = region & ~shrink(region, 1)
        for d in own:
            c = cover([d], W, H)
            edge |= region & grow(c, 1) & ~shrink(c, 1)
        # LEFT OUT, owed: the pixels a left-out draw covers are not judged; counted on the FRAME line, never hidden. An element
        # with no pixel left to judge is not proven (fails closed)
        left = region & left_cover
        judged = region & ~left
        n = int(judged.sum())
        if left.any():
            left_els += 1
            left_all |= left
        if n == 0:
            fails += 1
            unjudged += 1
            lines.append(f"  NOT PROVEN {name}: no pixel left to judge ({int(left.sum())} px all under left-out draws)")
            continue
        over_i = int(((diff > 2) & judged & ~edge).sum())
        over = int(((diff > 2) & judged).sum())
        ok = over_i == 0 and over <= 0.0005 * n
        if not ok:
            fails += 1
            unproven |= judged & (diff > 2)  # (its misses: a pixel within 2 of either reference is settled already)
            mx = int(diff[judged].max())
            lines.append(f"  NOT PROVEN {name}: {n} px judged ({int(left.sum())} left out), {int((judged & spread).sum())} "
                         f"in the references' spread; interior over 2: {over_i}, with edges {over} ({100.0 * over / n:.3f} %), max {mx}")
    # a 3D view's wire replayed with its facts present: not proven, whatever its pixels (the game's own call proves nothing)
    for i, c in owed:
        fails += 1
        lines.append(f"  NOT PROVEN {c} draw {i}: the game's wire replayed, its wire facts present (the frame verb's report says why)")
    # the records cut short (the frame verb's `records cut short:` line: the capture's walk of the controls faulted): the
    # controls after the fault have no record, so their draws were replayed and nothing proves them: not proven, whatever the
    # pixels (fails closed; frame_check.ps1's resolves cannot settle it)
    cut = [l.strip() for l in open(a.report, encoding="utf-8", errors="replace") if l.startswith("records cut short:")]
    for l in cut:
        fails += 1
        lines.append(f"  NOT PROVEN records: {l[len('records cut short: '):]}")
    full_over = int((diff > 2).sum())
    reg_over = int(((diff > 2) & region_all).sum())
    n_left = int(left_all.sum())
    left_over = int(((diff > 2) & left_all).sum())
    # the records alone, where the bench's own draws cover and no replayed draw does
    alone = region_all & ~grow(replayed_cover, 2)
    dn = np.minimum(np.abs(ref - nat).max(2), np.abs(rep - nat).max(2))
    na = int(alone.sum())
    nat_over = int(((dn > 2) & alone).sum())
    print(f"FRAME {a.tag}: {len(elements)} elements, {fails} not proven; composite off both references by more than 2: {full_over} px "
          f"({100.0 * full_over / (W * H):.4f} %), {reg_over} of them on native draws; the references' own spread {int(spread.sum())} px; "
          f"second runs ({len(refs2)} game, {len(comps2)} composite, {len(reps2)} replay) settle {settled} px; "
          f"records alone judged on {na} px: exact {100.0 * int((dn[alone] == 0).sum()) / max(1, na):.2f} %, over 2 {nat_over}, max "
          f"{int(dn[alone].max()) if na else 0}; LEFT OUT (owed, LEAVE_OUT): {len(leave_out)} draws ({why or 'none'}), "
          f"{n_left} px of {left_els} elements, {left_over} of them off by more than 2; elements with no pixel left: {unjudged}; "
          f"3D views replayed with their facts: {len(owed)}; records cut short: {len(cut)}")
    for l in lines:
        print(l)
    if a.sheet:
        d8 = np.clip(np.abs(ref - comp) * 8, 0, 255).astype(np.uint8)
        d8[left_all] = (np.maximum(d8[left_all], (96, 0, 96))).astype(np.uint8)  # (left out: purple under the difference)
        d8[spread] = (0, 0, 160)
        sheet = np.concatenate([ref.astype(np.uint8), nat.astype(np.uint8), comp.astype(np.uint8), d8], 1)
        Image.fromarray(sheet).save(a.sheet)
    if a.write_judged:
        Image.fromarray((unproven * 255).astype(np.uint8)).save(a.write_judged)
    return 0 if fails == 0 else 4


if __name__ == "__main__":
    sys.exit(main())
