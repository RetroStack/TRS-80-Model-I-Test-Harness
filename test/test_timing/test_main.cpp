// OneShotTimer: the timer behind the boot screens' "continue by itself".
//
// millis() is a 32-bit counter on the target and wraps after 49.7 days. The
// timer has to give the same answers across that wrap, and on a host whose
// unsigned long is 64 bits wide.
#include <stdint.h>
#include <unity.h>

#include "Timing.h"

void setUp() {}
void tearDown() {}

void test_unarmed_timer_is_never_due() {
  OneShotTimer timer;
  TEST_ASSERT_FALSE(timer.isArmed());
  TEST_ASSERT_FALSE(timer.due(0));
  TEST_ASSERT_FALSE(timer.due(0xFFFFFFFFUL));
}

void test_due_exactly_when_the_delay_has_passed() {
  OneShotTimer timer;
  timer.arm(1000, 5000);
  TEST_ASSERT_TRUE(timer.isArmed());
  TEST_ASSERT_FALSE(timer.due(1000));
  TEST_ASSERT_FALSE(timer.due(5999));
  TEST_ASSERT_TRUE(timer.due(6000));
}

void test_due_only_once() {
  // The caller switches screens on the first true; a second one would act on
  // a screen that no longer exists.
  OneShotTimer timer;
  timer.arm(0, 100);
  TEST_ASSERT_TRUE(timer.due(100));
  TEST_ASSERT_FALSE(timer.isArmed());
  TEST_ASSERT_FALSE(timer.due(101));
  TEST_ASSERT_FALSE(timer.due(1000000UL));
}

void test_cancel_stops_a_pending_timer() {
  OneShotTimer timer;
  timer.arm(0, 100);
  timer.cancel();
  TEST_ASSERT_FALSE(timer.isArmed());
  TEST_ASSERT_FALSE(timer.due(100));
  TEST_ASSERT_FALSE(timer.due(100000UL));
}

void test_correct_across_the_millis_rollover() {
  // Armed 256 ms before the counter wraps, with a 5 s delay.
  OneShotTimer timer;
  timer.arm(0xFFFFFF00UL, 5000);
  TEST_ASSERT_FALSE(timer.due(0xFFFFFFFFUL));  // 255 ms later
  TEST_ASSERT_FALSE(timer.due(0x00000000UL));  // 256 ms later, wrapped
  TEST_ASSERT_FALSE(timer.due(0x00001287UL));  // 4999 ms later
  TEST_ASSERT_TRUE(timer.due(0x00001288UL));   // 5000 ms later
}

void test_elapsed_across_the_rollover() {
  TEST_ASSERT_FALSE(Timing::elapsed(0x00000010UL, 0xFFFFFFF0UL, 33));
  TEST_ASSERT_TRUE(Timing::elapsed(0x00000010UL, 0xFFFFFFF0UL, 32));
  TEST_ASSERT_TRUE(Timing::elapsed(500, 500, 0));
}

void test_reload_interval_just_before_the_rollover() {
  // The video mirror reloads at most every 500 ms. Written as
  // `loadTime + 500 < now`, a load 256 ms before the wrap would be due at
  // once (the sum wraps to a small number) and on every sweep after it.
  const uint32_t loadTime = 0xFFFFFF00UL;
  TEST_ASSERT_FALSE(Timing::elapsed(0xFFFFFF10UL, loadTime, 500));  // 16 ms later
  TEST_ASSERT_FALSE(Timing::elapsed(0x000000F3UL, loadTime, 500));  // 499 ms later
  TEST_ASSERT_TRUE(Timing::elapsed(0x000000F4UL, loadTime, 500));   // 500 ms later
}

void test_rearming_restarts_the_delay() {
  OneShotTimer timer;
  timer.arm(0, 100);
  timer.arm(90, 100);
  TEST_ASSERT_FALSE(timer.due(100));
  TEST_ASSERT_TRUE(timer.due(190));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_unarmed_timer_is_never_due);
  RUN_TEST(test_due_exactly_when_the_delay_has_passed);
  RUN_TEST(test_due_only_once);
  RUN_TEST(test_cancel_stops_a_pending_timer);
  RUN_TEST(test_correct_across_the_millis_rollover);
  RUN_TEST(test_elapsed_across_the_rollover);
  RUN_TEST(test_reload_interval_just_before_the_rollover);
  RUN_TEST(test_rearming_restarts_the_delay);
  return UNITY_END();
}
