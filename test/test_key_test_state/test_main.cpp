// What the keyboard tester knows about each key (M1TestHarness/KeyTestState.h).
//
// The tester used to light a key for 500 ms after its press and to learn of
// keys only through changes. A key held down went dark again while it was
// still held, and a key that was already closed when the screen opened - the
// classic stuck key - never produced a change: it looked like a key nobody
// had pressed yet. The state is now what the keys are, not what they did.
#include <stdint.h>
#include <string.h>
#include <unity.h>

#include "KeyTestState.h"

using KeyTest::Look;
using KeyTest::SharedLine;

void setUp() {}
void tearDown() {}

namespace {

const uint8_t NOTHING_CLOSED[8] = {0, 0, 0, 0, 0, 0, 0, 0};

KeyTest::State started() {
  KeyTest::State state;
  state.begin(NOTHING_CLOSED);
  return state;
}

// Presses and releases every key except those in `skip` (by row, one mask each).
void pressAllBut(KeyTest::State& state, const uint8_t skip[8]) {
  for (uint8_t row = 0; row < 8; row++) {
    for (uint8_t column = 0; column < 8; column++) {
      if (KeyboardLayout::hasKeyAt(row, column) && !(skip[row] & (1 << column))) {
        state.press(row, column);
        state.release(row, column);
      }
    }
  }
}

}  // namespace

void test_a_key_is_down_for_as_long_as_it_is_held() {
  KeyTest::State state = started();
  TEST_ASSERT_TRUE(Look::UNTESTED == state.look(0, 1));
  state.press(0, 1);
  // However often it is looked at: there is no timer that ends this.
  for (int i = 0; i < 1000; i++) {
    TEST_ASSERT_TRUE(Look::DOWN == state.look(0, 1));
  }
  TEST_ASSERT_TRUE(state.anyDown());
  state.release(0, 1);
  TEST_ASSERT_TRUE(Look::TESTED == state.look(0, 1));
  TEST_ASSERT_FALSE(state.anyDown());
}

void test_press_says_whether_the_key_is_new() {
  KeyTest::State state = started();
  TEST_ASSERT_TRUE(state.press(4, 1));
  state.release(4, 1);
  TEST_ASSERT_FALSE(state.press(4, 1));  // pressed before
}

void test_a_key_closed_at_entry_is_shown_without_any_event() {
  KeyTest::State state;
  const uint8_t rows[8] = {0x02, 0, 0, 0, 0, 0, 0, 0x01};  // A and SHIFT
  state.begin(rows);
  TEST_ASSERT_TRUE(Look::CLOSED_AT_ENTRY == state.look(0, 1));
  TEST_ASSERT_TRUE(Look::CLOSED_AT_ENTRY == state.look(7, 0));
  TEST_ASSERT_TRUE(Look::UNTESTED == state.look(0, 2));
  TEST_ASSERT_EQUAL_UINT8(2, state.closedAtEntryCount());
  TEST_ASSERT_EQUAL_HEX8(0x02, state.closedAtEntry(0));
  TEST_ASSERT_TRUE(state.anyDown());
  // Not counted as tested: nobody has seen it open.
  TEST_ASSERT_EQUAL_UINT8(0, state.testedCount());
}

// A data line held high closes its position in every row, the positions
// without a key among them: only keys are counted.
void test_positions_without_a_key_are_not_counted_as_keys_closed() {
  KeyTest::State state;
  const uint8_t rows[8] = {0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80};
  state.begin(rows);
  uint8_t keys = 0;
  for (uint8_t row = 0; row < KeyboardLayout::ROWS; row++) {
    keys = (uint8_t)(keys + (KeyboardLayout::hasKeyAt(row, 7) ? 1 : 0));
  }
  TEST_ASSERT_TRUE(keys < 8);
  TEST_ASSERT_EQUAL_UINT8(keys, state.closedAtEntryCount());
}

void test_a_key_closed_at_entry_clears_when_it_is_released() {
  KeyTest::State state;
  const uint8_t rows[8] = {0x02, 0, 0, 0, 0, 0, 0, 0};
  state.begin(rows);
  state.release(0, 1);
  // It has been seen closed and seen open: it works.
  TEST_ASSERT_TRUE(Look::TESTED == state.look(0, 1));
  TEST_ASSERT_EQUAL_UINT8(0, state.closedAtEntryCount());
  TEST_ASSERT_EQUAL_UINT8(1, state.testedCount());
  TEST_ASSERT_FALSE(state.anyDown());
}

void test_a_stuck_key_stays_marked_whatever_else_is_pressed() {
  KeyTest::State state;
  const uint8_t rows[8] = {0, 0, 0x10, 0, 0, 0, 0, 0};  // T
  state.begin(rows);
  const uint8_t skip[8] = {0, 0, 0x10, 0, 0, 0, 0, 0};
  pressAllBut(state, skip);
  TEST_ASSERT_TRUE(Look::CLOSED_AT_ENTRY == state.look(2, 4));
  TEST_ASSERT_EQUAL_UINT8(51, state.testedCount());
}

void test_every_position_closed_is_not_a_keyboard_fault() {
  KeyTest::State state;
  const uint8_t rows[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  state.begin(rows);
  TEST_ASSERT_TRUE(state.everyPositionClosedAtEntry());
  const uint8_t some[8] = {0xFF, 0xFF, 0xFF, 0x07, 0xFF, 0xFF, 0xFF, 0x01};  // all 52 keys
  state.begin(some);
  TEST_ASSERT_FALSE(state.everyPositionClosedAtEntry());
}

void test_begin_starts_over() {
  KeyTest::State state = started();
  state.press(1, 1);
  state.begin(NOTHING_CLOSED);
  TEST_ASSERT_TRUE(Look::UNTESTED == state.look(1, 1));
  TEST_ASSERT_EQUAL_UINT8(0, state.testedCount());
}

void test_reset_forgets_what_was_pressed_but_not_what_is_down() {
  KeyTest::State state;
  const uint8_t rows[8] = {0x02, 0, 0, 0, 0, 0, 0, 0};
  state.begin(rows);
  state.press(1, 0);
  state.press(1, 1);
  state.release(1, 1);
  state.resetProgress();
  TEST_ASSERT_TRUE(Look::CLOSED_AT_ENTRY == state.look(0, 1));  // still closed
  TEST_ASSERT_TRUE(Look::DOWN == state.look(1, 0));             // still held
  TEST_ASSERT_TRUE(Look::UNTESTED == state.look(1, 1));
  state.release(1, 0);
  TEST_ASSERT_TRUE(Look::TESTED == state.look(1, 0));  // seen down and released since
}

void test_progress_counts_keys_not_matrix_positions() {
  KeyTest::State state = started();
  TEST_ASSERT_EQUAL_UINT8(52, KeyTest::State::keyCount());
  state.press(3, 5);  // no key there: a glitch, not progress
  TEST_ASSERT_EQUAL_UINT8(0, state.testedCount());
  const uint8_t skip[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  pressAllBut(state, skip);
  TEST_ASSERT_EQUAL_UINT8(52, state.testedCount());
}

void test_a_changed_key_is_due_for_drawing_until_the_pass_is_over() {
  KeyTest::State state = started();
  TEST_ASSERT_FALSE(state.isDirty(7, 0));
  state.press(7, 0);  // SHIFT: one position, two keys in the drawing
  TEST_ASSERT_TRUE(state.isDirty(7, 0));
  TEST_ASSERT_TRUE(state.isDirty(7, 0));  // the second key of the same position sees it too
  TEST_ASSERT_TRUE(state.anyDirty());
  state.clearDirty();
  TEST_ASSERT_FALSE(state.isDirty(7, 0));
  TEST_ASSERT_FALSE(state.anyDirty());
  state.release(7, 0);
  TEST_ASSERT_TRUE(state.isDirty(7, 0));
}

void test_summary_lists_the_keys_not_pressed_by_row() {
  KeyTest::State state = started();
  const uint8_t skip[8] = {0, 0, 0, 0x07, 0, 0, 0xC1, 0};  // X Y Z; ENT RT SP
  pressAllBut(state, skip);
  TEST_ASSERT_EQUAL_UINT8(46, state.testedCount());
  TEST_ASSERT_EQUAL_HEX8(0x07, state.notPressed(3));
  TEST_ASSERT_EQUAL_HEX8(0xC1, state.notPressed(6));
  TEST_ASSERT_EQUAL_HEX8(0x00, state.notPressed(0));
  // Positions without a key are never "not pressed".
  TEST_ASSERT_EQUAL_HEX8(0x00, state.notPressed(7));

  char text[KeyTest::ROW_LABELS_SIZE];
  KeyTest::formatLabels(3, state.notPressed(3), text);
  TEST_ASSERT_EQUAL_STRING("X Y Z", text);
  KeyTest::formatLabels(6, state.notPressed(6), text);
  TEST_ASSERT_EQUAL_STRING("ENT RT SP", text);
  KeyTest::formatLabels(6, 0xFF, text);
  TEST_ASSERT_EQUAL_STRING("ENT CLR BRK UP DN LF RT SP", text);
  TEST_ASSERT_TRUE(strlen(text) < KeyTest::ROW_LABELS_SIZE);
  KeyTest::formatLabels(0, 0x00, text);
  TEST_ASSERT_EQUAL_STRING("", text);
  // Row 3 has three keys; the other five positions have no name.
  KeyTest::formatLabels(3, 0xFF, text);
  TEST_ASSERT_EQUAL_STRING("X Y Z", text);
}

void test_keys_not_pressed_that_share_a_row_point_at_that_row() {
  KeyTest::State state = started();
  const uint8_t skip[8] = {0, 0xFF, 0, 0, 0, 0, 0, 0};  // all of row 1
  pressAllBut(state, skip);
  uint8_t index = 99;
  TEST_ASSERT_TRUE(SharedLine::ROW == state.notPressedShare(index));
  TEST_ASSERT_EQUAL_UINT8(1, index);
}

void test_keys_not_pressed_that_share_a_column_point_at_that_data_bit() {
  KeyTest::State state = started();
  // Column 2 of every row that has a key there: B J R Z 2 : BRK.
  const uint8_t skip[8] = {0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0};
  pressAllBut(state, skip);
  uint8_t index = 99;
  TEST_ASSERT_TRUE(SharedLine::COLUMN == state.notPressedShare(index));
  TEST_ASSERT_EQUAL_UINT8(2, index);
}

void test_no_shared_line_for_scattered_keys_a_single_key_or_none() {
  uint8_t index = 99;

  KeyTest::State scattered = started();
  const uint8_t skipScattered[8] = {0x01, 0, 0x08, 0, 0, 0, 0, 0};
  pressAllBut(scattered, skipScattered);
  TEST_ASSERT_TRUE(SharedLine::NONE == scattered.notPressedShare(index));

  // One key is in a row and in a column: it points at neither.
  KeyTest::State single = started();
  const uint8_t skipSingle[8] = {0x01, 0, 0, 0, 0, 0, 0, 0};
  pressAllBut(single, skipSingle);
  TEST_ASSERT_TRUE(SharedLine::NONE == single.notPressedShare(index));

  KeyTest::State all = started();
  const uint8_t skipNone[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  pressAllBut(all, skipNone);
  TEST_ASSERT_TRUE(SharedLine::NONE == all.notPressedShare(index));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_a_key_is_down_for_as_long_as_it_is_held);
  RUN_TEST(test_press_says_whether_the_key_is_new);
  RUN_TEST(test_a_key_closed_at_entry_is_shown_without_any_event);
  RUN_TEST(test_positions_without_a_key_are_not_counted_as_keys_closed);
  RUN_TEST(test_a_key_closed_at_entry_clears_when_it_is_released);
  RUN_TEST(test_a_stuck_key_stays_marked_whatever_else_is_pressed);
  RUN_TEST(test_every_position_closed_is_not_a_keyboard_fault);
  RUN_TEST(test_begin_starts_over);
  RUN_TEST(test_reset_forgets_what_was_pressed_but_not_what_is_down);
  RUN_TEST(test_progress_counts_keys_not_matrix_positions);
  RUN_TEST(test_a_changed_key_is_due_for_drawing_until_the_pass_is_over);
  RUN_TEST(test_summary_lists_the_keys_not_pressed_by_row);
  RUN_TEST(test_keys_not_pressed_that_share_a_row_point_at_that_row);
  RUN_TEST(test_keys_not_pressed_that_share_a_column_point_at_that_data_bit);
  RUN_TEST(test_no_shared_line_for_scattered_keys_a_single_key_or_none);
  return UNITY_END();
}
