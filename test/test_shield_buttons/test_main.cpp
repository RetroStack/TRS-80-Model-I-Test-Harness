// The shield test: which buttons are down, which have been seen down, and
// when MENU leaves a screen whose job it is to show that MENU works.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "Paging.h"
#include "Panels.h"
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
  TEST_ASSERT_TRUE(ShieldButtons::update(state, bit(ShieldButtons::UP), bit(ShieldButtons::UP)));
  TEST_ASSERT_EQUAL_HEX8(bit(ShieldButtons::UP), state.down);
  TEST_ASSERT_EQUAL_HEX8(bit(ShieldButtons::UP), state.seen);

  TEST_ASSERT_TRUE(ShieldButtons::update(state, 0, 0));  // let go: a change to show
  TEST_ASSERT_EQUAL_HEX8(0, state.down);
  TEST_ASSERT_EQUAL_HEX8(bit(ShieldButtons::UP), state.seen);
}

void test_the_same_levels_again_are_no_change() {
  State state;
  ShieldButtons::update(state, bit(ShieldButtons::LEFT), bit(ShieldButtons::LEFT));
  TEST_ASSERT_FALSE(
      ShieldButtons::update(state, bit(ShieldButtons::LEFT), bit(ShieldButtons::LEFT)));
  ShieldButtons::update(state, 0, 0);
  TEST_ASSERT_FALSE(ShieldButtons::update(state, 0, 0));
}

void test_two_buttons_at_once_are_both_seen() {
  State state;
  ShieldButtons::update(state, (uint8_t)(bit(ShieldButtons::LEFT) | bit(ShieldButtons::RIGHT)),
                        (uint8_t)(bit(ShieldButtons::LEFT) | bit(ShieldButtons::RIGHT)));
  TEST_ASSERT_EQUAL_UINT8(2, ShieldButtons::count(state.seen));
  TEST_ASSERT_EQUAL_UINT8(2, ShieldButtons::count(state.down));
}

void test_all_six_seen() {
  State state;
  for (uint8_t button = 0; button < ShieldButtons::COUNT; button++) {
    TEST_ASSERT_FALSE(ShieldButtons::allSeen(state));
    ShieldButtons::update(state, (uint8_t)(1 << button), (uint8_t)(1 << button));
  }
  TEST_ASSERT_TRUE(ShieldButtons::allSeen(state));
  TEST_ASSERT_EQUAL_UINT8(6, ShieldButtons::count(state.seen));
  TEST_ASSERT_EQUAL_HEX8(0, ShieldButtons::missing(state));
}

void test_levels_that_are_no_button_are_ignored() {
  State state;
  ShieldButtons::update(state, 0xC0, 0xC0);  // bits 6 and 7 are no button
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
  ShieldButtons::update(state, bit(ShieldButtons::MENU), bit(ShieldButtons::MENU));
  ShieldButtons::update(state, bit(ShieldButtons::SELECT), bit(ShieldButtons::SELECT));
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

// A level that went down after the library's poll is not shown, and starts
// no redraw: the redraw would hold the loop past the press, and the library
// would never see it. Once the library has taken the press it shows.
void test_a_level_the_library_has_not_taken_waits_for_it() {
  State state;
  TEST_ASSERT_FALSE(ShieldButtons::update(state, bit(ShieldButtons::SELECT), 0));
  TEST_ASSERT_EQUAL_HEX8(0, state.down);
  TEST_ASSERT_EQUAL_HEX8(0, state.seen);
  TEST_ASSERT_TRUE(
      ShieldButtons::update(state, bit(ShieldButtons::SELECT), bit(ShieldButtons::SELECT)));
  TEST_ASSERT_EQUAL_HEX8(bit(ShieldButtons::SELECT), state.down);
  TEST_ASSERT_EQUAL_HEX8(bit(ShieldButtons::SELECT), state.seen);
}

// Taken, the button shows down for as long as its level says so: the
// library hands a press over once.
void test_a_button_taken_shows_down_until_it_is_let_go() {
  State state;
  ShieldButtons::update(state, bit(ShieldButtons::UP), bit(ShieldButtons::UP));
  TEST_ASSERT_FALSE(ShieldButtons::update(state, bit(ShieldButtons::UP), 0));
  TEST_ASSERT_EQUAL_HEX8(bit(ShieldButtons::UP), state.down);
  TEST_ASSERT_TRUE(ShieldButtons::update(state, 0, 0));
  TEST_ASSERT_EQUAL_HEX8(0, state.down);
}

// A press the library took and that was let go before the screen read the
// levels is seen all the same.
void test_a_press_let_go_before_the_read_is_seen() {
  State state;
  TEST_ASSERT_TRUE(ShieldButtons::update(state, 0, bit(ShieldButtons::LEFT)));
  TEST_ASSERT_EQUAL_HEX8(0, state.down);
  TEST_ASSERT_EQUAL_HEX8(bit(ShieldButtons::LEFT), state.seen);
}

namespace {

const ShieldButtons::Stick NO_STICK = {false, 0, false};

// The small form, its lines joined by '|'.
const char* smallForm(const State& state, const ShieldButtons::Stick& stick) {
  static char form[ShieldButtons::SMALL_LINES * ShieldButtons::SMALL_LINE_SIZE + 1];
  form[0] = '\0';
  for (uint8_t line = 0; line < ShieldButtons::smallLineCount(state, stick); line++) {
    char text[ShieldButtons::SMALL_LINE_SIZE];
    ShieldButtons::smallLine(state, stick, line, text);
    if (line > 0) {
      strcat(form, "|");
    }
    strcat(form, text);
  }
  return form;
}

State stateOf(uint8_t down, uint8_t seen) {
  State state;
  state.down = down;
  state.seen = (uint8_t)(seen | down);
  return state;
}

}  // namespace

// The longest state: nothing seen, every name not yet seen, the stick held
// down-right with its button down - six lines, the stick's tally among them.
void test_the_small_form_at_its_longest() {
  const ShieldButtons::Stick stick = {true, 8, true};
  TEST_ASSERT_EQUAL_STRING(
      "Down: -|Seen 0 of 6, not yet:|M SEL UP DN LT RT|Stick: down-right +|Stick seen: 0 of "
      "9|MENU twice: back.",
      smallForm(State(), stick));
}

void test_the_small_form_once_all_six_are_seen() {
  TEST_ASSERT_EQUAL_STRING(
      "Down: UP RT|All six buttons seen.|Stick: none|MENU twice: back.",
      smallForm(stateOf((uint8_t)(bit(ShieldButtons::UP) | bit(ShieldButtons::RIGHT)),
                        ShieldButtons::ALL),
                NO_STICK));
  TEST_ASSERT_EQUAL_STRING("Down: all six|All six buttons seen.|Stick: none|MENU twice: back.",
                           smallForm(stateOf(ShieldButtons::ALL, ShieldButtons::ALL), NO_STICK));
}

void test_the_small_form_counts_what_was_seen() {
  const ShieldButtons::Stick centre = {true, 0, false};
  State state = stateOf(bit(ShieldButtons::SELECT), bit(ShieldButtons::MENU));
  state.stickSeen = ShieldButtons::STICK_BUTTON | 0x05;  // the button, left and up
  TEST_ASSERT_EQUAL_STRING(
      "Down: SEL|Seen 2 of 6, not yet:|UP DN LT RT|Stick: centre|Stick seen: 3 of 9|MENU twice: "
      "back.",
      smallForm(state, centre));
}

// ---------------------------------------------------------------------------
// The joystick's tally
// ---------------------------------------------------------------------------

// Each direction the stick is held in counts once, and so does its button;
// centre is no part of it, and a stick that was not found counts nothing.
void test_the_stick_tally_counts_each_direction_and_the_button_once() {
  State state;
  const ShieldButtons::Stick centre = {true, 0, false};
  TEST_ASSERT_FALSE(ShieldButtons::update(state, centre));
  TEST_ASSERT_EQUAL_UINT8(0, ShieldButtons::stickCount(state));
  const ShieldButtons::Stick up = {true, 3, false};
  TEST_ASSERT_TRUE(ShieldButtons::update(state, up));
  TEST_ASSERT_FALSE_MESSAGE(ShieldButtons::update(state, up), "seen once is enough");
  const ShieldButtons::Stick downRightPressed = {true, 8, true};
  TEST_ASSERT_TRUE(ShieldButtons::update(state, downRightPressed));
  TEST_ASSERT_EQUAL_UINT8(3, ShieldButtons::stickCount(state));
  TEST_ASSERT_EQUAL_HEX16(ShieldButtons::STICK_BUTTON | 0x84, state.stickSeen);
  const ShieldButtons::Stick absent = {false, 1, true};
  TEST_ASSERT_FALSE_MESSAGE(ShieldButtons::update(state, absent), "no stick found, nothing read");
  const ShieldButtons::Stick beyond = {true, ShieldButtons::DIRECTION_COUNT, false};
  TEST_ASSERT_FALSE(ShieldButtons::update(state, beyond));
  for (uint8_t direction = 1; direction < ShieldButtons::DIRECTION_COUNT; direction++) {
    const ShieldButtons::Stick held = {true, direction, false};
    ShieldButtons::update(state, held);
  }
  TEST_ASSERT_EQUAL_UINT8(ShieldButtons::STICK_PARTS, ShieldButtons::stickCount(state));
  TEST_ASSERT_EQUAL_HEX16(ShieldButtons::STICK_ALL, state.stickSeen);
}

// What the log names of the stick when Shield Test closes: the parts not
// seen, by the names the screen shows, "all" for none seen.
void test_the_parts_of_the_stick_not_seen_are_named() {
  State state;
  char names[ShieldButtons::STICK_NAMES_SIZE];
  ShieldButtons::formatStickMissing(state, names);
  TEST_ASSERT_EQUAL_STRING("all", names);
  state.stickSeen = 0x0F;  // left, right, up, down
  ShieldButtons::formatStickMissing(state, names);
  TEST_ASSERT_EQUAL_STRING("up-left up-right down-left down-right button", names);
  state.stickSeen = (uint16_t)(ShieldButtons::STICK_ALL & ~ShieldButtons::STICK_BUTTON);
  ShieldButtons::formatStickMissing(state, names);
  TEST_ASSERT_EQUAL_STRING("button", names);
  state.stickSeen = ShieldButtons::STICK_ALL;
  ShieldButtons::formatStickMissing(state, names);
  TEST_ASSERT_EQUAL_STRING("-", names);
}

// Whatever was seen, the names fit their buffer whole, and Shield Test's
// line stays within the 100 characters of conventions 3.3: eight missing,
// "up" seen, is the longest, exactly 100.
void test_every_tally_of_the_stick_fits_the_log_line() {
  uint16_t longest = 0;
  for (uint16_t seen = 0; seen <= ShieldButtons::STICK_ALL; seen++) {
    State state;
    state.stickSeen = seen;
    char names[ShieldButtons::STICK_NAMES_SIZE + 8];
    memset(names, 'x', sizeof(names));
    ShieldButtons::formatStickMissing(state, names);
    TEST_ASSERT_TRUE(strlen(names) < ShieldButtons::STICK_NAMES_SIZE);
    char line[160];
    snprintf(line, sizeof(line), "Shield: joystick seen=%u of %u, not seen: %s",
             ShieldButtons::stickCount(state), ShieldButtons::STICK_PARTS, names);
    TEST_ASSERT_TRUE_MESSAGE(strlen(line) <= 100, line);
    longest = strlen(line) > longest ? (uint16_t)strlen(line) : longest;
  }
  TEST_ASSERT_EQUAL_UINT16(100, longest);
}

// Every state there is - what is down among what was seen, without a stick
// and with one in each direction, its button up and down, none of it, some
// or all of it seen - fits 21 columns and SMALL_LINES lines, which a 128x64
// page in auto-clear holds (Paging::pageLines(), Panels.h).
void test_every_state_of_the_small_form_fits_a_128x64_page() {
  const Panels::Panel& oled = Panels::ALL[Panels::OLED];
  TEST_ASSERT_EQUAL_UINT8(ShieldButtons::SMALL_COLUMNS, 21);
  TEST_ASSERT_EQUAL_UINT8(6, ShieldButtons::SMALL_LINES);
  TEST_ASSERT_TRUE(
      ShieldButtons::SMALL_LINES <=
      Paging::pageLines(Panels::content(oled).height, Panels::chromeOf(oled).footerHeight, true));
  static const uint16_t tallies[] = {0, 0x0F, ShieldButtons::STICK_ALL};
  uint8_t mostLines = 0;
  uint16_t states = 0;
  for (uint8_t seen = 0; seen <= ShieldButtons::ALL; seen++) {
    for (uint8_t down = 0; down <= ShieldButtons::ALL; down++) {
      if ((down & ~seen) != 0) {
        continue;  // a button down has been seen
      }
      for (uint8_t direction = 0; direction <= ShieldButtons::DIRECTION_COUNT; direction++) {
        for (uint8_t pressed = 0; pressed < 2; pressed++) {
          for (uint8_t tally = 0; tally < 3; tally++) {
            const ShieldButtons::Stick stick = {direction < ShieldButtons::DIRECTION_COUNT,
                                                direction, pressed != 0};
            State state = stateOf(down, seen);
            state.stickSeen = tallies[tally];
            const uint8_t lines = ShieldButtons::smallLineCount(state, stick);
            TEST_ASSERT_TRUE(lines <= ShieldButtons::SMALL_LINES);
            mostLines = lines > mostLines ? lines : mostLines;
            for (uint8_t line = 0; line < lines; line++) {
              char text[ShieldButtons::SMALL_LINE_SIZE + 8];
              memset(text, 'x', sizeof(text));
              ShieldButtons::smallLine(state, stick, line, text);
              TEST_ASSERT_TRUE(strlen(text) >= 1);
              TEST_ASSERT_TRUE(strlen(text) <= ShieldButtons::SMALL_COLUMNS);
            }
            states++;
          }
        }
      }
    }
  }
  TEST_ASSERT_EQUAL_UINT16(729 * 20 * 3, states);  // 3^6 pairs, 20 sticks, 3 tallies
  TEST_ASSERT_EQUAL_UINT8(ShieldButtons::SMALL_LINES, mostLines);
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
  RUN_TEST(test_a_level_the_library_has_not_taken_waits_for_it);
  RUN_TEST(test_a_button_taken_shows_down_until_it_is_let_go);
  RUN_TEST(test_a_press_let_go_before_the_read_is_seen);
  RUN_TEST(test_the_small_form_at_its_longest);
  RUN_TEST(test_the_small_form_once_all_six_are_seen);
  RUN_TEST(test_the_small_form_counts_what_was_seen);
  RUN_TEST(test_the_stick_tally_counts_each_direction_and_the_button_once);
  RUN_TEST(test_the_parts_of_the_stick_not_seen_are_named);
  RUN_TEST(test_every_tally_of_the_stick_fits_the_log_line);
  RUN_TEST(test_every_state_of_the_small_form_fits_a_128x64_page);
  return UNITY_END();
}
