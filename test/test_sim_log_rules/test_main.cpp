// The simulated bench's rules of the serial log (sim/LogRules.h), which it
// judges over every scenario's whole log: no harness line over 100
// characters, one RESULT per START. Each is broken by a planted line and
// kept by the lines the firmware writes, so that a rule that could never
// fire, or that would fail every scenario, is noticed here.
#include <unity.h>

#include <string>

#include "LogRules.h"

void setUp() {}
void tearDown() {}

namespace {

// The start of every log: the firmware's first line, the screens of the
// start, the bus check.
const std::string BOOT =
    "[INFO] Boot: TRS-80 Model I Test Harness 1.8.0\r\n"
    "[INFO] M1Shield: loop(): opening screen 'Bus Check'\r\n"
    "[INFO] Diag: START from=boot target=Model I board=Unknown\r\n"
    "[WARN] Diag: RESULT INCONCLUSIVE inconclusive=1 stuck=0 release=PASS reset=INCONCLUSIVE\r\n";

std::string line(const std::string& text) {
  return text + "\r\n";
}

std::string ofLength(const std::string& start, size_t length) {
  return start + std::string(length - start.size(), 'x');
}

void assertKept(const std::string& log) {
  TEST_ASSERT_EQUAL_STRING("", SimBench::logRuleBroken(log).c_str());
}

void assertBroken(const std::string& log, const char* says) {
  const std::string broken = SimBench::logRuleBroken(log);
  TEST_ASSERT_TRUE_MESSAGE(broken.find(says) != std::string::npos, broken.c_str());
}

}  // namespace

void test_the_lines_of_a_start_keep_both_rules() {
  assertKept(BOOT);
  assertKept("");
}

void test_a_line_of_101_characters_is_one_too_long() {
  assertKept(BOOT + line("[INFO] " + ofLength("Diag: data ", 100)));
  assertBroken(BOOT + line("[INFO] " + ofLength("Diag: data ", 101)),
               "line 5 of the log is 101 characters long, over 100");
}

void test_a_line_without_a_level_is_measured_whole() {
  assertBroken(BOOT + line(ofLength("3C00: 20", 101)), "101 characters long");
}

void test_the_library_and_the_long_lines_by_design_are_not_measured() {
  assertKept(BOOT + line("[WARN] " + ofLength("Model1: activateTestSignal(): DETECT_5V ", 160)));
  assertKept(BOOT + line("[INFO] " + ofLength("ContentScreen[Bus Check]: notify(): ", 120)));
  assertKept(BOOT + line("[INFO] " + ofLength("Ledger: evidence target=2 ", 140)));
  assertKept(BOOT + line("[INFO] " + ofLength("Ledger: map https://", 120)));
  assertKept(BOOT + line("[INFO] " + ofLength("Scope: snapshot addr=3C00 ", 103)));
  // The snapshot's second line, the outputs, is not one of them (1.8.0).
  assertBroken(BOOT + line("[INFO] " + ofLength("Scope: snapshot out addr=FFFF ", 101)),
               "101 characters");
  // A tag of the harness with a call's parentheses further on is the
  // harness's: only a function's name right after the tag is the library's.
  assertBroken(BOOT + line("[INFO] " + ofLength("Diag: a line with f(): ", 101)), "101 characters");
}

void test_a_second_result_after_one_start() {
  assertBroken(BOOT + line("[WARN] Diag: RESULT INCONCLUSIVE inconclusive=1"),
               "line 5 of the log, \"Diag: RESULT INCONCLUSIVE inconclusive=1\", is a second "
               "RESULT of Diag");
  // SKIPPED or not: a refusal after a run has ended is the run's second.
  const std::string rom =
      "[INFO] ROM: START target=Model I board=Unknown\r\n"
      "[WARN] ROM: RESULT INCONCLUSIVE type=- A=F000 B=F000 C=F000 D=FC00\r\n";
  assertBroken(BOOT + rom + line("[ERR ] ROM: RESULT SKIPPED bus not available"),
               "is a second RESULT of ROM");
}

void test_a_run_again_is_a_start_again() {
  assertKept(BOOT + line("[INFO] M1Shield: loop(): opening screen 'Main Menu'") +
             line("[INFO] Diag: START from=menu target=Model I board=Unknown") +
             line("[ERR ] Diag: RESULT FAIL inconclusive=0 stuck=1 release=PASS reset=PASS"));
}

void test_a_skipped_stands_alone_as_its_screen_opens() {
  // A run that cannot begin writes no START (conventions 3.1).
  const std::string skipped = line("[INFO] M1Shield: loop(): opening screen 'DRAM Tests'") +
                              line("[ERR ] DRAM: RESULT SKIPPED DRAM size is not set");
  assertKept(BOOT + skipped);
  // Once a screen: the same refusal again on the same screen is a second.
  assertBroken(BOOT + skipped + line("[ERR ] DRAM: RESULT SKIPPED DRAM size is not set"),
               "second RESULT of DRAM");
  // Opened again, it may say so again; so may a test that ran before.
  assertKept(BOOT + skipped + skipped);
  assertKept(BOOT + line("[INFO] M1Shield: loop(): opening screen 'Bus Check'") +
             line("[ERR ] Diag: RESULT SKIPPED bus must not be taken"));
}

void test_any_other_result_follows_a_start() {
  assertBroken(line("[INFO] Boot: TRS-80 Model I Test Harness 1.8.0") +
                   line("[INFO] M1Shield: loop(): opening screen 'EI RAM'") +
                   line("[INFO] EI RAM: RESULT PASS errors=0 ms=1200"),
               "\"EI RAM: RESULT PASS errors=0 ms=1200\", answers no START of EI RAM");
  assertKept(line("[INFO] Boot: TRS-80 Model I Test Harness 1.8.0") +
             line("[INFO] EI Writes: START plug=1 target=Model I") +
             line("[INFO] Keyboard: START") + line("[INFO] EI Writes: RESULT PASS motor=120ms") +
             line("[INFO] Keyboard: RESULT PASS passedRows=FF passedColumns=FF"));
}

void test_a_start_again_begins_the_rules_again() {
  // Cut short by the reset: the line ends with the first one, and is
  // neither too long nor a START; after it the run before does not count.
  const std::string again = line(ofLength("[INFO] DRAM: START range=4000-7FFF ", 90) +
                                 "[INFO] Boot: TRS-80 Model I Test Harness 1.8.0");
  assertKept(BOOT + again + line("[INFO] M1Shield: loop(): opening screen 'Bus Check'") +
             line("[INFO] Diag: START from=boot target=Model I board=Unknown") +
             line("[ERR ] Diag: RESULT ABORTED"));
  assertBroken(BOOT + again + line("[INFO] DRAM: RESULT PASS errors=0 ms=1"),
               "answers no START of DRAM");
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_lines_of_a_start_keep_both_rules);
  RUN_TEST(test_a_line_of_101_characters_is_one_too_long);
  RUN_TEST(test_a_line_without_a_level_is_measured_whole);
  RUN_TEST(test_the_library_and_the_long_lines_by_design_are_not_measured);
  RUN_TEST(test_a_second_result_after_one_start);
  RUN_TEST(test_a_run_again_is_a_start_again);
  RUN_TEST(test_a_skipped_stands_alone_as_its_screen_opens);
  RUN_TEST(test_any_other_result_follows_a_start);
  RUN_TEST(test_a_start_again_begins_the_rules_again);
  return UNITY_END();
}
