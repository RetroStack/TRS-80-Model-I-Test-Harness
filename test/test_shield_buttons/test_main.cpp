// The shield test: which buttons are down, which have been seen down, and
// when MENU leaves a screen whose job it is to show that MENU works.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "ShieldButtons.h"

using ShieldButtons::State;

void setUp() {}
void tearDown() {}

namespace {

uint8_t bit(ShieldButtons::Button button) {
  return (uint8_t)(1 << button);
}

}  // namespace

void test_nothing_is_down_and_nothing_seen_at_first() {
  State state;
  TEST_ASSERT_EQUAL_HEX8(0, state.down);
  TEST_ASSERT_EQUAL_HEX8(0, state.seen);
  TEST_ASSERT_EQUAL_UINT8(0, ShieldButtons::count(state.seen));
  TEST_ASSERT_FALSE(ShieldButtons::allSeen(state));
}

void test_a_button_that_goes_down_is_down_and_stays_seen() {
  State state;
  TEST_ASSERT_TRUE(ShieldButtons::update(state, bit(ShieldButtons::UP)));
  TEST_ASSERT_EQUAL_HEX8(bit(ShieldButtons::UP), state.down);
  TEST_ASSERT_EQUAL_HEX8(bit(ShieldButtons::UP), state.seen);

  TEST_ASSERT_TRUE(ShieldButtons::update(state, 0));  // let go: a change to show
  TEST_ASSERT_EQUAL_HEX8(0, state.down);
  TEST_ASSERT_EQUAL_HEX8(bit(ShieldButtons::UP), state.seen);
}

void test_the_same_levels_again_are_no_change() {
  State state;
  ShieldButtons::update(state, bit(ShieldButtons::LEFT));
  TEST_ASSERT_FALSE(ShieldButtons::update(state, bit(ShieldButtons::LEFT)));
  ShieldButtons::update(state, 0);
  TEST_ASSERT_FALSE(ShieldButtons::update(state, 0));
}

void test_two_buttons_at_once_are_both_seen() {
  State state;
  ShieldButtons::update(state, (uint8_t)(bit(ShieldButtons::LEFT) | bit(ShieldButtons::RIGHT)));
  TEST_ASSERT_EQUAL_UINT8(2, ShieldButtons::count(state.seen));
  TEST_ASSERT_EQUAL_UINT8(2, ShieldButtons::count(state.down));
}

void test_all_six_seen() {
  State state;
  for (uint8_t button = 0; button < ShieldButtons::COUNT; button++) {
    TEST_ASSERT_FALSE(ShieldButtons::allSeen(state));
    ShieldButtons::update(state, (uint8_t)(1 << button));
  }
  TEST_ASSERT_TRUE(ShieldButtons::allSeen(state));
  TEST_ASSERT_EQUAL_UINT8(6, ShieldButtons::count(state.seen));
  TEST_ASSERT_EQUAL_HEX8(0, ShieldButtons::missing(state));
}

void test_levels_that_are_no_button_are_ignored() {
  State state;
  ShieldButtons::update(state, 0xC0);  // bits 6 and 7 are no button
  TEST_ASSERT_EQUAL_HEX8(0, state.down);
  TEST_ASSERT_EQUAL_HEX8(0, state.seen);
}

void test_the_buttons_are_named_as_the_footers_name_them() {
  char text[ShieldButtons::NAMES_SIZE];
  ShieldButtons::formatNames(0, text);
  TEST_ASSERT_EQUAL_STRING("-", text);
  ShieldButtons::formatNames(bit(ShieldButtons::MENU), text);
  TEST_ASSERT_EQUAL_STRING("M", text);
  ShieldButtons::formatNames((uint8_t)(bit(ShieldButtons::UP) | bit(ShieldButtons::RIGHT)), text);
  TEST_ASSERT_EQUAL_STRING("UP RT", text);
  ShieldButtons::formatNames(ShieldButtons::ALL, text);
  TEST_ASSERT_EQUAL_STRING("M SEL UP DN LT RT", text);
  TEST_ASSERT_EQUAL_UINT(ShieldButtons::NAMES_SIZE - 1, strlen(text));  // the longest there is
}

void test_what_is_missing_is_what_has_not_been_seen() {
  State state;
  ShieldButtons::update(state, bit(ShieldButtons::MENU));
  ShieldButtons::update(state, bit(ShieldButtons::SELECT));
  char text[ShieldButtons::NAMES_SIZE];
  ShieldButtons::formatNames(ShieldButtons::missing(state), text);
  TEST_ASSERT_EQUAL_STRING("UP DN LT RT", text);
}

void test_menu_leaves_on_its_second_press() {
  // The first press is the test of the button; it must not also end it.
  State state;
  TEST_ASSERT_FALSE(ShieldButtons::menuLeaves(state));
  TEST_ASSERT_TRUE(ShieldButtons::menuLeaves(state));
  TEST_ASSERT_TRUE(ShieldButtons::menuLeaves(state));  // and every press after it
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_nothing_is_down_and_nothing_seen_at_first);
  RUN_TEST(test_a_button_that_goes_down_is_down_and_stays_seen);
  RUN_TEST(test_the_same_levels_again_are_no_change);
  RUN_TEST(test_two_buttons_at_once_are_both_seen);
  RUN_TEST(test_all_six_seen);
  RUN_TEST(test_levels_that_are_no_button_are_ignored);
  RUN_TEST(test_the_buttons_are_named_as_the_footers_name_them);
  RUN_TEST(test_what_is_missing_is_what_has_not_been_seen);
  RUN_TEST(test_menu_leaves_on_its_second_press);
  return UNITY_END();
}
