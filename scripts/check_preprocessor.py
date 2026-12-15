#!/usr/bin/env python3
"""The firmware's preprocessor lines against two binding rules.

  macros  docs/constraints.md, section 11: no constant is a macro in a screen's files. The
          Arduino IDE compiles every source under M1TestHarness/screens/ as one translation
          unit, where a #define stays defined for every screen after it. There a #define
          is the header's guard, or a macro that builds an initialiser list and is #undef'd
          after it in the same file (CassetteSongData.cpp's SONG_ENTRY).
  guards  docs/conventions.md, section 1.5: every header of M1TestHarness/ begins with
          #ifndef and #define of its guard, and its last line is "#endif  // <guard>". The
          guard is the file's name in upper case with "_" before each word, and "_H": a
          word begins at a capital that follows a lower-case letter or a digit, or at the
          last capital of a run that a lower-case letter follows - DRAMMenu.h is
          DRAM_MENU_H, Rs232Check.h RS232_CHECK_H, memory_map.h MEMORY_MAP_H. config.h's is
          HARNESS_CONFIG_H.

A directive is read in code only: one shown in a comment is not one.

Run: python3 -B scripts/check_preprocessor.py macros|guards   (scripts/check.sh, rules 27
and 28; its tests are scripts/test_check_preprocessor.py, rule 13). Exit status 1 with
path:line and what was found, one line each; 2 for another argument.
"""

import glob
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_log  # noqa: E402  its reader, and the comments it blanks

ROOT = check_log.ROOT
DIRECTIVE = re.compile(r"^[ \t]*#[ \t]*(\w+)[ \t]*(.*?)[ \t]*$", re.MULTILINE)
# Where "_" goes in a file's name: before each word but the first.
WORD_START = re.compile(r"(?<=[a-z0-9])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])")
GUARDS = {"config.h": "HARNESS_CONFIG_H"}  # named in conventions 1.5


def directives(text):
    """(line, directive, what follows it) of each preprocessor line of a source."""
    code = check_log.without_comments(text)
    return [(code.count("\n", 0, found.start()) + 1, found.group(1), found.group(2))
            for found in DIRECTIVE.finditer(code)]


def guard_of(path):
    """The guard conventions 1.5 give a header."""
    name = os.path.basename(path)
    return GUARDS.get(name) or WORD_START.sub("_", os.path.splitext(name)[0]).upper() + "_H"


def guard_findings(rel, text):
    """What is wrong with a header's guard, in words; nothing when it is right."""
    guard = guard_of(rel)
    found = directives(text)
    if len(found) < 3 or found[0][1:] != ("ifndef", guard) or found[1][1:] != ("define", guard):
        return ["%s:%d: does not begin with #ifndef %s and #define %s"
                % (rel, found[0][0] if found else 1, guard, guard)]
    lines = text.rstrip().split("\n")
    if lines[-1] != "#endif  // " + guard:
        return ['%s:%d: its last line is not "#endif  // %s"' % (rel, len(lines), guard)]
    return []


def macro_findings(rel, text):
    """Each #define of a screen's file that is neither its guard nor #undef'd after it."""
    found = directives(text)
    out = []
    for index, (line, directive, rest) in enumerate(found):
        if directive != "define":
            continue
        name = re.match(r"\w*", rest).group(0)
        guard = guard_of(rel)
        if rel.endswith(".h") and index == 1 and found[0][1:] == ("ifndef", guard) == (
                "ifndef", rest):
            continue
        if ("undef", name) in [entry[1:] for entry in found[index + 1:]]:
            continue
        out.append("%s:%d: #define %s stays defined for every screen after this file: a "
                   "constant is constexpr, an initialiser's macro is #undef'd" % (rel, line, name))
    return out


def sources(folder, endings):
    """The files of a folder of the repository and the folders in it, from its root."""
    paths = glob.glob(os.path.join(ROOT, folder, "**", "*"), recursive=True)
    return sorted(os.path.relpath(path, ROOT).replace(os.sep, "/") for path in paths
                  if path.endswith(endings))


def main(argv):
    if len(argv) != 2 or argv[1] not in ("macros", "guards"):
        print("usage: check_preprocessor.py macros|guards")
        return 2
    if argv[1] == "macros":
        files, check = sources("M1TestHarness/screens", (".h", ".cpp")), macro_findings
    else:
        files, check = sources("M1TestHarness", (".h",)), guard_findings
    if not files:
        print("no source found under M1TestHarness/: check_preprocessor.py reads none")
        return 1
    found = [finding for rel in files for finding in check(rel, check_log.read(rel))]
    for finding in found:
        print(finding)
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
