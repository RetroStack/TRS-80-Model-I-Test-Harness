# PlatformIO pre-build script: tells the firmware which commit it was built from.
#
# Writes <build dir>/generated/harness_build_id.h with
#
#   #define HARNESS_BUILD_ID "<git describe --always --dirty>"
#
# and puts that folder on the include path. M1TestHarness/globals.cpp includes
# the header when it exists; the boot log and the About screen show the value.
#
# A header, not a -D flag: a flag is part of every compiler command line, so a
# new commit would rebuild every file and every library. The header is
# included by one file, and it is only rewritten when the value has changed.
#
# The Arduino IDE does not run this script. There the identifier is "dev",
# unless the build passes -DHARNESS_BUILD_ID itself (the CI job does).

import os
import subprocess

Import("env")  # noqa: F821 - provided by PlatformIO


def describe(project_dir):
    try:
        out = subprocess.check_output(
            ["git", "describe", "--always", "--dirty"],
            cwd=project_dir,
            stderr=subprocess.DEVNULL,
        )
        text = out.decode("ascii", "replace").strip()
    except (OSError, subprocess.CalledProcessError):
        return "unknown"
    # The value becomes a C string and a line of the serial log.
    allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_"
    text = "".join(c for c in text if c in allowed)
    return text[:40] or "unknown"


folder = os.path.join(env.subst("$BUILD_DIR"), "generated")  # noqa: F821
header = os.path.join(folder, "harness_build_id.h")
content = '#define HARNESS_BUILD_ID "%s"\n' % describe(env.subst("$PROJECT_DIR"))  # noqa: F821

os.makedirs(folder, exist_ok=True)
previous = None
if os.path.exists(header):
    with open(header) as existing:
        previous = existing.read()
if previous != content:
    with open(header, "w") as out:
        out.write(content)

env.Append(CPPPATH=[folder])  # noqa: F821
