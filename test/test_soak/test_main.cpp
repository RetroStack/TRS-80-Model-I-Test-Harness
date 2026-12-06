// The soak's bookkeeping (Soak.h): which laps count, when the failing ones
// ended, and a progress line every ten minutes.
#include <stdint.h>
#include <unity.h>

#include "Soak.h"

void setUp() {}
void tearDown() {}

namespace {

uint32_t minutes(uint32_t m) {
  return m * Soak::MS_PER_MINUTE;
}

}  // namespace

void test_laps_without_a_failure_pass() {
  Soak::Laps laps;
  laps.clear();
  laps.lapEnded(false, minutes(3));
  laps.lapEnded(false, minutes(6));
  TEST_ASSERT_EQUAL_UINT16(2, laps.done);
  TEST_ASSERT_EQUAL_UINT16(0, laps.failing);
  TEST_ASSERT_FALSE(laps.failed());
}

// One failing lap fails the soak, whatever the others found; the first and
// the last failing minute say whether it came warm or now and then.
void test_one_failing_lap_fails_it_and_is_placed_in_time() {
  Soak::Laps laps;
  laps.clear();
  laps.lapEnded(false, minutes(4));
  laps.lapEnded(true, minutes(8) + 30000);
  laps.lapEnded(false, minutes(12));
  laps.lapEnded(true, minutes(41));
  TEST_ASSERT_EQUAL_UINT16(4, laps.done);
  TEST_ASSERT_EQUAL_UINT16(2, laps.failing);
  TEST_ASSERT_EQUAL_UINT16(8, laps.firstMinute);
  TEST_ASSERT_EQUAL_UINT16(41, laps.lastMinute);
  TEST_ASSERT_TRUE(laps.failed());
}

void test_a_progress_line_every_ten_minutes_and_not_between() {
  Soak::Laps laps;
  laps.clear();
  TEST_ASSERT_FALSE(laps.reportDue(minutes(0)));
  TEST_ASSERT_FALSE(laps.reportDue(minutes(9) + 59000));
  TEST_ASSERT_TRUE(laps.reportDue(minutes(10)));
  TEST_ASSERT_FALSE(laps.reportDue(minutes(10) + 1));
  TEST_ASSERT_FALSE(laps.reportDue(minutes(19)));
  // A long lap can pass a mark: one line, and the next mark is the next ten.
  TEST_ASSERT_TRUE(laps.reportDue(minutes(34)));
  TEST_ASSERT_FALSE(laps.reportDue(minutes(39)));
  TEST_ASSERT_TRUE(laps.reportDue(minutes(40)));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_laps_without_a_failure_pass);
  RUN_TEST(test_one_failing_lap_fails_it_and_is_placed_in_time);
  RUN_TEST(test_a_progress_line_every_ten_minutes_and_not_between);
  return UNITY_END();
}
