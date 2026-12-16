#!/usr/bin/env python3
"""Tests of check_menus.py's footers and rows: python3 -B scripts/test_check_menus.py

Conventions 2.4 hold a footer to four hints, each of at most 8 characters with four, 10
with three and 13 with two. A footer written whole is held to the limit of its count; one
filled at run time to its array's size and each hint to 13; either to a fifth only where the
count goes through Notices::hintsShown(). The hints are read where they are written: in the
array, in what it is given at run time, and in what a function it names returns. And the
firmware's own footers pass.

Conventions 2.3 hold a row's label and its longest value to 16 characters, and 2.4 a cell
of the oscilloscope's bar to 11: the firmware's rows and cells pass, and a value, a label
or a cell made longer in its source fails.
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

    def test_a_fifth_written_whole_only_through_hintsshown(self):
        hints = ['Hint::back()', 'F("UP:Prev")', 'F("DN:Next")', 'F("RT:Dump")', 'F("SEL:+1KB")']
        shown = "setButtonItemsF(buttons, Notices::hintsShown(countOf(buttons), width, false));"
        self.assertEqual(findings(whole(*hints, call=shown)), [])
        found = findings(whole(*(hints[:4] + ['F("SEL:Jump1KB")']), call=shown))
        self.assertEqual(found, ['M1TestHarness/f.cpp:4: the hint "SEL:Jump1KB" is 11 characters, '
                                 'at most 8 with 5'])
        self.assertEqual(findings(whole(*(hints + ['F("LT:-1KB")']), call=shown)),
                         ["M1TestHarness/f.cpp:4: a footer of 6 hints, at most 5"])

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
        # Diagnosis's footer and the memory viewer's, which may hold a fifth.
        for name in ("diagnosis/DiagnosisConsole.cpp", "common/MemoryViewerConsole.cpp"):
            path = "M1TestHarness/screens/" + name
            self.assertIn("hintsShown(", texts[path])
            planted = dict(texts)
            planted[path] = texts[path].replace("Notices::hintsShown(", "(")
            self.assertTrue(any(name in problem
                                for problem in check_menus.footer_problems(planted)), name)


def planted(path, old, new):
    """A reader of the firmware's sources with one text of one file changed."""
    def read(name):
        text = check_menus.source(name)
        if name == path:
            if old not in text:
                raise AssertionError("%s has no %s to plant in" % (path, old))
            text = text.replace(old, new)
        return text
    return read


class RowsAndCells(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.menus = check_menus.read_table(check_menus.TABLE)

    def problems(self, path, old, new):
        return check_menus.value_problems(self.menus, planted(path, old, new))

    def test_the_firmwares_rows_and_cells_fit(self):
        self.assertEqual(check_menus.value_problems(self.menus), [])

    def test_signal_gens_rows_and_options_are_read(self):
        settings, instead = check_menus.signal_settings()
        labels = [label for _, label, _, _ in settings]
        self.assertEqual(labels[:6], ["TEST*", "Walk all", "Addr", "Addr Step", "Data",
                                      "Data Step"])
        self.assertEqual(labels[-2:], ["WAIT*", "INT*"])
        self.assertIn("TEST*?", instead)
        self.assertIn("Again?", instead)
        self.assertNotIn("RT:Again?", instead)  # Hint::again(), not the row's
        asks = {setting for setting, _, _, asks in settings if asks}
        self.assertEqual(asks, {"RAS", "CAS", "MUX", "WR", "OUT", "RD", "IN", "DATA"})

    def test_a_longer_unavailable_value_fails(self):
        found = self.problems(check_menus.SIGNAL_MENU, 'F("TEST*?")', 'F("needs TEST*")')
        self.assertIn("menu Signal Gen: Addr Step and needs TEST* are 20 characters, more "
                      "than 16", found)
        self.assertEqual(len(found), 3)

    def test_a_longer_label_fails(self):
        found = self.problems(check_menus.SIGNALS, 'F("Data Step")', 'F("Data Step Size")')
        self.assertEqual(len(found), 1)
        self.assertRegex(found[0], r"^menu Signal Gen: Data Step Size and \S+ are 20 "
                                   r"characters, more than 16$")

    def test_a_longer_shared_value_fails_in_each_menu(self):
        found = self.problems("M1TestHarness/BusRefusal.cpp", 'F("No bus")', 'F("No bus now")')
        self.assertIn("menu Advanced: Signal Gen and No bus now are 20 characters, more than "
                      "16", found)
        self.assertIn("menu Video: Char Gen and No bus now are 18 characters, more than 16",
                      found)

    def test_a_cell_too_long_for_the_bar_fails(self):
        found = self.problems(check_menus.SCOPE, 'name = F("Walk");', 'name = F("Walk all");')
        self.assertEqual(found, ['the oscilloscope\'s bar: the cell "Walk all Off" is 12 '
                                 'characters, more than 11'])

    def test_a_source_without_what_is_read_is_named(self):
        with self.assertRaises(ValueError):
            self.problems("M1TestHarness/screens/cassette/CassetteSongData.cpp", "SONG_ENTRY(",
                          "SONG(")


class Titles(unittest.TestCase):
    """A title set with setTitleF(), or put in its place while a run holds the bus with
    cueInTitle() - its second argument - is held to 13 characters, a text in the call or one
    a function it names returns."""

    def problems(self, source):
        texts = {"M1TestHarness/t.cpp": check_log.without_comments(source),
                 "M1TestHarness/Texts.cpp": HINTS}
        return [p for p in check_menus.title_problems(texts) if p.startswith("M1Test")]

    def test_a_cue_of_up_to_13_passes(self):
        self.assertEqual(self.problems('cueInTitle(*this, F("Hold M:Stop"));\n'
                                       'cueInTitle(*this, Hint::back());\n'), [])

    def test_a_longer_cue_fails_as_a_longer_title_does(self):
        self.assertEqual(self.problems('setTitleF(F("Hold MENU: stop"));\n'
                                       'cueInTitle(*this, F("Hold MENU: stop"));\n'),
                         ['M1TestHarness/t.cpp:1: the title "Hold MENU: stop" is 15 '
                          'characters, at most 13',
                          'M1TestHarness/t.cpp:2: the title "Hold MENU: stop" is 15 '
                          'characters, at most 13'])


if __name__ == "__main__":
    unittest.main()
