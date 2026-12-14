#!/usr/bin/env python3
"""build_id.py and M1TestHarness/BuildId.h together: python3 -B scripts/test_build_id.py

A PlatformIO build takes the firmware's commit and the library's from the header that
build_id.py writes; a build that passes one of them with -D keeps that one, and the other
still comes from the header. A build without the header - the Arduino IDE's, arduino-cli's -
takes what it is given, else "dev" and "unknown". Each case is run through the host's C++
preprocessor ($CXX, else c++) with -Werror, as globals.cpp would see it: a macro defined
twice fails.
"""

import os
import re
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
SKETCH = os.path.join(ROOT, "M1TestHarness")
LIBRARY = "https://github.com/RetroStack/TRS-80-Model-I-Arduino-Library.git"
PIN = "0123456789abcdef0123456789abcdef01234567"


class Env:
    """What build_id.py asks of PlatformIO's construction environment."""

    def __init__(self, build_dir):
        self.build_dir = build_dir
        self.cpppath = []

    def GetProjectOption(self, name, default):  # noqa: N802 - PlatformIO's name
        return [LIBRARY + "#" + PIN] if name == "lib_deps" else default

    def subst(self, text):
        return {"$BUILD_DIR": self.build_dir, "$PROJECT_DIR": ROOT}[text]

    def Append(self, CPPPATH):  # noqa: N802, N803 - SCons's names
        self.cpppath.extend(CPPPATH)


def generate(build_dir):
    """Runs build_id.py as PlatformIO does: the folder it puts on the include path."""
    script = os.path.join(HERE, "build_id.py")
    with open(script, encoding="utf-8") as file:
        code = compile(file.read(), script, "exec")
    env = Env(build_dir)
    exec(code, {"Import": lambda name: None, "env": env, "__name__": "build_id"})
    return env.cpppath[0]


def ids(include, *defines):
    """HARNESS_BUILD_ID and HARNESS_LIBRARY_ID as globals.cpp sees them."""
    command = [os.environ.get("CXX", "c++"), "-E", "-P", "-x", "c++", "-Werror", "-I", SKETCH]
    command += ["-I", include] if include else []
    command += ["-D" + define for define in defines] + ["-"]
    source = '#include "BuildId.h"\nbuild=HARNESS_BUILD_ID\nlibrary=HARNESS_LIBRARY_ID\n'
    out = subprocess.run(command, input=source, capture_output=True, text=True)
    if out.returncode != 0:
        raise AssertionError("the preprocessor fails:\n" + out.stderr)
    values = dict(re.findall(r'^(build|library)="(.*)"$', out.stdout, re.M))
    return values.get("build"), values.get("library")


class TheIds(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.include = generate(self.temp.name)
        with open(os.path.join(self.include, "harness_build_id.h"), encoding="utf-8") as file:
            self.commit = re.search(r'#define HARNESS_BUILD_ID "(.*)"', file.read()).group(1)

    def tearDown(self):
        self.temp.cleanup()

    def test_both_come_from_the_header(self):
        self.assertEqual(ids(self.include), (self.commit, PIN[:12]))
        self.assertNotIn(self.commit, ("", "dev"))

    def test_a_build_id_given_keeps_the_library_id_of_the_header(self):
        self.assertEqual(ids(self.include, 'HARNESS_BUILD_ID="given"'), ("given", PIN[:12]))

    def test_a_library_id_given_is_kept_and_not_defined_again(self):
        self.assertEqual(ids(self.include, 'HARNESS_LIBRARY_ID="given"'), (self.commit, "given"))

    def test_both_given(self):
        both = ('HARNESS_BUILD_ID="one"', 'HARNESS_LIBRARY_ID="two"')
        self.assertEqual(ids(self.include, *both), ("one", "two"))

    def test_without_the_header(self):
        self.assertEqual(ids(None), ("dev", "unknown"))
        both = ('HARNESS_BUILD_ID="one"', 'HARNESS_LIBRARY_ID="two"')
        self.assertEqual(ids(None, *both), ("one", "two"))


if __name__ == "__main__":
    unittest.main()
