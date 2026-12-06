// The keyboard test's evidence for the ledger (KeyboardEvidence.h): a row
// or column passes when a key of it went down, and fails only when the
// operator ticks it on the Done page as pressed through - a key simply not
// pressed is never a fault.
#include <stdint.h>
#include <unity.h>

#include "KeyboardEvidence.h"

void setUp() {}
void tearDown() {}

using KeyboardEvidence::DonePage;
using KeyboardEvidence::Lines;
using KeyboardEvidence::Seen;

namespace {

KeyTest::State fresh() {
  KeyTest::State keys;
  const uint8_t rows[KeyboardLayout::ROWS] = {0};
  keys.begin(rows);
  return keys;
}

void pressAndRelease(KeyTest::State& keys, uint8_t row, uint8_t column) {
  keys.press(row, column);
  keys.release(row, column);
}

// Every key of the keyboard pressed but those of one row, or one column.
KeyTest::State allBut(bool row, uint8_t line) {
  KeyTest::State keys = fresh();
  for (uint8_t r = 0; r < KeyboardLayout::ROWS; r++) {
    for (uint8_t c = 0; c < KeyboardLayout::COLUMNS; c++) {
      if (KeyboardLayout::hasKeyAt(r, c) && (row ? r != line : c != line)) {
        pressAndRelease(keys, r, c);
      }
    }
  }
  return keys;
}

}  // namespace

// Every row has keys, and so does every column.
void test_every_row_and_every_column_has_keys() {
  TEST_ASSERT_EQUAL_HEX8(0xFF, KeyboardEvidence::rowsWithKeys());
  TEST_ASSERT_EQUAL_HEX8(0xFF, KeyboardEvidence::columnsWithKeys());
}

// One key down: its row and its column are seen, and nothing else.
void test_one_key_shows_its_row_and_its_column() {
  KeyTest::State keys = fresh();
  pressAndRelease(keys, 2, 5);
  const Seen seen = KeyboardEvidence::seenIn(keys);
  TEST_ASSERT_EQUAL_HEX8(0x04, seen.rows);
  TEST_ASSERT_EQUAL_HEX8(0x20, seen.columns);
}

// A key held when the test began counts once it has come up: it has been
// seen both ways.
void test_a_key_closed_at_entry_counts_once_it_opens() {
  KeyTest::State keys;
  uint8_t rows[KeyboardLayout::ROWS] = {0};
  rows[1] = 0x01;
  keys.begin(rows);
  TEST_ASSERT_EQUAL_HEX8(0x00, KeyboardEvidence::seenIn(keys).rows);
  keys.release(1, 0);
  TEST_ASSERT_EQUAL_HEX8(0x02, KeyboardEvidence::seenIn(keys).rows);
}

// A whole row that never answered: the Done page lists that row and no
// column - every column was seen in the other rows.
void test_a_dead_row_is_the_one_line_listed() {
  const KeyTest::State keys = allBut(true, 3);
  DonePage page;
  page.begin(KeyboardEvidence::seenIn(keys));
  TEST_ASSERT_EQUAL_UINT8(1, page.count());
  bool isRow = false;
  uint8_t index = 0;
  TEST_ASSERT_TRUE(page.lineAt(0, isRow, index));
  TEST_ASSERT_TRUE(isRow);
  TEST_ASSERT_EQUAL_UINT8(3, index);
  TEST_ASSERT_FALSE(page.lineAt(1, isRow, index));
}

// The same for a column.
void test_a_dead_column_is_the_one_line_listed() {
  const KeyTest::State keys = allBut(false, 6);
  DonePage page;
  page.begin(KeyboardEvidence::seenIn(keys));
  TEST_ASSERT_EQUAL_UINT8(1, page.count());
  bool isRow = true;
  uint8_t index = 0;
  TEST_ASSERT_TRUE(page.lineAt(0, isRow, index));
  TEST_ASSERT_FALSE(isRow);
  TEST_ASSERT_EQUAL_UINT8(6, index);
}

// Not ticked, the dead row says nothing: it passes nothing and fails
// nothing. Ticked, it fails; the rows and columns seen pass.
void test_a_dead_line_fails_only_once_ticked() {
  const KeyTest::State keys = allBut(true, 3);
  const Seen seen = KeyboardEvidence::seenIn(keys);
  DonePage page;
  page.begin(seen);
  Lines lines = KeyboardEvidence::linesOf(seen, page);
  TEST_ASSERT_EQUAL_HEX8(0xF7, lines.rowsPassed);
  TEST_ASSERT_EQUAL_HEX8(0xFF, lines.columnsPassed);
  TEST_ASSERT_EQUAL_HEX8(0x00, lines.rowsFailed);
  TEST_ASSERT_EQUAL_HEX8(0x00, lines.columnsFailed);
  page.tick();
  TEST_ASSERT_TRUE(page.ticked(0));
  lines = KeyboardEvidence::linesOf(seen, page);
  TEST_ASSERT_EQUAL_HEX8(0x08, lines.rowsFailed);
  page.tick();  // and back
  TEST_ASSERT_EQUAL_HEX8(0x00, KeyboardEvidence::linesOf(seen, page).rowsFailed);
}

// Few keys pressed: many lines listed, rows first; the cursor moves over
// them and stops at both ends; only the line ticked fails.
void test_the_cursor_walks_the_lines_and_ticks_one() {
  KeyTest::State keys = fresh();
  pressAndRelease(keys, 0, 1);  // row 0, column 1
  const Seen seen = KeyboardEvidence::seenIn(keys);
  DonePage page;
  page.begin(seen);
  TEST_ASSERT_EQUAL_UINT8(14, page.count());  // 7 rows, 7 columns
  page.move(-1);
  TEST_ASSERT_EQUAL_UINT8(0, page.cursor);
  for (uint8_t i = 0; i < 20; i++) {
    page.move(1);
  }
  TEST_ASSERT_EQUAL_UINT8(13, page.cursor);
  page.tick();  // the last line: column 7
  const Lines lines = KeyboardEvidence::linesOf(seen, page);
  TEST_ASSERT_EQUAL_HEX8(0x00, lines.rowsFailed);
  TEST_ASSERT_EQUAL_HEX8(0x80, lines.columnsFailed);
}

// Nothing pressed and nothing ticked: nothing to record.
void test_nothing_pressed_and_nothing_ticked_records_nothing() {
  const KeyTest::State keys = fresh();
  const Seen seen = KeyboardEvidence::seenIn(keys);
  DonePage page;
  page.begin(seen);
  TEST_ASSERT_TRUE(KeyboardEvidence::linesOf(seen, page).empty());
  page.tick();
  TEST_ASSERT_FALSE(KeyboardEvidence::linesOf(seen, page).empty());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_every_row_and_every_column_has_keys);
  RUN_TEST(test_one_key_shows_its_row_and_its_column);
  RUN_TEST(test_a_key_closed_at_entry_counts_once_it_opens);
  RUN_TEST(test_a_dead_row_is_the_one_line_listed);
  RUN_TEST(test_a_dead_column_is_the_one_line_listed);
  RUN_TEST(test_a_dead_line_fails_only_once_ticked);
  RUN_TEST(test_the_cursor_walks_the_lines_and_ticks_one);
  RUN_TEST(test_nothing_pressed_and_nothing_ticked_records_nothing);
  return UNITY_END();
}
