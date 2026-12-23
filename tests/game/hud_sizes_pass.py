# The HUD sizes pass (the maintainer, docs\OWNER_WORDS.md 3 Dec 2026: "design the largest HUD size such that no overlaps will
# be permitted ... every time the HUD's design changes we do a pass on how Large, Normal and Small look for it"): the flight
# HUD drawn by `flbench core --insets` (the bench's one drawing path, the whole HUD as the game draws it) at Small / Normal /
# Large on every screen of docs\data\hud_sizes.tsv's `h2m` rows, in the base look and two houses (LI the bold, OR the
# conservative), over the rest and over the stress fight with the NeuroNet's block, a notice, the prompts and a speaker's head round it
# (tests\unit\fixtures\hud2core). Per cell, from core's own report:
#   share      the card, list and weapons outlines each with 10 u of glow round it, + the pad's reference box (190 x 100 u with
#              its glow), over the screen: the measure his 25 % answered (OW 1337-1338). Over the size's `share_pct` row: a
#              finding
#   crossings  two panels' outlines (the block's, the notice's, the prompts' and the head's boxes) over each other, a panel's over the
#              arch's, or one past the screen
#   ink        ink outside a panel's outline or under its inner line at one size and not at another (a house's ornaments stand
#              outside at every size: core --insets counts them with the words)
#   text      the smallest word drawn (the faces core's frame made) under the floor (floor_px)
#   drift      the largest share of a size and screen against its `h2m` row, past 0.3 points: said, not a finding (the row is
#              what the last pass measured: --write puts this pass's in their place)
# usage: python -I tests\game\hud_sizes_pass.py --out <new folder> [--install <game folder>] [--sizes S,N,L] [--screens WxH,..]
#        [--looks base,LI,OR] [--write] [--jobs 4]
# Writes sheet_<size>.png (the fight, the base look, every screen at one height), cells.tsv and each cell's folder (its picture
# and core's report). Exit 0 no finding, 4 a finding, 1 an error.
# (Until 9 Dec 2026 this pass composed the older panels with boxes of HUD 2's older parts;
# the file's rows after the `h2m` ones are that proposal's and nothing draws or reads them now.)
import argparse, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FIX = os.path.join(ROOT, 'tests', 'unit', 'fixtures', 'hud2core')
SIZES = {'S': (['small'], 'Small'), 'N': ([], 'Normal'), 'L': (['large'], 'Large')}  # (the models laid over the situation's)
SITS = {'rest': ['rest'], 'fight': ['fight', 'edges', 'comm']}
HEAD = '100=' + os.path.join(ROOT, 'docs', 'data', 'images', 'logo', 'icon-256.png')  # (the still that stands for the speaker's head)
ROUND = ('nn', 'notice', 'prompts', 'comm')
PANELS = re.compile(r'^  (card|list|weapons)\s+outline (-?\d+),(-?\d+)-(-?\d+),(-?\d+).*ink under the inner line (\d+) px, outside (\d+) px', re.M)


def die(msg):
    raise SystemExit('hud_sizes_pass: ' + msg)


def rows(path):
    out = []
    for n, line in enumerate(open(path, encoding='utf-8'), 1):
        f = line.rstrip('\r\n').split('\t')
        if f[0] in ('h2', 'h2m'):
            if len(f) < 5:
                die('%s:%d: five columns (row size screen key value)' % (path, n))
            out.append(f[:5])
    return out


def write(path, new):  # (the file's h2m rows as measured now, in their places; the rest of the file byte for byte)
    with open(path, encoding='utf-8', newline='') as f:
        lines = f.read().splitlines(keepends=True)
    for i, line in enumerate(lines):
        f = line.split('\t')
        if f[0] == 'h2m' and (f[1], f[2]) in new:
            lines[i] = new[(f[1], f[2])] + line[len(line.rstrip('\r\n')):]
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(''.join(lines))


def draw(a, size, sit, look, screens):
    d = os.path.join(a.out, '%s_%s_%s' % (size, sit, look))
    os.makedirs(d)
    models = '+'.join(os.path.join(FIX, m + '.txt') for m in SITS[sit] + SIZES[size][0])
    cmd = [a.bench, 'core', '--model', models, '--install', a.install, '--insets', '--out', d]
    if 'comm' in SITS[sit]:
        cmd += ['--picture', HEAD]
    if look != 'base':
        cmd += ['--house', look]
    for s in screens:
        cmd += ['--size', s]
    r = subprocess.run(cmd, capture_output=True, text=True, encoding='utf-8', errors='replace', creationflags=subprocess.CREATE_NO_WINDOW)
    if r.returncode:
        die('flbench core (exit %d) for %s: %s' % (r.returncode, d, (r.stderr or r.stdout).strip()[-600:]))
    cells = []
    parts = re.split(r'(?m)^== (\d+x\d+): .*$', open(os.path.join(d, 'core_report.txt'), encoding='utf-8', errors='replace').read())
    for screen, said in zip(parts[1::2], parts[2::2]):
        cells.append(judge(a, size, sit, look, screen, said, os.path.join(d, 'core_%s.png' % screen)))
    if [c['screen'] for c in cells] != screens:
        die('%s: core reported %s' % (d, ' '.join(c['screen'] for c in cells)))
    return cells


def judge(a, size, sit, look, screen, said, png):
    W, H = (int(v) for v in screen.split('x'))
    u = re.search(r'(?m)^insets \(u = ([\d.]+) px; the smallest word (\d+) px em, the smallest label ([\d.]+) px', said)
    if not u:
        die('%s: no insets in the report' % png)
    u, word, label = float(u.group(1)), int(u.group(2)), float(u.group(3))  # (the label: core's own rule, h2_elements.h SmallestPx)
    boxes, ink, find = {}, {}, []
    for m in PANELS.finditer(said):
        boxes[m.group(1)] = tuple(int(v) for v in m.groups()[1:5])
        ink[m.group(1)] = int(m.group(6)) + int(m.group(7))
    for p in ('card', 'list', 'weapons'):
        if p not in boxes:
            find.append('%s: no outline (left out at this size?)' % p)
    solid = dict(boxes)
    for p in ROUND if sit == 'fight' else []:  # (what stands round the panels in the stress fight: gone, the crossings checked nothing)
        m = re.search(r'(?m)^%s\s+shown\s+box (-?\d+),(-?\d+)-(-?\d+),(-?\d+)' % p, said)
        if m:
            solid[p] = tuple(int(v) for v in m.groups())
        else:
            find.append('%s: not shown' % p)
    names = sorted(solid)
    for i, n in enumerate(names):
        b = solid[n]
        if b[0] < 0 or b[1] < 0 or b[2] > W or b[3] > H:
            find.append('%s: past the screen (%s)' % (n, ','.join(map(str, b))))
        for o in names[i + 1:]:
            c = solid[o]
            if min(b[2], c[2]) > max(b[0], c[0]) and min(b[3], c[3]) > max(b[1], c[1]):
                find.append('%s and %s cross' % (n, o))
    arch = re.search(r'(?m)^arch\s+shown .* outline r ([\d.]+) c ([\d.]+),([\d.]+)', said)
    if arch:
        r, cx, cy = (float(v) for v in arch.groups())
        for n, b in boxes.items():  # (its two points at the corner by the arch, the corner cut off by 14 u)
            x, t = (b[2], -1) if (b[0] + b[2]) / 2 < cx else (b[0], 1)
            if min((px - cx) ** 2 + (py - cy) ** 2 for px, py in ((x, b[3] - 14 * u), (x + t * 14 * u, b[3]))) ** 0.5 < r - 1:
                find.append("%s: over the arch's outline" % n)
    else:
        find.append('no arch')
    g = 10 * u
    area = sum((b[2] - b[0] + 2 * g) * (b[3] - b[1] + 2 * g) for b in boxes.values()) + 210 * 120 * u * u
    share = 100 * area / (W * H)
    floor = float(a.h2['*']['floor_px'])
    if word < floor:  # (as drawn: the faces the frame made)
        find.append('the smallest word %d px, under the %g px floor' % (word, floor))
    limit = a.h2.get(size, {}).get('share_pct')
    if limit and share > float(limit):
        find.append('the panels cover %.1f %%, over the %s %% of %s' % (share, limit, SIZES[size][1]))
    gave = '; '.join('%s %s' % (m.group(1), m.group(2)) for m in re.finditer(r'(?m)^(\w+)\s+shown .*\(gave way: (.*)\)\s*$', said))
    return dict(size=size, sit=sit, look=look, screen=screen, u=u, share=share, label=label, floor=label <= floor, gave=gave, ink=ink, find=find, png=png)


def sheet(a, size, cells):
    h, pad, cap = 460, 10, 30
    font = ImageFont.truetype(r'C:\Windows\Fonts\segoeui.ttf', 18)
    tiles = []
    for c in cells:
        im = Image.open(c['png']).convert('RGB')
        tiles.append((c, im.resize((round(im.width * h / im.height), h), Image.LANCZOS)))
    width, x, y, at = 2500, pad, pad, []
    for c, im in tiles:
        if x + im.width + pad > width:
            x, y = pad, y + h + cap + pad
        at.append((x, y))
        x += im.width + pad
    s = Image.new('RGB', (width, y + h + cap + pad), (26, 29, 34))
    d = ImageDraw.Draw(s)
    for (c, im), (x, y) in zip(tiles, at):
        d.text((x, y), '%s %s  %.1f %%  text %.1f px%s' % (c['screen'], SIZES[size][1], c['share'], c['label'], '  FINDING' if c['find'] else ''),
               font=font, fill=(255, 150, 130) if c['find'] else (230, 230, 230))
        s.paste(im, (x, y + cap))
    s.save(os.path.join(a.out, 'sheet_%s.png' % size))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', required=True)
    ap.add_argument('--install', default=os.path.join(ROOT, 'Install', 'Freelancer HD Edition'))
    ap.add_argument('--data', default=os.path.join(ROOT, 'docs', 'data', 'hud_sizes.tsv'))
    ap.add_argument('--bench', default=os.path.join(ROOT, 'build', 'bench', 'flbench.exe'))
    ap.add_argument('--sizes', default='S,N,L')
    ap.add_argument('--screens', default='')
    ap.add_argument('--looks', default='base,LI,OR')
    ap.add_argument('--write', action='store_true')
    ap.add_argument('--jobs', type=int, default=4)
    a = ap.parse_args()
    if os.path.exists(a.out) and os.listdir(a.out):
        die('%s holds files: a new folder' % a.out)
    os.makedirs(a.out, exist_ok=True)
    data = rows(a.data)
    a.h2, was = {}, {}
    for row, size, screen, key, value in data:
        if row == 'h2':
            a.h2.setdefault(size, {})[key] = value
        else:
            was[(size, screen)] = float(value)
    if 'floor_px' not in a.h2.get('*', {}):
        die('%s: no h2 floor_px row' % a.data)
    screens = a.screens.split(',') if a.screens else list(dict.fromkeys(s for _, s in was))
    sizes = a.sizes.split(',')
    if not screens or any(s not in SIZES for s in sizes):
        die('--sizes of S, N, L, and at least one screen')
    jobs = [(s, sit, look) for s in sizes for sit in ('rest', 'fight') for look in a.looks.split(',')]
    with ThreadPoolExecutor(max(1, a.jobs)) as ex:
        cells = [c for got in ex.map(lambda j: draw(a, *j, screens), jobs) for c in got]
    for c in cells:
        for p, px in c['ink'].items():
            if px and any(o['ink'].get(p) == 0 for o in cells if (o['sit'], o['look']) == (c['sit'], c['look'])):
                c['find'].append('%s: %d px of ink outside its outline or under its inner line, none at another size' % (p, px))
    with open(os.path.join(a.out, 'cells.tsv'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('size\tscreen\tsituation\tlook\tshare_pct\tu\tat_floor\tgave_way\tfindings\n')
        for c in cells:
            f.write('%s\t%s\t%s\t%s\t%.1f\t%.3f\t%d\t%s\t%s\n' % (c['size'], c['screen'], c['sit'], c['look'], c['share'], c['u'], c['floor'], c['gave'], '; '.join(c['find'])))
    bad = [c for c in cells if c['find']]
    for c in bad:
        print('FINDING %s %s %s %s: %s' % (SIZES[c['size']][1], c['screen'], c['sit'], c['look'], '; '.join(c['find'])))
    new = {}
    for s in sizes:
        sheet(a, s, [c for c in cells if c['size'] == s and c['sit'] == 'fight' and c['look'] == a.looks.split(',')[0]])
        for scr in screens:
            here = [c for c in cells if c['size'] == s and c['screen'] == scr]
            most = max(c['share'] for c in here)
            gave = sorted({c['gave'] for c in here if c['gave']})
            new[(s, scr)] = 'h2m\t%s\t%s\tpanels_pct\t%.1f\tthe smallest word %.1f px%s%s' % (
                s, scr, most, here[0]['label'], ' (the floor)' if here[0]['floor'] else '', '; gave way: ' + ' | '.join(gave) if gave else '')
            if (s, scr) in was and abs(most - was[(s, scr)]) > 0.3:
                print('drift %s %s: the panels cover %.1f %%, %.1f at the last pass (u %.3f)' % (SIZES[s][1], scr, most, was[(s, scr)], here[0]['u']))
    if a.write:
        write(a.data, new)
    print('%d cells (%d screens, %s, looks %s, rest and the stress fight): %s; %s' % (
        len(cells), len(screens), ' '.join(SIZES[s][1] for s in sizes), a.looks, '%d with a finding' % len(bad) if bad else 'no finding', os.path.join(a.out, 'sheet_*.png')))
    return 4 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
