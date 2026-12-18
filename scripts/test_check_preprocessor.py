#!/usr/bin/env python3
"""Tests of check_preprocessor.py: python3 -B scripts/test_check_preprocessor.py

A header's guard is its file's name with "_" before each word, an acronym one word and a
number part of the word before it; a header passes with that guard first and its #endif
last, and fails with another name, the #define missing, a line before the guard or an
#endif without its comment. In a screen's files a constant #define fails and names its
file and line; the guard and a macro #undef'd after it pass. A directive in a comment is
not one.
"""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_preprocessor  # noqa: E402

HEADER = "M1TestHarness/screens/dram/DRAMMenu.h"


def guarded(body, guard="DRAM_MENU_H"):
    """A header with its guard around `body`."""
    return "#ifndef %s\n#define %s\n\n%s\n#endif  // %s\n" % (guard, guard, body, guard)


class TheGuardsName(unittest.TestCase):
    def test_each_word_of_the_file_name(self):
        for name, guard in (("BusScope.h", "BUS_SCOPE_H"), ("DRAMMenu.h", "DRAM_MENU_H"),
                            ("RAMTestSuiteConsole.h", "RAM_TEST_SUITE_CONSOLE_H"),
                            ("ROMDetectionConsole.h", "ROM_DETECTION_CONSOLE_H"),
                            ("DictionaryRevGEi.h", "DICTIONARY_REV_G_EI_H"),
                            ("DictionaryRevDE.h", "DICTIONARY_REV_DE_H"),
                            ("Rs232Check.h", "RS232_CHECK_H"), ("EdgePin39.h", "EDGE_PIN39_H"),
                            ("memory_map.h", "MEMORY_MAP_H"), ("config.h", "HARNESS_CONFIG_H")):
            self.assertEqual(check_preprocessor.guard_of("M1TestHarness/" + name), guard)


class Guards(unittest.TestCase):
    def test_the_guard_first_and_its_endif_last_pass(self):
        self.assertEqual(check_preprocessor.guard_findings(HEADER, guarded("int x;")), [])
        banner = "/*\n * DRAMMenu.h\n */\n\n// What it is.\n"
        self.assertEqual(check_preprocessor.guard_findings(HEADER, banner + guarded("")), [])

    def test_another_name_a_missing_define_or_a_line_before_it_fail(self):
        for text in (guarded("", "DRAMMENU_H"), "#ifndef DRAM_MENU_H\n\n#endif  // DRAM_MENU_H\n",
                     '#include "x.h"\n' + guarded(""),
                     "#ifndef DRAM_MENU_H\n#define DRAM_MENU_H 1\n#endif  // DRAM_MENU_H\n"):
            found = check_preprocessor.guard_findings(HEADER, text)
            self.assertEqual(len(found), 1, text)
            self.assertIn("does not begin with #ifndef DRAM_MENU_H and #define DRAM_MENU_H",
                          found[0])

    def test_an_endif_without_the_guard_s_comment_fails(self):
        for end in ("#endif\n", "#endif // DRAM_MENU_H\n", "#endif  // DRAM_MENU_H\nint y;\n"):
            text = "#ifndef DRAM_MENU_H\n#define DRAM_MENU_H\n" + end
            found = check_preprocessor.guard_findings(HEADER, text)
            self.assertEqual(len(found), 1, end)
            self.assertIn('its last line is not "#endif  // DRAM_MENU_H"', found[0])

    def test_a_guard_in_a_comment_is_none(self):
        text = "// #ifndef DRAM_MENU_H\n/* #define DRAM_MENU_H */\n#endif  // DRAM_MENU_H\n"
        self.assertEqual(len(check_preprocessor.guard_findings(HEADER, text)), 1)


class ScreenMacros(unittest.TestCase):
    def test_a_constant_fails_with_its_file_and_line(self):
        found = check_preprocessor.macro_findings(HEADER, guarded("#define ROWS 4"))
        self.assertEqual(len(found), 1)
        self.assertTrue(found[0].startswith(HEADER + ":4: #define ROWS stays defined"), found)

    def test_the_guard_and_an_undefd_initialiser_pass(self):
        text = "#define ENTRY(a) {a, 1}\nconst E e[] = {ENTRY(2)};\n#undef ENTRY\n"
        self.assertEqual(check_preprocessor.macro_findings(HEADER, guarded(text)), [])
        self.assertEqual(check_preprocessor.macro_findings("M1TestHarness/screens/a.cpp", text),
                         [])

    def test_an_undef_before_the_define_or_a_guard_in_a_cpp_does_not_count(self):
        text = "#undef ENTRY\n#define ENTRY(a) {a}\n"
        self.assertEqual(len(check_preprocessor.macro_findings(HEADER, guarded(text))), 1)
        cpp = "#ifndef A_H\n#define A_H\n"
        self.assertEqual(len(check_preprocessor.macro_findings("M1TestHarness/screens/a.cpp",
                                                               cpp)), 1)

    def test_a_define_in_a_comment_is_none(self):
        text = "// #define ROWS 4\n/*\n#define COLS 2\n*/\n"
        self.assertEqual(check_preprocessor.macro_findings(HEADER, guarded(text)), [])


if __name__ == "__main__":
    unittest.main()
