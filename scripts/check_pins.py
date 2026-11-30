#!/usr/bin/env python3
"""The versions CI installs, against the other places that state them.

.github/actions/arduino-setup/action.yml is the one place in CI that writes the Arduino
core's version and each library's; .github/requirements-ci.txt the one that writes the
Python packages', every workflow installing them with --require-hashes. platformio.ini (the libraries the PlatformIO build
fetches), M1TestHarness/config.h (the drivers of the other displays) and README.md (what
to install by hand) state them too; every version stated there has to be the one the
action installs, and no workflow may install a library on its own.

Exit status 1 with a line per difference. Run by scripts/check.sh, rule 21.
"""

import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ACTION = ".github/actions/arduino-setup/action.yml"
REQUIREMENTS = ".github/requirements-ci.txt"
INSTALL = "pip install --require-hashes -r " + REQUIREMENTS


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


def main():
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
                                    read("M1TestHarness/config.h"), re.M):
        against("M1TestHarness/config.h", name.strip(), version)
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
    for finding in findings:
        print(finding)
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
