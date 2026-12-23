"""The scene mixes' lines in the review tool (data/mixes.tsv, drafted by mix_align.py): list, show, edit, re-align.

The maintainer (29 Oct 2026): "the subtitles tool [should] properly support a full review and edit of these mixes, complete
with alignment support". A mix line has no clip of its own: it is a window (start / end, seconds on the mix's clock) of
the mix's clip, so the page plays the mix from the line's start and stops at its end. Item numbers: MIX_BASE - k = row k
of mixes.tsv (dialogue lines are >= 0, the story order's movie lines -1 and below, far above MIX_BASE).

Edits (POST /api/mix): save (text, speaker, window; marks the line reviewed: column `reviewed` = who + date), split
before a word (in the pause between the halves), insert an empty line after, delete, fit the window to the aligned
words. A save or fit whose window overlaps a neighbour moves the neighbour's edge (a rolling edit: MixLines.roll). Every edit rewrites mixes.tsv
atomically under the tool's lock and asks for an alignment: the aligner (aligner/align_words.py --movies-only, its own
environment) runs in the background, one run at a time, again when edits came in during a run; it re-aligns only lines
whose text or window changed (incremental), and the page refreshes the word strip when it is done (GET /api/align).
Only the project's own data/mixes.tsv is aligned (a scratch copy, the unit tests: never).
"""
import base64
import math
import subprocess
import sys
import threading
import time
from pathlib import Path

import merge
import tsvio

HERE = Path(__file__).resolve().parent
MIX_BASE = -1_000_000
HEADER = ["mix", "start", "end", "speaker", "text", "note", "reviewed"]
PROJECT_MIXES = HERE.parent / "data" / "mixes.tsv"
ALIGNER = HERE.parent / "aligner"
# neighbouring lines of one mix stay this far apart, and no line gets shorter than MIN_LEN (the window drag's minimum):
# a save, fit or split that would overlap a neighbour moves the neighbour's edge (a rolling edit; maintainer, 1 Nov 2026)
GAP, MIN_LEN = 0.1, 0.1


def pause_in(words: list, at: int, env=None):
    """The pause before word `at` (the timing() view's words, ms): (start s, end s), or None. The word ends first (the
    aligner's ends_ms / the hand-placed ends cut a word where a measured pause begins); where they leave no gap, the
    quietest run of the clip's envelope (review_server.peaks: {"rate", "levels"}) between the two words' starts."""
    a, b = words[at - 1], words[at]
    if a["ms"] < 0 or b["ms"] < 0 or b["ms"] <= a["ms"]:
        return None
    if 0 <= a["end"] < b["ms"] and a["end"] > a["ms"]:
        return a["end"] / 1000, b["ms"] / 1000
    if not env or not env.get("levels"):
        return None
    rate, lv = env["rate"], env["levels"]
    # from 0.1 s into the word before (a quiet start - an aligner start before the onset - is not the pause after it)
    i0 = int((a["ms"] + 100) / 1000 * rate) + 1
    i1 = min(len(lv), int(b["ms"] / 1000 * rate))
    if i1 - i0 < 3:
        return None
    # smoothed over 30 ms: a scene mix's music / room floor flickers, and the pause is where it is the floor only
    raw = lv[max(0, i0 - 3):min(len(lv), i1 + 3)]
    sm = [sum(raw[j:j + 6]) / len(raw[j:j + 6]) for j in range(len(raw))]
    seg = sm[i0 - max(0, i0 - 3):][:i1 - i0]
    lo, hi = min(seg), max(seg)
    if hi - lo < 16:  # flat: no pause to see
        return None
    thr = lo + (hi - lo) * 0.25
    best, run = (0, 0), None
    for i, v in enumerate(seg + [256]):
        if v <= thr:
            run = i if run is None else run
        elif run is not None:
            if i - run > best[1] - best[0]:
                best = (run, i)
            run = None
    if best[1] - best[0] < 6:  # under 30 ms: a dip between syllables, not a pause
        return None
    return (i0 + best[0]) / rate, (i0 + best[1]) / rate


def fnv1a(s: str) -> str:
    h = 0x811C9DC5
    for b in s.encode("utf-8"):
        h = ((h ^ b) * 0x01000193) & 0xFFFFFFFF
    return f"{h:08x}"


def secs(v) -> float:
    try:
        return float(v)
    except (TypeError, ValueError):
        return 0.0


class Aligner:
    """The background alignment run (one at a time; a request during a run starts another after it)."""

    MODES = {"movies": "--movies-only", "overrides": "--overrides-only"}  # movies: also does the overrides' work

    def __init__(self, enabled: bool, on_done):
        self.enabled, self.on_done = enabled, on_done
        self.lock = threading.Lock()
        self.running, self.pending, self.last, self.runs = False, set(), "", 0

    def request(self, mode: str = "movies"):
        """mode movies: the movie / mix lines whose text or window changed (and the hand-placed timings); overrides:
        only the hand-placed timings (words edits changed in them; data/word_times.tsv)."""
        if not self.enabled:
            self.last = "alignment off (not the project's data folder)"
            return
        with self.lock:
            self.pending.add(mode)
            if self.running:
                return
            self.running = True
        threading.Thread(target=self._run, daemon=True).start()

    def _run(self):
        while True:
            with self.lock:
                mode = "movies" if "movies" in self.pending else "overrides"
                self.pending.clear()
            t0 = time.time()
            py = ALIGNER / ".venv" / "Scripts" / "python.exe"
            try:
                r = subprocess.run([str(py), "-I", str(ALIGNER / "align_words.py"), self.MODES[mode]],
                                   capture_output=True, text=True, encoding="utf-8", cwd=str(ALIGNER),
                                   # no console window flashing up when the tool runs windowless (review.cmd)
                                   creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
                tail = [l for l in r.stdout.splitlines() if l.startswith(("mixes:", "hand-placed", "done:"))]
                self.last = (f"aligned in {time.time() - t0:.0f} s: " + "; ".join(tail)) if r.returncode == 0 \
                    else "the aligner failed: " + (r.stderr or r.stdout)[-400:]
            except OSError as e:
                self.last = f"the aligner did not start: {e}"
            self.runs += 1
            self.on_done()
            with self.lock:
                if not self.pending:
                    self.running = False
                    return

    def status(self):
        return {"running": self.running, "pending": bool(self.pending), "last": self.last, "runs": self.runs}


def ms_list(s: str) -> list:
    """A word-time row's comma-separated ms field ("" -> []; a bad item -> -1)."""
    out = []
    for x in (s or "").split(","):
        try:
            out.append(int(x))
        except ValueError:
            out.append(-1)
    return out if (s or "").strip() else []


def timing(words: list, starts: list, ends: list, end_ms: int, state: str, realign=()):
    """The word strip / timeline's view of a line: per word its start and end (ms; -1 = not placed). Ends come from the
    hand-placed timings or the aligner's ends_ms (a word cut where a measured pause begins, so pauses show as gaps:
    align_words.word_ends); without them a word ends where the next placed one starts (the last at the line's end)."""
    if not ends or len(ends) != len(words):
        ends = []
        for i, s in enumerate(starts):
            nxt = next((x for x in starts[i + 1:] if x >= 0), end_ms)
            ends.append(nxt if s >= 0 else -1)
    return {"state": state, "end_ms": end_ms, "collapsed": 0 if state == "manual" else None,
            "words": [{"w": w, "ms": starts[i], "end": ends[i], "realign": i in realign} for i, w in enumerate(words)]}


class MixLines:
    def __init__(self, path: Path, out: Path, clips: dict, lock, overrides=None, on_aligned=None, envelope=None):
        """path = data/mixes.tsv; out = the pipeline's out/ (word time cache); clips = {mix id lower: the mix clip's
        line (review_server's line dict)}; lock = the tool's write lock; overrides = word_overrides.Overrides (the
        hand-placed timings, shared with the tool's dialogue lines); on_aligned = called after each aligner run;
        envelope = clip line -> review_server.peaks' dict (the loudness envelope; Split looks for the pause in it)."""
        self.path, self.out, self.clips, self.lock, self.overrides = path, out, clips, lock, overrides
        self.envelope = envelope

        def done():
            self.load_words()
            if self.overrides:
                self.overrides.load()
            if on_aligned:
                on_aligned()
        self.aligner = Aligner(path.resolve() == PROJECT_MIXES.resolve(), done)
        self.load()
        self.load_words()

    # ------------------------------------------------------------ the file
    def load(self):
        self.comments, self.rows = [], []
        if not self.path.exists():
            return
        text = tsvio.read_text(self.path)
        head = None
        for raw in text.splitlines():
            if raw.startswith("#"):
                self.comments.append(raw)
                continue
            if not raw.strip():
                continue
            p = raw.split("\t")
            if head is None:
                head = p
                continue
            self.rows.append(dict(zip(head, p + [""] * len(head))))  # a file without `reviewed` yet: none reviewed
        for r in self.rows:
            for h in HEADER:
                r.setdefault(h, "")

    def write(self):
        body = "".join(c + "\n" for c in self.comments) + "\t".join(HEADER) + "\n" + "".join(
            "\t".join(" ".join(str(r.get(h, "")).split()) for h in HEADER) + "\n" for r in self.rows)
        tsvio.atomic_write(self.path, body)

    def load_words(self):
        """{(mix lower, text fnv): word row} of the aligner's mix rows (its cache holds every row, suspects too)."""
        self.words_by = {}
        for path in (self.out / "word_times_cache.tsv", self.path.parent / "word_times.tsv"):
            if path.exists():
                for r in merge.tsv(path):
                    if r.get("voice") == "mix":
                        self.words_by[(r["id"].lower(), r.get("text_fnv", ""))] = r
                break

    # ------------------------------------------------------------ items
    @staticmethod
    def is_item(n: int) -> bool:
        return n <= MIX_BASE

    @staticmethod
    def n_of(k: int) -> int:
        return MIX_BASE - k

    def row(self, n: int):
        k = MIX_BASE - n
        return self.rows[k] if 0 <= k < len(self.rows) else None

    def order(self):
        """Row indices by mix, then start."""
        return sorted(range(len(self.rows)), key=lambda k: (self.rows[k]["mix"].lower(), secs(self.rows[k]["start"]), k))

    def queue(self, show_done: bool, search: str = "", mix: str = ""):
        out = []
        for k in self.order():
            r = self.rows[k]
            if not show_done and r["reviewed"]:
                continue
            if mix and r["mix"].lower() != mix.lower():
                continue
            if search and search not in (r["mix"] + " " + r["speaker"] + " " + r["text"] + " " + r["note"]).lower():
                continue
            out.append(self.n_of(k))
        return out

    def open_count(self):
        return sum(1 for r in self.rows if not r["reviewed"])

    def of_mix(self, mix: str):
        """[(k, row)] of one mix, by start."""
        return [(k, self.rows[k]) for k in self.order() if self.rows[k]["mix"].lower() == mix.lower()]

    def words(self, r):
        """As review_server.word_info: the line's words with their start (ms on the mix clock; -1 = not placed)."""
        words = r["text"].split()
        o = self.overrides.get(r["mix"], "mix", r["text"]) if self.overrides else None
        if o:  # hand-placed (the timeline)
            return timing(words, o["starts"], o["ends"], o["end_ms"], "manual", o["realign"])
        row = self.words_by.get((r["mix"].lower(), fnv1a(r["text"])))
        if row is None:
            state = "aligning" if self.aligner.running or self.aligner.pending else "none"
            return timing(words, [-1] * len(words), [], 0, state)
        starts = []
        for s in row.get("starts_ms", "").split(","):
            try:
                starts.append(int(s))
            except ValueError:
                starts.append(-1)
        ok = len(starts) == len(words)
        w = timing(words, starts if ok else [-1] * len(words), ms_list(row.get("ends_ms")) if ok else [],
                   int(secs(row.get("end_ms"))), "current" if ok else "stale")
        w["collapsed"] = int(secs(row.get("collapsed")))
        return w

    def findings(self, r, w):
        """Why the line's window or text may be off (as the aligner's suspect list says it)."""
        out = []
        if w["state"] not in ("current", "manual"):
            return out
        placed = [x["ms"] / 1000 for x in w["words"] if x["ms"] >= 0]
        unplaced = len(w["words"]) - len(placed)
        s, e = secs(r["start"]), secs(r["end"])
        if unplaced:
            out.append(f"{unplaced} of {len(w['words'])} words not placed by the aligner")
        if placed and placed[0] < s - 0.15:
            out.append(f"speech starts {s - placed[0]:.2f} s before the window")
        if placed and placed[0] > s + 0.5:
            out.append(f"speech starts {placed[0] - s:.2f} s after the window's start")
        if w["end_ms"] / 1000 > e + 0.15:
            out.append(f"speech ends {w['end_ms'] / 1000 - e:.2f} s after the window")
        return out

    def item(self, n: int, story=None):
        r = self.row(n)
        if r is None:
            return {"n": n, "error": "no such mix line (the file changed: reload the list)"}
        k = MIX_BASE - n
        clip = self.clips.get(r["mix"].lower())
        lines = self.of_mix(r["mix"])
        at = next(i for i, (kk, _) in enumerate(lines) if kk == k)
        near = [{"n": self.n_of(kk), "start": x["start"], "end": x["end"], "speaker": x["speaker"], "text": x["text"],
                 "reviewed": bool(x["reviewed"]), "current": kk == k} for kk, x in lines[max(0, at - 5):at + 6]]
        note = r["note"]
        heard = note.split("heard: ", 1)[1].strip() if "heard: " in note else ""
        script = note.split(": ", 2)[2].strip() if "; the script line " in note and note.count(": ") >= 2 else ""
        w = self.words(r)
        return {"n": n, "mixline": {h: r[h] for h in HEADER}, "index": at + 1, "count": len(lines),
                "clip": clip["n"] if clip else None, "sec": clip["sec"] if clip else 0, "near": near,
                "speakers": sorted({x["speaker"] for _, x in lines if x["speaker"]}),
                "heard": heard, "script": script, "words": w, "findings": self.findings(r, w),
                "align": self.aligner.status(), "story": story}

    # ------------------------------------------------------------ edits
    def levels(self, clip):
        """The clip's envelope as {"rate", "levels": [0-255 per frame]}, or None (no clip, ffmpeg missing: Split then
        uses the word ends alone)."""
        if not clip or not self.envelope:
            return None
        try:
            p = self.envelope(clip)
            return {"rate": p["rate"], "levels": list(base64.b64decode(p["peaks"]))}
        except Exception:  # noqa: BLE001 - fails closed: no envelope
            return None

    def roll(self, k: int, s: float, e: float):
        """A rolling edit before row k takes the window s..e: a neighbour (same mix, by start) the window overlaps gets
        its near edge moved to GAP from it; where that would leave the neighbour shorter than MIN_LEN, the window's
        edge stops there instead (order kept). Lines that only touch or sit close are left as they are. Returns
        (s, e, [what moved]) or an error string."""
        r = self.rows[k]
        lines = [kk for kk, _ in self.of_mix(r["mix"])]
        at = lines.index(k)
        prev = self.rows[lines[at - 1]] if at > 0 else None
        nxt = self.rows[lines[at + 1]] if at + 1 < len(lines) else None
        notes, s, e = [], round(s, 2), round(e, 2)
        if prev and secs(prev["end"]) > s + 1e-6:
            ps = secs(prev["start"])
            if s - GAP < ps + MIN_LEN - 1e-6:
                s = round(ps + MIN_LEN + GAP, 2)
                notes.append(f"start held at {s:.2f} (the line before keeps {MIN_LEN:.1f} s)")
            prev["end"] = f"{s - GAP:.2f}"
            notes.append(f"the line before now ends at {prev['end']}")
        if nxt and secs(nxt["start"]) < e - 1e-6:
            ne = secs(nxt["end"])
            if e + GAP > ne - MIN_LEN + 1e-6:
                e = round(ne - MIN_LEN - GAP, 2)
                notes.append(f"end held at {e:.2f} (the line after keeps {MIN_LEN:.1f} s)")
            nxt["start"] = f"{e + GAP:.2f}"
            notes.append(f"the line after now starts at {nxt['start']}")
        if e - s < MIN_LEN - 1e-6:
            return "no room between the neighbouring lines: move one of them first"
        return s, e, notes

    def edit(self, n: int, body: dict, who: str):
        """One edit; returns {"ok", "n" (the line to show next)} or {"error"}."""
        with self.lock:
            self.load()  # the file as it is now (another tool or a commit may have changed it)
            r = self.row(n)
            if r is None:
                return {"error": "no such mix line (the file changed: reload the list)"}
            k = MIX_BASE - n
            act = body.get("action", "save")
            clip = self.clips.get(r["mix"].lower())
            dur = clip["sec"] if clip and clip["sec"] else 1e9
            stamp = f"{who} {time.strftime('%Y-%m-%d')}"
            show, notes = n, []
            if act == "save":
                text = " ".join(str(body.get("text", r["text"])).split())
                s, e = secs(body.get("start", r["start"])), secs(body.get("end", r["end"]))
                if not text:
                    return {"error": "empty text: delete the line instead"}
                # an end past the recording is trimmed to it (a mix's last line ends near the clip's end, and the
                # timeline or a draft may put it a little past: refusing made the last line unsavable, 1 Nov 2026)
                e = min(e, dur)
                if not (0 <= s < e):
                    return {"error": f"the window must run forwards inside the mix (0 - {dur:.2f} s)"}
                rolled = self.roll(k, s, e)  # an overlapped neighbour's edge moves with the window
                if isinstance(rolled, str):
                    self.load()
                    return {"error": rolled}
                s, e, notes = rolled
                if self.overrides and text != r["text"]:  # hand-placed timings follow the edit (word_overrides.carry)
                    self.overrides.retext(r["mix"], "mix", r["text"], text, who)
                r.update({"text": text, "speaker": " ".join(str(body.get("speaker", r["speaker"])).split()),
                          "start": f"{s:.2f}", "end": f"{e:.2f}", "reviewed": stamp})
            elif act == "fit":
                w = self.words(r)
                placed = [x["ms"] for x in w["words"] if x["ms"] >= 0]
                if w["state"] != "current" or not placed:
                    return {"error": "no aligned words for this text yet"}
                nxt = [secs(x["start"]) for kk, x in self.of_mix(r["mix"]) if secs(x["start"]) > secs(r["start"])]
                s = int(placed[0] / 50) * 50 / 1000
                e = -(-int(w["end_ms"] + 200) // 50) * 50 / 1000
                if nxt:
                    e = min(e, nxt[0])
                rolled = self.roll(k, s, min(e, dur))  # the fitted start may overlap the line before
                if isinstance(rolled, str):
                    self.load()
                    return {"error": rolled}
                s, e, notes = rolled
                r.update({"start": f"{s:.2f}", "end": f"{e:.2f}"})
            elif act == "split":
                words = r["text"].split()
                at = int(body.get("at", 0))
                if len(words) < 2:
                    return {"error": "a one-word line cannot be split (Insert line after adds a line)"}
                if not 0 < at < len(words):
                    return {"error": "split before a word inside the line (not its first word)"}
                w = self.words(r)
                s, e = secs(r["start"]), secs(r["end"])
                # the two halves part in the pause between the words (maintainer, 1 Nov 2026: "newly split lines need to be
                # properly separated by default"): the second starts on its first word as before (aligned or placed
                # by hand; the even share of the window without timings), the first ends where the pause before that
                # word starts - at least GAP before the second (a pause shorter than GAP: GAP before the word)
                timed = w["state"] in ("current", "manual")
                ms = w["words"][at]["ms"] if timed else -1
                # integer ms (the word's own time, rounded window edges): a float test `cut * 1000 == ms` lost the
                # pause for ~1.3 % of the ms values (e.g. 1001)
                from_word = timed and round(s * 1000) < ms < round(e * 1000)
                cut = ms / 1000 if from_word else s + (e - s) * at / len(words)
                gap = pause_in(w["words"], at, self.levels(clip)) if from_word else None
                if gap and not s < gap[0]:
                    gap = None
                second_start = round(cut, 2)
                first_end = min(math.floor(gap[0] * 100 + 1e-6) / 100 if gap else 1e9, round(second_start - GAP, 2))
                no_room = first_end - s < MIN_LEN - 1e-6 or e - second_start < MIN_LEN - 1e-6
                if no_room:
                    first_end = second_start = round(cut, 2)  # no room for a gap: the cut as before (touching)
                notes = [f"split at {second_start:.2f} s (no room for a gap: a half would be under {MIN_LEN} s)"
                         if no_room else
                         f"split in the pause {first_end:.2f}-{second_start:.2f} s" if gap else
                         f"split at {second_start:.2f} s (no pause found)"]
                second = dict(r, text=" ".join(words[at:]), start=f"{second_start:.2f}", reviewed="")
                o = self.overrides.get(r["mix"], "mix", r["text"]) if self.overrides else None
                if o:  # each half keeps its words' hand-placed timings
                    for half, part in ((" ".join(words[:at]), slice(0, at)), (second["text"], slice(at, None))):
                        if any(x >= 0 for x in o["starts"][part]):
                            self.overrides.put(r["mix"], "mix", half, o["starts"][part], o["ends"][part], who,
                                               check=False)
                    self.overrides.drop(r["mix"], "mix", r["text"])
                r.update({"text": " ".join(words[:at]), "end": f"{first_end:.2f}", "reviewed": ""})
                self.rows.insert(k + 1, second)
                show = self.n_of(k + 1)  # the new line opens: its window starts on its first word (maintainer, 1 Nov 2026)
            elif act == "insert":
                lines = self.of_mix(r["mix"])
                nxt = [secs(x["start"]) for _, x in lines if secs(x["start"]) > secs(r["start"])]
                s = secs(r["end"])
                e = min(nxt[0] if nxt else dur, s + 2.0, dur)
                if e <= s:
                    return {"error": "no room after this line: shorten it first"}
                self.rows.insert(k + 1, {h: "" for h in HEADER} | {"mix": r["mix"], "speaker": r["speaker"],
                                 "start": f"{s:.2f}", "end": f"{e:.2f}", "note": f"added by {stamp}"})
                show = self.n_of(k + 1)
            elif act == "delete":
                if self.overrides:
                    self.overrides.drop(r["mix"], "mix", r["text"])
                del self.rows[k]
                rest = [kk for kk, x in self.of_mix(r["mix"])]
                show = self.n_of(min(k, len(self.rows) - 1)) if not rest else \
                    self.n_of(min(rest, key=lambda kk: abs(kk - k)))
            else:
                return {"error": f"unknown action {act}"}
            self.write()
        self.aligner.request()
        # notes: what the edit did beyond what was asked (the pause a split found, a neighbour's edge it moved)
        return {"ok": True, "n": show, "structure": act in ("split", "insert", "delete"), "notes": notes}
