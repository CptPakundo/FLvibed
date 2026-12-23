"""The pages' scene library checked (bench U4, audit 306_; 267_ sections 3.2, 3.3 and R9's `scene_per_state`).

  scene_check.py [--library <root>] [--flbench <exe>] [--repo <checkout>] [--expect default|none] [--target <t>] [--exe <file>]
  scene_check.py --selftest   plants a fault of each kind in a small made-up library (no live scene read), every one caught

The library is what the gate walks take at every state they record (tests/game/scene_take.ps1, `page scene take`):
<root>/<target>/<walk>/<size>/<stem>.flpage.json + .fldl.json and <root>/<target>/<walk>/index/<run>.tsv. Per walk, the
latest run that walked a group (a page of base_pages, a place of nn_pages) at a size and form names that group's current
states. Checked, each a FAIL or an OLD naming the scene and the rule:
  - every scene file under the root is examined: one anywhere else than <target>/<walk>/<size>/ of a walk with an index is a
    FAIL (the bench reads folders whole: a scene nobody checked must never pass for checked - audit 306_ VERIFIER P4-P6)
  - every state the current runs wrote has its scene and its list; a take that failed or was not drawn is a FAIL
  - each scene's head is whole: flpage/0, the private marker, the build, its source clean, the exe's size and hash, the time
    (ISO 8601 UTC), both schema ids, the walk, the step and the run of its index line, the target of its folder; the list beside
    it hashes to the head's list_hash; the exe's size is the target's (docs/compatibility.tsv); one exe hash per target (HD
    Edition's installer options patch the exe in place at the same size: two hashes are two installs - VERIFIER P1), and with
    --exe the hash of that file
  - OLD (never silently used): a scene not taken by the latest walk of its group (a leftover); a schema id that is not this
    bench's (`flbench pages --schemas`); a scene whose walk's net (the net of tools/test/nets_reach.psd1 that runs tests/game/<walk>.ps1
    at the scene's size: base_4k, base_hd, nn_pages) is reached by what changed since the scene's build - the checkout's own
    `nets.ps1 -Changed -Base <build> -Reach` decides, the code path the nets take (its map, with the base's where that nets.ps1
    reads both; an unmapped path = the full gate). If that walk would run for the change, the scenes it records are stale
    for it, and it re-records them (Reach below; audit 306_ FIX 4: no include parsing). A later, reviewed list of draw-only
    files may narrow this (U5's view-only split), never include parsing
  - with --expect default, every page of the walk's table (EXPECT below) at both sizes and both forms has a current scene
Exit 0 every scene current and whole (and every expected page there), 1 a FAIL or an OLD, 2 the library or the bench missing.
Run with the project's Python: research\\tools\\ocr\\.venv\\Scripts\\python.exe -I tools\\bench\\scene_check.py ...
"""
import argparse
import collections
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

MARKER = "flbench" + "-" + "private"
HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
ORIGIN = ("build", "build_src", "exe_hash", "recorded", "model_schema", "scene_schema", "walk", "step", "run", "target")
TIME = re.compile(r"^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ$")

# The pages each walk shows with a HUD 2 view (U3's 11 pages from base_pages, 296_ Results; nn_pages' four NeuroNet pages),
# as "<page>[_m<mode>]"; each wanted at every size and form below.
EXPECT = {
    "base_pages": ["inventory", "jobs", "log", "market_m1", "market_m2", "market_m3", "news_m1", "prices", "repair", "shiptrade", "status"],
    "nn_pages": ["info", "inventory", "log", "status"],
}
SIZES = ["3840x2160", "1280x800"]
FORMS = ["pad", "kbm"]


def fnv64(data):
    # the project's FNV-1a 64 (core/game/fontraster.cpp Fnv; its offset basis 0x14650FB0739D0383, as record_check.py says)
    h = 0x14650FB0739D0383
    for b in data:
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return "%016x" % h


def git(repo, *args):
    r = subprocess.run(["git", "-C", repo] + list(args), capture_output=True, text=True)
    return r.returncode, r.stdout.strip()


def targets_by_bytes(repo):
    out = {}
    with open(os.path.join(repo, "docs", "compatibility.tsv"), encoding="utf-8") as f:
        rows = [l.rstrip("\n").split("\t") for l in f if not l.startswith("#")]
    head = rows[0]
    for r in rows[1:]:
        d = dict(zip(head, r))
        if d.get("target") and d.get("exe_bytes"):
            out.setdefault(d["target"], set()).add(d["exe_bytes"])
    return out


def schemas(flbench):
    r = subprocess.run([flbench, "pages", "--schemas"], capture_output=True, text=True)
    out = {}
    for line in r.stdout.splitlines():
        p = line.split()
        if len(p) == 4 and p[0] == "schema":
            out[p[1]] = (p[2], p[3])
    return out if r.returncode == 0 else None


def read_index(path):
    with open(path, encoding="utf-8-sig") as f:
        lines = [l.rstrip("\n").split("\t") for l in f]
    if not lines or lines[0][:4] != ["group", "step", "stem", "result"]:
        return None
    return [dict(zip(lines[0], l)) for l in lines[1:] if len(l) >= 4]


class Reach:
    """Whether a scene's walk would run again for what changed since the scene's build: the checkout's own nets.ps1 decides
    (`-Changed -Base <build> -Reach`: the diff from the build to the working tree and the untracked files, each path's nets by
    tools/test/nets_reach.psd1 - with the base's map too where that nets.ps1 reads both - and an unmapped path the full gate), and
    the walk's net is the map's net that runs tests/game/<walk>.ps1 at the scene's size. The same source of truth as the tests:
    the walk that would run re-records the scenes. Anything that cannot be read (no pwsh, no nets.ps1, a map that does not
    load, a build that is no commit, a walk no net runs) makes the scenes OLD with the reason (fails closed)."""

    def __init__(self, repo):
        self.repo, self.cache = repo, {}
        self.pwsh = shutil.which("pwsh")
        self.nets_ps1 = os.path.join(repo, "tools", "test", "nets.ps1")
        self.error, self.walk_nets = "", {}
        if not self.pwsh:
            self.error = "no pwsh to run tools/test/nets.ps1 (the reach map's reader)"
        elif not os.path.isfile(self.nets_ps1):
            self.error = f"no {self.nets_ps1}"
        else:
            # the map's net table: walk -> [(net, sizes or None)], from each net's command (`tests\game\<walk>.ps1 ... [-Sizes a,b]`)
            m = os.path.join(repo, "tools", "test", "nets_reach.psd1").replace("'", "''")
            r = subprocess.run([self.pwsh, "-NoProfile", "-NonInteractive", "-Command",
                                f"(Import-PowerShellDataFile -LiteralPath '{m}').Nets | ConvertTo-Json -Compress"], capture_output=True, text=True)
            try:
                table = json.loads(r.stdout) if r.returncode == 0 else None
            except ValueError:
                table = None
            if not isinstance(table, dict):
                self.error = "tools/test/nets_reach.psd1's Nets table does not read (" + (r.stderr.strip().splitlines() or ["no output"])[-1][:160] + ")"
            else:
                for net, cmd in table.items():
                    t = str(cmd).split()
                    if not t or not re.match(r"^tests[\\/]game[\\/][^\\/]+\.ps1$", t[0]):
                        continue
                    walk = os.path.basename(t[0])[:-4]
                    sizes = t[t.index("-Sizes") + 1].split(",") if "-Sizes" in t and t.index("-Sizes") + 1 < len(t) else None
                    self.walk_nets.setdefault(walk, []).append((net, sizes))

    def reached(self, build):
        """-> (the wide set of nets, the unmapped paths, the changed paths, an error) for the change from build to the tree."""
        if build in self.cache:
            return self.cache[build]
        code, _ = git(self.repo, "rev-parse", "--verify", "--quiet", build + "^{commit}")
        if code != 0:
            res = (set(), [], [], "its build " + build + " is not a commit of this checkout")
        else:
            fd, out = tempfile.mkstemp(prefix="scene_check_reach_", suffix=".log")
            os.close(fd)
            try:
                r = subprocess.run([self.pwsh, "-NoProfile", "-NonInteractive", "-File", self.nets_ps1, "-Lane", self.repo, "-Changed",
                                    "-Base", build, "-Reach", "-Out", out], capture_output=True, text=True)
            finally:
                os.remove(out)
            wide = re.search(r"REACH WIDE: ?(.*)$", r.stdout, re.M)
            unm = re.search(r"REACH UNMAPPED: ?(.*)$", r.stdout, re.M)
            if r.returncode != 0 or not wide or not unm:
                last = (r.stdout.strip().splitlines() + r.stderr.strip().splitlines() or ["no output"])[-1]
                res = (set(), [], [], f"nets.ps1 -Reach from its build {build} gave no reach (exit {r.returncode}: {last[:200]})")
            else:
                nets = {x.strip() for x in wide.group(1).split(",") if x.strip()}
                unmapped = [] if unm.group(1).strip() == "none" else [x.strip() for x in unm.group(1).split(",") if x.strip()]
                c1, d = git(self.repo, "diff", "--name-only", build, "--")
                c2, u = git(self.repo, "ls-files", "--others", "--exclude-standard")
                res = (nets, unmapped, (d.split("\n") if d else []) + (u.split("\n") if u else []), "")
        self.cache[build] = res
        return res

    def stale(self, build, walk, size):
        """'' when the scene stands, else why it is OLD."""
        if self.error:
            return self.error
        nets = [n for n, sizes in self.walk_nets.get(walk, []) if sizes is None or size in sizes]
        if not nets:
            return f"no net of tools/test/nets_reach.psd1 runs tests\\game\\{walk}.ps1 at {size}: nothing says when its scenes are stale"
        wide, unmapped, paths, err = self.reached(build)
        if err:
            return err
        hit = [n for n in nets if n in wide]
        if not hit:
            return ""
        why = f"unmapped (the full gate): {', '.join(unmapped)}" if unmapped else "changed: " + ", ".join(paths[:6]) + (" ..." if len(paths) > 6 else "")
        return f"its walk's net {'/'.join(hit)} is reached by the change since its build {build} (nets.ps1 -Reach; {why})"


def check(a):
    if not os.path.isdir(a.library):
        print(f"scene_check: no library at {a.library}")
        return 2
    now = schemas(a.flbench) if os.path.isfile(a.flbench) else None
    if not now:
        print(f"scene_check: no schema ids from {a.flbench} (`flbench pages --schemas`): build the bench (tools\\build\\buildlock.ps1 bench)")
        return 2
    exes = targets_by_bytes(a.repo)
    # the exe the scenes are compared with (VERIFIER 2 N4): the install's, the target its size names; a target with no exe
    # here makes its scenes OLD with the reason, never a silent pass
    exe_target, exe_hash = "", ""
    if os.path.isfile(a.exe):
        data = open(a.exe, "rb").read()
        exe_target = next((t for t, sizes in exes.items() if str(len(data)) in sizes), f"unknown-{len(data)}")
        exe_hash = fnv64(data)
    reach = Reach(a.repo)
    fails, olds, counts = [], [], collections.Counter()
    cells = collections.defaultdict(set)  # (target, walk) -> {(page, size, form)}
    hashes = collections.defaultdict(collections.Counter)  # target -> exe hash -> current scenes
    examined = set()
    targets = [t for t in sorted(os.listdir(a.library)) if os.path.isdir(os.path.join(a.library, t)) and (not a.target or t == a.target)]
    for target in targets:
        for walk in sorted(os.listdir(os.path.join(a.library, target))):
            lib = os.path.join(a.library, target, walk)
            runs = sorted(glob.glob(os.path.join(lib, "index", "*.tsv")))
            if not runs:
                continue  # (its scenes, if any, are not examined: FAILed below)
            # the latest run of each group at each size and form names its current states
            latest = {}
            for path in runs:
                run = os.path.basename(path)[:-4]
                rows = read_index(path)
                if rows is None:
                    fails.append(f"FAIL {target}/{walk}/index/{run}.tsv: not an index (no header)")
                    continue
                for r in rows:
                    size, form = (r["step"].split("|") + ["", ""])[:2]
                    latest[(r["group"], size, form)] = (run, [x for x in rows if x["group"] == r["group"] and x["step"].startswith(size + "|" + form + "|")])
            current = {}
            for (group, size, form), (run, rows) in latest.items():
                for r in rows:
                    res = r["result"]
                    kind = res.split(" ")[0] if res != "not drawn" else res
                    counts[kind] += 1
                    if kind in ("failed", "not drawn"):
                        fails.append(f"FAIL {target}/{walk} {r['step']} (run {run}): the take {res}")
                    elif kind == "written":
                        current[os.path.join(size, r["stem"])] = (run, r)
            # every scene in the library: current and whole, or OLD / FAIL
            on_disk = sorted(os.path.relpath(p, lib)[:-12] for p in glob.glob(os.path.join(lib, "*", "*.flpage.json")))
            examined.update(os.path.normcase(os.path.abspath(os.path.join(lib, r + ".flpage.json"))) for r in on_disk)
            for rel in sorted(set(current) - set(on_disk)):
                fails.append(f"FAIL {target}/{walk}/{rel}: written by run {current[rel][0]} ({current[rel][1]['step']}), not in the library")
            for rel in on_disk:
                name = f"{target}/{walk}/{rel}"
                if rel not in current:
                    olds.append(f"OLD {name}: not taken by the latest walk of its group (left from an earlier run)")
                    continue
                run, row = current[rel]
                try:
                    with open(os.path.join(lib, rel + ".flpage.json"), encoding="utf-8") as f:
                        head = json.load(f)["head"]
                except (OSError, ValueError, KeyError) as e:
                    fails.append(f"FAIL {name}: does not read ({e})")
                    continue
                bad = [k for k in ORIGIN if not str(head.get(k, "")).strip()]
                if head.get("schema") != "flpage/0" or head.get("privacy") != MARKER:
                    bad.append("schema / privacy")
                if not head.get("exe_bytes"):
                    bad.append("exe_bytes")
                if head.get("recorded") and not TIME.match(str(head["recorded"])):
                    bad.append("recorded (not an ISO 8601 UTC time)")
                if bad:
                    fails.append(f"FAIL {name}: its head lacks {', '.join(bad)}")
                    continue
                why = []
                if head["walk"] != walk or head["target"] != target or head["run"] != run or head["step"] != row["step"]:
                    olds.append(f"OLD {name}: its head names walk {head['walk']}, target {head['target']}, run {head['run']}, step {head['step']}; "
                                f"its index {walk}, {target}, {run}, {row['step']}")
                    continue
                if head["build_src"] != "src:clean":
                    why.append(f"its build's source was {head['build_src']}")
                if target in exes and str(head["exe_bytes"]) not in exes[target]:
                    why.append(f"its exe has {head['exe_bytes']} bytes, not the target's {'/'.join(sorted(exes[target]))}")
                lp = os.path.join(lib, os.path.dirname(rel), head.get("list", ""))
                if not os.path.isfile(lp):
                    why.append(f"its list {head.get('list')} is missing")
                elif fnv64(open(lp, "rb").read()) != head.get("list_hash"):
                    why.append("its list's bytes are not the head's list_hash")
                if why:
                    fails.append(f"FAIL {name}: " + "; ".join(why))
                    continue
                page = head["page"]
                if page not in now:
                    fails.append(f"FAIL {name}: the bench has no page {page}")
                    continue
                if (head["model_schema"], head["scene_schema"]) != now[page]:
                    olds.append(f"OLD {name}: schema ids {head['model_schema']} / {head['scene_schema']}, this bench's {now[page][0]} / {now[page][1]}")
                    continue
                if target != exe_target:
                    olds.append(f"OLD {name}: no exe of target {target} to compare its exe hash with ("
                                + (f"{a.exe} is {exe_target}'s" if exe_hash else f"no file {a.exe}") + "; give --exe)")
                    continue
                if head["exe_hash"] != exe_hash:
                    olds.append(f"OLD {name}: its exe's hash {head['exe_hash']} is not {a.exe}'s {exe_hash} (another install or a re-patched exe)")
                    continue
                changed = reach.stale(head["build"], walk, row["step"].split("|")[0])
                if changed:
                    olds.append(f"OLD {name}: {changed}")
                    continue
                counts["current"] += 1
                hashes[target][head["exe_hash"]] += 1
                mode = int(head.get("mode", 0))
                size, form = row["step"].split("|")[:2]
                cells[(target, walk)].add((page + (f"_m{mode}" if mode else ""), size, form))
    # one exe per target: scenes of two installs never stand as one target's
    for target, hs in sorted(hashes.items()):
        if len(hs) > 1:
            fails.append(f"FAIL {target}: {len(hs)} exe hashes among its current scenes ("
                         + ", ".join(f"{h} {n}" for h, n in hs.most_common()) + "): scenes of different installs")
    # every scene file under the root was examined
    for p in sorted(glob.glob(os.path.join(a.library, "**", "*.flpage.json"), recursive=True)):
        if os.path.normcase(os.path.abspath(p)) not in examined and (not a.target or os.path.relpath(p, a.library).split(os.sep)[0] == a.target):
            fails.append(f"FAIL {os.path.relpath(p, a.library)}: a scene outside <target>/<walk>/<size>/ of an indexed walk: never examined")
    missing = []
    if a.expect == "default":
        for target in targets:
            for walk, pages in EXPECT.items():
                if not os.path.isdir(os.path.join(a.library, target, walk)):
                    missing.append(f"FAIL {target}/{walk}: no scenes at all")
                    continue
                for p in pages:
                    for s in SIZES:
                        for f in FORMS:
                            if (p, s, f) not in cells[(target, walk)]:
                                missing.append(f"FAIL {target}/{walk}: no current scene of {p} at {s} {f}")
    for line in fails + missing + olds:
        print(line)
    per = ", ".join(f"{t}/{w} {len(c)} cells" for (t, w), c in sorted(cells.items()))
    print(f"scene_check: {counts['current']} current scenes ({per}); takes in the current runs: {counts['written']} written, {counts['none']} with no "
          f"HUD 2 view, {counts['skipped']} skipped, {counts['failed'] + counts['not drawn']} failed; {len(fails) + len(missing)} FAIL, {len(olds)} OLD")
    return 1 if fails or missing or olds else 0


# ---- the selftest: a small made-up library (scene heads and lists written here, nothing read from the live library, the
# install or this checkout's working tree), each fault planted alone. Its control must not depend on the state of what it
# checks (audit 306_ FINISH 22 Nov: copying real scenes made the control fail whenever main moved past their build). Read
# from outside only: this bench's schema ids (what a scene must carry), compatibility.tsv's exe size of target base, HEAD.
def selftest(a):
    now = schemas(a.flbench) if os.path.isfile(a.flbench) else None
    if not now or "status" not in now or "inventory" not in now:
        print(f"scene_check selftest: no schema ids for status / inventory from {a.flbench}: build the bench (tools\\build\\buildlock.ps1 bench)")
        return 2
    sizes = sorted(targets_by_bytes(a.repo).get("base", ()))
    if not sizes:
        print("scene_check selftest: docs/compatibility.tsv names no exe size of target base")
        return 2
    code, head = git(a.repo, "rev-parse", "HEAD")
    if code != 0:
        print(f"scene_check selftest: {a.repo} has no HEAD")
        return 2
    tmp = tempfile.mkdtemp(prefix="scene_check_")
    py, me = sys.executable, os.path.abspath(__file__)
    results = []
    ident = ["-c", "user.name=FLvibed", "-c", "user.email=dev@flvibed.invalid"]
    try:
        # a made-up exe of target base's size (the scenes carry its hash; every check is given it with --exe)
        exe = os.path.join(tmp, "Freelancer.exe")
        exe_data = bytes(int(sizes[0]))
        open(exe, "wb").write(exe_data)
        exe_hash = fnv64(exe_data)
        # one walk run: STATUS and INVENTORY at two steps each, both forms of 3840x2160, built at HEAD
        run = "20000101_000000"
        keep = [{"group": "nn", "step": f"3840x2160|{form}|{page}{suffix}", "stem": f"3840x2160_{form}_{page}{suffix}", "page": page}
                for form in ("kbm", "pad") for page in ("status", "inventory") for suffix in ("", "_filter1")]
        base = os.path.join(tmp, "lib")
        lib = os.path.join(base, "base", "base_pages")
        os.makedirs(os.path.join(lib, "index"))
        for i, r in enumerate(keep):
            d = os.path.join(lib, r["step"].split("|")[0])
            os.makedirs(d, exist_ok=True)
            lst = json.dumps({"selftest": r["stem"], "items": []}).encode()
            open(os.path.join(d, r["stem"] + ".fldl.json"), "wb").write(lst)
            h = {"schema": "flpage/0", "privacy": MARKER, "build": head[:8], "page": r["page"], "mode": 0, "name": r["stem"], "index": i,
                 "list": r["stem"] + ".fldl.json", "list_hash": fnv64(lst), "build_src": "src:clean", "exe_bytes": int(sizes[0]),
                 "exe_hash": exe_hash, "recorded": "2000-01-01T00:00:00Z", "model_schema": now[r["page"]][0],
                 "scene_schema": now[r["page"]][1], "walk": "base_pages", "step": r["step"], "run": run, "target": "base"}
            with open(os.path.join(d, r["stem"] + ".flpage.json"), "w", encoding="utf-8", newline="") as f:
                f.write(json.dumps({"head": h}, indent=1))
        with open(os.path.join(lib, "index", run + ".tsv"), "w", encoding="utf-8") as f:
            f.write("group\tstep\tstem\tresult\tms\n" + "".join(f"{r['group']}\t{r['step']}\t{r['stem']}\twritten\t1\n" for r in keep))
        first = os.path.join(lib, keep[0]["step"].split("|")[0], keep[0]["stem"])
        clean = os.path.join(tmp, "clean")
        shutil.copytree(base, clean)

        def clone_with(name, rel, edit, commit=True):
            c = os.path.join(tmp, name)
            subprocess.run(["git", "clone", "--quiet", "--shared", "--no-checkout", a.repo, c], check=True)
            subprocess.run(["git", "-C", c, "checkout", "--quiet", head], check=True)
            if rel is None:
                return c
            p = os.path.join(c, rel)
            os.makedirs(os.path.dirname(p), exist_ok=True)
            old = open(p, encoding="utf-8", newline="").read() if os.path.isfile(p) else ""
            new = edit(old) if callable(edit) else old + "\n" + edit + "\n"
            if new == old:
                raise RuntimeError(f"selftest: the edit of {rel} changed nothing")
            open(p, "w", encoding="utf-8", newline="").write(new)
            if commit:
                subprocess.run(["git", "-C", c, "add", "--", rel], check=True)
                subprocess.run(["git", "-C", c] + ident + ["commit", "--quiet", "--no-verify", "-m", "selftest", "--", rel], check=True)
            return c
        # a clean clone at HEAD: the plants that change no file are judged there, not in this checkout's working tree
        at_head = clone_with("head", None, None)

        def run_check(lib_root, *extra, repo=None):
            r = subprocess.run([py, "-I", me, "--library", lib_root, "--expect", "none", "--flbench", a.flbench, "--repo", repo or at_head,
                                "--exe", exe] + list(extra), capture_output=True, text=True)
            return r.returncode, r.stdout

        def head_edit(stem, **kv):
            p = stem + ".flpage.json"
            t = open(p, encoding="utf-8").read()
            d = json.loads(t)
            for k, v in kv.items():
                t = t.replace(f'"{k}": {json.dumps(d["head"][k])}', f'"{k}": {json.dumps(v)}', 1)
            open(p, "w", encoding="utf-8", newline="").write(t)

        def copy_scene(stem, to_dir, name=None):
            os.makedirs(to_dir, exist_ok=True)
            for e in (".flpage.json", ".fldl.json"):
                shutil.copy(stem + e, os.path.join(to_dir, (name or os.path.basename(stem)) + e))

        def case(name, plant, want, repo=None, extra=(), exit_wanted=1):
            shutil.rmtree(base)
            shutil.copytree(clean, base)
            plant()
            code, out = run_check(base, *extra, repo=repo)
            ok = code == exit_wanted and want in out
            results.append(ok)
            label = ("caught" if ok else "MISSED") if exit_wanted else ("ok" if ok else "WRONG")
            print(f"{label}: {name} (exit {code}; wanted exit {exit_wanted} and '{want}')")
            if not ok:
                print("   " + "\n   ".join(out.strip().splitlines()[-4:]))

        code, out = run_check(base)
        results.append(code == 0)
        print(f"{'ok' if code == 0 else 'WRONG'}: the copy unplanted passes (exit {code}): {out.strip().splitlines()[-1]}")
        # the verifier's plants (306_ VERIFIER: P4, P5, P6, P1, P2, P11) and the worker's (306_ Evidence)
        case("a scene one folder deeper (P4)", lambda: copy_scene(first, os.path.join(os.path.dirname(first), "extra")), "never examined")
        case("scenes in a walk folder with no index (P5)", lambda: copy_scene(first, os.path.join(base, "base", "menu_pages", "3840x2160")), "never examined")
        case("a scene at the target folder's level (P6)", lambda: copy_scene(first, os.path.join(base, "base")), "never examined")
        case("a scene at the library's root", lambda: copy_scene(first, base), "never examined")
        case("another exe of the same size (P1)", lambda: head_edit(first, exe_hash="0123456789abcdef"), "re-patched exe")
        def all_hashes():
            for p in glob.glob(os.path.join(lib, "*", "*.flpage.json")):
                head_edit(p[:-12], exe_hash="0123456789abcdef")
        case("the whole library on a re-patched exe of the same size (N4)", all_hashes, "re-patched exe")
        case("the exe named with --exe is no target's", lambda: None, "no exe of target base", extra=("--exe", me))
        case("no exe at the --exe path", lambda: None, "no file", extra=("--exe", os.path.join(tmp, "nothing.exe")))
        case("recorded is not a time (P2)", lambda: head_edit(first, recorded="yesterday"), "not an ISO 8601")
        case("a leftover scene", lambda: copy_scene(first, os.path.dirname(first), "3840x2160_kbm_zzz_leftover"), "left from an earlier run")
        case("another schema id", lambda: head_edit(first, model_schema="0000000000000000"), "schema ids")
        case("a build that is no commit", lambda: head_edit(first, build="deadbeef"), "not a commit")
        case("a dirty build", lambda: head_edit(first, build_src="src:1234abcd"), "source was")
        case("the exe of another target's size", lambda: head_edit(first, exe_bytes=3005956), "not the target's")
        case("a list's byte changed", lambda: open(first + ".fldl.json", "ab").write(b" "), "list_hash")
        case("a scene deleted", lambda: [os.remove(first + e) for e in (".flpage.json", ".fldl.json")], "not in the library")
        # changes after the scenes' build (HEAD), judged by the reach map through nets.ps1 (FIX 4): throwaway clones at HEAD, one
        # change each. The walk's net reached = OLD; a change the map gives no page net = current
        case("a readers' shared file changed since the build (P11)", lambda: None, "compare_screen.cpp",
             repo=clone_with("p11", "core/game/screens/compare_screen.cpp", "// (scene_check selftest: a reader helper changed)"))
        case("a file two includes below a reader changed (N1)", lambda: None, "equip_rules.h",
             repo=clone_with("n1", "core/game/equip_rules.h", "// (scene_check selftest: a deep include changed)"))
        lane_y = "inline float LaneY() { return deckmode::LaneTopH() * winplates::g_H; }"
        case("the shells' kit moves every page's lane: nnpage_kit.h LaneY() 2 px lower (VERIFIER 4 Q1)", lambda: None, "nnpage_kit.h",
             repo=clone_with("q1", "modules/hud/src/nnpage_kit.h",
                             lambda t: t.replace(lane_y, lane_y.replace("* winplates::g_H;", "* winplates::g_H + 2.0f;"), 1)))
        case("a path the map does not know (a new top-level doc: the full gate)", lambda: None, "unmapped",
             repo=clone_with("unm", "docs/ZZ_SELFTEST_PLANT.md", "a new document no rule names"))
        case("a change not committed (the working tree counts)", lambda: None, "compare_screen.cpp",
             repo=clone_with("wt", "core/game/screens/compare_screen.cpp", "// (scene_check selftest: not committed)", commit=False))
        case("a reach map that does not load (fails closed)", lambda: None, "nets_reach.psd1's Nets table does not read",
             repo=clone_with("map", "tools/test/nets_reach.psd1", lambda t: t.replace("@{", "@{ (", 1)))
        # the controls: changes the map gives no page net - a document (no net) and a speedrun-only rule file (the unit builds)
        case("a document changed (no net): still current", lambda: None, "0 OLD", exit_wanted=0,
             repo=clone_with("doc", "docs/HARNESS.md", "(scene_check selftest: a document line)"))
        case("a speedrun-only file changed (unit builds only): still current", lambda: None, "0 OLD", exit_wanted=0,
             repo=clone_with("spd", "modules/speedrun/src/split_rules.h", "// (scene_check selftest: a speedrun rule)"))

        # a file added at the scenes' build commit and changed alone after it (VERIFIER 3's c3a recipe, now by the map)
        c = clone_with("zz", "core/game/zz_plant.h", "#pragma once\n// v1")
        v1 = git(c, "rev-parse", "HEAD")[1]
        open(os.path.join(c, "core", "game", "zz_plant.h"), "a", encoding="utf-8").write("// v2\n")
        subprocess.run(["git", "-C", c] + ident + ["commit", "--quiet", "--no-verify", "-m", "v2", "--", "core/game/zz_plant.h"], check=True)

        def at_v1():
            for p in glob.glob(os.path.join(lib, "*", "*.flpage.json")):
                head_edit(p[:-12], build=v1[:8])
        case("a header added at the build, changed alone after it", at_v1, "zz_plant.h", repo=c)
        shutil.rmtree(base)
        shutil.copytree(clean, base)
        code, out = run_check(base)
        results.append(code == 0)
        print(f"{'ok' if code == 0 else 'WRONG'}: built at HEAD and nothing changed since, on a fresh copy: exit {code}")
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    bad = results.count(False)
    print(f"scene_check selftest: {len(results) - bad} of {len(results)} as wanted")
    return 1 if bad else 0


def main():
    ap = argparse.ArgumentParser(description="the pages' scene library checked (audit 306_)")
    ap.add_argument("--library", default=os.path.join(REPO, "research", "experience", "bench", "scenes"))
    ap.add_argument("--flbench", default=os.path.join(REPO, "build", "bench", "flbench.exe"))
    ap.add_argument("--repo", default=REPO)
    ap.add_argument("--expect", choices=["default", "none"], default="default")
    ap.add_argument("--target", default="")
    ap.add_argument("--exe", default=os.path.join(REPO, "Install", "Freelancer HD Edition", "EXE", "Freelancer.exe"),
                    help="the install's Freelancer.exe: every current scene of the target its size names must carry its hash")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    return selftest(a) if a.selftest else check(a)


if __name__ == "__main__":
    sys.exit(main())
