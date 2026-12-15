"""clang-format for the generators: the version CI installs, found once, and a text laid out
with it as a file of the repository.

scripts/boardsim/gen_board.py, scripts/boardmap/gen_board_map.py, scripts/texts/gen_texts.py
and scripts/qr/make_vectors.py format what they write with it, so that rule 7 of
scripts/check.sh finds the files formatted. The version is the one .github/requirements-ci.in
pins for CI; rule 21 (scripts/check_pins.py) holds it to the one scripts/check.sh compares
against. scripts/diagnosis/gen_dictionary.py has a copy of its own until the fault tables are
next written: it is one of their hashed sources.

A missing clang-format, or one of another version, ends the generator with one line that
says which is wanted and how to install it; nothing has been written by then.
"""

import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REQUIREMENTS = ".github/requirements-ci.in"


def version():
    """The clang-format version REQUIREMENTS pins, or None where it pins none."""
    try:
        with open(os.path.join(ROOT, REQUIREMENTS), encoding="utf-8") as handle:
            text = handle.read()
    except OSError:
        return None
    pinned = re.search(r"^clang-format==([0-9][0-9.]*)\s*$", text, re.M)
    return pinned.group(1) if pinned else None


def tool(who):
    """The clang-format to run - CLANG_FORMAT, else the one on PATH - once it has said it is
    the pinned version. Otherwise ends the program `who` (its name, for the message)."""
    wanted = version()
    if wanted is None:
        sys.exit("%s: %s pins no clang-format==<version>" % (who, REQUIREMENTS))
    path = os.environ.get("CLANG_FORMAT") or shutil.which("clang-format")
    found = ""
    if path:
        try:
            found = subprocess.run([path, "--version"], capture_output=True,
                                   text=True).stdout.strip()
        except OSError:
            found = ""
    if wanted not in found.split():
        sys.exit("%s: clang-format %s wanted (pip install clang-format==%s, or set "
                 "CLANG_FORMAT), found %s" % (who, wanted, wanted,
                                              found or path or "none"))
    return path


def format_text(text, assume_path, who):
    """`text` as clang-format lays out the file `assume_path` (from the repository's root)
    with the repository's .clang-format. Ends the program `who` where it cannot."""
    path = tool(who)
    result = subprocess.run([path, "--assume-filename=" + os.path.join(ROOT, assume_path)],
                            input=text, capture_output=True, text=True, cwd=ROOT)
    if result.returncode != 0:
        sys.exit("%s: clang-format failed: %s" % (who, result.stderr.strip()))
    return result.stdout
