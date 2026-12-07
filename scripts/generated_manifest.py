#!/usr/bin/env python3
"""The files the generators write, and the generator files that no other hash covers, with
the sha256 of each: scripts/generated.sha256.

A generated file changes through its generator only. scripts/check.sh compares the manifest
with the files, which needs neither the TRS80_M1_Info reference nor clang-format: a hand edit
of a dictionary, a board model or parts-coverage.md fails it, and so does a change to
gen_board.py or parts.py that was not followed by a run of it.

Usage:
    python3 scripts/generated_manifest.py           compare; exit status 1 on a difference
    python3 scripts/generated_manifest.py --write   write the manifest from the files as
                                                    they are, after running a generator
"""

import argparse
import hashlib
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MANIFEST = "scripts/generated.sha256"

# What scripts/boardsim/gen_board.py writes, and the files it is made of: the dictionaries'
# own sources hash covers the three boards they are computed on, not the other three.
BOARDS = [
    "scripts/boardsim/gen_board.py",
    "scripts/boardsim/parts.py",
    "test/support/boardsim/boards/BoardAlps.h",
    "test/support/boardsim/boards/BoardEi.h",
    "test/support/boardsim/boards/BoardRevA.h",
    "test/support/boardsim/boards/BoardRevD.h",
    "test/support/boardsim/boards/BoardRevE.h",
    "test/support/boardsim/boards/BoardRevG.h",
]
# What scripts/diagnosis/gen_dictionary.py writes. Its sources are hashed into these files
# themselves (gen_dictionary.py --check); this covers their bodies.
DICTIONARIES = [
    "M1TestHarness/dictionaries/DictionaryEi.h",
    "M1TestHarness/dictionaries/DictionaryRevG.h",
    "M1TestHarness/dictionaries/DictionaryRevGEi.h",
    "M1TestHarness/dictionaries/DictionaryValues.h",
    "docs/reference/parts-coverage.md",
]
# What scripts/qr/make_vectors.py writes, and the script: the QR encoder's test symbols.
QR_VECTORS = [
    "scripts/qr/make_vectors.py",
    "test/test_qr_code/vectors.h",
]
# What scripts/boardmap/gen_board_map.py writes from RetroStack's KiCad boards, and the
# script: the board map's places (rule 22 compares it with the boards when TRS80_KICAD is set).
BOARD_MAP = [
    "scripts/boardmap/gen_board_map.py",
    "M1TestHarness/BoardMaps.h",
]
FILES = BOARDS + DICTIONARIES + QR_VECTORS + BOARD_MAP


def digest(path):
    with open(os.path.join(ROOT, path), "rb") as handle:
        return hashlib.sha256(handle.read()).hexdigest()


def text():
    return "".join("%s  %s\n" % (digest(path), path) for path in FILES)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--write", action="store_true")
    arguments = parser.parse_args()
    missing = [path for path in FILES if not os.path.isfile(os.path.join(ROOT, path))]
    if missing:
        sys.exit("generated_manifest.py: missing: " + ", ".join(missing))
    if arguments.write:
        with open(os.path.join(ROOT, MANIFEST), "w", encoding="ascii") as handle:
            handle.write(text())
        print("wrote " + MANIFEST)
        return 0
    try:
        with open(os.path.join(ROOT, MANIFEST), encoding="ascii") as handle:
            lines = handle.read().splitlines()
    except FileNotFoundError:
        sys.exit("generated_manifest.py: no %s (run it with --write)" % MANIFEST)
    recorded = {}
    for line in lines:
        value, path = line.split("  ", 1)
        recorded[path] = value
    differing = [path for path in FILES if recorded.get(path) != digest(path)]
    extra = sorted(set(recorded) - set(FILES))
    for path in differing:
        if path in BOARDS:
            how = "run scripts/boardsim/gen_board.py, then scripts/diagnosis/gen_dictionary.py"
        elif path in QR_VECTORS:
            how = "run scripts/qr/make_vectors.py"
        else:
            how = "run scripts/diagnosis/gen_dictionary.py"
        print("%s is not what its generator wrote: %s, then this script with --write" %
              (path, how))
    for path in extra:
        print("%s is in %s and not a generated file" % (path, MANIFEST))
    return 1 if differing or extra else 0


if __name__ == "__main__":
    sys.exit(main())
