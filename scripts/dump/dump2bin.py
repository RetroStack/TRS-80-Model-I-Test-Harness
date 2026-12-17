#!/usr/bin/env python3
"""Turns the dumps in a serial log back into bytes, and compares them with a known image.

    python3 -B scripts/dump/dump2bin.py <serial.log | -> [-o <folder>]
                                        [--compare <reference.bin> [--base <HHHH>]]

The harness sends a dump - a memory viewer's RIGHT, ROM > ROM Dump - as lines
without a level or a tag between two log lines (docs/conventions.md, 3.1):

    [INFO] ROM: DUMP BEGIN rom=A range=0000-0FFF
    0000: F3 AF C3 74 06 C3 00 40 C3 00 40 E1 E9 C3 9F 06
    ...
    [INFO] ROM: DUMP END rom=A bytes=4096 checksum=AE5D

sixteen bytes to the line behind their address (DUMP_BYTES_PER_LINE below,
held to M1TestHarness/MemoryViewer.h by test_dump2bin.py), and checksum= the
sum of the bytes modulo 65536. A dump that MENU stopped ends with "DUMP
ABORTED [rom=X] bytes=N" in place of its END; one that could not start
writes "DUMP SKIPPED <why>" in place of its BEGIN. The tag is the region's:
ROM, VRAM, DRAM or EI RAM.

Each dump is checked: every line's address follows the line before, the
lines hold the range and no more, bytes= counts them and checksum= is their
sum. A line garbled or lost in the capture fails one of them. A dump that
passes is written to <folder>/<tag>[-<rom>]-<SSSS>-<EEEE>.bin (the folder is
the current one unless -o names another; "-2" and on where the log has the
same range again). A stopped or skipped dump is named, and none is written.

--compare holds each dump written against a reference image whose first
byte is at --base (0000 unless said), over the addresses both have: how many
bytes differ, and the first of them; a data line - a bit that reads the same
at every address where the reference has the other value at some (stuck at
0 or 1); an address line - every byte that differs is the reference's byte
at the address with that line flipped, an XOR of a power of two between the
address read and the one it answered for (the line stuck, or open).

Exit status: 0 every dump that ended is whole (and, with --compare, the same
as the reference); 1 one fails a check, is cut off, or differs; 2 the log
cannot be read, or has no dump. Standard library only.
"""

import argparse
import os
import re
import sys

# Bytes on a dump line: MemoryViewer::DUMP_BYTES_PER_LINE.
DUMP_BYTES_PER_LINE = 16

LEVEL = r"^\[(?:INFO|WARN|ERR |DBUG)\] "
TAG = r"(?P<tag>[A-Z][A-Za-z0-9]*(?: RAM)?): DUMP "
ROM = r"(?:rom=(?P<rom>[A-Z]) )?"
BEGIN = re.compile(LEVEL + TAG + r"BEGIN " + ROM +
                   r"range=(?P<start>[0-9A-F]{4})-(?P<end>[0-9A-F]{4})$")
END = re.compile(LEVEL + TAG + r"END " + ROM + r"bytes=(?P<bytes>[0-9]+) checksum=(?P<sum>[0-9A-F]{4})$")
ABORTED = re.compile(LEVEL + TAG + r"ABORTED " + ROM + r"bytes=(?P<bytes>[0-9]+)$")
SKIPPED = re.compile(LEVEL + TAG + r"SKIPPED (?P<why>.+)$")
DATA = re.compile(r"^(?P<address>[0-9A-F]{4}):(?P<bytes>(?: [0-9A-F]{2})+)$")
LOG_LINE = re.compile(LEVEL)


class Dump:
    """One dump of the log: where it begins, what it holds, and what is wrong with it."""

    def __init__(self, number, tag, rom, start, end):
        self.number = number  # the log's line of its BEGIN
        self.tag = tag
        self.rom = rom
        self.start = start
        self.end = end  # the last address, as range= has it
        self.data = bytearray()
        self.problem = None  # the first check it fails
        self.state = "cut off"  # "whole", "aborted", or cut off: the log ends first
        self.logged_bytes = None
        self.logged_sum = None

    def name(self):
        rom = " rom=%s" % self.rom if self.rom else ""
        return "%s%s %04X-%04X" % (self.tag, rom, self.start, self.end)

    def stem(self):
        rom = "-%s" % self.rom if self.rom else ""
        return "%s%s-%04X-%04X" % (self.tag.replace(" ", "_"), rom, self.start, self.end)

    def fail(self, text):
        if self.problem is None:
            self.problem = text

    def add_line(self, number, address, values):
        """A dump line: it starts where the one before ended and holds what is due there."""
        at = self.start + len(self.data)
        if address != at:
            self.fail("line %d: address %04X where %04X was next (a line lost or garbled)" %
                      (number, address, at))
        due = min(DUMP_BYTES_PER_LINE, self.end + 1 - at)
        if len(values) != due:
            self.fail("line %d: %d bytes where %d were due (one lost or doubled)" %
                      (number, len(values), due))
        self.data.extend(values)

    def close(self, number, state, logged_bytes, logged_sum=None):
        self.state = state
        self.logged_bytes = logged_bytes
        self.logged_sum = logged_sum
        if logged_bytes != len(self.data):
            self.fail("line %d: bytes=%d, the lines hold %d" % (number, logged_bytes, len(self.data)))
        if state == "whole":
            if len(self.data) != self.end + 1 - self.start:
                self.fail("the range holds %d bytes, the lines %d" %
                          (self.end + 1 - self.start, len(self.data)))
            total = sum(self.data) & 0xFFFF
            if total != logged_sum:
                self.fail("checksum %04X, the bytes sum to %04X (a line garbled in the capture)" %
                          (logged_sum, total))


def read_dumps(lines):
    """The dumps and skipped dumps of a log's lines: ([Dump], [(line, tag, why)])."""
    dumps = []
    skipped = []
    current = None
    for number, raw in enumerate(lines, 1):
        line = raw.strip()
        begin = BEGIN.match(line)
        if begin:
            current = Dump(number, begin.group("tag"), begin.group("rom"),
                           int(begin.group("start"), 16), int(begin.group("end"), 16))
            if current.end < current.start:
                current.fail("line %d: range= ends before it starts" % number)
            dumps.append(current)
            continue
        skip = SKIPPED.match(line)
        if skip:
            skipped.append((number, skip.group("tag"), skip.group("why")))
            continue
        if current is None:
            continue
        end = END.match(line)
        aborted = ABORTED.match(line)
        closing = end or aborted
        if closing:
            if (closing.group("tag"), closing.group("rom")) != (current.tag, current.rom):
                current.fail("line %d: it ends as %s" % (number, closing.group("tag")))
            if end:
                current.close(number, "whole", int(end.group("bytes")), int(end.group("sum"), 16))
            else:
                current.close(number, "aborted", int(aborted.group("bytes")))
            current = None
            continue
        data = DATA.match(line)
        if data:
            current.add_line(number, int(data.group("address"), 16),
                             bytes(int(value, 16) for value in data.group("bytes").split()))
        elif not LOG_LINE.match(line):
            # A log line of something else - the library's, at debug level -
            # can stand between two dump lines; anything more is not a dump line.
            current.fail("line %d: not a dump line: %s" % (number, line[:40]))
    return dumps, skipped


def compare(dump, reference, base):
    """What --compare says of one dump: (same, [lines])."""
    first = max(dump.start, base)
    last = min(dump.end, base + len(reference) - 1)
    if first > last:
        return True, ["no address of the reference (%04X-%04X)" % (base, base + len(reference) - 1)]
    shared = range(first, last + 1)

    def read(address):
        return dump.data[address - dump.start]

    def known(address):
        return reference[address - base]

    differ = [address for address in shared if read(address) != known(address)]
    if not differ:
        return True, ["the same as the reference, %d bytes from %04X" % (len(shared), first)]
    out = ["%d of %d bytes differ from the reference, the first at %04X: %02X, the reference %02X" %
           (len(differ), len(shared), differ[0], read(differ[0]), known(differ[0]))]
    stuck = []
    for bit in range(8):
        values = {(read(address) >> bit) & 1 for address in shared}
        if len(values) == 1:
            level = values.pop()
            other = sum(1 for address in shared if (known(address) >> bit) & 1 != level)
            if other:
                stuck.append("D%d stuck at %d: it reads %d at every address, the reference has %d "
                             "at %d of them" % (bit, level, level, 1 - level, other))
    if len(stuck) == 8:
        out.append("every byte reads %02X: nothing answers there, or the data lines are held" %
                   read(first))
    else:
        out.extend(stuck)
    lines = []
    for line in range(16):
        flip = 1 << line
        if all(base <= address ^ flip < base + len(reference) and
               read(address) == known(address ^ flip) for address in differ):
            lines.append(line)
    for line in lines:
        out.append("A%d: every byte that differs is the reference's at the address with A%d "
                   "flipped (XOR %04X) - the line stuck or open" % (line, line, 1 << line))
    return False, out


def main(argv=None, out=sys.stdout):
    parser = argparse.ArgumentParser(
        prog="dump2bin.py", description="The dumps of a serial log back into bytes.")
    parser.add_argument("log", help="the serial log, or - for the standard input")
    parser.add_argument("-o", dest="folder", default=".", help="where the .bin files go")
    parser.add_argument("--compare", metavar="reference.bin", help="a known image to compare with")
    parser.add_argument("--base", default="0000", help="the reference's first address, 4 hex digits")
    args = parser.parse_args(argv)
    if not re.match(r"^[0-9A-Fa-f]{1,4}$", args.base):
        print("dump2bin: --base %s is no address of four hex digits" % args.base, file=sys.stderr)
        return 2
    base = int(args.base, 16)
    try:
        if args.log == "-":
            lines = sys.stdin.read().splitlines()
        else:
            with open(args.log, encoding="ascii", errors="replace") as log:
                lines = log.read().splitlines()
        reference = None
        if args.compare:
            with open(args.compare, "rb") as image:
                reference = image.read()
    except OSError as error:
        print("dump2bin: %s" % error, file=sys.stderr)
        return 2

    dumps, skipped = read_dumps(lines)
    if not dumps and not skipped:
        print("dump2bin: no DUMP BEGIN or DUMP SKIPPED line in %s" % args.log, file=sys.stderr)
        return 2
    status = 0
    for number, tag, why in skipped:
        print("line %d: %s: skipped, %s" % (number, tag, why), file=out)
    taken = {}
    for dump in dumps:
        head = "line %d: %s:" % (dump.number, dump.name())
        if dump.problem is not None:
            print("%s %s; not written" % (head, dump.problem), file=out)
            status = 1
        elif dump.state == "cut off":
            print("%s cut off after %d bytes: no DUMP END before the log ends or the next dump; "
                  "not written" % (head, len(dump.data)), file=out)
            status = 1
        elif dump.state == "aborted":
            print("%s stopped after %d bytes (DUMP ABORTED); not written" % (head, len(dump.data)),
                  file=out)
        else:
            taken[dump.stem()] = taken.get(dump.stem(), 0) + 1
            count = taken[dump.stem()]
            path = os.path.join(args.folder, dump.stem() + ("-%d" % count if count > 1 else "") +
                                ".bin")
            try:
                os.makedirs(args.folder, exist_ok=True)
                with open(path, "wb") as image:
                    image.write(dump.data)
            except OSError as error:
                print("dump2bin: %s" % error, file=sys.stderr)
                return 2
            print("%s %d bytes, checksum %04X: whole -> %s" %
                  (head, len(dump.data), dump.logged_sum, path), file=out)
            if reference is not None:
                same, said = compare(dump, reference, base)
                for text in said:
                    print("  " + text, file=out)
                status = status if same else 1
    return status


if __name__ == "__main__":
    sys.exit(main())
