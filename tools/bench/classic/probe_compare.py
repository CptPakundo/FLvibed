"""probe_compare.py - the game's probe against the bench's (audit 326_ "HD DARKENING"). TEST-ONLY.

The game's capture writes frame_<n>.probe.txt with FLVIBED_CLASSICREF_PROBE (tools\\test\\mptest\\flmptest_classicref.h), the bench's
chain drawer the same lines with FLBENCH_PROBE (drawer8.cpp; both through d9probe.h): `d9chain`, `d9dev`, `d9 <where> k=v ...`
(every Direct3D 9 state at the first, the changes after) and `px <where> <rect> x0,y0,x1,y1 <hex per pixel>`.

  probe_compare.py <game probe> [<bench probe>] --px x,y[;x,y...]
      each pixel's value at every point of the game's frame (after each draw, at the write, after the cursor pass, before and
      after the Present), and the bench's after each draw; then the device lines of both and every Direct3D 9 state the two
      hold otherwise at the game's last draw and the bench's last command (render, sampler and stage states)
"""
import argparse


def parse(path):
    order, px, states, dev = [], {}, {}, []
    cur = {}
    for line in open(path, encoding='latin-1'):
        line = line.rstrip('\n')
        if line.startswith('d9chain') or line.startswith('d9dev'):
            dev.append(line)
        elif line.startswith('d9 '):
            parts = line.split(' ')
            where = parts[1]
            i = 2
            # a bench tag may hold spaces ("cmd7:draw 68"): the where runs to the first k=v
            while i < len(parts) and '=' not in parts[i]:
                where += ' ' + parts[i]
                i += 1
            for kv in parts[i:]:
                k, v = kv.split('=')
                cur[k] = v
            states[where] = dict(cur)
            if where not in order:
                order.append(where)
        elif line.startswith('px '):
            body = line[3:]
            # where, rect index, rect, values: the values are the last field, the rect the one before
            head, values = body.rsplit(' ', 1)
            head, rect = head.rsplit(' ', 1)
            where, _ = head.rsplit(' ', 1)
            if values == 'failed':
                continue
            x0, y0, x1, y1 = map(int, rect.split(','))
            vals = values.split(',')
            w = x1 - x0 + 1
            for n, v in enumerate(vals):
                x, y = x0 + n % w, y0 + n // w
                c = int(v, 16)
                px.setdefault(where, {})[(x, y)] = ((c >> 16) & 255, (c >> 8) & 255, c & 255)
            if where not in order:
                order.append(where)
    return order, px, states, dev


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('game')
    ap.add_argument('bench', nargs='?')
    ap.add_argument('--px', required=True)
    ap.add_argument('--draw', type=int, default=-1,
                    help='the states compared after this draw of the frame (0 = its first logged draw; default its last)')
    a = ap.parse_args()
    pts = [tuple(map(int, p.split(','))) for p in a.px.split(';') if p]
    files = [('game', a.game)] + ([('bench', a.bench)] if a.bench else [])
    parsed = {name: parse(p) for name, p in files}
    for name, (order, px, states, dev) in parsed.items():
        print('== %s' % name)
        for d in dev:
            print('  ' + d)
        for p in pts:
            seq, last = [], None
            for where in order:
                v = px.get(where, {}).get(p)
                if v is not None and v != last:
                    seq.append('%s %d,%d,%d' % (where, v[0], v[1], v[2]))
                    last = v
            print('  (%d,%d): %s' % (p[0], p[1], ' -> '.join(seq) if seq else 'not in a rectangle'))
    if a.bench:
        g, b = parsed['game'], parsed['bench']
        gl = [w for w in g[0] if w.startswith('draw') and w in g[2]]
        bl = [w for w in b[0] if w.startswith('cmd') and w in b[2]]
        if gl and bl and -len(min(gl, bl, key=len)) <= a.draw < len(min(gl, bl, key=len)):
            gw, bw = gl[a.draw], bl[a.draw]
            gs, bs = g[2][gw], b[2][bw]
            diff = sorted(k for k in set(gs) | set(bs) if gs.get(k) != bs.get(k))
            print('== Direct3D 9 states apart at the game\'s %s and the bench\'s %s: %d' % (gw, bw, len(diff)))
            for k in diff:
                print('  %s game %s bench %s' % (k, gs.get(k), bs.get(k)))


if __name__ == '__main__':
    main()
