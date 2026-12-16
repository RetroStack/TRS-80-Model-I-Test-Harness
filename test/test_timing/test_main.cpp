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
  // The caller switches screens on the first true; a second one would ask
  // for the next screen again.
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

// The boot screens' progress bar counts the wait down with this
// (autoForwardIfDue(), AutoForward.cpp): empty at the start, full when the
// screen goes on, empty again once nothing is pending.
void test_percent_follows_the_wait_and_is_zero_when_nothing_is_pending() {
  OneShotTimer timer;
  TEST_ASSERT_EQUAL_UINT8(0, timer.percent(1000));  // not armed
  timer.arm(1000, 5000);
  TEST_ASSERT_EQUAL_UINT8(0, timer.percent(1000));
  TEST_ASSERT_EQUAL_UINT8(4, timer.percent(1249));  // rounded down
  TEST_ASSERT_EQUAL_UINT8(50, timer.percent(3500));
  TEST_ASSERT_EQUAL_UINT8(99, timer.percent(5999));
  TEST_ASSERT_EQUAL_UINT8(100, timer.percent(6000));
  TEST_ASSERT_EQUAL_UINT8(100, timer.percent(9000));  // due, and not yet asked
  TEST_ASSERT_TRUE(timer.due(9000));
  TEST_ASSERT_EQUAL_UINT8(0, timer.percent(9001));  // gone on
  timer.arm(10000, 5000);
  timer.cancel();
  TEST_ASSERT_EQUAL_UINT8(0, timer.percent(12500));  // cancelled
}

void test_percent_is_kept_across_the_rollover() {
  OneShotTimer timer;
  timer.arm(0xFFFFF63CUL, 5000);                      // 2500 ms before the counter wraps
  TEST_ASSERT_EQUAL_UINT8(50, timer.percent(0));      // 2500 ms later, wrapped
  TEST_ASSERT_EQUAL_UINT8(100, timer.percent(2500));  // 5000 ms later
}

void test_rearming_restarts_the_delay() {
  OneShotTimer timer;
  timer.arm(0, 100);
  timer.arm(90, 100);
  TEST_ASSERT_FALSE(timer.due(100));
  TEST_ASSERT_TRUE(timer.due(190));
}

// An input that is reported on every pass of the main loop while it lasts -
// a joystick held to one side - is acted on at once, and then at a rate a
// person can follow.
void test_a_repeating_input_is_let_through_once_per_interval() {
  RepeatGuard guard;
  TEST_ASSERT_TRUE(guard.accept(1000, 250));   // the first report: at once
  TEST_ASSERT_FALSE(guard.accept(1001, 250));  // the passes that follow
  TEST_ASSERT_FALSE(guard.accept(1249, 250));
  TEST_ASSERT_TRUE(guard.accept(1250, 250));  // held: again after the interval
  TEST_ASSERT_FALSE(guard.accept(1251, 250));
  TEST_ASSERT_TRUE(guard.accept(1500, 250));
}

void test_the_first_input_is_let_through_whenever_it_comes() {
  RepeatGuard early;
  TEST_ASSERT_TRUE(early.accept(0, 250));  // right after power-on
  RepeatGuard late;
  TEST_ASSERT_TRUE(late.accept(100, 250));  // less than an interval after it
}

void test_the_repeat_interval_is_kept_across_the_rollover() {
  RepeatGuard guard;
  TEST_ASSERT_TRUE(guard.accept(0xFFFFFF9CUL, 250));   // 100 ms before the counter wraps
  TEST_ASSERT_FALSE(guard.accept(0xFFFFFFFFUL, 250));  // 99 ms later
  TEST_ASSERT_FALSE(guard.accept(149, 250));           // 249 ms later, past the wrap
  TEST_ASSERT_TRUE(guard.accept(150, 250));            // 250 ms later
}

// ConfirmWindow: the second press of "press again within 3 s".

void test_a_window_is_open_from_its_press_until_it_lapses() {
  ConfirmWindow window;
  TEST_ASSERT_FALSE(window.isOpen(0));
  window.arm(1000);
  TEST_ASSERT_TRUE(window.isOpen(1000));
  TEST_ASSERT_TRUE(window.isOpen(1000 + ConfirmWindow::WINDOW_MS - 1));
  TEST_ASSERT_FALSE(window.isOpen(1000 + ConfirmWindow::WINDOW_MS));
}

void test_a_lapsed_window_says_so_once_and_is_then_not_armed() {
  ConfirmWindow window;
  window.arm(1000);
  TEST_ASSERT_FALSE(window.lapsed(1000 + ConfirmWindow::WINDOW_MS - 1));
  TEST_ASSERT_TRUE(window.isArmed());
  TEST_ASSERT_TRUE(window.lapsed(1000 + ConfirmWindow::WINDOW_MS));
  TEST_ASSERT_FALSE(window.isArmed());
  TEST_ASSERT_FALSE(window.lapsed(1000 + ConfirmWindow::WINDOW_MS + 1));
}

void test_an_answered_window_neither_stays_open_nor_lapses() {
  ConfirmWindow window;
  window.arm(1000);
  window.close();
  TEST_ASSERT_FALSE(window.isOpen(1001));
  TEST_ASSERT_FALSE(window.lapsed(1000 + ConfirmWindow::WINDOW_MS));
}

void test_a_press_after_the_lapse_asks_again() {
  ConfirmWindow window;
  window.arm(1000);
  const uint32_t later = 1000 + ConfirmWindow::WINDOW_MS + 500;
  TEST_ASSERT_FALSE(window.isOpen(later));
  window.arm(later);
  TEST_ASSERT_TRUE(window.isOpen(later + 1));
}

void test_the_window_is_kept_across_the_rollover() {
  ConfirmWindow window;
  const uint32_t start = 0xFFFFFF00UL;
  window.arm(start);
  TEST_ASSERT_TRUE(window.isOpen(0x00000100UL));  // 512 ms later
  TEST_ASSERT_FALSE(window.lapsed(0x00000100UL));
  TEST_ASSERT_TRUE(window.lapsed(start + ConfirmWindow::WINDOW_MS));  // wraps past 0
}

// ConfirmWindow::press(): what one press does to the question. Whether the
// press is deliberate (pressIsDeliberate()) is asked of a press that would
// answer, and of no other.

namespace {

uint8_t deliberateAsked = 0;

bool aButton() {
  deliberateAsked++;
  return true;
}

bool theStickStillPushed() {
  deliberateAsked++;
  return false;
}

void assertConfirm(Confirm expected, Confirm actual) {
  TEST_ASSERT_EQUAL_UINT8((uint8_t)expected, (uint8_t)actual);
}

}  // namespace

void test_the_first_press_asks_and_arms_the_window() {
  ConfirmWindow window;
  deliberateAsked = 0;
  assertConfirm(Confirm::ASKED, window.press(1000, aButton));
  TEST_ASSERT_TRUE(window.isArmed());
  TEST_ASSERT_TRUE(window.isOpen(1000 + ConfirmWindow::WINDOW_MS - 1));
  TEST_ASSERT_EQUAL_UINT8(0, deliberateAsked);  // nothing to answer: not asked
}

void test_a_second_press_while_open_confirms_and_closes() {
  ConfirmWindow window;
  window.press(1000, aButton);
  assertConfirm(Confirm::CONFIRMED, window.press(1000 + ConfirmWindow::WINDOW_MS - 1, aButton));
  TEST_ASSERT_FALSE(window.isArmed());
  TEST_ASSERT_FALSE(window.lapsed(1000 + ConfirmWindow::WINDOW_MS));
  // Answered: the next press asks again.
  assertConfirm(Confirm::ASKED, window.press(1000 + ConfirmWindow::WINDOW_MS, aButton));
}

void test_the_stick_still_pushed_does_not_answer() {
  ConfirmWindow window;
  window.press(1000, aButton);
  deliberateAsked = 0;
  assertConfirm(Confirm::IGNORED, window.press(1500, theStickStillPushed));
  TEST_ASSERT_EQUAL_UINT8(1, deliberateAsked);
  TEST_ASSERT_TRUE(window.isOpen(1500));  // still asking, from the first press
  TEST_ASSERT_TRUE(window.lapsed(1000 + ConfirmWindow::WINDOW_MS));
}

void test_a_press_once_the_window_has_lapsed_asks_again() {
  ConfirmWindow window;
  window.press(1000, aButton);
  const uint32_t later = 1000 + ConfirmWindow::WINDOW_MS;
  assertConfirm(Confirm::ASKED, window.press(later, aButton));
  TEST_ASSERT_TRUE(window.isOpen(later + ConfirmWindow::WINDOW_MS - 1));
  assertConfirm(Confirm::CONFIRMED, window.press(later + 1, aButton));
}

void test_whether_a_press_is_deliberate_is_not_asked_while_closed() {
  ConfirmWindow window;
  deliberateAsked = 0;
  assertConfirm(Confirm::ASKED, window.press(1000, theStickStillPushed));  // the stick asks
  TEST_ASSERT_EQUAL_UINT8(0, deliberateAsked);
  window.close();
  assertConfirm(Confirm::ASKED, window.press(1001, theStickStillPushed));
  TEST_ASSERT_EQUAL_UINT8(0, deliberateAsked);
}

// PendingChoice: the same question about one option of one item.

void test_only_the_same_option_of_the_same_item_answers() {
  PendingChoice pending;
  TEST_ASSERT_FALSE(pending.answers(3, 1, 0));
  TEST_ASSERT_FALSE(pending.waitsOn(3));
  pending.arm(3, 1, 1000);
  TEST_ASSERT_TRUE(pending.waitsOn(3));
  TEST_ASSERT_TRUE(pending.waitsOn(3, 1));
  TEST_ASSERT_FALSE(pending.waitsOn(3, 2));
  TEST_ASSERT_FALSE(pending.waitsOn(4));
  TEST_ASSERT_TRUE(pending.answers(3, 1, 1000 + ConfirmWindow::WINDOW_MS - 1));
  TEST_ASSERT_FALSE(pending.answers(3, 2, 1001));  // another option of the same row
  TEST_ASSERT_FALSE(pending.answers(4, 1, 1001));  // the same option of another row
  TEST_ASSERT_FALSE(pending.answers(3, 1, 1000 + ConfirmWindow::WINDOW_MS));  // too late
}

void test_a_closed_choice_is_about_nothing() {
  PendingChoice pending;
  pending.arm(2, 0, 1000);
  pending.close();
  TEST_ASSERT_FALSE(pending.waitsOn(2));
  TEST_ASSERT_FALSE(pending.answers(2, 0, 1001));
  TEST_ASSERT_FALSE(pending.lapsed(1000 + ConfirmWindow::WINDOW_MS));
}

void test_a_lapsed_choice_says_so_once_and_waits_on_nothing() {
  PendingChoice pending;
  pending.arm(5, 2, 1000);
  TEST_ASSERT_FALSE(pending.lapsed(1000 + ConfirmWindow::WINDOW_MS - 1));
  TEST_ASSERT_TRUE(pending.waitsOn(5));
  TEST_ASSERT_TRUE(pending.lapsed(1000 + ConfirmWindow::WINDOW_MS));
  TEST_ASSERT_FALSE(pending.waitsOn(5));
  TEST_ASSERT_FALSE(pending.lapsed(1000 + ConfirmWindow::WINDOW_MS + 1));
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
  RUN_TEST(test_percent_follows_the_wait_and_is_zero_when_nothing_is_pending);
  RUN_TEST(test_percent_is_kept_across_the_rollover);
  RUN_TEST(test_rearming_restarts_the_delay);
  RUN_TEST(test_a_repeating_input_is_let_through_once_per_interval);
  RUN_TEST(test_the_first_input_is_let_through_whenever_it_comes);
  RUN_TEST(test_the_repeat_interval_is_kept_across_the_rollover);
  RUN_TEST(test_a_window_is_open_from_its_press_until_it_lapses);
  RUN_TEST(test_a_lapsed_window_says_so_once_and_is_then_not_armed);
  RUN_TEST(test_an_answered_window_neither_stays_open_nor_lapses);
  RUN_TEST(test_a_press_after_the_lapse_asks_again);
  RUN_TEST(test_the_window_is_kept_across_the_rollover);
  RUN_TEST(test_the_first_press_asks_and_arms_the_window);
  RUN_TEST(test_a_second_press_while_open_confirms_and_closes);
  RUN_TEST(test_the_stick_still_pushed_does_not_answer);
  RUN_TEST(test_a_press_once_the_window_has_lapsed_asks_again);
  RUN_TEST(test_whether_a_press_is_deliberate_is_not_asked_while_closed);
  RUN_TEST(test_only_the_same_option_of_the_same_item_answers);
  RUN_TEST(test_a_closed_choice_is_about_nothing);
  RUN_TEST(test_a_lapsed_choice_says_so_once_and_waits_on_nothing);
  return UNITY_END();
}
