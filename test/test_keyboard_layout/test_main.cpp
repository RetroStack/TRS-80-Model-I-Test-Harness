// The keyboard tables (M1TestHarness/KeyboardLayout.h).
//
// The keyboard tester draws the keyboard from two tables: what each position
// of the key matrix is, and where each key sits on the machine. A wrong entry
// in the second would light up the wrong key on screen. The drawing used to
// be five tables of labels and five of matrix positions; the labels it had
// are written out here, and the table has to produce them.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "KeyboardLayout.h"

void setUp() {}
void tearDown() {}

namespace {

// The keyboard, row by row, as the labels that are drawn.
const char* const ROW_1[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", ":", "-", "BRK"};
const char* const ROW_2[] = {"UP", "Q", "W", "E", "R", "T",  "Y",
                             "U",  "I", "O", "P", "@", "LF", "RT"};
const char* const ROW_3[] = {"DN", "A", "S", "D", "F", "G", "H", "J", "K", "L", ";", "ENT", "CLR"};
const char* const ROW_4[] = {"SHF", "Z", "X", "C", "V", "B", "N", "M", ",", ".", "/", "SHF"};
const char* const ROW_5[] = {"SPACE"};

void assertRow(uint8_t index, const char* const* labels, uint8_t count, uint8_t offsetEighths) {
  const KeyboardLayout::DrawnRow row = KeyboardLayout::drawnRow(index);
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(count, row.count, "keys in the row");
  TEST_ASSERT_EQUAL_UINT8_MESSAGE(offsetEighths, row.offsetEighths, "how far the row is set in");
  for (uint8_t i = 0; i < count; i++) {
    char label[KeyboardLayout::DRAWN_LABEL_SIZE];
    KeyboardLayout::copyDrawnLabel(KeyboardLayout::drawnKey((uint8_t)(row.first + i)), label);
    TEST_ASSERT_EQUAL_STRING(labels[i], label);
  }
}

}  // namespace

void test_the_five_rows_of_the_drawing() {
  TEST_ASSERT_EQUAL_UINT8(5, KeyboardLayout::DRAWN_ROW_COUNT);
  // Set in by eighths of a key: 1 1/8, 0, 1/2, 1/2 and 4 1/2 keys.
  assertRow(0, ROW_1, 13, 9);
  assertRow(1, ROW_2, 14, 0);
  assertRow(2, ROW_3, 13, 4);
  assertRow(3, ROW_4, 12, 4);
  assertRow(4, ROW_5, 1, 36);
}

void test_the_rows_follow_each_other_and_use_every_entry() {
  uint8_t next = 0;
  for (uint8_t i = 0; i < KeyboardLayout::DRAWN_ROW_COUNT; i++) {
    const KeyboardLayout::DrawnRow row = KeyboardLayout::drawnRow(i);
    TEST_ASSERT_EQUAL_UINT8(next, row.first);
    next = (uint8_t)(next + row.count);
  }
  TEST_ASSERT_EQUAL_UINT8(KeyboardLayout::DRAWN_KEY_COUNT, next);
  TEST_ASSERT_EQUAL_UINT8(sizeof(KeyboardLayout::DRAWN_KEYS), KeyboardLayout::DRAWN_KEY_COUNT);
}

void test_every_key_of_the_matrix_is_drawn_and_nothing_else() {
  uint8_t drawn[8][8];
  memset(drawn, 0, sizeof(drawn));
  for (uint8_t i = 0; i < KeyboardLayout::DRAWN_KEY_COUNT; i++) {
    const uint8_t key = KeyboardLayout::drawnKey(i);
    drawn[KeyboardLayout::rowOf(key)][KeyboardLayout::columnOf(key)]++;
  }
  uint8_t keys = 0;
  for (uint8_t row = 0; row < 8; row++) {
    for (uint8_t column = 0; column < 8; column++) {
      char message[48];
      if (!KeyboardLayout::hasKeyAt(row, column)) {
        snprintf(message, sizeof(message), "row %u column %u: no key there", row, column);
        TEST_ASSERT_EQUAL_UINT8_MESSAGE(0, drawn[row][column], message);
        continue;
      }
      keys++;
      // SHIFT is one position and two keys.
      const uint8_t expected = (row == 7 && column == 0) ? 2 : 1;
      snprintf(message, sizeof(message), "row %u column %u", row, column);
      TEST_ASSERT_EQUAL_UINT8_MESSAGE(expected, drawn[row][column], message);
    }
  }
  TEST_ASSERT_EQUAL_UINT8(52, keys);
}

void test_matrix_positions() {
  char label[KeyboardLayout::LABEL_SIZE];
  KeyboardLayout::copyLabel(0, 0, label);
  TEST_ASSERT_EQUAL_STRING("@", label);
  KeyboardLayout::copyLabel(3, 2, label);
  TEST_ASSERT_EQUAL_STRING("Z", label);
  KeyboardLayout::copyLabel(6, 0, label);
  TEST_ASSERT_EQUAL_STRING("ENT", label);
  KeyboardLayout::copyLabel(6, 7, label);
  TEST_ASSERT_EQUAL_STRING("SP", label);  // in the matrix view; the drawing says SPACE
  KeyboardLayout::copyLabel(7, 0, label);
  TEST_ASSERT_EQUAL_STRING("SHF", label);
  TEST_ASSERT_FALSE(KeyboardLayout::hasKeyAt(3, 3));
  TEST_ASSERT_FALSE(KeyboardLayout::hasKeyAt(7, 1));
  TEST_ASSERT_TRUE(KeyboardLayout::hasKeyAt(5, 7));
}

void test_each_row_is_read_at_its_own_address_line() {
  TEST_ASSERT_EQUAL_HEX16(0x3801, KeyboardLayout::rowAddress(0));
  TEST_ASSERT_EQUAL_HEX16(0x3802, KeyboardLayout::rowAddress(1));
  TEST_ASSERT_EQUAL_HEX16(0x3840, KeyboardLayout::rowAddress(6));
  TEST_ASSERT_EQUAL_HEX16(0x3880, KeyboardLayout::rowAddress(7));
}

void test_a_key_packs_its_row_and_column() {
  for (uint8_t row = 0; row < 8; row++) {
    for (uint8_t column = 0; column < 8; column++) {
      const uint8_t key = KeyboardLayout::keyAt(row, column);
      TEST_ASSERT_EQUAL_UINT8(row, KeyboardLayout::rowOf(key));
      TEST_ASSERT_EQUAL_UINT8(column, KeyboardLayout::columnOf(key));
    }
  }
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_the_five_rows_of_the_drawing);
  RUN_TEST(test_the_rows_follow_each_other_and_use_every_entry);
  RUN_TEST(test_every_key_of_the_matrix_is_drawn_and_nothing_else);
  RUN_TEST(test_matrix_positions);
  RUN_TEST(test_each_row_is_read_at_its_own_address_line);
  RUN_TEST(test_a_key_packs_its_row_and_column);
  return UNITY_END();
}
