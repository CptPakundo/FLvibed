"""The classic HUD's holes, counted (plan_050 unit 18; tools\\bench\\classic_holes.tsv has each hole's state).

`flbench classic frame` (frame_verb.cpp) draws every control the records name natively and leaves every other game draw
"replayed" in the proof composite (its <f>.png.report.txt: `replayed draw <i>: <kind>`). A replayed draw is the game's own
call: the judge passes it, but the bench did not draw it. This census names each replayed draw of a proof walk's frames by
what it is, from the capture's own draw lines (capture\\frame_<f>.draws.txt, the composite's draw <i> = the frame's i-th
`draw` line) and the composite's elements (<f>.png.elements.txt), so a hole is a number, not a sentence:
  view.frame                a textured FVF 0x112 draw inside or right after StatusBackground's / TargetBackground's range: a
                            view's frame, HD Edition's MultiLevel parts of the panel's own model (model.cpp LoadModel)
  view.unrecorded           a 3D view's wire (an fvf 0x42 line list right after StatusBackground's / TargetBackground's draws)
                            the capture holds no wire facts for (the frame verb's report: `3D view wire: no wire facts (...)` -
                            no wire.txt, no `view` line, no build of its cache before the frame); with them frame_verb.cpp ("The
                            3D views' wire") draws it natively
  view.ship / view.target   transformed draws inside a bottom panel's art: after StatusBackground's (the player's ship) or
                            TargetBackground's draws (the target), before the next element (docs\\game\\ui.md "The 3D views
                            belong to the panels' owners, not to a child"): with the wire facts present, a wire the bench did
                            not build (its report: `3D view wire: NOT BUILT (...)`)
  bars                      untextured screen quads after the HUD_Core / Background2 art: the hull, shield and power gauges'
                            segments (HealthBar, ShieldBar, PowerBar draw no model: their records name no draw)
  flat.icons                textured screen quads whose every corner sits on a 4 x 4 or 8 x 8 cell grid of a square sheet:
                            HD Edition's flat icon sheets (Montage64 / Montage32, core\\game\\flicons.h; docs\\game\\menus.md "Icon
                            meshes") drawn instead of the buttons' and contacts' models
  damage.indicator          untextured position-only meshes (FVF 0x2) centred on the screen's middle (world translation 0, 0, 1),
                            the HUD_DamageIndicator arcs (docs\\game\\ui.md: re-shown by the game every frame)
  text.page                 a pre-made text page quad (report kind `text page`): the game's rich text drawn as one texture
  hud.flush.*               a frame begun at WorldUpdate's HUD flushes (its header `from=hudflush`, the capture's flags bit 2;
                            flmptest_classicref.h HudFlushHook): the draws before its `uipass` line, the game's flushes before
                            the UI pass - .parts the indicator parts' batch (textured screen quads: the target's bracket, the
                            off-screen arrows; frame_verb.cpp "The indicator parts"), .lines the line batches (0x5A2A20: the
                            contacts' boxes, the lead crosses; "The line batches"), .text the text batch (0x417F10: the
                            target's name and distance); drawn natively from captures with the ` pre` lines, so replayed only
                            in older ones (or a frame the bench refused: its report names why)
  gl.<caller>               an fvf 0x142 draw of the GL layer's glEnd 0x421690 whose `gl` line (captures from 5 Dec 2026 on)
                            names a call site GL_SITES knows (gl.tooltip, gl.rollover: NN_ToolTip's and NN_Rollover's boxes;
                            gl.scroll: UIScroll's bars; gl.cargobar: CargoBarControl's bars - frame_verb.cpp draws these natively
                            with FLBENCH_CLASSIC_GL=1, default off; gl.inventory: NN_Inventory's hold-bar masks, replayed, owed);
                            an unknown site stays UNNAMED, its site in the line
Anything else is UNNAMED: the census fails closed (exit 3) and names the draw, so a new piece is never counted as a known one.
usage: holes_census.py <proof walk folder> [<more>...] [--tsv <out>]
Exit 0 every replayed draw named, 3 one or more unnamed, 1 an error (no report, no capture line for a replayed draw)."""
import os
import re
import struct
import sys

REPORT = re.compile(r'^f(\d+)\.png\.report\.txt$')


def draw_lines(path, gl=None):
    """The frame's draw lines, and how many of them precede its `uipass` line when the frame began at WorldUpdate's flushes
    (its header's `from=hudflush`; 0 else: a frame begun at the UI pass's entry, flags bit 1, has the line too). With `gl` (a
    dict): draw index -> the return site of the GL layer's glEnd that made it (the `gl` line before it: one draw, a loop (mode 7)
    two; flmptest_classicref.h GlEndHook), for the fvf 0x142 draws that follow their line."""
    lines, before, flush = [], 0, False
    pending, left = 0, 0
    with open(path, encoding='utf-8', errors='replace') as f:
        for l in f:
            if l.startswith('frame '):
                flush = ' from=hudflush' in l
            elif l.startswith('gl '):
                m = re.match(r'^gl from=([0-9A-Fa-f]+) mode=(\d+)', l)
                pending, left = (int(m.group(1), 16), 2 if m.group(2) == '7' else 1) if m else (0, 0)
            elif l.startswith('draw '):
                if gl is not None and left and field(l, 'fvf') == '0x142':
                    gl[len(lines)] = pending
                left = left - 1 if left else 0
                lines.append(l)
            elif l.startswith('uipass') and flush:
                before = len(lines)
    return lines, before


# The GL layer's callers the census names, by the glEnd call's return site (Ghidra `gq.js exe xto 0x421690`: 81 call sites in
# HD Edition 0.7.1 / vanilla 1.1's Freelancer.exe; each named here only once read). Any other site stays UNNAMED (fails closed).
GL_SITES = {
    0x4BE1B7: 'gl.tooltip',  # NN_ToolTip's draw 0x4BDFE0 (nn_tooltip.cpp Draw): its box's fill, a quad (mode 8)
    0x4BE1F5: 'gl.tooltip',  # its outline, a line loop (mode 7) in the interface colour 0x679BB4
    # the sites the HD Edition 1280x800 docked0 walk of 5 Dec 2026 logged (lane dockedgl scratch\walk0), each the draw (vtable slot
    # 13) of a class the Decomp names: CargoBarControl::Draw 0x55EF60 (cargo_bar_control.h:58), the scroll bar's draw 0x596450
    # and its arrow helpers 0x596140 (vertical) / 0x5962C0 (horizontal) (ui_scroll.h:26, 129-132), NN_Rollover's draw 0x4B5720
    # (nn_rollover.h:47), NN_Inventory's draw 0x479700 (nn_inventory.h:132)
    0x55F4D6: 'gl.cargobar',
    0x5966AE: 'gl.scroll', 0x59673B: 'gl.scroll', 0x5967B9: 'gl.scroll', 0x5968B1: 'gl.scroll', 0x5969CE: 'gl.scroll',
    0x596A57: 'gl.scroll', 0x596AD8: 'gl.scroll', 0x59628B: 'gl.scroll', 0x596420: 'gl.scroll',
    0x4B58D6: 'gl.rollover', 0x4B5914: 'gl.rollover',
    0x479B43: 'gl.inventory', 0x479CBD: 'gl.inventory',
}


def field(line, name):
    m = re.search(r'(?:^| )' + name + r'=(\S+)', line)
    return m.group(1) if m else ''


def corners_on_grid(line):
    """Every vertex's u, v of a pretransformed textured quad list on a 1/4 or 1/8 cell edge (the sheets' cells are inset by
    one texel of 256: 0.0039; vanilla's sheet is 256 px, HDE's 1024)."""
    verts = field(line, 'verts').split(',')
    if not verts or field(line, 'stride') != '32':
        return False
    for grid in (4, 8):
        ok = True
        for v in verts:
            b = bytes.fromhex(v)
            if len(b) < 32:
                return False
            y = struct.unpack('<f', b[4:8])[0]
            u, w = struct.unpack('<2f', b[24:32])
            # a quad cut by the screen's top edge (y 0: the cells at the top of the maneuver bar's row) has its v moved
            # with the cut; its u stays on the grid
            for t in ((u,) if y <= 0.5 else (u, w)):
                k = t * grid
                if abs(k - round(k)) * (256.0 / grid) > 1.6:  # within 1.6 texels of a 256 px sheet's cell edge
                    ok = False
                    break
            if not ok:
                break
        if ok:
            return True
    return False


def element_ranges(path):
    out = []
    with open(path, encoding='utf-8', errors='replace') as f:
        for l in f:
            p = l.split()
            if len(p) >= 3 and p[0] == 'element' and 'draws' in p:
                ids = [int(x) for x in p[p.index('draws') + 1:] if x.isdigit()]
                if ids:
                    out.append((min(ids), max(ids), p[1]))
    return sorted(out)


def classify(i, kind, line, ranges, flush=0, glsite=None):
    before = [r for r in ranges if r[1] < i]
    prev = before[-1][2] if before else ''
    fvf = int(field(line, 'fvf') or '0', 16)
    if glsite is not None and glsite in GL_SITES:
        return GL_SITES[glsite]
    if i < flush:
        if kind.startswith('screen quads, textured'):
            return 'hud.flush.parts'
        if kind.startswith('transformed'):
            return 'hud.flush.lines'
        if kind.startswith('text'):
            return 'hud.flush.text'
        return 'UNNAMED'
    if '; 3D view wire: no wire facts' in kind and kind.startswith('transformed') and prev in ('StatusBackground', 'TargetBackground'):
        return 'view.unrecorded'  # (only where a view's wire stands: a line list elsewhere is not left out on the note alone)
    if kind.startswith('text page'):
        return 'text.page'
    if kind.startswith('transformed, textured') and fvf == 0x112:
        # a view's frame (hud_shipinfo.cmp / hud_target.cmp's MultiLevel *_lod1 parts, model.cpp LoadModel; drawn natively
        # with the session's animation binding): inside the panel's own range (a part an older bench left out) or right after
        # it (a bench that read no MultiLevel part)
        panel = [r for r in ranges if r[2] in ('StatusBackground', 'TargetBackground') and r[0] < i and (i <= r[1] or r[2] == prev)]
        if panel:
            return 'view.frame'
    if kind.startswith('transformed'):
        if prev == 'StatusBackground':
            return 'view.ship'
        if prev == 'TargetBackground':
            return 'view.target'
        w = field(line, 'world').split(',')
        if fvf == 0x2 and len(w) == 16 and [float(x) for x in w[12:15]] == [0.0, 0.0, 1.0]:
            return 'damage.indicator'
        return 'UNNAMED'
    if kind.startswith('screen quads, untextured'):
        return 'bars' if prev in ('HUD_Core', 'Background2') else 'UNNAMED'
    if kind.startswith('screen quads, textured'):
        return 'flat.icons' if corners_on_grid(line) else 'UNNAMED'
    return 'UNNAMED'


def census(run):
    check, cap = os.path.join(run, 'check'), os.path.join(run, 'capture')
    rows, unnamed = [], 0
    reports = sorted((int(m.group(1)), n) for n in os.listdir(check) for m in [REPORT.match(n)] if m)
    if not reports:
        raise RuntimeError(f'{check}: no f<n>.png.report.txt (frame_check.ps1 -Run first)')
    for f, name in reports:
        gl = {}
        lines, flush = draw_lines(os.path.join(cap, f'frame_{f}.draws.txt'), gl)
        ranges = element_ranges(os.path.join(check, f'f{f}.png.elements.txt'))
        native = sum(r[1] - r[0] + 1 for r in ranges)
        with open(os.path.join(check, name), encoding='utf-8', errors='replace') as fh:
            for l in fh:
                m = re.match(r'^\s+replayed draw (\d+): (.*)$', l)
                if not m:
                    continue
                i = int(m.group(1))
                if i >= len(lines):
                    raise RuntimeError(f'{run} frame {f}: replayed draw {i} has no capture line ({len(lines)} draws)')
                hole = classify(i, m.group(2), lines[i], ranges, flush, gl.get(i))
                unnamed += hole == 'UNNAMED'
                what = m.group(2).split(', texture')[0] + (f'; gl from={gl[i]:08X}' if i in gl else '')
                rows.append((os.path.basename(run.rstrip('\\/')), f, i, hole, what, len(lines), native))
    return rows, unnamed


def main(argv):
    tsv = ''
    if '--tsv' in argv:
        k = argv.index('--tsv')
        tsv = argv[k + 1]
        del argv[k:k + 2]
    if not argv:
        print(__doc__)
        return 1
    allrows, unnamed = [], 0
    for run in argv:
        try:
            rows, u = census(run)
        except (OSError, RuntimeError) as e:
            print(f'holes_census: {e}', file=sys.stderr)
            return 1
        allrows += rows
        unnamed += u
        per = {}
        for r in rows:
            per.setdefault(r[3], set()).add(r[1])
        frames = len({r[1] for r in rows})
        print(f'{run}: {frames} frames with replayed draws; ' +
              '; '.join(f'{h} {sum(1 for r in rows if r[3] == h)} draws in {len(fs)} frames' for h, fs in sorted(per.items())))
        for r in rows:
            if r[3] == 'UNNAMED':
                print(f'  UNNAMED frame {r[1]} draw {r[2]}: {r[4]}')
    if tsv:
        with open(tsv, 'w', encoding='utf-8', newline='\n') as f:
            f.write('walk\tframe\tdraw\thole\tkind\tframe_draws\tnative_draws\n')
            for r in allrows:
                f.write('\t'.join(str(x) for x in r) + '\n')
    print(f'holes_census: {len(allrows)} replayed draws, {unnamed} unnamed')
    return 3 if unnamed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
