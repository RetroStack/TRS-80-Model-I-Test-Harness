# PlatformIO pre-build script: tells the firmware which commit it was built from,
# and which commit of the TRS-80 Model I library.
#
# Writes <build dir>/generated/harness_build_id.h with
#
#   #define HARNESS_BUILD_ID "<git describe --always --dirty>"
#   #define HARNESS_LIBRARY_ID "<the library's commit>"
#
# each in its own #ifndef: a build that passes one of them with -D keeps it,
# and still takes the other from here.
#
# The library's commit is the one lib_deps pins (mega2560_ci), or that of the
# git checkout in lib_extra_dirs (mega2560), or "unknown": two commits of the
# library carry the same version number.
#
# and puts that folder on the include path. M1TestHarness/BuildId.h includes
# the header when it exists; the boot log and the About screen show the value.
# scripts/test_build_id.py runs this script and the header together.
#
# A header, not a -D flag: a flag is part of every compiler command line, so a
# new commit would rebuild every file and every library. The header is
# included by one file, and it is only rewritten when the value has changed.
#
# The Arduino IDE does not run this script. There the identifier is "dev" and
# the library's "unknown", unless the build passes -DHARNESS_BUILD_ID and
# -DHARNESS_LIBRARY_ID itself (the CI jobs do).

import os
import subprocess

Import("env")  # noqa: F821 - provided by PlatformIO


LIBRARY = "TRS-80-Model-I-Arduino-Library"


def clean(text):
    # The value becomes a C string and a line of the serial log.
    allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_"
    text = "".join(c for c in text if c in allowed)
    return text[:40] or "unknown"


def describe(folder, extra=()):
    try:
        out = subprocess.check_output(
            ["git", "describe", "--always", "--dirty"] + list(extra),
            cwd=folder,
            stderr=subprocess.DEVNULL,
        )
    except (OSError, subprocess.CalledProcessError):
        return "unknown"
    return clean(out.decode("ascii", "replace").strip())


def library_id():
    for dep in env.GetProjectOption("lib_deps", []):  # noqa: F821
        if LIBRARY in dep and "#" in dep:
            return clean(dep.split("#", 1)[1][:12])
    for extra in env.GetProjectOption("lib_extra_dirs", []):  # noqa: F821
        folder = os.path.join(os.path.expanduser(extra), LIBRARY)
        if os.path.isdir(os.path.join(folder, ".git")):
            # The commit alone, not a tag: tags are the library's version.
            return describe(folder, ["--abbrev=12", "--exclude=*"])
    return "unknown"


folder = os.path.join(env.subst("$BUILD_DIR"), "generated")  # noqa: F821
header = os.path.join(folder, "harness_build_id.h")
content = "".join(
    "#ifndef %s\n#define %s \"%s\"\n#endif\n" % (name, name, value)
    for name, value in (
        ("HARNESS_BUILD_ID", describe(env.subst("$PROJECT_DIR"))),  # noqa: F821
        ("HARNESS_LIBRARY_ID", library_id()),
    )
)

os.makedirs(folder, exist_ok=True)
previous = None
if os.path.exists(header):
    with open(header) as existing:
        previous = existing.read()
if previous != content:
    with open(header, "w") as out:
        out.write(content)

env.Append(CPPPATH=[folder])  # noqa: F821
