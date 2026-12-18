#!/usr/bin/env python3
"""Tests of check_pins.py: python3 -B scripts/test_check_pins.py

Rule 21 reads the repository's files as they are. Each test plants one difference in one of
them - a display left out of a list, a version or a commit written otherwise - and the rule
has to name it in that file, beside whatever it finds in the files as they are. A list it
cannot find is a finding of its own, so that a reworded file is not passed unread.
"""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_pins  # noqa: E402


def planted(path, old, new):
    """What rule 21 finds with `old` replaced by `new` in `path`, and not in the files as
    they are."""
    def read(name):
        text = check_pins.read(name)
        if name == path:
            if text.count(old) != 1:
                raise AssertionError("the plant %r is not once in %s" % (old, path))
            text = text.replace(old, new)
        return text
    return [line for line in check_pins.check(read) if line not in check_pins.check()]


class Plant(unittest.TestCase):
    def assertNamed(self, path, old, new, *words):
        found = planted(path, old, new)
        self.assertTrue(any(line.startswith(path) and all(word in line for word in words)
                            for line in found), "%s, planted %r: %s" % (path, new, found))


class Displays(Plant):
    def test_one_left_out_of_the_release(self):
        self.assertNamed(check_pins.RELEASE, " SH1106; do", "; do", "lacks SH1106")

    def test_one_only_in_the_matrix(self):
        self.assertNamed(check_pins.BUILD, "          - SH1106\n",
                         "          - SH1106\n          - ILI9488\n", "has ILI9488")

    def test_one_more_in_config_h(self):
        found = planted(check_pins.CONFIG, "#define HARNESS_DISPLAY_ILI9325 10\n",
                        "#define HARNESS_DISPLAY_ILI9325 10\n#define HARNESS_DISPLAY_ILI9488 11\n")
        for path in (check_pins.BUILD, check_pins.RELEASE, "README.md"):
            self.assertTrue(any(line.startswith(path) and "lacks ILI9488" in line
                                for line in found), found)

    def test_one_that_cannot_be_built_is_left_out(self):
        self.assertNamed(check_pins.BUILD, "          - SH1106\n",
                         "          - SH1106\n          - ILI9325\n", "has ILI9325")

    def test_one_left_out_of_the_readme(self):
        self.assertNamed("README.md", "`HARNESS_DISPLAY_SSD1306`, `HARNESS_DISPLAY_SH1106`",
                         "`HARNESS_DISPLAY_SH1106`", "lacks SSD1306")

    def test_a_short_form_in_the_readme(self):
        self.assertNamed("README.md", "`..._240x240`", "`..._240x480`",
                         "lacks ST7789_240x240", "has ST7789_240x480")

    def test_a_list_not_found(self):
        self.assertNamed(check_pins.BUILD, "        display:\n          - ST7796\n",
                         "        panel:\n          - ST7796\n", "not found")
        self.assertNamed(check_pins.RELEASE, "for display in", "for panel in", "not found")


class Oled(Plant):
    def test_size_check_without_one(self):
        self.assertNamed(check_pins.SIZE_CHECK, "SSD1306 | SH1106)", "SSD1306)", "lacks SH1106")

    def test_config_h_with_another(self):
        old = "HARNESS_DISPLAY == HARNESS_DISPLAY_SH1106\n#define HARNESS_BOARD_MAP 0\n"
        new = old.replace("\n", " || HARNESS_DISPLAY == HARNESS_DISPLAY_ST7735\n", 1)
        found = planted(check_pins.CONFIG, old, new)
        self.assertTrue(any(line.startswith(check_pins.SIZE_CHECK) and "lacks ST7735" in line
                            for line in found), found)


class Versions(Plant):
    def test_a_driver_in_config_h(self):
        self.assertNamed(check_pins.CONFIG, "Adafruit SSD1306                    2.5.18",
                         "Adafruit SSD1306                    2.5.17", "2.5.17", "2.5.18")

    def test_a_library_in_platformio_ini(self):
        self.assertNamed("platformio.ini", "adafruit/Adafruit BusIO@1.17.4",
                         "adafruit/Adafruit BusIO@1.17.3", "1.17.3", "1.17.4")


if __name__ == "__main__":
    unittest.main()
