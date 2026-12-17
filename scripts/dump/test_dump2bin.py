#!/usr/bin/env python3
"""Tests of dump2bin.py: python3 -B scripts/dump/test_dump2bin.py

A log is written here as the firmware writes a dump (MemoryDump.cpp,
ROMDumpConsole.cpp, MemoryViewerConsole.cpp): its BEGIN line, sixteen bytes
to a line behind their address, and its END line with the count and the
16-bit sum. Turned back, it has to give its bytes; then one thing at a time
goes wrong in it, as a capture garbles a line or loses one, and the tool has
to refuse that dump for its reason. Compared with a reference, a data bit
planted stuck and an address line planted stuck have to be named.
"""

import contextlib
import io
import os
import random
import re
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dump2bin  # noqa: E402

HEADER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "M1TestHarness",
                      "MemoryViewer.h")


def image(size, seed=1):
    """`size` bytes that look like a ROM's: every value, in no order."""
    generator = random.Random(seed)
    return bytes(generator.randrange(256) for _ in range(size))


def dump_lines(data, start, tag="ROM", rom="A", end_line=True):
    """The lines the firmware writes for `data` at `start`: BEGIN, the bytes, END."""
    rom_field = "rom=%s " % rom if rom else ""
    last = start + len(data) - 1
    lines = ["[INFO] %s: DUMP BEGIN %srange=%04X-%04X" % (tag, rom_field, start, last)]
    for offset in range(0, len(data), dump2bin.DUMP_BYTES_PER_LINE):
        piece = data[offset:offset + dump2bin.DUMP_BYTES_PER_LINE]
        lines.append("%04X:%s" % (start + offset, "".join(" %02X" % value for value in piece)))
    if end_line:
        lines.append("[INFO] %s: DUMP END %sbytes=%d checksum=%04X" %
                     (tag, rom_field, len(data), sum(data) & 0xFFFF))
    return lines


class Dump2Bin(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.rom = image(4096)

    def tearDown(self):
        self.folder.cleanup()

    def run_tool(self, lines, *options):
        """(status, what it printed, the .bin files it wrote by name)."""
        log = os.path.join(self.folder.name, "serial.log")
        with open(log, "w") as out:
            out.write("\n".join(lines) + "\n")
        written = os.path.join(self.folder.name, "out")
        printed = io.StringIO()
        with contextlib.redirect_stderr(io.StringIO()):
            status = dump2bin.main([log, "-o", written] + list(options), printed)
        files = {}
        if os.path.isdir(written):
            for name in os.listdir(written):
                with open(os.path.join(written, name), "rb") as data:
                    files[name] = data.read()
        return status, printed.getvalue(), files

    def reference(self, data):
        path = os.path.join(self.folder.name, "reference.bin")
        with open(path, "wb") as out:
            out.write(data)
        return path

    def test_the_bytes_per_line_are_the_firmware_s(self):
        with open(HEADER) as header:
            found = re.search(r"const uint8_t DUMP_BYTES_PER_LINE = (\d+);", header.read())
        self.assertIsNotNone(found, "MemoryViewer.h names DUMP_BYTES_PER_LINE")
        self.assertEqual(int(found.group(1)), dump2bin.DUMP_BYTES_PER_LINE)

    def test_a_dump_turns_back_into_its_bytes(self):
        log = (["[INFO] Boot: TRS-80 Model I Test Harness 1.8.0"] + dump_lines(self.rom, 0x0000) +
               dump_lines(image(1024, 2), 0x3C00, "VRAM", None) +
               dump_lines(image(16384, 3), 0x8000, "EI RAM", None))
        status, printed, files = self.run_tool(log)
        self.assertEqual(status, 0, printed)
        self.assertEqual(files["ROM-A-0000-0FFF.bin"], self.rom)
        self.assertEqual(files["VRAM-3C00-3FFF.bin"], image(1024, 2))
        self.assertEqual(files["EI_RAM-8000-BFFF.bin"], image(16384, 3))
        self.assertIn("line 2: ROM rom=A 0000-0FFF: 4096 bytes, checksum %04X: whole" %
                      (sum(self.rom) & 0xFFFF), printed)

    def test_a_short_last_line_and_a_log_as_the_bench_prints_it(self):
        data = image(25, 4)
        lines = ["  " + line for line in dump_lines(data, 0x3000, rom="D")]
        status, printed, files = self.run_tool(lines)
        self.assertEqual(status, 0, printed)
        self.assertEqual(files["ROM-D-3000-3018.bin"], data)

    def test_the_same_range_twice_is_written_twice(self):
        other = image(4096, 5)
        status, printed, files = self.run_tool(dump_lines(self.rom, 0) + dump_lines(other, 0))
        self.assertEqual(status, 0, printed)
        self.assertEqual(files["ROM-A-0000-0FFF.bin"], self.rom)
        self.assertEqual(files["ROM-A-0000-0FFF-2.bin"], other)

    def test_a_garbled_line_fails_the_checksum(self):
        lines = dump_lines(self.rom, 0)
        line = lines[10]
        # One hex digit read wrong: the line still has its sixteen bytes.
        digit = line[7]
        lines[10] = line[:7] + ("0" if digit != "0" else "1") + line[8:]
        status, printed, files = self.run_tool(lines)
        self.assertEqual(status, 1)
        self.assertIn("ROM rom=A 0000-0FFF: checksum", printed)
        self.assertIn("(a line garbled in the capture); not written", printed)
        self.assertEqual(files, {})

    def test_a_lost_line_fails_the_addresses_and_the_count(self):
        lines = dump_lines(self.rom, 0)
        del lines[20]  # 0130: the 20th line of bytes
        status, printed, files = self.run_tool(lines)
        self.assertEqual(status, 1)
        self.assertIn("line 21: address 0140 where 0130 was next (a line lost or garbled)", printed)
        self.assertEqual(files, {})
        # Its address garbled as well, so that the lines still follow: the
        # count is short.
        lines = dump_lines(self.rom, 0)
        del lines[-2]  # the last line of bytes
        status, printed, _ = self.run_tool(lines)
        self.assertEqual(status, 1)
        self.assertIn("bytes=4096, the lines hold 4080", printed)

    def test_a_lost_byte_fails_its_line(self):
        lines = dump_lines(self.rom, 0)
        lines[5] = lines[5][:-3]
        status, printed, _ = self.run_tool(lines)
        self.assertEqual(status, 1)
        self.assertIn("line 6: 15 bytes where 16 were due (one lost or doubled)", printed)

    def test_a_line_that_is_none_fails_but_a_log_line_between_does_not(self):
        lines = dump_lines(self.rom, 0)
        lines.insert(8, "[DBUG] Model1: readMemory(): something the library says")
        status, printed, files = self.run_tool(lines)
        self.assertEqual(status, 0, printed)
        self.assertEqual(files["ROM-A-0000-0FFF.bin"], self.rom)
        lines.insert(8, "0070 3E 00")
        status, printed, _ = self.run_tool(lines)
        self.assertEqual(status, 1)
        self.assertIn("line 9: not a dump line: 0070 3E 00", printed)

    def test_a_dump_cut_off_stopped_or_skipped_is_said_and_not_written(self):
        stopped = dump_lines(self.rom[:512], 0, end_line=False)
        stopped[0] = stopped[0].replace("01FF", "0FFF")
        stopped.append("[WARN] ROM: DUMP ABORTED rom=A bytes=512")
        cut = dump_lines(self.rom, 0x1000, rom="B", end_line=False)[:30]
        log = (["[ERR ] DRAM: DUMP SKIPPED DRAM size is not set"] + stopped +
               ["[ERR ] ROM: DUMP SKIPPED bus not available"] + cut)
        status, printed, files = self.run_tool(log)
        self.assertEqual(status, 1, printed)
        self.assertIn("line 1: DRAM: skipped, DRAM size is not set", printed)
        self.assertIn("ROM rom=A 0000-0FFF: stopped after 512 bytes (DUMP ABORTED); not written",
                      printed)
        self.assertIn("ROM: skipped, bus not available", printed)
        self.assertIn("ROM rom=B 1000-1FFF: cut off after 464 bytes", printed)
        self.assertEqual(files, {})
        # Stopped as it says, and nothing else: no failure.
        status, printed, _ = self.run_tool(stopped)
        self.assertEqual(status, 0, printed)

    def test_the_same_as_the_reference(self):
        level2 = image(12288, 6)
        log = (dump_lines(level2[4096:8192], 0x1000, rom="B") +
               dump_lines(level2[8192:], 0x2000, rom="C"))
        status, printed, _ = self.run_tool(log, "--compare", self.reference(level2))
        self.assertEqual(status, 0, printed)
        self.assertIn("the same as the reference, 4096 bytes from 1000", printed)
        self.assertIn("the same as the reference, 4096 bytes from 2000", printed)
        # The reference's first byte elsewhere: --base.
        status, printed, _ = self.run_tool(dump_lines(level2[4096:8192], 0x1000, rom="B"),
                                           "--compare", self.reference(level2[4096:]), "--base",
                                           "1000")
        self.assertEqual(status, 0, printed)

    def test_a_data_bit_stuck_is_named(self):
        read = bytes(value & ~0x08 for value in self.rom)  # D3 stuck at 0
        status, printed, files = self.run_tool(dump_lines(read, 0), "--compare",
                                               self.reference(self.rom))
        self.assertEqual(status, 1)
        self.assertEqual(files["ROM-A-0000-0FFF.bin"], read)
        self.assertIn("D3 stuck at 0: it reads 0 at every address", printed)
        self.assertNotIn("D2 stuck", printed)
        self.assertNotRegex(printed, r"A[0-9]+: every byte that differs")  # no address line
        read = bytes(value | 0x80 for value in self.rom)  # D7 stuck at 1
        _, printed, _ = self.run_tool(dump_lines(read, 0), "--compare", self.reference(self.rom))
        self.assertIn("D7 stuck at 1", printed)

    def test_an_address_line_stuck_is_named_by_its_xor(self):
        # A5 stuck high: every address reads where A5 is set.
        read = bytes(self.rom[address | 0x20] for address in range(4096))
        status, printed, _ = self.run_tool(dump_lines(read, 0), "--compare",
                                           self.reference(self.rom))
        self.assertEqual(status, 1)
        self.assertIn("A5: every byte that differs is the reference's at the address with A5 "
                      "flipped (XOR 0020)", printed)
        self.assertNotIn("A4:", printed)
        self.assertNotIn("stuck at", printed)
        # A11 open, read low, in ROM B: a power of two above the area's own lines.
        level2 = image(12288, 7)
        read = bytes(level2[(address & ~0x0800)] for address in range(0x1000, 0x2000))
        _, printed, _ = self.run_tool(dump_lines(read, 0x1000, rom="B"), "--compare",
                                      self.reference(level2))
        self.assertIn("A11: every byte that differs", printed)

    def test_nothing_answering_is_said_once(self):
        _, printed, _ = self.run_tool(dump_lines(bytes([0xFF]) * 1024, 0x3000, rom="D"),
                                      "--compare", self.reference(image(0x3400, 8)))
        self.assertIn("every byte reads FF: nothing answers there", printed)
        self.assertNotIn("D0 stuck", printed)

    def test_what_cannot_be_read_ends_with_status_two(self):
        status, _, _ = self.run_tool(["[INFO] Boot: TRS-80 Model I Test Harness 1.8.0"])
        self.assertEqual(status, 2)
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(dump2bin.main([os.path.join(self.folder.name, "none.log")],
                                           io.StringIO()), 2)
            self.assertEqual(self.run_tool(dump_lines(self.rom, 0), "--base", "XYZ")[0], 2)


if __name__ == "__main__":
    unittest.main()
