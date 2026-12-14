#!/usr/bin/env python3
"""Tests of compare.py: python3 scripts/trace/test_compare.py

There is no logic analyser here, so the capture is made up: a recording
shaped like the bench's own trace of ROM Detection - read cycles with the
DRAM refresh between them - is put through what an analyser does to it
(sampled at its rate from another moment, by a clock that is a little off,
with channels called D0 to D7 and noise where nobody drives the lines), and
has to agree with the original. Then one thing at a time is changed in the
recording before it is "captured", and the comparison has to find exactly
that.
"""

import contextlib
import io
import math
import os
import random
import re
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import compare  # noqa: E402

# The read cycle and the refresh as the bench's trace of 1.2.1 has them, in
# ns from the fall of RAS*.
READ = [("RAS", 0, 0.0), ("RD", 0, 437.5), ("MUX", 1, 1250.0), ("CAS", 0, 2250.0),
        ("CAS", 1, 5000.0), ("RD", 1, 5437.5), ("RAS", 1, 6062.5), ("MUX", 0, 7375.0)]
RAS_RISES = 6062.5
ALL = compare.CHANNELS


def recording(reads=400, read=READ, period=12562.5, width=1312.5, latency=5500.0,
              step=36312.5, phase=0.0, strays=0, release=1000.0, early_hold=None):
    """The changes of the eight lines while the harness holds the bus: [(ns, line, level)].

    Before and after the hold the strobes and MUX are not driven (None).
    A refresh that falls into a read waits until `latency` after it.
    strays: so many cycles of a kind of their own (WR* alone) at the end.
    release: how long after the lines are let go TEST* rises.
    early_hold: a hold of so many ns before, in which nothing is done.
    """
    start = 1e6
    events = [(0.0, line, None) for line in ALL if line != "TEST"] + [(0.0, "TEST", 1)]
    if early_hold is not None:
        events += [(100000.0, "TEST", 0), (100000.0 + early_hold, "TEST", 1)]
    events.append((start - 3000.0, "TEST", 0))
    events += [(start - 2000.0, line, 1) for line in compare.STROBES]
    events.append((start - 2000.0, "MUX", 0))
    busy = []
    for n in range(reads):
        at = start + n * step
        events += [(at + offset, line, level) for line, level, offset in read]
        busy.append((at - width - 500.0, at + RAS_RISES + latency))
    end = start + reads * step
    tick = start + 3000.0 + phase
    window = 0
    free = 0.0
    while tick < end:
        at = tick
        while window < len(busy) and busy[window][1] <= tick:
            window += 1
        if window < len(busy) and busy[window][0] <= tick:
            at = busy[window][1]
        # A second one that waited through the same read is lost: the Mega
        # remembers one.
        if at >= free:
            events += [(at, "RAS", 0), (at + width, "RAS", 1)]
            free = at + width + 500.0
        tick += period
    for n in range(strays):
        at = end + 20000.0 + n * 20000.0
        events += [(at, "WR", 0), (at + 2000.0, "WR", 1)]
    quiet = end + 20000.0 + strays * 20000.0 + 20000.0
    events += [(quiet, line, None) for line in ALL if line != "TEST"]
    events.append((quiet + release, "TEST", 1))
    return sorted(events, key=lambda event: event[0])


def captured(events, rate_hz=24e6, phase=7.0, skew=0.003, seed=1):
    """What an analyser makes of a recording.

    Each change is seen at the next sample, by a clock that runs `skew`
    fast. A line nobody drives reads noise. A pulse that fits between two
    samples is not seen at all.
    """
    period = 1e9 / rate_hz
    noise = random.Random(seed)
    seen = {}
    out = []
    level = {}
    for time, line, new in events:
        time *= 1.0 + skew
        sample = math.ceil((time - phase) / period) * period + phase
        if new is None:
            # Undriven: a few changes of its own before it settles.
            at = sample
            for _ in range(noise.randrange(1, 4)):
                out.append((at, line, noise.randrange(2)))
                at += period * noise.randrange(3, 40)
            continue
        out.append((sample, line, new))
    # In time order; of two changes of a line in one sample the later wins,
    # and a change to the level the line has is none.
    out.sort(key=lambda event: event[0])
    result = []
    for time, line, new in out:
        if seen.get(line) == time and result:
            for index in range(len(result) - 1, -1, -1):
                if result[index][1] == line:
                    del result[index]
                    break
            level[line] = previous.get(line)
        if level.get(line) == new:
            continue
        previous = dict(level)
        level[line] = new
        seen[line] = time
        result.append((time, line, new))
    return result


def bench_names():
    """{line: the name the bench's trace gives it}, from sim/Trace.h."""
    path = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(
        __file__)))), "sim", "Trace.h")
    with open(path, encoding="utf-8") as file:
        text = file.read()

    def names(array):
        body = re.search(r"%s\[TRACE_LINES\] = \{([^}]*)\}" % array, text).group(1)
        return re.findall(r'"([^"]*)"', body)

    return {line.rstrip("*"): name
            for line, name in zip(names("TRACE_LINE_NAMES"), names("TRACE_FILE_NAMES"))}


BENCH_NAMES = bench_names()
ANALYSER_NAMES = {"RAS": "D0", "CAS": "D1", "MUX": "D2", "RD": "D3", "WR": "D4", "IN": "D5",
                  "OUT": "D6", "TEST": "D7"}
ANALYSER_MAP = ",".join("%s=%s*" % (ANALYSER_NAMES[line], line) if line != "MUX"
                        else "D2=MUX" for line in ALL)


def vcd(events, names=BENCH_NAMES, unit_ns=0.1, timescale="100 ps", one_line=False):
    """A VCD file of a recording. one_line: the changes of a time on its line, as sigrok writes."""
    lines = ["$timescale %s $end" % timescale, "$scope module top $end"]
    ids = {}
    for index, line in enumerate(ALL):
        ids[line] = chr(ord("!") + index)
        lines.append("$var wire 1 %s %s $end" % (ids[line], names[line]))
    lines += ["$upscope $end", "$enddefinitions $end"]
    at = None
    row = []
    for time, line, level in events:
        stamp = int(round(time / unit_ns))
        if stamp != at:
            if row:
                lines.append(" ".join(row) if one_line else "\n".join(row))
            at = stamp
            row = ["#%d" % stamp]
        row.append("%s%s" % ("z" if level is None else level, ids[line]))
    lines.append(" ".join(row) if one_line else "\n".join(row))
    return "\n".join(lines) + "\n"


def summary(events, lines=ALL):
    changes = compare.read_vcd(io.StringIO(vcd(events))).changes
    return compare.summary_of(changes, [line for line in compare.CHANNELS if line in lines])


def verdict(bench_events, capture_events, sample=1e9 / 24e6):
    return compare.compare(summary(bench_events), summary(capture_events), sample)


class Reading(unittest.TestCase):
    def read(self, text, mapping=None):
        return compare.read_vcd(io.StringIO(text), mapping)

    def test_a_line_is_known_by_its_name_however_its_low_level_is_marked(self):
        for name in ("RAS", "RAS*", "ras_n", "~RAS", "/RAS", "RAS#", "Ras_N"):
            self.assertEqual(compare.canonical(name), "RAS", name)
        self.assertEqual(compare.canonical("MUX"), "MUX")
        self.assertIsNone(compare.canonical("D0"))
        self.assertIsNone(compare.canonical("A7"))

    def test_times_are_in_nanoseconds_whatever_the_timescale(self):
        for timescale, stamp in (("1 ns", 250), ("100 ps", 2500), ("1ns", 250), ("10 ns", 25),
                                 ("1 us", 0), ("1 ps", 250000)):
            text = ("$timescale %s $end\n$var wire 1 ! RAS $end\n$enddefinitions $end\n"
                    "#0\n1!\n#%d\n0!\n" % (timescale, stamp))
            changes = self.read(text).changes
            self.assertEqual(changes["RAS"][0], (0.0, 1))
            self.assertAlmostEqual(changes["RAS"][1][0], 250.0 if timescale != "1 us" else 0.0)

    def test_several_changes_on_one_line_as_sigrok_writes_them(self):
        text = ("$timescale 1 ns $end\n$scope module libsigrok $end\n"
                "$var wire 1 ! D0 $end\n$var wire 1 \" D1 $end\n$upscope $end\n"
                "$enddefinitions $end\n#0 1! 1\"\n#42 0!\n#83 0\" 1!\n#125\n")
        recording = self.read(text, {"D0": "RAS*", "D1": "CAS"})
        self.assertEqual(recording.changes["RAS"], [(0.0, 1), (42.0, 0), (83.0, 1)])
        self.assertEqual(recording.changes["CAS"], [(0.0, 1), (83.0, 0)])
        self.assertEqual(recording.unit, 1.0)
        self.assertIsNone(recording.rate)

    def test_the_sample_rate_where_sigrok_has_written_it(self):
        text = ("$comment\n  Acquisition with 8/8 channels at 24 MHz\n$end\n"
                "$timescale 1 ns $end\n$var wire 1 ! RAS $end\n$enddefinitions $end\n#0 1!\n")
        self.assertEqual(self.read(text).rate, 24e6)
        other = text.replace("24 MHz", "500 kHz")
        self.assertEqual(self.read(other).rate, 5e5)
        none = text.replace("at 24 MHz", "with no rate")
        self.assertIsNone(self.read(none).rate)

    def test_a_line_that_is_not_driven_has_no_level(self):
        text = ("$timescale 1 ns $end\n$var wire 1 ! RAS_N $end\n$enddefinitions $end\n"
                "$dumpvars\nz!\n$end\n#10\n1!\n#20\nx!\n#30\nb0 !\n")
        changes = self.read(text).changes
        self.assertEqual(changes["RAS"], [(0.0, None), (10.0, 1), (20.0, None), (30.0, 0)])

    def test_channels_that_are_no_bus_line_are_left_out(self):
        text = ("$timescale 1 ns $end\n$var wire 1 ! RAS $end\n$var wire 1 \" A7 $end\n"
                "$var wire 8 # DATA $end\n$enddefinitions $end\n#0\n1!\n0\"\nb1010 #\n")
        self.assertEqual(sorted(self.read(text).changes), ["RAS"])

    def test_what_it_cannot_read_it_says(self):
        cases = {
            "no channel is called like a bus line":
                "$timescale 1 ns $end\n$var wire 1 ! D0 $end\n$enddefinitions $end\n#0\n1!\n",
            "timescale":
                "$timescale 1 parsec $end\n$var wire 1 ! RAS $end\n#0\n1!\n",
            "a time before any timescale":
                "$var wire 1 ! RAS $end\n#0\n1!\n",
            "two channels are called RAS":
                "$timescale 1 ns $end\n$var wire 1 ! RAS $end\n$var wire 1 \" RAS* $end\n",
            "nothing a VCD file has there":
                "$timescale 1 ns $end\n$var wire 1 ! RAS $end\n#0\nhello\n",
        }
        for message, text in cases.items():
            with self.assertRaises(compare.Unreadable) as raised:
                self.read(text)
            self.assertIn(message, str(raised.exception))


class Cycles(unittest.TestCase):
    def test_a_read_runs_from_the_fall_of_ras_to_the_fall_of_mux(self):
        result = summary(recording(reads=40))
        kinds = {compare.name_of(kind): shape for kind, shape in result["shapes"].items()}
        self.assertEqual(sorted(kinds), ["read", "refresh"])
        self.assertEqual(kinds["read"]["count"], 40)
        self.assertEqual(kinds["read"]["labels"],
                         ["RAS falls", "RD falls", "MUX rises", "CAS falls", "CAS rises",
                          "RD rises", "RAS rises", "MUX falls"])
        self.assertEqual(kinds["read"]["offsets"], [offset for _, _, offset in READ])
        self.assertEqual(kinds["refresh"]["offsets"], [0.0, 1312.5])

    def test_how_long_the_bus_is_held(self):
        figures = summary(recording(early_hold=200000.0))["figures"]
        long_hold = 1e6 + 400 * 36312.5 + 40000.0 + 1000.0 - (1e6 - 3000.0)
        self.assertAlmostEqual(figures["TEST* held, the longest"], long_hold, places=1)
        self.assertAlmostEqual(figures["TEST* held, the median"],
                               (long_hold + 200000.0) / 2, places=1)
        self.assertEqual(compare.holds_of([(0.0, 0), (10.0, 1)]), [10.0])
        # A hold the recording begins in, or one that is cut by an undriven
        # TEST*, has no length.
        self.assertEqual(compare.holds_of([(0.0, 1), (5.0, 0), (6.0, None), (9.0, 1)]), [])

    def test_the_figures_between_the_cycles(self):
        figures = summary(recording(reads=400))["figures"]
        self.assertAlmostEqual(figures["refresh period"], 12562.5)
        self.assertAlmostEqual(figures["cycle to refresh, the shortest"], 5500.0)
        self.assertAlmostEqual(figures["cycle to refresh, the median"], 5500.0)
        name = [key for key in figures if key.startswith("read to the next")][0]
        self.assertAlmostEqual(figures[name], 36312.5)

    def test_128_refreshes_in_a_row_are_128_periods(self):
        # A row comes round again 128 periods after its last refresh: from a
        # refresh to the 128th after it.
        events = [(0.0, "RAS", 1), (0.0, "TEST", 0)]
        at = 1000.0
        for _ in range(300):
            events += [(at, "RAS", 0), (at + 1000.0, "RAS", 1)]
            at += 12000.0
        result = summary(events, lines=("RAS", "TEST"))
        self.assertAlmostEqual(result["figures"]["128 refreshes, the longest"], 128 * 12000.0)

    def test_how_long_128_refreshes_in_a_row_take_at_their_longest(self):
        # 300 refreshes 12 us apart, one of them 5 us late and one missing:
        # the longest 128 in a row have both in them, and the missing one
        # adds a period.
        events = [(0.0, "RAS", 1), (0.0, "TEST", 0)]
        at = 1000.0
        for n in range(300):
            if n != 150:
                late = 5000.0 if n == 100 else 0.0
                events += [(at + late, "RAS", 0), (at + late + 1000.0, "RAS", 1)]
            at += 12000.0
        result = summary(events, lines=("RAS", "TEST"))
        self.assertAlmostEqual(result["figures"]["128 refreshes, the longest"], 129 * 12000.0)
        # Refreshes with the bus let go in between are not one row of them.
        apart = events + [(time + 1e7, line, level) for time, line, level in events]
        self.assertAlmostEqual(summary(apart, lines=("RAS", "TEST"))["figures"]
                               ["128 refreshes, the longest"], 129 * 12000.0)

    def test_a_cycle_on_lines_nobody_drives_is_no_cycle(self):
        # RAS* falls and rises while CAS* is not driven: the bus is not held.
        events = [(0.0, "RAS", 1), (0.0, "CAS", None), (0.0, "TEST", 1),
                  (1000.0, "RAS", 0), (2000.0, "RAS", 1)]
        events += [(time + 1e5, line, level) for time, line, level in recording(reads=3)]
        result = summary(events)
        self.assertEqual(sum(shape["count"] for kind, shape in result["shapes"].items()
                             if compare.name_of(kind) == "read"), 3)
        without = summary(recording(reads=3))
        self.assertEqual(result["cycles"], without["cycles"])

    def test_with_fewer_lines_the_kinds_are_cut_from_what_is_there(self):
        result = summary(recording(reads=40), lines=("RAS", "RD"))
        kinds = {compare.signature(kind): shape["count"] for kind, shape in result["shapes"].items()}
        self.assertEqual(kinds["RAS:\\/ RD:\\/"], 40)
        self.assertIn("RAS:\\/", kinds)


class Agreement(unittest.TestCase):
    def test_a_recording_agrees_with_itself(self):
        events = recording()
        self.assertEqual(verdict(events, events), ([], []))

    def test_a_capture_at_24_mhz_agrees_whatever_its_moment_its_clock_and_its_names(self):
        events = recording()
        for phase, skew, seed in ((7.0, 0.003, 1), (33.0, -0.003, 2), (0.0, 0.0, 3)):
            capture = captured(events, phase=phase, skew=skew, seed=seed)
            self.assertEqual(verdict(events, capture), ([], []), (phase, skew))

    def test_the_refresh_at_another_moment_is_no_difference(self):
        # The interrupt falls elsewhere against the reads than on the bench.
        self.assertEqual(verdict(recording(), captured(recording(phase=4321.0))), ([], []))

    def test_a_few_cycles_of_noise_are_no_difference_and_many_are(self):
        events = recording()
        few = captured(recording(strays=3))
        self.assertEqual(verdict(events, few)[0], [])
        many = captured(recording(strays=60))
        # The 60 cycles also make the hold 1.2 ms longer, which the figures
        # of TEST* see: not what this is about.
        differences = [line for line in verdict(events, many)[0]
                       if not line.startswith("TEST* held")]
        self.assertEqual(len(differences), 1)
        self.assertIn("kinds the bench does not make", differences[0])
        self.assertIn("WR:\\/", differences[0])


class Differences(unittest.TestCase):
    """One thing changed on the "real" harness: found, and by its name."""

    def differences(self, **changed):
        return verdict(recording(), captured(recording(**changed)))[0]

    def moved(self, **offsets):
        return [(line, level, offsets.get("%s%d" % (line, level), offset))
                for line, level, offset in READ]

    def test_a_strobe_held_250_ns_longer(self):
        found = self.differences(read=self.moved(CAS1=5250.0))
        self.assertEqual(len(found), 1, found)
        self.assertIn("read", found[0])
        self.assertIn("CAS rises", found[0])

    def test_two_edges_the_other_way_round(self):
        # MUX rises before RD* falls.
        found = self.differences(read=self.moved(MUX1=250.0))
        self.assertEqual(len(found), 1, found)
        self.assertIn("MUX rises", found[0])

    def test_the_refresh_two_per_cent_slow(self):
        found = self.differences(period=12562.5 * 1.02)
        self.assertTrue(any("refresh period" in line for line in found), found)

    def test_a_refresh_pulse_twice_as_wide(self):
        found = self.differences(width=2625.0)
        self.assertTrue(any("refresh" in line and "RAS rises" in line for line in found), found)

    def test_the_refresh_kept_waiting_longer_after_a_cycle(self):
        found = self.differences(latency=6500.0)
        self.assertTrue(any("cycle to refresh" in line for line in found), found)
        self.assertFalse(any("RAS rises" in line or "CAS" in line for line in found), found)

    def test_a_slower_loop_around_the_cycle(self):
        found = self.differences(step=38000.0)
        self.assertTrue(any("read to the next" in line for line in found), found)

    def test_a_kind_of_cycle_that_is_not_there(self):
        found = self.differences(reads=0)
        self.assertTrue(any(line.startswith("read") and "0 in the capture" in line
                            for line in found), found)

    def test_the_bus_held_two_per_cent_longer(self):
        # The hold is 14.6 ms long: 300 us more.
        found = self.differences(release=301000.0)
        self.assertTrue(any(line.startswith("TEST* held, the longest") for line in found), found)
        self.assertTrue(all(line.startswith("TEST* held") for line in found), found)

    def test_a_short_hold_that_lasts_twice_as_long(self):
        # The median of a short hold and the long one moves; the longest does not.
        found = verdict(recording(early_hold=200000.0),
                        captured(recording(early_hold=400000.0)))[0]
        self.assertTrue(any(line.startswith("TEST* held, the median") for line in found), found)
        self.assertFalse(any(line.startswith("TEST* held, the longest") for line in found), found)

    def test_a_difference_says_by_how_much_the_two_may_differ(self):
        found = self.differences(read=self.moved(CAS1=5250.0))
        self.assertRegex(found[0], r"\(may differ by [0-9.]+ ns\)$")

    def test_an_edge_that_is_missing(self):
        # MUX never moves: every read is of another kind.
        read = [edge for edge in READ if edge[0] != "MUX"]
        found = self.differences(read=read)
        self.assertTrue(any("0 in the capture" in line for line in found), found)
        self.assertTrue(any("kinds the bench does not make" in line for line in found), found)


class SampleRate(unittest.TestCase):
    def test_a_pulse_too_short_for_the_sample_rate_is_not_judged(self):
        # A refresh pulse of three cycles of the Mega, sampled at 8 MHz: two
        # samples can miss it, and what is missed is not what differs.
        events = recording(width=187.5)
        capture = captured(events, rate_hz=8e6)
        differences, skipped = verdict(events, capture, sample=125.0)
        self.assertEqual(len(skipped), 1, skipped)
        self.assertIn("refresh", skipped[0])
        self.assertIn("188 ns", skipped[0])
        self.assertFalse(any("RAS rises" in line for line in differences), differences)

    def test_at_8_mhz_the_real_cycles_are_long_enough(self):
        events = recording()
        self.assertEqual(verdict(events, captured(events, rate_hz=8e6), sample=125.0), ([], []))

    def test_the_sample_period_is_told_from_the_times_of_the_changes(self):
        # The edges of a cycle are ten samples apart and more: the smallest
        # step in the file is not the period. And a file in whole
        # nanoseconds has rounded every time.
        for rate in (24e6, 16e6, 8e6):
            capture = captured(recording(reads=50), rate_hz=rate)
            for unit, timescale in ((0.1, "100 ps"), (1.0, "1 ns")):
                text = vcd(capture, unit_ns=unit, timescale=timescale)
                found = compare.read_vcd(io.StringIO(text))
                self.assertAlmostEqual(compare.sample_period(found, sorted(found.changes)),
                                       1e9 / rate, delta=0.5, msg=(rate, timescale))


class CommandLine(unittest.TestCase):
    def run_main(self, *files, options=()):
        with tempfile.TemporaryDirectory() as folder:
            paths = []
            for index, text in enumerate(files):
                path = os.path.join(folder, "%d.vcd" % index)
                with open(path, "w") as stream:
                    stream.write(text)
                paths.append(path)
            out = io.StringIO()
            status = compare.main(paths + list(options), out)
            return status, out.getvalue()

    def test_a_capture_as_pulseview_exports_it_agrees(self):
        events = recording()
        capture = vcd(captured(events), names=ANALYSER_NAMES, unit_ns=1.0, timescale="1 ns",
                      one_line=True)
        status, text = self.run_main(vcd(events), capture, options=("--map", ANALYSER_MAP))
        self.assertEqual(status, 0, text)
        self.assertIn("The capture agrees with the bench.", text)
        # 41.5: the file's whole nanoseconds have rounded the step it is told from.
        self.assertIn("sample period: 41.5 ns (from the times in it)", text)

    def test_the_rate_can_be_given(self):
        events = recording()
        status, text = self.run_main(vcd(events), vcd(captured(events, rate_hz=16e6)),
                                     options=("--rate-hz", "16000000"))
        self.assertEqual(status, 0, text)
        self.assertIn("sample period: 62.5 ns (given)", text)

    def test_a_capture_that_differs_ends_with_status_one_and_says_where(self):
        events = recording()
        read = [(line, level, 5250.0 if (line, level) == ("CAS", 1) else offset)
                for line, level, offset in READ]
        status, text = self.run_main(vcd(events), vcd(captured(recording(read=read))))
        self.assertEqual(status, 1, text)
        self.assertIn("DIFFERENT", text)
        self.assertIn("CAS rises", text)

    def test_with_fewer_channels_what_both_have_is_compared(self):
        events = recording()
        names = {line: (BENCH_NAMES[line] if line in ("RAS", "RD", "CAS") else "X_%s" % line)
                 for line in ALL}
        status, text = self.run_main(vcd(events), vcd(captured(events), names=names))
        self.assertEqual(status, 0, text)
        self.assertIn("Lines compared: RAS, CAS, RD", text)
        self.assertIn("left out", text)

    def test_a_tolerance_given_replaces_the_two_sample_periods(self):
        # CAS* rises 250 ns late: off by more than two samples at 24 MHz, not
        # by more than 400 ns and a hundredth.
        events = recording()
        read = [(line, level, 5250.0 if (line, level) == ("CAS", 1) else offset)
                for line, level, offset in READ]
        late = vcd(captured(recording(read=read)))
        self.assertEqual(self.run_main(vcd(events), late)[0], 1)
        status, text = self.run_main(vcd(events), late, options=("--tolerance-ns", "400"))
        self.assertEqual(status, 0, text)
        status, text = self.run_main(vcd(events), vcd(captured(events)),
                                     options=("--tolerance-ns", "0"))
        self.assertEqual(status, 1, text)

    def test_a_capture_without_test_leaves_the_holds_unjudged(self):
        events = recording()
        names = {line: (BENCH_NAMES[line] if line != "TEST" else "X_TEST") for line in ALL}
        status, text = self.run_main(vcd(events), vcd(captured(events), names=names))
        self.assertEqual(status, 0, text)
        self.assertIn("NOT JUDGED  how long TEST* holds the bus: the capture has no TEST*", text)
        self.assertNotIn("DIFFERENT", text)

    def test_two_recordings_with_nothing_to_compare_end_with_status_two(self):
        # A hold with no cycle in it: no kind of cycle, no figure of them.
        # Agreeing would say nothing, and the message says what was missing.
        empty = vcd(recording(reads=0))
        errors = io.StringIO()
        with contextlib.redirect_stderr(errors):
            status, text = self.run_main(empty, empty)
        self.assertEqual(status, 2, text)
        self.assertEqual(text, "")
        self.assertIn("no kind of cycle %d times or more" % compare.MIN_IN_BENCH,
                      errors.getvalue())
        self.assertIn("no figure of its cycles but how long TEST* holds the bus",
                      errors.getvalue())

    def test_what_cannot_be_compared_ends_with_status_two(self):
        events = recording(reads=30)
        no_ras = {line: (BENCH_NAMES[line] if line != "RAS" else "D0") for line in ALL}
        self.assertEqual(self.run_main(vcd(events), vcd(events, names=no_ras))[0], 2)
        self.assertEqual(self.run_main(vcd(events), "not a vcd file\n")[0], 2)
        self.assertEqual(self.run_main(vcd(events))[0], 2)  # one file, and not --describe

    def test_describe_prints_one_file(self):
        status, text = self.run_main(vcd(recording(reads=30)), options=("--describe",))
        self.assertEqual(status, 0)
        self.assertIn("refresh", text)
        self.assertIn("CAS falls", text)


# ---------------------------------------------------------------------------
# --lines: two runs of the bench, every line of the cable (sim/LineTrace.h)
# ---------------------------------------------------------------------------

# Two reads of the ROM, at 01 and at 00, with a DRAM refresh after the first: the
# interrupt handler puts row 0 on the address lines - A0 low - and pulses RAS*. The
# firmware's next write of the address, 00, then changes nothing on the lines, and the
# bench writes its record all the same, with no line in it (sim/LineTrace.h).
HEADER = ["# Every line of the cable, simulated bench (sim/LineTrace.h)",
          "# lines RAS* RD* A0 A1 D0", "# ports E D A A F", "0 start RAS*=u RD*=u A0=z A1=z D0=z"]
RUN = ["> [INFO] Boot: build fba5b62 (PlatformIO), library 2.2.1",
       "10 DDRE RAS*=H", "2 DDRD RD*=H", "2 DDRA A0=L A1=L",
       "> [INFO] ROM: START",
       "5 PORTA A0=H", "1 PORTE RAS*=L", "1 PORTD RD*=L D0=1", "6 PORTD RD*=H D0=z",
       "1 PORTE RAS*=H",
       "20 porta A0=L", "1 porte RAS*=L", "8 porte RAS*=H",
       "15 PORTA", "1 PORTE RAS*=L", "1 PORTD RD*=L D0=0", "6 PORTD RD*=H D0=z",
       "1 PORTE RAS*=H",
       "> [INFO] ROM: RESULT PASS",
       "30 end"]
# The same reads from an image whose second comes 3 cycles later, after the refresh would
# have come: the refresh falls after it, and its address write changes nothing.
LATER = ["> [INFO] Boot: build 2a6fee7 (PlatformIO), library 2.2.1",
         "10 DDRE RAS*=H", "2 DDRD RD*=H", "2 DDRA A0=L A1=L",
         "> [INFO] ROM: START",
         "5 PORTA A0=H", "1 PORTE RAS*=L", "1 PORTD RD*=L D0=1", "6 PORTD RD*=H D0=z",
         "1 PORTE RAS*=H",
         "38 PORTA A0=L", "1 PORTE RAS*=L", "1 PORTD RD*=L D0=0", "6 PORTD RD*=H D0=z",
         "1 PORTE RAS*=H",
         "5 porte RAS*=L", "8 porte RAS*=H",
         "> [INFO] ROM: RESULT PASS",
         "17 end"]


def replaced(records, old, new):
    assert records.count(old) == 1, old
    return [new if record == old else record for record in records]


class Lines(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)

    def write(self, name, records, header=HEADER):
        path = os.path.join(self.folder.name, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w") as stream:
            stream.write("\n".join(header + records) + "\n")
        return path

    def compare(self, records, other, *options):
        out = io.StringIO()
        with contextlib.redirect_stderr(io.StringIO()):
            status = compare.main(["--lines", self.write("a/x.trace", records),
                                   self.write("b/x.trace", other)] + list(options), out)
        return status, out.getvalue()

    def test_two_runs_of_one_image_are_the_same(self):
        # The log lines may differ: an image's build id is in them.
        other = replaced(RUN, RUN[0], "> [INFO] Boot: build 2a6fee7-dirty (PlatformIO)")
        for options in ((), ("--untimed",)):
            status, text = self.compare(RUN, other, *options)
            self.assertEqual(status, 0, text)
        self.assertIn("same       x.trace: 18 records, 0.0069 ms", self.compare(RUN, other)[1])
        self.assertIn("in the same order, at the same times",
                      self.compare(RUN, other, "--untimed")[1])

    def test_a_refresh_between_other_cycles_is_no_difference_untimed(self):
        status, text = self.compare(RUN, LATER)
        self.assertEqual(status, 1, text)
        self.assertIn("DIFFERENT  x.trace: record 10, at 0.0030 ms in A and 0.0041 ms in B", text)
        self.assertIn("A: porta A0=L\n", text)
        self.assertIn("B: PORTA A0=L\n", text)
        self.assertIn("after the log line, in A: [INFO] ROM: START", text)
        status, text = self.compare(RUN, LATER, "--untimed")
        self.assertEqual(status, 0, text)
        self.assertIn("in the same order, at other times from change 10 on (0.0045 ms in A, "
                      "0.0041 ms in B, after the log line: [INFO] ROM: START)", text)

    def test_a_moved_edge_is_a_difference(self):
        later = replaced(RUN, "1 PORTD RD*=L D0=1", "2 PORTD RD*=L D0=1")
        status, text = self.compare(RUN, later)
        self.assertEqual(status, 1, text)
        self.assertIn("record 7, at 0.0013 ms in A and 0.0014 ms in B", text)
        self.assertIn("the same, 1 cycle(s) later in B: PORTD RD*=L D0=1", text)
        # Not when it is the times alone that are not compared.
        self.assertEqual(self.compare(RUN, later, "--untimed")[0], 0)

    def test_another_level_the_firmware_drives_is_a_difference(self):
        # The first read at 02, not 01.
        other = replaced(RUN, "5 PORTA A0=H", "5 PORTA A1=H")
        for options in ((), ("--untimed",)):
            status, text = self.compare(RUN, other, *options)
            self.assertEqual(status, 1, text)
        self.assertIn("A0: A drives it high, B drives it low", text)
        self.assertIn("A1: A drives it low, B drives it high", text)
        self.assertIn("change 5 of the firmware", text)

    def test_a_line_let_go_in_another_order_is_a_difference(self):
        # RAS* let go with its pull-up on, as the library does; or its level first, which
        # drives it low for a moment.
        status, text = self.compare(RUN[:-1] + ["1 DDRE RAS*=u"] + RUN[-1:],
                                    RUN[:-1] + ["1 PORTE RAS*=L", "1 DDRE RAS*=1"] + RUN[-1:],
                                    "--untimed")
        self.assertEqual(status, 1, text)
        self.assertIn("change 15 of the firmware", text)
        self.assertIn("RAS*: A pulls it up, B drives it low", text)
        status, text = self.compare(RUN[:-1] + ["1 DDRE RAS*=u"] + RUN[-1:],
                                    RUN[:-1] + ["1 PORTE RAS*=L", "1 DDRE RAS*=1",
                                                "1 PORTE RAS*=u"] + RUN[-1:], "--untimed")
        self.assertIn("RAS*: A pulls it up, B drives it low", text)
        status, text = self.compare(RUN[:-1] + ["1 PORTE RAS*=L", "1 DDRE RAS*=1"] + RUN[-1:],
                                    RUN[:-1] + ["1 PORTE RAS*=L", "1 DDRE RAS*=1"] + RUN[-1:],
                                    "--untimed")
        self.assertEqual(status, 0, text)

    def test_an_extra_cycle_is_a_difference(self):
        read = ["1 PORTE RAS*=L", "1 PORTD RD*=L D0=0", "6 PORTD RD*=H D0=z", "1 PORTE RAS*=H"]
        extra = RUN[:-2] + read + RUN[-2:]
        status, text = self.compare(RUN, extra)
        self.assertEqual(status, 1, text)
        self.assertIn("A: the end of the scenario", text)
        status, text = self.compare(RUN, extra, "--untimed")
        self.assertEqual(status, 1, text)
        self.assertIn("A ends after 14 change(s) of the firmware; the other goes on at 0.0051 ms: "
                      "PORTE RAS*=L", text)

    def test_the_levels_the_board_answers_with_are_compared_only_with_the_times(self):
        other = replaced(RUN, "1 PORTD RD*=L D0=1", "1 PORTD RD*=L D0=0")
        status, text = self.compare(RUN, other)
        self.assertEqual(status, 1, text)
        self.assertIn("A: PORTD RD*=L D0=1\n", text)
        self.assertEqual(self.compare(RUN, other, "--untimed")[0], 0)

    def test_folders_compare_each_trace_with_its_namesake(self):
        self.write("a/one.trace", RUN)
        self.write("b/one.trace", RUN)
        self.write("a/two.trace", RUN)
        self.write("a/two.log", ["not a trace"], header=[])
        out = io.StringIO()
        status = compare.main(["--lines", os.path.join(self.folder.name, "a"),
                               os.path.join(self.folder.name, "b")], out)
        self.assertEqual(status, 1, out.getvalue())
        self.assertIn("same       one.trace", out.getvalue())
        self.assertIn("DIFFERENT  two.trace: only in %s" % os.path.join(self.folder.name, "a"),
                      out.getvalue())
        self.assertIn("1 of 2 trace(s) differ", out.getvalue())

    def test_what_cannot_be_compared_ends_with_status_two(self):
        cut = RUN[:-1]
        self.assertEqual(self.compare(RUN, cut)[0], 2)
        self.assertEqual(self.compare(cut, cut, "--untimed")[0], 2)
        self.assertEqual(self.compare(RUN, RUN[:5] + ["5 PORTA A9=H"] + RUN[5:])[0], 2)
        self.assertEqual(self.compare(RUN, RUN[:5] + ["5 PORTA A0=Q"] + RUN[5:])[0], 2)
        self.assertEqual(self.compare(RUN, RUN[:5] + ["five PORTA A0=H"] + RUN[5:])[0], 2)
        self.assertEqual(self.compare(RUN, RUN + ["1 PORTE RAS*=L"])[0], 2)  # after the end
        out = io.StringIO()
        with contextlib.redirect_stderr(io.StringIO()):
            other = self.write("c/x.trace", RUN, header=[HEADER[0], "# lines RAS* RD* A0 A1 D1",
                                                         HEADER[2], HEADER[3].replace("D0", "D1")])
            self.assertEqual(compare.main(["--lines", self.write("a/x.trace", RUN), other], out), 2)
            empty = os.path.join(self.folder.name, "empty")
            os.makedirs(empty)
            self.assertEqual(compare.main(["--lines", empty, empty], out), 2)
            self.assertEqual(compare.main(["--lines", self.write("a/x.trace", RUN)], out), 2)
            self.assertEqual(compare.main(["--untimed", self.write("a/x.trace", RUN), other],
                                          out), 2)


if __name__ == "__main__":
    unittest.main()
