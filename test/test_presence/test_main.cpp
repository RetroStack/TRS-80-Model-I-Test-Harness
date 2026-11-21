// Whether a Model I is running at the other end of the cable: the bus check
// listens to RAS* and RD* before it touches anything.
//
// A running Z80 starts a memory cycle every few microseconds, so both lines
// change between almost any two looks at them. A machine that is off, or a
// cable that is not plugged in, leaves them where they are - or lets them
// drift once or twice.
#include <stdint.h>
#include <unity.h>

#include "Presence.h"

void setUp() {}
void tearDown() {}

namespace {

// Two lines, each HIGH for `high` looks and LOW for `low` looks in turn; a
// period of 0 looks is a line that stays at `level`.
struct Lines {
  uint16_t rasPeriod;
  uint16_t rdPeriod;
  bool level;
  uint32_t rasLooks;
  uint32_t rdLooks;

  Lines(uint16_t rasPeriod_, uint16_t rdPeriod_, bool level_ = false)
      : rasPeriod(rasPeriod_), rdPeriod(rdPeriod_), level(level_), rasLooks(0), rdLooks(0) {}

  bool ras() {
    const uint32_t n = rasLooks++;
    return rasPeriod == 0 ? level : ((n / rasPeriod) % 2) == 0;
  }
  bool rd() {
    const uint32_t n = rdLooks++;
    return rdPeriod == 0 ? level : ((n / rdPeriod) % 2) == 0;
  }
};

}  // namespace

void test_every_look_is_counted_and_every_change_is_an_edge() {
  Lines lines(1, 2);  // RAS* changes at every look, RD* at every second one
  const Presence::Activity activity = Presence::listen(lines, 100);
  TEST_ASSERT_EQUAL_UINT16(100, activity.samples);
  TEST_ASSERT_EQUAL_UINT16(99, activity.rasEdges);  // between 100 looks
  TEST_ASSERT_EQUAL_UINT16(49, activity.rdEdges);
  TEST_ASSERT_EQUAL_UINT32(100, lines.rasLooks);  // and it looked exactly that often
  TEST_ASSERT_EQUAL_UINT32(100, lines.rdLooks);
}

void test_a_running_machine_is_seen() {
  Lines lines(1, 3);
  TEST_ASSERT_TRUE(Presence::running(Presence::listen(lines, Presence::SAMPLES)));
}

void test_lines_that_stay_where_they_are_are_no_machine() {
  Lines low(0, 0, false);  // off: the unpowered buffers hold the lines down
  TEST_ASSERT_FALSE(Presence::running(Presence::listen(low, Presence::SAMPLES)));
  Lines high(0, 0, true);
  TEST_ASSERT_FALSE(Presence::running(Presence::listen(high, Presence::SAMPLES)));
}

void test_a_line_that_drifts_a_few_times_is_no_machine() {
  // Not plugged in: an open input follows the mains, a change or two in the
  // time the check listens.
  Lines drifting(Presence::SAMPLES / 3, Presence::SAMPLES / 2);
  const Presence::Activity activity = Presence::listen(drifting, Presence::SAMPLES);
  TEST_ASSERT_TRUE(activity.rasEdges > 0 && activity.rasEdges < Presence::MIN_EDGES);
  TEST_ASSERT_FALSE(Presence::running(activity));
}

void test_one_line_that_moves_is_enough() {
  // RAS* broken on the way, RD* alive: the machine runs, and the line that
  // does not move is what the checks that follow are there to find.
  Lines rdOnly(0, 2);
  TEST_ASSERT_TRUE(Presence::running(Presence::listen(rdOnly, Presence::SAMPLES)));
  Lines rasOnly(2, 0);
  TEST_ASSERT_TRUE(Presence::running(Presence::listen(rasOnly, Presence::SAMPLES)));
}

void test_the_limit_is_the_number_of_edges() {
  Presence::Activity activity = {Presence::SAMPLES, 0, 0};
  activity.rasEdges = Presence::MIN_EDGES - 1;
  TEST_ASSERT_FALSE(Presence::running(activity));
  activity.rasEdges = Presence::MIN_EDGES;
  TEST_ASSERT_TRUE(Presence::running(activity));
}

void test_too_few_looks_see_nothing() {
  Lines lines(1, 1);
  Presence::Activity activity = Presence::listen(lines, 0);
  TEST_ASSERT_EQUAL_UINT16(0, activity.rasEdges);
  TEST_ASSERT_EQUAL_UINT32(0, lines.rasLooks);
  activity = Presence::listen(lines, 1);
  TEST_ASSERT_EQUAL_UINT16(0, activity.rasEdges);  // one look has nothing to differ from
  TEST_ASSERT_FALSE(Presence::running(activity));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_every_look_is_counted_and_every_change_is_an_edge);
  RUN_TEST(test_a_running_machine_is_seen);
  RUN_TEST(test_lines_that_stay_where_they_are_are_no_machine);
  RUN_TEST(test_a_line_that_drifts_a_few_times_is_no_machine);
  RUN_TEST(test_one_line_that_moves_is_enough);
  RUN_TEST(test_the_limit_is_the_number_of_edges);
  RUN_TEST(test_too_few_looks_see_nothing);
  return UNITY_END();
}
