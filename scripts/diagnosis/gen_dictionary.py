#!/usr/bin/env python3
"""The fault dictionary: which probe fails for which fault of which part.

Builds scripts/diagnosis/faults.cpp, which puts every fault a board model
can hold onto the model and runs every probe of Probes.h, and writes from
what it prints, for each machine there is a model of - the Rev G main board
with its keyboard, an Expansion Interface alone on the harness's cable, the
two together, and the Rev D main board with its keyboard, which a Rev E is
too -

    M1TestHarness/dictionaries/Dictionary<Board>.h   the tables the firmware
                                                     eliminates with
    docs/reference/parts-coverage.md                 the same, to read

Usage:
    python3 scripts/diagnosis/gen_dictionary.py [--check | --full-check]

    --check       do not write; fail if a source of the tables has changed
                  since they were written (a hash, quick: scripts/check.sh)
    --full-check  do not write; compute everything again and fail if a
                  committed file differs. Also breaks one result in memory
                  and expects the comparison to fail, so that a check that
                  cannot fail is noticed.

Nothing here is written by hand about any part: the parts, their pins and
what they are wired to come from the board models, which come from the
netlists (scripts/boardsim/gen_board.py).
"""

import argparse
import collections
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "scripts"))
import clang_format_tool  # noqa: E402
COVERAGE = "docs/reference/parts-coverage.md"
VALUES_HEADER = "M1TestHarness/dictionaries/DictionaryValues.h"

# What the tables and the document are computed from, the elimination among
# them: the document says how narrow its answers are. A change to any of
# them makes both stale. Every file the two tools include is here - rule 30
# of scripts/check.sh holds the list to what the compiler finds
# (scripts/diagnosis/check_sources.py) - and so is the formatter the tables
# are written through.
SOURCES = [
    "M1TestHarness/Bits.h",
    "M1TestHarness/BusLineCheck.h",
    "M1TestHarness/ControlLine.h",
    "M1TestHarness/Diagnosis.h",
    "M1TestHarness/EiChecks.h",
    "M1TestHarness/EiWriteList.h",
    "M1TestHarness/EiWrites.h",
    "M1TestHarness/FaultDictionary.h",
    "M1TestHarness/FlashData.h",
    "M1TestHarness/FlashList.h",
    "M1TestHarness/KeyTestState.h",
    "M1TestHarness/KeyboardEvidence.h",
    "M1TestHarness/KeyboardLayout.h",
    "M1TestHarness/Probes.h",
    "M1TestHarness/Target.h",
    "M1TestHarness/memory_map.h",
    "M1TestHarness/test_types.h",
    "scripts/clang_format_tool.py",
    "scripts/diagnosis/MachineArgs.h",
    "scripts/diagnosis/faults.cpp",
    "scripts/diagnosis/gen_dictionary.py",
    "scripts/diagnosis/verify.cpp",
    "test/support/boardsim/BoardDef.h",
    "test/support/boardsim/BoardSim.h",
    "test/support/boardsim/CounterChips.h",
    "test/support/boardsim/FaultCheck.h",
    "test/support/boardsim/FaultList.h",
    "test/support/boardsim/FloppyChips.h",
    "test/support/boardsim/MemoryChips.h",
    "test/support/boardsim/ModelIMachine.h",
    "test/support/boardsim/ProbeRun.h",
    "test/support/boardsim/SimBus.h",
    "test/support/boardsim/boards/BoardAlps.h",
    "test/support/boardsim/boards/BoardEi.h",
    "test/support/boardsim/boards/BoardJap20.h",
    "test/support/boardsim/boards/BoardKbAdapter.h",
    "test/support/boardsim/boards/BoardRevA.h",
    "test/support/boardsim/boards/BoardRevD.h",
    "test/support/boardsim/boards/BoardRevE.h",
    "test/support/boardsim/boards/BoardRevG.h",
]

# What can still be said about a part, or the rest of a part, that no probe
# reaches: by the schematic sheet it is on. 1: the machine running its ROM
# shows it working. 2: the picture shows it working, to whoever looks.
NOT_REACHED, SEEN_WORKING, BY_EYE = 0, 1, 2

# By sheet of the main board's schematic: the Rev G's and the Rev D's name
# their sheets alike, and each sheet named here has to be one of the
# machine's main board (check_evidence()). The sheets of an Expansion
# Interface have names of their own, one of them the same - "Clock": nothing
# of an interface shows in a prompt or a picture, whatever its sheet is
# called, and what no probe reaches there is out of reach.
MAIN_BOARD_EVIDENCE = {
    "CPU": SEEN_WORKING, "CPU Gating": SEEN_WORKING, "Clock": SEEN_WORKING,
    "Video Counter": BY_EYE, "Video Generator": BY_EYE, "Video Latch": BY_EYE,
    "Video Mixer": BY_EYE, "Video Sync": BY_EYE,
}

# The interface's model is its Rev D board, whose netlist the reference has.
# Other revisions place parts differently (docs/reference/expansion-interface.md).
REV_D_NOTE = ["The interface's parts are those of its Rev D board. On another revision go by",
              "the part type, not the number."]

MACHINES = [
    {
        "name": "revg",
        "title": "Rev G main board with its keyboard",
        "namespace": "DictionaryRevG",
        "header": "M1TestHarness/dictionaries/DictionaryRevG.h",
        "note": [
            "Computed with the main board and its keyboard on the harness's cable, and no",
            "Expansion Interface.",
        ],
        "evidence": MAIN_BOARD_EVIDENCE,
    },
    {
        "name": "ei",
        "title": "Expansion Interface (Rev D), alone on the cable",
        "namespace": "DictionaryEi",
        "header": "M1TestHarness/dictionaries/DictionaryEi.h",
        "note": [
            "Computed with the interface alone on the harness's cable, asked as the Bus Check",
            "and the EI Check ask it there: `TEST*`, `INT*` and `WAIT*` read with the harness's",
            "own pull-ups, no RESET, `INT_ACK*` not judged.",
            "",
            "Both banks of RAM are fitted in the model. The EI Check leaves a bank alone where",
            "no memory answers - an interface may have 32K, 16K or none - so what is listed",
            "here for a bank holds where that bank is fitted and was asked.",
            "",
            "With a Model I on the cable as well this table is not used: see the next one.",
            "",
            *REV_D_NOTE,
        ],
        "evidence": {},
    },
    {
        "name": "revg+ei",
        "title": "Rev G main board with its keyboard and an Expansion Interface (Rev D)",
        "namespace": "DictionaryRevGEi",
        "header": "M1TestHarness/dictionaries/DictionaryRevGEi.h",
        "note": [
            "Computed with all three boards on the harness's cable, asked what the firmware",
            "asks there: the Bus Check, the quick probes of HW Detection with 48K, and the",
            "clock of the EI Check. The firmware uses this table when Target says there is a",
            "Model I with an Expansion Interface.",
            "",
            "It is a table of its own, and not the two above side by side, because the boards",
            "are not independent. A fault on an address or select line of one makes it answer",
            "where the other's memory is: a probe that fails with the board alone passes with",
            "both, and the board's own table would then clear the part that is at fault.",
            "",
            "The interface's bus connector is the main board's expansion connector, wire for",
            "wire: its signals are listed once, under the main board's.",
            "",
            *REV_D_NOTE,
        ],
        "evidence": MAIN_BOARD_EVIDENCE,
    },
    {
        "name": "revde",
        "title": "Rev D or E main board with its keyboard",
        "namespace": "DictionaryRevDE",
        "header": "M1TestHarness/dictionaries/DictionaryRevDE.h",
        "note": [
            "Computed with the Rev D main board and its keyboard on the harness's cable, and no",
            "Expansion Interface. A Rev E is the same board to the model: the reference's two",
            "netlists give the same parts, nets and links. The keyboard is the one of the Rev G",
            "table; the reference has one keyboard netlist.",
            "",
            "The firmware uses this table for a Rev D or E when Target says Model I or has not",
            "asked yet. With an Expansion Interface on the cable there is no table for these",
            "boards: the failures are listed, and no part is named.",
        ],
        "evidence": MAIN_BOARD_EVIDENCE,
    },
]

BOARDS = ["main", "keyboard", "ei"]
BOARD_TITLES = {"main": "Main board", "keyboard": "Keyboard", "ei": "Expansion Interface"}

# The probe groups of Probes.h, in their order: how a probe is called, and the
# test that asks it. The sizes are checked against what the tool reports. The
# driven levels in upper case, as the ledger and Bus Check write them
# (docs/conventions.md, section 2.1).
CONTROL = ["RAS*", "MUX", "CAS*", "RD*", "WR*", "IN*", "OUT*"]
OTHER = ["TEST* HIGH at rest", "TEST* LOW when driven", "WAIT* not held LOW",
         "INT* not held LOW", "INT_ACK* not held LOW", "SYS_RES* not held LOW"]
EI_CLOCK = ["clock bit clear after a read", "clock bit set again within 30 ms",
            "clock bit the same at 37F0", "clock bit kept by reads of 37E4, 37E8, 37EC",
            "clock bit kept by reads of 37C0 to 17E0", "INT* LOW when the clock asks",
            "INT* let go by the read", "clock asks 40 times a second",
            "clock bit kept by reads of 3FE0, 77E0, B7E0"]
EI_FLOPPY = ["controller status driven, NOT READY, idle", "controller registers keep bits 0-3",
             "controller registers keep bits 4-7", "controller registers told apart",
             "drive 0 select makes READY", "drive 1 select makes READY",
             "drive 2 select makes READY", "drive 3 select makes READY",
             "motor timer holds 1.5 s", "motor timer lets go within 5 s",
             "writes elsewhere leave READY alone", "printer loopback D0 to D7",
             "printer loopback D1 to D6", "printer loopback D2 to D5", "printer loopback D3 to D4"]
# By the name of the group's enumerator in Probes.h, which the tool prints with
# its size: a group moved, added or renamed there is not taken for another here.
GROUP_TEXTS = {
    "DATA_NOT_HIGH": ("Bus Check", 8, lambda i: "D%d not held HIGH" % i),
    "DATA_NOT_LOW": ("Bus Check", 8, lambda i: "D%d not held LOW" % i),
    "ADDRESS_NOT_HIGH": ("Bus Check", 16, lambda i: "A%d not held HIGH" % i),
    "ADDRESS_NOT_LOW": ("Bus Check", 16, lambda i: "A%d not held LOW" % i),
    "CONTROL_NOT_HIGH": ("Bus Check", 7, lambda i: "%s not held HIGH" % CONTROL[i]),
    "CONTROL_NOT_LOW": ("Bus Check", 7, lambda i: "%s not held LOW" % CONTROL[i]),
    "OTHER_LINE": ("Bus Check", 6, lambda i: OTHER[i]),
    "ROM_AREA": ("ROM", 3, lambda i: "ROM %s contents" % "ABC"[i]),
    "ROM_DRIVEN": ("Decoding", 1, lambda i: "ROM drives the data bus"),
    "VIDEO_BIT": ("Video RAM", 8, lambda i: "video RAM bit %d" % i),
    "DRAM_BIT": ("DRAM", 24, lambda i: "DRAM %04X bit %d" % (0x4000 + 0x4000 * (i // 8), i % 8)),
    "MODE_LATCH": ("Port FF", 1, lambda i: "mode latch"),
    "CASSETTE_LATCH": ("Port FF", 1, lambda i: "cassette flip-flop"),
    "KEYBOARD_REST": ("Keyboard at rest", 8, lambda i: "keyboard at rest bit %d" % i),
    "GAP_3000": ("Decoding", 1, lambda i: "3000-37DF silent"),
    "EI_CHECK": ("EI Check", 9, lambda i: EI_CLOCK[i]),
    "GAP_3400": ("Decoding", 1, lambda i: "3400-37DF silent (Japanese boards, which have no table)"),
    "EI_FLOPPY": ("EI Writes", 15, lambda i: EI_FLOPPY[i]),
    "KEY_ROW": ("Keyboard", 8, lambda i: "a key of row %d went down" % i),
    "KEY_COLUMN": ("Keyboard", 8, lambda i: "a key of column %d went down" % i),
}
GROUP_ORDER = [
    "DATA_NOT_HIGH",
    "DATA_NOT_LOW",
    "ADDRESS_NOT_HIGH",
    "ADDRESS_NOT_LOW",
    "CONTROL_NOT_HIGH",
    "CONTROL_NOT_LOW",
    "OTHER_LINE",
    "ROM_AREA",
    "ROM_DRIVEN",
    "VIDEO_BIT",
    "DRAM_BIT",
    "MODE_LATCH",
    "CASSETTE_LATCH",
    "KEYBOARD_REST",
    "GAP_3000",
    "EI_CHECK",
    "GAP_3400",
    "EI_FLOPPY",
    "KEY_ROW",
    "KEY_COLUMN",
]
GROUPS = [GROUP_TEXTS[name] for name in GROUP_ORDER]
PROBE_COUNT = sum(size for _, size, _ in GROUPS)

EVIDENCE_TEXT = {NOT_REACHED: "-", SEEN_WORKING: "seen working", BY_EYE: "by eye"}
EVIDENCE_NAMES = {NOT_REACHED: "NOT_REACHED", SEEN_WORKING: "SEEN_WORKING", BY_EYE: "BY_EYE"}

# Parts of the boards that are no logic and are listed all the same: the
# ledger names every IC, transistor and crystal, reached or not.
LISTED = re.compile(r"^(Z|Q|Y)\d+$")

# The fault of a resistor that pulls a net: in the tables only where a probe
# sees it. Most pulls hold an input that reads high when it floats: then
# nothing changes, and the part would only take one of the 255 numbers.
PULL_OPEN = re.compile(r"^(pin \d+ )?pull-(up|down) open$")

# A member of a class with more faults of its part than the codes below this
# one can count (FaultDictionary::MANY_FAULTS).
MANY_FAULTS = 255


# What to do when the committed tables are not what their sources give.
RUN_AGAIN = ("run scripts/diagnosis/gen_dictionary.py (about an hour on all cores), then "
             "scripts/generated_manifest.py --write, and set SettingsStore::TABLES_HASH "
             "(M1TestHarness/SettingsStore.h) to the first 8 digits of the tables' new sha256")


def fail(message):
    sys.exit("gen_dictionary.py: " + message)


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as handle:
        return handle.read()


def sources_hash():
    digest = hashlib.sha256()
    for path in SOURCES:
        digest.update(path.encode() + b"\0" + read(path).encode() + b"\0")
    return digest.hexdigest()


def natural(ref):
    match = re.match(r"([A-Za-z]+)(\d+)$", ref)
    return (match.group(1), int(match.group(2))) if match else (ref, 0)


# ---------------------------------------------------------------------------
# Running the model
# ---------------------------------------------------------------------------

def compile_command(name, *options):
    """How the tool scripts/diagnosis/<name>.cpp is compiled, with these options: the
    compiler, the standard and where its includes are found. check_sources.py lists the
    includes with the same command."""
    return ([os.environ.get("CXX", "c++"), "-std=gnu++11"] + list(options) +
            ["-I", "M1TestHarness", "-I", "test/support", "scripts/diagnosis/%s.cpp" % name])


def build_tool(directory, name):
    tool = os.path.join(directory, name)
    command = compile_command(name, "-O2", "-Wall", "-Wextra", "-Werror") + ["-o", tool]
    result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    if result.returncode != 0:
        fail("scripts/diagnosis/%s.cpp does not build:\n%s" % (name, result.stderr))
    return tool


def in_parallel(tool, machine):
    """The lines the tool prints, the faults split over the processors."""
    jobs = os.cpu_count() or 2
    running = [subprocess.Popen([tool, machine, str(jobs), str(k)], stdout=subprocess.PIPE,
                                text=True) for k in range(jobs)]
    lines = []
    for process in running:
        output = process.communicate()[0]
        if process.returncode != 0:
            fail("%s failed for the machine %s (exit status %d)" %
                 (os.path.basename(tool), machine, process.returncode))
        lines += output.splitlines()
    return lines


def run_verify(tool, machine, faults, detected, unsettled):
    """How many faults are seen with how many parts suspected: {parts: faults}.
    Every fault of the machine has to be checked, and the ones seen have to
    be the ones the tables count as seen: a verify that checked fewer would
    pass for the ones it left out. Faults the model does not settle with are
    not in the tables, and not checked."""
    narrow, wrong, lines, seen_count = collections.Counter(), [], 0, 0
    for line in in_parallel(tool, machine):
        right, seen, suspects, board, part, what = line.split("\t")
        if what == "none" or (board, part, what) in unsettled:
            continue  # the healthy machine: no fault to lead back
        lines += 1
        if seen == "1":
            seen_count += 1
        if right != "1":
            wrong.append("%s %s %s" % (board, part, what))
        elif seen == "1":
            narrow[int(suspects)] += 1
    if wrong:
        fail("%s: the elimination does not lead back to the part for %d fault(s): %s" %
             (machine, len(wrong), "; ".join(wrong[:10])))
    if lines != faults or seen_count != detected:
        fail("%s: verify checked %d faults and saw %d; the machine has %d, %d of them detected" %
             (machine, lines, seen_count, faults, detected))
    return narrow


def probes_of(text):
    data = bytes.fromhex(text)
    return frozenset(p for p in range(PROBE_COUNT) if data[p >> 3] >> (p & 7) & 1)


def run_machine(tool, machine):
    """Every part of the machine, and every fault with the probes it fails."""
    called = machine["name"]
    groups = subprocess.run([tool, called, "probes"], capture_output=True, text=True, check=True)
    told = [tuple(line.split("\t")) for line in groups.stdout.splitlines()]
    named = [(name, str(GROUP_TEXTS[name][1])) for name in GROUP_ORDER]
    if told != named:
        fail("the probe groups of Probes.h are not the ones named in this script: %s" % told)

    listing = subprocess.run([tool, called, "parts"], capture_output=True, text=True, check=True)
    parts = collections.OrderedDict()
    for line in listing.stdout.splitlines():
        board, ref, value, sheet = line.split("\t")
        parts[(board, ref)] = {"board": board, "ref": ref, "value": value, "sheet": sheet,
                               "faults": [], "unsettled": []}
    check_evidence(machine, parts)

    healthy = None
    for line in in_parallel(tool, called):
        board, ref, value, what, failed, wobbles = line.split("\t")
        if what == "none":
            healthy = probes_of(failed)
            continue
        part = parts[(board, ref)]
        if " shorted " in what:
            part["value"] = value  # the connector, called what it is
        if wobbles != "-":
            # The model gave up on this fault (Board::unstable()): what the
            # probes found is what the cut-off left. Not judged.
            part["unsettled"].append(what)
            continue
        part["faults"].append((what, probes_of(failed)))
    if healthy is None:
        fail("%s: no line for the healthy machine (fault \"none\")" % called)
    if healthy:
        fail("%s: the healthy machine fails %s: nothing can be told from that" %
             (called, probe_names(healthy)))
    for part in parts.values():
        part["faults"].sort(key=lambda fault: fault_order(fault[0]))
        part["unsettled"].sort(key=fault_order)
        for what in part["unsettled"]:
            print("%s: the model does not settle with %s %s %s: not judged" %
                  (called, part["board"], part["ref"], what))
    return parts


def check_evidence(machine, parts):
    """Every sheet the machine's evidence names is a sheet of its main board: a
    name that is not would leave the parts of that sheet out of reach without a
    word."""
    sheets = set(part["sheet"] for part in parts.values() if part["board"] == "main")
    missing = sorted(set(machine["evidence"]) - sheets)
    if missing:
        fail("%s: the evidence names sheets its main board does not have: %s" %
             (machine["name"], ", ".join(missing)))


def fault_order(what):
    match = re.match(r"(pin|pair) (\d+) (.+)$", what)
    if match:
        return (0, int(match.group(2)), match.group(3))
    return (1, 0, what)


def floating_seen(part):
    """The open inputs of a CMOS part a probe can see: the ones whose pin, held
    low or held high, fails a probe. Floating, the input may fail those or
    none: it goes into the class that fails nothing, which no probe clears."""
    failing = set(what for what, probes in part["faults"] if probes)
    seen = set()
    for what, _ in part["faults"]:
        match = re.match(r"pin (\d+) floats$", what)
        if match and ("pin %s low" % match.group(1) in failing or
                      "pin %s high" % match.group(1) in failing):
            seen.add(what)
    return seen


# ---------------------------------------------------------------------------
# The dictionary
# ---------------------------------------------------------------------------

def unseen_pulls(parts):
    """The resistors whose only faults are opens of their pulls, and none of
    them seen: left out of the tables."""
    return [part for part in parts.values()
            if part["faults"] and all(PULL_OPEN.match(what) for what, _ in part["faults"])
            and not any(probes for _, probes in part["faults"])]


def dictionary_of(parts, evidence_of_sheet):
    """Parts in the order of the tables, and the classes of faults."""
    quiet = unseen_pulls(parts)
    listed = [part for part in parts.values()
              if (part["faults"] or part["unsettled"] or LISTED.match(part["ref"]))
              and part not in quiet]
    listed.sort(key=lambda part: (BOARDS.index(part["board"]), natural(part["ref"])))
    if len(listed) > MANY_FAULTS:
        fail("more than 255 parts: a member names its part in a byte below 255")
    classes = collections.defaultdict(lambda: collections.Counter())
    for index, part in enumerate(listed):
        part["index"] = index
        part["floating"] = floating_seen(part)
        part["seen"] = sum(1 for _, probes in part["faults"] if probes)
        part["detected"] = part["seen"] + len(part["floating"])
        part["evidence"] = NOT_REACHED if part["board"] == "ei" else \
            evidence_of_sheet.get(part["sheet"], NOT_REACHED)
        if len(part["faults"]) > 255:
            fail("more than 255 faults of " + part["ref"])
        for what, probes in part["faults"]:
            if probes or what in part["floating"]:
                classes[probes][index] += 1
    ordered = sorted(classes.items(), key=lambda item: sorted(item[0]))
    return listed, ordered


def c_string(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def flash_value(part):
    return "" if part["value"] in ("~", "-") else part["value"]


def set_bytes(probes):
    """A set of probes as the bytes of a Probes::Set."""
    data = bytearray((PROBE_COUNT + 7) // 8)
    for probe in probes:
        data[probe >> 3] |= 1 << (probe & 7)
    return data


def probe_bytes(classes):
    """The bytes of a set that a class of the table has, bit i for byte i, and
    how many bytes a class's header has: a bit for each of them."""
    if (PROBE_COUNT + 7) // 8 > 24:
        fail("more than 192 probes: a class's header has 24 bits at most")
    used = 0
    for probes, _ in classes:
        used |= sum(1 << i for i, byte in enumerate(set_bytes(probes)) if byte)
    return used, (bin(used).count("1") + 7) // 8


def probe_record(probes, used, header):
    """A class's probes as FaultDictionary.h stores them: `header` bytes, a bit
    for each byte of `used` in their order, set where the class has it, then
    those bytes."""
    data = set_bytes(probes)
    places = [i for i in range(len(data)) if used >> i & 1]
    has = sum(1 << n for n, i in enumerate(places) if data[i])
    return bytes((has >> (8 * k)) & 0xFF for k in range(header)) + \
        bytes(data[i] for i in places if data[i])


def member_record(part, faults, part_count):
    """A member as FaultDictionary.h stores it: the part's number with one
    fault, else a code of the faults, or MANY_FAULTS and the count after it."""
    if faults == 1:
        return [part]
    code = part_count + faults - 2
    return [code, part] if code < MANY_FAULTS else [MANY_FAULTS, part, faults]


def shared_values(parts):
    """The values of the parts of every board, in the order of the shared list."""
    return sorted(set(flash_value(part) for part in parts))


def values_text(values, digest):
    lines = [
        "#ifndef DICTIONARY_VALUES_H",
        "#define DICTIONARY_VALUES_H",
        "",
        "// GENERATED by scripts/diagnosis/gen_dictionary.py - do not edit.",
        "// Sources: sha256 " + digest,
        "//",
        "// The values of the parts of every fault dictionary, in one list they share,",
        "// each ended by its 0: a part's value is the how-manyth of them",
        "// (FaultDictionary::valueOf).",
        "",
        '#include "../FlashData.h"',
        "",
        "namespace DictionaryValues {",
        "",
        "const char VALUES[] PROGMEM =",
    ]
    for index, value in enumerate(values):
        end = ";" if index == len(values) - 1 else ""
        lines.append("    " + c_string(value)[:-1] + '\\0"' + end)
    lines += [
        "",
        "}  // namespace DictionaryValues",
        "",
        "#endif  // DICTIONARY_VALUES_H",
    ]
    return clang_format("\n".join(lines) + "\n", VALUES_HEADER)


def header_text(machine, listed, classes, digest, values):
    # The header's name with "_" before each word, as docs/conventions.md 1.5 says
    # (scripts/check.sh rule 28): an acronym is one word, DictionaryRevDE.h's DE.
    stem = os.path.splitext(os.path.basename(machine["header"]))[0]
    guard = re.sub(r"(?<=[a-z0-9])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])", "_", stem).upper() + "_H"
    lines = [
        "#ifndef " + guard,
        "#define " + guard,
        "",
        "// GENERATED by scripts/diagnosis/gen_dictionary.py - do not edit.",
        "// Sources: sha256 " + digest,
        "//",
        "// The fault dictionary of the " + machine["title"] + ": see",
        "// FaultDictionary.h for what the tables hold, and",
        "// docs/reference/parts-coverage.md for the same data to read.",
        "",
        '#include "../FaultDictionary.h"',
        '#include "./DictionaryValues.h"',
        "",
        "namespace " + machine["namespace"] + " {",
        "",
    ]
    lines.append("const uint8_t PART_COUNT = %d;" % len(listed))
    lines.append("constexpr FaultDictionary::PackedPart PARTS[PART_COUNT] FAR_FLASH = {")
    for part in listed:
        lines.append("    {%s, %d, FaultDictionary::%s, FaultDictionary::%s, %d}," % (
            c_string(part["ref"]), values.index(flash_value(part)),
            {"main": "MAIN_BOARD", "keyboard": "KEYBOARD",
             "ei": "EXPANSION_INTERFACE"}[part["board"]],
            EVIDENCE_NAMES[part["evidence"]], part["detected"]))
    lines.append("};")
    lines.append("")
    lines.append("#ifndef __AVR__")
    lines.append("// How many faults of each part the model can hold, 0 for a part that is not")
    lines.append("// in it: for the host tests. The firmware does not read it.")
    lines.append("const uint8_t PART_FAULTS[PART_COUNT] = {%s};" %
                 ", ".join(str(len(part["faults"])) for part in listed))
    lines.append("#endif")
    lines.append("")
    lines.append("const uint16_t CLASS_COUNT = %d;" % len(classes))
    used, header = probe_bytes(classes)
    records = [bytes([header, used & 0xFF, (used >> 8) & 0xFF, used >> 16])]
    records += [probe_record(probes, used, header) for probes, _ in classes]
    lines.append("// First how many bytes each class's header has; then, in three bytes, which")
    lines.append("// bytes of a set of probes a class here can have, bit i for byte i (here %s)." %
                 ranges([i for i in range(24) if used >> i & 1]))
    lines.append("// Then each class: its header, a bit for each of those bytes in their order,")
    lines.append("// set where the class has it, then those bytes (FaultDictionary::PROBE_FORMAT).")
    lines.append("const uint8_t CLASS_PROBES[%d] FAR_FLASH = {" % sum(len(r) for r in records))
    for record in records:
        lines.append("    " + " ".join("0x%02X," % byte for byte in record))
    lines.append("};")
    lines.append("")
    sizes, streams = [], []
    for _, counts in classes:
        stream = [byte for index in sorted(counts)
                  for byte in member_record(index, counts[index], len(listed))]
        if len(stream) > 255:
            fail("a class of more than 255 bytes of members: its size is a byte")
        sizes.append(len(stream))
        streams.append(stream)
    lines.append("// How many bytes of MEMBERS each class has.")
    lines.append("const uint8_t CLASS_SIZES[CLASS_COUNT] FAR_FLASH = {%s};" %
                 ", ".join(str(size) for size in sizes))
    lines.append("")
    lines.append("// The parts of each class, one class after the other: a part with one fault in")
    lines.append("// it is its number; with more, PART_COUNT plus the faults less 2 comes first,")
    lines.append("// then the number; or 255, the number and how many (FaultDictionary::MANY_FAULTS).")
    lines.append("const uint8_t MEMBERS[%d] FAR_FLASH = {" % sum(len(x) for x in streams))
    for stream in streams:
        lines.append("    " + " ".join("%d," % byte for byte in stream))
    lines.append("};")
    lines.append("")
    lines.append("// The tables as one thing. Nothing of it is kept in RAM; four of them are")
    lines.append("// in far flash (FlashData.h).")
    lines.append("inline FaultDictionary::Dictionary dictionary() {")
    lines.append("  const FaultDictionary::Dictionary all = {pgm_get_far_address(PARTS), "
                 "DictionaryValues::VALUES, "
                 "pgm_get_far_address(CLASS_PROBES), pgm_get_far_address(CLASS_SIZES), "
                 "pgm_get_far_address(MEMBERS), PART_COUNT, CLASS_COUNT, {0, 0}, {0, 0}};")
    lines.append("  return all;")
    lines.append("}")
    lines.append("")
    lines.append("}  // namespace " + machine["namespace"])
    lines.append("")
    lines.append("#endif  // " + guard)
    return clang_format("\n".join(lines) + "\n", machine["header"])


def clang_format(text, path):
    """The text laid out as the file `path` with the clang-format the repository is
    formatted with (scripts/clang_format_tool.py)."""
    return clang_format_tool.format_text(text, path, "gen_dictionary.py")


# ---------------------------------------------------------------------------
# The document
# ---------------------------------------------------------------------------

def ranges(numbers):
    """[0, 1, 2, 5] as "0-2, 5"."""
    out, numbers = [], sorted(numbers)
    while numbers:
        end = 0
        while end + 1 < len(numbers) and numbers[end + 1] == numbers[end] + 1:
            end += 1
        out.append(str(numbers[0]) if end == 0 else "%d-%d" % (numbers[0], numbers[end]))
        numbers = numbers[end + 1:]
    return ", ".join(out)


def probe_names(probes):
    """A set of probes in words, a group at a time."""
    out, first = [], 0
    for _, size, name in GROUPS:
        inside = sorted(p - first for p in probes if first <= p < first + size)
        first += size
        if not inside:
            continue
        names = [name(i) for i in inside]
        # "D0 not held LOW", "D1 not held LOW" as "D0, D1 not held LOW", and
        # "video RAM bit 0" to "bit 7" as "video RAM bits 0-7".
        heads = [re.match(r"^(DRAM [0-9A-F]{4} bit|video RAM bit|keyboard at rest bit) (\d)$", n)
                 for n in names]
        tails = [re.match(r"^(\S+) (not held (?:HIGH|LOW))$", n) for n in names]
        if len(names) > 1 and all(heads):
            for prefix in dict.fromkeys(m.group(1) for m in heads):
                bits = [int(m.group(2)) for m in heads if m.group(1) == prefix]
                out.append("%s%s %s" % (prefix, "s" if len(bits) > 1 else "", ranges(bits)))
        elif len(names) > 1 and all(tails):
            out.append("%s %s" % (lines_text([m.group(1) for m in tails]), tails[0].group(2)))
        else:
            out.extend(names)
    return "; ".join(out)


def lines_text(names):
    """["D0", "D1", "D2", "RD*"] as "D0-D2, RD*"."""
    out, index = [], 0
    while index < len(names):
        match = re.match(r"^([AD])(\d+)$", names[index])
        end = index
        while match and end + 1 < len(names) and \
                names[end + 1] == "%s%d" % (match.group(1), int(match.group(2)) + end + 1 - index):
            end += 1
        out.append(names[index] if end == index else "%s-%s" % (names[index], names[end]))
        index = end + 1
    return ", ".join(out)


def tests_of(probes):
    out, first = [], 0
    for test, size, _ in GROUPS:
        if any(first <= p < first + size for p in probes) and test not in out:
            out.append(test)
        first += size
    return out


def by_pin(whats):
    """["pin 1 low", "pin 2 low", "removed"] as "pins 1-2 low; removed"."""
    by_kind, other = collections.OrderedDict(), []
    for what in whats:
        match = re.match(r"pin (\d+) (.+)$", what)
        if match:
            by_kind.setdefault(match.group(2), []).append(int(match.group(1)))
        else:
            other.append(what)
    out = ["%s %s %s" % ("pin" if len(pins) == 1 else "pins", ranges(pins), kind)
           for kind, pins in by_kind.items()]
    return "; ".join(out + other)


def levels(text):
    """The model's names of faults ("pin 3 low", "pin 5 holds its line high", "INT* shorted
    high": boardsim/FaultList.h) with the driven levels in upper case, as the rest of the
    document writes them."""
    return re.sub(r"\b(low|high)\b", lambda match: match.group(1).upper(), text)


def unseen_text(part):
    unseen = [what for what, probes in part["faults"]
              if not probes and what not in part["floating"]]
    out = []
    if unseen:
        out.append("all" if len(unseen) == len(part["faults"]) else by_pin(unseen))
    if part["floating"]:
        out.append(by_pin(sorted(part["floating"], key=fault_order)) + ": never cleared")
    if part["unsettled"]:
        out.append(by_pin(part["unsettled"]) + ": not judged, the model does not settle")
    return levels("; ".join(out)) or "-"


def cell(text):
    return text.replace("|", "\\|")


def document_text(results, digest):
    lines = [
        "# Parts coverage",
        "",
        "<!-- GENERATED by scripts/diagnosis/gen_dictionary.py - do not edit. -->",
        "<!-- Sources: sha256 %s -->" % digest,
        "",
        "What the harness can find out about each part of a board, and what it cannot.",
        "",
        "Nobody wrote this table. A model of each board is generated from its KiCad netlist",
        "(`scripts/boardsim/gen_board.py`). Onto that model goes one fault at a time:",
        "",
        "- each pin of each part held LOW, held HIGH and - for a pin the part drives - open;",
        "  for a pin the part only reads, held is what its own gate sees;",
        "- each input of each part shorted inside its chip, to ground and to +5 V, which holds",
        "  the whole line for every part on it;",
        "- each input of a CMOS part (74C00, 74C04, 4049B, 4518) open. It floats and may read",
        "  either level: where the pin held LOW or HIGH is seen, a probe may see it, and none",
        "  can clear it. A CMOS part is at best partly tested;",
        "- each part out of its socket;",
        "- each resistor that pulls a line up or down, open. It is in the tables only where a",
        "  probe sees it: most pulls hold an input that reads HIGH anyway when it floats;",
        "- each pair of a strapping block and each key the other way round from how the board",
        "  is built;",
        "- each signal of the connector the harness's cable is on, shorted to ground and to",
        "  +5 V.",
        "",
        "With each fault every probe the machine can be asked is run through the harness's own",
        "bus cycles, by the firmware's own code for each test as `test/support/boardsim/ProbeRun.h`",
        "runs it (`Probes.h`, `BusLineCheck.h`, `EiChecks.h`, `EiWrites.h`, `KeyboardEvidence.h`),",
        "and what failed is kept. A fault is **seen** when at least one probe fails for it. The",
        "firmware's Diagnosis works from the same tables (`M1TestHarness/dictionaries/`): a probe",
        "that passes clears a part of exactly the faults listed here as failing it, and no other.",
        "",
        "What this is not:",
        "",
        "- **Not a statement about speed, levels or margins.** The model is logic: a line is",
        "  HIGH, LOW or not driven, and every part answers at once. A chip that is too slow, a",
        "  weak output and a fault that comes and goes are not in the list of faults.",
        "- **Not a statement about the Z80 side.** While the harness holds the bus, the buffers",
        "  between the Z80 and the bus are off. Nothing the harness does passes through them.",
        "- **Not a statement about resistors in series.** One of 1 kOhm or less between two",
        "  logic lines is a wire to the model; the others, and every capacitor, are not in it.",
        "- **Not certain where a line floats.** A line nothing drives or pulls - an open pull-up",
        "  is one - is read by the model as LOW where the harness reads it without its own",
        "  pull-up. A real pin may read it either way.",
        "- **Not measured.** No Model I and no Expansion Interface has been asked. Where the",
        "  model is wrong about a board, this table is wrong with it.",
        "",
        "The probes, by the test that asks them:",
        "",
        "| Test | Probes |",
        "| --- | --- |",
    ]
    by_test, first = collections.OrderedDict(), 0
    for test, size, name in GROUPS:
        by_test.setdefault(test, []).append(probe_names(range(first, first + size)))
        first += size
    for test, names in by_test.items():
        lines.append("| %s | %s |" % (test, cell("; ".join(names))))
    lines.append("")

    for machine, listed, classes, narrow, quiet in results:
        faults = sum(len(part["faults"]) for part in listed)
        seen = sum(part["detected"] for part in listed)
        verified = sum(narrow.values())
        unsettled = sum(len(part["unsettled"]) for part in listed)
        modelled = [part for part in listed if part["faults"]]
        lines += ["## " + machine["title"], ""] + machine["note"] + [
            "",
            "| | |",
            "| --- | --- |",
            "| Parts with faults in the model | %d |" % len(modelled),
            "| Faults | %d |" % faults,
            "| Seen by at least one probe | %d (%d %%) |" % (seen, round(100.0 * seen / faults)),
            "| Parts with every fault seen | %d |" %
            sum(1 for part in modelled if part["detected"] == len(part["faults"])),
            "| Parts with no fault seen | %d |" %
            sum(1 for part in modelled if part["detected"] == 0),
            "| Sets of faults no probe tells apart | %d |" % len(classes),
        ] + ([
            "| Faults the model does not settle with, not judged | %d |" % unsettled,
        ] if unsettled else []) + [
            "",
            "### How narrow the answer is",
            "",
            "Every fault was then put back onto the model and taken through the firmware's",
            "own elimination with these tables. For each fault a probe sees, the part came out",
            "as a suspect, and with it only the parts no probe can tell from it. How many",
            "parts that leaves to choose from:",
            "",
            "| Parts suspected | Faults | Of the faults seen, up to here |",
            "| --- | --- | --- |",
        ]
        running = 0
        for parts_suspected in sorted(narrow):
            running += narrow[parts_suspected]
            lines.append("| %d | %d | %d %% |" % (parts_suspected, narrow[parts_suspected],
                                                 round(100.0 * running / verified)))
        lines += [
            "",
            "### Part by part",
            "",
            "\"Otherwise\" is what can still be said about the faults no probe sees: *seen",
            "working* when the machine runs its ROM, *by eye* when the picture is right.",
            "",
            "| Board | Part | Type | Sheet | Faults | Seen | Seen by | Not seen | Otherwise |",
            "| --- | --- | --- | --- | --- | --- | --- | --- | --- |",
        ]
        for part in listed:
            probes = set()
            for _, failed in part["faults"]:
                probes |= failed
            lines.append("| %s | %s | %s | %s | %d | %d | %s | %s | %s |" % (
                BOARD_TITLES[part["board"]], part["ref"], cell(flash_value(part) or "-"),
                part["sheet"], len(part["faults"]), part["detected"],
                ", ".join(tests_of(probes)) or "-",
                unseen_text(part) if part["faults"] else "not in the model",
                EVIDENCE_TEXT[part["evidence"]]))
        if quiet:
            lines += [
                "",
                "Resistors that pull a line, whose open no probe sees, and which are left out of",
                "the tables: %s." % ", ".join(sorted((part["ref"] for part in quiet), key=natural)),
            ]
        lines += [
            "",
            "### Faults that look the same",
            "",
            "Each row is a set of probes and every fault that fails exactly those. With more",
            "than one part in a row, no probe can say which of them it is: they are suspects",
            "together. The figure after a part is how many of its faults are in the row.",
            "",
            "| Fails | Parts |",
            "| --- | --- |",
        ]
        for probes, counts in classes:
            fails = probe_names(probes) if probes else \
                "nothing for sure: open CMOS inputs, which may fail what their pin held LOW " \
                "or HIGH fails, and which no probe clears"
            members = ", ".join("%s%s (%d)" % (
                "" if listed[index]["board"] == "main" else
                BOARD_TITLES[listed[index]["board"]].lower() + " ",
                listed[index]["ref"], counts[index]) for index in sorted(counts))
            lines.append("| %s | %s |" % (cell(fails), members))
        lines.append("")
    return "\n".join(lines)


# ---------------------------------------------------------------------------

def stale(path, text):
    full = os.path.join(ROOT, path)
    return not os.path.exists(full) or read(path) != text


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--full-check", action="store_true")
    arguments = parser.parse_args()
    digest = sources_hash()
    if not arguments.check:
        # Asked first thing: the faults take an hour, and their tables are
        # written formatted.
        clang_format_tool.tool("gen_dictionary.py")

    if arguments.check:
        marker = "sha256 " + digest
        old = [path for path in [m["header"] for m in MACHINES] + [VALUES_HEADER, COVERAGE]
               if not os.path.exists(os.path.join(ROOT, path)) or marker not in read(path)]
        if old:
            fail("the fault dictionary is older than its sources (%s): %s" %
                 (", ".join(old), RUN_AGAIN))
        return

    def write(path, text):
        os.makedirs(os.path.dirname(os.path.join(ROOT, path)), exist_ok=True)
        with open(os.path.join(ROOT, path), "w", encoding="utf-8") as handle:
            handle.write(text)
        print("wrote " + path)

    directory = tempfile.mkdtemp(prefix="dictionary-")
    try:
        tool = build_tool(directory, "faults")
        results = []
        for machine in MACHINES:
            parts = run_machine(tool, machine)
            listed, classes = dictionary_of(parts, machine["evidence"])
            results.append([machine, listed, classes, None, unseen_pulls(parts)])
        values = shared_values([part for result in results for part in result[1]])
        if len(values) > 255:
            fail("more than 255 values: a part names its value in a byte")
        headers = {machine["header"]: header_text(machine, listed, classes, digest, values)
                   for machine, listed, classes, _, _ in results}
        headers[VALUES_HEADER] = values_text(values, digest)
        if arguments.full_check:
            differing = [path for path, text in headers.items() if stale(path, text)]
            if differing:
                fail("not what the model gives: %s: %s" % (", ".join(differing), RUN_AGAIN))
        # verify.cpp reads the tables from the tree: they are written for it,
        # and put back as they were if it fails.
        before = {path: read(path) if os.path.exists(os.path.join(ROOT, path)) else None
                  for path in headers}
        if not arguments.full_check:
            for path, text in headers.items():
                write(path, text)
        try:
            # Every fault once more, now through the tables as the firmware
            # reads them and through its elimination: the part has to come out.
            checker = build_tool(directory, "verify")
            for result in results:
                machine, listed, quiet = result[0], result[1], result[4]
                left_out = set((part["board"], part["ref"], what)
                               for part in listed for what in part["unsettled"])
                left_out |= set((part["board"], part["ref"], what)
                                for part in quiet for what, _ in part["faults"])
                result[3] = run_verify(checker, machine["name"],
                                       sum(len(part["faults"]) for part in listed),
                                       sum(part["seen"] for part in listed), left_out)
        except SystemExit:
            if not arguments.full_check:
                for path, text in before.items():
                    if text is not None:
                        write(path, text)
            raise
    finally:
        shutil.rmtree(directory, ignore_errors=True)

    document = document_text(results, digest)
    if arguments.full_check:
        if stale(COVERAGE, document):
            fail("not what the model gives: %s: %s" % (COVERAGE, RUN_AGAIN))
        # One result broken in memory: the first class loses a probe. The
        # comparison above has to notice, or it compares nothing.
        machine, listed, classes, _, _ = results[0]
        probes, counts = classes[0]
        broken = [(frozenset(sorted(probes)[1:]) or frozenset([PROBE_COUNT - 1]), counts)]
        if not stale(machine["header"],
                     header_text(machine, listed, broken + classes[1:], digest, values)):
            fail("a broken result compares equal: the full check checks nothing")
        print("gen_dictionary.py: the committed tables are what the model gives, and every "
              "fault a probe sees leads back to its part")
        return
    write(COVERAGE, document)


if __name__ == "__main__":
    main()
