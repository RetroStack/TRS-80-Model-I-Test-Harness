// What the cassette tests make of what they measure
// (M1TestHarness/CassetteChecks.h).
//
// The suite used to read values and print OK whatever they were. Its three
// loops through the cassette cable can be judged: the motor relay, the
// output's three voltages, and the flip-flop behind the input.
#include <stdint.h>
#include <unity.h>

#include "CassetteChecks.h"

using CassetteChecks::Step;

void setUp() {}
void tearDown() {}

namespace {

void assertStep(Step expected, Step actual) {
  TEST_ASSERT_EQUAL_UINT8((uint8_t)expected, (uint8_t)actual);
}

}  // namespace

// ---------------------------------------------------------------------------
// The motor relay: port 0xFF bit 2 closes the contacts on CR1 and CR2
// ---------------------------------------------------------------------------

void test_a_relay_that_follows_the_port_passes() {
  // open with the bit off, closed with it on, open again.
  assertStep(Step::PASS, CassetteChecks::relay(false, true, false));
}

void test_a_relay_that_never_closes_has_not_answered() {
  // Also what is seen with no cable: not yet a fault of the relay.
  assertStep(Step::NO_ANSWER, CassetteChecks::relay(false, false, false));
}

void test_a_relay_that_does_not_follow_fails() {
  assertStep(Step::FAIL, CassetteChecks::relay(true, true, true));   // contacts joined
  assertStep(Step::FAIL, CassetteChecks::relay(false, true, true));  // does not open again
  assertStep(Step::FAIL, CassetteChecks::relay(true, false, true));  // the wrong way round
  assertStep(Step::FAIL, CassetteChecks::relay(true, true, false));
}

// ---------------------------------------------------------------------------
// The output: 0 V, 0.46 V and 0.85 V, read by a 10-bit converter at 5 V
// ---------------------------------------------------------------------------

void test_the_three_levels_of_a_good_output_pass() {
  // 0 V, 0.46 V, 0.85 V are 0, 94 and 174 counts.
  assertStep(Step::PASS, CassetteChecks::outputLevels(0, 94, 174));
  // TTL outputs and 5% resistors: a quarter less, a quarter more.
  assertStep(Step::PASS, CassetteChecks::outputLevels(6, 72, 133));
  assertStep(Step::PASS, CassetteChecks::outputLevels(12, 118, 215));
}

void test_an_output_that_does_not_move_has_not_answered() {
  // A pin with nothing connected reads the same whatever is written.
  assertStep(Step::NO_ANSWER, CassetteChecks::outputLevels(310, 312, 309));
  assertStep(Step::NO_ANSWER, CassetteChecks::outputLevels(0, 0, 0));
  assertStep(Step::NO_ANSWER, CassetteChecks::outputLevels(1023, 1023, 1023));
}

void test_levels_out_of_order_or_too_close_fail() {
  // One of the two bits does nothing: two levels are the same.
  assertStep(Step::FAIL, CassetteChecks::outputLevels(0, 94, 96));
  assertStep(Step::FAIL, CassetteChecks::outputLevels(92, 94, 174));
  // The steps are there, the wrong way round.
  assertStep(Step::FAIL, CassetteChecks::outputLevels(174, 94, 0));
  // The lowest level is not near 0 V.
  assertStep(Step::FAIL, CassetteChecks::outputLevels(120, 200, 280));
}

void test_a_step_needs_a_quarter_of_its_nominal_height() {
  const uint16_t step = CassetteChecks::MIN_STEP;
  assertStep(Step::PASS, CassetteChecks::outputLevels(0, step, (uint16_t)(2 * step)));
  assertStep(Step::FAIL, CassetteChecks::outputLevels(0, step, (uint16_t)(2 * step - 1)));
}

// ---------------------------------------------------------------------------
// A level that is held
// ---------------------------------------------------------------------------

void test_the_spread_of_readings() {
  const uint16_t steady[] = {94, 95, 93, 94, 96};
  TEST_ASSERT_EQUAL_UINT16(3, CassetteChecks::spread(steady, 5));
  const uint16_t jumping[] = {94, 95, 180, 94, 20};
  TEST_ASSERT_EQUAL_UINT16(160, CassetteChecks::spread(jumping, 5));
  const uint16_t one[] = {512};
  TEST_ASSERT_EQUAL_UINT16(0, CassetteChecks::spread(one, 1));
  TEST_ASSERT_EQUAL_UINT16(0, CassetteChecks::spread(one, 0));

  assertStep(Step::PASS, CassetteChecks::steady(steady, 5));
  assertStep(Step::FAIL, CassetteChecks::steady(jumping, 5));
}

void test_a_reading_has_moved_when_it_left_the_spread_of_a_steady_level() {
  TEST_ASSERT_FALSE(CassetteChecks::moved(94, 94));
  TEST_ASSERT_FALSE(CassetteChecks::moved(94, (uint16_t)(94 + CassetteChecks::MAX_SPREAD)));
  TEST_ASSERT_TRUE(CassetteChecks::moved(94, (uint16_t)(95 + CassetteChecks::MAX_SPREAD)));
  TEST_ASSERT_TRUE(CassetteChecks::moved(94, 40));
}

// ---------------------------------------------------------------------------
// The input: pulses set a flip-flop, any write to the port clears it
// ---------------------------------------------------------------------------

void test_a_flip_flop_that_follows_the_input_passes() {
  // clear while the input is quiet, set after pulses, clear after a write.
  assertStep(Step::PASS, CassetteChecks::inputLatch(false, true, false));
}

void test_a_flip_flop_that_is_never_set_has_not_answered() {
  assertStep(Step::NO_ANSWER, CassetteChecks::inputLatch(false, false, false));
}

void test_a_flip_flop_that_does_not_follow_fails() {
  assertStep(Step::FAIL, CassetteChecks::inputLatch(true, true, true));   // never cleared
  assertStep(Step::FAIL, CassetteChecks::inputLatch(true, true, false));  // set with no pulse
  assertStep(Step::FAIL, CassetteChecks::inputLatch(false, true, true));  // the write did not clear
  assertStep(Step::FAIL, CassetteChecks::inputLatch(true, false, false));
}

// ---------------------------------------------------------------------------
// A pattern sent through the closed relay
// ---------------------------------------------------------------------------

void test_the_bits_of_a_pattern_that_came_back_wrong() {
  TEST_ASSERT_EQUAL_UINT8(0, CassetteChecks::wrongBits(0xB2, 0xB2));
  TEST_ASSERT_EQUAL_UINT8(1, CassetteChecks::wrongBits(0xB2, 0xB3));
  TEST_ASSERT_EQUAL_UINT8(8, CassetteChecks::wrongBits(0xB2, 0x4D));
  // Both levels are in the pattern, so a line that is stuck fails it.
  TEST_ASSERT_TRUE(CassetteChecks::wrongBits(CassetteChecks::RELAY_PATTERN, 0x00) > 0);
  TEST_ASSERT_TRUE(CassetteChecks::wrongBits(CassetteChecks::RELAY_PATTERN, 0xFF) > 0);
}

// ---------------------------------------------------------------------------
// The verdict of the run
// ---------------------------------------------------------------------------

void test_a_run_in_which_every_judged_step_passed_is_a_pass() {
  const Step steps[] = {Step::PASS, Step::NO_CHECK, Step::PASS, Step::PASS, Step::NO_CHECK};
  TEST_ASSERT_TRUE(TestOutcome::PASS == CassetteChecks::overall(steps, 5, true));
}

void test_one_failed_step_fails_the_run() {
  const Step steps[] = {Step::PASS, Step::NO_CHECK, Step::FAIL, Step::PASS};
  TEST_ASSERT_TRUE(TestOutcome::FAIL == CassetteChecks::overall(steps, 4, true));
  // Also when nothing came back through the cable: a contact that reads LOW
  // with nothing connected is a finding whatever else is missing.
  const Step local[] = {Step::NO_ANSWER, Step::FAIL, Step::NO_ANSWER, Step::NO_ANSWER};
  TEST_ASSERT_TRUE(TestOutcome::FAIL == CassetteChecks::overall(local, 4, false));
}

void test_a_run_in_which_nothing_answered_is_inconclusive() {
  // No cable, or the Model I is off: that is not three faults. The step that
  // only looks at the shield's own pins passes, and changes nothing.
  const Step steps[] = {Step::NO_ANSWER, Step::PASS, Step::NO_ANSWER, Step::NO_ANSWER};
  TEST_ASSERT_TRUE(TestOutcome::INCONCLUSIVE == CassetteChecks::overall(steps, 4, false));
}

void test_when_one_part_answers_a_part_that_does_not_is_a_fault() {
  // The cable is there, since the output answered: a relay that never closes
  // is then a finding about the relay.
  const Step steps[] = {Step::NO_ANSWER, Step::NO_CHECK, Step::PASS, Step::PASS};
  TEST_ASSERT_TRUE(TestOutcome::FAIL == CassetteChecks::overall(steps, 4, true));
}

void test_whether_anything_came_back_through_the_cable() {
  TEST_ASSERT_FALSE(
      CassetteChecks::anyLoopAnswered(Step::NO_ANSWER, Step::NO_ANSWER, Step::NO_ANSWER));
  TEST_ASSERT_TRUE(CassetteChecks::anyLoopAnswered(Step::PASS, Step::NO_ANSWER, Step::NO_ANSWER));
  // A loop that answered wrongly has answered.
  TEST_ASSERT_TRUE(CassetteChecks::anyLoopAnswered(Step::NO_ANSWER, Step::FAIL, Step::NO_ANSWER));
  TEST_ASSERT_TRUE(CassetteChecks::anyLoopAnswered(Step::NO_ANSWER, Step::NO_ANSWER, Step::PASS));
}

void test_a_step_that_builds_on_a_loop_follows_that_loop() {
  // The loop works: the step runs.
  TEST_ASSERT_TRUE(CassetteChecks::canBuildOn(Step::PASS));
  // The loop did not answer: neither can the step, and it says the same.
  TEST_ASSERT_FALSE(CassetteChecks::canBuildOn(Step::NO_ANSWER));
  assertStep(Step::NO_ANSWER, CassetteChecks::withoutLoop(Step::NO_ANSWER));
  // The loop failed: the step has nothing to stand on and judges nothing. The
  // run has failed already.
  TEST_ASSERT_FALSE(CassetteChecks::canBuildOn(Step::FAIL));
  assertStep(Step::NO_CHECK, CassetteChecks::withoutLoop(Step::FAIL));
}

// A run that failed names, under its verdict, each step that did not pass:
// the steps above it were progress, cleared from most panels' page by the
// time the summary shows. A step that failed and one that gave no answer
// where the cable answered elsewhere are the faults; a step that passed, or
// only drove outputs, is not one.
void test_the_summary_names_each_step_that_did_not_pass() {
  TEST_ASSERT_TRUE(CassetteChecks::listed(Step::FAIL));
  TEST_ASSERT_TRUE(CassetteChecks::listed(Step::NO_ANSWER));
  TEST_ASSERT_FALSE(CassetteChecks::listed(Step::PASS));
  TEST_ASSERT_FALSE(CassetteChecks::listed(Step::NO_CHECK));

  // The relay's contacts open (the bench's cassette-suite-relay-open): the
  // relay and the pattern sent through it, and nothing else.
  const Step run[] = {Step::NO_ANSWER, Step::PASS,     Step::PASS, Step::PASS,
                      Step::PASS,      Step::PASS,     Step::PASS, Step::NO_ANSWER,
                      Step::NO_CHECK,  Step::NO_CHECK, Step::PASS};
  TEST_ASSERT_TRUE(TestOutcome::FAIL == CassetteChecks::overall(run, 11, true));
  uint8_t named = 0;
  for (uint8_t i = 0; i < 11; i++) {
    named = (uint8_t)(named + (CassetteChecks::listed(run[i]) ? 1 : 0));
  }
  TEST_ASSERT_EQUAL_UINT8(2, named);
  TEST_ASSERT_TRUE(CassetteChecks::listed(run[0]));
  TEST_ASSERT_TRUE(CassetteChecks::listed(run[7]));
}

void test_counts_as_millivolts() {
  TEST_ASSERT_EQUAL_UINT16(0, CassetteChecks::toMillivolts(0));
  TEST_ASSERT_EQUAL_UINT16(459, CassetteChecks::toMillivolts(94));   // the level at rest
  TEST_ASSERT_EQUAL_UINT16(850, CassetteChecks::toMillivolts(174));  // the high level
  TEST_ASSERT_EQUAL_UINT16(5000, CassetteChecks::toMillivolts(1023));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_relay_that_follows_the_port_passes);
  RUN_TEST(test_a_relay_that_never_closes_has_not_answered);
  RUN_TEST(test_a_relay_that_does_not_follow_fails);
  RUN_TEST(test_the_three_levels_of_a_good_output_pass);
  RUN_TEST(test_an_output_that_does_not_move_has_not_answered);
  RUN_TEST(test_levels_out_of_order_or_too_close_fail);
  RUN_TEST(test_a_step_needs_a_quarter_of_its_nominal_height);
  RUN_TEST(test_the_spread_of_readings);
  RUN_TEST(test_a_reading_has_moved_when_it_left_the_spread_of_a_steady_level);
  RUN_TEST(test_a_flip_flop_that_follows_the_input_passes);
  RUN_TEST(test_a_flip_flop_that_is_never_set_has_not_answered);
  RUN_TEST(test_a_flip_flop_that_does_not_follow_fails);
  RUN_TEST(test_the_bits_of_a_pattern_that_came_back_wrong);
  RUN_TEST(test_a_run_in_which_every_judged_step_passed_is_a_pass);
  RUN_TEST(test_one_failed_step_fails_the_run);
  RUN_TEST(test_a_run_in_which_nothing_answered_is_inconclusive);
  RUN_TEST(test_when_one_part_answers_a_part_that_does_not_is_a_fault);
  RUN_TEST(test_whether_anything_came_back_through_the_cable);
  RUN_TEST(test_a_step_that_builds_on_a_loop_follows_that_loop);
  RUN_TEST(test_the_summary_names_each_step_that_did_not_pass);
  RUN_TEST(test_counts_as_millivolts);
  return UNITY_END();
}
