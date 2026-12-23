"""The reticle's facts in a fight, judged against what the game did (bench E3, audit 338_; the cases of audit 311_).

Input: `hud2 reticle trace` (modules/hud/src/hud2.cpp ReticleTraceLine: one tab-separated line a frame; its `hits` column
"band:loss:points:reported:side" per fall). The truth comes from the game's own rules, not from the facts' code
(311_, from Server.dll's Ship::tick_zone_damage and EqObj::munition_hit):
  - a standing shield takes a whole round: every fall of the hull under a standing shield is the zone's (a drain);
  - the zone lays its damage at once when over 1 % of the ship's hit points: its hull steps are equal, of one size
    (`--step` the band, as a fraction of the hull: 311_ measured 0.0170-0.0173 on this ship in Li01's badlands);
  - every fall of the shield is a hit (the zone never touches the shield).
Verdict (exit): 0 GREEN; 4 RED: a shield fall read as a drain, or a zone step under a standing shield read as a hit (the
fault 601daa49 fixed, B4's `drainhit` timeline), or (noshield) a shield read while none is mounted; 6 CANNOT JUDGE: the
case's ground never came (no zone step, or for drainhit no shield hit). Named, not failed: 311_'s residuals, a zone step
with the shield down read as a hit (an untied report in its window) and a hull hit read as a drain (the 10 Hz shield-up
read just after a collapse, or a report another fall tied).

  reticle_judge.py <reticle.tsv> [--case drainhit|noshield] [--step 0.0165,0.0180]
"""
import argparse
import sys


def read(path):
    rows = []
    with open(path, encoding="latin-1") as f:
        head = f.readline().rstrip("\n").split("\t")
        for line in f:
            c = line.rstrip("\n").split("\t")
            if len(c) < len(head):
                c += [""] * (len(head) - len(c))
            rows.append(dict(zip(head, c)))
    return head, rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("trace")
    ap.add_argument("--case", default="drainhit", choices=["drainhit", "noshield"])
    ap.add_argument("--step", default="0.0165,0.0180")
    a = ap.parse_args()
    lo, hi = (float(x) for x in a.step.split(","))
    head, rows = read(a.trace)
    hitcol = next((h for h in head if h.startswith("hits")), None)
    if not hitcol:
        print("cannot judge: no hits column in " + a.trace)
        return 6
    flying = [r for r in rows if r.get("flying") == "1"]
    n = {"frames": len(rows), "flying": len(flying), "reports": 0}
    cells = {k: 0 for k in ("shield_hit", "shield_drain", "step_up_drain", "step_up_hit", "step_down_drain", "step_down_hit",
                            "other_up_drain", "other_up_hit", "other_down_hit", "other_down_drain")}
    red, shields_read = [], 0
    for i, r in enumerate(rows):
        try:
            n["reports"] += int(r.get("reports") or 0)
        except ValueError:
            pass
        if r.get("flying") != "1":
            continue
        try:
            shield, smax = float(r["shield"]), float(r["shield_max"])
        except (KeyError, ValueError):
            shield, smax = -1.0, 0.0
        if smax > 0 or shield > 0:
            shields_read += 1
        up = r.get("up") == "1" and shield > 0.0
        for h in (r.get(hitcol) or "").split():
            p = h.split(":")
            if len(p) < 4:
                continue
            band, loss, reported = p[0], float(p[1]), p[3] == "1"
            if band == "shield":
                cells["shield_hit" if reported else "shield_drain"] += 1
                if not reported:
                    red.append("frame %d (t %s): a shield fall of %.5f read as a drain" % (i + 1, r.get("t"), loss))
                continue
            step = lo <= loss <= hi
            kind = ("step_" if step else "other_") + ("up_" if up else "down_") + ("hit" if reported else "drain")
            cells[kind] += 1
            if step and up and reported:
                red.append("frame %d (t %s): the zone's step of %.5f under a standing shield read as a hit" % (i + 1, r.get("t"), loss))
    if a.case == "noshield" and shields_read:
        red.append("%d flying frames read a shield, none is mounted" % shields_read)
    steps = sum(v for k, v in cells.items() if k.startswith("step_"))
    print("frames %(frames)d, flying %(flying)d, hit reports %(reports)d" % n)
    print("shield falls: %d hits, %d drains" % (cells["shield_hit"], cells["shield_drain"]))
    print("hull falls of the zone's step size (%.4f..%.4f): standing shield %d drains / %d hits; shield down %d drains / %d hits"
          % (lo, hi, cells["step_up_drain"], cells["step_up_hit"], cells["step_down_drain"], cells["step_down_hit"]))
    print("other hull falls: standing shield %d drains / %d hits; shield down %d hits / %d drains"
          % (cells["other_up_drain"], cells["other_up_hit"], cells["other_down_hit"], cells["other_down_drain"]))
    if cells["step_down_hit"] or cells["other_down_drain"] or cells["other_up_drain"]:
        print("named residuals (audit 311_): zone steps with the shield down read as hits %d; hull hits read as drains %d"
              % (cells["step_down_hit"], cells["other_down_drain"] + cells["other_up_drain"]))
    for line in red[:20]:
        print("RED " + line)
    if red:
        print("reticle judge: RED (%d)" % len(red))
        return 4
    if not steps or (a.case == "drainhit" and not cells["shield_hit"]):
        print("reticle judge: CANNOT JUDGE (%s)" % ("no zone step" if not steps else "no shield hit"))
        return 6
    print("reticle judge: GREEN")
    return 0


if __name__ == "__main__":
    sys.exit(main())
