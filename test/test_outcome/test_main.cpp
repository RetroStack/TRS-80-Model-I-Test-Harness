// What a test may conclude from several results (M1TestHarness/test_types.h).
//
// The rule is short and it matters: a result that could not be obtained is
// not a pass. The bus diagnostic used to print "OVERALL: PASS" above its own
// "INCONCLUSIVE (timeout)" line because the two were folded together.
#include <stdint.h>
#include <stdio.h>
#include <unity.h>

#include "test_types.h"

void setUp() {}
void tearDown() {}

namespace {

const TestOutcome PASS = TestOutcome::PASS;
const TestOutcome FAIL = TestOutcome::FAIL;
const TestOutcome INCONCLUSIVE = TestOutcome::INCONCLUSIVE;

void assertCombined(TestOutcome expected, TestOutcome a, TestOutcome b) {
  TEST_ASSERT_TRUE(expected == combine(a, b));
  TEST_ASSERT_TRUE(expected == combine(b, a));  // the order of results does not matter
}

}  // namespace

void test_a_two_state_check_passes_or_fails() {
  TEST_ASSERT_TRUE(PASS == outcomeOf(false));
  TEST_ASSERT_TRUE(FAIL == outcomeOf(true));
}

void test_all_passes_make_a_pass() {
  assertCombined(PASS, PASS, PASS);
}

void test_one_failure_makes_a_failure_whatever_else_was_found() {
  assertCombined(FAIL, FAIL, PASS);
  assertCombined(FAIL, FAIL, INCONCLUSIVE);
  assertCombined(FAIL, FAIL, FAIL);
}

void test_an_inconclusive_result_is_never_reported_as_a_pass() {
  assertCombined(INCONCLUSIVE, INCONCLUSIVE, PASS);
  assertCombined(INCONCLUSIVE, INCONCLUSIVE, INCONCLUSIVE);
}

void test_the_bus_diagnostic_cases() {
  // data, address, control, crosstalk, the release of TEST*, reset button -
  // the six parts BusCheckConsole gives its verdict from (busCheckOverall).
  struct Case {
    TestOutcome data, address, control, crosstalk, release, reset, overall;
  };
  const Case cases[] = {
      {PASS, PASS, PASS, PASS, PASS, PASS, PASS},
      {PASS, PASS, PASS, PASS, PASS, INCONCLUSIVE, INCONCLUSIVE},  // unattended: no RESET press
      {PASS, PASS, INCONCLUSIVE, PASS, PASS, PASS, INCONCLUSIVE},  // INT* low: an interface
      {PASS, PASS, INCONCLUSIVE, PASS, PASS, INCONCLUSIVE, INCONCLUSIVE},
      {FAIL, PASS, PASS, PASS, PASS, INCONCLUSIVE, FAIL},  // a stuck data line, no RESET press
      {PASS, PASS, INCONCLUSIVE, PASS, PASS, FAIL, FAIL},
      {PASS, PASS, PASS, PASS, INCONCLUSIVE, PASS, INCONCLUSIVE},  // TEST* floats once let go
      {PASS, PASS, PASS, PASS, FAIL, PASS, FAIL},                  // TEST* is still LOW
      {PASS, PASS, PASS, PASS, FAIL, INCONCLUSIVE, FAIL},
      {PASS, PASS, PASS, INCONCLUSIVE, PASS, PASS, INCONCLUSIVE},  // two lines follow each other
      {PASS, PASS, PASS, INCONCLUSIVE, FAIL, PASS, FAIL},
  };
  for (uint8_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    const Case& c = cases[i];
    const TestOutcome overall =
        busCheckOverall(c.data, c.address, c.control, c.crosstalk, c.release, c.reset);
    char message[32];
    snprintf(message, sizeof(message), "bus diagnostic case %u", (unsigned)i);
    TEST_ASSERT_TRUE_MESSAGE(c.overall == overall, message);
  }
}

// A line the harness has let go of should read HIGH: the Model I pulls TEST*
// up. It is sampled many times, and the verdict uses the rule of the check
// before the run: only a line that reads LOW every time is held LOW.
void test_a_released_line_that_reads_high_every_time_has_been_released() {
  TEST_ASSERT_TRUE(PASS == outcomeOfReleasedLine(0, 200));
}

void test_a_released_line_that_reads_low_every_time_is_still_held() {
  TEST_ASSERT_TRUE(FAIL == outcomeOfReleasedLine(200, 200));
  // More LOW readings than samples cannot happen; if it did, it is not a pass.
  TEST_ASSERT_TRUE(FAIL == outcomeOfReleasedLine(201, 200));
}

void test_a_released_line_that_reads_both_levels_floats() {
  // Nothing holds it at either level: no pull-up reaches the pin, as with no
  // Model I attached. That is not a fault of the line, and not a pass.
  TEST_ASSERT_TRUE(INCONCLUSIVE == outcomeOfReleasedLine(1, 200));
  TEST_ASSERT_TRUE(INCONCLUSIVE == outcomeOfReleasedLine(100, 200));
  TEST_ASSERT_TRUE(INCONCLUSIVE == outcomeOfReleasedLine(199, 200));
}

void test_no_samples_show_nothing() {
  TEST_ASSERT_TRUE(INCONCLUSIVE == outcomeOfReleasedLine(0, 0));
}

// Two tests behind one menu row (Exp Interface: EI Check and EI RAM): the
// row shows a FAIL of either, the one that has run when only one has, and
// nothing when neither has.
void test_two_kept_results_are_shown_together() {
  const uint8_t none = 0;
  const uint8_t pass = (uint8_t)(1 + (uint8_t)TestOutcome::PASS);
  const uint8_t fail = (uint8_t)(1 + (uint8_t)TestOutcome::FAIL);
  const uint8_t inconclusive = (uint8_t)(1 + (uint8_t)TestOutcome::INCONCLUSIVE);
  TEST_ASSERT_EQUAL_UINT8(none, combineKept(none, none));
  TEST_ASSERT_EQUAL_UINT8(pass, combineKept(pass, none));
  TEST_ASSERT_EQUAL_UINT8(fail, combineKept(none, fail));
  TEST_ASSERT_EQUAL_UINT8(fail, combineKept(pass, fail));
  TEST_ASSERT_EQUAL_UINT8(inconclusive, combineKept(inconclusive, pass));
  TEST_ASSERT_EQUAL_UINT8(pass, combineKept(pass, pass));
}

// The main menu's Exp Interface row: EI Check, EI Writes and EI RAM are the
// judged tests behind it, and a FAIL of any is the row's. Before 1.8.0 an EI
// Writes FAIL showed PASS there, behind the other two. Declining EI Writes
// keeps nothing, so it turns nothing into INC.
void test_the_expansion_row_shows_its_three_tests_together() {
  const uint8_t none = 0;
  const uint8_t pass = (uint8_t)(1 + (uint8_t)TestOutcome::PASS);
  const uint8_t fail = (uint8_t)(1 + (uint8_t)TestOutcome::FAIL);
  const uint8_t inconclusive = (uint8_t)(1 + (uint8_t)TestOutcome::INCONCLUSIVE);
  uint8_t kept[TEST_AREA_COUNT] = {};
  TEST_ASSERT_EQUAL_UINT8(none, expansionRowKept(kept));
  kept[(uint8_t)TestArea::EI_CHECK] = pass;
  kept[(uint8_t)TestArea::EI_RAM] = pass;
  TEST_ASSERT_EQUAL_UINT8(pass, expansionRowKept(kept));
  kept[(uint8_t)TestArea::EI_WRITES] = fail;
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(fail, expansionRowKept(kept), "an EI Writes FAIL is the row's");
  kept[(uint8_t)TestArea::EI_WRITES] = inconclusive;
  TEST_ASSERT_EQUAL_UINT8(inconclusive, expansionRowKept(kept));
  // EI Writes alone has run.
  kept[(uint8_t)TestArea::EI_CHECK] = none;
  kept[(uint8_t)TestArea::EI_RAM] = none;
  kept[(uint8_t)TestArea::EI_WRITES] = pass;
  TEST_ASSERT_EQUAL_UINT8(pass, expansionRowKept(kept));
  // The other areas are not behind the row.
  kept[(uint8_t)TestArea::EI_WRITES] = none;
  kept[(uint8_t)TestArea::DRAM] = fail;
  kept[(uint8_t)TestArea::CASSETTE] = fail;
  kept[(uint8_t)TestArea::KEYBOARD] = fail;
  TEST_ASSERT_EQUAL_UINT8(none, expansionRowKept(kept));
}

// What Globals keeps of a run without a verdict (1.8.0): SKIPPED and ABORTED
// in the byte that holds the verdicts, each a value of its own and none a
// verdict, so that no reader takes one for PASS, FAIL or INCONCLUSIVE.
void test_a_run_without_a_verdict_is_kept_apart_from_the_verdicts() {
  TEST_ASSERT_EQUAL_UINT8(1, keptOf(TestOutcome::PASS));
  TEST_ASSERT_EQUAL_UINT8(2, keptOf(TestOutcome::FAIL));
  TEST_ASSERT_EQUAL_UINT8(3, keptOf(TestOutcome::INCONCLUSIVE));
  TEST_ASSERT_EQUAL_UINT8(4, keptOf(NoVerdict::SKIPPED));
  TEST_ASSERT_EQUAL_UINT8(5, keptOf(NoVerdict::ABORTED));
  TEST_ASSERT_TRUE(keptVerdict(keptOf(TestOutcome::PASS)));
  TEST_ASSERT_TRUE(keptVerdict(keptOf(TestOutcome::FAIL)));
  TEST_ASSERT_TRUE(keptVerdict(keptOf(TestOutcome::INCONCLUSIVE)));
  TEST_ASSERT_FALSE(keptVerdict(KEPT_NONE));
  TEST_ASSERT_FALSE(keptVerdict(keptOf(NoVerdict::SKIPPED)));
  TEST_ASSERT_FALSE(keptVerdict(keptOf(NoVerdict::ABORTED)));
  TEST_ASSERT_FALSE(keptVerdict(KEPT_KINDS));
  TEST_ASSERT_FALSE(keptVerdict(0xFF));
}

// A skipped or an aborted run beside another: the row shows the other's
// verdict, or nothing - never a verdict made of the byte. Read as 1 +
// TestOutcome, 4 was an outcome past INCONCLUSIVE and its mark was read past
// the end of the marks.
void test_a_skipped_or_aborted_run_is_no_result_beside_another() {
  // As Globals keeps them (the test above).
  const uint8_t none = 0;
  const uint8_t pass = 1;
  const uint8_t fail = 2;
  const uint8_t skipped = 4;
  const uint8_t aborted = 5;
  TEST_ASSERT_EQUAL_UINT8(none, combineKept(skipped, none));
  TEST_ASSERT_EQUAL_UINT8(none, combineKept(none, aborted));
  TEST_ASSERT_EQUAL_UINT8(none, combineKept(skipped, aborted));
  TEST_ASSERT_EQUAL_UINT8(pass, combineKept(aborted, pass));
  TEST_ASSERT_EQUAL_UINT8(fail, combineKept(fail, skipped));

  uint8_t kept[TEST_AREA_COUNT] = {};
  kept[(uint8_t)TestArea::EI_CHECK] = skipped;
  kept[(uint8_t)TestArea::EI_RAM] = aborted;
  TEST_ASSERT_EQUAL_UINT8(none, expansionRowKept(kept));
  kept[(uint8_t)TestArea::EI_WRITES] = fail;
  TEST_ASSERT_EQUAL_UINT8(fail, expansionRowKept(kept));
  kept[(uint8_t)TestArea::EI_WRITES] = skipped;
  kept[(uint8_t)TestArea::EI_RAM] = pass;
  TEST_ASSERT_EQUAL_UINT8(pass, expansionRowKept(kept));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_two_state_check_passes_or_fails);
  RUN_TEST(test_all_passes_make_a_pass);
  RUN_TEST(test_one_failure_makes_a_failure_whatever_else_was_found);
  RUN_TEST(test_an_inconclusive_result_is_never_reported_as_a_pass);
  RUN_TEST(test_the_bus_diagnostic_cases);
  RUN_TEST(test_a_released_line_that_reads_high_every_time_has_been_released);
  RUN_TEST(test_a_released_line_that_reads_low_every_time_is_still_held);
  RUN_TEST(test_a_released_line_that_reads_both_levels_floats);
  RUN_TEST(test_no_samples_show_nothing);
  RUN_TEST(test_two_kept_results_are_shown_together);
  RUN_TEST(test_the_expansion_row_shows_its_three_tests_together);
  RUN_TEST(test_a_run_without_a_verdict_is_kept_apart_from_the_verdicts);
  RUN_TEST(test_a_skipped_or_aborted_run_is_no_result_beside_another);
  return UNITY_END();
}
