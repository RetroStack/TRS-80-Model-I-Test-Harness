#!/usr/bin/env python3
"""Compares a logic analyser's capture of the harness's bus with the bench's trace.

    python3 scripts/trace/compare.py <bench.vcd> <capture.vcd> [options]
    python3 scripts/trace/compare.py --describe <file.vcd> [options]
    python3 scripts/trace/compare.py --lines <a> <b> [--untimed]

--lines compares two runs of the bench instead, line for line: the traces of
every line of the cable that `sim/run.sh -T <folder>` writes (sim/LineTrace.h),
two files or two folders of them, each trace with the one of the same name.
They are the same when every record is: the same lines, levels and
directions, changed by the same hand - the firmware, the refresh interrupt,
the board, a step - at the same cycle. That is what two runs of one image
give, and an image changed without moving a cycle. The first difference is
named with its time and the last log line before it, and nothing after it
is judged: from there on everything may be shifted. --untimed compares what
the firmware itself does on every line - drives it high or low, pulls it up,
lets it go - in the same order, and not when: for a change that moves
cycles, or the refresh interrupt between two others. What the interrupt
writes, and the levels the board answers with, are left out then; the
bench's refresh rule judges the one, and the serial log shows what the
firmware made of the other (scripts/log_normalise.py).

The simulated bench (docs/simulated-bench.md) runs the firmware in a
simulator of the Mega. Whether that simulator keeps the Mega's time - how
long an instruction takes, when an interrupt gets in - only a Mega can say.
This puts the two side by side: the bench's trace of a scenario
(`trace start` in sim/bench.cpp), and a capture of the real harness doing
the same thing, exported as VCD (PulseView, sigrok-cli).

It does not compare the two recordings edge for edge: they do not start at
the same moment, and one runs on a simulated clock. It cuts each into bus
cycles and compares what the cycles look like and how they follow each
other:

  - A cycle runs from the first strobe going low (RAS*, CAS*, RD*, WR*,
    IN*, OUT*) until all of them are high again, and on to the fall of MUX
    right after it. Its kind is which edges each line has in it: a read, a
    write, a refresh (RAS* alone), a port cycle.
  - For each kind: how many, and where each edge falls from the cycle's
    start.
  - What a simulator is most likely to get wrong, which the inside of a
    cycle cannot show - a cycle runs with interrupts off: the refresh
    pulse's period, how soon after a cycle the refresh that waited gets in,
    how long 128 refreshes in a row take (every row of the DRAM once), and
    the time from one cycle to the next of its kind.
  - Where both files have TEST*: how long the harness holds the bus, the
    longest hold and the median one - from TEST*'s own edges, which no
    noise on the open strobes can move.

Channels are known by name - RAS, CAS, MUX, RD, WR, IN, OUT, TEST, with or
without an asterisk, "_N" or "~" - or by --map D0=RAS,D1=CAS,... for an
analyser that calls them D0 to D7. What both files have is compared; RAS*
has to be among it.

Exit status: 0 the two agree, 1 they differ, 2 a file cannot be read, or
nothing in it can be compared. Standard library only.
"""

import argparse
import itertools
import os
import statistics
import sys

STROBES = ("RAS", "CAS", "RD", "WR", "IN", "OUT")
CHANNELS = STROBES + ("MUX", "TEST")
UNIT_NS = {"s": 1e9, "ms": 1e6, "us": 1e3, "ns": 1.0, "ps": 1e-3, "fs": 1e-6}

# A cycle's MUX falls a call after its last strobe has risen: about a
# microsecond in the firmware as it is built.
TAIL_NS = 2000.0
# Refreshes further apart than this are not one run of them: the bus was let
# go in between.
RUN_GAP_NS = 2e6
ROWS = 128
# A kind the bench has fewer of than this is not asked of the capture, and a
# kind the capture has fewer of than this is not judged.
MIN_IN_BENCH = 20
MIN_IN_CAPTURE = 5
# Of the capture's cycles, how many may be of kinds the bench does not make
# before that is a difference: lines that nobody drives make a few.
STRAY_SHARE = 0.01
RELATIVE = 0.01       # the two clocks
RELATIVE_SPAN = 0.02  # the longest of many: it moves more


class Unreadable(Exception):
    pass


# ---------------------------------------------------------------------------
# Reading
# ---------------------------------------------------------------------------

def canonical(name):
    """RAS* / ras_n / ~RAS / RAS# -> RAS; None for a name that is no bus line."""
    text = name.strip().upper().lstrip("~/!")
    for suffix in ("*", "#", "_N", "_B", "_L"):
        if text.endswith(suffix):
            text = text[:-len(suffix)]
    return text if text in CHANNELS else None


class Recording:
    """What a VCD file holds of the bus."""

    def __init__(self):
        self.changes = {}  # line -> [(time in ns, 0 / 1 / None for z and x)]
        self.unit = None   # the file's unit of time, in ns
        self.rate = None   # the sample rate in Hz, where the file says so


def read_vcd(stream, mapping=None):
    """Reads a VCD file. Token by token: sigrok writes several changes on one line."""
    mapping = mapping or {}
    tokens = stream.read().split()
    recording = Recording()
    changes = recording.changes
    ids = {}
    time = 0.0
    i = 0
    count = len(tokens)
    while i < count:
        token = tokens[i]
        if token == "$timescale":
            end = end_of(tokens, i)
            text = "".join(tokens[i + 1:end])
            digits = text.rstrip("abcdefghijklmnopqrstuvwxyz")
            unit = text[len(digits):]
            if unit not in UNIT_NS or not digits.isdigit():
                raise Unreadable("timescale %r is not one this reads" % text)
            recording.unit = int(digits) * UNIT_NS[unit]
            i = end + 1
        elif token == "$var":
            end = end_of(tokens, i)
            fields = tokens[i + 1:end]
            if len(fields) >= 4 and fields[1] == "1":
                given = fields[3]
                line = canonical(mapping.get(given, given))
                if line is not None:
                    if line in changes:
                        raise Unreadable("two channels are called %s" % line)
                    ids[fields[2]] = line
                    changes[line] = []
            i = end + 1
        elif token == "$comment":
            # sigrok: "Acquisition with 8/8 channels at 24 MHz".
            end = end_of(tokens, i)
            words = tokens[i + 1:end]
            for at, word in enumerate(words[:-2]):
                factor = {"Hz": 1.0, "kHz": 1e3, "MHz": 1e6, "GHz": 1e9}.get(words[at + 2])
                if word == "at" and factor is not None:
                    try:
                        recording.rate = float(words[at + 1]) * factor
                    except ValueError:
                        pass
            i = end + 1
        elif token in ("$dumpvars", "$dumpall", "$dumpon", "$dumpoff", "$end"):
            i += 1  # the values between them are changes like any other
        elif token.startswith("$"):
            i = end_of(tokens, i) + 1
        elif token[0] == "#":
            if recording.unit is None:
                raise Unreadable("a time before any timescale")
            try:
                time = int(token[1:]) * recording.unit
            except ValueError:
                raise Unreadable("%r is no time" % token)
            i += 1
        elif token[0] in "bBrR":
            # A vector or a real: its value, then its identifier.
            if i + 1 >= count:
                raise Unreadable("a value without its identifier at the end")
            line = ids.get(tokens[i + 1])
            if line is not None and token[0] in "bB":
                changes[line].append((time, {"0": 0, "1": 1}.get(token[-1])))
            i += 2
        elif token[0] in "01xXzZ":
            line = ids.get(token[1:])
            if line is not None:
                changes[line].append((time, {"0": 0, "1": 1}.get(token[0])))
            i += 1
        else:
            raise Unreadable("%r is nothing a VCD file has there" % token)
    if not changes:
        raise Unreadable("no channel is called like a bus line (RAS, CAS, MUX, RD, WR, "
                         "IN, OUT, TEST): name them, or use --map")
    return recording


def end_of(tokens, start):
    try:
        return tokens.index("$end", start)
    except ValueError:
        raise Unreadable("%s without its $end" % tokens[start])


def sample_period(recording, lines):
    """The capture's sample period in ns, from the times of its changes.

    Every change is on a sample, so every step between two of them is a
    whole number of samples. Edges of a bus cycle are several samples apart,
    so the smallest step is not one sample: the period is the largest that
    divides the smallest step and fits all the steps near it - up to what
    the file's unit of time rounds away.
    """
    times = sorted(set(time for line in lines for time, _ in recording.changes[line]))
    steps = sorted(set(round(b - a, 4) for a, b in zip(times, times[1:]) if b > a))
    if not steps:
        raise Unreadable("nothing changes in it")
    smallest = steps[0]
    near = [step for step in steps if step <= 64 * smallest][:4000]
    unit = recording.unit
    for divisor in range(1, 65):
        period = smallest / divisor
        if all(abs(step - round(step / period) * period)
               <= unit * (1.0 + round(step / period) / divisor) + 1e-4 for step in near):
            return period
    raise Unreadable("its sample rate cannot be told from it: give --rate-hz")


# ---------------------------------------------------------------------------
# Cycles
# ---------------------------------------------------------------------------

class Cycle:
    __slots__ = ("start", "end", "edges", "kind")

    def __init__(self, start):
        self.start = start
        self.end = start
        self.edges = []  # (line, "f" or "r", ns from the start)
        self.kind = None


def kind_of(edges, lines):
    """Which edges each line has, in the order of CHANNELS: (("RAS", "fr"), ...)."""
    return tuple((line, "".join(way for name, way, _ in edges if name == line))
                 for line in CHANNELS if line in lines and any(name == line for name, _, _ in edges))


def name_of(kind):
    have = dict(kind)
    if set(have) <= {"RAS"}:
        return "refresh"
    for line, name in (("RD", "read"), ("WR", "write"), ("IN", "port read"), ("OUT", "port write")):
        if line in have:
            return name
    return "other"


def signature(kind):
    return " ".join("%s:%s" % (line, ways.replace("f", "\\").replace("r", "/"))
                    for line, ways in kind)


def cycles_of(changes, lines):
    """The bus cycles in the changes of a recording, over the lines given.

    A cycle that begins or runs while one of its strobes is not driven is
    left out: it is the bus being taken or let go, or noise on an open wire.
    """
    strobes = [line for line in STROBES if line in lines]
    events = sorted((time, line, level) for line in lines for time, level in changes[line])
    level = {line: None for line in lines}
    cycles = []
    current = None
    broken = False
    closed = None  # the cycle that has just ended, still open to its MUX fall
    for time, line, new in events:
        old = level[line]
        if new == old:
            continue
        level[line] = new
        low = [s for s in strobes if level[s] == 0]
        unknown = [s for s in strobes if level[s] is None]
        if current is None:
            if line == "MUX" and closed is not None and old == 1 and new == 0 and \
                    time - closed.end <= TAIL_NS:
                closed.edges.append(("MUX", "f", time - closed.start))
                closed = None
                continue
            if line in strobes and new == 0 and low == [line]:
                closed = None
                current = Cycle(time)
                current.edges.append((line, "f", 0.0))
                broken = bool(unknown)
            continue
        if old is None or new is None:
            broken = True
        else:
            current.edges.append((line, "f" if new == 0 else "r", time - current.start))
        if not low:
            current.end = time
            if not broken and not unknown:
                cycles.append(current)
                closed = current
            current = None
    for cycle in cycles:
        cycle.kind = kind_of(cycle.edges, lines)
    return cycles


# ---------------------------------------------------------------------------
# What is compared
# ---------------------------------------------------------------------------

def shortest_pulse(cycle):
    """The shortest time one line stays at a level within the cycle."""
    last = {}
    shortest = None
    for line, _, at in cycle.edges:
        if line in last and (shortest is None or at - last[line] < shortest):
            shortest = at - last[line]
        last[line] = at
    return shortest


def summary_of(changes, lines):
    """Everything compare() looks at, for one recording."""
    cycles = cycles_of(changes, lines)
    kinds = {}
    for cycle in cycles:
        kinds.setdefault(cycle.kind, []).append(cycle)
    shapes = {}
    for kind, members in kinds.items():
        edges = len(members[0].edges)
        offsets = [statistics.median(c.edges[e][2] for c in members) for e in range(edges)]
        labels = []
        seen = {}
        for line, way, _ in members[0].edges:
            seen[(line, way)] = seen.get((line, way), 0) + 1
            labels.append("%s %s%s" % (line, "falls" if way == "f" else "rises",
                                       "" if seen[(line, way)] == 1 else " (%d)" % seen[(line, way)]))
        pulses = [p for p in (shortest_pulse(c) for c in members) if p is not None]
        shapes[kind] = {"count": len(members), "labels": labels, "offsets": offsets,
                        "pulse": min(pulses) if pulses else None}

    figures = {}
    refresh = [c for c in cycles if name_of(c.kind) == "refresh"]
    periods = [b.start - a.start for a, b in zip(refresh, refresh[1:])
               if b.start - a.start <= RUN_GAP_NS]
    if len(periods) >= MIN_IN_CAPTURE:
        figures["refresh period"] = statistics.median(periods)
    # Every row once: 128 refreshes in a row, the bus held all the while.
    # A row is refreshed again 128 refresh periods after it was last, which
    # is the span from one refresh to the 128th after it: 129 of them.
    spans = []
    run = []
    for cycle in refresh:
        if run and cycle.start - run[-1] > RUN_GAP_NS:
            run = []
        run.append(cycle.start)
        if len(run) > ROWS:
            spans.append(run[-1] - run[-(ROWS + 1)])
    if spans:
        figures["128 refreshes, the longest"] = max(spans)
    # A refresh that had to wait for a cycle: how soon after it gets in.
    waits = [b.start - a.end for a, b in zip(cycles, cycles[1:])
             if name_of(a.kind) != "refresh" and name_of(b.kind) == "refresh"
             and b.start - a.end <= RUN_GAP_NS]
    if len(waits) >= MIN_IN_CAPTURE:
        figures["cycle to refresh, the shortest"] = min(waits)
        figures["cycle to refresh, the median"] = statistics.median(waits)
    # From one cycle to the next of its kind, refreshes between them or
    # not: the loop around the cycle, and what the refresh costs it.
    for kind, members in kinds.items():
        if name_of(kind) == "refresh" or len(members) < MIN_IN_BENCH:
            continue
        steps = [b.start - a.start for a, b in zip(members, members[1:])
                 if b.start - a.start <= RUN_GAP_NS]
        if len(steps) >= MIN_IN_CAPTURE:
            figures["%s to the next (%s)" % (name_of(kind), signature(kind))] = \
                statistics.median(steps)
    # How long the bus is held: what the firmware does with it, at the
    # simulator's speed or the Mega's.
    if "TEST" in lines:
        holds = holds_of(changes["TEST"])
        if holds:
            figures["TEST* held, the longest"] = max(holds)
            figures["TEST* held, the median"] = statistics.median(holds)
    return {"cycles": len(cycles), "shapes": shapes, "figures": figures}


def holds_of(changes):
    """How long each hold of the bus lasted: from a fall of TEST* to its rise, in ns.

    A hold the recording begins or ends in is not one: its length is unknown.
    """
    holds = []
    fall = None
    level = None
    for time, new in changes:
        if new == level:
            continue
        if new == 0:
            fall = time
        elif new == 1 and fall is not None:
            holds.append(time - fall)
            fall = None
        else:
            fall = None  # not driven: the hold, if one ran, is not measured
        level = new
    return holds


def describe(summary, out):
    out.write("%d cycles\n" % summary["cycles"])
    for kind, shape in sorted(summary["shapes"].items(), key=lambda item: -item[1]["count"]):
        out.write("  %-10s %7d  %s\n" % (name_of(kind), shape["count"], signature(kind)))
        if shape["count"] >= MIN_IN_CAPTURE:
            for label, offset in zip(shape["labels"], shape["offsets"]):
                out.write("      %-16s %9.1f ns\n" % (label, offset))
    for name, value in sorted(summary["figures"].items()):
        out.write("  %-44s %12.1f ns\n" % (name, value))


def enough(shape):
    """Whether the bench made enough cycles of a kind to ask the capture for it."""
    return shape["count"] >= MIN_IN_BENCH


def too_short(shape, sample):
    """Whether a kind of cycle holds a pulse shorter than two samples: the analyser cannot
    place its edges."""
    return shape["pulse"] is not None and shape["pulse"] < 2 * sample


def compare(bench, capture, sample, tolerance=None):
    """The differences between two summaries, as lines of text, and what was not judged.

    sample: the capture's sample period in ns. An edge is where the analyser
    saw it, up to a sample late; two of them are allowed, and a hundredth
    for the two clocks.
    """
    absolute = 2 * sample if tolerance is None else tolerance
    differences = []
    skipped = []

    def off(name, expected, found, relative=RELATIVE):
        allowed = absolute + relative * abs(expected)
        if abs(found - expected) > allowed:
            differences.append("%s: %.1f ns in the bench, %.1f ns in the capture "
                               "(may differ by %.1f ns)" % (name, expected, found, allowed))

    for kind, shape in sorted(bench["shapes"].items(), key=lambda item: -item[1]["count"]):
        if not enough(shape):
            continue
        title = "%s (%s)" % (name_of(kind), signature(kind))
        if too_short(shape, sample):
            skipped.append("%s: a pulse of %.0f ns in it, sampled every %.0f ns"
                           % (title, shape["pulse"], sample))
            continue
        other = capture["shapes"].get(kind)
        if other is None or other["count"] < MIN_IN_CAPTURE:
            differences.append("%s: %d in the bench, %d in the capture"
                               % (title, shape["count"], other["count"] if other else 0))
            continue
        # Edge by edge, by its name: the same edges in another order show as
        # the edges that have moved.
        mine = dict(zip(shape["labels"], shape["offsets"]))
        theirs = dict(zip(other["labels"], other["offsets"]))
        for label in shape["labels"]:
            off("%s, %s" % (title, label), mine[label], theirs[label])

    # The kinds the bench made enough of, a pulse too short or not: the capture's cycles of
    # those are not strays.
    judged = set(kind for kind, shape in bench["shapes"].items() if enough(shape))
    stray = sum(shape["count"] for kind, shape in capture["shapes"].items() if kind not in judged)
    if capture["cycles"] and stray > STRAY_SHARE * capture["cycles"]:
        worst = sorted(((shape["count"], kind) for kind, shape in capture["shapes"].items()
                        if kind not in judged), reverse=True)[:3]
        differences.append("%d of the capture's %d cycles are of kinds the bench does not make: %s"
                           % (stray, capture["cycles"],
                              "; ".join("%d x %s" % (n, signature(k)) for n, k in worst)))

    for name, value in sorted(bench["figures"].items()):
        if name not in capture["figures"]:
            differences.append("%s: %.1f ns in the bench, not found in the capture" % (name, value))
        else:
            off(name, value, capture["figures"][name],
                RELATIVE_SPAN if name.startswith("128") else RELATIVE)
    return differences, skipped


def judged_by(bench, sample):
    """How many kinds of cycle and figures of the cycles compare() judges. None: the two
    recordings would "agree" without anything having been compared. The figures of TEST*
    alone are no comparison of the bus."""
    kinds = sum(1 for shape in bench["shapes"].values()
                if enough(shape) and not too_short(shape, sample))
    figures = sum(1 for name in bench["figures"] if not name.startswith("TEST*"))
    return kinds + figures


# ---------------------------------------------------------------------------
# Two runs of the bench, every line of the cable (--lines)
# ---------------------------------------------------------------------------

CYCLES_PER_MS = 16000
# What the Mega does on a line, from its state in the trace (sim/LineTrace.h):
# its direction bit and its latch bit.
REGISTERS = {"H": (1, 1), "h": (1, 1), "L": (1, 0), "l": (1, 0), "u": (0, 1), "d": (0, 1),
             "1": (0, 0), "0": (0, 0), "z": (0, 0)}
DOES = {(1, 1): "drives it high", (1, 0): "drives it low", (0, 1): "pulls it up",
        (0, 0): "lets it go"}


class Record:
    __slots__ = ("cycle", "who", "changes", "text", "log")

    def __init__(self, cycle, who, changes, text, log):
        self.cycle = cycle      # from the start of the trace
        self.who = who          # PORTA, ddra, board, step, start, end
        self.changes = changes  # [(index of the line, state)]
        self.text = text        # as written
        self.log = log          # the last line of the serial log before it


class LineTrace:
    """A trace of every line of the cable, read record by record: it can be large."""

    def __init__(self, path):
        self.path = path
        self.lines = []  # the names, from the header
        self.ports = []  # the Mega's port of each

    def records(self):
        index = {}
        cycle = 0
        log = "(nothing logged yet)"
        ended = False
        try:
            stream = open(self.path)
        except OSError as error:
            raise Unreadable("%s: %s" % (self.path, error.strerror))
        with stream:
            for number, text in enumerate(stream, 1):
                text = text.rstrip("\n")
                if text.startswith("> "):
                    log = text[2:]
                    continue
                if text.startswith("# lines "):
                    self.lines = text.split()[2:]
                    index = {name: i for i, name in enumerate(self.lines)}
                elif text.startswith("# ports "):
                    self.ports = text.split()[2:]
                if text.startswith("#") or not text:
                    continue
                where = "%s:%d" % (self.path, number)
                fields = text.split(" ")
                if ended or len(fields) < 2 or not fields[0].isdigit():
                    raise Unreadable("%s: %r is no record of a trace of every line" % (where, text))
                if not index or len(self.ports) != len(self.lines):
                    raise Unreadable("%s: a record before the header names the lines" % where)
                cycle += int(fields[0])
                changes = []
                for field in fields[2:]:
                    name, _, state = field.partition("=")
                    if name not in index or state not in REGISTERS:
                        raise Unreadable("%s: %r is no line and its state" % (where, field))
                    changes.append((index[name], state))
                ended = fields[1] == "end"
                yield Record(cycle, fields[1], changes, text, log)
        if not ended:
            raise Unreadable("%s: cut short, it has no end record: did the bench stop?" % self.path)


def at(cycle):
    return "%.4f ms" % (cycle / CYCLES_PER_MS)


def body(record):
    """A record without its time."""
    return "the end of the scenario" if record.who == "end" else record.text.split(" ", 1)[1]


def same_header(a, b):
    if (a.lines, a.ports) != (b.lines, b.ports):
        raise Unreadable("%s and %s do not name the same lines: traces of two benches"
                         % (a.path, b.path))


def strict_difference(a, b):
    """Where two traces first differ, record by record, as lines of text; None when they do
    not, and then how many records and cycles they have."""
    count = 0
    # Both end with their end record, or are refused: a record after it, or none.
    for ra, rb in itertools.zip_longest(a.records(), b.records()):
        count += 1
        if count == 1:
            same_header(a, b)
        if ra.text == rb.text:
            continue
        found = ["record %d, at %s in A and %s in B" % (count, at(ra.cycle), at(rb.cycle))]
        if body(ra) == body(rb):
            moved = rb.cycle - ra.cycle
            found.append("the same, %d cycle(s) %s in B: %s"
                         % (abs(moved), "later" if moved > 0 else "earlier", body(ra)))
        else:
            found += ["A: %s" % body(ra), "B: %s" % body(rb)]
        found += ["after the log line, in A: %s" % ra.log, "                    in B: %s" % rb.log]
        return found, None
    return None, (count, ra.cycle)


def firmware_steps(trace):
    """What the firmware itself does on every line, each time it changes it: (the record,
    each line's direction and latch bits as the firmware last wrote them). What an interrupt
    handler writes does not count, nor the levels of the lines."""
    ports = {}
    state = []
    does = []
    for record in trace.records():
        if not ports:
            for i, port in enumerate(trace.ports):
                ports.setdefault(port, []).append(i)
            state = [None] * len(trace.lines)
        for i, new in record.changes:
            state[i] = new
        if record.who == "start":
            does = [REGISTERS[new] for new in state]
            yield record, tuple(does)
            continue
        if not record.who.startswith(("DDR", "PORT")) or record.who[-1] not in ports:
            continue  # not the firmware's: a handler's, the board's, a step's
        register = 0 if record.who.startswith("DDR") else 1
        changed = False
        for i in ports[record.who[-1]]:
            bits = list(does[i])
            bits[register] = REGISTERS[state[i]][register]
            if tuple(bits) != does[i]:
                does[i] = tuple(bits)
                changed = True
        if changed:
            yield record, tuple(does)


def untimed_difference(a, b):
    """Where what the firmware does on the lines first differs in order, as lines of text;
    None when it does not, and then how many steps there were and where the times part."""
    count = 0
    moved = None  # the first step at another time
    last = (None, None)
    for sa, sb in itertools.zip_longest(firmware_steps(a), firmware_steps(b)):
        count += 1
        if count == 1:
            same_header(a, b)
        if sa is None or sb is None:
            ended, going = ("A", sb) if sa is None else ("B", sa)
            return ["%s ends after %d change(s) of the firmware; the other goes on at %s: %s"
                    % (ended, count - 1, at(going[0].cycle), body(going[0])),
                    "after the log line: %s" % going[0].log], None
        if sa[1] != sb[1]:
            found = ["change %d of the firmware, at %s in A and %s in B" % (count, at(sa[0].cycle),
                                                                            at(sb[0].cycle))]
            for i, line in enumerate(a.lines):
                if sa[1][i] != sb[1][i]:
                    found.append("%s: A %s, B %s" % (line, DOES[sa[1][i]], DOES[sb[1][i]]))
            found += ["after the log line, in A: %s" % sa[0].log,
                      "                    in B: %s" % sb[0].log]
            return found, None
        if moved is None and sa[0].cycle != sb[0].cycle:
            moved = (count, sa[0], sb[0])
        last = (sa[0], sb[0])
    return None, (count, moved, last)


def trace_pairs(a, b):
    """(name, path in A or None, path in B or None) for two traces, or two folders of them."""
    if os.path.isdir(a) and os.path.isdir(b):
        names = sorted(set(name for folder in (a, b) for name in os.listdir(folder)
                           if name.endswith(".trace")))
        if not names:
            raise Unreadable("no .trace file in %s or %s (sim/run.sh -T <folder>)" % (a, b))

        def path(folder, name):
            found = os.path.join(folder, name)
            return found if os.path.isfile(found) else None
        return [(name, path(a, name), path(b, name)) for name in names]
    if os.path.isdir(a) or os.path.isdir(b):
        raise Unreadable("two traces, or two folders of them: %s, %s" % (a, b))
    return [(os.path.basename(b), a, b)]


def compare_lines(a, b, untimed, out):
    """Exit status: 0 the same, 1 different."""
    differ = 0
    pairs = trace_pairs(a, b)
    for name, one, other in pairs:
        if one is None or other is None:
            out.write("DIFFERENT  %s: only in %s\n" % (name, a if other is None else b))
            differ += 1
            continue
        first, second = LineTrace(one), LineTrace(other)
        if untimed:
            found, same = untimed_difference(first, second)
        else:
            found, same = strict_difference(first, second)
        if found:
            out.write("DIFFERENT  %s: %s\n" % (name, found[0]))
            out.write("".join("    %s\n" % line for line in found[1:]))
            differ += 1
        elif not untimed:
            out.write("same       %s: %d records, %s\n" % (name, same[0], at(same[1])))
        else:
            count, moved, (last_a, last_b) = same
            out.write("same       %s: %d changes of the firmware, in the same order, %s\n"
                      % (name, count, "at the same times" if moved is None else
                         "at other times from change %d on (%s in A, %s in B, after the log "
                         "line: %s); the last at %s in A, %s in B"
                         % (moved[0], at(moved[1].cycle), at(moved[2].cycle), moved[1].log,
                            at(last_a.cycle), at(last_b.cycle))))
    if differ:
        out.write("\n%d of %d trace(s) differ%s.\n"
                  % (differ, len(pairs),
                     "" if untimed else "; the first difference of each is named"))
        return 1
    out.write("\nThe two runs are the same%s.\n"
              % (" in what the firmware does, in order" if untimed else ", record for record"))
    return 0


# ---------------------------------------------------------------------------

def parse_map(text):
    mapping = {}
    for pair in filter(None, (text or "").split(",")):
        if "=" not in pair:
            raise Unreadable("--map wants D0=RAS,D1=CAS,...: %r" % pair)
        given, line = pair.split("=", 1)
        if canonical(line) is None:
            raise Unreadable("--map: %r is no bus line" % line)
        mapping[given.strip()] = line.strip()
    return mapping


def load(path, mapping):
    try:
        with open(path) as stream:
            return read_vcd(stream, mapping)
    except OSError as error:
        raise Unreadable("%s: %s" % (path, error.strerror))
    except Unreadable as error:
        raise Unreadable("%s: %s" % (path, error))


def main(arguments, out=sys.stdout):
    parser = argparse.ArgumentParser(
        description="Compares a logic analyser's capture of the harness's bus (VCD) with the "
                    "simulated bench's trace of the same.")
    parser.add_argument("bench", help="the bench's trace, or with --describe any VCD file; "
                                      "with --lines the first run's trace or folder")
    parser.add_argument("capture", nargs="?", help="the capture, exported as VCD; with --lines "
                                                   "the second run's trace or folder")
    parser.add_argument("--describe", action="store_true",
                        help="print the cycles of one file and compare nothing")
    parser.add_argument("--lines", action="store_true",
                        help="compare two runs of the bench: traces of every line (sim/run.sh -T)")
    parser.add_argument("--untimed", action="store_true",
                        help="with --lines: what the firmware does on the lines, in order, not "
                             "when")
    parser.add_argument("--map", default="",
                        help="channels by another name: D0=RAS,D1=CAS,... (the capture's)")
    parser.add_argument("--rate-hz", type=float,
                        help="the capture's sample rate; else what the file says, or what the "
                             "times in it show")
    parser.add_argument("--tolerance-ns", type=float,
                        help="how far an edge may be off; else two sample periods (and 1 %%)")
    options = parser.parse_args(arguments)
    if options.lines or options.untimed:
        try:
            if not options.lines or options.capture is None:
                raise Unreadable("--lines with two traces or two folders; --untimed with --lines")
            return compare_lines(options.bench, options.capture, options.untimed, out)
        except Unreadable as error:
            sys.stderr.write("compare.py: %s\n" % error)
            return 2
    try:
        mapping = parse_map(options.map)
        if options.describe:
            recording = load(options.bench, mapping)
            describe(summary_of(recording.changes, sorted(recording.changes)), out)
            return 0
        if options.capture is None:
            raise Unreadable("two files to compare, or --describe with one")
        bench = load(options.bench, {})
        capture = load(options.capture, mapping)
        lines = [line for line in CHANNELS if line in bench.changes and line in capture.changes]
        if "RAS" not in lines:
            raise Unreadable("RAS* has to be in both files: every cycle is cut by it")
        if options.rate_hz:
            sample, how = 1e9 / options.rate_hz, "given"
        elif capture.rate:
            sample, how = 1e9 / capture.rate, "the file says"
        else:
            sample, how = sample_period(capture, lines), "from the times in it"
        ours = summary_of(bench.changes, lines)
        theirs = summary_of(capture.changes, lines)
        if judged_by(ours, sample) == 0:
            raise Unreadable("nothing to compare: the bench trace has no kind of cycle %d times "
                             "or more with no pulse under two samples (%.0f ns), and no figure "
                             "of its cycles but how long TEST* holds the bus"
                             % (MIN_IN_BENCH, 2 * sample))
    except Unreadable as error:
        sys.stderr.write("compare.py: %s\n" % error)
        return 2

    out.write("Lines compared: %s\n" % ", ".join(lines))
    left_out = [line for line in CHANNELS if line in bench.changes and line not in capture.changes]
    if left_out:
        out.write("Not in the capture, and left out: %s\n" % ", ".join(left_out))
    out.write("The capture's sample period: %.1f ns (%s)\n\nThe bench\n" % (sample, how))
    describe(ours, out)
    out.write("\nThe capture\n")
    describe(theirs, out)
    differences, skipped = compare(ours, theirs, sample, options.tolerance_ns)
    if "TEST" in left_out:
        skipped.append("how long TEST* holds the bus: the capture has no TEST*")
    out.write("\n")
    for line in skipped:
        out.write("NOT JUDGED  %s\n" % line)
    for line in differences:
        out.write("DIFFERENT   %s\n" % line)
    if differences:
        out.write("\nThe capture differs from the bench in %d place(s).\n" % len(differences))
        return 1
    out.write("The capture agrees with the bench%s.\n"
              % (", where it could be judged" if skipped else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
