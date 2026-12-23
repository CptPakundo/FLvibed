r"""Wait lint (bench v2 unit B9, day one; audit 321_ section 9, the 312_ freeze): no unbounded wait or join comes in unseen.

312_: HUD 2's map cells were stopped with WaitForSingleObject(thread, INFINITE) on the game's thread while the worker ran below
normal priority: 7-11 s with no frame. A grep-level lint (no reachability analysis, said plainly in 321_): every wait with no
timeout (INFINITE / -1 / 0xFFFFFFFF as the timeout, a thread's join(), a condition variable's or a future's wait() with no time) in
core\ and modules\, outside comments and strings, must be marked once in tools\test\wait_marks.tsv, by file and the line's trimmed text
(moving a line keeps its mark), with where it runs:

  worker  on FLvibed's own thread (a worker waiting for work, its stop or its helpers): never the game's thread
  stop    on the game's thread, joining a worker it told to end (a stop, an unload) or that has said it is ending (published
          its result); the note names what bounds the wait
  debt    the game's thread can wait with no bound during play: a known risk, to be fixed (a new one is never marked so lightly)

An unmarked site fails (exit 1); a mark that matches nothing is stale and fails too (the file stays true).

  research\tools\ocr\.venv\Scripts\python.exe -I tools\test\wait_lint.py [--list] [--selftest]
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MARKS = os.path.join(ROOT, "tools", "test", "wait_marks.tsv")
KINDS = ("worker", "stop", "debt")

# a Win32 wait whose timeout argument is INFINITE (or -1 / 0xFFFFFFFF), on one line
NO_TIMEOUT = re.compile(r"\bINFINITE\b|\b(?:WaitFor\w+|MsgWaitFor\w+|SignalObjectAndWait|SleepConditionVariable\w+|WaitOnAddress)\s*\([^;]*,\s*(?:-1|0xFFFFFFFF[uUlL]*|\(DWORD\)\s*-1)\s*[,)]")
# a thread's join, a condition variable's / future's wait with no time: .join() / ->join() / .wait(lock) / .wait()
JOIN = re.compile(r"(?:\.|->)join\s*\(\s*\)|(?:\.|->)wait\s*\(\s*(?:\w+\s*)?\)")

STRING = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'')
BLOCK = re.compile(r"/\*.*?\*/", re.S)


def scan_text(text):
    """(kind, trimmed line) per wait with no bound in one file's text."""
    text = BLOCK.sub(lambda m: "\n" * m.group(0).count("\n"), text)
    hits = []
    for line in text.splitlines():
        code = STRING.sub('""', line).split("//", 1)[0]
        if not code.strip():
            continue
        if NO_TIMEOUT.search(code):
            hits.append(("infinite", line.strip()))
        elif JOIN.search(code):
            hits.append(("join", line.strip()))
    return hits


def scan():
    out = []
    for top in ("core", "modules"):
        for d, _, files in os.walk(os.path.join(ROOT, top)):
            for f in sorted(files):
                if not f.endswith((".cpp", ".h", ".inc")):
                    continue
                p = os.path.join(d, f)
                rel = os.path.relpath(p, ROOT)
                with open(p, encoding="utf-8", errors="replace") as fh:
                    for kind, text in scan_text(fh.read()):
                        out.append((rel, kind, text))
    return out


def read_marks(path=MARKS):
    marks = {}
    if not os.path.exists(path):
        return marks
    with open(path, encoding="utf-8") as fh:
        for n, line in enumerate(fh, 1):
            line = line.rstrip("\n")
            if not line or line.startswith("#") or line.startswith("file\t"):
                continue
            parts = line.split("\t")
            if len(parts) < 4 or parts[2] not in KINDS or not parts[3].strip():
                raise SystemExit(f"wait_marks.tsv:{n}: needs file, text, a kind of {KINDS}, a note")
            marks[(parts[0], parts[1])] = (parts[2], parts[3])
    return marks


def judge(hits, marks):
    seen = set()
    unmarked = []
    for rel, kind, text in hits:
        seen.add((rel, text))
        if (rel, text) not in marks:
            unmarked.append((rel, kind, text))
    stale = [k for k in marks if k not in seen]
    return unmarked, stale


def selftest():
    hits = scan_text(
        "WaitForSingleObject(g_thread, INFINITE);\n"
        "if (WaitForSingleObject(h, 5000) == WAIT_TIMEOUT) {}\n"       # bounded: no hit
        "WaitForMultipleObjects(2, hs, TRUE, -1);\n"
        "for (std::thread& h : helpers) h.join();\n"
        "cv.wait(lock);\n"
        "cv.wait_for(lock, 5ms);\n"                                    # bounded: no hit
        "// WaitForSingleObject(x, INFINITE);\n"                       # comment: no hit
        'Log("joined with INFINITE");\n'                               # string: no hit
        "/* t.join(); */\n"                                            # block comment: no hit
    )
    assert [k for k, _ in hits] == ["infinite", "infinite", "join", "join"], hits
    # the ratchet: a planted INFINITE join on the real tree is unmarked; today's tree holds
    real = scan()
    marks = read_marks()
    unmarked, stale = judge(real, marks)
    assert not unmarked and not stale, (unmarked, stale)
    planted = real + [("modules\\hud\\src\\planted_selftest.cpp", "infinite", "WaitForSingleObject(g_worker, INFINITE);")]
    unmarked, _ = judge(planted, marks)
    assert unmarked == [("modules\\hud\\src\\planted_selftest.cpp", "infinite", "WaitForSingleObject(g_worker, INFINITE);")], unmarked
    print("wait_lint selftest: PASS")
    return 0


def main(argv):
    if "--selftest" in argv:
        return selftest()
    hits = scan()
    marks = read_marks()
    unmarked, stale = judge(hits, marks)
    if "--list" in argv:
        for rel, kind, text in hits:
            m = marks.get((rel, text))
            if m:
                print(f"{m[0]:6} {rel}: {text}  -- {m[1]}")
    for rel, kind, text in unmarked:
        print(f"UNMARKED {kind}: {rel}: {text}  (a wait with no bound: give it a timeout, or mark where it runs in tools\\test\\wait_marks.tsv)")
    for rel, text in stale:
        print(f"STALE mark (matches nothing): {rel}: {text}")
    counts = {}
    for k, (kind, _) in marks.items():
        if (k[0], k[1]) not in stale:
            counts[kind] = counts.get(kind, 0) + 1
    print("wait_lint: %d sites; marked %s; %d unmarked, %d stale" % (
        len(hits), ", ".join(f"{k} {counts.get(k, 0)}" for k in KINDS), len(unmarked), len(stale)))
    return 1 if unmarked or stale else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
