"""The autopilot's planned against real times, per step kind per commit (audit 171_ idea 3; the maintainer, 17 Nov 2026:
every "time remaining" FLvibed computes stays near ground truth).

Reads research\\experience\\travel.tsv (the harness's Add-FLTravelRows: tests\\game\\route_eta.ps1 and every sweep's
navigation legs append one row per step). Prints per commit and step kind: n, mean / min / max error (real - planned,
+ = slower than planned), and the lane rides that ended early (disrupted by the game's word, or other). Rows from a
loaded machine are slower in every step: rows under --min-fps (default 0 = all) are left out; fps is printed.

Usage (OCR venv python, -I): tools\\research\\travel_report.py [--last N commits] [--min-fps F] [--file path]
"""
import csv
import os
import statistics
import sys

FL = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def num(v):
    try:
        return float(v)
    except (TypeError, ValueError):
        return None


def summarize(rows, min_fps=0.0):
    """{commit: {kind: dict(n, mean, lo, hi, fps)}} and {commit: {'disrupted': n, 'other': n}}; commits in first-seen order."""
    errs, early, fps, order = {}, {}, {}, []
    for r in rows:
        c = r.get('commit') or '?'
        f = num(r.get('fps'))
        if min_fps and (f is None or f < min_fps):
            continue
        if c not in order:
            order.append(c)
        if f is not None:
            fps.setdefault(c, []).append(f)
        if r.get('kind') == 'early-end':
            e = early.setdefault(c, {'disrupted': 0, 'other': 0})
            e['disrupted' if r.get('how') == 'disrupted' else 'other'] += 1
            continue
        e = num(r.get('err'))
        if e is not None:
            errs.setdefault(c, {}).setdefault(r.get('kind') or '?', []).append(e)
    out = {}
    for c in order:
        out[c] = {k: dict(n=len(v), mean=statistics.fmean(v), lo=min(v), hi=max(v)) for k, v in errs.get(c, {}).items()}
    return order, out, early, {c: statistics.fmean(v) for c, v in fps.items()}


def main(argv):
    path = os.path.join(FL, 'research', 'experience', 'travel.tsv')
    last, min_fps = 0, 0.0
    a = list(argv)
    while a:
        k = a.pop(0)
        if k == '--file':
            path = a.pop(0)
        elif k == '--last':
            last = int(a.pop(0))
        elif k == '--min-fps':
            min_fps = float(a.pop(0))
        else:
            print(__doc__)
            return 2
    if not os.path.isfile(path):
        print(f'travel report: no {path} yet (rows come from tests\\game\\route_eta.ps1 and the sweep\'s navigation legs)')
        return 0
    with open(path, encoding='utf-8-sig', errors='replace') as f:
        rows = list(csv.DictReader(f, delimiter='\t'))
    order, out, early, fps = summarize(rows, min_fps)
    if last:
        order = order[-last:]
    for c in order:
        e = early.get(c, {'disrupted': 0, 'other': 0})
        print(f'{c}  fps {fps.get(c, 0):.0f}  early ends: {e["disrupted"]} disrupted, {e["other"]} other')
        for k, s in sorted(out[c].items()):
            print(f'  {k:<9} n={s["n"]:<3} mean={s["mean"]:+.1f} min={s["lo"]:+.1f} max={s["hi"]:+.1f}')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
