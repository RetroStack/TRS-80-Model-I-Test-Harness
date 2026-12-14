#!/usr/bin/env python3
"""Tests of check_texts.py: python3 -B scripts/test_check_texts.py

The words come from the table of conventions 2.1 as it stands, and each one has to fail a
planted text that uses it, and only where it stands as a word: the library's identifiers,
a line's name with its "*" and the words the script leaves out pass. A sentence that ends
in "!" fails; "!=" does not. Comments and #include paths are not texts, adjacent literals
are one, and a finding names the file and the line. ALLOWED lets one text stand, and an
entry that lets nothing stand is a finding of its own.
"""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_log  # noqa: E402
import check_texts  # noqa: E402

WORDS = check_texts.table_words(check_log.read("docs/conventions.md"))


def findings(source, allowed=()):
    """Rule 26's findings on one planted file."""
    return check_texts.findings({"M1TestHarness/f.cpp": source}, WORDS, allowed)


def text(literal):
    """A line of source that prints the literal (as written there, escapes and all)."""
    return '  printLine(*this, TX("%s"));\n' % literal


class TheTable(unittest.TestCase):
    def test_its_words_are_read(self):
        words = dict(WORDS)
        for word in ("Model 1", "MODEL 1", "M1", "Testharness", "motherboard", "keyboard unit",
                     "expansion box", "own bus connector", "Dynamic RAM", "Video Memory",
                     "TEST", "Test signal", "/RD", "on/off", "Hi-Z", "Enabled", "Disabled"):
            self.assertIn(word, words)
        self.assertEqual(words["M1"], "TRS-80 Model I, Model I")

    def test_a_pair_is_two_words_and_a_word_of_two_rows_names_both(self):
        words = dict(WORDS)
        self.assertNotIn("Active/Inactive", words)
        self.assertEqual(words["Active"], 'HIGH, LOW, Float" or "On, Off')
        self.assertIn("Inactive", words)

    def test_the_words_left_out_are_not_read(self):
        words = dict(WORDS)
        for word in ("EI", "key", "button", "*", ">", ""):
            self.assertNotIn(word, words)

    def test_no_table_no_words(self):
        self.assertEqual(check_texts.table_words("## 2. Text on the display\n"), [])


class Words(unittest.TestCase):
    def test_each_word_fails_where_it_stands(self):
        for literal, word in (("Model 1 found.", "Model 1"), ("MODEL 1", "MODEL 1"),
                              ("M1 ready", "M1"), ("Testharness", "Testharness"),
                              ("Check the motherboard.", "motherboard"),
                              ("Drive TEST LOW", "TEST"), ("A line in Hi-Z", "Hi-Z"),
                              ("Joystick: Enabled", "Enabled"), ("RD* (/RD)", "/RD"),
                              ("Video Memory", "Video Memory"), ("Active", "Active")):
            found = findings("void f() {\n" + text(literal) + "}\n")
            self.assertEqual(len(found), 1, literal)
            self.assertTrue(found[0].startswith('M1TestHarness/f.cpp:2: "%s", where' % word),
                            found[0])

    def test_a_word_that_is_part_of_another_passes(self):
        for literal in ("Model1", "M1Shield", "M1_LIBRARY_REF", "TEST*", "TEST* held LOW",
                        "TESTMod", "Model I", "TRS-80 Model I", "1M1", "Hi-Zed"):
            self.assertEqual(findings(text(literal)), [], literal)

    def test_case_counts(self):
        for literal in ("model 1", "enabled", "test signal", "active"):
            self.assertEqual(findings(text(literal)), [], literal)

    def test_the_words_left_out_pass(self):
        # And the Help page's short form, whose 11 columns have no room for "INC." (C70).
        for literal in ("EI Check", "Press any key", "Press any button", "Reading ROM A...",
                        "Yel:you,INC", "M:Back", "Swap Z19 > Z18"):
            self.assertEqual(findings(text(literal)), [], literal)

    def test_the_text_is_read_as_the_compiler_reads_it(self):
        # Adjacent literals are one text; an escape before a word does not hide it.
        self.assertEqual(len(findings('  TX("Model "\n     "1 ready.");\n')), 1)
        self.assertEqual(len(findings(text("Ready.\\nModel 1"))), 1)
        self.assertEqual(len(findings(text("Said \\\"M1\\\" here"))), 1)

    def test_comments_and_include_paths_are_not_texts(self):
        self.assertEqual(findings('#include "./M1 Model 1.h"\n'
                                  '// Model 1, the motherboard\n'
                                  '/* M1 Hi-Z */\n'
                                  "  char c = '!';\n"), [])


class Endings(unittest.TestCase):
    def test_a_sentence_that_ends_in_an_exclamation_mark_fails(self):
        for literal in ("Done!", "Done! Next", "Done!\\n", "Saved !"):
            found = findings(text(literal))
            self.assertEqual(len(found), 1, literal)
            self.assertIn('a sentence ends in "!" (conventions 2.5)', found[0])

    def test_an_exclamation_mark_inside_a_word_passes(self):
        for literal in ("a != b", "!=", "Hey!You"):
            self.assertEqual(findings(text(literal)), [], literal)


class Allowed(unittest.TestCase):
    ENTRY = ("M1TestHarness/f.cpp", "!", "Oh! Susanna", "a title")

    def test_an_entry_lets_its_text_stand_and_no_other(self):
        source = text("Oh! Susanna") + text("Hooray!")
        found = findings(source, (self.ENTRY,))
        self.assertEqual(len(found), 1)
        self.assertIn('"Hooray!"', found[0])

    def test_an_entry_for_a_text_that_has_gone_is_a_finding(self):
        found = findings(text("Greensleeves"), (self.ENTRY,))
        self.assertEqual(len(found), 1)
        self.assertIn('lets "!" stand in "Oh! Susanna", and no text there has it now', found[0])

    def test_the_firmware_needs_each_of_its_entries(self):
        files = {}
        for path in check_log.sources():
            rel = os.path.relpath(path, check_log.ROOT).replace(os.sep, "/")
            files[rel] = check_log.read(rel)
        found = check_texts.findings(files, WORDS)
        self.assertFalse([f for f in found if "ALLOWED" in f], found)


class Generated(unittest.TestCase):
    def test_the_generated_files_are_not_read(self):
        skip = check_texts.generated()
        for path in ("M1TestHarness/PackedTexts.h", "M1TestHarness/PackedTexts.cpp",
                     "M1TestHarness/BoardMaps.h", "M1TestHarness/dictionaries/DictionaryValues.h"):
            self.assertIn(path, skip)
        self.assertNotIn("M1TestHarness/Texts.h", skip)


if __name__ == "__main__":
    unittest.main()
