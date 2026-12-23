r"""The judge of the bench's detectors of causes outside the picture (bench v2 unit B9, audit 321_ sections 4 and 9, 343_).

Reads a run folder of tools\bench\engine\b9_faults.ps1: faultwatch.txt (core\host\faultwatch.cpp's record) and, when the run
traced the pad, inputtrace.txt (modules\controller\src\impl\inputtrace.cpp), resolves FLvibed's return addresses with the build's
map file (build\release\FLvibed.map of the checkout that ran) and applies the rules:

  held      a wait of the game's thread that outlasted the limit while FLvibed's workers were held (X lines): the game's thread
            depends on a worker finishing (audit 312_: HUD 2's give-back joined the map cells' worker)
  files     FLvibed's file calls on the game's thread inside a frame of play (not a load's frame: one with an interface pass; not
            inside a debug verb), each call site once (audit 317_: the zone tables parsed at their first use)
  waits     FLvibed's waits on the game's thread over the record's threshold, inside play (listed; a FAIL only over --wait-fail-ms)
  t6        frames of play over the budget, with the stack the watchdog sampled (listed; a FAIL only over --t6-fail-ms)
  t8        a pad press that reached an acting owner other than the one the screen settled on, while the game's window manager had
            already announced the window (audit 313_: the D-pad's right reached the flight dispatch under an INVENTORY on its way)
  t9        a cursor target set by one owner and dropped by another before the game read it (audit 315_)

A site in tools\bench\engine\b9_allow.tsv (rule, function, reason) is reported as allowed, not as a finding.
  b9_judge.py <run folder> --map <FLvibed.map> [--rules held,files,t8,t9,waits,t6] [--t6-fail-ms 250] [--wait-fail-ms 250]
Exit 0: no finding; 1: findings (findings.md in the run folder says which); 6: cannot judge (a record missing or empty).
"""
import argparse
import bisect
import fnmatch
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ALLOW = os.path.join(HERE, "b9_allow.tsv")

# Windows' modules and the graphics / sound layers below the game: a stack sampled in them is held by whoever called them
SYSTEM = {"ntdll.dll", "kernelbase.dll", "kernel32.dll", "win32u.dll", "gdi32.dll", "gdi32full.dll", "user32.dll", "msvcrt.dll",
          "ucrtbase.dll", "combase.dll", "ole32.dll", "rpcrt4.dll", "dsound.dll", "d3d8.dll", "d3d9.dll", "dxwrapper.dll", "winmm.dll",
          "dinput8.dll", "dinput.dll", "uxtheme.dll", "msctf.dll", "imm32.dll", "sechost.dll", "advapi32.dll", "shell32.dll",
          "windows.storage.dll", "nvd3dum.dll", "nvldumd.dll", "aticfx32.dll", "igdumdim32.dll", "d3d8thk.dll", "dxgi.dll",
          "audioses.dll", "mmdevapi.dll", "wdmaud.drv", "ksuser.dll", "avrt.dll", "cfgmgr32.dll", "setupapi.dll", "apphelp.dll",
          "aclayers.dll", "windhawk.dll", "kernel.appcore.dll", "bcryptprimitives.dll", "msvcp_win.dll", "shlwapi.dll", "shcore.dll"}

# frames of FLvibed's own plumbing: the first FLvibed function past these is a call's site
#   (a module's code is wrapped in its own namespace by the build: flv_host::, flv_hud_impl::, ... before the function's own)
PLUMBING = re.compile(r"^(flv_\w+::)?(faultwatch::|dimouse::|vmouse::|std::|ini::|_|\?\?|`|operator|common_|__crt|wil::)")


def demangle(sym):
    """A crude reading of an MSVC name: ?Name@b@a@@... -> a::b::Name (enough to name a site)."""
    if not sym.startswith("?") or sym.startswith("??"):
        return sym
    body = sym[1:].split("@@", 1)[0]
    parts = [p for p in body.split("@") if p]
    if not parts:
        return sym
    return "::".join(reversed(parts))


class MapFile:
    def __init__(self, path):
        self.base = 0x10000000
        self.addrs, self.names = [], []
        pairs = []
        with open(path, "r", errors="replace") as f:
            for line in f:
                m = re.match(r"\s*Preferred load address is ([0-9a-fA-F]+)", line)
                if m:
                    self.base = int(m.group(1), 16)
                    continue
                m = re.match(r"\s*[0-9a-fA-F]{4}:[0-9a-fA-F]{8}\s+(\S+)\s+([0-9a-fA-F]{8})\s+f\b", line)
                if m:
                    pairs.append((int(m.group(2), 16), demangle(m.group(1))))
        pairs.sort()
        self.addrs = [a for a, _ in pairs]
        self.names = [n for _, n in pairs]

    def name(self, offset):
        a = self.base + offset
        i = bisect.bisect_right(self.addrs, a) - 1
        if i < 0:
            return None
        return "%s+0x%X" % (self.names[i], a - self.addrs[i])


def load_allow():
    rows = []
    if os.path.exists(ALLOW):
        for line in open(ALLOW, encoding="utf-8"):
            if line.startswith("#") or not line.strip():
                continue
            p = line.rstrip("\n").split("\t")
            if len(p) >= 3:
                rows.append((p[0], p[1], p[2]))
    return rows


def allowed(rows, rule, site):
    for r, pat, why in rows:
        if r == rule and fnmatch.fnmatch(site, pat):
            return why
    return None


class Judge:
    def __init__(self, run, mapfile):
        self.run = run
        self.map = mapfile
        self.allow = load_allow()
        self.out = []
        self.findings = 0
        self.selves = {"flvibed.dll", "flvibedlogic.dll"}  # FLvibed's images: the record's `self` lines name them as loaded

    def resolve(self, frame):
        m = re.match(r"(\S+?)\+0x([0-9A-Fa-f]+)$", frame)
        if not m:
            return frame
        mod, off = m.group(1), int(m.group(2), 16)
        if mod.lower() in self.selves and self.map:
            n = self.map.name(off)
            if n:
                return n
        return frame

    def stack(self, text, n=24):
        """Every return address of a record, resolved (`n` is the most kept: the record has 24 at most)."""
        return [self.resolve(f) for f in text.split()][:max(n, 24)]

    def owner(self, frames):
        """Whose code a sampled stack is in: the innermost frame outside Windows and the graphics / sound drivers (FLvibed or a
        module of the game's, by name)."""
        for f in frames:
            if "::" in f:
                return "FLvibed"
            if "+0x" not in f:  # (an address in no module)
                continue
            mod = f.split("+0x")[0].lower()
            if mod in self.selves:
                return "FLvibed"
            if mod not in SYSTEM:
                return f.split("+0x")[0]
        return "Windows"

    def shown(self, frames, n=6):
        """A stack as the report shows it: FLvibed's named functions first (the C runtime's and the system's frames left out)."""
        ours = [f for f in frames if "::" in f]
        return " < ".join((ours or frames)[:n])

    def site(self, frames):
        """The first FLvibed function past the plumbing, else the first frame."""
        for f in frames:  # (FLvibed's code is all in namespaces: a name with none is the C runtime's)
            nm = f.split("+0x")[0]
            if "::" in nm and not PLUMBING.match(nm):
                return nm
        return frames[0].split("+0x")[0] if frames else "?"

    def say(self, s=""):
        self.out.append(s)

    def finding(self, rule, text):
        self.findings += 1
        self.say("- **FAIL %s**: %s" % (rule, text))


def read_faultwatch(path):
    frames = {}  # frame -> (wall_us, load)
    lines = []
    for raw in open(path, encoding="utf-8", errors="replace"):
        raw = raw.rstrip("\n")
        head, _, tail = raw.partition("\t")
        p = head.split(" ")
        if not p:
            continue
        k = p[0]
        if k in ("E", "T") and len(p) >= 5:
            frames[int(p[1])] = (float(p[2]), p[4] == "load=1", k == "T")
        lines.append((k, p, tail))
    return frames, lines


def judge_faultwatch(j, rules, a):
    path = os.path.join(j.run, "faultwatch.txt")
    if not os.path.exists(path):
        return "no faultwatch.txt"
    frames, lines = read_faultwatch(path)
    if not lines or not lines[0][1][0] == "faultwatch":
        return "faultwatch.txt has no header"
    for k, p, _ in lines:
        if k == "self" and len(p) > 1 and p[1] != "?":
            j.selves.add(p[1].lower())
    # play: from the run's `play` mark (the scenario's load settled; the main menu's start and the load before it are not play), a
    # frame with an interface pass (a load's frames have none)
    start = next((int(p[1]) for k, p, _ in lines if k == "M" and len(p) > 2 and p[2] == "play"), 0)
    # a load's entry: the frames right after a load's last frame are the new session's first uses (the HUD's build, the text
    # resources, the system's tables): the load's, as the player sees its screen end there (--entry-frames)
    loads = sorted(fr for fr, v in frames.items() if v[1])
    j.say("frames of play: from frame %d (the run's `play` mark), with an interface pass, not within %d frames after a load's frame (%s)" % (
        start, a.entry_frames, ", ".join(str(x) for x in loads) or "no load"))
    j.say()

    def play(fr):
        if fr < start or fr not in frames or frames[fr][1]:
            return False
        i = bisect.bisect_right(loads, fr) - 1
        return i < 0 or fr - loads[i] > a.entry_frames

    if "held" in rules:
        j.say("## held: the game's thread waiting for a held worker")
        held = [l for l in lines if l[0] == "X"]
        born = sum(1 for l in lines if l[0] == "H" and l[1][1] == "born" and l[1][-1] == "held")
        caught = sum(1 for l in lines if l[0] == "H" and l[1][1] == "held")
        j.say("workers born held %d, caught waiting and held %d; releases: %s" % (
            born, caught, "; ".join(" ".join(l[1][2:]) for l in lines if l[0] == "H" and l[1][1] == "release") or "none"))
        was = [l[1] for l in lines if l[0] == "H" and l[1][1] == "was"]
        if was:  # (the first release's picture: what the hold covered)
            first = was[0][2]
            j.say("at the first release (frame %s): %s" % (first, "; ".join(
                "%s %s" % (j.resolve(p[4]).split("+0x")[0], p[5]) for p in was if p[2] == first)))
        for k, p, tail in held:
            fr = j.stack(tail, 10)
            site = j.site(fr)
            why = allowed(j.allow, "held", site)
            text = "frame %s: waited %s ms at `%s`; stack: %s" % (p[1], p[2], site, j.shown(fr, 10))
            if why:
                j.say("- allowed (%s): %s" % (why, text))
            else:
                j.finding("held", text)
        if not held:
            j.say("- none")
        j.say()

    if "files" in rules:
        j.say("## files: FLvibed's file calls on the game's thread in frames of play")
        sites = {}
        verb = load = 0
        for k, p, tail in lines:
            if k != "F":
                continue
            fr = int(p[1])
            if p[3] != "v=0":
                verb += 1
                continue
            if p[4] != "f=1" or not play(fr):
                load += 1
                continue
            st = j.stack(tail, 10)
            s = j.site(st)
            what = " ".join(p[5:])
            e = sites.setdefault(s, {"n": 0, "first": fr, "calls": set(), "eg": what, "stack": st})
            e["n"] += 1
            e["calls"].add(p[2])
        j.say("(not judged: %d inside debug verbs, %d in a load's frames or between frames)" % (verb, load))
        for s, e in sorted(sites.items(), key=lambda x: x[1]["first"]):
            why = allowed(j.allow, "files", s)
            text = "`%s`: %d call(s) (%s) from frame %d, e.g. %s; stack: %s" % (
                s, e["n"], ",".join(sorted(e["calls"])), e["first"], e["eg"][:120], j.shown(e["stack"]))
            if why:
                j.say("- allowed (%s): %s" % (why, text))
            else:
                j.finding("files", text)
        if not sites:
            j.say("- none")
        j.say()

    if "waits" in rules:
        j.say("## waits: FLvibed's waits on the game's thread in frames of play")
        n = 0
        for k, p, tail in lines:
            if k != "W" or not play(int(p[1])) or p[4] != "v=0":
                continue
            us = float(p[3])
            st = j.stack(tail, 8)
            s = j.site(st)
            text = "frame %s %s %.1f ms (%s) at `%s`; stack: %s" % (p[1], p[2], us / 1000, p[6], s, j.shown(st))
            n += 1
            if us / 1000 >= a.wait_fail_ms and not allowed(j.allow, "waits", s):
                j.finding("waits", text)
            elif n <= 40:
                j.say("- " + text)
        if not n:
            j.say("- none")
        j.say()

    if "t6" in rules:
        j.say("## T6: frames of play over the budget (%s)" % lines[0][1][1])
        samples = {}
        for k, p, tail in lines:
            if k == "S":
                samples.setdefault(int(p[1]), []).append((p[2], p[3], tail))
        over = [(fr, v) for fr, v in sorted(frames.items()) if v[2] and play(fr)]
        loads = sum(1 for fr, v in frames.items() if v[2] and not play(fr))
        j.say("(%d over the budget before the play mark or in a load's frames, not judged)" % loads)
        for fr, v in over[:60]:
            ms = v[0] / 1000
            sm = samples.get(fr, [])
            top, owner = "", "?"
            if sm:
                st = j.stack(sm[-1][2])
                owner = j.owner(st)
                top = "; last sample at %s ms (%s), held by %s: `%s` < %s" % (sm[-1][0], sm[-1][1], owner, j.site(st), j.shown(st))
            text = "frame %d: %.1f ms%s" % (fr, ms, top)
            # a FAIL is FLvibed's own stall: the sample's innermost frame that is neither Windows' nor a driver's is FLvibed's
            if ms >= a.t6_fail_ms and owner == "FLvibed" and not allowed(j.allow, "t6", j.site(j.stack(sm[-1][2]))):
                j.finding("t6", text)
            else:
                j.say("- " + text)
        if not over:
            j.say("- none")
        j.say()

    if "t9" in rules:
        j.say("## T9: a cursor target dropped by another owner before the game read it")
        target = None  # (frame, owner, x, y)
        n = 0
        for k, p, tail in lines:
            if k == "R":
                if target:
                    target = (target[0], target[1], target[2], target[3], True)
            elif k == "P":
                st = j.stack(tail, 8)
                owner = j.site(st)
                kind = p[2]
                if kind == "to":
                    target = (int(p[1]), owner, p[3], p[4], False)
                elif target:
                    if not target[4] and owner != target[1] and not allowed(j.allow, "t9", owner):
                        n += 1
                        j.finding("t9", "frame %s: `%s` %s the target (%s,%s) that `%s` set at frame %d, before any read" % (
                            p[1], owner, "released" if kind == "release" else "moved off", target[2], target[3], target[1], target[0]))
                    target = None
        writes = sum(1 for l in lines if l[0] == "P")
        j.say("(%d target writes)" % writes)
        if not n:
            j.say("- none")
        j.say()
    return None


SP_TABS = {0x63, 0x65, 0x66, 0x67, 0x6A}  # core\game\nntabs.h: the five single-player tabs, whose roots the mode reads as a window
ACTING = {"fluf", "menus", "screens", "flight", "view", "cutscene"}


def judge_inputtrace(j):
    path = os.path.join(j.run, "inputtrace.txt")
    j.say("## T8: a press that reached another owner than the screen settled on, the window already announced")
    if not os.path.exists(path):
        return "no inputtrace.txt"
    rows = []
    for raw in open(path, encoding="utf-8"):
        p = raw.split()
        if p and p[0] == "I":
            rows.append((int(p[1]), p[2], int(p[3], 16), int(p[4], 16), p[5] == "1", p[6]))
    if not rows:
        return "inputtrace.txt has no frames"
    # the owner by pad frame: each row starts a run of that owner (rows are written at presses and at owner changes)
    owner_at = [(r[0], r[1]) for r in rows]
    n_press = lost = wrong = 0
    for i, (fr, owner, pressed, nn, busy, mode) in enumerate(rows):
        if not pressed:
            continue
        n_press += 1
        if nn not in SP_TABS:
            continue
        # the owner the screen settled on: from the press on, the first owner that holds for 10 pad frames (the press's own owner
        # when it holds that long from the press)
        runs = []  # (first frame, owner) of each run of one owner from the press on
        for k in range(i, len(owner_at)):
            if not runs or owner_at[k][1] != runs[-1][1]:
                runs.append((owner_at[k][0] if runs else fr, owner_at[k][1]))
        settled = None
        for r, (f0, o) in enumerate(runs):
            end = runs[r + 1][0] if r + 1 < len(runs) else f0 + 10
            if end - f0 >= 10:
                settled = o
                break
        if owner in ACTING and settled and settled != owner:
            wrong += 1
            if wrong <= 20:
                j.finding("t8", "pad frame %d: buttons %X reached `%s` (mode %s) while the window manager had 0x%X %s; the screen settled on `%s`" % (
                    fr, pressed, owner, mode, nn, "sliding" if busy else "on its way", settled))
        elif owner not in ACTING:
            lost += 1
    j.say("(%d presses; %d under an announced window held back by `%s`-like owners, not a finding)" % (n_press, lost, "flight-held"))
    if not wrong:
        j.say("- none")
    j.say()
    return None


def parser():
    ap = argparse.ArgumentParser()
    ap.add_argument("run", nargs="?", default="")
    ap.add_argument("--map", default="")
    ap.add_argument("--rules", default="held,files,waits,t6,t9")
    ap.add_argument("--t6-fail-ms", type=float, default=250)
    ap.add_argument("--wait-fail-ms", type=float, default=250)
    ap.add_argument("--entry-frames", type=int, default=60)
    ap.add_argument("--selftest", action="store_true")
    return ap


# ------------------------------------------------------------------ the selftest: made-up records, each rule's finding and its absence
SELF_MAP = """ Preferred load address is 10000000
 0001:00000000       ?Shutdown@mapcells@flv_hud_impl@@YAXXZ 10001000 f   a.obj
 0001:00000100       ?GiveBack@hud2entry@flv_hud_impl@@YAXH@Z 10001100 f   a.obj
 0001:00000200       ?Read@ini@@YA_NXZ 10001200 f   b.obj
 0001:00000300       ?Parsed@space@@YAXXZ 10001300 f   b.obj
 0001:00000400       ?WaitTap@faultwatch@flv_host@@YGKPAXK@Z 10001400 f   c.obj
 0001:00000500       ?SnapTo@padmenus@flv_controller_impl@@YAXXZ 10001500 f   d.obj
 0001:00000600       ?UpdateUiNav@ctl@flv_controller_impl@@YAXM@Z 10001600 f   d.obj
 0001:00000700       ?MoveTo@dimouse@flv_host@@YAXMM@Z 10001700 f   e.obj
"""
SELF_HEAD = "faultwatch 1 budget_us=50000 waits_us=1000 hold_limit_ms=2000 dropped=0 game_tid=1\nself FLvibed.dll\nm FLvibed.dll 10000000 00100000\nm ntdll.dll 77000000 00100000\n"
SELF_CASES = [
    # (name, rules, faultwatch body, inputtrace body, findings expected)
    ("held found", "held", "H on 5\nX 20 2050.0 held-worker wait\tntdll.dll+0x10 FLvibed.dll+0x1410 FLvibed.dll+0x1010 FLvibed.dll+0x1110\n", None, 1),
    ("held none", "held", "H on 5\nH release 30 1 the bench let them go\n", None, 0),
    ("files in play", "files", "M 1 play\nF 200 CreateFileW v=0 f=1 li01.ini\tFLvibed.dll+0x1210 FLvibed.dll+0x1310\nE 200 9000 1 load=0\n", None, 1),
    ("files in a load", "files", "M 1 play\nT 100 900000 1 load=1\nF 120 CreateFileW v=0 f=1 li01.ini\tFLvibed.dll+0x1310\nE 120 9000 1 load=0\n", None, 0),
    ("files in a verb", "files", "M 1 play\nF 200 CreateFileW v=1 f=1 x.txt\tFLvibed.dll+0x1310\nE 200 9000 1 load=0\n", None, 0),
    ("files before play", "files", "M 50 play\nF 20 CreateFileW v=0 f=1 a.ini\tFLvibed.dll+0x1310\nE 20 9000 1 load=0\n", None, 0),
    ("t6 FLvibed", "t6", "T 300 400000 1 load=0\nS 300 380.0 wait=1\tntdll.dll+0x10 FLvibed.dll+0x1010\n", None, 1),
    ("t6 the game's", "t6", "T 300 400000 1 load=0\nS 300 380.0 wait=1\tntdll.dll+0x10 SoundManager.dll+0x10\n", None, 0),
    ("t9 collision", "t9", "P 10 to 5 5 x\tFLvibed.dll+0x1710 FLvibed.dll+0x1510\nP 10 release 5 5 x\tFLvibed.dll+0x1610\n", None, 1),
    ("t9 read first", "t9", "P 10 to 5 5 x\tFLvibed.dll+0x1510\nR 10\nP 11 release 5 5 x\tFLvibed.dll+0x1610\n", None, 0),
    ("t9 own release", "t9", "P 10 to 5 5 x\tFLvibed.dll+0x1610\nP 11 release 5 5 x\tFLvibed.dll+0x1610\n", None, 0),
    ("t8 flight under a window", "t8", None,
     "I 1 flight 0 0 0 space\nI 5 flight 8 66 0 space\nI 7 screens 0 66 0 space-ui\nI 40 screens 0 66 0 space-ui\n", 1),
    ("t8 held back", "t8", None,
     "I 1 flight 0 0 0 space\nI 5 flight-held 8 66 1 space\nI 7 screens 0 66 0 space-ui\nI 40 screens 0 66 0 space-ui\n", 0),
    ("t8 window standing", "t8", None, "I 1 screens 0 66 0 space-ui\nI 5 screens 8 66 0 space-ui\nI 30 flight-held 0 66 1 space\n", 0),
    ("t8 plain flight", "t8", None, "I 1 flight 8 0 0 space\nI 30 screens 0 66 0 space-ui\n", 0),
]


def selftest():
    import tempfile
    bad = 0
    with tempfile.TemporaryDirectory() as d:
        mp = os.path.join(d, "FLvibed.map")
        with open(mp, "w") as f:
            f.write(SELF_MAP)
        for name, rules, fw, it, want in SELF_CASES:
            run = os.path.join(d, name.replace(" ", "_"))
            os.makedirs(run)
            if fw is not None:
                with open(os.path.join(run, "faultwatch.txt"), "w") as f:
                    f.write(SELF_HEAD + fw)
            if it is not None:
                with open(os.path.join(run, "inputtrace.txt"), "w") as f:
                    f.write("inputtrace 1 frames=40 presses=1\n" + it)
            a = parser().parse_args([run, "--map", mp, "--rules", rules])
            code, n, text = judge(a)
            ok = n == want and code == (1 if want else 0)
            bad += not ok
            print("%s %s: %d finding(s), exit %d (want %d)" % ("ok  " if ok else "FAIL", name, n, code, want))
            if not ok:
                print(text)
    print("selftest: %s (%d cases)" % ("PASS" if not bad else "%d FAILED" % bad, len(SELF_CASES)))
    return 1 if bad else 0


def main():
    a = parser().parse_args()
    if a.selftest:
        return selftest()
    if not a.run:
        print("b9_judge.py <run folder> [--map <FLvibed.map>] [--rules ...] | --selftest")
        return 6
    code, _, text = judge(a)
    sys.stdout.write(text)
    return code


def judge(a):
    rules = set(a.rules.split(","))
    if not a.map:
        a.map = os.path.join(a.run, "FLvibed.map")  # (the runner keeps the map of the build that ran beside its record)
    mf = MapFile(a.map) if os.path.exists(a.map) else None
    j = Judge(a.run, mf)
    j.say("# B9 findings: %s" % os.path.basename(os.path.normpath(a.run)))
    j.say("map: %s" % (a.map if mf else "none (addresses unresolved)"))
    j.say()
    why = None
    if rules & {"held", "files", "waits", "t6", "t9"}:
        why = judge_faultwatch(j, rules, a)
    if not why and "t8" in rules:
        why = judge_inputtrace(j)
    if why:
        j.say("**cannot judge: %s**" % why)
    j.say("**%s**" % ("CANNOT JUDGE" if why else "FINDINGS %d" % j.findings if j.findings else "GREEN"))
    text = "\n".join(j.out) + "\n"
    with open(os.path.join(a.run, "findings.md"), "w", encoding="utf-8") as f:
        f.write(text)
    return (6 if why else 1 if j.findings else 0), j.findings, text


if __name__ == "__main__":
    sys.exit(main())
