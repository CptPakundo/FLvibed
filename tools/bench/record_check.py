"""The game's recorded frames (`hud2 bench record`, modules/hud/src/hud2_record.h; tests/game/bench_record.ps1) checked.

  record_check.py check <dir>          every record in <dir> whole and tied to its list; its over pass against the kit
                                       dumps taken with the recorder on and off (<state>_on.txt, <state>_off.txt)
  record_check.py compare <dirA> <dirB> the records of two game starts: per state whether the lists are equal, and which
                                       record members differ (the start-to-start noise, by name and count)
  record_check.py clocks <dir>         the recorder's session clocks (bench_record.ps1's commands.tsv) beside each
                                       case's first record: ages, tick phases, form gaps, frames (always 0 but no log)

check exits 1 on a record that is not whole (unreadable, not flstate/0, no list beside it, the list's hash or its
inputs' fingerprint not the record's, Update not a live frame, Render not drawn, fewer than six layer prints) and on a
record whose over pass is in neither dump; a frame found in one dump only is reported (a state whose draw moves from
frame to frame, as some sims' fades do), not failed. compare always exits 0: it names, it does not judge.
Run with the project's Python: research\\tools\\ocr\\.venv\\Scripts\\python.exe -I tools\\bench\\record_check.py ...
"""
import collections
import glob
import json
import os
import re
import sys

MARKER = "flbench" + "-" + "private"
LIVE = 2  # hud2::Phase::Live


def fnv64(data):
    # the project's FNV-1a 64 (core/game/fontraster.cpp Fnv, `hud2 kitdump`): its offset basis is the decimal
    # 1469598103934665603 = 0x14650FB0739D0383, one digit short of the standard 14695981039346656037; kept, the
    # fingerprints written since B1 use it
    h = 0x14650FB0739D0383
    for b in data:
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return "%016x" % h


def dump_passes(path):
    """The passes of a `hud2 kitdump` text: each a tuple of six (count, hash)."""
    out = []
    if not os.path.exists(path):
        return None
    with open(path, encoding="ascii", errors="replace") as f:
        for line in f:
            if line.startswith("pass "):
                layers = re.findall(r"\| L\d n=(\d+) tex=\S+ h=([0-9a-f]{16})", line)
                out.append(tuple((int(n), h) for n, h in layers))
    return out


def check(folder):
    problems, notes = [], []
    records = sorted(glob.glob(os.path.join(folder, "*.flstate.json")))
    both = one = 0
    dumps = {}
    for path in records:
        name = os.path.basename(path)
        try:
            with open(path, "rb") as f:
                raw = f.read()
            rec = json.loads(raw.decode("utf-8"))
        except Exception as e:  # noqa: BLE001 (any failure to read is the finding)
            problems.append(f"{name}: unreadable ({e})")
            continue
        if rec.get("schema") != "flstate/0" or rec.get("privacy") != MARKER:
            problems.append(f"{name}: not a private flstate/0 record")
            continue
        ref = rec["list"]
        list_path = os.path.join(folder, ref["file"])
        if not os.path.exists(list_path):
            problems.append(f"{name}: its list {ref['file']} is missing")
            continue
        with open(list_path, "rb") as f:
            list_raw = f.read()
        if fnv64(list_raw) != ref["hash"]:
            problems.append(f"{name}: the list's hash {fnv64(list_raw)} is not the record's {ref['hash']}")
        lst = json.loads(list_raw.decode("utf-8"))
        r = lst.get("record", {})
        if r.get("file") != name or r.get("inputs") != ref["inputs"]:
            problems.append(f"{name}: the list's record {r} does not name this record and its inputs {ref['inputs']}")
        if lst.get("schema") != "fldl/0" or lst.get("privacy") != MARKER:
            problems.append(f"{name}: the list is not a private fldl/0 list")
        if rec["update"]["phase"] != LIVE or not rec["render"]["drawn"]:
            problems.append(f"{name}: not a live frame drawn (phase {rec['update']['phase']}, drawn {rec['render']['drawn']})")
        drawn = sum(p["count"] for p in ref["over"]) if len(ref["over"]) == 6 else -1
        if drawn < 0 or (drawn > 0 and not ref["sets"]):
            problems.append(f"{name}: {len(ref['over'])} over layer prints, {len(ref['sets'])} font sets")
            continue
        if drawn == 0:
            notes.append(f"{name}: HUD 2's over pass is empty (nothing drawn in this state)")
        if [p["count"] for p in ref["over"]] != [len(l["v"]) // 5 for l in lst["passes"]["over"]["layers"]]:
            notes.append(f"{name}: the list's layer sizes are not the prints' counts (a layer without a texture is not listed)")
        over = tuple((p["count"], p["hash"]) for p in ref["over"])
        state = rec["state"]
        if state not in dumps:
            dumps[state] = (dump_passes(os.path.join(folder, state + "_on.txt")), dump_passes(os.path.join(folder, state + "_off.txt")))
        on, off = dumps[state]
        in_on = on is not None and over in on
        in_off = off is not None and over in off
        if in_on and in_off:
            both += 1
        elif in_on or in_off:
            one += 1
            notes.append(f"{name}: its over pass is in the {'on' if in_on else 'off'} dump only (the state moves between frames?)")
        elif on is None and off is None:
            notes.append(f"{name}: no kit dumps beside it")
        else:
            problems.append(f"{name}: its over pass is in neither kit dump (the recorder's copy is not what was drawn)")
    # what was drawn with the recorder on against off: the distinct passes of each state's two dumps
    same_sets = 0
    for state, (on, off) in sorted(dumps.items()):
        if on is None or off is None:
            continue
        if set(on) == set(off):
            same_sets += 1
        else:
            notes.append(f"{state}: the passes drawn with the recorder on differ from those drawn with it off "
                         f"({len(set(on) - set(off))} on only, {len(set(off) - set(on))} off only)")
    for n in notes:
        print("NOTE", n)
    for p in problems:
        print("FAIL", p)
    print(f"RESULT {len(records)} records, {both} in both dumps, {one} in one, {len(problems)} failures; "
          f"{same_sets} of {len(dumps)} states drew the same passes with the recorder on and off")
    return 1 if problems or not records else 0


def leaves(x, path, out):
    if isinstance(x, dict):
        for k, v in x.items():
            leaves(v, f"{path}.{k}", out)
    elif isinstance(x, list):
        for i, v in enumerate(x):
            leaves(v, f"{path}[{i}]", out)
        out[path + ".len"] = len(x)
    else:
        out[path] = x


def list_diff(pa, pb):
    """How two lists of one state differ: vertex counts per layer, else the largest move and the colours that differ."""
    la, lb = (json.load(open(p, encoding="utf-8")) for p in (pa, pb))
    counts, moved, colours, uvs = [], 0.0, 0, 0
    for pas in ("under", "over"):
        for x, y in zip(la["passes"][pas]["layers"], lb["passes"][pas]["layers"]):
            va, vb = x["v"], y["v"]
            if len(va) != len(vb):
                counts.append(f"{pas}.{x['name']} {len(va) // 5}/{len(vb) // 5}")
                continue
            for i in range(0, len(va), 5):
                moved = max(moved, abs(va[i] - vb[i]), abs(va[i + 1] - vb[i + 1]))
                colours += va[i + 2] != vb[i + 2]
                uvs += va[i + 3] != vb[i + 3] or va[i + 4] != vb[i + 4]
    if counts:
        return "vertex counts " + ", ".join(counts)
    return f"max move {moved:.4g} px, {colours} colours, {uvs} uv differ"


def compare(a, b):
    tally = collections.Counter()
    states = []
    for pa in sorted(glob.glob(os.path.join(a, "*.flstate.json"))):
        pb = os.path.join(b, os.path.basename(pa))
        if not os.path.exists(pb):
            continue
        ra, rb = (json.load(open(p, encoding="utf-8")) for p in (pa, pb))
        la, lb = {}, {}
        leaves(ra, "", la)
        leaves(rb, "", lb)
        differ = sorted(re.sub(r"\[\d+\]", "[]", k) for k in set(la) | set(lb) if la.get(k) != lb.get(k))
        for k in set(differ):
            tally[k] += 1
        same_list = ra["list"]["over"] == rb["list"]["over"] and ra["list"]["under"] == rb["list"]["under"]
        how = "" if same_list else list_diff(os.path.join(a, ra["list"]["file"]), os.path.join(b, rb["list"]["file"]))
        states.append((os.path.basename(pa), same_list, len(set(differ)), how))
    for name, same, n, how in states:
        print(f"{name}: lists {'EQUAL' if same else 'DIFFER (' + how + ')'}, {n} record members differ")
    print("record members that differ (in how many records):")
    for k, n in tally.most_common():
        print(f"  {n:4d} {k}")
    print(f"RESULT {len(states)} records compared, {sum(1 for s in states if s[1])} with equal lists")
    return 0


def clocks(folder):
    """The recorder's session clocks of one size folder (bench U12e): its commands.tsv (bench_record.ps1's clock log: each
    command's performance-counter seconds and system tick at its sending and its answer, the controller's frame where the
    answer names one) with each case's first record (update.tape.tick_ms64, frame_in.dt, frame_in.subs.frame, the eases' at,
    the loadout panel's held height). Prints per case: its `hud2 sim` answered (s into the session), the record's age from it
    (ms, by the tick: 1/64 s steps), the record's tick phase (its tick less the eases' last step, ms), dt, the frames since the
    last record and the loadout height; per form change the time from the change to the first case's `hud2 sim` (ms, by the
    performance counter) and the frames in it (at the frame rate the `state` answers around it give); the live ship before
    the first case. Exit 1 with no commands.tsv (a recording made before the log)."""
    log = os.path.join(folder, "commands.tsv")
    if not os.path.isfile(log):
        print(f"no {log} (recorded before bench_record.ps1 logged its clocks)")
        return 1
    rows = []
    with open(log, encoding="utf-8-sig") as f:
        head = f.readline().rstrip("\n").split("\t")
        for line in f:
            p = line.rstrip("\n").split("\t")
            if len(p) == len(head):
                r = dict(zip(head, p))
                for k in ("qpc_sent_s", "qpc_answered_s"):
                    r[k] = float(r[k])
                for k in ("tick_sent_ms", "tick_answered_ms"):
                    r[k] = int(r[k])
                rows.append(r)
    if not rows:
        print(f"{log}: no command")
        return 1
    t0 = rows[0]["qpc_sent_s"]
    frames = [(r["qpc_answered_s"], int(r["frame"])) for r in rows if r["frame"].isdigit()]  # (the controller's; v<n>@<ms> the virtual clock's)

    def rate_at(q):  # frames per second around q from the `state` answers either side
        before = [x for x in frames if x[0] <= q]
        after = [x for x in frames if x[0] > q]
        if before and after and after[0][0] > before[-1][0]:
            return (after[0][1] - before[-1][1]) / (after[0][0] - before[-1][0])
        return float("nan")

    sims = [r for r in rows if r["command"].startswith("hud2 sim ") and r["command"] not in ("hud2 sim list", "hud2 sim off")]
    print(f"clocks {folder}: {len(rows)} commands, {len(sims)} cases, {len(frames)} frame stamps")
    live_on = next((r for r in rows if r["command"] == "set hud_style 1"), None)
    if live_on and sims:
        q = sims[0]["qpc_answered_s"]
        print(f"LIVE before {sims[0]['case']}: {1000 * (q - live_on['qpc_answered_s']):.0f} ms from `set hud_style 1` answered "
              f"(sent {1000 * (sims[0]['qpc_sent_s'] - live_on['qpc_answered_s']):.0f} ms), ~{rate_at(q) * (q - live_on['qpc_answered_s']):.0f} frames")
    last_frame = None
    summary = {"age": [], "dt": [], "phase": []}
    case_ages = []
    for i, s in enumerate(sims):
        if i and s["case"].split("_")[0] != sims[i - 1]["case"].split("_")[0]:
            prev = [r for r in rows if r["case"].endswith("_form") and sims[i - 1]["qpc_answered_s"] < r["qpc_sent_s"] < s["qpc_sent_s"]]
            for r in prev:
                g = s["qpc_answered_s"] - r["qpc_answered_s"]
                print(f"FORM {r['case']} `{r['command']}` answered {1000 * g:.0f} ms before {s['case']}'s `hud2 sim` answered "
                      f"(~{rate_at(s['qpc_answered_s']) * g:.1f} frames)")
        recs = sorted(glob.glob(os.path.join(folder, f"{s['case']}_*x*_f0.flstate.json")))
        if not recs:
            print(f"CASE {s['case']}: no record")
            continue
        d = json.load(open(recs[0], encoding="utf-8"))
        tick = (d["update"]["tape"].get("tick_ms64") or [0])[0]
        st = d["frame_state"]
        at = st.get("panel_ease", {}).get("at", 0)
        fr = d["frame_in"].get("subs", {}).get("frame", 0)
        since = "-" if last_frame is None else str(fr - last_frame)
        last_frame = fr
        # (bench_record.ps1 -VirtualFps: the record's tick is the virtual clock's; the case's start its `wallclock state` stamp,
        # the command after the `hud2 sim`: v<frames>@<ms>, a frame or two after the sim's own)
        nxt = rows[rows.index(s) + 1] if rows.index(s) + 1 < len(rows) else None
        virtual = nxt is not None and nxt["frame"].startswith("v")
        age = tick - int(nxt["frame"].split("@")[1]) if virtual else tick - s["tick_answered_ms"]
        dt = d["frame_in"]["dt"] * 1000
        summary["age"].append(age), summary["dt"].append(dt), summary["phase"].append(tick - at)
        case_ages.append((s["case"], age))
        print(f"CASE {s['case']}: sim answered {s['qpc_answered_s'] - t0:.3f} s; record age {age} ms "
              f"({'virtual clock, from its stamp after the sim' if virtual else 'from sent %d' % (tick - s['tick_sent_ms'])}); "
              f"phase {tick - at} ms; dt {dt:.2f} ms; frames since last record {since}; load_h {st.get('panel_ease', {}).get('load_h', 0):.3f}")
    for k, v in summary.items():
        if v:
            v = sorted(v)
            print(f"SUMMARY {k}: median {v[len(v) // 2]:.2f} min {v[0]:.2f} max {v[-1]:.2f} over {len(v)} cases"
                  + (f"; {sum(1 for x in v if abs(x - 5) < 0.05)} at 5 ms" if k == "dt" else ""))
    # (a run on the virtual clock, every frame 5 ms: the made session to hold against it is the default one on that clock at the
    # run's median age, f1 a frame after f0 - U12e's v1 gave 2521 of 2521 keys at their counts, v2 and v3 did not: below)
    ages = sorted(summary["age"])
    if ages and summary["dt"] and all(abs(x - 5) < 0.05 for x in summary["dt"]):
        med = ages[len(ages) // 2]
        print(f"AGREE flbench made --tick virtual --seconds {med / 1000 + 0.005:.3f} (and the run's sizes, cases and "
              f"variants), then flbench sweep --json over it and over three runs: each key and count of the made set's among the runs'")
        # (U12e w2: a run on the virtual clock still scatters - the loaded machine's round trips move each record's age, each
        # case's length and the frames of the form change - so one run is no reference: v3 alone held 71 keys and 7 counts the
        # made set at its median did not, made with each case at its own age as well (the carry of a 3.06 s case and the form
        # change's frames, not the age); against the range of three runs (v1-v3) the made sets at 1.630-1.655 s held every key
        # and count. The scatter named; judge the made set against the range of three runs or more.)
        off = [(c, a) for c, a in case_ages if abs(a - med) > 25]
        if off:
            print(f"SCATTER {len(off)} of {len(ages)} cases recorded more than 25 ms (5 frames) from the median age (one run is no "
                  f"reference: judge the made set against the range of three): " + ", ".join(f"{c} {a}" for c, a in off))
    return 0


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "check":
        sys.exit(check(sys.argv[2]))
    if len(sys.argv) == 3 and sys.argv[1] == "clocks":
        sys.exit(clocks(sys.argv[2]))
    if len(sys.argv) == 4 and sys.argv[1] == "compare":
        sys.exit(compare(sys.argv[2], sys.argv[3]))
    print(__doc__)
    sys.exit(2)
