#!/usr/bin/env python3
"""The versions CI installs, against the other places that state them.

.github/actions/arduino-setup/action.yml is the one place in CI that writes the Arduino
core's version and each library's; .github/requirements-ci.txt the one that writes the
Python packages', every workflow installing them with --require-hashes. platformio.ini (the libraries the PlatformIO build
fetches), M1TestHarness/config.h (the drivers of the other displays) and README.md (what
to install by hand) state them too; every version stated there has to be the one the
action installs, and no workflow may install a library on its own.

clang-format's version is the one scripts/check.sh compares against (rule 7). CI installs
it from requirements-ci.txt, and the generators format with the one
.github/requirements-ci.in pins (scripts/clang_format_tool.py); a script under scripts/
that writes a version of its own (a CLANG_FORMAT_VERSION constant), or names one in its
text, as make_vectors.py's docstring does, has to write the same.

The displays a build is made for are those config.h defines, less the one it says cannot
be built; build.yml's matrix of Arduino IDE legs, release.yml's loop that builds the images
and README.md's table of displays list the same ones, so that none is tested and never
published, or published and never tested. The 128x64 displays, which keep a frame buffer
on the heap and have no board map, are the same in config.h and in scripts/size_check.sh,
which gives them the smaller static RAM budget. A list that cannot be found is a finding.

Exit status 1 with a line per difference. Run by scripts/check.sh, rule 21; its tests are
scripts/test_check_pins.py.
"""

import glob
import os
import re
import sys

import clang_format_tool

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ACTION = ".github/actions/arduino-setup/action.yml"
CONFIG = "M1TestHarness/config.h"
BUILD = ".github/workflows/build.yml"
RELEASE = ".github/workflows/release.yml"
SIZE_CHECK = "scripts/size_check.sh"
REQUIREMENTS = ".github/requirements-ci.txt"
INSTALL = "pip install --require-hashes -r " + REQUIREMENTS
# A version of clang-format a script writes: a constant of its own, or one its text names
# after "clang-format" and a blank or "==". The value starts with a digit, so that this
# pattern, written here, is not one.
CLANG_FORMAT_COPY = re.compile(r'\bCLANG_FORMAT_VERSION\s*=\s*"([0-9][^"]*)"'
                               r"|\bclang-format(?:==| )([0-9]+(?:\.[0-9]+)+)")


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as handle:
        return handle.read()


def firmware_libraries(ini):
    """The libraries of [firmware]'s lib_deps, owner/name@version a line: what the PlatformIO
    build of the firmware fetches. The tool packages and the host tests' Unity are not
    libraries of the firmware."""
    section = re.search(r"^\[firmware\]\n(.*?)(?=^\[|\Z)", ini, re.M | re.S)
    block = re.search(r"^lib_deps =\n((?:[ \t]+.*\n)+)", section.group(1) if section else "", re.M)
    return re.findall(r"^\s*[\w-]+/([^@\n]+)@([0-9][0-9.]*)\s*$", block.group(1) if block else "",
                      re.M)


def readme_displays(readme):
    """The displays of README.md's table, each build option of its last column: written
    whole, HARNESS_DISPLAY_ST7789_320x240, or as the one before it with its last part
    replaced, ..._240x240. None where there is no such table or a short form follows
    nothing it can shorten."""
    table = re.search(r"^\| Display \| Size \| Build option \|\n\|[-| ]+\|\n((?:\|.*\|\n)+)",
                      readme, re.M)
    if not table:
        return None
    names = set()
    for row in table.group(1).splitlines():
        whole = None
        for name, short in re.findall(r"HARNESS_DISPLAY_(\w+)|\.\.\._(\w+)", row.split("|")[-2]):
            if name:
                whole = name
            elif whole and "_" in whole:
                name = whole.rsplit("_", 1)[0] + "_" + short
            else:
                return None
            names.add(name)
    return names


def display_lists(read):
    """Where the displays a build is made for, or the 128x64 ones, are not config.h's."""
    findings = []
    config = read(CONFIG)
    defined = set(re.findall(r"^#define HARNESS_DISPLAY_(\w+) [0-9]+$", config, re.M))
    unbuilt = set(re.findall(r"^//\s+HARNESS_DISPLAY_(\w+)\s+cannot be built", config, re.M))
    matrix = re.search(r"^ +matrix:\n +display:\n((?: +- \w+\n)+)", read(BUILD), re.M)
    loop = re.search(r"\bfor display in ((?:[^;\n]|\\\n)+); do", read(RELEASE))
    lists = [
        ("%s, less what cannot be built" % CONFIG, defined - unbuilt),
        ("%s, the matrix of the arduino-ide job" % BUILD,
         set(re.findall(r"- (\w+)", matrix.group(1))) if matrix else set()),
        ("%s, the loop that builds the images" % RELEASE,
         set(re.findall(r"\w+", loop.group(1))) if loop else set()),
        ("README.md, the table of displays", readme_displays(read("README.md")) or set()),
    ]
    oled_config = re.search(r"^#if (HARNESS_DISPLAY == HARNESS_DISPLAY_\w+(?: \|\| .*)?)\n"
                            r"#define HARNESS_BOARD_MAP 0$", config, re.M)
    oled_size = re.search(r"^ *(\w+(?: *\| *\w+)*)\) frame_buffer=\$OLED_FRAME_BUFFER",
                          read(SIZE_CHECK), re.M)
    oled = [
        ("%s, the displays without a board map" % CONFIG,
         set(re.findall(r"HARNESS_DISPLAY_(\w+)", oled_config.group(1))) if oled_config else set()),
        ("%s, the displays with a frame buffer" % SIZE_CHECK,
         set(re.findall(r"\w+", oled_size.group(1))) if oled_size else set()),
    ]
    for group in (lists, oled):
        reference = group[0][1]
        for where, names in group:
            if not names:
                findings.append("%s: not found (scripts/check_pins.py reads it as it is "
                                "written now)" % where)
                continue
            differences = []
            if reference and reference - names:
                differences.append("lacks " + ", ".join(sorted(reference - names)))
            if reference and names - reference:
                differences.append("has %s, which %s does not list" %
                                   (", ".join(sorted(names - reference)), CONFIG))
            if differences:
                findings.append("%s: %s" % (where, "; ".join(differences)))
    return findings


def clang_format_copies(wanted):
    """Where the pin the generators read, or a script under scripts/, states another
    clang-format than `wanted`, scripts/check.sh's."""
    findings = []
    pinned = clang_format_tool.version()
    if pinned != wanted:
        findings.append("%s: clang-format %s, scripts/check.sh compares against %s (the "
                        "generators format with it: scripts/clang_format_tool.py)"
                        % (clang_format_tool.REQUIREMENTS, pinned or "not pinned", wanted))
    for path in sorted(glob.glob(os.path.join(ROOT, "scripts", "**", "*.py"), recursive=True)):
        rel = os.path.relpath(path, ROOT).replace(os.sep, "/")
        for number, line in enumerate(read(rel).splitlines(), 1):
            for constant, named in CLANG_FORMAT_COPY.findall(line):
                if (constant or named) != wanted:
                    findings.append("%s:%d: clang-format %s, scripts/check.sh compares against "
                                    "%s" % (rel, number, constant or named, wanted))
    return findings


def check(read=read):
    """Every difference, a line each: `read` gives a file's text by its path from the
    repository's root (the tests plant differences through it)."""
    action = read(ACTION)
    pinned = dict(re.findall(r'^ *"([^"@]+)@([0-9][0-9.]*)"', action, re.M))
    core = re.search(r"arduino:avr@([0-9.]+)", action).group(1)
    findings = []

    def against(where, name, version):
        if name not in pinned:
            findings.append("%s: %s is not installed by %s" % (where, name, ACTION))
        elif pinned[name] != version:
            findings.append("%s: %s %s, CI installs %s" % (where, name, version, pinned[name]))

    for name, version in firmware_libraries(read("platformio.ini")):
        against("platformio.ini", name.strip(), version)
    for name, version in re.findall(r"^//\s+\d+\s+(.+?)\s{2,}([0-9]+\.[0-9]+\.[0-9]+)",
                                    read(CONFIG), re.M):
        against(CONFIG, name.strip(), version)
    readme = read("README.md")
    for name in pinned:
        for version in re.findall(re.escape(name) + r" ([0-9]+\.[0-9]+\.[0-9]+)", readme):
            against("README.md", name, version)
    board = re.search(r'"Arduino AVR Boards" ([0-9.]+)', readme)
    if board and board.group(1) != core:
        findings.append("README.md: Arduino AVR Boards %s, CI installs %s" % (board.group(1), core))
    requirements = read(REQUIREMENTS)
    clang_format = re.search(r'^clang_format_version="([^"]+)"', read("scripts/check.sh"), re.M)
    if clang_format and "clang-format==%s " % clang_format.group(1) not in requirements:
        findings.append("%s: not clang-format %s, which scripts/check.sh compares against" %
                        (REQUIREMENTS, clang_format.group(1)))
    if clang_format:
        findings.extend(clang_format_copies(clang_format.group(1)))
    else:
        findings.append('scripts/check.sh: no clang_format_version="..." to hold the other '
                        "versions of clang-format to")
    for source in (".github/requirements-ci.in",):
        for name, version in re.findall(r"^([A-Za-z0-9_.-]+)==([0-9][^\s;]*)", read(source), re.M):
            if "%s==%s " % (name, version) not in requirements:
                findings.append("%s: %s %s, not in %s: compile it again" %
                                (source, name, version, REQUIREMENTS))
    for workflow in sorted(glob.glob(os.path.join(ROOT, ".github", "workflows", "*.yml"))):
        path = os.path.relpath(workflow, ROOT)
        text = read(path)
        if "arduino-cli lib install" in text:
            findings.append("%s installs libraries itself: use %s" % (path, ACTION))
        for line in re.findall(r"^.*\bpip install\b.*$", text, re.M):
            if INSTALL not in line:
                findings.append("%s: %s - install from %s instead" %
                                (path, line.strip(), REQUIREMENTS))
    findings.extend(display_lists(read))
    return findings


def main():
    findings = check()
    for finding in findings:
        print(finding)
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
