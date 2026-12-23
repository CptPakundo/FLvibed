"""How hard a backdrop each of HUD 2's places stands on, measured on flight frames already on disk (audit 164 bundle 14
idea 3; GitHub 86). Report only: nothing in the DLL reads it and nothing gates on it.

The question: is the bottom centre (the player's own ship and its engine glow, where issue 86 asks for the stats) a
brighter, busier backdrop than the places HUD 2 draws its text on today? If it is, text there needs a plate.

Per frame and place, on the frame's luma (Rec. 709, 0..1) after scaling to 1280 x 720 (one edge scale for every
source):
  mean     the place's mean brightness
  spread   the standard deviation of its brightness
  p90      the brightness 90 % of its pixels stay under (bright spots: what a text's contrast has to beat)
  edges    the share of its pixels whose Sobel gradient is over kEdge (busyness: stars, hull panels, debris)
Then per scene kind (from a labels file) and place: the mean over the frames, and the bottom centre's ratio to each place.

Places (fractions of W and H at 16:9; the Standard preset's numbers, docs/data/UI_SPEC.json hud2_presets, are in units of H
with the screen 1.778 H wide, converted here): see PLACES. The classic HUD in the 2020 playthrough covers the bottom
corners (its own panels), so the ship and loadout corners are not measured from those frames (said in the report).

Commands:
  sample <video>... --out <dir> [--every <s>] [--workers <n>]   frames every <s> seconds (video only, never audio),
        scaled to 1280 x 720, kept only when the classic flight HUD's shield / hull bar shows (classic_flight)
  sheet <dir> [--per 24] [--names <file>]                       contact sheets of the kept frames, for labelling by eye
  measure <dir> --labels <tsv> [--out <tsv>]                    the numbers (labels: name<TAB>kind; kind 'skip' drops)
  --selftest                                                    checks the measures on drawn test images
Python: research\\tools\\ocr\\.venv\\Scripts\\python.exe -I (numpy, Pillow).
"""
import argparse
import concurrent.futures
import os
import subprocess
import sys

import numpy as np
from PIL import Image

W, H = 1280, 720
kEdge = 0.10  # Sobel magnitude (luma 0..1, 1/8-normalised kernel) over which a pixel counts as an edge

# name: (x0, x1 as fractions of W; y0, y1 as fractions of H; what). A ring place is (cx, cy, r0, r1) in H units.
_SW = 1.0 / 1.7778  # one H unit in W fractions at 16:9
PLACES = {
    'bottom_centre': ('rect', 0.40, 0.60, 0.63, 0.92, "issue 86's band (bundle 14 idea 3): the ship and its engine glow"),
    'ring': ('ring', 0.5, 0.5, 0.07, 0.13, 'the data ring round the crosshair, r 0.1 H (+-0.03)'),
    'nav': ('rect', 0.09, 0.469 * _SW, 0.05, 0.35, 'the nav text, top left (x from 0.09 W: the classic comm portrait)'),
    'card': ('rect', 1.329 * _SW, 1.689 * _SW, 0.07, 0.17, 'the target card, top right (y from 0.07: the classic icons)'),
    'context_left': ('rect', 0.22, 0.36, 0.893, 0.937, 'the left context lane, y 0.915 H, pill 0.044 H'),
    'context_right': ('rect', 0.62, 0.76, 0.893, 0.937, 'the right context lane'),
}
CORNERS = {
    'ship_corner': ('rect', 0.089 * _SW, 0.389 * _SW, 0.83, 0.95, 'the ship panel, bottom left'),
    'loadout_corner': ('rect', 1.329 * _SW, 1.689 * _SW, 0.82, 0.95, 'the loadout panel, bottom right'),
}


def luma(rgb):
    a = rgb.astype(np.float32) / 255.0
    return 0.2126 * a[..., 0] + 0.7152 * a[..., 1] + 0.0722 * a[..., 2]


def sobel(y):
    p = np.pad(y, 1, mode='edge')
    gx = (p[:-2, 2:] + 2 * p[1:-1, 2:] + p[2:, 2:] - p[:-2, :-2] - 2 * p[1:-1, :-2] - p[2:, :-2]) / 8.0
    gy = (p[2:, :-2] + 2 * p[2:, 1:-1] + p[2:, 2:] - p[:-2, :-2] - 2 * p[:-2, 1:-1] - p[:-2, 2:]) / 8.0
    return np.hypot(gx, gy)


def place_mask(place, w, h):
    kind = place[0]
    if kind == 'rect':
        _, x0, x1, y0, y1 = place[:5]
        m = np.zeros((h, w), bool)
        m[int(round(y0 * h)):int(round(y1 * h)), int(round(x0 * w)):int(round(x1 * w))] = True
        return m
    _, cx, cy, r0, r1 = place[:5]
    yy, xx = np.mgrid[0:h, 0:w]
    d = np.hypot(xx + 0.5 - cx * w, yy + 0.5 - cy * h) / h
    return (d >= r0) & (d <= r1)


def measure_luma(y, places):
    h, w = y.shape
    g = sobel(y)
    out = {}
    for name, pl in places.items():
        m = place_mask(pl, w, h)
        v = y[m]
        out[name] = {'mean': float(v.mean()), 'spread': float(v.std()), 'p90': float(np.percentile(v, 90)),
                     'edges': float((g[m] > kEdge).mean())}
    return out


def load(path):
    im = Image.open(path).convert('RGB')
    if im.size != (W, H):
        im = im.resize((W, H), Image.BILINEAR)
    return np.asarray(im)


def classic_flight(rgb):
    """The classic flight HUD (2020 HDE playthrough) draws its shield / hull bar at the bottom centre: rows of blue over
    red blocks, x 0.44-0.57 W, y 0.955-0.995 H. A frame without both colours there is not classic flight (docked, a
    menu, the map, a cutscene)."""
    h, w = rgb.shape[:2]
    s = rgb[int(0.955 * h):int(0.995 * h), int(0.44 * w):int(0.57 * w)].astype(int)
    r, g, b = s[..., 0], s[..., 1], s[..., 2]
    red = ((r > 90) & (r > 2 * g) & (r > 1.8 * b)).mean()  # the hull blocks, about (115, 40, 50)
    blue = ((b > 130) & (b > 2 * r) & (b > 2 * g)).mean()  # the shield blocks, about (60, 58, 180)
    return red > 0.04 and blue > 0.04


def ffprobe_duration(video):
    out = subprocess.run(['ffprobe', '-v', 'error', '-show_entries', 'format=duration', '-of', 'csv=p=0', video],
                         capture_output=True, text=True, check=True).stdout
    return float(out.strip())


def grab(video, t, dest):
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-an', '-ss', f'{t:.2f}', '-i', video, '-frames:v', '1', '-vf',
                    f'scale={W}:{H}', dest], check=True, capture_output=True)
    keep = classic_flight(load(dest))
    if not keep:
        os.remove(dest)
    return keep


def cmd_sample(a):
    os.makedirs(a.out, exist_ok=True)
    jobs = []
    for v in a.video:
        stem = os.path.splitext(os.path.basename(v))[0]
        d = ffprobe_duration(v)
        t = a.every / 2
        while t < d - 1:
            jobs.append((v, t, os.path.join(a.out, f'{stem}_{int(t):05d}.png')))
            t += a.every
    kept = 0
    with concurrent.futures.ThreadPoolExecutor(a.workers) as ex:
        for k in ex.map(lambda j: grab(*j), jobs):
            kept += k
    print(f'{kept} of {len(jobs)} frames kept (classic flight HUD) in {a.out}')


def cmd_sheet(a):
    names = sorted(f for f in os.listdir(a.dir) if f.endswith('.png'))
    if a.names:
        want = set(open(a.names, encoding='utf-8').read().split())
        names = [n for n in names if os.path.splitext(n)[0] in want]
    tw, th, cols = 320, 180, 6
    from PIL import ImageDraw
    for s in range(0, len(names), a.per):
        part = names[s:s + a.per]
        rows = (len(part) + cols - 1) // cols
        sheet = Image.new('RGB', (cols * tw, rows * (th + 14)), (40, 40, 40))
        dr = ImageDraw.Draw(sheet)
        for i, n in enumerate(part):
            im = Image.open(os.path.join(a.dir, n)).convert('RGB').resize((tw, th))
            x, y = (i % cols) * tw, (i // cols) * (th + 14)
            sheet.paste(im, (x, y + 14))
            dr.text((x + 2, y), f'{s + i}: {os.path.splitext(n)[0]}', fill=(255, 255, 0))
        p = os.path.join(a.dir, '..', f'sheet_{s // a.per:02d}.jpg')
        sheet.save(p, quality=80)
        print(p)


METRICS = ('mean', 'spread', 'p90', 'edges')


def cmd_measure(a):
    labels = {}
    for line in open(a.labels, encoding='utf-8'):
        line = line.strip()
        if line and not line.startswith('#'):
            n, k = line.split('\t')[:2]
            labels[n] = k
    places = dict(PLACES)
    if a.corners:
        places.update(CORNERS)
    rows = []
    for n, k in sorted(labels.items()):
        if k == 'skip':
            continue
        p = os.path.join(a.dir, n + '.png')
        rows.append((n, k, measure_luma(luma(load(p)), places)))
    out = open(a.out, 'w', encoding='utf-8', newline='\n') if a.out else sys.stdout
    out.write('frame\tkind\tplace\t' + '\t'.join(METRICS) + '\n')
    for n, k, r in rows:
        for pl, m in r.items():
            out.write(f'{n}\t{k}\t{pl}\t' + '\t'.join(f'{m[x]:.4f}' for x in METRICS) + '\n')
    if a.out:
        out.close()
    kinds = sorted({k for _, k, _ in rows}) + ['all']
    print(f'{len(rows)} frames; places: ' + ', '.join(places))
    print('kind\tframes\tplace\t' + '\t'.join(METRICS) + '\tworse than the bottom centre (frames, by mean / p90 / edges)')
    for k in kinds:
        sel = [r for _, kk, r in rows if k == 'all' or kk == k]
        if not sel:
            continue
        for pl in places:
            avg = {x: np.mean([r[pl][x] for r in sel]) for x in METRICS}
            if pl == 'bottom_centre':
                note = ''
            else:
                # how often this place is the harder backdrop in the same frame
                worse = [sum(r[pl][x] > r['bottom_centre'][x] for r in sel) for x in ('mean', 'p90', 'edges')]
                note = ' / '.join(f'{w}' for w in worse)
            print(f'{k}\t{len(sel)}\t{pl}\t' + '\t'.join(f'{avg[x]:.3f}' for x in METRICS) + f'\t{note}')


def selftest():
    # a flat grey frame: mean = the grey, no spread, no edges
    y = np.full((H, W), 0.25, np.float32)
    r = measure_luma(y, PLACES)
    assert all(abs(m['mean'] - 0.25) < 1e-6 and m['spread'] < 1e-6 and m['edges'] == 0 for m in r.values()), r
    # a bright disc in the bottom centre: that place is brighter, and busier at its rim, than the ring
    yy, xx = np.mgrid[0:H, 0:W]
    y2 = y.copy()
    y2[np.hypot(xx - 0.5 * W, yy - 0.78 * H) < 0.08 * H] = 0.95
    r = measure_luma(y2, PLACES)
    assert r['bottom_centre']['mean'] > r['ring']['mean'] + 0.05, r
    assert r['bottom_centre']['edges'] > 0 and r['ring']['edges'] == 0, r
    assert abs(r['bottom_centre']['p90'] - 0.95) < 1e-6, r
    # stripes two pixels wide: every pixel an edge
    y3 = ((xx // 2) % 2).astype(np.float32)
    assert measure_luma(y3, {'ring': PLACES['ring']})['ring']['edges'] > 0.99
    # the place masks: the ring is an annulus round the centre, the band where bundle 14 put it
    m = place_mask(PLACES['ring'], W, H)
    assert not m[H // 2, W // 2] and m[H // 2, W // 2 + int(0.1 * H)]
    m = place_mask(PLACES['bottom_centre'], W, H)
    assert m.sum() == (round(0.92 * H) - round(0.63 * H)) * (round(0.60 * W) - round(0.40 * W))
    # the classic flight test: blue over red blocks at the bottom centre
    rgb = np.zeros((H, W, 3), np.uint8)
    assert not classic_flight(rgb)
    rgb[int(0.96 * H):int(0.975 * H), int(0.45 * W):int(0.56 * W)] = (60, 58, 180)
    assert not classic_flight(rgb)  # blue alone
    rgb[int(0.975 * H):int(0.99 * H), int(0.45 * W):int(0.56 * W)] = (115, 40, 50)
    assert classic_flight(rgb)
    print('backdrop selftest: OK')


def main():
    if '--selftest' in sys.argv:
        selftest()
        return
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    sub = ap.add_subparsers(dest='cmd', required=True)
    s = sub.add_parser('sample')
    s.add_argument('video', nargs='+')
    s.add_argument('--out', required=True)
    s.add_argument('--every', type=float, default=45.0)
    s.add_argument('--workers', type=int, default=3)
    s = sub.add_parser('sheet')
    s.add_argument('dir')
    s.add_argument('--per', type=int, default=24)
    s.add_argument('--names')
    s = sub.add_parser('measure')
    s.add_argument('dir')
    s.add_argument('--labels', required=True)
    s.add_argument('--out')
    s.add_argument('--corners', action='store_true', help='also the bottom corners (frames whose corners are scene)')
    a = ap.parse_args()
    {'sample': cmd_sample, 'sheet': cmd_sheet, 'measure': cmd_measure}[a.cmd](a)


if __name__ == '__main__':
    main()
