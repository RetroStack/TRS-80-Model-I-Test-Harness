#!/usr/bin/env python3
"""The versions CI installs, against the other places that state them.

.github/actions/arduino-setup/action.yml is the one place in CI that writes the Arduino
core's version, arduino-cli's and each library's; .github/requirements-ci.txt the one that
writes the Python packages', which .github/actions/python-setup installs with
--require-hashes, for the Python version the file is compiled for: no workflow or action
installs a package any other way.
platformio.ini (the libraries the PlatformIO build fetches, and the core its
framework-arduino-avr is, in a comment), M1TestHarness/config.h (the drivers of the other
displays), README.md (what to install by hand) and THIRD_PARTY_NOTICES.md (what a release
links) state them too; every version stated there has to be the one the action installs, a
workflow that names the core or arduino-cli has to name those, and no workflow may install
a library on its own. The notices, README.md and docs/README.md name the TRS-80 Model I
library's commit and version: the commit is platformio.ini's pin, the version one.
sim/build_simavr.sh names the tag of simavr's commit, and docs/simulated-bench.md the same.

clang-format's version is the one scripts/check.sh compares against (rule 7). CI installs
it from requirements-ci.txt, and the generators format with the one
.github/requirements-ci.in pins (scripts/clang_format_tool.py); a script under scripts/
that writes a version of its own (a CLANG_FORMAT_VERSION constant), or names one in its
text, as make_vectors.py's docstring does, has to write the same, and so does a document
(a tracked .md file but the changelog, and scripts/check.sh's comments) that names one.

The displays a build is made for are those config.h defines, less the one it says cannot
be built; build.yml's matrix of Arduino IDE legs, release.yml's loop that builds the images,
the table of files its release notes give and README.md's table of displays list the same
ones, so that none is tested and never published, published and never tested, or published
and not named to whoever picks a file. The 128x64 displays, which keep a frame buffer
on the heap and have no board map, are the same in config.h and in scripts/size_check.sh,
which gives them the smaller static RAM budget. A list that cannot be found is a finding.

Exit status 1 with a line per difference. Run by scripts/check.sh, rule 21; its tests are
scripts/test_check_pins.py.
"""

import glob
import os
import re
import subprocess
import sys

import clang_format_tool

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ACTION = ".github/actions/arduino-setup/action.yml"
CONFIG = "M1TestHarness/config.h"
BUILD = ".github/workflows/build.yml"
RELEASE = ".github/workflows/release.yml"
SIZE_CHECK = "scripts/size_check.sh"
NOTICES = "THIRD_PARTY_NOTICES.md"
LIBRARY = "TRS-80 Model I Arduino Library"
REQUIREMENTS = ".github/requirements-ci.txt"
INSTALL = "pip install --require-hashes -r " + REQUIREMENTS
PYTHON_SETUP = ".github/actions/python-setup/action.yml"
# A version of clang-format a script writes: a constant of its own, or one its text names
# after "clang-format" and a blank or "==". The value starts with a digit, so that this
# pattern, written here, is not one.
CLANG_FORMAT_COPY = re.compile(r'\bCLANG_FORMAT_VERSION\s*=\s*"([0-9][^"]*)"'
                               r"|\bclang-format(?:==| )([0-9]+(?:\.[0-9]+)+)")
# The same in a document, where a line may break between the name and the version.
CLANG_FORMAT_NAMED = re.compile(r"\bclang-format(?:==|\s+)([0-9]+(?:\.[0-9]+)+)")
# The versions of the core and of arduino-cli a workflow may write: what it installs, the
# folder it copies, the name of a copy, a sentence.
CORE_NAMED = re.compile(r"arduino:avr@([0-9][0-9.]*)|hardware/avr/([0-9][0-9.]*)"
                        r"|arduino-avr-core-([0-9][0-9.]*)")
CLI_NAMED = re.compile(r"\barduino-cli ([0-9]+\.[0-9]+\.[0-9]+)")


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
    release = read(RELEASE)
    loop = re.search(r"\bfor display in ((?:[^;\n]|\\\n)+); do", release)
    notes = re.findall(r"^ *\| `M1TestHarness-<tag>-(\w+)\.hex` \|", release, re.M)
    lists = [
        ("%s, less what cannot be built" % CONFIG, defined - unbuilt),
        ("%s, the matrix of the arduino-ide job" % BUILD,
         set(re.findall(r"- (\w+)", matrix.group(1))) if matrix else set()),
        ("%s, the loop that builds the images" % RELEASE,
         set(re.findall(r"\w+", loop.group(1))) if loop else set()),
        ("%s, the release notes' table of files" % RELEASE, set(notes)),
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


def tracked(pattern):
    """The repository's files that match a pathspec, from its root."""
    listed = subprocess.run(["git", "ls-files", "-z", "--", pattern], cwd=ROOT,
                            capture_output=True, text=True)
    return sorted(name for name in listed.stdout.split("\0") if name)


def clang_format_copies(wanted, read):
    """Where the pin the generators read, a script under scripts/ or a document states
    another clang-format than `wanted`, scripts/check.sh's."""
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
    documents = [path for path in tracked("*.md") if path != "CHANGELOG.md"]
    for path in documents + ["scripts/check.sh"]:
        text = read(path)
        for match in CLANG_FORMAT_NAMED.finditer(text):
            if match.group(1) != wanted:
                findings.append("%s:%d: clang-format %s, scripts/check.sh compares against %s" %
                                (path, text.count("\n", 0, match.start()) + 1, match.group(1),
                                 wanted))
    return findings


def library_named(read, commit):
    """Where THIRD_PARTY_NOTICES.md, README.md or docs/README.md name another commit of the
    TRS-80 Model I library than `commit`, platformio.ini's pin, or another version than the
    notices."""
    findings = []
    places = [
        (NOTICES, r"^\| " + LIBRARY +
         r" \| (?P<version>[0-9.]+), commit `(?P<commit>[0-9a-f]+)` \|"),
        ("README.md", r"at its tag `(?P<version>[0-9.]+)`, commit `(?P<commit>[0-9a-f]+)`"),
        ("docs/README.md", r"Commit `(?P<commit>[0-9a-f]+)`, (?P<version>[0-9.]+)\. Both build "
                           r"paths are pinned to it"),
    ]
    version = None
    for path, pattern in places:
        named = re.search(pattern, read(path), re.M)
        if not named:
            findings.append("%s: the library's commit and version not found (scripts/"
                            "check_pins.py reads them as they are written now)" % path)
            continue
        if len(named.group("commit")) < 7 or not commit.startswith(named.group("commit")) or (
                path == NOTICES and named.group("commit") != commit):
            findings.append("%s: library commit %s, platformio.ini pins %s" %
                            (path, named.group("commit"), commit))
        version = version or named.group("version")
        if named.group("version") != version:
            findings.append("%s: library %s, %s names %s" %
                            (path, named.group("version"), NOTICES, version))
    return findings


def notices(read, pinned, core):
    """Where THIRD_PARTY_NOTICES.md's table states another version of a library or of the
    core than CI installs, or has no row for a library CI installs."""
    findings = []
    rows = dict(re.findall(r"^\| ([^|]+?) \| ([^|]+?) \|", read(NOTICES), re.M))
    for name, version in sorted(pinned.items()):
        if name not in rows:
            findings.append("%s: no row for %s, which CI installs" % (NOTICES, name))
        elif rows[name] != version:
            findings.append("%s: %s %s, CI installs %s" % (NOTICES, name, rows[name], version))
    named = re.fullmatch(r"`arduino:avr` ([0-9.]+)", rows.get("Arduino AVR core", ""))
    if not named or named.group(1) != core:
        findings.append("%s: the Arduino AVR core %s, CI installs %s" %
                        (NOTICES, named.group(1) if named else "not found", core))
    return findings


def other_pins(read, core):
    """Where platformio.ini's comment on framework-arduino-avr, or the tag of simavr's
    commit, is out of step."""
    findings = []
    ini = read("platformio.ini")
    package = re.search(r"^\s+platformio/framework-arduino-avr@([0-9.]+)\s*$", ini, re.M)
    comment = re.search(r"^; framework-arduino-avr ([0-9.]+) is the Arduino AVR core ([0-9.]+),",
                        ini, re.M)
    if not package or not comment:
        findings.append("platformio.ini: the framework-arduino-avr pin, or the comment that "
                        "names its core, not found")
    elif comment.group(1) != package.group(1):
        findings.append("platformio.ini: the comment names framework-arduino-avr %s, "
                        "platform_packages pins %s" % (comment.group(1), package.group(1)))
    elif comment.group(2) != core:
        findings.append("platformio.ini: framework-arduino-avr %s is named the core %s, the "
                        "Arduino IDE build installs %s" %
                        (package.group(1), comment.group(2), core))
    tag = re.search(r'^SIMAVR_COMMIT="[0-9a-f]{40}" # (v[0-9.]+)$', read("sim/build_simavr.sh"),
                    re.M)
    named = re.search(r"\[simavr\]\(https://github\.com/buserror/simavr\) ([0-9.]+)",
                      read("docs/simulated-bench.md"))
    if not tag or not named:
        findings.append("sim/build_simavr.sh or docs/simulated-bench.md: simavr's tag not found")
    elif tag.group(1) != "v" + named.group(1):
        findings.append("docs/simulated-bench.md: simavr %s, sim/build_simavr.sh pins %s" %
                        (named.group(1), tag.group(1)))
    return findings


def check(read=read):
    """Every difference, a line each: `read` gives a file's text by its path from the
    repository's root (the tests plant differences through it)."""
    action = read(ACTION)
    pinned = dict(re.findall(r'^ *"([^"@]+)@([0-9][0-9.]*)"', action, re.M))
    core = re.search(r"arduino:avr@([0-9.]+)", action).group(1)
    cli = re.search(r"setup-arduino-cli@.*\n +with:\n +version: ([0-9.]+)", action).group(1)
    commit = re.search(r"TRS-80-Model-I-Arduino-Library\.git#([0-9a-f]{40})",
                       read("platformio.ini")).group(1)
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
        findings.extend(clang_format_copies(clang_format.group(1), read))
    else:
        findings.append('scripts/check.sh: no clang_format_version="..." to hold the other '
                        "versions of clang-format to")
    for source in (".github/requirements-ci.in",):
        for name, version in re.findall(r"^([A-Za-z0-9_.-]+)==([0-9][^\s;]*)", read(source), re.M):
            if "%s==%s " % (name, version) not in requirements:
                findings.append("%s: %s %s, not in %s: compile it again" %
                                (source, name, version, REQUIREMENTS))
    python = re.search(r'^ +python-version: "([0-9.]+)"$', read(PYTHON_SETUP), re.M)
    compiled = re.search(r"--python-version ([0-9.]+) ", requirements)
    if not python or not compiled:
        findings.append("%s or %s: the Python version not found (scripts/check_pins.py reads "
                        "it as it is written now)" % (PYTHON_SETUP, REQUIREMENTS))
    elif python.group(1) != compiled.group(1):
        findings.append("%s: Python %s, %s is compiled for %s: compile it again" %
                        (PYTHON_SETUP, python.group(1), REQUIREMENTS, compiled.group(1)))
    workflows = [os.path.relpath(path, ROOT) for path in
                 sorted(glob.glob(os.path.join(ROOT, ".github", "workflows", "*.yml")))]
    actions = [os.path.relpath(path, ROOT) for path in
               sorted(glob.glob(os.path.join(ROOT, ".github", "actions", "*", "action.yml")))]
    for path in workflows:
        text = read(path)
        if "arduino-cli lib install" in text:
            findings.append("%s installs libraries itself: use %s" % (path, ACTION))
        for named in CORE_NAMED.finditer(text):
            version = next(group for group in named.groups() if group)
            if version != core:
                findings.append("%s: the AVR core %s, CI installs %s" % (path, version, core))
        for version in CLI_NAMED.findall(text):
            if version != cli:
                findings.append("%s: arduino-cli %s, CI installs %s" % (path, version, cli))
    for path in workflows + actions:
        for line in re.findall(r"^.*\bpip install\b.*$", read(path), re.M):
            if INSTALL not in line:
                findings.append("%s: %s - install from %s instead" %
                                (path, line.strip(), REQUIREMENTS))
    findings.extend(notices(read, pinned, core))
    findings.extend(library_named(read, commit))
    findings.extend(other_pins(read, core))
    findings.extend(display_lists(read))
    return findings


def main():
    findings = check()
    for finding in findings:
        print(finding)
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
