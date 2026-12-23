"""The scene mix lines in the review tool (mix_review.py) on a synthetic data/mixes.tsv: listing, saving, the window
checks, split / insert / delete, fitting to word times, and that a scratch file never starts the aligner."""
import base64
import random
import tempfile
import threading
import unittest
from pathlib import Path

import mix_review
import tsvio

ROWS = [
    ["mix_a", "1.00", "3.00", "Trent", "Hello there, Juni.", "[check] heard: hello there juni", ""],
    ["mix_a", "3.50", "6.00", "Juni", "We have to go now.", "", ""],
    ["mix_b", "0.50", "2.00", "King", "Ready.", "", ""],
]


class MixLines(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        root = Path(self.tmp.name)
        (root / "data").mkdir()
        (root / "out").mkdir()
        self.path = root / "data" / "mixes.tsv"
        tsvio.atomic_write(self.path, "# test\n" + "\t".join(mix_review.HEADER) + "\n" +
                           "".join("\t".join(r) + "\n" for r in ROWS))
        # word rows of the first line (the aligner's cache format): starts at 1.10 / 1.60 / 2.20 s, ends 2.80 s
        tsvio.atomic_write(root / "out" / "word_times_cache.tsv",
                           "id\tvoice\ttext_fnv\taudio_sha1\tend_ms\tstarts_ms\tcollapsed\n"
                           f"mix_a\tmix\t{mix_review.fnv1a(ROWS[0][4])}\tx\t2800\t1100,1600,2200\t0\n")
        clips = {"mix_a": {"n": 7, "sec": 10.0}, "mix_b": {"n": 8, "sec": 4.0}}
        self.m = mix_review.MixLines(self.path, root / "out", clips, threading.Lock())

    def tearDown(self):
        self.tmp.cleanup()

    def n(self, k):
        return mix_review.MixLines.n_of(k)

    def test_scratch_file_never_aligns(self):
        self.assertFalse(self.m.aligner.enabled)

    def test_queue_and_counts(self):
        self.assertEqual(self.m.queue(False), [self.n(0), self.n(1), self.n(2)])
        self.assertEqual(self.m.open_count(), 3)
        self.assertEqual(self.m.queue(False, "juni"), [self.n(0), self.n(1)])

    def test_item(self):
        it = self.m.item(self.n(0))
        self.assertEqual((it["clip"], it["index"], it["count"]), (7, 1, 2))
        self.assertEqual(it["heard"], "hello there juni")
        self.assertEqual(it["words"]["state"], "current")
        self.assertEqual([w["ms"] for w in it["words"]["words"]], [1100, 1600, 2200])
        self.assertEqual(self.m.item(self.n(1))["words"]["state"], "none")

    def test_save_marks_reviewed_and_writes(self):
        r = self.m.edit(self.n(1), {"action": "save", "text": " We  have to go! ", "speaker": "Juni",
                                    "start": 3.4, "end": 6.1}, "user")
        self.assertTrue(r["ok"])
        rows = tsvio.read_tsv(self.path)
        self.assertEqual(rows[1]["text"], "We have to go!")
        self.assertEqual((rows[1]["start"], rows[1]["end"]), ("3.40", "6.10"))
        self.assertTrue(rows[1]["reviewed"].startswith("user "))
        self.assertEqual(self.m.queue(False), [self.n(0), self.n(2)])

    def test_bad_window_refused(self):
        self.assertIn("error", self.m.edit(self.n(2), {"action": "save", "text": "Ready.", "start": 2, "end": 1}, "u"))
        self.assertIn("error", self.m.edit(self.n(2), {"action": "save", "text": "Ready.", "start": 5, "end": 9}, "u"))
        self.assertIn("error", self.m.edit(self.n(2), {"action": "save", "text": " ", "start": 0.5, "end": 2}, "u"))

    def test_last_line_end_past_the_clip_is_trimmed(self):  # a mix's last line could not be saved (maintainer, 1 Nov 2026)
        self.assertTrue(self.m.edit(self.n(2), {"action": "save", "text": "Ready.", "start": 1, "end": 4.08}, "u")["ok"])
        self.assertEqual(tsvio.read_tsv(self.path)[2]["end"], "4.00")  # mix_b's clip is 4.0 s long

    def test_one_word_line_cannot_be_split(self):
        self.assertIn("one-word", self.m.edit(self.n(2), {"action": "split", "at": 1}, "u")["error"])

    def test_split_at_a_timed_word(self):
        r = self.m.edit(self.n(0), {"action": "split", "at": 2}, "user")
        self.assertTrue(r["ok"] and r["structure"])
        self.assertEqual(r["n"], self.n(1))  # the new second line is the one shown (and played from its start)
        rows = tsvio.read_tsv(self.path)
        self.assertEqual([x["text"] for x in rows[:2]], ["Hello there,", "Juni."])
        # no pause known (no word ends, no envelope): the second starts on its word, the first ends GAP before
        self.assertEqual((rows[0]["end"], rows[1]["start"], rows[1]["end"]), ("2.10", "2.20", "3.00"))
        self.assertIn("no pause found", r["notes"][0])

    def test_insert_and_delete(self):
        r = self.m.edit(self.n(0), {"action": "insert"}, "user")
        rows = tsvio.read_tsv(self.path)
        self.assertEqual(len(rows), 4)
        self.assertEqual((rows[1]["start"], rows[1]["end"], rows[1]["text"]), ("3.00", "3.50", ""))
        self.assertEqual(r["n"], self.n(1))
        self.m.edit(self.n(1), {"action": "delete"}, "user")
        self.assertEqual([x["text"] for x in tsvio.read_tsv(self.path)], [r[4] for r in ROWS])

    def test_fit_window_to_words(self):
        self.m.edit(self.n(0), {"action": "fit"}, "user")
        row = tsvio.read_tsv(self.path)[0]
        self.assertEqual((row["start"], row["end"]), ("1.10", "3.00"))  # end 2.8 + 0.2 s
        self.assertIn("error", self.m.edit(self.n(1), {"action": "fit"}, "user"))  # no word times


def windows(path):
    """[(mix, start, end)] of a mixes.tsv, by mix and start."""
    return sorted((x["mix"], float(x["start"]), float(x["end"])) for x in tsvio.read_tsv(path))


class SplitAndRoll(unittest.TestCase):
    """The maintainer's request of 1 Nov 2026: Split separates the halves in the pause between them; a window that overlaps
    a neighbour moves the neighbour's edge (a rolling edit), never leaving an overlap or a line under MIN_LEN."""
    setUp, tearDown, n = MixLines.setUp, MixLines.tearDown, MixLines.n

    def cache(self, starts, ends):
        tsvio.atomic_write(self.path.parent.parent / "out" / "word_times_cache.tsv",
                           "id\tvoice\ttext_fnv\taudio_sha1\tend_ms\tstarts_ms\tcollapsed\tends_ms\n"
                           f"mix_a\tmix\t{mix_review.fnv1a(ROWS[0][4])}\tx\t2800\t{starts}\t0\t{ends}\n")
        self.m.load_words()

    def check_invariants(self):
        w = windows(self.path)
        for (m1, s1, e1), (m2, s2, e2) in zip(w, w[1:]):
            if m1 == m2:
                self.assertLessEqual(e1, s2 + 1e-9, f"overlap {w}")
        for _, s, e in w:
            self.assertGreaterEqual(round(e - s, 2), mix_review.MIN_LEN, f"too short {w}")

    def test_split_in_the_pause_from_word_ends(self):
        self.cache("1100,1600,2200", "1500,1900,2700")  # "there," ends 1.90, "Juni." starts 2.20: a 0.3 s pause
        r = self.m.edit(self.n(0), {"action": "split", "at": 2}, "u")
        rows = tsvio.read_tsv(self.path)
        self.assertEqual((rows[0]["end"], rows[1]["start"]), ("1.90", "2.20"))
        self.assertIn("pause 1.90-2.20", r["notes"][0])
        self.check_invariants()

    def test_short_pause_widened_to_gap(self):
        self.cache("1100,1600,2200", "1500,2150,2700")  # a 50 ms pause: the first still ends GAP before "Juni."
        self.m.edit(self.n(0), {"action": "split", "at": 2}, "u")
        rows = tsvio.read_tsv(self.path)
        self.assertEqual((rows[0]["end"], rows[1]["start"]), ("2.10", "2.20"))

    def test_split_in_the_pause_from_the_envelope(self):
        # no word ends: the pause comes from the clip's envelope (5 ms frames). Quiet 1.55-1.70 s (the aligner's start
        # of "there," at 1.60 before its onset: not the pause after it) and 1.85-1.95 s (the pause); loud elsewhere
        rate = 200
        lv = [200] * (10 * rate)
        for i in list(range(int(1.55 * rate), int(1.70 * rate))) + list(range(int(1.85 * rate), int(1.95 * rate))):
            lv[i] = 6
        env = {"rate": rate, "peaks": base64.b64encode(bytes(lv)).decode()}
        seen = []
        self.m.envelope = lambda clip: seen.append(clip["n"]) or env
        r = self.m.edit(self.n(0), {"action": "split", "at": 2}, "u")
        rows = tsvio.read_tsv(self.path)
        self.assertEqual(seen, [7])  # mix_a's clip
        self.assertAlmostEqual(float(rows[0]["end"]), 1.85, delta=0.011)  # the envelope is smoothed over 30 ms
        self.assertEqual(rows[1]["start"], "2.20")  # the second on its word, as before
        self.assertIn("pause", r["notes"][0])

    def test_every_ms_of_the_cut_word_finds_its_pause(self):
        # a float `cut * 1000 == ms` test dropped the pause for ~1.3 % of ms values (1001, ...): sweep every ms
        lost = []
        for ms in range(0, 5001):
            self.tearDown()
            self.setUp()
            self.cache(f"1100,1300,{ms}", f"1200,{ms - 300},{ms + 100}")
            note = self.m.edit(self.n(0), {"action": "split", "at": 2}, "u").get("notes", [""])[0]
            if 1700 <= ms <= 2900:  # inside the window with room: the pause before the word is found
                if "in the pause" not in note:
                    lost.append((ms, note))
            elif 2910 <= ms < 3000:  # inside the window, the second half too short: says so, not "no pause"
                self.assertIn("no room", note, ms)
        self.assertEqual(lost, [])

    def test_no_room_says_so(self):
        self.cache("1100,1300,2950", "1200,2650,3000")  # the cut word 0.05 s before the window end
        note = self.m.edit(self.n(0), {"action": "split", "at": 2}, "u")["notes"][0]
        self.assertIn("no room", note)
        self.assertNotIn("in the pause", note)

    def test_envelope_failure_fails_closed(self):
        def boom(clip):
            raise OSError("ffmpeg missing")
        self.m.envelope = boom
        self.assertTrue(self.m.edit(self.n(0), {"action": "split", "at": 2}, "u")["ok"])
        self.assertEqual(tsvio.read_tsv(self.path)[1]["start"], "2.20")

    def test_save_rolls_the_next_line(self):
        r = self.m.edit(self.n(0), {"action": "save", "text": ROWS[0][4], "start": 1.0, "end": 4.0}, "u")
        rows = tsvio.read_tsv(self.path)
        self.assertEqual((rows[0]["end"], rows[1]["start"], rows[1]["end"]), ("4.00", "4.10", "6.00"))
        self.assertIn("the line after now starts at 4.10", r["notes"])
        self.check_invariants()

    def test_save_rolls_the_previous_line(self):
        self.m.edit(self.n(1), {"action": "save", "text": ROWS[1][4], "start": 2.0, "end": 6.0}, "u")
        rows = tsvio.read_tsv(self.path)
        self.assertEqual((rows[0]["start"], rows[0]["end"], rows[1]["start"]), ("1.00", "1.90", "2.00"))
        self.check_invariants()

    def test_roll_keeps_the_neighbour_at_min_len_and_order(self):
        # the end dragged to 5.95, past where the next line (3.50-6.00) could keep 0.1 s: the end stops at 5.80
        r = self.m.edit(self.n(0), {"action": "save", "text": ROWS[0][4], "start": 1.0, "end": 5.95}, "u")
        rows = tsvio.read_tsv(self.path)
        self.assertEqual((rows[0]["end"], rows[1]["start"], rows[1]["end"]), ("5.80", "5.90", "6.00"))
        self.assertTrue(any("end held" in x for x in r["notes"]))
        self.assertEqual([x["text"] for x in rows[:2]], [ROWS[0][4], ROWS[1][4]])  # order kept
        self.check_invariants()

    def test_touching_lines_left_alone(self):
        r = self.m.edit(self.n(0), {"action": "save", "text": ROWS[0][4], "start": 1.0, "end": 3.5}, "u")
        self.assertEqual(tsvio.read_tsv(self.path)[1]["start"], "3.50")
        self.assertEqual(r["notes"], [])

    def test_other_mix_untouched(self):
        self.m.edit(self.n(1), {"action": "save", "text": ROWS[1][4], "start": 0.2, "end": 6.0}, "u")
        rows = tsvio.read_tsv(self.path)
        self.assertEqual((rows[2]["start"], rows[2]["end"]), ("0.50", "2.00"))  # mix_b
        self.assertEqual(rows[0]["end"], "1.10")  # the line before held at its MIN_LEN; start held at 1.20
        self.assertEqual(rows[1]["start"], "1.20")
        self.check_invariants()

    def test_no_room_refused_and_nothing_written(self):
        tsvio.atomic_write(self.path, "\t".join(mix_review.HEADER) + "\n" + "".join("\t".join(r) + "\n" for r in [
            ["mix_a", "1.00", "1.10", "A", "one", "", ""], ["mix_a", "1.15", "1.25", "B", "two", "", ""],
            ["mix_a", "1.30", "1.45", "C", "three", "", ""]]))
        before = tsvio.read_text(self.path)
        # both neighbours keep MIN_LEN and GAP: 1.20..1.25 is left, under MIN_LEN
        r = self.m.edit(self.n(1), {"action": "save", "text": "two", "start": 1.0, "end": 1.45}, "u")
        self.assertIn("no room", r["error"])
        self.assertEqual(tsvio.read_text(self.path), before)
        self.assertEqual(self.m.rows[0]["end"], "1.10")  # the refused roll left nothing behind in memory

    def test_random_saves_never_leave_an_overlap(self):
        rnd = random.Random(7)
        for _ in range(60):
            k = rnd.randrange(2)
            s = round(rnd.uniform(0, 9), 2)
            e = round(s + rnd.uniform(0.05, 4), 2)
            self.m.edit(self.n(k), {"action": "save", "text": self.m.rows[k]["text"] or "x", "start": s, "end": e}, "u")
            self.check_invariants()


if __name__ == "__main__":
    unittest.main()
