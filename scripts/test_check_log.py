#!/usr/bin/env python3
"""Tests of check_log.py: python3 -B scripts/test_check_log.py

Each log line the firmware writes has to reach rule 20 whatever form its format takes - a
literal, an arm of a choice, a name given its text in the function, the format a function
of the firmware's own hands on, the ledger's lines, the takeover's - and each rule has to
fail on a line that breaks it: a tag not in the table, a RESULT without a verdict, a
verdict at another level, a line over 100 characters, a packed text among printf's
arguments, a format whose text cannot be found. The sources here are planted, a few lines each, as the firmware
writes them. And a scenario's step that expects, counts or refuses a text no format prints
is a finding, but for a text composed at run time.
"""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_log  # noqa: E402

TAGS = {"Diag", "Detect", "Ledger", "Keyboard", "Target", "EI Writes", "Cassette", "DRAM"}


def findings(*sources):
    """Rule 20's findings on files of the given texts, one file each."""
    files = dict(("M1TestHarness/f%d.cpp" % n, text) for n, text in enumerate(sources))
    return check_log.source_findings(files, TAGS)[0]


def function(body):
    return "void Screen::run() {\n%s\n}\n" % body


class EveryFormIsRead(unittest.TestCase):
    def assertFound(self, text, found):
        self.assertTrue(any(text in finding for finding in found), "%s not in %s" % (text, found))

    def test_a_clean_source_has_no_finding(self):
        self.assertEqual(findings(function(
            '  logInfo(TX("Diag: RESULT PASS stuck=%u"), stuck);\n'
            '  Globals.logger.warnF(F("Detect: gap %04X"), at);')), [])

    def test_a_tag_misspelt_in_either_arm_of_a_choice(self):
        for arms in ('F("Dag: x") : F("Diag: y")', 'F("Diag: x") : F("Dag: y")'):
            found = findings(function("  Globals.logger.errF(held ? %s, n);" % arms))
            self.assertFound("tag Dag is not in conventions 3.1", found)

    def test_a_tag_misspelt_in_a_format_given_to_a_name(self):
        found = findings(function(
            '  const __FlashStringHelper* format = F("Dag: RESULT %S inconclusive=%u");\n'
            "  logByOutcome(overall, format, Text::outcomeWord(overall), count);"))
        self.assertFound("f0.cpp:3: tag Dag is not in conventions 3.1", found)

    def test_a_name_is_read_from_its_own_function_only(self):
        # The same name in the function before: its text is not this call's, or the
        # error below would write a PASS.
        found = findings(
            function('  const __FlashStringHelper* format = F("Diag: RESULT PASS");\n'
                     "  Globals.logger.infoF(format);") +
            "void Screen::other() {\n"
            '  const __FlashStringHelper* format = F("Diag: stuck=%u");\n'
            "  Globals.logger.errF(format, stuck);\n"
            "}\n")
        self.assertEqual(found, [])

    def test_the_last_declaration_of_a_name_is_the_one_logged(self):
        found = findings(function(
            "  if (asked) {\n"
            '    const __FlashStringHelper* format = F("Detect: ROM %S");\n'
            "    logByOutcome(TestOutcome::PASS, format, rom);\n"
            "  }\n"
            '  const __FlashStringHelper* format = F("Detect: RESULT FAIL x=%u");\n'
            "  logErr(TX(\"Detect: other\"));\n"
            "  Globals.logger.errF(format, x);"))
        self.assertEqual(found, [])

    def test_a_format_whose_text_cannot_be_found(self):
        found = findings(function("  Globals.logger.infoF(Text::lineOf(n));"))
        self.assertFound("f0.cpp:2: infoF(): the format Text::lineOf(n) has no text here", found)
        found = findings(function("  Globals.logger.infoF(format, n);"))
        self.assertFound("infoF(): the format format has no text here", found)

    def test_a_tag_misspelt_in_logByOutcome(self):
        found = findings(function('  logByOutcome(outcome, TX("Dag: x=%u"), x);'))
        self.assertFound("tag Dag is not in conventions 3.1", found)

    def test_a_function_that_hands_its_format_on(self):
        source = (
            "void Screen::_logRow(const __FlashStringHelper* text, uint8_t row) {\n"
            "  Globals.logger.warnF(text, row);\n"
            "}\n"
            "void Screen::run() {\n"
            '  _logRow(F("Keyboard: row %u"), 1);\n'
            '  _logRow(F("Keybord: row %u"), 2);\n'
            "}\n")
        found = findings(source)
        self.assertEqual(found, ["M1TestHarness/f0.cpp:6: tag Keybord is not in conventions 3.1"])
        # At the level of the line it writes: a warning.
        found = findings(source.replace('F("Keyboard: row %u")', 'F("Keyboard: RESULT PASS")'))
        self.assertFound('"Keyboard: RESULT PASS": PASS written at WARN, not at INFO', found)

    def test_the_ledger_lines_at_any_level(self):
        found = findings(
            "class LineWriter {\n"
            "  void tell(bool followed) {\n"
            "    _put(followed ? Level::ERR : Level::WARN,\n"
            '         LEDGER_P("Ledgr: swapped %s: " LEDGER_FS), from, word);\n'
            "  }\n"
            "  void _put(Level level, const char* format, ...) {}\n"
            "};\n")
        self.assertEqual(found, [])  # _put is the ledger's in LedgerLog.h only
        files = {"M1TestHarness/LedgerLog.h": (
            "class LineWriter {\n"
            "  void tell(bool followed) {\n"
            "    _put(followed ? Level::ERR : Level::WARN,\n"
            '         LEDGER_P("Ledgr: swapped %s: " LEDGER_FS), from, word);\n'
            '    _put(Level::INFO, LEDGER_P("Ledger: RESULT FAIL"));\n'
            "  }\n"
            "  void _put(Level level, const char* format, ...) {}\n"
            "};\n")}
        found = check_log.source_findings(files, TAGS)[0]
        self.assertEqual(found, [
            "M1TestHarness/LedgerLog.h:3: tag Ledgr is not in conventions 3.1",
            'M1TestHarness/LedgerLog.h:5: "Ledger: RESULT FAIL": FAIL written at INFO, not at ERR '
            "(conventions 3.2)"])

    def test_the_takeovers_lines_at_their_level(self):
        source = (
            "void reportBusRefused(const __FlashStringHelper* who) {\n"
            '  logPacked(ILogger::LOGGER_LEVEL_ERROR, TX("Bsu: not taken (%S)"), who);\n'
            '  logPacked(ILogger::LOGGER_LEVEL_INFO, TX("Diag: RESULT FAIL"));\n'
            '  logPacked(ILogger::LOGGER_LEVEL_WARN, TX("Diag: %S"), TX("held"));\n'
            "}\n")
        self.assertEqual(findings(source), [])  # logPacked() is the takeover's in BusScope.cpp
        found = check_log.source_findings({"M1TestHarness/BusScope.cpp": source}, TAGS)[0]
        self.assertEqual(found, [
            "M1TestHarness/BusScope.cpp:2: tag Bsu is not in conventions 3.1",
            'M1TestHarness/BusScope.cpp:3: "Diag: RESULT FAIL": FAIL written at INFO, not at ERR '
            "(conventions 3.2)",
            "M1TestHarness/BusScope.cpp:4: a packed text (TX) among the arguments of logPacked: "
            "it prints its packed bytes; F() it"])

    def test_comments_and_definitions_are_not_calls(self):
        found = findings(
            "#define LOG_DEBUG(...) Globals.logger.debugF(__VA_ARGS__)\n"
            "// logInfo(TX(\"Dag: in a comment\"));\n"
            "/* logErr(TX(\"Dag: in a block\")); */\n"
            "template <typename... Args>\n"
            "void logInfo(PackedText format, Args... args) {\n"
            "  logPacked(ILogger::LOGGER_LEVEL_INFO, format, args...);\n"
            "}\n"
            "template <typename... Args>\n"
            "void logByOutcome(TestOutcome outcome, const __FlashStringHelper* format,\n"
            "                  Args... args) {\n"
            "  Globals.logger.infoF(format, args...);\n"
            "}\n")
        self.assertEqual(found, [])


class Verdicts(unittest.TestCase):
    def test_a_result_without_a_verdict(self):
        found = findings(function('  logByOutcome(outcome, TX("Diag: RESULT stuck=%u"), n);'))
        self.assertEqual(found, ['M1TestHarness/f0.cpp:2: "Diag: RESULT stuck=%u": RESULT without '
                                 "a verdict"])

    def test_the_one_result_without_a_verdict(self):
        self.assertEqual(findings(function('  logInfo(TX("Target: RESULT proposed=%S"), t);')), [])

    def test_each_verdict_at_its_level(self):
        good = (("logInfo", "PASS"), ("logWarn", "INCONCLUSIVE"), ("logErr", "FAIL"),
                ("logErr", "SKIPPED"), ("logWarn", "ABORTED"), ("logErr", "ABORTED"))
        for call, verdict in good:
            line = '  %s(TX("Diag: RESULT %s n=%%u"), n);' % (call, verdict)
            self.assertEqual(findings(function(line)), [], line)
        bad = (("logWarn", "PASS", "WARN"), ("logInfo", "FAIL", "INFO"),
               ("logErr", "INCONCLUSIVE", "ERR"), ("logWarn", "SKIPPED", "WARN"),
               ("logInfo", "ABORTED", "INFO"))
        for call, verdict, level in bad:
            line = '  %s(TX("Diag: RESULT %s n=%%u"), n);' % (call, verdict)
            found = findings(function(line))
            self.assertEqual(len(found), 1, line)
            self.assertIn("%s written at %s" % (verdict, level), found[0])

    def test_a_verdict_at_the_level_of_an_outcome(self):
        self.assertEqual(findings(function(
            '  logByOutcome(TestOutcome::FAIL, TX("Diag: RESULT FAIL"));')), [])
        found = findings(function(
            '  logByOutcome(seen ? TestOutcome::PASS : TestOutcome::INCONCLUSIVE,\n'
            '               TX("Diag: RESULT PASS"));'))
        self.assertIn("PASS written at WARN, not at INFO", found[0])
        found = findings(function('  logByOutcome(outcome, TX("Diag: RESULT PASS"));'))
        self.assertIn("a verdict written out, at a level chosen at run time", found[0])
        # A verdict word chosen with the level is the verdict of the level.
        self.assertEqual(findings(function(
            '  logByOutcome(outcome, TX("Diag: RESULT %S"), Text::outcomeWord(outcome));')), [])

    def test_a_debug_line_writes_no_verdict(self):
        found = findings(function('  LOG_DEBUG(F("Diag: RESULT PASS"));'))
        self.assertIn("PASS written at DBUG, not at INFO", found[0])


class Lengths(unittest.TestCase):
    def test_a_line_of_101_characters(self):
        text = "Diag: " + "x" * 94
        self.assertEqual(findings(function('  logInfo(TX("%s"));' % text)), [])
        found = findings(function('  logInfo(TX("%sy"));' % text))
        self.assertEqual(found, ['M1TestHarness/f0.cpp:2: "%sy": 101 characters at the '
                                 "shortest, over 100 (conventions 3.3)" % text])

    def test_each_value_as_short_as_it_can_be(self):
        self.assertEqual(check_log.shortest("Diag: %S %s"), 7)
        self.assertEqual(check_log.shortest("Diag: %u %lu %d %X %c"), 15)
        self.assertEqual(check_log.shortest("Diag: %04X %02X %3u"), 17)
        self.assertEqual(check_log.shortest('Ledger: \\"%s\\" 100%%'), 15)
        # Written apart and joined by the compiler, as clang-format wraps them.
        found = findings(function('  logWarn(TX("Diag: %s "\n             "%s"), x, y);'))
        self.assertEqual(found, [])
        long = '"Diag: ' + "x" * 50 + ' "\n             "' + "y" * 44 + '"'
        found = findings(function("  logWarn(TX(%s));" % long))
        self.assertIn("101 characters at the shortest", found[0])

    def test_the_ledger_lines_that_are_longer(self):
        for head in ("Ledger: evidence ", "Ledger: map "):
            line = '  logInfo(TX("%s%s"));' % (head, "x" * 120)
            self.assertEqual(findings(function(line)), [], head)


class PackedArguments(unittest.TestCase):
    def test_a_packed_text_among_logByOutcome_arguments(self):
        found = findings(function(
            '  logByOutcome(outcome, F("Diag: %S"), held ? TX("yes") : TX("no"));'))
        self.assertEqual(found, ["M1TestHarness/f0.cpp:2: a packed text (TX) among the arguments "
                                 "of logByOutcome: it prints its packed bytes; F() it"])
        # Its format may be packed: it is not an argument.
        self.assertEqual(findings(function('  logByOutcome(outcome, TX("Diag: %S"), F("y"));')),
                         [])

    def test_a_packed_text_among_printf_arguments(self):
        found = findings(function('  Globals.logger.infoF(F("Diag: %S"), TX("yes"));'))
        self.assertEqual(len(found), 1)
        self.assertIn("a packed text (TX) among the arguments of infoF", found[0])


def scenario(*steps):
    """The findings of a scenario of these steps, against a few planted formats."""
    formats = ["Diag: RESULT %S inconclusive=%u", "Bus: not taken (%S), TEST* is already LOW",
               "Ledger: suspect %S %S explains \\\"%s\\\" alone=%u", "Bus Check"]
    strings = set(formats)
    tokens = [check_log.tokens_of(fmt) for fmt in formats]
    return check_log.scenario_findings("s.scn", "\n".join(steps), tokens, strings)


class Scenarios(unittest.TestCase):
    def test_what_a_format_prints_is_expected_counted_and_refused(self):
        self.assertEqual(scenario(
            'expect  "[WARN] Diag: RESULT INCONCLUSIVE inconclusive=1" 5000',
            'wait    "Bus: not taken (screen mirror)" 5000',
            'oled atmost "Bus: not taken (screen mirror)" 1',
            'refuse  "[ERR ] Bus: not taken"',
            'never   "[ERR"',
            'expect  "Ledger: suspect Z19 4116 explains \\"DRAM 4000 bit 3\\" alone=1" 5000',
            'wait    "opening screen \'Bus Check\'" 5000'), [])

    def test_a_stale_text_in_each_step(self):
        # A conversion stands for any value, so only the words around it can be stale.
        found = scenario('expect  "Bus: not given (screen mirror)" 5000',
                         'wait    "Diag: RESULT INCONCLUSIVE inconclusive=1" 5000',
                         'wait    "Diag: verdict INCONCLUSIVE" 5000',
                         'atmost  "Bus: refused (screen mirror)" 1',
                         'refuse  "Bus: refused"')
        self.assertEqual(found, [
            's.scn:1: expects "Bus: not given (screen mirror)", which no format of the firmware '
            "prints",
            's.scn:2: "Diag: RESULT INCONCLUSIVE inconclusive=1": a verdict expected without its '
            "level",
            's.scn:3: waits for "Diag: verdict INCONCLUSIVE", which no format of the firmware '
            "prints",
            's.scn:4: counts "Bus: refused (screen mirror)", which no format of the firmware '
            "prints",
            's.scn:5: refuses "Bus: refused", which no format of the firmware prints'])

    def test_a_composed_text_is_expected_not_refused(self):
        steps = ('"[INFO] Cassette: Motor relay PASS"', '"3C40: 20 20 21 21"',
                 '"Ledger: UNDECIDED: Z21 Z27"', '"opening screen \'Scope 1/"',
                 '"Ledger: map https://retrostack.github.io/h/?v=1&b=g"')
        for text in steps:
            self.assertEqual(scenario("expect  %s 5000" % text), [], text)
            self.assertEqual(len(scenario("refuse  %s" % text)), 1, text)


class TheFirmware(unittest.TestCase):
    def test_none_of_its_calls_is_left_unread(self):
        files = {}
        for path in check_log.sources():
            rel = os.path.relpath(path, check_log.ROOT).replace(os.sep, "/")
            files[rel] = check_log.read(rel)
        calls, unread = check_log.log_calls(files)
        self.assertEqual(unread, [])
        names = {name for _, name, _, _, _ in calls}
        # Each form the firmware uses: printf's, the packed calls, an outcome's, the
        # ledger's, the takeover's, and a function of its own that hands its format on.
        for name in ("infoF", "logInfo", "logByOutcome", "_put", "logPacked", "_logRow"):
            self.assertIn(name, names)


if __name__ == "__main__":
    unittest.main()
