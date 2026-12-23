r"""Clock lint (bench v2 unit B2 step 1, audit 321_; critic finding X2 in 322_): FLvibed reads time through core\clock.h only.

A held or stepped frame (the bench's host, `fixeddt`) is the player's program only when every FLvibed timer runs on one clock that
the bench can drive. Today about a hundred files read a wall clock directly (padmenus' 250 ms settle is GetTickCount64, the 313_ /
315_ timers among them). This lint counts every direct clock read in core\ and modules\ (the calls below, outside comments and
strings) per file and holds the count to tools\test\clock_reads.tsv, a ratchet:

  NEW READ   a file not in the baseline reads a clock, or a file reads more than its baseline: use core\clock.h (flclock::)
  SHRANK     a file reads fewer than its baseline (moved onto the clock): lower its line (--shrink writes every lower count)
  HOST GAME  a host file calls flclock::Game* / World* (the host has no game clock: its copy of gameclock never advances)
  WIDEN      a source calls flclock:: while tools\test\nets_reach.psd1's core/clock.h rule is still marked narrow: make it every net

core\clock.h, core\clock_virtual.h and core\host\clockhost.cpp are the clock and are not counted. QueryPerformanceFrequency is a rate, not a read: not counted.

  research\tools\ocr\.venv\Scripts\python.exe -I tools\test\clock_lint.py [--list] [--shrink] [--selftest]
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
BASELINE = os.path.join(ROOT, "tools", "test", "clock_reads.tsv")
REACH = os.path.join(ROOT, "tools", "test", "nets_reach.psd1")
THE_CLOCK = os.path.join("core", "clock.h")
# the clock itself, not counted: the header, the virtual clock's arithmetic and its host half (the real reads it stands in for)
CLOCK_FILES = {THE_CLOCK, os.path.join("core", "clock_virtual.h"), os.path.join("core", "host", "clockhost.cpp")}
NARROW_MARK = "NARROW UNTIL THE FIRST CALLER"

# a direct read of a clock: the Win32 / multimedia / CRT time calls and the std::chrono clocks
READ = re.compile(
    r"\b(?:GetTickCount64|GetTickCount|QueryPerformanceCounter|timeGetTime|timeGetSystemTime|GetSystemTimeAsFileTime"
    r"|GetSystemTimePreciseAsFileTime|QueryUnbiasedInterruptTime(?:Precise)?|QueryInterruptTime(?:Precise)?"
    r"|QueryThreadCycleTime|QueryProcessCycleTime|GetSystemTime|GetLocalTime|__rdtsc|_time64|_ftime64|_ftime"
    r"|steady_clock|system_clock|high_resolution_clock)\b"
    r"|(?<![\w:.>])(?:std::)?clock\s*\(\s*\)|(?<![\w:.>])(?:std::)?time\s*\(\s*(?:nullptr|NULL|0)\s*\)")
GAME_CALL = re.compile(r"\bflclock::(?:Game|World)\w*")
ANY_CALL = re.compile(r"\bflclock::\w+")
# the host's sources (build.cmd :wraphost and :link: core\host, hook, log, text, the entry, loader, the buses, FLUF, each module's
# host part, the display module)
HOST = re.compile(r"^(core\\host\\|core\\(hook|log|text|flvibed|loader|settings_bus|hud_bus|fluf)\.|modules\\[^\\]+\\src\\host\\|modules\\display\\src\\)")

STRING = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'')
BLOCK = re.compile(r"/\*.*?\*/", re.S)


def strip(text):
    """The code only: comments and string / character literals out (line breaks kept)."""
    text = BLOCK.sub(lambda m: "\n" * m.group(0).count("\n"), text)
    out = []
    for line in text.splitlines():
        line = STRING.sub('""', line)
        out.append(line.split("//", 1)[0])
    return out


def count_reads(text):
    return sum(len(READ.findall(line)) for line in strip(text))


def sources():
    for top in ("core", "modules"):
        for d, _, files in os.walk(os.path.join(ROOT, top)):
            for f in sorted(files):
                if f.endswith((".cpp", ".h", ".inc")):
                    p = os.path.join(d, f)
                    yield os.path.relpath(p, ROOT), p


def scan():
    """-> {file: reads}, {file: game calls}, files calling flclock:: at all"""
    reads, games, callers = {}, {}, []
    for rel, p in sources():
        with open(p, encoding="utf-8", errors="replace") as fh:
            text = fh.read()
        if rel in CLOCK_FILES:
            continue
        n = count_reads(text)
        if n:
            reads[rel] = n
        code = "\n".join(strip(text))
        g = len(GAME_CALL.findall(code))
        if g:
            games[rel] = g
        if ANY_CALL.search(code):
            callers.append(rel)
    return reads, games, callers


def read_baseline(path=BASELINE):
    base = {}
    if not os.path.exists(path):
        return base
    with open(path, encoding="utf-8") as fh:
        for n, line in enumerate(fh, 1):
            line = line.rstrip("\n")
            if not line or line.startswith("#") or line.startswith("file\t"):
                continue
            parts = line.split("\t")
            if len(parts) < 2 or not parts[1].isdigit():
                raise SystemExit(f"clock_reads.tsv:{n}: needs file, a count")
            base[parts[0]] = int(parts[1])
    return base


HEADER = ("# The clock lint's baseline (tools\\test\\clock_lint.py): each file's count of direct clock reads on 22 Nov 2026 (bench v2 unit B2\n"
          "# step 1). It may only shrink: a file moved onto core\\clock.h lowers or loses its line (clock_lint.py --shrink); a new read is refused.\n"
          "file\treads\n")


def write_baseline(counts, path=BASELINE):
    with open(path, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(HEADER)
        for f in sorted(counts):
            fh.write(f"{f}\t{counts[f]}\n")


def judge(reads, base, games, callers, reach_text):
    """-> list of problem lines"""
    bad = []
    for f in sorted(reads):
        if reads[f] > base.get(f, 0):
            bad.append(f"NEW READ: {f}: {reads[f]} direct clock read(s), the baseline allows {base.get(f, 0)}: read time through core\\clock.h (flclock::)")
    for f in sorted(base):
        if reads.get(f, 0) < base[f]:
            bad.append(f"SHRANK: {f}: {reads.get(f, 0)} read(s), the baseline says {base[f]}: lower its line in tools\\test\\clock_reads.tsv (clock_lint.py --shrink)")
    for f in sorted(games):
        if HOST.match(f):
            bad.append(f"HOST GAME: {f} calls flclock::Game* ({games[f]}x): the host has no game clock (core\\clock.h)")
    narrow = any("'core/clock.h'" in line and NARROW_MARK in line for line in reach_text.splitlines())
    if narrow and callers:
        bad.append(f"WIDEN: {', '.join(callers[:5])} call(s) flclock:: but tools\\test\\nets_reach.psd1's core/clock.h rule is still narrow: make it every net (Nets = @('all')) and drop its marker")
    return bad


def selftest():
    # the logic-only clocks: game time and world time (both gameclock's)
    assert len(GAME_CALL.findall("flclock::GameMs(); flclock::WorldSec(); flclock::WallMs();")) == 2
    assert count_reads("DWORD t = GetTickCount();\nULONGLONG u = GetTickCount64(); // GetTickCount64 again\n") == 2
    assert count_reads('Log("GetTickCount64 says %u", 1);\n/* QueryPerformanceCounter(&c); */\n') == 0
    assert count_reads("auto t = std::chrono::steady_clock::now(); QueryPerformanceCounter(&c); timeGetTime();\n") == 3
    assert count_reads("QueryPerformanceFrequency(&f); flclock::WallMs(); x.time(0); mytime(0);\n") == 0
    assert count_reads("time_t n = time(nullptr); clock_t c = clock();\n") == 2
    # the ratchet: a planted read in a file the baseline does not hold, a read more, a read fewer, a host's game call
    base = {"core\\game\\a.cpp": 2}
    assert judge({"core\\game\\a.cpp": 2}, base, {}, [], "") == []
    assert judge({"core\\game\\a.cpp": 2, "modules\\x\\src\\new.cpp": 1}, base, {}, [], "")[0].startswith("NEW READ: modules\\x\\src\\new.cpp")
    assert judge({"core\\game\\a.cpp": 3}, base, {}, [], "")[0].startswith("NEW READ")
    assert judge({"core\\game\\a.cpp": 1}, base, {}, [], "")[0].startswith("SHRANK")
    assert judge({"core\\game\\a.cpp": 2}, base, {"core\\host\\h.cpp": 1, "core\\game\\g.cpp": 1}, [], "") == \
        ["HOST GAME: core\\host\\h.cpp calls flclock::Game* (1x): the host has no game clock (core\\clock.h)"]
    assert judge({}, {}, {}, ["modules\\hud\\src\\a.cpp"], "  @{ Globs = @('core/clock.h'); Nets = @() }   # " + NARROW_MARK)[0].startswith("WIDEN")
    assert judge({}, {}, {}, ["modules\\hud\\src\\a.cpp"], "  @{ Globs = @('core/clock.h'); Nets = @('all') }") == []
    # on the real tree: it holds, and one planted read in a new file fails it
    reads, games, callers = scan()
    base = read_baseline()
    with open(REACH, encoding="utf-8") as fh:
        reach = fh.read()
    planted = dict(reads)
    planted["modules\\hud\\src\\planted_selftest.cpp"] = count_reads("static ULONGLONG g_at = GetTickCount64();\n")
    got = judge(planted, base, games, callers, reach)
    assert any(x.startswith("NEW READ: modules\\hud\\src\\planted_selftest.cpp") for x in got), got
    print("clock_lint selftest: PASS")
    return 0


def main(argv):
    if "--selftest" in argv:
        return selftest()
    reads, games, callers = scan()
    base = read_baseline()
    if "--shrink" in argv:
        grown = [f for f in reads if reads[f] > base.get(f, 0)]
        if grown and os.path.exists(BASELINE):   # (no baseline yet: the first record)
            print(f"clock_lint --shrink: refused, {len(grown)} file(s) read more than the baseline ({', '.join(sorted(grown)[:5])}): the baseline never grows")
            return 1
        write_baseline({f: n for f, n in reads.items()})
        print(f"clock_lint --shrink: {BASELINE} now {len(reads)} files, {sum(reads.values())} reads")
        return 0
    if "--list" in argv:
        for f in sorted(reads):
            print(f"{reads[f]:4} {f}")
    with open(REACH, encoding="utf-8") as fh:
        bad = judge(reads, base, games, callers, fh.read())
    for b in bad:
        print(b)
    print(f"clock_lint: {sum(reads.values())} direct clock reads in {len(reads)} files (baseline {sum(base.values())} in {len(base)}); "
          f"{len(callers)} file(s) on core\\clock.h; {len(bad)} problem(s)")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
