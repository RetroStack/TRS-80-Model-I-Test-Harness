#!/usr/bin/env python3
"""Two serial logs of the bench compared, with what changes from one image to another masked.

    python3 -B scripts/log_normalise.py <a.log> <b.log>
    python3 -B scripts/log_normalise.py <folder a> <folder b>
    python3 -B scripts/log_normalise.py <a.log>

A change that must not change what the harness does is proven, among other things, by the
same serial log before and after it: the logs the bench writes with `sim/run.sh -L` (in
sim/build/logs) or `-T <folder>` (beside the traces of every line), of the same scenarios on
the two images (docs/simulated-bench.md). Two runs of one image give the same log; two
images say a few things differently whatever they do, and those are masked first:

  - the build id and the library's commit: "Boot: build 0c36106 (PlatformIO), library 2.2.1
    75512219b9c1", "Report: firmware=1.8.0 build=0c36106", "libraryId=75512219b9c1"
  - the free RAM: "Boot: free RAM 4718 bytes", "Report: freeRam=2924 minFree=1535"
  - the time since the start: "uptime=125s"
  - how long the firmware took: "ms=<n>", "bus held <n> ms"

Everything else is compared as it is, a count that depends on how fast the firmware runs
included - EI Check's ticks, the mirror's loads: a difference there is for the reader to
judge. With one log, it is printed masked; with two, their differences as a unified diff;
with two folders, each log with the one of the same name, and a log in one folder only is a
difference.

Exit status: 0 the same, 1 different, 2 a file cannot be read. Standard library only.
"""

import difflib
import os
import re
import sys

MASKED = "*"
# What is masked: the text before the figure, the figure, and the text after it.
MASKS = [
    re.compile(r"(Boot: build )([^ ]+)()"),
    re.compile(r"(, library [0-9.]+ )([0-9a-f]{12})()"),
    re.compile(r"(\bbuild=)([^ ]+)()"),
    re.compile(r"(\blibraryId=)([^ ]+)()"),
    re.compile(r"(Boot: free RAM )(\d+)()"),
    re.compile(r"(\bfreeRam=)(\d+)()"),
    re.compile(r"(\bminFree=)(\d+)()"),
    re.compile(r"(\buptime=)(\d+)(s\b)"),
    re.compile(r"(\bms=)(\d+)()"),
    re.compile(r"(\bbus held )(\d+)( ms\b)"),
]


class Unreadable(Exception):
    pass


def normalised(line):
    """A line of the log with every figure of MASKS masked."""
    for mask in MASKS:
        line = mask.sub(lambda match: match.group(1) + MASKED + match.group(3), line)
    return line


def read_log(path):
    try:
        with open(path, encoding="ascii", errors="replace", newline="") as stream:
            text = stream.read()
    except OSError as error:
        raise Unreadable("%s: %s" % (path, error.strerror))
    return [normalised(line.rstrip("\r")) for line in text.split("\n")]


def log_pairs(a, b):
    """(name, path in A or None, path in B or None) for two logs, or two folders of them."""
    if os.path.isdir(a) and os.path.isdir(b):
        names = sorted(set(name for folder in (a, b) for name in os.listdir(folder)
                           if name.endswith(".log")))
        if not names:
            raise Unreadable("no .log file in %s or %s" % (a, b))

        def path(folder, name):
            found = os.path.join(folder, name)
            return found if os.path.isfile(found) else None
        return [(name, path(a, name), path(b, name)) for name in names]
    if os.path.isdir(a) or os.path.isdir(b):
        raise Unreadable("two logs, or two folders of them: %s, %s" % (a, b))
    return [(os.path.basename(b), a, b)]


def compare(a, b, out):
    """Exit status: 0 the same, 1 different."""
    differ = 0
    pairs = log_pairs(a, b)
    for name, one, other in pairs:
        if one is None or other is None:
            out.write("DIFFERENT  %s: only in %s\n" % (name, a if other is None else b))
            differ += 1
            continue
        first, second = read_log(one), read_log(other)
        diff = list(difflib.unified_diff(first, second, one, other, lineterm=""))
        if diff:
            out.write("DIFFERENT  %s:\n" % name)
            out.write("".join("    %s\n" % line for line in diff))
            differ += 1
        else:
            out.write("same       %s: %d lines\n" % (name, len(first) - (first[-1] == "")))
    if differ:
        out.write("\n%d of %d log(s) differ, with the build id, the library's commit, free RAM, "
                  "uptime and durations masked.\n" % (differ, len(pairs)))
        return 1
    out.write("\nThe logs are the same, with the build id, the library's commit, free RAM, "
              "uptime and durations masked.\n")
    return 0


def main(arguments, out=sys.stdout):
    if len(arguments) not in (1, 2) or any(argument.startswith("-") for argument in arguments):
        sys.stderr.write(__doc__.split("\n\n")[1] + "\n")
        return 2
    try:
        if len(arguments) == 1:
            out.write("\n".join(read_log(arguments[0])))
            return 0
        return compare(arguments[0], arguments[1], out)
    except Unreadable as error:
        sys.stderr.write("log_normalise.py: %s\n" % error)
        return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
