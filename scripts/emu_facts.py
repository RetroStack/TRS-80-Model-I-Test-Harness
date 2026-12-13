#!/usr/bin/env python3
"""Check the Model I facts the firmware and its host tests rely on, on the emulator.

    python3 scripts/emu_facts.py

The host tests run firmware logic against a model of the Model I's memory
(test/support/Model1Memory.h). That model is only worth something if it
behaves like the machine. This script puts the same rules to the RetroStack
TRS-80 Model I emulator, so the model and the emulator cannot quietly
disagree.

The emulator is found through the TRS80_EMULATOR environment variable (the
path of the `trs80` binary) or as `trs80` on the PATH. Without it the script
says so and exits 0: it is an extra instrument, not a build step.

The emulator is built from the same schematics as the hardware reference. It
corroborates a fact; it does not prove it. It also models the machine as its
own CPU sees it, not the Arduino shield, so what the harness reads where
nothing answers is not checked here (see the model for that rule).
"""

import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

LINE = re.compile(r"^([0-9A-F]{4}): ((?:[0-9A-F]{2} ?)+)$")

failures = 0


def find_emulator():
    path = os.environ.get("TRS80_EMULATOR") or shutil.which("trs80")
    if path and os.path.isfile(path) and os.access(path, os.X_OK):
        return path
    return None


class Machine:
    """One emulator invocation: calls share one machine, state does not outlive it."""

    def __init__(self, emulator, preset, lowercase=False):
        self.args = [emulator, "tool", "--preset", preset, "--speed", "max"]
        if lowercase:
            # With its value: the emulator's --lowercase takes an optional true or false,
            # and a bare one would take the first call for it.
            self.args.append("--lowercase=true")
        self.calls = []

    def write(self, address, data):
        self.calls.append({"tool": "trs80_mem", "addr": "0x%04X" % address,
                           "data": "".join("%02X" % b for b in data)})
        return self

    def read(self, address, length):
        self.calls.append({"tool": "trs80_mem", "addr": "0x%04X" % address, "len": length})
        return self

    def run(self):
        """Runs the queued calls; returns one bytes object per read, in order."""
        # A scratch working directory: the emulator may write settings files.
        with tempfile.TemporaryDirectory() as scratch:
            result = subprocess.run(self.args + [json.dumps(c) for c in self.calls],
                                    cwd=scratch, capture_output=True, text=True, timeout=120)
        if result.returncode != 0:
            raise RuntimeError("emulator failed: " + (result.stdout + result.stderr).strip()[:400])
        reads = []
        expected = None
        for line in result.stdout.splitlines():
            if line.startswith("ok "):
                expected = None  # a new reply starts
                continue
            match = LINE.match(line.strip())
            if not match:
                continue
            address = int(match.group(1), 16)
            data = bytes.fromhex(match.group(2).replace(" ", ""))
            if expected is not None and address == expected:
                reads[-1] += data  # the next row of the same read
            else:
                reads.append(data)
            expected = address + len(data)
        return reads


def check(name, ok, detail=""):
    global failures
    if ok:
        print("ok:   " + name)
    else:
        failures += 1
        print("FAIL: " + name + (" - " + detail if detail else ""))


def stock_video_read_back(value):
    """Bit 6 of stock video RAM is not stored; it reads as NOR(bit 5, bit 7)."""
    regenerated = 0x40 if (value & 0xA0) == 0 else 0x00
    return (value & 0xBF) | regenerated


def facts(emulator):
    every_value = bytes(range(256))

    # --- video RAM, stock: seven bits stored, bit 6 regenerated -----------------
    (stock,) = Machine(emulator, "base-16k").write(0x3C00, every_value).read(0x3C00, 256).run()
    expected = bytes(stock_video_read_back(v) for v in every_value)
    wrong = [v for v in every_value if stock[v] != expected[v]]
    check("stock video RAM: bit 6 reads as NOR(bit 5, bit 7) for all 256 values",
          not wrong, "first mismatch at value %02X" % wrong[0] if wrong else "")
    check("stock video RAM: 00 reads 40, FF reads BF, 61 reads 21",
          (stock[0x00], stock[0xFF], stock[0x61]) == (0x40, 0xBF, 0x21),
          "got %02X %02X %02X" % (stock[0x00], stock[0xFF], stock[0x61]))

    # --- video RAM with the lower-case modification: eight bits stored ----------
    (modded,) = (Machine(emulator, "base-16k", lowercase=True)
                 .write(0x3C00, every_value).read(0x3C00, 256).run())
    check("lower-case mod: video RAM stores all eight bits", modded == every_value)

    # --- ROM ignores writes -----------------------------------------------------
    before, after = (Machine(emulator, "base-16k")
                     .read(0x0000, 4).write(0x0000, b"\x00\x00\x00\x00").read(0x0000, 4).run())
    check("ROM ignores writes", before == after and before != b"\x00\x00\x00\x00",
          "before %s, after %s" % (before.hex(), after.hex()))

    # --- keyboard: every row reads 00 with no key down --------------------------
    rows = [0x3800 | (1 << row) for row in range(8)] + [0x38FF]
    machine = Machine(emulator, "base-16k")
    for address in rows:
        machine.read(address, 1)
    idle = machine.run()
    check("keyboard rows 3801..3880 and 38FF read 00 with no key down",
          all(r == b"\x00" for r in idle), " ".join(r.hex() for r in idle))

    # --- DRAM: eight bits up to the fitted size, nothing stored after it --------
    for preset, kilobytes in (("base-4k", 4), ("base-16k", 16), ("ei-48k", 48)):
        last = 0x4000 + kilobytes * 1024 - 1
        machine = Machine(emulator, preset).write(last, b"\x5A").read(last, 1)
        if last < 0xFFFF:
            machine.write(last + 1, b"\x5A").write(last, b"\xA5").read(last + 1, 1)
        reads = machine.run()
        check("%s: last DRAM byte %04X stores what is written" % (preset, last),
              reads[0] == b"\x5A", reads[0].hex())
        if last < 0xFFFF:
            check("%s: %04X, one past the DRAM, stores nothing" % (preset, last + 1),
                  reads[1] != b"\x5A", reads[1].hex())


def main():
    emulator = find_emulator()
    if emulator is None:
        print("skip: no emulator (set TRS80_EMULATOR to the trs80 binary, or put it on the PATH)")
        return 0
    try:
        facts(emulator)
    except (RuntimeError, subprocess.SubprocessError, ValueError) as error:
        print("FAIL: could not run the emulator: %s" % error)
        return 1
    if failures:
        print("%d fact(s) do not hold." % failures)
        return 1
    print("All facts hold.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
