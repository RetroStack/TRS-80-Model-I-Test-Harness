// What a test may conclude from several results (M1TestHarness/test_types.h).
//
// The rule is short and it matters: a result that could not be obtained is
// not a pass. The bus diagnostic used to print "OVERALL: PASS" above its own
// "INCONCLUSIVE (timeout)" line because the two were folded together.
#include <stdint.h>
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
  // data, address, control, reset button - as DiagnosticConsole combines them.
  struct Case {
    TestOutcome data, address, control, reset, overall;
  };
  const Case cases[] = {
      {PASS, PASS, PASS, PASS, PASS},
      {PASS, PASS, PASS, INCONCLUSIVE, INCONCLUSIVE},  // unattended boot: nobody pressed RESET
      {PASS, PASS, INCONCLUSIVE, PASS, INCONCLUSIVE},  // INT* low: Expansion Interface attached
      {PASS, PASS, INCONCLUSIVE, INCONCLUSIVE, INCONCLUSIVE},
      {FAIL, PASS, PASS, INCONCLUSIVE, FAIL},  // a stuck data line, and nobody pressed RESET
      {PASS, PASS, INCONCLUSIVE, FAIL, FAIL},
  };
  for (uint8_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    const Case& c = cases[i];
    const TestOutcome overall =
        combine(combine(c.data, c.address), combine(c.control, c.reset));
    TEST_ASSERT_TRUE_MESSAGE(c.overall == overall, "bus diagnostic case");
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_two_state_check_passes_or_fails);
  RUN_TEST(test_all_passes_make_a_pass);
  RUN_TEST(test_one_failure_makes_a_failure_whatever_else_was_found);
  RUN_TEST(test_an_inconclusive_result_is_never_reported_as_a_pass);
  RUN_TEST(test_the_bus_diagnostic_cases);
  return UNITY_END();
}
