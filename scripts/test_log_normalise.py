#!/usr/bin/env python3
"""Tests of log_normalise.py: python3 -B scripts/test_log_normalise.py

Two logs of the same behaviour from two images have to come out the same, whatever their
build ids, free RAM, uptime and durations; and a log that says one thing differently -
a word, a verdict, a count, an address, a line more - has to come out different, with
that line in the diff.
"""

import contextlib
import io
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import log_normalise  # noqa: E402

# Lines as the firmware writes them (bench logs of 1.8.0), with every figure the
# normaliser masks, and some it must not.
LOG = """[INFO] Boot: TRS-80 Model I Test Harness 1.8.0
[INFO] Boot: build fba5b62 (PlatformIO), library 2.2.1
[INFO] Boot: build fba5b62 (PlatformIO), library 2.2.1 75512219b9c1
[INFO] Boot: free RAM 4718 bytes
[WARN] Diag: reset INCONCLUSIVE, no press within 5000 ms
[INFO] DRAM: RESULT PASS errors=0 ms=102345
[WARN] Cassette: played Fur Elise, bus held 6977 ms without DRAM refresh
[INFO] EI: RESULT PASS ticks=40
[INFO] Report: firmware=1.8.0 build=fba5b62 library=2.2.1
[INFO] Report: path=PlatformIO libraryId=75512219b9c1
[INFO] Report: freeRam=2924 minFree=1535 uptime=125s
"""

# The same behaviour from another image: only what the normaliser masks differs.
OTHER_IMAGE = {
    "build fba5b62 (": "build 2a6fee7-dirty (",
    "library 2.2.1 75512219b9c1": "library 2.2.1 0123456789ab",
    "free RAM 4718": "free RAM 4700",
    "ms=102345": "ms=99001",
    "held 6977 ms": "held 7012 ms",
    "build=fba5b62": "build=2a6fee7-dirty",
    "libraryId=75512219b9c1": "libraryId=0123456789ab",
    "freeRam=2924 minFree=1535 uptime=125s": "freeRam=2900 minFree=1400 uptime=131s",
}


def changed(text, replacements):
    for old, new in replacements.items():
        assert old in text, old
        text = text.replace(old, new)
    return text


class Masks(unittest.TestCase):
    def test_every_figure_an_image_changes_is_masked(self):
        lines = [log_normalise.normalised(line) for line in LOG.splitlines()]
        self.assertIn("[INFO] Boot: build * (PlatformIO), library 2.2.1", lines)
        self.assertIn("[INFO] Boot: build * (PlatformIO), library 2.2.1 *", lines)
        self.assertIn("[INFO] Boot: free RAM * bytes", lines)
        self.assertIn("[INFO] DRAM: RESULT PASS errors=0 ms=*", lines)
        self.assertIn("[WARN] Cassette: played Fur Elise, bus held * ms without DRAM refresh",
                      lines)
        self.assertIn("[INFO] Report: firmware=1.8.0 build=* library=2.2.1", lines)
        self.assertIn("[INFO] Report: path=PlatformIO libraryId=*", lines)
        self.assertIn("[INFO] Report: freeRam=* minFree=* uptime=*s", lines)

    def test_what_says_what_the_harness_did_is_kept(self):
        # A figure that is part of a verdict or of what the harness was told is no
        # duration of its own: the version, a time it waits for, a count.
        for line in ("[INFO] Boot: TRS-80 Model I Test Harness 1.8.0",
                     "[WARN] Diag: reset INCONCLUSIVE, no press within 5000 ms",
                     "[INFO] EI: RESULT PASS ticks=40",
                     "[INFO] DRAM: RESULT PASS errors=0 ms=*"):
            self.assertEqual(log_normalise.normalised(line), line)


class Comparison(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)

    def write(self, name, text, newline="\n"):
        path = os.path.join(self.folder.name, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", newline="") as stream:
            stream.write(text.replace("\n", newline))
        return path

    def run_main(self, *arguments):
        out = io.StringIO()
        with contextlib.redirect_stderr(io.StringIO()):
            status = log_normalise.main(list(arguments), out)
        return status, out.getvalue()

    def test_two_images_of_the_same_behaviour_are_the_same(self):
        status, text = self.run_main(self.write("a/x.log", LOG),
                                     self.write("b/x.log", changed(LOG, OTHER_IMAGE), "\r\n"))
        self.assertEqual(status, 0, text)
        self.assertIn("same       x.log: 11 lines", text)

    def test_what_the_harness_says_differently_is_a_difference(self):
        # Each change, and the line the diff has to show for it.
        for old, new, shown in (
                ("Test Harness 1.8.0", "Test Harness 1.8.1",              # a word
                 "+[INFO] Boot: TRS-80 Model I Test Harness 1.8.1"),
                ("errors=0", "errors=1",                                  # a count
                 "+[INFO] DRAM: RESULT PASS errors=1 ms=*"),
                ("RESULT PASS errors", "RESULT FAIL errors",              # a verdict
                 "+[INFO] DRAM: RESULT FAIL errors=0 ms=*"),
                ("ticks=40", "ticks=39",                                  # timed, and kept
                 "+[INFO] EI: RESULT PASS ticks=39"),
                ("within 5000 ms", "within 3000 ms",
                 "+[WARN] Diag: reset INCONCLUSIVE, no press within 3000 ms"),
                ("uptime=125s\n", "uptime=125s\n[INFO] Report: END\n",    # a line more
                 "+[INFO] Report: END"),
                ("[INFO] EI: RESULT PASS ticks=40\n", "",                 # a line less
                 "-[INFO] EI: RESULT PASS ticks=40")):
            status, text = self.run_main(self.write("a/x.log", LOG),
                                         self.write("b/x.log", changed(LOG, {old: new})))
            self.assertEqual(status, 1, (old, text))
            self.assertIn("DIFFERENT  x.log:", text)
            self.assertIn("    %s\n" % shown, text)

    def test_folders_compare_each_log_with_its_namesake(self):
        self.write("a/one.log", LOG)
        self.write("b/one.log", changed(LOG, OTHER_IMAGE))
        self.write("a/two.log", LOG)
        self.write("b/two.log", changed(LOG, {"ticks=40": "ticks=41"}))
        self.write("a/three.log", LOG)
        self.write("a/notes.txt", "not a log")
        status, text = self.run_main(os.path.join(self.folder.name, "a"),
                                     os.path.join(self.folder.name, "b"))
        self.assertEqual(status, 1, text)
        self.assertIn("same       one.log", text)
        self.assertIn("DIFFERENT  two.log:", text)
        self.assertIn("DIFFERENT  three.log: only in %s" % os.path.join(self.folder.name, "a"),
                      text)
        self.assertNotIn("notes.txt", text)
        self.assertIn("2 of 3 log(s) differ", text)

    def test_one_log_is_printed_masked(self):
        status, text = self.run_main(self.write("x.log", LOG))
        self.assertEqual(status, 0)
        self.assertIn("[INFO] Report: freeRam=* minFree=* uptime=*s", text)
        self.assertNotIn("fba5b62", text)

    def test_what_cannot_be_read_ends_with_status_two(self):
        log = self.write("x.log", LOG)
        empty = os.path.join(self.folder.name, "empty")
        os.makedirs(empty)
        self.assertEqual(self.run_main(log, os.path.join(self.folder.name, "missing.log"))[0], 2)
        self.assertEqual(self.run_main(empty, empty)[0], 2)      # no log in either
        self.assertEqual(self.run_main(log, empty)[0], 2)        # a log and a folder
        self.assertEqual(self.run_main()[0], 2)
        self.assertEqual(self.run_main("-x", log)[0], 2)


if __name__ == "__main__":
    unittest.main()
