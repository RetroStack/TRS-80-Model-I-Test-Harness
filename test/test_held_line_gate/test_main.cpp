// HeldLineGate's decision: the second press a screen asks for before it
// drives a line the last Bus Check found held.
//
// The first press with a line held asks and arms the window; a second press
// on the same item while it is open goes ahead. Any other press ends the
// question. The stick that asked, still pushed, does not answer.
#include <stdint.h>
#include <unity.h>

#include "HeldLineGate.h"

using Press = HeldLineGate::Press;

void setUp() {}
void tearDown() {}

namespace {

const bool HELD = true;
const bool FREE = false;

// pressIsDeliberate(), as decide() asks it.
bool aButton() {
  return true;  // a button, or the stick at rest
}
bool theStickStillPushed() {
  return false;
}
bool (*const BUTTON)() = aButton;
bool (*const STICK)() = theStickStillPushed;

void assertPress(Press expected, Press actual) {
  TEST_ASSERT_EQUAL_UINT8((uint8_t)expected, (uint8_t)actual);
}

}  // namespace

void test_nothing_held_opens_at_once() {
  HeldLineGate gate;
  assertPress(Press::GO, gate.decide(3, FREE, BUTTON, 1000));
  TEST_ASSERT_FALSE(gate.waitsOn(3));
}

void test_a_held_line_asks_first_and_the_second_press_opens() {
  HeldLineGate gate;
  assertPress(Press::ASKED, gate.decide(3, HELD, BUTTON, 1000));
  TEST_ASSERT_TRUE(gate.waitsOn(3));
  TEST_ASSERT_FALSE(gate.waitsOn(4));
  assertPress(Press::GO, gate.decide(3, HELD, BUTTON, 1000 + ConfirmWindow::WINDOW_MS - 1));
  TEST_ASSERT_FALSE(gate.waitsOn(3));
  // Answered: the next press asks again.
  assertPress(Press::ASKED, gate.decide(3, HELD, BUTTON, 5000));
}

void test_a_second_press_after_the_window_asks_again() {
  HeldLineGate gate;
  assertPress(Press::ASKED, gate.decide(0, HELD, BUTTON, 1000));
  assertPress(Press::ASKED, gate.decide(0, HELD, BUTTON, 1000 + ConfirmWindow::WINDOW_MS));
  TEST_ASSERT_TRUE(gate.waitsOn(0));
}

void test_a_press_on_another_item_ends_the_question() {
  HeldLineGate gate;
  assertPress(Press::ASKED, gate.decide(3, HELD, BUTTON, 1000));
  // Another row that drives the line asks for itself...
  assertPress(Press::ASKED, gate.decide(5, HELD, BUTTON, 1100));
  TEST_ASSERT_FALSE(gate.waitsOn(3));
  TEST_ASSERT_TRUE(gate.waitsOn(5));
  // ...and one that does not drive it opens, and ends the question too.
  assertPress(Press::GO, gate.decide(6, FREE, BUTTON, 1200));
  TEST_ASSERT_FALSE(gate.waitsOn(5));
  assertPress(Press::ASKED, gate.decide(5, HELD, BUTTON, 1300));
}

void test_the_stick_that_asked_does_not_answer() {
  HeldLineGate gate;
  assertPress(Press::ASKED, gate.decide(3, HELD, STICK, 1000));
  assertPress(Press::IGNORED, gate.decide(3, HELD, STICK, 1100));
  TEST_ASSERT_TRUE(gate.waitsOn(3));  // still asking
  assertPress(Press::GO, gate.decide(3, HELD, BUTTON, 1200));
}

void test_the_stick_after_the_window_asks_again() {
  HeldLineGate gate;
  assertPress(Press::ASKED, gate.decide(3, HELD, STICK, 1000));
  assertPress(Press::ASKED, gate.decide(3, HELD, STICK, 1000 + ConfirmWindow::WINDOW_MS));
}

void test_a_line_let_go_opens_without_asking() {
  // The next Bus Check found the line free: the question no longer stands.
  HeldLineGate gate;
  assertPress(Press::ASKED, gate.decide(3, HELD, BUTTON, 1000));
  assertPress(Press::GO, gate.decide(4, FREE, BUTTON, 1100));
  assertPress(Press::GO, gate.decide(3, FREE, BUTTON, 1200));
}

void test_the_window_across_the_wrap_of_millis() {
  HeldLineGate gate;
  assertPress(Press::ASKED, gate.decide(1, HELD, BUTTON, 0xFFFFFF00UL));
  assertPress(Press::GO, gate.decide(1, HELD, BUTTON, 0x00000100UL));
}

void test_an_unanswered_question_lapses_once_with_its_window() {
  // The row says "Again?" while the window is open; once it has lapsed the
  // screen draws it again without, and a press asks again.
  HeldLineGate gate;
  assertPress(Press::ASKED, gate.decide(3, HELD, BUTTON, 1000));
  TEST_ASSERT_FALSE(gate.lapsed(1000 + ConfirmWindow::WINDOW_MS - 1));
  TEST_ASSERT_TRUE(gate.waitsOn(3));
  TEST_ASSERT_TRUE(gate.lapsed(1000 + ConfirmWindow::WINDOW_MS));
  TEST_ASSERT_FALSE(gate.waitsOn(3));
  TEST_ASSERT_FALSE(gate.lapsed(1000 + ConfirmWindow::WINDOW_MS + 1));
  assertPress(Press::ASKED, gate.decide(3, HELD, BUTTON, 1000 + ConfirmWindow::WINDOW_MS + 2));
}

void test_an_answered_or_unasked_question_never_lapses() {
  HeldLineGate gate;
  TEST_ASSERT_FALSE(gate.lapsed(1000000UL));
  assertPress(Press::ASKED, gate.decide(3, HELD, BUTTON, 1000));
  assertPress(Press::GO, gate.decide(3, HELD, BUTTON, 2000));
  TEST_ASSERT_FALSE(gate.lapsed(1000 + 10 * ConfirmWindow::WINDOW_MS));
}

void test_a_question_lapses_across_the_wrap_of_millis() {
  HeldLineGate gate;
  assertPress(Press::ASKED, gate.decide(1, HELD, BUTTON, 0xFFFFFF00UL));
  TEST_ASSERT_FALSE(gate.lapsed(0x00000100UL));
  TEST_ASSERT_TRUE(gate.lapsed((uint32_t)(0xFFFFFF00UL + ConfirmWindow::WINDOW_MS)));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_nothing_held_opens_at_once);
  RUN_TEST(test_a_held_line_asks_first_and_the_second_press_opens);
  RUN_TEST(test_a_second_press_after_the_window_asks_again);
  RUN_TEST(test_a_press_on_another_item_ends_the_question);
  RUN_TEST(test_the_stick_that_asked_does_not_answer);
  RUN_TEST(test_the_stick_after_the_window_asks_again);
  RUN_TEST(test_a_line_let_go_opens_without_asking);
  RUN_TEST(test_the_window_across_the_wrap_of_millis);
  RUN_TEST(test_an_unanswered_question_lapses_once_with_its_window);
  RUN_TEST(test_an_answered_or_unasked_question_never_lapses);
  RUN_TEST(test_a_question_lapses_across_the_wrap_of_millis);
  return UNITY_END();
}
