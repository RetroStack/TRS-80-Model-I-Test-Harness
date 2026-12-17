#!/usr/bin/env python3
"""The sources of the fault tables against what their tools include: scripts/check.sh, rule 30.

gen_dictionary.py hashes the files of its SOURCES into the tables, and rule 11 fails when one
of them has changed since. A file that the two tools it builds - faults.cpp and verify.cpp -
include, and SOURCES does not list, could change without anything noticing: the tables would
be stale, and rule 11 would pass. This lists the tools' includes as the compiler finds them
(-MM, with the command gen_dictionary.py builds the tools with) and names each one SOURCES
does not list, and each C++ file of SOURCES that neither tool includes. The tables themselves
are not sources: verify.cpp reads them.

The comparison is made once more with a header of SOURCES taken out of the list, and has to
name it: a comparison that cannot fail is noticed.

Run: python3 -B scripts/diagnosis/check_sources.py. Exit status 1 with a line for each
finding; 2 when a tool does not compile.
"""

import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_dictionary  # noqa: E402

TOOLS = ("faults", "verify")  # what gen_dictionary.py builds
# What gen_dictionary.py writes, which verify.cpp includes.
OUTPUTS = set([machine["header"] for machine in gen_dictionary.MACHINES] +
              [gen_dictionary.VALUES_HEADER])


def included():
    """Every file the tools are compiled from, relative to the repository."""
    files = set()
    for name in TOOLS:
        command = gen_dictionary.compile_command(name, "-MM")
        result = subprocess.run(command, cwd=gen_dictionary.ROOT, capture_output=True,
                                text=True)
        if result.returncode != 0:
            print("check_sources.py: %s does not compile:\n%s" % (command[-1], result.stderr))
            sys.exit(2)
        # One make rule: "faults.o: <the source> <each header> \", over several lines.
        rule = result.stdout.replace("\\\n", " ")
        files.update(os.path.normpath(path) for path in rule.split(":", 1)[1].split())
    return files


def findings(sources, files):
    """A line for each file the tools include that `sources` does not list, and for each C++
    file of `sources` that neither tool includes."""
    listed = set(sources)
    lines = ["%s: the tools include it, and SOURCES does not list it" % path
             for path in sorted(files - listed - OUTPUTS)]
    lines += ["%s: in SOURCES, and neither tool includes it" % path
              for path in sorted(listed - files) if path.endswith((".h", ".cpp"))]
    return lines


def main():
    files = included()
    found = findings(gen_dictionary.SOURCES, files)
    planted = sorted(path for path in gen_dictionary.SOURCES
                     if path.endswith(".h") and path in files)[-1]
    without = [path for path in gen_dictionary.SOURCES if path != planted]
    if not any(line.startswith(planted + ":") for line in findings(without, files)):
        found.append("%s taken out of SOURCES is not noticed: the comparison checks nothing"
                     % planted)
    for line in found:
        print(line)
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
