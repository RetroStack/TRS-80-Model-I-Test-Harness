#!/usr/bin/env python3
"""The files the generators write, and the generator files that no other hash covers, with
the sha256 of each: scripts/generated.sha256.

A generated file changes through its generator only. scripts/check.sh compares the manifest
with the files (rule 19), which needs neither the TRS80_M1_Info reference nor clang-format: a
hand edit of a dictionary, a board model or parts-coverage.md fails it, and so does a change to
gen_board.py or parts.py that was not followed by a run of it. Each difference names the
generator to run and every step after it.

The files are in four groups (GROUPS), one per generator:
    board models   scripts/boardsim/gen_board.py, from the netlists (TRS80_M1_INFO); the
                   boards are sources of the fault tables, so those follow
    fault tables   scripts/diagnosis/gen_dictionary.py, about an hour on all cores
    QR vectors     scripts/qr/make_vectors.py, with the encoders its docstring names
    board map      scripts/boardmap/gen_board_map.py, from the KiCad boards (TRS80_KICAD)
scripts/boardsim/gen_board.py --check and scripts/boardmap/gen_board_map.py --check run this
comparison as well, each failing on its own files' lines only.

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
SELF = "scripts/generated_manifest.py"


class Group:
    """Files one generator writes - and the generator, with what else it reads, where no
    other hash covers them - and what to run when one of them differs."""

    def __init__(self, name, generator, needs, then, inputs, outputs, by_hand=""):
        self.name = name
        self.generator = generator
        self.needs = needs  # what the generator needs, in brackets after it
        self.then = then  # the generators that have to run after it
        self.inputs = inputs  # the generator and its own modules
        self.outputs = outputs  # what it writes
        self.by_hand = by_hand  # the way back from a hand edit, where running it is long

    def advice(self, path):
        steps = ["run %s%s" % (self.generator, " (%s)" % self.needs if self.needs else "")]
        steps += ["then " + step for step in self.then]
        steps.append("then %s --write" % SELF)
        if path in self.inputs:
            return "%s has changed since %s last wrote the %s: %s" % (
                path, "it" if path == self.generator else self.generator, self.name,
                ", ".join(steps))
        return "%s is not what %s writes now: %s%s" % (
            path, self.generator, self.by_hand, ", ".join(steps))


GROUPS = [
    # What scripts/boardsim/gen_board.py writes, and the files it is made of: the
    # dictionaries' own sources hash covers the boards, which their tools include, and not
    # the generator.
    Group("board models", "scripts/boardsim/gen_board.py", "TRS80_M1_INFO",
          ["scripts/diagnosis/gen_dictionary.py"],
          ["scripts/boardsim/gen_board.py",
           "scripts/boardsim/parts.py"],
          ["test/support/boardsim/boards/BoardAlps.h",
           "test/support/boardsim/boards/BoardEi.h",
           "test/support/boardsim/boards/BoardJap20.h",
           "test/support/boardsim/boards/BoardKbAdapter.h",
           "test/support/boardsim/boards/BoardRevA.h",
           "test/support/boardsim/boards/BoardRevD.h",
           "test/support/boardsim/boards/BoardRevE.h",
           "test/support/boardsim/boards/BoardRevG.h"]),
    # What scripts/diagnosis/gen_dictionary.py writes. Its sources are hashed into these
    # files themselves (gen_dictionary.py --check); this covers their bodies.
    Group("fault tables", "scripts/diagnosis/gen_dictionary.py", "", [], [],
          ["M1TestHarness/dictionaries/DictionaryEi.h",
           "M1TestHarness/dictionaries/DictionaryRevDE.h",
           "M1TestHarness/dictionaries/DictionaryRevG.h",
           "M1TestHarness/dictionaries/DictionaryRevGEi.h",
           "M1TestHarness/dictionaries/DictionaryValues.h",
           "docs/reference/parts-coverage.md"],
          by_hand="git checkout it if it was edited by hand, or "),
    # What scripts/qr/make_vectors.py writes, and the script: the QR encoder's test symbols.
    Group("QR vectors", "scripts/qr/make_vectors.py", "the encoders its docstring names", [],
          ["scripts/qr/make_vectors.py"],
          ["test/test_qr_code/vectors.h"]),
    # What scripts/boardmap/gen_board_map.py writes from RetroStack's KiCad boards, and the
    # script: the board map's places (rule 22 compares it with the boards when TRS80_KICAD is
    # set).
    Group("board map", "scripts/boardmap/gen_board_map.py", "TRS80_KICAD", [],
          ["scripts/boardmap/gen_board_map.py"],
          ["M1TestHarness/BoardMaps.h"]),
]
# In the manifest's order: each group's generator files, then what it writes.
FILES = [path for group in GROUPS for path in group.inputs + group.outputs]


def group_of(path):
    return next(group for group in GROUPS if path in group.inputs + group.outputs)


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
        sys.exit("generated_manifest.py: missing: " + ", ".join(
            "%s (%s, %s)" % (path, group_of(path).name, group_of(path).generator)
            for path in missing))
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
    for number, line in enumerate(lines, 1):
        if "  " not in line:
            sys.exit("generated_manifest.py: %s line %d is not '<sha256>  <path>' (run it with "
                     "--write)" % (MANIFEST, number))
        value, path = line.split("  ", 1)
        recorded[path] = value
    differing = [path for path in FILES if recorded.get(path) != digest(path)]
    extra = sorted(set(recorded) - set(FILES))
    for path in differing:
        print(group_of(path).advice(path))
    for path in extra:
        print("%s is in %s and not a generated file: run %s --write" % (path, MANIFEST, SELF))
    return 1 if differing or extra else 0


if __name__ == "__main__":
    sys.exit(main())
