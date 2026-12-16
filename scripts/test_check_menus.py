#!/usr/bin/env python3
"""Tests of check_menus.py's footers: python3 -B scripts/test_check_menus.py

Conventions 2.4 hold a footer to four hints, each of at most 8 characters with four, 10
with three and 13 with two. A footer written whole is held to the limit of its count; one
filled at run time to its array's size and each hint to 13, and to a fifth only where the
count goes through Notices::hintsShown(). The hints are read where they are written: in the
array, in what it is given at run time, and in what a function it names returns. And the
firmware's own footers pass.
"""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_log  # noqa: E402
import check_menus  # noqa: E402

HINTS = """
namespace Hint {

const __FlashStringHelper* back() {
  return F("M:Back");
}

}  // namespace Hint
"""


def findings(source):
    """The footer findings on one planted file, beside a Hint::back()."""
    texts = {"M1TestHarness/f.cpp": check_log.without_comments(source),
             "M1TestHarness/Texts.cpp": HINTS}
    return check_menus.footer_problems(texts)


def whole(*hints, call="setButtonItemsF(buttons, countOf(buttons));"):
    """A function that shows a footer written whole."""
    return ("\nvoid A::f() {\n  const __FlashStringHelper* buttons[] = {%s};\n  %s\n}\n"
            % (", ".join(hints), call))


def filled(size, hints, count="count"):
    """A function that fills a footer of `size` at run time, shown with `count`."""
    lines = "".join("  if (x) {\n    buttons[n++] = %s;\n  }\n" % hint for hint in hints)
    return ("\nvoid A::f() {\n  const __FlashStringHelper* buttons[%d] = {Hint::back()};\n"
            "  uint8_t n = 1;\n%s  showHints(*this, buttons, %s);\n}\n" % (size, lines, count))


class Whole(unittest.TestCase):
    def test_each_count_has_its_limit(self):
        self.assertEqual(findings(whole('F("M:Back")', 'F("UP:Prev")', 'F("DN:Next")',
                                        'F("RT:Dump")')), [])
        self.assertEqual(findings(whole('F("M:Back")', 'F("UP/DN:Page")', 'F("RT:Again?")')),
                         [])
        self.assertEqual(findings(whole('F("M:Main menu")', 'F("Any:Start")')), [])

    def test_a_hint_too_long_for_its_count_fails_where_it_is_shown(self):
        found = findings(whole('Hint::back()', 'F("UP:Prev")', 'F("DN:Next")', 'F("RT:Again?")'))
        self.assertEqual(found, ['M1TestHarness/f.cpp:4: the hint "RT:Again?" is 9 characters, '
                                 'at most 8 with 4'])
        found = findings(whole('Hint::back()', 'F("UP/DN:Change")', 'F("SEL:OK")'))
        self.assertEqual(found, ['M1TestHarness/f.cpp:4: the hint "UP/DN:Change" is 12 '
                                 'characters, at most 10 with 3'])
        self.assertEqual(len(findings(whole('Hint::back()', 'F("RT:Fourteen 14")'))), 1)

    def test_a_hint_a_function_returns_is_read(self):
        self.assertEqual(findings(whole('Hint::back()', 'F("UP:Prev")', 'F("DN:Next")',
                                        'F("RT:Dump")')), [])
        source = whole('Hint::back()', 'longHint()', 'F("DN:Next")', 'F("RT:Dump")') + (
            '\nconst __FlashStringHelper* longHint() {\n  return F("UP:Previous");\n}\n')
        self.assertEqual(len(findings(source)), 1)

    def test_five_written_whole_fail(self):
        found = findings(whole(*['F("M:%d")' % i for i in range(5)]))
        self.assertEqual(found, ["M1TestHarness/f.cpp:4: a footer of 5 hints, at most 4"])

    def test_a_footer_shown_with_showhints_is_read_too(self):
        found = findings(whole('Hint::back()', 'F("RT:Summary of it")',
                               call="showHints(*this, buttons, countOf(buttons));"))
        self.assertEqual(found, ['M1TestHarness/f.cpp:4: the hint "RT:Summary of it" is 16 '
                                 'characters, at most 13 with 2'])


class FilledAtRunTime(unittest.TestCase):
    def test_four_hints_of_up_to_13_pass(self):
        self.assertEqual(findings(filled(4, ['F("LT:Clear")', 'F("RT:Again?")',
                                             'F("SEL:Thirteen")'])), [])

    def test_a_hint_longer_than_13_fails(self):
        self.assertEqual(findings(filled(4, ['F("SEL:Thirteen!")'])), [])
        self.assertEqual(findings(filled(4, ['F("SEL:Fourteen!!")'])),
                         ['M1TestHarness/f.cpp:8: the hint "SEL:Fourteen!!" is 14 characters, '
                          'at most 13'])

    def test_a_fifth_only_through_hintsshown(self):
        hints = ['F("LT:Clear")', 'F("RT:Next")', 'F("SEL:Swap")', 'F("DN:Parts")']
        self.assertEqual(len(findings(filled(5, hints))), 1)
        self.assertEqual(findings(filled(5, hints, "Notices::hintsShown(n, width, asking)")), [])
        self.assertEqual(len(findings(filled(6, hints + ['F("UP:Map")'],
                                             "Notices::hintsShown(n, width, asking)"))), 1)


class OneHint(unittest.TestCase):
    def test_one_hint_of_up_to_13(self):
        source = '\nvoid A::f() {\n  showOneHint(*this, x ? F("Any:Detect") : Hint::back());\n}\n'
        self.assertEqual(findings(source), [])
        source = '\nvoid A::f() {\n  showOneHint(*this, F("Any:Fourteen 1"));\n}\n'
        self.assertEqual(findings(source), ['M1TestHarness/f.cpp:3: the hint "Any:Fourteen 1" '
                                            'is 14 characters, at most 13'])


class TheFirmware(unittest.TestCase):
    def test_its_footers_keep_the_limits(self):
        self.assertEqual(check_menus.footer_problems(check_menus.firmware_texts()), [])

    def test_its_footers_are_read(self):
        texts = check_menus.firmware_texts()
        # Diagnosis's footer, which may hold a fifth, and the memory viewer's two.
        diagnosis = texts["M1TestHarness/screens/diagnosis/DiagnosisConsole.cpp"]
        self.assertIn("hintsShown(", diagnosis)
        planted = dict(texts)
        planted["M1TestHarness/screens/diagnosis/DiagnosisConsole.cpp"] = diagnosis.replace(
            "Notices::hintsShown(", "(")
        self.assertTrue(any("DiagnosisConsole.cpp" in problem
                            for problem in check_menus.footer_problems(planted)))


if __name__ == "__main__":
    unittest.main()
